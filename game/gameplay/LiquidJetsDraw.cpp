// Simulation 48: the looks of the geysers (LiquidBody.h: drawGeyser), pixel art from their sheet in the colours of
// the game's liquids (tools/assetgen/environment/liquid_geysers.py). Display only: the shapes come from LiquidJets.h, the very
// numbers the simulation reads, so what is seen is what hurts.

#include <algorithm>
#include <cmath>
#include <optional>
#include <memory>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "game/gameplay/Entity.h"
#include "game/gameplay/LiquidBody.h"
#include "game/gameplay/LiquidJets.h"

namespace cosmic {

namespace {
constexpr const char* kSheet = "animations/liquid_geysers.json";
constexpr float kFrame = 64.0f;     // a frame's picture (liquid_geysers.py: F)
// A geyser's pictures, each cut in three (liquid_geysers.py: COL_END, HEAD_*, FOOT_*).
constexpr float kColumnEnd = 8.0f;
constexpr float kHeadMid = 32.0f, kFootMid = 32.0f;  // their middles: they tile by halves too (the column: whole tiles)
constexpr float kHeadEnd = 12.0f, kHeadOut = 4.0f, kHeadTop = 8.0f, kHeadRows = 28.0f;
constexpr float kHeadBody = 6.0f;   // the column starts this far under its summit (hidden by its head)
constexpr float kFootEnd = 16.0f, kFootOut = 8.0f, kFootBase = 48.0f, kFootTop = 30.0f;
constexpr float kRush = 110.0f;     // how fast a liquid's column slides up (px/s)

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

void drawGeyser(RenderContext& ctx, std::string_view kind, Vec2 floor, float width, const GeyserState& jet, float t, float alpha,
                std::optional<float> surface) {
    if (jet.height <= 0.5f && jet.warn <= 0.0f) return;
    auto fx = ctx.res.animation(kSheet);
    if (!fx || !fx->texture) return;
    const std::string k = kind == "sand" ? std::string("sand") : kindOf(kind);
    const AnimationClip* column = fx->clip(k + "_column");
    const AnimationClip* foot = fx->clip(k + "_mouth");
    const AnimationClip* head = fx->clip(k + "_crown");
    if (!column || !foot || !head) return;
    const Texture& tex = *fx->texture;
    Renderer& r = ctx.r;
    if (!r.view().visibleWorld().intersects(geyserColumn(floor, width, std::max(jet.height, 8.0f)).expanded(48.0f))) return;
    const bool sand = k == "sand";
    // Pixel art, as the pools: whole pixels of the world, nothing stretched. Each picture in three: its left end, its
    // middle laid again and again across the column (cut at its last pixel), its right end.
    const float W = std::max(16.0f, std::round(width / 16.0f) * 16.0f);  // whole tiles: the middles end on a half
    const float x0 = std::round(floor.x - W * 0.5f), x1 = x0 + W;
    const bool pooled = surface && *surface < floor.y - 1.0f;
    const float b0 = std::round(pooled ? *surface + 2.0f : floor.y);  // the flat surface it comes out of
    const float top = std::min(b0, std::round(floor.y - jet.height));  // its summit (the simulation's: where one stands)
    const float H = b0 - top;                                         // what shows of it
    const Color tint = Color::white().withAlphaF(std::clamp(alpha, 0.0f, 1.0f));
    auto three = [&](const Rect& fr, float end, float mid, float out, float row0, float row1, float y) {
        const float h = row1 - row0;
        if (h <= 0.0f) return;
        const float xa = x0 - out, xb = x1 + out;
        const Rect l{fr.x, fr.y + row0, end, h}, rr{fr.right() - end, fr.y + row0, end, h};
        for (float x = xa + end; x < xb - end; x += mid) {
            const Rect m{fr.x + end, fr.y + row0, std::min(mid, xb - end - x), h};
            r.drawWorldTexture(tex, &m, {x, y, m.w, h}, tint);
        }
        r.drawWorldTexture(tex, &l, {xa, y, end, h}, tint);
        r.drawWorldTexture(tex, &rr, {xb - end, y, end, h}, tint);
    };
    // The column, under its head: its tile sliding up (a liquid rushing), or carried by its summit (sand).
    if (H > kHeadBody) {
        const Rect fr = liquidFrame(*fx, *column, 0);
        const float slide = sand ? -top : std::floor(t * kRush);
        for (float y = top + kHeadBody; y < b0;) {
            float v = std::fmod(y + slide, kFrame);
            if (v < 0.0f) v += kFrame;
            v = std::floor(v + 0.001f);
            const float h = std::min(kFrame - v, b0 - y);
            three(fr, kColumnEnd, kFrame - 2.0f * kColumnEnd, 0.0f, v, v + h, y);
            y += h;
        }
        if (!sand) r.drawWorldGlow({floor.x, top + H * 0.5f}, std::max(W, H * 0.5f), glowOf(k).withAlphaF((k == "lava" || k == "acid" ? 0.22f : 0.08f) * alpha));
    }
    // Its head: froth boiling over its summit (sand: its rounded top), never lower than the surface it comes out of.
    if (H >= 2.0f) {
        const Rect fr = liquidFrame(*fx, *head, frameAt(*head, t));
        three(fr, kHeadEnd, kHeadMid, kHeadOut, 0.0f, std::min(kHeadRows, H + kHeadTop + 1.0f), top - kHeadTop);
    }
    // Its foot: froth welling on the surface, out of it as the mouth warns (sand: its mound).
    {
        const float up = jet.jetting || H >= 2.0f ? 1.0f : std::clamp(jet.warn, 0.0f, 1.0f);
        const float sunk = std::round((1.0f - up) * 12.0f);
        const Rect fr = liquidFrame(*fx, *foot, frameAt(*foot, t));
        three(fr, kFootEnd, kFootMid, kFootOut, kFootTop, kFootBase + (pooled ? 2.0f : 0.0f) - sunk, b0 - (kFootBase - kFootTop) + sunk);
    }
    if (!sand)
        for (float y = b0 - 32.0f; y > top - 32.0f; y -= 96.0f) ctx.lights.add({floor.x, std::max(y, top)}, W + 70.0f, glowOf(k));
}

}  // namespace cosmic
