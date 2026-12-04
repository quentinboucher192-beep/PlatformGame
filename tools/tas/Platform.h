#pragma once

// 2.120 (docs/TAS.md « Les plateformes et l'horloge des zones »): the moving platforms — and the other cycles of a zone:
// lasers — run on their ZONE'S clock (simulation 22, game/gameplay/LevelZones.h): they stand as placed until a player
// comes within 1 056 × 608 px of the zone's checkpoint or of one of its elements, then move from that wake on. Where a
// platform is when Nova gets to it depends on how long she took from that wake, not on the level's clock: an earlier
// arrival (an improvement of the way before) meets the platforms at another moment of their cycles, and the rest of the
// best run, played on from there, misses them or falls.
//
// * studyPlatforms: where a run spends its time among the platforms of each zone — the passage (Nova's feet in the
//   zone's platform sweeps), the time it stands waiting there, the time it spends below what it had reached (fallen,
//   climbing back), riding; each boarding with the zone's clock then and the platform's phase in its cycle.
// * clockJoins: at each checkpoint, an earlier run's arrival followed by a later run's rest (the raccord of the
//   assembly): whether it finishes sooner, and when not, what differs — Nova's state, the zones' clocks — and whether
//   a pause that puts the zone's cycles back in phase (modulo each element's period) makes it finish sooner.
// * BoardingPlanner: from a state of the search near a zone's platforms — the beam's best one standing on the ground, not
//   one already over the gap — plans through them (the planner's light copy of Nova, the copy focused on the platforms
//   where their zone's clock puts them; once as the planner of the search plans, once with bodies standing still kept in
//   its beam: waiting for a platform), played in the real world, offered to the beam as leads (source « platform »); and in
//   a training, from the best run's state before a passage where it loses time (main.cpp, planPlatforms).
//
// Measured first (docs/TAS.md): the time lost at the platforms is lost mostly by the search itself, when an improvement
// before them changes their phase (2.118's candidates of the wait: 7 s fallen and climbing back in section 3 of
// sylvanox_01), far more than in the best runs (1 to 2 s); a pause that puts a raccord's zone back in phase (modulo each
// cycle's period) saved 1 raccord of 30.
//
// Deterministic, generic (nothing here knows a level). Tool code only: nothing of the simulation changes.

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "game/gameplay/InputFrame.h"
#include "game/online/OnlineTypes.h"
#include "game/tas/ArenaWorld.h"
#include "tools/tas/Planner.h"

namespace cosmic {
class GameWorld;
class ContentDatabase;
}  // namespace cosmic

namespace cosmic::tas {

class Sim;
class Course;

/// A cycle of a zone: a moving platform on its route (not one that waits for a rider) or a laser.
struct ZoneCycle {
    enum class Kind : uint8_t { Platform, Laser };
    Kind kind = Kind::Platform;
    std::string id;
    int zone = -1;          // its zone (LevelZones), -1: none
    float period = 0.0f;    // s (there and back with its waits; on + off)
    int periodFrames = 0;   // the same in frames (rounded)
    Rect sweep;             // everywhere it can be
    uint32_t collider = 0;  // a platform's collider
};
/// The cycles of `w`'s level (its entities, their zones).
std::vector<ZoneCycle> zoneCycles(const GameWorld& w);
/// Each zone's clock: the frames since it woke (-1: asleep).
std::vector<int> zoneSteps(const GameWorld& w);

/// A run through the platforms of a zone (studyPlatforms).
struct PlatformPassage {
    int zone = -1;
    int section = 0;          // 0-based (where the passage begins)
    size_t from = 0, to = 0;  // frames from the load: Nova's feet first and last in the zone's platform area
    float clockFrom = 0.0f, clockTo = 0.0f;
    float seconds = 0.0f;
    float waiting = 0.0f;  // s standing still on solid ground in it
    float fallen = 0.0f;   // s with her progress below the furthest she had reached in it (by kFallPx: fell, climbs back)
    float riding = 0.0f;   // s on one of its platforms
    float stalled = 0.0f;  // s in stretches of kStall s or more where the furthest progress gains less than kStallPx (waiting
                           // anywhere, on a platform too; a fall and the climb back)
    float wokeAt = -1.0f;  // the clock when the zone woke (negative: before the clock ran)
    size_t wokeFrame = 0;
    struct Boarding {
        std::string id;
        size_t frame = 0;
        float clock = 0.0f;
        int zoneStep = 0;     // the zone's clock then (frames since its wake)
        float phase = 0.0f;   // ... modulo the platform's period (0..1)
        float stood = 0.0f;   // s standing still just before (waiting for it)
    };
    std::vector<Boarding> boardings;
    float lost() const { return std::max(stalled, waiting + fallen); }
    static constexpr float kFallPx = 48.0f;
    static constexpr float kStall = 0.5f, kStallPx = 24.0f;
};

struct PlatformStudy {
    std::vector<ZoneCycle> cycles;
    std::vector<PlatformPassage> passages;  // in the order of the run
    float clock = -1.0f;                    // the run's time (negative: it does not finish)
    float lost() const {
        float s = 0.0f;
        for (const PlatformPassage& p : passages) s += p.lost();
        return s;
    }
};
/// The platform passages of `run` (played from the load).
PlatformStudy studyPlatforms(Sim& sim, const std::vector<InputFrame>& run);
/// One line for the log (French, like the tool's log).
std::string describePassage(const PlatformPassage& p);

/// An earlier run's arrival at a checkpoint followed by a later run's rest (clockJoins).
struct ClockJoin {
    size_t section = 0;  // 0-based: the boundary is its end
    size_t prefix = 0, suffix = 0;  // the runs (indices in the list)
    float lead = 0.0f;              // s: the suffix run's split minus the prefix run's there
    float novaPx = 0.0f, novaSpeed = 0.0f, energy = 0.0f;  // Nova's state: the prefix's end against the suffix run's there
    int health = 0;
    /// Per zone from the boundary's on: the suffix run's clock minus the prefix's (frames; > 0: the prefix's zone woke later
    /// for its arrival — younger). kAsleep: woken in one and not in the other.
    std::vector<int> delta;
    int zoneFrom = 0;  // the zone of delta[0] (the one the boundary's checkpoint opens)
    static constexpr int kAsleep = 1 << 30;
    bool clockDiffers() const;
    bool novaDiffers() const { return novaPx > 8.0f || novaSpeed > 30.0f || energy < -1.0f || health < 0; }
    float joined = -1.0f;  // the raccord's finish when it is sooner than the suffix run's (negative: not)
    float best = -1.0f;    // the faster of the two runs' times (the prefix's when it finishes)
    /// The pauses tried at the boundary before the suffix's frames (the zone's cycles put back in phase: the clock's
    /// difference, and modulo each element's period), the smallest first; the best finish of them (negative: none sooner).
    std::vector<int> pauses;
    int pause = -1;
    float paused = -1.0f;
    /// For each cycle of a zone whose clock differs: its period and the difference modulo it (frames).
    struct Phase {
        std::string id;
        int period = 0, offset = 0;
    };
    std::vector<Phase> phases;
};
struct ClockJoinOptions {
    float minLead = 0.05f;  // s: the prefix at least this much earlier
    int realign = 2;        // the suffix taken up at its boundary frame ± realign (and where Nova was nearest)
    bool pauses = true;
    size_t maxPairs = 200;
    int section = -1;       // only the end of this section (0-based; -1: every checkpoint)
};
/// For each checkpoint and each pair of `runs` (from the load) where one gets there earlier than another that finishes.
std::vector<ClockJoin> clockJoins(Sim& sim, const std::vector<std::vector<InputFrame>>& runs, const ClockJoinOptions& o = {}, int64_t* steps = nullptr);
std::string describeJoin(const ClockJoin& j);

/// A zone's platform area: the box its platforms sweep (wider at the sides and above), its platforms.
struct PlatformArea {
    int zone = -1;
    Rect box;
    std::vector<std::string> platforms;
};
std::vector<PlatformArea> platformAreas(const std::vector<ZoneCycle>& cycles);

/// The plans through a zone's platforms (see above), in the planner's copy (tools/tas/Planner.h: BodySim, Terrain), the
/// platforms predicted from their entities as their zone's clock moves them (Terrain::plan, focused on the area: all its
/// platforms, wherever Nova is). One per thread (its copy of the level's physics).
class BoardingPlanner {
public:
    explicit BoardingPlanner(const Course& course);
    ~BoardingPlanner();
    BoardingPlanner(const BoardingPlanner&) = delete;
    BoardingPlanner& operator=(const BoardingPlanner&) = delete;
    /// The platform area Nova is in or nears (within `near` px of its box, or under it: fallen), its zone awake; null: none.
    const PlatformArea* areaNear(const GameWorld& w, float near);
    /// Whether `feet` is in or near one of `w`'s level's platform areas (cheap: the world is not read but for its level).
    bool nearAny(const GameWorld& w, Vec2 feet, float near);
    /// Plans from `w` now through `area` to the waypoint `target` (the fastest first; the furthest when none arrives).
    std::vector<Plan> propose(const GameWorld& w, const PlatformArea& area, int target, uint32_t prevHeld, const PlanBudget& budget);
    PlanStats stats;

private:
    const Course& course_;
    std::unique_ptr<raid::nav::Terrain> terrain_;
    std::vector<PlatformArea> areas_;
    std::string level_;
};

}  // namespace cosmic::tas
