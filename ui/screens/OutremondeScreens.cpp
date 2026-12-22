#include "ui/screens/OutremondeScreens.h"

#include <algorithm>
#include <string>
#include <vector>

#include "engine/core/Easing.h"
#include "engine/core/I18n.h"
#include "game/GameServices.h"
#include "game/gameplay/GameWorld.h"
#include "game/outremonde/Commande.h"
#include "ui/screens/OutremondeHud.h"
#include "game/outremonde/Partie.h"
#include "ui/screens/GameScene.h"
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

constexpr Color kOr{242, 195, 107, 255};
constexpr Color kCyan{57, 240, 216, 255};
constexpr Color kCase{14, 22, 46, 235};
constexpr Color kBord{58, 74, 114, 255};

float readable(UIContext& ui, float ref) { return std::max(ref, 11.5f / ui.scale()); }
float width(UIContext& ui, const std::string& t, FontFace face, float size) { return ui.text().measure(t, face, ui.s(size)).x; }
float lineHeight(UIContext& ui, FontFace face, float size) {
    i18n::Verbatim sample;  // not a text of the game
    return ui.text().measure("Éj", face, ui.s(size)).y;
}

/// One line, fitted then shortened to `room` pixels, its middle at `pos.y`.
void ligne(UIContext& ui, const std::string& t, Vec2 pos, float size, float room, Color c, FontFace face = FontFace::Body, Align a = Align::Left) {
    if (room <= 4.0f || t.empty()) return;
    const float fs = ui.fitFont(t, face, size, room, 0.8f);
    ui.label(ui.elide(t, face, fs, room), pos, fs, c, a, face, VAlign::Middle);
}

/// A button drawn here (its label fitted to it); true when pressed while enabled.
bool bouton(UIContext& ui, const std::string& id, const Rect& r, const std::string& text, bool enabled, float size) {
    const bool pressed = ui.hotspot(id, r) && enabled;
    const bool on = ui.focused(id);
    const float rad = std::min(r.h * 0.25f, ui.s(8));
    ui.r().fillRoundedRect(r, rad, !enabled ? Color{14, 20, 40, 200} : on ? Color{30, 70, 104, 255} : Color{18, 28, 56, 255});
    ui.r().drawRoundedRect(r, rad, on ? (enabled ? kCyan : ui.theme().textDim) : kBord, std::max(1.0f, ui.s(1.5f)));
    ligne(ui, text, r.center(), size, r.w - ui.s(20), !enabled ? ui.theme().textDim.withAlpha(150) : on ? Color::white() : ui.theme().text, FontFace::Bold,
          Align::Center);
    return pressed;
}

/// A slot of a container: its frame, the object's icon, how many.
void dessinerCase(UIContext& ui, const Catalogue& cat, const Pile& pile, const Rect& r, bool choisi, bool tenu, bool rapide, float time) {
    const float rad = r.w * 0.14f;
    ui.r().fillRoundedRect(r, rad, tenu ? Color{52, 44, 20, 240} : kCase);
    ui.r().drawRoundedRect(r, rad, tenu ? kOr : choisi ? kCyan : kBord, std::max(1.0f, (tenu || choisi) ? r.w * 0.045f : r.w * 0.02f));
    const Objet* o = pile.vide() ? nullptr : cat.objet(pile.id);
    if (!o) return;
    const float pad = r.w * 0.12f;
    outremonde::icone(ui, outremonde::kIconSheet, Catalogue::cell(*o, choisi ? time : 0.0f), r.expanded(-pad));
    if (rapide) {
        const float d = r.w * 0.16f;  // the quick object: a gold corner
        ui.r().fillRoundedRect({r.x + r.w * 0.07f, r.y + r.w * 0.07f, d, d}, d * 0.5f, kOr);
    }
    if (pile.n > 1) {
        const std::string n = std::to_string(pile.n);
        const float size = r.w * 0.3f / ui.scale();
        const float w = width(ui, n, FontFace::Bold, size), h = lineHeight(ui, FontFace::Bold, size);
        const Rect tag{r.right() - w - r.w * 0.14f, r.bottom() - h - r.w * 0.04f, w + r.w * 0.1f, h};
        ui.r().fillRoundedRect(tag, h * 0.3f, Color{6, 10, 22, 220});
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
        const float s = std::min((area.w - (c - 1) * cg) / c, (area.h - below - (rows - 1) * cg) / rows);
        if (s > cell) {
            cell = s;
            cols = c;
        }
    }
    cell = std::min(cell, 84.0f * u);
    if (cell < 18.0f * u) return false;  // no room for a bag here (a window far too small): nothing rather than a jumble
    const int rows = (n + cols - 1) / cols;
    const float gridW = cols * cell + (cols - 1) * cg;
    const float gx = area.x, gy = area.y;
    v.col = std::clamp(v.col, 0, cols - 1);

    bool close = false;
    auto order = [&](Commande k) {
        game.outremondeOrder(k.pack());
        close = close || game.outremondeLeaving();
    };
    auto cellRect = [&](int i) { return Rect{gx + (i % cols) * (cell + cg), gy + (i / cols) * (cell + cg), cell, cell}; };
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
        dessinerCase(ui, cat, pile, cellRect(i), i == montre, i == v.tenu, !pile.vide() && pile.id == p->etat.rapide, ui.time());
        // A slot « en trop » (a bonus of slots gone): to empty, nothing goes in.
        if (const Rect r = cellRect(i); i >= p->etat.sac.accueil() && i != v.tenu) ui.r().drawRoundedRect(r, r.w * 0.14f, ui.theme().warm, std::max(1.0f, r.w * 0.03f));
    }
    (void)gridW;

    // The slot shown: its name, what it does (two lines at most), then where the object held can go, the last notice or the
    // keys of the quick object.
    float y = gy + rows * cell + (rows - 1) * cg + gap;
    {
        const Pile& pile = p->etat.sac.cases[static_cast<size_t>(montre)];
        const Objet* o = pile.vide() ? nullptr : cat.objet(pile.id);
        std::string name = o ? o->name : std::string("Case vide");
        const bool enTrop = montre >= p->etat.sac.accueil();
        ligne(ui, name, {area.x, y + nameH * 0.5f}, nfs, area.w, o ? ui.theme().text : ui.theme().textDim, FontFace::Bold);
        y += nameH;
        const std::string desc = o             ? o->description
                                 : v.tenu >= 0 ? std::string()
                                               : std::string("Choisis un objet pour le déplacer, l'utiliser ou en faire ton objet rapide.");
        const Color dc = ui.theme().textDim;
        if (ui.text().measureWrapped(desc, FontFace::Body, ui.s(dfs), area.w).y <= 2.0f * lineH + 1.0f) ui.labelWrapped(desc, {area.x, y}, area.w, dfs, dc);
        else ligne(ui, desc, {area.x, y + lineH * 0.5f}, dfs, area.w, dc);
        y += 2.0f * lineH;
        const Vec2 at{area.x, y + lineH * 0.5f};
        if (v.tenu >= 0) {
            ligne(ui, "Choisis une case : l'objet s'y pose, s'empile ou change de place avec un autre.", at, dfs, area.w, kOr);
        } else if (p->avisCompte() != v.avis) {
            ligne(ui, p->avis(), at, dfs, area.w, ui.theme().warm);
        } else if (enTrop) {
            ligne(ui, "Case en trop : on peut la vider, rien n'y entre.", at, dfs, area.w, ui.theme().warm);
        } else if (o && o->id == p->etat.rapide) {
            const float kw = Glyphs::drawKeys(ui, {Action::MoveUp, Action::Interact}, at, lineH) + gap;
            ligne(ui, "pour l'utiliser en jeu", {at.x + kw, at.y}, dfs, area.w - kw, ui.theme().textDim);
        }
        y += lineH + gap;
    }

    // The buttons: use it, make it the quick object (Haut + Interagir in the world), sort the bag.
    const Pile chosen = p->etat.sac.cases[static_cast<size_t>(v.choisi)];
    const Objet* o = chosen.vide() ? nullptr : cat.objet(chosen.id);
    const bool usable = o && !o->usage.empty();
    // An empty slot offers to remove a quick object used up: no slot holds it any more.
    const bool isQuick = !p->etat.rapide.empty() && (o ? o->id == p->etat.rapide : p->etat.sac.compte(p->etat.rapide) == 0);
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
    if (bouton(ui, "sacquick", b1, isQuick ? "Retirer l'objet rapide" : "Objet rapide", usable || isQuick, bfs)) {
        v.tenu = -1;  // put down, as the two other buttons do: the line under the description shows its keys at once
        order(Commande::rapide(isQuick ? 255 : v.choisi));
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
            if (const Objet* o = cat.objet(shop->articles[static_cast<size_t>(i)]); o && o->pret && o->prix > 0) wares.push_back({i, o});
        const int n = static_cast<int>(wares.size());

        const float k = std::min(1.0f, t_ / 0.2f);
        ui.r().fillRect({0, 0, ui.screenW(), ui.screenH()}, Color{3, 5, 12, 255}.withAlphaF(0.72f * k));
        const float pad = ui.s(32);
        const float W = std::min(ui.s(900), ui.screenW() - ui.s(40));
        const float tfs = 30.0f, dfs = 17.0f, nfs = 21.0f, bfs = 19.0f;
        const float titleH = lineHeight(ui, FontFace::Title, tfs) + ui.s(6), descH = lineHeight(ui, FontFace::Body, dfs) + ui.s(10);
        const float noticeH = lineHeight(ui, FontFace::Body, dfs) + ui.s(12), btnH = ui.s(48);
        const float fixed = pad + titleH + descH + ui.s(14) + ui.s(10) + noticeH + btnH + pad;
        const float rowGap = ui.s(6);
        const float rowMin = lineHeight(ui, FontFace::Bold, nfs) + lineHeight(ui, FontFace::Body, dfs) + ui.s(10);
        // One column while every ware keeps a row of its full height; else two, then three (a shop with many wares).
        const float room = ui.screenH() - ui.s(20) - fixed;
        int cols = 1;
        while (cols < 3 && static_cast<float>((n + cols - 1) / cols) * (rowMin + rowGap) > room) ++cols;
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
            ui.r().fillRoundedRect(r, ui.s(10), on ? Color{30, 56, 96, 255} : Color{16, 24, 50, 230});
            ui.r().drawRoundedRect(r, ui.s(10), on ? kCyan : kBord, std::max(1.0f, ui.s(on ? 2.0f : 1.0f)));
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
            const float top = r.y + (rowH - nh - dh) * 0.5f;
            ligne(ui, w.o->name, {tx, top + nh * 0.5f}, nfs, right - tx, ui.theme().text, FontFace::Bold);
            ligne(ui, w.o->description, {tx, top + nh + dh * 0.5f}, dfs, right - tx, ui.theme().textDim);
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
        if (p->avisCompte() != avis_) ligne(ui, p->avis(), {x0, y + noticeH * 0.5f}, dfs, x1 - x0, bought_ ? ui.theme().success : ui.theme().warm);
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
