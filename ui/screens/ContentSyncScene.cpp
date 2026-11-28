#include "ui/screens/ContentSyncScene.h"

#include <algorithm>

#include "engine/core/I18n.h"
#include "game/GameServices.h"
#include "ui/widgets/CosmicFrame.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace contentsync {

namespace {
constexpr size_t kMaxErrorLines = 4;
}

Layout layout(UIContext& ui, const Texts& t) {
    Layout L;
    const float W = ui.screenW(), H = ui.screenH();
    const float pw = std::min(W - ui.s(64), ui.s(780));
    const float pad = ui.s(30), inner = pw - 2 * pad;
    L.titleSize = ui.fitFont(t.title, FontFace::Bold, 30, inner, 0.6f);
    L.statusSize = ui.fitFont(t.status, FontFace::Body, 20, inner, 0.75f);
    L.statusShown = ui.elide(t.status, FontFace::Body, L.statusSize, inner);
    L.currentSize = ui.fitFont(t.current, FontFace::Body, 17, inner, 0.75f);
    L.currentShown = t.current.empty() ? std::string() : ui.elide(t.current, FontFace::Body, L.currentSize, inner);
    const float infoH = t.info.empty() ? 0.0f : ui.text().measureWrapped(t.info, FontFace::Body, ui.s(L.infoSize), inner).y;
    for (size_t i = 0; i < t.errors.size() && i < kMaxErrorLines; ++i) {
        i18n::Verbatim names(false);
        L.errorLines.push_back(ui.elide(t.errors[i], FontFace::Body, L.errorSize, inner));
    }
    if (t.errors.size() > kMaxErrorLines)
        L.errorLines.push_back(ui.elide("… et " + std::to_string(t.errors.size() - kMaxErrorLines) + " autres", FontFace::Body, L.errorSize, inner));
    const float lineH = ui.s(24);
    float h = pad;
    const float titleH = ui.s(L.titleSize) * 1.3f;
    h += titleH + ui.s(14);
    const float statusH = ui.s(L.statusSize) * 1.35f;
    h += statusH + ui.s(10);
    const float barH = ui.s(18);
    h += barH + ui.s(12);
    const float currentH = L.currentShown.empty() ? 0.0f : ui.s(L.currentSize) * 1.35f;
    if (currentH > 0) h += currentH + ui.s(12);
    if (infoH > 0) h += infoH + ui.s(14);
    const float errorsH = static_cast<float>(L.errorLines.size()) * lineH;
    if (errorsH > 0) h += errorsH + ui.s(14);
    const float buttonH = t.button.empty() ? 0.0f : ui.s(52);
    if (buttonH > 0) h += buttonH;
    h += pad - ui.s(t.button.empty() ? 14 : 0);
    h = std::min(h, H - ui.s(32));
    L.panel = {(W - pw) * 0.5f, (H - h) * 0.5f, pw, h};
    float y = L.panel.y + pad;
    const float x = L.panel.x + pad;
    L.title = {x, y, inner, titleH};
    y += titleH + ui.s(14);
    L.status = {x, y, inner, statusH};
    y += statusH + ui.s(10);
    L.bar = {x, y, inner, barH};
    y += barH + ui.s(12);
    if (currentH > 0) {
        L.current = {x, y, inner, currentH};
        y += currentH + ui.s(12);
    }
    if (infoH > 0) {
        L.info = {x, y, inner, infoH};
        y += infoH + ui.s(14);
    }
    if (errorsH > 0) {
        L.errors = {x, y, inner, errorsH};
        y += errorsH + ui.s(14);
    }
    if (buttonH > 0) {
        L.buttonSize = ui.fitFont(t.button, FontFace::Bold, 18, inner - ui.s(40), 0.7f);
        const float bw = std::min(inner, ui.text().measure(t.button, FontFace::Bold, ui.s(L.buttonSize)).x + ui.s(64));
        L.button = {L.panel.center().x - bw * 0.5f, y, bw, buttonH};
    }
    return L;
}

bool draw(UIContext& ui, const Texts& t) {
    const Layout L = layout(ui, t);
    ui.r().fillRect({0, 0, ui.screenW(), ui.screenH()}, Color{6, 8, 20, 205});
    cframe::panel(ui, L.panel, true, 14);
    ui.label(t.title, {L.title.x, L.title.center().y}, L.titleSize, ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
    ui.label(L.statusShown, {L.status.x, L.status.center().y}, L.statusSize, ui.theme().text, Align::Left, FontFace::Body, VAlign::Middle);
    // The bar: the files done and the bytes of the one under way.
    ui.r().fillRoundedRect(L.bar, L.bar.h * 0.5f, Color{18, 26, 50, 255});
    const float f = std::clamp(t.fraction, 0.0f, 1.0f);
    if (f > 0.0f) {
        Rect fill = L.bar;
        fill.w = std::max(L.bar.h, L.bar.w * f);
        ui.r().fillRoundedRect(fill, L.bar.h * 0.5f, ui.theme().accent.withAlpha(220));
    }
    ui.r().drawRoundedRect(L.bar, L.bar.h * 0.5f, ui.theme().accent.withAlpha(150), ui.s(1.5f));
    if (!L.currentShown.empty()) {
        i18n::Verbatim name;  // an entity's name, as its author wrote it
        ui.label(L.currentShown, {L.current.x, L.current.center().y}, L.currentSize, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
    }
    if (L.info.h > 0) ui.labelWrapped(t.info, {L.info.x, L.info.y}, L.info.w, L.infoSize, ui.theme().textDim);
    for (size_t i = 0; i < L.errorLines.size(); ++i)
        ui.label(L.errorLines[i], {L.errors.x, L.errors.y + ui.s(12) + ui.s(24) * static_cast<float>(i)}, L.errorSize, ui.theme().danger, Align::Left,
                 FontFace::Body, VAlign::Middle);
    if (L.button.w <= 0) return false;
    UIContext::ButtonStyle st;
    st.primary = true;
    st.fontSize = L.buttonSize;
    ui.setFocus("sync/offline");  // its only button: Entrée / A choose it
    ui.pushId("sync");
    const bool clicked = cframe::button(ui, "offline", L.button, t.button, st);
    ui.popId();
    return clicked;
}

}  // namespace contentsync

namespace {

class ContentSyncScene : public Scene {
public:
    explicit ContentSyncScene(GameServices& g) : g_(g) {}
    bool isOverlay() const override { return true; }

    void onEnter() override {
        g_.contentSyncShown = true;
        g_.app.input().stopTextInput(g_.app.window());
    }
    void onExit() override { g_.contentSyncShown = false; }

    void update(float) override {
        if (!g_.enemySync.wantsScreen() && !closing_) {
            closing_ = true;
            g_.app.popScene();
        }
    }

    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        const EnemySync& s = g_.enemySync;
        contentsync::Texts t;
        const bool done = s.state() == EnemySync::State::Finished;
        t.status = done ? std::string("Téléchargement terminé : ") + std::to_string(s.errors().size()) +
                              (s.errors().size() > 1 ? " fichiers refusés" : " fichier refusé")
                        : "Téléchargement des ennemis… " + std::to_string(s.filesDone()) + " / " + std::to_string(s.filesTotal());
        t.current = s.currentName();
        t.fraction = done ? 1.0f : s.fraction();
        if (s.stalled())
            t.info = "Le serveur ne répond plus depuis " + std::to_string(static_cast<int>(s.stalledFor())) +
                     " s. Vous pouvez attendre, ou jouer hors ligne avec les contenus déjà installés : le reste sera téléchargé à la "
                     "prochaine connexion.";
        else if (done)
            t.info = "Les autres contenus sont installés. Ceux-ci ont été refusés (fichier abîmé ou non conforme) : le jeu reste jouable "
                     "sans eux, et ils seront téléchargés de nouveau à la prochaine connexion.";
        else
            t.info = "De nouveaux ennemis ont été publiés sur Cosmic Online. Le jeu les télécharge et les vérifie : il sera jouable dès "
                     "la fin, hors ligne aussi.";
        t.errors = s.errors();
        if (s.offlineAllowed()) t.button = "Jouer hors ligne";
        if (contentsync::draw(ui, t)) {
            g_.uiSound("ui_confirm");
            if (done) g_.enemySync.acknowledge();
            else g_.enemySync.playOffline();
        }
        ui.end();
    }

private:
    GameServices& g_;
    bool closing_ = false;
};

}  // namespace

std::unique_ptr<Scene> makeContentSync(GameServices& g) { return std::make_unique<ContentSyncScene>(g); }

}  // namespace cosmic
