// L'Outremonde, étape 2, its screens in the real game loop (headless): the block of the HUD kept on the screen wherever the
// player put it, the tab « Sac » of the pause at the keyboard.

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/rendering/Text.h"
#include "game/GameServices.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/outremonde/Commande.h"
#include "game/outremonde/Monde.h"
#include "game/outremonde/ObjetsMonde.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "tests/TestFramework.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/OutremondeCoffre.h"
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
    etat.barre[0] = "fiole";
    UIContext& ui = v.g->ui;
    const float W = ui.screenW();
    for (const float k : {0.6f, 1.0f, 1.4f}) {
        const Rect left = outremonde::hudZone(ui, *v.game->world(), {0.0f, 40.0f}, k), right = outremonde::hudZone(ui, *v.game->world(), {W, 40.0f}, k);
        CHECK_NEAR(left.x, 0.0f, 0.5f);
        CHECK_NEAR(right.right(), W, 0.5f);
        CHECK_NEAR(outremonde::hudZone(ui, *v.game->world(), {W * 0.5f, 40.0f}, k).center().x, W * 0.5f, 0.5f);  // its usual place
    }
}

TEST_CASE("outremonde écrans: the bag at the keyboard — an object of the first row used, the buttons with ← →, the bar of objects") {
    Visite v;
    CHECK(v.game && v.game->outremondePartie());
    outremonde::Partie& p = *v.game->outremondePartie();
    UIContext& ui = v.g->ui;
    CHECK(p.etat.sac.ajouter(p.catalogue(), "bombe", 2) == 0);
    CHECK(p.etat.sac.cases[0].id == "bombe");
    p.etat.barre = {};
    p.etat.barre[0] = "bombe";
    v.app.pushScene(std::make_unique<PauseScene>(*v.g, *v.game));
    v.app.runFrames(5);
    v.press(SDL_SCANCODE_E, SDLK_E);
    v.press(SDL_SCANCODE_E, SDLK_E);  // Partie, Carte, Sac
    CHECK(PauseMenu::drawnLast() && PauseMenu::drawnLast()->tab() == 2);
    CHECK(v.descendre("sac0"));
    const std::string touche = "Case 1 de la barre : touche 1 pour l'utiliser en jeu.";
    v.dessines.clear();
    v.app.runFrames(2);
    CHECK(v.dessines.count(touche) == 1);  // pinned: its key
    // Picked up, then ↓ through the other rows: the buttons still act on it.
    v.press(SDL_SCANCODE_RETURN, SDLK_RETURN);
    v.dessines.clear();
    v.app.runFrames(2);
    CHECK(v.dessines.count(touche) == 0);  // the line says where it can go
    CHECK(v.descendre("sacuse"));
    // Taken off the bar, then pinned again from its button: put down, its key shown at once.
    v.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
    v.press(SDL_SCANCODE_RETURN, SDLK_RETURN);
    CHECK(p.etat.barre[0].empty());
    v.press(SDL_SCANCODE_RETURN, SDLK_RETURN);
    CHECK(p.etat.barre[0] == "bombe");
    v.dessines.clear();
    v.app.runFrames(2);
    CHECK(v.dessines.count(touche) == 1);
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
    // None left: kept on the bar; its row over the grid empties the slot chosen.
    CHECK(p.etat.barre[0] == "bombe");
    for (int i = 0; i < 20 && !ui.focused("pause/sacbarre"); ++i) v.press(SDL_SCANCODE_UP, SDLK_UP);
    CHECK(ui.focused("pause/sacbarre"));
    v.press(SDL_SCANCODE_RETURN, SDLK_RETURN);
    CHECK(p.etat.barre[0].empty());
    // An object picked up in the grid, then a slot of the bar chosen: pinned there.
    CHECK(p.etat.sac.ajouter(p.catalogue(), "fiole", 1) == 0);
    CHECK(v.descendre("sac0"));
    const auto fiole = std::find_if(p.etat.sac.cases.begin(), p.etat.sac.cases.end(), [](const outremonde::Pile& c) { return c.id == "fiole"; });
    CHECK(fiole == p.etat.sac.cases.begin());
    v.press(SDL_SCANCODE_RETURN, SDLK_RETURN);
    v.press(SDL_SCANCODE_UP, SDLK_UP);
    CHECK(ui.focused("pause/sacbarre"));
    v.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
    v.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
    v.press(SDL_SCANCODE_RETURN, SDLK_RETURN);
    CHECK(p.etat.barre[2] == "fiole");
}

TEST_CASE("outremonde écrans: the bar of objects in the world — a new object pinned by itself, used by its key, kept when none are left") {
    Visite v;
    CHECK(v.game && v.game->outremondePartie());
    outremonde::Partie& p = *v.game->outremondePartie();
    p.etat.barre = {};
    CHECK(p.etat.sac.ajouter(p.catalogue(), "bombe", 2) == 0);
    v.app.runFrames(4);
    const auto at = std::find(p.etat.barre.begin(), p.etat.barre.end(), "bombe");
    CHECK(at != p.etat.barre.end());  // a usable object new in the bag: in the first free slot
    if (at == p.etat.barre.end()) return;
    const size_t i = static_cast<size_t>(at - p.etat.barre.begin());
    CHECK(std::count(p.etat.barre.begin(), p.etat.barre.end(), "bombe") == 1);
    auto touche = [&] { v.press(static_cast<SDL_Scancode>(SDL_SCANCODE_1 + i), static_cast<SDL_Keycode>(SDLK_1 + i)); };
    touche();
    CHECK(p.etat.sac.compte("bombe") == 1);
    CHECK(p.etat.choisie == static_cast<int>(i));
    touche();
    CHECK(p.etat.sac.compte("bombe") == 0);
    CHECK(p.etat.barre[i] == "bombe");  // greyed, until one is picked up again
    // Taken off, then picked up again after none were left: new, pinned again; taken off while some are left: it stays off.
    p.etat.barre[i].clear();
    CHECK(p.etat.sac.ajouter(p.catalogue(), "bombe", 1) == 0);
    v.app.runFrames(4);
    CHECK(std::count(p.etat.barre.begin(), p.etat.barre.end(), "bombe") == 1);
    std::fill(p.etat.barre.begin(), p.etat.barre.end(), std::string());
    v.app.runFrames(4);
    CHECK(std::count(p.etat.barre.begin(), p.etat.barre.end(), "bombe") == 0);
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
    CHECK(!map.anyKnownOnly());
    CHECK(!drawn("Vue sur une carte"));  // nothing known from a map yet: no such line in the legend
    const auto seenCells = [&] { return std::count_if(map.seen.begin(), map.seen.end(), [](uint8_t c) { return c != 0; }); };
    const auto before = seenCells();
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

    // The rooms she has not been to are known from the map only: under a veil on the map, with their line in the legend;
    // the room she stands in and the ones she saw are not; a room she then enters is hers; the save keeps what she saw.
    CHECK(map.anyKnownOnly());
    CHECK(drawn("Vue sur une carte"));
    CHECK(seenCells() > before);
    const auto cellOf = [&](Vec2 at) {
        return std::pair<int, int>{static_cast<int>(std::floor((at.x - map.bounds.x) / map.cell)), static_cast<int>(std::floor((at.y - map.bounds.y) / map.cell))};
    };
    // (A room of the world's edge, seen before the map was read: still hers.)
    const auto edge = std::find_if(layout.rooms.begin(), layout.rooms.end(), [&](const outremonde::Room& r) { return r.kind != "cachee" && r.rect.x == whole.x; });
    CHECK(edge != layout.rooms.end());
    if (edge != layout.rooms.end()) {
        const auto c = cellOf(edge->rect.center());
        CHECK(map.at(c.first, c.second) && !map.knownOnly(c.first, c.second));
    }
    const std::vector<uint8_t> hers = map.seenOnly();
    CHECK(std::count(hers.begin(), hers.end(), uint8_t{1}) == before);
    CHECK(std::none_of(hers.begin(), hers.end(), [](uint8_t c) { return c > 1; }));
    const auto away = std::find_if(layout.rooms.begin(), layout.rooms.end(), [&](const outremonde::Room& r) {
        const auto c = cellOf(r.rect.center());
        return r.kind != "cachee" && map.knownOnly(c.first, c.second);
    });
    CHECK(away != layout.rooms.end());
    if (away != layout.rooms.end()) {
        const auto c = cellOf(away->rect.center());
        const_cast<ExploredMap&>(map).markKnown(away->rect);  // a map read again: nothing changes
        CHECK(map.knownOnly(c.first, c.second));
        const_cast<ExploredMap&>(map).mark(away->rect);       // she goes there
        CHECK(map.at(c.first, c.second) && !map.knownOnly(c.first, c.second));
        const_cast<ExploredMap&>(map).markKnown(away->rect);  // and it stays hers
        CHECK(!map.knownOnly(c.first, c.second));
    }

    // A portable beacon set: « Recommencer » says it goes there, and only once.
    p.etat.camp = true;
    v.dessines.clear();
    v.app.runFrames(2);
    CHECK(drawn("À la balise portable") && !drawn("À la dernière balise"));
}

// 99 lives, the fullest purse, a bag of 48 slots with six lent slots taken back full: the HUD in game, then the « Sac »
// tab of the pause (its line « Armure » included), in French and in English, at 1280 x 720 and 960 x 540 — no text
// over another, none out of the screen.
TEST_CASE("outremonde écrans: 99 lives and a bag of 48 slots — the HUD and the « Sac » tab, no text over another, both languages, two sizes") {
    using Texts = std::vector<std::pair<std::string, Rect>>;
    for (const char* lang : {"fr", "en"}) {
        for (const int height : {720, 540}) {
            Visite v(height * 16 / 9, height);
            CHECK(v.game && v.game->world() && v.game->outremondePartie());
            if (!v.game || !v.game->outremondePartie()) return;
            v.g->settings.language = lang;
            v.g->applySettings();
            outremonde::Partie& p = *v.game->outremondePartie();
            p.etat.vies = outremonde::kViesMax;
            p.etat.bourse = outremonde::kBourseMax;
            p.etat.capacite = outremonde::kSacMax - outremonde::kPocheCases;
            p.bonusCases(outremonde::kPocheCases);
            v.app.runFrames(3);
            CHECK(p.capaciteSac() == outremonde::kSacMax);
            for (const char* id : {"fiole", "gfiole", "bombe", "fgivre", "retour", "carte", "balise", "etoile"})
                for (int k = 0; k < 6; ++k) {
                    const auto free = std::find_if(p.etat.sac.cases.begin(), p.etat.sac.cases.end(), [](const outremonde::Pile& c) { return c.vide(); });
                    if (free != p.etat.sac.cases.end()) *free = outremonde::Pile{id, 1 + k};
                }
            p.etat.barre[0] = "bombe";
            p.etat.boussole = outremonde::kBoussolePas;  // a Boussole des secrets at work: one group more in the HUD, at its widest (« 10:00 »)
            p.bonusCases(0);  // the lent slots taken back, full: six slots « en trop »
            v.app.runFrames(3);
            CHECK(p.etat.sac.taille() > p.etat.sac.accueil());
            UIContext& ui = v.g->ui;
            const Rect screen{0.0f, 0.0f, ui.screenW(), ui.screenH()};
            Texts texts;
            v.app.text().setListener([&](std::string_view s, const Rect& box, const Rect&) { texts.emplace_back(std::string(s), box); });
            auto faults = [&](const Texts& mine, const char* what) {
                int n = 0;
                for (size_t i = 0; i < mine.size(); ++i) {
                    const Rect& a = mine[i].second;
                    if (a.w <= 0.0f) continue;
                    if (!(a.x >= -0.5f && a.y >= -0.5f && a.right() <= screen.right() + 0.5f && a.bottom() <= screen.bottom() + 0.5f)) {
                        std::printf("  hors de l'écran (%s, %s, %d) : %s\n", what, lang, height, mine[i].first.c_str());
                        ++n;
                    }
                    for (size_t j = i + 1; j < mine.size(); ++j) {
                        const Rect& b = mine[j].second;
                        if (b.w <= 0.0f || (mine[i].first == mine[j].first && std::abs(a.x - b.x) < 3.0f && std::abs(a.y - b.y) < 3.0f)) continue;  // drawn twice
                        if (a.expanded(-1.0f).intersects(b.expanded(-1.0f))) {
                            std::printf("  se chevauchent (%s, %s, %d) : « %s » et « %s »\n", what, lang, height, mine[i].first.c_str(), mine[j].first.c_str());
                            ++n;
                        }
                    }
                }
                return n;
            };
            // The HUD in game.
            texts.clear();
            v.app.runFrames(1);
            const Texts hud = texts;
            CHECK(std::any_of(hud.begin(), hud.end(), [](const auto& t) { return t.first.find("99") != std::string::npos; }));
            CHECK(std::any_of(hud.begin(), hud.end(), [](const auto& t) { return t.first == "10:00" || t.first == "9:59"; }));  // the compass, what it has left
            CHECK(faults(hud, "HUD") == 0);
            // The « Sac » tab: what the pause writes (the game under it is told first, the same texts at the same places).
            v.app.pushScene(std::make_unique<PauseScene>(*v.g, *v.game));
            v.app.runFrames(5);
            v.press(SDL_SCANCODE_E, SDLK_E);
            v.press(SDL_SCANCODE_E, SDLK_E);
            CHECK(PauseMenu::drawnLast() && PauseMenu::drawnLast()->tab() == 2);
            for (const char* focus : {"sac0", "sacuse"}) {
                if (std::string(focus) == "sac0") CHECK(v.descendre("sac0"));
                else v.press(SDL_SCANCODE_RETURN, SDLK_RETURN);  // an object picked up: its buttons, its card
                v.app.runFrames(2);
                texts.clear();
                v.app.runFrames(1);
                Texts mine;
                for (const auto& t : texts)
                    if (std::none_of(hud.begin(), hud.end(), [&](const auto& h) { return h.first == t.first && std::abs(h.second.x - t.second.x) < 1.0f && std::abs(h.second.y - t.second.y) < 1.0f; }))
                        mine.push_back(t);
                CHECK(mine.size() >= 10);
                // The vif's row « Armure » is one of the texts measured (as written in this language), and can be reached.
                const std::string armure = i18n::tr("Armure");
                CHECK(std::any_of(mine.begin(), mine.end(), [&](const auto& t) { return t.first == armure; }));
                Rect row;
                CHECK(ui.navigableRect("pause/sacarmure", row));
                CHECK(faults(mine, focus) == 0);
            }
            v.app.text().setListener(nullptr);
        }
    }
}

// The save and a region's map: what is written is what she saw (the rooms of the map are told again from the list of
// maps read at the next visit); a save of 2.193 or 2.194, which wrote those rooms as seen, shows them under the veil
// too — the rooms she entered stay hers, and nothing is lost when it is written again.
TEST_CASE("outremonde écrans: a region's map and the save — only what she saw is kept, the next visit veils the rest again, a 2.194 save too") {
    Visite v;
    CHECK(v.game && v.game->world() && v.game->outremondePartie());
    if (!v.game || !v.game->world() || !v.game->outremondePartie()) return;
    const outremonde::Layout layout = outremonde::Layout::of(v.game->world()->level());
    const auto racines = std::find_if(layout.rooms.begin(), layout.rooms.end(), [](const outremonde::Room& r) { return r.region == "racines" && r.kind == "salle"; });
    CHECK(racines != layout.rooms.end());
    if (racines == layout.rooms.end()) return;
    {
        outremonde::Partie& p = *v.game->outremondePartie();
        v.game->world()->player().teleportTo(racines->rect.center());
        v.app.runFrames(4);
        CHECK(p.etat.sac.ajouter(p.catalogue(), "carte", 1) == 0);
        v.game->outremondeOrder(outremonde::Commande::utiliser(outremonde::kSac, 0).pack());
        CHECK(p.etat.cartes == std::vector<std::string>({"racines"}));
        v.app.runFrames(4);
    }
    const auto count = [](const std::vector<uint8_t>& cells, uint8_t value) { return std::count(cells.begin(), cells.end(), value); };
    const ExploredMap first = v.game->explored();
    CHECK(first.anyKnownOnly());
    const auto seen1 = count(first.seen, 1), known1 = count(first.seen, 2);
    CHECK(seen1 > 0);
    CHECK(known1 > 0);
    // Written: what she saw, nothing of the map's rooms.
    outremonde::Save save = outremonde::Save::load();
    // 2.208: the world in two files — the map written is the whole world's: this file at its corner, the depths below
    // it, never seen from here.
    const outremonde::Monde monde = outremonde::Monde::lire();
    CHECK(!monde.fichiers.empty());
    if (!monde.fichiers.empty())
        CHECK((save.mapX == static_cast<int>(monde.fichiers[0].origine.x) && save.mapY == static_cast<int>(monde.fichiers[0].origine.y) && save.mapCols == first.cols));
    CHECK(save.map.size() >= first.seen.size());
    if (save.map.size() >= first.seen.size()) CHECK(std::all_of(save.map.begin() + static_cast<std::ptrdiff_t>(first.seen.size()), save.map.end(), [](uint8_t c) { return c == 0; }));
    CHECK(count(save.map, 1) > 0);
    CHECK(count(save.map, 1) <= seen1);  // (written at the order; the camera has seen a little more since)
    for (size_t k = 0; k < save.map.size() && k < first.seen.size(); ++k)
        if (save.map[k] == 1) CHECK(first.seen[k] == 1);  // never a cell of the map alone
    CHECK(count(save.map, 2) == 0);
    CHECK(outremonde::Etat::fromJson(save.objets, 0).cartes == std::vector<std::string>({"racines"}));
    const auto cellOf = [&](Vec2 at) {
        return static_cast<size_t>(static_cast<int>(std::floor((at.y - first.bounds.y) / first.cell)) * first.cols + static_cast<int>(std::floor((at.x - first.bounds.x) / first.cell)));
    };
    auto visit = [&]() -> GameScene* {
        while (v.app.topScene()) {
            v.app.popScene();
            v.app.runFrames(2);
        }
        std::unique_ptr<Scene> scene = makeOutremonde(*v.g);
        GameScene* game = static_cast<GameScene*>(scene.get());
        if (scene) v.app.pushScene(std::move(scene));
        v.app.runFrames(20);
        v.game = game;
        return game;
    };
    // The next visit: the same rooms under the veil again, what she saw still hers.
    {
        const outremonde::Save before = outremonde::Save::load();
        GameScene* game = visit();
        CHECK(game && game->world() && game->outremondePartie());
        if (!game || !game->outremondePartie()) return;
        const ExploredMap& map = game->explored();
        CHECK(map.anyKnownOnly());
        for (size_t k = 0; k < before.map.size() && k < map.seen.size(); ++k)
            if (before.map[k] == 1) CHECK(map.seen[k] == 1);
        CHECK(count(map.seen, 2) >= known1 - 8);  // (the room she starts in may be seen now)
    }
    // A save of 2.194: the rooms of the map written as seen. Read by this version: never entered, under the veil;
    // entered, as they were; and written again, nothing she saw is lost.
    {
        outremonde::Save old = outremonde::Save::load();
        const std::set<std::string> entered = old.visited;
        CHECK(!entered.empty());
        const std::vector<uint8_t> hers = old.map;
        int written = 0;
        for (const outremonde::Room& r : layout.rooms) {
            if (r.region != "racines" || r.kind == "cachee") continue;
            ExploredMap whole = first;
            whole.seen = old.map;
            whole.mark(r.rect);
            old.map = whole.seen;
            ++written;
        }
        CHECK(written > 1);
        CHECK(count(old.map, 1) > count(hers, 1));
        while (v.app.topScene()) {
            v.app.popScene();
            v.app.runFrames(2);
        }
        CHECK(old.write());
        GameScene* game = visit();
        CHECK(game && game->world() && game->outremondePartie());
        if (!game || !game->outremondePartie()) return;
        const ExploredMap& map = game->explored();
        CHECK(map.anyKnownOnly());
        int veiled = 0, kept = 0;
        for (const outremonde::Room& r : layout.rooms) {
            if (r.region != "racines" || r.kind == "cachee") continue;
            const size_t k = cellOf(r.rect.center());
            if (k >= map.seen.size()) continue;
            if (entered.contains(r.id)) {
                CHECK(map.seen[k] == old.map[k]);  // as written
                ++kept;
            } else {
                CHECK(map.seen[k] == 2);
                ++veiled;
            }
        }
        CHECK(veiled > 0);
        for (size_t k = 0; k < hers.size() && k < map.seen.size(); ++k)
            if (hers[k] == 1) CHECK(map.seen[k] == 1);  // what she saw herself, before the map
        // Written again by this version: still everything she saw, and no cell of the map alone.
        game->world()->player().teleportTo(game->world()->player().center());
        outremonde::Partie& p = *game->outremondePartie();
        p.gagnerEclats(*game->world(), 1);
        game->outremondeOrder(outremonde::Commande::utiliser(outremonde::kSac, 0).pack());  // an order: the scene follows and saves
        v.app.runFrames(4);
        const outremonde::Save again = outremonde::Save::load();
        CHECK(again.visited == entered);
        for (size_t k = 0; k < hers.size() && k < again.map.size(); ++k)
            if (hers[k] == 1) CHECK(again.map[k] == 1);
        // The file was written again: the rooms of the map have left what she saw, and what it keeps is what the
        // game's map holds as seen.
        CHECK(count(again.map, 1) < count(old.map, 1));
        for (size_t k = 0; k < again.map.size() && k < game->explored().seen.size(); ++k)
            if (again.map[k] == 1) CHECK(game->explored().seen[k] == 1);
    }
}

// A portable balise for real, in the game's own loop: set at the stall of the Seuil, a life lost brings Nova back there —
// once; the life lost after that one brings her back to the last balise.
TEST_CASE("outremonde écrans: a portable balise — a life lost brings her back where it was set, once; the next one to the last balise") {
    Visite v;
    CHECK(v.game && v.game->world() && v.game->outremondePartie());
    if (!v.game || !v.game->world() || !v.game->outremondePartie()) return;
    auto scene = [&] { return dynamic_cast<GameScene*>(v.app.topScene()); };
    const auto& objects = v.game->world()->level().objects;
    const auto stall = std::find_if(objects.begin(), objects.end(), [](const LevelObject& o) { return o.type == outremonde::kMarchand; });
    CHECK(stall != objects.end());
    if (stall == objects.end()) return;
    const Vec2 home = v.game->world()->player().feet();  // where a visit starts: the Seuil's balise
    const Vec2 place{stall->rect.center().x, stall->rect.bottom()};
    CHECK(std::abs(place.x - home.x) > 96.0f);
    v.game->world()->startAt(place);
    for (int i = 0; i < 40 && !v.game->world()->player().grounded(); ++i) v.app.runFrames(3);
    CHECK(v.game->world()->player().grounded());
    outremonde::Partie& p = *v.game->outremondePartie();
    CHECK(p.etat.sac.ajouter(p.catalogue(), "balise", 1) == 0);
    v.game->outremondeOrder(outremonde::Commande::utiliser(outremonde::kSac, 0).pack());
    CHECK(p.etat.camp);
    CHECK(p.etat.sac.compte("balise") == 0);
    const Vec2 camp{p.etat.campX, p.etat.campY};
    CHECK(std::abs(camp.x - place.x) < 24.0f);
    const int lives = p.etat.vies;
    CHECK(lives >= 3);
    // She walks away, and falls: `expected` lives, the visit made again.
    auto lose = [&](int expected) {
        GameScene* g = scene();
        if (!g || !g->world()) return false;
        g->world()->startAt(home);
        v.app.runFrames(10);
        g->world()->player().kill(*g->world());
        for (int i = 0; i < 120; ++i) {
            v.app.runFrames(10);
            GameScene* now = scene();
            if (now && now->world() && now->outremondePartie() && now->outremondePartie()->etat.vies == expected && now->world()->player().alive() &&
                !now->outremondeLeaving())
                break;
        }
        v.app.runFrames(40);
        GameScene* now = scene();
        return now && now->world() && now->outremondePartie() && now->outremondePartie()->etat.vies == expected && now->world()->player().alive();
    };
    CHECK(lose(lives - 1));
    if (GameScene* g = scene(); g && g->world() && g->outremondePartie()) {
        const Vec2 at = g->world()->player().feet();
        CHECK(std::abs(at.x - camp.x) < 24.0f);
        CHECK(std::abs(at.y - camp.y) < 48.0f);
        CHECK(!g->outremondePartie()->etat.camp);  // used up
        CHECK(!outremonde::Etat::fromJson(outremonde::Save::load().objets, 0).camp);
    }
    CHECK(lose(lives - 2));
    if (GameScene* g = scene(); g && g->world()) {
        const Vec2 at = g->world()->player().feet();
        CHECK(std::abs(at.x - camp.x) > 48.0f);  // not there again
        CHECK(std::abs(at.x - home.x) < 48.0f);  // the last balise
    }
}

// The shop: as sold (one column, at 960 x 540, 1280 x 720 and 1920 x 1080), then filled by the test until two columns
// are needed, then until rows of one line are (960 x 540 and 1280 x 720), in French and in English: every row on the
// screen, no row over another, no text over another nor out of the screen; the keyboard reaches every ware and « Fermer ».
TEST_CASE("outremonde écrans: the shop holds all its wares — one column, two, then short rows; none over another, in both languages") {
    // The shop as sold (one column), then filled until two columns are needed (16 wares), then until two columns of
    // whole rows are not enough (24 wares: rows of one line). The catalogue is the game's: given back as it was.
    struct Fill {
        std::vector<std::string>& articles;
        std::vector<std::string> kept;
        explicit Fill(std::vector<std::string>& a) : articles(a), kept(a) {}
        ~Fill() { articles = kept; }
    };
    struct Cas {
        int height, wares;  // wares 0: the shop as it is
    };
    const Cas cas[] = {{540, 0}, {720, 0}, {1080, 0}, {540, 16}, {720, 16}, {540, 24}, {720, 24}};
    for (const char* lang : {"fr", "en"}) {
        std::map<int, float> wholeRow;  // by height of window
        for (const Cas& c : cas) {
            const int height = c.height;
            Visite v(height * 16 / 9, height);
            CHECK(v.game && v.game->world() && v.game->outremondePartie());
            if (!v.game || !v.game->outremondePartie()) return;
            v.g->settings.language = lang;
            v.g->applySettings();
            outremonde::Partie& p = *v.game->outremondePartie();
            p.etat.bourse = outremonde::kBourseMax;
            const outremonde::Boutique& shop = p.catalogue().boutiques()[0];
            Fill fill(const_cast<std::vector<std::string>&>(shop.articles));
            CHECK(shop.articles.size() >= 9);
            auto soldOf = [&] {
                int n = 0;
                for (const std::string& a : shop.articles)
                    if (const outremonde::Objet* o = p.catalogue().objet(a); o && o->pret && o->prix > 0) ++n;
                return n;
            };
            const int natural = soldOf();
            CHECK(natural >= 8);
            for (size_t k = 0; c.wares > 0 && soldOf() < c.wares && k < 200; ++k) {
                const std::string again = fill.kept[k % fill.kept.size()];
                if (const outremonde::Objet* o = p.catalogue().objet(again); o && o->pret && o->prix > 0) fill.articles.push_back(again);
            }
            const int sold = soldOf();
            if (c.wares > 0) CHECK(sold == c.wares);
            for (const std::string& a : fill.kept) {
                CHECK(p.catalogue().objet(a) != nullptr);
                p.etat.sac.ajouter(p.catalogue(), a, 99);  // « ×n » at its widest beside each
            }
            std::vector<std::pair<std::string, Rect>> texts;
            v.app.text().setListener([&](std::string_view s, const Rect& box, const Rect&) { texts.emplace_back(std::string(s), box); });
            v.app.pushScene(makeOutremondeBoutique(*v.g, *v.game, 0));
            v.app.runFrames(8);  // its opening (0.2 s at 30 images a second), no more: the world is drawn again under it
            texts.clear();
            v.app.runFrames(1);
            // The game waits under the shop, dimmed and covered by its panel: what it writes (its HUD, a room's name)
            // is told first, before the shop's own purse (the first thing the shop writes) — not the shop's texts.
            {
                const std::string purse = i18n::tr(outremonde::nombre(p.etat.bourse));  // as written in this language (« 999,999 »)
                size_t last = texts.size();
                for (size_t i = 0; i < texts.size(); ++i)
                    if (texts[i].first == purse) last = i;
                if (last >= texts.size()) {
                    std::printf("  bourse « %s » absente (%s, %d, %d), %zu textes :", purse.c_str(), lang, height, c.wares, texts.size());
                    for (const auto& t : texts) std::printf(" [%s]", t.first.c_str());
                    std::printf("\n");
                }
                CHECK(last < texts.size());
                if (last < texts.size()) texts.erase(texts.begin(), texts.begin() + static_cast<std::ptrdiff_t>(last));
            }
            UIContext& ui = v.g->ui;
            const Rect screen{0.0f, 0.0f, ui.screenW(), ui.screenH()};
            std::vector<Rect> rows;
            for (int i = 0; i < sold; ++i) {
                Rect r;
                CHECK(ui.navigableRect("omshop/a" + std::to_string(i), r));
                rows.push_back(r);
            }
            // The layout each case is there for is the one drawn.
            std::set<int> columns;
            for (const Rect& r : rows) columns.insert(static_cast<int>(std::lround(r.x)));
            if (columns.size() != (c.wares == 0 ? 1u : 2u)) std::printf("  colonnes (%s, %d, %d) : %zu\n", lang, height, c.wares, columns.size());
            CHECK(columns.size() == (c.wares == 0 ? 1u : 2u));
            // Short rows (the name alone) when two columns of whole rows do not fit: lower than the whole rows of the
            // case before, at the same size of window.
            if (!rows.empty() && c.wares == 16) wholeRow[height] = rows.front().h;
            if (!rows.empty() && c.wares == 24) {
                CHECK(wholeRow.contains(height));
                if (wholeRow.contains(height) && !(rows.front().h < wholeRow[height] - 1.0f))
                    std::printf("  lignes (%s, %d) : %.1f, entières %.1f\n", lang, height, rows.front().h, wholeRow[height]);
                if (wholeRow.contains(height)) CHECK(rows.front().h < wholeRow[height] - 1.0f);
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
            for (const auto& t : texts)
                if (t.second.y >= top - 1.0f && t.second.w > 0.0f) mine.push_back(t);
            CHECK(mine.size() >= static_cast<size_t>((c.wares == 24 ? 1 : 2) * sold));
            for (size_t i = 0; i < mine.size(); ++i) {
                const Rect& a = mine[i].second;
                if (!(a.x >= -0.5f && a.right() <= screen.right() + 0.5f && a.bottom() <= screen.bottom() + 0.5f))
                    std::printf("  hors de l'écran (%s, %d, %d) : %s\n", lang, height, c.wares, mine[i].first.c_str());
                CHECK(a.x >= -0.5f && a.right() <= screen.right() + 0.5f && a.bottom() <= screen.bottom() + 0.5f);
                for (size_t j = i + 1; j < mine.size(); ++j) {
                    const bool over = a.expanded(-1.0f).intersects(mine[j].second.expanded(-1.0f));
                    if (over) std::printf("  se chevauchent (%s, %d, %d) : « %s » et « %s »\n", lang, height, c.wares, mine[i].first.c_str(), mine[j].first.c_str());
                    CHECK(!over);
                }
            }
            // The keyboard, once for each layout (French, the smallest window): ↓ down the first column to « Fermer »,
            // back up, → to the second column, ↓ again — every ware is reached.
            if (std::string(lang) == "fr" && height == 540) {
                std::set<std::string> reached;
                auto sweep = [&](SDL_Scancode sc, SDL_Keycode key, int times) {
                    for (int i = 0; i <= times; ++i) {
                        for (int k = 0; k < sold; ++k)
                            if (ui.focused("omshop/a" + std::to_string(k))) reached.insert("a" + std::to_string(k));
                        if (ui.focused("omshop/close")) reached.insert("close");
                        if (i < times) v.press(sc, key);
                    }
                };
                const int column = (sold + static_cast<int>(columns.size()) - 1) / std::max<int>(1, static_cast<int>(columns.size()));
                sweep(SDL_SCANCODE_DOWN, SDLK_DOWN, column + 1);
                if (columns.size() > 1) {
                    sweep(SDL_SCANCODE_UP, SDLK_UP, column + 1);
                    sweep(SDL_SCANCODE_RIGHT, SDLK_RIGHT, 1);
                    sweep(SDL_SCANCODE_DOWN, SDLK_DOWN, column + 1);
                }
                if (reached.size() != static_cast<size_t>(sold) + 1) std::printf("  clavier (%s, %d, %d) : %zu sur %d\n", lang, height, c.wares, reached.size(), sold + 1);
                CHECK(reached.size() == static_cast<size_t>(sold) + 1);
            }
            v.app.text().setListener(nullptr);
            while (v.app.topScene() != v.game) {
                v.app.popScene();
                v.app.runFrames(2);
            }
        }
    }
}

TEST_CASE("outremonde écrans: a chest opened — it shakes, bursts, what it held rises; no text over another, a press skips the wait, « Continuer » closes") {
    for (const char* lang : {"fr", "en"}) {
        for (const int height : {540, 720}) {
            Visite v(height * 16 / 9, height);
            CHECK(v.game && v.game->world() && v.game->outremondePartie());
            if (!v.game || !v.game->outremondePartie()) return;
            v.g->settings.language = lang;
            v.g->applySettings();
            const outremonde::Catalogue& cat = v.game->outremondePartie()->catalogue();
            // The objects with the longest names, most first: one, four, then eight side by side.
            std::vector<const outremonde::Objet*> longest;
            for (const outremonde::Objet& o : cat.objets()) longest.push_back(&o);
            std::sort(longest.begin(), longest.end(), [](const outremonde::Objet* a, const outremonde::Objet* b) {
                return i18n::tr(a->name).size() > i18n::tr(b->name).size();
            });
            CHECK(longest.size() >= 8);
            UIContext& ui = v.g->ui;
            const Rect screen{0.0f, 0.0f, ui.screenW(), ui.screenH()};
            int kindAt = 0;
            for (const int n : {1, 4, 8}) {
                const char* kind = kindAt == 0 ? "bois" : kindAt == 1 ? "fer" : "cristal";
                const char* title = kindAt == 0 ? "Coffre en bois" : kindAt == 1 ? "Coffre en fer" : "Coffre en cristal";
                ++kindAt;
                std::vector<outremonde::Pile> loot;
                for (int i = 0; i < n - 1; ++i) loot.push_back({longest[static_cast<size_t>(i)]->id, i % 2 ? 99 : 1});
                loot.push_back({"eclat", 250});
                v.app.pushScene(makeOutremondeCoffre(*v.g, *v.game, kind, loot));
                v.app.runFrames(4);
                CHECK(v.app.topScene() != v.game);
                // The wait: nothing to read yet, no « Continuer ».
                Rect next;
                CHECK(!ui.navigableRect("omchest/next", next));
                const int wait = static_cast<int>(outremondecoffre::kReveal * 30.0f) + 12;
                if (n == 4) {
                    v.press(SDL_SCANCODE_RETURN, SDLK_RETURN);  // a press skips the wait…
                    v.app.runFrames(2);
                    CHECK(v.app.topScene() != v.game);  // … never the content
                } else {
                    v.app.runFrames(wait);
                }
                std::vector<std::pair<std::string, Rect>> texts;
                v.app.text().setListener([&](std::string_view s, const Rect& box, const Rect&) { texts.emplace_back(std::string(s), box); });
                v.app.runFrames(n == 4 ? 12 : 1);
                texts.clear();
                v.app.runFrames(1);
                v.app.text().setListener(nullptr);
                CHECK(ui.navigableRect("omchest/next", next));
                CHECK(ui.focused("omchest/next"));
                CHECK(next.x >= 0.0f && next.right() <= screen.right() + 0.5f && next.bottom() <= screen.bottom() + 0.5f);
                // The world waits under it and writes its HUD first: the screen's own texts start at the chest's name.
                const std::string name = i18n::tr(title);
                size_t first = texts.size();
                for (size_t i = 0; i < texts.size(); ++i)
                    if (texts[i].first == name) first = i;
                if (first >= texts.size()) std::printf("  nom du coffre absent (%s, %d, %d)\n", lang, height, n);
                CHECK(first < texts.size());
                if (first >= texts.size()) continue;
                std::vector<std::pair<std::string, Rect>> mine(texts.begin() + static_cast<std::ptrdiff_t>(first), texts.end());
                // The chest's name, a name an object, « × n » for the piles, the shards and their count, « Continuer ».
                CHECK(mine.size() >= static_cast<size_t>(1 + n + 1 + 1));
                bool shards = false;
                for (const auto& t : mine) shards = shards || t.first == i18n::tr("Éclats");
                CHECK(shards);
                for (size_t i = 0; i < mine.size(); ++i) {
                    const Rect& a = mine[i].second;
                    const bool inside = a.x >= -0.5f && a.y >= -0.5f && a.right() <= screen.right() + 0.5f && a.bottom() <= screen.bottom() + 0.5f;
                    if (!inside) std::printf("  hors de l'écran (%s, %d, %d) : %s\n", lang, height, n, mine[i].first.c_str());
                    CHECK(inside);
                    for (size_t j = i + 1; j < mine.size(); ++j) {
                        const bool over = a.expanded(-1.0f).intersects(mine[j].second.expanded(-1.0f));
                        if (over) std::printf("  se chevauchent (%s, %d, %d) : « %s » et « %s »\n", lang, height, n, mine[i].first.c_str(), mine[j].first.c_str());
                        CHECK(!over);
                    }
                }
                // Where things stand: icons, names, counts, the chest, the button — one under the other, on the screen.
                const outremondecoffre::Layout L = outremondecoffre::layout(ui, n);
                CHECK(L.icons.size() == static_cast<size_t>(n));
                CHECK(L.px > 0.0f);
                CHECK(L.base.y <= L.button.y);
                for (size_t i = 0; i < L.icons.size(); ++i) {
                    CHECK(L.icons[i].x >= 0.0f && L.icons[i].right() <= screen.right() + 0.5f);
                    CHECK(L.icons[i].y >= L.title.bottom());
                    CHECK(L.names[i].y >= L.icons[i].bottom() && L.counts[i].y >= L.names[i].bottom() - 0.5f);
                    CHECK(L.base.y - 32.0f * L.px >= L.counts[i].bottom() - 0.5f);  // the chest stands under the texts
                    if (i > 0) CHECK(L.names[i].x >= L.names[i - 1].right());
                }
                v.press(SDL_SCANCODE_RETURN, SDLK_RETURN);  // « Continuer »
                v.app.runFrames(3);
                CHECK(v.app.topScene() == v.game);
            }
        }
    }
    // The world asks for it: a chest that says it was emptied opens the screen (a real chest of the world, its loot).
    Visite v;
    CHECK(v.game && v.game->world());
    if (!v.game || !v.game->world()) return;
    const LevelObject* chest = nullptr;
    for (const LevelObject& o : v.game->world()->level().objects)
        if (o.type == outremonde::kCoffre && !outremonde::butin(o).empty()) {
            chest = &o;
            break;
        }
    CHECK(chest != nullptr);
    if (!chest) return;
    v.game->world()->emit(chest->id, outremonde::kButinCoffre);
    v.app.runFrames(6);
    CHECK(v.app.topScene() != v.game);
    v.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);  // skips the wait
    v.app.runFrames(6);
    CHECK(v.app.topScene() != v.game);
    CHECK(v.g->ui.focused("omchest/next"));
    v.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);  // back closes it
    v.app.runFrames(3);
    CHECK(v.app.topScene() == v.game);
}

TEST_CASE("outremonde écrans: a real press at a real chest — its key opens the screen and fills the bag; no key, or a bag too full, opens nothing") {
    Visite v;
    CHECK(v.game && v.game->world() && v.game->outremondePartie());
    if (!v.game || !v.game->world() || !v.game->outremondePartie()) return;
    GameWorld& w = *v.game->world();
    outremonde::Partie& p = *v.game->outremondePartie();
    const outremonde::Catalogue& cat = p.catalogue();
    // An iron chest holding three kinds of objects at least (a bag of full piles has no room for them), a wooden one.
    const LevelObject *iron = nullptr, *wood = nullptr;
    for (const LevelObject& o : w.level().objects) {
        if (o.type != outremonde::kCoffre) continue;
        const std::vector<outremonde::Pile> loot = outremonde::butin(o);
        const auto kinds = std::count_if(loot.begin(), loot.end(), [](const outremonde::Pile& l) { return l.id != "eclat"; });
        if (!iron && o.propStr("sorte") == "fer" && kinds >= 3) iron = &o;
        if (!wood && o.propStr("sorte") == "bois" && kinds >= 1) wood = &o;
    }
    CHECK(iron != nullptr);
    CHECK(wood != nullptr);
    if (!iron || !wood) return;
    auto at = [&](const LevelObject& chest) {
        w.startAt({chest.rect.center().x, chest.rect.bottom()});
        v.app.runFrames(30);
        // The creatures around her felled once her zone is awake (30 December: they see further and strike sooner): what
        // this checks is the chest's shelter, a blow from them would make her invulnerable as well.
        for (const auto& e : w.enemies())
            if (e->alive() && distance(e->box.center(), w.player().center()) < 900.0f) e->kill(w);
    };
    auto interact = [&] {
        v.press(SDL_SCANCODE_E, SDLK_E);
        v.app.runFrames(8);
    };
    // No key: told so, nothing opens.
    CHECK(p.etat.sac.videEntier());
    at(*wood);
    interact();
    CHECK(v.app.topScene() == v.game);
    CHECK(p.etat.sac.videEntier());
    // The skeleton key, but a bag of full piles: nothing opens, the key is kept.
    const outremonde::Objet* passe = cat.objet("passe");
    CHECK(passe != nullptr);
    if (!passe) return;
    for (int i = 0; i < p.etat.sac.accueil(); ++i) p.etat.sac.cases[static_cast<size_t>(i)] = {"passe", passe->pile};
    const int keys = p.etat.sac.compte("passe");
    at(*iron);
    interact();
    CHECK(v.app.topScene() == v.game);
    CHECK(p.etat.sac.compte("passe") == keys);
    // One skeleton key in an empty bag: the screen opens over the world, which gave everything already.
    for (outremonde::Pile& c : p.etat.sac.cases) c = {};
    CHECK(p.etat.sac.ajouter(cat, "passe", 1) == 0);
    const int purse = p.etat.bourse;
    at(*wood);
    interact();
    CHECK(v.app.topScene() != v.game);
    CHECK(p.etat.sac.compte("passe") == 0);
    int shards = 0;
    for (const outremonde::Pile& l : outremonde::butin(*wood)) {
        if (l.id == "eclat") shards += l.n;
        else CHECK(p.etat.sac.compte(l.id) == l.n);
    }
    CHECK(p.etat.bourse == purse + shards);
    CHECK(w.player().invulnerable());  // sheltered while it opens
    // « Interagir » again (E): the wait is cut short, then « Continuer ».
    Rect next;
    CHECK(!v.g->ui.navigableRect("omchest/next", next));
    v.press(SDL_SCANCODE_E, SDLK_E);
    v.app.runFrames(8);
    CHECK(v.app.topScene() != v.game);
    CHECK(v.g->ui.navigableRect("omchest/next", next));
    v.press(SDL_SCANCODE_E, SDLK_E);
    v.app.runFrames(4);
    CHECK(v.app.topScene() == v.game);
    // The shelter waited with the world under the screen: it runs now that she has the hand again, kCoffreAbri seconds.
    CHECK(w.player().invulnerable());
    for (const auto& e : w.enemies())  // its creatures, put back as it opened, felled again (see « at »)
        if (e->alive() && distance(e->box.center(), w.player().center()) < 900.0f) e->kill(w);
    v.app.runFrames(static_cast<int>(outremonde::kCoffreAbri * 30.0f) + 15);
    CHECK(!w.player().invulnerable());
    // Open for good: a press there opens nothing again.
    interact();
    CHECK(v.app.topScene() == v.game);
}

TEST_CASE("outremonde écrans: Lumen says where the maps and the balises are sold now — one line of her shop, measured, until each shop was opened") {
    for (const char* lang : {"fr", "en"}) {
        Visite v(960, 540);
        CHECK(v.game && v.game->world() && v.game->outremondePartie());
        if (!v.game || !v.game->outremondePartie()) return;
        v.g->settings.language = lang;
        v.g->applySettings();
        outremonde::Partie& p = *v.game->outremondePartie();
        const outremonde::Catalogue& cat = p.catalogue();
        const int lumen = cat.rangBoutique("epicerie");
        CHECK(lumen >= 0);
        const outremonde::Boutique& shop = cat.boutiques()[static_cast<size_t>(lumen)];
        CHECK(shop.renvois.size() == 2);
        UIContext& ui = v.g->ui;
        const Rect screen{0.0f, 0.0f, ui.screenW(), ui.screenH()};
        for (size_t step = 0; step <= shop.renvois.size(); ++step) {
            if (step > 0) p.entrer(*v.game->world(), cat.rangBoutique(shop.renvois[step - 1].first));
            std::vector<std::pair<std::string, Rect>> texts;
            v.app.pushScene(makeOutremondeBoutique(*v.g, *v.game, lumen));
            v.app.runFrames(8);
            v.app.text().setListener([&](std::string_view s, const Rect& box, const Rect&) { texts.emplace_back(std::string(s), box); });
            v.app.runFrames(1);
            v.app.text().setListener(nullptr);
            // The shop's own texts: from its purse on (the world under it writes its HUD first).
            const std::string purse = i18n::tr(outremonde::nombre(p.etat.bourse));
            size_t first = texts.size();
            for (size_t i = 0; i < texts.size(); ++i)
                if (texts[i].first == purse) first = i;
            CHECK(first < texts.size());
            if (first >= texts.size()) return;
            const std::vector<std::pair<std::string, Rect>> mine(texts.begin() + static_cast<std::ptrdiff_t>(first), texts.end());
            for (size_t k = 0; k < shop.renvois.size(); ++k) {
                const std::string said = i18n::tr(shop.renvois[k].second);
                const auto it = std::find_if(mine.begin(), mine.end(), [&](const auto& t) { return t.first == said; });
                if ((it != mine.end()) != (k == step)) std::printf("  renvoi %zu à l'étape %zu (%s)\n", k, step, lang);
                CHECK((it != mine.end()) == (k == step));  // whole (not shortened), the first shop not opened yet only
                if (it == mine.end()) continue;
                const Rect& a = it->second;
                CHECK(a.x >= 0.0f && a.right() <= screen.right() + 0.5f && a.bottom() <= screen.bottom() + 0.5f);
                for (const auto& t : mine)
                    if (&t != &*it) CHECK(!a.expanded(-1.0f).intersects(t.second.expanded(-1.0f)));
            }
            if (std::string(lang) == "en")
                for (const auto& t : mine) CHECK(t.first.find("Va voir") == std::string::npos && t.first.find("étals") == std::string::npos);  // said in English
            v.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
            v.app.runFrames(3);
            CHECK(v.app.topScene() == v.game);
        }
    }
}
