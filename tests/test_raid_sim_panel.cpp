// « Simuler un raid complet » (docs/RAIDS.md §45): the raid's panel (Pause › Menu du raid) and its « Contributions »
// answer the keyboard, the gamepad and the mouse — playing in a group, and watching another one (« Regarder »): the part of
// the titan chosen (Q / E, LB / RB, a click on a part), the panel's next tab (M), the panel closed (Échap).

#include <SDL3/SDL.h>

#include <memory>
#include <string>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/I18n.h"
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

void click(Vec2 at) {
    SDL_Event move{};
    move.type = SDL_EVENT_MOUSE_MOTION;
    move.motion.x = at.x;
    move.motion.y = at.y;
    SDL_PushEvent(&move);
    SDL_Event down{};
    down.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    down.button.button = SDL_BUTTON_LEFT;
    down.button.down = true;
    down.button.x = at.x;
    down.button.y = at.y;
    SDL_PushEvent(&down);
}

void release(Vec2 at) {
    SDL_Event up{};
    up.type = SDL_EVENT_MOUSE_BUTTON_UP;
    up.button.button = SDL_BUTTON_LEFT;
    up.button.down = false;
    up.button.x = at.x;
    up.button.y = at.y;
    SDL_PushEvent(&up);
}

struct Rig {
    Application app;
    std::unique_ptr<GameServices> g;
    std::vector<std::string> texts;  // the texts drawn by the last frame
    uint64_t frameSeen = 0;
    Rig(int w, int h) {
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
        g->settings.language = "fr";
        g->applySettings();
        app.text().setListener([this](std::string_view s, const Rect&, const Rect&) {
            if (app.frameIndex() != frameSeen) {
                frameSeen = app.frameIndex();
                texts.clear();
            }
            texts.emplace_back(s);
        });
    }
    ~Rig() {
        app.text().setListener(nullptr);
        g->online.shutdown();
        app.shutdown();
        app.onSceneRender = nullptr;
    }
    void press(SDL_Scancode sc, SDL_Keycode k, int frames = 4) {
        key(sc, k);
        app.runFrames(frames);
    }
    bool drawn(const std::string& start) const {
        for (const std::string& t : texts)
            if (t.find(start) != std::string::npos) return true;
        return false;
    }
};

/// The « Contributions » tab shows the whole raid (« Raid entier · 7 groupes »), else a part of the titan.
bool wholeRaid(const Rig& rig) { return rig.drawn("Raid entier · "); }

}  // namespace

TEST_CASE("simulated raid: « Contributions » answers the keys, the gamepad and the mouse — playing, and watching another group") {
    for (const auto [sw, sh] : {std::pair{1280, 720}, std::pair{1920, 1080}}) {
    Rig rig(sw, sh);
    UIContext& ui = rig.g->ui;
    RaidSimSetup sim;
    sim.players = sw == 1280 ? 35 : 14;  // seven groups of 5, of 2
    sim.capture = true;
    sim.panel = 0;  // « Groupes »
    rig.app.pushScene(makeRaidSim(*rig.g, sim));
    rig.app.runFrames(12);
    for (const bool watching : {false, true}) {
        if (watching) {
            // « Regarder » another group (its button in « Groupes »): the panel closes, this player watches it.
            CHECK(ui.navigable("raidgame/simpanel/watch3"));
            ui.setFocus("raidgame/simpanel/watch3");
            rig.app.runFrames(2);
            rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN, 6);
            CHECK(!ui.navigable("raidgame/simpanel/close"));
            CHECK(rig.drawn("VOUS REGARDEZ · "));
            // Back in the panel from the pause (« Menu du raid »).
            rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 4);
            CHECK(ui.navigable("raidgame/pause/raidmenu"));
            ui.setFocus("raidgame/pause/raidmenu");
            rig.app.runFrames(2);
            rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN, 6);
        }
        CHECK(ui.navigable("raidgame/simpanel/close"));
        // M: the panel's next tab, « Contributions ».
        rig.press(SDL_SCANCODE_M, SDLK_M, 6);
        CHECK(wholeRaid(rig));
        // E / Q: a part of the titan, then the whole raid again (keyboard).
        rig.press(SDL_SCANCODE_E, SDLK_E, 6);
        CHECK(!wholeRaid(rig));
        rig.press(SDL_SCANCODE_Q, SDLK_Q, 6);
        CHECK(wholeRaid(rig));
        // RB / LB (gamepad).
        pad(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
        rig.app.runFrames(6);
        CHECK(!wholeRaid(rig));
        pad(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
        rig.app.runFrames(6);
        CHECK(wholeRaid(rig));
        // The mouse: the panel's tabs (« Groupes », then « Contributions » again), a group's card (its part of the titan).
        Rect tab0, tab1;
        CHECK(ui.navigableRect("raidgame/simpanel/tabs/0", tab0));
        CHECK(ui.navigableRect("raidgame/simpanel/tabs/1", tab1));
        click(tab0.center());
        rig.app.runFrames(2);
        release(tab0.center());
        rig.app.runFrames(4);
        CHECK(rig.drawn("Gigaboss tombés : "));
        CHECK(!wholeRaid(rig));
        click(tab1.center());
        rig.app.runFrames(2);
        release(tab1.center());
        rig.app.runFrames(4);
        CHECK(wholeRaid(rig));
        // A group's card (« Raid entier »): its part of the titan opens (the whole raid no longer shown).
        bool opened = false;
        const float W = ui.screenW(), H = ui.screenH();
        for (float y = H * 0.30f; y < H * 0.85f && !opened; y += H * 0.05f)
            for (float x = W * 0.55f; x < W * 0.98f && !opened; x += W * 0.04f) {
                click({x, y});
                rig.app.runFrames(1);
                release({x, y});
                rig.app.runFrames(3);
                opened = !wholeRaid(rig);
            }
        CHECK(opened);
        rig.press(SDL_SCANCODE_Q, SDLK_Q, 6);  // a part chosen by the mouse; Q goes on from it
        rig.press(SDL_SCANCODE_E, SDLK_E, 6);
        rig.press(SDL_SCANCODE_Q, SDLK_Q, 6);
        if (!wholeRaid(rig)) {
            for (int k = 0; k < 10 && !wholeRaid(rig); ++k) rig.press(SDL_SCANCODE_Q, SDLK_Q, 4);
        }
        CHECK(wholeRaid(rig));
        // Échap closes it.
        rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 6);
        CHECK(!ui.navigable("raidgame/simpanel/close"));
        if (!watching) {
            // Open again (the pause's « Menu du raid ») for the second round.
            rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 4);
            ui.setFocus("raidgame/pause/raidmenu");
            rig.app.runFrames(2);
            rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN, 6);
        }
    }
}
}
