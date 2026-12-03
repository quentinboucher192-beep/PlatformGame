#include "tools/tas/Value.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace cosmic::tas {

namespace {

/// a · b in four partial sums (the compiler may keep them in one vector register): the same order of
/// operations in the training and in the search, so that both give the same numbers.
inline float dot(const float* a, const float* b, int n) {
    float s0 = 0.0f, s1 = 0.0f, s2 = 0.0f, s3 = 0.0f;
    int i = 0;
    for (; i + 4 <= n; i += 4) {
        s0 += a[i] * b[i];
        s1 += a[i + 1] * b[i + 1];
        s2 += a[i + 2] * b[i + 2];
        s3 += a[i + 3] * b[i + 3];
    }
    for (; i < n; ++i) s0 += a[i] * b[i];
    return (s0 + s1) + (s2 + s3);
}

}  // namespace

// ------------------------------------------------------------------ random numbers

uint64_t ValueRng::next() {
    uint64_t z = (s_ += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

float ValueRng::normal() {
    // Box-Muller (one of the pair: simpler, and the same numbers for the same seed).
    float u1 = unit();
    const float u2 = unit();
    if (u1 < 1.0e-7f) u1 = 1.0e-7f;
    return std::sqrt(-2.0f * std::log(u1)) * std::cos(6.28318530718f * u2);
}

// ------------------------------------------------------------------ bytes

void ByteWriter::u32(uint32_t v) {
    for (int k = 0; k < 4; ++k) out.push_back(static_cast<uint8_t>(v >> (8 * k)));
}
void ByteWriter::u64(uint64_t v) {
    for (int k = 0; k < 8; ++k) out.push_back(static_cast<uint8_t>(v >> (8 * k)));
}
void ByteWriter::f32(float v) {
    uint32_t b = 0;
    std::memcpy(&b, &v, 4);
    u32(b);
}
void ByteWriter::str(const std::string& s) {
    u32(static_cast<uint32_t>(s.size()));
    out.insert(out.end(), s.begin(), s.end());
}
void ByteWriter::floats(const float* p, size_t n) {
    for (size_t i = 0; i < n; ++i) f32(p[i]);
}

bool ByteReader::need(size_t k) {
    if (!ok || n - at < k || at > n) ok = false;
    return ok;
}
uint8_t ByteReader::u8() { return need(1) ? p[at++] : 0; }
uint32_t ByteReader::u32() {
    if (!need(4)) return 0;
    uint32_t v = 0;
    for (int k = 0; k < 4; ++k) v |= static_cast<uint32_t>(p[at + static_cast<size_t>(k)]) << (8 * k);
    at += 4;
    return v;
}
uint64_t ByteReader::u64() {
    if (!need(8)) return 0;
    uint64_t v = 0;
    for (int k = 0; k < 8; ++k) v |= static_cast<uint64_t>(p[at + static_cast<size_t>(k)]) << (8 * k);
    at += 8;
    return v;
}
float ByteReader::f32() {
    const uint32_t b = u32();
    float v = 0.0f;
    std::memcpy(&v, &b, 4);
    return v;
}
std::string ByteReader::str(size_t max) {
    const uint32_t len = u32();
    if (len > max || !need(len)) {
        ok = false;
        return {};
    }
    std::string s(reinterpret_cast<const char*>(p + at), len);
    at += len;
    return s;
}
bool ByteReader::floats(float* dst, size_t count) {
    if (count > (n - std::min(n, at)) / 4 || !need(count * 4)) return ok = false;
    for (size_t i = 0; i < count; ++i) dst[i] = f32();
    return ok;
}

// ------------------------------------------------------------------ scales

void Normalizer::fit(const float* x, size_t dim, const std::vector<uint32_t>& rows) {
    mean.assign(dim, 0.0f);
    inv.assign(dim, 1.0f);
    if (rows.empty()) return;
    std::vector<double> s(dim, 0.0), s2(dim, 0.0);
    for (uint32_t r : rows) {
        const float* v = x + static_cast<size_t>(r) * dim;
        for (size_t d = 0; d < dim; ++d) {
            s[d] += v[d];
            s2[d] += static_cast<double>(v[d]) * v[d];
        }
    }
    const double n = static_cast<double>(rows.size());
    for (size_t d = 0; d < dim; ++d) {
        const double m = s[d] / n;
        const double var = std::max(0.0, s2[d] / n - m * m);
        mean[d] = static_cast<float>(m);
        inv[d] = var > 1.0e-10 ? static_cast<float>(1.0 / std::sqrt(var)) : 1.0f;
    }
}

// ------------------------------------------------------------------ the network

Mlp::Mlp(int inputs, const std::vector<int>& hidden, uint64_t seed) {
    width_.push_back(std::clamp(inputs, 1, kMaxWidth));
    for (int h : hidden) width_.push_back(std::clamp(h, 1, kMaxWidth));
    width_.push_back(1);
    ValueRng rng(seed);
    const size_t L = width_.size() - 1;
    W_.resize(L);
    b_.resize(L);
    for (size_t l = 0; l < L; ++l) {
        const int in = width_[l], out = width_[l + 1];
        // He: the variance of a ReLU layer's output kept from layer to layer; the output smaller.
        const float sd = std::sqrt(2.0f / static_cast<float>(in)) * (l + 1 == L ? 0.5f : 1.0f);
        W_[l].resize(static_cast<size_t>(in) * static_cast<size_t>(out));
        for (float& w : W_[l]) w = rng.normal() * sd;
        b_[l].assign(static_cast<size_t>(out), 0.0f);
    }
    norm.mean.assign(static_cast<size_t>(width_[0]), 0.0f);
    norm.inv.assign(static_cast<size_t>(width_[0]), 1.0f);
}

size_t Mlp::parameters() const {
    size_t n = 0;
    for (size_t l = 0; l < W_.size(); ++l) n += W_[l].size() + b_[l].size();
    return n;
}

float Mlp::predict(const float* x) const {
    if (width_.empty()) return 0.0f;
    float a[kMaxWidth], z[kMaxWidth];
    const int in0 = width_[0];
    for (int d = 0; d < in0; ++d) a[d] = (x[d] - norm.mean[static_cast<size_t>(d)]) * norm.inv[static_cast<size_t>(d)];
    const size_t L = W_.size();
    for (size_t l = 0; l < L; ++l) {
        const int in = width_[l], out = width_[l + 1];
        const float* W = W_[l].data();
        for (int o = 0; o < out; ++o) {
            const float* row = W + static_cast<size_t>(o) * static_cast<size_t>(in);
            float s = b_[l][static_cast<size_t>(o)];
            s += dot(row, a, in);
            z[o] = l + 1 < L ? std::max(0.0f, s) : s;
        }
        std::memcpy(a, z, sizeof(float) * static_cast<size_t>(out));
    }
    return a[0] * yScale + yMean;
}

void Mlp::fitScales(const float* x, const float* y, const std::vector<uint32_t>& rows) {
    norm.fit(x, static_cast<size_t>(inputs()), rows);
    double s = 0.0, s2 = 0.0;
    for (uint32_t r : rows) s += y[r], s2 += static_cast<double>(y[r]) * y[r];
    const double n = std::max<double>(1.0, static_cast<double>(rows.size()));
    const double m = s / n;
    yMean = static_cast<float>(m);
    yScale = static_cast<float>(std::max(1.0e-3, std::sqrt(std::max(0.0, s2 / n - m * m))));
    fitted_ = rows.size();
}

void Mlp::ensureTraining() {
    if (gW_.size() == W_.size()) return;
    auto zeros = [](const std::vector<std::vector<float>>& like) {
        std::vector<std::vector<float>> out(like.size());
        for (size_t l = 0; l < like.size(); ++l) out[l].assign(like[l].size(), 0.0f);
        return out;
    };
    if (mW_.size() != W_.size()) {
        mW_ = zeros(W_), vW_ = zeros(W_), mb_ = zeros(b_), vb_ = zeros(b_);
    }
    gW_ = zeros(W_), gb_ = zeros(b_);
}

float Mlp::step(const float* x, const float* y, const float* w, const uint32_t* rows, size_t n, const AdamOptions& o) {
    if (width_.empty() || n == 0) return 0.0f;
    ensureTraining();
    const size_t L = W_.size();
    for (size_t l = 0; l < L; ++l) {
        std::fill(gW_[l].begin(), gW_[l].end(), 0.0f);
        std::fill(gb_[l].begin(), gb_[l].end(), 0.0f);
    }
    // The activations of every layer for one sample (act[0]: the normalised inputs).
    std::vector<std::vector<float>> act(L + 1);
    for (size_t l = 0; l <= L; ++l) act[l].resize(static_cast<size_t>(width_[l]));
    std::vector<float> delta(kMaxWidth), prev(kMaxWidth);
    const int in0 = width_[0];
    double lossSum = 0.0, wSum = 0.0;
    for (size_t k = 0; k < n; ++k) {
        const size_t r = rows[k];
        const float* xr = x + r * static_cast<size_t>(in0);
        for (int d = 0; d < in0; ++d) act[0][static_cast<size_t>(d)] = (xr[d] - norm.mean[static_cast<size_t>(d)]) * norm.inv[static_cast<size_t>(d)];
        for (size_t l = 0; l < L; ++l) {
            const int in = width_[l], out = width_[l + 1];
            const float* W = W_[l].data();
            const float* a = act[l].data();
            for (int oo = 0; oo < out; ++oo) {
                const float* row = W + static_cast<size_t>(oo) * static_cast<size_t>(in);
                float s = b_[l][static_cast<size_t>(oo)];
                s += dot(row, a, in);
                act[l + 1][static_cast<size_t>(oo)] = l + 1 < L ? std::max(0.0f, s) : s;
            }
        }
        const float weight = w ? w[r] : 1.0f;
        if (!(weight > 0.0f)) continue;
        const float target = (y[r] - yMean) / yScale;
        const float res = act[L][0] - target;
        const float ar = std::abs(res);
        // (asymmetric when quantile != 0.5: an estimate above the label weighs 2(1 − q), below it 2q)
        const float side = res > 0.0f ? 2.0f * (1.0f - o.quantile) : 2.0f * o.quantile;
        lossSum += weight * side * (ar <= o.huber ? 0.5 * res * res : o.huber * (ar - 0.5 * o.huber));
        wSum += weight;
        delta[0] = weight * side * std::clamp(res, -o.huber, o.huber);
        // Back through the layers: the gradient of each weight, the delta of the layer below.
        for (size_t l = L; l-- > 0;) {
            const int in = width_[l], out = width_[l + 1];
            const float* a = act[l].data();
            float* gW = gW_[l].data();
            for (int oo = 0; oo < out; ++oo) {
                const float d = delta[static_cast<size_t>(oo)];
                if (d == 0.0f) continue;
                float* g = gW + static_cast<size_t>(oo) * static_cast<size_t>(in);
                for (int i = 0; i < in; ++i) g[i] += d * a[i];
                gb_[l][static_cast<size_t>(oo)] += d;
            }
            if (l == 0) break;
            const float* W = W_[l].data();
            for (int i = 0; i < in; ++i) prev[static_cast<size_t>(i)] = 0.0f;
            for (int oo = 0; oo < out; ++oo) {
                const float d = delta[static_cast<size_t>(oo)];
                if (d == 0.0f) continue;
                const float* row = W + static_cast<size_t>(oo) * static_cast<size_t>(in);
                for (int i = 0; i < in; ++i) prev[static_cast<size_t>(i)] += d * row[i];
            }
            for (int i = 0; i < in; ++i) delta[static_cast<size_t>(i)] = a[i] > 0.0f ? prev[static_cast<size_t>(i)] : 0.0f;
        }
    }
    if (wSum <= 0.0) return 0.0f;
    // Adam (AdamW: the decay apart from the gradient), the gradients averaged over the batch's weight.
    ++t_;
    const float scale = static_cast<float>(1.0 / wSum);
    const float c1 = 1.0f - std::pow(o.beta1, static_cast<float>(t_)), c2 = 1.0f - std::pow(o.beta2, static_cast<float>(t_));
    auto update = [&](std::vector<float>& p, const std::vector<float>& g, std::vector<float>& m, std::vector<float>& v, bool decay) {
        for (size_t i = 0; i < p.size(); ++i) {
            const float gi = g[i] * scale;
            m[i] = o.beta1 * m[i] + (1.0f - o.beta1) * gi;
            v[i] = o.beta2 * v[i] + (1.0f - o.beta2) * gi * gi;
            const float mh = m[i] / c1, vh = v[i] / c2;
            p[i] -= o.lr * (mh / (std::sqrt(vh) + o.eps) + (decay ? o.decay * p[i] : 0.0f));
        }
    };
    for (size_t l = 0; l < L; ++l) {
        update(W_[l], gW_[l], mW_[l], vW_[l], true);
        update(b_[l], gb_[l], mb_[l], vb_[l], false);
    }
    return static_cast<float>(lossSum / wSum);
}

std::vector<uint8_t> Mlp::encode() const {
    ByteWriter w;
    w.u32(0x544E5643u);  // "CVNT"
    w.u32(kFormat);
    w.u32(static_cast<uint32_t>(width_.size()));
    for (int v : width_) w.u32(static_cast<uint32_t>(v));
    w.floats(norm.mean.data(), norm.mean.size());
    w.floats(norm.inv.data(), norm.inv.size());
    w.f32(yMean);
    w.f32(yScale);
    w.i64(t_);
    w.u64(fitted_);
    for (size_t l = 0; l < W_.size(); ++l) {
        w.floats(W_[l].data(), W_[l].size());
        w.floats(b_[l].data(), b_[l].size());
    }
    return std::move(w.out);
}

std::optional<Mlp> Mlp::decode(const uint8_t* data, size_t size) {
    ByteReader r(data, size);
    if (r.u32() != 0x544E5643u || r.u32() != kFormat) return std::nullopt;
    const uint32_t layers = r.u32();
    if (!r.ok || layers < 2 || layers > 8) return std::nullopt;
    Mlp m;
    for (uint32_t k = 0; k < layers; ++k) {
        const uint32_t v = r.u32();
        if (v < 1 || v > static_cast<uint32_t>(kMaxWidth)) return std::nullopt;
        m.width_.push_back(static_cast<int>(v));
    }
    if (m.width_.back() != 1) return std::nullopt;
    const size_t in = static_cast<size_t>(m.width_[0]);
    m.norm.mean.resize(in);
    m.norm.inv.resize(in);
    if (!r.floats(m.norm.mean.data(), in) || !r.floats(m.norm.inv.data(), in)) return std::nullopt;
    m.yMean = r.f32();
    m.yScale = r.f32();
    m.t_ = r.i64();
    m.fitted_ = r.u64();
    const size_t L = m.width_.size() - 1;
    m.W_.resize(L);
    m.b_.resize(L);
    for (size_t l = 0; l < L; ++l) {
        m.W_[l].resize(static_cast<size_t>(m.width_[l]) * static_cast<size_t>(m.width_[l + 1]));
        m.b_[l].resize(static_cast<size_t>(m.width_[l + 1]));
        if (!r.floats(m.W_[l].data(), m.W_[l].size()) || !r.floats(m.b_[l].data(), m.b_[l].size())) return std::nullopt;
    }
    if (!r.ok || !std::isfinite(m.yMean) || !std::isfinite(m.yScale) || m.yScale <= 0.0f) return std::nullopt;
    for (const auto& layer : m.W_)
        for (float v : layer)
            if (!std::isfinite(v)) return std::nullopt;
    return m;
}

bool Mlp::sameAs(const Mlp& o) const {
    return width_ == o.width_ && W_ == o.W_ && b_ == o.b_ && norm.mean == o.norm.mean && norm.inv == o.norm.inv && yMean == o.yMean && yScale == o.yScale;
}

}  // namespace cosmic::tas
