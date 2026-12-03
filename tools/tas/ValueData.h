#pragma once

// The situations the network of the TAS learns from (docs/TAS.md « Le réseau de neurones »), one
// file per level and category, next to the TAS's memory (<user dir>/tas/value/):
//
// * a situation: the features of a state (tools/tas/Features.h), its label — the seconds the
//   level's clock still ran from there to the finish on a run that got there — a weight (a finish
//   only estimated weighs less) and the run it comes from (the held-out runs: the validation);
// * from every verified run (all its states), from the runs the search held that reach the finish,
//   and from the arrivals at a section's end, labelled through the finish they give (measured when
//   they re-join the best run, else estimated): their states from where they leave the best run;
// * bounded: a reservoir of kCapacity situations at most (a few MB per level), every new one kept
//   with a probability that never falls below kMinKeep (the recent runs, faster, keep coming in).
//
// The file says the level's hash, the simulation and the features' version it was made with: one
// of another level version, simulation or features is never read as this one (it starts again).

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "game/gameplay/InputFrame.h"
#include "tools/tas/Features.h"
#include "tools/tas/Value.h"

namespace cosmic::tas {

class Sim;

/// What a file of the network is for: the level and its version, the category, the simulation,
/// the features' version.
struct ValueKey {
    std::string level, levelHash, category;
    int simVersion = 0;
    int featureVersion = kFeatureVersion;
    void write(ByteWriter& w) const;
    /// Read and compared with this one.
    bool matches(ByteReader& r) const;
};

class ValueDataset {
public:
    static constexpr size_t kCapacity = 65536;  // about 20 MB with 76 features
    static constexpr float kMinKeep = 0.2f;
    static constexpr uint32_t kValidationEvery = 8;  // a run in eight is held out (by its id)

    explicit ValueDataset(int dim = kFeatureCount, size_t capacity = kCapacity, uint64_t seed = 1);
    int dim() const { return dim_; }
    size_t size() const { return y_.size(); }
    size_t capacity() const { return capacity_; }
    uint64_t seen() const { return seen_; }
    /// A situation: kept (the reservoir) or not.
    void add(const float* x, float label, float weight, uint32_t run);
    const float* x() const { return x_.data(); }
    const float* x(size_t i) const { return x_.data() + i * static_cast<size_t>(dim_); }
    const float* y() const { return y_.data(); }
    const float* w() const { return w_.data(); }
    float y(size_t i) const { return y_[i]; }
    uint32_t run(size_t i) const { return run_[i]; }
    /// Held out from the training (its run's id), for the validation error.
    static bool heldOut(uint32_t run) { return run % kValidationEvery == 3; }
    /// The rows of the training (`validation` false) or of the validation.
    std::vector<uint32_t> rows(bool validation) const;
    /// The runs it holds (distinct ids).
    size_t runs() const;

    std::vector<uint8_t> encode(const ValueKey& key) const;
    /// Nullopt: not a file of this format, or of another key.
    static std::optional<ValueDataset> decode(const std::vector<uint8_t>& bytes, const ValueKey& key);

private:
    int dim_;
    size_t capacity_;
    uint64_t seen_ = 0;
    ValueRng rng_;
    std::vector<float> x_, y_, w_;
    std::vector<uint32_t> run_;
};

/// The id of a run (its inputs): the same run, the same id.
uint32_t valueRunId(const std::vector<InputFrame>& run);

/// The situations of `run` (played from the load in `sim`): every `stride` frames from frame
/// `from`, labelled with `finish` − the clock (`finish` negative: the run's own clock at the exit,
/// nothing when it does not get there); none past the finish. Returns how many were added.
struct CollectOptions {
    size_t from = 0;
    float finish = -1.0f;
    float weight = 1.0f;
    int stride = 8;
    uint64_t jitter = 0;  // the first sample's offset (0..stride-1), so that runs are not all sampled alike
};
int collectRun(Sim& sim, const ValueFeatures& fx, const std::vector<InputFrame>& run, const CollectOptions& o, ValueDataset& data);

/// The first frame where `run` differs from `best` (their common beginning's length).
size_t divergence(const std::vector<InputFrame>& run, const std::vector<InputFrame>& best);

}  // namespace cosmic::tas
