// 2.177, lot 5 of the editor's mechanics (Mechanics5.h). Their rules run in fixedUpdate (simulation); their looks
// are display only.

#include "game/gameplay/entities/Mechanics5.h"

#include <algorithm>
#include <cmath>

#include "engine/core/DetMath.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/WorldFx.h"
#include "game/outremonde/Formes.h"
#include "game/gameplay/entities/Entities.h"
#include "game/gameplay/entities/Mechanics6.h"

namespace cosmic {

// ------------------------------------------------------------------------- tide

void TideEntity::init(GameWorld& w) {
    if (const LevelEntity* l = w.entity(obj_.propStr("liquid"))) base_ = l->box;
    up_ = obj_.prop<bool>("up", false);
    level_ = up_ ? std::max(0.0f, obj_.prop<float>("rise", 96.0f)) : 0.0f;
}

bool TideEntity::handleAction(GameWorld& w, const std::string& action, const Json&) {
    const bool was = up_;
    if (action == "open" || action == "on") up_ = true;
    else if (action == "close" || action == "off") up_ = false;
    else if (action == "toggle" || action == "activate") up_ = !up_;
    else return false;
    if (up_ != was) w.playSound("sounds/door_open.wav", box.center(), 0.6f, up_ ? 0.7f : 0.55f);
    return true;
}

void TideEntity::fixedUpdate(GameWorld& w, float dt) {
    LevelEntity* l = w.entity(obj_.propStr("liquid"));
    if (!l || base_.w <= 0.0f) return;
    const float target = up_ ? std::max(0.0f, obj_.prop<float>("rise", 96.0f)) : 0.0f;
    const float step = std::max(1.0f, obj_.prop<float>("speed", 40.0f)) * dt;
    level_ = level_ < target ? std::min(target, level_ + step) : std::max(target, level_ - step);
    l->box = {base_.x, base_.y - level_, base_.w, base_.h + level_};
}

void TideEntity::render(RenderContext& ctx) {
    if (!ctx.editor) return;
    // In the editor: the height it raises its liquid to.
    const float rise = obj_.prop<float>("rise", 96.0f);
    ctx.r.drawWorldRect(box, Color{90, 170, 255, 200}, 1.0f);
    ctx.r.drawWorldLine({box.x, box.y - rise}, {box.right(), box.y - rise}, Color{90, 170, 255, 160}, 1.0f);
}

// ------------------------------------------------------------------------- balance

Rect BalanceEntity::pan(int side) const {
    const float w = std::min(obj_.prop<float>("pan", 64.0f), box.w * 0.5f);
    const float travel = std::max(0.0f, (box.h - 16.0f) * 0.5f);
    const float y = box.y + travel + (side == 0 ? offset_ : -offset_);
    return {side == 0 ? box.x : box.right() - w, y, w, 16.0f};
}

void BalanceEntity::init(GameWorld& w) {
    for (int s = 0; s < 2; ++s) col_[s] = w.physics().add(pan(s), ColliderKind::Solid, ColliderTag::None, this, true);
}

void BalanceEntity::fixedUpdate(GameWorld& w, float dt) {
    // The weight on each pan: the players standing on it, the crates resting on it.
    int weight[2] = {0, 0};
    for (int s = 0; s < 2; ++s) {
        const Rect p = pan(s);
        w.forEachPlayer([&](Player& pl) {
            if (pl.alive() && pl.groundCollider() == col_[s]) ++weight[s];
        });
        for (const auto& e : w.entities())
            if (const LevelEntity* b = dynamic_cast<const PushBlockEntity*>(e.get()) ? e.get() : dynamic_cast<const CarryBlockEntity*>(e.get());
                b && std::abs(b->box.bottom() - p.y) <= 3.0f && b->box.right() > p.x && b->box.x < p.right())
                ++weight[s];
    }
    const float travel = std::max(0.0f, (box.h - 16.0f) * 0.5f);
    const float target = weight[0] > weight[1] ? travel : weight[0] < weight[1] ? -travel : 0.0f;
    const float step = std::max(1.0f, obj_.prop<float>("speed", 80.0f)) * dt;
    const float before = offset_;
    offset_ = offset_ < target ? std::min(target, offset_ + step) : std::max(target, offset_ - step);
    const float v = (offset_ - before) / std::max(dt, 1e-4f);
    w.physics().setDynamicBox(col_[0], pan(0), {0.0f, v});
    w.physics().setDynamicBox(col_[1], pan(1), {0.0f, -v});
}

void BalanceEntity::render(RenderContext& ctx) {
    // A beam on a post, a chain down to each pan.
    const Rect l = pan(0), r = pan(1);
    const Vec2 top{box.center().x, box.y - 12.0f};
    const Color wood{120, 88, 60, 255}, metal{150, 160, 190, 255}, dark{40, 44, 58, 255};
    const float tilt = offset_ * 0.25f;
    const Vec2 a{l.center().x, top.y + tilt}, b{r.center().x, top.y - tilt};
    // Its post and beam (the capsules of object_fx), its chains (the cord « rope »), its pivot (an orb).
    WorldFx fx(ctx);
    fx.bar({top.x, top.y}, {top.x, box.bottom()}, 5.0f, dark, BlendMode::Alpha);
    fx.bar(a, b, 5.0f, wood, BlendMode::Alpha);
    fx.tiled(WorldFx::Sheet::Objects, "rope", 0, a, {l.center().x, l.y}, 4.0f, metal, 0.0f, BlendMode::Alpha);
    fx.tiled(WorldFx::Sheet::Objects, "rope", 0, b, {r.center().x, r.y}, 4.0f, metal, 0.0f, BlendMode::Alpha);
    fx.dot(top, 5.0f, metal, BlendMode::Alpha);
    for (const Rect& p : {l, r}) {
        mechart::tile(ctx, "panel", 3, p, mechart::seedOf(id()) + (p.x < box.center().x ? 0U : 7U), wood);
        fx.bar({p.x, p.y + 1.5f}, {p.right(), p.y + 1.5f}, 3.0f, metal, BlendMode::Alpha);
    }
}

// ------------------------------------------------------------------------- cracked wall

void CrackedWallEntity::init(GameWorld& w) {
    collider_ = w.physics().add(box, ColliderKind::Solid, ColliderTag::None, this);
    look_ = mechart::lookNear(w, box);
    if (camouflaged()) hint_ = camo::hintFor(w, *this);
}

void CrackedWallEntity::update(GameWorld& w, float dt) {
    if (!camouflaged()) return;
    if (broken_) uncover();  // the Géante (or a bomb) has broken it
    else camo::tick(w, *this, hint_, dt);
}

void CrackedWallEntity::fixedUpdate(GameWorld& w, float) {
    if (broken_) return;
    // Her sides and her feet only (a blow of her head from below does not count): the wall she pushes, the floor she stands on.
    const float r = w.formesReglages()[outremonde::Reglage::GeanteBrise];
    bool heavy = false;
    w.forEachPlayer([&](Player& p) {
        if (heavy || !p.alive() || p.forme() != outremonde::Forme::Geante) return;
        const Rect reach{p.box.x - r, p.box.y, p.box.w + 2.0f * r, p.box.h + r};
        heavy = reach.intersects(box);
    });
    if (heavy) shatter(w);
}

void CrackedWallEntity::shatter(GameWorld& w) {
    if (broken_) return;
    broken_ = true;
    w.physics().setEnabled(collider_, false);
    w.particles().emit("crumble_debris", box.center(), std::max(1.0f, box.h / 32.0f));
    w.playSound("sounds/ice_shatter.wav", box.center(), 0.8f, 0.6f);
    w.emit(id(), "break");
}

bool CrackedWallEntity::handleAction(GameWorld& w, const std::string& action, const Json&) {
    if (action != "break" && action != "open") return false;
    shatter(w);
    return true;
}

void CrackedWallEntity::render(RenderContext& ctx) {
    if ((broken_ || camouflaged()) && !ctx.editor) return;
    // 2.181: the planet's own stone, a little paler, with cracks across it (a variant per cell): it reads as a weak spot.
    const uint8_t a = broken_ ? uint8_t(90) : uint8_t(255);
    const uint32_t seed = mechart::seedOf(id());
    mechart::fillMaterial(ctx, look_, box, seed, Color{255, 246, 236, a});
    mechart::tile(ctx, "crack", 4, box, seed, Color{255, 255, 255, a});
}

// ------------------------------------------------------------------------- bomb

void BombEntity::light(GameWorld& w) {
    if (fuse_ >= 0.0f || gone_ > 0.0f) return;
    fuse_ = std::max(0.1f, obj_.prop<float>("fuse", 2.0f));
    w.playSound("sounds/timer_tick.wav", box.center(), 0.7f, 1.3f);
}

bool BombEntity::handleAction(GameWorld& w, const std::string& action, const Json&) {
    if (action != "activate" && action != "open" && action != "toggle") return false;
    light(w);
    return true;
}

void BombEntity::blow(GameWorld& w) {
    const Vec2 c = box.center();
    const float r = std::max(8.0f, obj_.prop<float>("radius", 64.0f));
    auto within = [&](const Rect& b) {
        const float dx = std::max({b.x - c.x, 0.0f, c.x - b.right()}), dy = std::max({b.y - c.y, 0.0f, c.y - b.bottom()});
        return dx * dx + dy * dy <= r * r;
    };
    w.forEachPlayer([&](Player& p) {
        if (!p.alive() || !within(p.box)) return;
        DamageInfo d;
        d.amount = static_cast<float>(obj_.prop<int>("damage", 1));
        d.type = DamageType::Hazard;
        d.source = c;
        w.damagePlayer(d);
    });
    for (auto& e : w.entities())
        if (auto* wall = dynamic_cast<CrackedWallEntity*>(e.get()); wall && within(wall->box)) wall->shatter(w);
    w.particles().emit("ice_burst", c, r / 32.0f);
    w.playSound("sounds/bomb_explode.wav", c, 1.0f);
    w.emit(id(), "activate");
    fuse_ = -1.0f;
    gone_ = std::max(0.1f, obj_.prop<float>("respawn", 4.0f));
    boom_ = 1.0f;
}

void BombEntity::fixedUpdate(GameWorld& w, float dt) {
    t_ += dt;
    boom_ = std::max(0.0f, boom_ - dt * 3.0f);
    if (gone_ > 0.0f) {
        gone_ = std::max(0.0f, gone_ - dt);
        if (gone_ <= 0.0f && w.playerIn(box)) gone_ = dt;  // back only when nobody stands in it
        return;
    }
    if (fuse_ < 0.0f) {
        if (w.playerIn(box)) light(w);
        return;
    }
    fuse_ -= dt;
    if (fuse_ <= 0.0f) blow(w);
}

void BombEntity::render(RenderContext& ctx) {
    const Vec2 c = box.center();
    const float s = std::min(box.w, box.h);
    if (boom_ > 0.0f) ctx.r.drawWorldGlow(c, obj_.prop<float>("radius", 64.0f) * (1.2f - 0.4f * boom_), Color{255, 170, 70, 255}.withAlphaF(boom_));
    if (gone_ > 0.0f && !ctx.editor) return;
    const bool blink = fuse_ >= 0.0f && std::fmod(t_, fuse_ < 0.6f ? 0.12f : 0.3f) < 0.06f;
    mechart::draw(ctx, fuse_ >= 0.0f ? "bomb_lit" : "bomb", Rect::fromCenter(c, {s, s}), blink ? Color{255, 150, 140, 255} : Color::white());
    if (fuse_ >= 0.0f) {
        const Vec2 tip{c.x + s * 0.25f, c.y - s * 0.43f};
        WorldFx(ctx).dot(tip, 1.5f + dmath::sin(t_ * 30.0f), Color{255, 230, 140, 255}, BlendMode::Additive);
        ctx.lights.add(tip, 40.0f, Color{255, 170, 70, 255});
    }
}

// ------------------------------------------------------------------------- dark zone

void DarkZoneEntity::update(GameWorld& w, float dt) {
    const bool inside = box.contains(w.player().center());
    fade_ = std::clamp(fade_ + (inside ? dt : -dt) * 2.0f, 0.0f, 1.0f);
}

void DarkZoneEntity::render(RenderContext& ctx) {
    if (ctx.editor) ctx.r.drawWorldRect(box, Color{120, 100, 200, 160}, 1.0f);
}

}  // namespace cosmic
