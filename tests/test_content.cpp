// Integrity of the shipped content: every enemy, power, planet and level references
// assets, clips, projectiles and ids that exist.

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/levels/DecorAtlas.h"
#include "game/levels/ObjectTypes.h"
#include "game/levels/TerrainRenderer.h"
#include "game/online/LevelFingerprint.h"
#include "game/planets/PlanetData.h"
#include "game/powers/Power.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
struct Env {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    Env() {
        content.reload();
        res.init(nullptr, &audio);
    }
};

// Problems are collected so that one run lists all of them.
std::vector<std::string> g_problems;
void fail(const std::string& what) { g_problems.push_back(what); }
void report() {
    for (const auto& p : g_problems) std::cout << "  " << p << "\n";
    bool ok = g_problems.empty();
    g_problems.clear();
    CHECK(ok);
}
}  // namespace

TEST_CASE("content: every enemy has its sheet, clips, projectiles and references") {
    Env env;
    auto projectiles = env.res.animation("animations/projectiles.json");
    CHECK(projectiles != nullptr);
    // The other sheets (Projectile.h): each one there, with its texture, and a clip in one sheet only (another's would never show).
    std::map<std::string, std::string> sheetOf;  // clip → its sheet
    if (projectiles)
        for (const auto& [name, _] : projectiles->clips) sheetOf[name] = projectiles->sourcePath;
    for (const std::string rel : kMoreProjectiles) {
        auto more = env.res.animationIfExists(rel);
        if (!more) {
            fail(rel + " : planche de tirs manquante");
            continue;
        }
        if (!env.res.exists(more->texturePath)) fail(rel + " : planche " + more->texturePath + " manquante");
        for (const auto& [name, _] : more->clips) {
            if (drawnProjectile(name)) fail(rel + " : clip " + name + " déjà dessiné par le jeu");
            if (const auto [it, added] = sheetOf.emplace(name, rel); !added) fail(rel + " : clip " + name + " déjà dans " + it->second);
        }
    }
    // The game finds a clip in the sheet that has it, the first one before the others.
    const std::vector<AnimationSetPtr> more = moreProjectileSheets(env.res);
    for (const auto& [name, rel] : sheetOf) {
        const AnimationSetPtr sheet = projectileSheet(projectiles, more, name);
        if (!sheet || sheet->sourcePath != rel) fail("clip " + name + " : non lu dans " + rel);
    }
    CHECK(projectileSheet(projectiles, more, "clip_inconnu") == projectiles);
    int bosses = 0;
    for (const EnemyDefinition* d : env.content.enemies()) {
        if (!d->builtin) continue;
        auto anim = env.res.animation(d->animation);
        if (!anim || !env.res.exists(anim->texturePath)) {
            fail("animation manquante pour " + d->id + " : " + d->animation);
            continue;
        }
        if (!anim->clip("idle")) fail(d->id + " : clip idle manquant");
        if (!anim->clip("hurt")) fail(d->id + " : clip hurt manquant");
        if (!anim->clip("death")) fail(d->id + " : clip death manquant");
        if (d->canTeleport && (!anim->clip("teleport_out") || !anim->clip("teleport_in")) && !d->flying)
            fail(d->id + " : clips de téléportation manquants");
        if (d->canDefend && !anim->clip("defend")) fail(d->id + " : clip defend manquant");
        for (const AttackDef& a : d->attacks) {
            if (a.type != AttackType::Contact && !anim->clip(a.telegraphAnim) && a.telegraphAnim != "telegraph")
                fail(d->id + "/" + a.id + " : clip " + a.telegraphAnim + " manquant");
            if (a.type != AttackType::Contact && !anim->clip(a.attackAnim) && a.attackAnim != "attack")
                fail(d->id + "/" + a.id + " : clip " + a.attackAnim + " manquant");
            if ((a.isProjectileType() || a.type == AttackType::CloudShot) && !sheetOf.count(a.projectile) &&
                !drawnProjectile(a.projectile))
                fail(d->id + "/" + a.id + " : projectile " + a.projectile + " inconnu");
            if (a.type == AttackType::Summon && !env.content.enemy(a.summonId))
                fail(d->id + "/" + a.id + " : renfort " + a.summonId + " inconnu");
            if (!a.sound.empty() && !env.res.exists(a.sound)) fail(d->id + " : son " + a.sound + " manquant");
            // What the editor copies or publishes keeps the attack's looks...
            const AttackDef back = AttackDef::fromJson(a.toJson());
            if (back.look != a.look || (a.type == AttackType::Rain && back.warningEffect != a.warningEffect))
                fail(d->id + "/" + a.id + " : apparence perdue à l'écriture");
        }
        // ... and the fingerprints of the levels ignore them.
        const Json played = gameplayEnemyJson(*d);
        for (const auto& a : played["attacks"]) {
            if (a.contains("look") || (jstr(a, "type") == "rain" && a.contains("warningEffect")))
                fail(d->id + "/" + jstr(a, "id") + " : apparence dans l'empreinte");
        }
        if (d->deathSpawnCount > 0 && !env.content.enemy(d->deathSpawnId))
            fail(d->id + " : division en " + d->deathSpawnId + " inconnue");
        for (const auto& s : {d->hurtSound, d->deathSound, d->alertSound})
            if (!s.empty() && !env.res.exists(s)) fail(d->id + " : son " + s + " manquant");
        if (d->isBoss) {
            ++bosses;
            CHECK(!d->phases.empty());
            for (const BossPhase& ph : d->phases)
                for (const auto& id : ph.attacks)
                    if (!d->attack(id)) fail(d->id + " : phase " + ph.name + " → attaque " + id + " inconnue");
        }
    }
    report();
    CHECK(env.content.enemies().size() >= 48);
    CHECK(bosses >= 9);
}

TEST_CASE("content: every power has a behaviour, an icon and its sounds") {
    Env env;
    for (const char* id : {"dash", "wave", "shield", "impulse", "teleport", "glide", "ground_pound", "charge_shot",
                           "grapple", "triple_jump"}) {
        const PowerDefinition* p = env.content.power(id);
        if (!p) {
            fail(std::string("pouvoir manquant : ") + id);
            continue;
        }
        CHECK(PowerRegistry::instance().has(p->behavior));
        if (!p->sound.empty() && !env.res.exists(p->sound)) fail(std::string(id) + " : son " + p->sound + " manquant");
        CHECK(p->icon >= 0 && p->icon < 10);
    }
    auto unlock = env.res.animation("animations/power_unlock.json");
    CHECK(unlock != nullptr);
    for (const char* id : {"glide", "ground_pound", "charge_shot", "grapple", "triple_jump"})
        if (unlock && !unlock->clip(id)) fail(std::string("tablette sans symbole : ") + id);
    auto nova = env.res.animation("animations/nova.json");
    CHECK(nova != nullptr);
    for (const char* c : {"glide", "pound_dive", "pound_land", "charge", "shoot", "grapple", "grapple_pull"})
        if (nova && !nova->clip(c)) fail(std::string("animation du joueur manquante : ") + c);
    report();
}

TEST_CASE("content: object types reference existing assets") {
    Env env;
    // Every terrain material offered by the editor is drawn with its own tileset.
    if (const ObjectTypeInfo* solid = ObjectTypes::find("solid"))
        for (const auto& p : solid->props)
            if (p.key == "material")
                for (const auto& m : p.options) {
                    if (!TerrainRenderer::supportsMaterial(m)) fail("matériau non rendu : " + m);
                    if (!env.res.exists("textures/tiles/" + m + ".json")) fail("tuiles manquantes : " + m);
                }
    if (auto pj = env.res.json("textures/tiles/platforms.json"))
        if (const ObjectTypeInfo* ow = ObjectTypes::find("oneway"))
            for (const auto& p : ow->props)
                if (p.key == "style")
                    for (const auto& st : p.options)
                        if (!(*pj)["styles"].contains(st)) fail("style de plateforme sans sprite : " + st);
    for (const auto& t : ObjectTypes::all())
        for (const auto& a : t.assets)
            if (!env.res.exists(a)) fail("type " + t.id + " : asset manquant " + a);
    report();
}

TEST_CASE("content: every official level is complete and coherent") {
    Env env;
    auto platforms = env.res.json("textures/tiles/platforms.json");
    CHECK(platforms.has_value());
    int levels = 0;
    for (const PlanetData* planet : env.content.planets()) {
        for (const std::string& levelId : planet->levels) {
            const LevelEntry* entry = env.content.level(levelId);
            if (!entry) {
                fail("planète " + planet->id + " : niveau " + levelId + " introuvable");
                continue;
            }
            std::string err;
            auto level = env.content.loadLevel(levelId, &err);
            if (!level) {
                fail(levelId + " : " + err);
                continue;
            }
            ++levels;
            if (level->planet != planet->id) fail(levelId + " : planète " + level->planet + " ≠ " + planet->id);
            int starts = 0, exits = 0, checkpoints = 0, bosses = 0;
            for (const LevelObject& o : level->objects) {
                if (!ObjectTypes::find(o.type)) fail(levelId + "/" + o.id + " : type inconnu " + o.type);
                if (o.type == "player_start") ++starts;
                if (o.type == "exit") ++exits;
                if (o.type == "checkpoint") ++checkpoints;
                if (o.type == "enemy") {
                    const EnemyDefinition* d = env.content.enemy(o.propStr("enemy"));
                    if (!d) fail(levelId + "/" + o.id + " : ennemi inconnu " + o.propStr("enemy"));
                    else if (o.prop<bool>("boss", false)) ++bosses;
                }
                if (o.type == "solid" && !env.res.exists("textures/tiles/" + o.propStr("material", "ruin_stone") + ".json"))
                    fail(levelId + "/" + o.id + " : matériau sans tuiles " + o.propStr("material"));
                if (o.type == "oneway" && platforms && !(*platforms)["styles"].contains(o.propStr("style", "ruin_bridge")))
                    fail(levelId + "/" + o.id + " : style de plateforme inconnu " + o.propStr("style"));
                if (o.type == "power_unlock" && !env.content.power(o.propStr("power")))
                    fail(levelId + "/" + o.id + " : pouvoir inconnu " + o.propStr("power"));
                if (o.type == "decor" && !DecorAtlas::shared(env.res).find(o.propStr("sprite")))
                    fail(levelId + "/" + o.id + " : décor inconnu " + o.propStr("sprite"));
            }
            if (starts != 1) fail(levelId + " : " + std::to_string(starts) + " départs");
            if (exits < 1) fail(levelId + " : pas de sortie");
            // A one-life level (challenge mode, no fall allowed: the boss rush) has no checkpoint.
            bool oneLife = level->timerMode == TimerMode::Challenge && level->challengeMaxDeaths == 0;
            if (checkpoints < 3 && !oneLife) fail(levelId + " : moins de 3 checkpoints");
            if (bosses < 1) fail(levelId + " : pas de boss");
            for (const auto& p : level->startPowers)
                if (!env.content.power(p)) fail(levelId + " : pouvoir de départ inconnu " + p);
            for (const auto& a : {level->music, level->bossMusic, level->ambience})
                if (!a.empty() && !env.res.exists(a)) fail(levelId + " : audio manquant " + a);
            for (const auto& bg : level->background)
                if (!env.res.exists(bg.texture)) fail(levelId + " : fond manquant " + bg.texture);
            if (level->intro.steps.empty()) fail(levelId + " : pas de cinématique d'intro");
            if (level->outro.steps.empty()) fail(levelId + " : pas de cinématique de fin");
            // A few seconds of simulation (intro included) must run without problems.
            WorldServices s{env.res, env.audio, env.content, nullptr, 0.0f, 1.0f};
            GameWorld w(s, WorldMode::Play);
            if (!w.load(*level)) {
                fail(levelId + " : chargement du monde impossible");
                continue;
            }
            for (int i = 0; i < 360; ++i) w.fixedUpdate(PlayerInput{}, 1.0f / 120.0f);
        }
    }
    report();
    CHECK(levels >= 9);
}

TEST_CASE("content: the campaign's planets in the order they are played (main menu)") {
    ContentDatabase content;
    content.reload();
    std::vector<std::string> ids;
    for (const PlanetData* p : content.campaignPlanets()) ids.push_back(p->id);
    // Every shipped world with levels, once; the adventure starts on Sylvanox.
    CHECK(ids.size() == content.planets().size());
    CHECK(!ids.empty() && ids.front() == "sylvanox");
    for (const char* id : {"sylvanox", "pyralis", "glacior", "aethra", "noyau", "confins"})
        CHECK(std::count(ids.begin(), ids.end(), std::string(id)) == 1);
    // Each after the planets it waits for.
    auto at = [&](const std::string& id) { return std::find(ids.begin(), ids.end(), id) - ids.begin(); };
    CHECK(at("sylvanox") < at("pyralis"));
    CHECK(at("pyralis") < at("glacior"));
    CHECK(at("glacior") < at("aethra"));
    CHECK(at("glacior") < at("noyau"));
}
