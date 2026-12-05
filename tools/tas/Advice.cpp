#include "tools/tas/Advice.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <set>
#include <thread>

#include "engine/core/FileUtil.h"
#include "tools/tas/Memory.h"
#include "tools/tas/Sim.h"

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

namespace {

/// The frame a step of an order happens at in `m` (-1: not in it).
int stepAt(const Maneuver& m, const std::string& s) {
    if (s == "slide") return m.slideAt;
    if (s == "jump") return m.pressAt;
    if (s == "double") return m.secondAt();
    if (s == "power") return m.key >= 0 ? m.keyAt : -1;
    return -1;
}

/// The last frame a step lasts to (« pendant »: a power while it lasts): a jump while its presses are held and a
/// little after (Nova still rising), a second press likewise, a slide its first 10 frames.
int stepEnd(const Maneuver& m, const std::string& s) {
    auto held = [](int16_t h, int cap) { return h >= Maneuver::kHeld ? cap : static_cast<int>(h); };
    if (s == "slide") return m.slideAt + 10;
    if (s == "double" || m.secondAt() >= 0) return m.secondAt() + held(m.hold2, 44) + 12;
    return m.pressAt + held(m.hold, 46) + 12;
}

/// The frames a power's key may be pressed at in `m` to keep to the order (first > second: none).
std::pair<int, int> keyWindow(const TasAdvice& a, const Maneuver& m, int reach) {
    int lo = 0, hi = reach;
    for (size_t k = 0; k + 1 < a.order.size(); ++k) {
        const std::string &x = a.order[k], &y = a.order[k + 1];
        if (y == "power") {
            const int t = stepAt(m, x);
            if (t < 0) return {1, 0};
            lo = std::max(lo, t + 1);
            if (a.during) hi = std::min(hi, stepEnd(m, x));
        } else if (x == "power") {
            const int t = stepAt(m, y);
            if (t < 0) return {1, 0};
            hi = std::min(hi, t - 1);
        }
    }
    return {lo, hi};
}

}  // namespace

bool adviceAllows(const TasAdvice& a, const Maneuver& m, const std::vector<std::pair<int8_t, std::string>>& keys) {
    if (a.noSlide && m.slideAt >= 0) return false;
    if (a.noDouble && m.secondAt() >= 0) return false;
    if (a.jump == TasAdvice::Jump::None && m.pressAt >= 0) return false;
    if (m.key >= 0)
        for (const auto& [key, id] : keys)
            if (key == m.key && std::find(a.noPowers.begin(), a.noPowers.end(), id) != a.noPowers.end()) return false;
    for (size_t k = 0; k + 1 < a.order.size(); ++k) {
        const std::string &x = a.order[k], &y = a.order[k + 1];
        const int tx = stepAt(m, x), ty = stepAt(m, y);
        if (tx < 0 || ty < 0) return false;
        if (y == "power" && a.during) {
            if (ty <= tx || ty > stepEnd(m, x)) return false;
        } else if (tx >= ty) {
            return false;
        }
    }
    return true;
}

std::vector<Maneuver> adviceVariations(const TasAdvice& a, int8_t dir, int event, const std::vector<std::pair<int8_t, std::string>>& keys, int pressRange,
                                       const Maneuver* base) {
    std::vector<Maneuver> out;
    if (a.kind != TasAdvice::Kind::Trajectory) return out;
    // 2.121: « garde le même saut »: the best run's own maneuver there, varied only where the words say.
    const bool keep = a.keep && base;
    const bool basePress = base && base->pressAt >= 0;
    // The powers asked (never one refused): only those ready at the spot (none of them: nothing to try here).
    std::vector<int8_t> powerKeys;
    for (const std::string& id : a.powers)
        if (std::find(a.noPowers.begin(), a.noPowers.end(), id) == a.noPowers.end())
            for (const auto& [key, pid] : keys)
                if (pid == id) powerKeys.push_back(key);
    if (!a.powers.empty() && powerKeys.empty()) return out;
    TasAdvice::Jump jump = a.jump;
    if (jump == TasAdvice::Jump::Any && keep) jump = !basePress ? TasAdvice::Jump::None : base->secondAt() >= 0 ? TasAdvice::Jump::Double : TasAdvice::Jump::Single;
    if (a.noDouble && jump == TasAdvice::Jump::Double) {
        if (a.jump == TasAdvice::Jump::Double) return out;  // (a double jump said and refused: nothing; the game never sends it)
        jump = TasAdvice::Jump::Single;
    }
    if (a.noDouble && jump == TasAdvice::Jump::Any) jump = TasAdvice::Jump::Single;
    // The first press: anywhere in reach, or before / after the best run's own takeoff there; 2.121: a shift said (« 3
    // images plus tôt », « un peu plus tard ») counts from the best run's own press there.
    std::vector<int> presses;
    const int ev = std::clamp(event, 1, std::max(1, pressRange - 1));
    const bool shift = a.when != TasAdvice::When::Any && a.shiftHi > 0;
    const int shiftLo = std::clamp(a.shiftLo, 1, TasAdvice::kMaxShift), shiftHi = std::clamp(a.shiftHi, shiftLo, TasAdvice::kMaxShift);
    auto shifted = [&](int ref) {
        std::vector<int> v;
        for (int d = shiftLo; d <= shiftHi; ++d) {
            const int t = a.when == TasAdvice::When::Earlier ? ref - d : ref + d;
            if (t >= 0 && t < pressRange + TasAdvice::kLotHi) v.push_back(t);
        }
        return v;
    };
    if (shift)
        presses = shifted(basePress ? base->pressAt : event);
    else if (a.when == TasAdvice::When::Earlier)
        for (int t = 0; t < ev; t += 2) presses.push_back(t);
    else if (a.when == TasAdvice::When::Later)
        for (int t = ev + 1; t < std::min(pressRange, ev + 30); t += 2) presses.push_back(t);
    else if (keep && basePress)
        presses = {base->pressAt};
    else
        for (int t = 0; t < pressRange; t += jump == TasAdvice::Jump::Double || jump == TasAdvice::Jump::Any ? 6 : 3) presses.push_back(t);
    const bool baseDouble = keep && base->secondAt() >= 0;
    const std::vector<int> h1 = a.hold1 != TasAdvice::Hold::Any ? holdsOf(a.hold1, a.exact1, {})
                                : keep && basePress              ? std::vector<int>{base->hold}
                                                                 : std::vector<int>{3, 8, 14, 22, 32, 46};
    const std::vector<int> h2 = a.hold2 != TasAdvice::Hold::Any ? holdsOf(a.hold2, a.exact2, {}) : baseDouble ? std::vector<int>{base->hold2} : std::vector<int>{4, 10, 18, 28, 44};
    const std::vector<int> gaps = baseDouble                         ? std::vector<int>{base->gap}
                                  : jump == TasAdvice::Jump::Double ? std::vector<int>{1, 3, 6, 10, 15, 21, 28}
                                                                     : std::vector<int>{1, 5, 11, 20, 32};
    std::vector<Maneuver> jumps;
    Maneuver m0;
    m0.dir = dir;
    if (jump == TasAdvice::Jump::None) {
        jumps.push_back(m0);
    } else {
        for (int t : presses)
            for (int h : h1) {
                Maneuver m = m0;
                m.pressAt = static_cast<int16_t>(t);
                m.hold = static_cast<int16_t>(h);
                if (jump != TasAdvice::Jump::Double) jumps.push_back(m);  // single (and « any »)
                if ((jump == TasAdvice::Jump::Double || jump == TasAdvice::Jump::Any) && m.hold < Maneuver::kHeld)
                    for (int g : gaps)
                        for (int k : h2) {
                            Maneuver d = m;
                            d.gap = static_cast<int16_t>(g);
                            d.hold2 = static_cast<int16_t>(k);
                            jumps.push_back(d);
                        }
            }
    }
    // A slide before the press (or, without a jump, along the way); 2.121: never with « pas de glissade »; the best run's
    // own slide kept with « garde le même saut ».
    if (!a.noSlide && a.slide) {
        std::vector<Maneuver> slid;
        for (const Maneuver& m : jumps) {
            if (m.pressAt >= 0) {
                std::vector<int> backs = {3, 8, 14, 22};
                if (keep && basePress && base->slideAt >= 0) backs = {base->pressAt - base->slideAt};
                for (int back : backs)
                    if (back > 0 && m.pressAt - back >= 0) {
                        Maneuver x = m;
                        x.slideAt = static_cast<int16_t>(m.pressAt - back);
                        slid.push_back(x);
                    }
            } else if (shift) {
                for (int t : shifted(base && base->slideAt >= 0 ? base->slideAt : event)) {
                    Maneuver x = m;
                    x.slideAt = static_cast<int16_t>(t);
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
    } else if (!a.noSlide && keep && base->slideAt >= 0) {
        for (Maneuver& m : jumps) {
            if (m.pressAt >= 0 && basePress) {
                const int t = m.pressAt - (base->pressAt - base->slideAt);
                if (t >= 0) m.slideAt = static_cast<int16_t>(t);
            } else if (m.pressAt < 0) {
                m.slideAt = base->slideAt;
            }
        }
    }
    // A power's key around the jumps (its frame, the direction held, how long); 2.121: within the order said.
    const bool ordered = std::find(a.order.begin(), a.order.end(), "power") != a.order.end();
    if (!powerKeys.empty()) {
        thinTo(jumps, kMaxVariations / (powerKeys.size() * 12));
        for (const Maneuver& m : jumps)
            for (int8_t key : powerKeys) {
                std::vector<int> at;
                if (ordered) {
                    const auto [lo, hi] = keyWindow(a, m, pressRange + 40);
                    if (lo > hi) continue;
                    for (int i = 0; i < 4; ++i) {
                        const int t = hi - lo <= 3 ? lo + i : lo + (hi - lo) * i / 3;
                        if (t <= hi && std::find(at.begin(), at.end(), t) == at.end()) at.push_back(t);
                    }
                } else if (m.pressAt >= 0) {
                    const int rel = m.pressAt + (m.hold >= Maneuver::kHeld ? 46 : m.hold);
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
    } else if (keep && base->key >= 0) {
        // The best run's own key there, when its power is ready and not refused (else the maneuver without it).
        std::string id;
        for (const auto& [key, pid] : keys)
            if (key == base->key) id = pid;
        const bool usable = !id.empty() && std::find(a.noPowers.begin(), a.noPowers.end(), id) == a.noPowers.end();
        for (const Maneuver& m : jumps) {
            Maneuver x = m;
            if (usable) {
                x.key = base->key, x.keyX = base->keyX, x.keyY = base->keyY, x.keyHold = base->keyHold;
                x.keyAt = basePress && m.pressAt >= 0 ? static_cast<int16_t>(std::max(0, m.pressAt + (base->keyAt - base->pressAt))) : base->keyAt;
            }
            out.push_back(x);
        }
    } else {
        out = std::move(jumps);
    }
    // 2.121: only what keeps to the negations and the order, each once.
    std::vector<Maneuver> kept;
    std::set<Maneuver> seen;
    for (const Maneuver& m : out)
        if (adviceAllows(a, m, keys) && seen.insert(m).second) kept.push_back(m);
    thinTo(kept, kMaxVariations);
    return kept;
}

std::vector<Maneuver> configVariations(const Maneuver& base, int8_t dir, const std::vector<std::pair<int8_t, std::string>>& keys, int pressRange) {
    std::vector<Maneuver> out;
    auto scaled = [](int16_t v, const std::vector<float>& ks) {
        std::vector<int16_t> o;
        if (v >= Maneuver::kHeld) {
            o = {Maneuver::kHeld, 20, 32, 44};
            return o;
        }
        for (float k : ks) {
            const auto x = static_cast<int16_t>(std::max(1, static_cast<int>(std::lround(static_cast<float>(v) * k))));
            if (std::find(o.begin(), o.end(), x) == o.end()) o.push_back(x);
        }
        return o;
    };
    const std::vector<float> ks = {0.5f, 0.65f, 0.8f, 0.9f, 1.0f, 1.1f, 1.25f, 1.5f};
    std::vector<int16_t> presses;
    if (base.pressAt >= 0)
        for (int d = -12; d <= 12; d += 3)
            if (base.pressAt + d >= 0 && base.pressAt + d < pressRange) presses.push_back(static_cast<int16_t>(base.pressAt + d));
    const std::vector<int16_t> holds = base.pressAt >= 0 ? scaled(base.hold, ks) : std::vector<int16_t>{};
    const std::vector<int16_t> gaps = base.gap >= 0 ? scaled(base.gap, {0.5f, 0.75f, 1.0f, 1.25f, 1.5f}) : std::vector<int16_t>{-1};
    const std::vector<int16_t> holds2 = base.gap >= 0 ? scaled(base.hold2, {0.5f, 0.75f, 1.0f, 1.25f, 1.5f}) : std::vector<int16_t>{Maneuver::kHeld};
    Maneuver m0 = base;
    m0.dir = dir;
    std::vector<Maneuver> jumps;
    if (base.pressAt < 0) {
        jumps.push_back(m0);
    } else {
        for (int16_t t : presses)
            for (int16_t h : holds)
                for (int16_t g : gaps)
                    for (int16_t h2 : holds2) {
                        Maneuver m = m0;
                        m.pressAt = t, m.hold = h, m.gap = g, m.hold2 = h2;
                        if (m.gap >= 0 && m.hold >= Maneuver::kHeld) continue;
                        jumps.push_back(m);
                    }
    }
    // A slide before the press, the powers ready (a dash...) around it.
    for (const Maneuver& m : jumps) {
        out.push_back(m);
        if (m.pressAt >= 0 && m.slideAt < 0)
            for (int back : {4, 10, 18})
                if (m.pressAt - back >= 0) {
                    Maneuver x = m;
                    x.slideAt = static_cast<int16_t>(m.pressAt - back);
                    out.push_back(x);
                }
    }
    for (const auto& [key, id] : keys) {
        (void)id;
        for (const Maneuver& m : jumps) {
            const int t0 = std::max(0, static_cast<int>(m.pressAt));
            for (int t : {t0, t0 + 6, t0 + 14}) {
                Maneuver x = m;
                x.key = key;
                x.keyAt = static_cast<int16_t>(t);
                x.keyX = dir;
                x.keyY = 0;
                x.keyHold = 1;
                out.push_back(x);
            }
        }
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
    if (a.kind == TasAdvice::Kind::Threads) {
        // A command, not an advice: applied once, never in the list.
        std::function<void(int)> apply;
        {
            std::lock_guard<std::mutex> l(m_);
            if (std::find(threadsSeen_.begin(), threadsSeen_.end(), a.id) != threadsSeen_.end()) return;
            threadsSeen_.push_back(a.id);
            apply = onThreads;
        }
        if (apply) apply(a.threads);
        return;
    }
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
        if (a.kind == TasAdvice::Kind::Forget) {
            e.st.kind = "forget";
            e.st.status = "done";
        } else if (a.kind == TasAdvice::Kind::Retry) {
            e.st.kind = "retry";
            e.st.status = "done";
        } else if (a.kind == TasAdvice::Kind::Config) {
            e.st.kind = "config";
        } else if (a.kind == TasAdvice::Kind::Target) {
            e.st.kind = "target";
        } else if (a.kind == TasAdvice::Kind::Focus) {
            e.st.kind = "focus";
        }
        entries_.push_back(e);
        if (a.kind == TasAdvice::Kind::Splice) {
            roundBreak = true;  // the round under way ends: the next one splices
            say = think;
            th = Thought{"decide", "advice_splice", {static_cast<double>(a.id), static_cast<double>(std::max(1, a.section))}, {}};
        } else if (a.kind == TasAdvice::Kind::Focus) {
            roundBreak = true;  // the round under way ends: the next one is the section's
            say = think;
            th = Thought{"decide", "focus_asked", {static_cast<double>(std::max(1, a.section))}, {}};
        }
    }
    if (say) say(th);
    if (a.kind == TasAdvice::Kind::Forget && forget) forget(a.config);
    if (a.kind == TasAdvice::Kind::Retry && retry) retry(a);
}

int AdviceBoard::addApply(uint64_t config, int frame, int number, int64_t improvedMs) {
    std::function<void(const Thought&)> say;
    Thought th;
    int id = 0;
    {
        std::lock_guard<std::mutex> l(m_);
        id = 1000 + ++applies_;
        Entry e;
        e.spec.id = id;
        e.spec.kind = TasAdvice::Kind::Apply;
        e.spec.config = config;
        e.spec.startFrame = frame;
        e.spec.minutes = 3;
        e.st.id = id;
        e.st.status = "queued";
        e.st.kind = "apply";
        e.number = number;
        entries_.push_back(e);
        say = think;
        th = Thought{"decide", "improve_apply", {static_cast<double>(number), static_cast<double>(improvedMs) / 1000.0, static_cast<double>(frame)}, {}};
    }
    if (say) say(th);
    return id;
}

bool AdviceBoard::wantsCore() const {
    std::lock_guard<std::mutex> l(m_);
    for (const Entry& e : entries_)
        if ((e.spec.kind == TasAdvice::Kind::Trajectory || e.spec.kind == TasAdvice::Kind::Config || e.spec.kind == TasAdvice::Kind::Apply ||
             e.spec.kind == TasAdvice::Kind::Target) &&
            e.st.status != "done")
            return true;
    return false;
}

std::optional<TasAdvice> AdviceBoard::current() const {
    std::lock_guard<std::mutex> l(m_);
    // The tool's applications first (an improvement to carry into the best run), then the advice in order.
    for (const Entry& e : entries_)
        if (e.spec.kind == TasAdvice::Kind::Apply && e.st.status != "done") return e.spec;
    for (const Entry& e : entries_)
        if ((e.spec.kind == TasAdvice::Kind::Trajectory || e.spec.kind == TasAdvice::Kind::Config || e.spec.kind == TasAdvice::Kind::Target) && e.st.status != "done")
            return e.spec;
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
    std::function<void(const TasAdvice&, const TasAdviceState&)> done;
    Thought th;
    TasAdvice spec;
    TasAdviceState st;
    {
        std::lock_guard<std::mutex> l(m_);
        Entry* e = find(id);
        if (!e || e->st.status == "done") return;
        e->st.status = "done";
        e->st.why = why;
        e->st.total = why == "no_spot" || why == "no_power" ? e->st.tried : std::max(e->st.tried, e->st.total);
        say = think;
        if (e->spec.kind == TasAdvice::Kind::Apply)
            // A faster run (verified next), an earlier join that does not carry to the exit (its lead offered
            // to the director for a branch: the run not updated yet), or nothing at that place.
            th = e->st.foundMs > 0      ? Thought{"gain", "improve_applied", {static_cast<double>(e->number), static_cast<double>(e->st.gainMs) / 1000.0}, {}}
                 : e->st.leadFrames > 0 ? Thought{"observe", "improve_lead", {static_cast<double>(e->number), e->st.leadFrames / 120.0}, {}}
                                        : Thought{"observe", "improve_nothing", {static_cast<double>(e->number)}, {}};
        else if (why == "no_spot" || why == "no_power")
            th = Thought{"decide", "advice_none", {static_cast<double>(id)}, why};
        else
            th = Thought{"verify", "advice_tested",
                         {static_cast<double>(id), static_cast<double>(e->st.tried), e->st.leadFrames / 120.0, static_cast<double>(e->st.gainMs) / 1000.0}, {}};
        done = onDone;
        spec = e->spec;
        st = e->st;
    }
    if (say) say(th);
    if (done) done(spec, st);
}

bool AdviceBoard::done(int id) const {
    std::lock_guard<std::mutex> l(m_);
    const Entry* e = find(id);
    return !e || e->st.status == "done";
}

std::optional<TasAdvice> AdviceBoard::takeSplice() {
    std::lock_guard<std::mutex> l(m_);
    auto waiting = [this] {
        for (const Entry& o : entries_)
            if ((o.spec.kind == TasAdvice::Kind::Splice || o.spec.kind == TasAdvice::Kind::Focus) && o.st.status == "queued") return true;
        return false;
    };
    for (Entry& e : entries_)
        if (e.spec.kind == TasAdvice::Kind::Splice && e.st.status == "queued") {
            e.st.status = "testing";
            roundBreak = waiting();
            return e.spec;
        }
    roundBreak = waiting();
    return std::nullopt;
}

std::optional<TasAdvice> AdviceBoard::takeFocus() {
    std::lock_guard<std::mutex> l(m_);
    std::optional<TasAdvice> out;
    for (Entry& e : entries_)
        if (e.spec.kind == TasAdvice::Kind::Focus && e.st.status == "queued" && !out) {
            e.st.status = "testing";
            out = e.spec;
        }
    bool more = false;
    for (const Entry& o : entries_) more = more || ((o.spec.kind == TasAdvice::Kind::Splice || o.spec.kind == TasAdvice::Kind::Focus) && o.st.status == "queued");
    roundBreak = more;
    return out;
}

void AdviceBoard::focused(int id, int64_t gainMs) {
    std::lock_guard<std::mutex> l(m_);
    if (Entry* e = find(id)) {
        e->st.status = "done";
        e->st.gainMs = std::max<int64_t>(0, gainMs);
    }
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
    std::vector<std::pair<TasAdvice, TasAdviceState>> said;
    std::function<void(const TasAdvice&, const TasAdviceState&)> cb;
    {
        std::lock_guard<std::mutex> l(m_);
        for (Entry& e : entries_) {
            const bool core = e.spec.kind == TasAdvice::Kind::Trajectory || e.spec.kind == TasAdvice::Kind::Config || e.spec.kind == TasAdvice::Kind::Apply ||
                              e.spec.kind == TasAdvice::Kind::Target;
            const bool mine = (source == "advice" && core) || (source == "splice" && e.spec.kind == TasAdvice::Kind::Splice);
            if (mine && e.st.foundMs > 0 && e.st.verdict.empty() && std::llabs(e.st.foundMs - clockMs) <= 1) {
                e.st.verdict = v;
                if (!e.verdictSaid) e.verdictSaid = true, said.emplace_back(e.spec, e.st);
            }
        }
        cb = onVerdict;
    }
    if (cb)
        for (const auto& [a, st] : said) cb(a, st);
}

std::vector<TasAdviceState> AdviceBoard::states() const {
    std::lock_guard<std::mutex> l(m_);
    std::vector<TasAdviceState> out;
    bool first = true;  // (one advice at a time has the advice's core: the first one under test)
    for (const Entry& e : entries_) {
        out.push_back(e.st);
        const bool core = e.spec.kind != TasAdvice::Kind::Splice && e.spec.kind != TasAdvice::Kind::Forget && e.spec.kind != TasAdvice::Kind::Retry &&
                          e.spec.kind != TasAdvice::Kind::Focus;
        out.back().workers = core && first && e.st.status == "testing" ? 1 : 0;
        if (out.back().workers > 0) first = false;
    }
    return out;
}

void AdviceBoard::targetStarted(int id, const ArenaStudy& before, float bestClock) {
    std::function<void(const Thought&)> say;
    Thought th;
    {
        std::lock_guard<std::mutex> l(m_);
        Entry* e = find(id);
        if (!e) return;
        e->st.status = "testing";
        e->st.bestRunMs = static_cast<int64_t>(std::llround(static_cast<double>(bestClock) * 1000.0));
        e->st.clearBeforeMs = before.cleared() ? static_cast<int64_t>(std::llround(static_cast<double>(before.clearClock) * 1000.0)) : 0;
        if (!e->announced) {
            e->announced = true;
            say = think;
            const TasAdviceTarget t = e->spec.targets.empty() ? TasAdviceTarget{} : e->spec.targets.front();
            const ArenaStudy::Kill* k = before.kill(t.id);
            int inWave = 0;
            if (k)
                for (const ArenaStudy::Kill& o : before.kills) inWave += o.wave == k->wave ? 1 : 0;
            th = Thought{"decide", "target_plan",
                         {static_cast<double>(id), static_cast<double>(before.section + 1), k ? static_cast<double>(k->clock) : -1.0,
                          static_cast<double>(before.rankInWave(t.id)), static_cast<double>(inWave), static_cast<double>(before.clearClock)},
                         tasTargetLabel(t)};
        }
    }
    if (say) say(th);
}

void AdviceBoard::targetDone(int id, const TargetOutcome& r) {
    std::function<void(const Thought&)> say;
    std::function<void(const TasAdvice&, const TasAdviceState&)> done;
    Thought th;
    TasAdvice spec;
    TasAdviceState st;
    {
        std::lock_guard<std::mutex> l(m_);
        Entry* e = find(id);
        if (!e || e->st.status == "done") return;
        e->st.status = "done";
        e->st.why = r.why;
        e->st.ways = r.ways;
        e->st.obeying = r.obeying;
        auto ms = [](float s) { return static_cast<int64_t>(std::llround(static_cast<double>(s) * 1000.0)); };
        if (r.before.cleared()) e->st.clearBeforeMs = ms(r.before.clearClock);
        if (r.obeyed) {
            e->st.clearMs = ms(r.after.clearClock);
            e->st.finishMs = ms(r.obeyedFinish);
        }
        if (r.bestClock > 0.0f) e->st.bestRunMs = ms(r.bestClock);
        if (r.faster && (e->st.foundMs == 0 || ms(r.clock) < e->st.foundMs)) {
            e->st.foundMs = ms(r.clock);
            e->st.gainMs = std::max<int64_t>(0, ms(r.bestClock) - ms(r.clock));
        }
        const TasAdviceTarget t = e->spec.targets.empty() ? TasAdviceTarget{} : e->spec.targets.front();
        say = think;
        if (!r.why.empty())
            th = Thought{"decide", "target_none", {static_cast<double>(id)}, r.why};
        else
            th = Thought{"verify", "target_tested",
                         {static_cast<double>(id), static_cast<double>(e->st.gainMs) / 1000.0, r.obeyed ? 1.0 : 0.0, static_cast<double>(r.after.clearClock),
                          static_cast<double>(r.before.clearClock), static_cast<double>(r.obeyedFinish), static_cast<double>(r.bestClock),
                          static_cast<double>(r.obeying)},
                         tasTargetLabel(t)};
        done = onDone;
        spec = e->spec;
        st = e->st;
    }
    if (say) say(th);
    if (done) done(spec, st);
}

// ------------------------------------------------------------------ the arm

/// 2.106: a Target advice's worker (its own thread: the beam over the arena's section, Target.h).
struct AdviceArm::TargetJob {
    int id = 0;
    std::thread thread;
    std::atomic<bool> done{false};
    std::atomic<int64_t> explored{0};
    int64_t counted = 0;  // its attempts already given to the board
    TargetOutcome outcome;
};

AdviceArm::AdviceArm(AdviceBoard& board, const TrajectoryOptimizer::Options& base, TrajectoryMemory* memory) : board_(board), base_(base), memory_(memory) {
    base_.memory = base.memory;
    base_.fromClock = 0.0f;
    base_.toClock = 1.0e9f;
}

AdviceArm::~AdviceArm() { stopWorkers(); }

void AdviceArm::setTargetEnv(TargetEnv env) {
    std::lock_guard<std::mutex> l(m_);
    env_ = std::move(env);
}

bool AdviceArm::working() const {
    std::lock_guard<std::mutex> l(m_);
    return target_ && !target_->done.load();
}

void AdviceArm::stopWorkers() {
    stop_ = true;
    std::unique_ptr<TargetJob> job;
    {
        std::lock_guard<std::mutex> l(m_);
        job = std::move(target_);
    }
    if (job && job->thread.joinable()) job->thread.join();
}

void AdviceArm::tick() {
    std::optional<TargetEnv> env;
    {
        std::lock_guard<std::mutex> l(m_);
        env = env_;
    }
    if (!env || stop_.load()) return;
    if (env->stopped && env->stopped()) {
        stop_ = true;  // (the training stops: the worker ends with what it has)
        return;
    }
    TargetJob* job = nullptr;
    {
        std::lock_guard<std::mutex> l(m_);
        job = target_.get();
    }
    if (job) {
        // Its attempts so far; done: what it found said, the thread joined, the next advice's turn.
        const int64_t n = job->explored.load();
        if (n > job->counted) board_.played(job->id, n - job->counted), job->counted = n;
        if (!job->done.load()) return;
        std::unique_ptr<TargetJob> over;
        {
            std::lock_guard<std::mutex> l(m_);
            over = std::move(target_);
        }
        if (over->thread.joinable()) over->thread.join();
        board_.targetDone(over->id, over->outcome);
        return;
    }
    const std::optional<TasAdvice> a = board_.current();
    if (!a || a->kind != TasAdvice::Kind::Target || !env->content || !env->level || !env->best) return;
    const std::vector<InputFrame> best = env->best();
    if (best.empty()) return;
    auto fresh = std::make_unique<TargetJob>();
    fresh->id = a->id;
    TargetJob* j = fresh.get();
    const TasAdvice spec = *a;
    AdviceBoard* board = &board_;
    std::atomic<bool>* stop = &stop_;
    j->thread = std::thread([j, spec, best, env = *env, board, stop] {
        TargetOptions o;
        for (const TasAdviceTarget& t : spec.targets) {
            TargetPriority p;
            p.objectId = t.id;
            p.goal = t.goal == TasAdviceTarget::Goal::Faster ? TargetPriority::Goal::Faster
                     : t.goal == TasAdviceTarget::Goal::Spare ? TargetPriority::Goal::Spare
                     : t.goal == TasAdviceTarget::Goal::Avoid ? TargetPriority::Goal::Avoid
                                                              : TargetPriority::Goal::First;
            o.targets.push_back(std::move(p));
        }
        o.budgetSeconds = static_cast<double>(spec.minutes) * 60.0;
        o.threads = 1;
        o.seed = env.seed * 977u + static_cast<uint64_t>(spec.id);
        o.beam = env.beam;
        o.stop = stop;
        o.explored = &j->explored;
        o.log = [env, id = spec.id](const std::string& line) {
            if (env.log) env.log("Conseil " + std::to_string(id) + " : " + line);
        };
        // The best run's arena first (its thought), then the beam; each faster whole run to the verification.
        float bestClock = 0.0f;
        {
            ArenaStudier studier(*env.content, *env.level, env.category);
            const ArenaStudy before = o.targets.empty() ? ArenaStudy{} : studier.study(best, o.targets.front().objectId);
            {
                Course course(*env.level, *env.content, env.category);
                Sim sim(*env.content, *env.level, course, env.category);
                bestClock = sim.study(best).clock;
            }
            if (!before.zone.empty()) board->targetStarted(spec.id, before, bestClock);
        }
        o.onRun = [env, board, id = spec.id, bestClock](const std::vector<InputFrame>& run, float clock) {
            // (its gain on the best run it started from: what it gained, once its run is verified and kept)
            const int64_t c = static_cast<int64_t>(std::llround(static_cast<double>(clock) * 1000.0));
            const int64_t b = static_cast<int64_t>(std::llround(static_cast<double>(bestClock) * 1000.0));
            board->found(id, c, std::max<int64_t>(0, b - c));
            if (env.submit) env.submit(run, clock);
        };
        j->outcome = targetSearch(*env.content, *env.level, env.category, best, o);
        // An earlier arena that does not re-join the best run: carried to the finish by a branch (« poursuivre jusqu'au bout »).
        if (!j->outcome.faster && j->outcome.leadThrough > 0 && env.onLead)
            env.onLead(j->outcome.leadRun, j->outcome.leadThrough, j->outcome.lead, "conseil " + std::to_string(spec.id));
        j->done = true;
    });
    std::lock_guard<std::mutex> l(m_);
    target_ = std::move(fresh);
}

void AdviceArm::run(const std::vector<Sim*>& sims, const Slice& slice) {
    const auto t0 = std::chrono::steady_clock::now();
    const std::optional<TasAdvice> a = board_.current();
    if (!a || a->kind == TasAdvice::Kind::Target) {
        // Nothing to test, or a Target advice: its worker has the core (AdviceArm::tick); the slice's core
        // waits for its end (the director gave it for an advice).
        while (!slice.over()) std::this_thread::sleep_for(std::chrono::milliseconds(50));
        if (a) board_.spent(a->id, std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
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
            if (spec.kind == TasAdvice::Kind::Config || spec.kind == TasAdvice::Kind::Apply) {
                // A configuration of the memory: where Nova is in it (an Apply: at the place of its usage),
                // its maneuver now (an Apply: alone; a Config: searched more widely around it).
                r->advice.config = spec.config;
                r->advice.startFrame = spec.kind == TasAdvice::Kind::Apply ? spec.startFrame : -1;
                TrajectoryMemory* mem = memory_;
                r->advice.variations = [spec, reach, mem](int8_t dir, int, const std::vector<std::pair<int8_t, std::string>>& keys, const Maneuver&) {
                    const auto e = mem ? mem->find(spec.config) : std::nullopt;
                    if (!e) return std::vector<Maneuver>{};
                    if (spec.kind == TasAdvice::Kind::Apply) return std::vector<Maneuver>{e->maneuver};
                    return configVariations(e->maneuver, dir, keys, reach);
                };
            } else {
                r->advice.variations = [spec, reach](int8_t dir, int event, const std::vector<std::pair<int8_t, std::string>>& keys, const Maneuver& base) {
                    return adviceVariations(spec, dir, event, keys, reach, &base);
                };
            }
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
