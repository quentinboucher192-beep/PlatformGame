#include "tools/tas/Platform.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game/gameplay/GameWorld.h"
#include "game/gameplay/LevelZones.h"
#include "game/gameplay/entities/Entities.h"
#include "game/levels/LevelData.h"
#include "game/player/Player.h"
#include "game/raid/nav/BodySim.h"
#include "game/raid/nav/Terrain.h"
#include "tools/tas/Course.h"
#include "tools/tas/Phase.h"
#include "tools/tas/Sim.h"

namespace cosmic::tas {

namespace {

constexpr float kStillSpeed = 15.0f;   // px/s: standing still
constexpr float kAreaSide = 64.0f;     // px: a zone's platform area, each side of their sweeps
constexpr float kAreaAbove = 128.0f;   // ... above them (a jump onto one)
constexpr float kStoodWindow = 2.0f;   // s before a boarding where standing still counts as waiting for it

int framesOf(float seconds) { return std::max(1, static_cast<int>(std::lround(static_cast<double>(seconds) * 120.0))); }

/// The section (0-based) of frame `f` of a run whose sections end at `ends`.
int sectionAt(const std::vector<size_t>& ends, size_t f) {
    int s = 0;
    while (static_cast<size_t>(s) < ends.size() && ends[static_cast<size_t>(s)] <= f) ++s;
    return std::min(s, std::max(0, static_cast<int>(ends.size()) - 1));
}

}  // namespace

std::vector<ZoneCycle> zoneCycles(const GameWorld& w) {
    std::vector<ZoneCycle> out;
    const std::vector<PeriodicElement> elements = periodicElements(w.level());
    for (const auto& up : w.entities()) {
        const LevelEntity* e = up.get();
        if (!e || e->removed) continue;
        const auto* mp = dynamic_cast<const MovingPlatformEntity*>(e);
        const bool laser = dynamic_cast<const LaserEntity*>(e) != nullptr;
        if (!mp && !laser) continue;
        if (mp && (!mp->predictable() || mp->waitsForRider())) continue;
        for (const PeriodicElement& p : elements)
            if (p.id == e->id()) {
                ZoneCycle c;
                c.kind = mp ? ZoneCycle::Kind::Platform : ZoneCycle::Kind::Laser;
                c.id = p.id;
                c.zone = e->zone;
                c.period = p.period;
                c.periodFrames = framesOf(p.period);
                c.sweep = p.sweep;
                c.collider = mp ? mp->colliderId() : 0;
                out.push_back(std::move(c));
                break;
            }
    }
    return out;
}

std::vector<int> zoneSteps(const GameWorld& w) {
    std::vector<int> out;
    if (!w.ownStreams()) return out;
    for (const LevelZones::Zone& z : w.zones().zones)
        out.push_back(z.awake ? static_cast<int>(std::lround(static_cast<double>(w.time() - z.wokeAt) * 120.0)) : -1);
    return out;
}

PlatformStudy studyPlatforms(Sim& sim, const std::vector<InputFrame>& run) {
    PlatformStudy out;
    const RunStudy g = sim.study(run);
    out.clock = g.clock;
    ArenaWorld& A = sim.arena();
    A.restore(sim.origin());
    const GameWorld& W = sim.world();
    out.cycles = zoneCycles(W);
    // Each zone's platform area: its platforms' sweeps, wider at the sides and above, and everything below (a fall).
    const Rect& bounds = W.level().bounds;
    struct Area {
        int zone = -1;
        std::vector<Rect> rects;
        std::vector<const ZoneCycle*> platforms;
    };
    std::vector<Area> areas;
    for (const ZoneCycle& c : out.cycles) {
        if (c.kind != ZoneCycle::Kind::Platform) continue;
        Area* a = nullptr;
        for (Area& x : areas) a = x.zone == c.zone ? &x : a;
        if (!a) {
            areas.push_back({});
            a = &areas.back();
            a->zone = c.zone;
        }
        a->rects.push_back({c.sweep.x - kAreaSide, c.sweep.y - kAreaAbove, c.sweep.w + 2.0f * kAreaSide, bounds.bottom() - (c.sweep.y - kAreaAbove)});
        a->platforms.push_back(&c);
    }
    const size_t n = std::min({g.exitAt, run.size(), g.clockAt.size() - 1});
    // Frame by frame: where Nova is, on what, her progress (not the furthest: where she is), the zones' clocks.
    std::vector<Vec2> feet(n + 1), vel(n + 1);
    std::vector<uint32_t> ground(n + 1, 0);
    std::vector<uint8_t> grounded(n + 1, 0);
    std::vector<float> progress(n + 1, 0.0f);
    std::vector<std::vector<int>> steps(n + 1);
    int wp = 0;
    for (size_t i = 0; i <= n; ++i) {
        const Player& p = W.player();
        feet[i] = p.feet();
        vel[i] = p.vel;
        grounded[i] = p.grounded() ? 1 : 0;
        ground[i] = p.grounded() ? p.groundCollider() : 0;
        const Progress pr = sim.measure(wp);
        wp = pr.waypoint;
        progress[i] = pr.potential;
        steps[i] = zoneSteps(W);
        if (i < n) A.step(run[i]);
    }
    A.restore(sim.origin());
    auto onPlatform = [&](size_t i, const Area& a) -> const ZoneCycle* {
        if (!ground[i]) return nullptr;
        for (const ZoneCycle* c : a.platforms)
            if (c->collider == ground[i]) return c;
        return nullptr;
    };
    auto movingCollider = [&](uint32_t id) {
        for (const ZoneCycle& c : out.cycles)
            if (c.collider == id && id != 0) return true;
        return false;
    };
    for (const Area& a : areas) {
        // The passages: the frames (the clock running) where Nova's feet are in the area, gaps under a second joined.
        size_t i = 1;
        while (i <= n) {
            auto inside = [&](size_t k) {
                if (!(g.clockAt[k] > 0.0f)) return false;
                for (const Rect& r : a.rects)
                    if (r.contains(feet[k])) return true;
                return false;
            };
            if (!inside(i)) {
                ++i;
                continue;
            }
            size_t last = i, k = i;
            while (k <= n && k - last <= 120) {
                if (inside(k)) last = k;
                ++k;
            }
            PlatformPassage P;
            P.zone = a.zone;
            P.section = sectionAt(g.ends, i);
            P.from = i;
            P.to = last;
            P.clockFrom = g.clockAt[i];
            P.clockTo = g.clockAt[last];
            P.seconds = P.clockTo - P.clockFrom;
            for (size_t f = 0; f <= n; ++f)
                if (a.zone >= 0 && static_cast<size_t>(a.zone) < steps[f].size() && steps[f][static_cast<size_t>(a.zone)] >= 0) {
                    P.wokeFrame = f;
                    P.wokeAt = g.clockAt[f];
                    break;
                }
            // Standing still just before a boarding (out of the area: on the ledge before it) is waiting for it too: the
            // passage begins there.
            for (size_t f = i; f < last; ++f) {
                const ZoneCycle* now = onPlatform(f, a);
                if (!now || (f > 0 && onPlatform(f - 1, a) == now)) continue;
                const size_t lo = f > static_cast<size_t>(framesOf(kStoodWindow)) ? f - static_cast<size_t>(framesOf(kStoodWindow)) : 1;
                for (size_t q = lo; q < P.from; ++q)
                    if (grounded[q] && !movingCollider(ground[q]) && std::abs(vel[q].x) < kStillSpeed && g.clockAt[q] > 0.0f) {
                        P.from = q;
                        break;
                    }
            }
            i = P.from;
            P.clockFrom = g.clockAt[i];
            P.seconds = P.clockTo - P.clockFrom;
            float furthest = progress[i];
            const ZoneCycle* on = nullptr;
            for (size_t f = i; f < last; ++f) {
                const float dt = g.clockAt[f + 1] - g.clockAt[f];
                furthest = std::max(furthest, progress[f]);
                const ZoneCycle* now = onPlatform(f, a);
                if (now) P.riding += dt;
                else if (progress[f] < furthest - PlatformPassage::kFallPx) P.fallen += dt;
                else if (grounded[f] && !movingCollider(ground[f]) && std::abs(vel[f].x) < kStillSpeed) P.waiting += dt;
                if (now && now != on) {
                    PlatformPassage::Boarding b;
                    b.id = now->id;
                    b.frame = f;
                    b.clock = g.clockAt[f];
                    b.zoneStep = now->zone >= 0 && static_cast<size_t>(now->zone) < steps[f].size() ? steps[f][static_cast<size_t>(now->zone)] : -1;
                    b.phase = b.zoneStep >= 0 ? static_cast<float>(b.zoneStep % now->periodFrames) / static_cast<float>(now->periodFrames) : 0.0f;
                    const size_t lo = f > static_cast<size_t>(framesOf(kStoodWindow)) ? f - static_cast<size_t>(framesOf(kStoodWindow)) : 0;
                    for (size_t q = lo; q < f; ++q)
                        if (grounded[q] && !movingCollider(ground[q]) && std::abs(vel[q].x) < kStillSpeed) b.stood += g.clockAt[q + 1] - g.clockAt[q];
                    P.boardings.push_back(std::move(b));
                }
                on = now;
            }
            // The stalls: from each frame, the first where the furthest progress is kStallPx further (Wait.cpp's rule).
            {
                std::vector<float> far(last - i + 1);
                float m = progress[i];
                for (size_t f = i; f <= last; ++f) far[f - i] = m = std::max(m, progress[f]);
                for (size_t a2 = i; a2 < last;) {
                    size_t b2 = a2;
                    while (b2 < last && far[b2 - i] < far[a2 - i] + PlatformPassage::kStallPx) ++b2;
                    if (g.clockAt[b2] - g.clockAt[a2] >= PlatformPassage::kStall) {
                        P.stalled += g.clockAt[b2] - g.clockAt[a2];
                        a2 = b2;
                    } else {
                        ++a2;
                    }
                }
            }
            out.passages.push_back(std::move(P));
            i = last + 1;
        }
    }
    std::stable_sort(out.passages.begin(), out.passages.end(), [](const PlatformPassage& x, const PlatformPassage& y) { return x.from < y.from; });
    return out;
}

std::string describePassage(const PlatformPassage& p) {
    char b[400];
    std::snprintf(b, sizeof b, "zone %d (section %d) : de %.3f à %.3f s (%.3f s), dont %.3f s à attendre, %.3f s tombée ou à remonter, %.3f s portée, %.3f s sans avancer ; zone éveillée à %.3f s",
                  p.zone, p.section + 1, static_cast<double>(p.clockFrom), static_cast<double>(p.clockTo), static_cast<double>(p.seconds), static_cast<double>(p.waiting),
                  static_cast<double>(p.fallen), static_cast<double>(p.riding), static_cast<double>(p.stalled), static_cast<double>(p.wokeAt));
    std::string out = b;
    for (const PlatformPassage::Boarding& x : p.boardings) {
        std::snprintf(b, sizeof b, " ; monte sur %s à %.3f s (horloge de la zone %d images, phase %.2f, %.2f s debout avant)", x.id.c_str(), static_cast<double>(x.clock), x.zoneStep,
                      static_cast<double>(x.phase), static_cast<double>(x.stood));
        out += b;
    }
    return out;
}

bool ClockJoin::clockDiffers() const {
    for (int d : delta)
        if (d != 0) return true;
    return false;
}

std::vector<ClockJoin> clockJoins(Sim& sim, const std::vector<std::vector<InputFrame>>& runs, const ClockJoinOptions& o, int64_t* stepsOut) {
    std::vector<ClockJoin> out;
    int64_t played = 0;
    ArenaWorld& A = sim.arena();
    const GameWorld& W = sim.world();
    std::vector<RunStudy> st;
    for (const std::vector<InputFrame>& r : runs) st.push_back(sim.study(r));
    // The zone each boundary's checkpoint opens (as the assembly reads it: the zones before it are behind).
    const Course& course = sim.course();
    std::vector<int> zoneFrom;
    for (size_t s = 0; s + 1 < course.sectionEnds().size(); ++s) {
        const Waypoint& wp = course.waypoints()[static_cast<size_t>(course.sectionEnds()[s])];
        int z = -1;
        for (const LevelObject& ob : W.level().objects)
            if (ob.id == wp.objectId) z = W.zones().count() > 0 ? W.zones().zoneOf(ob.rect.bottomCenter()) : -1;
        zoneFrom.push_back(z);
    }
    A.restore(sim.origin());
    const std::vector<ZoneCycle> cycles = zoneCycles(W);
    // A run's state at its boundary `s`: Nova, the zones' clocks.
    struct Look {
        Vec2 feet, vel;
        float energy = 0.0f;
        int health = 0;
        std::vector<int> steps;
        uint32_t held = 0;
    };
    auto lookAt = [&](size_t r, size_t frames) {
        A.restore(sim.origin());
        for (size_t i = 0; i < frames && i < runs[r].size(); ++i) A.step(runs[r][i]);
        played += static_cast<int64_t>(frames);
        Look l;
        const Player& p = W.player();
        l.feet = p.feet(), l.vel = p.vel, l.energy = p.energy, l.health = p.health;
        l.steps = zoneSteps(W);
        l.held = frames > 0 ? runs[r][frames - 1].held : 0;
        return l;
    };
    auto at = sim.take();
    auto tail = sim.take();
    const size_t sections = course.sectionEnds().size();
    for (size_t s = 0; s + 1 < sections && out.size() < o.maxPairs; ++s)
        for (size_t a = 0; a < runs.size() && out.size() < o.maxPairs; ++a)
            for (size_t b = 0; b < runs.size() && out.size() < o.maxPairs; ++b) {
                if (a == b || !st[b].finishes() || s >= st[a].ends.size() || s >= st[b].ends.size()) continue;
                if (o.section >= 0 && static_cast<int>(s) != o.section) continue;
                const float lead = st[b].splitAt(s) - st[a].splitAt(s);
                if (lead < o.minLead) continue;
                ClockJoin j;
                j.section = s;
                j.prefix = a;
                j.suffix = b;
                j.lead = lead;
                j.best = st[a].finishes() ? std::min(st[a].clock, st[b].clock) : st[b].clock;
                const Look ref = lookAt(b, st[b].ends[s]);
                const Look me = lookAt(a, st[a].ends[s]);
                A.save(*at);
                j.novaPx = (me.feet - ref.feet).length();
                j.novaSpeed = (me.vel - ref.vel).length();
                j.energy = me.energy - ref.energy;
                j.health = me.health - ref.health;
                const int z0 = s < zoneFrom.size() ? zoneFrom[s] : 0;
                j.zoneFrom = std::max(0, z0);
                for (size_t z = static_cast<size_t>(std::max(0, z0)); z < me.steps.size() && z < ref.steps.size(); ++z) {
                    const int x = me.steps[z], y = ref.steps[z];
                    j.delta.push_back((x < 0) != (y < 0) ? ClockJoin::kAsleep : (x < 0 ? 0 : y - x));
                }
                // The raccord: the suffix run's frames from its boundary (± realign, and where Nova was nearest).
                const RunStudy& B = st[b];
                const size_t center = B.ends[s];
                std::vector<size_t> starts;
                for (int d = 0; d <= o.realign; ++d)
                    for (const int x : {static_cast<int>(center) + d, static_cast<int>(center) - d})
                        if (x >= 0 && static_cast<size_t>(x) < B.exitAt && std::find(starts.begin(), starts.end(), static_cast<size_t>(x)) == starts.end())
                            starts.push_back(static_cast<size_t>(x));
                for (size_t x : B.nearest(me.feet, me.vel, center, 120, 2))
                    if (std::find(starts.begin(), starts.end(), x) == starts.end()) starts.push_back(x);
                for (size_t s0 : starts) {
                    size_t n = 0;
                    const float c = sim.playToExit(*at, B.frames, s0, j.joined >= 0.0f ? j.joined : B.clock - 1.0e-4f, &n, me.held);
                    played += static_cast<int64_t>(n);
                    if (c >= 0.0f && (j.joined < 0.0f || c < j.joined)) j.joined = c;
                }
                // The phases of the cycles of the zones whose clock differs, and the pauses that put them back in phase.
                for (size_t k = 0; k < j.delta.size(); ++k) {
                    const int d = j.delta[k];
                    if (d == 0 || d == ClockJoin::kAsleep) continue;
                    const int zone = std::max(0, z0) + static_cast<int>(k);
                    if (d > 0) j.pauses.push_back(d);
                    for (const ZoneCycle& c : cycles)
                        if (c.zone == zone && c.periodFrames > 0) {
                            const int m = ((d % c.periodFrames) + c.periodFrames) % c.periodFrames;
                            j.phases.push_back({c.id, c.periodFrames, m});
                            j.pauses.push_back(m);
                        }
                }
                std::sort(j.pauses.begin(), j.pauses.end());
                j.pauses.erase(std::unique(j.pauses.begin(), j.pauses.end()), j.pauses.end());
                j.pauses.erase(std::remove_if(j.pauses.begin(), j.pauses.end(), [&](int w) { return w <= 0 || static_cast<float>(w) / 120.0f >= lead; }), j.pauses.end());
                if (o.pauses && j.joined < 0.0f)
                    for (int w : j.pauses) {
                        A.restore(*at);
                        for (int f = 0; f < w; ++f) {
                            InputFrame x;
                            if (f == 0) x.released = me.held;
                            A.step(x);
                        }
                        played += w;
                        A.save(*tail);
                        for (size_t s0 : starts) {
                            size_t n = 0;
                            const float c = sim.playToExit(*tail, B.frames, s0, j.paused >= 0.0f ? j.paused : B.clock - 1.0e-4f, &n, 0);
                            played += static_cast<int64_t>(n);
                            if (c >= 0.0f && (j.paused < 0.0f || c < j.paused)) j.paused = c, j.pause = w;
                        }
                        if (j.paused >= 0.0f) break;  // (the smallest pause that finishes sooner)
                    }
                out.push_back(std::move(j));
            }
    sim.give(std::move(at));
    sim.give(std::move(tail));
    A.restore(sim.origin());
    if (stepsOut) *stepsOut += played;
    return out;
}

std::string describeJoin(const ClockJoin& j) {
    char b[300];
    std::snprintf(b, sizeof b, "CP%zu : course %zu (%.3f s d'avance) puis la suite de la course %zu : ", j.section + 1, j.prefix + 1, static_cast<double>(j.lead), j.suffix + 1);
    std::string out = b;
    if (j.joined >= 0.0f) {
        std::snprintf(b, sizeof b, "finit en %.3f s (%+.3f s sur la plus rapide des deux)", static_cast<double>(j.joined), static_cast<double>(j.joined - j.best));
        return out + b;
    }
    std::snprintf(b, sizeof b, "ne finit pas plus tôt ; Nova à %.0f px, %.0f px/s, énergie %+.0f%s ; horloges", static_cast<double>(j.novaPx), static_cast<double>(j.novaSpeed),
                  static_cast<double>(j.energy), j.health != 0 ? (", vie " + std::to_string(j.health)).c_str() : "");
    out += b;
    bool any = false;
    for (size_t k = 0; k < j.delta.size(); ++k) {
        if (j.delta[k] == 0) continue;
        if (j.delta[k] == ClockJoin::kAsleep) std::snprintf(b, sizeof b, "%szone %zu éveillée d'un côté seulement", any ? ", " : " : ", k + static_cast<size_t>(j.zoneFrom));
        else std::snprintf(b, sizeof b, "%szone %zu %+d image(s)", any ? ", " : " : ", k + static_cast<size_t>(j.zoneFrom), j.delta[k]);
        out += b;
        any = true;
    }
    if (!any) out += " égales";
    for (const ClockJoin::Phase& p : j.phases) {
        std::snprintf(b, sizeof b, " ; %s : période %d, écart %d (%.0f %%)", p.id.c_str(), p.period, p.offset, 100.0 * p.offset / std::max(1, p.period));
        out += b;
    }
    if (!j.pauses.empty()) {
        if (j.paused >= 0.0f) std::snprintf(b, sizeof b, " ; après une pause de %d image(s) : finit en %.3f s", j.pause, static_cast<double>(j.paused));
        else std::snprintf(b, sizeof b, " ; %zu pause(s) essayée(s), aucune ne finit plus tôt", j.pauses.size());
        out += b;
    }
    return out;
}

std::vector<PlatformArea> platformAreas(const std::vector<ZoneCycle>& cycles) {
    std::vector<PlatformArea> out;
    for (const ZoneCycle& c : cycles) {
        if (c.kind != ZoneCycle::Kind::Platform) continue;
        const Rect r{c.sweep.x - kAreaSide, c.sweep.y - kAreaAbove, c.sweep.w + 2.0f * kAreaSide, c.sweep.h + kAreaAbove + kAreaSide};
        PlatformArea* a = nullptr;
        for (PlatformArea& x : out)
            if (x.zone == c.zone && x.box.expanded(kAreaSide).intersects(r)) a = &x;
        if (!a) {
            out.push_back({c.zone, r, {}});
            a = &out.back();
        } else {
            a->box = a->box.united(r);
        }
        a->platforms.push_back(c.id);
    }
    return out;
}

BoardingPlanner::BoardingPlanner(const Course& course) : course_(course), terrain_(std::make_unique<raid::nav::Terrain>()) {}
BoardingPlanner::~BoardingPlanner() = default;

namespace {
/// How far `f` is from an area's box (under it counts as in it: fallen).
float areaGap(const PlatformArea& a, Vec2 f) {
    const float dx = std::max({0.0f, a.box.x - f.x, f.x - a.box.right()});
    const float dy = std::max({0.0f, a.box.y - f.y, f.y - a.box.bottom() - 400.0f});
    return std::sqrt(dx * dx + dy * dy);
}
}  // namespace

bool BoardingPlanner::nearAny(const GameWorld& w, Vec2 feet, float near) {
    if (level_ != w.level().id) {
        level_ = w.level().id;
        areas_ = platformAreas(zoneCycles(w));
    }
    for (const PlatformArea& a : areas_)
        if (areaGap(a, feet) <= near) return true;
    return false;
}

const PlatformArea* BoardingPlanner::areaNear(const GameWorld& w, float near) {
    const Vec2 f = w.player().feet();
    if (!nearAny(w, f, near)) return nullptr;
    const PlatformArea* best = nullptr;
    float bestD = near;
    for (const PlatformArea& a : areas_) {
        if (a.zone >= 0 && !w.zoneAwake(a.zone)) continue;  // (asleep: its platforms stand as placed, Terrain would move them)
        const float d = areaGap(a, f);
        if (d <= bestD) bestD = d, best = &a;
    }
    return best;
}

std::vector<Plan> BoardingPlanner::propose(const GameWorld& w, const PlatformArea& area, int target, uint32_t prevHeld, const PlanBudget& budget) {
    using raid::nav::Body;
    using raid::nav::BodySim;
    using raid::nav::Kit;
    std::vector<Plan> none;
    const Player& p = w.player();
    if (w.cinematic().active() || w.powerOffer() || w.state() != WorldState::Playing) return none;
    if (p.state() == PlayerState::Dead || p.state() == PlayerState::Hidden || p.state() == PlayerState::Respawn) return none;
    const auto& wps = course_.waypoints();
    if (target < 0 || target >= static_cast<int>(wps.size())) return none;
    Rect box = Rect::fromBottomCenter(wps[static_cast<size_t>(target)].feet, {24.0f, 32.0f});
    for (const auto& e : w.entities())
        if (e && !e->removed && !wps[static_cast<size_t>(target)].objectId.empty() && e->object().id == wps[static_cast<size_t>(target)].objectId) box = e->overlapBox();
    terrain_->sync(w, nullptr);
    const Body start = Body::of(p);
    // Every platform of the area where its zone's clock will put it: the copy focused on the area, not on Nova.
    const Vec2 focus = area.box.center();
    terrain_->plan(budget.horizon + budget.segment, start.grounded ? start.groundId : 0, {focus.x, std::max(focus.y, start.feet().y - 300.0f)});
    const BodySim sim(p.config(), Kit::of(p));
    PlanGoal goal;
    goal.box = box;
    goal.distance = [this, target](Vec2 f) { return course_.distanceTo(target, f); };
    // Twice: as the planner of the search plans, then with two bodies standing still kept in its beam (waiting for a
    // platform: measured, each finds crossings the other misses); the second adds its best plan when it is another one.
    std::vector<Plan> out = planOn(sim, start, prevHeld, terrain_->physics(), terrain_.get(), terrain_->killY(), goal, budget, &stats);
    PlanBudget waiting = budget;
    waiting.still = std::max(2, budget.still);
    waiting.proposals = 1;
    waiting.beam = std::max(8, budget.beam / 2);  // (half the cost)
    for (Plan& p2 : planOn(sim, start, prevHeld, terrain_->physics(), terrain_.get(), terrain_->killY(), goal, waiting, &stats)) {
        bool same = false;
        for (const Plan& q : out) same = same || q.frames == p2.frames;
        if (!same) out.push_back(std::move(p2));
    }
    return out;
}

}  // namespace cosmic::tas
