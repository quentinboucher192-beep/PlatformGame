// Crouching in place (2.17): Down alone on the ground lowers the hitbox to let attacks pass
// overhead, even standing still. Down while running is still a slide, a diagonal keeps
// walking, Jump stands up.

#include <cmath>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/online/LevelFingerprint.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {

struct CrouchWorld {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    CrouchWorld() {
        content.reload();
        res.init(nullptr, &audio);
        LevelData l = LevelData::makeEmpty("test_crouch", "Test", "sylvanox");
        l.intro.steps.clear();
        WorldServices s{res, audio, content, nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Arena);
        w->load(l);
        for (int i = 0; i < 60; ++i) step({});
    }
    void step(const PlayerInput& in) { w->fixedUpdate(in, 1.0f / 120.0f); }
    Player& p() { return w->player(); }
};

PlayerInput input(float mx, float my, bool jumpPressed = false) {
    PlayerInput in;
    in.move = {mx, my};
    if (my > 0.5f) in.held[static_cast<int>(Action::MoveDown)] = true;
    if (mx > 0.5f) in.held[static_cast<int>(Action::MoveRight)] = true;
    if (jumpPressed) {
        in.held[static_cast<int>(Action::Jump)] = true;
        in.pressed[static_cast<int>(Action::Jump)] = true;
    }
    return in;
}

}  // namespace

TEST_CASE("crouch: Down alone on the ground crouches in place, release stands up") {
    CrouchWorld cw;
    CHECK(cw.p().grounded());
    const float standH = cw.p().box.h;
    const float feet = cw.p().box.bottom();
    const float x = cw.p().box.center().x;
    for (int i = 0; i < 30; ++i) cw.step(input(0, 1));
    CHECK(cw.p().state() == PlayerState::Crouch);
    CHECK(cw.p().box.h < standH * 0.7f);
    CHECK(std::abs(cw.p().box.bottom() - feet) < 0.01f);  // the feet stay on the ground
    CHECK(std::abs(cw.p().box.center().x - x) < 1.0f);    // in place
    for (int i = 0; i < 4; ++i) cw.step(input(0, 0));
    CHECK(cw.p().state() != PlayerState::Crouch);
    CHECK(std::abs(cw.p().box.h - standH) < 0.01f);
}

TEST_CASE("crouch: a diagonal keeps walking, running makes a slide, Jump stands up") {
    {
        CrouchWorld cw;
        float x0 = cw.p().box.center().x;
        for (int i = 0; i < 40; ++i) cw.step(input(0.7f, 0.7f));
        CHECK(cw.p().state() != PlayerState::Crouch);
        CHECK(cw.p().box.center().x > x0 + 10.0f);
    }
    {
        CrouchWorld cw;
        for (int i = 0; i < 80; ++i) cw.step(input(1, 0));  // full speed
        PlayerInput slide = input(1, 1);
        slide.pressed[static_cast<int>(Action::MoveDown)] = true;
        cw.step(slide);
        CHECK(cw.p().state() == PlayerState::Slide);
    }
    {
        CrouchWorld cw;
        for (int i = 0; i < 20; ++i) cw.step(input(0, 1));
        CHECK(cw.p().state() == PlayerState::Crouch);
        float standH = cw.p().config().size.y;
        cw.step(input(0, 1, true));
        cw.step(input(0, 1));
        CHECK(cw.p().vel.y < 0.0f);  // jumping
        CHECK(std::abs(cw.p().box.h - standH) < 0.01f);
    }
}

TEST_CASE("crouch: a shot at head height passes over a crouching player") {
    CrouchWorld cw;
    Rect stand = cw.p().box;
    for (int i = 0; i < 20; ++i) cw.step(input(0, 1));
    Rect low = cw.p().box;
    // A horizontal shot 4 px tall flying at the standing player's chest.
    Rect shot{stand.x - 40.0f, stand.y + 3.0f, 120.0f, 4.0f};
    CHECK(shot.intersects(stand));
    CHECK(!shot.intersects(low));
}

TEST_CASE("crouch: the rankings generation follows the rules (2.17: a new generation)") {
    CHECK(kSimulationVersion == 57);  // 57: the poison and the burn, the paralysis carried by every attack; 56: the armours of the regions of L'Outremonde; 55: regrowing crystals, chimes struck in order; 54: the strong currents, whirlpools and jets, the mounts of the water; 53: the herse d'horloge, the lock of the Cœur, the base's teleporter; 52: crystals of several blows, crystals a mount's fire melts; 51: the bosses of the Mer de nuages (a dive's trail, a tangled sweep, a boss that divides); 50: crusher blocks, the lava suit, the lava mount; 49: a geyser's pillar of sand; 48: geysers and waves of a pool; 47: the black hole of the Mer de nuages; 46: paralysis, a shaking floor; 45: platforms moving under a rider; 44: Nova rides a carried crate, crates float in water; 43: crates on moving platforms, throws never undone mid-air; 42: borrowed attacks; 41: Outremonde creatures by band of distance; 40: hidden hit blocks, colour groups and passages; 39: a thorn wall hidden at rest; 38: a boss's carapace bared by its levers; 37: the carried crate first; 36: the Outremonde's force; 35: routes of several stops and circuits; 34: pipes and hit blocks; 33: worlds; 32: walls without grip; 30: the circuit and the carried crate; 29: the mechanics of the editor; 28: the rising lava's catch-up; 27: the rising lava of a tower; 26: each mount moves its own way; 25: the steered flyer; 24: the mounts; 23: the clockwork objects (Horlogerie); 22: own streams and zone clocks; 21: a power stands Nova up where there is room; 20: the slide off the walls; 2.71: the attack upwards and downwards (2.62.2: ambushes kept); 2.76: parts, flight; 17: every boss by parts; 18: the guard after a dash; 19: the held start
    CHECK(kRankingGeneration == 9);  // 2.112 (simulation 22): a new generation, the rankings start again
    ContentDatabase content;
    content.reload();
    LevelFingerprints fps;
    const LevelFingerprint* fp = fps.get(content, "noyau_01");
    CHECK(fp != nullptr);
    // Generation 6's hash (before the energy costs and the minions rule) is no longer used:
    // the 2.17 rankings start again (revision 8 of every campaign level).
    if (fp) {
        CHECK(fp->hash != "e6b2f3ab5ab26dfa9d28cedf0e776f0b6662681b46f0e67c50a703053c2feefc");
        CHECK(fp->version >= 8);
        // 2.112 (generation 9): a new revision of every campaign level (tools/levelgen), so that Cosmic Online
        // registers the new fingerprints; noyau_01 was at revision 9.
        CHECK(fp->version >= 10);
    }
}
