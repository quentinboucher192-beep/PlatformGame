// L'Outremonde, étape 2, its screens in the real game loop (headless): the block of the HUD kept on the screen wherever the
// player put it, the tab « Sac » of the pause at the keyboard.

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "engine/core/Application.h"
#include "engine/rendering/Text.h"
#include "game/GameServices.h"
#include "game/gameplay/GameWorld.h"
#include "game/outremonde/Commande.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "tests/TestFramework.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/OutremondeHud.h"
#include "ui/screens/OutremondeScreens.h"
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

    explicit Visite(int width = 1280, int height = 720) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        oublier();
        AppConfig cfg;
        cfg.headless = true;
        cfg.width = width;
        cfg.height = height;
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

// The last region's map read from the pause by a player who has already been to the edges of the world: the explored box
// stays the same, the time too, and the map shown must still be the new one.
TEST_CASE("outremonde écrans: the maps of every region read — each ordinary room on the pause's map at once, no hidden one") {
    Visite v;
    CHECK(v.game && v.game->world() && v.game->outremondePartie());
    if (!v.game || !v.game->world() || !v.game->outremondePartie()) return;
    outremonde::Partie& p = *v.game->outremondePartie();
    const outremonde::Layout layout = outremonde::Layout::of(v.game->world()->level());
    const ExploredMap& map = v.game->explored();
    // The last map is read in the Racines: Le Seuil is one room, a map is refused there.
    const auto racines = std::find_if(layout.rooms.begin(), layout.rooms.end(), [](const outremonde::Room& r) { return r.region == "racines" && r.kind == "salle"; });
    CHECK(racines != layout.rooms.end());
    if (racines == layout.rooms.end()) return;
    v.game->world()->player().teleportTo(racines->rect.center());
    const int here = layout.roomAt(v.game->world()->player().center());
    CHECK(here >= 0);
    if (here < 0) return;
    for (const outremonde::Region& r : layout.regions)
        if (r.id != layout.rooms[static_cast<size_t>(here)].region) p.etat.cartes.push_back(r.id);  // told to the game with the last one
    CHECK(p.etat.sac.ajouter(p.catalogue(), "carte", 1) == 0);
    CHECK(p.etat.sac.cases[0].id == "carte");
    Rect whole;
    for (const outremonde::Room& r : layout.rooms)
        if (r.kind != "cachee") whole = whole.empty() ? r.rect : whole.united(r.rect);
    for (const outremonde::Room& r : layout.rooms)
        if (r.kind != "cachee" && (r.rect.x == whole.x || r.rect.y == whole.y || r.rect.right() == whole.right() || r.rect.bottom() == whole.bottom()))
            const_cast<ExploredMap&>(map).mark(r.rect);
    const Rect box = map.seenBox();
    auto unseen = [&] {
        return std::count_if(layout.rooms.begin(), layout.rooms.end(), [&](const outremonde::Room& r) { return r.kind != "cachee" && !map.seenPoint(r.rect.center()); });
    };
    CHECK(unseen() > 0);

    v.app.pushScene(std::make_unique<PauseScene>(*v.g, *v.game));
    v.app.runFrames(5);
    auto drawn = [&](const std::string& start) {
        return std::any_of(v.dessines.begin(), v.dessines.end(), [&](const std::string& s) { return s.starts_with(start); });
    };
    CHECK(drawn("À la dernière balise") && !drawn("À la balise portable"));
    v.press(SDL_SCANCODE_E, SDLK_E);
    CHECK(PauseMenu::drawnLast() && PauseMenu::drawnLast()->tab() == 1);
    const MapPicture& picture = v.game->mapPicture();
    for (int i = 0; i < 300 && !(picture.complete && picture.waited >= 5); ++i) v.app.runFrames(5);
    CHECK(picture.complete && picture.waited >= 5);  // kept
    v.game->outremondeOrder(outremonde::Commande::utiliser(outremonde::kSac, 0).pack());
    CHECK(p.etat.cartes.size() == layout.regions.size());
    CHECK(map.seenBox() == box);
    v.dessines.clear();
    v.app.runFrames(2);
    CHECK(picture.waited <= 2);  // drawn again, with the rooms just revealed
    CHECK(drawn("Ce que tu as exploré, et les régions dont tu as lu la carte"));
    CHECK(!drawn("Seulement ce que vous avez"));

    CHECK(unseen() == 0);
    int inside = 0, leaked = 0;
    for (const outremonde::Room& r : layout.rooms) {
        if (r.kind != "cachee") continue;
        for (int row = 0; row < map.rows; ++row)
            for (int c = 0; c < map.cols; ++c) {
                if (!r.rect.containsRect({map.bounds.x + static_cast<float>(c) * map.cell, map.bounds.y + static_cast<float>(row) * map.cell, map.cell, map.cell})) continue;
                ++inside;
                if (map.at(c, row)) ++leaked;
            }
    }
    CHECK(inside > 0);
    CHECK(leaked == 0);

    // A portable beacon set: « Recommencer » says it goes there, and only once.
    p.etat.camp = true;
    v.dessines.clear();
    v.app.runFrames(2);
    CHECK(drawn("À la balise portable") && !drawn("À la dernière balise"));
}

// The shop with every ware it lists (11 at L'Épicerie, the ones not sold yet shown too for this measure), in French and
// in English, at 1280 x 720 and 1920 x 1080: every row on the screen, no row over another, no text over another nor
// out of the screen; ↓ reaches every ware and « Fermer ».
TEST_CASE("outremonde écrans: the shop holds all its wares — rows and texts measured, none over another, in both languages") {
    for (const char* lang : {"fr", "en"}) {
        for (const int height : {720, 1080}) {
            Visite v(height * 16 / 9, height);
            CHECK(v.game && v.game->world() && v.game->outremondePartie());
            if (!v.game || !v.game->outremondePartie()) return;
            v.g->settings.language = lang;
            v.g->applySettings();
            outremonde::Partie& p = *v.game->outremondePartie();
            p.etat.bourse = outremonde::kBourseMax;
            const outremonde::Boutique& shop = p.catalogue().boutiques()[0];
            CHECK(shop.articles.size() >= 11);
            int sold = 0;
            for (const std::string& a : shop.articles) {
                const outremonde::Objet* o = p.catalogue().objet(a);
                CHECK(o != nullptr);
                if (o && o->pret && o->prix > 0) ++sold;
                p.etat.sac.ajouter(p.catalogue(), a, 99);  // « ×n » at its widest beside each
            }
            CHECK(sold >= 9);
            std::vector<std::pair<std::string, Rect>> texts;
            v.app.text().setListener([&](std::string_view s, const Rect& box, const Rect&) { texts.emplace_back(std::string(s), box); });
            v.app.pushScene(makeOutremondeBoutique(*v.g, *v.game, 0));
            v.app.runFrames(20);
            texts.clear();
            v.app.runFrames(1);
            UIContext& ui = v.g->ui;
            const Rect screen{0.0f, 0.0f, ui.screenW(), ui.screenH()};
            std::vector<Rect> rows;
            for (int i = 0; i < sold; ++i) {
                Rect r;
                CHECK(ui.navigableRect("omshop/a" + std::to_string(i), r));
                rows.push_back(r);
            }
            Rect close;
            CHECK(ui.navigableRect("omshop/close", close));
            rows.push_back(close);
            for (size_t i = 0; i < rows.size(); ++i) {
                CHECK(rows[i].x >= screen.x && rows[i].y >= screen.y && rows[i].right() <= screen.right() + 0.5f && rows[i].bottom() <= screen.bottom() + 0.5f);
                for (size_t j = i + 1; j < rows.size(); ++j) CHECK(!rows[i].expanded(-0.5f).intersects(rows[j]));
            }
            // The texts of the shop (the game behind is dimmed: its HUD texts are told too, above the panel).
            const float top = rows.empty() ? 0.0f : rows.front().y;
            std::vector<std::pair<std::string, Rect>> mine;
            // The game is drawn first, the shop over it: the shop's rows begin at the first text inside its first row (a
            // HUD text of the game, hidden under the panel, may stand at the height of a row once the shop is tall).
            size_t first = 0;
            while (!rows.empty() && first < texts.size() && !rows.front().expanded(1.0f).containsRect(texts[first].second)) ++first;
            for (size_t i = first; i < texts.size(); ++i)
                if (texts[i].second.y >= top - 1.0f && texts[i].second.w > 0.0f) mine.push_back(texts[i]);
            CHECK(mine.size() >= static_cast<size_t>(2 * sold));
            for (size_t i = 0; i < mine.size(); ++i) {
                const Rect& a = mine[i].second;
                if (!(a.x >= -0.5f && a.right() <= screen.right() + 0.5f && a.bottom() <= screen.bottom() + 0.5f))
                    std::printf("  hors de l'écran (%s, %d) : %s\n", lang, height, mine[i].first.c_str());
                CHECK(a.x >= -0.5f && a.right() <= screen.right() + 0.5f && a.bottom() <= screen.bottom() + 0.5f);
                for (size_t j = i + 1; j < mine.size(); ++j) {
                    const bool over = a.expanded(-1.0f).intersects(mine[j].second.expanded(-1.0f));
                    if (over) std::printf("  se chevauchent (%s, %d) : « %s » et « %s »\n", lang, height, mine[i].first.c_str(), mine[j].first.c_str());
                    CHECK(!over);
                }
            }
            // The keyboard: ↓ goes through every ware, then « Fermer ».
            std::set<std::string> reached;
            for (int i = 0; i < 3 * sold + 6; ++i) {
                for (int k = 0; k < sold; ++k)
                    if (ui.focused("omshop/a" + std::to_string(k))) reached.insert("a" + std::to_string(k));
                if (ui.focused("omshop/close")) reached.insert("close");
                v.press(SDL_SCANCODE_DOWN, SDLK_DOWN);
            }
            CHECK(reached.size() == static_cast<size_t>(sold) + 1);
            v.app.text().setListener(nullptr);
        }
    }
}
