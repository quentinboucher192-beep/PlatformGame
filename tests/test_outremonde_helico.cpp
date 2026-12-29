// L'Outremonde, étape 3 (docs/OUTREMONDE.md « Les formes de Nova »): the Hélicoptère — Jump held lifts her
// slowly while her rotor lasts (it comes back once she stands), her rotor blows dust clouds away, and a crate she
// carries hangs from her hook while she flies (Interagir lets it go).

#include <cmath>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/EntityFactory.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/Mechanics6.h"
#include "game/levels/ObjectTypes.h"
#include "game/outremonde/Formes.h"
#include "game/outremonde/FormesEntities.h"
#include "tests/TestFramework.h"

using namespace cosmic;
using outremonde::Forme;
using outremonde::formeBit;

namespace {
constexpr float kDt = 1.0f / 120.0f;
constexpr float kFloor = 800.0f;  // LevelData::makeEmpty's ground
constexpr uint32_t kForm = 1u << InputFrame::kFormBit;
constexpr uint32_t kJump = 1u << static_cast<int>(Action::Jump);
constexpr uint32_t kUse = 1u << static_cast<int>(Action::Interact);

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

LevelObject obj(const char* id, const char* type, Rect r) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = "terrain";
    o.rect = r;
    return o;
}

/// A dust cloud at x 600 (32 × 64 on the ground), a crate at x 1000.
LevelData level() {
    LevelData l = LevelData::makeEmpty("test_helico", "Test", "sylvanox");
    l.intro.steps.clear();
    l.objects.push_back(obj("nuage", "om_poussiere", {600, kFloor - 64, 32, 64}));
    l.objects.push_back(obj("caisse", "carry_block", {1000, kFloor - 32, 32, 32}));
    return l;
}

InputFrame frame(int mx = 0, uint32_t held = 0, uint32_t pressed = 0, uint32_t released = 0, int my = 0) {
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

/// The wheel as a player uses it: Form held, Up-Left, Form let go.
void wheelUpLeft(GameWorld& w) {
    stepWorld(w, frame(0, kForm, kForm), kDt);
    run(w, 6, frame(-1, kForm, 0, 0, -1));
    stepWorld(w, frame(0, 0, 0, kForm), kDt);
}

void place(Player& p, float x) {
    p.box.x = x - p.box.w * 0.5f;
    p.box.y = kFloor - p.box.h;
    p.prevBox = p.box;
    p.vel = {};
}

Player& helico(GameWorld& w) {
    run(w, 60);
    Player& p = w.player();
    p.grantForme(Forme::Helico);
    place(p, 300.0f);
    wheelUpLeft(w);
    run(w, 30);
    return p;
}

/// How far right of `x` she gets in 2 s pushing right.
float walk(GameWorld& w, Player& p, float x) {
    place(p, x);
    run(w, 10);
    run(w, 240, frame(1));
    return p.box.center().x;
}

float height(const Player& p) { return kFloor - p.box.bottom(); }
}  // namespace

TEST_CASE("helico: playable, taken with Up-Left — Nova under a rotor, close to her own size, her own sheet, never attacks") {
    const outremonde::FormeInfo& info = outremonde::formeInfo(Forme::Helico);
    CHECK(info.ready);
    CHECK(info.jump);
    CHECK(!info.attack);
    CHECK((outremonde::formesJouables() & formeBit(Forme::Helico)) != 0);

    World env;
    GameWorld& w = env.make(level());
    run(w, 60);
    Player& p = w.player();
    wheelUpLeft(w);  // not won: nothing
    CHECK(p.forme() == Forme::Nova);
    helico(w);
    CHECK(p.forme() == Forme::Helico);
    CHECK(std::abs(p.box.w - 12.0f) < 0.01f);  // 2.235: no longer a cabin of 18 × 16
    CHECK(std::abs(p.box.h - 22.0f) < 0.01f);
    CHECK(p.box.h <= p.baseConfig().size.y);  // what Nova passes, she passes upright
    CHECK(p.box.w <= 16.0f);                  // a passage of one tile
    // Every clip the game plays of her has a drawing (her own rows, or Nova's other clips as aliases), the dive too.
    if (const AnimationSetPtr s = env.res.animation("animations/nova_helico.json")) {
        for (const char* c : {"idle", "run", "walk", "fly", "jump", "fall", "dive", "land", "hurt", "death", "respawn", "victory", "crouch",
                              "slide", "dash", "climb", "wall_slide", "swim", "attack", "cast", "interact", "ride"})
            CHECK(s->clip(c) != nullptr);
        CHECK(s->frameWidth == 32);
        CHECK(s->frameHeight == 32);
    }
    CHECK(p.grounded());

    // Its dust cloud is the Outremonde's own object (never in the editor), drawn from its own sheet.
    CHECK(ObjectTypes::find("om_poussiere") == nullptr);
    CHECK(EntityFactory::create(obj("x", "om_poussiere", {160, 700, 32, 64})) != nullptr);
    CHECK(env.res.animation("animations/nova_helico.json") != nullptr);
    CHECK(env.res.json("sprites/objects/outremonde_helico.json").has_value());
}

TEST_CASE("helico: Jump held lifts her slowly while her rotor lasts; spent, she falls; standing, it comes back") {
    World env;
    GameWorld& w = env.make(LevelData::makeEmpty("test_helico_vol", "Test", "sylvanox"));
    Player& p = helico(w);
    run(w, 120, frame(0, kJump, kJump));
    CHECK(!p.grounded());
    CHECK(p.formes().spinning);
    CHECK_NEAR(p.formes().rotor, 1.0f, 0.02f);
    CHECK(height(p) > 0.6f * outremonde::kHelicoLift);
    CHECK(height(p) < 1.1f * outremonde::kHelicoLift);  // slowly: never a jump's speed

    float peak = height(p);
    for (int i = 0; i < 300; ++i) {  // held on past the rotor's 3 s
        stepWorld(w, frame(0, kJump), kDt);
        peak = std::max(peak, height(p));
    }
    CHECK(std::abs(p.formes().rotor - outremonde::kHelicoRotor) < 1e-4f);
    CHECK(!p.formes().spinning);
    CHECK(peak < outremonde::kHelicoLift * outremonde::kHelicoRotor + 8.0f);
    CHECK(peak > 0.8f * outremonde::kHelicoLift * outremonde::kHelicoRotor);

    for (int i = 0; i < 600 && !p.grounded(); ++i) stepWorld(w, frame(0, kJump), kDt);  // held still: she falls all the way
    CHECK(p.grounded());
    CHECK(std::abs(p.formes().rotor - outremonde::kHelicoRotor) < 0.02f);  // nothing back in the air
    run(w, 120);  // standing 1 s
    CHECK_NEAR(p.formes().rotor, outremonde::kHelicoRotor - outremonde::kHelicoRest, 0.03f);
    run(w, 240);
    CHECK(p.formes().rotor == 0.0f);
}

TEST_CASE("helico: Down + Jump on a one-way platform drops her through it; Down held, her rotor never lifts her (2.237)") {
    World env;
    LevelData l = LevelData::makeEmpty("test_helico_traverse", "Test", "sylvanox");
    l.intro.steps.clear();
    l.objects.push_back(obj("planche", "oneway", {200, kFloor - 96, 300, 16}));
    GameWorld& w = env.make(l);
    Player& p = helico(w);
    p.box.y = kFloor - 96 - p.box.h;  // standing on the plank
    p.prevBox = p.box;
    run(w, 20);
    CHECK(p.grounded());
    CHECK(p.box.bottom() < kFloor - 90.0f);

    stepWorld(w, frame(0, kJump, kJump, 0, 1), kDt);
    run(w, 150, frame(0, kJump, 0, 0, 1));
    CHECK(!p.formes().spinning);
    CHECK(p.grounded());
    CHECK(std::abs(p.box.bottom() - kFloor) < 1.0f);  // under the plank, on the floor

    run(w, 30, frame(0, kJump));  // Down let go: Jump held lifts her again
    CHECK(p.formes().spinning);
    CHECK(!p.grounded());
}

TEST_CASE("helico: a dust cloud stops everybody; her rotor, lifting her beside it, blows it away — standing, never") {
    {
        World env;
        GameWorld& w = env.make(level());
        run(w, 60);
        CHECK(walk(w, w.player(), 500.0f) < 600.0f);  // Nova
    }
    World env;
    GameWorld& w = env.make(level());
    Player& p = helico(w);
    auto* nuage = dynamic_cast<PoussiereEntity*>(w.entity("nuage"));
    CHECK(nuage != nullptr);
    if (!nuage) return;
    CHECK(walk(w, p, 500.0f) < 600.0f);  // the Hélico taxiing: a wall
    CHECK(!nuage->gone());
    place(p, 585.0f);
    run(w, 10);
    const uint64_t before = simulationStateHash(w);
    run(w, static_cast<int>(outremonde::kHelicoBlowTime * 120.0f) - 12, frame(0, kJump, kJump));
    CHECK(!nuage->gone());  // not yet
    CHECK(simulationStateHash(w) != before);
    run(w, 20, frame(0, kJump));
    CHECK(nuage->gone());
    run(w, 240);  // down again
    CHECK(walk(w, p, 560.0f) > 640.0f);  // the way is free
}

TEST_CASE("helico: a crate she carries hangs from her hook in flight, over her on the ground; Interagir lets it fall") {
    World env;
    GameWorld& w = env.make(level());
    Player& p = helico(w);
    auto* crate = dynamic_cast<CarryBlockEntity*>(w.entity("caisse"));
    CHECK(crate != nullptr);
    if (!crate) return;
    place(p, 1016.0f);
    run(w, 10);
    stepWorld(w, frame(0, kUse, kUse), kDt);
    CHECK(crate->carried());
    run(w, 10);
    CHECK(std::abs(crate->box.bottom() - (p.box.y - 2.0f)) < 1.0f);  // overhead, as Nova

    run(w, 120, frame(0, kJump, kJump));
    CHECK(height(p) > 50.0f);
    CHECK(crate->carried());
    CHECK(std::abs(crate->box.y - (p.box.bottom() + 6.0f)) < 2.0f);  // under her, on the hook
    CHECK(std::abs(crate->box.center().x - p.box.center().x) < 2.0f);

    const float x = p.box.center().x;
    stepWorld(w, frame(0, kJump | kUse, kUse), kDt);  // let go in flight
    CHECK(!crate->carried());
    run(w, 360);
    CHECK(std::abs(crate->box.bottom() - kFloor) < 1.0f);  // it fell straight down
    CHECK(std::abs(crate->box.center().x - x) < 24.0f);
}

TEST_CASE("helico: the save keeps her") {
    const outremonde::FormesSave s = outremonde::FormesSave::fromJson(Json::parse(R"({"owned":["helico","mini"],"current":"helico"})"));
    CHECK(s.owned == (formeBit(Forme::Helico) | formeBit(Forme::Mini)));
    CHECK(s.current == Forme::Helico);
    CHECK(outremonde::FormesSave::fromJson(s.toJson()) == s);
}
