#pragma once

// Branch-and-bound of the search (docs/TAS.md « Séparation et évaluation »): a state whose clock
// plus a LOWER BOUND of the time still needed to reach the next checkpoint cannot beat the best
// known split there is dropped. The bound must stay admissible (never more than the truth):
//
// * horizontally: the gap to the checkpoint's box (or the exit's), minus what a teleport carried
//   can jump at once, over the fastest horizontal speed of the current kit — running, sliding,
//   a wall jump, a knockback, every speed of each power carried (dash, impulse, grapple...), her
//   speed now and the fastest the best run ever went, all with a margin of 25 %;
// * along the route: the distance of the level's geometry (LevelNavigator's field) to the region
//   where the checkpoint counts as passed, scaled down (the model's grid and its reach are coarse),
//   over the fastest speed in any direction (falls and jumps included);
// * a tighter bound from elsewhere (the planner, tools/tas/Planner.*) through `extra`: the larger
//   of two admissible bounds is admissible.

#include <functional>
#include <string>
#include <vector>

#include "engine/core/Math.h"

namespace cosmic {
class ContentDatabase;
class GameWorld;
class LevelEntity;
}

namespace cosmic::tas {

class Course;
class Sim;
struct RunStudy;

class TimeBound {
public:
    TimeBound(const Course& course, const GameWorld& w);
    /// The fastest the best run went (it raises the speeds the bound allows: launchers, winds...).
    void observe(float maxSpeedX, float maxSpeed);
    /// Seconds at least from the world now to the waypoint `wp` (a checkpoint, the exit).
    float toWaypoint(const GameWorld& w, int wp) const;
    /// A tighter admissible bound from elsewhere (seconds; the larger one is used). Generic hook.
    std::function<float(const GameWorld&, int wp)> extra;

    static constexpr float kMargin = 1.25f;   // on every speed
    static constexpr float kFieldScale = 0.7f;  // on the field's distances

private:
    const Course& course_;
    struct Box {
        bool known = false;
        float left = 0.0f, right = 0.0f;
    };
    std::vector<Box> boxes_;  // per waypoint: the x extent where it counts as reached
    float seenX_ = 0.0f, seen_ = 0.0f;
};

/// 2.111 (docs/TAS.md « Le temps théorique »): a lower bound of the time to the FINISH. From a state of
/// section `s`: the time bound above to the section's end (the kit now), plus, for every section after
/// it, its THEORETICAL time — the least time a run of the search can take over it:
///
/// * moving: from its start checkpoint to its end one, the horizontal gap over the fastest horizontal
///   speed the level allows, and the level's distance between them (LevelNavigator, ×0.7) over the
///   fastest speed in any direction; every power the level may give counted as held (its speeds and
///   reaches, as the planner's caps), the launches of its bounce pads, its moving platforms, the fastest
///   the best run went, all with the 25 % margin;
/// * mandatory waits: an arena of the route (a combat zone the best run fights in that section: its
///   doors stay closed until its last wave falls) waits 0.9 s between two of its waves; a state in an
///   arena being fought waits what is left of them.
///
/// Periodic elements (a moving platform's cycle) are not counted: that a route MUST wait for one is not
/// provable from the level's navigation model (it does not know which platform is the only way).
/// Admissible for the runs of the search, which go through the route's checkpoints in their order (its
/// sections); checked on the best runs frame by frame (tests/test_tas_portfolio.cpp).
class FinishBound {
public:
    FinishBound(const Course& course, const GameWorld& w, const ContentDatabase* content = nullptr);
    /// The fastest the best run went (as TimeBound::observe).
    void observe(float maxSpeedX, float maxSpeed);
    /// The world of a run of the route at a frame of its section `s` (0-based): the arenas started by
    /// then are the route's arenas of that section (called at the frames of the best run, in order).
    void noteRoute(const GameWorld& w, size_t s);
    /// The theoretical time of section `s` (s), its mandatory waits, the sum over the level.
    float section(size_t s) const;
    float waits(size_t s) const { return s < waits_.size() ? waits_[s] : 0.0f; }
    float total() const;
    size_t sections() const { return moveLb_.size(); }
    /// At least this long (s) from the world now (in section `s`, toward its end waypoint `wp`) to the finish.
    float toFinish(const GameWorld& w, size_t s, int wp) const;
    /// ... to the end of section `s` (its time bound and what is left of its arenas' waits).
    float toSectionEnd(const GameWorld& w, size_t s, int wp) const;
    const TimeBound& near() const { return near_; }
    TimeBound& near() { return near_; }

    static constexpr float kWaveDelay = 0.9f;  // CombatZoneEntity: the pause between two waves

private:
    void computeMoves();
    /// Through section `s`'s route arenas from [fromL, fromR] to its end: the horizontal gaps and their waves'
    /// waits (what is left of them in `w`; none: all of them); 0 without an arena left.
    float arenaPath(size_t s, float fromL, float fromR, const GameWorld* w) const;
    /// The time to cover `gap` px at `v` px/s at most, a teleport's reach and cooldown counted.
    float cover(float gap, float v) const;
    /// From the world now to the waypoint `wp`, with the level's kit (every power it may give).
    float legTo(const GameWorld& w, int wp) const;
    struct Box {
        float left = 0.0f, right = 0.0f;
    };
    const Course& course_;
    TimeBound near_;
    float vx_ = 0.0f, vAny_ = 0.0f;   // the level's fastest (margin included)
    float reach_ = 0.0f, tpCooldown_ = 1.0e9f;  // a teleport's distance and cooldown (0: none)
    bool recall_ = false;             // a power that brings her back to an earlier place: no bound
    float seenX_ = 0.0f, seen_ = 0.0f;
    std::vector<Box> boxes_;          // per waypoint: the x extent where her feet touch it
    std::vector<Vec2> startFeet_;  // per section: where it starts (the level's start, then each section's end)
    std::vector<float> moveLb_;    // per section: the moving part
    std::vector<float> waits_;     // per section: the route's arenas
    struct RouteArena {
        std::string id;  // its object (an entity's index changes as the world removes some)
        size_t section = 0;
        int waves = 0;
        float left = 0.0f, right = 0.0f;  // its box's x extent
    };
    std::vector<RouteArena> arenas_;
    std::vector<std::string> zoneIds_;  // every combat zone of the level (its object)
};

/// What may be pruned (docs/TAS.md « Séparation et évaluation »). Two rules:
///
/// * the split (before 2.111, the only one): a state of section `s` is dropped when clock + bound >
///   limit(s), limit(s) = the best run's split there, later by as much as the section started later than
///   the best run's (a run already behind is not condemned), plus `slack`;
/// * 2.111, the finish: dropped when clock + FinishBound::toFinish > the best run's time + `slack` —
///   admissible: never a state that could still finish faster.
///
/// `rule`: Split (before 2.111, --split-bound), Finish (the finish alone), or Hybrid (the default since
/// 2.111): the finish always, the split only where it stays safe — a state whose section started no
/// earlier than the best run's. A state that carries a lead (an arena cleared sooner, an earlier
/// arrival) may lose it at the next split and still finish sooner (its exit state is another one): the
/// finish rule alone judges it.
struct Pruner {
    enum class Rule { Split, Finish, Hybrid };
    enum Why { kKept = 0, kSplit = 1, kFinish = 2 };
    const TimeBound* bound = nullptr;
    const FinishBound* finish = nullptr;
    Rule rule = Rule::Split;
    std::vector<float> split;       // per section: the best run's clock at its end (negative: none)
    std::vector<float> startSplit;  // per section: the best run's clock at its start
    float bestFinish = -1.0f;       // the best run's time (negative: none)
    float slack = 0.0f;
    bool active() const { return bound != nullptr && !split.empty(); }
    /// The clock limit of section `s` for a search that started it at `startClock`.
    float limit(size_t s, float startClock) const;
    /// True: the state now (in section `s`, toward waypoint `wp`) cannot beat the limit.
    bool prune(const GameWorld& w, size_t s, int wp, float clock, float startClock) const { return why(w, s, wp, clock, startClock) != kKept; }
    /// Which rule drops it (kKept: none).
    Why why(const GameWorld& w, size_t s, int wp, float clock, float startClock) const;
    static Pruner from(const TimeBound& b, const RunStudy& best, float slack);
};

/// 2.111: the theoretical time of each section (FinishBound::section) for `best` (studied, it finishes): its
/// route's arenas noted as it fights them, played again in `sim`.
std::vector<float> theoreticalTimes(Sim& sim, const RunStudy& best, const ContentDatabase* content);

}  // namespace cosmic::tas
