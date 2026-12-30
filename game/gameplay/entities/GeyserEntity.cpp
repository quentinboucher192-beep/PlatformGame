// Simulation 48: the geysers (GeyserEntity.h). Their rules run in fixedUpdate and in the overlaps (simulation, on the
// clock of their zone); their looks (LiquidJetsDraw.cpp) are display only and read the very same column.

#include "game/gameplay/entities/GeyserEntity.h"

#include "game/gameplay/entities/Entities.h"

#include <algorithm>
#include <functional>
#include <cmath>
#include <cstdio>

#include "engine/physics/PhysicsWorld.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/LiquidBody.h"
#include "game/gameplay/entities/Entities.h"
#include "game/player/Player.h"

namespace cosmic {

bool GeyserEntity::onFlat() const { return pool_ ? !pool_->swell().on() : flat_; }

void GeyserEntity::init(GameWorld& w) {
    const std::string k = obj_.propStr("kind", "water");
    kind_ = k == "lava" || k == "acid" || k == "icewater" || k == "sand" ? k : std::string("water");
    spec_ = geyserSpecOf(obj_);
    mouth_ = geyserMouth(obj_);
    clock_ = 0.0f;
    state_ = geyserAt(spec_, clock_);
    pool_ = nullptr;  // display only: its jet is seen rising out of the pool its mouth is in
    for (const auto& e : w.entities()) {
        const auto* l = dynamic_cast<const LiquidEntity*>(e.get());
        if (l && !l->bubble() && mouth_.x >= l->box.x && mouth_.x <= l->box.right() && mouth_.y > l->box.y + 1.0f &&
            mouth_.y <= l->box.bottom() + 1.0f) {
            pool_ = l;
            break;
        }
    }
    if (!pool_) {
        // Flat ground: solid just under its mouth from side to side, nothing solid just over it.
        flat_ = true;
        const float half = spec_.width * 0.5f - 1.0f;
        for (const float dx : {-half, 0.0f, half})
            if (!w.physics().overlapsSolid({mouth_.x + dx - 0.5f, mouth_.y + 0.5f, 1.0f, 1.0f}) ||
                w.physics().overlapsSolid({mouth_.x + dx - 0.5f, mouth_.y - 2.5f, 1.0f, 1.0f}))
                flat_ = false;
    }
    if (!hurts()) {
        top_ = w.physics().add({mouth_.x - spec_.width * 0.5f, mouth_.y - kTop, spec_.width, kTop}, ColliderKind::OneWay, 0, this, true);
        w.physics().setEnabled(top_, false);
    }
    place(w, 0.0f);
}

void GeyserEntity::place(GameWorld& w, float dt) {
    // The top of a column of water: a one-way platform that goes up and down with it, carrying who stands on it.
    if (!top_) return;
    const Rect c = column();
    const bool on = state_.height >= 2.0f * kTop;
    const bool wasOn = topOn_;
    const Collider* col = w.physics().get(top_);
    const Rect top{c.x, c.y, c.w, kTop};
    const float dy = wasOn && on && col ? top.y - col->box.y : 0.0f;
    if (on != topOn_) {
        w.physics().setEnabled(top_, on);
        topOn_ = on;
    }
    if (!on) return;
    w.physics().setDynamicBox(top_, top, {0.0f, dt > 0.0f ? dy / dt : 0.0f});
    if (dy == 0.0f) return;
    w.forEachPlayer([&](Player& p) {
        if (!p.alive() || p.groundCollider() != top_) return;
        p.box.y += dy;  // carried exactly, as by a moving platform
        p.prevBox = p.prevBox.translated({0.0f, dy});
    });
}

void GeyserEntity::fixedUpdate(GameWorld& w, float dt) {
    const GeyserState before = state_;
    clock_ += dt;
    state_ = geyserAt(spec_, clock_);
    place(w, dt);
    const Rect c = column();
    // Its sounds and its sprays (display only: the effects' own random stream).
    if (state_.jetting && !before.jetting) {
        w.playSound("sounds/lava_rise.wav", mouth_, 0.55f, hurts() ? 0.9f : 1.25f);
        w.particles().emit(sand() ? "dust_land" : hurts() ? "splash_acid" : "splash_water", mouth_, 1.0f);
    }
    if (state_.warn > 0.0f && before.warn <= 0.0f) w.playSound("sounds/lava_bubble.wav", mouth_, 0.45f, hurts() ? 0.8f : 1.2f);
    fxTimer_ -= dt;
    if (fxTimer_ <= 0.0f && (state_.warn > 0.0f || state_.height > 4.0f)) {
        fxTimer_ = state_.height > 4.0f ? 0.09f : std::max(0.06f, 0.3f - 0.2f * state_.warn);
        const char* fx = sand() ? "dust_run" : kind_ == "acid" ? "acid_bubbles" : kind_ == "lava" ? "lava_bubbles" : "bubbles";
        const float x = w.fxRng().range(mouth_.x - spec_.width * 0.45f, mouth_.x + spec_.width * 0.45f);
        w.particles().emit(fx, {x, state_.height > 4.0f ? c.y + 2.0f : mouth_.y - 2.0f}, 1.0f);
    }
    // What walks into a jet of lava or acid dies in it, as in its pool.
    if (hurts() && state_.height > 2.0f)
        for (auto& e : w.enemies())
            if (e->alive() && !e->flies() && c.intersects(e->box)) e->kill(w);
}

bool GeyserEntity::overlaps(const Rect& body) const {
    if (state_.height <= 2.0f) return false;
    return column().intersects(body);
}

void GeyserEntity::onPlayerEnter(GameWorld& w) {
    Player& p = w.player();
    w.particles().emit(sand() ? "dust_land" : hurts() ? "splash_acid" : "splash_water", p.center(), 1.0f);
}

void GeyserEntity::onPlayerStay(GameWorld& w, float /*dt*/) {
    Player& p = w.player();
    if (hurts()) {
        // Simulation 50: a lava jet burns a creature that floats on lava (it runs away for good) and throws her off it;
        // the jets spare her a moment (kGeyserBurnGrace), the time to fall out of them.
        if (kind_ == "lava" && p.ridesLava() && p.alive() && !p.respawning()) {
            w.particles().emit("lava_burn", p.feet(), 1.0f);
            p.loseMount(w, true);
            p.geyserGrace = kGeyserBurnGrace;
            return;
        }
        if (p.geyserGrace > 0.0f) return;
        if (p.alive() && !p.respawning()) {
            w.particles().emit(kind_ == "lava" ? "lava_burn" : "acid_dissolve", p.center(), 1.0f);
            p.kill(w);
        }
        return;
    }
    // Sand: a pillar one stands on (its top carries her up and down). Rising under her feet (her feet just under its
    // top: it rose a step past them), it sets her on its top; deeper in it, she goes through it as through sand.
    if (sand()) {
        const Rect c = column();
        if (topOn_ && p.alive() && p.vel.y >= -1.0f && p.box.bottom() > c.y && p.box.bottom() <= c.y + kSandStep) {
            const float dy = c.y - p.box.bottom();
            p.box.y += dy;
            p.prevBox = p.prevBox.translated({0.0f, dy});
            p.vel.y = 0.0f;
        }
        return;
    }
    // Water: it carries her up to its top (from there she falls back onto it and may stand on it).
    p.vel.y = std::min(p.vel.y, -kLift);
}

void GeyserEntity::digest(std::vector<float>& out) const {
    out.push_back(clock_);
    out.push_back(state_.height);
}

bool GeyserEntity::loopReset(GameWorld& w) {
    clock_ = 0.0f;
    state_ = geyserAt(spec_, clock_);
    place(w, 0.0f);
    return true;
}

std::string GeyserEntity::debugInfo() const {
    char buf[96];
    std::snprintf(buf, sizeof buf, "%s h=%.0f/%.0f t=%.2f%s", kind_.c_str(), state_.height, spec_.height, clock_,
                  state_.warn > 0.0f ? " alerte" : "");
    return buf;
}

void GeyserEntity::render(RenderContext& ctx) {
    // The level at rest of the pool its mouth is in: it comes out of a flat surface.
    const std::optional<float> surface = pool_ ? std::optional<float>(pool_->box.y) : std::nullopt;
    if (ctx.editor) {  // its clock stands still: the jet at its full height, and its outline
        GeyserState shown;
        shown.height = spec_.height;
        shown.jetting = true;
        drawGeyser(ctx, kind_, mouth_, spec_.width, shown, ctx.time, 0.6f, surface);
        // In the editor: the column at its full height (and where it bursts from).
        const Rect full = geyserColumn(mouth_, spec_.width, spec_.height);
        // Red: not on a flat surface (a pool with waves, a slope, the void).
        const bool flat = onFlat();
        const Color c = !flat ? Color{255, 50, 70, 255} : hurts() ? Color{255, 140, 60, 200} : Color{110, 190, 255, 200};
        ctx.r.drawWorldRect(full, c, 1.0f);
        ctx.r.drawWorldLine({full.x - 6.0f, mouth_.y}, {full.right() + 6.0f, mouth_.y}, c, 2.0f);
        if (!flat) {
            ctx.r.drawWorldLine({full.x - 6.0f, mouth_.y - 8.0f}, {full.right() + 6.0f, mouth_.y + 8.0f}, c, 2.0f);
            ctx.r.drawWorldLine({full.x - 6.0f, mouth_.y + 8.0f}, {full.right() + 6.0f, mouth_.y - 8.0f}, c, 2.0f);
        }
        return;
    }
    drawGeyser(ctx, kind_, mouth_, spec_.width, state_, ctx.time, 1.0f, surface);
}

}  // namespace cosmic
