#include "tools/tas/Wait.h"

#include <algorithm>
#include <cmath>
#include <memory>

#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"
#include "game/levels/LevelData.h"
#include "game/player/Player.h"
#include "game/powers/Power.h"
#include "tools/tas/Sim.h"

namespace cosmic::tas {

namespace {

constexpr size_t kNone = MechanismWait::kNone;
constexpr float kNear = 900.0f;     // px: the probe starts where Nova comes this near the mechanism...
constexpr float kBackSeconds = 12.0f;  // ...at most this long before the wait
constexpr int kProbeStep = 4;       // frames between two probes (then the frames between, at the first that works)
constexpr int kProbeHorizon = 132;  // frames played after the key acts (a shot's flight: 300 to 420 px at 330 to 380 px/s)
constexpr int64_t kProbeCap = 900000;  // frames simulated by one probe at most
constexpr float kJoinPx = 40.0f;    // a candidate takes the run's rest up where Nova is this near her place in the run
constexpr size_t kJoinStep = 6;     // frames between two moments a candidate may take it up
constexpr size_t kJoinsPerPress = 3;  // the rests played on per press at most (the nearest)
constexpr int kPauseStep = 12;      // frames between two pauses tried before the run's rest is taken up

/// The ids of a comma-separated list (a « targets » or « doors » property).
std::vector<std::string> idList(const std::string& s) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == ',' || c == ';' || c == ' ') {
            if (!cur.empty()) out.push_back(cur), cur.clear();
        } else {
            cur += c;
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

bool lists(const std::string& list, const std::string& id) {
    for (const std::string& x : idList(list))
        if (x == id) return true;
    return false;
}

/// The level's object that opens the door `door`: one whose « targets » name it (a receptor, a lever, a trigger...), or an
/// arena whose « doors » do. Empty: none.
const LevelObject* openerOf(const LevelData& level, const std::string& door) {
    for (const LevelObject& o : level.objects)
        if (o.id != door && lists(o.propStr("targets"), door)) return &o;
    for (const LevelObject& o : level.objects)
        if (o.type == "combat_zone" && lists(o.propStr("doors"), door)) return &o;
    return nullptr;
}

const DoorEntity* doorById(const GameWorld& w, const std::string& id) {
    for (const auto& e : w.entities())
        if (e->id() == id)
            if (const auto* d = dynamic_cast<const DoorEntity*>(e.get())) return d;
    return nullptr;
}

constexpr uint32_t kDirMask = keyBit(Action::MoveLeft) | keyBit(Action::MoveRight) | keyBit(Action::MoveUp) | keyBit(Action::MoveDown);

/// The last frame of a press where the direction is the one it acts with (pressed; a charged power: let go).
size_t aimLast(const WaitPress& p) { return p.hold > 1 ? p.at + static_cast<size_t>(p.hold) : p.at; }
size_t aimFirst(const WaitPress& p) { return p.hold > 1 ? p.at + static_cast<size_t>(p.hold) - 1 : p.at; }

/// `f` is the run's frames from `base`: `p` pressed over them, the presses and releases recomputed around it from the
/// keys held before `base` (`prevHeld`).
void applyPress(std::vector<InputFrame>& f, size_t base, const WaitPress& p, uint32_t prevHeld) {
    if (p.key < 0 || f.empty()) return;
    const size_t end = base + f.size();
    for (size_t i = std::max(base, p.at); i < end && i < p.at + static_cast<size_t>(p.hold); ++i) f[i - base].held |= 1u << p.key;
    for (size_t i = std::max(base, aimFirst(p)); i < end && i <= aimLast(p); ++i) {
        InputFrame& x = f[i - base];
        if (p.dirX == 0 && p.dirY == 0) break;
        x.held &= ~kDirMask;
        if (p.dirX > 0) x.held |= keyBit(Action::MoveRight);
        if (p.dirX < 0) x.held |= keyBit(Action::MoveLeft);
        if (p.dirY > 0) x.held |= keyBit(Action::MoveDown);
        if (p.dirY < 0) x.held |= keyBit(Action::MoveUp);
        x.moveX = static_cast<int8_t>(p.dirX > 0 ? 127 : (p.dirX < 0 ? -127 : 0));
        x.moveY = static_cast<int8_t>(p.dirY > 0 ? 127 : (p.dirY < 0 ? -127 : 0));
    }
    // The presses and releases from the press to the frame after it acts.
    uint32_t prev = prevHeld;
    for (size_t i = base; i < end && i <= aimLast(p) + 1; ++i) {
        InputFrame& x = f[i - base];
        if (i >= p.at) {
            x.pressed = x.held & ~prev;
            x.released = prev & ~x.held;
        }
        prev = x.held;
    }
}

/// A key to try (probeEarliest): its press but for the frame.
struct Way {
    WaitPress p;
    bool found = false;
};

}  // namespace

std::string MechanismWait::describe() const {
    std::string s;
    switch (kind) {
        case Kind::Receptor: s = "récepteur " + mechanism; break;
        case Kind::Lever: s = "levier " + mechanism; break;
        case Kind::Arena: s = "arène " + mechanism; break;
        case Kind::Platform: s = "plateforme mobile " + mechanism; break;
        case Kind::Door: s = "porte " + mechanism; break;
    }
    if (!door.empty() && door != mechanism) s += " (porte " + door + ")";
    return s;
}

std::vector<InputFrame> withPress(const std::vector<InputFrame>& run, const WaitPress& p) {
    std::vector<InputFrame> out = run;
    if (p.at >= out.size()) return out;
    // (only the frames from the press on change)
    std::vector<InputFrame> tail(out.begin() + static_cast<std::ptrdiff_t>(p.at), out.end());
    applyPress(tail, p.at, p, p.at > 0 ? run[p.at - 1].held : 0);
    std::copy(tail.begin(), tail.end(), out.begin() + static_cast<std::ptrdiff_t>(p.at));
    return out;
}

WaitStudy studyWaits(Sim& sim, const std::vector<InputFrame>& run, const RunStudy& g, const WaitOptions& o) {
    WaitStudy out;
    if (!g.finishes() || g.potential.empty()) return out;
    const size_t n = std::min({g.exitAt, run.size(), g.potential.size() - 1, g.clockAt.size() - 1});
    ArenaWorld& A = sim.arena();
    A.restore(sim.origin());
    const GameWorld& W = sim.world();
    // The world's doors, moving platforms and arenas (an entity keeps its address in a world and its savestates).
    std::vector<const DoorEntity*> doors;
    std::vector<const MovingPlatformEntity*> plats;
    std::vector<const CombatZoneEntity*> zones;
    for (const auto& e : W.entities()) {
        if (const auto* d = dynamic_cast<const DoorEntity*>(e.get()); d && doors.size() < 64) doors.push_back(d);
        if (const auto* m = dynamic_cast<const MovingPlatformEntity*>(e.get())) plats.push_back(m);
        if (const auto* z = dynamic_cast<const CombatZoneEntity*>(e.get())) zones.push_back(z);
    }
    // Frame by frame: the doors open, the collider under Nova's feet, an arena fighting, the milestones.
    std::vector<uint64_t> open(n + 1, 0);
    std::vector<uint32_t> ground(n + 1, 0);
    std::vector<int16_t> fighting(n + 1, -1);
    out.milestones.assign(n + 1, 0);
    for (size_t i = 0; i <= n; ++i) {
        uint64_t m = 0;
        for (size_t k = 0; k < doors.size(); ++k)
            if (doors[k]->isOpen()) m |= 1ull << k;
        open[i] = m;
        const Player& p = W.player();
        ground[i] = p.grounded() ? p.groundCollider() : 0;
        for (size_t k = 0; k < zones.size(); ++k)
            if (zones[k]->fighting()) fighting[i] = static_cast<int16_t>(k);
        out.milestones[i] = static_cast<int16_t>(sim.measure(0).milestones);
        if (i < n) A.step(run[i]);
    }
    A.restore(sim.origin());
    const LevelData& level = W.level();
    auto sectionOf = [&](size_t f) {
        int s = 0;
        while (static_cast<size_t>(s) < g.ends.size() && g.ends[static_cast<size_t>(s)] <= f) ++s;
        return std::min(s, std::max(0, static_cast<int>(g.ends.size()) - 1));
    };
    const std::vector<float>& P = g.potential;  // (the furthest so far: it never goes down)
    for (size_t a = 1; a < n;) {
        if (!(g.clockAt[a] > 0.0f)) {
            ++a;
            continue;
        }
        // The first frame where the progress goes past where it is now.
        const auto it = std::upper_bound(P.begin() + static_cast<std::ptrdiff_t>(a), P.begin() + static_cast<std::ptrdiff_t>(n + 1), P[a] + o.stallPx);
        const size_t b = std::min(n, static_cast<size_t>(it - P.begin()));
        if (g.clockAt[b] - g.clockAt[a] < o.minSeconds) {
            ++a;
            continue;
        }
        MechanismWait w;
        w.from = a;
        w.to = b;
        w.clockFrom = g.clockAt[a];
        w.clockTo = g.clockAt[b];
        w.seconds = w.clockTo - w.clockFrom;
        w.feet = g.feet[a];
        w.section = sectionOf(a);
        // An arena fought for most of it: its fight, not a wait.
        size_t fights = 0;
        int zone = -1;
        for (size_t i = a; i < b; ++i)
            if (fighting[i] >= 0) ++fights, zone = fighting[i];
        const size_t late = std::min(n, b + 60);
        if (fights * 2 > b - a && zone >= 0) {
            w.kind = MechanismWait::Kind::Arena;
            w.mechanism = zones[static_cast<size_t>(zone)]->id();
            w.at = zones[static_cast<size_t>(zone)]->box.center();
        } else {
            // A door closed when it stalls that opens before it goes on (the nearest to Nova).
            int door = -1;
            size_t opened = kNone;
            float nearest = 1.0e9f;
            for (size_t k = 0; k < doors.size(); ++k) {
                if ((open[a] >> k) & 1ull) continue;
                size_t o2 = kNone;
                for (size_t i = a + 1; i <= late && o2 == kNone; ++i)
                    if ((open[i] >> k) & 1ull) o2 = i;
                if (o2 == kNone) continue;
                const float d = (doors[k]->box.center() - w.feet).length();
                if (d < 640.0f && d < nearest) nearest = d, door = static_cast<int>(k), opened = o2;
            }
            if (door >= 0) {
                const DoorEntity* d = doors[static_cast<size_t>(door)];
                w.door = d->id();
                w.acts = opened;
                w.at = d->box.center();
                w.mechanism = d->id();
                w.kind = MechanismWait::Kind::Door;
                if (const LevelObject* op = openerOf(level, d->id())) {
                    w.mechanism = op->id;
                    w.at = op->rect.center();
                    if (op->type == "receptor") w.kind = MechanismWait::Kind::Receptor;
                    else if (op->type == "lever") w.kind = MechanismWait::Kind::Lever;
                    else if (op->type == "combat_zone") w.kind = MechanismWait::Kind::Arena;
                }
            } else {
                // A moving platform boarded as it goes on (not the one under her feet when it stalled).
                const size_t from = b > a + 60 ? b - 60 : a;
                for (size_t i = from; i <= std::min(n, b + 120) && w.acts == kNone; ++i) {
                    if (ground[i] == 0 || ground[i] == ground[a]) continue;
                    for (const MovingPlatformEntity* m : plats)
                        if (m->colliderId() == ground[i]) {
                            w.kind = MechanismWait::Kind::Platform;
                            w.mechanism = m->id();
                            w.at = m->box.center();
                            w.acts = i;
                            break;
                        }
                }
                if (w.acts == kNone) {
                    a = b;  // (no mechanism: a stall of another kind)
                    continue;
                }
            }
        }
        if (w.acts != kNone) w.clockActs = g.clockAt[std::min(w.acts, n)];
        out.waits.push_back(std::move(w));
        a = b;
    }
    std::stable_sort(out.waits.begin(), out.waits.end(), [](const MechanismWait& x, const MechanismWait& y) { return x.seconds > y.seconds; });
    return out;
}

bool probeEarliest(Sim& sim, const std::vector<InputFrame>& run, const RunStudy& g, MechanismWait& w, int64_t* steps) {
    w.probed = true;
    w.ways.clear();
    if (!w.actionable() || w.acts == kNone || w.acts >= run.size() || w.from >= g.feet.size()) return false;
    ArenaWorld& A = sim.arena();
    const GameWorld& W = sim.world();
    const DoorEntity* door = doorById(W, w.door);
    if (!door) return false;
    // From where Nova nears the mechanism (the clock running), at most kBackSeconds before the wait.
    size_t lo = w.from;
    while (lo > 1 && (g.feet[lo - 1] - w.at).length() < kNear && w.from - lo < static_cast<size_t>(kBackSeconds * 120.0f) && g.clockAt[lo - 1] > 0.0f) --lo;
    // The run's own press that opens it (the last press of a key other than a direction or Jump while it waits): a probe
    // plays up to there only — what opens the passage after it is the run's own press, not the probe's.
    size_t hi = w.acts;
    for (size_t f = std::min(w.acts, run.size()); f-- > w.from;)
        if ((run[f].pressed & ~(kDirMask | keyBit(Action::Jump))) != 0) {
            hi = f;
            break;
        }
    int64_t played = 0;
    A.restore(sim.origin());
    for (size_t i = 0; i < lo; ++i) A.step(run[i]);
    played += static_cast<int64_t>(lo);
    auto cursor = sim.take();
    auto prev = sim.take();
    A.save(*cursor);
    size_t prevAt = kNone;
    std::vector<Way> ways;
    // The keys Nova may press there: each power carried that is not passive (a charged one: its least and its full
    // charge), toward the mechanism and away from it (and aimed up or down when it is above or below her), and Interact.
    auto addWays = [&](const Player& p, size_t t) {
        auto add = [&](int8_t key, int8_t dx, int8_t dy, int16_t hold, const std::string& power) {
            for (const Way& v : ways)
                if (v.p.key == key && v.p.dirX == dx && v.p.dirY == dy && v.p.hold == hold) return;
            Way v;
            v.p.key = key, v.p.dirX = dx, v.p.dirY = dy, v.p.hold = hold, v.p.power = power;
            ways.push_back(v);
        };
        if (w.kind == MechanismWait::Kind::Lever) add(static_cast<int8_t>(Action::Interact), 0, 0, 1, {});
        const float dy = w.at.y - p.box.center().y;
        const int8_t aimY = std::abs(dy) > 40.0f ? static_cast<int8_t>(dy > 0.0f ? 1 : -1) : 0;
        (void)t;
        for (const auto& pw : p.powers()) {
            if (pw->trigger() == PowerTrigger::Passive) continue;
            const auto key = static_cast<int8_t>(pw->key());
            if (key < 0 || key >= static_cast<int8_t>(Action::Count)) continue;
            const float charge = std::max(pw->def().param("chargeTime", 0.0f), pw->def().param("chargeMax", 0.0f));
            std::vector<int16_t> holds{1};
            if (charge > 0.0f) {
                const int full = std::clamp(static_cast<int>(std::lround(charge * 120.0f)), 30, 220);
                holds = {31, static_cast<int16_t>(full + 1)};
            }
            for (int16_t h : holds)
                for (int8_t dx : {static_cast<int8_t>(1), static_cast<int8_t>(-1)}) {
                    add(key, dx, 0, h, pw->id());
                    if (aimY != 0) add(key, dx, aimY, h, pw->id());
                }
        }
    };
    // `v` pressed at `t` from the world saved in `s` (the run's state at t): the frame the passage opens (kNone: it
    // does not open before the run's own opening, or Nova dies).
    auto tryAt = [&](const ArenaWorld::State& s, size_t t, const Way& v) -> size_t {
        A.restore(s);
        if (door->isOpen()) return kNone;
        const int deaths = W.stats().deaths;
        WaitPress p = v.p;
        p.at = t;
        const size_t end = std::min({run.size(), hi, t + static_cast<size_t>(p.hold) + kProbeHorizon});
        if (end <= t) return kNone;
        std::vector<InputFrame> f(run.begin() + static_cast<std::ptrdiff_t>(t), run.begin() + static_cast<std::ptrdiff_t>(end));
        applyPress(f, t, p, t > 0 ? run[t - 1].held : 0);
        for (size_t k = 0; k < f.size(); ++k) {
            A.step(f[k]);
            ++played;
            if (door->isOpen()) return t + k + 1;
            if (sim.broken(deaths)) return kNone;
        }
        return kNone;
    };
    for (size_t t = lo; t < hi && played < kProbeCap; t += kProbeStep) {
        A.restore(*cursor);
        addWays(W.player(), t);
        const uint32_t before = t > 0 ? run[t - 1].held : 0;
        for (Way& v : ways) {
            if (v.found || (before & (1u << v.p.key)) != 0) continue;
            size_t opens = tryAt(*cursor, t, v);
            if (opens == kNone) continue;
            size_t at = t;
            // The frames between the last probe (it did not open it there) and this one, the earliest first.
            if (prevAt != kNone && prevAt + 1 < t) {
                A.restore(*prev);
                A.step(run[prevAt]);
                ++played;
                auto s = sim.take();
                for (size_t u = prevAt + 1; u < t; ++u) {
                    A.save(*s);
                    if ((run[u - 1].held & (1u << v.p.key)) == 0)
                        if (const size_t o2 = tryAt(*s, u, v); o2 != kNone) {
                            at = u, opens = o2;
                            break;
                        }
                    A.restore(*s);
                    A.step(run[u]);
                    ++played;
                }
                sim.give(std::move(s));
            }
            v.found = true;
            v.p.at = at;
            v.p.opens = opens;
        }
        bool all = !ways.empty();
        for (const Way& v : ways) all = all && v.found;
        if (all) break;
        // On to the next probe (the state at t kept for the frames between).
        A.restore(*cursor);
        std::swap(prev, cursor);
        prevAt = t;
        for (size_t u = t; u < t + kProbeStep && u < run.size(); ++u) A.step(run[u]);
        played += kProbeStep;
        A.save(*cursor);
    }
    sim.give(std::move(cursor));
    sim.give(std::move(prev));
    A.restore(sim.origin());
    if (steps) *steps += played;
    for (const Way& v : ways)
        if (v.found) w.ways.push_back(v.p);
    std::stable_sort(w.ways.begin(), w.ways.end(), [](const WaitPress& x, const WaitPress& y) { return x.opens < y.opens; });
    return !w.ways.empty();
}

std::vector<WaitCandidate> waitCandidates(Sim& sim, const RunStudy& g, const WaitStudy& study, const MechanismWait& w, size_t count, int64_t* steps) {
    std::vector<WaitCandidate> out;
    const std::vector<InputFrame>& run = g.frames;
    if (w.ways.empty() || w.acts == kNone || run.empty() || !g.finishes()) return out;
    ArenaWorld& A = sim.arena();
    const GameWorld& W = sim.world();
    const DoorEntity* door = doorById(W, w.door);
    int64_t played = 0;
    // The presses: each way at its earliest frame, then a few frames later (another moment for what follows), the
    // earliest ways first.
    std::vector<WaitPress> presses;
    for (int d : {0, 8, 20, 40})
        for (const WaitPress& way : w.ways) {
            WaitPress p = way;
            p.at += static_cast<size_t>(d);
            if (p.at + static_cast<size_t>(p.hold) + 2 >= w.acts) continue;
            bool dup = false;
            for (const WaitPress& q : presses) dup = dup || (q.at == p.at && q.key == p.key && q.dirX == p.dirX && q.dirY == p.dirY && q.hold == p.hold);
            if (!dup) presses.push_back(p);
            if (presses.size() >= 8) break;
        }
    // Where the run's rest is taken up: after the passage opened in the run (and before it is far past the wait), Nova at
    // the same place (kJoinPx), moving the same way, in the same world (the same milestones: the passage open, its
    // mechanism acted, as in the candidate).
    const size_t jHi = std::min({g.exitAt, run.size(), study.milestones.size(), g.feet.size()}) - 1;
    const size_t jEnd = std::min(jHi, w.to + 360);
    struct Join {
        float score = 1.0e9f;
        size_t k = 0, j = kNone;
    };
    auto joinOf = [&](Vec2 feet, Vec2 vel, int milestones) -> Join {
        Join best;
        for (size_t j = w.acts; j <= jEnd; ++j) {
            if (study.milestones[j] != milestones) continue;
            const float d = (g.feet[j] - feet).length();
            if (d > kJoinPx) continue;
            if (g.vel[j].x * vel.x < 0.0f && std::abs(g.vel[j].x - vel.x) > 60.0f) continue;
            const float sc = d + 0.05f * (g.vel[j] - vel).length();
            if (sc < best.score) best.score = sc, best.j = j;
        }
        return best;
    };
    auto at = sim.take();
    for (const WaitPress& p : presses) {
        const std::vector<InputFrame> frames = withPress(run, p);
        // The moments to take the rest up: every few frames from just after the press acts to a little after the run
        // began to wait (the press opened the passage), the nearest to the run's states first.
        const size_t kLo = aimLast(p) + 2, kHi = std::min(w.acts, w.from + 60);
        if (kLo >= kHi) continue;
        std::vector<Join> joins;
        A.restore(sim.origin());
        for (size_t i = 0; i < kHi; ++i) {
            A.step(frames[i]);
            ++played;
            const size_t k = i + 1;
            if (k < kLo || (k - kLo) % kJoinStep != 0 || (door && !door->isOpen())) continue;
            const Player& pl = W.player();
            if (!pl.alive()) break;
            Join jn = joinOf(pl.feet(), pl.vel, sim.measure(0).milestones);
            if (jn.j == kNone || jn.j <= k) continue;
            jn.k = k;
            joins.push_back(jn);
        }
        std::stable_sort(joins.begin(), joins.end(), [](const Join& x, const Join& y) { return x.score < y.score; });
        std::vector<Join> picked;
        for (const Join& jn : joins) {
            bool close = false;
            for (const Join& q : picked) close = close || (jn.k > q.k ? jn.k - q.k : q.k - jn.k) < 24;
            if (!close) picked.push_back(jn);
            if (picked.size() >= kJoinsPerPress) break;
        }
        std::stable_sort(picked.begin(), picked.end(), [](const Join& x, const Join& y) { return x.k < y.k; });
        A.restore(sim.origin());
        size_t i = 0;
        for (const Join& jn : picked) {
            const size_t k = jn.k, j = jn.j;
            for (; i < k; ++i) A.step(frames[i]), ++played;
            A.save(*at);
            WaitCandidate c;
            c.press = p;
            c.switchAt = k;
            c.joinAt = j;
            c.lead = static_cast<float>(j - k) / 120.0f;
            size_t n = 0;
            const float clock = sim.playToExit(*at, run, j, g.clock - 1.0e-4f, &n, frames[k - 1].held);
            played += static_cast<int64_t>(n);
            c.frames.assign(frames.begin(), frames.begin() + static_cast<std::ptrdiff_t>(k));
            const size_t first = c.frames.size();
            c.frames.insert(c.frames.end(), run.begin() + static_cast<std::ptrdiff_t>(j), run.end());
            if (c.frames.size() > first) {
                c.frames[first].pressed = c.frames[first].held & ~frames[k - 1].held;
                c.frames[first].released = frames[k - 1].held & ~c.frames[first].held;
            }
            if (clock >= 0.0f && clock + 1.0e-6f < g.clock) {
                c.clock = clock;
                c.frames.resize(first + n);
            }
            bool dup = false;  // (another direction at the same frame that comes to the same: once)
            for (const WaitCandidate& o : out) dup = dup || (o.press.at == c.press.at && o.switchAt == k && o.joinAt == j && o.clock == c.clock);
            if (!dup) out.push_back(std::move(c));
            A.restore(*at);
        }
    }
    // The rest taken up after a pause (Nova standing still where she takes it up): the run's rest met the zone's moving
    // elements after its whole wait — a shorter pause meets them at another moment of their cycles. The shortest pause
    // after which the rest still finishes sooner is a faster run; a few pauses are ways for the search (what follows met
    // at other moments). From the joined candidate with the largest lead.
    std::vector<WaitCandidate> paused;
    {
        const WaitCandidate* base = nullptr;
        for (const WaitCandidate& c : out)
            if (c.clock < 0.0f && c.joinAt > c.switchAt && (!base || c.lead > base->lead)) base = &c;
        if (base) {
            const WaitCandidate b = *base;
            const size_t k = b.switchAt, j = b.joinAt;
            A.restore(sim.origin());
            for (size_t i = 0; i < k; ++i) A.step(b.frames[i]), ++played;
            A.save(*at);
            const uint32_t held = b.frames[k - 1].held;
            auto idle = [&](int f) {
                InputFrame x;
                if (f == 0) x.released = held;
                return x;
            };
            auto tail = sim.take();
            // The rest after `wait` frames standing: its clock at the exit (negative: not sooner than the run), its frames.
            auto tryPause = [&](int wait, size_t* n) {
                A.restore(*at);
                for (int f = 0; f < wait; ++f) A.step(idle(f));
                A.save(*tail);
                const float c = sim.playToExit(*tail, run, j, g.clock - 1.0e-4f, n, 0);
                played += wait + static_cast<int64_t>(*n);
                return c;
            };
            auto make = [&](int wait, float clock, size_t n) {
                WaitCandidate c = b;
                c.pause = wait;
                c.lead = static_cast<float>(static_cast<int>(j - k) - wait) / 120.0f;
                c.frames.assign(b.frames.begin(), b.frames.begin() + static_cast<std::ptrdiff_t>(k));
                for (int f = 0; f < wait; ++f) c.frames.push_back(idle(f));
                const size_t first = c.frames.size();
                c.frames.insert(c.frames.end(), run.begin() + static_cast<std::ptrdiff_t>(j), run.end());
                if (c.frames.size() > first) c.frames[first].pressed = c.frames[first].held, c.frames[first].released = 0;  // (from nothing held)
                c.clock = clock;
                if (clock >= 0.0f) c.frames.resize(first + n);
                return c;
            };
            const int most = static_cast<int>(j - k);
            for (int wait = kPauseStep; wait < most && played < kProbeCap; wait += kPauseStep) {
                size_t n = 0;
                float c = tryPause(wait, &n);
                if (c < 0.0f) continue;
                int at2 = wait;
                for (int w2 = wait - kPauseStep + 1; w2 < wait; ++w2) {  // (the frames between, the shortest first)
                    size_t n2 = 0;
                    if (const float c2 = tryPause(w2, &n2); c2 >= 0.0f) {
                        at2 = w2, c = c2, n = n2;
                        break;
                    }
                }
                if (at2 != wait) tryPause(at2, &n);  // (its frames counted again: n)
                paused.push_back(make(at2, c, n));
                break;
            }
            for (float sec : {0.4f, 0.8f, 1.6f, 3.2f}) {
                const int wait = static_cast<int>(std::lround(sec * 120.0f));
                if (wait < most) paused.push_back(make(wait, -1.0f, 0));
            }
            sim.give(std::move(tail));
        }
    }
    sim.give(std::move(at));
    A.restore(sim.origin());
    if (steps) *steps += played;
    // In order: those that finish sooner (the fastest first), the joins (the largest leads first), the pauses, then the
    // press alone (the run's inputs after it as they are: a search of the section goes on from its states).
    std::vector<WaitCandidate> all;
    for (const auto* list : {&out, &paused})
        for (const WaitCandidate& c : *list)
            if (c.clock >= 0.0f) all.push_back(c);
    std::stable_sort(all.begin(), all.end(), [](const WaitCandidate& x, const WaitCandidate& y) { return x.clock < y.clock; });
    std::vector<WaitCandidate> joins;
    for (const WaitCandidate& c : out)
        if (c.clock < 0.0f) joins.push_back(c);
    std::stable_sort(joins.begin(), joins.end(), [](const WaitCandidate& x, const WaitCandidate& y) { return x.lead > y.lead; });
    for (size_t k = 0; k < joins.size() && k < 2; ++k) all.push_back(joins[k]);
    for (const WaitCandidate& c : paused)
        if (c.clock < 0.0f) all.push_back(c);
    for (size_t k = 0; k < presses.size() && k < 2; ++k) {
        WaitCandidate c;
        c.press = presses[k];
        c.frames = withPress(run, presses[k]);
        all.push_back(std::move(c));
    }
    if (all.size() > count) all.resize(count);
    out = std::move(all);
    return out;
}

}  // namespace cosmic::tas
