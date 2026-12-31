// 2.210 (simulation 36), L'Outremonde: an enemy's `force` (written by tools/levelgen, further from the Seuil): its health,
// its blows and its worth × the force, its attacks (f + 1) / 2 times as often (Enemy::strengthen). Below 1, nothing changes.
#include <algorithm>
#include <cstdio>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/core/FileUtil.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/Entities.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
struct Three {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;

    Three() : Three({{"plain", {{"enemy", "souchard"}, {"patrol", 0}}},
                     {"strong", {{"enemy", "souchard"}, {"patrol", 0}, {"force", 2.0}}},
                     {"weak", {{"enemy", "souchard"}, {"patrol", 0}, {"force", 0.5}}}}) {}
    explicit Three(const std::vector<std::pair<std::string, Json>>& objects, float startX = 160) {
        content.reload();
        res.init(nullptr, &audio);
        LevelData l = LevelData::makeEmpty("test_force", "Test", "sylvanox");
        l.intro.steps.clear();
        l.timerMode = TimerMode::Unlimited;
        auto add = [&](const std::string& id, float x, Json props) {
            LevelObject o;
            o.id = id;
            o.type = "enemy";
            o.layer = "gameplay";
            o.rect = {x, 780, 20, 20};
            o.props = std::move(props);
            l.objects.push_back(o);
        };
        float x = 900;
        for (const auto& [id, props] : objects) add(id, std::exchange(x, x + 400), props);
        WorldServices s{res, audio, content, nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Play);
        w->load(l);
        w->startAt({startX, 800});
        w->fixedUpdate(PlayerInput{}, 1.0f / 120.0f);
    }
    Enemy* enemy(const std::string& id) {
        auto* es = dynamic_cast<EnemySpawnEntity*>(w->entity(id));
        return es ? es->enemy(*w) : nullptr;
    }
};
}  // namespace

TEST_CASE("outremonde force (2.210): its health, its blows and its worth times the force, its attacks more often; below 1 the same") {
    Three t;
    Enemy* a = t.enemy("plain");
    Enemy* b = t.enemy("strong");
    Enemy* c = t.enemy("weak");
    CHECK(a && b && c);
    CHECK(a->maxHp() > 0.0f && b->maxHp() == 2.0f * a->maxHp() && b->hp() == b->maxHp());
    CHECK(b->def().contactDamage == std::min(50.0f, 2.0f * a->def().contactDamage));
    // 2.222: at force 2 (band 4) the souchard also has its attack of 60 rooms and more (« Souche tremblante »).
    CHECK(a->def().attacks.size() == 1 && b->def().attacks.size() == 2 && b->def().attacks[1].id == "souche_tremblante");
    for (size_t i = 0; i < a->def().attacks.size(); ++i) CHECK(b->def().attacks[i].damage == std::min(50.0f, 2.0f * a->def().attacks[i].damage));
    CHECK(a->pressure() == 1.0f && b->pressure() == 1.5f);
    CHECK(b->def().scoreValue == 2 * a->def().scoreValue);
    CHECK(c->maxHp() == a->maxHp() && c->pressure() == 1.0f && c->def().contactDamage == a->def().contactDamage);
}

// 2.222 (simulation 41): health and blows apart, and the attacks of its band of distance (or those the site chose).
TEST_CASE("outremonde force (2.222): health and blows set apart; the attacks open by band, or those chosen") {
    const Json souchard{{"enemy", "souchard"}, {"patrol", 0}};
    auto with = [&](Json more) {
        Json j = souchard;
        j.update(more);
        return j;
    };
    Three t({{"plain", souchard},
             {"pv", with({{"forcePv", 1.5}})},
             {"coups", with({{"force", 1.5}, {"forcePv", 1.0}})},
             {"b2", with({{"force", 1.5}, {"forceCoups", 1.0}})},
             {"b3", with({{"force", 1.75}})},
             {"chosen", with({{"attaques", {"souche_tremblante"}}})},
             {"none", with({{"bande", 4}, {"attaques", Json::array()}})}});
    Enemy* plain = t.enemy("plain");
    Enemy* pv = t.enemy("pv");
    Enemy* coups = t.enemy("coups");
    Enemy* b2 = t.enemy("b2");
    Enemy* b3 = t.enemy("b3");
    Enemy* chosen = t.enemy("chosen");
    Enemy* none = t.enemy("none");
    CHECK(plain && pv && coups && b2 && b3 && chosen && none);
    if (!(plain && pv && coups && b2 && b3 && chosen && none)) return;
    const float dmg = plain->def().attacks[0].damage;
    CHECK(pv->maxHp() == 1.5f * plain->maxHp() && pv->def().attacks[0].damage == dmg && pv->pressure() == 1.0f);
    CHECK(coups->maxHp() == plain->maxHp() && coups->def().attacks[0].damage == std::min(50.0f, 1.5f * dmg) && coups->pressure() == 1.25f);
    CHECK(b2->maxHp() == 1.5f * plain->maxHp() && b2->def().attacks[0].damage == dmg);
    // The souchard's « Souche tremblante » opens at band 3 (60 rooms): not at force 1.5 (band 2), at 1.75 (band 3).
    CHECK(plain->def().attacks.size() == 1 && b2->def().attacks.size() == 1 && b3->def().attacks.size() == 2);
    CHECK(chosen->def().attacks.size() == 1 && chosen->def().attacks[0].id == "souche_tremblante");
    CHECK(none->def().attacks.empty());
}

// 2.223: the thorns of the Racines, since 2.225 the twelve of the third wave, since 2.227 the ten of the fourth, since 2.231 the ten of the fifth. Each one fights in the world, and its
// attack from further away opens at its band (the Épinette's hedge at band 2, the Ronceau's ground brambles at band 3...).
TEST_CASE("outremonde force (2.223): the thorns fight, and open their attack from further away at their band") {
    // base: the attacks it has from the start (des créatures plus vives, tools/contentgen/outremonde_creatures_vives.py: a
    // biter that only bit has its « Bond » from the start too: the crosselle, the impatiente, the cuscute, the drageonne).
    struct Plus { std::string attaque; int bande; size_t base; int monde; };
    const std::map<std::string, Plus> second = {
        {"ronceau", {"ronces_du_sol", 3, 1, 100}},         {"epinette", {"haie_d_epines", 2, 1, 100}},
        {"murelle", {"averse_de_mures", 3, 1, 100}},        {"glandin", {"grand_saut_de_gland", 2, 1, 100}},
        {"strobile", {"pluie_d_ecailles", 2, 1, 100}},      {"crosselle", {"crosse_deployee", 2, 2, 100}},
        {"chardonne", {"eventail_d_epines", 2, 1, 100}},    {"morillon", {"nuage_du_morillon", 3, 1, 100}},
        {"tracante", {"racine_affamee", 2, 1, 100}},        {"vesseloup", {"grande_bouffee", 3, 1, 20}},
        {"rossolis", {"glu_tenace", 3, 2, 10}},             {"lucelle", {"trois_lueurs", 2, 1, 100}},
        {"cetoine", {"charge_de_cetoine", 2, 1, 100}},      {"eventaille", {"bourrasque", 2, 1, 100}},
        {"pollinelle", {"couronne_pleine", 2, 1, 100}},     {"gousset", {"gousse_pleine", 2, 1, 100}},
        {"ortille", {"ortie_brulante", 2, 1, 4}},           {"libelline", {"pique_eclair", 2, 1, 100}},
        {"bourdonne", {"trois_pelotes", 2, 1, 100}},        {"resinelle", {"jet_balaye", 3, 1, 10}},
        {"lierrette", {"grappe_de_glu", 2, 1, 80}},         {"meandrine", {"double_meandre", 2, 1, 100}},
        {"bardane", {"capitules_en_grappe", 2, 1, 30}},     {"ecussonne", {"charge_d_ecusson", 2, 1, 100}},
        {"brumille", {"spirale_epaisse", 3, 1, 80}},        {"impatiente", {"cosse_tendue", 2, 2, 60}},
        {"belladone", {"bond_de_belladone", 2, 1, 40}},     {"virevolte", {"epines_folles", 2, 1, 30}},
        {"bulbille", {"trois_bulbilles", 2, 1, 60}},        {"nepenthe", {"grande_levre", 3, 1, 60}},
        {"guepine", {"pique_furieux", 2, 1, 80}},           {"noyelle", {"roulade_de_noyau", 2, 1, 60}},
        {"cuscute", {"fouet_tendu", 2, 2, 30}},             {"drageonne", {"rejet_soudain", 3, 2, 80}},
        {"grillonne", {"grand_coup_de_patte", 2, 1, 30}}};
    std::vector<std::pair<std::string, Json>> objects;
    for (const auto& [id, plus] : second)
        for (int bande : {2, 3}) objects.push_back({id + std::to_string(bande), {{"enemy", id}, {"patrol", 0}, {"bande", bande}}});
    Three t(objects);
    for (const auto& [id, plus] : second) {
        for (int bande : {2, 3}) {
            Enemy* e = t.enemy(id + std::to_string(bande));
            CHECK(e != nullptr);
            if (!e) continue;
            CHECK(e->def().outremonde == "racines");
            const bool ouverte = bande >= plus.bande;
            CHECK(e->def().attacks.size() == plus.base + (ouverte ? 1u : 0u));
            if (e->def().attacks.size() == plus.base + 1) CHECK(e->def().attacks.back().id == plus.attaque);
        }
    }
    // The world has them, deep enough: the generator turns one creature in three into a thorn from depth 10, and of the
    // others one in three (two in three for the fliers) into one of the third wave from its own depth.
    std::map<std::string, int> seen;
    for (const char* file : {"outremonde.json", "profondeurs.json"}) {
        const auto world = FileUtil::loadJson(fs::path(COSMIC_SOURCE_DIR) / "data" / "outremonde" / file);
        CHECK(world.has_value());
        if (!world) continue;
        for (const Json& o : (*world)["objects"])
            if (o.value("type", "") == "enemy") ++seen[o["props"].value("enemy", "")];
    }
    for (const auto& [id, plus] : second) {
        if (seen[id] < plus.monde) std::printf("  %s : %d dans le monde\n", id.c_str(), seen[id]);
        CHECK(seen[id] >= plus.monde);
    }
}

// 2.223 (simulation 42): « creature:attack » chosen on the site, an attack of another creature copied onto this one: the
// Souchard (melee) fires the Akène's « Aigrette chercheuse », with its own clips, from its own body, its blows on it too.
TEST_CASE("outremonde force (2.223): a creature borrows the attacks of another, fires them, the same each run") {
    const Json borrow{{"enemy", "souchard"}, {"patrol", 0}, {"forceCoups", 2.0}, {"attaques", {"akene:aigrette", "nobody:x", "akene:nope"}}};
    auto run = [&](std::vector<float>* trace) {
        Three t({{"borrow", borrow}}, 800);
        Enemy* e = t.enemy("borrow");
        CHECK(e != nullptr);
        if (!e) return 0;
        CHECK(e->def().attacks.size() == 1);
        const AttackDef& a = e->def().attacks[0];
        CHECK(a.id == "akene:aigrette" && a.type == AttackType::Projectile && a.projectile == "aigrette");
        CHECK(a.damage == 2.0f && !a.hasOrigin && a.telegraphAnim == "telegraph" && a.attackAnim == "attack");
        std::set<uint32_t> shots;
        for (int i = 0; i < 120 * 8; ++i) {
            t.w->fixedUpdate(PlayerInput{}, 1.0f / 120.0f);
            for (const Projectile& p : t.w->projectiles())
                if (p.owner == e->uid()) shots.insert(p.uid);
            if (trace) trace->insert(trace->end(), {e->box.x, e->box.y, t.w->player().box.x, t.w->player().box.y, static_cast<float>(t.w->projectiles().size())});
        }
        return static_cast<int>(shots.size());
    };
    std::vector<float> one, two;
    const int shots = run(&one);
    CHECK(shots >= 1);
    run(&two);
    CHECK(one == two);
}

// Any attack of any creature on another: it keeps them all, and fights with them without fault.
TEST_CASE("outremonde force (2.223): a creature with every attack of every other one fights on") {
    Json all = Json::array();
    for (const auto& e : fs::directory_iterator(fs::path(COSMIC_SOURCE_DIR) / "data" / "enemies")) {
        const auto d = FileUtil::loadJson(e.path());
        if (!d || !d->is_object() || d->contains("boss") || !(*d)["outremonde"].is_string()) continue;
        for (const Json& a : d->value("attacks", Json::array())) all.push_back((*d)["id"].get<std::string>() + ":" + a["id"].get<std::string>());
    }
    CHECK(all.size() >= 60);
    for (const char* who : {"souchard", "akene"}) {
        Three t({{"all", {{"enemy", who}, {"patrol", 0}, {"attaques", all}}}}, 800);
        Enemy* e = t.enemy("all");
        CHECK(e != nullptr);
        if (!e) continue;
        CHECK(e->def().attacks.size() == all.size());
        for (int i = 0; i < 120 * 20; ++i) t.w->fixedUpdate(PlayerInput{}, 1.0f / 120.0f);
        CHECK(t.w->entity("all") != nullptr);
    }
}
