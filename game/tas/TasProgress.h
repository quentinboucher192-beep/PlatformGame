#pragma once

// The progress of a training of the machine's runs (docs/TAS.md « Entraînement depuis
// ADMINISTRATION »): `cosmic_tas --progress <file>` rewrites this small JSON file (atomically)
// about every half second; the game, which launched it as a child process on the computer of an
// administrator, reads it to show the training live. Nothing in it is trusted beyond the screen
// of that administrator: what is published is checked again by the server and by every game.
//
//   {
//     "format": "cosmic.tas.progress",
//     "phase": "searching",          // starting, searching, verifying, stopped, failed
//     "level": "sylvanox_01", "category": "ANY_PERCENT",
//     "elapsedMs": 61250,            // this session: since the process started
//     "explored": 30144,             // attempts simulated this session
//     "seedMs": 86692,               // the run it started from, verified (0: none)
//     "bestMs": 86650,               // the best run verified this session: the seed's or a faster one written (0: none)
//     "candidateMs": 86601,          // a faster run the search holds, not verified yet (0: none)
//     "improvements": 1,             // runs faster than the seed, verified and written
//     "bestElapsedMs": 58000,        // elapsedMs when bestMs was verified (where its point goes on the curve)
//     "bestExplored": 29000,         // explored then
//     "round": 2, "threads": 4,
//     "section": 2, "sections": 4,   // the section searched now (1-based), 0: whole runs refined
//     "focusFirst": 4, "focusLast": 5, // the round's window (absent or 0: the whole level)
//     "checkpoints": [{"id": "o63", "label": "Seuil des Anciens"}, ...],  // CP1 first
//     "sequence": 123,               // +1 at every write
//     "message": "...",              // the last line of the search's log (French, as the tool writes it)
//     "windows": [ { ... } ],        // the last TasAttemptWindow's (at most kMaxWindows, oldest first)
//     "strategies": [{"id": "explore", "timeMs": 120000, "gainMs": 42, "wins": 2}, ...]
//                                    // the portfolio's arms (docs/TAS.md « Le portefeuille »): the time each
//                                    // was given, what it gained, how many faster runs it found (absent: none)
//   }
//
// The attempts of the search are never listed one by one: they are counted in WINDOWS of a few
// seconds (TasAttemptStats, closed every kWindowMs and whenever the section or the round
// changes): how many, how many reached the exit, their best / median / worst clock, and for the
// others the section where they stopped (how many of those broke the category: a death, or a
// blow in « Sans dégât ») and how far along the route they got. The game keeps them with the
// training curve (game/tas/TasCurve.h).

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Paths.h"
#include "game/online/OnlineTypes.h"

namespace cosmic {

inline constexpr const char* kTasProgressFormat = "cosmic.tas.progress";

enum class TasPhase { Starting, Searching, Verifying, Stopped, Failed };

const char* tasPhaseId(TasPhase p);
bool tasPhaseFromId(const std::string& id, TasPhase& out);

/// The attempts of a few seconds of a search, counted (never listed one by one, except those that
/// finished: each one a point of the curve's cloud, up to kMaxFinishPoints a window).
struct TasAttemptWindow {
    static constexpr int kMaxSections = 32;  // more sections: the last ones counted with the 32nd
    /// The points of a window: an attempt's time (at the exit, or at a checkpoint) and when it was
    /// counted (ms from the window's start).
    struct Point {
        int64_t atMs = 0;
        int64_t timeMs = 0;
        bool operator==(const Point&) const = default;
    };
    /// Every attempt that finished is a point up to this many a window; beyond, a uniform sample
    /// of that many (its best always in it), said as such (« N points sur M »).
    static constexpr size_t kMaxFinishPoints = 400;
    /// The checkpoints reached: their times sampled, this many a window and a checkpoint (the best always in it).
    static constexpr size_t kCheckpointSample = 32;
    /// The attempts that reached a checkpoint of the level (CP1 first): how many, their times
    /// (the median from the sample: approximate), a sample of them.
    struct Checkpoint {
        int64_t reached = 0;
        int64_t bestMs = 0, medianMs = 0, worstMs = 0;
        std::vector<Point> sample;
        bool operator==(const Checkpoint&) const = default;
    };
    int64_t id = 0;                          // its number in the session (progress file)
    int64_t startMs = 0, endMs = 0;          // the session's elapsed time it covers
    int round = 0;
    int section = 0;   // the section searched (1-based); 0: whole runs refined
    int sections = 0;  // the sections of the level for the category (the size of stopped / broken)
    /// The round's window (docs/TAS.md « Les tours »): the sections it searches (1-based), the
    /// rest following the best run; 0: the whole level (and the windows written before 2.98).
    int focusFirst = 0, focusLast = 0;
    int64_t attempts = 0;
    int64_t finished = 0;                           // the exit reached, the category kept
    int64_t bestMs = 0, medianMs = 0, worstMs = 0;  // their clocks (0: none finished)
    int routeMedian = 0, routeMax = 0;              // ‰ of the route reached by the others
    /// Per section (index 0: section 1): the attempts that did not finish whose furthest point
    /// lies in it, and those of them that broke the category (a death, a blow in « Sans dégât »).
    std::vector<int64_t> stopped, broken;
    std::vector<Point> finishes;            // the finished attempts (all of them up to kMaxFinishPoints)
    std::vector<Checkpoint> checkpoints;    // per checkpoint of the level (empty: none counted)

    int64_t unfinished() const { return attempts - finished; }
    /// `pts` cut to `cap` points: the best (lowest time) kept, the others evenly spread.
    static void thin(std::vector<Point>& pts, size_t cap);
    int64_t brokenTotal() const;
    /// The attempts that reached section k (0-based: k = 0 all of them; k = sections: the exit).
    int64_t reached(int k) const;
    /// Both windows as one (counts added, best and worst kept, the medians weighted: approximate);
    /// its round, section and id are b's.
    static TasAttemptWindow merged(const TasAttemptWindow& a, const TasAttemptWindow& b);

    Json toJson() const;
    /// Nullopt for anything inconsistent: negative counts, more finished than attempts, the
    /// sections' counts not adding up, times out of order, too many sections.
    static std::optional<TasAttemptWindow> fromJson(const Json& j);
};

/// The counter of the attempts of a search (cosmic_tas): add...() from the search's threads (under
/// the caller's lock), take() the window since the last one. The medians come from a sample of
/// kSample values at most (reservoir sampling), the rest is exact.
class TasAttemptStats {
public:
    static constexpr size_t kSample = 256;
    void setSections(int sections);
    int sections() const { return sections_; }
    /// The checkpoints of the level the crossings are counted for (CP1 first), at most kMaxSections.
    void setCheckpoints(int checkpoints);
    /// An attempt that finished: its clock, when it was counted (`atMs`, the session's elapsed time).
    void addFinished(int64_t clockMs, int64_t atMs = 0);
    /// An attempt that did not finish: the section (0-based) of its furthest point, how far along
    /// the route (‰), whether it broke the category.
    void addStopped(int section, int routePermille, bool broke);
    /// An attempt reached the checkpoint `checkpoint` (0-based) with the level's clock at `clockMs`.
    void addCrossing(int checkpoint, int64_t clockMs, int64_t atMs = 0);
    bool empty() const { return attempts_ == 0 && crossings_ == 0; }
    /// What was added since the last take() (its times, round and section left to the caller);
    /// the points placed from `startMs` (the window's start) and within `endMs`.
    TasAttemptWindow take(int64_t startMs = 0, int64_t endMs = INT64_MAX);

private:
    uint64_t next();
    struct Cp {
        int64_t reached = 0, best = 0, worst = 0;
        TasAttemptWindow::Point bestAt;
        std::vector<TasAttemptWindow::Point> sample;
    };
    int sections_ = 0;
    int64_t attempts_ = 0, finished_ = 0, best_ = 0, worst_ = 0, timesSeen_ = 0, routesSeen_ = 0, crossings_ = 0;
    int routeMax_ = 0;
    std::vector<int64_t> stopped_, broken_;
    std::vector<TasAttemptWindow::Point> times_;  // a sample of the finished attempts (all up to kMaxFinishPoints)
    TasAttemptWindow::Point bestAt_;
    std::vector<int> routes_;
    std::vector<Cp> cps_;
    uint64_t rng_ = 0x9E3779B97F4A7C15ull;
};

/// A checkpoint of the level as the trainings count it (the course's order: CP1 first; its id
/// and its label in the level, as the splits name it).
struct TasCheckpoint {
    std::string id, label;
    bool operator==(const TasCheckpoint&) const = default;
};

/// A strategy of the search's portfolio (cosmic_tas, docs/TAS.md « Le portefeuille »).
struct TasStrategy {
    static constexpr size_t kMax = 12;
    std::string id;       // beam, explore, timing, refine, or one registered (planner, guides...)
    int64_t timeMs = 0;   // the time it was given (CPU: wall time x threads)
    int64_t gainMs = 0;   // what its faster runs gained
    int wins = 0;         // the faster runs it found
    bool operator==(const TasStrategy&) const = default;
};
/// The French name of a strategy (« exploration », « polissage »...; the id itself when unknown).
std::string tasStrategyLabel(const std::string& id);
/// « Trouvé par : exploration 2 · polissage 1 » (empty when none found anything).
std::string tasFoundByText(const std::vector<TasStrategy>& s);
/// « Part du temps : faisceau 40 % · exploration 30 % … » (empty without any time).
std::string tasTimeShareText(const std::vector<TasStrategy>& s);
/// The splits of a run at the level's checkpoints (CP1 first, as TasProgress::checkpoints numbers
/// them): the level's clock in ms at each one, 0 where it was not reached. Read from JSON:
/// nullopt for anything else than such a list (at most kMaxSections, each within 0..timeMs when
/// timeMs > 0, the times reached never going back).
std::optional<std::vector<int64_t>> tasSplitsFromJson(const Json& j, int64_t timeMs = 0);
/// Where two runs differ, segment by segment (docs/TAS.md « Où est le gain »): for each segment
/// (start → CP1, CP1 → CP2… CPn → exit: n + 1 of them), the new run's time in it minus the old
/// one's (ms; negative: faster). Empty when they cannot be compared (not the same checkpoints,
/// one not reached, a time missing).
std::vector<int64_t> tasSegmentDeltas(const std::vector<int64_t>& oldSplits, int64_t oldMs, const std::vector<int64_t>& newSplits, int64_t newMs);
/// The segment's name: « Départ → CP1 », « CP2 → CP3 », « CP7 → Arrivée » (k of `checkpoints`).
std::string tasSegmentName(size_t k, size_t checkpoints);

/// 2.101 (docs/TAS.md « L'IA du TAS »): a thought of the TAS's mind — what it observed,
/// remembered, decided, gained. A code and its numbers: the game words it (tasThoughtText).
struct TasThought {
    static constexpr size_t kMax = 60;   // the last ones in the progress file
    static constexpr size_t kNumbers = 8;
    int64_t atMs = 0;   // the session's elapsed time
    std::string kind;   // observe, memory, decide, gain, verify
    std::string code;
    std::vector<double> n;
    std::string s;      // a word: strategies (« trajectory:2,explore:1 »), powers, a level
    bool operator==(const TasThought&) const = default;
};
/// 2.104: a variation of the trajectories (tools/tas/Trajectory.h Maneuver) as the screen shows it
/// (tasManeuverText): frames counted from its anchor point; -1: none; a hold of 0: held to the end.
struct TasManeuver {
    int dir = 1;                   // the run direction held: +1 right, -1 left
    bool momentum = false, fastFall = false, drop = false;
    int slideAt = -1;              // a slide at this frame
    int pressAt = -1, hold = 0;    // the first jump press, how long it is held
    int gap = -1, hold2 = 0;       // the second press (a double jump, a wall jump): frames after the first is let go, its hold
    std::string power;             // a power's key pressed (its id; empty: none)
    int keyAt = -1, keyHold = 1, keyX = 0, keyY = 0;
    bool operator==(const TasManeuver&) const = default;
    Json toJson() const;
    /// Every number bounded (the file is the tool's, the screen trusts only that much).
    static TasManeuver fromJson(const Json& j);
};
/// « glissade à +23 · saut à +35 tenu 2 images · second appui 32 images après, tenu 4 images »
/// (pieces joined by « · »: the dictionary translates each one).
std::string tasManeuverText(const TasManeuver& m);

/// 2.104: a feet path, sampled (x, y pairs of the world, px) every `step` frames.
using TasPath = std::vector<int>;

/// 2.104 (docs/TAS.md « La carte du TAS »): an anchor point of the trajectories — a place of a best
/// run where the optimizer tried every variation (TrajectorySpot), what it found and the way its best
/// variation went.
struct TasAnchor {
    static constexpr size_t kMax = 64;      // the progress file keeps these many (the current best run's first)
    static constexpr size_t kPathMax = 48;  // points of its path
    static constexpr int kPathStep = 4;     // frames between two of them (more when the way is longer)
    int64_t clockMs = 0;   // the level's clock at its start
    int frame = 0;         // its frame on its run (from the load)
    int x = 0, y = 0;      // Nova's feet there
    int section = 0;       // 0-based (on the best run now)
    int64_t tried = 0;     // variations played
    TasManeuver best;      // the best of them
    int lead = 0;          // frames ahead of the best run where it re-joins it (0: it does not)
    int joinFrame = 0, joinAt = 0;  // its frame there, the best run's frame it re-joins
    int64_t gainMs = 0;    // a faster whole run made from it (before its verification; 0: none)
    int leadThrough = 0;   // a lead that does not carry to the exit: the sections it keeps it through
    bool current = false;  // searched on the best run now (else on an older one)
    int advice = 0;        // searched for an advice (its id), 0: by the trajectories
    int pathStep = kPathStep;
    TasPath path;          // its best variation from the anchor to where it re-joins (or ends)
    bool operator==(const TasAnchor&) const = default;
};
/// 2.104: a place of the best run now where the trajectories search (the census of the run: found
/// whether searched yet or not).
struct TasSpot {
    static constexpr size_t kMax = 400;
    int frame = 0;
    int64_t clockMs = 0;
    int x = 0, y = 0;
    int section = 0;        // 0-based
    bool searched = false;  // already searched on this best run
    int64_t tried = 0;      // its variations (searched)
    int lead = 0;           // frames ahead where its best re-joins the run (0: none)
    bool operator==(const TasSpot&) const = default;
};
/// 2.104: the anchor points of a section of the best run now: found, and searched on it.
struct TasSectionSpots {
    int found = 0, searched = 0;
    bool operator==(const TasSectionSpots&) const = default;
};
/// 2.104 (docs/TAS.md « Conseiller l'IA »): where an advice of the administrator stands.
struct TasAdviceState {
    static constexpr size_t kMax = 16;
    int id = 0;
    std::string status;     // queued, testing, done
    std::string kind;       // trajectory, splice
    int64_t tried = 0, total = 0;  // variations played, and to play
    int spots = 0;          // anchor points of the best run inside its frame
    int leadFrames = 0;     // the best re-join it found (frames ahead of the best run)
    int64_t foundMs = 0;    // a faster whole run it found (its time, before its verification; 0: none)
    int64_t gainMs = 0;     // ... what it gains
    std::string verdict;    // that run: "" not yet, "kept" (verified and written), "refused", "beaten" (a faster one meanwhile)
    std::string why;        // done without trying: "no_spot" (no anchor point in its frame), "no_power", "no_seed"
    int64_t cpuMs = 0;      // the time of its core so far
    /// 2.106: the essayeurs on it now (its live status: « en cours : N essayeurs »); a Target advice: the
    /// best run's time when it started, its arena cleared there and in the fastest way that does what it
    /// asks, that way's finish (measured or estimated), the ways studied and those that obey.
    int workers = 0;
    int64_t bestRunMs = 0, clearBeforeMs = 0, clearMs = 0, finishMs = 0;
    int ways = 0, obeying = 0;
    bool operator==(const TasAdviceState&) const = default;
};
/// What an essayeur (a core) does now.
struct TasWorker {
    static constexpr size_t kMax = 64;
    std::string arm;            // the strategy (tasStrategyLabel)
    int first = 0, last = -1;   // the sections it searches (0-based; last < 0: to the exit)
    int64_t attempts = 0;
    /// 2.104: the variation it plays now, when it says (the trajectories, an advice): where (the
    /// anchor point), what, the way Nova goes (sampled every TasAnchor::kPathStep frames or more).
    bool live = false;
    int64_t clockMs = 0;
    int x = 0, y = 0;
    TasManeuver trying;
    int pathStep = TasAnchor::kPathStep;
    TasPath path;
    int advice = 0;             // the advice it tests (its id), 0: none
    bool operator==(const TasWorker&) const = default;
};
/// A configuration the memory solved (tools/tas/Memory.h), as the screen shows it.
struct TasMemoryEntry {
    static constexpr size_t kMax = 8;
    /// 2.104: the entries of the level trained (where they were learned, on its map) besides the best ones.
    static constexpr size_t kMaxHere = 24;
    int rise = 0, riseAt = 0, gap = 0, speed = 0;  // px, px, px, px/s
    std::string powers;
    int leadFrames = 0, uses = 0;
    int64_t gainMs = 0;
    std::string level;
    /// 2.104: where it was learned (in `level`; placed: known, entries before 2.104 have no place)
    /// and what solved it.
    bool placed = false;
    int x = 0, y = 0;
    int64_t clockMs = 0;
    TasManeuver maneuver;
    bool operator==(const TasMemoryEntry&) const = default;
};
/// The thought in the player's language (French here, the dictionary for English).
std::string tasThoughtText(const TasThought& t);
/// « exploration · sections 4 à 5 » (an essayeur's line).
std::string tasWorkerText(const TasWorker& w);
/// « Obstacle de 96 px à 32 px · élan 150 px/s · dash » (a configuration of the memory).
std::string tasMemoryText(const TasMemoryEntry& e);

/// 2.109 (docs/TAS.md « Meilleure course »): the run the essayeurs are computing that is the furthest ahead —
/// partial (an arrival at a section's end, a lead of the trajectories or of an advice, not yet verified to the
/// exit) or whole and verified —: how far it got, its estimated finish (its clock there plus the best run's rest
/// from there), its lead on the best run there. Its inputs and its way are in the candidate's replay next to the
/// progress file (tasCandidateFileFor), written when it changes (`seq`).
struct TasCandidate {
    int64_t seq = 0;          // 0: none yet
    int sections = 0;         // the sections it went through (the end of the last one: its furthest point)
    int64_t clockMs = 0;      // the level's clock there (a whole run: its time)
    int64_t estimateMs = 0;   // its estimated finish (a whole run verified: its time)
    int64_t leadMs = 0;       // ahead of the best run there (negative: behind)
    bool verified = false;    // a whole run, verified by the normal replay playback
    std::string source;       // what found it (Portfolio's arms, « branch », « advice », « beam »…)
    std::string at;           // when (ISO)
    std::vector<int64_t> splits;  // its clock at each checkpoint it reached (CP1 first)
    bool operator==(const TasCandidate&) const = default;
};
/// 2.109: the best time found for a section in this training (from its start to its end, on any way that got
/// there): the theoretical potential is their sum — never a single run.
struct TasSectionBest {
    int64_t ms = 0;       // 0: none yet
    std::string source;   // what found it
    int round = 0;
    bool operator==(const TasSectionBest&) const = default;
};
/// « X.progress.json » → « X.progress.candidate.cprz ».
fs::path tasCandidateFileFor(const fs::path& progressFile);
/// The TAS's network for the pair (docs/TAS.md « Le réseau de neurones », cosmic_tas --value / --train-value): the
/// situations it learns from, its error on the runs held out (ms: the mean, the 90th percentile; 0: not measured yet),
/// when it was last trained (ISO). Absent: no network for the pair.
struct TasValue {
    int64_t samples = 0, maeMs = 0, p90Ms = 0;
    std::string trainedAt;
    bool operator==(const TasValue&) const = default;
};

// ------------------------------------------------------------------------------------------------
// 2.111 (docs/TAS.md « Le plancher », « Pourquoi une section est bloquée »): the floor (« temps théorique » before 2.111.1)
// of each section and the diagnostic of why it is stuck, the search's efficiency, how the essayeurs
// are shared out among the sections. Optional in the file (absent before 2.111: nothing shown).

/// Why a section is where it is (cosmic_tas decides it, the game words it: tasSectionDiagText).
struct TasSectionDiag {
    std::string kind;     // absorbed, deviated, optimal, exploring, untried (empty: none)
    std::string text;     // the tool's words (French; the game words it again from kind and the numbers)
    int64_t leadMs = 0;   // absorbed, deviated: the lead found at the section's end that did not carry
    double periodS = 0.0; // absorbed: the cycle of the moving element where it was lost (s; 0: none known)
    bool operator==(const TasSectionDiag&) const = default;
};
/// The diagnostic's kinds.
inline constexpr const char* kTasDiagAbsorbed = "absorbed";
inline constexpr const char* kTasDiagDeviated = "deviated";
inline constexpr const char* kTasDiagOptimal = "optimal";
inline constexpr const char* kTasDiagExploring = "exploring";
inline constexpr const char* kTasDiagUntried = "untried";
/// A section: its theoretical time (its lower bound: tools/tas/Bound.h FinishBound; 0: unknown), its diagnostic.
struct TasSectionTheory {
    int64_t theoreticalMs = 0;
    TasSectionDiag diag;
    bool operator==(const TasSectionTheory&) const = default;
};
/// The search's efficiency: the states branch-and-bound dropped, the duplicates the transposition table
/// dropped (this session), the attempts per second now.
struct TasSearchStats {
    int64_t prunedByBound = 0, duplicates = 0;
    double triesPerSec = 0.0;
    bool operator==(const TasSearchStats&) const = default;
};
/// How the essayeurs are shared out: a section (1-based), the essayeurs on it now, its share of the time.
struct TasAllocation {
    static constexpr size_t kMax = 64;
    int section = 0;
    int trainers = 0;
    double share = 0.0;  // 0..1
    bool operator==(const TasAllocation&) const = default;
};
/// 2.114 (docs/TAS.md « L'assemblage des meilleures sections », tools/tas/Assembly.h): the runs the training has played
/// (its pool: whole or through their first sections), the best time of each section among them and their sum (« somme des
/// meilleures sections »: 0 until every section has one), the fastest whole run of the pool, the fastest run assembled
/// (played from the load; 0: none yet), and the joins tried (equal states, raccords, raccords repaired) and kept.
struct TasAssembly {
    static constexpr size_t kMaxSections = 64;
    bool on = false;  // the assembly runs in this training (--no-assembly: off)
    int pool = 0, whole = 0;
    std::vector<int64_t> sectionBestMs;
    int64_t sumOfBestMs = 0, bestWholeMs = 0, assembledMs = 0;
    int sharedStates = 0;
    int exactTried = 0, exactOk = 0, raccordTried = 0, raccordOk = 0, repairTried = 0, repairOk = 0;
    // 2.115 (docs/TAS.md « La recherche depuis une avance »): the searches from an early way, those that reached the next
    // checkpoint no later than the best run, the faster runs they gave; their attempts.
    int researchTried = 0, researchAhead = 0, researchOk = 0;
    int64_t researchExplored = 0;
    // 2.115 (docs/TAS.md « Les jointures en cours de section »): the joins inside a section found, tried, kept (faster).
    int midFound = 0, midTried = 0, midOk = 0;
    bool operator==(const TasAssembly&) const = default;
};
/// The diagnostic in the player's language (French here, the dictionary for English): « Avance de 1,667 s
/// perdue en attendant un élément mobile (cycle de 7,40 s) »…
std::string tasSectionDiagText(const TasSectionDiag& d);
/// Its chip: « absorbée », « déviée », « optimale », « en exploration », « pas essayée » (empty: none).
std::string tasSectionDiagLabel(const std::string& kind);

struct TasProgress {
    static constexpr size_t kMaxWindows = 24;  // the last two minutes
    static constexpr int64_t kWindowMs = 5000;
    TasPhase phase = TasPhase::Starting;
    std::string levelId;
    RunCategory category = RunCategory::AnyPercent;
    int64_t elapsedMs = 0;
    int64_t explored = 0;
    int64_t seedMs = 0;
    int64_t bestMs = 0;
    int64_t candidateMs = 0;
    int improvements = 0;
    int64_t bestElapsedMs = 0;  // when bestMs was verified (elapsedMs then)
    int64_t bestExplored = 0;   // explored then
    int round = 0;
    int threads = 0;
    int section = 0, sections = 0;
    /// The round's window (TasAttemptWindow::focusFirst): 0 the whole level (and older files).
    int focusFirst = 0, focusLast = 0;
    std::vector<TasCheckpoint> checkpoints;  // the level's checkpoints the windows count (CP1 first)
    /// 2.99: the splits of bestMs (tasSplitsFromJson), where its gain came from ("beam", "guide",
    /// "splice", "polish"; empty: the seed run, or before 2.99) and whether a candidate
    /// (candidateMs) is being verified now (cosmic_tas verifies each one at once, on a thread).
    std::vector<int64_t> bestSplits;
    std::string bestSource;
    bool verifying = false;
    /// The players' runs that guide the search (--guide): whose, their time when they finish the
    /// category (0: not), their splits — the references of the curve's checkpoints.
    struct Reference {
        std::string player;
        int64_t timeMs = 0;
        std::vector<int64_t> splits;
        /// A run of an older version of the level (only its route guides): its times say so, part
        /// of a gap may come from the level's changes, not from the play.
        bool oldVersion = false;
        bool operator==(const Reference&) const = default;
    };
    static constexpr size_t kMaxReferences = 8;
    std::vector<Reference> guides;
    int64_t sequence = 0;
    std::string message;
    std::vector<TasAttemptWindow> windows;  // the last ones, oldest first
    std::vector<TasStrategy> strategies;    // the portfolio's arms (empty: none)
    /// 2.101: the TAS's mind (--director): its thoughts (oldest first), the essayeurs, the memory.
    bool director = false;
    std::vector<TasThought> thoughts;
    std::vector<TasWorker> workers;
    int64_t memorySize = 0;
    std::vector<TasMemoryEntry> memoryTop;
    /// 2.104 (docs/TAS.md « La carte du TAS »): the splits of the run it started from (seedMs), the
    /// anchor points of the trajectories (the current best run's first), the census of the best run
    /// now (every place the trajectories search, searched or not) and per section, the advice
    /// given (« Conseiller l'IA »), the memory's entries of this level (where they were learned),
    /// and the sequence of the runs' paths file (tasRunsFileFor: the best run's and the start run's
    /// ways; 0: none written).
    std::vector<int64_t> seedSplits;
    std::vector<TasAnchor> anchors;
    std::vector<TasSpot> spots;
    std::vector<TasSectionSpots> sectionSpots;
    std::vector<TasAdviceState> advice;
    std::vector<TasMemoryEntry> memoryHere;
    int64_t runsSequence = 0;
    /// 2.109: the leading candidate, the best time of each section (the theoretical potential).
    TasCandidate candidate;
    std::vector<TasSectionBest> sectionBests;
    std::optional<TasValue> value;  // the TAS's network (absent: none)

    // 2.111 (a block of its own; all optional): each section's theoretical time and diagnostic, their sum,
    // the search's efficiency, the essayeurs' allocation among the sections.
    std::vector<TasSectionTheory> sectionTheory;
    int64_t theoreticalTotalMs = 0;
    TasSearchStats search;
    std::vector<TasAllocation> allocation;
    /// 2.113: the attempts made in each section so far (the beam's, from the first phase on: a section the beam has
    /// searched is never « pas encore essayée »; the others' when their window is one section), section 1 first.
    std::vector<int64_t> sectionTries;
    /// 2.114 (a block of its own, optional): the assembly of the best sections.
    TasAssembly assembly;

    /// The process is done (stopped or failed): nothing more will be written.
    bool finished() const { return phase == TasPhase::Stopped || phase == TasPhase::Failed; }
    /// The best time known this session (a run not verified yet counts only once verified).
    int64_t bestKnownMs() const { return bestMs; }

    Json toJson() const;
    /// Nullopt (and why) for anything but a progress file of this format: numbers are clamped to
    /// be non-negative, an unknown phase or category refuses it.
    static std::optional<TasProgress> fromJson(const Json& j, std::string* error = nullptr);
    static std::optional<TasProgress> parse(const std::string& text, std::string* error = nullptr);
};

/// 2.104: the way a run goes (Nova's feet every `step` frames from the load) and where its sections
/// end (frames, the section's end: CP1 first, the exit last).
struct TasRunPath {
    static constexpr size_t kMaxPoints = 6000;
    int64_t timeMs = 0;
    int frames = 0;
    int step = 4;
    TasPath pts;
    std::vector<int> ends;
    bool empty() const { return pts.size() < 4; }
    /// Feet at frame `f` (interpolated between the samples).
    struct Pt {
        float x = 0.0f, y = 0.0f;
    };
    Pt at(int f) const;
    Json toJson() const;
    static std::optional<TasRunPath> fromJson(const Json& j);
};
/// 2.104: the runs' paths file of a training (written by cosmic_tas when its best run changes, read by
/// the game on a thread: the map of ADMINISTRATION › TAS), next to its progress file.
struct TasRuns {
    int64_t sequence = 0;     // the progress file's runsSequence when it was written
    TasRunPath best, start;   // the best run now, the run the training started from
    Json toJson() const;
    static std::optional<TasRuns> parse(const std::string& text);
};
inline constexpr const char* kTasRunsFormat = "cosmic.tas.runs";
/// « X.progress.json » → « X.progress.runs.json ».
fs::path tasRunsFileFor(const fs::path& progressFile);

}  // namespace cosmic
