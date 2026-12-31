#include "ui/screens/OutremondeHud.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <string>

#include "engine/rendering/HudArt.h"
#include "engine/core/Application.h"
#include "engine/resources/ResourceManager.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/outremonde/Partie.h"
#include "ui/screens/OutremondeVifHud.h"
#include "ui/widgets/Glyphs.h"
#include "ui/widgets/UIContext.h"

namespace cosmic::outremonde {

namespace {
constexpr float kFont = 22.0f;   // logical size of the numbers
constexpr float kIcon = 32.0f;
constexpr float kGap = 20.0f;    // between two groups
constexpr float kBar = 76.0f;

struct Mise {
    float vies = 0, eclats = 0, bourse = 0, boussole = 0;  // widths of the groups (0: absent)
    float total = 0;
};

std::string eights(int digits) { return std::string(static_cast<size_t>(std::max(1, digits)), '8'); }

int digitsOf(int n) {
    int d = 1;
    for (; n >= 10; n /= 10) ++d;
    return d;
}

/// The widths, from the widest numbers each group can show now (they never jump while a number changes).
Mise mesurer(UIContext& ui, const Partie& p, float k) {
    auto S = [&](float v) { return ui.s(v) * k; };
    auto W = [&](const std::string& t) { return ui.text().measure(t, FontFace::Bold, S(kFont)).x; };
    Mise m;
    m.vies = S(kIcon) + S(4) + W("×88");
    m.eclats = S(kIcon) + S(4) + S(kBar) + S(8) + W("88/100");
    m.bourse = S(kIcon) + S(4) + W(nombre(std::stoi(eights(std::max(3, digitsOf(p.etat.bourse))))));
    if (p.etat.boussole > 0) m.boussole = S(kIcon) + S(4) + W("88:88");  // a Boussole des secrets at work: what it has left
    m.total = m.vies + S(kGap) + m.eclats + S(kGap) + m.bourse + (m.boussole > 0 ? S(kGap) + m.boussole : 0.0f);
    return m;
}

/// The block's middle, brought back so that all its room stays on the screen: a place chosen in the HUD editor is measured
/// there with the campaign's narrower count of shards.
float centre(UIContext& ui, float x, float total, float k) {
    const float half = total * 0.5f + ui.s(18) * k;
    return std::max(half, std::min(x, ui.screenW() - half));
}

/// The block alone, without the bar of the vif.
Rect blocZone(UIContext& ui, const Partie& p, Vec2 o, float k) {
    auto S = [&](float v) { return ui.s(v) * k; };
    const Mise m = mesurer(ui, p, k);
    return {centre(ui, o.x, m.total, k) - m.total * 0.5f - S(18), o.y - S(8), m.total + S(36), S(50)};
}
}  // namespace

int hudCell(HudIcon icon, float time) {
    return static_cast<int>(icon) * kIconFrames + static_cast<int>(std::max(0.0f, time) * kIconFps) % kIconFrames;
}

void icone(UIContext& ui, const char* sheet, int cell, const Rect& dst, Color tint) {
    auto tex = ui.app().resources().texture(sheet);
    if (!tex || cell < 0) return;
    const float c = static_cast<float>(kIconCell);
    const Rect src{static_cast<float>(cell % kIconFrames) * c, static_cast<float>(cell / kIconFrames) * c, c, c};
    ui.r().drawTexture(*tex, &src, dst, tint);
}

std::string nombre(int n) {
    std::string s = std::to_string(std::max(0, n));
    for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<size_t>(i), " ");
    return s;
}

Rect hudZone(UIContext& ui, const GameWorld& w, Vec2 o, float k, const std::vector<Rect>& evite) {
    if (!w.outremonde) return {};
    const Rect bloc = blocZone(ui, *w.outremonde, o, k), vif = vifPlace(ui, w, bloc, k, evite).zone;
    if (vif.w <= 0.0f) return bloc;
    const float x = std::min(bloc.x, vif.x), y = std::min(bloc.y, vif.y);
    return {x, y, std::max(bloc.right(), vif.right()) - x, std::max(bloc.bottom(), vif.bottom()) - y};
}

void hudDessiner(UIContext& ui, const GameWorld& w, Vec2 o, float k, float time, const std::vector<Rect>& evite) {
    HudArt art(ui.r(), ui.app().resources());
    if (!w.outremonde) return;
    const Partie& p = *w.outremonde;
    auto S = [&](float v) { return ui.s(v) * k; };
    const Mise m = mesurer(ui, p, k);
    float x = centre(ui, o.x, m.total, k) - m.total * 0.5f;
    const float cy = o.y + S(17);
    art.panel({x - S(14), o.y - S(6), m.total + S(28), S(46)}, S(23), {6, 10, 22, 150});
    auto icon = [&](HudIcon i, float at) { outremonde::icone(ui, outremonde::kHudSheet, hudCell(i, time), {at, cy - S(kIcon) * 0.5f, S(kIcon), S(kIcon)}); };
    auto text = [&](const std::string& t, float at, Color c) { ui.label(t, {at, cy}, kFont * k, c, Align::Left, FontFace::Bold, VAlign::Middle); };
    // The lives.
    icon(IconVie, x);
    text("×" + std::to_string(p.etat.vies), x + S(kIcon) + S(4), p.etat.vies <= 1 ? ui.theme().danger : ui.theme().text);
    x += m.vies + S(kGap);
    // The shards toward the next life: a bar, then « 37/100 ».
    icon(IconEclats, x);
    const Rect bar{x + S(kIcon) + S(4), cy - S(5), S(kBar), S(10)};
    art.panel(bar, S(5), {42, 36, 79, 255});
    const float fill = p.etat.vies >= kViesMax ? 1.0f : static_cast<float>(p.versVie()) / static_cast<float>(kEclatsParVie);
    if (fill > 0.0f) art.panel({bar.x, bar.y, std::max(S(10), bar.w * fill), bar.h}, S(5), p.etat.vies >= kViesMax ? Color{242, 195, 107, 255} : Color{57, 240, 216, 255});
    text(std::to_string(p.versVie()) + "/" + std::to_string(kEclatsParVie), bar.right() + S(8), ui.theme().textDim);
    x += m.eclats + S(kGap);
    // The purse.
    icon(IconBourse, x);
    text(nombre(p.etat.bourse), x + S(kIcon) + S(4), Color{57, 240, 216, 255});
    x += m.bourse + S(kGap);
    // The Boussole des secrets at work: its icon stirs the nearer a hidden room is, with the minutes it has left.
    if (m.boussole > 0.0f)
        if (const Objet* b = p.catalogue().objet("boussole")) {
            const float proche = p.boussoleSignal(w);
            // Fixed paces: a pace that followed the distance would jump at each step (the time only grows).
            const float shake = proche > 0.0f ? std::sin(time * 30.0f) * S(1.0f + 3.0f * proche) : 0.0f;
            const Vec2 c{x + S(kIcon) * 0.5f + shake, cy};
            if (proche > 0.0f) ui.r().drawGlow(c, S(kIcon) * (0.7f + 0.5f * proche), Color{57, 240, 216, 255}.withAlphaF(0.25f + 0.45f * proche));
            outremonde::icone(ui, outremonde::kIconSheet, Catalogue::cell(*b, proche > 0.0f ? time * 2.0f : 0.0f),
                              {c.x - S(kIcon) * 0.5f, cy - S(kIcon) * 0.5f, S(kIcon), S(kIcon)});
            const int left = (p.etat.boussole + kSimHz - 1) / kSimHz;  // seconds, the one begun counts
            text(std::format("{}:{:02}", left / 60, left % 60), x + S(kIcon) + S(4), proche > 0.0f ? Color{57, 240, 216, 255} : ui.theme().textDim);
        }
    vifDessiner(ui, w, vifPlace(ui, w, blocZone(ui, p, o, k), k, evite), time);
}

namespace {
constexpr float kCase = 48.0f, kEcart = 8.0f, kTexte = 190.0f;  // a slot, between two, the room of the chosen one's lines
}

Vec2 barreTaille(UIContext& ui, float k) { return {ui.s(kBarre * kCase + (kBarre - 1) * kEcart + 12.0f + kTexte) * k, ui.s(kCase) * k}; }

void barreDessiner(UIContext& ui, const GameWorld& w, Vec2 o, float k, float time) {
    HudArt art(ui.r(), ui.app().resources());
    if (!w.outremonde) return;
    const Partie& p = *w.outremonde;
    auto S = [&](float v) { return ui.s(v) * k; };
    constexpr Color kOr{255, 210, 90, 255};
    const float c = S(kCase);
    for (int i = 0; i < kBarre; ++i) {
        const Rect r{o.x + static_cast<float>(i) * (c + S(kEcart)), o.y, c, c};
        const Objet* ob = p.catalogue().objet(p.etat.barre[static_cast<size_t>(i)]);
        const int n = ob ? p.etat.sac.compte(ob->id) : 0;
        const bool on = i == p.etat.choisie && ob;
        art.panel(r, S(9), on ? Color{58, 48, 20, 225} : Color{8, 12, 26, 200});
        art.rim(r, S(9), on ? kOr : Color{110, 120, 160, 140}, on ? S(3) : S(1.5f));
        // Kept while none are left: greyed, until one is picked up again.
        if (ob) icone(ui, kIconSheet, Catalogue::cell(*ob, on ? time : 0.0f), r.expanded(-S(8)), n > 0 ? Color::white() : Color{255, 255, 255, 80});
        ui.label(std::to_string(i + 1), {r.x + S(5), r.y + S(10)}, 13.0f * k, ui.theme().textDim, Align::Left, FontFace::Bold, VAlign::Middle);
        if (ob) {
            const std::string t = "×" + std::to_string(std::min(n, 99));
            const float fs = ui.fitFont(t, FontFace::Bold, 14.0f * k, c * 0.6f);
            ui.label(t, {r.right() - S(4), r.bottom() - S(9)}, fs, n > 0 ? Color::white() : ui.theme().danger, Align::Right, FontFace::Bold, VAlign::Middle);
        }
    }
    // The chosen one: its name, then Haut + Interagir (its own key is written on its slot).
    const Objet* ob = p.catalogue().objet(p.etat.rapide());
    if (!ob) return;
    const float tx = o.x + kBarre * (c + S(kEcart)) - S(kEcart) + S(12), room = S(kTexte);
    const float fs = ui.fitFont(ob->name, FontFace::Bold, 17.0f * k, room, 0.8f);
    ui.label(ui.elide(ob->name, FontFace::Bold, fs, room), {tx, o.y + c * 0.27f}, fs, kOr, Align::Left, FontFace::Bold, VAlign::Middle);
    float gh = S(20);
    if (const float kw = Glyphs::drawKeys(ui, {Action::MoveUp, Action::Interact}, {0.0f, 0.0f}, gh, false); kw > room) gh *= room / kw;
    Glyphs::drawKeys(ui, {Action::MoveUp, Action::Interact}, {tx, o.y + c * 0.72f}, gh);
}

}  // namespace cosmic::outremonde
