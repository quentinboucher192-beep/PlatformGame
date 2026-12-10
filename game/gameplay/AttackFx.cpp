// 2.128: the marks of the bosses' attacks drawn as textures (game/gameplay/AttackFx.h). Display
// only: every shape is a frame of a sheet made by tools/assetgen/characters/attack_fx.py.

#include "game/gameplay/AttackFx.h"

#include <algorithm>
#include <cmath>

#include "engine/resources/ResourceManager.h"
#include "game/gameplay/Entity.h"

namespace cosmic {

namespace {

constexpr const char* kSoftNames[] = {"puff",  "wisp", "halo",   "mark",       "streak", "beam", "chevron", "dash",
                                      "spark", "crack", "reticle", "swirl",    "glyph",  "runecircle", "flake", "fog",
                                      "veil",  "trail", "lane",    "pool",     "shield", "arc"};
static_assert(sizeof(kSoftNames) / sizeof(kSoftNames[0]) == static_cast<size_t>(AttackFx::Soft::Count));

constexpr float kFrame = 64.0f;          // the soft frames
constexpr float kHaloRadius = 22.0f;     // the ring of `halo` (of 32)
constexpr float kHaloSigma[4] = {1.0f, 2.0f, 3.2f, 4.8f};
constexpr float kArcRadius = 26.0f;      // `arc` and `shield` (of 32)
constexpr float kMarkRadius = 27.0f;     // the rim of `mark` (of 32)

float degOf(Vec2 d) { return std::atan2(d.y, d.x) * 57.29578f; }

}  // namespace

AttackFx::AttackFx(RenderContext& ctx) : r_(ctx.r), res_(ctx.res), time_(ctx.time) {}

AttackFx::AttackFx(Renderer& r, ResourceManager& res, float time) : r_(r), res_(res), time_(time) {}

// ------------------------------------------------------------------ soft sprites

bool AttackFx::softReady() {
    if (!softLooked_) {
        softLooked_ = true;
        soft_ = res_.animation("animations/attack_soft.json");
        // Soft edges: the same sheet with linear filtering (the animation keeps its own, pixel art).
        if (soft_ && !soft_->texturePath.empty()) softTex_ = res_.texture(soft_->texturePath, false);
    }
    return soft_ && softTex_;
}

const AnimationClip* AttackFx::softClip(Soft s) {
    if (!softReady()) return nullptr;
    SoftClip& c = softClips_[static_cast<size_t>(s)];
    if (!c.looked) {
        c.looked = true;
        c.clip = soft_->clip(kSoftNames[static_cast<size_t>(s)]);
    }
    return c.clip;
}

bool AttackFx::softSrc(Soft s, int frame, Rect& src) {
    const AnimationClip* c = softClip(s);
    if (!c || c->frameCount() == 0) return false;
    const int n = c->frameCount();
    src = soft_->frameRect(*c, ((frame % n) + n) % n);
    return true;
}

bool AttackFx::softFrame(Soft s, int frame, const Texture*& tex, Rect& src) {
    if (!softSrc(s, frame, src)) return false;
    tex = softTex_.get();
    return tex != nullptr;
}

int AttackFx::frameAt(Soft s, float fps, float offset) {
    const AnimationClip* c = softClip(s);
    const int n = c ? std::max(1, c->frameCount()) : 1;
    return static_cast<int>(std::floor((time_ + offset) * fps)) % n;
}

void AttackFx::soft(Soft s, int frame, Vec2 center, Vec2 size, Color tint, BlendMode blend, float angleDeg, bool flipX) {
    Rect src;
    if (tint.a == 0 || size.x <= 0.0f || size.y <= 0.0f || !softSrc(s, frame, src)) return;
    r_.drawWorldTexture(*softTex_, &src, Rect::fromCenter(center, size), tint, blend, flipX, angleDeg);
}

void AttackFx::streak(Vec2 a, Vec2 b, float width, Color c, BlendMode blend) {
    Rect src;
    const Vec2 d = b - a;
    const float len = d.length();
    if (c.a == 0 || len < 0.5f || width <= 0.0f || !softSrc(Soft::Streak, 0, src)) return;
    const Vec2 u = d / len;
    const float ang = degOf(u);
    // Its two caps keep their proportions (16 px of the frame), the middle stretches.
    const float cap = std::min(width * 0.25f, len * 0.5f);
    auto piece = [&](float from, float to, float sx, float sw) {
        if (to - from <= 0.01f) return;
        Rect s{src.x + sx, src.y, sw, src.h};
        const Vec2 mid = a + u * ((from + to) * 0.5f);
        r_.drawWorldTexture(*softTex_, &s, Rect::fromCenter(mid, {to - from + 0.4f, width}), c, blend, false, ang);
    };
    piece(0.0f, cap, 0.0f, 16.0f);
    piece(cap, len - cap, 16.0f, 32.0f);
    piece(len - cap, len, 48.0f, 16.0f);
}

void AttackFx::dashed(Vec2 a, Vec2 b, float width, Color c, float dash, float gap, float phase) {
    Rect src;
    const Vec2 d = b - a;
    const float len = d.length();
    if (c.a == 0 || len < 0.5f || !softSrc(Soft::Dash, 0, src)) return;
    const Vec2 u = d / len;
    const float ang = degOf(u);
    const float step = std::max(1.0f, dash + gap);
    float s0 = std::fmod(phase, step);
    if (s0 > 0.0f) s0 -= step;
    for (float s = s0; s < len; s += step) {
        const float from = std::max(0.0f, s), to = std::min(len, s + dash);
        if (to - from < 0.5f) continue;
        // The pill covers 36 px of the frame's 64.
        r_.drawWorldTexture(*softTex_, &src, Rect::fromCenter(a + u * ((from + to) * 0.5f), {(to - from) * kFrame / 36.0f, width}), c,
                            BlendMode::Additive, false, ang);
    }
}

void AttackFx::chevron(Vec2 at, Vec2 dir, float size, Color c, bool solid) {
    Rect src;
    if (c.a == 0 || !softSrc(Soft::Chevron, solid ? 1 : 0, src)) return;
    // The stroke runs 24 px along x (x 20 to 44) and spreads 40 px (y 12 to 52) in its frame.
    const Vec2 sz{size * kFrame / 24.0f, size * 1.2f * kFrame / 40.0f};
    r_.drawWorldTexture(*softTex_, &src, Rect::fromCenter(at, sz), c, BlendMode::Additive, false, degOf(dir));
}

void AttackFx::halo(Vec2 c, float r, float thick, Color col, float squash, BlendMode blend) {
    if (r <= 0.0f || col.a == 0) return;
    int best = 0;
    const float want = thick / 2.35f;  // the σ that gives this thickness at half height
    for (int k = 1; k < 4; ++k)
        if (std::abs(kHaloSigma[k] * r / kHaloRadius - want) < std::abs(kHaloSigma[best] * r / kHaloRadius - want)) best = k;
    const float side = 2.0f * r * 32.0f / kHaloRadius;
    soft(Soft::Halo, best, c, {side, side * squash}, col, blend);
}

void AttackFx::arcRing(Vec2 c, float r, float from, float span, Color col) {
    if (r <= 0.0f || span <= 0.0f || col.a == 0) return;
    const float piece = 0.2617994f;  // 15°
    const int n = std::max(1, static_cast<int>(std::floor(span / piece + 0.001f)));
    const float side = 2.0f * r * 32.0f / kArcRadius;
    for (int i = 0; i < n; ++i) {
        const float ang = from + (static_cast<float>(i) + 0.5f) * piece;
        soft(Soft::Arc, 0, c, {side, side}, col, BlendMode::Additive, ang * 57.29578f);
    }
}

void AttackFx::shieldArc(Vec2 c, float r, float angle, float span, Color col) {
    if (r <= 0.0f || span <= 0.0f || col.a == 0) return;
    const float piece = 0.6283185f;  // 36°
    const int n = std::max(1, static_cast<int>(std::ceil(span / piece - 0.05f)));
    const float side = 2.0f * r * 32.0f / kArcRadius;
    const float step = n > 1 ? (span - piece) / static_cast<float>(n - 1) : 0.0f;
    for (int i = 0; i < n; ++i) {
        const float ang = n > 1 ? angle - (span - piece) * 0.5f + step * static_cast<float>(i) : angle;
        soft(Soft::Shield, 0, c, {side, side}, col, BlendMode::Additive, ang * 57.29578f);
    }
}

void AttackFx::groundMark(int frame, Vec2 at, float half, Color c, float squash, BlendMode blend) {
    if (half <= 0.0f) return;
    const float w = 2.0f * half * 32.0f / kMarkRadius;
    soft(Soft::Mark, frame, at, {w, w * squash}, c, blend);
}

void AttackFx::column(const Rect& rc, Color c, float speed, BlendMode blend) {
    Rect src;
    const int f = frameAt(Soft::Beam, 12.0f);
    if (c.a == 0 || rc.w < 0.5f || rc.h < 0.5f || !softSrc(Soft::Beam, f, src)) return;
    src.y += 0.5f;  // tiled along y: the filtering stays inside the frame (no seam between tiles)
    src.h -= 1.0f;
    const float tile = std::max(8.0f, rc.w);  // square tiles
    const float off = speed != 0.0f ? std::fmod(time_ * speed, tile) : 0.0f;
    const Rect vis = r_.view().visibleWorld();
    for (float y = rc.y - tile + off; y < rc.bottom(); y += tile) {
        const float y0 = std::max(y, rc.y), y1 = std::min(y + tile, rc.bottom());
        if (y1 - y0 < 0.1f || y1 < vis.y || y0 > vis.bottom()) continue;
        Rect s = src;
        s.y = src.y + src.h * (y0 - y) / tile;
        s.h = src.h * (y1 - y0) / tile;
        r_.drawWorldTexture(*softTex_, &s, {rc.x, y0, rc.w, y1 - y0}, c, blend);
    }
}

void AttackFx::lane(Vec2 a, Vec2 b, float width, Color c, float scroll) {
    Rect src;
    const Vec2 d = b - a;
    const float len = d.length();
    if (c.a == 0 || len < 0.5f || width <= 0.0f || !softSrc(Soft::Lane, 0, src)) return;
    src.x += 0.5f;  // tiled along x: no seam between tiles
    src.w -= 1.0f;
    const Vec2 u = d / len;
    const float ang = degOf(u);
    const float tile = width;
    // Its pattern runs toward `b` as `scroll` grows.
    float m = std::fmod(scroll, tile);
    if (m < 0.0f) m += tile;
    const float s0 = m - tile;
    for (float s = s0; s < len; s += tile) {
        const float from = std::max(0.0f, s), to = std::min(len, s + tile);
        if (to - from < 0.1f) continue;
        Rect p = src;
        p.x = src.x + src.w * (from - s) / tile;
        p.w = src.w * (to - from) / tile;
        r_.drawWorldTexture(*softTex_, &p, Rect::fromCenter(a + u * ((from + to) * 0.5f), {to - from + 0.3f, width}), c, BlendMode::Additive,
                            false, ang);
    }
}

void AttackFx::crack(float x0, float x1, float y, float height, Color c, int seed, BlendMode blend) {
    Rect src;
    if (c.a == 0 || x1 - x0 < 0.5f || height <= 0.0f || !softSrc(Soft::Crack, 0, src)) return;
    const float tile = height;
    int k = seed;
    for (float x = x0; x < x1; x += tile, ++k) {
        const float w = std::min(tile, x1 - x);
        Rect s;
        if (!softSrc(Soft::Crack, k, s)) return;
        s.x += 0.5f;  // chained along x: no seam between frames
        s.w = (s.w - 1.0f) * w / tile;
        r_.drawWorldTexture(*softTex_, &s, {x, y - height * 0.5f, w, height}, c, blend);
    }
}

void AttackFx::puff(Vec2 at, float radius, int variant, Color c, BlendMode blend, float angleDeg) {
    // The cloud of a puff covers about 0.8 of its frame.
    const float side = radius * 2.0f / 0.8f;
    soft(Soft::Puff, variant, at, {side, side}, c, blend, angleDeg);
}

void AttackFx::trail(Vec2 tail, Vec2 head, float width, Color c, BlendMode blend) {
    const Vec2 d = head - tail;
    const float len = d.length();
    if (len < 0.5f) return;
    soft(Soft::Trail, 0, (tail + head) * 0.5f, {len * kFrame / 58.0f, width}, c, blend, degOf(d));
}

// ------------------------------------------------------------------ pixel art

const AnimationSet* AttackFx::sheet(Sheet s) {
    const size_t i = static_cast<size_t>(s);
    if (!sheetLooked_[i]) {
        sheetLooked_[i] = true;
        switch (s) {
            case Sheet::Fx: sheets_[i] = res_.animation("animations/attack_fx.json"); break;
            case Sheet::Fx32: sheets_[i] = res_.animation("animations/attack_fx32.json"); break;
            case Sheet::Press: sheets_[i] = res_.animation("animations/titan_press.json"); break;
            case Sheet::Spike: sheets_[i] = res_.animation("animations/quake_spike.json"); break;
            default: break;
        }
    }
    const AnimationSetPtr& p = sheets_[i];
    return p && p->texture ? p.get() : nullptr;
}

int AttackFx::frames(Sheet s, const char* clip) {
    const AnimationSet* set = sheet(s);
    const AnimationClip* c = set ? set->clip(clip) : nullptr;
    return c ? c->frameCount() : 0;
}

void AttackFx::sprite(Sheet s, const char* clip, int frame, Vec2 center, Vec2 size, Color tint, float angleDeg, bool flipX, BlendMode blend) {
    const AnimationSet* set = sheet(s);
    const AnimationClip* c = set ? set->clip(clip) : nullptr;
    if (!c || c->frameCount() == 0 || tint.a == 0) return;
    const int n = c->frameCount();
    const Rect src = set->frameRect(*c, ((frame % n) + n) % n);
    r_.drawWorldTexture(*set->texture, &src, Rect::fromCenter(center, size), tint, blend, flipX, angleDeg);
}

void AttackFx::spritePart(Sheet s, const char* clip, int frame, const Rect& dst, float v0, float v1, Color tint) {
    const AnimationSet* set = sheet(s);
    const AnimationClip* c = set ? set->clip(clip) : nullptr;
    if (!c || c->frameCount() == 0 || tint.a == 0 || v1 <= v0) return;
    const int n = c->frameCount();
    Rect src = set->frameRect(*c, ((frame % n) + n) % n);
    src.y += src.h * v0;
    src.h *= (v1 - v0);
    r_.drawWorldTexture(*set->texture, &src, dst, tint);
}

void AttackFx::stripes(float x0, float x1, float y, float h, Color tint) {
    const AnimationSet* set = sheet(Sheet::Fx);
    const AnimationClip* c = set ? set->clip("stripes") : nullptr;
    if (!c || x1 - x0 < 0.5f || h <= 0.0f || tint.a == 0) return;
    const Rect src = set->frameRect(*c, 0);
    // Rows 0-5 of the tile, 16 px wide: a tile every 16 world px.
    for (float x = x0; x < x1; x += 16.0f) {
        const float w = std::min(16.0f, x1 - x);
        Rect s{src.x, src.y, w, 6.0f};
        r_.drawWorldTexture(*set->texture, &s, {x, y - h, w, h}, tint);
    }
}

void AttackFx::number(const std::string& text, Vec2 at, float px, Color c) {
    const AnimationSet* set = sheet(Sheet::Fx);
    const AnimationClip* clip = set ? set->clip("digits") : nullptr;
    if (!clip || text.empty() || c.a == 0) return;
    const float w = static_cast<float>(text.size()) * 4.0f * px - px;
    const float x0 = at.x - w * 0.5f;
    for (size_t i = 0; i < text.size(); ++i) {
        const int g = text[i] == '+' ? 10 : text[i] - '0';
        if (g < 0 || g > 10 || g >= clip->frameCount()) continue;
        const Rect f = set->frameRect(*clip, g);
        // The glyph (3x5 at columns 6-8, rows 5-9) and its outline: columns 5-9, rows 4-10.
        const Rect s{f.x + 5.0f, f.y + 4.0f, 5.0f, 7.0f};
        const float cx = x0 + (static_cast<float>(i) * 4.0f + 1.5f) * px;
        r_.drawWorldTexture(*set->texture, &s, {cx - 2.5f * px, at.y - 3.5f * px, 5.0f * px, 7.0f * px}, c);
    }
}

// ------------------------------------------------------------------ the renderer alone

void dashedGlow(Renderer& r, Vec2 a, Vec2 b, Color c, float thicknessPx, float dash, float gap) {
    const TexturePtr& glow = r.glowTexture();
    const Vec2 d = b - a;
    const float len = d.length();
    if (!glow || len < 0.5f || c.a == 0) return;
    const Vec2 u = d / len;
    const float ang = degOf(u);
    const float thick = std::max(1.0f, thicknessPx) / std::max(0.05f, r.view().scale) * 2.6f;
    for (float s = 0.0f; s < len; s += std::max(1.0f, dash + gap)) {
        const float to = std::min(len, s + dash);
        r.drawWorldTexture(*glow, nullptr, Rect::fromCenter(a + u * ((s + to) * 0.5f), {(to - s) * 1.5f, thick}), c, BlendMode::Additive, false, ang);
    }
}

}  // namespace cosmic
