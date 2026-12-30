#pragma once
// 2.177, lot 5 of the editor's mechanics (docs/LEVEL_FORMAT.md « Mécaniques 2.176 »): a tide driven by levers and
// plates, a balance with two pans, bombs and the cracked walls they break, dark zones. Kept out of Entities.h: only
// the factory, the renderer (dark zones) and their own file see them.

#include "game/gameplay/entities/MechanicArt.h"
#include "game/outremonde/Camouflage.h"
#include <cstdint>
#include <vector>

#include "game/gameplay/Entity.h"

namespace cosmic {

/// Drives the liquid « liquid » (its id): « open » raises its surface by « rise » px at « speed » px/s (its bottom
/// stays), « close » brings it back, « toggle » swaps. A lever, a plate or a receptor targets it.
class TideEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    void digest(std::vector<float>& out) const override { out.push_back(level_), out.push_back(up_ ? 1.0f : 0.0f); }
    float level() const { return level_; }

private:
    Rect base_;           // the liquid's box at the start (its low level)
    float level_ = 0.0f;  // px raised
    bool up_ = false;
};

/// A balance: two pans (« pan » px wide) at the two ends of its box. The side with more weight on it (players,
/// crates) goes down by up to « travel » px and lifts the other; with even weight both come back level.
class BalanceEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    void digest(std::vector<float>& out) const override { out.push_back(offset_); }
    /// > 0: the left pan is lower (px).
    float offset() const { return offset_; }
    Rect pan(int side) const;  // 0 left, 1 right

private:
    uint32_t col_[2] = {0, 0};
    float offset_ = 0.0f;
};

/// A wall that only a bomb breaks (for good).
class CrackedWallEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    mechart::Look look_;  // 2.181: the terrain it stands in (its textures' colours; display only)
    void init(GameWorld& w) override;
    /// L'Outremonde: the Géante breaks it by walking into it or standing on it (Nova's other forms never do).
    void fixedUpdate(GameWorld& w, float dt) override;
    /// Les passages cachés: camouflaged, it shows once broken (display only, game/outremonde/Camouflage.h).
    void update(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    void digest(std::vector<float>& out) const override { out.push_back(broken_ ? 1.0f : 0.0f); }
    void shatter(GameWorld& w);
    bool broken() const { return broken_; }

private:
    uint32_t collider_ = 0;
    bool broken_ = false;
    camo::Hint hint_;  // display only
};

/// A bomb: touched (or « activate »), its fuse burns « fuse » s, then it blows up: players within « radius » px
/// are hurt, cracked walls within it break. It comes back « respawn » s later.
class BombEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    void onPlayerRespawn(GameWorld&) override { fuse_ = -1.0f, gone_ = 0.0f; }
    void digest(std::vector<float>& out) const override { out.push_back(fuse_), out.push_back(gone_); }
    bool lit() const { return fuse_ >= 0.0f; }
    bool gone() const { return gone_ > 0.0f; }

private:
    void light(GameWorld& w);
    void blow(GameWorld& w);
    float fuse_ = -1.0f;  // ≥ 0: s before it blows
    float gone_ = 0.0f;   // > 0: s before it comes back
    float boom_ = 0.0f, t_ = 0.0f;  // display
};

/// A dark zone: while the watched player is inside, the world darkens by « darkness » (0..1), only the lights
/// left (Nova's own, lamps, glowing things). Display only.
class DarkZoneEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void update(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    /// How dark it makes the world now (0..1, faded in and out).
    float darkness() const { return fade_ * obj_.prop<float>("darkness", 0.85f); }

private:
    float fade_ = 0.0f;
};

}  // namespace cosmic
