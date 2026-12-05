#pragma once

// The search of the machine's runs (docs/TAS.md « La recherche »). One generic algorithm for every
// level and category: it plays the deterministic engine from savestates and keeps the fastest run
// it finds — never a proven optimum.
//
// * Sections: the run is searched section by section (checkpoint to checkpoint, then to the exit;
//   for 100 % the collectibles of the section first). Each thread runs its own beam (its own arena
//   world, its own random choices) from the same state; the best arrival of all of them (the
//   earliest, a lost heart counting as time lost) becomes the start of the next section.
// * The beam is synchronous in time: every state of a generation has played the same number of
//   steps; they are ranked by their progress (Course: the distance along the route, what the world
//   did on the way) and kept diverse (one per place and situation). When the progress stalls,
//   the beam widens, the moves get longer and more of them are tried.
// * Moves: a few steps of the inputs of a player — a direction, a jump held for a while, a second
//   jump, an attack, an interaction, the key of a power carried, Down or Up — and, when a power is
//   offered, each answer (leave it, or replace each slot).
// * Refinement: the run found is played again with each jump, dash, power or attack moved by one
//   or two steps, or dropped; a change is kept when the run still finishes the category, earlier
//   (or as early with fewer inputs).
// * A seed run (--seed-replay) is played first: when it finishes the category it is the run to
//   beat and it GUIDES the whole search (docs/TAS.md « La meilleure course guide la recherche »):
//   every section is offered its own frames for that section (by the section's index, and
//   realigned on Nova's position), played from the state the search is in — even after the run
//   found has left it; they join the beam. At each section's end, every good arrival is played on
//   with the rest of the seed run (realigned by a few steps): a faster finish is a faster run at
//   once, and the arrivals are ranked by the finish they give (estimated when they cannot re-join).
// * The planner (docs/TAS.md « Le planificateur », tools/tas/Planner.h): plans made in a light copy
//   of Nova's movement (BodySim: dashes, long jumps, wall jumps, energy) toward the section's end,
//   at its start and every few generations, played in the real world like the guide's frames;
//   their states join the beam only on their merit. --no-planner turns it off.
// * Rounds (a training, docs/TAS.md « Les tours »): the first searches the whole level; the next
//   ones search a WINDOW of one or two sections (WindowPlanner) — the seed run's sections before
//   kept exactly, after the window the run re-joins the seed run — in several passes, deeper each
//   time, so that every section gets deep searches over the rounds.

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "engine/core/Math.h"
#include "game/gameplay/InputFrame.h"
#include "game/online/OnlineTypes.h"
#include "tools/tas/Course.h"
#include "tools/tas/Planner.h"
#include "tools/tas/Route.h"

namespace cosmic {
class ContentDatabase;
class GameWorld;
struct LevelData;
}  // namespace cosmic

namespace cosmic::tas {

class Portfolio;
class Director;
class ValueGuide;

/// One attempt of the search, for the counts of a training (game/tas/TasProgress.h windows).
struct AttemptNote {
    bool finished = false;  // the exit reached, the category kept
    float clock = 0.0f;     // the level's clock then (s)
    int section = 0;        // did not finish: the section (0-based) of its furthest point
    float route = 0.0f;     // ... how far along the route (0..1)
    bool broke = false;     // ... it broke the category (a death, a blow in « Sans dégât »)
};

/// A checkpoint of the level reached by an attempt (the course's checkpoints in the order of the
/// route, CP1 first: the level's checkpoints a player's splits count), and the level's clock then.
struct Crossing {
    int checkpoint = 0;  // 0-based
    float clock = 0.0f;
};

// RouteHint (tools/tas/RouteHint.h): a point of a player's ROUTE (docs/TAS.md « Les guides », « Le tracé
// d'une ancienne version »): where Nova's feet were, at `clock` s, in a run of an older version of the
// level — its inputs no longer play the same, its path still says where a player went.

struct SearchOptions {
    RunCategory category = RunCategory::AnyPercent;
    double budgetSeconds = 30.0 * 60.0;
    int threads = 2;
    int beam = 24;              // states per thread and generation (it widens when stalled)
    uint64_t seed = 1;          // the random choices of the search
    std::vector<InputFrame> seedRun;  // --seed-replay: its inputs from the load
    int keepSeedSections = 0;         // the seed run's first sections taken as they are
    /// A round of a training after the first: only the sections windowFirst..windowLast (1-based)
    /// are searched, the seed run's sections before them kept exactly, the rest re-joining the
    /// seed run. 0: the whole level. Only with a seed run that finishes the category.
    int windowFirst = 0, windowLast = 0;
    bool refine = true;  // the refinement of the run found (a window round: from the window on)
    /// 2.113: a round over the whole level that finds the first run (no seed run that finishes): its refinement lasts
    /// this long at most, then the round ends (negative: to the end of the budget). In a training the next rounds
    /// improve the run section by section; a long refinement of a run just found gains little (sylvanox_01: 75 ms in
    /// 9 minutes).
    double firstRefineSeconds = -1.0;
    /// 2.113: the moves that hold the key of a power charged by holding it (chargedKeys); --no-charge-moves: off (the A/B).
    bool chargeMoves = true;
    /// 2.113: a round over the whole level without a run that finishes (the first phase): each section may take the rest
    /// of the round instead of three shares of it (a section cut there was searched again from its start at the next
    /// round: sylvanox_03's arena of 12 down to 2 when cut, never finished in four rounds). Off by default (the A/B: docs/TAS.md « le diagnostic »); --whole-round-sections.
    bool wholeRoundSections = false;
    /// The planner (docs/TAS.md « Le planificateur »): plans in BodySim offered to the beams as one
    /// more source of candidates, at each section's start and every `plannerEvery` generations
    /// (--no-planner: off, for A/B tests).
    bool planner = true;
    int plannerEvery = 8;
    /// Phase leads (docs/TAS.md « Le réalignement de phase »): when the run is early on the best run
    /// (or a guide) at a section's start, that source's frames for the section are also offered
    /// after the wait that takes them furthest along their path (--no-phase-leads: off).
    bool phaseLeads = true;
    PlanBudget plannerBudget;
    /// The whole level only: the run's first frames taken as they are (it goes on from the section
    /// they end in) — a run that has already left the seed run (the tests of the guidance).
    std::vector<InputFrame> startRun;
    std::function<void(const std::vector<InputFrame>&)> onSection;  // the run so far, after each section
    /// 2.115 (Assembly.h, the search from an early prefix): the whole level only — after each section (0-based) and the
    /// clock its winner ends it at, false ends the search there (the whole runs it re-joined are offered already).
    std::function<bool(size_t section, float clock)> keepOn;
    /// ... and the sections it may search at most (1-based, the last; 0: to the exit): the budget is shared out over them only.
    int lastSection = 0;
    std::function<void(const std::string&)> log;
    // A training from the game (docs/TAS.md « Entraînement depuis ADMINISTRATION »): stopped from
    // outside (the search ends as soon as it can, with the best run it has), its attempts counted
    // as they go, and the clock of each better run that finishes the category (before its
    // verification), from the search's threads.
    const std::atomic<bool>* stopRequested = nullptr;
    /// 2.104: the round ends as soon as it can (an advice that waits for the next round: Advice.h).
    const std::atomic<bool>* roundEnd = nullptr;
    std::atomic<int64_t>* exploredTotal = nullptr;
    std::function<void(float clock)> onBest;
    /// The attempts as they go, by batches (one generation of a beam, one refinement, the re-joins
    /// of a section), from the search's threads, with the checkpoints they reached; and each
    /// stage: a section starts (1-based, of `sections`), or 0: whole runs refined.
    std::function<void(const AttemptNote* notes, size_t n, const Crossing* crossings, size_t m)> onAttempts;
    std::function<void(int section, int sections)> onStage;
    /// The portfolio of strategies (tools/tas/Portfolio.h, docs/TAS.md « Le portefeuille »): with a
    /// best run, the round is cut into slices that its bandit gives to the beam's passes, Go-Explore,
    /// the timing polish, the refinement or an arm registered; branch-and-bound in the beam. None:
    /// the search as before. Lives as long as the process (like WindowPlanner).
    Portfolio* portfolio = nullptr;
    /// The mind of the TAS (tools/tas/Director.h, docs/TAS.md « L'IA du TAS »): with a portfolio, it
    /// plans the slices after the beam's part of a round — strategies side by side, each on its
    /// own cores — and says why. None: the bandit alone, one strategy on every core.
    Director* director = nullptr;
    /// 2.113 (what the screens show of the beam): the director's essayeur of this search's first thread (its threads
    /// are the essayeurs firstWorker.. firstWorker + threads - 1): each one's attempts (Director::counted), the section
    /// it searches now (Director::stage), what it plays now (Director::live: its way, a few times a second). A search
    /// without a portfolio (a section searched beside the front) uses the director only for that, never for its plans.
    int firstWorker = 0;
    /// 2.113: the attempts of the search in each section (0-based; `sectionTriesCount` of them), whoever made them.
    std::atomic<int64_t>* sectionTries = nullptr;
    int sectionTriesCount = 0;
    /// An early arrival that does not carry to the exit (Slice::onLead): a branch may commit to it.
    std::function<void(const std::vector<InputFrame>& prefix, size_t through, float lead, const std::string& how)> onLead;
    /// Each faster whole run the search holds (played from the load, before its verification), from
    /// the search's threads: cosmic_tas verifies it at once on a thread of its own (docs/TAS.md
    /// « Vérification au fil de l'eau »). Keep it short: copy and return.
    /// `source`: where the gain came from ("beam", "guide", "splice", "polish": the refinement).
    std::function<void(const std::vector<InputFrame>& run, float clock, const std::string& source)> onRun;
    /// Other runs of this level that GUIDE the search (docs/TAS.md « Les guides »): a player's
    /// runs (the PB of this computer, records of Cosmic Online), exact replays of this version of
    /// the level, their inputs from the load. Like the best run, each one's frames are offered to
    /// every section (by the section's index and realigned on Nova's position), every arrival is
    /// re-joined into each of them, and — `splice` — a run is first assembled section by section
    /// from the fastest way among the best run and the guides (a « somme des meilleurs segments »
    /// that really plays), kept when it finishes faster.
    std::vector<std::vector<InputFrame>> guides;
    bool splice = true;
    /// Routes of players' runs of older versions of the level (never their inputs): at every
    /// generation of a section, besides its own selection, the beam keeps the states that follow
    /// one of them the furthest (within kRouteRadius px of a point of it), so that today's inputs
    /// that take the player's way are searched under today's rules. The planner aims along them too.
    std::vector<RouteHint> routeHints;
    static constexpr float kRouteRadius = 24.0f;
    /// 2.106 (docs/TAS.md « Priorités dans une arène »): the enemies an advice gives a priority (the course
    /// weighs them, Course::setTargets); none: every enemy of an arena alike.
    std::vector<TargetPriority> targets;
    /// A window round: each pass's best ways through the window's last section (8 at most, the best finish
    /// first: the run from the load to the section's end, the finish it gives — measured: re-joined to the
    /// exit; else estimated).
    std::function<void(const std::vector<InputFrame>& run, float finish, bool measured)> onWindowEnd;
    /// 2.109 (docs/TAS.md « Meilleure course »): the arrivals at a section's end (the run from the load through
    /// `sections` sections, the clock there, the finish it gives — estimated when it does not re-join —, where its
    /// way came from), the best estimated ones of each section (the leading candidate); and every arrival's time
    /// over its section (from the section's start: the theoretical potential).
    std::function<void(const std::vector<InputFrame>& run, size_t sections, float clock, float finish, const std::string& source)> onArrival;
    std::function<void(size_t section, float seconds, const std::string& source)> onSectionTime;
    /// 2.111 (docs/TAS.md « La table de transposition »): a state of the beam reached again (the same
    /// digest at the same frame, or later) is dropped (tools/tas/Transposition.h); --no-tt: off.
    bool transpositions = true;
    /// 2.111: branch-and-bound without a portfolio (a search sharing the round on another section: Allocation.h),
    /// with this rule (Bound.h Pruner::Rule as an int); -1: the portfolio's, none without one.
    int boundRule = -1;
    /// 2.111.1 (docs/TAS.md « Le plancher »): the floors of the 2.111 bound (every power of the level, +25 %) instead of
    /// each section's kit (--floor-2111: the A/B).
    bool floor2111 = false;
    /// 2.111: the search's counts as they go (pruned by each rule, duplicates dropped), for the progress file.
    std::atomic<int64_t>* prunedTotal = nullptr;
    std::atomic<int64_t>* duplicatesTotal = nullptr;
    /// The TAS's network (tools/tas/ValueGuide.h, --value): it orders the beam's candidates and gives more moves to
    /// the states it expects to finish earliest — never prunes. None: the search as before.
    const ValueGuide* value = nullptr;
    /// 2.118 (tools/tas/Wait.h, docs/TAS.md « Les attentes devant un mécanisme »): ways through a section where the best
    /// run waits before a mechanism, the key that opens it pressed earlier (its runs from the load). When the search is
    /// at that section's start in the very state their frames give there (the best run's own beginning), they are
    /// offered to its beam like the best run's frames (source "wait"): played on, their states kept at every
    /// generation, the beam branching from them (what follows the passage opened sooner is searched from there).
    struct WaitLead {
        int section = 0;  // 0-based
        std::vector<InputFrame> frames;
        std::string source = "wait";  // 2.119: "arena": the arena planner's fight from where the best run's doors close
    };
    std::vector<WaitLead> waitLeads;
    /// 2.119 (tools/tas/Arena.h, docs/TAS.md « Le planificateur d'arène »): when an arena is being fought (its doors
    /// closed), the fight controller's plans — one per order of the targets — played in the real world from the beam's
    /// best state that fights, the fastest ones offered to the beam as leads (source "arena"): their states join it on
    /// their merit. Every `arenaEvery` generations at most while the fight goes on (sooner when it changed); --no-arena: off
    /// (process-wide, arenaPlansByDefault: every search of the process — the round's, the assembly's, an advice's).
    static inline std::atomic<bool> arenaPlansByDefault{true};
    bool arenaPlans = arenaPlansByDefault.load();
    int arenaEvery = 6;
    /// 2.119: in an arena being fought, the beam's moves include the presses that hurt one of its enemies now (ArenaAim:
    /// the attack in reach, a shot aimed in one of the eight directions, a dash into one) instead of as many random ones;
    /// --no-arena: off (with the plans), --no-arena-moves: these alone off.
    static inline std::atomic<bool> arenaMovesByDefault{true};
    bool arenaMoves = arenaMovesByDefault.load();
    /// 2.120 (tools/tas/Platform.h, docs/TAS.md « Les plateformes et l'horloge des zones »): when the beam's best state is in
    /// or near a zone's moving platforms (their zone awake: they move on its clock), the boarding planner's plans through
    /// them — the platforms where that clock will put them, standing still allowed — played in the real world from it and
    /// offered to the beam as leads (source "platform"), on their merit; every `platformEvery` generations at most while it
    /// is there. OFF by default (process-wide, platformPlansByDefault): measured in docs/TAS.md (A/B), they did not win on
    /// average; --platforms turns them on.
    static inline std::atomic<bool> platformPlansByDefault{false};
    bool platformPlans = platformPlansByDefault.load();
    int platformEvery = 8;
    /// 2.123 (tools/tas/Route.h, docs/TAS.md « Le graphe de routes »): the route graph of the section (the places where
    /// Nova can stand, joined by the moves found by simulating her physics), its fastest itinerary from the beam's state —
    /// and the fastest through other floors — to the section's end, the planner's copy aimed at each floor of it in turn:
    /// those plans played in the real world and offered to the beam as leads (source "route"), on their merit. At the
    /// section's start, then every `routeEvery` generations from the beam's best state on the ground. Process-wide
    /// (routePlansByDefault): on in cosmic_tas (main.cpp, kRoutesByDefault: the A/B of docs/TAS.md), --no-routes turns it
    /// off; off for a search made elsewhere (the tests) unless set.
    static inline std::atomic<bool> routePlansByDefault{false};
    bool routePlans = routePlansByDefault.load();
    int routeEvery = 24;
};

/// 2.120: what the boarding planner did in a search (all threads).
struct PlatformStats {
    int64_t calls = 0;     // times it planned (a state of the beam near a zone's platforms)
    int64_t plans = 0;     // plans offered to the beam
    int64_t arriving = 0;  // ... that reach the section's end in the copy
    int64_t kept = 0;      // plans with a state the beam kept on its merit
    int64_t arrivals = 0;  // plans played to the section's end in the real game
    int64_t wins = 0;      // sections whose winner came from a plan
    int64_t steps = 0;     // BodySim steps
    double ms = 0.0;       // time it took
    void add(const PlatformStats& o) {
        calls += o.calls, plans += o.plans, arriving += o.arriving, kept += o.kept, arrivals += o.arrivals, wins += o.wins, steps += o.steps;
        ms += o.ms;
    }
};

/// 2.119: what the arena planner did in a search (all threads).
struct ArenaStats {
    int64_t calls = 0;     // times it planned (a state of the beam that fights)
    int64_t plans = 0;     // plans offered to the beam
    int64_t clearing = 0;  // ... that clear the arena in the real world
    int64_t kept = 0;      // plans with a state the beam kept on its merit
    int64_t arrivals = 0;  // plans played to the section's end
    int64_t wins = 0;      // sections whose winner came from a plan
    int64_t steps = 0;     // frames the controller simulated
    double ms = 0.0;       // time it took
    int64_t aimed = 0;     // aimed presses the beam tried (ArenaAim moves)
    void add(const ArenaStats& o) {
        calls += o.calls, plans += o.plans, clearing += o.clearing, kept += o.kept, arrivals += o.arrivals, wins += o.wins, steps += o.steps, aimed += o.aimed;
        ms += o.ms;
    }
};

struct SearchOutcome {
    bool found = false;
    std::vector<InputFrame> inputs;  // from the load to the exit
    float clock = 0.0f;              // the level's clock at the exit (s)
    int64_t explored = 0;            // attempts simulated (moves tried from a savestate)
    std::string why;                 // when nothing was found
    // What the search did (its log, the tests).
    int windowFirst = 0, windowLast = 0;  // the window searched (1-based); 0: the whole level
    size_t keptFrames = 0;                // the seed run's first frames kept exactly (a window round)
    int passes = 0;                       // a window round: its passes over the window
    int guidedSections = 0;               // sections searched with the seed run's frames offered while the run differed from it
    int guideArrivals = 0;                // ... and where they reached the section's end
    int rejoins = 0;                      // arrivals played on with the rest of the seed run that finished the category
    int guideSources = 0;                 // the guides studied (besides the best run)
    int splicedSections = 0;              // the splice: its sections taken from a guide (not the best run)
    int spliceWays = 0, spliceArrivals = 0, spliceJoined = 0;  // the splice: ways played, those that reached their section's end, those re-joined (measured)
    float spliceClock = -1.0f;            // the splice's run at the exit (negative: it did not finish)
    int64_t routeKept = 0;                // states kept in the beam because they follow a route hint
    std::string bestSource;               // where the best run kept came from ("beam", "guide", "splice", "polish"; empty: the seed run)
    /// Before the refinement, the run kept ended with the seed run's rest: inputs[rejoinAt..] are
    /// seedRun[rejoinSeedAt..] (the first one's presses and releases recomputed).
    bool rejoined = false;
    size_t rejoinAt = 0, rejoinSeedAt = 0;
    std::vector<InputFrame> beforeRefinement;  // the run kept before the refinement
    PlanStats planner;                         // what the planner did, all threads
    ArenaStats arena;                          // 2.119: what the arena planner did, all threads
    PlatformStats platform;                    // 2.120: what the boarding planner did, all threads
    RouteStats route;                          // 2.123: what the route planner did, all threads
    /// Arrivals EARLIER than the best run at a section's end that did not re-join it (their world
    /// out of phase for its next sections): the run from the load through that section, for the
    /// phase realignment (tools/tas/Phase.h, docs/TAS.md « Le réalignement de phase »). The earliest
    /// two of each section (as healthy or more), at least `kEarlyLead` s ahead.
    struct EarlyArrival {
        std::vector<InputFrame> run;
        size_t sections = 0;  // the sections it went through
        float clock = 0.0f, lead = 0.0f;
        int health = 0;
    };
    std::vector<EarlyArrival> early;
    static constexpr float kEarlyLead = 0.25f;
    /// 2.111: what branch-and-bound and the transposition table did (states dropped by the split rule,
    /// by the finish rule; duplicates dropped, keys looked up), and the theoretical time of each section
    /// (Bound.h FinishBound; empty without branch-and-bound).
    int64_t prunedSplit = 0, prunedFinish = 0, duplicates = 0, lookups = 0;
    std::vector<float> theoretical;
};

/// The length of a training's next round (docs/TAS.md « Les tours »): `roundSeconds` (--round) once the training has
/// a verified run; before it, each round that ended without one twice as long as the last (kMaxFirstRound at most),
/// whether or not it got through a section — a first section harder than its share of a round is never left
/// searched again with the same time. (Before 2.113 a round without a run doubled only when it had finished a
/// section, and the doubled length stayed after the first run: every later round as long as that first one.)
inline constexpr double kMaxFirstRound = 60.0 * 60.0;
double nextRoundSeconds(double roundSeconds, double lastSeconds, bool hasRun, bool lastFoundNothing);

/// The windows of a training's rounds (docs/TAS.md « Les tours »): from the second round, each
/// round searches one or two consecutive sections (one for a level of one or two sections). They
/// rotate over the whole level: the sections searched the longest ago first, those where a round
/// found a gain sooner again (a gain counts less each round that finds nothing there). Lives as
/// long as the process (cosmic_tas --until-stopped).
class WindowPlanner {
public:
    /// Rotate (2.98): windows of one or two sections rotating over the level. Frontier (2.106, docs/TAS.md « Le
    /// front »): every essayeur on the same section — the earliest that still has potential — from the best run
    /// now: a round that gains there keeps the front there (at most kStay rounds in a row), one that gains nothing
    /// moves it to the next section; past the last one, a new pass from the first (deeper).
    enum class Mode { Rotate, Frontier };
    static constexpr int kStay = 3;
    explicit WindowPlanner(int sections = 0, Mode mode = Mode::Rotate);
    int sections() const { return static_cast<int>(last_.size()); }
    int width() const { return mode_ == Mode::Frontier || sections() <= 2 ? 1 : 2; }
    Mode mode() const { return mode_; }
    /// The frontier (1-based) and the pass over the level (from 1).
    int front() const { return front_; }
    int pass() const { return pass_; }
    /// The window of `round` (1-based sections, first <= last); {0, 0} without sections.
    std::pair<int, int> next(int round) const;
    /// What a round did: the sections it searched (1-based; {0, 0}: the whole level), the time it
    /// gained (ms; 0: nothing faster).
    void done(int round, int first, int last, int64_t gainMs);
    /// The weight of past gains of a section (0-based; the tests, the log).
    double gainOf(int section) const { return section >= 0 && section < sections() ? gain_[static_cast<size_t>(section)] : 0.0; }

private:
    std::vector<int> last_;      // per section: the last round that searched it
    std::vector<double> gain_;   // per section: its recent gains (+1 per round that gained, halved per round that did not)
    Mode mode_ = Mode::Rotate;
    int front_ = 1, pass_ = 1, stay_ = 0;
};

/// The rest of `best` after its section `section` (0-based) played after `prefix`, realigned by a
/// few steps (the search's re-join, docs/TAS.md): the fastest that finishes the category.
struct Rejoin {
    bool found = false;
    float clock = 0.0f;
    std::vector<InputFrame> inputs;  // prefix, then best's rest from seedAt
    size_t seedAt = 0;
    int tried = 0;
};
Rejoin rejoinBest(const ContentDatabase& content, const LevelData& level, RunCategory category, const std::vector<InputFrame>& prefix,
                  const std::vector<InputFrame>& best, int section);
/// The frame index of `run` just after each section's end it reaches (the search's measure).
std::vector<size_t> sectionEndsOf(const ContentDatabase& content, const LevelData& level, RunCategory category, const std::vector<InputFrame>& run);

/// 2.113: the powers Nova carries that are charged by holding their key (a parameter « chargeTime » or « chargeMax »: the
/// charged shot, the charged boomerang): their key (an Action) and the frames of a full charge. The beam's moves held a
/// key 16 frames at most (48 when it stalls), less than a charge (0,25 s to start, 0,85 s full for the charged shot): a
/// receptor that only a charged shot lights (pyralis_04, « Tir chargé sur le récepteur, puis courez ») was never lit,
/// its section never finished. Now and then (every state when the beam stalls) a longer move holds such a key — the
/// least charge, a full one, a little more — and lets it go.
std::vector<std::pair<int8_t, uint8_t>> chargedKeys(const GameWorld& w);

/// The steps a player has to hold « confirm » before a cinematic is skipped (GameScene: 0.8 s).
constexpr int kSkipHoldSteps = 97;

/// The frame to send at a step: `want` unless a skippable cinematic plays — then nothing but
/// the skip, once it has been « held » kSkipHoldSteps steps (`cinematicSteps` counts them).
InputFrame playerFrame(const GameWorld& w, InputFrame want, int& cinematicSteps);

SearchOutcome search(const ContentDatabase& content, const LevelData& level, const SearchOptions& opt);

}  // namespace cosmic::tas
