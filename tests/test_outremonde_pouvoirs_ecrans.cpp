// L'Outremonde, its powers (docs/OUTREMONDE_POUVOIRS.md): the tab « Pouvoirs » of the pause in the real game loop
// (headless) — the keyboard, the mouse and the pad, the choice kept in the save, and its layout measured at every size,
// in French and in English. Its rules: test_outremonde_pouvoirs.cpp.

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/rendering/Renderer.h"
#include "engine/rendering/Text.h"
#include "game/GameServices.h"
#include "game/gameplay/GameWorld.h"
#include "game/levels/LevelData.h"
#include "game/outremonde/Commande.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "game/powers/PowerKeys.h"
#include "tests/TestFramework.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/OutremondePouvoirs.h"
#include "ui/screens/PauseMenu.h"
#include "ui/screens/PauseScene.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

namespace {
using Ids = std::vector<std::string>;
constexpr std::pair<int, int> kTailles[] = {{960, 540}, {1024, 768}, {1280, 600}, {1280, 720}, {1920, 1080}};

struct Dessin {
    std::string text;
    Rect box, clip;
    uint64_t index = 0;
};

/// What a text's letters cover: its box without the font's line spacing above and below.
Rect encre(const Rect& r) { return {r.x + 0.5f, r.y + r.h * 0.12f, std::max(0.0f, r.w - 1.0f), r.h * 0.76f}; }
bool dedans(const Rect& r, const Rect& box, float tol = 0.5f) {
    return r.x >= box.x - tol && r.y >= box.y - tol && r.right() <= box.right() + tol && r.bottom() <= box.bottom() + tol;
}
bool contact(const Rect& a, const Rect& b) {
    return !a.empty() && !b.empty() && a.x < b.right() - 0.5f && b.x < a.right() - 0.5f && a.y < b.bottom() - 0.5f && b.y < a.bottom() - 0.5f;
}

struct Visite {
    Application app;
    std::unique_ptr<GameServices> g;
    GameScene* game = nullptr;
    std::vector<Dessin> dessins;  // the texts drawn since it was last cleared

    /// `sauve`: the save the visit starts from (none: a first visit).
    bool petit = false;  // a world of one room under the pause (a layout measured needs no more)

    explicit Visite(const outremonde::Save* sauve = nullptr, bool petitMonde = false) : petit(petitMonde) {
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
        langue("fr");
        TextRenderer& t = app.text();
        t.setListener([this, &t](std::string_view s, const Rect& box, const Rect& clip) {
            if (dessins.size() > 20000) dessins.clear();
            dessins.push_back({std::string(s), box, clip, t.drawCount()});
        });
        if (sauve) {
            CHECK(sauve->write());
            FileUtil::flushWrites();
        }
        entrer();
    }
    ~Visite() {
        quitter();
        app.text().setListener(nullptr);
        app.onSceneRender = nullptr;
        langue("fr");
        g.reset();
        app.shutdown();
        oublier();
    }
    void entrer() {
        std::unique_ptr<Scene> scene;
        if (petit) {
            PlayOptions opt;
            opt.level = LevelData::makeEmpty(outremonde::kLevelId, "Test", "sylvanox");
            opt.level->intro.steps.clear();
            opt.outremonde = true;
            scene = makeGameScene(*g, outremonde::kLevelId, std::move(opt));
        } else {
            scene = makeOutremonde(*g);
        }
        game = static_cast<GameScene*>(scene.get());
        if (scene) app.pushScene(std::move(scene));
        app.runFrames(20);
    }
    void quitter() {
        while (app.topScene()) {
            app.popScene();
            app.runFrames(2);
        }
        game = nullptr;
        FileUtil::flushWrites();
    }
    static void oublier() {
        std::error_code ec;
        std::filesystem::remove(outremonde::Save::file(), ec);
    }
    void langue(const char* code) {
        g->settings.language = code;
        g->applySettings();
    }
    void taille(int w, int h) {
        app.setWindowSize(w, h);
        app.renderer().refreshOutputSize();
        app.runFrames(2);
    }
    GameWorld& w() { return *game->world(); }
    outremonde::Partie& p() { return *game->outremondePartie(); }
    UIContext& ui() { return g->ui; }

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
    void entree() { press(SDL_SCANCODE_RETURN, SDLK_RETURN); }
    /// A key, and the one frame that reads it (the measures draw their own).
    void vite(SDL_Scancode sc, SDL_Keycode k) {
        SDL_Event e{};
        e.type = SDL_EVENT_KEY_DOWN;
        e.key.scancode = sc;
        e.key.key = k;
        e.key.down = true;
        SDL_PushEvent(&e);
        e.type = SDL_EVENT_KEY_UP;
        e.key.down = false;
        SDL_PushEvent(&e);
        app.runFrames(1);
    }
    void bouton(SDL_GamepadButton b) {
        SDL_Event e{};
        e.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
        e.gbutton.button = static_cast<Uint8>(b);
        e.gbutton.down = true;
        SDL_PushEvent(&e);
        e.type = SDL_EVENT_GAMEPAD_BUTTON_UP;
        e.gbutton.down = false;
        SDL_PushEvent(&e);
        app.runFrames(3);
    }
    void survol(Vec2 at) {
        SDL_Event e{};
        e.type = SDL_EVENT_MOUSE_MOTION;
        e.motion.x = at.x;
        e.motion.y = at.y;
        e.motion.xrel = 1.0f;
        SDL_PushEvent(&e);
        app.runFrames(2);
    }
    void clic(Vec2 at) {
        survol(at);
        for (const Uint32 type : {SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP}) {
            SDL_Event e{};
            e.type = type;
            e.button.button = SDL_BUTTON_LEFT;
            e.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
            e.button.x = at.x;
            e.button.y = at.y;
            SDL_PushEvent(&e);
            app.runFrames(2);
        }
    }
    /// ↓ until that stop of the pause has the focus.
    bool descendre(const std::string& id) {
        for (int i = 0; i < 20 && !g->ui.focused("pause/" + id); ++i) press(SDL_SCANCODE_DOWN, SDLK_DOWN);
        return g->ui.focused("pause/" + id);
    }
    /// The texts of one frame.
    std::vector<Dessin> image() {
        dessins.clear();
        app.runFrames(1);
        return dessins;
    }
    bool lit(const std::string& text) {
        const std::vector<Dessin> tous = image();
        return std::any_of(tous.begin(), tous.end(), [&](const Dessin& d) { return d.text == text; });
    }
    /// The pause, on its tab « Pouvoirs », reached with E as a player does.
    void ouvrir() {
        app.pushScene(std::make_unique<PauseScene>(*g, *game));
        app.runFrames(5);
        for (int i = 0; i < 6 && PauseMenu::drawnLast()->tab() != 3; ++i) press(SDL_SCANCODE_E, SDLK_E);
        CHECK(PauseMenu::drawnLast() && PauseMenu::drawnLast()->tab() == 3);
    }
    void fermer() {
        app.popScene();
        app.runFrames(2);
    }
    /// The cell `i` of the grid, on the screen.
    Rect caseDe(int i) {
        Rect row;
        CHECK(g->ui.navigableRect("pause/pouv" + std::to_string(i / kOutremondePouvoirsCols), row));
        const float cell = row.h, cg = 6.0f * PauseMenu::drawnLast()->layout().unit;
        return {row.x + static_cast<float>(i % kOutremondePouvoirsCols) * (cell + cg), row.y, cell, cell};
    }
    Ids portes() {
        Ids out;
        for (const auto& pw : w().player().powers()) out.push_back(pw->id());
        return out;
    }
};

outremonde::Save sauve(Ids powers) {
    outremonde::Save s;
    s.powers = std::move(powers);
    return s;
}
}  // namespace

TEST_CASE("outremonde pouvoirs écrans: the tab at the keyboard, the mouse and the pad — a power put away and on again, a sleeping tablet, the choice saved") {
    const outremonde::Save depart = sauve({"dash", "triple_jump"});
    Visite v(&depart);
    CHECK(v.game && v.game->world() && v.game->outremondePartie());
    CHECK(v.portes() == (Ids{"dash", "triple_jump"}));
    // The tabs: « Partie », « Carte », « Sac », « Pouvoirs », then the others; three E from the first.
    {
        PauseScene pause(*v.g, *v.game);
        const std::vector<std::string> tabs = pause.tabs();
        CHECK(tabs.size() >= 5);
        if (tabs.size() >= 5) {
            CHECK(tabs[1] == "Carte");
            CHECK(tabs[2] == "Sac");
            CHECK(tabs[3] == "Pouvoirs");
            CHECK(tabs.back() == "Réglages");
        }
    }
    v.app.pushScene(std::make_unique<PauseScene>(*v.g, *v.game));
    v.app.runFrames(5);
    for (int i = 0; i < 3; ++i) v.press(SDL_SCANCODE_E, SDLK_E);
    CHECK(PauseMenu::drawnLast() && PauseMenu::drawnLast()->tab() == 3);
    // The focus is still on « Reprendre »: Entrée would resume, so no key is announced for the grid yet.
    CHECK(v.lit("Dash"));
    CHECK(!v.lit("Retirer"));
    CHECK(v.descendre("pouv0"));
    const float t = v.w().time();
    // The first cell: the Dash, carried — « Retirer ». Entrée puts it away, Entrée puts it on again.
    CHECK(v.lit("Dash"));
    CHECK(v.lit("Retirer"));
    v.entree();
    CHECK(v.portes() == (Ids{"triple_jump"}));
    CHECK(v.lit("Retiré : Dash."));
    v.entree();
    CHECK(v.portes() == (Ids{"triple_jump", "dash"}));
    CHECK(v.lit("Équipé : Dash."));
    // → : the Triple saut; the line speaks of it again, not of the Dash.
    v.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
    CHECK(v.lit("Triple saut"));
    CHECK(!v.lit("Équipé : Dash."));
    CHECK(v.lit("Retirer"));
    // → again: a tablet still asleep — no name of a power, no order.
    v.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
    CHECK(v.lit("Tablette endormie"));
    CHECK(v.lit("Elle attend quelque part dans ce monde."));
    {
        const std::vector<Dessin> tous = v.image();
        const auto [from, to] = PauseMenu::drawnLast()->textRange();
        for (const Dessin& d : tous)
            if (d.index > from && d.index <= to)
                for (const PowerDefinition* def : v.g->content.powers()) CHECK(d.text != def->name);
    }
    const int avis = v.p().avisCompte();
    v.entree();
    CHECK(v.p().avisCompte() == avis);
    CHECK(v.portes() == (Ids{"triple_jump", "dash"}));
    // The pad: A on the Triple saut (the same actions of the menus).
    v.press(SDL_SCANCODE_LEFT, SDLK_LEFT);
    v.bouton(SDL_GAMEPAD_BUTTON_SOUTH);
    CHECK(v.portes() == (Ids{"dash"}));
    // The mouse: over the Dash it is described; a click puts it away; between two cells, nothing.
    v.survol(v.caseDe(0).center());
    CHECK(v.lit("Dash"));
    v.clic(v.caseDe(0).center());
    CHECK(v.portes().empty());
    CHECK(v.lit("Retiré : Dash."));
    const Rect a = v.caseDe(0), b = v.caseDe(1);
    v.clic({(a.right() + b.x) * 0.5f, a.center().y});
    CHECK(v.portes().empty());
    v.clic(v.caseDe(1).center());
    CHECK(v.portes() == (Ids{"triple_jump"}));
    v.clic(v.caseDe(2).center());  // asleep
    CHECK(v.portes() == (Ids{"triple_jump"}));
    CHECK(v.w().time() == t);  // the world waited
    v.fermer();
    // Kept: in the file, and carried at the next visit.
    v.quitter();
    {
        const outremonde::Save s = outremonde::Save::load();
        CHECK(s.equipes.has_value());
        if (s.equipes) CHECK(*s.equipes == (Ids{"triple_jump"}));
        CHECK(s.powers == (Ids{"dash", "triple_jump"}));
    }
    v.entrer();
    CHECK(v.game && v.game->outremondePartie());
    CHECK(v.portes() == (Ids{"triple_jump"}));
    CHECK(v.p().trouves == (Ids{"dash", "triple_jump"}));
    // « Recommencer » (the last balise): the choice comes back with her.
    v.game->restart();
    v.app.runFrames(40);
    v.game = dynamic_cast<GameScene*>(v.app.topScene());
    CHECK(v.game && v.game->outremondePartie());
    if (v.game && v.game->outremondePartie()) {
        CHECK(v.portes() == (Ids{"triple_jump"}));
        CHECK(v.p().equipes == (Ids{"triple_jump"}));
    }
}

TEST_CASE("outremonde pouvoirs écrans: the tab measured — 0, 1, 4, 5 and every power found, each size, French and English: no text over another, none out of the tab") {
    Visite v(nullptr, true);
    CHECK(v.game && v.game->world() && v.game->outremondePartie());
    Ids tous;
    for (const PowerDefinition* def : v.g->content.powers()) tous.push_back(def->id);
    CHECK(tous.size() >= 19);
    const int cases = static_cast<int>(tous.size());
    CHECK(cases > kOutremondePouvoirsCols + 1 && cases <= 2 * kOutremondePouvoirsCols);  // two rows, as walked below
    v.p().tablettes = tous;  // the grid is there from the first frame
    // The pause is opened once: the tab reads the visit each frame, and each frame costs (the world is drawn under it).
    v.ouvrir();
    CHECK(v.descendre("pouv0"));
    const PauseMenu* m = PauseMenu::drawnLast();
    CHECK(m != nullptr);
    int largeur = 0, hauteur = 0, n = 0, cur = 0;  // `cur`: the cell the keys are on
    const char* langue = "fr";
    // The frame just drawn, measured: no text over another, none out of the tab, the grid clear of the texts.
    auto mesurer = [&](bool onglets) {
        const int c = cur;
        const std::vector<Dessin>& image = v.dessins;
        // The cell read is the one meant: its name is drawn (a tablet asleep has the same words for all).
        if (c < n) {
            const std::string nom = i18n::tr(v.g->content.power(tous[static_cast<size_t>(c)])->name);
            const bool lu = std::any_of(image.begin(), image.end(), [&](const Dessin& d) { return d.text.find(nom) != std::string::npos; });
            if (!lu) std::printf("  case %d non lue (%s, %d x %d, %d trouvés) : « %s »\n", c, langue, largeur, hauteur, n, nom.c_str());
            CHECK(lu);
        }
        const auto [from, to] = m->textRange();
        std::vector<std::pair<std::string, Rect>> textes;
        for (const Dessin& d : image) {
            if (d.index <= from || d.index > to) continue;
            Rect box = encre(d.box);
            if (!d.clip.empty()) {
                if (!d.clip.intersects(box)) continue;
                box = d.clip.intersection(box);
            }
            textes.emplace_back(d.text, box);
        }
        int dansOnglet = 0;
        for (size_t i = 0; i < textes.size(); ++i) {
            const Rect& box = textes[i].second;
            // The pause's texts (header, actions, tabs, hints) stay in its panel; those of the tab, in the tab.
            const Rect& zone = contact(box, m->layout().content) ? m->layout().content : m->layout().panel;
            if (!dedans(box, zone, 1.5f))
                std::printf("  hors de l'onglet (%s, %d x %d, %d trouvés, case %d) : « %s »\n", langue, largeur, hauteur, n, c, textes[i].first.c_str());
            CHECK(dedans(box, zone, 1.5f));
            dansOnglet += contact(box, m->layout().content) ? 1 : 0;
            for (size_t j = i + 1; j < textes.size(); ++j) {
                const bool over = contact(box, textes[j].second);
                if (over)
                    std::printf("  se chevauchent (%s, %d x %d, %d trouvés, case %d) : « %s » et « %s »\n", langue, largeur, hauteur, n, c,
                                textes[i].first.c_str(), textes[j].first.c_str());
                CHECK(!over);
            }
        }
        CHECK(dansOnglet >= 4);  // the two chips (value and label), then a name and its lines
        // The grid holds, under the chips and over the texts of the cell shown.
        Rect row;
        for (int r = 0; r * kOutremondePouvoirsCols < cases; ++r) {
            CHECK(v.ui().navigableRect("pause/pouv" + std::to_string(r), row));
            CHECK(dedans(row, m->layout().content, 1.5f));
            for (const auto& [text, box] : textes) {
                if (contact(row, box)) std::printf("  sur la grille (%s, %d x %d, %d trouvés, case %d) : « %s »\n", langue, largeur, hauteur, n, c, text.c_str());
                CHECK(!contact(row, box));
            }
        }
        // The tabs: each label whole, in the bar.
        if (onglets) {
            int labels = 0;
            for (const Dessin& d : image) {
                if (d.index <= from || d.index > to || !m->layout().tabs.contains(d.box.center())) continue;  // not the world's texts under the pause
                ++labels;
                if (d.text.find("…") != std::string::npos) std::printf("  onglet coupé (%s, %d x %d) : « %s »\n", langue, largeur, hauteur, d.text.c_str());
                CHECK(d.text.find("…") == std::string::npos);
                if (!dedans(encre(d.box), m->layout().tabs, 1.5f)) {
                    const Rect e = encre(d.box), tb = m->layout().tabs;
                    std::printf("  onglet hors de la barre (%s, %d x %d) : « %s » %.1f %.1f %.1f %.1f dans %.1f %.1f %.1f %.1f\n", langue, largeur, hauteur,
                                d.text.c_str(), e.x, e.y, e.w, e.h, tb.x, tb.y, tb.w, tb.h);
                }
                CHECK(dedans(encre(d.box), m->layout().tabs, 1.5f));
            }
            CHECK(labels >= 5);
        }
    };
    // One key, the one frame that takes it and draws where it leads, measured.
    auto touche = [&](SDL_Scancode sc, SDL_Keycode k) {
        v.dessins.clear();
        v.vite(sc, k);
    };
    // To a cell, by the keys a player has: ← → in a row, ↑ ↓ to the other (the column kept, or the last of the row).
    auto aller = [&](int cible) {
        const int cols = kOutremondePouvoirsCols;
        if (cible / cols != cur / cols) {
            if (cible > cur) touche(SDL_SCANCODE_DOWN, SDLK_DOWN);
            else touche(SDL_SCANCODE_UP, SDLK_UP);
            const int inRow = std::min(cols, cases - (cible / cols) * cols);
            cur = (cible / cols) * cols + std::min(cur % cols, inRow - 1);
            mesurer(false);
        }
        while (cur != cible) {
            if (cible > cur) touche(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
            else touche(SDL_SCANCODE_LEFT, SDLK_LEFT);
            cur += cible > cur ? 1 : -1;
            mesurer(false);
        }
    };
    // What is found, set where the keys are: the frame that shows it, measured.
    auto poser = [&](int trouves, bool onglets) {
        n = trouves;
        outremonde::Partie& p = v.p();
        p.trouves.assign(tous.begin(), tous.begin() + n);
        p.equipes.assign(tous.begin(), tous.begin() + std::min(n, 4));
        touche(SDL_SCANCODE_F13, SDLK_F13);
        mesurer(onglets);
    };
    for (const auto& t : kTailles) {
        largeur = t.first;
        hauteur = t.second;
        v.taille(largeur, hauteur);
        for (const char* l : {"fr", "en"}) {
            langue = l;
            v.langue(langue);
            // The walk ends on cell 1, and starts there after the first: no frame is spent coming back.
            poser(0, true);  // nothing found: a tablet asleep, the two chips at zero; the tabs of the pause
            poser(5, false);  // five found, four carried
            aller(4);  // … through the carried ones to the one that waits, every slot taken
            touche(SDL_SCANCODE_RETURN, SDLK_RETURN);  // refused: the longest answer
            mesurer(false);
            CHECK(v.p().equipes.size() == 4);
            aller(5);  // a tablet asleep beside the found ones
            poser(4, false);  // four found and carried: the cell is asleep again
            aller(1);
            poser(1, false);  // one found: asleep here…
            aller(0);  // … and the one carried
            poser(cases, false);  // all found: every name, every description
            aller(kOutremondePouvoirsCols);
            aller(cases - 1);
            touche(SDL_SCANCODE_RETURN, SDLK_RETURN);  // refused there too
            mesurer(false);
            CHECK(v.p().equipes.size() == 4);
            aller(kOutremondePouvoirsCols - 1);
            aller(1);
        }
    }
    // In English the tab reads in English (the pause still open, the keys on the second cell).
    CHECK(cur == 1);
    v.taille(1280, 720);
    v.langue("en");
    v.p().trouves = {"dash"};
    v.p().equipes = {"dash"};
    CHECK(v.lit("Sleeping tablet"));
    CHECK(v.lit("It is waiting somewhere in this world."));
    v.vite(SDL_SCANCODE_LEFT, SDLK_LEFT);
    CHECK(v.lit("Remove"));
    CHECK(v.lit("powers equipped"));
    CHECK(v.lit("powers found"));
    // … every power, every answer: nothing left in French (the audit of --i18n-audit, docs/I18N.md).
    v.p().trouves = tous;
    v.p().equipes.assign(tous.begin(), tous.begin() + 4);
    v.app.runFrames(1);
    i18n::startAudit();
    v.entree();  // « Removed: … »
    v.entree();  // « Equipped: … »
    for (int c = 1; c < static_cast<int>(tous.size()); ++c) {
        if (c % kOutremondePouvoirsCols == 0) {
            v.vite(SDL_SCANCODE_DOWN, SDLK_DOWN);
            for (int k = 0; k < kOutremondePouvoirsCols; ++k) v.vite(SDL_SCANCODE_LEFT, SDLK_LEFT);
        } else {
            v.vite(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
        }
    }
    v.entree();  // a fifth: refused
    CHECK(v.lit("All your slots are taken: remove a power first."));
    v.fermer();
    // In the air, the change waits: said under the grid.
    v.w().player().teleportTo(v.w().player().feet() + Vec2{0.0f, -120.0f});
    v.app.runFrames(1);
    const bool enLair = !v.w().player().grounded();
    if (!enLair) std::printf("  Nova n'a pas quitté le sol : la ligne d'attente n'est pas lue\n");
    CHECK(enLair);
    v.ouvrir();
    CHECK(v.descendre("pouv0"));
    if (enLair) {
        v.entree();
        CHECK(v.p().pouvoirsEnAttente());
        CHECK(v.lit("It will be done as soon as possible: feet on the ground, no power in use."));
    }
    const std::vector<i18n::AuditFinding> restes = i18n::auditFindings();
    i18n::stopAudit();
    for (const i18n::AuditFinding& f : restes) std::printf("  resté en français (%s) : « %s » → « %s » %s\n", f.reason.c_str(), f.text.c_str(), f.shown.c_str(), f.part.c_str());
    CHECK(restes.empty());
    v.fermer();
}

TEST_CASE("outremonde pouvoirs écrans: the keys do not follow the choice, the answer stays in its tab, a later version's power keeps its place, the last life keeps the choice") {
    Visite v;
    CHECK(v.game && v.game->outremondePartie());
    if (!v.game || !v.game->outremondePartie()) return;
    const Ids tabs = v.p().tablettes;  // what this world's tablets give
    CHECK(tabs.size() >= 2);
    if (tabs.size() < 2) return;
    v.quitter();
    // Two found, chosen the second first; a power of a later version found and chosen too, first of the choice.
    const std::string demain = "pouvoir_de_demain";
    {
        outremonde::Save s;
        s.powers = {tabs[0], demain, tabs[1]};
        s.equipes = Ids{demain, tabs[1], tabs[0]};
        CHECK(s.write());
        FileUtil::flushWrites();
    }
    v.entrer();
    CHECK(v.game && v.game->outremondePartie());
    if (!v.game || !v.game->outremondePartie()) return;
    CHECK(v.portes() == (Ids{tabs[1], tabs[0]}));
    CHECK(v.p().trouves == (Ids{tabs[0], tabs[1]}));
    // The keys of every power of this world, whatever is carried and in whatever order.
    auto touches = [&] {
        std::vector<std::string> out;
        for (const std::string& id : tabs) {
            const ResolvedPowerKey* k = v.game->powerKeys().find(id);
            out.push_back(k ? id + "=" + std::to_string(static_cast<int>(k->key)) + "/" + std::to_string(static_cast<int>(k->pad.kind)) + ":" + std::to_string(k->pad.code) : id + "=aucune");
        }
        return out;
    };
    const std::vector<std::string> avant = touches();
    const std::string nom = v.g->content.power(tabs[1])->name;
    v.ouvrir();
    CHECK(v.descendre("pouv0"));
    v.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
    v.entree();
    CHECK(v.portes() == (Ids{tabs[0]}));
    CHECK(v.lit("Retiré : " + nom + "."));
    CHECK(touches() == avant);  // put away: its key is still its own (drawn beside its name)
    // The answer belongs to this tab: « Sac », one tab back, does not show it.
    v.press(SDL_SCANCODE_Q, SDLK_Q);
    CHECK(PauseMenu::drawnLast() && PauseMenu::drawnLast()->tab() == 2);
    CHECK(!v.lit("Retiré : " + nom + "."));
    v.press(SDL_SCANCODE_E, SDLK_E);
    CHECK(PauseMenu::drawnLast() && PauseMenu::drawnLast()->tab() == 3);
    CHECK(v.descendre("pouv0"));
    v.entree();
    CHECK(v.portes() == (Ids{tabs[0], tabs[1]}));  // carried again, the other way round
    CHECK(v.lit("Équipé : " + nom + "."));
    CHECK(touches() == avant);
    v.fermer();
    CHECK(touches() == avant);
    // The last life lost: the Seuil, with the choice as she made it.
    v.p().etat.vies = 1;
    v.w().player().kill(v.w());
    for (int i = 0; i < 60 && v.app.topScene() == v.game; ++i) v.app.runFrames(5);
    v.app.runFrames(20);
    v.game = dynamic_cast<GameScene*>(v.app.topScene());
    CHECK(v.game && v.game->outremondePartie());
    if (!v.game || !v.game->outremondePartie()) return;
    CHECK(v.p().etat.vies == outremonde::kViesDepart);
    CHECK(v.portes() == (Ids{tabs[0], tabs[1]}));
    CHECK(v.p().equipes == (Ids{tabs[0], tabs[1]}));
    CHECK(touches() == avant);
    // The file: the power of a later version still found, and chosen at the place it had (first).
    v.quitter();
    {
        const outremonde::Save s = outremonde::Save::load();
        CHECK(s.powers == (Ids{tabs[0], demain, tabs[1]}));
        CHECK(s.equipes.has_value());
        if (s.equipes) CHECK(*s.equipes == (Ids{demain, tabs[0], tabs[1]}));
    }
}

TEST_CASE("outremonde pouvoirs écrans: two powers that ask for the same key — the same winner whatever is carried, found or not, and « Touches de ce niveau » says what the game does") {
    Visite v;
    CHECK(v.game && v.game->outremondePartie());
    if (!v.game || !v.game->outremondePartie()) return;
    // The tablets of the Dash and of the Onde énergétique, as the world is built.
    std::string tabDash, tabOnde;
    for (const LevelObject& o : v.game->powerKeyLevel().objects) {
        if (o.type != "power_unlock") continue;
        if (o.propStr("power", "") == "dash") tabDash = o.id;
        if (o.propStr("power", "") == "wave") tabOnde = o.id;
    }
    CHECK(!tabDash.empty());
    CHECK(!tabOnde.empty());
    if (tabDash.empty() || tabOnde.empty()) return;
    // The player sets both on the same key: one keeps it, the other gets a free one.
    v.g->powerKeyOverrides.setKey(outremonde::kLevelId, "dash", SDL_SCANCODE_I);
    v.g->powerKeyOverrides.setKey(outremonde::kLevelId, "wave", SDL_SCANCODE_I);
    auto touches = [&] {
        std::string out;
        for (const char* id : {"dash", "wave"}) {
            const ResolvedPowerKey* k = v.game->powerKeys().find(id);
            out += std::string(id) + "=" + (k ? std::to_string(static_cast<int>(k->key)) : std::string("aucune")) + ";";
        }
        return out;
    };
    // What the screen « Touches de ce niveau » resolves (PauseScene gives it this level and these powers).
    auto ecran = [&] {
        const PowerKeyMap m = levelPowerKeys(v.game->powerKeyLevel(), v.g->content, v.g->settings.input, &v.g->powerKeyOverrides, v.game->powerKeyExtra());
        std::string out;
        for (const char* id : {"dash", "wave"}) {
            const ResolvedPowerKey* k = m.find(id);
            out += std::string(id) + "=" + (k ? std::to_string(static_cast<int>(k->key)) : std::string("aucune")) + ";";
        }
        return out;
    };
    auto visite = [&](const Ids& trouves, const Ids& choix) {
        v.quitter();
        outremonde::Save s;
        s.powers = trouves;
        for (const std::string& id : trouves) s.taken.insert(id == "dash" ? tabDash : tabOnde);
        s.equipes = choix;
        CHECK(s.write());
        FileUtil::flushWrites();
        v.entrer();
        CHECK(v.game && v.game->outremondePartie());
        return v.game && v.game->outremondePartie();
    };
    // Nothing found yet.
    v.game->refreshPowerKeys();
    const std::string rien = touches();
    {
        const ResolvedPowerKey* d = v.game->powerKeys().find("dash");
        const ResolvedPowerKey* o = v.game->powerKeys().find("wave");
        CHECK(d && o);
        if (d && o) {
            CHECK(d->key != o->key);  // the dispute is real, and settled
            CHECK((d->key == SDL_SCANCODE_I) != (o->key == SDL_SCANCODE_I));
        }
    }
    CHECK(ecran() == rien);
    // Both found, carried one way then the other; one found only; one carried only: the same keys each time.
    if (visite({"dash", "wave"}, {"dash", "wave"})) {
        CHECK(v.portes() == (Ids{"dash", "wave"}));
        CHECK(touches() == rien);
        CHECK(ecran() == rien);
    }
    if (visite({"dash", "wave"}, {"wave", "dash"})) {
        CHECK(v.portes() == (Ids{"wave", "dash"}));
        CHECK(touches() == rien);
        CHECK(ecran() == rien);
    }
    if (visite({"wave", "dash"}, {"wave"})) {
        CHECK(v.portes() == (Ids{"wave"}));
        CHECK(touches() == rien);
        CHECK(ecran() == rien);
    }
    if (visite({"wave"}, {"wave"})) {
        CHECK(touches() == rien);
        CHECK(ecran() == rien);
    }
    v.g->powerKeyOverrides.reset(outremonde::kLevelId, "dash");
    v.g->powerKeyOverrides.reset(outremonde::kLevelId, "wave");
}

TEST_CASE("outremonde pouvoirs écrans: a world of 8, 12 and 19 tablets at 960 x 540, French and English — the count « found / tablets of this world », every cell read, nothing over another") {
    Visite v(nullptr, true);
    CHECK(v.game && v.game->world() && v.game->outremondePartie());
    Ids tous;
    for (const PowerDefinition* def : v.g->content.powers()) tous.push_back(def->id);
    CHECK(tous.size() >= 19);
    if (tous.size() < 19) return;
    v.taille(960, 540);
    v.p().tablettes.assign(tous.begin(), tous.begin() + 8);
    v.ouvrir();
    CHECK(v.descendre("pouv0"));
    const PauseMenu* m = PauseMenu::drawnLast();
    CHECK(m != nullptr);
    if (!m) return;
    for (const int monde : {8, 12, 19}) {
        const int trouves = monde - 3;  // three tablets asleep at the end of the grid
        for (const char* langue : {"fr", "en"}) {
            v.langue(langue);
            outremonde::Partie& p = v.p();
            p.tablettes.assign(tous.begin(), tous.begin() + monde);
            p.trouves.assign(tous.begin(), tous.begin() + trouves);
            p.equipes.assign(tous.begin(), tous.begin() + 4);
            // Back to the first cell (the keys may be on the second row of the world before).
            v.vite(SDL_SCANCODE_UP, SDLK_UP);
            CHECK(v.descendre("pouv0"));
            for (int k = 0; k < kOutremondePouvoirsCols; ++k) v.vite(SDL_SCANCODE_LEFT, SDLK_LEFT);
            const int rangees = (monde + kOutremondePouvoirsCols - 1) / kOutremondePouvoirsCols;
            int endormies = 0;
            for (int c = 0; c < monde; ++c) {
                v.dessins.clear();
                if (c > 0 && c % kOutremondePouvoirsCols == 0) {
                    v.vite(SDL_SCANCODE_DOWN, SDLK_DOWN);
                    for (int k = 0; k < kOutremondePouvoirsCols; ++k) v.vite(SDL_SCANCODE_LEFT, SDLK_LEFT);
                    v.dessins.clear();
                    v.app.runFrames(1);
                } else if (c > 0) {
                    v.vite(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
                } else {
                    v.app.runFrames(1);
                }
                const std::vector<Dessin>& image = v.dessins;
                const auto [from, to] = m->textRange();
                std::vector<std::pair<std::string, Rect>> textes;
                bool total = false, portes = false, nom = false, endormie = false;
                const std::string attendu = c < trouves ? i18n::tr(v.g->content.power(tous[static_cast<size_t>(c)])->name) : i18n::tr("Tablette endormie");
                for (const Dessin& d : image) {
                    if (d.index <= from || d.index > to) continue;
                    total = total || d.text == std::to_string(trouves) + "/" + std::to_string(monde);
                    portes = portes || d.text == "4/4";
                    nom = nom || d.text.find(attendu) != std::string::npos;
                    endormie = endormie || d.text == i18n::tr("Tablette endormie");
                    Rect box = encre(d.box);
                    if (!d.clip.empty()) {
                        if (!d.clip.intersects(box)) continue;
                        box = d.clip.intersection(box);
                    }
                    textes.emplace_back(d.text, box);
                }
                if (!total || !portes || !nom)
                    std::printf("  monde de %d (%s), case %d : total %d, portés %d, « %s » %d\n", monde, langue, c, total, portes, attendu.c_str(), nom);
                CHECK(total);   // « found / tablets of this world »
                CHECK(portes);  // « carried / slots »
                CHECK(nom);
                CHECK(endormie == (c >= trouves));
                endormies += endormie ? 1 : 0;
                for (size_t i = 0; i < textes.size(); ++i) {
                    const Rect& box = textes[i].second;
                    const Rect& zone = contact(box, m->layout().content) ? m->layout().content : m->layout().panel;
                    if (!dedans(box, zone, 1.5f)) std::printf("  hors de l'onglet (monde de %d, %s, case %d) : « %s »\n", monde, langue, c, textes[i].first.c_str());
                    CHECK(dedans(box, zone, 1.5f));
                    for (size_t j = i + 1; j < textes.size(); ++j) {
                        const bool over = contact(box, textes[j].second);
                        if (over) std::printf("  se chevauchent (monde de %d, %s, case %d) : « %s » et « %s »\n", monde, langue, c, textes[i].first.c_str(), textes[j].first.c_str());
                        CHECK(!over);
                    }
                }
                Rect row;
                for (int r = 0; r < rangees; ++r) {
                    CHECK(v.ui().navigableRect("pause/pouv" + std::to_string(r), row));
                    CHECK(dedans(row, m->layout().content, 1.5f));
                    for (const auto& [text, box] : textes) CHECK(!contact(row, box));
                }
            }
            CHECK(endormies == 3);
        }
    }
    v.fermer();
}
