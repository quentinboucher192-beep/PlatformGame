#include "game/powers/PowerFx.h"

#include <algorithm>
#include <cmath>

#include "engine/core/DetMath.h"
#include "engine/rendering/Renderer.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/AttackFx.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/WorldFx.h"

namespace cosmic {

void renderFrozenEnemy(RenderContext& ctx, const Enemy& e) {
    if (!e.alive() || e.dormant()) return;
    Rect b{lerpf(e.prevBox.x, e.box.x, ctx.alpha), lerpf(e.prevBox.y, e.box.y, ctx.alpha), e.box.w, e.box.h};
    const Color ice{150, 220, 255, 255};
    if (!e.frozen()) {
        if (e.slowed()) {  // a boss: slowed, not frozen
            float pulse = 0.75f + 0.25f * dmath::sin(ctx.time * 6.0f);
            ctx.r.drawWorldGlow(b.center(), std::max(b.w, b.h) * 0.9f, ice.withAlphaF(0.35f * pulse));
            ctx.lights.add(b.center(), std::max(b.w, b.h) * 1.4f, ice);
        }
        return;
    }
    // A block of ice around the enemy: translucent body, bright top (where Nova can stand), light
    // edge and glints — the nine-slice `ice` of level_parts (lot D of the textures: WorldFx).
    Rect block{b.x - 2.0f, b.y - 3.0f, b.w + 4.0f, b.h + 3.0f};
    ctx.r.drawWorldGlow(block.center(), std::max(block.w, block.h) * 0.85f, ice.withAlphaF(0.35f));
    WorldFx(ctx).nineSlice(WorldFx::Sheet::Parts, "ice", 0, block, 6.0f, 1.0f);
    ctx.lights.add(block.center(), 40.0f, ice);
}

void renderDecoy(RenderContext& ctx, const GameWorld& w) {
    if (!w.decoyActive()) return;
    const Player& p = w.player();
    float left = w.decoyRemaining(), total = std::max(0.01f, w.decoyDuration());
    float appear = std::clamp((total - left) / 0.18f, 0.0f, 1.0f);
    float fade = std::clamp(left / 0.25f, 0.0f, 1.0f);
    float blink = left < 0.8f && static_cast<int>(left * 14.0f) % 2 == 0 ? 0.5f : 1.0f;
    float flicker = 0.88f + 0.12f * dmath::sin(ctx.time * 41.0f);
    float a = appear * fade * blink * flicker;
    const Color holo{120, 255, 240, 255};
    Rect body = w.decoyBox();
    Vec2 feet = body.bottomCenter();
    // Projector pad under its feet (lot D of the textures: soft lines of AttackFx, a gauge's bar of WorldFx).
    AttackFx afx(ctx);
    ctx.r.drawWorldGlow(feet + Vec2{0.0f, -1.0f}, 13.0f, holo.withAlphaF(0.35f * a));
    afx.streak({feet.x - 8.0f, feet.y - 0.5f}, {feet.x + 8.0f, feet.y - 0.5f}, 5.0f, holo.withAlphaF(0.9f * a));
    const auto& set = p.anim.set();
    const AnimationClip* clip = set && set->texture ? set->clip("idle") : nullptr;
    if (clip && clip->frameCount() > 0) {
        Rect src = set->frameRect(*clip, static_cast<int>(ctx.time * 6.0f) % clip->frameCount());
        bool flip = w.decoyFacing() < 0.0f;
        float px = flip ? (set->frameWidth - set->pivot.x) : set->pivot.x;
        // Rises from the pad as it appears.
        float h = set->frameHeight * (0.35f + 0.65f * appear);
        Rect dst{feet.x - px, feet.y - set->pivot.y * (h / set->frameHeight), static_cast<float>(set->frameWidth), h};
        ctx.r.drawWorldTexture(*set->texture, &src, dst, Color{150, 255, 245, static_cast<uint8_t>(150 * a)}, BlendMode::Alpha, flip);
        ctx.r.drawWorldTexture(*set->texture, &src, dst, Color{57, 240, 216, static_cast<uint8_t>(130 * a)}, BlendMode::Additive, flip);
    }  // without Nova's sheet: its pad, scan lines and time only (never a plain rectangle)
    // Scan lines running up the body.
    for (int i = 0; i < 3; ++i) {
        float y = body.bottom() - std::fmod(ctx.time * 24.0f + i * body.h / 3.0f, body.h);
        afx.streak({body.x - 3.0f, y}, {body.right() + 3.0f, y}, 4.0f, holo.withAlphaF(0.5f * a));
    }
    // What is left of its time, above the head.
    float k = std::clamp(left / total, 0.0f, 1.0f);
    WorldFx fx(ctx);
    const Vec2 bar{body.center().x - 8.0f, body.y - 5.25f};
    fx.bar(bar, bar + Vec2{16.0f, 0.0f}, 2.0f, Color{10, 30, 40, static_cast<uint8_t>(160 * appear * fade)});
    fx.bar(bar, bar + Vec2{16.0f * k, 0.0f}, 2.0f, holo.withAlphaF(0.9f * appear * fade));
    ctx.lights.add(body.center(), 56.0f, holo);
}

}  // namespace cosmic
