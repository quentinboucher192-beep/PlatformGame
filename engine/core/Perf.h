#pragma once

// The performance monitor (docs/PERFORMANCE.md): always on, at a negligible cost.
//
// The main thread marks each frame (tick), the time spent in each phase of the loop (events,
// simulation, update, render, presentation, wait of the frame cap) and the costly actions it runs
// (PERF_SCOPE("Chargement du niveau"): a level loaded, a scene switched, a save written, a replay
// read, the answers of the server handled...). From them it keeps, without any allocation nor lock
// while the game runs (fixed rings and tables, written by the main thread only):
//   · the frames: their count, average, a histogram (1 % low, 0.1 % low), the worst ones with the
//     action that caused them, the hitches (≥ kHitchMs) and the stalls (≥ kStallMs);
//   · the actions by name: count, total, worst, how many were slow (≥ kSlowMs) or blocking
//     (≥ kBlockingMs) and where (scene, level) — « Ne bloque jamais le thread principal » made visible;
//   · a timeline of the session (each second: average and worst frame), the last frames, and the
//     breadcrumbs (scene switches, levels, slow actions) a hang or crash report tells.
// A snapshot of all this becomes a report (engine/core/Reports.h, PerfReport.h). The watchdog
// (Watchdog.h) and the crash handler (CrashGuard.h) read the main thread's state from another
// thread or a signal handler: what they read is atomic (the scope names are string literals).
//
// Scope names are string literals in French (translated when the report is shown): never a string
// built at run time. Off the main thread (workers, the machine's search, the tests' rigs that do not
// declare it) the scopes do nothing.

#include <atomic>
#include <cstdint>
#include <string>
#include <string_view>
#include <typeinfo>
#include <vector>

#include "engine/core/FrameHistory.h"

namespace cosmic::perf {

/// Monotonic clock, nanoseconds.
uint64_t nowNs();

/// An action at least this long is « lente » (about one picture at 120 Hz).
inline constexpr float kSlowMs = 8.0f;
/// An action at least this long blocks the game visibly (« bloquante »).
inline constexpr float kBlockingMs = 50.0f;
/// A frame at least this long is a hitch (« saccade »).
inline constexpr float kHitchMs = 50.0f;
/// A frame at least this long is a stall (« arrêt »).
inline constexpr float kStallMs = 250.0f;
/// 2.226: a frame of a minute or more is the computer asleep (or the game suspended), not a slow game: counted apart.
inline constexpr float kPauseMs = 60'000.0f;
/// The first seconds of a session (the game starting) are not held against it (Snapshot::noteworthy).
inline constexpr double kStartupGraceS = 5.0;
/// Hitches after the start that make a session worth a « lenteur » report (or a single stall).
inline constexpr int kNoteworthyHitches = 3;
/// 2.237: a second of fewer frames than this is a « very slow » second (Monitor::lowSeconds)…
inline constexpr int kLowFps = 20;
/// …and this many of them in a row write a « lenteur » report during the game (diag::checkSustainedSlow), not only
/// at the end of the session: a game killed or crashed while it crawls still leaves its report.
inline constexpr int kLowFpsSeconds = 30;

enum class Phase : uint8_t { Events, Simulation, Update, Render, Present, Wait };
inline constexpr int kPhaseCount = 6;
/// The French name of a phase of the loop.
const char* phaseName(Phase p);

/// A short text of fixed capacity (no allocation), always NUL-terminated.
struct Label {
    char text[48] = {};
    void set(std::string_view s);
    std::string_view view() const { return text; }
};

/// What one action (one scope name) cost over the session.
struct ActionStat {
    const char* name = nullptr;
    uint64_t count = 0, slow = 0, blocking = 0;
    double totalMs = 0.0;
    float worstMs = 0.0f;
    double worstAtS = 0.0;  // seconds since the session's start
    Label worstScene, worstLevel;
};

/// 2.145: the part of « Rendu » no action measured (its own line among the actions: what the scenes draw outside the
/// measured parts), and the time of a frame spent outside the loop's phases (a hitch's culprit only).
inline constexpr const char* kRenderRest = "Rendu : partie non détaillée";
inline constexpr const char* kOutsidePhases = "Boucle : hors des phases";
/// 2.145: the commands of the frame given to the graphics card (SDL_FlushRenderer), apart from « Affichage à l'écran »,
/// which is then only the wait for the screen (the graphics card's work behind, the vertical sync).
inline constexpr const char* kRenderSubmit = "Rendu : envoi à la carte graphique";

/// A frame or an action worth telling: a hitch, a worst frame, a slow action.
struct Event {
    double atS = 0.0;
    float ms = 0.0f;
    const char* what = nullptr;  // the action (a hitch: the one that caused it; nullptr: none measured)
    float whatMs = 0.0f;
    Label scene, level;
    /// 2.145, a frame: the time of each phase of the loop, and the page faults of the game meanwhile (Windows: soft and
    /// hard together; Linux: both counts of getrusage) — a hitch caused by the system paging the game back in shows them.
    float phaseMs[kPhaseCount] = {};
    uint32_t pageFaults = 0;
};

struct Crumb {
    double atS = 0.0;
    std::string text;
};

/// A second of the session: its frames' average and worst.
struct Second {
    float avgMs = 0.0f, maxMs = 0.0f;
    uint32_t frames = 0;
};

/// Everything the monitor knows, copied (main thread) for a report.
struct Snapshot {
    double sessionS = 0.0;
    uint64_t frames = 0;
    double totalMs = 0.0;
    float worstMs = 0.0f;
    float p99Ms = 0.0f, p999Ms = 0.0f;  // the frame time of the 1 % (0.1 %) slowest frames
    uint64_t hitches = 0, stalls = 0;
    uint64_t pauses = 0;    // frames of kPauseMs or more: out of everything above
    double pausedMs = 0.0;
    uint64_t hiddenFrames = 0;  // 2.236.1: frames of a minimised window (slowed on purpose): out of everything above
    double hiddenMs = 0.0;
    double phaseAvgMs[kPhaseCount] = {};
    float phaseWorstMs[kPhaseCount] = {};
    std::vector<float> recent;       // the last frames (ms), oldest first
    std::vector<Second> timeline;    // the last seconds, oldest first
    std::vector<Event> worst;        // the worst frames, worst first
    std::vector<Event> hitchList;    // the last hitches, oldest first
    std::vector<Event> slowList;     // the last slow actions, oldest first
    std::vector<ActionStat> actions; // by name, merged (same text at several places), costliest first
    std::vector<Crumb> crumbs;       // oldest first
    std::string scene, level;
    double avgMs() const { return frames ? totalMs / static_cast<double>(frames) : 0.0; }
    double avgFps() const { return totalMs > 0.0 ? static_cast<double>(frames) * 1000.0 / totalMs : 0.0; }
    /// Worth a « lenteur » report at the end of the session: after its first seconds (the game
    /// starting), a stall or several hitches.
    bool noteworthy() const;
};

/// The frame time at quantile `q` (0..1, e.g. 0.99) of a histogram of `n` bins of `binMs` each,
/// `overflow` frames beyond it (counted at `overflowMs`). 0 without frames.
float histogramQuantile(const uint32_t* bins, int n, float binMs, uint64_t overflow, float overflowMs, double q);
/// Among the actions measured during a frame (deepest last), the one that explains it: the deepest
/// whose duration is at least half the longest one's. -1 when there is none.
struct Candidate {
    const char* name = nullptr;
    int depth = 0;
    float ms = 0.0f;
};
int culpritOf(const Candidate* c, int n);

class Monitor {
public:
    static constexpr int kStack = 32;
    static constexpr int kRecent = 1200;
    static constexpr int kTimeline = 3600;
    static constexpr int kActions = 256;
    static constexpr int kEvents = 160;
    static constexpr int kWorst = 12;
    static constexpr int kCrumbs = 40;
    static constexpr int kBins = 2000;  // 0.1 ms each, up to 200 ms
    static constexpr float kBinMs = 0.1f;
    static constexpr int kCandidates = 24;
    static constexpr float kCandidateMs = 1.0f;

    Monitor();
    /// Everything forgotten; the session starts at `ns`.
    void reset(uint64_t ns);

    // --------------------------------------------- main thread only (no allocation, no lock)
    /// The start of a frame: the previous one (from the previous tick) is counted. 2.145: `pageFaults`, the process's
    /// page faults since its start (sysinfo::pageFaults; 0: unknown): a frame's are told with it.
    void tick(uint64_t ns, uint64_t pageFaults = 0);
    /// Time spent in a phase of the loop during the current frame.
    void addPhase(Phase p, uint64_t ns);
    /// 2.145 (PhaseScope): a phase of the loop ended after `ns`; the part of it no action measured becomes a culprit
    /// a hitch may have (its name: the phase's; « Rendu » : kRenderRest, also counted as an action).
    void endPhase(Phase p, uint64_t ns, uint64_t at);
    /// An action begins / ends (nested; the name: a string literal).
    void enter(const char* name, uint64_t ns);
    void leave(uint64_t ns);
    void setScene(std::string_view name, uint64_t ns);
    void setLevel(std::string_view id);
    /// 2.236.1: the window minimised (true) or shown again: its frames, slowed on purpose (kFpsBackground), are kept out
    /// of the frames, the averages and the hitches, as a pause is; one line in the events at each change.
    void setHidden(bool hidden, uint64_t ns);
    /// 2.237: the seconds in a row, up to the last one closed, of fewer than kLowFps frames (0 after a faster second,
    /// a pause or a minimised window); clearLowSeconds starts the count again.
    int lowSeconds() const { return lowSeconds_; }
    void clearLowSeconds() { lowSeconds_ = 0; }
    /// A line of the breadcrumbs (cut to its capacity).
    void crumb(std::string_view text, uint64_t ns);
    /// A copy of everything, for a report (allocates).
    Snapshot snapshot(uint64_t ns) const;

    // --------------------------------------- any thread (watchdog, crash handler): atomics only
    uint64_t lastTickNs() const { return lastTick_.load(std::memory_order_relaxed); }
    uint64_t startNs() const { return start_.load(std::memory_order_relaxed); }
    uint64_t frameCount() const { return frames_.load(std::memory_order_relaxed); }
    int depth() const;
    const char* stackName(int i) const;
    uint64_t stackStartNs(int i) const;
    /// The scene and level now (copied whole, never torn: retried while being written).
    void readContext(Label& scene, Label& level) const;
    /// The last `max` frames (ms), oldest first.
    std::vector<float> recentFrames(int max) const;
    /// The breadcrumbs, oldest first (an entry being written is skipped).
    std::vector<Crumb> recentCrumbs() const;
    /// 2.132: the same without allocation (a crash handler): fn(atS, text, user), oldest first.
    void forEachCrumb(void (*fn)(double atS, const char* text, void* user), void* user) const;

    /// 2.132: every frame since the launch, bounded (FrameHistory.h; main thread only).
    FrameHistory& history() { return history_; }
    const FrameHistory& history() const { return history_; }

private:
    struct Slot {  // an action of the table: its name and its stats
        const char* name = nullptr;
        ActionStat stat;
    };
    struct CrumbSlot {
        std::atomic<uint32_t> seq{0};
        std::atomic<uint64_t> atNs{0};
        char text[80] = {};
    };
    ActionStat* actionFor(const char* name);
    void pushEvent(Event* ring, int& head, int& size, const Event& e);
    void noteWorst(const Event& e);
    double secondsAt(uint64_t ns) const;

    std::atomic<uint64_t> start_{0};
    std::atomic<uint64_t> lastTick_{0};
    std::atomic<uint64_t> frames_{0};

    // The action stack (read by other threads).
    std::atomic<int> depth_{0};
    int overflow_ = 0;  // levels deeper than kStack (not stored)
    std::atomic<const char*> stackName_[kStack];
    std::atomic<uint64_t> stackStart_[kStack];

    // The context, written under a sequence number (odd: being written).
    std::atomic<uint32_t> ctxSeq_{0};
    char scene_[48] = {};
    char level_[48] = {};

    // Frames.
    double totalMs_ = 0.0;
    float worstMs_ = 0.0f;
    uint64_t hitches_ = 0, stalls_ = 0;
    uint64_t pauses_ = 0;
    double pausedMs_ = 0.0;
    bool hidden_ = false;
    uint64_t hiddenSince_ = 0, hiddenFrames_ = 0;
    double hiddenMs_ = 0.0;
    uint32_t bins_[kBins] = {};
    uint64_t overflowFrames_ = 0;
    double phaseTotalMs_[kPhaseCount] = {};
    float phaseWorstMs_[kPhaseCount] = {};
    uint64_t phaseNs_[kPhaseCount] = {};  // the current frame's
    std::atomic<float> recent_[kRecent];
    std::atomic<uint32_t> recentCount_{0};  // frames written (the next index: count % kRecent)
    Second timeline_[kTimeline];
    int timelineHead_ = 0, timelineSize_ = 0;
    uint64_t secondStart_ = 0;
    Second current_{};
    double currentSum_ = 0.0;
    int lowSeconds_ = 0;

    // The actions measured during the current frame (a hitch's culprit).
    Candidate candidates_[kCandidates];
    int candidateCount_ = 0;
    void addCandidate(const char* name, int depth, float ms);
    /// 2.145: an action's time counted (count, total, worst, slow ones) without the stack; `events`: a slow one is also
    /// listed among the slow actions (and a blocking one in the breadcrumbs).
    void record(const char* name, float ms, uint64_t t0, uint64_t end, int depth, bool events = true);
    // 2.145: what each level of the stack is (the index of a phase, -1: an action), the time the actions measured
    // directly inside each phase during this frame, and the actions outside any phase.
    int8_t stackPhase_[kStack] = {};
    uint64_t phaseChildNs_[kPhaseCount] = {};
    uint64_t outsideNs_ = 0;
    uint64_t lastFaults_ = 0;

    Slot actions_[kActions];
    int actionCount_ = 0;
    uint64_t droppedNames_ = 0;

    Event hitchRing_[kEvents];
    int hitchHead_ = 0, hitchSize_ = 0;
    Event slowRing_[kEvents];
    int slowHead_ = 0, slowSize_ = 0;
    Event worst_[kWorst];
    int worstSize_ = 0;

    CrumbSlot crumbs_[kCrumbs];
    std::atomic<uint32_t> crumbCount_{0};

    FrameHistory history_;
};

/// The game's monitor.
Monitor& monitor();

/// The calling thread becomes the main thread (the only one the scopes measure).
void setMainThread();
bool onMainThread();

/// An action measured while it lasts (main thread; elsewhere nothing).
class Scope {
public:
    explicit Scope(const char* name) noexcept : on_(onMainThread()) {
        if (on_) monitor().enter(name, nowNs());
    }
    ~Scope() {
        if (on_) monitor().leave(nowNs());
    }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;

private:
    bool on_;
};

/// A phase of the main loop: on the action stack (what a hang report shows) and counted apart.
class PhaseScope {
public:
    explicit PhaseScope(Phase p) noexcept;
    ~PhaseScope();
    PhaseScope(const PhaseScope&) = delete;
    PhaseScope& operator=(const PhaseScope&) = delete;

private:
    Phase phase_;
    uint64_t t0_ = 0;
    bool on_;
};

/// The main thread's context (scene, level) and its breadcrumbs.
void setScene(std::string_view name);
void setLevel(std::string_view id);
void crumb(std::string_view text);
/// The class name of a scene (« GameScene »), for its context.
std::string typeName(const std::type_info& t);

}  // namespace cosmic::perf

#define COSMIC_PERF_CAT2(a, b) a##b
#define COSMIC_PERF_CAT(a, b) COSMIC_PERF_CAT2(a, b)
/// Measures the enclosing block as the action `name` (a French string literal).
#define PERF_SCOPE(name) ::cosmic::perf::Scope COSMIC_PERF_CAT(cosmicPerfScope_, __LINE__)(name)
