#pragma once
// The enemy shots with rules of their own (« projectiles à comportement », ShotRules): a fuse that counts down and
// blows, bounces on walls and floors (and Nova's parry), a split into fragments, a boomerang, mines, a wave, an
// acceleration, a trail of fire, ice or poison, piercing, an orbit around their shooter first, shots Nova can
// shoot down, sticky globs. docs/ENEMY_FORMAT.md § 3.2.
//
// A shot without rules (Projectile::rules null) never comes here: it flies as before (GameWorld::updateProjectiles),
// so the runs and the digests of before are unchanged. Everything here is simulation (deterministic, 120 Hz), but
// the sounds, the particles and draw().

#include <string>

#include "engine/core/Math.h"

namespace cosmic {

class ResourceManager;

struct AttackDef;
struct Projectile;
class Enemy;
class GameWorld;
class Renderer;
class LightMap;

struct EnemyShots {
    /// The rules of attack `a` given to a shot `shooter` fires (`index` of `count` in its volley). Nothing when the
    /// attack has none (the shot stays as it was).
    static void arm(const AttackDef& a, Projectile& p, const Enemy& shooter, int index, int count);
    /// One step of a shot with rules (GameWorld::updateProjectiles, `dt` already slowed by Nova's time slow).
    static void step(GameWorld& w, Projectile& p, float dt);
    /// Nova's blow (`power` "melee", or her boomerang blade) over `area`: it knocks the fuses away, parries the shots
    /// that bounce on her attacks, hits those she can shoot down.
    static void struck(GameWorld& w, const std::string& power, const Rect& area);
    /// One of Nova's shots touching enemy shots with rules: her wave knocks and parries as her blow does; any of her
    /// shots hits those she can shoot down (true: her shot is spent).
    static bool meetPlayerShot(GameWorld& w, Projectile& shot);
    /// Display only: what a shot with rules shows over its sprite (its countdown, its blinking light, a mine's ring,
    /// a hit). `pos`: where it is drawn (interpolated); `time`: the world's time.
    static void draw(Renderer& r, ResourceManager& res, LightMap& lights, const Projectile& p, Vec2 pos, float time);
    /// Display only: the angle (degrees) its sprite is drawn at, and whether mirrored; false: as any shot (along
    /// its velocity).
    static bool spriteAngle(const Projectile& p, float& degrees, bool& flip);

private:
    struct Surface {
        Vec2 at;      // where its centre meets it
        Vec2 normal;  // away from it (a floor: {0, -1})
    };
    /// Its flight for one step: gravity, homing, then the scenery it meets (impact).
    static void fly(GameWorld& w, Projectile& p, float dt);
    static void impact(GameWorld& w, Projectile& p, const Surface& s);
    /// A bounce off the scenery (`bounces` left); false: too slow to hop off a floor again, it ends there.
    static bool bounce(GameWorld& w, Projectile& p, const Surface& s);
    /// `sticky`: it sticks where it hits (a wall, a ceiling, a floor).
    static void stick(GameWorld& w, Projectile& p, const Surface& s);
    /// A fuse meeting the scenery: it lies on a floor, slides off a wall or a ceiling.
    static void land(GameWorld& w, Projectile& p, const Surface& s);
    /// Whether something still holds it where it lies.
    static bool grounded(GameWorld& w, const Projectile& p);
    /// The players it touches (only its blast hurts for a fuse).
    static void touch(GameWorld& w, Projectile& p);
    /// Its end at `at`: a blast (`blast`: a fuse's even without explosionRadius) or its burst, its cloud, its
    /// fragments (`normal`: the surface it hit, the fragments fly away from it; none: around its flight).
    static void finish(GameWorld& w, Projectile& p, Vec2 at, bool blast, const Vec2* normal = nullptr);
    /// `split`: its fragments, plain shots (they never split again).
    static void splitInto(GameWorld& w, const Projectile& p, Vec2 at, const Vec2* normal);
    /// Nova's blow (`blow`: her melee, her blade, her wave) or another of her shots meeting it (from `from`).
    static bool hitBy(GameWorld& w, Projectile& p, Vec2 from, bool blow);
    /// A fuse knocked away by Nova's blow.
    static void knock(GameWorld& w, Projectile& p, Vec2 from);
    /// `bounceOnPlayerAttack`: parried by Nova's blow, back at its shooter (one of her shots from now on).
    static void parry(GameWorld& w, Projectile& p, Vec2 from);
    /// `shotHp`: one hit of Nova's (her blow or her shot); its last one pops it, harmless.
    static void shotDown(GameWorld& w, Projectile& p);
    /// A boomerang turning back at its reach (or against a wall).
    static void turnBack(GameWorld& w, Projectile& p);
    /// A boomerang on its way back: it flies to its shooter; false: caught (it is gone).
    static bool comeBack(GameWorld& w, Projectile& p, float dt);
    /// A mine lying on the ground: it arms, Nova near sets it off, it blows; true: it is gone.
    static bool mineStep(GameWorld& w, Projectile& p, float dt);
    /// `trail`: a patch of fire, ice or poison every `trailSpacing` pixels of its flight (BossHazards::Trail).
    static void leaveTrail(GameWorld& w, Projectile& p);
    /// `orbitFirst`: one step circling its shooter; its time up (or its shooter gone), it flies at Nova.
    static void orbitStep(GameWorld& w, Projectile& p, float dt);
};

}  // namespace cosmic
