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
#include "game/player/MountFeel.h"
#include "game/player/WaterMounts.h"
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

ParkedMount parkedMount(GameWorld& w, std::shared_ptr<const EnemyDefinition> def, float hp, float stamina, Vec2 feet, float facing) {
    ParkedMount p;
    p.anim.setSet(mountAnimation(w, *def));
    p.anim.play("idle", true);
    p.def = std::move(def);
    p.hp = hp;
    p.stamina = stamina;
    p.feet = feet;
    p.facing = facing < 0.0f ? -1.0f : 1.0f;
    return p;
}

bool Player::mountUp(GameWorld& w, std::shared_ptr<const EnemyDefinition> shared, float hp, float stamina, Vec2 at, float face, bool quiet) {
    const EnemyDefinition& def = *shared;
    if (!def.mount || mount_) return false;
    const Rect before = box;
    const bool seated = w.simulationVersion() >= kFlyerControlSimulation;
    box = Rect::fromBottomCenter(at, mountedSize(def, seated));
    // Off the walls it would overlap where it stands (a creature flush against one); no room: she stays as she was.
    if (w.physics().overlapsSolid(box, moveOptions()) && !fitWiderHitbox(w, Rect::fromBottomCenter(at, cfg_.size))) {
        box = before;
        if (!quiet) w.hint("Pas assez de place pour monter", 1.2f, w.ownNotice());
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
    if (!quiet) {  // display only: a visit that starts in the saddle starts quietly
        w.playSound("sounds/power_unlock.wav", center(), 0.7f);
        w.particles().emit("heal", center(), 1.0f);
    }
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
    if (!outremonde::formeInfo(formes_.current()).mount) return false;  // Outremonde: the Géante rides nothing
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

float Player::mountJumpSpeed() const {
    const EnemyMount& m = *mount_->def->mount;
    return cosmic::mountJumpSpeed(mountFeel(m), m);
}

void Player::stepMountMove(GameWorld& w, const PlayerInput& input, float dt) {
    Mount& mt = *mount_;
    const EnemyMount& m = *mt.def->mount;
    const MountFeel f = mountFeel(m);
    const PlayerInput none;
    const PlayerInput& in = controlEnabled ? input : none;  // a cutscene: it lets go
    const float g = 2.0f * f.height / (f.apex * f.apex);
    const float slow = speedMultiplier * (slowTimer_ > 0.0f ? slowMultiplier_ : 1.0f);
    const bool held = in.isHeld(Action::Jump);
    const float v0 = mountJumpSpeed();
    if (m.kind == MountKind::Flyer && !grounded_ && !inWater) w.stats().mountFlight += dt;  // 2.167: achievements only
    mt.rest += dt;
    mt.beatCooldown = std::max(0.0f, mt.beatCooldown - dt);
    mt.strokeCooldown = std::max(0.0f, mt.strokeCooldown - dt);
    mt.exerting = false;

    auto locomote = [&](float top) {
        const float t = in.move.x * top * slow;
        float a;
        if (grounded_) {
            a = std::abs(t) < 0.01f ? f.brake : (vel.x != 0.0f && signf(t) != signf(vel.x) ? f.turn : (std::abs(t) > std::abs(vel.x) ? f.accel : f.brake));
            if (groundFriction < 0.999f) a *= std::max(0.08f, groundFriction);  // ice
        } else {
            a = std::abs(t) > 0.01f ? f.air : f.airBrake;
            if (wallJumpLockTimer_ > 0.0f) a *= 0.15f;
            if (std::abs(t) > 0.01f && signf(t) == signf(vel.x) && std::abs(vel.x) > std::abs(t)) a = f.airBrake * 0.5f;  // its momentum kept
        }
        vel.x = approach(vel.x, t, a * dt);
        if (std::abs(in.move.x) > 0.1f && wallJumpLockTimer_ <= 0.0f) facing = signf(in.move.x);
    };
    auto fall = [&]() {
        float gg = g;
        if (vel.y > 0.0f)
            gg *= f.fallGravity;
        else if (std::abs(vel.y) < 40.0f && held)
            gg *= 0.6f;
        const float most = in.move.y > 0.5f ? f.maxFall * 1.25f : f.maxFall;
        vel.y = vel.y < most ? std::min(vel.y + gg * dt, most) : approach(vel.y, most, gg * dt);
        if (updraft > 0.0f && vel.y > 70.0f) vel.y = approach(vel.y, 70.0f, 900.0f * dt);  // the wind slows its fall, as hers
        if (jumpCutAvailable_ && !held && vel.y < 0.0f) {
            vel.y *= 0.45f;
            jumpCutAvailable_ = false;
        }
        if (vel.y >= 0.0f) jumpCutAvailable_ = false;
    };
    auto groundJump = [&](float v) {
        if (dropThrough(w, in) || jumpBufferTimer_ <= 0.0f || !(grounded_ || coyoteTimer_ > 0.0f) || !controlEnabled) return false;
        takeOff(w, -v * curseSpeed());
        return true;
    };

    // Simulation 50 (game/player/LavaSuit.h): a creature that floats on lava, on a lava pool (LiquidEntity sets onLava):
    // it rides kLavaFloatSink deep, held to the surface as its waves rise and fall, pushed down their slopes (it surfs);
    // Jump leaps off the surface. Out of the lava it moves as its kind does (below).
    if (m.lava && onLava) {
        const float gap = box.bottom() - (lavaTop + kLavaFloatSink);  // > 0: under where it rides
        const float t = in.move.x * f.speed * slow;
        if (std::abs(t) < 0.01f)
            vel.x -= vel.x * std::min(1.0f, kLavaFloatDrag * dt);  // left alone it drifts, slowing (the waves carry it)
        else
            vel.x = approach(vel.x, t, (vel.x != 0.0f && signf(t) != signf(vel.x) ? f.turn : f.accel) * dt);
        vel.x += lavaSlope * kLavaSurf * dt;  // down the slope of a wave
        const float top = std::max(f.speed, f.gallopSpeed) * 1.5f;
        vel.x = std::clamp(vel.x, -top, top);
        if (std::abs(in.move.x) > 0.1f) facing = signf(in.move.x);
        bool afloat = false;
        if (vel.y < -150.0f && gap < 2.0f) {
            fall();  // its leap off the surface
        } else if (gap > -2.0f) {
            vel.y = std::clamp(-gap * kLavaFloatSpring, -kLavaFloatMaxRise, 240.0f);
            afloat = true;
        } else {
            fall();
        }
        if (afloat && jumpBufferTimer_ > 0.0f && controlEnabled) {
            takeOff(w, -v0 * curseSpeed());
            w.particles().emit("lava_burn", box.bottomCenter(), 0.6f);
        }
        if (afloat && std::abs(vel.x) > f.speed * 0.5f && w.fxRng().chance(dt * 10.0f))
            w.particles().emit("lava_bubbles", {box.center().x - facing * box.w * 0.4f, lavaTop + 2.0f}, 1.0f);
        moveAndCollide(w, dt);
        settleMoveState(w, dt);
        if (afloat && state_ != PlayerState::Jump) state_ = std::abs(vel.x) > 8.0f ? PlayerState::Run : PlayerState::Idle;
        if (mt.rest >= kMountRegenDelay) mt.stamina = std::min(m.stamina, mt.stamina + f.regen * dt);  // at rest as on the ground
        return;
    }

    switch (m.kind) {
        case MountKind::Flyer: {
            if (grounded_ || (coyoteTimer_ > 0.0f && jumpBufferTimer_ > 0.0f)) {
                locomote(f.speed);
                fall();
                if (groundJump(v0)) mt.beatTimer = f.apex + 0.02f;  // its first beat at the top of its jump
                mt.dive = 0.0f;
                break;
            }
            const bool dive = in.move.y > 0.5f;
            const float t = in.move.x * f.glideSpeed * slow;
            if (std::abs(t) > 0.01f) {
                vel.x = approach(vel.x, t, (signf(t) == signf(vel.x) && std::abs(vel.x) > std::abs(t) ? f.airBrake : f.air) * dt);
                facing = signf(in.move.x);
            } else {
                vel.x = approach(vel.x, 0.0f, f.airBrake * dt);
            }
            if (held && !dive) {
                // A wing beat (Up: stronger), only with all it costs (its endurance comes back in the air).
                if (mt.beatTimer <= 0.0f && mt.beatCooldown <= 0.0f && mt.stamina >= f.beatCost) {
                    vel.y = std::max(std::min(vel.y, 0.0f) - f.beat * (in.move.y < -0.3f ? 1.2f : 1.0f), -f.beatMax);
                    mt.stamina = std::max(0.0f, mt.stamina - f.beatCost);
                    mt.beatTimer = f.beatEvery;
                    mt.beatCooldown = 0.16f;
                    mt.rest = 0.0f;
                    jumpCutAvailable_ = false;
                    w.playSound("sounds/glide_open.wav", center(), 0.45f, w.fxRng().range(0.9f, 1.1f));
                }
                mt.beatTimer -= dt;
                mt.exerting = mt.stamina >= f.beatCost;
            } else {
                mt.beatTimer = 0.0f;
            }
            if (dive) {
                vel.y = std::min(vel.y + g * 1.3f * dt, f.dive);
                mt.dive = std::max(mt.dive, vel.y);
            } else {
                if (mt.dive > f.glideFall + 120.0f) {  // out of a dive: its speed turned into momentum and a little height
                    const float gain = (mt.dive - f.glideFall) * f.pullOut;
                    vel.x = facing * std::min(f.pullOutMax, std::abs(vel.x) + gain);
                    vel.y = std::min(vel.y, -gain * 0.35f);
                }
                mt.dive = 0.0f;
                vel.y = std::min(vel.y + g * (vel.y > 0.0f ? f.fallGravity : 1.0f) * dt, f.maxFall);
                if (vel.y > f.glideFall) vel.y = approach(vel.y, f.glideFall, 1400.0f * dt);  // its wings out: a glide
            }
            break;
        }
        case MountKind::Climber: {
            const int wd = wallDirection(w);
            const float push = in.move.x * static_cast<float>(wd);  // > 0: toward that wall
            if (mt.onWall) {
                if (wd == 0) {
                    if (!grounded_ && vel.y < 0.0f) {  // over the top of its wall: it hoists itself onto the ledge
                        const float s = static_cast<float>(mt.wallSide);
                        float need = 0.0f;
                        for (int k = 0; k <= 8; ++k)
                            if (w.physics().overlapsSolid({s > 0.0f ? box.right() : box.x - 2.0f, box.bottom() - k - 1.0f, 2.0f, 1.0f}, moveOptions()))
                                need = static_cast<float>(k) + 4.0f;
                        if (need > 0.0f) {
                            vel.y = -std::sqrt(2.0f * g * need) - 20.0f;
                            vel.x = s * 110.0f;
                            mt.mantle = 0.25f;
                        }
                    }
                    mt.onWall = false;
                } else if ((grounded_ && in.move.y >= -0.3f) || in.move.x * static_cast<float>(wd) < -0.5f) {
                    mt.onWall = false;  // on the ground, or steered away
                }
            } else if (wd != 0 && wallJumpLockTimer_ <= 0.0f && mt.mantle <= 0.0f && push >= -0.1f &&
                       (grounded_ ? in.move.y < -0.3f : (push > 0.1f || in.move.y < -0.3f || vel.y > 0.0f))) {
                mt.onWall = true;  // it grabs the wall it touches (from the ground: with Up)
                mt.wallSide = wd;
                mt.leap = 0.0f;
            }
            if (mt.onWall) {
                const float side = static_cast<float>(mt.wallSide);
                const float up = in.move.y < -0.3f ? -1.0f : (in.move.y > 0.3f ? 1.0f : 0.0f);
                if (mt.leap > 0.0f) {
                    mt.leap -= dt;
                    vel.y = std::min(vel.y + g * dt, f.maxFall);
                } else if (mt.stamina > 0.0f) {
                    vel.y = approach(vel.y, up * f.climb, 3500.0f * dt);
                    mt.stamina = std::max(0.0f, mt.stamina - (up != 0.0f ? f.climbCost : f.grip) * dt);
                    mt.rest = 0.0f;
                    mt.exerting = true;
                } else {
                    vel.y = approach(vel.y, f.slip, 900.0f * dt);  // out of breath: it slides down
                }
                vel.x = side * 20.0f;  // stays against it
                facing = side;
                wallDir_ = mt.wallSide;
                state_ = PlayerState::WallSlide;
                if (jumpBufferTimer_ > 0.0f && controlEnabled) {
                    if (up < 0.0f && mt.stamina >= f.leapCost) {  // Up + Jump: a leap along the wall
                        vel.y = -f.leap * curseSpeed();
                        mt.stamina -= f.leapCost;
                        mt.rest = 0.0f;
                        mt.leap = 0.3f;
                        w.playSound("sounds/jump.wav", center(), 0.6f, w.fxRng().range(0.95f, 1.05f));
                    } else {  // Jump: it kicks off the wall
                        vel = {-side * f.kickX, -f.kickY * curseSpeed()};
                        facing = -side;
                        wallJumpLockTimer_ = cfg_.wallJumpLock;
                        mt.onWall = false;
                        jumpCutAvailable_ = true;
                        state_ = PlayerState::Jump;
                        w.playSound("sounds/wall_jump.wav", center(), 0.75f);
                        w.particles().emit("wall_kick_puff", {side > 0.0f ? box.right() : box.x, box.center().y}, 1.0f, {-side, 0.0f});
                    }
                    jumpBufferTimer_ = 0.0f;
                }
                break;
            }
            if (state_ == PlayerState::WallSlide) state_ = PlayerState::Fall;
            wallDir_ = 0;
            mt.mantle = std::max(0.0f, mt.mantle - dt);
            locomote(f.speed);
            fall();
            groundJump(v0);
            break;
        }
        case MountKind::Swimmer: {
            if (!inWater) {
                if (mt.wasInWater && vel.y < -60.0f) jumpCutAvailable_ = false;  // out of the water at speed: a leap, all of it
                mt.wasInWater = false;
                locomote(f.speed);
                fall();
                groundJump(v0);
                break;
            }
            mt.wasInWater = true;
            const float sub = std::clamp((box.bottom() - waterTop) / std::max(1.0f, box.h), 0.0f, 1.0f);  // its share under water
            float dx = in.move.x, dy = in.move.y;
            const float len = std::sqrt(dx * dx + dy * dy);
            if (len > 1.0f) dx /= len, dy /= len;
            const bool moving = len > 0.15f;
            const bool v53 = w.simulationVersion() >= kStrongCurrentsSimulation;
            // Simulation 53 (WaterMounts.h): a surfer at the surface rides it, follows its waves and surfs down their slopes.
            const bool surfing = v53 && m.surf && sub < 0.85f && dy < 0.5f && mt.stroke <= 0.0f && vel.y > -150.0f;
            if (surfing) {
                const float gap = box.bottom() - (waterTop + box.h * kWaterSurfSink);  // > 0: under where it rides
                const float t = dx * f.swim * slow;
                vel.x = approach(vel.x, t, (std::abs(t) < 0.01f ? f.drag * 0.4f : f.swimAccel) * dt);
                vel.x += waterSlope * kWaterSurf * dt;  // down the slope of a wave
                const float top = f.swim * kWaterSurfTop;
                vel.x = std::clamp(vel.x, -top, top);
                if (std::abs(dx) > 0.1f) facing = signf(dx);
                vel.y = std::clamp(-gap * kWaterSurfSpring, -kWaterSurfMaxRise, 240.0f);
                if (std::abs(vel.x) > f.swim * 0.5f && w.fxRng().chance(dt * 10.0f))
                    w.particles().emit("swim_bubbles", {box.center().x - facing * box.w * 0.4f, waterTop + 2.0f}, 0.6f);
            } else if (mt.stroke > 0.0f) {
                vel.x = approach(vel.x, 0.0f, f.drag * 0.3f * dt);
                vel.y = approach(vel.y, 0.0f, f.drag * 0.3f * dt);
            } else if (moving) {
                const float down = v53 && m.dive && dy > 0.0f ? kDiveDown : 1.0f;  // a diver goes down faster
                vel.x = approach(vel.x, dx * f.swim * slow, f.swimAccel * dt);
                vel.y = approach(vel.y, dy * f.swim * slow * down, f.swimAccel * dt);
                if (std::abs(dx) > 0.1f) facing = signf(dx);
            } else if (v53 && m.dive && sub >= 0.99f) {  // a diver left alone under the water keeps its depth
                vel.x = approach(vel.x, 0.0f, f.drag * dt);
                vel.y = approach(vel.y, 0.0f, f.drag * dt);
            } else {  // left alone, it floats up to the surface, 60 % under
                vel.x = approach(vel.x, 0.0f, f.drag * dt);
                vel.y = approach(vel.y, std::max(-(sub - 0.6f) * f.buoyancy * 1.6f, -f.buoyancy), f.drag * dt);
            }
            if (!surfing && sub < 0.6f && vel.y < 0.0f && mt.stroke <= 0.0f) vel.y = approach(vel.y, 0.0f, 1800.0f * dt);  // the surface holds it
            mt.stroke = std::max(0.0f, mt.stroke - dt);
            if (jumpBufferTimer_ > 0.0f && controlEnabled && mt.strokeCooldown <= 0.0f && mt.stamina >= f.strokeCost) {
                const float ax = moving ? dx : facing, ay = moving ? dy : 0.0f;  // a tail stroke where it is steered
                const float l = std::max(0.001f, std::sqrt(ax * ax + ay * ay));
                vel = {ax / l * f.stroke, ay / l * f.stroke};
                mt.stamina -= f.strokeCost;
                mt.strokeCooldown = 0.45f;
                mt.stroke = 0.35f;
                mt.rest = 0.0f;
                jumpBufferTimer_ = 0.0f;
                w.playSound("sounds/dash.wav", center(), 0.5f, w.fxRng().range(0.85f, 0.95f));
                w.particles().emit("swim_bubbles", center(), 1.0f);
            }
            mt.exerting = mt.stroke > 0.0f;
            break;
        }
        default: {  // runner
            const bool gallop = mt.gallop >= f.gallopDelay;
            const bool same = std::abs(in.move.x) > 0.5f && vel.x != 0.0f && signf(in.move.x) == signf(vel.x);
            if (gallop && grounded_ && same && std::abs(vel.x) >= f.speed) {
                vel.x = approach(vel.x, signf(vel.x) * f.gallopSpeed * slow, f.gallopAccel * dt);
                facing = signf(in.move.x);
            } else {
                locomote(gallop ? f.gallopSpeed : f.speed);
            }
            if (grounded_) {
                if (same && std::abs(vel.x) >= f.speed * 0.9f)
                    mt.gallop += dt;
                else if (!same || std::abs(vel.x) < f.speed * 0.8f)
                    mt.gallop = 0.0f;
            }
            fall();
            groundJump(gallop ? v0 * std::sqrt(f.bound) : v0);  // galloping: its bound
            break;
        }
    }

    const float vx = vel.x;
    moveAndCollide(w, dt);
    if (m.kind == MountKind::Runner && vx != 0.0f && vel.x == 0.0f) mt.gallop = 0.0f;  // into a wall
    settleMoveState(w, dt);
    // Its endurance back after a rest: on the ground (in the water for a swimmer), and a flyer gliding in the air too.
    if (mt.rest >= kMountRegenDelay) {
        const float pace = grounded_ || (m.kind == MountKind::Swimmer && inWater) ? 1.0f : (m.kind == MountKind::Flyer && !inWater ? kMountAirRegen : 0.0f);
        mt.stamina = std::min(m.stamina, mt.stamina + f.regen * pace * dt);
    }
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
            pr.fire = a.fire;  // simulation 52: it melts the melting crystals it hits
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

float Player::currentShare() const {
    if (!mount_ || !mount_->def->mount) return 1.0f;
    const EnemyMount& m = *mount_->def->mount;
    return m.surf && mount_->stroke > 0.0f ? 0.0f : m.current;  // its tail stroke goes through it
}

bool Player::ridesLava() const { return mount_ && mount_->def->mount && mount_->def->mount->lava; }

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
    if (onLava && mt.def->mount->lava && vel.y > -150.0f) {  // simulation 50: afloat on lava
        wanted.push_back(speed > 8.0f ? "surf" : "float");
    } else if (inWater) {
        if (mt.def->mount->dive && vel.y > 60.0f) wanted.push_back("dive");  // 2.241: a diver going down, nose first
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
