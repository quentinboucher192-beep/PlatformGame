// 2.176, the mechanics of the editor (docs/LEVEL_FORMAT.md « Mécaniques 2.176 »): the colour blocks and their switch,
// the platforms on a beat, the floor boosts. Their rules are simulation (fixedUpdate, the level's clock); their looks
// display only.

#include <algorithm>
#include <cmath>

#include "engine/core/DetMath.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/WorldFx.h"
#include "game/gameplay/entities/Entities.h"
#include "game/gameplay/entities/Mechanics6.h"
#include "game/gameplay/entities/Parcours.h"

namespace cosmic {

namespace {
const Color kRed{255, 84, 104, 255};
const Color kBlue{80, 150, 255, 255};
const Color kGreen{110, 230, 140, 255};  // 2.221: a passage

/// A block of the mechanics: its body filled when solid, only its dashed outline when not.
void drawMechBlock(RenderContext& ctx, const Rect& b, Color c, bool solid, float flash, const mechart::Look& look,
                   const char* glyph, uint32_t seed) {
    if (solid) {
        // 2.181: panels of its colour (a variant per cell), a riveted frame of the planet's metal, its sign in the middle.
        mechart::tile(ctx, "panel", 3, b, seed, Color::lerp(c, Color::white(), 0.15f));
        mechart::rim(ctx, b, mechart::metal(look));
        const float g = std::min({16.0f, b.w - 6.0f, b.h - 6.0f});
        if (g >= 6.0f) mechart::draw(ctx, glyph, Rect::fromCenter(b.center(), {g, g}), Color{255, 255, 255, 190});
    } else {
        // 2.206: phased out, the block itself faint and breathing (a dashed outline before: it looked unfinished).
        const float a = 0.2f + 0.06f * std::sin(ctx.time * 3.0f + static_cast<float>(seed % 97u));
        mechart::tile(ctx, "panel", 3, b, seed, Color::lerp(c, Color::white(), 0.15f).withAlphaF(a));
        mechart::rim(ctx, b, mechart::metal(look).withAlphaF(a + 0.12f));
    }
    if (flash > 0.0f) WorldFx(ctx).zone(b, Color{255, 255, 255, static_cast<uint8_t>(160 * std::clamp(flash, 0.0f, 1.0f))}, BlendMode::Additive);
    if (solid) ctx.lights.add(b.center(), std::max(b.w, b.h) * 0.6f, c);
}
}  // namespace

// -------------------------------------------------------------- colour blocks

void ColorBlockEntity::init(GameWorld& w) {
    passage_ = obj_.propStr("color", "red") == "green";
    red_ = obj_.propStr("color", "red") == "red";
    look_ = mechart::lookNear(w, box);
    collider_ = w.physics().add(box, ColliderKind::Solid, ColliderTag::None, this);
    want_ = solid_ = red_;  // red is on at the start (a passage off)
    w.physics().setEnabled(collider_, solid_);
}

void ColorBlockEntity::setOn(bool redOn) {
    if (passage_) return;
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

void ColorBlockEntity::onPlayerRespawn(GameWorld&) {
    if (passage_) want_ = false;  // its lever starts again too
    setOn(true), flash_ = 0.0f;
}

bool ColorBlockEntity::handleAction(GameWorld& w, const std::string& action, const Json&) {
    if (passage_) {
        const bool was = want_;
        if (action == "open" || action == "on") want_ = true;
        else if (action == "close" || action == "off") want_ = false;
        else if (action == "toggle" || action == "activate") want_ = !want_;
        else return false;
        if (want_ != was) flash_ = 1.0f;
        return true;
    }
    if (action != "toggle" && action != "activate") return false;
    ColorSwitchEntity::swapAll(w, !want_ == red_, obj_.propStr("group"));  // the colour that is not on now
    return true;
}

void ColorBlockEntity::render(RenderContext& ctx) {
    drawMechBlock(ctx, box, passage_ ? kGreen : red_ ? kRed : kBlue, solid_ || ctx.editor, flash_, look_, "glyph_color", mechart::seedOf(id()));
}

void ColorSwitchEntity::swapAll(GameWorld& w, bool redOn, const std::string& group) {
    for (auto& e : w.entities()) {
        if (!group.empty() && e->object().propStr("group") != group) continue;
        if (auto* b = dynamic_cast<ColorBlockEntity*>(e.get())) b->setOn(redOn);
        if (auto* s = dynamic_cast<ColorSwitchEntity*>(e.get())) s->red_ = redOn, s->flash_ = 1.0f;
    }
}

void ColorSwitchEntity::onPlayerEnter(GameWorld& w) {
    swapAll(w, !red_, obj_.propStr("group"));
    w.playSound("sounds/lever.wav", box.center(), 0.9f, red_ ? 1.2f : 0.9f);
    w.emit(id(), "activate", {{"red", red_}});
}

bool ColorSwitchEntity::handleAction(GameWorld& w, const std::string& action, const Json&) {
    if (action != "toggle" && action != "activate") return false;
    swapAll(w, !red_, obj_.propStr("group"));
    return true;
}

void ColorSwitchEntity::onPlayerRespawn(GameWorld&) { red_ = true; }

void ColorSwitchEntity::fixedUpdate(GameWorld&, float dt) { flash_ = std::max(0.0f, flash_ - dt * 3.0f); }

void ColorSwitchEntity::render(RenderContext& ctx) {
    // A button half red, half blue: the colour on now lit, with a ring of it.
    const Color on = red_ ? kRed : kBlue;
    const Vec2 c = box.center();
    const float r = std::min(box.w, box.h) * 0.5f;
    const float pulse = 1.0f + 0.04f * dmath::sin(ctx.time * 5.0f);
    mechart::draw(ctx, red_ ? "switch_red" : "switch_blue", Rect::fromCenter(c, {2.0f * r * pulse, 2.0f * r * pulse}));
    if (flash_ > 0.0f) ctx.r.drawWorldGlow(c, r * (2.0f + 2.0f * (1.0f - flash_)), on.withAlphaF(flash_));
    ctx.lights.add(c, r * 3.0f, on);
}

// -------------------------------------------------------------- beat platforms

void BeatPlatformEntity::init(GameWorld& w) {
    look_ = mechart::lookNear(w, box);
    // 2.213: « oneway », crossed from below like a branch (the Outremonde's series of them, outremonde_garnir step 6)
    collider_ = w.physics().add(box, obj_.prop<bool>("oneway", false) ? ColliderKind::OneWay : ColliderKind::Solid,
                                ColliderTag::None, this);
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
    // 2.215 (display only): heard and seen near the camera only — the Outremonde's hundreds of them, awake once visited, would
    // take every voice of the mixer at the floor volume of a far sound (760 px: GameWorld::playSound's floor).
    if (distance(box.center(), w.camera().center()) > 760.0f) return;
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
    drawMechBlock(ctx, box, blink ? Color{255, 255, 255, 255} : c, solid_ || ctx.editor, 0.0f, look_, "glyph_beat", mechart::seedOf(id()));
    if (!solid_ && !ctx.editor) {
        // Where it comes back: its outline filling as the beat nears.
        const float k = std::clamp((ph - on) / std::max(0.1f, period - on), 0.0f, 1.0f);
        if (k > 0.0f) WorldFx(ctx).bar({box.x, box.bottom() - 1.0f}, {box.x + std::max(2.0f, box.w * k), box.bottom() - 1.0f}, 2.0f, c.withAlphaF(0.8f), BlendMode::Alpha);
    }
}

// -------------------------------------------------------------- floor boosts

void BoostPadEntity::init(GameWorld& w) { look_ = mechart::lookNear(w, box); }

void BoostPadEntity::fixedUpdate(GameWorld& w, float dt) {
    // Laid like a conveyor (its top on the surface): whoever stands on it is thrown along « dir ».
    flash_ = std::max(0.0f, flash_ - dt * 3.0f);
    const float dir = obj_.propStr("dir", "right") == "left" ? -1.0f : 1.0f;
    const float speed = obj_.prop<float>("speed", 520.0f);
    const float angle = std::clamp(obj_.prop<float>("angle", 0.0f), -90.0f, 90.0f);
    const auto thrown = [&](Vec2 at) {
        if (flash_ <= 0.0f) {
            w.playSound("sounds/dash.wav", box.center(), 0.7f, 1.2f);
            w.particles().emit("dash_trail", at, 1.0f);
            w.emit(id(), "activate");
        }
        flash_ = 1.0f;
    };
    if (angle != 0.0f) {
        // Les parcours: a turbo aimed « angle » degrees over the floor in « dir » (90: straight up). Whoever is in it, on
        // the ground or in the air, is brought up to its speed that way (each form its own way: surfaceFeel); the rest
        // of her speed is kept.
        const double a = static_cast<double>(angle) * 0.017453292519943295;
        const Vec2 d{dir * static_cast<float>(dmath::cos(a)), -static_cast<float>(dmath::sin(a))};
        const Rect zone{box.x, box.y - 4.0f, box.w, box.h + 4.0f};
        w.forEachPlayer([&](Player& p) {
            if (!p.alive() || p.respawning() || p.inPipe() || p.orbiting() || p.formes().rail || p.formes().inEarth || p.state() == PlayerState::Dash ||
                p.movementPower() || !p.box.intersects(zone))
                return;
            const float target = speed * surfaceFeel(p.mounted() ? outremonde::Forme::Nova : p.forme()).boost;
            const float now = p.vel.x * d.x + p.vel.y * d.y;
            if (now >= target) return;
            const Vec2 v = p.vel + d * (target - now);
            if (d.y < -0.1f)
                p.launch(w, v, false);  // off the ground
            else
                p.vel = v;
            if (std::abs(d.x) > 0.2f) p.facing = signf(d.x);
            thrown(p.box.center());
        });
        return;
    }
    w.forEachPlayer([&](Player& p) {
        if (!p.alive() || !p.grounded()) return;
        const float cx = p.box.center().x;
        if (std::abs(p.box.bottom() - box.y) > 3.0f || cx < box.x || cx > box.right() || p.vel.x * dir >= speed) return;
        p.vel.x = dir * speed;
        p.facing = dir;
        thrown({cx, box.y});
    });
}

void BoostPadEntity::render(RenderContext& ctx) {
    // A strip of chevrons running along « dir » over dark panels of the planet's metal, brighter when Nova was just thrown.
    const float dir = obj_.propStr("dir", "right") == "left" ? -1.0f : 1.0f;
    const float angle = std::clamp(obj_.prop<float>("angle", 0.0f), -90.0f, 90.0f);
    const Color c{57, 240, 216, 255};
    mechart::tile(ctx, "panel", 3, box, mechart::seedOf(id()), Color::lerp(mechart::metal(look_), Color{12, 40, 48, 255}, 0.7f));
    if (angle != 0.0f) {
        // Aimed: flames of chevrons turned its way, running out of its middle (sprites/objects/parcours.png, turbo0..3).
        const float rot = dir > 0.0f ? -angle : 180.0f + angle;
        const float rad = rot * 0.01745329f;
        const Vec2 d{std::cos(rad), std::sin(rad)};
        const float s = std::clamp(std::min(box.w, box.h) + 4.0f, 10.0f, 20.0f);
        const int frame = static_cast<int>(ctx.time * 12.0f) & 3;
        for (int i = 0; i < 3; ++i) {
            const float k = std::fmod(ctx.time * 1.8f + static_cast<float>(i) / 3.0f, 1.0f);
            const Vec2 at = box.center() + d * ((k - 0.5f) * s * 1.6f);
            mechart::drawSheetTurned(ctx, "sprites/objects/parcours", "turbo" + std::to_string((frame + i) & 3), {at.x - s * 0.5f, at.y - s * 0.5f, s, s},
                                     c.withAlphaF((0.5f + 0.5f * flash_) * std::sin(k * 3.1415927f)), rot);
        }
        ctx.lights.add(box.center(), std::max(box.w, box.h) * 0.6f + 30.0f * flash_, c);
        return;
    }
    const float s = std::max(4.0f, std::min(box.h, 12.0f));
    const float run = std::fmod(ctx.time * 40.0f, s);
    for (float x = box.x - s + (dir > 0 ? run : s - run); x < box.right(); x += s) {
        if (x < box.x - 0.5f || x + s > box.right() + 0.5f) continue;
        mechart::draw(ctx, "glyph_boost", {x, box.center().y - s * 0.5f, s, s}, c.withAlphaF(0.6f + 0.4f * flash_), 0.0f, dir < 0);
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
    bool blocked = false;  // 2.229 (kCrateRideSimulation): only a player it would enter, not one it already touches
    const bool v43 = w.simulationVersion() >= kCrateRideSimulation;
    w.forEachPlayer([&](Player& p) { blocked = blocked || (p.alive() && p.box.intersects(b) && !(v43 && p.box.intersects(box))); });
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
    // 2.181: a riveted crate, one of three (its grain, stains and wear its own).
    mechart::draw(ctx, mechart::variant("crate", 3, mechart::seedOf(id())), box);
    if (pushed_ > 0.0f) ctx.lights.add(box.center(), box.w * 0.5f, Color{255, 200, 140, static_cast<uint8_t>(80 * pushed_)});
}

}  // namespace cosmic
