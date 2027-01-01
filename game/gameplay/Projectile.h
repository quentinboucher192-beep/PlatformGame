#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "game/gameplay/Damage.h"

namespace cosmic {

/// Projectiles drawn by the game rather than taken from animations/projectiles.json: the waves of
/// a slam (« shockwave »), (2.56) the Phénix's feathers of light (« feather ») and (2.57) the
/// Liche's souls in torment (« soul ») and bones (« bone »).
inline bool drawnProjectile(const std::string& clip) {
    return clip == "shockwave" || clip == "feather" || clip == "soul" || clip == "bone";
}

struct AnimationSet;
class ResourceManager;

/// The other sheets of projectile clips (a sheet is never redrawn: another one is added): a clip the first one,
/// animations/projectiles.json, lacks is looked up there, in this order. A sheet the game has no file of is skipped.
inline constexpr const char* kMoreProjectiles[] = {
    "animations/outremonde_projectiles.json",           // L'Outremonde, les Racines suspendues
    "animations/outremonde_projectiles_conduits.json",  // ... les Conduits
    "animations/outremonde_projectiles_sables.json",    // ... les Sables creux
    "animations/outremonde_projectiles_forge.json",     // ... la Forge noyée
    "animations/outremonde_projectiles_lacs.json",      // ... les Lacs du dessous
    "animations/outremonde_projectiles_cite.json",      // ... la Cité des engrenages
    "animations/outremonde_projectiles_racines_roles.json",  // ... les Racines, seconde vague (drupe, volute, ligule)
    "animations/outremonde_projectiles_nuages.json",    // ... la Mer de nuages (bise), 2.236
    "animations/outremonde_projectiles_berger.json",    // ... le Berger des lunes (agnelune, lune_pleine, eclat_lune, etoile), 2.237
    "animations/outremonde_projectiles_nuages_boss.json",  // ... les boss de la Mer de nuages (fil_noir, etincelle_orage, goutte_brume, bulle_brume), 2.240
    "animations/outremonde_projectiles_galeries.json",  // ... les Galeries de poussière (flocon, fil, ecaille, lueur)
    "animations/outremonde_projectiles_archipel.json",  // ... l'Archipel des lunes (lunette, hamecon, comete, motte)
    "animations/outremonde_projectiles_coeur.json",     // ... le Cœur de l'Outremonde (fil_coeur, perle_huit, goutte_coeur)
    "animations/outremonde_projectiles_ciel.json",      // ... le Ciel des épaves (boulet, tonnelet, feu_follet, rafale, ancre, mitraille, boulet_rame)
    "animations/outremonde_projectiles_jardins.json",   // ... les Jardins à l'envers (goutte_montante, petale, graine_lourde)
    "animations/outremonde_projectiles_cristal.json",   // ... les Cavernes de cristal (eclat_prisme), préparées en 2.24x
    "animations/outremonde_projectiles_racines_tirs.json",  // ... les Racines : les tirs propres de ceux qui prenaient ceux de la campagne
    "animations/outremonde_projectiles_sables_boss.json",  // ... les boss des Sables creux (boule_ocre, eclat_verre, plume_os, venin, tourbillon, dard_ambre, etincelle_verre)
    "animations/outremonde_projectiles_lacs_boss.json",  // ... les boss et les créatures de 2.248 des Lacs du dessous (etincelle_anguille, gravier_tuf, aiguille_meduse, dent_brochet, boule_vase, nacre_tournante, eau_bouillante, ecaille_tourbillon)
    "animations/outremonde_projectiles_cite_boss.json",  // ... les boss de la Cité des engrenages (battant_de_cloche, goutte_de_vert_de_gris, palette_d_acier, rivet_rougi, flan_de_laiton, pampille, flammeche_de_gaz)
};
/// Those the game has, in order (GameRenderer.cpp, like the two below).
std::vector<std::shared_ptr<AnimationSet>> moreProjectileSheets(ResourceManager& res);
/// The sheet that draws `clip`: `first` when it has it (the clips of before are drawn as before), else the first of
/// `more` that has it, else `first`.
std::shared_ptr<AnimationSet> projectileSheet(const std::shared_ptr<AnimationSet>& first,
                                              const std::vector<std::shared_ptr<AnimationSet>>& more, const std::string& clip);
/// The clips of every sheet, the first one's before the others' (the editors' lists), not sorted.
std::vector<std::string> projectileClips(ResourceManager& res);

struct ShotRules;

/// Where an enemy shot with rules of its own (Projectile::rules) stands in them: its fuse, its mine, its bounces, its
/// boomerang's way, its orbit… Simulation (game/enemies/EnemyProjectiles.cpp, EnemyShots::step).
struct ShotState {
    uint32_t shooter = 0;     // Enemy::uid() of the enemy that fired it
    Vec2 home;                // where it was fired from (a boomerang whose shooter is gone comes back here)
    Vec2 base;                // `wave`: the point it swings about (where it would be without the swing)
    Vec2 dir{1.0f, 0.0f};     // its last direction of flight (`accel`: it keeps it while hanging)
    Vec2 normal{0.0f, -1.0f}; // landed or stuck: the normal of the surface
    float speed = 0.0f;       // its launch speed
    float fall = 600.0f;      // the gravity it falls with when it must (knocked away, dropped, a mine)
    float fuse = 0.0f;        // seconds left on its fuse
    float beep = 0.0f;        // seconds to its next beep (sound only)
    float arm = 0.0f;         // a mine: seconds before it is armed
    float trigger = -1.0f;    // a mine set off: seconds before it blows (-1: not set off)
    float stuck = -1.0f;      // `sticky`: seconds it stays stuck (-1: not stuck)
    float orbit = 0.0f;       // `orbitFirst`: seconds left circling its shooter
    float angle = 0.0f;       // ... its angle around it
    float radius = 0.0f;      // ... and its distance from its middle
    float gap = 0.0f;         // `trail`: distance flown since its last patch
    float out = 0.0f;         // a boomerang: distance flown on its way out
    float reach = 0.0f;       // ... and how far it goes before it turns back (its attack's range)
    float gravity = 0.0f;     // its attack's gravity (its fragments fall with it)
    float immune = 0.0f;      // destructible: seconds before it can be hit again
    float flash = 0.0f;       // display: a hit or a parry just now (seconds left)
    int hp = 0;               // destructible: hits it still takes
    bool resting = false;     // landed: it stays where it is
    bool dropped = false;     // `sticky`: fallen off its surface; it bursts at its next impact
    bool returning = false;   // a boomerang on its way back
    bool hitOut = false;      // a boomerang: it hurt on its way out
    bool hitBack = false;     // ... and on its way back
    bool hanging = false;     // `accel` < 0: stopped, it hangs in the air
};

struct Projectile {
    Vec2 pos;
    Vec2 prevPos;
    Vec2 vel;
    float radius = 4.0f;
    float damage = 1.0f;
    DamageType type = DamageType::Projectile;
    bool fromPlayer = false;
    bool fire = false;           // simulation 52: a mount's fire (MountAttack::fire): it melts the melting crystals it hits
    float life = 3.0f;
    float age = 0.0f;
    float gravity = 0.0f;
    std::string clip = "drone_bolt";
    int pierce = 0;              // extra targets it can go through
    bool reflected = false;
    // 2.237 (« stunShooter »): parried, it stuns the enemy that fired it (`stunTarget`) this long when it hits it.
    float stunOnHit = 0.0f;
    uint32_t stunTarget = 0;
    bool alive = true;
    Color light{255, 140, 80, 255};
    float lightRadius = 26.0f;
    std::string hitEffect = "hit_spark";
    std::string hitSound;
    float knockback = 140.0f;
    float slow = 0.0f;             // see DamageInfo::slow
    float slowDuration = 0.0f;
    float stun = 0.0f;             // simulation 57: see DamageInfo::stun, poison, burn (an enemy's shot)
    float poison = 0.0f;
    float burn = 0.0f;
    float explosionRadius = 0.0f;  // > 0: explodes on impact (bombs)
    int bounces = 0;               // > 0: bounces off the scenery instead of exploding (plasma bomb)
    bool spin = false;             // drawn spinning instead of aligned with the velocity
    float homing = 0.0f;           // enemy projectiles: turn rate toward the player (rad/s)
    float homingTime = 0.0f;       // ... while age < homingTime
    // 2.50 (the dragon's « Boule de feu à nuage »): where it bursts, an enemy shot leaves a
    // burning cloud of this radius for cloudTime seconds (BossHazards::Cloud). 0 = none.
    float cloudRadius = 0.0f;
    float cloudTime = 0.0f;
    float cloudDamage = 0.0f;
    uint32_t cloudOwner = 0;
    Color cloudColor{255, 122, 46, 255};  // display only
    bool cloudInk = false;                // display only (2.53, the Kraken): a cloud of ink, not of fire
    bool cloudAsh = false;                // display only (2.56, the Phénix): a cloud of ash, embers in it
    std::vector<const void*> hitTargets;  // already damaged (piercing)
    /// An enemy shot with rules of its own (its attack's ShotRules: a fuse, a mine, bounces, a split, a boomerang…,
    /// game/enemies/EnemyProjectiles.cpp); null: a shot as before, on the usual path of GameWorld::updateProjectiles.
    std::shared_ptr<const ShotRules> rules;
    ShotState st;
    /// Raid « L'Horloger » (GameWorld::setFloors): an enemy shot's floor (its shooter's, else where it was fired), set by
    /// GameWorld::spawnProjectile; it dies when it leaves it, reaches only that floor's players. -1: a world without floors.
    int floor = -1;
    // 2.54, statistics only (never read by the simulation): set by GameWorld::spawnProjectile.
    uint32_t uid = 0;           // a serial of the run's shots
    uint32_t attackTag = 0;     // Nova's shot: the attack it belongs to (GameWorld::newAttackTag)
    uint32_t owner = 0;         // an enemy's shot: the enemy that fired it (Enemy::uid), 0 unknown
    uint8_t origin = 0;         // an enemy's shot: HurtOrigin of what fired it
    std::string attackName;     // an enemy's shot: the attack it belongs to (its name)
    // 2.129, display only (never read by the simulation): the player of a team whose step fired it (GameWorld::shakeActor),
    // -1 otherwise: its blast and its blows shake that player's view only (docs/COOP.md « Secousses »).
    int seat = -1;
};

}  // namespace cosmic
