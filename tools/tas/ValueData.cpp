#include "tools/tas/ValueData.h"

#include <algorithm>
#include <cmath>
#include <unordered_set>

#include "game/gameplay/GameWorld.h"
#include "tools/tas/Course.h"
#include "tools/tas/Sim.h"

namespace cosmic::tas {

namespace {
constexpr uint32_t kDataMagic = 0x53445643u;  // "CVDS"
constexpr uint32_t kDataFormat = 1;
}  // namespace

void ValueKey::write(ByteWriter& w) const {
    w.str(level);
    w.str(levelHash);
    w.str(category);
    w.u32(static_cast<uint32_t>(simVersion));
    w.u32(static_cast<uint32_t>(featureVersion));
}

bool ValueKey::matches(ByteReader& r) const {
    const std::string l = r.str(128), h = r.str(128), c = r.str(64);
    const int sv = static_cast<int>(r.u32()), fv = static_cast<int>(r.u32());
    return r.ok && l == level && h == levelHash && c == category && sv == simVersion && fv == featureVersion;
}

ValueDataset::ValueDataset(int dim, size_t capacity, uint64_t seed) : dim_(std::max(1, dim)), capacity_(std::max<size_t>(1, capacity)), rng_(seed) {}

void ValueDataset::add(const float* x, float label, float weight, uint32_t run) {
    if (!std::isfinite(label) || !(weight > 0.0f)) return;
    for (int d = 0; d < dim_; ++d)
        if (!std::isfinite(x[d])) return;
    ++seen_;
    size_t at = size();
    if (at >= capacity_) {
        // The reservoir (algorithm R), its probability never under kMinKeep: the recent runs keep coming in.
        const double keep = std::max(static_cast<double>(kMinKeep), static_cast<double>(capacity_) / static_cast<double>(seen_));
        if (static_cast<double>(rng_.unit()) >= keep) return;
        at = static_cast<size_t>(rng_.below(capacity_));
        std::copy(x, x + dim_, x_.begin() + static_cast<std::ptrdiff_t>(at * static_cast<size_t>(dim_)));
        y_[at] = label;
        w_[at] = weight;
        run_[at] = run;
        return;
    }
    x_.insert(x_.end(), x, x + dim_);
    y_.push_back(label);
    w_.push_back(weight);
    run_.push_back(run);
}

std::vector<uint32_t> ValueDataset::rows(bool validation) const {
    std::vector<uint32_t> out;
    for (size_t i = 0; i < size(); ++i)
        if (heldOut(run_[i]) == validation) out.push_back(static_cast<uint32_t>(i));
    return out;
}

size_t ValueDataset::runs() const {
    std::unordered_set<uint32_t> ids(run_.begin(), run_.end());
    return ids.size();
}

std::vector<uint8_t> ValueDataset::encode(const ValueKey& key) const {
    ByteWriter w;
    w.out.reserve(64 + size() * (static_cast<size_t>(dim_) + 3) * 4);
    w.u32(kDataMagic);
    w.u32(kDataFormat);
    key.write(w);
    w.u32(static_cast<uint32_t>(dim_));
    w.u64(capacity_);
    w.u64(seen_);
    w.u64(rng_.state());
    w.u64(size());
    w.floats(x_.data(), x_.size());
    w.floats(y_.data(), y_.size());
    w.floats(w_.data(), w_.size());
    for (uint32_t r : run_) w.u32(r);
    return std::move(w.out);
}

std::optional<ValueDataset> ValueDataset::decode(const std::vector<uint8_t>& bytes, const ValueKey& key) {
    ByteReader r(bytes.data(), bytes.size());
    if (r.u32() != kDataMagic || r.u32() != kDataFormat || !key.matches(r)) return std::nullopt;
    const uint32_t dim = r.u32();
    const uint64_t capacity = r.u64(), seen = r.u64(), state = r.u64(), count = r.u64();
    if (!r.ok || dim != static_cast<uint32_t>(kFeatureCount) || capacity == 0 || capacity > (1u << 22) || count > capacity || seen < count) return std::nullopt;
    // (the size the file must have: nothing allocated beyond what it holds)
    if ((bytes.size() - r.at) / 4 < count * (dim + 3)) return std::nullopt;
    ValueDataset d(static_cast<int>(dim), static_cast<size_t>(capacity), 1);
    d.seen_ = seen;
    d.rng_.setState(state);
    d.x_.resize(static_cast<size_t>(count) * dim);
    d.y_.resize(static_cast<size_t>(count));
    d.w_.resize(static_cast<size_t>(count));
    d.run_.resize(static_cast<size_t>(count));
    if (!r.floats(d.x_.data(), d.x_.size()) || !r.floats(d.y_.data(), d.y_.size()) || !r.floats(d.w_.data(), d.w_.size())) return std::nullopt;
    for (auto& v : d.run_) v = r.u32();
    if (!r.ok) return std::nullopt;
    return d;
}

uint32_t valueRunId(const std::vector<InputFrame>& run) {
    uint64_t h = 1469598103934665603ull;
    for (const InputFrame& f : run) h = (h ^ (f.held + 0x9E37u * f.choice + 0x7Fu * f.flags + 0x3Bu * static_cast<uint8_t>(f.moveX))) * 1099511628211ull;
    h ^= run.size();
    return static_cast<uint32_t>(h ^ (h >> 32));
}

size_t divergence(const std::vector<InputFrame>& run, const std::vector<InputFrame>& best) {
    const size_t n = std::min(run.size(), best.size());
    size_t i = 0;
    while (i < n && run[i].held == best[i].held && run[i].choice == best[i].choice && run[i].moveX == best[i].moveX && run[i].moveY == best[i].moveY) ++i;
    return i;
}

int collectRun(Sim& sim, const ValueFeatures& fx, const std::vector<InputFrame>& run, const CollectOptions& o, ValueDataset& data) {
    const int stride = std::max(1, o.stride);
    const size_t phase = static_cast<size_t>(o.jitter % static_cast<uint64_t>(stride));
    sim.arena().restore(sim.origin());
    struct Pending {
        std::vector<float> x;
        float clock;
    };
    std::vector<Pending> pending;
    int wp = 0;
    float finish = o.finish;
    for (size_t i = 0; i < run.size(); ++i) {
        sim.arena().step(run[i]);
        bool refused = false;
        if (sim.atExit(&refused)) {
            if (finish < 0.0f) finish = sim.world().timer().elapsed();
            break;
        }
        if (refused || sim.broken(sim.world().stats().deaths)) break;
        if ((i + 1) % static_cast<size_t>(stride) != phase) continue;
        const Progress p = sim.measure(wp);
        wp = p.waypoint;
        if (i + 1 < o.from) continue;
        Pending s;
        s.x.resize(static_cast<size_t>(kFeatureCount));
        fx.extract(sim.world(), p, s.x.data());
        s.clock = p.clock;
        pending.push_back(std::move(s));
    }
    sim.arena().restore(sim.origin());
    if (finish < 0.0f) return 0;
    const uint32_t id = valueRunId(run);
    int added = 0;
    for (const Pending& s : pending) {
        const float label = finish - s.clock;
        if (label < 0.0f || label > 3600.0f) continue;
        data.add(s.x.data(), label, o.weight, id);
        ++added;
    }
    return added;
}

}  // namespace cosmic::tas
