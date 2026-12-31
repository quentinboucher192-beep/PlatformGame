#include "game/gameplay/Afflictions.h"

#include "game/enemies/EnemyDefinition.h"
#include "game/gameplay/Damage.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/Projectile.h"

namespace cosmic {

void afflictFrom(DamageInfo& d, const AttackDef& a, const GameWorld& w, bool slowBefore) {
    const bool now = w.simulationVersion() >= kAfflictionSimulation;
    if (slowBefore || now) {
        d.slow = a.slow;
        d.slowDuration = a.slowDuration;
    }
    if (!now) return;
    d.stun = a.stun;
    d.poison = a.poison;
    d.burn = a.burn;
}

void afflictShot(Projectile& p, const AttackDef& a, const GameWorld& w, bool slowBefore) {
    const bool now = w.simulationVersion() >= kAfflictionSimulation;
    if (slowBefore || now) {
        p.slow = a.slow;
        p.slowDuration = a.slowDuration;
    }
    if (!now) return;
    p.stun = a.stun;
    p.poison = a.poison;
    p.burn = a.burn;
}

void afflictFrom(DamageInfo& d, const Projectile& p) {
    d.slow = p.slow;
    d.slowDuration = p.slowDuration;
    d.stun = p.stun;
    d.poison = p.poison;
    d.burn = p.burn;
}

}  // namespace cosmic
