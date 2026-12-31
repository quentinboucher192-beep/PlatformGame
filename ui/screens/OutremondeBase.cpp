#include "ui/screens/OutremondeBase.h"

#include <algorithm>
#include <format>
#include <string>
#include <vector>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/Easing.h"
#include "engine/core/I18n.h"
#include "game/GameServices.h"
#include "game/gameplay/GameWorld.h"
#include "game/outremonde/Base.h"
#include "game/outremonde/BaseMonde.h"
#include "game/outremonde/Commande.h"
#include "game/outremonde/Partie.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/OutremondeHud.h"
#include "ui/screens/OutremondeScreens.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {

using outremonde::Base;
using outremonde::Catalogue;
using outremonde::Commande;
using outremonde::Conteneur;
using outremonde::Meuble;
using outremonde::Objet;
using outremonde::Partie;
using outremonde::Pile;
using outremonde::Pose;

constexpr Color kOr{242, 195, 107, 255};
constexpr Color kCyan{57, 240, 216, 255};
constexpr Color kBord{58, 74, 114, 255};
constexpr float kOuverture = 0.15f;  // a screen just opened does not take the press that opened it

/// A text size that stays readable in a small window (as the bag of the pause does).
float readable(UIContext& ui, float ref) { return std::max(ref, 11.5f / ui.scale()); }

float lineHeight(UIContext& ui, FontFace face, float size) {
    i18n::Verbatim sample;  // not a text of the game
    return ui.text().measure("Éj", face, ui.s(size)).y;
}

/// A piece of furniture of the sheet, in `dst` (screen pixels).
void meubleImage(UIContext& ui, const std::string& clip, int w, int h, const Rect& dst, float time, Color tint = Color::white()) {
    const int row = outremonde::rangImage(clip);
    auto tex = ui.app().resources().texture(outremonde::kMeublesSheet);
    if (!tex || row < 0) return;
    const Rect src = outremonde::srcImage(row, time, w, h);
    ui.r().drawTexture(*tex, &src, dst, tint);
}

/// What the screens of the base share: the game under them, the opening, the closing.
class EcranBase : public Scene {
public:
    EcranBase(GameServices& g, GameScene& game) : g_(g), game_(game) {}
    void update(float dt) override { t_ += dt; }
    bool isOverlay() const override { return true; }

protected:
    Partie* partie() { return game_.outremondePartie(); }
    Base* base() {
        Partie* p = partie();
        return p ? p->base.get() : nullptr;
    }
    bool ouvert() const { return t_ > kOuverture; }
    void order(Commande k) { game_.outremondeOrder(k.pack()); }
    virtual void fermeture() {}
    void close() {
        if (closed_) return;
        closed_ = true;
        fermeture();
        g_.app.popScene();
    }
    /// The veil and the panel of `h` pixels, sliding in; returns the panel.
    /// `opaque`: over another screen (the shop's), whose texts must not show through.
    Rect cadre(UIContext& ui, float w, float h, bool opaque = false) {
        HudArt art(ui.r(), ui.app().resources());
        const float k = std::min(1.0f, t_ / 0.2f);
        art.flat({0, 0, ui.screenW(), ui.screenH()}, 0.0f, Color{3, 5, 12, 255}.withAlphaF(0.72f * k));
        const Rect panel{(ui.screenW() - w) * 0.5f, (ui.screenH() - h) * 0.5f + (1.0f - applyEase(Ease::OutCubic, k)) * ui.s(24), w, h};
        if (opaque) art.panel(panel, ui.s(18), Color{9, 13, 28, 255});
        ui.panel(panel, true, 18);
        return panel;
    }

    GameServices& g_;
    GameScene& game_;
    float t_ = 0.0f;
    bool closed_ = false;
};

// ------------------------------------------------------------------------------------------- the plot laid out

class AmenagerScene : public EcranBase {
public:
    using EcranBase::EcranBase;
    void onEnter() override {
        g_.ui.setFocus("ombase/c0_0");
        if (Base* b = base()) avis_ = b->avisCompte();
    }

    void render(float /*alpha*/) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        HudArt art(ui.r(), ui.app().resources());
        Partie* p = partie();
        Base* b = base();
        GameWorld* world = game_.world();
        if (!p || !b || !world || game_.outremondeLeaving() || !b->surPlace(*world)) {
            close();
            ui.end();
            return;
        }
        const Catalogue& cat = p->catalogue();
        const int cols = b->colonnes(), rows = b->rangs();

        // The furniture of the bag, one entry a kind.
        struct Sorte {
            const Meuble* m;
            const Objet* o;
            int slot, n;
        };
        std::vector<Sorte> sortes;
        for (int i = 0; i < p->etat.sac.taille(); ++i) {
            const Pile& pile = p->etat.sac.cases[static_cast<size_t>(i)];
            const Meuble* m = pile.vide() ? nullptr : outremonde::meuble(pile.id);
            const Objet* o = m ? cat.objet(m->id) : nullptr;
            if (!o) continue;
            const auto it = std::find_if(sortes.begin(), sortes.end(), [&](const Sorte& s) { return s.m == m; });
            if (it != sortes.end()) it->n += pile.n;
            else sortes.push_back({m, o, i, pile.n});
        }
        std::stable_sort(sortes.begin(), sortes.end(), [](const Sorte& a, const Sorte& c) { return a.o->rang < c.o->rang; });
        if (!choix_.empty() && std::none_of(sortes.begin(), sortes.end(), [&](const Sorte& s) { return choix_ == s.m->id; })) choix_.clear();
        if (tenu_ >= static_cast<int>(b->etat.meubles.size())) tenu_ = -1;

        // Measured from the top down; the grid takes what is left.
        const float pad = ui.s(28);
        const float W = std::min(ui.s(1180), ui.screenW() - ui.s(40));
        const float tfs = 30.0f, dfs = readable(ui, 17.0f), nfs = readable(ui, 20.0f), bfs = readable(ui, 19.0f);
        const float titleH = lineHeight(ui, FontFace::Title, tfs) + ui.s(6), lineH = lineHeight(ui, FontFace::Body, dfs) + ui.s(8);
        const float nameH = lineHeight(ui, FontFace::Bold, nfs) + ui.s(6), btnH = ui.s(48), gap = ui.s(10);
        const float inner = W - 2.0f * pad;
        const float cg = ui.s(6);
        const int perRow = std::max(1, std::min(12, static_cast<int>(sortes.size())));
        const float slot = std::min(ui.s(64), (inner - (perRow - 1) * cg) / perRow);
        const int slotRows = sortes.empty() ? 0 : (static_cast<int>(sortes.size()) + perRow - 1) / perRow;
        const float paletteH = sortes.empty() ? lineH : slotRows * slot + (slotRows - 1) * cg;
        const float fixed = pad + titleH + lineH + gap + /*grid*/ gap + nameH + paletteH + gap + nameH + lineH + lineH + gap + btnH + pad;
        const float cell = std::floor(std::min({ui.s(64), inner / cols, (ui.screenH() - ui.s(20) - fixed) / rows}));
        if (cell < ui.s(14)) {  // a window far too small: nothing rather than a jumble
            close();
            ui.end();
            return;
        }
        const Rect panel = cadre(ui, W, fixed + rows * cell);
        ui.pushId("ombase");
        const float x0 = panel.x + pad, x1 = panel.right() - pad;
        float y = panel.y + pad;

        // The title; the plot's size at its right (its room kept first).
        const std::string size = std::format("{} × {} cases", cols, rows);
        const float sizeW = ui.text().measure(size, FontFace::Bold, ui.s(nfs)).x;
        ui.label(size, {x1, y + titleH * 0.5f}, nfs, kCyan, Align::Right, FontFace::Bold, VAlign::Middle);
        outremondeLigne(ui, "Ta base", {x0, y + titleH * 0.5f}, tfs, inner - sizeW - ui.s(24), kOr, FontFace::Title);
        y += titleH;
        const std::string aide = tenu_ >= 0         ? "Choisis la case où il va, ou « Ranger dans le sac »."
                                 : !choix_.empty()  ? "Choisis une case : le meuble tombe jusqu'au sol, ou sur un autre meuble."
                                 : sortes.empty() && b->etat.meubles.empty() ? "Ton terrain est vide. Les meubles s'achètent à la Brocante, juste à côté."
                                                    : "Choisis un meuble de ton sac pour le poser, ou un meuble posé pour le déplacer ou le ranger.";
        outremondeLigne(ui, aide, {x0, y + lineH * 0.5f}, dfs, inner, (tenu_ >= 0 || !choix_.empty()) ? kOr : ui.theme().textDim);
        y += lineH + gap;

        // The grid: the plot as it is, each cell a stop.
        const float gw = cols * cell, gh = rows * cell;
        const float gx = std::floor(panel.x + (W - gw) * 0.5f), gy = std::floor(y);
        art.panel({gx - ui.s(6), gy - ui.s(6), gw + ui.s(12), gh + ui.s(12)}, ui.s(8), Color{20, 16, 48, 245});
        art.flat({gx, gy + gh - std::max(2.0f, cell * 0.08f), gw, std::max(2.0f, cell * 0.08f)}, 0.0f, kOr.withAlphaF(0.55f));
        auto cellRect = [&](int cx, int row) { return Rect{gx + cx * cell, gy + (rows - 1 - row) * cell, cell, cell}; };
        int sur = -1, surRow = -1;  // the cell the keys or the mouse are on
        int pressX = -1, pressRow = -1;
        for (int row = rows - 1; row >= 0; --row)
            for (int cx = 0; cx < cols; ++cx) {
                const std::string id = "c" + std::to_string(row) + "_" + std::to_string(cx);
                const Rect r = cellRect(cx, row);
                const bool act = ui.hotspot(id, r) && ouvert();
                const bool here = ui.usingPointer() ? ui.mouseOver(r) : ui.focused(id);
                art.rim(r, 0.0f, here ? kCyan : kBord.withAlphaF(0.45f), here ? std::max(1.0f, ui.s(2)) : 1.0f);
                if (here) {
                    sur = cx;
                    surRow = row;
                }
                if (act) {
                    pressX = cx;
                    pressRow = row;
                }
            }
        for (size_t i = 0; i < b->etat.meubles.size(); ++i) {
            const Pose& q = b->etat.meubles[i];
            const Meuble* m = outremonde::meuble(q.id);
            if (!m) continue;
            const Rect r{gx + q.x * cell, gy + (rows - q.y - m->h) * cell, m->w * cell, m->h * cell};
            const bool held = static_cast<int>(i) == tenu_;
            for (const outremonde::ImagePiece& im : outremonde::imagesPiece(*b, i, t_, r))
                if (auto tex = ui.app().resources().texture(im.atelier ? outremonde::kAtelierSheet : outremonde::kMeublesSheet))
                    ui.r().drawTexture(*tex, &im.src, im.dst, held ? Color{255, 240, 200, 255} : Color::white());
            if (held) art.rim(r, ui.s(4), kOr, std::max(1.0f, ui.s(2.5f)));
        }
        // Where the piece chosen would come to rest from the cell pointed at.
        const Meuble* enMain = tenu_ >= 0 ? outremonde::meuble(b->etat.meubles[static_cast<size_t>(tenu_)].id) : choix_.empty() ? nullptr : outremonde::meuble(choix_);
        // (only the column it was taken by leaves it where it is: its other cells move it, as the press does)
        const bool surLui = tenu_ >= 0 && sur == prise_ && b->en(sur, surRow) == tenu_;
        if (enMain && sur >= 0 && !surLui) {
            // What the order would do (Base::viser): the row it ends at, green; what it would refuse, red.
            const int at = b->viser(*enMain, tenu_, sur, b->rangVise(sur, surRow, tenu_));
            if (at >= 0) {
                const Rect r{gx + sur * cell, gy + (rows - at - enMain->h) * cell, enMain->w * cell, enMain->h * cell};
                meubleImage(ui, enMain->id, enMain->w, enMain->h, r, t_, Color{255, 255, 255, 120});
                art.rim(r, ui.s(4), ui.theme().success, std::max(1.0f, ui.s(2)));
            } else {
                art.rim(cellRect(sur, surRow), ui.s(4), ui.theme().danger, std::max(1.0f, ui.s(2.5f)));
            }
        }
        y = gy + gh + gap;

        // The furniture of the bag.
        outremondeLigne(ui, "Dans ton sac", {x0, y + nameH * 0.5f}, nfs, inner, ui.theme().text, FontFace::Bold);
        y += nameH;
        const Sorte* montre = nullptr;
        if (sortes.empty()) {
            outremondeLigne(ui, "Aucun meuble dans ton sac.", {x0, y + lineH * 0.5f}, dfs, inner, ui.theme().textDim);
        } else {
            for (size_t i = 0; i < sortes.size(); ++i) {
                const Sorte& s = sortes[i];
                const std::string id = "m" + std::to_string(i);
                const Rect r{x0 + static_cast<float>(i % static_cast<size_t>(perRow)) * (slot + cg), y + static_cast<float>(i / static_cast<size_t>(perRow)) * (slot + cg), slot,
                             slot};
                const bool act = ui.hotspot(id, r) && ouvert();
                const bool here = ui.usingPointer() ? ui.mouseOver(r) : ui.focused(id);
                const bool chosen = choix_ == s.m->id;
                outremondeCase(ui, cat, Pile{s.o->id, s.n}, r, here, chosen, false, t_);
                if (here || (chosen && !montre)) montre = &s;
                if (act) {
                    tenu_ = -1;
                    choix_ = chosen ? std::string() : std::string(s.m->id);
                    g_.uiSound("ui_confirm", 0.5f);
                }
            }
        }
        y += paletteH + gap;

        // What is pointed at: a piece of the bag, else the piece put down under the keys; then the base's last answer.
        const Objet* decrit = montre ? montre->o : nullptr;
        if (!decrit && tenu_ >= 0) decrit = cat.objet(b->etat.meubles[static_cast<size_t>(tenu_)].id);
        if (!decrit && sur >= 0)
            if (const int i = b->en(sur, surRow); i >= 0) decrit = cat.objet(b->etat.meubles[static_cast<size_t>(i)].id);
        if (decrit) {
            const Meuble* m = outremonde::meuble(decrit->id);
            const std::string dims = m ? std::format("{} × {}", m->w, m->h) : std::string();
            const float dw = ui.text().measure(dims, FontFace::Bold, ui.s(nfs)).x;
            ui.label(dims, {x1, y + nameH * 0.5f}, nfs, ui.theme().textDim, Align::Right, FontFace::Bold, VAlign::Middle);
            outremondeLigne(ui, decrit->name, {x0, y + nameH * 0.5f}, nfs, inner - dw - ui.s(20), ui.theme().text, FontFace::Bold);
            outremondeLigne(ui, decrit->description, {x0, y + nameH + lineH * 0.5f}, dfs, inner, ui.theme().textDim);
        }
        y += nameH + lineH;
        if (b->avisCompte() != avis_) outremondeLigne(ui, b->avis(), {x0, y + lineH * 0.5f}, dfs, inner, reussi_ ? ui.theme().success : ui.theme().warm);
        y += lineH + gap;
        const float bw = std::min(inner, ui.s(260));
        const bool shut = outremondeBouton(ui, "close", {x1 - bw, y, bw, btnH}, "Fermer", true, bfs) && ouvert();
        // The piece held goes back into the bag (order 17); else, a plan of the base in the bag: the plot grows (23).
        const int plan = b->planEnSac();
        const float gw2 = std::min(ui.s(320), x1 - bw - gap - x0);
        const Rect second{x1 - bw - gap - gw2, y, gw2, btnH};
        if (tenu_ >= 0 && tenu_ < static_cast<int>(b->etat.meubles.size()) && gw2 > ui.s(120)) {
            if (outremondeBouton(ui, "stow", second, "Ranger dans le sac", true, bfs) && ouvert()) {
                const Pose q = b->etat.meubles[static_cast<size_t>(tenu_)];
                const int said = b->avisCompte();
                const size_t count = b->etat.meubles.size();
                order(outremonde::ranger(q.x, q.y));
                reussi_ = b->etat.meubles.size() < count;
                if (b->avisCompte() != said) avis_ = said;
                tenu_ = -1;
                g_.uiSound(reussi_ ? "ui_confirm" : "ui_back", 0.6f);
                ui.setFocus("close");  // (inside the scope « ombase »)
            }
        } else if (plan >= 0 && gw2 > ui.s(120) && outremondeBouton(ui, "grow", second, "Agrandir le terrain", true, bfs) && ouvert()) {
            const int said = b->avisCompte();
            const int size = b->etat.niveau;
            order(outremonde::agrandir(plan));
            reussi_ = b->etat.niveau > size;
            if (b->avisCompte() != said) avis_ = said;
            g_.uiSound(reussi_ ? "ui_confirm" : "ui_back", 0.6f);
            if (b->planEnSac() < 0) ui.setFocus("close");
        }
        ui.popId();

        // A cell pressed: what is held or chosen goes there; else the piece standing there is taken.
        if (pressX >= 0) {
            const int there = b->en(pressX, pressRow);
            const int said = b->avisCompte();
            const outremonde::EtatBase was = b->etat;
            // The first row of that column that holds nothing (a piece asked on another rests on it).
            auto above = [&](int sauf) { return b->rangVise(pressX, pressRow, sauf); };
            if (tenu_ >= 0) {
                const Pose q = b->etat.meubles[static_cast<size_t>(tenu_)];
                if (there == tenu_ && pressX == prise_) g_.uiSound("ui_back", 0.4f);  // pressed again where it was taken: put down where it was
                else order(outremonde::bouger(q.x, q.y, pressX, above(tenu_)));
                tenu_ = -1;
            } else if (!choix_.empty()) {
                const auto it = std::find_if(sortes.begin(), sortes.end(), [&](const Sorte& k) { return choix_ == k.m->id; });
                if (it != sortes.end()) order(outremonde::poser(it->slot, pressX, above(-1)));
            } else if (there >= 0) {
                tenu_ = there;
                prise_ = pressX;
                g_.uiSound("ui_confirm", 0.5f);
            } else {
                g_.uiSound("ui_back", 0.4f);
            }
            const bool changed = !(b->etat == was);
            if (b->avisCompte() == said) avis_ = said;  // nothing new was said (a piece taken, moved): the older answer goes
            reussi_ = changed;
            if (!changed && b->avisCompte() != said) g_.uiSound("ui_back", 0.6f);
        }
        if (shut || (ouvert() && ui.backPressed())) {
            if (!shut && (tenu_ >= 0 || !choix_.empty())) {  // « back » first lets go of what is held
                tenu_ = -1;
                choix_.clear();
            } else {
                close();
            }
            g_.uiSound("ui_back", 0.6f);
        }
        ui.end();
    }

private:
    std::string choix_;  // the kind of furniture of the bag chosen ("": none)
    int prise_ = -1;     // the column the piece held was taken by (pressed there again: it stays where it was)
    int tenu_ = -1;      // the piece put down that was taken (-1: none)
    int avis_ = 0;
    bool reussi_ = false;
};

// ------------------------------------------------------------------------------------------- a chest of the base

class CoffreScene : public EcranBase {
public:
    using EcranBase::EcranBase;
    void onEnter() override {
        g_.ui.setFocus("omcoffre/k0_0");
        if (Partie* p = partie()) avis_ = p->avisCompte();
    }
    void fermeture() override { order(outremonde::fermerCoffre()); }

    void render(float /*alpha*/) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        HudArt art(ui.r(), ui.app().resources());
        Partie* p = partie();
        Base* b = base();
        if (!p || !b || !p->coffreOuvert || b->coffreOuvert() < 0 || game_.outremondeLeaving()) {
            close();
            ui.end();
            return;
        }
        const Catalogue& cat = p->catalogue();
        const Objet* chest = cat.objet(b->etat.meubles[static_cast<size_t>(b->coffreOuvert())].id);
        Conteneur* conts[2] = {p->coffreOuvert, &p->etat.sac};
        const uint8_t ids[2] = {outremonde::kCoffreOuvert, outremonde::kSac};
        const int n[2] = {conts[0]->taille(), conts[1]->taille()};
        constexpr int kCols = 12;
        const int rows[2] = {(n[0] + kCols - 1) / kCols, (n[1] + kCols - 1) / kCols};
        if (tenu_ >= 0 && (tenu_ >= n[tenuDans_] || conts[tenuDans_]->cases[static_cast<size_t>(tenu_)].vide())) tenu_ = -1;

        const float pad = ui.s(28);
        const float W = std::min(ui.s(1000), ui.screenW() - ui.s(40));
        const float inner = W - 2.0f * pad;
        const float tfs = 28.0f, dfs = readable(ui, 17.0f), nfs = readable(ui, 20.0f), bfs = readable(ui, 18.0f);
        const float titleH = lineHeight(ui, FontFace::Title, tfs) + ui.s(6), lineH = lineHeight(ui, FontFace::Body, dfs) + ui.s(8);
        const float nameH = lineHeight(ui, FontFace::Bold, nfs) + ui.s(6), btnH = ui.s(46), gap = ui.s(10), cg = ui.s(6);
        const int allRows = rows[0] + rows[1];
        const float fixed = pad + titleH + gap + /*chest*/ gap + nameH + /*bag*/ gap + nameH + lineH + lineH + gap + btnH + pad;
        const float cell = std::floor(std::min({ui.s(64), (inner - (kCols - 1) * cg) / kCols, (ui.screenH() - ui.s(20) - fixed - (allRows - 2) * cg) / allRows}));
        if (cell < ui.s(16)) {
            close();
            ui.end();
            return;
        }
        const float gridH[2] = {rows[0] * cell + (rows[0] - 1) * cg, rows[1] * cell + (rows[1] - 1) * cg};
        const Rect panel = cadre(ui, W, fixed + gridH[0] + gridH[1]);
        ui.pushId("omcoffre");
        const float x0 = panel.x + pad, x1 = panel.right() - pad;
        const float gridW = kCols * cell + (kCols - 1) * cg;
        const float gx = std::floor(panel.x + (W - gridW) * 0.5f);
        float y = panel.y + pad;

        auto compte = [](const Conteneur& c) {
            int used = 0;
            for (const Pile& pile : c.cases) used += pile.vide() ? 0 : 1;
            return std::format("{}/{}", used, c.accueil());
        };
        auto entete = [&](const std::string& name, const Conteneur& c, float size, float h, Color col, FontFace face) {
            const std::string k = compte(c);
            const float kw = ui.text().measure(k, FontFace::Bold, ui.s(nfs)).x;
            ui.label(k, {x1, y + h * 0.5f}, nfs, kCyan, Align::Right, FontFace::Bold, VAlign::Middle);
            outremondeLigne(ui, name, {x0, y + h * 0.5f}, size, inner - kw - ui.s(24), col, face);
            y += h;
        };
        int pressDans = -1, press = -1;
        const Pile* montre = nullptr;
        bool montreTrop = false;
        auto grille = [&](int which) {
            const Conteneur& c = *conts[which];
            for (int i = 0; i < n[which]; ++i) {
                const std::string id = (which == 0 ? "k" : "s") + std::to_string(i / kCols) + "_" + std::to_string(i % kCols);
                const Rect r{gx + (i % kCols) * (cell + cg), y + (i / kCols) * (cell + cg), cell, cell};
                const bool act = ui.hotspot(id, r) && ouvert();
                const bool here = ui.usingPointer() ? ui.mouseOver(r) : ui.focused(id);
                const Pile& pile = c.cases[static_cast<size_t>(i)];
                outremondeCase(ui, cat, pile, r, here, tenu_ == i && tenuDans_ == which, which == 1 && !pile.vide() && std::find(p->etat.barre.begin(), p->etat.barre.end(), pile.id) != p->etat.barre.end(), t_);
                // A slot « en trop » (a bonus of slots gone): to empty, nothing goes in — drawn as the pause's bag draws it.
                const bool trop = i >= c.accueil();
                if (trop && !(tenu_ == i && tenuDans_ == which)) art.rim(r, r.w * 0.14f, ui.theme().warm, std::max(1.0f, r.w * 0.03f));
                if (here) montre = &pile, montreTrop = trop;
                if (act) {
                    pressDans = which;
                    press = i;
                }
            }
            y += gridH[which];
        };
        entete(chest ? std::format("{} de la base", chest->name) : std::string("Coffre"), *conts[0], tfs, titleH, kOr, FontFace::Title);
        y += gap;
        grille(0);
        y += gap;
        entete("Ton sac", *conts[1], nfs, nameH, ui.theme().text, FontFace::Bold);
        grille(1);
        y += gap;

        // The slot pointed at (else the pile held): its name and what it does; then what to do, or the last notice.
        if (!montre && tenu_ >= 0) montre = &conts[tenuDans_]->cases[static_cast<size_t>(tenu_)];
        const Objet* o = montre && !montre->vide() ? cat.objet(montre->id) : nullptr;
        if (!o && montreTrop) outremondeLigne(ui, "Case en trop : on peut la vider, rien n'y entre.", {x0, y + nameH * 0.5f}, nfs, inner, ui.theme().warm, FontFace::Bold);
        else outremondeLigne(ui, o ? o->name : std::string("Case vide"), {x0, y + nameH * 0.5f}, nfs, inner, o ? ui.theme().text : ui.theme().textDim, FontFace::Bold);
        y += nameH;
        if (o) outremondeLigne(ui, o->description, {x0, y + lineH * 0.5f}, dfs, inner, ui.theme().textDim);
        y += lineH;
        if (tenu_ >= 0) outremondeLigne(ui, "Choisis une case du coffre ou du sac : l'objet s'y pose, s'empile ou change de place avec un autre.", {x0, y + lineH * 0.5f}, dfs, inner, kOr);
        else if (p->avisCompte() != avis_) outremondeLigne(ui, p->avis(), {x0, y + lineH * 0.5f}, dfs, inner, ui.theme().warm);
        else outremondeLigne(ui, "Choisis un objet, puis la case où il va.", {x0, y + lineH * 0.5f}, dfs, inner, ui.theme().textDim);
        y += lineH + gap;

        const float bw = (inner - 2.0f * gap) / 3.0f;
        const bool sortChest = outremondeBouton(ui, "sortk", {x0, y, bw, btnH}, "Trier le coffre", true, bfs) && ouvert();
        const bool sortBag = outremondeBouton(ui, "sorts", {x0 + bw + gap, y, bw, btnH}, "Trier le sac", true, bfs) && ouvert();
        const bool shut = outremondeBouton(ui, "close", {x0 + 2.0f * (bw + gap), y, bw, btnH}, "Fermer", true, bfs) && ouvert();
        ui.popId();

        if (press >= 0) {
            if (tenu_ < 0) {
                if (!conts[pressDans]->cases[static_cast<size_t>(press)].vide()) {
                    tenu_ = press;
                    tenuDans_ = pressDans;
                    g_.uiSound("ui_confirm", 0.5f);
                }
            } else {
                if (press != tenu_ || pressDans != tenuDans_) order(Commande::deplacer(ids[tenuDans_], tenu_, ids[pressDans], press));
                tenu_ = -1;
                g_.uiSound("ui_confirm", 0.5f);
            }
        }
        if (sortChest || sortBag) {
            tenu_ = -1;
            order(Commande::trier(sortChest ? outremonde::kCoffreOuvert : outremonde::kSac));
            g_.uiSound("ui_confirm", 0.6f);
        }
        if (shut || (ouvert() && ui.backPressed())) {
            if (!shut && tenu_ >= 0) tenu_ = -1;  // « back » first puts down what is held
            else close();
            g_.uiSound("ui_back", 0.6f);
        }
        ui.end();
    }

private:
    int tenu_ = -1;     // the slot picked up (-1: none) …
    int tenuDans_ = 0;  // … of the chest (0) or of the bag (1)
    int avis_ = 0;
};

// ------------------------------------------------------------------------------------ sold to the Brocante

/// What the bag holds that the Brocante buys: a pile chosen, then one of it, the pile, or everything.
class VenteScene : public EcranBase {
public:
    using EcranBase::EcranBase;
    void onEnter() override {
        g_.ui.setFocus("omvente/v0");
        if (Base* b = base()) avis_ = b->avisCompte();
    }

    void render(float /*alpha*/) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        Partie* p = partie();
        Base* b = base();
        if (!p || !b || game_.outremondeLeaving() || !p->aLaBoutique(*game_.world(), b->brocante())) {
            close();
            ui.end();
            return;
        }
        const Catalogue& cat = p->catalogue();
        std::vector<int> slots;  // the bag slots holding something sold here
        for (int i = 0; i < p->etat.sac.taille(); ++i)
            if (const Pile& pile = p->etat.sac.cases[static_cast<size_t>(i)]; !pile.vide() && b->rachat(pile.id) > 0) slots.push_back(i);
        const int n = static_cast<int>(slots.size());
        constexpr int kCols = 12;
        const int rows = std::max(1, (n + kCols - 1) / kCols);

        const float pad = ui.s(28);
        const float W = std::min(ui.s(1000), ui.screenW() - ui.s(40));
        const float inner = W - 2.0f * pad;
        const float tfs = 28.0f, dfs = readable(ui, 17.0f), nfs = readable(ui, 20.0f), bfs = readable(ui, 18.0f);
        const float titleH = lineHeight(ui, FontFace::Title, tfs) + ui.s(6), lineH = lineHeight(ui, FontFace::Body, dfs) + ui.s(8);
        const float nameH = lineHeight(ui, FontFace::Bold, nfs) + ui.s(6), btnH = ui.s(46), gap = ui.s(10), cg = ui.s(6);
        const float fixed = pad + titleH + lineH + gap + /*grid*/ gap + nameH + lineH + lineH + gap + btnH + pad;
        const float cell = std::floor(std::min({ui.s(64), (inner - (kCols - 1) * cg) / kCols, (ui.screenH() - ui.s(20) - fixed - (rows - 1) * cg) / rows}));
        if (cell < ui.s(16)) {
            close();
            ui.end();
            return;
        }
        const Rect panel = cadre(ui, W, fixed + rows * cell + (rows - 1) * cg, true);
        ui.pushId("omvente");
        const float x0 = panel.x + pad;
        float y = panel.y + pad;
        // The title, the purse on its right.
        const std::string purse = outremonde::nombre(p->etat.bourse);
        const float pw = ui.text().measure(purse, FontFace::Bold, ui.s(nfs)).x + ui.s(34);
        outremondeLigne(ui, "Vendre à la Brocante", {x0, y + titleH * 0.5f}, tfs, inner - pw - ui.s(24), kOr, FontFace::Title);
        outremonde::icone(ui, outremonde::kHudSheet, outremonde::hudCell(outremonde::IconBourse, 0.0f), {x0 + inner - pw, y + titleH * 0.5f - ui.s(13), ui.s(26), ui.s(26)});
        {
            i18n::Verbatim number;
            ui.label(purse, {x0 + inner, y + titleH * 0.5f}, nfs, kCyan, Align::Right, FontFace::Bold, VAlign::Middle);
        }
        y += titleH;
        outremondeLigne(ui, n > 0 ? "Choisis ce que tu vends. Les éclats vont dans ta bourse." : "Tu n'as plus rien que la Brocante achète.", {x0, y + lineH * 0.5f}, dfs, inner, ui.theme().textDim);
        y += lineH + gap;
        const float gridW = kCols * cell + (kCols - 1) * cg;
        const float gx = std::floor(panel.x + (W - gridW) * 0.5f);
        if (choix_ >= n) choix_ = std::max(0, n - 1);
        for (int i = 0; i < n; ++i) {
            const Rect r{gx + static_cast<float>(i % kCols) * (cell + cg), y + static_cast<float>(i / kCols) * (cell + cg), cell, cell};
            const std::string id = "v" + std::to_string(i);
            const bool pressed = ui.hotspot(id, r) && ouvert();
            if (ui.focused(id) || pressed) choix_ = i;
            outremondeCase(ui, cat, p->etat.sac.cases[static_cast<size_t>(slots[static_cast<size_t>(i)])], r, ui.focused(id), choix_ == i, false, t_);
        }
        y += rows * cell + (rows - 1) * cg + gap;
        // What is chosen: its name, what one of it is worth, the last answer of the Brocante.
        const Pile* pile = n > 0 ? &p->etat.sac.cases[static_cast<size_t>(slots[static_cast<size_t>(choix_)])] : nullptr;
        const Objet* o = pile ? cat.objet(pile->id) : nullptr;
        outremondeLigne(ui, o ? o->name : std::string("Rien à vendre"), {x0, y + nameH * 0.5f}, nfs, inner, o ? ui.theme().text : ui.theme().textDim, FontFace::Bold);
        y += nameH;
        if (o) outremondeLigne(ui, std::format("Un seul : {} éclats. La pile de {} : {} éclats.", outremonde::nombre(b->rachat(o->id)), pile->n, outremonde::nombre(b->rachat(o->id) * pile->n)), {x0, y + lineH * 0.5f}, dfs, inner, kCyan);
        y += lineH;
        if (b->avisCompte() != avis_) outremondeLigne(ui, b->avis(), {x0, y + lineH * 0.5f}, dfs, inner, ui.theme().success);
        y += lineH + gap;
        const float bw = (inner - 3.0f * gap) / 4.0f;
        const bool one = outremondeBouton(ui, "one", {x0, y, bw, btnH}, "Vendre un", o != nullptr, bfs) && ouvert();
        const bool stack = outremondeBouton(ui, "pile", {x0 + (bw + gap), y, bw, btnH}, "Vendre la pile", o != nullptr, bfs) && ouvert();
        const bool all = outremondeBouton(ui, "all", {x0 + 2.0f * (bw + gap), y, bw, btnH}, "Tout vendre", n > 0, bfs) && ouvert();
        const bool shut = outremondeBouton(ui, "close", {x0 + 3.0f * (bw + gap), y, bw, btnH}, "Fermer", true, bfs) && ouvert();
        ui.popId();
        if (o && (one || stack)) order(outremonde::vendre(slots[static_cast<size_t>(choix_)], one ? 1 : 0));
        if (all && n > 0) order(outremonde::vendreTout());
        if (one || stack || all) {
            // The pile sold out: the focus stays on a cell that is still there, or on « Fermer ».
            int left = 0;
            for (const Pile& q : p->etat.sac.cases) left += !q.vide() && b->rachat(q.id) > 0 ? 1 : 0;
            if (left == 0) ui.setFocus("omvente/close");
            else if (left != n) ui.setFocus("omvente/v" + std::to_string(std::min(choix_, left - 1)));
        }
        if (shut || (ouvert() && ui.backPressed())) {
            g_.uiSound("ui_back", 0.6f);
            close();
        }
        ui.end();
    }

private:
    int choix_ = 0;
    int avis_ = 0;
};

// ------------------------------------------------------------------------------------------------ the workbench

/// « L'établi » (order 21): the recipes, one a row; the one chosen shows what it takes and what she has; a recipe
/// whose material no region gives yet is shown closed, with where it will come from, and cannot be asked.
class EtabliScene : public EcranBase {
public:
    using EcranBase::EcranBase;
    void onEnter() override {
        g_.ui.setFocus("ometabli/r0");
        if (Base* b = base()) avis_ = b->avisCompte();
    }

    void render(float /*alpha*/) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        HudArt art(ui.r(), ui.app().resources());
        Partie* p = partie();
        Base* b = base();
        GameWorld* world = game_.world();
        if (!p || !b || !world || game_.outremondeLeaving() || !b->devant(*world, outremonde::Usage::Etabli)) {
            close();
            ui.end();
            return;
        }
        const Catalogue& cat = p->catalogue();
        const std::vector<outremonde::Recette>& all = outremonde::recettes();
        const int n = static_cast<int>(all.size());
        constexpr int kBesoins = 3;  // lines of « what it takes »: two materials and the shards at most

        const float pad = ui.s(28);
        const float W = std::min(ui.s(860), ui.screenW() - ui.s(40));
        const float inner = W - 2.0f * pad;
        const float tfs = 28.0f, dfs = readable(ui, 17.0f), nfs = readable(ui, 20.0f), bfs = readable(ui, 18.0f);
        const float titleH = lineHeight(ui, FontFace::Title, tfs) + ui.s(6), lineH = lineHeight(ui, FontFace::Body, dfs) + ui.s(8);
        const float nameH = lineHeight(ui, FontFace::Bold, nfs) + ui.s(6), btnH = ui.s(46), gap = ui.s(10), rg = ui.s(6);
        const float fixed = pad + titleH + lineH + gap + /*rows*/ gap + nameH + kBesoins * lineH + lineH + gap + btnH + pad;
        const float rowH = std::floor(std::min(ui.s(52), (ui.screenH() - ui.s(20) - fixed - (n - 1) * rg) / n));
        if (rowH < std::max(ui.s(16), lineHeight(ui, FontFace::Bold, nfs))) {
            close();
            ui.end();
            return;
        }
        const Rect panel = cadre(ui, W, fixed + n * rowH + (n - 1) * rg);
        ui.pushId("ometabli");
        const float x0 = panel.x + pad;
        float y = panel.y + pad;
        // The title, the purse on its right.
        const std::string purse = outremonde::nombre(p->etat.bourse);
        const float pw = ui.text().measure(purse, FontFace::Bold, ui.s(nfs)).x + ui.s(34);
        outremondeLigne(ui, "L'établi", {x0, y + titleH * 0.5f}, tfs, inner - pw - ui.s(24), kOr, FontFace::Title);
        outremonde::icone(ui, outremonde::kHudSheet, outremonde::hudCell(outremonde::IconBourse, 0.0f), {x0 + inner - pw, y + titleH * 0.5f - ui.s(13), ui.s(26), ui.s(26)});
        {
            i18n::Verbatim number;
            ui.label(purse, {x0 + inner, y + titleH * 0.5f}, nfs, kCyan, Align::Right, FontFace::Bold, VAlign::Middle);
        }
        y += titleH;
        outremondeLigne(ui, "Choisis ce que tu fabriques avec les matériaux de ton sac.", {x0, y + lineH * 0.5f}, dfs, inner, ui.theme().textDim);
        y += lineH + gap;
        // The recipes: the product's icon, its name, where it stands (ready, something missing, closed).
        choix_ = std::clamp(choix_, 0, n - 1);
        bool chosenNow = false;
        const float stateX = x0 + rowH + ui.s(12) + (inner - rowH - ui.s(12)) * 0.55f;
        for (int i = 0; i < n; ++i) {
            const outremonde::Recette& r = all[static_cast<size_t>(i)];
            const Objet* o = cat.objet(r.produit);
            const Rect row{x0, y + static_cast<float>(i) * (rowH + rg), inner, rowH};
            const std::string id = "r" + std::to_string(i);
            const bool pressed = ui.hotspot(id, row) && ouvert();
            if (ui.focused(id) || pressed) choix_ = i;
            chosenNow = chosenNow || pressed;
            const bool here = choix_ == i;
            art.panel(row, ui.s(10), (here ? Color{30, 44, 78, 255} : Color{16, 22, 44, 255}).withAlphaF(0.9f));
            if (ui.focused(id)) art.rim(row, ui.s(10), kOr, std::max(1.0f, ui.s(2.5f)));
            const bool open = b->recetteOuverte(r);
            const float ic = rowH - ui.s(8);
            outremondeCase(ui, cat, Pile{r.produit, 1}, {row.x + ui.s(4), row.y + ui.s(4), ic, ic}, false, false, false, t_);
            const float nameW = stateX - (row.x + rowH + ui.s(12)) - ui.s(12);
            outremondeLigne(ui, o ? o->name : std::string(r.produit), {row.x + rowH + ui.s(12), row.center().y}, nfs, nameW, open ? ui.theme().text : ui.theme().textDim, FontFace::Bold);
            const std::string no = b->recetteRefus(i);
            const std::string state = !open ? "Région pas encore ouverte" : no.empty() ? "Prêt à fabriquer" : no;
            outremondeLigne(ui, state, {stateX, row.center().y}, dfs, row.right() - stateX - ui.s(10), !open ? ui.theme().warm : no.empty() ? ui.theme().success : ui.theme().textDim);
        }
        y += n * rowH + (n - 1) * rg + gap;
        // The recipe chosen: what it takes and what she has; a material no region gives yet says where it will come from.
        const outremonde::Recette& r = all[static_cast<size_t>(choix_)];
        const Objet* made = cat.objet(r.produit);
        outremondeLigne(ui, made ? made->name : std::string(r.produit), {x0, y + nameH * 0.5f}, nfs, inner, ui.theme().text, FontFace::Bold);
        y += nameH;
        int lines = 0;
        for (const auto& [id, count] : r.besoins) {
            const Objet* m = cat.objet(id);
            if (!m || lines >= kBesoins) continue;
            const int has = p->etat.sac.compte(id);
            if (!m->pret) outremondeLigne(ui, std::format("{} : {} — viendra de : {}", m->name, count, m->where), {x0, y + lineH * 0.5f}, dfs, inner, ui.theme().warm);
            else outremondeLigne(ui, std::format("{} : {} (tu en as {})", m->name, count, has), {x0, y + lineH * 0.5f}, dfs, inner, has >= count ? ui.theme().success : ui.theme().textDim);
            y += lineH;
            ++lines;
        }
        if (r.eclats > 0 && lines < kBesoins) {
            outremondeLigne(ui, std::format("Éclats : {} (tu en as {})", outremonde::nombre(r.eclats), outremonde::nombre(p->etat.bourse)), {x0, y + lineH * 0.5f}, dfs, inner,
                            p->etat.bourse >= r.eclats ? ui.theme().success : ui.theme().textDim);
            y += lineH;
            ++lines;
        }
        y += static_cast<float>(kBesoins - lines) * lineH;
        // The workbench's last answer, else why this one cannot be made now.
        const std::string no = b->recetteRefus(choix_);
        if (b->avisCompte() != avis_ && choix_ == dernier_) outremondeLigne(ui, b->avis(), {x0, y + lineH * 0.5f}, dfs, inner, no.empty() || b->avis() != no ? ui.theme().success : ui.theme().warm);
        else if (!no.empty()) outremondeLigne(ui, no, {x0, y + lineH * 0.5f}, dfs, inner, ui.theme().warm);
        y += lineH + gap;
        const float bw = (inner - gap) / 2.0f;
        const bool make = outremondeBouton(ui, "make", {x0, y, bw, btnH}, "Fabriquer", no.empty(), bfs) && ouvert();
        const bool shut = outremondeBouton(ui, "close", {x0 + bw + gap, y, bw, btnH}, "Fermer", true, bfs) && ouvert();
        ui.popId();
        if (chosenNow && no.empty()) ui.setFocus("ometabli/make");  // a recipe pressed: the keys go to its button
        if (make && no.empty()) {
            order(outremonde::fabriquer(choix_));
            dernier_ = choix_;
            if (!b->recetteRefus(choix_).empty()) ui.setFocus("ometabli/r" + std::to_string(choix_));  // the button greys: back on its row
        }
        if (shut || (ouvert() && ui.backPressed())) {
            g_.uiSound("ui_back", 0.6f);
            close();
        }
        ui.end();
    }

private:
    int choix_ = 0;
    int dernier_ = -1;  // the recipe last asked: the workbench's answer is shown under it only
    int avis_ = 0;
};

}  // namespace

bool outremondeBaseEvenement(const std::string& trigger) {
    return trigger == outremonde::kBaseAmenager || trigger == outremonde::kBaseCoffre || trigger == outremonde::kBaseEtabli;
}

bool outremondeVenteOuverte(GameScene& game, int boutique) {
    outremonde::Partie* p = game.outremondePartie();
    return p && p->base && boutique >= 0 && boutique == p->base->brocante() && p->base->aVendre();
}

std::unique_ptr<Scene> makeOutremondeVente(GameServices& g, GameScene& game) { return std::make_unique<VenteScene>(g, game); }

std::unique_ptr<Scene> makeOutremondeBase(GameServices& g, GameScene& game, const std::string& trigger) {
    if (trigger == outremonde::kBaseCoffre) return std::make_unique<CoffreScene>(g, game);
    if (trigger == outremonde::kBaseEtabli) return std::make_unique<EtabliScene>(g, game);
    return std::make_unique<AmenagerScene>(g, game);
}

}  // namespace cosmic
