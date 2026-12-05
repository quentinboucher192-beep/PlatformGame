#pragma once

// Horlogerie (simulation 23, docs/LEVEL_FORMAT.md « Horlogerie », docs/RAIDS.md §34): what the clockwork objects of a
// level share in the world — the time of each thing (time fields, freezes, winding keys), the bodies they carry (the
// players and the echoes), the echoes of Nova replaying a loop, the shots frozen into steps. Part of the simulation:
// everything here is computed in the fixed step, from the level and the players' inputs only (InputFrame), so that a
// replay plays it again to the bit. A level without any clockwork object never touches it (active() is false): it plays
// exactly as before, with the same digests.

#include <cstdint>
#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "engine/physics/PhysicsWorld.h"
#include "game/gameplay/InputFrame.h"

namespace cosmic {

class GameWorld;
class LevelEntity;
class ClockworkEntity;
class Enemy;
class Player;
struct PlayerConfig;
struct Projectile;

/// The six worlds of the Échappement (the `world` property of every clockwork object: its colours, from the BIOMES of
/// tools/assetgen/environment/story_horloger_art.py): 0 Serre d'Avant … 5 Cadran Central.
constexpr int kClockWorlds = 6;
int clockWorldIndex(const std::string& id);
/// Shade 0 dark, 1 base, 2 light, 3 its lights.
Color clockWorldColor(int world, int shade);

/// A part of the level whose time runs at another speed: a time field (factor ≠ 1) or a freeze (factor 0). Made at
/// each step by the objects that own them (ClockworkEntity::timeRegions), before anything moves.
struct TimeRegion {
    Rect area;
    bool ellipse = false;   // the ellipse inscribed in `area` (a bubble) rather than the rectangle
    float factor = 1.0f;    // 0: frozen
    const LevelEntity* source = nullptr;
    bool contains(Vec2 p) const;
};

/// A body the clockwork carries or that weighs on a plate: a player in play or an echo.
struct ClockBody {
    Rect* box = nullptr;
    Rect* prevBox = nullptr;
    Vec2* vel = nullptr;
    uint32_t ground = 0;     // the collider under its feet (its last step)
    MoveOptions opt;
    int slot = 0;            // players 0..7, echoes 8..15
    bool climbing = false;   // a player climbing (a vine, a pendulum's rod)
    Rect ladder;             // ... what it climbs
    bool echo = false;
    bool grounded = false;
};
constexpr int kClockSlots = 16;

/// H12: an echo of Nova: a body that plays again, from where the player entered the loop, the inputs that player gave
/// during the loop's previous turn. Never hurt, never counted (not a player): it weighs on plates and pulls levers.
struct EchoBody {
    int player = 0;                     // the player it echoes (its slot: 8 + player)
    const LevelEntity* loop = nullptr;  // the loop that recorded it
    std::vector<InputFrame> inputs;     // from its start
    int start = 0;                      // the step of the turn at which it appears
    int tick = 0;                       // steps since the turn began
    Rect box, prevBox;
    Vec2 vel;
    float facing = 1.0f;
    bool grounded = false;
    uint32_t ground = 0;
    float coyote = 0.0f, jumpBuffer = 0.0f, dropThrough = 0.0f;
    int airJumps = 0;
    bool jumpCut = false;
    bool alive = true;
    bool shown() const { return alive && tick >= start; }
    // Display only.
    float shownFor = 0.0f;
    bool levers = true;
};

class Clockwork {
public:
    /// After the entities exist (GameWorld::load): finds the clockwork objects. Nothing at all without any.
    void load(GameWorld& w);
    void clear();
    bool active() const { return active_; }

    /// At the start of a step, before anything moves: the regions of time, the time of every entity (its timeScale),
    /// and the players' inputs of this step (the loops record them for their echoes).
    void beginStep(GameWorld& w, const PlayerInput* inputs, int count);
    const std::vector<TimeRegion>& regions() const { return regions_; }
    /// The speed of time at `p` (every field and freeze there; 0: frozen).
    float scaleAt(Vec2 p, const LevelEntity* self = nullptr) const;
    /// The speed of time for a player (or an echo) at `p`: the fields only, never a freeze (only the players move).
    float bodyScaleAt(Vec2 p) const;
    /// The inputs of player `i` at this step (none: empty).
    const PlayerInput& input(int i) const;

    /// After the moving platforms carried their riders: what the clockwork carries (GameWorld::carryBodies).
    void carry(GameWorld& w, float dt);
    /// The bodies in play now: the players (alive, not appearing) and the echoes shown.
    std::vector<ClockBody> bodies(GameWorld& w);
    /// After the players' step: the echoes play their step.
    void stepEchoes(GameWorld& w, float dt);
    /// After the shots moved: the frozen ones become steps (one-way colliders on their top).
    void syncFrozenShots(GameWorld& w);
    /// A loop turned: its echoes of the turn before go, those of the turn just over begin.
    void restartEchoes(const LevelEntity* loop, std::vector<EchoBody> fresh);
    std::vector<EchoBody>& echoes() { return echoes_; }
    const std::vector<EchoBody>& echoes() const { return echoes_; }
    /// What it holds that is not in the entities (the echoes, the frozen shots), for the run's digest.
    void digest(std::vector<float>& out) const;

    /// The scale an enemy lives at (fields, freezes, the time slow power aside: GameWorld::updateEnemies).
    float enemyScale(const Enemy& e) const;
    const std::vector<ClockworkEntity*>& entities() const { return clock_; }

private:
    void stepEcho(GameWorld& w, EchoBody& e, float dt);
    bool active_ = false;
    std::vector<ClockworkEntity*> clock_;
    std::vector<TimeRegion> regions_;
    std::vector<PlayerInput> inputs_;
    std::vector<EchoBody> echoes_;
    std::vector<uint32_t> shotSteps_;  // pool of one-way colliders (frozen shots)
    int frozenShots_ = 0;
    PlayerInput none_;
};

}  // namespace cosmic
