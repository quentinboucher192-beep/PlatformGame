// Simulation 57 (« des boss plus durs », game/gameplay/Afflictions.h): what a blow leaves on Nova besides the slow and the
// paralysis: the poison (a heart every 2 s, never the last; a healing vial heals half meanwhile) and the burn (a heart every
// 0.75 s, put out by water). Read from a fiche, carried by a shot, stepped in the simulation, hashed while it lasts, the
// same twice.
#include <cmath>
#include <cstdio>
#include <memory>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/gameplay/Afflictions.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/online/LevelFingerprint.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
constexpr float kDt = 1.0f / 120.0f;

ContentDatabase& content() {
    static ContentDatabase* c = nullptr;
    if (!c) {
        c = new ContentDatabase();
        c->reload();
    }
    return *c;
}

LevelObject obj(const char* id, const char* type, Rect r, Json props = Json::object()) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = type == std::string("solid") ? "terrain" : "gameplay";
    o.rect = r;
    o.props = std::move(props);
    return o;
}

/// A flat floor at y 800, a pool of water between x 1500 and 1900 (surface 640, held by banks), Nova at x 700.
struct Room {
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    Room() {
        res.init(nullptr, &audio);
        LevelData l = LevelData::makeEmpty("test_afflictions", "Test", "aethra");
        l.intro.steps.clear();
        for (auto& o : l.objects)
            if (o.type == "solid") o.rect = {0, 800, 2400, 160};
        l.objects.push_back(obj("bank_l", "solid", {1468, 640, 32, 160}));
        l.objects.push_back(obj("bank_r", "solid", {1900, 640, 32, 160}));
        l.objects.push_back(obj("pool", "liquid", {1500, 640, 400, 160}, {{"kind", "water"}}));
        WorldServices s{res, audio, content(), nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Arena);
        w->seedGameplay(3);
        w->load(l);
        w->silent = true;
        w->player().spawn(*w, {700, 800}, false, false);
        run(30);
    }
    void run(int frames) {
        for (int i = 0; i < frames; ++i) w->fixedUpdate({}, kDt);
    }
    Player& p() { return w->player(); }
    /// A blow of 1 that leaves `poison` / `burn` seconds.
    bool hit(float poison, float burn) {
        DamageInfo d;
        d.amount = 1.0f;
        d.type = DamageType::Projectile;
        d.source = p().center() + Vec2{-30.0f, 0.0f};
        d.poison = poison;
        d.burn = burn;
        return w->damagePlayer(d);
    }
};
}  // namespace

TEST_CASE("afflictions: simulation 57, the fiche reads and writes poison and burn") {
    CHECK(kSimulationVersion >= kAfflictionSimulation);
    Json j = {{"id", "x"}, {"name", "X"}, {"type", "melee"}, {"poison", 6.0}, {"burn", 40.0}, {"stun", 0.5}};
    const AttackDef a = AttackDef::fromJson(j);
    CHECK(std::abs(a.poison - 6.0f) < 1e-4f);
    CHECK(std::abs(a.burn - kBurnMax) < 1e-4f);  // clamped
    const Json back = a.toJson();
    CHECK(back.value("poison", 0.0f) > 5.9f);
    CHECK(back.value("burn", 0.0f) > 5.9f);
    CHECK(!AttackDef::fromJson({{"id", "y"}, {"type", "melee"}}).toJson().contains("poison"));
}

TEST_CASE("afflictions: the poison costs a heart every 2 s and never the last one") {
    Room r;
    Player& p = r.p();
    const int full = p.health;
    CHECK(r.hit(6.0f, 0.0f));
    CHECK(p.health == full - 1);
    CHECK(p.poisoned());
    r.run(static_cast<int>(1.9f * 120));
    CHECK(p.health == full - 1);
    r.run(static_cast<int>(0.2f * 120));
    CHECK(p.health == full - 2);
    r.run(static_cast<int>(4.0f * 120));
    CHECK(p.health == full - 4);  // three hearts in its 6 s
    CHECK(!p.poisoned());
    r.run(240);
    CHECK(p.health == full - 4);
    // Down to 2 hearts: a long poison leaves her one.
    p.health = 2;
    p.setInvulnerable(0.0f);
    r.run(200);
    CHECK(r.hit(12.0f, 0.0f));
    CHECK(p.health == 1);
    r.run(13 * 120);
    CHECK(p.health == 1);
    CHECK(p.alive());
}

TEST_CASE("afflictions: poisoned, a healing vial heals half (the half heart carried to the next)") {
    Room r;
    Player& p = r.p();
    p.health = 3;
    CHECK(p.vialHeal(1) == 1);  // not poisoned: whole
    CHECK(p.health == 4);
    r.run(200);
    CHECK(r.hit(10.0f, 0.0f));
    const int h = p.health;
    CHECK(p.vialHeal(1) == 0);  // half a heart, owed
    CHECK(p.vialCarry() > 0.4f);
    CHECK(p.vialHeal(1) == 1);  // the second completes it
    CHECK(p.health == h + 1);
    CHECK(p.vialHeal(4) == 2);  // a great vial of 4 missing: 2
}

TEST_CASE("afflictions: the burn costs a heart every 0.75 s, can kill, and water puts it out") {
    Room r;
    Player& p = r.p();
    const int full = p.health;
    CHECK(r.hit(0.0f, 3.3f));
    CHECK(p.burning());
    r.run(static_cast<int>(3.4f * 120));
    if (p.health != full - 1 - 4) std::printf("burn: %d of %d\n", p.health, full);
    CHECK(p.health == full - 1 - 4);  // the blow, then four hearts in 3.3 s (at 0.75, 1.5, 2.25, 3)
    CHECK(!p.burning());
    // Set alight again, then into the pool: out at once.
    r.run(200);
    CHECK(r.hit(0.0f, 6.0f));
    CHECK(p.burning());
    p.teleportTo({1700, 790});
    r.run(30);
    CHECK(p.inWater);
    CHECK(!p.burning());
    // Nothing catches fire in water.
    r.run(200);
    CHECK(r.hit(0.0f, 6.0f));
    CHECK(!p.burning());
    // Out of the water on 2 hearts: a burn kills.
    p.teleportTo({700, 800});
    r.run(200);
    p.health = 2;
    const int deaths = r.w->stats().deaths;
    CHECK(r.hit(0.0f, 6.0f));
    r.run(static_cast<int>(0.9f * 120));
    CHECK(r.w->stats().deaths == deaths + 1);
}

TEST_CASE("afflictions: hashed while they last, the same twice") {
    auto play = [](bool poison) {
        Room r;
        const uint64_t before = simulationStateHash(*r.w);
        if (poison) r.hit(5.0f, 2.0f);
        else r.hit(0.0f, 0.0f);
        r.run(60);
        return std::make_pair(before, simulationStateHash(*r.w));
    };
    const auto a = play(true), b = play(true), c = play(false);
    CHECK(a.first == c.first);  // nothing yet: the digests of before
    CHECK(a.second == b.second);
    CHECK(a.second != c.second);
}
