// L'Outremonde, étape 3 (docs/OUTREMONDE.md « Les formes de Nova »): the Géante — twice Nova's size, slow, a short
// jump and no second one; her weight breaks the cracked walls she walks into and the cracked floors she stands on,
// and crushes the small creatures (never a boss, never a tall one); she rides nothing, and takes her size only where
// it fits.

#include <cmath>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/Mechanics5.h"
#include "game/outremonde/Formes.h"
#include "tests/TestFramework.h"

using namespace cosmic;
using outremonde::Forme;
using outremonde::formeBit;
using outremonde::FormesSave;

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

LevelObject obj(const char* id, const char* type, Rect r) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = type == std::string("solid") ? "terrain" : "gameplay";
    o.rect = r;
    return o;
}

LevelData level(std::vector<LevelObject> objs = {}) {
    LevelData l = LevelData::makeEmpty("test_geante", "Test", "sylvanox");
    l.intro.steps.clear();
    for (auto& o : objs) l.objects.push_back(std::move(o));
    return l;
}

InputFrame frame(int mx = 0, uint32_t held = 0, uint32_t pressed = 0, uint32_t released = 0) {
    InputFrame f;
    f.moveX = static_cast<int8_t>(mx * 127);
    f.held = held;
    f.pressed = pressed;
    f.released = released;
    if (mx > 0) f.held |= 1u << static_cast<int>(Action::MoveRight);
    if (mx < 0) f.held |= 1u << static_cast<int>(Action::MoveLeft);
    return f;
}

void run(GameWorld& w, int frames, const InputFrame& f = {}) {
    for (int i = 0; i < frames; ++i) stepWorld(w, f, kDt);
}

/// The wheel as a player uses it: Form held, Left, Form let go.
void wheelLeft(GameWorld& w) {
    stepWorld(w, frame(0, kForm, kForm), kDt);
    run(w, 6, frame(-1, kForm));
    stepWorld(w, frame(0, 0, 0, kForm), kDt);
}

Player& geante(GameWorld& w) {
    run(w, 60);
    Player& p = w.player();
    p.grantForme(Forme::Geante);
    wheelLeft(w);
    run(w, 60);
    return p;
}

void place(Player& p, float x, float feet = kFloor) {
    p.box.x = x - p.box.w * 0.5f;
    p.box.y = feet - p.box.h;
    p.prevBox = p.box;
    p.vel = {};
}

/// The highest her feet go after one press of Jump (and a second one at the top), from the floor.
float jumpReach(GameWorld& w, Player& p) {
    place(p, 400.0f);
    run(w, 30);
    float top = p.box.bottom();
    stepWorld(w, frame(0, kJump, kJump), kDt);
    for (int i = 0; i < 90; ++i) {
        stepWorld(w, frame(0, kJump, i == 40 ? kJump : 0u), kDt);  // pressed again near the top: a second jump if she has one
        top = std::min(top, p.box.bottom());
    }
    run(w, 120);
    return kFloor - top;
}
}  // namespace

TEST_CASE("geante: playable, taken with Left — twice Nova's size, slower, a short jump and no second one, rides nothing") {
    const outremonde::FormeInfo& info = outremonde::formeInfo(Forme::Geante);
    CHECK(info.ready);
    CHECK(info.jump);
    CHECK(info.attack);
    CHECK(!info.mount);
    CHECK(info.hurtFactor == 1);
    CHECK((outremonde::formesJouables() & formeBit(Forme::Geante)) != 0);

    World env;
    GameWorld& w = env.make(level());
    run(w, 60);
    Player& p = w.player();
    const Vec2 novaSize = p.box.size();
    const float novaTop = p.config().maxRunSpeed;
    const float novaJump = jumpReach(w, p);
    // Not won: Left on the wheel gives nothing.
    wheelLeft(w);
    CHECK(p.forme() == Forme::Nova);

    geante(w);
    CHECK(p.forme() == Forme::Geante);
    CHECK(std::abs(p.box.w - novaSize.x * 2.0f) < 0.01f);
    CHECK(std::abs(p.box.h - novaSize.y * 2.0f) < 0.01f);
    CHECK(std::abs(p.box.bottom() - kFloor) < 0.5f);
    CHECK(p.config().maxRunSpeed < novaTop * 0.7f);
    place(p, 200.0f);
    run(w, 240, frame(1));
    CHECK(p.vel.x > 0.0f);
    CHECK(p.vel.x <= p.config().maxRunSpeed + 0.01f);
    // Her jump: about kGeanteJump, Nova's double jump far above it.
    const float reach = jumpReach(w, p);
    CHECK(reach > outremonde::kGeanteJump - 4.0f);
    CHECK(reach < outremonde::kGeanteJump + 4.0f);
    CHECK(novaJump > reach * 1.5f);
    // A creature to ride: she cannot.
    const EnemyDefinition* d = env.content.enemy("drake_coureur");
    CHECK(d != nullptr);
    CHECK(d->mount.has_value());
    // A tamed creature waiting at her feet: the gesture « monter » gives nothing, it stays where it waits.
    ParkedMount m;
    m.def = std::make_shared<const EnemyDefinition>(*d);
    m.hp = d->mount->hp;
    m.stamina = d->mount->stamina;
    m.feet = p.feet();
    w.parkedMounts().push_back(m);
    constexpr uint32_t kUse = 1u << static_cast<int>(Action::Interact);
    stepWorld(w, frame(0, kUse, kUse), kDt);
    run(w, 10);
    CHECK(!p.mounted());
    CHECK(w.parkedMounts().size() == 1);
}

TEST_CASE("geante: her weight breaks the cracked wall she walks into and the cracked floor she stands on; Nova breaks neither") {
    World env;
    GameWorld& w = env.make(level({obj("mur", "cracked_wall", {300, 704, 32, 96}), obj("sol", "cracked_wall", {600, 784, 64, 16})}));
    run(w, 60);
    Player& p = w.player();
    auto wall = [&](const char* id) { return dynamic_cast<CrackedWallEntity*>(w.entity(id)); };
    CHECK(wall("mur") != nullptr);
    CHECK(wall("sol") != nullptr);
    // Nova pushes the wall and stands on the floor: both hold.
    place(p, 250.0f);
    run(w, 120, frame(1));
    CHECK(!wall("mur")->broken());
    CHECK(p.box.right() <= 300.5f);
    place(p, 632.0f, 784.0f);
    run(w, 120);
    CHECK(!wall("sol")->broken());
    CHECK(std::abs(p.box.bottom() - 784.0f) < 0.5f);

    place(p, 150.0f);  // her change away from both
    run(w, 30);
    geante(w);
    CHECK(!wall("mur")->broken());
    CHECK(!wall("sol")->broken());
    CHECK(p.forme() == Forme::Geante);
    place(p, 250.0f);
    run(w, 120, frame(1));
    CHECK(wall("mur")->broken());
    CHECK(p.box.right() > 300.5f);  // through where it stood
    place(p, 632.0f, 784.0f);
    run(w, 2);
    CHECK(wall("sol")->broken());
    run(w, 60);
    CHECK(std::abs(p.box.bottom() - kFloor) < 0.5f);  // down onto the ground under it
}

TEST_CASE("geante: she crushes a small creature, unhurt; a tall one and a small boss hurt her as they hurt Nova") {
    World env;
    GameWorld& w = env.make(level());
    Player& p = geante(w);
    CHECK(p.forme() == Forme::Geante);
    const EnemyDefinition* small = env.content.enemy("bogue");
    const EnemyDefinition* tall = env.content.enemy("baliveau");
    CHECK(small != nullptr);
    CHECK(tall != nullptr);
    CHECK(small->contactDamage > 0.0f);
    CHECK(tall->contactDamage > 0.0f);

    place(p, 200.0f);
    const int hearts = p.health;
    Enemy* e = w.spawnEnemy(*small, {240.0f, kFloor}, true);
    CHECK(e != nullptr);
    CHECK(e->box.h <= p.box.h * outremonde::kGeanteCrush);
    run(w, 90, frame(1));
    CHECK(!e->alive());
    CHECK(p.health == hearts);

    // A small boss: not crushed, it hurts her.
    EnemyDefinition boss = *small;
    boss.isBoss = true;
    place(p, 600.0f);
    run(w, 200);
    const int before = p.health;
    Enemy* b = w.spawnEnemy(boss, {630.0f, kFloor}, true);
    CHECK(b != nullptr);
    run(w, 90, frame(1));
    CHECK(b->alive());
    CHECK(p.health < before);

    // A tall creature: the same.
    run(w, 300);
    place(p, 1600.0f);
    run(w, 200);
    const int before2 = p.health;
    Enemy* t = w.spawnEnemy(*tall, {1630.0f, kFloor}, true);
    CHECK(t != nullptr);
    CHECK(t->box.h > p.box.h * outremonde::kGeanteCrush);
    run(w, 90, frame(1));
    CHECK(t->alive());
    CHECK(p.health < before2);
}

TEST_CASE("geante: the save keeps her; under a ceiling lower than her she is refused, and Nova stays Nova") {
    const FormesSave s = FormesSave::fromJson(Json::parse(R"({"owned":["geante","mini"],"current":"geante"})"));
    CHECK(s.owned == (formeBit(Forme::Geante) | formeBit(Forme::Mini)));
    CHECK(s.current == Forme::Geante);
    CHECK(FormesSave::fromJson(s.toJson()) == s);

    // A tunnel two tiles high (32 px): Nova walks in it, the Géante (44 px) does not fit.
    World env;
    GameWorld& w = env.make(level({obj("plafond", "solid", {0, 0, 2000, 768})}));
    run(w, 60);
    Player& p = w.player();
    p.grantForme(Forme::Geante);
    place(p, 300.0f);
    run(w, 30);
    wheelLeft(w);
    run(w, 60);
    CHECK(p.forme() == Forme::Nova);
    CHECK(std::abs(p.box.bottom() - kFloor) < 0.5f);
}
