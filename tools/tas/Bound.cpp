#include "tools/tas/Bound.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"
#include "game/levels/LevelData.h"
#include "game/player/Player.h"
#include "game/powers/Power.h"
#include "game/powers/PowerDefinition.h"
#include "tools/tas/Course.h"
#include "tools/tas/Sim.h"

namespace cosmic::tas {

namespace {

bool contains(const std::string& key, const char* word) {
    std::string k = key;
    std::transform(k.begin(), k.end(), k.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return k.find(word) != std::string::npos;
}

}  // namespace

TimeBound::TimeBound(const Course& course, const GameWorld& w) : course_(course) {
    const auto& wps = course.waypoints();
    boxes_.resize(wps.size());
    for (size_t k = 0; k < wps.size(); ++k) {
        Box& b = boxes_[k];
        const LevelEntity* e = wps[k].objectId.empty() ? nullptr : const_cast<GameWorld&>(w).entity(wps[k].objectId);
        // Her box touches the waypoint's: her half width and a few pixels more either side.
        const float half = 0.5f * w.player().config().size.x + 4.0f;
        if (e) {
            b.known = true;
            b.left = e->box.x - half;
            b.right = e->box.right() + half;
        } else {
            b.known = true;
            b.left = wps[k].feet.x - 64.0f;
            b.right = wps[k].feet.x + 64.0f;
        }
    }
}

void TimeBound::observe(float maxSpeedX, float maxSpeed) {
    seenX_ = std::max(seenX_, maxSpeedX);
    seen_ = std::max(seen_, maxSpeed);
}

float TimeBound::toWaypoint(const GameWorld& w, int wp) const {
    const auto& wps = course_.waypoints();
    if (wp < 0 || wp >= static_cast<int>(wps.size())) return 0.0f;
    const Player& p = w.player();
    const PlayerConfig& c = p.config();
    // The kit's speeds: hers, and each speed of each power carried; what a teleport jumps at once.
    float vx = std::max({c.maxRunSpeed, c.slideSpeed, std::abs(c.wallJumpVelocity.x), std::abs(c.knockback.x), c.swimSpeed, std::abs(p.vel.x), seenX_});
    float vAny = std::max({c.fastFallSpeed, c.maxFallSpeed, c.jumpVelocity(), c.doubleJumpVelocity(), std::abs(c.wallJumpVelocity.y), std::abs(c.knockback.y),
                           p.vel.length(), seen_});
    float reach = 0.0f;
    for (const auto& pw : p.powers()) {
        const Json& params = pw->def().params;
        if (!params.is_object()) continue;
        for (auto it = params.begin(); it != params.end(); ++it) {
            if (!it.value().is_number()) continue;
            const float v = std::abs(it.value().get<float>());
            if (contains(it.key(), "speed") || contains(it.key(), "velocity")) vx = std::max(vx, v);
            if (contains(it.key(), "distance") || contains(it.key(), "range")) reach += 2.0f * v;
        }
    }
    vAny = std::max(vAny, vx);
    vx *= kMargin;
    vAny *= kMargin;
    const Vec2 feet = p.feet();
    // Horizontally, to the waypoint's box.
    const Box& b = boxes_[static_cast<size_t>(wp)];
    const float gapX = feet.x < b.left ? b.left - feet.x : (feet.x > b.right ? feet.x - b.right : 0.0f);
    float touch = std::max(0.0f, gapX - reach) / vx;
    // Along the route, to the waypoint (its box a few cells around its feet).
    const float d = course_.distanceTo(wp, feet);
    if (std::isfinite(d)) touch = std::max(touch, std::max(0.0f, kFieldScale * d - 64.0f - reach) / vAny);
    float lb = touch;
    // A checkpoint also counts as passed when she is nearer to the next waypoint than it is.
    if (wps[static_cast<size_t>(wp)].kind == Waypoint::Kind::Checkpoint && wp + 1 < static_cast<int>(wps.size())) {
        const float dn = course_.distanceTo(wp + 1, feet);
        const float pass = std::isfinite(dn) ? std::max(0.0f, kFieldScale * (dn - (wps[static_cast<size_t>(wp) + 1].fromPrev - 24.0f)) - reach) / vAny : 0.0f;
        lb = std::min(lb, pass);
    }
    if (extra) lb = std::max(lb, extra(w, wp));
    return lb;
}

// ------------------------------------------------------------------ 2.111: the finish

namespace {

/// The horizontal gap between two x extents (0 when they overlap).
float gapX(float aL, float aR, float bL, float bR) { return std::max({0.0f, bL - aR, aL - bR}); }

}  // namespace

FinishBound::FinishBound(const Course& course, const GameWorld& w, const ContentDatabase* content) : course_(course), near_(course, w) {
    const PlayerConfig& c = w.player().config();
    float vx = std::max({c.maxRunSpeed, c.slideSpeed, std::abs(c.wallJumpVelocity.x), std::abs(c.knockback.x), c.swimSpeed});
    float vAny = std::max({c.fastFallSpeed, c.maxFallSpeed, c.jumpVelocity(), c.doubleJumpVelocity(), std::abs(c.wallJumpVelocity.y), std::abs(c.knockback.y), c.climbSpeed});
    float carry = 0.0f, up = 0.0f;
    for (const LevelObject& o : w.level().objects) {
        if (o.type == "bounce_pad") up = std::max(up, o.prop<float>("power", 430.0f));
        if (o.type == "moving_platform") carry = std::max(carry, o.prop<float>("speed", 60.0f));
    }
    // Every power the level may give (its start powers, its stations, those carried now), as if held.
    std::vector<const PowerDefinition*> defs;
    for (const auto& pw : w.player().powers()) defs.push_back(&pw->def());
    if (content) {
        std::vector<std::string> ids = w.level().startPowers;
        for (const LevelObject& o : w.level().objects)
            if (std::string id = o.propStr("power"); !id.empty()) ids.push_back(id);
        for (const std::string& id : ids)
            if (const PowerDefinition* d = content->power(id)) defs.push_back(d);
    }
    // What moves Nova, by behavior (as the planner's caps: an attack's speed or range moves a projectile, not her).
    // An unknown behavior counts every speed it names (its movement is not known: the bound stays admissible).
    for (const PowerDefinition* d : defs) {
        const std::string& b = d->behavior;
        if (b == "dash" || b == "air_dash") vx = std::max(vx, d->param("speed", 430.0f));
        else if (b == "impulse") vx = std::max(vx, d->param("velocity", 380.0f)), vAny = std::max(vAny, d->param("velocity", 380.0f));
        else if (b == "grapple") vx = std::max(vx, d->param("pullSpeed", 430.0f) + d->param("releaseBoost", 230.0f));
        else if (b == "glide") vx = std::max(vx, d->param("airSpeed", 175.0f));
        else if (b == "ground_pound") vAny = std::max(vAny, d->param("diveSpeed", 560.0f));
        else if (b == "teleport") reach_ = std::max(reach_, d->param("distance", 80.0f)), tpCooldown_ = std::min(tpCooldown_, std::max(0.05f, d->cooldown));
        else if (b == "recall") recall_ = true;
        else if (b == "air_jump" || b == "wave" || b == "boomerang" || b == "boomerang_charge" || b == "charge_shot" || b == "plasma_bomb" || b == "shield" ||
                 b == "decoy" || b == "frost_nova" || b == "magnet" || b == "time_slow")
            continue;  // (no speed of hers: jumps, attacks, a shield, a decoy, a magnet, time slowed for the others)
        else if (d->params.is_object())
            for (auto it = d->params.begin(); it != d->params.end(); ++it)
                if (it.value().is_number() && (contains(it.key(), "speed") || contains(it.key(), "velocity") || contains(it.key(), "boost")))
                    vx = std::max(vx, std::abs(it.value().get<float>()));
    }
    vAny = std::max({vAny, vx, up});
    vx_ = (vx + carry) * TimeBound::kMargin;
    vAny_ = (vAny + carry) * TimeBound::kMargin;
    // Where each section starts: the level's start (Nova's feet), then each section's end waypoint.
    const auto& ends = course.sectionEnds();
    const auto& wps = course.waypoints();
    // Each waypoint's touch: its entity's box and her half width either side (as TimeBound), else ± 64 px.
    const float half = 0.5f * w.player().config().size.x + 4.0f;
    for (const Waypoint& wp : wps) {
        const LevelEntity* e = wp.objectId.empty() ? nullptr : const_cast<GameWorld&>(w).entity(wp.objectId);
        boxes_.push_back(e ? Box{e->box.x - half, e->box.right() + half} : Box{wp.feet.x - 64.0f, wp.feet.x + 64.0f});
    }
    for (size_t s = 0; s < ends.size(); ++s)
        startFeet_.push_back(s == 0 ? w.player().feet() : wps[static_cast<size_t>(ends[s - 1])].feet);
    waits_.assign(ends.size(), 0.0f);
    for (size_t i = 0; i < w.entities().size(); ++i)
        if (dynamic_cast<const CombatZoneEntity*>(w.entities()[i].get())) zoneIds_.push_back(w.entities()[i]->id());
    computeMoves();
}

void FinishBound::observe(float maxSpeedX, float maxSpeed) {
    seenX_ = std::max(seenX_, maxSpeedX);
    seen_ = std::max(seen_, maxSpeed);
    near_.observe(maxSpeedX, maxSpeed);
    computeMoves();
}

void FinishBound::computeMoves() {
    const auto& ends = course_.sectionEnds();
    const auto& wps = course_.waypoints();
    const float vx = std::max(vx_, seenX_ * TimeBound::kMargin), vAny = std::max({vAny_, vx, seen_ * TimeBound::kMargin});
    moveLb_.assign(ends.size(), 0.0f);
    if (recall_) return;  // (a return to an earlier place: no bound on a section's time)
    for (size_t s = 0; s < ends.size(); ++s) {
        const int from = s == 0 ? -1 : ends[s - 1], to = ends[s];
        // The level's distance along the section's waypoints (each from the one before), cushioned at both ends.
        float geo = 0.0f;
        for (int k = from + 1; k <= to; ++k) geo += wps[static_cast<size_t>(k)].fromPrev;
        const float byPath = cover(std::max(0.0f, TimeBound::kFieldScale * geo - 128.0f), vAny);
        // Horizontally, from where the section starts to its end waypoint (both ± 64 px).
        // Horizontally, from the box where the section starts (its first waypoint's, or her feet) to its end waypoint's.
        const Box sb = s == 0 ? Box{startFeet_[s].x, startFeet_[s].x} : boxes_[static_cast<size_t>(from)];
        moveLb_[s] = std::max(byPath, cover(gapX(sb.left, sb.right, boxes_[static_cast<size_t>(to)].left, boxes_[static_cast<size_t>(to)].right), vx));
    }
}

float FinishBound::cover(float gap, float v) const {
    if (gap <= 0.0f || v <= 0.0f) return 0.0f;
    // A teleport covers its distance at once, one now and one per cooldown: gap <= v t + d (1 + t / cd).
    if (reach_ > 0.0f) return gap <= reach_ ? 0.0f : (gap - reach_) / (v + reach_ / tpCooldown_);
    return gap / v;
}

float FinishBound::legTo(const GameWorld& w, int wp) const {
    const auto& wps = course_.waypoints();
    if (recall_ || wp < 0 || wp >= static_cast<int>(wps.size())) return 0.0f;
    const Vec2 feet = w.player().feet();
    const float vx = std::max({vx_, seenX_ * TimeBound::kMargin, std::abs(w.player().vel.x) * TimeBound::kMargin});
    const float vAny = std::max({vAny_, vx, seen_ * TimeBound::kMargin, w.player().vel.length() * TimeBound::kMargin});
    float lb = cover(gapX(feet.x, feet.x, boxes_[static_cast<size_t>(wp)].left, boxes_[static_cast<size_t>(wp)].right), vx);
    const float d = course_.distanceTo(wp, feet);
    if (std::isfinite(d)) lb = std::max(lb, cover(std::max(0.0f, TimeBound::kFieldScale * d - 64.0f), vAny));
    // A checkpoint also counts as passed when she is nearer to the next waypoint than it is (as TimeBound).
    if (wps[static_cast<size_t>(wp)].kind == Waypoint::Kind::Checkpoint && wp + 1 < static_cast<int>(wps.size())) {
        const float dn = course_.distanceTo(wp + 1, feet);
        const float pass = std::isfinite(dn) ? cover(std::max(0.0f, TimeBound::kFieldScale * (dn - (wps[static_cast<size_t>(wp) + 1].fromPrev - 24.0f))), vAny) : 0.0f;
        lb = std::min(lb, pass);
    }
    return lb;
}

void FinishBound::noteRoute(const GameWorld& w, size_t s) {
    for (const std::string& id : zoneIds_) {
        const auto* z = dynamic_cast<const CombatZoneEntity*>(const_cast<GameWorld&>(w).entity(id));
        if (!z || !(z->started() || z->cleared())) continue;
        if (std::any_of(arenas_.begin(), arenas_.end(), [&](const RouteArena& a) { return a.id == id; })) continue;
        RouteArena a;
        a.id = id;
        a.section = s;
        a.waves = static_cast<int>(z->waveCount());
        a.left = z->box.x;
        a.right = z->box.right();
        arenas_.push_back(a);
        if (s < waits_.size()) waits_[s] += kWaveDelay * static_cast<float>(std::max(0, a.waves - 1));
    }
}

float FinishBound::arenaPath(size_t s, float fromL, float fromR, const GameWorld* w) const {
    // Its arenas in the order the route fights them: from [fromL, fromR] to the first one's box, its waits
    // (what is left of them in `w`), to the next one, ..., from the last one's box to the section's end.
    const float vx = std::max(vx_, seenX_ * TimeBound::kMargin);
    float t = 0.0f, l = fromL, r = fromR;
    bool any = false;
    for (const RouteArena& a : arenas_) {
        if (a.section != s) continue;
        int done = 0;
        if (w)
            if (const auto* z = dynamic_cast<const CombatZoneEntity*>(const_cast<GameWorld*>(w)->entity(a.id))) {
                if (z->cleared()) continue;
                done = z->started() ? static_cast<int>(z->wavesDone()) : 0;
                if (z->started()) l = a.left, r = a.right;  // (she is in it: its doors are closed)
            }
        any = true;
        t += cover(gapX(l, r, a.left, a.right), vx);
        t += kWaveDelay * static_cast<float>(std::max(0, a.waves - 1 - done));
        l = a.left, r = a.right;
    }
    if (!any) return 0.0f;
    const Box& eb = boxes_[static_cast<size_t>(course_.sectionEnds()[s])];
    return t + cover(gapX(l, r, eb.left, eb.right), vx);
}

float FinishBound::section(size_t s) const {
    if (s >= moveLb_.size()) return 0.0f;
    const Box from = s == 0 ? Box{startFeet_[0].x, startFeet_[0].x} : boxes_[static_cast<size_t>(course_.sectionEnds()[s - 1])];
    return std::max(moveLb_[s], arenaPath(s, from.left, from.right, nullptr));
}

float FinishBound::total() const {
    float t = 0.0f;
    for (size_t s = 0; s < moveLb_.size(); ++s) t += section(s);
    return t;
}

float FinishBound::toSectionEnd(const GameWorld& w, size_t s, int wp) const {
    // The larger of admissible bounds: the time bound (her kit now), the leg (the level's kit), the arenas left.
    const float near = std::max(near_.toWaypoint(w, wp), legTo(w, wp));
    if (s >= moveLb_.size()) return near;
    const float x = w.player().feet().x;
    return std::max(near, arenaPath(s, x, x, &w));
}

float FinishBound::toFinish(const GameWorld& w, size_t s, int wp) const {
    float t = toSectionEnd(w, s, wp);
    for (size_t k = s + 1; k < moveLb_.size(); ++k) t += section(k);
    return t;
}

float Pruner::limit(size_t s, float startClock) const {
    if (s >= split.size() || split[s] < 0.0f) return 1.0e9f;
    const float late = s < startSplit.size() && startSplit[s] >= 0.0f ? std::max(0.0f, startClock - startSplit[s]) : 0.0f;
    return split[s] + late + slack;
}

Pruner::Why Pruner::why(const GameWorld& w, size_t s, int wp, float clock, float startClock) const {
    if (!active()) return kKept;
    // The finish (2.111): admissible, whatever the state carries.
    if (rule != Rule::Split && finish && bestFinish > 0.0f && clock + finish->toFinish(w, s, wp) > bestFinish + slack) return kFinish;
    if (rule == Rule::Finish && finish && bestFinish > 0.0f) return kKept;
    // The split: before 2.111 always; since, only for a section started no earlier than the best run's.
    if (rule == Rule::Hybrid && finish && s < startSplit.size() && startSplit[s] >= 0.0f && startClock + 1.0e-4f < startSplit[s]) return kKept;
    const float lim = limit(s, startClock);
    if (lim >= 1.0e8f) return kKept;
    if (clock > lim) return kSplit;
    return clock + bound->toWaypoint(w, wp) > lim ? kSplit : kKept;
}

Pruner Pruner::from(const TimeBound& b, const RunStudy& best, float slack) {
    Pruner p;
    p.bound = &b;
    p.slack = slack;
    if (!best.finishes()) return p;
    p.bestFinish = best.clock;
    for (size_t s = 0; s < best.ends.size(); ++s) {
        p.split.push_back(best.splitAt(s));
        p.startSplit.push_back(s == 0 ? (best.clockAt.empty() ? 0.0f : best.clockAt[0]) : best.splitAt(s - 1));
    }
    return p;
}

std::vector<float> theoreticalTimes(Sim& sim, const RunStudy& best, const ContentDatabase* content) {
    sim.arena().restore(sim.origin());
    FinishBound fb(sim.course(), sim.world(), content);
    fb.observe(best.maxSpeedX, best.maxSpeed);
    // The route's arenas, section by section, as the best run fights them.
    const size_t n = std::min(best.exitAt, best.frames.size());
    size_t s = 0;
    for (size_t i = 0; i < n && !best.ends.empty(); ++i) {
        sim.arena().step(best.frames[i]);
        while (s < best.ends.size() && i + 1 > best.ends[s]) ++s;
        fb.noteRoute(sim.world(), std::min(s, best.ends.size() - 1));
    }
    sim.arena().restore(sim.origin());
    std::vector<float> out;
    for (size_t k = 0; k < fb.sections(); ++k) out.push_back(fb.section(k));
    return out;
}

}  // namespace cosmic::tas
