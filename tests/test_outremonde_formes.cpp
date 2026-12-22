// L'Outremonde, étape 3 (docs/OUTREMONDE.md « Les formes de Nova »): the wheel of the forms driven by the recorded
// inputs, the Mini form (its size, its jump, what a blow costs it, what it passes), the Foreuse form (soft earth), what
// the save keeps, and the passages the generator lays for them in the world.

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <set>

#include "engine/audio/AudioSystem.h"
#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/input/InputTypes.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/Damage.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/levels/LevelAnalyzer.h"
#include "game/levels/ObjectTypes.h"
#include "game/outremonde/Formes.h"
#include "game/outremonde/FormesEntities.h"
#include "game/outremonde/FormesMonde.h"
#include "game/outremonde/Outremonde.h"
#include "tests/TestFramework.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/OutremondeFormes.h"

using namespace cosmic;
using outremonde::Forme;
using outremonde::formeBit;
using outremonde::FormesSave;
using outremonde::Layout;
using outremonde::Save;

namespace {
constexpr float kDt = 1.0f / 120.0f;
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
    GameWorld& make(const LevelData& level, WorldMode mode = WorldMode::Arena) {
        WorldServices s{res, audio, content, nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, mode);
        w->load(level);
        return *w;
    }
};

LevelObject obj(const char* id, const char* type, Rect r, Json props = Json::object()) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = type == std::string("solid") ? "terrain" : "gameplay";
    o.rect = r;
    o.props = std::move(props);
    return o;
}

/// A flat floor at y = 800 (LevelData::makeEmpty), Nova at x = 160, plus `objs`.
LevelData level(std::vector<LevelObject> objs = {}) {
    LevelData l = LevelData::makeEmpty("test_formes", "Test", "sylvanox");
    l.intro.steps.clear();
    for (auto& o : objs) l.objects.push_back(std::move(o));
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

/// The wheel as a player uses it: Form held, a direction, Form let go.
void wheel(GameWorld& w, int mx, int my) {
    stepWorld(w, frame(0, 0, kForm, kForm), kDt);
    run(w, 6, frame(mx, my, kForm));
    stepWorld(w, frame(0, 0, 0, 0, kForm), kDt);
}

/// How high she rises from the floor with a full jump (px).
float jumpRise(GameWorld& w) {
    run(w, 60);
    const float floor = w.player().box.bottom();
    const uint32_t jump = 1u << static_cast<int>(Action::Jump);
    float top = floor;
    stepWorld(w, frame(0, 0, jump, jump), kDt);
    for (int i = 0; i < 150; ++i) {
        stepWorld(w, frame(0, 0, jump), kDt);
        top = std::min(top, w.player().box.bottom());
    }
    return floor - top;
}

ContentDatabase& content() {
    static ContentDatabase c;
    static bool loaded = false;
    if (!loaded) {
        c.reload();
        loaded = true;
    }
    return c;
}

LevelData outremondeLevel() {
    std::string err;
    auto l = outremonde::loadLevel(&err);
    if (!l) std::printf("  Outremonde illisible : %s\n", err.c_str());
    CHECK(l.has_value());
    return l ? *l : LevelData{};
}

struct Passage {
    std::string kind;
    Vec2 mouth;
    int dir = 0;
    Rect rect;
};
std::vector<Passage> passages(const LevelData& l) {
    std::vector<Passage> out;
    const Json list = jfield(jfield(l.metadata, "outremonde"), "passages");
    if (!list.is_array()) return out;
    for (const Json& p : list) {
        const Json m = jfield(p, "mouth"), r = jfield(p, "rect");
        if (jstr(p, "forme") != "mini" || !m.is_array() || m.size() != 2 || !r.is_array() || r.size() != 4) continue;
        out.push_back({jstr(p, "kind"), {m[0].get<float>(), m[1].get<float>()}, jget<int>(p, "dir", 0),
                       {r[0].get<float>(), r[1].get<float>(), r[2].get<float>(), r[3].get<float>()}});
    }
    return out;
}
}  // namespace

TEST_CASE("formes: the save keeps the forms won and the current one; an absent or damaged key is the start") {
    FormesSave s;
    s.owned = formeBit(Forme::Mini);
    s.current = Forme::Mini;
    CHECK(FormesSave::fromJson(Json::parse(s.toJson().dump())) == s);
    CHECK(s.toJson().dump() == R"({"current":"mini","owned":["mini"]})");
    // Absent, of another type, naming a form unknown or not playable yet, a current form not owned: the start.
    CHECK(FormesSave::fromJson(Json()) == FormesSave{});
    CHECK(FormesSave::fromJson(Json::array()) == FormesSave{});
    CHECK(FormesSave::fromJson(Json::parse(R"({"owned":"mini","current":7})")) == FormesSave{});
    CHECK(FormesSave::fromJson(Json::parse(R"({"owned":["dragon","boule",3],"current":"boule"})")) == FormesSave{});
    const FormesSave mixed = FormesSave::fromJson(Json::parse(R"({"owned":["mini","dragon"],"current":"foreuse"})"));
    CHECK(mixed.owned == formeBit(Forme::Mini));
    CHECK(mixed.current == Forme::Nova);

    // In the Outremonde's save: a file written before the forms reads as before, and keeps everything else.
    Save old;
    old.visited = {"seuil"};
    old.taken = {"fragment_1_2"};
    Json j = old.toJson();
    CHECK(!j.contains("formes"));  // nothing won: nothing written
    CHECK(Save::fromJson(j).formes == FormesSave{});
    Save now = old;
    now.formes = s;
    const Save back = Save::fromJson(Json::parse(now.toJson().dump()));
    CHECK(back.formes == s);
    CHECK(back.visited == old.visited);
    CHECK(back.taken == old.taken);
    j = now.toJson();
    j["formes"] = "cassé";
    CHECK(Save::fromJson(j).formes == FormesSave{});
    CHECK(Save::fromJson(j).taken == old.taken);
}

TEST_CASE("formes: the Form command — its own recorded bit, its key and button, older settings files") {
    // The recorded actions are what they were (the relay refuses any bit past them): the wheel is one bit more.
    CHECK(InputFrame::kActions == 21);
    CHECK(InputFrame::kFormBit == 21);
    PlayerInput in;
    in.held[static_cast<int>(Action::Form)] = in.pressed[static_cast<int>(Action::Form)] = true;
    in.held[static_cast<int>(Action::Jump)] = true;
    const InputFrame plain = InputFrame::fromPlayerInput(in);  // every game but the Outremonde
    CHECK((plain.held & kForm) == 0);
    CHECK((plain.pressed & kForm) == 0);
    const InputFrame with = plain.withForm(in);
    CHECK((with.held & kForm) != 0);
    CHECK((with.pressed & kForm) != 0);
    CHECK((with.held & ~kForm) == plain.held);
    CHECK(with.toPlayerInput().isHeld(Action::Form));
    CHECK(with.toPlayerInput().isPressed(Action::Form));
    CHECK(with.toPlayerInput().isHeld(Action::Jump));
    CHECK(!plain.toPlayerInput().isHeld(Action::Form));

    // Rebindable, in the Outremonde's commands; C and L3 by default.
    CHECK(actionIsRebindable(Action::Form));
    CHECK(std::string(actionId(Action::Form)) == "form");
    CHECK(actionFromId("form") == Action::Form);
    CHECK((actionScope(Action::Form) & kScopeOutremonde) != 0);
    CHECK((actionScope(Action::Form) & kScopeRun) == 0);  // never a command of the campaign
    const InputBindings d = InputBindings::defaults();
    CHECK(d.keyOf(Action::Form) == SDL_SCANCODE_C);
    CHECK(d.padOf(Action::Form) == PadBinding::button(SDL_GAMEPAD_BUTTON_LEFT_STICK));
    CHECK(d.keyConflicts(Action::Form, SDL_SCANCODE_C).empty());
    CHECK(d.padConflicts(Action::Form, d.padOf(Action::Form)).empty());

    // A settings file written before it: its default key; and none when a command read with it has that key.
    Json file = d.toJson();
    file["keyboard"].erase("form");
    file["gamepad"].erase("form");
    InputBindings b = InputBindings::fromJson(file);
    CHECK(b.keyOf(Action::Form) == SDL_SCANCODE_C);
    CHECK(b.padOf(Action::Form) == d.padOf(Action::Form));
    CHECK(b.keyOf(Action::Jump) == d.keyOf(Action::Jump));
    InputBindings mine = d;
    mine.bindKey(Action::Attack, SDL_SCANCODE_C);
    file = mine.toJson();
    file["keyboard"].erase("form");
    b = InputBindings::fromJson(file);
    CHECK(b.keyOf(Action::Attack) == SDL_SCANCODE_C);
    CHECK(b.keyOf(Action::Form) == SDL_SCANCODE_UNKNOWN);  // left to the player: no key does two things
    // Bound by the player: kept as written.
    mine = d;
    mine.bindKey(Action::Form, SDL_SCANCODE_G);
    b = InputBindings::fromJson(Json::parse(mine.toJson().dump()));
    CHECK(b.keyOf(Action::Form) == SDL_SCANCODE_G);
}

TEST_CASE("formes: the wheel is the simulation's — Form held, a direction, Form let go") {
    World env;
    GameWorld& w = env.make(level());
    run(w, 60);
    Player& p = w.player();
    const Vec2 nova = p.box.size();
    CHECK(p.forme() == Forme::Nova);

    // No form won: the Form bit changes nothing at all (the same state, step after step, as a world that never saw it).
    World other;
    GameWorld& w2 = other.make(level());
    run(w2, 60);
    for (int i = 0; i < 40; ++i) {
        stepWorld(w, frame(1, i < 20 ? -1 : 0, i < 30 ? kForm : 0, i == 0 ? kForm : 0, i == 30 ? kForm : 0), kDt);
        stepWorld(w2, frame(1, i < 20 ? -1 : 0), kDt);
    }
    CHECK(simulationStateHash(w) == simulationStateHash(w2));
    CHECK(!p.formes().wheel);
    CHECK(p.forme() == Forme::Nova);

    // Mini won: the wheel opens while Form is held, and she stands still (the directions are the wheel's).
    p.grantForme(Forme::Mini);
    CHECK(p.formes().owns(Forme::Mini));
    run(w, 30);
    const float x = p.box.center().x;
    stepWorld(w, frame(0, 0, kForm, kForm), kDt);
    CHECK(p.formes().wheel);
    run(w, 20, frame(1, 0, kForm));  // right: the Foreuse, not won — nothing pointed, and no step to the right
    CHECK(p.formes().point == 0);
    CHECK(std::abs(p.box.center().x - x) < 0.5f);
    run(w, 5, frame(0, -1, kForm));  // up: Mini
    CHECK(p.formes().point == static_cast<uint8_t>(Forme::Mini));
    run(w, 5, frame(0, 0, kForm));   // the stick back to its middle: still pointed
    CHECK(p.forme() == Forme::Nova);
    stepWorld(w, frame(0, 0, 0, 0, kForm), kDt);
    CHECK(!p.formes().wheel);
    CHECK(p.forme() == Forme::Mini);
    CHECK(p.box.size() == Vec2(6.0f, 10.0f));
    CHECK(std::abs(p.box.center().x - x) < 0.5f);
    run(w, 30);
    CHECK(p.grounded());

    // Form tapped, nothing pointed: herself again.
    wheel(w, 0, 0);
    CHECK(p.forme() == Forme::Nova);
    CHECK(p.box.size() == nova);
    // A form she has not won, a form the game cannot play yet: never taken.
    wheel(w, 1, 0);
    CHECK(p.forme() == Forme::Nova);
    wheel(w, 0, 1);
    CHECK(p.forme() == Forme::Nova);
    p.grantForme(Forme::Boule);  // not playable: not granted
    CHECK(!p.formes().owns(Forme::Boule));
    CHECK(outremonde::wheelPoint(0.0f, -1.0f) == Forme::Mini);
    CHECK(outremonde::wheelPoint(1.0f, 0.0f) == Forme::Foreuse);
    CHECK(outremonde::wheelPoint(0.7f, -0.7f) == Forme::Poisson);
    CHECK(outremonde::wheelPoint(0.2f, 0.3f) == Forme::Nova);

    // The same frames give the same visit (a replay takes the same forms at the same steps).
    auto visit = [](GameWorld& g) {
        g.player().grantForme(Forme::Mini);
        run(g, 30, frame(1, 0));
        wheel(g, 0, -1);
        run(g, 80, frame(1, 0));
        const uint32_t jump = 1u << static_cast<int>(Action::Jump);
        stepWorld(g, frame(1, 0, jump, jump), kDt);
        run(g, 60, frame(1, 0, jump));
        wheel(g, 0, 0);
        run(g, 40, frame(-1, 0));
        return simulationStateHash(g);
    };
    World a, b;
    const uint64_t ha = visit(a.make(level())), hb = visit(b.make(level()));
    CHECK(ha == hb);
    World c;  // and the form is part of the state: the same frames without the wheel end elsewhere
    GameWorld& wc = c.make(level());
    wc.player().grantForme(Forme::Mini);
    run(wc, 30 + 8 + 80 + 61 + 8 + 40, frame(1, 0));
    CHECK(simulationStateHash(wc) != ha);
}

TEST_CASE("formes: Mini — half the size, a lower jump, a blow costs two hearts") {
    World env;
    GameWorld& w = env.make(level());
    const float novaRise = jumpRise(w);
    Player& p = w.player();
    const int full = p.health;
    CHECK(full >= 3);
    p.setFormes(w, formeBit(Forme::Mini), Forme::Mini);
    CHECK(p.forme() == Forme::Mini);
    const float miniRise = jumpRise(w);
    std::printf("  saut : Nova %.1f px, Mini %.1f px\n", novaRise, miniRise);
    CHECK(novaRise > 50.0f);
    CHECK(miniRise > 24.0f);          // over one tile and a half
    CHECK(miniRise < 34.0f);          // under two tiles, about half of Nova's
    CHECK(miniRise < novaRise * 0.6f);
    // She runs a little slower.
    run(w, 30);
    const float x0 = p.box.center().x;
    run(w, 120, frame(1, 0));
    const float miniRun = p.box.center().x - x0;
    CHECK(miniRun > 60.0f);
    CHECK(std::abs(p.vel.x) < p.config().maxRunSpeed + 0.5f);
    // A blow: two hearts.
    run(w, 240);
    DamageInfo d;
    d.amount = 1.0f;
    d.source = p.center() + Vec2{20.0f, 0.0f};
    CHECK(p.hurt(w, d));
    CHECK(p.health == full - 2);
    // As herself: one.
    World env2;
    GameWorld& w2 = env2.make(level());
    run(w2, 60);
    d.source = w2.player().center() + Vec2{20.0f, 0.0f};
    CHECK(w2.player().hurt(w2, d));
    CHECK(w2.player().health == full - 1);
    // A form's rules, as data.
    CHECK(outremonde::formeInfo(Forme::Mini).hurtFactor == 2);
    CHECK(outremonde::formeInfo(Forme::Mini).ready);
    CHECK(outremonde::formeInfo(Forme::Foreuse).ready);
    CHECK(!outremonde::formeInfo(Forme::Foreuse).jump);
    for (Forme f : {Forme::Boule, Forme::Geante, Forme::Poisson, Forme::Ressort, Forme::Ombre, Forme::Helico}) CHECK(!outremonde::formeInfo(f).ready);
    for (int i = 0; i < outremonde::kFormes; ++i) {
        const outremonde::FormeInfo& info = outremonde::formeInfo(static_cast<Forme>(i));
        CHECK(outremonde::formeFromId(info.id) == static_cast<Forme>(i));
        CHECK(std::string(info.name).size() > 0);
        if (i > 0) CHECK(std::string(info.opens).size() > 0 && std::string(info.limit).size() > 0 && std::string(info.guardian).size() > 0);
    }
}

TEST_CASE("formes: her powers and her mounts stay hers in a form — the Géante alone rides nothing") {
    World env;
    GameWorld& w = env.make(level());
    Player& p = w.player();
    run(w, 60);
    p.grantForme(Forme::Mini);
    CHECK(env.content.power("dash") != nullptr);
    p.grantPower(*env.content.power("dash"));
    wheel(w, 0, -1);
    CHECK(p.forme() == Forme::Mini);
    run(w, 60);  // the change shown is over
    // Mini dashes.
    const uint32_t dash = 1u << static_cast<int>(Action::Dash);
    const float x0 = p.box.center().x;
    stepWorld(w, frame(1, 0, dash, dash), kDt);
    CHECK(p.state() == PlayerState::Dash);
    run(w, 40, frame(1, 0, dash));
    CHECK(p.box.center().x - x0 > 30.0f);
    CHECK(p.forme() == Forme::Mini);
    run(w, 120);
    // Mini rides, and is still Mini (her own box) when she steps down.
    const EnemyDefinition* d = env.content.enemy("drake_coureur");
    CHECK(d != nullptr);
    CHECK(d->mount.has_value());
    const Vec2 size = p.box.size();
    CHECK(p.mountUp(w, std::make_shared<const EnemyDefinition>(*d), d->mount->hp, d->mount->stamina, p.feet(), 1.0f));
    CHECK(p.mount() != nullptr);
    run(w, 30);
    wheel(w, 0, 0);  // no change of form in the saddle
    CHECK(p.forme() == Forme::Mini);
    CHECK(p.dismount(w));
    run(w, 30);
    CHECK(p.forme() == Forme::Mini);
    CHECK(std::abs(p.box.w - size.x) < 0.01f);
    CHECK(std::abs(p.box.h - size.y) < 0.01f);
    // The rule, as data: every form rides but the Géante.
    for (int i = 0; i < outremonde::kFormes; ++i)
        CHECK(outremonde::formeInfo(static_cast<Forme>(i)).mount == (static_cast<Forme>(i) != Forme::Geante));
}

TEST_CASE("formes: a crack one tile high stops Nova (standing, crouching, sliding) and lets Mini through") {
    // A wall 64 px thick on the floor, a passage of one tile at its foot.
    auto build = [] {
        return level({obj("wall", "solid", {400, 500, 64, 284}, {{"material", "ruin_stone"}}), obj("crack", "crevice", {400, 784, 64, 16})});
    };
    {
        World env;
        GameWorld& w = env.make(build());
        run(w, 60);
        run(w, 400, frame(1, 0));
        CHECK(w.player().box.right() <= 400.5f);
        run(w, 200, frame(1, 1));  // crouched against it
        CHECK(w.player().box.right() <= 400.5f);
        // A slide into it from a run.
        w.startAt({200.0f, 800.0f});
        run(w, 90, frame(1, 0));
        run(w, 200, frame(1, 1));
        CHECK(w.player().box.right() <= 400.5f);
    }
    World env;
    GameWorld& w = env.make(build());
    Player& p = w.player();
    p.setFormes(w, formeBit(Forme::Mini), Forme::Mini);
    run(w, 60);
    run(w, 260, frame(1, 0));
    CHECK(p.box.x > 400.0f);
    CHECK(p.box.right() < 464.0f);  // inside it now
    // In there, no room to be Nova: the wheel refuses, she stays Mini.
    wheel(w, 0, 0);
    CHECK(p.forme() == Forme::Mini);
    CHECK(p.formes().refused > 0.0f);
    run(w, 400, frame(1, 0));
    CHECK(p.box.x > 464.0f);  // through
    wheel(w, 0, 0);
    CHECK(p.forme() == Forme::Nova);
    // The way finder knows the crack as a wall for Nova.
    LevelData l = build();
    const std::vector<float> d = routesFrom(l, content(), {160.0f, 800.0f}, {{300.0f, 790.0f}});
    CHECK(std::isfinite(d[0]));
}

TEST_CASE("formes: a wire carries Mini, and nothing else") {
    auto build = [] { return level({obj("fil", "wire", {300, 700, 200, 4})}); };
    World env;
    GameWorld& w = env.make(build());
    auto* wire = dynamic_cast<WireEntity*>(w.entity("fil"));
    CHECK(wire != nullptr);
    if (!wire) return;
    w.startAt({400.0f, 690.0f});  // Nova dropped over it: she falls through
    run(w, 120);
    CHECK(w.player().box.bottom() > 790.0f);
    w.player().setFormes(w, formeBit(Forme::Mini), Forme::Mini);
    w.player().teleportTo({400.0f, 690.0f});
    run(w, 120);
    CHECK(std::abs(w.player().box.bottom() - 700.0f) < 0.6f);
    CHECK(w.player().grounded());
    CHECK(w.player().groundCollider() == wire->collider());
    run(w, 60, frame(1, 0));  // she walks on it
    CHECK(std::abs(w.player().box.bottom() - 700.0f) < 0.6f);
    CHECK(w.player().box.center().x > 420.0f);
    // Back to herself on the wire: it lets her go.
    wheel(w, 0, 0);
    CHECK(w.player().forme() == Forme::Nova);
    run(w, 120);
    CHECK(w.player().box.bottom() > 790.0f);
}

TEST_CASE("formes: the Foreuse — slow, no jump, and soft earth it digs in every direction") {
    // A block of earth 10 x 6 tiles on the floor.
    auto build = [] { return level({obj("terre", "soft_earth", {400, 704, 160, 96})}); };
    {
        World env;  // solid for Nova and for Mini
        GameWorld& w = env.make(build());
        run(w, 60);
        run(w, 400, frame(1, 0));
        CHECK(w.player().box.right() <= 400.5f);
        w.player().setFormes(w, formeBit(Forme::Mini), Forme::Mini);
        run(w, 200, frame(1, 0));
        CHECK(w.player().box.right() <= 400.5f);
    }
    World env;
    GameWorld& w = env.make(build());
    auto* earth = dynamic_cast<SoftEarthEntity*>(w.entity("terre"));
    CHECK(earth != nullptr);
    if (!earth) return;
    CHECK(earth->cols() == 10);
    CHECK(earth->rows() == 6);
    Player& p = w.player();
    run(w, 60);
    p.setFormes(w, formeBit(Forme::Mini) | formeBit(Forme::Foreuse), Forme::Foreuse);
    CHECK(p.forme() == Forme::Foreuse);
    CHECK(p.box.size() == Vec2(14.0f, 12.0f));
    run(w, 30);
    // On the ground: slow, and Jump does nothing.
    const float x0 = p.box.center().x;
    run(w, 120, frame(1, 0));
    const float pace = p.box.center().x - x0;
    CHECK(pace > 30.0f);
    CHECK(pace < 56.0f);
    const uint32_t jump = 1u << static_cast<int>(Action::Jump);
    const float floor = p.box.bottom();
    stepWorld(w, frame(0, 0, jump, jump), kDt);
    run(w, 30, frame(0, 0, jump));
    CHECK(std::abs(p.box.bottom() - floor) < 0.5f);
    // Into the earth: it carries her, faster, and what she touches is dug.
    for (int i = 0; i < 900 && !(p.formes().inEarth && p.box.x > 404.0f); ++i) stepWorld(w, frame(1, 0), kDt);
    CHECK(p.formes().inEarth);
    CHECK(p.box.x > 400.0f);
    CHECK(p.box.right() < 560.0f);
    CHECK(earth->dug() > 0);
    CHECK(earth->dugAt(0, 5));
    CHECK(!earth->dugAt(0, 0));
    const float xa = p.box.center().x;
    run(w, 30, frame(1, 0));
    CHECK(p.box.center().x - xa > 30.0f);  // 150 px/s there
    // Up, with no ground under her: no gravity in the earth.
    w.startAt({480.0f, 800.0f});
    p.setFormes(w, p.formes().owned, Forme::Foreuse);
    run(w, 5);
    const float y0 = p.box.y;
    run(w, 40, frame(0, -1));
    CHECK(p.box.y < y0 - 30.0f);
    const float held = p.box.y;
    run(w, 60);  // nothing held: she slows to a stop and stays there (no gravity in the earth)
    CHECK(std::abs(p.box.y - held) < 12.0f);
    const float still = p.box.y;
    run(w, 120);
    CHECK(std::abs(p.box.y - still) < 0.1f);
    CHECK(p.formes().inEarth);
    CHECK(earth->dugAt(5, 3));
    // Up to its top: out of the earth gravity takes her again, and she comes to rest at its surface (she never flies).
    float highest = p.box.bottom();
    for (int i = 0; i < 200; ++i) {
        stepWorld(w, frame(0, -1), kDt);
        highest = std::min(highest, p.box.bottom());
    }
    CHECK(highest > 704.0f - 16.0f);
    run(w, 120);
    CHECK(p.box.bottom() > 704.0f - 2.0f);
    CHECK(p.box.bottom() < 704.0f + 16.0f);
    // The tunnel stays open: Mini walks where the Foreuse dug at the floor.
    w.startAt({200.0f, 800.0f});
    p.setFormes(w, p.formes().owned, Forme::Foreuse);
    run(w, 30);
    run(w, 1200, frame(1, 0));
    CHECK(p.box.x > 560.0f);  // through the whole block
    for (int cx = 0; cx < 10; ++cx) CHECK(earth->dugAt(cx, 5));
    w.startAt({200.0f, 800.0f});
    p.setFormes(w, p.formes().owned, Forme::Mini);
    run(w, 30);
    run(w, 700, frame(1, 0));
    CHECK(p.box.x > 560.0f);
}

TEST_CASE("formes: the three objects exist for the editor — a name, a help text, a place in the palette") {
    for (const char* id : {"crevice", "wire", "soft_earth"}) {
        const ObjectTypeInfo* t = ObjectTypes::find(id);
        CHECK(t != nullptr);
        if (!t) continue;
        CHECK(!t->name.empty());
        CHECK(t->help.size() > 20);
        bool inPalette = false;
        for (const PaletteEntry& e : ObjectTypes::palette()) inPalette = inPalette || e.type == id;
        CHECK(inPalette);
    }
}

TEST_CASE("formes: the Mère-Racine's den gives Mini — hung on the room, kept by the save; the Foreuse is out of reach") {
    const LevelData l = outremondeLevel();
    if (l.objects.empty()) return;
    const Layout lay = Layout::of(l);
    CHECK(outremonde::formeOfRoom(l.metadata, "antre") == Forme::Mini);
    CHECK(outremonde::formeOfRoom(l.metadata, "seuil") == Forme::Count);
    CHECK(outremonde::formeOfRoom(l.metadata, "nulle part") == Forme::Count);
    // No room gives the Foreuse yet: nothing in the game can make her take it.
    for (const outremonde::Room& r : lay.rooms) CHECK(outremonde::formeOfRoom(l.metadata, r.id) != Forme::Foreuse);
    Save s;
    CHECK(outremonde::formesEarned(l, lay, s) == 0);
    // Every guardian of the world beaten: Mini, and nothing else.
    const outremonde::Room* den = nullptr;
    for (const outremonde::Room& r : lay.rooms)
        if (r.id == "antre") den = &r;
    CHECK(den != nullptr);
    if (!den) return;
    int inDen = 0;
    for (const LevelObject& o : l.objects)
        if (o.type == "enemy" && o.prop<bool>("boss", false)) {
            s.taken.insert(o.id);
            if (den->rect.contains(o.rect.center())) ++inDen;
        }
    CHECK(inDen == 1);
    CHECK(outremonde::formesEarned(l, lay, s) == formeBit(Forme::Mini));
    // The room's guardian replaced by another creature (another id): the room still gives it.
    LevelData other = l;
    Save s2;
    for (LevelObject& o : other.objects)
        if (o.type == "enemy" && o.prop<bool>("boss", false) && den->rect.contains(o.rect.center())) {
            o.id = "gardien_autre";
            o.props["enemy"] = "mere_racine";
            s2.taken.insert(o.id);
        }
    CHECK(outremonde::formesEarned(other, lay, s2) == formeBit(Forme::Mini));
    // A room that would name a form the game cannot play gives nothing.
    Json meta = l.metadata;
    for (Json& r : meta["outremonde"]["rooms"])
        if (jstr(r, "id") == "antre") r["forme"] = "boule";
    CHECK(outremonde::formeOfRoom(meta, "antre") == Forme::Count);
}

TEST_CASE("formes: every passage of the world — Nova reaches its mouth, only Mini takes what is behind") {
    LevelData l = outremondeLevel();
    if (l.objects.empty()) return;
    const std::vector<Passage> ps = passages(l);
    int cages = 0, recoins = 0, wires = 0, pipes = 0;
    for (const Passage& p : ps) {
        cages += p.kind == "cage";
        recoins += p.kind != "cage";
        wires += p.kind == "fil";
        pipes += p.kind == "tuyau";
    }
    std::printf("  passages de Mini : %d cages, %d recoins (%d tuyaux, %d fils)\n", cages, recoins, pipes, wires);
    CHECK(cages >= 3);
    CHECK(recoins >= 4);
    CHECK(wires >= 1);
    CHECK(pipes >= 1);
    const Layout lay = Layout::of(l);
    // The Seuil has one; the recoins are rooms of the world, hidden.
    bool seuil = false;
    for (const Passage& p : ps) {
        const int at = lay.roomAt(p.mouth + Vec2{0.0f, -8.0f});
        CHECK(at >= 0);
        if (at >= 0 && lay.rooms[static_cast<size_t>(at)].kind == "seuil") seuil = true;
        if (p.kind == "cage") continue;
        const int in = lay.roomAt(p.rect.center());
        CHECK(in >= 0);
        if (in >= 0) CHECK(lay.rooms[static_cast<size_t>(in)].kind == "cachee");
    }
    CHECK(seuil);
    int objects[3] = {0, 0, 0};
    for (const LevelObject& o : l.objects) objects[0] += o.type == "crevice", objects[1] += o.type == "wire", objects[2] += o.type == "soft_earth";
    CHECK(objects[0] == static_cast<int>(ps.size()));
    CHECK(objects[1] == wires);
    CHECK(objects[2] == 0);  // the Foreuse's earth waits for its guardian

    // The way finder (Nova, every power of the world): each mouth is reached, nothing behind is.
    const LevelObject* start = nullptr;
    for (const LevelObject& o : l.objects)
        if (o.type == "player_start") start = &o;
    CHECK(start != nullptr);
    if (!start) return;
    std::vector<Vec2> targets;
    std::vector<int> expectShards(ps.size(), 0), expectHearts(ps.size(), 0);
    std::vector<std::pair<size_t, const LevelObject*>> behind;
    for (size_t i = 0; i < ps.size(); ++i) targets.push_back(ps[i].mouth + Vec2{0.0f, -2.0f});
    for (const LevelObject& o : l.objects) {
        if (!outremonde::keptOnceTaken(o)) continue;
        for (size_t i = 0; i < ps.size(); ++i)
            if (ps[i].rect.contains(o.rect.center())) {
                behind.push_back({i, &o});
                targets.push_back(o.rect.center());
                expectShards[i] += o.type == "shard";
                expectHearts[i] += o.type == "heart_container";
            }
    }
    const std::vector<float> routes = routesFrom(l, content(), {start->rect.center().x, start->rect.bottom()}, targets);
    for (size_t i = 0; i < ps.size(); ++i) {
        if (!std::isfinite(routes[i])) std::printf("  entrée hors d'atteinte : %s (%.0f, %.0f)\n", ps[i].kind.c_str(), ps[i].mouth.x, ps[i].mouth.y);
        CHECK(std::isfinite(routes[i]));
        CHECK(expectShards[i] + expectHearts[i] >= 1);
    }
    for (size_t k = 0; k < behind.size(); ++k) {
        const bool open = std::isfinite(routes[ps.size() + k]);
        if (open) std::printf("  à la portée de Nova sans Mini : %s\n", behind[k].second->id.c_str());
        CHECK(!open);
    }

    // The game itself: from each mouth, holding the way in. Nova takes nothing; Mini takes everything.
    std::erase_if(l.objects, [](const LevelObject& o) { return o.type == "enemy"; });  // the walk only
    World env;
    GameWorld& w = env.make(l, WorldMode::Play);
    Player& p = w.player();
    run(w, 30);
    int hearts = 0;
    for (size_t i = 0; i < ps.size(); ++i) {
        const Passage& ps_i = ps[i];
        p.setFormes(w, formeBit(Forme::Mini), Forme::Nova);
        w.startAt(ps_i.mouth);
        run(w, 20);
        CHECK(p.forme() == Forme::Nova);  // room to stand in front of it
        const int before = w.stats().shards, maxBefore = p.maxHealth();
        run(w, 500, frame(ps_i.dir, 0));
        run(w, 200, frame(ps_i.dir, 1));
        CHECK(w.stats().shards == before);
        CHECK(!ps_i.rect.contains(p.box.center()));
        w.startAt(ps_i.mouth);
        run(w, 20);
        wheel(w, 0, -1);
        CHECK(p.forme() == Forme::Mini);
        int n = 0;
        for (; n < 2400 && (w.stats().shards < before + expectShards[i] || p.maxHealth() < maxBefore + expectHearts[i]); ++n)
            stepWorld(w, frame(ps_i.dir, 0), kDt);
        const bool all = w.stats().shards == before + expectShards[i] && p.maxHealth() == maxBefore + expectHearts[i];
        if (!all)
            std::printf("  %s en (%.0f, %.0f) : %d/%d fragments, %d/%d cœurs, Mini en (%.0f, %.0f)\n", ps_i.kind.c_str(), ps_i.mouth.x, ps_i.mouth.y,
                        w.stats().shards - before, expectShards[i], p.maxHealth() - maxBefore, expectHearts[i], p.box.center().x, p.box.bottom());
        CHECK(all);
        CHECK(p.alive());
        CHECK(p.forme() == Forme::Mini);
        hearts += expectHearts[i];
        // And back out the way she came.
        for (n = 0; n < 2400 && std::abs(p.box.center().x - ps_i.mouth.x) > 12.0f; ++n) stepWorld(w, frame(-ps_i.dir, 0), kDt);
        CHECK(std::abs(p.box.center().x - ps_i.mouth.x) <= 12.0f);
        wheel(w, 0, 0);
        CHECK(p.forme() == Forme::Nova);
    }
    CHECK(hearts >= 1);
}

// The real game loop (headless): the guardian's form arrives with the save, the badge and the wheel are drawn inside the
// screen without covering each other, and the form taken is kept for the next visit.
TEST_CASE("formes: in the game — won with the guardian, shown (badge, wheel), kept from a visit to the next") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    std::error_code ec;
    std::filesystem::remove(Save::file(), ec);
    const LevelData built = outremondeLevel();
    if (built.objects.empty()) return;
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 1280;
    cfg.height = 720;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    {
        GameServices g(app);
        g.loadAll();
        struct NoSceneLeft {  // a failed check: the scenes go before the services they use
            Application& app;
            ~NoSceneLeft() {
                while (app.sceneCount() > 0) {
                    app.popScene();
                    app.runFrames(2);
                }
            }
        } guard{app};
        // The wheel's places at several screen sizes, in both languages, for every form (won or not): everything in the
        // screen, the texts one under the other, the discs apart.
        for (const Vec2 size : {Vec2{960, 540}, Vec2{1280, 720}, Vec2{1920, 1080}, Vec2{2560, 1440}, Vec2{1280, 1024}}) {
            app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
            app.renderer().refreshOutputSize();
            app.runFrames(1);
            app.renderer().refreshOutputSize();
            g.ui.begin(app, 1.0f / 60.0f);
            CHECK(g.ui.screenW() == size.x);
            for (const Language lang : {Language::French, Language::English}) {
                i18n::setLanguage(lang);
                const std::string keys = "Direction : choisir · relâcher C / L3 : prendre la forme · sans direction : Nova";
                for (int i = 0; i < outremonde::kFormes; ++i)
                    for (const bool owned : {true, false}) {
                        const FormesHud::Layout l = FormesHud::layout(g.ui, static_cast<Forme>(i), owned, keys);
                        const Rect screen{0.0f, 0.0f, g.ui.screenW(), g.ui.screenH()};
                        bool ok = screen.contains(l.panel.pos()) && l.panel.right() <= screen.w + 0.5f && l.panel.bottom() <= screen.h + 0.5f;
                        std::vector<Rect> stack{l.title};
                        Rect ring{l.centre.x, l.centre.y, 0.0f, 0.0f};
                        for (int k = 0; k < outremonde::kFormes; ++k) {
                            const Vec2 c = l.at[static_cast<size_t>(k)];
                            const Rect disc{c.x - l.cell, c.y - l.cell, l.cell * 2.0f, l.cell * 2.0f};
                            const float x0 = std::min(ring.x, disc.x), y0 = std::min(ring.y, disc.y);
                            ring = {x0, y0, std::max(ring.right(), disc.right()) - x0, std::max(ring.bottom(), disc.bottom()) - y0};
                            for (int m = k + 1; m < outremonde::kFormes; ++m) ok = ok && distance(c, l.at[static_cast<size_t>(m)]) >= l.cell * 2.0f + 1.0f;
                        }
                        stack.push_back(ring);
                        stack.push_back(l.name);
                        stack.push_back(l.opens);
                        if (l.limit.h > 0.0f) stack.push_back(l.limit);
                        stack.push_back(l.keys);
                        for (size_t k = 0; k < stack.size(); ++k) {
                            // On the papyrus: clear of its torn edges (10 texels) and of its two rollers (16).
                            const float edge = l.zoom * 10.0f, roll = l.zoom * 16.0f;
                            ok = ok && stack[k].x >= l.sheet.x + edge - 0.5f && stack[k].right() <= l.sheet.right() - edge + 0.5f &&
                                 stack[k].y >= l.panel.y + roll - 0.5f && stack[k].bottom() <= l.panel.bottom() - roll + 0.5f;
                            if (k > 0) ok = ok && stack[k].y >= stack[k - 1].bottom() - 0.5f;
                        }
                        // Each text fits its width (the name and the title on one line; the others wrapped to it).
                        ok = ok && g.ui.text().measure(FormesHud::nameOf(static_cast<Forme>(i), owned), FontFace::Bold, g.ui.s(l.nameFont)).x <= l.name.w + 0.5f;
                        ok = ok && g.ui.text().measure("FORMES DE NOVA", FontFace::Bold, g.ui.s(l.titleFont)).x <= l.title.w + 0.5f;
                        if (!ok) std::printf("  roue mal placée : %dx%d, forme %d, %s\n", static_cast<int>(size.x), static_cast<int>(size.y), i, owned ? "gagnée" : "à gagner");
                        CHECK(ok);
                    }
            }
        }
        i18n::setLanguage(Language::French);
        app.setWindowSize(1280, 720);
        app.renderer().refreshOutputSize();
        app.runFrames(2);

        // A save from before the forms, the Mère-Racine already beaten: Mini is hers on arrival.
        std::string guardian;
        {
            const Layout lay = Layout::of(built);
            for (const LevelObject& o : built.objects)
                if (o.type == "enemy" && o.prop<bool>("boss", false)) {
                    const int at = lay.roomAt(o.rect.center());
                    if (at >= 0 && lay.rooms[static_cast<size_t>(at)].id == "antre") guardian = o.id;
                }
        }
        CHECK(!guardian.empty());
        // First, a visit with nothing won: no badge, no wheel, whatever the key does.
        {
            std::unique_ptr<Scene> scene = makeOutremonde(g);
            CHECK(scene != nullptr);
            if (!scene) {
                app.shutdown();
                return;
            }
            GameScene* game = static_cast<GameScene*>(scene.get());
            app.pushScene(std::move(scene));
            app.runFrames(30);
            CHECK(game->world() != nullptr);
            if (game->world()) {
                CHECK(!game->world()->player().formes().any());
                CHECK(game->formesHud().badge().w == 0.0f);
                CHECK(!game->formesHud().wheelShown());
            }
            app.popScene();
            app.runFrames(3);
        }
        Save s = Save::load();
        CHECK(s.formes == FormesSave{});
        s.taken.insert(guardian);
        CHECK(s.write());
        for (int visit = 0; visit < 2; ++visit) {
            std::unique_ptr<Scene> scene = makeOutremonde(g);
            CHECK(scene != nullptr);
            if (!scene) break;
            GameScene* game = static_cast<GameScene*>(scene.get());
            app.pushScene(std::move(scene));
            app.runFrames(40);
            GameWorld* w = game->world();
            CHECK(w != nullptr);
            if (!w) break;
            Player& p = w->player();
            CHECK(p.formes().owns(Forme::Mini));
            CHECK(!p.formes().owns(Forme::Foreuse));
            // The badge: drawn, inside the screen, off everything the HUD draws.
            const Rect badge = game->formesHud().badge();
            CHECK(badge.w > 0.0f);
            CHECK(badge.x >= 0.0f);
            CHECK(badge.right() <= g.ui.screenW());
            CHECK(badge.bottom() <= g.ui.screenH());
            std::vector<Rect> taken;
            game->hud().occupied(taken);
            for (const Rect& t : taken) CHECK(!(t.w > 0.0f && t.h > 0.0f && t.intersects(badge)));
            if (visit == 0) {
                CHECK(p.forme() == Forme::Nova);
                CHECK(p.takeForme(*w, Forme::Mini));  // what the wheel does at the step Form is let go
                app.runFrames(10);
                CHECK(Save::load().formes.current == Forme::Mini);
                CHECK(Save::load().formes.owned == formeBit(Forme::Mini));
            } else {
                CHECK(p.forme() == Forme::Mini);  // the next visit starts in it
                CHECK(p.anim.set() != nullptr);
                if (p.anim.set()) CHECK(p.anim.set()->frameWidth == 16);  // her own small sheet
            }
            app.popScene();
            app.runFrames(3);
        }
    }
    app.shutdown();
    std::filesystem::remove(Save::file(), ec);
}
