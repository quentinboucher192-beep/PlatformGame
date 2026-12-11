// Rules of cooperation 5 seen by the players (docs/COOP.md §1 and §3, docs/RAIDS.md §46):
// * the HUD of a team: the solo HUD's own pieces (hearts, energy, power boxes) in every row of the team panel; online, this
//   computer's player has the solo HUD itself and the panel holds the others; nothing over anything, 1280 × 720 to 2560 × 1440;
// * the power's choice: the solo window (PowerChoiceScene) for the player offered only — the game under it goes on, one PC's
//   pad drives it alone, the answer goes into that player's frame;
// * the keys reachable from the pause of a team (one PC and online) and of a raid, the game going on under them online;
// * « Rejouer en équipe » never a dead button (one PC: a new attempt; online: the lobby, said);
// * a player back in play by any rule has their own view again (downed::viewBack; the simulated raid's place kept while down).

#include <SDL3/SDL.h>

#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/coop/CoopLink.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/Hud.h"
#include "game/gameplay/InputFrame.h"
#include "game/online/LevelFingerprint.h"
#include "game/raid/RaidRun.h"
#include "game/raid/RaidSimulation.h"
#include "game/raid/RaidTest.h"
#include "saves/Settings.h"
#include "tests/TestFramework.h"
#include "ui/screens/CoopGameScene.h"
#include "ui/screens/DownedView.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/PowerChoiceScene.h"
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

struct Blank : Scene {
    void render(float) override {}
};

/// A headless game at `w` x `h`.
struct Rig {
    Application app;
    std::unique_ptr<GameServices> g;
    Rig(int w = 1280, int h = 720) {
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
    }
    ~Rig() {
        g->online.shutdown();
        app.shutdown();
        app.onSceneRender = nullptr;
        i18n::setLanguage(Language::French);
    }
    void press(SDL_Scancode sc, SDL_Keycode k, int frames = 3) {
        key(sc, k);
        app.runFrames(frames);
    }
    WorldServices ws() { return WorldServices{app.resources(), app.audio(), g->content, nullptr, 0.0f, 1.0f}; }
};

/// A team of `n` on `level` (or the flat test level), stepped `ticks` steps with empty frames.
std::unique_ptr<GameWorld> team(Rig& rig, int n, const std::string& level, const std::function<void(LevelData&)>& shape = {}) {
    LevelData l;
    if (level.empty()) {
        l = LevelData::makeEmpty("test_coop_hud", "Test", "sylvanox");
        l.intro.steps.clear();
    } else if (auto lvl = rig.g->content.loadLevel(level)) {
        l = *lvl;
    }
    if (shape) shape(l);
    auto w = std::make_unique<GameWorld>(rig.ws(), WorldMode::Play);
    w->setTeamSize(n);
    w->setKeysPerSlot(true);
    w->load(l);
    w->seedGameplay(levelSeed(level.empty() ? "test_coop_hud" : level));
    return w;
}

void idle(GameWorld& w, int ticks, const std::vector<InputFrame>& frames = {}) {
    std::vector<InputFrame> f = frames;
    f.resize(static_cast<size_t>(w.teamSize()));
    for (int i = 0; i < ticks; ++i) stepTeam(w, f.data(), static_cast<int>(f.size()), kSimDt);
}

/// The flat level with every slot taken (dash, shield) and a tablet of the decoy at x 900 on the ground.
void fullSlotsAndTablet(LevelData& l) {
    l.startPowers = {"dash", "shield"};
    l.maxPowers = 2;
    LevelObject o;
    o.id = "tab";
    o.type = "power_unlock";
    o.layer = "gameplay";
    o.rect = {900.0f, 776.0f, 24.0f, 24.0f};
    o.props = Json{{"power", "decoy"}};
    l.objects.push_back(o);
}

InputFrame walk(int dir) {
    InputFrame f;
    f.held = 1u << static_cast<int>(dir > 0 ? Action::MoveRight : Action::MoveLeft);
    f.moveX = static_cast<int8_t>(dir > 0 ? 127 : -127);
    return f;
}

bool inside(const Rect& r, const Rect& box, float tol) {
    return r.x >= box.x - tol && r.y >= box.y - tol && r.right() <= box.right() + tol && r.bottom() <= box.bottom() + tol;
}

}  // namespace

TEST_CASE("coop HUD (rules 5): the solo HUD's pieces in the team panel; online this player's solo HUD, the others under the timer; nothing overlaps") {
    Rig rig;
    rig.app.pushScene(std::make_unique<Blank>());
    // The intro left out: the HUD of a team in play (a cinematic hides it).
    auto w = team(rig, 3, "sylvanox_01", [](LevelData& l) {
        l.intro.steps.clear();
        l.startPowers = {"dash", "shield", "decoy"};
    });
    idle(*w, 60);
    const std::string longName(24, 'W');
    for (const Language lang : {Language::French, Language::English}) {
        i18n::setLanguage(lang);
        for (const Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}, Vec2{2560, 1440}}) {
            rig.app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
            rig.app.renderer().refreshOutputSize();
            rig.app.runFrames(1);
            rig.app.renderer().refreshOutputSize();
            for (const bool online : {false, true}) {
                UIContext& ui = rig.g->ui;
                ui.begin(rig.app, 1.0f / 60.0f);
                const Rect screen{0.0f, 0.0f, ui.screenW(), ui.screenH()};
                WorldView view;
                view.screenW = static_cast<int>(ui.screenW());
                view.screenH = static_cast<int>(ui.screenH());
                view.scale = ui.screenH() / Camera::kViewHeight;
                Hud hud;
                Hud::TeamInfo info;
                info.names = {longName, "MVP", "NovaRider"};
                info.colors = {coopColor(0), coopColor(1), coopColor(2)};
                info.soloSeat = online ? 0 : -1;
                info.seatTags = !online;
                info.promptPlayer = 0;
                hud.setTeam(info);
                hud.update(*w, 1.0f / 60.0f);
                GameplaySettings settings = rig.g->settings.gameplay;
                settings.focusMode = false;
                hud.render(ui, *w, view, nullptr, settings);
                const Rect panel = hud.teamPanelRect();
                const float tol = ui.s(2);
                CHECK(!panel.empty());
                CHECK(inside(panel, screen, 0.5f));
                const Rect vitals = hud.drawn(static_cast<int>(HudElement::Vitals)), powers = hud.drawn(static_cast<int>(HudElement::Powers));
                if (!online) {
                    // One PC: every player a row of the panel, drawn with the solo pieces, nothing out of it.
                    CHECK(inside(vitals, panel, tol));
                    CHECK(panel.h >= Hud::teamPanelHeight(ui.s(1.0f), 3, 0) * 0.6f);
                } else {
                    // Online: this player's solo vitals and powers at their places; the others' panel off them and off
                    // every other block of the HUD.
                    CHECK(!vitals.empty());
                    CHECK(!powers.empty());
                    CHECK(inside(hud.drawn(Hud::kStatusBlock), panel, tol));
                    for (int k = 0; k < Hud::kFadeBlocks; ++k) {
                        if (k == Hud::kStatusBlock) continue;
                        const Rect b = hud.drawn(k);
                        if (b.empty()) continue;
                        if (b.intersects(panel)) std::printf("  panneau d'équipe sur le bloc %d (%.0f x %.0f)\n", k, size.x, size.y);
                        CHECK(!b.intersects(panel));
                    }
                }
                ui.end();
            }
        }
    }
    i18n::setLanguage(Language::French);
}

namespace {
/// A team world asking player 2 to choose (rules 5), as the scenes host the window.
struct ChoiceHost : PowerChoiceHost {
    GameWorld* w = nullptr;
    PowerKeyMap keys;
    uint8_t answer = 0;
    int seat = 1;
    PadNav next;  // what the pad presses this frame (one PC)
    bool pad = false;
    GameWorld* world() override { return w; }
    const PowerKeyMap& powerKeys() const override { return keys; }
    void answerPowerOffer(uint8_t c) override { answer = c; }
    int offerSeat() const override { return seat; }
    bool worldGoesOn() const override { return w && w->offersSetAside(); }
    bool padDriven(PadNav& nav) override {
        if (!pad) return false;
        nav = next;
        next = PadNav{};
        return true;
    }
};
}  // namespace

TEST_CASE("power's choice (rules 5): the solo window for the player offered only; the game under it goes on; one PC's pad drives it alone") {
    Rig rig;
    rig.app.pushScene(std::make_unique<Blank>());
    auto w = team(rig, 2, "", fullSlotsAndTablet);
    idle(*w, 60);
    w->playerAt(1).teleportTo({880.0f, w->playerAt(0).feet().y});
    std::vector<InputFrame> f(2);
    f[1] = walk(1);
    for (int i = 0; i < 300 && !w->powerOfferFor(1); ++i) stepTeam(*w, f.data(), 2, kSimDt);
    CHECK(w->powerOfferFor(1) != nullptr);
    CHECK(!w->powerOffer().has_value());
    // Driven by player 2's pad: the keyboard does nothing in it (Entrée), the pad moves to the second card and confirms.
    ChoiceHost host;
    host.w = w.get();
    host.pad = true;
    auto window = std::make_unique<PowerChoiceScene>(*rig.g, host);
    PowerChoiceScene* shown = window.get();
    CHECK(shown->updatesSceneBelow());  // the game under it goes on
    rig.app.pushScene(std::move(window));
    rig.app.runFrames(8);
    rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN, 3);
    CHECK(host.answer == 0);
    CHECK(rig.app.topScene() == shown);
    host.next.next = true;
    rig.app.runFrames(2);
    host.next.confirm = true;
    rig.app.runFrames(3);
    CHECK(host.answer == 2);  // the second card: the shield
    CHECK(rig.app.topScene() != shown);
    // The answer goes into that player's own frame: the world applies it there.
    f[1] = InputFrame{};
    f[1].choice = host.answer;
    stepTeam(*w, f.data(), 2, kSimDt);
    CHECK(w->playerAt(1).hasPower("decoy"));
    CHECK(!w->playerAt(1).hasPower("shield"));
    CHECK(w->member(1).presence == GameWorld::Presence::Playing);
    // Its footer, measured: the others play on (never « Le jeu attend votre choix »).
    const Vec2 m = rig.g->ui.text().measureWrapped(PowerChoiceScene::goesOnText(), FontFace::Body, rig.g->ui.s(17), rig.g->ui.screenW() * 0.7f);
    CHECK(m.x > 0.0f);
}

TEST_CASE("pause of a team and of a raid: « Touches de ce niveau » and « Commandes » reachable, the game going on under them online") {
    for (const bool online : {false, true}) {
        Rig rig;
        UIContext& ui = rig.g->ui;
        CoopSetup setup;
        setup.mode = online ? CoopSetup::Mode::Online : CoopSetup::Mode::SamePc;
        setup.levelId = "sylvanox_01";
        setup.localSeat = online ? 0 : -1;
        for (int i = 0; i < 2; ++i) {
            CoopSeat s;
            s.name = i == 0 ? "Lyra" : "Kael";
            s.device = i == 0 ? CoopSeat::Device::Keyboard : CoopSeat::Device::Remote;
            s.color = coopColor(i);
            setup.seats.push_back(s);
        }
        auto game = makeCoopGame(*rig.g, setup, std::make_unique<LocalCoopLink>(2));
        Scene* scene = game.get();
        rig.app.pushScene(std::move(game));
        rig.app.runFrames(30);
        rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 4);
        CHECK(ui.navigable("coop/pause/resume"));
        rig.press(SDL_SCANCODE_E, SDLK_E);  // « Réglages »
        CHECK(ui.navigable("coop/pause/controls"));
        CHECK(ui.navigable("coop/pause/focus"));
        ui.setFocus("coop/pause/controls");
        rig.app.runFrames(2);
        rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN, 6);
        CHECK(rig.app.sceneCount() == 2);  // Paramètres over the game
        CHECK(rig.app.topScene() != scene);
        CHECK(scene->updatesWhenCovered() == online);  // online the lockstep goes on (its frames due)
        rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 6);
        CHECK(rig.app.sceneCount() == 1);
        CHECK(!scene->updatesWhenCovered());
        CHECK(ui.navigable("coop/pause/controls"));  // back on the pause, on its row
    }
    // A raid: its pause's « Réglages » too.
    Rig rig;
    UIContext& ui = rig.g->ui;
    RaidTestSetup t;
    t.branch = "bras_droit";
    t.zone = 3;
    t.players = 2;
    t.capture = true;
    auto raid = makeRaidTest(*rig.g, t);
    Scene* scene = raid.get();
    rig.app.pushScene(std::move(raid));
    rig.app.runFrames(40);
    rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 4);
    CHECK(ui.navigable("raidgame/pause/resume"));
    rig.press(SDL_SCANCODE_E, SDLK_E);
    rig.press(SDL_SCANCODE_E, SDLK_E);
    rig.press(SDL_SCANCODE_E, SDLK_E);  // « Réglages » (after « Groupe », « Contributions » and « Carte »)
    CHECK(ui.navigable("raidgame/pause/controls"));
    ui.setFocus("raidgame/pause/controls");
    rig.app.runFrames(2);
    rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN, 6);
    CHECK(rig.app.sceneCount() == 2);
    CHECK(scene->updatesWhenCovered());  // the raid never stops
    rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 6);
    CHECK(rig.app.sceneCount() == 1);
    CHECK(!scene->updatesWhenCovered());
}

namespace {
/// A network link whose session ends after `ticks` steps (the relay closed): the end screen of a network game.
class EndingLink : public CoopLink {
public:
    explicit EndingLink(int players, uint32_t ticks) : players_(players), ticks_(ticks) {}
    void pushLocal(uint32_t tick, const std::vector<std::pair<int, InputFrame>>& frames) override {
        tick_ = tick;
        frame_.assign(static_cast<size_t>(players_), InputFrame{});
        for (const auto& [seat, f] : frames)
            if (seat >= 0 && seat < players_) frame_[static_cast<size_t>(seat)] = f;
        ready_ = true;
    }
    bool frameFor(uint32_t tick, std::vector<InputFrame>& out) override {
        if (!ready_ || tick != tick_) return false;
        out = frame_;
        ready_ = false;
        return true;
    }
    std::string endReason() const override { return tick_ >= ticks_ ? "L'hôte a quitté la partie." : std::string(); }

private:
    int players_;
    uint32_t ticks_;
    uint32_t tick_ = 0;
    bool ready_ = false;
    std::vector<InputFrame> frame_;
};
}  // namespace

TEST_CASE("« Rejouer en équipe »: one PC, a new attempt at once (once); online, the lobby on this level — never a dead button") {
    for (const bool online : {false, true}) {
        // The attempt over (here: its session ended), the end screen and its « Rejouer en équipe ».
        Rig rig;
        CoopSetup setup;
        setup.mode = online ? CoopSetup::Mode::Online : CoopSetup::Mode::SamePc;
        setup.levelId = "sylvanox_01";
        setup.localSeat = online ? 1 : -1;
        if (online) setup.roomId = "00000000-0000-4000-8000-000000000001";
        for (int i = 0; i < 2; ++i) {
            CoopSeat s;
            s.name = i == 0 ? "Lyra" : "Kael";
            s.device = (online ? i == 1 : i == 0) ? CoopSeat::Device::Keyboard : CoopSeat::Device::Remote;
            s.color = coopColor(i);
            setup.seats.push_back(s);
        }
        auto game = makeCoopGame(*rig.g, setup, std::make_unique<EndingLink>(2, 60));
        Scene* first = game.get();
        rig.app.pushScene(std::move(game));
        UIContext& ui = rig.g->ui;
        for (int k = 0; k < 300 && !ui.navigable("coopend/again"); ++k) rig.app.runFrames(1);
        CHECK(ui.navigable("coopend/again"));  // never greyed (before: online and on the local network it was)
        ui.setFocus("coopend/again");
        rig.app.runFrames(2);
        rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN, 2);
        rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN, 40);  // twice during the fade: still one new attempt
        CHECK(rig.app.sceneCount() == 1);
        CHECK(rig.app.topScene() != first);  // one PC: a new attempt; online: the lobby on this level
        CHECK(!ui.navigable("coopend/again"));
        if (!online) {
            // One PC: the new attempt plays (its pause opens: a game, not a screen of the lobby).
            rig.app.runFrames(20);
            rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 4);
            CHECK(ui.navigable("coop/pause/resume"));
        }
    }
}

TEST_CASE("back in play by any rule: the view is theirs again (downed::viewBack)") {
    Rig rig;
    auto w = team(rig, 3, "");
    idle(*w, 60);
    // In play, watching nobody, followed: nothing to do.
    CHECK(!downed::viewBack(w.get(), 0, -1, 0, false));
    // In play but the camera on another player (watched while down), a seat watched, a spectator's camera: back.
    CHECK(downed::viewBack(w.get(), 0, -1, 2, false));
    CHECK(downed::viewBack(w.get(), 0, 2, 0, false));
    CHECK(downed::viewBack(w.get(), 0, -1, 0, true));
    // Down: what they watch is their choice.
    {
        GameWorld::PlayerScope s(*w, 0);
        w->playerAt(0).kill(*w);
    }
    idle(*w, 200);
    CHECK(w->member(0).presence == GameWorld::Presence::Down);
    CHECK(!downed::viewBack(w.get(), 0, 2, 2, false));
    CHECK(!downed::viewBack(nullptr, 0, 2, 2, false));
    CHECK(!downed::viewBack(w.get(), -1, 2, 2, false));
}

TEST_CASE("simulated raid: down, the administrator watches another group, their place is kept; revived, they are back on it") {
    Rig rig;
    raid::SimSetup setup;
    setup.players = 21;  // seven groups of 3
    setup.invincible = false;
    setup.botsInvincible = true;
    raid::RaidSimulation sim(rig.ws(), setup);
    CHECK(sim.begin());
    CHECK(sim.seated());
    CHECK(sim.viewed() == 0);
    for (int t = 0; t < 2 * kSimHz; ++t) sim.step(InputFrame{});
    raid::RaidRun& home = sim.group(0).session->run();
    GameWorld* own = home.worldOf(home.zoneOf(0));
    CHECK(own != nullptr);
    if (!own) return;
    {
        GameWorld::PlayerScope s(*own, 0);
        own->playerAt(0).kill(*own);
    }
    for (int t = 0; t < 2 * kSimHz && own->member(0).presence != GameWorld::Presence::Down; ++t) sim.step(InputFrame{});
    CHECK(own->member(0).presence == GameWorld::Presence::Down);
    // Watching another group while down: the place stays theirs (never freed, never the AI's).
    sim.watch(3);
    CHECK(!sim.seated());
    CHECK(sim.viewed() == 3);
    CHECK(sim.downHome() == 0);
    CHECK(sim.place() == 0);
    for (int t = 0; t < kSimHz; ++t) sim.step(InputFrame{});
    CHECK(own->member(0).presence == GameWorld::Presence::Down);  // its soul waits (not a free seat)
    CHECK(!sim.group(0).session->aiPlaysSeatZero());
    // An ally revives them (held « Interagir »: the simulated players do it): back on their place, the group shown theirs.
    int t = 0;
    for (; t < 120 * kSimHz && !sim.seated(); ++t) sim.step(InputFrame{});
    std::printf("  réanimé après %.1f s : place reprise (groupe montré %d)\n", static_cast<double>(t) / kSimHz, sim.viewed());
    CHECK(sim.seated());
    CHECK(sim.viewed() == 0);
    CHECK(sim.downHome() == -1);
    const GameWorld* back = home.worldOf(home.zoneOf(0));
    CHECK(back && back->member(0).presence == GameWorld::Presence::Playing);
    CHECK(!sim.group(0).session->autopilot());  // their own player, never the AI's (the time down never counted as AFK)
    // Watching their own group again while down: back on their place at once.
    {
        GameWorld* again = home.worldOf(home.zoneOf(0));
        GameWorld::PlayerScope s(*again, 0);
        again->playerAt(0).kill(*again);
    }
    for (int k = 0; k < 2 * kSimHz && home.worldOf(home.zoneOf(0))->member(0).presence != GameWorld::Presence::Down; ++k) sim.step(InputFrame{});
    sim.watch(2);
    CHECK(sim.downHome() == 0);
    sim.watch(0);
    CHECK(sim.seated());
    CHECK(sim.downHome() == -1);
}
