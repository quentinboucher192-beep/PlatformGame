// 2.235 (simulation 45, the Mer de nuages): a moving platform « weighted » goes its way (dx, dy) while Nova stands on
// it and drifts back home at `back` px/s once she has left it (docs/LEVEL_FORMAT.md « Plateformes »).

#include <cmath>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
constexpr float kDt = 1.0f / 120.0f;

struct World {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    World() {
        content.reload();
        res.init(nullptr, &audio);
    }
    GameWorld& make(float dy) {
        LevelData l = LevelData::makeEmpty("test_weighted", "Test", "sylvanox");
        l.intro.steps.clear();
        LevelObject o;
        o.id = "p";
        o.type = "moving_platform";
        o.layer = "gameplay";
        o.rect = {400, 300, 64, 16};
        o.props = {{"dx", 0}, {"dy", dy}, {"speed", 60}, {"back", 30}, {"weighted", true}, {"oneway", true}, {"style", "cloud_puff"}};
        l.objects.push_back(o);
        WorldServices s{res, audio, content, nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Arena);
        w->load(l);
        return *w;
    }
};

float step(GameWorld& w, float seconds) {
    for (int i = 0; i < static_cast<int>(std::lround(seconds / kDt)); ++i) w.fixedUpdate(PlayerInput{}, kDt);
    return w.entity("p")->box.y;
}
}  // namespace

TEST_CASE("weighted platform 2.235: it sinks under Nova at its speed, stops at its end, drifts back slowly once she leaves") {
    World env;
    GameWorld& w = env.make(96);
    CHECK(step(w, 1.0f) == 300.0f);  // nobody on it: it waits where it was placed
    w.player().teleportTo({432, 300});
    step(w, 0.1f);
    CHECK(w.player().grounded());
    const float y = step(w, 1.0f);
    CHECK(y > 350.0f && y < 370.0f);  // about 60 px in a second, Nova carried down with it
    CHECK(std::fabs(w.player().box.bottom() - y) < 3.0f);
    CHECK(step(w, 2.0f) == 396.0f);  // its end, as long as she stays
    w.player().teleportTo({100, 100});  // she leaves it
    const float back = step(w, 1.0f);
    CHECK(back < 396.0f - 25.0f && back > 396.0f - 35.0f);  // back at 30 px/s
    CHECK(step(w, 4.0f) == 300.0f);  // home, and it stays there
}

TEST_CASE("weighted platform 2.235: a negative dy lifts her; the raids cannot foresee it (where it is)") {
    World env;
    GameWorld& w = env.make(-128);
    w.player().teleportTo({432, 300});
    const float y = step(w, 1.5f);
    CHECK(y < 300.0f - 70.0f);
    CHECK(w.player().box.bottom() < 300.0f - 70.0f);
}
