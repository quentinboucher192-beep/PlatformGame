#include "engine/core/Perf.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <thread>

#if defined(__GNUG__) && !defined(_MSC_VER)
#include <cxxabi.h>
#include <cstdlib>
#endif

namespace cosmic::perf {

uint64_t nowNs() {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
}

const char* phaseName(Phase p) {
    switch (p) {
        case Phase::Events: return "Événements";
        case Phase::Simulation: return "Simulation (120 Hz)";
        case Phase::Update: return "Mise à jour";
        case Phase::Render: return "Rendu";
        case Phase::Present: return "Affichage à l'écran";
        case Phase::Wait: return "Attente de la limite d'images";
    }
    return "?";
}

namespace {
/// Copies `s` into `dst` (capacity `cap`), cut on a UTF-8 character boundary, NUL-terminated.
void copyText(char* dst, size_t cap, std::string_view s) {
    size_t n = std::min(s.size(), cap - 1);
    while (n > 0 && n < s.size() && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80) --n;  // never half a character
    std::memcpy(dst, s.data(), n);
    dst[n] = '\0';
}
float msOf(uint64_t ns) { return static_cast<float>(static_cast<double>(ns) / 1e6); }
/// A phase of the loop on the action stack (its name, the literal of phaseName()): counted by its PhaseScope. Its index,
/// -1 for an action.
int phaseIndex(const char* name) {
    for (int i = 0; i < kPhaseCount; ++i)
        if (name == phaseName(static_cast<Phase>(i))) return i;
    return -1;
}
}  // namespace

void Label::set(std::string_view s) { copyText(text, sizeof text, s); }

bool Snapshot::noteworthy() const {
    int hitchesAfter = 0;
    for (const Event& e : hitchList) {
        if (e.atS < kStartupGraceS) continue;
        if (e.ms >= kStallMs) return true;
        ++hitchesAfter;
    }
    // More hitches than the list keeps: many, whenever they were.
    return hitchesAfter >= kNoteworthyHitches || hitches > hitchList.size() + static_cast<uint64_t>(kNoteworthyHitches);
}

float histogramQuantile(const uint32_t* bins, int n, float binMs, uint64_t overflow, float overflowMs, double q) {
    uint64_t total = overflow;
    for (int i = 0; i < n; ++i) total += bins[i];
    if (total == 0) return 0.0f;
    // The frames slower than the quantile: (1 - q) of them, at least one.
    const double above = std::max(1.0, std::floor((1.0 - q) * static_cast<double>(total)));
    uint64_t seen = overflow;
    if (static_cast<double>(seen) >= above) return overflowMs;
    for (int i = n - 1; i >= 0; --i) {
        seen += bins[i];
        if (static_cast<double>(seen) >= above) return (static_cast<float>(i) + 1.0f) * binMs;  // the bin's upper edge
    }
    return binMs;
}

int culpritOf(const Candidate* c, int n) {
    float longest = 0.0f;
    for (int i = 0; i < n; ++i) longest = std::max(longest, c[i].ms);
    if (longest <= 0.0f) return -1;
    int best = -1;
    for (int i = 0; i < n; ++i) {
        if (c[i].ms < longest * 0.5f) continue;
        if (best < 0 || c[i].depth > c[best].depth || (c[i].depth == c[best].depth && c[i].ms > c[best].ms)) best = i;
    }
    return best;
}

Monitor::Monitor() { reset(nowNs()); }

void Monitor::reset(uint64_t ns) {
    start_.store(ns, std::memory_order_relaxed);
    lastTick_.store(0, std::memory_order_relaxed);
    frames_.store(0, std::memory_order_relaxed);
    depth_.store(0, std::memory_order_relaxed);
    overflow_ = 0;
    for (int i = 0; i < kStack; ++i) {
        stackName_[i].store(nullptr, std::memory_order_relaxed);
        stackStart_[i].store(0, std::memory_order_relaxed);
    }
    ctxSeq_.fetch_add(1, std::memory_order_acq_rel);
    scene_[0] = level_[0] = '\0';
    ctxSeq_.fetch_add(1, std::memory_order_acq_rel);
    totalMs_ = 0.0;
    worstMs_ = 0.0f;
    hitches_ = stalls_ = pauses_ = 0;
    pausedMs_ = 0.0;
    hidden_ = false;
    hiddenSince_ = hiddenFrames_ = 0;
    hiddenMs_ = 0.0;
    std::fill(std::begin(bins_), std::end(bins_), 0u);
    overflowFrames_ = 0;
    for (int i = 0; i < kPhaseCount; ++i) phaseTotalMs_[i] = 0.0, phaseWorstMs_[i] = 0.0f, phaseNs_[i] = 0;
    for (auto& r : recent_) r.store(0.0f, std::memory_order_relaxed);
    recentCount_.store(0, std::memory_order_relaxed);
    timelineHead_ = timelineSize_ = 0;
    secondStart_ = 0;
    current_ = {};
    currentSum_ = 0.0;
    lowSeconds_ = 0;
    candidateCount_ = 0;
    for (auto& p : stackPhase_) p = -1;
    for (auto& c : phaseChildNs_) c = 0;
    outsideNs_ = 0;
    lastFaults_ = 0;
    for (auto& s : actions_) s = Slot{};
    actionCount_ = 0;
    droppedNames_ = 0;
    hitchHead_ = hitchSize_ = slowHead_ = slowSize_ = worstSize_ = 0;
    for (auto& c : crumbs_) {
        c.seq.store(0, std::memory_order_relaxed);
        c.atNs.store(0, std::memory_order_relaxed);
        c.text[0] = '\0';
    }
    crumbCount_.store(0, std::memory_order_relaxed);
    history_.reset();
}

double Monitor::secondsAt(uint64_t ns) const {
    const uint64_t s = start_.load(std::memory_order_relaxed);
    return ns > s ? static_cast<double>(ns - s) / 1e9 : 0.0;
}

void Monitor::setHidden(bool hidden, uint64_t ns) {
    if (hidden == hidden_) return;
    hidden_ = hidden;
    if (hidden) {
        hiddenSince_ = ns;
        crumb("Fenêtre réduite : hors des mesures", ns);
        return;
    }
    char line[80];
    std::snprintf(line, sizeof line, "Fenêtre rétablie après %.0f s", ns > hiddenSince_ ? static_cast<double>(ns - hiddenSince_) / 1e9 : 0.0);
    crumb(line, ns);
}

void Monitor::tick(uint64_t ns, uint64_t pageFaults) {
    const uint64_t prev = lastTick_.load(std::memory_order_relaxed);
    lastTick_.store(ns, std::memory_order_relaxed);
    // 2.145: the page faults of the frame that ends (the counter of the process: never going back, else unknown).
    const uint64_t faults = pageFaults >= lastFaults_ && lastFaults_ != 0 ? pageFaults - lastFaults_ : 0;
    lastFaults_ = pageFaults;
    if (prev == 0 || ns <= prev) {
        candidateCount_ = 0;
        for (auto& p : phaseNs_) p = 0;
        outsideNs_ = 0;
        secondStart_ = ns;
        return;
    }
    const float ms = msOf(ns - prev);
    if (ms >= kPauseMs) {
        // 2.226: the computer asleep (hours in one frame): kept out of the frames, the averages and the hitches (a
        // real freeze has its hang report). One line in the events says how long.
        ++pauses_;
        pausedMs_ += ms;
        for (auto& p : phaseNs_) p = 0;
        outsideNs_ = 0;
        candidateCount_ = 0;
        secondStart_ = ns;
        lowSeconds_ = 0;
        char line[80];
        std::snprintf(line, sizeof line, "Pause de %.0f min hors des mesures", static_cast<double>(ms) / 60000.0);
        crumb(line, ns);
        return;
    }
    if (hidden_) {
        // 2.236.1: a minimised window, slowed on purpose (Application::paceFrame): no frame anyone saw.
        ++hiddenFrames_;
        hiddenMs_ += ms;
        lowSeconds_ = 0;
        for (auto& p : phaseNs_) p = 0;
        outsideNs_ = 0;
        candidateCount_ = 0;
        return;
    }
    float phaseMs[kPhaseCount];
    uint64_t inPhases = 0;
    for (int i = 0; i < kPhaseCount; ++i) {
        phaseMs[i] = msOf(phaseNs_[i]);
        inPhases += phaseNs_[i];
    }
    // 2.145: the frame's time outside the phases and outside any action (a scene pushed, the caches released): a culprit too.
    if (ns - prev > inPhases + outsideNs_) addCandidate(kOutsidePhases, 0, msOf(ns - prev - inPhases - outsideNs_));
    outsideNs_ = 0;
    frames_.fetch_add(1, std::memory_order_relaxed);
    totalMs_ += ms;
    worstMs_ = std::max(worstMs_, ms);
    const int bin = static_cast<int>(ms / kBinMs);
    if (bin < kBins) ++bins_[bin];
    else ++overflowFrames_;
    for (int i = 0; i < kPhaseCount; ++i) {
        const float p = msOf(phaseNs_[i]);
        phaseTotalMs_[i] += p;
        phaseWorstMs_[i] = std::max(phaseWorstMs_[i], p);
        phaseNs_[i] = 0;
    }
    const uint32_t n = recentCount_.load(std::memory_order_relaxed);
    recent_[n % kRecent].store(ms, std::memory_order_relaxed);
    recentCount_.store(n + 1, std::memory_order_release);

    // The timeline: one entry per second of the session.
    currentSum_ += ms;
    ++current_.frames;
    current_.maxMs = std::max(current_.maxMs, ms);
    if (ns - secondStart_ >= 1'000'000'000ull) {
        current_.avgMs = static_cast<float>(currentSum_ / current_.frames);
        lowSeconds_ = current_.frames < static_cast<uint32_t>(kLowFps) ? lowSeconds_ + 1 : 0;
        timeline_[timelineHead_] = current_;
        timelineHead_ = (timelineHead_ + 1) % kTimeline;
        timelineSize_ = std::min(timelineSize_ + 1, kTimeline);
        current_ = {};
        currentSum_ = 0.0;
        secondStart_ = ns;
    }

    const char* culprit = nullptr;
    if (ms >= kHitchMs || worstSize_ < kWorst || ms > worst_[worstSize_ - 1].ms) {
        Event e;
        e.atS = secondsAt(prev);
        e.ms = ms;
        for (int i = 0; i < kPhaseCount; ++i) e.phaseMs[i] = phaseMs[i];
        e.pageFaults = static_cast<uint32_t>(std::min<uint64_t>(faults, UINT32_MAX));
        const int c = culpritOf(candidates_, candidateCount_);
        if (c >= 0) e.what = candidates_[c].name, e.whatMs = candidates_[c].ms;
        Label sc, lv;
        readContext(sc, lv);
        e.scene = sc;
        e.level = lv;
        noteWorst(e);
        if (ms >= kHitchMs) {
            culprit = e.what;
            ++hitches_;
            if (ms >= kStallMs) ++stalls_;
            pushEvent(hitchRing_, hitchHead_, hitchSize_, e);
            char line[80];
            std::snprintf(line, sizeof line, "%s : %.0f ms%s%s", ms >= kStallMs ? "Arrêt" : "Saccade", static_cast<double>(ms),
                          e.what ? " · " : "", e.what ? e.what : "");
            crumb(line, ns);
        }
    }
    history_.push(secondsAt(ns), ms, culprit);
    candidateCount_ = 0;
}

void Monitor::addPhase(Phase p, uint64_t ns) { phaseNs_[static_cast<int>(p)] += ns; }

void Monitor::enter(const char* name, uint64_t ns) {
    const int d = depth_.load(std::memory_order_relaxed);
    if (d >= kStack) {
        ++overflow_;
        return;
    }
    stackName_[d].store(name, std::memory_order_relaxed);
    stackStart_[d].store(ns, std::memory_order_relaxed);
    const int ph = name ? phaseIndex(name) : -1;
    stackPhase_[d] = static_cast<int8_t>(ph);
    if (ph >= 0) phaseChildNs_[ph] = 0;  // the actions measured inside this phase, from now
    depth_.store(d + 1, std::memory_order_release);
}

void Monitor::leave(uint64_t ns) {
    if (overflow_ > 0) {
        --overflow_;
        return;
    }
    const int d = depth_.load(std::memory_order_relaxed);
    if (d <= 0) return;
    const char* name = stackName_[d - 1].load(std::memory_order_relaxed);
    const uint64_t t0 = stackStart_[d - 1].load(std::memory_order_relaxed);
    depth_.store(d - 1, std::memory_order_release);
    const bool phase = stackPhase_[d - 1] >= 0;
    // 2.145: what each phase (and the frame outside them) spent in measured actions: the rest is told apart.
    const uint64_t dur = ns > t0 ? ns - t0 : 0;
    if (d >= 2 && stackPhase_[d - 2] >= 0 && !phase) phaseChildNs_[stackPhase_[d - 2]] += dur;
    else if (d == 1 && !phase) outsideNs_ += dur;
    if (!name || phase) return;  // a phase: counted by its PhaseScope
    record(name, msOf(dur), t0, ns, d - 1);
}

void Monitor::addCandidate(const char* name, int depth, float ms) {
    if (ms >= kCandidateMs && candidateCount_ < kCandidates) candidates_[candidateCount_++] = {name, depth, ms};
}

void Monitor::endPhase(Phase p, uint64_t ns, uint64_t at) {
    const int i = static_cast<int>(p);
    const uint64_t rest = ns > phaseChildNs_[i] ? ns - phaseChildNs_[i] : 0;
    phaseChildNs_[i] = 0;
    // « Rendu » minus its measured parts: its own line among the actions (count, total, worst), and a culprit as its
    // parts are (beside them). Another phase's own time (the wait of « Affichage à l'écran »…): a culprit, by its name.
    // Not among the slow actions (a weak graphics card: at every frame); its slow frames are the hitches'.
    if (p == Phase::Render) record(kRenderRest, msOf(rest), at > rest ? at - rest : at, at, 1, false);
    else addCandidate(phaseName(p), 1, msOf(rest));
}

void Monitor::record(const char* name, float ms, uint64_t t0, uint64_t ns, int depth, bool events) {
    addCandidate(name, depth, ms);
    ActionStat* a = actionFor(name);
    if (!a) return;
    ++a->count;
    a->totalMs += ms;
    Label sc, lv;
    const bool slow = ms >= kSlowMs;
    if (slow || ms > a->worstMs) readContext(sc, lv);
    if (ms > a->worstMs) {
        a->worstMs = ms;
        a->worstAtS = secondsAt(t0);
        a->worstScene = sc;
        a->worstLevel = lv;
    }
    if (!slow) return;
    ++a->slow;
    if (ms >= kBlockingMs) ++a->blocking;
    if (!events) return;
    Event e;
    e.atS = secondsAt(t0);
    e.ms = ms;
    e.what = name;
    e.whatMs = ms;
    e.scene = sc;
    e.level = lv;
    pushEvent(slowRing_, slowHead_, slowSize_, e);
    if (ms >= kBlockingMs) {
        char line[80];
        std::snprintf(line, sizeof line, "%s : %.0f ms", name, static_cast<double>(ms));
        crumb(line, ns);
    }
}

ActionStat* Monitor::actionFor(const char* name) {
    // Open addressing on the literal's address (the same text at two places: merged in snapshot()).
    const auto key = reinterpret_cast<uintptr_t>(name);
    size_t h = static_cast<size_t>((key >> 3) * 0x9E3779B97F4A7C15ull);
    for (int probe = 0; probe < kActions; ++probe) {
        Slot& s = actions_[(h + static_cast<size_t>(probe)) % kActions];
        if (s.name == name) return &s.stat;
        if (!s.name) {
            if (actionCount_ >= kActions * 3 / 4) break;  // the table stays fast: further names are dropped
            s.name = name;
            s.stat.name = name;
            ++actionCount_;
            return &s.stat;
        }
    }
    ++droppedNames_;
    return nullptr;
}

void Monitor::pushEvent(Event* ring, int& head, int& size, const Event& e) {
    ring[head] = e;
    head = (head + 1) % kEvents;
    size = std::min(size + 1, kEvents);
}

void Monitor::noteWorst(const Event& e) {
    // Kept sorted, worst first.
    int at = worstSize_;
    while (at > 0 && worst_[at - 1].ms < e.ms) --at;
    if (at >= kWorst) return;
    const int last = std::min(worstSize_, kWorst - 1);
    for (int i = last; i > at; --i) worst_[i] = worst_[i - 1];
    worst_[at] = e;
    worstSize_ = std::min(worstSize_ + 1, kWorst);
}

void Monitor::setScene(std::string_view name, uint64_t ns) {
    ctxSeq_.fetch_add(1, std::memory_order_acq_rel);
    copyText(scene_, sizeof scene_, name);
    ctxSeq_.fetch_add(1, std::memory_order_acq_rel);
    char line[80];
    std::snprintf(line, sizeof line, "Écran : %.*s", static_cast<int>(std::min<size_t>(name.size(), 60)), name.data());
    crumb(line, ns);
}

void Monitor::setLevel(std::string_view id) {
    ctxSeq_.fetch_add(1, std::memory_order_acq_rel);
    copyText(level_, sizeof level_, id);
    ctxSeq_.fetch_add(1, std::memory_order_acq_rel);
}

void Monitor::readContext(Label& scene, Label& level) const {
    for (int attempt = 0; attempt < 64; ++attempt) {
        const uint32_t s0 = ctxSeq_.load(std::memory_order_acquire);
        if (s0 & 1u) continue;
        std::memcpy(scene.text, scene_, sizeof scene.text);
        std::memcpy(level.text, level_, sizeof level.text);
        std::atomic_thread_fence(std::memory_order_acquire);
        if (ctxSeq_.load(std::memory_order_relaxed) == s0) break;
    }
    scene.text[sizeof scene.text - 1] = level.text[sizeof level.text - 1] = '\0';
}

void Monitor::crumb(std::string_view text, uint64_t ns) {
    const uint32_t n = crumbCount_.load(std::memory_order_relaxed);
    CrumbSlot& c = crumbs_[n % kCrumbs];
    c.seq.fetch_add(1, std::memory_order_acq_rel);  // odd: being written
    c.atNs.store(ns, std::memory_order_relaxed);
    copyText(c.text, sizeof c.text, text);
    c.seq.fetch_add(1, std::memory_order_acq_rel);
    crumbCount_.store(n + 1, std::memory_order_release);
}

int Monitor::depth() const { return std::clamp(depth_.load(std::memory_order_acquire), 0, kStack); }
const char* Monitor::stackName(int i) const { return i >= 0 && i < kStack ? stackName_[i].load(std::memory_order_relaxed) : nullptr; }
uint64_t Monitor::stackStartNs(int i) const { return i >= 0 && i < kStack ? stackStart_[i].load(std::memory_order_relaxed) : 0; }

std::vector<float> Monitor::recentFrames(int max) const {
    const uint32_t n = recentCount_.load(std::memory_order_acquire);
    const int count = static_cast<int>(std::min<uint32_t>(n, static_cast<uint32_t>(std::min(max, kRecent))));
    std::vector<float> out;
    out.reserve(static_cast<size_t>(count));
    for (int i = count; i > 0; --i) out.push_back(recent_[(n - static_cast<uint32_t>(i)) % kRecent].load(std::memory_order_relaxed));
    return out;
}

std::vector<Crumb> Monitor::recentCrumbs() const {
    const uint32_t n = crumbCount_.load(std::memory_order_acquire);
    const uint32_t count = std::min<uint32_t>(n, kCrumbs);
    std::vector<Crumb> out;
    for (uint32_t i = count; i > 0; --i) {
        const CrumbSlot& c = crumbs_[(n - i) % kCrumbs];
        const uint32_t s0 = c.seq.load(std::memory_order_acquire);
        if (s0 & 1u) continue;
        char text[sizeof c.text];
        std::memcpy(text, c.text, sizeof text);
        text[sizeof text - 1] = '\0';
        const uint64_t at = c.atNs.load(std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_acquire);
        if (c.seq.load(std::memory_order_relaxed) != s0) continue;
        out.push_back({secondsAt(at), text});
    }
    return out;
}

void Monitor::forEachCrumb(void (*fn)(double, const char*, void*), void* user) const {
    const uint32_t n = crumbCount_.load(std::memory_order_acquire);
    const uint32_t count = std::min<uint32_t>(n, kCrumbs);
    for (uint32_t i = count; i > 0; --i) {
        const CrumbSlot& c = crumbs_[(n - i) % kCrumbs];
        const uint32_t s0 = c.seq.load(std::memory_order_acquire);
        if (s0 & 1u) continue;
        char text[sizeof c.text];
        std::memcpy(text, c.text, sizeof text);
        text[sizeof text - 1] = '\0';
        const uint64_t at = c.atNs.load(std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_acquire);
        if (c.seq.load(std::memory_order_relaxed) != s0) continue;
        fn(secondsAt(at), text, user);
    }
}

Snapshot Monitor::snapshot(uint64_t ns) const {
    Snapshot s;
    s.sessionS = secondsAt(ns);
    s.frames = frames_.load(std::memory_order_relaxed);
    s.totalMs = totalMs_;
    s.worstMs = worstMs_;
    s.p99Ms = histogramQuantile(bins_, kBins, kBinMs, overflowFrames_, worstMs_, 0.99);
    s.p999Ms = histogramQuantile(bins_, kBins, kBinMs, overflowFrames_, worstMs_, 0.999);
    s.hitches = hitches_;
    s.stalls = stalls_;
    s.pauses = pauses_;
    s.pausedMs = pausedMs_;
    s.hiddenFrames = hiddenFrames_;
    s.hiddenMs = hiddenMs_;
    for (int i = 0; i < kPhaseCount; ++i) {
        s.phaseAvgMs[i] = s.frames ? phaseTotalMs_[i] / static_cast<double>(s.frames) : 0.0;
        s.phaseWorstMs[i] = phaseWorstMs_[i];
    }
    s.recent = recentFrames(kRecent);
    for (int i = timelineSize_; i > 0; --i) s.timeline.push_back(timeline_[(timelineHead_ - i + kTimeline) % kTimeline]);
    if (current_.frames > 0) {  // the second under way
        Second c = current_;
        c.avgMs = static_cast<float>(currentSum_ / c.frames);
        s.timeline.push_back(c);
    }
    s.worst.assign(worst_, worst_ + worstSize_);
    for (int i = hitchSize_; i > 0; --i) s.hitchList.push_back(hitchRing_[(hitchHead_ - i + kEvents) % kEvents]);
    for (int i = slowSize_; i > 0; --i) s.slowList.push_back(slowRing_[(slowHead_ - i + kEvents) % kEvents]);
    // The actions, merged by their text (one name written at several places of the code).
    std::map<std::string_view, ActionStat> merged;
    for (const Slot& slot : actions_) {
        if (!slot.name) continue;
        const ActionStat& a = slot.stat;
        auto [it, fresh] = merged.try_emplace(std::string_view(a.name), a);
        if (fresh) continue;
        ActionStat& m = it->second;
        m.count += a.count, m.slow += a.slow, m.blocking += a.blocking, m.totalMs += a.totalMs;
        if (a.worstMs > m.worstMs) m.worstMs = a.worstMs, m.worstAtS = a.worstAtS, m.worstScene = a.worstScene, m.worstLevel = a.worstLevel;
    }
    for (auto& [_, a] : merged) s.actions.push_back(a);
    std::sort(s.actions.begin(), s.actions.end(), [](const ActionStat& a, const ActionStat& b) {
        if (a.blocking != b.blocking) return a.blocking > b.blocking;
        if (a.worstMs != b.worstMs) return a.worstMs > b.worstMs;
        return a.totalMs > b.totalMs;
    });
    s.crumbs = recentCrumbs();
    Label sc, lv;
    readContext(sc, lv);
    s.scene = std::string(sc.view());
    s.level = std::string(lv.view());
    return s;
}

// --------------------------------------------------------------------------- the game's

namespace {
std::atomic<bool> g_mainSet{false};
std::thread::id g_main;
thread_local int t_isMain = -1;  // -1: not asked yet
}  // namespace

Monitor& monitor() {
    static Monitor m;
    return m;
}

void setMainThread() {
    g_main = std::this_thread::get_id();
    g_mainSet.store(true, std::memory_order_release);
    t_isMain = 1;
    monitor().reset(nowNs());
}

bool onMainThread() {
    if (t_isMain < 0) {
        if (!g_mainSet.load(std::memory_order_acquire)) return false;  // asked again once the main thread is declared
        t_isMain = std::this_thread::get_id() == g_main ? 1 : 0;
    }
    return t_isMain == 1;
}

PhaseScope::PhaseScope(Phase p) noexcept : phase_(p), on_(onMainThread()) {
    if (!on_) return;
    t0_ = nowNs();
    monitor().enter(phaseName(p), t0_);  // on the stack (what a hang report shows), never an action
}

PhaseScope::~PhaseScope() {
    if (!on_) return;
    const uint64_t t = nowNs();
    monitor().leave(t);
    monitor().addPhase(phase_, t - t0_);
    monitor().endPhase(phase_, t - t0_, t);  // 2.145: its part no action measured
}

void setScene(std::string_view name) {
    if (onMainThread()) monitor().setScene(name, nowNs());
}
void setLevel(std::string_view id) {
    if (onMainThread()) monitor().setLevel(id);
}
void crumb(std::string_view text) {
    if (onMainThread()) monitor().crumb(text, nowNs());
}

std::string typeName(const std::type_info& t) {
    std::string n = t.name();
#if defined(__GNUG__) && !defined(_MSC_VER)
    int status = 0;
    if (char* d = abi::__cxa_demangle(n.c_str(), nullptr, nullptr, &status)) {
        if (status == 0) n = d;
        std::free(d);
    }
#endif
    // « cosmic::(anonymous namespace)::GameScene », « class cosmic::`anonymous namespace'::GameScene »: its last name.
    if (size_t c = n.rfind("::"); c != std::string::npos) n = n.substr(c + 2);
    for (const char* prefix : {"class ", "struct "})
        if (n.rfind(prefix, 0) == 0) n = n.substr(std::strlen(prefix));
    return n;
}

}  // namespace cosmic::perf
