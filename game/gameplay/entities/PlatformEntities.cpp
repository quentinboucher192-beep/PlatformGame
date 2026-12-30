// Platforms and terrain-like entities: moving / crumbling platforms, power gates,
// bounce pads and climbable vines.

#include <algorithm>
#include <cmath>

#include "engine/resources/ResourceManager.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/AttackFx.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/LevelZones.h"
#include "game/gameplay/WorldFx.h"
#include "game/gameplay/entities/CrystalEntities.h"
#include "game/gameplay/entities/Entities.h"
#include "game/outremonde/Partie.h"
#include "engine/core/DetMath.h"

namespace cosmic {

// ----------------------------------------------------------- AnimatedSprite

void AnimatedSprite::load(ResourceManager& res, const std::string& path, const std::string& clip) {
    set = res.animation(path);
    anim.setSet(set);
    anim.play(clip, true);
}

void AnimatedSprite::draw(RenderContext& ctx, Vec2 anchor, bool flip, Color tint, float angle, BlendMode blend) const {
    if (!set || !set->texture) return;
    Rect src = anim.sourceRect();
    Rect dst = anim.destRect(anchor, flip);
    Vec2 pivot{flip ? set->frameWidth - set->pivot.x : set->pivot.x, set->pivot.y};
    ctx.r.drawWorldTexture(*set->texture, &src, dst, tint, blend, flip, angle, angle != 0.0f ? &pivot : nullptr);
}

namespace {
/// Draws a horizontal 3-slice (left cap, repeated middle, right cap) from a row of 16 px cells.
void drawThreeSlice(RenderContext& ctx, const Texture& tex, int row, const Rect& r, Color tint = Color::white()) {
    const float cell = 16.0f;
    float y = r.y;
    int cols = std::max(1, static_cast<int>(std::round(r.w / cell)));
    for (int i = 0; i < cols; ++i) {
        int c = cols == 1 ? 1 : (i == 0 ? 0 : (i == cols - 1 ? 2 : 1));
        Rect src{c * cell, row * cell, cell, cell};
        ctx.r.drawWorldTexture(tex, &src, {r.x + i * cell, y, cell, cell}, tint);
    }
}
}  // namespace

// ----------------------------------------------------------- moving platform

Vec2 MovingPlatformEntity::orbitPos(float angle) const {
    float rx = std::abs(obj_.prop<float>("dx", 128.0f)), ry = std::abs(obj_.prop<float>("dy", 0.0f));
    return Vec2{center_.x + dmath::cos(angle) * rx - box.w * 0.5f, center_.y + dmath::sin(angle) * ry - box.h * 0.5f};
}

void MovingPlatformEntity::init(GameWorld& w) {
    bubble_ = obj_.type == "bubble";
    start_ = box.pos();
    end_ = start_ + Vec2{obj_.prop<float>("dx", 128.0f), obj_.prop<float>("dy", 0.0f)};
    length_ = std::max(1.0f, distance(start_, end_));
    moving_ = obj_.prop<bool>("active", true);
    triggered_ = obj_.prop<bool>("triggered", false) || bubble_;
    if (triggered_) moving_ = false;
    t_ = std::clamp(obj_.prop<float>("phase", 0.0f), 0.0f, 1.0f);
    box = Rect{lerpf(start_.x, end_.x, t_), lerpf(start_.y, end_.y, t_), box.w, box.h};
    orbit_ = obj_.prop<bool>("orbit", false);
    weighted_ = !orbit_ && !bubble_ && obj_.prop<bool>("weighted", false);
    if (orbit_) {
        // 2.33: around its place (the centre of its rectangle), from the angle `phase` (0..1).
        center_ = obj_.rect.center();
        angle_ = t_ * 2.0f * kPi;
        Vec2 p = orbitPos(angle_);
        box.x = p.x;
        box.y = p.y;
    }
    pts_.clear();
    cum_.clear();
    loop_ = !orbit_ && !bubble_ && obj_.prop<bool>("loop", false);
    const std::vector<Vec2> stops = LevelZones::routePoints(obj_);
    if (!orbit_ && !bubble_ && !weighted_ && (loop_ || stops.size() > 2)) {
        for (const Vec2 d : stops) pts_.push_back(start_ + d);
        if (loop_) pts_.push_back(start_);
        cum_.push_back(0.0f);
        for (size_t k = 1; k < pts_.size(); ++k) cum_.push_back(cum_.back() + distance(pts_[k - 1], pts_[k]));
        length_ = std::max(1.0f, cum_.back());
        const Vec2 p = routePos(t_);
        box.x = p.x;
        box.y = p.y;
    }
    prevPos_ = box.pos();
    bool oneway = obj_.prop<bool>("oneway", false) || bubble_;
    Rect col = oneway ? Rect{box.x, box.y, box.w, 4.0f} : box;
    collider_ = w.physics().add(col, oneway ? ColliderKind::OneWay : ColliderKind::Solid, ColliderTag::Moving, this, true);
    if (bubble_) return;
    tex_ = w.resources().texture("sprites/objects/moving_platform.png");
    const std::string style = obj_.propStr("style", "engine");
    if (style == "engine") return;
    if (auto pj = w.resources().json("textures/tiles/platforms.json"); pj && pj->contains("styles") && (*pj)["styles"].contains(style)) {
        styleRow_ = (*pj)["styles"][style].get<int>();
        tex_ = w.resources().texture(pj->value("texture", std::string("textures/tiles/platforms.png")));
    }
}

void MovingPlatformEntity::bubbleStep(GameWorld& w, float dt) {
    prevPos_ = box.pos();
    delta_ = {};
    if (popped_) {
        reborn_ -= dt;
        if (reborn_ > 0.0f) return;
        // Born again where it was, waiting for Nova.
        popped_ = false;
        moving_ = false;
        t_ = 0.0f;
        box.x = start_.x;
        box.y = start_.y;
        prevPos_ = box.pos();
        w.physics().setEnabled(collider_, true);
        w.physics().setDynamicBox(collider_, {box.x, box.y, box.w, 4.0f}, {});
        return;
    }
    if (!moving_ && w.player().groundCollider() == collider_) moving_ = true;
    if (moving_) {
        t_ = std::min(1.0f, t_ + obj_.prop<float>("speed", 55.0f) * dt / length_);
        Vec2 p{lerpf(start_.x, end_.x, t_), lerpf(start_.y, end_.y, t_)};
        delta_ = p - box.pos();
        box.x = p.x;
        box.y = p.y;
    }
    w.physics().setDynamicBox(collider_, {box.x, box.y, box.w, 4.0f}, delta_ / std::max(dt, 1e-4f));
    if (t_ >= 1.0f) {
        // The end of its route: it pops (Nova falls if she is still on it).
        popped_ = true;
        reborn_ = std::max(0.2f, obj_.prop<float>("respawn", 1.2f));
        w.physics().setEnabled(collider_, false);
        burstAt_ = {box.center().x, box.y + box.w * 0.5f};
        burst_ = 0.0f;
        w.particles().emit("bubbles", burstAt_, 1.0f);
        w.playSound("sounds/bounce.wav", burstAt_, 0.5f, 1.6f);
        w.emit(id(), "activate");
    }
}

void MovingPlatformEntity::update(GameWorld& /*w*/, float dt) {
    if (!bubble_) return;
    // Display only: it grows back after a pop, its burst fades.
    shown_ = popped_ ? 0.0f : std::min(1.0f, shown_ + dt / 0.35f);
    if (popped_) burst_ += dt;
}

void MovingPlatformEntity::renderBubble(RenderContext& ctx) const {
    // Lot D of the textures: its film, its shine and its burst are frames of object_fx (WorldFx).
    WorldFx fx(ctx);
    const float r = box.w * 0.5f;
    if (popped_) {
        // The burst: its film tearing into a ring of droplets that widens and fades (the 4 frames of `pop`).
        const float k = std::clamp(burst_ / 0.3f, 0.0f, 1.0f);
        if (k < 1.0f) {
            const int f = std::min(3, static_cast<int>(k * 4.0f));
            const float inFrame = 20.0f + 9.0f * static_cast<float>(f + 1) / 4.0f;  // its ring's radius in the 64-px frame
            const float side = 64.0f * r * (1.0f + 0.6f * k) / inFrame;
            fx.sprite(WorldFx::Sheet::Objects, "pop", f, burstAt_, {side, side}, Color{230, 250, 255, 255}.withAlphaF(1.0f - 0.6f * k),
                      BlendMode::Additive);
        }
        return;
    }
    Vec2 p = lerpv(prevPos_, box.pos(), ctx.alpha);
    const float grow = 0.35f + 0.65f * applyEase(Ease::OutBack, shown_);
    const float wob = 1.0f + 0.04f * dmath::sin(ctx.time * 5.0f + start_.x * 0.01f);
    const float rx = r * grow * wob, ry = r * grow / wob;
    // The top of the bubble is its standing line (box.y): it hangs under it.
    Vec2 c{p.x + box.w * 0.5f, p.y + ry - 2.0f};
    // Its film (rim at 27 px of the 64-px frame), squashed as it wobbles, and its shine.
    const Vec2 size{64.0f * rx / 27.0f, 64.0f * ry / 27.0f};
    fx.sprite(WorldFx::Sheet::Objects, "bubble", 0, c, size, Color{170, 228, 255, 235}, BlendMode::Alpha);
    fx.sprite(WorldFx::Sheet::Objects, "bubble_shine", 0, c, size, Color{255, 255, 255, 220}, BlendMode::Additive);
    ctx.r.drawWorldGlow(c, r * 1.2f, Color{140, 210, 255, 70});
    ctx.lights.add(c, r * 2.2f, {170, 225, 255, 255});
    if (ctx.editor) {
        Vec2 a = obj_.rect.center(), b = a + Vec2{obj_.prop<float>("dx", 0), obj_.prop<float>("dy", 0)};
        ctx.r.drawWorldLine(a, b, {150, 220, 255, 160}, 1.0f);
        ctx.r.drawWorldCircle(b, r * 0.5f, {150, 220, 255, 120}, 1.0f);
    }
}

void MovingPlatformEntity::fixedUpdate(GameWorld& w, float dt) {
    if (bubble_) {
        bubbleStep(w, dt);
        return;
    }
    prevPos_ = box.pos();
    if (triggered_ && !moving_ && w.anyPlayerWhere([&](const Player& p) { return p.groundCollider() == collider_; })) moving_ = true;
    if (orbit_) {
        // In orbit: the speed along the ellipse (px/s), the sign of dx giving the direction.
        if (moving_) {
            float rx = std::abs(obj_.prop<float>("dx", 128.0f)), ry = std::abs(obj_.prop<float>("dy", 0.0f));
            float r = std::max(8.0f, (rx + ry) * 0.5f);
            float dir = obj_.prop<float>("dx", 128.0f) < 0.0f ? -1.0f : 1.0f;
            angle_ += dir * obj_.prop<float>("speed", 60.0f) / r * dt;
            if (angle_ > 2.0f * kPi) angle_ -= 2.0f * kPi;
            if (angle_ < 0.0f) angle_ += 2.0f * kPi;
        }
        Vec2 p = orbitPos(angle_);
        delta_ = p - box.pos();
        box.x = p.x;
        box.y = p.y;
        bool oneway = obj_.prop<bool>("oneway", false);
        Rect col = oneway ? Rect{box.x, box.y, box.w, 4.0f} : box;
        w.physics().setDynamicBox(collider_, col, delta_ / std::max(dt, 1e-4f));
        return;
    }
    Vec2 p;
    if (weighted_) {
        // Its way under a rider, back home slowly once left (a cloud that sinks, or one that lifts her).
        moving_ = w.anyPlayerWhere([&](const Player& pl) { return pl.groundCollider() == collider_; });
        t_ = moving_ ? std::min(1.0f, t_ + obj_.prop<float>("speed", 60.0f) * dt / length_)
                     : std::max(0.0f, t_ - obj_.prop<float>("back", 30.0f) * dt / length_);
        p = lerpv(start_, end_, t_);
    } else {
        advanceRoute(t_, dir_, wait_, moving_, dt, obj_.prop<float>("speed", 60.0f), obj_.prop<float>("wait", 0.6f));
        p = routePos(t_);
    }
    delta_ = p - box.pos();
    box.x = p.x;
    box.y = p.y;
    bool oneway = obj_.prop<bool>("oneway", false);
    Rect col = oneway ? Rect{box.x, box.y, box.w, 4.0f} : box;
    w.physics().setDynamicBox(collider_, col, delta_ / std::max(dt, 1e-4f));
}

void MovingPlatformEntity::render(RenderContext& ctx) {
    if (bubble_) {
        renderBubble(ctx);
        return;
    }
    if (!tex_) return;
    Vec2 p = lerpv(prevPos_, box.pos(), ctx.alpha);
    Rect r{p.x, p.y, box.w, 16.0f};
    if (styleRow_ >= 0) {
        // A cloud: one that sinks greys as it goes down, one that lifts glows warmer as it climbs.
        const float k = weighted_ ? t_ : 0.0f;
        const bool sinks = end_.y > start_.y;
        const Color tint = sinks ? Color{static_cast<uint8_t>(255 - 95 * k), static_cast<uint8_t>(255 - 90 * k), static_cast<uint8_t>(255 - 60 * k), 255}
                                 : Color{255, static_cast<uint8_t>(255 - 25 * k), static_cast<uint8_t>(255 - 70 * k), 255};
        drawThreeSlice(ctx, *tex_, styleRow_, r, tint);
        if (weighted_ && !sinks) ctx.r.drawWorldGlow({r.center().x, r.bottom()}, box.w * 0.5f, Color{255, 220, 150, static_cast<uint8_t>(40 + 80 * k)});
        return;
    }
    drawThreeSlice(ctx, *tex_, moving_ ? 1 : 0, r);
    // Under-glow of the anti-gravity engines.
    Color glow = moving_ ? Color{255, 179, 71, 140} : Color{120, 90, 60, 80};
    ctx.r.drawWorldGlow({r.center().x, r.bottom() + 2}, box.w * 0.45f, glow);
    ctx.lights.add({r.center().x, r.bottom()}, box.w * 0.9f, {255, 160, 80, 255});
    if (ctx.editor && orbit_) {
        float rx = std::abs(obj_.prop<float>("dx", 0)), ry = std::abs(obj_.prop<float>("dy", 0));
        Vec2 c = obj_.rect.center(), last = c + Vec2{rx, 0.0f};
        for (int k = 1; k <= 32; ++k) {
            float a = 2.0f * kPi * static_cast<float>(k) / 32.0f;
            Vec2 q = c + Vec2{dmath::cos(a) * rx, dmath::sin(a) * ry};
            ctx.r.drawWorldLine(last, q, {255, 179, 71, 160}, 1.0f);
            last = q;
        }
    } else if (ctx.editor && !pts_.empty()) {
        const Vec2 half = box.size() * 0.5f;
        for (size_t k = 1; k < pts_.size(); ++k) {
            ctx.r.drawWorldLine(pts_[k - 1] + half, pts_[k] + half, {255, 179, 71, 160}, 1.0f);
            ctx.r.drawWorldRect(Rect::fromCenter(pts_[k] + half, box.size()), {255, 179, 71, 90});
        }
    } else if (ctx.editor) {
        Vec2 a = obj_.rect.center(), b = a + Vec2{obj_.prop<float>("dx", 0), obj_.prop<float>("dy", 0)};
        ctx.r.drawWorldLine(a, b, {255, 179, 71, 160}, 1.0f);
        ctx.r.drawWorldRect(Rect::fromCenter(b, box.size()), {255, 179, 71, 90});
    }
}

void MovingPlatformEntity::advanceRoute(float& t, float& dir, float& wait, bool moving, float dt, float speed, float waitTime) const {
    if (!moving) return;
    if (loop_) {
        // A closed circuit: on and on in the same direction, no pause.
        t += speed * dt / length_;
        if (t >= 1.0f) t -= 1.0f;
        return;
    }
    if (wait > 0.0f) {
        wait -= dt;
    } else {
        t += dir * speed * dt / length_;
        if (t >= 1.0f || t <= 0.0f) {
            t = std::clamp(t, 0.0f, 1.0f);
            dir = -dir;
            wait = waitTime;
        }
    }
}

Vec2 MovingPlatformEntity::routePos(float t) const {
    // Smooth start / stop at the ends.
    float e = applyEase(Ease::InOutSine, t);
    if (pts_.empty()) return {lerpf(start_.x, end_.x, e), lerpf(start_.y, end_.y, e)};
    // Along its stops: a circuit never slows down, a route there and back eases at its two ends.
    const float d = (loop_ ? t : e) * length_;
    size_t k = 1;
    while (k + 1 < pts_.size() && cum_[k] < d) ++k;
    const float seg = std::max(1e-4f, cum_[k] - cum_[k - 1]);
    return lerpv(pts_[k - 1], pts_[k], std::clamp((d - cum_[k - 1]) / seg, 0.0f, 1.0f));
}

bool MovingPlatformEntity::predictable() const { return !bubble_ && !orbit_ && !weighted_; }

void MovingPlatformEntity::predict(int steps, float dt, bool rider, std::vector<Vec2>& out) const {
    out.clear();
    float t = t_, dir = dir_, wait = wait_;
    bool moving = moving_;
    const float speed = obj_.prop<float>("speed", 60.0f), waitTime = obj_.prop<float>("wait", 0.6f);
    out.reserve(static_cast<size_t>(std::max(0, steps)));
    for (int k = 0; k < steps; ++k) {
        if (!predictable()) {
            out.push_back(box.pos());
            continue;
        }
        // A platform that waits for a rider leaves the step it stands on it (fixedUpdate).
        if (triggered_ && !moving && rider) moving = true;
        advanceRoute(t, dir, wait, moving, dt, speed, waitTime);
        out.push_back(routePos(t));
    }
}

bool MovingPlatformEntity::handleAction(GameWorld& /*w*/, const std::string& action, const Json&) {
    if (action == "activate" || action == "enable" || action == "open") moving_ = true;
    else if (action == "disable" || action == "close") moving_ = false;
    else if (action == "toggle") moving_ = !moving_;
    else return false;
    return true;
}

bool MovingPlatformEntity::loopReset(GameWorld& w) {
    // Horlogerie (H11): as init placed it, silently.
    moving_ = obj_.prop<bool>("active", true);
    if (triggered_) moving_ = false;
    t_ = std::clamp(obj_.prop<float>("phase", 0.0f), 0.0f, 1.0f);
    dir_ = 1.0f;
    wait_ = 0.0f;
    popped_ = false;
    reborn_ = 0.0f;
    box.x = lerpf(start_.x, end_.x, t_);
    box.y = lerpf(start_.y, end_.y, t_);
    if (orbit_) {
        angle_ = t_ * 2.0f * kPi;
        const Vec2 p = orbitPos(angle_);
        box.x = p.x;
        box.y = p.y;
    } else if (!pts_.empty()) {
        const Vec2 p = routePos(t_);
        box.x = p.x;
        box.y = p.y;
    }
    prevPos_ = box.pos();
    delta_ = {};
    const bool oneway = obj_.prop<bool>("oneway", false) || bubble_;
    w.physics().setEnabled(collider_, true);
    w.physics().setDynamicBox(collider_, oneway ? Rect{box.x, box.y, box.w, 4.0f} : box, {});
    return true;
}

std::string MovingPlatformEntity::debugInfo() const {
    if (bubble_) return popped_ ? "éclatée" : moving_ ? "en route" : "attend Nova";
    return moving_ ? "en mouvement" : "arrêtée";
}

// --------------------------------------------------------- crumble platform

void CrumblePlatformEntity::init(GameWorld& w) {
    // 2.214: « oneway », crossed from below like a branch (the Outremonde's series of them, outremonde_garnir step 6)
    collider_ = w.physics().add(box, obj_.prop<bool>("oneway", false) ? ColliderKind::OneWay : ColliderKind::Solid,
                                ColliderTag::Crumble, this);
    // Planet look: ruins (Sylvanox), basalt (Pyralis) or ice (Glacior).
    std::string style = obj_.propStr("style", "ruins");
    ember_ = style == "ember";  // 2.56: drawn by the game (the basalt sheet only in the editor)
    tex_ = ember_ ? w.resources().texture("sprites/objects/crumble_platform_basalt.png")
                  : w.resources().texture(style == "ruins" ? std::string("sprites/objects/crumble_platform.png")
                                                           : "sprites/objects/crumble_platform_" + style + ".png");
    if (!tex_) tex_ = w.resources().texture("sprites/objects/crumble_platform.png");
}

void CrumblePlatformEntity::giveWay(GameWorld& w) {
    phase_ = Phase::Fallen;
    timer_ = obj_.prop<float>("respawn", 3.0f);
    w.physics().setEnabled(collider_, false);
    w.particles().emit(ember_ ? "ash_cloud" : "crumble_debris", box.center(), std::max(1.0f, box.w / 48.0f));
    w.playSound("sounds/crumble.wav", box.center(), 0.9f);
}

bool CrumblePlatformEntity::loopReset(GameWorld& w) {
    phase_ = Phase::Solid;
    timer_ = 0.0f;
    w.physics().setEnabled(collider_, true);
    return true;
}

bool CrumblePlatformEntity::handleAction(GameWorld& w, const std::string& action, const Json&) {
    // 2.33: an event breaks it at once (Singularis's floor collapsing).
    if (action != "break" && action != "activate" && action != "open") return false;
    if (phase_ != Phase::Fallen) giveWay(w);
    return true;
}

void CrumblePlatformEntity::fixedUpdate(GameWorld& w, float dt) {
    switch (phase_) {
        case Phase::Solid:
            if (obj_.prop<bool>("onEvent", false)) break;  // 2.33: gives way to an event only
            if (w.anyPlayerWhere([&](const Player& p) { return p.groundCollider() == collider_ && p.grounded(); })) {
                phase_ = Phase::Shaking;
                timer_ = obj_.prop<float>("delay", 0.45f);
                w.playSound("sounds/crumble.wav", box.center(), 0.5f, 1.3f);
            }
            break;
        case Phase::Shaking:
            timer_ -= dt;
            if (timer_ <= 0.0f) {
                phase_ = Phase::Fallen;
                timer_ = obj_.prop<float>("respawn", 3.0f);
                w.physics().setEnabled(collider_, false);
                // 2.56: a perch of embers burns to ash (display only).
                w.particles().emit(ember_ ? "ash_cloud" : "crumble_debris", box.center(), std::max(1.0f, box.w / 48.0f));
                if (ember_) w.particles().emit("fire_burst", box.center(), 1.2f);
                w.playSound("sounds/crumble.wav", box.center(), 0.9f);
            }
            break;
        case Phase::Fallen:
            if (timer_ > 0.0f) {
                timer_ -= dt;
                if (timer_ <= 0.0f) {
                    if (w.anyPlayerWhere([&](const Player& p) { return p.box.intersects(box); })) {
                        timer_ = 0.3f;  // wait until the player moved away
                    } else {
                        phase_ = Phase::Solid;
                        w.physics().setEnabled(collider_, true);
                        w.particles().emit("reform", box.center(), 1.0f);
                        if (ember_) w.particles().emit("embers_rising", box.center(), 1.2f);  // 2.56: reborn from its ash
                    }
                }
            }
            break;
    }
}

void CrumblePlatformEntity::onPlayerRespawn(GameWorld& w) {
    if (obj_.prop<bool>("onEvent", false)) return;  // broken by the fight: stays broken (2.33)
    phase_ = Phase::Solid;
    w.physics().setEnabled(collider_, true);
}

void CrumblePlatformEntity::render(RenderContext& ctx) {
    if (ember_ && !ctx.editor) {
        renderEmber(ctx);
        return;
    }
    if (!tex_ || phase_ == Phase::Fallen) {
        if (ctx.editor && tex_) drawThreeSlice(ctx, *tex_, 0, box);
        return;
    }
    int row = 0;
    Rect r = box;
    if (phase_ == Phase::Shaking) {
        float k = 1.0f - timer_ / std::max(0.05f, obj_.prop<float>("delay", 0.45f));
        row = k > 0.5f ? 2 : 1;
        r.x += dmath::sin(ctx.time * 70.0f) * 1.0f;
    }
    drawThreeSlice(ctx, *tex_, row, r);
}

void CrumblePlatformEntity::renderEmber(RenderContext& ctx) const {
    // A perch of embers (2.56, the Phénix's nest): charcoal veined with fire. Under Nova it
    // catches fire (flames rising, it trembles), burns to ash; while it is gone a glowing outline
    // of ash gathers where it was, brighter as it is about to be reborn. Display only.
    // Lot D of the textures: its tiles, seams and flames are frames of level_parts (WorldFx).
    const float t = ctx.time;
    const float respawn = obj_.prop<float>("respawn", 3.0f);
    WorldFx fx(ctx);
    const int seed = static_cast<int>(std::floor(box.x / 16.0f));
    if (phase_ == Phase::Fallen) {
        if (respawn <= 0.0f) return;
        const float k = 1.0f - std::clamp(timer_ / std::max(0.05f, respawn), 0.0f, 1.0f);
        const float pulse = 0.5f + 0.5f * dmath::sin(t * (4.0f + 10.0f * k));
        const Color ash{255, 140, 70, static_cast<uint8_t>((30.0f + 150.0f * k) * (0.6f + 0.4f * pulse))};
        // Its outline of ash (soft dashes), embers glowing along its middle.
        AttackFx afx(ctx);
        const float w = 3.0f + 3.0f * k;
        const Rect& b = box;
        afx.dashed({b.x, b.y}, {b.right(), b.y}, w, ash, 7.0f, 4.0f);
        afx.dashed({b.x, b.bottom()}, {b.right(), b.bottom()}, w, ash, 7.0f, 4.0f);
        afx.dashed({b.x, b.y}, {b.x, b.bottom()}, w, ash, 7.0f, 4.0f);
        afx.dashed({b.right(), b.y}, {b.right(), b.bottom()}, w, ash, 7.0f, 4.0f);
        for (float x = box.x + 8.0f; x < box.right() - 2.0f; x += 12.0f) ctx.r.drawWorldGlow({x, box.y + box.h * 0.5f}, 3.0f + 2.0f * k, ash);
        if (k > 0.6f) ctx.lights.add(box.center(), 50.0f * k, Color{255, 150, 80, 255});
        return;
    }
    Rect r = box;
    float burn = 0.0f;
    if (phase_ == Phase::Shaking) {
        burn = 1.0f - timer_ / std::max(0.05f, obj_.prop<float>("delay", 0.45f));
        r.x += dmath::sin(t * 70.0f) * 1.0f;
    }
    // Charcoal, a crusty lighter top, fiery seams pulsing slowly (white frames tinted with the fire).
    fx.row(WorldFx::Sheet::Parts, "ember_l", "ember_m", "ember_r", r, 16.0f, Color::white(), seed);
    const float glow = 0.55f + 0.25f * dmath::sin(t * 2.2f + box.x * 0.05f) + 0.45f * burn;
    const Color seam{255, static_cast<uint8_t>(120 + 80 * burn), 50, static_cast<uint8_t>(std::clamp(170.0f * glow, 0.0f, 255.0f))};
    int i = 0;
    for (float x = r.x; x < r.right() - 0.01f; x += 16.0f, ++i) {
        const float w = std::min(16.0f, r.right() - x);
        const Rect part{0.0f, 0.0f, w, 16.0f};
        fx.blit(WorldFx::Sheet::Parts, "ember_seam", seed + i, {x, r.y, w, r.h}, seam, BlendMode::Additive, &part);
        if (burn > 0.0f) {
            // On fire: tongues of flame along its top.
            const float h = 10.0f + 12.0f * burn;
            fx.blit(WorldFx::Sheet::Parts, "ember_flame", static_cast<int>(t * 12.0f) + i, {x, r.y - h + 2.0f, w, h},
                    Color{255, 170, 60, static_cast<uint8_t>(220 * burn)}, BlendMode::Additive, &part);
        }
    }
    ctx.lights.add(r.center(), 40.0f + 50.0f * burn, Color{255, 140, 60, static_cast<uint8_t>(150 + 100 * burn)});
    if (burn > 0.0f) ctx.r.drawWorldGlow(r.center() + Vec2{0.0f, -4.0f}, r.w * 0.6f, Color{255, 120, 50, static_cast<uint8_t>(120 * burn)});
}

// ------------------------------------------------------------------- altar

void AltarEntity::init(GameWorld& w) {
    // Its top can be stood on, as a ledge (2.57).
    collider_ = w.physics().add({box.x, box.y, box.w, 4.0f}, ColliderKind::OneWay, 0, this);
}

void AltarEntity::update(GameWorld& w, float dt) {
    // Display only: the light of the Liche's phase, brighter when it floats over this altar,
    // brightest when it is about to appear here or when the phylactery rests on it.
    float want = 0.15f;
    crystal_ = false;
    if (const Enemy* b = w.activeBoss(); b && b->alive() && b->isLiche()) {
        color_ = b->lightColor();
        const auto& alt = b->altars();
        for (int k = 0; k < static_cast<int>(alt.size()); ++k) {
            if (std::abs(alt[static_cast<size_t>(k)].x - box.center().x) > 1.0f || std::abs(alt[static_cast<size_t>(k)].y - box.y) > 1.0f) continue;
            if (k == b->altarIndex()) want = 0.8f;
            if (k == b->altarNext()) want = 1.5f;
            if (k == b->phylacteryAltar()) {
                want = 1.3f;
                crystal_ = true;
            }
        }
    }
    glow_ = approach(glow_, want, dt * 2.5f);
}

void AltarEntity::render(RenderContext& ctx) {
    // A block of dark carved stone: a slab on top, a plinth, a skull carved in its front between
    // two columns of runes, two candles of soul fire on its top. Display only.
    // Lot D of the textures: the stone, its runes, its eyes and its candles are frames of crypt_altar (48 x 40, the
    // altar's box), the candles' flames frames of the souls (WorldFx).
    using S = WorldFx::Sheet;
    WorldFx fx(ctx);
    const Rect b = box;
    const float t = ctx.time;
    const float g = ctx.editor ? 0.5f : glow_;
    const Color soul = color_;
    const float sx = b.w / 48.0f, sy = b.h / 40.0f;  // frame px → world px
    fx.blit(S::Altar, "altar", 0, b);
    // The eyes of the skull carved in its front, lit with the Liche's phase.
    const Color eye{static_cast<uint8_t>(std::min(255.0f, soul.r * (0.4f + 0.6f * std::min(1.0f, g)))),
                    static_cast<uint8_t>(std::min(255.0f, soul.g * (0.4f + 0.6f * std::min(1.0f, g)))),
                    static_cast<uint8_t>(std::min(255.0f, soul.b * (0.4f + 0.6f * std::min(1.0f, g)))), 255};
    fx.blit(S::Altar, "eyes", 0, b, eye);
    if (g > 0.3f)
        for (float ex : {21.9f, 27.1f})
            ctx.r.drawWorldGlow({b.x + ex * sx, b.y + 20.0f * sy}, 3.0f, soul.withAlpha(static_cast<uint8_t>(std::min(255.0f, 90.0f * g))));
    // Columns of runes on both sides of the skull (a frame for each place: their kinds shifted with it).
    const uint8_t ra = static_cast<uint8_t>(std::clamp(60.0f + 150.0f * g + 30.0f * dmath::sin(t * 3.0f + b.x), 0.0f, 255.0f));
    fx.blit(S::Altar, "runes", ((static_cast<int>(b.x / 16.0f) % 3) + 3) % 3, b, soul.withAlpha(ra), BlendMode::Additive);
    // Two candles of soul fire on its top: their wax (its foot on the frame's last row, at its x 24.5), their flame a soul.
    for (float side : {-1.0f, 1.0f}) {
        const float x = b.center().x + side * (b.w * 0.5f - 6.0f);
        fx.blit(S::Altar, "candle", 0, {x - 24.5f * sx, b.y - 40.0f * sy, b.w, b.h});
        const float fl = 1.0f + 0.25f * dmath::sin(t * 13.0f + x);
        ctx.r.drawWorldGlow({x, b.y - 9.5f}, 3.0f * fl + 2.0f * g, soul.withAlpha(220));
        const float flame = 14.0f * fl;  // the soul's frame: its body at row 40 of 64, its tip 27 px above it
        const Vec2 at{x, b.y - 10.0f - flame * 8.0f / 64.0f};
        fx.sprite(S::Revive, "soul", fx.frameAt(S::Revive, "soul", 10.0f, x * 0.01f), at, {flame, flame}, soul.withAlpha(235), BlendMode::Additive);
        fx.sprite(S::Revive, "soul_core", 0, at, {flame, flame}, Color{240, 255, 244, 230}, BlendMode::Additive);
    }
    if (g > 0.2f) ctx.r.drawWorldGlow({b.center().x, b.y + b.h * 0.4f}, b.w * 0.5f * g, soul.withAlpha(static_cast<uint8_t>(std::min(255.0f, 70.0f * g))));
    if (crystal_) {
        // The phylactery rests here: a ring of its light over the slab.
        const float pulse = 0.5f + 0.5f * dmath::sin(t * 6.0f);
        AttackFx(ctx).halo({b.center().x, b.y - 2.0f}, b.w * (0.55f + 0.15f * pulse), 2.0f, soul.withAlpha(static_cast<uint8_t>(120 + 100 * pulse)));
    }
    ctx.lights.add({b.center().x, b.y - 6.0f}, 50.0f + 50.0f * g, soul);
}

// ------------------------------------------------------- the Titan's foundry (2.58)

namespace {
/// The light of the Titan's phase when it fights in this level (amber otherwise).
Color foundryLight(const GameWorld& w) {
    if (const Enemy* b = w.activeBoss(); b && b->alive() && b->isTitan()) return b->lightColor();
    return {255, 194, 60, 255};
}
}  // namespace

void ConveyorEntity::fixedUpdate(GameWorld& w, float dt) {
    const float speed = obj_.prop<float>("speed", 0.0f);
    if (speed == 0.0f) return;
    w.forEachPlayer([&](Player& p) {
        if (!p.alive() || !p.grounded()) return;
        const float cx = p.center().x;
        if (std::abs(p.box.bottom() - box.y) > 3.0f || cx < box.x || cx > box.right()) return;
        w.physics().move(p.box, Vec2{speed * dt, 0.0f}, p.moveOptions());
    });
}

void ConveyorEntity::update(GameWorld& w, float dt) {
    // Display only: its slats run with the belt the Titan set going on this strip (2.176: or its own speed).
    color_ = foundryLight(w);
    speed_ = obj_.prop<float>("speed", 0.0f);
    warn_ = 0.0f;
    if (const BossHazards::Belt* b = w.hazards().beltOn(box)) {
        speed_ = b->speed * b->running();
        warn_ = b->age < b->warn ? 1.0f : 0.0f;
    }
    scroll_ = std::fmod(scroll_ + speed_ * dt + 1600.0f, 16.0f);
}

void ConveyorEntity::render(RenderContext& ctx) {
    // A belt of dark rubber over the floor (its top at the surface), steel slats running on it,
    // a roller at each end, lamps along its edge (lit and flashing before it starts).
    // Lot D of the textures: the belt (16 x 8, tiled and slid), its rollers and lamps are frames of level_parts.
    using S = WorldFx::Sheet;
    WorldFx fx(ctx);
    const Rect b = box;
    const float y = b.y;
    fx.strip(S::Parts, "belt", 0, {0.0f, 0.0f, 16.0f, 8.0f}, {b.x, y - 1.0f, b.w, 8.0f}, 16.0f, scroll_);
    const Rect roller{0.0f, 0.0f, 8.0f, 8.0f};
    for (float rx : {b.x + 3.0f, b.right() - 3.0f})
        fx.blit(S::Parts, "roller", 0, {rx - 4.0f, y - 1.0f, 8.0f, 8.0f}, Color::white(), BlendMode::Alpha, &roller);
    const bool on = warn_ > 0.0f ? (static_cast<int>(ctx.time * 10.0f) % 2 == 0) : std::abs(speed_) > 1.0f;
    const Rect lamp{0.0f, 0.0f, 8.0f, 4.0f};
    for (float x = b.x + 24.0f; x < b.right() - 16.0f; x += 64.0f) {
        const Rect at{x - 4.0f, y + 3.0f, 8.0f, 4.0f};
        fx.blit(S::Parts, "lamp", 0, at, Color::white(), BlendMode::Alpha, &lamp);
        if (on) {
            fx.blit(S::Parts, "lamp", 1, at, color_, BlendMode::Alpha, &lamp);  // its lens lit with the Titan's phase
            ctx.r.drawWorldGlow({x, y + 5.0f}, 6.0f, color_.withAlpha(120));
        }
    }
}

void PressEntity::update(GameWorld& w, float dt) {
    // Display only: the Titan's press there draws its own head while it is out.
    color_ = foundryLight(w);
    busy_ = false;
    for (const BossHazards::Press& p : w.hazards().presses())
        if (!p.safe && std::abs(p.x - box.center().x) < 2.0f) busy_ = true;
    hiss_ = std::max(0.0f, hiss_ - dt);
    if (busy_) hiss_ = 0.3f;
}

void PressEntity::render(RenderContext& ctx) {
    // Its housing in the roof: a block of riveted steel, two hydraulic cylinders, a lamp; its head
    // at rest under it (when the Titan's press is not out).
    // Lot D of the textures: the housing (16 x 32, three-slice), its cylinders and lamp are frames of level_parts(_tall),
    // its head at rest the pieces of the Titan's press (AttackFx, as when it strikes).
    using S = WorldFx::Sheet;
    WorldFx fx(ctx);
    const Rect b = box;
    fx.row(S::PartsTall, "housing_l", "housing_m", "housing_r", b, 16.0f);
    const Rect cylinder{0.0f, 0.0f, 16.0f, 22.0f};
    for (float cx : {b.x + b.w * 0.25f, b.right() - b.w * 0.25f})
        fx.blit(S::PartsTall, "cylinder", 0, {cx - 8.0f, b.y + 3.0f, 16.0f, b.h - 10.0f}, Color::white(), BlendMode::Alpha, &cylinder);
    const bool lit = busy_ && static_cast<int>(ctx.time * 8.0f) % 2 == 0;
    const Vec2 lamp{b.center().x, b.y + b.h * 0.45f};
    const Rect lampPart{0.0f, 0.0f, 8.0f, 8.0f};
    fx.blit(S::Parts, "press_lamp", lit ? 1 : 0, Rect::fromCenter(lamp, {8.0f, 8.0f}), Color::white(), BlendMode::Alpha, &lampPart);
    if (lit) {
        ctx.r.drawWorldGlow(lamp, 12.0f, Color{255, 80, 50, 200});
        ctx.lights.add(lamp, 60.0f, Color{255, 80, 50, 255});
    }
    if (!busy_) {
        // Its head at rest.
        AttackFx afx(ctx);
        const float head = BossHazards::Press::kHead, piece = 16.0f, cy = b.bottom() + head * 0.5f;
        afx.sprite(AttackFx::Sheet::Press, "head_l", 0, {b.x + piece * 0.5f, cy}, {piece, head});
        for (float x = b.x + piece; x < b.right() - piece; x += piece)
            afx.sprite(AttackFx::Sheet::Press, "head_m", 0, {x + piece * 0.5f, cy}, {piece, head});
        afx.sprite(AttackFx::Sheet::Press, "head_r", 0, {b.right() - piece * 0.5f, cy}, {piece, head});
    }
}

void ValveSpotEntity::update(GameWorld& w, float dt) {
    // Display only: a valve of the stalled Titan waits here.
    color_ = foundryLight(w);
    float want = 0.0f;
    if (const Enemy* b = w.activeBoss(); b && b->alive() && b->isTitan() && b->stalled())
        for (uint32_t id : b->valves())
            if (const Enemy* v = w.findEnemy(id); v && v->alive() && v->box.intersects(box.expanded(8.0f))) want = 1.0f;
    glow_ = approach(glow_, want, dt * 3.0f);
}

void ValveSpotEntity::render(RenderContext& ctx) {
    // A pipe coming out of the wall (or the floor of its ledge), a flange, a pressure gauge.
    // Lot D of the textures: the pipe, its flanges and gauge are a frame of crypt_altar (the spot's 32 x 32 at (8, 8) of
    // its 48 x 40), the gauge's needle a frame of level_parts, turned (WorldFx).
    using S = WorldFx::Sheet;
    WorldFx fx(ctx);
    const Rect b = box;
    const float cx = b.center().x;
    const float sx = b.w / 32.0f, sy = b.h / 32.0f;
    fx.blit(S::Altar, "valve", 0, {b.x - 8.0f * sx, b.y - 8.0f * sy, 48.0f * sx, 40.0f * sy});
    const Vec2 gauge{cx + 9.0f * sx, b.y + b.h * 0.55f};
    const float ang = -2.4f + 3.2f * std::min(1.0f, glow_ + 0.2f * dmath::sin(ctx.time * 9.0f) * glow_);
    const Rect needle{0.0f, 0.0f, 8.0f, 8.0f};
    const Vec2 pivot{4.0f * sx, 3.5f * sy};  // its axis (pixel 4, row 3) on the gauge's centre
    fx.blit(S::Parts, "needle", 0, {gauge.x - pivot.x, gauge.y - pivot.y, 8.0f * sx, 8.0f * sy}, Color{200, 40, 30, 255}, BlendMode::Alpha, &needle,
            ang * 57.29578f, &pivot);
    if (glow_ > 0.01f) {
        const float pulse = 0.5f + 0.5f * dmath::sin(ctx.time * 6.0f);
        ctx.r.drawWorldGlow({cx, b.y + b.h * 0.3f}, 18.0f + 6.0f * pulse, color_.withAlpha(static_cast<uint8_t>(110 * glow_)));
        ctx.lights.add({cx, b.y}, 70.0f * glow_, color_);
    }
}

// --------------------------------------------------------------- power gate

void PowerGateEntity::init(GameWorld& w) {
    power_ = obj_.propStr("power", "dash");
    uint32_t tags = ColliderTag::Gate;
    if (power_ == "dash") tags |= ColliderTag::Breakable;
    if (power_ == "teleport") tags |= ColliderTag::Phase;
    if (power_ == "shield") tags |= ColliderTag::ShieldPass;
    collider_ = w.physics().add(box, ColliderKind::Solid, tags, this);
    if (power_ == "dash" || power_ == "impulse") sprite_.load(w.resources(), "animations/breakable_wall.json", "intact");
    if (power_ == "teleport") sprite_.load(w.resources(), "animations/phase_wall.json", "idle");
    if (power_ == "ground_pound") sprite_.load(w.resources(), "animations/cracked_floor.json", "intact");
    if (power_ == "time_slow") sprite_.load(w.resources(), "animations/clock_portcullis.json", "closed");
    if (power_ == "dash" && cristaux::inCaverns(w, box)) druse_ = w.resources().texture(cristaux::kSheet);
    beam_ = w.resources().texture("sprites/objects/laser_beam.png");
    icons_ = w.resources().texture("ui/icons_powers.png");
}

void PowerGateEntity::fixedUpdate(GameWorld& w, float dt) {
    hintCooldown_ = std::max(0.0f, hintCooldown_ - dt);
    if (closing_.waiting && closing_.ready(w)) form(w);  // 2.80: the whole team is through
    if (power_ == "time_slow") {
        clockStep(w, dt);
        return;
    }
    if (broken_) return;
    sprite_.anim.update(dt);
    // Plasma curtains hurt when crossed without the shield.
    if (power_ == "shield")
        w.forEachPlayer([&](Player& p) {  // 2.62: every player of a team (alone: the only one)
            if (!p.alive() || p.shieldActive() || p.forme() == outremonde::Forme::Ombre || !box.expanded(1).intersects(p.box)) return;
            DamageInfo d;
            d.amount = 1;
            d.type = DamageType::Hazard;
            d.source = box.center();
            w.damagePlayer(d);
            if (hintCooldown_ <= 0.0f) {
                // 2.131: a team is told once per gate (shown to all), whoever touches it first.
                if (w.teamNotice("gate:" + id())) w.hint("Un rideau de plasma : activez le Bouclier pour le traverser.", 3.0f);
                hintCooldown_ = 6.0f;
            }
        });
    if (power_ == "teleport" && hintCooldown_ <= 0.0f &&
        w.anyPlayerWhere([&](const Player& p) { return box.expanded(4).intersects(p.box) && !p.hasPower("teleport"); })) {
        if (w.teamNotice("gate:" + id())) w.hint("Cette barrière de phase semble traversable... par téléportation.", 3.0f);
        hintCooldown_ = 8.0f;
    }
}

void PowerGateEntity::clockStep(GameWorld& w, float dt) {
    // The herse d'horloge: its bars rise while time is slowed and a player is within 12 tiles of it (the Ralenti
    // temporel cast near it), and fall again once the slow is over, never on someone standing under it. Opened by a
    // lever or an event (« open »), it stays up.
    sprite_.anim.update(w.timeSlowRemaining() > 0.0f ? dt * 0.35f : dt);
    lift_ = std::clamp(lift_ + (broken_ ? dt : -dt) * 4.0f, 0.0f, 1.0f);
    if (opened_) return;
    const Vec2 c = box.center();
    const bool near = w.anyPlayerWhere([&](const Player& p) {
        // from the nearest point of the gate (a herse may stand a whole room tall)
        const Vec2 q = p.center();
        const float dx = std::max({box.x - q.x, 0.0f, q.x - box.right()}), dy = std::max({box.y - q.y, 0.0f, q.y - box.bottom()});
        return p.alive() && dx * dx + dy * dy <= 192.0f * 192.0f;
    });
    const bool slowed = w.timeSlowRemaining() > 0.0f && near;
    if (slowed && !broken_) {
        broken_ = true;
        w.physics().setEnabled(collider_, false);
        w.playSound("sounds/lever.wav", c, 0.8f);
        w.particles().emit("block_sparks", {c.x, box.bottom() - 4.0f}, 0.6f);
    } else if (!slowed && broken_ && !w.anyPlayerWhere([&](const Player& p) { return box.expanded(1).intersects(p.box); })) {
        broken_ = false;
        w.physics().setEnabled(collider_, true);
        w.playSound("sounds/door_open.wav", c, 0.7f, 0.8f);
        w.shake(0.12f);
    }
    hintCooldown_ = std::max(0.0f, hintCooldown_ - dt);
    if (!broken_ && hintCooldown_ <= 0.0f && w.anyPlayerWhere([&](const Player& p) { return box.expanded(10).intersects(p.box); })) {
        if (w.teamNotice("gate:" + id()))
            w.hint(w.player().hasPower("time_slow")
                       ? "Une herse d'horloge : ralentis le temps (Ralenti temporel) près d'elle, et elle se lève le temps du ralenti."
                       : "Une herse d'horloge, réglée trop vite pour toi : il faudrait pouvoir ralentir le temps.",
                   4.0f);
        hintCooldown_ = 8.0f;
    }
}

void PowerGateEntity::destroy(GameWorld& w) {
    broken_ = true;
    w.physics().setEnabled(collider_, false);
    const char* fx = power_ == "dash" ? "crystal_shatter"
                     : (power_ == "impulse" || power_ == "ground_pound") ? "rock_shatter"
                                                                        : "barrier_dissolve";
    w.particles().emit(fx, box.center(), std::max(1.0f, box.h / 48.0f));
    w.playSound(power_ == "wave" ? "sounds/door_open.wav" : "sounds/explosion.wav", box.center(), 0.8f);
    w.shake(0.3f);  // 2.129: whoever broke it (its blow: its view only), else the world's there
    w.hitStop(0.05f);
    w.emit(id(), "activate");
}

bool PowerGateEntity::onPowerHit(GameWorld& w, const std::string& power, const Rect& area) {
    if (broken_ || !area.intersects(box.expanded(2))) return false;
    if (power == power_ && (power_ == "dash" || power_ == "wave" || power_ == "impulse" || power_ == "ground_pound")) {
        destroy(w);
        return true;
    }
    if (power == "charge_shot" && power_ == "wave") {
        destroy(w);
        return true;
    }
    if (power == "melee" && (power_ == "dash" || power_ == "impulse" || power_ == "ground_pound") && hintCooldown_ <= 0.0f) {
        crack_ = 1.0f;
        w.particles().emit("block_sparks", area.center(), 0.7f);
        w.playSound("sounds/shield_block.wav", area.center(), 0.6f);
        if (w.teamNotice("gate:" + id()))
            w.hint(w.outremonde && w.outremonde->trouve(power_) && !w.player().hasPower(power_) &&
                           std::find(w.outremonde->equipes.begin(), w.outremonde->equipes.end(), power_) == w.outremonde->equipes.end()
                       ? "Tu as le pouvoir qu'il faut : équipe-le depuis la pause, onglet « Pouvoirs »."
                   : power_ == "dash"    ? "Ce cristal est trop solide... un Dash pourrait le briser."
                   : power_ == "impulse" ? "Cette roche fissurée cédera sous une Impulsion."
                                         : "Ce sol fissuré cédera sous une Frappe sismique (Bas + Attaque en l'air).",
                   3.0f);
        hintCooldown_ = 5.0f;
    }
    return false;
}

void PowerGateEntity::form(GameWorld& w) {
    closing_.waiting = false;
    broken_ = false;
    w.physics().setEnabled(collider_, true);
}

bool PowerGateEntity::handleAction(GameWorld& w, const std::string& action, const Json& params) {
    if (power_ == "time_slow" && (action == "break" || action == "open" || action == "disable")) {
        opened_ = true;  // the herse kept up
        closing_.waiting = false;
        if (!broken_) {
            broken_ = true;
            w.physics().setEnabled(collider_, false);
        }
        return true;
    }
    if (power_ == "time_slow" && (action == "close" || action == "enable")) {
        opened_ = false;  // back to its rule: it falls once the slow is over
        return true;
    }
    if (action == "break" || action == "open" || action == "disable") {
        closing_.waiting = false;
        if (!broken_) destroy(w);
        return true;
    }
    if (action == "close" || action == "enable") {
        // 2.80 (rules of cooperation 4): formed again behind a team once the whole team is through it.
        if (!broken_ || closing_.ask(w, box, params)) form(w);
        return true;
    }
    return false;
}

void PowerGateEntity::onPlayerRespawn(GameWorld& w) {
    if (power_ == "time_slow") return;  // it follows the slow: nothing to undo
    if (broken_ && obj_.prop<bool>("respawn", false)) {
        broken_ = false;
        w.physics().setEnabled(collider_, true);
    }
}

void PowerGateEntity::render(RenderContext& ctx) {
    if (power_ == "time_slow") {
        // The herse d'horloge: iron bars tiled down from the top of the gate, drawn up to a fifth of it while raised, the
        // cog of its rack at its bottom edge.
        if (!sprite_.set || !sprite_.set->texture) return;
        const auto* bars = sprite_.set->clip("closed");
        const auto* cog = sprite_.set->clip("cog");
        if (!bars) return;
        const int frame = std::max(0, sprite_.anim.frame());
        const Rect src = sprite_.set->frameRect(*bars, frame % std::max(1, bars->frameCount()));
        const float shown = box.h * (1.0f - 0.8f * (ctx.editor ? 0.0f : lift_));
        const float bottom = box.y + shown;
        for (float y = box.y; y < bottom - 0.5f; y += src.h) {
            const float h = std::min(src.h, bottom - y);
            for (float x = box.x; x < box.right() - 0.5f; x += src.w) {
                const float wd = std::min(src.w, box.right() - x);
                const Rect s{src.x, src.y + src.h - h, wd, h};
                ctx.r.drawWorldTexture(*sprite_.set->texture, &s, {x, y, wd, h});
            }
        }
        if (cog) {
            const Rect cs = sprite_.set->frameRect(*cog, frame % std::max(1, cog->frameCount()));
            ctx.r.drawWorldTexture(*sprite_.set->texture, &cs, Rect::fromCenter({box.center().x, bottom - 2.0f}, {cs.w, cs.h}));
        }
        ctx.lights.add({box.center().x, bottom}, 46.0f, {232, 184, 120, 255});
        return;
    }
    if (broken_ && !ctx.editor) return;
    Color iconTint{255, 255, 255, 150};
    if (druse_) {
        // Simulation 52: in the Cavernes de cristal, the caverns' own druse (tools/assetgen/environment/cristaux_cavernes.py).
        cristaux::draw(ctx, *druse_, cristaux::kRowDruse + (crack_ > 0 ? 1 : 0), box, box.x * 0.01f, Color::white());
        ctx.lights.add(box.center(), std::max(box.w, box.h) * 0.8f, Color{120, 220, 255, 80});
    } else if (power_ == "dash" || power_ == "impulse" || power_ == "ground_pound") {
        // Tile the crystal wall / cracked slab vertically and horizontally to the gate size.
        if (sprite_.set && sprite_.set->texture) {
            const auto* clip = sprite_.set->clip(crack_ > 0 ? "cracked" : "intact");
            if (!clip) clip = sprite_.set->clip("intact");
            Rect src = clip ? sprite_.set->frameRect(*clip, 0) : Rect{0, 0, 32, 64};
            Color tint = power_ == "impulse" ? Color{255, 200, 150, 255} : Color::white();
            for (float y = box.y; y < box.bottom() - 1; y += src.h) {
                float h = std::min(src.h, box.bottom() - y);
                for (float x = box.x; x < box.right() - 1; x += src.w) {
                    float wdt = std::min(src.w, box.right() - x);
                    Rect s{src.x, src.y + src.h - h, wdt, h};
                    ctx.r.drawWorldTexture(*sprite_.set->texture, &s, {x, y, wdt, h}, tint);
                }
            }
            Color glow = power_ == "dash" ? Color{176, 76, 255, 70} : Color{255, 179, 71, 70};
            ctx.lights.add(box.center(), std::max(box.w, box.h) * 0.8f, glow);
        }
    } else if (power_ == "teleport") {
        if (sprite_.set && sprite_.set->texture) {
            Rect src = sprite_.anim.sourceRect();
            for (float y = box.y; y < box.bottom() - 1; y += src.h) {
                float h = std::min(src.h, box.bottom() - y);
                Rect s{src.x, src.y, src.w, h};
                ctx.r.drawWorldTexture(*sprite_.set->texture, &s, {box.center().x - src.w * 0.5f, y, src.w, h},
                                       Color::white(), BlendMode::Additive);
            }
        }
        ctx.lights.add(box.center(), box.h * 0.7f, {176, 76, 255, 255});
    } else if (beam_) {
        // Energy barrier (wave) or plasma curtain (shield): vertical animated beams.
        bool shield = power_ == "shield";
        Color c = shield ? Color{255, 100, 200, 220} : Color{57, 240, 216, 220};
        int frame = static_cast<int>(ctx.time * 12.0f) % 4;
        Rect src{frame * 16.0f, 0, 16, 8};
        float cx = box.center().x;
        for (float y = box.y; y < box.bottom(); y += 16.0f) {
            float h = std::min(16.0f, box.bottom() - y);
            Vec2 pivot{8.0f * ctx.r.view().scale, 4.0f * ctx.r.view().scale};
            (void)pivot;
            ctx.r.drawWorldTexture(*beam_, &src, {cx - h * 0.5f, y + h * 0.5f - 4.0f, h, std::min(box.w, 8.0f)}, c,
                                   BlendMode::Additive, false, 90.0f);
        }
        // Its haze over the whole gate: a soft column (its bright body half its width: the gate's).
        AttackFx(ctx).column({cx - box.w, box.y, box.w * 2.0f, box.h}, c.withAlpha(46));
        ctx.lights.add(box.center(), box.h * 0.6f, c);
        iconTint = c;
    }
    // Power symbol hovering over the gate.
    if (icons_ && !broken_) {
        int idx = power_ == "dash" ? 0 : power_ == "wave" ? 1 : power_ == "shield" ? 2 : power_ == "impulse" ? 3 : power_ == "ground_pound" ? 6 : 4;
        Rect src{idx * 32.0f, 0, 32, 32};
        float pulse = 0.6f + 0.4f * dmath::sin(ctx.time * 3.0f);
        ctx.r.drawWorldTexture(*icons_, &src, Rect::fromCenter(box.center(), {12, 12}), iconTint.withAlphaF(0.55f * pulse));
    }
}

// --------------------------------------------------------------- bounce pad

void BouncePadEntity::init(GameWorld& w) { sprite_.load(w.resources(), "animations/bounce_pad.json", "idle"); }

void BouncePadEntity::update(GameWorld& /*w*/, float dt) { sprite_.anim.update(dt); }

void BouncePadEntity::onPlayerStay(GameWorld& w, float dt) {
    cooldown_ = std::max(0.0f, cooldown_ - dt);
    Player& p = w.player();
    if (cooldown_ > 0.0f || p.vel.y < -10.0f) return;
    if (p.box.bottom() > box.y + 10.0f) return;
    float power = obj_.prop<float>("power", 430.0f);
    p.launch(w, {p.vel.x, -power}, true);
    cooldown_ = 0.2f;
    sprite_.anim.play("bounce", true);
    w.playSound("sounds/bounce.wav", box.center(), 0.9f, w.fxRng().range(0.95f, 1.05f));
    w.particles().emit("bounce_spores", {box.center().x, box.y + 4}, 1.0f);
    w.emit(id(), "activate");
}

void BouncePadEntity::render(RenderContext& ctx) {
    sprite_.draw(ctx, box.bottomCenter());
    ctx.lights.add(box.center(), 40.0f, {224, 138, 255, 255});
}

// ------------------------------------------------------------------ ladder

void LadderEntity::init(GameWorld& w) {
    // The growing vine's ladder (16 px wide, leaves for rungs): the decor's hanging vine, 3 px wide, read as no ladder at all.
    tex_ = w.resources().texture("sprites/objects/clockwork/flash_vine.png");
}

void LadderEntity::onPlayerStay(GameWorld& w, float /*dt*/) {
    w.player().onLadder = true;
    w.player().ladderRect = box;
}

void LadderEntity::render(RenderContext& ctx) {
    if (tex_) {  // its first row, the green one (forest and roots, where the ladders are); col 0 the stem, col 16 its tip on top
        const int cols = std::max(1, static_cast<int>(std::round(box.w / 16.0f)));
        for (int c = 0; c < cols; ++c)
            for (float y = box.y; y < box.bottom() - 1; y += 16.0f) {
                const float h = std::min(16.0f, box.bottom() - y);
                const Rect sr{y == box.y ? 16.0f : 0.0f, 0.0f, 16.0f, h};
                ctx.r.drawWorldTexture(*tex_, &sr, {box.x + c * box.w / cols, y, box.w / cols, h});
            }
    }  // without the sheet: nothing (never a plain rectangle)
    ctx.lights.add(box.center(), box.h * 0.4f, {31, 138, 106, 255});
}

}  // namespace cosmic
