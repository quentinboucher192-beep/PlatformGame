#include "ui/screens/RaidContribScene.h"

#include <algorithm>
#include <memory>

#include "engine/rendering/HudArt.h"
#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/core/Scene.h"
#include "engine/input/InputManager.h"
#include "engine/rendering/Renderer.h"
#include "game/GameServices.h"
#include "game/online/Raids.h"
#include "game/raid/Horloger.h"
#include "ui/online/ContribBoard.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {

constexpr Color kGold{255, 205, 110, 255};
constexpr Color kDim{140, 160, 185, 255};

/// « il y a 12 min », « il y a 1 h 05 », « il y a moins d'une minute ».
std::string agoText(int seconds) {
    if (seconds < 60) return "il y a moins d'une minute";
    const int minutes = seconds / 60;
    if (minutes < 60) return "il y a " + std::to_string(minutes) + " min";
    const int m = minutes % 60;
    return "il y a " + std::to_string(minutes / 60) + " h " + (m < 10 ? "0" : "") + std::to_string(m);
}

class RaidContribScene : public Scene {
public:
    RaidContribScene(GameServices& g, RaidContribSetup s) : g_(g), setup_(std::move(s)) {}

    void onEnter() override {
        g_.ui.setFocus("contribscene/" + std::string(contribboard::kStripId));
        if (!setup_.eventId.empty()) fetch();
    }

    void update(float dt) override {
        clock_ += dt;
        if (!setup_.eventId.empty() && !busy_ && clock_ >= nextFetch_) fetch();
    }

    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        HudArt art(ui.r(), ui.app().resources());
        ui.inputEnabled = g_.app.topScene() == this && !leaving_;
        const float W = ui.screenW(), H = ui.screenH();
        art.flat({0, 0, W, H}, 0.0f, Color{4, 6, 14, 255});
        ui.pushId("contribscene");
        const float pad = ui.s(24);
        const Rect panel{pad, pad, W - 2.0f * pad, H - 2.0f * pad};
        art.panel(panel, ui.s(14), Color{10, 16, 34, 255});
        art.rim(panel, ui.s(14), Color{94, 224, 255, 60}, std::max(1.0f, ui.s(1.5f)));
        const float ip = ui.s(20);
        const float titleH = ui.s(36), bh = ui.s(44);
        const Rect title{panel.x + ip, panel.y + ip * 0.6f, panel.w - 2.0f * ip, titleH};
        const Rect back{panel.x + ip, panel.bottom() - ip * 0.6f - bh, std::min(ui.s(220), panel.w * 0.3f), bh};
        const Rect keys{back.right() + ui.s(16), back.y, panel.right() - ip - back.right() - ui.s(16), bh};
        const Rect area{panel.x + ip, title.bottom() + ui.s(8), panel.w - 2.0f * ip, back.y - ui.s(10) - title.bottom() - ui.s(8)};
        const std::string t = setup_.raid == "horloger" ? "CONTRIBUTIONS · L'HORLOGER" : "CONTRIBUTIONS · ASTERION";
        ui.label(ui.elide(t, FontFace::Bold, 26, title.w), {title.x, title.center().y}, 26, kGold, Align::Left, FontFace::Bold, VAlign::Middle);
        contribboard::Nav nav;
        nav.stop = [](const std::string&, bool) {};  // the screen's own navigation (↑ ↓ between its widgets)
        nav.step = [this](const std::string& id) {
            UIContext& u = g_.ui;
            if (!u.acceptsInput() || !u.focused(id)) return 0;
            InputManager& in = g_.app.input();
            const int step = in.menuPressed(Action::MenuRight) ? 1 : in.menuPressed(Action::MenuLeft) ? -1 : 0;
            if (step != 0) u.consumeNavigation(true, false);  // ← → change the choice, never the focus
            return step;
        };
        contribboard::draw(g_, area, model(), view_, nav, ui.time());
        UIContext::ButtonStyle bs;
        bs.fontSize = ui.fitFont("Retour", FontFace::Bold, 18, back.w - ui.s(16));
        if (ui.button("back", back, "Retour", bs)) leave();
        ui.label(ui.elide("Haut / Bas : choisir · Gauche / Droite : changer le groupe, le tri ou le boss · Échap / B : retour", FontFace::Body, 14, keys.w), {keys.x, keys.center().y}, 14,
                 kDim, Align::Left, FontFace::Body, VAlign::Middle);
        ui.popId();
        ui.end();
        if (ui.inputEnabled && ui.backPressed()) leave();
    }

    /// The model: the server's answer (online) or the session's Dôme (the local test).
    contribboard::Model model() const {
        contribboard::Model m = contribboard::base(setup_.raid);
        if (setup_.eventId.empty()) {
            if (setup_.raid == "horloger")
                if (const raid::Horloger* h = raid::Horloger::builtin()) contribboard::fromDome(m, raid::localDome(*h, raid::localMasks()));
            m.source = "Test local : les numéros des joueurs se lisent dans la pause d'un monde (rien n'est envoyé au serveur).";
            m.missing = "Test local : les mondes et leurs gardiens de cette session, sans chiffres de joueurs ici.";
            return m;
        }
        contribboard::addServer(m, board_, board_.myGroup, std::string(), agoText);
        m.source = "Chiffres validés par le serveur (la majorité de chaque groupe), les groupes de votre clan.";
        if (!board_.valid) m.missing = error_.empty() ? std::string("En attente du serveur.") : error_;
        return m;
    }

private:
    void fetch() {
        busy_ = true;
        nextFetch_ = clock_ + 10.0f;
        g_.online.get("/api/v1/raids/events/" + setup_.eventId + "/contributions", OnlineService::guard(life_, [this](const ApiResult& r) {
                          busy_ = false;
                          if (r.ok) {
                              board_ = raids::parseBoard(r.data);
                              error_.clear();
                          } else {
                              error_ = r.networkFailure() ? std::string("Serveur injoignable pour l'instant.") : r.message;
                          }
                      }),
                      false);
    }

    void leave() {
        if (leaving_) return;
        leaving_ = true;
        g_.app.popScene();
    }

    GameServices& g_;
    RaidContribSetup setup_;
    contribboard::View view_;
    raids::Board board_;
    std::string error_;
    float clock_ = 0.0f, nextFetch_ = 0.0f;
    bool busy_ = false, leaving_ = false;
    std::shared_ptr<int> life_ = std::make_shared<int>(0);
};

}  // namespace

std::unique_ptr<Scene> makeRaidContributions(GameServices& g, RaidContribSetup setup) { return std::make_unique<RaidContribScene>(g, std::move(setup)); }

}  // namespace cosmic
