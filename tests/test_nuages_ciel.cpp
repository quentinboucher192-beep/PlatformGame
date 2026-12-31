// La Mer de nuages, five more creatures (nuages_ciel in tools/contentgen/outremonde.py): rules the engine already has, aimed
// at the void under the clouds. The Zébrelle's column of lightning (« sunbeam »), the Alourdine's ring that makes jumps heavy
// (« hex »), the Jumeclairs' thread of lightning that hurts (« link » with a beam), the Crèvenue's marks on Nova's cloud and
// never over the void (« glyph »), the Givron's frost on the clouds (« frost_floor ») while it never leaves its own.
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

// A check that ends the test case when it fails (what follows needs it).
#define REQUIRE(cond)        \
    do {                     \
        CHECK(cond);         \
        if (!(cond)) return; \
    } while (0)

namespace {
constexpr float kDt = 1.0f / 120.0f;
constexpr float kFloor = 800.0f;  // far below: the room's floor, never reached by these tests
constexpr float kCloud = 600.0f;  // the top of Nova's cloud (x 640..760)

ContentDatabase& content() {
    static ContentDatabase* c = nullptr;
    if (!c) {
        c = new ContentDatabase();
        c->reload();
    }
    return *c;
}

/// A room 2400 px wide, a ceiling at 260, and clouds (one-way platforms 6 tiles wide) at 600 and 520 with nothing between them;
/// Nova on the first, at x 700.
struct Sky {
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    Sky() {
        res.init(nullptr, &audio);
        LevelData l = LevelData::makeEmpty("test_nuages_ciel", "Test", "aethra");
        l.intro.steps.clear();
        for (auto& o : l.objects)
            if (o.type == "solid") o.rect = {0, kFloor, 2400, 160};
        auto add = [&](const char* id, const char* type, Rect r) {
            LevelObject o;
            o.id = id;
            o.type = type;
            o.layer = "terrain";
            o.rect = r;
            l.objects.push_back(o);
        };
        add("ceiling", "solid", {0, 260, 2400, 32});
        add("nuage_nova", "oneway", {640, kCloud, 120, 16});
        add("nuage_loin", "oneway", {1040, kCloud - 80, 96, 16});
        add("nuage_givron", "oneway", {1300, kCloud, 96, 16});
        WorldServices s{res, audio, content(), nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Arena);
        w->seedGameplay(5);
        w->load(l);
        w->silent = true;
        w->player().spawn(*w, {700, kCloud}, false, false);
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
    /// The friction of the one-way collider whose top is at (x, y).
    float grip(float x, float y) const {
        for (const Collider& c : w->physics().colliders())
            if (c.enabled && c.kind == ColliderKind::OneWay && c.box.x <= x && x < c.box.right() && std::abs(c.box.y - y) < 1.0f)
                return c.friction;
        return -1.0f;
    }
};
}  // namespace

TEST_CASE("nuages ciel: five natives of the Mer de nuages, four of them fly, the fifth never leaves its cloud") {
    struct Want {
        const char* id;
        AttackType type;
        bool flying;
    };
    const Want want[] = {{"zebrelle", AttackType::Sunbeam, true}, {"alourdine", AttackType::Hex, true},
                         {"jumeclair", AttackType::Lunge, true}, {"crevenue", AttackType::Glyph, true},
                         {"givron", AttackType::FrostFloor, false}};
    for (const Want& x : want) {
        const EnemyDefinition* d = content().enemy(x.id);
        CHECK(d != nullptr);
        if (!d) continue;
        CHECK(d->outremonde == "nuages");
        CHECK(!d->isBoss && d->bossKind.empty());
        CHECK(d->flying == x.flying);
        // 2.241 (créatures plus dangereuses): the Alourdine and the Givron got a second blow; the first stays theirs.
        CHECK(!d->attacks.empty() && d->attacks.size() <= 2 && d->attacks[0].type == x.type);
    }
    const EnemyDefinition* g = content().enemy("givron");
    const EnemyDefinition* j = content().enemy("jumeclair");
    if (!g || !j) return;
    // A creature that falls into the black hole is lost: nothing pushes the Givron off its cloud.
    CHECK(g->movement == MovementType::Stationary && g->knockbackResist >= 1.0f && g->speed == 0.0f);
    CHECK(j->link && j->link->beamDamage > 0.0f && j->link->reviveSeconds > 0.0f);
}

TEST_CASE("nuages ciel: the Zébrelle's column falls on Nova where she stands, down through her cloud") {
    Sky r;
    Enemy* e = r.spawn("zebrelle", {900, 420});
    REQUIRE(e != nullptr);
    CHECK(e->forceAttack(*r.w, "trait_de_foudre"));
    const int hp = r.p().health;
    bool hit = false;
    for (int i = 0; i < 360 && !hit; ++i) {
        r.step();
        hit = r.p().health < hp;
    }
    CHECK(hit);
}

TEST_CASE("nuages ciel: the Zébrelle's column is announced: Nova who leaves it in time is spared") {
    Sky r;
    Enemy* e = r.spawn("zebrelle", {900, 420});
    REQUIRE(e != nullptr);
    CHECK(e->forceAttack(*r.w, "trait_de_foudre"));
    const int hp = r.p().health;
    // Its wind-up (0.8 s) aims at her; then she is on the other cloud, far from the mark.
    r.steps(100);
    r.p().teleportTo({1088, kCloud - 80});
    for (int i = 0; i < 360; ++i) r.step();
    CHECK(r.p().health == hp);
}

TEST_CASE("nuages ciel: the Alourdine's ring makes Nova's jumps heavy if she stays in it, not if she leaves it") {
    {
        Sky r;
        Enemy* e = r.spawn("alourdine", {760, 440});
        REQUIRE(e != nullptr);
        CHECK(e->forceAttack(*r.w, "cercle_pesant"));
        bool cursed = false;
        for (int i = 0; i < 480 && !cursed; ++i) {
            r.step();
            cursed = r.p().cursed();
        }
        CHECK(cursed);
    }
    {
        Sky r;
        Enemy* e = r.spawn("alourdine", {760, 440});
        REQUIRE(e != nullptr);
        CHECK(e->forceAttack(*r.w, "cercle_pesant"));
        r.steps(90);  // the ring laid round her (its wind-up: 0.7 s), not yet closed
        r.p().teleportTo({1088, kCloud - 80});
        bool cursed = false;
        for (int i = 0; i < 480 && !cursed; ++i) {
            r.step();
            cursed = r.p().cursed();
        }
        CHECK(!cursed);
    }
}

TEST_CASE("nuages ciel: two Jumeclairs pair up and their thread of lightning hurts Nova who crosses it") {
    Sky r;
    Enemy* a = r.spawn("jumeclair", {560, 500});
    Enemy* b = r.spawn("jumeclair", {760, 500});
    REQUIRE(a && b);
    r.steps(2);
    CHECK(a->mech().partner == b->uid() && b->mech().partner == a->uid());
    const int hp = r.p().health;
    bool hit = false;
    for (int i = 0; i < 240 && !hit; ++i) {
        // Nova held across the line between them, wherever they drift.
        const Vec2 mid = (a->box.center() + b->box.center()) * 0.5f;
        r.p().teleportTo({mid.x, mid.y + r.p().box.h * 0.5f});
        r.step();
        hit = r.p().health < hp;
    }
    CHECK(hit);
}

TEST_CASE("nuages ciel: the Crèvenue marks Nova's cloud and nothing else; staying on it costs a heart, leaving it does not") {
    {
        Sky r;
        Enemy* e = r.spawn("crevenue", {900, 440});
        REQUIRE(e != nullptr);
        CHECK(e->forceAttack(*r.w, "grele_marquee"));
        r.steps(110);  // its wind-up: the marks are traced
        const int marks = r.w->hazards().runeCount(e->uid());
        CHECK(marks >= 1 && marks <= 3);
        const int hp = r.p().health;
        bool hit = false;
        for (int i = 0; i < 480 && !hit; ++i) {
            r.step();
            hit = r.p().health < hp;
        }
        CHECK(hit);
    }
    {
        Sky r;
        Enemy* e = r.spawn("crevenue", {900, 440});
        REQUIRE(e != nullptr);
        CHECK(e->forceAttack(*r.w, "grele_marquee"));
        r.steps(110);
        r.p().teleportTo({1088, kCloud - 80});  // on the other cloud
        const int hp = r.p().health;
        for (int i = 0; i < 480; ++i) r.step();
        CHECK(r.p().health == hp);
    }
}

TEST_CASE("nuages ciel: the Givron freezes the clouds around it, and does not budge off its own") {
    Sky r;
    Enemy* g = r.spawn("givron", {1348, kCloud});
    REQUIRE(g != nullptr);
    r.steps(30);
    const Vec2 home = g->box.bottomCenter();
    CHECK(std::abs(home.y - kCloud) < 1.0f);
    CHECK(r.grip(700, kCloud) == 1.0f);
    CHECK(g->forceAttack(*r.w, "haleine_de_givre"));
    bool frozen = false;
    for (int i = 0; i < 240 && !frozen; ++i) {
        r.step();
        frozen = r.grip(700, kCloud) > 0.0f && r.grip(700, kCloud) < 0.2f;
    }
    CHECK(frozen);                                      // Nova's cloud, 650 px away
    CHECK(r.grip(1088, kCloud - 80) < 0.2f);           // the higher one too
    // A blow does not move it: it would fall into the black hole.
    DamageInfo d;
    d.amount = 1.0f;
    d.type = DamageType::Melee;
    d.source = home + Vec2{-30.0f, -8.0f};
    d.knockback = 400.0f;
    d.fromPlayer = true;
    CHECK(g->takeDamage(*r.w, d));
    r.steps(120);
    CHECK(std::abs(g->box.bottomCenter().x - home.x) < 1.0f && std::abs(g->box.bottomCenter().y - home.y) < 1.0f);
    // The frost melts (4.5 s): the clouds hold again.
    r.steps(120 * 5);
    CHECK(r.grip(700, kCloud) == 1.0f);
}
