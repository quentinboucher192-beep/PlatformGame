// The screens a run opens over itself with a reference to it — the power's choice, a tutorial card, « MANETTE
// DÉBRANCHÉE », its results, a challenge's end — in the real game loop (headless): each opens over a run that stays,
// never over one that is leaving.
// « Recommencer » and « Retour au menu » replace the run after a fade (0.3 to 0.4 s) during which it still steps and
// updates: a screen asked for then waits for the end of the fade (Application::applyPending), so it would open over the
// next screen, holding a GameScene already destroyed.

#include <SDL3/SDL.h>

#include <cstdio>
#include <memory>

#include "engine/core/Application.h"
#include "game/GameServices.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/online/DailyChallenges.h"
#include "tests/TestFramework.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"

using namespace cosmic;

namespace {

/// A campaign level being played (headless), its run alone on the stack.
struct Run {
    Application app;
    std::unique_ptr<GameServices> g;
    GameScene* game = nullptr;
    bool ok = false;

    explicit Run(PlayOptions o = {}) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        AppConfig cfg;
        cfg.headless = true;
        cfg.width = 960;
        cfg.height = 540;
        cfg.vsync = false;
        if (!app.init(cfg)) return;
        g = std::make_unique<GameServices>(app);
        g->loadAll();
        std::unique_ptr<Scene> scene = makeGameScene(*g, "sylvanox_01", std::move(o));
        game = static_cast<GameScene*>(scene.get());
        app.pushScene(std::move(scene));
        app.runFrames(30);
        ok = app.topScene() == game && app.sceneCount() == 1 && game->world() != nullptr;
    }
    ~Run() {
        app.shutdown();  // the scenes first (they use the services)
        g.reset();
    }

    /// The intro skipped and Nova appeared: the level in play, its clock started.
    void play() {
        GameWorld& w = *game->world();
        for (int i = 0; i < 600 && (w.state() == WorldState::Intro || w.startHeld()); ++i) {
            if (w.state() == WorldState::Intro) w.cinematic().skip(w);
            app.runFrames(1);
        }
        CHECK(w.state() == WorldState::Playing && !w.startHeld());
    }
    /// « Recommencer » (the pause's, the quick restart's): the run is replaced after a fade, and still steps meanwhile.
    void restart() {
        game->restart();
        app.runFrames(3);
        CHECK(app.topScene() == game);  // fading out
        CHECK(app.stackChangePending());
    }
    /// The fade over: the new attempt is alone on the stack, and nothing was ever opened over it.
    void arrived() {
        for (int i = 0; i < 90; ++i) {
            app.runFrames(1);
            if (app.topScene() == game) continue;  // still fading out
            CHECK(app.sceneCount() == 1);
            CHECK(dynamic_cast<GameScene*>(app.topScene()) != nullptr);
        }
        CHECK(app.topScene() != game);
        CHECK(!app.stackChangePending());
    }
};

/// A gamepad of SDL's own (no hardware): plugged, used (the device in use), unplugged.
struct VirtualPad {
    SDL_JoystickID id = 0;

    ~VirtualPad() { unplug(); }
    bool plug(Application& app) {
        SDL_VirtualJoystickDesc d;
        SDL_INIT_INTERFACE(&d);
        d.type = static_cast<Uint16>(SDL_JOYSTICK_TYPE_GAMEPAD);
        d.naxes = static_cast<Uint16>(SDL_GAMEPAD_AXIS_COUNT);
        d.nbuttons = static_cast<Uint16>(SDL_GAMEPAD_BUTTON_COUNT);
        id = SDL_AttachVirtualJoystick(&d);
        if (id == 0) return false;
        app.runFrames(2);
        // Its button, as SDL tells it (SDL itself drops the buttons of a window without the focus: a hidden one).
        SDL_Event e{};
        e.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
        e.gbutton.which = id;
        e.gbutton.button = SDL_GAMEPAD_BUTTON_NORTH;
        e.gbutton.down = true;
        SDL_PushEvent(&e);
        e.type = SDL_EVENT_GAMEPAD_BUTTON_UP;
        e.gbutton.down = false;
        SDL_PushEvent(&e);
        app.runFrames(2);
        return app.input().gamepadId() == id && app.input().lastDevice() == InputDevice::Gamepad;
    }
    void unplug() {
        if (id != 0) SDL_DetachVirtualJoystick(id);
        id = 0;
    }
};

/// « S'entraîner » on a challenge of this level: hors classement, nothing of it is kept.
PlayOptions practiceChallenge() {
    DailyChallenge c;
    c.id = "daily-2026-12-10";
    c.period = c.date = "2026-12-10";
    c.level.source = "campaign";
    c.level.levelId = "sylvanox_01";
    c.level.title = "Sylvanox";
    c.silverMs = 90000;
    c.goldMs = 60000;
    PlayOptions o;
    o.challenge = PlayOptions::Challenge{c, true};
    return o;
}

/// The exit reached and its film skipped: the level is completed at the next step.
void complete(GameWorld& w) {
    for (auto& e : w.entities())
        if (e->type() == "exit") {
            w.reachExit(*e);
            break;
        }
    CHECK(w.state() == WorldState::Outro);
    w.cinematic().skip(w);
}

}  // namespace

TEST_CASE("game leaving: the power's choice opens over a run, never over a game that is leaving") {
    Run r;
    CHECK(r.ok);
    GameWorld& w = *r.game->world();
    // A tablet touched with every slot taken: the window, over the run that waits for the answer.
    w.offerPower("o205", "shield", -1);
    r.app.runFrames(3);
    CHECK(r.app.sceneCount() == 2);
    r.game->answerPowerOffer(InputFrame::kChoiceLeave);
    r.app.popScene();
    r.app.runFrames(3);
    CHECK(r.app.topScene() == r.game);
    CHECK(!w.powerOffer().has_value());
    // The same tablet touched during the fade of « Recommencer »: no window (it would hold the run replaced).
    r.restart();
    w.offerPower("o205", "shield", -1);
    r.arrived();
}

TEST_CASE("game leaving: a tutorial card opens over a run, never over a game that is leaving") {
    Run r;
    CHECK(r.ok);
    GameWorld& w = *r.game->world();
    w.requestTutorialCard("move");
    r.app.runFrames(3);
    CHECK(r.game->tutorialCard() == "move");
    CHECK(r.app.sceneCount() == 2);
    r.app.popScene();  // « Compris, je continue »
    r.app.runFrames(3);
    CHECK(r.app.topScene() == r.game);
    CHECK(r.game->tutorialCard().empty());
    // A card asked for during the fade of « Recommencer »: not opened (it would hold the run replaced).
    r.restart();
    w.requestTutorialCard("jump");
    r.arrived();
}

TEST_CASE("game leaving: « MANETTE DÉBRANCHÉE » opens over a run, never over a game that is leaving") {
    Run r;
    CHECK(r.ok);
    VirtualPad pad;
    if (!pad.plug(r.app)) {
        std::printf("  pas de manette virtuelle ici (%s) : cas non vérifié\n", SDL_GetError());
        return;
    }
    // The gamepad in use goes away: the run waits for it.
    pad.unplug();
    r.app.runFrames(3);
    CHECK(r.app.sceneCount() == 2);
    r.app.popScene();
    r.app.runFrames(3);
    CHECK(r.app.topScene() == r.game);
    // It goes away during the fade of « Recommencer »: the run that leaves opens nothing (the pause would hold it,
    // destroyed) and leaves the loss noted...
    CHECK(pad.plug(r.app));
    r.restart();
    pad.unplug();
    r.app.runFrames(3);
    CHECK(r.app.topScene() == r.game);  // still fading out
    CHECK(r.app.input().lostPad() != 0);
    // ... for the new attempt, which waits for the gamepad with a pause of its own.
    for (int i = 0; i < 90 && r.app.topScene() == r.game; ++i) r.app.runFrames(1);
    CHECK(r.app.sceneCount() == 1);
    CHECK(dynamic_cast<GameScene*>(r.app.topScene()) != nullptr && r.app.topScene() != r.game);
    for (int i = 0; i < 90 && r.app.sceneCount() < 2; ++i) r.app.runFrames(1);
    CHECK(r.app.sceneCount() == 2);
    CHECK(dynamic_cast<GameScene*>(r.app.topScene()) == nullptr);
    CHECK(r.app.input().lostPad() == 0);
}

TEST_CASE("game leaving: the results open over a run that ended, never over a game that is leaving") {
    {
        // « Temps écoulé ! » over a run that stays: its results, over it.
        Run r;
        CHECK(r.ok);
        r.game->world()->failLevel("Temps écoulé !");
        r.app.runFrames(3);
        CHECK(r.app.sceneCount() == 2);
    }
    // The same during the fade of « Recommencer »: the attempt was left first, no results (they would hold the run replaced).
    Run r;
    CHECK(r.ok);
    r.restart();
    r.game->world()->failLevel("Temps écoulé !");
    r.arrived();
}

TEST_CASE("game leaving: a challenge's end opens over a run that ended, never over a game that is leaving") {
    {
        // The exit reached: the challenge's end, over the run that stays.
        Run r(practiceChallenge());
        CHECK(r.ok);
        r.play();
        complete(*r.game->world());
        r.app.runFrames(3);
        CHECK(r.app.sceneCount() == 2);
    }
    // Reached during the fade of « Recommencer »: the attempt was left first, no end screen (it would hold the run replaced).
    Run r(practiceChallenge());
    CHECK(r.ok);
    r.play();
    r.restart();
    complete(*r.game->world());
    r.arrived();
}
