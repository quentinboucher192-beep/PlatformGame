// 2.192: L'Outremonde, étape 2, in the real game loop (headless): what a visit left by any way keeps — the hearts, the
// last life lost —, what the arrival tells, and nothing opened over a game that is leaving.

#include <SDL3/SDL.h>

#include <cmath>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>

#include "engine/core/Application.h"
#include "game/GameServices.h"
#include "game/gameplay/GameWorld.h"
#include "game/outremonde/ObjetsMonde.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "tests/TestFramework.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"

using namespace cosmic;
using outremonde::Etat;
using outremonde::Save;

namespace {
/// A scene that draws nothing: where the player leaves to.
struct Vide : Scene {
    void render(float) override {}
};

Vec2 pieds(const LevelObject& o) { return {o.rect.center().x, o.rect.bottom()}; }

const LevelObject* objet(const LevelData& l, const std::string& type, const std::string& label = {}) {
    for (const LevelObject& o : l.objects)
        if (o.type == type && (label.empty() || o.propStr("label") == label)) return &o;
    return nullptr;
}

bool pres(const GameWorld& w, Vec2 at) {
    const Vec2 p = w.player().feet();
    return std::abs(p.x - at.x) < 24.0f && std::abs(p.y - at.y) < 48.0f;
}

/// The title shown to the player (one at a time), "" when none.
std::string titre(GameWorld& w) {
    for (const WorldMessage& m : w.messages())
        if (m.style == WorldMessage::Style::Title) return m.text;
    return {};
}

/// The visit on top of the stack, null when it is another scene.
GameScene* visite(Application& app) { return dynamic_cast<GameScene*>(app.topScene()); }

GameScene* entrer(Application& app, GameServices& g, PlayOptions opt = {}) {
    std::unique_ptr<Scene> scene = makeOutremonde(g, std::move(opt));
    CHECK(scene != nullptr);
    GameScene* game = static_cast<GameScene*>(scene.get());
    app.pushScene(std::move(scene));
    app.runFrames(20);
    CHECK(game->world() && game->outremondePartie());
    return game;
}

void sortir(Application& app) {
    while (app.topScene()) {
        app.popScene();
        app.runFrames(2);
    }
}

/// The game loop, from a save whose last balise is a sanctuary's (no enemy there), Nova as `etat` says.
template <class F>
void boucle(const Etat& etat, F jouer) {
    const std::optional<LevelData> level = outremonde::loadLevel();
    CHECK(level.has_value());
    const LevelObject* balise = objet(*level, "checkpoint", "Sanctuaire");
    const LevelObject* depart = objet(*level, "player_start");
    CHECK(balise && depart);
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    std::error_code ec;
    std::filesystem::remove(Save::file(), ec);
    Save s;
    s.balise = balise->id;
    s.objets = etat.toJson();
    CHECK(s.write());
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 960;
    cfg.height = 540;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    {
        GameServices g(app);
        g.loadAll();
        jouer(app, g, *balise, *depart);
        sortir(app);
    }
    app.shutdown();
    std::filesystem::remove(Save::file(), ec);
}
}  // namespace

TEST_CASE("outremonde boucle: coming back to a balise, or « Recommencer », heals nothing") {
    Etat etat;
    etat.sante = 1;
    boucle(etat, [](Application& app, GameServices& g, const LevelObject& balise, const LevelObject&) {
        GameScene* game = entrer(app, g);
        CHECK(titre(*game->world()) == "Les Racines suspendues");  // the region, when the arrival has nothing else to tell
        app.runFrames(60);
        CHECK(pres(*game->world(), pieds(balise)));
        CHECK(game->world()->player().maxHealth() == outremonde::kCoeursDepart);
        CHECK(game->world()->player().health == 1);
        game->restart();
        for (int i = 0; i < 60 && app.topScene() == game; ++i) app.runFrames(5);
        app.runFrames(60);
        GameScene* again = visite(app);
        CHECK(again && again != game && again->world());
        CHECK(pres(*again->world(), pieds(balise)));
        CHECK(again->world()->player().health == 1);
        CHECK(Save::load().balise == balise.id);
    });
}

TEST_CASE("outremonde boucle: the last life lost, « Plus de vies » is told at the Seuil") {
    Etat etat;
    etat.vies = 1;
    boucle(etat, [](Application& app, GameServices& g, const LevelObject&, const LevelObject& depart) {
        GameScene* game = entrer(app, g);
        game->world()->player().kill(*game->world());
        for (int i = 0; i < 60 && app.topScene() == game; ++i) app.runFrames(5);
        app.runFrames(20);
        GameScene* again = visite(app);
        CHECK(again && again != game && again->world() && again->outremondePartie());
        CHECK(pres(*again->world(), pieds(depart)));
        CHECK(again->outremondePartie()->etat.vies == outremonde::kViesDepart);
        CHECK(titre(*again->world()) == "Plus de vies");  // the region's name did not take its place
    });
}

TEST_CASE("outremonde boucle: the last life lost, leaving during the fall still leads to the Seuil") {
    Etat etat;
    etat.vies = 1;
    boucle(etat, [](Application& app, GameServices& g, const LevelObject&, const LevelObject& depart) {
        GameScene* game = entrer(app, g);
        game->world()->player().kill(*game->world());
        app.runFrames(10);
        CHECK(app.topScene() == game);  // still falling
        CHECK(Save::load().balise.empty());
        sortir(app);
        const Save s = Save::load();
        CHECK(s.balise.empty());
        CHECK(Etat::fromJson(s.objets, 0).vies == outremonde::kViesDepart);
        GameScene* again = entrer(app, g);
        CHECK(pres(*again->world(), pieds(depart)));
        CHECK(titre(*again->world()) == "Plus de vies");
    });
}

TEST_CASE("outremonde boucle: the pause and the shop open, but never over a game that is leaving") {
    boucle(Etat{}, [](Application& app, GameServices& g, const LevelObject&, const LevelObject&) {
        PlayOptions opt;
        opt.openPause = true;
        GameScene* game = entrer(app, g, std::move(opt));
        CHECK(app.sceneCount() == 2);  // the pause
        app.popScene();
        app.runFrames(3);
        CHECK(app.topScene() == game);
        GameWorld& w = *game->world();
        const LevelObject* shop = objet(w.level(), outremonde::kMarchand);
        CHECK(shop != nullptr);
        w.startAt(pieds(*shop));
        app.runFrames(30);
        w.emit(shop->id, outremonde::kOuvrirBoutique);
        app.runFrames(3);
        CHECK(app.sceneCount() == 2);
        app.popScene();
        app.runFrames(3);
        CHECK(app.topScene() == game);
        // Leaving: asked for during the fade, the shop would open after it, over a game already destroyed.
        app.switchScene(std::make_unique<Vide>(), 0.4f);
        app.runFrames(3);
        CHECK(app.topScene() == game);
        w.emit(shop->id, outremonde::kOuvrirBoutique);
        app.runFrames(90);
        CHECK(app.sceneCount() == 1);
        CHECK(dynamic_cast<Vide*>(app.topScene()) != nullptr);
    });
}
