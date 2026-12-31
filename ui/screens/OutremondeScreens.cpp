#include "ui/screens/OutremondeScreens.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <string>
#include <utility>
#include <vector>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/Easing.h"
#include "engine/core/I18n.h"
#include "game/GameServices.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/gameplay/GameWorld.h"
#include "game/outremonde/Commande.h"
#include "ui/screens/OutremondeHud.h"
#include "game/outremonde/Partie.h"
#include "ui/screens/CreatureArt.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/OutremondeOutils.h"
#include "ui/screens/OutremondeBase.h"
#include "ui/screens/PauseMenu.h"
#include "ui/widgets/Glyphs.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {

using outremonde::Catalogue;
using outremonde::Commande;
using outremonde::Objet;
using outremonde::Partie;
using outremonde::Pile;
using namespace outremonde::outils;

/// A slot of a container: its frame, the object's icon, how many.
void dessinerCase(UIContext& ui, const Catalogue& cat, const Pile& pile, const Rect& r, bool choisi, bool tenu, bool rapide, float time) {
    HudArt art(ui.r(), ui.app().resources());
    const float rad = r.w * 0.14f;
    art.panel(r, rad, tenu ? Color{52, 44, 20, 240} : kCase);
    art.rim(r, rad, tenu ? kOr : choisi ? kCyan : kBord, std::max(1.0f, (tenu || choisi) ? r.w * 0.045f : r.w * 0.02f));
    const Objet* o = pile.vide() ? nullptr : cat.objet(pile.id);
    if (!o) return;
    const float pad = r.w * 0.12f;
    outremonde::icone(ui, outremonde::kIconSheet, Catalogue::cell(*o, choisi ? time : 0.0f), r.expanded(-pad));
    if (rapide) {
        const float d = r.w * 0.16f;  // the quick object: a gold corner
        art.panel({r.x + r.w * 0.07f, r.y + r.w * 0.07f, d, d}, d * 0.5f, kOr);
    }
    if (pile.n > 1) {
        const std::string n = std::to_string(pile.n);
        const float size = r.w * 0.3f / ui.scale();
        const float w = width(ui, n, FontFace::Bold, size), h = lineHeight(ui, FontFace::Bold, size);
        const Rect tag{r.right() - w - r.w * 0.14f, r.bottom() - h - r.w * 0.04f, w + r.w * 0.1f, h};
        art.panel(tag, h * 0.3f, Color{6, 10, 22, 220});
        ui.label(n, tag.center(), size, Color::white(), Align::Center, FontFace::Bold, VAlign::Middle);
    }
}

}  // namespace

void outremondeCase(UIContext& ui, const Catalogue& cat, const Pile& pile, const Rect& r, bool choisi, bool tenu, bool rapide, float time) {
    dessinerCase(ui, cat, pile, r, choisi, tenu, rapide, time);
}
void outremondeLigne(UIContext& ui, const std::string& t, Vec2 pos, float size, float room, Color c, FontFace face, Align a) {
    ligne(ui, t, pos, size, room, c, face, a);
}
bool outremondeBouton(UIContext& ui, const std::string& id, const Rect& r, const std::string& text, bool enabled, float size) {
    return bouton(ui, id, r, text, enabled, size);
}

// ---------------------------------------------------------------------------------------------- the bag, in the pause

bool drawOutremondeSac(GameServices& g, GameScene& game, PauseMenu& menu, OutremondeSacVue& v) {
    UIContext& ui = g.ui;
    HudArt art(ui.r(), ui.app().resources());
    Partie* p = game.outremondePartie();
    GameWorld* world = game.world();
    if (!p || !world) return false;
    const Catalogue& cat = p->catalogue();
    const float u = menu.layout().unit;
    if (v.avis < 0) v.avis = p->avisCompte();
    {
        const Player& nova = world->player();
        int used = 0;
        for (const Pile& pile : p->etat.sac.cases) used += pile.vide() ? 0 : 1;
        std::vector<PauseMenu::Chip> chips;
        chips.push_back({0, Color::white(), std::to_string(std::max(0, nova.health)) + "/" + std::to_string(nova.maxHealth()), "cœurs"});
        chips.push_back({8, kOr, std::to_string(p->etat.vies) + "/" + std::to_string(outremonde::kViesMax), "vies"});
        chips.push_back({3, Color::white(), outremonde::nombre(p->etat.bourse), "éclats dans la bourse", false});  // a number: written the English way in English
        chips.push_back({10, Color{120, 230, 140, 255}, std::to_string(used) + "/" + std::to_string(p->etat.sac.accueil()), "cases prises"});
        menu.chips(chips);
    }
    {
        // Before the grid takes the rest of the tab: there even when the grid has no room.
        const outremonde::Vif& vif = p->vif;
        const std::string desc = vif.plaques() == 0
                                     ? std::string("Forge ta première armure avec 4 vifs, près d'une balise allumée.")
                                 : vif.portee == outremonde::Armure::Aucune  // only the armours of a later version
                                     ? "Plaques : " + std::to_string(vif.entieres) + " / " + std::to_string(vif.plaques())
                                     : std::string(outremonde::armureInfo(vif.portee).nom) + " · plaques " + std::to_string(vif.entieres) + " / " +
                                           std::to_string(vif.plaques()) + " · vifs : " + std::to_string(vif.reserve());
        if (menu.row({"sacarmure", "Armure", desc, "collection", kOr})) v.armure = true;
    }
    const Rect area = menu.take(menu.room());
    if (area.empty()) return false;
    const int n = p->etat.sac.taille();
    v.choisi = std::clamp(v.choisi, 0, n - 1);
    if (v.tenu >= n || (v.tenu >= 0 && p->etat.sac.cases[static_cast<size_t>(v.tenu)].vide())) v.tenu = -1;

    // From the bottom up: the buttons, the notice, the chosen object's lines; the grid takes the rest.
    const float nfs = readable(ui, 20.0f), dfs = readable(ui, 16.5f), bfs = readable(ui, 17.0f);
    const float nameH = lineHeight(ui, FontFace::Bold, nfs) + 4.0f * u, lineH = lineHeight(ui, FontFace::Body, dfs) + 3.0f * u;
    const float btnH = std::max(40.0f * u, lineHeight(ui, FontFace::Bold, bfs) + 14.0f * u), gap = 8.0f * u;
    const float below = gap + nameH + 2.0f * lineH + lineH + gap + btnH;
    const float cg = 6.0f * u;
    int cols = 8;
    float cell = 0.0f;
    for (const int c : {12, 8, 6}) {  // the widest grid whose slots are the largest
        const int rows = (n + c - 1) / c;
        const float s = std::min((area.w - (c - 1) * cg) / c, (area.h - below - rows * cg) / (rows + 1));  // + the bar's row
        if (s > cell) {
            cell = s;
            cols = c;
        }
    }
    cell = std::min(cell, 84.0f * u);
    if (cell < 18.0f * u) return false;  // no room for a bag here (a window far too small): nothing rather than a jumble
    const int rows = (n + cols - 1) / cols;
    const float gridW = cols * cell + (cols - 1) * cg;
    const float gx = area.x, by = area.y, gy = area.y + cell + cg;  // the bar of objects, then the grid
    v.col = std::clamp(v.col, 0, cols - 1);
    v.barre = std::clamp(v.barre, 0, outremonde::kBarre - 1);
    const auto& barre = p->etat.barre;

    bool close = false;
    auto order = [&](Commande k) {
        game.outremondeOrder(k.pack());
        close = close || game.outremondeLeaving();
    };
    auto cellRect = [&](int i) { return Rect{gx + (i % cols) * (cell + cg), gy + (i / cols) * (cell + cg), cell, cell}; };
    auto barreRect = [&](int i) { return Rect{gx + i * (cell + cg), by, cell, cell}; };
    // The bar of objects (docs/OUTREMONDE.md « La barre d'objets »): an object held goes in the slot chosen; with none
    // held, a slot chosen is emptied. Its row comes first: Haut from the grid reaches it.
    int barreVue = -1;  // its slot described under the grid (-1: a slot of the bag is)
    {
        menu.stop("sacbarre", true);
        const bool act = ui.hotspot("sacbarre", {gx, by, outremonde::kBarre * cell + (outremonde::kBarre - 1) * cg, cell});
        if (ui.focused("sacbarre"))
            if (const int step = menu.choiceStep("sacbarre"); step != 0) {
                v.barre = std::clamp(v.barre + step, 0, outremonde::kBarre - 1);
                g.uiSound("ui_move", 0.5f);
            }
        int at = ui.focused("sacbarre") ? v.barre : -1;
        if (ui.usingPointer()) {
            at = -1;
            for (int i = 0; i < outremonde::kBarre; ++i)
                if (ui.mouseOver(barreRect(i))) at = v.barre = i;
        }
        barreVue = at;
        if (act && at >= 0) {
            if (v.tenu >= 0) {
                order(Commande::barre(outremonde::BarreOp::Epingler, at, v.tenu));
                v.tenu = -1;
                g.uiSound("ui_confirm", 0.5f);
            } else if (!barre[static_cast<size_t>(at)].empty()) {
                order(Commande::barre(outremonde::BarreOp::Epingler, at, 255));
                g.uiSound("ui_back", 0.5f);
            }
        }
        for (int i = 0; i < outremonde::kBarre; ++i) {
            const Rect r = barreRect(i);
            const Objet* o = cat.objet(barre[static_cast<size_t>(i)]);
            const int left = o ? p->etat.sac.compte(o->id) : 0;
            const float rad = r.w * 0.14f;
            art.panel(r, rad, i == p->etat.choisie && o ? Color{52, 44, 20, 240} : kCase);
            art.rim(r, rad, i == barreVue ? kCyan : kOr.withAlpha(150), std::max(1.0f, i == barreVue ? r.w * 0.045f : r.w * 0.02f));
            if (o) outremonde::icone(ui, outremonde::kIconSheet, Catalogue::cell(*o, i == barreVue ? ui.time() : 0.0f), r.expanded(-r.w * 0.16f),
                                     left > 0 ? Color::white() : Color{255, 255, 255, 80});
            const float size = r.w * 0.26f / ui.scale();
            ui.label(std::to_string(i + 1), {r.x + r.w * 0.1f, r.y + r.w * 0.17f}, size, ui.theme().textDim, Align::Left, FontFace::Bold, VAlign::Middle);
            if (o) ui.label("×" + std::to_string(std::min(left, 99)), {r.right() - r.w * 0.08f, r.bottom() - r.w * 0.17f}, size,
                            left > 0 ? Color::white() : ui.theme().danger, Align::Right, FontFace::Bold, VAlign::Middle);
        }
        const float lx = gx + outremonde::kBarre * (cell + cg) + gap;
        ligne(ui, "Barre d'objets", {lx, by + cell * 0.5f}, dfs, gx + gridW - lx, kOr, FontFace::Bold);
    }
    int clicked = -1, survol = -1;  // survol: the slot under the mouse, described without being chosen
    for (int r = 0; r < rows; ++r) {
        const std::string id = "sac" + std::to_string(r);
        menu.stop(id, true);
        const int inRow = std::min(cols, n - r * cols);
        const Rect rowRect{gx, gy + r * (cell + cg), inRow * cell + (inRow - 1) * cg, cell};
        const bool act = ui.hotspot(id, rowRect);
        if (ui.focused(id)) {
            if (const int step = menu.choiceStep(id); step != 0) {
                v.col = std::clamp(v.col + step, 0, inRow - 1);
                g.uiSound("ui_move", 0.5f);
            }
            int at = r * cols + std::min(v.col, inRow - 1);
            if (ui.usingPointer()) {
                at = -1;
                for (int c = 0; c < inRow; ++c)
                    if (ui.mouseOver(cellRect(r * cols + c))) at = r * cols + c;
                if (at >= 0) {
                    v.col = at % cols;
                    survol = at;
                }
            } else {
                v.choisi = at;
            }
            if (act && at >= 0) clicked = at;
        }
    }
    if (clicked >= 0) {
        v.choisi = clicked;
        if (v.tenu < 0) {
            if (!p->etat.sac.cases[static_cast<size_t>(clicked)].vide()) {
                v.tenu = clicked;
                g.uiSound("ui_confirm", 0.5f);
            }
        } else {
            if (clicked != v.tenu) order(Commande::deplacer(outremonde::kSac, v.tenu, outremonde::kSac, clicked));
            v.tenu = -1;
            g.uiSound("ui_confirm", 0.5f);
        }
    }
    // ← → from a button to the next, read once: choiceStep answers for any stop that has the focus, the one just given it too.
    constexpr const char* kBoutons[] = {"sacuse", "sacquick", "sacsort"};
    for (int i = 0; i < 3; ++i) {
        if (!ui.focused(kBoutons[i])) continue;
        if (v.tenu >= 0) v.choisi = v.tenu;  // the keys crossed other rows to come here: the buttons act on the object picked up
        if (const int to = std::clamp(i + menu.choiceStep(kBoutons[i]), 0, 2); to != i) {
            ui.setFocus(kBoutons[to]);
            g.uiSound("ui_move", 0.5f);
        }
        break;
    }
    const int montre = survol >= 0 ? survol : v.choisi;
    for (int i = 0; i < n; ++i) {
        const Pile& pile = p->etat.sac.cases[static_cast<size_t>(i)];
        const bool epingle = !pile.vide() && std::find(barre.begin(), barre.end(), pile.id) != barre.end();
        dessinerCase(ui, cat, pile, cellRect(i), i == montre && barreVue < 0, i == v.tenu, epingle, ui.time());
        // A slot « en trop » (a bonus of slots gone): to empty, nothing goes in.
        if (const Rect r = cellRect(i); i >= p->etat.sac.accueil() && i != v.tenu) art.rim(r, r.w * 0.14f, ui.theme().warm, std::max(1.0f, r.w * 0.03f));
    }

    // The slot shown: its name, what it does (two lines at most), then where the object held can go, the last notice or the
    // keys of the quick object.
    float y = gy + rows * cell + (rows - 1) * cg + gap;
    {
        const Pile& pile = p->etat.sac.cases[static_cast<size_t>(montre)];
        const Objet* o = barreVue >= 0 ? cat.objet(barre[static_cast<size_t>(barreVue)]) : pile.vide() ? nullptr : cat.objet(pile.id);
        std::string name = o ? o->name : std::string("Case vide");
        const bool enTrop = barreVue < 0 && montre >= p->etat.sac.accueil();
        const auto dans = o ? std::find(barre.begin(), barre.end(), o->id) : barre.end();
        ligne(ui, name, {area.x, y + nameH * 0.5f}, nfs, area.w, o ? ui.theme().text : ui.theme().textDim, FontFace::Bold);
        y += nameH;
        const std::string desc = o             ? o->description
                                 : v.tenu >= 0 ? std::string()
                             : barreVue >= 0   ? std::string("Prends un objet du sac, puis choisis cette case : il s'y épingle.")
                                               : std::string("Choisis un objet pour le déplacer, l'utiliser ou l'épingler à la barre.");
        const Color dc = ui.theme().textDim;
        if (ui.text().measureWrapped(desc, FontFace::Body, ui.s(dfs), area.w).y <= 2.0f * lineH + 1.0f) ui.labelWrapped(desc, {area.x, y}, area.w, dfs, dc);
        else ligne(ui, desc, {area.x, y + lineH * 0.5f}, dfs, area.w, dc);
        y += 2.0f * lineH;
        const Vec2 at{area.x, y + lineH * 0.5f};
        if (v.tenu >= 0 && barreVue >= 0) {
            ligne(ui, "Valide : l'objet tenu s'épingle dans cette case de la barre.", at, dfs, area.w, kOr);
        } else if (v.tenu >= 0) {
            ligne(ui, "Choisis une case : l'objet s'y pose, s'empile ou change de place avec un autre.", at, dfs, area.w, kOr);
        } else if (p->avisCompte() != v.avis) {
            ligne(ui, p->avis(), at, dfs, area.w, ui.theme().warm);
        } else if (enTrop) {
            ligne(ui, "Case en trop : on peut la vider, rien n'y entre.", at, dfs, area.w, ui.theme().warm);
        } else if (dans != barre.end()) {
            // Its slot: its digit on the keyboard; on a gamepad, Bas + Interagir chooses it, then Haut + Interagir uses it.
            const int n = static_cast<int>(dans - barre.begin()) + 1;
            if (g.app.input().lastDevice() == InputDevice::Gamepad) {
                const float kw = Glyphs::drawKeys(ui, {Action::MoveUp, Action::Interact}, at, lineH) + gap;
                ligne(ui, "pour l'utiliser en jeu, une fois sa case choisie (Bas + Interagir)", {at.x + kw, at.y}, dfs, area.w - kw, ui.theme().textDim);
            } else {
                ligne(ui, std::format("Case {} de la barre : touche {} pour l'utiliser en jeu.", n, n), at, dfs, area.w, ui.theme().textDim);
            }
        }
        y += lineH + gap;
    }

    // The buttons: use it, make it the quick object (Haut + Interagir in the world), sort the bag.
    const Pile chosen = p->etat.sac.cases[static_cast<size_t>(v.choisi)];
    const Objet* o = chosen.vide() ? nullptr : cat.objet(chosen.id);
    const bool usable = o && !o->usage.empty();
    // Pinned: taken off the bar; else pinned in its first free slot (none free: the chosen one).
    const auto pin = o ? std::find(barre.begin(), barre.end(), o->id) : barre.end();
    const bool isQuick = pin != barre.end();
    const auto libre = std::find(barre.begin(), barre.end(), std::string());
    const int cible = libre != barre.end() ? static_cast<int>(libre - barre.begin()) : p->etat.choisie;
    const float bw = (area.w - 2.0f * gap) / 3.0f;
    const Rect b0{area.x, y, bw, btnH}, b1{area.x + bw + gap, y, bw, btnH}, b2{area.x + 2.0f * (bw + gap), y, bw, btnH};
    menu.stop("sacuse", true);
    if (bouton(ui, "sacuse", b0, "Utiliser", usable, bfs)) {
        const int before = p->etat.sac.compte(chosen.id);
        v.tenu = -1;
        order(Commande::utiliser(outremonde::kSac, v.choisi));
        g.uiSound(p->etat.sac.compte(chosen.id) < before ? "ui_confirm" : "ui_back", 0.6f);
    }
    menu.stop("sacquick", true);
    if (bouton(ui, "sacquick", b1, isQuick ? "Retirer de la barre" : "Épingler à la barre", usable || isQuick, bfs)) {
        v.tenu = -1;  // put down, as the two other buttons do: the line under the description shows its keys at once
        order(isQuick ? Commande::barre(outremonde::BarreOp::Epingler, static_cast<int>(pin - barre.begin()), 255)
                      : Commande::barre(outremonde::BarreOp::Epingler, cible, v.choisi));
        v.avis = p->avisCompte();  // the line under the description: its keys, not an older notice
        g.uiSound("ui_confirm", 0.6f);
    }
    menu.stop("sacsort", true);
    if (bouton(ui, "sacsort", b2, "Trier", true, bfs)) {
        v.tenu = -1;
        order(Commande::trier(outremonde::kSac));
        g.uiSound("ui_confirm", 0.6f);
    }
    return close;
}

// --------------------------------------------------------------------------------------- the bestiary, in the pause

namespace {

using outremonde::Fiche;

constexpr Color kOmbre{46, 60, 98, 255};  // under a shadow: black on kCase would not be seen

/// A row of the grid: creatures side by side (the other bosses too, in golden cases), or a guardian's wide band; the
/// first of a region carries its title.
struct Rangee {
    int first = 0, n = 0;
    bool titre = false, gardien = false;  // gardien: the wide band
    float y = 0.0f, h = 0.0f;  // from the top of the content, its title included
};

/// What a shadow tells: a region whose rooms are not in the world yet says so (nothing to look for there today).
const char* pasRencontre(const Fiche& f) {
    if (!f.ouverte) return "Région pas encore ouverte.";
    return f.def->isBoss ? "Pas encore rencontré." : "Pas encore rencontrée.";
}

/// What a card is, when it is more than a creature: the kind of a boss, an elder form (nullptr: nothing to tell).
const char* genreNom(const Fiche& f) {
    switch (f.genre) {
        case Fiche::Genre::Gardien: return "Gardien";
        case Fiche::Genre::Champion: return "Champion";
        case Fiche::Genre::Errant: return "Errant";
        case Fiche::Genre::Cache: return "Boss caché";
        case Fiche::Genre::Creature: break;
    }
    return f.ainee ? "Forme aînée" : nullptr;
}

/// The creature in `box`: its colours, or its shadow on a halo of the region's colour.
void dessinerCreature(GameServices& g, const Fiche& f, const Rect& box, Color teinte) {
    UIContext& ui = g.ui;
    if (box.w < 4.0f || box.h < 4.0f) return;
    if (!f.vue) {
        const float souffle = 0.5f + 0.5f * std::sin(ui.time() * 1.6f);
        ui.r().drawGlow(box.center(), std::min(box.w, box.h) * 0.62f, f.region.color.withAlphaF(0.28f + 0.16f * souffle));
    }
    drawCreature(g, *f.def, box, ui.time(), f.vue ? teinte : Color{0, 0, 0, 255});
}

/// The trophy of a guardian beaten, then « Vaincu », from `x`; `room` pixels for both.
void dessinerVaincu(UIContext& ui, Vec2 at, float lineH, float size, float room) {
    const float is = std::min(lineH, room);
    outremonde::icone(ui, kBestiaireSheet, static_cast<int>(std::max(0.0f, ui.time()) * outremonde::kIconFps) % outremonde::kIconFrames, {at.x, at.y - is * 0.5f, is, is});
    ligne(ui, "Vaincu", {at.x + is + lineH * 0.25f, at.y}, size, room - is - lineH * 0.25f, kOr, FontFace::Bold);
}

/// The card of a creature, in `p`: measured from the bottom up, the drawing takes the rest.
void dessinerFiche(GameServices& g, const Fiche& f, const Rect& p, float u, Color teinte) {
    UIContext& ui = g.ui;
    HudArt art(ui.r(), ui.app().resources());
    const UITheme& th = ui.theme();
    art.panel(p, 10.0f * u, kCase);
    art.rim(p, 10.0f * u, f.def->isBoss ? kOr : kBord, std::max(1.0f, 1.5f * u));
    const Rect in = p.expanded(-12.0f * u);
    const float nfs = readable(ui, 24.0f), dfs = readable(ui, 16.5f);
    const float nameH = lineHeight(ui, FontFace::Bold, nfs) + 4.0f * u, lineH = lineHeight(ui, FontFace::Body, dfs) + 3.0f * u, gap = 6.0f * u;
    if (in.w < 40.0f * u || in.h < lineH) return;
    const char* genre = genreNom(f);
    if (!f.vue) {  // its large shadow, what it is (a boss, an elder form) and one line: nothing else is told
        const bool dit = genre && in.h >= 2.0f * lineH;
        const Rect img{in.x, in.y, in.w, in.h - lineH - (dit ? lineH : 0.0f) - gap};
        if (img.h >= 30.0f * u) {
            art.panel(img, 8.0f * u, kOmbre);
            dessinerCreature(g, f, img.expanded(-6.0f * u), teinte);
        }
        if (dit) ligne(ui, genre, {in.center().x, in.bottom() - lineH * 1.5f}, dfs, in.w, f.def->isBoss ? kOr : th.textDim, FontFace::Body, Align::Center);
        ligne(ui, pasRencontre(f), {in.center().x, in.bottom() - lineH * 0.5f}, dfs, in.w, th.textDim, FontFace::Body, Align::Center);
        return;
    }
    const EnemyDefinition& d = *f.def;
    std::string attaques;
    for (const AttackDef& a : d.attacks) {
        if (!attaques.empty()) attaques += " · ";
        attaques += i18n::tr(a.name);
    }
    attaques = i18n::keep(std::move(attaques));
    const std::string vie = std::format("{:g}", d.hp);
    const float etatH = d.isBoss ? lineH : 0.0f, genreH = genre ? lineH : 0.0f;
    const float vieH = lineH, attTitreH = attaques.empty() ? 0.0f : lineH;
    float descH = d.description.empty() ? 0.0f : ui.text().measureWrapped(d.description, FontFace::Body, ui.s(dfs), in.w).y;
    float attH = attaques.empty() ? 0.0f : ui.text().measureWrapped(attaques, FontFace::Body, ui.s(dfs), in.w).y;
    const float descEntiere = descH, attEntiere = attH;
    bool descLigne = false, attLigne = false;
    auto texte = [&] { return nameH + genreH + etatH + descH + (descH > 0.0f ? gap : 0.0f) + vieH + attTitreH + attH; };
    // The drawing keeps 60 units: the attacks on one line, then the description; else no drawing.
    const float imgMin = 60.0f * u;
    if (in.h - texte() - gap < imgMin && attH > lineH) attH = lineH, attLigne = true;
    if (in.h - texte() - gap < imgMin && descH > lineH) descH = lineH, descLigne = true;
    float imgH = in.h - texte() - gap;
    if (imgH < imgMin) {
        // No drawing at all: the lines shortened for it come back whole where they fit.
        imgH = 0.0f;
        if (descLigne && texte() - descH + descEntiere <= in.h) descH = descEntiere, descLigne = false;
        if (attLigne && texte() - attH + attEntiere <= in.h) attH = attEntiere, attLigne = false;
    }
    float y = in.y;
    if (imgH > 0.0f) {
        dessinerCreature(g, f, {in.x, y, in.w, imgH}, teinte);
        y += imgH + gap;
    }
    // One after the other; a line that would leave the card is not written (a window far too small).
    auto place = [&](float h) { return h > 0.0f && y + h <= in.bottom() + 0.5f; };
    if (place(nameH)) {
        ligne(ui, d.name, {in.x, y + nameH * 0.5f}, nfs, in.w, th.text, FontFace::Bold);
        y += nameH;
    }
    if (place(genreH)) {
        ligne(ui, genre, {in.x, y + lineH * 0.5f}, dfs, in.w, d.isBoss ? kOr : th.textDim);
        y += genreH;
    }
    if (place(etatH)) {
        if (f.vaincu) dessinerVaincu(ui, {in.x, y + lineH * 0.5f}, lineH - 3.0f * u, dfs, in.w);
        else ligne(ui, "Pas encore vaincu.", {in.x, y + lineH * 0.5f}, dfs, in.w, th.warm);
        y += etatH;
    }
    if (place(descH)) {
        if (descLigne) ligne(ui, d.description, {in.x, y + lineH * 0.5f}, dfs, in.w, th.textDim);
        else ui.labelWrapped(d.description, {in.x, y}, in.w, dfs, th.textDim);
        y += descH + gap;
    }
    if (place(vieH)) {
        const float vw = width(ui, vie, FontFace::Bold, dfs);
        ui.label(vie, {in.right(), y + lineH * 0.5f}, dfs, th.text, Align::Right, FontFace::Bold, VAlign::Middle);
        ligne(ui, "Points de vie", {in.x, y + lineH * 0.5f}, dfs, in.w - vw - 8.0f * u, th.textDim);
        y += vieH;
    }
    if (place(attTitreH + attH)) {
        ligne(ui, "Attaques", {in.x, y + lineH * 0.5f}, dfs, in.w, th.textDim);
        y += attTitreH;
        if (attLigne) ligne(ui, attaques, {in.x, y + lineH * 0.5f}, dfs, in.w, th.text);
        else ui.labelWrapped(attaques, {in.x, y}, in.w, dfs, th.text);
    }
}

}  // namespace

void drawOutremondeBestiaire(GameServices& g, PauseMenu& menu, OutremondeBestiaireVue& v) {
    UIContext& ui = g.ui;
    HudArt art(ui.r(), ui.app().resources());
    const UITheme& th = ui.theme();
    const std::vector<Fiche>& fiches = v.fiches;
    const float u = menu.layout().unit;
    v.grille = v.fiche = Rect{};
    v.cases.clear();
    {
        // Met / delivered: what is counted is what this world holds today.
        // The bosses by kind while one line holds them all (measured), else one count for them.
        constexpr int kGenres = 5;
        int vus[kGenres] = {}, tous[kGenres] = {};
        for (const Fiche& f : fiches) {
            ++tous[static_cast<int>(f.genre)];
            vus[static_cast<int>(f.genre)] += f.vue ? 1 : 0;
        }
        auto compte = [&](Fiche::Genre ge) { return std::to_string(vus[static_cast<int>(ge)]) + "/" + std::to_string(tous[static_cast<int>(ge)]); };
        auto plusieurs = [&](Fiche::Genre ge) { return tous[static_cast<int>(ge)] > 1; };
        std::vector<PauseMenu::Chip> chips;
        if (tous[0] > 0) chips.push_back({7, Color::white(), compte(Fiche::Genre::Creature), plusieurs(Fiche::Genre::Creature) ? "créatures" : "créature"});
        const std::vector<PauseMenu::Chip> creatures = chips;
        int genres = 0, bv = 0, bt = 0;
        auto boss = [&](Fiche::Genre ge, const char* un, const char* des) {
            if (tous[static_cast<int>(ge)] == 0) return;
            chips.push_back({8, kOr, compte(ge), plusieurs(ge) ? des : un});
            ++genres;
            bv += vus[static_cast<int>(ge)];
            bt += tous[static_cast<int>(ge)];
        };
        boss(Fiche::Genre::Gardien, "gardien", "gardiens");
        boss(Fiche::Genre::Champion, "champion", "champions");
        boss(Fiche::Genre::Errant, "errant", "errants");
        boss(Fiche::Genre::Cache, "boss caché", "boss cachés");
        if (genres > 1 && menu.chipLines(chips) > 1) {
            chips = creatures;
            chips.push_back({8, kOr, std::to_string(bv) + "/" + std::to_string(bt), "\x1F" "plusieurs|boss"});
        }
        menu.chips(chips);
    }
    Rect area = menu.take(menu.room());
    const int n = static_cast<int>(fiches.size());
    if (area.empty() || n == 0) return;
    const float cfs = readable(ui, 15.0f);
    // The regions, each where it starts in the list.
    struct Zone {
        int first = 0, vues = 0, total = 0;
    };
    std::vector<Zone> zones;
    for (int i = 0; i < n; ++i) {
        const Fiche& f = fiches[static_cast<size_t>(i)];
        if (i == 0 || fiches[static_cast<size_t>(i - 1)].region.id != f.region.id) zones.push_back({i, 0, 0});
        ++zones.back().total;
        zones.back().vues += f.vue ? 1 : 0;
    }
    auto zoneDe = [&](int i) {
        int z = 0;
        for (size_t k = 0; k < zones.size(); ++k)
            if (zones[k].first <= i) z = static_cast<int>(k);
        return z;
    };
    // Their chips above the grid (several regions, and the room for them): a click goes to the region. Their names
    // while one line holds them all, else their counts, else their colours alone — measured, never cut.
    int saut = -1;  // the region asked this frame (a chip clicked, a page)
    const float bandeH = lineHeight(ui, FontFace::Body, cfs) + 8.0f * u, bandeGap = 6.0f * u;
    v.pastilles.clear();
    v.regions = Rect{};
    if (zones.size() > 1 && area.h >= bandeH + bandeGap + 160.0f * u) {
        const Rect bande{area.x, area.y, area.w, bandeH};
        area.y += bandeH + bandeGap;
        area.h -= bandeH + bandeGap;
        const float pip = 8.0f * u;
        float padX = 7.0f * u, entre = 5.0f * u, pg = 5.0f * u;
        std::vector<std::string> textes(zones.size());
        auto largeur = [&] {
            float w = 0.0f;
            for (const std::string& t : textes) w += padX + pip + (t.empty() ? 0.0f : entre + width(ui, t, FontFace::Body, cfs)) + padX + pg;
            return w - pg;
        };
        for (size_t k = 0; k < zones.size(); ++k) textes[k] = i18n::keep(i18n::tr(fiches[static_cast<size_t>(zones[k].first)].region.name));
        if (largeur() > bande.w)
            for (size_t k = 0; k < zones.size(); ++k) textes[k] = i18n::keep(std::to_string(zones[k].vues) + "/" + std::to_string(zones[k].total));
        if (largeur() > bande.w) {  // many regions: the counts in tighter chips, before the colours alone
            padX = 4.0f * u;
            entre = 3.0f * u;
            pg = 3.0f * u;
        }
        if (largeur() > bande.w)
            for (std::string& t : textes) t.clear();
        if (largeur() <= bande.w) {
            v.regions = bande;
            const int ici = zoneDe(std::clamp(v.choisi, 0, n - 1));
            float x = bande.x;
            for (size_t k = 0; k < zones.size(); ++k) {
                const Fiche& tete = fiches[static_cast<size_t>(zones[k].first)];
                const float tw = textes[k].empty() ? 0.0f : width(ui, textes[k], FontFace::Body, cfs);
                const Rect r{x, bande.y, padX + pip + (tw > 0.0f ? entre + tw : 0.0f) + padX, bande.h};
                const bool on = static_cast<int>(k) == ici, sur = ui.usingPointer() && ui.mouseOver(r);
                art.panel(r, r.h * 0.5f, on ? kCase : Color{20, 30, 58, 180});
                art.rim(r, r.h * 0.5f, on ? kCyan : sur ? th.text : kBord, std::max(1.0f, (on ? 1.5f : 1.0f) * u));
                art.panel({r.x + padX, r.center().y - pip * 0.5f, pip, pip}, pip * 0.5f, tete.region.color);
                if (tw > 0.0f) ui.label(textes[k], {r.x + padX + pip + entre, r.center().y}, cfs, on ? th.text : th.textDim, Align::Left, FontFace::Body, VAlign::Middle);
                if (ui.mouseClick("bestreg" + std::to_string(k), r)) saut = static_cast<int>(k);
                v.pastilles.push_back(r);
                x += r.w + pg;
            }
        }
    }

    // The card at the right (40 %), the grid in the rest; 14 units kept for the grid's bar.
    const float cg = 6.0f * u, bar = 14.0f * u;
    const float ficheW = std::floor(area.w * 0.40f);
    const Rect vueG{area.x, area.y, area.w - ficheW - 12.0f * u, area.h};
    const Rect panneau{area.right() - ficheW, area.y, ficheW, area.h};
    const float gw = vueG.w - bar;
    const float tfs = readable(ui, 18.0f), bfs = readable(ui, 19.0f);
    const float titreH = lineHeight(ui, FontFace::Bold, tfs) + 8.0f * u;
    const float nomH = lineHeight(ui, FontFace::Body, cfs) + 6.0f * u;
    const float caseH = 96.0f * u + nomH;
    if (gw < 60.0f * u || area.h < titreH + caseH) return;  // no room for a row: the chips alone, as the bag does
    // Cases of 120 units at least (the widest name of a creature whole in the smallest window), widened to fill the row.
    const int cols = std::max(1, static_cast<int>((gw + cg) / (120.0f * u + cg)));
    const float caseW = (gw - static_cast<float>(cols - 1) * cg) / static_cast<float>(cols);

    // The rows: a region starts one (with its title); a guardian has one of its own.
    std::vector<Rangee> rangees;
    float contenu = 0.0f;
    for (int i = 0; i < n; ++i) {
        const Fiche& f = fiches[static_cast<size_t>(i)];
        const bool region = i == 0 || fiches[static_cast<size_t>(i - 1)].region.id != f.region.id;
        // A guardian has the band, alone; the other bosses start a row of their own cases, golden.
        const bool bande = f.genre == Fiche::Genre::Gardien;
        const bool bossApres = f.def->isBoss && !fiches[static_cast<size_t>(std::max(0, i - 1))].def->isBoss;
        if (region || bande || bossApres || rangees.back().gardien || rangees.back().n >= cols) {
            Rangee r;
            r.first = i;
            r.titre = region;
            r.gardien = bande;
            r.y = contenu;
            r.h = (region ? titreH : 0.0f) + caseH;
            contenu += r.h + cg;
            rangees.push_back(r);
        }
        ++rangees.back().n;
    }
    contenu -= cg;
    auto rangeeDe = [&](int i) {
        for (size_t r = 0; r < rangees.size(); ++r)
            if (i >= rangees[r].first && i < rangees[r].first + rangees[r].n) return static_cast<int>(r);
        return 0;
    };

    if (v.depuis < 0.0f) {
        // The first drawing: the first new creature, else the first known, else the first shadow; its row in view.
        v.depuis = ui.time();
        int neuve = -1, connue = -1;
        for (int i = n - 1; i >= 0; --i) {
            const Fiche& f = fiches[static_cast<size_t>(i)];
            if (f.vue) connue = i;
            if (f.vue && v.neuves.contains(f.def->id)) neuve = i;
        }
        v.choisi = neuve >= 0 ? neuve : connue >= 0 ? connue : 0;
        const Rangee& r = rangees[static_cast<size_t>(rangeeDe(v.choisi))];
        v.col = v.choisi - r.first;
        ui.setScroll("best", std::max(0.0f, r.y + r.h - vueG.h));
        if (neuve >= 0) g.uiSound("story_glow", 0.6f);
    }
    v.choisi = std::clamp(v.choisi, 0, n - 1);
    // From region to region: Page préc. / Page suiv., the pad's triggers (PauseMenu::pageStep), a chip clicked. The
    // focus goes to the region's first case, its title at the top of the grid.
    if (const int pas = menu.pageStep(); pas != 0 && saut < 0) {
        const int vers = zoneDe(v.choisi) + pas;
        if (vers >= 0 && vers < static_cast<int>(zones.size())) saut = vers;
    }
    if (saut >= 0) {
        v.choisi = zones[static_cast<size_t>(saut)].first;
        v.col = 0;
        v.arrive = false;
        const int ri = rangeeDe(v.choisi);
        ui.setFocus("best" + std::to_string(ri));
        ui.setScroll("best", std::clamp(rangees[static_cast<size_t>(ri)].y, 0.0f, std::max(0.0f, contenu - vueG.h)));
        g.uiSound("ui_move", 0.5f);
    }
    // From shadow to colours, under the player's eyes (0.6 s); the names are written at once.
    const float k = std::clamp((ui.time() - v.depuis) / 0.6f, 0.0f, 1.0f);
    auto teinte = [&](const Fiche& f) { return v.neuves.contains(f.def->id) ? Color::lerp(Color{0, 0, 0, 255}, Color::white(), k) : Color::white(); };

    v.grille = vueG;
    v.fiche = panneau;
    ui.beginScroll("best", vueG, contenu);
    const float top = vueG.y - ui.scrollOffset();
    auto caseRect = [&](const Rangee& r, int c) {
        const float y = top + r.y + (r.titre ? titreH : 0.0f);
        return r.gardien ? Rect{vueG.x, y, gw, caseH} : Rect{vueG.x + static_cast<float>(c) * (caseW + cg), y, caseW, caseH};
    };
    for (size_t ri = 0; ri < rangees.size(); ++ri) {
        const Rangee& r = rangees[ri];
        const std::string id = "best" + std::to_string(ri);
        // Every row is a stop, in view or not: the scroll follows the focus (its title with it).
        menu.stop(id, true);
        const Rect rowRect{vueG.x, top + r.y, gw, r.h};
        ui.hotspot(id, rowRect);  // pointing shows the card: nothing to press
        if (ui.focused(id) && !ui.usingPointer()) {
            // The first time the keys reach the grid (a tab changed from a row, ↓ from the tabs): the row of the creature
            // described, not the first one — the new creature stays under the player's eyes.
            if (const int but = rangeeDe(v.choisi); std::exchange(v.arrive, false) && but != static_cast<int>(ri)) {
                ui.setFocus("best" + std::to_string(but));
                continue;
            }
            const int avant = std::min(v.col, r.n - 1);
            if (const int nc = std::clamp(avant + menu.choiceStep(id), 0, r.n - 1); nc != avant) {
                v.col = nc;
                g.uiSound("ui_move", 0.5f);
            }
            v.choisi = r.first + std::min(v.col, r.n - 1);
        }
        if (ui.usingPointer())  // the last card stays when the mouse leaves the grid
            for (int c = 0; c < r.n; ++c)
                if (ui.mouseOver(caseRect(r, c))) {
                    v.choisi = r.first + c;
                    v.col = c;
                }
    }
    // The mouse on a card: the keys go on from its row. The mouse gone to a tab or an action (the focus with it): the
    // keys, back to the grid, land again on the row of the creature described.
    if (ui.usingPointer()) v.arrive = !ui.focused("best" + std::to_string(rangeeDe(v.choisi)));
    for (const Rangee& r : rangees) {
        const Rect rowRect{vueG.x, top + r.y, gw, r.h};
        if (!rowRect.intersects(vueG)) continue;  // out of view: nothing drawn, its sheet not loaded
        const Fiche& tete = fiches[static_cast<size_t>(r.first)];
        if (r.titre) {
            // The region: its count first (the guardian with it), its name in the rest.
            int vues = 0, total = 0;
            for (const Fiche& f : fiches)
                if (f.region.id == tete.region.id) {
                    ++total;
                    vues += f.vue ? 1 : 0;
                }
            // A region whose rooms are not in the world yet: said in place of its count — nothing to look for there today.
            const std::string compte = tete.ouverte ? std::to_string(vues) + "/" + std::to_string(total) : i18n::keep(i18n::tr("Pas encore ouverte"));
            const float cw = width(ui, compte, FontFace::Bold, tfs);
            const float my = rowRect.y + titreH * 0.5f;
            ui.label(compte, {vueG.x + gw, my}, tfs, th.textDim, Align::Right, FontFace::Bold, VAlign::Middle);
            ligne(ui, tete.region.name, {vueG.x, my}, tfs, gw - cw - 10.0f * u, tete.region.color, FontFace::Bold);
        }
        for (int c = 0; c < r.n; ++c) {
            const int i = r.first + c;
            const Fiche& f = fiches[static_cast<size_t>(i)];
            const Rect cr = caseRect(r, c);
            v.cases.push_back(cr);
            const bool on = i == v.choisi;
            const float rad = 8.0f * u;
            art.panel(cr, rad, f.vue ? kCase : kOmbre);
            const bool dore = f.def->isBoss;  // the band, a champion's case
            art.rim(cr, rad, on ? kCyan : dore ? kOr : kBord, std::max(1.0f, (on ? 2.5f : dore ? 2.0f : 1.0f) * u));
            if (!r.gardien) {
                dessinerCreature(g, f, Rect{cr.x, cr.y, cr.w, 96.0f * u}.expanded(-6.0f * u), teinte(f));
                // The band of the name is kept, even empty: a shadow tells no name.
                if (f.vue) ligne(ui, f.def->name, {cr.center().x, cr.bottom() - nomH * 0.5f - 2.0f * u}, cfs, cr.w - 8.0f * u, th.text, FontFace::Body, Align::Center);
                if (f.ainee) {  // an elder form: said on its case, in a corner of the drawing (a shadow's too)
                    const float room = cr.w - 16.0f * u, afs = ui.fitFont("Aînée", FontFace::Bold, readable(ui, 13.0f), room, 0.8f);
                    const float aw = std::min(room, width(ui, i18n::keep(i18n::tr("Aînée")), FontFace::Bold, afs)), ah = lineHeight(ui, FontFace::Bold, afs) + 2.0f * u;
                    const Rect pr{cr.x + 4.0f * u, cr.y + 4.0f * u, aw + 8.0f * u, ah};
                    art.panel(pr, ah * 0.5f, Color{10, 16, 34, 220});
                    ligne(ui, "Aînée", {pr.x + 4.0f * u, pr.center().y}, afs, aw, f.region.color, FontFace::Bold);
                }
                continue;
            }
            // The guardian's band: its drawing on 40 %, then « Gardien », its name once met, where the fight stands.
            const float iw = cr.w * 0.40f;
            dessinerCreature(g, f, Rect{cr.x, cr.y, iw, cr.h}.expanded(-6.0f * u), teinte(f));
            const float tx = cr.x + iw + 8.0f * u, tw = cr.right() - 10.0f * u - tx;
            const float l1 = lineHeight(ui, FontFace::Body, cfs) + 2.0f * u, l2 = lineHeight(ui, FontFace::Bold, bfs) + 2.0f * u;
            float y = cr.center().y - (l1 + (f.vue ? l2 : 0.0f) + l1) * 0.5f;
            ligne(ui, "Gardien", {tx, y + l1 * 0.5f}, cfs, tw, kOr);
            y += l1;
            if (f.vue) {
                ligne(ui, f.def->name, {tx, y + l2 * 0.5f}, bfs, tw, th.text, FontFace::Bold);
                y += l2;
            }
            if (!f.vue) ligne(ui, pasRencontre(f), {tx, y + l1 * 0.5f}, cfs, tw, th.textDim);
            else if (f.vaincu) dessinerVaincu(ui, {tx, y + l1 * 0.5f}, l1 - 2.0f * u, cfs, tw);
            else ligne(ui, "Pas encore vaincu.", {tx, y + l1 * 0.5f}, cfs, tw, th.warm);
        }
    }
    ui.endScroll();
    const Fiche& f = fiches[static_cast<size_t>(v.choisi)];
    dessinerFiche(g, f, panneau, u, teinte(f));
}

// ------------------------------------------------------------------------------------------------------------ a shop

namespace {

class BoutiqueScene : public Scene {
public:
    BoutiqueScene(GameServices& g, GameScene& game, int boutique) : g_(g), game_(game), boutique_(boutique) {}
    void onEnter() override {
        g_.ui.setFocus("omshop/a0");
        if (Partie* p = game_.outremondePartie()) avis_ = p->avisCompte();
    }
    void update(float dt) override { t_ += dt; }
    bool isOverlay() const override { return true; }

    void render(float /*alpha*/) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        HudArt art(ui.r(), ui.app().resources());
        Partie* p = game_.outremondePartie();
        const outremonde::Boutique* shop =
            p && boutique_ >= 0 && boutique_ < static_cast<int>(p->catalogue().boutiques().size()) ? &p->catalogue().boutiques()[static_cast<size_t>(boutique_)] : nullptr;
        if (!shop || game_.outremondeLeaving()) {
            close();
            ui.end();
            return;
        }
        const Catalogue& cat = p->catalogue();
        // What is sold: the wares whose effect works in this version (the others are not shown at all).
        struct Ware {
            int index;
            const Objet* o;
        };
        std::vector<Ware> wares;
        for (int i = 0; i < static_cast<int>(shop->articles.size()); ++i)
            if (const Objet* o = cat.objet(shop->articles[static_cast<size_t>(i)]); o && o->pret && o->prix > 0 && !(game_.outremondeEssai() && o->id == "friandise"))
                wares.push_back({i, o});  // (the trial has no companion to feed)
        const int n = static_cast<int>(wares.size());

        const float k = std::min(1.0f, t_ / 0.2f);
        art.flat({0, 0, ui.screenW(), ui.screenH()}, 0.0f, Color{3, 5, 12, 255}.withAlphaF(0.72f * k));
        const float pad = ui.s(32);
        const float tfs = 30.0f, dfs = 17.0f, nfs = 21.0f, bfs = 19.0f;
        const float titleH = lineHeight(ui, FontFace::Title, tfs) + ui.s(6), descH = lineHeight(ui, FontFace::Body, dfs) + ui.s(10);
        const float noticeH = lineHeight(ui, FontFace::Body, dfs) + ui.s(12), btnH = ui.s(48);
        const float fixed = pad + titleH + descH + ui.s(14) + ui.s(10) + noticeH + btnH + pad;
        const float rowGap = ui.s(6);
        const float rowFull = lineHeight(ui, FontFace::Bold, nfs) + lineHeight(ui, FontFace::Body, dfs) + ui.s(10);
        // One column while every ware keeps a row of its full height; else two, in a wider panel; and when two are not
        // enough, rows of one line (the name alone). (tests/test_outremonde_ecrans.cpp fills the shop to reach each.)
        const float room = ui.screenH() - ui.s(20) - fixed;
        const auto fits = [&](int c, float h) { return static_cast<float>((n + c - 1) / c) * (h + rowGap) <= room; };
        const int cols = fits(1, rowFull) ? 1 : 2;
        const bool compact = cols == 2 && !fits(2, rowFull);
        const float rowMin = compact ? lineHeight(ui, FontFace::Bold, nfs) + ui.s(10) : rowFull;
        const float W = std::min(ui.s(cols == 1 ? 900 : 1180), ui.screenW() - ui.s(40));
        const int rows = std::max(1, (n + cols - 1) / cols);
        const float colGap = ui.s(10);
        const float rowH = std::clamp(room / static_cast<float>(rows) - rowGap, rowMin, std::max(rowMin, ui.s(68)));
        const float H = std::min(fixed + rows * (rowH + rowGap), ui.screenH() - ui.s(10));
        const Rect panel{(ui.screenW() - W) * 0.5f, (ui.screenH() - H) * 0.5f + (1.0f - applyEase(Ease::OutCubic, k)) * ui.s(24), W, H};
        ui.panel(panel, true, 18);
        ui.pushId("omshop");
        const float x0 = panel.x + pad, x1 = panel.right() - pad;
        float y = panel.y + pad;

        // The title; the purse at its right (its room kept first).
        const std::string purse = outremonde::nombre(p->etat.bourse);
        const float is = ui.s(30);
        const float purseW = is + ui.s(6) + width(ui, purse, FontFace::Bold, 24);
        outremonde::icone(ui, outremonde::kHudSheet, outremonde::hudCell(outremonde::IconBourse, t_), {x1 - purseW, y + (titleH - is) * 0.5f, is, is});
        ui.label(purse, {x1, y + titleH * 0.5f}, 24, kCyan, Align::Right, FontFace::Bold, VAlign::Middle);
        ligne(ui, shop->name, {x0, y + titleH * 0.5f}, tfs, x1 - x0 - purseW - ui.s(24), kOr, FontFace::Title);
        y += titleH;
        ligne(ui, shop->description, {x0, y + descH * 0.5f}, dfs, x1 - x0, ui.theme().textDim);
        y += descH;
        ui.separator({x0, y}, x1 - x0);
        y += ui.s(14);

        // The wares: icon, name and effect, how many are carried, the price.
        const float priceW = ui.s(26) + ui.s(4) + width(ui, "8 888", FontFace::Bold, nfs);
        const float ownW = width(ui, "×88", FontFace::Bold, nfs);
        for (int i = 0; i < n; ++i) {
            const Ware& w = wares[static_cast<size_t>(i)];
            const std::string id = "a" + std::to_string(i);
            const float colW = (x1 - x0 - (cols - 1) * colGap) / static_cast<float>(cols);
            const Rect r{x0 + static_cast<float>(i / rows) * (colW + colGap), y + static_cast<float>(i % rows) * (rowH + rowGap), colW, rowH};
            const bool pressed = ui.hotspot(id, r) && t_ > 0.15f;
            const bool on = ui.focused(id);
            const bool afford = p->etat.bourse >= w.o->prix;
            art.panel(r, ui.s(10), on ? Color{30, 56, 96, 255} : Color{16, 24, 50, 230});
            art.rim(r, ui.s(10), on ? kCyan : kBord, std::max(1.0f, ui.s(on ? 2.0f : 1.0f)));
            const float ic = rowH - ui.s(12);
            outremonde::icone(ui, outremonde::kIconSheet, Catalogue::cell(*w.o, on ? t_ : 0.0f), {r.x + ui.s(8), r.y + (rowH - ic) * 0.5f, ic, ic});
            // The right side first: the price, then « ×n » carried.
            float right = r.right() - ui.s(14);
            const std::string price = outremonde::nombre(w.o->prix);
            ui.label(price, {right, r.center().y}, nfs, afford ? kCyan : ui.theme().danger, Align::Right, FontFace::Bold, VAlign::Middle);
            outremonde::icone(ui, outremonde::kHudSheet, outremonde::hudCell(outremonde::IconBourse, 0.0f),
                              {right - priceW, r.center().y - ui.s(13), ui.s(26), ui.s(26)});
            right -= priceW + ui.s(18);
            if (const int have = p->etat.sac.compte(w.o->id); have > 0)
                ui.label("×" + std::to_string(std::min(have, 99)), {right, r.center().y}, nfs, ui.theme().textDim, Align::Right, FontFace::Bold, VAlign::Middle);
            right -= ownW + ui.s(18);
            const float tx = r.x + ui.s(8) + ic + ui.s(14);
            const float nh = lineHeight(ui, FontFace::Bold, nfs), dh = lineHeight(ui, FontFace::Body, dfs);
            if (compact) {
                ligne(ui, w.o->name, {tx, r.center().y}, nfs, right - tx, ui.theme().text, FontFace::Bold);
            } else {
                const float top = r.y + (rowH - nh - dh) * 0.5f;
                ligne(ui, w.o->name, {tx, top + nh * 0.5f}, nfs, right - tx, ui.theme().text, FontFace::Bold);
                ligne(ui, w.o->description, {tx, top + nh + dh * 0.5f}, dfs, right - tx, ui.theme().textDim);
            }
            if (pressed) {
                const int before = p->etat.bourse;
                game_.outremondeOrder(Commande::acheter(boutique_, w.index).pack());
                bought_ = p->etat.bourse < before;
                g_.uiSound(bought_ ? "ui_confirm" : "ui_back", 0.6f);
            }
        }
        y += static_cast<float>(n > 0 ? rows : 0) * (rowH + rowGap);
        if (n == 0) ligne(ui, "Rien à vendre pour l'instant.", {x0, y + noticeH * 0.5f}, dfs, x1 - x0, ui.theme().textDim);
        y += ui.s(10);
        // The last answer of the shop (a purchase, a refusal), then « Fermer ».
        // … or, before any, where what this keeper used to sell is sold now (a shop she never opened).
        if (p->avisCompte() != avis_) ligne(ui, p->avis(), {x0, y + noticeH * 0.5f}, dfs, x1 - x0, bought_ ? ui.theme().success : ui.theme().warm);
        else if (const std::string ailleurs = game_.outremondeEssai() ? std::string() : p->renvoi(boutique_); !ailleurs.empty())  // no other keeper in the trial
            ligne(ui, ailleurs, {x0, y + noticeH * 0.5f}, dfs, x1 - x0, kOr);
        y += noticeH;
        const float bw = std::min(x1 - x0, ui.s(260));
        const bool shut = bouton(ui, "close", {x1 - bw, y, bw, btnH}, "Fermer", true, bfs) && t_ > 0.15f;
        // Étape 4: what the Brocante buys (ui/screens/OutremondeBase.cpp), when the bag holds some of it.
        const float sw = std::min(bw, x1 - bw - ui.s(10) - x0);
        const bool sell = outremondeVenteOuverte(game_, boutique_) && sw > ui.s(80) && bouton(ui, "sell", {x1 - bw - ui.s(10) - sw, y, sw, btnH}, "Vendre", true, bfs) && t_ > 0.15f;
        ui.popId();
        if (sell && !g_.app.stackChangePending()) {
            g_.uiSound("ui_confirm", 0.6f);
            g_.app.pushScene(makeOutremondeVente(g_, game_));
        }
        if (shut || (t_ > 0.15f && ui.backPressed())) {
            g_.uiSound("ui_back", 0.6f);
            close();
        }
        ui.end();
    }

private:
    void close() {
        if (closed_) return;
        closed_ = true;
        g_.app.popScene();
    }

    GameServices& g_;
    GameScene& game_;
    int boutique_;
    float t_ = 0.0f;
    int avis_ = 0;
    bool bought_ = false;
    bool closed_ = false;
};

}  // namespace

std::unique_ptr<Scene> makeOutremondeBoutique(GameServices& g, GameScene& game, int boutique) {
    return std::make_unique<BoutiqueScene>(g, game, boutique);
}

}  // namespace cosmic
