// §43 (docs/RAIDS.md, the user's wish: « après le combat après les films, ça nous remet automatiquement à l'écran
// d'accueil, là tu les fais attendre à l'infini dans le jeu »): the end of a raid for every one of its players — in an
// instance, spectating (a group wiped or finished), a late joiner, one who skipped a film, one who comes back after the
// end. After the films of the end (the victory and « Le Balancier », or « Encore un tour » at a defeat), this short
// screen says how the raid ended (the server's outcome, or the simulation's in a test), offers its results (« Résultats
// du raid », the server's validated tables) and counts down kSeconds, then goes to the home screen (the main menu) by
// itself; « Continuer » goes at once. A test goes back where it was launched (ADMINISTRATION › Raids, or where an invited
// player answered). Never a wait with nothing happening. Every text measured (fit, wrap), keyboard, gamepad and mouse.

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "engine/rendering/Renderer.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "game/GameServices.h"
#include "game/online/Raids.h"
#include "ui/online/RaidWidgets.h"
#include "ui/screens/MenuBackground.h"
#include "ui/screens/Navigation.h"

namespace cosmic {

namespace {

using namespace raidui;

class RaidEndScene : public Scene {
public:
    RaidEndScene(GameServices& g, RaidEndInfo info) : g_(g), info_(std::move(info)) {}
    int announcementMoment() const override { return 2; }  // 2.170: the raid over (its countdown waits under it)

    void onEnter() override {
        bg_.init(g_);
        g_.ui.setFocus("raidend/continue");
        left_ = static_cast<float>(kRaidEndSeconds);
    }
    void onResume() override {
        // Back from the results: the countdown goes on, with time enough to choose.
        left_ = std::max(left_, 10.0f);
        g_.ui.setFocus("raidend/continue");
    }

    void update(float dt) override {
        bg_.update(dt);
        if (done_ || g_.app.topScene() != this || g_.app.transitioning()) return;
        left_ -= dt;
        if (left_ <= 0.0f) go();
    }

    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        HudArt art(ui.r(), ui.app().resources());
        bg_.render(g_, 0.6f);
        ui.dim(Color{8, 10, 26, 170});
        ui.inputEnabled = g_.app.topScene() == this && !done_;
        ui.pushId("raidend");
        const bool victory = info_.outcome == "victoire";
        const Color accent = victory ? kGold : Color{255, 120, 120, 255};
        const float W = ui.screenW(), H = ui.screenH();
        const float pw = std::min(ui.s(680), W - ui.s(32)), pad = ui.s(28), iw = pw - pad * 2;
        // Measured first, then placed one after the other: the title, the outcome, its lines, the countdown, the buttons.
        const std::string title = info_.test ? (victory ? "FIN DU TEST : VICTOIRE" : "FIN DU TEST : DÉFAITE") : (victory ? "VICTOIRE" : "DÉFAITE");
        std::vector<std::vector<std::string>> lines;
        float linesH = 0.0f;
        for (const std::string& l : info_.lines) {
            lines.push_back(wrap(ui, l, FontFace::Body, 16, iw, 3));
            linesH += static_cast<float>(lines.back().size()) * ui.s(22) + ui.s(6);
        }
        const bool results = !info_.test && !info_.eventId.empty();
        const float bh = ui.s(54), gap = ui.s(12);
        const float ph = std::min(H - ui.s(32), pad + ui.s(48) + ui.s(36) + ui.s(10) + linesH + ui.s(34) + ui.s(14) + bh + pad);
        const Rect panel{(W - pw) * 0.5f, (H - ph) * 0.5f, pw, ph};
        art.panel(panel, ui.s(18), Color{16, 22, 46, 250});
        art.rim(panel, ui.s(18), accent.withAlpha(180), std::max(1.0f, ui.s(1.6f)));
        float y = panel.y + pad;
        fit(ui, title, {panel.center().x, y + ui.s(22)}, 32, iw, accent, FontFace::Bold, Align::Center);
        y += ui.s(48);
        fit(ui, raids::outcomeText(info_.outcome), {panel.center().x, y + ui.s(16)}, 20, iw, kText, FontFace::Bold, Align::Center);
        y += ui.s(36) + ui.s(10);
        for (const auto& l : lines) {
            const float h = static_cast<float>(l.size()) * ui.s(22);
            if (y + h > panel.bottom() - pad - bh - ui.s(48)) break;  // no room left: never over the buttons
            y += drawLines(ui, l, {panel.x + pad, y}, 16, ui.s(22), kDim) + ui.s(6);
        }
        // The countdown, said in full (where it goes, in how long).
        const int secs = std::max(0, static_cast<int>(std::ceil(left_)));
        const std::string count = info_.test ? "Retour à l'administration dans " + std::to_string(secs) + " s"
                                             : "Retour à l'accueil dans " + std::to_string(secs) + " s";
        const float cy = panel.bottom() - pad - bh - ui.s(14) - ui.s(18);
        fit(ui, count, {panel.center().x, cy}, 16, iw, kGold, FontFace::Bold, Align::Center);
        const float by = panel.bottom() - pad - bh;
        const float bw = results ? (iw - gap) * 0.5f : iw;
        UIContext::ButtonStyle bs;
        if (results) {
            bs.fontSize = ui.fitFont("Résultats du raid", FontFace::Bold, 20, bw - ui.s(24));
            if (ui.button("results", {panel.x + pad, by, bw, bh}, "Résultats du raid", bs)) g_.app.pushScene(makeRaidResults(g_, info_.eventId));
        }
        UIContext::ButtonStyle cs;
        cs.primary = true;
        cs.fontSize = ui.fitFont("Continuer", FontFace::Bold, 20, bw - ui.s(24));
        bool go = ui.button("continue", {panel.right() - pad - bw, by, bw, bh}, "Continuer", cs);
        go = go || (ui.inputEnabled && ui.backPressed());  // Échap / B: the same as « Continuer »
        ui.popId();
        ui.end();
        if (go) this->go();
    }

private:
    void go() {
        if (done_) return;
        done_ = true;
        if (info_.test) {
            g_.app.popScene();  // this screen, then the test's own way back (its relay ended, its scene left)
            if (info_.back) info_.back();
            return;
        }
        g_.app.switchScene(makeMainMenu(g_), 0.4f);
    }

    GameServices& g_;
    RaidEndInfo info_;
    MenuBackground bg_;
    float left_ = 0.0f;
    bool done_ = false;
};

}  // namespace

std::unique_ptr<Scene> makeRaidEnd(GameServices& g, RaidEndInfo info) { return std::make_unique<RaidEndScene>(g, std::move(info)); }

}  // namespace cosmic
