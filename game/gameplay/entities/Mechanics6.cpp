// 2.179, lot 6 of the editor's mechanics (Mechanics6.h). Their rules run in fixedUpdate / handleAction
// (simulation); their looks are display only.

#include "game/gameplay/entities/Mechanics6.h"

#include <algorithm>
#include <cmath>

#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/ClockworkCommon.h"
#include "game/gameplay/entities/ClockworkEntities.h"

namespace cosmic {

// ------------------------------------------------------------------------- circuit

int CircuitEntity::count() const {
    return static_cast<int>(std::count_if(inputs_.begin(), inputs_.end(), [](const auto& i) { return i.second; }));
}

bool CircuitEntity::handleAction(GameWorld& w, const std::string& action, const Json& params) {
    const std::string by = params.is_object() && params.contains("by") && params["by"].is_string() ? params["by"].get<std::string>() : "";
    bool& in = inputs_[by];
    if (action == "open" || action == "on" || action == "activate") in = true;
    else if (action == "close" || action == "off") in = false;
    else if (action == "toggle") in = !in;
    else return false;
    settle(w);
    return true;
}

void CircuitEntity::settle(GameWorld& w) {
    const bool now = count() >= std::max(1, obj_.prop<int>("need", 2));
    if (now == lit_) return;
    lit_ = now;
    const bool open = lit_ != obj_.prop<bool>("invert", false);
    clockwork::actOn(w, clockIds(obj_.propStr("targets")), open ? "open" : "close", id());
    w.playSound("sounds/ui_confirm.wav", box.center(), 0.5f, lit_ ? 1.2f : 0.8f);
}

void CircuitEntity::render(RenderContext& ctx) {
    // A junction box: one light per input needed, lit as they come on.
    const int need = std::max(1, obj_.prop<int>("need", 2)), on = count();
    ctx.r.fillWorldRect(box, Color{44, 48, 62, 255});
    ctx.r.drawWorldRect(box, lit_ ? Color{120, 255, 170, 255} : Color{110, 118, 140, 255}, 1.5f);
    const int shown = std::min(need, 8);
    const float step = box.w / float(shown + 1);
    for (int i = 0; i < shown; ++i) {
        const Vec2 c{box.x + step * float(i + 1), box.center().y};
        const bool lit = i < on;
        ctx.r.fillWorldCircle(c, std::min(4.0f, step * 0.35f), lit ? Color{120, 255, 170, 255} : Color{70, 74, 90, 255});
        if (lit) ctx.lights.add(c, 18.0f, Color{120, 255, 170, 255});
    }
}

// ------------------------------------------------------------------------- carried crate

void CarryBlockEntity::init(GameWorld& w) {
    home_ = box;
    collider_ = w.physics().add(box, ColliderKind::Solid, ColliderTag::None, this, true);
}

void CarryBlockEntity::place(GameWorld& w, const Rect& b, Vec2 vel) {
    box = b;
    w.physics().setDynamicBox(collider_, box, vel);
}

void CarryBlockEntity::interact(GameWorld& w) {
    const Player& p = w.player();
    const int me = w.currentPlayer();
    if (carrier_ >= 0 && carrier_ != me) return;  // a teammate's
    if (carrier_ < 0) {
        carrier_ = me;
        vx_ = vy_ = 0.0f;
        w.physics().setEnabled(collider_, false);
        w.playSound("sounds/ui_move.wav", box.center(), 0.6f, 0.8f);
        return;
    }
    carrier_ = -1;
    vx_ = p.facing * obj_.prop<float>("throw", 320.0f) + p.vel.x * 0.5f;
    vy_ = -300.0f;
    w.physics().setEnabled(collider_, true);
    w.playSound("sounds/boomerang_throw.wav", box.center(), 0.6f, 0.9f);
}

void CarryBlockEntity::fixedUpdate(GameWorld& w, float dt) {
    if (carrier_ >= 0) {
        const Player& p = w.playerAt(std::min(carrier_, w.teamSize() - 1));
        if (p.alive()) {
            place(w, {p.box.center().x - box.w * 0.5f, p.box.y - box.h - 2.0f, box.w, box.h}, p.vel);
            return;
        }
        carrier_ = -1;  // its carrier fell: it drops where it is
        vx_ = vy_ = 0.0f;
        w.physics().setEnabled(collider_, true);
    }
    vy_ = std::min(vy_ + 1800.0f * dt, 900.0f);
    w.physics().setEnabled(collider_, false);
    Rect b = box;
    const MoveResult r = w.physics().move(b, {vx_ * dt, vy_ * dt});
    w.physics().setEnabled(collider_, true);
    if (r.hitBottom || r.hitTop) vy_ = 0.0f;
    if (r.hitLeft || r.hitRight) vx_ = 0.0f;
    if (r.hitBottom) vx_ = std::abs(vx_) < 20.0f ? 0.0f : vx_ * std::max(0.0f, 1.0f - 8.0f * dt);
    bool blocked = false;
    w.forEachPlayer([&](Player& p) { blocked = blocked || (p.alive() && p.box.intersects(b)); });
    if (blocked) {
        b = box;
        vx_ = vy_ = 0.0f;
    }
    place(w, b, {(b.x - box.x) / dt, (b.y - box.y) / dt});
}

void CarryBlockEntity::onPlayerRespawn(GameWorld& w) {
    carrier_ = -1;
    vx_ = vy_ = 0.0f;
    w.physics().setEnabled(collider_, true);
    place(w, home_, {});
}

bool CarryBlockEntity::handleAction(GameWorld& w, const std::string& action, const Json&) {
    if (action != "reset") return false;
    onPlayerRespawn(w);
    return true;
}

void CarryBlockEntity::render(RenderContext& ctx) {
    // A light crate with a carrying strap: lighter planks than the push block.
    const Rect b = box;
    ctx.r.fillWorldRect(b, Color{70, 52, 34, 255});
    ctx.r.fillWorldRect({b.x + 3.0f, b.y + 3.0f, b.w - 6.0f, b.h - 6.0f}, Color{196, 150, 92, 255});
    for (float y = b.y + 3.0f + 8.0f; y < b.bottom() - 4.0f; y += 8.0f) ctx.r.fillWorldRect({b.x + 3.0f, y, b.w - 6.0f, 1.0f}, Color{150, 108, 62, 255});
    ctx.r.fillWorldRect({b.center().x - 3.0f, b.y, 6.0f, b.h}, Color{90, 120, 170, 255});
    ctx.r.drawWorldRect(b, Color{36, 26, 16, 255}, 1.0f);
}

}  // namespace cosmic
