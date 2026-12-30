#pragma once
// What an enemy's shots do besides flying straight: the « projectiles à comportement » of the attacks that fire
// projectiles (projectile, spread, arc, rain, eruption). Attack fields, every one off by default: the shots of
// before fly exactly as they did (their digests, the fingerprints of the levels). docs/ENEMY_FORMAT.md § 3.2;
// the shots themselves: game/enemies/EnemyProjectiles.cpp (EnemyShots).

#include <cstdint>
#include <string>

#include "engine/core/Json.h"

namespace cosmic {

/// The kinds of a shot's trail (`trail`).
enum class ShotTrail : uint8_t { None, Fire, Ice, Poison, Shock };  // 2.240: Shock, the trails of lightning (L'Éclairaie)
const char* shotTrailId(ShotTrail t);
ShotTrail shotTrailFromId(const std::string& id);

struct ShotRules {
    // « À retardement »: it lands (or sticks) and stays, shows its countdown, explodes at 0 (explosionRadius,
    // 0 = 40). Nova's blow or wave knocks it away.
    float fuse = 0.0f;  // seconds (0 = none)
    // « Rebond avancé » (`bounces` itself is the attack's): the speed kept at each bounce, the share of its rebound
    // lost on a floor or a platform's top (grenades hopping lower and lower), and the parry: Nova's blow or wave
    // sends it back to its shooter (it hurts the enemies then).
    float bounceSpeed = 1.0f;
    float bounceDamping = 0.0f;
    bool bounceOnPlayerAttack = false;
    // 2.237 (« Lune renvoyée », Le Berger des lunes): parried, the shot stuns its own shooter for `stunShooter` seconds
    // when it hits it on its way back (0 = it only hurts it, as before).
    float stunShooter = 0.0f;
    // « Fragmentation »: at its end (impact or end of its life) it bursts into `split` plain shots.
    int split = 0;
    float splitSpread = 0.0f;     // degrees between the fragments (0 = all around)
    float splitSpeed = 0.0f;      // 0 = 0.75 × its speed
    std::string splitProjectile;  // "" = shard_small
    float splitDamage = 0.0f;     // 0 = the attack's damage
    // « Boomerang »: out to the attack's range, then back to its shooter; it hurts once on each leg.
    bool boomerang = false;
    // « Mine de proximité »: it falls and lies on the ground, armed after `armSeconds`; Nova within
    // `triggerRadius` sets it off (it blows a moment later: explosionRadius, 0 = 36).
    bool mine = false;
    float armSeconds = 1.0f;
    float triggerRadius = 32.0f;
    // « Trajectoire ondulée »: it swings across its path (amplitude in pixels, frequency in Hz, 0 = 2).
    float wave = 0.0f;
    float waveFrequency = 0.0f;
    // « Accélération »: px/s² along its flight, up to `maxSpeed` (0 = 3 × its speed); below 0 it slows down,
    // stops and hangs in the air until its end.
    float accel = 0.0f;
    float maxSpeed = 0.0f;
    // « Traînée dangereuse »: patches of fire, ice or poison along its path, `trailSpacing` apart (0 = 18), lasting
    // `trailDuration` (0 = 2 s), hurting `trailDamage` every half second (0 = the effect alone).
    ShotTrail trail = ShotTrail::None;
    float trailDuration = 0.0f;
    float trailSpacing = 0.0f;
    float trailDamage = 1.0f;
    // « Traversant »: it goes on through `pierce` players hit, and through the scenery with `pierceWalls`.
    int pierce = 0;
    bool pierceWalls = false;
    // « Orbitaux avant tir »: they circle their shooter for `orbitFirst` seconds (at `orbitRadius`, 0 = just
    // outside it), then fly at Nova.
    float orbitFirst = 0.0f;
    float orbitRadius = 0.0f;
    // « Destructible »: Nova shoots it down (her blows and her shots) in `shotHp` hits (0 = never).
    int shotHp = 0;
    // « Collant »: it sticks where it hits (wall, ceiling, floor) for `sticky` seconds, then drops (with a fuse:
    // it stays until it blows).
    float sticky = 0.0f;

    /// Any rule set (the shot takes the path of EnemyShots::step).
    bool any() const;
    /// The fields set, written into an attack's JSON (only those that differ from the defaults).
    void write(Json& j) const;
    /// Read from an attack's JSON (clamped as the game plays them).
    void read(const Json& j);
};

}  // namespace cosmic
