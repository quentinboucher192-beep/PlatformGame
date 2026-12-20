#pragma once
// 2.176, lot 4 of the editor's mechanics (docs/LEVEL_FORMAT.md « Mécaniques 2.176 »): cannons and zip lines. Kept
// out of Entities.h: only the factory and their own file see them.

#include <vector>

#include "game/gameplay/Entity.h"

namespace cosmic {

/// A cannon: a player who touches it is held inside for « delay » s, then shot along « dir » at « speed » px/s
/// for « range » px (straight, as a dash), and falls from there.
class CannonEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    void onPlayerRespawn(GameWorld&) override { held_ = -1, hold_ = cool_ = 0.0f; }
    void digest(std::vector<float>& out) const override {
        out.push_back(static_cast<float>(held_)), out.push_back(hold_), out.push_back(cool_);
    }
    /// Its shot's direction (unit vector).
    Vec2 aim() const;

private:
    int held_ = -1;      // the player inside (forEachPlayer order), -1: none
    float hold_ = 0.0f;  // s before the shot
    float cool_ = 0.0f;  // s before it takes someone again
    float flash_ = 0.0f, t_ = 0.0f;  // display
};

/// A zip line from the top-left corner of its box to its bottom-right (« dir » right) or from its top-right to its
/// bottom-left (left): a player in the air who reaches it hangs on and slides to its end at « speed » px/s; a jump
/// lets go.
class ZiplineEntity : public LevelEntity {
public:
    static constexpr int kMaxRiders = 4;
    using LevelEntity::LevelEntity;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    void onPlayerRespawn(GameWorld&) override;
    void digest(std::vector<float>& out) const override {
        for (int i = 0; i < kMaxRiders; ++i) out.push_back(at_[i]), out.push_back(cool_[i]);
    }
    /// Player `i` (forEachPlayer order) hangs on it.
    bool riding(int i) const { return i >= 0 && i < kMaxRiders && at_[i] >= 0.0f; }
    Vec2 start() const;
    Vec2 end() const;

private:
    float at_[kMaxRiders] = {-1.0f, -1.0f, -1.0f, -1.0f};  // ≥ 0: riding, px along the line from its start
    float cool_[kMaxRiders] = {};                          // s before it takes that player again
};

}  // namespace cosmic
