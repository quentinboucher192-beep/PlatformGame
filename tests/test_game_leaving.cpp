// The screens a run opens over itself with a reference to it — the power's choice, a tutorial card, « MANETTE
// DÉBRANCHÉE », its results, a challenge's end — in the real game loop (headless): each opens over a run that stays,
// never over one that is leaving.
// « Recommencer » and « Retour au menu » replace the run after a fade (0.3 to 0.4 s) during which it still steps and
// updates: a screen asked for then waits for the end of the fade (Application::applyPending), so it would open over the
// next screen, holding a GameScene already destroyed.
// The restart itself is asked once: a second one during that fade would wait the same way, then replace the new attempt.
// The same for a team's game and a raid: the power's choice of this computer's player (their world goes on under it).

#include <SDL3/SDL.h>

#include <chrono>
#include <cstdio>
#include <deque>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "engine/core/Application.h"
#include "game/GameServices.h"
#include "game/coop/CoopProtocol.h"
#include "game/coop/CoopTransport.h"
#include "game/coop/NetCoopLink.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/online/DailyChallenges.h"
#include "tests/TestFramework.h"
#include "ui/screens/CoopGameScene.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/PowerChoiceScene.h"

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
    /// How many times the screen on top was replaced over these frames (a restart replaces the run once).
    int replaced(int frames) {
        int n = 0;
        Scene* top = app.topScene();
        for (int i = 0; i < frames; ++i) {
            app.runFrames(1);
            if (app.topScene() == top) continue;
            top = app.topScene();
            ++n;
        }
        return n;
    }
};

/// A key pressed and released, as SDL tells it.
void key(SDL_Scancode sc, SDL_Keycode k) {
    SDL_Event e{};
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.scancode = sc;
    e.key.key = k;
    e.key.down = true;
    SDL_PushEvent(&e);
    e.type = SDL_EVENT_KEY_UP;
    e.key.down = false;
    SDL_PushEvent(&e);
}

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

/// « Répéter un segment » on the whole level: from its start to its exit.
PlayOptions training() {
    PlayOptions o;
    o.training = true;
    return o;
}

/// A team's game or a raid being played (headless), alone on the stack: its scene and what the power's choice asks of it.
struct TeamRun {
    Application app;
    std::unique_ptr<GameServices> g;
    Scene* scene = nullptr;
    PowerChoiceHost* host = nullptr;

    TeamRun() {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        AppConfig cfg;
        cfg.headless = true;
        cfg.width = 1280;
        cfg.height = 720;
        cfg.vsync = false;
        if (!app.init(cfg)) return;
        g = std::make_unique<GameServices>(app);
        g->loadAll();
        app.onSceneRender = [this](bool covered) { g->ui.sceneInput = !covered; };
        g->progression.tutorial = "finished";
        g->settings.gameplay.attractTrailer = false;
        g->applySettings();
    }
    ~TeamRun() {
        if (g) {
            g->keptGame.reset();  // a network game kept for its return: before the services it uses
            g->online.shutdown();
        }
        app.shutdown();
        app.onSceneRender = nullptr;
    }
    void show(std::unique_ptr<Scene> s) {
        scene = s.get();
        host = dynamic_cast<PowerChoiceHost*>(scene);
        app.pushScene(std::move(s));
        app.runFrames(40);
        CHECK(app.topScene() == scene && app.sceneCount() == 1);
        CHECK(host != nullptr && host->world() != nullptr);
    }
    /// A tablet touched by player 1, this computer's, with every slot taken.
    void offer() {
        GameWorld& w = *host->world();
        {
            GameWorld::PlayerScope p(w, 0);
            w.offerPower("o205", "shield", -1);
        }
        CHECK(w.powerOfferFor(0) != nullptr);
    }
    /// It opens the window over a game that stays; answered, the game alone again.
    void offeredAndAnswered() {
        offer();
        app.runFrames(3);
        CHECK(app.sceneCount() == 2);
        CHECK(dynamic_cast<PowerChoiceScene*>(app.topScene()) != nullptr);
        host->answerPowerOffer(InputFrame::kChoiceLeave);
        app.popScene();
        host->world()->resolvePowerOffer(0, InputFrame::kChoiceLeave);  // (the step that brings it: none from a silent relay)
        app.runFrames(3);
        CHECK(app.topScene() == scene && app.sceneCount() == 1);
    }
    /// A row of the pause chosen: the game is leaving (its fade), and still updates meanwhile.
    void choose(const char* row) {
        g->ui.setFocus(row);
        app.runFrames(2);
        key(SDL_SCANCODE_RETURN, SDLK_RETURN);
        app.runFrames(3);
        CHECK(app.topScene() == scene);  // fading out
        CHECK(app.stackChangePending());
    }
    /// The fade over: the next screen is alone on the stack, and nothing was ever opened over it.
    void left() {
        for (int i = 0; i < 90; ++i) {
            app.runFrames(1);
            CHECK(app.sceneCount() == 1);
            CHECK(dynamic_cast<PowerChoiceScene*>(app.topScene()) == nullptr);
        }
        CHECK(app.topScene() != scene);
        CHECK(!app.stackChangePending());
    }
};

CoopSetup duo(CoopSetup::Mode mode) {
    CoopSetup setup;
    setup.mode = mode;
    setup.levelId = "sylvanox_01";
    const bool online = mode == CoopSetup::Mode::Online;
    setup.localSeat = online ? 0 : -1;
    if (online) setup.roomId = "00000000-0000-4000-8000-000000000001";
    for (int i = 0; i < 2; ++i) {
        CoopSeat s;
        s.name = i == 0 ? "Lyra" : "Kael";
        s.device = i == 0 ? CoopSeat::Device::Keyboard : CoopSeat::Device::Remote;
        s.color = coopColor(i);
        setup.seats.push_back(s);
    }
    return setup;
}

/// The relay of a team's game that seats this player, starts the game and gives no step: the game waits, kept for its
/// return when it is left (kFeatureResume).
class SilentRelay : public CoopTransport {
public:
    bool connect(std::string&) override { return true; }
    bool send(const std::vector<uint8_t>&) override { return true; }
    bool receive(std::deque<std::vector<uint8_t>>& out, int waitMs) override {
        if (!given_) {
            coopnet::GoInfo go;
            go.players = 2;
            go.level = "sylvanox_01";
            go.hash = std::string(64, 'a');
            go.attempt = "00000000-0000-4000-8000-000000000002";
            out.push_back(coopnet::welcome(0, coopnet::kFeatureResume));
            out.push_back(coopnet::go(go));
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(waitMs));
        }
        given_ = true;
        return true;
    }
    void close() override {}

private:
    bool given_ = false;
};

/// This computer's link to that relay, the game started.
std::unique_ptr<NetCoopLink> silentLink() {
    auto link = std::make_unique<NetCoopLink>(std::make_unique<SilentRelay>(), "Lyra");
    link->start();
    for (int i = 0; i < 600 && !link->go(); ++i) {
        link->update(1.0f / 120.0f);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    CHECK(link->go().has_value() && link->resumeSupported());
    return link;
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

TEST_CASE("game leaving: « Recommencer » replaces a run once, not again while that game is leaving") {
    Run r(practiceChallenge());
    CHECK(r.ok);
    r.play();
    key(SDL_SCANCODE_R, SDLK_R);  // the quick restart
    r.app.runFrames(3);
    CHECK(r.app.topScene() == r.game);  // fading out
    CHECK(r.app.stackChangePending());
    // Pressed again during the fade: the new attempt is already on its way (a second one would replace it in turn).
    key(SDL_SCANCODE_R, SDLK_R);
    CHECK(r.replaced(150) == 1);
    CHECK(r.app.sceneCount() == 1);
    CHECK(dynamic_cast<GameScene*>(r.app.topScene()) != nullptr);
    CHECK(!r.app.stackChangePending());
}

TEST_CASE("game leaving: a training's banner starts the next attempt once, not again while that game is leaving") {
    Run r(training());
    CHECK(r.ok);
    r.play();
    // A fall ends the attempt: its banner for 0.8 s, then the next attempt by itself.
    r.game->world()->failLevel("Temps écoulé !");
    r.app.runFrames(40);
    CHECK(r.app.topScene() == r.game);
    CHECK(!r.app.stackChangePending());
    // « Continuer » just before that: the banner's own end falls in the fade, and the key is pressed once more.
    key(SDL_SCANCODE_RETURN, SDLK_RETURN);
    r.app.runFrames(3);
    CHECK(r.app.topScene() == r.game);  // fading out
    CHECK(r.app.stackChangePending());
    key(SDL_SCANCODE_RETURN, SDLK_RETURN);
    CHECK(r.replaced(150) == 1);
    CHECK(r.app.sceneCount() == 1);
    CHECK(dynamic_cast<GameScene*>(r.app.topScene()) != nullptr);
    CHECK(!r.app.stackChangePending());
}

TEST_CASE("game leaving: a team's power choice (network) opens over a game, never over one that is leaving") {
    TeamRun r;
    r.show(makeCoopGame(*r.g, duo(CoopSetup::Mode::Online), silentLink()));
    r.offeredAndAnswered();
    // The pause stops nobody online: Nova, carried on, touches the tablet under it. The window waits for the pause.
    key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
    r.app.runFrames(4);
    CHECK(r.g->ui.navigable("coop/pause/quit"));
    r.offer();
    r.app.runFrames(3);
    CHECK(r.app.sceneCount() == 1);
    // « Quitter la partie » closes the pause and keeps the game for its return: no window over the lobby.
    r.choose("coop/pause/quit");
    r.left();
    CHECK(coopLobbyView(*r.app.topScene()).has_value());
    // The game kept still has the offer: « Revenir dans la partie », and its window opens over it.
    CHECK(r.g->keptGame.get() == r.scene);
    CHECK(r.host->world()->powerOfferFor(0) != nullptr);
    r.app.switchScene(resumeCoopGame(*r.g, silentLink()), 0.3f);
    for (int i = 0; i < 90 && r.app.sceneCount() < 2; ++i) r.app.runFrames(1);
    CHECK(r.app.sceneCount() == 2);
    CHECK(dynamic_cast<PowerChoiceScene*>(r.app.topScene()) != nullptr);
}

TEST_CASE("game leaving: a team's power choice (one PC) opens over a game, never over one that is leaving") {
    TeamRun r;
    r.show(makeCoopGame(*r.g, duo(CoopSetup::Mode::SamePc), std::make_unique<LocalCoopLink>(2)));
    r.offeredAndAnswered();
    key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
    r.app.runFrames(4);
    CHECK(r.g->ui.navigable("coop/pause/restart"));
    r.choose("coop/pause/restart");
    // The pause closed during the fade: the team plays on until its end, and touches a tablet.
    key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
    r.app.runFrames(2);
    CHECK(r.app.topScene() == r.scene);
    r.offer();
    r.left();
}

TEST_CASE("game leaving: a raid's power choice opens over the raid, never over one that is leaving") {
    TeamRun r;
    RaidTestSetup t;
    t.branch = "bras_droit";
    t.zone = 3;
    t.players = 2;
    t.capture = true;
    r.show(makeRaidTest(*r.g, t));
    r.offeredAndAnswered();
    // The raid over (its time, the server's word): its end screen in place of it, as RaidGameScene::showEnd asks for it. The
    // group plays on during the fade. (Asked from here: a raid of an event needs its server.)
    r.app.switchScene(makeRaidEnd(*r.g, RaidEndInfo{}), 0.3f);
    r.app.runFrames(3);
    CHECK(r.app.topScene() == r.scene);  // fading out
    CHECK(r.app.stackChangePending());
    r.offer();
    r.left();
}
