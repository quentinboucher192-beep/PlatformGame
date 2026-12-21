// 2.187 (simulation 35): the moving platforms on a route of several stops (`path`) or a closed circuit (`loop`),
// docs/LEVEL_FORMAT.md « Plateformes ».

#include <cmath>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/LevelZones.h"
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
    GameWorld& make(Json props) {
        LevelData l = LevelData::makeEmpty("test_route", "Test", "sylvanox");
        l.intro.steps.clear();
        LevelObject o;
        o.id = "p";
        o.type = "moving_platform";
        o.layer = "gameplay";
        o.rect = {400, 600, 48, 16};
        o.props = std::move(props);
        l.objects.push_back(o);
        WorldServices s{res, audio, content, nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Arena);
        w->load(l);
        return *w;
    }
};

/// Where the platform is after `seconds` more.
Vec2 after(GameWorld& w, float seconds) {
    for (int i = 0; i < static_cast<int>(std::lround(seconds / kDt)); ++i) w.fixedUpdate(PlayerInput{}, kDt);
    return w.entity("p")->box.pos();
}

bool near(Vec2 a, Vec2 b) { return distance(a, b) < 3.0f; }
}  // namespace

TEST_CASE("platform route 2.187: the stops are read from dx, dy then `path`; a stop that is not two numbers is skipped") {
    LevelObject o;
    o.type = "moving_platform";
    o.rect = {100, 100, 48, 16};
    o.props = {{"dx", 64}, {"dy", 0}, {"path", "64,-32; oops ;0 , -32"}};
    const std::vector<Vec2> pts = LevelZones::routePoints(o);
    CHECK(pts.size() == 4);
    if (pts.size() != 4) return;
    CHECK(pts[1].x == 64.0f);
    CHECK(pts[2].x == 64.0f);
    CHECK(pts[2].y == -32.0f);
    CHECK(pts[3].x == 0.0f);
    CHECK(pts[3].y == -32.0f);
    const Rect r = LevelZones::reach(o);  // what wakes its zone: every stop
    CHECK(r.y == 68.0f);
    CHECK(r.right() == 212.0f);
}

TEST_CASE("platform route 2.187: the editor moves a stop (dx, dy for the first, its point of `path` for the others)") {
    LevelObject o;
    o.type = "moving_platform";
    o.props = {{"dx", 64}, {"dy", 0}, {"path", "64,-32; bad; 0,-32"}};
    LevelZones::setRouteStop(o, 3, {-8, -40});
    CHECK(o.propStr("path") == "64,-32; -8,-40");  // the unreadable stop is dropped, as the game skips it
    LevelZones::setRouteStop(o, 1, {96, 16});
    CHECK(o.prop<float>("dx", 0.0f) == 96.0f);
    CHECK(o.prop<float>("dy", 0.0f) == 16.0f);
    LevelZones::setRouteStop(o, 9, {1, 1});  // no such stop: nothing changes
    CHECK(LevelZones::routePoints(o).size() == 4);
}

TEST_CASE("platform route 2.187: a closed circuit goes round its stops at its speed, never stopping, always the same way") {
    World env;
    // A square of 96 px: 384 px at 64 px/s, 6 s a round.
    GameWorld& w = env.make({{"dx", 96}, {"dy", 0}, {"path", "96,-96; 0,-96"}, {"loop", true}, {"speed", 64}});
    CHECK(near(w.entity("p")->box.pos(), {400, 600}));
    CHECK(near(after(w, 1.5f), {496, 600}));
    CHECK(near(after(w, 1.5f), {496, 504}));
    CHECK(near(after(w, 0.75f), {448, 504}));  // half the third side: an even pace, no easing
    CHECK(near(after(w, 0.75f), {400, 504}));
    CHECK(near(after(w, 1.5f), {400, 600}));   // home after one round
    CHECK(near(after(w, 1.5f), {496, 600}));   // and round again the same way, no pause
}

TEST_CASE("platform route 2.187: without `loop` it goes through its stops to the last one, waits, and comes back the same way") {
    World env;
    GameWorld& w = env.make({{"dx", 96}, {"dy", 0}, {"path", "96,-96"}, {"speed", 64}, {"wait", 1.0f}});
    CHECK(near(after(w, 3.0f), {496, 504}));  // eased at its two ends: the whole way in 192 / 64 s
    CHECK(near(after(w, 0.9f), {496, 504}));  // its pause at the end
    const Vec2 back = after(w, 1.6f);
    CHECK(back.x > 490.0f);  // back along the same stops: on the side (96, 0) → (96, -96)
    CHECK(back.y > 520.0f);
    CHECK(near(after(w, 1.5f), {400, 600}));
}

TEST_CASE("platform route 2.187: without `path` or `loop`, the route of always (dx, dy only)") {
    World env;
    GameWorld& w = env.make({{"dx", 128}});
    CHECK(near(after(w, 0.0f), {400, 600}));
    CHECK(LevelZones::routePoints(w.entity("p")->object()).size() == 2);
}
