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

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "game/player/PlayerConfig.h"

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

/// 2.111 (docs/TAS.md « Le plancher »): a lower bound of the time to the FINISH. From a state of section
/// `s`: the time bound above to the section's end, plus, for every section after it, its FLOOR (« plancher »;
/// « temps théorique » before 2.111.1) — the least time a run of the search can take over it:
///
/// * moving (2.111.1): from its start checkpoint to its end one, the horizontal gap covered with the KIT of
///   that section — only the powers Nova can have there (the level's start powers, its events', its tablets
///   placed along the route up to that section's end) — at her fastest sustained speed (running, the slide
///   chained: Player::stepMovement, PlayerConfig; a glide), plus what each power adds at most per use (a dash:
///   its speed over that one for its duration; a teleport its distance; a grapple its pull; a recoil, a
///   knockback: what is left of them as they fade), each use limited by its cooldown and by her energy (her
///   maximum, its regeneration, the shards and orbs of the section; none with a tablet or enemies there: they
///   refill it), plus the carry of the moving platforms of the section's span. Speeds exact (+1 %); the
///   25 % margin only where something unknown moves her (a behavior, a belt; the best run faster than the
///   model there): those sections keep the 2.111 bound. And the level's distance between them
///   (LevelNavigator, ×0.7) over the fastest speed in any direction (margin kept: falls, launches);
/// * mandatory waits: an arena of the route (a combat zone the best run fights in that section: its
///   doors stay closed until its last wave falls) waits 0.9 s between two of its waves; a state in an
///   arena being fought waits what is left of them.
///
/// Not counted: periodic elements (a moving platform's cycle: that a route MUST wait for one is not provable
/// from the level's navigation model), the enemies (a fight's length, a boss's phases). A state that carries a
/// power its section's kit did not count is judged with the 2.111 bound (every power of the level, +25 %).
/// Admissible for the runs of the search, which go through the route's checkpoints in their order (its
/// sections); checked on the best runs frame by frame (tests/test_tas_rendezvous.cpp).
class FinishBound {
public:
    FinishBound(const Course& course, const GameWorld& w, const ContentDatabase* content = nullptr);
    /// The fastest the best run went (as TimeBound::observe).
    void observe(float maxSpeedX, float maxSpeed);
    /// The world of a run of the route at a frame of its section `s` (0-based): the arenas started by
    /// then are the route's arenas of that section (called at the frames of the best run, in order); a power
    /// it carries earlier than its kit says, or a speed the kit cannot give, corrects the kits.
    void noteRoute(const GameWorld& w, size_t s);
    /// The floor of section `s` (s), its mandatory waits, the sum over the level.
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

    /// 2.111.1: what moves Nova horizontally in a section (its floor's model).
    struct Kit {
        float vBase = 0.0f;   // px/s she can keep: running, the slide chained, a glide (+1 %)
        float vxInst = 0.0f;  // the fastest |vel.x| the model allows (a faster best run: an unknown mechanism)
        float vAny = 0.0f;    // px/s in any direction (the level's distance; margin included)
        float carry = 0.0f;   // the fastest horizontal carry of a moving platform of its span
        std::vector<Vec2> rides;  // its linear platforms: (px carried forward per cycle, the cycle in s)
        bool carryFree = false;   // ... one whose ride has no end (an orbit, a bubble): `carry` all along
        /// What a use adds over vBase at most (px; a teleport: its distance), one per `every` s, its energy.
        struct Use {
            std::string what;
            float gain = 0.0f, every = 1.0f, cost = 0.0f;
        };
        std::vector<Use> uses;
        float start = 0.0f;       // px a state may carry into it over vBase (a dash under way, a kick fading)
        bool freeEnergy = false;  // a tablet or enemies in its span: her energy refilled (no limit counted)
        float energy = 0.0f;      // her maximum and the shards' and orbs' of its span
        float regen = 0.0f;       // per s
        bool loose = false;       // something unknown moves her there: the 2.111 speeds
        bool noBound = false;     // a power that brings her back to an earlier place
        std::vector<std::string> powers;  // its kit (the tests, the log)
        uint64_t mask = 0;                // ... as bits of powerBits_
        /// Px covered at most in `t` s from `start0` px of excess.
        float reach(float t, float start0) const;
        /// The least time to cover `gap` px horizontally (bisection on reach; never above the truth).
        float cover(float gap, float start0) const;
    };
    const Kit& kit(size_t s) const { return kits_[std::min(s, kits_.size() - 1)]; }
    /// The 2.111 floor of section `s` (the level's whole kit, +25 %): for a state carrying a power its kit lacks.
    float looseSection(size_t s) const;
    /// The 2.111 floors everywhere (--floor-2111: the A/B).
    void useLoose() {
        loose_ = true;
        computeMoves();
    }

    static constexpr float kWaveDelay = 0.9f;  // CombatZoneEntity: the pause between two waves
    static constexpr float kExact = 1.01f;     // on the speeds known exactly (the definitions)

private:
    void computeMoves();
    void buildKits();
    /// Through section `s`'s route arenas from [fromL, fromR] to its end: the horizontal gaps and their waves'
    /// waits (what is left of them in `w`; none: all of them); 0 without an arena left. `loose`: the 2.111 speeds.
    float arenaPath(size_t s, float fromL, float fromR, const GameWorld* w, bool loose) const;
    /// The time to cover `gap` px at `v` px/s at most, a teleport's reach and cooldown counted (2.111: the level's kit).
    float cover(float gap, float v) const;
    /// Section `s`'s horizontal gap of `gap` px: its kit's (`loose`: the 2.111 speeds).
    float coverIn(size_t s, float gap, float start0, bool loose) const;
    /// From the world now to the waypoint `wp` (of section `s`): its kit with the powers she carries (the 2.111
    /// one when she carries one it lacks).
    float legTo(const GameWorld& w, size_t s, int wp) const;
    /// The powers `w`'s Nova carries, as bits of powerBits_ (an unknown one: all bits).
    uint64_t carried(const GameWorld& w) const;
    struct Box {
        float left = 0.0f, right = 0.0f;
    };
    /// Waypoint `k`'s box for the floors: a checkpoint's widened by kPassPad (it also counts as passed a little
    /// past it, nearer to the next waypoint: Course::measure).
    Box floorBox(int k) const;
    static constexpr float kPassPad = 48.0f;
    const Course& course_;
    const ContentDatabase* content_ = nullptr;
    PlayerConfig cfg_;  // (copied: the world it came from lives in an arena)
    TimeBound near_;
    float vx_ = 0.0f, vAny_ = 0.0f;   // the level's fastest (margin included): the 2.111 bound
    float reach_ = 0.0f, tpCooldown_ = 1.0e9f;  // a teleport's distance and cooldown (0: none)
    bool recall_ = false;             // a power that brings her back to an earlier place: no bound
    float seenX_ = 0.0f, seen_ = 0.0f;
    std::vector<Box> boxes_;          // per waypoint: the x extent where her feet touch it
    std::vector<Vec2> startFeet_;  // per section: where it starts (the level's start, then each section's end)
    std::vector<float> moveLb_;    // per section: the moving part (its kit)
    std::vector<float> looseLb_;   // per section: the moving part, 2.111 (the level's kit, +25 %)
    std::vector<float> sectionLb_, looseSectionLb_;  // per section: its floor, its 2.111 one (its arenas included)
    std::vector<float> waits_;     // per section: the route's arenas
    // 2.111.1: the kits. Each power the level may give, from the first section a run can have it in.
    struct Source {
        std::string power;
        size_t from = 0;
    };
    std::vector<Source> sources_;
    std::vector<std::pair<std::string, int>> powerBits_;  // power id -> its bit in Kit::mask (64 at most)
    std::vector<Kit> kits_;
    std::vector<float> seenInX_;   // per section: the fastest |vel.x| the best run had there
    std::vector<char> forcedLoose_;  // per section: a faster best run (noteRoute)
    bool loose_ = false;             // useLoose()
    float aMin_ = 380.0f;            // px/s²: the slowest a speed over her sustained one fades (a slide, the air)
    /// What of the level moves her or refills her energy (read once: the world is not kept).
    struct Thing {
        enum class Kind { Tablet, Platform, Energy, Enemy, Pusher };
        Kind kind = Kind::Platform;
        float left = 0.0f, right = 0.0f;  // its x extent (a platform: its whole course)
        float speed = 0.0f;               // a platform: its horizontal carry (px/s)
        float ride = 0.0f, cycle = 0.0f;  // ... px carried forward per cycle, the cycle (s); cycle 0: no end
        float amount = 0.0f;              // energy
    };
    std::vector<Thing> things_;
    std::vector<std::string> unknownMovers_;  // the behaviors of the level's powers the floor does not know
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

/// 2.111: the floor of each section (FinishBound::section; « temps théorique » before 2.111.1) for `best` (studied, it finishes): its
/// route's arenas noted as it fights them, played again in `sim`.
std::vector<float> theoreticalTimes(Sim& sim, const RunStudy& best, const ContentDatabase* content, bool floor2111 = false);

}  // namespace cosmic::tas
