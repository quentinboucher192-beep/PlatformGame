#include "game/gameplay/entities/MechanicArt.h"

#include <algorithm>
#include <cmath>
#include <map>

#include "engine/core/Json.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "game/gameplay/Entity.h"
#include "game/gameplay/GameWorld.h"

namespace cosmic::mechart {

namespace {
constexpr const char* kSheet = "sprites/objects/mechanics.png";

/// The frames of the sheet (mechanics.json), read once.
const std::map<std::string, Rect>& frames(ResourceManager& res) {
    static std::map<std::string, Rect> f;
    static bool read = false;
    if (!read) {
        read = true;
        if (auto j = res.json("sprites/objects/mechanics.json"); j && j->contains("frames") && (*j)["frames"].is_object())
            for (auto& [k, v] : (*j)["frames"].items())
                if (v.is_array() && v.size() == 4)
                    f[k] = {v[0].get<float>(), v[1].get<float>(), v[2].get<float>(), v[3].get<float>()};
    }
    return f;
}

uint32_t mixBits(uint32_t h) {
    h ^= h >> 16;
    h *= 0x7feb352dU;
    h ^= h >> 15;
    h *= 0x846ca68bU;
    h ^= h >> 16;
    return h;
}
}  // namespace

uint32_t seedOf(const std::string& id) {
    uint32_t h = 2166136261U;
    for (unsigned char c : id) h = (h ^ c) * 16777619U;
    return mixBits(h);
}

std::string variant(const char* base, int count, uint32_t seed) {
    return std::string(base) + std::to_string(static_cast<int>(seed % static_cast<uint32_t>(std::max(1, count))));
}

Look lookNear(GameWorld& w, const Rect& r) {
    Look look;
    const Vec2 c = r.center();
    std::string best;
    float bestD = 1e30f;
    for (const auto& o : w.level().objects) {
        if (o.type != "solid") continue;
        const Rect& b = o.rect;
        const float dx = std::max({b.x - c.x, 0.0f, c.x - b.right()}), dy = std::max({b.y - c.y, 0.0f, c.y - b.bottom()});
        const float d = dx * dx + dy * dy;
        if (d < bestD) bestD = d, best = o.propStr("material", "ruin_stone");
    }
    if (best.empty()) best = "ruin_stone";
    auto j = w.resources().json("textures/tiles/" + best + ".json");
    if (!j) return look;
    look.tiles = w.resources().texture(jstr(*j, "texture"));
    look.tileSize = std::max(4, jget<int>(*j, "tileSize", 16));
    look.variantRow = jget<int>(*j, "variantRow", 1);
    look.variantCount = std::max(1, jget<int>(*j, "variantCount", 16));
    look.tone = colorFromJson(j->value("mapColor", Json()), look.tone);
    return look;
}

bool draw(RenderContext& ctx, const std::string& name, const Rect& dst, Color tint, float angle, bool flipX) {
    const auto& f = frames(ctx.res);
    auto it = f.find(name);
    if (it == f.end()) return false;
    TexturePtr tex = ctx.res.texture(kSheet);
    if (!tex) return false;
    ctx.r.drawWorldTexture(*tex, &it->second, dst, tint, BlendMode::Alpha, flipX, angle);
    return true;
}

namespace {
/// The frame `name` of the sheet `sheet` (its .json read once), null when either is missing.
const Rect* sheetFrame(RenderContext& ctx, const char* sheet, const std::string& name) {
    static std::map<std::string, std::map<std::string, Rect>> sheets;  // read once per sheet
    auto [at, fresh] = sheets.try_emplace(sheet);
    if (fresh)
        if (auto j = ctx.res.json(std::string(sheet) + ".json"); j && j->contains("frames") && (*j)["frames"].is_object())
            for (auto& [k, v] : (*j)["frames"].items())
                if (v.is_array() && v.size() == 4)
                    at->second[k] = {v[0].get<float>(), v[1].get<float>(), v[2].get<float>(), v[3].get<float>()};
    auto it = at->second.find(name);
    return it == at->second.end() ? nullptr : &it->second;
}
}  // namespace

bool drawSheet(RenderContext& ctx, const char* sheet, const std::string& name, const Rect& dst, Color tint, const Rect* part, bool flipY) {
    const Rect* frame = sheetFrame(ctx, sheet, name);
    if (!frame) return false;
    TexturePtr tex = ctx.res.texture(std::string(sheet) + ".png");
    if (!tex) return false;
    Rect src = *frame;
    if (part) src = {src.x + part->x, src.y + part->y, std::min(part->w, src.w - part->x), std::min(part->h, src.h - part->y)};
    ctx.r.drawWorldTexture(*tex, &src, dst, tint, BlendMode::Alpha, false, 0.0f, nullptr, flipY);
    return true;
}

bool drawSheetTurned(RenderContext& ctx, const char* sheet, const std::string& name, const Rect& dst, Color tint, float angle, bool flipX) {
    const Rect* frame = sheetFrame(ctx, sheet, name);
    if (!frame) return false;
    TexturePtr tex = ctx.res.texture(std::string(sheet) + ".png");
    if (!tex) return false;
    ctx.r.drawWorldTexture(*tex, frame, dst, tint, BlendMode::Alpha, flipX, angle);
    return true;
}

void fillMaterial(RenderContext& ctx, const Look& look, const Rect& r, uint32_t seed, Color tint) {
    if (!look.valid()) {
        tile(ctx, "panel", 3, r, seed, look.tone);  // no tiles of its own: the mechanics' panels, in its colour
        return;
    }
    const float t = static_cast<float>(look.tileSize);
    for (float y = r.y; y < r.bottom() - 0.01f; y += t)
        for (float x = r.x; x < r.right() - 0.01f; x += t) {
            const float w = std::min(t, r.right() - x), h = std::min(t, r.bottom() - y);
            const uint32_t k = mixBits(seed ^ (static_cast<uint32_t>(std::lround(x / t)) * 73856093U) ^
                                       (static_cast<uint32_t>(std::lround(y / t)) * 19349663U));
            // As the terrain does: mostly the first four variants, now and then one of the rarer ones.
            const int v = (k % 100) < 70 ? static_cast<int>(k % 4) : static_cast<int>((k >> 8) % static_cast<uint32_t>(look.variantCount));
            const Rect src{t * static_cast<float>(v), t * static_cast<float>(look.variantRow), w, h};
            ctx.r.drawWorldTexture(*look.tiles, &src, {x, y, w, h}, tint);
        }
}

void tile(RenderContext& ctx, const char* base, int count, const Rect& r, uint32_t seed, Color tint) {
    const auto& f = frames(ctx.res);
    auto first = f.find(std::string(base) + "0");
    TexturePtr tex = ctx.res.texture(kSheet);
    if (first == f.end() || !tex) return;
    const float tw = first->second.w, th = first->second.h;
    for (float y = r.y; y < r.bottom() - 0.01f; y += th)
        for (float x = r.x; x < r.right() - 0.01f; x += tw) {
            const uint32_t k = mixBits(seed ^ (static_cast<uint32_t>(std::lround((x - r.x) / tw)) * 73856093U) ^
                                       (static_cast<uint32_t>(std::lround((y - r.y) / th)) * 19349663U));
            auto it = f.find(variant(base, count, k));
            if (it == f.end()) continue;
            const float w = std::min(tw, r.right() - x), h = std::min(th, r.bottom() - y);
            const Rect src{it->second.x, it->second.y, w, h};
            ctx.r.drawWorldTexture(*tex, &src, {x, y, w, h}, tint);
        }
}

void rim(RenderContext& ctx, const Rect& r, Color tint) {
    const auto& f = frames(ctx.res);
    auto it = f.find("rim");
    TexturePtr tex = ctx.res.texture(kSheet);
    if (it == f.end() || !tex) return;
    const Rect s = it->second;
    const float c = std::min({16.0f, r.w * 0.5f, r.h * 0.5f});  // the corners, smaller on a thin block
    const float sc = 16.0f;
    // The 9 parts: corners kept, edges stretched along their length (the rivets: one every 16 of the source).
    const float xs[4] = {r.x, r.x + c, r.right() - c, r.right()};
    const float ys[4] = {r.y, r.y + c, r.bottom() - c, r.bottom()};
    const float sx[4] = {s.x, s.x + sc, s.x + s.w - sc, s.x + s.w};
    const float sy[4] = {s.y, s.y + sc, s.y + s.h - sc, s.y + s.h};
    for (int j = 0; j < 3; ++j)
        for (int i = 0; i < 3; ++i) {
            if (i == 1 && j == 1) continue;  // the middle is empty
            const Rect dst{xs[i], ys[j], xs[i + 1] - xs[i], ys[j + 1] - ys[j]};
            if (dst.w <= 0.0f || dst.h <= 0.0f) continue;
            const Rect src{sx[i], sy[j], sx[i + 1] - sx[i], sy[j + 1] - sy[j]};
            ctx.r.drawWorldTexture(*tex, &src, dst, tint);
        }
}

void gate(RenderContext& ctx, const Rect& r, uint32_t seed, Color tint) {
    const auto& f = frames(ctx.res);
    TexturePtr tex = ctx.res.texture(kSheet);
    if (!tex) return;
    auto part = [&](const std::string& name, float x, float y, float w, float h, float srcY = 0.0f) {
        auto it = f.find(name);
        if (it == f.end() || w <= 0.0f || h <= 0.0f) return;
        const Rect src{it->second.x, it->second.y + srcY, w, h};
        ctx.r.drawWorldTexture(*tex, &src, {x, y, w, h}, tint);
    };
    int col = 0;
    for (float x = r.x; x < r.right() - 0.01f; x += 16.0f, ++col) {
        const float w = std::min(16.0f, r.right() - x);
        const float top = r.h >= 32.0f ? 16.0f : 0.0f, bot = r.h >= 16.0f ? std::min(16.0f, r.h - top) : 0.0f;
        part("gate_top", x, r.y, w, top);
        for (float y = r.y + top; y < r.bottom() - bot - 0.01f; y += 16.0f) {
            const uint32_t k = mixBits(seed ^ (static_cast<uint32_t>(col) * 73856093U) ^ (static_cast<uint32_t>(std::lround(y - r.y)) * 19349663U));
            part(variant("gate_mid", 3, k), x, y, w, std::min(16.0f, r.bottom() - bot - y));
        }
        part("gate_bot", x, r.bottom() - bot, w, bot, 16.0f - bot);  // its spikes always at the bottom
    }
}

Color metal(const Look& look, Color base) { return Color::lerp(base, look.tone, 0.45f); }

}  // namespace cosmic::mechart
