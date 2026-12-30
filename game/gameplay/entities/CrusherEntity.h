#pragma once

// Simulation 49 (La Forge noyée): the crusher blocks (object « crusher »). A solid block that goes from where it is placed
// to its far end (dx, dy) and back, on its zone's clock:
//
//   « slam »   (rythme)  rests, shakes (« warn »), slams to its end speeding up, holds there, goes back slowly;
//   « route »  (trajet)  glides there and back at an even speed, waiting at each end;
//   « watch »  (guet)    rests until a player is in its way (the band it sweeps), then shakes and slams as « slam ».
//
// Nova standing on it goes with it. One in its way is pushed ahead of it; one it pushes against a solid (a wall, the
// ground, a ceiling, another crusher) is crushed: she loses a life and comes back at her checkpoint, as in the other
// traps. Small creatures caught the same way die; the bosses are only pushed. It works anywhere, under the lava too.

#include <cstdint>
#include <string>
#include <vector>

#include "engine/resources/ResourceManager.h"
#include "game/gameplay/Entity.h"

namespace cosmic {

/// The first rules that know the crushers (game/online/LevelFingerprint.h, kSimulationVersion 49).
constexpr int kCrusherSimulation = 49;

class CrusherEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    enum class Mode : uint8_t { Slam, Route, Watch };
    enum class Stage : uint8_t { Rest, Warn, Go, Hold, Back };
    /// What may overlap it once pushed (px): more is a body caught between it and a solid.
    static constexpr float kCrushSlack = 1.0f;
    /// A body overlapping it by less than this across its motion slips out by the nearest side instead (px).
    static constexpr float kSideSlip = 4.0f;

    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    void digest(std::vector<float>& out) const override;
    bool loopReset(GameWorld& w) override;
    std::string debugInfo() const override;

    Mode mode() const { return mode_; }
    Stage stage() const { return stage_; }
    /// Its place along its way: 0 at home, 1 at its far end.
    float progress() const { return progressOf(stage_, t_); }
    uint32_t colliderId() const { return collider_; }
    /// The band its box sweeps from home to its far end (what « watch » looks into).
    Rect sweep() const;
    /// The time of one whole cycle (« slam », « route »), from its props (s).
    float cycleLength() const;

private:
    float duration(Stage s) const;
    float progressOf(Stage s, float t) const;
    Stage next(Stage s) const;
    bool someoneInWay(GameWorld& w) const;
    void advance(GameWorld& w, float dt);
    void pushBodies(GameWorld& w, const Rect& from, const Rect& to);

    Mode mode_ = Mode::Slam;
    Stage stage_ = Stage::Rest;
    float t_ = 0.0f;
    bool running_ = true;
    Vec2 home_, way_;
    float length_ = 0.0f;
    float rest_ = 1.5f, warn_ = 0.5f, goTime_ = 0.4f, hold_ = 0.6f, backTime_ = 2.0f;
    uint32_t collider_ = 0;
    Vec2 prevPos_;
    float shake_ = 0.0f;  // display: the shake of its warning
    int style_ = 0;       // its look: a row pair of sprites/objects/crusher.png
    TexturePtr sheet_;
};

}  // namespace cosmic
