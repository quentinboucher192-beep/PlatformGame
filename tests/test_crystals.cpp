// Simulation 52 (Les Cavernes de cristal): the resistant crystal (« crystal_block », several blows) and the melting
// crystal (« crystal_melt », only a mount's fire), game/gameplay/entities/CrystalEntities.h; a mount attack's « fire ».

#include <cmath>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/physics/PhysicsWorld.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/CrystalEntities.h"
#include "game/gameplay/entities/Entities.h"
#include "game/levels/ObjectTypes.h"
#include "game/online/LevelFingerprint.h"
#include "game/player/Player.h"
#include "tests/TestFramework.h"

using namespace cosmic;

#define REQUIRE(cond)        \
    do {                     \
        CHECK(cond);         \
        if (!(cond)) return; \
    } while (0)

namespace {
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
    /// Nova on the creature `id`, its feet at `feet`.
    bool ride(const char* id, Vec2 feet) {
        const EnemyDefinition* d = content.enemy(id);
        if (!d || !d->mount) return false;
        w->player().teleportTo(feet);
        return w->player().mountUp(*w, std::make_shared<const EnemyDefinition>(*d), d->mount->hp, d->mount->stamina, feet, 1.0f, true);
    }
};

const float kDt = 1.0f / 120.0f;

LevelObject obj(const char* id, const char* type, Rect r, Json props = Json::object()) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = type == std::string("solid") ? "terrain" : "gameplay";
    o.rect = r;
    o.props = std::move(props);
    return o;
}

// The ground of an empty level is at y 800 (LevelData::makeEmpty).
LevelData level(std::vector<LevelObject> objs) {
    LevelData l = LevelData::makeEmpty("test_crystals", "Test", "sylvanox");
    l.intro.steps.clear();
    for (auto& o : objs) l.objects.push_back(std::move(o));
    return l;
}

void run(GameWorld& w, int frames, PlayerInput in = {}) {
    for (int i = 0; i < frames; ++i) w.fixedUpdate(in, kDt);
}

PlayerInput pressed(Action a) {
    PlayerInput in;
    in.held[static_cast<int>(a)] = true;
    in.pressed[static_cast<int>(a)] = true;
    return in;
}

CrystalBlockEntity* block(GameWorld& w, const char* id) { return dynamic_cast<CrystalBlockEntity*>(w.entity(id)); }
CrystalMeltEntity* fondant(GameWorld& w, const char* id) { return dynamic_cast<CrystalMeltEntity*>(w.entity(id)); }

/// Whether a solid of the physics stands at `p` (the crystal's collider, on or off).
bool solidAt(GameWorld& w, Vec2 p) {
    return w.physics().raycast({p.x - 40.0f, p.y}, {p.x + 40.0f, p.y}, false, ColliderTag::EnemyOnly).has_value();
}
}  // namespace

TEST_CASE("crystals: the mounts that spit fire say so (« fire », written only when set); the objects are in the editor") {
    World env;
    CHECK(kCrystalSimulation == 52);
    CHECK(kChimeSimulation == 55);
    CHECK(kSimulationVersion >= kCrystalSimulation);
    for (const char* id : {"scorielle", "wyverne"}) {
        const EnemyDefinition* d = env.content.enemy(id);
        CHECK(d && d->mount && !d->mount->attacks.empty());
        if (!d || !d->mount || d->mount->attacks.empty()) continue;
        CHECK(d->mount->attacks[0].kind == "breath");
        CHECK(d->mount->attacks[0].fire);
        CHECK(d->toJson()["mount"]["attacks"][0].value("fire", false));
    }
    // A breath that is not fire (the Grimpaud's sap) keeps its definition to the byte: no « fire » written.
    const EnemyDefinition* g = env.content.enemy("grimpaud");
    CHECK(g && g->mount);
    if (g && g->mount)
        for (size_t i = 0; i < g->mount->attacks.size(); ++i) {
            CHECK(!g->mount->attacks[i].fire);
            CHECK(!g->toJson()["mount"]["attacks"][i].contains("fire"));
        }
    const ObjectTypeInfo* b = ObjectTypes::find("crystal_block");
    const ObjectTypeInfo* m = ObjectTypes::find("crystal_melt");
    CHECK(b != nullptr);
    CHECK(m != nullptr);
}

TEST_CASE("crystals: a resistant crystal takes its blows one by one (a blow counts once), then shatters for good") {
    World env;
    GameWorld& w = env.make(level({obj("c", "crystal_block", {600, 736, 32, 64}, {{"hits", 3}})}));
    CrystalBlockEntity* c = block(w, "c");
    REQUIRE(c != nullptr);
    CHECK(c->hits() == 3);
    CHECK(solidAt(w, {616, 770}));
    const Rect touch{590, 760, 20, 20};
    // A power that is no blow does nothing.
    CHECK(!w.powerHit("wave", touch));
    CHECK(!w.powerHit("teleport", touch));
    CHECK(c->taken() == 0);
    // The same blow touching it several steps running counts once.
    w.powerHit("melee", touch);
    run(w, 1);
    w.powerHit("melee", touch);
    run(w, 1);
    w.powerHit("dash", touch);
    CHECK(c->taken() == 1);
    CHECK(!c->broken());
    run(w, 60);
    w.powerHit("dash", touch);
    CHECK(c->taken() == 2);
    CHECK(solidAt(w, {616, 770}));
    run(w, 60);
    // Far from it, a blow does not touch it.
    w.powerHit("melee", {100, 760, 20, 20});
    CHECK(c->taken() == 2);
    w.powerHit("mount", touch);
    CHECK(c->taken() == 3);
    CHECK(c->broken());
    CHECK(!solidAt(w, {616, 770}));
    // Gone for good: a death does not bring it back.
    w.respawnPlayer();
    run(w, 10);
    CHECK(c->broken());
    CHECK(!solidAt(w, {616, 770}));
}

TEST_CASE("crystals: Nova's sword strikes a resistant crystal in the real game loop") {
    World env;
    GameWorld& w = env.make(level({obj("c", "crystal_block", {620, 736, 32, 64}, {{"hits", 2}})}));
    CrystalBlockEntity* c = block(w, "c");
    REQUIRE(c != nullptr);
    w.player().teleportTo({600, 800});
    w.player().facing = 1.0f;
    run(w, 30);
    w.fixedUpdate(pressed(Action::Attack), kDt);
    run(w, 60);
    CHECK(c->taken() == 1);
    w.fixedUpdate(pressed(Action::Attack), kDt);
    run(w, 60);
    CHECK(c->broken());
}

TEST_CASE("crystals: no blow melts a melting crystal; fire does, shot by shot") {
    World env;
    GameWorld& w = env.make(level({obj("f", "crystal_melt", {600, 736, 32, 64}, {{"heat", 3}})}));
    CrystalMeltEntity* f = fondant(w, "f");
    REQUIRE(f != nullptr);
    CHECK(f->heat() == 3);
    const Rect touch{590, 760, 20, 20};
    for (const char* p : {"melee", "dash", "mount", "impulse", "ground_pound", "charge_shot", "wave"}) {
        w.powerHit(p, touch);
        run(w, 90);
    }
    CHECK(f->taken() == 0);
    CHECK(!f->melted());
    CHECK(solidAt(w, {616, 770}));
    w.powerHit("fire", touch);
    w.powerHit("fire", touch);
    CHECK(f->taken() == 2);
    CHECK(!f->melted());
    w.powerHit("fire", touch);
    CHECK(f->melted());
    CHECK(!solidAt(w, {616, 770}));
}

TEST_CASE("crystals: ridden, the Scorielle's spit melts a melting crystal; a breath that is no fire does not") {
    for (const char* rider : {"scorielle", "grimpaud"}) {
        World env;
        GameWorld& w = env.make(level({obj("f", "crystal_melt", {760, 704, 32, 96}, {{"heat", 2}})}));
        CrystalMeltEntity* f = fondant(w, "f");
        REQUIRE(f != nullptr);
        REQUIRE(env.ride(rider, {640, 800}));
        w.player().facing = 1.0f;
        run(w, 30);
        // Its breath: its first attack (Attack), as many times as its cooldown allows.
        const MountAttack* breath = nullptr;
        for (const MountAttack& a : env.content.enemy(rider)->mount->attacks)
            if (a.kind == "breath") breath = &a;
        REQUIRE(breath != nullptr);
        const Action key = kMountAttackKeys[breath - env.content.enemy(rider)->mount->attacks.data()];
        for (int shot = 0; shot < 3; ++shot) {
            w.fixedUpdate(pressed(key), kDt);
            run(w, static_cast<int>(breath->cooldown * 120.0f) + 60);
        }
        if (std::string(rider) == "scorielle") {
            CHECK(f->melted());
        } else {
            CHECK(f->taken() == 0);
            CHECK(!f->melted());
        }
    }
}

TEST_CASE("crystals: their state is in the digest (the replays and the races see it)") {
    World env;
    GameWorld& w = env.make(level({obj("c", "crystal_block", {600, 736, 32, 64}, {{"hits", 3}}),
                                   obj("f", "crystal_melt", {800, 736, 32, 64}, {{"heat", 3}})}));
    std::vector<float> a, b, c;
    w.entity("c")->digest(a);
    w.powerHit("melee", {590, 760, 20, 20});
    w.entity("c")->digest(b);
    CHECK(a != b);
    std::vector<float> f0, f1;
    w.entity("f")->digest(f0);
    w.powerHit("fire", {790, 760, 20, 20});
    w.entity("f")->digest(f1);
    CHECK(f0 != f1);
}

TEST_CASE("crystals: a Dash gate wears the caverns' druse only beside the rock of the Cavernes de cristal") {
    World env;
    GameWorld& w = env.make(level({obj("roche", "solid", {0, 400, 64, 64}, {{"material", "crystal_rock"}}),
                                   obj("autre", "solid", {2000, 400, 64, 64}, {{"material", "ruin_stone"}})}));
    CHECK(cristaux::inCaverns(w, {80, 400, 32, 64}));
    CHECK(!cristaux::inCaverns(w, {1900, 400, 32, 64}));
}

TEST_CASE("crystals: the caverns' sheet has its rows where the game reads them (4 stages each, then the druse)") {
    World env;
    auto j = env.res.json("animations/cristaux_cavernes.json");
    REQUIRE(j.has_value());
    const Json& clips = (*j)["clips"];
    for (int s = 0; s < cristaux::kStages; ++s) {
        CHECK(clips["quartz_" + std::to_string(s)].value("row", -1) == cristaux::kRowBlock + s);
        CHECK(clips["fondant_" + std::to_string(s)].value("row", -1) == cristaux::kRowMelt + s);
    }
    CHECK(clips["druse"].value("row", -1) == cristaux::kRowDruse);
    CHECK(clips["druse_fele"].value("row", -1) == cristaux::kRowDruse + 1);
    CHECK(clips["repousse"].value("row", -1) == cristaux::kRowRegrow);
    CHECK(clips["repousse_germe"].value("row", -1) == cristaux::kRowRegrow + 1);
    CHECK(clips["chant"].value("row", -1) == cristaux::kRowChime);
    CHECK(clips["chant_allume"].value("row", -1) == cristaux::kRowChime + 1);
    CHECK(clips["encoches"].value("row", -1) == cristaux::kRowNotches);
    CHECK((*j).value("texture", std::string()) == cristaux::kSheet);
    CHECK(std::filesystem::exists(std::filesystem::path("assets") / cristaux::kSheet));
}

TEST_CASE("crystals: a regrowing crystal breaks at one blow and grows back after its time, never on a body") {
    World env;
    GameWorld& w = env.make(level({obj("r", "crystal_regrow", {600, 736, 32, 64}, {{"regrow", 2.0}})}));
    auto* r = dynamic_cast<CrystalRegrowEntity*>(w.entity("r"));
    REQUIRE(r != nullptr);
    CHECK(r->regrow() == 2.0f);
    w.player().teleportTo({300, 800});
    run(w, 10);
    CHECK(!w.powerHit("wave", {590, 760, 20, 20}));
    CHECK(solidAt(w, {616, 770}));
    w.powerHit("melee", {590, 760, 20, 20});
    CHECK(r->broken());
    CHECK(!solidAt(w, {616, 770}));
    run(w, 120);  // 1 s: still open
    CHECK(r->broken());
    run(w, 130);  // past 2 s: whole again
    CHECK(!r->broken());
    CHECK(solidAt(w, {616, 770}));
    // Broken again with Nova standing in its place: it waits until she has gone.
    w.powerHit("dash", {590, 760, 20, 20});
    w.player().teleportTo({616, 800});
    run(w, 300);
    CHECK(r->broken());
    w.player().teleportTo({300, 800});
    run(w, 5);
    CHECK(!r->broken());
}

TEST_CASE("crystals: the chimes struck in their order open their door for good; out of turn, they all go out") {
    World env;
    LevelObject door = obj("porte", "door", {900, 736, 16, 64});
    GameWorld& w = env.make(level({obj("c1", "crystal_chime", {500, 740, 24, 40}, {{"group", "g"}, {"order", 1}, {"targets", "porte"}}),
                                   obj("c2", "crystal_chime", {600, 740, 24, 40}, {{"group", "g"}, {"order", 2}, {"targets", "porte"}}),
                                   obj("c3", "crystal_chime", {700, 740, 24, 40}, {{"group", "g"}, {"order", 3}, {"targets", "porte"}}),
                                   obj("autre", "crystal_chime", {300, 740, 24, 40}, {{"group", "h"}, {"order", 1}}), door}));
    auto chime = [&](const char* id) { return dynamic_cast<CrystalChimeEntity*>(w.entity(id)); };
    auto* porte = dynamic_cast<DoorEntity*>(w.entity("porte"));
    REQUIRE(chime("c1") && chime("c2") && chime("c3") && porte);
    CHECK(!porte->isOpen());
    auto strike = [&](float x) {
        w.powerHit("melee", {x, 750, 10, 10});
        run(w, 60);
    };
    strike(505);  // 1
    CHECK(chime("c1")->lit());
    strike(705);  // 3, out of turn: all out
    CHECK(!chime("c1")->lit());
    CHECK(!chime("c3")->lit());
    strike(505);
    strike(605);
    CHECK(!porte->isOpen());
    strike(305);  // another group: nothing to do with this one
    CHECK(chime("c2")->lit());
    CHECK(chime("autre")->solved());  // a group of one, solved at its first note
    strike(705);
    CHECK(chime("c3")->solved());
    CHECK(chime("c1")->solved());
    CHECK(porte->isOpen());
    // Solved for good: a stray note changes nothing.
    strike(605);
    CHECK(porte->isOpen());
    CHECK(chime("c2")->solved());
    std::vector<float> d;
    chime("c1")->digest(d);
    CHECK(d.size() == 3 && d[1] == 1.0f);
}

TEST_CASE("crystals: Nova's sword rings a chime hanging above the floor") {
    World env;
    GameWorld& w = env.make(level({obj("c", "crystal_chime", {618, 744, 24, 40}, {{"group", "g"}, {"order", 1}})}));
    auto* c = dynamic_cast<CrystalChimeEntity*>(w.entity("c"));
    REQUIRE(c != nullptr);
    w.player().teleportTo({600, 800});
    w.player().facing = 1.0f;
    run(w, 30);
    w.fixedUpdate(pressed(Action::Attack), kDt);
    run(w, 30);
    CHECK(c->solved());
}
