// The Stellar Core (2.7): the star at the centre of the system, opened once the three planets
// are completed. "L'Arène des Échos" chains the sixteen guardians (the four of Aethra since 2.19)
// without any healing and with
// one life; "Le Cœur de l'Étoile" is the final level of the plan (maquette NiveauFinal).

#include <algorithm>
#include <set>
#include <string>

#include "engine/audio/AudioSystem.h"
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

TEST_CASE("stellar core: the star opens after Glacior, with enough medal stars (2.172, 2.174)") {
    ContentDatabase content;
    content.reload();
    const PlanetData* star = content.planet("noyau");
    CHECK(star != nullptr);
    if (!star) return;
    CHECK(star->levels.size() == 3);  // 2.33: Le Cœur d'une Étoile Mourante
    CHECK(star->unlock == "planet:glacior");
    CHECK(star->stars == 18);
    RecordsManager records;
    Progression p;
    p.unlockAll = false;
    p.records = &records;
    CHECK(!p.planetUnlocked(*star, content));
    for (const char* planet : {"sylvanox", "pyralis", "glacior"})
        for (const auto& id : content.planet(planet)->levels) p.markCompleted(id);
    CHECK(!p.planetUnlocked(*star, content));  // the worlds are done, but no medal star yet
    for (const char* planet : {"sylvanox", "pyralis", "glacior"})
        for (const auto& id : content.planet(planet)->levels) records.getOrCreate(id).bestMedal = Medal::Bronze;
    CHECK(p.campaignStars(content) == 12);  // a bronze everywhere: 12 of the 18 stars
    CHECK(!p.planetUnlocked(*star, content));
    for (const char* planet : {"sylvanox", "pyralis"}) records.getOrCreate(content.planet(planet)->levels.front()).bestMedal = Medal::Platinum;
    CHECK(p.campaignStars(content) == 18);  // two platinums: +3 each
    CHECK(p.planetUnlocked(*star, content));
    Progression fresh;
    fresh.unlockAll = false;
    fresh.markCompleted(star->levels.front());  // 2.174: a level played before does not open its world any more
    CHECK(!fresh.planetUnlocked(*star, content));
    fresh.unlockAll = true;  // admin / test setting: everything
    CHECK(fresh.planetUnlocked(*content.planet("aethra"), content));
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
        if (e->isBoss && e->variantOf.empty() && e->id != "astrarque" && e->phases.size() < 8 && e->raid.empty() && e->id.rfind("dragon_", 0) != 0)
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
    CHECK_NEAR(a->enrageTime, 90.0f, 0.01f);
    CHECK(a->tint != Color::white());
    CHECK(a->barIcon == "star");
    for (const auto& d : a->drops) CHECK(d.type != "health_orb");
}

TEST_CASE("campaign: the levels of a world open one by one, each asking a few more medal stars (2.174)") {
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
    for (const auto& id : pyralis->levels) need.push_back(p.levelStars(*content.level(id), content));
    CHECK((need == std::vector<int>{6, 7, 9, 10}));
    CHECK(p.levelStars(*content.level("sylvanox_01"), content) == 0);
    const LevelEntry& second = *content.level(pyralis->levels[1]);
    p.markCompleted(pyralis->levels[0]);
    CHECK(!p.levelUnlocked(second, content));  // the first one done, but 0 stars of the 7
    for (const char* id : {"sylvanox_01", "sylvanox_02", "sylvanox_03"}) records.getOrCreate(id).bestMedal = Medal::Silver;
    CHECK(p.campaignStars(content) == 6);
    CHECK(!p.levelUnlocked(second, content));
    records.getOrCreate("sylvanox_04").bestMedal = Medal::Bronze;
    CHECK(p.levelUnlocked(second, content));
    // Revealed once: a save of before 2.174 takes what is open as seen; then each opening is returned once.
    Progression r;
    r.unlockAll = false;
    r.records = &records;
    CHECK(r.takeReveals(content, true).empty());  // seeded: Sylvanox was open
    CHECK(r.revealSeeded);
    CHECK(r.takeReveals(content, true).empty());
    for (const auto& id : pyralis->levels) r.markCompleted(id);
    for (const char* id : {"sylvanox_01", "sylvanox_02", "sylvanox_03", "sylvanox_04"}) r.markCompleted(id);
    for (const auto& id : pyralis->levels) records.getOrCreate(id).bestMedal = Medal::Silver;  // 7 + 8 = 15 stars
    std::vector<std::string> opened = r.takeReveals(content, true);
    std::sort(opened.begin(), opened.end());
    CHECK((opened == std::vector<std::string>{"glacior", "pyralis"}));
    CHECK(r.takeReveals(content, true).empty());
    CHECK(r.revealed.count("level:" + content.planet("glacior")->levels.front()) == 1);  // opened with its world
    records.getOrCreate("sylvanox_04").bestMedal = Medal::Gold;  // 17 stars: Glacior's second level needs 13
    r.markCompleted(content.planet("glacior")->levels.front());
    CHECK((r.takeReveals(content, false, "glacior") == std::vector<std::string>{content.planet("glacior")->levels[1]}));
    Progression all;
    all.unlockAll = true;  // test setting, admin preview: nothing revealed nor marked
    CHECK(all.takeReveals(content, true).empty());
    CHECK(all.revealed.empty());
}
