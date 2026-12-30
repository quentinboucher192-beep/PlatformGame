// Simulation 48: the looks of the geysers and of the pools with waves (LiquidBody.h: drawGeyser, drawSwellPool), from
// their sheet (tools/assetgen/environment/liquid_geysers.py). Display only: the shapes come from LiquidJets.h, the very
// numbers the simulation reads, so what is seen is what hurts.

#include <algorithm>
#include <cmath>
#include <functional>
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
                const std::function<float(float)>& surface) {
    if (jet.height <= 0.5f && jet.warn <= 0.0f) return;
    auto fx = ctx.res.animation(kSheet);
    if (!fx || !fx->texture) return;
    const std::string k = kind == "sand" ? std::string("sand") : kindOf(kind);
    const AnimationClip* column = fx->clip(k + "_column");
    const AnimationClip* mouthClip = fx->clip(k + "_mouth");
    const AnimationClip* crown = fx->clip(k + "_crown");
    if (!column || !mouthClip || !crown) return;
    const Texture& tex = *fx->texture;
    Renderer& r = ctx.r;
    const Rect full = geyserColumn(floor, width, std::max(jet.height, 8.0f));
    if (!r.view().visibleWorld().intersects(full.expanded(width * 1.5f + 48.0f))) return;
    const Color glow = glowOf(k == "sand" ? std::string("lava") : k);
    const bool hot = k == "lava" || k == "acid";
    const bool sand = k == "sand";
    // What lies under its foot, at each x: a pool's moving surface (whatever its slope there), else the ground's top.
    const bool pooled = static_cast<bool>(surface) && surface(floor.x) < floor.y - 1.0f;
    auto baseAt = [&](float x) { return pooled ? std::min(floor.y, surface(x) + 2.0f) : floor.y; };
    const float b0 = baseAt(floor.x);
    const float top = floor.y - jet.height;     // its summit (the simulation's: where one stands)
    const float H = std::max(0.0f, b0 - top);  // what shows of it, from its foot up
    const float hw0 = width * 0.5f;

    // The mouth (bubbling as it warns, stronger as the jet nears), fading as the column grows over it.
    {
        const float grow = 1.0f - std::clamp(H / 24.0f, 0.0f, 1.0f);
        const float k01 = (jet.jetting ? 1.0f : 0.35f + 0.65f * jet.warn) * grow;
        if (k01 > 0.01f) {
            const float mw = width * 1.9f + 24.0f, mh = std::clamp(width * 0.8f, 24.0f, 56.0f);
            const Rect ms = liquidFrame(*fx, *mouthClip, frameAt(*mouthClip, t * (jet.jetting ? 1.5f : 0.6f + jet.warn)));
            const Rect md{floor.x - mw * 0.5f, b0 - mh * (pooled ? 0.95f : 0.85f), mw, mh};
            const float cut = std::min(1.0f, (b0 + 1.0f - md.y) / mh);  // never over the ground or the pool under it
            const SDL_FColor mc = fcolor(Color::white(), k01 * alpha), mb = fcolor(Color::white(), pooled ? 0.0f : k01 * alpha);
            const float dy = md.y + mh * cut, sy = ms.y + ms.h * cut;
            Mesh m(r.view(), tex);
            m.quad(m.add(md.pos(), ms.pos(), mc), m.add({md.right(), md.y}, {ms.right(), ms.y}, mc), m.add({md.right(), dy}, {ms.right(), sy}, mb),
                   m.add({md.x, dy}, {ms.x, sy}, mb));
            r.drawGeometry(&tex, m.v, m.idx, BlendMode::Alpha);
            if (!jet.jetting) ctx.lights.add({floor.x, b0 - 6.0f}, width * (0.6f + jet.warn) + 30.0f, glow.withAlphaF(k01));
        }
    }
    if (H <= 0.5f) return;

    // The column: one sheet of liquid (or sand) from its foot to its top, a grid of it (rows up, slices across) so
    // that its foot can lie on whatever is under it. Its foot spreads wide (a skirt, twice its width at the very bottom)
    // and melts into what it rises from: its lowest row follows that surface point by point (any slope), transparent,
    // the slope forgotten as it rises. Its sides waver; its frames slide up (a whole frame each 0.4 s).
    const Rect src0 = liquidFrame(*fx, *column, frameAt(*column, t));
    const float scroll = std::fmod(t * (sand ? 110.0f : 160.0f), kFrame);
    const float skirt = std::max(10.0f, width * 0.6f);  // how high its foot spreads
    const float domeH = std::clamp(hw0 * 0.7f, 3.0f, std::max(3.0f, H * 0.4f));
    const float hEnd = std::max(0.0f, H - domeH);  // where its straight part gives way to its rounded top
    auto halfAt = [&](float h, int side) {
        const float spread = 1.0f + 1.15f * std::exp(-h / (skirt * 0.55f));
        const float up = std::clamp(h / std::max(1.0f, H), 0.0f, 1.0f);
        const float settle = std::clamp((H - h) / 24.0f, 0.0f, 1.0f) * std::clamp((h - 6.0f) / 18.0f, 0.0f, 1.0f);
        const float y = b0 - h;
        const float wob = 1.6f * std::sin(y * 0.09f + t * 9.0f + side * 2.1f) + 1.0f * std::sin(y * 0.23f - t * 13.0f + side);
        return hw0 * spread * (1.0f + 0.08f * up) + wob * std::min(1.0f, width / 24.0f) * settle * (sand ? 0.5f : 1.0f);
    };
    constexpr int kAcross = 8;
    auto pointAt = [&](float h, float u) {  // u -1 (left side) .. 1 (right side)
        const float x = floor.x + u * halfAt(h, u < 0.0f ? 0 : 1);
        const float forget = std::clamp(h / (skirt * 1.2f), 0.0f, 1.0f);  // the slope under it, forgotten as it rises
        const float under = baseAt(x) + (b0 - baseAt(x)) * forget * forget * (3.0f - 2.0f * forget);
        return Vec2{x, under - h};
    };
    auto alphaAt = [&](float h, float u) {  // transparent at its foot, its spread edges the most
        const float foot = std::clamp(h / (pooled ? 12.0f : 5.0f), 0.0f, 1.0f);
        const float edge = 1.0f - std::abs(u) * std::abs(u) * std::exp(-h / (skirt * 0.6f)) * (pooled ? 0.9f : 0.5f);
        return fcolor(Color::white(), alpha * foot * std::clamp(edge, 0.0f, 1.0f));
    };
    std::vector<float> hs;  // its rows, from its foot up, cut where a frame of the sheet ends
    for (float h = 0.0f; h < hEnd - 0.01f;) {
        hs.push_back(h);
        const float toFrame = kFrame - std::fmod(h + scroll, kFrame);
        h += std::min({h < skirt ? 3.0f : 6.0f, toFrame < 0.01f ? kFrame : toFrame, hEnd - h});
    }
    hs.push_back(hEnd);
    Mesh strip(r.view(), tex);
    for (size_t i = 0; i + 1 < hs.size(); ++i) {
        const float ha = hs[i], hb = hs[i + 1];
        float va = kFrame - std::fmod(ha + scroll, kFrame);
        if (va < 0.01f) va = kFrame;
        const float vb = va - (hb - ha);
        for (int j = 0; j < kAcross; ++j) {
            const float u0 = -1.0f + 2.0f * j / kAcross, u1 = -1.0f + 2.0f * (j + 1) / kAcross;
            const float s0 = src0.x + src0.w * (u0 + 1.0f) * 0.5f, s1 = src0.x + src0.w * (u1 + 1.0f) * 0.5f;
            strip.quad(strip.add(pointAt(hb, u0), {s0, src0.y + vb}, alphaAt(hb, u0)), strip.add(pointAt(hb, u1), {s1, src0.y + vb}, alphaAt(hb, u1)),
                       strip.add(pointAt(ha, u1), {s1, src0.y + va}, alphaAt(ha, u1)), strip.add(pointAt(ha, u0), {s0, src0.y + va}, alphaAt(ha, u0)));
        }
    }
    {  // its rounded top: a fan of the same sheet from the middle of the dome's base up to its summit
        float vBase = kFrame - std::fmod(hEnd + scroll, kFrame);
        if (vBase < 0.01f) vBase = kFrame;
        const float vTop = std::max(0.0f, vBase - domeH);
        const Vec2 base = pointAt(hEnd, 0.0f);
        const float hl = halfAt(hEnd, 0), hr = halfAt(hEnd, 1);
        const SDL_FColor cb = alphaAt(std::max(hEnd, 12.0f), 0.0f);
        const int centre = strip.add(base, {src0.x + src0.w * 0.5f, src0.y + vBase}, cb);
        constexpr int kSteps = 14;
        int prev = -1;
        for (int i = 0; i <= kSteps; ++i) {
            const float a = 3.14159265f * static_cast<float>(i) / kSteps;
            const float cx = -std::cos(a), sy = std::sin(a);
            const Vec2 p{floor.x + cx * (cx < 0.0f ? hl : hr), base.y - sy * (base.y - top)};
            const int id = strip.add(p, {src0.x + src0.w * (0.5f + 0.5f * cx), src0.y + vBase - (vBase - vTop) * sy}, cb);
            if (prev >= 0) strip.idx.insert(strip.idx.end(), {centre, prev, id});
            prev = id;
        }
    }
    r.drawGeometry(&tex, strip.v, strip.idx, BlendMode::Alpha);
    if (hot) {  // lava and acid shine from within: the same sheet again, lighter
        for (SDL_Vertex& v : strip.v) v.color.a *= 0.3f;
        r.drawGeometry(&tex, strip.v, strip.idx, BlendMode::Additive);
        r.drawWorldGlow({floor.x, top + H * 0.5f}, std::max(width, H * 0.5f), glow.withAlphaF(0.25f * alpha));
    }
    // Its head: froth boiling over its top (a liquid), or the rounded crest of a sand pillar with grains sliding off
    // (its frame's summit on row 18, its body 48 px wide: as wide as the column there, a little more), smoothly
    // filtered like it, never blown up past 1.75 ×.
    const float hTop = halfAt(hEnd, 0) + halfAt(hEnd, 1);
    const float sc = std::clamp(hTop * 1.15f / 48.0f, 0.5f, 1.75f);
    const float cw = kFrame * sc;
    const Rect cs = liquidFrame(*fx, *crown, frameAt(*crown, t));
    const Rect cd{floor.x - cw * 0.5f, top - 18.0f * sc, cw, cw};
    const SDL_FColor head = fcolor(Color::white(), alpha * std::clamp(H / 16.0f, 0.0f, 1.0f));
    Mesh cap(r.view(), tex);
    cap.quad(cap.add(cd.pos(), cs.pos(), head), cap.add({cd.right(), cd.y}, {cs.right(), cs.y}, head),
             cap.add({cd.right(), cd.bottom()}, {cs.right(), cs.bottom()}, head), cap.add({cd.x, cd.bottom()}, {cs.x, cs.bottom()}, head));
    r.drawGeometry(&tex, cap.v, cap.idx, BlendMode::Alpha);
    if (hot) {
        for (SDL_Vertex& v : cap.v) v.color.a *= 0.35f;
        r.drawGeometry(&tex, cap.v, cap.idx, BlendMode::Additive);
    }
    if (!sand)
        for (float y = b0 - 32.0f; y > top - 32.0f; y -= 96.0f) ctx.lights.add({floor.x, std::max(y, top)}, width + 70.0f, glow);
}

}  // namespace cosmic
