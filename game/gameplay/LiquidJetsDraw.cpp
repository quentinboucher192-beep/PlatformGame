// Simulation 48: the looks of the geysers and of the pools with waves (LiquidBody.h: drawGeyser, drawSwellPool), from
// their sheet (tools/assetgen/environment/liquid_geysers.py). Display only: the shapes come from LiquidJets.h, the very
// numbers the simulation reads, so what is seen is what hurts.

#include <algorithm>
#include <cmath>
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
                std::optional<float> surface) {
    if (jet.height <= 0.5f && jet.warn <= 0.0f) return;
    // In a pool: what is seen starts at its surface (the jet under it is in the liquid, hidden by it), its foot just
    // under the surface so that the churning mound sinks into the pool.
    const bool pooled = surface && *surface < floor.y - 1.0f;
    const Vec2 mouth = pooled ? Vec2{floor.x, *surface + 3.0f} : floor;
    GeyserState state = jet;
    state.height = std::max(0.0f, jet.height - (floor.y - mouth.y));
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
    if (!r.view().visibleWorld().intersects(full.expanded(width + 48.0f))) return;
    const Color glow = glowOf(k);
    const bool hot = k == "lava" || k == "acid";

    // The mouth (the column rises out of it): bubbling as it warns (stronger as the jet nears), a ring of splash while
    // it pours. On the ground under the column; in a pool over its foot (the liquid churning around the jet).
    auto drawMouth = [&] {
        const float k01 = state.jetting ? 1.0f : 0.35f + 0.65f * state.warn;
        const float mw = width * 1.9f + 24.0f, mh = std::clamp(width * 0.8f, 24.0f, 56.0f);
        const Rect ms = liquidFrame(*fx, *mouthClip, frameAt(*mouthClip, t * (state.jetting ? 1.5f : 0.6f + state.warn)));
        // On the ground its foot a little under the floor's top. In a pool only its top shows over the surface, fading
        // into the liquid along it: the jet comes out of the pool, not out of a box laid on it.
        const Rect md{mouth.x - mw * 0.5f, mouth.y - mh * (pooled ? 0.95f : 0.85f), mw, mh};
        const float cut = pooled ? std::min(1.0f, (mouth.y + 2.0f - md.y) / mh) : 1.0f;
        const SDL_FColor mc = fcolor(Color::white(), k01 * alpha);
        const SDL_FColor mb = fcolor(Color::white(), k01 * alpha * (pooled ? 0.0f : 1.0f));
        const float dy = md.y + mh * cut, sy = ms.y + ms.h * cut;
        Mesh m(r.view(), tex);
        m.quad(m.add(md.pos(), ms.pos(), mc), m.add({md.right(), md.y}, {ms.right(), ms.y}, mc),
               m.add({md.right(), dy}, {ms.right(), sy}, mb), m.add({md.x, dy}, {ms.x, sy}, mb));
        r.drawGeometry(&tex, m.v, m.idx, BlendMode::Alpha);
        if (!state.jetting) ctx.lights.add({mouth.x, mouth.y - 6.0f}, width * (0.6f + state.warn) + 30.0f, glow.withAlphaF(k01));
    };
    if (!pooled || state.height <= 0.5f) drawMouth();
    if (state.height <= 0.5f) return;
    // The column: a strip from the mouth up, its sides wavering (thin ripples running up), a little wider as it rises,
    // its frames sliding up (a whole frame each 0.4 s), cut where one frame of the sheet ends and the next begins.
    const Rect c = geyserColumn(mouth, width, state.height);
    const Rect src0 = liquidFrame(*fx, *column, frameAt(*column, t));
    const float scroll = std::fmod(t * 160.0f, kFrame);
    auto halfAt = [&](float y, int side) {
        const float up = std::clamp((mouth.y - y) / std::max(1.0f, state.height), 0.0f, 1.0f);
        const float wob = 1.6f * std::sin(y * 0.09f + t * 9.0f + side * 2.1f) + 1.0f * std::sin(y * 0.23f - t * 13.0f + side);
        // ...and flaring out under its top (into the froth one lands on: one shape, not a cap on a pipe)
        const float near = std::clamp(1.0f - (y - c.y) / std::min(28.0f, state.height * 0.5f + 1.0f), 0.0f, 1.0f);
        float flare = 0.2f * near * near * (3.0f - 2.0f * near);
        if (pooled) {  // its foot spreading into the pool's surface
            const float foot = std::clamp(1.0f - (mouth.y - y) / 18.0f, 0.0f, 1.0f);
            flare += 0.6f * foot * foot;
        }
        return width * 0.5f * (1.0f + 0.12f * up + flare) + wob * std::min(1.0f, width / 24.0f) * (1.0f - near);
    };
    Mesh strip(r.view(), tex);
    const SDL_FColor col = fcolor(Color::white(), alpha);
    auto colAt = [&](float y) {  // in a pool its foot fades into the liquid (no edge along the surface)
        return pooled ? fcolor(Color::white(), alpha * std::clamp((mouth.y - y) / 10.0f, 0.0f, 1.0f)) : col;
    };
    std::vector<float> ys;  // the cuts, from the mouth up
    // Its top: the column itself rounding off (a dome of its own liquid, its summit at c.y, where one stands).
    const float hw0 = width * 0.5f * 1.3f;
    const float domeH = std::clamp(hw0 * 0.6f, 3.0f, std::max(3.0f, state.height * 0.5f));
    const float end = std::min(mouth.y, c.y + domeH);  // where the straight column gives way to its dome
    for (float y = mouth.y; y > end + 0.01f; y -= 6.0f) ys.push_back(y);
    ys.push_back(end);
    for (size_t i = 0; i + 1 < ys.size(); ++i) {
        // Heights above the mouth: da (this cut) to db (the next one up), split where a frame of the sheet ends (the
        // frames slide up by `scroll`: at height d, a point is (d + scroll) mod 64 above its frame's bottom).
        float da = mouth.y - ys[i];
        const float db = mouth.y - ys[i + 1];
        while (db - da > 0.01f) {
            float v = kFrame - std::fmod(da + scroll, kFrame);  // the texels left above it in its frame (v = 0: its top)
            if (v < 0.01f) v = kFrame;
            const float dc = std::min(db, da + v);
            const float va = v, vb = v - (dc - da);
            const float ya = mouth.y - da, yc = mouth.y - dc;
            const float la = halfAt(ya, 0), ra = halfAt(ya, 1), lb = halfAt(yc, 0), rb = halfAt(yc, 1);
            const SDL_FColor ca = colAt(ya), cc = colAt(yc);
            strip.quad(strip.add({mouth.x - lb, yc}, {src0.x, src0.y + vb}, cc), strip.add({mouth.x + rb, yc}, {src0.right(), src0.y + vb}, cc),
                       strip.add({mouth.x + ra, ya}, {src0.right(), src0.y + va}, ca), strip.add({mouth.x - la, ya}, {src0.x, src0.y + va}, ca));
            da = dc;
        }
    }
    std::vector<Vec2> arc;  // the dome's outline, from its left foot to its right
    {  // the dome: a fan of the same sheet from the middle of its base, a half ellipse up to the summit
        const float de = mouth.y - end;
        float vBase = kFrame - std::fmod(de + scroll, kFrame);
        if (vBase < 0.01f) vBase = kFrame;
        const float vTop = std::max(0.0f, vBase - domeH);
        const float hl = halfAt(end, 0), hr = halfAt(end, 1);
        const SDL_FColor cb = colAt(end);
        const int centre = strip.add({mouth.x, end}, {src0.x + src0.w * 0.5f, src0.y + vBase}, cb);
        constexpr int kSteps = 14;
        int prev = -1;
        arc.clear();
        for (int i = 0; i <= kSteps; ++i) {
            const float a = 3.14159265f * static_cast<float>(i) / kSteps;  // 0: its left foot, π: its right
            const float cx = -std::cos(a), sy = std::sin(a);
            const float hx = cx < 0.0f ? hl : hr;
            const Vec2 p{mouth.x + cx * hx, end - sy * (end - c.y) * (1.0f + 0.04f * std::sin(t * 7.0f + cx * 3.0f))};
            const int id = strip.add(p, {src0.x + src0.w * (0.5f + 0.5f * cx), src0.y + vBase - (vBase - vTop) * sy}, cb);
            arc.push_back(p);
            if (prev >= 0) strip.idx.insert(strip.idx.end(), {centre, prev, id});
            prev = id;
        }
    }
    r.drawGeometry(&tex, strip.v, strip.idx, BlendMode::Alpha);
    if (hot) {  // lava and acid shine from within: the same strip again, lighter
        for (SDL_Vertex& v : strip.v) v.color.a *= 0.3f;
        r.drawGeometry(&tex, strip.v, strip.idx, BlendMode::Additive);
        r.drawWorldGlow({mouth.x, c.y + c.h * 0.5f}, std::max(width, c.h * 0.5f), glow.withAlphaF(0.25f * alpha));
    }
    // The foam along the dome (the surface one lands on reads at a glance, as the crest of a wave does): the crest's
    // bright line laid along its outline, strongest at its summit.
    if (const AnimationClip* crestClip = fx->clip(k + "_crest"); crestClip && arc.size() > 2) {
        const Rect fs = liquidFrame(*fx, *crestClip, frameAt(*crestClip, t));
        Mesh foam(r.view(), tex);
        const Vec2 mid{mouth.x, end};
        float u = 0.0f;
        for (size_t i = 0; i + 1 < arc.size(); ++i) {
            const Vec2 a0 = arc[i], a1 = arc[i + 1];
            auto out = [&](Vec2 p) {
                const Vec2 d{p.x - mid.x, p.y - mid.y};
                const float l = std::max(0.001f, std::sqrt(d.x * d.x + d.y * d.y));
                return Vec2{d.x / l, d.y / l};
            };
            const float seg = std::hypot(a1.x - a0.x, a1.y - a0.y);
            const float k0 = std::sin(3.14159265f * i / (arc.size() - 1)), k1 = std::sin(3.14159265f * (i + 1) / (arc.size() - 1));
            const SDL_FColor c0 = fcolor(Color::white(), alpha * 0.85f * k0), c1 = fcolor(Color::white(), alpha * 0.85f * k1);
            const Vec2 n0 = out(a0), n1 = out(a1);
            const float ua = fs.x + std::fmod(u, kFrame - 8.0f), ub = ua + std::min(seg, 8.0f);
            const float v0 = fs.y + kCrestRow - 6.0f, v1 = fs.y + kCrestRow + 6.0f;
            foam.quad(foam.add({a0.x + n0.x * 5.0f, a0.y + n0.y * 5.0f}, {ua, v0}, c0), foam.add({a1.x + n1.x * 5.0f, a1.y + n1.y * 5.0f}, {ub, v0}, c1),
                      foam.add({a1.x - n1.x * 5.0f, a1.y - n1.y * 5.0f}, {ub, v1}, c1), foam.add({a0.x - n0.x * 5.0f, a0.y - n0.y * 5.0f}, {ua, v1}, c0));
            u += seg;
        }
        r.drawGeometry(&tex, foam.v, foam.idx, BlendMode::Additive);
    }
    // What spills from its top: two thin sheets falling on either side, drops (its frame's summit on row 20, the
    // sheets leaving at 9 px either side of its middle: laid on the dome's shoulders).
    // Each half of the frame on its own shoulder (its sheet leaves 8 frame px from the middle), never blown up past
    // 1.5 × (beyond, its pixels would show).
    const float sc = std::clamp(hw0 / 12.0f, 0.6f, 1.5f);
    const float shoulder = hw0 * 0.8f;
    const Rect cs = liquidFrame(*fx, *crown, frameAt(*crown, t));
    const float top = c.y - 20.0f * sc;
    const SDL_FColor spill = fcolor(Color::white(), alpha * std::clamp(state.height / 24.0f, 0.0f, 1.0f));
    Mesh cap(r.view(), tex);
    for (int side = -1; side <= 1; side += 2) {
        // frame x (from its middle) -32..0 (left) or 0..32 (right), the shoulder (∓8) on mouth.x ∓ shoulder
        const float f0 = side < 0 ? -32.0f : 0.0f, f1 = side < 0 ? 0.0f : 32.0f;
        auto wx = [&](float f) { return mouth.x + side * shoulder + (f - side * 8.0f) * sc; };
        const float u0 = cs.x + 32.0f + f0, u1 = cs.x + 32.0f + f1;
        const float x0 = wx(f0), x1 = wx(f1), y1 = top + kFrame * sc;
        cap.quad(cap.add({x0, top}, {u0, cs.y}, spill), cap.add({x1, top}, {u1, cs.y}, spill),
                 cap.add({x1, y1}, {u1, cs.bottom()}, spill), cap.add({x0, y1}, {u0, cs.bottom()}, spill));
    }
    r.drawGeometry(&tex, cap.v, cap.idx, BlendMode::Alpha);
    if (pooled) drawMouth();
    for (float y = mouth.y - 32.0f; y > c.y - 32.0f; y -= 96.0f) ctx.lights.add({mouth.x, std::max(y, c.y)}, width + 70.0f, glow);
}

}  // namespace cosmic
