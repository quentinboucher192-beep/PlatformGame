// L'Outremonde, étape 3 (docs/OUTREMONDE.md « Les formes de Nova »): the Ressort — she never runs: the stick hops her
// along; Jump held on the ground charges a very high leap, let go it springs her up; a wall she meets in the air
// springs her off, to the other wall of a chimney, never back up the same one.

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
constexpr float kFloor = 800.0f;  // LevelData::makeEmpty's ground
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

LevelObject wall(const char* id, Rect r) {
    LevelObject o;
    o.id = id;
    o.type = "solid";
    o.layer = "terrain";
    o.rect = r;
    return o;
}

/// One wall from x 700; a chimney 40 px wide between x 1016 and 1056, 500 px high.
LevelData level() {
    LevelData l = LevelData::makeEmpty("test_ressort", "Test", "sylvanox");
    l.intro.steps.clear();
    l.objects.push_back(wall("mur", {700, 0, 32, kFloor}));
    l.objects.push_back(wall("chem_g", {1000, 300, 16, kFloor - 300}));
    l.objects.push_back(wall("chem_d", {1056, 300, 16, kFloor - 300}));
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

/// The wheel as a player uses it: Form held, Down-Right, Form let go.
void wheelDownRight(GameWorld& w) {
    stepWorld(w, frame(0, 0, kForm, kForm), kDt);
    run(w, 6, frame(1, 1, kForm));
    stepWorld(w, frame(0, 0, 0, 0, kForm), kDt);
}

void place(Player& p, float x, float feet = kFloor) {
    p.box.x = x - p.box.w * 0.5f;
    p.box.y = feet - p.box.h;
    p.prevBox = p.box;
    p.vel = {};
}

Player& ressort(GameWorld& w) {
    run(w, 60);
    Player& p = w.player();
    p.grantForme(Forme::Ressort);
    place(p, 300.0f);
    wheelDownRight(w);
    run(w, 30);
    return p;
}

/// The highest her feet go when Jump is held `hold` steps on the ground at x 400, then let go.
float leap(GameWorld& w, Player& p, int hold) {
    place(p, 400.0f);
    run(w, 30);
    stepWorld(w, frame(0, 0, kJump, kJump), kDt);
    for (int i = 1; i < hold; ++i) stepWorld(w, frame(0, 0, kJump), kDt);
    float top = p.box.bottom();
    stepWorld(w, frame(0, 0, 0, 0, kJump), kDt);
    for (int i = 0; i < 150; ++i) {
        stepWorld(w, frame(), kDt);
        top = std::min(top, p.box.bottom());
    }
    run(w, 60);
    return kFloor - top;
}
}  // namespace

TEST_CASE("ressort: playable, taken with Down-Right — a spring that rides, never attacks") {
    const outremonde::FormeInfo& info = outremonde::formeInfo(Forme::Ressort);
    CHECK(info.ready);
    CHECK(info.jump);
    CHECK(!info.attack);
    CHECK(info.mount);
    CHECK((outremonde::formesJouables() & formeBit(Forme::Ressort)) != 0);

    World env;
    GameWorld& w = env.make(level());
    run(w, 60);
    Player& p = w.player();
    wheelDownRight(w);  // not won: nothing
    CHECK(p.forme() == Forme::Nova);
    ressort(w);
    CHECK(p.forme() == Forme::Ressort);
    CHECK(std::abs(p.box.w - 10.0f) < 0.01f);
    CHECK(std::abs(p.box.h - 18.0f) < 0.01f);
    CHECK(std::abs(p.box.bottom() - kFloor) < 0.5f);
}

TEST_CASE("ressort: she never runs — still without the stick, the stick hops her along") {
    World env;
    GameWorld& w = env.make(level());
    Player& p = ressort(w);
    place(p, 400.0f);
    run(w, 60);
    const float x0 = p.box.x;
    run(w, 60);
    CHECK(std::abs(p.box.x - x0) < 0.5f);

    float top = kFloor, fastest = 0.0f;
    int airborne = 0;
    for (int i = 0; i < 120; ++i) {
        stepWorld(w, frame(-1), kDt);
        top = std::min(top, p.box.bottom());
        fastest = std::max(fastest, std::abs(p.vel.x));
        airborne += p.grounded() ? 0 : 1;
    }
    CHECK(p.box.x < x0 - 80.0f);
    CHECK(std::abs(kFloor - top - outremonde::kRessortHop) < 3.0f);
    CHECK(fastest < outremonde::kRessortStride + 0.5f);
    CHECK(airborne > 90);  // hop after hop
}

TEST_CASE("ressort: Jump held on the ground charges her leap — a tap springs 40 px, a full charge 150") {
    World env;
    GameWorld& w = env.make(level());
    run(w, 60);
    Player& nova = w.player();
    place(nova, 400.0f);
    run(w, 30);
    float novaTop = kFloor;
    stepWorld(w, frame(0, 0, kJump, kJump), kDt);
    for (int i = 0; i < 90; ++i) {
        stepWorld(w, frame(0, 0, kJump), kDt);
        novaTop = std::min(novaTop, nova.box.bottom());
    }
    run(w, 120);

    Player& p = ressort(w);
    CHECK(std::abs(leap(w, p, 1) - outremonde::kRessortLow) < 4.0f);
    place(p, 400.0f);
    run(w, 30);
    stepWorld(w, frame(0, 0, kJump, kJump), kDt);
    run(w, 60, frame(0, 0, kJump));
    CHECK(p.grounded());  // charging, she stays on the ground
    CHECK(p.formes().charge > 0.4f);
    run(w, 200);  // let go: that half-charged leap, landed
    CHECK(p.grounded());
    CHECK(p.formes().charge == 0.0f);
    const float full = leap(w, p, 120);
    CHECK(std::abs(full - outremonde::kRessortHigh) < 6.0f);
    CHECK(full > (kFloor - novaTop) * 2.0f);
}

// 2.235: Jump pressed as she lands (a few steps before, in the air, or at the contact) springs her far higher than her
// leap; the window missed, her ordinary leap (a tap: kRessortLow). The frames' presses only: the same steps, the same bounce.
namespace {
/// Dropped from 120 px at x 400: the step her feet touch the ground (counted from the drop).
int dropSteps(GameWorld& w, Player& p) {
    place(p, 400.0f);
    run(w, 30);
    p.box.y -= 120.0f;
    p.prevBox = p.box;
    p.vel = {};
    int k = 0;
    do {  // (the flag of the step before the drop is hers until her first step in the air)
        stepWorld(w, frame(), kDt);
        ++k;
    } while (!p.grounded() && k < 300);
    return k;
}

/// Dropped again, Jump tapped `at` steps after the drop (`landing`: the step she lands): how high her feet go next.
float bounceAt(GameWorld& w, Player& p, int landing, int at) {
    place(p, 400.0f);
    run(w, 30);
    p.box.y -= 120.0f;
    p.prevBox = p.box;
    p.vel = {};
    for (int k = 1; k < at; ++k) stepWorld(w, frame(), kDt);
    stepWorld(w, frame(0, 0, kJump, kJump), kDt);
    stepWorld(w, frame(0, 0, 0, 0, kJump), kDt);
    float top = kFloor;
    for (int i = 0; i < 200; ++i) {
        stepWorld(w, frame(), kDt);
        if (at + 2 + i > landing + 2) top = std::min(top, p.box.bottom());
    }
    run(w, 60);
    return kFloor - top;
}
}  // namespace

TEST_CASE("ressort: Jump as she lands — a mega-bounce far higher than her leap; the window missed, her ordinary leap") {
    World env;
    GameWorld& w = env.make(level());
    Player& p = ressort(w);
    const int landing = dropSteps(w, p);
    CHECK(landing > 32);
    CHECK(landing < 120);
    run(w, 60);
    const float mega = outremonde::kRessortMega;
    // In the air, 3 steps before she touches: a mega-bounce.
    const float before = bounceAt(w, p, landing, landing - 3);
    CHECK(std::abs(before - mega) < 8.0f);
    // At the contact (her first step on the ground): a mega-bounce too.
    const float contact = bounceAt(w, p, landing, landing + 1);
    CHECK(std::abs(contact - mega) < 8.0f);
    CHECK(contact > outremonde::kRessortHigh + 30.0f);  // far higher than even a full charge
    // Too late (20 steps on the ground): the tap's leap.
    const float late = bounceAt(w, p, landing, landing + 20);
    CHECK(std::abs(late - outremonde::kRessortLow) < 4.0f);
    // Too early (30 steps before): no mega-bounce.
    const float early = bounceAt(w, p, landing, landing - 30);
    CHECK(early < outremonde::kRessortLow + 6.0f);
    CHECK(p.formes().springAir == 0.0f);
    CHECK(p.formes().springLand == 0.0f);

    // Its height and its window are the visit's settings.
    outremonde::Reglages r;
    r.set(outremonde::Reglage::RessortMega, 100.0f);
    r.set(outremonde::Reglage::RessortMegaAvant, 0.0f);
    LevelData set = level();
    set.metadata["outremonde"]["reglagesFormes"] = outremonde::reglagesJson(r);
    World env2;
    GameWorld& w2 = env2.make(set);
    Player& p2 = ressort(w2);
    CHECK(std::abs(bounceAt(w2, p2, landing, landing + 1) - 100.0f) < 6.0f);
    CHECK(bounceAt(w2, p2, landing, landing - 3) < outremonde::kRessortLow + 6.0f);  // no window before: missed
}

TEST_CASE("ressort: a wall springs her off — one wall she never climbs, a chimney she goes up") {
    World env;
    GameWorld& w = env.make(level());
    Player& p = ressort(w);

    // One wall: pushed right against it for 3 s, she bounces off it and stays low.
    place(p, 680.0f);
    run(w, 30);
    float top = kFloor;
    bool sprung = false;
    for (int i = 0; i < 360; ++i) {
        stepWorld(w, frame(1), kDt);
        top = std::min(top, p.box.bottom());
        sprung = sprung || p.vel.x < -60.0f;
    }
    CHECK(sprung);
    CHECK(kFloor - top < 60.0f);
    CHECK(p.box.right() <= 700.0f + 0.01f);

    // A chimney 40 px wide: from wall to wall she climbs higher than her best leap.
    place(p, 1036.0f);
    run(w, 30);
    top = kFloor;
    for (int i = 0; i < 360; ++i) {
        stepWorld(w, frame(1), kDt);
        top = std::min(top, p.box.bottom());
    }
    CHECK(kFloor - top > outremonde::kRessortHigh + 50.0f);
}

TEST_CASE("ressort: the save keeps her") {
    const outremonde::FormesSave s = outremonde::FormesSave::fromJson(Json::parse(R"({"owned":["ressort","mini"],"current":"ressort"})"));
    CHECK(s.owned == (formeBit(Forme::Ressort) | formeBit(Forme::Mini)));
    CHECK(s.current == Forme::Ressort);
    CHECK(outremonde::FormesSave::fromJson(s.toJson()) == s);
}
