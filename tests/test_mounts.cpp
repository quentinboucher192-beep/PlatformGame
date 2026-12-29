// 2.155 (simulation 24), « Domptable » (docs/ENEMY_FORMAT.md § 2.18, game/player/PlayerMount.cpp): a weakened creature
// with a `mount` block is tamed with Interact and ridden. End to end on test creatures written as JSON (the game's own
// glowmite sheet): the block read and written back, checked by the format's rules; tamed only weak enough (counted as
// beaten, gone from the level); its health takes the blows first, at 0 it runs away and she is thrown up; off it and
// on it again, as it was left; a flyer flies on its endurance and gets it back on the ground; its attacks cost
// endurance and hit; a replay of the rules of 23 never tames; the same run twice gives the same digests. 2.168
// (simulation 26): each kind moves its own way (gallop, wing beats and glide, the hold on a wall, the swim), and each
// mount crosses the shortcut room of its Drakonys level as shipped.

#include <algorithm>
#include <cmath>
#include <iostream>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/core/FileUtil.h"
#include "engine/core/Json.h"
#include "engine/input/InputManager.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyPackage.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/levels/LevelData.h"
#include "game/player/MountFeel.h"
#include "game/player/Player.h"
#include "game/powers/PowerKeys.h"
#include "tests/TestFramework.h"

using namespace cosmic;

#define REQUIRE(cond)        \
    do {                     \
        CHECK(cond);         \
        if (!(cond)) return; \
    } while (0)

namespace {

constexpr float kDt = 1.0f / 120.0f;

Json creature(const std::string& id, const Json& mount, const Json& extra = Json::object()) {
    Json j = {{"format", "cosmic.enemy"},
              {"id", id},
              {"name", "Monture de test"},
              {"family", "ground"},
              {"animation", "animations/glowmite.json"},
              {"size", Json::array({14, 10})},
              {"hp", 4},
              {"contactDamage", 0},
              {"speed", 0},
              {"movement", "idle"},
              {"reaction", "none"},
              {"detectionRange", 140},
              {"needsLineOfSight", false},
              {"attacks", Json::array()},
              {"rewards", {{"score", 100}, {"drops", Json::array()}}},
              {"mount", mount}};
    for (auto& [k, v] : extra.items()) j[k] = v;
    return j;
}

Json runner() {
    return {{"kind", "runner"}, {"tameRatio", 0.5}, {"hp", 3}, {"stamina", 50},
            {"attacks", Json::array({{{"name", "Morsure"}, {"kind", "bite"}, {"damage", 2}, {"stamina", 20}, {"range", 30}}})}};
}

ContentDatabase& content() {
    static ContentDatabase* c = nullptr;
    if (c) return *c;
    c = new ContentDatabase();
    c->reload();
    return *c;
}

/// A closed room (floor y 800, ceiling y 600, walls at x 300 and 1100), Nova at `playerAt`.
struct Room {
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    explicit Room(Vec2 playerAt = {400, 800}, int rules = kSimulationVersion, const std::vector<Rect>& blocks = {}) {
        res.init(nullptr, &audio);
        LevelData l = LevelData::makeEmpty("test_mount", "Test", "sylvanox");
        l.intro.steps.clear();
        for (auto& o : l.objects)
            if (o.type == "solid") o.rect = {0, 800, 2400, 160};
        auto solid = [&](const char* id, Rect r) {
            LevelObject o;
            o.id = id;
            o.type = "solid";
            o.layer = "terrain";
            o.rect = r;
            l.objects.push_back(o);
        };
        solid("ceiling", {0, 400, 2400, 32});
        solid("wall_l", {268, 432, 32, 368});
        solid("wall_r", {1100, 432, 32, 368});
        for (size_t i = 0; i < blocks.size(); ++i) solid(("block_" + std::to_string(i)).c_str(), blocks[i]);
        WorldServices s{res, audio, content(), nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Arena);
        w->setSimulationVersion(rules);
        w->seedGameplay(5);
        w->load(l);
        w->silent = true;
        w->player().spawn(*w, playerAt, false, false);
        steps(10);
    }
    void step(const PlayerInput& in = {}) { w->fixedUpdate(in, kDt); }
    void steps(int n, const PlayerInput& in = {}) {
        for (int i = 0; i < n; ++i) step(in);
    }
    void press(Action a) {
        PlayerInput in;
        in.pressed[static_cast<int>(a)] = in.held[static_cast<int>(a)] = true;
        step(in);
    }
    Player& p() { return w->player(); }
    Enemy* spawn(const Json& def, Vec2 feet, const std::string& object = {}) {
        Enemy* e = w->spawnEnemy(EnemyDefinition::fromJson(def), feet, true, object);
        step();
        return e;
    }
    void wound(Enemy* e, float amount) {
        DamageInfo d;
        d.amount = amount;
        d.type = DamageType::Melee;
        d.source = e->center();
        d.knockback = 0.0f;
        d.fromPlayer = true;
        e->takeDamage(*w, d);
        steps(30);
    }
    bool blow(float amount) {
        DamageInfo d;
        d.amount = amount;
        d.type = DamageType::Contact;
        d.source = p().center() + Vec2{20, 0};
        return w->damagePlayer(d);
    }
};

}  // namespace

TEST_CASE("Mounts (2.155): the block read, written back the same, checked by the format; absent, nothing written") {
    const Json j = creature("t_mount_json", {{"kind", "flyer"}, {"tameRatio", 0.3}, {"hp", 9}, {"speed", 1.6}, {"effortCost", 25},
                                             {"attacks", Json::array({{{"name", "Souffle"}, {"kind", "breath"}, {"count", 3}, {"spread", 15}},
                                                                      {{"name", "Charge"}, {"kind", "charge"}, {"range", 90}}})}});
    EnemyCheck check;
    checkEnemyDefinition(EnemyRefs::ofGame(content()), j.dump(2), check);
    if (!check.ok()) std::cout << "       " << check.summary(10) << "\n";
    CHECK(check.ok());
    const EnemyDefinition d = EnemyDefinition::fromJson(j);
    REQUIRE(d.mount.has_value());
    CHECK(d.mount->kind == MountKind::Flyer && d.mount->hp == 9.0f && d.mount->attacks.size() == 2);
    CHECK(d.mount->attacks[0].kind == "breath" && d.mount->attacks[0].count == 3 && d.mount->attacks[1].range == 90.0f);
    const Json back = d.toJson();
    CHECK(EnemyDefinition::fromJson(back).toJson() == back);
    // out of its ranges: refused by the format, kept within them when read
    Json bad = j;
    bad["mount"]["hp"] = 0;
    bad["mount"]["kind"] = "dragon";
    EnemyCheck refused;
    checkEnemyDefinition(EnemyRefs::ofGame(content()), bad.dump(2), refused);
    CHECK(!refused.ok());
    CHECK(EnemyDefinition::fromJson(bad).mount->hp == 1.0f);
    // a definition without one writes no block (its bytes and the fingerprints of its levels unchanged)
    Json plain = j;
    plain.erase("mount");
    CHECK(!EnemyDefinition::fromJson(plain).toJson().contains("mount"));
}

TEST_CASE("Mounts (2.155): tamed only weak enough, counted as beaten, gone from the level; she rides it") {
    Room r;
    Enemy* e = r.spawn(creature("t_mount_run", runner()), {420, 800}, "mount1");  // a level's (2.180: only those count)
    REQUIRE(e);
    r.press(Action::Interact);  // at full health: not yet
    CHECK(!r.p().mounted());
    CHECK(e->alive());
    r.wound(e, 2.0f);  // half its health: tameable
    CHECK(e->tameable());
    CHECK(r.p().findMountTarget(*r.w).enemy == e);
    r.press(Action::Interact);
    REQUIRE(r.p().mounted());
    r.step();
    int alive = 0;
    for (const auto& x : r.w->enemies()) alive += x->alive() ? 1 : 0;
    CHECK(alive == 0);
    CHECK(r.w->stats().kills == 1 && r.w->stats().tamed == 1);
    CHECK(r.w->stats().tamedSpecies.count("t_mount_run") == 1 && r.w->stats().dismounts == 0);  // 2.167: achievements
    const Mount* m = r.p().mount();
    CHECK(m->hp == 3.0f && m->stamina == 50.0f);
    const Vec2 size = r.p().box.size();
    CHECK(size.x == r.p().mountedSize(*m->def, true).x && size.y == r.p().mountedSize(*m->def, true).y);
    // faster on it: its trot, then its gallop (2.168)
    PlayerInput right;
    right.move.x = 1.0f;
    r.steps(120, right);
    CHECK(r.p().vel.x > r.p().config().maxRunSpeed * 1.2f);
}

TEST_CASE("Mounts (2.155): its health takes the blows first; at 0 it runs away and she is thrown up, unhurt") {
    Room r;
    Enemy* e = r.spawn(creature("t_mount_hp", runner()), {420, 800});
    r.wound(e, 2.0f);
    r.press(Action::Interact);
    REQUIRE(r.p().mounted());
    r.steps(240);  // the invulnerability of her spawn over
    const int hearts = r.p().health;
    CHECK(r.blow(2.0f));
    CHECK(r.p().mounted() && r.p().mount()->hp == 1.0f && r.p().health == hearts);
    r.steps(240);  // its invulnerability over
    CHECK(r.blow(2.0f));
    CHECK(!r.p().mounted());
    CHECK(r.w->stats().dismounts == 1);  // 2.167: lost, no longer « without getting off »
    CHECK(r.p().health == hearts);
    CHECK(r.p().invulnerable());
    CHECK(r.p().box.size().y == r.p().config().size.y);
}

TEST_CASE("Mounts (2.155): off it, it waits as it was left; Interact rides it again") {
    Room r;
    Enemy* e = r.spawn(creature("t_mount_park", runner()), {420, 800});
    r.wound(e, 2.0f);
    r.press(Action::Interact);
    REQUIRE(r.p().mounted());
    r.steps(240);
    CHECK(r.blow(1.0f));
    r.steps(240);
    r.press(Action::Interact);  // off
    CHECK(!r.p().mounted());
    CHECK(r.w->stats().dismounts == 1);
    REQUIRE(r.w->parkedMounts().size() == 1);
    CHECK(r.w->parkedMounts()[0].hp == 2.0f);
    r.steps(120);  // she lands beside it
    CHECK(r.p().findMountTarget(*r.w).parked == 0);
    r.press(Action::Interact);  // on again
    REQUIRE(r.p().mounted());
    CHECK(r.p().mount()->hp == 2.0f && r.w->parkedMounts().empty());
}

TEST_CASE("Mounts (2.157): a replay of the rules of 25 keeps its flyer: steered on its endurance, glides without it") {
    Room r({400, 800}, 25);
    Json fly = runner();
    fly["kind"] = "flyer";
    fly["stamina"] = 40;
    fly["effortCost"] = 20;  // two seconds of flight
    fly["effortSpeed"] = 140;
    Enemy* e = r.spawn(creature("t_mount_fly", fly), {420, 800});
    r.wound(e, 2.0f);
    r.press(Action::Interact);
    REQUIRE(r.p().mounted());
    r.steps(30);
    const float ground = r.p().feet().y;
    PlayerInput jump;
    jump.pressed[static_cast<int>(Action::Jump)] = jump.held[static_cast<int>(Action::Jump)] = true;
    r.step(jump);
    jump.pressed[static_cast<int>(Action::Jump)] = false;
    r.steps(60, jump);  // Jump held alone: it holds the height of its jump
    const float hover = r.p().feet().y;
    CHECK(hover < ground - 40.0f);
    r.steps(20, jump);
    CHECK(std::abs(r.p().feet().y - hover) < 2.0f);
    PlayerInput up = jump;  // Up: it climbs, never faster than its flight
    up.move.y = -1.0f;
    r.steps(60, up);
    CHECK(r.p().feet().y < hover - 40.0f);
    CHECK(r.p().vel.y >= -141.0f);
    CHECK(r.p().mount()->stamina < 40.0f);
    CHECK(r.w->stats().mountFlight > 1.0f);  // 2.167: the seconds in the air on it (achievements)
    r.steps(30);  // let go: its wings slow its fall
    CHECK(r.p().vel.y > 0.0f && r.p().vel.y <= 151.0f);
    PlayerInput again = jump;  // pressed again: it catches itself at once and holds its height
    again.pressed[static_cast<int>(Action::Jump)] = true;
    r.step(again);
    r.steps(14, jump);
    CHECK(std::abs(r.p().vel.y) < 1.0f);
    const float caught = r.p().feet().y;
    r.steps(20, jump);
    CHECK(std::abs(r.p().feet().y - caught) < 1.0f);
    r.steps(150, up);  // its endurance spent: Jump held, it glides down
    CHECK(r.p().mount()->stamina == 0.0f);
    CHECK(r.p().vel.y > 0.0f && r.p().vel.y <= 61.0f);
    r.steps(600);  // landed, at rest
    CHECK(r.p().grounded());
    CHECK(r.p().mount()->stamina == 40.0f);
}

TEST_CASE("Mounts (2.155): a replay of the rules of 24 keeps its flyer: held Jump only climbs") {
    Room r({400, 800}, 24);
    Json fly = runner();
    fly["kind"] = "flyer";
    fly["stamina"] = 40;
    fly["effortCost"] = 40;
    Enemy* e = r.spawn(creature("t_mount_fly24", fly), {420, 800});
    r.wound(e, 2.0f);
    r.press(Action::Interact);
    REQUIRE(r.p().mounted());
    r.steps(30);
    const float ground = r.p().feet().y;
    PlayerInput jump;
    jump.pressed[static_cast<int>(Action::Jump)] = jump.held[static_cast<int>(Action::Jump)] = true;
    r.step(jump);
    jump.pressed[static_cast<int>(Action::Jump)] = false;
    r.steps(100, jump);
    CHECK(r.p().feet().y < ground - 120.0f);
}

TEST_CASE("Mounts (2.155): its attacks cost endurance and hit what is in front; without enough, nothing") {
    Room r;
    Json noRegen = runner();
    noRegen["staminaRegen"] = 0;
    Enemy* e = r.spawn(creature("t_mount_bite", noRegen), {420, 800});
    r.wound(e, 2.0f);
    r.press(Action::Interact);
    REQUIRE(r.p().mounted());
    PlayerInput right;  // turned to the right (the creature faced left)
    right.move.x = 1.0f;
    r.steps(2, right);
    r.steps(60);
    // It does not budge under the bites (knockback would carry it out of reach).
    Enemy* target = r.spawn(creature("t_mount_target", runner(), {{"hp", 10}, {"knockbackResist", 1}}), {r.p().feet().x + 24, 800});
    REQUIRE(target);
    r.press(Action::Attack);
    CHECK(target->hp() == 8.0f);
    CHECK(r.p().mount()->stamina == 30.0f);
    r.steps(70);
    r.press(Action::Attack);
    r.steps(70);
    r.press(Action::Attack);  // 10 left: not enough for 20
    CHECK(target->hp() == 6.0f);
    CHECK(r.p().mount()->stamina == 10.0f);
}

TEST_CASE("Mounts (2.157): riding without powers, each attack has a key and a button, free, gone once off it") {
    Room r;
    Json three = runner();
    Json bite = three["attacks"][0];
    three["attacks"] = Json::array({bite, bite, bite});
    Enemy* e = r.spawn(creature("t_mount_keys", three), {420, 800});
    r.wound(e, 2.0f);
    InputManager in;
    in.setBindings(InputBindings::defaults());
    const PowerKeyMap none;
    applyPowerSlotKeys(in, r.p(), none);
    CHECK(in.bindings().keys[static_cast<size_t>(Action::PowerSlot1)][0] == SDL_SCANCODE_UNKNOWN);  // no power, not riding
    r.press(Action::Interact);
    REQUIRE(r.p().mounted());
    applyPowerSlotKeys(in, r.p(), none);
    const SDL_Scancode k1 = in.bindings().keys[static_cast<size_t>(Action::PowerSlot1)][0];
    const SDL_Scancode k2 = in.bindings().keys[static_cast<size_t>(Action::PowerSlot2)][0];
    CHECK(k1 != SDL_SCANCODE_UNKNOWN);
    CHECK(k2 != SDL_SCANCODE_UNKNOWN);
    CHECK(k1 != k2);
    CHECK(baseCommandOfKey(in.bindings(), k1).empty());
    CHECK(baseCommandOfKey(in.bindings(), k2).empty());
    CHECK(in.bindings().pad[static_cast<size_t>(Action::PowerSlot2)][0].kind != PadBinding::Kind::None);
    CHECK(in.bindings().keys[static_cast<size_t>(Action::PowerSlot3)][0] == SDL_SCANCODE_UNKNOWN);  // no fourth attack
    r.p().dismount(*r.w);
    REQUIRE(!r.p().mounted());
    applyPowerSlotKeys(in, r.p(), none);
    CHECK(in.bindings().keys[static_cast<size_t>(Action::PowerSlot2)][0] == SDL_SCANCODE_UNKNOWN);
}

TEST_CASE("Mounts (2.155): a replay of the rules of 23 never tames; the same run twice gives the same digests") {
    {
        Room r({400, 800}, 23);
        Enemy* e = r.spawn(creature("t_mount_old", runner()), {420, 800});
        r.wound(e, 2.0f);
        r.press(Action::Interact);
        CHECK(!r.p().mounted());
        CHECK(e->alive());
    }
    auto run = [] {
        Room r;
        std::vector<uint64_t> digests;
        Enemy* e = r.spawn(creature("t_mount_det", runner()), {420, 800});
        r.wound(e, 2.0f);
        r.press(Action::Interact);
        PlayerInput right;
        right.move.x = 1.0f;
        for (int i = 0; i < 90; ++i) {
            r.step(right);
            digests.push_back(simulationStateHash(*r.w));
        }
        r.press(Action::Attack);
        r.press(Action::Interact);
        for (int i = 0; i < 60; ++i) {
            r.step();
            digests.push_back(simulationStateHash(*r.w));
        }
        return digests;
    };
    CHECK(run() == run());
}

namespace {

PlayerInput held(float x, float y, bool jump = false, bool pressed = false) {
    PlayerInput in;
    in.move = {x, y};
    in.held[static_cast<int>(Action::Jump)] = jump;
    in.pressed[static_cast<int>(Action::Jump)] = pressed;
    return in;
}

/// Feet height of the top of a jump from rest (px above the floor), Jump held.
float jumpTop(Room& r, PlayerInput run) {
    const float floor = r.p().feet().y;
    float top = floor;
    PlayerInput jump = run;
    jump.held[static_cast<int>(Action::Jump)] = jump.pressed[static_cast<int>(Action::Jump)] = true;
    r.step(jump);
    jump.pressed[static_cast<int>(Action::Jump)] = false;
    for (int i = 0; i < 120 && !r.p().grounded(); ++i) {
        r.step(jump);
        top = std::min(top, r.p().feet().y);
    }
    return floor - top;
}

}  // namespace

TEST_CASE("Mounts (2.168): a runner trots, gallops after its run-up and bounds higher at a gallop") {
    Room r({320, 800});
    Enemy* e = r.spawn(creature("t_mount_gallop", runner()), {340, 800});
    r.wound(e, 2.0f);
    r.press(Action::Interact);
    REQUIRE(r.p().mounted());
    r.steps(30);
    const MountFeel f = mountFeel(*r.p().mount()->def->mount);
    const float still = jumpTop(r, {});
    r.steps(30);
    r.steps(40, held(1, 0));  // a third of a second: its trot, not yet its gallop
    CHECK(std::abs(r.p().vel.x - f.speed) < 1.0f);
    CHECK(r.p().mount()->gallop < f.gallopDelay);
    r.steps(70, held(1, 0));
    CHECK(r.p().mount()->gallop >= f.gallopDelay);
    CHECK(r.p().vel.x > f.speed + 20.0f);
    const float bound = jumpTop(r, held(1, 0));
    CHECK(bound > still * 1.2f);  // × 1.3 its height
    // A step back and it is a trot again.
    r.steps(60, held(-1, 0));
    CHECK(r.p().mount()->gallop < f.gallopDelay);
    CHECK(r.p().vel.x > -f.speed - 1.0f);
}

TEST_CASE("Mounts (2.168): a flyer beats its wings while Jump is held, glides, dives and pulls out; it rests in the air") {
    Room r;
    Json fly = runner();
    fly["kind"] = "flyer";
    fly["stamina"] = 40;  // four beats (10 each: the reference wyverne's costs)
    fly["effortCost"] = 25;
    fly["effortSpeed"] = 140;
    fly["staminaRegen"] = 30;
    fly["speed"] = 1.25;
    fly["jump"] = 1.1;
    Enemy* e = r.spawn(creature("t_mount_wings", fly), {420, 800});
    r.wound(e, 2.0f);
    r.press(Action::Interact);
    REQUIRE(r.p().mounted());
    r.steps(30);
    const MountFeel f = mountFeel(*r.p().mount()->def->mount);
    CHECK(f.beatCost == 10.0f && f.glideFall == 55.0f);
    const float ground = r.p().feet().y;
    r.step(held(0, 0, true, true));
    int beats = 0;
    float last = r.p().mount()->stamina, top = ground;
    for (int i = 0; i < 240; ++i) {
        r.step(held(0, 0, true));
        if (r.p().mount()->stamina < last - 1.0f) ++beats;
        last = r.p().mount()->stamina;
        top = std::min(top, r.p().feet().y);
    }
    CHECK(beats == 4);
    CHECK(top < ground - 100.0f);  // its jump, then four beats
    CHECK(r.p().vel.y > 0.0f && r.p().vel.y <= f.glideFall + 1.0f);  // out of endurance: it glides
    CHECK(r.p().mount()->stamina > 0.0f && r.p().mount()->stamina < 10.0f);  // a little back in the air already
    CHECK(!r.p().grounded());
    // Down: a dive; let go of it: its speed given back as momentum and a little height.
    r.steps(24, held(1, 1));
    CHECK(r.p().vel.y > f.glideFall + 120.0f);
    const float before = std::abs(r.p().vel.x);
    r.step(held(1, 0));
    CHECK(r.p().vel.y < 0.0f);
    CHECK(std::abs(r.p().vel.x) > before + 50.0f);
    r.steps(600);
    CHECK(r.p().grounded());
    CHECK(r.p().mount()->stamina == 40.0f);
    CHECK(r.w->stats().mountFlight > 2.0f);
}

TEST_CASE("Mounts (2.168): a climber holds the wall it touches, climbs it, hoists itself over its top, kicks off") {
    Room r({560, 800}, kSimulationVersion, {Rect{700, 640, 120, 160}});  // a block 160 px high
    Json climb = runner();
    climb["kind"] = "climber";
    climb["effortCost"] = 20;
    climb["effortSpeed"] = 150;
    Enemy* e = r.spawn(creature("t_mount_claws", climb), {580, 800});
    r.wound(e, 2.0f);
    r.press(Action::Interact);
    REQUIRE(r.p().mounted());
    r.steps(30);
    r.steps(90, held(1, 0));  // against the block, on the ground: it does not hold it without Up
    CHECK(!r.p().mount()->onWall);
    r.steps(10, held(1, -1));  // Up: it grabs it and climbs
    CHECK(r.p().mount()->onWall);
    const float stamina = r.p().mount()->stamina;
    r.steps(20, held(0, -1));
    CHECK(r.p().vel.y < -100.0f);
    CHECK(r.p().state() == PlayerState::WallSlide);
    r.steps(10, held(0, 0));  // let go of Up: it stops where it is
    const float y = r.p().feet().y;
    r.steps(60, held(0, 0));  // still, it holds on almost for free
    CHECK(std::abs(r.p().feet().y - y) < 2.0f);
    CHECK(r.p().mount()->stamina > stamina - 6.0f);
    r.steps(120, held(0, -1));  // up to the top: over the edge onto it
    r.steps(60, held(1, 0));
    CHECK(r.p().grounded());
    CHECK(std::abs(r.p().feet().y - 640.0f) < 1.0f);
    // Back down the left side of the block, then a kick off it.
    r.steps(120, held(-1, 0));
    r.steps(40, held(1, 0));
    r.step(held(0, 0, true, true));
    CHECK(!r.p().mount()->onWall || r.p().grounded());
}

TEST_CASE("Mounts (2.168): a swimmer swims with momentum, floats at the surface and breaches with a tail stroke") {
    ResourceManager res;
    AudioSystem audio;
    res.init(nullptr, &audio);
    LevelData l = LevelData::makeEmpty("test_swim", "Test", "sylvanox");
    l.intro.steps.clear();
    for (auto& o : l.objects)
        if (o.type == "solid") o.rect = {0, 800, 2400, 160};
    LevelObject pool;
    pool.id = "pool";
    pool.type = "liquid";
    pool.layer = "terrain";
    pool.rect = {300, 500, 800, 300};
    pool.props["kind"] = "water";
    l.objects.push_back(pool);
    WorldServices s{res, audio, content(), nullptr, 1.0f, 1.0f};
    GameWorld w(s, WorldMode::Arena);
    w.seedGameplay(5);
    w.load(l);
    w.silent = true;
    Player& p = w.player();
    p.spawn(w, {200, 800}, false, false);
    Json swim = runner();
    swim["kind"] = "swimmer";
    swim["effortCost"] = 10;
    swim["effortSpeed"] = 260;
    swim["speed"] = 1.0;
    swim["jump"] = 1.0;
    const EnemyDefinition d = EnemyDefinition::fromJson(creature("t_mount_fins", swim));
    REQUIRE(p.mountUp(w, std::make_shared<const EnemyDefinition>(d), 3.0f, 50.0f, {600, 790}, 1.0f));
    for (int i = 0; i < 20; ++i) w.fixedUpdate(held(0, 1), kDt);  // down into the pool
    REQUIRE(p.inWater);
    const MountFeel f = mountFeel(*p.mount()->def->mount);
    for (int i = 0; i < 120; ++i) w.fixedUpdate(held(1, 0), kDt);
    CHECK(std::abs(p.vel.x - f.swim) < 2.0f);  // its full speed, past Nova's swim
    for (int i = 0; i < 30; ++i) w.fixedUpdate(held(0, 0), kDt);
    CHECK(p.vel.x > 0.0f);  // its momentum: it glides on before it stops
    for (int i = 0; i < 600; ++i) w.fixedUpdate(held(0, 0), kDt);  // left alone: up to the surface, floating
    const float under = (p.box.bottom() - 500.0f) / p.box.h;
    CHECK(under > 0.5f && under < 0.7f);
    CHECK(std::abs(p.vel.y) < 5.0f);
    for (int i = 0; i < 60; ++i) w.fixedUpdate(held(0, -1), kDt);  // swimming up: the surface holds it
    CHECK(p.inWater);
    const float stamina = p.mount()->stamina;
    w.fixedUpdate(held(0, -1, true, true), kDt);  // its tail stroke: out of the water
    CHECK(p.vel.y < -300.0f);
    CHECK(p.mount()->stamina == stamina - f.strokeCost);
    for (int i = 0; i < 20; ++i) w.fixedUpdate(held(0, -1, true), kDt);
    CHECK(!p.inWater);
    CHECK(p.box.bottom() < 500.0f - 10.0f);
}

namespace {

/// A shipped Drakonys level as played (its intro skipped, its creatures gone): Nova on its creature `mount` at the start
/// of its pen (the room before its shortcut, tile `x`, floor `floor`).
struct LevelRide {
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    LevelRide(const std::string& id, const std::string& mount, int x, int floor) {
        res.init(nullptr, &audio);
        const LevelEntry* entry = content().level(id);
        if (!entry) return;
        auto text = FileUtil::readText(entry->path);
        if (!text) return;
        auto l = LevelData::fromJson(Json::parse(*text));
        if (!l) return;
        l->intro.steps.clear();
        WorldServices s{res, audio, content(), nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Arena);
        w->seedGameplay(5);
        w->load(*l);
        w->silent = true;
        for (auto& e : w->enemies()) e->kill(*w);
        w->player().spawn(*w, {x * 16.0f + 24.0f, floor * 16.0f}, false, false);
        const EnemyDefinition* d = content().enemy(mount);
        if (!d || !d->mount) return;
        for (int i = 0; i < 10; ++i) w->fixedUpdate({}, kDt);
        if (!w->player().mountUp(*w, std::make_shared<const EnemyDefinition>(*d), d->mount->hp, d->mount->stamina, w->player().feet(), 1.0f)) w.reset();
    }
    Player& p() { return w->player(); }
    void step(const PlayerInput& in) { w->fixedUpdate(in, kDt); }
};

}  // namespace

TEST_CASE("Mounts (2.168): the runner crosses the crumbling slabs of Les Serres de Braise at a gallop, from its pen") {
    LevelRide r("drakonys_01", "drake_coureur", 123, 40);
    REQUIRE(r.w && r.p().mounted());
    const float end = (143 + 34 + 2) * 16.0f;  // the solid ground past the 30-tile pit
    for (int i = 0; i < 600 && r.p().feet().x < end; ++i) r.step(held(1, 0));
    CHECK(r.p().feet().x >= end);
    CHECK(r.p().alive() && r.p().mounted());
    CHECK(r.p().feet().y <= 40 * 16.0f + 1.0f);  // never in the pit
}

TEST_CASE("Mounts (2.168): the wyverne flies over the chasms of Les Pics d'Orage and La Canopée des Ronces") {
    for (const auto& [id, pen, room, floor] : std::vector<std::tuple<std::string, int, int, int>>{{"drakonys_03", 144, 164, 38}, {"drakonys_04", 87, 107, 40}}) {
        LevelRide r(id, "wyverne", pen, floor);
        REQUIRE(r.w && r.p().mounted());
        const float end = (room + 4 + 34 + 1) * 16.0f;  // the ground past the 34-tile chasm
        int i = 0;
        for (; i < 1200 && r.p().feet().x < (room + 2) * 16.0f; ++i) r.step(held(1, 0));
        r.step(held(1, 0, true, true));  // off the edge: its jump, then its wings
        // Its wings beaten over the chasm; past it, steered back against its momentum and down onto the ledge.
        for (; i < 1800 && !(r.p().grounded() && r.p().feet().x >= end); ++i)
            r.step(r.p().feet().x < end ? held(1, 0, true) : held(r.p().vel.x > 20.0f ? -1.0f : 0.0f, 1));
        CHECK(r.p().feet().x >= end);
        CHECK(r.p().feet().y <= floor * 16.0f + 1.0f);
        CHECK(r.p().alive() && r.p().mounted());
    }
}

TEST_CASE("Mounts (2.168.1): tamed near the pit, the runner still crosses the slabs after a short hesitation at the edge") {
    LevelRide r("drakonys_01", "drake_coureur", 140, 40);  // tile 140: little run-up (the slabs crumble in 0.4 s)
    REQUIRE(r.w && r.p().mounted());
    const float edge = (143 + 4) * 16.0f, end = (143 + 34 + 2) * 16.0f;
    int i = 0;
    for (; i < 600 && r.p().feet().x < edge - 8.0f; ++i) r.step(held(1, 0));
    for (int k = 0; k < 12; ++k, ++i) r.step(held(0, 0));  // 0.1 s of hesitation
    for (; i < 900 && r.p().feet().x < end; ++i) r.step(held(1, 0));
    CHECK(r.p().feet().x >= end);
    CHECK(r.p().alive() && r.p().mounted());
}

TEST_CASE("Mounts (2.168.1): the wyverne let go over the landing comes to rest on it, not in the next room") {
    for (const auto& [id, pen, room, floor] : std::vector<std::tuple<std::string, int, int, int>>{{"drakonys_03", 144, 164, 38}, {"drakonys_04", 87, 107, 40}}) {
        LevelRide r(id, "wyverne", pen, floor);
        REQUIRE(r.w && r.p().mounted());
        const float land = (room + 4 + 34) * 16.0f, past = land + 24 * 16.0f;
        int i = 0;
        for (; i < 1200 && r.p().feet().x < (room + 2) * 16.0f; ++i) r.step(held(1, 0));
        r.step(held(1, 0, true, true));
        for (; i < 1800 && r.p().feet().x < land + 8.0f; ++i) r.step(held(1, 0, true));
        for (; i < 2400 && !r.p().grounded(); ++i) r.step(held(0, 0));  // everything released
        for (int k = 0; k < 120; ++k) r.step(held(0, 0));
        CHECK(r.p().grounded());
        CHECK(r.p().feet().x >= land);
        CHECK(r.p().feet().x < past);
        CHECK(r.p().alive() && r.p().mounted());
    }
}

TEST_CASE("Mounts (2.168): the climber goes straight up the 20-tile wall of Le Col de Givre") {
    LevelRide r("drakonys_02", "drake_grimpeur", 132, 34);
    REQUIRE(r.w && r.p().mounted());
    const float top = (38 - 20) * 16.0f;  // the room's floor is 38 (a drop before it)
    for (int i = 0; i < 1800 && !(r.p().grounded() && r.p().feet().y <= top + 1.0f); ++i) r.step(held(1, -1));
    CHECK(r.p().grounded());
    CHECK(std::abs(r.p().feet().y - top) < 1.0f);
    for (int i = 0; i < 30; ++i) r.step(held(1, 0));  // on the ledge, then onto the ground past the wall
    CHECK(r.p().feet().x > (169 + 12) * 16.0f);
    CHECK(std::abs(r.p().feet().y - top) < 1.0f);
    CHECK(r.p().alive() && r.p().mounted());
}

TEST_CASE("Mounts (2.168): the swimmer crosses the flooded gallery of Le Gouffre d'Abysse under its vault") {
    LevelRide r("drakonys_05", "drake_nageur", 105, 40);
    REQUIRE(r.w && r.p().mounted());
    const int x = 125, f = 40, w = 36;
    const float end = (x + w + 1) * 16.0f;
    bool stroke = false;
    for (int i = 0; i < 2400 && r.p().feet().x < end; ++i) {
        const float cx = r.p().center().x / 16.0f, cy = r.p().center().y;
        // Under the vault, mid-way between it and the spikes; then up, and a tail stroke out onto the ground.
        const bool under = cx > x + 4 && cx < x + w - 2;
        const float want = under ? (f + 5) * 16.0f : (f - 2) * 16.0f;
        const float dy = std::clamp((want - cy) / 24.0f, -1.0f, 1.0f);
        // At the surface by the far bank (level with the water since lot E): a stroke out onto it.
        const bool out = r.p().inWater && cx > x + w - 3 && r.p().feet().y <= (f + 1) * 16.0f && !stroke;
        r.step(held(1, dy, out, out));
        stroke = stroke || out;
        if (!r.p().inWater) stroke = false;
    }
    CHECK(r.p().feet().x >= end);
    CHECK(r.p().alive() && r.p().mounted());
}
