// Simulation 54 (2.241, Les Lacs du dessous en profondeur; game/player/WaterMounts.h): the strong currents (they carry the
// creatures, the crates and the mounts, turn as whirlpools, beat on a cycle as jets) and the mounts of the water (the
// Ondoyelle surfs, the Plombeline dives and keeps its depth, each takes its share of a current).

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <memory>
#include <string>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/Entities.h"
#include "game/gameplay/entities/Mechanics3.h"
#include "game/gameplay/entities/Mechanics6.h"
#include "game/online/LevelFingerprint.h"
#include "game/player/Player.h"
#include "game/player/WaterMounts.h"
#include "tests/TestFramework.h"

using namespace cosmic;

#ifdef _WIN32
#define COSMIC_WC_NULL "NUL"
#else
#define COSMIC_WC_NULL "/dev/null"
#endif

namespace {
struct World {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    World() {
        content.reload();
        res.init(nullptr, &audio);
    }
    GameWorld& make(const LevelData& level, int rules = kSimulationVersion) {
        WorldServices s{res, audio, content, nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Play);
        w->setSimulationVersion(rules);
        w->load(level);
        return *w;
    }
    bool ride(const char* id, Vec2 feet) {
        const EnemyDefinition* d = content.enemy(id);
        if (!d || !d->mount) return false;
        w->player().teleportTo(feet);
        return w->player().mountUp(*w, std::make_shared<const EnemyDefinition>(*d), d->mount->hp, d->mount->stamina, feet, 1.0f, true);
    }
};

const float kDt = 1.0f / 120.0f;

LevelObject obj(const char* id, const char* type, Rect r, Json props = Json::object()) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = type == std::string("solid") ? "terrain" : "gameplay";
    o.rect = r;
    o.props = std::move(props);
    return o;
}

/// A deep pool (its surface at y 400, its floor at y 800) between two walls, Nova's start on a bank far left.
LevelData pool(std::vector<LevelObject> more = {}, Json water = {{"kind", "water"}}) {
    LevelData l = LevelData::makeEmpty("test_water_currents", "Test", "pyralis");
    l.intro.steps.clear();
    l.objects.push_back(obj("floor", "solid", {0, 800, 1800, 64}));
    l.objects.push_back(obj("wl", "solid", {68, 300, 32, 500}));
    l.objects.push_back(obj("wr", "solid", {1500, 300, 32, 500}));
    l.objects.push_back(obj("water", "liquid", {100, 400, 1400, 400}, water));
    for (auto& o : more) l.objects.push_back(std::move(o));
    return l;
}

/// Flat dry ground (y 800) for the walkers.
LevelData ground(std::vector<LevelObject> more = {}) {
    LevelData l = LevelData::makeEmpty("test_water_currents_dry", "Test", "pyralis");
    l.intro.steps.clear();
    l.objects.push_back(obj("floor", "solid", {0, 800, 2400, 64}));
    for (auto& o : more) l.objects.push_back(std::move(o));
    return l;
}

void run(GameWorld& w, int frames, PlayerInput in = {}) {
    for (int i = 0; i < frames; ++i) w.fixedUpdate(in, kDt);
}

CurrentEntity* current(GameWorld& w, const char* id) { return dynamic_cast<CurrentEntity*>(w.entity(id)); }

/// The first creature (they join the world at its first step).
Enemy* firstEnemy(GameWorld& w) {
    if (w.enemies().empty()) w.fixedUpdate({}, 1.0f / 120.0f);
    return w.enemies().empty() ? nullptr : w.enemies().front().get();
}
}  // namespace

TEST_CASE("water currents: the mounts of the water (their data, written only when set)") {
    World env;
    CHECK(kStrongCurrentsSimulation == 54);
    CHECK(kSimulationVersion >= kStrongCurrentsSimulation);
    const EnemyDefinition* o = env.content.enemy("ondoyelle");
    CHECK(o && o->mount && o->mount->surf && !o->mount->dive);
    if (o) CHECK(std::abs(o->mount->current - 0.5f) < 1e-4f);
    const EnemyDefinition* p = env.content.enemy("plombeline");
    CHECK(p && p->mount && p->mount->dive && !p->mount->surf && p->mount->kind == MountKind::Swimmer);
    if (p) {
        CHECK(std::abs(p->mount->current - 0.25f) < 1e-4f);
        CHECK(p->outremonde == "lacs");
        CHECK(p->toJson()["mount"].value("dive", false));
    }
    const EnemyDefinition* c = env.content.enemy("cerfrene");
    CHECK(c && c->mount && c->mount->current == 1.0f && !c->mount->surf && !c->mount->dive);
    if (c) {  // a mount of before keeps its definition to the byte
        const Json j = c->toJson()["mount"];
        CHECK(!j.contains("current"));
        CHECK(!j.contains("surf"));
        CHECK(!j.contains("dive"));
    }
}

TEST_CASE("water currents: a whirlpool turns round its middle and draws towards it") {
    World env;
    GameWorld& w = env.make(pool({obj("v", "current", {400, 400, 400, 400}, {{"dir", "cw"}, {"speed", 120}, {"pull", 0.0}}),
                                  obj("s", "current", {900, 400, 400, 400}, {{"dir", "ccw"}, {"speed", 120}, {"pull", 1.0}})}));
    CurrentEntity* v = current(w, "v");
    CurrentEntity* s = current(w, "s");
    CHECK(v && s);
    if (!v || !s) return;
    CHECK(v->vortex());
    // Right of its middle (600, 600), clockwise (y down): it goes down; above it, right; nothing at the middle or outside.
    const Vec2 right = v->pushAt({700, 600}, 1.0f), above = v->pushAt({600, 500}, 1.0f);
    CHECK(right.y > 100.0f && std::abs(right.x) < 1.0f);
    CHECK(above.x > 100.0f && std::abs(above.y) < 1.0f);
    CHECK(v->pushAt({600, 600}, 1.0f).x == 0.0f);
    CHECK(v->pushAt({405, 405}, 1.0f).x == 0.0f);  // a corner of its box: out of its ellipse
    // « pull » 1: straight towards its middle, never past it in one step.
    const Vec2 in = s->pushAt({1000, 600}, 1.0f / 120.0f);
    CHECK(in.x > 0.0f && std::abs(in.y) < 1e-3f);
    CHECK(s->pushAt({1103, 600}, 1.0f).x >= -3.0f - 1e-3f);
    // Nova in it, left alone: drawn to its middle.
    w.player().teleportTo({1040, 620});
    run(w, 240);
    CHECK(std::abs(w.player().box.center().x - 1100.0f) < 24.0f);
}

TEST_CASE("water currents: a jet beats on its cycle, bubbles first, and pushes only while it blows") {
    World env;
    GameWorld& w = env.make(ground({obj("j", "current", {600, 400, 96, 400},
                                       {{"dir", "up"}, {"speed", 300}, {"on", 1.0}, {"off", 1.0}, {"warn", 0.5}})}));
    CurrentEntity* j = current(w, "j");
    CHECK(j != nullptr);
    if (!j) return;
    run(w, 60);  // 0.5 s
    CHECK(j->blowing());
    run(w, 72);  // 1.1 s
    CHECK(!j->blowing());
    CHECK(j->warning() == 0.0f);
    run(w, 60);  // 1.6 s
    CHECK(!j->blowing());
    CHECK(j->warning() > 0.0f);
    run(w, 60);  // 2.1 s
    CHECK(j->blowing());
    // Activer / Désactiver.
    CHECK(j->handleAction(w, "disable", Json()));
    CHECK(!j->blowing());
    CHECK(j->pushAt({640, 600}, 1.0f).y == 0.0f);
    CHECK(j->handleAction(w, "enable", Json()));
    CHECK(j->blowing());
    // Nova standing in it is lifted while it blows.
    w.player().teleportTo({648, 800});
    const float y = w.player().box.y;
    run(w, 30);
    CHECK(w.player().box.y < y - 20.0f);
}

TEST_CASE("water currents: a current carries the creatures and the crates (not with the rules of 53)") {
    for (int rules : {53, kSimulationVersion}) {
        World env;
        GameWorld& w = env.make(ground({obj("c", "current", {300, 600, 900, 200}, {{"dir", "right"}, {"speed", 200}}),
                                        obj("e", "enemy", {400, 770, 32, 32}, Json{{"enemy", "gloop"}, {"patrol", 0}}),
                                        obj("k", "carry_block", {500, 776, 24, 24})}),
                                 rules);
        Enemy* e = firstEnemy(w);
        CHECK(e != nullptr);
        if (!e) continue;
        const float ex = e->box.x;
        const float kx = w.entity("k")->box.x;
        run(w, 60);
        if (rules >= kStrongCurrentsSimulation) {
            CHECK(e->box.x > ex + 60.0f);
            CHECK(w.entity("k")->box.x > kx + 100.0f);
        } else {
            CHECK(std::abs(w.entity("k")->box.x - kx) < 1.0f);
        }
    }
}

TEST_CASE("water currents: a boss holds its ground, a heavy creature by its knockback resistance") {
    World env;
    GameWorld& w = env.make(ground({obj("c", "current", {300, 600, 900, 200}, {{"dir", "right"}, {"speed", 200}}),
                                    obj("e", "enemy", {400, 770, 36, 18}, Json{{"enemy", "plombeline"}, {"patrol", 0}})}));
    Enemy* e = firstEnemy(w);
    CHECK(e != nullptr);
    if (!e) return;
    const float ex = e->box.x;
    run(w, 60);
    // Wild, the Plombeline takes (1 - 0.6) × 0.25 of the push: 20 px in a second, not 200.
    CHECK(e->box.x - ex < 40.0f);
}

TEST_CASE("water currents: each mount takes its share of the push, the Plombeline a quarter") {
    auto drift = [](const char* mount) {
        World env;
        GameWorld& w = env.make(pool({obj("c", "current", {200, 400, 1200, 400}, {{"dir", "left"}, {"speed", 200}})}));
        if (mount && !env.ride(mount, {800, 700})) return -1.0f;
        if (!mount) w.player().teleportTo({800, 700});
        const float x = w.player().box.center().x;
        run(w, 120);
        return x - w.player().box.center().x;
    };
    const float foot = drift(nullptr), ondoyelle = drift("ondoyelle"), plombeline = drift("plombeline");
    CHECK(foot > 150.0f);
    CHECK(ondoyelle > 0.0f);
    CHECK(plombeline > 0.0f);
    CHECK(ondoyelle < foot * 0.75f);
    CHECK(plombeline < foot * 0.4f);
    CHECK(plombeline < ondoyelle);
}

TEST_CASE("water currents: the Plombeline keeps its depth, the Ondoyelle floats up and surfs the waves") {
    {
        World env;
        GameWorld& w = env.make(pool());
        CHECK(env.ride("plombeline", {800, 700}));
        run(w, 30);
        const float y = w.player().box.y;
        run(w, 240);
        CHECK(std::abs(w.player().box.y - y) < 8.0f);  // left alone, deep under: it stays
        // Down: it goes to the bottom.
        PlayerInput down;
        down.move.y = 1.0f;
        down.held[static_cast<int>(Action::MoveDown)] = true;
        run(w, 120, down);
        CHECK(w.player().box.bottom() > 790.0f);
    }
    {
        World env;
        GameWorld& w = env.make(pool());
        CHECK(env.ride("ondoyelle", {800, 700}));
        const float b0 = w.player().box.bottom();
        run(w, 360);
        CHECK(w.player().box.bottom() < b0 - 60.0f);  // it rises, slowly, to the surface (not a diver)
    }
    {
        // On a pool with waves: it rides kWaterSurfSink of its height under the surface, up and down with it.
        World env;
        GameWorld& w = env.make(pool({}, {{"kind", "water"}, {"swell", 1.0}, {"swellMotion", "standing"}}));
        CHECK(env.ride("ondoyelle", {800, 420}));
        run(w, 240);
        CHECK(w.player().inWater);
        float lo = 1e9f, hi = -1e9f;
        for (int i = 0; i < 240; ++i) {
            w.fixedUpdate({}, kDt);
            const Player& p = w.player();
            CHECK(std::abs(p.box.bottom() - (p.waterTop + p.box.h * kWaterSurfSink)) < 6.0f);
            lo = std::min(lo, p.box.bottom()), hi = std::max(hi, p.box.bottom());
        }
        CHECK(hi - lo > 4.0f);  // it went up and down with the waves
    }
}

TEST_CASE("water currents: the Ondoyelle's tail stroke goes through a current (a jet)") {
    World env;
    GameWorld& w = env.make(pool());
    CHECK(env.ride("ondoyelle", {800, 700}));
    run(w, 10);
    CHECK(std::abs(w.player().currentShare() - 0.5f) < 1e-4f);
    PlayerInput jump;
    jump.held[static_cast<int>(Action::Jump)] = true;
    jump.pressed[static_cast<int>(Action::Jump)] = true;
    jump.move.x = 1.0f;
    w.fixedUpdate(jump, kDt);
    CHECK(w.player().currentShare() == 0.0f);
    run(w, 120);
    CHECK(std::abs(w.player().currentShare() - 0.5f) < 1e-4f);
}

TEST_CASE("water currents: their textures are the generators' (tools/assetgen/environment/whirlpools.py, current_flow.py --check)") {
    if (std::system("python3 -c \"import numpy, PIL\" > " COSMIC_WC_NULL " 2>&1") == 0)
        for (const char* gen : {"whirlpools", "current_flow"})
            CHECK(std::system((std::string("python3 tools/assetgen/environment/") + gen + ".py --check > " COSMIC_WC_NULL " 2>&1").c_str()) == 0);
    else
        std::printf("  (python3 + numpy + Pillow absents : vérification du générateur des tourbillons sautée)\n");
    World env;
    auto fx = env.res.animation("animations/whirlpool.json");
    CHECK(fx != nullptr);  // its texture: only with a renderer
    if (!fx) return;
    for (const char* row : {"whirl_loose", "whirl_tight"}) {
        const AnimationClip* c = fx->clip(row);
        CHECK(c != nullptr);
        if (c) CHECK(c->frameCount() == 12);
    }
    auto flow = env.res.animation("animations/current_flow.json");
    CHECK(flow != nullptr);
    if (flow)
        for (const char* row : {"flow_h", "flow_v", "bubbles"}) CHECK(flow->clip(row) != nullptr);
    // A whirlpool is drawn from it, in the game and in the editor, live or not (no crash, nothing else to see here).
    GameWorld& w = env.make(pool({obj("t", "current", {600, 500, 160, 80}, {{"dir", "ccw"}, {"pull", 0.8}})}));
    run(w, 10);
    CHECK(w.entity("t") != nullptr);
}
