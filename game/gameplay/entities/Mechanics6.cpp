// 2.179, lot 6 of the editor's mechanics (Mechanics6.h). Their rules run in fixedUpdate / handleAction
// (simulation); their looks are display only.

#include "game/gameplay/entities/MechanicArt.h"
#include "game/gameplay/entities/Mechanics6.h"

#include <algorithm>
#include <cmath>

#include "game/gameplay/GameWorld.h"
#include "game/gameplay/WorldFx.h"
#include "game/gameplay/entities/ClockworkCommon.h"
#include "game/gameplay/entities/ClockworkEntities.h"
#include "game/gameplay/entities/Entities.h"
#include "game/outremonde/Formes.h"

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
    // 2.206: a junction box at its own size (64 × 24, sprites/objects/circuit_box, tools/assetgen/environment/
    // circuit_box.py), animated, never stretched: another size keeps its shape, centred. One lamp per input needed in its
    // window (x 15 to 49, y 7 to 13 of the 64 × 24), lit as they come on.
    const int need = std::max(1, obj_.prop<int>("need", 2)), on = count();
    const float k = std::min(box.w / 64.0f, box.h / 24.0f);
    const Rect art{box.center().x - 32.0f * k, box.center().y - 12.0f * k, 64.0f * k, 24.0f * k};
    const int frame = static_cast<int>(ctx.time * 6.0f) % 4;
    if (!mechart::drawSheet(ctx, "sprites/objects/circuit_box", (lit_ ? "on" : "off") + std::to_string(frame), art))
        mechart::draw(ctx, lit_ ? "circuit_on" : "circuit_off", box);
    const int shown = std::min(need, 8);
    const float step = 34.0f * k / float(shown + 1);
    for (int i = 0; i < shown; ++i) {
        const Vec2 c{art.x + 15.0f * k + step * float(i + 1), art.y + 10.0f * k};
        const bool lit = i < on;
        const float r = std::min(2.3f * k, step * 0.38f);
        WorldFx fx(ctx);
        fx.dot(c, r + 0.6f * k, Color{30, 32, 44, 255}, BlendMode::Alpha);  // its socket
        fx.dot(c, r, lit ? Color{120, 255, 170, 255} : Color{58, 62, 78, 255}, lit ? BlendMode::Additive : BlendMode::Alpha);
        if (lit) ctx.lights.add(c, 14.0f * k, Color{120, 255, 170, 255});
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
    // L'Outremonde: the Hélico in the air lets go of the crate on her hook: it falls from under her.
    if (hooked_ && !w.physics().overlapsSolid(box)) {  // (she has moved since it was hung: never let it go in a wall)
        carrier_ = -1;
        hooked_ = false;
        vx_ = p.vel.x;
        vy_ = std::max(0.0f, p.vel.y);
        w.physics().setEnabled(collider_, true);
        w.playSound("sounds/ui_move.wav", box.center(), 0.6f, 0.7f);
        return;
    }
    const Rect front{p.facing > 0 ? p.box.right() + 2.0f : p.box.x - box.w - 2.0f, p.box.bottom() - box.h, box.w, box.h};
    // 2.216 (kCarriedFirstSimulation): Down held sets it down on the ground in front of her, if nothing stands there.
    if (w.simulationVersion() >= kCarriedFirstSimulation && p.aimDirection().y > 0.0f) {
        if (!w.physics().overlapsSolid(front)) {
            carrier_ = -1;
            vx_ = vy_ = 0.0f;
            w.physics().setEnabled(collider_, true);
            place(w, front, {});
            w.playSound("sounds/ui_move.wav", box.center(), 0.6f, 0.7f);
            return;
        }
    }
    // 2.229 (kCrateRideSimulation): it leaves from where her head is now (it was placed before she moved this step); under
    // a ceiling, from in front of her (it went through it), unless that is no freer.
    if (w.simulationVersion() >= kCrateRideSimulation) {
        const Rect above{p.box.center().x - box.w * 0.5f, p.box.y - box.h - 2.0f, box.w, box.h};
        place(w, w.physics().overlapsSolid(above) && !w.physics().overlapsSolid(front) ? front : above, {});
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
            // L'Outremonde: the Hélico in the air carries it on her hook, under her (on the ground, as Nova: overhead).
            // Only where it has room under her: low over the ground, it stays overhead.
            const Rect under{p.box.center().x - box.w * 0.5f, p.box.bottom() + 6.0f, box.w, box.h};
            hooked_ = p.forme() == outremonde::Forme::Helico && !p.grounded() && !w.physics().overlapsSolid(under);
            place(w, hooked_ ? under : Rect{under.x, p.box.y - box.h - 2.0f, box.w, box.h}, p.vel);
            return;
        }
        hooked_ = false;
        carrier_ = -1;  // its carrier fell: it drops where it is
        vx_ = vy_ = 0.0f;
        w.physics().setEnabled(collider_, true);
    }
    // 2.230 (kCrateRiderSimulation): « float » (on by default), in water it floats, its top third out (it sank to the
    // bottom); lava and acid still take it down.
    bool wet = false;
    float surface = 0.0f;
    if (w.simulationVersion() >= kCrateRiderSimulation && obj_.prop<bool>("float", true))
        for (LiquidEntity* lq : w.liquids())
            if (lq->active && !lq->removed && lq->swimmable() && lq->overlaps(box)) {
                const float top = lq->surfaceAt(box.center().x);  // lot E: a bubble's outline above it
                surface = wet ? std::min(surface, top) : top, wet = true;
            }
    if (wet) {
        vy_ = std::clamp(vy_ + ((surface - box.h / 3.0f - box.y) * 90.0f - vy_ * 9.0f) * dt, -900.0f, 900.0f);
        vx_ *= std::max(0.0f, 1.0f - 2.5f * dt);
    } else {
        vy_ = std::min(vy_ + 1800.0f * dt, 900.0f);
    }
    w.physics().setEnabled(collider_, false);
    Rect b = box;
    const MoveResult r = w.physics().move(b, {vx_ * dt, vy_ * dt});
    w.physics().setEnabled(collider_, true);
    if (r.hitBottom || r.hitTop) vy_ = 0.0f;
    if (r.hitLeft || r.hitRight) vx_ = 0.0f;
    if (r.hitBottom) vx_ = std::abs(vx_) < 20.0f ? 0.0f : vx_ * std::max(0.0f, 1.0f - 8.0f * dt);
    const bool v43 = w.simulationVersion() >= kCrateRideSimulation;
    bool blocked = false;  // 2.229: only a player it would enter, not one it already touches (it moves away from her)
    w.forEachPlayer([&](Player& p) { blocked = blocked || (p.alive() && p.box.intersects(b) && !(v43 && p.box.intersects(box))); });
    if (blocked) {
        // 2.229: on a head it stops falling but goes on ahead (it stopped dead in the air there, the throw undone)
        const Rect side{b.x, box.y, box.w, box.h};
        bool still = !v43;
        w.forEachPlayer([&](Player& p) { still = still || (p.alive() && p.box.intersects(side) && !p.box.intersects(box)); });
        b = still ? box : side;
        vy_ = 0.0f;
        if (still) vx_ = 0.0f;
    }
    place(w, b, {(b.x - box.x) / dt, (b.y - box.y) / dt});
    // Fallen into a pit (more than 10 tiles below where it stood, « back » px if given): it comes back, never lost for good.
    // 2.229: once it rests there (a throw is never undone mid-air), or as soon as it is below the level.
    const bool below = box.y > home_.y + obj_.prop<float>("back", 160.0f);
    if (v43 ? box.y > w.level().effectiveKillY() || (below && r.hitBottom && vx_ == 0.0f) : below) {
        w.particles().emit("dust_run", box.center(), 1.0f);
        onPlayerRespawn(w);
    }
}

void CarryBlockEntity::drift(GameWorld& w, Vec2 d) {
    if (carrier_ >= 0) return;
    w.physics().setEnabled(collider_, false);
    Rect b = box;
    w.physics().move(b, d);
    w.physics().setEnabled(collider_, true);
    bool blocked = false;  // never into a player
    w.forEachPlayer([&](Player& p) { blocked = blocked || (p.alive() && p.box.intersects(b) && !p.box.intersects(box)); });
    if (blocked) return;
    if (d.y < 0.0f) vy_ = std::min(vy_, 0.0f);
    place(w, b, {vx_, vy_});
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
    // 2.181: a light crate with a carrying strap, one of three.
    if (carrier_ >= 0 && hooked_)  // the hook's rope (the cord of object_fx)
        WorldFx(ctx).tiled(WorldFx::Sheet::Objects, "rope", 0, {box.center().x, box.y - 6.0f}, {box.center().x, box.y}, 3.0f, Color{40, 36, 30, 255}, 0.0f, BlendMode::Alpha);
    mechart::draw(ctx, mechart::variant("carry", 3, mechart::seedOf(id())), box);
}

}  // namespace cosmic
