#include "tools/tas/Advice.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <thread>

#include "engine/core/FileUtil.h"

namespace cosmic::tas {

namespace {

std::vector<int> holdsOf(TasAdvice::Hold h, int exact, const std::vector<int>& any) {
    switch (h) {
        case TasAdvice::Hold::Long: return {30, 34, 38, 44};
        case TasAdvice::Hold::Short: return {1, 2, 4, 6, 8};
        case TasAdvice::Hold::Exact: return {std::clamp(exact, 1, 120)};
        default: return any;
    }
}

/// `v` thinned evenly to at most `cap` (deterministic: every k-th, the first kept).
void thinTo(std::vector<Maneuver>& v, size_t cap) {
    if (v.size() <= cap) return;
    std::vector<Maneuver> out;
    out.reserve(cap);
    for (size_t i = 0; i < cap; ++i) out.push_back(v[i * v.size() / cap]);
    v = std::move(out);
}

}  // namespace

std::vector<Maneuver> adviceVariations(const TasAdvice& a, int8_t dir, int event, const std::vector<std::pair<int8_t, std::string>>& keys, int pressRange) {
    std::vector<Maneuver> out;
    if (a.kind != TasAdvice::Kind::Trajectory) return out;
    // The powers asked: only those ready at the spot (none of them: nothing to try here).
    std::vector<int8_t> powerKeys;
    for (const std::string& id : a.powers)
        for (const auto& [key, pid] : keys)
            if (pid == id) powerKeys.push_back(key);
    if (!a.powers.empty() && powerKeys.empty()) return out;
    // The first press: anywhere in reach, or before / after the best run's own takeoff there.
    std::vector<int> presses;
    const int ev = std::clamp(event, 1, std::max(1, pressRange - 1));
    if (a.when == TasAdvice::When::Earlier)
        for (int t = 0; t < ev; t += 2) presses.push_back(t);
    else if (a.when == TasAdvice::When::Later)
        for (int t = ev + 1; t < std::min(pressRange, ev + 30); t += 2) presses.push_back(t);
    else
        for (int t = 0; t < pressRange; t += a.jump == TasAdvice::Jump::Double || a.jump == TasAdvice::Jump::Any ? 6 : 3) presses.push_back(t);
    const std::vector<int> h1 = holdsOf(a.hold1, a.exact1, {3, 8, 14, 22, 32, 46});
    const std::vector<int> h2 = holdsOf(a.hold2, a.exact2, {4, 10, 18, 28, 44});
    const std::vector<int> gaps = a.jump == TasAdvice::Jump::Double ? std::vector<int>{1, 3, 6, 10, 15, 21, 28} : std::vector<int>{1, 5, 11, 20, 32};
    std::vector<Maneuver> jumps;
    Maneuver base;
    base.dir = dir;
    if (a.jump == TasAdvice::Jump::None) {
        jumps.push_back(base);
    } else {
        for (int t : presses)
            for (int h : h1) {
                Maneuver m = base;
                m.pressAt = static_cast<int16_t>(t);
                m.hold = static_cast<int16_t>(h);
                if (a.jump != TasAdvice::Jump::Double) jumps.push_back(m);  // single (and « any »)
                if (a.jump == TasAdvice::Jump::Double || a.jump == TasAdvice::Jump::Any)
                    for (int g : gaps)
                        for (int k : h2) {
                            Maneuver d = m;
                            d.gap = static_cast<int16_t>(g);
                            d.hold2 = static_cast<int16_t>(k);
                            jumps.push_back(d);
                        }
            }
    }
    // A slide before the press (or, without a jump, along the way).
    if (a.slide) {
        std::vector<Maneuver> slid;
        for (const Maneuver& m : jumps) {
            if (m.pressAt >= 0) {
                for (int back : {3, 8, 14, 22})
                    if (m.pressAt - back >= 0) {
                        Maneuver x = m;
                        x.slideAt = static_cast<int16_t>(m.pressAt - back);
                        slid.push_back(x);
                    }
            } else {
                for (int t = 0; t < pressRange; t += 4) {
                    Maneuver x = m;
                    x.slideAt = static_cast<int16_t>(t);
                    slid.push_back(x);
                }
            }
        }
        jumps = std::move(slid);
    }
    // A power's key around the jumps (its frame, the direction held, how long).
    if (!powerKeys.empty()) {
        thinTo(jumps, kMaxVariations / (powerKeys.size() * 12));
        for (const Maneuver& m : jumps)
            for (int8_t key : powerKeys) {
                std::vector<int> at;
                if (m.pressAt >= 0) {
                    const int rel = m.pressAt + m.hold;
                    at = {m.pressAt, m.pressAt + 4, rel, rel + 4};
                } else {
                    for (int t = 0; t < pressRange; t += 12) at.push_back(t);
                }
                for (int t : at)
                    for (const auto& [kx, ky] : std::vector<std::pair<int8_t, int8_t>>{{dir, 0}, {dir, -1}, {0, -1}}) {
                        Maneuver x = m;
                        x.key = key;
                        x.keyAt = static_cast<int16_t>(t);
                        x.keyX = kx;
                        x.keyY = ky;
                        x.keyHold = 1;
                        out.push_back(x);
                    }
            }
    } else {
        out = std::move(jumps);
    }
    thinTo(out, kMaxVariations);
    return out;
}

TasManeuver tasManeuverOf(const Maneuver& m, const std::string& power) {
    TasManeuver t;
    t.dir = m.dir < 0 ? -1 : 1;
    t.momentum = m.momentum;
    t.fastFall = m.fastFall;
    t.drop = m.drop;
    t.slideAt = m.slideAt;
    t.pressAt = m.pressAt;
    t.hold = m.hold >= Maneuver::kHeld ? 0 : m.hold;
    t.gap = m.secondAt() >= 0 ? m.gap : -1;
    t.hold2 = m.hold2 >= Maneuver::kHeld ? 0 : m.hold2;
    if (m.key >= 0) {
        t.power = power.empty() ? std::string("power") : power;
        t.keyAt = m.keyAt;
        t.keyHold = m.keyHold;
        t.keyX = m.keyX;
        t.keyY = m.keyY;
    }
    return t;
}

// ------------------------------------------------------------------ the board

AdviceBoard::AdviceBoard(std::filesystem::path file) : file_(std::move(file)) {}

AdviceBoard::Entry* AdviceBoard::find(int id) {
    for (Entry& e : entries_)
        if (e.spec.id == id) return &e;
    return nullptr;
}
const AdviceBoard::Entry* AdviceBoard::find(int id) const {
    for (const Entry& e : entries_)
        if (e.spec.id == id) return &e;
    return nullptr;
}

void AdviceBoard::poll() {
    if (file_.empty()) return;
    std::error_code ec;
    const auto t = std::filesystem::last_write_time(file_, ec);
    if (ec) return;
    const uintmax_t size = std::filesystem::file_size(file_, ec);
    if (ec || (t == seen_ && size == seenSize_)) return;
    seen_ = t;
    seenSize_ = size;
    const auto text = FileUtil::readText(file_);
    if (!text) return;
    for (const TasAdvice& a : tasAdviceFileParse(*text)) add(a);
}

void AdviceBoard::add(const TasAdvice& a) {
    std::function<void(const Thought&)> say;
    Thought th;
    {
        std::lock_guard<std::mutex> l(m_);
        if (find(a.id) || entries_.size() >= static_cast<size_t>(TasAdvice::kMaxAdvice)) return;
        Entry e;
        e.spec = a;
        e.st.id = a.id;
        e.st.status = "queued";
        e.st.kind = a.kind == TasAdvice::Kind::Splice ? "splice" : "trajectory";
        entries_.push_back(e);
        if (a.kind == TasAdvice::Kind::Splice) {
            roundBreak = true;  // the round under way ends: the next one splices
            say = think;
            th = Thought{"decide", "advice_splice", {static_cast<double>(a.id), static_cast<double>(std::max(1, a.section))}, {}};
        }
    }
    if (say) say(th);
}

bool AdviceBoard::wantsCore() const {
    std::lock_guard<std::mutex> l(m_);
    for (const Entry& e : entries_)
        if (e.spec.kind == TasAdvice::Kind::Trajectory && e.st.status != "done") return true;
    return false;
}

std::optional<TasAdvice> AdviceBoard::current() const {
    std::lock_guard<std::mutex> l(m_);
    for (const Entry& e : entries_)
        if (e.spec.kind == TasAdvice::Kind::Trajectory && e.st.status != "done") return e.spec;
    return std::nullopt;
}

void AdviceBoard::planned(int id, int spots, int64_t remaining) {
    std::function<void(const Thought&)> say;
    Thought th;
    {
        std::lock_guard<std::mutex> l(m_);
        Entry* e = find(id);
        if (!e) return;
        e->st.status = "testing";
        e->st.total = e->st.tried + std::max<int64_t>(0, remaining);
        e->spotsLeft = spots;
        if (!e->announced) {
            e->announced = true;
            e->st.spots = spots;
            if (spots > 0) {
                say = think;
                th = Thought{"decide", "advice_received", {static_cast<double>(id), static_cast<double>(spots), static_cast<double>(e->st.total)}, {}};
            }
        }
    }
    if (say) say(th);
}

void AdviceBoard::played(int id, int64_t n) {
    std::lock_guard<std::mutex> l(m_);
    if (Entry* e = find(id)) {
        e->st.tried += n;
        e->st.total = std::max(e->st.total, e->st.tried);
    }
}

void AdviceBoard::spotDone(int id, const TrajectorySpot& s) {
    std::lock_guard<std::mutex> l(m_);
    if (Entry* e = find(id)) {
        if (s.joined) e->st.leadFrames = std::max(e->st.leadFrames, s.lead);
        e->spotsLeft = std::max<int64_t>(0, e->spotsLeft - 1);
    }
}

void AdviceBoard::found(int id, int64_t clockMs, int64_t gainMs) {
    std::lock_guard<std::mutex> l(m_);
    if (Entry* e = find(id))
        if (e->st.foundMs == 0 || clockMs < e->st.foundMs) {
            e->st.foundMs = clockMs;
            e->st.gainMs = gainMs;
            e->st.verdict.clear();
        }
}

void AdviceBoard::spent(int id, int64_t cpuMs) {
    std::lock_guard<std::mutex> l(m_);
    if (Entry* e = find(id)) e->st.cpuMs += cpuMs;
}

void AdviceBoard::finish(int id, const std::string& why) {
    std::function<void(const Thought&)> say;
    Thought th;
    {
        std::lock_guard<std::mutex> l(m_);
        Entry* e = find(id);
        if (!e || e->st.status == "done") return;
        e->st.status = "done";
        e->st.why = why;
        e->st.total = why == "no_spot" || why == "no_power" ? e->st.tried : std::max(e->st.tried, e->st.total);
        say = think;
        if (why == "no_spot" || why == "no_power")
            th = Thought{"decide", "advice_none", {static_cast<double>(id)}, why};
        else
            th = Thought{"verify", "advice_tested",
                         {static_cast<double>(id), static_cast<double>(e->st.tried), e->st.leadFrames / 120.0, static_cast<double>(e->st.gainMs) / 1000.0}, {}};
    }
    if (say) say(th);
}

bool AdviceBoard::done(int id) const {
    std::lock_guard<std::mutex> l(m_);
    const Entry* e = find(id);
    return !e || e->st.status == "done";
}

std::optional<TasAdvice> AdviceBoard::takeSplice() {
    std::lock_guard<std::mutex> l(m_);
    for (Entry& e : entries_)
        if (e.spec.kind == TasAdvice::Kind::Splice && e.st.status == "queued") {
            e.st.status = "testing";
            bool more = false;
            for (const Entry& o : entries_) more = more || (o.spec.kind == TasAdvice::Kind::Splice && o.st.status == "queued");
            roundBreak = more;
            return e.spec;
        }
    roundBreak = false;
    return std::nullopt;
}

void AdviceBoard::spliced(int id, int64_t clockMs, int64_t gainMs) {
    std::function<void(const Thought&)> say;
    Thought th;
    {
        std::lock_guard<std::mutex> l(m_);
        Entry* e = find(id);
        if (!e) return;
        e->st.status = "done";
        e->st.foundMs = gainMs > 0 ? clockMs : 0;
        e->st.gainMs = gainMs;
        say = think;
        th = Thought{"verify", "advice_spliced", {static_cast<double>(id), clockMs > 0 ? static_cast<double>(clockMs) / 1000.0 : -1.0, static_cast<double>(gainMs) / 1000.0}, {}};
    }
    if (say) say(th);
}

void AdviceBoard::verdict(const std::string& source, int64_t clockMs, const std::string& v) {
    std::lock_guard<std::mutex> l(m_);
    for (Entry& e : entries_) {
        const bool mine = (source == "advice" && e.spec.kind == TasAdvice::Kind::Trajectory) || (source == "splice" && e.spec.kind == TasAdvice::Kind::Splice);
        if (mine && e.st.foundMs > 0 && e.st.verdict.empty() && std::llabs(e.st.foundMs - clockMs) <= 1) e.st.verdict = v;
    }
}

std::vector<TasAdviceState> AdviceBoard::states() const {
    std::lock_guard<std::mutex> l(m_);
    std::vector<TasAdviceState> out;
    for (const Entry& e : entries_) out.push_back(e.st);
    return out;
}

// ------------------------------------------------------------------ the arm

AdviceArm::AdviceArm(AdviceBoard& board, const TrajectoryOptimizer::Options& base) : board_(board), base_(base) {
    base_.memory = base.memory;
    base_.fromClock = 0.0f;
    base_.toClock = 1.0e9f;
}

void AdviceArm::run(const std::vector<Sim*>& sims, const Slice& slice) {
    const auto t0 = std::chrono::steady_clock::now();
    const std::optional<TasAdvice> a = board_.current();
    if (!a) {
        // Nothing to test (the slice's core waits for its end: the director gave it for an advice).
        while (!slice.over()) std::this_thread::sleep_for(std::chrono::milliseconds(50));
        return;
    }
    Run* r = nullptr;
    {
        std::lock_guard<std::mutex> l(m_);
        r = &runs_[a->id];
        if (!r->opt) {
            r->advice.id = a->id;
            r->advice.frame = {std::min(a->x0, a->x1), std::min(a->y0, a->y1), std::abs(a->x1 - a->x0), std::abs(a->y1 - a->y0)};
            const TasAdvice spec = *a;
            const int reach = base_.pressRange;
            r->advice.variations = [spec, reach](int8_t dir, int event, const std::vector<std::pair<int8_t, std::string>>& keys) {
                return adviceVariations(spec, dir, event, keys, reach);
            };
            const int id = a->id;
            r->advice.played = [this, id](int64_t n) { board_.played(id, n); };
            r->advice.spotDone = [this, id](const TrajectorySpot& s) { board_.spotDone(id, s); };
            r->advice.planned = [this, id](int spots, int64_t left) { board_.planned(id, spots, left); };
            TrajectoryOptimizer::Options o = base_;
            o.advice = &r->advice;
            r->opt = std::make_unique<TrajectoryOptimizer>(o);
        }
    }
    // Its minutes: the time of its core (the slice ends sooner when they are spent).
    Slice sl = slice;
    sl.keep = 0;
    sl.firstSection = 0;
    sl.lastSection = -1;
    const int64_t leftMs = std::max<int64_t>(0, static_cast<int64_t>(a->minutes) * 60000 - r->cpuMs);
    sl.until = std::min(slice.until, t0 + std::chrono::milliseconds(leftMs));
    const int id = a->id;
    const float before = slice.bestClock;
    sl.offer = [&, id, before](const std::vector<InputFrame>& run, float clock, const std::string& how) {
        const int64_t c = static_cast<int64_t>(std::llround(static_cast<double>(clock) * 1000.0));
        board_.found(id, c, std::max<int64_t>(0, static_cast<int64_t>(std::llround(static_cast<double>(before - clock) * 1000.0))));
        if (slice.offer) slice.offer(run, clock, "conseil " + std::to_string(id) + " : " + how);
    };
    const TrajectoryStats st = r->opt->run(sims, sl);
    (void)st;
    const int64_t ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count() * std::max(1, sl.threads);
    r->cpuMs += ms;
    board_.spent(id, ms);
    if (r->opt->exhausted()) {
        // Every spot of its frame searched: what it found said (nothing in its frame: said too).
        bool any = false;
        for (const TrajectorySpot& s : r->opt->spotsSnapshot()) any = any || s.tried > 0;
        if (!any && r->opt->spotsSnapshot().empty()) board_.finish(id, "no_spot");
        else if (!any && !a->powers.empty()) board_.finish(id, "no_power");
        else board_.finish(id);
    } else if (r->cpuMs >= static_cast<int64_t>(a->minutes) * 60000) {
        board_.finish(id, "time");
    }
}

std::vector<TrajectorySpot> AdviceArm::spots() const {
    std::lock_guard<std::mutex> l(m_);
    std::vector<TrajectorySpot> out;
    for (const auto& [id, r] : runs_)
        if (r.opt) {
            auto v = r.opt->spotsSnapshot();
            out.insert(out.end(), v.begin(), v.end());
        }
    return out;
}

}  // namespace cosmic::tas
