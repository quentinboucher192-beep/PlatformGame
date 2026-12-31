#include "engine/rendering/HudArt.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "engine/resources/ResourceManager.h"

namespace cosmic {

namespace {

constexpr float kFrame = 64.0f;    // a frame, in its pixels
constexpr float kBorder = 16.0f;   // the nine-slice frames' border (their corner radius)

/// The frames in the sheet's order (tools/assetgen/hud_parts.py ORDER): frame i is at column i % 8, row i / 8.
const char* const kClips[] = {
    "plaque", "reflet", "bord_1", "bord_2", "bord_3", "bord_4", "jauge", "jauge_haut",
    "plein", "rampe_plein", "rampe", "pastille", "disque", "anneau_1", "anneau_2", "anneau_3",
    "anneau_0", "trait", "degrade", "rayon", "crane", "crane_yeux", "coche", "croix",
    "losange", "etincelle", "badge_hex", "badge_fond", "sym_crown", "sym_skull", "sym_flame", "sym_flame_coeur",
    "sym_snowflake", "sym_eye", "sym_star", "gemme", "pointe", "arc1_10", "arc1_20", "arc1_30",
    "arc1_45", "arc1_60", "arc1_75", "arc1_90", "arc2_10", "arc2_20", "arc2_30", "arc2_45",
    "arc2_60", "arc2_75", "arc2_90", "arc3_10", "arc3_20", "arc3_30", "arc3_45", "arc3_60",
    "arc3_75", "arc3_90", "chanfrein", "chanfrein_rampe", "chanfrein_bord", "losange_plat", "losange_bord", "bande", "etoile", "etoile_bord", "flamme", "halo", "rai", "blason_shield", "blason_diamond", "blason_hexagon", "atmosphere", "etoile4",
};
constexpr int kColumns = 8;
constexpr const char* kTexture = "ui/hud_parts.png";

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

namespace {
TexturePtr gShared;  // the sheet for the drawings that have the renderer alone
}  // namespace

HudArt::HudArt(Renderer& r, ResourceManager& res) : r_(r), tex_(res.texture(kTexture, false)) {  // linear: soft at any size
    if (tex_ && gShared != tex_) gShared = tex_;
}

HudArt::HudArt(Renderer& r) : r_(r), tex_(gShared) {}

void HudArt::setShared(TexturePtr sheet) { gShared = std::move(sheet); }

HudArt::HudArt(Renderer& r, TexturePtr sheet) : r_(r), tex_(std::move(sheet)) {}

const char* HudArt::texturePath() { return kTexture; }

bool HudArt::frameOf(const char* clip, const Texture*& tex, Rect& src) {
    if (!tex_) return false;
    const int n = static_cast<int>(sizeof(kClips) / sizeof(kClips[0]));
    for (int i = 0; i < n; ++i)
        if (std::strcmp(kClips[i], clip) == 0) {
            tex = tex_.get();
            src = {static_cast<float>(i % kColumns) * kFrame, static_cast<float>(i / kColumns) * kFrame, kFrame, kFrame};
            return true;
        }
    return false;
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
    if (radius <= 0.5f) {  // square corners: four strips of the flat plate
        const float t = std::min({std::max(0.5f, thickness), box.w * 0.5f, box.h * 0.5f});
        if (t <= 0.0f) return;
        flat({box.x, box.y, box.w, t}, 0.0f, c);
        flat({box.x, box.bottom() - t, box.w, t}, 0.0f, c);
        flat({box.x, box.y + t, t, box.h - 2.0f * t}, 0.0f, c);
        flat({box.right() - t, box.y + t, t, box.h - 2.0f * t}, 0.0f, c);
        return;
    }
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
    static const float kThick[] = {1.2f, 2.5f, 4.5f, 7.0f};  // at radius 28 of the frame
    static const char* const kRings[] = {"anneau_0", "anneau_1", "anneau_2", "anneau_3"};
    const float side = radius * kFrame / 28.0f;
    sprite(kRings[nearest(kThick, 4, thickness * 28.0f / radius)], Rect{c.x - side * 0.5f, c.y - side * 0.5f, side, side}, col, blend);
}

void HudArt::ellipse(Vec2 c, float rx, float ry, Color col, BlendMode blend) {
    if (rx <= 0.0f || ry <= 0.0f) return;
    sprite("disque", Rect::fromCenter(c, {rx * kFrame / 30.0f, ry * kFrame / 30.0f}), col, blend);
}

void HudArt::ellipseRing(Vec2 c, float rx, float ry, float thickness, Color col, BlendMode blend) {
    if (rx <= 0.0f || ry <= 0.0f) return;
    static const float kThick[] = {1.2f, 2.5f, 4.5f, 7.0f};  // at radius 28 of the frame
    static const char* const kRings[] = {"anneau_0", "anneau_1", "anneau_2", "anneau_3"};
    sprite(kRings[nearest(kThick, 4, thickness * 28.0f / std::min(rx, ry))], Rect::fromCenter(c, {rx * kFrame / 28.0f, ry * kFrame / 28.0f}), col,
           blend);
}

void HudArt::arc(Vec2 c, float radius, float thickness, float startRad, float endRad, Color col, BlendMode blend) {
    if (radius <= 0.0f) return;
    float a0 = startRad, span = endRad - startRad;
    if (span < 0.0f) {
        a0 = endRad;
        span = -span;
    }
    // The arcs: radius 26 of the frame, 1.5 / 3 / 6 px thick, over 10 to 90 degrees; a longer one is laid in pieces.
    static const float kThick[] = {1.5f, 3.0f, 6.0f};
    static const float kSpan[] = {10.0f, 20.0f, 30.0f, 45.0f, 60.0f, 75.0f, 90.0f};
    static const int kSpanDeg[] = {10, 20, 30, 45, 60, 75, 90};
    const int t = nearest(kThick, 3, thickness * 26.0f / radius) + 1;
    const float side = radius * kFrame / 26.0f;
    float deg = a0 * 180.0f / kPi, left = std::min(span * 180.0f / kPi, 360.0f);
    char name[16];
    while (left > 4.0f) {
        const int k = nearest(kSpan, 7, std::min(left, 90.0f));
        std::snprintf(name, sizeof(name), "arc%d_%d", t, kSpanDeg[k]);
        sprite(name, Rect{c.x - side * 0.5f, c.y - side * 0.5f, side, side}, col, blend, deg);
        deg += kSpan[k];
        left -= kSpan[k];
    }
}

void HudArt::worldLine(Vec2 a, Vec2 b, float thickness, Color col, BlendMode blend) {
    const WorldView& v = r_.view();
    line(v.toScreen(a), v.toScreen(b), thickness, col, blend);
}

void HudArt::worldRing(Vec2 c, float radius, float thickness, Color col, BlendMode blend) {
    const WorldView& v = r_.view();
    ring(v.toScreen(c), radius * v.scale, thickness, col, blend);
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

void HudArt::gradientV(const Rect& box, Color top, Color bottom, BlendMode blend) {
    if (top.a > 0) fade(box, top, Side::Top, blend);
    if (bottom.a > 0) fade(box, bottom, Side::Bottom, blend);
}

void HudArt::gradientH(const Rect& box, Color left, Color right, BlendMode blend) {
    if (left.a > 0) fade(box, left, Side::Left, blend);
    if (right.a > 0) fade(box, right, Side::Right, blend);
}

namespace {
/// The box of a frame laid along `a` → `b` (its length `len` px of the frame from its tail to its head, `wide` px across),
/// and its angle (the frame's head pointing up).
void along(Vec2 a, Vec2 b, float width, float lenPx, float widePx, Rect& dst, float& deg) {
    const Vec2 d = b - a;
    const float len = std::sqrt(d.x * d.x + d.y * d.y);
    const Vec2 m{(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f};
    const float w = width * kFrame / widePx, h = len * kFrame / lenPx;
    dst = {m.x - w * 0.5f, m.y - h * 0.5f, w, h};
    deg = std::atan2(d.y, d.x) * 180.0f / kPi + 90.0f;
}
}  // namespace

void HudArt::spike(Vec2 base, Vec2 tip, float width, Color c, BlendMode blend) {
    Rect dst;
    float deg = 0.0f;
    along(base, tip, width, 56.0f, 24.0f, dst, deg);  // its tip at y 4, its base 24 px wide at y 60
    sprite("pointe", dst, c, blend, deg);
}

void HudArt::gem(Vec2 back, Vec2 tip, float width, Color c, BlendMode blend) {
    Rect dst;
    float deg = 0.0f;
    along(back, tip, width, 56.0f, 26.0f, dst, deg);  // its tip at y 4, its back at y 60, 26 px wide
    sprite("gemme", dst, c, blend, deg);
}

void HudArt::flame(Vec2 base, Vec2 tip, float width, Color c, BlendMode blend) {
    Rect dst;
    float deg = 0.0f;
    along(base, tip, width, 56.0f, 40.0f, dst, deg);  // its tip at y 4, its base 40 px wide at y 60
    sprite("flamme", dst, c, blend, deg);
}

void HudArt::ray(Vec2 from, Vec2 to, float width, Color c, BlendMode blend) {
    Rect dst;
    float deg = 0.0f;
    along(from, to, width, 56.0f, 64.0f, dst, deg);  // its end at y 4 (64 px wide), its source at y 60
    sprite("rai", dst, c, blend, deg);
}

void HudArt::streak(const Rect& box, Color c, Side bright, BlendMode blend) {
    sprite("rayon", box, c, blend, 0.0f, bright == Side::Left);
}

}  // namespace cosmic
