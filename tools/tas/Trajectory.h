#pragma once

// Local trajectory optimizer (docs/TAS.md « Les trajectoires »): along the best run, at each place
// where Nova leaves the ground or loses speed (her horizontal speed drops, a wall, a turn), the
// savestate a little before, and from it, in the REAL game (savestates, deterministic), the
// variations a player has there:
//
// * the jump: its frame, how long it is held (its height, the jump being variable);
// * the second press after it is let go (the double jump in the air, the wall jump against a
//   wall: the game decides): its frame and how long it is held (its height too);
// * the run direction kept, or let go in the air while faster than a run (a slide's speed kept);
//   a slide just before the jump; the drop through a one-way platform; the fast fall;
// * the key of each power carried there (its frame, the direction held, how long), within the
//   energy she has.
//
// First a grid (a tree of savestates: the variations share their common beginning), then the best
// ones refined frame by frame on every parameter, then the extras on them. Pruned by time: a
// variation behind the best run at equal progress (its clock where the best run reached the same
// progress), or that can no longer reach the best run's path before it, is dropped. A variation that
// reaches a LATER point of the best run EARLIER (the same place, speed and state) re-joins it: the
// best run's rest played on from there; a faster finish, played again from the load, is offered
// like the other arms' runs (Slice::offer), then verified by the normal replay playback.
//
// Deterministic: the spots in a fixed order (the most time lost first), the variations of a spot
// shared among the threads by index and their results merged in a fixed order — the same runs for
// any number of threads. Spots already searched on the same run are not searched again (memo).

#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <tuple>
#include <unordered_set>
#include <vector>

#include "engine/core/Math.h"
#include "game/online/OnlineTypes.h"
#include "tools/tas/Strategy.h"

namespace cosmic::tas {

class Sim;
class TrajectoryMemory;

struct RunStudy;

/// What the optimizer did at one place of the best run.
struct TrajectorySpot {
    size_t start = 0;            // the best run's frame where the variations start (from the load)
    float clock = 0.0f;          // its clock there
    Vec2 feet;                   // Nova there
    float loss = 0.0f;           // frames the best run loses after it to a run at full speed (priority)
    int64_t tried = 0;           // variations played
    bool joined = false;         // one reached a later point of the best run earlier
    Maneuver best;               // the variation with the largest lead (else the furthest ahead)
    int lead = 0;                // frames ahead of the best run where it re-joins it
    size_t joinFrame = 0, joinAt = 0;  // its frame (from the load), the best run's frame it joins
    float before = 0.0f, after = 0.0f;  // the whole run's clock before, after (after < before: faster)
    size_t leadThrough = 0;      // a join that does not carry to the exit: the sections it keeps a lead through
    float leadSeconds = 0.0f;    // ...and its lead at the end of the last of them
    /// 2.104 (the map of ADMINISTRATION › TAS): the spot's key (the run's frames up to its reach: the
    /// same key on a later best run means the same place, still searched), the power of best.key, the
    /// way its best variation goes (Nova's feet every `pathStep` frames from the start), an advice's.
    uint64_t key = 0;
    std::string power;
    std::vector<Vec2> path;
    int pathStep = 4;
    int advice = 0;
};

struct TrajectoryStats {
    int64_t tried = 0, steps = 0, rejoins = 0;
    int spots = 0, joins = 0, gains = 0, leads = 0, recalled = 0, learned = 0;
};

/// 2.104 (Advice.h, docs/TAS.md « Conseiller l'IA »): an administrator's advice — only the spots
/// whose start or takeoff lies in its frame, only the variations it gives for each.
struct TrajectoryAdvice {
    int id = 0;
    Rect frame;                // (empty: anywhere)
    uint64_t config = 0;       // only the spots where Nova is in this configuration (Memory.h; 0: any)
    int64_t startFrame = -1;   // only the spot starting at this frame of the best run (-1: any)
    /// The variations of a spot: its direction, the frame of the best run's takeoff (or loss) from the
    /// spot's start, the keys of the powers ready there (Action, power id); 2.121: the best run's own
    /// maneuver there (spotManeuver: « garde le même saut », « 3 images plus tôt » that press).
    std::function<std::vector<Maneuver>(int8_t dir, int event, const std::vector<std::pair<int8_t, std::string>>& keys, const Maneuver& base)> variations;
    /// Each batch played (variations), each spot started (its variations), each spot done.
    std::function<void(int64_t tried)> played;
    std::function<void(int64_t variations)> spotStarted;
    std::function<void(const TrajectorySpot&)> spotDone;
    /// At the start of each slice: the spots of its frame not searched yet and their variations left.
    std::function<void(int spots, int64_t remaining)> planned;
};

class TrajectoryOptimizer {
public:
    struct Options {
        int lookback = 48;      // frames before a takeoff (or a loss) where the variations start
        int pressRange = 72;    // the first press within this many frames of the start
        int horizon = 360;      // frames from the start in which the variations play
        float behind = 0.25f;   // s: further behind the best run at equal progress, a variation is dropped
        int seeds = 3;          // the best variations of the grid refined frame by frame
        int rejoins = 4;        // re-joins tried per spot (the largest leads first)
        /// 2.116: a power's key also pressed turned back (the direction away from the spot's), and a re-join looked for
        /// after the best run's wait when it stands still: a receptor Nova has passed, behind her, lit at once instead of
        /// waiting (sylvanox_01, section 3: the best run of a training stood 6 s before the door o171, then turned to fire
        /// the wave at o172). Measured: the re-join found (5,5 s), not converted into a faster run: off; --back-keys.
        bool backKeys = false;
        float fromClock = 0.0f, toClock = 1.0e9f;  // only the spots whose start is within (the clock, s)
        TrajectoryMemory* memory = nullptr;  // the configurations already solved (Memory.h; none: not used)
        std::string level;                   // where a configuration is found (the memory's note)
        const TrajectoryAdvice* advice = nullptr;  // 2.104: an advice (its frame, its variations), else every spot and the grid
        /// 2.104: the category trained (the memory's usages) and where the run a configuration is
        /// learned on is kept (its replay: returns the hash of its inputs; none: no replay).
        RunCategory category = RunCategory::AnyPercent;
        std::function<uint64_t(const std::vector<InputFrame>& run)> saveRun;
    };
    TrajectoryOptimizer() = default;
    explicit TrajectoryOptimizer(const Options& o) : opt_(o) {}
    /// Searches the spots of the slice's window with one Sim per thread until the slice ends or
    /// every spot is searched; each faster run is offered through slice.offer.
    TrajectoryStats run(const std::vector<Sim*>& sims, const Slice& slice);
    const TrajectoryStats& total() const { return total_; }
    /// Every spot searched, in order (the CLI's report, the tests). Only from the thread that runs it.
    const std::vector<TrajectorySpot>& spots() const { return spots_; }
    /// 2.104: the same, from any thread (the progress file's map).
    std::vector<TrajectorySpot> spotsSnapshot() const;
    Options& options() { return opt_; }
    /// The last run() ended because every spot of its window had been searched on its best run.
    bool exhausted() const { return exhausted_; }

private:
    Options opt_;
    TrajectoryStats total_;
    std::unordered_set<uint64_t> done_;  // spots searched (the run's frames up to the spot's end)
    std::vector<TrajectorySpot> spots_;
    mutable std::mutex spotsMutex_;
    bool exhausted_ = false;
    // An advice's spot left in the middle at the end of a slice: its key, the variations played, the best of them.
    uint64_t pendingKey_ = 0;
    size_t pendingNext_ = 0;
    std::vector<Maneuver> pendingBest_;
};

/// 2.104 (the map of ADMINISTRATION › TAS): a place of a run where the trajectories search, found
/// as TrajectoryOptimizer finds them over the whole run (its section 0-based, its key).
struct TrajectoryPlace {
    size_t start = 0, event = 0;
    float clock = 0.0f;
    Vec2 feet;
    int section = 0;
    uint64_t key = 0;
};
/// Every place of `run` (studied: `study`, from the load in `sim`), with the options of the optimizer.
std::vector<TrajectoryPlace> trajectoryPlaces(Sim& sim, const std::vector<InputFrame>& run, const RunStudy& study, const TrajectoryOptimizer::Options& o);
/// 2.121: the maneuver `run` plays from its frame `start` (to `end`, excluded) in the direction `dir`, read from its inputs:
/// its first jump press and how long it is held, the second press after it and its hold, a slide before the press (Down
/// pressed on the ground: `grounded` after each frame from the load, empty: unknown), the first power key pressed (its
/// frame, the direction held then, how long). What an advice that keeps « the same jump » starts from.
Maneuver spotManeuver(const std::vector<InputFrame>& run, const std::vector<uint8_t>& grounded, size_t start, size_t end, int8_t dir);
/// The key a spot starting at `start` has on `run` (0: none there), the way findSpots makes it.
uint64_t trajectoryKeyAt(const std::vector<InputFrame>& run, const RunStudy& study, size_t start, const TrajectoryOptimizer::Options& o);

}  // namespace cosmic::tas
