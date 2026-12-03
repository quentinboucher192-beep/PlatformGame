#include "tools/tas/Rendezvous.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <optional>
#include <unordered_set>

#include "engine/core/Random.h"
#include "game/gameplay/GameWorld.h"
#include "game/player/Player.h"
#include "game/powers/Power.h"
#include "tools/tas/Phase.h"
#include "tools/tas/Sim.h"
#include "tools/tas/Transposition.h"

namespace cosmic::tas {

namespace {

constexpr float kStep = 1.0f / 120.0f;

uint8_t stateClass(PlayerState s) {
    switch (s) {
        case PlayerState::Idle:
        case PlayerState::Run: return 0;
        case PlayerState::Slide: return 1;
        case PlayerState::Crouch: return 2;
        case PlayerState::Jump:
        case PlayerState::Fall: return 3;
        case PlayerState::WallSlide: return 4;
        case PlayerState::Dash: return 5;
        default: return static_cast<uint8_t>(10 + static_cast<int>(s));
    }
}

uint64_t worldKey(const Progress& p) {
    uint64_t h = 1469598103934665603ull;
    for (uint64_t v : {static_cast<uint64_t>(p.milestones), p.powerSet, static_cast<uint64_t>(p.fighting ? 1 : 0), static_cast<uint64_t>(p.enemiesLeft)})
        h = (h ^ v) * 1099511628211ull;
    return h;
}

/// A move of the beam: a few frames of a player's inputs (as the search's).
struct Move {
    int8_t dir = 0, vert = 0;
    uint8_t len = 12;
    uint8_t jumpAt = 255, jumpHold = 0, jump2At = 255, jump2Hold = 0;
    int8_t key = -1;
    uint8_t keyAt = 0, keyHold = 1;
    InputFrame want(int t) const {
        InputFrame f;
        if (dir > 0) f.held |= keyBit(Action::MoveRight), f.moveX = 127;
        if (dir < 0) f.held |= keyBit(Action::MoveLeft), f.moveX = -127;
        if (vert > 0) f.held |= keyBit(Action::MoveDown), f.moveY = 127;
        if (vert < 0) f.held |= keyBit(Action::MoveUp), f.moveY = -127;
        if (t >= jumpAt && t < jumpAt + jumpHold) f.held |= keyBit(Action::Jump);
        if (t >= jump2At && t < jump2At + jump2Hold) f.held |= keyBit(Action::Jump);
        if (key >= 0 && t >= keyAt && t < keyAt + keyHold) f.held |= 1u << key;
        return f;
    }
};

struct Node {
    std::unique_ptr<ArenaWorld::State> snap;
    std::vector<InputFrame> frames;  // from the deviated state
    uint32_t held = 0;
    int waypoint = 0;
};

struct Meeting {
    std::vector<InputFrame> frames;  // from the deviated state to the meeting
    size_t j = 0;                    // the reference's frame met
    float lead = 0.0f;
    uint32_t held = 0;
    bool random = false;             // the random generator was the reference's there
};

}  // namespace

RendezvousTrack rendezvousTrack(Sim& sim, const RunStudy& ref) {
    RendezvousTrack t;
    sim.arena().restore(sim.origin());
    int wp = 0;
    const size_t n = std::min(ref.exitAt, ref.frames.size());
    for (size_t i = 0; i <= n; ++i) {
        const Player& p = sim.world().player();
        const Progress pr = sim.measure(wp);
        wp = pr.waypoint;
        t.grounded.push_back(p.grounded() ? 1 : 0);
        t.state.push_back(stateClass(p.state()));
        t.airJumps.push_back(static_cast<int8_t>(p.airJumpsLeft()));
        t.energy.push_back(p.energy);
        t.world.push_back(worldKey(pr));
        t.random.push_back(sim.world().gameplayRngState());
        if (i < n) sim.arena().step(ref.frames[i]);
    }
    sim.arena().restore(sim.origin());
    return t;
}

RendezvousResult rendezvous(Sim& sim, const RunStudy& ref, const RendezvousTrack& track, const std::vector<InputFrame>& prefix, const RendezvousOptions& o,
                            const std::function<bool()>& over) {
    RendezvousResult out;
    out.why = "no_meet";
    if (!ref.finishes() || track.size() == 0 || ref.feet.empty()) return out;
    auto stopped = [&] { return over && over(); };
    // The deviated state: the prefix played from the load.
    auto root = sim.take();
    sim.arena().restore(sim.origin());
    for (const InputFrame& f : prefix) sim.arena().step(f);
    sim.arena().save(*root);
    const uint32_t rootHeld = prefix.empty() ? 0 : prefix.back().held;
    const Progress start = sim.measure(0);
    const int deaths = sim.world().stats().deaths;
    const float clock0 = sim.world().timer().elapsed();
    // Where the reference was as far along the route: the meetings are looked for from a little before it.
    const size_t last = std::min(track.size(), ref.clockAt.size()) - 1;
    const size_t j0 = std::min(ref.frameAtPotential(start.potential), last);
    const size_t jLo = j0 > 120 ? j0 - 120 : 0;
    const size_t jHi = std::min(last, j0 + static_cast<size_t>(o.window * 120.0f));
    // The keys worth pressing: the powers carried (their keys), the attack.
    std::vector<int8_t> keys = {static_cast<int8_t>(Action::Attack)};
    for (const auto& pw : sim.world().player().powers())
        if (pw->trigger() != PowerTrigger::Passive) keys.push_back(static_cast<int8_t>(pw->key()));
    Random rng(o.seed * 2654435761u + 97u);
    TranspositionTable table(4096, 16);
    std::vector<Meeting> meetings;
    float nearest = 1.0e9f;
    // A state now: the closest later state of the reference (its value: frames ahead, minus a frame per 2 px off).
    auto value = [&](const Player& p, float clock, bool& meets, size_t& meetJ, const Progress* pr) {
        const Vec2 f = p.feet();
        const bool grounded = p.grounded();
        const uint8_t cls = stateClass(p.state());
        float best = -1.0e9f;
        meets = false;
        for (size_t j = jLo; j <= jHi; ++j) {
            const float leadS = ref.clockAt[j] - clock;
            if (leadS < -o.behind) continue;
            const float dx = std::abs(f.x - ref.feet[j].x), dy = std::abs(f.y - ref.feet[j].y);
            const float d = dx + dy + 0.05f * (p.vel - ref.vel[j]).length();
            nearest = std::min(nearest, d);
            const float v = leadS * 120.0f - 0.5f * d;
            if (v > best) best = v;
            if (pr && dx <= o.pos && dy <= o.pos && grounded == (track.grounded[j] != 0) && cls == track.state[j] && std::abs(p.vel.x - ref.vel[j].x) <= o.velX &&
                (grounded || (std::abs(p.vel.y - ref.vel[j].y) <= o.velY && p.airJumpsLeft() == track.airJumps[j])) && p.energy + 1.0f >= track.energy[j] &&
                worldKey(*pr) == track.world[j] && (!o.sameRandom || sim.world().gameplayRngState() == track.random[j]) && (!meets || j > meetJ)) {
                meets = true;
                meetJ = j;
            }
        }
        return best;
    };
    std::vector<Node> beam;
    {
        Node n;
        n.snap = sim.take();
        sim.arena().save(*n.snap);
        n.held = rootHeld;
        n.waypoint = start.waypoint;
        beam.push_back(std::move(n));
    }
    const int gens = std::max(1, static_cast<int>(o.horizon * 120.0f) / std::max(1, o.len));
    int firstMeet = -1;
    for (int gen = 0; gen < gens && !beam.empty(); ++gen) {
        if (stopped()) {
            out.why = "stopped";
            break;
        }
        if (firstMeet >= 0 && gen - firstMeet >= o.settle) break;
        struct Cand {
            int parent = 0;
            std::vector<InputFrame> frames;
            uint32_t held = 0;
            int waypoint = 0;
            float value = 0.0f;
            uint64_t cell = 0;
        };
        std::vector<Cand> cands;
        for (size_t b = 0; b < beam.size(); ++b) {
            const Node& n = beam[b];
            std::vector<Move> moves;
            const uint8_t len = static_cast<uint8_t>(o.len);
            const uint8_t j0k = (n.held & keyBit(Action::Jump)) ? 1 : 0;
            auto basic = [&](int8_t dir, uint8_t hold, int8_t vert) {
                Move m;
                m.len = len;
                m.dir = dir;
                m.vert = vert;
                if (hold) m.jumpAt = j0k, m.jumpHold = hold;
                return m;
            };
            moves.push_back(basic(1, 0, 0));
            moves.push_back(basic(1, len, 0));
            moves.push_back(basic(-1, 0, 0));
            moves.push_back(basic(0, 0, 0));
            moves.push_back(basic(1, 0, 1));
            moves.push_back(basic(-1, len, 0));
            if (j0k) {
                // The jump already held: kept held (its height), all of the move or part of it, before anything else.
                for (const uint8_t keep : {len, static_cast<uint8_t>(std::max(1, o.len / 2))}) {
                    Move m = basic(1, 0, 0);
                    m.jumpAt = 0, m.jumpHold = keep;
                    moves.insert(moves.begin(), m);
                }
            }
            while (static_cast<int>(moves.size()) < o.moves) {
                Move m;
                m.len = len;
                const float d = rng.unit();
                m.dir = d < 0.5f ? 1 : (d < 0.8f ? -1 : 0);
                if (j0k && rng.chance(0.5f)) {
                    m.jumpAt = 0;  // (the jump held on: its height)
                    m.jumpHold = static_cast<uint8_t>(rng.rangeInt(1, o.len));
                } else if (rng.chance(0.6f)) {
                    m.jumpAt = static_cast<uint8_t>(j0k + (rng.chance(0.4f) ? rng.rangeInt(0, o.len / 2) : 0));
                    m.jumpHold = static_cast<uint8_t>(rng.rangeInt(1, o.len));
                    if (rng.chance(0.3f)) {
                        const int at = m.jumpAt + m.jumpHold + 1 + rng.rangeInt(0, 4);
                        if (at < o.len) m.jump2At = static_cast<uint8_t>(at), m.jump2Hold = static_cast<uint8_t>(rng.rangeInt(1, std::max(2, o.len - at)));
                    }
                }
                if (rng.chance(0.35f)) {
                    m.key = keys[static_cast<size_t>(rng.rangeInt(0, static_cast<int>(keys.size()) - 1))];
                    m.keyAt = static_cast<uint8_t>(((n.held >> m.key) & 1u) + rng.rangeInt(0, o.len / 2));
                    m.keyHold = static_cast<uint8_t>(rng.chance(0.6f) ? 1 : rng.rangeInt(2, o.len));
                }
                if (rng.chance(0.15f)) m.vert = rng.chance(0.7f) ? 1 : -1;
                moves.push_back(m);
            }
            for (const Move& m : moves) {
                sim.arena().restore(*n.snap);
                Cand c;
                c.parent = static_cast<int>(b);
                c.held = n.held;
                bool broke = false;
                for (int t = 0; t < m.len; ++t) {
                    InputFrame f = m.want(t);
                    f.pressed = f.held & ~c.held;
                    f.released = c.held & ~f.held;
                    c.held = f.held;
                    sim.arena().step(f);
                    c.frames.push_back(f);
                    if (sim.broken(deaths) || sim.atExit()) {
                        broke = !sim.atExit();
                        break;
                    }
                    // A meeting? (the world compared only where Nova is already in place)
                    const Player& p = sim.world().player();
                    bool meets = false;
                    size_t mj = 0;
                    const float clock = sim.world().timer().elapsed();
                    std::optional<Progress> pr;
                    bool close = false;
                    for (size_t j = jLo; j <= jHi && !close; ++j)
                        close = std::abs(p.feet().x - ref.feet[j].x) <= o.pos && std::abs(p.feet().y - ref.feet[j].y) <= o.pos && ref.clockAt[j] + o.behind >= clock;
                    if (close) {
                        pr = sim.measure(n.waypoint);
                        value(p, clock, meets, mj, &*pr);
                    }
                    if (meets) {
                        const float lead = ref.clockAt[mj] - clock;
                        bool dup = false;
                        for (Meeting& x : meetings)
                            if (x.j == mj) {
                                dup = true;
                                if (lead > x.lead) {
                                    x.lead = lead;
                                    x.frames = n.frames;
                                    x.frames.insert(x.frames.end(), c.frames.begin(), c.frames.end());
                                    x.held = c.held;
                                    x.random = sim.world().gameplayRngState() == track.random[mj];
                                }
                            }
                        if (!dup) {
                            Meeting x;
                            x.j = mj;
                            x.lead = lead;
                            x.frames = n.frames;
                            x.frames.insert(x.frames.end(), c.frames.begin(), c.frames.end());
                            x.held = c.held;
                            x.random = sim.world().gameplayRngState() == track.random[mj];
                            meetings.push_back(std::move(x));
                        }
                        if (firstMeet < 0) firstMeet = gen;
                    }
                }
                ++out.tried;
                if (broke) continue;
                const Progress pr = sim.measure(n.waypoint);
                if (pr.rejected || pr.finished) continue;
                if (o.table && transposable(sim.world()) && table.seen(searchStateDigest(sim.world(), c.held), sim.arena().steps())) {
                    ++out.duplicates;
                    continue;
                }
                bool meets = false;
                size_t mj = 0;
                c.value = value(sim.world().player(), sim.world().timer().elapsed(), meets, mj, nullptr);
                c.waypoint = pr.waypoint;
                c.cell = pr.cell;
                cands.push_back(std::move(c));
            }
        }
        if (cands.empty()) break;
        // The next generation: the best values, one per place and situation (a few others for diversity).
        std::vector<size_t> order(cands.size());
        for (size_t i = 0; i < order.size(); ++i) order[i] = i;
        std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return cands[a].value > cands[b].value; });
        std::unordered_set<uint64_t> cells;
        std::vector<size_t> keep;
        for (size_t i : order) {
            if (static_cast<int>(keep.size()) >= o.beam) break;
            if (cells.insert(cands[i].cell).second || rng.chance(0.15f)) keep.push_back(i);
        }
        std::vector<Node> next;
        for (size_t i : keep) {
            Cand& c = cands[i];
            const Node& parent = beam[static_cast<size_t>(c.parent)];
            sim.arena().restore(*parent.snap);
            for (const InputFrame& f : c.frames) sim.arena().step(f);
            Node n;
            n.snap = sim.take();
            sim.arena().save(*n.snap);
            n.frames = parent.frames;
            n.frames.insert(n.frames.end(), c.frames.begin(), c.frames.end());
            n.held = c.held;
            n.waypoint = c.waypoint;
            next.push_back(std::move(n));
        }
        for (Node& n : beam) sim.give(std::move(n.snap));
        beam = std::move(next);
    }
    for (Node& n : beam) sim.give(std::move(n.snap));
    out.duplicates += 0;
    out.meetings = static_cast<int>(meetings.size());
    out.nearest = nearest < 1.0e8f ? nearest : -1.0f;
    if (meetings.empty()) {
        sim.give(std::move(root));
        sim.arena().restore(sim.origin());
        return out;
    }
    out.met = true;
    std::stable_sort(meetings.begin(), meetings.end(), [](const Meeting& a, const Meeting& b) { return a.lead > b.lead; });
    out.lead = meetings.front().lead;
    out.refFrame = meetings.front().j;
    out.randomSame = meetings.front().random;
    out.meetClock = ref.clockAt[meetings.front().j] - meetings.front().lead;
    out.why = "no_finish";
    // The splices: the reference's rest from the frame met (and a frame either side), played to the exit.
    auto at = sim.take();
    for (size_t k = 0; k < meetings.size() && static_cast<int>(k) < o.splices && !stopped(); ++k) {
        const Meeting& m = meetings[k];
        sim.arena().restore(*root);
        for (const InputFrame& f : m.frames) sim.arena().step(f);
        sim.arena().save(*at);
        for (int d : {0, 1, -1}) {
            const auto j = static_cast<std::ptrdiff_t>(m.j) + d;
            if (j < 0 || static_cast<size_t>(j) >= ref.exitAt) continue;
            size_t played = 0;
            const float limit = out.finished ? out.finish : ref.clock + 3.0f;
            const float c = sim.playToExit(*at, ref.frames, static_cast<size_t>(j), limit, &played, m.held);
            ++out.tried;
            ++out.splices;
            if (c < 0.0f && k == 0 && d == 0) {
                // Where the best meeting's splice stopped (the world is there now), and why.
                out.failClock = sim.world().timer().elapsed();
                out.failX = sim.world().player().feet().x;
                out.failWhy = sim.broken(deaths) ? "death" : out.failClock > limit ? "late" : "end";
            }
            if (c >= 0.0f && (!out.finished || c < out.finish)) {
                out.finished = true;
                out.finish = c;
                out.why = "met";
                out.run = prefix;
                out.run.insert(out.run.end(), m.frames.begin(), m.frames.end());
                std::vector<InputFrame> tail(ref.frames.begin() + j, ref.frames.begin() + j + static_cast<std::ptrdiff_t>(played));
                if (!tail.empty()) {
                    tail.front().pressed = tail.front().held & ~m.held;
                    tail.front().released = m.held & ~tail.front().held;
                }
                out.run.insert(out.run.end(), tail.begin(), tail.end());
            }
        }
    }
    // The exit state is the reference's again, the TIME may still be another (what moves with time out of phase for
    // its next sections): the reference's frames to the end of the section met, then the phase realignment
    // (Phase.h: its next sections after the waits that put the world back in phase), the best meetings first.
    if (!out.finished && o.phase && !stopped()) {
        const std::vector<PeriodicElement> elements = periodicElements(sim.world().level());
        for (size_t k = 0; k < meetings.size() && static_cast<int>(k) < o.phaseTries && !stopped(); ++k) {
            const Meeting& m = meetings[k];
            size_t s = 0;
            while (s < ref.ends.size() && ref.ends[s] <= m.j) ++s;
            if (s + 1 >= ref.ends.size()) continue;  // (the last section: no section after it to realign)
            // The meeting, then the reference to its section's end (its world must get there too).
            std::vector<InputFrame> through = prefix;
            through.insert(through.end(), m.frames.begin(), m.frames.end());
            std::vector<InputFrame> rest(ref.frames.begin() + static_cast<std::ptrdiff_t>(m.j), ref.frames.begin() + static_cast<std::ptrdiff_t>(ref.ends[s]));
            if (!rest.empty()) {
                rest.front().pressed = rest.front().held & ~m.held;
                rest.front().released = m.held & ~rest.front().held;
            }
            through.insert(through.end(), rest.begin(), rest.end());
            size_t reached = 0;
            const std::vector<InputFrame> cut = throughSections(sim, through, reached, s + 1);
            if (reached < s + 1) continue;
            PhaseOptions po;
            const PhaseRun pr = realign(sim, ref, elements, cut, s + 1, po, over);
            out.tried += pr.tried;
            if (pr.found && (!out.finished || pr.clock < out.finish)) {
                out.finished = true;
                out.phased = true;
                out.finish = pr.clock;
                out.run = pr.run;
                out.why = "met";
            }
        }
    }
    (void)clock0;
    (void)kStep;
    sim.give(std::move(at));
    sim.give(std::move(root));
    sim.arena().restore(sim.origin());
    return out;
}

}  // namespace cosmic::tas
