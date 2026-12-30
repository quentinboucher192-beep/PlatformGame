// Simulation 50: the lava suit lying in a level (LavaSuitEntity.h).

#include "game/gameplay/entities/LavaSuitEntity.h"

#include "engine/core/DetMath.h"
#include "game/gameplay/GameWorld.h"
#include "game/player/Player.h"

namespace cosmic {

void LavaSuitEntity::init(GameWorld& w) {
    // Its icon of L'Outremonde's catalogue (tools/assetgen/outremonde_objets.py: the clip of the object « combinaison »).
    sprite_.load(w.resources(), "animations/outremonde_objets.json", "combinaison");
}

void LavaSuitEntity::fixedUpdate(GameWorld& /*w*/, float dt) {
    clock_ += dt;
    sprite_.anim.update(dt);
}

void LavaSuitEntity::onPlayerEnter(GameWorld& w) {
    Player& p = w.player();
    if (removed || !p.alive() || p.respawning()) return;
    p.lavaSuit = true;
    p.refillLavaReserve();
    w.playSound("sounds/power_unlock.wav", box.center(), 0.9f);
    w.particles().emit("collect_shard", box.center(), 1.0f);
    WorldMessage m;
    m.text = "Combinaison de lave";
    m.subtitle = "Tu nages sous la lave comme sous l'eau, le temps de sa réserve : sa jauge se vide dans la lave et se remplit dehors.";
    m.duration = 5.0f;
    w.message(m);
    w.emit(id(), "collected");
    removed = true;
}

void LavaSuitEntity::render(RenderContext& ctx) {
    const Vec2 c = box.center() + Vec2{0.0f, dmath::sin(clock_ * 2.5f) * 2.0f};
    sprite_.draw(ctx, c);
    ctx.lights.add(c, 40.0f, {255, 150, 70, 255});
    ctx.r.drawWorldGlow(c, 12.0f, Color{255, 140, 60, 90});
}

}  // namespace cosmic
