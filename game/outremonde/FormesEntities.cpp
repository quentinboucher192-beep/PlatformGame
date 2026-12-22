// L'Outremonde, étape 3: the crack, the wire and the soft earth (FormesEntities.h).

#include "game/outremonde/FormesEntities.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>

#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "game/gameplay/GameWorld.h"
#include "game/outremonde/Formes.h"
#include "game/player/Player.h"

namespace cosmic {

namespace {
constexpr const char* kSheet = "sprites/objects/outremonde_formes";
constexpr float kTile = 16.0f;

/// A frame of the sheet turned by `angle` degrees about the middle of `dst` (mechart::drawSheet draws it upright).
void drawTurned(RenderContext& ctx, const std::string& name, const Rect& dst, Color tint, const Rect& part, float angle) {
    static std::map<std::string, Rect> frames;  // read once
    if (frames.empty())
        if (auto j = ctx.res.json(std::string(kSheet) + ".json"); j && j->contains("frames") && (*j)["frames"].is_object())
            for (auto& [k, v] : (*j)["frames"].items())
                if (v.is_array() && v.size() == 4) frames[k] = {v[0].get<float>(), v[1].get<float>(), v[2].get<float>(), v[3].get<float>()};
    auto it = frames.find(name);
    TexturePtr tex = ctx.res.texture(std::string(kSheet) + ".png");
    if (it == frames.end() || !tex) return;
    const Rect src{it->second.x + part.x, it->second.y + part.y, std::min(part.w, it->second.w - part.x), std::min(part.h, it->second.h - part.y)};
    ctx.r.drawWorldTexture(*tex, &src, dst, tint, BlendMode::Alpha, false, angle);
}
}  // namespace

// ----------------------------------------------------------------------------- crack / pipe

void CreviceEntity::init(GameWorld& w) {
    w.physics().add(box, ColliderKind::Solid, ColliderTag::MiniPass, this);
    look_ = mechart::lookNear(w, box);
}

void CreviceEntity::render(RenderContext& ctx) {
    // Its length in tiles of 16 px, each a variant; a crack keeps the tone of the rock around it, a pipe its metal.
    // The art runs left to right: turned a quarter for a passage that goes up.
    const bool up = upright(), pipe = tube();
    const uint32_t seed = mechart::seedOf(id());
    const Color tint = pipe ? mechart::metal(look_, {226, 226, 236, 255}) : Color::white();
    const char* base = pipe ? "tube" : "crack";
    const int variants = pipe ? 2 : 3;
    const float len = up ? box.h : box.w, thick = up ? box.w : box.h;
    int i = 0;
    for (float s = 0.0f; s < len - 0.01f; s += kTile, ++i) {
        const float l = std::min(kTile, len - s);
        const Rect part{0.0f, 0.0f, l, kTile};
        const std::string name = mechart::variant(base, variants, seed + static_cast<uint32_t>(i) * 7U);
        if (!up) {
            mechart::drawSheet(ctx, kSheet, name, {box.x + s, box.y, l, thick}, tint, &part);
            continue;
        }
        // A quarter turn about the cell's centre: the frame drawn lying, in a rect of the turned size.
        const Vec2 c{box.x + thick * 0.5f, box.y + s + l * 0.5f};
        drawTurned(ctx, name, {c.x - l * 0.5f, c.y - thick * 0.5f, l, thick}, tint, part, 90.0f);
    }
    // Something moves in it: dust in a crack, a draught in a pipe (one mote that travels its length).
    const float t = ctx.time * (pipe ? 1.6f : 0.7f) + static_cast<float>(seed % 97U) * 0.13f;
    const float k = t - std::floor(t);
    const int frame = static_cast<int>(ctx.time * 8.0f + static_cast<float>(seed % 4U)) & 3;
    const std::string mote = std::string(pipe ? "tube_air" : "crack_dust") + std::to_string(frame);
    const float span = std::max(0.0f, len - kTile);
    const Rect at = up ? Rect{box.x + (thick - kTile) * 0.5f, box.y + span * k, kTile, kTile} : Rect{box.x + span * k, box.y + (thick - kTile) * 0.5f, kTile, kTile};
    if (len >= kTile) mechart::drawSheet(ctx, kSheet, mote, at, Color{255, 255, 255, 200});
}

// ----------------------------------------------------------------------------- wire

void WireEntity::init(GameWorld& w) {
    collider_ = w.physics().add({box.x, box.y, box.w, std::max(4.0f, box.h)}, ColliderKind::OneWay, ColliderTag::LightOnly, this);
}

void WireEntity::fixedUpdate(GameWorld& w, float dt) {
    bool on = false;
    w.forEachPlayer([&](Player& p) {
        if (p.grounded() && p.groundCollider() == collider_) on = true, sagX_ = p.box.center().x;
    });
    sag_ = std::clamp(sag_ + (on ? dt : -dt) * 8.0f, 0.0f, 1.0f);  // display only
}

void WireEntity::render(RenderContext& ctx) {
    // Its line on the top edge (where she walks), a post at each end; it gives a pixel under her feet.
    const uint32_t seed = mechart::seedOf(id());
    int i = 0;
    for (float x = box.x; x < box.right() - 0.01f; x += kTile, ++i) {
        const float w = std::min(kTile, box.right() - x);
        const Rect part{0.0f, 0.0f, w, 8.0f};
        const float under = sag_ > 0.0f && std::abs(x + w * 0.5f - sagX_) < kTile ? std::round(sag_) : 0.0f;
        mechart::drawSheet(ctx, kSheet, mechart::variant("wire", 4, seed + static_cast<uint32_t>(i) * 5U), {x, box.y - 3.0f + under, w, 8.0f}, Color::white(), &part);
    }
    mechart::drawSheet(ctx, kSheet, "wire_post", {box.x - 4.0f, box.y - 4.0f, 8.0f, 16.0f});
    mechart::drawSheet(ctx, kSheet, "wire_post", {box.right() - 4.0f, box.y - 4.0f, 8.0f, 16.0f});
}

// ----------------------------------------------------------------------------- soft earth

void SoftEarthEntity::init(GameWorld& w) {
    cols_ = std::max(1, static_cast<int>(std::ceil(box.w / kCell - 0.01f)));
    rows_ = std::max(1, static_cast<int>(std::ceil(box.h / kCell - 0.01f)));
    cells_.assign(static_cast<size_t>(cols_ * rows_), {});
    for (int cy = 0; cy < rows_; ++cy)
        for (int cx = 0; cx < cols_; ++cx)
            cells_[static_cast<size_t>(cy * cols_ + cx)].collider = w.physics().add(cellRect(cx, cy), ColliderKind::Solid, ColliderTag::Soft, this);
}

void SoftEarthEntity::fixedUpdate(GameWorld& w, float dt) {
    for (Cell& c : cells_)
        if (c.dug) c.fresh += dt;
    w.forEachPlayer([&](Player& p) {
        if (p.forme() != outremonde::Forme::Foreuse || !p.alive()) return;
        // Touching it is enough to be carried: she goes in from a floor, a wall or a ceiling of earth.
        if (!p.box.expanded(1.0f).intersects(box)) return;
        p.markInEarth();
        const int x0 = std::max(0, static_cast<int>(std::floor((p.box.x - box.x) / kCell)));
        const int x1 = std::min(cols_ - 1, static_cast<int>(std::floor((p.box.right() - 0.01f - box.x) / kCell)));
        const int y0 = std::max(0, static_cast<int>(std::floor((p.box.y - box.y) / kCell)));
        const int y1 = std::min(rows_ - 1, static_cast<int>(std::floor((p.box.bottom() - 0.01f - box.y) / kCell)));
        for (int cy = y0; cy <= y1; ++cy)
            for (int cx = x0; cx <= x1; ++cx) {
                Cell& c = cells_[static_cast<size_t>(cy * cols_ + cx)];
                if (c.dug || !cellRect(cx, cy).intersects(p.box)) continue;
                c.dug = true;
                ++dug_;
                w.physics().setEnabled(c.collider, false);
                w.particles().emit("crumble_debris", cellRect(cx, cy).center(), 0.5f);
                if (dug_ % 3 == 1) w.playSound("sounds/crumble.wav", cellRect(cx, cy).center(), 0.35f, 1.5f);
            }
    });
}

void SoftEarthEntity::render(RenderContext& ctx) {
    const uint32_t seed = mechart::seedOf(id());
    for (int cy = 0; cy < rows_; ++cy)
        for (int cx = 0; cx < cols_; ++cx) {
            const Cell& c = cells_[static_cast<size_t>(cy * cols_ + cx)];
            const Rect r = cellRect(cx, cy);
            const Rect part{0.0f, 0.0f, r.w, r.h};
            const uint32_t k = seed + static_cast<uint32_t>(cx) * 7U + static_cast<uint32_t>(cy) * 13U;
            const bool dug = c.dug && !ctx.editor;
            mechart::drawSheet(ctx, kSheet, mechart::variant(dug ? "earth_dug" : "earth", dug ? 2 : 3, k), r, Color::white(), &part);
            if (dug && c.fresh < 0.4f)  // crumbs fall from a cell just dug
                mechart::drawSheet(ctx, kSheet, "earth_fall" + std::to_string(std::min(3, static_cast<int>(c.fresh * 10.0f))), r, Color::white(), &part);
        }
}

namespace outremonde {
void declarerFormes(std::map<std::string, EntityFactory::Creator>& registry) {
    registry["crevice"] = [](const LevelObject& o) -> std::unique_ptr<LevelEntity> { return std::make_unique<CreviceEntity>(o); };
    registry["wire"] = [](const LevelObject& o) -> std::unique_ptr<LevelEntity> { return std::make_unique<WireEntity>(o); };
    registry["soft_earth"] = [](const LevelObject& o) -> std::unique_ptr<LevelEntity> { return std::make_unique<SoftEarthEntity>(o); };
}
}  // namespace outremonde

}  // namespace cosmic
