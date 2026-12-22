// L'Outremonde, étape 2, its screens in the real game loop (headless): the block of the HUD kept on the screen wherever the
// player put it, the tab « Sac » of the pause at the keyboard.

#include <SDL3/SDL.h>

#include <filesystem>
#include <memory>
#include <set>
#include <string>

#include "engine/core/Application.h"
#include "engine/rendering/Text.h"
#include "game/GameServices.h"
#include "game/gameplay/GameWorld.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "tests/TestFramework.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/OutremondeHud.h"
#include "ui/screens/PauseMenu.h"
#include "ui/screens/PauseScene.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

namespace {
struct Visite {
    Application app;
    std::unique_ptr<GameServices> g;
    GameScene* game = nullptr;
    std::set<std::string> dessines;  // the texts drawn since it was last cleared

    Visite() {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        oublier();
        AppConfig cfg;
        cfg.headless = true;
        cfg.width = 1280;
        cfg.height = 720;
        cfg.vsync = false;
        app.init(cfg);
        app.headlessDt = 1.0f / 30.0f;
        g = std::make_unique<GameServices>(app);
        g->loadAll();
        app.onSceneRender = [this](bool covered) { g->ui.sceneInput = !covered; };
        g->settings.language = "fr";
        g->applySettings();
        app.text().setListener([this](std::string_view s, const Rect&, const Rect&) { dessines.insert(std::string(s)); });
        std::unique_ptr<Scene> scene = makeOutremonde(*g);
        game = static_cast<GameScene*>(scene.get());
        if (scene) app.pushScene(std::move(scene));
        app.runFrames(20);
    }
    ~Visite() {
        while (app.topScene()) {
            app.popScene();
            app.runFrames(2);
        }
        app.text().setListener(nullptr);
        app.onSceneRender = nullptr;
        g.reset();
        app.shutdown();
        oublier();
    }
    static void oublier() {
        std::error_code ec;
        std::filesystem::remove(outremonde::Save::file(), ec);
    }
    void press(SDL_Scancode sc, SDL_Keycode k) {
        SDL_Event e{};
        e.type = SDL_EVENT_KEY_DOWN;
        e.key.scancode = sc;
        e.key.key = k;
        e.key.down = true;
        SDL_PushEvent(&e);
        e.type = SDL_EVENT_KEY_UP;
        e.key.down = false;
        SDL_PushEvent(&e);
        app.runFrames(3);
    }
    /// ↓ until that stop of the pause has the focus.
    bool descendre(const std::string& id) {
        for (int i = 0; i < 20 && !g->ui.focused("pause/" + id); ++i) press(SDL_SCANCODE_DOWN, SDLK_DOWN);
        return g->ui.focused("pause/" + id);
    }
};
}  // namespace

TEST_CASE("outremonde écrans: the block of the HUD stays on the screen wherever the player put it") {
    Visite v;
    CHECK(v.game && v.game->world() && v.game->outremondePartie());
    outremonde::Etat& etat = v.game->outremondePartie()->etat;
    etat.bourse = outremonde::kBourseMax;  // its widest
    etat.rapide = "fiole";
    UIContext& ui = v.g->ui;
    const float W = ui.screenW();
    for (const float k : {0.6f, 1.0f, 1.4f}) {
        const Rect left = outremonde::hudZone(ui, *v.game->world(), {0.0f, 40.0f}, k), right = outremonde::hudZone(ui, *v.game->world(), {W, 40.0f}, k);
        CHECK_NEAR(left.x, 0.0f, 0.5f);
        CHECK_NEAR(right.right(), W, 0.5f);
        CHECK_NEAR(outremonde::hudZone(ui, *v.game->world(), {W * 0.5f, 40.0f}, k).center().x, W * 0.5f, 0.5f);  // its usual place
    }
}

TEST_CASE("outremonde écrans: the bag at the keyboard — an object of the first row used, the buttons with ← →, a quick object used up removed") {
    Visite v;
    CHECK(v.game && v.game->outremondePartie());
    outremonde::Partie& p = *v.game->outremondePartie();
    UIContext& ui = v.g->ui;
    CHECK(p.etat.sac.ajouter(p.catalogue(), "bombe", 2) == 0);
    CHECK(p.etat.sac.cases[0].id == "bombe");
    p.etat.rapide = "bombe";
    v.app.pushScene(std::make_unique<PauseScene>(*v.g, *v.game));
    v.app.runFrames(5);
    v.press(SDL_SCANCODE_E, SDLK_E);
    v.press(SDL_SCANCODE_E, SDLK_E);  // Partie, Carte, Sac
    CHECK(PauseMenu::drawnLast() && PauseMenu::drawnLast()->tab() == 2);
    CHECK(v.descendre("sac0"));
    v.dessines.clear();
    v.app.runFrames(2);
    CHECK(v.dessines.count("pour l'utiliser en jeu") == 1);  // the quick object: its keys
    // Picked up, then ↓ through the other rows: the buttons still act on it.
    v.press(SDL_SCANCODE_RETURN, SDLK_RETURN);
    v.dessines.clear();
    v.app.runFrames(2);
    CHECK(v.dessines.count("pour l'utiliser en jeu") == 0);  // the line says where it can go
    CHECK(v.descendre("sacuse"));
    // Made the quick object from its button: put down, its keys shown at once.
    v.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
    v.press(SDL_SCANCODE_RETURN, SDLK_RETURN);
    CHECK(p.etat.rapide.empty());
    v.press(SDL_SCANCODE_RETURN, SDLK_RETURN);
    CHECK(p.etat.rapide == "bombe");
    v.dessines.clear();
    v.app.runFrames(2);
    CHECK(v.dessines.count("pour l'utiliser en jeu") == 1);
    v.press(SDL_SCANCODE_LEFT, SDLK_LEFT);
    CHECK(ui.focused("pause/sacuse"));
    v.press(SDL_SCANCODE_RETURN, SDLK_RETURN);
    CHECK(p.etat.sac.compte("bombe") == 1);
    v.press(SDL_SCANCODE_RETURN, SDLK_RETURN);
    CHECK(p.etat.sac.compte("bombe") == 0);
    // One button at a time, stopped at both ends.
    v.press(SDL_SCANCODE_LEFT, SDLK_LEFT);
    CHECK(ui.focused("pause/sacuse"));
    v.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
    CHECK(ui.focused("pause/sacquick"));
    v.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
    CHECK(ui.focused("pause/sacsort"));
    v.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
    CHECK(ui.focused("pause/sacsort"));
    v.press(SDL_SCANCODE_LEFT, SDLK_LEFT);
    CHECK(ui.focused("pause/sacquick"));
    // None left: the empty slot offers to remove it.
    CHECK(p.etat.rapide == "bombe");
    v.press(SDL_SCANCODE_RETURN, SDLK_RETURN);
    CHECK(p.etat.rapide.empty());
}
