#include "tools/tas/ValueGuide.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numeric>

#include "game/gameplay/GameWorld.h"
#include "tools/tas/Course.h"

namespace cosmic::tas {

ValueGuide::ValueGuide(const Course& course, const ValueFeatures& fx, const GameWorld& reference)
    : course_(course), fx_(fx), bound_(course, reference), exit_(std::max(0, static_cast<int>(course.waypoints().size()) - 1)) {}

void ValueGuide::setModel(std::shared_ptr<const Mlp> m) {
    std::lock_guard<std::mutex> l(m_);
    model_ = std::move(m);
}

std::shared_ptr<const Mlp> ValueGuide::model() const {
    std::lock_guard<std::mutex> l(m_);
    return model_;
}

float ValueGuide::bound(const GameWorld& w) const { return course_.waypoints().empty() ? 0.0f : std::max(0.0f, bound_.toWaypoint(w, exit_)); }

float ValueGuide::estimate(const GameWorld& w, const Progress& p) const {
    const std::shared_ptr<const Mlp> net = model();
    if (!net || net->inputs() != kFeatureCount) return -1.0f;
    if (p.finished) return 0.0f;
    const auto t0 = std::chrono::steady_clock::now();
    float x[kFeatureCount];
    fx_.extract(w, p, x);
    float v = net->predict(x);
    if (!std::isfinite(v)) v = 0.0f;
    v = std::max(v, bound(w));
    annotated.fetch_add(1, std::memory_order_relaxed);
    nanos.fetch_add(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count(), std::memory_order_relaxed);
    return v;
}

void ValueGuide::annotate(const GameWorld& w, Progress& p) const {
    const float v = estimate(w, p);
    if (v >= 0.0f) p.value = v;
}

namespace {
/// The expected finish of a state (clock + value); the states without a value last.
float finishOf(const Progress& p) { return p.value >= 0.0f ? p.clock + p.value : 1.0e9f; }
}  // namespace

void ValueGuide::order(std::vector<int>& order, const std::function<const Progress&(int)>& at) const {
    if (order.size() < 2) return;
    std::vector<int> byValue = order;
    std::stable_sort(byValue.begin(), byValue.end(), [&](int a, int b) { return finishOf(at(a)) < finishOf(at(b)); });
    std::vector<int> out;
    out.reserve(order.size());
    std::vector<uint8_t> taken;
    int maxIndex = 0;
    for (int i : order) maxIndex = std::max(maxIndex, i);
    taken.assign(static_cast<size_t>(maxIndex) + 1, 0);
    size_t iv = 0, im = 0;
    auto next = [&](const std::vector<int>& from, size_t& it) {
        while (it < from.size() && taken[static_cast<size_t>(from[it])]) ++it;
        return it < from.size() ? from[it] : -1;
    };
    // Two places in three by the expected finish, one by the measure (the exploration's share); the first place
    // stays the measure's best (the search's stall detection reads it).
    const int period = 3, byMeasure = static_cast<int>(std::lround(static_cast<float>(period) * (1.0f - kValueShare)));
    for (size_t slot = 0; out.size() < order.size(); ++slot) {
        const bool measureTurn = static_cast<int>(slot % period) < byMeasure;
        int pick = measureTurn ? next(order, im) : next(byValue, iv);
        if (pick < 0) pick = measureTurn ? next(byValue, iv) : next(order, im);
        if (pick < 0) break;
        taken[static_cast<size_t>(pick)] = 1;
        out.push_back(pick);
    }
    order = std::move(out);
}

std::vector<int> ValueGuide::allocate(size_t n, const std::function<const Progress&(size_t)>& at, int each) const {
    if (n < 2 || each <= 0 || !ready()) return {};
    std::vector<size_t> rank(n);
    std::iota(rank.begin(), rank.end(), size_t(0));
    std::stable_sort(rank.begin(), rank.end(), [&](size_t a, size_t b) { return finishOf(at(a)) < finishOf(at(b)); });
    const int floor = std::max(1, static_cast<int>(std::lround(static_cast<float>(each) * kFloorShare)));
    const int64_t total = static_cast<int64_t>(n) * each;
    int64_t pool = total - static_cast<int64_t>(n) * floor;
    std::vector<int> out(n, floor);
    if (pool <= 0) return out;
    // By rank: the weight n − r (the earliest expected finish gets the most), at most 3 × each.
    const int64_t sumW = static_cast<int64_t>(n) * static_cast<int64_t>(n + 1) / 2;
    const int cap = std::max(each, 3 * each);
    int64_t given = 0;
    for (size_t r = 0; r < n; ++r) {
        const int64_t extra = pool * static_cast<int64_t>(n - r) / sumW;
        const int add = static_cast<int>(std::min<int64_t>(extra, cap - floor));
        out[rank[r]] += add;
        given += add;
    }
    // (what the rounding left: to the first ranks, one each)
    for (size_t r = 0; given < pool && r < n; ++r)
        if (out[rank[r]] < cap) ++out[rank[r]], ++given;
    return out;
}

}  // namespace cosmic::tas
