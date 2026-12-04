#pragma once

// 2.104 (docs/TAS.md « La carte du TAS »): what the map of ADMINISTRATION › TAS shows of a training,
// made on the progress writer's side (never on the search's cores but for a study of each new best run):
//
// * the paths of the best run now and of the run the training started from (Nova's feet every few
//   frames, where each section ends): the runs' paths file (TasRuns), written when the best run changes;
// * the census of the best run: every place where the trajectories search (TrajectoryPlace), found
//   over the whole run the way the optimizer finds them, each one searched on this very run or not
//   (a spot's key: the run's frames up to its reach — the same key, the same place still searched);
//   per section, how many were found and searched;
// * the anchor points: the spots searched (the trajectories', the advice's), the current run's first
//   (the largest leads), then older ones that re-joined their run earlier, with the way their best
//   variation went.
//
// Bounded: TasAnchor::kMax anchors of TasAnchor::kPathMax points, TasSpot::kMax places.

#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

#include "game/online/OnlineTypes.h"
#include "game/tas/TasProgress.h"
#include "tools/tas/Sim.h"
#include "tools/tas/Trajectory.h"

namespace cosmic {
class ContentDatabase;
struct LevelData;
}  // namespace cosmic

namespace cosmic::tas {

class Course;

class MapExport {
public:
    MapExport(const ContentDatabase& content, const LevelData& level, RunCategory category, const TrajectoryOptimizer::Options& o);
    ~MapExport();
    /// The run the training started from (its path).
    void setStart(const std::vector<InputFrame>& run, int64_t timeMs);
    /// The best run now: studied again and its places found when it changed (true then).
    bool setBest(const std::vector<InputFrame>& run, int64_t timeMs);
    /// The map's lists in `p` from the spots searched so far (`reports`, in the order they were searched).
    void fill(TasProgress& p, const std::vector<TrajectorySpot>& reports);
    TasRuns runs(int64_t sequence) const;
    /// The best run's study (its sections), for the tests.
    const RunStudy& study() const { return study_; }
    const std::vector<TrajectoryPlace>& places() const { return places_; }

private:
    TasRunPath pathOf(const RunStudy& g, int64_t timeMs) const;
    std::unique_ptr<Course> course_;
    std::unique_ptr<Sim> sim_;
    TrajectoryOptimizer::Options o_;
    std::vector<InputFrame> best_;
    int64_t bestMs_ = 0;
    RunStudy study_;
    std::vector<TrajectoryPlace> places_;
    TasRunPath bestPath_, startPath_;
    uint64_t version_ = 0, cachedVersion_ = ~0ull;
    std::unordered_map<uint64_t, int8_t> current_;  // per spot key seen: on the best run now (1) or not (0)
};

/// 2.113: a thought into the progress file's list (its last TasThought::kMax). When it is full, the oldest observation of
/// the trajectories (« spot », « no_gain »: a few a second while they search) leaves first: the decisions, the gains and
/// the verifications stay longer. Before, a training's IA tab held almost nothing else (56 of its 60 thoughts in a
/// window round of sylvanox_01): what the training had decided was gone within a minute.
void pushThought(std::vector<TasThought>& list, TasThought t);

}  // namespace cosmic::tas
