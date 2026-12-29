// L'Outremonde, étape 3 (docs/OUTREMONDE.md « Les formes de Nova »): the Ombre — she slips through grates and plasma
// curtains, no creature sees her while she goes slowly (a boss always does), she picks nothing up and opens no chest,
// and the core of a light melts her back into Nova.

#include <cmath>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/EntityFactory.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/levels/ObjectTypes.h"
#include "game/outremonde/Formes.h"
#include "tests/TestFramework.h"

using namespace cosmic;
using outremonde::Forme;
using outremonde::formeBit;

namespace {
constexpr float kDt = 1.0f / 120.0f;
constexpr float kFloor = 800.0f;  // LevelData::makeEmpty's ground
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

LevelObject obj(const char* id, const char* type, Rect r) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = "terrain";
    o.rect = r;
    return o;
}

/// A grate at x 600, a plasma curtain at x 1000, a shard at x 1400, a light at (1800, 760) (radius 80).
LevelData level() {
    LevelData l = LevelData::makeEmpty("test_ombre", "Test", "sylvanox");
    l.intro.steps.clear();
    l.objects.push_back(obj("grille", "om_grille", {600, kFloor - 64, 16, 64}));
    LevelObject curtain = obj("rideau", "power_gate", {1000, kFloor - 64, 16, 64});
    curtain.props["power"] = "shield";
    l.objects.push_back(curtain);
    LevelObject shard = obj("eclat", "shard", {1400, kFloor - 24, 16, 16});
    shard.layer = "objects";
    l.objects.push_back(shard);
    LevelObject light = obj("lampe", "light", {1792, 752, 16, 16});
    light.layer = "decor";
    light.props["radius"] = 80.0f;
    l.objects.push_back(light);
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

/// The wheel as a player uses it: Form held, Down-Left, Form let go.
void wheelDownLeft(GameWorld& w) {
    stepWorld(w, frame(0, kForm, kForm), kDt);
    run(w, 6, frame(-1, kForm, 0, 0, 1));
    stepWorld(w, frame(0, 0, 0, kForm), kDt);
}

void place(Player& p, float x) {
    p.box.x = x - p.box.w * 0.5f;
    p.box.y = kFloor - p.box.h;
    p.prevBox = p.box;
    p.vel = {};
}

Player& ombre(GameWorld& w) {
    run(w, 60);
    Player& p = w.player();
    p.grantForme(Forme::Ombre);
    place(p, 300.0f);
    wheelDownLeft(w);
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
}  // namespace

TEST_CASE("ombre: playable, taken with Down-Left — never attacks, rides, Nova's size and sheet") {
    const outremonde::FormeInfo& info = outremonde::formeInfo(Forme::Ombre);
    CHECK(info.ready);
    CHECK(info.jump);
    CHECK(!info.attack);
    CHECK(info.mount);
    CHECK((outremonde::formesJouables() & formeBit(Forme::Ombre)) != 0);

    World env;
    GameWorld& w = env.make(level());
    run(w, 60);
    Player& p = w.player();
    const Vec2 nova = p.box.size();
    wheelDownLeft(w);  // not won: nothing
    CHECK(p.forme() == Forme::Nova);
    ombre(w);
    CHECK(p.forme() == Forme::Ombre);
    CHECK(std::abs(p.box.w - nova.x) < 0.01f);
    CHECK(std::abs(p.box.h - nova.y) < 0.01f);

    // Its grate is the Outremonde's own object (never in the editor), drawn from its own sheet.
    CHECK(ObjectTypes::find("om_grille") == nullptr);
    CHECK(EntityFactory::create(obj("x", "om_grille", {160, 700, 16, 64})) != nullptr);
    CHECK(env.res.animation("animations/nova_ombre.json") != nullptr);
    CHECK(env.res.json("sprites/objects/outremonde_ombre.json").has_value());
}

TEST_CASE("ombre: a grate stops Nova, the Ombre slips through; a plasma curtain hurts Nova, never her") {
    {
        World env;
        GameWorld& w = env.make(level());
        run(w, 60);
        Player& nova = w.player();
        CHECK(walk(w, nova, 500.0f) < 600.0f);  // the grate
        const int hearts = nova.health;
        CHECK(walk(w, nova, 900.0f) < 1000.0f);  // the curtain: a wall, and it hurts
        CHECK(nova.health < hearts);
    }
    World env;
    GameWorld& w = env.make(level());
    Player& p = ombre(w);
    CHECK(walk(w, p, 500.0f) > 616.0f);
    const int hearts = p.health;
    CHECK(walk(w, p, 900.0f) > 1016.0f);
    CHECK(p.health == hearts);
    CHECK(p.forme() == Forme::Ombre);
}

TEST_CASE("ombre: going slowly, no creature sees her — running, it does; a boss always does") {
    World env;
    GameWorld& w = env.make(LevelData::makeEmpty("test_ombre_vue", "Test", "sylvanox"));
    Player& p = ombre(w);
    const EnemyDefinition* d = env.content.enemy("bogue");
    CHECK(d != nullptr);
    if (!d) return;

    place(p, 400.0f);
    Enemy* e = w.spawnEnemy(*d, {480.0f, kFloor}, true);
    CHECK(e != nullptr);
    run(w, 120);
    CHECK(!e->engaged());  // still, 80 px away: unseen
    run(w, 30, frame(-1));  // off at a run (still within its 130 px): seen
    CHECK(e->engaged());

    World env2;
    GameWorld& w2 = env2.make(LevelData::makeEmpty("test_ombre_boss", "Test", "sylvanox"));
    Player& p2 = ombre(w2);
    EnemyDefinition boss = *d;
    boss.isBoss = true;
    place(p2, 400.0f);
    Enemy* b = w2.spawnEnemy(boss, {480.0f, kFloor}, true);
    CHECK(b != nullptr);
    run(w2, 120);
    CHECK(b->engaged());

    World env3;
    GameWorld& w3 = env3.make(LevelData::makeEmpty("test_ombre_nova", "Test", "sylvanox"));
    run(w3, 60);
    place(w3.player(), 400.0f);
    Enemy* n = w3.spawnEnemy(*d, {480.0f, kFloor}, true);
    run(w3, 120);
    CHECK(n->engaged());  // Nova, still: seen
}

TEST_CASE("ombre: she picks nothing up — Nova again, she does") {
    World env;
    GameWorld& w = env.make(level());
    Player& p = ombre(w);
    const int shards = w.stats().shards;
    place(p, 1408.0f);
    run(w, 60);
    CHECK(w.stats().shards == shards);
    wheelDownLeft(w);  // Down-Left again: the Ombre pointed, taken again
    CHECK(p.forme() == Forme::Ombre);
    stepWorld(w, frame(0, kForm, kForm), kDt);  // the wheel's centre: Nova
    stepWorld(w, frame(0, 0, 0, kForm), kDt);
    run(w, 30);
    CHECK(p.forme() == Forme::Nova);
    CHECK(w.stats().shards == shards + 1);
}

TEST_CASE("ombre: the core of a light melts her back into Nova; its edge does not") {
    World env;
    GameWorld& w = env.make(level());
    Player& p = ombre(w);
    place(p, 1800.0f - 60.0f);  // 60 px from the light: in its glow, not its core (40 px)
    run(w, 240);
    CHECK(p.forme() == Forme::Ombre);
    place(p, 1800.0f);
    run(w, static_cast<int>(outremonde::kOmbreMelt * 120.0f) - 10);
    CHECK(p.forme() == Forme::Ombre);
    CHECK(p.formes().melt > 0.0f);
    run(w, 20);
    CHECK(p.forme() == Forme::Nova);
    CHECK(p.formes().melt == 0.0f);
}

TEST_CASE("ombre: the save keeps her") {
    const outremonde::FormesSave s = outremonde::FormesSave::fromJson(Json::parse(R"({"owned":["ombre","mini"],"current":"ombre"})"));
    CHECK(s.owned == (formeBit(Forme::Ombre) | formeBit(Forme::Mini)));
    CHECK(s.current == Forme::Ombre);
    CHECK(outremonde::FormesSave::fromJson(s.toJson()) == s);
}
