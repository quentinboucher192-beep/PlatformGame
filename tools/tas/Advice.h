#pragma once

// 2.104 (docs/TAS.md « Conseiller l'IA »): the advice of the administrator, read from the file the game
// writes (game/tas/TasAdvice.h, `cosmic_tas --advice <file>`, polled every half second) and tested:
//
// * a TRAJECTORY advice (a frame on the map, words understood as constraints): the director gives it
//   one core, first, for its minutes; the trajectory optimizer (Trajectory.h) searches only the spots
//   of the best run inside its frame, and there only the variations the words allow (the jump, the
//   hold of each press, a slide, earlier or later, a power) — a grid of at most kMaxVariations a spot;
//   a faster run is offered like any other (verified by the normal replay playback before anything is
//   written);
// * a SPLICE advice (« raccorder la course de départ »): the run the training started from becomes a
//   guide of the next round's splice (section by section, the fastest way among the best run and its
//   guides, Search.cpp); the round under way ends at once for it.
// * 2.106, a TARGET advice (« tue le volant de gauche en premier », docs/TAS.md « Priorités dans une
//   arène »): a worker of its own (AdviceArm::tick) runs the beam over the section where that enemy's arena
//   is fought, from the best run's state, the enemy weighed as the words say (Target.h), on the core the
//   director gives it (the round's own search takes one core less meanwhile); a faster run is verified
//   like any other, the arena's outcome said in its thoughts.
// * 2.106, a RETRY advice (« Réessayer »): a usage of a configuration given up after three trainings
//   without a gain is tried again (its count reset in the memory the training keeps).
//
// Where each one stands goes to the progress file (TasAdviceState) and to the thoughts (« Conseil
// reçu… », « Conseil testé… »). Nothing of the file is trusted beyond its bounds (TasAdvice::fromJson).

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "game/online/OnlineTypes.h"
#include "game/tas/TasAdvice.h"
#include "game/tas/TasProgress.h"
#include "tools/tas/Strategy.h"
#include "tools/tas/Target.h"
#include "tools/tas/Trajectory.h"

namespace cosmic {
class ContentDatabase;
struct LevelData;
}  // namespace cosmic

namespace cosmic::tas {

class Sim;
class TrajectoryMemory;

/// The variations an advice allows at a spot (Maneuver, frames from the spot's start): `dir` its
/// direction, `event` the frame of the best run's takeoff (or loss) there, `keys` the powers ready
/// (their key and id), `pressRange` the trajectories' reach of a first press. 2.121: `base` the best
/// run's own maneuver there (spotManeuver; none: unknown): « garde le même saut » starts from it, a
/// shift (« 3 images plus tôt », « un peu plus tard ») counts from its press (else from `event`). The
/// negations take their maneuvers away (no slide, no second press, none of those powers' keys), an
/// order keeps only the variations that play the steps in it (tasAdviceOrderPlayable).
std::vector<Maneuver> adviceVariations(const TasAdvice& a, int8_t dir, int event, const std::vector<std::pair<int8_t, std::string>>& keys, int pressRange,
                                       const Maneuver* base = nullptr);
/// 2.121: whether `m` keeps to the advice's negations and order (`keys`: the power of each key).
bool adviceAllows(const TasAdvice& a, const Maneuver& m, const std::vector<std::pair<int8_t, std::string>>& keys);
inline constexpr size_t kMaxVariations = 1500;
/// A Maneuver as the progress file says it (the power of its key: `power`).
TasManeuver tasManeuverOf(const Maneuver& m, const std::string& power);
/// 2.104: a configuration of the memory searched again more widely around its maneuver `base` (« On
/// peut aller plus vite ici »): the holds from half to one and a half, the press earlier and later, a
/// slide before it, the powers ready (a dash…); at most kMaxVariations.
std::vector<Maneuver> configVariations(const Maneuver& base, int8_t dir, const std::vector<std::pair<int8_t, std::string>>& keys, int pressRange);

class AdviceBoard {
public:
    explicit AdviceBoard(std::filesystem::path file = {});
    /// The file read again when it changed (the progress writer's thread): new advice queued.
    void poll();
    /// Given directly (the tests).
    void add(const TasAdvice& a);

    /// A trajectory advice waits for its core (queued or testing, not done): the director gives it one.
    bool wantsCore() const;
    /// The one to test now (the oldest not done).
    std::optional<TasAdvice> current() const;
    /// Its progress (the arm's slices).
    void planned(int id, int spots, int64_t remaining);
    void played(int id, int64_t n);
    void spotDone(int id, const TrajectorySpot& s);
    void found(int id, int64_t clockMs, int64_t gainMs);
    void spent(int id, int64_t cpuMs);
    /// Done: every variation played, or its minutes spent, or nothing to try (`why`).
    void finish(int id, const std::string& why = {});
    bool done(int id) const;

    /// 2.104: an improved configuration to apply where the best run uses its older maneuver (the
    /// tool's own advice, at the start of a training): its key, the spot's frame, its number, the gain
    /// of its improvement (ms). Returns its id.
    int addApply(uint64_t config, int frame, int number, int64_t improvedMs);
    /// What to do when a Forget advice comes (the memory), when an advice is done (an Apply: the usage resolved),
    /// when the run it found has its verdict (2.106: an Apply's usage resolved only by a run kept), when a
    /// Retry advice comes (2.106: the usage's count reset).
    std::function<void(uint64_t config)> forget;
    std::function<void(const TasAdvice& a, const TasAdviceState& st)> onDone;
    std::function<void(const TasAdvice& a, const TasAdviceState& st)> onVerdict;
    std::function<void(const TasAdvice& a)> retry;
    /// 2.109: « − / + essayeurs »: the essayeurs wanted (applied by the training at once: its round ends).
    std::function<void(int threads)> onThreads;
    /// 2.106: a Target advice's worker started (the best run's arena: `before`), and done.
    void targetStarted(int id, const ArenaStudy& before, float bestClock);
    void targetDone(int id, const TargetOutcome& r);
    /// A splice advice waiting for the next round (taken once); `roundBreak` set while one waits.
    std::optional<TasAdvice> takeSplice();
    void spliced(int id, int64_t clockMs, int64_t gainMs);
    /// 2.106: a Focus advice (« Concentrer les essayeurs ici ») waiting for the next round (taken once), and
    /// its round done (what it gained).
    std::optional<TasAdvice> takeFocus();
    void focused(int id, int64_t gainMs);
    std::atomic<bool> roundBreak{false};

    /// A run verified (or refused) by the writer: the advice that found it says so.
    void verdict(const std::string& source, int64_t clockMs, const std::string& v);

    std::vector<TasAdviceState> states() const;
    std::function<void(const Thought&)> think;

private:
    struct Entry {
        TasAdvice spec;
        TasAdviceState st;
        bool announced = false;
        int64_t spotsLeft = 0;
        int number = 0;  // an Apply: the configuration's number
        bool verdictSaid = false;
    };
    int applies_ = 0;
    std::vector<int> threadsSeen_;  // the Threads commands applied (each once; never kept as advice)
    Entry* find(int id);
    const Entry* find(int id) const;
    std::filesystem::path file_;
    std::filesystem::file_time_type seen_{};
    uintmax_t seenSize_ = 0;
    mutable std::mutex m_;
    std::vector<Entry> entries_;
};

/// The advice's strategy of the portfolio (Portfolio::kAdvice): a slice of the advice under test on
/// the cores the director gives it, with its own trajectory optimizer (its own memo of spots).
class AdviceArm {
public:
    AdviceArm(AdviceBoard& board, const TrajectoryOptimizer::Options& base, TrajectoryMemory* memory = nullptr);
    ~AdviceArm();
    void run(const std::vector<Sim*>& sims, const Slice& slice);
    /// Every spot the advice searched (the map), from any thread.
    std::vector<TrajectorySpot> spots() const;

    /// 2.106: what a Target advice's worker needs from the training: the level, the best run now (verified)
    /// and its time, the verification of a faster run, the log, whether the training stops.
    struct TargetEnv {
        const ContentDatabase* content = nullptr;
        const LevelData* level = nullptr;
        RunCategory category = RunCategory::AnyPercent;
        std::function<std::vector<InputFrame>()> best;
        std::function<void(const std::vector<InputFrame>& run, float clock)> submit;
        std::function<void(const std::string&)> log;
        std::function<bool()> stopped;
        /// An arrival of the advice earlier at the arena's section end that does not re-join the best run: the
        /// director's branch carries it to the finish (Slice::onLead).
        std::function<void(const std::vector<InputFrame>& prefix, size_t through, float lead, const std::string& how)> onLead;
        uint64_t seed = 1;
        int beam = 24;
    };
    void setTargetEnv(TargetEnv env);
    /// The progress writer's thread, every half second: the current Target advice's worker started (a core
    /// of its own), its attempts counted, its end said (AdviceBoard::targetDone).
    void tick();
    /// A Target advice's worker runs now (the round's own search takes one core less).
    bool working() const;
    /// The worker stopped and joined (before the training's verifier stops).
    void stopWorkers();

private:
    struct TargetJob;
    std::unique_ptr<TargetJob> target_;
    std::optional<TargetEnv> env_;
    std::atomic<bool> stop_{false};

    AdviceBoard& board_;
    TrajectoryOptimizer::Options base_;
    TrajectoryMemory* memory_ = nullptr;
    struct Run {
        TrajectoryAdvice advice;
        std::unique_ptr<TrajectoryOptimizer> opt;
        int64_t cpuMs = 0;
        bool planned = false;
    };
    std::map<int, Run> runs_;
    mutable std::mutex m_;
};

}  // namespace cosmic::tas
