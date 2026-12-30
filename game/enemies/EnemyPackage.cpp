#include "game/enemies/EnemyPackage.h"

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

#include "engine/core/FileUtil.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/Projectile.h"
#include "packaging/Sha256.h"
#include "packaging/ZipArchive.h"

namespace cosmic {

namespace {

using namespace enemyformat;

// ------------------------------------------------------------------ the rules, as data

enum class T { Number, Int, Bool, String, Enum, Ref, Enemy, Color, Vec2, Object, List, Map, Clip, AttackId, Path };

/// One field of an object of the format: its type, its range (numbers; a text's length; a list's size; a
/// [x, y]'s values), its default (documentation) and what it names.
struct F {
    const char* key;
    T type;
    double min = 0, max = 0;
    const char* sub = "";  // Enum / Ref / Map: the list; Object / List: the object or item type
    bool required = false;
    bool empty = false;    // Ref / Enemy / Clip / Color / Path: "" allowed (none)
    const char* def = "";  // documentation
};

constexpr double kDist = 5000.0;

const std::vector<F>& enemyFields() {
    static const std::vector<F> f = {
        {"format", T::String, 12, 12, "", true, false, "cosmic.enemy"},
        {"id", T::String, kIdMin, kIdMax, "", true, false, ""},
        {"name", T::String, 1, 80, "", true, false, ""},
        {"description", T::String, 0, 600, "", false, false, "\"\""},
        {"family", T::Enum, 0, 0, "family", false, false, "ground"},
        {"animation", T::Path, 1, 160, "", true, false, ""},
        {"size", T::Vec2, 2, 400, "", false, false, "[14, 10]"},
        {"scale", T::Number, 0.25, 4, "", false, false, "1"},
        {"hp", T::Number, 1, 10000, "", false, false, "2"},
        {"contactDamage", T::Number, 0, 50, "", false, false, "1"},
        {"speed", T::Number, 0, 1000, "", false, false, "40"},
        {"chaseSpeedMultiplier", T::Number, 0.1, 5, "", false, false, "1.6"},
        {"flying", T::Bool, 0, 0, "", false, false, "false"},
        {"knockbackResist", T::Number, 0, 1, "", false, false, "0"},
        {"detectionRange", T::Number, 0, kDist, "", false, false, "140"},
        {"attackRange", T::Number, 0, kDist, "", false, false, "28"},
        {"loseRange", T::Number, 0, 2 * kDist, "", false, false, "260"},
        {"needsLineOfSight", T::Bool, 0, 0, "", false, false, "true"},
        {"movement", T::Enum, 0, 0, "movement", false, false, "patrol"},
        {"reaction", T::Enum, 0, 0, "reaction", false, false, "chase"},
        {"fleeHealthRatio", T::Number, 0, 1, "", false, false, "0"},
        {"fleeMaxDistance", T::Number, 16, 480, "", false, false, "88"},
        {"preferredDistance", T::Number, 0, kDist, "", false, false, "110"},
        {"hopVelocity", T::Number, 0, 2000, "", false, false, "220"},
        {"attacks", T::List, 0, 48, "attack", false, false, "[]"},
        {"powers", T::Object, 0, 0, "powers", false, false, "{}"},
        {"damageMultipliers", T::Map, -4, 10, "damageType", false, false, "{}"},
        {"rewards", T::Object, 0, 0, "rewards", false, false, "{}"},
        {"deathSpawn", T::Object, 0, 0, "deathSpawn", false, false, ""},
        {"egg", T::Object, 0, 0, "egg", false, false, ""},
        // 2.109: the other opt-in mechanics (§ 2.4 to § 2.17)
        {"enrage", T::Object, 0, 0, "enrage", false, false, ""},
        {"fuse", T::Object, 0, 0, "fuse", false, false, ""},
        {"bounce", T::Object, 0, 0, "bounce", false, false, ""},
        {"link", T::Object, 0, 0, "link", false, false, ""},
        {"frontShield", T::Object, 0, 0, "frontShield", false, false, ""},
        {"disguise", T::Object, 0, 0, "disguise", false, false, ""},
        {"totem", T::Object, 0, 0, "totem", false, false, ""},
        {"shadow", T::Object, 0, 0, "shadow", false, false, ""},
        {"packLeader", T::Object, 0, 0, "packLeader", false, false, ""},
        {"packId", T::String, 0, 40, "", false, false, "\"\""},
        {"stealPower", T::Object, 0, 0, "stealPower", false, false, ""},
        {"armorPlates", T::Object, 0, 0, "armorPlates", false, false, ""},
        {"phase", T::Object, 0, 0, "phaseCycle", false, false, ""},  // (its schema: "phase" is a boss phase's)
        {"pullAura", T::Object, 0, 0, "pullAura", false, false, ""},
        {"mount", T::Object, 0, 0, "mount", false, false, ""},  // 2.155, « Domptable » (§ 2.18)
        {"light", T::Object, 0, 0, "light", false, false, "{}"},
        {"tint", T::Color, 0, 0, "", false, false, "#ffffff"},
        {"variantOf", T::Enemy, 0, 0, "", false, true, "\"\""},
        {"outremonde", T::String, 0, 40, "", false, false, "\"\""},  // its region of L'Outremonde: kept, unlike « raid » (the editors open these natives)
        {"bossKind", T::String, 0, 40, "", false, false, "\"\""},  // display only (the bestiary of L'Outremonde): accepted, read by no rule
        {"elderOf", T::String, 0, 40, "", false, false, "\"\""},   // (a text, not a reference: a package need not carry the species)
        {"sounds", T::Object, 0, 0, "sounds", false, false, "{}"},
        {"boss", T::Object, 0, 0, "boss", false, false, ""},
    };
    return f;
}

const std::vector<F>& attackFields() {
    static const std::vector<F> f = {
        {"id", T::String, 1, 40, "", true, false, "attack"},
        {"name", T::String, 1, 80, "", false, false, "= id"},
        {"type", T::Enum, 0, 0, "attackType", false, false, "melee"},
        {"damage", T::Number, 0, 50, "", false, false, "1"},
        {"range", T::Number, 0, kDist, "", false, false, "28"},
        {"minRange", T::Number, 0, kDist, "", false, false, "0"},
        {"telegraph", T::Number, 0, 10, "", false, false, "0.5"},
        {"active", T::Number, 0, 10, "", false, false, "0.2"},
        {"recover", T::Number, 0, 10, "", false, false, "0.5"},
        {"cooldown", T::Number, 0, 60, "", false, false, "1.5"},
        {"weight", T::Number, 0.01, 100, "", false, false, "1"},
        {"outremondeDes", T::Int, 0, 4, "", false, false, "0"},  // 2.222: the band of distance it opens at
        {"telegraphAnim", T::Clip, 0, 0, "", false, false, "telegraph"},
        {"attackAnim", T::Clip, 0, 0, "", false, false, "attack"},
        {"knockback", T::Number, 0, 3000, "", false, false, "170"},
        {"sound", T::Ref, 0, 0, "sound", false, true, "\"\""},
        {"telegraphSound", T::Ref, 0, 0, "sound", false, true, "sounds/enemy_telegraph.wav"},
        {"projectile", T::Ref, 0, 0, "projectile", false, false, "drone_bolt"},
        {"projectileSpeed", T::Number, 0, 3000, "", false, false, "160"},
        {"count", T::Int, 1, 24, "", false, false, "1"},
        {"spread", T::Number, -360, 360, "", false, false, "0"},
        {"gravity", T::Number, -3000, 3000, "", false, false, "0"},
        {"projectileRadius", T::Number, 0, 40, "", false, false, "0"},
        {"explosionRadius", T::Number, 0, 200, "", false, false, "0"},
        {"hitEffect", T::Ref, 0, 0, "effect", false, true, "\"\""},
        {"rainHeight", T::Number, 40, 800, "", false, false, "220"},
        {"warningEffect", T::Ref, 0, 0, "effect", false, false, "eruption_warning_fire"},
        {"eruptionEffect", T::Ref, 0, 0, "effect", false, false, "eruption_fire"},
        {"origin", T::Vec2, -1000, 1000, "", false, false, ""},
        {"slow", T::Number, 0, 1, "", false, false, "0"},
        {"slowDuration", T::Number, 0, 10, "", false, false, "0"},
        {"stun", T::Number, 0, 5, "", false, false, "0"},
        {"poison", T::Number, 0, 12, "", false, false, "0"},
        {"burn", T::Number, 0, 6, "", false, false, "0"},
        {"quake", T::Bool, 0, 0, "", false, false, "false"},
        {"lungeSpeed", T::Number, 0, 3000, "", false, false, "260"},
        {"summonId", T::Enemy, 0, 0, "", false, false, "glowmite"},
        {"summonCount", T::Int, 1, 8, "", false, false, "2"},
        {"maxSummoned", T::Int, 1, 16, "", false, false, "4"},
        {"laserLength", T::Number, 0, kDist, "", false, false, "320"},
        {"sweepDegrees", T::Number, -360, 360, "", false, false, "0"},
        {"color", T::Color, 0, 0, "", false, false, "#ff4d6d"},
        {"beamTexture", T::Ref, 0, 0, "beam", false, true, "\"\""},
        {"beamWidth", T::Number, 4, 48, "", false, false, "14"},
        {"lead", T::Number, 0, 1, "", false, false, "0"},
        {"bursts", T::Int, 1, 8, "", false, false, "1"},
        {"burstInterval", T::Number, 0.05, 3, "", false, false, "0.3"},
        {"homing", T::Number, 0, 12, "", false, false, "0"},
        {"homingTime", T::Number, 0, 6, "", false, false, "1.2"},
        {"stagger", T::Number, 0, 1, "", false, false, "0"},
        {"leapTime", T::Number, 0.3, 2, "", false, false, "0.8"},
        {"duration", T::Number, 0, 60, "", false, false, "0"},
        {"pull", T::Number, 0, 140, "", false, false, "0"},
        {"radius", T::Number, 0, 600, "", false, false, "0"},
        {"height", T::Number, 0, 600, "", false, false, "0"},
        {"bounces", T::Int, 0, 6, "", false, false, "0"},
        {"arms", T::Int, 0, 8, "", false, false, "0"},
        {"grip", T::Number, 0, 1, "", false, false, "0"},
        {"look", T::Enum, 0, 0, "look", false, true, "\"\""},
        {"vulnerability", T::Number, 0, 4, "", false, false, "0"},
        {"armor", T::Number, 0, 1, "", false, false, "0"},
        {"curse", T::Number, 0, 1, "", false, false, "0"},
        // Projectiles à comportement (ShotRules, docs/ENEMY_FORMAT.md § 3.2): the shots of the projectile types.
        {"fuse", T::Number, 0, 10, "", false, false, "0"},
        {"bounceSpeed", T::Number, 0.1, 1.5, "", false, false, "1"},
        {"bounceDamping", T::Number, 0, 1, "", false, false, "0"},
        {"bounceOnPlayerAttack", T::Bool, 0, 0, "", false, false, "false"},
        {"stunShooter", T::Number, 0, 10, "", false, false, "0"},
        {"split", T::Int, 0, 12, "", false, false, "0"},
        {"splitSpread", T::Number, 0, 360, "", false, false, "0"},
        {"splitSpeed", T::Number, 0, 3000, "", false, false, "0"},
        {"splitProjectile", T::Ref, 0, 0, "projectile", false, true, "\"\""},
        {"splitDamage", T::Number, 0, 50, "", false, false, "0"},
        {"boomerang", T::Bool, 0, 0, "", false, false, "false"},
        {"mine", T::Bool, 0, 0, "", false, false, "false"},
        {"armSeconds", T::Number, 0, 10, "", false, false, "1"},
        {"triggerRadius", T::Number, 8, 200, "", false, false, "32"},
        {"wave", T::Number, 0, 200, "", false, false, "0"},
        {"waveFrequency", T::Number, 0, 10, "", false, false, "0"},
        {"accel", T::Number, -3000, 3000, "", false, false, "0"},
        {"maxSpeed", T::Number, 0, 3000, "", false, false, "0"},
        {"trail", T::Enum, 0, 0, "trail", false, true, "\"\""},
        {"trailDuration", T::Number, 0, 10, "", false, false, "0"},
        {"trailSpacing", T::Number, 0, 200, "", false, false, "0"},
        {"trailDamage", T::Number, 0, 50, "", false, false, "1"},
        {"pierce", T::Int, 0, 8, "", false, false, "0"},
        {"pierceWalls", T::Bool, 0, 0, "", false, false, "false"},
        {"orbitFirst", T::Number, 0, 10, "", false, false, "0"},
        {"orbitRadius", T::Number, 0, 300, "", false, false, "0"},
        {"shotHp", T::Int, 0, 3, "", false, false, "0"},
        {"sticky", T::Number, 0, 10, "", false, false, "0"},
    };
    return f;
}

const std::vector<F>& phaseFields() {
    static const std::vector<F> f = {
        {"name", T::String, 0, 80, "", false, false, "Phase"},
        {"hpThreshold", T::Number, 0, 1, "", false, false, "1"},
        {"attacks", T::List, 0, 48, "attackId", false, false, "[]"},
        {"speedMultiplier", T::Number, 0.2, 4, "", false, false, "1"},
        {"cooldownMultiplier", T::Number, 0.1, 4, "", false, false, "1"},
        {"enterText", T::String, 0, 200, "", false, false, "\"\""},
        {"summonOnEnter", T::Bool, 0, 0, "", false, false, "false"},
        {"combo", T::Int, 1, 5, "", false, false, "1"},
        {"telegraphMultiplier", T::Number, 0.4, 2, "", false, false, "1"},
        {"enrageTime", T::Number, 0, 3600, "", false, false, "0"},
        {"animation", T::Path, 0, 160, "", false, true, "\"\""},
        {"lightColor", T::Color, 0, 0, "", false, false, ""},
        {"enterSound", T::Ref, 0, 0, "sound", false, true, "\"\""},
        {"rebirth", T::Number, 0, 1, "", false, false, "0"},
        {"ashes", T::Bool, 0, 0, "", false, false, "false"},
        {"phylactery", T::Enemy, 0, 0, "", false, true, "\"\""},
        {"heat", T::Number, 0, 1, "", false, false, "0"},
        {"stall", T::Enemy, 0, 0, "", false, true, "\"\""},
    };
    return f;
}

const std::map<std::string, std::vector<F>>& objects() {
    static const std::map<std::string, std::vector<F>> o = {
        {"enemy", enemyFields()},
        {"attack", attackFields()},
        {"phase", phaseFields()},
        {"powers",
         {{"teleport", T::Object, 0, 0, "teleport", false, false, ""},
          {"defend", T::Object, 0, 0, "defend", false, false, ""},
          {"reinforcements", T::Object, 0, 0, "reinforcements", false, false, ""}}},
        {"teleport",
         {{"enabled", T::Bool, 0, 0, "", false, false, "false"},
          {"cooldown", T::Number, 0.1, 60, "", false, false, "4"},
          {"range", T::Number, 0, 2000, "", false, false, "110"}}},
        {"defend",
         {{"enabled", T::Bool, 0, 0, "", false, false, "false"},
          {"duration", T::Number, 0, 10, "", false, false, "1.2"},
          {"cooldown", T::Number, 0, 60, "", false, false, "3.5"}}},
        {"reinforcements", {{"enabled", T::Bool, 0, 0, "", false, false, "false"}, {"radius", T::Number, 0, 2000, "", false, false, "220"}}},
        {"rewards", {{"score", T::Int, 0, 100000, "", false, false, "100"}, {"drops", T::List, 0, 8, "drop", false, false, "[]"}}},
        {"drop", {{"type", T::Enum, 0, 0, "drop", true, false, "energy_orb"}, {"chance", T::Number, 0, 1, "", false, false, "0.5"}}},
        {"deathSpawn", {{"id", T::Enemy, 0, 0, "", true, false, ""}, {"count", T::Int, 0, 6, "", false, false, "2"}}},
        // 2.107, « L'œuf » (EnemyEgg): at its first death, an egg that hatches into its rage unless broken in time.
        {"egg",
         {{"hatchSeconds", T::Number, 1, 60, "", false, false, "6"},
          {"hp", T::Number, 1, 10000, "", false, false, "3"},
          {"anim", T::Clip, 0, 0, "", false, false, "egg"},
          {"size", T::Vec2, 2, 400, "", false, false, "[10, 12]"},
          {"rageId", T::Enemy, 0, 0, "", false, true, "\"\""},
          {"rage", T::Object, 0, 0, "rage", false, false, "{}"}}},
        {"rage",
         {{"hp", T::Number, 0, 10000, "", false, false, "0"},
          {"speedMultiplier", T::Number, 0.2, 4, "", false, false, "1"},
          {"damageMultiplier", T::Number, 0, 4, "", false, false, "1"},
          {"cooldownMultiplier", T::Number, 0.1, 4, "", false, false, "1"},
          {"scaleMultiplier", T::Number, 0.5, 2, "", false, false, "1"},
          {"tint", T::Color, 0, 0, "", false, false, "#ffffff"},
          {"light", T::Object, 0, 0, "light", false, false, ""},
          {"score", T::Int, 0, 100000, "", false, false, "= rewards.score"},
          {"anim", T::Clip, 0, 0, "", false, false, "rage"}}},
        // 2.109
        {"enrage",
         {{"hpRatio", T::Number, 0.01, 0.99, "", false, false, "0.3"},
          {"speedMultiplier", T::Number, 0.2, 4, "", false, false, "1"},
          {"damageMultiplier", T::Number, 0, 4, "", false, false, "1"},
          {"cooldownMultiplier", T::Number, 0.1, 4, "", false, false, "1"},
          {"scaleMultiplier", T::Number, 0.5, 2, "", false, false, "1"},
          {"tint", T::Color, 0, 0, "", false, false, "#ff9080"},
          {"light", T::Object, 0, 0, "light", false, false, ""},
          {"score", T::Int, 0, 100000, "", false, false, "= rewards.score"},
          {"anim", T::Clip, 0, 0, "", false, false, "rage"}}},
        {"fuse",
         {{"seconds", T::Number, 0.5, 60, "", false, false, "3"},
          {"trigger", T::Enum, 0, 0, "fuseTrigger", false, false, "sight"},
          {"radius", T::Number, 8, 400, "", false, false, "48"},
          {"damage", T::Number, 0, 50, "", false, false, "2"},
          {"knockback", T::Number, 0, 3000, "", false, false, "280"},
          {"effect", T::Ref, 0, 0, "effect", false, false, "explosion"},
          {"sound", T::Ref, 0, 0, "sound", false, true, "sounds/bomb_explode.wav"},
          {"beep", T::Ref, 0, 0, "sound", false, true, "sounds/timer_tick.wav"},
          {"resetOnHit", T::Bool, 0, 0, "", false, false, "false"},
          {"defuseByKill", T::Bool, 0, 0, "", false, false, "false"},
          {"chain", T::Bool, 0, 0, "", false, false, "false"}}},
        {"bounce",
         {{"angle", T::Number, 5, 85, "", false, false, "45"},
          {"gain", T::Number, 0, 200, "", false, false, "0"},
          {"maxSpeed", T::Number, 0, 1000, "", false, false, "0"},
          {"bouncyTop", T::Bool, 0, 0, "", false, false, "false"},
          {"boost", T::Number, 100, 900, "", false, false, "360"}}},
        {"link",
         {{"reviveSeconds", T::Number, 0.5, 60, "", false, false, "4"},
          {"beamDamage", T::Number, 0, 50, "", false, false, "0"},
          {"beamColor", T::Color, 0, 0, "", false, false, "#96e6ff"},
          {"range", T::Number, 32, 4000, "", false, false, "480"}}},
        {"frontShield",
         {{"angle", T::Number, 10, 300, "", false, false, "120"},
          {"turnSpeed", T::Number, 0.1, 30, "", false, false, "2.5"},
          {"sound", T::Ref, 0, 0, "sound", false, true, "sounds/shield_block.wav"}}},
        {"disguise",
         {{"as", T::Enum, 0, 0, "pickup", false, false, "shard"},
          {"revealRange", T::Number, 4, 400, "", false, false, "40"},
          {"anim", T::Clip, 0, 0, "", false, false, "reveal"}}},
        {"totem",
         {{"id", T::Enemy, 0, 0, "", true, false, ""},
          {"offset", T::Vec2, -1000, 1000, "", false, false, "[-40, 0]"},
          {"stun", T::Number, 0, 30, "", false, false, "2"},
          {"beamColor", T::Color, 0, 0, "", false, false, "#78ffaa"}}},
        {"shadow", {{"delay", T::Number, 0.2, 10, "", false, false, "1.5"}, {"destructible", T::Bool, 0, 0, "", false, false, "true"}}},
        {"packLeader",
         {{"packId", T::String, 1, 40, "", true, false, ""},
          {"effect", T::Enum, 0, 0, "packEffect", false, false, "flee"},
          {"seconds", T::Number, 0.5, 60, "", false, false, "5"}}},
        {"stealPower", {{"seconds", T::Number, 0.5, 60, "", false, false, "6"}}},
        {"armorPlates",
         {{"plates", T::Int, 1, 12, "", false, false, "3"},
          {"plateHp", T::Number, 0.1, 1000, "", false, false, "2"},
          {"weakBack", T::Bool, 0, 0, "", false, false, "false"}}},
        {"phaseCycle",
         {{"phaseSeconds", T::Number, 0.1, 60, "", false, false, "1.5"},
          {"cycleSeconds", T::Number, 0.5, 60, "", false, false, "5"},
          {"telegraph", T::Number, 0, 5, "", false, false, "0.5"}}},
        {"pullAura",
         {{"radius", T::Number, 8, 1000, "", false, false, "120"},
          {"strength", T::Number, -140, 140, "", false, false, "50"},
          {"coreRadius", T::Number, 0, 400, "", false, false, "0"},
          {"coreDamage", T::Number, 0, 50, "", false, false, "1"}}},
        {"mount",
         {{"kind", T::Enum, 0, 0, "mountKind", false, false, "runner"},
          {"tameRatio", T::Number, 0.05, 1, "", false, false, "0.35"},
          {"hp", T::Number, 1, 1000, "", false, false, "6"},
          {"speed", T::Number, 0.5, 3, "", false, false, "1.3"},
          {"jump", T::Number, 0.5, 2, "", false, false, "1.15"},
          {"stamina", T::Number, 10, 1000, "", false, false, "100"},
          {"staminaRegen", T::Number, 0, 1000, "", false, false, "35"},
          {"effortCost", T::Number, 0, 1000, "", false, false, "30"},
          {"effortSpeed", T::Number, 20, 600, "", false, false, "170"},
          {"seat", T::Number, 0, 1, "", false, false, "0.45"},
          {"accel", T::Number, 0.5, 2, "", false, false, "1"},
          {"weight", T::Number, 0.5, 2, "", false, false, "1"},
          {"glide", T::Number, 0.5, 2, "", false, false, "1"},
          {"lava", T::Bool, 0, 0, "", false, false, "false"},
          {"current", T::Number, 0, 1, "", false, false, "1"},
          {"surf", T::Bool, 0, 0, "", false, false, "false"},
          {"dive", T::Bool, 0, 0, "", false, false, "false"},
          {"attacks", T::List, 0, 4, "mountAttack", false, false, "[]"}}},
        {"mountAttack",
         {{"name", T::String, 1, 80, "", false, false, "Morsure"},
          {"kind", T::Enum, 0, 0, "mountAttackKind", false, false, "bite"},
          {"damage", T::Number, 0, 50, "", false, false, "2"},
          {"stamina", T::Number, 0, 1000, "", false, false, "10"},
          {"cooldown", T::Number, 0.05, 30, "", false, false, "0.5"},
          {"range", T::Number, 4, 600, "", false, false, "28"},
          {"speed", T::Number, 20, 1200, "", false, false, "260"},
          {"count", T::Int, 1, 7, "", false, false, "1"},
          {"spread", T::Number, 0, 90, "", false, false, "12"},
          {"projectile", T::Ref, 0, 0, "projectile", false, false, "fireball"},
          {"effect", T::Ref, 0, 0, "effect", false, false, "hit_spark"},
          {"sound", T::Ref, 0, 0, "sound", false, true, "sounds/slash.wav"},
          {"fire", T::Bool, 0, 0, "", false, false, "false"}}},
        {"light", {{"color", T::Color, 0, 0, "", false, false, "#ff4d6d"}, {"radius", T::Number, 0, 1000, "", false, false, "30"}}},
        {"sounds",
         {{"hurt", T::Ref, 0, 0, "sound", false, true, "sounds/enemy_hurt.wav"},
          {"death", T::Ref, 0, 0, "sound", false, true, "sounds/enemy_death.wav"},
          {"alert", T::Ref, 0, 0, "sound", false, true, "sounds/enemy_alert.wav"}}},
        {"boss",
         {{"title", T::String, 0, 80, "", false, false, "= name"},
          {"phases", T::List, 0, 8, "phase", false, false, "[]"},
          {"enrageTime", T::Number, 0, 3600, "", false, false, "0"},
          {"barIcon", T::Enum, 0, 0, "barIcon", false, false, "portrait"},
          {"barColor", T::Color, 0, 0, "", false, true, "\"\""},
          {"darkPhase", T::Int, 0, 8, "", false, false, "0"},
          {"finalAttacks", T::List, 0, 12, "attackId", false, false, "[]"},
          {"finalText", T::String, 0, 200, "", false, false, "\"\""}}},
    };
    return o;
}

struct EnumValue {
    std::string id, label;
};

const std::map<std::string, std::vector<EnumValue>>& enums() {
    static const std::map<std::string, std::vector<EnumValue>> e = [] {
        std::map<std::string, std::vector<EnumValue>> m;
        for (int i = 0; i < static_cast<int>(EnemyFamily::Count); ++i)
            m["family"].push_back({familyId(static_cast<EnemyFamily>(i)), familyLabel(static_cast<EnemyFamily>(i))});
        for (int i = 0; i < static_cast<int>(MovementType::Count); ++i)
            m["movement"].push_back({movementId(static_cast<MovementType>(i)), movementLabel(static_cast<MovementType>(i))});
        for (int i = 0; i < static_cast<int>(ReactionType::Count); ++i)
            m["reaction"].push_back({reactionId(static_cast<ReactionType>(i)), reactionLabel(static_cast<ReactionType>(i))});
        for (int i = 0; i < static_cast<int>(AttackType::Count); ++i)
            m["attackType"].push_back({attackTypeId(static_cast<AttackType>(i)), attackTypeLabel(static_cast<AttackType>(i))});
        for (int i = 0; i < static_cast<int>(DamageType::Count); ++i)
            m["damageType"].push_back({damageTypeId(static_cast<DamageType>(i)), damageTypeLabel(static_cast<DamageType>(i))});
        m["drop"] = {{"energy_orb", "Orbe d'énergie"}, {"health_orb", "Orbe de vie"}, {"shard", "Éclat"}};
        m["barIcon"] = {{"portrait", "Portrait (son sprite)"}, {"crown", "Couronne"}, {"skull", "Crâne"},     {"flame", "Flamme"},
                        {"snowflake", "Flocon"},             {"eye", "Œil"},         {"star", "Étoile"}};
        // 2.109: the values of the opt-in mechanics
        m["fuseTrigger"] = {{"spawn", "Dès son apparition"}, {"sight", "Quand il voit Nova"}, {"hit", "Quand il est touché"}};
        m["pickup"] = {{"shard", "Éclat"}, {"health_orb", "Orbe de vie"}, {"energy_orb", "Orbe d'énergie"}};
        m["packEffect"] = {{"flee", "Fuient"}, {"enrage", "Enragent"}, {"stun", "Étourdis"}};
        m["look"] = {{"plasma", "Plasma stellaire (Flood)"}, {"star", "Lumière d'étoile (Cage)"}, {"tide", "Eau sombre (Flood)"},
                     {"tentacle", "Tentacules (Cage)"},      {"ink", "Encre (CloudShot, Perch)"},  {"ash", "Cendre (CloudShot)"},
                     {"bone", "Os (Cage)"},                {"acid", "Acide (Flood)"}};
        m["trail"] = {{"fire", "Feu"}, {"ice", "Glace (ralentit)"}, {"poison", "Poison (sauts alourdis)"}, {"shock", "Foudre"}};
        // 2.155: « Domptable »
        for (int i = 0; i < static_cast<int>(MountKind::Count); ++i)
            m["mountKind"].push_back({mountKindId(static_cast<MountKind>(i)), mountKindLabel(static_cast<MountKind>(i))});
        for (const char* k : {"bite", "breath", "charge", "stomp"}) m["mountAttackKind"].push_back({k, mountAttackKindLabel(k)});
        return m;
    }();
    return e;
}

const char* typeName(T t) {
    switch (t) {
        case T::Number: return "number";
        case T::Int: return "int";
        case T::Bool: return "bool";
        case T::String: return "string";
        case T::Enum: return "enum";
        case T::Ref: return "ref";
        case T::Enemy: return "enemy";
        case T::Color: return "color";
        case T::Vec2: return "vec2";
        case T::Object: return "object";
        case T::List: return "list";
        case T::Map: return "map";
        case T::Clip: return "clip";
        case T::AttackId: return "attackId";
        case T::Path: return "path";
    }
    return "";
}

// ------------------------------------------------------------------ helpers

std::string num(double v) {
    char b[48];
    if (std::abs(v - std::round(v)) < 1e-9) std::snprintf(b, sizeof b, "%.0f", v);
    else std::snprintf(b, sizeof b, "%g", v);
    std::string s = b;
    std::replace(s.begin(), s.end(), '.', ',');  // French: the dictionary writes it the English way
    return s;
}

std::string shown(const Json& v) {
    std::string s = v.is_string() ? v.get<std::string>() : v.dump();
    if (s.size() > 48) s = s.substr(0, 45) + "…";
    return s;
}

bool isHexColor(const std::string& s) {
    if (s.size() != 7 && s.size() != 9) return false;
    if (s[0] != '#') return false;
    return std::all_of(s.begin() + 1, s.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); });
}

bool isClipName(const std::string& s) {
    return !s.empty() && s.size() <= 32 && std::all_of(s.begin(), s.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; });
}

bool isAttackIdText(const std::string& s) {
    return !s.empty() && s.size() <= 40 &&
           std::all_of(s.begin(), s.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'; });
}

/// A relative asset path of the game ("animations/x.json"): letters, digits, _ - . /, no "..".
bool isAssetPath(const std::string& s, const char* ext) {
    if (s.empty() || s.size() > 160 || s.find("..") != std::string::npos || s.front() == '/') return false;
    if (!std::all_of(s.begin(), s.end(), [](char c) {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.' || c == '/';
        }))
        return false;
    const std::string e = ext;
    return s.size() > e.size() && s.compare(s.size() - e.size(), e.size(), e) == 0;
}

bool isNumber(const Json& v) { return v.is_number() && !v.is_boolean(); }
size_t utf8Length(const std::string& s) {
    size_t n = 0;
    for (unsigned char c : s)
        if ((c & 0xC0) != 0x80) ++n;
    return n;
}
bool isIntegral(const Json& v) {
    if (v.is_number_integer() || v.is_number_unsigned()) return true;
    if (!v.is_number_float()) return false;
    const double d = v.get<double>();
    return std::isfinite(d) && std::abs(d - std::round(d)) < 1e-9 && std::abs(d) < 1e9;
}

int lineAt(const std::string& text, size_t byte) {
    int line = 1;
    for (size_t i = 0; i < byte && i < text.size(); ++i)
        if (text[i] == '\n') ++line;
    return line;
}

/// The text parsed as JSON, or a problem with the line where it fails.
std::optional<Json> parseWithLine(const std::string& text, const char* file, EnemyCheck& out) {
    try {
        return Json::parse(text);
    } catch (const Json::parse_error& e) {
        std::string what = e.what();
        // "[json.exception.parse_error.101] parse error at line 3, column 5: syntax error ... - unexpected '}'; expected ..."
        std::string detail;
        if (size_t p = what.find("unexpected"); p != std::string::npos) detail = what.substr(p);
        if (detail.size() > 90) detail = detail.substr(0, 87) + "…";
        {
            // The parser's own words, left as they are (English).
            out.add(file, detail.empty() ? std::string("JSON invalide") : "JSON invalide (" + detail + ")", lineAt(text, e.byte > 0 ? e.byte - 1 : 0));
        }
        return std::nullopt;
    } catch (const std::exception&) {
        out.add(file, "JSON invalide");
        return std::nullopt;
    }
}

// ------------------------------------------------------------------ the walker

struct Walk {
    const EnemyRefs& refs;
    EnemyCheck& out;
    const char* file;
    std::map<std::string, int> lines;
    std::string selfId;
    std::vector<std::pair<std::string, std::string>> attackRefs;  // path, id named by a phase / finalAttacks
    std::vector<std::pair<std::string, std::string>> clips;       // path, clip named by an attack

    int line(const std::string& path) const {
        // The value's line, else its parent's (a field missing: the object's).
        std::string p = path;
        for (;;) {
            if (auto it = lines.find(p); it != lines.end()) return it->second;
            if (p.empty()) return 0;
            size_t cut = p.find_last_of(".[");
            p = cut == std::string::npos ? std::string() : p.substr(0, cut);
        }
    }
    void bad(const std::string& path, const std::string& text) { out.add(file, (path.empty() ? std::string() : path + " : ") + text, line(path)); }

    void object(const Json& j, const std::string& name, const std::string& path) {
        if (!j.is_object()) return bad(path, "objet attendu");
        const auto& fields = objects().at(name);
        for (const auto& [k, v] : j.items()) {
            const std::string p = path.empty() ? k : path + "." + k;
            auto it = std::find_if(fields.begin(), fields.end(), [&](const F& f) { return k == f.key; });
            if (it == fields.end()) {
                bad(p, "champ inconnu");
                continue;
            }
            value(v, *it, p);
        }
        for (const F& f : fields)
            if (f.required && !j.contains(f.key)) bad(path.empty() ? std::string(f.key) : path + "." + f.key, "champ obligatoire manquant");
    }

    void range(double v, const F& f, const std::string& p) {
        if (v < f.min - 1e-9 || v > f.max + 1e-9) bad(p, num(v) + " hors de [" + num(f.min) + " ; " + num(f.max) + "]");
    }

    void value(const Json& v, const F& f, const std::string& p) {
        switch (f.type) {
            case T::Number:
                if (!isNumber(v)) return bad(p, "nombre attendu");
                return range(v.get<double>(), f, p);
            case T::Int:
                if (!isNumber(v) || !isIntegral(v)) return bad(p, "nombre entier attendu");
                return range(v.get<double>(), f, p);
            case T::Bool:
                if (!v.is_boolean()) bad(p, "true ou false attendu");
                return;
            case T::String: {
                if (!v.is_string()) return bad(p, "texte attendu");
                const size_t n = utf8Length(v.get<std::string>());
                if (n < f.min || n > f.max) bad(p, "texte de " + num(f.min) + " à " + num(f.max) + " caractères attendu");
                return;
            }
            case T::Enum: {
                if (!v.is_string()) return bad(p, "texte attendu");
                const std::string s = v.get<std::string>();
                if (s.empty() && f.empty) return;
                const auto& list = enums().at(f.sub);
                if (std::none_of(list.begin(), list.end(), [&](const EnumValue& e) { return e.id == s; })) {
                    std::string known;
                    for (size_t i = 0; i < list.size() && i < 8; ++i) known += (i ? ", " : "") + list[i].id;
                    if (list.size() > 8) known += ", …";
                    bad(p, "valeur « " + shown(v) + " » inconnue (" + known + ")");
                }
                return;
            }
            case T::Ref: {
                if (!v.is_string()) return bad(p, "texte attendu");
                const std::string s = v.get<std::string>();
                if (s.empty()) {
                    if (!f.empty) bad(p, "nom vide");
                    return;
                }
                const std::string sub = f.sub;
                const std::set<std::string>& set = sub == "sound" ? refs.sounds : sub == "projectile" ? refs.projectiles : sub == "beam" ? refs.beams : refs.effects;
                if (!set.count(s)) {
                    const char* what = sub == "sound" ? "son" : sub == "projectile" ? "projectile" : sub == "beam" ? "texture de rayon" : "effet";
                    bad(p, std::string(what) + " « " + shown(v) + " » introuvable dans le jeu");
                }
                return;
            }
            case T::Enemy: {
                if (!v.is_string()) return bad(p, "texte attendu");
                const std::string s = v.get<std::string>();
                if (s.empty()) {
                    if (!f.empty) bad(p, "identifiant vide");
                    return;
                }
                if (s != selfId && !refs.enemies.count(s)) bad(p, "entité « " + shown(v) + " » inconnue");
                return;
            }
            case T::Color:
                if (!v.is_string() || (!(f.empty && v.get<std::string>().empty()) && !isHexColor(v.get<std::string>())))
                    bad(p, "couleur #rrggbb ou #rrggbbaa attendue");
                return;
            case T::Vec2:
                if (!v.is_array() || v.size() != 2 || !isNumber(v[0]) || !isNumber(v[1])) return bad(p, "[x, y] attendu");
                range(v[0].get<double>(), f, p + "[0]");
                range(v[1].get<double>(), f, p + "[1]");
                return;
            case T::Object:
                return object(v, f.sub, p);
            case T::List: {
                if (!v.is_array()) return bad(p, "liste attendue");
                if (v.size() > f.max) bad(p, std::to_string(v.size()) + " éléments (au plus " + num(f.max) + ")");
                const std::string sub = f.sub;
                for (size_t i = 0; i < v.size() && i < 64; ++i) {
                    const std::string q = p + "[" + std::to_string(i) + "]";
                    if (sub == "attackId") {
                        if (!v[i].is_string()) bad(q, "identifiant d'attaque attendu");
                        else attackRefs.push_back({q, v[i].get<std::string>()});
                    } else {
                        object(v[i], sub, q);
                    }
                }
                return;
            }
            case T::Map: {
                if (!v.is_object()) return bad(p, "objet attendu");
                const auto& list = enums().at(f.sub);
                for (const auto& [k, x] : v.items()) {
                    const std::string q = p + "." + k;
                    if (std::none_of(list.begin(), list.end(), [&](const EnumValue& e) { return e.id == k; })) {
                        bad(q, "type de dégâts inconnu");
                        continue;
                    }
                    if (!isNumber(x)) bad(q, "nombre attendu");
                    else if (x.get<double>() < f.min || x.get<double>() > f.max)
                        bad(q, num(x.get<double>()) + " hors de [" + num(f.min) + " ; " + num(f.max) + "]");
                }
                return;
            }
            case T::Clip:
                if (!v.is_string() || !isClipName(v.get<std::string>())) return bad(p, "nom de clip attendu (a-z, 0-9, _)");
                clips.push_back({p, v.get<std::string>()});
                return;
            case T::AttackId:
                return;
            case T::Path: {
                if (!v.is_string()) return bad(p, "texte attendu");
                const std::string s = v.get<std::string>();
                if (s.empty() && f.empty) return;
                if (!isAssetPath(s, ".json")) bad(p, "chemin d'animation attendu (…/nom.json)");
                return;
            }
        }
    }
};

// ------------------------------------------------------------------ PNG

uint32_t be32(const std::string& d, size_t at) {
    return (static_cast<uint32_t>(static_cast<uint8_t>(d[at])) << 24) | (static_cast<uint32_t>(static_cast<uint8_t>(d[at + 1])) << 16) |
           (static_cast<uint32_t>(static_cast<uint8_t>(d[at + 2])) << 8) | static_cast<uint32_t>(static_cast<uint8_t>(d[at + 3]));
}

uint32_t crc32Of(const std::string& d, size_t from, size_t to) {
    static uint32_t table[256];
    static bool ready = false;
    if (!ready) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xedb88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        ready = true;
    }
    uint32_t c = 0xffffffffu;
    for (size_t i = from; i < to; ++i) c = table[(c ^ static_cast<uint8_t>(d[i])) & 0xff] ^ (c >> 8);
    return c ^ 0xffffffffu;
}

bool isPng(const std::string& d) {
    static const unsigned char sig[8] = {0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a};
    return d.size() >= 8 && std::equal(sig, sig + 8, reinterpret_cast<const unsigned char*>(d.data()));
}

std::string sha12(const std::string& bytes) { return Sha256::hex(bytes).substr(0, 12); }

std::string withField(const std::string& text, const char* key, const std::string& value) {
    Json j = Json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object()) return text;
    j[key] = value;
    return j.dump(2) + "\n";
}

}  // namespace

// ------------------------------------------------------------------ public

bool validEnemyId(const std::string& id) {
    if (id.size() < static_cast<size_t>(kIdMin) || id.size() > static_cast<size_t>(kIdMax)) return false;
    return std::all_of(id.begin(), id.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; });
}

std::string EnemyCheck::summary(size_t max) const {
    std::string s;
    for (size_t i = 0; i < problems.size() && i < max; ++i) {
        const EnemyProblem& p = problems[i];
        if (!s.empty()) s += "\n";
        if (!p.file.empty()) s += p.file + (p.line > 0 ? ", ligne " + std::to_string(p.line) : std::string()) + " : ";
        s += p.text;
    }
    if (problems.size() > max) s += "\n… et " + std::to_string(problems.size() - max) + " autres problèmes";
    return s;
}

EnemyRefs EnemyRefs::ofGame(const ContentDatabase& content, ResourceManager* res) {
    EnemyRefs r;
    auto clipsOf = [&](const std::string& rel) {
        std::set<std::string> out;
        std::optional<Json> j;
        if (res) j = res->json(rel);
        if (!j) j = FileUtil::loadJson(Paths::assetsDir() / Paths::fromUtf8(rel));
        if (j && j->is_object())
        {
            const Json clips = jfield(*j, "clips", Json::object());
            for (const auto& [k, v] : clips.items()) out.insert(k);
        }
        return out;
    };
    r.projectiles = clipsOf("animations/projectiles.json");
    // The other sheets, those the game has (asked first: clipsOf warns about a file that is not there).
    for (const char* rel : kMoreProjectiles)
        if (FileUtil::exists(Paths::assetsDir() / rel)) r.projectiles.merge(clipsOf(rel));
    // The projectiles the game draws itself (GameRenderer: the Phénix's feathers, the Liche's souls and bones, the
    // shockwaves along the floor).
    for (const char* drawn : {"feather", "soul", "bone", "shockwave"}) r.projectiles.insert(drawn);
    r.beams = clipsOf("animations/beams.json");
    for (const auto& [k, v] : content.effects().items()) r.effects.insert(k);
    std::error_code ec;
    const fs::path sounds = Paths::assetsDir() / "sounds";
    if (fs::is_directory(sounds, ec))
        for (auto it = fs::recursive_directory_iterator(sounds, ec); it != fs::recursive_directory_iterator(); it.increment(ec)) {
            if (ec) break;
            if (!it->is_regular_file(ec)) continue;
            std::string rel = Paths::normalizeSlashes(Paths::toUtf8(fs::relative(it->path(), Paths::assetsDir(), ec)));
            if (!ec) r.sounds.insert(rel);
        }
    for (const EnemyDefinition* d : content.enemies()) {
        r.enemies.insert(d->id);
        // A name a native gives its attacks is one the game plays (a tracker's "root_spike": its spike, drawn by its type).
        if (d->builtin)
            for (const AttackDef& a : d->attacks)
                if (!a.projectile.empty()) r.projectiles.insert(a.projectile);
        // The animations an entity may reuse as they are: the natives' (the tutorial's and the raids' too: the
        // same sheets), and those of the entities made online.
        if ((d->builtin || content.isCreatedEnemy(d->id)) && !d->animation.empty() && !r.animations.count(d->animation)) {
            auto clips = clipsOf(d->animation);
            if (!clips.empty()) r.animations[d->animation] = std::move(clips);
        }
    }
    return r;
}

void checkEnemyDefinition(const EnemyRefs& refs, const std::string& text, EnemyCheck& out, const std::string& animation) {
    const char* file = kEnemyFile;
    if (text.size() > kEnemyMaxBytes) {
        out.add(file, "fichier trop grand (au plus 256 Kio)");
        return;
    }
    auto parsed = parseWithLine(text, file, out);
    if (!parsed) return;
    out.enemy = *parsed;
    const Json& j = out.enemy;
    if (!j.is_object()) {
        out.add(file, "un objet JSON est attendu", 1);
        return;
    }
    Walk w{refs, out, file, jsonLines(text), jstr(j, "id"), {}, {}};
    if (jstr(j, "format") != "cosmic.enemy") w.bad("format", "« cosmic.enemy » attendu");
    const std::string id = jstr(j, "id");
    if (j.contains("id") && !validEnemyId(id)) w.bad("id", "3 à 40 caractères parmi a-z, 0-9 et _");
    w.object(j, "enemy", "");
    // Its animation: the one given (a package, a form), or one of the game's.
    if (const std::string a = jstr(j, "animation"); !a.empty()) {
        if (!animation.empty() && a != animation) w.bad("animation", "« " + animation + " » attendu");
        else if (animation.empty() && !refs.animations.count(a)) w.bad("animation", "« " + a + " » introuvable dans le jeu");
    }
    // Attacks: unique ids; the phases and the last stand name its own.
    std::set<std::string> attackIds;
    if (j.contains("attacks") && j["attacks"].is_array())
        for (size_t i = 0; i < j["attacks"].size(); ++i) {
            const Json& a = j["attacks"][i];
            if (!a.is_object() || !a.contains("id") || !a["id"].is_string()) continue;
            const std::string aid = a["id"].get<std::string>();
            const std::string p = "attacks[" + std::to_string(i) + "].id";
            if (!isAttackIdText(aid)) w.bad(p, "a-z, A-Z, 0-9, _ ou - attendus");
            if (!attackIds.insert(aid).second) w.bad(p, "identifiant « " + aid + " » déjà pris par une autre attaque");
        }
    for (const auto& [p, aid] : w.attackRefs)
        if (!attackIds.count(aid)) w.bad(p, "attaque « " + aid + " » absente de « attacks »");
    // Projectiles à comportement (docs/ENEMY_FORMAT.md § 3.2): the rules that cannot go together.
    if (j.contains("attacks") && j["attacks"].is_array())
        for (size_t i = 0; i < j["attacks"].size(); ++i) {
            const Json& a = j["attacks"][i];
            if (!a.is_object()) continue;
            auto on = [&](const char* key) {
                const Json& v = jfield(a, key, Json());
                return (v.is_boolean() && v.get<bool>()) || (isNumber(v) && v.get<double>() != 0.0);
            };
            const std::string p = "attacks[" + std::to_string(i) + "].";
            if (on("pierceWalls") && (on("bounces") || on("fuse") || on("mine") || on("sticky")))
                w.bad(p + "pierceWalls", "incompatible avec bounces, fuse, mine et sticky (il ne touche jamais le décor)");
            if (on("boomerang") && (on("fuse") || on("mine") || on("sticky"))) w.bad(p + "boomerang", "incompatible avec fuse, mine et sticky (un boomerang ne se pose jamais)");
        }
    if (const Json& ds = jfield(j, "deathSpawn", Json()); ds.is_object() && jstr(ds, "id") == id && !id.empty())
        w.bad("deathSpawn.id", "une entité ne peut pas se diviser en elle-même");
    // 2.107, « L'œuf »: never on a boss (it has its phases and its rebirths); it hatches into another entity, or into
    // itself in rage (rageId left empty).
    const Json egg = jfield(j, "egg", Json());
    if (egg.is_object()) {
        if (j.contains("boss")) w.bad("egg", "un boss ne laisse pas d'œuf (il a ses phases)");
        if (const Json r = jfield(egg, "rageId", Json()); r.is_string() && r.get<std::string>() == id && !id.empty())
            w.bad("egg.rageId", "une entité ne peut pas éclore en elle-même : laissez rageId vide pour sa propre rage");
        if (j.contains("link")) w.bad("egg", "un œuf ou des jumeaux liés, pas les deux (chacun décide de sa première mort)");
    }
    // 2.109: the mechanics that take a boss's fight over are not for a boss (it has its phases).
    if (j.contains("boss"))
        for (const char* k : {"fuse", "link", "disguise", "shadow"})
            if (j.contains(k)) w.bad(k, "pas sur un boss (il a ses phases)");
    if (j.contains("bounce") && jstr(j, "movement", "patrol") != "bounce") w.bad("bounce", "seulement avec « movement » : « bounce »");
    if (const Json t = jfield(j, "totem", Json()); t.is_object() && jstr(t, "id") == id && !id.empty())
        w.bad("totem.id", "une entité ne peut pas être son propre totem");
    if (const Json p = jfield(j, "phase", Json()); p.is_object() && jget<double>(p, "phaseSeconds", 1.5) >= jget<double>(p, "cycleSeconds", 5.0))
        w.bad("phase.phaseSeconds", "plus court que cycleSeconds attendu");
    if (jget<bool>(j, "tutorial", false) || !jstr(j, "raid").empty()) w.bad("", "les créatures du tutoriel et des raids ne s'importent pas");
    // The clips it plays.
    out.clipsNeeded = {"idle", "hurt", "death"};
    if (jstr(j, "movement", "patrol") != "stationary") out.clipsNeeded.insert("move|walk|run");
    if (j.contains("attacks") && j["attacks"].is_array())
        for (const Json& a : j["attacks"]) {
            if (!a.is_object()) continue;
            out.clipsNeeded.insert(jstr(a, "telegraphAnim", "telegraph"));
            out.clipsNeeded.insert(jstr(a, "attackAnim", "attack"));
        }
    // 2.109: the clips of its rage at a threshold and of its reveal.
    for (const char* k : {"enrage", "disguise"})
        if (const Json o = jfield(j, k, Json()); o.is_object()) {
            const Json a = jfield(o, "anim", Json());
            out.clipsNeeded.insert(a.is_string() ? a.get<std::string>() : std::string(std::string(k) == "enrage" ? "rage" : "reveal"));
        }
    if (egg.is_object()) {
        // Its egg's clip, and its rage's when it hatches into itself (another entity plays its own sheet).
        const Json a = jfield(egg, "anim", Json());
        out.clipsNeeded.insert(a.is_string() ? a.get<std::string>() : std::string("egg"));
        const Json r = jfield(egg, "rageId", Json());
        if (!r.is_string() || r.get<std::string>().empty()) {
            const Json ra = jfield(jfield(egg, "rage", Json::object()), "anim", Json());
            out.clipsNeeded.insert(ra.is_string() ? ra.get<std::string>() : std::string("rage"));
        }
    }
    out.def = EnemyDefinition::fromJson(j);  // the game's own reading (what the preview shows)
}

void checkEnemyClips(const std::set<std::string>& clips, EnemyCheck& out, const std::string& file) {
    for (const std::string& need : out.clipsNeeded) {
        if (need == "move|walk|run") {
            if (!clips.count("move") && !clips.count("walk") && !clips.count("run"))
                out.add(file, "aucun clip de déplacement (move, walk ou run) : obligatoire sauf pour une entité « stationary »");
            continue;
        }
        if (!clips.count(need)) out.add(file, "clip « " + need + " » manquant (l'entité le joue)");
    }
}

void checkEnemyAnimation(const std::string& text, EnemyCheck& out, const std::string& texture) {
    const char* file = kAnimationFile;
    if (text.size() > kAnimationMaxBytes) {
        out.add(file, "fichier trop grand (au plus 64 Kio)");
        return;
    }
    auto parsed = parseWithLine(text, file, out);
    if (!parsed) return;
    out.animation = *parsed;
    const Json& j = out.animation;
    if (!j.is_object()) {
        out.add(file, "un objet JSON est attendu", 1);
        return;
    }
    const auto lines = jsonLines(text);
    auto bad = [&](const std::string& path, const std::string& t) {
        int line = 0;
        std::string p = path;
        for (;;) {
            if (auto it = lines.find(p); it != lines.end()) {
                line = it->second;
                break;
            }
            if (p.empty()) break;
            size_t cut = p.find_last_of(".[");
            p = cut == std::string::npos ? std::string() : p.substr(0, cut);
        }
        out.add(file, (path.empty() ? std::string() : path + " : ") + t, line);
    };
    for (const auto& [k, v] : j.items())
        if (k != "texture" && k != "frameWidth" && k != "frameHeight" && k != "pivot" && k != "clips") bad(k, "champ inconnu");
    const Json& tex = jfield(j, "texture", Json());
    if (!tex.is_string()) bad("texture", "chemin de la planche attendu");
    else if (!texture.empty() && tex.get<std::string>() != texture) bad("texture", "« " + texture + " » attendu");
    else if (texture.empty() && !isAssetPath(tex.get<std::string>(), ".png")) bad("texture", "chemin de la planche attendu (…/nom.png)");
    auto dim = [&](const char* key) {
        const Json& v = jfield(j, key, Json());
        if (!isNumber(v) || !isIntegral(v)) {
            bad(key, v.is_null() ? "champ obligatoire manquant" : "nombre entier attendu");
            return 0;
        }
        const int n = v.get<int>();
        if (n < 1 || n > kFrameMax) {
            bad(key, std::to_string(n) + " hors de [1 ; " + std::to_string(kFrameMax) + "]");
            return 0;
        }
        return n;
    };
    out.frameW = dim("frameWidth");
    out.frameH = dim("frameHeight");
    if (j.contains("pivot")) {
        const Json& p = j["pivot"];
        if (!p.is_array() || p.size() != 2 || !isNumber(p[0]) || !isNumber(p[1])) bad("pivot", "[x, y] attendu");
        else if (out.frameW > 0 && out.frameH > 0) {
            const double x = p[0].get<double>(), y = p[1].get<double>();
            if (x < 0 || x > out.frameW || y < 0 || y > out.frameH)
                bad("pivot", "[" + num(x) + ", " + num(y) + "] hors de l'image (0 à " + std::to_string(out.frameW) + ", 0 à " + std::to_string(out.frameH) + ")");
        }
    }
    const Json& clips = jfield(j, "clips", Json());
    std::set<std::string> names;
    if (!clips.is_object()) {
        bad("clips", clips.is_null() ? "champ obligatoire manquant" : "objet attendu");
    } else {
        if (clips.empty()) bad("clips", "au moins un clip est attendu");
        if (clips.size() > 64) bad("clips", std::to_string(clips.size()) + " clips (au plus 64)");
        int maxRow = -1, maxCount = 0;
        for (const auto& [name, c] : clips.items()) {
            const std::string p = "clips." + name;
            names.insert(name);
            if (!isClipName(name)) bad(p, "nom de clip attendu (a-z, 0-9, _ ; 32 caractères au plus)");
            if (!c.is_object()) {
                bad(p, "objet attendu");
                continue;
            }
            int count = 0;
            for (const auto& [k, v] : c.items()) {
                const std::string q = p + "." + k;
                if (k == "row") {
                    if (!isNumber(v) || !isIntegral(v) || v.get<int>() < 0 || v.get<int>() > 255) bad(q, "ligne de 0 à 255 attendue");
                    else maxRow = std::max(maxRow, v.get<int>());
                } else if (k == "count") {
                    if (!isNumber(v) || !isIntegral(v) || v.get<int>() < 1 || v.get<int>() > 64) bad(q, "nombre d'images de 1 à 64 attendu");
                    else count = v.get<int>();
                } else if (k == "fps") {
                    if (!isNumber(v) || v.get<double>() < 0.1 || v.get<double>() > 60) bad(q, "images par seconde de 0,1 à 60 attendues");
                } else if (k == "durations") {
                    if (!v.is_array()) bad(q, "liste de durées attendue");
                    else
                        for (size_t i = 0; i < v.size(); ++i)
                            if (!isNumber(v[i]) || v[i].get<double>() < 0.001 || v[i].get<double>() > 10)
                                bad(q + "[" + std::to_string(i) + "]", "durée de 0,001 à 10 secondes attendue");
                } else if (k == "loop") {
                    if (!v.is_boolean()) bad(q, "true ou false attendu");
                } else if (k == "next") {
                    if (!v.is_string()) bad(q, "nom de clip attendu");
                } else if (k == "events") {
                    if (!v.is_array() || v.size() > 16) bad(q, "liste de 16 évènements au plus attendue");
                    else
                        for (size_t i = 0; i < v.size(); ++i) {
                            const Json& e = v[i];
                            const std::string r = q + "[" + std::to_string(i) + "]";
                            if (!e.is_object()) {
                                bad(r, "objet attendu");
                                continue;
                            }
                            for (const auto& [ek, ev] : e.items())
                                if (ek != "frame" && ek != "name") bad(r + "." + ek, "champ inconnu");
                            const Json& fr = jfield(e, "frame", Json());
                            if (!isNumber(fr) || !isIntegral(fr) || fr.get<int>() < 0) bad(r + ".frame", "image (entier) attendue");
                            const Json& nm = jfield(e, "name", Json());
                            if (!nm.is_string() || nm.get<std::string>().empty() || nm.get<std::string>().size() > 40) bad(r + ".name", "nom de 1 à 40 caractères attendu");
                        }
                } else if (k == "start") {
                    bad(q, "non accepté : chaque clip commence à la première colonne de sa ligne");
                } else {
                    bad(q, "champ inconnu");
                }
            }
            if (!c.contains("row")) bad(p + ".row", "champ obligatoire manquant");
            if (!c.contains("count")) bad(p + ".count", "champ obligatoire manquant");
            if (count > 0) {
                maxCount = std::max(maxCount, count);
                if (const Json& d = jfield(c, "durations", Json()); d.is_array() && static_cast<int>(d.size()) != count)
                    bad(p + ".durations", std::to_string(d.size()) + " durées pour " + std::to_string(count) + " images");
                for (const Json& e : jfield(c, "events", Json::array()))
                    if (e.is_object() && isNumber(jfield(e, "frame", Json())) && jget<int>(e, "frame", 0) >= count)
                        bad(p + ".events", "évènement après la dernière image du clip");
            }
        }
        for (const auto& [name, c] : clips.items())
            if (c.is_object() && c.contains("next") && c["next"].is_string() && !clips.contains(c["next"].get<std::string>()))
                bad("clips." + name + ".next", "clip « " + c["next"].get<std::string>() + " » absent");
        out.columns = maxCount;
        out.rows = maxRow + 1;
        if (out.frameW > 0 && out.frameH > 0 && out.columns > 0 && out.rows > 0 &&
            (out.columns * out.frameW > kSheetMax || out.rows * out.frameH > kSheetMax))
            out.add(file,
                    "la planche ferait " + std::to_string(out.columns * out.frameW) + " × " + std::to_string(out.rows * out.frameH) + " pixels (au plus " +
                        std::to_string(kSheetMax) + " × " + std::to_string(kSheetMax) + ")");
    }
    checkEnemyClips(names, out);
}

void checkEnemySprite(const std::string& png, EnemyCheck& out, bool decode) {
    const char* file = kSpriteFile;
    if (png.size() > kSpriteMaxBytes) return out.add(file, "fichier trop grand (au plus 4 Mio)");
    if (!isPng(png)) return out.add(file, "ce n'est pas une image PNG");
    if (png.size() < 33 || be32(png, 8) != 13 || png.compare(12, 4, "IHDR") != 0) return out.add(file, "image PNG invalide (en-tête IHDR absent)");
    if (crc32Of(png, 12, 29) != be32(png, 29)) return out.add(file, "image PNG abîmée (en-tête IHDR)");
    const uint32_t w = be32(png, 16), h = be32(png, 20);
    const int depth = static_cast<uint8_t>(png[24]), color = static_cast<uint8_t>(png[25]);
    out.sheetW = static_cast<int>(std::min<uint32_t>(w, 1u << 30));
    out.sheetH = static_cast<int>(std::min<uint32_t>(h, 1u << 30));
    if (color != 6 || depth != 8) out.add(file, "image RGBA 8 bits attendue (couleur de type " + std::to_string(color) + ", " + std::to_string(depth) + " bits)");
    // Every chunk whole, up to IEND, with image data.
    size_t at = 8;
    bool data = false, end = false;
    while (at + 12 <= png.size()) {
        const uint32_t len = be32(png, at);
        if (len > png.size() - at - 12) break;
        const std::string type = png.substr(at + 4, 4);
        if (type == "IDAT") data = true;
        at += 12 + len;
        if (type == "IEND") {
            end = true;
            break;
        }
    }
    if (!end) return out.add(file, "image PNG tronquée");
    if (!data) return out.add(file, "image PNG sans pixels (IDAT absent)");
    if (w > static_cast<uint32_t>(kSheetMax) || h > static_cast<uint32_t>(kSheetMax))
        out.add(file, std::to_string(w) + " × " + std::to_string(h) + " pixels (au plus " + std::to_string(kSheetMax) + " × " + std::to_string(kSheetMax) + ")");
    if (out.frameW > 0 && out.frameH > 0 && out.columns > 0 && out.rows > 0) {
        const uint32_t ew = static_cast<uint32_t>(out.columns * out.frameW), eh = static_cast<uint32_t>(out.rows * out.frameH);
        if (w != ew || h != eh)
            out.add(file, std::to_string(w) + " × " + std::to_string(h) + " pixels : " + std::to_string(ew) + " × " + std::to_string(eh) +
                              " attendus (frameWidth × plus grand count, frameHeight × lignes utilisées)");
    }
    if (!decode || !out.ok()) return;
    SDL_IOStream* io = SDL_IOFromConstMem(png.data(), png.size());
    SDL_Surface* s = io ? IMG_Load_IO(io, true) : nullptr;
    if (!s) return out.add(file, "image PNG illisible");
    const bool same = s->w == static_cast<int>(w) && s->h == static_cast<int>(h);
    SDL_DestroySurface(s);
    if (!same) out.add(file, "image PNG illisible");
}

EnemyCheck checkEnemyPackage(const EnemyRefs& refs, const EnemyFiles& files) {
    EnemyCheck c;
    checkEnemyDefinition(refs, files.enemy, c, kAnimationFile);
    checkEnemyAnimation(files.animation, c, kSpriteFile);
    checkEnemySprite(files.sprite, c);
    return c;
}

Json enemyFormatRules(const EnemyRefs& refs) {
    Json rules;
    rules["format"] = "cosmic.enemy_rules";
    rules["version"] = 1;
    rules["id"] = {{"min", kIdMin}, {"max", kIdMax}, {"pattern", "^[a-z0-9_]{3,40}$"}};
    rules["limits"] = {{"sheetMax", kSheetMax},
                       {"frameMax", kFrameMax},
                       {"enemyBytes", kEnemyMaxBytes},
                       {"animationBytes", kAnimationMaxBytes},
                       {"spriteBytes", kSpriteMaxBytes}};
    Json en = Json::object(), labels = Json::object();
    for (const auto& [name, list] : enums()) {
        Json a = Json::array(), l = Json::object();
        for (const EnumValue& v : list) {
            a.push_back(v.id);
            l[v.id] = v.label;
        }
        en[name] = a;
        labels[name] = l;
    }
    rules["enums"] = en;
    rules["labels"] = labels;  // their French names (documentation)
    Json objs = Json::object();
    for (const auto& [name, fields] : objects()) {
        Json o = Json::object();
        for (const F& f : fields) {
            Json x = {{"type", typeName(f.type)}};
            if (f.type == T::Number || f.type == T::Int || f.type == T::String || f.type == T::Vec2 || f.type == T::List || f.type == T::Map ||
                f.type == T::Path) {
                x["min"] = f.min;
                x["max"] = f.max;
            }
            if (*f.sub) x["of"] = f.sub;
            if (f.required) x["required"] = true;
            if (f.empty) x["empty"] = true;
            if (*f.def) x["default"] = f.def;  // documentation
            o[f.key] = x;
        }
        objs[name] = o;
    }
    rules["objects"] = objs;
    Json r = Json::object();
    r["projectile"] = refs.projectiles;
    r["beam"] = refs.beams;
    r["effect"] = refs.effects;
    r["sound"] = refs.sounds;
    Json anims = Json::object();
    for (const auto& [path, clips] : refs.animations)
        if (path.rfind(kOnlineAnimationDir, 0) != 0) anims[path] = clips;  // the server knows its own
    r["animation"] = anims;
    rules["refs"] = r;
    return rules;
}

// ------------------------------------------------------------------ the package

bool writeEnemyPackage(const EnemyFiles& files, const fs::path& path, std::string* error) {
    ZipWriter zip;
    if (!zip.add(kEnemyFile, files.enemy) || !zip.add(kAnimationFile, files.animation) ||
        !zip.add(kSpriteFile, files.sprite.data(), files.sprite.size(), false)) {
        if (error) *error = "écriture de l'archive impossible";
        return false;
    }
    return zip.save(path, error);
}

std::optional<EnemyFiles> readEnemyPackageBytes(std::vector<uint8_t> data, std::string* error) {
    auto fail = [&](const std::string& why) -> std::optional<EnemyFiles> {
        if (error) *error = why;
        return std::nullopt;
    };
    if (data.size() > 16u * 1024 * 1024) return fail("paquet trop grand (au plus 16 Mio)");
    ZipReader zip;
    std::string why;
    if (!zip.openMemory(std::move(data), &why)) return fail(why.empty() ? std::string("ce n'est pas une archive ZIP valide") : why);
    std::set<std::string> seen;
    for (const ZipEntry& e : zip.entries()) {
        if (e.directory || e.symlink) return fail("le paquet ne doit contenir que enemy.json, animation.json et sprite.png");
        if (e.name != kEnemyFile && e.name != kAnimationFile && e.name != kSpriteFile)
            return fail("fichier inattendu dans le paquet : « " + e.name.substr(0, 60) + " » (seuls enemy.json, animation.json et sprite.png)");
        if (!seen.insert(e.name).second) return fail("fichier en double dans le paquet : " + e.name);
    }
    EnemyFiles f;
    auto read = [&](const char* name, size_t max, std::string& into) {
        const ZipEntry* e = zip.find(name);
        if (!e) return fail(std::string(name) + " manque dans le paquet");
        if (e->size > max) return fail(std::string(name) + " : fichier trop grand");
        // A ratio no real file has: an archive bomb.
        if (e->compressedSize > 0 && e->size / std::max<uint64_t>(1, e->compressedSize) > 250) return fail(std::string(name) + " : compression suspecte");
        auto bytes = zip.read(*e, max);
        if (!bytes) return fail(std::string(name) + " : illisible (archive abîmée)");
        into.assign(bytes->begin(), bytes->end());
        return std::optional<EnemyFiles>(f);
    };
    if (!read(kEnemyFile, kEnemyMaxBytes, f.enemy)) return std::nullopt;
    if (!read(kAnimationFile, kAnimationMaxBytes, f.animation)) return std::nullopt;
    if (!read(kSpriteFile, kSpriteMaxBytes, f.sprite)) return std::nullopt;
    return f;
}

std::optional<EnemyFiles> readEnemyPackage(const fs::path& path, std::string* error) {
    std::error_code ec;
    const auto size = fs::file_size(path, ec);
    if (ec) {
        if (error) *error = "fichier introuvable";
        return std::nullopt;
    }
    if (size > 16u * 1024 * 1024) {
        if (error) *error = "paquet trop grand (au plus 16 Mio)";
        return std::nullopt;
    }
    auto data = FileUtil::readBinary(path);
    if (!data) {
        if (error) *error = "lecture impossible";
        return std::nullopt;
    }
    return readEnemyPackageBytes(std::move(*data), error);
}

std::optional<EnemyFiles> sortLooseFiles(const std::vector<fs::path>& paths, std::string* error) {
    auto fail = [&](const std::string& why) -> std::optional<EnemyFiles> {
        if (error) *error = why;
        return std::nullopt;
    };
    if (paths.size() != 3) return fail("choisissez ensemble trois fichiers : la définition, l'animation et la planche PNG");
    EnemyFiles f;
    bool haveE = false, haveA = false, haveS = false;
    for (const fs::path& p : paths) {
        std::error_code ec;
        const auto size = fs::file_size(p, ec);
        const std::string name = Paths::toUtf8(p.filename());
        if (ec) return fail(name + " : fichier introuvable");
        if (size > kSpriteMaxBytes) return fail(name + " : fichier trop grand");
        auto bytes = FileUtil::readBinary(p);
        if (!bytes) return fail(name + " : lecture impossible");
        std::string data(bytes->begin(), bytes->end());
        if (isPng(data)) {
            if (haveS) return fail("deux images PNG : une seule planche est attendue");
            f.sprite = std::move(data);
            haveS = true;
            continue;
        }
        Json j = Json::parse(data, nullptr, false);
        if (j.is_discarded() || !j.is_object()) return fail(name + " : ni une image PNG ni un fichier JSON lisible");
        if (jstr(j, "format") == "cosmic.enemy") {
            if (haveE) return fail("deux définitions d'entité (format cosmic.enemy) : une seule est attendue");
            f.enemy = std::move(data);
            haveE = true;
        } else if (j.contains("clips") || j.contains("frameWidth")) {
            if (haveA) return fail("deux animations : une seule est attendue");
            f.animation = std::move(data);
            haveA = true;
        } else {
            return fail(name + " : JSON ni de définition (format cosmic.enemy) ni d'animation (clips)");
        }
    }
    if (!haveE || !haveA || !haveS) return fail("il faut une définition (cosmic.enemy), une animation et une planche PNG");
    return f;
}

std::string prettyJson(const std::string& text) {
    Json j = Json::parse(text, nullptr, false);
    if (j.is_discarded()) return text;
    return j.dump(2);
}

EnemyFiles withPaths(const EnemyFiles& f, const std::string& animation, const std::string& texture) {
    EnemyFiles out = f;
    out.enemy = withField(f.enemy, "animation", animation);
    out.animation = withField(f.animation, "texture", texture);
    return out;
}

EnemyFiles packageForm(const EnemyFiles& f) { return withPaths(f, kAnimationFile, kSpriteFile); }

std::string onlineSpritePath(const std::string& id, const std::string& png) { return std::string(kOnlineSpriteDir) + id + "_" + sha12(png) + ".png"; }

std::string onlineAnimationPath(const std::string& id, const std::string& animationText) {
    return std::string(kOnlineAnimationDir) + id + "_" + sha12(animationText) + ".json";
}

EnemyFiles onlineForm(const EnemyFiles& f, const std::string& id) {
    EnemyFiles out = f;
    out.animation = withField(f.animation, "texture", onlineSpritePath(id, f.sprite));
    out.enemy = withField(f.enemy, "animation", onlineAnimationPath(id, out.animation));
    return out;
}

std::string renamedDefinition(const std::string& text, const std::string& id, const std::string& name) {
    Json j = Json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object()) return text;
    j["id"] = id;
    if (!name.empty()) j["name"] = name;
    j.erase("outremonde");  // another id: no longer the native of L'Outremonde
    j.erase("bossKind");    // … nor its kind of boss, nor the elder form of a species there
    j.erase("elderOf");
    return j.dump(2) + "\n";
}

std::optional<EnemyFiles> enemyFilesOf(const EnemyDefinition& def, ResourceManager& res, std::string* error) {
    auto fail = [&](const std::string& why) -> std::optional<EnemyFiles> {
        if (error) *error = why;
        return std::nullopt;
    };
    if (!def.assetRoot.empty()) res.pushMount(def.assetRoot);
    auto pop = [&] {
        if (!def.assetRoot.empty()) res.popMount();
    };
    EnemyFiles f;
    f.enemy = def.toJson().dump(2) + "\n";
    auto animPath = res.resolve(def.animation);
    auto anim = animPath ? FileUtil::readText(*animPath) : std::nullopt;
    if (!anim) {
        pop();
        return fail("animation introuvable : " + def.animation);
    }
    f.animation = *anim;
    Json a = Json::parse(f.animation, nullptr, false);
    const std::string tex = a.is_object() ? jstr(a, "texture") : std::string();
    auto texPath = tex.empty() ? std::nullopt : res.resolve(tex);
    auto png = texPath ? FileUtil::readBinary(*texPath) : std::nullopt;
    pop();
    if (!png) return fail("planche introuvable : " + (tex.empty() ? def.animation : tex));
    f.sprite.assign(png->begin(), png->end());
    return f;
}

std::string copyIdFor(const std::string& id, const std::function<bool(const std::string&)>& taken) {
    const std::string suffix = "_copie";
    std::string base = id.substr(0, std::min(id.size(), static_cast<size_t>(kIdMax) - suffix.size())) + suffix;
    if (!taken(base)) return base;
    for (int n = 2; n < 10000; ++n) {
        const std::string tail = "_" + std::to_string(n);
        std::string c = base.substr(0, std::min(base.size(), static_cast<size_t>(kIdMax) - tail.size())) + tail;
        if (!taken(c)) return c;
    }
    return base;
}

std::string freeIdFor(const std::string& wanted, const std::function<bool(const std::string&)>& taken) {
    std::string base = wanted.substr(0, static_cast<size_t>(kIdMax));
    while (base.size() < static_cast<size_t>(kIdMin)) base += "_";
    if (!taken(base)) return base;
    for (int n = 2; n < 10000; ++n) {
        const std::string tail = "_" + std::to_string(n);
        std::string c = base.substr(0, std::min(base.size(), static_cast<size_t>(kIdMax) - tail.size())) + tail;
        if (!taken(c)) return c;
    }
    return base;
}

// ------------------------------------------------------------------ the lines of a JSON text

namespace {
struct LineScan {
    const std::string& t;
    size_t i = 0;
    int line = 1;
    std::map<std::string, int>& out;
    int depth = 0;

    void ws() {
        while (i < t.size() && (t[i] == ' ' || t[i] == '\t' || t[i] == '\n' || t[i] == '\r')) {
            if (t[i] == '\n') ++line;
            ++i;
        }
    }
    bool str(std::string* s) {
        if (i >= t.size() || t[i] != '"') return false;
        ++i;
        while (i < t.size() && t[i] != '"') {
            if (t[i] == '\\' && i + 1 < t.size()) {
                if (s) s->push_back(t[i + 1] == 'n' ? '\n' : t[i + 1]);
                i += 2;
                continue;
            }
            if (t[i] == '\n') ++line;
            if (s) s->push_back(t[i]);
            ++i;
        }
        if (i >= t.size()) return false;
        ++i;
        return true;
    }
    bool value(const std::string& path) {
        ws();
        if (i >= t.size() || ++depth > 64) return false;
        out.emplace(path, line);
        bool ok = true;
        if (t[i] == '{') {
            ++i;
            ws();
            if (i < t.size() && t[i] == '}') {
                ++i;
            } else {
                for (;;) {
                    ws();
                    std::string k;
                    if (!str(&k)) return false;
                    ws();
                    if (i >= t.size() || t[i] != ':') return false;
                    ++i;
                    if (!value(path.empty() ? k : path + "." + k)) return false;
                    ws();
                    if (i < t.size() && t[i] == ',') {
                        ++i;
                        continue;
                    }
                    if (i < t.size() && t[i] == '}') {
                        ++i;
                        break;
                    }
                    return false;
                }
            }
        } else if (t[i] == '[') {
            ++i;
            ws();
            if (i < t.size() && t[i] == ']') {
                ++i;
            } else {
                for (int n = 0;; ++n) {
                    if (!value(path + "[" + std::to_string(n) + "]")) return false;
                    ws();
                    if (i < t.size() && t[i] == ',') {
                        ++i;
                        continue;
                    }
                    if (i < t.size() && t[i] == ']') {
                        ++i;
                        break;
                    }
                    return false;
                }
            }
        } else if (t[i] == '"') {
            ok = str(nullptr);
        } else {
            while (i < t.size() && t[i] != ',' && t[i] != '}' && t[i] != ']' && t[i] != '\n' && t[i] != ' ' && t[i] != '\r' && t[i] != '\t') ++i;
        }
        --depth;
        return ok;
    }
};
}  // namespace

std::map<std::string, int> jsonLines(const std::string& text) {
    std::map<std::string, int> out;
    LineScan s{text, 0, 1, out};
    s.value("");
    return out;
}

// ------------------------------------------------------------------ the three files as a folder, one at a time

namespace {
bool isZip(const std::string& d) { return d.size() >= 4 && d[0] == 'P' && d[1] == 'K' && d[2] == 3 && d[3] == 4; }

/// What each slot holds, said in a refusal.
const char* slotWhat(int slot) {
    switch (slot) {
        case 0: return "la définition (format cosmic.enemy)";
        case 1: return "l'animation (clips)";
        default: return "la planche PNG";
    }
}

size_t slotMax(int slot) { return slot == 0 ? kEnemyMaxBytes : slot == 1 ? kAnimationMaxBytes : kSpriteMaxBytes; }

std::string lowerName(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
}  // namespace

EnemyFileKind enemyFileKind(const std::string& bytes, std::string* reason) {
    auto none = [&](const std::string& why) {
        if (reason) *reason = why;
        return EnemyFileKind::Unknown;
    };
    if (isPng(bytes)) return EnemyFileKind::Sprite;
    if (isZip(bytes)) return EnemyFileKind::Package;
    size_t first = bytes.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return none("fichier vide");
    if (bytes.compare(first, 3, "\xEF\xBB\xBF") == 0) first = bytes.find_first_not_of(" \t\r\n", first + 3);
    if (first == std::string::npos || (bytes[first] != '{' && bytes[first] != '['))
        return none("ni une image PNG, ni un fichier JSON, ni un paquet .cenemy");
    Json j;
    try {
        j = Json::parse(bytes);
    } catch (const Json::parse_error& e) {
        return none("JSON illisible, ligne " + std::to_string(lineAt(bytes, e.byte > 0 ? e.byte - 1 : 0)));
    } catch (const std::exception&) {
        return none("JSON illisible");
    }
    if (!j.is_object()) return none("JSON ni de définition (format cosmic.enemy) ni d'animation (clips)");
    if (jstr(j, "format") == "cosmic.enemy") return EnemyFileKind::Definition;
    if (j.contains("clips") || j.contains("frameWidth")) return EnemyFileKind::Animation;
    return none("JSON ni de définition (format cosmic.enemy) ni d'animation (clips)");
}

int enemySlotOf(EnemyFileKind k) {
    switch (k) {
        case EnemyFileKind::Definition: return 0;
        case EnemyFileKind::Animation: return 1;
        case EnemyFileKind::Sprite: return 2;
        default: return -1;
    }
}

const char* enemySlotFile(int slot) { return slot == 0 ? kEnemyFile : slot == 1 ? kAnimationFile : kSpriteFile; }

int EnemySlots::offer(const std::string& name, const std::string& bytes, int want, std::string* error) {
    auto refuse = [&](int at, const std::string& why) {
        if (at >= 0 && at < 3) slot[at] = Slot{name, {}, why};
        if (error) *error = name + " : " + why;
        return -1;
    };
    std::string reason;
    const EnemyFileKind kind = enemyFileKind(bytes, &reason);
    const int is = enemySlotOf(kind);
    if (kind == EnemyFileKind::Package) return refuse(want, "c'est un paquet .cenemy : glissez-le seul, ou « Paquet .cenemy… »");
    if (is < 0) {
        // Nothing of the three: its reason in the slot it was chosen for, or in the one named like it.
        int at = want;
        for (int i = 0; i < 3 && at < 0; ++i)
            if (lowerName(name) == enemySlotFile(i)) at = i;
        return refuse(at, reason);
    }
    if (want >= 0 && want != is) return refuse(want, std::string("c'est ") + slotWhat(is) + ", pas " + slotWhat(want));
    if (bytes.size() > slotMax(is)) return refuse(is, "fichier trop grand (au plus " + std::to_string(slotMax(is) / 1024) + " Kio)");
    slot[is] = Slot{name, bytes, {}};
    if (error) error->clear();
    return is;
}

int EnemySlots::add(const fs::path& path, int want, std::string* error) {
    const std::string name = Paths::toUtf8(path.filename());
    std::error_code ec;
    const auto size = fs::file_size(path, ec);
    if (ec) {
        if (error) *error = name + " : fichier introuvable";
        return -1;
    }
    if (size > kSpriteMaxBytes) {
        if (want >= 0 && want < 3) slot[want] = Slot{name, {}, "fichier trop grand (au plus 4096 Kio)"};
        if (error) *error = name + " : fichier trop grand (au plus 4096 Kio)";
        return -1;
    }
    auto data = FileUtil::readBinary(path);
    if (!data) {
        if (error) *error = name + " : lecture impossible";
        return -1;
    }
    return offer(name, std::string(data->begin(), data->end()), want, error);
}

int EnemySlots::count() const {
    int n = 0;
    for (const Slot& s : slot) n += s.filled() ? 1 : 0;
    return n;
}

EnemyFiles EnemySlots::files() const { return {slot[0].bytes, slot[1].bytes, slot[2].bytes}; }

std::string EnemySlots::names() const { return slot[0].name + " · " + slot[1].name + " · " + slot[2].name; }

bool listEnemyFolder(const fs::path& dir, std::vector<fs::path>& files, std::vector<fs::path>& packages, std::string* error) {
    std::error_code ec;
    fs::directory_iterator it(dir, ec);
    if (ec) {
        if (error) *error = "dossier illisible";
        return false;
    }
    for (const fs::directory_entry& e : it) {
        if (!e.is_regular_file(ec)) continue;
        const std::string ext = FileUtil::extensionLower(e.path());
        if (ext == ".json" || ext == ".png") files.push_back(e.path());
        else if (ext == kExtension) packages.push_back(e.path());
    }
    std::sort(files.begin(), files.end());
    std::sort(packages.begin(), packages.end());
    return true;
}

bool writeEnemyFolder(const EnemyFiles& files, const fs::path& dir, std::string* error) {
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (ec) {
        if (error) *error = "création du dossier impossible";
        return false;
    }
    for (int i = 0; i < 3; ++i) {
        const std::string& bytes = i == 0 ? files.enemy : i == 1 ? files.animation : files.sprite;
        if (!FileUtil::writeTextAtomic(dir / enemySlotFile(i), bytes)) {
            if (error) *error = std::string(enemySlotFile(i)) + " : écriture impossible";
            return false;
        }
    }
    return true;
}

EnemyExport exportEnemyFiles(const EnemyFiles& files, const fs::path& dir, const std::string& id) {
    EnemyExport out;
    std::error_code ec;
    fs::create_directories(dir, ec);
    // One name for both: the first where neither the package nor the folder exists.
    std::string base = id;
    for (int n = 2; n < 1000 && (fs::exists(dir / Paths::fromUtf8(base + kExtension), ec) || fs::exists(dir / Paths::fromUtf8(base), ec)); ++n)
        base = id + "_" + std::to_string(n);
    const fs::path pkg = dir / Paths::fromUtf8(base + kExtension);
    if (!writeEnemyPackage(files, pkg, &out.error)) {
        if (out.error.empty()) out.error = "écriture du paquet impossible";
        return out;
    }
    out.package = pkg;
    const fs::path folder = dir / Paths::fromUtf8(base);
    if (writeEnemyFolder(files, folder, &out.folderError)) out.folder = folder;
    return out;
}

}  // namespace cosmic
