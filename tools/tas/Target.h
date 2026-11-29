#pragma once

// 2.106 (docs/TAS.md « Priorités dans une arène »): an advice of the administrator about the enemies of
// an arena — « tue le chien plus vite », « tue le volant de gauche en premier », « ne tue pas X »,
// « évite X » — tested for real: the beam search (Search.h) over the section of the best run where
// that arena is fought, from the best run's state at the section's start (the sections before kept as
// they are, the run re-joining the best run after it), with the course weighing those enemies as the
// advice says (Course::setTargets: their kill, their wounds, the way to them). A faster whole run goes
// through the same verification as any other (the caller's `onRun`); what the arena became — when it
// is cleared, the order of the kills, the finish of the fastest way that does what the advice says —
// is said against the best run's.
//
// The trajectory optimizer cannot do this: it varies the jumps of a passage where the run loses speed;
// a fight is the beam's, which without a priority scores every enemy of an arena alike and goes for
// the nearest.

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "game/gameplay/InputFrame.h"
#include "game/online/OnlineTypes.h"
#include "tools/tas/Course.h"

namespace cosmic {
class ContentDatabase;
struct LevelData;
}  // namespace cosmic

namespace cosmic::tas {

class Sim;

/// What a run does in an arena (a combat zone that lists an enemy), played from the load.
struct ArenaStudy {
    std::string zone;          // the combat zone's object (empty: the enemy is in no arena)
    int section = -1;          // the section of the run (0-based) where the arena starts
    int64_t startFrame = -1, clearFrame = -1;
    float startClock = -1.0f, clearClock = -1.0f;
    struct Kill {
        std::string id, kind;  // the spawn object, its enemy's definition
        float x = 0.0f;        // where it was placed (world px: « de gauche », « de droite »)
        int wave = 0;          // its wave (0-based)
        float clock = -1.0f;   // when it fell (negative: not in the frames played)
        int64_t frame = -1;
    };
    std::vector<Kill> kills;  // every enemy of the arena, in the order they fell (those that did not, last)
    bool cleared() const { return clearClock >= 0.0f; }
    /// The rank (1-based) of `id` among the enemies of its wave by the order they fell (0: it did not).
    int rankInWave(const std::string& id) const;
    const Kill* kill(const std::string& id) const;
};

/// Studies the arena of an enemy in runs of a level (its course and its world built once).
class ArenaStudier {
public:
    ArenaStudier(const ContentDatabase& content, const LevelData& level, RunCategory category);
    ~ArenaStudier();
    /// The arena whose waves list `objectId`, as `run` (from the load, to its end or the exit) fights it.
    ArenaStudy study(const std::vector<InputFrame>& run, const std::string& objectId);
    /// The level's clock at the end of `run` (from the load).
    float clockAt(const std::vector<InputFrame>& run);

private:
    const LevelData& level_;
    std::unique_ptr<Course> course_;
    std::unique_ptr<Sim> sim_;
};

/// Whether `a` does in its arena what the priority asks (against the best run's `before`): First, the
/// target falls first of its wave; Faster, sooner than in `before`; Spare and Avoid, last of its wave.
bool obeys(const ArenaStudy& a, const ArenaStudy& before, const TargetPriority& t);

struct TargetOptions {
    std::vector<TargetPriority> targets;
    double budgetSeconds = 600.0;
    int threads = 1;
    uint64_t seed = 1;
    int beam = 24;
    const std::atomic<bool>* stop = nullptr;
    std::atomic<int64_t>* explored = nullptr;
    /// Each faster whole run found (played from the load), to verify: from the search's threads.
    std::function<void(const std::vector<InputFrame>& run, float clock)> onRun;
    std::function<void(const std::string&)> log;
};

struct TargetOutcome {
    std::string why;           // nothing tried: « no_run » (the best run does not finish), « no_target », « no_arena »
    ArenaStudy before;         // the best run's arena
    /// The fastest way through the arena's section that does what the advice asks (obeys()), over all the
    /// passes: its arena, the finish it gives (measured: re-joined to the exit), none when no way did.
    bool obeyed = false, obeyedMeasured = false;
    ArenaStudy after;
    float obeyedFinish = 0.0f;
    int ways = 0, obeying = 0;  // the ways through the section studied, those that do what it asks
    bool faster = false;        // a whole run faster than the best (offered through onRun)
    std::vector<InputFrame> run;
    float bestClock = 0.0f, clock = 0.0f;
    int passes = 0;             // the beam's passes over the section
    int64_t explored = 0;
    /// The earliest arrival at the arena's section end that does what the advice asks but does not re-join the
    /// best run (its world out of phase for the next sections): the run from the load through that section and its
    /// lead there, for a branch that carries it to the finish (none: `leadThrough` 0).
    std::vector<InputFrame> leadRun;
    size_t leadThrough = 0;
    float lead = 0.0f;
};

/// The beam search over the section of `best` where the targets' arena is fought, with the targets
/// weighed (TargetPriority), for `budgetSeconds` on `threads` threads.
TargetOutcome targetSearch(const ContentDatabase& content, const LevelData& level, RunCategory category, const std::vector<InputFrame>& best,
                           const TargetOptions& opt);

}  // namespace cosmic::tas
