// « Des boss plus durs » (simulation 57): how hard each guardian and champion of L'Outremonde is for Nova's plain blade.
// The robot of tests/test_nuages_boss.cpp (kept beside the boss, a blow every 20 steps), but NOT invulnerable: every heart
// it loses is counted (its hearts filled again at once, so that it lasts the fight), with the blows that took them and the
// time of the fight. The table is printed with COSMIC_BOSS_BENCH=1 (it takes a few minutes); without it, three bosses only
// are fought and checked to fall. COSMIC_BOSS_BENCH=campagne: the bosses of the campaign instead (its planets, the Arène
// des Échos, Drakonys and the Confins; neither the raids nor the tutorial's), in the same bare arena.
//   COSMIC_BOSS_BENCH=1 build/bin/cosmic_tests "boss bench"
//   COSMIC_BOSS_BENCH=campagne build/bin/cosmic_tests "boss bench"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
constexpr float kDt = 1.0f / 120.0f;
constexpr float kFloor = 800.0f;

ContentDatabase& content() {
    static ContentDatabase* c = nullptr;
    if (!c) {
        c = new ContentDatabase();
        c->reload();
    }
    return *c;
}

struct Arena {
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    Arena() {
        res.init(nullptr, &audio);
        LevelData l = LevelData::makeEmpty("test_boss_bench", "Test", "aethra");
        l.intro.steps.clear();
        for (auto& o : l.objects)
            if (o.type == "solid") o.rect = {0, 800, 2400, 160};
        LevelObject o;
        o.id = "ceiling";
        o.type = "solid";
        o.layer = "terrain";
        o.rect = {0, 300, 2400, 32};
        l.objects.push_back(o);
        WorldServices s{res, audio, content(), nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Arena);
        w->seedGameplay(7);
        w->load(l);
        w->silent = true;
        w->player().spawn(*w, {700, kFloor}, false, false);
        for (int i = 0; i < 30; ++i) w->fixedUpdate({}, kDt);
    }
};

struct Result {
    bool won = false;
    float seconds = 0.0f;
    int blows = 0;   // times its hearts went down (a blow, or a heart of poison / burn)
    int hearts = 0;  // hearts lost in all
};

/// The guardians and champions of L'Outremonde (their fiches: data/enemies, `"outremonde"` and a `"boss"`).
std::vector<std::string> outremondeBosses() {
    std::vector<std::string> ids;
    for (const EnemyDefinition* d : content().enemies())
        if (d && d->isBoss && !d->outremonde.empty()) ids.push_back(d->id);
    std::sort(ids.begin(), ids.end());
    return ids;
}

/// The bosses of the campaign (tools/contentgen/campagne_boss_durs.py): every built-in boss outside L'Outremonde, the
/// raids and the tutorial.
std::vector<std::string> campaignBosses() {
    std::vector<std::string> ids;
    for (const EnemyDefinition* d : content().enemies())
        if (d && d->isBoss && d->builtin && !d->tutorial && d->raid.empty() && d->outremonde.empty()) ids.push_back(d->id);
    std::sort(ids.begin(), ids.end());
    return ids;
}

Result fight(const std::string& id, float limit) {
    Arena r;
    Result out;
    const EnemyDefinition* def = content().enemy(id);
    if (!def) return out;
    const Vec2 feet{1200.0f, def->flying ? kFloor - 160.0f : kFloor};
    Enemy* boss = r.w->spawnEnemy(id, feet, true, "");
    if (!boss) return out;
    boss->alert(*r.w);
    r.w->startBoss(*boss);
    r.w->fixedUpdate({}, kDt);  // in the world from the next step
    // What falls with it (a boss that divides: its brood), by its « deathSpawn » chain.
    std::vector<std::string> ids{id};
    for (const EnemyDefinition* d = def; d && !d->deathSpawnId.empty(); d = content().enemy(d->deathSpawnId)) ids.push_back(d->deathSpawnId);
    Player& p = r.w->player();
    const int steps = static_cast<int>(limit * 120.0f);
    for (int i = 0; i < steps; ++i) {
        bool left = false;
        const Enemy* t = nullptr;
        for (const auto& e : r.w->enemies()) {
            if (!e->alive() || std::find(ids.begin(), ids.end(), e->def().id) == ids.end()) continue;
            left = true;
            if (!e->intangible() && (!t || distance(e->center(), p.center()) < distance(t->center(), p.center()))) t = e.get();
        }
        if (!left) {
            out.won = true;
            out.seconds = static_cast<float>(i) / 120.0f;
            return out;
        }
        PlayerInput in;
        if (t && p.alive()) {
            const float side = t->center().x >= 1200.0f ? -1.0f : 1.0f;
            p.teleportTo({t->center().x - side * (t->box.w * 0.5f + 10.0f), std::min(kFloor, t->center().y + 11.0f)});
            in.move = {side, 0.0f};
            in.held[static_cast<int>(side > 0 ? Action::MoveRight : Action::MoveLeft)] = true;
            if (i % 20 == 0) in.pressed[static_cast<int>(Action::Attack)] = in.held[static_cast<int>(Action::Attack)] = true;
        }
        const int before = p.health;
        r.w->fixedUpdate(in, kDt);
        if (p.health < before) {
            ++out.blows;
            out.hearts += before - p.health;
        }
        if (!p.alive()) {  // never: its hearts are filled at once; a fall out of the arena, back on its feet
            p.spawn(*r.w, {700, kFloor}, false, false);
        }
        p.health = p.maxHealth();
    }
    out.seconds = limit;
    return out;
}
}  // namespace

TEST_CASE("boss bench: the guardians and champions of L'Outremonde, against the plain blade") {
    const char* bench = std::getenv("COSMIC_BOSS_BENCH");
    if (bench && std::string(bench) == "campagne") return;  // the next case
    const bool all = bench != nullptr;
    std::vector<std::string> ids = all ? outremondeBosses() : std::vector<std::string>{"aieule_racine", "fondeur", "leviathan_pale"};
    CHECK(ids.size() >= 3);
    if (all) std::printf("\n%-24s %-6s %8s %6s %7s\n", "boss", "gagné", "durée", "coups", "cœurs");
    for (const std::string& id : ids) {
        const Result res = fight(id, 420.0f);
        if (all) std::printf("%-24s %-6s %7.1fs %6d %7d\n", id.c_str(), res.won ? "oui" : "NON", res.seconds, res.blows, res.hearts);
        CHECK(res.won);
    }
}

TEST_CASE("boss bench: the bosses of the campaign, against the plain blade") {
    const char* bench = std::getenv("COSMIC_BOSS_BENCH");
    const bool all = bench && std::string(bench) == "campagne";
    if (bench && !all) return;  // the table of L'Outremonde only
    std::vector<std::string> ids = all ? campaignBosses() : std::vector<std::string>{"magmaroth", "dragon_braise"};
    CHECK(ids.size() >= 2);
    if (all) std::printf("\n%-24s %-6s %8s %6s %7s\n", "boss", "gagné", "durée", "coups", "cœurs");
    for (const std::string& id : ids) {
        const Result res = fight(id, 420.0f);
        if (all) std::printf("%-24s %-6s %7.1fs %6d %7d\n", id.c_str(), res.won ? "oui" : "NON", res.seconds, res.blows, res.hearts);
        if (!all) CHECK(res.won);  // the whole table: a boss its bare arena does not let fall is shown, not failed
    }
}
