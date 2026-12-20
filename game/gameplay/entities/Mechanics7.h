#pragma once
// 2.181 (simulation 31), the last mechanics of the editor's list (docs/LEVEL_FORMAT.md « Mécaniques 2.176 »): a zone
// where the gravity goes up, and mini-planets that Nova walks around. Their pull is in the player's own step
// (Player::flipGravity, Player::pullToward); these entities only say who is in them, before the players move.

#include <vector>

#include "game/gameplay/Entity.h"
#include "game/gameplay/entities/MechanicArt.h"

namespace cosmic {

/// While « active » (« open », « close », « toggle » from a lever, a plate or a receptor), a player inside falls up:
/// the ceiling is her floor.
class GravityZoneEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void update(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    void onPlayerRespawn(GameWorld&) override { on_ = obj_.prop<bool>("active", true); }
    void digest(std::vector<float>& out) const override { out.push_back(on_ ? 1.0f : 0.0f); }
    bool on() const { return on_; }

private:
    bool on_ = true;
    float scroll_ = 0.0f;  // display
};

/// A mini-planet: a round body of radius « core » px at the centre of its box; within the circle of its box (its
/// field) Nova is pulled toward it and walks around it. A jump strong enough to leave the field sends her back to
/// the level's own gravity.
class MiniPlanetEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void update(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    Vec2 center() const { return box.center(); }
    float core() const;
    float field() const { return std::min(box.w, box.h) * 0.5f; }

private:
    mechart::Look look_;
    float spin_ = 0.0f;  // display
};

}  // namespace cosmic
