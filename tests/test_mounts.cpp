// 2.155 (simulation 24), « Domptable » (docs/ENEMY_FORMAT.md § 2.18, game/player/PlayerMount.cpp): a weakened creature
// with a `mount` block is tamed with Interact and ridden. End to end on test creatures written as JSON (the game's own
// glowmite sheet): the block read and written back, checked by the format's rules; tamed only weak enough (counted as
// beaten, gone from the level); its health takes the blows first, at 0 it runs away and she is thrown up; off it and
// on it again, as it was left; a flyer flies on its endurance and gets it back on the ground; its attacks cost
// endurance and hit; a replay of the rules of 23 never tames; the same run twice gives the same digests.

#include <cmath>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/core/Json.h"
#include "engine/input/InputManager.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyPackage.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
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
    explicit Room(Vec2 playerAt = {400, 800}, int rules = kSimulationVersion) {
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
    Enemy* spawn(const Json& def, Vec2 feet) {
        Enemy* e = w->spawnEnemy(EnemyDefinition::fromJson(def), feet, true);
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
    Enemy* e = r.spawn(creature("t_mount_run", runner()), {420, 800});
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
    // faster on it: its speed × hers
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

TEST_CASE("Mounts (2.157): a flyer is steered on its endurance, glides without it, gets it back on the ground") {
    Room r;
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
