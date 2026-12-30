// Simulation 50 (La Forge noyée): the lava suit (game/player/LavaSuit.h): « lava_suit » in a level, « combinaison » in
// L'Outremonde (data/outremonde/objets.json, Etat::combinaison).

#include <cmath>
#include <memory>
#include <string>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/CrusherEntity.h"
#include "game/levels/LevelAnalyzer.h"
#include "game/levels/ObjectTypes.h"
#include "game/outremonde/Objets.h"
#include "game/outremonde/Partie.h"
#include "game/player/LavaSuit.h"
#include "game/player/Player.h"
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

LevelObject obj(const char* id, const char* type, Rect r, Json props = Json::object()) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = type == std::string("solid") ? "terrain" : "gameplay";
    o.rect = r;
    o.props = std::move(props);
    return o;
}

/// A pool of lava 10 tiles deep sunk in the ground (y 800), held by solid banks, and more objects.
LevelData pool(std::vector<LevelObject> more = {}) {
    LevelData l = LevelData::makeEmpty("test_lava_suit", "Test", "pyralis");
    l.intro.steps.clear();
    l.objects.push_back(obj("l", "solid", {400, 640, 32, 160}));
    l.objects.push_back(obj("r", "solid", {800, 640, 32, 160}));
    l.objects.push_back(obj("lava", "liquid", {432, 640, 368, 160}, {{"kind", "lava"}}));
    for (auto& o : more) l.objects.push_back(std::move(o));
    return l;
}

void run(GameWorld& w, int frames, PlayerInput in = {}) {
    for (int i = 0; i < frames; ++i) w.fixedUpdate(in, kDt);
}
}  // namespace

TEST_CASE("lava suit: without it the lava kills at once, as it always did") {
    World env;
    GameWorld& w = env.make(pool());
    CHECK(!w.player().lavaSuit);
    w.player().teleportTo({600, 800});
    run(w, 10);
    CHECK(w.stats().deaths == 1);
}

TEST_CASE("lava suit: picked up in a level, Nova swims in the lava while its reserve lasts, then burns") {
    World env;
    GameWorld& w = env.make(pool({obj("suit", "lava_suit", {288, 770, 24, 24})}));
    w.player().teleportTo({300, 800});
    run(w, 4);
    CHECK(w.player().lavaSuit);
    CHECK(w.entity("suit") == nullptr);  // taken
    CHECK(w.player().lavaReserve() == kLavaReserve);
    w.player().teleportTo({600, 800});
    run(w, 120 * 4);  // 4 s in the lava: alive, swimming
    CHECK(w.player().alive());
    CHECK(w.player().inWater);
    CHECK(w.player().inLava);
    CHECK(w.stats().deaths == 0);
    CHECK(std::abs(w.player().lavaReserve() - (kLavaReserve - 4.0f)) < 0.05f);
    // Holding Jump she rises to the surface, as in water.
    PlayerInput up;
    up.held[static_cast<int>(Action::Jump)] = true;
    const float y = w.player().box.y;
    run(w, 30, up);
    CHECK(w.player().box.y < y - 4.0f);
    // Out of it (on the bank), the reserve fills again, twice as fast as it empties.
    w.player().teleportTo({300, 800});
    run(w, 120);
    CHECK(!w.player().inLava);
    CHECK(std::abs(w.player().lavaReserve() - std::min(kLavaReserve, kLavaReserve - 4.25f + 2.0f * kLavaRefill * 0.5f)) < 0.3f);
    run(w, 120 * 4);
    CHECK(w.player().lavaReserve() == kLavaReserve);
    // Back in until it is spent: the lava burns her.
    w.player().teleportTo({600, 800});
    run(w, static_cast<int>(120 * (kLavaReserve + 0.5f)));
    CHECK(w.stats().deaths == 1);
}

TEST_CASE("lava suit: a crusher works under the lava too (a suited Nova crushed against the pool's floor)") {
    World env;
    GameWorld& w = env.make(pool({obj("c", "crusher", {568, 660, 64, 48}, {{"dy", 92}, {"rest", 1.0}, {"warn", 0.2}, {"slamSpeed", 400}})}));
    w.player().lavaSuit = true;
    w.player().teleportTo({600, 800});
    run(w, 30);
    CHECK(w.player().alive());
    CHECK(w.player().inLava);
    run(w, 150);
    CHECK(w.stats().deaths == 1);  // the block, long before the reserve (8 s) is spent
    CHECK(w.player().lavaReserve() > 0.0f);
}

TEST_CASE("lava suit: the object of L'Outremonde — worn at once and kept for good by the save, never in the bag") {
    using namespace cosmic::outremonde;
    const Catalogue& cat = Catalogue::jeu();
    const Objet* o = cat.objet("combinaison");
    CHECK(o != nullptr);
    if (!o) return;
    CHECK(o->pret);
    CHECK(o->pile == 1);
    CHECK(o->usage.empty());
    // The save: the key « combinaison », only when found.
    Etat e;
    CHECK(!e.toJson().contains("combinaison"));
    e.combinaison = true;
    const Json j = e.toJson();
    CHECK(j.value("combinaison", false));
    CHECK(Etat::fromJson(j, 0).combinaison);
    CHECK(!Etat::fromJson(Json{{"combinaison", "oui"}}, 0).combinaison);  // a damaged key gives nothing
    // Given (a chest, an « om_objet »): worn at once, nothing in the bag; a visit starting from that save wears it.
    World env;
    GameWorld& w = env.make(pool());
    Partie p(cat);
    CHECK(p.donner(w, "combinaison", 1) == 0);
    CHECK(p.etat.combinaison);
    CHECK(w.player().lavaSuit);
    CHECK(p.etat.sac.compte("combinaison") == 0);
    World env2;
    GameWorld& w2 = env2.make(pool());
    Partie q(cat);
    q.etat = Etat::fromJson(j, 0);
    q.demarrer(w2, 0);
    CHECK(w2.player().lavaSuit);
}

TEST_CASE("lava suit: deterministic (two runs, the same digest at every step), its type in the editors") {
    auto make = [](World& env, bool suit) -> GameWorld& {
        GameWorld& g = env.make(pool());
        g.player().lavaSuit = suit;
        return g;
    };
    World a, b;
    GameWorld& wa = make(a, true);
    GameWorld& wb = make(b, true);
    PlayerInput right;
    right.held[static_cast<int>(Action::MoveRight)] = true;
    right.move.x = 1;
    bool same = true;
    for (int i = 0; i < 600; ++i) {
        const PlayerInput in = i > 60 && i < 400 ? right : PlayerInput{};
        wa.fixedUpdate(in, kDt);
        wb.fixedUpdate(in, kDt);
        if (simulationStateHash(wa) != simulationStateHash(wb)) same = false;
    }
    CHECK(same);
    const ObjectTypeInfo* t = ObjectTypes::find("lava_suit");
    CHECK(t != nullptr);
    if (t) CHECK(t->category == ObjCategory::Gameplay);
}

TEST_CASE("lava suit: a room drowned in lava, wall to wall and floor to ceiling (held on every side), is swum through") {
    World env;
    // A room 20 tiles wide and 10 deep, under a ceiling, filled with lava: walls, floor and ceiling hold it.
    LevelData l = LevelData::makeEmpty("test_lava_room", "Test", "pyralis");
    l.intro.steps.clear();
    l.objects.push_back(obj("ceil", "solid", {368, 448, 704, 32}));
    l.objects.push_back(obj("wl", "solid", {368, 480, 32, 320}));
    l.objects.push_back(obj("wr", "solid", {1040, 480, 32, 320}));
    l.objects.push_back(obj("lava", "liquid", {400, 480, 640, 320}, {{"kind", "lava"}}));
    GameWorld& w = env.make(l);
    w.player().lavaSuit = true;
    w.player().teleportTo({440, 800});
    PlayerInput right;
    right.held[static_cast<int>(Action::MoveRight)] = true;
    right.move.x = 1;
    run(w, 120 * 3, right);  // 3 s along its floor
    CHECK(w.player().alive());
    CHECK(w.player().inLava);
    CHECK(w.player().box.x > 600.0f);
    // Up to its ceiling and back: the lava is everywhere, the reserve the only limit.
    PlayerInput up;
    up.held[static_cast<int>(Action::Jump)] = true;
    up.held[static_cast<int>(Action::MoveUp)] = true;
    up.move.y = -1;
    const float floorY = w.player().box.y;
    run(w, 240, up);
    CHECK(w.player().box.y < floorY - 60.0f);
    CHECK(w.player().inLava);
    CHECK(w.stats().deaths == 0);
    run(w, static_cast<int>(120 * kLavaReserve));
    CHECK(w.stats().deaths == 1);
}

TEST_CASE("lava suit: the ember lantern of L'Outremonde — kept for good, never in the bag; display only") {
    using namespace cosmic::outremonde;
    const Catalogue& cat = Catalogue::jeu();
    const Objet* o = cat.objet("lanterne_braise");
    CHECK(o != nullptr);
    if (!o) return;
    CHECK(o->pile == 1);
    CHECK(Partie::portee("lanterne_braise"));
    CHECK(Partie::portee("combinaison"));
    CHECK(!Partie::portee("lanterne"));  // the Cartographe's lantern goes in the bag, as before
    Etat e;
    CHECK(!e.toJson().contains("lanterneBraise"));
    e.lanterneBraise = true;
    const Json j = e.toJson();
    CHECK(Etat::fromJson(j, 0).lanterneBraise);
    World env;
    GameWorld& w = env.make(pool());
    Partie p(cat);
    CHECK(p.donner(w, "lanterne_braise", 1) == 0);
    CHECK(p.etat.lanterneBraise);
    CHECK(w.player().lanterneBraise);
    CHECK(p.etat.sac.compte("lanterne_braise") == 0);
    // Display only: the same run with and without it gives the same digest at every step.
    World a, b;
    GameWorld& wa = a.make(pool());
    GameWorld& wb = b.make(pool());
    wa.player().lavaSuit = wb.player().lavaSuit = true;
    wa.player().lanterneBraise = true;
    wa.player().teleportTo({600, 800});
    wb.player().teleportTo({600, 800});
    bool same = true;
    for (int i = 0; i < 240; ++i) {
        wa.fixedUpdate({}, kDt);
        wb.fixedUpdate({}, kDt);
        same = same && simulationStateHash(wa) == simulationStateHash(wb);
    }
    CHECK(same);
    World env2;
    GameWorld& w2 = env2.make(pool());
    Partie q(cat);
    q.etat = Etat::fromJson(j, 0);
    q.demarrer(w2, 0);
    CHECK(w2.player().lanterneBraise);
}

TEST_CASE("lava suit: the level analyzer swims the lava with the suit (a pickup, or worn from the start), never without") {
    World env;
    // The lava pool of pool(), and a wall from the top of the level down into the lava: the only way on is under it.
    auto cut = [](std::vector<LevelObject> more) {
        LevelData l = pool(std::move(more));
        l.objects.push_back(obj("wall", "solid", {600, 0, 40, 700}));
        return l;
    };
    const LevelData without = cut({});
    CHECK(!analyzeLevel(without, env.content).reachable);
    // The suit lying on the bank before the pool: the analyzer counts it as a power.
    CHECK(analyzeLevel(cut({obj("suit", "lava_suit", {288, 770, 24, 24})}), env.content).reachable);
    // Worn from the start (L'Outremonde: the « combinaison » found): through extraPowers.
    LevelAnalyzerOptions worn;
    worn.extraPowers = {kLavaSuitPower};
    CHECK(analyzeLevel(without, env.content, worn).reachable);
    // A pool of acid stays deadly, suit or not.
    LevelData acid = without;
    for (auto& o : acid.objects)
        if (o.id == "lava") o.props["kind"] = "acid";
    CHECK(!analyzeLevel(acid, env.content, worn).reachable);
}

namespace {
/// A wide pool of lava (432..2000) between two banks; `ceiling` > 0: a rock hangs into the lava over that much of it,
/// so that the way on is a crossing that long under the lava.
LevelData widePool(float ceiling, std::vector<LevelObject> more = {}) {
    LevelData l = LevelData::makeEmpty("test_lava_wide", "Test", "pyralis");
    l.intro.steps.clear();
    l.objects.push_back(obj("l", "solid", {400, 640, 32, 160}));
    l.objects.push_back(obj("r", "solid", {2000, 640, 32, 160}));
    l.objects.push_back(obj("lava", "liquid", {432, 640, 1568, 160}, {{"kind", "lava"}}));
    if (ceiling > 0.0f) l.objects.push_back(obj("rock", "solid", {480, 0, ceiling, 700}));
    for (auto& o : more) l.objects.push_back(std::move(o));
    return l;
}
}  // namespace

TEST_CASE("lava suit: the level analyzer follows its 8 s reserve, and floats on the lava with the Scorielle") {
    World env;
    LevelAnalyzerOptions suit;
    suit.extraPowers = {kLavaSuitPower};
    // Nothing but the pool: too wide to jump, deadly without the suit or the mount, as before.
    CHECK(!analyzeLevel(widePool(0.0f), env.content).reachable);
    // A crossing under the lava shorter than the reserve swims (90 px/s × 8 s = 720 px): it passes.
    CHECK(analyzeLevel(widePool(480.0f), env.content, suit).reachable);
    // Twice as long: the reserve runs out on the way, no route.
    CHECK(!analyzeLevel(widePool(1400.0f), env.content, suit).reachable);
    // The Scorielle on the bank: the top of the pool carries her mount; she floats over it, no suit needed.
    CHECK(analyzeLevel(widePool(0.0f, {obj("ray", "enemy", {300, 768, 36, 32}, {{"enemy", "scorielle"}})}), env.content).reachable);
    LevelAnalyzerOptions ridden;
    ridden.extraPowers = {kLavaMountPower};
    CHECK(analyzeLevel(widePool(0.0f), env.content, ridden).reachable);
    // The mount floats, it does not dive: the long crossing under the rock stays closed to it.
    CHECK(!analyzeLevel(widePool(1400.0f), env.content, ridden).reachable);
    // Another creature on the bank changes nothing.
    CHECK(!analyzeLevel(widePool(0.0f, {obj("mite", "enemy", {300, 768, 24, 24}, {{"enemy", "glowmite"}})}), env.content).reachable);
}
