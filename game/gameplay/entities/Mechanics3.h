#pragma once
// 2.176, lot 3 of the editor's mechanics (docs/LEVEL_FORMAT.md « Mécaniques 2.176 »): melting ice, the floor
// that vanishes behind Nova, currents, coloured keys and their doors, linked portals. Kept out of Entities.h:
// only the factory and their own file see them.

#include "game/gameplay/entities/MechanicArt.h"
#include "game/player/WaterMounts.h"
#include <cstdint>
#include <string>
#include <vector>

#include "game/gameplay/Entity.h"

namespace cosmic {

/// Ice that melts while someone stands on it (« melt » s in all) and freezes back when left alone; once melted
/// it is gone for « refreeze » s, then comes back when nobody is inside.
class MeltIceEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    void onPlayerRespawn(GameWorld& w) override;
    bool solid() const { return solid_; }
    void digest(std::vector<float>& out) const override { out.push_back(melt_), out.push_back(gone_); }

private:
    uint32_t collider_ = 0;
    bool solid_ = true;
    float melt_ = 0.0f;  // seconds stood on
    float gone_ = 0.0f;  // seconds left before it freezes back (0: there)
};

/// A floor of tiles (16 px each): a tile Nova stood on vanishes « delay » s after she leaves it; with « respawn »
/// > 0 it comes back after that long, otherwise only when she dies.
class VanishFloorEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    void onPlayerRespawn(GameWorld& w) override;
    int tilesGone() const;
    void digest(std::vector<float>& out) const override;

private:
    struct Tile {
        uint32_t collider = 0;
        float touched = -1.0f;  // seconds since it was left (-1: never stood on, or back)
        float gone = -1.0f;     // seconds it has been gone (-1: there)
        bool under = false;     // someone stands on it now
    };
    std::vector<Tile> tiles_;
};

/// A current (wind, water): whoever is inside is carried along « dir » at « speed » px/s, on top of their own
/// movement (it can be fought). Simulation 52 (game/player/WaterMounts.h): it carries the creatures, the crates no one carries
/// and the mounts too (a mount's « current » share), turns as a whirlpool (« dir » cw / ccw, « pull » towards its middle)
/// and beats on a cycle (« on » s on, « off » s off, « warn » s of bubbles first, « phase » a share of its period): a jet.
class CurrentEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void update(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    void digest(std::vector<float>& out) const override;
    bool loopReset(GameWorld& w) override;
    /// The push on a body whose centre is at `c`, for one step of `dt` (px), its share `k` (1: all of it). Zero outside its
    /// reach (a whirlpool: its ellipse), off, or warning (a jet between two beats).
    Vec2 pushAt(Vec2 c, float dt) const;
    bool vortex() const { return spin_ != 0; }
    bool blowing() const { return running_ && on_; }
    float warning() const { return warn_; }  // 0..1: a jet about to beat (display)

private:
    void cycle(float t);
    float scroll_ = 0.0f;  // display
    float clock_ = 0.0f;   // simulation 52: its cycle's clock (a jet)
    bool running_ = true;  // « active », Activer / Désactiver
    bool on_ = true;       // a jet: beating now
    float warn_ = 0.0f;
    int spin_ = 0;  // 1: clockwise, -1: the other way, 0: a straight current
};

/// A coloured key: taken on touch, it follows its carrier until it opens the « key_door » of its colour. Taken,
/// it stays taken (a death does not lose it).
class ColorKeyEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool held() const { return taken_ && !used_; }
    const std::string& color() const;
    void use() { used_ = true; }
    void digest(std::vector<float>& out) const override { out.push_back(taken_ ? 1.0f : 0.0f), out.push_back(used_ ? 1.0f : 0.0f); }

private:
    bool taken_ = false;
    bool used_ = false;
    Rect carrier_;  // display: where its carrier is
    float t_ = 0.0f;
};

/// A locked door of a colour: touched by a player while a key of its colour is held, it opens for good.
class KeyDoorEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    mechart::Look look_;  // 2.181: the terrain it stands in (its textures' colours; display only)
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    bool isOpen() const { return open_; }
    void digest(std::vector<float>& out) const override { out.push_back(open_ ? 1.0f : 0.0f); }

private:
    void open(GameWorld& w);
    uint32_t collider_ = 0;
    bool open_ = false;
    float fade_ = 0.0f;  // display: opening
};

/// A portal linked to another (« link »: its id): stepping in comes out of the other, at its bottom, the speed
/// kept; one must step out of a portal before it takes them again.
class PortalEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    mechart::Look look_;  // 2.181: the terrain it stands in (its textures' colours; display only)
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    void digest(std::vector<float>& out) const override { out.push_back(static_cast<float>(armed_)); }

private:
    uint32_t armed_ = ~0u;  // bit i: player i (in forEachPlayer order) may be taken (cleared once inside)
    float flash_ = 0.0f;    // display
    float t_ = 0.0f;        // display
};

}  // namespace cosmic
