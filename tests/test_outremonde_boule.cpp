// L'Outremonde, étape 3 (docs/OUTREMONDE.md « Les formes de Nova »): the Boule form — its momentum, its bounce off a
// wall, what it keeps (powers, mounts) and what it leaves (attack, ladders), the gutter that carries it alone (a slope
// climbed with momentum, a ring gone around only when launched), the flap only its speed opens, the wheel (keys, stick,
// mouse), the save, and the simulation's hash.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>

#include <SDL3/SDL.h>

#include <cstdlib>

#include "engine/audio/AudioSystem.h"
#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/input/InputTypes.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/EntityFactory.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/levels/ObjectTypes.h"
#include "game/outremonde/Compagnons.h"
#include "game/outremonde/Formes.h"
#include "game/outremonde/FormesEntities.h"
#include "game/outremonde/FormesMonde.h"
#include "game/outremonde/ObjetsMonde.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "tests/TestFramework.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/OutremondeFormes.h"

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

LevelObject obj(const char* id, const char* type, Rect r, Json props = Json::object()) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = type == std::string("solid") ? "terrain" : "gameplay";
    o.rect = r;
    o.props = std::move(props);
    return o;
}

/// A flat floor at y = 800, Nova at x = 160, plus `objs`.
LevelData level(std::vector<LevelObject> objs = {}) {
    LevelData l = LevelData::makeEmpty("test_boule", "Test", "sylvanox");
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

/// The Boule won and taken with the wheel (Down), its change shown.
Player& boule(GameWorld& w) {
    run(w, 60);
    Player& p = w.player();
    p.grantForme(Forme::Boule);
    wheel(w, 0, 1);
    run(w, 60);
    return p;
}

/// On the floor at `x` (her centre), at rest.
void place(Player& p, float x) {
    p.leaveRail();
    p.box.x = x - p.box.w * 0.5f;
    p.box.y = kFloor - p.box.h;
    p.prevBox = p.box;
    p.vel = {};
}

Json props(const char* style, bool flip = false) {
    Json j = Json::object();
    j["style"] = style;
    if (flip) j["flip"] = true;
    return j;
}
}  // namespace

TEST_CASE("boule: playable, a ball of 14 px taken with Down — twice Nova's pace, slow to launch, long to stop, a brake when pushed back") {
    const outremonde::FormeInfo& info = outremonde::formeInfo(Forme::Boule);
    CHECK(info.ready);
    CHECK(info.jump);
    CHECK(!info.attack);
    CHECK(info.mount);
    CHECK(info.hurtFactor == 1);
    CHECK(outremonde::wheelPoint(0.0f, 1.0f) == Forme::Boule);

    World env;
    GameWorld& w = env.make(level());
    run(w, 60);
    Player& p = w.player();
    // Not won: the wheel does not open, Down gives nothing.
    wheel(w, 0, 1);
    CHECK(p.forme() == Forme::Nova);
    const float novaTop = p.config().maxRunSpeed;
    // Nova stops at once.
    run(w, 120, frame(1));
    CHECK(std::abs(p.vel.x - novaTop) < 1.0f);
    run(w, 24);
    CHECK(p.vel.x == 0.0f);

    boule(w);
    CHECK(p.forme() == Forme::Boule);
    CHECK(p.rolling());
    CHECK(std::abs(p.box.w - 14.0f) < 0.01f);
    CHECK(std::abs(p.box.h - 14.0f) < 0.01f);
    CHECK(std::abs(p.box.bottom() - kFloor) < 0.01f);
    CHECK(std::abs(p.config().maxRunSpeed - novaTop * 2.0f) < 0.01f);
    place(p, 200.0f);
    // Slow to launch: 0.4 s gives a third of its top speed…
    run(w, 48, frame(1));
    CHECK(p.vel.x > 85.0f);
    CHECK(p.vel.x < 115.0f);
    CHECK(p.vel.x < novaTop);
    // … 1.2 s all of it, and no more.
    run(w, 120, frame(1));
    CHECK(std::abs(p.vel.x - novaTop * 2.0f) < 1.0f);
    CHECK(p.state() == PlayerState::Run);
    // Let alone it rolls on: still fast after half a second, at rest only after 2.5 s.
    run(w, 60);
    CHECK(p.vel.x > 225.0f);
    CHECK(p.vel.x < 250.0f);
    run(w, 216);
    CHECK(p.vel.x > 0.0f);
    run(w, 40);
    CHECK(p.vel.x == 0.0f);
    CHECK(p.state() == PlayerState::Idle);
    // Pushed the other way it brakes — in 0.7 s, not at once.
    place(p, 200.0f);
    run(w, 168, frame(1));
    const float x0 = p.box.center().x;
    run(w, 60, frame(-1));
    CHECK(p.vel.x > 50.0f);  // half a second later it still rolls forward
    CHECK(p.box.center().x - x0 > 80.0f);
    run(w, 30, frame(-1));
    CHECK(p.vel.x < 0.0f);
}

TEST_CASE("boule: a wall met with speed sends it back; one short jump, no second one; it holds no wall") {
    World env;
    GameWorld& w = env.make(level({obj("mur", "solid", {700, 500, 32, 300})}));
    Player& p = boule(w);
    const float rise = [&] {
        const float floor = p.box.bottom();
        float top = floor;
        stepWorld(w, frame(0, 0, kJump, kJump), kDt);
        for (int i = 0; i < 150; ++i) {
            stepWorld(w, frame(0, 0, kJump), kDt);
            top = std::min(top, p.box.bottom());
        }
        return floor - top;
    }();
    CHECK(rise > 34.0f);
    CHECK(rise < 44.0f);
    // In the air a second press gives nothing.
    stepWorld(w, frame(0, 0, kJump, kJump), kDt);
    run(w, 12, frame(0, 0, kJump));
    const float vy = p.vel.y;
    stepWorld(w, frame(0, 0, kJump, kJump), kDt);
    CHECK(p.vel.y >= vy);
    run(w, 120);

    // Launched at the wall: sent back with 70 % of its speed.
    place(p, 200.0f);
    float before = 0.0f;
    bool back = false;
    for (int i = 0; i < 600 && !back; ++i) {
        before = p.vel.x;
        stepWorld(w, frame(p.box.center().x < 520.0f ? 1 : 0), kDt);
        back = p.vel.x < 0.0f;
    }
    CHECK(back);
    CHECK(before > 200.0f);
    CHECK(std::abs(p.vel.x + before * outremonde::kBounceKeep) < 6.0f);
    CHECK(p.box.right() <= 700.01f);
    CHECK(p.formes().bounce > 0.0f);
    // It rolls away from it, never held against it.
    run(w, 30);
    CHECK(p.state() != PlayerState::WallSlide);
    CHECK(p.box.right() < 690.0f);
    // Slowly against it: it just stops there.
    place(p, 690.0f);
    bool sent = false;
    for (int i = 0; i < 120; ++i) {
        stepWorld(w, frame(1), kDt);
        sent = sent || p.vel.x < 0.0f;
    }
    CHECK(!sent);
    CHECK(std::abs(p.box.right() - 700.0f) < 0.01f);
    // In the air against it, pushing: it falls, it does not slide down the wall.
    stepWorld(w, frame(1, 0, kJump, kJump), kDt);
    bool held = false;
    for (int i = 0; i < 100; ++i) {
        stepWorld(w, frame(1, 0, kJump), kDt);
        held = held || p.state() == PlayerState::WallSlide;
    }
    CHECK(!held);
}

TEST_CASE("boule: her powers and her mounts stay hers; in the saddle she does not roll") {
    World env;
    GameWorld& w = env.make(level());
    Player& p = boule(w);
    CHECK(env.content.power("dash") != nullptr);
    p.grantPower(*env.content.power("dash"));
    const uint32_t dash = 1u << static_cast<int>(Action::Dash);
    const float x0 = p.box.center().x;
    stepWorld(w, frame(1, 0, dash, dash), kDt);
    CHECK(p.state() == PlayerState::Dash);
    run(w, 40, frame(1, 0, dash));
    CHECK(p.box.center().x - x0 > 30.0f);
    CHECK(p.forme() == Forme::Boule);
    run(w, 400);
    const EnemyDefinition* d = env.content.enemy("drake_coureur");
    CHECK(d != nullptr);
    if (!d || !d->mount) return;
    CHECK(p.mountUp(w, std::make_shared<const EnemyDefinition>(*d), d->mount->hp, d->mount->stamina, p.feet(), 1.0f));
    CHECK(p.mount() != nullptr);
    CHECK(!p.rolling());
    run(w, 30);
    CHECK(p.forme() == Forme::Boule);
    CHECK(p.dismount(w));
    run(w, 30);
    CHECK(p.forme() == Forme::Boule);
    CHECK(p.rolling());
    CHECK(std::abs(p.box.w - 14.0f) < 0.01f);
}

TEST_CASE("boule: a gutter's slope — nothing for Nova, climbed by the Boule with momentum, rolled back down without") {
    // A ledge six tiles over the floor, a slope up to it.
    const std::vector<LevelObject> objs = {obj("corniche", "solid", {900, 704, 400, 96}), obj("pente", "om_gouttiere", {740, 704, 160, 96}, props("pente"))};
    {
        // Nova walks through it and stops at the ledge's wall.
        World env;
        GameWorld& w = env.make(level(objs));
        run(w, 60);
        Player& p = w.player();
        run(w, 720, frame(1));
        CHECK(std::abs(p.box.right() - 900.0f) < 0.01f);
        CHECK(std::abs(p.box.bottom() - kFloor) < 0.01f);
    }
    World env;
    GameWorld& w = env.make(level(objs));
    Player& p = boule(w);
    GutterEntity* g = dynamic_cast<GutterEntity*>(w.entity("pente"));
    CHECK(g != nullptr);
    if (!g) return;
    CHECK(!g->loop());
    CHECK(g->length() > 180.0f);
    CHECK(std::abs(g->at(0.0f).y - (kFloor - 7.0f)) < 0.01f);
    CHECK(std::abs(g->at(g->length()).y - (704.0f - 7.0f)) < 0.01f);
    CHECK(std::abs(g->at(g->length()).x - 900.0f) < 0.01f);

    // Launched from afar: carried up, set down on the ledge.
    bool carried = false, up = false, inRock = false;
    for (int i = 0; i < 600 && !up; ++i) {
        stepWorld(w, frame(1), kDt);
        carried = carried || p.formes().rail != nullptr;
        inRock = inRock || w.physics().overlapsSolid(p.box, {});
        up = p.grounded() && std::abs(p.box.bottom() - 704.0f) < 0.5f && p.box.center().x > 900.0f;
    }
    CHECK(carried);
    CHECK(up);
    CHECK(!inRock);
    CHECK(p.formes().rail == nullptr);
    CHECK(p.vel.x > 0.0f);
    // From the ledge it carries her back down, faster and faster.
    place(p, 0.0f);
    p.box.x = 960.0f;
    p.box.y = 704.0f - p.box.h;
    p.prevBox = p.box;
    carried = false;
    float fastest = 0.0f;
    for (int i = 0; i < 600 && p.box.center().x > 700.0f; ++i) {
        stepWorld(w, frame(-1), kDt);
        carried = carried || p.formes().rail != nullptr;
        fastest = std::max(fastest, p.vel.length());
    }
    CHECK(carried);
    CHECK(p.box.center().x <= 700.0f);
    CHECK(fastest > 250.0f);
    run(w, 30);
    CHECK(std::abs(p.box.bottom() - kFloor) < 0.5f);

    // From its foot, without momentum: she goes a little way up and rolls back, as long as she tries.
    place(p, 700.0f);
    float highest = kFloor;
    up = false;
    for (int i = 0; i < 960; ++i) {
        stepWorld(w, frame(1), kDt);
        highest = std::min(highest, p.box.bottom());
        up = up || (p.grounded() && p.box.bottom() < 710.0f);
    }
    CHECK(!up);
    CHECK(highest < kFloor - 4.0f);   // she did start up it
    CHECK(highest > 704.0f + 30.0f);  // and never came near its top
    // A jump lets go of it.
    place(p, 300.0f);
    bool left = false;
    for (int i = 0; i < 600 && !left; ++i) {
        const bool on = p.formes().rail != nullptr && p.box.bottom() < kFloor - 24.0f;
        stepWorld(w, on ? frame(1, 0, kJump, kJump) : frame(1), kDt);
        left = on && p.formes().rail == nullptr;
    }
    CHECK(left);
    CHECK(p.state() == PlayerState::Jump);
    CHECK(p.vel.y < 0.0f);
}

TEST_CASE("boule: a slope turned the other way; she falls onto a gutter and is carried; a blow lets go of it") {
    // It rises to the left, to a ledge on that side.
    World env;
    GameWorld& w = env.make(level({obj("corniche", "solid", {300, 720, 300, 80}), obj("pente", "om_gouttiere", {600, 720, 140, 80}, props("pente", true))}));
    Player& p = boule(w);
    place(p, 1200.0f);
    bool up = false;
    for (int i = 0; i < 720 && !up; ++i) {
        stepWorld(w, frame(-1), kDt);
        up = p.grounded() && std::abs(p.box.bottom() - 720.0f) < 0.5f && p.box.center().x < 600.0f;
    }
    CHECK(up);
    // Dropped over its middle: it takes her where she lands, and down she goes.
    p.box.x = 670.0f - p.box.w * 0.5f;
    p.box.y = 640.0f;
    p.prevBox = p.box;
    p.vel = {};
    bool carried = false;
    for (int i = 0; i < 240 && !carried; ++i) {
        stepWorld(w, frame(), kDt);
        carried = p.formes().rail != nullptr;
    }
    CHECK(carried);
    CHECK(p.box.bottom() < kFloor - 10.0f);
    // A blow on it: she is let go (and falls as anybody).
    DamageInfo blow;
    blow.amount = 1.0f;
    blow.source = p.center() + Vec2{20.0f, 0.0f};
    CHECK(p.hurt(w, blow));
    run(w, 14);  // (the blow's own stop first: steps the world does not play)
    CHECK(p.formes().rail == nullptr);
    CHECK(p.state() == PlayerState::Hurt);
    run(w, 240);
    CHECK(std::abs(p.box.bottom() - kFloor) < 0.5f);
    // Herself again on it: it lets her go as well.
    place(p, 900.0f);
    for (int i = 0; i < 600 && !p.formes().rail; ++i) stepWorld(w, frame(-1), kDt);
    CHECK(p.formes().rail != nullptr);
    wheel(w, 0, 0);
    CHECK(p.forme() == Forme::Nova);
    run(w, 2);
    CHECK(p.formes().rail == nullptr);
}

TEST_CASE("boule: a ring is gone around only by a Boule launched fast enough — otherwise she comes back out where she went in") {
    const std::vector<LevelObject> objs = {obj("anneau", "om_gouttiere", {700, 704, 160, 96}, props("looping"))};
    World env;
    GameWorld& w = env.make(level(objs));
    Player& p = boule(w);
    GutterEntity* g = dynamic_cast<GutterEntity*>(w.entity("anneau"));
    CHECK(g != nullptr);
    if (!g) return;
    CHECK(g->loop());
    // What it asks of her: most of her top speed, not all of it.
    const float need = g->ringSpeed(p.config());
    CHECK(need > p.config().maxRunSpeed * 0.75f);
    CHECK(need < p.config().maxRunSpeed * 0.95f);
    CHECK(need > outremonde::kFlapSpeed);

    // Launched from afar: around it (over its top, upside down for a moment) and out the other side.
    float highest = kFloor;
    bool carried = false, leftward = false;
    for (int i = 0; i < 900 && p.box.center().x < 880.0f; ++i) {
        stepWorld(w, frame(1), kDt);
        if (p.formes().rail) {
            carried = true;
            highest = std::min(highest, p.box.y);
            leftward = leftward || p.vel.x < -50.0f;
        }
    }
    CHECK(carried);
    CHECK(highest < 704.0f + 1.0f);  // the top of its rectangle
    CHECK(leftward);                 // (over the top she goes the other way)
    CHECK(p.box.center().x >= 880.0f);
    CHECK(p.formes().rail == nullptr);
    CHECK(p.vel.x > 0.0f);
    run(w, 20);
    CHECK(std::abs(p.box.bottom() - kFloor) < 0.5f);

    // From close by: she rises along its far side, comes back down, and is put out where she came in.
    place(p, 640.0f);
    highest = kFloor;
    carried = false;
    bool out = false;
    for (int i = 0; i < 900 && !out; ++i) {
        const bool was = p.formes().rail != nullptr;
        stepWorld(w, frame(!carried ? 1 : 0), kDt);
        carried = carried || p.formes().rail != nullptr;
        if (p.formes().rail) highest = std::min(highest, p.box.y);
        out = was && !p.formes().rail;
    }
    CHECK(carried);
    CHECK(out);
    CHECK(highest < kFloor - 30.0f);  // she did go up it
    CHECK(highest > 704.0f + 20.0f);  // never over its top
    CHECK(p.vel.x < 0.0f);
    CHECK(p.box.center().x < 705.0f);
    // Nova herself: it is nothing to her.
    wheel(w, 0, 0);
    CHECK(p.forme() == Forme::Nova);
    run(w, 60);
    place(p, 640.0f);
    bool taken = false;
    for (int i = 0; i < 360; ++i) {
        stepWorld(w, frame(1), kDt);
        taken = taken || p.formes().rail != nullptr;
    }
    CHECK(!taken);
    CHECK(p.box.center().x > 880.0f);
    CHECK(std::abs(p.box.bottom() - kFloor) < 0.5f);
}

TEST_CASE("boule: a flap is a wall for everybody — only a Boule launched at it pushes it open, and it shuts behind her") {
    const std::vector<LevelObject> objs = {obj("linteau", "solid", {1000, 0, 16, 752}), obj("battant", "om_battant", {1000, 752, 16, 48})};
    World env;
    GameWorld& w = env.make(level(objs));
    run(w, 60);
    Player& p = w.player();
    FlapEntity* flap = dynamic_cast<FlapEntity*>(w.entity("battant"));
    CHECK(flap != nullptr);
    if (!flap) return;
    // Nova, running: a wall. With her dash too.
    run(w, 840, frame(1));
    CHECK(std::abs(p.box.right() - 1000.0f) < 0.01f);
    CHECK(!flap->open());
    CHECK(env.content.power("dash") != nullptr);
    p.grantPower(*env.content.power("dash"));
    const uint32_t dash = 1u << static_cast<int>(Action::Dash);
    place(p, 900.0f);
    stepWorld(w, frame(1, 0, dash, dash), kDt);
    CHECK(p.state() == PlayerState::Dash);
    run(w, 60, frame(1, 0, dash));
    CHECK(p.box.right() <= 1000.01f);
    CHECK(!flap->open());
    run(w, 300);

    // The Boule from close by (under the speed it asks): sent back by it.
    boule(w);
    place(p, 960.0f);
    bool back = false;
    for (int i = 0; i < 240 && !back; ++i) {
        stepWorld(w, frame(1), kDt);
        back = p.vel.x < 0.0f;
    }
    CHECK(back);
    CHECK(!flap->open());
    CHECK(p.box.right() <= 1000.01f);
    // Launched from afar: through it, and it shuts behind her.
    place(p, 300.0f);
    bool opened = false;
    for (int i = 0; i < 720 && p.box.x < 1040.0f; ++i) {
        stepWorld(w, frame(1), kDt);
        opened = opened || flap->open();
    }
    CHECK(opened);
    CHECK(p.box.x >= 1040.0f);
    CHECK(p.vel.x > outremonde::kFlapSpeed);
    run(w, 60, frame(1));
    CHECK(!flap->open());
    // … from the other side as well, and shut again: Nova is kept out.
    run(w, 400);
    place(p, 1600.0f);
    for (int i = 0; i < 720 && p.box.right() > 990.0f; ++i) stepWorld(w, frame(-1), kDt);
    CHECK(p.box.right() <= 990.0f);
    run(w, 400);
    CHECK(!flap->open());
    wheel(w, 0, 0);
    CHECK(p.forme() == Forme::Nova);
    run(w, 60);
    place(p, 900.0f);
    run(w, 360, frame(1));
    CHECK(std::abs(p.box.right() - 1000.0f) < 0.01f);
}

TEST_CASE("boule: no room to change — under a low ceiling the wheel refuses Nova, and gives her back once out") {
    // One tile between the floor and the ceiling: the Boule rolls in, Nova does not fit.
    World env;
    GameWorld& w = env.make(level({obj("plafond", "solid", {300, 600, 300, 184})}));
    Player& p = boule(w);
    for (int i = 0; i < 600 && p.box.center().x < 440.0f; ++i) stepWorld(w, frame(1), kDt);
    CHECK(p.box.center().x >= 440.0f);
    CHECK(p.box.center().x < 600.0f);
    wheel(w, 0, 0);
    CHECK(p.forme() == Forme::Boule);
    CHECK(p.formes().refused > 0.0f);
    for (int i = 0; i < 900 && p.box.x < 640.0f; ++i) stepWorld(w, frame(1), kDt);
    CHECK(p.box.x >= 640.0f);
    wheel(w, 0, 0);
    CHECK(p.forme() == Forme::Nova);
    CHECK(std::abs(p.box.bottom() - kFloor) < 0.5f);
}

TEST_CASE("boule: the wheel with a stick and with the mouse; the save keeps it; a visit starts in it") {
    World env;
    GameWorld& w = env.make(level());
    run(w, 60);
    Player& p = w.player();
    p.grantForme(Forme::Mini);
    p.grantForme(Forme::Boule);
    CHECK(p.formes().owns(Forme::Boule));
    const uint8_t boule = static_cast<uint8_t>(Forme::Boule);
    // A stick pushed down past half of its travel points it; less points nothing.
    FormesHud hud;
    const auto step = [&](const PlayerInput& in) { stepWorld(w, hud.frame(InputFrame::fromPlayerInput(in), in, p), kDt); };
    PlayerInput key, keyDown, keyUp;
    key.held[static_cast<int>(Action::Form)] = true;
    keyDown = key;
    keyDown.pressed[static_cast<int>(Action::Form)] = true;
    keyUp.released[static_cast<int>(Action::Form)] = true;
    step(keyDown);
    CHECK(p.formes().wheel);
    PlayerInput stick = key;
    stick.move = {0.1f, 0.4f};
    for (int i = 0; i < 4; ++i) step(stick);
    CHECK(p.formes().point == 0);
    stick.move = {0.1f, 0.8f};
    for (int i = 0; i < 4; ++i) step(stick);
    CHECK(p.formes().point == boule);
    PlayerInput letGo = keyUp;
    letGo.move = stick.move;
    step(letGo);
    CHECK(p.forme() == Forme::Boule);
    run(w, 60);
    // Back to herself, then the mouse: the pointer on its disc, the key let go.
    step(keyDown);
    for (int i = 0; i < 40; ++i) step(key);
    step(keyUp);
    CHECK(p.forme() == Forme::Nova);
    run(w, 60);
    step(keyDown);
    hud.setHover(static_cast<int>(Forme::Boule));
    for (int i = 0; i < 3; ++i) step(key);
    CHECK(p.formes().point == boule);
    step(keyUp);
    CHECK(p.forme() == Forme::Boule);
    hud.setHover(-1);

    // The save: won, current, told.
    FormesSave s;
    s.owned = formeBit(Forme::Mini) | formeBit(Forme::Boule);
    s.current = Forme::Boule;
    s.annonce = formeBit(Forme::Boule);
    const Json j = s.toJson();
    CHECK(j.dump().find("\"boule\"") != std::string::npos);
    CHECK(FormesSave::fromJson(j) == s);
    CHECK(outremonde::formeFromId("boule") == Forme::Boule);
    // A visit's start: in it, quietly.
    World next;
    GameWorld& w2 = next.make(level());
    run(w2, 60);
    w2.player().setFormes(w2, s.owned, s.current);
    CHECK(w2.player().forme() == Forme::Boule);
    CHECK(w2.player().formes().morph <= 0.0f);
    // A room that names it offers it (the day one does).
    LevelData l = level();
    l.metadata = Json::object();
    l.metadata["outremonde"] = Json::object();
    l.metadata["outremonde"]["rooms"] = Json::array();
    Json room = Json::object();
    room["id"] = "reine";
    room["forme"] = "boule";
    l.metadata["outremonde"]["rooms"].push_back(room);
    CHECK(outremonde::formesOffered(l) == formeBit(Forme::Boule));
}

TEST_CASE("boule: its two objects are the Outremonde's own; its sheet has every clip of Nova's; the same inputs give the same run") {
    for (const char* id : {"om_gouttiere", "om_battant"}) {
        CHECK(ObjectTypes::find(id) == nullptr);
        for (const PaletteEntry& e : ObjectTypes::palette()) CHECK(e.type != id);
        CHECK(EntityFactory::create(obj("x", id, {160, 700, 64, 64})) != nullptr);
    }
    const auto site = FileUtil::readText(std::filesystem::path(COSMIC_SOURCE_DIR) / "server" / "src" / "objectTypes.json");
    CHECK(site.has_value());
    if (site)
        for (const char* id : {"\"om_gouttiere\"", "\"om_battant\""}) CHECK(site->find(id) == std::string::npos);

    World env;
    const AnimationSetPtr nova = env.res.animation("animations/nova.json"), ball = env.res.animation("animations/nova_boule.json");
    CHECK(nova != nullptr);
    CHECK(ball != nullptr);
    if (nova && ball) {
        CHECK(ball->frameWidth == 20);
        CHECK(ball->frameHeight == 20);
        for (const auto& [name, clip] : nova->clips) {
            if (!ball->clip(name)) std::printf("  nova_boule : il manque « %s »\n", name.c_str());
            CHECK(ball->clip(name) != nullptr);
        }
        for (const char* own : {"roll", "bounce"}) CHECK(ball->clip(own) != nullptr);
    }

    // A run over a slope, a ring and a flap, twice: the same hashes, step for step; a gutter that carries her is in them.
    const std::vector<LevelObject> objs = {obj("pente", "om_gouttiere", {500, 736, 120, 64}, props("pente")), obj("marche", "solid", {620, 736, 200, 64}),
                                           obj("anneau", "om_gouttiere", {1000, 704, 160, 96}, props("looping")),
                                           obj("battant", "om_battant", {1400, 752, 16, 48})};
    const auto play = [&](std::vector<uint64_t>& hashes) {
        World e;
        GameWorld& w = e.make(level(objs));
        boule(w);
        bool carried = false;
        for (int i = 0; i < 1100; ++i) {
            stepWorld(w, i % 190 == 150 ? frame(1, 0, kJump, kJump) : frame(i < 900 ? 1 : -1), kDt);
            carried = carried || w.player().formes().rail != nullptr;
            hashes.push_back(simulationStateHash(w));
        }
        return carried;
    };
    std::vector<uint64_t> a, b;
    CHECK(play(a));
    CHECK(play(b));
    CHECK(a == b);
    GameWorld& w = env.make(level(objs));
    Player& p = boule(w);
    GutterEntity* g = dynamic_cast<GutterEntity*>(w.entity("pente"));
    CHECK(g != nullptr);
    if (!g) return;
    const uint64_t loose = simulationStateHash(w);
    p.takeRail(*g, 10.0f, 120.0f);
    CHECK(p.formes().rail == g);
    const uint64_t on = simulationStateHash(w);
    CHECK(on != loose);
    // … and a level without a form hashes as it always did (nothing of this is in it): see « determinism ».
}

TEST_CASE("boule: the crown of the 99 lives sits just on top of her, upright, and follows her around a ring without a jump") {
    World env;
    GameWorld& w = env.make(level({obj("anneau", "om_gouttiere", {700, 704, 160, 96}, props("looping")), obj("om_couronne", "om_couronne", {0, 0, 32, 32})}));
    auto partie = std::make_shared<outremonde::Partie>();
    w.outremonde = partie;
    partie->demarrer(w, 0);
    Player& p = boule(w);
    auto* crown = dynamic_cast<outremonde::CouronneEntity*>(w.entity("om_couronne"));
    CHECK(crown != nullptr);
    if (!crown) return;
    CHECK(!crown->portee());
    partie->etat.vies = outremonde::kViesMax;
    run(w, 2);
    CHECK(crown->portee());
    place(p, 300.0f);
    run(w, 2);
    CHECK(std::abs(crown->posee(1.0f).x - 300.0f) < 0.01f);
    CHECK(std::abs(crown->posee(1.0f).y - (p.box.y + 2.0f)) < 0.01f);  // its foot 2 px into the ball
    // Rolling, then around the ring: over her at every image, never under her, no farther from the last image than she went.
    bool carried = false, over = true, smooth = true;
    float steps = 0.0f;
    Vec2 last = crown->posee(1.0f);
    for (int i = 0; i < 900 && p.box.center().x < 880.0f; ++i) {
        stepWorld(w, frame(1), kDt);
        carried = carried || p.formes().rail != nullptr;
        for (const float alpha : {0.25f, 0.5f, 0.75f, 1.0f}) {
            const Vec2 at = crown->posee(alpha);
            const Vec2 c = lerpv(p.prevBox.center(), p.box.center(), alpha);
            over = over && std::abs(at.x - c.x) < 0.01f && std::abs(at.y - (c.y - 5.0f)) < 0.01f;
            steps = std::max(steps, distance(at, last));
            last = at;
        }
    }
    smooth = steps < p.config().maxRunSpeed * 1.4f * kDt * 0.25f + 0.1f;
    CHECK(carried);
    CHECK(over);
    CHECK(smooth);
    CHECK(p.box.center().x >= 880.0f);
    // Nova herself: where it has always been, 5 px into her hair.
    wheel(w, 0, 0);
    CHECK(p.forme() == Forme::Nova);
    CHECK(std::abs(crown->posee(1.0f).y - (p.box.y + 5.0f)) < 0.01f);
}

TEST_CASE("boule: at full speed she misses no room, in the four directions; a beacon and a chest are taken while rolling") {
    // Two rooms side by side, one over the second: right, up (a slope), left, down.
    World env;
    GameWorld& w = env.make(level({obj("corniche", "solid", {1560, 704, 600, 96}), obj("pente", "om_gouttiere", {1400, 704, 160, 96}, props("pente")),
                                   obj("balise", "checkpoint", {700, 752, 24, 48}), obj("coffre", "om_coffre", {900, 768, 32, 32}, Json::parse(R"({"sorte":"bois"})"))}));
    auto partie = std::make_shared<outremonde::Partie>();
    w.outremonde = partie;
    partie->demarrer(w, 0);
    CHECK(partie->etat.sac.ajouter(partie->catalogue(), outremonde::Partie::cle("bois"), 1) == 0);
    outremonde::Layout lay;
    const auto room = [&](const char* id, Rect r) {
        outremonde::Room x;
        x.id = id;
        x.kind = "salle";
        x.rect = r;
        lay.rooms.push_back(x);
    };
    room("a", {0, 720, 1200, 240});
    room("b", {1200, 720, 1200, 240});
    room("c", {1200, 480, 1200, 240});
    Player& p = boule(w);
    std::vector<int> seen;
    bool lost = false, shown = true;
    const auto play = [&](int mx, uint32_t pressed) {
        stepWorld(w, frame(mx, 0, pressed, pressed), kDt);
        const int r = lay.roomAt(p.box.center());
        lost = lost || r < 0;
        if (seen.empty() || seen.back() != r) seen.push_back(r);
        w.update(kDt);
        shown = shown && w.camera().visibleArea(1920, 1080).contains(p.box.center());
    };
    place(p, 200.0f);
    auto* chest = dynamic_cast<outremonde::CoffreEntity*>(w.entity("coffre"));
    CHECK(chest != nullptr);
    if (!chest) return;
    float atBeacon = 0.0f, atChest = 0.0f;
    for (int i = 0; i < 1400 && !(p.grounded() && p.box.center().x > 1900.0f); ++i) {
        const bool before = w.checkpointId().empty(), shut = !chest->ouvert();
        const bool there = shut && p.box.center().x > 906.0f && p.box.center().x < 926.0f;
        play(1, there ? 1u << static_cast<int>(Action::Interact) : 0u);
        if (before && !w.checkpointId().empty()) atBeacon = p.vel.x;
        if (shut && chest->ouvert()) atChest = p.vel.x;
    }
    CHECK(w.checkpointId() == "balise");
    CHECK(atBeacon > 295.0f);  // she did not slow down for it
    CHECK(chest->ouvert());
    CHECK(atChest > 295.0f);
    CHECK(p.box.center().x > 1900.0f);
    CHECK(std::abs(p.box.bottom() - 704.0f) < 0.5f);
    for (int i = 0; i < 1400 && p.box.center().x > 300.0f; ++i) play(-1, 0);
    CHECK(p.box.center().x <= 300.0f);
    CHECK(!lost);
    CHECK(shown);  // the view keeps up with her
    CHECK((seen == std::vector<int>{0, 1, 2, 1, 0}));
}

TEST_CASE("boule: dead, moved, changed or the gutter gone in the middle of a ring — nothing carries her any more") {
    World env;
    const std::vector<LevelObject> objs = {obj("anneau", "om_gouttiere", {700, 704, 160, 96}, props("looping")), obj("balise", "checkpoint", {400, 752, 24, 48})};
    GameWorld& w = env.make(level(objs));
    Player& p = boule(w);
    const auto midRing = [&] {
        place(p, 300.0f);
        for (int i = 0; i < 600 && !(p.formes().rail && p.box.y < 730.0f); ++i) stepWorld(w, frame(1), kDt);
        return p.formes().rail != nullptr;
    };
    const auto freed = [&] {
        const outremonde::FormeState& f = p.formes();
        return !f.rail && f.railKey == 0 && !f.railMark && f.railS == 0.0f && f.railV == 0.0f;
    };
    // Elsewhere at once (a way back, a travel): let go there and then, and she falls as anybody.
    CHECK(midRing());
    p.teleportTo({1200.0f, 700.0f});
    CHECK(freed());
    run(w, 120);
    CHECK(freed());
    CHECK(std::abs(p.box.bottom() - kFloor) < 0.5f);
    CHECK(std::abs(p.box.center().x - 1200.0f) < 200.0f);
    // Another form.
    CHECK(midRing());
    CHECK(p.takeForme(w, Forme::Nova));
    CHECK(freed());
    CHECK(p.takeForme(w, Forme::Boule));
    run(w, 200);
    // Dead: let go at once; she comes back at the beacon, as herself, and the Boule rolls again as before.
    CHECK(midRing());
    CHECK(w.checkpointId() == "balise");
    p.kill(w);
    CHECK(p.state() == PlayerState::Dead);
    CHECK(freed());
    const Vec2 fell = p.box.center();
    run(w, 30);
    CHECK(distance(p.box.center(), fell) < 0.01f);  // she stays where she fell
    for (int i = 0; i < 1200 && !(p.alive() && p.state() != PlayerState::Respawn); ++i) stepWorld(w, frame(), kDt);
    CHECK(p.alive());
    CHECK(p.forme() == Forme::Nova);
    CHECK(freed());
    CHECK(std::abs(p.box.center().x - 412.0f) < 40.0f);
    run(w, 60);
    wheel(w, 0, 1);
    CHECK(p.forme() == Forme::Boule);
    run(w, 60);
    CHECK(midRing());
    // The gutter taken away under her (an event): let go at the next step, nothing read of it any more.
    w.entity("anneau")->removed = true;
    run(w, 3);
    CHECK(freed());
    run(w, 200);
    CHECK(std::abs(p.box.bottom() - kFloor) < 0.5f);

    // What a save keeps: the forms and the one she is in, nothing of the gutter; the visit starts on her feet.
    FormesSave s;
    s.owned = formeBit(Forme::Boule);
    s.current = Forme::Boule;
    const std::string kept = s.toJson().dump();
    CHECK(kept.find("rail") == std::string::npos);
    CHECK(kept.find("gouttiere") == std::string::npos);
    World next;
    GameWorld& w2 = next.make(level(objs));
    run(w2, 60);
    w2.player().setFormes(w2, s.owned, s.current);
    CHECK(w2.player().forme() == Forme::Boule);
    CHECK(w2.player().formes().rail == nullptr);
}

TEST_CASE("boule: a flap never shuts on anyone — Nova back to herself in it, a creature, a pushed block: it waits; a companion is not held") {
    const std::vector<LevelObject> objs = {obj("linteau", "solid", {1000, 0, 16, 752}), obj("battant", "om_battant", {1000, 752, 16, 48})};
    World env;
    GameWorld& w = env.make(level(objs));
    Player& p = boule(w);
    FlapEntity* flap = dynamic_cast<FlapEntity*>(w.entity("battant"));
    CHECK(flap != nullptr);
    if (!flap) return;
    const auto shut = [&] { return w.physics().overlapsSolid(Rect{1004, 760, 8, 30}, {}); };
    const auto through = [&] {  // launched, up to its middle
        place(p, 300.0f);
        for (int i = 0; i < 720 && p.box.center().x < 1006.0f; ++i) stepWorld(w, frame(1), kDt);
        return flap->open();
    };
    CHECK(shut());
    // Stopped in it, and herself again there: open as long as she stands in it.
    CHECK(through());
    p.vel = {};
    CHECK(p.takeForme(w, Forme::Nova));
    CHECK(!w.physics().overlapsSolid(p.box, {}));
    run(w, 600);
    CHECK(flap->open());
    CHECK(!shut());
    CHECK(p.forme() == Forme::Nova);
    CHECK(p.box.intersects(flap->box));
    // She walks out: it shuts, a wall for her again.
    run(w, 60, frame(1));
    CHECK(!p.box.intersects(flap->box));
    run(w, 60);
    CHECK(!flap->open());
    CHECK(shut());
    // A creature in it.
    CHECK(p.takeForme(w, Forme::Boule));
    CHECK(through());
    run(w, 6, frame(1));
    const EnemyDefinition* d = env.content.enemy("drake_coureur");
    CHECK(d != nullptr);
    if (!d) return;
    Enemy* e = w.spawnEnemy(*d, {1008.0f, kFloor}, false);
    CHECK(e != nullptr);
    if (!e) return;
    for (int i = 0; i < 240; ++i) {
        e->box.x = 1008.0f - e->box.w * 0.5f;  // it stays there
        e->box.y = kFloor - e->box.h;
        stepWorld(w, frame(), kDt);
        if (!flap->open()) break;
    }
    CHECK(flap->open());
    CHECK(!shut());
    e->box.x = 1500.0f;
    run(w, 60);
    CHECK(!flap->open());
    CHECK(shut());
    // A block pushed into it.
    CHECK(through());
    run(w, 12, frame(1));
    const uint32_t block = w.physics().add({1004, 768, 32, 32}, ColliderKind::Solid, 0, nullptr, true);
    run(w, 240);
    CHECK(flap->open());
    w.physics().setEnabled(block, false);
    run(w, 60);
    CHECK(!flap->open());

    // A companion that follows her through: it has no body, a flap shut behind her keeps nothing back.
    outremonde::CompanionRoles roles;
    roles.start("lumi", 1);
    const outremonde::Layout lay;
    const std::set<std::string> visited;
    place(p, 300.0f);
    for (int i = 0; i < 900; ++i) {
        stepWorld(w, frame(p.box.center().x < 1300.0f ? 1 : 0), kDt);
        roles.step(w, lay, visited, kDt);
    }
    CHECK(p.box.center().x > 1300.0f);
    CHECK(!flap->open());
    CHECK(roles.workers().size() == 1);
    if (!roles.workers().empty()) CHECK(distance(roles.workers().front().pos, p.box.center()) < 80.0f);
}

TEST_CASE("boule: a gutter shows as a way to the Boule alone") {
    World env;
    GameWorld& w = env.make(level({obj("pente", "om_gouttiere", {740, 704, 160, 96}, props("pente"))}));
    GutterEntity* g = dynamic_cast<GutterEntity*>(w.entity("pente"));
    CHECK(g != nullptr);
    if (!g) return;
    run(w, 60);
    CHECK(g->shown() == 0.0f);
    boule(w);
    CHECK(g->shown() == 1.0f);
    wheel(w, 0, 0);
    run(w, 60);
    CHECK(g->shown() == 0.0f);
}

// Pictures on request only (CLAUDE.md: no systematic screenshot): with COSMIC_BOULE_SHOTS=<folder>, a trial room played
// in a 960×540 window — the Boule rolling, sent back by a wall, on a slope, around a ring. Without it: nothing.
TEST_CASE("boule: pictures of a trial room, on request (COSMIC_BOULE_SHOTS)") {
    const char* dir = std::getenv("COSMIC_BOULE_SHOTS");
    if (!dir || !*dir) return;
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 960;
    cfg.height = 540;
    cfg.vsync = false;
    app.init(cfg);
    app.headlessDt = 1.0f / 60.0f;
    GameServices g(app);
    g.loadAll();
    app.onSceneRender = [&](bool covered) { g.ui.sceneInput = !covered; };
    PlayOptions opt;
    opt.level = level({obj("mur", "solid", {560, 640, 48, 160}), obj("corniche", "solid", {1000, 704, 240, 96}),
                       obj("pente", "om_gouttiere", {840, 704, 160, 96}, props("pente")), obj("anneau", "om_gouttiere", {1500, 704, 160, 96}, props("looping")),
                       obj("linteau", "solid", {1900, 560, 16, 192}), obj("battant", "om_battant", {1900, 752, 16, 48}),
                       obj("om_couronne", "om_couronne", {0, 0, 32, 32})});
    opt.spawn = Vec2{300.0f, kFloor};
    auto scene = std::make_unique<GameScene>(g, "test_boule", std::move(opt));
    GameScene* game = scene.get();
    app.pushScene(std::move(scene));
    app.runFrames(90);
    CHECK(game->world() != nullptr);
    if (!game->world()) return;
    GameWorld& w = *game->world();
    Player& p = w.player();
    auto partie = std::make_shared<outremonde::Partie>();
    w.outremonde = partie;
    partie->demarrer(w, 0);
    partie->etat.vies = outremonde::kViesMax;  // the crown of stars
    p.setFormeSheets(FormesHud::loadSheets(app.resources()));
    p.grantForme(Forme::Boule);
    CHECK(p.takeForme(w, Forme::Boule, true));
    const auto shot = [&](const char* name) {
        app.requestScreenshot((std::filesystem::path(dir) / name).string());
        app.runFrames(1);
    };
    const auto launch = [&](float x, float y, float vx) {
        p.leaveRail();
        p.box.x = x - p.box.w * 0.5f;
        p.box.y = y - p.box.h;
        p.prevBox = p.box;
        p.vel = {vx, 0.0f};
    };
    // The gutter as Nova sees it: set back.
    CHECK(p.takeForme(w, Forme::Nova, true));
    launch(790.0f, kFloor, 0.0f);
    app.runFrames(90);
    shot("boule_gouttiere_nova.png");
    CHECK(p.takeForme(w, Forme::Boule, true));
    // She rolls.
    launch(330.0f, kFloor, 300.0f);
    app.runFrames(24);
    shot("boule_roule.png");
    // Sent back by the wall.
    for (int i = 0; i < 120 && p.formes().bounce <= 0.0f; ++i) app.runFrames(1);
    CHECK(p.formes().bounce > 0.0f);
    shot("boule_rebond.png");
    // Up the slope.
    launch(760.0f, kFloor, 300.0f);
    for (int i = 0; i < 120 && !(p.formes().rail && p.box.bottom() < kFloor - 40.0f); ++i) app.runFrames(1);
    CHECK(p.formes().rail != nullptr);
    shot("boule_pente.png");
    // Around the ring.
    launch(1440.0f, kFloor, 300.0f);
    for (int i = 0; i < 160 && !(p.formes().rail && p.box.y < 730.0f); ++i) app.runFrames(1);
    CHECK(p.formes().rail != nullptr);
    shot("boule_looping.png");
    // Through the flap.
    launch(1800.0f, kFloor, 300.0f);
    for (int i = 0; i < 120 && p.box.center().x < 1904.0f; ++i) app.runFrames(1);
    shot("boule_battant.png");
    app.popScene();
    app.runFrames(3);
}
