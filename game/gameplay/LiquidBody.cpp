#include "game/gameplay/LiquidBody.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "engine/animation/Animation.h"
#include "engine/core/DetMath.h"
#include "engine/resources/ResourceManager.h"
#include "game/gameplay/Entity.h"

namespace cosmic {

// Everything here is drawn from the liquids' sheets (tools/assetgen/environment/liquid_visuals.py)
// with drawWorldTexture, their light with drawWorldGlow and the light map: no shape by hand
// (tests/test_liquid_body.cpp checks it).

namespace {
constexpr float kFrame = 64.0f;          // a frame of the sheets (inside its gutter)
constexpr float kCrestRow = 16.0f;       // the crest's row in the surface and crest strips
constexpr float kBubbleSurface = 40.0f;  // the surface's row in the bubble frames
constexpr float kSeepFloor = 44.0f;      // the floor's row in the seep frames
constexpr float kEdgeW = 24.0f;          // the edge strip (its rim on column 6)
constexpr float kBodyLip = 10.0f;        // its body starts under its level (the surface strip over it)...
constexpr float kFadeIn = 24.0f;         // ...and fades in over this
constexpr int kBands = 6;                // a fade drawn in bands of the texture

float hash01(uint32_t n) {
    n = (n ^ 61u) ^ (n >> 16);
    n *= 9u;
    n ^= n >> 4;
    n *= 0x27d4eb2du;
    n ^= n >> 15;
    return static_cast<float>(n & 0xffffffu) / 16777216.0f;
}

float fract(float v) { return v - std::floor(v); }

/// A liquid's sheet and the frames of its rows at a moment.
struct Sheet {
    AnimationSetPtr set;
    bool ok() const { return set && set->texture; }
    const Texture& tex() const { return *set->texture; }
    const AnimationClip* clip(const char* name) const { return ok() ? set->clip(name) : nullptr; }
    /// Frame `f` of a clip: its picture, inside its gutter.
    Rect at(const AnimationClip& c, int f) const { return liquidFrame(*set, c, f); }
    Rect frame(const AnimationClip& c, float t, float fps, int offset = 0) const {
        const int n = std::max(1, c.frameCount());
        int f = (static_cast<int>(std::floor(t * fps)) + offset) % n;
        if (f < 0) f += n;
        return at(c, f);
    }
};

Sheet sheetOf(RenderContext& ctx, const LiquidLook& look) { return {ctx.res.animation(look.sheet)}; }

uint8_t a8(float v) { return static_cast<uint8_t>(std::clamp(v, 0.0f, 255.0f)); }
Color white(float alpha) { return Color{255, 255, 255, a8(alpha)}; }
Color tinted(Color c, float k) { return c.withAlpha(a8(static_cast<float>(c.a) * k)); }

/// `src` (a frame) repeated over `area`, a tile's corner on (ox, oy), only what is on screen.
void tile(RenderContext& ctx, const Texture& tex, const Rect& src, const Rect& area, float ox, float oy, Color tint,
          BlendMode blend = BlendMode::Alpha, bool flipX = false, bool flipY = false, float scale = 1.0f) {
    if (tint.a == 0) return;
    const Rect a = area.intersection(ctx.r.view().visibleWorld().expanded(4.0f));
    if (a.w <= 0.01f || a.h <= 0.01f) return;
    const float fw = src.w * scale, fh = src.h * scale;
    const float tx0 = ox + std::floor((a.x - ox) / fw) * fw, ty0 = oy + std::floor((a.y - oy) / fh) * fh;
    for (float ty = ty0; ty < a.bottom(); ty += fh) {
        const float top = std::max(ty, a.y), bot = std::min(ty + fh, a.bottom());
        if (bot <= top) continue;
        for (float tx = tx0; tx < a.right(); tx += fw) {
            const float l = std::max(tx, a.x), r = std::min(tx + fw, a.right());
            if (r <= l) continue;
            Rect s{src.x + (flipX ? tx + fw - r : l - tx) / scale, src.y + (flipY ? ty + fh - bot : top - ty) / scale, (r - l) / scale,
                   (bot - top) / scale};
            ctx.r.drawWorldTexture(tex, &s, {l, top, r - l, bot - top}, tint, blend, flipX, 0.0f, nullptr, flipY);
        }
    }
}

/// `src` repeated along x over [x0, x1], stretched over the height [y, y + h].
void tileX(RenderContext& ctx, const Texture& tex, const Rect& src, float x0, float x1, float y, float h, float ox, Color tint,
           BlendMode blend = BlendMode::Alpha) {
    if (tint.a == 0 || h <= 0.01f) return;
    const Rect vis = ctx.r.view().visibleWorld().expanded(4.0f);
    x0 = std::max(x0, vis.x);
    x1 = std::min(x1, vis.right());
    if (x1 <= x0 || y > vis.bottom() || y + h < vis.y) return;
    for (float tx = ox + std::floor((x0 - ox) / src.w) * src.w; tx < x1; tx += src.w) {
        const float l = std::max(tx, x0), r = std::min(tx + src.w, x1);
        if (r <= l) continue;
        Rect s = src;
        s.x += l - tx;
        s.w = r - l;
        ctx.r.drawWorldTexture(tex, &s, {l, y, r - l, h}, tint, blend);
    }
}

/// The width of the slices a strip is drawn in to follow its swell: a few screen pixels, a divisor
/// of a frame (a slice never straddles two tiles).
float sliceWidth(const RenderContext& ctx) {
    const float s = ctx.r.view().scale;
    return s >= 2.5f ? 1.0f : s >= 1.2f ? 2.0f : 4.0f;
}

/// A strip (surface, crest) following the swell of a surface from x0 to x1, its row `row` on it,
/// cut at `bottom` (the bottom of its body).
template <class SwellAt>
void strip(RenderContext& ctx, const Texture& tex, const Rect& src, float x0, float x1, float ox, float row, float bottom, SwellAt swellY,
           Color tint, BlendMode blend = BlendMode::Alpha) {
    if (tint.a == 0) return;
    const float ws = sliceWidth(ctx);
    const int per = static_cast<int>(kFrame / ws);  // slices in a frame
    // Counted in whole slices (no rounding drift: each slice reads its own columns of the frame).
    for (int64_t i = static_cast<int64_t>(std::floor((x0 - ox) / ws));; ++i) {
        const float x = ox + static_cast<float>(i) * ws;
        if (x >= x1) break;
        const float l = std::max(x, x0), r = std::min(x + ws, x1);
        if (r <= l) continue;
        const int64_t m = ((i % per) + per) % per;
        const float u = static_cast<float>(m) * ws + (l - x);
        const float w = std::min(r - l, kFrame - u);
        if (w <= 0.0f) continue;
        const float y = swellY(l + w * 0.5f) - row;
        const float h = std::min(src.h, bottom - y);
        if (h <= 0.5f) continue;
        Rect s = src;
        s.x += u;
        s.w = w;
        s.h = h;
        ctx.r.drawWorldTexture(tex, &s, {l, y, w, h}, tint, blend);
    }
}

/// How many of what flies over it, and how they fly.
struct MoteStyle {
    float per = 80.0f;     // one every `per` px of its width
    float rise = 70.0f;    // how high they fly
    float period = 2.6f;   // seconds of a flight
    bool additive = true;  // they glow
    bool spray = false;    // drops thrown up and falling back (the dark water)
};

MoteStyle motesOf(const LiquidLook& l) {
    switch (l.kind) {
        case LiquidKind::Tide: return {60.0f, 26.0f, 1.1f, false, true};
        case LiquidKind::Acid: return {70.0f, 46.0f, 2.8f, false, false};
        case LiquidKind::Plasma: return {70.0f, 60.0f, 2.0f, true, false};
        case LiquidKind::Embers: return {50.0f, 80.0f, 2.8f, true, false};
        case LiquidKind::Souls: return {80.0f, 70.0f, 3.6f, false, false};
        case LiquidKind::Lava: break;
    }
    return {64.0f, 80.0f, 2.6f, true, false};
}
}  // namespace

Rect liquidFrame(const AnimationSet& set, const AnimationClip& clip, int frame) {
    const Rect r = set.frameRect(clip, frame);
    return {r.x + kLiquidGutter, r.y + kLiquidGutter, r.w - 2.0f * kLiquidGutter, r.h - 2.0f * kLiquidGutter};
}

LiquidLook liquidLook(std::string_view look, Color accent) {
    LiquidLook l;
    if (look == "acid") {
        l = {{74, 172, 40, 188}, {18, 60, 22, 232}, accent.withAlpha(230), {225, 255, 190, 200}, accent.withAlpha(255), true};
        l.kind = LiquidKind::Acid;
        l.sheet = "animations/flood_acid.json";
        l.drift = 6.0f;
        l.fallSpeed = 60.0f;
        l.bubblesInside = true;
    } else if (look == "plasma") {
        l = {{206, 62, 176, 192}, {78, 10, 62, 234}, {255, 170, 235, 230}, {255, 230, 250, 210}, {255, 120, 220, 255}, true};
        l.kind = LiquidKind::Plasma;
        l.sheet = "animations/flood_plasma.json";
        l.drift = 8.0f;
        l.fallSpeed = -34.0f;  // its curtains shimmer upward
        l.bubblesInside = true;
    } else if (look == "tide" || look == "abyss") {
        l = {{30, 66, 116, 205}, {6, 14, 40, 238}, accent.withAlpha(210), {235, 250, 255, 190}, accent.withAlpha(255), false};
        l.kind = LiquidKind::Tide;
        l.sheet = "animations/flood_tide.json";
        l.drift = 10.0f;
        l.fallSpeed = 96.0f;
        l.waves = 1.25f;
        l.bubblesInside = true;
    } else if (look == "embers") {
        l = {{120, 108, 100, 232}, {40, 20, 16, 242}, {255, 150, 60, 200}, {255, 200, 120, 200}, {255, 120, 50, 255}, true};
        l.kind = LiquidKind::Embers;
        l.sheet = "animations/flood_embers.json";
        l.drift = 0.0f;
        l.fallSpeed = -52.0f;  // a wall of fire: its flames lick up
        l.waves = 0.25f;
    } else if (look == "souls") {
        l = {{52, 66, 80, 228}, {10, 14, 22, 242}, {150, 240, 220, 220}, {200, 255, 240, 200}, {150, 240, 220, 255}, true};
        l.kind = LiquidKind::Souls;
        l.sheet = "animations/flood_souls.json";
        l.drift = 0.0f;
        l.fallSpeed = -26.0f;  // its souls drift up
        l.waves = 0.2f;
    } else {
        l = {{236, 96, 32, 200}, {112, 22, 8, 236}, {255, 200, 90, 230}, {255, 240, 180, 210}, {255, 120, 50, 255}, true};
        l.waves = 0.8f;  // thick: a slower, lower swell
        l.opaque = look == "magma";
    }
    return l;
}

LiquidLook liquidPoolLook(std::string_view kind, float waveHeight) {
    LiquidLook l;
    if (kind == "lava") {
        l = liquidLook("lava", {255, 120, 50, 255});
    } else if (kind == "acid") {
        l = liquidLook("acid", {157, 255, 58, 255});
    } else if (kind == "icewater") {
        l = liquidLook("tide", {168, 228, 255, 255});
        l.shallow = {52, 118, 196, 196};
        l.deep = {10, 28, 70, 236};
    } else {
        l = liquidLook("tide", {57, 240, 216, 255});
        l.shallow = {26, 128, 122, 192};
        l.deep = {6, 38, 44, 234};
    }
    l.waves *= std::clamp(waveHeight, 0.0f, 3.0f);
    return l;
}

std::string_view liquidOfZone(std::string_view style) {
    if (style == "magma" || style == "plasma" || style == "embers" || style == "souls") return style;
    if (style == "abyss") return "tide";
    return "acid";  // « toxic »: its mist; over the actors, the raids' acid
}

LiquidMotion liquidMotion(float age, float rise, float hold, float fall, float peakY) {
    LiquidMotion m;
    if (age < rise) {
        m.surge = dmath::sin(3.14159265f * std::clamp(age / std::max(0.05f, rise), 0.0f, 1.0f));
    } else if (age < rise + hold) {
        const float k = 1.0f - std::clamp((age - rise) / 1.6f, 0.0f, 1.0f);
        m.settle = k * k;
    } else {
        m.recede = std::clamp((age - rise - hold) / std::max(0.05f, fall), 0.0f, 1.0f);
        m.peakY = peakY;
    }
    return m;
}

float liquidSwell(float x, float t, float left, float right, float waves, const LiquidMotion& m) {
    // Waves of three lengths running both ways (an irregular crest, never columns), taller as it
    // settles; while it rises, long swells rolling in from each wall.
    const float amp = 2.4f * waves * (1.0f + 1.2f * std::clamp(m.settle, 0.0f, 1.0f));
    float h = amp * (0.55f * dmath::sin(x * 0.021f - t * 1.6f) + 0.3f * dmath::sin(x * 0.047f + t * 2.3f + 1.7f) +
                     0.15f * dmath::sin(x * 0.103f - t * 3.7f + 0.4f));
    const float surge = std::clamp(m.surge, 0.0f, 1.0f);
    if (surge > 0.0f) {
        const float fromLeft = dmath::sin((x - left) * 0.0125f - t * 3.4f), fromRight = dmath::sin((right - x) * 0.017f - t * 2.9f + 0.8f);
        h += surge * (3.2f + 1.6f * waves) * (0.6f * fromLeft * fromLeft * fromLeft + 0.4f * fromRight);
    }
    // A meniscus against each wall: the liquid climbs it a little.
    const float near = std::min(x - left, right - x);
    if (near < 10.0f && near >= 0.0f) h += 1.8f * (1.0f - near / 10.0f) * (1.0f - near / 10.0f);
    return std::clamp(h, -kMaxSwell, kMaxSwell);
}

void drawLiquidBody(RenderContext& ctx, const Rect& body, float solidBottom, const LiquidLook& look, float t, float alpha, const LiquidMotion& m) {
    if (body.w <= 0.5f || body.h <= 0.5f || alpha <= 0.0f) return;
    const Rect vis = ctx.r.view().visibleWorld().expanded(16.0f);
    const float x0 = std::max(body.x, vis.x), x1 = std::min(body.right(), vis.right());
    const float top = body.y;
    const bool receding = m.recede > 0.0f && m.recede < 1.0f && m.peakY < top - 2.0f;
    const float highest = receding ? m.peakY : top;
    if (x1 <= x0 || highest - 96.0f - m.reach > vis.bottom() || body.bottom() < vis.y) return;
    const float a = std::clamp(alpha, 0.0f, 1.0f);
    const float solid = std::clamp(solidBottom, top + 1.0f, body.bottom());
    const float shallowA = look.opaque ? 255.0f : static_cast<float>(look.shallow.a);
    const float deepA = look.opaque ? 255.0f : static_cast<float>(look.deep.a);
    const float surge = std::clamp(m.surge, 0.0f, 1.0f), settle = std::clamp(m.settle, 0.0f, 1.0f);
    auto surfaceY = [&](float x) { return m.surface ? m.surface(x) : top - liquidSwell(x, t, body.x, body.right(), look.waves, m); };
    const Sheet sh = sheetOf(ctx, look);
    const float glowStep = 96.0f;
    const float lx0 = body.x + 48.0f + std::max(0.0f, std::floor((x0 - 120.0f - body.x - 48.0f) / glowStep) * glowStep);
    if (!sh.ok()) {
        // No sheet (an incomplete install): its light only.
        for (float x = lx0; x < std::min(body.right(), x1 + 120.0f); x += glowStep) ctx.lights.add({x, top}, 110.0f, tinted(look.light, a));
        return;
    }
    const Texture& tex = sh.tex();

    // What it left above its surface as it drains: wet streaks or cinders on the walls behind,
    // thicker against its walls, the line where it stood, fading with it.
    if (receding) {
        const float fade = 1.0f - std::clamp(m.recede, 0.0f, 1.0f);
        if (const AnimationClip* tc = sh.clip("trace")) {
            const Rect src = sh.frame(*tc, t, 6.0f);
            const float h = top - m.peakY + 6.0f;
            tile(ctx, tex, src, {x0, m.peakY, x1 - x0, h}, body.x, m.peakY, white(170.0f * fade * a));
            tile(ctx, tex, src, {body.x, m.peakY, std::min(22.0f, body.w), h}, body.x, m.peakY, white(255.0f * fade * a));
            tile(ctx, tex, src, {body.right() - std::min(22.0f, body.w), m.peakY, std::min(22.0f, body.w), h}, body.x, m.peakY,
                 white(255.0f * fade * a));
        }
        if (const AnimationClip* cc = sh.clip("crest"))
            tileX(ctx, tex, sh.frame(*cc, t, 10.0f), x0, x1, m.peakY - kCrestRow, kFrame, body.x, tinted(look.crest, 0.35f * fade * a),
                  BlendMode::Additive);
    }

    const float bx = body.x + look.drift * 0.45f * t;
    // Its body from fa to fb under a surface at ft (the whole of it at once; under the waves of a pool, slice by slice).
    auto fill = [&](float fa, float fb, float ft) {
        // The body: its own pattern moving in place (drifting slowly), fading in under the surface strip,
        // darker deeper; under its floor it fades out into the ground.
        const float bodyTop = ft + kBodyLip;
        if (const AnimationClip* bc = sh.clip("body"); bc && solid > bodyTop) {
            // Two layers of it, apart, out of step and the second one mirrored (its tiles never show),
            // each fading in under the surface strip, solid down to its floor, fading out under it.
            const float fadeEnd = std::min(bodyTop + (look.opaque ? 8.0f : kFadeIn), solid);  // opaque: hardly faded
            const float sink = body.bottom() - solid;
            auto layer = [&](const Rect& src, float ox, float oy, float k, bool flip) {
                for (int i = 0; i < kBands; ++i) {
                    const float y0 = bodyTop + (fadeEnd - bodyTop) * static_cast<float>(i) / kBands;
                    const float y1 = bodyTop + (fadeEnd - bodyTop) * static_cast<float>(i + 1) / kBands;
                    tile(ctx, tex, src, {fa, y0, fb - fa, y1 - y0}, ox, oy, white(deepA * a * k * static_cast<float>(i + 1) / (kBands + 1)), BlendMode::Alpha, flip);
                }
                tile(ctx, tex, src, {fa, fadeEnd, fb - fa, solid - fadeEnd}, ox, oy, white(deepA * a * k), BlendMode::Alpha, flip);
                for (int i = 0; i < kBands && sink > 0.5f; ++i)
                    tile(ctx, tex, src, {fa, solid + sink * static_cast<float>(i) / kBands, fb - fa, sink / kBands}, ox, oy,
                         white(deepA * a * k * (1.0f - (static_cast<float>(i) + 0.5f) / kBands)), BlendMode::Alpha, flip);
            };
            layer(sh.frame(*bc, t, 8.0f), bx, solid, 1.0f, false);
            layer(sh.frame(*bc, t, 8.0f, bc->frameCount() / 2), body.x + 29.0f - look.drift * 0.3f * t, solid + 41.0f, 0.55f, true);
        }
        if (const AnimationClip* dc = sh.clip("depth"); dc && solid > bodyTop) {
            // Its ramp over `span` px (cut at its floor when it is shallower), then as dark as it gets.
            const Rect src = sh.frame(*dc, 0.0f, 1.0f);
            const float span = std::clamp((solid - bodyTop) * 0.8f, 60.0f, 170.0f);
            const float shown = std::min(span, solid - bodyTop);
            const Color deep = tinted(look.deep.withAlpha(255), 0.78f * a);
            Rect part = src;
            part.h = src.h * shown / span;
            ctx.r.drawWorldTexture(tex, &part, {fa, bodyTop, fb - fa, shown}, deep);
            Rect last = src;
            last.y += std::max(0.0f, part.h - 1.0f);
            last.h = 1.0f;
            if (solid > bodyTop + span) ctx.r.drawWorldTexture(tex, &last, {fa, bodyTop + span, fb - fa, solid - bodyTop - span}, deep);
            const float sink = body.bottom() - solid;
            for (int i = 0; i < kBands && sink > 0.5f; ++i)
                ctx.r.drawWorldTexture(tex, &last, {fa, solid + sink * static_cast<float>(i) / kBands, fb - fa, sink / kBands},
                                       tinted(deep, 1.0f - (static_cast<float>(i) + 0.5f) / kBands));
        }
    };
    if (m.surface) {
        const float ws = 6.0f;
        for (float xa = body.x + std::floor((x0 - body.x) / ws) * ws; xa < x1; xa += ws) {
            const float fa = std::max(xa, x0), fb = std::min(xa + ws, x1);
            if (fb > fa) fill(fa, fb, std::min(std::max(surfaceY(fa), surfaceY(fb)), body.bottom() - 2.0f));
        }
    } else {
        fill(x0, x1, top);
    }

    // A soft edge against each wall: its rim along it, its fringe over the wall's face (under the
    // surface strip, which covers its top).
    if (const AnimationClip* ec = sh.clip("edge")) {
        Rect src = sh.frame(*ec, t, 10.0f);
        src.w = kEdgeW;
        if (body.x >= vis.x - kEdgeW) {
            const float y = surfaceY(body.x) + 2.0f;
            tile(ctx, tex, src, {body.x - 6.0f, y, kEdgeW, solid - y}, body.x - 6.0f, solid, white(shallowA * a));
        }
        if (body.right() <= vis.right() + kEdgeW) {
            const float y = surfaceY(body.right()) + 2.0f;
            tile(ctx, tex, src, {body.right() + 6.0f - kEdgeW, y, kEdgeW, solid - y}, body.right() + 6.0f - kEdgeW, solid, white(shallowA * a),
                 BlendMode::Alpha, true);
        }
    }

    // Its surface: its skin (the crust that splits, the foam, the sheen...) and its crest, following
    // the swell, drifting along it; then the light under it.
    const float sx = body.x + look.drift * t;
    // Vapour hanging over it (the acid's fumes, the heat over the lava, the souls' mist, ash).
    const float haze = look.kind == LiquidKind::Acid     ? 0.5f
                       : look.kind == LiquidKind::Souls  ? 0.55f
                       : look.kind == LiquidKind::Embers ? 0.35f
                       : look.kind == LiquidKind::Plasma ? 0.25f
                       : look.kind == LiquidKind::Lava   ? 0.2f
                                                         : 0.0f;
    if (const AnimationClip* hc = sh.clip("mist"); hc && haze > 0.0f && !m.surface)  // a flat band: not over waves
        tileX(ctx, tex, sh.frame(*hc, t, 6.0f), x0, x1, top - 36.0f, 40.0f, body.x - look.drift * 0.7f * t,
              white(255.0f * std::min(1.0f, haze * (1.0f + 0.5f * surge)) * a));
    if (const AnimationClip* sc = sh.clip("surface"))
        strip(ctx, tex, sh.frame(*sc, t, 10.0f), x0, x1, sx, kCrestRow, body.bottom(), surfaceY, white(shallowA * a));
    if (const AnimationClip* gc = sh.clip("glow"); gc && !m.surface) {
        const float gk = look.kind == LiquidKind::Tide ? 0.45f : look.kind == LiquidKind::Souls ? 0.5f : 0.32f;
        tile(ctx, tex, sh.frame(*gc, t, 8.0f), {x0, top + 7.0f + 3.0f * surge, x1 - x0, std::min(kFrame, solid - top - 7.0f)}, bx,
             top + 7.0f + 3.0f * surge, tinted(look.crest.withAlpha(255), gk * a), BlendMode::Additive);
    }
    if (const AnimationClip* cc = sh.clip("crest"))
        strip(ctx, tex, sh.frame(*cc, t, 10.0f), x0, x1, sx, kCrestRow, body.bottom(), surfaceY,
              tinted(look.crest, (0.72f + 0.35f * surge + 0.2f * settle) * a), BlendMode::Additive);

    // Bubbles: rising inside it when it is see-through, swelling and popping at its surface; more
    // of them while it rises.
    if (const AnimationClip* bc = sh.clip("bubble"); bc && bc->frameCount() >= 12) {
        const float depth = solid - top;
        const int n = std::max(1, static_cast<int>(body.w / 46.0f * (1.0f + 1.6f * surge + 0.5f * settle)));
        for (int k = 0; k < n; ++k) {
            const uint32_t uk = static_cast<uint32_t>(k);
            const float period = 1.5f + 1.5f * hash01(uk * 7u + 1u);
            const float cyc = t / period + hash01(uk * 13u + 5u);
            const float ph = fract(cyc);
            const uint32_t gen = static_cast<uint32_t>(static_cast<int64_t>(std::floor(cyc)) & 0xffff);
            const float x = body.x + 10.0f + hash01(uk * 31u + gen * 977u) * std::max(0.0f, body.w - 20.0f);
            if (x < vis.x - 32.0f || x > vis.right() + 32.0f) continue;
            const float sy = surfaceY(x);
            if (ph < 0.55f) {
                if (!look.bubblesInside || depth < 30.0f) continue;
                const float q = ph / 0.55f;
                const float from = top + std::min(depth - 10.0f, 110.0f);
                const float y = from + (sy + 6.0f - from) * q;
                const Rect src = sh.at(*bc, std::min(4, static_cast<int>(q * 5.0f)));
                ctx.r.drawWorldTexture(tex, &src, {x + 2.0f * dmath::sin(t * 3.0f + static_cast<float>(k)) - 32.0f, y - 32.0f, kFrame, kFrame},
                                       white(200.0f * a * std::min(1.0f, q * 4.0f)));
            } else {
                const float q = (ph - 0.55f) / 0.45f;
                const Rect src = sh.at(*bc, 5 + std::min(6, static_cast<int>(q * 7.0f)));
                if (m.surface) {
                    // On a wave: lying along its slope, a little sunk in it, swelling out of it and gone as it bursts
                    // (never a ball standing on the slope).
                    const float slope = std::atan2(surfaceY(x + 4.0f) - surfaceY(x - 4.0f), 8.0f) * 57.29578f;
                    const Vec2 pivot{32.0f, kBubbleSurface};
                    const float fade = std::min(1.0f, q * 5.0f) * (1.0f - q * q);
                    ctx.r.drawWorldTexture(tex, &src, {x - 32.0f, sy - kBubbleSurface + 5.0f, kFrame, kFrame}, white(235.0f * a * fade),
                                           BlendMode::Alpha, false, slope, &pivot);
                } else {
                    ctx.r.drawWorldTexture(tex, &src, {x - 32.0f, sy - kBubbleSurface, kFrame, kFrame}, white(255.0f * a));
                }
            }
        }
    }

    // What flies over it: embers, sparks, vapour, souls; the dark water's spray while it surges; as
    // it drains, embers dying over the cinders.
    if (const AnimationClip* mc = sh.clip("mote")) {
        const MoteStyle ms = motesOf(look);
        float rate = 0.6f + 1.3f * surge + 0.5f * settle;
        if (ms.spray) rate = 0.15f + 1.6f * surge + 0.8f * settle;
        const int n = static_cast<int>(body.w / ms.per * rate);
        for (int k = 0; k < n; ++k) {
            const uint32_t uk = static_cast<uint32_t>(k);
            const float period = ms.period * (0.75f + 0.5f * hash01(uk * 17u + 3u));
            const float cyc = t / period + hash01(uk * 23u + 11u);
            const float ph = fract(cyc);
            const uint32_t gen = static_cast<uint32_t>(static_cast<int64_t>(std::floor(cyc)) & 0xffff);
            float x = body.x + 6.0f + hash01(uk * 41u + gen * 1013u) * std::max(0.0f, body.w - 12.0f);
            if (x < vis.x - 32.0f || x > vis.right() + 32.0f) continue;
            const float sy = surfaceY(x);
            float y;
            float fa;
            if (ms.spray) {
                y = sy - 4.0f * ms.rise * ph * (1.0f - ph);
                x += (hash01(uk * 5u + gen) - 0.5f) * 24.0f * ph;
                fa = 1.0f - ph * ph;
            } else {
                y = sy - 6.0f - ph * ms.rise * (0.6f + 0.4f * hash01(uk * 3u + gen));
                x += 6.0f * dmath::sin(t * 1.7f + static_cast<float>(k) * 2.1f) * ph;
                fa = std::min(1.0f, ph * 6.0f) * (1.0f - ph);
            }
            const Rect src = sh.frame(*mc, t, 12.0f, k * 5);
            ctx.r.drawWorldTexture(tex, &src, {x - 32.0f, y - 32.0f, kFrame, kFrame}, white(255.0f * fa * a),
                                   ms.additive ? BlendMode::Additive : BlendMode::Alpha);
        }
        if (receding && (look.kind == LiquidKind::Lava || look.kind == LiquidKind::Embers)) {
            const float fade = 1.0f - std::clamp(m.recede, 0.0f, 1.0f);
            const int dying = static_cast<int>(body.w / 50.0f);
            for (int k = 0; k < dying; ++k) {
                const uint32_t uk = static_cast<uint32_t>(k);
                const float x = body.x + hash01(uk * 59u + 7u) * body.w;
                if (x < vis.x - 32.0f || x > vis.right() + 32.0f) continue;
                const float y = m.peakY + hash01(uk * 61u + 3u) * std::max(0.0f, top - m.peakY) + 10.0f * fract(t * 0.2f + hash01(uk));
                const Rect src = sh.frame(*mc, t, 6.0f, k * 3);
                ctx.r.drawWorldTexture(tex, &src, {x - 32.0f, y - 32.0f, kFrame, kFrame}, white(150.0f * fade * fade * a), BlendMode::Additive);
            }
        }
    }

    // Its glow: over its surface (brighter while it surges), and from within when it shines.
    for (float x = lx0; x < std::min(body.right(), x1 + 120.0f); x += glowStep) {
        const float y = surfaceY(x);
        ctx.r.drawWorldGlow({x, y - 4.0f}, 52.0f + 14.0f * surge, tinted(look.light, (0.14f + 0.1f * surge) * a));
        ctx.lights.add({x, top}, 110.0f, tinted(look.light, a));
    }
    if (look.glowsInside && solid - top > 24.0f) {
        const float depth = solid - top;
        const float r = std::clamp(depth * 0.7f, 60.0f, 150.0f);
        const float ly = top + kBodyLip + std::min(depth * 0.5f, 120.0f);
        for (float x = lx0 + 48.0f; x < std::min(body.right(), x1 + 120.0f); x += glowStep) ctx.lights.add({x, ly}, r, tinted(look.light, 0.55f * a));
    }
}

void drawLiquidFall(RenderContext& ctx, const Rect& r, const LiquidLook& look, float t, float alpha, bool pouring) {
    if (r.w <= 0.5f || r.h <= 0.5f || alpha <= 0.0f) return;
    const Rect vis = ctx.r.view().visibleWorld().expanded(32.0f);
    if (!r.intersects(vis)) return;
    const float a = std::clamp(alpha, 0.0f, 1.0f);
    const Sheet sh = sheetOf(ctx, look);
    const Color light = tinted(look.light, a);
    if (!sh.ok()) {
        for (float y = r.y + 60.0f; y < r.bottom(); y += 140.0f) ctx.lights.add({r.center().x, y}, 140.0f, light);
        return;
    }
    const Texture& tex = sh.tex();
    const float bodyA = look.opaque ? 255.0f : static_cast<float>(look.shallow.a) + 30.0f;
    // It flows: its tiles scroll along it (a curtain of fire or of souls rises, water falls).
    const float oy = r.y + std::fmod(look.fallSpeed * t, kFrame);
    const float front = pouring ? r.bottom() - 16.0f : r.bottom();
    if (const AnimationClip* fc = sh.clip("fall")) {
        // Two sheets of it, the second wider, slower and mirrored, so that no column repeats along it.
        const Rect area{r.x, r.y, r.w, front - r.y};
        tile(ctx, tex, sh.frame(*fc, t, 12.0f), area, r.x, oy, white(bodyA * a * (look.opaque ? 1.0f : 0.7f)));
        const float oy2 = r.y + std::fmod(look.fallSpeed * 0.65f * t, kFrame * 1.5f);
        tile(ctx, tex, sh.frame(*fc, t, 9.0f, 6), area, r.x + 23.0f, oy2, white(bodyA * a * 0.5f), BlendMode::Alpha, true, false, 1.5f);
    }
    // Its edges, soft and wavering, flowing with it.
    if (const AnimationClip* ec = sh.clip("edge")) {
        Rect src = sh.frame(*ec, t, 10.0f);
        src.w = kEdgeW;
        tile(ctx, tex, src, {r.x - 6.0f, r.y, kEdgeW, front - r.y}, r.x - 6.0f, oy, white(bodyA * a));
        tile(ctx, tex, src, {r.right() + 6.0f - kEdgeW, r.y, kEdgeW, front - r.y}, r.right() + 6.0f - kEdgeW, oy, white(bodyA * a),
             BlendMode::Alpha, true);
    }
    if (pouring) {
        // Its front running down: its own surface turned over, rippling.
        const float stripTop = r.bottom() + kCrestRow - kFrame, from = std::max(stripTop, r.y);  // never above its source
        if (const AnimationClip* sc = sh.clip("surface"))
            tile(ctx, tex, sh.frame(*sc, t, 10.0f), {r.x, from, r.w, r.bottom() + kCrestRow - from}, r.x, stripTop, white(bodyA * a),
                 BlendMode::Alpha, false, true);
    } else if (const AnimationClip* mc = sh.clip("mist")) {
        // At its foot: a haze where it meets the ground (or rises from it).
        tileX(ctx, tex, sh.frame(*mc, t, 6.0f), r.x - 20.0f, r.right() + 20.0f, r.bottom() - 40.0f, 44.0f, r.x - 20.0f, white(200.0f * a));
    }
    // What it carries: souls and sparks drifting up through it, drops splashing at its foot.
    if (const AnimationClip* mc = sh.clip("mote")) {
        const MoteStyle ms = motesOf(look);
        const int n = std::max(1, static_cast<int>(r.h / 90.0f));
        for (int k = 0; k < n; ++k) {
            const uint32_t uk = static_cast<uint32_t>(k);
            const float ph = fract(t / (ms.period * 1.6f) + hash01(uk * 19u + 2u));
            const float x = r.x + r.w * (0.15f + 0.7f * hash01(uk * 29u + 4u)) + 4.0f * dmath::sin(t + static_cast<float>(k));
            const float y = look.fallSpeed < 0.0f ? r.bottom() - ph * r.h : r.y + ph * (front - r.y);
            const float fa = dmath::sin(ph * 3.1415927f);
            const Rect src = sh.frame(*mc, t, 12.0f, k * 5);
            ctx.r.drawWorldTexture(tex, &src, {x - 32.0f, y - 32.0f, kFrame, kFrame}, white(220.0f * fa * a),
                                   ms.additive ? BlendMode::Additive : BlendMode::Alpha);
        }
    }
    for (float y = r.y + 50.0f; y < front; y += 120.0f) {
        ctx.r.drawWorldGlow({r.center().x, y}, std::max(40.0f, r.w * 0.9f), tinted(look.light, 0.12f * a));
        ctx.lights.add({r.center().x, y}, 140.0f, light);
    }
    for (float x = r.x + 40.0f; x < r.right(); x += 120.0f) ctx.lights.add({x, r.center().y}, 120.0f, light);
}

void drawLiquidWarning(RenderContext& ctx, float left, float right, float floorY, float levelY, const LiquidLook& look, float t, float k) {
    if (right <= left) return;
    const Rect vis = ctx.r.view().visibleWorld().expanded(32.0f);
    const float x0 = std::max(left, vis.x), x1 = std::min(right, vis.right());
    if (x1 <= x0 || levelY - 40.0f > vis.bottom() || floorY + 40.0f < vis.y) return;
    k = std::clamp(k, 0.0f, 1.0f);
    const float pulse = 0.5f + 0.5f * dmath::sin(t * 6.0f);
    const Sheet sh = sheetOf(ctx, look);
    if (sh.ok()) {
        const Texture& tex = sh.tex();
        // A haze rising from the floor up to where it will reach, thicker as it comes (two veils
        // drifting apart: no tile shows).
        if (const AnimationClip* mc = sh.clip("mist")) {
            tileX(ctx, tex, sh.frame(*mc, t, 6.0f), left, right, levelY - 6.0f, floorY - levelY + 10.0f, left + 9.0f * t,
                  white(30.0f + 80.0f * k));
            tileX(ctx, tex, sh.frame(*mc, t, 6.0f, mc->frameCount() / 2), left, right, levelY + 6.0f, floorY - levelY - 2.0f,
                  left + 37.0f - 6.0f * t, white(30.0f + 80.0f * k));
        }
        // The floor giving way: cracks glowing, puddles welling up.
        if (const AnimationClip* sc = sh.clip("seep"))
            tileX(ctx, tex, sh.frame(*sc, t, 10.0f), left, right, floorY - kSeepFloor, kFrame, left, white(110.0f + 145.0f * k));
        // Bubbles popping on it, more and more of them.
        if (const AnimationClip* bc = sh.clip("bubble"); bc && bc->frameCount() >= 12) {
            const int n = static_cast<int>((right - left) / 44.0f * (0.25f + 0.85f * k));
            for (int i = 0; i < n; ++i) {
                const uint32_t ui = static_cast<uint32_t>(i);
                const float cyc = t / (0.9f + 0.6f * hash01(ui * 3u + 1u)) + hash01(ui * 7u + 2u);
                const uint32_t gen = static_cast<uint32_t>(static_cast<int64_t>(std::floor(cyc)) & 0xffff);
                const float x = left + 8.0f + hash01(ui * 11u + gen * 733u) * std::max(0.0f, right - left - 16.0f);
                if (x < vis.x || x > vis.right()) continue;
                const Rect src = sh.at(*bc, 5 + std::min(6, static_cast<int>(fract(cyc) * 7.0f)));
                ctx.r.drawWorldTexture(tex, &src, {x - 32.0f, floorY - kBubbleSurface, kFrame, kFrame}, white(255.0f));
            }
        }
        // Its future crest, shimmering where it will stand.
        if (const AnimationClip* cc = sh.clip("crest"))
            tileX(ctx, tex, sh.frame(*cc, t, 10.0f), left, right, levelY - kCrestRow, kFrame, left + look.drift * t,
                  tinted(look.crest, (0.3f + 0.5f * k) * (0.7f + 0.3f * pulse)), BlendMode::Additive);
    }
    // Its light coming up through the floor.
    for (float x = left + 30.0f + std::max(0.0f, std::floor((vis.x - left - 30.0f) / 90.0f) * 90.0f); x < x1; x += 90.0f) {
        ctx.r.drawWorldGlow({x, floorY - 4.0f}, 34.0f + 30.0f * k, tinted(look.light, (0.16f + 0.3f * k) * (0.75f + 0.25f * pulse)));
        ctx.lights.add({x, floorY - 8.0f}, 60.0f + 60.0f * k, look.light);
    }
}

}  // namespace cosmic
