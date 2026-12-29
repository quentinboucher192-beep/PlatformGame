// La Mer de nuages (simulation 47): the black hole under a room without ground (game/gameplay/entities/BlackHole.h,
// docs/OUTREMONDE.md « Le trou noir »). A small room of its own here (nothing of data/): a camera zone, two clouds,
// the band at its bottom.

#include <cmath>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/BlackHole.h"
#include "game/levels/ObjectTypes.h"
#include "game/online/LevelFingerprint.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
constexpr float kDt = 1.0f / 120.0f;
constexpr float kBand = 768.0f;  // the top of the band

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

/// The room: no ground at all; a cloud A (where she starts), a cloud B further on, the black hole under them.
LevelData room(Json hole = Json::object(), std::vector<LevelObject> more = {}) {
    LevelData l = LevelData::makeEmpty("test_black_hole", "Test", "sylvanox");
    l.intro.steps.clear();
    std::erase_if(l.objects, [](const LevelObject& o) { return o.type == "solid"; });
    for (auto& o : l.objects)
        if (o.type == "player_start") o.rect = {140, 478, 10, 22};
    l.objects.push_back(obj("zone", "camera_zone", {0, 0, 1200, 800}, {{"mode", "clamp"}}));
    l.objects.push_back(obj("a", "solid", {100, 500, 96, 16}, {{"material", "cloud_bank"}}));
    l.objects.push_back(obj("b", "solid", {500, 600, 64, 16}, {{"material", "cloud_bank"}}));
    l.objects.push_back(obj("hole", "black_hole", {0, kBand, 1200, 32}, std::move(hole)));
    for (auto& o : more) l.objects.push_back(std::move(o));
    return l;
}

PlayerInput input(std::initializer_list<Action> held, std::initializer_list<Action> pressed = {}) {
    PlayerInput in;
    for (Action a : held) {
        in.held[static_cast<int>(a)] = true;
        if (a == Action::MoveRight) in.move.x = 1;
        if (a == Action::MoveLeft) in.move.x = -1;
    }
    for (Action a : pressed) in.pressed[static_cast<int>(a)] = true;
    return in;
}

void run(GameWorld& w, int frames, PlayerInput in = {}) {
    for (int i = 0; i < frames; ++i) w.fixedUpdate(in, kDt);
}

BlackHoleEntity& hole(GameWorld& w) { return *dynamic_cast<BlackHoleEntity*>(w.entity("hole")); }

/// Steps until the band has taken her (at most `frames`); the steps it took.
int fallIn(GameWorld& w, int frames = 240) {
    for (int i = 0; i < frames; ++i) {
        if (hole(w).swallowing(0)) return i;
        w.fixedUpdate(PlayerInput{}, kDt);
    }
    return -1;
}
}  // namespace

TEST_CASE("black hole: a type of the game and of both editors, its settings « pull » and « damage »; not a liquid") {
    const ObjectTypeInfo* t = ObjectTypes::find("black_hole");
    CHECK(t != nullptr);
    if (!t) return;
    CHECK(t->name == "Trou noir");
    CHECK(t->prop("pull") && t->prop("pull")->def.get<float>() == 4.0f);
    CHECK(t->prop("damage") && t->prop("damage")->def.get<int>() == 1);
    bool inPalette = false;
    for (const PaletteEntry& e : ObjectTypes::palette()) inPalette = inPalette || (e.type == "black_hole" && e.label == "Trou noir");
    CHECK(inPalette);
    World env;
    GameWorld& w = env.make(room());
    CHECK(dynamic_cast<BlackHoleEntity*>(w.entity("hole")) != nullptr);
    CHECK(hole(w).room().w == 1200.0f && hole(w).room().h == 800.0f);  // its room: the camera zone over it
    CHECK(kSimulationVersion >= 47);
}

TEST_CASE("black hole: it swallows Nova (her inputs ignored), a heart is lost, she comes back on the cloud she stood on") {
    World env;
    GameWorld& w = env.make(room());
    run(w, 90);
    Player& p = w.player();
    CHECK(p.grounded());
    const int hearts = p.health;
    const Vec2 stood = p.feet();
    CHECK(std::fabs(stood.y - 500.0f) < 1.0f);
    // Off the cloud, down into the hole.
    p.teleportTo({300, 600});
    const int took = fallIn(w);
    CHECK(took >= 0);
    const Vec2 at = p.feet();
    CHECK(p.inPipe());           // held: no control, no physics
    CHECK(p.invulnerable());
    run(w, 30, input({Action::MoveRight}, {Action::Jump}));  // her inputs do nothing meanwhile
    CHECK(p.feet().x <= at.x + 1.0f);
    CHECK(p.feet().y > at.y);  // drawn down toward its heart
    CHECK(p.health == hearts);  // not yet
    run(w, static_cast<int>(BlackHoleEntity::kSwallow / kDt));
    CHECK(p.health == hearts - 1);
    CHECK(p.alive());
    CHECK(std::fabs(p.feet().x - stood.x) < 1.0f && std::fabs(p.feet().y - stood.y) < 1.0f);  // back on cloud A
    CHECK(p.invulnerable());
    run(w, 200);
    CHECK(p.grounded() && std::fabs(p.feet().y - 500.0f) < 1.0f);  // and she stays there
}

TEST_CASE("black hole: the last safe ground, the way in when there is none, « damage » hearts, the last one kills") {
    {
        World env;
        GameWorld& w = env.make(room({{"damage", 2}}));
        run(w, 90);
        Player& p = w.player();
        p.teleportTo({532, 600});  // onto cloud B: the last ground she stands on
        run(w, 60);
        CHECK(p.grounded());
        const int hearts = p.health;
        p.teleportTo({800, 650});
        CHECK(fallIn(w) >= 0);
        run(w, static_cast<int>(BlackHoleEntity::kSwallow / kDt) + 2);
        CHECK(p.health == hearts - 2);
        CHECK(std::fabs(p.feet().x - 532.0f) < 1.0f && std::fabs(p.feet().y - 600.0f) < 1.0f);
    }
    {
        // She came into the room in the air and never stood anywhere: back where she came in.
        World env;
        GameWorld& w = env.make(room());
        Player& p = w.player();
        p.teleportTo({1500, 300});  // out of the room (no ground there either: she falls)
        run(w, 2);
        p.teleportTo({900, 300});  // in, through its side
        run(w, 1);
        const Vec2 entry{900, 300};
        CHECK(fallIn(w) >= 0);
        run(w, static_cast<int>(BlackHoleEntity::kSwallow / kDt) + 2);
        CHECK(p.alive());
        CHECK(std::fabs(p.feet().x - entry.x) < 2.0f && std::fabs(p.feet().y - entry.y) < 4.0f);
    }
    {
        World env;
        GameWorld& w = env.make(room());
        run(w, 90);
        Player& p = w.player();
        p.health = 1;
        p.teleportTo({300, 650});
        CHECK(fallIn(w) >= 0);
        run(w, static_cast<int>(BlackHoleEntity::kSwallow / kDt) + 2);
        CHECK(p.dead());  // the usual death
    }
}

TEST_CASE("black hole: its draft pulls her down, gently enough for a jump to take her out of it") {
    // The same fall, with and without the draft.
    auto drop = [](float pull) {
        World env;
        GameWorld& w = env.make(room({{"pull", pull}}));
        run(w, 30);
        w.player().teleportTo({300, kBand - 300.0f});  // in the air first (her ground left behind)
        run(w, 1);
        w.player().teleportTo({300, kBand - 34.0f});
        w.player().vel = {0.0f, -150.0f};  // rising, as after a jump
        run(w, 8);
        return w.player().vel.y;
    };
    const float with = drop(4.0f), without = drop(0.0f);
    CHECK(with > without + 4.0f);
    CHECK(with < without + 30.0f);  // gently
    // In the draft, the double jump lifts her out of it (above its top), and she can reach a cloud.
    World env;
    GameWorld& w = env.make(room());
    run(w, 30);
    Player& p = w.player();
    p.teleportTo({300, kBand - 40.0f});
    p.vel = {};
    float top = p.feet().y;
    w.fixedUpdate(input({Action::Jump}, {Action::Jump}), kDt);
    for (int i = 0; i < 40; ++i) {
        w.fixedUpdate(input({Action::Jump}), kDt);
        top = std::min(top, p.feet().y);
    }
    CHECK(top < kBand - hole(w).pullHeight());
    CHECK(!hole(w).swallowing(0));
}

TEST_CASE("black hole: a creature that falls into it is gone, with nothing left behind") {
    World env;
    GameWorld& w = env.make(room({}, {obj("foe", "enemy", {700, 700, 14, 10}, {{"enemy", "glowmite"}})}));
    run(w, 1);
    const size_t entities = w.entities().size();
    int alive = 0;
    for (const auto& e : w.enemies()) alive += e->alive() ? 1 : 0;
    CHECK(alive == 1);
    run(w, 240);
    alive = 0;
    for (const auto& e : w.enemies()) alive += e->alive() ? 1 : 0;
    CHECK(alive == 0);
    CHECK(w.entities().size() == entities);  // no loot
    CHECK(w.player().health == w.player().maxHealth());  // nothing of it reached her
}

TEST_CASE("black hole: in a team, each player for herself") {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    content.reload();
    res.init(nullptr, &audio);
    WorldServices s{res, audio, content, nullptr, 0.0f, 1.0f};
    GameWorld w(s, WorldMode::Play);
    w.setTeamSize(2);
    w.setKeysPerSlot(true);
    w.load(room());
    InputFrame idle[2];
    auto run2 = [&](int n) {
        for (int i = 0; i < n; ++i) stepTeam(w, idle, 2, kSimDt);
    };
    run2(30);
    w.playerAt(0).teleportTo({140, 500});
    w.playerAt(1).teleportTo({532, 600});
    run2(90);
    CHECK(w.playerAt(0).grounded() && w.playerAt(1).grounded());
    const int h0 = w.playerAt(0).health, h1 = w.playerAt(1).health;
    w.playerAt(0).teleportTo({300, 650});  // the first one falls
    int took = -1;
    for (int i = 0; i < 240 && took < 0; ++i) {
        if (hole(w).swallowing(0)) took = i;
        else run2(1);
    }
    CHECK(took >= 0);
    CHECK(!hole(w).swallowing(1));
    run2(static_cast<int>(BlackHoleEntity::kSwallow / kSimDt) + 2);
    CHECK(w.playerAt(0).health == h0 - 1);
    CHECK(std::fabs(w.playerAt(0).feet().x - 140.0f) < 1.0f && std::fabs(w.playerAt(0).feet().y - 500.0f) < 1.0f);
    CHECK(w.playerAt(1).health == h1);  // the other one: nothing
    CHECK(std::fabs(w.playerAt(1).feet().x - 532.0f) < 1.0f && w.playerAt(1).grounded());
}
