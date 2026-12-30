// 2.109: the rules of the opt-in mechanics of the entities (EnemyMechanics.h, docs/ENEMY_FORMAT.md § 2.4 to § 2.17).
// Everything here runs in the fixed step from simulation state; the drawing is in EnemyMechanicsRender.cpp.

#include "game/enemies/EnemyMechanics.h"

#include <algorithm>
#include <cmath>

#include "engine/core/DetMath.h"
#include "engine/physics/Collision.h"
#include "engine/resources/ResourceManager.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"
#include "game/player/Player.h"
#include "game/powers/Power.h"

namespace cosmic {

namespace {

constexpr float kStepsPerSecond = 120.0f;
constexpr float kStompGuard = 0.3f;   // after a bounce on its head: no contact for a moment
constexpr float kBeamGuard = 0.8f;    // a twins' beam hurts at most this often
constexpr float kCoreGuard = 0.6f;    // an aura's core too

// Its reeling pose: « dizzy », else « stunned » (2.237, Le Berger des lunes), else « hurt ».
const char* stunClip(const Enemy& e) {
    const Animator& a = e.animator();
    return a.has("dizzy") ? "dizzy" : a.has("stunned") ? "stunned" : "hurt";
}

float wrapAngle(float a) {
    while (a > kPi) a -= 2.0f * kPi;
    while (a < -kPi) a += 2.0f * kPi;
    return a;
}

/// The overrides a pack's member takes when its leader falls and it has no rage of its own.
EggRage packRage() {
    EggRage r;
    r.speedMultiplier = 1.3f;
    r.cooldownMultiplier = 0.7f;
    r.tint = kEnrageTint;
    return r;
}

/// Its level object's property (a level's « linkGroup », « totem »), "" when it has none.
std::string objectProp(GameWorld& w, const Enemy& e, const char* key) {
    if (e.objectId().empty()) return {};
    const LevelEntity* le = w.entity(e.objectId());
    return le ? le->object().propStr(key, "") : std::string();
}

bool intangibleNow(const Enemy& e, const EnemyMech& m) {
    if (e.state() == EnemyState::Fallen) return true;
    const auto& ph = e.def().phase;
    if (!ph) return false;
    const float t = std::fmod(m.phaseClock, ph->cycleSeconds);
    return t >= ph->cycleSeconds - ph->phaseSeconds;
}

}  // namespace

bool Enemy::intangible() const { return intangibleNow(*this, *mech_); }
bool Enemy::disguised() const { return mech_->disguised; }

// =============================================================== its birth

void EnemyMechanics::init(Enemy& e) {
    const EnemyDefinition& d = e.def_;
    EnemyMech& m = *e.mech_;
    if (d.armorPlates) {
        m.plates = d.armorPlates->plates;
        m.plateHp = d.armorPlates->plateHp;
    }
    if (d.disguise) m.disguised = true;
    if (d.frontShield) m.shieldAngle = e.facing > 0.0f ? 0.0f : kPi;
    if (d.shadow) m.trail.assign(static_cast<size_t>(std::lround(d.shadow->delay * kStepsPerSecond)) + 1, {});
}

// ============================================================ before it senses

bool EnemyMechanics::takeOver(Enemy& e, GameWorld& w, float dt) {
    const EnemyDefinition& d = e.def_;
    EnemyMech& m = *e.mech_;
    m.enrageFlash = std::max(0.0f, m.enrageFlash - dt);
    m.blockFlash = std::max(0.0f, m.blockFlash - dt);
    m.plateFlash = std::max(0.0f, m.plateFlash - dt);
    m.revealFlash = std::max(0.0f, m.revealFlash - dt);
    m.healTimer = std::max(0.0f, m.healTimer - dt);
    m.stompGuard = std::max(0.0f, m.stompGuard - dt);
    // 2.240 (simulation 50): a boss divided, hidden and out of reach, follows its brood and falls with the last of it.
    if (e.state_ == EnemyState::Fallen && m.divided) {
        e.vel = {};
        m.broodWait += dt;
        float hp = 0.0f;
        const int left = w.broodAlive(e.uid(), &hp);
        if (left > 0) {
            if (!m.broodSeen) m.broodTotal = std::max(1.0f, hp);
            m.broodSeen = true;
            // Its bar: the brood's health over what it was when it divided (never 0 while one lives).
            e.hp_ = std::max(0.01f, e.maxHp_ * std::min(1.0f, hp / m.broodTotal));
            Vec2 sum{};
            for (const auto& o : w.enemies())
                if (o->summonedBy == e.uid() && o->alive()) sum += o->center();
            if (sum.x != 0.0f || sum.y != 0.0f) {
                int seen = 0;
                for (const auto& o : w.enemies()) seen += o->summonedBy == e.uid() && o->alive();
                if (seen > 0) e.box = Rect::fromCenter(sum / static_cast<float>(seen), e.box.size());
            }
        } else if (m.broodSeen || m.broodWait > 1.0f) {
            e.kill(w);  // the last of its brood fell (or none came): its real end, where the last one was
        }
        return true;
    }
    // « Jumeaux liés »: fallen, it waits for its partner to raise it (or for both to fall).
    if (e.state_ == EnemyState::Fallen) {
        e.vel = lerpv(e.vel, {}, damp(6.0f, dt));
        if (!d.flying) e.applyPhysics(w, dt);
        Enemy* p = w.findEnemy(m.partner);
        if (!p || !p->alive() || p->state_ == EnemyState::Fallen) {
            e.kill(w);  // its twin fell too (or is gone): their real end
            return true;
        }
        m.reviveLeft -= dt;
        if (m.reviveLeft <= 0.0f) {
            e.hp_ = e.maxHp_;
            e.state_ = EnemyState::Alert;
            e.stateTimer_ = 0.4f;
            e.invuln_ = 0.6f;
            e.hurtFlash_ = 0.14f;
            e.playClip("idle", true);
            w.particles().emit("heal", e.center(), 1.2f);
            w.particles().emit("reform", e.center(), 1.0f);
            w.playSound("sounds/respawn.wav", e.center(), 0.8f);
        }
        return true;
    }
    // stunned (a totem broken, a pack leader fallen): it reels, then fights again
    if (m.stunLeft > 0.0f) {
        m.stunLeft = std::max(0.0f, m.stunLeft - dt);
        if (d.flying) e.vel = lerpv(e.vel, {}, damp(5.0f, dt));
        else e.vel.x = approach(e.vel.x, 0.0f, 700.0f * dt);
        e.playClip(stunClip(e));
        if (!move(e, w, dt)) e.applyPhysics(w, dt);
        if (m.stunLeft <= 0.0f) e.state_ = e.engaged_ ? EnemyState::Chase : EnemyState::Patrol;
        return true;
    }
    // « Mimique »: a pickup until Nova comes near (or strikes it)
    if (m.disguised) {
        e.vel.x = approach(e.vel.x, 0.0f, 600.0f * dt);
        if (d.flying) e.vel.y = 0.0f;
        else e.applyPhysics(w, dt);
        const Player& p = w.nearestPlayer(e.center());
        if (p.alive() && !p.respawning() && distance(p.center(), e.center()) <= d.disguise->revealRange) reveal(e, w);
        return true;
    }
    // « Écho de Nova »: it walks her path, `delay` behind her
    if (d.shadow) {
        const Player& p = w.player();
        m.trail[m.trailNext] = {p.box.bottomCenter(), p.facing};
        m.trailNext = (m.trailNext + 1) % m.trail.size();
        m.trailCount = std::min(m.trailCount + 1, m.trail.size());
        e.engaged_ = true;
        if (m.trailCount >= m.trail.size()) {
            const EnemyMech::Sample& s = m.trail[m.trailNext];  // the oldest: `delay` seconds ago
            const Vec2 was = e.box.bottomCenter();
            e.box = Rect::fromBottomCenter(s.feet, e.box.size());
            e.facing = s.facing;
            e.vel = (s.feet - was) * kStepsPerSecond;
            e.playClip(std::abs(e.vel.x) > 8.0f ? "move" : "idle");
            e.contactDamage(w);
        } else {
            e.vel = {};
            e.playClip("idle");
        }
        return true;
    }
    // « Chef de meute »: its leader fallen, it flees for a while
    if (m.fleeLeft > 0.0f) {
        m.fleeLeft = std::max(0.0f, m.fleeLeft - dt);
        const Vec2 from = w.nearestPlayer(e.center()).center();
        Vec2 away = e.center() - from;
        away = away.lengthSq() > 1.0f ? away.normalized() : Vec2{e.facing, 0.0f};
        e.moveTowards(w, e.center() + away * 80.0f, d.speed * d.chaseSpeedMultiplier, dt);
        e.playClip("move");
        if (!move(e, w, dt)) e.applyPhysics(w, dt);
        e.contactDamage(w);
        return true;
    }
    return false;
}

void EnemyMechanics::reveal(Enemy& e, GameWorld& w) {
    EnemyMech& m = *e.mech_;
    if (!m.disguised) return;
    m.disguised = false;
    m.revealFlash = 0.35f;
    e.alert(w);
    // its reveal clip (or its idle), played through its short alert
    const AnimationClip* c = e.anim_.set() ? e.anim_.set()->clip(e.def_.disguise->anim) : nullptr;
    if (c) {
        e.playClip(e.def_.disguise->anim, true);
        e.stateTimer_ = std::max(e.stateTimer_, std::min(1.5f, c->totalDuration()));
    }
    w.particles().emit("enemy_spawn", e.center(), 1.0f);
    w.playSound("sounds/story_reveal.wav", e.center(), 0.9f);
    w.playSound(e.def_.alertSound, e.center(), 0.8f);
}

// ============================================================ after it senses

namespace {

void pair(Enemy& e, GameWorld& w) {
    EnemyMech& m = e.mech();
    const std::string group = objectProp(w, e, "linkGroup");
    Enemy* best = nullptr;
    float bestD = e.def().link->range;
    for (const auto& o : w.enemies()) {
        if (o.get() == &e || !o->alive() || !o->def().link) continue;
        const EnemyMech& om = o->mech();
        if (om.partner != 0 && w.findEnemy(om.partner)) continue;
        // the same level group, or (no group) the same kind
        if (objectProp(w, *o, "linkGroup") != group) continue;
        if (group.empty() && o->def().id != e.def().id) continue;
        const float dd = distance(o->center(), e.center());
        if (dd < bestD || (dd == bestD && best && o->uid() < best->uid())) {
            best = o.get();
            bestD = dd;
        }
    }
    if (!best) return;
    m.partner = best->uid();
    best->mech().partner = e.uid();
}

void blast(Enemy& e, GameWorld& w) {
    // « Compte à rebours »: its explosion (around it: damage, knockback, its effect; the fuses of the others lit).
    EnemyMech& m = e.mech();
    if (m.exploded) return;
    m.exploded = true;
    const EnemyFuse& f = *e.def().fuse;
    const Vec2 c = e.center();
    w.particles().emit(f.effect, c, std::max(0.6f, f.radius / 40.0f));
    if (!f.sound.empty()) w.playSound(f.sound, c, 1.0f);
    w.shake(std::min(0.8f, 0.2f + f.radius / 200.0f));
    if (f.damage > 0.0f)
        w.forEachPlayer([&](Player& p) {
            if (!p.alive() || !Collision::circleIntersectsRect(c, f.radius, p.box)) return;
            DamageInfo dmg;
            dmg.amount = f.damage;
            dmg.type = DamageType::Explosion;
            dmg.source = c;
            dmg.knockback = f.knockback;
            w.damagePlayer(dmg);
        });
    if (f.chain)
        for (const auto& o : w.enemies())
            if (o.get() != &e && o->alive() && o->def().fuse && distance(o->center(), c) <= f.radius + std::max(o->box.w, o->box.h) * 0.5f)
                EnemyMechanics::lightFuse(*o, w);
}

}  // namespace

void EnemyMechanics::lightFuse(Enemy& e, GameWorld& w) {
    EnemyMech& m = *e.mech_;
    if (!e.def_.fuse || m.fuseLit || m.exploded || !e.alive() || e.state_ == EnemyState::Egg) return;
    m.fuseLit = true;
    m.fuseLeft = e.def_.fuse->seconds;
    e.engaged_ = true;
    if (!e.def_.fuse->beep.empty()) w.playSound(e.def_.fuse->beep, e.center(), 0.8f, 1.2f);
    w.particles().emit("charge_spark", e.center() + Vec2{0.0f, -e.box.h * 0.5f}, 0.6f);
}

bool EnemyMechanics::step(Enemy& e, GameWorld& w, float dt) {
    const EnemyDefinition& d = e.def_;
    EnemyMech& m = *e.mech_;
    const bool first = !m.started;
    m.started = true;
    // « Jumeaux liés »: its partner (found once both live), the beam between them
    if (d.link) {
        if (m.partner == 0 || !w.findEnemy(m.partner)) {
            m.partner = 0;
            pair(e, w);
        }
        m.beamGuard = std::max(0.0f, m.beamGuard - dt);
        Enemy* p = w.findEnemy(m.partner);
        m.beamShown = p && p->alive() && e.uid() < p->uid() && distance(p->center(), e.center()) <= d.link->range;
        if (p) m.partnerAt = p->center();
        // one of the two (the first in uid) hurts with their beam, while both stand
        if (p && d.link->beamDamage > 0.0f && e.uid() < p->uid() && p->state_ != EnemyState::Fallen && m.beamGuard <= 0.0f &&
            distance(p->center(), e.center()) <= d.link->range) {
            const Vec2 a = e.center(), b = p->center();
            w.forEachPlayer([&](Player& pl) {
                if (!pl.alive() || !Collision::segmentIntersectsRect(a, b, pl.box)) return;
                DamageInfo dmg;
                dmg.amount = d.link->beamDamage;
                dmg.type = DamageType::Contact;
                dmg.source = (a + b) * 0.5f;
                dmg.knockback = 180.0f;
                if (w.damagePlayer(dmg)) m.beamGuard = kBeamGuard;
            });
        }
    }
    // « Totem »: its totem raised (the level's, else its own at its offset); broken, it reels
    if (d.totem && !m.totemBroken) {
        if (m.totem == 0) {
            const std::string placed = objectProp(w, e, "totem");
            if (!placed.empty()) {
                if (auto* es = dynamic_cast<EnemySpawnEntity*>(w.entity(placed)))
                    if (Enemy* t = es->enemy(w); t && t->alive()) m.totem = t->uid();
            } else if (first && !d.totem->id.empty()) {
                const Vec2 at = e.box.bottomCenter() + Vec2{d.totem->offset.x * e.facing, d.totem->offset.y};
                if (Enemy* t = w.spawnEnemy(d.totem->id, at, e.facing < 0.0f)) {
                    t->summonedBy = e.uid();
                    t->countsForStats = false;
                    m.totem = t->uid();
                }
            }
        } else if (Enemy* t = w.findEnemy(m.totem); t && t->alive()) {
            m.totemAt = t->center();
            m.totemShown = true;
        } else {
            m.totemBroken = true;
            m.totemShown = false;
            w.particles().emit("crystal_shatter", e.center(), 1.0f);
            w.particles().emit("shield_shatter", e.center(), 1.0f);  // its totem's protection broken
            w.playSound("sounds/shell_shatter.wav", e.center(), 1.0f);
            w.shake(0.3f);
            if (d.totem->stun > 0.0f) {
                stun(e, w, d.totem->stun);
                return false;
            }
        }
    }
    // « Compte à rebours »
    if (d.fuse) {
        if (!m.fuseLit && (d.fuse->trigger == "spawn" || (d.fuse->trigger == "sight" && e.playerVisible_))) lightFuse(e, w);
        if (m.fuseLit) {
            const int before = static_cast<int>(std::ceil(m.fuseLeft));
            m.fuseLeft -= dt;
            const int after = static_cast<int>(std::ceil(m.fuseLeft));
            if (after < before && after > 0 && !d.fuse->beep.empty()) w.playSound(d.fuse->beep, e.center(), 0.7f, after <= 1 ? 1.5f : 1.2f);
            if (m.fuseLeft <= 0.0f) {
                m.fuseLeft = 0.0f;
                blast(e, w);
                e.noRewards = true;  // it blew itself up: beaten, but nothing earned
                e.kill(w);
                return false;
            }
        }
    }
    // « Phase »: its cycle
    if (d.phase) m.phaseClock += dt;
    // « Garde de face »: it turns toward Nova at its own pace
    if (d.frontShield && e.engaged_) {
        const Vec2 to = e.playerPos_ - e.center();
        if (to.lengthSq() > 1.0f) {
            const float want = dmath::atan2(to.y, to.x);
            const float diff = wrapAngle(want - m.shieldAngle);
            const float stepA = d.frontShield->turnSpeed * dt;
            m.shieldAngle = wrapAngle(m.shieldAngle + std::clamp(diff, -stepA, stepA));
        }
    }
    // « Aura d'aimant »: Nova drawn in (or pushed away), its core hurts
    if (d.pullAura) {
        m.coreGuard = std::max(0.0f, m.coreGuard - dt);
        const EnemyPullAura& a = *d.pullAura;
        const Vec2 c = e.center();
        w.forEachPlayer([&](Player& p) {
            if (!p.alive() || p.respawning()) return;
            const Vec2 to = c - p.center();
            const float dist = to.length();
            if (dist > 1.0f && dist < a.radius) {
                const float k = 0.5f + 0.5f * (1.0f - dist / a.radius);
                Vec2 drift = to / dist * (a.strength * k);
                if (p.grounded()) drift.y = 0.0f;
                else drift.y = std::clamp(drift.y, -std::abs(a.strength) * 0.6f, std::abs(a.strength) * 0.6f);
                w.physics().move(p.box, drift * dt, p.moveOptions());
            }
            if (a.coreRadius > 0.0f && a.coreDamage > 0.0f && m.coreGuard <= 0.0f && Collision::circleIntersectsRect(c, a.coreRadius, p.box)) {
                DamageInfo dmg;
                dmg.amount = a.coreDamage;
                dmg.type = DamageType::Contact;
                dmg.source = c;
                dmg.knockback = 220.0f;
                dmg.lasting = true;  // 2.142.2: an aura's core (no red flash)
                if (w.damagePlayer(dmg)) m.coreGuard = kCoreGuard;
            }
        });
    }
    return true;
}

// ============================================================== its movement

bool EnemyMechanics::move(Enemy& e, GameWorld& w, float dt) {
    const EnemyDefinition& d = e.def_;
    EnemyMech& m = *e.mech_;
    if (d.frontShield) e.facing = dmath::cos(m.shieldAngle) >= 0.0f ? 1.0f : -1.0f;  // it faces where it guards
    if (d.movement != MovementType::Bounce || e.state_ == EnemyState::Dead) return false;
    // « Rebond »: a ball at its speed, reflected by what it meets; faster at each bounce, up to its cap
    const EnemyBounce b = d.bounce ? *d.bounce : EnemyBounce{};
    if (!m.ballStarted) {
        const float a = degToRad(b.angle);
        m.ball = {e.facing * dmath::cos(a) * d.speed, -dmath::sin(a) * d.speed};
        m.ballStarted = true;
    }
    // faster since (its rage): never slower than its speed now
    if (m.ball.lengthSq() > 1e-6f && m.ball.length() + 0.01f < d.speed) m.ball = m.ball.normalized() * d.speed;
    MoveOptions opt;
    opt.isEnemy = true;
    const MoveResult r = w.physics().move(e.box, m.ball * dt, opt);
    bool bounced = false;
    if (r.hitLeft || r.hitRight) {
        m.ball.x = -m.ball.x;
        bounced = true;
    }
    if (r.hitTop || r.hitBottom) {
        m.ball.y = -m.ball.y;
        bounced = true;
    }
    if (bounced) {
        ++m.bounces;
        const float cap = std::max(d.speed, b.maxSpeed);
        const float sp = std::min(m.ball.length() + b.gain, cap);
        if (m.ball.lengthSq() > 1e-6f) m.ball = m.ball.normalized() * sp;
        w.playSound("sounds/bounce.wav", e.center(), 0.45f, 1.0f + 0.05f * static_cast<float>(m.bounces % 5));
        w.particles().emit("dust_land", e.box.bottomCenter(), 0.5f);
    }
    e.vel = m.ball;
    if (m.ball.x != 0.0f) e.facing = signf(m.ball.x);
    e.grounded_ = false;
    if (e.state_ == EnemyState::Idle || e.state_ == EnemyState::Patrol || e.state_ == EnemyState::Chase) e.playClip("move");
    return true;
}

// ================================================================ its blows

std::optional<bool> EnemyMechanics::intercept(Enemy& e, GameWorld& w, const DamageInfo& dmg) {
    const EnemyDefinition& d = e.def_;
    EnemyMech& m = *e.mech_;
    if (intangibleNow(e, m)) return false;  // out of phase, fallen: it passes through
    if (m.disguised) reveal(e, w);           // struck, a mimic shows itself (and takes the blow)
    auto blocked = [&](Vec2 at, const std::string& sound) {
        if (e.hurtFlash_ <= 0.0f) w.particles().emit("block_sparks", at, 0.9f);
        if (!sound.empty()) w.playSound(sound, at, 0.8f, 0.9f);
        e.invuln_ = 0.12f;
        m.blockFlash = 0.2f;
        return std::optional<bool>(false);
    };
    if (d.shadow && !d.shadow->destructible) return blocked(e.center(), "sounds/shield_block.wav");
    if (d.totem && !m.totemBroken && m.totem != 0)
        if (Enemy* t = w.findEnemy(m.totem); t && t->alive()) return blocked(e.center(), "sounds/shield_block.wav");
    if (d.frontShield) {
        const Vec2 from = dmg.source - e.center();
        if (from.lengthSq() > 0.01f) {
            const float diff = wrapAngle(dmath::atan2(from.y, from.x) - m.shieldAngle);
            if (std::abs(diff) <= degToRad(d.frontShield->angle) * 0.5f)
                return blocked(e.center() + Vec2{dmath::cos(m.shieldAngle), dmath::sin(m.shieldAngle)} * (e.box.w * 0.55f), d.frontShield->sound);
        }
    }
    return std::nullopt;
}

bool EnemyMechanics::absorb(Enemy& e, GameWorld& w, const DamageInfo& dmg, float mult) {
    // « Absorbeur d'élément »: this type of blow heals it (never past its health).
    EnemyMech& m = *e.mech_;
    const float heal = std::max(0.0f, dmg.amount * -mult);
    const float before = e.hp_;
    e.hp_ = std::min(e.maxHp_, e.hp_ + heal);
    e.invuln_ = 0.12f;
    m.healShown = e.hp_ - before;
    m.healTimer = 0.9f;
    w.particles().emit("heal", e.center(), 1.0f);
    w.playSound("sounds/heart_pickup.wav", e.center(), 0.6f, 1.3f);
    return true;
}

float EnemyMechanics::armour(Enemy& e, GameWorld& w, const DamageInfo& dmg, float amount) {
    const EnemyDefinition& d = e.def_;
    EnemyMech& m = *e.mech_;
    if (!d.armorPlates || m.plates <= 0 || amount <= 0.0f) return amount;
    // from behind, its weak point: the blow reaches its health
    if (d.armorPlates->weakBack && signf(dmg.source.x - e.center().x) == -e.facing) {
        w.particles().emit("hit_weak", e.center(), 1.0f);
        return amount;
    }
    m.plateHp -= amount;
    if (m.plateHp <= 0.0f) {
        // a plate breaks and falls off (the next one whole)
        --m.plates;
        m.plateHp = m.plates > 0 ? d.armorPlates->plateHp : 0.0f;
        m.plateFlash = 0.4f;
        w.particles().emit("rock_shatter", e.center() + Vec2{-e.facing * e.box.w * 0.3f, 0.0f}, 0.7f);
        w.playSound("sounds/crumble.wav", e.center(), 0.9f);
        w.shake(0.15f);
    } else {
        w.particles().emit("block_sparks", e.center(), 0.6f);
        w.playSound("sounds/shield_block.wav", e.center(), 0.5f, 1.25f);
    }
    return 0.0f;
}

void EnemyMechanics::afterHit(Enemy& e, GameWorld& w, const DamageInfo&) {
    const EnemyDefinition& d = e.def_;
    EnemyMech& m = *e.mech_;
    if (d.fuse) {
        if (!m.fuseLit && d.fuse->trigger == "hit") lightFuse(e, w);
        else if (m.fuseLit && d.fuse->resetOnHit) m.fuseLeft = d.fuse->seconds;
    }
    if (d.enrage && !m.enraged && e.hp_ > 0.0f && e.hpRatio() <= d.enrage->hpRatio) {
        // « Rage au seuil »: once, with a flash
        m.enraged = true;
        m.enrageFlash = 0.5f;
        applyRage(e, w, d.enrage->rage, false);
        w.particles().emit("boss_phase", e.center(), 0.5f);
        w.playSound(e.def_.alertSound, e.center(), 1.0f, 0.8f);
        w.shake(0.25f);
    }
}

bool EnemyMechanics::falls(Enemy& e, GameWorld& w) {
    // « Jumeaux liés »: fallen while its partner stands; else this is its real end.
    if (!e.def_.link || e.mirrorOf_ != 0 || e.vanishing) return false;
    EnemyMech& m = *e.mech_;
    Enemy* p = w.findEnemy(m.partner);
    if (!p || !p->alive() || p->state_ == EnemyState::Fallen || p->state_ == EnemyState::Egg) return false;
    e.state_ = EnemyState::Fallen;
    e.hp_ = 0.0f;
    e.attack_ = nullptr;
    e.staged_.clear();
    e.burstsLeft_ = 0;
    e.vel = {};
    m.reviveLeft = e.def_.link->reviveSeconds;
    e.playClip("hurt", true);
    w.playSound(e.def_.deathSound, e.center(), 0.8f);
    w.particles().emit("enemy_death", e.center(), 0.6f);
    return true;
}

bool EnemyMechanics::divides(Enemy& e, GameWorld& w) {
    // 2.240 (simulation 50, La Mère-Brume): a boss with « deathSpawn » divides instead of dying: its children (and theirs, born
    // of them as any splitting enemy's) are its brood, summoned by it; it waits for the last of them (takeOver).
    const EnemyDefinition& d = e.def_;
    EnemyMech& m = *e.mech_;
    if (!d.isBoss || m.divided || e.vanishing || e.mirrorOf_ != 0 || w.simulationVersion() < 50) return false;
    if (d.deathSpawnCount <= 0 || d.deathSpawnId.empty() || d.deathSpawnId == d.id || !w.enemyDefinition(d.deathSpawnId)) return false;
    m.divided = true;
    m.broodSeen = false;
    m.broodWait = 0.0f;
    e.state_ = EnemyState::Fallen;
    e.hp_ = e.maxHp_;
    e.attack_ = nullptr;
    e.staged_.clear();
    e.burstsLeft_ = 0;
    e.vel = {};
    w.particles().emit("split_splash", e.center(), 1.6f);
    w.particles().emit("reform", e.center(), 1.2f);
    w.playSound("sounds/slime_split.wav", e.center(), 1.0f, 0.8f);
    w.shake(0.35f);
    GameWorld::SpawnerScope spawning(w, &e);
    for (int i = 0; i < d.deathSpawnCount; ++i) {
        const float side = (i % 2 == 0) ? -1.0f : 1.0f;
        const Vec2 feet = e.box.bottomCenter() + Vec2{side * (10.0f + 14.0f * static_cast<float>(i / 2)), 0.0f};
        if (Enemy* child = w.spawnEnemy(d.deathSpawnId, feet, side < 0)) {
            child->vel = {side * (90.0f + 30.0f * static_cast<float>(i / 2)), -120.0f};
            child->countsForStats = e.countsForStats;
            child->summonedBy = e.uid();
            child->invuln_ = 0.5f;
            child->alert(w);
        }
    }
    return true;
}

void EnemyMechanics::onKilled(Enemy& e, GameWorld& w) {
    const EnemyDefinition& d = e.def_;
    EnemyMech& m = *e.mech_;
    // a lit fuse killed: it blows at once (unless killing it defuses it)
    if (d.fuse && m.fuseLit && !m.exploded && !d.fuse->defuseByKill) blast(e, w);
    // its twin, fallen, falls for good with it
    if (d.link)
        if (Enemy* p = w.findEnemy(m.partner); p && p->state_ == EnemyState::Fallen) p->kill(w);
    // a power it took comes back at once
    if (d.stealPower)
        w.forEachPlayer([&](Player& p) {
            if (p.stolenBy() != e.uid() || p.stolenLeft() <= 0.0f) return;
            p.returnStolenPower();
            w.particles().emit("energy_gain", p.center(), 1.0f);
            w.playSound("sounds/power_unlock.wav", p.center(), 0.8f);
        });
    // its pack, its leader fallen
    if (d.packLeader && !d.packLeader->packId.empty() && !e.vanishing)
        for (const auto& o : w.enemies()) {
            if (o.get() == &e || !o->alive() || o->def().packId != d.packLeader->packId) continue;
            if (o->state_ == EnemyState::Egg || o->state_ == EnemyState::Fallen || o->disguised()) continue;
            w.particles().emit("alert_wave", o->center(), 0.6f);
            if (d.packLeader->effect == "stun") {
                stun(*o, w, d.packLeader->seconds);
            } else if (d.packLeader->effect == "enrage") {
                EnemyMech& om = o->mech();
                if (!om.enraged) {
                    om.enraged = true;
                    om.enrageFlash = 0.5f;
                    applyRage(*o, w, o->def().enrage ? o->def().enrage->rage : packRage(), false);
                }
            } else {
                o->mech().fleeLeft = d.packLeader->seconds;
                o->attack_ = nullptr;
                o->engaged_ = true;
            }
        }
}

// ============================================================== its contact

bool EnemyMechanics::harmless(const Enemy& e) {
    const EnemyMech& m = *e.mech_;
    return m.disguised || m.stompGuard > 0.0f || intangibleNow(e, m);
}

bool EnemyMechanics::stomped(Enemy& e, GameWorld& w, Player& p) {
    const EnemyDefinition& d = e.def_;
    if (!d.bounce || !d.bounce->bouncyTop) return false;
    // she comes down on its head: she bounces off it (a stomp), unhurt
    if (p.vel.y < -10.0f || p.box.bottom() > e.box.y + std::min(8.0f, e.box.h * 0.5f)) return false;
    p.launch(w, {p.vel.x, -d.bounce->boost}, true);
    e.mech_->stompGuard = kStompGuard;
    e.hurtFlash_ = 0.1f;
    w.playSound("sounds/bounce.wav", p.box.bottomCenter(), 0.9f, 1.1f);
    w.particles().emit("jump_puff", p.box.bottomCenter(), 1.0f);
    return true;
}

void EnemyMechanics::stealFrom(GameWorld& w, const Enemy& thief, Player& p) {
    // « Voleur de pouvoir »: one of her active powers (the first that is not her movement now), for its time.
    if (!thief.def().stealPower) return;
    if (p.stolenLeft() > 0.0f && p.stolenBy() != thief.uid()) return;  // one at a time
    for (const auto& pw : p.powers()) {
        if (pw->passive() || pw->overridesMovement()) continue;
        if (p.stolenLeft() > 0.0f && pw->id() != p.stolenPower()) continue;  // the same one, its time again
        p.stealPower(pw->id(), thief.def().stealPower->seconds, thief.uid());
        w.particles().emit("barrier_dissolve", p.center(), 1.0f);
        w.playSound("sounds/shield_down.wav", p.center(), 0.9f);
        return;
    }
}

// ================================================================== shared

void EnemyMechanics::applyRage(Enemy& e, GameWorld&, const EggRage& r, bool heal) {
    EnemyDefinition& d = e.def_;
    if (heal && r.hp > 0.0f) d.hp = r.hp;
    d.speed = std::clamp(d.speed * r.speedMultiplier, 0.0f, 1000.0f);
    d.contactDamage = std::min(50.0f, d.contactDamage * r.damageMultiplier);
    for (AttackDef& a : d.attacks) {
        a.damage = std::min(50.0f, a.damage * r.damageMultiplier);
        a.cooldown = std::clamp(a.cooldown * r.cooldownMultiplier, 0.0f, 60.0f);
    }
    d.scale = std::clamp(d.scale * r.scaleMultiplier, 0.25f, 4.0f);
    auto mul8 = [](uint8_t a, uint8_t b) { return static_cast<uint8_t>((static_cast<int>(a) * static_cast<int>(b) + 127) / 255); };
    d.tint = Color{mul8(d.tint.r, r.tint.r), mul8(d.tint.g, r.tint.g), mul8(d.tint.b, r.tint.b), mul8(d.tint.a, r.tint.a)};
    if (r.hasLight) {
        d.lightColor = r.lightColor;
        d.lightRadius = r.lightRadius;
    }
    if (r.score >= 0) d.scoreValue = r.score;
    e.rageAnim_ = r.anim;
}

void EnemyMechanics::stun(Enemy& e, GameWorld& w, float seconds) {
    if (seconds <= 0.0f || !e.alive()) return;
    EnemyMech& m = *e.mech_;
    m.stunLeft = std::max(m.stunLeft, seconds);
    e.attack_ = nullptr;
    e.staged_.clear();
    e.burstsLeft_ = 0;
    e.state_ = EnemyState::Hurt;
    e.stateTimer_ = seconds;
    e.playClip(stunClip(e), true);
    w.particles().emit("hit_weak", e.center(), 1.0f);
    w.particles().emit("stun_stars", {e.center().x, e.box.y}, 1.0f);
}

void EnemyMechanics::digest(const Enemy& e, std::vector<float>& out) {
    const EnemyDefinition& d = e.def_;
    const EnemyMech& m = *e.mech_;
    if (d.enrage) out.push_back(m.enraged ? 1.0f : 0.0f);
    if (d.fuse) {
        out.push_back(m.fuseLit ? 1.0f : 0.0f);
        out.push_back(m.fuseLeft);
    }
    if (d.movement == MovementType::Bounce) {
        out.push_back(m.ball.x);
        out.push_back(m.ball.y);
    }
    if (d.link) {
        out.push_back(static_cast<float>(m.partner));
        out.push_back(m.reviveLeft);
    }
    if (d.frontShield) out.push_back(m.shieldAngle);
    if (d.disguise) out.push_back(m.disguised ? 1.0f : 0.0f);
    if (d.totem) {
        out.push_back(static_cast<float>(m.totem));
        out.push_back(m.totemBroken ? 1.0f : 0.0f);
    }
    if (d.shadow) out.push_back(static_cast<float>(m.trailCount));
    if (m.stunLeft > 0.0f) out.push_back(m.stunLeft);
    if (m.fleeLeft > 0.0f) out.push_back(m.fleeLeft);
    if (m.divided) {  // 2.240: a boss divided (written only then: the digests of before are kept)
        out.push_back(m.broodSeen ? 1.0f : 0.0f);
        out.push_back(m.broodTotal);
        out.push_back(m.broodWait);
    }
    if (d.armorPlates) {
        out.push_back(static_cast<float>(m.plates));
        out.push_back(m.plateHp);
    }
    if (d.phase) out.push_back(m.phaseClock);
}

}  // namespace cosmic
