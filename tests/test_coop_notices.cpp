// 2.131 (docs/COOP.md « Une indication pour toute l'équipe »): in a team, a notice that a player's passing gives (a sign's
// hint, a gate's, the sealed portal's, an event's message at each passing) counts for the whole team: shown once (to all),
// never again to a teammate passing there later; what is done (a secret, a checkpoint) is counted once. Alone, as before.
// Display only: nothing of it is read by the simulation (no version changes).

#include <memory>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/Entities.h"
#include "game/online/LevelFingerprint.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {

const char* kSign = "Brisez le cristal violet avec le Dash.";
const char* kZone = "Zone de test : un passage";

/// The flat test level (ground at y 800) with a sign that speaks by itself, a zone whose event fires at each passing (a
/// hint and 30 s more), a crystal to break with the dash and a secret.
LevelData notices() {
    LevelData l = LevelData::makeEmpty("test_coop", "Test", "sylvanox");
    l.intro.steps.clear();
    auto add = [&](const std::string& id, const std::string& type, Rect r, Json props) {
        LevelObject o;
        o.id = id;
        o.type = type;
        o.layer = "gameplay";
        o.rect = r;
        o.props = std::move(props);
        l.objects.push_back(o);
    };
    add("panneau", "sign", {700.0f, 776.0f, 24.0f, 24.0f}, Json{{"text", kSign}, {"auto", true}});
    add("zone", "trigger", {1000.0f, 704.0f, 64.0f, 96.0f}, Json{{"once", false}});
    add("cristal", "power_gate", {1300.0f, 704.0f, 32.0f, 96.0f}, Json{{"power", "dash"}});
    add("secret", "secret_area", {1500.0f, 704.0f, 64.0f, 96.0f}, Json::object());
    LevelEvent e;
    e.id = "ev";
    e.source = "zone";
    e.trigger = "enter";
    e.once = false;
    EventAction hint;
    hint.type = "hint";
    hint.params = Json{{"text", kZone}, {"duration", 1.0}};
    EventAction more;
    more.type = "addTime";
    more.params = Json{{"seconds", 30}};
    e.actions = {hint, more};
    l.events.push_back(e);
    return l;
}

struct World {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    int n = 1;

    /// `players` 1: alone (no team); 2 or 3: a team.
    explicit World(int players) : n(players) {
        content.reload();
        res.init(nullptr, &audio);
        WorldServices s{res, audio, content, nullptr, 0.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Play);
        if (players > 1) w->setTeamSize(players);
        w->setKeysPerSlot(true);
        w->load(notices());
        w->seedGameplay(levelSeed("test_coop"));
    }
    /// Steps, each followed by the display's update (as the game's frames: the messages age and go there).
    void idle(int ticks) {
        std::vector<InputFrame> f(static_cast<size_t>(n));
        for (int i = 0; i < ticks; ++i) {
            if (n > 1) stepTeam(*w, f.data(), n, kSimDt);
            else stepWorld(*w, f[0], kSimDt);
            w->update(kSimDt);
        }
    }
    Player& p(int i) { return n > 1 ? w->playerAt(i) : w->player(); }
    void place(int i, Vec2 feet) {
        p(i).teleportTo(feet);
        p(i).vel = {};
    }
    /// The messages of the world with this text (shown or not on this computer).
    int shown(const std::string& text) const {
        int k = 0;
        for (const WorldMessage& m : w->messages())
            if (m.text == text) ++k;
        return k;
    }
};

}  // namespace

TEST_CASE("coop notices (2.131): a sign read by a teammate is not read again to another passing there later") {
    World t(2);
    t.idle(60);
    t.place(1, {200.0f, 800.0f});
    t.place(0, {712.0f, 800.0f});  // player 1 reaches the sign: told (everybody sees it)
    t.idle(3);
    CHECK(t.shown(kSign) == 1);
    for (const WorldMessage& m : t.w->messages())
        if (m.text == kSign) CHECK(m.player == -1);
    t.idle(700);  // long gone
    CHECK(t.shown(kSign) == 0);
    t.place(0, {200.0f, 800.0f});
    t.place(1, {712.0f, 800.0f});  // the other one, far away then, passes there now: nothing
    t.idle(3);
    CHECK(t.shown(kSign) == 0);
    t.place(1, {200.0f, 800.0f});
    t.idle(3);
    t.place(0, {712.0f, 800.0f});  // the first one again: nothing either (the team knows)
    t.idle(3);
    CHECK(t.shown(kSign) == 0);
}

TEST_CASE("coop notices (2.131): alone, a sign still speaks at each passing (as before)") {
    World t(1);
    t.idle(60);
    t.place(0, {712.0f, 800.0f});
    t.idle(3);
    CHECK(t.shown(kSign) == 1);
    t.idle(700);
    CHECK(t.shown(kSign) == 0);  // gone: the one below is said again
    t.place(0, {200.0f, 800.0f});
    t.idle(3);
    t.place(0, {712.0f, 800.0f});
    t.idle(3);
    CHECK(t.shown(kSign) == 1);
}

TEST_CASE("coop notices (2.131): an event firing at each passing tells the team once, its other actions at each passing") {
    World t(2);
    t.idle(60);
    const float limit0 = t.w->timer().limit();
    t.place(1, {200.0f, 800.0f});
    t.place(0, {1030.0f, 800.0f});
    t.idle(3);
    CHECK(t.shown(kZone) == 1);
    CHECK(t.w->timer().limit() > limit0 + 29.0f);
    t.idle(240);
    CHECK(t.shown(kZone) == 0);
    t.place(1, {1030.0f, 800.0f});  // the teammate's passing: 30 s more, no message
    t.idle(3);
    CHECK(t.shown(kZone) == 0);
    CHECK(t.w->timer().limit() > limit0 + 59.0f);
    // Alone: the message at each passing, as before.
    World solo(1);
    solo.idle(60);
    solo.place(0, {1030.0f, 800.0f});
    solo.idle(3);
    CHECK(solo.shown(kZone) == 1);
    solo.idle(240);
    solo.place(0, {200.0f, 800.0f});
    solo.idle(3);
    solo.place(0, {1030.0f, 800.0f});
    solo.idle(3);
    CHECK(solo.shown(kZone) == 1);
}

TEST_CASE("coop notices (2.131): a crystal's hint once for the team; a secret counted once, whoever finds it") {
    World t(2);
    t.idle(60);
    auto* gate = dynamic_cast<PowerGateEntity*>(t.w->entity("cristal"));
    CHECK(gate != nullptr);
    if (!gate) return;
    const std::string crystal = "Ce cristal est trop solide... un Dash pourrait le briser.";
    {
        GameWorld::PlayerScope s(*t.w, 0);
        gate->onPowerHit(*t.w, "melee", gate->box);  // player 1 strikes it with its blade: told
    }
    CHECK(t.shown(crystal) == 1);
    t.idle(800);  // the hint gone, its cooldown too
    CHECK(t.shown(crystal) == 0);
    {
        GameWorld::PlayerScope s(*t.w, 1);
        gate->onPowerHit(*t.w, "melee", gate->box);  // player 2, later: not told again
    }
    CHECK(t.shown(crystal) == 0);
    // The secret: found by one, counted once for the team, not announced again to the other.
    t.place(0, {1530.0f, 800.0f});
    t.idle(3);
    CHECK(t.w->stats().secrets == 1);
    t.idle(400);
    t.place(1, {1530.0f, 800.0f});
    t.idle(3);
    CHECK(t.w->stats().secrets == 1);
    int secretMessages = 0;
    for (const WorldMessage& m : t.w->messages())
        if (m.style == WorldMessage::Style::Secret) ++secretMessages;
    CHECK(secretMessages == 0);
}

TEST_CASE("coop notices (2.131): what concerns one player's own action shows on its screen only") {
    World t(2);
    t.idle(60);
    t.w->viewers = 1ull;  // the computer of player 1
    {
        GameWorld::PlayerScope s(*t.w, 1);
        t.w->hint("Énergie insuffisante", 1.2f, t.w->ownNotice());
    }
    bool found = false;
    for (const WorldMessage& m : t.w->messages())
        if (m.text == "Énergie insuffisante") {
            found = true;
            CHECK(m.player == 1);
            CHECK(!t.w->shownHere(m));  // not on player 1's computer
        }
    CHECK(found);
    World solo(1);
    CHECK(solo.w->ownNotice() == -1);
}
