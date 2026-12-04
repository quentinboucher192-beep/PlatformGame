#pragma once

// What a run of a category has to do in a level, and how far a state of the world is on the way
// (docs/TAS.md « La recherche »): the same for every level — nothing here knows a level.
//
// * The waypoints: the checkpoints of the level in the order of its route (LevelAnalyzer), then
//   the exit; for 100 %, every shard and relic too, each in the section of the route it is
//   nearest to, the order within a section searched (nearest neighbour, then 2-opt on the
//   distances of the level's own geometry).
// * The potential of a state: the distance along the waypoints already passed, minus the
//   distance (LevelNavigator, the level's geometry) from Nova's feet to the next one.
// * What the world did on the way, read generically: doors and levers opened, receptors lit,
//   arenas cleared, enemies beaten, power gates broken, powers carried, bosses wounded.

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "game/levels/LevelAnalyzer.h"
#include "game/online/OnlineTypes.h"

namespace cosmic {
class ContentDatabase;
class GameWorld;
class LevelEntity;
class CombatZoneEntity;
class Enemy;
class EnemySpawnEntity;
struct LevelData;
}  // namespace cosmic

namespace cosmic::tas {

struct Waypoint {
    enum class Kind { Checkpoint, Collectible, Exit };
    Kind kind = Kind::Checkpoint;
    std::string objectId;
    Vec2 feet;
    LevelNavigator::Field field;
    float fromPrev = 0.0f;    // geodesic distance from the previous waypoint (the start for the first)
    float cumulative = 0.0f;  // sum of fromPrev up to this one
};

/// How far a state is (computed after every move of the search).
struct Progress {
    int waypoint = 0;         // the next waypoint to reach
    float potential = 0.0f;   // px along the waypoints
    int milestones = 0;       // passages opened, arenas cleared, enemies beaten, gates broken...
    int powers = 0;
    uint64_t powerSet = 0;    // which powers, in which slots (the answers to an offer differ)
    float wounds = 0.0f;      // the health taken from the enemies of the arenas fighting (not the bosses)
    float bosses = 0.0f;      // bosses' phases and wounds
    int kills = 0;
    int health = 0;
    int deaths = 0;
    int damage = 0;
    int collectibles = 0;
    bool finished = false;    // the exit reached (the clock stopped)
    bool rejected = false;    // the category is broken (a death, a blow)
    bool offer = false;       // a power offer waits for its answer
    bool fighting = false;    // in an arena being fought (its doors closed until it is cleared)
    int enemiesLeft = 0;      // the enemies still to beat in the arenas being fought
    float clock = 0.0f;       // the level's clock (s)
    Vec2 feet;                // where Nova is (the log)
    Vec2 vel;                 // 2.111: her velocity, her energy (the exit state of an arrival: Search.cpp rank)
    float energy = 0.0f;
    int state = 0;            // PlayerState (the log)
    float score = 0.0f;
    uint64_t cell = 0;        // where it is, for the diversity of the beam
    float value = -1.0f;      // the network's expected seconds to the finish (tools/tas/ValueGuide.h, --value); negative: none
};

/// 2.106 (docs/TAS.md « Priorités dans une arène »): an enemy given a priority by an advice of the
/// administrator, by its spawn object (« o219 »). Its weight in the measure of a state (Course::measure):
/// First (« tue X en premier »: its kill and its wounds weigh four times, the beam goes for it before the
/// others of its wave), Faster (« tue X plus vite »: two and a half times), Spare (« ne tue pas X »: in an
/// arena it must fall, so last — a quarter —; outside one, its wounds cost), Avoid (« évite X »: Nova keeps
/// away from it; in an arena, last). Nothing of the simulation: only how the search ranks its states.
struct TargetPriority {
    enum class Goal { First, Faster, Spare, Avoid };
    std::string objectId;
    Goal goal = Goal::First;
    /// Its weight among the enemies of its arena (1: as the others).
    float weight() const;
    static constexpr float kAvoidRadius = 120.0f;  // px between Nova and it that cost (Avoid)
};

class Course {
public:
    Course(const LevelData& level, const ContentDatabase& content, RunCategory category);

    RunCategory category() const { return category_; }
    const std::vector<Waypoint>& waypoints() const { return waypoints_; }
    /// Index of the waypoint that ends the section `s` (its checkpoint, the exit for the last).
    const std::vector<int>& sectionEnds() const { return sectionEnds_; }
    int totalCollectibles() const { return totalCollectibles_; }
    /// 2.106: the enemies an advice gives a priority (set before the course is bound to a world; none: every
    /// enemy of an arena weighs the same, the search as before).
    void setTargets(std::vector<TargetPriority> t) { targets_ = std::move(t); }
    /// 2.113: a boss's wounds counted by its phase (each phase worth 1 from its threshold to the next one), instead of
    /// its health over the whole fight (a phase of an eight-phase boss was worth 400 points, one wound of it half a
    /// point: less than a step, far less than a heart, so the beam dodged and never fought). Process-wide (the A/B:
    /// --boss-hp turns it off).
    static inline std::atomic<bool> bossByPhase{true};
    /// A boss's progress: its phase, and how far its health has gone from that phase's threshold to the next one
    /// (`thresholds`: each phase's, the first one first).
    static float bossProgress(const Enemy& e);
    static float bossProgress(int phase, float hpRatio, const float* thresholds, size_t phases);
    const std::vector<TargetPriority>& targets() const { return targets_; }
    float length() const { return waypoints_.empty() ? 0.0f : waypoints_.back().cumulative; }
    /// The distance of the level's geometry from `feet` to the waypoint `wp` (checks, the log).
    float distanceTo(int wp, Vec2 feet) const { return nav_->distance(waypoints_[static_cast<size_t>(wp)].field, feet); }

    /// The objects of one world the progress reads (resolved once per world: entities keep their
    /// address in a world, and so in all its savestates).
    struct Bound {
        std::vector<const LevelEntity*> waypointEntity;  // per waypoint (nullptr for the exit)
        std::vector<LevelEntity*> kept;                   // doors, levers, receptors, triggers, arenas, enemy spawns
        /// 2.106: the targets of the advice (targets()) found in this world: their spawn, the arena that lists
        /// them (none: an enemy outside the arenas), their weight and goal.
        struct Target {
            std::string id;
            const EnemySpawnEntity* spawn = nullptr;
            const CombatZoneEntity* zone = nullptr;
            float weight = 1.0f;
            TargetPriority::Goal goal = TargetPriority::Goal::First;
        };
        std::vector<Target> targets;
    };
    Bound bind(GameWorld& w) const;
    /// The progress of `w` now, from the waypoint reached before (`fromWaypoint`).
    Progress measure(GameWorld& w, const Bound& b, int fromWaypoint) const;

private:
    RunCategory category_;
    std::unique_ptr<LevelNavigator> nav_;
    std::vector<Waypoint> waypoints_;
    std::vector<int> sectionEnds_;
    int totalCollectibles_ = 0;
    std::vector<TargetPriority> targets_;
};

}  // namespace cosmic::tas
