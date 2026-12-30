#include "game/player/Player.h"

#include <cmath>

#include "game/enemies/EnemyDefinition.h"
#include "game/gameplay/GameWorld.h"

namespace cosmic {

const char* playerStateName(PlayerState s) {
    switch (s) {
        case PlayerState::Idle: return "Idle";
        case PlayerState::Run: return "Run";
        case PlayerState::Jump: return "Jump";
        case PlayerState::Fall: return "Fall";
        case PlayerState::WallSlide: return "WallSlide";
        case PlayerState::Climb: return "Climb";
        case PlayerState::Slide: return "Slide";
        case PlayerState::Dash: return "Dash";
        case PlayerState::Swim: return "Swim";
        case PlayerState::Hurt: return "Hurt";
        case PlayerState::Dead: return "Dead";
        case PlayerState::Respawn: return "Respawn";
        case PlayerState::Victory: return "Victory";
        case PlayerState::Hidden: return "Hidden";
        case PlayerState::Crouch: return "Crouch";
    }
    return "?";
}

void Player::configure(const PlayerConfig& cfg, AnimationSetPtr animSet) {
    cfg_ = cfg;
    baseCfg_ = cfg;
    baseAnim_ = animSet;
    formeSheets_[0] = animSet;
    formes_ = {};
    anim.setSet(std::move(animSet));
    bonusHealth = 0;
    health = maxHealth();
    energy = cfg_.maxEnergy;
    airJumpsLeft_ = airJumpCount();
}

void Player::spawn(GameWorld& w, Vec2 feet, bool faceLeft, bool materialize) {
    world_ = &w;
    if (formes_.forme != 0) {  // Outremonde: she comes back as herself (a checkpoint has room for Nova)
        formes_.forme = 0;
        cfg_ = baseCfg_;
        if (formeSheets_[0] && anim.set() != formeSheets_[0]) anim.setSet(formeSheets_[0]);
        w.emit("nova", "forme");  // the scene keeps it (the save's current form)
    }
    formes_.wheel = formes_.inEarth = formes_.earthMark = false;
    leaveRail();
    box = Rect::fromBottomCenter(feet, cfg_.size);
    prevBox = box;
    vel = {};
    facing = faceLeft ? -1.0f : 1.0f;
    health = maxHealth();
    energy = cfg_.maxEnergy;
    lavaReserve_ = kLavaReserve;  // simulation 50: the suit full again
    geyserGrace = 0.0f;
    airJumpsLeft_ = airJumpCount();
    grounded_ = wasGrounded_ = false;
    invulnTimer_ = blowGuardTimer_ = hurtTimer_ = attackTimer_ = castTimer_ = 0.0f;
    curseTimer_ = 0.0f;  // 2.57: a curse never outlives a death
    stunTimer_ = 0.0f;   // 2.236: nor a paralysis
    poisonTimer_ = poisonClock_ = burnTimer_ = burnClock_ = vialCarry_ = 0.0f;  // simulation 56: nor a poison, nor a burn
    returnStolenPower();  // 2.109: nor a stolen power
    mount_.reset();       // 2.155: nor the creature she rode (it ran away)
    gdir_ = 1.0f;         // 2.181: nor an upside-down gravity, nor a planet's pull
    flipMark_ = orbitMark_ = orbiting_ = false;
    pipeHold_ = 0.0f;  // 2.186: nor a pipe
    afterimages_.clear();
    shield_ = false;
    for (auto& p : powers_) p->cancel(*this, w);
    state_ = PlayerState::Idle;
    if (materialize) startRespawnAnimation();
    anim.play(materialize ? "respawn" : "idle", true);
}

void Player::setHidden(bool hidden) {
    if (hidden) {
        state_ = PlayerState::Hidden;
        vel = {};
    } else if (state_ == PlayerState::Hidden) {
        state_ = PlayerState::Idle;
    }
}

void Player::holdInPipe(Vec2 feet, float clipY, bool hideBelow) {
    leaveRail();
    if (crouchBox_ || state_ == PlayerState::Slide) setHitbox(cfg_.size);  // standing up in it (no solid in a pipe)
    crouchBox_ = false;
    if (state_ == PlayerState::Crouch || state_ == PlayerState::Slide) state_ = PlayerState::Idle;
    box = Rect::fromBottomCenter(feet, box.size());
    vel = {};
    grounded_ = false;
    pipeHold_ = 1.5f / 120.0f;  // until her own step has run (the entities step before the players)
    pipeClipY_ = clipY;
    pipeHideBelow_ = hideBelow;
    vortexTurn_ = 0.0f;
    vortexScale_ = 1.0f;
}

void Player::holdInVortex(Vec2 feet, float turnDeg, float scale) {
    holdInPipe(feet, 1e9f, true);  // nothing of her cut
    vortexTurn_ = turnDeg;
    vortexScale_ = std::clamp(scale, 0.0f, 1.0f);
}

void Player::startRespawnAnimation() {
    state_ = PlayerState::Respawn;
    respawnTimer_ = 0.75f;
    vel = {};
    anim.play("respawn", true);
}

void Player::startVictory() {
    state_ = PlayerState::Victory;
    vel.x = 0.0f;
    anim.play("victory", true);
}

void Player::forceAnimation(const std::string& clip, float seconds) {
    forcedAnim_ = clip;
    forcedAnimTimer_ = seconds;
    anim.play(clip, true);
}

bool Player::invulnerable() const {
    return invulnTimer_ > 0.0f || state_ == PlayerState::Respawn || state_ == PlayerState::Victory ||
           state_ == PlayerState::Dead || state_ == PlayerState::Hidden || phasedTimer_ > 0.0f || pipeHold_ > 0.0f;
}

Player::Motion Player::motion() const {
    Motion m;
    m.state = state_;
    m.grounded = grounded_;
    m.jumpCut = jumpCutAvailable_;
    m.crouchBox = crouchBox_;
    m.groundId = groundId_;
    m.airJumpsLeft = airJumpsLeft_;
    m.extraAirJumps = extraAirJumps_;
    m.wallDir = wallDir_;
    m.coyote = coyoteTimer_;
    m.jumpBuffer = jumpBufferTimer_;
    m.wallJumpLock = wallJumpLockTimer_;
    m.slideTimer = slideTimer_;
    m.dropThrough = dropThroughTimer_;
    m.attackTimer = attackTimer_;
    m.attackCooldown = attackCooldown_;
    m.invuln = invulnTimer_;
    m.hurtTimer = hurtTimer_;
    m.phased = phasedTimer_;
    m.slowTimer = slowTimer_;
    m.slowMultiplier = slowMultiplier_;
    m.stunTimer = stunTimer_;
    m.poisonTimer = poisonTimer_;
    m.burnTimer = burnTimer_;
    m.curseTimer = curseTimer_;
    m.curseRatio = curseRatio_;
    m.energyRegenTimer = energyRegenTimer_;
    m.dashDir = dashDir_;
    m.dashSpeed = dashSpeed_;
    m.dashTimer = dashTimer_;
    return m;
}

bool Player::spendEnergy(float amount) {
    if (energy + 0.001f < amount) return false;
    energy -= amount;
    energyRegenTimer_ = cfg_.energyRegenDelay;
    return true;
}

Vec2 Player::crouchSize() const { return {cfg_.size.x, std::max(8.0f, std::round(cfg_.size.y * 0.58f))}; }

Rect Player::sizedBox(Vec2 size) const {
    if (gdir_ < 0.0f) return Rect{box.center().x - size.x * 0.5f, box.y, size.x, size.y};  // her feet on the ceiling
    return Rect::fromBottomCenter(box.bottomCenter(), size);
}

void Player::setHitbox(Vec2 size) { box = sizedBox(size); }

void Player::standUpFromSlide(const GameWorld& w) {
    const Rect before = box;
    setHitbox(cfg_.size);
    if (w.simulationVersion() < kSlideInWallsSimulation || box.h <= before.h) return;
    // Taller: the moves only stop a ceiling above the box, never one it already overlaps. Under a
    // ceiling too low, the slide's box is kept (the crouch's rule: standing up once there is room).
    if (w.physics().overlapsSolid(box, moveOptions())) {
        box = before;
        crouchBox_ = true;
    }
}

bool Player::fitWiderHitbox(const GameWorld& w, const Rect& before) {
    const MoveOptions o = moveOptions();
    if (!w.physics().overlapsSolid(box, o)) return true;
    // It grew by `grow` on each side: off the wall on one side by that much (never further).
    const float grow = std::max(0.0f, (box.w - before.w) * 0.5f) + 0.01f;
    for (float dx : {grow, -grow}) {
        const Rect moved = box.translated({dx, 0.0f});
        if (!w.physics().overlapsSolid(moved, o)) {
            box = moved;
            return true;
        }
    }
    return false;
}

MoveOptions Player::moveOptions() const {
    MoveOptions o;
    o.dropThrough = dropThroughTimer_ > 0.0f;
    if (shield_) o.ignoreTags |= ColliderTag::ShieldPass;
    if (formes_.forme != 0) {  // Outremonde: what her form passes through
        if (formes_.current() == outremonde::Forme::Mini) o.ignoreTags |= ColliderTag::MiniPass, o.light = !mount_;  // a creature under her is too heavy for a wire
        if (formes_.current() == outremonde::Forme::Foreuse) o.ignoreTags |= ColliderTag::Soft;
        if (formes_.current() == outremonde::Forme::Ombre) o.ignoreTags |= ColliderTag::ShadowPass | ColliderTag::ShieldPass;  // grates, plasma curtains
    }
    return o;
}

int Player::wallDirection(const GameWorld& w) const {
    MoveOptions o = moveOptions();
    o.ignoreTags |= ColliderTag::Teammate;  // 2.62: an ally is never a wall to slide or jump off
    o.ignoreTags |= ColliderTag::NoGrip;    // 2.183: nor a wall without grip
    Rect r = box.translated({1.5f, 0.0f});
    r.y += 2;
    r.h -= 6;
    if (w.physics().overlapsSolid(r, o)) return 1;
    Rect l = box.translated({-1.5f, 0.0f});
    l.y += 2;
    l.h -= 6;
    if (w.physics().overlapsSolid(l, o)) return -1;
    return 0;
}

void Player::launch(const GameWorld& w, Vec2 velocity, bool resetJumps) {
    vel = velocity;
    jumpCutAvailable_ = false;
    grounded_ = false;
    coyoteTimer_ = 0.0f;
    if (resetJumps) restoreAirJumps();
    if (state_ == PlayerState::Slide || state_ == PlayerState::Climb || state_ == PlayerState::WallSlide) {
        standUpFromSlide(w);
        state_ = PlayerState::Jump;
    }
}

void Player::teleportTo(Vec2 feetPos) {
    leaveRail();  // Outremonde: the gutter that carried the Boule stays where it is
    box = Rect::fromBottomCenter(feetPos, box.size());
    prevBox = box;
    vel.y = std::min(vel.y, 0.0f);
}

void Player::beginDash(const GameWorld& w, Vec2 dir, float speed, float duration) {
    if (state_ == PlayerState::Slide || state_ == PlayerState::Climb) standUpFromSlide(w);
    state_ = PlayerState::Dash;
    dashDir_ = ownFrame(dir.normalized());  // 2.181: aimed on the screen, moved in her frame
    dashSpeed_ = speed;
    dashTimer_ = duration;
    vel = dashDir_ * speed;
    afterimageTimer_ = 0.0f;
}

void Player::endDash() {
    if (state_ != PlayerState::Dash) return;
    state_ = grounded_ ? PlayerState::Idle : PlayerState::Fall;
    // Keep some momentum but never the full dash speed.
    vel.x = dashDir_.x * std::min(dashSpeed_ * 0.45f, cfg_.maxRunSpeed);
    vel.y = dashDir_.y < -0.1f ? dashDir_.y * dashSpeed_ * 0.35f : std::max(0.0f, vel.y * 0.3f);
}

// ===================================================================== update

void Player::heldStep(float dt) {
    // 2.92 (simulation 19, GameWorld::startHeld): what Player::fixedUpdate does for her while she
    // materialises, and nothing more once she has appeared (no gravity, no timer, no power).
    prevBox = box;
    heldStill_ = true;
    if (forcedAnimTimer_ > 0) {  // display only (a cinematic's « playerAnim »)
        forcedAnimTimer_ -= dt;
        if (forcedAnimTimer_ <= 0) forcedAnim_.clear();
    }
    if (state_ == PlayerState::Respawn) {
        respawnTimer_ -= dt;
        if (respawnTimer_ <= 0.0f) state_ = PlayerState::Idle;
    }
}

void Player::fixedUpdate(GameWorld& w, const PlayerInput& inRaw, float dt) {
    world_ = &w;
    prevBox = box;
    heldStill_ = false;
    PlayerInput in = inRaw;
    if (!controlEnabled) {
        in = PlayerInput{};
        in.move.x = cinematicWalk_ > 0 ? 1.0f : (cinematicWalk_ < 0 ? -1.0f : 0.0f);
    }
    if (stunTimer_ > 0.0f) in = PlayerInput{};  // 2.236: paralysed (DamageInfo::stun), her inputs wait
    if (formes_.any() || formes_.forme != 0) stepFormes(w, in, dt);  // Outremonde only: never a level of the campaign
    moveX = in.move.x;

    // Timers
    auto tick = [dt](float& t) { t = std::max(0.0f, t - dt); };
    tick(invulnTimer_);
    tick(blowGuardTimer_);
    tick(coyoteTimer_);
    tick(jumpBufferTimer_);
    tick(wallJumpLockTimer_);
    tick(attackCooldown_);
    tick(castTimer_);
    tick(interactTimer_);
    tick(landTimer_);
    tick(doubleJumpAnimTimer_);
    tick(dropThroughTimer_);
    tick(phasedTimer_);
    tick(hurtFlash_);
    tick(slowTimer_);
    tick(stunTimer_);
    tick(curseTimer_);
    stepAfflictions(w, dt);  // simulation 56: a poison, a burn (nothing to do without one)
    if (mount_) {  // 2.155
        for (float& c : mount_->cooldown) tick(c);
        tick(mount_->attackPose);
        tick(mount_->hurtFlash);
    }
    geyserGrace = std::max(0.0f, geyserGrace - dt);  // simulation 50: a lava geyser burnt her mount
    // Simulation 50: the lava suit's reserve, spent in the lava (empty: the lava burns her), filled again out of it.
    if (lavaSuit && alive() && !respawning()) {
        if (inLava) {
            lavaReserve_ = std::max(0.0f, lavaReserve_ - dt);
            if (lavaReserve_ <= 0.0f) {
                w.particles().emit("lava_burn", center(), 1.0f);
                kill(w);
                return;
            }
        } else {
            lavaReserve_ = std::min(kLavaReserve, lavaReserve_ + kLavaRefill * dt);
        }
    }
    if (stolenTimer_ > 0.0f) {  // 2.109: a stolen power comes back with its time
        stolenTimer_ = std::max(0.0f, stolenTimer_ - dt);
        if (stolenTimer_ <= 0.0f) returnStolenPower();
    }
    if (forcedAnimTimer_ > 0) {
        forcedAnimTimer_ -= dt;
        if (forcedAnimTimer_ <= 0) forcedAnim_.clear();
    }
    // The dash afterimages (display only, never read by the simulation) fade with the game's own
    // time: a world stepped without being drawn (a raid's other group, a catch-up, a fast-forward)
    // or a player whose display is never updated keeps none of them.
    for (auto& a : afterimages_) a.life -= dt;
    while (!afterimages_.empty() && afterimages_.front().life <= 0.0f) afterimages_.pop_front();

    // 2.181 (simulation 31): out of a planet's field (back to the world's frame), then the gravity's way this
    // step; turned over, she keeps her speed in the world and leaves the ground she had.
    const bool pulled = orbitMark_ && !mount_ && state_ != PlayerState::Victory;
    orbitMark_ = false;
    orbitDist_ = 0.0f;
    if (orbiting_ && !pulled) leaveOrbit();
    const float gdir = flipMark_ && !mount_ && !pulled ? -1.0f : 1.0f;
    flipMark_ = false;
    if (gdir != gdir_) {
        gdir_ = gdir;
        vel.y = -vel.y;
        grounded_ = false;
        coyoteTimer_ = 0.0f;
    }

    downHeld_ = in.move.y > 0.5f;
    if (state_ == PlayerState::Hidden) return;
    if (pipeHold_ > 0.0f) {  // 2.186: in a pipe, moved by it
        pipeHold_ -= dt;
        return;
    }
    // Out of a crouch some other way (hurt, dash, launched, dead...): standing size again
    // as soon as there is room for it.
    if (crouchBox_ && state_ != PlayerState::Crouch) {
        Rect stand = sizedBox(cfg_.size);
        if (!w.physics().overlapsSolid(stand, moveOptions())) {
            setHitbox(cfg_.size);
            crouchBox_ = false;
        }
    }
    if (state_ == PlayerState::Dead) {
        deathTimer_ -= dt;
        vel.x = approach(vel.x, 0.0f, 600.0f * dt);
        if (deathTimer_ <= 0.0f) w.onPlayerDeathAnimationDone();
        return;
    }
    if (state_ == PlayerState::Respawn) {
        respawnTimer_ -= dt;
        if (respawnTimer_ <= 0.0f) state_ = PlayerState::Idle;
        return;
    }

    // Energy regeneration
    if (energyRegenTimer_ > 0)
        energyRegenTimer_ -= dt;
    else
        energy = std::min(cfg_.maxEnergy, energy + cfg_.energyRegen * dt);

    // Aim direction: stick / keys, defaults to facing.
    if (std::abs(in.move.x) > 0.3f || std::abs(in.move.y) > 0.3f) {
        Vec2 a{std::abs(in.move.x) > 0.3f ? signf(in.move.x) : 0.0f, std::abs(in.move.y) > 0.5f ? signf(in.move.y) : 0.0f};
        aim_ = a.normalized();
    } else {
        aim_ = {facing, 0.0f};
    }

    for (auto& p : powers_) {
        GameWorld::AttackScope tag(w, p->attackTag());  // 2.54 (statistics): what it hits is credited to its last use
        p->fixedUpdate(*this, w, dt);
    }

    if (pulled) {
        stepOrbit(w, in, dt);
        return;
    }
    if (gdir_ < 0.0f) in.move.y = -in.move.y;  // 2.181: « down » is toward her feet (aim_ above stays the screen's)

    if (state_ == PlayerState::Victory) {
        vel.x = approach(vel.x, cinematicWalk_, 900.0f * dt);
        vel.y = std::min(vel.y + cfg_.gravity() * cfg_.fallGravityMultiplier * dt, cfg_.maxFallSpeed);
        moveAndCollide(w, dt);
        return;
    }

    if (state_ == PlayerState::Hurt) {
        hurtTimer_ -= dt;
        vel.y = std::min(vel.y + cfg_.gravity() * dt, cfg_.maxFallSpeed);
        vel.x = approach(vel.x, 0.0f, 500.0f * dt);
        moveAndCollide(w, dt);
        if (hurtTimer_ <= 0.0f) state_ = grounded_ ? PlayerState::Idle : PlayerState::Fall;
        return;
    }

    if (formes_.inEarth) {  // Outremonde: the Foreuse carried by soft earth
        stepDig(w, in, dt);
        return;
    }

    if (in.isPressed(Action::Jump)) jumpBufferTimer_ = mount_ && w.simulationVersion() >= kMountFeelSimulation ? kMountJumpBuffer : cfg_.jumpBuffer;

    if (controlEnabled && !mount_) handlePowers(w, in, dt);  // 2.155: her powers rest while she rides (and in a form of the Outremonde)

    if (state_ == PlayerState::Dash) {
        dashTimer_ -= dt;
        vel = dashDir_ * dashSpeed_ * speedMultiplier;
        afterimageTimer_ -= dt;
        if (afterimageTimer_ <= 0.0f) {
            afterimageTimer_ = 0.035f;
            if (afterimages_.size() >= kMaxAfterimages) afterimages_.pop_front();
            afterimages_.push_back({box.bottomCenter(), anim.sourceRect(), facing < 0, kAfterimageLife});
        }
        moveAndCollide(w, dt);
        if (dashTimer_ <= 0.0f) endDash();
        // A buffered jump during a ground dash becomes a long jump.
        if (state_ == PlayerState::Dash && grounded_ && jumpBufferTimer_ > 0 && std::abs(dashDir_.y) < 0.1f) {
            endDash();
            tryJump(w, in);
        }
        return;
    }

    // Ground pound / grapple drive the movement themselves.
    if (Power* mp = movementPower()) {
        GameWorld::AttackScope tag(w, mp->attackTag());  // 2.54 (statistics)
        mp->movePlayer(*this, w, in, dt);
        return;
    }

    if (controlEnabled) {
        if (mount_)
            handleMountAttacks(w, in);
        else
            handleAttack(w, in, dt);
        handleInteract(w, in);
    }

    if (rolling()) {  // Outremonde: the Boule has its own way of moving (no ladder, no slide, no wall to hold)
        stepRoll(w, in, dt);
        return;
    }
    if (inWater && !mount_ && formes_.current() == outremonde::Forme::Poisson && state_ != PlayerState::Climb) {
        stepFish(w, in, dt);
        return;
    }
    if (!inWater && !mount_ && formes_.current() == outremonde::Forme::Ressort && state_ != PlayerState::Climb && state_ != PlayerState::Slide) {
        stepSpring(w, in, dt);
        return;
    }
    if (!inWater && !mount_ && formes_.current() == outremonde::Forme::Helico && state_ != PlayerState::Climb && state_ != PlayerState::Slide) {
        stepRotor(w, in, dt);
        return;
    }
    if (state_ == PlayerState::Climb) {
        stepClimb(w, in, dt);
        return;
    }
    if (state_ == PlayerState::Slide) {
        stepSlide(w, in, dt);
        return;
    }
    stepMovement(w, in, dt);
}

void Player::stepMovement(GameWorld& w, const PlayerInput& in, float dt) {
    float mx = in.move.x;
    // Enter climbing
    if (onLadder && controlEnabled && !mount_ && (in.move.y < -0.5f || (in.move.y > 0.5f && !grounded_)) &&
        attackTimer_ <= 0.0f) {
        state_ = PlayerState::Climb;
        vel = {};
        box.x = std::clamp(box.x, ladderRect.x - box.w * 0.25f, ladderRect.right() - box.w * 0.75f);
        restoreAirJumps();
        return;
    }
    // Enter slide (down while running on the ground)
    if (grounded_ && controlEnabled && !mount_ && in.isPressed(Action::MoveDown) && std::abs(vel.x) > cfg_.maxRunSpeed * 0.55f &&
        !inWater) {
        const Collider* ground = w.physics().groundBelow(box, moveOptions());
        bool onOneWay = ground && ground->kind == ColliderKind::OneWay;
        if (!onOneWay) {
            const Rect before = box;
            setHitbox(cfg_.slideSize);
            if (w.simulationVersion() < kSlideInWallsSimulation || fitWiderHitbox(w, before)) {
                state_ = PlayerState::Slide;
                slideTimer_ = cfg_.slideDuration;
                facing = signf(vel.x);
                vel.x = facing * cfg_.slideSpeed;
                w.playSound("sounds/slide.wav", box.center(), 0.7f);
                w.particles().emit("dust_run", box.bottomCenter(), 1.0f, {-facing, -0.3f});
                return;
            }
            box = before;  // simulation 20: no room for the slide (a gap narrower than its box)
        }
    }

    // Crouch: Down alone on the ground, even standing still (Down while running is a slide,
    // a diagonal keeps walking): a smaller hitbox lets attacks pass overhead. The player
    // stays in place; Jump, an attack or a direction stands up (Down + Jump still drops
    // through a one-way platform).
    {
        bool down = in.move.y > 0.5f && std::abs(mx) < 0.35f;
        bool canCrouch = grounded_ && controlEnabled && !mount_ && down && !inWater && !onLadder && attackTimer_ <= 0.0f && jumpBufferTimer_ <= 0.0f;
        if (state_ == PlayerState::Crouch) {
            bool stay = canCrouch;
            if (!stay) {
                Rect stand = sizedBox(cfg_.size);
                if (!w.physics().overlapsSolid(stand, moveOptions())) {
                    setHitbox(cfg_.size);
                    crouchBox_ = false;
                    state_ = PlayerState::Idle;
                } else if (grounded_) {
                    stay = true;  // no room to stand up (low ceiling)
                    jumpBufferTimer_ = 0.0f;
                }
            }
            if (stay) {
                vel.x = approach(vel.x, 0.0f, cfg_.groundDeceleration * dt);
                vel.y = std::min(vel.y + cfg_.gravity() * dt, cfg_.maxFallSpeed);
                moveAndCollide(w, dt);
                return;
            }
        } else if (canCrouch && std::abs(vel.x) <= cfg_.maxRunSpeed * 0.55f) {
            state_ = PlayerState::Crouch;
            const Rect before = box;
            setHitbox(crouchSize());
            // kSlideInWallsSimulation: from the slide's lower box (kept under a low ceiling), never
            // a taller crouch inside that ceiling.
            if (w.simulationVersion() >= kSlideInWallsSimulation && box.h > before.h && w.physics().overlapsSolid(box, moveOptions()))
                box = before;
            crouchBox_ = true;
            vel.x = approach(vel.x, 0.0f, cfg_.groundDeceleration * dt);
            moveAndCollide(w, dt);
            return;
        }
    }

    // 2.168 (simulation 26): a creature moves its own way (PlayerMount.cpp); out of its element in the water, it swims as
    // she does (below).
    if (mount_ && w.simulationVersion() >= kMountFeelSimulation) {
        if (!inWater || mount_->def->mount->kind == MountKind::Swimmer) {
            stepMountMove(w, in, dt);
            return;
        }
        mount_->onWall = false;
    }

    // Horizontal
    float maxSpeed = cfg_.maxRunSpeed;
    if (gliding() && glideAirSpeed > 0.0f) maxSpeed = glideAirSpeed;
    const bool swimmer = mount_ && mount_->def->mount->kind == MountKind::Swimmer;
    if (mount_) maxSpeed *= mount_->def->mount->speed;  // 2.155
    float target = mx * maxSpeed;
    if (std::abs(mx) > 0.05f && std::abs(mx) < 0.6f) target = signf(mx) * std::max(cfg_.walkSpeed * std::abs(mx) / 0.6f, 20.0f);
    if (attackTimer_ > 0.0f && grounded_) target *= 0.35f;
    target *= speedMultiplier;
    if (slowTimer_ > 0.0f) target *= slowMultiplier_;
    if (inWater && !swimmer) target *= 0.7f;
    float accel;
    if (grounded_) {
        if (std::abs(target) < 0.01f)
            accel = cfg_.groundDeceleration;
        else if (vel.x != 0.0f && signf(target) != signf(vel.x))
            accel = cfg_.turnAcceleration;
        else
            accel = std::abs(target) > std::abs(vel.x) ? cfg_.groundAcceleration : cfg_.groundDeceleration;
        // Slippery ground (ice): less grip to start, turn and stop.
        if (groundFriction < 0.999f) accel *= std::max(0.08f, groundFriction);
    } else {
        accel = (std::abs(target) > 0.01f ? cfg_.airAcceleration : cfg_.airDeceleration) * cfg_.airControl;
        if (wallJumpLockTimer_ > 0.0f) accel *= 0.15f;
    }
    vel.x = approach(vel.x, target, accel * dt);
    if (std::abs(mx) > 0.1f && attackTimer_ <= 0.0f && wallJumpLockTimer_ <= 0.0f) facing = signf(mx);

    // Gravity
    float g = cfg_.gravity();
    if (vel.y > 0.0f)
        g *= cfg_.fallGravityMultiplier;
    else if (std::abs(vel.y) < cfg_.apexThreshold && in.isHeld(Action::Jump))
        g *= cfg_.apexGravityMultiplier;
    float maxFall = (in.move.y > 0.5f && controlEnabled) ? cfg_.fastFallSpeed : cfg_.maxFallSpeed;
    if (inWater) {
        g *= cfg_.waterGravityMultiplier;
        maxFall = 70.0f;
        if (in.isHeld(Action::Jump) || in.move.y < -0.5f) vel.y = approach(vel.y, -cfg_.swimSpeed * 0.8f, 600.0f * dt);
    }
    vel.y = std::min(vel.y + g * dt, maxFall);
    // Glide: the fall is capped; an updraft lifts a gliding player, and only slows a falling one.
    if (gliding() && vel.y > glideFallSpeed) vel.y = approach(vel.y, glideFallSpeed, 1500.0f * dt);
    if (updraft > 0.0f && !inWater) {
        if (gliding())
            vel.y = approach(vel.y - g * dt, -updraft, 1100.0f * dt);  // the wind cancels gravity
        else if (vel.y > 70.0f)
            vel.y = approach(vel.y, 70.0f, 900.0f * dt);
    }

    // Variable jump height
    if (jumpCutAvailable_ && !in.isHeld(Action::Jump) && vel.y < 0.0f) {
        vel.y *= cfg_.jumpCutMultiplier;
        jumpCutAvailable_ = false;
    }
    if (vel.y >= 0.0f) jumpCutAvailable_ = false;

    // Wall slide
    wallDir_ = grounded_ ? 0 : wallDirection(w);
    bool pushingWall = wallDir_ != 0 && signf(mx) == static_cast<float>(wallDir_);
    const bool clings = !mount_ || mount_->def->mount->kind == MountKind::Climber;  // 2.155: only a climber holds a wall
    if (!grounded_ && wallDir_ != 0 && vel.y > 0.0f && pushingWall && !inWater && clings) {
        if (state_ != PlayerState::WallSlide) restoreAirJumps();
        state_ = PlayerState::WallSlide;
        vel.y = std::min(vel.y, cfg_.wallSlideSpeed);
        facing = static_cast<float>(wallDir_);
        runDustTimer_ -= dt;
        if (runDustTimer_ <= 0.0f) {
            runDustTimer_ = 0.09f;
            w.particles().emit("wall_dust", {wallDir_ > 0 ? box.right() : box.x, box.y + 4}, 1.0f);
        }
    } else if (state_ == PlayerState::WallSlide) {
        state_ = PlayerState::Fall;
    }
    if (mount_) stepMountEffort(w, in, dt);  // 2.155: its flight, its climb, its swim; its endurance back at rest

    dropThrough(w, in);
    tryJump(w, in);
    moveAndCollide(w, dt);
    settleMoveState(w, dt);
}

void Player::stepFish(GameWorld& w, const PlayerInput& in, float dt) {
    float dx = controlEnabled ? in.move.x : 0.0f, dy = controlEnabled ? in.move.y : 0.0f;
    const bool rise = controlEnabled && in.isHeld(Action::Jump);
    if (rise && dy > -0.5f) dy = -1.0f;  // Jump rises, as it does for Nova
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len > 1.0f) dx /= len, dy /= len;
    float speed = cfg_.swimSpeed * speedMultiplier;
    if (slowTimer_ > 0.0f) speed *= slowMultiplier_;
    const outremonde::Reglages& rg = w.formesReglages();
    const float accel = len > 0.15f ? rg[outremonde::Reglage::PoissonBrasse] : rg[outremonde::Reglage::PoissonArret];  // a stroke, or the water stopping her
    vel.x = approach(vel.x, dx * speed, accel * dt);
    vel.y = approach(vel.y, dy * speed, accel * dt);
    if (std::abs(dx) > 0.1f && attackTimer_ <= 0.0f) facing = signf(dx);
    if (!rise) vel.y = std::max(vel.y, -std::max(0.0f, box.bottom() - waterTop - box.h * rg[outremonde::Reglage::PoissonSurface]) / dt);  // the surface holds her, 60 % under
    jumpBufferTimer_ = 0.0f;  // under water Jump rises: it never takes off
    jumpCutAvailable_ = false;  // out of the water at speed: a leap, all of it
    wallDir_ = 0;
    if (state_ == PlayerState::WallSlide) state_ = PlayerState::Fall;
    moveAndCollide(w, dt);
    settleMoveState(w, dt);
}

void Player::stepSpring(GameWorld& w, const PlayerInput& in, float dt) {
    using R = outremonde::Reglage;
    const outremonde::Reglages& rg = w.formesReglages();
    const float stride = rg[R::RessortFoulee], fullCharge = rg[R::RessortCharge];
    const float mx = controlEnabled ? in.move.x : 0.0f;
    const float g = cfg_.gravity();
    auto launch = [&](float height) { return -std::sqrt(2.0f * g * height) * curseSpeed(); };
    if (std::abs(mx) > 0.1f && attackTimer_ <= 0.0f && wallJumpLockTimer_ <= 0.0f) facing = signf(mx);
    dropThrough(w, in);
    const bool wasGrounded = grounded_;
    if (grounded_) {
        vel.x = approach(vel.x, 0.0f, cfg_.groundDeceleration * dt);  // she stands: never a run
        // 2.235, the mega-bounce: Jump pressed as she touches the ground (a little before, in the air, or at the contact)
        // — the frames' own presses only, so that a replay bounces the same.
        const bool mega = controlEnabled && formes_.springLand > 0.0f && attackTimer_ <= 0.0f &&
                          (formes_.springAir > 0.0f || in.isPressed(Action::Jump));
        formes_.springAir = 0.0f;  // a press in the air counts at her landing only
        if (mega) {
            formes_.charge = 0.0f;
            formes_.springLand = 0.0f;
            jumpBufferTimer_ = 0.0f;
            vel.x = mx * stride;
            takeOff(w, launch(rg[R::RessortMega]));
            jumpCutAvailable_ = false;  // all of it, as her other leaps
            formes_.bounce = 0.0f;
            formes_.mega = 0.4f;  // display: squashed hard, then stretched
            w.playSound("sounds/triple_jump.wav", feet(), 0.9f, 0.85f);
            w.particles().emit("triple_jump_ring", feet(), 1.0f);
            w.particles().emit("block_sparks", feet(), 1.4f, {0.0f, -1.0f});
        } else if (controlEnabled && in.isHeld(Action::Jump)) {
            formes_.charge = std::min(fullCharge, formes_.charge + dt);
            jumpBufferTimer_ = 0.0f;
        } else if (formes_.charge > 0.0f || jumpBufferTimer_ > 0.0f) {  // let go (or a tap, a press just before landing): the leap
            const float k = formes_.charge / fullCharge;
            formes_.charge = 0.0f;
            vel.x = mx * stride;
            takeOff(w, launch(rg[R::RessortSautCourt] + (rg[R::RessortSautCharge] - rg[R::RessortSautCourt]) * k));
            jumpCutAvailable_ = false;  // a spring's leap is all of it
        } else if (std::abs(mx) > 0.3f && attackTimer_ <= 0.0f) {  // a stride
            vel.x = signf(mx) * stride;
            takeOff(w, launch(rg[R::RessortPas]));
            jumpCutAvailable_ = false;
        }
        formes_.springLand = std::max(0.0f, formes_.springLand - dt);
    } else {
        formes_.charge = 0.0f;
        formes_.springLand = 0.0f;
        formes_.springAir = controlEnabled && in.isPressed(Action::Jump) ? rg[R::RessortMegaAvant] : std::max(0.0f, formes_.springAir - dt);
        if (wallJumpLockTimer_ <= 0.0f)  // just off a wall, she flies as it sent her: to the other wall, never back to it
            vel.x = approach(vel.x, mx * stride, cfg_.airAcceleration * cfg_.airControl * dt);
    }
    vel.y = std::min(vel.y + g * (vel.y > 0.0f ? cfg_.fallGravityMultiplier : 1.0f) * dt, cfg_.maxFallSpeed);
    const float vx = vel.x;
    wallDir_ = 0;
    moveAndCollide(w, dt);
    if (!wasGrounded && grounded_) formes_.springLand = rg[R::RessortMegaApres];  // she lands: the mega-bounce's window opens
    if (!grounded_ && vel.x == 0.0f && std::abs(vx) > rg[R::RessortMurVitesse]) {  // a wall: she springs off it
        vel.x = -vx;
        vel.y = std::min(vel.y, launch(rg[R::RessortMur]));
        facing = signf(vel.x);
        wallJumpLockTimer_ = rg[R::RessortMurLibre];
        formes_.bounce = 0.14f;
        w.playSound("sounds/wall_jump.wav", box.center(), 0.75f);
        w.particles().emit("wall_kick_puff", {vx > 0.0f ? box.right() : box.x, box.center().y}, 1.0f, {-signf(vx), 0.0f});
    }
    settleMoveState(w, dt);
}

void Player::stepRotor(GameWorld& w, const PlayerInput& in, float dt) {
    using R = outremonde::Reglage;
    const outremonde::Reglages& rg = w.formesReglages();
    const float rotor = rg[R::HelicoRotor];
    formes_.rotorMax = rotor;  // display
    const float mx = controlEnabled ? in.move.x : 0.0f;
    const float g = cfg_.gravity();
    if (std::abs(mx) > 0.1f && attackTimer_ <= 0.0f) facing = signf(mx);
    dropThrough(w, in);
    vel.x = approach(vel.x, mx * rg[R::HelicoVitesse] * curseSpeed(), (grounded_ ? cfg_.groundAcceleration : cfg_.airAcceleration) * dt);
    // Jump held: her rotor lifts her, slowly, as long as it lasts; spent, she falls (it comes back once she stands).
    // Down held stops it (2.237): Down + Jump on a one-way platform drops her through it instead of lifting her.
    formes_.spinning = controlEnabled && in.isHeld(Action::Jump) && in.move.y <= 0.5f && formes_.rotor < rotor;
    if (formes_.spinning) {
        w.sustainSound("helico_rotor", "sounds/helico_rotor.wav", 0.5f);
        formes_.rotor = std::min(rotor, formes_.rotor + dt);
        vel.y = approach(vel.y, -rg[R::HelicoMontee] * curseSpeed(), g * rg[R::HelicoMonteeElan] * dt);
        jumpBufferTimer_ = 0.0f;
        coyoteTimer_ = 0.0f;
    } else {
        if (grounded_) formes_.rotor = std::max(0.0f, formes_.rotor - rg[R::HelicoRepos] * dt);
        vel.y = std::min(vel.y + g * (vel.y > 0.0f ? cfg_.fallGravityMultiplier : 1.0f) * dt, cfg_.maxFallSpeed);
    }
    wallDir_ = 0;
    moveAndCollide(w, dt);
    settleMoveState(w, dt);
}

bool Player::dropThrough(GameWorld& w, const PlayerInput& in) {
    if (!grounded_ || jumpBufferTimer_ <= 0.0f || in.move.y <= 0.5f) return false;
    const Collider* ground = w.physics().groundBelow(box, moveOptions());
    if (!ground || ground->kind != ColliderKind::OneWay) return false;
    dropThroughTimer_ = 0.22f;
    jumpBufferTimer_ = 0.0f;
    grounded_ = false;
    box.y += 1.0f;
    return true;
}

void Player::settleMoveState(GameWorld& w, float dt) {
    if (state_ != PlayerState::WallSlide && state_ != PlayerState::Dash) {
        if (grounded_)
            state_ = std::abs(vel.x) > 8.0f ? PlayerState::Run : PlayerState::Idle;
        else
            state_ = inWater ? PlayerState::Swim : (vel.y < 0 ? PlayerState::Jump : PlayerState::Fall);
    }

    // Running dust
    if (grounded_ && std::abs(vel.x) > cfg_.maxRunSpeed * 0.8f) {
        runDustTimer_ -= dt;
        if (runDustTimer_ <= 0.0f) {
            runDustTimer_ = 0.16f;
            w.particles().emit("dust_run", box.bottomCenter(), 0.7f, {-facing, -0.4f});
        }
    }
}

void Player::tryJump(GameWorld& w, const PlayerInput& in) {
    if (jumpBufferTimer_ <= 0.0f || !controlEnabled) return;
    if (grounded_ || coyoteTimer_ > 0.0f) {
        if (state_ == PlayerState::Slide) {
            setHitbox(cfg_.size);
            vel.x = facing * std::max(std::abs(vel.x), cfg_.maxRunSpeed * 1.1f);
        }
        if (mount_ && w.simulationVersion() >= kMountFeelSimulation)  // 2.168: in the water (stepMovement), its own jump
            takeOff(w, -mountJumpSpeed() * curseSpeed());
        else
            takeOff(w, -cfg_.jumpVelocity() * curseSpeed() * (mount_ ? mount_->def->mount->jump : 1.0f));  // 2.57: heavier under the Liche's curse
        return;
    }
    // Wall jump only while sliding / falling along a wall: when rising against a wall
    // the jump button keeps its double-jump meaning (climbing ledges feels natural).
    int wd = state_ == PlayerState::WallSlide ? wallDir_ : (vel.y >= -20.0f ? wallDirection(w) : 0);
    if (mount_ && mount_->def->mount->kind != MountKind::Climber) wd = 0;  // 2.155: only a climber kicks off a wall
    if (wd != 0 && !inWater && (state_ == PlayerState::WallSlide || airJumpsLeft_ == 0 || vel.y > 40.0f)) {
        vel = {-static_cast<float>(wd) * cfg_.wallJumpVelocity.x, cfg_.wallJumpVelocity.y * curseSpeed()};
        facing = -static_cast<float>(wd);
        wallJumpLockTimer_ = cfg_.wallJumpLock;
        jumpBufferTimer_ = 0.0f;
        jumpCutAvailable_ = true;
        state_ = PlayerState::Jump;
        w.playSound("sounds/wall_jump.wav", box.center(), 0.75f);
        w.particles().emit("wall_dust", {wd > 0 ? box.right() : box.x, box.center().y}, 1.4f);
        w.particles().emit("wall_kick_puff", {wd > 0 ? box.right() : box.x, box.center().y}, 1.0f, {-static_cast<float>(wd), 0.0f});
        return;
    }
    if (inWater) {
        // Lot E (2.236): at the top of a bubble (no bank to climb out on), she leaps out of it as off the ground.
        if (waterLeap && !mount_ && box.y < waterTop + box.h * 0.5f) {
            takeOff(w, -cfg_.jumpVelocity() * curseSpeed());
            w.particles().emit("splash_water", {box.center().x, waterTop}, 1.0f);
            return;
        }
        vel.y = -cfg_.swimSpeed * 1.5f;
        jumpBufferTimer_ = 0.0f;
        w.particles().emit("bubbles", box.center(), 1.0f);
        w.particles().emit("swim_bubbles", box.center(), 1.0f);
        return;
    }
    if (airJumpsLeft_ > 0 && !mount_) {  // 2.155: no double jump on a creature (a flyer flies)
        bool extra = airJumpsLeft_ <= extraAirJumps_ && extraAirJumps_ > 0;
        --airJumpsLeft_;
        vel.y = -cfg_.doubleJumpVelocity() * curseSpeed();
        if (extra) {
            w.playSound("sounds/triple_jump.wav", box.center(), 0.8f);
            w.particles().emit("triple_jump_ring", box.bottomCenter(), 1.0f);
        }
        jumpBufferTimer_ = 0.0f;
        jumpCutAvailable_ = true;
        doubleJumpAnimTimer_ = 0.36f;
        anim.play("double_jump", true);
        state_ = PlayerState::Jump;
        w.playSound("sounds/double_jump.wav", box.center(), 0.75f);
        w.particles().emit("double_jump_ring", box.bottomCenter(), 1.0f);
        (void)in;
    }
}

void Player::takeOff(GameWorld& w, float vy) {
    vel.y = vy;
    grounded_ = false;
    coyoteTimer_ = 0.0f;
    jumpBufferTimer_ = 0.0f;
    jumpCutAvailable_ = true;
    state_ = PlayerState::Jump;
    w.playSound("sounds/jump.wav", box.center(), 0.75f, w.fxRng().range(0.95f, 1.05f));
    w.particles().emit("jump_puff", box.bottomCenter(), 1.0f);
    w.emit("player", "jump");
}

void Player::stepClimb(GameWorld& w, const PlayerInput& in, float dt) {
    if (!onLadder) {
        state_ = PlayerState::Fall;
        return;
    }
    vel.x = in.move.x * cfg_.climbSpeed * 0.6f;
    vel.y = in.move.y * cfg_.climbSpeed;
    if (std::abs(in.move.x) > 0.3f) facing = signf(in.move.x);
    if (jumpBufferTimer_ > 0.0f) {
        jumpBufferTimer_ = 0.0f;
        state_ = PlayerState::Jump;
        vel.y = -cfg_.jumpVelocity() * 0.85f;
        vel.x = in.move.x * cfg_.maxRunSpeed;
        jumpCutAvailable_ = true;
        w.playSound("sounds/jump.wav", box.center(), 0.6f);
        return;
    }
    moveAndCollide(w, dt);
    // Keep within the vines horizontally
    if (box.center().x < ladderRect.x || box.center().x > ladderRect.right()) state_ = PlayerState::Fall;
    if (grounded_ && in.move.y > 0.3f) state_ = PlayerState::Idle;
    anim.speed = (std::abs(vel.y) > 1.0f || std::abs(vel.x) > 1.0f) ? 1.0f : 0.0f;
}

void Player::stepSlide(GameWorld& w, const PlayerInput& in, float dt) {
    slideTimer_ -= dt;
    vel.x = approach(vel.x, facing * cfg_.maxRunSpeed * 0.3f, 380.0f * dt);
    vel.y = std::min(vel.y + cfg_.gravity() * cfg_.fallGravityMultiplier * dt, cfg_.maxFallSpeed);
    if (jumpBufferTimer_ > 0.0f && (grounded_ || coyoteTimer_ > 0)) {
        // Check head room before jumping out of a slide.
        Rect stand = sizedBox(cfg_.size);
        if (!w.physics().overlapsSolid(stand, moveOptions())) {
            tryJump(w, in);
            return;
        }
    }
    moveAndCollide(w, dt);
    bool endTime = slideTimer_ <= 0.0f || !grounded_ || std::abs(vel.x) < 30.0f;
    if (endTime) {
        Rect stand = sizedBox(cfg_.size);
        if (!w.physics().overlapsSolid(stand, moveOptions())) {
            setHitbox(cfg_.size);
            state_ = grounded_ ? PlayerState::Run : PlayerState::Fall;
        } else {
            // Stuck under a low ceiling: keep crawling forward.
            slideTimer_ = 0.05f;
            vel.x = facing * std::max(std::abs(vel.x), 60.0f);
        }
    }
}

void Player::moveAndCollide(GameWorld& w, float dt) {
    wasGrounded_ = grounded_;
    MoveOptions opt = moveOptions();
    Vec2 delta = ownFrame(vel) * dt;
    float preVy = vel.y;
    MoveResult res = w.physics().move(box, delta, opt);
    if (gdir_ < 0.0f) {  // 2.181: the ceiling is her ground, the floor her ceiling
        std::swap(res.hitTop, res.hitBottom);
        std::swap(res.groundId, res.ceilingId);
    }

    // Ceiling corner correction: slide around ledges when a jump barely clips them.
    if (res.hitTop && preVy < 0.0f) {
        for (int nudge = 1; nudge <= 5; ++nudge) {
            bool fixed = false;
            for (float dir : {-1.0f, 1.0f}) {
                Rect test = box.translated({dir * nudge, delta.y});
                if (!w.physics().overlapsSolid(test, opt)) {
                    box = test;
                    res.hitTop = false;
                    fixed = true;
                    break;
                }
            }
            if (fixed) break;
        }
        if (res.hitTop) {
            vel.y = 0.0f;
            jumpCutAvailable_ = false;
            // 2.186: a hit block struck by her head (its own box only, never the block beside it).
            if (const Collider* c = w.physics().get(res.ceilingId); c && (c->tags & ColliderTag::Bumpable))
                w.powerHit("bump", c->box.expanded(-1.0f));
        }
    }

    // Dash into a breakable wall.
    if ((res.hitLeft || res.hitRight) && state_ == PlayerState::Dash) {
        if (const Collider* c = w.physics().get(res.wallId); c && (c->tags & ColliderTag::Breakable)) {
            w.powerHit("dash", c->box.expanded(2));
        }
    }
    if (res.hitLeft || res.hitRight) {
        if (state_ != PlayerState::Dash) vel.x = 0.0f;
    }

    if (res.hitBottom) {
        float impact = preVy;
        grounded_ = true;
        groundId_ = res.groundId;
        if (vel.y > 0.0f) vel.y = 0.0f;
        if (!wasGrounded_) onLanded(w, impact);
    } else if (vel.y >= 0.0f) {
        // 2.181: upside down, the solid right over her (a one-way platform is never a ceiling's ground).
        const Collider* g = gdir_ > 0.0f ? w.physics().groundBelow(box, opt)
                                         : w.physics().firstSolid({box.x + 0.5f, box.y - 1.5f, box.w - 1.0f, 1.5f}, opt);
        grounded_ = g != nullptr;
        groundId_ = g ? g->id : 0;
        // Touching down exactly on the surface is a landing too (air dash refilled, ...).
        if (grounded_ && !wasGrounded_) onLanded(w, vel.y);
    } else {
        grounded_ = false;
        groundId_ = 0;
    }
    groundFriction = 1.0f;
    if (grounded_ && groundId_)
        if (const Collider* g = w.physics().get(groundId_)) groundFriction = g->friction;
    if (wasGrounded_ && !grounded_ && vel.y >= 0.0f)
        coyoteTimer_ = mount_ && w.simulationVersion() >= kMountFeelSimulation ? kMountCoyoteTime : cfg_.coyoteTime;
    if (grounded_) {
        airJumpsLeft_ = airJumpCount();
        jumpCutAvailable_ = vel.y < 0.0f && jumpCutAvailable_;
    }
}

// ------------------------------------------------------------- 2.181: mini-planets

void Player::pullToward(Vec2 center, float core) {
    const float d = (box.center() - center).length();
    if (orbitMark_ && d >= orbitDist_) return;
    orbitMark_ = true;
    orbitCenter_ = center;
    orbitCore_ = core;
    orbitDist_ = d;
}

void Player::stepOrbit(GameWorld& w, const PlayerInput& in, float dt) {
    const Vec2 d = box.center() - orbitCenter_;
    const float r = std::max(d.length(), 1.0f);
    const Vec2 up = d * (1.0f / r), right{-up.y, up.x};
    if (!orbiting_) {  // into the field: her speed in the world, in the planet's frame
        if (crouchBox_ || state_ == PlayerState::Slide || state_ == PlayerState::Climb) setHitbox(cfg_.size);
        crouchBox_ = false;
        vel = {vel.dot(right), -vel.dot(up)};
        orbiting_ = true;
        grounded_ = false;
        state_ = state_ == PlayerState::Hurt ? state_ : PlayerState::Fall;
    }
    wasGrounded_ = grounded_;
    const bool hurt = state_ == PlayerState::Hurt;
    if (hurt) {
        hurtTimer_ -= dt;
        if (hurtTimer_ <= 0.0f) state_ = PlayerState::Fall;
    }
    const float mx = hurt ? 0.0f : in.move.x;
    const float target = mx * cfg_.maxRunSpeed * speedMultiplier;
    const float accel = grounded_ ? (std::abs(target) > std::abs(vel.x) ? cfg_.groundAcceleration : cfg_.groundDeceleration)
                                  : (std::abs(target) > 0.01f ? cfg_.airAcceleration : cfg_.airDeceleration) * cfg_.airControl;
    vel.x = approach(vel.x, target, accel * dt);
    if (std::abs(mx) > 0.1f) facing = signf(mx);
    vel.y = std::min(vel.y + cfg_.gravity() * (vel.y > 0.0f ? cfg_.fallGravityMultiplier : 1.0f) * dt, cfg_.maxFallSpeed);
    if (jumpCutAvailable_ && !in.isHeld(Action::Jump) && vel.y < 0.0f) {
        vel.y *= cfg_.jumpCutMultiplier;
        jumpCutAvailable_ = false;
    }
    if (vel.y >= 0.0f) jumpCutAvailable_ = false;
    if (!hurt) tryJump(w, in);

    // Along its ground (an arc of her speed), then toward it or away (the radius).
    const float stand = orbitCore_ + box.h * 0.5f;
    const float angle = dmath::atan2(up.y, up.x) + vel.x * dt / r;
    float nr = r - vel.y * dt;
    bool ground = false;
    if (nr <= stand) {
        nr = stand;
        ground = true;
    }
    const Rect next = Rect::fromCenter(orbitCenter_ + Vec2{dmath::cos(angle), dmath::sin(angle)} * nr, box.size());
    if (w.physics().overlapsSolid(next, moveOptions())) {
        vel = {};  // a wall in its field: she stops against it
        ground = wasGrounded_;
    } else {
        box = next;
        orbitAngle_ = angle;
    }
    grounded_ = ground;
    groundId_ = 0;
    groundFriction = 1.0f;
    if (grounded_) {
        if (!wasGrounded_) onLanded(w, vel.y);
        vel.y = std::min(vel.y, 0.0f);
        airJumpsLeft_ = airJumpCount();
    } else if (wasGrounded_ && vel.y >= 0.0f) {
        coyoteTimer_ = cfg_.coyoteTime;
    }
    if (!hurt) settleMoveState(w, dt);
}

void Player::leaveOrbit() {
    const Vec2 up{dmath::cos(orbitAngle_), dmath::sin(orbitAngle_)}, right{-up.y, up.x};
    vel = right * vel.x - up * vel.y;
    orbiting_ = false;
    grounded_ = false;
}

void Player::onLanded(GameWorld& w, float impactSpeed) {
    restoreAirJumps();
    for (auto& p : powers_) p->onLand();
    if (impactSpeed > 120.0f) {
        landTimer_ = 0.12f;
        float k = std::clamp(impactSpeed / cfg_.maxFallSpeed, 0.3f, 1.2f);
        w.particles().emit("dust_land", box.bottomCenter(), k);
        w.playSound("sounds/land.wav", box.center(), 0.4f + 0.4f * k, w.fxRng().range(0.92f, 1.05f));
        if (impactSpeed > cfg_.maxFallSpeed * 0.95f) w.shakeBy(*this, 0.12f);  // 2.129: its own heavy landing
        if (impactSpeed > cfg_.maxFallSpeed * 0.95f) w.particles().emit("land_shockwave", box.bottomCenter(), 1.0f);
    }
}

}  // namespace cosmic
