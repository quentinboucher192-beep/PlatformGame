// 2.176: the mechanics of lot 2 (docs/LEVEL_FORMAT.md « Mécaniques 2.176 »).

#include <algorithm>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"
#include "game/gameplay/entities/Mechanics3.h"
#include "game/gameplay/entities/Mechanics4.h"
#include "game/gameplay/entities/Mechanics5.h"
#include "game/gameplay/entities/Mechanics6.h"
#include "tests/TestFramework.h"

using namespace cosmic;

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
};

const float kDt = 1.0f / 120.0f;

LevelData level(std::vector<LevelObject> objs) {
    LevelData l = LevelData::makeEmpty("test_mech", "Test", "sylvanox");
    l.intro.steps.clear();
    for (auto& o : objs) l.objects.push_back(std::move(o));
    return l;
}

LevelObject obj(const char* id, const char* type, Rect r, Json props = Json::object()) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = "gameplay";
    o.rect = r;
    o.props = std::move(props);
    return o;
}

void run(GameWorld& w, int frames, PlayerInput in = {}) {
    for (int i = 0; i < frames; ++i) w.fixedUpdate(in, kDt);
}
}  // namespace

TEST_CASE("mechanics 2.176: colour blocks swap on the switch and never close on Nova") {
    World env;
    // The blue block where Nova stands: it must wait for her to leave before turning solid.
    GameWorld& w = env.make(level({obj("red", "color_block", {400, 700, 64, 32}),
                                   obj("blue", "color_block", {130, 740, 80, 60}, {{"color", "blue"}}),
                                   obj("sw", "color_switch", {900, 770, 24, 24})}));
    run(w, 30);
    auto* red = dynamic_cast<ColorBlockEntity*>(w.entity("red"));
    auto* blue = dynamic_cast<ColorBlockEntity*>(w.entity("blue"));
    CHECK(red && blue);
    if (!(red && blue)) return;
    CHECK(red->solid());
    CHECK(!blue->solid());
    CHECK(w.entity("sw")->handleAction(w, "toggle", {}));
    run(w, 2);
    CHECK(!red->solid());
    CHECK(!blue->solid());  // Nova is inside it
    PlayerInput right;
    right.held[static_cast<int>(Action::MoveRight)] = true;
    right.move.x = 1;
    run(w, 60, right);
    CHECK(!w.playerIn(blue->box));
    run(w, 2);
    CHECK(blue->solid());
    // A block's own « toggle » swaps them all back.
    CHECK(red->handleAction(w, "toggle", {}));
    run(w, 2);
    CHECK(red->solid());
    CHECK(!blue->solid());
}

TEST_CASE("mechanics 2.176: a beat platform comes and goes with the level clock") {
    World env;
    GameWorld& w = env.make(level({obj("beat", "beat_platform", {600, 600, 96, 16}, {{"period", 2.0}, {"on", 1.0}})}));
    auto* b = dynamic_cast<BeatPlatformEntity*>(w.entity("beat"));
    CHECK(b);
    if (!(b)) return;
    int solid = 0, flips = 0;
    bool last = b->solid();
    for (int i = 0; i < 480; ++i) {  // 4 s: two periods
        w.fixedUpdate({}, kDt);
        solid += b->solid() ? 1 : 0;
        flips += b->solid() != last ? 1 : 0;
        last = b->solid();
    }
    CHECK(flips >= 3);
    CHECK(solid > 200);
    CHECK(solid < 280);
}

TEST_CASE("mechanics 2.176: a floor boost throws Nova along its direction") {
    World env;
    GameWorld& w = env.make(level({obj("boost", "boost_pad", {120, 800, 96, 8}, {{"speed", 600.0}})}));
    run(w, 20);  // no input: the pad alone throws her (her run: 150 px/s, 25 px in this time)
    CHECK(w.player().box.x > 160.0f + 60.0f);
    CHECK(w.player().facing > 0.0f);
}

TEST_CASE("mechanics 2.176: a lever on a timer opens its door, then closes it when the time runs out") {
    World env;
    GameWorld& w = env.make(level({obj("lever", "lever", {300, 768, 24, 32}, {{"duration", 2.0}, {"targets", "door"}}),
                                   obj("door", "door", {1200, 672, 32, 128})}));
    run(w, 10);
    auto* door = dynamic_cast<DoorEntity*>(w.entity("door"));
    auto* lever = dynamic_cast<LeverEntity*>(w.entity("lever"));
    CHECK(door && lever);
    if (!(door && lever)) return;
    CHECK(!door->isOpen());
    lever->interact(w);
    run(w, 2);
    CHECK(door->isOpen());
    CHECK(!lever->interactable());  // not while its countdown runs
    run(w, 250);  // 2 s
    CHECK(!door->isOpen());
    CHECK(lever->interactable());  // pulled again once it ran out
    lever->interact(w);
    run(w, 2);
    CHECK(door->isOpen());
}

TEST_CASE("mechanics 2.176: a sideways lava wall advances and catches Nova") {
    World env;
    GameWorld& w = env.make(level({obj("lava", "damage_zone", {-400, 400, 1600, 400},
                                       {{"style", "rising"}, {"dir", "right"}, {"speeds", "0:12"}, {"maxGap", 30}})}));
    auto* lava = dynamic_cast<DamageZoneEntity*>(w.entity("lava"));
    CHECK(lava);
    if (!(lava)) return;
    CHECK(lava->riseDir() == 1);
    const float front = lava->front();
    run(w, 60);
    CHECK(lava->front() > front + 50.0f);
    bool hit = false;
    for (int i = 0; i < 600 && !hit; ++i) {
        w.fixedUpdate({}, kDt);
        hit = w.player().dead() || w.player().health < w.player().maxHealth();
    }
    CHECK(hit);
}

TEST_CASE("mechanics 2.176: a conveyor with a speed carries Nova standing on it") {
    World env;
    GameWorld& w = env.make(level({obj("belt", "conveyor", {60, 800, 400, 8}, {{"speed", 90.0}})}));
    run(w, 30);
    const float x = w.player().box.x;
    run(w, 120);  // 1 s
    CHECK(w.player().box.x > x + 70.0f);
    CHECK(w.player().box.x < x + 110.0f);
}

TEST_CASE("mechanics 2.176: Nova pushes a crate along the ground, slower than her run, and a death puts it back") {
    World env;
    GameWorld& w = env.make(level({obj("crate", "push_block", {260, 700, 48, 48})}));
    run(w, 60);  // it falls onto the ground
    LevelEntity* crate = w.entity("crate");
    CHECK(crate != nullptr);
    if (!crate) return;
    CHECK(std::abs(crate->box.bottom() - 800.0f) < 1.0f);
    const float x0 = crate->box.x;
    PlayerInput right;
    right.held[static_cast<int>(Action::MoveRight)] = true;
    right.move.x = 1;
    run(w, 240, right);  // 2 s
    const float moved = crate->box.x - x0;
    CHECK(moved > 80.0f);
    CHECK(moved < 230.0f);
    CHECK(w.player().box.right() <= crate->box.x + 1.0f);  // Nova stays behind it
    CHECK(crate->handleAction(w, "reset", {}));
    CHECK(std::abs(crate->box.x - 260.0f) < 0.01f);
}

TEST_CASE("mechanics 2.176: a push block left on a pressure plate holds its door open") {
    World env;
    GameWorld& w = env.make(level({obj("crate", "push_block", {480, 752, 48, 48}),
                                   obj("plate", "pressure_plate", {488, 792, 32, 8}, {{"targets", "door"}}),
                                   obj("door", "door", {1200, 672, 32, 128})}));
    run(w, 10);
    auto* door = dynamic_cast<DoorEntity*>(w.entity("door"));
    CHECK(door != nullptr);
    if (door) CHECK(door->isOpen());
}

TEST_CASE("mechanics 2.176: melting ice gives way under Nova, then freezes back") {
    World env;
    // Ice over a pit where Nova starts: she stands on it until it melts.
    LevelData l = level({obj("ice", "melt_ice", {120, 700, 96, 16}, {{"melt", 1.0}, {"refreeze", 2.0}})});
    l.objects[1].rect = {160, 678, 10, 22};  // the start, on the ice
    GameWorld& w = env.make(l);
    auto* ice = dynamic_cast<MeltIceEntity*>(w.entity("ice"));
    CHECK(ice != nullptr);
    if (!ice) return;
    run(w, 60);
    CHECK(ice->solid());
    run(w, 90);  // 1.25 s on it in all
    CHECK(!ice->solid());
    run(w, 300);  // Nova fell to the ground below; 2 s later it is back
    CHECK(ice->solid());
}

TEST_CASE("mechanics 2.176: the floor vanishes behind Nova, a death brings it back") {
    World env;
    LevelData l = level({obj("vf", "vanish_floor", {100, 700, 320, 16}, {{"delay", 0.2}})});
    l.objects[1].rect = {110, 678, 10, 22};
    GameWorld& w = env.make(l);
    auto* vf = dynamic_cast<VanishFloorEntity*>(w.entity("vf"));
    CHECK(vf != nullptr);
    if (!vf) return;
    run(w, 30);
    CHECK(vf->tilesGone() == 0);
    PlayerInput right;
    right.held[static_cast<int>(Action::MoveRight)] = true;
    right.move.x = 1;
    run(w, 60, right);
    CHECK(vf->tilesGone() >= 3);
    vf->onPlayerRespawn(w);
    CHECK(vf->tilesGone() == 0);
}

TEST_CASE("mechanics 2.176: a current carries Nova along it") {
    World env;
    GameWorld& w = env.make(level({obj("cur", "current", {60, 600, 600, 200}, {{"dir", "right"}, {"speed", 150.0}})}));
    run(w, 30);
    const float x = w.player().box.x;
    run(w, 120);
    CHECK(w.player().box.x > x + 120.0f);
}

TEST_CASE("mechanics 2.176: a coloured key opens the door of its colour only") {
    World env;
    GameWorld& w = env.make(level({obj("key", "color_key", {260, 770, 24, 24}, {{"color", "blue"}}),
                                   obj("blue", "key_door", {400, 736, 16, 64}, {{"color", "blue"}}),
                                   obj("red", "key_door", {600, 736, 16, 64}, {{"color", "red"}})}));
    auto* red = dynamic_cast<KeyDoorEntity*>(w.entity("red"));
    auto* blue = dynamic_cast<KeyDoorEntity*>(w.entity("blue"));
    auto* key = dynamic_cast<ColorKeyEntity*>(w.entity("key"));
    CHECK((red && blue && key));
    if (!(red && blue && key)) return;
    PlayerInput right;
    right.held[static_cast<int>(Action::MoveRight)] = true;
    right.move.x = 1;
    run(w, 420, right);  // her run: 150 px/s
    CHECK(blue->isOpen());  // the blue key opened the blue door, and is spent
    CHECK(!key->held());
    CHECK(!red->isOpen());  // no key left for the red one: it stops her
    CHECK(w.player().box.right() <= 601.0f);
    CHECK(w.player().box.right() > 560.0f);
}

TEST_CASE("mechanics 2.176: a portal sends Nova out of the linked one, not straight back") {
    World env;
    GameWorld& w = env.make(level({obj("a", "portal", {200, 752, 32, 48}, {{"link", "b"}}),
                                   obj("b", "portal", {1400, 752, 32, 48}, {{"link", "a"}})}));
    PlayerInput right;
    right.held[static_cast<int>(Action::MoveRight)] = true;
    right.move.x = 1;
    run(w, 40, right);
    CHECK(w.player().box.x > 1300.0f);
    run(w, 60);  // standing in « b » does not send her back
    CHECK(w.player().box.x > 1300.0f);
}

TEST_CASE("mechanics 2.176: a cannon holds Nova, then shoots her straight along its aim") {
    World env;
    GameWorld& w = env.make(level({obj("gun", "cannon", {240, 768, 32, 32}, {{"dir", "up"}, {"delay", 1.0}, {"range", 240.0}})}));
    PlayerInput right;
    right.held[static_cast<int>(Action::MoveRight)] = true;
    right.move.x = 1;
    run(w, 60, right);
    run(w, 20);  // held in its middle, however long she waits there
    CHECK(std::abs(w.player().box.center().x - 256.0f) < 2.0f);
    CHECK(std::abs(w.player().box.center().y - 784.0f) < 2.0f);
    float top = w.player().box.y;
    for (int i = 0; i < 160; ++i) run(w, 1), top = std::min(top, w.player().box.y);  // its 1 s wait, then the shot
    CHECK(top < 768.0f - 180.0f);  // shot up its range
    run(w, 240, right);            // steered aside on the way down, not caught again
    CHECK(w.player().grounded());
    CHECK(w.player().box.x > 300.0f);
}

TEST_CASE("mechanics 2.176: a zip line carries Nova caught in the air to its end, a jump lets go") {
    World env;
    const LevelData lv = level({obj("zip", "zipline", {300, 560, 600, 140}, {{"dir", "right"}, {"speed", 260.0}})});
    GameWorld& w = env.make(lv);
    auto* zip = dynamic_cast<ZiplineEntity*>(w.entity("zip"));
    CHECK(zip != nullptr);
    if (!zip) return;
    w.player().teleportTo({400, 540});
    for (int i = 0; i < 120 && !zip->riding(0); ++i) run(w, 1);
    CHECK(zip->riding(0));
    const float x = w.player().box.x;
    run(w, 60);
    CHECK(zip->riding(0));
    CHECK(w.player().box.x > x + 100.0f);  // down the line, not falling
    CHECK(!w.player().grounded());
    run(w, 300);
    CHECK(!zip->riding(0));  // let go at its end
    CHECK(w.player().box.x > 880.0f);

    GameWorld& w2 = env.make(lv);
    auto* zip2 = dynamic_cast<ZiplineEntity*>(w2.entity("zip"));
    w2.player().teleportTo({400, 540});
    for (int i = 0; i < 120 && zip2 && !zip2->riding(0); ++i) run(w2, 1);
    run(w2, 10);
    CHECK((zip2 && zip2->riding(0)));
    PlayerInput jump;
    jump.pressed[static_cast<int>(Action::Jump)] = jump.held[static_cast<int>(Action::Jump)] = true;
    run(w2, 1, jump);
    run(w2, 2);
    CHECK((zip2 && !zip2->riding(0)));
}

TEST_CASE("mechanics 2.177: a tide raises its liquid on « open » and lowers it on « close »") {
    World env;
    GameWorld& w = env.make(level({obj("water", "liquid", {600, 700, 400, 100}, {{"kind", "water"}}),
                                   obj("tide", "tide", {560, 760, 32, 32}, {{"liquid", "water"}, {"rise", 96.0}, {"speed", 96.0}})}));
    auto* tide = dynamic_cast<TideEntity*>(w.entity("tide"));
    LevelEntity* water = w.entity("water");
    CHECK((tide && water));
    if (!(tide && water)) return;
    tide->handleAction(w, "open", Json::object());
    run(w, 150);
    CHECK(std::abs(water->box.y - 604.0f) < 0.5f);
    CHECK(std::abs(water->box.bottom() - 800.0f) < 0.5f);  // its bottom stays
    tide->handleAction(w, "close", Json::object());
    run(w, 150);
    CHECK(std::abs(water->box.y - 700.0f) < 0.5f);
}

TEST_CASE("mechanics 2.177: a balance goes down on the loaded side, carrying Nova, and levels out once left") {
    World env;
    GameWorld& w = env.make(level({obj("bal", "balance", {300, 704, 256, 96}, {{"pan", 64.0}, {"speed", 80.0}})}));
    auto* bal = dynamic_cast<BalanceEntity*>(w.entity("bal"));
    CHECK(bal != nullptr);
    if (!bal) return;
    w.player().teleportTo({332, 740});
    run(w, 120);
    CHECK(bal->offset() > 30.0f);  // the left pan went down
    CHECK(std::abs(w.player().box.bottom() - bal->pan(0).y) < 2.0f);  // with her on it
    CHECK(bal->pan(1).y < 744.0f - 30.0f);  // the right one up
    w.player().teleportTo({1000, 800});
    run(w, 120);
    CHECK(std::abs(bal->offset()) < 0.5f);
}

TEST_CASE("mechanics 2.177: a bomb lit by Nova blows up, hurts her and breaks the cracked wall") {
    World env;
    GameWorld& w = env.make(level({obj("bomb", "bomb", {400, 776, 24, 24}, {{"fuse", 2.0}, {"radius", 240.0}}),
                                   obj("wall", "cracked_wall", {600, 704, 32, 96})}));
    auto* bomb = dynamic_cast<BombEntity*>(w.entity("bomb"));
    auto* wall = dynamic_cast<CrackedWallEntity*>(w.entity("wall"));
    CHECK((bomb && wall));
    if (!(bomb && wall)) return;
    const int hp = w.player().health;
    PlayerInput right;
    right.held[static_cast<int>(Action::MoveRight)] = true;
    right.move.x = 1;
    run(w, 260, right);
    CHECK(bomb->lit());
    CHECK(!wall->broken());
    CHECK(w.player().box.right() <= 601.0f);  // the wall stops her
    run(w, 400, right);
    CHECK(wall->broken());
    CHECK(w.player().health < hp);  // too close
    CHECK(w.player().box.x > 640.0f);  // through where the wall stood
}

TEST_CASE("mechanics 2.177: a dark zone darkens the world only while Nova is inside") {
    World env;
    GameWorld& w = env.make(level({obj("dark", "dark_zone", {0, 500, 600, 300}, {{"darkness", 0.8}})}));
    auto* dark = dynamic_cast<DarkZoneEntity*>(w.entity("dark"));
    CHECK(dark != nullptr);
    if (!dark) return;
    dark->update(w, 1.0f);
    CHECK(std::abs(dark->darkness() - 0.8f) < 0.01f);
    w.player().teleportTo({1000, 800});
    dark->update(w, 1.0f);
    CHECK(dark->darkness() == 0.0f);
}

TEST_CASE("mechanics 2.179: a circuit opens its door once « need » senders are on, each counted once") {
    World env;
    GameWorld& w = env.make(level({obj("and", "circuit", {300, 600, 64, 24}, {{"need", 2}, {"targets", "door"}}),
                                   obj("door", "door", {700, 704, 32, 96})}));
    auto* c = dynamic_cast<CircuitEntity*>(w.entity("and"));
    auto* door = dynamic_cast<DoorEntity*>(w.entity("door"));
    CHECK((c && door));
    if (!(c && door)) return;
    auto by = [](const char* id) {
        Json p = Json::object();
        p["by"] = id;
        return p;
    };
    c->handleAction(w, "toggle", by("a"));
    c->handleAction(w, "open", by("a"));  // the same sender again: still one input
    CHECK(c->count() == 1);
    CHECK(!door->isOpen());
    c->handleAction(w, "open", by("b"));
    CHECK(c->lit());
    CHECK(door->isOpen());
    c->handleAction(w, "toggle", by("a"));  // lever a back off
    CHECK(!c->lit());
    CHECK(!door->isOpen());
}

TEST_CASE("mechanics 2.179: Nova lifts a crate with Interagir and throws it ahead, where it lands") {
    World env;
    GameWorld& w = env.make(level({obj("crate", "carry_block", {420, 768, 32, 32}, {{"throw", 320.0}})}));
    auto* crate = dynamic_cast<CarryBlockEntity*>(w.entity("crate"));
    CHECK(crate != nullptr);
    if (!crate) return;
    w.player().teleportTo({414, 800});
    run(w, 30);
    PlayerInput use;
    use.pressed[static_cast<int>(Action::Interact)] = use.held[static_cast<int>(Action::Interact)] = true;
    run(w, 1, use);
    CHECK(crate->carried());
    run(w, 10);
    CHECK(std::abs(crate->box.bottom() - (w.player().box.y - 2.0f)) < 1.0f);  // above her head
    PlayerInput right;
    right.held[static_cast<int>(Action::MoveRight)] = true;
    right.move.x = 1;
    run(w, 40, right);  // she walks with it: it blocks nothing
    CHECK(crate->carried());
    const float from = w.player().box.center().x;
    run(w, 30);
    run(w, 1, use);
    CHECK(!crate->carried());
    run(w, 240);
    CHECK(crate->box.x > from + 40.0f);  // thrown ahead
    CHECK(std::abs(crate->box.bottom() - 800.0f) < 1.0f);  // resting on the ground
}

TEST_CASE("mechanics 2.180: a carry crate holds a plate down, and comes back from a pit") {
    World env;
    GameWorld& w = env.make(level({obj("crate", "carry_block", {600, 768, 32, 32}),
                                   obj("plate", "pressure_plate", {590, 792, 64, 8}, {{"targets", "door"}}),
                                   obj("door", "door", {900, 704, 32, 96})}));
    auto* crate = dynamic_cast<CarryBlockEntity*>(w.entity("crate"));
    auto* door = dynamic_cast<DoorEntity*>(w.entity("door"));
    CHECK((crate && door));
    if (!(crate && door)) return;
    w.player().teleportTo({300, 800});
    run(w, 10);
    CHECK(door->isOpen());  // the crate rests on the plate
    crate->box.y = 1100.0f;  // as if thrown into a pit
    run(w, 2);
    CHECK(std::abs(crate->box.y - 768.0f) < 0.5f);  // back at its place
}

// 2.216 (simulation 37): Interagir throws the crate she carries even with another one nearer (before, it lifted that
// one on top), and Down + Interagir sets it down in front of her: a step to a branch no jump reaches (7 tiles up).
TEST_CASE("mechanics 2.216: the crate carried comes first, Down sets it down, and it is the step to a branch out of reach") {
    World env;
    GameWorld& w = env.make(level({obj("a", "carry_block", {420, 768, 32, 32}), obj("b", "carry_block", {520, 768, 32, 32}),
                                   obj("branch", "oneway", {580, 688, 96, 16})}));
    auto* a = dynamic_cast<CarryBlockEntity*>(w.entity("a"));
    auto* b = dynamic_cast<CarryBlockEntity*>(w.entity("b"));
    CHECK((a && b));
    if (!(a && b)) return;
    PlayerInput use, right, jump, downUse;
    use.pressed[static_cast<int>(Action::Interact)] = use.held[static_cast<int>(Action::Interact)] = true;
    right.held[static_cast<int>(Action::MoveRight)] = true;
    right.move.x = 1;
    jump.pressed[static_cast<int>(Action::Jump)] = jump.held[static_cast<int>(Action::Jump)] = true;
    downUse = use;
    downUse.held[static_cast<int>(Action::MoveDown)] = true;
    downUse.move.y = 1;
    PlayerInput hold = jump;
    hold.pressed[static_cast<int>(Action::Jump)] = false;

    // Without a crate the branch is out of reach: a double jump from the ground falls short (7 tiles; outremonde_garnir.py).
    auto doubleJump = [&](const PlayerInput& after, int frames) {
        run(w, 1, jump);
        run(w, 24, hold);
        run(w, 1, jump);
        run(w, frames, after);
        run(w, 60);
    };
    w.player().teleportTo({640, 800});
    run(w, 30);
    doubleJump(hold, 60);  // its top: 92 px up, the branch 112
    CHECK(w.player().box.bottom() > 790.0f);

    w.player().teleportTo({414, 800});
    run(w, 30);
    run(w, 1, use);
    CHECK(a->carried());
    run(w, 8);
    for (int i = 0; i < 200 && w.player().box.right() < b->box.x - 4.0f; ++i) run(w, 1, right);
    run(w, 30);
    CHECK(distance(b->box.center(), w.player().center()) < distance(a->box.center(), w.player().center()));  // b is nearer
    run(w, 1, use);
    CHECK(!a->carried());  // thrown, the nearer crate left where it lies
    CHECK(!b->carried());

    // Down + Interagir: b set down on the ground in front of her, under the branch.
    w.player().teleportTo({540, 800});
    run(w, 30);
    run(w, 1, use);
    CHECK(b->carried());
    run(w, 8);
    run(w, 1, downUse);
    CHECK(!b->carried());
    run(w, 30);
    CHECK(std::abs(b->box.bottom() - 800.0f) < 1.0f);
    CHECK(b->box.x > w.player().box.right());
    CHECK(b->box.x - w.player().box.right() < 4.0f);  // right in front of her, not thrown

    // On it (a full jump, then over its middle), then a double jump up to the branch (80 px from its top).
    PlayerInput up = hold;
    up.held[static_cast<int>(Action::MoveRight)] = true;
    up.move.x = 1;
    run(w, 1, jump);
    run(w, 24, hold);
    for (int i = 0; i < 60 && w.player().box.right() < b->box.x + 2.0f; ++i) run(w, 1, up);  // her drift does the rest
    run(w, 60);
    CHECK(std::abs(w.player().box.bottom() - b->box.y) < 1.0f);  // standing on the crate
    doubleJump(up, 40);
    CHECK(std::abs(w.player().box.bottom() - 688.0f) < 1.0f);  // on the branch

    // An older replay keeps the old rule: Down + Interagir throws.
    World old;
    GameWorld& v = old.make(level({obj("c", "carry_block", {420, 768, 32, 32})}));
    v.setSimulationVersion(kCarriedFirstSimulation - 1);
    auto* c = dynamic_cast<CarryBlockEntity*>(v.entity("c"));
    CHECK(c != nullptr);
    if (!c) return;
    v.player().teleportTo({414, 800});
    run(v, 30);
    run(v, 1, use);
    run(v, 8);
    const float from = v.player().box.right();
    run(v, 1, downUse);
    run(v, 240);
    CHECK(c->box.x > from + 40.0f);
}

// 2.216: « back » brings a crate home from a shorter fall than 10 tiles (the Outremonde's branches).
TEST_CASE("mechanics 2.216: a crate with « back » comes home from a fall of that many px") {
    World env;
    GameWorld& w = env.make(level({obj("crate", "carry_block", {600, 600, 32, 32}, {{"back", 48.0}}),
                                   obj("ledge", "solid", {560, 632, 96, 16})}));
    auto* crate = dynamic_cast<CarryBlockEntity*>(w.entity("crate"));
    CHECK(crate != nullptr);
    if (!crate) return;
    w.player().teleportTo({300, 800});
    run(w, 10);
    CHECK(std::abs(crate->box.y - 600.0f) < 0.5f);  // resting on its ledge
    crate->box.y = 740.0f;  // knocked off, onto the floor below (more than 48 px down)
    run(w, 2);
    CHECK(crate->box.y > 700.0f);  // 2.229 (simulation 43): never undone mid-air
    run(w, 60);
    CHECK(std::abs(crate->box.y - 600.0f) < 0.5f);  // home once it rests below

    // An older replay keeps the old rule: home as soon as it passes the mark, mid-air.
    World old;
    GameWorld& v = old.make(level({obj("crate", "carry_block", {600, 600, 32, 32}, {{"back", 48.0}}),
                                   obj("ledge", "solid", {560, 632, 96, 16})}));
    v.setSimulationVersion(kCrateRideSimulation - 1);
    auto* c = dynamic_cast<CarryBlockEntity*>(v.entity("crate"));
    CHECK(c != nullptr);
    if (!c) return;
    v.player().teleportTo({300, 800});
    run(v, 10);
    c->box.y = 740.0f;
    run(v, 2);
    CHECK(std::abs(c->box.y - 600.0f) < 0.5f);
}

// 2.229 (simulation 43): what made the crates look broken. A thrown crate that met her head stopped dead in the air
// over her, a crate on a moving platform stayed behind (and went through it when it rose), a throw under a branch
// started inside it.
TEST_CASE("mechanics 2.229: a throw goes on over her head, under a roof it leaves in front, crates ride the moving platforms") {
    PlayerInput use, jump;
    use.pressed[static_cast<int>(Action::Interact)] = use.held[static_cast<int>(Action::Interact)] = true;
    jump.pressed[static_cast<int>(Action::Jump)] = jump.held[static_cast<int>(Action::Jump)] = true;
    PlayerInput hold = jump;
    hold.pressed[static_cast<int>(Action::Jump)] = false;
    for (int wait = 0; wait <= 12; wait += 3) {  // thrown, then a jump right under it, a little later each time
        World env;
        GameWorld& w = env.make(level({obj("crate", "carry_block", {420, 768, 32, 32})}));
        auto* crate = dynamic_cast<CarryBlockEntity*>(w.entity("crate"));
        CHECK(crate != nullptr);
        if (!crate) return;
        w.player().teleportTo({414, 800});
        run(w, 30);
        run(w, 1, use);
        CHECK(crate->carried());
        run(w, 8);
        const float from = w.player().box.center().x;
        run(w, 1, use);
        CHECK(!crate->carried());
        CHECK(!crate->box.intersects(w.player().box));
        run(w, wait);
        run(w, 1, jump);
        run(w, 30, hold);
        run(w, 240);
        CHECK(crate->box.x > from + 40.0f);  // ahead, never left hanging over her
        CHECK(std::abs(crate->box.bottom() - 800.0f) < 1.0f);
    }
    {
        World env;
        GameWorld& w = env.make(level({obj("crate", "carry_block", {420, 768, 32, 32})}));
        auto* crate = dynamic_cast<CarryBlockEntity*>(w.entity("crate"));
        CHECK(crate != nullptr);
        if (!crate) return;
        w.player().teleportTo({414, 800});
        run(w, 30);
        run(w, 1, use);
        run(w, 8);
        const Rect p = w.player().box;
        const Rect roof{p.x - 12.0f, p.y - 20.0f, p.w + 13.0f, 12.0f};  // over her head only, not in front of her
        w.physics().add(roof, ColliderKind::Solid);
        CHECK(crate->box.intersects(roof));  // carried, it passes through what is over her
        run(w, 1, use);
        CHECK(!crate->carried());
        CHECK(!crate->box.intersects(roof));  // it leaves from in front of her
        CHECK(crate->box.x >= p.right());
        run(w, 240);
        CHECK(std::abs(crate->box.bottom() - 800.0f) < 1.0f);

    }
    {
        World env;
        GameWorld& w = env.make(level({obj("mp", "moving_platform", {600, 700, 96, 16}, {{"dx", 128}, {"speed", 60}, {"wait", 0.0}}),
                                       obj("crate", "carry_block", {632, 668, 32, 32}),
                                       obj("lift", "moving_platform", {1200, 760, 96, 16}, {{"dx", 0}, {"dy", -160}, {"speed", 60}, {"wait", 0.0}}),
                                       obj("box", "push_block", {1232, 728, 32, 32})}));
        auto* crate = dynamic_cast<CarryBlockEntity*>(w.entity("crate"));
        auto* mp = dynamic_cast<MovingPlatformEntity*>(w.entity("mp"));
        auto* lift = dynamic_cast<MovingPlatformEntity*>(w.entity("lift"));
        LevelEntity* box = w.entity("box");
        CHECK((crate && mp && lift && box));
        if (!(crate && mp && lift && box)) return;
        w.player().teleportTo({200, 800});
        run(w, 2);
        const float dx = crate->box.x - mp->box.x;
        run(w, 90);
        CHECK(mp->box.x > 630.0f);  // it moved
        CHECK(std::abs((crate->box.x - mp->box.x) - dx) < 1.0f);  // the crate with it
        CHECK(std::abs(crate->box.bottom() - mp->box.y) < 0.5f);
        CHECK(lift->box.y < 730.0f);  // it rose (60 px/s: about 46 px)
        CHECK(std::abs(box->box.bottom() - lift->box.y) < 0.5f);  // the push block lifted, not gone through it
    }
}

// 2.230 (simulation 44): Nova on a crate a moving platform carries stayed behind (and a rising one went up through
// her); a crate thrown in the water sank to the bottom.
TEST_CASE("mechanics 2.230: Nova rides a crate the platforms carry, a crate floats in water") {
    for (int version : {kCrateRiderSimulation, kCrateRiderSimulation - 1}) {
        World env;
        GameWorld& w = env.make(level({obj("mp", "moving_platform", {600, 700, 96, 16}, {{"dx", 128}, {"speed", 60}, {"wait", 0.0}}),
                                       obj("crate", "carry_block", {632, 668, 32, 32}),
                                       obj("lift", "moving_platform", {1200, 760, 96, 16}, {{"dx", 0}, {"dy", -160}, {"speed", 60}, {"wait", 0.0}}),
                                       obj("box", "push_block", {1232, 728, 32, 32})}));
        w.setSimulationVersion(version);
        LevelEntity* crate = w.entity("crate");
        LevelEntity* box = w.entity("box");
        CHECK((crate && box));
        if (!(crate && box)) return;
        w.player().teleportTo({648, 668});
        run(w, 4);
        CHECK(std::abs(w.player().box.bottom() - crate->box.y) < 0.5f);  // on the crate
        const float dx = w.player().box.x - crate->box.x;
        run(w, 90);
        if (version >= kCrateRiderSimulation) {
            CHECK(std::abs((w.player().box.x - crate->box.x) - dx) < 1.0f);  // with it
            CHECK(std::abs(w.player().box.bottom() - crate->box.y) < 0.5f);
        } else {
            CHECK(std::abs((w.player().box.x - crate->box.x) - dx) > 20.0f);  // an older replay: she stays behind
        }
        if (version < kCrateRiderSimulation) continue;
        w.player().teleportTo({1248, box->box.y});
        run(w, 4);
        const float y = w.player().box.bottom();
        run(w, 60);
        CHECK(box->box.y < y - 20.0f);  // the lift rose
        CHECK(std::abs(w.player().box.bottom() - box->box.y) < 0.5f);  // she on the block, never inside it
    }
    // In water it floats, its top third out; « float » off, in lava, or an older replay: it sinks to the bottom.
    struct Case { const char* kind; bool floats; int version; bool expect; };
    for (const Case c : {Case{"water", true, kCrateRiderSimulation, true}, Case{"icewater", true, kCrateRiderSimulation, true},
                         Case{"water", false, kCrateRiderSimulation, false}, Case{"lava", true, kCrateRiderSimulation, false},
                         Case{"water", true, kCrateRiderSimulation - 1, false}}) {
        World env;
        GameWorld& w = env.make(level({obj("pool", "liquid", {800, 640, 256, 160}, {{"kind", c.kind}}),
                                       obj("crate", "carry_block", {900, 520, 32, 32}, {{"float", c.floats}, {"back", 400.0}})}));
        w.setSimulationVersion(c.version);
        LevelEntity* crate = w.entity("crate");
        CHECK(crate != nullptr);
        if (!crate) return;
        w.player().teleportTo({300, 800});
        run(w, 480);
        if (c.expect) CHECK(std::abs(crate->box.y - (640.0f - 32.0f / 3.0f)) < 1.0f);
        else CHECK(std::abs(crate->box.bottom() - 800.0f) < 1.0f);
        const float y = crate->box.y;
        run(w, 60);
        CHECK(std::abs(crate->box.y - y) < 0.5f);  // at rest
    }
}

// 2.180: the enemies beaten count only the level's own (its « enemy » objects), each once: a creature
// born of another (a slime's halves, a summoner's) or one back after a respawn never passes the total.
TEST_CASE("kills 2.180: only the level's enemies count, each once (never 52/45)") {
    World env;
    GameWorld& w = env.make(level({obj("foe", "enemy", {1400, 770, 18, 12}, {{"enemy", "glowmite"}})}));
    run(w, 2);
    CHECK(w.stats().totalEnemies == 1);
    auto foe = [&]() -> Enemy* {
        for (const auto& e : w.enemies())
            if (e->objectId() == "foe" && e->alive()) return e.get();
        return nullptr;
    };
    Enemy* e = foe();
    CHECK(e != nullptr);
    if (!e) return;
    e->kill(w);
    run(w, 2);
    CHECK(w.stats().kills == 1);
    if (Enemy* born = w.spawnEnemy("glowmite", {1300, 782}, false)) born->kill(w);  // born of another: not counted
    run(w, 2);
    CHECK(w.stats().kills == 1);
    auto* spawn = dynamic_cast<EnemySpawnEntity*>(w.entity("foe"));
    CHECK(spawn != nullptr);
    if (!spawn) return;
    spawn->respawn(w, false);  // back after a death: already counted
    if (Enemy* again = foe()) again->kill(w);
    run(w, 2);
    CHECK(w.stats().kills == 1);
}

// 2.181 textures: every frame the mechanics draw is in sprites/objects/mechanics.json (made by
// tools/assetgen/environment/mechanics_art.py), inside its sheet.
TEST_CASE("mechanics textures: every frame drawn is in the sheet") {
    World env;
    auto j = env.res.json("sprites/objects/mechanics.json");
    CHECK(j.has_value());
    if (!j) return;
    const Json& f = (*j)["frames"];
    std::vector<std::string> names = {"bomb", "bomb_lit", "circuit_off", "circuit_on", "switch_red", "switch_blue", "cannon_base",
                                      "cannon_barrel", "rim", "glyph_color", "glyph_beat", "glyph_boost", "glyph_key", "gate_top",
                                      "gate_bot", "pulley", "portal"};
    for (const char* base : {"crate", "carry", "panel", "ice", "vanish", "gate_mid"})
        for (int i = 0; i < 3; ++i) names.push_back(base + std::to_string(i));
    for (int i = 0; i < 4; ++i) names.push_back("crack" + std::to_string(i));
    for (const auto& n : names) {
        const bool ok = f.contains(n) && f[n].is_array() && f[n].size() == 4 && f[n][0].get<int>() + f[n][2].get<int>() <= 256;
        if (!ok) std::printf("  image absente : %s\n", n.c_str());
        CHECK(ok);
    }
}

TEST_CASE("mechanics 2.218: a boss's carapace is bared by a lever on a timer, covered again when the last one ends") {
    World env;
    GameWorld& w = env.make(level({obj("boss", "enemy", {600, 700, 58, 66}, {{"enemy", "aieule_racine"}, {"boss", true}, {"armor", true}}),
                                   obj("a", "lever", {300, 768, 24, 32}, {{"duration", 2.0}, {"targets", "boss"}}),
                                   obj("b", "lever", {400, 768, 24, 32}, {{"duration", 3.0}, {"targets", "boss"}})}));
    run(w, 10);
    auto* spawn = dynamic_cast<EnemySpawnEntity*>(w.entity("boss"));
    auto* a = dynamic_cast<LeverEntity*>(w.entity("a"));
    auto* b = dynamic_cast<LeverEntity*>(w.entity("b"));
    CHECK(spawn && a && b);
    if (!(spawn && a && b) || !spawn->enemy(w)) return;
    DamageInfo hit;
    hit.fromPlayer = true;
    hit.amount = 1.0f;
    Enemy* e = spawn->enemy(w);
    CHECK(e->raidGuarded());
    const float full = e->hpRatio();
    e->takeDamage(w, hit);
    CHECK(e->hpRatio() == full);  // nothing hurts it
    a->interact(w);
    run(w, 2);
    CHECK(!e->raidGuarded());
    CHECK(spawn->bareLeft(w) > 1.9f);
    e->takeDamage(w, hit);
    CHECK(e->hpRatio() < full);
    run(w, 60);  // 0.5 s
    b->interact(w);
    run(w, 200);  // a has ended, b runs on
    CHECK(!e->raidGuarded());
    run(w, 200);  // b has ended too
    CHECK(e->raidGuarded());
    CHECK(spawn->bareLeft(w) == 0.0f);
    spawn->respawn(w, false);  // back after a death: covered, as the levers leave it
    CHECK(spawn->enemy(w) && spawn->enemy(w)->raidGuarded());
}

TEST_CASE("mechanics 2.218: without « armor », a lever aimed at an enemy changes nothing") {
    World env;
    GameWorld& w = env.make(level({obj("boss", "enemy", {600, 700, 58, 66}, {{"enemy", "aieule_racine"}, {"boss", true}}),
                                   obj("a", "lever", {300, 768, 24, 32}, {{"duration", 2.0}, {"targets", "boss"}})}));
    run(w, 10);
    auto* spawn = dynamic_cast<EnemySpawnEntity*>(w.entity("boss"));
    auto* a = dynamic_cast<LeverEntity*>(w.entity("a"));
    CHECK(spawn && a && spawn->enemy(w));
    if (!(spawn && a && spawn->enemy(w))) return;
    CHECK(!spawn->enemy(w)->raidGuarded());
    a->interact(w);
    run(w, 2);
    CHECK(!spawn->enemy(w)->raidGuarded());
}

TEST_CASE("mechanics 2.221: a switch of a group swaps its own blocks; a green passage is there while its timed lever runs") {
    World env;
    GameWorld& w = env.make(level({obj("a", "color_block", {400, 600, 32, 32}, {{"group", "g1"}}),
                                   obj("b", "color_block", {500, 600, 32, 32}, {{"group", "g2"}}),
                                   obj("sw1", "color_switch", {900, 770, 24, 24}, {{"group", "g1"}}),
                                   obj("all", "color_switch", {1000, 770, 24, 24}),
                                   obj("p", "color_block", {700, 600, 32, 32}, {{"color", "green"}}),
                                   obj("lv", "lever", {200, 784, 16, 16}, {{"targets", "p"}, {"oneShot", false}, {"duration", 1.0}})}));
    run(w, 2);
    auto* a = dynamic_cast<ColorBlockEntity*>(w.entity("a"));
    auto* b = dynamic_cast<ColorBlockEntity*>(w.entity("b"));
    auto* p = dynamic_cast<ColorBlockEntity*>(w.entity("p"));
    auto* lv = dynamic_cast<LeverEntity*>(w.entity("lv"));
    CHECK(a && b && p && lv);
    if (!(a && b && p && lv)) return;
    CHECK(a->solid() && b->solid());
    CHECK(w.entity("sw1")->handleAction(w, "toggle", {}));
    run(w, 2);
    CHECK(!a->solid());
    CHECK(b->solid());  // another group
    CHECK(!p->solid());  // a passage: neither red nor blue, off at the start
    CHECK(w.entity("all")->handleAction(w, "toggle", {}));  // no group: the whole level, as before 2.221
    run(w, 2);
    CHECK(!b->solid());
    lv->interact(w);
    run(w, 2);
    CHECK(p->solid());
    run(w, 130);  // its second ran out
    CHECK(!p->solid());
}
