#include "tools/tas/Search.h"

#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
#include <map>
#include <tuple>
#include <cmath>
#include <cstdio>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <unordered_set>

#include "engine/core/Random.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"
#include "game/levels/LevelData.h"
#include "game/player/Player.h"
#include "game/powers/Power.h"
#include "game/powers/PowerDefinition.h"
#include "game/tas/ArenaWorld.h"
#include "tools/tas/Arena.h"
#include "tools/tas/Bound.h"
#include "tools/tas/Course.h"
#include "tools/tas/Planner.h"
#include "tools/tas/Platform.h"
#include "tools/tas/Director.h"
#include "tools/tas/Trajectory.h"
#include "tools/tas/Portfolio.h"
#include "tools/tas/Transposition.h"
#include "tools/tas/ValueGuide.h"

namespace cosmic::tas {

using Clock = std::chrono::steady_clock;

namespace {

constexpr uint32_t bit(Action a) { return 1u << static_cast<int>(a); }

/// What the beam keeps of a run besides the world: the last frame sent (for the presses of the
/// next one) and how long a cinematic has been « held » to be skipped.
struct Pad {
    uint32_t held = 0;
    int cinematic = 0;
};

/// The frame actually sent at a step: the player's rules for cinematics, presses and releases
/// from the frame before.
InputFrame send(const GameWorld& w, InputFrame want, Pad& pad) {
    InputFrame f = playerFrame(w, want, pad.cinematic);
    f.pressed = f.held & ~pad.held;
    f.released = pad.held & ~f.held;
    pad.held = f.held;
    return f;
}

/// A move: a few steps of a player's inputs.
struct Move {
    int8_t dir = 0;    // -1 left, 0, +1 right
    int8_t vert = 0;   // -1 up, 0, +1 down
    uint8_t len = 16;
    uint8_t jumpAt = 255, jumpHold = 0;
    uint8_t jump2At = 255, jump2Hold = 0;
    int8_t action = -1;  // an Action pressed (attack, interact, a power's key)
    uint8_t actionAt = 0, actionHold = 1;
    uint8_t choice = 0;  // the answer to a pending power offer (first step)
    uint8_t vertSteps = 255;  // Down / Up held only for these first steps
    int8_t dir2 = 0;          // 2.119: the direction after the first dirSteps steps (an aimed press, then toward its enemy)
    uint8_t dirSteps = 255;
    bool aimed = false;       // 2.119: an aimed press of the arena planner (its way: source "arena")

    InputFrame want(int t) const {
        InputFrame f;
        const int8_t d = t < dirSteps ? dir : dir2;
        if (d > 0) f.held |= bit(Action::MoveRight), f.moveX = 127;
        if (d < 0) f.held |= bit(Action::MoveLeft), f.moveX = -127;
        if (vert != 0 && t < vertSteps) {
            f.held |= vert > 0 ? bit(Action::MoveDown) : bit(Action::MoveUp);
            f.moveY = static_cast<int8_t>(vert > 0 ? 127 : -127);
        }
        if (t >= jumpAt && t < jumpAt + jumpHold) f.held |= bit(Action::Jump);
        if (t >= jump2At && t < jump2At + jump2Hold) f.held |= bit(Action::Jump);
        if (action >= 0 && t >= actionAt && t < actionAt + actionHold) f.held |= 1u << action;
        if (t == 0) f.choice = choice;
        return f;
    }
};

/// The actions worth pressing now: attack, interact, the key of each power carried that has one.
std::vector<int8_t> actionsOf(const GameWorld& w) {
    std::vector<int8_t> a = {static_cast<int8_t>(Action::Attack), static_cast<int8_t>(Action::Interact)};
    for (const auto& p : w.player().powers()) {
        if (p->trigger() == PowerTrigger::Passive) continue;
        const auto k = static_cast<int8_t>(p->key());
        if (std::find(a.begin(), a.end(), k) == a.end()) a.push_back(k);
    }
    return a;
}

}  // namespace

std::vector<std::pair<int8_t, uint8_t>> chargedKeys(const GameWorld& w) {
    std::vector<std::pair<int8_t, uint8_t>> out;
    for (const auto& p : w.player().powers()) {
        if (p->trigger() == PowerTrigger::Passive) continue;
        const float t = std::max(p->def().param("chargeTime", 0.0f), p->def().param("chargeMax", 0.0f));
        if (!(t > 0.0f)) continue;
        out.push_back({static_cast<int8_t>(p->key()), static_cast<uint8_t>(std::clamp(static_cast<int>(std::lround(t * 120.0f)), 30, 220))});
    }
    return out;
}

namespace {

struct Tuning {
    int beam = 40;
    int moves = 14;  // moves tried per state
    int len = 16;    // steps per move
};

/// How a section is searched: the beam's tuning, the generations kept after the first arrival.
struct Effort {
    int beam = 24, moves = 10, len = 16;
    int settle = 4;
    bool route = true;  // the route hints followed (SearchOptions::routeHints): not once the best run is as fast there
};

/// A state of the beam (its world in a savestate of the worker's arena).
struct Node {
    int tree = -1;
    uint32_t steps = 0;  // since the section's start
    Pad pad;
    Progress p;
    std::vector<int8_t> actions;  // what can be pressed there (actionsOf)
    std::vector<std::pair<int8_t, uint8_t>> charges;  // 2.113: the keys of the powers charged by holding them, and their full charge (frames)
    int slots = 1;                // power slots (the answers to an offer)
    std::unique_ptr<ArenaWorld::State> snap;
    std::vector<Vec2> trail;      // 2.113: Nova's feet every kTrailStep steps of its last moves (what the screens draw)
    bool arena = false;           // 2.119: its way went through a state of an arena plan (Arena.h): its arrival's source
    bool platform = false;        // 2.120: ... of a boarding plan (Platform.h)
    bool route = false;           // 2.121: ... of a route plan (Route.h)
    std::vector<ArenaAim> aims;   // 2.119: the presses that hurt an enemy of the arena being fought there (Arena.h)
};
/// 2.119: the arena planner (Arena.h) in a section: its calls at most (each one plays one plan per policy), the frames a
/// plan plays at most.
constexpr int kArenaCallsPerSection = 24;
constexpr int kArenaHorizon = 3000;
/// 2.120: the boarding planner (Platform.h) in a section: its calls at most, how near the area Nova must be (px).
constexpr int kBoardingCallsPerSection = 16;
constexpr float kBoardingNear = 360.0f;
/// 2.121: the route planner (Route.h) in a section: its calls at most (each one plans along the fastest itinerary and the
/// fastest through other floors), its plans under way at most.
constexpr int kRouteCallsPerSection = 4;
constexpr int kRouteLive = 4;
constexpr int kTrailStep = 4;        // steps between two points of a trail (TasAnchor::kPathStep)
constexpr size_t kTrailPoints = 40;  // a trail's points at most (its last ones)

struct Candidate {
    int parent = 0;  // the beam's state it comes from; negative: the guide -1 - parent
    std::vector<InputFrame> frames;
    std::vector<Vec2> pts;  // 2.113: Nova's feet every kTrailStep steps of its move
    Pad pad;
    Progress p;
    bool arrived = false;
    bool aimed = false;  // 2.119: its move was an aimed press of the arena planner (ArenaAim)
};

/// The way to a section's end found by one worker.
struct Arrival {
    std::vector<InputFrame> frames;  // from the section's start
    float cost = 0.0f;               // steps, a lost heart counting as time lost
    Progress p;
    Pad pad;
    int guide = -1;  // the lead that arrived (its index in the section's leads), or -1: the beam's own, or a plan's
    std::string source = "beam";  // where its way comes from: "beam", or its lead's source ("planner": a plan)
};

/// A way through a section offered to the beam besides its own moves (Worker::section): played on
/// from where it starts while it has not arrived, its state joining the beam at every generation
/// (the beam branches from it), its arrival an arrival like the others. The best run's frames, a
/// guide's (a player's run), the planner's plans, or any other source that proposes inputs — each
/// named (`source`: "best", "guide", "planner", ...), so that a gain says where it came from.
struct Lead {
    std::string source;
    std::vector<InputFrame> frames;
};

/// The best run (the seed run): what the search keeps of it to be guided by it everywhere
/// (docs/TAS.md « La meilleure course guide la recherche »).
struct Guide {
    std::vector<InputFrame> frames;  // from the load
    std::vector<size_t> ends;        // per section reached: the frame index just after its end
    std::vector<Vec2> feet, vel;     // Nova after i frames (i = 0..exitAt)
    std::vector<float> clockAt;      // the level's clock after i frames
    size_t exitAt = 0;               // the frames up to the exit (all of them when it does not finish)
    float clock = -1.0f;             // its time when it finishes the category, else negative
    bool finishes() const { return clock >= 0.0f; }
    static constexpr size_t kNone = static_cast<size_t>(-1);
    /// The frame index where section `s` starts (kNone: the run does not get there).
    size_t sectionStart(size_t s) const { return s == 0 ? 0 : s - 1 < ends.size() ? ends[s - 1] : kNone; }
    /// The `k` frame indices around `center` (± `radius`) where Nova was nearest to `f` (her feet)
    /// moving as `v`, at least 3 steps apart, the nearest first.
    std::vector<size_t> nearest(Vec2 f, Vec2 v, size_t center, size_t radius, int k) const {
        std::vector<std::pair<float, size_t>> d;
        const size_t lo = center > radius ? center - radius : 0, hi = std::min(exitAt, center + radius);
        for (size_t i = lo; i < hi && i < feet.size(); ++i) d.push_back({(feet[i] - f).length() + 0.02f * (vel[i] - v).length(), i});
        std::sort(d.begin(), d.end());
        std::vector<size_t> out;
        for (const auto& [dist, i] : d) {
            bool close = false;
            for (size_t o : out) close = close || (o > i ? o - i : i - o) < 3;
            if (!close) out.push_back(i);
            if (static_cast<int>(out.size()) >= k) break;
        }
        return out;
    }
};

/// The frames of `src` from `from` (at most `count`), the first one's presses and releases
/// recomputed from the keys `held` before it (the seam of two runs, as a player would press).
std::vector<InputFrame> seamed(const std::vector<InputFrame>& src, size_t from, size_t count, uint32_t held) {
    std::vector<InputFrame> out;
    if (from >= src.size() || count == 0) return out;
    out.assign(src.begin() + static_cast<std::ptrdiff_t>(from), src.begin() + static_cast<std::ptrdiff_t>(std::min(src.size(), from + count)));
    out.front().pressed = out.front().held & ~held;
    out.front().released = held & ~out.front().held;
    return out;
}

/// What an arrival gives at the exit when the rest of the best run follows it (measured), or not.
struct JoinResult {
    bool measured = false;
    float finish = 0.0f;
    size_t seedAt = 0, played = 0;  // the best run's frames from seedAt, `played` of them
    int tried = 0;
    size_t src = 0;  // the run re-joined: 0 the best run, k the guide k (SearchOptions::guides[k - 1])
};

/// An arrival with the finish it gives: measured (played on with the rest of the best run,
/// realigned), or estimated (as if the rest went as the best run's from its own arrival there).
struct Ranked {
    Arrival a;
    JoinResult j;
    float finish() const { return j.finish; }
};

struct Shared {
    const ContentDatabase& content;
    const LevelData& level;
    const Course& course;
    const SearchOptions& opt;
    std::atomic<int64_t> explored{0};
    std::atomic<int64_t> routeKept{0};
    std::atomic<bool> stop{false};
    /// Branch-and-bound (tools/tas/Bound.h, with a portfolio): the states that cannot reach their
    /// section's end before the best run's split are dropped from the beam.
    Pruner pruner;
    std::atomic<int64_t> pruned{0};
    /// 2.111: by rule (the split, the finish), the duplicates the transposition table dropped, its lookups.
    std::atomic<int64_t> prunedSplit{0}, prunedFinish{0}, duplicates{0}, lookups{0};
    /// 2.111: the finish an arrival's exit state gives (its nearest state of the best run, that run's rest
    /// from there); none without a best run. Ranks the arrivals a section keeps (Worker::section).
    std::function<float(const Progress&)> exitEstimate;
    void prunedBy(Pruner::Why why) {
        pruned.fetch_add(1, std::memory_order_relaxed);
        (why == Pruner::kFinish ? prunedFinish : prunedSplit).fetch_add(1, std::memory_order_relaxed);
        if (opt.prunedTotal) opt.prunedTotal->fetch_add(1, std::memory_order_relaxed);
    }
    void duplicate() {
        duplicates.fetch_add(1, std::memory_order_relaxed);
        if (opt.duplicatesTotal) opt.duplicatesTotal->fetch_add(1, std::memory_order_relaxed);
    }
    std::mutex logMutex;
    /// The search ends as soon as it can: asked from outside (SearchOptions::stopRequested), or by itself.
    bool stopped() const { return stop.load() || (opt.stopRequested && opt.stopRequested->load()) || (opt.roundEnd && opt.roundEnd->load()); }
    /// One more attempt simulated (and in SearchOptions::exploredTotal, read by the progress of a training); 2.113: by
    /// `worker` (its essayeur's count: Director::counted) in `section` (0-based: SearchOptions::sectionTries), when known.
    void count(int worker = -1, int section = -1) {
        explored.fetch_add(1, std::memory_order_relaxed);
        if (opt.exploredTotal) opt.exploredTotal->fetch_add(1, std::memory_order_relaxed);
        if (worker >= 0 && opt.director) opt.director->counted(opt.firstWorker + worker, 1, 1);
        if (section >= 0 && section < opt.sectionTriesCount && opt.sectionTries) opt.sectionTries[section].fetch_add(1, std::memory_order_relaxed);
    }
    /// The section (0-based) a state is in: the section ends it has passed.
    int sectionOf(int waypoint) const {
        int s = 0;
        for (int end : course.sectionEnds())
            if (waypoint > end) ++s;
        return std::min(s, std::max(0, static_cast<int>(course.sectionEnds().size()) - 1));
    }
    /// A batch of attempts and the checkpoints they reached, for a training's counts.
    void attempts(const std::vector<AttemptNote>& notes, const std::vector<Crossing>& crossings) const {
        if (opt.onAttempts && (!notes.empty() || !crossings.empty())) opt.onAttempts(notes.data(), notes.size(), crossings.data(), crossings.size());
    }
    Clock::time_point began = Clock::now();
    void log(const std::string& s) {
        std::lock_guard<std::mutex> l(logMutex);
        char at[32];
        std::snprintf(at, sizeof at, "[%5.1f min] ", std::chrono::duration<double>(Clock::now() - began).count() / 60.0);
        if (opt.log) opt.log(at + s);
    }
};

class Worker {
public:
    Worker(Shared& sh, int index)
        : sh_(sh), index_(index), world_(sh.content, sh.level), rng_(sh.opt.seed * 7919u + static_cast<uint64_t>(index) * 104729u + 17u) {
        bound_ = sh.course.bind(const_cast<GameWorld&>(world_.world()));
        const auto& wps = sh.course.waypoints();
        for (size_t k = 0; k < wps.size(); ++k)
            if (wps[k].kind == Waypoint::Kind::Checkpoint && cps_.size() < 32) cps_.push_back(dynamic_cast<const CheckpointEntity*>(bound_.waypointEntity[k]));
        base_ = std::make_unique<ArenaWorld::State>();
        world_.save(*base_);
        world_.save(origin_);
        baseProgress_ = measure(0);
        baseNova_ = nova();
        if (sh.opt.planner) {
            planner_ = std::make_unique<Planner>(sh.course, &sh.content);
            planner_->setRouteHints(sh.opt.routeHints);
        }
        if (sh.opt.platformPlans) boarding_ = std::make_unique<BoardingPlanner>(sh.course);
        if (sh.opt.routePlans) route_ = std::make_unique<RoutePlanner>(sh.course);
    }

    ArenaWorld& world() { return world_; }
    /// What its planner did (none: off).
    PlanStats planStats() const { return planner_ ? planner_->stats : PlanStats{}; }
    /// 2.119: what its arena planner did.
    const ArenaStats& arenaStats() const { return arenaStats_; }
    /// 2.120: what its boarding planner did.
    const PlatformStats& platformStats() const { return platformStats_; }
    /// 2.121: what its route planner did.
    const RouteStats& routeStats() const { return routeStats_; }
    /// The level just loaded.
    const ArenaWorld::State& origin() const { return origin_; }
    const Progress& baseProgress() const { return baseProgress_; }
    const Pad& basePad() const { return basePad_; }
    uint64_t baseDigest() {
        world_.restore(*base_);
        return world_.digest();
    }
    struct Nova {
        Vec2 feet, vel;
    };
    Nova nova() const { return {world_.world().player().feet(), world_.world().player().vel}; }
    const Nova& baseNova() const { return baseNova_; }

    /// Plays `frames` from the base: the new base.
    void advanceBase(const std::vector<InputFrame>& frames, const Pad& pad) {
        world_.restore(*base_);
        for (const InputFrame& f : frames) world_.step(f);
        world_.save(*base_);
        basePad_ = pad;
        baseProgress_ = measure(baseProgress_.waypoint);
        baseNova_ = nova();
    }

    /// `frames` played from the base, as an arrival (the seed run's section kept as it is).
    Arrival arrivalOf(const std::vector<InputFrame>& frames) {
        world_.restore(*base_);
        for (const InputFrame& f : frames) world_.step(f);
        Arrival a;
        a.frames = frames;
        a.p = measure(baseProgress_.waypoint);
        a.pad.held = frames.empty() ? basePad_.held : frames.back().held;
        a.cost = static_cast<float>(frames.size());
        return a;
    }

    /// `frames` played from the base until the waypoint `target` is reached (a source's way through
    /// a section, for the splice): the arrival, or nothing (the rules broken, or out of frames).
    std::optional<Arrival> playTo(const std::vector<InputFrame>& frames, int target) {
        world_.restore(*base_);
        Arrival a;
        bool reached = false;
        for (const InputFrame& f : frames) {
            world_.step(f);
            a.frames.push_back(f);
            if (broken(baseProgress_.deaths)) return std::nullopt;
            if (reachedTarget(target)) {
                reached = true;
                break;
            }
        }
        a.p = measure(baseProgress_.waypoint);
        if (a.p.rejected || !(reached || a.p.waypoint > target)) return std::nullopt;
        a.pad.held = a.frames.empty() ? basePad_.held : a.frames.back().held;
        const int maxHealth = world_.world().player().maxHealth();
        a.cost = static_cast<float>(a.frames.size()) + 30.0f * static_cast<float>(std::max(0, maxHealth - a.p.health));
        return a;
    }

    /// The base: `frames` played from the load (going back to an earlier section).
    void resetBase(const std::vector<InputFrame>& frames, const Pad& pad) {
        world_.restore(origin_);
        for (const InputFrame& f : frames) world_.step(f);
        world_.save(*base_);
        basePad_ = pad;
        baseProgress_ = measure(0);
        baseNova_ = nova();
    }
    /// The base kept as the start of a window's passes (markStart), and put back (backToStart).
    void markStart() {
        if (!start_) start_ = std::make_unique<ArenaWorld::State>();
        world_.restore(*base_);
        world_.save(*start_);
        startPad_ = basePad_;
        startProgress_ = baseProgress_;
        startNova_ = baseNova_;
    }
    void backToStart() {
        world_.restore(*start_);
        world_.save(*base_);
        basePad_ = startPad_;
        baseProgress_ = startProgress_;
        baseNova_ = startNova_;
    }

    Progress measure(int fromWaypoint) {
        Progress p = sh_.course.measure(const_cast<GameWorld&>(world_.world()), bound_, fromWaypoint);
        if (sh_.opt.value) sh_.opt.value->annotate(world_.world(), p);  // (--value: the network's expected time to the finish)
        return p;
    }

    /// The best run played from the load, measured at every step (where it reaches each section's end).
    Guide study(const std::vector<InputFrame>& frames);

    /// The waits (idle frames, 0..maxK by `step`) before `g`'s frames for section `s` (docs/TAS.md
    /// « Le réalignement de phase »): the shortest that arrives at the section's end, and the shortest
    /// that takes them the furthest along their own path (past a door, up to the next element out of
    /// phase: where the beam takes over); -1 when none (at least a second on the path).
    struct PhaseWait {
        int arrive = -1, reach = -1;
        float arrival = -1.0f;  // the clock at the section's end after `arrive`
    };
    PhaseWait phaseWait(const Guide& g, size_t s, int target, int maxK, int step) {
        PhaseWait out;
        const size_t from = g.sectionStart(s);
        if (from == Guide::kNone || from >= g.exitAt || g.feet.empty()) return out;
        const size_t end = std::min(g.frames.size(), (s < g.ends.size() ? g.ends[s] : g.exitAt) + 240);
        auto rung = takeSnap();
        world_.restore(*base_);
        uint32_t held = basePad_.held;
        int bestK = -1;
        size_t bestReach = 0;
        float bestArrive = -1.0f;
        for (int k = 0; k <= maxK && !sh_.stopped(); ++k) {
            if (k % step == 0) {
                world_.save(*rung);
                const int deaths = world_.world().stats().deaths;
                size_t i = from;
                int off = 0;
                bool arrived = false;
                for (; i < end; ++i) {
                    InputFrame f = g.frames[i];
                    if (i == from) {
                        f.pressed = f.held & ~held;
                        f.released = held & ~f.held;
                    }
                    world_.step(f);
                    if (broken(deaths)) break;
                    if (reachedTarget(target)) {
                        arrived = true;
                        break;
                    }
                    const size_t bi = std::min(i + 1, g.feet.size() - 1);
                    if ((world_.world().player().feet() - g.feet[bi]).length() > 96.0f) {
                        if (++off >= 40) break;
                    } else {
                        off = 0;
                    }
                }
                sh_.count(index_, static_cast<int>(s));
                const size_t reach = i - from - std::min<size_t>(i - from, static_cast<size_t>(off));
                const float clock = world_.world().timer().elapsed();
                world_.restore(*rung);
                if (arrived) {
                    // (the waits are tried in order: the first that arrives is the shortest)
                    bestArrive = clock;
                    out.arrive = k;
                    out.arrival = clock;
                    break;
                }
                // (progress for the time spent: a longer wait must take them clearly further than it costs)
                if (bestK < 0 || static_cast<long>(reach) - k > static_cast<long>(bestReach) - bestK + 12) bestReach = reach, bestK = k;
            }
            InputFrame idle;
            idle.released = held;
            held = 0;
            world_.step(idle);
        }
        giveSnap(std::move(rung));
        if (bestReach >= 120 && (bestArrive < 0.0f || bestK < out.arrive)) out.reach = bestK;
        return out;
    }

    /// The beam from the base to the waypoint `target` (reached: arrivals), until `deadline`.
    /// `guides`: the best run's frames for this section (each is played on and joins the beam).
    std::vector<Arrival> section(int target, Clock::time_point deadline, int maxSteps, const std::vector<Lead>& guides, const Effort& effort);

    /// 2.113: what this essayeur plays now, for the screens (Director::live, a few times a second): the move just
    /// simulated from `n` — its way (the state's last moves, then this one), where Nova is, its jump or power.
    void sayLive(const Node& n, const Candidate& c, const Move& m) {
        const auto now = Clock::now();
        if (now < nextLive_) return;
        nextLive_ = now + std::chrono::milliseconds(120);
        const GameWorld& w = world_.world();
        LiveTry t;
        t.clock = w.timer().elapsed();
        t.feet = w.player().feet();
        t.m.dir = m.dir < 0 ? int8_t{-1} : int8_t{1};
        if (m.jumpAt != 255 && m.jumpHold > 0) {
            t.m.pressAt = m.jumpAt;
            t.m.hold = m.jumpHold;
            if (m.jump2At != 255 && m.jump2Hold > 0 && m.jump2At >= m.jumpAt + m.jumpHold) {
                t.m.gap = static_cast<int16_t>(m.jump2At - (m.jumpAt + m.jumpHold));
                t.m.hold2 = m.jump2Hold;
            }
        }
        if (m.action >= 0)
            for (const auto& pw : w.player().powers())
                if (static_cast<int8_t>(pw->key()) == m.action) {
                    t.m.key = m.action;
                    t.m.keyAt = m.actionAt;
                    t.m.keyHold = std::max<int16_t>(1, m.actionHold);
                    t.m.keyX = m.dir;
                    t.m.keyY = m.vert;
                    t.power = pw->id();
                    break;
                }
        const size_t keepN = std::min(n.trail.size(), kTrailPoints - std::min(kTrailPoints, c.pts.size()));
        t.path.assign(n.trail.end() - static_cast<std::ptrdiff_t>(keepN), n.trail.end());
        t.path.insert(t.path.end(), c.pts.begin(), c.pts.end());
        if (t.path.empty() || (t.path.back() - t.feet).length() > 0.5f) t.path.push_back(t.feet);
        t.step = kTrailStep;
        sh_.opt.director->live(sh_.opt.firstWorker + index_, t);
    }

    /// `a` (from the base) played on with the rest of the best run after its section `s`, realigned
    /// by a few steps: the fastest finish under `clockLimit` (none: it does not re-join). An arrival
    /// at the exit is its own finish. The tries are attempts (`notes`, `crossings`).
    JoinResult rejoin(const Guide& g, size_t s, const Arrival& a, float clockLimit, std::vector<AttemptNote>* notes, std::vector<Crossing>* crossings);

    /// Plays `frames` from `at` until the exit (or `limit` steps): the clock at the exit, or a
    /// negative value when the run does not finish the category. `note` (an attempt of the
    /// refinement): where it stopped, measured, when it does not finish; `crossings`: the
    /// checkpoints it reached.
    float evaluate(const std::vector<InputFrame>& frames, size_t from, const ArenaWorld::State& at, int fromWaypoint, uint32_t limit,
                   AttemptNote* note = nullptr, std::vector<Crossing>* crossings = nullptr);
    /// The note of an attempt that did not finish, from where its furthest point is.
    AttemptNote stoppedAt(const Progress& p, bool broke) const {
        AttemptNote n;
        n.section = sh_.sectionOf(p.waypoint);
        const float len = sh_.course.length();
        n.route = len > 0.0f ? std::clamp(p.potential / len, 0.0f, 1.0f) : 0.0f;
        n.broke = broke;
        return n;
    }

private:
    std::unique_ptr<ArenaWorld::State> takeSnap() {
        if (pool_.empty()) return std::make_unique<ArenaWorld::State>();
        auto s = std::move(pool_.back());
        pool_.pop_back();
        return s;
    }
    void giveSnap(std::unique_ptr<ArenaWorld::State> s) {
        if (s) pool_.push_back(std::move(s));
    }
    std::vector<Move> movesFor(const Node& n, const Tuning& t);
    bool reachedTarget(int target);
    /// The rules broken now: a death beyond `deaths`, the category, the level failed.
    bool broken(int deaths) const {
        const GameWorld& w = world_.world();
        const RunStats& s = w.stats();
        return s.deaths > deaths || (sh_.opt.category == RunCategory::NoDeath && s.deaths > 0) ||
               (sh_.opt.category == RunCategory::NoDamage && (s.deaths > 0 || s.damageTaken > 0)) || w.state() == WorldState::Failed;
    }
    // The checkpoints an attempt reaches: those lit since it started (looked at only on a step
    // where the level's timer took a split).
    struct Watch {
        uint32_t lit = 0;
        size_t splits = 0;
    };
    Watch watch() const {
        Watch w;
        for (size_t k = 0; k < cps_.size(); ++k)
            if (cps_[k] && cps_[k]->activated()) w.lit |= 1u << k;
        w.splits = world_.world().timer().splits().size();
        return w;
    }
    void crossed(Watch& w, std::vector<Crossing>* out) const {
        if (!out) return;
        const auto& sp = world_.world().timer().splits();
        if (sp.size() == w.splits) return;
        w.splits = sp.size();
        for (size_t k = 0; k < cps_.size(); ++k)
            if (!((w.lit >> k) & 1u) && cps_[k] && cps_[k]->activated()) {
                w.lit |= 1u << k;
                out->push_back({static_cast<int>(k), sp.empty() ? world_.world().timer().elapsed() : sp.back()});
            }
    }
    /// The best run played on from `at` (its frame `j` first, pressed from `held`) to the exit:
    /// the clock there, or negative (broken, a death, past `clockLimit`, out of frames).
    float playOn(const ArenaWorld::State& at, const Guide& g, size_t j, uint32_t held, float clockLimit, size_t& played, AttemptNote* note,
                 std::vector<Crossing>* crossings);

    Shared& sh_;
    int index_;
    ArenaWorld world_;
    Course::Bound bound_;
    std::vector<const CheckpointEntity*> cps_;  // the course's checkpoints, CP1 first
    Random rng_;
    std::unique_ptr<ArenaWorld::State> base_, start_, tmp_;
    ArenaWorld::State origin_;
    Pad basePad_, startPad_;
    Progress baseProgress_, startProgress_;
    Nova baseNova_, startNova_;
    std::vector<std::unique_ptr<ArenaWorld::State>> pool_;
    std::unique_ptr<Planner> planner_;
    ArenaPlanner arenaPlanner_;  // 2.119: the fight controller (Arena.h)
    ArenaStats arenaStats_;
    std::unique_ptr<BoardingPlanner> boarding_;  // 2.120: plans through a zone's moving platforms (Platform.h)
    PlatformStats platformStats_;
    std::unique_ptr<RoutePlanner> route_;  // 2.121: plans along the route graph's itineraries (Route.h)
    RouteStats routeStats_;
    TranspositionTable table_;  // 2.111: the states of the section searched now (cleared at each section and restart)
    Clock::time_point nextLive_{};  // 2.113: sayLive's next time

public:
    /// 2.111: the best run played from the load, its route's arenas noted section by section (FinishBound).
    void noteRoute(const Guide& g, FinishBound& fb) {
        world_.restore(origin_);
        size_t s = 0;
        for (size_t i = 0; i < g.exitAt && i < g.frames.size(); ++i) {
            world_.step(g.frames[i]);
            while (s < g.ends.size() && i + 1 > g.ends[s]) ++s;
            fb.noteRoute(world_.world(), std::min(s, g.ends.empty() ? size_t(0) : g.ends.size() - 1));
        }
        world_.restore(origin_);
    }
};

bool Worker::reachedTarget(int target) {
    const auto& wps = sh_.course.waypoints();
    if (target >= static_cast<int>(wps.size())) return false;
    const Waypoint& wp = wps[static_cast<size_t>(target)];
    const GameWorld& w = world_.world();
    if (wp.kind == Waypoint::Kind::Exit) return w.state() == WorldState::Outro || w.state() == WorldState::Completed;
    const LevelEntity* e = bound_.waypointEntity[static_cast<size_t>(target)];
    if (wp.kind == Waypoint::Kind::Collectible) return !e || e->removed;
    const auto* cp = dynamic_cast<const CheckpointEntity*>(e);
    return !cp || cp->activated();
}

std::vector<Move> Worker::movesFor(const Node& n, const Tuning& t) {
    std::vector<Move> out;
    const bool jumpHeld = (n.pad.held & bit(Action::Jump)) != 0;
    const uint8_t j0 = jumpHeld ? 1 : 0;  // a new press needs the key released first
    const auto len = static_cast<uint8_t>(t.len);
    // A pending power offer: every answer (leave it, or put it in each slot).
    if (n.p.offer) {
        const int slots = std::max(1, n.slots);
        for (int c = 0; c <= slots; ++c) {
            Move m;
            m.len = len;
            m.dir = 1;
            m.choice = c == 0 ? InputFrame::kChoiceLeave : static_cast<uint8_t>(c);
            out.push_back(m);
            m.dir = -1;
            out.push_back(m);
        }
        return out;
    }
    auto basic = [&](int8_t dir, uint8_t hold) {
        Move m;
        m.len = len;
        m.dir = dir;
        if (hold) m.jumpAt = j0, m.jumpHold = hold;
        return m;
    };
    out.push_back(basic(1, 0));
    out.push_back(basic(1, len));
    out.push_back(basic(1, 8));
    out.push_back(basic(-1, 0));
    out.push_back(basic(-1, len));
    out.push_back(basic(0, 0));
    out.push_back(basic(0, len));
    // 2.119 (Arena.h): in an arena being fought, the presses that hurt one of its enemies now — the attack in reach, a
    // shot aimed at one, a dash into one —, each a move (the stick aimed for the press, then toward that enemy).
    for (const ArenaAim& a : n.aims) {
        if (static_cast<int>(out.size()) >= t.moves) break;
        Move m;
        m.len = len;
        m.dir = a.ax;
        m.dir2 = a.toward;
        m.dirSteps = 2;
        m.vert = a.ay;
        m.vertSteps = a.ay != 0 ? 2 : 255;
        m.action = a.key;
        m.actionAt = 0;
        m.actionHold = 1;
        m.aimed = true;
        out.push_back(m);
        ++arenaStats_.aimed;
    }
    const std::vector<int8_t>& actions = n.actions;
    while (static_cast<int>(out.size()) < t.moves) {
        Move m;
        m.len = len;
        const float d = rng_.unit();
        m.dir = d < 0.55f ? 1 : (d < 0.85f ? -1 : 0);
        const float j = rng_.unit();
        if (j < 0.6f) {
            m.jumpAt = static_cast<uint8_t>(j0 + (rng_.chance(0.3f) ? rng_.rangeInt(0, std::max(0, t.len / 2)) : 0));
            m.jumpHold = static_cast<uint8_t>(rng_.chance(0.4f) ? len : rng_.rangeInt(1, std::max(2, t.len)));
            if (rng_.chance(0.35f)) {
                const int at = m.jumpAt + m.jumpHold + 1 + rng_.rangeInt(0, 10);
                if (at < t.len) {
                    m.jump2At = static_cast<uint8_t>(at);
                    m.jump2Hold = static_cast<uint8_t>(rng_.rangeInt(1, std::max(2, t.len - at)));
                }
            }
        }
        if (rng_.chance(0.5f)) {
            const auto a = actions[static_cast<size_t>(rng_.rangeInt(0, static_cast<int>(actions.size()) - 1))];
            const bool held = (n.pad.held & (1u << a)) != 0;
            m.action = a;
            m.actionAt = static_cast<uint8_t>((held ? 1 : 0) + (rng_.chance(0.5f) ? 0 : rng_.rangeInt(0, std::max(0, t.len - 2))));
            m.actionHold = static_cast<uint8_t>(rng_.chance(0.6f) ? 1 : rng_.rangeInt(2, std::max(3, t.len)));
        }
        if (rng_.chance(0.18f)) {
            m.vert = rng_.chance(0.6f) ? 1 : -1;
            m.vertSteps = static_cast<uint8_t>(rng_.chance(0.5f) ? 255 : rng_.rangeInt(1, std::max(2, t.len)));
        }
        out.push_back(m);
    }
    // 2.113: a power charged by holding its key: a longer move that holds it (the least charge, a full one, a little
    // more) and lets it go, toward either side or standing — now and then, every state when the beam stalls.
    if (sh_.opt.chargeMoves && !n.charges.empty() && !out.empty() && rng_.chance(t.len > 16 ? 1.0f : 0.25f)) {
        const auto& [key, full] = n.charges[static_cast<size_t>(rng_.rangeInt(0, static_cast<int>(n.charges.size()) - 1))];
        const int pick = rng_.rangeInt(0, 2);
        const int hold = pick == 0 ? 31 : pick == 1 ? full + 1 : std::min(240, full + 13);
        const bool held = (n.pad.held & (1u << key)) != 0;
        Move m;
        m.dir = rng_.chance(0.25f) ? 0 : (rng_.chance(0.5f) ? 1 : -1);
        m.action = key;
        m.actionAt = held ? 1 : 0;
        m.actionHold = static_cast<uint8_t>(hold);
        m.len = static_cast<uint8_t>(std::min(255, m.actionAt + hold + 2 + rng_.rangeInt(0, 8)));
        out.back() = m;
    }
    return out;
}

Guide Worker::study(const std::vector<InputFrame>& frames) {
    Guide g;
    g.frames = frames;
    world_.restore(origin_);
    const auto& ends = sh_.course.sectionEnds();
    auto keep = [&] {
        const Nova n = nova();
        g.feet.push_back(n.feet);
        g.vel.push_back(n.vel);
        g.clockAt.push_back(world_.world().timer().elapsed());
    };
    keep();
    int wp = 0;
    g.exitAt = frames.size();
    for (size_t i = 0; i < frames.size(); ++i) {
        world_.step(frames[i]);
        keep();
        if (g.ends.size() < ends.size()) {
            const Progress p = measure(wp);
            wp = p.waypoint;
            while (g.ends.size() < ends.size() && p.waypoint > ends[g.ends.size()]) g.ends.push_back(i + 1);
        }
        const WorldState st = world_.world().state();
        if (st == WorldState::Outro || st == WorldState::Completed) {
            g.exitAt = i + 1;
            break;
        }
    }
    g.clock = evaluate(frames, 0, origin_, 0, static_cast<uint32_t>(frames.size()));
    world_.restore(origin_);
    return g;
}

std::vector<Arrival> Worker::section(int target, Clock::time_point deadline, int maxSteps, const std::vector<Lead>& guides, const Effort& effort) {
    std::vector<Arrival> arrivals;
    // The path of every state kept, as a tree (parent, frames of its move).
    std::vector<int> treeParent;
    std::vector<std::vector<InputFrame>> treeFrames;
    auto pathOf = [&](int t, const std::vector<InputFrame>* last) {
        std::vector<int> chain;
        for (int k = t; k >= 0; k = treeParent[static_cast<size_t>(k)]) chain.push_back(k);
        std::vector<InputFrame> out;
        for (auto it = chain.rbegin(); it != chain.rend(); ++it) out.insert(out.end(), treeFrames[static_cast<size_t>(*it)].begin(), treeFrames[static_cast<size_t>(*it)].end());
        if (last) out.insert(out.end(), last->begin(), last->end());
        return out;
    };
    const Tuning base{effort.beam, effort.moves, effort.len};
    Tuning tune = base;
    // The section this target ends (branch-and-bound compares with the best run's split there).
    size_t sectionIdx = 0;
    while (sectionIdx + 1 < sh_.course.sectionEnds().size() && sh_.course.sectionEnds()[sectionIdx] < target) ++sectionIdx;
    // A death is never kept, in any category: the beam goes on with the states still alive, and
    // when none is left it starts the section again, wider (a dead end found too greedily).
    const int baseDeaths = baseProgress_.deaths;
    int restarts = 0;
    std::vector<Node> beam;
    table_.clear();
    auto makeRoot = [&] {
        Node root;
        root.snap = takeSnap();
        world_.restore(*base_);
        world_.save(*root.snap);
        root.pad = basePad_;
        root.p = baseProgress_;
        root.actions = actionsOf(world_.world());
        root.charges = chargedKeys(world_.world());
        root.slots = world_.world().player().powerSlots();
        if (sh_.opt.arenaMoves && root.p.fighting) root.aims = arenaPlanner_.aims(world_.world(), root.pad.held);
        beam.push_back(std::move(root));
    };
    makeRoot();
    // The leads (Lead): the best run's frames for this section, the guides', each played on from the
    // base while it has not arrived; its state at every generation joins the beam (the beam branches
    // from it). Then the planner's plans, leads too (source "planner").
    struct GuideRun {
        std::unique_ptr<ArenaWorld::State> snap;
        size_t at = 0;  // its frames played
        Pad pad;
        Progress p;
        int tree = -1;  // its last state kept in the beam's tree
        size_t treeAt = 0;  // its frames up to that state (a plan's states are not all kept)
        bool done = false;
    };
    // The leads played on and offered to the beam: the section's (`guides`: always kept), then the
    // planner's plans (from the base or from a state of the beam: `seqRoot`, its tree; their states
    // join the beam only on their merit, docs/TAS.md « Le planificateur »).
    std::vector<Lead> seqs = guides;
    const size_t nGuides = guides.size();
    std::vector<int> seqRoot(nGuides, -1);
    std::vector<std::vector<Vec2>> seqFeet(nGuides);
    std::vector<uint8_t> seqKept(nGuides, 0);
    std::vector<GuideRun> gr(guides.size());
    auto startGuides = [&] {
        for (size_t g = 0; g < guides.size(); ++g) {
            GuideRun& G = gr[g];
            G.at = 0;
            G.tree = -1;
            G.treeAt = 0;
            G.done = guides[g].frames.empty();
            G.pad = basePad_;
            G.p = baseProgress_;
            if (G.done) continue;
            if (!G.snap) G.snap = takeSnap();
            world_.restore(*base_);
            world_.save(*G.snap);
        }
    };
    startGuides();
    // The planner's plans from a state of the beam (null: the base), played on as the guides are.
    auto addPlans = [&](const Node* from) {
        if (!planner_) return;
        int live = 0;
        for (size_t g = nGuides; g < seqs.size(); ++g) live += gr[g].done ? 0 : 1;
        if (live >= 6) return;
        world_.restore(from ? *from->snap : *base_);
        const Pad pad = from ? from->pad : basePad_;
        std::vector<Plan> plans = planner_->propose(world_.world(), target, pad.held, sh_.opt.plannerBudget);
        for (Plan& pl : plans) {
            seqs.push_back({"planner", std::move(pl.frames)});
            seqRoot.push_back(from ? from->tree : -1);
            seqFeet.push_back(std::move(pl.feet));
            seqKept.push_back(0);
            GuideRun G;
            G.snap = takeSnap();
            world_.save(*G.snap);
            G.pad = pad;
            G.p = from ? from->p : baseProgress_;
            G.tree = from ? from->tree : -1;
            gr.push_back(std::move(G));
        }
    };
    // 2.119 (Arena.h, docs/TAS.md « Le planificateur d'arène »): the fight controller's plans from a state of the beam that
    // fights (null: the base), played in the real world, the fastest offered as leads (source "arena") — on their merit.
    int gen = 0;  // (the beam's generation: declared here for the arena plans)
    int arenaGen = -1000, arenaLeft = -1, arenaCalls = 0;
    auto addArenaPlans = [&](const Node* from) {
        if (!sh_.opt.arenaPlans || arenaCalls >= kArenaCallsPerSection) return;
        int live = 0;
        for (size_t g = nGuides; g < seqs.size(); ++g) live += !gr[g].done && seqs[g].source == "arena" ? 1 : 0;
        if (live >= 3) return;
        const ArenaWorld::State& at = from ? *from->snap : *base_;
        const Progress& p = from ? from->p : baseProgress_;
        const Pad pad = from ? from->pad : basePad_;
        ++arenaCalls;
        arenaGen = gen;
        arenaLeft = p.enemiesLeft;
        const auto t0 = Clock::now();
        ArenaPlanOptions o;
        o.horizon = kArenaHorizon;
        o.keep = 3;
        o.category = sh_.opt.category;
        o.deaths = p.deaths;
        o.damage = p.damage;
        world_.restore(at);
        std::vector<ArenaPlan> plans = arenaPlanner_.propose(world_, at, pad.held, o, &arenaStats_.steps);
        ++arenaStats_.calls;
        arenaStats_.ms += std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
        for (ArenaPlan& pl : plans) {
            ++arenaStats_.plans;
            if (pl.cleared) ++arenaStats_.clearing;
            seqs.push_back({"arena", std::move(pl.frames)});
            seqRoot.push_back(from ? from->tree : -1);
            seqFeet.push_back({});
            seqKept.push_back(0);
            GuideRun G;
            G.snap = takeSnap();
            world_.save(*G.snap);  // (propose leaves the world at `at`)
            G.pad = pad;
            G.p = p;
            G.tree = from ? from->tree : -1;
            gr.push_back(std::move(G));
        }
    };
    // 2.120 (Platform.h, docs/TAS.md « Les plateformes et l'horloge des zones »): from a state of the beam in or near a zone's
    // moving platforms (null: the base), the boarding planner's plans through them (the platforms where their zone's clock
    // puts them), played in the real world like the planner's, offered as leads (source "platform") — on their merit.
    int boardGen = -1000, boardCalls = 0;
    auto addBoardingPlans = [&](const Node* from) {
        if (!boarding_ || boardCalls >= kBoardingCallsPerSection) return;
        int live = 0;
        for (size_t g = nGuides; g < seqs.size(); ++g) live += !gr[g].done && seqs[g].source == "platform" ? 1 : 0;
        if (live >= 4) return;
        boardGen = gen;
        world_.restore(from ? *from->snap : *base_);
        const PlatformArea* area = boarding_->areaNear(world_.world(), kBoardingNear);
        if (!area) return;
        ++boardCalls;
        const Pad pad = from ? from->pad : basePad_;
        const PlanStats before = boarding_->stats;
        std::vector<Plan> plans = boarding_->propose(world_.world(), *area, target, pad.held, sh_.opt.plannerBudget);
        ++platformStats_.calls;
        platformStats_.ms += boarding_->stats.ms - before.ms;
        platformStats_.steps += boarding_->stats.simSteps - before.simSteps;
        for (Plan& pl : plans) {
            ++platformStats_.plans;
            if (pl.arrives) ++platformStats_.arriving;
            seqs.push_back({"platform", std::move(pl.frames)});
            seqRoot.push_back(from ? from->tree : -1);
            seqFeet.push_back({});
            seqKept.push_back(0);
            GuideRun G;
            G.snap = takeSnap();
            world_.save(*G.snap);  // (propose reads the world only)
            G.pad = pad;
            G.p = from ? from->p : baseProgress_;
            G.tree = from ? from->tree : -1;
            gr.push_back(std::move(G));
        }
    };
    // (whether a state is near a zone's platforms: its feet only, the world read when it is)
    auto nearPlatforms = [&](const Node& n) { return boarding_ && boarding_->nearAny(world_.world(), n.p.feet, kBoardingNear); };
    // 2.121 (Route.h, docs/TAS.md « Le graphe de routes »): from a state of the beam (null: the base), the route graph of the
    // section (built once per process and doors), its fastest itinerary to the section's end and the fastest through other
    // floors, the planner's copy aimed at each floor of them in turn: played in the real world like the planner's plans,
    // offered as leads (source "route") — on their merit.
    int routeGen = -1000, routeCalls = 0;
    int sectionIndex = -1;
    for (size_t k = 0; k < sh_.course.sectionEnds().size(); ++k)
        if (sh_.course.sectionEnds()[k] == target) sectionIndex = static_cast<int>(k);
    auto addRoutePlans = [&](const Node* from) {
        if (!route_ || sectionIndex < 0 || routeCalls >= kRouteCallsPerSection) return;
        int live = 0;
        for (size_t g = nGuides; g < seqs.size(); ++g) live += !gr[g].done && seqs[g].source == "route" ? 1 : 0;
        if (live + 2 > kRouteLive) return;
        routeGen = gen;
        world_.restore(from ? *from->snap : *base_);
        const GameWorld& W = world_.world();
        if (W.cinematic().active() || W.powerOffer() || W.state() != WorldState::Playing) return;
        ++routeCalls;
        const auto t0 = Clock::now();
        // The section's graph: built from the world at the section's start (its doors, its gates), shared by the threads.
        if (from) world_.restore(*base_);
        const std::shared_ptr<const RouteGraph> graph = routeGraphFor(world_.world(), sh_.course, sh_.content, sectionIndex, false);
        if (from) world_.restore(*from->snap);
        const Pad pad = from ? from->pad : basePad_;
        const Rect goal = waypointBox(W, sh_.course, target);
        const std::vector<RouteGraph::Itinerary> its =
            graph->alternatives(graph->locate(W.player().feet()), goal, graph->carried(W.player()), 2, RouteStudy::kRatio);
        if (its.empty()) {
            routeCalls = kRouteCallsPerSection;  // (no itinerary in this section's graph: a mechanism, a moving platform)
            routeStats_.ms += std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
            return;
        }
        ++routeStats_.calls;
        const PlanStats before = route_->stats;
        for (const RouteGraph::Itinerary& it : its) {
            Plan pl = route_->along(W, *graph, it, target, pad.held, sh_.opt.plannerBudget);
            if (pl.frames.empty()) continue;
            ++routeStats_.plans;
            if (pl.arrives) ++routeStats_.arriving;
            seqs.push_back({"route", std::move(pl.frames)});
            seqRoot.push_back(from ? from->tree : -1);
            seqFeet.push_back({});
            seqKept.push_back(0);
            GuideRun G;
            G.snap = takeSnap();
            world_.save(*G.snap);  // (along reads the world only)
            G.pad = pad;
            G.p = from ? from->p : baseProgress_;
            G.tree = from ? from->tree : -1;
            gr.push_back(std::move(G));
        }
        routeStats_.steps += route_->stats.simSteps - before.simSteps;
        routeStats_.ms += std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
    };
    auto dropPlans = [&] {
        for (size_t g = nGuides; g < gr.size(); ++g) giveSnap(std::move(gr[g].snap));
        seqs.resize(nGuides);
        seqRoot.resize(nGuides);
        seqFeet.resize(nGuides);
        seqKept.resize(nGuides);
        gr.resize(nGuides);
    };
    addPlans(nullptr);
    if (baseProgress_.fighting) addArenaPlans(nullptr);
    if (boarding_ && boarding_->nearAny(world_.world(), baseProgress_.feet, kBoardingNear)) addBoardingPlans(nullptr);
    addRoutePlans(nullptr);
    float bestScore = -1e30f;
    int stalled = 0, firstArrivalGen = -1;
    uint32_t steps = 0;
    auto restart = [&] {
        for (Node& n : beam) giveSnap(std::move(n.snap));
        beam.clear();
        makeRoot();
        dropPlans();
        startGuides();
        addPlans(nullptr);
        if (baseProgress_.fighting) addArenaPlans(nullptr);
        boardGen = -1000;
        if (boarding_ && boarding_->nearAny(world_.world(), baseProgress_.feet, kBoardingNear)) addBoardingPlans(nullptr);
        addRoutePlans(nullptr);
        table_.clear();  // (a wider beam may go again where the last one went)
        ++restarts;
        tune.beam = std::min(base.beam * 4, std::max(tune.beam, base.beam) * 3 / 2);
        tune.moves = std::min(32, tune.moves + 4);
        tune.len = base.len;
        bestScore = -1e30f;
        stalled = 0;
        steps = 0;
        if (index_ == 0) sh_.log("    plus aucun état en vie : la section recommence, faisceau " + std::to_string(tune.beam));
    };
    while (!sh_.stopped() && Clock::now() < deadline && static_cast<int>(steps) < maxSteps) {
        // A few generations after the first arrival — but never before the section's leads (the best
        // run's own frames, the guides') have arrived (or stopped): an earlier arrival (a plan's)
        // must not hide the one that re-joins.
        bool guideLive = false;
        for (size_t g = 0; g < nGuides; ++g) guideLive = guideLive || !gr[g].done;
        if (firstArrivalGen >= 0 && gen - firstArrivalGen >= effort.settle && !guideLive) break;
        for (size_t g = nGuides; g < gr.size(); ++g)
            if (gr[g].done && gr[g].snap) giveSnap(std::move(gr[g].snap));  // a plan played to its end
        if (gen > 0 && sh_.opt.plannerEvery > 0 && gen % sh_.opt.plannerEvery == 0 && !beam.empty()) addPlans(&beam.front());
        // 2.119: the best state fights an arena: the controller's plans from it — when the fight changed (an enemy beaten,
        // a wave) and `arenaEvery` generations went by, or every four times that anyway.
        if (sh_.opt.arenaPlans && !beam.empty() && beam.front().p.fighting) {
            const int since = gen - arenaGen;
            const int every = std::max(1, sh_.opt.arenaEvery);
            if (since >= 4 * every || (since >= every && beam.front().p.enemiesLeft != arenaLeft)) addArenaPlans(&beam.front());
        }
        // 2.120: the beam is in or near a zone's moving platforms: the boarding planner's plans from its best state there
        // that stands on the ground (on a platform too) — not one already over the gap, falling (measured: the planner's
        // plans from the beam's best state, often in the air past the ledge, did not keep it from falling).
        if (boarding_ && !beam.empty() && gen - boardGen >= std::max(1, sh_.opt.platformEvery)) {
            const Node* from = nullptr;
            for (const Node& n : beam) {
                const auto st = static_cast<PlayerState>(n.p.state);
                if ((st == PlayerState::Idle || st == PlayerState::Run || st == PlayerState::Crouch || st == PlayerState::Slide) && nearPlatforms(n)) {
                    from = &n;
                    break;
                }
            }
            if (!from && nearPlatforms(beam.front())) from = &beam.front();
            if (from) addBoardingPlans(from);
        }
        // 2.121: the route graph's itineraries from the beam's best state on the ground (none yet at the section's start: in
        // a cinematic, the base gave none), every `routeEvery` generations.
        if (route_ && !beam.empty() && gen - routeGen >= std::max(1, sh_.opt.routeEvery)) {
            const Node* from = nullptr;
            for (const Node& n : beam) {
                const auto st = static_cast<PlayerState>(n.p.state);
                if (st == PlayerState::Idle || st == PlayerState::Run || st == PlayerState::Slide || st == PlayerState::Crouch) {
                    from = &n;
                    break;
                }
            }
            if (from) addRoutePlans(from);
            else routeGen = gen;
        }
        // Expansion: every move from every state.
        std::vector<Candidate> cands;
        int prunedNow = 0;               // dropped by branch-and-bound
        std::vector<AttemptNote> notes;  // the attempts of this generation (a training's counts)
        std::vector<Crossing> crossings;
        const bool noting = static_cast<bool>(sh_.opt.onAttempts);
        // (--value: more moves to the states the network expects to finish earliest, half at least to each)
        const std::vector<int> tries = sh_.opt.value ? sh_.opt.value->allocate(beam.size(), [&](size_t i) -> const Progress& { return beam[i].p; }, tune.moves) : std::vector<int>();
        for (size_t b = 0; b < beam.size(); ++b) {
            const Node& n = beam[b];
            Tuning nt = tune;
            if (!tries.empty()) nt.moves = tries[b];
            const std::vector<Move> moves = movesFor(n, nt);
            for (const Move& m : moves) {
                world_.restore(*n.snap);
                Watch wt;
                if (noting) wt = watch();
                Candidate c;
                c.parent = static_cast<int>(b);
                c.aimed = m.aimed;
                c.pad = n.pad;
                c.frames.reserve(m.len);
                bool brokenMove = false;
                for (int t = 0; t < m.len; ++t) {
                    const InputFrame f = send(world_.world(), m.want(t), c.pad);
                    world_.step(f);
                    c.frames.push_back(f);
                    if ((n.steps + static_cast<uint32_t>(t) + 1) % kTrailStep == 0) c.pts.push_back(world_.world().player().feet());
                    if (noting) crossed(wt, &crossings);
                    if (broken(baseDeaths)) {
                        brokenMove = true;
                        break;
                    }
                    if (reachedTarget(target)) {
                        c.arrived = true;
                        break;
                    }
                    if (world_.world().powerOffer()) break;  // the next move answers it
                }
                sh_.count(index_, static_cast<int>(sectionIdx));
                if (sh_.opt.director) sayLive(n, c, m);
                // A broken attempt counts where its move started (its last state kept).
                if (brokenMove) {
                    if (noting) notes.push_back(stoppedAt(n.p, true));
                    continue;
                }
                c.p = measure(n.p.waypoint);
                if (c.p.rejected) {
                    if (noting) notes.push_back(stoppedAt(c.p, true));
                    continue;
                }
                if (c.p.waypoint > target) c.arrived = true;
                if (!c.arrived && sh_.pruner.active()) {
                    if (const Pruner::Why why = sh_.pruner.why(world_.world(), sectionIdx, target, c.p.clock, baseProgress_.clock); why != Pruner::kKept) {
                        ++prunedNow;
                        sh_.prunedBy(why);
                        if (noting) notes.push_back(stoppedAt(c.p, false));
                        continue;
                    }
                }
                // 2.111: a state reached again (the same digest, at this frame or earlier): dropped.
                if (!c.arrived && sh_.opt.transpositions && transposable(world_.world())) {
                    sh_.lookups.fetch_add(1, std::memory_order_relaxed);
                    if (table_.seen(searchStateDigest(world_.world(), c.pad.held) ^ (static_cast<uint64_t>(c.pad.cinematic) * 0x9E3779B97F4A7C15ull), world_.steps())) {
                        sh_.duplicate();
                        if (noting) notes.push_back(stoppedAt(c.p, false));
                        continue;
                    }
                }
                if (noting) {
                    if (c.p.finished) {
                        AttemptNote f;
                        f.finished = true;
                        f.clock = c.p.clock;
                        notes.push_back(f);
                    } else {
                        notes.push_back(stoppedAt(c.p, false));
                    }
                }
                cands.push_back(std::move(c));
            }
        }
        sh_.attempts(notes, crossings);
        // The guides' states at this generation (as many steps as the beam's moves).
        std::vector<int> guideCand(seqs.size(), -1);
        for (size_t g = 0; g < seqs.size(); ++g) {
            GuideRun& G = gr[g];
            if (G.done || !G.snap) continue;
            if (G.at >= seqs[g].frames.size()) {
                G.done = true;
                continue;
            }
            world_.restore(*G.snap);
            Candidate c;
            c.parent = -1 - static_cast<int>(g);
            c.pad = G.pad;
            const size_t end = std::min(seqs[g].frames.size(), G.at + static_cast<size_t>(tune.len));
            bool brokenRun = false;
            for (size_t i = G.at; i < end; ++i) {
                const InputFrame& f = seqs[g].frames[i];
                world_.step(f);
                c.frames.push_back(f);
                c.pad.held = f.held;
                if (broken(baseDeaths)) {
                    brokenRun = true;
                    break;
                }
                if (reachedTarget(target)) {
                    c.arrived = true;
                    break;
                }
            }
            G.at += c.frames.size();
            // A plan: how far the real game is from BodySim's prediction.
            if (planner_ && g >= nGuides && G.at > 0 && G.at <= seqFeet[g].size())
                planner_->stats.noteError(G.at, (world_.world().player().feet() - seqFeet[g][G.at - 1]).length());
            if (brokenRun) {
                G.done = true;
                continue;
            }
            c.p = measure(G.p.waypoint);
            if (c.p.rejected) {
                G.done = true;
                continue;
            }
            if (c.p.waypoint > target) c.arrived = true;
            world_.save(*G.snap);
            G.pad = c.pad;
            G.p = c.p;
            if (c.arrived) G.done = true;
            guideCand[g] = static_cast<int>(cands.size());
            cands.push_back(std::move(c));
        }
        if (cands.empty()) {
            if (arrivals.empty() && prunedNow == 0) restart();
            else break;  // (all of them pruned: nothing here can beat the best run's split)
            continue;
        }
        // Arrivals.
        for (const Candidate& c : cands) {
            if (!c.arrived) continue;
            Arrival a;
            if (c.parent >= 0) {
                a.frames = pathOf(beam[static_cast<size_t>(c.parent)].tree, &c.frames);
                if (beam[static_cast<size_t>(c.parent)].arena || c.aimed) a.source = "arena";  // (2.119: through an arena plan's state or an aimed press)
                else if (beam[static_cast<size_t>(c.parent)].platform) a.source = "platform";  // (2.120: through a boarding plan's state)
                else if (beam[static_cast<size_t>(c.parent)].route) a.source = "route";  // (2.121: through a route plan's state)
            } else {
                const size_t g = static_cast<size_t>(-1 - c.parent);
                const std::vector<InputFrame> played(seqs[g].frames.begin(), seqs[g].frames.begin() + static_cast<std::ptrdiff_t>(gr[g].at));
                a.frames = pathOf(seqRoot[g], &played);  // (a plan from a state of the beam: that state's path first)
                a.source = seqs[g].source;
                if (g < nGuides) a.guide = static_cast<int>(g);
                else if (a.source == "arena") ++arenaStats_.arrivals;  // (2.119)
                else if (a.source == "platform") ++platformStats_.arrivals;  // (2.120)
                else if (a.source == "route") ++routeStats_.arrivals;  // (2.121)
                else if (planner_) ++planner_->stats.arrivals;  // a plan: ranked like the beam's own
            }
            const int maxHealth = world_.world().player().maxHealth();
            a.cost = static_cast<float>(a.frames.size()) + 30.0f * static_cast<float>(std::max(0, maxHealth - c.p.health));
            a.p = c.p;
            a.pad = c.pad;
            arrivals.push_back(std::move(a));
            if (firstArrivalGen < 0) firstArrivalGen = gen;
        }
        // Selection: the best of each place and situation, a few others for diversity; the
        // guides' states always.
        std::vector<int> order(cands.size());
        for (size_t i = 0; i < order.size(); ++i) order[i] = static_cast<int>(i);
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return cands[static_cast<size_t>(a)].p.score > cands[static_cast<size_t>(b)].p.score; });
        if (sh_.opt.value) sh_.opt.value->order(order, [&](int i) -> const Progress& { return cands[static_cast<size_t>(i)].p; });  // (--value)
        std::vector<int> keep;
        std::unordered_set<uint64_t> cells;
        std::vector<int> rest;
        for (int i : order) {
            const Candidate& c = cands[static_cast<size_t>(i)];
            if (c.arrived || (c.parent < 0 && static_cast<size_t>(-1 - c.parent) < nGuides)) continue;  // a plan's state: on its merit
            if (static_cast<int>(keep.size()) < tune.beam * 9 / 10 && cells.insert(c.p.cell).second) keep.push_back(i);
            else rest.push_back(i);
        }
        while (static_cast<int>(keep.size()) < tune.beam && !rest.empty()) {
            const size_t k = static_cast<size_t>(rng_.rangeInt(0, static_cast<int>(rest.size()) - 1));
            if (cells.insert(cands[static_cast<size_t>(rest[k])].p.cell).second || rng_.chance(0.3f)) keep.push_back(rest[k]);
            rest.erase(rest.begin() + static_cast<std::ptrdiff_t>(k));
        }
        for (size_t g = 0; g < nGuides; ++g)
            if (guideCand[g] >= 0 && !cands[static_cast<size_t>(guideCand[g])].arrived) keep.push_back(guideCand[g]);
        // The routes of older runs (SearchOptions::routeHints): a few more states, those that follow
        // a route the furthest (the latest point of it within kRouteRadius px of Nova's feet).
        if (const auto& hints = sh_.opt.routeHints; !hints.empty() && effort.route) {
            const float r2 = SearchOptions::kRouteRadius * SearchOptions::kRouteRadius;
            std::vector<std::pair<size_t, int>> along;
            for (int i : rest) {
                const Candidate& c = cands[static_cast<size_t>(i)];
                if (c.arrived || c.parent < 0 || std::find(keep.begin(), keep.end(), i) != keep.end()) continue;
                size_t far = 0;
                bool near = false;
                for (size_t h = 0; h < hints.size(); ++h)
                    if ((hints[h].feet - c.p.feet).lengthSq() <= r2) far = h, near = true;
                if (near) along.push_back({far, i});
            }
            std::sort(along.begin(), along.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
            const size_t extra = static_cast<size_t>(std::max(1, tune.beam / 6));
            std::unordered_set<size_t> spots;
            for (const auto& [h, i] : along) {
                if (spots.size() >= extra) break;
                if (!spots.insert(h / 8).second) continue;  // not all on the same stretch of it
                keep.push_back(i);
                sh_.routeKept.fetch_add(1, std::memory_order_relaxed);
            }
        }
        // The plans whose state the beam kept (on its merit), once each.
        for (int i : keep)
            if (const int g = -1 - cands[static_cast<size_t>(i)].parent; g >= static_cast<int>(nGuides) && !seqKept[static_cast<size_t>(g)]) {
                seqKept[static_cast<size_t>(g)] = 1;
                if (seqs[static_cast<size_t>(g)].source == "arena") ++arenaStats_.kept;  // (2.119)
                else if (seqs[static_cast<size_t>(g)].source == "platform") ++platformStats_.kept;  // (2.120)
                else if (seqs[static_cast<size_t>(g)].source == "route") ++routeStats_.kept;  // (2.121)
                else if (planner_) ++planner_->stats.kept;
            }
        // Progress and stall: the beam widens and the moves lengthen while nothing gets better.
        const float top = cands[static_cast<size_t>(order.front())].p.score;
        if (top > bestScore + 8.0f) {
            bestScore = top;
            stalled = 0;
            tune.beam = std::max(base.beam, tune.beam * 3 / 4);
            tune.moves = std::max(base.moves, tune.moves - 2);
            tune.len = std::max(base.len, tune.len - 4);
        } else if (++stalled >= std::max(6, 180 / tune.len)) {
            stalled = 0;
            tune.beam = std::min(base.beam * 4, tune.beam * 3 / 2);
            tune.moves = std::min(32, tune.moves + 4);
            tune.len = std::min(48, tune.len + 8);
        }
        // The new generation (each state played again from its parent: one savestate per state kept).
        std::vector<Node> next;
        for (int i : keep) {
            Candidate& c = cands[static_cast<size_t>(i)];
            Node n;
            int parentTree = -1;
            if (c.parent >= 0) {
                const Node& parent = beam[static_cast<size_t>(c.parent)];
                world_.restore(*parent.snap);
                for (const InputFrame& f : c.frames) world_.step(f);
                parentTree = parent.tree;
                n.arena = parent.arena || c.aimed;
                n.platform = parent.platform;
                n.route = parent.route;
                n.steps = parent.steps + static_cast<uint32_t>(c.frames.size());
                // (2.113: its way, for the screens: its parent's, then its move's)
                const size_t keepN = std::min(parent.trail.size(), kTrailPoints - std::min(kTrailPoints, c.pts.size()));
                n.trail.assign(parent.trail.end() - static_cast<std::ptrdiff_t>(keepN), parent.trail.end());
                n.trail.insert(n.trail.end(), c.pts.begin(), c.pts.end());
            } else {
                const size_t g = static_cast<size_t>(-1 - c.parent);
                GuideRun& G = gr[g];
                world_.restore(*G.snap);
                parentTree = G.tree;
                n.arena = seqs[g].source == "arena";
                n.platform = seqs[g].source == "platform";
                n.route = seqs[g].source == "route";
                n.steps = static_cast<uint32_t>(G.at);
                // Its frames since its last state kept (all of a plan's states are not).
                c.frames.assign(seqs[g].frames.begin() + static_cast<std::ptrdiff_t>(G.treeAt), seqs[g].frames.begin() + static_cast<std::ptrdiff_t>(G.at));
                G.treeAt = G.at;
            }
            n.snap = takeSnap();
            world_.save(*n.snap);
            n.pad = c.pad;
            n.p = c.p;
            n.actions = actionsOf(world_.world());
            n.charges = chargedKeys(world_.world());
            n.slots = world_.world().player().powerSlots();
            if (sh_.opt.arenaMoves && n.p.fighting) n.aims = arenaPlanner_.aims(world_.world(), n.pad.held);
            treeParent.push_back(parentTree);
            treeFrames.push_back(std::move(c.frames));
            n.tree = static_cast<int>(treeParent.size()) - 1;
            if (c.parent < 0) gr[static_cast<size_t>(-1 - c.parent)].tree = n.tree;
            next.push_back(std::move(n));
        }
        for (Node& n : beam) giveSnap(std::move(n.snap));
        beam = std::move(next);
        if (beam.empty()) {
            if (!arrivals.empty() || prunedNow > 0) break;
            restart();
            continue;
        }
        steps += static_cast<uint32_t>(tune.len);
        ++gen;
        if (gen % 25 == 0 && index_ == 0) {
            const Progress& p = cands[static_cast<size_t>(order.front())].p;
            char line[512];
            std::snprintf(line, sizeof line, "    génération %d : %.1f s, repère %d, potentiel %.0f px, jalons %d, pieds (%.0f, %.0f), état %d, santé %d, morts %d, arène %d (%d), boss %.2f, blessures %.2f, faisceau %d, coups %d x %d pas", gen,
                          static_cast<double>(p.clock), p.waypoint, static_cast<double>(p.potential), p.milestones, static_cast<double>(p.feet.x),
                          static_cast<double>(p.feet.y), p.state, p.health, p.deaths, p.fighting ? 1 : 0, p.enemiesLeft, static_cast<double>(p.bosses), static_cast<double>(p.wounds), tune.beam, tune.moves, tune.len);
            sh_.log(line);
        }
    }
    for (Node& n : beam) giveSnap(std::move(n.snap));
    for (GuideRun& G : gr) giveSnap(std::move(G.snap));
    std::stable_sort(arrivals.begin(), arrivals.end(), [](const Arrival& a, const Arrival& b) { return a.cost < b.cost; });
    // The six earliest, and the guides' arrivals whatever their rank (the best run's own way); 2.111: and the
    // two whose exit state gives the best finish (a later arrival further along the best run's way, faster).
    std::vector<uint8_t> take(arrivals.size(), 0);
    for (size_t i = 0; i < arrivals.size(); ++i) take[i] = i < 6 || arrivals[i].guide >= 0;
    if (sh_.exitEstimate && arrivals.size() > 6) {
        std::vector<std::pair<float, size_t>> est;
        for (size_t i = 6; i < arrivals.size(); ++i) est.push_back({sh_.exitEstimate(arrivals[i].p) + (arrivals[i].cost - static_cast<float>(arrivals[i].frames.size())) / 120.0f, i});
        std::stable_sort(est.begin(), est.end());
        float worstKept = -1.0e9f;
        for (size_t i = 0; i < 6; ++i) worstKept = std::max(worstKept, sh_.exitEstimate(arrivals[i].p) + (arrivals[i].cost - static_cast<float>(arrivals[i].frames.size())) / 120.0f);
        for (size_t k = 0; k < est.size() && k < 2; ++k)
            if (est[k].first + 1.0e-4f < worstKept) take[est[k].second] = 1;
    }
    std::vector<Arrival> out;
    for (size_t i = 0; i < arrivals.size(); ++i)
        if (take[i]) out.push_back(std::move(arrivals[i]));
    return out;
}

float Worker::playOn(const ArenaWorld::State& at, const Guide& g, size_t j, uint32_t held, float clockLimit, size_t& played, AttemptNote* note,
                     std::vector<Crossing>* crossings) {
    world_.restore(at);
    const int deaths = world_.world().stats().deaths;
    Watch wt;
    if (crossings) wt = watch();
    played = 0;
    auto stopped = [&](bool broke) {
        if (note) *note = stoppedAt(measure(0), broke);
        return -1.0f;
    };
    for (size_t i = j; i < g.frames.size(); ++i) {
        InputFrame f = g.frames[i];
        if (i == j) {
            f.pressed = f.held & ~held;
            f.released = held & ~f.held;
        }
        world_.step(f);
        ++played;
        crossed(wt, crossings);
        if (broken(deaths)) return stopped(true);
        const GameWorld& w = world_.world();
        if (w.state() == WorldState::Outro || w.state() == WorldState::Completed) {
            if (sh_.opt.category == RunCategory::HundredPercent && w.stats().collectibles() < w.stats().totalCollectibles()) return stopped(false);
            if (note) {
                *note = AttemptNote{};
                note->finished = true;
                note->clock = w.timer().elapsed();
            }
            return w.timer().elapsed();
        }
        if (w.timer().elapsed() > clockLimit) return stopped(false);
    }
    return stopped(false);
}

JoinResult Worker::rejoin(const Guide& g, size_t s, const Arrival& a, float clockLimit, std::vector<AttemptNote>* notes, std::vector<Crossing>* crossings) {
    JoinResult r;
    world_.restore(*base_);
    for (const InputFrame& f : a.frames) world_.step(f);
    if (a.p.finished) {
        const GameWorld& w = world_.world();
        if (sh_.opt.category == RunCategory::HundredPercent && w.stats().collectibles() < w.stats().totalCollectibles()) return r;
        r.measured = true;
        r.finish = w.timer().elapsed();
        return r;
    }
    if (!g.finishes() || s >= g.ends.size()) return r;
    if (!tmp_) tmp_ = std::make_unique<ArenaWorld::State>();
    world_.save(*tmp_);
    // Where to take the best run up: where Nova was nearest to her state now, around its own
    // arrival there; and its arrival itself, a step or two either way.
    const Nova n = nova();
    std::vector<size_t> js = g.nearest(n.feet, n.vel, g.ends[s], 120, 3);
    for (int d : {0, -2, 2}) {
        const auto j = static_cast<ptrdiff_t>(g.ends[s]) + d;
        if (j > 0 && static_cast<size_t>(j) < g.exitAt && std::find(js.begin(), js.end(), static_cast<size_t>(j)) == js.end()) js.push_back(static_cast<size_t>(j));
    }
    for (size_t j : js) {
        size_t played = 0;
        AttemptNote note;
        const float c = playOn(*tmp_, g, j, a.pad.held, r.measured ? std::min(clockLimit, r.finish) : clockLimit, played, notes ? &note : nullptr, crossings);
        sh_.count(index_, static_cast<int>(s));
        ++r.tried;
        if (notes) notes->push_back(note);
        if (c >= 0.0f && (!r.measured || c < r.finish)) {
            r.measured = true;
            r.finish = c;
            r.seedAt = j;
            r.played = played;
        }
    }
    return r;
}

float Worker::evaluate(const std::vector<InputFrame>& frames, size_t from, const ArenaWorld::State& at, int fromWaypoint, uint32_t limit, AttemptNote* note,
                       std::vector<Crossing>* crossings) {
    world_.restore(at);
    Watch wt;
    if (crossings) wt = watch();
    // Where a run that does not finish stopped (measured once, from the start of the route).
    auto stopped = [&](bool broke) {
        if (note) *note = stoppedAt(measure(0), broke);
        return -1.0f;
    };
    for (size_t i = from; i < frames.size() && i < limit; ++i) {
        world_.step(frames[i]);
        crossed(wt, crossings);
        const GameWorld& w = world_.world();
        const RunStats& s = w.stats();
        if (w.state() == WorldState::Failed || (sh_.opt.category == RunCategory::NoDeath && s.deaths > 0) ||
            (sh_.opt.category == RunCategory::NoDamage && (s.deaths > 0 || s.damageTaken > 0)))
            return stopped(true);
        if (w.state() == WorldState::Outro || w.state() == WorldState::Completed) {
            if (sh_.opt.category == RunCategory::HundredPercent && s.collectibles() < s.totalCollectibles()) return stopped(false);
            if (note) {
                *note = AttemptNote{};
                note->finished = true;
                note->clock = w.timer().elapsed();
            }
            return w.timer().elapsed();
        }
    }
    (void)fromWaypoint;
    return stopped(false);
}

/// Counts the input changes (presses and releases) of a run: fewer is a cleaner run.
int changes(const std::vector<InputFrame>& in) {
    int n = 0;
    for (const InputFrame& f : in) n += std::popcount(f.pressed) + std::popcount(f.released);
    return n;
}

/// The presses and releases recomputed after an edit of the held keys.
void repress(std::vector<InputFrame>& in, size_t lo, size_t hi) {
    uint32_t prev = 0;
    for (size_t i = 0; i < in.size(); ++i) {
        InputFrame& f = in[i];
        f.pressed = f.held & ~prev;
        f.released = prev & ~f.held;
        prev = f.held;
        if (i < lo || i > hi) continue;
        // In the frames edited, the stick follows the direction keys held (fully, as a key does).
        const bool r = f.held & bit(Action::MoveRight), l = f.held & bit(Action::MoveLeft);
        const bool d = f.held & bit(Action::MoveDown), u = f.held & bit(Action::MoveUp);
        f.moveX = static_cast<int8_t>(r == l ? 0 : (r ? 127 : -127));
        f.moveY = static_cast<int8_t>(d == u ? 0 : (d ? 127 : -127));
    }
}

}  // namespace

InputFrame playerFrame(const GameWorld& w, InputFrame want, int& cinematicSteps) {
    if (w.cinematic().active() && w.cinematic().skippable()) {
        InputFrame f;
        f.choice = want.choice;
        if (++cinematicSteps >= kSkipHoldSteps) {
            f.flags = InputFrame::SkipCinematic;
            cinematicSteps = 0;
        }
        return f;
    }
    cinematicSteps = 0;
    return want;
}

// ------------------------------------------------------------------ the windows of the rounds

double nextRoundSeconds(double roundSeconds, double lastSeconds, bool hasRun, bool lastFoundNothing) {
    if (hasRun) return roundSeconds;
    if (!lastFoundNothing) return std::max(roundSeconds, lastSeconds);
    return std::min(std::max(roundSeconds, lastSeconds * 2.0), std::max(roundSeconds, kMaxFirstRound));
}

WindowPlanner::WindowPlanner(int sections, Mode mode)
    : last_(static_cast<size_t>(std::max(0, sections)), 0), gain_(static_cast<size_t>(std::max(0, sections)), 0.0), mode_(mode) {}

std::pair<int, int> WindowPlanner::next(int round) const {
    const int n = sections();
    if (n <= 0) return {0, 0};
    if (mode_ == Mode::Frontier) {
        const int f = std::clamp(front_, 1, n);
        return {f, f};
    }
    const int w = std::min(width(), n);
    // Each window's score: how long ago its sections were searched (in rounds), their past gains,
    // and its stalest section once more (a section left out the longest is taken first).
    int bestStart = 0, bestStalest = -1;
    double bestScore = -1.0;
    for (int s = 0; s + w <= n; ++s) {
        double score = 0.0;
        int stalest = 0;
        for (int k = s; k < s + w; ++k) {
            const int age = std::max(0, round - last_[static_cast<size_t>(k)]);
            score += static_cast<double>(age) + 2.0 * gain_[static_cast<size_t>(k)];
            stalest = std::max(stalest, age);
        }
        score += stalest;
        if (score > bestScore + 1e-9 || (std::abs(score - bestScore) <= 1e-9 && stalest > bestStalest)) {
            bestScore = score;
            bestStart = s;
            bestStalest = stalest;
        }
    }
    return {bestStart + 1, bestStart + w};
}

void WindowPlanner::done(int round, int first, int last, int64_t gainMs) {
    const int n = sections();
    if (n <= 0) return;
    if (mode_ == Mode::Frontier && first == front_) {
        // The front stays where a round gains (the essayeurs carry on from the run it gave), moves on where it
        // gains nothing; past the last section, a new pass from the first.
        if (gainMs > 0 && stay_ + 1 < kStay) {
            ++stay_;
        } else {
            stay_ = 0;
            if (++front_ > n) front_ = 1, ++pass_;
        }
    }
    if (first <= 0) first = 1, last = n;  // the whole level
    first = std::clamp(first, 1, n);
    last = std::clamp(last, first, n);
    for (int k = first - 1; k < last; ++k) {
        last_[static_cast<size_t>(k)] = std::max(last_[static_cast<size_t>(k)], round);
        double& g = gain_[static_cast<size_t>(k)];
        g = gainMs > 0 ? std::min(3.0, g + 1.0) : g * 0.5;
    }
}

// ------------------------------------------------------------------ the search

SearchOutcome search(const ContentDatabase& content, const LevelData& level, const SearchOptions& opt) {
    SearchOutcome out;
    const auto start = Clock::now();
    const auto deadline = start + std::chrono::milliseconds(static_cast<int64_t>(opt.budgetSeconds * 1000.0));
    Course course(level, content, opt.category);
    course.setTargets(opt.targets);  // 2.106: an advice's priorities in an arena (none: every enemy alike)
    Shared sh{content, level, course, opt};
    // 2.111: what branch-and-bound and the transposition table did, in the outcome (before each return).
    auto stamp = [&] {
        out.prunedSplit = sh.prunedSplit.load();
        out.prunedFinish = sh.prunedFinish.load();
        out.duplicates = sh.duplicates.load();
        out.lookups = sh.lookups.load();
    };
    auto log = [&](const std::string& s) { sh.log(s); };
    {
        char line[200];
        std::snprintf(line, sizeof line, "Parcours : %zu repères, %zu sections, %.0f px", course.waypoints().size(), course.sectionEnds().size(),
                      static_cast<double>(course.length()));
        log(line);
    }
    const int threads = std::max(1, opt.threads);
    std::vector<std::unique_ptr<Worker>> workers;
    for (int i = 0; i < threads; ++i) workers.push_back(std::make_unique<Worker>(sh, i));
    {
        // What a step and a savestate cost here (the log of the search).
        ArenaWorld& aw = workers[0]->world();
        ArenaWorld::State s;
        const auto t0 = Clock::now();
        InputFrame right;
        right.held = bit(Action::MoveRight);
        right.moveX = 127;
        int cine = 0;
        for (int i = 0; i < 1200; ++i) aw.step(playerFrame(aw.world(), right, cine));
        const auto t1 = Clock::now();
        aw.save(s);
        for (int i = 0; i < 50; ++i) aw.restore(s);
        const auto t2 = Clock::now();
        aw.restore(workers[0]->origin());
        char line[200];
        std::snprintf(line, sizeof line, "Coûts : un pas %.1f μs, un état sauvegardé %.2f Mo restauré en %.0f μs",
                      std::chrono::duration<double, std::micro>(t1 - t0).count() / 1200.0, static_cast<double>(s.size) / (1024.0 * 1024.0),
                      std::chrono::duration<double, std::micro>(t2 - t1).count() / 50.0);
        log(line);
    }
    const size_t sections = course.sectionEnds().size();

    // The best run (the seed run): where it reaches each section's end, step by step.
    Guide guide;
    if (!opt.seedRun.empty()) {
        guide = workers[0]->study(opt.seedRun);
        char line[160];
        if (guide.finishes()) std::snprintf(line, sizeof line, "Course de départ : termine la catégorie en %.3f s", static_cast<double>(guide.clock));
        else std::snprintf(line, sizeof line, "Course de départ : ne termine pas la catégorie (utilisée jusqu'où elle va)");
        log(line);
        if (guide.finishes() && opt.onBest) opt.onBest(guide.clock);
    }
    // The guides (SearchOptions::guides: a player's runs), studied the same way: the sources of the
    // search besides the best run (sourceOf(0) is the best run, sourceOf(k) the guide k).
    std::vector<Guide> extra;
    for (const std::vector<InputFrame>& g : opt.guides) {
        if (g.empty()) continue;
        extra.push_back(workers[0]->study(g));
        const Guide& x = extra.back();
        char line[200];
        if (x.finishes())
            std::snprintf(line, sizeof line, "Guide %zu : termine la catégorie en %.3f s, %zu section(s) atteinte(s)", extra.size(), static_cast<double>(x.clock),
                          x.ends.size());
        else
            std::snprintf(line, sizeof line, "Guide %zu : ne termine pas la catégorie (utilisé jusqu'où il va : %zu section(s), la dernière finie au pas %zu, %.3f s au chrono)",
                          extra.size(), x.ends.size(), x.ends.empty() ? size_t(0) : x.ends.back(),
                          static_cast<double>(x.ends.empty() ? 0.0f : x.clockAt[std::min(x.ends.back(), x.clockAt.size() - 1)]));
        log(line);
    }
    out.guideSources = static_cast<int>(extra.size());
    const size_t nsrc = 1 + extra.size();
    auto sourceOf = [&](size_t k) -> const Guide& { return k == 0 ? guide : extra[k - 1]; };
    // The strategy whose slice runs now (the portfolio credits each faster run to it).
    std::string arm = Portfolio::kBeam;
    std::mutex offerMutex;

    // The best whole run of this search: the seed run, then each faster one found (verified from
    // the load before it is kept).
    std::vector<InputFrame> best;
    float bestClock = -1.0f;
    if (guide.finishes()) best = opt.seedRun, bestClock = guide.clock;
    bool bestJoined = false;
    size_t bestJoinAt = 0, bestJoinSeedAt = 0;
    auto offer = [&](std::vector<InputFrame> run, float clock, bool joined, size_t joinAt, size_t joinSeedAt, const std::string& how, const std::string& source) {
        std::lock_guard<std::mutex> offerLock(offerMutex);  // (the portfolio's strategies offer from their threads)
        if (bestClock >= 0.0f && clock + 1e-6f >= bestClock) return;
        if (opt.portfolio) opt.portfolio->credit(arm, bestClock, clock);
        char line[200];
        if (bestClock >= 0.0f) std::snprintf(line, sizeof line, "%s : %.3f s -> %.3f s", how.c_str(), static_cast<double>(bestClock), static_cast<double>(clock));
        else std::snprintf(line, sizeof line, "%s : %.3f s", how.c_str(), static_cast<double>(clock));
        log(line);
        best = std::move(run);
        bestClock = clock;
        bestJoined = joined;
        bestJoinAt = joinAt;
        bestJoinSeedAt = joinSeedAt;
        if (opt.onBest) opt.onBest(clock);
        out.bestSource = source;
        if (opt.onRun) opt.onRun(best, clock, source);
    };

    // What the planners did (all threads), in the outcome and the log.
    auto plannerReport = [&] {
        if (!opt.planner) return;
        PlanStats t;
        for (auto& w : workers) t.add(w->planStats());
        t.wins = out.planner.wins;
        out.planner = t;
        char line[400];
        auto err = [&](int b) { return t.errN[b] > 0 ? t.err[b] / static_cast<double>(t.errN[b]) : 0.0; };
        std::snprintf(line, sizeof line,
                      "Planificateur : %lld plans (%lld arrivent dans la copie), %lld gardés par les faisceaux, %lld arrivés dans le vrai jeu, %lld sections gagnées ; "
                      "écart copie / jeu %.1f px (<= 32 pas), %.1f px (<= 128), %.1f px (plus) ; %.1f s de planification, %lld pas simulés",
                      static_cast<long long>(t.proposals), static_cast<long long>(t.arriving), static_cast<long long>(t.kept), static_cast<long long>(t.arrivals),
                      static_cast<long long>(t.wins), err(0), err(1), err(2), t.ms / 1000.0, static_cast<long long>(t.simSteps));
        log(line);
    };
    // 2.119: what the arena planner did (all threads), in the outcome and the log (only when it planned).
    auto arenaReport = [&] {
        ArenaStats t;
        for (auto& w : workers) t.add(w->arenaStats());
        t.wins = out.arena.wins;
        out.arena = t;
        if (t.calls == 0 && t.aimed == 0) return;
        char line[400];
        std::snprintf(line, sizeof line,
                      "Planificateur d'arène : %lld appels, %lld plans (%lld vident l'arène), %lld gardés par les faisceaux, %lld arrivés au bout de leur "
                      "section, %lld sections gagnées ; %.1f s de combat simulé (%lld images) ; %lld coups visés essayés",
                      static_cast<long long>(t.calls), static_cast<long long>(t.plans), static_cast<long long>(t.clearing), static_cast<long long>(t.kept),
                      static_cast<long long>(t.arrivals), static_cast<long long>(t.wins), t.ms / 1000.0, static_cast<long long>(t.steps),
                      static_cast<long long>(t.aimed));
        log(line);
    };
    // 2.120: what the boarding planner did (all threads), in the outcome and the log (only when it planned).
    auto platformReport = [&] {
        PlatformStats t;
        for (auto& w : workers) t.add(w->platformStats());
        t.wins = out.platform.wins;
        out.platform = t;
        if (t.calls == 0) return;
        char line[400];
        std::snprintf(line, sizeof line,
                      "Plans d'embarquement : %lld appels, %lld plans (%lld arrivent dans la copie), %lld gardés par les faisceaux, %lld arrivés au bout de "
                      "leur section, %lld sections gagnées ; %.1f s de planification, %lld pas simulés",
                      static_cast<long long>(t.calls), static_cast<long long>(t.plans), static_cast<long long>(t.arriving), static_cast<long long>(t.kept),
                      static_cast<long long>(t.arrivals), static_cast<long long>(t.wins), t.ms / 1000.0, static_cast<long long>(t.steps));
        log(line);
    };
    // 2.121: what the route planner did (all threads), in the outcome and the log (only when it planned).
    auto routeReport = [&] {
        RouteStats t;
        for (auto& w : workers) t.add(w->routeStats());
        t.wins = out.route.wins;
        out.route = t;
        if (t.calls == 0) return;
        char line[400];
        std::snprintf(line, sizeof line,
                      "Graphe des routes : %lld appels, %lld plans (%lld arrivent dans la copie), %lld gardés par les faisceaux, %lld arrivés au bout de "
                      "leur section, %lld sections gagnées ; %.1f s de planification, %lld pas simulés",
                      static_cast<long long>(t.calls), static_cast<long long>(t.plans), static_cast<long long>(t.arriving), static_cast<long long>(t.kept),
                      static_cast<long long>(t.arrivals), static_cast<long long>(t.wins), t.ms / 1000.0, static_cast<long long>(t.steps));
        log(line);
    };
    std::vector<InputFrame> run;  // the run so far
    bool splicing = false;        // the splice under way (its gains are the splice's)
    auto adopt = [&](const Arrival& a) {
        if (a.source == "planner") ++out.planner.wins;  // a section won by a plan
        if (a.source == "arena") ++out.arena.wins;      // 2.119: by the way of an arena plan
        if (a.source == "platform") ++out.platform.wins;  // 2.120: by the way of a boarding plan
        if (a.source == "route") ++out.route.wins;        // 2.121: by the way of a route plan
        std::vector<std::thread> pool;
        for (auto& w : workers) pool.emplace_back([&w, &a] { w->advanceBase(a.frames, a.pad); });
        for (auto& t : pool) t.join();
        run.insert(run.end(), a.frames.begin(), a.frames.end());
    };
    // Every arena must be the same world now (determinism, checked as the search goes).
    auto sameWorlds = [&] {
        const uint64_t d0 = workers[0]->baseDigest();
        for (auto& w : workers)
            if (w->baseDigest() != d0) return false;
        return true;
    };
    // The waits of the phase leads (guidesFor), by section, source and the run's length so far.
    std::map<std::tuple<size_t, size_t, size_t>, Worker::PhaseWait> phaseWaits;
    // The run so far is the best run's own beginning.
    auto onGuide = [&] { return !guide.frames.empty() && run.size() <= guide.frames.size() && std::equal(run.begin(), run.end(), guide.frames.begin()); };
    // The best run's frames for section `s`, from the base: while the run is the best run's own,
    // its next frames; else its frames of that section by the section's index, and from where
    // Nova was nearest to her state now (realigned).
    auto guidesFor = [&](size_t s) {
        std::vector<Lead> gs;
        const uint32_t held = workers[0]->basePad().held;
        const Worker::Nova n = workers[0]->baseNova();
        for (size_t k = 0; k < nsrc; ++k) {
            const std::string name = k == 0 ? "best" : "guide";
            const Guide& g = sourceOf(k);
            const size_t from = g.sectionStart(s);
            if (g.frames.empty() || from == Guide::kNone || from >= g.exitAt) continue;
            const size_t to = std::min(g.frames.size(), (s < g.ends.size() ? g.ends[s] : g.exitAt) + 240);
            if (k == 0 && onGuide()) {
                if (run.size() < to)
                    gs.push_back({name, std::vector<InputFrame>(g.frames.begin() + static_cast<std::ptrdiff_t>(run.size()), g.frames.begin() + static_cast<std::ptrdiff_t>(to))});
                continue;
            }
            gs.push_back({name, seamed(g.frames, from, to - from, held)});
            for (size_t j : g.nearest(n.feet, n.vel, from, 120, 1))
                if (j != from) gs.push_back({name, seamed(g.frames, j, to - from, held)});
        }
        // 2.118 (Wait.h): the ways through the section with a mechanism's key pressed earlier, from this very state.
        for (const SearchOptions::WaitLead& wl : opt.waitLeads)
            if (wl.section == static_cast<int>(s) && wl.frames.size() > run.size() && std::equal(run.begin(), run.end(), wl.frames.begin()))
                gs.push_back({wl.source, std::vector<InputFrame>(wl.frames.begin() + static_cast<std::ptrdiff_t>(run.size()), wl.frames.end())});
        // Phase leads (docs/TAS.md « Le réalignement de phase »): when the run is EARLY on a source
        // here, that source's frames for the section after the wait that takes them furthest along
        // its path (what moves with time back in phase; a wait for the energy, a door...).
        if (opt.phaseLeads) {
            const float now = workers[0]->baseProgress().clock;
            for (size_t k = 0; k < nsrc; ++k) {
                const Guide& g = sourceOf(k);
                const size_t from = g.sectionStart(s);
                if (g.frames.empty() || !g.finishes() || from == Guide::kNone || from >= g.exitAt) continue;
                const float lead = g.clockAt[std::min(from, g.clockAt.size() - 1)] - now;
                if (lead < SearchOutcome::kEarlyLead) continue;
                const auto key = std::make_tuple(s, k, run.size());
                auto it = phaseWaits.find(key);
                if (it == phaseWaits.end()) {
                    const int maxK = static_cast<int>(std::lround(std::min(8.0f, lead + 0.5f) * 120.0f));
                    const Worker::PhaseWait w = workers[0]->phaseWait(g, s, course.sectionEnds()[s], maxK, 4);
                    it = phaseWaits.emplace(key, w).first;
                    std::string what;
                    char b[120];
                    if (w.arrive >= 0) {
                        std::snprintf(b, sizeof b, "arrivée après %.3f s d'attente (%.3f s au chrono)", w.arrive / 120.0, static_cast<double>(w.arrival));
                        what = b;
                    }
                    if (w.reach >= 0) {
                        std::snprintf(b, sizeof b, "%sle plus loin sur son chemin après %.3f s d'attente", what.empty() ? "" : " ; ", w.reach / 120.0);
                        what += b;
                    }
                    char line[300];
                    std::snprintf(line, sizeof line, "    phase : la course en avance de %.2f s sur %s ; ses images de la section %zu : %s", static_cast<double>(lead),
                                  k == 0 ? "la meilleure course" : "un guide", s + 1, what.empty() ? "aucune attente ne les remet en phase" : what.c_str());
                    log(line);
                }
                const size_t to = std::min(g.frames.size(), (s < g.ends.size() ? g.ends[s] : g.exitAt) + 240);
                // (an arrival after a wait that ate the lead is not worth a place in the beam)
                const float srcEnd = g.clockAt[std::min(s < g.ends.size() ? g.ends[s] : g.exitAt, g.clockAt.size() - 1)];
                const int arrive = it->second.arrival + SearchOutcome::kEarlyLead <= srcEnd ? it->second.arrive : -1;
                for (const int w : {it->second.reach, arrive}) {
                    if (w <= 0) continue;  // (none, or no wait: the source's frames as they are, offered above)
                    std::vector<InputFrame> fr(static_cast<size_t>(w));
                    fr.front().released = held;
                    const std::vector<InputFrame> rest = seamed(g.frames, from, to - from, 0);
                    fr.insert(fr.end(), rest.begin(), rest.end());
                    gs.push_back({"phase", std::move(fr)});
                }
            }
        }
        return gs;
    };
    // A section searched by every thread from the base: the arrivals, each way once.
    // A route hint is a start, never a ceiling: once the best run reaches the section's end no later
    // than the route did (its point nearest to the section's checkpoint), the section is searched
    // without it (its pull stops, the search goes on beyond the player's way).
    auto routeWanted = [&](size_t s) {
        const auto& hints = opt.routeHints;
        if (hints.empty()) return false;
        if (!guide.finishes() || s >= guide.ends.size()) return true;
        const Vec2 at = course.waypoints()[static_cast<size_t>(course.sectionEnds()[s])].feet;
        size_t h = 0;
        for (size_t k = 1; k < hints.size(); ++k)
            if ((hints[k].feet - at).lengthSq() < (hints[h].feet - at).lengthSq()) h = k;
        return guide.clockAt[std::min(guide.ends[s], guide.clockAt.size() - 1)] > hints[h].clock;
    };
    auto searchSection = [&](size_t s, Clock::time_point until, const Effort& effort, const std::vector<Lead>& gs) {
        // (2.113: the essayeurs of this search are on section s now, with the beam)
        if (opt.director) opt.director->stage(opt.firstWorker, threads, Portfolio::kBeam, static_cast<int>(s));
        Effort e = effort;
        e.route = routeWanted(s);
        std::vector<std::vector<Arrival>> found(workers.size());
        {
            std::vector<std::thread> pool;
            for (size_t i = 0; i < workers.size(); ++i) pool.emplace_back([&, i] { found[i] = workers[i]->section(course.sectionEnds()[s], until, 120 * 600, gs, e); });
            for (auto& t : pool) t.join();
        }
        std::vector<Arrival> all;
        for (auto& f : found)
            for (Arrival& a : f) {
                bool seen = false;
                for (const Arrival& o : all) seen = seen || (o.frames.size() == a.frames.size() && o.frames == a.frames);
                if (!seen) all.push_back(std::move(a));
            }
        std::stable_sort(all.begin(), all.end(), [](const Arrival& a, const Arrival& b) { return a.cost < b.cost; });
        return all;
    };
    // The arrivals of section `s` ranked by the finish they give: the first ones (and the
    // guides') played on with the rest of the best run (measured), the others estimated.
    auto rank = [&](size_t s, std::vector<Arrival> all) {
        std::vector<Ranked> r(all.size());
        for (size_t i = 0; i < all.size(); ++i) r[i].a = std::move(all[i]);
        // The sources an arrival can re-join here: the best run and every guide that finishes.
        std::vector<size_t> joinable;
        for (size_t k = 0; k < nsrc; ++k)
            if (sourceOf(k).finishes() && s < sourceOf(k).ends.size()) joinable.push_back(k);
        const bool canJoin = !joinable.empty();
        std::vector<size_t> tried;
        const size_t first = std::max<size_t>(8, 2 * workers.size());
        for (size_t i = 0; i < r.size(); ++i)
            if (r[i].a.p.finished || (canJoin && (i < first || r[i].a.guide >= 0))) tried.push_back(i);
        float refClock = bestClock;
        for (size_t k : joinable)
            if (refClock < 0.0f || sourceOf(k).clock < refClock) refClock = sourceOf(k).clock;
        const float limit = refClock + 5.0f;
        {
            std::vector<std::thread> pool;
            for (size_t wi = 0; wi < workers.size(); ++wi)
                pool.emplace_back([&, wi] {
                    std::vector<AttemptNote> notes;
                    std::vector<Crossing> crossings;
                    const bool noting = static_cast<bool>(opt.onAttempts);
                    for (size_t k = wi; k < tried.size(); k += workers.size()) {
                        Ranked& x = r[tried[k]];
                        // Into each source: the fastest finish (an arrival at the exit is its own).
                        for (size_t src : joinable) {
                            JoinResult j = workers[wi]->rejoin(sourceOf(src), s, x.a, x.j.measured ? std::min(limit, x.j.finish) : limit,
                                                               noting ? &notes : nullptr, noting ? &crossings : nullptr);
                            j.src = src;
                            j.tried += x.j.tried;
                            if (j.measured && (!x.j.measured || j.finish < x.j.finish)) x.j = j;
                            else x.j.tried = j.tried;
                            if (x.a.p.finished) break;
                        }
                    }
                    sh.attempts(notes, crossings);
                });
            for (auto& t : pool) t.join();
        }
        float rest = 0.0f;
        for (size_t k : joinable) {
            const Guide& g = sourceOf(k);
            const float left = g.clock - g.clockAt[std::min(g.ends[s], g.clockAt.size() - 1)];
            if (k == joinable.front() || left < rest) rest = left;
        }
        for (Ranked& x : r) {
            if (x.j.measured) continue;
            // As if the best run's rest followed from here (a heart lost counted as time), with a
            // margin: an arrival that cannot re-join is a guess. Without a best run: by cost.
            const float hurt = (x.a.cost - static_cast<float>(x.a.frames.size())) / 120.0f;
            x.j.finish = canJoin ? x.a.p.clock + rest + hurt + 0.25f : 1.0e6f + x.a.cost;
            // 2.111: by its exit state when the best run is known (its nearest state, that run's rest from there):
            // an arrival later at the checkpoint but further along the best run's way is not ranked behind.
            if (canJoin && sh.exitEstimate) x.j.finish = sh.exitEstimate(x.a.p) + hurt + 0.25f;
        }
        // The early arrivals that did not re-join (out of phase for the best run's next sections):
        // kept for the phase realignment, the earliest two per section (docs/TAS.md).
        if (guide.finishes() && s < guide.ends.size() && s + 1 < sections) {
            const float split = guide.clockAt[std::min(guide.ends[s], guide.clockAt.size() - 1)];
            for (const Ranked& x : r) {
                if (x.j.measured || x.a.p.finished || x.a.p.clock + SearchOutcome::kEarlyLead > split) continue;
                std::vector<SearchOutcome::EarlyArrival*> same;
                for (auto& e : out.early)
                    if (e.sections == s + 1) same.push_back(&e);
                bool dominated = false;
                for (const auto* e : same) dominated = dominated || (e->clock <= x.a.p.clock + 1e-4f && e->health >= x.a.p.health);
                if (dominated) continue;
                SearchOutcome::EarlyArrival e;
                e.run = run;
                e.run.insert(e.run.end(), x.a.frames.begin(), x.a.frames.end());
                e.sections = s + 1;
                e.clock = x.a.p.clock;
                e.lead = split - x.a.p.clock;
                e.health = x.a.p.health;
                if (same.size() < 2) {
                    out.early.push_back(std::move(e));
                } else {
                    auto* worst = *std::max_element(same.begin(), same.end(), [](const auto* a, const auto* b) { return a->clock < b->clock; });
                    if (worst->clock > e.clock) *worst = std::move(e);
                }
            }
        }
        // Measured first (by their finish): an arrival that cannot re-join often got there by leaving
        // something the rest needs behind (a power, a lever); then the others, by their estimate.
        std::stable_sort(r.begin(), r.end(), [](const Ranked& a, const Ranked& b) {
            return a.j.measured != b.j.measured ? a.j.measured : a.finish() < b.finish();
        });
        // 2.109: each arrival's time over the section (the potential), the best estimated ones (the candidate).
        if (opt.onSectionTime || opt.onArrival) {
            const float startClock = workers[0]->baseProgress().clock;
            int told = 0;
            for (const Ranked& x : r) {
                if (opt.onSectionTime && x.a.p.waypoint > course.sectionEnds()[s]) opt.onSectionTime(s, x.a.p.clock - startClock, x.a.source);
                if (opt.onArrival && !x.j.measured && x.a.source != "best" && told < 3) {
                    std::vector<InputFrame> whole = run;
                    whole.insert(whole.end(), x.a.frames.begin(), x.a.frames.end());
                    opt.onArrival(whole, s + 1, x.a.p.clock, x.finish(), x.a.source);
                    ++told;
                }
            }
        }
        // The fastest measured finish: a whole run, verified from the load, kept when faster.
        const Ranked* top = nullptr;
        for (const Ranked& x : r)
            if (x.j.measured) {
                ++out.rejoins;
                if (!top || x.j.finish < top->j.finish) top = &x;
            }
        if (top && (bestClock < 0.0f || top->j.finish + 1e-6f < bestClock)) {
            std::vector<InputFrame> whole = run;
            whole.insert(whole.end(), top->a.frames.begin(), top->a.frames.end());
            const size_t joinAt = whole.size();
            const std::vector<InputFrame> tail = seamed(sourceOf(top->j.src).frames, top->j.seedAt, top->j.played, top->a.pad.held);
            whole.insert(whole.end(), tail.begin(), tail.end());
            const float c = workers[0]->evaluate(whole, 0, workers[0]->origin(), 0, static_cast<uint32_t>(whole.size()));
            const std::string into = top->j.src == 0 ? std::string() : " (dans le guide " + std::to_string(top->j.src) + ")";
            if (c >= 0.0f)
                offer(std::move(whole), c, top->j.played > 0 && top->j.src == 0, joinAt, top->j.seedAt, "Raccord après la section " + std::to_string(s + 1) + into,
                      splicing ? std::string("splice") : top->a.source == "best" ? std::string("beam") : top->a.source);
            else log("Raccord après la section " + std::to_string(s + 1) + " non reproduit depuis le départ : ignoré");
        }
        return r;
    };
    auto sectionLine = [&](size_t s, const Arrival& w, const Ranked* how) {
        char line[360], fin[64];
        // (2.113: no run to measure or estimate the finish by — the first phase —, or a section kept as it is: no number)
        const float f = how ? how->finish() : 0.0f;
        if (f > 0.0f && f < 1.0e5f) std::snprintf(fin, sizeof fin, "fin %s %.3f s", how->j.measured ? "mesurée" : "estimée", static_cast<double>(f));
        else std::snprintf(fin, sizeof fin, "fin non estimée");
        std::snprintf(line, sizeof line, "Section %zu/%zu : %.3f s au chrono (%zu pas), santé %d, %s, %lld essais (abandonnés : %lld au point de passage, %lld à la fin ; doublons %lld)",
                      s + 1, sections, static_cast<double>(w.p.clock), run.size(), w.p.health, fin, static_cast<long long>(sh.explored.load()),
                      static_cast<long long>(sh.prunedSplit.load()), static_cast<long long>(sh.prunedFinish.load()), static_cast<long long>(sh.duplicates.load()));
        log(line);
    };

    // The splice (docs/TAS.md « Les guides »): from the load, section by section, every source's
    // way through the section (the best run's and each guide's, by the section's index and
    // realigned on Nova's position) is played from where the splice is; the arrivals are ranked by
    // the finish they give (re-joined into every source, measured) and the best one is taken — a
    // sum of the best segments that really plays. A faster whole run is offered at once (played
    // from the load, then verified like any run); the round then builds on the best run so far.
    auto resetAll = [&](const std::vector<InputFrame>& frames, Pad pad) {
        std::vector<std::thread> pool;
        for (auto& w : workers) pool.emplace_back([&w, &frames, pad] { w->resetBase(frames, pad); });
        for (auto& t : pool) t.join();
    };
    if (opt.splice && !extra.empty() && sections > 0 && opt.startRun.empty() && !sh.stopped() && Clock::now() < deadline) {
        splicing = true;
        log("Assemblage : la meilleure course et " + std::to_string(extra.size()) + " guide(s), section par section");
        run.clear();
        resetAll(run, Pad{});
        for (size_t s = 0; s < sections && !sh.stopped() && Clock::now() < deadline; ++s) {
            if (opt.onStage) opt.onStage(static_cast<int>(s) + 1, static_cast<int>(sections));
            const uint32_t held = workers[0]->basePad().held;
            const Worker::Nova n = workers[0]->baseNova();
            std::vector<std::pair<size_t, std::vector<InputFrame>>> ways;  // (source, its frames from the base)
            for (size_t k = 0; k < nsrc; ++k) {
                const Guide& g = sourceOf(k);
                const size_t from = g.sectionStart(s);
                if (g.frames.empty() || from == Guide::kNone || from >= g.exitAt) continue;
                const size_t to = std::min(g.frames.size(), (s < g.ends.size() ? g.ends[s] : g.exitAt) + 240);
                std::vector<size_t> starts = {from};
                if (s > 0)
                    for (size_t j : g.nearest(n.feet, n.vel, from, 120, 2))
                        if (std::find(starts.begin(), starts.end(), j) == starts.end()) starts.push_back(j);
                for (size_t j : starts)
                    if (j < to) ways.emplace_back(k, seamed(g.frames, j, to - j, held));
            }
            std::vector<std::optional<Arrival>> got(ways.size());
            {
                std::vector<std::thread> pool;
                for (size_t wi = 0; wi < workers.size(); ++wi)
                    pool.emplace_back([&, wi] {
                        for (size_t k = wi; k < ways.size(); k += workers.size()) {
                            got[k] = workers[wi]->playTo(ways[k].second, course.sectionEnds()[s]);
                            sh.count(static_cast<int>(wi), static_cast<int>(s));
                        }
                    });
                for (auto& t : pool) t.join();
            }
            std::vector<Arrival> all;
            for (size_t k = 0; k < got.size(); ++k)
                if (got[k]) {
                    got[k]->guide = static_cast<int>(k);
                    got[k]->source = ways[k].first == 0 ? "best" : "guide";
                    all.push_back(std::move(*got[k]));
                }
            out.spliceWays += static_cast<int>(ways.size());
            out.spliceArrivals += static_cast<int>(all.size());
            if (all.empty()) {
                log("Assemblage : aucune source ne passe la section " + std::to_string(s + 1) + " depuis là");
                break;
            }
            std::vector<Ranked> ranked = rank(s, std::move(all));
            for (const Ranked& x : ranked) out.spliceJoined += x.j.measured ? 1 : 0;
            const Ranked top = ranked.front();
            const size_t src = ways[static_cast<size_t>(top.a.guide)].first;
            adopt(top.a);
            if (!sameWorlds()) {
                out.why = "les mondes des fils de la recherche divergent (non-déterminisme)";
                stamp();
                return out;
            }
            if (src != 0) ++out.splicedSections;
            const std::string from = src == 0 ? std::string("la meilleure course") : "le guide " + std::to_string(src);
            char line[240];
            std::snprintf(line, sizeof line, "Assemblage, section %zu/%zu : %s, %.3f s au chrono, fin %s %.3f s", s + 1, sections, from.c_str(),
                          static_cast<double>(top.a.p.clock), top.j.measured ? "mesurée" : "estimée", static_cast<double>(top.finish()));
            log(line);
            if (top.a.p.finished) break;
        }
        if (!run.empty()) {
            const float c = workers[0]->evaluate(run, 0, workers[0]->origin(), 0, static_cast<uint32_t>(run.size()));
            out.spliceClock = c;
            if (c >= 0.0f) offer(run, c, false, 0, 0, "Assemblage des guides", "splice");
        }
        // The round builds on the best run so far (the splice's, or a re-join's, when faster).
        if (bestClock >= 0.0f && (!guide.finishes() || bestClock + 1e-6f < guide.clock)) {
            guide = workers[0]->study(best);
            char line[160];
            std::snprintf(line, sizeof line, "La recherche part de la meilleure course assemblée : %.3f s", static_cast<double>(guide.clock));
            log(line);
        }
        run.clear();
        resetAll(run, Pad{});
        splicing = false;
    }
    // Branch-and-bound (tools/tas/Bound.h): with a portfolio and a best run, the beam drops the
    // states that cannot reach their section's end before the best run's split (the best run the
    // round builds on: after the splice, when it made a faster one).
    // 2.111 (docs/TAS.md « Le plancher »): the bound to the FINISH (Bound.h FinishBound) — the time
    // bound to the section's end, the floor of each section after it — and the rule: the finish,
    // the split only where it stays safe (Pruner::Rule; the portfolio's boundRule, --split-bound: before).
    std::unique_ptr<FinishBound> finishBound;
    const int boundRule = opt.boundRule >= 0 ? std::clamp(opt.boundRule, 0, 2) : opt.portfolio ? std::clamp(opt.portfolio->boundRule, 0, 2) : -1;
    if (guide.finishes() && ((opt.portfolio && opt.portfolio->branchAndBound) || opt.boundRule >= 0)) {
        workers[0]->world().restore(workers[0]->origin());
        finishBound = std::make_unique<FinishBound>(course, workers[0]->world().world(), &content);
        if (opt.floor2111) finishBound->useLoose();
        float vx = 0.0f, v = 0.0f;
        for (const Vec2& u : guide.vel) vx = std::max(vx, std::abs(u.x)), v = std::max(v, u.length());
        finishBound->observe(vx, v);
        if (opt.portfolio) finishBound->near().extra = opt.portfolio->lowerBound;
        workers[0]->noteRoute(guide, *finishBound);
        sh.pruner.bound = &finishBound->near();
        sh.pruner.finish = finishBound.get();
        sh.pruner.rule = static_cast<Pruner::Rule>(boundRule);
        sh.pruner.bestFinish = guide.clock;
        sh.pruner.slack = opt.portfolio ? opt.portfolio->boundSlack : 0.0f;
        for (size_t s = 0; s < guide.ends.size(); ++s) {
            sh.pruner.split.push_back(guide.clockAt[std::min(guide.ends[s], guide.clockAt.size() - 1)]);
            sh.pruner.startSplit.push_back(guide.clockAt[std::min(guide.sectionStart(s), guide.clockAt.size() - 1)]);
        }
        for (size_t s = 0; s < finishBound->sections(); ++s) out.theoretical.push_back(finishBound->section(s));
        char line[240];
        std::snprintf(line, sizeof line, "Borne de la fin : plancher %.3f s (la meilleure course %.3f s), règle %s", static_cast<double>(finishBound->total()),
                      static_cast<double>(guide.clock), sh.pruner.rule == Pruner::Rule::Split ? "point de passage" : sh.pruner.rule == Pruner::Rule::Finish ? "fin" : "fin et point de passage");
        log(line);
    }
    // 2.111: an arrival's exit state, the finish it gives: the best run's rest from its state nearest to it
    // (place and speed, within 2 s of its own arrival there), a second per 200 px still between them.
    if (guide.finishes() && boundRule > 0)
        sh.exitEstimate = [&guide](const Progress& p) {
            const float hurt = 0.0f;
            const auto it = std::upper_bound(guide.clockAt.begin(), guide.clockAt.end(), p.clock);
            const size_t center = it == guide.clockAt.begin() ? 0 : static_cast<size_t>(it - guide.clockAt.begin()) - 1;
            const std::vector<size_t> js = guide.nearest(p.feet, p.vel, std::min(center, guide.exitAt), 240, 1);
            if (js.empty()) return p.clock + 1.0e3f;
            const size_t j = js.front();
            const float off = (guide.feet[j] - p.feet).length() + 0.02f * (guide.vel[j] - p.vel).length();
            return p.clock + (guide.clock - guide.clockAt[j]) + off / 200.0f + hurt;
        };

    const Effort normal{opt.beam, 10, 16, 4};
    const bool windowed = opt.windowFirst > 0 && guide.finishes() && sections > 0 && guide.ends.size() >= sections;
    size_t kept = 0;
    // The portfolio (tools/tas/Portfolio.h): a slice of a strategy other than the beam, from the
    // best run, within the round's window (`armFirst`..`armLast`, 0-based; -1: to the exit).
    int armFirst = 0, armLast = -1, slices = 0;
    auto armSlice = [&](int a, Clock::time_point until, const std::function<void()>& refineSlice) {
        Portfolio& P = *opt.portfolio;
        const float before = bestClock;
        const auto t0 = Clock::now();
        arm = P.id(a);
        if (opt.director) opt.director->stage(opt.firstWorker, threads, arm, armFirst);  // (2.113: where its essayeurs are, what they do)
        if (arm == Portfolio::kRefine) {
            refineSlice();
        } else {
            Slice sl;
            sl.best = best;
            sl.bestClock = bestClock;
            sl.keep = kept;
            sl.firstSection = armFirst;
            sl.lastSection = armLast;
            sl.until = until;
            sl.threads = threads;
            sl.seed = opt.seed * 131u + static_cast<uint64_t>(++slices) * 7919u;
            sl.pruner = sh.pruner.active() ? &sh.pruner : nullptr;
            sl.stopped = [&] { return sh.stopped(); };
            sl.count = [&](int64_t n) {
                sh.explored.fetch_add(n, std::memory_order_relaxed);
                if (opt.exploredTotal) opt.exploredTotal->fetch_add(n, std::memory_order_relaxed);
            };
            sl.log = log;
            sl.offer = [&](const std::vector<InputFrame>& r, float c, const std::string& how) { offer(r, c, false, 0, 0, how, arm); };  // (the arm: its source)
            sl.onLead = opt.onLead;
            if (opt.director) {
                sl.think = [&](const Thought& t) { opt.director->think(t); };
                sl.live = [&](int w, const LiveTry& t) { opt.director->live(opt.firstWorker + w, t); };
                const auto counted = sl.count;
                sl.count = [&, counted](int64_t n) {
                    counted(n);
                    opt.director->counted(opt.firstWorker, threads, n);
                };
            }
            P.runSlice(a, sl);
            if (P.id(a) == Portfolio::kTrajectory && P.trajectory().exhausted()) {
                P.trajectoryDone(bestClock);
                if (opt.director) opt.director->trajectoriesExhausted(bestClock);
            }
        }
        arm = Portfolio::kBeam;
        const double secs = std::chrono::duration<double>(Clock::now() - t0).count();
        P.record(a, secs * threads, before, bestClock);
        char line[200];
        std::snprintf(line, sizeof line, "Tranche %s (%.0f s) : meilleure course %.3f s%s", strategyLabel(P.id(a)).c_str(), secs, static_cast<double>(bestClock),
                      bestClock + 1e-6f < before ? " (améliorée)" : "");
        log(line);
    };
    if (!windowed) {
        // The whole level, section by section. Each section keeps its best arrival for every set of
        // powers carried (the answers to a power offer differ there): when a later section cannot
        // be finished, the search goes back to the section before and takes its next arrival (a
        // few times at most).
        struct Decision {
            size_t runSize = 0;
            Pad pad;
            std::vector<Arrival> options;
            size_t used = 0;
        };
        std::vector<Decision> taken;
        int backtracks = 0;
        size_t s0 = 0;
        if (!opt.startRun.empty()) {
            // A run already under way: its frames kept, the search goes on from the section they end in.
            run = opt.startRun;
            Pad pad;
            pad.held = run.back().held;
            std::vector<std::thread> pool;
            for (auto& w : workers) pool.emplace_back([&w, &run, pad] { w->resetBase(run, pad); });
            for (auto& t : pool) t.join();
            s0 = static_cast<size_t>(sh.sectionOf(workers[0]->baseProgress().waypoint));
        }
        for (size_t s = s0; s < sections;) {
            const auto now = Clock::now();
            if (now >= deadline || sh.stopped()) {
                out.why = sh.stopped() ? "recherche arrêtée avant la fin du niveau" : "budget épuisé avant la fin du niveau";
                break;
            }
            // An even share of what is left (the refinement keeps a sixth of the budget), up to three
            // shares when the section needs them: a section ends as soon as it has its arrivals.
            const auto reserve = (deadline - start) / 6;
            const auto left = deadline - now > reserve * 2 ? deadline - now - reserve : (deadline - now) / 2;
            const size_t upTo = opt.lastSection > 0 ? std::clamp<size_t>(static_cast<size_t>(opt.lastSection), s + 1, sections) : sections;  // (2.115)
            const auto share = left / static_cast<int64_t>(upTo - s);
            if (opt.onStage) opt.onStage(static_cast<int>(s) + 1, static_cast<int>(sections));
            std::vector<Ranked> ranked;
            if (static_cast<int>(s) < opt.keepSeedSections && s < guide.ends.size() && guide.ends[s] > run.size() && onGuide()) {
                // The seed run's section taken as it is (--keep-seed-sections).
                Ranked k;
                k.a = workers[0]->arrivalOf(std::vector<InputFrame>(guide.frames.begin() + static_cast<std::ptrdiff_t>(run.size()),
                                                                    guide.frames.begin() + static_cast<std::ptrdiff_t>(guide.ends[s])));
                ranked.push_back(std::move(k));
            } else {
                const bool following = onGuide();
                const auto gs = guidesFor(s);
                // 2.113: no run to start from (the first phase): the section may take the rest of the round — the next
                // section cannot be searched before it, and a round cut at three shares started it again from scratch
                // at the next one (SearchOptions::wholeRoundSections).
                const auto until = opt.wholeRoundSections && !guide.finishes() ? deadline : std::min(deadline, now + share * 3);
                std::vector<Arrival> all = searchSection(s, until, normal, gs);
                if (!gs.empty() && !following) {
                    ++out.guidedSections;
                    if (std::any_of(all.begin(), all.end(), [](const Arrival& a) { return a.guide >= 0; })) ++out.guideArrivals;
                }
                ranked = rank(s, std::move(all));
            }
            Decision d;
            d.runSize = run.size();
            d.pad = workers[0]->basePad();
            const Ranked* how = ranked.empty() ? nullptr : &ranked.front();
            float howFinish = how ? how->finish() : 0.0f;
            bool howMeasured = how && how->j.measured;
            for (Ranked& x : ranked) {
                bool seen = false;
                for (const Arrival& o : d.options) seen = seen || o.p.powerSet == x.a.p.powerSet;
                if (!seen && d.options.size() < 3) d.options.push_back(std::move(x.a));
            }
            if (d.options.empty()) {
                // Back to the section before, with its next arrival.
                if (s > s0 && !taken.empty() && backtracks < 3 && taken.back().used + 1 < taken.back().options.size() && Clock::now() < deadline && !sh.stopped()) {
                    ++backtracks;
                    --s;
                    Decision& back = taken.back();
                    ++back.used;
                    run.resize(back.runSize);
                    {
                        std::vector<std::thread> pool;
                        for (auto& w : workers) pool.emplace_back([&w, &run, &back] { w->resetBase(run, back.pad); });
                        for (auto& t : pool) t.join();
                    }
                    adopt(back.options[back.used]);
                    log("Retour à la section " + std::to_string(s + 1) + " : son arrivée suivante (autres pouvoirs)");
                    ++s;
                    continue;
                }
                out.why = "section " + std::to_string(s + 1) + " non terminée dans le budget";
                break;
            }
            taken.push_back(std::move(d));
            const Arrival& winner = taken.back().options.front();
            adopt(winner);
            if (!sameWorlds()) {
                out.why = "les mondes des fils de la recherche divergent (non-déterminisme)";
                stamp();
                return out;
            }
            Ranked shown;
            shown.j.measured = howMeasured;
            shown.j.finish = howFinish;
            sectionLine(s, winner, how ? &shown : nullptr);
            if (opt.onSection) opt.onSection(run);
            if (winner.p.finished) break;
            if (opt.keepOn && !opt.keepOn(s, winner.p.clock)) {
                out.why = "arrêtée après la section " + std::to_string(s + 1);  // (2.115: as its caller asked)
                break;
            }
            ++s;
        }
        // The run found, played again from the load.
        if (out.why.empty() && !run.empty()) {
            const float c = workers[0]->evaluate(run, 0, workers[0]->origin(), 0, static_cast<uint32_t>(run.size()));
            if (c >= 0.0f) offer(run, c, false, 0, 0, "Course entière trouvée", "beam");
            else if (bestClock < 0.0f) out.why = "la course trouvée ne termine pas la catégorie";
        }
    } else {
        // A window round: the seed run's sections before the window kept exactly, the window
        // searched again and again (deeper each pass), the run re-joining the seed run after it.
        const size_t wa = static_cast<size_t>(std::clamp(opt.windowFirst - 1, 0, static_cast<int>(sections) - 1));
        const size_t wb = static_cast<size_t>(std::clamp(std::max(opt.windowLast, opt.windowFirst) - 1, static_cast<int>(wa), static_cast<int>(sections) - 1));
        out.windowFirst = static_cast<int>(wa) + 1;
        out.windowLast = static_cast<int>(wb) + 1;
        kept = guide.sectionStart(wa);
        out.keptFrames = kept;
        run.assign(guide.frames.begin(), guide.frames.begin() + static_cast<std::ptrdiff_t>(kept));
        {
            Pad pad;
            pad.held = run.empty() ? 0 : run.back().held;
            std::vector<std::thread> pool;
            for (auto& w : workers)
                pool.emplace_back([&w, &run, pad] {
                    w->resetBase(run, pad);
                    w->markStart();
                });
            for (auto& t : pool) t.join();
        }
        {
            char line[200];
            std::snprintf(line, sizeof line, "Tour en fenêtre : sections %zu à %zu ; la course de départ gardée avant (%zu pas), suivie après", wa + 1, wb + 1, kept);
            log(line);
        }
        const auto windowEnd = opt.refine ? deadline - (deadline - start) / 6 : deadline;
        armFirst = static_cast<int>(wa);
        armLast = static_cast<int>(wb);
        for (int pass = 0; Clock::now() < windowEnd && !sh.stopped(); ++pass) {
            // The portfolio: this slice to the beam (one pass, at most three slices long) or to another strategy.
            auto passEnd = windowEnd;
            int beamArm = -1;
            if (opt.portfolio) {
                // 2.118 (Wait.h): a round on a wait gives its passes to the beam (the ways through the wait are its leads; the
                // bandit, from what the other strategies gained elsewhere, gave it one pass in ten minutes).
                const int beamId = opt.waitLeads.empty() ? -1 : opt.portfolio->bandit().find(Portfolio::kBeam);
                const int a = beamId >= 0 ? beamId : opt.portfolio->pick(true, bestClock);
                if (a < 0) break;
                if (opt.portfolio->id(a) != Portfolio::kBeam) {
                    armSlice(a, std::min(windowEnd, Clock::now() + std::chrono::milliseconds(static_cast<int64_t>(opt.portfolio->sliceSeconds * 1000.0))), [] {});
                    --pass;
                    continue;
                }
                beamArm = a;
                passEnd = std::min(windowEnd, Clock::now() + std::chrono::milliseconds(static_cast<int64_t>(opt.portfolio->sliceSeconds * 3000.0)));
            }
            const auto passStarted = Clock::now();
            if (pass > 0) {
                std::vector<std::thread> pool;
                for (auto& w : workers) pool.emplace_back([&w] { w->backToStart(); });
                for (auto& t : pool) t.join();
                run.resize(kept);
            }
            const int k = pass % 4;
            const Effort e{opt.beam * (1 + k), 10 + 2 * k, 16, 4 + 2 * k};
            const float before = bestClock;
            std::string end = "interrompue";
            for (size_t s = wa; s < sections; ++s) {
                const auto now = Clock::now();
                if (now >= passEnd || sh.stopped()) break;
                if (opt.onStage) opt.onStage(static_cast<int>(s) + 1, static_cast<int>(sections));
                const size_t left = s <= wb ? wb - s + 1 : sections - s;
                const auto share = (passEnd - now) / static_cast<int64_t>(left);
                const bool following = onGuide();
                const auto gs = guidesFor(s);
                std::vector<Arrival> all = searchSection(s, std::min(passEnd, now + share * 3), e, gs);
                if (!gs.empty() && !following) {
                    ++out.guidedSections;
                    if (std::any_of(all.begin(), all.end(), [](const Arrival& a) { return a.guide >= 0; })) ++out.guideArrivals;
                }
                if (all.empty()) {
                    end = "section " + std::to_string(s + 1) + " sans arrivée";
                    break;
                }
                std::vector<Ranked> ranked = rank(s, std::move(all));
                if (s == wb && opt.onWindowEnd)
                    // (the best ways through the window this pass: measured first, by their finish)
                    for (size_t i = 0; i < ranked.size() && i < 8; ++i) {
                        std::vector<InputFrame> through = run;
                        through.insert(through.end(), ranked[i].a.frames.begin(), ranked[i].a.frames.end());
                        opt.onWindowEnd(through, ranked[i].finish(), ranked[i].j.measured);
                    }
                // After the window, a measured re-join ends the pass (its run was offered).
                if (s >= wb && std::any_of(ranked.begin(), ranked.end(), [](const Ranked& x) { return x.j.measured; })) {
                    end = "raccord après la section " + std::to_string(s + 1);
                    break;
                }
                // The winner: the best finish; on odd passes inside a window of two sections, the
                // earliest arrival (its gain may need the next section searched to show).
                size_t pick = 0;
                if (s < wb && pass % 2 == 1)
                    for (size_t i = 1; i < ranked.size(); ++i)
                        if (ranked[i].a.cost < ranked[pick].a.cost) pick = i;
                const Ranked chosen = ranked[pick];
                adopt(chosen.a);
                if (!sameWorlds()) {
                    out.why = "les mondes des fils de la recherche divergent (non-déterminisme)";
                    stamp();
                    return out;
                }
                sectionLine(s, chosen.a, &chosen);
                if (chosen.a.p.finished) {
                    end = "sortie atteinte";
                    break;
                }
            }
            ++out.passes;
            if (beamArm >= 0) opt.portfolio->record(beamArm, std::chrono::duration<double>(Clock::now() - passStarted).count() * threads, before, bestClock);
            char line[200];
            std::snprintf(line, sizeof line, "Passe %d (faisceau %d, coups %d) : %s ; meilleure course %.3f s%s", pass + 1, e.beam, e.moves, end.c_str(),
                          static_cast<double>(bestClock), bestClock + 1e-6f < before ? " (améliorée)" : "");
            log(line);
        }
    }

    plannerReport();
    arenaReport();
    platformReport();
    routeReport();
    if (bestClock < 0.0f) {
        if (out.why.empty()) out.why = "la course trouvée ne termine pas la catégorie";
        out.explored = sh.explored.load();
        stamp();
        return out;
    }
    out.why.clear();
    std::vector<InputFrame> current = best;
    float currentClock = bestClock;
    out.beforeRefinement = best;
    out.rejoined = bestJoined;
    out.rejoinAt = bestJoinAt;
    out.rejoinSeedAt = bestJoinSeedAt;
    {
        char line[160];
        std::snprintf(line, sizeof line, "Course trouvée : %.3f s ; affinage jusqu'à la fin du budget", static_cast<double>(currentClock));
        log(line);
        if (opt.onBest) opt.onBest(currentClock);
        if (opt.onStage) opt.onStage(0, static_cast<int>(sections));
    }

    // Refinement: a change of input (a press or a release of a key) moved by one or two steps, or
    // a press dropped; kept when the run still finishes the category earlier (or as early with
    // fewer changes of input). The frames of a cinematic stay as they were; in a window round,
    // the frames before the window too.
    const size_t minFrame = std::max<size_t>(1, kept);
    auto refineUntil = deadline;  // (a slice of the portfolio ends sooner)
    // 2.113: a first run just found (no run to start from): refined a little, then the round ends — the next rounds
    // improve it section by section (SearchOptions::firstRefineSeconds).
    if (!windowed && !guide.finishes() && opt.firstRefineSeconds >= 0.0)
        refineUntil = std::min(deadline, Clock::now() + std::chrono::milliseconds(static_cast<int64_t>(opt.firstRefineSeconds * 1000.0)));
    std::mutex mutex;
    int currentChanges = changes(current);
    std::atomic<uint64_t> version{0};
    constexpr size_t kRung = 240;
    auto refine = [&](int wi) {
        Worker& w = *workers[static_cast<size_t>(wi)];
        ArenaWorld& aw = w.world();
        Random rng(opt.seed * 31u + static_cast<uint64_t>(wi) * 977u + 5u);
        std::vector<std::unique_ptr<ArenaWorld::State>> ladder;  // savestates every kRung steps
        std::vector<uint8_t> cinematic;                           // a cinematic plays at that frame
        std::vector<InputFrame> mine;
        uint64_t mineVersion = ~0ull;
        auto rebuild = [&] {
            {
                std::lock_guard<std::mutex> l(mutex);
                mine = current;
                mineVersion = version.load();
            }
            ladder.clear();
            cinematic.assign(mine.size(), 0);
            aw.restore(w.origin());
            for (size_t i = 0; i < mine.size(); ++i) {
                if (i % kRung == 0) {
                    auto s = std::make_unique<ArenaWorld::State>();
                    aw.save(*s);
                    ladder.push_back(std::move(s));
                }
                cinematic[i] = aw.world().cinematic().active() || mine[i].flags != 0 || mine[i].choice != 0;
                aw.step(mine[i]);
            }
        };
        while (!sh.stopped() && Clock::now() < refineUntil) {
            if (mineVersion != version.load()) rebuild();
            if (mine.size() < minFrame + 4) break;
            const size_t i = static_cast<size_t>(rng.rangeInt(static_cast<int>(minFrame), static_cast<int>(mine.size()) - 1));
            const uint32_t changed = (mine[i].held ^ mine[i - 1].held);
            if (!changed) continue;
            uint32_t b = 0;
            for (int pick = rng.rangeInt(0, std::popcount(changed) - 1), k = 0; k < 32; ++k)
                if (((changed >> k) & 1u) && pick-- == 0) {
                    b = 1u << k;
                    break;
                }
            const bool press = (mine[i].held & b) != 0;
            std::vector<InputFrame> edited = mine;
            size_t lo = i, hi = i;
            const int kind = rng.rangeInt(0, 4);
            if (kind < 4) {
                const int shift = kind < 2 ? kind - 2 : kind - 1;  // -2, -1, +1, +2
                if (shift < 0) {
                    lo = i - std::min<size_t>(i, static_cast<size_t>(-shift));
                    for (size_t k = lo; k < i; ++k) edited[k].held = press ? (edited[k].held | b) : (edited[k].held & ~b);
                } else {
                    hi = std::min(mine.size(), i + static_cast<size_t>(shift));
                    for (size_t k = i; k < hi; ++k) edited[k].held = press ? (edited[k].held & ~b) : (edited[k].held | b);
                }
            } else {
                if (!press) continue;
                // The press dropped: the key is not held until its release.
                for (hi = i; hi < mine.size() && (mine[hi].held & b); ++hi) edited[hi].held &= ~b;
            }
            if (lo < minFrame) continue;  // the window round's kept sections stay exactly as they are
            bool frozen = false;
            for (size_t k = lo > 0 ? lo - 1 : 0; k <= std::min(mine.size() - 1, hi); ++k) frozen = frozen || cinematic[k];
            if (frozen) continue;
            repress(edited, lo, hi);
            const size_t rung = std::min(ladder.size() - 1, (lo > 0 ? lo - 1 : 0) / kRung);
            AttemptNote note;
            std::vector<Crossing> crossings;
            const bool noting = static_cast<bool>(opt.onAttempts);
            const float clock = w.evaluate(edited, rung * kRung, *ladder[rung], 0, static_cast<uint32_t>(edited.size()), noting ? &note : nullptr,
                                           noting ? &crossings : nullptr);
            sh.count(wi);
            if (noting) opt.onAttempts(&note, 1, crossings.data(), crossings.size());
            if (clock < 0.0f) continue;
            const int ch = changes(edited);
            std::lock_guard<std::mutex> l(mutex);
            if (version.load() != mineVersion) continue;  // another thread changed the run meanwhile
            if (!(clock + 1e-6f < currentClock || (clock <= currentClock + 1e-6f && ch < currentChanges))) continue;
            // The run ends at the exit: what the edit made useless after it is cut.
            aw.restore(*ladder[rung]);
            size_t end = rung * kRung;
            while (end < edited.size()) {
                aw.step(edited[end++]);
                const WorldState st = aw.world().state();
                if (st == WorldState::Outro || st == WorldState::Completed) break;
            }
            edited.resize(end);
            if (clock + 1e-6f < currentClock) {
                char line[160];
                std::snprintf(line, sizeof line, "  affinage : %.3f s -> %.3f s", static_cast<double>(currentClock), static_cast<double>(clock));
                sh.log(line);
            }
            current = std::move(edited);
            if (clock + 1e-6f < currentClock && opt.onBest) opt.onBest(clock);
            if (clock + 1e-6f < currentClock) out.bestSource = "polish";
            if (clock + 1e-6f < currentClock && opt.onRun) opt.onRun(current, clock, "polish");
            currentClock = clock;
            currentChanges = changes(current);
            version.fetch_add(1);
        }
    };
    if (opt.portfolio && guide.finishes()) {
        // The rest of the round: slices to the strategies other than the beam (the refinement one of them).
        auto refineSlice = [&] {
            {
                std::lock_guard<std::mutex> l(mutex);
                if (bestClock + 1e-6f < currentClock) {
                    current = best;
                    currentClock = bestClock;
                    currentChanges = changes(current);
                    version.fetch_add(1);
                }
            }
            std::vector<std::thread> pool;
            for (int i = 0; i < threads; ++i) pool.emplace_back(refine, i);
            for (auto& t : pool) t.join();
            if (currentClock + 1e-6f < bestClock) offer(current, currentClock, false, 0, 0, "Affinage", "polish");
        };
        while (!sh.stopped() && Clock::now() < deadline) {
            refineUntil = std::min(deadline, Clock::now() + std::chrono::milliseconds(static_cast<int64_t>(opt.portfolio->sliceSeconds * 1000.0)));
            if (opt.director) {
                // The director's plan: one strategy on every core, or several side by side, each on
                // its own cores (its own simulations), each one's runs offered under its own name.
                const Director::Plan plan = opt.director->decide(bestClock, armFirst, armLast);
                if (plan.parts.empty()) break;
                if (plan.exclusive()) {
                    armSlice(plan.parts[0].arm, refineUntil, refineSlice);
                    continue;
                }
                Portfolio& P = *opt.portfolio;
                const float before = bestClock;
                const auto t0 = Clock::now();
                std::vector<float> partBest(plan.parts.size(), before);
                std::mutex partMutex;
                std::vector<std::thread> pool;
                int offset = opt.firstWorker;
                for (size_t k = 0; k < plan.parts.size(); ++k) {
                    const Director::Part part = plan.parts[k];
                    const std::string id = P.id(part.arm);
                    pool.emplace_back([&, k, part, id, offset] {
                        Slice sl;
                        sl.best = best;
                        sl.bestClock = before;
                        sl.keep = kept;
                        sl.firstSection = armFirst;
                        sl.lastSection = armLast;
                        sl.until = refineUntil;
                        sl.threads = part.threads;
                        sl.seed = opt.seed * 131u + static_cast<uint64_t>(slices + 1 + static_cast<int>(k)) * 7919u;
                        sl.pruner = sh.pruner.active() ? &sh.pruner : nullptr;
                        sl.stopped = [&] { return sh.stopped(); };
                        sl.count = [&, part, offset](int64_t n) {
                            sh.explored.fetch_add(n, std::memory_order_relaxed);
                            if (opt.exploredTotal) opt.exploredTotal->fetch_add(n, std::memory_order_relaxed);
                            opt.director->counted(offset, part.threads, n);
                        };
                        sl.log = log;
                        sl.offer = [&, k, id](const std::vector<InputFrame>& r, float c, const std::string& how) {
                            {
                                std::lock_guard<std::mutex> l(partMutex);
                                partBest[k] = std::min(partBest[k], c);
                            }
                            offer(r, c, false, 0, 0, how, id);
                        };
                        sl.onLead = opt.onLead;
                        sl.think = [&](const Thought& t) { opt.director->think(t); };
                        sl.firstWorker = offset;
                        sl.live = [&, offset](int w, const LiveTry& t) { opt.director->live(offset + w, t); };
                        P.runSlice(part.arm, sl, offset);
                    });
                    offset += part.threads;
                }
                for (auto& t : pool) t.join();
                slices += static_cast<int>(plan.parts.size());
                const double secs = std::chrono::duration<double>(Clock::now() - t0).count();
                for (size_t k = 0; k < plan.parts.size(); ++k) {
                    opt.director->done(plan.parts[k], before, partBest[k], secs);
                    if (P.id(plan.parts[k].arm) == Portfolio::kTrajectory && P.trajectory().exhausted()) {
                        P.trajectoryDone(bestClock);
                        opt.director->trajectoriesExhausted(bestClock);
                    }
                }
                char line[240];
                std::string names;
                for (const Director::Part& p : plan.parts) names += (names.empty() ? "" : " + ") + strategyLabel(P.id(p.arm)) + " (" + std::to_string(p.threads) + ")";
                std::snprintf(line, sizeof line, "Tranche côte à côte %s (%.0f s) : meilleure course %.3f s%s", names.c_str(), secs, static_cast<double>(bestClock),
                              bestClock + 1e-6f < before ? " (améliorée)" : "");
                log(line);
                continue;
            }
            const int a = opt.portfolio->pick(false, bestClock);
            if (a < 0) break;
            armSlice(a, refineUntil, refineSlice);
        }
        if (bestClock + 1e-6f < currentClock) current = best, currentClock = bestClock;
        log("Portefeuille : " + opt.portfolio->summary());
    } else if (opt.refine) {
        if (opt.director) opt.director->stage(opt.firstWorker, threads, Portfolio::kRefine, -1);
        std::vector<std::thread> pool;
        for (int i = 0; i < threads; ++i) pool.emplace_back(refine, i);
        for (auto& t : pool) t.join();
    }
    out.routeKept = sh.routeKept.load();
    out.found = true;
    out.inputs = std::move(current);
    out.clock = currentClock;
    out.explored = sh.explored.load();
    stamp();
    return out;
}

// ------------------------------------------------------------------ for the tests

Rejoin rejoinBest(const ContentDatabase& content, const LevelData& level, RunCategory category, const std::vector<InputFrame>& prefix,
                  const std::vector<InputFrame>& best, int section) {
    Rejoin out;
    SearchOptions opt;
    opt.category = category;
    opt.threads = 1;
    Course course(level, content, category);
    Shared sh{content, level, course, opt};
    Worker w(sh, 0);
    const Guide g = w.study(best);
    if (!g.finishes() || section < 0 || static_cast<size_t>(section) >= g.ends.size()) return out;
    Pad pad;
    pad.held = prefix.empty() ? 0 : prefix.back().held;
    w.resetBase(prefix, pad);
    Arrival a;
    a.pad = pad;
    a.p = w.baseProgress();
    a.p.finished = false;
    const JoinResult r = w.rejoin(g, static_cast<size_t>(section), a, g.clock + 5.0f, nullptr, nullptr);
    out.tried = r.tried;
    if (!r.measured) return out;
    out.found = true;
    out.clock = r.finish;
    out.seedAt = r.seedAt;
    out.inputs = prefix;
    const std::vector<InputFrame> tail = seamed(g.frames, r.seedAt, r.played, pad.held);
    out.inputs.insert(out.inputs.end(), tail.begin(), tail.end());
    return out;
}

std::vector<size_t> sectionEndsOf(const ContentDatabase& content, const LevelData& level, RunCategory category, const std::vector<InputFrame>& run) {
    SearchOptions opt;
    opt.category = category;
    Course course(level, content, category);
    Shared sh{content, level, course, opt};
    Worker w(sh, 0);
    return w.study(run).ends;
}

}  // namespace cosmic::tas
