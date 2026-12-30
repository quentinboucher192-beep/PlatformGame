// Simulation 49 (La Forge noyée): the crusher blocks (« crusher »): game/gameplay/entities/CrusherEntity.h,
// docs/LEVEL_FORMAT.md « Blocs écraseurs ».

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/LevelZones.h"
#include "game/gameplay/entities/CrusherEntity.h"
#include "game/levels/ObjectTypes.h"
#include "game/online/LevelFingerprint.h"
#include "game/player/Player.h"
#include "tests/TestFramework.h"

#ifdef _WIN32
#define COSMIC_CR_NULL "NUL"
#else
#define COSMIC_CR_NULL "/dev/null"
#endif

using namespace cosmic;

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
    GameWorld& make(const LevelData& level) {
        WorldServices s{res, audio, content, nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Arena);
        w->load(level);
        return *w;
    }
};

const float kDt = 1.0f / 120.0f;

// The ground of an empty level is at y 800 (LevelData::makeEmpty).
LevelData level(std::vector<LevelObject> objs) {
    LevelData l = LevelData::makeEmpty("test_crushers", "Test", "sylvanox");
    l.intro.steps.clear();
    for (auto& o : objs) l.objects.push_back(std::move(o));
    return l;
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

void run(GameWorld& w, int frames, PlayerInput in = {}) {
    for (int i = 0; i < frames; ++i) w.fixedUpdate(in, kDt);
}

bool near(float a, float b, float eps = 0.01f) { return std::abs(a - b) <= eps; }

CrusherEntity* crusher(GameWorld& w, const char* id) { return dynamic_cast<CrusherEntity*>(w.entity(id)); }
}  // namespace

TEST_CASE("crushers: the rules of simulation 49 (an older game refused, the rankings kept)") {
    CHECK(kSimulationVersion >= kCrusherSimulation);
    CHECK(kCrusherSimulation == 49);
    CHECK(kRankingGeneration == 9);  // the records of before stay comparable: nothing of an old level changes
}

TEST_CASE("crushers: a slam (rest, warning, speeding up, hold, back) ends exactly on its far end; Nova beside it is safe") {
    World env;
    // 64 × 64 over the ground: its far end (dy 136) rests on it. Rest 1 s (warning 0.5 s of it), slam at 640 px/s.
    GameWorld& w = env.make(level({obj("c", "crusher", {568, 600, 64, 64},
                                       {{"dy", 136}, {"rest", 1.0}, {"warn", 0.5}, {"slamSpeed", 640}, {"hold", 0.5}, {"backSpeed", 136}})}));
    CrusherEntity* c = crusher(w, "c");
    CHECK(c != nullptr);
    if (!c) return;
    w.player().teleportTo({700, 800});  // beside it
    CHECK(c->stage() == CrusherEntity::Stage::Rest);
    run(w, 72);  // 0.6 s: warning
    CHECK(c->stage() == CrusherEntity::Stage::Warn);
    CHECK(near(c->box.y, 600.0f));
    // The slam takes 2 × 136 / 640 = 0.425 s, speeding up: about its half time (0.217 s in), about a quarter of the way.
    run(w, 74);
    CHECK(c->stage() == CrusherEntity::Stage::Go);
    CHECK(c->box.y > 600.0f && c->box.y < 600.0f + 136.0f * 0.4f);
    run(w, 40);
    CHECK(c->stage() == CrusherEntity::Stage::Hold);
    CHECK(near(c->box.bottom(), 800.0f));
    run(w, 60 + 120);  // hold 0.5 s, back in 1 s
    CHECK(c->stage() == CrusherEntity::Stage::Rest);
    CHECK(near(c->box.y, 600.0f));
    CHECK(w.player().alive());
    CHECK(w.stats().deaths == 0);
    CHECK(std::abs(c->cycleLength() - (0.5f + 0.5f + 0.425f + 0.5f + 1.0f)) < 1e-4f);
}

TEST_CASE("crushers: Nova under a slam is crushed against the ground (a life lost, as in the other traps)") {
    World env;
    GameWorld& w = env.make(level({obj("c", "crusher", {568, 600, 64, 64}, {{"dy", 136}, {"rest", 0.5}, {"warn", 0.25}})}));
    w.player().teleportTo({600, 800});
    run(w, 60);
    CHECK(w.player().alive());
    run(w, 120);
    CHECK(w.stats().deaths == 1);
}

TEST_CASE("crushers: a slam stopping over her head spares her; a rising one carries her, and crushes her against a ceiling") {
    World env;
    // Its far end 32 px over the ground, higher than she is tall (22 px): she is never caught.
    GameWorld& w = env.make(level({obj("c", "crusher", {568, 600, 64, 64}, {{"dy", 104}, {"rest", 0.5}, {"warn", 0.0}})}));
    w.player().teleportTo({600, 800});
    run(w, 240);
    CHECK(w.stats().deaths == 0);
    CHECK(w.player().alive());
    // Standing on a block that rises: carried up, and crushed against a ceiling in its way.
    World env2;
    GameWorld& w2 = env2.make(level({obj("c", "crusher", {568, 736, 64, 64}, {{"mode", "route"}, {"dy", -200}, {"speed", 100}, {"wait", 0.3}}),
                                     obj("roof", "solid", {400, 520, 400, 32})}));
    CrusherEntity* c = crusher(w2, "c");
    CHECK(c != nullptr);
    if (!c) return;
    w2.player().teleportTo({600, 736});
    run(w2, 30);
    CHECK(w2.player().grounded());
    CHECK(near(w2.player().box.bottom(), c->box.y, 0.5f));
    const float before = w2.player().box.bottom();
    run(w2, 60);  // 0.5 s: risen by 20 px with it
    CHECK(w2.player().box.bottom() < before - 10.0f);
    CHECK(near(w2.player().box.bottom(), c->box.y, 0.5f));
    run(w2, 240);  // it rises 200 px: the roof (bottom 552) is 184 px over its top, less her 22 px: crushed
    CHECK(w2.stats().deaths == 1);
}

TEST_CASE("crushers: a wall on a route pushes Nova ahead, and crushes her against a wall") {
    World env;
    // A wall 48 × 96 gliding right by 320 px at 160 px/s; Nova in the open ahead of it: pushed, alive.
    GameWorld& w = env.make(level({obj("c", "crusher", {400, 704, 48, 96}, {{"mode", "route"}, {"dx", 320}, {"dy", 0}, {"speed", 160}, {"wait", 1.0}})}));
    w.player().teleportTo({480, 800});
    run(w, 120 + 60);  // 1 s waiting, then 0.5 s on its way (80 px)
    CHECK(w.player().alive());
    CrusherEntity* c = crusher(w, "c");
    CHECK(c != nullptr);
    if (!c) return;
    CHECK(c->box.x > 470.0f);
    CHECK(w.player().box.x >= c->box.right() - CrusherEntity::kCrushSlack);
    // The same with a wall at 640: caught between them.
    World env2;
    GameWorld& w2 = env2.make(level({obj("c", "crusher", {400, 704, 48, 96}, {{"mode", "route"}, {"dx", 320}, {"dy", 0}, {"speed", 160}, {"wait", 1.0}}),
                                     obj("wall", "solid", {640, 600, 64, 200})}));
    w2.player().teleportTo({560, 800});
    run(w2, 120 + 240);
    CHECK(w2.stats().deaths == 1);
}

TEST_CASE("crushers: on the watch, it waits until someone is in its way; switched off, it never moves") {
    World env;
    GameWorld& w = env.make(level({obj("c", "crusher", {568, 600, 64, 64}, {{"mode", "watch"}, {"dy", 136}, {"rest", 0.5}, {"warn", 0.3}})}));
    CrusherEntity* c = crusher(w, "c");
    CHECK(c != nullptr);
    if (!c) return;
    w.player().teleportTo({400, 800});
    run(w, 360);
    CHECK(c->stage() == CrusherEntity::Stage::Rest);
    CHECK(near(c->box.y, 600.0f));
    w.player().teleportTo({600, 800});
    run(w, 2);
    CHECK(c->stage() == CrusherEntity::Stage::Warn);
    run(w, 120);
    CHECK(w.stats().deaths == 1);
    World env2;
    GameWorld& w2 = env2.make(level({obj("c", "crusher", {568, 600, 64, 64}, {{"dy", 136}, {"rest", 0.2}, {"active", false}})}));
    w2.player().teleportTo({600, 800});
    run(w2, 480);
    CHECK(w2.stats().deaths == 0);
    CHECK(near(crusher(w2, "c")->box.y, 600.0f));
}

TEST_CASE("crushers: under a liquid too (Nova swimming in a pool is crushed against its floor)") {
    World env;
    // A pool of water 5 tiles deep over the ground (its banks solid), the block inside it.
    GameWorld& w = env.make(level({obj("l", "solid", {400, 600, 32, 200}), obj("r", "solid", {800, 600, 32, 200}),
                                   obj("pool", "liquid", {432, 640, 368, 160}, {{"kind", "water"}}),
                                   obj("c", "crusher", {568, 660, 64, 48}, {{"dy", 92}, {"rest", 0.6}, {"warn", 0.2}, {"slamSpeed", 400}})}));
    w.player().teleportTo({600, 800});
    run(w, 30);
    CHECK(w.player().inWater);
    run(w, 150);
    CHECK(w.stats().deaths == 1);
}

TEST_CASE("crushers: deterministic, a phase moves its cycle on, its type in the editors, its zone covers its way") {
    auto make = [](World& env) -> GameWorld& {
        return env.make(level({obj("c", "crusher", {568, 600, 64, 64}, {{"dy", 136}, {"rest", 0.4}}),
                               obj("d", "crusher", {900, 704, 48, 96}, {{"mode", "route"}, {"dx", 200}, {"dy", 0}, {"phase", 0.7}})}));
    };
    World a, b;
    GameWorld& wa = make(a);
    GameWorld& wb = make(b);
    CHECK(wa.simulationVersion() == kSimulationVersion);
    PlayerInput right;
    right.held[static_cast<int>(Action::MoveRight)] = true;
    right.move.x = 1;
    bool same = true;
    for (int i = 0; i < 900; ++i) {
        const PlayerInput in = (i / 100) % 2 ? right : PlayerInput{};
        wa.fixedUpdate(in, kDt);
        wb.fixedUpdate(in, kDt);
        if (simulationStateHash(wa) != simulationStateHash(wb)) same = false;
    }
    CHECK(same);
    // « phase » 0.7 on a route of 200 px at 80 px/s waiting 0.6 s: 0.1 s on its way at the start.
    World env;
    GameWorld& w = make(env);
    CrusherEntity* d = crusher(w, "d");
    CHECK(d != nullptr);
    if (d) CHECK(near(d->box.x, 908.0f, 0.01f));
    const ObjectTypeInfo* t = ObjectTypes::find("crusher");
    CHECK(t != nullptr);
    if (t) {
        CHECK(t->category == ObjCategory::Hazards);
        CHECK(t->prop("mode") != nullptr);
        CHECK(t->prop("slamSpeed") != nullptr);
    }
    LevelObject o = obj("c", "crusher", {100, 100, 64, 64}, {{"dx", 0}, {"dy", 300}});
    CHECK(LevelZones::zoned("crusher"));
    CHECK(LevelZones::reach(o).bottom() == 464.0f);
}

TEST_CASE("crushers: their sheet is the generator's (tools/assetgen/environment/crusher.py --check)") {
    if (std::system("python3 -c \"import numpy, PIL\" > " COSMIC_CR_NULL " 2>&1") == 0)
        CHECK(std::system("python3 tools/assetgen/environment/crusher.py --check > " COSMIC_CR_NULL " 2>&1") == 0);
    else
        std::printf("  (python3 + numpy + Pillow absents : vérification du générateur des écraseurs sautée)\n");
    World env;
    auto fx = env.res.animation("animations/crusher.json");
    CHECK(fx != nullptr);
    if (!fx) return;
    for (const char* look : {"forge", "basalt", "steel"}) {
        CHECK(fx->clip(look) != nullptr);
        CHECK(fx->clip(std::string(look) + "_hot") != nullptr);
    }
}
