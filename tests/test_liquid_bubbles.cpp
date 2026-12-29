// Lot E (2.236): the bubbles of liquid (objects « liquid » whose « forme » is not « bassin », game/gameplay/LiquidShape.h):
// they float in the air, one enters them and leaves them by every side (the top, a side, the bottom), swims in water and
// burns in lava and acid as in a pool; a pool (« bassin ») plays as it always did.

#include <cmath>
#include <cstdlib>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/LiquidShape.h"
#include "game/gameplay/entities/Entities.h"
#include "game/levels/ObjectTypes.h"
#include "game/outremonde/Formes.h"
#include "tests/TestFramework.h"

#ifdef _WIN32
#define COSMIC_LB_NULL "NUL"
#else
#define COSMIC_LB_NULL "/dev/null"
#endif

using namespace cosmic;

namespace {
constexpr float kDt = 1.0f / 120.0f;
constexpr float kFloor = 800.0f;  // LevelData::makeEmpty's ground
// The bubble: a round one, 240 px across, its bottom 200 px over the ground.
const Rect kBubble{900.0f, 360.0f, 240.0f, 240.0f};
constexpr uint32_t kJump = 1u << static_cast<int>(Action::Jump);
constexpr uint32_t kForm = 1u << InputFrame::kFormBit;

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

/// A bubble of `kind` in the air (`forme`), and a ledge left of it at its middle height (to walk into its side).
LevelData level(const char* kind, const char* forme = "bulle") {
    LevelData l = LevelData::makeEmpty("test_bulles", "Test", "sylvanox");
    l.intro.steps.clear();
    l.objects.push_back(obj("bulle", "liquid", kBubble, {{"kind", kind}, {"forme", forme}}));
    l.objects.push_back(obj("rebord", "solid", {700.0f, kBubble.center().y, 190.0f, 16.0f}));
    return l;
}

InputFrame frame(int mx = 0, uint32_t held = 0, uint32_t pressed = 0, int my = 0) {
    InputFrame f;
    f.moveX = static_cast<int8_t>(mx * 127);
    f.moveY = static_cast<int8_t>(my * 127);
    f.held = held;
    f.pressed = pressed;
    if (mx > 0) f.held |= 1u << static_cast<int>(Action::MoveRight);
    if (mx < 0) f.held |= 1u << static_cast<int>(Action::MoveLeft);
    if (my < 0) f.held |= 1u << static_cast<int>(Action::MoveUp);
    return f;
}

void run(GameWorld& w, int frames, const InputFrame& f = {}) {
    for (int i = 0; i < frames; ++i) stepWorld(w, f, kDt);
}

void place(Player& p, float cx, float feet, Vec2 vel = {}) {
    p.box.x = cx - p.box.w * 0.5f;
    p.box.y = feet - p.box.h;
    p.prevBox = p.box;
    p.vel = vel;
}

const LiquidShape kShape = liquidShape(kBubble, LiquidForm::Bulle);
bool inside(const Player& p) { return shapeContains(kShape, p.box.center()); }
}  // namespace

TEST_CASE("liquid bubbles: the forms and their geometry (a pool stays a rectangle)") {
    CHECK(liquidForm("bassin") == LiquidForm::Bassin);
    CHECK(liquidForm("") == LiquidForm::Bassin);
    CHECK(liquidForm("n'importe quoi") == LiquidForm::Bassin);
    CHECK(liquidForm("bulle") == LiquidForm::Bulle);
    CHECK(liquidForm("ovale") == LiquidForm::Ovale);
    CHECK(liquidForm("capsule") == LiquidForm::Capsule);
    CHECK(liquidForm("coussin") == LiquidForm::Coussin);
    // A round bubble in a wide frame: a circle as tall as the frame, centred.
    const LiquidShape round = liquidShape({0, 0, 300, 100}, LiquidForm::Bulle);
    CHECK(std::abs(round.bounds.x - 100.0f) < 0.01f && std::abs(round.bounds.w - 100.0f) < 0.01f);
    CHECK(shapeContains(round, {150, 50}));
    CHECK(!shapeContains(round, {102, 2}));             // its frame's corner: outside the circle
    CHECK(!shapeIntersects(round, {100, 0, 10, 10}));   // a body in that corner does not touch it
    CHECK(shapeIntersects(round, {145, -5, 10, 10}));   // over its top: it does
    CHECK(std::abs(shapeTopAt(round, 150) - 0.0f) < 0.01f);
    CHECK(std::abs(shapeBottomAt(round, 150) - 100.0f) < 0.01f);
    CHECK(shapeTopAt(round, 110) > 20.0f);              // lower towards its sides
    // An oval fills its frame; a capsule's sides are straight; a cushion's corners are small.
    const LiquidShape oval = liquidShape({0, 0, 300, 100}, LiquidForm::Ovale);
    CHECK(shapeContains(oval, {5, 50}) && !shapeContains(oval, {5, 10}));
    const LiquidShape caps = liquidShape({0, 0, 300, 100}, LiquidForm::Capsule);
    CHECK(shapeContains(caps, {60, 2}) && !shapeContains(caps, {2, 2}));
    const LiquidShape cush = liquidShape({0, 0, 300, 100}, LiquidForm::Coussin);
    CHECK(shapeContains(cush, {20, 4}) && !shapeContains(cush, {1, 1}));
    // A pool is its rectangle, exactly.
    const LiquidShape pool = liquidShape({0, 0, 300, 100}, LiquidForm::Bassin);
    CHECK(!pool.round());
    const Rect frameRect{0, 0, 300, 100}, corner{-5, -5, 6, 6};
    CHECK(shapeIntersects(pool, corner) == frameRect.intersects(corner));
    // The outline goes around it, inside its frame.
    for (const LiquidShape& s : {round, oval, caps, cush}) {
        const auto pts = shapeOutline(s, 8.0f);
        CHECK(pts.size() >= 32);
        for (const Vec2& p : pts) CHECK(s.bounds.expanded(0.01f).contains(p));
    }
}

TEST_CASE("liquid bubbles: every form is offered by the editor for every liquid") {
    const ObjectTypeInfo* t = ObjectTypes::find("liquid");
    CHECK(t != nullptr);
    if (!(t != nullptr)) return;
    const PropDef* forme = nullptr;
    for (const PropDef& p : t->props)
        if (p.key == "forme") forme = &p;
    CHECK(forme != nullptr);
    if (!(forme != nullptr)) return;
    CHECK(forme->def == Json("bassin"));
    CHECK(forme->options.size() == 5);
    CHECK(forme->optionLabels.size() == forme->options.size());
}

TEST_CASE("liquid bubbles: Nova falls into a bubble of water from above, swims, sinks out of its bottom and lands") {
    World env;
    GameWorld& w = env.make(level("water"));
    run(w, 60);
    Player& p = w.player();
    place(p, kBubble.center().x, kBubble.y - 40.0f);
    bool wet = false, wetInside = false;
    int frames = 0;
    for (; frames < 1200 && !(wet && !p.inWater && p.box.y > kBubble.bottom()); ++frames) {
        stepWorld(w, frame(), kDt);
        wet = wet || p.inWater;
        wetInside = wetInside || (p.inWater && inside(p));
    }
    CHECK(wet);
    CHECK(wetInside);
    CHECK(p.box.y > kBubble.bottom());  // out by its bottom
    CHECK(!p.inWater);
    run(w, 240);
    CHECK(p.grounded());
    CHECK(std::abs(p.box.bottom() - kFloor) < 1.0f);  // fallen to the ground
}

TEST_CASE("liquid bubbles: in by the side, out by the other side, she falls again") {
    World env;
    GameWorld& w = env.make(level("water"));
    run(w, 60);
    Player& p = w.player();
    place(p, 760.0f, kBubble.center().y);  // on the ledge, left of the bubble, at its middle height
    run(w, 30);
    CHECK(p.grounded());
    if (!(p.grounded())) return;
    bool wet = false;
    float enteredX = 0.0f;
    Vec2 left{};  // where she was when she left the water
    for (int i = 0; i < 600 && !(wet && !p.inWater); ++i) {
        // Right held; in the water, a stroke whenever she has sunk under its middle (she sinks slowly).
        const uint32_t stroke = p.inWater && p.box.center().y > kBubble.center().y + 8.0f && i % 12 == 0 ? kJump : 0u;
        stepWorld(w, frame(1, stroke, stroke), kDt);
        if (p.inWater && !wet) enteredX = p.box.right();
        wet = wet || p.inWater;
        left = p.box.center();
    }
    CHECK(wet);
    CHECK(enteredX < kBubble.x + 30.0f);  // by its left side
    CHECK(!p.inWater);
    CHECK(left.x > kBubble.center().x + kBubble.w * 0.35f);              // out of its right side,
    CHECK(std::abs(left.y - kBubble.center().y) < kBubble.h * 0.35f);    // across it, swimming (not by its top or bottom)
    run(w, 30, frame(1));
    CHECK(p.box.x > kBubble.right() - 4.0f);
    run(w, 240);
    CHECK(std::abs(p.box.bottom() - kFloor) < 1.0f);  // she falls to the ground
}

TEST_CASE("liquid bubbles: in from below, she swims up to its top and leaps out of it") {
    World env;
    GameWorld& w = env.make(level("water"));
    run(w, 60);
    Player& p = w.player();
    place(p, kBubble.center().x, kBubble.bottom() + 60.0f, {0.0f, -520.0f});  // thrown up under it
    bool wet = false;
    for (int i = 0; i < 60 && !wet; ++i) {
        stepWorld(w, frame(0, kJump), kDt);
        wet = p.inWater;
    }
    CHECK(wet);
    if (!(wet)) return;  // in by its bottom
    float lowest = kFloor;
    for (int i = 0; i < 600; ++i) {
        stepWorld(w, frame(0, kJump, i % 30 == 0 ? kJump : 0u), kDt);  // swims up, Jump pressed now and then
        lowest = std::min(lowest, p.box.bottom());
    }
    CHECK(lowest < kBubble.y - 20.0f);  // out by its top, her feet well above it
    // Left alone over it: she falls back into it, then sinks out of its bottom.
    run(w, 1500);
    CHECK(std::abs(p.box.bottom() - kFloor) < 1.0f);
}

TEST_CASE("liquid bubbles: the frame's corners are air, only the shape is liquid") {
    World env;
    GameWorld& w = env.make(level("water"));
    run(w, 60);
    Player& p = w.player();
    // In the frame's upper-left corner, outside the circle: dry.
    place(p, kBubble.x + 12.0f, kBubble.y + 30.0f);
    stepWorld(w, frame(), kDt);
    CHECK(!p.inWater);
    // In its middle: wet.
    place(p, kBubble.center().x, kBubble.center().y + 10.0f);
    stepWorld(w, frame(), kDt);
    CHECK(p.inWater);
}

TEST_CASE("liquid bubbles: lava and acid bubbles burn as their pools do, in every form") {
    for (const char* kind : {"lava", "acid"}) {
        for (const char* forme : {"bulle", "ovale", "capsule", "coussin"}) {
            World env;
            GameWorld& w = env.make(level(kind, forme));
            run(w, 60);
            Player& p = w.player();
            place(p, kBubble.center().x, kBubble.y - 30.0f);
            bool died = false;
            for (int i = 0; i < 240 && !died; ++i) {
                stepWorld(w, frame(), kDt);
                died = !p.alive() || p.respawning();
            }
            CHECK(died);
        }
    }
    // Icy water is swum, in a capsule as in a pool.
    World env;
    GameWorld& w = env.make(level("icewater", "capsule"));
    run(w, 60);
    Player& p = w.player();
    place(p, kBubble.center().x, kBubble.center().y + 10.0f);
    stepWorld(w, frame(), kDt);
    CHECK(p.inWater);
    CHECK(p.alive());
}

TEST_CASE("liquid bubbles: the Poisson swims in a bubble, held at its outline, and leaves it by its side") {
    World env;
    GameWorld& w = env.make(level("water"));
    run(w, 60);
    Player& p = w.player();
    p.grantForme(outremonde::Forme::Poisson);
    stepWorld(w, frame(0, kForm, kForm), kDt);  // the wheel: Form held, Up-Right, Form let go
    InputFrame ur = frame(1, kForm, 0, -1);
    run(w, 6, ur);
    InputFrame rel;
    rel.released = kForm;
    stepWorld(w, rel, kDt);
    run(w, 30);
    CHECK(p.forme() == outremonde::Forme::Poisson);
    if (!(p.forme() == outremonde::Forme::Poisson)) return;
    place(p, kBubble.center().x, kBubble.center().y + 40.0f);
    run(w, 240, frame(0, 0, 0, -1));  // Up: she rises, the outline holds her
    CHECK(p.inWater);
    CHECK(std::abs(p.box.bottom() - (shapeTopAt(liquidShape(kBubble, LiquidForm::Bulle, 3.0f), p.box.center().x) + p.box.h * 0.6f)) < 2.0f);
    place(p, kBubble.center().x, kBubble.center().y);
    for (int i = 0; i < 240 && p.box.x <= kBubble.right(); ++i) stepWorld(w, frame(1), kDt);
    CHECK(p.box.x > kBubble.right());  // out by its side
    run(w, 600);
    CHECK(!p.inWater);
    CHECK(std::abs(p.box.bottom() - kFloor) < 1.0f);  // a fish out of the water falls
}

TEST_CASE("liquid bubbles: a pool touches as before (its surface 5 px under its top, its rectangle)") {
    World env;
    LevelData l = LevelData::makeEmpty("test_bassin", "Test", "sylvanox");
    l.intro.steps.clear();
    l.objects.push_back(obj("lac", "liquid", {600, 560, 800, 240}, {{"kind", "water"}}));
    l.objects.push_back(obj("lac2", "liquid", {1500, 560, 400, 240}, {{"kind", "water"}, {"forme", "bassin"}}));
    GameWorld& w = env.make(l);
    run(w, 10);
    int seen = 0;
    for (const auto& e : w.entities()) {
        const auto* lq = dynamic_cast<const LiquidEntity*>(e.get());
        if (!lq) continue;
        ++seen;
        CHECK(!lq->bubble());
        const Rect ob = lq->overlapBox();
        CHECK(std::abs(ob.y - (lq->box.y + 5.0f)) < 0.01f && std::abs(ob.h - (lq->box.h - 5.0f)) < 0.01f);
        CHECK(lq->surfaceAt(lq->box.center().x) == lq->box.y);
        for (float y = lq->box.y - 40.0f; y < lq->box.bottom() + 20.0f; y += 3.0f)
            for (float x = lq->box.x - 30.0f; x < lq->box.x + 30.0f; x += 7.0f) {
                const Rect body{x, y, 14.0f, 22.0f};
                CHECK(lq->overlaps(body) == ob.intersects(body));
            }
    }
    CHECK(seen == 2);
}

TEST_CASE("liquid bubbles: the sheet is its generator's output") {
    if (std::system("python3 -c \"import numpy, PIL\" > " COSMIC_LB_NULL " 2>&1") != 0) {
        std::printf("  (python3 + numpy + Pillow absents : vérification du générateur des bulles sautée)\n");
        return;
    }
    CHECK(std::system("python3 tools/assetgen/environment/liquid_bubbles.py --check > " COSMIC_LB_NULL " 2>&1") == 0);
}
