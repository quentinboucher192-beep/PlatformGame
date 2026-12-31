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
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/input/InputTypes.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/Damage.h"
#include "game/gameplay/EntityFactory.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"
#include "game/gameplay/InputFrame.h"
#include "game/levels/LevelAnalyzer.h"
#include "game/levels/ObjectTypes.h"
#include "game/online/Replay.h"
#include "game/outremonde/Formes.h"
#include "game/outremonde/FormesEntities.h"
#include "game/outremonde/FormesMonde.h"
#include "game/outremonde/Objets.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "game/powers/PowerKeys.h"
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
    bool dans = false;  // 2.243: a secret in the secret — its mouth is behind another form's door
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
        out.push_back({jstr(p, "kind"), p.contains("dans"), {m[0].get<float>(), m[1].get<float>()}, jget<int>(p, "dir", 0),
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
    CHECK(FormesSave::fromJson(Json::parse(R"({"owned":["dragon",3],"current":"dragon"})")) == FormesSave{});
    const FormesSave mixed = FormesSave::fromJson(Json::parse(R"({"owned":["mini","dragon"],"current":"foreuse"})"));
    CHECK(mixed.owned == formeBit(Forme::Mini));
    CHECK(mixed.current == Forme::Nova);
    // The forms won whose title was not shown yet: kept with the save (a visit made again before the title tells it
    // at the next one), only for forms owned; nothing written when there is none.
    FormesSave told = s;
    told.annonce = formeBit(Forme::Mini);
    CHECK(FormesSave::fromJson(Json::parse(told.toJson().dump())) == told);
    CHECK(told.toJson().dump() == R"({"annonce":["mini"],"current":"mini","owned":["mini"]})");
    CHECK(FormesSave::fromJson(Json::parse(R"({"owned":[],"annonce":["mini"]})")).annonce == 0);
    CHECK(FormesSave::fromJson(Json::parse(R"({"owned":["mini"],"annonce":"mini"})")).annonce == 0);
    CHECK(FormesSave::fromJson(Json::parse(R"({"owned":["mini"],"annonce":["foreuse","dragon",4]})")).annonce == 0);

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
    // A form she has not won: never taken.
    wheel(w, 1, 0);
    CHECK(p.forme() == Forme::Nova);
    wheel(w, 0, 1);
    CHECK(p.forme() == Forme::Nova);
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
    CHECK(outremonde::formeInfo(Forme::Boule).ready);
    CHECK(outremonde::formeInfo(Forme::Geante).ready);
    CHECK(outremonde::formeInfo(Forme::Poisson).ready);
    CHECK(outremonde::formeInfo(Forme::Ressort).ready);
    CHECK(outremonde::formeInfo(Forme::Ombre).ready);
    CHECK(outremonde::formeInfo(Forme::Helico).ready);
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

TEST_CASE("formes: the three objects are the Outremonde's own — the game makes them, the editor and the site never list them") {
    for (const char* id : {"crevice", "wire", "soft_earth"}) {
        CHECK(ObjectTypes::find(id) == nullptr);
        for (const PaletteEntry& e : ObjectTypes::palette()) CHECK(e.type != id);
        CHECK(EntityFactory::create(obj("x", id, {160, 700, 64, 16})) != nullptr);
    }
    // The site's list (server/src/objectTypes.json) is written from ObjectTypes: none of them there either.
    const auto site = FileUtil::readText(std::filesystem::path(COSMIC_SOURCE_DIR) / "server" / "src" / "objectTypes.json");
    CHECK(site.has_value());
    for (const char* id : {"\"crevice\"", "\"wire\"", "\"soft_earth\""}) CHECK(site->find(id) == std::string::npos);
}

TEST_CASE("formes: the Mère-Racine's den gives Mini — hung on the room, kept by the save; the Foreuse is out of reach") {
    const LevelData l = outremondeLevel();
    if (l.objects.empty()) return;
    const Layout lay = Layout::of(l);
    CHECK(outremonde::formeOfRoom(l.metadata, "antre") == Forme::Mini);
    CHECK(outremonde::formeOfRoom(l.metadata, "seuil") == Forme::Count);
    CHECK(outremonde::formeOfRoom(l.metadata, "nulle part") == Forme::Count);
    // No room gives the Foreuse nor the Boule yet: nothing in the game can make her take them.
    for (const outremonde::Room& r : lay.rooms) {
        CHECK(outremonde::formeOfRoom(l.metadata, r.id) != Forme::Foreuse);
        CHECK(outremonde::formeOfRoom(l.metadata, r.id) != Forme::Boule);
    }
    Save s;
    CHECK(outremonde::formesEarned(l, lay, s) == 0);
    // Every guardian of this file beaten: Mini, nothing else (the Hélico's bergerie is in nuages.json since 2.237).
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
    // A room that would name a form the game does not know gives nothing.
    Json meta = l.metadata;
    for (Json& r : meta["outremonde"]["rooms"])
        if (jstr(r, "id") == "antre") r["forme"] = "dragon";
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
    // 2.240: the Foreuse's earth of the nooks (outremonde_secrets.py) is laid once its guardian is in the world (the
    // Conduits' collecteur): each soft_earth closes a Foreuse nook, and the Foreuse is offered.
    int earthNooks = 0;
    for (const Json& q : jfield(jfield(l.metadata, "outremonde"), "passages"))
        earthNooks += jstr(q, "forme") == "foreuse";
    CHECK(objects[2] == earthNooks);
    if (objects[2] > 0) CHECK((outremonde::formesOffered(l) & formeBit(Forme::Foreuse)) != 0);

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
        if (!std::isfinite(routes[i]) && !ps[i].dans) std::printf("  entrée hors d'atteinte : %s (%.0f, %.0f)\n", ps[i].kind.c_str(), ps[i].mouth.x, ps[i].mouth.y);
        CHECK((std::isfinite(routes[i]) || ps[i].dans));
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
        if (p.forme() != Forme::Nova)
            std::printf("  %s en (%.0f, %.0f) : pas de place pour redevenir Nova, en (%.0f, %.0f)\n", ps_i.kind.c_str(), ps_i.mouth.x, ps_i.mouth.y,
                        p.box.center().x, p.box.bottom());
        CHECK(p.forme() == Forme::Nova);
    }
    CHECK(hearts >= 1);
}

// The real game loop (headless): the guardian's form arrives with the save, the badge and the wheel are drawn inside the
// screen without covering each other, and the form taken is kept for the next visit.
TEST_CASE("formes: the wheel points its centre again — the grace over, Form pressed again, a form not won") {
    World env;
    GameWorld& w = env.make(level());
    run(w, 60);
    Player& p = w.player();
    p.grantForme(Forme::Mini);
    const auto open = [&] { stepWorld(w, frame(0, 0, kForm, kForm), kDt); };
    const auto letGo = [&] { stepWorld(w, frame(0, 0, 0, 0, kForm), kDt); };
    const uint8_t mini = static_cast<uint8_t>(Forme::Mini);
    wheel(w, 0, -1);
    CHECK(p.forme() == Forme::Mini);
    // « Sans direction : Nova » is true after a direction too: the form pointed stays so a fifth of a second (the
    // direction and Form are never let go at the very same step), then the wheel points its centre.
    open();
    run(w, 4, frame(0, -1, kForm));
    CHECK(p.formes().point == mini);
    run(w, outremonde::kWheelGrace - 1, frame(0, 0, kForm));
    CHECK(p.formes().point == mini);
    stepWorld(w, frame(0, 0, kForm), kDt);
    CHECK(p.formes().point == 0);
    letGo();
    CHECK(p.forme() == Forme::Nova);
    // A direction held again before the grace ends starts it again.
    wheel(w, 0, -1);
    open();
    run(w, 4, frame(0, -1, kForm));
    run(w, outremonde::kWheelGrace - 2, frame(0, 0, kForm));
    run(w, 2, frame(0, -1, kForm));
    run(w, outremonde::kWheelGrace - 2, frame(0, 0, kForm));
    CHECK(p.formes().point == mini);
    letGo();
    CHECK(p.forme() == Forme::Mini);
    // Form pressed again while it is open (what the mouse writes for a click on the centre): the centre, at once.
    open();
    run(w, 4, frame(0, -1, kForm));
    CHECK(p.formes().point == mini);
    stepWorld(w, frame(0, 0, kForm, kForm), kDt);
    CHECK(p.formes().wheel);
    CHECK(p.formes().point == 0);
    letGo();
    CHECK(p.forme() == Forme::Nova);
    // A direction towards a form she has not won points nothing (never the form pointed before).
    wheel(w, 0, -1);
    open();
    run(w, 4, frame(0, -1, kForm));
    run(w, 2, frame(1, 0, kForm));  // the Foreuse: not hers
    CHECK(p.formes().point == 0);
    stepWorld(w, frame(1, 0, 0, 0, kForm), kDt);
    CHECK(p.forme() == Forme::Nova);
    // The grace is part of the state (a replay resumed in the middle of it goes on the same).
    World a, b;
    GameWorld& wa = a.make(level());
    GameWorld& wb = b.make(level());
    for (GameWorld* g : {&wa, &wb}) {
        g->player().grantForme(Forme::Mini);
        run(*g, 30);
        stepWorld(*g, frame(0, 0, kForm, kForm), kDt);
        run(*g, 4, frame(0, -1, kForm));
    }
    run(wa, 3, frame(0, 0, kForm));
    run(wb, 3, frame(0, -1, kForm));
    CHECK(wa.player().formes().point == wb.player().formes().point);
    CHECK(simulationStateHash(wa) != simulationStateHash(wb));
}

TEST_CASE("formes: the mouse's frames (FormesHud) — taken once the simulation points it; the centre, outside, the badge, a pause") {
    World env;
    GameWorld& w = env.make(level());
    run(w, 60);
    Player& p = w.player();
    p.grantForme(Forme::Mini);
    FormesHud hud;
    // The real path of a visit: the frame GameScene makes (InputFrame::fromPlayerInput, then FormesHud::frame), stepped.
    std::vector<InputFrame> played;
    const auto step = [&](const PlayerInput& in = {}) {
        played.push_back(hud.frame(InputFrame::fromPlayerInput(in), in, p));
        stepWorld(w, played.back(), kDt);
    };
    const auto steps = [&](int n, const PlayerInput& in = {}) {
        for (int i = 0; i < n; ++i) step(in);
    };
    PlayerInput up;
    up.move = {0.0f, -1.0f};
    PlayerInput key, keyDown, keyUp;
    key.held[static_cast<int>(Action::Form)] = true;
    keyDown = key;
    keyDown.pressed[static_cast<int>(Action::Form)] = true;
    keyUp.released[static_cast<int>(Action::Form)] = true;
    const uint8_t mini = static_cast<uint8_t>(Forme::Mini);

    // The badge clicked: the wheel opens and stays open, no key held.
    hud.askBadge(p);
    CHECK(hud.mouseHolds());
    steps(12);
    CHECK(p.formes().wheel);
    // A form clicked during an impact's stop (steps the world does not play): nothing is lost — Form is let go only
    // once the simulation's own state shows the form pointed.
    hud.askForme(p, Forme::Mini);
    w.hitStop(0.05f);
    steps(4);
    CHECK(p.forme() == Forme::Nova);
    CHECK(p.formes().wheel);
    steps(12);
    CHECK(p.forme() == Forme::Mini);
    CHECK(!p.formes().wheel);
    CHECK(!hud.mouseHolds());
    steps(60);
    CHECK(!p.formes().wheel);  // and it does not open again
    // The centre clicked after a direction was held once (Mini still pointed): Nova, not Mini.
    hud.askBadge(p);
    steps(3);
    steps(3, up);
    CHECK(p.formes().point == mini);
    hud.askForme(p, Forme::Nova);
    steps(8);
    CHECK(!p.formes().wheel);
    CHECK(p.forme() == Forme::Nova);
    // Outside, after a direction held once: closed as it was (Nova), never on the form left pointed.
    hud.askBadge(p);
    steps(3);
    steps(3, up);
    CHECK(p.formes().point == mini);
    hud.askOutside(p);
    steps(8);
    CHECK(!p.formes().wheel);
    CHECK(p.forme() == Forme::Nova);
    CHECK(!hud.mouseHolds());
    // The badge clicked again: closed as it was, and it stays closed.
    hud.askBadge(p);
    steps(3);
    steps(3, up);
    hud.askBadge(p);
    steps(8);
    CHECK(!p.formes().wheel);
    CHECK(p.forme() == Forme::Nova);
    steps(60);
    CHECK(!p.formes().wheel);
    CHECK(!hud.mouseHolds());
    // A form not won, clicked: nothing.
    hud.askBadge(p);
    steps(3);
    hud.askForme(p, Forme::Foreuse);
    steps(8);
    CHECK(p.formes().wheel);
    hud.askOutside(p);
    steps(8);
    CHECK(!p.formes().wheel);
    // The key held, the pointer over Mini, the key let go: Mini (what the wheel shows is what is taken).
    step(keyDown);
    CHECK(p.formes().wheel);
    hud.setHover(static_cast<int>(Forme::Mini));
    steps(3, key);
    CHECK(p.formes().point == mini);
    step(keyUp);
    CHECK(p.forme() == Forme::Mini);
    // … and the pointer over the centre, after a direction: Nova.
    step(keyDown);
    hud.setHover(-1);
    steps(3, [&] {
        PlayerInput in = key;
        in.move = {0.0f, -1.0f};
        return in;
    }());
    CHECK(p.formes().point == mini);
    hud.setHover(static_cast<int>(Forme::Nova));
    hud.mouseMoved();  // (the mouse went there: its pointer counts again after the direction)
    steps(2, key);
    CHECK(p.formes().point == 0);
    step(keyUp);
    CHECK(p.forme() == Forme::Nova);
    hud.setHover(-1);
    // A pause over an open wheel (the key held, Mini pointed, the key let go during the pause): the game goes on
    // with the wheel closed on the form she was in.
    step(keyDown);
    steps(3, [&] {
        PlayerInput in = key;
        in.move = {0.0f, -1.0f};
        return in;
    }());
    CHECK(p.formes().point == mini);
    hud.interrupt(p);  // GameScene::onResume, and every frame drawn while the game is not played
    steps(8);
    CHECK(!p.formes().wheel);
    CHECK(p.forme() == Forme::Nova);
    // … and with the key still held when the game goes on: closed all the same, the key counts again once let go.
    step(keyDown);
    steps(3, [&] {
        PlayerInput in = key;
        in.move = {0.0f, -1.0f};
        return in;
    }());
    hud.interrupt(p);
    steps(30, key);
    CHECK(!p.formes().wheel);
    CHECK(p.forme() == Forme::Nova);
    step(keyUp);
    steps(3);
    step(keyDown);
    CHECK(p.formes().wheel);
    step(keyUp);
    steps(3);
    // The window loses the focus over a wheel held open, Mini pointed (the key is let go with it, and steps are played
    // before the pause opens): GameScene interrupts first — closed on the form she is in. (FormesHud alone is checked
    // here: no test covers the calls in GameScene::handleEvent, skipped headless, and in GameScene::fixedUpdate, which
    // needs a real pad unplugged.)
    const PlayerInput keyAndUp = [&] {
        PlayerInput in = key;
        in.move = {0.0f, -1.0f};
        return in;
    }();
    CHECK(p.forme() == Forme::Nova);
    step(keyDown);
    steps(3, keyAndUp);
    CHECK(p.formes().point == mini);
    hud.interrupt(p);
    step(keyUp);
    steps(8);
    CHECK(!p.formes().wheel);
    CHECK(p.forme() == Forme::Nova);
    // … and the pad unplugged, its button held: interrupted at each step until its screen opens.
    step(keyDown);
    steps(3, keyAndUp);
    CHECK(p.formes().point == mini);
    for (int i = 0; i < 4; ++i) {
        hud.interrupt(p);
        step();
    }
    CHECK(!p.formes().wheel);
    CHECK(p.forme() == Forme::Nova);
    steps(3);
    const size_t pure = played.size();  // up to here, nothing but the frames (and one impact's stop)
    const uint64_t hashPure = simulationStateHash(w);

    // In the saddle: the badge arms nothing (the wheel does not open by itself at the dismount), the refusal shows.
    const EnemyDefinition* d = env.content.enemy("drake_coureur");
    CHECK(d != nullptr && d->mount.has_value());
    CHECK(p.mountUp(w, std::make_shared<const EnemyDefinition>(*d), d->mount->hp, d->mount->stamina, p.feet(), 1.0f));
    steps(30);
    CHECK(!p.formeWheelAllowed());
    CHECK(p.formes().refused <= 0.0f);
    hud.askBadge(p);
    CHECK(!hud.mouseHolds());
    step();
    CHECK(p.formes().refused > 0.0f);
    CHECK(!p.formes().wheel);
    steps(120);
    CHECK(p.formes().refused <= 0.0f);
    step(keyDown);  // the key too: refused, shown
    CHECK(p.formes().refused > 0.0f);
    CHECK(!p.formes().wheel);
    step(keyUp);
    CHECK(p.dismount(w));
    steps(120);
    CHECK(!p.formes().wheel);
    CHECK(p.forme() == Forme::Nova);
    // A blow closes the wheel the badge opened: the mouse lets go (it does not open again once the blow is over).
    hud.askBadge(p);
    steps(6);
    CHECK(p.formes().wheel);
    DamageInfo blow;
    blow.amount = 1.0f;
    blow.source = p.center() + Vec2{20.0f, 0.0f};
    CHECK(p.hurt(w, blow));
    steps(30);  // (the blow's own stop first: steps the world does not play)
    CHECK(!p.formes().wheel);
    CHECK(!hud.mouseHolds());
    steps(240);
    CHECK(!p.formes().wheel);
    CHECK(p.forme() == Forme::Nova);

    // The frames written are all there is: played again in a fresh world, they give the same visit, step for step
    // (what a replay is), through the form's own bit.
    bool carried = false;
    for (const InputFrame& f : played) carried = carried || (f.held & kForm) != 0;
    CHECK(carried);
    World again;
    GameWorld& w2 = again.make(level());
    run(w2, 60);
    w2.player().grantForme(Forme::Mini);
    ReplayRecorder rec;
    rec.begin("test_formes", std::string(64, 'a'), makeUuidV4(), w2.gameplaySeed());
    for (size_t i = 0; i < pure; ++i) {
        if (i == 12) w2.hitStop(0.05f);  // the same stop, at the same step
        rec.recordInput(played[i]);
        stepWorld(w2, played[i], kDt);
        rec.tick(w2);
    }
    CHECK(simulationStateHash(w2) == hashPure);
    rec.finish(w2, w2.timer().elapsed());
    // A replay's file keeps the recorded actions only (InputFrame::kActions): the form's bit never comes out of one.
    // A visit of the Outremonde is not recorded (no ranking there); a run of the campaign never carries the bit, and
    // a file tampered to carry it loses it at reading.
    const ReplayData file = rec.take();
    CHECK(file.inputs.size() == pure);
    std::string why;
    const auto back = ReplayData::decode(file.encode(), &why);
    if (!back) std::printf("  replay illisible : %s\n", why.c_str());
    CHECK(back.has_value());
    if (back) {
        CHECK(back->inputs.size() == pure);
        bool kept = false, same = true;
        const uint32_t mask = (1u << InputFrame::kActions) - 1u;
        for (size_t i = 0; i < pure && i < back->inputs.size(); ++i) {
            kept = kept || ((back->inputs[i].held | back->inputs[i].pressed | back->inputs[i].released) & kForm) != 0;
            same = same && back->inputs[i].held == (played[i].held & mask) && back->inputs[i].moveY == played[i].moveY;
        }
        CHECK(!kept);
        CHECK(same);
    }
}

TEST_CASE("formes: a direction held wins over the pointer left on a disc; the key held through a blow is no refusal, a click is") {
    World env;
    GameWorld& w = env.make(level());
    run(w, 60);
    Player& p = w.player();
    p.grantForme(Forme::Mini);
    p.grantForme(Forme::Foreuse);
    FormesHud hud;
    const auto step = [&](const PlayerInput& in = {}) { stepWorld(w, hud.frame(InputFrame::fromPlayerInput(in), in, p), kDt); };
    const auto steps = [&](int n, const PlayerInput& in = {}) {
        for (int i = 0; i < n; ++i) step(in);
    };
    PlayerInput key, keyDown, keyUp;
    key.held[static_cast<int>(Action::Form)] = true;
    keyDown = key;
    keyDown.pressed[static_cast<int>(Action::Form)] = true;
    keyUp.released[static_cast<int>(Action::Form)] = true;
    const uint8_t mini = static_cast<uint8_t>(Forme::Mini), foreuse = static_cast<uint8_t>(Forme::Foreuse);
    PlayerInput toMini = key, toForeuse = key;
    toMini.move = outremonde::formeInfo(Forme::Mini).dir;
    toForeuse.move = outremonde::formeInfo(Forme::Foreuse).dir;

    // The pointer rests on Mini's disc; the keyboard asks for the Foreuse: the Foreuse.
    step(keyDown);
    CHECK(p.formes().wheel);
    hud.setHover(static_cast<int>(Forme::Mini));
    steps(3, key);
    CHECK(p.formes().point == mini);
    steps(3, toForeuse);
    CHECK(p.formes().point == foreuse);
    steps(2, key);  // the direction let go (a step before the key, say): the pointer left on Mini says nothing
    CHECK(p.formes().point == foreuse);
    steps(30, key);  // (the wheel's own grace over: nothing pointed — still not the pointer's disc)
    CHECK(p.formes().point == 0);
    hud.mouseMoved();  // … until the mouse moves again: its disc
    steps(2, key);
    CHECK(p.formes().point == mini);
    // The pointer rests on the centre (Nova): Mini can still be taken with a direction.
    hud.setHover(static_cast<int>(Forme::Nova));
    steps(3, key);
    CHECK(p.formes().point == 0);
    steps(3, toMini);
    CHECK(p.formes().point == mini);
    PlayerInput letGo = keyUp;
    letGo.move = toMini.move;
    step(letGo);
    CHECK(!p.formes().wheel);
    CHECK(p.forme() == Forme::Mini);
    hud.setHover(-1);
    // Back to herself for what follows (a blow costs Mini two hearts).
    step(keyDown);
    steps(40, key);
    step(keyUp);
    CHECK(p.forme() == Forme::Nova);
    steps(60);

    // A blow: the wheel cannot open. The key pressed and held through it is no refusal — it opens as soon as it may.
    DamageInfo blow;
    blow.amount = 1.0f;
    blow.source = p.center() + Vec2{20.0f, 0.0f};
    CHECK(p.hurt(w, blow));
    steps(12);  // (the blow's own stop first: steps the world does not play)
    CHECK(!p.formeWheelAllowed());
    step(keyDown);
    CHECK(p.formes().refused <= 0.0f);
    CHECK(!p.formes().wheel);
    step(keyUp);
    // … a click on the badge at that moment arms nothing: that refusal shows.
    CHECK(!p.formeWheelAllowed());
    hud.askBadge(p);
    CHECK(!hud.mouseHolds());
    step();
    CHECK(p.formes().refused > 0.0f);
    CHECK(!p.formes().wheel);
    // … and the key held on: open once the blow is over, with no second press.
    bool opened = false;
    for (int i = 0; i < 360 && !opened; ++i) {
        step(key);
        opened = p.formes().wheel;
    }
    CHECK(opened);
    step(keyUp);
    CHECK(!p.formes().wheel);
    CHECK(p.forme() == Forme::Nova);
}

TEST_CASE("formes: the quick object does not fire under the open wheel; a wire stops no ray") {
    // (Partie::apresPas reads the frame itself: Haut + Interagir with the wheel open is the wheel's.)
    World env;
    GameWorld& w = env.make(level({obj("fil", "wire", {240, 760, 96, 4})}));
    run(w, 30);
    CHECK(w.physics().raycast({288.0f, 700.0f}, {288.0f, 790.0f}) == std::nullopt);  // down through the wire: nothing
    CHECK(w.physics().raycast({288.0f, 700.0f}, {288.0f, 820.0f}).has_value());        // the floor under it
    auto partie = std::make_shared<outremonde::Partie>();
    w.outremonde = partie;
    partie->demarrer(w, 0);
    partie->etat.sac.ajouter(outremonde::Catalogue::jeu(), "fiole", 1);
    partie->etat.barre[0] = "fiole";
    Player& p = w.player();
    p.grantForme(Forme::Mini);
    p.health = 1;
    const uint32_t interact = 1u << static_cast<int>(Action::Interact);
    const int before = partie->etat.sac.compte("fiole");
    CHECK(before == 1);
    stepWorld(w, frame(0, 0, kForm, kForm), kDt);
    CHECK(p.formes().wheel);
    stepWorld(w, frame(0, -1, kForm | interact, interact), kDt);
    CHECK(partie->etat.sac.compte("fiole") == before);  // not drunk: the direction pointed Mini
    CHECK(p.formes().point == static_cast<uint8_t>(Forme::Mini));
    // Form let go with Haut still held and Interagir pressed in that very step: the form is taken, nothing is drunk.
    stepWorld(w, frame(0, -1, interact, interact, kForm), kDt);
    CHECK(!p.formes().wheel);
    CHECK(p.forme() == Forme::Mini);
    CHECK(partie->etat.sac.compte("fiole") == before);
    run(w, 30);
    stepWorld(w, frame(0, -1, interact, interact), kDt);  // the wheel closed: the quick object again
    CHECK(partie->etat.sac.compte("fiole") == before - 1);
}

TEST_CASE("formes: the phoenix feather never raises Nova inside the rock — her last ground is one that holds herself") {
    // A wall with a pipe one tile high at the floor; behind it, a room.
    const auto build = [] {
        return level({obj("mur", "solid", {320, 600, 64, 184}), obj("tuyau", "crevice", {320, 784, 64, 16}, Json{{"style", "tuyau"}}),
                      obj("plafond", "solid", {384, 760, 200, 8})});
    };
    const auto feather = [](GameWorld& w) {
        auto partie = std::make_shared<outremonde::Partie>();
        w.outremonde = partie;
        partie->demarrer(w, 0);
        CHECK(partie->etat.sac.ajouter(outremonde::Catalogue::jeu(), "plume", 1) == 0);  // nothing left out
        CHECK(partie->etat.sac.compte("plume") == 1);
        return partie;
    };
    const MoveOptions hers;
    {
        World env;
        GameWorld& w = env.make(build());
        auto partie = feather(w);
        Player& p = w.player();
        run(w, 60);
        p.grantForme(Forme::Mini);
        wheel(w, 0, -1);
        CHECK(p.forme() == Forme::Mini);
        run(w, 20);
        const float outside = p.feet().x;
        for (int i = 0; i < 400 && p.box.center().x < 352.0f; ++i) stepWorld(w, frame(1, 0), kDt);  // into the pipe
        CHECK(p.box.center().x >= 352.0f);
        CHECK(p.box.center().x < 384.0f);
        CHECK(p.grounded());
        const int lives = partie->etat.vies;
        p.kill(w);
        run(w, 400);
        CHECK(p.alive());
        CHECK(partie->etat.vies == lives);                      // the feather, not a life
        CHECK(partie->etat.sac.compte("plume") == 0);
        CHECK(p.forme() == Forme::Nova);                        // herself, where she last stood as one who fits
        CHECK(p.feet().x < 320.0f);
        CHECK(p.feet().x > outside - 1.0f);
        CHECK(!w.physics().overlapsSolid(p.box, hers));
    }
    {
        // No ground of hers known (the visit starts in the pipe, as Mini): she is given Mini again rather than a wall.
        World env;
        LevelData l = build();
        GameWorld& w = env.make(l);
        auto partie = feather(w);
        Player& p = w.player();
        p.setFormes(w, formeBit(Forme::Mini), Forme::Mini);
        p.box = Rect::fromBottomCenter({352.0f, 800.0f}, p.box.size());
        p.prevBox = p.box;
        p.vel = {};
        run(w, 30);
        CHECK(p.grounded());
        p.kill(w);
        run(w, 400);
        CHECK(p.alive());
        CHECK(partie->etat.sac.compte("plume") == 0);
        CHECK(p.forme() == Forme::Mini);
        CHECK(!w.physics().overlapsSolid(p.box, p.moveOptions()));
        CHECK(std::abs(p.feet().x - 352.0f) < 2.0f);
    }
    {
        // On a wire over a pit: the ground kept is the one before the wire.
        World env;
        GameWorld& w = env.make(level({obj("fil", "wire", {240, 700, 160, 4}), obj("marche", "solid", {200, 700, 40, 100})}));
        auto partie = feather(w);
        Player& p = w.player();
        p.setFormes(w, formeBit(Forme::Mini), Forme::Mini);
        p.box = Rect::fromBottomCenter({220.0f, 700.0f}, p.box.size());
        p.prevBox = p.box;
        run(w, 30);
        CHECK(p.grounded());
        for (int i = 0; i < 300 && p.box.center().x < 320.0f; ++i) stepWorld(w, frame(1, 0), kDt);
        CHECK(p.grounded());
        CHECK(std::abs(p.box.bottom() - 700.0f) < 0.5f);  // on the wire
        p.kill(w);
        run(w, 400);
        CHECK(p.alive());
        CHECK(p.forme() == Forme::Nova);
        CHECK(p.feet().x < 246.0f);  // on the step (its edge at most: half her width), not in the air over the pit
        run(w, 60);
        CHECK(std::abs(p.box.bottom() - 700.0f) < 0.5f);
    }
}

TEST_CASE("formes: the portable beacon is refused where only a form fits — Nova returns as herself") {
    // The same wall and pipe: Mini inside the pipe, then Nova on the open ground before it.
    World env;
    GameWorld& w = env.make(level({obj("mur", "solid", {320, 600, 64, 184}), obj("tuyau", "crevice", {320, 784, 64, 16}, Json{{"style", "tuyau"}}),
                                   obj("plafond", "solid", {384, 760, 200, 8}), obj("butee", "solid", {64, 600, 16, 200})}));
    auto partie = std::make_shared<outremonde::Partie>();
    w.outremonde = partie;
    partie->demarrer(w, 0);
    CHECK(partie->etat.sac.ajouter(outremonde::Catalogue::jeu(), "balise", 3) == 0);
    Player& p = w.player();
    const auto use = [&] {
        InputFrame f;
        f.command = outremonde::Commande::utiliser(outremonde::kSac, 0).pack();
        stepWorld(w, f, kDt);
    };
    run(w, 60);
    const Vec2 open = p.feet();
    p.grantForme(Forme::Mini);
    wheel(w, 0, -1);
    CHECK(p.forme() == Forme::Mini);
    run(w, 20);
    for (int i = 0; i < 400 && p.box.center().x < 352.0f; ++i) stepWorld(w, frame(1, 0), kDt);  // into the pipe
    CHECK(p.box.center().x >= 352.0f);
    CHECK(p.box.center().x < 384.0f);
    run(w, 10);
    CHECK(p.grounded());
    use();
    CHECK(!partie->etat.camp);
    CHECK(partie->etat.sac.compte("balise") == 3);  // refused and kept
    CHECK(partie->avis() == "La balise portable se pose là où tu tiens sous ta propre forme.");
    // Mini on the open ground, where Nova fits too: accepted (the form is not what is refused, the place is).
    p.box = Rect::fromBottomCenter(open, p.box.size());
    p.prevBox = p.box;
    p.vel = {};
    run(w, 30);
    CHECK(p.grounded());
    CHECK(p.forme() == Forme::Mini);
    use();
    CHECK(partie->etat.camp);
    CHECK(partie->etat.sac.compte("balise") == 2);
    CHECK(std::abs(partie->etat.campX - p.feet().x) < 0.5f);
    // Mini flush against a wall of the open ground: Nova is wider — set a little to the side, where she stands clear.
    for (int i = 0; i < 1200 && p.box.x > 80.01f; ++i) stepWorld(w, frame(-1, 0), kDt);
    run(w, 10);
    CHECK(p.box.x <= 80.01f);  // stopped by « butee »
    CHECK(p.grounded());
    use();
    CHECK(partie->etat.sac.compte("balise") == 1);
    CHECK(partie->etat.campX > p.feet().x + 1.0f);
    CHECK(!w.physics().overlapsSolid(Rect::fromBottomCenter(Vec2{partie->etat.campX, partie->etat.campY}, p.baseConfig().size)));
}

TEST_CASE("formes: a crystal heart past the ten gives a life, and says so") {
    World env;
    GameWorld& w = env.make(level());
    auto partie = std::make_shared<outremonde::Partie>();
    w.outremonde = partie;
    partie->demarrer(w, outremonde::kCoeursMax - outremonde::kCoeursDepart - 1);  // one short of the ten
    Player& p = w.player();
    run(w, 10);
    CHECK(p.maxHealth() == outremonde::kCoeursMax - 1);
    const int lives = partie->etat.vies;
    const auto maximum = [&] {  // the pickup's own title, « Cœur de cristal : +1 cœur maximum ! », on screen
        return std::count_if(w.messages().begin(), w.messages().end(), [](const WorldMessage& m) { return m.text.find("maximum") != std::string::npos; });
    };
    grantHeartContainer(w, p, 1, p.center());  // a crystal heart taken (CollectibleEntity)
    run(w, 2);
    CHECK(p.maxHealth() == outremonde::kCoeursMax);
    CHECK(partie->etat.vies == lives);  // a heart: no life
    CHECK(maximum() == 1);
    w.messages().clear();  // (a message ages with the display, GameWorld::update — never with the steps)
    const int told = partie->avisCompte();
    grantHeartContainer(w, p, 1, p.center());  // one more, past the ten (the two behind Mini's pipes, once the seven others are taken)
    run(w, 2);
    CHECK(maximum() == 0);  // her maximum did not move: only the life is told
    CHECK(p.maxHealth() == outremonde::kCoeursMax);
    CHECK(partie->etat.vies == lives + 1);
    CHECK(partie->avisCompte() == told + 1);
    CHECK(partie->avis() == "Tu as déjà 10 cœurs : ce cœur de cristal devient une vie.");
    CHECK(partie->prendModifie());
    // At 99 lives nothing is promised.
    partie->etat.vies = outremonde::kViesMax;
    p.bonusHealth += 1;
    run(w, 2);
    CHECK(partie->etat.vies == outremonde::kViesMax);
    CHECK(partie->avis() == "Tu as déjà 10 cœurs et 99 vies.");
}

TEST_CASE("formes: in the Outremonde the wheel's command keeps its key — a power set on it has none, and says why") {
    ContentDatabase& c = content();
    InputBindings base = InputBindings::defaults();
    const SDL_Scancode formKey = base.keys[static_cast<int>(Action::Form)].front();
    const PadBinding formPad = base.pad[static_cast<int>(Action::Form)].front();
    CHECK(baseCommandOfKey(base, formKey).empty());  // not a command of a level of the campaign
    CHECK(baseCommandOfKey(base, formKey, kScopeRun | kScopeOutremonde) == actionLabel(Action::Form));
    CHECK(!baseCommandOfPad(base, formPad, kScopeRun | kScopeOutremonde).empty());
    base.pad[static_cast<int>(Action::Form)] = {PadBinding::button(SDL_GAMEPAD_BUTTON_LEFT_PADDLE2)};  // a button no other command has
    const PadBinding formPad2 = base.pad[static_cast<int>(Action::Form)].front();
    CHECK(baseCommandOfPad(base, formPad2).empty());
    CHECK(baseCommandOfPad(base, formPad2, kScopeRun | kScopeOutremonde) == actionLabel(Action::Form));
    LevelData om = level();
    om.id = outremonde::kLevelId;
    om.startPowers = {"dash"};
    LevelData other = om;
    other.id = "ailleurs";
    CHECK(powerKeyScope(om) == (kScopeRun | kScopeOutremonde));
    CHECK(powerKeyScope(other) == kScopeRun);
    PowerKeyOverrides mine;
    mine.setKey(om.id, "dash", formKey);
    mine.setPad(om.id, "dash", formPad2);
    mine.setKey(other.id, "dash", formKey);
    const PowerKeyMap there = levelPowerKeys(om, c, base, &mine), elsewhere = levelPowerKeys(other, c, base, &mine);
    const ResolvedPowerKey* a = there.find("dash");
    const ResolvedPowerKey* b = elsewhere.find("dash");
    CHECK(a != nullptr && b != nullptr);
    if (a && b) {
        CHECK(a->key == SDL_SCANCODE_UNKNOWN);                  // the command wins…
        CHECK(a->keyCommand == actionLabel(Action::Form));      // … and the screen of the keys says which
        CHECK(a->padCommand == actionLabel(Action::Form));
        CHECK(b->key == formKey);                               // anywhere else the key is the power's
        CHECK(b->keyCommand.empty());
    }
    // A power moved by another one never lands on the wheel's key either.
    LevelData many = om;
    many.startPowers.clear();
    for (const char* id : {"dash", "wave", "time_slow", "shield", "decoy", "grapple"})
        if (c.power(id) && powerUsesKey(*c.power(id))) many.startPowers.push_back(id);
    PowerKeyOverrides same;
    for (const std::string& id : many.startPowers) same.setKey(many.id, id, SDL_SCANCODE_K);
    for (const ResolvedPowerKey& r : levelPowerKeys(many, c, base, &same).powers) CHECK(r.key != formKey);
}

TEST_CASE("formes: a recoin is its own room wherever it touches its neighbour's cell (the smallest room holds the point)") {
    const LevelData l = outremondeLevel();
    if (l.objects.empty()) return;
    const Layout lay = Layout::of(l);
    int recoins = 0;
    for (size_t i = 0; i < lay.rooms.size(); ++i) {
        const outremonde::Room& r = lay.rooms[i];
        if (r.id.rfind("recoin_", 0) != 0) continue;
        ++recoins;
        for (float y = r.rect.y + 4.0f; y < r.rect.bottom(); y += 8.0f)
            for (float x = r.rect.x + 4.0f; x < r.rect.right(); x += 8.0f) CHECK(lay.roomAt({x, y}) == static_cast<int>(i));
        // … and just outside it, the room is another one (or the rock).
        CHECK(lay.roomAt({r.rect.x - 40.0f, r.rect.center().y}) != static_cast<int>(i));
        CHECK(lay.roomAt({r.rect.right() + 40.0f, r.rect.center().y}) != static_cast<int>(i));
    }
    CHECK(recoins == 6);
    {  // The pit dug under a recoin's floor (the wire's) is the recoin's: falling in it does not visit the room below.
        const auto id = [&](Vec2 at) {
            const int i = lay.roomAt(at);
            return i >= 0 ? lay.rooms[static_cast<size_t>(i)].id : std::string();
        };
        const auto wire = std::find_if(lay.rooms.begin(), lay.rooms.end(), [](const outremonde::Room& r) { return r.id == "recoin_-308_114"; });
        CHECK(wire != lay.rooms.end());
        if (wire != lay.rooms.end()) {  // counted from it: every place shifts when the world grows north or west
            const Vec2 at{wire->rect.x + 118.0f, wire->rect.y + 106.0f};
            CHECK(id(at) == "recoin_-308_114");
            CHECK(id(at + Vec2{0.0f, 60.0f}) == "r-5_3");
        }
    }
    // Every other point of the world still gives the room it gave: where two rooms hold it, the smaller.
    for (const outremonde::Room& r : lay.rooms) {
        const int at = lay.roomAt(r.rect.center());
        CHECK(at >= 0);
        if (at >= 0) CHECK(lay.rooms[static_cast<size_t>(at)].rect.w * lay.rooms[static_cast<size_t>(at)].rect.h <= r.rect.w * r.rect.h + 0.5f);
    }
}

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
                const FormesHud::Layout first = FormesHud::layout(g.ui, Forme::Nova, true, keys);
                for (int i = 0; i < outremonde::kFormes; ++i)
                    for (const bool owned : {true, false}) {
                        const FormesHud::Layout l = FormesHud::layout(g.ui, static_cast<Forme>(i), owned, keys);
                        // No text under 11.5 px on screen, whatever the window: the rooms are those of the texts at
                        // these sizes.
                        const float small = g.ui.s(FormesHud::petit(g.ui)), body = g.ui.s(FormesHud::courant(g.ui));
                        CHECK(small >= 11.49f);
                        CHECK(body >= 11.49f);
                        CHECK(l.keys.h >= g.ui.text().measureWrapped(keys, FontFace::Body, small, l.keys.w).y - 0.5f);
                        CHECK(l.opens.h >= g.ui.text().measureWrapped(FormesHud::opensOf(static_cast<Forme>(i), owned), FontFace::Body, body, l.opens.w).y - 0.5f);
                        if (const std::string lim = FormesHud::limitOf(static_cast<Forme>(i), owned); !lim.empty())
                            CHECK(l.limit.h >= g.ui.text().measureWrapped(lim, FontFace::Body, body, l.limit.w).y - 0.5f);
                        // Whatever form is shown, and with the mouse's last line as with the key's, the scroll and its
                        // discs stand at the same places: what the mouse is tested against is what is drawn.
                        CHECK(l.panel == first.panel);
                        CHECK(l.at == first.at);
                        CHECK(FormesHud::layout(g.ui, static_cast<Forme>(i), owned, FormesHud::keysOf(app.input(), true)).at == first.at);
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
                        ok = ok && g.ui.s(l.titleFont) >= 11.5f - 0.01f && g.ui.s(l.nameFont) >= 11.5f - 0.01f;  // (960×540: the title asks for more than its 20)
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
        // A save edited by hand to own the Ressort, which no room of this world gives (its guardian, the Horloge sans
        // aiguilles, waits in the Cité): not believed. The world gives Mini (the antre) and, from the other files
        // (metadata ailleurs.formes), the Hélico of the bergerie (2.237), the Boule of the palais (Sables), the Géante of
        // the fonderie (Forge), the Foreuse of the collecteur (Conduits) and the Poisson of the gouffre (Lacs) (2.241).
        CHECK(outremonde::formesOffered(built) == (formeBit(Forme::Mini) | formeBit(Forme::Helico) | formeBit(Forme::Boule) |
                                                   formeBit(Forme::Geante) | formeBit(Forme::Foreuse) | formeBit(Forme::Poisson)));
        CHECK(!(outremonde::formesOffered(built) & formeBit(Forme::Ressort)));
        s.formes.owned = formeBit(Forme::Ressort);
        s.formes.current = Forme::Ressort;
        CHECK(s.write());
        {
            std::unique_ptr<Scene> scene = makeOutremonde(g);
            CHECK(scene != nullptr);
            if (scene) {
                GameScene* game = static_cast<GameScene*>(scene.get());
                app.pushScene(std::move(scene));
                app.runFrames(20);
                CHECK(game->world() != nullptr);
                if (game->world()) {
                    CHECK(!game->world()->player().formes().any());
                    CHECK(game->world()->player().forme() == Forme::Nova);
                }
                app.popScene();
                app.runFrames(3);
            }
        }
        s = Save::load();
        s.formes = {};
        s.taken.insert(guardian);
        // Her explored map as the save holds it, with one cell seen in a room she never entered: the arrival that gives
        // Mini saves at once, and must not write the map before it is read (it was rebuilt from the rooms entered).
        size_t seenFar = s.map.size();
        {
            ExploredMap grid;
            grid.reset(built.bounds);
            CHECK(s.mapCols == grid.cols);
            CHECK(s.map.size() >= grid.seen.size());  // 2.208: the save's map spans the depths too, below this file's rows
            const Layout lay = Layout::of(built);
            for (const outremonde::Room& r : lay.rooms)
                if (seenFar == s.map.size() && r.kind == "salle" && !s.visited.contains(r.id)) {
                    const int c = static_cast<int>((r.rect.center().x - grid.bounds.x) / grid.cell);
                    const int row = static_cast<int>((r.rect.center().y - grid.bounds.y) / grid.cell);
                    seenFar = static_cast<size_t>(row * grid.cols + c);
                }
            CHECK(seenFar < s.map.size());
            if (seenFar < s.map.size()) s.map[seenFar] = 1;
        }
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
            CHECK(seenFar < game->explored().seen.size() && game->explored().seen[seenFar] != 0);
            {
                const Save kept = Save::load();  // (visit 0: written on arrival, with the form)
                CHECK(kept.mapCols == game->explored().cols);
                CHECK(seenFar < kept.map.size() && kept.map[seenFar] != 0);
            }
            Player& p = w->player();
            CHECK(p.formes().owns(Forme::Mini));
            CHECK(!p.formes().owns(Forme::Foreuse));  // won in the Conduits only
            CHECK(!p.formes().owns(Forme::Ressort));
            // The badge: drawn, inside the screen, off everything the HUD draws.
            const Rect badge = game->formesHud().badge();
            CHECK(badge.w > 0.0f);
            CHECK(badge.x >= 0.0f);
            CHECK(badge.right() <= g.ui.screenW());
            CHECK(badge.bottom() <= g.ui.screenH());
            // Its two lines at their sizes (11.5 px at least, at 1280×720 too): it is as high and as wide as they are.
            {
                const Vec2 l1 = g.ui.text().measure("Forme : Nova", FontFace::Bold, g.ui.s(FormesHud::courant(g.ui)));
                const float l2 = g.ui.text().measure("C", FontFace::Body, g.ui.s(FormesHud::petit(g.ui))).y;
                CHECK(g.ui.s(FormesHud::petit(g.ui)) >= 11.49f);
                CHECK(badge.h >= l1.y + l2);
                CHECK(badge.w >= l1.x);
            }
            // The parchment is the one of the Application that plays (loaded again at each visit).
            CHECK(FormesHud::scrollTexture() != nullptr);
            CHECK(FormesHud::scrollTexture() == app.resources().texture("sprites/objects/outremonde_parchemin.png").get());
            std::vector<Rect> taken;
            game->hud().occupied(taken);
            for (const Rect& t : taken)  // (its own place is among them: what the bosses' floating bars keep off)
                CHECK(t == badge || !(t.w > 0.0f && t.h > 0.0f && t.intersects(badge)));
            if (visit == 0) {  // « Mode concentré » hides the titles: the announcement waits for them, never used up unseen
                g.settings.gameplay.focusMode = true;
                bool early = false;
                for (int i = 0; i < 500; ++i) {
                    app.runFrames(1);
                    for (const WorldMessage& m : w->messages()) early = early || m.text == "Forme Mini";
                }
                CHECK(!early);
                g.settings.gameplay.focusMode = false;
            }
            // A guardian beaten before her form existed: Mini is told on arrival, once (visit 0), and never over
            // another title — it waits for the region's name to end.
            {
                bool told = false, two = false;
                for (int i = 0; i < (visit == 0 ? 900 : 300) && !told; ++i) {
                    app.runFrames(1);
                    int titles = 0;
                    for (const WorldMessage& m : w->messages())
                        if ((m.style == WorldMessage::Style::Title || m.style == WorldMessage::Style::Boss) && m.age < m.duration) {
                            ++titles;
                            told = told || m.text == "Forme Mini";
                        }
                    two = two || titles > 1;
                }
                CHECK(told == (visit == 0));
                CHECK(!two);
            }
            const auto mouse = [&](Uint32 type, Vec2 at) {
                SDL_Event e{};
                e.type = type;
                if (type == SDL_EVENT_MOUSE_MOTION) {
                    e.motion.x = at.x;
                    e.motion.y = at.y;
                    e.motion.xrel = 1.0f;
                } else {
                    e.button.button = SDL_BUTTON_LEFT;
                    e.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
                    e.button.x = at.x;
                    e.button.y = at.y;
                }
                SDL_PushEvent(&e);
            };
            const auto click = [&](Vec2 at) {
                mouse(SDL_EVENT_MOUSE_MOTION, at);
                app.runFrames(2);
                mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, at);
                app.runFrames(2);
                mouse(SDL_EVENT_MOUSE_BUTTON_UP, at);
                app.runFrames(2);
            };
            if (visit == 0) {
                CHECK(p.forme() == Forme::Nova);
                // « Mode concentré »: no badge (the wheel still opens with its command).
                g.settings.gameplay.focusMode = true;
                app.runFrames(2);
                CHECK(game->formesHud().badge().empty());
                g.settings.gameplay.focusMode = false;
                app.runFrames(60);  // the HUD's blocks back in their places (the badge stands clear of them)
                CHECK(!game->formesHud().badge().empty());
                {  // … and it stands still (it never keeps off its own place of the frame before)
                    const Rect was = game->formesHud().badge();
                    for (int i = 0; i < 6; ++i) {
                        app.runFrames(1);
                        CHECK(game->formesHud().badge() == was);
                    }
                }
                // The whole path, with the mouse alone: its pointer hidden until it moves, the badge clicked, the
                // wheel open (nothing of the arrows over it), Mini's disc under the pointer then clicked.
                CHECK(game->hidesCursor());
                mouse(SDL_EVENT_MOUSE_MOTION, game->formesHud().badge().center());
                app.runFrames(2);
                CHECK(!game->hidesCursor());
                std::vector<Rect> avoid;
                if (game->notificationAvoid(avoid)) {  // the banner of an invitation keeps off the badge
                    const Rect b = game->formesHud().badge();
                    CHECK(std::any_of(avoid.begin(), avoid.end(), [&](const Rect& r) { return r.x == b.x && r.y == b.y && r.w == b.w; }));
                }
                w->hint("Un tuyau trop étroit pour Nova.", 30.0f);  // (the sign beside a pipe speaks where the wheel is opened)
                app.runFrames(3);
                CHECK(!game->hud().hintRects().empty());
                click(game->formesHud().badge().center());
                app.runFrames(6);
                CHECK(p.formes().wheel);
                CHECK(game->formesHud().wheelShown());
                CHECK(game->hud().hintRects().empty());  // nothing of the level's messages under the open wheel
                w->messages().clear();
                CHECK(!game->hidesCursor());
                CHECK(game->bossArrowDrawn().empty());
                CHECK(game->enemyArrowsDrawn().empty());
                const FormesHud::Layout l = FormesHud::layout(g.ui, Forme::Nova, true, FormesHud::keysOf(app.input(), true));
                const Vec2 disc = l.at[static_cast<size_t>(Forme::Mini)];
                mouse(SDL_EVENT_MOUSE_MOTION, disc);
                app.runFrames(6);
                CHECK(p.formes().point == static_cast<uint8_t>(Forme::Mini));  // pointed through the frames
                CHECK(p.forme() == Forme::Nova);
                click(disc);
                app.runFrames(10);
                CHECK(!p.formes().wheel);
                CHECK(p.forme() == Forme::Mini);
                CHECK(!game->formesHud().mouseHolds());
                CHECK(Save::load().formes.current == Forme::Mini);
                CHECK(Save::load().formes.owned == formeBit(Forme::Mini));
                // The badge again, then a click outside the scroll: closed as it was.
                click(game->formesHud().badge().center());
                app.runFrames(6);
                CHECK(p.formes().wheel);
                click({g.ui.screenW() - 6.0f, g.ui.screenH() * 0.5f});
                app.runFrames(10);
                CHECK(!p.formes().wheel);
                CHECK(p.forme() == Forme::Mini);
                // … and a click on the scroll itself, off its discs (on its title): « cliquer ailleurs » closes it too.
                click(game->formesHud().badge().center());
                app.runFrames(6);
                CHECK(p.formes().wheel);
                click(l.title.center());
                app.runFrames(10);
                CHECK(!p.formes().wheel);
                CHECK(p.forme() == Forme::Mini);
                // … and the badge clicked twice: open, then closed — it does not open again by itself.
                click(game->formesHud().badge().center());
                app.runFrames(6);
                CHECK(p.formes().wheel);
                click(game->formesHud().badge().center());
                app.runFrames(30);
                CHECK(!p.formes().wheel);
                CHECK(p.forme() == Forme::Mini);
                // A screen over an open wheel (the pause): when the game goes on, it is closed on the form she is in.
                click(game->formesHud().badge().center());
                app.runFrames(6);
                CHECK(p.formes().wheel);
                mouse(SDL_EVENT_MOUSE_MOTION, l.at[0]);  // the centre under the pointer: Nova pointed
                app.runFrames(6);
                CHECK(p.formes().point == 0);
                game->onResume();
                app.runFrames(10);
                CHECK(!p.formes().wheel);
                CHECK(p.forme() == Forme::Mini);
                // The pointer hides again once the mouse rests (2.5 s).
                app.runFrames(240);
                CHECK(game->hidesCursor());
                app.popScene();
                app.runFrames(3);
            } else {
                CHECK(p.forme() == Forme::Mini);  // the next visit starts in it
                CHECK(p.anim.set() != nullptr);
                if (p.anim.set()) CHECK(p.anim.set()->frameWidth == 16);  // her own small sheet
                // A life lost as Mini: she comes back to the balise as herself, and the save says so.
                p.kill(*w);
                for (int i = 0; i < 80 && app.topScene() == game; ++i) app.runFrames(5);
                app.runFrames(40);
                GameScene* again = dynamic_cast<GameScene*>(app.topScene());
                CHECK(again && again != game && again->world());
                if (again && again->world()) {
                    CHECK(again->world()->player().forme() == Forme::Nova);
                    CHECK(again->world()->player().formes().owns(Forme::Mini));
                }
                CHECK(Save::load().formes.current == Forme::Nova);
                CHECK(Save::load().formes.owned == formeBit(Forme::Mini));
                while (app.sceneCount() > 0) {
                    app.popScene();
                    app.runFrames(2);
                }
            }
        }
    }
    app.shutdown();
    std::filesystem::remove(Save::file(), ec);
}

TEST_CASE("formes: in the game — Mini won during a visit: kept at once, told after « VAINCU », in the next visit if she falls before; the arrows and the badge; the last life as Mini; a power on the wheel's key") {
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
        i18n::setLanguage(Language::French);
        std::string guardian, balise;
        {
            const Layout lay = Layout::of(built);
            for (const LevelObject& o : built.objects) {
                if (o.type == "enemy" && o.prop<bool>("boss", false)) {
                    const int at = lay.roomAt(o.rect.center());
                    if (at >= 0 && lay.rooms[static_cast<size_t>(at)].id == "antre") guardian = o.id;
                }
                if (o.type == "checkpoint" && balise.empty()) balise = o.id;
            }
        }
        CHECK(!guardian.empty());
        CHECK(!balise.empty());
        const uint16_t mini = formeBit(Forme::Mini);
        const auto titleOn = [](GameWorld& w, const std::string& text) {
            for (const WorldMessage& m : w.messages())
                if ((m.style == WorldMessage::Style::Title || m.style == WorldMessage::Style::Boss) && m.age < m.duration && (m.text == text || m.subtitle == text)) return true;
            return false;
        };
        const auto keysNotice = [](GameWorld& w) {
            for (const WorldMessage& m : w.messages())
                if (m.style == WorldMessage::Style::Hint && m.text.find("roue des formes") != std::string::npos) return true;
            return false;
        };
        // The scene that follows a life lost (the visit is made again).
        const auto next = [&](GameScene* from) -> GameScene* {
            for (int i = 0; i < 400 && app.topScene() == from; ++i) app.runFrames(5);
            app.runFrames(40);
            GameScene* again = dynamic_cast<GameScene*>(app.topScene());
            return again && again != from && again->world() ? again : nullptr;
        };
        const auto mouse = [&](Uint32 type, Vec2 at) {
            SDL_Event e{};
            e.type = type;
            if (type == SDL_EVENT_MOUSE_MOTION) {
                e.motion.x = at.x;
                e.motion.y = at.y;
                e.motion.xrel = 1.0f;
            } else {
                e.button.button = SDL_BUTTON_LEFT;
                e.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
                e.button.x = at.x;
                e.button.y = at.y;
            }
            SDL_PushEvent(&e);
        };
        const auto click = [&](Vec2 at) {
            mouse(SDL_EVENT_MOUSE_MOTION, at);
            app.runFrames(2);
            mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, at);
            app.runFrames(2);
            mouse(SDL_EVENT_MOUSE_BUTTON_UP, at);
            app.runFrames(2);
        };

        std::unique_ptr<Scene> scene = makeOutremonde(g);
        CHECK(scene != nullptr);
        if (!scene) {
            app.shutdown();
            return;
        }
        GameScene* game = static_cast<GameScene*>(scene.get());
        app.pushScene(std::move(scene));
        app.runFrames(40);
        GameWorld* w = game->world();
        CHECK(w != nullptr);
        if (!w) {
            app.shutdown();
            return;
        }
        CHECK(!w->player().formes().any());
        CHECK(!keysNotice(*w));  // the keys as the game gives them: no power is on the wheel's
        // The guardian falls during this visit (its own object, beside her): Mini is hers at that step, and the save
        // holds it — with its title still to tell.
        {
            Player& p = w->player();
            Enemy* boss = w->spawnEnemy(std::string("aieule_racine"), p.feet() + Vec2{48.0f, 0.0f}, false, guardian);
            CHECK(boss != nullptr);
            if (boss) {
                w->startBoss(*boss);  // its fight, as when she walks into its den
                app.runFrames(3);
                boss->kill(*w);
            }
            bool early = false;
            for (int i = 0; i < 900 && !p.formes().owns(Forme::Mini); ++i) {  // (its fall plays first)
                app.runFrames(1);
                early = early || titleOn(*w, "Forme Mini");
            }
            CHECK(p.formes().owns(Forme::Mini));
            const Save kept = Save::load();
            CHECK(kept.taken.contains(guardian));
            CHECK(kept.formes.owned == mini);
            CHECK(kept.formes.annonce == mini);
            // « VAINCU » on screen: the form's title waits for its end.
            bool beaten = false;
            for (int i = 0; i < 150; ++i) {
                app.runFrames(1);
                beaten = beaten || titleOn(*w, "VAINCU");
                early = early || titleOn(*w, "Forme Mini");
            }
            CHECK(beaten);
            CHECK(!early);
            CHECK(titleOn(*w, "VAINCU"));  // (still on: she falls in its last second)
            CHECK(game->formesHud().badge().w > 0.0f);  // (the badge is there at once)
            // She falls before that end — late enough for « VAINCU » to end during her fall, while the world is still
            // being played: the title is not shown to a Nova who is falling, the visit is made again, and the save
            // still has it to tell.
            p.kill(*w);
            for (int i = 0; i < 2000 && app.topScene() == game; ++i) {
                if (game->world()) early = early || titleOn(*game->world(), "Forme Mini");
                app.runFrames(1);
            }
            CHECK(!early);
            CHECK(Save::load().formes.annonce == mini);
        }
        game = next(game);
        CHECK(game != nullptr);
        if (!game) {
            app.shutdown();
            return;
        }
        w = game->world();
        {
            Player& p = w->player();
            CHECK(p.formes().owns(Forme::Mini));
            CHECK(p.forme() == Forme::Nova);
            // … told in this one, once, after the region's name; then the save has nothing left to tell.
            bool told = false, two = false;
            for (int i = 0; i < 1500 && !told; ++i) {
                app.runFrames(1);
                int titles = 0;
                for (const WorldMessage& m : w->messages())
                    if ((m.style == WorldMessage::Style::Title || m.style == WorldMessage::Style::Boss) && m.age < m.duration) ++titles;
                two = two || titles > 1;
                told = titleOn(*w, "Forme Mini");
            }
            CHECK(told);
            CHECK(!two);
            CHECK(Save::load().formes.annonce == 0);
            CHECK(Save::load().formes.owned == mini);
            for (int i = 0; i < 1200 && titleOn(*w, "Forme Mini"); ++i) app.runFrames(1);  // its title over
            CHECK(!titleOn(*w, "Forme Mini"));

            // An enemy she met, now out of view below on the left (where the badge stands): its arrow is drawn, clear of
            // the badge — and the badge does not move for it.
            const int reachWas = g.settings.gameplay.enemyArrowReach;
            const bool arrowsWas = g.settings.gameplay.enemyArrows;
            g.settings.gameplay.enemyArrowReach = 0;  // no limit of rooms
            g.settings.gameplay.enemyArrows = true;
            Enemy* e = w->spawnEnemy(std::string("glowmite"), p.feet() + Vec2{70.0f, 0.0f}, true);
            CHECK(e != nullptr);
            app.runFrames(20);  // seen on screen: met
            const Rect badge = game->formesHud().badge();
            CHECK(badge.w > 0.0f);
            const uint32_t uid = e ? e->uid() : 0;
            int withArrow = 0;
            bool onBadge = false, moved = false;
            for (int i = 0; i < 90; ++i) {
                if (Enemy* away = w->findEnemy(uid); away && away->alive()) {  // held there, whatever the ground does
                    away->box.x = p.box.x - 1500.0f;
                    away->box.y = p.box.y + 1100.0f;
                    away->vel = {};
                }
                app.runFrames(1);
                if (!game->enemyArrowsDrawn().empty()) ++withArrow;
                for (const Rect& a : game->enemyArrowsDrawn()) onBadge = onBadge || a.intersects(game->formesHud().badge());
                moved = moved || !(game->formesHud().badge() == badge);
            }
            if (withArrow == 0) std::printf("  aucune flèche : ennemi %s\n", w->findEnemy(uid) ? "en vie" : "disparu");
            CHECK(withArrow > 30);
            CHECK(!onBadge);
            CHECK(!moved);
            // The wheel open: no arrow under it, and an invitation's banner keeps off its parchment.
            click(game->formesHud().badge().center());
            for (int i = 0; i < 6; ++i) {
                if (Enemy* away = w->findEnemy(uid); away && away->alive()) {
                    away->box.x = p.box.x - 1500.0f;
                    away->box.y = p.box.y + 1100.0f;
                    away->vel = {};
                }
                app.runFrames(1);
            }
            CHECK(p.formes().wheel);
            CHECK(game->enemyArrowsDrawn().empty());
            const Rect panel = game->formesHud().panel();
            CHECK(panel.w > 0.0f);
            std::vector<Rect> avoid;
            CHECK(!game->notificationAvoid(avoid));  // the banner waits: never on the parchment
            // Mini's disc clicked: Mini, kept.
            const FormesHud::Layout l = FormesHud::layout(g.ui, Forme::Nova, true, FormesHud::keysOf(app.input(), true));
            click(l.at[static_cast<size_t>(Forme::Mini)]);
            app.runFrames(10);
            CHECK(!p.formes().wheel);
            CHECK(game->formesHud().panel().empty());
            CHECK(game->notificationAvoid(avoid));  // … and may come again, off the badge
            CHECK(std::any_of(avoid.begin(), avoid.end(), [&](const Rect& r) { return r == game->formesHud().badge(); }));
            CHECK(p.forme() == Forme::Mini);
            CHECK(Save::load().formes.current == Forme::Mini);
            if (Enemy* away = w->findEnemy(uid)) away->kill(*w);
            g.settings.gameplay.enemyArrowReach = reachWas;
            g.settings.gameplay.enemyArrows = arrowsWas;
            app.runFrames(30);

            // Her last life lost as Mini: the Seuil, as herself — no balise, the form still hers.
            w->emit(balise, "checkpoint");
            app.runFrames(3);
            CHECK(Save::load().balise == balise);
            CHECK(w->outremonde != nullptr);
            if (w->outremonde) w->outremonde->etat.vies = 1;
            p.kill(*w);
        }
        game = next(game);
        CHECK(game != nullptr);
        {
            const Save kept = Save::load();
            CHECK(kept.formes.current == Forme::Nova);
            CHECK(kept.formes.owned == mini);
            CHECK(kept.balise.empty());
        }
        if (game) {
            CHECK(game->world()->player().forme() == Forme::Nova);
            CHECK(game->world()->player().formes().owns(Forme::Mini));
            // A power the player set on the wheel's key has none in the Outremonde: the next arrival says so, with where
            // to give it another.
            std::string power;
            for (const ResolvedPowerKey& k : game->powerKeys().powers)
                if (power.empty() && k.key != SDL_SCANCODE_UNKNOWN) power = k.power;
            CHECK(!power.empty());
            while (app.sceneCount() > 0) {
                app.popScene();
                app.runFrames(2);
            }
            if (!power.empty()) {
                const SDL_Scancode form = g.settings.input.keys[static_cast<int>(Action::Form)].front();
                g.powerKeyOverrides.setKey(outremonde::kLevelId, power, form);
                // … only of a power she has found (the save holds it): one still to find has no key to speak of.
                for (const bool found : {false, true}) {
                    if (found) {
                        Save s = Save::load();
                        s.powers.push_back(power);
                        CHECK(s.write());
                        app.runFrames(3);
                    }
                    std::unique_ptr<Scene> with = makeOutremonde(g);
                    CHECK(with != nullptr);
                    if (!with) continue;
                    GameScene* told = static_cast<GameScene*>(with.get());
                    app.pushScene(std::move(with));
                    app.runFrames(5);
                    CHECK(told->world() != nullptr);
                    if (told->world()) {
                        CHECK(keysNotice(*told->world()) == found);
                        const ResolvedPowerKey* k = told->powerKeys().find(power);
                        CHECK(k && k->key == SDL_SCANCODE_UNKNOWN && k->keyCommand == actionLabel(Action::Form));
                    }
                    app.popScene();
                    app.runFrames(3);
                }
                g.powerKeyOverrides.reset(outremonde::kLevelId, power);
            }
        }
        while (app.sceneCount() > 0) {
            app.popScene();
            app.runFrames(2);
        }
    }
    app.shutdown();
    std::filesystem::remove(Save::file(), ec);
}
