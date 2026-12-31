// The enemy shots with rules of their own (« projectiles à comportement »): see EnemyProjectiles.h.

#include "game/enemies/EnemyProjectiles.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "engine/core/DetMath.h"
#include "engine/physics/Collision.h"
#include "engine/rendering/Parallax.h"
#include "engine/rendering/Renderer.h"
#include "game/enemies/Enemy.h"
#include "game/enemies/ShotRules.h"
#include "game/gameplay/AttackFx.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/Afflictions.h"

namespace cosmic {

namespace {

constexpr float kFuseBlast = 40.0f;   // the blast of a fuse without an explosionRadius
constexpr float kKnockSpeed = 250.0f; // a fuse knocked away by Nova's blow
constexpr float kHop = 40.0f;         // a rebound off a floor slower than this (px/s): it hops no more
constexpr float kMineBlast = 36.0f;   // the blast of a mine without an explosionRadius
constexpr float kMineDelay = 0.3f;    // a mine set off blows this long after (a beep: a chance to jump away)
constexpr float kMineLife = 15.0f;    // a mine lying longer than this goes out (harmless)
constexpr float kOrbitTurn = 3.2f;    // orbiting its shooter first: radians a second (about a turn in 2 s)

/// Seconds between two beeps of a fuse with `left` seconds to go: faster and faster.
float beepEvery(float left) { return std::clamp(left * 0.2f, 0.08f, 0.5f); }

/// How far above the surface it lies (its centre): its bottom on it.
float restLift(const Projectile& p) { return std::clamp(p.radius, 1.5f, 6.0f); }

/// The scenery between `from` and `to` for a shot: the solids (as every enemy shot meets them), and the tops of the
/// one-way platforms when it comes down onto them (`tops`).
std::optional<std::pair<Vec2, Vec2>> sceneryHit(GameWorld& w, Vec2 from, Vec2 to, bool tops) {
    const PhysicsWorld& ph = w.physics();
    std::optional<std::pair<Vec2, Vec2>> best;
    float bestT = 2.0f;
    if (auto t = ph.raycast(from, to, false, ColliderTag::EnemyOnly)) {
        // The axis whose move alone hits the scenery tells the surface (as the bounces of the plasma bomb).
        const bool hx = ph.raycast(from, {to.x, from.y}, false, ColliderTag::EnemyOnly).has_value();
        const bool hy = ph.raycast(from, {from.x, to.y}, false, ColliderTag::EnemyOnly).has_value();
        Vec2 n;
        if (hx) n.x = to.x > from.x ? -1.0f : 1.0f;
        if (hy || !hx) n.y = to.y > from.y ? -1.0f : 1.0f;
        bestT = *t;
        best = std::make_pair(from + (to - from) * *t, n);
    }
    if (tops && to.y > from.y) {
        const Rect area{std::min(from.x, to.x), from.y, std::abs(to.x - from.x) + 1.0f, to.y - from.y + 1.0f};
        ph.forEachIn(area, [&](const Collider& c) {
            if (!c.enabled || c.kind != ColliderKind::OneWay || (c.tags & (ColliderTag::EnemyOnly | ColliderTag::Teammate))) return;
            const float top = c.box.y;
            if (from.y > top || to.y < top) return;
            const float t = (top - from.y) / (to.y - from.y);
            const float x = from.x + (to.x - from.x) * t;
            if (x < c.box.x || x > c.box.right() || t >= bestT) return;
            bestT = t;
            best = std::make_pair(Vec2{x, top}, Vec2{0.0f, -1.0f});
        });
    }
    return best;
}

}  // namespace

// ------------------------------------------------------------------ launch

void EnemyShots::arm(const AttackDef& a, Projectile& p, const Enemy& shooter, int index, int count) {
    if (!a.shot.any() && a.bounces <= 0) return;  // `bounces`: the shots of a projectile type ricochet
    const ShotRules& r = a.shot;
    p.rules = std::make_shared<const ShotRules>(r);
    ShotState& s = p.st;
    s.shooter = shooter.uid();
    s.home = p.pos;
    s.speed = p.vel.length();
    if (s.speed > 0.01f) s.dir = p.vel / s.speed;
    s.fall = p.gravity > 0.0f ? p.gravity : 600.0f;
    s.gravity = a.gravity;
    p.bounces = a.bounces;
    p.pierce = r.pierce;
    s.hp = r.shotHp;
    if (r.boomerang) {
        // Out to the attack's range, then back: it flies straight, never falls.
        s.reach = std::clamp(a.range, 48.0f, 600.0f);
        p.gravity = 0.0f;
        p.life = std::max(p.life, 2.0f * s.reach / std::max(40.0f, s.speed) + 3.0f);
        p.hitSound.clear();
    }
    if (r.orbitFirst > 0.0f && a.type != AttackType::Rain && a.type != AttackType::Eruption) {
        // It circles its shooter first (the volley spread evenly round it), then flies at Nova at the attack's speed.
        s.orbit = r.orbitFirst;
        s.radius = r.orbitRadius > 0.0f ? r.orbitRadius : std::max(shooter.box.w, shooter.box.h) * 0.5f + 14.0f;
        s.angle = 2.0f * kPi * static_cast<float>(index) / static_cast<float>(std::max(1, count));
        s.home = shooter.center();
        s.speed = std::max(40.0f, a.projectileSpeed);
        p.pos = p.prevPos = s.home + Vec2{dmath::cos(s.angle), dmath::sin(s.angle)} * s.radius;
        p.gravity = 0.0f;
        p.life += r.orbitFirst;
        p.homingTime += r.orbitFirst;  // its guidance counts from its launch
    }
    if (r.mine) {
        // It falls to the ground (thrown straight, it drops), lies there and arms.
        if (p.gravity <= 0.0f) p.gravity = s.fall;
        s.arm = r.armSeconds;
        p.life = kMineLife + 5.0f;  // its flight, then its time on the ground (step)
        p.hitSound.clear();
    }
    if (r.sticky > 0.0f) p.life = std::max(p.life, r.sticky + 4.0f);  // its flight, its time stuck, its fall
    if (r.fuse > 0.0f) {
        s.fuse = r.fuse;
        p.life = r.fuse + 1.0f;  // its fuse ends it, never its life
        p.hitSound.clear();
    }
}

// ------------------------------------------------------------------ one step

void EnemyShots::step(GameWorld& w, Projectile& p, float dt) {
    const ShotRules& r = *p.rules;
    ShotState& s = p.st;
    p.prevPos = p.pos;
    p.age += dt;
    p.life -= dt;
    if (s.immune > 0.0f) s.immune -= dt;
    if (s.flash > 0.0f) s.flash -= dt;
    if (r.fuse > 0.0f) {
        // Its countdown: beeps faster and faster (and its light blinks with them, draw()), then its blast.
        s.fuse -= dt;
        if (s.fuse <= 0.0f) {
            finish(w, p, p.pos, true);
            return;
        }
        s.beep -= dt;
        if (s.beep <= 0.0f) {
            s.beep = beepEvery(s.fuse);
            const float k = 1.0f - std::clamp(s.fuse / r.fuse, 0.0f, 1.0f);
            w.playSound("sounds/timer_tick.wav", p.pos, 0.35f + 0.35f * k, 1.0f + 0.5f * k);
        }
    }
    if (r.mine && s.resting && mineStep(w, p, dt)) return;
    if (p.life <= 0.0f) {
        if (r.mine && r.fuse <= 0.0f) {
            p.alive = false;  // a mine nobody came near goes out, harmless
            w.particles().emit("projectile_burst", p.pos, 0.5f);
            return;
        }
        finish(w, p, p.pos, false);
        return;
    }
    if (s.orbit > 0.0f) {
        orbitStep(w, p, dt);
        touch(w, p);
        return;
    }
    if (s.stuck >= 0.0f) {
        // Stuck where it hit: with a fuse it stays until it blows; else it drops after `sticky` seconds.
        if (r.fuse <= 0.0f) s.stuck -= dt;
        if (s.stuck > 0.0f || r.fuse > 0.0f) {
            touch(w, p);
            return;
        }
        s.stuck = -1.0f;
        s.dropped = true;  // it falls and bursts where it lands
        p.gravity = s.fall;
        p.vel = s.normal * 20.0f;
        w.particles().emit("split_splash", p.pos, 0.4f);
    }
    if (s.hanging) {
        touch(w, p);  // stopped in the air, it waits for its end (its burst, its fragments)
        return;
    }
    if (s.resting) {
        if (grounded(w, p)) {
            touch(w, p);
            return;
        }
        s.resting = false;  // its ground went (a platform crumbled, a door opened): it falls again
        if (p.gravity <= 0.0f) p.gravity = s.fall;
    }
    fly(w, p, dt);
    if (!p.alive) return;
    if (r.trail != ShotTrail::None) leaveTrail(w, p);
    touch(w, p);
}

void EnemyShots::orbitStep(GameWorld& w, Projectile& p, float dt) {
    ShotState& s = p.st;
    Enemy* e = w.findEnemy(s.shooter);
    const bool there = e && e->alive();
    if (there) s.home = e->center();  // it follows its shooter
    s.orbit -= dt;
    s.angle += kOrbitTurn * dt;
    const Vec2 radial{dmath::cos(s.angle), dmath::sin(s.angle)};
    p.pos = s.home + radial * s.radius;
    p.vel = Vec2{-radial.y, radial.x} * (s.radius * kOrbitTurn);  // along its circle (its sprite, its blows)
    if (s.orbit > 0.0f && there) return;
    // Its time is up (or its shooter is gone): straight at Nova (the nearest player), at the attack's speed; its
    // gravity, its guidance and the rest of its rules from now on.
    s.orbit = 0.0f;
    const Player* aim = w.shotAim(p);  // raid « L'Horloger »: a player of its floor (none: it goes on along its circle)
    const Vec2 to = aim ? aim->center() - p.pos : Vec2{};
    s.dir = to.lengthSq() > 1.0f ? to.normalized() : radial;
    p.vel = s.dir * s.speed;
    const ShotRules& r = *p.rules;
    p.gravity = r.boomerang ? 0.0f : (r.mine && s.gravity <= 0.0f ? s.fall : s.gravity);  // a mine still falls to the ground
    w.playSound("sounds/enemy_shoot.wav", p.pos, 0.5f, 1.25f);
}

void EnemyShots::leaveTrail(GameWorld& w, Projectile& p) {
    const ShotRules& r = *p.rules;
    ShotState& s = p.st;
    s.gap += distance(p.prevPos, p.pos);
    const float spacing = r.trailSpacing > 0.0f ? std::max(4.0f, r.trailSpacing) : 18.0f;
    if (s.gap < spacing) return;
    s.gap = 0.0f;
    BossHazards::Trail t;
    t.at = p.pos;
    t.radius = std::max(7.0f, p.radius * 1.8f);
    t.time = r.trailDuration > 0.0f ? r.trailDuration : 2.0f;
    t.damage = r.trailDamage;
    t.kind = static_cast<uint8_t>(r.trail);
    w.hazards().addTrail(t);
    const char* fx = r.trail == ShotTrail::Ice ? "frost_mist" : r.trail == ShotTrail::Poison ? "toxic_mist" : r.trail == ShotTrail::Shock ? "laser_sparks" : "fire_smoke";
    w.particles().emit(fx, p.pos, 0.35f);
}

bool EnemyShots::mineStep(GameWorld& w, Projectile& p, float dt) {
    const ShotRules& r = *p.rules;
    ShotState& s = p.st;
    if (s.trigger >= 0.0f) {
        s.trigger -= dt;
        if (s.trigger <= 0.0f) {
            finish(w, p, p.pos, true);
            return true;
        }
        return false;
    }
    if (s.arm > 0.0f) {
        s.arm -= dt;
        if (s.arm <= 0.0f) w.playSound("sounds/charge_ready.wav", p.pos, 0.3f, 1.6f);  // armed
        return false;
    }
    // Armed: Nova (any player in play) within its ring sets it off.
    const bool near = w.anyPlayerWhere([&](const Player& q) { return q.alive() && Collision::circleIntersectsRect(p.pos, r.triggerRadius, q.box); });
    if (near) {
        s.trigger = kMineDelay;
        s.flash = kMineDelay;
        w.playSound("sounds/timer_warning.wav", p.pos, 0.7f, 1.4f);
    }
    return false;
}

void EnemyShots::fly(GameWorld& w, Projectile& p, float dt) {
    const ShotRules& r = *p.rules;
    ShotState& s = p.st;
    if (r.boomerang && s.returning) {
        // Back to its shooter through everything (it always comes home).
        if (comeBack(w, p, dt)) p.pos = p.pos + p.vel * dt;
        return;
    }
    p.vel.y += p.gravity * dt;
    Player* seek = p.homing > 0.0f && p.age < p.homingTime ? w.shotAim(p) : nullptr;  // raid « L'Horloger »: of its floor
    if (seek && seek->alive()) {
        // Seeker: turns toward the player at a bounded rate (as every enemy shot, deterministic math).
        const Vec2 to = seek->center() - p.pos;
        const float want = dmath::atan2(to.y, to.x);
        const float cur = dmath::atan2(p.vel.y, p.vel.x);
        float diff = want - cur;
        while (diff > kPi) diff -= 2.0f * kPi;
        while (diff < -kPi) diff += 2.0f * kPi;
        const float turn = std::clamp(diff, -p.homing * dt, p.homing * dt);
        const float speed = p.vel.length();
        p.vel = Vec2{dmath::cos(cur + turn), dmath::sin(cur + turn)} * speed;
    }
    if (r.accel != 0.0f) {
        // Its speed along its flight changes by `accel` (px/s²), up to its top speed; slowed down to nothing, it
        // stops and hangs there.
        const float sp = p.vel.length();
        const float top = r.maxSpeed > 0.0f ? r.maxSpeed : std::max(120.0f, s.speed * 3.0f);
        const float next = std::clamp(sp + r.accel * dt, 0.0f, std::max(top, r.accel < 0.0f ? sp : 0.0f));
        if (next <= 0.0f) {
            s.hanging = true;
            p.vel = {};
            p.gravity = 0.0f;
            w.playSound("sounds/charge_ready.wav", p.pos, 0.3f, 0.8f);
            return;
        }
        p.vel = (sp > 0.01f ? p.vel / sp : s.dir) * next;
    }
    Vec2 np = p.pos + p.vel * dt;
    if (r.wave > 0.0f) {
        // Its swing across its flight: the step of a sine (amplitude `wave`, `waveFrequency` Hz) on top of its
        // straight step, so a bounce or a homing turn carries the swing along without a jump.
        const Vec2 d = p.vel.lengthSq() > 0.01f ? p.vel.normalized() : s.dir;
        const Vec2 n{-d.y, d.x};
        const float omega = 2.0f * kPi * (r.waveFrequency > 0.0f ? r.waveFrequency : 2.0f);
        const float now = r.wave * dmath::sin(omega * p.age), before = r.wave * dmath::sin(omega * (p.age - dt));
        np += n * (now - before);
        s.base = np - n * now;
    }
    // Falling (or lying down at last), it comes down onto the platforms' tops too: grenades hop along them. Through
    // the walls (`pierceWalls`): no scenery at all.
    const bool tops = r.fuse > 0.0f || r.mine || p.gravity > 0.0f;
    if (!r.pierceWalls)
        if (auto hit = sceneryHit(w, p.pos, np, tops)) {
            impact(w, p, Surface{hit->first, hit->second});
            return;
        }
    if (r.boomerang) {
        s.out += distance(p.pos, np);
        if (s.out >= s.reach) turnBack(w, p);
    }
    p.pos = np;
    if (const float sp = p.vel.length(); sp > 0.01f) s.dir = p.vel / sp;
}

void EnemyShots::turnBack(GameWorld& w, Projectile& p) {
    ShotState& s = p.st;
    s.returning = true;
    p.vel = -p.vel;
    w.particles().emit("boomerang_turn", p.pos, 0.8f);
    w.playSound("sounds/boomerang_return.wav", p.pos, 0.5f, 1.1f);
}

bool EnemyShots::comeBack(GameWorld& w, Projectile& p, float dt) {
    ShotState& s = p.st;
    Vec2 home = s.home;  // its shooter gone: where it was thrown from
    if (Enemy* e = w.findEnemy(s.shooter); e && e->alive()) home = e->center();
    const Vec2 to = home - p.pos;
    const float d = to.length();
    const float speed = std::max(40.0f, s.speed);
    if (d <= std::max(10.0f, speed * dt * 1.5f)) {
        p.alive = false;  // caught
        w.particles().emit("boomerang_catch", home, 0.8f);
        return false;
    }
    p.vel = to / d * speed;
    return true;
}

void EnemyShots::impact(GameWorld& w, Projectile& p, const Surface& h) {
    const ShotRules& r = *p.rules;
    if (p.bounces > 0 && bounce(w, p, h)) return;
    if (r.boomerang && !p.st.returning) {
        p.pos = h.at + h.normal * 1.5f;  // a wall sends it back early
        turnBack(w, p);
        return;
    }
    if (r.sticky > 0.0f && !p.st.dropped) {
        stick(w, p, h);
        return;
    }
    if (r.fuse > 0.0f || r.mine) {
        land(w, p, h);
        return;
    }
    finish(w, p, h.at, false, &h.normal);  // it bursts on the scenery, as every shot
}

void EnemyShots::stick(GameWorld& w, Projectile& p, const Surface& h) {
    ShotState& s = p.st;
    s.stuck = p.rules->sticky;
    s.normal = h.normal;
    s.resting = false;
    p.vel = {};
    p.gravity = 0.0f;
    p.pos = h.at + h.normal * restLift(p);
    w.particles().emit("split_splash", h.at, 0.5f);
    w.playSound("sounds/web_hit.wav", p.pos, 0.5f, 1.2f);
}

bool EnemyShots::bounce(GameWorld& w, Projectile& p, const Surface& h) {
    const ShotRules& r = *p.rules;
    --p.bounces;
    // The side it meets turns back, its speed × bounceSpeed (1: a perfect ricochet).
    if (h.normal.x != 0.0f) p.vel.x = -p.vel.x * r.bounceSpeed;
    if (h.normal.y != 0.0f) p.vel.y = -p.vel.y * r.bounceSpeed;
    if (h.normal.y < -0.5f) {
        // A floor or a platform's top: its rebound loses bounceDamping, it rolls on a little slower; too slow to
        // hop again, it stops there.
        p.vel.y *= 1.0f - r.bounceDamping;
        p.vel.x *= 1.0f - r.bounceDamping * 0.5f;
        if (p.gravity > 0.0f && -p.vel.y < kHop) return false;
    }
    p.pos = h.at + h.normal * 1.5f;
    w.playSound("sounds/bounce.wav", p.pos, 0.35f, 1.3f);
    w.particles().emit("hit_spark", h.at, 0.4f);
    return true;
}

void EnemyShots::land(GameWorld& w, Projectile& p, const Surface& h) {
    ShotState& s = p.st;
    if (h.normal.y < -0.5f) {
        // A floor or a platform's top: it lies there until its end.
        s.resting = true;
        s.normal = h.normal;
        if (p.rules->mine) p.life = kMineLife;  // its time on the ground, from now
        p.vel = {};
        p.pos = h.at + h.normal * restLift(p);
        w.playSound("sounds/bomb_drop.wav", p.pos, 0.35f, 1.4f);
        return;
    }
    // A wall or a ceiling: it loses that way and falls on (nothing holds it up any more).
    p.pos = h.at + h.normal * 1.5f;
    if (std::abs(h.normal.x) > 0.5f) p.vel.x = 0.0f;
    if (h.normal.y > 0.5f) p.vel.y = 0.0f;
    if (p.gravity <= 0.0f) p.gravity = s.fall;
}

bool EnemyShots::grounded(GameWorld& w, const Projectile& p) {
    return w.physics().raycast(p.pos, p.pos + Vec2{0.0f, restLift(p) + 3.0f}, true).has_value();
}

void EnemyShots::touch(GameWorld& w, Projectile& p) {
    const ShotRules& r = *p.rules;
    ShotState& s = p.st;
    if (r.fuse > 0.0f || r.mine) return;  // only its blast hurts
    if (r.boomerang && (s.returning ? s.hitBack : s.hitOut)) return;  // once on each leg
    // The first player in play it touches (alone: the only one, alive), as every enemy shot.
    Player* hit = nullptr;
    int index = 0;
    w.forEachPlayer([&](Player& pl) {
        if (hit || !pl.alive() || !Collision::circleIntersectsRect(p.pos, p.radius, pl.box)) return;
        if (p.floor >= 0 && w.floorAt(pl.center()) != p.floor) return;  // raid « L'Horloger »: a player of another floor
        if (std::find(p.hitTargets.begin(), p.hitTargets.end(), &pl) != p.hitTargets.end()) return;  // pierced already
        hit = &pl;
        index = w.currentPlayer();
    });
    if (!hit) return;
    GameWorld::PlayerScope scope(w, index);
    if (hit->shieldActive()) {
        // Her shield sends it back at the enemies, as every shot: a plain shot of hers from now on.
        w.noteBlocked(p.damage);
        p.vel = -p.vel * 1.25f;
        p.fromPlayer = true;
        p.reflected = true;
        p.type = DamageType::Wave;
        p.damage *= 2.0f;
        p.life = 2.0f;
        p.rules.reset();
        w.playSound("sounds/shield_block.wav", p.pos, 0.9f);
        w.particles().emit("shield_hit", p.pos, 1.0f);
        return;
    }
    if (hit->reflet > 0) {  // 2.244 (simulation 56): the Facette of L'Outremonde sends it back, unharmed
        parry(w, p, hit->center());
        return;
    }
    if (p.explosionRadius > 0.0f) {
        finish(w, p, p.pos, false);
        return;
    }
    DamageInfo d;
    d.amount = p.damage;
    d.type = p.type;
    d.source = p.pos - p.vel.normalized() * 8.0f;
    d.knockback = p.knockback;
    afflictFrom(d, p);  // its slow (simulation 57: its paralysis, poison, burn)
    {
        GameWorld::HurtScope shot(w, static_cast<HurtOrigin>(p.origin), w.findEnemy(p.owner), p.uid, &p.attackName);
        w.damagePlayer(d);
    }
    if (r.boomerang) {
        (s.returning ? s.hitBack : s.hitOut) = true;  // it flies on
        w.particles().emit(p.hitEffect, p.pos, 0.6f);
        return;
    }
    if (p.pierce > 0) {
        // `pierce`: through her, on to the next (never the same player twice).
        --p.pierce;
        p.hitTargets.push_back(hit);
        w.particles().emit(p.hitEffect, p.pos, 0.6f);
        return;
    }
    finish(w, p, p.pos, false);
}

void EnemyShots::finish(GameWorld& w, Projectile& p, Vec2 at, bool blast, const Vec2* normal) {
    p.alive = false;
    float radius = p.explosionRadius;
    if (blast && radius <= 0.0f) radius = p.rules->mine ? kMineBlast : kFuseBlast;
    if (radius > 0.0f) {
        Projectile q = p;
        q.explosionRadius = radius;
        w.explodeProjectile(q, at);
    } else {
        w.particles().emit(p.hitEffect, at, 0.8f);
        if (!p.hitSound.empty()) w.playSound(p.hitSound, at, 0.6f);
    }
    if (p.cloudRadius > 0.0f) w.cloudFromShot(p, at);
    if (p.rules->split > 0) splitInto(w, p, at, normal);
}

void EnemyShots::splitInto(GameWorld& w, const Projectile& p, Vec2 at, const Vec2* normal) {
    const ShotRules& r = *p.rules;
    const ShotState& s = p.st;
    const int n = r.split;
    // Their fan: about its flight, or away from the surface it hit; `splitSpread` degrees apart, or else all around
    // (off a surface: its half of the circle).
    const Vec2 c = normal ? *normal : s.dir;
    const float base = dmath::atan2(c.y, c.x);
    const bool spaced = r.splitSpread > 0.0f && r.splitSpread * static_cast<float>(n) < 360.0f;
    float step = 2.0f * kPi / static_cast<float>(n);
    if (spaced) step = degToRad(r.splitSpread);
    else if (normal) step = n > 1 ? kPi * 0.9f / static_cast<float>(n - 1) : 0.0f;
    const bool fan = spaced || normal;
    const float speed = r.splitSpeed > 0.0f ? r.splitSpeed : std::max(60.0f, s.speed * 0.75f);
    for (int i = 0; i < n; ++i) {
        const float k = static_cast<float>(i);
        const float ang = fan ? base + (k - static_cast<float>(n - 1) * 0.5f) * step : base + k * step;
        const Vec2 d = Vec2::fromAngle(ang);
        Projectile f;
        f.pos = f.prevPos = at + (normal ? *normal * 3.0f : Vec2{}) + d * 2.0f;
        f.vel = d * speed;
        f.gravity = s.gravity;
        f.damage = r.splitDamage > 0.0f ? r.splitDamage : p.damage;
        f.type = DamageType::Projectile;
        f.clip = r.splitProjectile.empty() ? "shard_small" : r.splitProjectile;
        f.radius = 3.0f;
        f.life = 1.5f;
        f.light = p.light;
        f.lightRadius = 16.0f;
        f.knockback = p.knockback * 0.6f;
        f.hitEffect = "hit_spark";
        f.slow = p.slow;
        f.slowDuration = p.slowDuration;
        f.stun = p.stun;  // simulation 57 (0 before)
        f.poison = p.poison;
        f.burn = p.burn;
        w.spawnProjectile(f);
        Projectile& q = w.pendingProjectiles_.back();  // the statistics: the same enemy's, the same attack's
        q.origin = p.origin;
        q.owner = p.owner;
        q.attackName = p.attackName;
    }
    w.particles().emit("crystal_shatter", at, 0.8f);
    w.playSound("sounds/ice_shatter.wav", at, 0.5f, 1.3f);
}

// ------------------------------------------------------------------ Nova's blows

void EnemyShots::struck(GameWorld& w, const std::string& power, const Rect& area) {
    const Vec2 from = w.player().center();  // the current player: the one striking
    const bool blow = power == "melee" || power == "boomerang";
    for (Projectile& p : w.projectiles())
        if (p.alive && p.rules && !p.fromPlayer && Collision::circleIntersectsRect(p.pos, p.radius + 2.0f, area)) hitBy(w, p, from, blow);
}

bool EnemyShots::meetPlayerShot(GameWorld& w, Projectile& shot) {
    bool spent = false;
    const Vec2 dir = shot.vel.lengthSq() > 1.0f ? shot.vel.normalized() : Vec2{1.0f, 0.0f};
    for (Projectile& p : w.projectiles()) {
        if (&p == &shot || !p.alive || !p.rules || p.fromPlayer) continue;
        if (distance(p.pos, shot.pos) > p.radius + shot.radius) continue;
        // Her wave strikes as her blow does (it knocks, it parries); the shot comes from behind it.
        if (hitBy(w, p, shot.pos - dir * 16.0f, shot.type == DamageType::Wave) && shot.type != DamageType::Wave) spent = true;
    }
    if (spent) shot.alive = false;
    return spent;
}

bool EnemyShots::hitBy(GameWorld& w, Projectile& p, Vec2 from, bool blow) {
    const ShotRules& r = *p.rules;
    if (blow && r.bounceOnPlayerAttack) {
        parry(w, p, from);
        return true;
    }
    if (blow && r.fuse > 0.0f) {
        knock(w, p, from);
        return true;
    }
    if (r.shotHp > 0) {
        shotDown(w, p);
        return true;
    }
    return false;
}

void EnemyShots::shotDown(GameWorld& w, Projectile& p) {
    ShotState& s = p.st;
    if (s.immune > 0.0f) return;  // the same blow (her wave over a few steps) hits it once
    s.immune = 0.15f;
    s.flash = 0.15f;
    if (--s.hp > 0) {
        w.particles().emit("hit_spark", p.pos, 0.7f);
        w.playSound("sounds/web_hit.wav", p.pos, 0.6f, 1.4f);
        return;
    }
    // Popped: gone at once, harmless (no blast, no cloud, no fragments).
    p.alive = false;
    w.particles().emit("split_splash", p.pos, 0.9f);
    w.particles().emit("hit_spark", p.pos, 0.6f);
    w.playSound("sounds/slime_split.wav", p.pos, 0.7f, 1.7f);
}

void EnemyShots::parry(GameWorld& w, Projectile& p, Vec2 from) {
    // Back at its shooter (gone: away from Nova), faster: one of her shots from now on, it hurts the enemies (as her
    // shield sends a shot back: twice its damage). A parry: a flash, sparks, a ring of steel.
    Vec2 dir;
    if (Enemy* e = w.findEnemy(p.st.shooter); e && e->alive()) dir = e->center() - p.pos;
    if (dir.lengthSq() < 1.0f) dir = p.pos - from;
    dir = dir.lengthSq() > 1.0f ? dir.normalized() : Vec2{w.player().facing, 0.0f};
    const float speed = std::max({p.vel.length(), p.st.speed, 180.0f}) * 1.35f;
    p.vel = dir * speed;
    p.gravity = 0.0f;
    p.homing = 0.0f;
    p.stunOnHit = p.rules->stunShooter;  // 2.237: its shooter reels when it hits it
    p.stunTarget = p.st.shooter;
    p.fromPlayer = true;
    p.reflected = true;
    p.type = DamageType::Wave;
    p.damage *= 2.0f;
    p.life = 2.5f;
    p.pierce = 0;
    p.hitTargets.clear();
    p.rules.reset();
    w.hitStop(0.06f);
    w.flash(Color{255, 250, 225, 140}, 0.08f);
    w.particles().emit("shield_hit", p.pos, 1.2f);
    w.particles().emit("block_sparks", p.pos, 1.0f);
    w.particles().emit("parry_flash", p.pos, 1.0f);
    w.playSound("sounds/shield_block.wav", p.pos, 1.0f, 1.45f);
    w.playSound("sounds/slash_hit.wav", p.pos, 0.8f, 1.2f);
}

void EnemyShots::knock(GameWorld& w, Projectile& p, Vec2 from) {
    ShotState& s = p.st;
    if (s.immune > 0.0f) return;  // the same blow (her wave over a few steps) knocks it once
    Vec2 d = p.pos - from;
    d = d.lengthSq() > 1.0f ? d.normalized() : Vec2{w.player().facing, 0.0f};
    // Away from her and up: it flies off, falls, lies down again further (its fuse still running).
    p.vel = {d.x * kKnockSpeed, std::min(d.y * kKnockSpeed, -kKnockSpeed * 0.6f)};
    s.resting = false;
    s.stuck = -1.0f;
    p.gravity = s.fall;
    s.immune = 0.25f;
    s.flash = 0.15f;
    w.playSound("sounds/slash_hit.wav", p.pos, 0.6f, 1.3f);
    w.particles().emit("hit_spark", p.pos, 0.8f);
}

// ------------------------------------------------------------------ display

bool EnemyShots::spriteAngle(const Projectile& p, float& degrees, bool& flip) {
    if (!p.rules) return false;
    if (p.st.resting || p.st.stuck >= 0.0f) {
        degrees = 0.0f;  // lying on the ground (or stuck), upright
        flip = false;
        return true;
    }
    if (p.rules->boomerang) {
        degrees = std::fmod(p.age * 900.0f, 360.0f);  // a boomerang spins (2,5 turns a second)
        flip = false;
        return true;
    }
    if (p.rules->wave > 0.0f) {
        // Along its path (its swing), not its straight flight.
        const Vec2 m = p.pos - p.prevPos;
        if (m.lengthSq() < 1e-6f) return false;
        flip = m.x < 0.0f;
        degrees = flip ? -radToDeg(std::atan2(m.y, -m.x)) : radToDeg(std::atan2(m.y, m.x));
        return true;
    }
    return false;
}

void EnemyShots::draw(Renderer& r, ResourceManager& res, LightMap& lights, const Projectile& p, Vec2 pos, float time) {
    if (!p.rules) return;
    AttackFx afx(r, res, time);  // 2.128: digits, rings, drops: textures
    const ShotRules& rules = *p.rules;
    const ShotState& s = p.st;
    if (rules.fuse > 0.0f) {
        // Its countdown: the seconds left over it, its light blinking with each beep (faster and faster), red
        // in its last second.
        const bool last = s.fuse <= 1.0f;
        const Color c = last ? Color{255, 70, 70, 255} : Color{255, 200, 80, 255};
        const bool on = s.beep > beepEvery(s.fuse) * 0.5f;
        if (on) {
            r.drawWorldGlow(pos, std::max(6.0f, p.radius * 2.6f), c.withAlpha(200));
            lights.add(pos, 34.0f, c);
        }
        afx.soft(AttackFx::Soft::Spark, on ? 0 : 2, pos + Vec2{0.0f, -p.radius * 0.6f}, {7.0f, 7.0f}, on ? Color{255, 255, 255, 255} : c.withAlpha(150));
        afx.number(std::to_string(std::max(0, static_cast<int>(std::ceil(s.fuse)))), pos + Vec2{0.0f, -p.radius - 9.0f}, 1.2f,
                   last ? c : Color{255, 244, 214, 255});
    }
    if (rules.mine && s.resting) {
        // Its ring: faint while it arms (it fills up), then red, breathing; set off, it flashes.
        const float ring = rules.triggerRadius;
        if (s.arm > 0.0f) {
            const float k = rules.armSeconds > 0.0f ? 1.0f - s.arm / rules.armSeconds : 1.0f;
            afx.halo(pos, ring * k, 1.5f, Color{200, 210, 230, 130});
        } else {
            const bool set = s.trigger >= 0.0f;
            const float pulse = 0.5f + 0.5f * std::sin(p.age * (set ? 40.0f : 4.0f));
            const Color red{255, 70, 70, static_cast<uint8_t>(set ? 230 : 90 + 80 * pulse)};
            afx.halo(pos, ring, set ? 3.0f : 2.0f, red);
            afx.soft(AttackFx::Soft::Mark, AttackFx::kShadow, pos, {ring * 2.1f, ring * 2.1f}, Color{255, 60, 60, static_cast<uint8_t>(set ? 80 : 26)});
            if (set || pulse > 0.6f) {
                r.drawWorldGlow(pos + Vec2{0.0f, -1.0f}, 6.0f, Color{255, 80, 80, 200});
                lights.add(pos, set ? 40.0f : 22.0f, Color{255, 70, 70, 255});
            }
        }
    }
    if (s.orbit > 0.0f) {
        // Circling its shooter: a fading wake along its circle.
        for (int k = 1; k <= 3; ++k) {
            const float a = s.angle - static_cast<float>(k) * 0.22f;
            const Vec2 q = s.home + Vec2{std::cos(a), std::sin(a)} * s.radius;
            r.drawWorldGlow(q, p.radius * (1.6f - 0.3f * static_cast<float>(k)), p.light.withAlpha(static_cast<uint8_t>(120 - 35 * k)));
        }
    }
    if (s.hanging) {
        // Hanging in the air: it swells and throbs faster as its end comes.
        const float k = std::clamp(1.0f - p.life / 2.0f, 0.0f, 1.0f);
        const float pulse = 0.5f + 0.5f * std::sin(p.age * (6.0f + 24.0f * k));
        r.drawWorldGlow(pos, p.radius * (2.4f + 1.6f * k), p.light.withAlpha(static_cast<uint8_t>(90 + 120 * pulse)));
        lights.add(pos, 24.0f + 16.0f * k, p.light);
    }
    if (s.stuck >= 0.0f && rules.fuse <= 0.0f && s.stuck < 0.6f) {
        // About to drop: a drop of it stretching away from its surface.
        const float k = 1.0f - s.stuck / 0.6f;
        afx.soft(AttackFx::Soft::Pool, 1, pos + s.normal * (p.radius + 2.0f + 4.0f * k), {(1.0f + 1.2f * k) * 2.6f, (1.0f + 1.2f * k) * 2.6f},
                 p.light.withAlpha(220), BlendMode::Alpha);
    }
    if (rules.shotHp > 1 && s.hp > 0) {
        // The hits it still takes: small pips over it.
        for (int k = 0; k < s.hp; ++k) {
            const float x = (static_cast<float>(k) - static_cast<float>(s.hp - 1) * 0.5f) * 3.0f;
            afx.soft(AttackFx::Soft::Spark, k, pos + Vec2{x, -p.radius - 4.0f}, {5.0f, 5.0f}, Color{255, 255, 255, 230});
        }
    }
    if (s.flash > 0.0f) r.drawWorldGlow(pos, p.radius * 3.0f, Color{255, 255, 255, static_cast<uint8_t>(std::min(1.0f, s.flash / 0.15f) * 200.0f)});
}

}  // namespace cosmic
