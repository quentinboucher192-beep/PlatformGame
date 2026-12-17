// 2.155 (simulation 24), « Domptable » (docs/ENEMY_FORMAT.md § 2.18): a creature whose definition has a `mount` block,
// weakened to its share of health, is tamed with Interact: it leaves the level (counted as beaten) and Nova rides it
// for the rest of the level. Its health takes the blows meant for her, its endurance pays for its flight, its climb and
// its attacks (Attack, then the keys of the power slots 1 to 3: her powers rest while she rides). Interact again gets
// her off; it waits where she left it and Interact rides it again. Its health at 0, it runs away and she is thrown up.
// Every rule here is in the fixed step and reads only the inputs (records, replays, the TAS); its animation is display.

#include <algorithm>
#include <cmath>
#include <iterator>

#include "engine/resources/ResourceManager.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "engine/rendering/Renderer.h"
#include "game/gameplay/Entity.h"
#include "game/player/Player.h"

namespace cosmic {

namespace {

static_assert(EnemyMount::kMaxAttacks == 4, "Mount::cooldown holds one per attack");

AnimationSetPtr mountAnimation(GameWorld& w, const EnemyDefinition& d) {
    if (!d.assetRoot.empty()) w.resources().pushMount(d.assetRoot);
    AnimationSetPtr set = w.resources().animation(d.animation);
    if (!d.assetRoot.empty()) w.resources().popMount();
    return set;
}

static_assert(std::size(kMountAttackKeys) == EnemyMount::kMaxAttacks, "one key per attack");

}  // namespace

Vec2 Player::mountedSize(const EnemyDefinition& def, bool seated) const {
    const float h = seated ? def.size.y * def.mount->seat + cfg_.size.y - kSeatedDrop : def.size.y * (1.0f - def.mount->seat) + cfg_.size.y;
    return {std::max(def.size.x, cfg_.size.x), std::max(h, def.size.y)};
}

bool Player::mountUp(GameWorld& w, std::shared_ptr<const EnemyDefinition> shared, float hp, float stamina, Vec2 at, float face) {
    const EnemyDefinition& def = *shared;
    if (!def.mount || mount_) return false;
    const Rect before = box;
    const bool seated = w.simulationVersion() >= kFlyerControlSimulation;
    box = Rect::fromBottomCenter(at, mountedSize(def, seated));
    // Off the walls it would overlap where it stands (a creature flush against one); no room: she stays as she was.
    if (w.physics().overlapsSolid(box, moveOptions()) && !fitWiderHitbox(w, Rect::fromBottomCenter(at, cfg_.size))) {
        box = before;
        w.hint("Pas assez de place pour monter", 1.2f, w.ownNotice());
        return false;
    }
    prevBox = box;
    Mount m;
    m.def = shared;
    m.hp = hp;
    m.stamina = std::min(stamina, def.mount->stamina);
    m.seated = seated;
    m.anim.setSet(mountAnimation(w, def));
    m.anim.play("idle", true);
    mount_ = std::move(m);
    crouchBox_ = false;
    facing = face < 0.0f ? -1.0f : 1.0f;
    vel = {};
    attackTimer_ = 0.0f;
    if (state_ != PlayerState::Hurt) state_ = PlayerState::Fall;
    w.playSound("sounds/power_unlock.wav", center(), 0.7f);
    w.particles().emit("heal", center(), 1.0f);
    w.emit("player", "mount");
    return true;
}

bool Player::dismount(GameWorld& w) {
    if (!mount_) return false;
    const EnemyMount& m = *mount_->def->mount;
    const bool here = m.kind == MountKind::Flyer || grounded_ || (m.kind == MountKind::Swimmer && inWater);
    if (!here) {
        w.hint("Descendre : au sol", 1.0f, w.ownNotice());
        return false;
    }
    ParkedMount p;
    p.def = mount_->def;
    p.hp = mount_->hp;
    p.stamina = mount_->stamina;
    p.feet = box.bottomCenter();
    p.facing = facing;
    p.anim = mount_->anim;
    p.anim.play("idle", true);
    w.parkedMounts().push_back(std::move(p));
    mount_.reset();
    w.stats().dismounts++;  // 2.167: achievements only
    // Her standing box lies within the two of them (as wide, never taller): always room for it.
    setHitbox(cfg_.size);
    prevBox = box;
    vel = {0.0f, -cfg_.jumpVelocity() * 0.55f};
    grounded_ = false;
    state_ = PlayerState::Jump;
    w.playSound("sounds/jump.wav", center(), 0.7f);
    w.particles().emit("jump_puff", feet(), 1.0f);
    w.emit("player", "dismount");
    return true;
}

void Player::loseMount(GameWorld& w, bool eject) {
    if (!mount_) return;
    const EnemyDefinition& def = *mount_->def;
    const Vec2 at = feet();
    mount_.reset();
    w.stats().dismounts++;  // 2.167: achievements only
    setHitbox(cfg_.size);
    prevBox = box;
    w.playSound(def.hurtSound, at, 0.9f);
    w.particles().emit("smoke_puff_big", at + Vec2{0.0f, -def.size.y * 0.5f}, 1.0f);
    if (!eject) return;
    launch(w, {-facing * 110.0f, -cfg_.jumpVelocity() * 0.8f}, false);
    invulnTimer_ = std::max(invulnTimer_, 1.5f);
    w.hint("Ta monture s'enfuit !", 1.5f, w.ownNotice());
    w.emit("player", "mountLost");
}

Player::MountTarget Player::findMountTarget(const GameWorld& w) const {
    MountTarget t;
    if (mount_ || w.simulationVersion() < kMountSimulation || !alive()) return t;
    const Rect reach = box.expanded(kMountReach);
    float bestD = 1e30f;
    const auto& parked = w.parkedMounts();
    for (size_t i = 0; i < parked.size(); ++i) {
        const Rect r = Rect::fromBottomCenter(parked[i].feet, parked[i].def->size);
        const float d = (r.center() - center()).length();
        if (r.intersects(reach) && d < bestD) t.parked = static_cast<int>(i), bestD = d;
    }
    if (t.parked >= 0) return t;
    for (const auto& e : w.enemies()) {
        if (!e->tameable() || !e->box.intersects(reach)) continue;
        const float d = (e->center() - center()).length();
        if (!t.enemy || d < bestD) t.enemy = e.get(), bestD = d;
    }
    return t;
}

Vec2 Player::spriteFeet(float alpha) const {
    Vec2 f = renderFeet(alpha);
    if (mount_) {
        const EnemyDefinition& d = *mount_->def;
        f.y -= mount_->seated ? d.size.y * d.mount->seat - kSeatedDrop : d.size.y * (1.0f - d.mount->seat);
    }
    return f;
}

bool Player::handleMountInteract(GameWorld& w) {
    if (mount_) return dismount(w);
    const MountTarget t = findMountTarget(w);
    if (t.parked >= 0) {
        const ParkedMount p = w.parkedMounts()[static_cast<size_t>(t.parked)];
        if (!mountUp(w, p.def, p.hp, p.stamina, p.feet, p.facing)) return false;
        w.parkedMounts().erase(w.parkedMounts().begin() + t.parked);
        return true;
    }
    if (!t.enemy) return false;
    const EnemyDefinition& def = t.enemy->def();
    if (!mountUp(w, std::make_shared<const EnemyDefinition>(def), def.mount->hp, def.mount->stamina, t.enemy->box.bottomCenter(), t.enemy->facing)) return false;
    t.enemy->tame(w);
    w.stats().tamed++;
    w.stats().tamedSpecies.insert(def.id);  // 2.167: achievements only
    w.hint("Domptage réussi : " + def.name, 1.6f, w.ownNotice());
    return true;
}

void Player::stepMountEffort(GameWorld& w, const PlayerInput& in, float dt) {
    Mount& mt = *mount_;
    const EnemyMount& m = *mt.def->mount;
    mt.exerting = false;
    if (m.kind == MountKind::Flyer && !grounded_ && !inWater) w.stats().mountFlight += dt;  // 2.167: achievements only
    if (!controlEnabled) return;
    switch (m.kind) {
        case MountKind::Flyer:
            if (w.simulationVersion() >= kFlyerControlSimulation) {
                if (grounded_ || inWater) break;
                // Jump held at once (no wait for the jump buffer: pressed again, it beats its wings again).
                const bool held = in.isHeld(Action::Jump);
                if (held && mt.stamina > 0.0f) {
                    // Steered on its endurance: Up climbs, Down comes down, else it holds its height (a jump rising
                    // faster is never slowed). Its wing beat outweighs Nova's falling gravity (×1.65) twice over: a
                    // fall is caught within a fraction of a second.
                    const float target = in.move.y < -0.3f ? -m.effortSpeed : (in.move.y > 0.3f ? m.effortSpeed * 0.7f : 0.0f);
                    if (vel.y > target) vel.y = approach(vel.y, target, 2600.0f * dt);
                    mt.stamina = std::max(0.0f, mt.stamina - m.effortCost * dt);
                    mt.exerting = true;
                    jumpCutAvailable_ = false;
                } else if (in.move.y <= 0.5f) {
                    const float fall = held ? 60.0f : 150.0f;  // its wings out: a glide (Jump held), a soft fall; Down dives
                    if (vel.y > fall) vel.y = approach(vel.y, fall, 1500.0f * dt);
                }
                break;
            }
            // Simulation 24: held Jump in the air, it flies up while it has endurance, then only glides.
            if (!grounded_ && !inWater && in.isHeld(Action::Jump) && jumpBufferTimer_ <= 0.0f) {
                if (mt.stamina > 0.0f && vel.y > -m.effortSpeed * 0.9f) {  // never slows a jump rising faster
                    vel.y = approach(vel.y, -m.effortSpeed, 1400.0f * dt);
                    mt.stamina = std::max(0.0f, mt.stamina - m.effortCost * dt);
                    mt.exerting = true;
                    jumpCutAvailable_ = false;
                } else if (mt.stamina <= 0.0f && vel.y > 60.0f) {
                    vel.y = approach(vel.y, 60.0f, 1500.0f * dt);
                }
            }
            break;
        case MountKind::Climber: {
            // Against a wall, pushing toward it: it clings and climbs (Up / Down) while it has endurance.
            const int wd = wallDirection(w);
            if (!grounded_ && wd != 0 && signf(in.move.x) == static_cast<float>(wd) && mt.stamina > 0.0f && !inWater) {
                const float up = in.move.y < -0.3f ? -1.0f : (in.move.y > 0.3f ? 1.0f : 0.0f);
                vel.y = up * m.effortSpeed;
                vel.x = static_cast<float>(wd) * 20.0f;  // stays against it
                mt.stamina = std::max(0.0f, mt.stamina - m.effortCost * dt);
                mt.exerting = true;
                wallDir_ = wd;
                facing = static_cast<float>(wd);
                state_ = PlayerState::WallSlide;
                restoreAirJumps();
            }
            break;
        }
        case MountKind::Swimmer:
            // In the water it swims where it is steered, at its own speed.
            if (inWater) {
                vel.x = approach(vel.x, in.move.x * m.effortSpeed, 900.0f * dt);
                vel.y = approach(vel.y, in.move.y * m.effortSpeed, 900.0f * dt);
            }
            break;
        default: break;
    }
    const bool rest = grounded_ || (m.kind == MountKind::Swimmer && inWater);
    if (rest && !mt.exerting) mt.stamina = std::min(m.stamina, mt.stamina + m.staminaRegen * dt);
}

void Player::handleMountAttacks(GameWorld& w, const PlayerInput& in) {
    const EnemyMount& m = *mount_->def->mount;
    for (size_t i = 0; i < m.attacks.size() && i < EnemyMount::kMaxAttacks; ++i)
        if (in.isPressed(kMountAttackKeys[i])) {
            mountAttack(w, i);
            return;  // one attack per step
        }
}

void Player::mountAttack(GameWorld& w, size_t i) {
    Mount& mt = *mount_;
    const MountAttack& a = mt.def->mount->attacks[i];
    if (mt.cooldown[i] > 0.0f) return;
    if (mt.stamina + 1e-4f < a.stamina) {
        w.playSound("sounds/energy_low.wav", 0.5f);
        w.hint("Endurance insuffisante", 1.2f, w.ownNotice());
        return;
    }
    mt.stamina = std::max(0.0f, mt.stamina - a.stamina);
    mt.cooldown[i] = a.cooldown;
    mt.attackPose = 0.3f;
    if (mt.anim.has("attack")) mt.anim.play("attack", true);
    w.playSound(a.sound, center(), 0.85f, w.fxRng().range(0.94f, 1.06f));
    const uint32_t tag = w.newAttackTag("mount");  // statistics only
    GameWorld::AttackScope scope(w, tag);
    DamageInfo d;
    d.amount = a.damage;
    d.source = center();
    d.knockback = 200.0f;
    d.fromPlayer = true;
    const float mh = mt.def->size.y;
    if (a.kind == "breath") {
        Vec2 dir = aim_;
        if (std::abs(dir.x) < 0.1f && std::abs(dir.y) < 0.1f) dir = {facing, 0.0f};
        if (dir.y > 0.5f && grounded_) dir = {facing, 0.0f};
        const float base = std::atan2(dir.y, dir.x);
        for (int k = 0; k < a.count; ++k) {
            const float off = (static_cast<float>(k) - static_cast<float>(a.count - 1) * 0.5f) * a.spread * 0.017453293f;
            const Vec2 v{std::cos(base + off), std::sin(base + off)};
            Projectile pr;
            pr.pos = pr.prevPos = box.bottomCenter() + Vec2{facing * box.w * 0.5f, -mh * 0.6f};
            pr.vel = v * a.speed;
            pr.radius = 6.0f;
            pr.damage = a.damage;
            pr.type = DamageType::Projectile;
            pr.fromPlayer = true;
            pr.life = a.range / std::max(1.0f, a.speed);
            pr.clip = a.projectile;
            pr.hitEffect = a.effect;
            pr.knockback = 160.0f;
            w.spawnProjectile(pr);
        }
        return;
    }
    Rect hit;
    if (a.kind == "charge") {
        d.type = DamageType::Dash;
        hit = facing > 0 ? Rect{box.x, box.y, box.w + a.range, box.h} : Rect{box.x - a.range, box.y, box.w + a.range, box.h};
        beginDash(w, {facing, 0.0f}, a.speed, a.range / std::max(1.0f, a.speed));
        w.particles().emit("dash_burst", center(), 1.0f, {facing, 0.0f});
    } else if (a.kind == "stomp") {
        d.type = DamageType::GroundPound;
        hit = Rect::fromBottomCenter(feet() + Vec2{0.0f, 4.0f}, {a.range * 2.0f, mh + 8.0f});
        w.particles().emit("pound_impact", feet(), 1.0f);
        w.shakeBy(*this, 0.25f);
    } else {
        d.type = DamageType::Melee;
        hit = Rect::fromCenter(box.bottomCenter() + Vec2{facing * (box.w * 0.5f + a.range * 0.5f), -mh * 0.5f}, {a.range, std::max(14.0f, mh)});
    }
    if (w.damageEnemies(hit, d, this) > 0) {
        w.particles().emit(a.effect, hit.center(), 1.0f);
        w.hitStop(0.045f);
        w.rumble(0.3f, 0.5f, 90);
    }
    w.powerHit("mount", hit, tag);
}

void Player::updateMountAnimation(float dt) {
    if (!mount_) return;
    Mount& mt = *mount_;
    // 2.161.1: its own drawings (swim, fly, climb, run…); before, an absent « move » clip left it standing in « idle ».
    const MountKind kind = mt.def->mount->kind;
    const float speed = std::abs(vel.x);
    const bool moving = speed > 8.0f || (inWater && std::abs(vel.y) > 8.0f);
    const char* ground = speed > cfg_.maxRunSpeed * 0.6f ? "run" : (speed > 8.0f ? "walk" : "idle");
    std::vector<const char*> wanted;  // first one its sheet has
    if (mt.attackPose > 0.0f) wanted.push_back("attack");
    if (mt.hurtFlash > 0.0f) wanted.push_back("hurt");
    if (inWater) {
        wanted.push_back(kind == MountKind::Swimmer ? "swim" : (moving ? "walk" : "idle"));
        if (moving) wanted.push_back("walk");
    } else if (kind == MountKind::Climber && state_ == PlayerState::WallSlide) {
        wanted.push_back("climb");
    } else if (!grounded_) {
        if (kind == MountKind::Flyer) wanted.push_back("fly");
        wanted.push_back(vel.y < 0.0f ? "jump" : "fall");
    }
    wanted.push_back(ground);
    wanted.push_back("idle");
    for (const char* clip : wanted)
        if (mt.anim.has(clip)) {
            if (mt.anim.current() != clip) mt.anim.play(clip);
            break;
        }
    // Still in the water or on a wall: its swim or climb pauses on its current frame.
    mt.anim.speed = ((inWater || state_ == PlayerState::WallSlide) && !moving && mt.anim.current() != "attack" &&
                     mt.anim.current() != "hurt")
                        ? 0.35f
                        : 1.0f;
    mt.anim.update(dt);
}

void Player::renderMount(RenderContext& ctx, Vec2 f) const {
    const Mount& mt = *mount_;
    if (!mt.anim.set() || !mt.anim.set()->texture) return;
    const bool flip = facing < 0.0f;
    const Rect src = mt.anim.sourceRect();
    const Rect dst = mt.anim.destRect(f, flip, mt.def->scale);
    Color tint = mt.def->tint;
    if (invulnTimer_ > 0.0f && state_ != PlayerState::Hurt && static_cast<int>(invulnTimer_ * 14.0f) % 2 == 0) tint.a = 90;
    ctx.r.drawWorldTexture(*mt.anim.set()->texture, &src, dst, tint, BlendMode::Alpha, flip);
    if (mt.hurtFlash > 0.0f)
        ctx.r.drawWorldTexture(*mt.anim.set()->texture, &src, dst, Color{255, 80, 120, static_cast<uint8_t>(std::min(1.0f, mt.hurtFlash * 4.0f) * 200)},
                               BlendMode::Additive, flip);
}

}  // namespace cosmic
