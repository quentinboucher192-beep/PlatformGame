// Les parcours, « toutes les surfaces × toutes les formes »: each form of Nova on the surfaces of the levels — carried by
// a moving platform (along and up), by a conveyor, thrown by a bounce mushroom and a boost pad, a crumbling platform
// giving way under her, a beat platform letting her fall, a bounce surface — as it should, and never stuck in one.

#include <cmath>
#include <cstdio>
#include <string>

#include "engine/audio/AudioSystem.h"
#include "engine/input/InputTypes.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/outremonde/Formes.h"
#include "game/player/Player.h"
#include "tests/TestFramework.h"

using namespace cosmic;
using outremonde::Forme;

namespace {
constexpr float kDt = 1.0f / 120.0f;
constexpr float kFloor = 800.0f;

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
        LevelData l = LevelData::makeEmpty("test_surfaces", "Test", "sylvanox");
        l.intro.steps.clear();
        for (auto& o : objs) l.objects.push_back(std::move(o));
        WorldServices s{res, audio, content, nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Arena);
        w->load(l);
        return *w;
    }
};

LevelObject obj(const char* id, const char* type, Rect r, Json props = Json::object()) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = "gameplay";
    o.rect = r;
    o.props = std::move(props);
    return o;
}

void run(GameWorld& w, int frames) {
    for (int i = 0; i < frames; ++i) stepWorld(w, InputFrame{}, kDt);
}

Player& as(GameWorld& w, Forme f) {
    run(w, 30);
    Player& p = w.player();
    if (f != Forme::Nova) p.grantForme(f);
    CHECK(p.takeForme(w, f, true));
    run(w, 10);
    return p;
}

/// Standing on `top` at `x` (her centre), at rest.
void stand(Player& p, float x, float top) {
    p.leaveRail();
    p.box.x = x - p.box.w * 0.5f;
    p.box.y = top - p.box.h;
    p.prevBox = p.box;
    p.vel = {};
}

const char* name(Forme f) { return outremonde::formeInfo(f).id; }
}  // namespace

TEST_CASE("surfaces × formes: a moving platform carries every form along and up, a conveyor carries her, none is left behind") {
    for (int i = 0; i < outremonde::kFormes; ++i) {
        const Forme f = static_cast<Forme>(i);
        {
            World env;
            GameWorld& w = env.make({obj("long", "moving_platform", {400, 700, 96, 16}, Json{{"dx", 160}, {"dy", 0}, {"speed", 60}, {"wait", 0.0}})});
            Player& p = as(w, f);
            stand(p, 448.0f, 700.0f);
            run(w, 20);
            const LevelEntity* mp = w.entity("long");
            const float px = p.box.center().x - mp->box.center().x;
            run(w, 120);
            const float drift = std::abs(p.box.center().x - mp->box.center().x - px);
            if (drift > 3.0f || std::abs(p.box.bottom() - mp->box.y) > 1.0f) std::printf("  %s : plateforme mobile, écart %.1f px\n", name(f), drift);
            CHECK(drift < 3.0f);
            CHECK(std::abs(p.box.bottom() - mp->box.y) < 1.0f);
        }
        {
            World env;
            GameWorld& w = env.make({obj("haut", "moving_platform", {400, 700, 96, 16}, Json{{"dx", 0}, {"dy", -96}, {"speed", 50}, {"wait", 0.0}})});
            Player& p = as(w, f);
            stand(p, 448.0f, 700.0f);
            run(w, 150);
            const LevelEntity* mp = w.entity("haut");
            CHECK(mp->box.y < 690.0f);
            if (std::abs(p.box.bottom() - mp->box.y) > 1.0f) std::printf("  %s : plateforme qui monte, %.1f px de ses pieds\n", name(f), p.box.bottom() - mp->box.y);
            CHECK(std::abs(p.box.bottom() - mp->box.y) < 1.0f);
        }
        {
            World env;
            GameWorld& w = env.make({obj("tapis", "conveyor", {400, 800, 256, 8}, Json{{"speed", 90}})});
            Player& p = as(w, f);
            stand(p, 440.0f, kFloor);
            run(w, 120);
            const float moved = p.box.center().x - 440.0f;
            if (moved < 60.0f) std::printf("  %s : tapis roulant, %.0f px en 1 s\n", name(f), moved);
            CHECK(moved > 60.0f);
        }
    }
}

TEST_CASE("surfaces × formes: a bounce mushroom and a boost pad throw every form, a crumbling platform and a beat platform let every form fall") {
    for (int i = 0; i < outremonde::kFormes; ++i) {
        const Forme f = static_cast<Forme>(i);
        {
            World env;
            GameWorld& w = env.make({obj("champi", "bounce_pad", {440, 784, 32, 16}, Json{{"power", 430}})});
            Player& p = as(w, f);
            stand(p, 456.0f, 760.0f);
            float up = 0.0f;
            for (int k = 0; k < 120; ++k) {
                stepWorld(w, InputFrame{}, kDt);
                up = std::min(up, p.vel.y);
            }
            if (up > -300.0f) std::printf("  %s : champignon, %.0f px/s\n", name(f), up);
            CHECK(up < -300.0f);
        }
        {
            World env;
            GameWorld& w = env.make({obj("boost", "boost_pad", {400, 800, 96, 8}, Json{{"dir", "right"}, {"speed", 520}})});
            Player& p = as(w, f);
            stand(p, 420.0f, kFloor);
            float fast = 0.0f;
            for (int k = 0; k < 30; ++k) {
                stepWorld(w, InputFrame{}, kDt);
                fast = std::max(fast, p.vel.x);
            }
            if (fast < 300.0f) std::printf("  %s : accélérateur, %.0f px/s\n", name(f), fast);
            CHECK(fast > 300.0f);
        }
        {
            World env;
            GameWorld& w = env.make({obj("fragile", "crumble_platform", {400, 700, 64, 16}, Json{{"delay", 0.3}, {"respawn", 30.0}}),
                                     obj("rythme", "beat_platform", {600, 700, 64, 16}, Json{{"period", 2.0}, {"on", 1.0}, {"offset", 0.0}, {"warn", 0.2}})});
            Player& p = as(w, f);
            stand(p, 432.0f, 700.0f);
            run(w, 120);
            if (p.box.bottom() < 720.0f) std::printf("  %s : plateforme fragile, toujours dessus\n", name(f));
            CHECK(p.box.bottom() > 720.0f);
            // On the beat platform as it shows (the level's clock at a whole period), fallen once it goes.
            run(w, static_cast<int>(std::ceil((2.0f - std::fmod(w.time(), 2.0f)) * 120.0f)) + 2);
            stand(p, 632.0f, 700.0f);
            run(w, 60);
            const bool held = std::abs(p.box.bottom() - 700.0f) < 1.0f;
            run(w, 120);
            if (!held || p.box.bottom() < 720.0f) std::printf("  %s : plateforme au rythme (portée %d)\n", name(f), held ? 1 : 0);
            CHECK(held);
            CHECK(p.box.bottom() > 720.0f);
        }
    }
}

TEST_CASE("surfaces × formes: a cloud that sinks under her and one that lifts her (2.235, « weighted ») carry every form, and come back once left") {
    for (int i = 0; i < outremonde::kFormes; ++i) {
        const Forme f = static_cast<Forme>(i);
        for (const float dy : {96.0f, -128.0f}) {
            World env;
            GameWorld& w = env.make({obj("nuage", "moving_platform", {400, 640, 64, 16},
                                         Json{{"dx", 0}, {"dy", dy}, {"speed", 45}, {"back", 25}, {"weighted", true}, {"oneway", true}, {"style", "cloud_puff"}})});
            Player& p = as(w, f);
            const LevelEntity* cloud = w.entity("nuage");
            const float home = cloud->box.y;
            stand(p, 432.0f, home);
            run(w, 120);
            const float moved = cloud->box.y - home;
            const bool on = std::abs(p.box.bottom() - cloud->box.y) < 1.0f;
            if (std::abs(moved) < 30.0f || !on)
                std::printf("  %s : nuage %s, %.0f px, %s\n", name(f), dy > 0 ? "qui s'enfonce" : "qui monte", moved, on ? "dessus" : "plus dessus");
            CHECK(dy > 0 ? moved > 30.0f : moved < -30.0f);  // it went its way under her…
            CHECK(on);                                      // … with her on it
            // Off it (to the side, onto nothing: she falls past it), it drifts back home.
            stand(p, 300.0f, 800.0f);
            run(w, 600);
            CHECK(std::abs(cloud->box.y - home) < 1.0f);
        }
    }
}
