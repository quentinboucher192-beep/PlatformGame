#pragma once
// 2.109: the runtime of the opt-in mechanics of the entities (docs/ENEMY_FORMAT.md § 2.4 to § 2.17): « Rage au
// seuil », « Compte à rebours », « Rebond », « Jumeaux liés », « Garde de face », « Mimique », « Totem », « Écho de
// Nova », « Chef de meute », « Voleur de pouvoir », « Absorbeur d'élément », « Armure cassable », « Phase », « Aura
// d'aimant » (and the egg's rage overrides, shared). Each reads its block of the definition (EnemyDefinition.h);
// an entity without any never comes here beyond a test of an empty optional: it plays exactly as before.
//
// Everything that changes how a fight goes runs in the fixed step from simulation state only (no clock, no random
// number but the world's gameplay generator, none used so far): records, replays and the TAS replay it exactly, and
// the state digest (InputFrame) carries what each active mechanic holds. Drawing reads that state, never writes it.

#include <cstdint>
#include <optional>
#include <vector>

#include "game/enemies/Enemy.h"

namespace cosmic {

class Player;
class Texture;

/// What an entity's mechanics hold while it lives (Enemy::mech()).
struct EnemyMech {
    bool started = false;      // its first step done (a fuse lit on its spawn, a totem raised)
    // « Rage au seuil »
    bool enraged = false;
    float enrageFlash = 0.0f;  // display: the flash as it enrages
    // « Compte à rebours »
    bool fuseLit = false;
    float fuseLeft = 0.0f;
    bool exploded = false;
    // « Rebond »
    Vec2 ball;                 // its velocity as a ball
    bool ballStarted = false;
    int bounces = 0;
    float stompGuard = 0.0f;   // a head just bounced on: no contact for a moment
    // « Jumeaux liés »
    uint32_t partner = 0;
    float reviveLeft = 0.0f;   // fallen: seconds before its partner raises it
    float beamGuard = 0.0f;    // the beam hurt Nova: not again for a moment
    Vec2 partnerAt;            // display: where its twin stood at the last step (the beam)
    bool beamShown = false;    // display: this one draws their beam (the first of the two in uid)
    Vec2 totemAt;              // display: its totem (the beam)
    bool totemShown = false;
    // « Garde de face »
    float shieldAngle = 0.0f;  // radians (0: toward +x)
    float blockFlash = 0.0f;   // display
    // « Mimique »
    bool disguised = false;
    float revealFlash = 0.0f;  // display
    // « Totem »
    uint32_t totem = 0;
    bool totemBroken = false;
    // stunned (a totem broken, a pack leader fallen)
    float stunLeft = 0.0f;
    // « Écho de Nova »: Nova's feet and facing at each fixed step (a ring of `delay` seconds)
    struct Sample {
        Vec2 feet;
        float facing = 1.0f;
    };
    std::vector<Sample> trail;
    size_t trailNext = 0;
    size_t trailCount = 0;
    // « Chef de meute »: fleeing for a while
    float fleeLeft = 0.0f;
    // « Armure cassable »
    int plates = 0;
    float plateHp = 0.0f;
    float plateFlash = 0.0f;   // display: a plate just broke
    // « Phase »
    float phaseClock = 0.0f;
    // « Aura d'aimant »
    float coreGuard = 0.0f;
    // « Absorbeur d'élément » (display: the green number of its last heal)
    float healShown = 0.0f;
    float healTimer = 0.0f;
    // 2.240 (simulation 50), a boss with « deathSpawn » divides instead of dying (La Mère-Brume): hidden and out of reach, it waits
    // for the last of its brood (EnemyMechanics::divides); its bar shows the brood's health over `broodTotal`.
    bool divided = false;
    bool broodSeen = false;    // a child of its brood was seen alive
    float broodTotal = 0.0f;   // the brood's health when it divided
    float broodWait = 0.0f;    // seconds since it divided (no child seen after 1 s: its real end)
};

/// The rules (EnemyMechanics.cpp, EnemyMechanicsRender.cpp). Called from Enemy at the points named below.
struct EnemyMechanics {
    static void init(Enemy& e);  // its constructor
    /// Before it senses (fixedUpdate): a mechanic that takes it over this step (disguised, a shadow, fallen, stunned).
    /// true: handled (its AI skipped this step).
    static bool takeOver(Enemy& e, GameWorld& w, float dt);
    /// After it senses (fixedUpdate): fuses, links, totems, phases, auras, its shield turning. false: it ended.
    static bool step(Enemy& e, GameWorld& w, float dt);
    /// Its movement this step: the ball of « Rebond » (true), else the usual physics (false).
    static bool move(Enemy& e, GameWorld& w, float dt);
    /// Before a blow (takeDamage): blocked or passed through (its value: what takeDamage returns), else nullopt.
    static std::optional<bool> intercept(Enemy& e, GameWorld& w, const DamageInfo& dmg);
    /// A negative damage multiplier: the blow heals it (« Absorbeur d'élément »).
    static bool absorb(Enemy& e, GameWorld& w, const DamageInfo& dmg, float mult);
    /// What of a blow reaches its health (« Armure cassable »: its plates take it first).
    static float armour(Enemy& e, GameWorld& w, const DamageInfo& dmg, float amount);
    /// It was hurt and lives: fuses lit by a blow, the rage at its threshold.
    static void afterHit(Enemy& e, GameWorld& w, const DamageInfo& dmg);
    /// Its health ran out: fallen (« Jumeaux liés ») instead of dead (true).
    static bool falls(Enemy& e, GameWorld& w);
    /// 2.240: its health ran out: a boss with « deathSpawn » divides (true), from simulation 50.
    static bool divides(Enemy& e, GameWorld& w);
    /// Its real end (Enemy::kill, before the world's rewards): its blast, its pack, a power given back, its twin.
    static void onKilled(Enemy& e, GameWorld& w);
    /// Contact: it does not hurt now (intangible, disguised, out of its body).
    static bool harmless(const Enemy& e);
    /// Contact: Nova landed on its head and bounced off it (« Rebond », bouncyTop).
    static bool stomped(Enemy& e, GameWorld& w, Player& p);
    /// A blow of `thief` reached Nova (GameWorld::damagePlayer): « Voleur de pouvoir ».
    static void stealFrom(GameWorld& w, const Enemy& thief, Player& p);
    /// Its rage (an egg's, at a threshold, a pack's): the overrides applied once to its own definition.
    static void applyRage(Enemy& e, GameWorld& w, const EggRage& r, bool heal);
    static void stun(Enemy& e, GameWorld& w, float seconds);
    static void lightFuse(Enemy& e, GameWorld& w);
    static void reveal(Enemy& e, GameWorld& w);  // a mimic shows itself
    /// What its mechanics hold now, for the state digest (InputFrame): empty for an entity without any.
    static void digest(const Enemy& e, std::vector<float>& out);
    /// Display (EnemyMechanicsRender.cpp): its tint now (phase, shadow, rage), what it shows instead of itself (a
    /// pickup), what it shows over itself (shield, plates, stun…) and over everything (countdown, beams, aura).
    static Color tint(const Enemy& e, const RenderContext& ctx, Color tint);
    static bool renderInstead(const Enemy& e, RenderContext& ctx, Vec2 feet);
    static void renderOver(const Enemy& e, RenderContext& ctx, const Texture& tex, const Rect& src, const Rect& dst, Vec2 feet, bool flip);
    static void renderTop(const Enemy& e, RenderContext& ctx);
    /// The pickup a disguise looks like: its sheet and clip (animations/pickups.json…); false: none known.
    static bool disguiseSprite(const std::string& as, std::string& animation, std::string& clip);
};

}  // namespace cosmic
