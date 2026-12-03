#pragma once

// What the network of the TAS sees of a state (docs/TAS.md « Le réseau de neurones »): a fixed
// list of numbers read from the world and from the course's measure (Course::measure), cheap
// (a few microseconds: one query of the solids around Nova, the level's enemies, a few moving
// platforms) and deterministic (the same state gives the same numbers). Reading them changes
// nothing of the world: the solids are read through PhysicsWorld::forEachIn (no allocation in the
// world's arena), nothing is stepped.
//
// * Where she is on the way: along the route (Progress::potential), in her section, to the next
//   waypoint and to the exit (along the level's geometry and as offsets), the waypoint, the clock.
// * Her body: speed, on the ground or a wall, dashing, sliding, the ladder or water, the jumps
//   left in the air, her energy and health, where she faces.
// * Her powers: how many, how many ready, each one hashed into one of eight slots (ready or not).
// * The world: milestones, bosses, the enemies the arenas still ask for, an arena fought (its
//   doors locked), a power offer waiting.
// * Twelve rays (every 30°) to the solids around her (one-way platforms for the rays going down).
// * The three nearest enemies (offset, health), how many are near; the two nearest moving
//   platforms (offset, speed: their phase as seen from her).
//
// kFeatureVersion changes when the list changes: the network and the data of another version are
// set aside (never read as this one).

#include <cstdint>
#include <vector>

namespace cosmic {
class GameWorld;
}

namespace cosmic::tas {

class Course;
struct Progress;

inline constexpr int kFeatureVersion = 1;
inline constexpr int kFeatureCount = 76;

class ValueFeatures {
public:
    static constexpr int kRays = 12;
    static constexpr float kRayLength = 240.0f;
    static constexpr int kEnemies = 3;
    static constexpr float kEnemyRadius = 480.0f;
    static constexpr int kPlatforms = 2;
    static constexpr float kPlatformRadius = 480.0f;

    /// `reference`: a world of the level just loaded (its moving platforms: their colliders' ids,
    /// the same in every world of the level).
    ValueFeatures(const Course& course, const GameWorld& reference);
    const Course& course() const { return course_; }
    /// The kFeatureCount numbers of `w` now (`p`: its measure, Course::measure) into `out`.
    /// Returns how many it wrote (kFeatureCount).
    int extract(const GameWorld& w, const Progress& p, float* out) const;

private:
    const Course& course_;
    std::vector<uint32_t> platforms_;  // the colliders of the moving platforms
    std::vector<float> sectionStart_, sectionEnd_;  // per section: the route's length at its start, at its end
};

}  // namespace cosmic::tas
