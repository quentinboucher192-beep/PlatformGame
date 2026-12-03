#pragma once

// The training of the TAS's network (docs/TAS.md « Le réseau de neurones »): offline
// (`cosmic_tas <niveau> <catégorie> --train-value`) or online, on a thread of its own at the lowest
// priority, while a training of the machine's runs searches (--value, --value-learn).
//
// ValueSystem holds one level and category: its network and its data (ValueData.h) in two files
// next to the TAS's memory (<user dir>/tas/value/<niveau>.<CATÉGORIE>.cvnet / .cvdata), versioned
// with the level's hash, the simulation and the features (another version: it starts again); the
// runs offered to it (verified runs, the search's arrivals with the finish they give), played in a
// world of its own and cut into labelled situations; the network trained on them a few epochs at a
// time, its error measured on the runs held out (MAE and p90, in ms), published to the search's
// guide (ValueGuide.h) and to the progress file (TasProgress::value).

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "engine/core/Paths.h"
#include "game/gameplay/InputFrame.h"
#include "game/online/OnlineTypes.h"
#include "game/tas/TasProgress.h"
#include "tools/tas/Value.h"
#include "tools/tas/ValueData.h"

namespace cosmic {
class ContentDatabase;
struct LevelData;
}  // namespace cosmic

namespace cosmic::tas {

class Course;
class Sim;
class ValueFeatures;
class ValueGuide;

/// The error of a network over situations: their count, the mean absolute error and its 90th
/// percentile (ms), the mean signed error (ms: positive, it expects more time than the run took).
struct ValueError {
    size_t n = 0;
    double maeMs = 0.0, p90Ms = 0.0, biasMs = 0.0;
};
ValueError valueError(const Mlp& net, const ValueDataset& data, const std::vector<uint32_t>& rows);
/// The same over the (features, label) pairs given.
ValueError valueError(const Mlp& net, const std::vector<float>& x, const std::vector<float>& y);

struct ValueTrainOptions {
    int epochs = 4;
    int newEpochs = 20;  // at least, for a network just made
    size_t batch = 128;
    AdamOptions adam;
    /// The labels are the time ONE run took from a state, slow runs included: the network aims at their lower
    /// quartile (the time the good runs took), not at their mean (docs/TAS.md « Le réseau de neurones »).
    float quantile = 0.25f;
    uint64_t seed = 1;
    std::vector<int> hidden = {96, 96};
    double maxSeconds = 1.0e9;                // stops after the epoch that passes it
    const std::atomic<bool>* stop = nullptr;  // stops between two batches
};

/// What a training did: the situations (training and validation rows, distinct runs), the
/// epochs, the time, the last epoch's loss, the error on the held-out runs (0: none held out).
struct ValueReport {
    size_t samples = 0, trainRows = 0, validationRows = 0, runs = 0;
    int epochs = 0;
    double seconds = 0.0;
    float loss = 0.0f;
    bool made = false;  // a new network (none before, or its data grown fourfold)
    ValueError validation;
};
/// A network is made again when its training rows have grown this many times since its scales were fitted.
inline constexpr uint64_t kRefitGrowth = 4;

/// `o.epochs` passes of Adam over the training rows of `data` (the held-out runs apart), the
/// batches in an order drawn from `o.seed`. `net` is made (fitted to the data's scales) when it is
/// empty or of another input count; otherwise it goes on from where it is.
ValueReport trainValue(Mlp& net, const ValueDataset& data, const ValueTrainOptions& o, const std::function<void(int epoch, float loss)>& onEpoch = {});

class ValueSystem {
public:
    struct Setup {
        const ContentDatabase* content = nullptr;
        const LevelData* level = nullptr;
        RunCategory category = RunCategory::AnyPercent;
        std::string levelId, levelHash;
        fs::path dir;  // ValueSystem::dirFor(<user dir>)
        uint64_t seed = 1;
        std::function<void(const std::string&)> log;
    };
    /// What the progress file says of it (TasProgress::value).
    struct Status {
        int64_t samples = 0, maeMs = 0, p90Ms = 0;
        std::string trainedAt;  // ISO; empty: never trained
    };
    static constexpr size_t kQueue = 48;            // runs waiting to be played (the oldest arrival dropped beyond)
    static constexpr size_t kTrainEvery = 2000;     // new situations before the learner trains again
    static constexpr double kTrainSeconds = 45.0;   // at most, a training of the learner (its epochs)
    static constexpr double kSaveSeconds = 120.0;   // between two saves of the learner

    explicit ValueSystem(const Setup& s);
    ~ValueSystem();
    ValueSystem(const ValueSystem&) = delete;
    ValueSystem& operator=(const ValueSystem&) = delete;

    static fs::path dirFor(const fs::path& userDir) { return userDir / "tas" / "value"; }
    static fs::path modelFileFor(const fs::path& dir, const std::string& level, RunCategory c);
    static fs::path dataFileFor(const fs::path& dir, const std::string& level, RunCategory c);
    fs::path modelFile() const { return modelFileFor(setup_.dir, setup_.levelId, setup_.category); }
    fs::path dataFile() const { return dataFileFor(setup_.dir, setup_.levelId, setup_.category); }

    /// The network and its data from their files, when they are of this level's version, simulation
    /// and features (else nothing: they will be replaced). What it read, said.
    void load();
    bool save();
    /// Forget both (--value-fresh).
    void reset();
    /// A new network at the next training, on the data kept (--value-refit).
    void forgetNetwork();

    ValueGuide& guide() { return *guide_; }
    const ValueFeatures& features() const { return *fx_; }
    const Course& course() const { return *course_; }
    Sim& sim() { return *sim_; }
    /// The network now (none before the first training).
    std::shared_ptr<const Mlp> model() const;
    Status status() const;

    /// Runs to learn from (any thread; copied, played later by the learner or ingest()): a run from
    /// the load to the exit (its own time is the label), and a run to a section's end with the
    /// finish it gives (`weight` < 1 when it is only estimated) — its situations from where it leaves
    /// the best run (setBest) on.
    void offerWhole(const std::vector<InputFrame>& run, float weight = 1.0f);
    void offerPartial(const std::vector<InputFrame>& run, float finish, float weight);
    void setBest(const std::vector<InputFrame>& best);

    /// The learner, on a thread of its own at the lowest priority: plays the runs offered, trains every
    /// kTrainEvery new situations (or after a minute and a half with some), publishes the network,
    /// saves the files every kSaveSeconds and when it stops.
    void startLearning();
    void stop();
    bool learning() const { return thread_.joinable(); }

    /// This thread (offline, the tests): the runs waiting played now; the situations added.
    size_t ingest();
    /// This thread: `o.epochs` of training on the data, the network published (and its status).
    ValueReport train(const ValueTrainOptions& o, const std::function<void(int epoch, float loss)>& onEpoch = {});
    /// The network's error along `run` (from the load, every 8 frames, its own time at the exit):
    /// a held-out run (never added to the data).
    ValueError accuracyAlong(const std::vector<InputFrame>& run);
    const ValueDataset& data() const { return data_; }
    /// The log's line: its situations, its error, the states the search had it estimate and their cost.
    std::string summary() const;

private:
    struct Job {
        std::vector<InputFrame> run;
        float finish = -1.0f;
        float weight = 1.0f;
        bool whole = true;
    };
    size_t play(const Job& j);
    void loop();
    void say(const std::string& line) const;
    ValueKey key() const;

    Setup setup_;
    std::unique_ptr<Course> course_;
    std::unique_ptr<Sim> sim_;
    std::unique_ptr<ValueFeatures> fx_;
    std::unique_ptr<ValueGuide> guide_;
    ValueDataset data_;
    Mlp net_;  // the learner's (or the offline trainer's) working copy
    uint64_t jitter_ = 0;

    mutable std::mutex m_;  // the queue, the best run, the status
    std::condition_variable cv_;
    std::deque<Job> queue_;
    std::vector<InputFrame> best_;
    Status status_;
    std::atomic<bool> quit_{false};
    std::thread thread_;
    std::mutex work_;  // the data and the working network (the learner, or this thread)
};

struct SearchOptions;

/// cosmic_tas's flags of the network: `use` (--value: it guides the search), `learn` (--value or --value-learn,
/// without --no-value-learn: it learns online). The system for the pair — none when nothing is asked and the pair
/// has no network yet —, read from its files, its hooks put in `opt` (the guide; the arrivals and the window's ends
/// offered to it), the seed run offered first, its learner started.
std::unique_ptr<ValueSystem> attachValue(SearchOptions& opt, const ValueSystem::Setup& s, bool use, bool learn);
/// What the progress file says of it.
TasValue valueStatusOf(const ValueSystem& s);
/// `cosmic_tas <niveau> <catégorie> --train-value` (offline): the runs given (--value-run, --seed-replay, several)
/// added to the pair's data, `--value-epochs` epochs (30) of training, the error on the held-out runs and along each
/// --value-holdout run (never learned), the files saved. `--value-eval <replay>`: only the error along it.
/// `--value-fresh`: from nothing; `--value-refit`: a new network on the data kept; `--value-quantile q`: the
/// quantile the loss aims at (AdamOptions::quantile). The exit code.
int valueCommand(const std::vector<std::string>& args, const ValueSystem::Setup& s);

}  // namespace cosmic::tas
