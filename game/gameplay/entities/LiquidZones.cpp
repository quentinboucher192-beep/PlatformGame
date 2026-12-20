// The damage zones drawn as liquids (display only): the raids' magma (a pool rising, a cascade
// pouring), the pools and curtains of the arenas (star plasma, the abyss's dark water, the embers of
// the Phénix's nest, the Liche's ossuary), the raids' acid reflux and the toxic mist. Everything
// comes from the liquids' sheets (game/gameplay/LiquidBody.h): no shape is drawn by hand here
// (tests/test_liquid_body.cpp checks it).

#include <algorithm>
#include <cmath>

#include "engine/core/DetMath.h"
#include "engine/resources/ResourceManager.h"
#include "game/gameplay/LiquidBody.h"
#include "game/gameplay/entities/Entities.h"

namespace cosmic {

namespace {
constexpr float kHalfTurn = 3.14159265f;
}

void DamageZoneEntity::renderMagma(RenderContext& ctx) const {
    // 2.72 (raids), 2.128: molten rock (the lava's sheet, nothing shows through it): announced by the
    // floor cracking and glowing, heat rising to where it will reach; a pool rising with its swells
    // rolling in, a cascade pouring from its top; drained, it leaves cinders dying on the walls.
    // Drawn over the actors (GameRenderer): a glow at its surface above each body it hides.
    const float t = ctx.time;
    const LiquidLook look = liquidLook("magma", {255, 120, 50, 255});
    // La Forge en Boucle (docs/HORLOGER.md): a lava flow (style « coulee ») runs along the floor from the wall it comes
    // from: the same pool, its front (a soft edge of its sheet) running out over the floor.
    // 2.176: a wall of lava running sideways (« dir » right or left) is drawn like that flow.
    const bool flow = obj_.propStr("style", "toxic") == "coulee" || (rising_ && dir_ != 0);
    const bool pool = flow || box.w >= box.h || rising_;
    if (warnLeft_ > 0.0f && level_ < 0.99f) {
        const float near = 1.0f - std::clamp(warnLeft_ / 3.0f, 0.0f, 1.0f);  // brighter as it comes
        if (pool) drawLiquidWarning(ctx, box.x, box.right(), box.bottom(), box.y, look, t, near);
        else drawLiquidWarning(ctx, box.x - 8.0f, box.right() + 8.0f, box.y + 18.0f, box.y, look, t, near);  // the roof it pours from
    }
    const Rect b = magmaBody();
    if (b.h <= 0.5f || b.w <= 0.5f) return;
    if (!pool) {
        drawLiquidFall(ctx, b, look, t, 1.0f, level_ < 0.99f);
        return;
    }
    LiquidMotion m;
    if (draining_) {
        m.recede = 1.0f - std::clamp(level_, 0.0f, 1.0f);
        m.peakY = box.y;
    } else if (active && level_ < 1.0f) {
        m.surge = dmath::sin(kHalfTurn * std::clamp(level_, 0.0f, 1.0f));  // its swell rolls in, then calms as it nears the top
    }
    if (flow && level_ < 0.999f) {
        // The heat of its running front (a textured glow): where it reaches next.
        const float front = rising_ ? (dir_ == 2 ? b.x : b.right()) : (obj_.propStr("from", "west") == "east" ? b.x : b.right());
        ctx.r.drawWorldGlow({front, b.center().y}, 70.0f, Color{255, 190, 90, 255}.withAlphaF(0.55f + 0.15f * dmath::sin(t * 7.0f)));
    }
    // Solid to its floor, melting a little into the ground under it.
    drawLiquidBody(ctx, {b.x, b.y, b.w, b.h + 10.0f}, box.bottom() + 2.0f, look, t, 1.0f, m);
    // The glow of what it hides, just under its surface.
    auto fx = ctx.res.animation("animations/raid_magma.json");
    const AnimationClip* glow = fx && fx->texture ? fx->clip("glow") : nullptr;
    for (float x : hidden_) {
        const float sy = b.y - liquidSwell(x, t, b.x, b.right(), look.waves, m);
        if (glow) {
            const float fw = static_cast<float>(fx->frameWidth), fh = static_cast<float>(fx->frameHeight);
            const Rect src = fx->frameRect(*glow, 0);
            ctx.r.drawWorldTexture(*fx->texture, &src, {x - fw * 0.75f, sy - fh * 0.75f, fw * 1.5f, fh * 1.5f},
                                   Color{255, 220, 160, static_cast<uint8_t>(150 + 60 * dmath::sin(t * 6.0f + x))}, BlendMode::Additive);
        } else {
            ctx.r.drawWorldGlow({x, sy}, 18.0f, Color{255, 220, 150, 160});
        }
    }
}

void drawLiquidZone(RenderContext& ctx, const Rect& box, std::string_view style, bool active, float shown) {
    const float a = std::clamp(shown, 0.0f, 1.0f);
    if (a <= 0.0f) return;
    const float t = ctx.time;
    const Color accent = style == "abyss" ? Color{122, 230, 255, 255} : Color{157, 255, 58, 255};
    const LiquidLook look = liquidLook(liquidOfZone(style), accent);
    if (box.w >= box.h) {
        LiquidMotion m;
        float level = box.h;
        if (active) {
            m.surge = 1.0f - a;
        } else {
            level = box.h * std::pow(a, 0.8f);
            m.recede = 1.0f - a;
            m.peakY = box.y;
        }
        // Solid to its floor, melting a little into the ground under it.
        drawLiquidBody(ctx, {box.x, box.bottom() - level, box.w, level + 10.0f}, box.bottom() + 2.0f, look, t, active ? a : std::min(1.0f, a * 2.5f),
                       m);
        return;
    }
    Rect r = box;
    if (!active) {
        r.y = box.bottom() - box.h * a;
        r.h = box.h * a;
    }
    drawLiquidFall(ctx, r, look, t, active ? a : std::min(1.0f, a * 2.0f));
}

void drawToxicMist(RenderContext& ctx, const Rect& box, float shown) {
    const float a = std::clamp(shown, 0.0f, 1.0f);
    if (a <= 0.0f) return;
    const LiquidLook look = liquidLook("acid", {157, 255, 58, 255});
    auto fx = ctx.res.animation(look.sheet);
    const AnimationClip* mist = fx && fx->texture ? fx->clip("mist") : nullptr;
    if (mist) {
        const float fw = static_cast<float>(fx->frameWidth) - 2.0f * kLiquidGutter;
        const int n = std::max(1, mist->frameCount());
        for (float x = box.x; x < box.right(); x += fw) {
            const float w = std::min(fw, box.right() - x);
            Rect src = liquidFrame(*fx, *mist, (static_cast<int>(ctx.time * 6.0f) + static_cast<int>((x - box.x) / fw) * 5) % n);
            src.w = w;
            ctx.r.drawWorldTexture(*fx->texture, &src, {x, box.y, w, box.h}, Color{255, 255, 255, static_cast<uint8_t>(150 * a)});
        }
    }
    ctx.lights.add(box.center(), std::max(box.w, box.h) * 0.6f, Color{120, 200, 60, static_cast<uint8_t>(255 * a)});
}

// The styles of the arenas' zones (2.33 plasma, 2.53 the abyss, 2.56 the embers, 2.57 the souls).
void DamageZoneEntity::renderPlasma(RenderContext& ctx) const { drawLiquidZone(ctx, box, "plasma", active, shown_); }
void DamageZoneEntity::renderAbyss(RenderContext& ctx) const { drawLiquidZone(ctx, box, "abyss", active, shown_); }
void DamageZoneEntity::renderEmbers(RenderContext& ctx) const { drawLiquidZone(ctx, box, "embers", active, shown_); }
void DamageZoneEntity::renderSouls(RenderContext& ctx) const { drawLiquidZone(ctx, box, "souls", active, shown_); }

}  // namespace cosmic
