#pragma once

// Simulation 48: a geyser (object « geyser », game/gameplay/LiquidJets.h): a column of liquid bursting from its mouth
// (in a pool or on the ground: tests/test_liquid_containment.cpp holds it there) on a cycle of its zone's clock — the
// mouth bubbles (« warnTime »), the jet rises, stands, falls back (« jetTime »), every « period » s, moved on by
// « phase ». Lava and acid kill as their pools do; water and icy water lift Nova to its top, where she may stand.

#include <cstdint>

#include "engine/resources/ResourceManager.h"
#include "game/gameplay/Entity.h"
#include "game/gameplay/LiquidJets.h"

namespace cosmic {

class LiquidEntity;

class GeyserEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    /// The speed at which a column of water lifts what is in it (px/s, upwards).
    static constexpr float kLift = 330.0f;
    /// The thickness of the top of a column of water one stands on (a one-way platform).
    static constexpr float kTop = 6.0f;
    /// A pillar of sand rising under her feet sets her on its top if they are at most this far under it (px).
    static constexpr float kSandStep = 24.0f;

    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool wantsPlayerOverlap() const override { return true; }
    Rect overlapBox() const override { return column(); }
    bool overlaps(const Rect& body) const override;
    void onPlayerEnter(GameWorld& w) override;
    void onPlayerStay(GameWorld& w, float dt) override;
    void digest(std::vector<float>& out) const override;
    bool loopReset(GameWorld& w) override;
    std::string debugInfo() const override;

    const std::string& kind() const { return kind_; }
    bool hurts() const { return liquidHurts(kind_); }
    /// A pillar of sand: harmless, one stands on its top (carried up and down), it lifts no one.
    bool sand() const { return kind_ == "sand"; }
    const GeyserSpec& spec() const { return spec_; }
    const GeyserState& state() const { return state_; }
    /// The column standing now (height 0: none) and the mouth it rises from.
    Rect column() const { return geyserColumn(mouth_, spec_.width, state_.height); }
    Vec2 mouth() const { return mouth_; }
    /// A geyser comes out of a flat surface: a pool without waves, or flat ground under its whole mouth (the editor
    /// outlines it in red otherwise; tests/test_liquid_containment.cpp holds the levels to it).
    bool onFlat() const;

private:
    void place(GameWorld& w, float dt);
    std::string kind_;
    GeyserSpec spec_;
    GeyserState state_;
    Vec2 mouth_;
    float clock_ = 0.0f;
    uint32_t top_ = 0;  // a column of water: the one-way platform of its top
    bool topOn_ = false;
    float fxTimer_ = 0.0f;
    bool flat_ = true;  // on flat ground (its mouth in no pool)
    const LiquidEntity* pool_ = nullptr;  // the pool its mouth is in (display only: the jet seen out of its surface)
};

}  // namespace cosmic
