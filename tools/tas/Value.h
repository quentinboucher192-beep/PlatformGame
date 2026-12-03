#pragma once

// The small neural network of the TAS (docs/TAS.md « Le réseau de neurones »): a multilayer
// perceptron, written here (no library), that learns the time still needed to the finish from a
// state of the game (tools/tas/Features.h). It only GUIDES the search (the order of the beam, the
// tries given to each state: tools/tas/ValueGuide.h); every run kept is still verified by the
// normal replay playback, so the network can never make a run faster than it is.
//
// * Float32, ReLU hidden layers (two or three, 64 to 128 units), one output; the inputs put on
//   one scale by their mean and standard deviation (Normalizer), the output by the labels' own.
// * Its first weights from a seed (ValueRng: splitmix64, the same everywhere): the same seed, the
//   same data and the same batches give the same network, bit for bit.
// * Adam on mini-batches, a Huber loss (a few wrong labels — estimated finishes — weigh less).
// * Saved as a few dozen kilobytes (encode / decode, little-endian), next to the TAS's memory.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace cosmic::tas {

/// The network's own random numbers (splitmix64): its first weights, the order of its batches,
/// the samples its data keeps. The same seed gives the same numbers on every computer.
class ValueRng {
public:
    explicit ValueRng(uint64_t seed = 1) : s_(seed) {}
    uint64_t next();
    /// [0, 1).
    float unit() { return static_cast<float>(next() >> 40) * (1.0f / 16777216.0f); }
    /// A standard normal number (Box-Muller).
    float normal();
    /// [0, n) (n > 0).
    uint64_t below(uint64_t n) { return n == 0 ? 0 : next() % n; }
    uint64_t state() const { return s_; }
    void setState(uint64_t s) { s_ = s; }

private:
    uint64_t s_;
};

/// Little-endian bytes: the files of the network and of its data.
struct ByteWriter {
    std::vector<uint8_t> out;
    void u8(uint8_t v) { out.push_back(v); }
    void u32(uint32_t v);
    void u64(uint64_t v);
    void i64(int64_t v) { u64(static_cast<uint64_t>(v)); }
    void f32(float v);
    void str(const std::string& s);
    void floats(const float* p, size_t n);
};
struct ByteReader {
    const uint8_t* p = nullptr;
    size_t n = 0, at = 0;
    bool ok = true;
    ByteReader(const uint8_t* data, size_t size) : p(data), n(size) {}
    bool need(size_t k);
    uint8_t u8();
    uint32_t u32();
    uint64_t u64();
    int64_t i64() { return static_cast<int64_t>(u64()); }
    float f32();
    /// A string of at most `max` bytes (longer: the reader fails).
    std::string str(size_t max = 4096);
    bool floats(float* dst, size_t count);
};

/// Each input on the same scale: (x − mean) × inv, inv = 1 / standard deviation (1 for an input
/// that never changes).
struct Normalizer {
    std::vector<float> mean, inv;
    /// From the rows `rows` of `x` (`dim` floats each).
    void fit(const float* x, size_t dim, const std::vector<uint32_t>& rows);
    size_t dim() const { return mean.size(); }
};

struct AdamOptions {
    float lr = 1.0e-3f;
    float beta1 = 0.9f, beta2 = 0.999f, eps = 1.0e-8f;
    float decay = 1.0e-5f;  // decoupled weight decay (AdamW), on the weights only
    float huber = 1.0f;     // the Huber loss's threshold, in the labels' standard deviations
    /// The quantile the loss aims at (0.5: the middle, the plain Huber loss; lower: an estimate too high costs
    /// more than one too low, the network aims under most labels — the time the good runs took, not the mean).
    float quantile = 0.5f;
};

class Mlp {
public:
    static constexpr int kMaxWidth = 512;
    static constexpr uint32_t kFormat = 2;

    Mlp() = default;
    /// `inputs` → each of `hidden` (ReLU) → 1; He-initialised from `seed`.
    Mlp(int inputs, const std::vector<int>& hidden, uint64_t seed);

    bool empty() const { return width_.empty(); }
    int inputs() const { return width_.empty() ? 0 : width_.front(); }
    /// The widths of its layers: the inputs, each hidden layer, the output (1).
    const std::vector<int>& widths() const { return width_; }
    size_t parameters() const;

    /// The output for the raw inputs `x` (inputs() floats; normalised inside), in the labels' unit.
    /// Thread-safe (reads only; its scratch on the stack).
    float predict(const float* x) const;

    /// The scales of the inputs and of the label, fitted once from the training data (fitScales)
    /// when the network is made: later steps keep them (the weights mean nothing on another scale).
    Normalizer norm;
    float yMean = 0.0f, yScale = 1.0f;
    void fitScales(const float* x, const float* y, const std::vector<uint32_t>& rows);
    /// How many rows the scales were fitted on (a network made when its data has grown much: trainValue).
    uint64_t fittedOn() const { return fitted_; }

    /// One step of Adam over the mini-batch `rows` (of `x`: inputs() floats each; `y` the labels,
    /// `w` their weights, null: 1): the batch's weighted mean loss (Huber, in standard deviations).
    float step(const float* x, const float* y, const float* w, const uint32_t* rows, size_t n, const AdamOptions& o);
    int64_t steps() const { return t_; }

    std::vector<uint8_t> encode() const;
    static std::optional<Mlp> decode(const uint8_t* data, size_t size);
    /// The same weights, scales and shape (the tests: a round trip, the determinism).
    bool sameAs(const Mlp& o) const;

private:
    void ensureTraining();
    std::vector<int> width_;                  // inputs, hidden..., 1
    std::vector<std::vector<float>> W_, b_;   // per layer: out × in (row-major), out
    std::vector<std::vector<float>> mW_, vW_, mb_, vb_;  // Adam's moments
    std::vector<std::vector<float>> gW_, gb_;            // a batch's gradients (scratch)
    int64_t t_ = 0;
    uint64_t fitted_ = 0;
};

}  // namespace cosmic::tas
