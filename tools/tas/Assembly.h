#pragma once

// 2.114 (docs/TAS.md « L'assemblage des meilleures sections »): the fastest run made of the sections of the runs a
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
    // 2.115 (docs/TAS.md « La recherche depuis une avance »): a way to a boundary EARLIER than the best run of the pool there,
    // in another state (no equal join, its raccord failed): the search (Search.h) from its exact end, toward the next
    // checkpoint no later than the best run's split there (branch-and-bound by that split), each arrival re-joined into
    // the best run; on to the next section while it keeps a lead. What the joins leave of the call's budget.
    bool research = false;            // (off by default in a training: no gain measured for its cost, docs/TAS.md ; on with --assemble)
    double researchMinBudget = 20.0;  // s: only in a call this long at least (the end of a round's, never the short ones during a round)
    double researchSeconds = 30.0;    // s: one way's search at most
    double researchShare = 0.65;      // the call's budget kept for them when there are ways to search (the joins first, in the rest)
    double researchLeast = 4.0;       // s: none started with less than this left
    double researchPace = 1.5;        // s of search per second of the next section on the best run: a way whose section does not fit waits
    int researchMax = 3;              // ways searched in one call (the largest leads first)
    int researchDepth = 2;            // sections searched from a way's end at most (the next one only while it keeps a lead)
    float researchLead = 0.05f;       // s: a way at least this much earlier than the best run at its boundary
    int researchBeam = 12;            // the beam of that search (states per thread and generation)
    // 2.115 (docs/TAS.md « Les jointures en cours de section »): a join inside a section — a run of the pool AHEAD of one
    // of the fastest whole runs at a place where Nova is in nearly its state there (as the rendez-vous' meetings: a few px,
    // the same ground or air, state and jumps left, about the same speed, no less energy, the same world), then that
    // run's rest from there (± 2 frames). The prefix's time there: its own, or the earliest way to its state at its last
    // checkpoint, then its frames.
    bool midJoins = false;            // (off by default: nothing converted in the A/B of 2.115, docs/TAS.md)
    int midMax = 12;                  // tried in one call (the largest predicted gains first)
    int midSuffixes = 3;              // the fastest whole runs whose rests are joined
    float midPos = 3.0f, midVelX = 20.0f, midVelY = 40.0f;
    /// What the call did, a line at a time (the training's log; none: silent); the searches' own lines (none: silent).
    std::function<void(const std::string&)> log, searchLog;
};

/// A run assembled, played from the load.
struct AssembledRun {
    std::vector<InputFrame> inputs;  // from the load to the exit
    float clock = 0.0f;              // its time (played from the load)
    float predicted = 0.0f;          // its sections' times in the runs they come from, added up
    std::string how;                 // "exact" (equal states), "raccord" (the suffix as it is), "rendezvous" (repaired),
                                     // "research" (2.115: searched from the prefix's end, then the best run re-joined)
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
    /// 2.115, all calls: the searches from an early way (« recherche depuis l'avance »), those that reached the next checkpoint
    /// no later than the best run there, the faster runs they gave (played from the load); their attempts.
    int researchTried = 0, researchAhead = 0, researchOk = 0;
    int64_t researchExplored = 0;
    /// 2.115, all calls: the joins inside a section found (the states near, the gain predicted), tried, the faster runs they gave.
    int midFound = 0, midTried = 0, midOk = 0;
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
    std::unordered_set<uint64_t> researched_;     // 2.115: ways already searched from (a prefix, the best run then)
    AssemblyStats stats_;
    std::mutex call_;                             // one assemble() at a time
    std::vector<std::unique_ptr<Sim>> sims_;
};

/// The hash of a run's inputs (the assembly's pool, its joins).
uint64_t assemblyInputsHash(const std::vector<InputFrame>& run);

}  // namespace cosmic::tas
