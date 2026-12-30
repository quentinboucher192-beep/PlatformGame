#include "engine/rendering/HudArt.h"

#include <algorithm>
#include <cmath>

#include "engine/animation/Animation.h"
#include "engine/resources/ResourceManager.h"

namespace cosmic {

namespace {

constexpr const char* kSheet = "animations/hud_parts.json";
constexpr float kFrame = 64.0f;    // a frame, in its pixels
constexpr float kBorder = 16.0f;   // the nine-slice frames' border (their corner radius)

const char* const kClips[] = {"plaque", "reflet",   "bord_1",   "bord_2",   "bord_3",   "bord_4", "jauge",      "jauge_haut", "plein",
                              "rampe_plein", "rampe", "pastille", "disque", "anneau_1", "anneau_2", "anneau_3", "arc_75", "arc_57",
                              "trait",  "degrade",  "rayon",    "crane",    "crane_yeux", "coche", "croix",      "losange",    "etincelle",
                              "badge_hex", "badge_fond", "sym_crown", "sym_skull", "sym_flame", "sym_flame_coeur", "sym_snowflake", "sym_eye", "sym_star"};

/// The nearest of `n` values to `v`: its index.
int nearest(const float* values, int n, float v) {
    int best = 0;
    for (int i = 1; i < n; ++i)
        if (std::abs(values[i] - v) < std::abs(values[best] - v)) best = i;
    return best;
}

}  // namespace

const char* const* hudArtClips(int& count) {
    count = static_cast<int>(sizeof(kClips) / sizeof(kClips[0]));
    return kClips;
}

HudArt::HudArt(Renderer& r, ResourceManager& res) : r_(r), res_(res) {}

bool HudArt::frameOf(const char* clip, const Texture*& tex, Rect& src) {
    const AnimationSetPtr set = res_.animation(kSheet);
    if (!set || set->texturePath.empty()) return false;
    const AnimationClip* c = set->clip(clip);
    if (!c || c->frameCount() <= 0) return false;
    const TexturePtr t = res_.texture(set->texturePath, false);  // linear filtering: soft at any size
    if (!t) return false;
    tex = t.get();  // the manager keeps it alive
    src = set->frameRect(*c, 0);
    return true;
}

void HudArt::sprite(const char* clip, const Rect& dst, Color tint, BlendMode blend, float angleDeg, bool flipX, bool flipY) {
    const Texture* tex = nullptr;
    Rect src;
    if (tint.a == 0 || dst.w <= 0.0f || dst.h <= 0.0f || !frameOf(clip, tex, src)) return;
    r_.drawTexture(*tex, &src, dst, tint, blend, flipX, flipY, angleDeg);
}

void HudArt::nineSlice(const char* clip, const Rect& dst, float radius, Color tint, BlendMode blend) {
    const Texture* tex = nullptr;
    Rect src;
    if (tint.a == 0 || dst.w <= 0.0f || dst.h <= 0.0f || !frameOf(clip, tex, src)) return;
    const float b = kBorder;
    const float rad = std::max(0.0f, radius);
    const float bw = std::min(rad, dst.w * 0.5f), bh = std::min(rad, dst.h * 0.5f);
    const float sx[4] = {src.x, src.x + b, src.right() - b, src.right()};
    const float sy[4] = {src.y, src.y + b, src.bottom() - b, src.bottom()};
    const float dx[4] = {dst.x, dst.x + bw, dst.right() - bw, dst.right()};
    const float dy[4] = {dst.y, dst.y + bh, dst.bottom() - bh, dst.bottom()};
    for (int j = 0; j < 3; ++j)
        for (int i = 0; i < 3; ++i) {
            if (dx[i + 1] - dx[i] < 0.01f || dy[j + 1] - dy[j] < 0.01f) continue;
            const Rect sr{sx[i], sy[j], sx[i + 1] - sx[i], sy[j + 1] - sy[j]};
            r_.drawTexture(*tex, &sr, {dx[i], dy[j], dx[i + 1] - dx[i], dy[j + 1] - dy[j]}, tint, blend);
        }
}

void HudArt::panel(const Rect& box, float radius, Color fill) {
    nineSlice("plaque", box, radius, fill);
    nineSlice("reflet", box, radius, Color{255, 255, 255, static_cast<uint8_t>(fill.a * 0.10f)});
}

void HudArt::panelGradient(const Rect& box, float radius, Color top, Color bottom) {
    nineSlice("plaque", box, radius, bottom);
    nineSlice("jauge_haut", box, radius, top);  // a plain plate fading from its top: the second colour
    nineSlice("reflet", box, radius, Color{255, 255, 255, static_cast<uint8_t>(std::max(top.a, bottom.a) * 0.08f)});
}

void HudArt::sheen(const Rect& box, float radius, Color top, Color bottom) {
    nineSlice("plein", box, radius, bottom);
    nineSlice("jauge_haut", box, radius, top);
}

void HudArt::rim(const Rect& box, float radius, Color c, float thickness) {
    // The rims are 1.5 / 2.5 / 4 / 6 px of a frame thick; the frame is drawn at radius / 16 px a frame px.
    static const float kThick[] = {1.5f, 2.5f, 4.0f, 6.0f};
    static const char* const kRims[] = {"bord_1", "bord_2", "bord_3", "bord_4"};
    const float rad = std::max(1.0f, std::min({radius, box.w * 0.5f, box.h * 0.5f}));
    const float scale = rad / kBorder;
    nineSlice(kRims[nearest(kThick, 4, thickness / scale)], box, rad, c);
}

void HudArt::gauge(const Rect& box, float radius, Color top, Color bottom) {
    nineSlice("jauge", box, radius, bottom);
    if (top.r != bottom.r || top.g != bottom.g || top.b != bottom.b || top.a != bottom.a) nineSlice("jauge_haut", box, radius, top);
}

void HudArt::gaugeH(const Rect& box, Color left, Color right, BlendMode blend) {
    sprite("rampe_plein", box, left, blend);
    if (left.r != right.r || left.g != right.g || left.b != right.b || left.a != right.a) sprite("rampe", box, right, blend);
}

void HudArt::flat(const Rect& box, float radius, Color c, BlendMode blend) {
    if (radius <= 0.5f) {
        // Square: the middle of the flat plate (its edge soft under the filtering).
        const Texture* tex = nullptr;
        Rect src;
        if (c.a == 0 || box.w <= 0.0f || box.h <= 0.0f || !frameOf("plein", tex, src)) return;
        const Rect mid{src.x + kBorder, src.y + kBorder, src.w - 2.0f * kBorder, src.h - 2.0f * kBorder};
        r_.drawTexture(*tex, &mid, box, c, blend);
        return;
    }
    nineSlice("plein", box, radius, c, blend);
}

void HudArt::dot(Vec2 c, float radius, Color col, BlendMode blend) {
    const float side = radius * kFrame / 30.0f;  // its sphere: radius 30 of the frame
    sprite("pastille", Rect{c.x - side * 0.5f, c.y - side * 0.5f, side, side}, col, blend);
}

void HudArt::disc(Vec2 c, float radius, Color col, BlendMode blend) {
    const float side = radius * kFrame / 30.0f;
    sprite("disque", Rect{c.x - side * 0.5f, c.y - side * 0.5f, side, side}, col, blend);
}

void HudArt::ring(Vec2 c, float radius, float thickness, Color col, BlendMode blend) {
    if (radius <= 0.0f) return;
    static const float kThick[] = {2.5f, 4.5f, 7.0f};  // at radius 28 of the frame
    static const char* const kRings[] = {"anneau_1", "anneau_2", "anneau_3"};
    const float side = radius * kFrame / 28.0f;
    sprite(kRings[nearest(kThick, 3, thickness * 28.0f / radius)], Rect{c.x - side * 0.5f, c.y - side * 0.5f, side, side}, col, blend);
}

void HudArt::arc(Vec2 c, float radius, float thickness, float startRad, float endRad, Color col, BlendMode blend) {
    (void)thickness;  // the arcs are 6 px of 26 thick: the same look at any size
    if (radius <= 0.0f) return;
    float a0 = startRad, span = endRad - startRad;
    if (span < 0.0f) {
        a0 = endRad;
        span = -span;
    }
    static const float kSpan[] = {75.0f, 57.0f};
    const char* clip = nearest(kSpan, 2, span * 180.0f / kPi) == 0 ? "arc_75" : "arc_57";
    const float side = radius * kFrame / 26.0f;
    sprite(clip, Rect{c.x - side * 0.5f, c.y - side * 0.5f, side, side}, col, blend, a0 * 180.0f / kPi);
}

void HudArt::line(Vec2 a, Vec2 b, float thickness, Color col, BlendMode blend) {
    const Vec2 d = b - a;
    const float len = std::sqrt(d.x * d.x + d.y * d.y);
    if (len < 0.01f || thickness <= 0.0f) return;
    const Vec2 m{(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f};
    const float h = thickness * kFrame / 16.0f;  // the line: 16 px of the frame across
    sprite("trait", Rect{m.x - len * 0.5f, m.y - h * 0.5f, len, h}, col, blend, std::atan2(d.y, d.x) * 180.0f / kPi);
}

void HudArt::fade(const Rect& box, Color c, Side opaque, BlendMode blend) {
    switch (opaque) {
        case Side::Left: sprite("degrade", box, c, blend); break;
        case Side::Right: sprite("degrade", box, c, blend, 0.0f, true); break;
        case Side::Top:
        case Side::Bottom: {
            // Turned a quarter: a box of the swapped size about the same centre.
            const Vec2 m = box.center();
            const Rect t{m.x - box.h * 0.5f, m.y - box.w * 0.5f, box.h, box.w};
            sprite("degrade", t, c, blend, opaque == Side::Top ? 90.0f : -90.0f);
            break;
        }
    }
}

void HudArt::streak(const Rect& box, Color c, Side bright, BlendMode blend) {
    sprite("rayon", box, c, blend, 0.0f, bright == Side::Left);
}

}  // namespace cosmic
