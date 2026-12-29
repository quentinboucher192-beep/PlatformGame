// Simulation 47: the looks of the geysers and of the pools with waves (LiquidBody.h: drawGeyser, drawSwellPool), from
// their sheet (tools/assetgen/environment/liquid_geysers.py). Display only: the shapes come from LiquidJets.h, the very
// numbers the simulation reads, so what is seen is what hurts.

#include <algorithm>
#include <cmath>
#include <string>

#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "game/gameplay/Entity.h"
#include "game/gameplay/LiquidBody.h"
#include "game/gameplay/LiquidJets.h"

namespace cosmic {

namespace {
constexpr const char* kSheet = "animations/liquid_geysers.json";
constexpr float kFrame = 64.0f;     // a frame's picture (liquid_geysers.py: F)
constexpr float kCrestRow = 32.0f;  // the foam line in the crest frames (liquid_geysers.py: CREST)
constexpr float kSlice = 4.0f;      // the width of a slice of a wavy pool (world px)

std::string kindOf(std::string_view kind) {
    return kind == "water" || kind == "lava" || kind == "icewater" ? std::string(kind) : std::string("acid");
}

int frameAt(const AnimationClip& clip, float t) {
    const int n = std::max(1, clip.frameCount());
    const float d = clip.durations.empty() ? 0.1f : std::max(0.001f, clip.durations.front());
    return static_cast<int>(std::max(0.0f, t) / d) % n;
}

Color glowOf(const std::string& kind) {
    return kind == "acid" ? Color{157, 255, 58, 255} : kind == "lava" ? Color{255, 120, 40, 255}
                          : kind == "icewater"                       ? Color{150, 210, 255, 255}
                                                                     : Color{70, 170, 230, 255};
}
}  // namespace

void drawSwellPool(RenderContext& ctx, const Rect& box, std::string_view kind, const Texture& tex, const LiquidSwell& swell,
                   float clock, float t, bool editor) {
    Renderer& r = ctx.r;
    const Rect vis = r.view().visibleWorld().expanded(32.0f);
    const Rect reach{box.x, box.y - swell.amp, box.w, box.h + swell.amp};
    if (!vis.intersects(reach)) return;
    const std::string k = kindOf(kind);
    const int frame = static_cast<int>(t * 8.0f) % 8;
    auto fx = ctx.res.animation(kSheet);
    const AnimationClip* crest = fx && fx->texture ? fx->clip(k + "_crest") : nullptr;
    const Rect crestSrc = crest ? liquidFrame(*fx, *crest, frameAt(*crest, t)) : Rect{};
    const float x0 = box.x + std::max(0.0f, std::floor((vis.x - box.x) / kSlice) * kSlice);
    const float x1 = std::min(box.right(), vis.right());
    const float endY = std::min(box.bottom(), vis.bottom() + 16.0f);
    for (float x = x0; x < x1 - 0.01f; x += kSlice) {
        const float sw = std::min(kSlice, box.right() - x);
        const float rel = x - box.x;
        const float lift = swell.lift(rel + sw * 0.5f, clock);
        const float s = box.y - lift;  // its surface over this slice (the one that hurts, 5 px under it)
        const float u = std::fmod(rel, 16.0f);
        const int col = static_cast<int>(rel / 16.0f);
        // Its body: the pool's tiles anchored to the pool (not to the surface), cut at the surface.
        for (float y = s + 12.0f; y < endY - 0.01f;) {
            const float ty = box.y + std::floor((y - box.y) / 16.0f) * 16.0f;
            const float v = y - ty;
            const float h = std::min({16.0f - v, endY - y, box.bottom() - y});
            if (h <= 0.01f) break;
            const Rect src{static_cast<float>((frame + col) % 8) * 16.0f + u, 16.0f + v, sw, h};
            r.drawWorldTexture(tex, &src, {x, y, sw, h});
            y += h;
        }
        // Its surface: the pool's top row over it.
        const float th = std::min(16.0f, box.bottom() - s + 2.0f);
        const Rect top{static_cast<float>(frame) * 16.0f + u, 0.0f, sw, th};
        r.drawWorldTexture(tex, &top, {x, s - 2.0f, sw, th});
        // The foam of its crests: brightest at the top of a wave.
        if (crest && swell.amp > 0.0f) {
            const float k01 = std::clamp((lift / swell.amp - 0.35f) / 0.65f, 0.0f, 1.0f);
            if (k01 > 0.0f) {
                const float cu = std::fmod(rel, kFrame);
                const Rect src{crestSrc.x + cu, crestSrc.y + kCrestRow - 10.0f, std::min(sw, kFrame - cu), 18.0f};
                r.drawWorldTexture(*fx->texture, &src, {x, s - 10.0f, src.w, 18.0f}, Color{255, 255, 255, static_cast<uint8_t>(230.0f * k01)},
                                   BlendMode::Additive);
            }
        }
    }
    const Color glow = glowOf(k);
    for (float x = std::floor(x0 / 96.0f) * 96.0f + 40.0f; x < x1 + 96.0f; x += 96.0f)
        if (x > box.x && x < box.right()) ctx.lights.add({x, box.y - swell.lift(x - box.x, clock)}, 110.0f, glow);
    if (editor) {
        // The editor: its highest crest (the banks must rise above it) and its deepest trough.
        r.drawWorldLine({box.x, box.y - swell.amp}, {box.right(), box.y - swell.amp}, Color{255, 220, 120, 200}, 1.0f);
        r.drawWorldLine({box.x, box.y + swell.amp}, {box.right(), box.y + swell.amp}, Color{255, 220, 120, 110}, 1.0f);
    }
}

void drawGeyser(RenderContext& ctx, std::string_view kind, Vec2 mouth, float width, const GeyserState& state, float t, float alpha) {
    if (state.height <= 0.5f && state.warn <= 0.0f) return;
    auto fx = ctx.res.animation(kSheet);
    if (!fx || !fx->texture) return;
    const std::string k = kindOf(kind);
    const AnimationClip* column = fx->clip(k + "_column");
    const AnimationClip* mouthClip = fx->clip(k + "_mouth");
    const AnimationClip* crown = fx->clip(k + "_crown");
    if (!column || !mouthClip || !crown) return;
    const Texture& tex = *fx->texture;
    Renderer& r = ctx.r;
    const Rect full = geyserColumn(mouth, width, std::max(state.height, 8.0f));
    if (!r.view().visibleWorld().intersects(full.expanded(width + 24.0f))) return;
    const Color glow = glowOf(k);
    const auto a8 = [&](float a) { return static_cast<uint8_t>(std::clamp(a * alpha, 0.0f, 1.0f) * 255.0f); };

    // The column: its frames laid from the top down to the mouth, flowing up (a whole frame each 0.4 s).
    if (state.height > 0.5f) {
        const Rect c = geyserColumn(mouth, width, state.height);
        const Rect src0 = liquidFrame(*fx, *column, frameAt(*column, t));
        const float scroll = std::fmod(t * 160.0f, kFrame);
        // From the mouth up, sliding upwards as time goes, each frame cut to the column.
        for (float bottom = mouth.y + kFrame - scroll; bottom > c.y + 0.01f; bottom -= kFrame) {
            const float top = bottom - kFrame;
            const float y0 = std::max(top, c.y), y1 = std::min(bottom, mouth.y);
            if (y1 - y0 <= 0.01f) continue;
            const Rect src{src0.x, src0.y + (y0 - top), src0.w, y1 - y0};
            r.drawWorldTexture(tex, &src, {c.x, y0, c.w, y1 - y0}, Color{255, 255, 255, a8(1.0f)});
        }
        // Its spray at the top (wider than it), and its light.
        const float cw = width * 1.6f + 16.0f, ch = std::clamp(width * 0.9f, 24.0f, 72.0f);
        const Rect cs = liquidFrame(*fx, *crown, frameAt(*crown, t));
        r.drawWorldTexture(tex, &cs, {mouth.x - cw * 0.5f, c.y - ch * 0.55f, cw, ch}, Color{255, 255, 255, a8(1.0f)});
        if (k == "lava" || k == "acid") r.drawWorldGlow({mouth.x, c.y + c.h * 0.5f}, std::max(width, c.h * 0.5f), glow.withAlphaF(0.25f * alpha));
        for (float y = mouth.y - 32.0f; y > c.y - 32.0f; y -= 96.0f) ctx.lights.add({mouth.x, std::max(y, c.y)}, width + 70.0f, glow);
    }
    // The mouth: bubbling as it warns (stronger as the jet nears), foaming while it pours.
    {
        const float k01 = state.jetting ? 1.0f : 0.35f + 0.65f * state.warn;
        const float mw = width * 1.5f + 16.0f, mh = std::clamp(width * 0.6f, 18.0f, 40.0f);
        const Rect ms = liquidFrame(*fx, *mouthClip, frameAt(*mouthClip, t * (state.jetting ? 1.5f : 0.6f + state.warn)));
        r.drawWorldTexture(tex, &ms, {mouth.x - mw * 0.5f, mouth.y - mh * 0.8f, mw, mh}, Color{255, 255, 255, a8(k01)});
        if (!state.jetting) ctx.lights.add({mouth.x, mouth.y - 6.0f}, width * (0.6f + state.warn) + 30.0f, glow.withAlphaF(k01));
    }
}

}  // namespace cosmic
