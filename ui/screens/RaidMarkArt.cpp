#include "ui/screens/RaidMarkArt.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "engine/animation/Animation.h"
#include "engine/resources/ResourceManager.h"
#include "game/gameplay/Hud.h"

namespace cosmic::markart {

namespace {

constexpr float kPi = 3.14159265f;
constexpr float kDeg = 57.2957795f;

/// A sheet of tools/assetgen/characters/raid_marks.py: its clips, and its texture smoothed (the effects are drawn
/// several times their size: a soft light, never blocks).
struct Sheet {
    AnimationSetPtr set;
    TexturePtr tex;
    explicit operator bool() const { return set && tex; }
};

/// The sheets, by name (tools/assetgen/characters/raid_marks.py).
const char* pathOf(const char* sheet) {
    static const std::pair<const char*, const char*> kSheets[] = {
        {"raid_mark_zones", "animations/raid_mark_zones.json"},   {"raid_mark_motes", "animations/raid_mark_motes.json"},
        {"raid_mark_seals", "animations/raid_mark_seals.json"},   {"raid_mark_strips", "animations/raid_mark_strips.json"},
        {"raid_mark_cones", "animations/raid_mark_cones.json"},
    };
    for (const auto& [name, path] : kSheets)
        if (std::strcmp(name, sheet) == 0) return path;
    return nullptr;
}

/// `crisp`: its texture in pixel art (a sprite drawn many times its size: its pixels, never a blur).
Sheet load(ResourceManager& res, const char* name, bool crisp = false) {
    Sheet s;
    const char* path = pathOf(name);
    if (!path) return s;
    s.set = res.animation(path);
    if (s.set && !s.set->texturePath.empty()) s.tex = res.texture(s.set->texturePath, crisp);
    return s;
}

/// The frame of a clip at `clock` (looping at `fps`), or `frame` when >= 0.
int frameOf(const AnimationClip& c, float clock, float fps, int frame = -1) {
    const int n = std::max(1, c.frameCount());
    if (frame >= 0) return std::clamp(frame, 0, n - 1);
    const int k = static_cast<int>(std::floor(std::max(0.0f, clock) * fps));
    return k % n;
}

Color withA(Color c, float a) { return {c.r, c.g, c.b, static_cast<uint8_t>(std::clamp(a, 0.0f, 255.0f))}; }

float hash(int i, int seed, int k) {
    const float h = std::sin(static_cast<float>(i) * 12.9898f + static_cast<float>(seed) * 78.233f + static_cast<float>(k) * 37.719f) * 43758.5453f;
    return h - std::floor(h);
}

float frac(float x) { return x - std::floor(x); }

float smooth(float e0, float e1, float x) {
    const float t = std::clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

}  // namespace

// ---------------------------------------------------------------------------------------------- zones

void zone(Renderer& r, ResourceManager& res, const Zone& z, float clock) {
    const Sheet s = load(res, "raid_mark_zones");
    if (!s || z.tint.a == 0) return;
    const AnimationClip* c = s.set->clip(z.theme);
    if (!c) c = s.set->clip("heat");
    if (!c) return;
    const Rect f = s.set->frameRect(*c, frameOf(*c, clock, 6.0f));
    const Rect& A = z.area;
    const float thick = z.vertical ? A.w : A.h, len = z.vertical ? A.h : A.w;
    if (thick < 1.0f || len < 1.0f) return;
    // Across a frame (its 64 rows): its top edge (rows 0-16, the zone's own edge at row 12), its inside (rows 16-48,
    // periodic), its bottom edge (rows 48-64, the zone's edge at row 52). A texel `k` on screen: the zone's edges on the
    // zone's, never coarser than `maxTexel` (a thick zone: its edges kept fine, its inside repeated across).
    const float row = f.h / 64.0f;  // a row of the frame, in its texture
    float k = thick / 40.0f;
    if (z.maxTexel > 0.0f) k = std::min(k, z.maxTexel);
    const float L = f.w / row * k;  // a tile along
    struct Slice {
        float t0, t1;  // across, from the zone's top side (a column: its right side)
        float r0, r1;  // its rows in the frame
    };
    std::vector<Slice> across{{-12.0f * k, 4.0f * k, 0.0f, 16.0f}};
    const float in1 = thick - 4.0f * k;
    for (float t = 4.0f * k; t < in1 - 0.01f; t += 32.0f * k) {
        const float t1 = std::min(t + 32.0f * k, in1);
        across.push_back({t, t1, 16.0f, 16.0f + (t1 - t) / k});
    }
    across.push_back({in1, thick + 12.0f * k, 48.0f, 64.0f});
    const float e = std::max(2.0f, std::min({thick * 0.35f, len * 0.3f, 16.0f * k}));  // its ends: half there, fading over 2e
    const float s0 = -e, s1 = len + e;
    float phase = std::fmod(-clock * z.flow + static_cast<float>(z.seed) * 97.0f, L);  // flow > 0: its pattern going on along it
    if (phase < 0.0f) phase += L;
    // Its pieces along: cut at every tile's edge and in slices over its two ends (their fading).
    std::vector<float> cuts{s0, s1};
    for (float t = -phase; t < s1; t += L)
        if (t > s0) cuts.push_back(t);
    constexpr int kSlices = 12;  // its ends fading in steps too fine to see
    for (int i = 1; i < kSlices; ++i) {
        cuts.push_back(s0 + 2.0f * e * static_cast<float>(i) / kSlices);
        cuts.push_back(s1 - 2.0f * e * static_cast<float>(i) / kSlices);
    }
    std::sort(cuts.begin(), cuts.end());
    for (size_t i = 0; i + 1 < cuts.size(); ++i) {
        const float a = std::clamp(cuts[i], s0, s1), b = std::clamp(cuts[i + 1], s0, s1);
        if (b - a < 0.05f) continue;
        const float m = (a + b) * 0.5f;
        const float fade = smooth(s0, s0 + 2.0f * e, m) * smooth(s1, s1 - 2.0f * e, m);
        if (fade <= 0.01f) continue;
        const float tileStart = std::floor((m + phase) / L) * L - phase;
        const float u0 = std::clamp((a - tileStart) / L, 0.0f, 1.0f), u1 = std::clamp((b - tileStart) / L, 0.0f, 1.0f);
        for (const Slice& sl : across) {
            // Edge to edge (a hair over would double the alpha there: a line).
            const Rect src{f.x + u0 * f.w, f.y + sl.r0 * row, std::max(0.01f, (u1 - u0) * f.w), std::max(0.01f, (sl.r1 - sl.r0) * row)};
            Rect dst;
            float angle = 0.0f;
            if (z.vertical) {
                // Along y: the piece drawn along x about its centre, turned a quarter clockwise (its texture's x down the
                // column, its top on the column's right side).
                const Vec2 cc{A.right() - (sl.t0 + sl.t1) * 0.5f, A.y + m};
                dst = {cc.x - (b - a) * 0.5f, cc.y - (sl.t1 - sl.t0) * 0.5f, b - a, sl.t1 - sl.t0};
                angle = 90.0f;
            } else {
                dst = {A.x + a, A.y + sl.t0, b - a, sl.t1 - sl.t0};
            }
            r.drawTexture(*s.tex, &src, dst, withA(z.tint, z.tint.a * fade), BlendMode::Alpha, false, false, angle);
            if (z.glow > 0.0f) r.drawTexture(*s.tex, &src, dst, withA(z.tint, z.tint.a * fade * z.glow), BlendMode::Additive, false, false, angle);
        }
    }
}

void motes(Renderer& r, ResourceManager& res, const Rect& area, const std::string& kind, Color tint, int count, Vec2 drift, float size, float clock,
           int seed) {
    const Sheet s = load(res, "raid_mark_motes");
    if (!s || count <= 0 || area.w < 1.0f || area.h < 1.0f) return;
    const AnimationClip* c = s.set->clip(kind);
    if (!c) return;
    const int n = std::max(1, c->frameCount());
    for (int i = 0; i < count; ++i) {
        const float h1 = hash(i, seed, 1), h2 = hash(i, seed, 2), h3 = hash(i, seed, 3);
        const float u = frac(h1 + drift.x * clock / area.w), v = frac(h2 + drift.y * clock / area.h);
        const float life = frac(clock * (0.35f + 0.3f * h3) + h3);
        const float fade = std::sin(kPi * life);
        const float sz = size * (0.7f + 0.6f * h3);
        const Vec2 p{area.x + u * area.w, area.y + v * area.h};
        const Rect src = s.set->frameRect(*c, (static_cast<int>(clock * 8.0f) + i) % n);
        r.drawTexture(*s.tex, &src, {p.x - sz * 0.5f, p.y - sz * 0.5f, sz, sz}, withA(tint, tint.a * fade), BlendMode::Additive);
    }
}

// ---------------------------------------------------------------------------------------------- strips

namespace {

void stripOf(Renderer& r, const Sheet& s, const std::string& clip, Vec2 a, Vec2 b, float thick, Color tint, float clock, float fps, BlendMode blend,
             bool flipY, float scroll) {
    if (!s || tint.a == 0) return;
    const AnimationClip* c = s.set->clip(clip);
    if (!c) return;
    const Rect f = s.set->frameRect(*c, frameOf(*c, clock, fps));
    const Vec2 d = b - a;
    const float L = std::sqrt(d.x * d.x + d.y * d.y);
    if (L < 1.0f || thick < 0.5f) return;
    // As beams.json: a start cap (its first quarter), a body repeated (its middle half), an end cap (its last quarter).
    const float cap = f.w * 0.25f, body0 = cap, bodyW = f.w - 2.0f * cap;
    const float sy = thick / f.h;
    float capL = cap * sy, capR = cap * sy;
    if (capL + capR > L) capL = capR = L * 0.5f;
    const float deg = std::atan2(d.y, d.x) * kDeg;
    auto piece = [&](float along, float len, float srcX, float srcW) {
        if (len <= 0.0f || srcW <= 0.0f) return;
        const Rect src{f.x + srcX, f.y, srcW, f.h};
        const Rect dst{a.x + along, a.y - thick * 0.5f, len, thick};
        const Vec2 pivot{-along, thick * 0.5f};
        r.drawTexture(*s.tex, &src, dst, tint, blend, false, flipY, deg, &pivot);
    };
    piece(0.0f, capL, 0.0f, capL / sy);
    const float end = L - capR, bodyLen = bodyW * sy;
    float off = std::fmod(scroll, bodyLen);
    if (off < 0.0f) off += bodyLen;
    for (float x = capL; x < end - 0.01f;) {
        const float len = std::min(bodyLen - off, end - x);
        piece(x, len, body0 + off / sy, len / sy);
        x += len;
        off = 0.0f;
    }
    piece(end, capR, f.w - capR / sy, capR / sy);
}

}  // namespace

void strip(Renderer& r, ResourceManager& res, const std::string& clip, Vec2 a, Vec2 b, float thick, Color tint, float clock, float fps, BlendMode blend,
           bool flipY, float scroll) {
    stripOf(r, load(res, "raid_mark_strips"), clip, a, b, thick, tint, clock, fps, blend, flipY, scroll);
}

// ---------------------------------------------------------------------------------------------- seals

bool sprite(Renderer& r, ResourceManager& res, const char* sheet, const std::string& clip, const Rect& dst, float clock, float fps, Color tint,
            BlendMode blend, float angleDeg, int frame, bool flipX, bool flipY) {
    const Sheet s = load(res, sheet);
    if (!s) return false;
    const AnimationClip* c = s.set->clip(clip);
    if (!c) return false;
    const Rect src = s.set->frameRect(*c, frameOf(*c, clock, fps, frame));
    r.drawTexture(*s.tex, &src, dst, tint, blend, flipX, flipY, angleDeg);
    return true;
}

void seal(Renderer& r, ResourceManager& res, const Seal& s, float clock) {
    if (s.radius < 1.0f || s.tint.a == 0) return;
    const float beat = s.strong ? 0.5f + 0.5f * std::sin(clock * 8.0f) : 0.0f;
    const float grow = 1.0f + 0.05f * beat;
    // The ring's outer edge is at 44 of the frame's 48.
    const float side = s.radius * 2.0f * 48.0f / 44.0f * grow;
    const Rect dst{s.center.x - side * 0.5f, s.center.y - side * s.squash * 0.5f, side, side * s.squash};
    const float a = s.tint.a;
    const float p = std::clamp(s.progress, 0.0f, 1.0f);
    if (s.light > 0.0f)
        r.drawGlow(s.center, s.radius * (s.squash < 0.99f ? 0.8f : 1.05f) * (1.0f + 0.15f * beat),
                   withA(s.tint, a * s.light * (0.22f + 0.28f * (s.progress >= 0.0f ? p : 0.5f) + 0.2f * beat)));
    if (s.ring) {
        const float turn = s.squash < 0.99f ? 0.0f : std::fmod(clock * (s.strong ? 48.0f : 20.0f), 360.0f);
        sprite(r, res, "raid_mark_seals", "ring", dst, clock, 1.0f, withA(s.tint, a * (0.75f + 0.25f * beat)), BlendMode::Alpha, turn, 0);
    }
    if (s.progress >= 0.0f) {
        const Sheet sh = load(res, "raid_mark_seals");
        if (sh)
            if (const AnimationClip* c = sh.set->clip("fill")) {
                const int n = std::max(1, c->frameCount());
                const int k = static_cast<int>(std::lround(p * static_cast<float>(n - 1)));
                sprite(r, res, "raid_mark_seals", "fill", dst, clock, 1.0f, s.tint, BlendMode::Alpha, 0.0f, k);
                sprite(r, res, "raid_mark_seals", "fill", dst, clock, 1.0f, withA(s.tint, a * 0.45f), BlendMode::Additive, 0.0f, k);
            }
    }
    if (!s.glyph.empty()) {
        sprite(r, res, "raid_mark_seals", s.glyph, dst, clock, 1.0f, withA(s.tint, a * (0.8f + 0.2f * beat)), BlendMode::Alpha, 0.0f, 0);
        if (s.strong) sprite(r, res, "raid_mark_seals", s.glyph, dst, clock, 1.0f, withA(s.tint, a * 0.5f * beat), BlendMode::Additive, 0.0f, 0);
    }
}

// ---------------------------------------------------------------------------------------------- cones, dial, arrow

void cone(Renderer& r, ResourceManager& res, const std::string& clip, Vec2 apex, float angle, float half, float length, Color tint, float clock,
          BlendMode blend, bool flipY) {
    const Sheet s = load(res, "raid_mark_cones");
    if (!s || length < 1.0f || half <= 0.0f || tint.a == 0) return;
    const AnimationClip* c = s.set->clip(clip);
    if (!c) return;
    const Rect src = s.set->frameRect(*c, frameOf(*c, clock, 8.0f));
    // The texture's apex at its left middle, its sides to its right corners: stretched across to the half-angle.
    const float H = 2.0f * length * std::tan(std::clamp(half, 0.001f, 1.45f));
    const Rect dst{apex.x, apex.y - H * 0.5f, length, H};
    const Vec2 pivot{0.0f, H * 0.5f};
    r.drawTexture(*s.tex, &src, dst, tint, blend, false, flipY, angle * kDeg, &pivot);
}

void dial(Renderer& r, ResourceManager& res, const Rect& box, float minute, float hour, Color tint, float glow) {
    const float side = std::min(box.w, box.h) * 96.0f / 93.0f;  // its bezel's outer edge at 46.5 of 48
    const Vec2 c = box.center();
    const Rect dst{c.x - side * 0.5f, c.y - side * 0.5f, side, side};
    r.drawGlow(c, side * 0.62f, withA(tint, 70.0f + 110.0f * std::clamp(glow, 0.0f, 1.0f)));
    sprite(r, res, "raid_mark_seals", "dial", dst, 0.0f, 1.0f, Color{255, 255, 255, static_cast<uint8_t>(200 + 55 * std::clamp(glow, 0.0f, 1.0f))});
    sprite(r, res, "raid_mark_seals", "hand_m", dst, 0.0f, 1.0f, withA(tint, 240.0f), BlendMode::Alpha, minute * kDeg, 0);
    sprite(r, res, "raid_mark_seals", "hand_h", dst, 0.0f, 1.0f, Color::white(), BlendMode::Alpha, hour * kDeg, 0);
}

void arrow(Renderer& r, ResourceManager& res, Vec2 c, float size, float angle, Color tint) {
    const TexturePtr t = res.texture("ui/gravity_arrow.png", false);
    if (!t || size < 1.0f) return;
    r.drawTexture(*t, nullptr, {c.x - size * 0.5f, c.y - size * 0.5f, size, size}, tint, BlendMode::Alpha, false, false, angle * kDeg);
}

// ---------------------------------------------------------------------------------------------- pills, bars, panels

void pill(Renderer& r, ResourceManager& res, const Rect& box, Color fill, Color rim) {
    const float cy = box.center().y;
    strip(r, res, "pill", {box.x, cy}, {box.right(), cy}, box.h, fill, 0.0f, 1.0f);
    strip(r, res, "pill_rim", {box.x, cy}, {box.right(), cy}, box.h, rim, 0.0f, 1.0f);
}

void bar(Renderer& r, ResourceManager& res, const Rect& box, float from, float to, Color fill, bool track) {
    const float cy = box.center().y;
    if (track) strip(r, res, "bar", {box.x, cy}, {box.right(), cy}, box.h, Color::white(), 0.0f, 1.0f);
    const float x0 = box.x + box.w * std::clamp(from, 0.0f, 1.0f), x1 = box.x + box.w * std::clamp(to, 0.0f, 1.0f);
    if (x1 - x0 >= 1.0f) strip(r, res, "bar_fill", {x0, cy}, {x1, cy}, box.h, fill, 0.0f, 1.0f);
}

void panel(Renderer& r, ResourceManager& res, const Rect& box, float border) {
    const Sheet s = load(res, "raid_mark_seals");
    if (!s) return;
    const AnimationClip* c = s.set->clip("panel");
    if (!c) return;
    const Rect src = s.set->frameRect(*c, 0);
    r.drawNineSlice(*s.tex, src, 16.0f, box, std::max(0.05f, border / 16.0f));
}

void plate(Renderer& r, ResourceManager& res, const Rect& band, Color tint, float clock) {
    const float cy = band.center().y;
    strip(r, res, "plate", {band.x, cy}, {band.right(), cy}, band.h, tint, clock, 8.0f);
    strip(r, res, "plate", {band.x, cy}, {band.right(), cy}, band.h, withA(tint, tint.a * 0.4f), clock, 8.0f, BlendMode::Additive);
}

void socle(Renderer& r, ResourceManager& res, const Rect& box) {
    const float cy = box.center().y;
    // Drawn several times its size: its pixels kept (its brass and bolts), never a blur.
    stripOf(r, load(res, "raid_mark_strips", true), "socle", {box.x, cy}, {box.right(), cy}, box.h, Color::white(), 0.0f, 1.0f, BlendMode::Alpha, false,
            0.0f);
}

// ---------------------------------------------------------------------------------------------- labels

std::vector<std::optional<Rect>> placeLabels(const std::vector<Rect>& wished, std::vector<Rect> taken, const std::vector<Rect>& panels, float screenW,
                                             float screenH, float gap) {
    std::vector<std::optional<Rect>> out;
    out.reserve(wished.size());
    for (const Rect& w : wished) {
        std::optional<Rect> at = Hud::placeWorldLabel(w, taken, panels, screenW, screenH, gap, gap);
        if (at) taken.push_back(*at);
        out.push_back(at);
    }
    return out;
}

const std::vector<std::pair<std::string, std::vector<std::string>>>& clipsUsed() {
    static const std::vector<std::pair<std::string, std::vector<std::string>>> u = {
        {"raid_mark_zones", {"wind", "field", "cracks", "acid", "stomach", "heat", "plasma", "time"}},
        {"raid_mark_motes", {"ember", "bubble", "shard", "mote", "leaf", "gear", "streak"}},
        {"raid_mark_seals", {"ring", "fill", "claw", "heart", "eye", "chain", "maw", "spiral", "seed", "knot", "star", "fist", "rib", "gear", "carapace",
                             "dial", "hand_m", "hand_h", "portal", "portal_shut", "lever_off", "lever_on", "panel"}},
        {"raid_mark_strips", {"gaze", "aim", "chain", "edge", "front", "blade", "plate", "pill", "pill_rim", "bar", "bar_fill", "socle"}},
        {"raid_mark_cones", {"cone", "wedge", "swipe"}},
    };
    return u;
}

}  // namespace cosmic::markart
