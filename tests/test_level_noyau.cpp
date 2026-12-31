// The Stellar Core (2.7): the star at the centre of the system, opened once the three planets
// are completed. "L'Arène des Échos" chains the sixteen guardians (the four of Aethra since 2.19)
// without any healing and with
// one life; "Le Cœur de l'Étoile" is the final level of the plan (maquette NiveauFinal).

#include <algorithm>
#include <set>
#include <string>

#include "engine/audio/AudioSystem.h"
#include "engine/core/FileUtil.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/levels/LevelAnalyzer.h"
#include "game/progression/Progression.h"
#include "game/records/Records.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
bool isBossObject(const LevelObject& o) { return o.type == "enemy" && o.prop<bool>("boss", false); }
}  // namespace

namespace {
/// Every relic of these planets' levels found (records of the test).
void findRelics(RecordsManager& records, const ContentDatabase& content, std::initializer_list<const char*> planets) {
    for (const char* planet : planets)
        for (const auto& id : content.planet(planet)->levels) {
            auto& found = records.getOrCreate(id).relicsFound;
            found = content.level(id)->relics;
            std::sort(found.begin(), found.end());
        }
}
}  // namespace

TEST_CASE("stellar core: the star opens with 14 secret relics found, then « Débloquer » (2.178)") {
    ContentDatabase content;
    content.reload();
    const PlanetData* star = content.planet("noyau");
    CHECK(star != nullptr);
    if (!star) return;
    CHECK(star->levels.size() == 3);  // 2.33: Le Cœur d'une Étoile Mourante
    CHECK(star->relics == 14);
    RecordsManager records;
    Progression p;
    p.unlockAll = false;
    p.records = &records;
    CHECK(!p.planetUnlocked(*star, content));
    CHECK(!p.unlockPlanet(*star, content));  // no relic yet
    for (const char* planet : {"sylvanox", "pyralis", "glacior"})
        for (const auto& id : content.planet(planet)->levels) p.markCompleted(id);
    CHECK(!p.planetUnlocked(*star, content));  // the worlds before it done: nothing (2.178: only the relics count)
    findRelics(records, content, {"sylvanox"});
    CHECK(p.campaignRelics(content) == 9);
    CHECK(!p.unlockPlanet(*star, content));
    findRelics(records, content, {"pyralis"});
    CHECK(p.campaignRelics(content) == 21);  // 2.186: the Magma Tower has three
    CHECK(!p.planetUnlocked(*star, content));  // enough, until « Débloquer »
    CHECK(p.unlockPlanet(*star, content));
    CHECK(p.planetUnlocked(*star, content));
    CHECK(!p.unlockPlanet(*star, content));  // once
    Progression back;
    back.unlockAll = false;
    back.fromJson(p.toJson());
    CHECK(back.planetUnlocked(*star, content));  // saved
    Progression fresh;
    fresh.unlockAll = false;
    fresh.markCompleted(star->levels.front());  // a save of before 2.178: what was played stays open
    CHECK(fresh.planetUnlocked(*star, content));
    fresh.unlockAll = true;  // admin / test setting: everything
    CHECK(fresh.planetUnlocked(*content.planet("aethra"), content));
    // The server's numbers win over the data's; a bad id or value is ignored.
    Progression o;
    o.unlockAll = false;
    o.setRelicOverrides(Json::parse(R"({"planets": {"noyau": 0, "Bad id": 3}, "levels": {"noyau_02": "x", "noyau_03": 2000}})"));
    CHECK(o.relicOverrides.size() == 2);
    CHECK(o.planetUnlocked(*star, content));
    CHECK(o.levelRelics(*content.level("noyau_03"), content) == 999);
}

TEST_CASE("stellar core: the boss rush chains the sixteen guardians, no healing, one life") {
    ContentDatabase content;
    content.reload();
    auto level = content.loadLevel("noyau_01");
    CHECK(level.has_value());
    if (!level) return;
    std::set<std::string> originals;
    for (const auto& o : level->objects) {
        CHECK(o.type != "health_orb");
        CHECK(o.type != "heart");
        CHECK(o.type != "checkpoint");
        if (!isBossObject(o)) continue;
        const EnemyDefinition* d = content.enemy(o.propStr("enemy"));
        CHECK(d != nullptr);
        if (!d) continue;
        CHECK(!d->variantOf.empty());  // an echo
        originals.insert(d->variantOf);
        for (const auto& drop : d->drops) CHECK(drop.type != "health_orb");
    }
    CHECK(originals.size() == 16);
    for (const EnemyDefinition* e : content.enemies())
        // The Astrarque and the giga bosses (eight phases: Singularis 2.33, Pyrrhax 2.48) have no echo here, nor the
        // dragons of Drakonys (2.156: theirs are in L'Arène des Échos draconiques).
        if (e->isBoss && e->variantOf.empty() && e->id != "astrarque" && e->phases.size() < 8 && e->raid.empty() && e->outremonde.empty() &&
            e->id.rfind("dragon_", 0) != 0)
            CHECK(originals.count(e->id) == 1);
    CHECK(level->timerMode == TimerMode::Challenge);
    CHECK(level->challengeMaxDeaths == 0);
    CHECK(level->powerSlots() == 4);
    CHECK(analyzeLevel(*level, content).ok());
}

TEST_CASE("stellar core: a fallen echo leaves energy, never health") {
    ContentDatabase content;
    content.reload();
    ResourceManager res;
    AudioSystem audio;
    res.init(nullptr, &audio);
    LevelData l = LevelData::makeEmpty("test_echo", "Test", "sylvanox");
    l.intro.steps.clear();
    WorldServices s{res, audio, content, nullptr, 1.0f, 1.0f};
    GameWorld w(s, WorldMode::Arena);
    w.load(l);
    for (int i = 0; i < 30; ++i) w.fixedUpdate(PlayerInput{}, 1.0f / 120.0f);
    Enemy* e = w.spawnEnemy("echo_thornwarden", w.player().feet() + Vec2{420, 0}, true);
    CHECK(e != nullptr);
    if (!e) return;
    for (int i = 0; i < 2; ++i) w.fixedUpdate(PlayerInput{}, 1.0f / 120.0f);
    e->kill(w);
    int healthOrbs = 0, energyOrbs = 0;  // the most seen at once (the player is far away)
    for (int i = 0; i < 240; ++i) {
        w.fixedUpdate(PlayerInput{}, 1.0f / 120.0f);
        int h = 0, en = 0;
        for (const auto& ent : w.entities()) {
            h += ent->type() == "health_orb" ? 1 : 0;
            en += ent->type() == "energy_orb" ? 1 : 0;
        }
        healthOrbs = std::max(healthOrbs, h);
        energyOrbs = std::max(energyOrbs, en);
    }
    CHECK(healthOrbs == 0);
    CHECK(energyOrbs >= 1);
}

TEST_CASE("stellar core: the final level follows the plan") {
    ContentDatabase content;
    content.reload();
    auto level = content.loadLevel("noyau_02");
    CHECK(level.has_value());
    if (!level) return;
    std::set<std::string> bossIds;
    int ambushes = 0, checkpoints = 0, tablets = 0;
    for (const auto& o : level->objects) {
        if (isBossObject(o)) bossIds.insert(o.propStr("enemy"));
        if (o.type == "checkpoint") ++checkpoints;
        if (o.type == "power_unlock") ++tablets;
        if (o.type == "combat_zone") {
            bool boss = false;
            for (const auto& b : level->objects)
                if (isBossObject(b) && o.propStr("waves").find(b.id) != std::string::npos) boss = true;
            ambushes += boss ? 0 : 1;
        }
    }
    CHECK(bossIds.size() == 4);
    CHECK(bossIds.count("astrarque") == 1);
    CHECK(bossIds.count("echo_prime_sentinel") == 1);
    CHECK(bossIds.count("echo_frost_hydra") == 1);
    CHECK(bossIds.count("echo_forge_core") == 1);
    CHECK(ambushes == 5);
    CHECK(checkpoints >= 7);
    CHECK(tablets >= 8);  // the threshold's eight powers, plus the stations
    CHECK(level->powerSlots() == 4);
    CHECK(analyzeLevel(*level, content).ok());
}

TEST_CASE("stellar core: the Astrarque") {
    ContentDatabase content;
    content.reload();
    const EnemyDefinition* a = content.enemy("astrarque");
    CHECK(a != nullptr);
    if (!a) return;
    CHECK(a->isBoss);
    CHECK(a->phases.size() == 3);
    CHECK_NEAR(a->enrageTime, 60.0f, 0.01f);  // des boss plus durs (tools/contentgen/campagne_boss_durs.py): 90 s before
    CHECK(a->tint != Color::white());
    CHECK(a->barIcon == "star");
    for (const auto& d : a->drops) CHECK(d.type != "health_orb");
}

TEST_CASE("campaign: each level asks a number of secret relics, then « Débloquer » (2.178)") {
    ContentDatabase content;
    content.reload();
    RecordsManager records;
    Progression p;
    p.unlockAll = false;
    p.records = &records;
    const PlanetData* pyralis = content.planet("pyralis");
    CHECK(pyralis != nullptr);
    if (!pyralis) return;
    std::vector<int> need;
    for (const auto& id : pyralis->levels) need.push_back(p.levelRelics(*content.level(id), content));
    CHECK((need == std::vector<int>{4, 5, 6, 8}));
    CHECK(p.levelRelics(*content.level("sylvanox_01"), content) == 0);
    const LevelEntry& second = *content.level(pyralis->levels[1]);
    CHECK(!p.levelUnlocked(second, content));
    CHECK(!p.unlockLevel(second, content));  // 0 relic of the 5
    findRelics(records, content, {"sylvanox"});  // 9: the level before it need not be finished
    CHECK(!p.levelUnlocked(second, content));
    CHECK(p.unlockLevel(second, content));
    CHECK(p.levelUnlocked(second, content));
    CHECK(p.unlocked.count("level:" + second.id) == 1);
    // Revealed once: a save of before 2.174 takes what is open as seen; then each opening is returned once.
    Progression r;
    r.unlockAll = false;
    r.records = &records;
    CHECK(r.takeReveals(content, true).empty());  // seeded: Sylvanox was open
    CHECK(r.revealSeeded);
    CHECK(r.takeReveals(content, true).empty());
    CHECK(r.unlockPlanet(*pyralis, content));
    CHECK(r.unlockPlanet(*content.planet("glacior"), content));
    std::vector<std::string> opened = r.takeReveals(content, true);
    std::sort(opened.begin(), opened.end());
    CHECK((opened == std::vector<std::string>{"glacior", "pyralis"}));
    CHECK(r.takeReveals(content, true).empty());
    CHECK(r.revealed.count("level:" + content.planet("glacior")->levels.front()) == 1);  // opened with its world
    findRelics(records, content, {"pyralis"});  // 18: Glacior's second level asks 10
    CHECK(r.unlockLevel(*content.level(content.planet("glacior")->levels[1]), content));
    CHECK((r.takeReveals(content, false, "glacior") == std::vector<std::string>{content.planet("glacior")->levels[1]}));
    Progression all;
    all.unlockAll = true;  // test setting, admin preview: nothing revealed nor marked
    CHECK(all.takeReveals(content, true).empty());
    CHECK(all.revealed.empty());
}

TEST_CASE("campaign: server/src/campaignUnlocks.json has the planets' relic numbers (ADMINISTRATION › Config, 2.178)") {
    ContentDatabase content;
    content.reload();
    auto j = FileUtil::loadJson(fs::path(COSMIC_SOURCE_DIR) / "server" / "src" / "campaignUnlocks.json");
    CHECK((j.has_value() && j->is_array()));
    if (!j || !j->is_array()) return;
    CHECK(j->size() == content.campaignPlanets().size());
    for (const Json& sp : *j) {
        const PlanetData* p = content.planet(jstr(sp, "id"));
        CHECK(p != nullptr);
        if (!p) continue;
        CHECK(jget<int>(sp, "relics", -1) == p->relics);
        CHECK(sp["levels"].size() == p->levels.size());
        if (sp["levels"].size() != p->levels.size()) continue;
        for (size_t i = 0; i < p->levels.size(); ++i) {
            CHECK(jstr(sp["levels"][i], "id") == p->levels[i]);
            CHECK(jget<int>(sp["levels"][i], "relics", -1) == (i < p->levelRelics.size() ? p->levelRelics[i] : -2));
        }
    }
}
