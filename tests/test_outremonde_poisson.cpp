// L'Outremonde, étape 3 (docs/OUTREMONDE.md « Les formes de Nova »): the Poisson — under water she swims fast where the
// stick points, weightless, held at the surface unless Jump is held (then she leaps out), and a current carries her a
// quarter of what it carries Nova; out of the water she only hops.

#include <cmath>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/outremonde/Formes.h"
#include "tests/TestFramework.h"

using namespace cosmic;
using outremonde::Forme;
using outremonde::formeBit;

namespace {
constexpr float kDt = 1.0f / 120.0f;
constexpr float kFloor = 800.0f;    // LevelData::makeEmpty's ground
constexpr float kSurface = 560.0f;  // the lake's top
constexpr uint32_t kForm = 1u << InputFrame::kFormBit;
constexpr uint32_t kJump = 1u << static_cast<int>(Action::Jump);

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

LevelObject obj(const char* id, const char* type, Rect r, Json props = Json::object()) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = "gameplay";
    o.rect = r;
    o.props = std::move(props);
    return o;
}

/// A lake from x 600 to 1400, 240 deep down to the ground; with `current`, a current through all of it, to the left.
LevelData level(bool current = false) {
    LevelData l = LevelData::makeEmpty("test_poisson", "Test", "sylvanox");
    l.intro.steps.clear();
    l.objects.push_back(obj("lake", "liquid", {600, kSurface, 800, kFloor - kSurface}, {{"kind", "water"}}));
    if (current) l.objects.push_back(obj("flow", "current", {600, kSurface, 800, kFloor - kSurface}, {{"dir", "left"}, {"speed", 120.0}}));
    return l;
}

InputFrame frame(int mx = 0, int my = 0, uint32_t held = 0, uint32_t pressed = 0, uint32_t released = 0) {
    InputFrame f;
    f.moveX = static_cast<int8_t>(mx * 127);
    f.moveY = static_cast<int8_t>(my * 127);
    f.held = held;
    f.pressed = pressed;
    f.released = released;
    if (mx > 0) f.held |= 1u << static_cast<int>(Action::MoveRight);
    if (mx < 0) f.held |= 1u << static_cast<int>(Action::MoveLeft);
    if (my > 0) f.held |= 1u << static_cast<int>(Action::MoveDown);
    if (my < 0) f.held |= 1u << static_cast<int>(Action::MoveUp);
    return f;
}

void run(GameWorld& w, int frames, const InputFrame& f = {}) {
    for (int i = 0; i < frames; ++i) stepWorld(w, f, kDt);
}

/// The wheel as a player uses it: Form held, Up-Right, Form let go.
void wheelUpRight(GameWorld& w) {
    stepWorld(w, frame(0, 0, kForm, kForm), kDt);
    run(w, 6, frame(1, -1, kForm));
    stepWorld(w, frame(0, 0, 0, 0, kForm), kDt);
}

void place(Player& p, float x, float feet) {
    p.box.x = x - p.box.w * 0.5f;
    p.box.y = feet - p.box.h;
    p.prevBox = p.box;
    p.vel = {};
}

Player& poisson(GameWorld& w) {
    run(w, 60);
    Player& p = w.player();
    p.grantForme(Forme::Poisson);
    wheelUpRight(w);
    run(w, 30);
    return p;
}

/// The highest her feet go after one press of Jump (and a second one at the top), from the ground left of the lake.
float jumpReach(GameWorld& w, Player& p) {
    place(p, 300.0f, kFloor);
    run(w, 30);
    float top = p.box.bottom();
    stepWorld(w, frame(0, 0, kJump, kJump), kDt);
    for (int i = 0; i < 90; ++i) {
        stepWorld(w, frame(0, 0, kJump, i == 25 ? kJump : 0u), kDt);  // pressed again near the top: a second jump if she has one
        top = std::min(top, p.box.bottom());
    }
    run(w, 120);
    return kFloor - top;
}

/// How far she goes in one second with this stick, from the middle of the lake.
Vec2 swim(GameWorld& w, Player& p, int mx, int my, uint32_t held = 0) {
    place(p, 1000.0f, 720.0f);
    const Vec2 from = p.box.center();
    run(w, 120, frame(mx, my, held));
    return p.box.center() - from;
}
}  // namespace

TEST_CASE("poisson: playable, taken with Up-Right — a small fish that only hops out of the water") {
    const outremonde::FormeInfo& info = outremonde::formeInfo(Forme::Poisson);
    CHECK(info.ready);
    CHECK(info.jump);
    CHECK(!info.attack);
    CHECK(info.mount);
    CHECK((outremonde::formesJouables() & formeBit(Forme::Poisson)) != 0);

    World env;
    GameWorld& w = env.make(level());
    run(w, 60);
    Player& p = w.player();
    const float novaTop = p.config().maxRunSpeed;
    const float novaJump = jumpReach(w, p);
    place(p, 160.0f, kFloor);
    wheelUpRight(w);  // not won: nothing
    CHECK(p.forme() == Forme::Nova);

    poisson(w);
    CHECK(p.forme() == Forme::Poisson);
    CHECK(std::abs(p.box.w - 14.0f) < 0.01f);
    CHECK(std::abs(p.box.h - 10.0f) < 0.01f);
    CHECK(p.config().maxRunSpeed < novaTop * 0.5f);
    const float reach = jumpReach(w, p);
    CHECK(std::abs(reach - outremonde::kPoissonHop) < 3.0f);  // her hop, and no second one
    CHECK(novaJump > reach * 3.0f);
}

TEST_CASE("poisson: under water she swims fast where the stick points, stays put left alone, sits at the surface") {
    World env;
    GameWorld& w = env.make(level());
    run(w, 60);
    Player& nova = w.player();
    const Vec2 novaRight = swim(w, nova, 1, 0);
    const Vec2 novaStill = swim(w, nova, 0, 0);

    Player& p = poisson(w);
    const Vec2 right = swim(w, p, 1, 0);
    CHECK(right.x > 150.0f);
    CHECK(right.x > novaRight.x * 1.8f);
    CHECK(std::abs(right.y) < 4.0f);  // weightless
    const Vec2 still = swim(w, p, 0, 0);
    CHECK(std::abs(still.y) < 1.0f);  // Nova sinks
    CHECK(novaStill.y > 20.0f);
    const Vec2 down = swim(w, p, 0, 1);
    CHECK(down.y > 60.0f);  // she dives (stopped by the ground)
    const Vec2 diag = swim(w, p, -1, -1);
    CHECK(diag.x < -80.0f);
    CHECK(diag.y < -80.0f);

    // Up alone: she rises and the surface holds her, more than half under, for good.
    place(p, 1000.0f, 760.0f);
    float top = kFloor;
    for (int i = 0; i < 360; ++i) {
        stepWorld(w, frame(0, -1), kDt);
        top = std::min(top, p.box.bottom());
    }
    CHECK(top > kSurface + p.box.h * 0.5f);
    CHECK(std::abs(p.box.bottom() - (kSurface + p.box.h * 0.6f)) < 1.0f);
    CHECK(p.inWater);

    // Jump held: she leaps out with her speed, higher than her hop on land.
    place(p, 1000.0f, 760.0f);
    top = kFloor;
    for (int i = 0; i < 240; ++i) {
        stepWorld(w, frame(0, 0, kJump, i == 0 ? kJump : 0u), kDt);
        top = std::min(top, p.box.bottom());
    }
    CHECK(top < kSurface - outremonde::kPoissonHop);
}

TEST_CASE("poisson: a current carries her a quarter of what it carries Nova, she swims up it") {
    World env;
    GameWorld& w = env.make(level(true));
    run(w, 60);
    Player& nova = w.player();
    const Vec2 novaDrift = swim(w, nova, 0, 0);
    const Vec2 novaUp = swim(w, nova, 1, 0);
    CHECK(novaDrift.x < -100.0f);
    CHECK(novaUp.x < 0.0f);  // Nova cannot swim up it

    Player& p = poisson(w);
    const Vec2 drift = swim(w, p, 0, 0);
    CHECK(drift.x < -20.0f);
    CHECK(drift.x > -40.0f);
    const Vec2 up = swim(w, p, 1, 0);
    CHECK(up.x > 120.0f);
}

TEST_CASE("poisson: the save keeps her") {
    const outremonde::FormesSave s = outremonde::FormesSave::fromJson(Json::parse(R"({"owned":["poisson","mini"],"current":"poisson"})"));
    CHECK(s.owned == (formeBit(Forme::Poisson) | formeBit(Forme::Mini)));
    CHECK(s.current == Forme::Poisson);
    CHECK(outremonde::FormesSave::fromJson(s.toJson()) == s);
}
