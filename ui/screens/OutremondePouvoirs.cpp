#include "ui/screens/OutremondePouvoirs.h"

#include <algorithm>
#include <string>
#include <vector>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "game/GameServices.h"
#include "game/gameplay/GameWorld.h"
#include "game/outremonde/Commande.h"
#include "game/outremonde/Partie.h"
#include "game/powers/PowerStats.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/OutremondeHud.h"
#include "ui/screens/OutremondeOutils.h"
#include "ui/screens/PauseMenu.h"
#include "ui/widgets/Glyphs.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {
using outremonde::Commande;
using outremonde::Partie;
using namespace outremonde::outils;

/// A cell of the grid: a power found (its rank in Partie::trouves) or a tablet still asleep (-1).
struct Case {
    int rang = -1;
    const PowerDefinition* def = nullptr;
};

bool contient(const std::vector<std::string>& l, const std::string& id) { return std::find(l.begin(), l.end(), id) != l.end(); }
}  // namespace

void drawOutremondePouvoirs(GameServices& g, GameScene& game, PauseMenu& menu, OutremondePouvoirsVue& v) {
    UIContext& ui = g.ui;
    HudArt art(ui.r(), ui.app().resources());
    Partie* p = game.outremondePartie();
    GameWorld* world = game.world();
    if (!p || !world) return;
    const float u = menu.layout().unit;
    if (v.avis < 0) v.avis = p->avisCompte();

    // The cells: the powers found, in the order found, then the tablets of this world not found yet. Nothing moves when
    // the player chooses.
    std::vector<Case> cases;
    for (size_t i = 0; i < p->trouves.size(); ++i)
        if (const PowerDefinition* def = g.content.power(p->trouves[i])) cases.push_back({static_cast<int>(i), def});
    const int found = static_cast<int>(cases.size());
    for (const std::string& id : p->tablettes)
        if (const PowerDefinition* def = contient(p->trouves, id) ? nullptr : g.content.power(id)) cases.push_back({-1, def});
    const int n = static_cast<int>(cases.size());
    {
        int carried = 0;
        for (int i = 0; i < found; ++i) carried += contient(p->equipes, cases[static_cast<size_t>(i)].def->id) ? 1 : 0;
        const int slots = world->player().powerSlots();  // 0: no limit
        std::vector<PauseMenu::Chip> chips;
        chips.push_back({8, kOr, slots > 0 ? std::to_string(carried) + "/" + std::to_string(slots) : std::to_string(carried), "pouvoirs équipés"});
        chips.push_back({10, Color{120, 230, 140, 255}, std::to_string(found) + "/" + std::to_string(n), "pouvoirs trouvés"});
        menu.chips(chips);
    }
    if (n == 0) return;
    const Rect area = menu.take(menu.room());
    if (area.empty()) return;
    const int before = std::clamp(v.choisi, 0, n - 1);
    v.choisi = before;

    // From the bottom up: the action or the answer, the numbers, the description (three lines at most), the name and its
    // key; the grid takes the rest.
    const float nfs = readable(ui, 20.0f), dfs = readable(ui, 16.5f);
    const float keyH0 = lineHeight(ui, FontFace::Bold, nfs);
    const float nameH = std::max(keyH0 + 4.0f * u, 1.4f * keyH0), lineH = lineHeight(ui, FontFace::Body, dfs) + 3.0f * u;
    const float gap = 8.0f * u, cg = 6.0f * u;
    const float below = gap + nameH + 3.0f * lineH + lineH + lineH;
    const int cols = kOutremondePouvoirsCols;
    const int rows = (n + cols - 1) / cols;
    const float cell = std::min({84.0f * u, (area.w - (cols - 1) * cg) / cols, (area.h - below - (rows - 1) * cg) / rows});
    if (cell < 18.0f * u) return;  // no room here (a window far too small): nothing rather than a jumble
    const float gx = area.x, gy = area.y;
    auto cellRect = [&](int i) { return Rect{gx + (i % cols) * (cell + cg), gy + (i / cols) * (cell + cg), cell, cell}; };

    // One stop a row: ← → inside it, ↑ ↓ from a row to the next (the column kept); the mouse chooses what it is over.
    int clicked = -1;
    bool focus = false;  // the grid has the focus: only then does the confirm key act on a cell
    for (int r = 0; r < rows; ++r) {
        const std::string id = "pouv" + std::to_string(r);
        menu.stop(id, true);
        const int inRow = std::min(cols, n - r * cols);
        const Rect rowRect{gx, gy + r * (cell + cg), inRow * cell + (inRow - 1) * cg, cell};
        const bool act = ui.hotspot(id, rowRect);
        if (!ui.focused(id)) continue;
        focus = true;
        int col = std::min(v.choisi % cols, inRow - 1);
        if (const int to = std::clamp(col + menu.choiceStep(id), 0, inRow - 1); to != col) {
            col = to;
            g.uiSound("ui_move", 0.5f);
        }
        int at = r * cols + col;
        if (ui.usingPointer()) {
            at = -1;  // between two cells: nothing
            for (int c = 0; c < inRow; ++c)
                if (ui.mouseOver(cellRect(r * cols + c))) at = r * cols + c;
        }
        if (at >= 0) v.choisi = at;
        if (act && at >= 0) clicked = at;
    }
    if (clicked >= 0) {
        const Case& c = cases[static_cast<size_t>(clicked)];
        if (c.rang >= 0) {
            const std::vector<std::string> avant = p->equipes;
            game.outremondeOrder(Commande::pouvoir(c.rang, !contient(avant, c.def->id)).pack());
            g.uiSound(p->equipes != avant ? "ui_confirm" : "ui_back", 0.6f);
        } else {
            g.uiSound("ui_back", 0.6f);  // a tablet asleep: nothing to put on
        }
    }
    if (v.choisi != before) v.avis = p->avisCompte();  // another cell: the line speaks of the one shown

    // The grid: no text in it. Carried: the gold frame, moving; found: moving, dimmer; asleep: still and dark.
    const int frame = static_cast<int>(ui.time() * 8.0f) % outremonde::kIconFrames;
    for (int i = 0; i < n; ++i) {
        const Case& c = cases[static_cast<size_t>(i)];
        const Rect r = cellRect(i);
        const bool porte = c.rang >= 0 && contient(p->equipes, c.def->id);
        const float rad = r.w * 0.14f;
        art.panel(r, rad, kCase);
        art.rim(r, rad, i == v.choisi ? kCyan : kBord, std::max(1.0f, i == v.choisi ? r.w * 0.045f : r.w * 0.02f));
        const Color tint = porte ? Color::white() : c.rang >= 0 ? Color{165, 172, 195, 255} : Color{58, 68, 100, 255};
        outremonde::icone(ui, kOutremondeTablettesSheet, c.def->icon * outremonde::kIconFrames + (c.rang >= 0 ? frame : 0), r.expanded(-r.w * 0.12f), tint);
        if (porte) outremonde::icone(ui, kOutremondePouvoirsSheet, frame, r.expanded(r.w * 0.1f));
    }

    // The cell shown: its name and its own key, what it does, its numbers, then what a press does — or what the last one did.
    float y = gy + rows * cell + (rows - 1) * cg + gap;
    const Case& c = cases[static_cast<size_t>(v.choisi)];
    const Color dim = ui.theme().textDim;
    if (c.rang < 0) {
        ligne(ui, "Tablette endormie", {area.x, y + nameH * 0.5f}, nfs, area.w, dim, FontFace::Bold);
        y += nameH;
        ligne(ui, "Elle attend quelque part dans ce monde.", {area.x, y + lineH * 0.5f}, dfs, area.w, dim);
        return;
    }
    const PowerDefinition& def = *c.def;
    const bool porte = contient(p->equipes, def.id);
    {
        // The key first (never wider than half the line), the name takes what is left.
        float keyH = keyH0;
        float kw = Glyphs::drawPowerUse(ui, def, game.powerKeys(), {0.0f, 0.0f}, keyH, 1.0f, false);
        if (kw > area.w * 0.5f) {
            keyH = std::max(1.0f, keyH * area.w * 0.5f / kw);
            kw = Glyphs::drawPowerUse(ui, def, game.powerKeys(), {0.0f, 0.0f}, keyH, 1.0f, false);
        }
        kw = std::min(kw, area.w * 0.5f);
        Glyphs::drawPowerUse(ui, def, game.powerKeys(), {area.right() - kw, y + nameH * 0.5f}, keyH);
        ligne(ui, def.name, {area.x, y + nameH * 0.5f}, nfs, area.w - kw - 16.0f * u, ui.theme().text, FontFace::Bold);
        y += nameH;
    }
    if (ui.text().measureWrapped(def.description, FontFace::Body, ui.s(dfs), area.w).y <= 3.0f * lineH + 1.0f) ui.labelWrapped(def.description, {area.x, y}, area.w, dfs, dim);
    else ligne(ui, def.description, {area.x, y + lineH * 0.5f}, dfs, area.w, dim);
    y += 3.0f * lineH;
    ligne(ui, powerStatsLine(def, 5), {area.x, y + lineH * 0.5f}, dfs, area.w, dim);
    y += lineH;
    const Vec2 at{area.x, y + lineH * 0.5f};
    const int slots = world->player().powerSlots();
    if (p->avisCompte() != v.avis) {
        ligne(ui, p->avis(), at, dfs, area.w, ui.theme().warm);
    } else if (p->pouvoirsEnAttente()) {
        ligne(ui, "Ce sera fait dès que possible : pieds au sol, aucun pouvoir en cours.", at, dfs, area.w, ui.theme().warm);
    } else if (!porte && slots > 0 && static_cast<int>(p->equipes.size()) >= slots) {
        ligne(ui, "Tous tes emplacements sont pris : retire d'abord un pouvoir.", at, dfs, area.w, ui.theme().warm);
    } else if (focus) {
        const float kh = lineH * 0.9f;
        const float kw = Glyphs::drawAction(ui, Action::MenuConfirm, at, kh) + gap;
        ligne(ui, porte ? "Retirer" : "Équiper", {at.x + kw, at.y}, dfs, area.w - kw, porte ? dim : kOr);
    }
}

}  // namespace cosmic
