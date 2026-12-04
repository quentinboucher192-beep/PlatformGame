#include "game/tas/TasProgress.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace cosmic {

namespace {

struct PhaseName {
    TasPhase phase;
    const char* id;
};
constexpr PhaseName kPhases[] = {{TasPhase::Starting, "starting"},
                                 {TasPhase::Searching, "searching"},
                                 {TasPhase::Verifying, "verifying"},
                                 {TasPhase::Stopped, "stopped"},
                                 {TasPhase::Failed, "failed"}};

using Point = TasAttemptWindow::Point;

/// [[atMs, timeMs], ...]
Json pointsJson(const std::vector<Point>& pts) {
    Json a = Json::array();
    for (const Point& p : pts) a.push_back(Json::array({p.atMs, p.timeMs}));
    return a;
}

Json checkpointsJson(const std::vector<TasAttemptWindow::Checkpoint>& cps) {
    Json a = Json::array();
    for (const auto& c : cps)
        a.push_back({{"reached", c.reached}, {"bestMs", c.bestMs}, {"medianMs", c.medianMs}, {"worstMs", c.worstMs}, {"sample", pointsJson(c.sample)}});
    return a;
}

/// Points read: each at most `span` ms into the window, its time within [lo, hi]; at most `cap`.
bool pointsFrom(const Json& a, int64_t span, int64_t lo, int64_t hi, size_t cap, std::vector<Point>& out) {
    if (!a.is_array() || a.size() > cap) return false;
    for (const Json& x : a) {
        if (!x.is_array() || x.size() != 2 || !x[0].is_number_integer() || !x[1].is_number_integer()) return false;
        const Point p{x[0].get<int64_t>(), x[1].get<int64_t>()};
        if (p.atMs < 0 || p.atMs > span || p.timeMs < lo || p.timeMs > hi) return false;
        out.push_back(p);
    }
    return true;
}

/// A path read: x, y pairs within the world's reach, at most `maxPoints` points (else empty).
TasPath pathFrom(const Json& a, size_t maxPoints) {
    TasPath out;
    if (!a.is_array() || a.size() % 2 != 0 || a.size() > maxPoints * 2) return out;
    out.reserve(a.size());
    for (const Json& v : a) {
        if (!v.is_number_integer()) return {};
        out.push_back(static_cast<int>(std::clamp<int64_t>(v.get<int64_t>(), -1000000, 1000000)));
    }
    return out;
}

/// A word of the file cut to `max` bytes (never in the middle of a UTF-8 character).
std::string shortText(std::string s, size_t max) {
    if (s.size() > max) {
        size_t n = max;
        while (n > 0 && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80) --n;
        s.resize(n);
    }
    return s;
}

Json memoryJson(const std::vector<TasMemoryEntry>& entries) {
    Json a = Json::array();
    for (const TasMemoryEntry& e : entries) {
        Json x = {{"rise", e.rise},   {"riseAt", e.riseAt}, {"gap", e.gap},       {"speed", e.speed}, {"powers", e.powers},
                  {"leadFrames", e.leadFrames}, {"uses", e.uses}, {"gainMs", e.gainMs}, {"level", e.level}};
        if (e.placed) x.update({{"x", e.x}, {"y", e.y}, {"clockMs", e.clockMs}, {"maneuver", e.maneuver.toJson()}});
        a.push_back(std::move(x));
    }
    return a;
}

std::vector<TasMemoryEntry> memoryFrom(const Json& ms, size_t max) {
    std::vector<TasMemoryEntry> out;
    if (!ms.is_array()) return out;
    for (const Json& x : ms) {
        if (out.size() >= max || !x.is_object()) break;
        TasMemoryEntry e;
        e.rise = std::clamp(jget<int>(x, "rise", 0), 0, 1000);
        e.riseAt = std::clamp(jget<int>(x, "riseAt", 0), 0, 1000);
        e.gap = std::clamp(jget<int>(x, "gap", 0), 0, 1000);
        e.speed = std::clamp(jget<int>(x, "speed", 0), -2000, 2000);
        e.powers = shortText(jstr(x, "powers"), 80);
        e.leadFrames = std::clamp(jget<int>(x, "leadFrames", 0), 0, 100000);
        e.uses = std::clamp(jget<int>(x, "uses", 0), 0, 1000000);
        e.gainMs = std::max<int64_t>(0, jget<int64_t>(x, "gainMs", 0));
        e.level = shortText(jstr(x, "level"), 64);
        if (x.contains("x") && x.contains("y")) {
            e.placed = true;
            e.x = std::clamp(jget<int>(x, "x", 0), -1000000, 1000000);
            e.y = std::clamp(jget<int>(x, "y", 0), -1000000, 1000000);
            e.clockMs = std::clamp<int64_t>(jget<int64_t>(x, "clockMs", 0), 0, 24 * 3600000LL);
            e.maneuver = TasManeuver::fromJson(jfield(x, "maneuver", Json::object()));
        }
        out.push_back(std::move(e));
    }
    return out;
}

}  // namespace

const char* tasPhaseId(TasPhase p) {
    for (const PhaseName& n : kPhases)
        if (n.phase == p) return n.id;
    return "starting";
}

bool tasPhaseFromId(const std::string& id, TasPhase& out) {
    for (const PhaseName& n : kPhases)
        if (id == n.id) {
            out = n.phase;
            return true;
        }
    return false;
}

// ------------------------------------------------------------------ attempt windows

int64_t TasAttemptWindow::brokenTotal() const {
    int64_t n = 0;
    for (int64_t b : broken) n += b;
    return n;
}

int64_t TasAttemptWindow::reached(int k) const {
    if (k <= 0) return attempts;
    int64_t n = finished;
    for (size_t j = static_cast<size_t>(k); j < stopped.size(); ++j) n += stopped[j];
    return n;
}

TasAttemptWindow TasAttemptWindow::merged(const TasAttemptWindow& a, const TasAttemptWindow& b) {
    TasAttemptWindow m = b;
    m.startMs = std::min(a.startMs, b.startMs);
    m.endMs = std::max(a.endMs, b.endMs);
    m.attempts = a.attempts + b.attempts;
    m.finished = a.finished + b.finished;
    auto lowest = [](int64_t x, int64_t y) { return x <= 0 ? y : y <= 0 ? x : std::min(x, y); };
    m.bestMs = lowest(a.bestMs, b.bestMs);
    m.worstMs = std::max(a.worstMs, b.worstMs);
    // The medians weighted by their counts (the values are gone: an approximation, said in docs/TAS.md).
    if (m.finished > 0)
        m.medianMs = static_cast<int64_t>((static_cast<double>(a.medianMs) * static_cast<double>(a.finished) +
                                           static_cast<double>(b.medianMs) * static_cast<double>(b.finished)) /
                                              static_cast<double>(m.finished) +
                                          0.5);
    const int64_t ua = a.unfinished(), ub = b.unfinished();
    if (ua + ub > 0)
        m.routeMedian = static_cast<int>((static_cast<double>(a.routeMedian) * static_cast<double>(ua) + static_cast<double>(b.routeMedian) * static_cast<double>(ub)) /
                                             static_cast<double>(ua + ub) +
                                         0.5);
    m.routeMax = std::max(a.routeMax, b.routeMax);
    m.sections = std::max(a.sections, b.sections);
    m.stopped.assign(static_cast<size_t>(m.sections), 0);
    m.broken.assign(static_cast<size_t>(m.sections), 0);
    for (const TasAttemptWindow* w : {&a, &b})
        for (size_t k = 0; k < w->stopped.size() && k < m.stopped.size(); ++k) {
            m.stopped[k] += w->stopped[k];
            m.broken[k] += k < w->broken.size() ? w->broken[k] : 0;
        }
    // The points, placed from the merged window's start; at most as many as one window keeps.
    auto rebased = [&](const std::vector<Point>& pts, int64_t from, std::vector<Point>& out) {
        for (const Point& p : pts) out.push_back({std::clamp<int64_t>(p.atMs + from - m.startMs, 0, std::max<int64_t>(0, m.endMs - m.startMs)), p.timeMs});
    };
    m.finishes.clear();
    rebased(a.finishes, a.startMs, m.finishes);
    rebased(b.finishes, b.startMs, m.finishes);
    thin(m.finishes, kMaxFinishPoints);
    m.checkpoints.assign(std::max(a.checkpoints.size(), b.checkpoints.size()), Checkpoint{});
    for (size_t k = 0; k < m.checkpoints.size(); ++k) {
        static const Checkpoint none;
        const Checkpoint& x = k < a.checkpoints.size() ? a.checkpoints[k] : none;
        const Checkpoint& y = k < b.checkpoints.size() ? b.checkpoints[k] : none;
        Checkpoint& c = m.checkpoints[k];
        c.reached = x.reached + y.reached;
        c.bestMs = lowest(x.bestMs, y.bestMs);
        c.worstMs = std::max(x.worstMs, y.worstMs);
        if (c.reached > 0)
            c.medianMs = std::clamp<int64_t>(static_cast<int64_t>((static_cast<double>(x.medianMs) * static_cast<double>(x.reached) +
                                                                   static_cast<double>(y.medianMs) * static_cast<double>(y.reached)) /
                                                                      static_cast<double>(c.reached) +
                                                                  0.5),
                                             c.bestMs, c.worstMs);
        rebased(x.sample, a.startMs, c.sample);
        rebased(y.sample, b.startMs, c.sample);
        thin(c.sample, kCheckpointSample);
    }
    return m;
}

void TasAttemptWindow::thin(std::vector<Point>& pts, size_t cap) {
    if (pts.size() <= cap) return;
    if (cap == 0) {
        pts.clear();
        return;
    }
    size_t best = 0;
    for (size_t i = 1; i < pts.size(); ++i)
        if (pts[i].timeMs < pts[best].timeMs) best = i;
    std::vector<Point> out;
    out.reserve(cap);
    out.push_back(pts[best]);
    // The others evenly spread (in their order: along the window's time).
    const size_t others = cap - 1;
    for (size_t k = 0; k < others; ++k) {
        size_t i = static_cast<size_t>((static_cast<double>(k) + 0.5) * static_cast<double>(pts.size()) / static_cast<double>(others));
        i = std::min(i, pts.size() - 1);
        if (i == best) i = i + 1 < pts.size() ? i + 1 : i - 1;
        out.push_back(pts[i]);
    }
    std::stable_sort(out.begin(), out.end(), [](const Point& p, const Point& q) { return p.atMs < q.atMs; });
    pts = std::move(out);
}

Json TasAttemptWindow::toJson() const {
    return {{"id", id},
            {"startMs", startMs},
            {"endMs", endMs},
            {"round", round},
            {"section", section},
            {"sections", sections},
            {"attempts", attempts},
            {"finished", finished},
            {"bestMs", bestMs},
            {"medianMs", medianMs},
            {"worstMs", worstMs},
            {"routeMedian", routeMedian},
            {"routeMax", routeMax},
            {"stopped", stopped},
            {"broken", broken},
            {"focusFirst", focusFirst},
            {"focusLast", focusLast},
            {"finishes", pointsJson(finishes)},
            {"checkpoints", checkpointsJson(checkpoints)}};
}

std::optional<TasAttemptWindow> TasAttemptWindow::fromJson(const Json& j) {
    if (!j.is_object()) return std::nullopt;
    TasAttemptWindow w;
    w.id = jget<int64_t>(j, "id", 0);
    w.startMs = jget<int64_t>(j, "startMs", -1);
    w.endMs = jget<int64_t>(j, "endMs", -1);
    w.round = jget<int>(j, "round", -1);
    w.section = jget<int>(j, "section", -1);
    w.sections = jget<int>(j, "sections", -1);
    w.attempts = jget<int64_t>(j, "attempts", -1);
    w.finished = jget<int64_t>(j, "finished", -1);
    w.bestMs = jget<int64_t>(j, "bestMs", -1);
    w.medianMs = jget<int64_t>(j, "medianMs", -1);
    w.worstMs = jget<int64_t>(j, "worstMs", -1);
    w.routeMedian = jget<int>(j, "routeMedian", -1);
    w.routeMax = jget<int>(j, "routeMax", -1);
    if (w.startMs < 0 || w.endMs < w.startMs || w.round < 0 || w.sections < 0 || w.sections > kMaxSections || w.section < 0 || w.section > w.sections ||
        w.attempts < 0 || w.finished < 0 || w.finished > w.attempts || w.routeMedian < 0 || w.routeMedian > 1000 || w.routeMax < w.routeMedian ||
        w.routeMax > 1000)
        return std::nullopt;
    if (w.finished == 0 ? (w.bestMs != 0 || w.medianMs != 0 || w.worstMs != 0) : (w.bestMs <= 0 || w.medianMs < w.bestMs || w.worstMs < w.medianMs))
        return std::nullopt;
    auto counts = [&](const char* key, std::vector<int64_t>& out) {
        const Json a = jfield(j, key, Json::array());
        if (!a.is_array() || a.size() != static_cast<size_t>(w.sections)) return false;
        for (const Json& x : a) {
            if (!x.is_number_integer() || x.get<int64_t>() < 0) return false;
            out.push_back(x.get<int64_t>());
        }
        return true;
    };
    if (!counts("stopped", w.stopped) || !counts("broken", w.broken)) return std::nullopt;
    int64_t sum = 0;
    for (size_t k = 0; k < w.stopped.size(); ++k) {
        if (w.broken[k] > w.stopped[k]) return std::nullopt;
        sum += w.stopped[k];
    }
    if (w.sections > 0 && sum != w.unfinished()) return std::nullopt;
    // 2.98 (absent before: the whole level, no point): the round's window, the points.
    w.focusFirst = jget<int>(j, "focusFirst", 0);
    w.focusLast = jget<int>(j, "focusLast", 0);
    if (w.focusFirst < 0 || w.focusLast < w.focusFirst || w.focusLast > kMaxSections || (w.focusFirst == 0) != (w.focusLast == 0)) return std::nullopt;
    const int64_t span = w.endMs - w.startMs;
    if (const Json f = jfield(j, "finishes", Json::array());
        !pointsFrom(f, span, w.bestMs, w.worstMs, static_cast<size_t>(std::min<int64_t>(w.finished, static_cast<int64_t>(kMaxFinishPoints))), w.finishes))
        return std::nullopt;
    const Json cps = jfield(j, "checkpoints", Json::array());
    if (!cps.is_array() || cps.size() > static_cast<size_t>(kMaxSections)) return std::nullopt;
    for (const Json& x : cps) {
        if (!x.is_object()) return std::nullopt;
        Checkpoint c;
        c.reached = jget<int64_t>(x, "reached", -1);
        c.bestMs = jget<int64_t>(x, "bestMs", -1);
        c.medianMs = jget<int64_t>(x, "medianMs", -1);
        c.worstMs = jget<int64_t>(x, "worstMs", -1);
        if (c.reached < 0 || c.reached > w.attempts) return std::nullopt;
        if (c.reached == 0 ? (c.bestMs != 0 || c.medianMs != 0 || c.worstMs != 0) : (c.bestMs <= 0 || c.medianMs < c.bestMs || c.worstMs < c.medianMs))
            return std::nullopt;
        if (!pointsFrom(jfield(x, "sample", Json::array()), span, c.bestMs, c.worstMs,
                        static_cast<size_t>(std::min<int64_t>(c.reached, static_cast<int64_t>(kCheckpointSample))), c.sample))
            return std::nullopt;
        w.checkpoints.push_back(std::move(c));
    }
    return w;
}

void TasAttemptStats::setSections(int sections) {
    sections_ = std::clamp(sections, 0, TasAttemptWindow::kMaxSections);
    stopped_.resize(static_cast<size_t>(sections_), 0);
    broken_.resize(static_cast<size_t>(sections_), 0);
}

uint64_t TasAttemptStats::next() {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 7;
    rng_ ^= rng_ << 17;
    return rng_;
}

void TasAttemptStats::setCheckpoints(int checkpoints) { cps_.resize(static_cast<size_t>(std::clamp(checkpoints, 0, TasAttemptWindow::kMaxSections))); }

void TasAttemptStats::addFinished(int64_t clockMs, int64_t atMs) {
    clockMs = std::max<int64_t>(1, clockMs);
    ++attempts_;
    ++finished_;
    if (best_ == 0 || clockMs < best_) bestAt_ = {atMs, clockMs};
    best_ = best_ == 0 ? clockMs : std::min(best_, clockMs);
    worst_ = std::max(worst_, clockMs);
    // Every one kept up to kMaxFinishPoints, then reservoir sampling: every time has the same
    // chance to be in the sample (the best is put back in at take()).
    ++timesSeen_;
    constexpr size_t cap = TasAttemptWindow::kMaxFinishPoints;
    if (times_.size() < cap) times_.push_back({atMs, clockMs});
    else if (const uint64_t k = next() % static_cast<uint64_t>(timesSeen_); k < cap) times_[static_cast<size_t>(k)] = {atMs, clockMs};
}

void TasAttemptStats::addCrossing(int checkpoint, int64_t clockMs, int64_t atMs) {
    if (checkpoint < 0 || checkpoint >= static_cast<int>(cps_.size())) return;
    clockMs = std::max<int64_t>(1, clockMs);
    Cp& c = cps_[static_cast<size_t>(checkpoint)];
    ++crossings_;
    ++c.reached;
    if (c.best == 0 || clockMs < c.best) c.bestAt = {atMs, clockMs};
    c.best = c.best == 0 ? clockMs : std::min(c.best, clockMs);
    c.worst = std::max(c.worst, clockMs);
    constexpr size_t cap = TasAttemptWindow::kCheckpointSample;
    if (c.sample.size() < cap) c.sample.push_back({atMs, clockMs});
    else if (const uint64_t k = next() % static_cast<uint64_t>(c.reached); k < cap) c.sample[static_cast<size_t>(k)] = {atMs, clockMs};
}

void TasAttemptStats::addStopped(int section, int routePermille, bool broke) {
    ++attempts_;
    routePermille = std::clamp(routePermille, 0, 1000);
    routeMax_ = std::max(routeMax_, routePermille);
    ++routesSeen_;
    if (routes_.size() < kSample) routes_.push_back(routePermille);
    else if (const uint64_t k = next() % static_cast<uint64_t>(routesSeen_); k < kSample) routes_[static_cast<size_t>(k)] = routePermille;
    if (sections_ <= 0) return;
    const size_t s = static_cast<size_t>(std::clamp(section, 0, sections_ - 1));
    ++stopped_[s];
    if (broke) ++broken_[s];
}

TasAttemptWindow TasAttemptStats::take(int64_t startMs, int64_t endMs) {
    TasAttemptWindow w;
    w.sections = sections_;
    w.attempts = attempts_;
    w.finished = finished_;
    const int64_t span = std::max<int64_t>(0, endMs - startMs);
    auto placed = [&](TasAttemptWindow::Point p) { return TasAttemptWindow::Point{std::clamp<int64_t>(p.atMs - startMs, 0, span), p.timeMs}; };
    // A sample with its best: the best put back in place of its worst point when it was left out.
    auto withBest = [&](std::vector<TasAttemptWindow::Point> pts, TasAttemptWindow::Point best) {
        if (std::find(pts.begin(), pts.end(), best) == pts.end()) {
            auto worst = std::max_element(pts.begin(), pts.end(), [](const auto& a, const auto& b) { return a.timeMs < b.timeMs; });
            if (worst != pts.end()) *worst = best;
            else pts.push_back(best);
        }
        for (auto& p : pts) p = placed(p);
        std::stable_sort(pts.begin(), pts.end(), [](const auto& a, const auto& b) { return a.atMs < b.atMs; });
        return pts;
    };
    if (finished_ > 0) {
        std::vector<int64_t> t;
        for (const auto& p : times_) t.push_back(p.timeMs);
        std::sort(t.begin(), t.end());
        w.bestMs = best_;
        w.worstMs = worst_;
        w.medianMs = std::clamp(t[t.size() / 2], best_, worst_);
        w.finishes = withBest(times_, bestAt_);
    }
    for (Cp& c : cps_) {
        TasAttemptWindow::Checkpoint k;
        k.reached = std::min(c.reached, attempts_);
        if (k.reached > 0) {
            std::vector<int64_t> t;
            for (const auto& p : c.sample) t.push_back(p.timeMs);
            std::sort(t.begin(), t.end());
            k.bestMs = c.best;
            k.worstMs = c.worst;
            k.medianMs = std::clamp(t[t.size() / 2], c.best, c.worst);
            k.sample = withBest(c.sample, c.bestAt);
            if (static_cast<int64_t>(k.sample.size()) > k.reached) k.sample.resize(static_cast<size_t>(k.reached));
        }
        w.checkpoints.push_back(std::move(k));
        c = Cp{};
    }
    crossings_ = 0;
    if (std::all_of(w.checkpoints.begin(), w.checkpoints.end(), [](const auto& k) { return k.reached == 0; })) w.checkpoints.clear();
    if (!routes_.empty()) {
        std::vector<int> r = routes_;
        std::sort(r.begin(), r.end());
        w.routeMedian = r[r.size() / 2];
        w.routeMax = std::max(routeMax_, w.routeMedian);
    }
    w.stopped = stopped_;
    w.broken = broken_;
    // Without sections (a level the search could not cut): every attempt that did not finish is
    // nowhere in particular; the window still adds up.
    attempts_ = finished_ = best_ = worst_ = timesSeen_ = routesSeen_ = 0;
    routeMax_ = 0;
    times_.clear();
    routes_.clear();
    std::fill(stopped_.begin(), stopped_.end(), 0);
    std::fill(broken_.begin(), broken_.end(), 0);
    return w;
}

// ------------------------------------------------------------------ progress

std::optional<std::vector<int64_t>> tasSplitsFromJson(const Json& j, int64_t timeMs) {
    if (!j.is_array() || j.size() > static_cast<size_t>(TasAttemptWindow::kMaxSections)) return std::nullopt;
    std::vector<int64_t> out;
    int64_t last = 0;
    for (const Json& x : j) {
        if (!x.is_number_integer()) return std::nullopt;
        const int64_t v = x.get<int64_t>();
        if (v < 0 || v > 24 * 3600 * 1000LL || (timeMs > 0 && v > timeMs) || (v > 0 && v < last)) return std::nullopt;
        if (v > 0) last = v;
        out.push_back(v);
    }
    return out;
}

std::vector<int64_t> tasSegmentDeltas(const std::vector<int64_t>& oldSplits, int64_t oldMs, const std::vector<int64_t>& newSplits, int64_t newMs) {
    if (oldSplits.empty() || oldSplits.size() != newSplits.size() || oldMs <= 0 || newMs <= 0) return {};
    for (size_t k = 0; k < oldSplits.size(); ++k)
        if (oldSplits[k] <= 0 || newSplits[k] <= 0) return {};
    std::vector<int64_t> d;
    int64_t po = 0, pn = 0;
    for (size_t k = 0; k <= oldSplits.size(); ++k) {
        const int64_t o = k < oldSplits.size() ? oldSplits[k] : oldMs, n = k < newSplits.size() ? newSplits[k] : newMs;
        d.push_back((n - pn) - (o - po));
        po = o;
        pn = n;
    }
    return d;
}

std::string tasSegmentName(size_t k, size_t checkpoints) {
    const std::string from = k == 0 ? std::string("Départ") : "CP" + std::to_string(k);
    const std::string to = k >= checkpoints ? std::string("Arrivée") : "CP" + std::to_string(k + 1);
    return from + " → " + to;
}

Json TasProgress::toJson() const {
    Json strategiesJson = Json::array();
    for (const TasStrategy& s : strategies) strategiesJson.push_back({{"id", s.id}, {"timeMs", s.timeMs}, {"gainMs", s.gainMs}, {"wins", s.wins}});
    Json ws = Json::array();
    for (const TasAttemptWindow& w : windows) ws.push_back(w.toJson());
    Json cps = Json::array();
    for (const TasCheckpoint& c : checkpoints) cps.push_back({{"id", c.id}, {"label", c.label}});
    Json refs = Json::array();
    for (const Reference& r : guides) {
        refs.push_back({{"player", r.player}, {"timeMs", r.timeMs}, {"splits", r.splits}});
        if (r.oldVersion) refs.back()["oldVersion"] = true;
    }
    Json out = {{"format", kTasProgressFormat},
            {"phase", tasPhaseId(phase)},
            {"level", levelId},
            {"category", categoryId(category)},
            {"elapsedMs", elapsedMs},
            {"explored", explored},
            {"seedMs", seedMs},
            {"bestMs", bestMs},
            {"candidateMs", candidateMs},
            {"improvements", improvements},
            {"bestElapsedMs", bestElapsedMs},
            {"bestExplored", bestExplored},
            {"round", round},
            {"threads", threads},
            {"section", section},
            {"sections", sections},
            {"focusFirst", focusFirst},
            {"focusLast", focusLast},
            {"checkpoints", cps},
            {"bestSplits", bestSplits},
            {"bestSource", bestSource},
            {"verifying", verifying},
            {"guides", refs},
            {"sequence", sequence},
            {"message", message},
            {"windows", ws},
            {"strategies", strategiesJson},
            {"director", director},
            {"thoughts", [&] {
                 Json a = Json::array();
                 for (const TasThought& t : thoughts) a.push_back({{"atMs", t.atMs}, {"kind", t.kind}, {"code", t.code}, {"n", t.n}, {"s", t.s}});
                 return a;
             }()},
            {"workers", [&] {
                 Json a = Json::array();
                 for (const TasWorker& w : workers) {
                     Json x = {{"arm", w.arm}, {"first", w.first}, {"last", w.last}, {"attempts", w.attempts}};
                     if (w.live)
                         x.update({{"live", true}, {"clockMs", w.clockMs}, {"x", w.x}, {"y", w.y}, {"trying", w.trying.toJson()}, {"pathStep", w.pathStep}, {"path", w.path}});
                     if (w.advice > 0) x["advice"] = w.advice;
                     a.push_back(std::move(x));
                 }
                 return a;
             }()},
            {"memorySize", memorySize},
            {"memoryTop", memoryJson(memoryTop)},
            {"memoryHere", memoryJson(memoryHere)},
            {"seedSplits", seedSplits},
            {"anchors", [&] {
                 Json a = Json::array();
                 for (const TasAnchor& x : anchors)
                     a.push_back({{"clockMs", x.clockMs}, {"frame", x.frame}, {"x", x.x}, {"y", x.y}, {"section", x.section}, {"tried", x.tried},
                                  {"best", x.best.toJson()}, {"lead", x.lead}, {"joinFrame", x.joinFrame}, {"joinAt", x.joinAt}, {"gainMs", x.gainMs},
                                  {"leadThrough", x.leadThrough}, {"current", x.current}, {"advice", x.advice}, {"pathStep", x.pathStep}, {"path", x.path}});
                 return a;
             }()},
            {"spots", [&] {
                 // [frame, clockMs, x, y, section, searched, tried, lead] each (the census can be long).
                 Json a = Json::array();
                 for (const TasSpot& x : spots) a.push_back(Json::array({x.frame, x.clockMs, x.x, x.y, x.section, x.searched ? 1 : 0, x.tried, x.lead}));
                 return a;
             }()},
            {"sectionSpots", [&] {
                 Json a = Json::array();
                 for (const TasSectionSpots& x : sectionSpots) a.push_back(Json::array({x.found, x.searched}));
                 return a;
             }()},
            {"advice", [&] {
                 Json a = Json::array();
                 for (const TasAdviceState& x : advice)
                     a.push_back({{"id", x.id}, {"status", x.status}, {"kind", x.kind}, {"tried", x.tried}, {"total", x.total}, {"spots", x.spots},
                                  {"leadFrames", x.leadFrames}, {"foundMs", x.foundMs}, {"gainMs", x.gainMs}, {"verdict", x.verdict}, {"why", x.why}, {"cpuMs", x.cpuMs},
                                  {"workers", x.workers}, {"bestRunMs", x.bestRunMs}, {"clearBeforeMs", x.clearBeforeMs}, {"clearMs", x.clearMs},
                                  {"finishMs", x.finishMs}, {"ways", x.ways}, {"obeying", x.obeying}});
                 return a;
             }()},
            {"runsSequence", runsSequence},
            {"candidate", {{"seq", candidate.seq}, {"sections", candidate.sections}, {"clockMs", candidate.clockMs}, {"estimateMs", candidate.estimateMs},
                           {"leadMs", candidate.leadMs}, {"verified", candidate.verified}, {"source", candidate.source}, {"at", candidate.at},
                           {"splits", candidate.splits}}},
            {"sectionBests", [&] {
                 Json a = Json::array();
                 for (const TasSectionBest& b : sectionBests) a.push_back({{"ms", b.ms}, {"source", b.source}, {"round", b.round}});
                 return a;
             }()}};
    // 2.111 (a block of its own, written only when known).
    if (!sectionTheory.empty()) {
        Json a = Json::array();
        for (const TasSectionTheory& s : sectionTheory) {
            Json x = {{"theoreticalMs", s.theoreticalMs}};
            if (!s.diag.kind.empty()) {
                Json d = {{"kind", s.diag.kind}, {"text", s.diag.text}};
                if (s.diag.leadMs != 0) d["leadMs"] = s.diag.leadMs;
                if (s.diag.periodS > 0.0) d["periodS"] = s.diag.periodS;
                x["diag"] = std::move(d);
            }
            a.push_back(std::move(x));
        }
        out["sectionTheory"] = std::move(a);
    }
    if (theoreticalTotalMs > 0) out["theoreticalTotalMs"] = theoreticalTotalMs;
    if (search.prunedByBound > 0 || search.duplicates > 0 || search.triesPerSec > 0.0)
        out["search"] = {{"prunedByBound", search.prunedByBound}, {"duplicates", search.duplicates}, {"triesPerSec", search.triesPerSec}};
    if (!allocation.empty()) {
        Json a = Json::array();
        for (const TasAllocation& x : allocation) a.push_back({{"section", x.section}, {"trainers", x.trainers}, {"share", x.share}});
        out["allocation"] = std::move(a);
    }
    if (std::any_of(sectionTries.begin(), sectionTries.end(), [](int64_t n) { return n > 0; })) out["sectionTries"] = sectionTries;
    if (value) out["value"] = {{"samples", value->samples}, {"maeMs", value->maeMs}, {"p90Ms", value->p90Ms}, {"trainedAt", value->trainedAt}};
    if (assembly.on) {
        const TasAssembly& a = assembly;
        out["assembly"] = {{"pool", a.pool},
                           {"whole", a.whole},
                           {"sectionBestMs", a.sectionBestMs},
                           {"sumOfBestMs", a.sumOfBestMs},
                           {"bestWholeMs", a.bestWholeMs},
                           {"assembledMs", a.assembledMs},
                           {"sharedStates", a.sharedStates},
                           {"tried", {a.exactTried, a.raccordTried, a.repairTried}},
                           {"kept", {a.exactOk, a.raccordOk, a.repairOk}}};
        if (a.researchTried > 0)
            out["assembly"]["research"] = {{"tried", a.researchTried}, {"ahead", a.researchAhead}, {"kept", a.researchOk}, {"explored", a.researchExplored}};
        if (a.midFound > 0) out["assembly"]["mid"] = {{"found", a.midFound}, {"tried", a.midTried}, {"kept", a.midOk}};
    }
    return out;
}

std::optional<TasProgress> TasProgress::fromJson(const Json& j, std::string* error) {
    auto fail = [&](const char* why) -> std::optional<TasProgress> {
        if (error) *error = why;
        return std::nullopt;
    };
    if (!j.is_object()) return fail("pas un objet JSON");
    if (jstr(j, "format") != kTasProgressFormat) return fail("format inconnu");
    TasProgress p;
    if (!tasPhaseFromId(jstr(j, "phase"), p.phase)) return fail("phase inconnue");
    p.levelId = jstr(j, "level");
    if (p.levelId.empty()) return fail("niveau absent");
    if (!categoryFromId(jstr(j, "category"), p.category)) return fail("catégorie inconnue");
    auto count = [&](const char* k) { return std::max<int64_t>(0, jget<int64_t>(j, k, 0)); };
    p.elapsedMs = count("elapsedMs");
    p.explored = count("explored");
    p.seedMs = count("seedMs");
    p.bestMs = count("bestMs");
    p.candidateMs = count("candidateMs");
    p.improvements = std::max(0, jget<int>(j, "improvements", 0));
    p.bestElapsedMs = std::min(count("bestElapsedMs"), p.elapsedMs);
    p.bestExplored = std::min(count("bestExplored"), p.explored);
    p.round = std::max(0, jget<int>(j, "round", 0));
    p.threads = std::max(0, jget<int>(j, "threads", 0));
    p.sections = std::clamp(jget<int>(j, "sections", 0), 0, TasAttemptWindow::kMaxSections);
    p.section = std::clamp(jget<int>(j, "section", 0), 0, p.sections);
    // 2.98 (absent before: the whole level, no checkpoint named).
    p.focusFirst = std::clamp(jget<int>(j, "focusFirst", 0), 0, TasAttemptWindow::kMaxSections);
    p.focusLast = std::clamp(jget<int>(j, "focusLast", 0), p.focusFirst, TasAttemptWindow::kMaxSections);
    if (p.focusFirst == 0) p.focusLast = 0;
    if (const Json cps = jfield(j, "checkpoints", Json::array()); cps.is_array())
        for (const Json& c : cps) {
            if (p.checkpoints.size() >= static_cast<size_t>(TasAttemptWindow::kMaxSections) || !c.is_object()) break;
            TasCheckpoint k{jstr(c, "id"), jstr(c, "label")};
            if (k.id.size() > 64 || k.label.size() > 120) break;
            p.checkpoints.push_back(std::move(k));
        }
    // 2.99 (absent before: no splits, no source, no guide).
    if (auto sp = tasSplitsFromJson(jfield(j, "bestSplits", Json::array()), p.bestMs)) p.bestSplits = std::move(*sp);
    p.bestSource = jstr(j, "bestSource").substr(0, 16);
    p.verifying = jget<bool>(j, "verifying", false);
    if (const Json gs = jfield(j, "guides", Json::array()); gs.is_array())
        for (const Json& g : gs) {
            if (p.guides.size() >= kMaxReferences || !g.is_object()) break;
            Reference r;
            r.player = jstr(g, "player").substr(0, 64);
            r.timeMs = std::max<int64_t>(0, jget<int64_t>(g, "timeMs", 0));
            if (auto sp = tasSplitsFromJson(jfield(g, "splits", Json::array()), r.timeMs)) r.splits = std::move(*sp);
            r.oldVersion = jget<bool>(g, "oldVersion", false);
            p.guides.push_back(std::move(r));
        }
    p.sequence = count("sequence");
    // The windows: the consistent ones, in order, the last kMaxWindows.
    if (const Json ws = jfield(j, "windows", Json::array()); ws.is_array())
        for (const Json& x : ws)
            if (auto w = TasAttemptWindow::fromJson(x); w && (p.windows.empty() || w->id > p.windows.back().id)) p.windows.push_back(std::move(*w));
    if (p.windows.size() > kMaxWindows) p.windows.erase(p.windows.begin(), p.windows.end() - static_cast<std::ptrdiff_t>(kMaxWindows));
    // The portfolio's arms (absent before 2.99).
    if (const Json ss = jfield(j, "strategies", Json::array()); ss.is_array())
        for (const Json& x : ss) {
            if (p.strategies.size() >= TasStrategy::kMax || !x.is_object()) break;
            TasStrategy s;
            s.id = jstr(x, "id");
            if (s.id.empty() || s.id.size() > 32) break;
            s.timeMs = std::max<int64_t>(0, jget<int64_t>(x, "timeMs", 0));
            s.gainMs = std::max<int64_t>(0, jget<int64_t>(x, "gainMs", 0));
            s.wins = std::max(0, jget<int>(x, "wins", 0));
            p.strategies.push_back(std::move(s));
        }
    // The TAS's mind (absent before 2.101): every word and number bounded (the file is the tool's,
    // but only what is shown is trusted that far).
    p.director = jget<bool>(j, "director", false);
    if (const Json ts = jfield(j, "thoughts", Json::array()); ts.is_array())
        for (const Json& x : ts) {
            if (!x.is_object()) continue;
            TasThought t;
            t.atMs = std::max<int64_t>(0, jget<int64_t>(x, "atMs", 0));
            t.kind = shortText(jstr(x, "kind"), 16);
            t.code = shortText(jstr(x, "code"), 32);
            t.s = shortText(jstr(x, "s"), 120);
            if (t.kind.empty() || t.code.empty()) continue;
            if (const Json n = x.value("n", Json::array()); n.is_array())
                for (const Json& v : n) {
                    if (t.n.size() >= TasThought::kNumbers) break;
                    const double d = v.is_number() ? v.get<double>() : 0.0;
                    t.n.push_back(std::isfinite(d) ? std::clamp(d, -1.0e9, 1.0e9) : 0.0);
                }
            p.thoughts.push_back(std::move(t));
        }
    if (p.thoughts.size() > TasThought::kMax) p.thoughts.erase(p.thoughts.begin(), p.thoughts.end() - static_cast<std::ptrdiff_t>(TasThought::kMax));
    if (const Json ws2 = jfield(j, "workers", Json::array()); ws2.is_array())
        for (const Json& x : ws2) {
            if (p.workers.size() >= TasWorker::kMax || !x.is_object()) break;
            TasWorker w;
            w.arm = shortText(jstr(x, "arm"), 32);
            w.first = std::clamp(jget<int>(x, "first", 0), 0, TasAttemptWindow::kMaxSections);
            w.last = std::clamp(jget<int>(x, "last", -1), -1, TasAttemptWindow::kMaxSections);
            w.attempts = std::max<int64_t>(0, jget<int64_t>(x, "attempts", 0));
            // 2.104: the variation it plays now (absent before).
            w.live = jget<bool>(x, "live", false);
            if (w.live) {
                w.clockMs = std::clamp<int64_t>(jget<int64_t>(x, "clockMs", 0), 0, 24 * 3600000LL);
                w.x = std::clamp(jget<int>(x, "x", 0), -1000000, 1000000);
                w.y = std::clamp(jget<int>(x, "y", 0), -1000000, 1000000);
                w.trying = TasManeuver::fromJson(jfield(x, "trying", Json::object()));
                w.pathStep = std::clamp(jget<int>(x, "pathStep", TasAnchor::kPathStep), 1, 600);
                w.path = pathFrom(jfield(x, "path", Json::array()), TasAnchor::kPathMax);
            }
            w.advice = std::clamp(jget<int>(x, "advice", 0), 0, 1000000);
            p.workers.push_back(std::move(w));
        }
    p.memorySize = std::max<int64_t>(0, jget<int64_t>(j, "memorySize", 0));
    p.memoryTop = memoryFrom(jfield(j, "memoryTop", Json::array()), TasMemoryEntry::kMax);
    // 2.104 (absent before): the map of the training — every list bounded, every number clamped.
    p.memoryHere = memoryFrom(jfield(j, "memoryHere", Json::array()), TasMemoryEntry::kMaxHere);
    if (auto sp = tasSplitsFromJson(jfield(j, "seedSplits", Json::array()), p.seedMs)) p.seedSplits = std::move(*sp);
    auto clampInt = [](const Json& v, int lo, int hi) { return v.is_number() ? static_cast<int>(std::clamp<double>(v.get<double>(), lo, hi)) : 0; };
    if (const Json as = jfield(j, "anchors", Json::array()); as.is_array())
        for (const Json& x : as) {
            if (p.anchors.size() >= TasAnchor::kMax || !x.is_object()) break;
            TasAnchor a;
            a.clockMs = std::clamp<int64_t>(jget<int64_t>(x, "clockMs", 0), 0, 24 * 3600000LL);
            a.frame = std::clamp(jget<int>(x, "frame", 0), 0, 10000000);
            a.x = std::clamp(jget<int>(x, "x", 0), -1000000, 1000000);
            a.y = std::clamp(jget<int>(x, "y", 0), -1000000, 1000000);
            a.section = std::clamp(jget<int>(x, "section", 0), 0, TasAttemptWindow::kMaxSections - 1);
            a.tried = std::max<int64_t>(0, jget<int64_t>(x, "tried", 0));
            a.best = TasManeuver::fromJson(jfield(x, "best", Json::object()));
            a.lead = std::clamp(jget<int>(x, "lead", 0), 0, 1000000);
            a.joinFrame = std::clamp(jget<int>(x, "joinFrame", 0), 0, 10000000);
            a.joinAt = std::clamp(jget<int>(x, "joinAt", 0), 0, 10000000);
            a.gainMs = std::max<int64_t>(0, jget<int64_t>(x, "gainMs", 0));
            a.leadThrough = std::clamp(jget<int>(x, "leadThrough", 0), 0, TasAttemptWindow::kMaxSections);
            a.current = jget<bool>(x, "current", false);
            a.advice = std::clamp(jget<int>(x, "advice", 0), 0, 1000000);
            a.pathStep = std::clamp(jget<int>(x, "pathStep", TasAnchor::kPathStep), 1, 600);
            a.path = pathFrom(jfield(x, "path", Json::array()), TasAnchor::kPathMax);
            p.anchors.push_back(std::move(a));
        }
    if (const Json ss = jfield(j, "spots", Json::array()); ss.is_array())
        for (const Json& x : ss) {
            if (p.spots.size() >= TasSpot::kMax || !x.is_array() || x.size() != 8) break;
            TasSpot s;
            s.frame = clampInt(x[0], 0, 10000000);
            s.clockMs = x[1].is_number() ? std::clamp<int64_t>(x[1].get<int64_t>(), 0, 24 * 3600000LL) : 0;
            s.x = clampInt(x[2], -1000000, 1000000);
            s.y = clampInt(x[3], -1000000, 1000000);
            s.section = clampInt(x[4], 0, TasAttemptWindow::kMaxSections - 1);
            s.searched = clampInt(x[5], 0, 1) != 0;
            s.tried = x[6].is_number() ? std::max<int64_t>(0, x[6].get<int64_t>()) : 0;
            s.lead = clampInt(x[7], 0, 1000000);
            p.spots.push_back(s);
        }
    if (const Json cs = jfield(j, "sectionSpots", Json::array()); cs.is_array())
        for (const Json& x : cs) {
            if (p.sectionSpots.size() >= static_cast<size_t>(TasAttemptWindow::kMaxSections) || !x.is_array() || x.size() != 2) break;
            TasSectionSpots c{clampInt(x[0], 0, 100000), clampInt(x[1], 0, 100000)};
            c.searched = std::min(c.searched, c.found);
            p.sectionSpots.push_back(c);
        }
    if (const Json ad = jfield(j, "advice", Json::array()); ad.is_array())
        for (const Json& x : ad) {
            if (p.advice.size() >= TasAdviceState::kMax || !x.is_object()) break;
            TasAdviceState a;
            a.id = std::clamp(jget<int>(x, "id", 0), 0, 1000000);
            a.status = shortText(jstr(x, "status"), 16);
            a.kind = shortText(jstr(x, "kind"), 16);
            if (a.id <= 0 || (a.status != "queued" && a.status != "testing" && a.status != "done")) continue;
            a.tried = std::max<int64_t>(0, jget<int64_t>(x, "tried", 0));
            a.total = std::max<int64_t>(a.tried, jget<int64_t>(x, "total", 0));
            a.spots = std::clamp(jget<int>(x, "spots", 0), 0, 100000);
            a.leadFrames = std::clamp(jget<int>(x, "leadFrames", 0), 0, 1000000);
            a.foundMs = std::max<int64_t>(0, jget<int64_t>(x, "foundMs", 0));
            a.gainMs = std::max<int64_t>(0, jget<int64_t>(x, "gainMs", 0));
            a.verdict = shortText(jstr(x, "verdict"), 16);
            a.why = shortText(jstr(x, "why"), 16);
            a.cpuMs = std::max<int64_t>(0, jget<int64_t>(x, "cpuMs", 0));
            a.workers = std::clamp(jget<int>(x, "workers", 0), 0, 256);
            a.bestRunMs = std::clamp<int64_t>(jget<int64_t>(x, "bestRunMs", 0), 0, 360000000);
            a.clearBeforeMs = std::clamp<int64_t>(jget<int64_t>(x, "clearBeforeMs", 0), 0, 360000000);
            a.clearMs = std::clamp<int64_t>(jget<int64_t>(x, "clearMs", 0), 0, 360000000);
            a.finishMs = std::clamp<int64_t>(jget<int64_t>(x, "finishMs", 0), 0, 360000000);
            a.ways = std::clamp(jget<int>(x, "ways", 0), 0, 1000000);
            a.obeying = std::clamp(jget<int>(x, "obeying", 0), 0, a.ways);
            p.advice.push_back(std::move(a));
        }
    p.runsSequence = count("runsSequence");
    if (const Json c = jfield(j, "candidate", Json::object()); c.is_object()) {
        TasCandidate& k = p.candidate;
        k.seq = std::max<int64_t>(0, jget<int64_t>(c, "seq", 0));
        k.sections = std::clamp(jget<int>(c, "sections", 0), 0, 64);
        k.clockMs = std::clamp<int64_t>(jget<int64_t>(c, "clockMs", 0), 0, 360000000);
        k.estimateMs = std::clamp<int64_t>(jget<int64_t>(c, "estimateMs", 0), 0, 360000000);
        k.leadMs = std::clamp<int64_t>(jget<int64_t>(c, "leadMs", 0), -360000000, 360000000);
        k.verified = jget<bool>(c, "verified", false);
        k.source = shortText(jstr(c, "source"), 24);
        k.at = shortText(jstr(c, "at"), 32);
        if (const Json sp = jfield(c, "splits", Json::array()); sp.is_array())
            for (const Json& x : sp)
                if (x.is_number() && k.splits.size() < 64) k.splits.push_back(std::clamp<int64_t>(x.get<int64_t>(), 0, 360000000));
    }
    if (const Json sb = jfield(j, "sectionBests", Json::array()); sb.is_array())
        for (const Json& x : sb) {
            if (!x.is_object() || p.sectionBests.size() >= 64) break;
            p.sectionBests.push_back({std::clamp<int64_t>(jget<int64_t>(x, "ms", 0), 0, 360000000), shortText(jstr(x, "source"), 24),
                                      std::clamp(jget<int>(x, "round", 0), 0, 1000000)});
        }
    // 2.111 (all optional; an unknown diagnostic is left out, every number bounded).
    if (const Json st = jfield(j, "sectionTheory", Json::array()); st.is_array())
        for (const Json& x : st) {
            if (!x.is_object() || p.sectionTheory.size() >= 64) break;
            TasSectionTheory s;
            s.theoreticalMs = std::clamp<int64_t>(jget<int64_t>(x, "theoreticalMs", 0), 0, 360000000);
            if (const Json d = jfield(x, "diag", Json::object()); d.is_object()) {
                const std::string kind = jstr(d, "kind");
                for (const char* k : {kTasDiagAbsorbed, kTasDiagDeviated, kTasDiagOptimal, kTasDiagExploring, kTasDiagUntried})
                    if (kind == k) s.diag.kind = kind;
                if (!s.diag.kind.empty()) {
                    s.diag.text = shortText(jstr(d, "text"), 240);
                    s.diag.leadMs = std::clamp<int64_t>(jget<int64_t>(d, "leadMs", 0), -360000000, 360000000);
                    s.diag.periodS = std::clamp(jget<double>(d, "periodS", 0.0), 0.0, 3600.0);
                }
            }
            p.sectionTheory.push_back(std::move(s));
        }
    p.theoreticalTotalMs = std::clamp<int64_t>(jget<int64_t>(j, "theoreticalTotalMs", 0), 0, 360000000);
    if (const Json se = jfield(j, "search", Json::object()); se.is_object()) {
        p.search.prunedByBound = std::max<int64_t>(0, jget<int64_t>(se, "prunedByBound", 0));
        p.search.duplicates = std::max<int64_t>(0, jget<int64_t>(se, "duplicates", 0));
        p.search.triesPerSec = std::clamp(jget<double>(se, "triesPerSec", 0.0), 0.0, 1.0e9);
    }
    if (const Json al = jfield(j, "allocation", Json::array()); al.is_array())
        for (const Json& x : al) {
            if (!x.is_object() || p.allocation.size() >= TasAllocation::kMax) break;
            TasAllocation a;
            a.section = std::clamp(jget<int>(x, "section", 0), 0, 64);
            a.trainers = std::clamp(jget<int>(x, "trainers", 0), 0, 256);
            a.share = std::clamp(jget<double>(x, "share", 0.0), 0.0, 1.0);
            p.allocation.push_back(a);
        }
    if (const Json st = jfield(j, "sectionTries", Json::array()); st.is_array())
        for (const Json& x : st) {
            if (p.sectionTries.size() >= 64) break;
            p.sectionTries.push_back(x.is_number() ? std::clamp<int64_t>(x.get<int64_t>(), 0, int64_t(1) << 50) : 0);
        }
    if (const Json a = jfield(j, "assembly", Json()); a.is_object()) {
        TasAssembly& x = p.assembly;
        x.on = true;
        x.pool = std::clamp(jget<int>(a, "pool", 0), 0, 100000);
        x.whole = std::clamp(jget<int>(a, "whole", 0), 0, x.pool);
        if (const Json s = jfield(a, "sectionBestMs", Json::array()); s.is_array())
            for (const Json& t : s) {
                if (!t.is_number() || x.sectionBestMs.size() >= TasAssembly::kMaxSections) break;
                x.sectionBestMs.push_back(std::clamp<int64_t>(t.get<int64_t>(), 0, 360000000));
            }
        x.sumOfBestMs = std::clamp<int64_t>(jget<int64_t>(a, "sumOfBestMs", 0), 0, 360000000);
        x.bestWholeMs = std::clamp<int64_t>(jget<int64_t>(a, "bestWholeMs", 0), 0, 360000000);
        x.assembledMs = std::clamp<int64_t>(jget<int64_t>(a, "assembledMs", 0), 0, 360000000);
        x.sharedStates = std::clamp(jget<int>(a, "sharedStates", 0), 0, 1000000);
        auto three = [&](const char* key, int& e, int& r, int& z) {
            const Json v = jfield(a, key, Json::array());
            auto at = [&](size_t i) { return v.is_array() && i < v.size() && v[i].is_number_integer() ? std::clamp(v[i].get<int>(), 0, 100000000) : 0; };
            e = at(0), r = at(1), z = at(2);
        };
        three("tried", x.exactTried, x.raccordTried, x.repairTried);
        three("kept", x.exactOk, x.raccordOk, x.repairOk);
        if (const Json r = jfield(a, "research", Json()); r.is_object()) {
            x.researchTried = std::clamp(jget<int>(r, "tried", 0), 0, 100000000);
            x.researchAhead = std::clamp(jget<int>(r, "ahead", 0), 0, x.researchTried);
            x.researchOk = std::clamp(jget<int>(r, "kept", 0), 0, 100000000);
            x.researchExplored = std::clamp<int64_t>(jget<int64_t>(r, "explored", 0), 0, int64_t(1) << 50);
        }
        if (const Json m = jfield(a, "mid", Json()); m.is_object()) {
            x.midFound = std::clamp(jget<int>(m, "found", 0), 0, 100000000);
            x.midTried = std::clamp(jget<int>(m, "tried", 0), 0, 100000000);
            x.midOk = std::clamp(jget<int>(m, "kept", 0), 0, x.midTried);
        }
    }
    if (const Json v = jfield(j, "value", Json()); v.is_object()) {
        TasValue x;
        x.samples = std::clamp<int64_t>(jget<int64_t>(v, "samples", 0), 0, 1000000000);
        x.maeMs = std::clamp<int64_t>(jget<int64_t>(v, "maeMs", 0), 0, 3600000);
        x.p90Ms = std::clamp<int64_t>(jget<int64_t>(v, "p90Ms", 0), 0, 3600000);
        x.trainedAt = shortText(jstr(v, "trainedAt"), 32);
        p.value = x;
    }
    p.message = jstr(j, "message");
    if (p.message.size() > 400) {
        size_t n = 400;  // never in the middle of a UTF-8 character
        while (n > 0 && (static_cast<unsigned char>(p.message[n]) & 0xC0) == 0x80) --n;
        p.message.resize(n);
    }
    return p;
}

std::string tasSectionDiagText(const TasSectionDiag& d) {
    char b[240];
    const double lead = static_cast<double>(d.leadMs) / 1000.0;
    if (d.kind == kTasDiagAbsorbed) {
        if (d.periodS > 0.0)
            std::snprintf(b, sizeof b, "Avance de %.3f s perdue en attendant un élément mobile (cycle de %.2f s).", lead, d.periodS);
        else
            std::snprintf(b, sizeof b, "Avance de %.3f s perdue plus loin, en attendant.", lead);
        return b;
    }
    if (d.kind == kTasDiagDeviated) {
        if (d.leadMs > 0) {
            std::snprintf(b, sizeof b, "Avance de %.3f s, mais la sortie diffère de la meilleure course : pas encore de rendez-vous.", lead);
            return b;
        }
        return "La sortie diffère de la meilleure course : pas encore de rendez-vous.";
    }
    if (d.kind == kTasDiagOptimal) return "Proche de son plancher.";
    if (d.kind == kTasDiagExploring) return "En cours d'exploration.";
    if (d.kind == kTasDiagUntried) return "Pas encore essayée.";
    return {};
}

std::string tasSectionDiagLabel(const std::string& kind) {
    if (kind == kTasDiagAbsorbed) return "absorbée";
    if (kind == kTasDiagDeviated) return "déviée";
    if (kind == kTasDiagOptimal) return "optimale";
    if (kind == kTasDiagExploring) return "en exploration";
    if (kind == kTasDiagUntried) return "pas essayée";
    return {};
}

std::string tasStrategyLabel(const std::string& id) {
    if (id == "beam") return "faisceau";
    if (id == "explore") return "exploration";
    if (id == "timing") return "polissage";
    if (id == "refine") return "affinage";
    if (id == "planner") return "planificateur";
    if (id == "guides") return "guides";
    if (id == "phase") return "réalignement de phase";
    if (id == "trajectory") return "trajectoires";
    if (id == "advice") return "conseils";
    if (id == "branch") return "branche";
    if (id == "best") return "meilleure course";
    if (id == "guide") return "guide";
    if (id == "splice") return "assemblage";
    if (id == "polish") return "affinage";
    if (id == "rendezvous") return "rendez-vous";
    if (id == "side") return "autre section";
    if (id == "assembly") return "assemblage des sections";
    if (id == "wait") return "attentes devant un mécanisme";
    if (id == "arena") return "planificateur d'arène";
    if (id == "platform") return "plans d'embarquement";
    if (id == "route") return "graphe des routes";
    return id;
}

fs::path tasCandidateFileFor(const fs::path& progressFile) {
    fs::path p = progressFile;
    return p.replace_extension(".candidate.cprz");
}

std::string tasFoundByText(const std::vector<TasStrategy>& s) {
    std::string list;
    for (const TasStrategy& x : s)
        if (x.wins > 0) list += (list.empty() ? "" : " · ") + tasStrategyLabel(x.id) + " " + std::to_string(x.wins);
    return list.empty() ? std::string() : "Trouvé par : " + list;
}

std::string tasTimeShareText(const std::vector<TasStrategy>& s) {
    int64_t total = 0;
    for (const TasStrategy& x : s) total += x.timeMs;
    if (total <= 0) return {};
    std::string list;
    for (const TasStrategy& x : s)
        if (x.timeMs > 0) list += (list.empty() ? "" : " · ") + tasStrategyLabel(x.id) + " " + std::to_string((x.timeMs * 100 + total / 2) / total) + " %";
    return "Part du temps : " + list;
}

std::optional<TasProgress> TasProgress::parse(const std::string& text, std::string* error) {
    Json j = Json::parse(text, nullptr, false);
    if (j.is_discarded()) {
        if (error) *error = "JSON invalide";
        return std::nullopt;
    }
    return fromJson(j, error);
}

}  // namespace cosmic

namespace cosmic {

namespace {

double num(const TasThought& t, size_t i) { return i < t.n.size() ? t.n[i] : 0.0; }

}  // namespace

std::string tasThoughtText(const TasThought& t) {
    char b[400];
    const std::string& c = t.code;
    if (c == "spot") {
        std::snprintf(b, sizeof b, "À x %.0f (%.3f s), la course perd %.2f s de vitesse : j'essaie toutes les trajectoires de ce passage.", num(t, 1), num(t, 0),
                      num(t, 2));
    } else if (c == "no_gain") {
        std::snprintf(b, sizeof b, "À x %.0f : %.0f variations essayées, aucune ne rejoint la course plus tôt.", num(t, 0), num(t, 1));
    } else if (c == "places_done") {
        std::snprintf(b, sizeof b, "Tous les passages de la course en %.3f s ont été cherchés.", num(t, 0));
    } else if (c == "recall") {
        std::snprintf(b, sizeof b, "J'ai déjà fait cette configuration de saut (obstacle de %.0f px, élan %.0f px/s) : je l'applique à x %.0f sans tout réessayer.",
                      num(t, 1), num(t, 2), num(t, 0));
    } else if (c == "recall_miss") {
        std::snprintf(b, sizeof b, "Configuration déjà vue à x %.0f (obstacle de %.0f px), mais sa suite de touches ne rejoint pas la course ici : je cherche à nouveau.",
                      num(t, 0), num(t, 1));
    } else if (c == "learn") {
        std::snprintf(b, sizeof b, "Je retiens cette configuration (obstacle de %.0f px à %.0f px, élan %.0f px/s) : %.3f s d'avance.", num(t, 0), num(t, 1), num(t, 2),
                      num(t, 3));
    } else if (c == "trajectory") {
        // One sentence per shape (the dictionary translates whole sentences).
        const int press = static_cast<int>(num(t, 2)), hold = static_cast<int>(num(t, 3)), second = static_cast<int>(num(t, 4)), hold2 = static_cast<int>(num(t, 5));
        if (hold < 0)
            std::snprintf(b, sizeof b, "Trajectoire trouvée à x %.0f : %.3f s gagnées (saut à +%d images tenu jusqu'au bout).", num(t, 1), num(t, 0), press);
        else if (second < 0)
            std::snprintf(b, sizeof b, "Trajectoire trouvée à x %.0f : %.3f s gagnées (saut à +%d images tenu %d images).", num(t, 1), num(t, 0), press, hold);
        else if (hold2 < 0)
            std::snprintf(b, sizeof b, "Trajectoire trouvée à x %.0f : %.3f s gagnées (saut à +%d tenu %d images, double saut à +%d tenu jusqu'au bout).", num(t, 1), num(t, 0),
                          press, hold, second);
        else
            std::snprintf(b, sizeof b, "Trajectoire trouvée à x %.0f : %.3f s gagnées (saut à +%d tenu %d images, double saut à +%d tenu %d images).", num(t, 1), num(t, 0), press,
                          hold, second, hold2);
    } else if (c == "lead") {
        std::snprintf(b, sizeof b, "Le passage de x %.0f donne %.3f s d'avance jusqu'au CP%.0f, mais la suite de la course ne tient plus : une branche le gardera.",
                      num(t, 2), num(t, 0), num(t, 1));
    } else if (c == "branch") {
        std::snprintf(b, sizeof b, "Branche : je garde le début jusqu'au CP%.0f (%.3f s d'avance) et j'entraîne la suite.", num(t, 0), num(t, 1));
    } else if (c == "plan_places_left") {
        const int traj = static_cast<int>(num(t, 0)), expl = static_cast<int>(num(t, 1));
        if (expl > 0 && traj > 1) std::snprintf(b, sizeof b, "Il reste des passages à chercher : %d cœurs aux trajectoires, 1 à l'exploration.", traj);
        else if (expl > 0) std::snprintf(b, sizeof b, "Il reste des passages à chercher : 1 cœur aux trajectoires, 1 à l'exploration.");
        else if (traj > 1) std::snprintf(b, sizeof b, "Il reste des passages à chercher : les trajectoires sur %d cœurs.", traj);
        else std::snprintf(b, sizeof b, "Il reste des passages à chercher : les trajectoires sur 1 cœur.");
    } else if (c == "improve_apply") {
        // 2.104: an improved configuration of the memory applied where the best run uses its older maneuver.
        std::snprintf(b, sizeof b, "La configuration n°%d a été améliorée (+%.3f s) : je l'applique d'abord là où la meilleure course l'utilise.", static_cast<int>(num(t, 0)),
                      num(t, 1));
    } else if (c == "improve_applied") {
        std::snprintf(b, sizeof b, "Configuration n°%d appliquée : une course %.3f s plus rapide, je la vérifie.", static_cast<int>(num(t, 0)), num(t, 1));
    } else if (c == "improve_lead") {
        std::snprintf(b, sizeof b,
                      "Configuration n°%d appliquée : elle rejoint la course %.3f s plus tôt mais la suite ne tient pas jusqu'à l'arrivée ; l'avance est proposée au directeur pour une branche.",
                      static_cast<int>(num(t, 0)), num(t, 1));
    } else if (c == "improve_nothing") {
        std::snprintf(b, sizeof b, "Configuration n°%d : la nouvelle manœuvre ne fait rien gagner à cet endroit de la course, je la laisse telle quelle.",
                      static_cast<int>(num(t, 0)));
    } else if (c == "improve_given_up") {
        // 2.106: three trainings applied it there without a faster verified run: given up (the alarm off).
        std::snprintf(b, sizeof b,
                      "Configuration n°%d : essayée %d fois sans gain à cet endroit de la course, je ne l'y applique plus (« Réessayer » sur sa ligne la relance).",
                      static_cast<int>(num(t, 0)), static_cast<int>(num(t, 1)));
    } else if (c == "target_plan") {
        // 2.106 (docs/TAS.md « Priorités dans une arène »): the best run's arena, then the beam with the priority.
        const int id = static_cast<int>(num(t, 0)), section = static_cast<int>(num(t, 1)), rank = static_cast<int>(num(t, 3)), wave = static_cast<int>(num(t, 4));
        if (rank > 0)
            std::snprintf(b, sizeof b,
                          "Conseil %d reçu : la meilleure course tue %s à %.3f s (%d sur %d de sa vague) et vide l'arène à %.3f s ; je cherche la section %d avec cette priorité sur un cœur.",
                          id, t.s.c_str(), num(t, 2), rank, wave, num(t, 5), section);
        else
            std::snprintf(b, sizeof b, "Conseil %d reçu : la meilleure course vide l'arène à %.3f s ; je cherche la section %d avec la priorité sur %s, sur un cœur.", id,
                          num(t, 5), section, t.s.c_str());
    } else if (c == "target_tested") {
        const int id = static_cast<int>(num(t, 0)), obeying = static_cast<int>(num(t, 7));
        if (num(t, 1) > 0.0)
            std::snprintf(b, sizeof b, "Conseil %d testé : avec la priorité sur %s, une course %.3f s plus rapide (arène vidée à %.3f s au lieu de %.3f s), je la vérifie.", id,
                          t.s.c_str(), num(t, 1), num(t, 3), num(t, 4));
        else if (num(t, 2) > 0.0)
            std::snprintf(b, sizeof b,
                          "Conseil %d testé : %d chemins font ce qu'il demande pour %s ; le plus rapide vide l'arène à %.3f s (meilleure course : %.3f s) et finit en %.3f s, pas plus vite que %.3f s : aucun gain.",
                          id, obeying, t.s.c_str(), num(t, 3), num(t, 4), num(t, 5), num(t, 6));
        else
            std::snprintf(b, sizeof b, "Conseil %d testé : aucun chemin par la section ne fait ce qu'il demande pour %s : aucun gain.", id, t.s.c_str());
    } else if (c == "target_none") {
        const int id = static_cast<int>(num(t, 0));
        if (t.s == "no_arena") std::snprintf(b, sizeof b, "Conseil %d reçu : cet ennemi n'est dans aucune arène que la meilleure course combat, rien à chercher.", id);
        else std::snprintf(b, sizeof b, "Conseil %d reçu : pas de meilleure course à partir de laquelle chercher.", id);
    } else if (c == "frontier") {
        // 2.106 (docs/TAS.md « Le front »): every essayeur on the same section, the earliest with potential.
        const int k = static_cast<int>(num(t, 0)), n = static_cast<int>(num(t, 1)), cores = static_cast<int>(num(t, 2)), pass = static_cast<int>(num(t, 3));
        char sec[48];
        if (n <= 1) std::snprintf(sec, sizeof sec, "DÉPART → ARRIVÉE");
        else if (k <= 1) std::snprintf(sec, sizeof sec, "DÉPART → CP%d", 1);
        else if (k >= n) std::snprintf(sec, sizeof sec, "CP%d → ARRIVÉE", n - 1);
        else std::snprintf(sec, sizeof sec, "CP%d → CP%d", k - 1, k);
        if (num(t, 4) > 0.0)
            std::snprintf(b, sizeof b, "Front : %s, %d essayeurs (passe %d) ; amélioration adoptée −%.3f s, on poursuit jusqu'à l'arrivée.", sec, cores, pass, num(t, 4));
        else
            std::snprintf(b, sizeof b, "Front : %s, %d essayeurs (passe %d), depuis la meilleure course.", sec, cores, pass);
    } else if (c == "threads") {
        // 2.109: the essayeurs changed live.
        std::snprintf(b, sizeof b, "Essayeurs : %d → %d, dès ce tour (rien de ce qui a été trouvé n'est perdu).", static_cast<int>(num(t, 0)), static_cast<int>(num(t, 1)));
    } else if (c == "absorbed") {
        std::snprintf(b, sizeof b,
                      "Section %d : une arrivée %.3f s plus tôt ne gagne rien à l'arrivée (absorbée plus loin : plateforme, cycle ou attente) ; ce n'est pas une amélioration.",
                      static_cast<int>(num(t, 0)), num(t, 1));
    } else if (c == "wait" || c == "wait_none" || c == "wait_seen" || c == "wait_gain" || c == "wait_lead" || c == "wait_focus") {
        // 2.118 (docs/TAS.md « Les attentes devant un mécanisme »): the best run waits before a mechanism. `s`: its kind,
        // its object, the power that acts on it (« receptor|o172|Onde énergétique »); one sentence per case.
        std::string kind, object, power;
        {
            const size_t p1 = t.s.find('|'), p2 = p1 == std::string::npos ? p1 : t.s.find('|', p1 + 1);
            kind = t.s.substr(0, p1);
            object = p1 == std::string::npos ? std::string() : t.s.substr(p1 + 1, p2 == std::string::npos ? std::string::npos : p2 - p1 - 1);
            power = p2 == std::string::npos ? std::string() : t.s.substr(p2 + 1);
        }
        const int section = static_cast<int>(num(t, 1));
        if (c == "wait") {
            if (kind == "lever")
                std::snprintf(b, sizeof b, "La meilleure course attend %.1f s devant le levier %s (section %d) : je l'essaie actionné plus tôt, dès %.3f s.", num(t, 0),
                              object.c_str(), section, num(t, 3));
            else
                std::snprintf(b, sizeof b, "La meilleure course attend %.1f s devant le récepteur %s (section %d) : j'essaie %s plus tôt, dès %.3f s.", num(t, 0),
                              object.c_str(), section, power.c_str(), num(t, 3));
        } else if (c == "wait_none") {
            if (kind == "lever")
                std::snprintf(b, sizeof b, "La meilleure course attend %.1f s devant le levier %s (section %d), mais l'actionner plus tôt ne l'ouvre pas plus tôt.",
                              num(t, 0), object.c_str(), section);
            else
                std::snprintf(b, sizeof b, "La meilleure course attend %.1f s devant le récepteur %s (section %d), mais aucun pouvoir tiré plus tôt ne l'allume.",
                              num(t, 0), object.c_str(), section);
        } else if (c == "wait_seen") {
            if (kind == "platform")
                std::snprintf(b, sizeof b, "La meilleure course attend %.1f s la plateforme mobile %s (section %d).", num(t, 0), object.c_str(), section);
            else
                std::snprintf(b, sizeof b, "La meilleure course attend %.1f s devant la porte %s (section %d).", num(t, 0), object.c_str(), section);
        } else if (c == "wait_gain") {
            if (kind == "lever")
                std::snprintf(b, sizeof b, "Levier %s actionné plus tôt (%.3f s au lieu de %.3f s) : la course finit en %.3f s, je la vérifie.", object.c_str(),
                              num(t, 3), num(t, 4), num(t, 2));
            else
                std::snprintf(b, sizeof b, "Récepteur %s allumé plus tôt (%.3f s au lieu de %.3f s) : la course finit en %.3f s, je la vérifie.", object.c_str(),
                              num(t, 3), num(t, 4), num(t, 2));
        } else if (c == "wait_lead") {
            if (kind == "lever")
                std::snprintf(b, sizeof b,
                              "Levier %s actionné plus tôt : la course rejoint la meilleure course %.1f s plus tôt, mais sa suite ne tient pas ; je cherche la section %d depuis là.",
                              object.c_str(), num(t, 2), section);
            else
                std::snprintf(b, sizeof b,
                              "Récepteur %s allumé plus tôt : la course rejoint la meilleure course %.1f s plus tôt, mais sa suite ne tient pas ; je cherche la section %d depuis là.",
                              object.c_str(), num(t, 2), section);
        } else if (kind == "lever") {
            std::snprintf(b, sizeof b, "Ce tour cherche la section %d, où la meilleure course attend %.1f s devant le levier %s (%d chemins en l'actionnant plus tôt).",
                          section, num(t, 0), object.c_str(), static_cast<int>(num(t, 2)));
        } else {
            std::snprintf(b, sizeof b, "Ce tour cherche la section %d, où la meilleure course attend %.1f s devant le récepteur %s (%d chemins avec le pouvoir plus tôt).",
                          section, num(t, 0), object.c_str(), static_cast<int>(num(t, 2)));
        }
    } else if (c == "arena_seen" || c == "arena_gain" || c == "arena_focus") {
        // 2.119 (docs/TAS.md « Le planificateur d'arène »): the best run's arena, its fight planned. `s`: the arena's object,
        // then (arena_seen) the order of the targets of the fastest plan (« o201|weakest »); one sentence per case.
        const size_t bar = t.s.find('|');
        std::string zone = t.s.substr(0, bar);
        const std::string order = bar == std::string::npos ? std::string() : t.s.substr(bar + 1);
        if (zone == "arena") zone = order;  // (arena_focus: « arena|o201 », the round's plan)
        const int section = static_cast<int>(num(t, 1));
        if (c == "arena_seen") {
            const char* how = order == "weakest"   ? "le plus faible d'abord"
                              : order == "flyers"  ? "les volants d'abord"
                              : order == "walkers" ? "ceux qui marchent d'abord"
                              : order == "left"    ? "de gauche à droite"
                              : order == "right"   ? "de droite à gauche"
                                                   : "le plus proche d'abord";
            const int foes = static_cast<int>(num(t, 2));
            if (num(t, 4) >= 0.0 && foes == 1)
                std::snprintf(b, sizeof b,
                              "La meilleure course passe %.1f s dans l'arène %s (section %d, un seul ennemi), dont %.1f s sans assez d'énergie pour un tir ; le "
                              "combat planifié la vide en %.1f s.",
                              num(t, 0), zone.c_str(), section, num(t, 3), num(t, 4));
            else if (num(t, 4) >= 0.0)
                std::snprintf(b, sizeof b,
                              "La meilleure course passe %.1f s dans l'arène %s (section %d, %d ennemis), dont %.1f s sans assez d'énergie pour un tir ; le combat "
                              "planifié (%s) la vide en %.1f s.",
                              num(t, 0), zone.c_str(), section, foes, num(t, 3), how, num(t, 4));
            else if (foes == 1)
                std::snprintf(b, sizeof b,
                              "La meilleure course passe %.1f s dans l'arène %s (section %d, un seul ennemi), dont %.1f s sans assez d'énergie pour un tir ; le "
                              "combat planifié ne la vide pas.",
                              num(t, 0), zone.c_str(), section, num(t, 3));
            else
                std::snprintf(b, sizeof b,
                              "La meilleure course passe %.1f s dans l'arène %s (section %d, %d ennemis), dont %.1f s sans assez d'énergie pour un tir ; le combat "
                              "planifié ne la vide pas.",
                              num(t, 0), zone.c_str(), section, foes, num(t, 3));
        } else if (c == "arena_gain") {
            std::snprintf(b, sizeof b, "Arène %s vidée en %.3f s au lieu de %.3f s par le combat planifié : la course finit en %.3f s, je la vérifie.", zone.c_str(),
                          num(t, 0), num(t, 3), num(t, 2));
        } else {
            std::snprintf(b, sizeof b,
                          "Ce tour cherche la section %d, où la meilleure course passe %.1f s dans l'arène %s : le combat planifié la vide en %.1f s (%d chemins "
                          "pour le faisceau).",
                          section, num(t, 0), zone.c_str(), num(t, 3), static_cast<int>(num(t, 2)));
        }
    } else if (c == "platform_seen" || c == "platform_gain" || c == "platform_focus") {
        // 2.120 (docs/TAS.md « Les plateformes et l'horloge des zones »): the best run loses time among a zone's moving
        // platforms; the boarding planner's plans through them. One sentence per case.
        const int section = static_cast<int>(num(t, 1));
        if (c == "platform_seen")
            std::snprintf(b, sizeof b, "La meilleure course perd %.1f s aux plateformes mobiles de la section %d (%.1f s à les attendre, %.1f s tombée ou à remonter).",
                          num(t, 0), section, num(t, 2), num(t, 3));
        else if (c == "platform_gain")
            std::snprintf(b, sizeof b, "Plateformes mobiles de la section %d passées %.3f s plus tôt par un plan d'embarquement : la course finit en %.3f s, je la vérifie.",
                          section, num(t, 0), num(t, 2));
        else
            std::snprintf(b, sizeof b,
                          "Ce tour cherche la section %d, où la meilleure course perd %.1f s aux plateformes mobiles : un plan d'embarquement les passe %.1f s plus tôt "
                          "(%d chemins pour le faisceau).",
                          section, num(t, 0), num(t, 3), static_cast<int>(num(t, 2)));
    } else if (c == "route_seen" || c == "route_gain" || c == "route_focus") {
        // 2.121 (docs/TAS.md « Le graphe de routes »): the route graph's fastest itinerary through a section of the best run
        // (the places where Nova can stand, joined by the moves of her real physics), played in the real game. One sentence
        // per case.
        const int section = static_cast<int>(num(t, 1));
        if (c == "route_seen")
            std::snprintf(b, sizeof b,
                          "Le graphe des routes traverse la section %d en %.1f s (la meilleure course : %.1f s) ; %d itinéraires par d'autres sols.", section,
                          num(t, 0), num(t, 2), static_cast<int>(num(t, 3)));
        else if (c == "route_gain")
            std::snprintf(b, sizeof b, "Section %d finie %.3f s plus tôt en suivant le graphe des routes : la course finit en %.3f s, je la vérifie.", section,
                          num(t, 0), num(t, 2));
        else
            std::snprintf(b, sizeof b,
                          "Ce tour cherche la section %d (%.1f s dans la meilleure course) : un itinéraire du graphe des routes la finit en %.1f s dans le jeu "
                          "(%d chemins pour le faisceau).",
                          section, num(t, 0), num(t, 3), static_cast<int>(num(t, 2)));
    } else if (c == "rendezvous") {
        // 2.111 (docs/TAS.md « Le rendez-vous »): an early arrival steered back onto the best run.
        if (num(t, 3) > 0.0)
            std::snprintf(b, sizeof b, "Section %d : l'arrivée %.3f s plus tôt rejoint la meilleure course (%.3f s d'avance au rendez-vous) et finit en %.3f s.",
                          static_cast<int>(num(t, 0)), num(t, 1), num(t, 2), num(t, 3));
        else
            std::snprintf(b, sizeof b,
                          "Section %d : l'arrivée %.3f s plus tôt rejoint la meilleure course (%.3f s d'avance au rendez-vous), mais sa suite ne finit pas plus tôt : avance absorbée.",
                          static_cast<int>(num(t, 0)), num(t, 1), num(t, 2));
    } else if (c == "rendezvous_miss") {
        std::snprintf(b, sizeof b, "Section %d : l'arrivée %.3f s plus tôt ne rejoint pas la meilleure course (au plus près, place et vitesse : %.0f) ; sa sortie est autre.",
                      static_cast<int>(num(t, 0)), num(t, 1), num(t, 2));
    } else if (c == "share") {
        // 2.111 (docs/TAS.md « Le partage des essayeurs »): the front keeps priority, another section gets a share.
        std::snprintf(b, sizeof b, "Partage : %d essayeur(s) sur le front (section %d), %d sur la section %d, qui vaut le plus de temps après lui.",
                      static_cast<int>(num(t, 1)), static_cast<int>(num(t, 0)), static_cast<int>(num(t, 3)), static_cast<int>(num(t, 2)));
    } else if (c == "focus_lead") {
        // 2.106: an improvement of a section that does not carry to the exit: the essayeurs carry it to the finish.
        std::snprintf(b, sizeof b, "Section %d améliorée de %.3f s mais la suite ne tient pas : je concentre les essayeurs sur la suite, depuis là jusqu'à l'arrivée.",
                      static_cast<int>(num(t, 0)), num(t, 1));
    } else if (c == "focus_asked") {
        std::snprintf(b, sizeof b, "Demande reçue : les essayeurs se concentrent sur la section %d dès le tour suivant.", static_cast<int>(num(t, 0)));
    } else if (c == "plan_advice") {
        std::snprintf(b, sizeof b, "Un conseil attend : je lui donne un cœur en priorité.");
    } else if (c == "plan_after_gain") {
        std::snprintf(b, sizeof b, "Course plus rapide : je l'affine sur les %.0f cœurs.", num(t, 0));
    } else if (c == "plan_bandit") {
        const std::string arm = tasStrategyLabel(t.s.substr(0, t.s.find(':')));
        std::snprintf(b, sizeof b, "Je donne le travail à « %s » (%.0f %% du temps jusqu'ici, pour ce qu'elle a gagné).", arm.c_str(), num(t, 0));
    } else if (c == "verified") {
        std::snprintf(b, sizeof b, "Vérifiée dans le vrai jeu : %.3f s.", num(t, 0));
    } else if (c == "clip") {
        std::snprintf(b, sizeof b, "Course de %.3f s refusée : Nova passe à travers un solide à %.3f s.", num(t, 1), num(t, 0));
    } else if (c == "advice_received") {
        // 2.104 (docs/TAS.md « Conseiller l'IA »): an advice of the administrator, its anchor points, its variations.
        const int id = static_cast<int>(num(t, 0)), spots = static_cast<int>(num(t, 1)), total = static_cast<int>(num(t, 2));
        if (spots > 1)
            std::snprintf(b, sizeof b, "Conseil %d reçu : %d points d'accroche dans le cadre, %d variations à essayer sur un cœur en priorité.", id, spots, total);
        else
            std::snprintf(b, sizeof b, "Conseil %d reçu : 1 point d'accroche dans le cadre, %d variations à essayer sur un cœur en priorité.", id, total);
    } else if (c == "advice_none") {
        const int id = static_cast<int>(num(t, 0));
        if (t.s == "no_power") std::snprintf(b, sizeof b, "Conseil %d reçu : Nova n'a pas ce pouvoir dans le cadre, rien à essayer.", id);
        else std::snprintf(b, sizeof b, "Conseil %d reçu : la meilleure course n'a aucun point d'accroche dans le cadre, rien à essayer.", id);
    } else if (c == "advice_tested") {
        const int id = static_cast<int>(num(t, 0)), tried = static_cast<int>(num(t, 1));
        if (num(t, 3) > 0.0)
            std::snprintf(b, sizeof b, "Conseil %d testé : %d variations, une course %.3f s plus rapide, je la vérifie jusqu'à l'arrivée.", id, tried, num(t, 3));
        else if (num(t, 2) > 0.0)
            std::snprintf(b, sizeof b, "Conseil %d testé : %d variations, la meilleure rejoint la course %.3f s plus tôt mais l'avance ne tient pas jusqu'à l'arrivée.", id,
                          tried, num(t, 2));
        else
            std::snprintf(b, sizeof b, "Conseil %d testé : %d variations, aucune ne rejoint la course plus tôt.", id, tried);
    } else if (c == "advice_splice") {
        std::snprintf(b, sizeof b, "Conseil %d reçu : raccorder la course de départ à la section %d, au début du tour suivant.", static_cast<int>(num(t, 0)),
                      static_cast<int>(num(t, 1)));
    } else if (c == "advice_spliced") {
        const int id = static_cast<int>(num(t, 0));
        if (num(t, 2) > 0.0)
            std::snprintf(b, sizeof b, "Conseil %d testé : le raccord avec la course de départ finit en %.3f s, %.3f s plus vite, je le vérifie.", id, num(t, 1), num(t, 2));
        else if (num(t, 1) > 0.0)
            std::snprintf(b, sizeof b, "Conseil %d testé : le raccord avec la course de départ finit en %.3f s, pas plus vite que la meilleure course.", id, num(t, 1));
        else
            std::snprintf(b, sizeof b, "Conseil %d testé : le raccord avec la course de départ ne finit pas la catégorie.", id);
    } else {
        return {};
    }
    return b;
}

std::string tasManeuverText(const TasManeuver& m) {
    std::vector<std::string> parts;
    char b[160];
    if (m.slideAt >= 0) {
        std::snprintf(b, sizeof b, "glissade à +%d", m.slideAt);
        parts.push_back(b);
    }
    if (m.pressAt >= 0) {
        if (m.drop) std::snprintf(b, sizeof b, "descente à travers la plateforme à +%d", m.pressAt);
        else if (m.hold <= 0) std::snprintf(b, sizeof b, "saut à +%d tenu jusqu'au bout", m.pressAt);
        else if (m.hold == 1) std::snprintf(b, sizeof b, "saut à +%d tenu 1 image", m.pressAt);
        else std::snprintf(b, sizeof b, "saut à +%d tenu %d images", m.pressAt, m.hold);
        parts.push_back(b);
        if (m.gap >= 0 && m.hold > 0) {
            if (m.hold2 <= 0) std::snprintf(b, sizeof b, "second appui %d images après, tenu jusqu'au bout", m.gap);
            else if (m.hold2 == 1) std::snprintf(b, sizeof b, "second appui %d images après, tenu 1 image", m.gap);
            else std::snprintf(b, sizeof b, "second appui %d images après, tenu %d images", m.gap, m.hold2);
            parts.push_back(b);
        }
    } else if (m.slideAt < 0 && m.power.empty()) {
        parts.push_back("sans saut");
    }
    if (!m.power.empty() && m.keyAt >= 0) {
        // The power's id as the tool names it (its name in the game is the screen's: tasPowerName).
        if (m.keyHold > 1) std::snprintf(b, sizeof b, "pouvoir à +%d tenu %d images", m.keyAt, m.keyHold);
        else std::snprintf(b, sizeof b, "pouvoir à +%d", m.keyAt);
        parts.push_back(b);
    }
    if (m.momentum) parts.push_back("direction lâchée en l'air");
    if (m.fastFall) parts.push_back("chute rapide");
    if (m.dir < 0) parts.push_back("vers la gauche");
    std::string out;
    for (const std::string& p : parts) out += (out.empty() ? "" : " · ") + p;
    return out;
}

Json TasManeuver::toJson() const {
    Json j = Json::object();
    if (dir < 0) j["dir"] = -1;
    if (momentum) j["momentum"] = true;
    if (fastFall) j["fastFall"] = true;
    if (drop) j["drop"] = true;
    if (slideAt >= 0) j["slideAt"] = slideAt;
    if (pressAt >= 0) {
        j["pressAt"] = pressAt;
        j["hold"] = hold;
        if (gap >= 0) {
            j["gap"] = gap;
            j["hold2"] = hold2;
        }
    }
    if (!power.empty()) j.update({{"power", power}, {"keyAt", keyAt}, {"keyHold", keyHold}, {"keyX", keyX}, {"keyY", keyY}});
    return j;
}

TasManeuver TasManeuver::fromJson(const Json& j) {
    TasManeuver m;
    if (!j.is_object()) return m;
    auto frame = [&](const char* k, int def) { return std::clamp(jget<int>(j, k, def), -1, 30000); };
    m.dir = jget<int>(j, "dir", 1) < 0 ? -1 : 1;
    m.momentum = jget<bool>(j, "momentum", false);
    m.fastFall = jget<bool>(j, "fastFall", false);
    m.drop = jget<bool>(j, "drop", false);
    m.slideAt = frame("slideAt", -1);
    m.pressAt = frame("pressAt", -1);
    m.hold = std::max(0, frame("hold", 0));
    m.gap = frame("gap", -1);
    m.hold2 = std::max(0, frame("hold2", 0));
    std::string pw = jstr(j, "power");
    if (pw.size() <= 32 && std::all_of(pw.begin(), pw.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; })) m.power = pw;
    m.keyAt = frame("keyAt", -1);
    m.keyHold = std::max(1, frame("keyHold", 1));
    m.keyX = std::clamp(jget<int>(j, "keyX", 0), -1, 1);
    m.keyY = std::clamp(jget<int>(j, "keyY", 0), -1, 1);
    return m;
}

TasRunPath::Pt TasRunPath::at(int f) const {
    const size_t n = pts.size() / 2;
    if (n == 0) return {};
    const float u = static_cast<float>(std::max(0, f)) / static_cast<float>(std::max(1, step));
    const size_t i = std::min(n - 1, static_cast<size_t>(u));
    const size_t k = std::min(n - 1, i + 1);
    const float t = std::clamp(u - static_cast<float>(i), 0.0f, 1.0f);
    return {static_cast<float>(pts[i * 2]) + (static_cast<float>(pts[k * 2]) - static_cast<float>(pts[i * 2])) * t,
            static_cast<float>(pts[i * 2 + 1]) + (static_cast<float>(pts[k * 2 + 1]) - static_cast<float>(pts[i * 2 + 1])) * t};
}

Json TasRunPath::toJson() const { return {{"timeMs", timeMs}, {"frames", frames}, {"step", step}, {"pts", pts}, {"ends", ends}}; }

std::optional<TasRunPath> TasRunPath::fromJson(const Json& j) {
    if (!j.is_object()) return std::nullopt;
    TasRunPath r;
    r.timeMs = std::max<int64_t>(0, jget<int64_t>(j, "timeMs", 0));
    r.frames = std::clamp(jget<int>(j, "frames", 0), 0, 10000000);
    r.step = std::clamp(jget<int>(j, "step", 4), 1, 10000);
    r.pts = pathFrom(jfield(j, "pts", Json::array()), kMaxPoints);
    if (const Json e = jfield(j, "ends", Json::array()); e.is_array())
        for (const Json& v : e) {
            if (r.ends.size() >= static_cast<size_t>(TasAttemptWindow::kMaxSections) || !v.is_number_integer()) break;
            const int f = std::clamp(v.get<int>(), 0, 10000000);
            if (!r.ends.empty() && f < r.ends.back()) break;  // in order, or not at all
            r.ends.push_back(f);
        }
    return r;
}

Json TasRuns::toJson() const { return {{"format", kTasRunsFormat}, {"sequence", sequence}, {"best", best.toJson()}, {"start", start.toJson()}}; }

std::optional<TasRuns> TasRuns::parse(const std::string& text) {
    const Json j = Json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object() || jstr(j, "format") != kTasRunsFormat) return std::nullopt;
    TasRuns r;
    r.sequence = std::max<int64_t>(0, jget<int64_t>(j, "sequence", 0));
    if (auto b = TasRunPath::fromJson(jfield(j, "best", Json::object()))) r.best = std::move(*b);
    if (auto s = TasRunPath::fromJson(jfield(j, "start", Json::object()))) r.start = std::move(*s);
    return r;
}

fs::path tasRunsFileFor(const fs::path& progressFile) {
    fs::path p = progressFile;
    return p.replace_extension(".runs.json");
}

std::string tasWorkerText(const TasWorker& w) {
    char b[160];
    if (w.last < 0 && w.first <= 0) std::snprintf(b, sizeof b, "%s · toute la course", tasStrategyLabel(w.arm).c_str());
    else if (w.last < 0) std::snprintf(b, sizeof b, "%s · section %d à la fin", tasStrategyLabel(w.arm).c_str(), w.first + 1);
    else if (w.last == w.first) std::snprintf(b, sizeof b, "%s · section %d", tasStrategyLabel(w.arm).c_str(), w.first + 1);
    else std::snprintf(b, sizeof b, "%s · sections %d à %d", tasStrategyLabel(w.arm).c_str(), w.first + 1, w.last + 1);
    return b;
}

std::string tasMemoryText(const TasMemoryEntry& e) {
    char b[200];
    if (e.rise > 0) std::snprintf(b, sizeof b, "Obstacle de %d px à %d px · élan %d px/s", e.rise, e.riseAt, e.speed);
    else if (e.gap > 0) std::snprintf(b, sizeof b, "Trou de %d px · élan %d px/s", e.gap, e.speed);
    else std::snprintf(b, sizeof b, "Sol plat · élan %d px/s", e.speed);
    return b;  // (the powers: shown apart, as written)
}

}  // namespace cosmic
