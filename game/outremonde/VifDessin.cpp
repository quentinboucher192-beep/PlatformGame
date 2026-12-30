#include "game/outremonde/VifDessin.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>

#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/gameplay/AttackFx.h"
#include "game/gameplay/Entity.h"
#include "game/gameplay/GameWorld.h"
#include "game/outremonde/Partie.h"
#include "game/player/Player.h"

namespace cosmic::outremonde {

namespace {
constexpr float kTour = 6.2831853f;
constexpr float kAnimTemps = 0.5f;   // a plate breaking, coming back; the gust of the Ramure
constexpr float kGrainsTemps = 0.6f;
constexpr int kBrisCadres = 6;

/// A frame of the armour's sheet at its own size (one texel for one pixel of the world).
void dessiner(RenderContext& ctx, Armure a, const std::string& nom, Vec2 centre) {
    const Rect* src = cadreArmure(ctx.res, a, nom);
    if (!src) return;
    if (const TexturePtr tex = ctx.res.texture(armureInfo(a).planche)) ctx.r.drawWorldTexture(*tex, src, Rect::fromCenter(centre, src->size()));
}

/// The creature marked by the Rancune: the mark over it, the time left around it, a guardian's blows counted above.
void dessinerMarque(const GameWorld& w, RenderContext& ctx) {
    const Partie& p = *w.outremonde;
    const Enemy* e = w.findEnemy(p.marque());
    if (!e || !e->alive()) return;
    const Vec2 c = lerpv(e->prevBox.center(), e->box.center(), ctx.alpha) - Vec2{0.0f, e->box.h * 0.5f + 20.0f};
    dessiner(ctx, Armure::Rancune, "effet" + std::to_string(static_cast<int>(std::max(0.0f, ctx.time) * kIconFps) % kIconFrames), c);
    const float reste = std::clamp(p.marqueReste() * 120.0f / static_cast<float>(kMarquePas), 0.0f, 1.0f);
    AttackFx fx(ctx);
    fx.arcRing(c, 15.0f, -kTour * 0.25f - kTour * 0.5f * reste, kTour * reste, {255, 96, 84, 255});
    if (!e->def().isBoss) return;
    // One spark a blow, lit once it is counted (the sheet's sparks, as a bomb's fuse light: never a bare rectangle).
    for (int i = 0; i < kGardienCoups; ++i) {
        const Vec2 at = c + Vec2{(static_cast<float>(i) - static_cast<float>(kGardienCoups - 1) * 0.5f) * 5.0f, -21.0f};
        const bool fait = i < p.marqueCoups();
        fx.soft(AttackFx::Soft::Spark, fait ? 0 : 2, at, {7.0f, 7.0f}, fait ? Color{255, 96, 84, 255} : Color{150, 124, 142, 150});
    }
}

/// The frame `i` of an armour's effect, a loop at `time` (seconds).
std::string boucle(float time, int decale = 0) { return "effet" + std::to_string((static_cast<int>(std::max(0.0f, time) * kIconFps) + decale) % kIconFrames); }

/// 2.244: what the armours of the regions leave in the world. `bris` 0..1 the plate breaking now (< 0: none).
void dessinerEffets(const GameWorld& w, RenderContext& ctx, bool devant, float bris) {
    const Partie& p = *w.outremonde;
    const Partie::Durables& d = p.durables();
    const Player& nova = w.player();
    const Vec2 c = lerpv(nova.prevBox.center(), nova.box.center(), ctx.alpha);
    for (const Armure a : p.vif.effets()) {
        switch (a) {
            case Armure::Tison:  // the pool, under everything that stands in it
                if (!devant && d.tison > 0) dessiner(ctx, a, boucle(ctx.time), d.flaque.center());
                break;
            case Armure::Chaudronne:  // the steam, over her
                if (devant && nova.voile > 0) dessiner(ctx, a, boucle(ctx.time), c);
                break;
            case Armure::Facette:
                if (devant && nova.reflet > 0) dessiner(ctx, a, boucle(ctx.time), c);
                break;
            case Armure::Halo:
                if (devant && d.halo > 0) {
                    dessiner(ctx, a, boucle(ctx.time), p.halo(w));
                    dessiner(ctx, a, "flotte_g" + std::to_string(static_cast<int>(std::max(0.0f, ctx.time) * kIconFps) % kIconFrames), p.halo(w));
                }
                break;
            case Armure::Corolle:
                if (devant)
                    for (size_t i = 0; i < d.petales.size(); ++i) dessiner(ctx, a, boucle(ctx.time, static_cast<int>(i) * 3), d.petales[i].pos);
                break;
            case Armure::Croute:
                if (devant && d.croute > 0)
                    if (const Enemy* e = w.findEnemy(d.enlisee); e && e->alive()) dessiner(ctx, a, boucle(ctx.time), Vec2{e->box.center().x, e->box.bottom() - 8.0f});
                break;
            case Armure::Conque:  // its ring, once, where it was sung
                if (!devant && d.conque > 0) {
                    const float u = 1.0f - static_cast<float>(d.conque) / static_cast<float>(kConqueTemps);
                    if (u < 0.25f) dessiner(ctx, a, "effet" + std::to_string(std::min(7, static_cast<int>(u * 32.0f))), d.conqueOu);
                }
                break;
            case Armure::Eclaircie:  // the bolt over the creature it struck
                if (devant && d.eclair > 0) dessiner(ctx, a, "effet" + std::to_string(std::min(7, (30 - d.eclair) * 8 / 30)), d.eclairOu - Vec2{0.0f, 32.0f});
                break;
            case Armure::Veilleuse:
            case Armure::Ressort:
            case Armure::Proue:  // a burst where the plate broke (the decoy is the world's own drawing)
                if (devant && bris >= 0.0f) dessiner(ctx, a, "effet" + std::to_string(std::min(7, static_cast<int>(bris * 8.0f))), p.vue().brisOu);
                break;
            default: break;
        }
    }
    // The Unisson's own: its braid where the plate broke.
    if (devant && bris >= 0.0f && p.vif.portee == Armure::Unisson)
        dessiner(ctx, Armure::Unisson, "effet" + std::to_string(std::min(7, static_cast<int>(bris * 8.0f))), p.vue().brisOu);
}

/// The grains of the last victory fly to Nova (already counted: for the eyes only).
/// shortcut: one swarm, the last gain's; keep a list when two victories at once must both show.
void dessinerGrains(const GameWorld& w, RenderContext& ctx) {
    const VifVue& v = w.outremonde->vue();
    const float t = (w.time() - v.gainA) / kGrainsTemps;
    if (!v.gainLieu || t < 0.0f || t >= 1.0f) return;
    const TexturePtr tex = ctx.res.texture(kVifSheet);
    if (!tex) return;
    const Vec2 nova = lerpv(w.player().prevBox.center(), w.player().box.center(), ctx.alpha);
    const Vec2 d = (nova - v.gainOu).normalized();
    for (int i = 0; i < 6; ++i) {
        const float f = static_cast<float>(i);
        const float u = std::clamp(t * 1.4f - f * 0.08f, 0.0f, 1.0f);  // one after the other, all home at the end
        if (u >= 1.0f) continue;
        const Vec2 at = lerpv(v.gainOu, nova, u * u) + Vec2{-d.y, d.x} * (dmath::sin(u * kPi) * (f - 2.5f) * 6.0f);
        const float c = static_cast<float>(kIconCell);
        const Rect src{static_cast<float>((static_cast<int>(std::max(0.0f, ctx.time) * kIconFps) + i) % kIconFrames) * c, static_cast<float>(VifGrains) * c, c, c};
        ctx.r.drawWorldTexture(*tex, &src, Rect::fromCenter(at, {16.0f, 16.0f}));
    }
}
}  // namespace

std::vector<PlaqueVue> plaquesAutour(const GameWorld& w, float alpha, float time) {
    std::vector<PlaqueVue> out;
    const Player& p = w.player();
    if (!w.outremonde || !p.alive() || p.state() == PlayerState::Respawn || p.inPipe() || p.formes().morph > 0.0f) return out;
    const int n = w.outremonde->plaquesVisibles(w);
    const Vec2 c = lerpv(p.prevBox.center(), p.box.center(), alpha);
    const float rx = std::min(22.0f, p.box.w * 0.5f + 9.0f);  // her box: every form, the ones to come too
    for (int i = 0; i < n; ++i) {
        const float a = time * 1.6f + static_cast<float>(i) * kTour / static_cast<float>(n);
        const float s = dmath::sin(a);
        out.push_back({c + Vec2{dmath::cos(a) * rx, s * 4.0f}, s > 0.0f, p.formes().current() == Forme::Mini});
    }
    return out;
}

void dessinerVif(const GameWorld& w, RenderContext& ctx, bool devant) {
    if (!w.outremonde) return;
    const Partie& p = *w.outremonde;
    const VifVue& v = p.vue();
    const Armure a = p.vif.portee;
    const float bris = (w.time() - v.brisA) / kAnimTemps, retour = (w.time() - v.retourA) / kAnimTemps;
    const bool brise = v.bris > 0 && bris >= 0.0f && bris < 1.0f;
    // The gust of the Ramure: behind Nova, she stays readable.
    const std::vector<Armure> effets = p.vif.effets();
    if (!devant && std::find(effets.begin(), effets.end(), Armure::Ramure) != effets.end() && brise) dessiner(ctx, Armure::Ramure, "effet" + std::to_string(std::min(7, static_cast<int>(bris * 8.0f))), v.brisOu);
    const std::vector<PlaqueVue> plaques = plaquesAutour(w, ctx.alpha, ctx.time);
    for (size_t i = 0; i < plaques.size(); ++i) {
        const PlaqueVue& q = plaques[i];
        if (q.devant != devant) continue;
        const char* taille = q.petite ? "p" : "g";
        // The plate that comes back is the last one: its breaking played backwards.
        if (i + 1 == plaques.size() && retour >= 0.0f && retour < 1.0f)
            dessiner(ctx, a, std::string("brise_") + taille + std::to_string(kBrisCadres - 1 - std::min(kBrisCadres - 1, static_cast<int>(retour * kBrisCadres))), q.centre);
        else
            dessiner(ctx, a, std::string("flotte_") + taille + std::to_string((static_cast<int>(std::max(0.0f, ctx.time) * kIconFps) + static_cast<int>(i) * 3) % kIconFrames), q.centre);
    }
    dessinerEffets(w, ctx, devant, brise ? bris : -1.0f);
    if (!devant) return;
    if (brise)
        for (int i = 0; i < v.bris; ++i)
            dessiner(ctx, a, std::string("brise_") + (v.brisMini ? "p" : "g") + std::to_string(std::min(kBrisCadres - 1, static_cast<int>(bris * kBrisCadres))),
                     v.brisOu + Vec2{(static_cast<float>(i) - static_cast<float>(v.bris - 1) * 0.5f) * 14.0f, 0.0f});
    dessinerMarque(w, ctx);
    dessinerGrains(w, ctx);
}

const Rect* cadreArmure(ResourceManager& res, Armure a, const std::string& nom) {
    static std::array<std::map<std::string, Rect>, static_cast<size_t>(Armure::Count)> planches;  // read once
    if (a == Armure::Aucune || a >= Armure::Count) return nullptr;
    std::map<std::string, Rect>& cadres = planches[static_cast<size_t>(a)];
    if (cadres.empty())
        if (auto j = res.json(armureInfo(a).cadres); j && j->contains("frames") && (*j)["frames"].is_object())
            for (auto& [k, v] : (*j)["frames"].items())
                if (v.is_array() && v.size() == 4) cadres[k] = {v[0].get<float>(), v[1].get<float>(), v[2].get<float>(), v[3].get<float>()};
    const auto it = cadres.find(nom);
    return it == cadres.end() ? nullptr : &it->second;
}

}  // namespace cosmic::outremonde
