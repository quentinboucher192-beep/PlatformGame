#pragma once

// 2.112 (simulation 22, kZoneClockSimulation): the zones of a level and their clocks (docs/online/REPLAY_FORMAT.md).
//
// A zone is the part of a level between two consecutive checkpoints along its route: zone 0 from the start
// to the first checkpoint, the last one from the last checkpoint to the exit. What runs on its own time
// (the enemies, the moving / orbiting platforms and the bubbles, the crumbling platforms, the lasers, the
// damage and slow zones, the updrafts, the pickups that bob: LevelZones::zoned) belongs to the zone of the
// place the level gives it, and stands still, as the level placed it, until its zone wakes: when a player
// comes within kWakeHalfWidth × kWakeHalfHeight of the zone's checkpoint or of one of its elements (about
// one screen ahead of anything that can be seen: nothing is ever seen frozen). From then on each of them
// runs on its own clock (the time since its zone woke): a zone plays the same however soon or late the
// players reach it, whether its checkpoint is touched or jumped over. A zone woken stays woken (a fall, a
// respawn change nothing). The camera is never part of it: only the players' places are.
//
// The route: the start, the checkpoints (the optional ones aside) in the order of their projection on the
// line from the start to the exit, then the exit; the zone of a place is the leg of that polyline nearest
// to it (computed once at the load with sums, products and comparisons only: the same on every platform).
// A level without checkpoint is one zone, awake from the start (as before).

#include <string>
#include <vector>

#include "engine/core/Math.h"

namespace cosmic {

struct LevelData;
struct LevelObject;

struct LevelZones {
    /// What wakes a zone: a player whose centre is within these distances of one of its anchors (its
    /// checkpoint, the places of its elements). The widest view of the camera is 1143 × 643 px (480 × 270 at
    /// its smallest zoom of 0.42): half of it plus one ordinary screen (480 × 270) on every side.
    static constexpr float kWakeHalfWidth = 1056.0f;
    static constexpr float kWakeHalfHeight = 608.0f;

    struct Zone {
        std::vector<Rect> anchors;  // its checkpoint and the places of its elements (their whole reach)
        bool awake = false;
        float wokeAt = 0.0f;  // the simulation's time (GameWorld::time) at which it woke
    };
    std::vector<Vec2> route;  // start, checkpoints in order, exit (feet)
    std::vector<Zone> zones;

    /// The zones of `level` (zone 0 awake: the start).
    void build(const LevelData& level);
    void clear() {
        route.clear();
        zones.clear();
    }
    int count() const { return static_cast<int>(zones.size()); }
    /// The zone of a place (the leg of the route nearest to it); -1 without zones.
    int zoneOf(Vec2 p) const;
    /// Horlogerie (simulation 23): whether the type is one of the clockwork mechanisms (each one zoned).
    static bool clockwork(const std::string& type);
    /// Whether a level object of this type runs on its own time (it waits for its zone).
    static bool zoned(const std::string& type);
    /// The area an object may cover by itself (a platform's whole route, an enemy's patrol): what wakes its zone.
    static Rect reach(const LevelObject& o);
    /// 2.187 (simulation 35): the stops of a moving platform's route, from its place: (0, 0), (dx, dy), then the
    /// points of `path` (« x,y; x,y », px from its place, at most 16). The entity and the zones read them alike.
    static std::vector<Vec2> routePoints(const LevelObject& o);
    /// The editor (2.187): moves the stop `k` of that route to `d`: dx / dy for the first, else its point of `path`.
    static void setRouteStop(LevelObject& o, int k, Vec2 d);
    void addAnchor(int zone, const Rect& r) {
        if (zone >= 0 && zone < count()) zones[static_cast<size_t>(zone)].anchors.push_back(r);
    }
    bool awake(int zone) const { return zone < 0 || zone >= count() || zones[static_cast<size_t>(zone)].awake; }
    /// Wakes zone `zone` at `now` (nothing if it is awake).
    void wake(int zone, float now);
    /// Wakes every zone an anchor of which is within the wake distances of `centre`; true if one woke.
    bool wakeNear(Vec2 centre, float now);
    /// Every zone awake (the last one woke): nothing waits any more.
    bool allAwake() const { return asleep_ == 0; }

private:
    int asleep_ = 0;
};

}  // namespace cosmic
