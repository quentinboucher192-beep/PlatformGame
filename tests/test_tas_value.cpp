// The TAS's perceptron (tools/tas/Value.h; docs/TAS.md « Le réseau de neurones »): it learns a known function,
// gives the same network for the same seed, and its file gives it back (a file cut short or of another format: nothing).

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "tests/TestFramework.h"
#include "tools/tas/Value.h"

using namespace cosmic;

namespace {

/// y = 2 sin(x0) + x1² − x2 / 2 on [−2, 2]³ (and two inputs that do not matter).
struct Known {
    std::vector<float> x, y;
    std::vector<uint32_t> rows;
    explicit Known(size_t n, uint64_t seed) {
        tas::ValueRng rng(seed);
        for (size_t i = 0; i < n; ++i) {
            float v[5];
            for (float& c : v) c = rng.unit() * 4.0f - 2.0f;
            x.insert(x.end(), v, v + 5);
            y.push_back(2.0f * std::sin(v[0]) + v[1] * v[1] - 0.5f * v[2]);
            rows.push_back(static_cast<uint32_t>(i));
        }
    }
};

tas::Mlp trained(const Known& k, uint64_t seed, int epochs) {
    tas::Mlp net(5, {32, 32}, seed);
    net.fitScales(k.x.data(), k.y.data(), k.rows);
    tas::ValueRng order(seed + 1);
    std::vector<uint32_t> rows = k.rows;
    tas::AdamOptions o;
    o.lr = 3.0e-3f;
    for (int e = 0; e < epochs; ++e) {
        for (size_t i = rows.size(); i > 1; --i) std::swap(rows[i - 1], rows[static_cast<size_t>(order.below(i))]);
        for (size_t at = 0; at < rows.size(); at += 64) net.step(k.x.data(), k.y.data(), nullptr, rows.data() + at, std::min<size_t>(64, rows.size() - at), o);
    }
    return net;
}

}  // namespace

TEST_CASE("tas value: the perceptron learns a known function") {
    const Known train(4000, 7), test(800, 8);
    const tas::Mlp net = trained(train, 3, 40);
    double err = 0.0, base = 0.0, mean = 0.0;
    for (float v : test.y) mean += v;
    mean /= static_cast<double>(test.y.size());
    for (size_t i = 0; i < test.y.size(); ++i) {
        err += std::abs(static_cast<double>(net.predict(test.x.data() + i * 5)) - test.y[i]);
        base += std::abs(mean - test.y[i]);
    }
    err /= static_cast<double>(test.y.size());
    base /= static_cast<double>(test.y.size());
    std::printf("    réseau connu : erreur moyenne %.3f (sans réseau %.3f), %zu poids\n", err, base, net.parameters());
    CHECK(err < 0.15);
    CHECK(err < base * 0.15);
}

TEST_CASE("tas value: the same seed gives the same network, and its file gives it back") {
    const Known k(1500, 11);
    const tas::Mlp a = trained(k, 5, 6), b = trained(k, 5, 6), c = trained(k, 6, 6);
    CHECK(a.sameAs(b));
    CHECK(!a.sameAs(c));
    const std::vector<uint8_t> bytes = a.encode();
    const auto back = tas::Mlp::decode(bytes.data(), bytes.size());
    CHECK(back.has_value());
    if (!back) return;
    CHECK(back->sameAs(a));
    bool same = true;
    for (size_t i = 0; i < 50; ++i) same = same && back->predict(k.x.data() + i * 5) == a.predict(k.x.data() + i * 5);
    CHECK(same);
    // A file cut short, or another format: nothing.
    CHECK(!tas::Mlp::decode(bytes.data(), bytes.size() / 2).has_value());
    std::vector<uint8_t> other = bytes;
    other[4] ^= 0x7F;
    CHECK(!tas::Mlp::decode(other.data(), other.size()).has_value());
}

TEST_CASE("tas value: a lower quantile aims under the noisy labels") {
    // y = x0 ± 2 (half the rows each way): the middle aims at x0, the lower quartile under it.
    tas::ValueRng rng(21);
    std::vector<float> x, y;
    std::vector<uint32_t> rows;
    for (uint32_t i = 0; i < 3000; ++i) {
        const float v = rng.unit() * 4.0f - 2.0f;
        x.push_back(v);
        y.push_back(v + (i % 2 ? 2.0f : -2.0f));
        rows.push_back(i);
    }
    auto fit = [&](float q) {
        tas::Mlp net(1, {16}, 4);
        net.fitScales(x.data(), y.data(), rows);
        tas::AdamOptions o;
        o.lr = 3.0e-3f;
        o.quantile = q;
        for (int e = 0; e < 30; ++e)
            for (size_t at = 0; at < rows.size(); at += 64) net.step(x.data(), y.data(), nullptr, rows.data() + at, std::min<size_t>(64, rows.size() - at), o);
        double bias = 0.0;
        for (size_t i = 0; i < rows.size(); ++i) bias += static_cast<double>(net.predict(x.data() + i)) - x[i];
        return bias / static_cast<double>(rows.size());
    };
    const double middle = fit(0.5f), low = fit(0.25f);
    std::printf("    écart au milieu des étiquettes : %.2f (quantile 0,5), %.2f (quantile 0,25)\n", middle, low);
    CHECK(std::abs(middle) < 0.4);
    CHECK(low < middle - 0.4);
}
