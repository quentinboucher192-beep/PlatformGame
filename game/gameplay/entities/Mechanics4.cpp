// 2.176, lot 4 of the editor's mechanics (Mechanics4.h). Their rules run in fixedUpdate (simulation); their looks
// are display only.

#include "game/gameplay/entities/MechanicArt.h"
#include "game/gameplay/entities/Mechanics4.h"

#include <algorithm>
#include <cmath>

#include "engine/core/DetMath.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/WorldFx.h"

namespace cosmic {

// ----------------------------------------------------------------------- cannon

Vec2 CannonEntity::aim() const {
    const std::string d = obj_.propStr("dir", "up");
    constexpr float k = 0.70710678f;
    if (d == "right") return {1.0f, 0.0f};
    if (d == "left") return {-1.0f, 0.0f};
    if (d == "up_right") return {k, -k};
    if (d == "up_left") return {-k, -k};
    return {0.0f, -1.0f};
}

void CannonEntity::fixedUpdate(GameWorld& w, float dt) {
    cool_ = std::max(0.0f, cool_ - dt);
    flash_ = std::max(0.0f, flash_ - dt * 3.0f);
    t_ += dt;
    int i = 0;
    w.forEachPlayer([&](Player& p) {
        const int me = i++;
        if (held_ == me) {
            if (!p.alive()) {
                held_ = -1;
                return;
            }
            // Held in its middle until the shot.
            p.teleportTo({box.center().x, box.center().y + p.box.h * 0.5f});
            p.vel = {};
            hold_ -= dt;
            if (hold_ > 0.0f) return;
            const float speed = std::max(50.0f, obj_.prop<float>("speed", 700.0f));
            const Vec2 d = aim();
            p.restoreAirJumps();
            p.beginDash(w, d, speed, std::max(16.0f, obj_.prop<float>("range", 240.0f)) / speed);
            p.facing = d.x < 0.0f ? -1 : d.x > 0.0f ? 1 : p.facing;
            held_ = -1;
            cool_ = 0.5f;
            flash_ = 1.0f;
            w.playSound("sounds/explosion.wav", box.center(), 0.6f, 1.4f);
            w.particles().emit("dash_trail", box.center() + d * (box.w * 0.5f), 1.0f);
            w.emit(id(), "activate");
            return;
        }
        if (held_ >= 0 || cool_ > 0.0f || !p.alive() || !p.box.intersects(box)) return;
        held_ = me;
        hold_ = std::max(0.0f, obj_.prop<float>("delay", 0.35f));
        w.playSound("sounds/grapple_hit.wav", box.center(), 0.7f, 0.8f);
    });
}

void CannonEntity::render(RenderContext& ctx) {
    // A round base and its barrel toward the shot, a glow at the muzzle when it fires.
    const Vec2 c = box.center(), d = aim();
    const float r = std::min(box.w, box.h) * 0.5f;
    const Color rim{150, 160, 196, 255}, hot{255, 170, 70, 255};
    const Vec2 muzzle = c + d * (r * 1.15f);
    const float len = r * 1.3f;
    mechart::draw(ctx, "cannon_barrel", Rect::fromCenter(c + d * (len * 0.5f), {len, r}), Color::white(), std::atan2(d.y, d.x) * 57.2957795f);
    mechart::draw(ctx, "cannon_base", Rect::fromCenter(c, {r * 1.8f, r * 1.8f}));
    if (held_ >= 0) WorldFx(ctx).dot(muzzle, r * (0.25f + 0.1f * dmath::sin(t_ * 20.0f)), hot, BlendMode::Additive);
    if (flash_ > 0.0f) ctx.r.drawWorldGlow(muzzle, r * (1.5f + 2.0f * (1.0f - flash_)), hot.withAlphaF(flash_));
    ctx.lights.add(c, r * 2.5f, held_ >= 0 || flash_ > 0.0f ? hot : rim);
}

// ----------------------------------------------------------------------- zip line

Vec2 ZiplineEntity::start() const { return obj_.propStr("dir", "right") == "left" ? Vec2{box.right(), box.y} : Vec2{box.x, box.y}; }

Vec2 ZiplineEntity::end() const {
    return obj_.propStr("dir", "right") == "left" ? Vec2{box.x, box.bottom()} : Vec2{box.right(), box.bottom()};
}

void ZiplineEntity::onPlayerRespawn(GameWorld&) {
    for (int i = 0; i < kMaxRiders; ++i) at_[i] = -1.0f, cool_[i] = 0.0f;
}

void ZiplineEntity::fixedUpdate(GameWorld& w, float dt) {
    const Vec2 a = start(), b = end();
    const float len = (b - a).length();
    if (len < 8.0f) return;
    const Vec2 u = (b - a) / len;
    const float speed = std::max(20.0f, obj_.prop<float>("speed", 260.0f));
    int i = 0;
    w.forEachPlayer([&](Player& p) {
        const int me = i++;
        if (me >= kMaxRiders) return;
        cool_[me] = std::max(0.0f, cool_[me] - dt);
        if (at_[me] >= 0.0f) {
            // A jump (her speed upward since the last step) or a fall lets go; the end lets go with the speed.
            if (!p.alive() || p.vel.y < -150.0f) {
                at_[me] = -1.0f;
                cool_[me] = 0.6f;
                return;
            }
            at_[me] += speed * dt;
            if (at_[me] >= len) {
                at_[me] = -1.0f;
                cool_[me] = 0.4f;
                p.vel = u * speed;
                return;
            }
            const Vec2 hand = a + u * at_[me];
            p.teleportTo({hand.x, hand.y + 2.0f + p.box.h});
            p.vel = u * speed;
            p.facing = u.x < 0.0f ? -1 : 1;
            p.restoreAirJumps();  // her jump lets go
            return;
        }
        // Caught in the air, her head at the line, not going up.
        if (cool_[me] > 0.0f || !p.alive() || p.grounded() || p.vel.y < -60.0f || std::abs(u.x) < 0.2f) return;
        const float s = (p.box.center().x - a.x) / u.x;
        if (s < 0.0f || s > len - 4.0f) return;
        const float ly = a.y + u.y * s;
        if (p.box.y < ly - 10.0f || p.box.y > ly + 12.0f) return;
        at_[me] = s;
        w.playSound("sounds/grapple_hit.wav", a + u * s, 0.6f, 1.2f);
    });
}

void ZiplineEntity::render(RenderContext& ctx) {
    // The cable (a dark line under a light one) and a pulley at each end.
    const Vec2 a = start(), b = end();
    const Color cable{40, 44, 58, 255}, shine{170, 180, 210, 255};
    // The twisted cord of object_fx (« rope »), dark, its light strand over it.
    WorldFx fx(ctx);
    fx.tiled(WorldFx::Sheet::Objects, "rope", 0, a, b, 6.0f, cable, 0.0f, BlendMode::Alpha);
    fx.bar(a, b, 1.0f, shine.withAlphaF(0.6f), BlendMode::Alpha);
    for (const Vec2 e : {a, b}) mechart::draw(ctx, "pulley", Rect::fromCenter(e, {12.0f, 12.0f}), Color::white(), ctx.time * 90.0f);
}

}  // namespace cosmic
