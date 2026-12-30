// Player combat, powers, damage, animation selection and rendering.

#include <algorithm>
#include <cmath>

#include "engine/core/DetMath.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/gameplay/AttackFx.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/WorldFx.h"
#include "game/gameplay/entities/Mechanics6.h"
#include "game/outremonde/Partie.h"
#include "game/player/Player.h"
#include "game/powers/Powers.h"
#include "game/gameplay/Afflictions.h"

namespace cosmic {

// ------------------------------------------------------------------ powers

bool Player::sharesExclusiveInput(const Power& owned, const PowerDefinition& def, const Power& created) const {
    // Keys per slot: every slot has its own key, two powers never compete for one.
    if (keysPerSlot_) return false;
    return owned.def().input == def.input && owned.exclusiveInput() && created.exclusiveInput();
}

void Player::setKeysPerSlot(bool on) {
    keysPerSlot_ = on;
    assignPowerKeys();
}

void Player::assignPowerKeys() {
    for (size_t i = 0; i < powers_.size(); ++i) {
        Power& p = *powers_[i];
        bool slotKey = keysPerSlot_ && p.trigger() == PowerTrigger::SlotKey;
        p.setKey(slotKey ? powerSlotAction(static_cast<int>(i)) : p.def().input);
    }
}

void Player::grantPower(const PowerDefinition& def) {
    auto created = PowerRegistry::instance().create(def);
    if (!created) return;
    bool replaced = false;
    for (auto& p : powers_) {
        if (p->id() == def.id || sharesExclusiveInput(*p, def, *created)) {
            p = std::move(created);
            replaced = true;
            break;
        }
    }
    if (!replaced) powers_.push_back(std::move(created));
    assignPowerKeys();
    refreshPassivePowers();
}

int Player::conflictingPower(const PowerDefinition& def) const {
    auto probe = PowerRegistry::instance().create(def);
    if (!probe) return -1;
    for (size_t i = 0; i < powers_.size(); ++i)
        if (powers_[i]->id() != def.id && sharesExclusiveInput(*powers_[i], def, *probe)) return static_cast<int>(i);
    return -1;
}

Player::Offer Player::offerPower(const PowerDefinition& def) {
    if (hasPower(def.id)) return Offer::AlreadyOwned;
    bool full = powerSlots_ > 0 && static_cast<int>(powers_.size()) >= powerSlots_;
    if (full || conflictingPower(def) >= 0) return Offer::NeedsChoice;
    auto created = PowerRegistry::instance().create(def);
    if (!created) return Offer::AlreadyOwned;
    powers_.push_back(std::move(created));
    assignPowerKeys();
    refreshPassivePowers();
    return Offer::Granted;
}

std::string Player::replacePower(int slot, const PowerDefinition& def) {
    if (slot < 0 || slot >= static_cast<int>(powers_.size())) return {};
    auto created = PowerRegistry::instance().create(def);
    if (!created) return {};
    std::string removed = powers_[static_cast<size_t>(slot)]->id();
    powers_[static_cast<size_t>(slot)] = std::move(created);
    assignPowerKeys();
    refreshPassivePowers();
    return removed;
}

bool Player::removePower(const std::string& id) {
    auto it = std::find_if(powers_.begin(), powers_.end(), [&](const auto& p) { return p->id() == id; });
    if (it == powers_.end()) return false;
    powers_.erase(it);
    assignPowerKeys();  // the powers after it move down a slot
    refreshPassivePowers();
    return true;
}

void Player::refreshPassivePowers() {
    // Passive upgrades
    int before = extraAirJumps_;
    extraAirJumps_ = 0;
    for (const auto& p : powers_)
        if (const auto* aj = dynamic_cast<const AirJumpPower*>(p.get())) extraAirJumps_ += aj->extraJumps();
    if (grounded_) restoreAirJumps();
    else if (extraAirJumps_ >= before) airJumpsLeft_ = std::max(airJumpsLeft_, std::min(airJumpCount(), airJumpsLeft_ + extraAirJumps_));
    else airJumpsLeft_ = std::min(airJumpsLeft_, airJumpCount());
}

Power* Player::movementPower() const {
    for (const auto& p : powers_)
        if (p->overridesMovement()) return p.get();
    return nullptr;
}

void Player::applySlow(float multiplier, float seconds) {
    slowMultiplier_ = std::clamp(multiplier, 0.2f, 1.0f);
    slowTimer_ = std::max(slowTimer_, seconds);
}

void Player::applyStun(float seconds) { stunTimer_ = std::max(stunTimer_, std::clamp(seconds, 0.0f, 5.0f)); }

void Player::applyPoison(float seconds) {
    if (poisonTimer_ <= 0.0f) poisonClock_ = 0.0f;  // a new poison: its first heart a whole beat later
    poisonTimer_ = std::max(poisonTimer_, std::clamp(seconds, 0.0f, kPoisonMax));
}

void Player::applyBurn(float seconds) {
    if (burnTimer_ <= 0.0f) burnClock_ = 0.0f;
    burnTimer_ = std::max(burnTimer_, std::clamp(seconds, 0.0f, kBurnMax));
}

int Player::vialHeal(int hearts) {
    if (hearts <= 0) return 0;
    int n = hearts;
    if (poisonTimer_ > 0.0f) {
        // Poisoned: half, the half heart owed to the next vial (two small vials: one heart; one: none, then one).
        const float half = static_cast<float>(hearts) * 0.5f + vialCarry_;
        n = static_cast<int>(std::floor(half + 1e-4f));
        vialCarry_ = std::max(0.0f, half - static_cast<float>(n));
    }
    const int before = health;
    heal(n);
    return health - before;
}

void Player::takeAfflictions(GameWorld& w, const DamageInfo& dmg) {
    if (dmg.poison > 0.0f) {
        applyPoison(dmg.poison);
        w.particles().emit("poison_bubbles", center(), 1.0f);
        w.playSound("sounds/poison_hit.wav", center(), 0.85f);
    }
    if (dmg.burn > 0.0f && !inWater) {  // in water, nothing catches fire
        applyBurn(dmg.burn);
        w.particles().emit("burn_embers", center(), 1.2f);
        w.playSound("sounds/burn_hit.wav", center(), 0.85f);
    }
}

void Player::stepAfflictions(GameWorld& w, float dt) {
    if (poisonTimer_ <= 0.0f && burnTimer_ <= 0.0f) {
        if (vialCarry_ > 0.0f) vialCarry_ = 0.0f;  // the poison over, a vial heals whole again
        return;
    }
    if (!alive() || state_ == PlayerState::Respawn || state_ == PlayerState::Victory || state_ == PlayerState::Dead) {
        poisonTimer_ = poisonClock_ = burnTimer_ = burnClock_ = vialCarry_ = 0.0f;
        return;
    }
    if (burnTimer_ > 0.0f && inWater) {
        // Water (swimming, a dive) puts the burn out at once.
        burnTimer_ = burnClock_ = 0.0f;
        w.particles().emit("burn_steam", center(), 1.0f);
        w.playSound("sounds/burn_out.wav", center(), 0.8f);
    }
    auto beat = [&](float& timer, float& clock, float every, bool burn) {
        if (timer <= 0.0f) return;
        const float spent = std::min(dt, timer);
        timer = std::max(0.0f, timer - dt);
        clock += spent;
        const bool bites = clock + 1e-4f >= every;
        if (bites) clock -= every;
        if (timer <= 0.0f) clock = 0.0f;
        if (!bites) return;
        if (!burn && health <= 1) return;  // the poison never takes her last heart
        w.afflictPlayer(*this, burn);
    };
    beat(poisonTimer_, poisonClock_, kPoisonEvery, false);
    if (alive()) beat(burnTimer_, burnClock_, kBurnEvery, true);
}

bool Player::afflictionBite(GameWorld& w, bool burn) {
    if (w.invinciblePlayer() || (w.coop() && w.setAside(*this))) return false;
    health -= 1;
    hurtFlash_ = std::max(hurtFlash_, 0.16f);
    w.stats().damageTaken += 1;
    w.particles().emit(burn ? "burn_embers" : "poison_bubbles", center(), 0.8f);
    w.playSound(burn ? "sounds/burn_tick.wav" : "sounds/poison_tick.wav", center(), 0.75f);
    w.rumble(0.3f, 0.4f, 90);
    if (health > 0) return false;
    health = 0;
    kill(w);
    return true;
}

void Player::applyCurse(float heightRatio, float seconds) {
    if (seconds <= 0.0f) return;
    const float r = std::clamp(heightRatio, 0.3f, 1.0f);
    curseRatio_ = curseTimer_ > 0.0f ? std::min(curseRatio_, r) : r;
    curseTimer_ = std::max(curseTimer_, seconds);
}

void Player::stealPower(const std::string& id, float seconds, uint32_t by) {
    if (id.empty() || seconds <= 0.0f) return;
    stolenPower_ = id;
    stolenTimer_ = seconds;
    stolenBy_ = by;
}

void Player::returnStolenPower() {
    stolenPower_.clear();
    stolenTimer_ = 0.0f;
    stolenBy_ = 0;
}

float Player::curseSpeed() const { return curseTimer_ > 0.0f ? std::sqrt(curseRatio_) : 1.0f; }

bool Player::hasPower(const std::string& id) const {
    for (const auto& p : powers_)
        if (p->id() == id) return true;
    return false;
}

Power* Player::power(const std::string& id) {
    for (auto& p : powers_)
        if (p->id() == id) return p.get();
    return nullptr;
}

void Player::handlePowers(GameWorld& w, const PlayerInput& in, float dt) {
    // 2.109, « Voleur de pouvoir »: a power taken by a thief does nothing until it comes back (Player::fixedUpdate).
    for (auto& p : powers_) {
        if (stolenTimer_ > 0.0f && p->id() == stolenPower_) continue;
        GameWorld::AttackScope tag(w, p->attackTag());  // 2.54 (statistics)
        p->handleInput(*this, w, in, dt);
    }
    if (movementPower()) return;
    if (state_ == PlayerState::Climb) {
        // On a ladder only the dash (a power on the Dash button) and the interact button
        // (grapple) can be used: with keys per slot, the key of the slot holding a dash.
        bool allowed = in.isPressed(Action::Dash) || in.isPressed(Action::Interact);
        for (const auto& p : powers_)
            if (p->def().input == Action::Dash && p->key() != Action::Count && in.isPressed(p->key())) allowed = true;
        if (!allowed) return;
    }
    for (auto& p : powers_) {
        if (p->passive() || (stolenTimer_ > 0.0f && p->id() == stolenPower_) || !p->wantsActivation(*this, w, in)) continue;
        if (!p->ready(*this)) {
            if (energy < p->activationCost(*this)) {
                w.playSound("sounds/energy_low.wav", 0.5f);
                w.hint("Énergie insuffisante", 1.2f, w.ownNotice());  // 2.131: its screen only (a team)
            }
            continue;
        }
        if (!p->canActivate(*this, w)) continue;
        if (state_ == PlayerState::Climb || state_ == PlayerState::Slide) {
            if (w.simulationVersion() >= kPowerStandUpSimulation) standUpFromSlide(w);
            else setHitbox(cfg_.size);
            state_ = PlayerState::Fall;
        }
        p->activate(*this, w);
        powersUsed_.insert(p->id());
        w.stats().powersUsed.insert(p->id());
        w.emit(p->id(), "powerUsed", {{"x", center().x}, {"y", center().y}});
        break;  // one power per step
    }
}

// ------------------------------------------------------------------ combat

SlashDirection Player::slashDirectionFor(Vec2 aim, bool grounded) const {
    if (aim.y < -0.5f && std::abs(aim.x) < 0.5f) return SlashDirection::Up;
    if (aim.y > 0.5f && !grounded && std::abs(aim.x) < 0.5f) return SlashDirection::Down;
    return SlashDirection::Forward;
}

Rect Player::slashArea(SlashDirection dir) const {
    switch (dir) {
        case SlashDirection::Up:
            return Rect::fromCenter(center() + Vec2{0, -box.h * 0.5f - cfg_.attackRange.x * 0.4f},
                                    {cfg_.attackRange.y + 6, cfg_.attackRange.x});
        case SlashDirection::Down:
            return Rect::fromCenter(center() + Vec2{0, box.h * 0.5f + cfg_.attackRange.x * 0.4f},
                                    {cfg_.attackRange.y + 6, cfg_.attackRange.x});
        case SlashDirection::Forward: break;
    }
    return Rect::fromCenter(center() + Vec2{facing * (box.w * 0.5f + cfg_.attackRange.x * 0.5f - 2), -2}, cfg_.attackRange);
}

const char* Player::attackClip() const {
    const char* clip = attackAir_ ? "air_attack" : "attack";
    if (slashDir_ == SlashDirection::Forward) return clip;
    // 2.71: the strike upwards or downwards has its own animation (rows 27-29 of Nova's sheet).
    // A sheet without it, or a suit drawn before it (a suit created online covers the first 27
    // rows only: CreationImages kSuitSheetH), plays the usual one. Display only.
    const char* dir = slashDir_ == SlashDirection::Up ? (attackAir_ ? "air_attack_up" : "attack_up") : "air_attack_down";
    const AnimationClip* c = anim.set() ? anim.set()->clip(dir) : nullptr;
    if (c && (!skin || (c->row + 1) * anim.set()->frameHeight <= skin->height())) clip = dir;
    return clip;
}

void Player::handleAttack(GameWorld& w, const PlayerInput& in, float dt) {
    if (attackTimer_ > 0.0f) {
        float elapsed = cfg_.attackDuration - attackTimer_;
        attackTimer_ -= dt;
        if (!attackHitDone_ && elapsed >= cfg_.attackDuration * 0.25f) {
            attackHitDone_ = true;
            // 2.71 (simulation 15): the strike goes where the attack started (its animation): the
            // aim is the one held when it started. A replay recorded before plays with the rules of
            // its time: the aim read now.
            const bool aimed = w.simulationVersion() >= kAimedSlashSimulation;
            const Vec2 aim = aimed ? slashAim_ : aim_;
            const Rect hit = slashArea(aimed ? slashDir_ : slashDirectionFor(aim_, grounded_));
            DamageInfo d;
            d.amount = cfg_.attackDamage;
            d.type = DamageType::Melee;
            d.source = center();
            d.knockback = 180.0f;
            d.fromPlayer = true;
            int hits = 0;
            {
                GameWorld::AttackScope tag(w, meleeTag_);  // 2.54 (statistics): this swing
                hits = w.damageEnemies(hit, d, this);
            }
            if (hits > 0) {
                w.playSound("sounds/slash_hit.wav", hit.center(), 0.9f);
                w.hitStop(0.045f);
                w.shakeBy(*this, 0.12f);  // 2.129: its own blow that lands (its view only, in a team)
                w.rumble(0.3f, 0.5f, 90);
                // A strike aimed downwards in the air bounces off the enemies it hits (pogo), as
                // always (2.71: with the aim the attack started with).
                if (aim.y > 0.5f && !grounded_) launch(w, {vel.x, -cfg_.jumpVelocity() * 0.75f}, true);
            }
            w.powerHit("melee", hit, meleeTag_);  // raid 2: whose swing it is (GameWorld::powerHitObserver; nothing else reads it)
        }
        return;
    }
    if (!in.isPressed(Action::Attack) || attackCooldown_ > 0.0f) return;
    if (state_ == PlayerState::Climb || state_ == PlayerState::Slide || state_ == PlayerState::WallSlide) return;
    attackTimer_ = cfg_.attackDuration;
    attackCooldown_ = cfg_.attackCooldown;
    attackHitDone_ = false;
    meleeTag_ = w.newAttackTag("attack");  // 2.54: statistics only
    attackAir_ = !grounded_;
    // 2.71: Up alone strikes above (on the ground or in the air), Down alone below (in the air).
    slashAim_ = aim_;
    slashDir_ = slashDirectionFor(aim_, grounded_);
    anim.play(attackClip(), true);
    w.playSound("sounds/slash.wav", center(), 0.8f, w.fxRng().range(0.93f, 1.08f));
    Vec2 fxPos = center() + Vec2{facing * 12.0f, -2.0f};
    Vec2 fxDir{facing, 0.0f};
    if (slashDir_ == SlashDirection::Up) {
        fxPos = center() + Vec2{facing * 2.0f, -box.h * 0.5f - 6.0f};
        fxDir = {0.0f, -1.0f};
    } else if (slashDir_ == SlashDirection::Down) {
        fxPos = center() + Vec2{facing * 2.0f, box.h * 0.5f + 6.0f};
        fxDir = {0.0f, 1.0f};
    }
    w.particles().emit("slash_sparks", fxPos, 1.0f, fxDir);
}

void Player::handleInteract(GameWorld& w, const PlayerInput& in) {
    if (!in.isPressed(Action::Interact)) return;
    LevelEntity* e = w.nearestInteractable();
    // L'Outremonde: in flight, the Hélico lets go of the crate on her hook (nothing else is used from the air).
    const auto* crate = formes_.current() == outremonde::Forme::Helico ? dynamic_cast<const CarryBlockEntity*>(e) : nullptr;
    if (e && (grounded_ || (crate && crate->carried()))) {
        interactTimer_ = 0.3f;
        if (!mount_) anim.play("interact", true);
        e->interact(w);
        return;
    }
    // 2.155 (simulation 24): with nothing else to use, tame, ride or get off.
    if (w.simulationVersion() >= kMountSimulation) handleMountInteract(w);
}

bool Player::hurt(GameWorld& w, const DamageInfo& dmg) {
    if (!alive() || state_ == PlayerState::Respawn || state_ == PlayerState::Victory) return false;
    if (w.coop() && w.setAside(*this)) return false;  // rules of cooperation 5: choosing a power, set aside
    if (w.invinciblePlayer()) return false;  // 2.51: administrators' training runs (2.75: a raid test: the administrator only)
    if ((invulnerable() || blowGuardTimer_ > 0.0f) && dmg.type != DamageType::Hazard) return false;  // 2.90: the guard after a dash
    if (shield_ && !dmg.ignoreShield) {
        w.noteBlocked(dmg.amount);  // 2.68: the raids' contributions (statistics only)
        w.playSound("sounds/shield_block.wav", center(), 0.9f);
        w.particles().emit("shield_hit", center(), 1.0f);
        return false;
    }
    if (invulnTimer_ > 0.0f && !dmg.pastInvulnerability) return false;
    // L'Outremonde (docs/OUTREMONDE.md, « Compagnons ») : a blow that would land, stopped by what guards her there (never set
    // anywhere else: a campaign level, a raid and their replays play as before).
    if (w.blowGuard && w.blowGuard(*this, dmg)) return false;
    // The level's damage factor (shown before playing: "Dégâts reçus : x1.5").
    int amount = std::max(1, static_cast<int>(std::round(dmg.amount * w.level().damageFactor)));
    if (w.hurtScale() != 1.0f) {
        // Titan 13: a raid's difficulty (its Gigaboss' and its Heart's damage × 0.6 to 1.5): the exact total, the
        // fractions carried from one blow to the next (a blow of 1 at × 0.6: 0, 1, 1, 0, 1…), never more at once.
        hurtCarry += dmg.amount * w.level().damageFactor * w.hurtScale();
        amount = static_cast<int>(std::floor(hurtCarry + 1e-4f));
        hurtCarry = std::max(0.0f, hurtCarry - static_cast<float>(amount));
    }
    if (mount_) {
        // 2.155: the creature she rides takes the blow first; at 0 it runs away and she is thrown up.
        mount_->hp -= static_cast<float>(amount);
        mount_->hurtFlash = 0.25f;
        if (dmg.slow > 0.0f && dmg.slowDuration > 0.0f) applySlow(dmg.slow, dmg.slowDuration);
        if (dmg.stun > 0.0f) applyStun(dmg.stun);
        takeAfflictions(w, dmg);  // simulation 55: a poison, a burn reach her through her mount
        w.particles().emit("player_hit", center(), 0.8f);
        w.shakeBy(*this, 0.25f);
        w.hitStop(0.05f);
        if (mount_->hp <= 0.0f) {
            loseMount(w, true);
            return true;
        }
        w.playSound(mount_->def->hurtSound, center(), 0.9f);
        invulnTimer_ = cfg_.invulnerability;
        if (state_ == PlayerState::Dash) endDash();
        state_ = PlayerState::Hurt;
        hurtTimer_ = 0.32f;
        const float side = center().x >= dmg.source.x ? 1.0f : -1.0f;
        vel = {side * cfg_.knockback.x * std::clamp(dmg.knockback / 160.0f, 0.3f, 2.0f), cfg_.knockback.y};
        return true;
    }
    // L'Outremonde, le vif: a whole plate takes one point before the hearts; all of it taken: hit, no heart lost.
    const bool pare = w.outremonde && !dmg.pastArmour && (amount = w.outremonde->prendCoup(w, amount)) == 0;
    if (formes_.forme != 0) amount *= outremonde::formeCoups(formes_.current(), w.formesReglages());  // Outremonde: the Mini loses 2 hearts a blow
    health -= amount;
    if (dmg.slow > 0.0f && dmg.slowDuration > 0.0f) {
        applySlow(dmg.slow, dmg.slowDuration);
        w.particles().emit("frost_burst", center(), 1.0f);
        w.playSound("sounds/freeze.wav", center(), 0.8f);
    }
    if (dmg.stun > 0.0f) {  // 2.236
        applyStun(dmg.stun);
        w.particles().emit("charge_spark", center(), 1.2f);
        w.playSound("sounds/freeze.wav", center(), 0.8f, 1.6f);
    }
    takeAfflictions(w, dmg);  // simulation 55
    w.stats().damageTaken += amount;
    hurtFlash_ = 0.25f;
    // 2.142.2 (display only): the screen goes red for a blow, never for an aura's touch (DamageInfo::lasting), and in a team
    // only on the screen of the player hurt (another's blow: their own screen).
    if (!pare && !dmg.lasting && w.seenBy(*this)) w.flash({255, 60, 90, 255}, 0.18f);
    w.shakeBy(*this, 0.35f);  // 2.129: what happens to it (its view only, in a team)
    w.hitStop(0.06f);
    w.rumble(0.7f, 0.9f, 220);
    w.particles().emit("player_hit", center(), 1.0f);
    if (health <= 0) {
        health = 0;
        kill(w);
        return true;
    }
    if (!pare) w.playSound("sounds/player_hurt.wav", center(), 1.0f);
    invulnTimer_ = cfg_.invulnerability;
    if (state_ == PlayerState::Dash) endDash();
    if (state_ == PlayerState::Slide || state_ == PlayerState::Climb) standUpFromSlide(w);
    state_ = PlayerState::Hurt;
    hurtTimer_ = 0.32f;
    float dir = center().x >= dmg.source.x ? 1.0f : -1.0f;
    vel = {dir * cfg_.knockback.x * std::clamp(dmg.knockback / 160.0f, 0.3f, 2.0f), cfg_.knockback.y};
    attackTimer_ = 0.0f;
    anim.play("hurt", true);
    return true;
}

void Player::kill(GameWorld& w) {
    if (state_ == PlayerState::Dead) return;
    if (w.coop() && w.setAside(*this)) return;  // rules of cooperation 5: choosing a power, set aside (invulnerable)
    if (w.rescueInvincible()) return;  // 2.51: an invincible Nova goes back to solid ground
    w.notePlayerKilled();              // 2.54: statistics only
    loseMount(w, false);               // 2.155: the creature she rode runs away
    leaveRail();                       // Outremonde: no gutter carries a Boule that falls
    if (state_ == PlayerState::Slide || state_ == PlayerState::Climb) setHitbox(cfg_.size);
    state_ = PlayerState::Dead;
    deathTimer_ = 1.1f;
    health = 0;
    vel = {0.0f, 0.0f};
    shield_ = false;
    for (auto& p : powers_) p->cancel(*this, w);
    anim.play("death", true);
    w.playSound("sounds/player_death.wav", center(), 1.0f);
    w.particles().emit("player_death", center(), 1.0f);
    w.shakeBy(*this, 0.5f);  // 2.129: its own death (its view only, in a team)
    w.rumble(1.0f, 1.0f, 400);
    w.stats().deaths++;
}

// --------------------------------------------------------------- animation

void Player::chooseAnimation() {
    if (!forcedAnim_.empty()) return;
    if (formes_.inEarth && state_ != PlayerState::Dead && state_ != PlayerState::Hurt) {  // Outremonde: the Foreuse in the earth
        anim.play("dig");
        anim.speed = vel.length() > 8.0f ? 1.0f : 0.4f;
        return;
    }
    if (rolling() && state_ != PlayerState::Dead && state_ != PlayerState::Hurt && state_ != PlayerState::Respawn && state_ != PlayerState::Victory &&
        state_ != PlayerState::Hidden) {  // Outremonde: the Boule turns as fast as it goes (display only)
        const float speed = formes_.rail ? std::abs(formes_.railV) : vel.length();
        anim.play(formes_.bounce > 0.0f ? "bounce" : speed > 8.0f ? "roll" : "idle");
        anim.speed = speed > 8.0f && formes_.bounce <= 0.0f ? std::clamp(speed / 150.0f, 0.3f, 2.5f) : 1.0f;
        return;
    }
    if (mount_ && state_ != PlayerState::Dead && state_ != PlayerState::Hidden && state_ != PlayerState::Victory) {
        // Seated on it (2.157: rows 30-32 of her sheet, « ride », its attack, a blow); a sheet or a suit without them
        // (a suit created online covers 27 rows) plays her rest, cast and hurt. Display only.
        auto seated = [&](const char* ride, const char* stand) {
            const AnimationClip* c = anim.set() ? anim.set()->clip(ride) : nullptr;
            return c && (!skin || (c->row + 1) * anim.set()->frameHeight <= skin->height()) ? ride : stand;
        };
        const char* clip = state_ == PlayerState::Hurt ? seated("ride_hurt", "hurt")
                                                       : (mount_->attackPose > 0.0f ? seated("ride_cast", "cast") : seated("ride", "idle"));
        anim.play(clip);
        anim.speed = 1.0f;
        return;
    }
    std::string clip;
    float speed = 1.0f;
    if (state_ != PlayerState::Dead && state_ != PlayerState::Respawn && state_ != PlayerState::Victory &&
        state_ != PlayerState::Hurt && state_ != PlayerState::Hidden && attackTimer_ <= 0.0f) {
        for (const auto& p : powers_)
            if (const char* c = p->animationClip(*this); c && anim.set() && anim.set()->clip(c)) {
                anim.play(c);
                anim.speed = 1.0f;
                return;
            }
    }
    switch (state_) {
        case PlayerState::Dead: clip = "death"; break;
        case PlayerState::Respawn: clip = "respawn"; break;
        case PlayerState::Victory: clip = "victory"; break;
        case PlayerState::Hurt: clip = "hurt"; break;
        case PlayerState::Dash: clip = "dash"; break;
        case PlayerState::Slide: clip = "slide"; break;
        case PlayerState::Crouch: clip = "crouch"; break;
        case PlayerState::Climb: clip = "climb"; speed = anim.speed; break;
        case PlayerState::WallSlide: clip = "wall_slide"; break;
        case PlayerState::Hidden: return;
        default: {
            if (attackTimer_ > 0.0f) {
                clip = attackClip();
            } else if (interactTimer_ > 0.0f) {
                clip = "interact";
            } else if (formes_.charge > 0.0f) {  // Outremonde: the Ressort squashed on her leap
                clip = "charge";
            } else if (formes_.bounce > 0.0f && formes_.current() == outremonde::Forme::Ressort) {
                clip = "wall";
            } else if (formes_.spinning) {  // Outremonde: the Hélico's rotor lifting her
                clip = "fly";
            } else if (castTimer_ > 0.0f && grounded_ && std::abs(vel.x) < 40.0f) {
                clip = "cast";
            } else if (grounded_ || heldStill_) {  // 2.92: held at the level's start, standing as she appeared
                float s = std::abs(vel.x);
                if (landTimer_ > 0.0f && s < 40.0f)
                    clip = "land";
                else if (s > cfg_.maxRunSpeed * 0.62f) {
                    clip = "run";
                    speed = std::clamp(s / cfg_.maxRunSpeed, 0.6f, 1.4f);
                } else if (s > 8.0f) {
                    clip = "walk";
                    speed = std::clamp(s / cfg_.walkSpeed, 0.6f, 1.5f);
                } else {
                    clip = "idle";
                }
            } else if (doubleJumpAnimTimer_ > 0.0f) {
                clip = "double_jump";
            } else if (inWater) {
                const bool fish = anim.set() && anim.set()->clip("swim");  // Outremonde: the Poisson has a stroke of her own
                clip = fish ? "swim" : "fall";
                speed = fish ? std::clamp(vel.length() / 150.0f, 0.4f, 1.6f) : 0.5f;
            } else if (formes_.current() == outremonde::Forme::Helico && vel.y > 150.0f && anim.set() && anim.set()->clip("dive")) {
                clip = "dive";  // 2.235: the Hélico falling fast, head first (display only)
            } else {
                clip = vel.y < -30.0f ? "jump" : "fall";
            }
        }
    }
    if (castTimer_ > 0.0f && !grounded_ && state_ != PlayerState::Dash && attackTimer_ <= 0.0f) clip = "cast";
    anim.play(clip);
    anim.speed = speed;
}

void Player::onAnimEvent(GameWorld& w, const std::string& e) {
    if (e == "footstep" && grounded_) {
        footstepAlt_ = !footstepAlt_;
        w.playSound(footstepAlt_ ? "sounds/footstep_a.wav" : "sounds/footstep_b.wav", feet(), 0.35f,
                    w.fxRng().range(0.9f, 1.1f));
    } else if (e.rfind("sfx:", 0) == 0) {
        w.playSound("sounds/" + e.substr(4) + ".wav", center(), 0.8f);
    }
}

void Player::update(GameWorld& w, float dt) {
    updateMountAnimation(dt);  // 2.155
    chooseAnimation();
    anim.update(dt, [&](const std::string& e) { onAnimEvent(w, e); });
}

void Player::render(RenderContext& ctx) const {
    if (state_ == PlayerState::Hidden || !anim.set() || !anim.set()->texture) return;
    const Texture& tex = skin && formes_.forme == 0 ? *skin : *anim.set()->texture;  // a suit dresses Nova's own sheet only
    if (mount_) renderMount(ctx, renderFeet(ctx.alpha));  // 2.155: the creature under her
    Vec2 f = spriteFeet(ctx.alpha);
    bool flip = facing < 0.0f;

    // Dash afterimages (additive, cyan)
    for (const auto& a : afterimages_) {
        float k = std::clamp(a.life / kAfterimageLife, 0.0f, 1.0f);
        Rect dst = anim.destRect(a.feet, a.flip);
        ctx.r.drawWorldTexture(tex, &a.src, dst, Color{57, 240, 216, static_cast<uint8_t>(150 * k)}, BlendMode::Additive,
                               a.flip);
    }

    Color tint = Color::white();
    if (invulnTimer_ > 0.0f && state_ != PlayerState::Hurt) {
        if (static_cast<int>(invulnTimer_ * 14.0f) % 2 == 0) tint.a = 90;
    }
    if (hurtFlash_ > 0.0f) {
        tint = Color{255, 140, 160, tint.a};
    } else if (stunTimer_ > 0.0f || burnTimer_ > 0.0f || poisonTimer_ > 0.0f || slowTimer_ > 0.0f) {
        // Simulation 55 (display only): what is on her, her colour pulsing with it: paralysed yellow, burning orange,
        // poisoned green, slowed blue (the strongest first).
        const float left = stunTimer_ > 0.0f ? stunTimer_ : burnTimer_ > 0.0f ? burnTimer_ : poisonTimer_ > 0.0f ? poisonTimer_ : slowTimer_;
        const float k = 0.55f + 0.45f * std::abs(std::sin(left * 6.0f));
        const Color c = stunTimer_ > 0.0f ? Color{255, 236, 110, 255} : burnTimer_ > 0.0f ? Color{255, 150, 70, 255}
                      : poisonTimer_ > 0.0f ? Color{130, 255, 120, 255} : Color{140, 190, 255, 255};
        tint = Color{static_cast<uint8_t>(255 - (255 - c.r) * k), static_cast<uint8_t>(255 - (255 - c.g) * k),
                     static_cast<uint8_t>(255 - (255 - c.b) * k), tint.a};
    }
    if (phasedTimer_ > 0.0f) tint = Color{176, 120, 255, 120};
    Rect src = anim.sourceRect();
    Rect dst = anim.destRect(f, flip);
    if (pipeHold_ > 0.0f && (vortexScale_ < 1.0f || vortexTurn_ != 0.0f)) {  // a black hole: turned and shrunk about her middle
        const Vec2 mid{f.x, dst.y + dst.h * 0.5f};
        dst = {mid.x - (mid.x - dst.x) * vortexScale_, mid.y - (mid.y - dst.y) * vortexScale_, dst.w * vortexScale_, dst.h * vortexScale_};
        const Vec2 pivot = mid - dst.pos();
        ctx.r.drawWorldTexture(tex, &src, dst, Color{220, 190, 255, tint.a}, BlendMode::Alpha, flip, vortexTurn_, &pivot);
        return;
    }
    if (pipeHold_ > 0.0f) {  // 2.186: in a pipe, only what is out of its mouth
        const float keep = pipeHideBelow_ ? pipeClipY_ - dst.y : dst.bottom() - pipeClipY_;
        if (keep <= 0.0f) return;
        if (keep < dst.h) {
            const float k = keep / dst.h;
            if (!pipeHideBelow_) src.y += src.h * (1.0f - k), dst.y = pipeClipY_;
            src.h *= k, dst.h = keep;
        }
        ctx.r.drawWorldTexture(tex, &src, dst, tint, BlendMode::Alpha, flip);
        return;
    }
    if (renderMorph(ctx, f, flip)) {  // Outremonde: a change of form shown (the forms' own file)
        for (const auto& p : powers_) p->render(*this, ctx);
        return;
    }
    // 2.181: upside down (gravity_zone), the sprite mirrored over her box; on a mini-planet, turned with her.
    const float top = lerpf(prevBox.y, box.y, ctx.alpha), bottom = top + box.h;
    const bool upside = gdir_ < 0.0f;
    if (upside) dst.y = top + bottom - dst.bottom();
    // Outremonde: in the earth, the Foreuse points its drill where it digs (turned about the middle of its box).
    const bool turned = orbiting_ || formes_.inEarth;
    const float turn = orbiting_ ? (orbitAngle_ + 1.5707964f) * 57.29578f : formes_.inEarth ? (flip ? -formes_.digAngle : formes_.digAngle) : 0.0f;
    if (formes_.mega > 0.0f && formes_.current() == outremonde::Forme::Ressort && !turned && !upside) {
        // 2.235, the Ressort's mega-bounce (display only): squashed hard against the ground, then stretched as she
        // flies off, about her feet; a ring of light where she sprang.
        const float t = 1.0f - formes_.mega / 0.4f;
        const float sy = t < 0.2f ? 0.55f + 0.45f * (t / 0.2f) : 1.0f + 0.35f * (1.0f - (t - 0.2f) / 0.8f);
        const float sx = 1.0f / std::sqrt(sy);
        dst = {f.x - (f.x - dst.x) * sx, f.y - (f.y - dst.y) * sy, dst.w * sx, dst.h * sy};
        if (t < 0.5f) ctx.r.drawWorldGlow(f, 18.0f * (1.0f - t), Color{143, 255, 240, static_cast<uint8_t>(200.0f * (1.0f - 2.0f * t))});
    }
    const Vec2 pivot = Vec2{f.x, (top + bottom) * 0.5f} - dst.pos();
    ctx.r.drawWorldTexture(tex, &src, dst, tint, BlendMode::Alpha, flip, turn, turned ? &pivot : nullptr, upside);
    if (hurtFlash_ > 0.0f)
        ctx.r.drawWorldTexture(tex, &src, dst, Color{255, 80, 120, static_cast<uint8_t>(hurtFlash_ * 400)},
                               BlendMode::Additive, flip, turn, turned ? &pivot : nullptr, upside);

    // Visor / core light
    if (state_ != PlayerState::Dead) {
        ctx.lights.add(f + Vec2{facing * 2.0f, -16.0f}, 46.0f, {57, 240, 216, 255});
        ctx.lights.add(f + Vec2{0.0f, -12.0f}, 90.0f, {90, 110, 140, 255});
        // 2.242 (La Forge noyée): swimming in the lava, she sees about 5 tiles around her, 15 with the ember lantern.
        if (inLava) ctx.lights.add(f + Vec2{0.0f, -12.0f}, lanterneBraise ? 480.0f : 160.0f, {255, 150, 80, 255});
        // The Cartographe's lantern, carried in the bag: a warm light all around her (the dark of the Galeries).
        if (lanterne) ctx.lights.add(f + Vec2{facing * 6.0f, -14.0f}, 230.0f, {255, 214, 150, 255});
    }
    if (curseTimer_ > 0.0f && state_ != PlayerState::Dead) {
        // 2.57, the Liche's « Maléfice »: a ring of violet runes turns around her, a shackle of soul
        // fire weighs on her feet, and an arc shows the time the curse has left. Display only.
        // Lot D of the textures: the runes are the soft glyphs of AttackFx, the shackle a frame of object_fx (WorldFx),
        // the time left a ring of AttackFx in pieces.
        AttackFx afx(ctx);
        const float fade = std::clamp(curseTimer_ / 0.4f, 0.0f, 1.0f);
        const float pulse = 0.5f + 0.5f * dmath::sin(ctx.time * 7.0f);
        const Color hex{196, 128, 255, static_cast<uint8_t>((150 + 80 * pulse) * fade)};
        const Vec2 mid = f + Vec2{0.0f, -11.0f};
        ctx.r.drawWorldGlow(mid, 20.0f + 3.0f * pulse, Color{150, 70, 230, static_cast<uint8_t>(70 * fade)});
        for (int k = 0; k < 6; ++k) {
            const float a = ctx.time * 2.4f + static_cast<float>(k) * 1.0471976f;
            const Vec2 p = mid + Vec2{dmath::cos(a) * 14.0f, dmath::sin(a) * 5.0f};
            afx.soft(AttackFx::Soft::Rune, k, p, {9.0f, 9.0f}, hex);
        }
        // Its two rings 7 px from her feet (at 22 px of the frame's 32): the frame 64 × 7 / 22 world px.
        const float side = 64.0f * 7.0f / 22.0f;
        WorldFx(ctx).sprite(WorldFx::Sheet::Objects, "shackle", 0, f + Vec2{0.0f, -1.0f}, {side, side}, hex, BlendMode::Additive);
        // The time left: an arc over her head that shrinks.
        const float left = std::clamp(curseTimer_ / 5.0f, 0.0f, 1.0f);
        const Vec2 top = f + Vec2{0.0f, -30.0f};
        afx.arcRing(top, 4.0f, -1.5707963f - 3.1415927f * left, 6.2831853f * left, hex);
        ctx.lights.add(mid, 50.0f, Color{170, 90, 255, 255});
    }
    for (const auto& p : powers_) p->render(*this, ctx);
}

}  // namespace cosmic
