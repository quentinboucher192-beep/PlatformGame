// 2.128 (docs/COOP.md « Secousses »): in a team — co-op on one PC, on the local network, online, and the raids — each
// computer's view shakes only for its own players: what one of them does (its power, its blow, its heavy landing) and
// what happens to it (hit, killed). Another player's never shake it. The world's shakes (a boss's, a mechanism's, the
// level's) stay weak (GameWorld::kWorldShakeMax at most) and only where this view's player is concerned (in view, in
// the fight there). Alone, nothing changes. The camera is display only: the simulation and its digests never move.

#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/online/LevelFingerprint.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {

constexpr int kSlot1 = static_cast<int>(Action::PowerSlot1);

/// A team (or a solo world: n = 1) on the flat test level, every player with the dash in slot 1.
struct Shaken {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    std::vector<InputFrame> prev;

    explicit Shaken(int n, bool raid = false) {
        content.reload();
        res.init(nullptr, &audio);
        LevelData l = LevelData::makeEmpty("test_shake_view", "Test", "sylvanox");
        l.intro.steps.clear();
        l.startPowers = {"dash"};
        WorldServices s{res, audio, content, nullptr, 1.0f, 0.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Play);
        if (n > 1) w->setTeamSize(n);
        w->setRaidMode(raid);
        w->setKeysPerSlot(true);
        w->load(l);
        w->seedGameplay(levelSeed("test_shake_view"));
        prev.assign(static_cast<size_t>(std::max(1, n)), InputFrame{});
    }
    void step(std::vector<InputFrame> frames) {
        frames.resize(prev.size());
        for (size_t i = 0; i < frames.size(); ++i) {
            frames[i].pressed = frames[i].held & ~prev[i].held;
            frames[i].released = prev[i].held & ~frames[i].held;
            prev[i] = frames[i];
        }
        if (w->teamSize() > 1) stepTeam(*w, frames.data(), static_cast<int>(frames.size()), kSimDt);
        else stepWorld(*w, frames[0], kSimDt);
    }
    void idle(int ticks) {
        for (int i = 0; i < ticks; ++i) step({});
    }
    /// The camera at rest (its last shake eased away).
    void calm() {
        idle(200);
        CHECK(w->camera().trauma() == 0.0f);
    }
    float trauma() const { return w->camera().trauma(); }
    /// Player `who` dashes (its power, slot 1): the most the view shook during the dash.
    float dash(int who) {
        calm();
        std::vector<InputFrame> f(prev.size());
        f[static_cast<size_t>(who)].held = 1u << kSlot1;
        float most = 0.0f;
        step(f);
        most = std::max(most, trauma());
        for (int i = 0; i < 6; ++i) {
            step({});
            most = std::max(most, trauma());
        }
        return most;
    }
    /// Player `who` takes a blow (as an enemy's would reach it): the view's shake right after.
    float hit(int who, bool* hurt = nullptr) {
        calm();
        GameWorld::PlayerScope scope(*w, who);
        DamageInfo d;
        d.amount = 1.0f;
        d.source = w->playerAt(who).center() + Vec2{20.0f, 0.0f};
        const bool h = w->damagePlayer(d);
        if (hurt) *hurt = h;
        return trauma();
    }
};

}  // namespace

TEST_CASE("shake view: alone, every shake shakes the camera as before") {
    Shaken s(1);
    s.idle(240);
    CHECK(s.dash(0) > 0.05f);
    bool hurt = false;
    CHECK(s.hit(0, &hurt) >= 0.3f);
    CHECK(hurt);
    // The world's and the level's shakes too, at full strength (as before: no team, no rule).
    s.calm();
    s.w->shakeAt(s.w->camera().center() + Vec2{9000.0f, 0.0f}, 0.8f);
    CHECK(std::abs(s.trauma() - 0.8f) < 1e-4f);
    s.calm();
    s.w->shakeLevel(0.6f);
    CHECK(std::abs(s.trauma() - 0.6f) < 1e-4f);
    s.calm();
    s.w->shake(0.5f);
    CHECK(std::abs(s.trauma() - 0.5f) < 1e-4f);
}

TEST_CASE("shake view: co-op online, my player shakes my view, an ally's never does") {
    Shaken s(2);
    s.idle(240);
    s.w->viewers = 1ull;  // the computer of player 1 (bit 0)
    const float mine = s.dash(0);
    const float ally = s.dash(1);
    CHECK(mine > 0.05f);
    CHECK(ally == 0.0f);  // the ally's power: nothing on my screen
    bool hurt = false;
    CHECK(s.hit(1, &hurt) == 0.0f);  // the ally hit: nothing here
    CHECK(hurt);
    CHECK(s.hit(0, &hurt) >= 0.3f);  // me hit: my view shakes
    CHECK(hurt);
    // On player 2's computer, the other way round.
    s.w->viewers = 2ull;
    CHECK(s.dash(0) == 0.0f);
    CHECK(s.dash(1) > 0.05f);
    // One PC (both players here, one view): both shake it.
    s.w->viewers = 3ull;
    CHECK(s.dash(0) > 0.05f);
    CHECK(s.dash(1) > 0.05f);
}

TEST_CASE("shake view: the world's shakes stay weak, and only where my player is concerned") {
    Shaken s(2);
    s.idle(240);
    s.w->viewers = 1ull;
    const Vec2 seen = s.w->camera().center();
    // A boss's quake in view: weak (a share of it, never past kWorldShakeMax however many come at once).
    s.calm();
    s.w->shakeAt(seen, 1.0f);
    CHECK(s.trauma() > 0.0f);
    CHECK(s.trauma() <= GameWorld::kWorldShakeMax + 1e-5f);
    for (int i = 0; i < 10; ++i) s.w->shakeAt(seen, 0.9f);
    CHECK(s.trauma() <= GameWorld::kWorldShakeMax + 1e-5f);
    // Far out of view and out of any fight of mine: nothing.
    s.calm();
    s.w->shakeAt(seen + Vec2{9000.0f, 0.0f}, 1.0f);
    CHECK(s.trauma() == 0.0f);
    // The level's own shake (an event's « shake »): weak, for my player still in this world.
    s.calm();
    s.w->shakeLevel(1.0f);
    CHECK(s.trauma() > 0.0f);
    CHECK(s.trauma() <= GameWorld::kWorldShakeMax + 1e-5f);
    // A shake caused within an ally's own step is the ally's (ShakeScope): not on my screen.
    s.calm();
    {
        GameWorld::ShakeScope ally(*s.w, 1);
        s.w->shake(0.8f);
        // A boss felled by the ally's blow: I feel the world's weak part only.
        s.w->shakeWitnesses(Rect{seen.x, seen.y, 1.0f, 1.0f}, 1.0f);
    }
    CHECK(s.trauma() > 0.0f);
    CHECK(s.trauma() <= GameWorld::kWorldShakeMax + 1e-5f);
    s.calm();
    {
        GameWorld::ShakeScope me(*s.w, 0);
        s.w->shake(0.8f);
        s.w->shakeWitnesses(Rect{seen.x, seen.y, 1.0f, 1.0f}, 1.0f);  // mine: shake() already shook it all
    }
    CHECK(std::abs(s.trauma() - 0.8f) < 1e-4f);
}

TEST_CASE("shake view: a raid (simulated), my seat shakes my view; a spectator feels the player it follows") {
    Shaken s(4, true);
    s.idle(240);
    s.w->setCameraFollow(0);
    s.w->viewers = 1ull;  // seat 0 is this computer's
    CHECK(s.dash(0) > 0.05f);
    CHECK(s.dash(2) == 0.0f);
    CHECK(s.dash(3) == 0.0f);
    bool hurt = false;
    CHECK(s.hit(2, &hurt) == 0.0f);
    // A spectator (no seat: every bit) follows seat 2: its shakes, nobody else's.
    s.w->viewers = ~0ull;
    s.w->setCameraFollow(2);
    CHECK(s.dash(2) > 0.05f);
    CHECK(s.dash(0) == 0.0f);
}

TEST_CASE("shake view: display only — the same team plays the same steps, whoever's view shakes") {
    auto run = [](uint64_t viewers) {
        Shaken s(2);
        s.w->viewers = viewers;
        for (int t = 0; t < 900; ++t) {
            std::vector<InputFrame> f(2);
            f[0].held = (t / 60) % 2 ? 1u << static_cast<int>(Action::MoveRight) : 0u;
            f[0].moveX = (t / 60) % 2 ? 127 : 0;
            if (t % 97 == 40) f[0].held |= 1u << kSlot1;
            if (t % 83 == 30) f[1].held |= 1u << kSlot1;
            if (t % 50 == 10) f[1].held |= 1u << static_cast<int>(Action::Jump);
            s.step(f);
            if (t == 500) {
                GameWorld::PlayerScope scope(*s.w, 1);
                DamageInfo d;
                s.w->damagePlayer(d);
            }
        }
        return simulationStateHash(*s.w);
    };
    const uint64_t a = run(1ull), b = run(2ull), c = run(~0ull);
    CHECK(a == b);
    CHECK(a == c);
}
