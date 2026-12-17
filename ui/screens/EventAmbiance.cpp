#include "ui/screens/EventAmbiance.h"

#include <algorithm>
#include <ctime>

#include "engine/rendering/Renderer.h"
#include "game/online/LiveEvents.h"

namespace cosmic {

namespace {
constexpr int kFireworkBursts = 7;
const Color kFireworkTints[] = {{255, 214, 120, 255}, {120, 220, 255, 255}, {255, 120, 200, 255}, {170, 255, 150, 255}};
}  // namespace

void EventAmbiance::update(float dt, const LiveEvents& events, const WorldView& view, ResourceManager& res, const Json& presets, float victoryT,
                           Vec2 exitAt, const std::string& planet) {
    if ((checkT_ -= dt) <= 0.0f) {  // the events start and end on the server's clock: asked once a second
        checkT_ = 1.0f;
        const int64_t now = static_cast<int64_t>(std::time(nullptr));
        stars_ = events.ambiance("shooting_stars", now);
        snow_ = events.ambiance("snow", now);
        shadows_ = events.ambiance("shadows", now);
        fireworks_ = events.ambiance("fireworks", now);
        eclipse_ = events.eclipse(planet, now) != nullptr;
    }
    veil_ = std::clamp(veil_ + (eclipse_ ? dt : -dt) / 2.5f, 0.0f, 1.0f);  // over a few seconds, never at once
    if (!ready_ && (stars_ || snow_ || shadows_ || fireworks_ || eclipse_)) {
        fx_.init(&res);
        fx_.loadPresets(presets);
        ready_ = true;
    }
    if (!ready_) return;
    const Rect v = view.visibleWorld();
    if (stars_ && (starT_ -= dt) <= 0.0f) {  // one now and then, from the upper part of the view, falling to the left
        starT_ = rng_.range(0.6f, 1.8f);
        fx_.emit("event_shooting_star", {rng_.range(v.x + v.w * 0.2f, v.x + v.w * 1.1f), rng_.range(v.y - 20.0f, v.y + v.h * 0.35f)});
    }
    if (snow_ && (snowT_ -= dt) <= 0.0f) {  // flakes all over the view (each one falls slowly for a few seconds)
        snowT_ = 0.03f;
        fx_.emit("snowfall", {rng_.range(v.x - 40.0f, v.x + v.w + 40.0f), rng_.range(v.y - 8.0f, v.y + v.h)}, rng_.range(0.8f, 1.6f));
    }
    if ((shadows_ || eclipse_) && (shadowT_ -= dt) <= 0.0f) {
        shadowT_ = shadows_ ? 0.35f : 0.7f;  // the eclipse: a few, in its dimmed light
        fx_.emit("event_shadow_wisps", {rng_.range(v.x, v.x + v.w), rng_.range(v.y + v.h * 0.4f, v.y + v.h)});
    }
    if (victoryT < 0.0f) bursts_ = 0;
    else if (fireworks_ && bursts_ < kFireworkBursts && (fireT_ -= dt) <= 0.0f) {  // the exit: a short show over Nova
        fireT_ = rng_.range(0.18f, 0.38f);
        const Vec2 at{exitAt.x + rng_.range(-140.0f, 140.0f), exitAt.y - rng_.range(110.0f, 220.0f)};
        const Color& tint = kFireworkTints[bursts_ % 4];
        fx_.emit("firework_burst", at, 1.0f, {}, &tint);
        fx_.emit("firework_glitter", at);
        ++bursts_;
    }
    fx_.update(dt);
}

void EventAmbiance::render(Renderer& r, const WorldView& view) {
    // 2.166: the eclipse dims the whole level (a dark violet veil), the HUD and the menus stay as they are.
    if (veil_ > 0.0f) r.fillRect(view.visibleWorld(), Color{10, 4, 26, static_cast<uint8_t>(120.0f * veil_)});
    if (!ready_ || fx_.count() == 0) return;
    fx_.render(r, false, view.visibleWorld());
    fx_.render(r, true, view.visibleWorld());
}

}  // namespace cosmic
