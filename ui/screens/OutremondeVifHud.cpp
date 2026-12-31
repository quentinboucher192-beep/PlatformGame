#include "ui/screens/OutremondeVifHud.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

#include "engine/rendering/HudArt.h"
#include "engine/core/Application.h"
#include "engine/resources/ResourceManager.h"
#include "game/gameplay/GameWorld.h"
#include "game/outremonde/Partie.h"
#include "game/outremonde/VifDessin.h"
#include "ui/screens/OutremondeHud.h"
#include "ui/widgets/UIContext.h"

namespace cosmic::outremonde {

namespace {
// Logical sizes, at the scale of the bar.
constexpr float kFont = 22.0f;  // the block's
constexpr float kMarge = 14.0f, kGoutte = 32.0f, kGap = 20.0f;
constexpr float kHaut = 36.0f, kEcart = 11.0f;  // its height, its distance from the block
constexpr int kTraits = 24;
constexpr float kTraitPas = 5.0f, kTraitLarge = 3.0f;
constexpr float kPlaquePas = 18.0f, kPlaquePixel = 1.5f;  // a plate's room: the widest frame (12 px) at that size
constexpr float kTraitHauts[kTraits] = {9, 14, 11, 18, 12, 20, 15, 10, 17, 22, 13, 16, 8, 19, 12, 21, 14, 10, 18, 13, 22, 16, 11, 20};
constexpr float kGainTemps = 3.0f, kGainFondu = 0.4f, kAnneauTemps = 0.8f, kBrisTemps = 0.5f;
constexpr Color kRose{232, 176, 200, 255}, kOr{242, 195, 107, 255};

struct Largeurs {
    float reserve = 0, gain = 0, total = 0;
};

Largeurs mesurer(UIContext& ui, bool reduite, float k) {
    auto S = [&](float v) { return ui.s(v) * k; };
    auto W = [&](const std::string& t) { return ui.text().measure(t, FontFace::Bold, S(kFont)).x; };
    Largeurs l;
    l.reserve = W("888");
    l.gain = W("+" + nombre(6000));  // the dearest guardian
    l.total = S(kMarge) + S(kGoutte) + S(4) + l.reserve + S(kGap) + S(kPlaquePas) * static_cast<float>(kPlaquesMax) + S(kMarge);
    if (!reduite) l.total += S(kTraitPas) * static_cast<float>(kTraits) + S(kGap) + S(kGap) + l.gain;
    return l;
}
}  // namespace

VifPlace vifPlace(UIContext& ui, const GameWorld& w, const Rect& bloc, float k, const std::vector<Rect>& evite) {
    if (!w.outremonde || w.outremonde->vif.points <= 0 || bloc.w <= 0.0f) return {};
    const float W = ui.screenW(), H = ui.screenH();
    // The line of « Coffre ouvert ! », « Une salle cachée dans les racines ! »… (Style::Secret in Hud::drawMessages), its
    // glow included: the whole width, the levels hold their own sentences.
    const Rect message = Rect::fromCenter({W * 0.5f, H * 0.2f}, {W, std::max(ui.s(48), ui.text().measure("Coffre ouvert !", FontFace::Title, ui.s(34)).y)});

    enum class Cote { Dessous, Dessus, Droite, Gauche };
    struct Essai {
        bool reduite;
        Cote cote;
    };
    constexpr Essai essais[] = {{false, Cote::Dessous}, {false, Cote::Dessus}, {true, Cote::Dessous},
                                {true, Cote::Dessus},   {true, Cote::Droite},  {true, Cote::Gauche}};
    for (const Essai& e : essais) {
        float kb = k;
        // Under a block that is itself above the message: smaller if need be, to end above it (large scales only).
        if (e.cote == Cote::Dessous && bloc.bottom() < message.y)
            kb = std::clamp((message.y - bloc.bottom() - 1.0f) / ui.s(kEcart + kHaut), k * 0.6f, k);
        const float ecart = ui.s(kEcart) * kb;
        Rect zone{0.0f, 0.0f, mesurer(ui, e.reduite, kb).total, ui.s(kHaut) * kb};
        if (e.cote == Cote::Dessous || e.cote == Cote::Dessus) {
            // Whole pixels at the right edge: x + w never passes the screen by a rounding.
            zone.x = std::max(0.0f, std::min(bloc.center().x - zone.w * 0.5f, std::floor(W - zone.w)));
            zone.y = e.cote == Cote::Dessous ? bloc.bottom() + ecart : bloc.y - ecart - zone.h;
        } else {
            zone.x = e.cote == Cote::Droite ? bloc.right() + ecart : bloc.x - ecart - zone.w;
            zone.y = bloc.center().y - zone.h * 0.5f;
        }
        const Rect ecran{0.0f, 0.0f, W, H};
        if (!ecran.containsRect(zone) || zone.intersects(message)) continue;
        const bool libre = std::none_of(evite.begin(), evite.end(), [&](const Rect& r) { return r.w > 0.0f && zone.intersects(r); });
        if (libre) return {zone, kb, e.reduite};
    }
    return {};
}

void vifDessiner(UIContext& ui, const GameWorld& w, const VifPlace& p, float time) {
    HudArt art(ui.r(), ui.app().resources());
    if (!w.outremonde || p.zone.w <= 0.0f) return;
    const Vif& vif = w.outremonde->vif;
    const VifVue& vue = w.outremonde->vue();
    auto S = [&](float v) { return ui.s(v) * p.k; };
    const Largeurs l = mesurer(ui, p.reduite, p.k);
    const int reserve = vif.reserve();
    const bool pleine = reserve >= kReserveMax;
    const float cy = p.zone.center().y;
    float x = p.zone.x + S(kMarge);
    art.panel(p.zone, p.zone.h * 0.5f, {6, 10, 22, 150});

    // The drop and the reserve; a vif just won: a ring turns around the drop.
    auto cellule = [](int rang, float t) { return rang * kIconFrames + static_cast<int>(std::max(0.0f, t) * kIconFps) % kIconFrames; };
    const Vec2 goutte{x + S(kGoutte) * 0.5f, cy};
    icone(ui, kVifSheet, cellule(VifGoutte, time), Rect::fromCenter(goutte, {S(kGoutte), S(kGoutte)}), pleine ? kOr : Color::white());
    if (const float t = w.time() - vue.vifA; t >= 0.0f && t < kAnneauTemps)
        icone(ui, kVifSheet, VifAnneau * kIconFrames + std::min(kIconFrames - 1, static_cast<int>(t / kAnneauTemps * kIconFrames)),
              Rect::fromCenter(goutte, {S(kHaut), S(kHaut)}));
    x += S(kGoutte) + S(4);
    ui.label(std::to_string(reserve), {x, cy}, kFont * p.k, pleine ? kOr : ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
    x += l.reserve + S(kGap);

    // The strokes: what is won of the next vif.
    if (!p.reduite) {
        const int gagne = gagnes(vif.points);
        const int64_t de = seuil(gagne), a = seuil(gagne + 1);
        const int allumes = pleine ? kTraits : static_cast<int>(static_cast<int64_t>(kTraits) * (vif.points - de) / std::max<int64_t>(1, a - de));
        for (int i = 0; i < kTraits; ++i) {
            const float h = S(kTraitHauts[i]);
            art.flat({x + S(kTraitPas) * static_cast<float>(i), cy - h * 0.5f, std::max(1.0f, S(kTraitLarge)), h}, 0.0f, i < allumes ? (pleine ? kOr : kRose) : Color{42, 36, 79, 255});
        }
        x += S(kTraitPas) * static_cast<float>(kTraits) + S(kGap);
    }

    // The plates owned: whole (pale when her form cannot use them now: Mini has one), or broken (another shape, not only
    // another colour).
    if (vif.portee != Armure::Aucune) {
        ResourceManager& res = ui.app().resources();
        const float depuis = w.time() - vue.brisA;
        const int utiles = w.outremonde->plaquesVisibles(w);
        for (int i = 0; i < std::min(vif.plaques(), kPlaquesMax); ++i) {
            std::string nom;
            if (i < vif.entieres)
                nom = "flotte_p" + std::to_string((static_cast<int>(std::max(0.0f, time) * kIconFps) + i * 3) % kIconFrames);
            else if (i < vif.entieres + vue.bris && depuis >= 0.0f && depuis < kBrisTemps)
                nom = "brise_p" + std::to_string(std::min(5, static_cast<int>(depuis / kBrisTemps * 6.0f)));
            else
                nom = "brise_p2";
            const Rect* src = cadreArmure(res, vif.portee, nom);
            const TexturePtr tex = src ? res.texture(armureInfo(vif.portee).planche) : nullptr;
            if (tex) ui.r().drawTexture(*tex, src, Rect::fromCenter({x + S(kPlaquePas) * (static_cast<float>(i) + 0.5f), cy}, src->size() * S(kPlaquePixel)),
                                          i >= utiles && i < vif.entieres ? Color{255, 255, 255, 90} : Color::white());
        }
    }
    x += S(kPlaquePas) * static_cast<float>(kPlaquesMax) + S(kGap);

    // The last gain: bright at its full rate, pale at half, grey at one point.
    const float t = w.time() - vue.gainA;
    if (!p.reduite && vue.gain > 0 && t >= 0.0f && t < kGainTemps + kGainFondu) {
        const float vu = std::min(1.0f, (kGainTemps + kGainFondu - t) / kGainFondu);
        const Color c = vue.tarif >= 2 ? Color{150, 154, 170, 255} : Color{255, 222, 236, 255};
        const std::string gain = "+" + nombre(vue.gain);
        const float f = ui.fitFont(gain, FontFace::Bold, kFont * p.k, l.gain, 0.4f);
        ui.label(gain, {x, cy}, f, c.withAlphaF(vu * (vue.tarif == 1 ? 0.6f : 1.0f)), Align::Left, FontFace::Bold, VAlign::Middle);
    }
}

}  // namespace cosmic::outremonde
