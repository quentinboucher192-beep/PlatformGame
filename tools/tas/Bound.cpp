#include "tools/tas/Bound.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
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

// 2.111.1: what the floor knows of Nova's movement (game/player, game/powers, game/gameplay/entities).
constexpr float kSlideFade = 380.0f;   // Player::stepSlide: a slide's speed fades at 380 px/s²
constexpr float kHurtFade = 500.0f;    // Player::fixedUpdate, Hurt: 500 px/s²
constexpr float kKnockScale = 2.0f;    // Player::takeDamage: the knockback × 2 at most
constexpr float kSpikePush = 200.0f;   // SpikesEntity: a side spike pushes her out at 200 px/s
constexpr float kShieldPush = 46.0f;   // ShieldPower: out of a plasma curtain, 46 px at most
constexpr float kSpanPad = 256.0f;     // px around a section's waypoints: its span (platforms, energy)

/// The behaviors whose effect on her movement the floor knows: any other one moves her in a way it does not
/// (its sections keep the 2.111 bound).
bool knownBehavior(const std::string& b) {
    static const char* const kKnown[] = {"dash",       "air_dash", "impulse",      "grapple",     "glide",      "ground_pound", "teleport",
                                         "recall",     "air_jump", "wave",         "charge_shot", "boomerang",  "boomerang_charge",
                                         "plasma_bomb", "shield",  "decoy",        "frost_nova",  "magnet",     "time_slow"};
    for (const char* k : kKnown)
        if (b == k) return true;
    return false;
}

/// Every « power » an event of the level grants (EventSystem: an action's « power »), wherever it is.
void eventPowers(const Json& j, std::vector<std::string>& out) {
    if (j.is_object()) {
        for (auto it = j.begin(); it != j.end(); ++it) {
            if (it.key() == "power" && it.value().is_string()) out.push_back(it.value().get<std::string>());
            else eventPowers(it.value(), out);
        }
    } else if (j.is_array()) {
        for (const Json& x : j) eventPowers(x, out);
    }
}

}  // namespace

float FinishBound::Kit::reach(float t, float start0) const {
    float r = vBase * t + start0;
    if (carry > 0.0f) {
        float ride = 0.0f;
        for (const Vec2& p : rides) ride += p.x * (1.0f + std::floor(t / std::max(kSimDt, p.y)));
        r += carryFree ? carry * t : std::min(carry * t, ride);
    }
    const float e = energy + regen * t;
    for (const Use& u : uses) {
        float n = 1.0f + std::floor(t / std::max(kSimDt, u.every));
        if (u.cost > 0.0f && !freeEnergy) n = std::min(n, std::floor(e / u.cost));
        r += std::max(0.0f, n) * u.gain;
    }
    return r;
}

float FinishBound::Kit::cover(float gap, float start0) const {
    if (gap <= 0.0f || reach(0.0f, start0) >= gap) return 0.0f;
    // reach() never decreases with time: the largest time that still falls short (never above the truth).
    float lo = 0.0f, hi = gap / std::max(1.0f, vBase) + 1.0f;
    while (reach(hi, start0) < gap && hi < 1.0e6f) hi *= 2.0f;
    for (int i = 0; i < 48; ++i) {
        const float mid = 0.5f * (lo + hi);
        if (reach(mid, start0) >= gap) hi = mid;
        else lo = mid;
    }
    return lo;
}

FinishBound::FinishBound(const Course& course, const GameWorld& w, const ContentDatabase* content)
    : course_(course), content_(content), cfg_(w.player().config()), near_(course, w) {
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

    // 2.111.1: the kits. The slowest a speed over her sustained one fades: a slide, the air without a direction
    // held (Player::stepMovement), on the ground, hurt.
    aMin_ = std::max(1.0f, std::min({kSlideFade, c.airDeceleration * c.airControl, c.groundDeceleration, kHurtFade}));
    // Where a run can take each power: the start's, the events', those carried now from the first section; a
    // tablet's from the section of the route it is on — its segment between two waypoints with the least detour
    // (the level's distances), the earliest of those within 96 px of it; out of the level's reach: the first.
    auto addSource = [&](const std::string& id, size_t from) {
        for (Source& x : sources_)
            if (x.power == id) {
                x.from = std::min(x.from, from);
                return;
            }
        sources_.push_back({id, from});
    };
    for (const std::string& id : w.level().startPowers) addSource(id, 0);
    for (const auto& pw : w.player().powers()) addSource(pw->def().id, 0);
    {
        std::vector<std::string> ev;
        for (const LevelEvent& e : w.level().events)
            for (const EventAction& a : e.actions) eventPowers(a.params, ev);
        for (const std::string& id : ev) addSource(id, 0);
    }
    auto sectionOfWaypoint = [&](size_t k) {
        size_t s = 0;
        while (s + 1 < ends.size() && static_cast<size_t>(ends[s]) < k) ++s;
        return s;
    };
    for (const LevelObject& o : w.level().objects) {
        const Vec2 at{o.rect.x + 0.5f * o.rect.w, o.rect.y + o.rect.h};
        Thing t;
        t.left = o.rect.x;
        t.right = o.rect.x + o.rect.w;
        if (o.type == "power_unlock") {
            const std::string id = o.propStr("power", "dash");
            size_t from = 0;
            if (!wps.empty()) {
                std::vector<float> detour(wps.size(), 1.0e30f);
                float best = 1.0e30f;
                for (size_t k = 0; k < wps.size(); ++k) {
                    const float before = k == 0 ? (at - startFeet_.front()).length() : course.distanceTo(static_cast<int>(k) - 1, at);
                    const float after = course.distanceTo(static_cast<int>(k), at);
                    if (!std::isfinite(before) || !std::isfinite(after)) continue;
                    detour[k] = before + after - wps[k].fromPrev;
                    best = std::min(best, detour[k]);
                }
                if (best < 1.0e29f)
                    for (size_t k = 0; k < wps.size(); ++k)
                        if (detour[k] <= best + 96.0f) {
                            from = sectionOfWaypoint(k);
                            break;
                        }
            }
            addSource(id, from);
            t.kind = Thing::Kind::Tablet;
            things_.push_back(t);
        } else if (o.type == "moving_platform" || o.type == "bubble") {
            // MovingPlatformEntity: from its place to +(dx, dy) and back (its waits at both ends), or around its centre.
            const float dx = o.prop<float>("dx", o.type == "bubble" ? 0.0f : 128.0f), dy = o.prop<float>("dy", 0.0f);
            const float speed = std::abs(o.prop<float>("speed", 60.0f)), len = std::max(1.0f, std::hypot(dx, dy));
            t.kind = Thing::Kind::Platform;
            t.left = std::min(o.rect.x, o.rect.x + dx) - len;
            t.right = std::max(o.rect.x + o.rect.w, o.rect.x + o.rect.w + dx) + len;
            const bool free = o.type == "bubble" || o.prop<bool>("orbit", false);
            t.speed = free ? speed : speed * std::abs(dx) / len;
            t.ride = std::abs(dx);
            t.cycle = free || speed <= 0.0f ? 0.0f : 2.0f * (len / speed + std::max(0.0f, o.prop<float>("wait", 0.6f)));
            if (t.speed > 0.0f) things_.push_back(t);
        } else if (o.type == "shard" || o.type == "energy_orb") {
            t.kind = Thing::Kind::Energy;
            t.amount = o.type == "shard" ? 4.0f : std::max(0.0f, o.prop<float>("amount", 40.0f));  // CollectibleEntity
            things_.push_back(t);
        } else if (o.type == "enemy") {
            t.kind = Thing::Kind::Enemy;  // (its drops: energy orbs)
            things_.push_back(t);
        } else if (o.type == "conveyor") {
            t.kind = Thing::Kind::Pusher;  // (a boss's belt carries her at its speed: not known here)
            things_.push_back(t);
        }
    }
    seenInX_.assign(ends.size(), 0.0f);
    forcedLoose_.assign(ends.size(), 0);
    buildKits();
    computeMoves();
}

void FinishBound::buildKits() {
    const auto& ends = course_.sectionEnds();
    const auto& wps = course_.waypoints();
    const PlayerConfig& c = cfg_;
    kits_.assign(ends.size(), Kit{});
    powerBits_.clear();
    for (const Source& x : sources_)
        if (std::none_of(powerBits_.begin(), powerBits_.end(), [&](const auto& b) { return b.first == x.power; }))
            powerBits_.emplace_back(x.power, static_cast<int>(powerBits_.size()));
    const bool tooMany = powerBits_.size() > 64;  // (no mask then: every kit judged as the 2.111 bound)
    for (size_t s = 0; s < ends.size(); ++s) {
        Kit& k = kits_[s];
        // Its span: where it starts, its waypoints, a margin.
        float L = startFeet_[s].x, R = startFeet_[s].x;
        for (int i = s == 0 ? 0 : ends[s - 1]; i <= ends[s]; ++i) {
            L = std::min({L, wps[static_cast<size_t>(i)].feet.x, boxes_[static_cast<size_t>(i)].left});
            R = std::max({R, wps[static_cast<size_t>(i)].feet.x, boxes_[static_cast<size_t>(i)].right});
        }
        L -= kSpanPad;
        R += kSpanPad;
        // Her own movement: running, the slide (chained, it keeps slideSpeed: a jump out of it keeps its speed),
        // a wall jump, swimming.
        float vBase = std::max({c.maxRunSpeed, c.walkSpeed, c.slideSpeed, std::abs(c.wallJumpVelocity.x), 1.1f * c.maxRunSpeed, c.swimSpeed});
        float vAny = std::max({c.fastFallSpeed, c.maxFallSpeed, c.jumpVelocity(), c.doubleJumpVelocity(), std::abs(c.wallJumpVelocity.y),
                               std::abs(c.knockback.y), c.climbSpeed, 1.5f * c.swimSpeed, 390.0f /* a hazard's launch */});
        k.energy = c.maxEnergy;
        k.regen = c.energyRegen;
        float grappleGain = 0.0f, releaseExcess = 0.0f, vxInst = 0.0f;
        std::vector<std::pair<float, Kit::Use>> kicks;  // (recoil, its use) — their gain needs the cap below
        for (const Source& x : sources_) {
            if (x.from > s) continue;
            if (std::find(k.powers.begin(), k.powers.end(), x.power) != k.powers.end()) continue;
            k.powers.push_back(x.power);
            for (const auto& b : powerBits_)
                if (b.first == x.power && b.second < 64) k.mask |= uint64_t(1) << b.second;
            const PowerDefinition* d = content_ ? content_->power(x.power) : nullptr;
            if (!d) continue;  // (a tablet of a power this game does not know stays inert)
            const std::string& b = d->behavior;
            if (!knownBehavior(b)) {
                k.loose = true;
                continue;
            }
            const float every = std::max(kSimDt, d->cooldown);
            if (b == "dash") {
                const float speed = std::abs(d->param("speed", 430.0f)) * kExact, dur = std::max(kSimDt, d->param("duration", 0.16f));
                vxInst = std::max(vxInst, speed);
                vAny = std::max(vAny, speed);
                k.uses.push_back({x.power, 0.0f, std::max(every, dur), d->energyCost});  // (gain set below: vBase may grow)
            } else if (b == "teleport") {
                k.uses.push_back({x.power, std::abs(d->param("distance", 80.0f)) * kExact, every, d->energyCost});
            } else if (b == "grapple") {
                const float pull = std::abs(d->param("pullSpeed", 430.0f)) * kExact, range = std::abs(d->param("range", 170.0f)) * kExact;
                vxInst = std::max(vxInst, pull);
                vAny = std::max({vAny, pull, std::abs(d->param("releaseBoost", 230.0f)) * kExact});
                releaseExcess = std::max(releaseExcess, 0.5f * pull);  // (its release: half its pull, GrapplePower::release)
                grappleGain = std::max(grappleGain, range);
                k.uses.push_back({x.power, 0.0f, every, d->energyCost});
            } else if (b == "glide") {
                vBase = std::max(vBase, std::abs(d->param("airSpeed", 175.0f)));
            } else if (b == "wave" || b == "charge_shot") {
                // In the air, a shot pushes her back by its recoil (forward when she shoots behind her).
                kicks.push_back({std::abs(d->param("recoil", b == "wave" ? 40.0f : 70.0f)) * kExact, Kit::Use{x.power, 0.0f, every, d->energyCost}});
            } else if (b == "shield") {
                k.uses.push_back({x.power, kShieldPush, std::max(every, d->duration), d->energyCost});
            } else if (b == "impulse") {
                vAny = std::max(vAny, std::abs(d->param("velocity", 380.0f)) * kExact);  // (her horizontal speed × 0.8)
            } else if (b == "ground_pound") {
                vAny = std::max(vAny, std::abs(d->param("diveSpeed", 560.0f)) * kExact);
            } else if (b == "recall") {
                k.noBound = true;
            }
        }
        vBase *= kExact;
        // The gains over vBase now that it is known: a dash's (its speed over vBase for its duration), a grapple's
        // (its pull over its range, at its speed instead of vBase, then its release fading).
        releaseExcess = std::max(0.0f, releaseExcess - vBase);
        for (Kit::Use& u : k.uses) {
            const PowerDefinition* d = content_ ? content_->power(u.what) : nullptr;
            if (!d) continue;
            if (d->behavior == "dash") u.gain = std::max(0.0f, std::abs(d->param("speed", 430.0f)) * kExact - vBase) * std::max(kSimDt, d->param("duration", 0.16f));
            else if (d->behavior == "grapple") {
                const float pull = std::abs(d->param("pullSpeed", 430.0f)) * kExact;
                u.gain = grappleGain * std::max(0.0f, 1.0f - vBase / std::max(1.0f, pull)) + releaseExcess * releaseExcess / (2.0f * aMin_);
            }
        }
        // What fades: a knockback (× 2 at most, or a spike's push), at most once per invulnerability; the shots'
        // recoils. The excess over vBase they can pile up, then each one's area: Δ (2 cap − Δ) / (2 a).
        const float knock = std::max(std::abs(c.knockback.x) * kKnockScale, kSpikePush) * kExact;
        const float knockExcess = std::max(0.0f, knock - vBase);
        float cap = std::max(knockExcess, releaseExcess);
        for (const auto& kk : kicks) cap += kk.first;
        k.uses.push_back({"knockback", knockExcess * knockExcess / (2.0f * aMin_), std::max(kSimDt, c.invulnerability), 0.0f});
        for (auto& kk : kicks) {
            kk.second.gain = kk.first * (2.0f * cap - kk.first) / (2.0f * aMin_);
            k.uses.push_back(kk.second);
        }
        k.vBase = vBase;
        k.vxInst = std::max({vxInst, vBase + cap, knock});
        // What a state may carry into the section over vBase: a dash or a grapple under way, the kicks fading.
        float under = cap * cap / (2.0f * aMin_);
        for (const Kit::Use& u : k.uses)
            if (const PowerDefinition* d = content_ ? content_->power(u.what) : nullptr; d && (d->behavior == "dash" || d->behavior == "grapple"))
                under = std::max(under, u.gain);
        k.start = under;
        // Its span: the platforms that carry her, the energy she finds there, what pushes her unknown.
        float carryAny = 0.0f;
        for (const Thing& t : things_) {
            if (t.right < L || t.left > R) continue;
            switch (t.kind) {
                case Thing::Kind::Platform:
                    k.carry = std::max(k.carry, t.speed * kExact);
                    carryAny = std::max(carryAny, t.speed);
                    if (t.cycle <= 0.0f) k.carryFree = true;
                    else k.rides.push_back({t.ride * kExact, t.cycle});
                    break;
                case Thing::Kind::Energy: k.energy += t.amount; break;
                case Thing::Kind::Tablet:
                case Thing::Kind::Enemy: k.freeEnergy = true; break;  // (each exchange refills 100; enemies drop orbs)
                case Thing::Kind::Pusher: k.loose = true; break;
            }
        }
        // Any direction (the level's distance): falls, launches, every speed of the kit; margin kept (launchers,
        // winds, the best run's fastest).
        k.vAny = (std::max({vAny, k.vxInst, seen_}) + carryAny) * TimeBound::kMargin;
        if (s < forcedLoose_.size() && forcedLoose_[s]) k.loose = true;
        if (tooMany) k.loose = true;
    }
}

void FinishBound::observe(float maxSpeedX, float maxSpeed) {
    seenX_ = std::max(seenX_, maxSpeedX);
    seen_ = std::max(seen_, maxSpeed);
    near_.observe(maxSpeedX, maxSpeed);
    buildKits();
    computeMoves();
}

void FinishBound::computeMoves() {
    const auto& ends = course_.sectionEnds();
    const auto& wps = course_.waypoints();
    const float vx = std::max(vx_, seenX_ * TimeBound::kMargin), vAny = std::max({vAny_, vx, seen_ * TimeBound::kMargin});
    moveLb_.assign(ends.size(), 0.0f);
    looseLb_.assign(ends.size(), 0.0f);
    for (size_t s = 0; s < ends.size(); ++s) {
        const int from = s == 0 ? -1 : ends[s - 1], to = ends[s];
        // The level's distance along the section's waypoints (each from the one before), cushioned at both ends.
        float geo = 0.0f;
        for (int k = from + 1; k <= to; ++k) geo += wps[static_cast<size_t>(k)].fromPrev;
        const float path = std::max(0.0f, TimeBound::kFieldScale * geo - 128.0f);
        // Horizontally, from the box where the section starts (its first waypoint's, or her feet) to its end waypoint's.
        const Box sb = s == 0 ? Box{startFeet_[s].x, startFeet_[s].x} : boxes_[static_cast<size_t>(from)];
        const float gapLoose = gapX(sb.left, sb.right, boxes_[static_cast<size_t>(to)].left, boxes_[static_cast<size_t>(to)].right);
        // 2.111: the level's whole kit, +25 % (none with a power that brings her back).
        if (!recall_) looseLb_[s] = std::max(cover(path, vAny), cover(gapLoose, vx));
        // 2.111.1: a checkpoint also passed a little past it (Course::measure: nearer to the next waypoint).
        const Box fs = s == 0 ? sb : floorBox(from), fe = floorBox(to);
        const float gap = gapX(fs.left, fs.right, fe.left, fe.right);
        // 2.111.1: its own kit (the larger of two admissible bounds).
        const Kit& k = kits_[s];
        if (k.noBound) moveLb_[s] = 0.0f;
        else if (k.loose || loose_) moveLb_[s] = looseLb_[s];
        else moveLb_[s] = std::max({looseLb_[s], cover(path, k.vAny), k.cover(gap, k.start)});
    }
    // Each section's floor and its 2.111 one, with its route's arenas (read by every check of the search).
    sectionLb_.assign(ends.size(), 0.0f);
    looseSectionLb_.assign(ends.size(), 0.0f);
    for (size_t s = 0; s < ends.size(); ++s) {
        const Box from = s == 0 ? Box{startFeet_[0].x, startFeet_[0].x} : floorBox(ends[s - 1]);
        sectionLb_[s] = std::max(moveLb_[s], arenaPath(s, from.left, from.right, nullptr, false));
        looseSectionLb_[s] = std::max(looseLb_[s], arenaPath(s, from.left, from.right, nullptr, true));
    }
}

float FinishBound::cover(float gap, float v) const {
    if (gap <= 0.0f || v <= 0.0f) return 0.0f;
    // A teleport covers its distance at once, one now and one per cooldown: gap <= v t + d (1 + t / cd).
    if (reach_ > 0.0f) return gap <= reach_ ? 0.0f : (gap - reach_) / (v + reach_ / tpCooldown_);
    return gap / v;
}

FinishBound::Box FinishBound::floorBox(int k) const {
    Box b = boxes_[static_cast<size_t>(k)];
    if (course_.waypoints()[static_cast<size_t>(k)].kind == Waypoint::Kind::Checkpoint) b.left -= kPassPad, b.right += kPassPad;
    return b;
}

float FinishBound::coverIn(size_t s, float gap, float start0, bool loose) const {
    if (s >= kits_.size()) return 0.0f;
    const Kit& k = kits_[s];
    if (k.noBound) return 0.0f;
    if (loose || k.loose || loose_) return cover(gap, std::max(vx_, seenX_ * TimeBound::kMargin));
    return k.cover(gap, start0);
}

uint64_t FinishBound::carried(const GameWorld& w) const {
    uint64_t m = 0;
    for (const auto& pw : w.player().powers()) {
        const std::string& id = pw->def().id;
        bool found = false;
        for (const auto& b : powerBits_)
            if (b.first == id && b.second < 64) {
                m |= uint64_t(1) << b.second;
                found = true;
                break;
            }
        if (!found) return ~uint64_t(0);  // (a power the level does not give: judged with the 2.111 bound)
    }
    return m;
}

float FinishBound::legTo(const GameWorld& w, size_t s, int wp) const {
    const auto& wps = course_.waypoints();
    if (recall_ || wp < 0 || wp >= static_cast<int>(wps.size())) return 0.0f;
    const Player& p = w.player();
    const Vec2 feet = p.feet();
    const float vx = std::max({vx_, seenX_ * TimeBound::kMargin, std::abs(p.vel.x) * TimeBound::kMargin});
    const float vAnyLoose = std::max({vAny_, vx, seen_ * TimeBound::kMargin, p.vel.length() * TimeBound::kMargin});
    const float gap = gapX(feet.x, feet.x, boxes_[static_cast<size_t>(wp)].left, boxes_[static_cast<size_t>(wp)].right);
    const float d = course_.distanceTo(wp, feet);
    const float path = std::isfinite(d) ? std::max(0.0f, TimeBound::kFieldScale * d - 64.0f) : 0.0f;
    // 2.111: the level's kit, +25 %.
    float lb = std::max(cover(gap, vx), cover(path, vAnyLoose));
    // 2.111.1: its section's kit, when she carries no power it lacks; what her speed now adds as it fades.
    if (s < kits_.size()) {
        const Kit& k = kits_[s];
        if (k.noBound) return 0.0f;
        if (!k.loose && !loose_ && (carried(w) & ~k.mask) == 0) {
            const float e = std::max(0.0f, std::abs(p.vel.x) - k.vBase);
            const float start0 = std::max(k.start, e * e / (2.0f * aMin_));
            lb = std::max({lb, k.cover(gap, start0), cover(path, std::max(k.vAny, p.vel.length() * TimeBound::kMargin))});
        }
    }
    // A checkpoint also counts as passed when she is nearer to the next waypoint than it is (as TimeBound).
    if (wps[static_cast<size_t>(wp)].kind == Waypoint::Kind::Checkpoint && wp + 1 < static_cast<int>(wps.size())) {
        const float dn = course_.distanceTo(wp + 1, feet);
        const float pass = std::isfinite(dn) ? cover(std::max(0.0f, TimeBound::kFieldScale * (dn - (wps[static_cast<size_t>(wp) + 1].fromPrev - 24.0f))), vAnyLoose) : 0.0f;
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
        computeMoves();  // (the floors' arenas)
    }
    // 2.111.1: the kits checked on the route. A power it carries before the section its tablet was placed in, a
    // horizontal speed the section's kit cannot give (something unknown moved her): the kits corrected.
    if (s >= kits_.size()) return;
    bool rebuild = false;
    for (const auto& pw : w.player().powers()) {
        const std::string& id = pw->def().id;
        auto it = std::find_if(sources_.begin(), sources_.end(), [&](const Source& x) { return x.power == id; });
        if (it == sources_.end()) sources_.push_back({id, s}), rebuild = true;
        else if (it->from > s) it->from = s, rebuild = true;
    }
    const float vx = std::abs(w.player().vel.x);
    seenInX_[s] = std::max(seenInX_[s], vx);
    if (!forcedLoose_[s] && !kits_[s].loose && vx > kits_[s].vxInst + 1.0f) forcedLoose_[s] = 1, rebuild = true;
    if (rebuild) {
        buildKits();
        computeMoves();
    }
}

float FinishBound::arenaPath(size_t s, float fromL, float fromR, const GameWorld* w, bool loose) const {
    // Its arenas in the order the route fights them: from [fromL, fromR] to the first one's box, its waits
    // (what is left of them in `w`), to the next one, ..., from the last one's box to the section's end.
    const float start0 = s < kits_.size() ? kits_[s].start : 0.0f;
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
        t += coverIn(s, gapX(l, r, a.left, a.right), start0, loose);
        t += kWaveDelay * static_cast<float>(std::max(0, a.waves - 1 - done));
        l = a.left, r = a.right;
    }
    if (!any) return 0.0f;
    const Box eb = floorBox(course_.sectionEnds()[s]);
    return t + coverIn(s, gapX(l, r, eb.left, eb.right), start0, loose);
}

float FinishBound::section(size_t s) const { return s < sectionLb_.size() ? sectionLb_[s] : 0.0f; }

float FinishBound::looseSection(size_t s) const { return s < looseSectionLb_.size() ? looseSectionLb_[s] : 0.0f; }

float FinishBound::total() const {
    float t = 0.0f;
    for (size_t s = 0; s < moveLb_.size(); ++s) t += section(s);
    return t;
}

float FinishBound::toSectionEnd(const GameWorld& w, size_t s, int wp) const {
    // The larger of admissible bounds: the time bound (her kit now), the leg (the section's kit), the arenas left.
    const float near = std::max(near_.toWaypoint(w, wp), legTo(w, s, wp));
    if (s >= moveLb_.size()) return near;
    const float x = w.player().feet().x;
    const bool tight = s < kits_.size() && !kits_[s].loose && (carried(w) & ~kits_[s].mask) == 0;
    return std::max(near, arenaPath(s, x, x, &w, !tight));
}

float FinishBound::toFinish(const GameWorld& w, size_t s, int wp) const {
    float t = toSectionEnd(w, s, wp);
    const uint64_t have = carried(w);
    // (a later section's floor counts its kit; a state carrying a power that kit lacks: the 2.111 one)
    for (size_t k = s + 1; k < moveLb_.size(); ++k) t += (have & ~kits_[k].mask) == 0 ? section(k) : looseSection(k);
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

std::vector<float> theoreticalTimes(Sim& sim, const RunStudy& best, const ContentDatabase* content, bool floor2111) {
    sim.arena().restore(sim.origin());
    FinishBound fb(sim.course(), sim.world(), content);
    if (floor2111) fb.useLoose();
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
