// Lot E (2.236): the bubbles of liquid (objects « liquid » whose « forme » is not « bassin », LiquidShape.h), drawn
// from their sheet (tools/assetgen/environment/liquid_bubbles.py): the inside tiled and clipped to the outline, the
// membrane laid along it, the light it catches. Display only: nothing here is read by the simulation.

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "engine/rendering/Parallax.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "game/gameplay/Entity.h"
#include "game/gameplay/LiquidBody.h"
#include "game/gameplay/LiquidShape.h"

namespace cosmic {

namespace {
constexpr const char* kSheet = "animations/liquid_bubbles.json";
constexpr float kTile = 64.0f;    // a frame's picture, in world px (one texel a pixel)
constexpr float kRimRow = 32.0f;  // the membrane's line in its frames (liquid_bubbles.py: RIM)
constexpr float kRimOut = 13.0f;  // its glow outside the outline (rows 19..32)
constexpr float kRimIn = 14.0f;   // its skin inside (rows 32..46)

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
    if (a.empty()) return a;
    pass([&](Vec2 p) { return p.x <= r.right(); }, [&](Vec2 p, Vec2 q) { return atX(p, q, r.right()); });
    if (a.empty()) return a;
    pass([&](Vec2 p) { return p.y >= r.y; }, [&](Vec2 p, Vec2 q) { return atY(p, q, r.y); });
    if (a.empty()) return a;
    pass([&](Vec2 p) { return p.y <= r.bottom(); }, [&](Vec2 p, Vec2 q) { return atY(p, q, r.bottom()); });
    return a;
}

SDL_FColor fcolor(Color c, float alpha) {
    return {c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, std::clamp(c.a / 255.0f * alpha, 0.0f, 1.0f)};
}

/// The frame of a looping clip at time t (its frames all last as long).
int frameAt(const AnimationClip& clip, float t) {
    const int n = std::max(1, clip.frameCount());
    const float d = clip.durations.empty() ? 0.1f : std::max(0.001f, clip.durations.front());
    return static_cast<int>(std::max(0.0f, t) / d) % n;
}

Color glowOf(std::string_view kind) {
    return kind == "acid" ? Color{157, 255, 58, 255} : kind == "lava" ? Color{255, 120, 40, 255}
                          : kind == "icewater"                       ? Color{150, 210, 255, 255}
                                                                     : Color{70, 170, 230, 255};
}
}  // namespace

void drawLiquidBubble(RenderContext& ctx, const LiquidShape& shape, std::string_view kind, float t, float wobble) {
    const Rect b = shape.bounds;
    if (b.w < 2.0f || b.h < 2.0f) return;
    const std::string k = kind == "water" || kind == "lava" || kind == "icewater" ? std::string(kind) : std::string("acid");
    auto fx = ctx.res.animation(kSheet);
    if (!fx || !fx->texture) return;
    const AnimationClip* body = fx->clip(k + "_body");
    const AnimationClip* rim = fx->clip(k + "_rim");
    const AnimationClip* glint = fx->clip(k + "_glint");
    if (!body || !rim || !glint) return;
    const Texture& tex = *fx->texture;
    SDL_Texture* sdl = tex.sdl();
    if (!sdl || tex.width() <= 0 || tex.height() <= 0) return;
    Renderer& r = ctx.r;
    const WorldView& view = r.view();
    if (!view.visibleWorld().intersects(b.expanded(kRimOut + 8.0f))) return;
    const float iw = 1.0f / static_cast<float>(tex.width()), ih = 1.0f / static_cast<float>(tex.height());

    // Its outline, wobbling a little along it (waves running around the membrane: never more than 2.5 px × wobble).
    std::vector<Vec2> pts = shapeOutline(shape, std::clamp(std::min(b.w, b.h) / 24.0f, 4.0f, 10.0f));
    const Vec2 c = b.center();
    const float amp = std::clamp(wobble, 0.0f, 4.0f) * std::min(1.0f, std::min(b.w, b.h) / 64.0f);
    for (Vec2& p : pts) {
        const float a = std::atan2(p.y - c.y, p.x - c.x);
        const float d = amp * (1.4f * std::sin(t * 2.2f + a * 3.0f) + 0.9f * std::sin(t * 3.1f - a * 5.0f + 1.3f)) * 0.7f;
        const Vec2 dir{std::cos(a), std::sin(a)};
        p = {p.x + dir.x * d, p.y + dir.y * d};
    }
    const size_t n = pts.size();
    if (n < 3) return;

    // Its inside: the tiles of its body, drifting slowly, each cut to the outline (a convex polygon).
    {
        const Rect src = liquidFrame(*fx, *body, frameAt(*body, t));
        const float drift = k == "lava" ? 4.0f : 7.0f;
        const float ox = b.x - std::fmod(t * drift, kTile) - kTile, oy = b.y - std::fmod(t * drift * 0.6f, kTile) - kTile;
        const Rect vis = view.visibleWorld();
        std::vector<SDL_Vertex> v;
        std::vector<int> idx;
        const SDL_FColor col = fcolor(Color::white(), 1.0f);
        for (float ty = oy; ty < b.bottom() + 4.0f; ty += kTile) {
            for (float tx = ox; tx < b.right() + 4.0f; tx += kTile) {
                const Rect cell{tx, ty, kTile, kTile};
                if (!cell.intersects(b.expanded(4.0f)) || !cell.intersects(vis)) continue;
                const std::vector<Vec2> part = clipToRect(pts, cell);
                if (part.size() < 3) continue;
                const int base = static_cast<int>(v.size());
                for (const Vec2& p : part) {
                    const Vec2 s = view.toScreen(p);
                    v.push_back({{s.x, s.y}, col, {(src.x + (p.x - tx)) * iw, (src.y + (p.y - ty)) * ih}});
                }
                for (size_t i = 1; i + 1 < part.size(); ++i) idx.insert(idx.end(), {base, base + static_cast<int>(i), base + static_cast<int>(i) + 1});
            }
        }
        r.drawGeometry(&tex, v, idx, BlendMode::Alpha);
    }
    // A glow from within (acid and lava light themselves; water and ice only catch the light).
    const Color glow = glowOf(k);
    const float lit = k == "lava" ? 0.45f : k == "acid" ? 0.3f : 0.12f;
    r.drawWorldGlow(c, std::max(b.w, b.h) * 0.45f, glow.withAlphaF(lit * (0.85f + 0.15f * std::sin(t * 2.0f))));

    // Its membrane: the rim's strip laid along the outline, a whole number of tiles around it (its glow outside, its
    // skin inside), drawn once and again additive (it shines).
    {
        std::vector<Vec2> nrm(n);
        for (size_t i = 0; i < n; ++i) {
            const Vec2 prev = pts[(i + n - 1) % n], next = pts[(i + 1) % n];
            Vec2 d{next.x - prev.x, next.y - prev.y};
            const float len = std::max(1e-4f, std::sqrt(d.x * d.x + d.y * d.y));
            nrm[i] = {d.y / len, -d.x / len};  // outward (the outline runs clockwise on screen)
        }
        float perim = 0.0f;
        std::vector<float> at(n + 1, 0.0f);
        for (size_t i = 0; i < n; ++i) {
            const Vec2 a = pts[i], z = pts[(i + 1) % n];
            perim += std::sqrt((z.x - a.x) * (z.x - a.x) + (z.y - a.y) * (z.y - a.y));
            at[i + 1] = perim;
        }
        const float tiles = std::max(1.0f, std::round(perim / kTile));
        const float uScale = tiles * kTile / std::max(1.0f, perim);
        const Rect src = liquidFrame(*fx, *rim, frameAt(*rim, t));
        const float v0 = (src.y + kRimRow - kRimOut) * ih, v1 = (src.y + kRimRow + kRimIn) * ih;
        for (int pass = 0; pass < 2; ++pass) {
            std::vector<SDL_Vertex> v;
            std::vector<int> idx;
            const SDL_FColor col = fcolor(Color::white(), pass == 0 ? 1.0f : 0.55f);
            auto quad = [&](Vec2 pa, Vec2 na, float ua, Vec2 pb, Vec2 nb, float ub) {
                const int base = static_cast<int>(v.size());
                const Vec2 oa = view.toScreen({pa.x + na.x * kRimOut, pa.y + na.y * kRimOut});
                const Vec2 ia = view.toScreen({pa.x - na.x * kRimIn, pa.y - na.y * kRimIn});
                const Vec2 ob = view.toScreen({pb.x + nb.x * kRimOut, pb.y + nb.y * kRimOut});
                const Vec2 ib = view.toScreen({pb.x - nb.x * kRimIn, pb.y - nb.y * kRimIn});
                const float sa = (src.x + ua) * iw, sb = (src.x + ub) * iw;
                v.push_back({{oa.x, oa.y}, col, {sa, v0}});
                v.push_back({{ia.x, ia.y}, col, {sa, v1}});
                v.push_back({{ob.x, ob.y}, col, {sb, v0}});
                v.push_back({{ib.x, ib.y}, col, {sb, v1}});
                idx.insert(idx.end(), {base, base + 1, base + 2, base + 1, base + 3, base + 2});
            };
            for (size_t i = 0; i < n; ++i) {
                const size_t j = (i + 1) % n;
                float ua = at[i] * uScale, ub = at[i + 1] * uScale;
                Vec2 pa = pts[i], na = nrm[i];
                // Cut where it passes from one tile of the strip to the next (each tile from 0 to 64 of its frame).
                while (true) {
                    const float tileStart = std::floor(ua / kTile) * kTile;
                    const float edge = tileStart + kTile;
                    if (ub <= edge + 1e-3f) {
                        quad(pa, na, ua - tileStart, pts[j], nrm[j], ub - tileStart);
                        break;
                    }
                    const float f = (edge - at[i] * uScale) / std::max(1e-4f, ub - at[i] * uScale);
                    const Vec2 pm{pts[i].x + (pts[j].x - pts[i].x) * f, pts[i].y + (pts[j].y - pts[i].y) * f};
                    Vec2 nm{nrm[i].x + (nrm[j].x - nrm[i].x) * f, nrm[i].y + (nrm[j].y - nrm[i].y) * f};
                    const float nl = std::max(1e-4f, std::sqrt(nm.x * nm.x + nm.y * nm.y));
                    nm = {nm.x / nl, nm.y / nl};
                    quad(pa, na, ua - tileStart, pm, nm, kTile);
                    pa = pm;
                    na = nm;
                    ua = edge;
                }
            }
            r.drawGeometry(&tex, v, idx, pass == 0 ? BlendMode::Alpha : BlendMode::Additive);
        }
    }

    // The light it catches, high on its left (its upper-left corner's centre), and its glow on the light map.
    {
        const Rect core = shape.core();
        const float s = std::max(24.0f, 2.2f * std::min(shape.rx, shape.ry));
        const Rect src = liquidFrame(*fx, *glint, frameAt(*glint, t));
        const Vec2 at{core.x, core.y};
        r.drawWorldTexture(tex, &src, {at.x - s * 0.5f, at.y - s * 0.5f, s, s}, Color{255, 255, 255, 220}, BlendMode::Additive);
    }
    ctx.lights.add(c, std::max(b.w, b.h) * 0.6f + 40.0f, glow);
}

}  // namespace cosmic
