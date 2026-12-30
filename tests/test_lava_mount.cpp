// Simulation 50 (La Forge noyée): the lava mount (EnemyMount::lava, the Scorielle; game/player/LavaSuit.h,
// Player::stepMountMove): it floats on a lava pool, rides its waves, surfs; a lava geyser burns it.

#include <algorithm>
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
#include "game/player/LavaSuit.h"
#include "game/player/Player.h"
#include "tests/TestFramework.h"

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
    /// Nova on the creature `id`, its feet at `feet`.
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

/// A wide pool of lava sunk in the ground (y 800), its surface at y 640, held by solid banks; `swell`: with waves.
LevelData pool(bool swell, std::vector<LevelObject> more = {}) {
    LevelData l = LevelData::makeEmpty("test_lava_mount", "Test", "pyralis");
    l.intro.steps.clear();
    l.objects.push_back(obj("l", "solid", {368, 640, 32, 160}));
    l.objects.push_back(obj("r", "solid", {1200, 640, 32, 160}));
    Json lava = {{"kind", "lava"}};
    if (swell) lava["swell"] = 1.0, lava["swellMotion"] = "standing";
    l.objects.push_back(obj("lava", "liquid", {400, 640, 800, 160}, lava));
    for (auto& o : more) l.objects.push_back(std::move(o));
    return l;
}

void run(GameWorld& w, int frames, PlayerInput in = {}) {
    for (int i = 0; i < frames; ++i) w.fixedUpdate(in, kDt);
}

PlayerInput held(Action a, float mx = 0.0f) {
    PlayerInput in;
    in.held[static_cast<int>(a)] = true;
    in.move.x = mx;
    return in;
}
}  // namespace

TEST_CASE("lava mount: the Scorielle floats on lava (its data, written only when set)") {
    World env;
    const EnemyDefinition* d = env.content.enemy("scorielle");
    CHECK(d != nullptr);
    if (!d) return;
    CHECK(d->mount.has_value());
    CHECK(d->mount->lava);
    CHECK(d->mount->kind == MountKind::Runner);
    CHECK(d->toJson()["mount"].value("lava", false));
    const EnemyDefinition* c = env.content.enemy("cerfrene");
    CHECK(c && c->mount && !c->mount->lava);
    if (c) CHECK(!c->toJson()["mount"].contains("lava"));  // a mount of before keeps its definition to the byte
    CHECK(kLavaMountSimulation == 50);
}

TEST_CASE("lava mount: ridden on a lava pool, it floats (Nova untouched), sails, and leaps off the surface") {
    World env;
    GameWorld& w = env.make(pool(false));
    CHECK(env.ride("scorielle", {600, 646}));
    CHECK(w.player().ridesLava());
    run(w, 240);
    CHECK(w.player().alive());
    CHECK(w.stats().deaths == 0);
    CHECK(w.player().onLava);
    CHECK(std::abs(w.player().box.bottom() - (640.0f + kLavaFloatSink)) < 1.5f);
    // Right held: it sails on.
    const float x = w.player().box.x;
    run(w, 120, held(Action::MoveRight, 1.0f));
    CHECK(w.player().box.x > x + 80.0f);
    CHECK(w.stats().deaths == 0);
    // Jump: it leaps off the surface, and lands back afloat.
    PlayerInput jump = held(Action::Jump);
    jump.pressed[static_cast<int>(Action::Jump)] = true;
    w.fixedUpdate(jump, kDt);
    float top = w.player().box.bottom();
    for (int i = 0; i < 40; ++i) {
        w.fixedUpdate(held(Action::Jump), kDt);
        top = std::min(top, w.player().box.bottom());
    }
    CHECK(top < 640.0f - 24.0f);
    run(w, 180);
    CHECK(w.player().alive());
    CHECK(w.player().mounted());
    CHECK(std::abs(w.player().box.bottom() - (640.0f + kLavaFloatSink)) < 2.0f);
    // It cannot be left on the lava (Interact: « Descendre : au sol »).
    CHECK(!w.player().dismount(w));
    CHECK(w.player().mounted());
}

TEST_CASE("lava mount: without the gift, a mount sinks in the lava and Nova burns") {
    World env;
    GameWorld& w = env.make(pool(false));
    CHECK(env.ride("cerfrene", {600, 646}));
    CHECK(!w.player().ridesLava());
    run(w, 60);
    CHECK(w.stats().deaths == 1);
}

TEST_CASE("lava mount: it rises and falls with the waves, and their slopes carry it (it surfs)") {
    World env;
    GameWorld& w = env.make(pool(true));
    auto* lava = dynamic_cast<LiquidEntity*>(w.entity("lava"));
    CHECK(lava != nullptr);
    if (!lava) return;
    CHECK(env.ride("scorielle", {700, 646}));
    run(w, 60);
    float lo = 1e9f, hi = -1e9f, worst = 0.0f, drift = 0.0f;
    const float x0 = w.player().box.x;
    for (int i = 0; i < 480; ++i) {
        w.fixedUpdate({}, kDt);
        const float b = w.player().box.bottom();
        lo = std::min(lo, b), hi = std::max(hi, b);
        worst = std::max(worst, std::abs(b - (lava->surfaceAt(w.player().center().x) + kLavaFloatSink)));
        drift = std::max(drift, std::abs(w.player().box.x - x0));
    }
    CHECK(w.player().alive());
    CHECK(w.stats().deaths == 0);
    CHECK(hi - lo > 4.0f);  // up and down with the waves
    CHECK(worst < 8.0f);    // never far from the surface
    CHECK(drift > 2.0f);    // nothing held: the slopes moved it
}

TEST_CASE("lava mount: a lava geyser burns it (it runs away for good) and Nova falls, spared by the jet a moment") {
    World env;
    // On the bank right of the pool, a lava geyser under her.
    GameWorld& w = env.make(pool(false, {obj("jet", "geyser", {1288, 784, 32, 16},
                                             {{"kind", "lava"}, {"period", 3.0}, {"jetTime", 1.5}, {"warnTime", 0.3}})}));
    CHECK(env.ride("scorielle", {1304, 800}));
    bool lost = false;
    for (int i = 0; i < 360 && !lost; ++i) {
        w.fixedUpdate({}, kDt);
        if (!w.player().mounted()) {
            lost = true;
            CHECK(w.player().alive());
            CHECK(w.stats().deaths == 0);
            CHECK(w.player().geyserGrace > 0.0f);
        }
    }
    CHECK(lost);
    CHECK(w.parkedMounts().empty());  // gone, not left standing
}

TEST_CASE("lava mount: wild, the lava never burns it (it floats); every other walker still burns") {
    World env;
    GameWorld& w = env.make(pool(false, {obj("s", "enemy", {600, 600, 16, 16}, {{"enemy", "scorielle"}}),
                                         obj("g", "enemy", {900, 600, 16, 16}, {{"enemy", "lingotin"}})}));
    w.player().teleportTo({200, 800});
    run(w, 240);
    int scorielles = 0, others = 0;
    for (const auto& e : w.enemies()) {
        if (!e->alive()) continue;
        if (e->def().id == "scorielle") {
            ++scorielles;
            CHECK(e->box.bottom() < 640.0f + kLavaFloatSink + 3.0f);
        } else {
            ++others;
        }
    }
    CHECK(scorielles == 1);
    CHECK(others == 0);
}

TEST_CASE("lava mount: deterministic on the waves (two runs, the same digest at every step)") {
    World a, b;
    GameWorld& wa = a.make(pool(true));
    GameWorld& wb = b.make(pool(true));
    CHECK(a.ride("scorielle", {600, 646}));
    CHECK(b.ride("scorielle", {600, 646}));
    bool same = true;
    for (int i = 0; i < 600; ++i) {
        const PlayerInput in = held(i % 200 < 100 ? Action::MoveRight : Action::MoveLeft, i % 200 < 100 ? 1.0f : -1.0f);
        wa.fixedUpdate(in, kDt);
        wb.fixedUpdate(in, kDt);
        same = same && simulationStateHash(wa) == simulationStateHash(wb);
    }
    CHECK(same);
    CHECK(wa.player().alive());
}
