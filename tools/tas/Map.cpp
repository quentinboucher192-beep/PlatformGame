#include "tools/tas/Map.h"

#include <algorithm>
#include <cmath>

#include "tools/tas/Advice.h"
#include "tools/tas/Course.h"

namespace cosmic::tas {

namespace {

TasPath pathInts(const std::vector<Vec2>& pts, size_t maxPoints) {
    TasPath out;
    for (size_t i = 0; i < pts.size() && i < maxPoints; ++i) {
        out.push_back(static_cast<int>(std::lround(pts[i].x)));
        out.push_back(static_cast<int>(std::lround(pts[i].y)));
    }
    return out;
}

}  // namespace

MapExport::MapExport(const ContentDatabase& content, const LevelData& level, RunCategory category, const TrajectoryOptimizer::Options& o) : o_(o) {
    o_.advice = nullptr;
    o_.memory = nullptr;
    course_ = std::make_unique<Course>(level, content, category);
    sim_ = std::make_unique<Sim>(content, level, *course_, category);
}

MapExport::~MapExport() = default;

TasRunPath MapExport::pathOf(const RunStudy& g, int64_t timeMs) const {
    TasRunPath r;
    r.timeMs = timeMs;
    const size_t n = std::min(g.feet.size(), g.exitAt + 1);
    r.frames = static_cast<int>(g.exitAt);
    r.step = 4;
    while (n > static_cast<size_t>(r.step) * TasRunPath::kMaxPoints) ++r.step;
    for (size_t i = 0; i < n; i += static_cast<size_t>(r.step)) {
        r.pts.push_back(static_cast<int>(std::lround(g.feet[i].x)));
        r.pts.push_back(static_cast<int>(std::lround(g.feet[i].y)));
    }
    for (size_t e : g.ends) r.ends.push_back(static_cast<int>(e));
    return r;
}

void MapExport::setStart(const std::vector<InputFrame>& run, int64_t timeMs) {
    if (run.empty()) return;
    const RunStudy g = sim_->study(run);
    if (g.finishes()) startPath_ = pathOf(g, timeMs);
}

bool MapExport::setBest(const std::vector<InputFrame>& run, int64_t timeMs) {
    if (run.empty() || (run == best_ && timeMs == bestMs_)) return false;
    best_ = run;
    bestMs_ = timeMs;
    study_ = sim_->study(run);
    places_.clear();
    if (study_.finishes()) {
        bestPath_ = pathOf(study_, timeMs);
        places_ = trajectoryPlaces(*sim_, run, study_, o_);
    }
    ++version_;
    return true;
}

TasRuns MapExport::runs(int64_t sequence) const {
    TasRuns r;
    r.sequence = sequence;
    r.best = bestPath_;
    r.start = startPath_;
    return r;
}

void MapExport::fill(TasProgress& p, const std::vector<TrajectorySpot>& reports) {
    p.anchors.clear();
    p.spots.clear();
    p.sectionSpots.clear();
    if (!study_.finishes()) return;
    // Which of the spots searched are places of the best run now (their key on it: the same).
    if (cachedVersion_ != version_) {
        current_.clear();
        cachedVersion_ = version_;
    }
    std::vector<int8_t> cur(reports.size(), 0);
    for (size_t i = 0; i < reports.size(); ++i) {
        const TrajectorySpot& r = reports[i];
        if (r.key == 0) continue;
        auto it = current_.find(r.key);
        if (it == current_.end()) it = current_.emplace(r.key, trajectoryKeyAt(best_, study_, r.start, o_) == r.key ? 1 : 0).first;
        cur[i] = it->second;
    }
    const size_t sections = std::max<size_t>(1, study_.ends.size());
    auto sectionOfFrame = [&](size_t f) {
        size_t k = 0;
        while (k + 1 < sections && f >= study_.ends[k]) ++k;
        return static_cast<int>(k);
    };
    auto sectionOfClock = [&](float c) {
        size_t k = 0;
        while (k + 1 < sections && c >= study_.splitAt(k)) ++k;
        return static_cast<int>(k);
    };
    // The census: each place searched on this run or not (a report of this run within the cover of a
    // spot: the same place, its window began elsewhere), the reports of this run it does not hold added.
    std::vector<const TrajectorySpot*> mine;
    for (size_t i = 0; i < reports.size(); ++i)
        if (cur[i]) mine.push_back(&reports[i]);
    std::vector<bool> matched(mine.size(), false);
    std::vector<TasSpot> census;
    for (const TrajectoryPlace& pl : places_) {
        TasSpot s;
        s.frame = static_cast<int>(pl.start);
        s.clockMs = static_cast<int64_t>(std::llround(static_cast<double>(pl.clock) * 1000.0));
        s.x = static_cast<int>(std::lround(pl.feet.x));
        s.y = static_cast<int>(std::lround(pl.feet.y));
        s.section = pl.section;
        int hit = -1;
        size_t bestD = 24;
        for (size_t k = 0; k < mine.size(); ++k) {
            if (matched[k]) continue;  // (a report holds one place)
            const size_t d = mine[k]->start > pl.start ? mine[k]->start - pl.start : pl.start - mine[k]->start;
            if (d < bestD || (d == bestD && d == 0)) bestD = d, hit = static_cast<int>(k);
            if (d == 0) break;
        }
        if (hit >= 0) {
            const TrajectorySpot& r = *mine[static_cast<size_t>(hit)];
            matched[static_cast<size_t>(hit)] = true;
            s.searched = true;
            s.tried = r.tried;
            s.lead = r.joined ? r.lead : 0;
        }
        census.push_back(s);
    }
    for (size_t k = 0; k < mine.size(); ++k) {
        if (matched[k]) continue;
        const TrajectorySpot& r = *mine[k];
        bool dup = false;
        for (const TasSpot& s : census) dup = dup || (s.searched && s.frame == static_cast<int>(r.start));
        if (dup) continue;
        TasSpot s;
        s.frame = static_cast<int>(r.start);
        s.clockMs = static_cast<int64_t>(std::llround(static_cast<double>(r.clock) * 1000.0));
        s.x = static_cast<int>(std::lround(r.feet.x));
        s.y = static_cast<int>(std::lround(r.feet.y));
        s.section = sectionOfFrame(r.start);
        s.searched = true;
        s.tried = r.tried;
        s.lead = r.joined ? r.lead : 0;
        census.push_back(s);
    }
    std::sort(census.begin(), census.end(), [](const TasSpot& a, const TasSpot& b) { return a.frame < b.frame; });
    p.sectionSpots.assign(sections, TasSectionSpots{});
    for (const TasSpot& s : census) {
        TasSectionSpots& c = p.sectionSpots[static_cast<size_t>(std::clamp(s.section, 0, static_cast<int>(sections) - 1))];
        ++c.found;
        if (s.searched) ++c.searched;
    }
    if (census.size() > TasSpot::kMax) {
        // (the counts above hold them all; the list keeps an even share)
        std::vector<TasSpot> kept;
        for (size_t i = 0; i < TasSpot::kMax; ++i) kept.push_back(census[i * census.size() / TasSpot::kMax]);
        census = std::move(kept);
    }
    p.spots = std::move(census);

    // The anchors: this run's (the largest leads first, then the latest), then older ones that re-joined their run earlier.
    std::vector<size_t> order;
    for (size_t i = 0; i < reports.size(); ++i) order.push_back(i);
    auto leadOf = [&](size_t i) { return reports[i].joined ? reports[i].lead : 0; };
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        if (cur[a] != cur[b]) return cur[a] > cur[b];
        if (cur[a] && leadOf(a) != leadOf(b)) return leadOf(a) > leadOf(b);
        return a > b;  // the latest first
    });
    for (size_t i : order) {
        if (p.anchors.size() >= TasAnchor::kMax) break;
        const TrajectorySpot& r = reports[i];
        const bool isCur = cur[i] != 0;
        if (!isCur && leadOf(i) <= 0) continue;  // an older run's spot that found nothing: not kept
        TasAnchor a;
        a.clockMs = static_cast<int64_t>(std::llround(static_cast<double>(r.clock) * 1000.0));
        a.frame = static_cast<int>(r.start);
        a.x = static_cast<int>(std::lround(r.feet.x));
        a.y = static_cast<int>(std::lround(r.feet.y));
        a.section = isCur ? sectionOfFrame(r.start) : sectionOfClock(r.clock);
        a.tried = r.tried;
        a.best = tasManeuverOf(r.best, r.power);
        a.lead = leadOf(i);
        a.joinFrame = static_cast<int>(r.joinFrame);
        a.joinAt = static_cast<int>(r.joinAt);
        a.gainMs = r.after > 0.0f && r.after + 1.0e-6f < r.before ? static_cast<int64_t>(std::llround(static_cast<double>(r.before - r.after) * 1000.0)) : 0;
        a.leadThrough = static_cast<int>(r.leadThrough);
        a.current = isCur;
        a.advice = r.advice;
        a.pathStep = r.pathStep;
        a.path = pathInts(r.path, TasAnchor::kPathMax);
        p.anchors.push_back(std::move(a));
    }
}

void pushThought(std::vector<TasThought>& list, TasThought t) {
    list.push_back(std::move(t));
    if (list.size() <= TasThought::kMax) return;
    const auto chatter = [](const TasThought& x) { return x.kind == "observe" && (x.code == "spot" || x.code == "no_gain"); };
    auto it = std::find_if(list.begin(), list.end() - 1, chatter);
    list.erase(it != list.end() - 1 ? it : list.begin());
}

}  // namespace cosmic::tas
