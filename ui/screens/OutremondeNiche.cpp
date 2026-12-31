#include "ui/screens/OutremondeNiche.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <string>
#include <vector>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/Easing.h"
#include "engine/core/I18n.h"
#include "game/GameServices.h"
#include "game/gameplay/GameWorld.h"
#include "game/outremonde/Niche.h"
#include "game/outremonde/Partie.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/OutremondeCompagnons.h"
#include "ui/screens/OutremondeScreens.h"
#include "ui/widgets/CompanionView.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {

using outremonde::Appel;
using outremonde::Partie;
using outremonde::Role;
using outremonde::RoleInfo;

constexpr float kOuverture = 0.15f;  // a press that opened the screen does not act in it
constexpr Color kOr{242, 195, 107, 255};
constexpr Color kCyan{57, 240, 216, 255};

/// A text size that stays readable on a small window (reference pixels).
float readable(UIContext& ui, float ref) { return std::max(ref, 11.5f / ui.scale()); }
float lineHeight(UIContext& ui, FontFace face, float size) { return ui.text().measure("Éj", face, ui.s(size)).y; }

class NicheScene : public Scene {
public:
    NicheScene(GameServices& g, GameScene& game) : g_(g), game_(game) {}
    void update(float dt) override { t_ += dt; }
    bool isOverlay() const override { return true; }
    void onEnter() override {
        OutremondeCompanions& c = game_.outremondeCompanions();
        seen_ = c.answers();
        if (GameWorld* w = game_.world()) w->messages().clear();  // (display only) no line of the world half under the panel
        // The keys land on the companion along (the first of the list without one).
        const auto& list = c.residents();
        for (size_t i = 0; i < list.size(); ++i)
            if (list[i].along) choix_ = static_cast<int>(i);
        g_.ui.setFocus(list.empty() ? "omniche/close" : "omniche/c" + std::to_string(choix_));
    }

    void render(float /*alpha*/) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        HudArt art(ui.r(), ui.app().resources());
        Partie* p = game_.outremondePartie();
        GameWorld* w = game_.world();
        if (!p || !w || game_.outremondeLeaving() || !outremonde::aLaNiche(*w)) {
            close();
            ui.end();
            return;
        }
        OutremondeCompanions& c = game_.outremondeCompanions();
        const std::vector<OutremondeCompanions::Resident>& list = c.residents();
        const int n = static_cast<int>(list.size());
        const int cols = n > 5 ? 2 : 1;
        const int rows = std::max(1, (n + cols - 1) / cols);
        if (choix_ >= n) choix_ = std::max(0, n - 1);

        const float pad = ui.s(28);
        const float W = std::min(ui.s(1000), ui.screenW() - ui.s(40));
        const float inner = W - 2.0f * pad;
        const float tfs = 28.0f, dfs = readable(ui, 17.0f), nfs = readable(ui, 20.0f), bfs = readable(ui, 18.0f);
        const float titleH = lineHeight(ui, FontFace::Title, tfs) + ui.s(6), lineH = lineHeight(ui, FontFace::Body, dfs) + ui.s(8);
        const float nameH = lineHeight(ui, FontFace::Bold, nfs) + ui.s(6), btnH = ui.s(46), gap = ui.s(10), rg = ui.s(6);
        const float fixed = pad + titleH + lineH + gap + /*list*/ gap + nameH + lineH + lineH + gap + btnH + pad;
        const float rowMin = lineHeight(ui, FontFace::Bold, dfs) + ui.s(8);
        const float rowH = std::floor(std::min(ui.s(52), (ui.screenH() - ui.s(20) - fixed - (rows - 1) * rg) / rows));
        if (rowH < rowMin) {  // no room for a line of text: nothing rather than letters over one another
            close();
            ui.end();
            return;
        }
        const float k = std::min(1.0f, t_ / 0.2f);
        art.flat({0, 0, ui.screenW(), ui.screenH()}, 0.0f, Color{3, 5, 12, 255}.withAlphaF(0.72f * k));
        const float H = fixed + rows * rowH + (rows - 1) * rg;
        const Rect panel{(ui.screenW() - W) * 0.5f, (ui.screenH() - H) * 0.5f + (1.0f - applyEase(Ease::OutCubic, k)) * ui.s(24), W, H};
        art.panel(panel, ui.s(18), Color{9, 13, 28, 255});  // opaque: no text of the world shows through
        ui.panel(panel, true, 18);
        ui.pushId("omniche");
        const float x0 = panel.x + pad;
        float y = panel.y + pad;

        // The title; on its right, the collars of the bag.
        const int collars = p->etat.sac.compte(outremonde::kCollier);
        const std::string have = i18n::keep(i18n::tr(collars == 0 ? std::string("Aucun collier dans ton sac") : collars == 1 ? std::string("1 collier dans ton sac") : std::format("{} colliers dans ton sac", collars)));
        const float hw = std::min(inner * 0.4f, ui.text().measure(have, FontFace::Body, ui.s(dfs)).x);
        outremondeLigne(ui, "Niche des compagnons", {x0, y + titleH * 0.5f}, tfs, inner - hw - ui.s(24), kOr, FontFace::Title);
        outremondeLigne(ui, have, {x0 + inner, y + titleH * 0.5f}, dfs, hw, collars > 0 ? kCyan : ui.theme().textDim, FontFace::Body, Align::Right);
        y += titleH;
        outremondeLigne(ui, n > 0 ? "Choisis un compagnon : emmène-le, ou donne son rôle à celui qui te suit s'il porte un collier." : "Aucun compagnon éclos : fais d'abord éclore un œuf.",
                        {x0, y + lineH * 0.5f}, dfs, inner, ui.theme().textDim);
        y += lineH + gap;

        // Her hatched companions: its portrait, « name · role · level », whether it is along.
        const float colW = (inner - (cols - 1) * gap) / cols;
        const std::string with = i18n::tr("Avec toi"), rests = i18n::tr("Se repose");
        // One column for the states, as wide as the wider; one size for every line, the one its longest needs.
        const float sw = std::max(ui.text().measure(with, FontFace::Body, ui.s(dfs)).x, ui.text().measure(rests, FontFace::Body, ui.s(dfs)).x);
        const float face = rowH - ui.s(10);
        const float room = colW - ui.s(8) - face - ui.s(10) - ui.s(12) - sw - ui.s(12);
        float lfs = dfs;
        std::vector<std::string> lines;
        for (const OutremondeCompanions::Resident& o : list) {
            lines.push_back(c.residentLine(o));
            if (room > ui.s(40)) lfs = std::min(lfs, ui.fitFont(lines.back(), FontFace::Bold, dfs, room, 0.8f));
        }
        for (int i = 0; i < n; ++i) {
            const OutremondeCompanions::Resident& o = list[static_cast<size_t>(i)];
            const Rect r{x0 + static_cast<float>(i / rows) * (colW + gap), y + static_cast<float>(i % rows) * (rowH + rg), colW, rowH};
            const std::string id = "c" + std::to_string(i);
            // Chosen by a press only (the keys cross the other rows on their way to the buttons); the keys then go
            // straight to what is done with the one chosen.
            if (ui.hotspot(id, r) && ouvert()) {
                choix_ = i;
                jump_ = true;
            }
            const bool on = choix_ == i;
            art.panel(r, ui.s(10), (on ? Color{28, 44, 76, 255} : Color{14, 20, 40, 255}).withAlphaF(0.92f));
            if (ui.focused(id)) art.rim(r, ui.s(10), kCyan, std::max(1.0f, ui.s(2)));
            else if (on) art.rim(r, ui.s(10), kOr.withAlphaF(0.7f), std::max(1.0f, ui.s(1.5f)));
            CompanionPose pose = o.pose;
            pose.mood = o.along ? CompanionMood::Happy : CompanionMood::Sleep;
            pose.moodTime = 1.0f + t_;
            const Vec2 at{r.x + ui.s(8) + face * 0.5f, r.y + rowH * 0.5f - face * 0.06f};
            drawCompanion(ui.r(), at, face * 0.62f, pose, t_ + static_cast<float>(i) * 0.9f);
            if (o.collar) c.drawCollar(ui.r(), g_.app.resources(), at, face * 0.62f);  // the one that may change role shows it
            // Its state on the right, measured; its line takes what is left.
            const std::string& state = o.along ? with : rests;
            const float tx = r.x + ui.s(8) + face + ui.s(10);
            outremondeLigne(ui, i18n::keep(state), {r.x + r.w - ui.s(12), r.y + rowH * 0.5f}, dfs, sw + 1.0f, o.along ? ui.theme().success : ui.theme().textDim,
                            FontFace::Body, Align::Right);
            if (room > ui.s(40)) outremondeLigne(ui, lines[static_cast<size_t>(i)], {tx, r.y + rowH * 0.5f}, lfs, room, o.along ? kCyan : ui.theme().text, FontFace::Bold);
        }
        y += rows * rowH + (rows - 1) * rg + gap;

        // The one chosen: what its role does; then the last answer, or why its role cannot be learnt now.
        const OutremondeCompanions::Resident* o = n > 0 ? &list[static_cast<size_t>(choix_)] : nullptr;
        const RoleInfo* info = o ? outremonde::roleInfo(o->role) : nullptr;
        outremondeLigne(ui, o ? c.residentLine(*o) : i18n::tr("Personne à la niche"), {x0, y + nameH * 0.5f}, nfs, inner, o ? ui.theme().text : ui.theme().textDim, FontFace::Bold);
        y += nameH;
        if (info) outremondeLigne(ui, info->text, {x0, y + lineH * 0.5f}, dfs, inner, kCyan);
        y += lineH;
        // The collar's button. The companion along wears none: a collar of the bag is put on it. It wears one: it
        // learns the own role of the one chosen, or — itself chosen — takes its first role back.
        const OutremondeCompanions::Resident* along = nullptr;
        for (const auto& q : list)
            if (q.along) along = &q;
        const outremonde::CompanionsSave& kept = game_.outremondeSaveData().companions;
        const bool put = along && !along->collar;
        const bool back = !put && o && o->along;
        const int rank = o ? outremonde::rangRole(o->own) : -1;
        const Appel may = put ? outremonde::peutEquiper(*w, c.roles(), kept) : o ? outremonde::peutApprendre(*w, c.roles(), kept, rank) : Appel::Personne;
        if (c.answers() != seen_) {
            outremondeLigne(ui, c.answer(), {x0, y + lineH * 0.5f}, dfs, inner, c.answerGood() ? ui.theme().success : ui.theme().warm);
        } else if (put && may == Appel::SansCollier) {
            outremondeLigne(ui, c.answerText(may, along->name), {x0, y + lineH * 0.5f}, dfs, inner, ui.theme().textDim);
        } else if (o && may != Appel::Fait && !(back && may == Appel::DejaCeRole)) {
            outremondeLigne(ui, c.answerText(may, along ? along->name : std::string()), {x0, y + lineH * 0.5f}, dfs, inner, ui.theme().textDim);
        }
        y += lineH + gap;
        const float bw = (inner - 2.0f * gap) / 3.0f;
        const bool take = outremondeBouton(ui, "take", {x0, y, bw, btnH}, "Emmener", o && !o->along, bfs) && ouvert();
        const bool learn = outremondeBouton(ui, "role", {x0 + (bw + gap), y, bw, btnH}, put ? "Mettre le collier" : back ? "Reprendre son rôle" : "Apprendre son rôle",
                                            may == Appel::Fait, bfs) && ouvert();
        const bool shut = outremondeBouton(ui, "close", {x0 + 2.0f * (bw + gap), y, bw, btnH}, "Fermer", true, bfs) && ouvert();
        ui.popId();
        if (jump_) {
            jump_ = false;
            if (o && !o->along) ui.setFocus("omniche/take");
            else if (o && may == Appel::Fait) ui.setFocus("omniche/role");
        }
        if (o && take) game_.outremondeOrder(outremonde::emmener(outremonde::rangEspece(o->species)).pack());
        if (learn) game_.outremondeOrder((put ? outremonde::equiper() : outremonde::apprendre(rank)).pack());
        if (take || learn) g_.uiSound("ui_confirm", 0.6f);
        if (shut || (ouvert() && ui.backPressed())) {
            g_.uiSound("ui_back", 0.6f);
            close();
        }
        ui.end();
    }

private:
    bool ouvert() const { return t_ > kOuverture; }
    void close() {
        if (closed_) return;
        closed_ = true;
        g_.app.popScene();
    }

    GameServices& g_;
    GameScene& game_;
    float t_ = 0.0f;
    bool closed_ = false;
    int choix_ = 0;
    bool jump_ = false;  // a row was pressed: the focus goes to its button
    int seen_ = 0;  // OutremondeCompanions::answers() as the screen opened: only a newer answer shows
};

}  // namespace

std::unique_ptr<Scene> makeOutremondeNiche(GameServices& g, GameScene& game) { return std::make_unique<NicheScene>(g, game); }

}  // namespace cosmic
