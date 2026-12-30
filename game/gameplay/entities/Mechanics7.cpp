// 2.181 (simulation 31): gravity zones and mini-planets (Mechanics7.h). Their rules run in fixedUpdate, before the
// players' step (GameWorld::fixedUpdate); their looks are display only.

#include "game/gameplay/entities/Mechanics7.h"

#include <algorithm>
#include <cmath>

#include "engine/core/DetMath.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/WorldFx.h"

namespace cosmic {

// ------------------------------------------------------------------ gravity zone

void GravityZoneEntity::init(GameWorld&) { on_ = obj_.prop<bool>("active", true); }

bool GravityZoneEntity::handleAction(GameWorld& w, const std::string& action, const Json&) {
    const bool was = on_;
    if (action == "open" || action == "on") on_ = true;
    else if (action == "close" || action == "off") on_ = false;
    else if (action == "toggle" || action == "activate") on_ = !on_;
    else return false;
    if (on_ != was) w.playSound("sounds/portal.wav", box.center(), 0.5f, on_ ? 0.8f : 0.6f);
    return true;
}

void GravityZoneEntity::fixedUpdate(GameWorld& w, float) {
    if (!on_) return;
    w.forEachPlayer([&](Player& p) {
        if (p.alive() && box.contains(p.box.center())) p.flipGravity();
    });
}

void GravityZoneEntity::update(GameWorld&, float dt) { scroll_ = std::fmod(scroll_ + 40.0f * dt, 48.0f); }

void GravityZoneEntity::render(RenderContext& ctx) {
    const Color c{190, 140, 255, 255};
    if (ctx.editor) ctx.r.drawWorldRect(box, c.withAlphaF(0.6f), 1.0f);
    if (!on_) return;
    WorldFx fx(ctx);
    fx.zone(box, c.withAlphaF(0.05f), BlendMode::Alpha);
    // Faint chevrons drifting up: the way things fall here.
    for (float y = box.y + 12.0f; y < box.bottom(); y += 48.0f)
        for (float x = box.x + 24.0f; x < box.right() - 8.0f; x += 72.0f) {
            const float off = std::fmod(x * 0.53f, 48.0f);
            float py = y - std::fmod(scroll_ + off, 48.0f);
            if (py < box.y + 6.0f) py += 48.0f;
            if (py > box.bottom() - 6.0f) continue;
            const float a = 0.22f + 0.18f * dmath::sin(ctx.time * 2.0f + x * 0.1f);
            fx.bar({x - 7.0f, py + 5.0f}, {x, py}, 1.5f, c.withAlphaF(a), BlendMode::Additive);
            fx.bar({x, py}, {x + 7.0f, py + 5.0f}, 1.5f, c.withAlphaF(a), BlendMode::Additive);
        }
}

// ------------------------------------------------------------------ mini-planet

float MiniPlanetEntity::core() const { return std::clamp(obj_.prop<float>("core", 64.0f), 8.0f, field() - 16.0f); }

void MiniPlanetEntity::init(GameWorld& w) { look_ = mechart::lookNear(w, box); }

void MiniPlanetEntity::fixedUpdate(GameWorld& w, float) {
    const Vec2 c = center();
    const float f = field();
    w.forEachPlayer([&](Player& p) {
        if (p.alive() && (p.box.center() - c).length() < f) p.pullToward(c, core());
    });
}

void MiniPlanetEntity::update(GameWorld&, float dt) { spin_ = std::fmod(spin_ + obj_.prop<float>("spin", 6.0f) * dt, 360.0f); }

void MiniPlanetEntity::render(RenderContext& ctx) {
    const Vec2 c = center();
    const float r = core(), f = field();
    const Color tone = mechart::metal(look_, {170, 160, 200, 255});
    // Its field: a thin atmosphere, brighter near the ground.
    ctx.r.drawWorldGlow(c, f, tone.withAlphaF(0.10f), BlendMode::Alpha);
    ctx.r.drawWorldGlow(c, r * 1.35f, tone.withAlphaF(0.22f));
    WorldFx(ctx).sprite(WorldFx::Sheet::Objects, "frost_ring", 0, c, {2.0f * f * 32.0f / 27.0f, 2.0f * f * 32.0f / 27.0f}, tone.withAlphaF(ctx.editor ? 0.6f : 0.18f), BlendMode::Additive);
    const Rect body = Rect::fromCenter(c, {r * 2.0f, r * 2.0f});
    if (!mechart::draw(ctx, "planet", body, mechart::metal(look_, {235, 230, 240, 255}), spin_))
        ctx.r.drawWorldGlow(c, r, tone);
}

}  // namespace cosmic
