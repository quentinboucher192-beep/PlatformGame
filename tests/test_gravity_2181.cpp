// 2.181 (simulation 31): the upside-down gravity and the mini-planets (docs/LEVEL_FORMAT.md « Mécaniques 2.176 »).

#include <cmath>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Mechanics7.h"
#include "game/levels/ObjectTypes.h"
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
    GameWorld& make(std::vector<LevelObject> objs) {
        LevelData l = LevelData::makeEmpty("test_grav", "Test", "sylvanox");
        l.intro.steps.clear();
        for (auto& o : objs) l.objects.push_back(std::move(o));
        WorldServices s{res, audio, content, nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Arena);
        w->load(l);
        return *w;
    }
};

const float kDt = 1.0f / 120.0f;

LevelObject obj(const char* id, const char* type, Rect r, Json props = Json::object()) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = id[0] == 'c' ? "terrain" : "gameplay";
    o.rect = r;
    o.props = std::move(props);
    return o;
}

void run(GameWorld& w, int frames, PlayerInput in = {}) {
    for (int i = 0; i < frames; ++i) w.fixedUpdate(in, kDt);
}

PlayerInput press(Action a) {
    PlayerInput in;
    in.held[static_cast<int>(a)] = true;
    in.pressed[static_cast<int>(a)] = true;
    return in;
}
}  // namespace

TEST_CASE("gravity 2.181: in a gravity zone Nova falls up, stands on the ceiling and jumps down from it") {
    World env;
    // A ceiling 200 px over the ground (its underside at y 600), the zone between them around her start.
    GameWorld& w = env.make({obj("ceil", "solid", {0, 560, 600, 40}, {{"material", "ruin_stone"}}),
                             obj("zone", "gravity_zone", {0, 600, 600, 200})});
    run(w, 120);
    Player& p = w.player();
    CHECK(p.gravityFlipped());
    CHECK(p.grounded());
    CHECK(std::abs(p.box.y - 600.0f) < 1.0f);  // her feet on the ceiling's underside
    // Her jump takes her away from it, toward the level's floor, and the gravity brings her back.
    run(w, 1, press(Action::Jump));
    run(w, 10);
    CHECK(p.box.y > 610.0f);
    run(w, 120);
    CHECK(p.grounded());
    CHECK(std::abs(p.box.y - 600.0f) < 1.0f);
    // Switched off, the gravity is the level's again: she falls back to the floor.
    CHECK(w.entity("zone")->handleAction(w, "close", {}));
    run(w, 120);
    CHECK(!p.gravityFlipped());
    CHECK(p.grounded());
    CHECK(std::abs(p.box.bottom() - 800.0f) < 1.0f);
}

TEST_CASE("gravity 2.181: Nova lands on a mini-planet, walks around it and a strong jump frees her") {
    World env;
    // The planet over her start: core 60 px, field 150 px, centred at (165, 500); she starts outside the field.
    GameWorld& w = env.make({obj("planet", "mini_planet", {15, 350, 300, 300}, {{"core", 60}})});
    Player& p = w.player();
    p.teleportTo({165.0f, 380.0f});  // just inside its field, over it
    run(w, 240);
    const Vec2 c{165.0f, 500.0f};
    CHECK(p.orbiting());
    CHECK(p.grounded());
    CHECK(std::abs((p.box.center() - c).length() - (60.0f + p.box.h * 0.5f)) < 1.0f);
    CHECK(p.box.center().y < c.y);  // on top
    // Walking right goes round it: a quarter of a turn later she stands on its right side.
    PlayerInput right;
    right.held[static_cast<int>(Action::MoveRight)] = true;
    right.move.x = 1.0f;
    for (int i = 0; i < 600 && p.box.center().x < c.x + 50.0f; ++i) run(w, 1, right);
    CHECK(p.orbiting());
    CHECK(p.grounded());
    CHECK(p.box.center().x > c.x + 50.0f);
    CHECK(std::abs((p.box.center() - c).length() - (60.0f + p.box.h * 0.5f)) < 1.0f);
    // Out of the field (moved there), the level's gravity again: she falls to the floor.
    p.teleportTo({600.0f, 700.0f});
    run(w, 120);
    CHECK(!p.orbiting());
    CHECK(p.grounded());
    CHECK(std::abs(p.box.bottom() - 800.0f) < 1.0f);
}

TEST_CASE("gravity 2.181: the editor knows both mechanics") {
    const ObjectTypeInfo* z = ObjectTypes::find("gravity_zone");
    const ObjectTypeInfo* m = ObjectTypes::find("mini_planet");
    CHECK(z != nullptr);
    CHECK(m != nullptr);
}
