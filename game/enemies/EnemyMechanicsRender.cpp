// 2.109: the drawing of the opt-in mechanics of the entities (EnemyMechanics.h). Display only: it reads their
// state, never writes it. Numbers (a fuse's seconds, a heal) are drawn with a small pixel font of their own: digits
// and signs only, nothing to translate.

#include <algorithm>
#include <cmath>
#include <string>

#include "engine/core/DetMath.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "game/enemies/EnemyMechanics.h"
#include "game/gameplay/Entity.h"
#include "engine/rendering/Parallax.h"

namespace cosmic {

namespace {

// 3 x 5 digits (rows top to bottom, 3 bits each, the high bit on the left), then '+'.
constexpr uint8_t kGlyphs[11][5] = {
    {7, 5, 5, 5, 7}, {2, 6, 2, 2, 7}, {7, 1, 7, 4, 7}, {7, 1, 7, 1, 7}, {5, 5, 7, 1, 1}, {7, 4, 7, 1, 7},
    {7, 4, 7, 5, 7}, {7, 1, 1, 2, 2}, {7, 5, 7, 5, 7}, {7, 5, 7, 1, 7}, {0, 2, 7, 2, 0},
};

/// A short number (or "+n") centred on `at`, `px` world pixels per font pixel, outlined in dark.
void drawNumber(Renderer& r, const std::string& text, Vec2 at, float px, Color c) {
    const float w = static_cast<float>(text.size()) * 4.0f * px - px;
    const float x0 = at.x - w * 0.5f, y0 = at.y - 2.5f * px;
    for (int pass = 0; pass < 2; ++pass)
        for (size_t i = 0; i < text.size(); ++i) {
            const int g = text[i] == '+' ? 10 : text[i] - '0';
            if (g < 0 || g > 10) continue;
            for (int row = 0; row < 5; ++row)
                for (int col = 0; col < 3; ++col) {
                    if (!(kGlyphs[g][row] & (4 >> col))) continue;
                    const float x = x0 + (static_cast<float>(i) * 4.0f + static_cast<float>(col)) * px, y = y0 + static_cast<float>(row) * px;
                    if (pass == 0) r.fillWorldRect({x - px * 0.5f, y - px * 0.5f, px * 2.0f, px * 2.0f}, Color{16, 10, 22, 220});
                    else r.fillWorldRect({x, y, px, px}, c);
                }
        }
}

/// A beam between two points (twins, a totem): a soft glow and a bright core, throbbing.
void drawBeam(RenderContext& ctx, Vec2 a, Vec2 b, Color c, float time, float strength) {
    const float pulse = 0.5f + 0.5f * dmath::sin(time * 6.0f);
    const float s = ctx.r.view().scale / 3.0f;
    ctx.r.drawWorldLine(a, b, c.withAlpha(static_cast<uint8_t>((70 + 60 * pulse) * strength)), (5.0f + 2.0f * pulse) * s, BlendMode::Additive);
    ctx.r.drawWorldLine(a, b, Color{255, 255, 255, static_cast<uint8_t>(150 * strength)}, 1.5f * s, BlendMode::Additive);
    // sparks running along it
    for (int k = 0; k < 3; ++k) {
        const float t = std::fmod(time * 0.8f + static_cast<float>(k) / 3.0f, 1.0f);
        ctx.r.drawWorldGlow(a + (b - a) * t, 4.0f, c.withAlpha(static_cast<uint8_t>(160 * strength)));
    }
}

bool intangibleShown(const Enemy& e) { return e.intangible(); }

}  // namespace

bool EnemyMechanics::disguiseSprite(const std::string& as, std::string& animation, std::string& clip) {
    // The game's own pickups (game/gameplay/entities/PickupEntities.cpp: animations/<type>.json).
    if (as != "shard" && as != "health_orb" && as != "energy_orb") return false;
    animation = "animations/" + as + ".json";
    clip = as == "shard" ? "spin" : "idle";
    return true;
}

Color EnemyMechanics::tint(const Enemy& e, const RenderContext& ctx, Color tint) {
    const EnemyDefinition& d = e.def();
    const EnemyMech& m = e.mech();
    if (d.shadow) {  // a shadow of Nova: dark and translucent
        tint = Color{static_cast<uint8_t>(tint.r * 0.35f), static_cast<uint8_t>(tint.g * 0.3f), static_cast<uint8_t>(tint.b * 0.55f), static_cast<uint8_t>(tint.a * 0.8f)};
    }
    if (d.phase && e.alive()) {
        const float t = std::fmod(m.phaseClock, d.phase->cycleSeconds);
        const float out = d.phase->cycleSeconds - d.phase->phaseSeconds;
        if (intangibleShown(e)) tint.a = static_cast<uint8_t>(tint.a * 0.3f);  // out of phase: barely there
        else if (t >= out - d.phase->telegraph)                                // about to: it flickers
            tint.a = static_cast<uint8_t>(tint.a * (0.55f + 0.45f * (dmath::sin(ctx.time * 40.0f) > 0.0f ? 1.0f : 0.0f)));
    }
    if (e.state() == EnemyState::Fallen) tint.a = static_cast<uint8_t>(tint.a * 0.4f);
    return tint;
}

bool EnemyMechanics::renderInstead(const Enemy& e, RenderContext& ctx, Vec2 feet) {
    const EnemyMech& m = e.mech();
    if (!m.disguised || ctx.editor || !e.def().disguise) return false;
    std::string path, clip;
    if (!disguiseSprite(e.def().disguise->as, path, clip)) return false;
    AnimationSetPtr set = ctx.res.animation(path);
    if (!set || !set->texture) return false;
    const AnimationClip* c = set->clip(clip);
    if (!c || c->frameCount() == 0) return false;
    // its frame by the world's clock, bobbing as a pickup does
    const float total = std::max(0.01f, c->totalDuration());
    float t = std::fmod(ctx.time, total);
    int k = 0;
    while (k + 1 < c->frameCount() && t >= c->durations[static_cast<size_t>(k)]) t -= c->durations[static_cast<size_t>(k++)];
    const Rect src = set->frameRect(*c, k);
    const Vec2 centre = feet + Vec2{0.0f, -8.0f + dmath::sin(ctx.time * 3.0f + static_cast<float>(e.uid() % 7)) * 1.5f};
    const Rect dst = Rect::fromCenter(centre, {static_cast<float>(set->frameWidth), static_cast<float>(set->frameHeight)});
    ctx.r.drawWorldTexture(*set->texture, &src, dst);
    const Color glow = e.def().disguise->as == "health_orb" ? Color{255, 77, 109, 255} : Color{57, 240, 216, 255};
    ctx.lights.add(centre, 32.0f, glow);
    ctx.r.drawWorldGlow(centre, 9.0f, glow.withAlpha(90));
    return true;
}

void EnemyMechanics::renderOver(const Enemy& e, RenderContext& ctx, const Texture& tex, const Rect& src, const Rect& dst, Vec2 feet, bool flip) {
    const EnemyDefinition& d = e.def();
    const EnemyMech& m = e.mech();
    if (!e.alive()) return;
    const Vec2 mid = feet + Vec2{0.0f, -e.box.h * 0.5f};
    // « Rage au seuil »: the flash as it enrages, then its rage throbbing
    if (m.enraged) {
        const float pulse = 0.5f + 0.5f * dmath::sin(ctx.time * 10.0f);
        const Color c = d.enrage ? d.enrage->rage.tint : kEnrageTint;
        ctx.r.drawWorldTexture(tex, &src, dst, Color{c.r, c.g, c.b, static_cast<uint8_t>(40 + 50 * pulse)}, BlendMode::Additive, flip);
        if (m.enrageFlash > 0.0f)
            ctx.r.drawWorldTexture(tex, &src, dst, Color{255, 255, 255, static_cast<uint8_t>(m.enrageFlash / 0.5f * 230)}, BlendMode::Additive, flip);
    }
    // « Compte à rebours »: it glows hotter as its time runs out
    if (d.fuse && m.fuseLit) {
        const float left = std::max(0.0f, m.fuseLeft);
        const float rate = left < 1.0f ? 14.0f : 6.0f;
        const float pulse = 0.5f + 0.5f * dmath::sin(ctx.time * rate);
        ctx.r.drawWorldTexture(tex, &src, dst, Color{255, 90, 60, static_cast<uint8_t>(50 + 120 * pulse)}, BlendMode::Additive, flip);
    }
    // « Garde de face »: its guarded arc, bright when it blocks
    if (d.frontShield) {
        const WorldView& v = ctx.r.view();
        const float half = degToRad(d.frontShield->angle) * 0.5f;
        const float r = std::max(e.box.w, e.box.h) * 0.75f * v.scale;
        const uint8_t a = static_cast<uint8_t>(m.blockFlash > 0.0f ? 230 : 110);
        ctx.r.drawArc(v.toScreen(e.center()), r, std::max(2.0f, 1.2f * v.scale), m.shieldAngle - half, m.shieldAngle + half, Color{140, 220, 255, a});
    }
    // « Armure cassable »: its plates left (pips over it) and cracks on the one being broken
    if (d.armorPlates && m.plates > 0) {
        const float spacing = 5.0f, top = feet.y - e.box.h * d.scale - 4.0f;
        const float x0 = feet.x - spacing * static_cast<float>(m.plates - 1) * 0.5f;
        for (int i = 0; i < m.plates; ++i)
            ctx.r.fillWorldRect(Rect::fromCenter({x0 + spacing * static_cast<float>(i), top}, {4.0f, 3.0f}), Color{190, 200, 215, 230});
        const float worn = 1.0f - std::clamp(m.plateHp / std::max(0.01f, d.armorPlates->plateHp), 0.0f, 1.0f);
        if (worn > 0.05f) {
            const float s = ctx.r.view().scale / 3.0f;
            const Color crack{30, 26, 40, static_cast<uint8_t>(120 + 120 * worn)};
            ctx.r.drawWorldLine(mid + Vec2{-4, -5}, mid + Vec2{-1, 0}, crack, 1.5f * s);
            ctx.r.drawWorldLine(mid + Vec2{-1, 0}, mid + Vec2{-3, 5}, crack, 1.5f * s);
            if (worn > 0.4f) ctx.r.drawWorldLine(mid + Vec2{2, -6}, mid + Vec2{4, 2}, crack, 1.5f * s);
        }
    }
    if (m.plateFlash > 0.0f) {
        // a plate falls off: its pieces drop from its side
        const float k = 1.0f - m.plateFlash / 0.4f;
        for (int i = 0; i < 3; ++i)
            ctx.r.fillWorldRect(Rect::fromCenter(mid + Vec2{(static_cast<float>(i) - 1.0f) * 5.0f - e.facing * 4.0f, k * 18.0f + static_cast<float>(i) * 2.0f}, {3.0f, 3.0f}),
                                Color{190, 200, 215, static_cast<uint8_t>(230 * (1.0f - k))});
    }
    // stunned: stars turning over it
    if (m.stunLeft > 0.0f) {
        const Vec2 top = feet + Vec2{0.0f, -e.box.h * d.scale - 6.0f};
        for (int i = 0; i < 3; ++i) {
            const float a = ctx.time * 5.0f + static_cast<float>(i) * 2.094f;
            ctx.r.drawWorldGlow(top + Vec2{dmath::cos(a) * 7.0f, dmath::sin(a) * 2.5f}, 3.5f, Color{255, 230, 120, 220});
        }
    }
    // « Mimique »: the flash as it shows itself
    if (m.revealFlash > 0.0f)
        ctx.r.drawWorldTexture(tex, &src, dst, Color{255, 255, 255, static_cast<uint8_t>(m.revealFlash / 0.35f * 220)}, BlendMode::Additive, flip);
}

void EnemyMechanics::renderTop(const Enemy& e, RenderContext& ctx) {
    const EnemyDefinition& d = e.def();
    const EnemyMech& m = e.mech();
    if (!e.alive() || m.disguised) return;
    const Vec2 feet = lerpv(e.prevBox.bottomCenter(), e.box.bottomCenter(), ctx.alpha);
    const Vec2 mid = feet + Vec2{0.0f, -e.box.h * 0.5f};
    // « Compte à rebours »: its seconds over it
    if (d.fuse && m.fuseLit) {
        const int secs = std::max(0, static_cast<int>(std::ceil(m.fuseLeft)));
        const Color c = m.fuseLeft < 1.0f ? Color{255, 90, 60, 255} : Color{255, 236, 196, 255};
        drawNumber(ctx.r, std::to_string(secs), feet + Vec2{0.0f, -e.box.h * d.scale - 10.0f}, 1.6f, c);
    }
    // « Absorbeur d'élément »: the green number of its last heal, rising
    if (m.healTimer > 0.0f && m.healShown > 0.0f) {
        const int n = std::max(1, static_cast<int>(std::round(m.healShown)));
        const float k = 1.0f - m.healTimer / 0.9f;
        drawNumber(ctx.r, "+" + std::to_string(n), mid + Vec2{0.0f, -e.box.h * 0.6f - 10.0f * k}, 1.4f,
                   Color{110, 240, 130, static_cast<uint8_t>(255 * std::min(1.0f, m.healTimer / 0.3f))});
    }
    // « Jumeaux liés »: the beam to its twin (drawn once, by the first in uid), and a fallen one's time left
    if (d.link && m.beamShown) drawBeam(ctx, e.center(), m.partnerAt, d.link->beamColor, ctx.time, d.link->beamDamage > 0.0f ? 1.0f : 0.6f);
    // « Totem »: the beam that shields it, while its totem stands
    if (d.totem && m.totemShown) drawBeam(ctx, m.totemAt, e.center(), d.totem->beamColor, ctx.time + 0.5f, 0.8f);
    if (e.state() == EnemyState::Fallen && d.link) {
        const WorldView& v = ctx.r.view();
        const float left = std::clamp(m.reviveLeft / std::max(0.1f, d.link->reviveSeconds), 0.0f, 1.0f);
        const Vec2 c = v.toScreen(mid);
        ctx.r.drawRing(c, 7.0f * v.scale, 2.0f + 2.0f, Color{16, 10, 22, 160});
        ctx.r.drawArc(c, 7.0f * v.scale, std::max(1.5f, 1.4f * v.scale), -kPi * 0.5f, -kPi * 0.5f + 2.0f * kPi * (1.0f - left), d.link->beamColor);
    }
    // « Aura d'aimant »: its reach, rings flowing in (a pull) or out (a push); its core
    if (d.pullAura) {
        const EnemyPullAura& a = *d.pullAura;
        const Color c = a.strength >= 0.0f ? Color{170, 140, 255, 255} : Color{140, 220, 255, 255};
        for (int i = 0; i < 3; ++i) {
            float k = std::fmod(ctx.time * 0.5f + static_cast<float>(i) / 3.0f, 1.0f);
            if (a.strength >= 0.0f) k = 1.0f - k;
            ctx.r.drawWorldCircle(mid, a.radius * (0.25f + 0.75f * k), c.withAlpha(static_cast<uint8_t>(90 * (1.0f - std::abs(k - 0.5f) * 2.0f) + 20)), 1.5f);
        }
        if (a.coreRadius > 0.0f) ctx.r.drawWorldGlow(mid, a.coreRadius, Color{255, 90, 110, 90});
    }
}

}  // namespace cosmic
