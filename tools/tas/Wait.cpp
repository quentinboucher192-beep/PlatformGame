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
    const size_t hi = w.acts;  // (the run's own opening: a press must open it sooner)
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
    // Where the run's rest is taken up: Nova at the same place (24 px), moving the same way, the same milestones, after
    // the passage opened in the run (and before it is far past the wait).
    const size_t jLo = w.acts, jHi = std::min({g.exitAt, run.size(), study.milestones.size()}) - 1;
    const size_t jEnd = std::min(jHi, w.to + 360);
    auto joinOf = [&](Vec2 feet, Vec2 vel, int milestones) -> size_t {
        size_t best = kNone;
        float score = 1.0e9f;
        for (size_t j = jLo; j <= jEnd && j < g.feet.size(); ++j) {
            if (study.milestones[j] != milestones) continue;
            const float d = (g.feet[j] - feet).length();
            if (d > 24.0f) continue;
            if (std::abs(g.vel[j].x - vel.x) > 120.0f) continue;
            const float s = d + 0.05f * (g.vel[j] - vel).length();
            if (s < score) score = s, best = j;
        }
        return best;
    };
    auto at = sim.take();
    for (const WaitPress& p : presses) {
        const std::vector<InputFrame> frames = withPress(run, p);
        // The moments to take the rest up: before the run stands still, as it does, and a little after.
        std::vector<size_t> switches;
        for (int d : {-45, -20, 0, 20}) {
            const auto k = static_cast<std::ptrdiff_t>(w.from) + d;
            if (k > static_cast<std::ptrdiff_t>(aimLast(p) + 2) && static_cast<size_t>(k) < w.acts) switches.push_back(static_cast<size_t>(k));
        }
        if (switches.empty()) continue;
        A.restore(sim.origin());
        size_t i = 0;
        for (size_t k : switches) {
            for (; i < k; ++i) A.step(frames[i]), ++played;
            if (door && !door->isOpen()) continue;  // (the press has not opened it yet)
            const Player& pl = W.player();
            if (!pl.alive()) break;
            const size_t j = joinOf(pl.feet(), pl.vel, sim.measure(0).milestones);
            if (j == kNone || j <= k) continue;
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
            bool dup = false;
            for (const WaitCandidate& o : out) dup = dup || (o.press.at == c.press.at && o.press.key == c.press.key && o.press.dirX == c.press.dirX && o.joinAt - o.switchAt == j - k);
            if (!dup) out.push_back(std::move(c));
            A.restore(*at);
        }
    }
    sim.give(std::move(at));
    A.restore(sim.origin());
    if (steps) *steps += played;
    std::stable_sort(out.begin(), out.end(), [](const WaitCandidate& x, const WaitCandidate& y) {
        const bool fx = x.clock >= 0.0f, fy = y.clock >= 0.0f;
        if (fx != fy) return fx;
        if (fx) return x.clock < y.clock;
        return x.lead > y.lead;
    });
    // Then the press alone, the run's inputs after it as they are (a search of the section goes on from its states: the
    // passage open sooner, the wait not skipped by the run's own inputs), the earliest presses first.
    const size_t joined = std::min(out.size(), count > 2 ? count - 2 : count);
    out.resize(joined);
    for (size_t k = 0; k < presses.size() && out.size() < count; ++k) {
        WaitCandidate c;
        c.press = presses[k];
        c.frames = withPress(run, presses[k]);
        out.push_back(std::move(c));
    }
    return out;
}

}  // namespace cosmic::tas
