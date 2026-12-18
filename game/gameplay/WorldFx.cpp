// Lot D of the textures: the game world's effects drawn as textures (game/gameplay/WorldFx.h). Display only: every
// shape is a frame of a sheet made by tools/assetgen/characters/world_fx.py.

#include "game/gameplay/WorldFx.h"

#include <algorithm>
#include <cmath>

#include "engine/rendering/Parallax.h"
#include "engine/resources/ResourceManager.h"
#include "game/gameplay/Entity.h"

namespace cosmic {

namespace {

struct SheetInfo {
    const char* path;
    bool soft;  // drawn with linear filtering (white frames, soft edges); else its pixels (pixel art)
};
constexpr SheetInfo kSheets[] = {
    {"animations/revive_fx.json", true},  {"animations/object_fx.json", true}, {"animations/level_parts.json", false},
    {"animations/level_parts_tall.json", false}, {"animations/crypt_altar.json", false}, {"animations/bip.json", true},
};
static_assert(sizeof(kSheets) / sizeof(kSheets[0]) == static_cast<size_t>(WorldFx::Sheet::Count));

constexpr float kFrame = 64.0f;   // revive_fx's frames
constexpr float kRing = 26.0f;    // the ring of `ring` and `fill` (of 32)
constexpr float kAnchor = 30.0f;  // the outer brackets of `anchor` (of 32)
constexpr float kAside = 25.0f;   // the ring of `aside` (of 32)

float degOf(Vec2 d) { return std::atan2(d.y, d.x) * 57.29578f; }

Color alphaOf(Color c, float a) { return {c.r, c.g, c.b, static_cast<uint8_t>(std::clamp(a, 0.0f, 255.0f))}; }

/// A colour brought toward white (a soul's heart, its brightest motes).
Color paler(Color c, float k) {
    auto m = [&](uint8_t v) { return static_cast<uint8_t>(std::clamp(static_cast<float>(v) + (255.0f - static_cast<float>(v)) * k, 0.0f, 255.0f)); };
    return {m(c.r), m(c.g), m(c.b), c.a};
}

float frac(float x) { return x - std::floor(x); }

}  // namespace

WorldFx::WorldFx(RenderContext& ctx) : r_(ctx.r), res_(ctx.res), time_(ctx.time) {}

WorldFx::WorldFx(Renderer& r, ResourceManager& res, float time) : r_(r), res_(res), time_(time) {}

const AnimationSet* WorldFx::sheet(Sheet s, const Texture*& tex) {
    const size_t i = static_cast<size_t>(s);
    if (i >= sheets_.size()) return nullptr;
    Loaded& l = sheets_[i];
    if (!l.looked) {
        l.looked = true;
        l.set = res_.animation(kSheets[i].path);
        if (l.set) l.tex = kSheets[i].soft && !l.set->texturePath.empty() ? res_.texture(l.set->texturePath, false) : l.set->texture;
    }
    tex = l.tex.get();
    return l.set && l.tex ? l.set.get() : nullptr;
}

const AnimationClip* WorldFx::clip(Sheet s, const char* name, const AnimationSet*& set, const Texture*& tex) {
    set = sheet(s, tex);
    const AnimationClip* c = set ? set->clip(name) : nullptr;
    return c && c->frameCount() > 0 ? c : nullptr;
}

int WorldFx::frames(Sheet s, const char* name) {
    const AnimationSet* set = nullptr;
    const Texture* tex = nullptr;
    const AnimationClip* c = clip(s, name, set, tex);
    return c ? c->frameCount() : 0;
}

int WorldFx::frameAt(Sheet s, const char* name, float fps, float offset) {
    const int n = std::max(1, frames(s, name));
    const int k = static_cast<int>(std::floor(std::max(0.0f, time_ + offset) * fps));
    return k % n;
}

void WorldFx::sprite(Sheet s, const char* name, int frame, Vec2 center, Vec2 size, Color tint, BlendMode blend, float angleDeg, bool flipX) {
    const AnimationSet* set = nullptr;
    const Texture* tex = nullptr;
    const AnimationClip* c = tint.a == 0 || size.x <= 0.0f || size.y <= 0.0f ? nullptr : clip(s, name, set, tex);
    if (!c) return;
    const int n = c->frameCount();
    const Rect src = set->frameRect(*c, ((frame % n) + n) % n);
    r_.drawWorldTexture(*tex, &src, Rect::fromCenter(center, size), tint, blend, flipX, angleDeg);
}

void WorldFx::tiled(Sheet s, const char* name, int frame, Vec2 a, Vec2 b, float width, Color tint, float scroll, BlendMode blend, float fadeEnds) {
    const AnimationSet* set = nullptr;
    const Texture* tex = nullptr;
    const Vec2 d = b - a;
    const float len = d.length();
    const AnimationClip* c = tint.a == 0 || len < 0.5f || width <= 0.5f ? nullptr : clip(s, name, set, tex);
    if (!c) return;
    const int n = c->frameCount();
    Rect src = set->frameRect(*c, ((frame % n) + n) % n);
    src.x += 0.5f;  // repeated along x: the filtering stays inside the frame (no seam between tiles)
    src.w -= 1.0f;
    const Vec2 u = d / len;
    const float ang = degOf(u);
    const float tile = width;
    float m = std::fmod(scroll, tile);
    if (m < 0.0f) m += tile;
    // Pieces cut at each tile's edge and, over its two ends, in short slices fading (its ends soft, never a hard cut).
    std::vector<float> cuts{0.0f, len};
    for (float t = m - tile; t < len; t += tile)
        if (t > 0.0f) cuts.push_back(t);
    const float fe = std::min(fadeEnds, len * 0.5f);
    if (fe > 0.5f) {
        constexpr int kSlices = 6;
        for (int i = 1; i <= kSlices; ++i) {
            cuts.push_back(fe * static_cast<float>(i) / kSlices);
            cuts.push_back(len - fe * static_cast<float>(i) / kSlices);
        }
    }
    std::sort(cuts.begin(), cuts.end());
    for (size_t i = 0; i + 1 < cuts.size(); ++i) {
        const float from = std::clamp(cuts[i], 0.0f, len), to = std::clamp(cuts[i + 1], 0.0f, len);
        if (to - from < 0.05f) continue;
        const float mid = (from + to) * 0.5f;
        const float start = std::floor((mid - m) / tile) * tile + m;  // the tile this piece is in
        const float u0 = std::clamp((from - start) / tile, 0.0f, 1.0f), u1 = std::clamp((to - start) / tile, 0.0f, 1.0f);
        float k = 1.0f;
        if (fe > 0.5f) k = std::min({1.0f, mid / fe, (len - mid) / fe});
        Rect p = src;
        p.x = src.x + src.w * u0;
        p.w = std::max(0.01f, src.w * (u1 - u0));
        r_.drawWorldTexture(*tex, &p, Rect::fromCenter(a + u * mid, {to - from + 0.25f, width}), alphaOf(tint, static_cast<float>(tint.a) * k), blend,
                            false, ang);
    }
}

void WorldFx::stretched(Sheet s, const char* name, int frame, Vec2 tail, Vec2 head, float width, Color tint, BlendMode blend) {
    const Vec2 d = head - tail;
    const float len = d.length();
    if (len < 0.5f) return;
    sprite(s, name, frame, (tail + head) * 0.5f, {len, width}, tint, blend, degOf(d));
}

void WorldFx::bar(Vec2 a, Vec2 b, float thick, Color tint, BlendMode blend) {
    // The capsule spans the frame's width (but its soft last pixels) and 13 of its 64 rows.
    const float len = (b - a).length();
    if (len < 0.25f || thick <= 0.0f) return;
    sprite(Sheet::Objects, "bar", 0, (a + b) * 0.5f, {len * 64.0f / 63.0f, thick * 64.0f / 13.0f}, tint, blend, degOf(b - a));
}

void WorldFx::dot(Vec2 c, float r, Color tint, BlendMode blend) {
    // The orb is solid to 18 px of its 32 and fades to 24: about 20 px of radius.
    if (r <= 0.0f) return;
    const float side = 2.0f * r * 32.0f / 20.0f;
    sprite(Sheet::Objects, "orb", 0, c, {side, side}, tint, blend);
}

void WorldFx::zone(const Rect& r, Color tint, BlendMode blend) {
    // Its corners 16 px of the 64-px frame, drawn at half size (8 world px).
    nineSlice(Sheet::Objects, "zone", 0, r.expanded(2.0f), 16.0f, 0.5f, tint, blend);
}

bool WorldFx::frameOf(Sheet s, const char* name, int frame, const Texture*& tex, Rect& src) {
    const AnimationSet* set = nullptr;
    tex = nullptr;
    const AnimationClip* c = clip(s, name, set, tex);
    if (!c) return false;
    const int n = c->frameCount();
    src = set->frameRect(*c, ((frame % n) + n) % n);
    return true;
}

void WorldFx::blit(Sheet s, const char* name, int frame, const Rect& dst, Color tint, BlendMode blend, const Rect* sub, float angleDeg,
                   const Vec2* pivot) {
    const Texture* tex = nullptr;
    Rect src;
    if (tint.a == 0 || dst.w <= 0.0f || dst.h <= 0.0f || !frameOf(s, name, frame, tex, src)) return;
    if (sub) src = {src.x + sub->x, src.y + sub->y, sub->w, sub->h};
    r_.drawWorldTexture(*tex, &src, dst, tint, blend, false, angleDeg, pivot);
}

void WorldFx::strip(Sheet s, const char* name, int frame, const Rect& sub, const Rect& dst, float tileW, float scroll, Color tint, BlendMode blend) {
    const Texture* tex = nullptr;
    Rect src;
    if (tint.a == 0 || dst.w <= 0.0f || dst.h <= 0.0f || tileW <= 0.5f || !frameOf(s, name, frame, tex, src)) return;
    float m = std::fmod(scroll, tileW);
    if (m < 0.0f) m += tileW;
    for (float x = dst.x + m - tileW; x < dst.right(); x += tileW) {
        const float x0 = std::max(x, dst.x), x1 = std::min(x + tileW, dst.right());
        if (x1 - x0 < 0.01f) continue;
        const Rect p{src.x + sub.x + sub.w * (x0 - x) / tileW, src.y + sub.y, sub.w * (x1 - x0) / tileW, sub.h};
        r_.drawWorldTexture(*tex, &p, {x0, dst.y, x1 - x0, dst.h}, tint, blend);
    }
}

void WorldFx::row(Sheet s, const char* left, const char* mid, const char* right, const Rect& dst, float tile, Color tint, int seed, BlendMode blend) {
    const Texture* tex = nullptr;
    Rect src;
    if (dst.w <= 0.0f || dst.h <= 0.0f || tile <= 0.5f || !frameOf(s, mid, 0, tex, src)) return;
    if (dst.w < tile * 2.0f - 0.01f) {
        blit(s, mid, seed, dst, tint, blend);
        return;
    }
    blit(s, left, 0, {dst.x, dst.y, tile, dst.h}, tint, blend);
    int k = seed;
    for (float x = dst.x + tile; x < dst.right() - tile - 0.01f; x += tile, ++k) {
        const float w = std::min(tile, dst.right() - tile - x);
        const Rect part{0.0f, 0.0f, src.w * w / tile, src.h};
        blit(s, mid, k, {x, dst.y, w, dst.h}, tint, blend, &part);
    }
    blit(s, right, 0, {dst.right() - tile, dst.y, tile, dst.h}, tint, blend);
}

void WorldFx::nineSlice(Sheet s, const char* name, int frame, const Rect& dst, float border, float scale, Color tint, BlendMode blend) {
    const Texture* tex = nullptr;
    Rect src;
    if (tint.a == 0 || dst.w <= 0.0f || dst.h <= 0.0f || !frameOf(s, name, frame, tex, src)) return;
    const float b = std::min(border, std::min(src.w, src.h) * 0.5f);
    const float bw = std::min(b * scale, dst.w * 0.5f), bh = std::min(b * scale, dst.h * 0.5f);
    const float sx[4] = {src.x, src.x + b, src.right() - b, src.right()};
    const float sy[4] = {src.y, src.y + b, src.bottom() - b, src.bottom()};
    const float dx[4] = {dst.x, dst.x + bw, dst.right() - bw, dst.right()};
    const float dy[4] = {dst.y, dst.y + bh, dst.bottom() - bh, dst.bottom()};
    for (int j = 0; j < 3; ++j)
        for (int i = 0; i < 3; ++i) {
            if (dx[i + 1] - dx[i] < 0.01f || dy[j + 1] - dy[j] < 0.01f) continue;
            const Rect sr{sx[i], sy[j], sx[i + 1] - sx[i], sy[j + 1] - sy[j]};
            r_.drawWorldTexture(*tex, &sr, {dx[i], dy[j], dx[i + 1] - dx[i], dy[j + 1] - dy[j]}, tint, blend);
        }
}

// ------------------------------------------------------------------------------------------------ the revivals

namespace revive {

void drawSoul(WorldFx& fx, const Soul& s, LightMap* lights) {
    using S = WorldFx::Sheet;
    const float t = fx.time();
    const float seed = static_cast<float>(s.seed);
    const float a = s.canRevive ? 1.0f : 0.42f;
    const Color c = s.color;
    // Its mark on the ground (a circle of runes lying flat, turning), once it waits there: where to revive it.
    if (s.canRevive && s.settled) {
        const float pulse = 0.5f + 0.5f * std::sin(t * 4.0f + seed);
        const float side = 2.0f * 18.0f * 32.0f / kAnchor;  // its brackets 36 px across, as the mark of old
        const Vec2 at = s.ground + Vec2{0.0f, -1.5f};
        fx.renderer().drawWorldGlow(at + Vec2{0.0f, -1.0f}, 18.0f, alphaOf(c, 60.0f + 30.0f * pulse));
        fx.sprite(S::Revive, "anchor", fx.frameAt(S::Revive, "anchor", 6.0f, seed * 0.13f), at, {side, side * 0.32f}, alphaOf(c, 150.0f + 90.0f * pulse),
                  BlendMode::Additive);
    }
    // The soul: a flame of its colour, its heart pale; a soft light round it.
    const float flame = 36.0f;  // its frame (the flame 27 px tall in 64): about 15 world px
    const Vec2 body = s.at + Vec2{0.0f, -flame * (40.0f - 32.0f) / kFrame};  // the flame's body (row 40 of 64) on its centre
    fx.renderer().drawWorldGlow(s.at, 16.0f, alphaOf(c, 110.0f * a));
    fx.sprite(S::Revive, "soul", fx.frameAt(S::Revive, "soul", 10.0f, seed * 0.37f), body, {flame, flame}, alphaOf(c, 235.0f * a), BlendMode::Additive);
    fx.sprite(S::Revive, "soul_core", 0, body, {flame, flame}, Color{255, 255, 255, static_cast<uint8_t>(220.0f * a)}, BlendMode::Additive);
    if (lights) lights->add(s.at, 60.0f, c);
    // Motes of soul rising from it, each its own pace.
    for (int i = 0; i < 3; ++i) {
        const float k = frac(t * (0.55f + 0.12f * static_cast<float>(i)) + static_cast<float>(i) * 0.37f + seed * 0.21f);
        const float x = std::sin((k * 3.0f + static_cast<float>(i) * 2.1f + seed) * 2.0f) * 6.0f;
        const Vec2 p = s.at + Vec2{x, 4.0f - 26.0f * k};
        const float fade = std::sin(k * 3.1415926f);
        fx.sprite(S::Revive, "mote", i, p, {9.0f, 9.0f}, alphaOf(paler(c, 0.4f), 210.0f * fade * a), BlendMode::Additive);
    }
    if (!s.canRevive) return;
    // The seal: its ring of runes, its fill clockwise from the top (24 steps) as the revival goes.
    const float r = 12.0f;
    const float side = 2.0f * r * 32.0f / kRing;
    fx.sprite(S::Revive, "ring", 0, s.at, {side, side}, alphaOf(c, s.progress > 0.0f ? 200.0f : 120.0f), BlendMode::Additive,
              s.progress > 0.0f ? std::fmod(t * 50.0f, 360.0f) : 0.0f);
    if (s.progress > 0.0f) {
        const int n = std::max(1, fx.frames(S::Revive, "fill"));
        const int f = std::clamp(static_cast<int>(std::ceil(std::clamp(s.progress, 0.0f, 1.0f) * static_cast<float>(n))) - 1, 0, n - 1);
        fx.sprite(S::Revive, "fill", f, s.at, {side, side}, Color{255, 222, 140, 255}, BlendMode::Additive);
        fx.sprite(S::Revive, "fill", f, s.at, {side, side}, Color{255, 240, 200, 120}, BlendMode::Alpha);
    }
}

void drawGlide(WorldFx& fx, Vec2 from, Vec2 at, Color c, float k) {
    if ((at - from).lengthSq() < 4.0f) return;
    const float fade = 1.0f - std::clamp(k, 0.0f, 1.0f) * 0.5f;
    fx.stretched(WorldFx::Sheet::Revive, "glide", 0, from, at, 14.0f, alphaOf(c, 170.0f * fade));
    fx.tiled(WorldFx::Sheet::Revive, "strand", fx.frameAt(WorldFx::Sheet::Revive, "strand", 8.0f), from, at, 10.0f, alphaOf(c, 90.0f * fade),
             fx.time() * 60.0f, BlendMode::Additive, 12.0f);
}

void drawStrand(WorldFx& fx, Vec2 hand, Vec2 soul, Color c, float progress) {
    using S = WorldFx::Sheet;
    const Vec2 d = soul - hand;
    const float len = d.length();
    if (len < 2.0f) return;
    const float k = std::clamp(progress, 0.0f, 1.0f);
    // Its twist turning, its pattern running toward the soul: the ally's soul flowing into it.
    fx.tiled(S::Revive, "strand", fx.frameAt(S::Revive, "strand", 8.0f), hand, soul, 16.0f, alphaOf(c, 150.0f + 90.0f * k), fx.time() * 48.0f,
             BlendMode::Additive, 6.0f);
    fx.tiled(S::Revive, "strand", fx.frameAt(S::Revive, "strand", 8.0f, 0.25f), hand, soul, 9.0f, Color{255, 255, 255, static_cast<uint8_t>(60 + 80 * k)},
             fx.time() * 48.0f, BlendMode::Additive, 6.0f);
    // Motes running along it to the soul, more as the revival goes.
    const int motes = 2 + static_cast<int>(3.0f * k);
    const Vec2 u = d / len;
    for (int i = 0; i < motes; ++i) {
        const float q = frac(fx.time() * 0.9f + static_cast<float>(i) / static_cast<float>(motes));
        const Vec2 p = hand + u * (len * q) + Vec2{-u.y, u.x} * (std::sin(q * 9.0f + static_cast<float>(i)) * 2.0f);
        fx.sprite(S::Revive, "mote", i, p, {8.0f, 8.0f}, alphaOf(paler(c, 0.5f), 230.0f * std::sin(q * 3.1415926f)), BlendMode::Additive);
    }
    fx.renderer().drawWorldGlow(hand, 7.0f, alphaOf(c, 130.0f));
}

void drawAside(WorldFx& fx, Vec2 center, Color c, float pulse) {
    using S = WorldFx::Sheet;
    const float r = 26.0f + 2.0f * pulse;
    const float side = 2.0f * r * 32.0f / kAside;
    fx.renderer().drawWorldGlow(center, 34.0f, alphaOf(c, 55.0f + 45.0f * pulse));
    fx.sprite(S::Revive, "aside", 0, center, {side, side}, alphaOf(c, 170.0f + 40.0f * pulse), BlendMode::Additive, std::fmod(fx.time() * 40.0f, 360.0f));
}

}  // namespace revive

const std::vector<std::pair<std::string, std::vector<std::pair<std::string, int>>>>& worldFxClipsUsed() {
    static const std::vector<std::pair<std::string, std::vector<std::pair<std::string, int>>>> v = {
        {"animations/revive_fx.json",
         {{"soul", 8}, {"soul_core", 1}, {"strand", 4}, {"ring", 1}, {"fill", 24}, {"anchor", 4}, {"mote", 3}, {"aside", 1}, {"glide", 1}}},
        {"animations/object_fx.json",
         {{"bubble", 1}, {"bubble_shine", 1}, {"pop", 4}, {"nova", 1}, {"frost_ring", 1}, {"orb", 1}, {"blade", 1}, {"rope", 4}, {"shackle", 1},
          {"bar", 1}, {"star", 1}, {"zone", 1}, {"sleep_z", 1}}},
        {"animations/level_parts.json",
         {{"ember_l", 1}, {"ember_m", 2}, {"ember_r", 1}, {"ember_seam", 4}, {"ember_flame", 4}, {"belt", 1}, {"roller", 1}, {"lamp", 2},
          {"press_lamp", 2}, {"needle", 1}, {"ice", 1}}},
        {"animations/level_parts_tall.json", {{"housing_l", 1}, {"housing_m", 1}, {"housing_r", 1}, {"cylinder", 1}}},
        {"animations/crypt_altar.json", {{"altar", 1}, {"runes", 3}, {"eyes", 1}, {"candle", 1}, {"valve", 1}}},
        {"animations/bip.json", {{"bip", 1}, {"bip_blink", 1}}},
        // The cosmetics (ui/screens/CosmeticFx.cpp) read frame k of this row at x = 64 k: their order is checked too.
        {"animations/cosmetic_soft.json", {{"dot", 1}, {"line", 1}, {"star", 1}}},
        {"animations/cosmetic_rings_soft.json", {{"ring_0", 1}, {"ring_1", 1}, {"ring_2", 1}, {"ring_3", 1}, {"ring_4", 1}, {"ring_5", 1}}},
        // 2.164: the companions (ui/widgets/CompanionView.cpp).
        {"animations/companion_lumi.json", {{"glow", 1}, {"core", 1}, {"ink", 1}}},
        {"animations/companion_sylvanox.json", {{"glow", 12}, {"core", 12}, {"ink", 12}}},
        {"animations/companion_pyralis.json", {{"glow", 12}, {"core", 12}, {"ink", 12}}},
        {"animations/companion_glacior.json", {{"glow", 12}, {"core", 12}, {"ink", 12}}},
        {"animations/companion_aethra.json", {{"glow", 12}, {"core", 12}, {"ink", 12}}},
        {"animations/companion_noyau.json", {{"glow", 1}, {"core", 1}, {"ink", 1}, {"spin", 1}}},
        {"animations/companion_drakonys.json", {{"glow", 12}, {"core", 12}, {"ink", 12}}},
        {"animations/companion_confins.json", {{"glow", 1}, {"core", 1}, {"ink", 1}, {"spin", 12}}},
        // 2.168: the mirage, won at an « Œuf mystère » event; the mark of its egg.
        {"animations/companion_mirage.json", {{"glow", 12}, {"core", 12}, {"ink", 12}, {"spin", 1}, {"egg_glyph", 1}}},
        {"animations/companion_parts.json",
         {{"eyes_open", 1},   {"eyes_shut", 1},     {"eyes_happy", 1}, {"eyes_sad", 1}, {"eyes_open_big", 1}, {"eyes_shut_big", 1},
          {"eyes_happy_big", 1}, {"eyes_sad_big", 1}, {"glint", 1},      {"glint_big", 1}, {"cheeks", 1},        {"mouth_idle", 1},
          {"mouth_smile", 1}, {"mouth_sad", 1},     {"crest2", 6},     {"crest3", 6},   {"crest5", 6},         {"leaves2", 6},
          {"leaves3", 6},     {"leaves5", 6},       {"rays8", 1},      {"rays10", 1},   {"ring", 1},           {"orb", 1},
          {"sparkle", 1},     {"star4", 1},         {"leaf", 1},       {"egg", 1},      {"egg_spots", 1},      {"egg_shine", 1},
          {"egg_crack", 5}}},
    };
    return v;
}

}  // namespace cosmic
