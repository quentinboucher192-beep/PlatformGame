// 2.176, the mechanics of the editor (docs/LEVEL_FORMAT.md « Mécaniques 2.176 »): the colour blocks and their switch,
// the platforms on a beat, the floor boosts. Their rules are simulation (fixedUpdate, the level's clock); their looks
// display only.

#include <algorithm>
#include <cmath>

#include "engine/core/DetMath.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"

namespace cosmic {

namespace {
const Color kRed{255, 84, 104, 255};
const Color kBlue{80, 150, 255, 255};

/// A block of the mechanics: its body filled when solid, only its dashed outline when not.
void drawMechBlock(RenderContext& ctx, const Rect& b, Color c, bool solid, float flash) {
    if (solid) {
        ctx.r.fillWorldRect(b, Color{static_cast<uint8_t>(c.r / 3), static_cast<uint8_t>(c.g / 3), static_cast<uint8_t>(c.b / 3), 255});
        ctx.r.fillWorldRect({b.x + 2.0f, b.y + 2.0f, b.w - 4.0f, b.h - 4.0f}, c.withAlphaF(0.75f));
        for (float x = b.x + 8.0f; x < b.right() - 4.0f; x += 16.0f)
            for (float y = b.y + 8.0f; y < b.bottom() - 4.0f; y += 16.0f) ctx.r.fillWorldRect({x - 1.5f, y - 1.5f, 3.0f, 3.0f}, Color{255, 255, 255, 120});
        ctx.r.drawWorldRect(b, Color{255, 255, 255, 160}, 1.0f);
    } else {
        for (float x = b.x; x < b.right(); x += 8.0f) {
            ctx.r.fillWorldRect({x, b.y, std::min(4.0f, b.right() - x), 1.5f}, c.withAlphaF(0.6f));
            ctx.r.fillWorldRect({x, b.bottom() - 1.5f, std::min(4.0f, b.right() - x), 1.5f}, c.withAlphaF(0.6f));
        }
        for (float y = b.y; y < b.bottom(); y += 8.0f) {
            ctx.r.fillWorldRect({b.x, y, 1.5f, std::min(4.0f, b.bottom() - y)}, c.withAlphaF(0.6f));
            ctx.r.fillWorldRect({b.right() - 1.5f, y, 1.5f, std::min(4.0f, b.bottom() - y)}, c.withAlphaF(0.6f));
        }
    }
    if (flash > 0.0f) ctx.r.fillWorldRect(b, Color{255, 255, 255, static_cast<uint8_t>(160 * std::clamp(flash, 0.0f, 1.0f))}, BlendMode::Additive);
    if (solid) ctx.lights.add(b.center(), std::max(b.w, b.h) * 0.6f, c);
}
}  // namespace

// -------------------------------------------------------------- colour blocks

void ColorBlockEntity::init(GameWorld& w) {
    red_ = obj_.propStr("color", "red") != "blue";
    collider_ = w.physics().add(box, ColliderKind::Solid, ColliderTag::None, this);
    want_ = solid_ = red_;  // red is on at the start
    w.physics().setEnabled(collider_, solid_);
}

void ColorBlockEntity::setOn(bool redOn) {
    want_ = red_ == redOn;
    flash_ = 1.0f;
}

void ColorBlockEntity::fixedUpdate(GameWorld& w, float dt) {
    flash_ = std::max(0.0f, flash_ - dt * 4.0f);
    if (want_ == solid_) return;
    // Gone at once; back only when no player stands inside it.
    if (want_ && w.playerIn(box)) return;
    solid_ = want_;
    w.physics().setEnabled(collider_, solid_);
}

void ColorBlockEntity::onPlayerRespawn(GameWorld&) { setOn(true), flash_ = 0.0f; }

bool ColorBlockEntity::handleAction(GameWorld& w, const std::string& action, const Json&) {
    if (action != "toggle" && action != "activate") return false;
    ColorSwitchEntity::swapAll(w, !want_ == red_);  // the colour that is not on now
    return true;
}

void ColorBlockEntity::render(RenderContext& ctx) { drawMechBlock(ctx, box, red_ ? kRed : kBlue, solid_ || ctx.editor, flash_); }

void ColorSwitchEntity::swapAll(GameWorld& w, bool redOn) {
    for (auto& e : w.entities()) {
        if (auto* b = dynamic_cast<ColorBlockEntity*>(e.get())) b->setOn(redOn);
        if (auto* s = dynamic_cast<ColorSwitchEntity*>(e.get())) s->red_ = redOn, s->flash_ = 1.0f;
    }
}

void ColorSwitchEntity::onPlayerEnter(GameWorld& w) {
    swapAll(w, !red_);
    w.playSound("sounds/lever.wav", box.center(), 0.9f, red_ ? 1.2f : 0.9f);
    w.emit(id(), "activate", {{"red", red_}});
}

bool ColorSwitchEntity::handleAction(GameWorld& w, const std::string& action, const Json&) {
    if (action != "toggle" && action != "activate") return false;
    swapAll(w, !red_);
    return true;
}

void ColorSwitchEntity::onPlayerRespawn(GameWorld&) { red_ = true; }

void ColorSwitchEntity::fixedUpdate(GameWorld&, float dt) { flash_ = std::max(0.0f, flash_ - dt * 3.0f); }

void ColorSwitchEntity::render(RenderContext& ctx) {
    // A button half red, half blue: the colour on now lit, with a ring of it.
    const Color on = red_ ? kRed : kBlue, off = red_ ? kBlue : kRed;
    const Vec2 c = box.center();
    const float r = std::min(box.w, box.h) * 0.5f;
    ctx.r.fillWorldCircle(c, r, Color{20, 24, 36, 255});
    ctx.r.fillWorldCircle(c, r * 0.72f, off.withAlphaF(0.35f));
    ctx.r.fillWorldCircle(c, r * (0.5f + 0.1f * dmath::sin(ctx.time * 5.0f)), on);
    ctx.r.drawWorldCircle(c, r, on, 1.5f);
    if (flash_ > 0.0f) ctx.r.drawWorldGlow(c, r * (2.0f + 2.0f * (1.0f - flash_)), on.withAlphaF(flash_));
    ctx.lights.add(c, r * 3.0f, on);
}

// -------------------------------------------------------------- beat platforms

void BeatPlatformEntity::init(GameWorld& w) {
    collider_ = w.physics().add(box, ColliderKind::Solid, ColliderTag::None, this);
    solid_ = phase(w) < obj_.prop<float>("on", 1.5f);
    w.physics().setEnabled(collider_, solid_);
}

float BeatPlatformEntity::phase(const GameWorld& w) const {
    const float period = std::max(0.2f, obj_.prop<float>("period", 3.0f));
    const float t = w.time() + obj_.prop<float>("offset", 0.0f);
    return t - std::floor(t / period) * period;
}

void BeatPlatformEntity::fixedUpdate(GameWorld& w, float) {
    time_ = w.time();
    const bool want = phase(w) < std::max(0.1f, obj_.prop<float>("on", 1.5f));
    if (want == solid_) return;
    if (want && w.playerIn(box)) return;  // never appears inside a player: it waits for the next beat
    solid_ = want;
    w.physics().setEnabled(collider_, solid_);
    w.playSound(solid_ ? "sounds/story_tick.wav" : "sounds/story_tock.wav", box.center(), 0.6f);
    if (solid_) w.particles().emit("reform", box.center(), std::max(1.0f, box.w / 48.0f));
}

void BeatPlatformEntity::render(RenderContext& ctx) {
    const Color c{255, 200, 90, 255};
    const float on = std::max(0.1f, obj_.prop<float>("on", 1.5f));
    const float period = std::max(0.2f, obj_.prop<float>("period", 3.0f));
    const float t = time_ + obj_.prop<float>("offset", 0.0f);
    const float ph = t - std::floor(t / period) * period;
    const float warn = obj_.prop<float>("warn", 0.6f);
    // Blinking in its last « warn » seconds.
    const bool blink = solid_ && ph > on - warn && std::fmod(ph, 0.2f) < 0.1f;
    drawMechBlock(ctx, box, blink ? Color{255, 255, 255, 255} : c, solid_ || ctx.editor, 0.0f);
    if (!solid_ && !ctx.editor) {
        // Where it comes back: its outline filling as the beat nears.
        const float k = std::clamp((ph - on) / std::max(0.1f, period - on), 0.0f, 1.0f);
        ctx.r.fillWorldRect({box.x, box.bottom() - 2.0f, box.w * k, 2.0f}, c.withAlphaF(0.8f));
    }
}

// -------------------------------------------------------------- floor boosts

void BoostPadEntity::fixedUpdate(GameWorld& w, float dt) {
    // Laid like a conveyor (its top on the surface): whoever stands on it is thrown along « dir ».
    flash_ = std::max(0.0f, flash_ - dt * 3.0f);
    const float dir = obj_.propStr("dir", "right") == "left" ? -1.0f : 1.0f;
    const float speed = obj_.prop<float>("speed", 520.0f);
    w.forEachPlayer([&](Player& p) {
        if (!p.alive() || !p.grounded()) return;
        const float cx = p.box.center().x;
        if (std::abs(p.box.bottom() - box.y) > 3.0f || cx < box.x || cx > box.right() || p.vel.x * dir >= speed) return;
        p.vel.x = dir * speed;
        p.facing = dir;
        if (flash_ <= 0.0f) {
            w.playSound("sounds/dash.wav", box.center(), 0.7f, 1.2f);
            w.particles().emit("dash_trail", {cx, box.y}, 1.0f);
            w.emit(id(), "activate");
        }
        flash_ = 1.0f;
    });
}

void BoostPadEntity::render(RenderContext& ctx) {
    // A strip of chevrons running along « dir », brighter when Nova was just thrown.
    const float dir = obj_.propStr("dir", "right") == "left" ? -1.0f : 1.0f;
    const Color c{57, 240, 216, 255};
    ctx.r.fillWorldRect(box, Color{12, 40, 48, 230});
    const float scroll = std::fmod(ctx.time * 40.0f, 12.0f) * dir;
    for (float x = box.x - 12.0f + scroll; x < box.right(); x += 12.0f) {
        if (x < box.x - 1.0f || x + 6.0f > box.right() + 1.0f) continue;
        const float tip = dir > 0 ? x + 6.0f : x;
        const float back = dir > 0 ? x : x + 6.0f;
        ctx.r.drawWorldLine({back, box.y + 1.0f}, {tip, box.center().y}, c.withAlphaF(0.85f), 1.5f);
        ctx.r.drawWorldLine({tip, box.center().y}, {back, box.bottom() - 1.0f}, c.withAlphaF(0.85f), 1.5f);
    }
    ctx.lights.add(box.center(), box.w * 0.6f + 30.0f * flash_, c);
}

// -------------------------------------------------------------- push blocks

void PushBlockEntity::init(GameWorld& w) {
    home_ = box;
    collider_ = w.physics().add(box, ColliderKind::Solid, ColliderTag::None, this, true);
}

void PushBlockEntity::place(GameWorld& w, const Rect& b, Vec2 vel) {
    box = b;
    w.physics().setDynamicBox(collider_, box, vel);
}

void PushBlockEntity::fixedUpdate(GameWorld& w, float dt) {
    const float speed = obj_.prop<float>("speed", 110.0f);
    float push = 0.0f;
    w.forEachPlayer([&](Player& p) {
        if (!p.alive() || !p.grounded() || p.box.bottom() <= box.y + 2.0f || p.box.y >= box.bottom() - 2.0f) return;
        if (p.moveX > 0.3f && std::abs(p.box.right() - box.x) < 2.0f) push = speed;
        if (p.moveX < -0.3f && std::abs(p.box.x - box.right()) < 2.0f) push = -speed;
    });
    pushed_ = push != 0.0f ? 1.0f : std::max(0.0f, pushed_ - dt * 4.0f);
    vy_ = std::min(vy_ + 1800.0f * dt, 900.0f);
    // It moves itself without bumping into its own collider, then never ends inside a player.
    w.physics().setEnabled(collider_, false);
    Rect b = box;
    const MoveResult r = w.physics().move(b, {push * dt, vy_ * dt});
    w.physics().setEnabled(collider_, true);
    if (r.hitBottom || r.hitTop) vy_ = 0.0f;
    bool blocked = false;
    w.forEachPlayer([&](Player& p) { blocked = blocked || (p.alive() && p.box.intersects(b)); });
    if (blocked) {
        b = box;
        vy_ = 0.0f;
    }
    if (std::abs(b.x - box.x) > 0.01f && r.hitBottom && static_cast<int>(w.time() * 8.0f) != static_cast<int>((w.time() - dt) * 8.0f))
        w.particles().emit("dust_run", {push > 0 ? b.x : b.right(), b.bottom()}, 0.6f);
    place(w, b, {(b.x - box.x) / dt, (b.y - box.y) / dt});
}

void PushBlockEntity::onPlayerRespawn(GameWorld& w) {
    vy_ = 0.0f;
    place(w, home_, {});
}

bool PushBlockEntity::handleAction(GameWorld& w, const std::string& action, const Json&) {
    if (action != "reset") return false;
    onPlayerRespawn(w);
    return true;
}

void PushBlockEntity::render(RenderContext& ctx) {
    // A riveted crate: dark frame, warm planks, a cross brace.
    const Rect b = box;
    ctx.r.fillWorldRect(b, Color{58, 40, 28, 255});
    ctx.r.fillWorldRect({b.x + 3.0f, b.y + 3.0f, b.w - 6.0f, b.h - 6.0f}, Color{150, 104, 62, 255});
    for (float y = b.y + 3.0f + 10.0f; y < b.bottom() - 4.0f; y += 10.0f) ctx.r.fillWorldRect({b.x + 3.0f, y, b.w - 6.0f, 1.0f}, Color{110, 74, 44, 255});
    ctx.r.drawWorldLine({b.x + 4.0f, b.y + 4.0f}, {b.right() - 4.0f, b.bottom() - 4.0f}, Color{86, 58, 36, 255}, 3.0f);
    ctx.r.drawWorldLine({b.right() - 4.0f, b.y + 4.0f}, {b.x + 4.0f, b.bottom() - 4.0f}, Color{86, 58, 36, 255}, 3.0f);
    for (Vec2 c : {Vec2{b.x + 4.0f, b.y + 4.0f}, Vec2{b.right() - 4.0f, b.y + 4.0f}, Vec2{b.x + 4.0f, b.bottom() - 4.0f}, Vec2{b.right() - 4.0f, b.bottom() - 4.0f}})
        ctx.r.fillWorldCircle(c, 1.8f, Color{200, 190, 170, 255});
    ctx.r.drawWorldRect(b, Color{30, 20, 14, 255}, 1.0f);
    if (pushed_ > 0.0f) ctx.lights.add(b.center(), b.w * 0.5f, Color{255, 200, 140, static_cast<uint8_t>(80 * pushed_)});
}

}  // namespace cosmic
