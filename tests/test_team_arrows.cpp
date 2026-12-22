// 2.131 (docs/COOP.md): a team online or on the local network: the camera follows this computer's player alone, as a player
// alone (one PC keeps the team's frame); the teammates out of view have their arrows (TeamArrows, a textured sprite of
// tools/assetgen/teammate_arrow.py). Display only: the same inputs play the same run, whichever player the camera follows.

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/core/Random.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/EnemyArrows.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/TeamArrows.h"
#include "game/online/LevelFingerprint.h"
#include "tests/TestFramework.h"

using namespace cosmic;

#ifdef _WIN32
#define COSMIC_NULL_DEVICE "NUL"
#else
#define COSMIC_NULL_DEVICE "/dev/null"
#endif

namespace {

/// A team on the flat test level (ground at y 800, no intro).
struct Crew {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    std::vector<InputFrame> prev;

    explicit Crew(int n) {
        content.reload();
        res.init(nullptr, &audio);
        LevelData l = LevelData::makeEmpty("test_coop", "Test", "sylvanox");
        l.intro.steps.clear();
        WorldServices s{res, audio, content, nullptr, 0.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Play);
        w->setTeamSize(n);
        w->setKeysPerSlot(true);
        w->load(l);
        w->seedGameplay(levelSeed("test_coop"));
        prev.assign(static_cast<size_t>(n), InputFrame{});
    }
    void step(std::vector<InputFrame> frames) {
        frames.resize(prev.size());
        for (size_t i = 0; i < frames.size(); ++i) {
            frames[i].pressed = frames[i].held & ~prev[i].held;
            frames[i].released = prev[i].held & ~frames[i].held;
            prev[i] = frames[i];
        }
        stepTeam(*w, frames.data(), static_cast<int>(frames.size()), kSimDt);
    }
    void idle(int ticks) {
        for (int i = 0; i < ticks; ++i) step({});
    }
    void place(int i, Vec2 feet) {
        w->playerAt(i).teleportTo(feet);
        w->playerAt(i).vel = {};
    }
};

InputFrame run(int dir, bool jump) {
    InputFrame f;
    if (dir > 0) f.held |= 1u << static_cast<int>(Action::MoveRight);
    if (dir < 0) f.held |= 1u << static_cast<int>(Action::MoveLeft);
    f.moveX = static_cast<int8_t>(dir * 127);
    if (jump) f.held |= 1u << static_cast<int>(Action::Jump);
    return f;
}

}  // namespace

TEST_CASE("team camera (2.131): online, this computer's player framed alone at the level's zoom; one PC, the whole team") {
    Crew t(2);
    t.idle(60);
    t.place(0, {300.0f, 800.0f});
    t.place(1, {1100.0f, 800.0f});  // 800 px apart: inside the rules' frame (nobody brought back)
    t.w->setCameraFollow(0);
    t.idle(360);
    CHECK(t.w->member(1).inFrame);       // the simulation's frame is unchanged
    CHECK(t.w->member(1).regrouped == 0);
    CHECK_NEAR(t.w->camera().zoom(), 1.0f, 0.01f);  // the level's zoom, never zoomed out for the other
    Rect vis = t.w->camera().visibleArea(1920, 1080);
    CHECK(vis.contains(t.w->playerAt(0).center()));
    CHECK(!vis.intersects(t.w->playerAt(1).box));
    // As alone: the look-ahead toward where it faces.
    CHECK(t.w->camera().center().x > t.w->playerAt(0).center().x + 10.0f);
    // One PC (no player followed): the team's frame, zoomed out until both are in view.
    t.w->setCameraFollow(-1);
    t.idle(480);
    vis = t.w->camera().visibleArea(1920, 1080);
    CHECK(t.w->camera().zoom() < 0.9f);
    CHECK(vis.containsRect(t.w->playerAt(0).box));
    CHECK(vis.containsRect(t.w->playerAt(1).box));
    // Down, its soul is followed (where it waits to be revived).
    t.w->setCameraFollow(1);
    {
        GameWorld::PlayerScope s(*t.w, 1);
        t.w->playerAt(1).kill(*t.w);
    }
    t.idle(400);
    CHECK(t.w->member(1).presence == GameWorld::Presence::Down);
    vis = t.w->camera().visibleArea(1920, 1080);
    CHECK(vis.contains(t.w->member(1).soul));
}

TEST_CASE("team camera (2.131): display only — the same inputs play the same run whoever the camera follows") {
    std::vector<std::vector<InputFrame>> script(900, std::vector<InputFrame>(2));
    Random r(77);
    for (auto& tick : script)
        for (auto& f : tick) f = run(r.chance(0.7f) ? 1 : -1, r.chance(0.3f));
    std::vector<uint64_t> digests[3];
    for (int follow = -1; follow <= 1; ++follow) {
        Crew t(2);
        t.w->setCameraFollow(follow);
        for (size_t i = 0; i < script.size(); ++i) {
            t.step(script[i]);
            if ((i + 1) % 90 == 0) digests[follow + 1].push_back(simulationStateHash(*t.w));
        }
    }
    CHECK(digests[0] == digests[1]);
    CHECK(digests[1] == digests[2]);
}

TEST_CASE("team arrows (2.131): a teammate out of view, its name and distance; down, its soul « à terre »; none on screen") {
    Crew t(3);
    t.idle(60);
    t.place(0, {300.0f, 800.0f});
    t.place(1, {1100.0f, 800.0f});
    t.place(2, {420.0f, 800.0f});  // on screen
    t.w->setCameraFollow(0);
    t.idle(360);
    const WorldView view = t.w->camera().view(1920, 1080, 1.0f);
    const Rect screen{0.0f, 0.0f, 1920.0f, 1080.0f};
    const std::vector<std::string> names = {"Lyra", "Orion", "Vega"};
    const std::vector<Color> colors = {{62, 230, 214, 255}, {255, 122, 184, 255}, {255, 210, 122, 255}};
    std::vector<TeamArrows::Mate> mates = TeamArrows::gather(*t.w, view, screen, 0, names, colors);
    CHECK(mates.size() == 1);
    if (mates.size() == 1) {
        CHECK(mates[0].seat == 1);
        CHECK(!mates[0].down);
        CHECK(mates[0].label == "Orion · 50 m");  // 800 px, 16 px a metre
        CHECK(mates[0].color.r == 255 && mates[0].color.g == 122);
    }
    // 2.192: out of reach, a teammate in play has no arrow (here the reach is the screen alone); within it, its arrow.
    CHECK(TeamArrows::gather(*t.w, view, screen, 0, names, colors, &screen).empty());
    const Rect wide = EnemyArrows::around(screen, 3);
    CHECK(TeamArrows::gather(*t.w, view, screen, 0, names, colors, &wide).size() == 1);
    {
        GameWorld::PlayerScope s(*t.w, 1);
        t.w->playerAt(1).kill(*t.w);
    }
    t.idle(300);
    CHECK(t.w->member(1).presence == GameWorld::Presence::Down);
    mates = TeamArrows::gather(*t.w, t.w->camera().view(1920, 1080, 1.0f), screen, 0, names, colors);
    CHECK(mates.size() == 1);
    if (mates.size() == 1) {
        CHECK(mates[0].down);
        CHECK(mates[0].label.rfind("Orion à terre · ", 0) == 0);
    }
    // Down, it keeps its arrow at any distance: its soul has to be found to be revived.
    CHECK(TeamArrows::gather(*t.w, t.w->camera().view(1920, 1080, 1.0f), screen, 0, names, colors, &screen).size() == 1);
    CHECK(TeamArrows::label("Vega", false, -1.0f) == "Vega");
}

TEST_CASE("team arrows (2.131): the label beside a single arrow, kept off the HUD and off the arrows before it") {
    EnemyArrows::Layout l;
    l.screen = {0.0f, 0.0f, 1920.0f, 1080.0f};
    l.arrowSize = 54.0f;
    l.inset = 41.0f;
    l.badgeSize = {180.0f, 30.0f};
    l.badgeAlways = true;
    const Rect target{2600.0f, 500.0f, 20.0f, 40.0f};  // far right
    std::vector<EnemyArrows::Arrow> a = EnemyArrows::layout(l, {target});
    CHECK(a.size() == 1);
    if (a.empty()) return;
    CHECK(a[0].badge.w == 180.0f);
    CHECK(a[0].badge.right() <= a[0].box.x);  // on the inner side (left of an arrow on the right border)
    CHECK(l.screen.containsRect(a[0].badge));
    // A panel where it would go: the arrow and its label slide past it.
    l.keepOut.push_back(a[0].area.expanded(4.0f));
    std::vector<EnemyArrows::Arrow> b = EnemyArrows::layout(l, {target});
    CHECK(b.size() == 1);
    if (!b.empty()) {
        CHECK(!b[0].area.intersects(l.keepOut.back()));
        CHECK(!b[0].badge.intersects(l.keepOut.back()));
    }
    // Without the option: a single enemy has no badge (as before).
    l.badgeAlways = false;
    l.keepOut.clear();
    std::vector<EnemyArrows::Arrow> c = EnemyArrows::layout(l, {target});
    CHECK(c.size() == 1);
    if (!c.empty()) CHECK(c[0].badge.w == 0.0f);
}

TEST_CASE("team arrows (2.131): the sprite sheet is the generator's (same pixels)") {
    if (std::system("python3 -c \"import numpy, PIL\" > " COSMIC_NULL_DEVICE " 2>&1") != 0) {
        std::printf("  (python3 + numpy + Pillow absents : vérification des flèches des coéquipiers sautée)\n");
        return;
    }
    CHECK(std::system("python3 tools/assetgen/teammate_arrow.py --check > " COSMIC_NULL_DEVICE " 2>&1") == 0);
}
