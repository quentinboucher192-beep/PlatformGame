#pragma once

#include "engine/core/Json.h"
#include "engine/core/Math.h"
#include "engine/core/Random.h"
#include "engine/rendering/ParticleSystem.h"

namespace cosmic {

class LiveEvents;
class Renderer;
class ResourceManager;
struct WorldView;

/// 2.165: the ambiance a running event of Cosmic Online asks for, drawn over a level (docs/online/EVENTS.md):
/// shooting stars, snow, drifting shadows, fireworks at the exit. Display only, with particles of its own (its
/// own random numbers): the simulation, the replays and the records never see it.
class EventAmbiance {
public:
    /// Every frame. `victoryT`: seconds since Nova reached the exit (< 0: not yet), `exitAt` where.
    void update(float dt, const LiveEvents& events, const WorldView& view, ResourceManager& res, const Json& presets, float victoryT,
                Vec2 exitAt);
    /// In world space, over the world (after GameRenderer::render).
    void render(Renderer& r, const WorldView& view);

private:
    ParticleSystem fx_;
    Random rng_{0xE7E27};
    bool ready_ = false;
    bool stars_ = false, snow_ = false, shadows_ = false, fireworks_ = false;
    float checkT_ = 0.0f, starT_ = 0.0f, snowT_ = 0.0f, shadowT_ = 0.0f, fireT_ = 0.0f;
    int bursts_ = 0;  // fireworks thrown at this exit
};

}  // namespace cosmic
