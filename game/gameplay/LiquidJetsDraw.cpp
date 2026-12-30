// Simulation 48: the looks of the geysers and of the pools with waves (LiquidBody.h: drawGeyser, drawSwellPool), from
// their sheet (tools/assetgen/environment/liquid_geysers.py). Display only: the shapes come from LiquidJets.h, the very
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
constexpr float kCrestRow = 32.0f;  // the foam line in the crest frames (liquid_geysers.py: CREST)
constexpr float kSlice = 4.0f;      // the width of a slice of a wavy pool (world px)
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
/// The part of a convex polygon inside `r` (Sutherland–Hodgman, one side after the other).
std::vector<Vec2> clipToRect(const std::vector<Vec2>& in, const Rect& r) {
    std::vector<Vec2> a = in, b;
    auto pass = [&](auto inside, auto cross) {
        b.clear();
        for (size_t i = 0; i < a.size(); ++i) {
            const Vec2 cur = a[i], prev = a[(i + a.size() - 1) % a.size()];
            const bool ci = inside(cur), pi = inside(prev);
            if (ci) {
                if (!pi) b.push_back(cross(prev, cur));
                b.push_back(cur);
            } else if (pi) {
                b.push_back(cross(prev, cur));
            }
        }
        std::swap(a, b);
    };
    auto atX = [](Vec2 p, Vec2 q, float x) { const float k = (x - p.x) / (q.x - p.x); return Vec2{x, p.y + (q.y - p.y) * k}; };
    auto atY = [](Vec2 p, Vec2 q, float y) { const float k = (y - p.y) / (q.y - p.y); return Vec2{p.x + (q.x - p.x) * k, y}; };
    pass([&](Vec2 p) { return p.x >= r.x; }, [&](Vec2 p, Vec2 q) { return atX(p, q, r.x); });
    if (!a.empty()) pass([&](Vec2 p) { return p.x <= r.right(); }, [&](Vec2 p, Vec2 q) { return atX(p, q, r.right()); });
    if (!a.empty()) pass([&](Vec2 p) { return p.y >= r.y; }, [&](Vec2 p, Vec2 q) { return atY(p, q, r.y); });
    if (!a.empty()) pass([&](Vec2 p) { return p.y <= r.bottom(); }, [&](Vec2 p, Vec2 q) { return atY(p, q, r.bottom()); });
    return a;
}

SDL_FColor fcolor(Color c, float alpha) {
    return {c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, std::clamp(c.a / 255.0f * alpha, 0.0f, 1.0f)};
}

/// Triangles in screen space with texture coordinates in a sheet (world points, texel points).
struct Mesh {
    std::vector<SDL_Vertex> v;
    std::vector<int> idx;
    const WorldView& view;
    float iw, ih;
    Mesh(const WorldView& wv, const Texture& tex) : view(wv), iw(1.0f / std::max(1, tex.width())), ih(1.0f / std::max(1, tex.height())) {}
    int add(Vec2 p, Vec2 uv, SDL_FColor c) {
        const Vec2 s = view.toScreen(p);
        v.push_back({{s.x, s.y}, c, {uv.x * iw, uv.y * ih}});
        return static_cast<int>(v.size()) - 1;
    }
    /// A quad a b c d (clockwise: top left, top right, bottom right, bottom left).
    void quad(int a, int b, int c, int d) { idx.insert(idx.end(), {a, b, c, a, c, d}); }
    void fan(int first, int n) {
        for (int i = 1; i + 1 < n; ++i) idx.insert(idx.end(), {first, first + i, first + i + 1});
    }
};
}  // namespace

void drawSwellPool(RenderContext& ctx, const Rect& box, std::string_view kind, const Texture& tex, const LiquidSwell& swell,
                   float clock, float t) {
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
    const SDL_FColor white = fcolor(Color::white(), 1.0f);
    // One continuous surface: its points every kSlice px (never across a 16 px column of the pool's tiles), the body
    // under it cut along the very curve (no steps), its skin and its crests' foam laid along it.
    Mesh body(r.view(), tex), skin(r.view(), tex);
    std::unique_ptr<Mesh> foam = crest ? std::make_unique<Mesh>(r.view(), *fx->texture) : nullptr;
    auto surf = [&](float x) { return box.y - swell.lift(x - box.x, clock); };
    for (float xa = x0; xa < x1 - 0.01f; xa += kSlice) {
        const float xb = std::min(xa + kSlice, box.right());
        const float rel = xa - box.x;
        const int col = static_cast<int>(rel / 16.0f);
        const float ua = std::fmod(rel, 16.0f), ub = ua + (xb - xa);
        const float sa = surf(xa), sb = surf(xb);
        // The body: the pool's tiles anchored to the pool, each row's cell cut by the line under the skin.
        const std::vector<Vec2> poly{{xa, sa + 10.0f}, {xb, sb + 10.0f}, {xb, endY}, {xa, endY}};
        const float fu = static_cast<float>((frame + col) % 8) * 16.0f;
        float ry0 = box.y + std::floor((std::min(sa, sb) + 10.0f - box.y) / 16.0f) * 16.0f;
        if (vis.y > ry0) ry0 += std::floor((vis.y - ry0) / 16.0f) * 16.0f;  // 2.242: a deep pool, from the first row in view
        for (float ry = ry0; ry < endY - 0.01f; ry += 16.0f) {
            const std::vector<Vec2> part = clipToRect(poly, {xa, ry, xb - xa, 16.0f});
            if (part.size() < 3) continue;
            const int first = static_cast<int>(body.v.size());
            for (const Vec2& p : part) body.add(p, {fu + (p.x - xa) + ua, 16.0f + (p.y - ry)}, white);
            body.fan(first, static_cast<int>(part.size()));
        }
        // The skin: the pool's top row, bent along the surface.
        const float fs = static_cast<float>(frame) * 16.0f;
        const float ba = std::min(sa + 14.0f, box.bottom()), bb = std::min(sb + 14.0f, box.bottom());
        skin.quad(skin.add({xa, sa - 2.0f}, {fs + ua, 0.0f}, white), skin.add({xb, sb - 2.0f}, {fs + ub, 0.0f}, white),
                  skin.add({xb, bb}, {fs + ub, bb - sb + 2.0f}, white), skin.add({xa, ba}, {fs + ua, ba - sa + 2.0f}, white));
        // The foam of its crests: brightest at the top of a wave (each end its own brightness: no seams).
        if (foam && swell.amp > 0.0f) {
            auto bright = [&](float s) { return std::clamp(((box.y - s) / swell.amp - 0.35f) / 0.65f, 0.0f, 1.0f); };
            const float ka = bright(sa), kb = bright(sb);
            if (ka > 0.0f || kb > 0.0f) {
                const float cu = std::fmod(rel, kFrame), cv = crestSrc.y + kCrestRow;
                const SDL_FColor ca = fcolor(Color::white(), 0.9f * ka), cb = fcolor(Color::white(), 0.9f * kb);
                const float u0 = crestSrc.x + cu, u1 = u0 + (xb - xa);
                foam->quad(foam->add({xa, sa - 10.0f}, {u0, cv - 10.0f}, ca), foam->add({xb, sb - 10.0f}, {u1, cv - 10.0f}, cb),
                           foam->add({xb, sb + 8.0f}, {u1, cv + 8.0f}, cb), foam->add({xa, sa + 8.0f}, {u0, cv + 8.0f}, ca));
            }
        }
    }
    r.drawGeometry(&tex, body.v, body.idx, BlendMode::Alpha);
    r.drawGeometry(&tex, skin.v, skin.idx, BlendMode::Alpha);
    if (foam && !foam->v.empty()) r.drawGeometry(fx->texture.get(), foam->v, foam->idx, BlendMode::Additive);
    const Color glow = glowOf(k);
    for (float x = std::floor(x0 / 96.0f) * 96.0f + 40.0f; x < x1 + 96.0f; x += 96.0f)
        if (x > box.x && x < box.right()) ctx.lights.add({x, surf(x)}, 110.0f, glow);
    if (ctx.editor) {
        // The editor: its highest crest (the banks must rise above it) and its deepest trough.
        r.drawWorldLine({box.x, box.y - swell.amp}, {box.right(), box.y - swell.amp}, Color{255, 220, 120, 200}, 1.0f);
        r.drawWorldLine({box.x, box.y + swell.amp}, {box.right(), box.y + swell.amp}, Color{255, 220, 120, 110}, 1.0f);
    }
}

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
