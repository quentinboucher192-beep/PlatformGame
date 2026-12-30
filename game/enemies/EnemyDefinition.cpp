#include "game/enemies/EnemyDefinition.h"

#include "game/gameplay/Afflictions.h"

#include <algorithm>

namespace cosmic {

namespace {
struct Named {
    const char* id;
    const char* label;
};
constexpr Named kFamilies[] = {{"ground", "Créature terrestre"}, {"robot", "Robot"},          {"flying", "Créature volante"},
                               {"turret", "Tourelle"},           {"fast", "Ennemi rapide"},   {"heavy", "Ennemi lourd"},
                               {"caster", "Utilisateur de pouvoirs"}, {"miniboss", "Mini-boss"}};
constexpr Named kMovements[] = {{"idle", "Immobile (garde)"}, {"patrol", "Patrouille"},  {"guard", "Surveillance"},
                                {"fly", "Vol"},               {"hop", "Sauts"},          {"stationary", "Fixe (tourelle)"},
                                {"bounce", "Rebond"}};  // 2.109
static_assert(sizeof(kMovements) / sizeof(kMovements[0]) == static_cast<size_t>(MovementType::Count), "one label per movement");
constexpr Named kReactions[] = {{"none", "Aucune"},
                                {"chase", "Poursuite"},
                                {"keepDistance", "Garde ses distances (tir)"},
                                {"flee", "Fuite"},
                                {"guardZone", "Protège sa zone"},
                                {"above", "Plane au-dessus de vous"}};  // 2.236
constexpr Named kAttacks[] = {{"contact", "Contact"},           {"melee", "Corps à corps"},  {"lunge", "Bond"},
                              {"projectile", "Projectile visé"}, {"spread", "Salve en éventail"}, {"arc", "Tir en cloche"},
                              {"slam", "Onde de choc au sol"}, {"charge", "Charge"},      {"laser", "Rayon laser"},
                              {"summon", "Appel de renforts"}, {"rain", "Pluie de projectiles"},
                              {"eruption", "Éruption au sol"}, {"leap", "Saut sur le joueur"},
                              // 2.19: the guardians of Aethra
                              {"tracker", "Racine traqueuse"},   {"cage", "Cage de ronces"},
                              {"vortex", "Aspiration"},          {"mirror", "Reflets (doubles)"},
                              {"frost_floor", "Sol gelé"},       {"prism", "Prisme rebondissant"},
                              {"orbit", "Couronne de flammes"},  {"spiral", "Spirale de tirs"},
                              {"flood", "Marée de lave"},        {"well", "Puits gravitationnel"},
                              {"blink", "Pas de l'ombre"},       {"ring", "Onde en anneau"},
                              // 2.50: the dragon (Pyrrhax)
                              {"dive", "Piqué traversant"},      {"perch", "Atterrissage et souffle au sol"},
                              {"cloud_shot", "Boule de feu à nuage"}, {"gust", "Rafale qui repousse"},
                              // 2.52: the golem (the Monolithe)
                              {"shell", "Carapace roulante"},    {"quake", "Tremblement de terre"},
                              {"skyfall", "Bond titanesque"},
                              // 2.56: the phoenix (the Phénix)
                              {"sunbeam", "Colonnes solaires"},  {"sweep", "Lame d'ailes"},
                              // 2.57: the lich (the Liche)
                              {"glyph", "Runes funestes"},       {"hex", "Maléfice"},
                              // 2.58: the war machine (the Titan Mécanique)
                              {"press", "Presses hydrauliques"}, {"missile", "Missiles à verrouillage"},
                              {"belt", "Tapis roulants"}};
static_assert(sizeof(kAttacks) / sizeof(kAttacks[0]) == static_cast<size_t>(AttackType::Count), "one label per attack type");
}  // namespace

const char* familyId(EnemyFamily f) { return kFamilies[static_cast<int>(f)].id; }
const char* familyLabel(EnemyFamily f) { return kFamilies[static_cast<int>(f)].label; }
const char* movementId(MovementType m) { return kMovements[static_cast<int>(m)].id; }
const char* movementLabel(MovementType m) { return kMovements[static_cast<int>(m)].label; }
const char* reactionId(ReactionType r) { return kReactions[static_cast<int>(r)].id; }
const char* reactionLabel(ReactionType r) { return kReactions[static_cast<int>(r)].label; }
const char* attackTypeId(AttackType a) { return kAttacks[static_cast<int>(a)].id; }
const char* attackTypeLabel(AttackType a) { return kAttacks[static_cast<int>(a)].label; }

Vec2 attackOriginOf(const AttackDef& a, const Rect& box, float facing, float scale) {
    if (a.hasOrigin) return box.bottomCenter() + Vec2{facing * a.origin.x * scale, a.origin.y * scale};
    if (a.type == AttackType::Laser) return box.center() + Vec2{facing * box.w * 0.3f, -box.h * 0.2f};
    return box.center() + Vec2{facing * box.w * 0.4f, -box.h * 0.1f};
}

std::pair<float, float> orbitRadii(const AttackDef& a, Vec2 boxSize, float scale) {
    const float reach = a.radius > 0.0f ? a.radius : 150.0f;
    float rMin = std::max(boxSize.x, boxSize.y) * 0.5f * scale + 14.0f;
    if (rMin + 20.0f > reach) rMin = std::max(4.0f, std::min(std::max(boxSize.x, boxSize.y) * 0.5f + 14.0f, reach - 20.0f));
    return {rMin, std::max(rMin + 20.0f, reach)};
}

template <typename E>
E enumFromId(const std::string& id, const char* (*idFn)(E), E fallback) {
    for (int i = 0; i < static_cast<int>(E::Count); ++i)
        if (id == idFn(static_cast<E>(i))) return static_cast<E>(i);
    return fallback;
}
template EnemyFamily enumFromId(const std::string&, const char* (*)(EnemyFamily), EnemyFamily);
template MovementType enumFromId(const std::string&, const char* (*)(MovementType), MovementType);
template ReactionType enumFromId(const std::string&, const char* (*)(ReactionType), ReactionType);
template AttackType enumFromId(const std::string&, const char* (*)(AttackType), AttackType);

Json AttackDef::toJson() const {
    Json j{{"id", id},
           {"name", name},
           {"type", attackTypeId(type)},
           {"damage", damage},
           {"range", range},
           {"minRange", minRange},
           {"telegraph", telegraph},
           {"active", active},
           {"recover", recover},
           {"cooldown", cooldown},
           {"weight", weight},
           {"telegraphAnim", telegraphAnim},
           {"attackAnim", attackAnim},
           {"knockback", knockback},
           {"sound", sound},
           {"telegraphSound", telegraphSound}};
    if (isProjectileType()) {
        j["projectile"] = projectile;
        j["projectileSpeed"] = projectileSpeed;
        j["count"] = count;
        j["spread"] = spread;
        j["gravity"] = gravity;
        if (projectileRadius > 0) j["projectileRadius"] = projectileRadius;
        if (explosionRadius > 0) j["explosionRadius"] = explosionRadius;
        if (!hitEffect.empty()) j["hitEffect"] = hitEffect;
        // Projectiles à comportement (ShotRules), written only when set: the attacks of before keep their JSON.
        if (bounces > 0) j["bounces"] = bounces;  // their shots ricochet (EnemyProjectiles.cpp)
        shot.write(j);
    }
    if (type == AttackType::Rain) {
        j["rainHeight"] = rainHeight;
        if (warningEffect != AttackDef{}.warningEffect) j["warningEffect"] = warningEffect;
    }
    if (type == AttackType::Eruption) {
        j["warningEffect"] = warningEffect;
        j["eruptionEffect"] = eruptionEffect;
    }
    if (hasOrigin) j["origin"] = {origin.x, origin.y};
    if (slow > 0) {
        j["slow"] = slow;
        j["slowDuration"] = slowDuration;
    }
    if (stun > 0) j["stun"] = stun;
    if (poison > 0) j["poison"] = poison;  // simulation 57
    if (burn > 0) j["burn"] = burn;
    if (quake) j["quake"] = true;
    if (type == AttackType::Lunge || type == AttackType::Charge) j["lungeSpeed"] = lungeSpeed;
    if (type == AttackType::Summon) {
        j["summonId"] = summonId;
        j["summonCount"] = summonCount;
        j["maxSummoned"] = maxSummoned;
    }
    if (type == AttackType::Laser) {
        j["laserLength"] = laserLength;
        j["sweepDegrees"] = sweepDegrees;
        j["color"] = beamColor.toHex();
        if (!beamTexture.empty()) j["beamTexture"] = beamTexture;
        if (beamWidth != 14.0f) j["beamWidth"] = beamWidth;
    }
    if (lead > 0) j["lead"] = lead;
    if (bursts > 1) {
        j["bursts"] = bursts;
        j["burstInterval"] = burstInterval;
    }
    if (homing > 0) {
        j["homing"] = homing;
        j["homingTime"] = homingTime;
    }
    if (stagger > 0) j["stagger"] = stagger;
    if (type == AttackType::Leap) j["leapTime"] = leapTime;
    if (isGuardianType()) {
        // Written only for the new types: the definitions of before keep their fingerprints.
        j["projectile"] = projectile;
        j["projectileSpeed"] = projectileSpeed;
        j["count"] = count;
        j["spread"] = spread;
        j["burstInterval"] = burstInterval;
        if (projectileRadius > 0) j["projectileRadius"] = projectileRadius;
        if (!hitEffect.empty()) j["hitEffect"] = hitEffect;
        if (duration > 0) j["duration"] = duration;
        if (pull > 0) j["pull"] = pull;
        if (radius > 0) j["radius"] = radius;
        if (height > 0) j["height"] = height;
        if (bounces > 0) j["bounces"] = bounces;
        if (arms > 0) j["arms"] = arms;
        if (grip > 0) j["grip"] = grip;
        if (!look.empty()) j["look"] = look;
        if (type == AttackType::Prism) {
            j["laserLength"] = laserLength;
            j["color"] = beamColor.toHex();
            if (!beamTexture.empty()) j["beamTexture"] = beamTexture;
            if (beamWidth != 14.0f) j["beamWidth"] = beamWidth;
        }
    }
    if (isDragonType()) {
        // 2.50, written only for the dragon's types (the definitions of before keep their fingerprints).
        j["projectile"] = projectile;
        j["projectileSpeed"] = projectileSpeed;
        j["count"] = count;
        j["spread"] = spread;
        j["gravity"] = gravity;
        j["burstInterval"] = burstInterval;
        j["lungeSpeed"] = lungeSpeed;
        if (projectileRadius > 0) j["projectileRadius"] = projectileRadius;
        if (!hitEffect.empty()) j["hitEffect"] = hitEffect;
        if (duration > 0) j["duration"] = duration;
        if (pull > 0) j["pull"] = pull;
        if (radius > 0) j["radius"] = radius;
        if (height > 0) j["height"] = height;
        if (arms > 0) j["arms"] = arms;
        if (vulnerability > 0) j["vulnerability"] = vulnerability;
        if (!look.empty()) j["look"] = look;
        // 2.240: a dive that leaves a trail (L'Éclairaie), written only when set.
        if (type == AttackType::Dive && shot.trail != ShotTrail::None) {
            j["trail"] = shotTrailId(shot.trail);
            if (shot.trailDuration > 0.0f) j["trailDuration"] = shot.trailDuration;
            if (shot.trailSpacing > 0.0f) j["trailSpacing"] = shot.trailSpacing;
            if (shot.trailDamage != 1.0f) j["trailDamage"] = shot.trailDamage;
        }
    }
    if (isGolemType()) {
        // 2.52, written only for the golem's types (the definitions of before keep their fingerprints).
        j["projectile"] = projectile;
        j["projectileSpeed"] = projectileSpeed;
        j["count"] = count;
        j["spread"] = spread;
        j["gravity"] = gravity;
        j["burstInterval"] = burstInterval;
        j["lungeSpeed"] = lungeSpeed;
        if (projectileRadius > 0) j["projectileRadius"] = projectileRadius;
        if (!hitEffect.empty()) j["hitEffect"] = hitEffect;
        if (duration > 0) j["duration"] = duration;
        if (radius > 0) j["radius"] = radius;
        if (height > 0) j["height"] = height;
        if (bounces > 0) j["bounces"] = bounces;
        if (arms > 0) j["arms"] = arms;
        if (vulnerability > 0) j["vulnerability"] = vulnerability;
        if (armor > 0) j["armor"] = armor;
    }
    if (isPhoenixType()) {
        // 2.56, written only for the phoenix's types (the definitions of before keep their fingerprints).
        j["projectile"] = projectile;
        j["projectileSpeed"] = projectileSpeed;
        j["count"] = count;
        j["spread"] = spread;
        j["burstInterval"] = burstInterval;
        if (projectileRadius > 0) j["projectileRadius"] = projectileRadius;
        if (!hitEffect.empty()) j["hitEffect"] = hitEffect;
        if (duration > 0) j["duration"] = duration;
        if (radius > 0) j["radius"] = radius;
        if (height > 0) j["height"] = height;
        if (arms > 0) j["arms"] = arms;
        // 2.240: a sweep after which the boss hangs tangled, exposed (Le Fileciel), written only when set.
        if (type == AttackType::Sweep && vulnerability > 0) j["vulnerability"] = vulnerability;
    }
    if (isLicheType()) {
        // 2.57, written only for the lich's types (the definitions of before keep their fingerprints).
        j["count"] = count;
        j["spread"] = spread;
        j["burstInterval"] = burstInterval;
        if (duration > 0) j["duration"] = duration;
        if (radius > 0) j["radius"] = radius;
        if (height > 0) j["height"] = height;
        if (arms > 0) j["arms"] = arms;
        if (curse > 0) j["curse"] = curse;
    }
    if (isTitanType()) {
        // 2.58, written only for the war machine's types (the definitions of before keep their fingerprints).
        j["count"] = count;
        j["spread"] = spread;
        j["burstInterval"] = burstInterval;
        if (duration > 0) j["duration"] = duration;
        if (pull > 0) j["pull"] = pull;
        if (radius > 0) j["radius"] = radius;
        if (height > 0) j["height"] = height;
        if (arms > 0) j["arms"] = arms;
    }
    if (outremondeDes > 0) j["outremondeDes"] = outremondeDes;  // 2.222 (only then: the fingerprints of before stay)
    return j;
}

AttackDef AttackDef::fromJson(const Json& j) {
    AttackDef a;
    a.id = jstr(j, "id", "attack");
    a.name = jstr(j, "name", a.id);
    a.type = enumFromId(jstr(j, "type", "melee"), &attackTypeId, AttackType::Melee);
    a.damage = std::clamp(jget<float>(j, "damage", 1.0f), 0.0f, 50.0f);
    a.range = std::max(0.0f, jget<float>(j, "range", 28.0f));
    a.minRange = std::max(0.0f, jget<float>(j, "minRange", 0.0f));
    a.telegraph = std::clamp(jget<float>(j, "telegraph", 0.5f), 0.0f, 10.0f);
    a.active = std::clamp(jget<float>(j, "active", 0.2f), 0.0f, 10.0f);
    a.recover = std::clamp(jget<float>(j, "recover", 0.5f), 0.0f, 10.0f);
    a.cooldown = std::clamp(jget<float>(j, "cooldown", 1.5f), 0.0f, 60.0f);
    a.weight = std::max(0.01f, jget<float>(j, "weight", 1.0f));
    a.outremondeDes = std::clamp(jget<int>(j, "outremondeDes", 0), 0, 4);
    a.telegraphAnim = jstr(j, "telegraphAnim", "telegraph");
    a.attackAnim = jstr(j, "attackAnim", "attack");
    a.projectile = jstr(j, "projectile", "drone_bolt");
    a.projectileSpeed = jget<float>(j, "projectileSpeed", 160.0f);
    a.count = std::clamp(jget<int>(j, "count", 1), 1, 24);
    a.spread = jget<float>(j, "spread", 0.0f);
    a.gravity = jget<float>(j, "gravity", 0.0f);
    a.lungeSpeed = jget<float>(j, "lungeSpeed", 260.0f);
    a.knockback = jget<float>(j, "knockback", 170.0f);
    a.summonId = jstr(j, "summonId", "glowmite");
    a.summonCount = std::clamp(jget<int>(j, "summonCount", 2), 1, 8);
    a.maxSummoned = std::clamp(jget<int>(j, "maxSummoned", 4), 1, 16);
    a.laserLength = jget<float>(j, "laserLength", 320.0f);
    a.sweepDegrees = jget<float>(j, "sweepDegrees", 0.0f);
    a.sound = jstr(j, "sound");
    a.telegraphSound = jstr(j, "telegraphSound", "sounds/enemy_telegraph.wav");
    if (j.contains("origin") && j["origin"].is_array() && j["origin"].size() == 2) {
        a.hasOrigin = true;
        a.origin = vec2FromJson(j["origin"], {});
    }
    a.projectileRadius = std::clamp(jget<float>(j, "projectileRadius", 0.0f), 0.0f, 40.0f);
    a.hitEffect = jstr(j, "hitEffect");
    a.slow = std::clamp(jget<float>(j, "slow", 0.0f), 0.0f, 1.0f);
    a.slowDuration = std::clamp(jget<float>(j, "slowDuration", a.slow > 0 ? 1.5f : 0.0f), 0.0f, 10.0f);
    a.stun = std::clamp(jget<float>(j, "stun", 0.0f), 0.0f, 5.0f);
    a.poison = std::clamp(jget<float>(j, "poison", 0.0f), 0.0f, kPoisonMax);  // simulation 57
    a.burn = std::clamp(jget<float>(j, "burn", 0.0f), 0.0f, kBurnMax);
    a.quake = jget<bool>(j, "quake", false);
    a.explosionRadius = std::clamp(jget<float>(j, "explosionRadius", 0.0f), 0.0f, 200.0f);
    a.lead = std::clamp(jget<float>(j, "lead", 0.0f), 0.0f, 1.0f);
    a.bursts = std::clamp(jget<int>(j, "bursts", 1), 1, 8);
    a.burstInterval = std::clamp(jget<float>(j, "burstInterval", 0.3f), 0.05f, 3.0f);
    a.homing = std::clamp(jget<float>(j, "homing", 0.0f), 0.0f, 12.0f);
    a.homingTime = std::clamp(jget<float>(j, "homingTime", 1.2f), 0.0f, 6.0f);
    a.stagger = std::clamp(jget<float>(j, "stagger", 0.0f), 0.0f, 1.0f);
    a.leapTime = std::clamp(jget<float>(j, "leapTime", 0.8f), 0.3f, 2.0f);
    a.rainHeight = std::clamp(jget<float>(j, "rainHeight", 220.0f), 40.0f, 800.0f);
    a.warningEffect = jstr(j, "warningEffect", "eruption_warning_fire");
    a.eruptionEffect = jstr(j, "eruptionEffect", "eruption_fire");
    a.beamColor = colorFromJson(j.value("color", Json()), a.beamColor);
    a.beamTexture = jstr(j, "beamTexture", "");
    a.beamWidth = std::clamp(jget<float>(j, "beamWidth", 14.0f), 4.0f, 48.0f);
    a.duration = std::clamp(jget<float>(j, "duration", 0.0f), 0.0f, 60.0f);
    a.pull = std::clamp(jget<float>(j, "pull", 0.0f), 0.0f, 140.0f);  // never as fast as the player runs
    a.radius = std::clamp(jget<float>(j, "radius", 0.0f), 0.0f, 600.0f);
    a.height = std::clamp(jget<float>(j, "height", 0.0f), 0.0f, 600.0f);
    a.bounces = std::clamp(jget<int>(j, "bounces", 0), 0, 6);
    a.arms = std::clamp(jget<int>(j, "arms", 0), 0, 8);
    a.grip = std::clamp(jget<float>(j, "grip", 0.0f), 0.0f, 1.0f);
    a.look = jstr(j, "look", "");
    a.vulnerability = std::clamp(jget<float>(j, "vulnerability", 0.0f), 0.0f, 4.0f);
    a.armor = std::clamp(jget<float>(j, "armor", 0.0f), 0.0f, 1.0f);
    a.curse = std::clamp(jget<float>(j, "curse", 0.0f), 0.0f, 1.0f);
    a.shot.read(j);  // projectiles à comportement (ShotRules)
    return a;
}

Json BossPhase::toJson() const {
    Json j = {{"name", name},
              {"hpThreshold", hpThreshold},
              {"attacks", attacks},
              {"speedMultiplier", speedMultiplier},
              {"cooldownMultiplier", cooldownMultiplier},
              {"enterText", enterText},
              {"summonOnEnter", summonOnEnter},
              {"combo", combo},
              {"telegraphMultiplier", telegraphMultiplier}};
    // 2.33: written only when set (the phases of before keep their fingerprints).
    if (enrageTime > 0) j["enrageTime"] = enrageTime;
    if (!animation.empty()) j["animation"] = animation;
    if (lightColor.a > 0) j["lightColor"] = lightColor.toHex();
    if (!enterSound.empty()) j["enterSound"] = enterSound;
    // 2.56: the Phénix's rebirth and its ashes (written only when set).
    if (rebirth > 0) j["rebirth"] = rebirth;
    if (ashes) j["ashes"] = true;
    // 2.57: the Liche's phylactery (written only when set).
    if (!phylactery.empty()) j["phylactery"] = phylactery;
    // 2.58: the Titan's heat gauge and its stall (written only when set).
    if (heat > 0) j["heat"] = heat;
    if (!stall.empty()) j["stall"] = stall;
    return j;
}

BossPhase BossPhase::fromJson(const Json& j) {
    BossPhase p;
    p.name = jstr(j, "name", "Phase");
    p.hpThreshold = std::clamp(jget<float>(j, "hpThreshold", 1.0f), 0.0f, 1.0f);
    if (j.contains("attacks") && j["attacks"].is_array())
        for (const auto& a : j["attacks"])
            if (a.is_string()) p.attacks.push_back(a.get<std::string>());
    p.speedMultiplier = std::clamp(jget<float>(j, "speedMultiplier", 1.0f), 0.2f, 4.0f);
    p.cooldownMultiplier = std::clamp(jget<float>(j, "cooldownMultiplier", 1.0f), 0.1f, 4.0f);
    p.enterText = jstr(j, "enterText");
    p.summonOnEnter = jget<bool>(j, "summonOnEnter", false);
    p.combo = std::clamp(jget<int>(j, "combo", 1), 1, 5);
    p.telegraphMultiplier = std::clamp(jget<float>(j, "telegraphMultiplier", 1.0f), 0.4f, 2.0f);
    p.enrageTime = std::clamp(jget<float>(j, "enrageTime", 0.0f), 0.0f, 3600.0f);
    p.animation = jstr(j, "animation", "");
    if (j.contains("lightColor")) p.lightColor = colorFromJson(j["lightColor"], Color{0, 0, 0, 0});
    p.enterSound = jstr(j, "enterSound", "");
    p.rebirth = std::clamp(jget<float>(j, "rebirth", 0.0f), 0.0f, 1.0f);
    p.ashes = jget<bool>(j, "ashes", false);
    p.phylactery = jstr(j, "phylactery", "");
    p.heat = std::clamp(jget<float>(j, "heat", 0.0f), 0.0f, 1.0f);
    p.stall = jstr(j, "stall", "");
    return p;
}

Json EnemyEgg::toJson() const {
    Json r = {{"hp", rage.hp},
              {"speedMultiplier", rage.speedMultiplier},
              {"damageMultiplier", rage.damageMultiplier},
              {"cooldownMultiplier", rage.cooldownMultiplier},
              {"scaleMultiplier", rage.scaleMultiplier},
              {"tint", rage.tint.toHex()},
              {"anim", rage.anim}};
    if (rage.hasLight) r["light"] = {{"color", rage.lightColor.toHex()}, {"radius", rage.lightRadius}};
    if (rage.score >= 0) r["score"] = rage.score;
    Json j = {{"hatchSeconds", hatchSeconds}, {"hp", hp}, {"anim", anim}, {"size", cosmic::toJson(size)}, {"rage", r}};
    if (!rageId.empty()) j["rageId"] = rageId;
    return j;
}

EnemyEgg EnemyEgg::fromJson(const Json& j) {
    EnemyEgg e;
    e.hatchSeconds = std::clamp(jget<float>(j, "hatchSeconds", 6.0f), 1.0f, 60.0f);
    e.hp = std::clamp(jget<float>(j, "hp", 3.0f), 0.1f, 10000.0f);
    e.anim = jstr(j, "anim", "egg");
    e.size = vec2FromJson(j.value("size", Json()), e.size);
    e.size.x = std::clamp(e.size.x, 2.0f, 400.0f);
    e.size.y = std::clamp(e.size.y, 2.0f, 400.0f);
    e.rageId = jstr(j, "rageId", "");
    const Json r = jfield(j, "rage", Json::object());
    if (r.is_object()) {
        e.rage.hp = std::clamp(jget<float>(r, "hp", 0.0f), 0.0f, 10000.0f);
        e.rage.speedMultiplier = std::clamp(jget<float>(r, "speedMultiplier", 1.0f), 0.2f, 4.0f);
        e.rage.damageMultiplier = std::clamp(jget<float>(r, "damageMultiplier", 1.0f), 0.0f, 4.0f);
        e.rage.cooldownMultiplier = std::clamp(jget<float>(r, "cooldownMultiplier", 1.0f), 0.1f, 4.0f);
        e.rage.scaleMultiplier = std::clamp(jget<float>(r, "scaleMultiplier", 1.0f), 0.5f, 2.0f);
        if (r.contains("tint")) e.rage.tint = colorFromJson(r["tint"], Color::white());
        if (r.contains("light") && r["light"].is_object()) {
            e.rage.hasLight = true;
            e.rage.lightColor = colorFromJson(r["light"].value("color", Json()), e.rage.lightColor);
            e.rage.lightRadius = std::clamp(jget<float>(r["light"], "radius", e.rage.lightRadius), 0.0f, 1000.0f);
        }
        if (r.contains("score")) e.rage.score = std::clamp(jget<int>(r, "score", 0), 0, 100000);
        e.rage.anim = jstr(r, "anim", "rage");
    }
    return e;
}

EnemyDefinition::EnemyDefinition() { damageMultipliers.fill(1.0f); }

const AttackDef* EnemyDefinition::attack(const std::string& attackId) const {
    for (const auto& a : attacks)
        if (a.id == attackId) return &a;
    return nullptr;
}

Json EnemyDefinition::toJson() const {
    Json j;
    j["format"] = "cosmic.enemy";
    j["id"] = id;
    j["name"] = name;
    j["description"] = description;
    j["family"] = familyId(family);
    j["animation"] = animation;
    j["size"] = cosmic::toJson(size);
    j["scale"] = scale;
    j["hp"] = hp;
    j["contactDamage"] = contactDamage;
    j["speed"] = speed;
    j["chaseSpeedMultiplier"] = chaseSpeedMultiplier;
    j["flying"] = flying;
    j["knockbackResist"] = knockbackResist;
    j["detectionRange"] = detectionRange;
    j["attackRange"] = attackRange;
    j["loseRange"] = loseRange;
    j["needsLineOfSight"] = needsLineOfSight;
    j["movement"] = movementId(movement);
    j["reaction"] = reactionId(reaction);
    j["fleeHealthRatio"] = fleeHealthRatio;
    // 2.76.0: written only when it is not the default: the definitions of before, and the fingerprints of
    // the levels that use them, stay the same (records kept).
    if (fleeMaxDistance != kFleeMaxDistance) j["fleeMaxDistance"] = fleeMaxDistance;
    j["preferredDistance"] = preferredDistance;
    j["hopVelocity"] = hopVelocity;
    Json atk = Json::array();
    for (const auto& a : attacks) atk.push_back(a.toJson());
    j["attacks"] = atk;
    j["powers"] = {{"teleport", {{"enabled", canTeleport}, {"cooldown", teleportCooldown}, {"range", teleportRange}}},
                   {"defend", {{"enabled", canDefend}, {"duration", defendDuration}, {"cooldown", defendCooldown}}},
                   {"reinforcements", {{"enabled", callsReinforcements}, {"radius", alertRadius}}}};
    Json mult = Json::object();
    for (int i = 0; i < static_cast<int>(DamageType::Count); ++i)
        if (damageMultipliers[i] != 1.0f) mult[damageTypeId(static_cast<DamageType>(i))] = damageMultipliers[i];
    j["damageMultipliers"] = mult;
    Json drop = Json::array();
    for (const auto& d : drops) drop.push_back({{"type", d.type}, {"chance", d.chance}});
    j["rewards"] = {{"score", scoreValue}, {"drops", drop}};
    if (!deathSpawnId.empty() && deathSpawnCount > 0) j["deathSpawn"] = {{"id", deathSpawnId}, {"count", deathSpawnCount}};
    // 2.107: written only when it has one (the definitions of before keep their fingerprints).
    if (egg) j["egg"] = egg->toJson();
    writeMechanics(j);  // 2.109: the other opt-in mechanics, each only when present
    j["light"] = {{"color", lightColor.toHex()}, {"radius", lightRadius}};
    if (tint != Color::white()) j["tint"] = tint.toHex();
    if (!variantOf.empty()) j["variantOf"] = variantOf;
    if (tutorial) j["tutorial"] = true;
    if (!raid.empty()) j["raid"] = raid;
    if (!outremonde.empty()) j["outremonde"] = outremonde;
    if (!bossKind.empty()) j["bossKind"] = bossKind;
    if (!elderOf.empty()) j["elderOf"] = elderOf;
    j["sounds"] = {{"hurt", hurtSound}, {"death", deathSound}, {"alert", alertSound}};
    if (isBoss) {
        Json ph = Json::array();
        for (const auto& p : phases) ph.push_back(p.toJson());
        j["boss"] = {{"title", bossTitle}, {"phases", ph}};
        if (enrageTime > 0) j["boss"]["enrageTime"] = enrageTime;
        if (barIcon != "portrait") j["boss"]["barIcon"] = barIcon;
        if (!barColor.empty()) j["boss"]["barColor"] = barColor;
        if (darkPhase > 0) j["boss"]["darkPhase"] = darkPhase;
        if (!finalAttacks.empty()) j["boss"]["finalAttacks"] = finalAttacks;
        if (!finalText.empty()) j["boss"]["finalText"] = finalText;
    }
    return j;
}

EnemyDefinition EnemyDefinition::fromJson(const Json& j) {
    EnemyDefinition d;
    d.id = jstr(j, "id");
    d.name = jstr(j, "name", d.id);
    d.description = jstr(j, "description");
    d.family = enumFromId(jstr(j, "family", "ground"), &familyId, EnemyFamily::Ground);
    d.animation = jstr(j, "animation", d.animation);
    d.size = vec2FromJson(j.value("size", Json()), d.size);
    d.size.x = std::clamp(d.size.x, 2.0f, 400.0f);
    d.size.y = std::clamp(d.size.y, 2.0f, 400.0f);
    d.scale = std::clamp(jget<float>(j, "scale", 1.0f), 0.25f, 4.0f);
    d.hp = std::clamp(jget<float>(j, "hp", 2.0f), 0.1f, 10000.0f);
    d.contactDamage = std::clamp(jget<float>(j, "contactDamage", 1.0f), 0.0f, 50.0f);
    d.speed = std::clamp(jget<float>(j, "speed", 40.0f), 0.0f, 1000.0f);
    d.chaseSpeedMultiplier = std::clamp(jget<float>(j, "chaseSpeedMultiplier", 1.6f), 0.1f, 5.0f);
    d.flying = jget<bool>(j, "flying", false);
    d.knockbackResist = std::clamp(jget<float>(j, "knockbackResist", 0.0f), 0.0f, 1.0f);
    d.detectionRange = std::max(0.0f, jget<float>(j, "detectionRange", 140.0f));
    d.attackRange = std::max(0.0f, jget<float>(j, "attackRange", 28.0f));
    d.loseRange = std::max(d.detectionRange, jget<float>(j, "loseRange", 260.0f));
    d.needsLineOfSight = jget<bool>(j, "needsLineOfSight", true);
    d.movement = enumFromId(jstr(j, "movement", "patrol"), &movementId, MovementType::Patrol);
    d.reaction = enumFromId(jstr(j, "reaction", "chase"), &reactionId, ReactionType::Chase);
    d.fleeHealthRatio = std::clamp(jget<float>(j, "fleeHealthRatio", 0.0f), 0.0f, 1.0f);
    d.fleeMaxDistance = std::clamp(jget<float>(j, "fleeMaxDistance", EnemyDefinition::kFleeMaxDistance), 16.0f, 480.0f);
    d.preferredDistance = jget<float>(j, "preferredDistance", 110.0f);
    d.hopVelocity = jget<float>(j, "hopVelocity", 220.0f);
    if (j.contains("attacks") && j["attacks"].is_array())
        for (const auto& a : j["attacks"]) d.attacks.push_back(AttackDef::fromJson(a));
    if (j.contains("powers")) {
        const Json& p = j["powers"];
        if (p.contains("teleport")) {
            d.canTeleport = jget<bool>(p["teleport"], "enabled", false);
            d.teleportCooldown = jget<float>(p["teleport"], "cooldown", 4.0f);
            d.teleportRange = jget<float>(p["teleport"], "range", 110.0f);
        }
        if (p.contains("defend")) {
            d.canDefend = jget<bool>(p["defend"], "enabled", false);
            d.defendDuration = jget<float>(p["defend"], "duration", 1.2f);
            d.defendCooldown = jget<float>(p["defend"], "cooldown", 3.5f);
        }
        if (p.contains("reinforcements")) {
            d.callsReinforcements = jget<bool>(p["reinforcements"], "enabled", false);
            d.alertRadius = jget<float>(p["reinforcements"], "radius", 220.0f);
        }
    }
    if (j.contains("damageMultipliers") && j["damageMultipliers"].is_object())
        for (auto& [k, v] : j["damageMultipliers"].items())
            if (v.is_number()) d.damageMultipliers[static_cast<size_t>(damageTypeFromId(k))] = std::clamp(v.get<float>(), -4.0f, 10.0f);  // 2.109: < 0 heals
    if (j.contains("deathSpawn") && j["deathSpawn"].is_object()) {
        d.deathSpawnId = jstr(j["deathSpawn"], "id");
        d.deathSpawnCount = std::clamp(jget<int>(j["deathSpawn"], "count", 2), 0, 6);
    }
    if (j.contains("egg") && j["egg"].is_object()) d.egg = EnemyEgg::fromJson(j["egg"]);
    d.readMechanics(j);  // 2.109
    if (j.contains("rewards")) {
        d.scoreValue = jget<int>(j["rewards"], "score", 100);
        if (j["rewards"].contains("drops") && j["rewards"]["drops"].is_array())
            for (const auto& dj : j["rewards"]["drops"])
                d.drops.push_back({jstr(dj, "type", "energy_orb"), std::clamp(jget<float>(dj, "chance", 0.5f), 0.0f, 1.0f)});
    }
    if (j.contains("light")) {
        d.lightColor = colorFromJson(j["light"].value("color", Json()), d.lightColor);
        d.lightRadius = jget<float>(j["light"], "radius", d.lightRadius);
    }
    if (j.contains("tint")) d.tint = colorFromJson(j["tint"], Color::white());
    d.variantOf = jstr(j, "variantOf", "");
    d.tutorial = jget<bool>(j, "tutorial", false);
    d.raid = jstr(j, "raid");
    d.outremonde = jstr(j, "outremonde");
    d.bossKind = jstr(j, "bossKind");
    d.elderOf = jstr(j, "elderOf");
    if (j.contains("sounds")) {
        d.hurtSound = jstr(j["sounds"], "hurt", d.hurtSound);
        d.deathSound = jstr(j["sounds"], "death", d.deathSound);
        d.alertSound = jstr(j["sounds"], "alert", d.alertSound);
    }
    if (j.contains("boss") && j["boss"].is_object()) {
        d.isBoss = true;
        d.bossTitle = jstr(j["boss"], "title", d.name);
        d.enrageTime = std::clamp(jget<float>(j["boss"], "enrageTime", 0.0f), 0.0f, 3600.0f);
        d.barIcon = jstr(j["boss"], "barIcon", "portrait");
        d.barColor = jstr(j["boss"], "barColor", "");
        d.darkPhase = std::clamp(jget<int>(j["boss"], "darkPhase", 0), 0, 8);
        if (j["boss"].contains("finalAttacks") && j["boss"]["finalAttacks"].is_array())
            for (const auto& a : j["boss"]["finalAttacks"])
                if (a.is_string() && d.finalAttacks.size() < 12) d.finalAttacks.push_back(a.get<std::string>());
        d.finalText = jstr(j["boss"], "finalText", "");
        if (j["boss"].contains("phases") && j["boss"]["phases"].is_array())
            for (const auto& p : j["boss"]["phases"]) d.phases.push_back(BossPhase::fromJson(p));
        std::stable_sort(d.phases.begin(), d.phases.end(), [](const auto& a, const auto& b) { return a.hpThreshold > b.hpThreshold; });
    }
    return d;
}

}  // namespace cosmic
