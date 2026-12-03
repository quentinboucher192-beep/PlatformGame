#pragma once

// 2.113 (docs/TAS.md « L'assemblage des meilleures sections »): the fastest run made of the sections of the runs a
// training has played. Since the simulation 22 (2.112) a section plays the same whatever the time it is reached
// (each zone of the level on its own clock from its waking, each enemy on its own random stream): what happens in it
// depends only on the state it is entered with. The « somme des meilleures sections » of the runs played becomes
// reachable wherever their states at a section's boundary agree.
//
// The pool: runs from the load — whole, or through their first sections only (an early arrival) —, each played once
// from the load: where it ends each section, its clock there, its state there as far as what comes next can tell
// (Transposition.h frontierStateDigest: Nova, the keys held, what lies ahead; never the clock). Then:
// * equal states (the same frontier digest at a boundary, at other times): a dynamic programming over the sections
//   keeps, for each boundary state, its earliest prefix (a chain of sections of several runs); a whole run that
//   passes a boundary in such a state finishes from there in its own time: the prefix, then its suffix;
// * no equal state: the « raccord » — from the prefix's end, the suffix's own inputs, taken up at its boundary frame
//   (a few frames either side, and where Nova was nearest to her state); a suffix that leaves its path there (it does
//   not finish, or not sooner) is repaired by a short rendez-vous (Rendezvous.h) toward the suffix's run, within a
//   small budget.
// Every run assembled is played from the load (its time is measured there, never added up); the caller verifies it by
// the normal replay reader before it keeps or offers it, as every run of the TAS. Nothing here knows a level;
// deterministic for a seed (the rendez-vous' choices).

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_set>
#include <vector>

#include "game/gameplay/InputFrame.h"
#include "game/online/OnlineTypes.h"

namespace cosmic {
class ContentDatabase;
class GameWorld;
struct LevelData;
}  // namespace cosmic

namespace cosmic::tas {

class Course;
class Sim;

struct AssemblyOptions {
    int threads = 1;
    double budgetSeconds = 20.0;  // wall clock of one call, the pool's new runs played included
    int maxTries = 24;            // joins tried in one call (the equal states first, then the raccords by predicted gain)
    int realign = 2;              // a raccord: the suffix taken up at its boundary frame, ± this many frames
    bool repair = true;           // a raccord that leaves its suffix: the rendez-vous
    float repairHorizon = 2.0f;   // ... its seconds of steering
    float minGain = 1.0f / 120.0f;  // s: a join is tried only when it predicts at least this gain
    uint64_t seed = 1;
};

/// A run assembled, played from the load.
struct AssembledRun {
    std::vector<InputFrame> inputs;  // from the load to the exit
    float clock = 0.0f;              // its time (played from the load)
    float predicted = 0.0f;          // its sections' times in the runs they come from, added up
    std::string how;                 // "exact" (equal states), "raccord" (the suffix as it is), "rendezvous" (repaired)
    std::vector<int> joins;          // the boundaries where it changes runs (k: after section k, 1-based)
    std::vector<std::string> sources;  // the pool's runs it is made of, in order
};

/// What the pool holds and what the last call did.
struct AssemblyStats {
    int pool = 0;                  // runs played (whole or partial)
    int whole = 0;                 // ... that finish the category
    int sections = 0;
    std::vector<int64_t> sectionBestMs;      // per section: its best time in the pool (0: none reaches its end)
    std::vector<std::string> sectionSource;  // ... the source of the run it comes from
    int64_t sumOfBestMs = 0;       // their sum (0: a section has none)
    int64_t bestWholeMs = 0;       // the fastest whole run of the pool
    int sharedStates = 0;          // boundary states reached by two runs or more at different times (the equal joins possible)
    int exactTried = 0, exactOk = 0, raccordTried = 0, raccordOk = 0, repairTried = 0, repairOk = 0;  // all calls
    int64_t assembledMs = 0;       // the fastest run assembled so far (played from the load), 0: none
    int calls = 0;
};

class Assembly {
public:
    Assembly(const ContentDatabase& content, const LevelData& level, RunCategory category);
    ~Assembly();
    Assembly(const Assembly&) = delete;
    Assembly& operator=(const Assembly&) = delete;

    /// A run of the pool (inputs from the load) and where it came from (« best », « early », « guide »...). Cheap
    /// (it is played at the next assemble()): from any thread. `sections`, `clock`: how far it is known to reach (the
    /// end of that many sections, the clock there; 0: unknown) — a partial run later there than the pool's earliest
    /// few is left out at once. False: the same inputs are there already, or it is left out.
    bool add(const std::vector<InputFrame>& inputs, const std::string& source, size_t sections = 0, float clock = 0.0f);
    /// Runs added and not played yet.
    size_t pending() const;
    size_t size() const;
    int sections() const { return sections_; }

    /// The runs assembled faster than `beat` s (the fastest first; empty: none), the pool's new runs played first.
    /// One call at a time (any thread); `stop` ends it as soon as it can.
    std::vector<AssembledRun> assemble(float beat, const AssemblyOptions& o, const std::function<bool()>& stop = {});
    /// The pool's runs played now (the new ones), without assembling: its stats are then up to date.
    void refresh(const AssemblyOptions& o, const std::function<bool()>& stop = {});
    AssemblyStats stats() const;
    /// The key of `w` at the end of section `boundary` (0-based, not the last): its frontier digest, the zones before the
    /// one its checkpoint opens being behind (LevelZones: the zone of the checkpoint's place, a tie going to the zone it opens).
    uint64_t boundaryKey(const GameWorld& w, uint32_t held, size_t boundary) const;

    struct Entry;

private:
    void study(const AssemblyOptions& o, const std::function<bool()>& stop);
    void prune();
    void computeStats();
    Sim& simFor(size_t t);

    const ContentDatabase& content_;
    const LevelData& level_;
    RunCategory category_;
    std::unique_ptr<Course> course_;
    int sections_ = 0;
    std::vector<int> zoneFrom_;                   // per boundary: the zone its checkpoint opens (-1: no zone)
    mutable std::mutex m_;                       // entries_, stats_
    std::vector<std::shared_ptr<Entry>> entries_;
    std::unordered_set<uint64_t> known_;          // the inputs' hashes ever added (a run pruned is not added again)
    std::unordered_set<uint64_t> tried_;          // joins already tried (a prefix, a suffix, a boundary)
    AssemblyStats stats_;
    std::mutex call_;                             // one assemble() at a time
    std::vector<std::unique_ptr<Sim>> sims_;
};

/// The hash of a run's inputs (the assembly's pool, its joins).
uint64_t assemblyInputsHash(const std::vector<InputFrame>& run);

}  // namespace cosmic::tas
