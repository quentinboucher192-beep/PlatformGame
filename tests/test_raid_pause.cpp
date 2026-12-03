// 2.84: the raid's pause in the Cosmic kit. §42 (docs/RAIDS.md, the user's wish: « en raid supprimer le menu tab, ne
// laisser que le menu accessible depuis la pause »): the raid's menu is reached from the pause only, its plate « Menu du
// raid » (keyboard, gamepad, mouse); Tab opens nothing in a raid; Échap closes the menu without opening the pause; no
// screen of the raids names a key of the menu any more.

#include <SDL3/SDL.h>

#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>

#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "game/GameServices.h"
#include "tests/TestFramework.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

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

}  // namespace

TEST_CASE("raid (§42): the raid's menu is in the pause only — « Menu du raid » opens it, Tab opens nothing, Échap closes it") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 1280;
    cfg.height = 720;
    cfg.vsync = false;
    app.init(cfg);
    app.headlessDt = 1.0f / 30.0f;
    {
        auto g = std::make_unique<GameServices>(app);
        g->loadAll();
        app.onSceneRender = [&g](bool covered) { g->ui.sceneInput = !covered; };
        g->progression.tutorial = "finished";
        g->settings.gameplay.attractTrailer = false;
        g->applySettings();
        UIContext& ui = g->ui;
        RaidTestSetup t;
        t.branch = "bras_droit";
        t.zone = 3;
        t.players = 2;
        t.capture = true;
        app.pushScene(makeRaidTest(*g, t));
        app.runFrames(40);
        key(SDL_SCANCODE_TAB, SDLK_TAB);  // Tab: nothing any more
        app.runFrames(4);
        CHECK(!ui.navigable("raidgame/raidmenu/close"));
        CHECK(!ui.navigable("raidgame/pause/resume"));
        key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);  // the pause
        app.runFrames(4);
        CHECK(ui.navigable("raidgame/pause/resume"));
        CHECK(ui.navigable("raidgame/pause/raidmenu"));  // « Menu du raid »
        CHECK(ui.navigable("raidgame/pause/quit"));
        // 2.113: down from « Reprendre »: « Quitter », then the tab « Groupe »'s « Menu du raid ».
        ui.setFocus("raidgame/pause/resume");
        app.runFrames(1);
        key(SDL_SCANCODE_DOWN, SDLK_DOWN);
        app.runFrames(2);
        CHECK(ui.focused("raidgame/pause/quit"));
        key(SDL_SCANCODE_DOWN, SDLK_DOWN);
        app.runFrames(2);
        CHECK(ui.focused("raidgame/pause/raidmenu"));
        key(SDL_SCANCODE_RETURN, SDLK_RETURN);  // the raid's menu, the pause closed
        app.runFrames(4);
        CHECK(ui.navigable("raidgame/raidmenu/close"));
        CHECK(!ui.navigable("raidgame/pause/resume"));
        key(SDL_SCANCODE_TAB, SDLK_TAB);  // Tab closes nothing either
        app.runFrames(3);
        CHECK(ui.navigable("raidgame/raidmenu/close"));
        key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);  // closed, back to the game (not the pause)
        app.runFrames(4);
        CHECK(!ui.navigable("raidgame/raidmenu/close"));
        CHECK(!ui.navigable("raidgame/pause/resume"));
        g->online.shutdown();
        app.shutdown();
        app.onSceneRender = nullptr;
    }
    // No screen of the raids names a key of the menu (« Tableau : Tab », « Fermer · Tab », « menu du raid : Tab »).
    namespace fs = std::filesystem;
    const fs::path root = Paths::installDir();  // the source tree (assets/ and data/ beside ui/ and game/)
    int files = 0;
    for (const char* f : {"ui/screens/RaidGameScene.cpp", "ui/online/RaidMenu.cpp", "ui/online/RaidMenu.h", "ui/screens/HudEditorScene.cpp"}) {
        std::ifstream in(root / f);
        if (!in) continue;
        std::stringstream ss;
        ss << in.rdbuf();
        ++files;
        for (const char* bad : {"Action::RaidMenu", "\"Tableau : \"", "\"Fermer · \"", "menu du raid : "}) {
            if (ss.str().find(bad) != std::string::npos) std::fprintf(stderr, "%s in %s\n", bad, f);
            CHECK(ss.str().find(bad) == std::string::npos);
        }
    }
    if (files == 0) std::fprintf(stderr, "raid pause: sources not found from %s (scan skipped)\n", root.string().c_str());
}
