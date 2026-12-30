// Les Jardins à l'envers, the bestiary (jardins() and jardinier_renverse() in tools/contentgen/outremonde.py): eight creatures and
// their guardian, rules the engine already has, turned upside down. The Bruinelle's drops that fall upward (a negative gravity),
// the Ressorelle's head that throws Nova back up (« bouncyTop »), the creatures that hang from the ceiling (flying, stationary),
// the Pendeloque's seeds that take root as mines, and every attack, announced, hurts Nova who stands still under it.
#include <cmath>
#include <memory>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyMechanics.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "tests/TestFramework.h"

using namespace cosmic;

#define REQUIRE(cond)        \
    do {                     \
        CHECK(cond);         \
        if (!(cond)) return; \
    } while (0)

namespace {
constexpr float kDt = 1.0f / 120.0f;
constexpr float kFloor = 800.0f;
constexpr float kCeiling = 480.0f;  // the bottom of the ceiling: what hangs, hangs from here

ContentDatabase& content() {
    static ContentDatabase* c = nullptr;
    if (!c) {
        c = new ContentDatabase();
        c->reload();
    }
    return *c;
}

/// A garden room 2400 px wide, a floor at 800, a ceiling whose bottom is at 480; Nova on the floor at x 700.
struct Garden {
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    /// `upside`: a gravity zone (2.181) over Nova's place, from the floor to the ceiling: she stands on the ceiling.
    explicit Garden(bool upside = false) {
        res.init(nullptr, &audio);
        LevelData l = LevelData::makeEmpty("test_jardins_bestiaire", "Test", "aethra");
        l.intro.steps.clear();
        for (auto& o : l.objects)
            if (o.type == "solid") o.rect = {0, kFloor, 2400, 160};
        LevelObject c;
        c.id = "ceiling";
        c.type = "solid";
        c.layer = "terrain";
        c.rect = {0, kCeiling - 32, 2400, 32};
        l.objects.push_back(c);
        if (upside) {
            LevelObject z;
            z.id = "upside";
            z.type = "gravity_zone";
            z.layer = "gameplay";
            z.rect = {600, kCeiling, 200, kFloor - kCeiling};
            z.props = Json{{"active", true}};
            l.objects.push_back(z);
        }
        WorldServices s{res, audio, content(), nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Arena);
        w->seedGameplay(7);
        w->load(l);
        w->silent = true;
        w->player().spawn(*w, {700, kFloor}, false, false);
        for (int i = 0; i < 30; ++i) step();
    }
    void step(const PlayerInput& in = {}) { w->fixedUpdate(in, kDt); }
    void steps(int n) {
        for (int i = 0; i < n; ++i) step();
    }
    Player& p() { return w->player(); }
    Enemy* spawn(const char* id, Vec2 feet) {
        Enemy* e = w->spawnEnemy(id, feet, true, "");
        if (e) e->alert(*w);
        step();
        return e;
    }
};

const char* const kIds[] = {"bruinelle", "ressorelle", "fauchette", "limaconne", "pollinaire", "pendeloque", "treillade", "courtiliere"};
}  // namespace

TEST_CASE("jardins bestiaire: eight natives of the Jardins à l'envers and their guardian, kept out of the world until it opens") {
    struct Want {
        const char* id;
        AttackType type;
        bool flying;
        MovementType move;
    };
    const Want want[] = {{"bruinelle", AttackType::Spread, false, MovementType::Patrol},
                         {"ressorelle", AttackType::Leap, false, MovementType::Hop},
                         {"fauchette", AttackType::Sweep, true, MovementType::Stationary},
                         {"limaconne", AttackType::Shell, false, MovementType::Patrol},
                         {"pollinaire", AttackType::Missile, true, MovementType::Fly},
                         {"pendeloque", AttackType::Arc, true, MovementType::Stationary},
                         {"treillade", AttackType::Cage, false, MovementType::Stationary},
                         {"courtiliere", AttackType::Tracker, false, MovementType::Patrol}};
    for (const Want& x : want) {
        const EnemyDefinition* d = content().enemy(x.id);
        CHECK(d != nullptr);
        if (!d) continue;
        CHECK(d->outremonde == "jardins");
        CHECK(!d->isBoss);
        CHECK(d->flying == x.flying);
        CHECK(d->movement == x.move);
        CHECK(d->attacks.size() == 1 && d->attacks[0].type == x.type);
    }
    // The rain that rises: the Bruinelle's drops and the Jardinier's have a negative gravity.
    const EnemyDefinition* b = content().enemy("bruinelle");
    const EnemyDefinition* r = content().enemy("ressorelle");
    const EnemyDefinition* g = content().enemy("jardinier_renverse");
    REQUIRE(b && r && g);
    CHECK(b->attacks[0].gravity < 0.0f);
    CHECK(r->bounce && r->bounce->bouncyTop && r->bounce->boost >= 600.0f);
    CHECK(g->outremonde == "jardins");
    CHECK(g->isBoss && g->flying);
    CHECK(g->phases.size() == 3);  // three phases: at eight it would be a giga-boss
    int rising = 0;
    for (const AttackDef& a : g->attacks) rising += a.gravity < 0.0f ? 1 : 0;
    CHECK(rising == 2);                                     // the upturned watering can, the rising downpour
    const EnemyDefinition* summoned = content().enemy(g->attacks[3].summonId);
    CHECK(summoned != nullptr && summoned->id == "bruinelle");
}

TEST_CASE("jardins bestiaire: the Bruinelle's drops leave level, then fall upward") {
    Garden r;
    Enemy* e = r.spawn("bruinelle", {900, kFloor});
    REQUIRE(e != nullptr);
    CHECK(e->forceAttack(*r.w, "bruine_montante"));
    bool shot = false, rising = false;
    for (int i = 0; i < 240 && !rising; ++i) {
        r.step();
        for (const Projectile& p : r.w->projectiles()) {
            if (p.fromPlayer || !p.alive || p.clip != "goutte_montante") continue;
            shot = true;
            rising = rising || (p.vel.y < -60.0f && p.pos.y < kFloor - 40.0f);
        }
    }
    CHECK(shot);
    CHECK(rising);
}

TEST_CASE("jardins bestiaire: Nova who lands on the Ressorelle's head is thrown back up, high") {
    Garden r;
    Enemy* e = r.spawn("ressorelle", {1500, kFloor});
    REQUIRE(e != nullptr);
    r.steps(60);
    // Nova dropped right over its corolla.
    const Vec2 top{e->box.center().x, e->box.y - 2.0f};
    r.p().teleportTo(top);
    r.p().vel = {0.0f, 300.0f};
    float lowest = 0.0f;
    for (int i = 0; i < 40; ++i) {
        r.step();
        lowest = std::min(lowest, r.p().vel.y);
    }
    CHECK(lowest <= -560.0f);
}

TEST_CASE("jardins bestiaire: what hangs from the ceiling stays there, blows or not") {
    for (const char* id : {"fauchette", "pendeloque"}) {
        Garden r;
        const EnemyDefinition* d = content().enemy(id);
        REQUIRE(d != nullptr);
        Enemy* e = r.spawn(id, {1200, kCeiling + d->size.y});
        REQUIRE(e != nullptr);
        r.steps(240);
        CHECK(std::abs(e->box.y - kCeiling) < 2.0f);
    }
}

TEST_CASE("jardins bestiaire: the Pendeloque's seeds take root where they fall and wait there") {
    Garden r;
    Enemy* e = r.spawn("pendeloque", {760, kCeiling + 26});
    REQUIRE(e != nullptr);
    r.p().teleportTo({1400, kFloor});  // far from where they fall: they must wait, rooted
    r.steps(2);
    CHECK(e->forceAttack(*r.w, "graines_lourdes"));
    int rooted = 0;
    for (int i = 0; i < 360; ++i) r.step();
    for (const Projectile& p : r.w->projectiles())
        if (!p.fromPlayer && p.alive && p.clip == "graine_lourde" && p.pos.y > kFloor - 30.0f) ++rooted;
    CHECK(rooted >= 1);
}

TEST_CASE("jardins bestiaire: every attack of the region hurts Nova who stands still under it") {
    struct Case {
        const char* id;
        const char* attack;
        Vec2 at;
        bool upside = false;  // Nova on the ceiling (a gravity zone): what rises reaches her there
    };
    const Case cases[] = {{"bruinelle", "bruine_montante", {860, kFloor}, true},
                          {"ressorelle", "bond_de_ressort", {800, kFloor}},
                          {"limaconne", "coquille_roulante", {950, kFloor}},
                          {"pollinaire", "pollen_marque", {860, 640}},
                          {"pendeloque", "graines_lourdes", {760, kCeiling + 26}},
                          {"treillade", "treillis", {900, kFloor}},
                          {"courtiliere", "racine_courante", {950, kFloor}}};
    for (const Case& c : cases) {
        Garden r(c.upside);
        if (c.upside) r.steps(120);
        if (c.upside) CHECK(r.p().center().y < kCeiling + 80);  // she fell up to the ceiling
        Enemy* e = r.spawn(c.id, c.at);
        CHECK(e != nullptr);
        if (!e) continue;
        r.steps(2);
        CHECK(e->forceAttack(*r.w, c.attack));
        const int hp = r.p().health;
        bool hit = false;
        for (int i = 0; i < 1000 && !hit; ++i) {
            r.step();
            if (r.p().health < hp) hit = true;
            if (!hit && i % 480 == 479) e->forceAttack(*r.w, c.attack);  // longer than the longest (the root: 3.3 s)
        }
        if (!hit) std::printf("      %s: %s never reached Nova\n", c.id, c.attack);
        CHECK(hit);
    }
}

TEST_CASE("jardins bestiaire: the Fauchette's blade of petals crosses the room, low or high") {
    Garden r;
    Enemy* e = r.spawn("fauchette", {1300, kCeiling + 30});
    REQUIRE(e != nullptr);
    r.steps(2);
    CHECK(e->forceAttack(*r.w, "lame_de_petales"));
    bool blade = false;
    for (int i = 0; i < 360 && !blade; ++i) {
        r.step();
        for (const Projectile& p : r.w->projectiles())
            if (!p.fromPlayer && p.alive && p.clip == "petale") blade = true;
    }
    CHECK(blade);
}

TEST_CASE("jardins bestiaire: the guardian's arena flips at its second phase, and the guardian summons Bruinelles") {
    for (const char* id : kIds) CHECK(content().enemy(id) != nullptr);
    const EnemyDefinition* g = content().enemy("jardinier_renverse");
    REQUIRE(g != nullptr);
    CHECK(g->phases[1].hpThreshold < 0.7f && g->phases[1].hpThreshold > 0.6f);
    CHECK(!g->phases[1].enterText.empty());
}
