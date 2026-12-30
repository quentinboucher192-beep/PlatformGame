#pragma once

// Simulation 56 (« des boss plus durs »): what a blow leaves on Nova after it, beside the slow (DamageInfo::slow) and the
// paralysis (DamageInfo::stun) of before. An attack declares them in its fiche (« poison », « burn »: seconds), a shot carries
// them (Projectile), the blow hands them to Player::hurt. Simulation state: stepped in the fixed step, hashed while they last.
//
// - Poison: a heart every kPoisonEvery seconds while it lasts, never her last one; meanwhile a healing vial heals half
//   (Player::vialHeal: the half heart carried to the next one).
// - Brûlure: a heart every kBurnEvery seconds, shorter and faster, and it can kill; water (swimming, a dive) puts it out.
// Neither goes through her armour, her shield or the blink after a blow: they are already in her.

namespace cosmic {

class GameWorld;
struct AttackDef;
struct DamageInfo;
struct Projectile;

constexpr int kAfflictionSimulation = 56;
constexpr float kPoisonEvery = 2.0f;   // seconds between two hearts of poison
constexpr float kBurnEvery = 0.75f;    // ... of a burn
constexpr float kPoisonMax = 12.0f;    // the longest poison an attack may declare (s)
constexpr float kBurnMax = 6.0f;       // ... burn

/// What `a` leaves on the player it hits, into `d`: its slow (always where it was carried before: `slowBefore`; else from
/// simulation 56 on), its paralysis, poison and burn (simulation 56 on: the paralysis of a slam was carried before, the
/// others' not).
void afflictFrom(DamageInfo& d, const AttackDef& a, const GameWorld& w, bool slowBefore = true);
/// The same, carried by a shot of `a` (simulation 56 on; before, its slow alone where it was carried: `slowBefore`).
void afflictShot(Projectile& p, const AttackDef& a, const GameWorld& w, bool slowBefore = true);
/// What a shot carries, into the blow it deals (set only from simulation 56: no gate here).
void afflictFrom(DamageInfo& d, const Projectile& p);

}  // namespace cosmic
