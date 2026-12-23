// 2.113: the redesigned pause menu (ui/screens/PauseMenu.h, the approved mockup) in each mode — the campaign, a section
// training (Invincible allowed, ghosts), a team online, a raid — at 1280 x 720 and 1920 x 1080, in French and in English:
// no text over another, out of its plate or its row, out of the panel or of the window; nothing left in French in English;
// every tab reached with the keyboard (Q / E) and with the gamepad's buttons (LB / RB); REPRENDRE focused when it opens,
// ↑ ↓ through the actions then the tab's rows; QUITTER confirmed in place where the game asks (Échap cancels first).
// Then the bug of 2.111: « Afficher les fantômes » unticked was forgotten (the ghosts chosen before a run showed anyway).

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/core/Json.h"
#include "game/GameServices.h"
#include "game/coop/CoopLink.h"
#include "game/online/HttpTransport.h"
#include "game/online/OnlineService.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "saves/Settings.h"
#include "tests/TestFramework.h"
#include "ui/screens/CoopGameScene.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/PauseLayout.h"
#include "ui/screens/PauseMenu.h"
#include "ui/screens/PauseScene.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;
namespace fs = std::filesystem;

namespace {

void key(SDL_Scancode sc, SDL_Keycode k) {
    SDL_Event down{};
    down.type = SDL_EVENT_KEY_DOWN;
    down.key.scancode = sc;
    down.key.key = k;
    down.key.down = true;
    SDL_PushEvent(&down);
    SDL_Event up = down;
    up.type = SDL_EVENT_KEY_UP;
    up.key.down = false;
    SDL_PushEvent(&up);
}

void pad(SDL_GamepadButton b) {
    SDL_Event down{};
    down.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    down.gbutton.button = static_cast<Uint8>(b);
    down.gbutton.down = true;
    SDL_PushEvent(&down);
    SDL_Event up = down;
    up.type = SDL_EVENT_GAMEPAD_BUTTON_UP;
    up.gbutton.down = false;
    SDL_PushEvent(&up);
}

bool within(const Rect& r, const Rect& box, float tol = 0.5f) {
    return r.x >= box.x - tol && r.y >= box.y - tol && r.right() <= box.right() + tol && r.bottom() <= box.bottom() + tol;
}
bool overlap(const Rect& a, const Rect& b) { return a.x < b.right() - 0.5f && b.x < a.right() - 0.5f && a.y < b.bottom() - 0.5f && b.y < a.bottom() - 0.5f; }

/// What a text's letters cover: its box without the font's line spacing above and below.
Rect ink(const Rect& r) { return {r.x + 0.5f, r.y + r.h * 0.12f, std::max(0.0f, r.w - 1.0f), r.h * 0.76f}; }

/// A server that knows one administrator (a training's « Invincible (admin) »), and refuses the rest.
class AdminServer final : public IHttpTransport {
public:
    HttpResponse perform(const HttpRequest& rq) override {
        const size_t api = rq.url.find("/api/");
        const std::string path = api == std::string::npos ? rq.url : rq.url.substr(api);
        if (path == "/api/v1/auth/login")
            return reply(200, {{"ok", true},
                               {"data",
                                {{"player", {{"id", "00000000-0000-4000-8000-000000000001"}, {"username", "Nova"}, {"country_code", "FR"}, {"role", "admin"}}},
                                 {"session", {{"access_token", "access-token-000000000000000000"}, {"access_expires_at", "2099-01-01T00:00:00.000Z"},
                                              {"refresh_token", "refresh-token-00000000000000000"}, {"refresh_expires_at", "2099-02-01T00:00:00.000Z"}}}}},
                               {"request_id", "t"}});
        return reply(404, {{"ok", false}, {"error", {{"code", "NOT_FOUND"}, {"message", "NOT_FOUND"}}}, {"request_id", "t"}});
    }
    const char* name() const override { return "fake"; }

private:
    static HttpResponse reply(int status, const Json& body) {
        HttpResponse r;
        r.status = status;
        r.body = body.dump();
        r.headers["content-type"] = "application/json";
        return r;
    }
};

/// A headless game at `w` x `h` in `lang`, the texts drawn recorded (their order, their box).
struct Rig {
    struct Drawn {
        std::string text;
        Rect box, clip;
        uint64_t index = 0;
    };
    Application app;
    std::unique_ptr<GameServices> g;
    std::vector<Drawn> drawn;
    Rig(int w, int h, Language lang) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        AppConfig cfg;
        cfg.headless = true;
        cfg.width = w;
        cfg.height = h;
        cfg.vsync = false;
        app.init(cfg);
        app.headlessDt = 1.0f / 30.0f;
        g = std::make_unique<GameServices>(app);
        g->loadAll();
        app.onSceneRender = [this](bool covered) { g->ui.sceneInput = !covered; };
        g->progression.tutorial = "finished";
        g->settings.gameplay.attractTrailer = false;
        g->progression.asterionFilmSeen = true;
        g->settings.language = i18n::code(lang);
        g->applySettings();
        TextRenderer& t = app.text();
        t.setListener([this, &t](std::string_view s, const Rect& box, const Rect& clip) {
            if (drawn.size() > 20000) drawn.erase(drawn.begin(), drawn.begin() + 10000);
            drawn.push_back({std::string(s), box, clip, t.drawCount()});
        });
    }
    ~Rig() {
        // The next tests start from the usual settings, whatever a check stopped here.
        g->settings.ghosts.enabled = true;
        g->settings.gameplay.focusMode = false;
        g->settings.language = i18n::code(Language::French);  // (a rig in English left the saved game in English)
        g->saveSettings();
        app.text().setListener(nullptr);
        g->online.shutdown();
        app.shutdown();
        app.onSceneRender = nullptr;
        i18n::setLanguage(Language::French);
    }
    void press(SDL_Scancode sc, SDL_Keycode k, int frames = 3) {
        key(sc, k);
        app.runFrames(frames);
    }
    void button(SDL_GamepadButton b, int frames = 3) {
        pad(b);
        app.runFrames(frames);
    }
    /// Logged in as an administrator (a fake server): « Invincible (admin) » in a training run.
    bool admin() {
        g->online.shutdown();
        const fs::path dir = fs::temp_directory_path() / ("cosmic_pause_admin_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        g->online.init(OnlineSettings{}, "http://127.0.0.1:9", std::make_unique<AdminServer>(), dir);
        bool done = false;
        g->online.login("Nova", "good password", true, [&](const ApiResult&) { done = true; });
        for (int i = 0; i < 300 && !(done && g->online.isAdmin()); ++i) {
            g->online.update(0.02f);
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return g->online.isAdmin();
    }
    /// The texts the pause drew last.
    std::vector<Drawn> pauseTexts() const {
        std::vector<Drawn> out;
        const PauseMenu* m = PauseMenu::drawnLast();
        if (!m) return out;
        const auto [from, to] = m->textRange();
        for (const Drawn& d : drawn)
            if (d.index > from && d.index <= to) out.push_back(d);
        return out;
    }
};

/// The pause drawn last: every text inside the window and the panel (or its banner), none over another nor over « PAUSE »
/// or the chip, each text of a plate or a row inside it (a focused plate slides right: its room counted).
int checkPause(Rig& rig, const std::string& scope, const std::string& what) {
    UIContext& ui = rig.g->ui;
    const PauseMenu* m = PauseMenu::drawnLast();
    CHECK(m != nullptr);
    if (!m) return 0;
    const PauseMenuLayout& L = m->layout();
    const float W = ui.screenW(), H = ui.screenH();
    const std::vector<Rig::Drawn> texts = rig.pauseTexts();
    CHECK(!texts.empty());
    int problems = 0;
    auto fail = [&](const std::string& why) {
        if (++problems <= 8) std::fprintf(stderr, "  pause %s at %.0fx%.0f (%s): %s\n", what.c_str(), W, H, i18n::code(i18n::language()), why.c_str());
    };
    std::vector<Rect> boxes;
    for (const Rig::Drawn& d : texts) {
        Rect b = ink(d.box);
        if (!d.clip.empty()) {
            if (!d.clip.intersects(b)) continue;
            b = d.clip.intersection(b);
        }
        if (!within(b, {0, 0, W, H})) fail("« " + d.text + " » out of the window");
        if (!within(b, L.panel) && !(L.banner.w > 0.0f && within(b, L.banner))) fail("« " + d.text + " » out of the panel");
        boxes.push_back(b);
    }
    for (size_t i = 0; i < boxes.size(); ++i) {
        if (overlap(boxes[i], m->titleBox())) fail("« " + texts[i].text + " » over PAUSE");
        if (m->chipBox().w > 0.0f && overlap(boxes[i], m->chipBox()) && !within(boxes[i], m->chipBox(), 1.0f)) fail("« " + texts[i].text + " » over the chip");
        for (size_t k = i + 1; k < boxes.size(); ++k)
            if (overlap(boxes[i], boxes[k])) fail("« " + texts[i].text + " » over « " + texts[k].text + " »");
    }
    if (m->chipBox().w > 0.0f && overlap(m->titleBox(), m->chipBox())) fail("the chip over PAUSE");
    // Each plate's and each row's texts inside it.
    for (const std::string& id : m->stopIds()) {
        Rect r;
        if (!ui.navigableRect(scope + "/" + id, r)) {
            fail("no stop " + id);
            continue;
        }
        if (!within(r, L.panel)) fail(id + " out of the panel");
        const Rect room{r.x - 1.0f, r.y - 1.0f, r.w + 26.0f * ui.scale() + 2.0f, r.h + 2.0f};
        for (const Rect& b : boxes)
            if (r.contains(b.center()) && !within(b, room)) fail("a text out of " + id);
    }
    CHECK(problems == 0);
    return problems;
}

/// No text of the pause left in French (the audit on since the rig started in English).
void checkEnglish(Rig& rig, std::set<std::string>& shown) {
    for (const Rig::Drawn& d : rig.pauseTexts()) shown.insert(d.text);
}
/// `names`: players' names (proper names, the same in both languages; the HUD under the pause draws them too).
void auditEnglish(const std::set<std::string>& shown, const std::string& what, const std::set<std::string>& names = {}) {
    int wrong = 0;
    for (const i18n::AuditFinding& f : i18n::auditFindings())
        if (shown.count(f.shown) && !names.count(f.text)) {
            if (++wrong <= 12) std::fprintf(stderr, "  pause %s: [%s] %s -> %s\n", what.c_str(), f.reason.c_str(), f.text.c_str(), f.shown.c_str());
        }
    CHECK(wrong == 0);
}

/// Every tab drawn and checked: E (the keyboard) from the first one around to it, then RB / LB (the gamepad's buttons).
void everyTab(Rig& rig, const std::string& scope, const std::string& what, int tabs, std::set<std::string>* english) {
    const PauseMenu* m = PauseMenu::drawnLast();
    CHECK(m && m->tab() == 0);
    for (int t = 0; t < tabs; ++t) {
        rig.app.runFrames(12);  // the plates slid in
        CHECK(PauseMenu::drawnLast() && PauseMenu::drawnLast()->tab() == t);
        checkPause(rig, scope, what + " tab " + std::to_string(t));
        if (english) checkEnglish(rig, *english);
        rig.press(SDL_SCANCODE_E, SDLK_E);
    }
    CHECK(PauseMenu::drawnLast()->tab() == 0);  // around
    rig.button(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
    CHECK(PauseMenu::drawnLast()->tab() == 1 % tabs);
    rig.button(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
    CHECK(PauseMenu::drawnLast()->tab() == 0);
    rig.press(SDL_SCANCODE_Q, SDLK_Q);
    CHECK(PauseMenu::drawnLast()->tab() == tabs - 1);
    rig.press(SDL_SCANCODE_E, SDLK_E);
    CHECK(PauseMenu::drawnLast()->tab() == 0);
}

/// ↓ goes through every stop in order (the actions, then the tab's rows), around; ↑ back.
void walk(Rig& rig, const std::string& scope) {
    UIContext& ui = rig.g->ui;
    const std::vector<std::string> stops = PauseMenu::drawnLast()->stopIds();
    CHECK(stops.size() >= 2);
    CHECK(ui.focused(scope + "/resume"));
    for (size_t i = 1; i <= stops.size(); ++i) {
        rig.press(SDL_SCANCODE_DOWN, SDLK_DOWN);
        CHECK(ui.focused(scope + "/" + stops[i % stops.size()]));
    }
    rig.button(SDL_GAMEPAD_BUTTON_DPAD_UP);
    CHECK(ui.focused(scope + "/" + stops.back()));
    rig.press(SDL_SCANCODE_DOWN, SDLK_DOWN);
    CHECK(ui.focused(scope + "/resume"));
}

GhostEntry tasGhost() {
    GhostEntry e;
    e.file = fs::absolute("data/tas/sylvanox_01/ANY_PERCENT.cprz");
    e.meta.source = "file";
    e.meta.label = "Nova";
    e.meta.levelId = "sylvanox_01";
    return e;
}

/// A section training of sylvanox_01, from its start to its first checkpoint, `ghosts` chosen before it.
std::unique_ptr<Scene> training(GameServices& g, bool ghosts) {
    auto level = g.content.loadLevel("sylvanox_01");
    std::string firstCp;
    float firstX = 1e9f;
    Vec2 start;
    for (const LevelObject& o : level->objects) {
        if (o.type == "checkpoint" && o.rect.x < firstX) {
            firstX = o.rect.x;
            firstCp = o.id;
        }
        if (o.type == "player_start") start = o.rect.bottomCenter();
    }
    PlayOptions o;
    o.training = true;
    o.spawn = start;
    o.trainingEnd = firstCp;
    if (ghosts) {
        o.ghostsChosen = true;
        o.ghosts = {tasGhost()};
    }
    return makeGameScene(g, "sylvanox_01", o);
}

/// The menu with everything at once (tests): the gap to the record, a long level name, the longest chip, a choice on
/// RECOMMENCER, an armed-able QUITTER with the longest label, chips, the route, a section, every kind of row, players.
class FullPause final : public Scene {
public:
    explicit FullPause(GameServices& g) : g_(g) {}
    void onEnter() override {
        g_.ui.pushId("full");
        menu_.open(g_.ui, 0.0f);
        g_.ui.popId();
    }
    void update(float dt) override { t_ += dt; }
    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, 1.0f / 30.0f);
        PauseMenu::Spec spec;
        spec.header.chip = "Entraînement · non classé";
        spec.header.chipColor = Color{255, 180, 74, 255};
        spec.header.level = "Les Ruines Suspendues";
        spec.header.clock = "12:47.32";
        spec.header.hasDelta = true;
        spec.header.delta = -0.84f;
        spec.tabs = {"\x1F" "onglet|Partie", "Carte", "Réglages"};
        spec.restart = true;
        ui.pushId("full");
        menu_.begin(ui, g_.app.input(), spec, t_, 1.0f / 30.0f, cstyle::Motion{});
        menu_.resume("Le chrono repart où il s'est arrêté");
        menu_.restart("", {"Segment", "Startpos"}, choice_);
        menu_.quit("Passer le didacticiel", "Confirmer : passer le didacticiel", "Il ne sera plus proposé");
        // 0305: an invitation waiting (its second line: what, then who — a player's name).
        if (invitation && menu_.invitation("Invitations reçues (2)", i18n::keep(i18n::tr("Test de L'Horloger") + " · Capitaine_Nebuleuse")))
            invitationChosen = true;
        if (menu_.tab() == 0) {
            menu_.reserveRows(2, menu_.sectionHeight() + menu_.layout().blockGap);
            menu_.chips({{3, Color::white(), "28/30", "éclats"}, {5, Color::white(), "12", "morts"}, {7, Color::white(), "140", "ennemis vaincus"},
                         {0, Color::white(), "2/3", "vies"}, {6, Color::white(), "1:02.75", "meilleur"}});
            menu_.route({{0.18f, 0.2f, 0.39f, 0.62f, 0.64f, 0.84f}, 3, 0.46f});
            menu_.section("Succès suivis", "2 / 5", "trackedit", "Suivre un succès", "pause.tracked_achievements");
            menu_.members({{"Lyra", Color{94, 224, 255, 255}, "vous", false, 3, 5, false},
                           {"Kael", Color{190, 150, 255, 255}, "à 18 m de vous", false, 0, 5, true}});
            menu_.row({"guide", "Guide des pouvoirs", "Chaque pouvoir expliqué, avec sa démonstration", "achievements", Color{190, 150, 255, 255}});
            bool hud = false;
            menu_.switchRow({"focus", "Mode concentré", "HUD réduit à l'essentiel · → pour le personnaliser", "stats", Color{94, 224, 255, 255}}, true,
                            false, &hud);
        } else {
            menu_.reserveRows(1);
            menu_.text("La partie continue : les autres réglages s'ouvrent depuis le menu principal, après la partie.", 2);
            menu_.switchRow({"invincible", "Invincible (admin)", "Aucun dégât, une chute ramène au sol", "admin", Color{110, 225, 150, 255}}, true, true);
        }
        menu_.end();
        ui.popId();
        ui.end();
    }

    bool invitation = false, invitationChosen = false;  // 0305: « Invitation reçue »

private:
    GameServices& g_;
    PauseMenu menu_;
    float t_ = 0.0f;
    int choice_ = 1;
};

}  // namespace

TEST_CASE("pause menu (2.113): everything at once — the gap, the choice, every block — nothing over anything") {
    for (auto [w, h] : {std::pair{1280, 720}, std::pair{1920, 1080}, std::pair{1024, 768}})
        for (Language lang : {Language::French, Language::English}) {
            Rig rig(w, h, lang);
            if (lang == Language::English) i18n::startAudit();
            rig.app.pushScene(std::make_unique<FullPause>(*rig.g));
            rig.app.runFrames(12);
            std::set<std::string> english;
            checkPause(rig, "full", "everything");
            if (lang == Language::English) checkEnglish(rig, english);
            // The gap is drawn, the choice too.
            bool gap = false, choice = false;
            for (const Rig::Drawn& d : rig.pauseTexts()) {
                gap = gap || d.text.find("0.84") != std::string::npos;
                choice = choice || d.text == "Startpos" || d.text == "StartPos";
            }
            CHECK(gap && choice);
            // QUITTER armed: its longest label.
            rig.g->ui.setFocus("full/quit");
            rig.app.runFrames(2);
            rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN, 4);
            CHECK(PauseMenu::drawnLast()->armed());
            checkPause(rig, "full", "everything armed");
            rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 4);
            CHECK(!PauseMenu::drawnLast()->armed());
            // The other tab: a text block, the switch with « NON CLASSÉ ».
            rig.press(SDL_SCANCODE_E, SDLK_E, 4);
            checkPause(rig, "full", "everything tab 1");
            if (lang == Language::English) {
                checkEnglish(rig, english);
                auditEnglish(english, "everything");
                i18n::stopAudit();
            }
        }
}

TEST_CASE("pause menu (0305): « Invitation reçue » — above QUITTER after the other actions, reached with ↓, nothing over anything") {
    for (auto [w, h] : {std::pair{1280, 720}, std::pair{1920, 1080}, std::pair{1024, 768}, std::pair{1280, 600}})
        for (Language lang : {Language::French, Language::English}) {
            Rig rig(w, h, lang);
            if (lang == Language::English) i18n::startAudit();
            auto scene = std::make_unique<FullPause>(*rig.g);
            FullPause* pause = scene.get();
            pause->invitation = true;
            rig.app.pushScene(std::move(scene));
            rig.app.runFrames(12);
            std::set<std::string> english;
            checkPause(rig, "full", "invitation");
            if (lang == Language::English) checkEnglish(rig, english);
            // Its place: after REPRENDRE and RECOMMENCER (its choice), before QUITTER (apart, at the bottom of the column).
            const PauseMenu* m = PauseMenu::drawnLast();
            CHECK(m != nullptr);
            if (!m) continue;
            const std::vector<std::string> stops = m->stopIds();
            auto at = [&](const std::string& id) { return std::find(stops.begin(), stops.end(), id) - stops.begin(); };
            CHECK(at("invitation") < static_cast<long>(stops.size()));
            CHECK(at("restart") < at("invitation") && at("invitation") < at("quit"));
            Rect inv, quit, restart;
            CHECK(rig.g->ui.navigableRect("full/invitation", inv) && rig.g->ui.navigableRect("full/quit", quit) &&
                  rig.g->ui.navigableRect("full/restart", restart));
            CHECK(inv.y >= restart.bottom() - 0.5f && inv.bottom() <= quit.y + 0.5f);
            CHECK(within(inv, m->layout().actions));
            // ↓ from RECOMMENCER reaches it, Entrée chooses it.
            rig.g->ui.setFocus("full/restart");
            rig.app.runFrames(2);
            rig.press(SDL_SCANCODE_DOWN, SDLK_DOWN, 3);
            CHECK(rig.g->ui.focused("full/invitation"));
            rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN, 3);
            CHECK(pause->invitationChosen);
            if (lang == Language::English) {
                auditEnglish(english, "invitation", {"Capitaine_Nebuleuse"});
                i18n::stopAudit();
            }
        }
}

TEST_CASE("pause menu (2.113): the frame is measured — inside the window, its bands apart, the actions in their column") {
    for (auto [w, h] : {std::pair{1280.0f, 720.0f}, std::pair{1920.0f, 1080.0f}, std::pair{1920.0f, 1200.0f}, std::pair{2560.0f, 1080.0f},
                        std::pair{1024.0f, 768.0f}, std::pair{800.0f, 600.0f}, std::pair{1280.0f, 600.0f}})
        for (bool banner : {false, true}) {
            const float scale = std::max(0.5f, std::min(w / 1920.0f, h / 1080.0f));
            const PauseMenuLayout L = pauseMenuLayout(w, h, scale, banner);
            const Rect screen{0, 0, w, h};
            CHECK(within(L.panel, screen));
            CHECK(L.banner.empty() != banner);
            if (banner) {
                CHECK(within(L.banner, screen));
                CHECK(!overlap(L.banner, L.panel));
            }
            for (const Rect& r : {L.header, L.footer, L.actions, L.side, L.tabs, L.content}) CHECK(within(r, L.panel));
            for (const Rect& r : {L.actions, L.side}) {
                CHECK(!overlap(r, L.header));
                CHECK(!overlap(r, L.footer));
            }
            CHECK(!overlap(L.actions, L.side));
            CHECK(!overlap(L.tabs, L.content));
            CHECK(within(L.tabs, L.side) && within(L.content, L.side));
            // REPRENDRE, RECOMMENCER with its choice, QUITTER at the bottom: in their column.
            CHECK(L.actionsHeight(true, true) <= L.actions.h);
            CHECK(L.content.h >= 4.0f * L.rowH);
            CHECK(L.resumeH > L.plateH && L.choiceH > L.plateH);
            // The comfortable sizes whenever the window has the room of the mockup (16:9 and taller).
            if (h / scale >= 1080.0f - 0.5f) CHECK(L.k < 0.001f);
        }
    // The mockup at 1280 x 720: its panel (1040 x 608, at 120 / 56), its column (300), times the window's scale.
    const PauseMenuLayout M = pauseMenuLayout(1280.0f, 720.0f, 1280.0f / 1920.0f, false);
    CHECK(std::abs(M.panel.w - 1040.0f) < 1.0f && std::abs(M.panel.h - 608.0f) < 1.0f);
    CHECK(std::abs(M.panel.x - 120.0f) < 1.0f && std::abs(M.panel.y - 56.0f) < 1.0f);
    CHECK(std::abs(M.actions.w - 300.0f) < 1.0f);
    // A very short window (the UI scale never under 0.5): the tightest bands, the panel and
    // its banner inside it all the same, the actions still in their column (720 reference pixels high).
    const PauseMenuLayout S = pauseMenuLayout(1280.0f, 360.0f, 0.5f, true);
    CHECK(S.k > 0.99f);
    CHECK(S.banner.y >= 0.0f && S.panel.bottom() <= 360.0f);
    CHECK(S.actionsHeight(true, true) <= S.actions.h);
}

TEST_CASE("pause menu (2.113): « Succès suivis » fits what the tab leaves, never more") {
    // Room for everything: each with its description.
    PauseTrackedFit f = pauseTrackedFit(5, true, 2000.0f, 1.0f);
    CHECK(f.description && f.rows == 5 && !f.more);
    CHECK(f.height <= 2000.0f);
    // Less room: no description; still less: the rows that fit, the others counted on a line.
    for (float room : {500.0f, 300.0f, 200.0f, 120.0f}) {
        f = pauseTrackedFit(5, true, room, 1.0f);
        CHECK(f.height <= room + 0.01f);
        if (room < 500.0f) CHECK(!f.description);
    }
    f = pauseTrackedFit(5, false, 200.0f, 1.0f);
    CHECK(f.more && f.rows < 5);
    // None followed: the title line and the invitation.
    f = pauseTrackedFit(0, false, 500.0f, 1.0f);
    CHECK(f.rows == 0 && f.height == f.headerH + f.emptyH);
    // Never more than the five places.
    CHECK(pauseTrackedFit(9, false, 5000.0f, 1.0f).rows == 5);
}

TEST_CASE("pause menu (2.113): the campaign — its three actions, its tabs, nothing over anything, in French and in English") {
    for (auto [w, h] : {std::pair{1280, 720}, std::pair{1920, 1080}})
        for (Language lang : {Language::French, Language::English}) {
            Rig rig(w, h, lang);
            GameServices& g = *rig.g;
            UIContext& ui = g.ui;
            // Five achievements followed (their rows, one counted after the run: the note).
            g.achievements.fromJson(Json::object());
            int followed = 0;
            for (const AchievementDef& a : g.achievementCatalog.achievements())
                if (followed < 5 && g.achievements.track(a.id)) ++followed;
            if (lang == Language::English) i18n::startAudit();
            std::unique_ptr<Scene> scene = makeGameScene(g, "sylvanox_01");
            GameScene* game = static_cast<GameScene*>(scene.get());
            rig.app.pushScene(std::move(scene));
            rig.app.runFrames(30);
            rig.app.pushScene(std::make_unique<PauseScene>(g, *game));
            rig.app.runFrames(3);
            CHECK(ui.focused("pause/resume"));
            const std::string what = std::string("campaign");
            std::set<std::string> english;
            const PauseScene* pause = static_cast<const PauseScene*>(rig.app.topScene());
            CHECK(pause->tabs().size() == 3);
            everyTab(rig, "pause", what, 3, lang == Language::English ? &english : nullptr);
            walk(rig, "pause");
            // RECOMMENCER without a choice in a campaign run (no « Point de passage »: a rule of the game, not of the menu).
            CHECK(PauseMenu::drawnLast()->stopIds()[1] == "restart");
            // QUITTER asks again in place: « Confirmer : … », the hints say how; Échap cancels it (the pause stays open),
            // then resumes.
            ui.setFocus("pause/quit");
            rig.app.runFrames(2);
            rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN, 4);
            CHECK(PauseMenu::drawnLast()->armed());
            checkPause(rig, "pause", what + " armed");
            if (lang == Language::English) checkEnglish(rig, english);
            rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 4);
            CHECK(!PauseMenu::drawnLast()->armed());
            CHECK(rig.app.sceneCount() == 2);
            // The tab « Réglages » by the mouse: a click on its label.
            const PauseMenu* m = PauseMenu::drawnLast();
            if (m->tabBoxes().size() == 3) {
                const Rect t = m->tabBoxes()[2];
                SDL_Event e{};
                e.type = SDL_EVENT_MOUSE_MOTION;
                e.motion.x = t.center().x;
                e.motion.y = t.center().y;
                SDL_PushEvent(&e);
                SDL_Event d{};
                d.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
                d.button.button = SDL_BUTTON_LEFT;
                d.button.down = true;
                d.button.x = t.center().x;
                d.button.y = t.center().y;
                SDL_PushEvent(&d);
                SDL_Event u = d;
                u.type = SDL_EVENT_MOUSE_BUTTON_UP;
                u.button.down = false;
                SDL_PushEvent(&u);
                rig.app.runFrames(3);
                CHECK(PauseMenu::drawnLast()->tab() == 2);
                CHECK(ui.navigable("pause/focus") && ui.navigable("pause/guide") && ui.navigable("pause/settings"));
            }
            rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 4);
            CHECK(rig.app.sceneCount() == 1);
            if (lang == Language::English) {
                auditEnglish(english, what);
                i18n::stopAudit();
            }
            g.achievements.fromJson(Json::object());
        }
}

TEST_CASE("pause menu (2.193): « Carte » keeps its picture of the level, given back when the pause closes") {
    Rig rig(1280, 720, Language::French);
    std::unique_ptr<Scene> scene = makeGameScene(*rig.g, "sylvanox_01");
    GameScene* game = static_cast<GameScene*>(scene.get());
    rig.app.pushScene(std::move(scene));
    rig.app.runFrames(30);
    rig.app.pushScene(std::make_unique<PauseScene>(*rig.g, *game));
    rig.app.runFrames(3);
    CHECK(!game->mapPicture().target);  // the map was not opened
    // The whole level explored: far more terrain than the game's own view.
    const_cast<ExploredMap&>(game->explored()).mark(game->explored().bounds);
    const size_t terrain = Texture::liveCount(Texture::Kind::Terrain);
    rig.press(SDL_SCANCODE_E, SDLK_E);
    rig.app.runFrames(12);
    const MapPicture& p = game->mapPicture();
    CHECK(p.target != nullptr && p.complete);
    CHECK(p.box.w > 4000.0f);
    CHECK(Texture::liveCount(Texture::Kind::Terrain) <= terrain + 4);  // the map bakes none (4: the game's own, next to its view)
    for (const Rig::Drawn& d : rig.pauseTexts()) CHECK(d.text != "Coffre fermé" && d.text != "Clé");  // the Outremonde's only
    CHECK(p.waited >= 10);  // the frames since it was drawn: not once per frame
    // The renderer is given back to the window: its size, its target.
    CHECK(SDL_GetRenderTarget(rig.app.renderer().sdl()) == nullptr);
    CHECK(rig.app.renderer().width() == 1280 && rig.app.renderer().height() == 720);
    // The graphics card lost what was drawn: told to the pause, on top; drawn again.
    SDL_Event reset{};
    reset.type = SDL_EVENT_RENDER_TARGETS_RESET;
    SDL_PushEvent(&reset);
    rig.app.runFrames(2);
    CHECK(p.target != nullptr && p.waited <= 2);
    rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 4);
    CHECK(rig.app.sceneCount() == 1);
    CHECK(!game->mapPicture().target);
}

TEST_CASE("pause menu (2.193): « Carte » in the Outremonde — its legend tells the chests and the keys, nothing over another") {
    auto forget = [] {
        std::error_code ec;
        fs::remove(outremonde::Save::file(), ec);
    };
    forget();
    // 960 x 540 too: the row « Grande carte » (docs/OUTREMONDE_VOYAGE.md) under the map leaves it its room.
    for (const auto [w, h] : {std::pair{1280, 720}, std::pair{960, 540}}) {
        Rig rig(w, h, Language::French);
        std::unique_ptr<Scene> scene = makeOutremonde(*rig.g);
        CHECK(scene != nullptr);
        if (!scene) return;
        GameScene* game = static_cast<GameScene*>(scene.get());
        rig.app.pushScene(std::move(scene));
        rig.app.runFrames(20);
        rig.app.pushScene(std::make_unique<PauseScene>(*rig.g, *game));
        rig.app.runFrames(3);
        rig.press(SDL_SCANCODE_E, SDLK_E);
        rig.app.runFrames(12);
        CHECK(PauseMenu::drawnLast() && PauseMenu::drawnLast()->tab() == 1);
        std::set<std::string> texts;
        for (const Rig::Drawn& d : rig.pauseTexts()) texts.insert(d.text);
        CHECK(texts.count("Coffre fermé") == 1 && texts.count("Clé") == 1);
        // The row of the large map: a stop of the tab, its line whole (no guardian beaten in a new game), the map above it.
        CHECK(texts.count("Grande carte") == 1 && texts.count("Voyager : bats un gardien") == 1);
        CHECK(rig.g->ui.navigable("pause/grandecarte"));
        CHECK(game->mapPicture().target != nullptr);
        checkPause(rig, "pause", "outremonde map");
        // A region's map read, a portable beacon set: their longer lines hold too, in both languages.
        if (outremonde::Partie* p = game->outremondePartie()) {
            p->etat.cartes = {"racines"};
            p->etat.camp = true;
        }
        for (const Language lang : {Language::French, Language::English}) {
            rig.g->settings.language = i18n::code(lang);
            rig.g->applySettings();
            rig.app.runFrames(3);
            checkPause(rig, "pause", "outremonde map read, beacon set");
            bool line = false;
            for (const Rig::Drawn& d : rig.pauseTexts()) {
                if (w >= 1280) CHECK(d.text.find("…") == std::string::npos);  // nothing cut (at 960, the left column shortens its own)
                line = line || d.text == i18n::tr("Voyager : bats un gardien");
            }
            CHECK(line);  // the large map's line: whole at both sizes, in both languages
        }
        while (rig.app.topScene()) {
            rig.app.popScene();
            rig.app.runFrames(2);
        }
    }
    forget();
}

TEST_CASE("pause menu (2.113): a section training — « Segment », « Startpos et mesures », ghosts, « Invincible (admin) »") {
    for (auto [w, h] : {std::pair{1280, 720}, std::pair{1920, 1080}})
        for (Language lang : {Language::French, Language::English}) {
            Rig rig(w, h, lang);
            GameServices& g = *rig.g;
            UIContext& ui = g.ui;
            g.settings.ghosts.enabled = true;
            CHECK(rig.admin());
            if (lang == Language::English) i18n::startAudit();
            std::unique_ptr<Scene> scene = training(g, true);
            GameScene* game = static_cast<GameScene*>(scene.get());
            rig.app.pushScene(std::move(scene));
            rig.app.runFrames(60);
            CHECK(game->sectionTraining() && game->hasGhosts() && game->invincibleAllowed());
            rig.app.pushScene(std::make_unique<PauseScene>(g, *game));
            rig.app.runFrames(3);
            const PauseScene* pause = static_cast<const PauseScene*>(rig.app.topScene());
            CHECK(pause->tabs().size() == 3 && pause->tabs()[0] == "Segment");
            // « Segment »: its tools, every one a stop.
            CHECK(ui.navigable("pause/marks") && ui.navigable("pause/ghosts") && ui.navigable("pause/invincible"));
            CHECK(!ui.navigable("pause/trackedit"));  // a training records nothing: no « Succès suivis »
            std::set<std::string> english;
            everyTab(rig, "pause", "training", 3, lang == Language::English ? &english : nullptr);
            walk(rig, "pause");
            // Invincible switched in place (the chip says « non classé »), and back.
            ui.setFocus("pause/invincible");
            rig.app.runFrames(2);
            rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN, 4);
            CHECK(game->invincible());
            checkPause(rig, "pause", "training invincible");
            if (lang == Language::English) checkEnglish(rig, english);
            rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN, 4);
            CHECK(!game->invincible());
            // Réglages: « Fantômes visibles », kept in the settings.
            rig.press(SDL_SCANCODE_Q, SDLK_Q);
            CHECK(PauseMenu::drawnLast()->tab() == 2);
            CHECK(ui.navigable("pause/ghostsvisible"));
            CHECK(!ui.navigable("pause/ghosts"));  // the ghosts' options are in « Segment » here
            ui.setFocus("pause/ghostsvisible");
            rig.app.runFrames(2);
            rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN, 4);
            CHECK(!game->ghostsVisible());
            CHECK(!g.settings.ghosts.enabled);
            CHECK(!SettingsStore::load().ghosts.enabled);  // saved at once
            rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN, 4);
            CHECK(game->ghostsVisible() && SettingsStore::load().ghosts.enabled);
            rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 4);
            CHECK(rig.app.sceneCount() == 1);
            if (lang == Language::English) {
                auditEnglish(english, "training");
                i18n::stopAudit();
            }
        }
}

TEST_CASE("pause menu (2.113): a team online — the game goes on (banner, no RECOMMENCER), « Groupe » with the real players") {
    for (auto [w, h] : {std::pair{1280, 720}, std::pair{1920, 1080}})
        for (Language lang : {Language::French, Language::English}) {
            Rig rig(w, h, lang);
            GameServices& g = *rig.g;
            UIContext& ui = g.ui;
            if (lang == Language::English) i18n::startAudit();
            CoopSetup setup;
            setup.mode = CoopSetup::Mode::Online;
            setup.levelId = "sylvanox_01";
            setup.localSeat = 0;
            for (int i = 0; i < 2; ++i) {
                CoopSeat s;
                s.name = i == 0 ? "Lyra" : "Kael";
                s.device = i == 0 ? CoopSeat::Device::Keyboard : CoopSeat::Device::Remote;
                s.color = coopColor(i);
                setup.seats.push_back(s);
            }
            rig.app.pushScene(makeCoopGame(g, setup, std::make_unique<LocalCoopLink>(2)));
            rig.app.runFrames(30);
            rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 4);
            CHECK(ui.navigable("coop/pause/resume"));
            CHECK(ui.focused("coop/pause/resume"));
            CHECK(!ui.navigable("coop/pause/restart"));  // the game is shared: no RECOMMENCER
            CHECK(ui.navigable("coop/pause/quit"));
            const PauseMenu* m = PauseMenu::drawnLast();
            CHECK(m && m->layout().banner.w > 0.0f);
            std::set<std::string> english;
            everyTab(rig, "coop/pause", "coop online", 2, lang == Language::English ? &english : nullptr);
            // The players' names are drawn (real data), each once.
            int lyra = 0, kael = 0;
            for (const Rig::Drawn& d : rig.pauseTexts()) {
                lyra += d.text == "Lyra" ? 1 : 0;
                kael += d.text == "Kael" ? 1 : 0;
            }
            CHECK(lyra == 1 && kael == 1);
            // Réglages: « Mode concentré » only (nothing opens a screen over a game that goes on).
            rig.press(SDL_SCANCODE_E, SDLK_E);
            CHECK(ui.navigable("coop/pause/focus") && !ui.navigable("coop/pause/guide"));
            rig.press(SDL_SCANCODE_E, SDLK_E);
            walk(rig, "coop/pause");
            // B resumes (the game never stopped).
            rig.button(SDL_GAMEPAD_BUTTON_EAST, 4);
            CHECK(!ui.navigable("coop/pause/resume"));
            if (lang == Language::English) {
                auditEnglish(english, "coop online", {"Lyra", "Kael"});
                i18n::stopAudit();
            }
        }
}

TEST_CASE("pause menu (2.113): a raid — « Groupe » (its players, « Menu du raid »), « Contributions » (2.142), « Carte » (the zone), « Réglages »") {
    for (auto [w, h] : {std::pair{1280, 720}, std::pair{1920, 1080}})
        for (Language lang : {Language::French, Language::English}) {
            Rig rig(w, h, lang);
            GameServices& g = *rig.g;
            UIContext& ui = g.ui;
            if (lang == Language::English) i18n::startAudit();
            RaidTestSetup t;
            t.branch = "bras_droit";
            t.zone = 3;
            t.players = 3;
            t.capture = true;
            rig.app.pushScene(makeRaidTest(g, t));
            rig.app.runFrames(40);
            rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 4);
            CHECK(ui.navigable("raidgame/pause/resume"));
            CHECK(ui.navigable("raidgame/pause/raidmenu"));
            CHECK(ui.navigable("raidgame/pause/quit"));
            CHECK(!ui.navigable("raidgame/pause/restart"));
            std::set<std::string> english;
            everyTab(rig, "raidgame/pause", "raid", 4, lang == Language::English ? &english : nullptr);
            walk(rig, "raidgame/pause");
            rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 4);
            CHECK(!ui.navigable("raidgame/pause/resume"));
            if (lang == Language::English) {
                auditEnglish(english, "raid");
                i18n::stopAudit();
            }
        }
}

TEST_CASE("ghosts (2.113): « Afficher les fantômes » unticked is kept — saved, and the next run (ghosts chosen) shows none") {
    Rig rig(1280, 720, Language::French);
    GameServices& g = *rig.g;
    UIContext& ui = g.ui;
    g.settings.ghosts.enabled = true;
    g.saveSettings();
    // A training with a ghost chosen before it (the ghosts' screen): shown.
    {
        std::unique_ptr<Scene> scene = training(g, true);
        GameScene* game = static_cast<GameScene*>(scene.get());
        rig.app.pushScene(std::move(scene));
        rig.app.runFrames(30);
        CHECK(game->hasGhosts() && game->ghostsVisible());
        // Pause › Segment › Fantômes › « Afficher les fantômes » unticked, the window closed by Échap.
        rig.app.pushScene(std::make_unique<PauseScene>(g, *game));
        rig.app.runFrames(3);
        ui.setFocus("pause/ghosts");
        rig.app.runFrames(2);
        rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN, 6);
        CHECK(rig.app.sceneCount() == 3);
        CHECK(ui.focused("gopt/visible"));
        rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN, 3);
        CHECK(!game->ghostsVisible());
        rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 4);
        CHECK(rig.app.sceneCount() == 2);
        CHECK(ui.focused("pause/ghosts"));  // back where it was
        rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 4);
    }
    // Saved: the settings read back from the disk say so.
    CHECK(!SettingsStore::load().ghosts.enabled);
    g.settings = SettingsStore::load();
    // The next attempt (a new run over it, the same ghosts chosen): none shown.
    {
        std::unique_ptr<Scene> scene = training(g, true);
        GameScene* game = static_cast<GameScene*>(scene.get());
        rig.app.pushScene(std::move(scene));
        rig.app.runFrames(30);
        CHECK(game->hasGhosts());
        CHECK(!game->ghostsVisible());
        // G shows them again, and that is kept too.
        rig.press(SDL_SCANCODE_G, SDLK_G, 3);
        CHECK(game->ghostsVisible());
        CHECK(SettingsStore::load().ghosts.enabled);
        rig.press(SDL_SCANCODE_G, SDLK_G, 3);
        CHECK(!game->ghostsVisible());
        CHECK(!SettingsStore::load().ghosts.enabled);
    }
    // A campaign run: the best time is not raced by default while ghosts are hidden either, and nothing shows.
    {
        std::unique_ptr<Scene> scene = makeGameScene(g, "sylvanox_01");
        GameScene* game = static_cast<GameScene*>(scene.get());
        rig.app.pushScene(std::move(scene));
        rig.app.runFrames(10);
        CHECK(!game->ghostsVisible() || !game->hasGhosts());
    }
    g.settings.ghosts.enabled = true;
    g.saveSettings();
}
