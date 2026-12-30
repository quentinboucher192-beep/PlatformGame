#pragma once

#include <string>

#include "engine/core/Math.h"

namespace cosmic {

enum class DamageType { Melee, Wave, Dash, Impulse, Contact, Projectile, Hazard, Explosion, GroundPound, ChargeShot, Count };

const char* damageTypeId(DamageType t);
const char* damageTypeLabel(DamageType t);
DamageType damageTypeFromId(const std::string& id);

struct DamageInfo {
    float amount = 1.0f;
    DamageType type = DamageType::Contact;
    Vec2 source;            // world position of the source (knockback direction)
    float knockback = 160.0f;
    bool fromPlayer = false;
    bool ignoreShield = false;
    bool pastInvulnerability = false;  // simulation 47: a black hole's fall costs its hearts even right after a blow
    bool pastArmour = false;    // L'Outremonde : a pool one stands in (magma, acid) burns a heart, never a plate of the armour
    float slow = 0.0f;          // > 0: the player is slowed to this speed ratio (ice, webs)
    float slowDuration = 0.0f;
    float stun = 0.0f;          // 2.236: > 0, the player is paralysed this long (Player::applyStun)
    float poison = 0.0f;        // simulation 56: > 0, the player is poisoned this long (Player::applyPoison)
    float burn = 0.0f;          // simulation 56: > 0, the player burns this long (Player::applyBurn)
    /// 2.142.2 (display only, never read by a rule): the touch of a lasting zone one stands in — an aura, a burning circle,
    /// thorns, a lava tide —: no red flash of the screen for it (the player's own blink and sound stay).
    bool lasting = false;
};

}  // namespace cosmic
