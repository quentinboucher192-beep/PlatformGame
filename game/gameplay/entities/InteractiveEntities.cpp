// Interactive objects: checkpoints, exit portal, doors, levers, energy receptors, signs.

#include <cmath>
#include <sstream>

#include "engine/resources/ResourceManager.h"
#include "game/gameplay/ArenaStyles.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/WorldFx.h"
#include "game/gameplay/entities/Entities.h"
#include "engine/core/DetMath.h"

namespace cosmic {

namespace {
std::vector<std::string> splitIds(const std::string& s) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == ',' || c == ';' || c == ' ') {
            if (!cur.empty()) out.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

// « by »: who sends it (a circuit counts each of its inputs once: Mechanics6).
void actOnTargets(GameWorld& w, const std::string& targets, const std::string& action, const std::string& by) {
    Json params = Json::object();
    params["by"] = by;
    for (const auto& t : splitIds(targets))
        if (LevelEntity* e = w.entity(t)) e->handleAction(w, action, params);
}
}  // namespace

// --------------------------------------------------------------- checkpoint

void CheckpointEntity::init(GameWorld& w) { sprite_.load(w.resources(), "animations/checkpoint.json", "inactive"); }

void CheckpointEntity::update(GameWorld& /*w*/, float dt) { sprite_.anim.update(dt); }

void CheckpointEntity::activate(GameWorld& w, bool silent) {
    if (activated_) return;
    // 2.32: a daily challenge without checkpoints (a death goes back to the start).
    if (w.challenge() && !w.challenge()->checkpoints) return;
    activated_ = true;
    sprite_.anim.play("activate", true);
    w.setCheckpoint(id(), box.bottomCenter());
    if (silent) return;
    w.player().heal(w.player().maxHealth());
    w.playSound("sounds/checkpoint.wav", box.center(), 0.9f);
    w.particles().emit("checkpoint", box.center() + Vec2{0, -10}, 1.0f);
    std::string label = obj_.propStr("label");
    w.hint(label.empty() ? "Point de sauvegarde activé" : "Point de sauvegarde : " + label, 2.2f);
}

void CheckpointEntity::onPlayerEnter(GameWorld& w) { activate(w, false); }

bool CheckpointEntity::handleAction(GameWorld& w, const std::string& action, const Json&) {
    if (action == "activate") {
        activate(w, true);
        return true;
    }
    return false;
}

Json CheckpointEntity::keepState(GameWorld&) const { return activated_ ? Json{{"on", true}} : Json(nullptr); }

void CheckpointEntity::restoreKept(GameWorld&, const Json& state) {
    if (!jget<bool>(state, "on", false) || activated_) return;
    activated_ = true;  // lit, without the event (the raid keeps the group's checkpoint itself)
    sprite_.anim.play("active", true);
}

void CheckpointEntity::render(RenderContext& ctx) {
    sprite_.draw(ctx, box.bottomCenter());
    Vec2 crystal = box.bottomCenter() + Vec2{0, -38};
    if (activated_) {
        float pulse = 0.85f + 0.15f * dmath::sin(ctx.time * 3.0f);
        ctx.lights.add(crystal, 110.0f * pulse, {57, 240, 216, 255});
        ctx.r.drawWorldGlow(crystal, 16.0f * pulse, {57, 240, 216, 110});
    } else {
        ctx.lights.add(crystal, 40.0f, {60, 90, 110, 255});
    }
}

// -------------------------------------------------------------------- exit

void ExitEntity::init(GameWorld& w) {
    sprite_.load(w.resources(), "animations/exit_portal.json", "idle");
    locked_ = obj_.prop<bool>("locked", false);
}

void ExitEntity::update(GameWorld& w, float dt) {
    sprite_.anim.update(dt);
    bool near = !locked_ && distance(w.player().center(), box.center()) < 110.0f;
    if (near != near_) {
        near_ = near;
        sprite_.anim.play(near ? "active" : "idle");
    }
}

void ExitEntity::onPlayerEnter(GameWorld& w) {
    if (locked_) {
        // 2.131: a team is told once (a teammate reaching it later is not told again).
        if (w.teamNotice("sealed:" + id())) w.hint("Le portail est scellé...", 2.0f);
        return;
    }
    w.particles().emit("portal_burst", box.center(), 1.5f);
    w.particles().emit("confetti_gold", box.center(), 1.0f);
    w.reachExit(*this);
}

bool ExitEntity::handleAction(GameWorld& w, const std::string& action, const Json&) {
    if (action == "open" || action == "enable" || action == "activate") {
        if (locked_) {
            locked_ = false;
            w.playSound("sounds/portal.wav", box.center(), 0.7f);
            w.particles().emit("portal_burst", box.center(), 1.0f);
        }
        return true;
    }
    if (action == "close" || action == "disable") {
        locked_ = true;
        return true;
    }
    return false;
}

void ExitEntity::render(RenderContext& ctx) {
    Color tint = locked_ ? Color{120, 120, 140, 255} : Color::white();
    sprite_.draw(ctx, box.bottomCenter(), false, tint);
    if (!locked_) {
        float pulse = 0.8f + 0.2f * dmath::sin(ctx.time * 2.0f);
        ctx.lights.add(box.center(), 160.0f * pulse, {255, 217, 138, 255});
        ctx.lights.add(box.center(), 90.0f, {57, 240, 216, 255});
        ctx.r.drawWorldGlow(box.center(), 30.0f * pulse, {255, 217, 138, 70});
    }
}

// -------------------------------------------------------------------- door

void DoorEntity::init(GameWorld& w) {
    initialOpen_ = open_ = obj_.prop<bool>("open", false);
    look_ = mechart::lookNear(w, box);
    lift_ = open_ ? 1.0f : 0.0f;
    collider_ = w.physics().add(box, ColliderKind::Solid, ColliderTag::Door, this);
    w.physics().setEnabled(collider_, !open_);
    sprite_.load(w.resources(), "animations/door.json", open_ ? "open" : "closed");
}

void DoorEntity::update(GameWorld& /*w*/, float dt) {
    sprite_.anim.update(dt);
    lift_ = std::clamp(lift_ + (open_ ? dt : -dt) * 3.0f, 0.0f, 1.0f);
}

void DoorEntity::setOpen(GameWorld& w, bool open, bool silent) {
    if (open) closing_.waiting = false;  // 2.80: opened again, it no longer waits to close
    if (open == open_) return;
    open_ = open;
    w.physics().setEnabled(collider_, !open_);
    sprite_.anim.play(clip(open ? "opening" : "closing"), true);
    if (!silent) {
        w.playSound("sounds/door_open.wav", box.center(), 0.8f, open ? 1.0f : 0.85f);
        w.particles().emit("door_sparks", box.center(), 1.0f);
    }
    // Never close a door on the player: push them out (2.62: every player of a team).
    if (!open)
        w.forEachPlayer([&](Player& p) {
            if (!p.box.intersects(box)) return;
            float dir = p.center().x < box.center().x ? -1.0f : 1.0f;
            Rect pb = p.box;
            pb.x = dir < 0 ? box.x - pb.w - 0.5f : box.right() + 0.5f;
            p.box = pb;
        });
}

// 2.80 (rules of cooperation 4, docs/COOP.md « Passages qui se ferment »): alone, it closes at once, as it
// always did. In a team (or a raid zone), it stays open until every player still there is through it, on the
// side of what closed it (an arena, the object of an event), and closes then: never on a player left behind.
void DoorEntity::close(GameWorld& w, const Json& params) {
    if (!open_) {
        closing_.waiting = false;
        return;
    }
    if (closing_.ask(w, box, params)) setOpen(w, false);
}

void DoorEntity::setStyle(GameWorld& w, int style) {
    const char* boss = arenaStyleBoss(style);
    AnimationSetPtr set = *boss ? w.resources().animation("animations/arena_doors.json") : nullptr;
    const std::string prefix = std::string(boss) + "_";
    if (!set || !set->clip(prefix + "closed") || !set->clip(prefix + "opening") || !set->clip(prefix + "open") || !set->clip(prefix + "closing"))
        return;  // the usual door
    style_ = style;
    prefix_ = prefix;
    sprite_.set = set;
    sprite_.anim.setSet(set);
    sprite_.anim.play(clip(open_ ? "open" : "closed"), true);
}

void DoorEntity::fixedUpdate(GameWorld& w, float /*dt*/) {
    if (closing_.waiting && closing_.ready(w)) setOpen(w, false);
}

bool DoorEntity::handleAction(GameWorld& w, const std::string& action, const Json& params) {
    if (action == "open") setOpen(w, true);
    else if (action == "close") close(w, params);
    else if (action == "toggle" || action == "activate") {
        if (open_ && !closing_.waiting) close(w, params);
        else setOpen(w, true);  // closed, or waiting to close: open (again)
    } else return false;
    return true;
}

bool DoorEntity::loopReset(GameWorld& w) {
    closing_.waiting = false;
    setOpen(w, initialOpen_, true);
    return true;
}

// 2.72 (raids): a door that progress opened stays open (never one an ambush closed for its fight).
Json DoorEntity::keepState(GameWorld&) const { return open_ && !initialOpen_ ? Json{{"open", true}} : Json(nullptr); }

void DoorEntity::restoreKept(GameWorld& w, const Json& state) {
    if (jget<bool>(state, "open", false)) setOpen(w, true, true);
}

void DoorEntity::render(RenderContext& ctx) {
    bool horizontal = std::abs(std::fmod(obj_.rotation, 180.0f)) > 45.0f;
    if (prefix_.empty() && !horizontal) {
        // 2.181: the usual door, standing: bars of the planet's metal (never one stretched image), going up as it opens.
        const float h = box.h * (1.0f - lift_);
        if (h > 0.5f) mechart::gate(ctx, {box.x, box.y, box.w, h}, mechart::seedOf(id()), mechart::metal(look_, {196, 186, 170, 255}));
        if (!open_) ctx.lights.add(box.center(), std::max(box.w, box.h) * 0.7f, {255, 179, 71, 255});
        return;
    }
    if (!sprite_.set || !sprite_.set->texture) return;
    Rect src = sprite_.anim.sourceRect();
    if (!horizontal) {
        // Stretch the 16x64 door to the object height.
        Rect dst{box.center().x - src.w * 0.5f, box.y, src.w, box.h};
        ctx.r.drawWorldTexture(*sprite_.set->texture, &src, dst);
    } else {
        Rect dst = Rect::fromCenter(box.center(), {src.w, box.w});
        ctx.r.drawWorldTexture(*sprite_.set->texture, &src, dst, Color::white(), BlendMode::Alpha, false, 90.0f);
    }
    if (!open_) ctx.lights.add(box.center(), std::max(box.w, box.h) * 0.7f, {255, 179, 71, 255});
}

// ------------------------------------------------------------------- lever

void LeverEntity::init(GameWorld& w) {
    sprite_.load(w.resources(), "animations/lever.json", "off");
    oneShot_ = obj_.prop<bool>("oneShot", true);
    if (obj_.prop<bool>("used", false)) restoreKept(w, Json{{"on", true}});  // Outremonde: the lever of a room done
}

void LeverEntity::update(GameWorld& /*w*/, float dt) { sprite_.anim.update(dt); }

void LeverEntity::interact(GameWorld& w) {
    if ((used_ && oneShot_) || timer_ > 0.0f) return;
    const float duration = obj_.prop<float>("duration", 0.0f);
    used_ = duration <= 0.0f;  // 2.176: a lever on a timer is pulled again once its countdown ran out
    on_ = duration > 0.0f ? true : !on_;
    timer_ = std::max(0.0f, duration);
    sprite_.anim.play(on_ ? "switching" : "off", true);
    w.playSound("sounds/lever.wav", box.center(), 0.9f);
    actOnTargets(w, obj_.propStr("targets"), duration > 0.0f ? "open" : "toggle", id());
    w.emit(id(), "activate", {{"on", on_}});
}

void LeverEntity::fixedUpdate(GameWorld& w, float dt) {
    if (timer_ <= 0.0f) return;
    const float before = timer_;
    timer_ = std::max(0.0f, timer_ - dt);
    // A tick each second, every half second in the last three.
    const float step = timer_ < 3.0f ? 0.5f : 1.0f;
    if (timer_ > 0.0f && std::floor(before / step) != std::floor(timer_ / step))
        w.playSound(timer_ < 3.0f ? "sounds/timer_warning.wav" : "sounds/timer_tick.wav", box.center(), 0.7f);
    if (timer_ > 0.0f) return;
    on_ = false;
    sprite_.anim.play("off", true);
    w.playSound("sounds/lever.wav", box.center(), 0.8f, 0.8f);
    actOnTargets(w, obj_.propStr("targets"), "close", id());
    w.emit(id(), "deactivate");
}

bool LeverEntity::loopReset(GameWorld& /*w*/) {
    timer_ = 0.0f;
    on_ = used_ = false;  // its targets come back by themselves when the loop holds them
    sprite_.anim.play("off", true);
    return true;
}

Json LeverEntity::keepState(GameWorld&) const { return used_ ? Json{{"on", on_}} : Json(nullptr); }

void LeverEntity::restoreKept(GameWorld&, const Json& state) {
    if (!state.is_object()) return;
    used_ = true;  // its targets keep their own state (a door opened is kept by the door)
    on_ = jget<bool>(state, "on", true);
    sprite_.anim.play(on_ ? "on" : "off", true);
}

void LeverEntity::render(RenderContext& ctx) {
    sprite_.draw(ctx, box.bottomCenter(), obj_.flipX);
    if (timer_ > 0.0f) {
        // 2.176: its countdown over it, green turning red, blinking in its last three seconds.
        const float k = std::clamp(timer_ / std::max(0.1f, obj_.prop<float>("duration", 1.0f)), 0.0f, 1.0f);
        const Rect bar{box.center().x - 14.0f, box.y - 10.0f, 28.0f, 4.0f};
        const bool blink = timer_ < 3.0f && std::fmod(timer_, 0.5f) < 0.25f;
        const Color c{static_cast<uint8_t>(255 - 200 * k), static_cast<uint8_t>(80 + 160 * k), 80, 255};
        // The capsules of object_fx (« bar »): its dark trough, then its fill.
        WorldFx fx(ctx);
        fx.bar({bar.x - 1.0f, bar.center().y}, {bar.right() + 1.0f, bar.center().y}, bar.h + 2.0f, Color{10, 14, 24, 200}, BlendMode::Alpha);
        if (k > 0.0f) fx.bar({bar.x, bar.center().y}, {bar.x + std::max(bar.h, bar.w * k), bar.center().y}, bar.h, blink ? Color{255, 255, 255, 255} : c, BlendMode::Alpha);
        ctx.lights.add({bar.x + bar.w * k, bar.center().y}, 18.0f, c);
    }
    ctx.lights.add(box.center(), 30.0f, on_ ? Color{57, 240, 216, 255} : Color{255, 179, 71, 255});
}

// ---------------------------------------------------------------- receptor

void ReceptorEntity::init(GameWorld& w) { sprite_.load(w.resources(), "animations/receptor.json", "off"); }

void ReceptorEntity::update(GameWorld& /*w*/, float dt) { sprite_.anim.update(dt); }

bool ReceptorEntity::onPowerHit(GameWorld& w, const std::string& power, const Rect& area) {
    if ((power != "wave" && power != "charge_shot" && power != "boomerang") || !area.intersects(box.expanded(2))) return false;
    float duration = obj_.prop<float>("duration", 0.0f);
    if (on_) {
        timer_ = duration;
        return true;
    }
    on_ = true;
    timer_ = duration;
    sprite_.anim.play("on", true);
    w.playSound("sounds/checkpoint.wav", box.center(), 0.7f, 1.3f);
    w.particles().emit("receptor_on", box.center(), 1.0f);
    actOnTargets(w, obj_.propStr("targets"), "open", id());
    w.emit(id(), "activate");
    return true;
}

void ReceptorEntity::fixedUpdate(GameWorld& w, float dt) {
    if (!on_ || obj_.prop<float>("duration", 0.0f) <= 0.0f) return;
    timer_ -= dt;
    if (timer_ <= 0.0f) {
        on_ = false;
        sprite_.anim.play("off", true);
        actOnTargets(w, obj_.propStr("targets"), "close", id());
        w.emit(id(), "deactivate");
    }
}

bool ReceptorEntity::handleAction(GameWorld& /*w*/, const std::string& action, const Json& /*params*/) {
    if (action != "reset") return false;
    if (on_) {
        on_ = false;
        timer_ = 0.0f;
        sprite_.anim.play("off", true);
    }
    return true;
}

bool ReceptorEntity::loopReset(GameWorld& /*w*/) {
    on_ = false;
    timer_ = 0.0f;
    sprite_.anim.play("off", true);
    return true;
}

Json ReceptorEntity::keepState(GameWorld&) const {
    return on_ && obj_.prop<float>("duration", 0.0f) <= 0.0f ? Json{{"on", true}} : Json(nullptr);
}

void ReceptorEntity::restoreKept(GameWorld&, const Json& state) {
    if (!jget<bool>(state, "on", false) || on_) return;
    on_ = true;  // a generator hit stays on (no event: its objective is already counted)
    sprite_.anim.play("on", true);
}

void ReceptorEntity::render(RenderContext& ctx) {
    sprite_.draw(ctx, box.bottomCenter(), false, Color::white(), obj_.rotation);
    ctx.lights.add(box.center(), on_ ? 70.0f : 26.0f, on_ ? Color{57, 240, 216, 255} : Color{70, 100, 120, 255});
    if (on_ && obj_.prop<float>("duration", 0.0f) > 0.0f) {
        // The time left: a gauge's bar over it, its track faint (lot D of the textures: WorldFx).
        float k = std::clamp(timer_ / obj_.prop<float>("duration", 1.0f), 0.0f, 1.0f);
        WorldFx fx(ctx);
        fx.bar({box.x, box.y - 4}, {box.right(), box.y - 4}, 2.5f, {20, 40, 48, 140});
        fx.bar({box.x, box.y - 4}, {box.x + box.w * k, box.y - 4}, 2.5f, {57, 240, 216, 230});
    }
}

// -------------------------------------------------------------------- sign

void SignEntity::init(GameWorld& w) {
    sprite_.load(w.resources(), "animations/sign.json", "idle");
    auto_ = obj_.prop<bool>("auto", true);
}

void SignEntity::onPlayerEnter(GameWorld& w) {
    // 2.131: a team reads it once, whoever passes first (shown to all); a teammate passing later is not told again.
    if (auto_ && w.teamNotice("sign:" + id())) w.hint(obj_.propStr("text"), 4.5f);
}

void SignEntity::interact(GameWorld& w) {
    WorldMessage m;
    m.style = WorldMessage::Style::Dialogue;
    m.speaker = "Tablette ancienne";
    m.text = obj_.propStr("text");
    m.duration = 5.0f;
    m.player = w.ownNotice();  // 2.131: read on purpose: on the reader's screen only (a team)
    w.message(m);
}

void SignEntity::render(RenderContext& ctx) {
    sprite_.draw(ctx, box.bottomCenter());
    float pulse = 0.7f + 0.3f * dmath::sin(ctx.time * 2.2f + box.x);
    ctx.lights.add(box.center(), 36.0f * pulse, {57, 240, 216, 255});
}

}  // namespace cosmic
