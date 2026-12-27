#pragma once
// 2.186 (simulation 34): pipes and hit blocks. A pipe takes a player who presses Down on its mouth and lets her out
// of the pipe it is linked to; a hit block is struck from below by a head (Player::moveAndCollide, ColliderTag::
// Bumpable -> powerHit "bump") or from above by a ground pound, and gives what it holds. Their rules run in
// fixedUpdate (simulation); their looks are display only (sprites/objects/pipes_blocks.png).

#include <vector>

#include "game/gameplay/Entity.h"
#include "game/gameplay/entities/MechanicArt.h"

namespace cosmic {

/// A pipe (solid). Standing on its mouth (« dir » up), Down takes the player in: she sinks, then comes out of the
/// pipe « link » (rising from an « up » one, dropping from a « down » one, set in a ceiling). Without « link » it is
/// only a way out. She goes in again once she has let go of Down or stepped off.
class PipeEntity : public LevelEntity {
public:
    static constexpr int kMaxRiders = 4;
    static constexpr float kSink = 0.45f;  // s to go in, as long to come out
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    void onPlayerRespawn(GameWorld&) override;
    void digest(std::vector<float>& out) const override {
        for (float t : trip_) out.push_back(t);
        out.push_back(static_cast<float>(armed_));
    }
    /// Its mouth is at its bottom: a pipe in a ceiling (a way out only).
    bool down() const { return obj_.propStr("dir", "up") == "down"; }
    /// Player `i` (forEachPlayer order) is on her way through it.
    bool travelling(int i) const { return i >= 0 && i < kMaxRiders && trip_[i] >= 0.0f; }

private:
    uint32_t collider_ = 0;
    float trip_[kMaxRiders] = {-1.0f, -1.0f, -1.0f, -1.0f};  // ≥ 0: s since that player went in
    unsigned armed_ = 0;                                    // players who may go in
    mechart::Look look_;
};

/// A block (solid) hit from below or by a ground pound from above. « contents »: "brick" (it breaks), "shards"
/// (one shard a hit, « count » hits), "heart" (a crystal heart), "health" (a heart of health), "vine" (a vine
/// « count » tiles high grows over it: climbable). Once given, it stays an empty block. 2.221 (simulation 40): « invisible »,
/// invisible and passed through until a head strikes it from below (Nova rising, her head in its lower part): then it
/// appears, solid, and gives what it holds. (« invisible »: « hidden » is a reward an event shows, in the Outremonde.)
class HitBlockEntity : public LevelEntity {
public:
    static constexpr float kTile = 16.0f;        // the vine's tiles (the level's)
    static constexpr float kVineSpeed = 160.0f;  // px/s
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool onPowerHit(GameWorld& w, const std::string& power, const Rect& area) override;
    bool wantsPlayerOverlap() const override { return vine_ > 0.0f; }
    Rect overlapBox() const override { return vineRect(); }
    void onPlayerStay(GameWorld& w, float dt) override;
    void digest(std::vector<float>& out) const override {
        out.push_back(static_cast<float>(left_)), out.push_back(broken_ ? 1.0f : 0.0f), out.push_back(vine_), out.push_back(cool_);
        out.push_back(hidden_ ? 1.0f : 0.0f);
    }
    /// 2.221: still invisible (« invisible », not struck yet).
    bool hidden() const { return hidden_; }
    std::string contents() const { return obj_.propStr("contents", "brick"); }
    bool brick() const { const std::string c = contents(); return c == "brick" || c.empty(); }
    int left() const { return left_; }
    bool broken() const { return broken_; }
    /// The climbable vine grown over it so far (empty before it is hit).
    Rect vineRect() const { return {box.center().x - 8.0f, box.y - vine_, 16.0f, vine_}; }

private:
    void hit(GameWorld& w);
    uint32_t collider_ = 0;
    int left_ = 0;         // hits that still give something
    bool broken_ = false;
    bool hidden_ = false;  // 2.221: invisible and passed through until struck from below
    float vine_ = 0.0f;    // px grown
    float cool_ = 0.0f;    // s before the next hit counts (a ground pound strikes every step of its dive)
    float bounce_ = 0.0f;  // display: the jolt of a hit
    mechart::Look look_;
};

}  // namespace cosmic
