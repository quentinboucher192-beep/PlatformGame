// Enemy attacks (telegraph -> active -> recover) and rendering.

#include <cmath>

#include "engine/physics/Collision.h"
#include "engine/resources/ResourceManager.h"
#include "game/enemies/HitParts.h"
#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyMechanics.h"
#include "game/enemies/EnemyProjectiles.h"
#include "game/gameplay/AttackFx.h"
#include "game/gameplay/BeamRenderer.h"
#include "game/gameplay/GameWorld.h"
#include "game/outremonde/Partie.h"
#include "game/gameplay/Afflictions.h"
#include "engine/core/DetMath.h"

namespace cosmic {

namespace {
constexpr float kLeapGravity = 900.0f;  // same as the enemies' gravity (Enemy.cpp)
}  // namespace

std::vector<const AttackDef*> Enemy::availableAttacks() const {
    std::vector<const AttackDef*> out;
    if (def_.isBoss && phase_ < static_cast<int>(def_.phases.size()) && !def_.phases[phase_].attacks.empty()) {
        for (const auto& id : def_.phases[phase_].attacks)
            if (const AttackDef* a = def_.attack(id)) out.push_back(a);
        return out;
    }
    for (const auto& a : def_.attacks) out.push_back(&a);
    return out;
}

bool Enemy::chooseAttack(GameWorld& w) {
    if (mirrorOf_ != 0) return false;  // a double only copies its guardian (2.19)
    auto list = availableAttacks();
    if (def_.isBoss) return chooseBossAttack(w, list);
    std::vector<const AttackDef*> candidates;
    float total = 0.0f;
    for (const AttackDef* a : list) {
        if (a->type == AttackType::Contact) continue;
        size_t idx = static_cast<size_t>(a - def_.attacks.data());
        if (idx >= attackCooldowns_.size() || attackCooldowns_[idx] > 0.0f) continue;
        if (playerDist_ > a->range || playerDist_ < a->minRange) continue;
        if (a->type == AttackType::Summon) {
            int alive = 0;
            for (const auto& e : w.enemies())
                if (e->summonedBy == uid_ && e->alive()) ++alive;
            if (alive >= a->maxSummoned || summonSpent(w, *a)) continue;
        }
        candidates.push_back(a);
        total += a->weight;
    }
    if (candidates.empty()) return false;
    const AttackDef* chosen = candidates.front();
    float r = rng(w).range(0.0f, total);
    for (const AttackDef* a : candidates) {
        r -= a->weight;
        if (r <= 0.0f) {
            chosen = a;
            break;
        }
    }
    attack_ = chosen;
    attackIndex_ = static_cast<int>(chosen - def_.attacks.data());
    beginAttack(w);
    return true;
}

// Bosses read the situation instead of cycling a fixed pattern: distance, a player in the
// air or perched above, the attacks just used (never the same one twice in a row), a player
// out of reach for too long (punished by the attacks that reach everywhere), combos.
bool Enemy::chooseBossAttack(GameWorld& w, const std::vector<const AttackDef*>& list) {
    struct Cand {
        const AttackDef* a;
        float score;
    };
    std::vector<Cand> cands;
    const bool near = playerDist_ < 120.0f;
    const bool far = playerDist_ > 260.0f;
    const float above = box.bottom() - (playerPos_.y + 12.0f);  // > 0: the player stands higher
    const bool air = playerAirborne_ || above > 48.0f;
    const bool inCombo = comboLeft_ > 0;
    // Right under a perched player: only what reaches over the ledge is worth it; otherwise
    // the boss steps back first (movement code).
    const bool underneath = !def_.flying && above > 48.0f && std::abs(playerPos_.x - box.center().x) < 260.0f;
    bool reachable = false;
    auto reach = [](const AttackDef* a) { return a->type == AttackType::Laser ? std::min(a->range, a->laserLength) : a->range; };
    for (const AttackDef* a : list) {
        if (a->type == AttackType::Contact) continue;
        if (playerDist_ <= reach(a) && playerDist_ >= a->minRange) reachable = true;
    }
    outOfReach_ = reachable ? 0.0f : outOfReach_ + simDt_;
    const bool punish = outOfReach_ > 1.6f;
    int alive = 0;
    for (const auto& e : w.enemies())
        if (e->summonedBy == uid_ && e->alive()) ++alive;
    // 2.50: right under the dragon is no shelter: its dives, its landings and what falls are
    // preferred there (only for the bosses with its attacks: the others choose as before).
    bool below = false;
    if ((hasDragon_ || hasLiche_) && def_.flying) {  // 2.57: nor under the Liche
        const float dy = playerPos_.y - box.bottom();
        below = dy > 0.0f && std::abs(playerPos_.x - box.center().x) < std::max(200.0f, dy * 1.2f);
    }
    float total = 0.0f;
    for (const AttackDef* a : list) {
        if (a->type == AttackType::Contact) continue;
        size_t idx = static_cast<size_t>(a - def_.attacks.data());
        if (idx >= attackCooldowns_.size()) continue;
        if (attackBan_ != 0 && idx < 32 && ((attackBan_ >> idx) & 1u)) continue;  // raid « L'Horloger »: an arm broken (banAttacks)
        // In a combo the next blow ignores cooldowns (but never repeats the last ones).
        if (attackCooldowns_[idx] > 0.0f && !(inCombo && static_cast<int>(idx) != lastAttack_ && static_cast<int>(idx) != prevAttack_)) continue;
        bool inRange = playerDist_ <= reach(a) && playerDist_ >= a->minRange;
        if (a->type == AttackType::Summon && (alive >= a->maxSummoned || summonSpent(w, *a))) continue;
        if (a->type == AttackType::Leap && def_.flying) continue;
        if (underneath && a->type != AttackType::Leap && a->type != AttackType::Rain && a->type != AttackType::Eruption &&
            a->type != AttackType::Arc && a->type != AttackType::Summon &&
            !(a->isGuardianType() && a->type != AttackType::Tracker && a->type != AttackType::Cage && a->type != AttackType::Orbit) &&
            !(a->isGolemType() && a->type != AttackType::Shell) &&  // 2.52: its quake and its leap reach her
            !(a->isTitanType() && a->type != AttackType::Belt))     // 2.58: its presses and its missiles too
            continue;
        float fit = a->weight;
        switch (a->type) {
            case AttackType::Melee: fit *= near ? 2.2f : (far ? 0.2f : 0.8f); break;
            case AttackType::Slam: fit *= (near ? 1.8f : 1.0f) * (air ? 0.35f : 1.0f); break;
            case AttackType::Charge: fit *= (far ? 1.5f : 1.0f) * (above > 48.0f ? 0.1f : (air ? 0.5f : 1.0f)); break;
            case AttackType::Lunge: fit *= (air ? 1.3f : 1.0f) * (far ? 1.2f : 1.0f); break;
            case AttackType::Projectile:
            case AttackType::Spread: fit *= (air ? 1.5f : 1.0f) * (far ? 1.4f : 1.0f); break;
            case AttackType::Arc: fit *= (far ? 1.3f : 1.0f) * (above > 48.0f ? 1.4f : 1.0f); break;
            case AttackType::Laser: fit *= (air ? 1.6f : 1.0f) * (far ? 1.2f : 1.0f); break;
            case AttackType::Rain: fit *= far ? 1.3f : 1.0f; break;
            case AttackType::Eruption: fit *= (air ? 0.7f : 1.0f) * (far ? 1.2f : 1.0f); break;
            case AttackType::Leap: fit *= (far ? 1.8f : 0.6f) * (above > 48.0f ? 2.0f : 1.0f); break;
            case AttackType::Summon: fit *= alive > 0 ? 0.3f : 0.7f; break;
            default:
                if (a->isGuardianType()) fit *= guardianFit(w, *a, near, far, air);
                else if (a->isDragonType()) fit *= dragonFit(w, *a, near, far, air);
                else if (a->isPhoenixType()) fit *= phoenixFit(w, *a, near, far, air);
                else if (a->isLicheType()) fit *= licheFit(w, *a, near, far, air);
                break;
        }
        if (below) fit *= belowFit(*a);
        if (hasGolem_) fit *= golemFit(w, *a, near, far, air);  // 2.52: the golem reads its floor too
        if (hasTitan_) fit *= titanFit(w, *a, near, far, air);  // 2.58: the Titan reads its foundry
        if (fit <= 0.0f) continue;
        if (!inRange) {
            if (!punish) continue;
            float k = 0.0f;
            switch (a->type) {
                case AttackType::Leap: k = 3.0f; break;
                case AttackType::Rain: k = 2.5f; break;
                case AttackType::Eruption: k = 2.0f; break;
                case AttackType::Arc: k = 1.8f; break;
                case AttackType::Laser:
                case AttackType::Projectile:
                case AttackType::Spread:
                case AttackType::Lunge: k = 1.5f; break;
                case AttackType::Charge: k = std::abs(above) < 32.0f ? 1.2f : 0.0f; break;
                case AttackType::Blink: k = 2.5f; break;
                case AttackType::Vortex:
                case AttackType::Well: k = 1.8f; break;
                case AttackType::Tracker: k = above > 48.0f ? 0.0f : 1.5f; break;  // runs on the floor only
                case AttackType::Prism:
                case AttackType::Ring:
                case AttackType::Spiral:
                case AttackType::Flood: k = 1.5f; break;
                case AttackType::Dive: k = 2.5f; break;  // 2.50: the dragon
                case AttackType::Perch: k = 2.0f; break;
                case AttackType::CloudShot: k = 1.6f; break;
                case AttackType::Gust: k = 1.2f; break;
                case AttackType::Shell: k = above > 48.0f ? 0.0f : 1.5f; break;  // 2.52: the golem
                case AttackType::Quake: k = 2.0f; break;
                case AttackType::Skyfall: k = 2.5f; break;
                case AttackType::Sunbeam: k = 2.2f; break;  // 2.56: the phoenix
                case AttackType::Sweep: k = 1.6f; break;
                case AttackType::Glyph: k = 1.8f; break;  // 2.57: the lich
                case AttackType::Hex: k = 2.0f; break;
                case AttackType::Press: k = 1.8f; break;  // 2.58: the war machine
                case AttackType::Missile: k = 2.5f; break;
                default: break;
            }
            if (k <= 0.0f) continue;
            fit *= k;
        }
        if (static_cast<int>(idx) == lastAttack_) fit *= 0.1f;
        else if (static_cast<int>(idx) == prevAttack_) fit *= 0.45f;
        fit *= rng(w).range(0.7f, 1.3f);
        cands.push_back({a, fit});
        total += fit;
    }
    if (cands.empty() || total <= 0.0f) {
        comboLeft_ = 0;
        return false;
    }
    const AttackDef* chosen = cands.front().a;
    float r = rng(w).range(0.0f, total);
    for (const Cand& c : cands) {
        r -= c.score;
        if (r <= 0.0f) {
            chosen = c.a;
            break;
        }
    }
    if (inCombo) --comboLeft_;
    else if (phase_ < static_cast<int>(def_.phases.size())) comboLeft_ = std::max(0, def_.phases[phase_].combo - 1);
    outOfReach_ = 0.0f;
    attack_ = chosen;
    attackIndex_ = static_cast<int>(chosen - def_.attacks.data());
    prevAttack_ = lastAttack_;
    lastAttack_ = attackIndex_;
    ++patternIndex_;
    beginAttack(w);
    return true;
}

bool Enemy::forceAttack(GameWorld& w, const std::string& attackId) {
    if (!alive() || dormant() || state_ == EnemyState::Egg || state_ == EnemyState::Fallen || disguised()) return false;
    for (size_t i = 0; i < def_.attacks.size(); ++i) {
        if (def_.attacks[i].id != attackId) continue;
        sense(w);
        engaged_ = true;
        attack_ = &def_.attacks[i];
        attackIndex_ = static_cast<int>(i);
        beginAttack(w);
        return true;
    }
    return false;
}

void Enemy::beginAttack(GameWorld& w) {
    if (hasTitan_ && titan_ == TitanStage::Vent) {  // 2.58: an attack forced during its vents (editor test) closes them
        titan_ = TitanStage::None;
        heat_ = 0.0f;
    }
    state_ = EnemyState::Telegraph;
    stateTimer_ = attack_->telegraph * telegraphScale() / std::max(0.3f, phaseSpeed());
    if (def_.isBoss) stateTimer_ = std::max(0.3f, stateTimer_);  // always readable
    attackStarted_ = false;
    attackHit_ = false;
    partsStruck_ = false;
    attackClock_ = 0.0f;
    burstsLeft_ = 0;
    staged_.clear();
    leapLanded_ = false;
    face(playerPos_.x - box.center().x);
    aimDir_ = (playerPos_ - box.center()).normalized();
    if (aimDir_.lengthSq() < 0.01f) aimDir_ = {facing, 0};
    {
        Vec2 la = (playerPos_ - attackOrigin()).normalized();
        if (la.lengthSq() < 0.01f) la = aimDir_;
        laserAngle_ = dmath::atan2(la.y, la.x) - degToRad(attack_->sweepDegrees * 0.5f) * facing;
    }
    // 2.76.2: the rules of this run (an attack forced before its first step: the editor, the tests).
    partsFight_ = fightsByParts(*this, w);
    wholeBody_ = partsFight_ && w.simulationVersion() >= kWholeBodyContactSimulation;
    playClip(attackClip(*attack_, true), true);
    if (!attack_->telegraphSound.empty()) w.playSound(attack_->telegraphSound, box.center(), 0.7f);
    // Rain and eruptions announce where they will land.
    targets_.clear();
    if (attack_->type == AttackType::Rain || attack_->type == AttackType::Eruption) {
        int n = std::max(1, attack_->count);
        float spacing = std::max(attack_->spread, 24.0f);
        // Aimed where the player will be when it lands (lead), not where it stands now.
        Vec2 aim = attack_->lead > 0.0f ? predictPlayer(w, (attack_->telegraph + 0.3f) * attack_->lead) : playerPos_;
        float dir = signf(aim.x - box.center().x);
        if (dir == 0.0f) dir = facing;
        for (int i = 0; i < n; ++i) {
            float x;
            if (attack_->stagger > 0.0f) {
                // A line that runs from the boss through the player's landing point and beyond
                // (centred on the player when it is right next to the boss, or above it).
                float start = box.center().x + dir * (box.w * 0.5f + 8.0f);
                float end = aim.x + dir * spacing * 2.0f;
                if (dir * (end - start) < spacing * 3.0f) {
                    start = aim.x - dir * spacing * (n - 1) * 0.5f;
                    end = aim.x + dir * spacing * (n - 1) * 0.5f;
                }
                x = n > 1 ? start + (end - start) * static_cast<float>(i) / static_cast<float>(n - 1) : aim.x;
            } else {
                x = aim.x + (static_cast<float>(i) - (n - 1) * 0.5f) * spacing + rng(w).range(-6.0f, 6.0f);
            }
            Vec2 from{x, aim.y - 40.0f};
            Vec2 to{x, aim.y + 400.0f};
            if (def_.isBoss) {  // bosses may stand above or below the player
                from.y = std::min(aim.y, box.center().y) - 40.0f;
                to.y = std::max(aim.y, box.bottom()) + 400.0f;
            }
            float groundY = aim.y;
            if (auto t = w.physics().raycast(from, to, true)) groundY = from.y + (to.y - from.y) * *t;
            targets_.push_back({x, groundY});
        }
        warnTimer_ = 0.0f;
    }
    if (attack_->type == AttackType::Laser) w.playSound("sounds/laser_charge.wav", box.center(), 0.8f);
    if (attack_->isGuardianType()) guardianBegin(w);
    if (attack_->isDragonType()) dragonBegin(w);
    if (attack_->isGolemType()) golemBegin(w);
    if (attack_->isPhoenixType()) phoenixBegin(w);
    if (attack_->isLicheType()) licheBegin(w);
    if (attack_->isTitanType()) titanBegin(w);
    if (hasMirror_ && doubles_ > 0) copyToDoubles(w);  // « Reflets »: the doubles strike too
}

const std::string& Enemy::attackClip(const AttackDef& a, bool telegraph) const {
    if (wholeBody_)
        if (const auto* c = PartRules::of(def_.id).clipsFor(a.id)) return telegraph ? c->first : c->second;
    return telegraph ? a.telegraphAnim : a.attackAnim;
}

void Enemy::faceDive() {
    if (wholeBody_ && attack_ && PartRules::of(def_.id).clipsFor(attack_->id) && std::abs(diveDir_.x) < 0.25f) return;
    face(diveDir_.x);
}

Vec2 Enemy::diveLane(Vec2 dir) const {
    const float half = box.h * 0.45f;
    if (!wholeBody_ || !attack_) return {-half, half};
    const Vec2 a = partsAcross(*this, attackClip(*attack_, false), dir);
    return {std::min(-half, a.x), std::max(half, a.y)};
}

float Enemy::diveLaneWidth(Vec2 dir) const {
    const Vec2 l = diveLane(dir);
    return l.y - l.x;
}

Vec2 Enemy::attackOrigin() const {
    // 2.76.2: fighting by parts, the origin its parts give an attack (« origins »: its drawing).
    if (attack_ && partsFight_)
        if (const Vec2* o = PartRules::of(def_.id).origin(attack_->id)) return box.bottomCenter() + Vec2{facing * o->x * def_.scale, o->y * def_.scale};
    if (attack_) return attackOriginOf(*attack_, box, facing, def_.scale);  // 2.75.2: shared with the raid sheets' diagram
    return box.center() + Vec2{facing * box.w * 0.4f, -box.h * 0.1f};
}

void Enemy::stepTelegraph(GameWorld& w, float dt) {
    if (!def_.flying) vel.x = approach(vel.x, 0.0f, 900.0f * dt);
    else if (attack_ && glidesDuring(*attack_)) phoenixGlide(w, dt, 0.55f, false);  // 2.56: the Phénix glides on
    else vel = lerpv(vel, {}, damp(6.0f, dt));
    if (!targets_.empty() && attack_) {
        warnTimer_ -= dt;
        if (warnTimer_ <= 0.0f) {
            warnTimer_ = 0.07f;
            for (const Vec2& t : targets_) w.particles().emit(attack_->warningEffect, t, 1.0f);
        }
    }
    // Ranged attackers keep tracking during the wind-up; melee commits early.
    if (attack_ && (attack_->type == AttackType::Projectile || attack_->type == AttackType::Arc || attack_->type == AttackType::Lunge) &&
        stateTimer_ > 0.15f) {
        Vec2 aim = playerPos_;
        if (attack_->lead > 0.0f) {
            float speed = attack_->type == AttackType::Lunge ? attack_->lungeSpeed : attack_->projectileSpeed;
            aim = predictPlayer(w, distance(box.center(), playerPos_) / std::max(60.0f, speed) * attack_->lead);
        }
        aimDir_ = (aim - box.center()).normalized();
        face(aimDir_.x);
    }
    if (attack_ && attack_->isDragonType()) dragonTelegraph(w, dt);
    if (attack_ && attack_->isGolemType()) golemTelegraph(w, dt);
    if (attack_ && attack_->type == AttackType::Sunbeam && stateTimer_ > 0.25f) planColumns(w);  // 2.56: they follow her, then hold
    if (stateTimer_ <= 0.0f && attack_) {
        state_ = EnemyState::Attack;
        stateTimer_ = attack_->active;
        playClip(attackClip(*attack_, false), true);
        performAttackStart(w);
    }
}

void Enemy::spawnImpact(GameWorld& w, const AttackDef& a, Vec2 t) {
    bool rain = a.type == AttackType::Rain;
    Projectile p;
    if (rain) {
        p.pos = p.prevPos = {t.x + rng(w).range(-4.0f, 4.0f), std::min(t.y, playerPos_.y) - a.rainHeight};
        p.vel = {rng(w).range(-12.0f, 12.0f), a.projectileSpeed};
        p.gravity = a.gravity;
        p.life = 4.0f;
    } else {
        p.pos = p.prevPos = t + Vec2{0, -6.0f};
        p.vel = {rng(w).range(-20.0f, 20.0f), -a.projectileSpeed};
        p.gravity = a.gravity > 0 ? a.gravity : 700.0f;
        p.life = 2.0f;
        w.particles().emit(a.eruptionEffect, t, 1.0f);
    }
    p.damage = a.damage;
    p.type = DamageType::Projectile;
    p.clip = a.projectile;
    p.radius = a.projectileRadius > 0 ? a.projectileRadius : 5.0f;
    p.light = hasPhoenix_ || hasLiche_ ? lightColor() : def_.lightColor;  // 2.56: the Phénix's feathers glow with its phase
    p.knockback = a.knockback;
    p.hitEffect = a.hitEffect.empty() ? "projectile_burst" : a.hitEffect;
    afflictShot(p, a, w);  // its slow (simulation 55: its paralysis, poison, burn)
    p.explosionRadius = a.explosionRadius;
    EnemyShots::arm(a, p, *this, 0, 1);  // projectiles à comportement (EnemyProjectiles.cpp)
    w.spawnProjectile(p);
    if (!rain && a.stagger > 0.0f) w.playSound("sounds/golem_slam.wav", t, 0.35f, 1.4f);
}

void Enemy::fireProjectiles(GameWorld& w, const AttackDef& a) {
    Vec2 origin = attackOrigin();
    Vec2 baseDir = a.type == AttackType::Spread ? Vec2{facing, 0.0f} : aimDir_;
    if (a.type == AttackType::Spread && a.lead > 0.0f) baseDir = aimDir_;  // aimed fans (bosses)
    Vec2 target = a.lead > 0.0f ? predictPlayer(w, distance(origin, playerPos_) / std::max(60.0f, a.projectileSpeed) * a.lead) : playerPos_;
    if ((hasDragon_ || hasLiche_) && a.type != AttackType::Arc) {
        // 2.50: the dragon's mouth is far from its middle (a big sprite): its shots leave its jaws
        // toward the target, so that right under it they still come at it (2.57: the Liche's
        // crystal, high on its staff, too).
        Vec2 d = (target - origin).normalized();
        if (d.lengthSq() > 0.01f) baseDir = d;
    }
    float baseAngle = dmath::atan2(baseDir.y, baseDir.x);
    for (int i = 0; i < a.count; ++i) {
        float off = a.count > 1 ? (i - (a.count - 1) * 0.5f) * degToRad(a.spread) : 0.0f;
        Projectile p;
        p.pos = p.prevPos = origin;
        if (a.type == AttackType::Arc) {
            // Ballistic lob that lands near the player (or where it is going).
            float g = a.gravity > 0 ? a.gravity : 500.0f;
            float dx = target.x - origin.x + off * 60.0f;
            float tFlight = std::clamp(std::abs(dx) / std::max(40.0f, a.projectileSpeed), 0.5f, 1.4f);
            float dy = target.y - origin.y;
            p.vel = {dx / tFlight, (dy - 0.5f * g * tFlight * tFlight) / tFlight};
            p.gravity = g;
        } else {
            p.vel = Vec2::fromAngle(baseAngle + off) * a.projectileSpeed;
            p.gravity = a.gravity;
        }
        p.damage = a.damage;
        p.type = DamageType::Projectile;
        p.clip = a.projectile;
        p.radius = a.projectileRadius > 0 ? a.projectileRadius : (a.projectile == "boss_orb" ? 7.0f : 4.5f);
        p.life = a.homing > 0.0f ? std::max(4.0f, a.homingTime + 2.5f) : 4.0f;
        p.light = hasPhoenix_ || hasLiche_ ? lightColor() : def_.lightColor;  // 2.56: the Phénix's feathers glow with its phase
        p.knockback = a.knockback;
        p.hitSound = "sounds/explosion.wav";
        p.hitEffect = a.hitEffect.empty() ? "projectile_burst" : a.hitEffect;
        afflictShot(p, a, w);  // its slow (simulation 55: its paralysis, poison, burn)
        p.explosionRadius = a.explosionRadius;
        p.homing = a.homing;
        p.homingTime = a.homingTime;
        if (a.explosionRadius > 0.0f) p.hitSound.clear();
        EnemyShots::arm(a, p, *this, i, a.count);  // projectiles à comportement (EnemyProjectiles.cpp)
        w.spawnProjectile(p);
    }
    w.particles().emit("muzzle_enemy", origin, 1.0f, baseDir);
    if (a.sound.empty()) w.playSound("sounds/enemy_shoot.wav", origin, 0.7f);
}

void Enemy::slam(GameWorld& w, const AttackDef& a) {
    Vec2 base = box.bottomCenter();
    w.shake(def_.isBoss ? 0.6f : 0.4f);
    w.rumble(0.6f, 0.4f, 200);
    w.playSound("sounds/golem_slam.wav", base, 1.0f);
    w.particles().emit("slam_dust", base, def_.isBoss ? 2.0f : 1.2f);
    for (float dir : {-1.0f, 1.0f}) {
        Projectile p;
        p.pos = p.prevPos = base + Vec2{dir * box.w * 0.5f, -6.0f};
        p.vel = {dir * a.projectileSpeed, 0.0f};
        p.damage = a.damage;
        p.type = DamageType::Explosion;
        p.clip = "shockwave";
        p.radius = 7.0f;
        p.life = a.range / std::max(30.0f, a.projectileSpeed);
        p.light = {255, 179, 71, 255};
        p.knockback = a.knockback;
        afflictShot(p, a, w, false);  // simulation 55: its slow, paralysis, poison, burn (none before)
        p.hitEffect = "slam_dust";
        w.spawnProjectile(p);
    }
    // Direct impact area
    DamageInfo d;
    d.amount = a.damage;
    d.type = DamageType::Explosion;
    d.source = base;
    d.knockback = a.knockback;
    d.stun = a.stun;  // 2.236 (a slam's paralysis, as before)
    if (w.simulationVersion() >= kAfflictionSimulation) {
        d.poison = a.poison;
        d.burn = a.burn;
    }
    const Rect impact = Rect::fromCenter(base, {box.w + 30, 24});
    w.hurtPlayersIn(impact, d);  // 2.62: every player it reaches
    if (a.quake) {
        // 2.236 (the Tonnebond): the ground of its whole room shakes; whoever stands on it is hit, however far (in the air:
        // spared). The room of L'Outremonde; elsewhere its arena, or the space around it.
        const std::optional<Rect> room = w.outremonde ? w.outremonde->salleOu(base) : std::nullopt;
        const Rect area = room ? *room : arenaArea(w);
        DamageInfo q = d;
        q.knockback = std::min(d.knockback, 60.0f);
        w.hurtPlayersWhere([&](const Player& p) { return p.grounded() && area.intersects(p.box) && !impact.intersects(p.box); }, q);
        w.shake(0.7f);
    }
}

void Enemy::performAttackStart(GameWorld& w) {
    const AttackDef& a = *attack_;
    attackStarted_ = true;
    if (!a.sound.empty()) w.playSound(a.sound, box.center(), 0.9f);
    if (a.isGuardianType()) {
        guardianStart(w);
        return;
    }
    if (a.isDragonType()) {
        dragonStart(w);
        return;
    }
    if (a.isGolemType()) {
        golemStart(w);
        return;
    }
    if (a.isPhoenixType()) {
        phoenixStart(w);
        return;
    }
    if (a.isLicheType()) {
        licheStart(w);
        return;
    }
    if (a.isTitanType()) {
        titanStart(w);
        return;
    }
    switch (a.type) {
        case AttackType::Rain:
        case AttackType::Eruption: {
            bool rain = a.type == AttackType::Rain;
            if (a.stagger > 0.0f) {
                // One impact after another: the line chases the player.
                for (size_t k = 0; k < targets_.size(); ++k) staged_.push_back({targets_[k], static_cast<float>(k) * a.stagger});
                stateTimer_ = std::max(stateTimer_, static_cast<float>(targets_.size()) * a.stagger + 0.05f);
            } else {
                for (const Vec2& t : targets_) spawnImpact(w, a, t);
            }
            if (!rain) {
                w.shake(0.25f);
                w.playSound("sounds/golem_slam.wav", box.center(), 0.6f, 1.3f);
            } else if (a.sound.empty()) {
                w.playSound("sounds/enemy_shoot.wav", box.center(), 0.6f, 0.8f);
            }
            targets_.clear();
            break;
        }
        case AttackType::Projectile:
        case AttackType::Spread:
        case AttackType::Arc:
            fireProjectiles(w, a);
            if (a.bursts > 1) {
                burstsLeft_ = a.bursts - 1;
                burstTimer_ = a.burstInterval;
                stateTimer_ = std::max(stateTimer_, static_cast<float>(a.bursts - 1) * a.burstInterval + 0.05f);
            }
            break;
        case AttackType::Lunge:
            vel.x = facing * a.lungeSpeed * phaseSpeed();
            vel.y = def_.flying ? aimDir_.y * a.lungeSpeed : -120.0f;
            if (def_.flying) vel = aimDir_ * a.lungeSpeed * (a.lead > 0.0f ? phaseSpeed() : 1.0f);
            break;
        case AttackType::Charge:
            chargeDistance_ = 0.0f;
            w.playSound("sounds/dash.wav", box.center(), 0.8f, 0.7f);
            break;
        case AttackType::Slam: slam(w, a); break;
        case AttackType::Leap: {
            // Ballistic jump onto the point where the player will be, high enough to clear
            // ledges (a perched player is not safe): apex at least 64 px above the higher end.
            Vec2 tgt = predictPlayer(w, std::max(a.lead, 0.5f));
            float groundY = tgt.y;
            Vec2 from{tgt.x, tgt.y - 40.0f}, to{tgt.x, tgt.y + 400.0f};
            if (hasGolem_ && floorKnown_) {
                // 2.52: the golem lands on its own floor (never into a pit nor on a ledge).
                const float lo = walkLo(), hi = walkHi();
                tgt.x = lo <= hi ? std::clamp(tgt.x, lo, hi) : (lo + hi) * 0.5f;
                groundY = floorY_;
                dropThrough_ = true;
            } else if (auto t = w.physics().raycast(from, to, true)) {
                groundY = from.y + (to.y - from.y) * *t;
            }
            float dx = std::clamp(tgt.x - box.center().x, -640.0f, 640.0f);
            if (std::abs(dx) < std::abs(tgt.x - box.center().x) && !hasGolem_) {
                // Too far for one leap: land as close as possible, on the ground there.
                float lx = box.center().x + dx;
                groundY = box.bottom();
                Vec2 f2{lx, std::min(tgt.y, box.bottom()) - 40.0f}, t2{lx, box.bottom() + 400.0f};
                if (auto t = w.physics().raycast(f2, t2, true)) groundY = f2.y + (t2.y - f2.y) * *t;
            }
            float dy = groundY - box.bottom();  // < 0: landing higher
            const float g = kLeapGravity;
            float apex = std::max({std::max(0.0f, -dy) + 64.0f, 96.0f + std::abs(dx) * 0.1f, g * a.leapTime * a.leapTime / 8.0f});
            float vy = -std::sqrt(2.0f * g * apex);
            float T = (-vy + std::sqrt(std::max(0.0f, vy * vy + 2.0f * g * dy))) / g;
            vel.x = dx / std::max(0.2f, T);
            vel.y = vy;
            face(dx);
            stateTimer_ = T + 0.8f;
            w.playSound("sounds/dash.wav", box.center(), 0.9f, 0.6f);
            w.particles().emit("slam_dust", box.bottomCenter(), 1.2f);
            break;
        }
        case AttackType::Laser:
            w.playSound("sounds/laser_fire.wav", box.center(), 0.9f);
            w.shake(0.2f);
            break;
        case AttackType::Summon: {
            playClip("summon", true);
            w.playSound("sounds/summon.wav", box.center(), 0.9f);
            int alive = 0;
            for (const auto& e : w.enemies())
                if (e->summonedBy == uid_ && e->alive()) ++alive;
            for (int i = 0; i < a.summonCount && alive < a.maxSummoned && !summonSpent(w, a); ++i, ++alive) {
                ++summoned_;  // raid « L'Horloger »: its whole life's count (GameWorld::finiteFoes)
                float side = (i % 2 == 0) ? facing : -facing;
                Vec2 pos = box.bottomCenter() + Vec2{side * (28.0f + 18.0f * static_cast<float>(i / 2)), 0.0f};
                if (def_.flying) pos.y += 10.0f;
                if (Enemy* e = w.spawnEnemy(a.summonId, pos, side < 0)) {
                    e->summonedBy = uid_;
                    e->countsForStats = false;
                    e->alert(w);
                }
            }
            break;
        }
        case AttackType::Melee:
        case AttackType::Contact:
        default: break;
    }
}

void Enemy::performAttackActive(GameWorld& w, float dt) {
    const AttackDef& a = *attack_;
    attackClock_ += dt;
    // 2.76.2 (rules of 17): a boss by parts — its parts that hurt (claws, breath, hammer…) and those that hurt during
    // this attack (its fists during « Frappe »…) strike with the attack's damage, once per attack; its whole body
    // hurts on contact besides (contactDamage). Its rush (Lunge) does it below, as in 2.76.0.
    if (partsFight_ && !partsStruck_ && a.type != AttackType::Lunge && a.damage > 0.0f && w.simulationVersion() >= kWholeBodyContactSimulation) {
        auto strikes = [&](const Player& q) { return hurtsWithParts(*this, q.box); };
        if (w.anyPlayerWhere(strikes)) {
            DamageInfo d;
            d.amount = a.damage;
            d.type = DamageType::Contact;
            d.source = box.center();
            d.knockback = a.knockback;
            afflictFrom(d, a, w);  // its slow (simulation 55: its paralysis, poison, burn)
            partsStruck_ = w.hurtPlayersWhere(strikes, d) || true;
        }
    }
    if (a.isGuardianType()) {
        guardianActive(w, dt);
        return;
    }
    const bool glide = glidesDuring(a);  // 2.56: the Phénix glides on while it throws
    if (a.isDragonType()) {
        dragonActive(w, dt);
        if (glide) phoenixGlide(w, dt, 0.55f, false);
        return;
    }
    if (a.isGolemType()) {
        golemActive(w, dt);
        return;
    }
    if (a.isPhoenixType()) {
        phoenixActive(w, dt);
        if (glide) phoenixGlide(w, dt, 0.55f, false);
        return;
    }
    if (a.isLicheType()) {
        licheActive(w, dt);
        return;
    }
    if (a.isTitanType()) {
        titanActive(w, dt);
        return;
    }
    // Staggered impacts (eruption lines) and further volleys (bursts), re-aimed each time.
    for (size_t k = 0; k < staged_.size();) {
        if (attackClock_ >= staged_[k].time) {
            spawnImpact(w, a, staged_[k].at);
            staged_.erase(staged_.begin() + static_cast<std::ptrdiff_t>(k));
        } else {
            ++k;
        }
    }
    if (burstsLeft_ > 0) {
        burstTimer_ -= dt;
        if (burstTimer_ <= 0.0f) {
            --burstsLeft_;
            burstTimer_ = a.burstInterval;
            Vec2 aim = a.lead > 0.0f ? predictPlayer(w, distance(box.center(), playerPos_) / std::max(60.0f, a.projectileSpeed) * a.lead) : playerPos_;
            aimDir_ = (aim - box.center()).normalized();
            if (aimDir_.lengthSq() < 0.01f) aimDir_ = {facing, 0.0f};
            face(aimDir_.x);
            fireProjectiles(w, a);
        }
    }
    DamageInfo d;
    d.amount = a.damage;
    d.type = DamageType::Contact;
    d.source = box.center();
    d.knockback = a.knockback;
    afflictFrom(d, a, w);  // its slow (simulation 55: its paralysis, poison, burn)
    switch (a.type) {
        case AttackType::Melee: {
            vel.x = approach(vel.x, 0.0f, 900.0f * dt);
            Rect hit = Rect::fromCenter(box.center() + Vec2{facing * (box.w * 0.5f + a.range * 0.4f), 0},
                                        {a.range * 0.9f, box.h + 4});
            if (!attackHit_ && w.playerIn(hit)) attackHit_ = w.hurtPlayersIn(hit, d) || true;
            break;
        }
        case AttackType::Lunge:
            if (fightsByParts(*this, w)) {
                // 2.76.0: its bite: only its parts that hurt during it (its head), not its whole box.
                auto bites = [&](const Player& q) { return hurtsWithParts(*this, q.box); };
                if (!attackHit_ && w.anyPlayerWhere(bites)) attackHit_ = w.hurtPlayersWhere(bites, d) || true;
            } else if (!attackHit_ && w.playerIn(box.expanded(2))) {
                attackHit_ = w.hurtPlayersIn(box.expanded(2), d) || true;
            }
            if (!def_.flying) vel.x = approach(vel.x, 0.0f, 300.0f * dt);
            break;
        case AttackType::Charge: {
            float sp = a.lungeSpeed * phaseSpeed();
            vel.x = facing * sp;
            if (hasGolem_ && floorKnown_ && ((facing > 0.0f && box.center().x + sp * dt > walkHi()) || (facing < 0.0f && box.center().x - sp * dt < walkLo()))) {
                // 2.52: the golem skids to a halt before the end of its floor (a pit, a crust).
                vel.x = 0.0f;
                stateTimer_ = 0.0f;
                w.particles().emit("slam_dust", box.bottomCenter() + Vec2{facing * box.w * 0.5f, 0.0f}, 1.4f);
                break;
            }
            chargeDistance_ += sp * dt;
            if (!attackHit_ && w.playerIn(box.expanded(2))) attackHit_ = w.hurtPlayersIn(box.expanded(2), d) || true;
            hopTimer_ -= dt;  // reused as dust emission timer while charging
            if (hopTimer_ <= 0.0f && grounded_) {
                hopTimer_ = 0.06f;
                w.particles().emit("dust_run", box.bottomCenter(), 1.4f, {-facing, -0.3f});
            }
            if (chargeDistance_ > a.range * 2.5f) stateTimer_ = 0.0f;
            break;
        }
        case AttackType::Laser: {
            float sweep = degToRad(a.sweepDegrees) * facing;
            float progress = a.active > 0 ? 1.0f - std::max(0.0f, stateTimer_) / a.active : 1.0f;
            float ang = laserAngle_ + sweep * progress;
            Vec2 origin = attackOrigin();
            Vec2 end = origin + Vec2::fromAngle(ang) * a.laserLength;
            if (auto t = w.physics().raycast(origin, end)) end = origin + (end - origin) * *t;
            auto inBeam = [&](const Player& q) { return Collision::segmentIntersectsRect(origin, end, q.box); };
            if (laserHitTimer_ <= 0.0f && w.anyPlayerWhere(inBeam)) {
                d.type = DamageType::Projectile;
                if (w.hurtPlayersWhere(inBeam, d)) laserHitTimer_ = 0.4f;
            }
            w.particles().emit("laser_sparks", end, 0.4f);
            break;
        }
        case AttackType::Leap:
            if (!leapLanded_ && attackClock_ > 0.12f && grounded_) {
                leapLanded_ = true;
                dropThrough_ = false;
                vel.x = 0.0f;
                slam(w, a);
                stateTimer_ = std::min(stateTimer_, 0.15f);
            }
            break;
        default:
            if (!def_.flying) vel.x = approach(vel.x, 0.0f, 900.0f * dt);
            break;
    }
    if (glide) phoenixGlide(w, dt, 0.55f, false);
}

void Enemy::stepAttack(GameWorld& w, float dt) {
    if (!attack_) {
        state_ = EnemyState::Chase;
        return;
    }
    performAttackActive(w, dt);
    if (stateTimer_ <= 0.0f) finishAttack(w);
}

void Enemy::finishAttack(GameWorld& w) {
    if (attack_ && attack_->isGuardianType()) guardianEnd(w);
    if (attack_ && attack_->isDragonType()) dragonEnd(w, false);
    if (attack_ && attack_->isGolemType()) golemEnd(w, false);
    if (attack_ && attack_->isPhoenixType()) phoenixEnd(w, false);
    if (attack_ && attack_->isLicheType()) licheEnd(w, false);
    if (attack_ && attack_->isTitanType()) titanEnd(w, false);
    if (hasLiche_ && def_.isBoss && comboLeft_ <= 0) {
        // 2.57: after a few spells at the same altar, the Liche leaves for another one.
        ++castsHere_;
        if (castsHere_ >= 2 || (castsHere_ >= 1 && rng(w).chance(0.6f))) teleportDue_ = true;
    }
    if (hasGolem_) {
        walkTime_ = 0.0f;  // 2.52: its steps before the next blow
        dropThrough_ = false;
    }
    if (attackIndex_ >= 0 && attackIndex_ < static_cast<int>(attackCooldowns_.size()))
        attackCooldowns_[attackIndex_] = attack_->cooldown * phaseCooldown();
    state_ = EnemyState::Recover;
    stateTimer_ = attack_->recover * phaseCooldown();
    if (def_.isBoss && comboLeft_ > 0) stateTimer_ = 0.12f;  // the next blow of the combo follows at once
    staged_.clear();
    burstsLeft_ = 0;
    playClip(anim_.has("recover") ? "recover" : "idle", true);
    attack_ = nullptr;
    if (hasTitan_ && def_.isBoss) titanAfterAttack(w);  // 2.58: its heat; full, it vents
}

// ================================================================= render

void Enemy::render(RenderContext& ctx) const {
    if (!anim_.set() || !anim_.set()->texture) return;
    if (state_ == EnemyState::Dormant && !ctx.editor) return;
    const Texture& tex = *anim_.set()->texture;
    Vec2 feet = lerpv(prevBox.bottomCenter(), box.bottomCenter(), ctx.alpha);
    bool flip = facing < 0.0f;
    Rect src = anim_.sourceRect();
    if (EnemyMechanics::renderInstead(*this, ctx, feet)) return;  // 2.109: a mimic shows the pickup it looks like
    if (state_ == EnemyState::Egg || eggBroken_) {  // 2.107: its egg, its cracks, its light (EnemyEgg.cpp)
        renderEgg(ctx, tex, src, feet, flip);
        return;
    }
    // 2.135: the golem's titanic leap above its arena stays out of sight where the camera shows the vault over the
    // fight (combat_zone « viewAbove », the giga arenas of the campaign), as under the flat roof of before: it fades
    // above its arena's roof and back as it falls in (display only).
    float seen = 1.0f;
    if (skyborne()) seen = std::clamp((feet.y - climbSpot_.y) / 120.0f, 0.0f, 1.0f);
    if (seen <= 0.0f) return;
    Rect dst = anim_.destRect(feet, flip, def_.scale);
    Color tint = def_.tint;
    if (state_ == EnemyState::Dormant) tint.a = 110;
    if (state_ == EnemyState::Dead) tint.a = static_cast<uint8_t>(std::clamp(deathTimer_ / 0.9f, 0.0f, 1.0f) * 255);
    if (hasLiche_) {
        // 2.57: the Liche fades out of one altar and into another; its soul hidden in its
        // phylactery, it is a translucent shade.
        if (state_ == EnemyState::TeleportOut) tint.a = static_cast<uint8_t>(255 * std::clamp(stateTimer_ / 0.55f, 0.0f, 1.0f));
        if (state_ == EnemyState::TeleportIn) tint.a = static_cast<uint8_t>(255 * (1.0f - std::clamp(stateTimer_ / 0.4f, 0.0f, 1.0f)));
        if (warded_) tint.a = static_cast<uint8_t>(tint.a * (0.45f + 0.1f * dmath::sin(ctx.time * 3.0f)));
        renderAltarFx(ctx);
    }
    if (hasTitan_ && stalled() && state_ != EnemyState::Dead) {
        // 2.58: the Titan stalled: its lights dead, its metal dull.
        tint.r = static_cast<uint8_t>(tint.r * 0.62f);
        tint.g = static_cast<uint8_t>(tint.g * 0.62f);
        tint.b = static_cast<uint8_t>(tint.b * 0.68f);
    }
    tint = EnemyMechanics::tint(*this, ctx, tint);  // 2.109: out of phase, a shadow, its rage
    tint.a = static_cast<uint8_t>(tint.a * seen);
    ctx.r.drawWorldTexture(tex, &src, dst, tint, BlendMode::Alpha, flip);
    EnemyMechanics::renderOver(*this, ctx, tex, src, dst, feet, flip);  // 2.109: its shield, plates, stun, rage
    if (hasTitan_) renderTitanFx(ctx);  // 2.58: its reactor's heat, its bare core, its restart
    if (warded_ && state_ != EnemyState::Dead)
        ctx.r.drawWorldTexture(tex, &src, dst, Color{150, 235, 255, static_cast<uint8_t>(50 + 30 * dmath::sin(ctx.time * 5.0f))}, BlendMode::Additive,
                               flip);
    // Hurt flash and telegraph pulse (additive overlays of the same frame)
    if (hurtFlash_ > 0.0f)
        ctx.r.drawWorldTexture(tex, &src, dst, Color{255, 255, 255, static_cast<uint8_t>(hurtFlash_ / 0.14f * 220)},
                               BlendMode::Additive, flip);
    if (state_ == EnemyState::Telegraph) {
        float pulse = 0.5f + 0.5f * dmath::sin(ctx.time * 28.0f);
        ctx.r.drawWorldTexture(tex, &src, dst, Color{255, 60, 90, static_cast<uint8_t>(60 + 120 * pulse)},
                               BlendMode::Additive, flip);
    }
    if (lastStand_) {
        // Its last light: a white glare that throbs faster and faster (2.33).
        float pulse = 0.5f + 0.5f * dmath::sin(ctx.time * 16.0f);
        Color lc = lightColor();
        ctx.r.drawWorldGlow(feet + Vec2{0, -box.h * 0.5f}, std::max(box.w, box.h) * def_.scale * (1.1f + 0.3f * pulse),
                            Color{lc.r, lc.g, lc.b, static_cast<uint8_t>(120 + 100 * pulse)});
        ctx.r.drawWorldTexture(tex, &src, dst, Color{255, 255, 255, static_cast<uint8_t>(40 + 80 * pulse)}, BlendMode::Additive, flip);
    }
    if (doubles_ > 0 && state_ != EnemyState::Dead) {
        // « Reflets »: the true guardian wears a green aura (only it loses health).
        float pulse = 0.5f + 0.5f * dmath::sin(ctx.time * 5.0f);
        ctx.r.drawWorldGlow(feet + Vec2{0, -box.h * 0.5f}, std::max(box.w, box.h) * def_.scale * (0.9f + 0.15f * pulse),
                            Color{120, 230, 140, static_cast<uint8_t>(110 + 60 * pulse)});
        ctx.r.drawWorldTexture(tex, &src, dst, Color{120, 230, 140, static_cast<uint8_t>(40 + 40 * pulse)}, BlendMode::Additive, flip);
    }
    if (mirrorOf_ != 0 && state_ != EnemyState::Dead) {
        // A double: an icy shimmer over its translucent body.
        float sh = 0.5f + 0.5f * dmath::sin(ctx.time * 7.0f + static_cast<float>(uid_));
        ctx.r.drawWorldTexture(tex, &src, dst, Color{170, 230, 255, static_cast<uint8_t>(30 + 50 * sh)}, BlendMode::Additive, flip);
    }
    if (state_ == EnemyState::Defend) {
        Vec2 c = feet + Vec2{facing * box.w * 0.55f, -box.h * 0.5f};
        ctx.r.drawWorldGlow(c, 14.0f, {255, 179, 71, 120});
    }
    if (eggStage_ == 2 && state_ != EnemyState::Dead) {
        // 2.107: hatched from its egg, its rage burns around it (its light, throbbing).
        const float pulse = 0.5f + 0.5f * dmath::sin(ctx.time * 9.0f + static_cast<float>(uid_ % 7));
        const Color lc = lightColor();
        ctx.r.drawWorldGlow(feet + Vec2{0, -box.h * 0.5f}, std::max(box.w, box.h) * def_.scale * (0.75f + 0.2f * pulse),
                            lc.withAlpha(static_cast<uint8_t>(60 + 50 * pulse)));
        ctx.r.drawWorldTexture(tex, &src, dst, Color{lc.r, lc.g, lc.b, static_cast<uint8_t>(25 + 40 * pulse)}, BlendMode::Additive, flip);
    }
    if (state_ != EnemyState::Dead && state_ != EnemyState::Dormant) {
        Vec2 eye = feet + Vec2{facing * box.w * 0.2f, -box.h * 0.6f};
        ctx.lights.add(eye, def_.lightRadius * seen, lightColor());
    }
    if (inAshes()) renderAshes(ctx);  // 2.56: the Phénix in its ashes, its rebirth
}

void Enemy::renderTelegraph(RenderContext& ctx) const {
    EnemyMechanics::renderTop(*this, ctx);  // 2.109: its countdown, its twin's beam, its totem's, its aura
    if (state_ == EnemyState::Egg) {  // 2.107: how long its egg has left
        renderEggTimer(ctx);
        return;
    }
    if (state_ != EnemyState::Telegraph && state_ != EnemyState::Attack && state_ != EnemyState::Alert) return;
    Vec2 feet = lerpv(prevBox.bottomCenter(), box.bottomCenter(), ctx.alpha);
    Vec2 top = feet + Vec2{0, -box.h * def_.scale - 10.0f};
    if (state_ == EnemyState::Alert || state_ == EnemyState::Telegraph) {
        auto warn = ctx.res.texture("textures/fx/warning.png");
        float bob = dmath::sin(ctx.time * 12.0f) * 1.5f;
        if (warn) {
            float s = state_ == EnemyState::Alert ? 12.0f : 14.0f;
            ctx.r.drawWorldTexture(*warn, nullptr, Rect::fromCenter(top + Vec2{0, bob}, {s, s}));
        }
    }
    if (!attack_) return;
    float prog = state_ == EnemyState::Telegraph ? 1.0f - std::max(0.0f, stateTimer_) / std::max(0.01f, attack_->telegraph)
                                                 : 1.0f;
    Color warnCol{255, 77, 109, static_cast<uint8_t>(80 + 140 * prog)};
    if (attack_->isGuardianType()) {
        renderGuardian(ctx, prog);
        return;
    }
    if (attack_->isDragonType()) {
        renderDragon(ctx, std::clamp(prog, 0.0f, 1.0f));
        return;
    }
    if (attack_->isGolemType()) {
        renderGolem(ctx, std::clamp(prog, 0.0f, 1.0f));
        return;
    }
    if (attack_->isPhoenixType()) {
        renderPhoenix(ctx, std::clamp(prog, 0.0f, 1.0f));
        return;
    }
    if (attack_->isLicheType()) {
        renderLiche(ctx, std::clamp(prog, 0.0f, 1.0f));
        return;
    }
    if (attack_->isTitanType()) {
        renderTitan(ctx, std::clamp(prog, 0.0f, 1.0f));
        return;
    }
    switch (attack_->type) {
        case AttackType::Laser: {
            Vec2 origin = attackOrigin();
            Color bc = attack_->beamColor;
            float ang = laserAngle_;
            if (state_ == EnemyState::Attack) {
                float progress = attack_->active > 0 ? 1.0f - std::max(0.0f, stateTimer_) / attack_->active : 1.0f;
                ang += degToRad(attack_->sweepDegrees) * facing * progress;
            }
            Vec2 end = origin + Vec2::fromAngle(ang) * attack_->laserLength;
            if (state_ == EnemyState::Telegraph) {
                // 2.128: its aim, a soft thread of light thickening as it charges, a glint at its mouth.
                AttackFx afx(ctx);
                const float px = 1.0f / std::max(0.05f, ctx.r.view().scale);
                afx.streak(origin, end, (6.0f + 12.0f * prog) * px * 1.8f, bc.withAlpha(warnCol.a));
                afx.soft(AttackFx::Soft::Spark, afx.frameAt(AttackFx::Soft::Spark, 14.0f), origin, {10.0f + 14.0f * prog, 10.0f + 14.0f * prog},
                         bc.withAlpha(warnCol.a));
            } else if (BeamRenderer::draw(ctx.r, ctx.res, attack_->beamTexture, origin, ang, attack_->laserLength,
                                          attack_->beamWidth, ctx.time)) {
                // Textured beam (flame, frost...): a glow at the mouth and its light.
                Color sc = BeamRenderer::styleColor(attack_->beamTexture, bc);
                ctx.r.drawWorldGlow(origin, attack_->beamWidth * 1.4f, sc.withAlpha(140));
                ctx.r.drawWorldGlow(end, attack_->beamWidth, sc.withAlpha(110));
                ctx.lights.add((origin + end) * 0.5f, attack_->laserLength * 0.6f, sc);
            } else {
                // The drawn line of old (no style): a soft beam of its colour, a white core.
                AttackFx afx(ctx);
                afx.streak(origin, end, 14.0f, bc.withAlpha(230));
                afx.streak(origin, end, 5.0f, {255, 240, 240, 255});
                ctx.r.drawWorldGlow(origin, 16.0f, bc.withAlpha(160));
                ctx.lights.add((origin + end) * 0.5f, attack_->laserLength * 0.6f, bc);
            }
            break;
        }
        case AttackType::Slam:
            if (state_ == EnemyState::Telegraph) {
                // 2.128: cracks of light running out from its feet over the reach of the blow.
                AttackFx afx(ctx);
                const float half = (attack_->range * 2.0f * prog + box.w) * 0.5f;
                const Vec2 at = box.bottomCenter();
                const Color c{255, 77, 109, static_cast<uint8_t>(60 + 80 * prog)};
                afx.streak({at.x - half, at.y - 3.0f}, {at.x + half, at.y - 3.0f}, 20.0f, c);
                afx.crack(at.x - half, at.x + half, at.y - 2.0f, 14.0f, c.withAlpha(static_cast<uint8_t>(std::min(255, 2 * c.a))), static_cast<int>(uid_ % 4));
                ctx.r.drawWorldGlow(at + Vec2{0.0f, -3.0f}, box.w * 0.6f + 10.0f * prog, c.withAlpha(static_cast<uint8_t>(30 + 50 * prog)));
            }
            break;
        case AttackType::Rain:
        case AttackType::Eruption:
            if (state_ == EnemyState::Telegraph) {
                // 2.128: a target circle of light on the ground where each one falls (or bursts).
                AttackFx afx(ctx);
                for (const Vec2& t : targets_) {
                    float r = 6.0f + 10.0f * prog;
                    afx.groundMark(AttackFx::kTarget, t + Vec2{0, -1.5f}, r * 1.15f, warnCol, 0.32f);
                    ctx.r.drawWorldGlow(t, r * 1.4f, warnCol.withAlpha(static_cast<uint8_t>(40 + 60 * prog)));
                }
            }
            break;
        case AttackType::Leap:
            if (state_ == EnemyState::Telegraph) {
                // Where it is going to land: under the player.
                // 2.128: its shadow growing there, a sigil of light round it.
                AttackFx afx(ctx);
                Vec2 c = playerPos_ + Vec2{0.0f, 12.0f};
                float r = 10.0f + 18.0f * prog;
                afx.groundMark(AttackFx::kShadow, c, r * 0.9f, Color{20, 6, 12, static_cast<uint8_t>(60 + 100 * prog)}, 0.28f, BlendMode::Alpha);
                afx.groundMark(AttackFx::kSigil, c + Vec2{0.0f, -0.5f}, r * 1.1f, warnCol, 0.3f);
                ctx.r.drawWorldGlow(c, r * 1.3f, warnCol.withAlpha(static_cast<uint8_t>(50 + 70 * prog)));
            }
            break;
        case AttackType::Charge:
        case AttackType::Lunge:
            if (state_ == EnemyState::Telegraph) {
                // 2.128: a streak out of its front and arrows the way it will rush.
                AttackFx afx(ctx);
                Vec2 c = box.center();
                Vec2 tip = c + Vec2{facing * (box.w * 0.5f + 18.0f + 10.0f * prog), 0};
                afx.streak(c + Vec2{facing * box.w * 0.5f, 0}, tip, 14.0f, warnCol);
                const Color arrow = warnCol.withAlpha(static_cast<uint8_t>(std::min(255, warnCol.a + 40)));
                for (int i = 0; i < 3; ++i)
                    afx.chevron(tip + Vec2{facing * (5.0f + 10.0f * static_cast<float>(i) + std::fmod(ctx.time * 30.0f, 10.0f)), 0.0f}, {facing, 0.0f}, 11.0f,
                                arrow.withAlpha(static_cast<uint8_t>(arrow.a * (1.0f - 0.25f * static_cast<float>(i)))), i == 0);
            }
            break;
        default: break;
    }
}

}  // namespace cosmic
