// La Mer de nuages, its first three creatures (2.236): the Tonnebond's landing shakes the ground of its whole room (whoever
// stands on it is hurt and paralysed 1.5 s, inputs ignored; in the air: spared), the Piqueciel hangs right above Nova
// (reaction « above ») and dives in a chain, the Virebise's crescent comes back (an enemy shot « boomerang »).
#include <cmath>
#include <memory>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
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

/// A flat room 2400 px wide (a ceiling at 260), Nova standing at x 700.
struct Sky {
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    Sky() {
        res.init(nullptr, &audio);
        LevelData l = LevelData::makeEmpty("test_nuages", "Test", "aethra");
        l.intro.steps.clear();
        for (auto& o : l.objects)
            if (o.type == "solid") o.rect = {0, 800, 2400, 160};
        LevelObject o;
        o.id = "ceiling";
        o.type = "solid";
        o.layer = "terrain";
        o.rect = {0, 260, 2400, 32};
        l.objects.push_back(o);
        WorldServices s{res, audio, content(), nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Arena);
        w->seedGameplay(5);
        w->load(l);
        w->silent = true;
        w->player().spawn(*w, {700, kFloor}, false, false);
        for (int i = 0; i < 30; ++i) step();
    }
    void step(const PlayerInput& in = {}) { w->fixedUpdate(in, kDt); }
    Player& p() { return w->player(); }
    Enemy* spawn(const char* id, Vec2 feet) {
        Enemy* e = w->spawnEnemy(id, feet, true, "");
        if (e) e->alert(*w);
        step();
        return e;
    }
};

PlayerInput jump() {
    PlayerInput in;
    in.pressed[static_cast<int>(Action::Jump)] = in.held[static_cast<int>(Action::Jump)] = true;
    return in;
}
}  // namespace

TEST_CASE("nuages 2.236: their attacks read and write « stun », « quake » and the reaction « above »") {
    const EnemyDefinition* t = content().enemy("tonnebond");
    const EnemyDefinition* q = content().enemy("piqueciel");
    const EnemyDefinition* v = content().enemy("virebise");
    CHECK(t && q && v);
    if (!t || !q || !v) return;
    CHECK(t->outremonde == "nuages" && q->outremonde == "nuages" && v->outremonde == "nuages");
    CHECK(t->attacks.size() == 1 && t->attacks[0].type == AttackType::Leap && t->attacks[0].quake);
    CHECK(std::abs(t->attacks[0].stun - 1.5f) < 1e-4f);
    CHECK(q->reaction == ReactionType::Above && q->flying && q->attacks[0].type == AttackType::Dive && q->attacks[0].count >= 2);
    CHECK(v->attacks[0].shot.boomerang);
    CHECK(std::string(reactionId(ReactionType::Above)) == "above");
    // Written back only when set: an attack of before keeps its JSON.
    const Json j = t->attacks[0].toJson();
    CHECK(j.value("quake", false) && std::abs(j.value("stun", 0.0f) - 1.5f) < 1e-4f);
    const Json k = q->attacks[0].toJson();
    CHECK(!k.contains("quake") && !k.contains("stun"));
}

TEST_CASE("nuages 2.236: the Tonnebond lands; Nova on the ground far off in its room is hurt and paralysed 1.5 s") {
    Sky r;
    Enemy* e = r.spawn("tonnebond", {1100, kFloor});
    CHECK(e != nullptr);
    if (!e) return;
    CHECK(e->forceAttack(*r.w, "coup_de_tonnerre"));
    // Once it is in the air, Nova goes far from where it will land (still in its room).
    bool up = false;
    for (int i = 0; i < 240 && !up; ++i) {
        r.step();
        up = e->box.bottom() < kFloor - 30.0f;
    }
    CHECK(up);
    r.p().teleportTo({200, kFloor});
    const int hp = r.p().health;
    bool hit = false;
    for (int i = 0; i < 360 && !hit; ++i) {
        r.step();
        hit = r.p().health < hp;
    }
    CHECK(hit);
    CHECK(std::abs(e->box.center().x - r.p().box.center().x) > 200.0f);  // the wave, not the impact
    CHECK(r.p().stunned());
    CHECK(r.p().stunLeft() > 1.3f && r.p().stunLeft() <= 1.5f);
    // Paralysed: a jump does nothing.
    for (int i = 0; i < 60; ++i) r.step(jump());
    CHECK(r.p().grounded());
    // 1.5 s later she is herself again: the same jump lifts her.
    for (int i = 0; i < 150; ++i) r.step();
    CHECK(!r.p().stunned());
    bool off = false;
    for (int i = 0; i < 30 && !off; ++i) {
        r.step(jump());
        off = !r.p().grounded();
    }
    CHECK(off);
}

TEST_CASE("nuages 2.236: the Tonnebond's wave spares Nova in the air") {
    Sky r;
    Enemy* e = r.spawn("tonnebond", {1100, kFloor});
    CHECK(e != nullptr);
    if (!e) return;
    CHECK(e->forceAttack(*r.w, "coup_de_tonnerre"));
    const int hp = r.p().health;
    bool landed = false, wasUp = false;
    for (int i = 0; i < 480 && !landed; ++i) {
        r.p().teleportTo({200, kFloor - 160});  // held in the air, far from it
        r.step();
        wasUp = wasUp || e->box.bottom() < kFloor - 30.0f;
        landed = wasUp && e->box.bottom() >= kFloor - 1.0f;
    }
    CHECK(landed);
    for (int i = 0; i < 4; ++i) {
        r.p().teleportTo({200, kFloor - 160});
        r.step();
    }
    CHECK(r.p().health == hp);
    CHECK(!r.p().stunned());
}

TEST_CASE("nuages 2.236: the Piqueciel hangs right above Nova, then dives on her") {
    Sky r;
    Enemy* e = r.spawn("piqueciel", {820, kFloor - 220});  // within its lose range (300) of Nova
    CHECK(e != nullptr);
    if (!e) return;
    // It comes over her before it dives (its dive waits for its cooldown).
    bool above = false;
    for (int i = 0; i < 600 && !above; ++i) {
        r.step();
        const Vec2 c = e->box.center(), n = r.p().box.center();
        above = std::abs(c.x - n.x) < 24.0f && c.y < n.y - 100.0f;
    }
    CHECK(above);
    const int hp = r.p().health;
    bool hit = false;
    for (int i = 0; i < 120 * 8 && !hit; ++i) {
        r.step();
        hit = r.p().health < hp;
    }
    CHECK(hit);
}
