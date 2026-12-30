// The trails of the enemy shots (`trail`, EnemyProjectiles.h): patches of fire, ice or poison left on a shot's path,
// lasting effects of the arena (BossHazards::Trail). Simulation, but render().

#include <algorithm>
#include <cmath>

#include "engine/physics/Collision.h"
#include "engine/rendering/Parallax.h"
#include "engine/rendering/Renderer.h"
#include "game/enemies/BossHazards.h"
#include "game/enemies/ShotRules.h"
#include "game/gameplay/AttackFx.h"
#include "game/gameplay/Entity.h"
#include "game/gameplay/GameWorld.h"

namespace cosmic {

namespace {
Color trailColor(uint8_t kind) {
    switch (static_cast<ShotTrail>(kind)) {
        case ShotTrail::Ice: return {150, 222, 255, 255};
        case ShotTrail::Poison: return {150, 236, 80, 255};
        case ShotTrail::Shock: return {255, 236, 120, 255};  // 2.240: the lightning of the Nuages
        default: return {255, 122, 46, 255};
    }
}
}  // namespace

void BossHazards::addTrail(const Trail& t) {
    trails_.push_back(t);
    if (trails_.size() > kMaxTrails) trails_.erase(trails_.begin());
}

void BossHazards::stepTrails(GameWorld& w, float dt) {
    for (Trail& t : trails_) t.age += dt;
    trails_.erase(std::remove_if(trails_.begin(), trails_.end(), [](const Trail& t) { return t.done(); }), trails_.end());
    if (trailTick_ > 0.0f) trailTick_ -= dt;
    if (trailTick_ > 0.0f || trails_.empty()) return;
    // Every tick, a player in play inside a burning patch: burnt (thrown up a little), slowed (ice) or poisoned (her
    // jumps heavy), and hurt by its damage (0: the effect alone). One tick for all the patches she stands in.
    bool hit = false;
    w.forEachPlayer([&](Player& pl) {
        if (!pl.alive() || pl.respawning() || w.state() != WorldState::Playing) return;
        const Trail* in = nullptr;
        for (const Trail& t : trails_)
            if (t.burning() && Collision::circleIntersectsRect(t.at, t.radius, pl.box)) {
                in = &t;
                break;
            }
        if (!in) return;
        hit = true;
        const ShotTrail kind = static_cast<ShotTrail>(in->kind);
        if (kind == ShotTrail::Ice) pl.applySlow(0.55f, 1.2f);
        if (kind == ShotTrail::Poison) pl.applyCurse(0.7f, 2.0f);
        if (in->damage > 0.0f) {
            DamageInfo d;
            d.amount = in->damage;
            d.type = DamageType::Contact;
            d.source = in->at;
            d.knockback = kind == ShotTrail::Fire ? 160.0f : kind == ShotTrail::Shock ? 110.0f : 60.0f;
            const char* fx = kind == ShotTrail::Fire ? "fire_burst" : kind == ShotTrail::Ice ? "frost_burst" : kind == ShotTrail::Shock ? "laser_sparks" : "acid_burst";
            if (w.damagePlayer(d)) w.particles().emit(fx, pl.center(), 0.6f);
        }
    });
    if (hit) trailTick_ = Trail::kTick;
}

void BossHazards::renderTrails(RenderContext& ctx) const {
    // Display only: each patch a glowing pool of its colour that flickers, fading in and out
    // (2.128: a pool drawn on the ground, attack_soft `pool`).
    const float t = ctx.time;
    AttackFx afx(ctx);
    for (size_t i = 0; i < trails_.size(); ++i) {
        const Trail& tr = trails_[i];
        const float a = std::clamp(std::min(tr.age / 0.1f, (tr.time - tr.age) / 0.35f), 0.0f, 1.0f);
        if (a <= 0.0f) continue;
        const Color c = trailColor(tr.kind);
        const float flick = 0.85f + 0.15f * std::sin(t * 9.0f + static_cast<float>(i) * 1.7f);
        ctx.r.drawWorldGlow(tr.at, tr.radius * 1.7f * flick, c.withAlpha(static_cast<uint8_t>(110 * a)));
        afx.soft(AttackFx::Soft::Pool, static_cast<int>(i), tr.at, {tr.radius * 2.0f * flick, tr.radius * 1.0f * flick},
                 c.withAlpha(static_cast<uint8_t>(170 * a)));
        // Little tongues (fire), crystals (ice) or bubbles (poison) rising and fading.
        for (int k = 0; k < 2; ++k) {
            const float ph = std::fmod(t * 1.3f + static_cast<float>(i * 3 + k) * 0.37f, 1.0f);
            const Vec2 q = tr.at + Vec2{(static_cast<float>(k) - 0.5f) * tr.radius * 0.8f, -ph * tr.radius * 1.4f};
            const float sz = std::max(2.0f, tr.radius * 0.5f * (1.0f - ph));
            const Color w{255, 255, 255, static_cast<uint8_t>(190 * a * (1.0f - ph))};
            if (tr.kind == static_cast<uint8_t>(ShotTrail::Poison)) afx.halo(q, sz * 0.45f, 1.0f, w);
            else if (tr.kind == static_cast<uint8_t>(ShotTrail::Shock))  // 2.240: a crackle, a short streak that jumps about
                afx.streak(tr.at + Vec2{(ph - 0.5f) * tr.radius * 1.6f, -tr.radius * 0.6f}, q, 2.0f, w);
            else afx.soft(AttackFx::Soft::Spark, static_cast<int>(i) + k, q, {sz * 1.8f, sz * (tr.kind == static_cast<uint8_t>(ShotTrail::Fire) ? 2.6f : 1.8f)}, w);
        }
        if (i % 2 == 0) ctx.lights.add(tr.at, tr.radius * 2.6f, c.withAlpha(static_cast<uint8_t>(255 * a)));
    }
}

}  // namespace cosmic
