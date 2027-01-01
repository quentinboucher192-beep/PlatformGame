// L'Outremonde, its bestiary (docs/OUTREMONDE_BESTIAIRE.md): the creatures met kept in the save, the list region by region,
// each shadow that can be lifted, a meeting in the real game loop (headless), and the tab « Bestiaire » of the pause at the
// keyboard, the pad and the mouse, measured at three window sizes in French and in English.

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/rendering/Renderer.h"
#include "engine/rendering/Text.h"
#include "game/GameServices.h"
#include "editors/enemy_editor/EnemyEditAccess.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/EnemyPackage.h"
#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/gameplay/GameWorld.h"
#include "game/outremonde/Monde.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "tests/TestFramework.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/OutremondeScreens.h"
#include "ui/screens/PauseMenu.h"
#include "ui/screens/PauseScene.h"
#include "ui/widgets/CosmicStyle.h"
#include "ui/widgets/CosmicStyle2.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;
using outremonde::Fiche;
using outremonde::Layout;
using outremonde::Save;

namespace {
constexpr const char* kGardienne = "gardien_1888_4448";  // the guardian of the Racines, as the saves name her

ContentDatabase& content() {
    static ContentDatabase c;
    static bool loaded = false;
    if (!loaded) {
        c.reload();
        loaded = true;
    }
    return c;
}

LevelData monde() {
    std::string err;
    auto level = outremonde::loadLevel(&err);
    if (!level) std::printf("  Outremonde illisible : %s\n", err.c_str());
    CHECK(level.has_value());
    return level ? *level : LevelData{};
}

int compte(const std::vector<Fiche>& l, bool gardiens, bool vuesSeulement = false) {
    return static_cast<int>(std::count_if(l.begin(), l.end(), [&](const Fiche& f) { return f.def->isBoss == gardiens && (!vuesSeulement || f.vue); }));
}

struct Dessin {
    std::string text;
    Rect box, clip;
    uint64_t index = 0;  // TextRenderer::drawCount() once drawn
};

/// What a text's letters cover: its box without the font's line spacing above and below.
Rect encre(const Rect& r) { return {r.x + 0.5f, r.y + r.h * 0.12f, std::max(0.0f, r.w - 1.0f), r.h * 0.76f}; }
bool dedans(const Rect& r, const Rect& box, float tol = 0.75f) {
    return r.x >= box.x - tol && r.y >= box.y - tol && r.right() <= box.right() + tol && r.bottom() <= box.bottom() + tol;
}
bool contact(const Rect& a, const Rect& b) {
    return !a.empty() && !b.empty() && a.x < b.right() - 0.5f && b.x < a.right() - 0.5f && a.y < b.bottom() - 0.5f && b.y < a.bottom() - 0.5f;
}

/// A visit in the real game loop, from `depart` (the save before it), in a window of that size.
struct Visite {
    Application app;
    std::unique_ptr<GameServices> g;
    GameScene* game = nullptr;
    std::vector<Dessin> dessins;  // the texts drawn since it was last cleared

    /// `monde` false: no visit at all (a screen of test is pushed instead: nothing of the world's 65 rooms to load).
    explicit Visite(int width = 1280, int height = 720, const Save* depart = nullptr, const char* langueDe = "fr", bool monde = true) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        oublier();
        if (depart) CHECK(depart->write());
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
        langue(langueDe);
        TextRenderer& t = app.text();
        t.setListener([this, &t](std::string_view s, const Rect& box, const Rect& clip) {
            if (dessins.size() > 20000) dessins.clear();
            dessins.push_back({std::string(s), box, clip, t.drawCount()});
        });
        if (monde) entrer();
    }
    ~Visite() {
        sortir();
        app.text().setListener(nullptr);
        app.onSceneRender = nullptr;
        langue("fr");
        g.reset();
        app.shutdown();
        oublier();
    }
    static void oublier() {
        std::error_code ec;
        std::filesystem::remove(Save::file(), ec);
    }
    void langue(const char* code) {
        g->settings.language = code;
        g->applySettings();
    }
    void entrer() {
        std::unique_ptr<Scene> scene = makeOutremonde(*g);
        game = static_cast<GameScene*>(scene.get());
        CHECK(game != nullptr);
        if (scene) app.pushScene(std::move(scene));
        app.runFrames(20);
    }
    void sortir() {
        while (app.topScene()) {
            app.popScene();
            app.runFrames(2);
        }
        game = nullptr;
    }
    void taille(int w, int h) {
        app.setWindowSize(w, h);
        app.renderer().refreshOutputSize();
        app.runFrames(2);
    }
    GameWorld& w() { return *game->world(); }
    UIContext& ui() { return g->ui; }
    const std::set<std::string>& vues() { return game->outremondeSaveData().vues; }

    void press(SDL_Scancode sc, SDL_Keycode k, int images = 3) {
        SDL_Event e{};
        e.type = SDL_EVENT_KEY_DOWN;
        e.key.scancode = sc;
        e.key.key = k;
        e.key.down = true;
        SDL_PushEvent(&e);
        e.type = SDL_EVENT_KEY_UP;
        e.key.down = false;
        SDL_PushEvent(&e);
        app.runFrames(images);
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
    void souris(Vec2 at) {
        SDL_Event e{};
        e.type = SDL_EVENT_MOUSE_MOTION;
        e.motion.x = at.x;
        e.motion.y = at.y;
        e.motion.xrel = 1.0f;
        SDL_PushEvent(&e);
        app.runFrames(3);
    }
    void clic(Vec2 at) {
        souris(at);
        SDL_Event e{};
        e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        e.button.button = SDL_BUTTON_LEFT;
        e.button.down = true;
        e.button.x = at.x;
        e.button.y = at.y;
        SDL_PushEvent(&e);
        app.runFrames(2);
        e.type = SDL_EVENT_MOUSE_BUTTON_UP;
        e.button.down = false;
        SDL_PushEvent(&e);
        app.runFrames(3);
    }
    /// ↓ until that stop of the pause has the focus.
    bool descendre(const std::string& id) {
        for (int i = 0; i < 280 && !g->ui.focused("pause/" + id); ++i) press(SDL_SCANCODE_DOWN, SDLK_DOWN);
        return g->ui.focused("pause/" + id);
    }
    /// ← to the first case of the row that has the focus (the column is kept from a row to the next).
    void debutDeRangee(const OutremondeBestiaireVue& b) {
        for (int i = 0; i < 12 && b.col > 0; ++i) press(SDL_SCANCODE_LEFT, SDLK_LEFT, 2);
    }
    /// The texts of one frame.
    std::vector<Dessin> image() {
        dessins.clear();
        app.runFrames(1);
        return dessins;
    }
    bool ecrit(const std::string& fr) {
        const std::string t = i18n::tr(fr);
        for (const Dessin& d : image())
            if (d.text == t) return true;
        return false;
    }
    /// Every word of one frame, a sentence cut into lines read whole.
    std::string lu() {
        std::string all;
        for (const Dessin& d : image()) all += d.text + " ";
        return all;
    }
    PauseScene* pause = nullptr;
    /// The pause, on its tab « Bestiaire » (its rank read in PauseScene::tabs()); false when it has none.
    bool ouvrirBestiaire() {
        auto scene = std::make_unique<PauseScene>(*g, *game);
        pause = scene.get();
        app.pushScene(std::move(scene));
        app.runFrames(5);
        const std::vector<std::string> tabs = pause->tabs();
        const auto it = std::find(tabs.begin(), tabs.end(), std::string(kOutremondeBestiaireTab));
        if (it == tabs.end()) return false;
        const int rang = static_cast<int>(it - tabs.begin());
        for (int i = 0; i < 8 && PauseMenu::drawnLast()->tab() != rang; ++i) press(SDL_SCANCODE_E, SDLK_E);
        CHECK(PauseMenu::drawnLast() && PauseMenu::drawnLast()->tab() == rang);
        app.runFrames(2);
        return true;
    }
    void fermerPause() {
        if (app.topScene() != game) app.popScene();
        app.runFrames(3);
        pause = nullptr;
    }
    /// An enemy of this definition placed in the world as built (null: none).
    const LevelObject* pose(const std::string& def, bool boss = false) {
        for (const LevelObject& o : w().level().objects)
            if (o.type == "enemy" && o.propStr("enemy") == def && o.prop<bool>("boss", false) == boss) return &o;
        return nullptr;
    }
    Enemy* ennemi(const std::string& objet) {
        for (const auto& e : w().enemies())
            if (e->objectId() == objet) return e.get();
        return nullptr;
    }
};

/// The chips and the first region's count, as the list of this pause gives them (the world may hold more regions one day).
void verifierComptes(Visite& v) {
    const std::vector<Fiche>& l = v.pause->bestiaire().fiches;
    CHECK(!l.empty());
    if (l.empty()) return;
    const int ct = compte(l, false), gt = compte(l, true);
    CHECK(v.ecrit(std::to_string(compte(l, false, true)) + "/" + std::to_string(ct)));
    CHECK(v.ecrit(ct > 1 ? "créatures" : "créature"));
    // The guardians, and the champions since 2.201: one chip each, or one count of « boss » when they do not fit one line.
    int gv = 0, gg = 0, cv = 0, cc = 0;
    for (const Fiche& f : l) {
        if (f.genre == Fiche::Genre::Gardien) ++gg, gv += f.vue ? 1 : 0;
        if (f.genre == Fiche::Genre::Champion) ++cc, cv += f.vue ? 1 : 0;
    }
    if (cc == 0 || !v.ecrit("\x1F" "plusieurs|boss")) {
        CHECK(v.ecrit(std::to_string(gv) + "/" + std::to_string(gg)));
        CHECK(v.ecrit(gg > 1 ? "gardiens" : "gardien"));  // one guardian: singular
        if (cc > 0) CHECK(v.ecrit(std::to_string(cv) + "/" + std::to_string(cc)));
    } else
        CHECK(v.ecrit(std::to_string(compte(l, true, true)) + "/" + std::to_string(gt)));
    int vues = 0, total = 0;
    for (const Fiche& f : l)
        if (f.region.id == l.front().region.id) ++total, vues += f.vue ? 1 : 0;
    v.ui().setScroll("pause/best", 0.0f);  // the first region's line in view
    v.app.runFrames(2);
    CHECK(v.ecrit(l.front().region.name));
    CHECK(v.ecrit(std::to_string(vues) + "/" + std::to_string(total)));
}

/// The texts of a frame of the tab: none out of its zone, none over another, no tab's label cut.
void verifierImage(Visite& v, const OutremondeBestiaireVue& b, const PauseMenu& menu, const std::vector<std::string>& onglets, const char* quand) {
    CHECK(!b.grille.empty());
    CHECK(!b.fiche.empty());
    CHECK(!contact(b.grille, b.fiche));
    const std::vector<Dessin> image = v.image();
    const auto [de, a] = menu.textRange();  // the pause's own texts: the game under it has its messages
    std::vector<Dessin> grille, fiche;
    for (const Dessin& d : image) {
        if (d.text.empty() || d.box.empty() || d.index <= de || d.index > a) continue;
        if (std::abs(d.clip.x - b.grille.x) < 1.0f && std::abs(d.clip.y - b.grille.y) < 1.0f && std::abs(d.clip.w - b.grille.w) < 1.0f &&
            std::abs(d.clip.h - b.grille.h) < 1.0f) {  // drawn in the grid's scroll
            if (d.box.intersects(d.clip)) grille.push_back(d);  // whole: a name must not leave its case under the clip
        } else if (contact(encre(d.box), b.fiche)) {
            fiche.push_back(d);
        }
    }
    CHECK(!fiche.empty());
    auto dire = [&](const char* quoi, const Dessin& a, const Dessin* c = nullptr) {
        std::printf("  bestiaire (%s, %dx%d) : %s : « %s »%s%s%s\n", quand, static_cast<int>(v.ui().screenW()), static_cast<int>(v.ui().screenH()), quoi, a.text.c_str(),
                    c ? " et « " : "", c ? c->text.c_str() : "", c ? " »" : "");
    };
    for (const std::vector<Dessin>* zone : {&grille, &fiche}) {
        const Rect& in = zone == &grille ? b.grille : b.fiche;
        for (size_t i = 0; i < zone->size(); ++i) {
            const Dessin& a = (*zone)[i];
            bool ok = dedans(zone == &grille ? a.box.intersection(a.clip) : encre(a.box), in);
            if (zone == &grille) {
                // Whole in its case or band; a region's line touches none and keeps to the grid's width.
                bool dansUne = false, touche = false;
                for (const Rect& c : b.cases) {
                    dansUne = dansUne || dedans(encre(a.box), c);
                    touche = touche || contact(encre(a.box), c);
                }
                ok = ok && (dansUne || (!touche && a.box.x >= in.x - 0.75f && a.box.right() <= in.right() + 0.75f));
            }
            if (!ok) dire("hors de sa zone", a);
            CHECK(ok);
            for (size_t j = i + 1; j < zone->size(); ++j) {
                const bool touche = contact(encre(a.box), encre((*zone)[j].box));
                if (touche) dire("se recouvrent", a, &(*zone)[j]);
                CHECK(!touche);
            }
        }
    }
    // The tabs: each label whole (capitals), none shortened.
    for (const std::string& tab : onglets) {
        const std::string label = cstyle::upper(i18n::tr(tab));
        const bool la = std::any_of(image.begin(), image.end(), [&](const Dessin& d) { return d.text == label; });
        if (!la) std::printf("  bestiaire (%s) : onglet « %s » tronqué ou absent\n", quand, label.c_str());
        CHECK(la);
    }
}

/// Every card pointed at with the keys, one after the other; the texts checked at each.
int parcourir(Visite& v, const OutremondeBestiaireVue& b, const PauseMenu& menu, const std::vector<std::string>& onglets, const char* quand) {
    int vus = 0;
    std::set<int> faits;
    for (int r = 0; r < 120; ++r) {
        const std::string id = "pause/best" + std::to_string(r);
        if (!v.ui().navigable(id)) break;
        for (int i = 0; i < 280 && !v.ui().focused(id); ++i) v.press(SDL_SCANCODE_DOWN, SDLK_DOWN, 2);
        CHECK(v.ui().focused(id));
        v.debutDeRangee(b);
        for (int c = 0; c < 12; ++c) {
            if (!faits.insert(b.choisi).second) break;
            verifierImage(v, b, menu, onglets, quand);
            ++vus;
            v.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT, 2);
        }
    }
    return vus;
}

/// A small screen of test: the pause's frame around a bestiary given as it is (a hundred cards).
struct Ecran : Scene {
    GameServices& g;
    PauseMenu menu;
    OutremondeBestiaireVue vue;
    float t = 0.0f, garde = 0.0f;
    std::vector<std::string> onglets = {kOutremondeBestiaireTab};  // the tabs beside it (their labels share the bar)
    explicit Ecran(GameServices& services) : g(services) {}
    void onEnter() override {
        g.ui.pushId("pause");
        menu.open(g.ui, 0.0f);
        g.ui.popId();
    }
    void update(float dt) override { t += dt; }
    void render(float) override {
        UIContext& ui = g.ui;
        const float dt = g.app.frameTime() / 1000.0f;
        ui.begin(g.app, dt);
        PauseMenu::Spec spec;
        spec.header.chip = "Outremonde";
        spec.tabs = onglets;
        spec.pagesTab = static_cast<int>(std::find(onglets.begin(), onglets.end(), std::string(kOutremondeBestiaireTab)) - onglets.begin());
        spec.pagesHint = "Régions";  // as PauseScene declares them
        menu.setTab(static_cast<int>(std::find(onglets.begin(), onglets.end(), std::string(kOutremondeBestiaireTab)) - onglets.begin()));
        ui.pushId("pause");
        menu.begin(ui, g.app.input(), spec, t, dt, cstyle::Motion::from(g.settings.graphics.particleQuality, g.settings.graphics.screenShake));
        menu.resume("L'exploration reprend où elle s'est arrêtée");
        menu.quit("Retour à la carte", "", "Tout ce qui a été trouvé est gardé");
        if (garde > 0.0f) menu.reserveRows(0, garde);  // room kept for something else: none left for a row
        drawOutremondeBestiaire(g, menu, vue);
        menu.end();
        ui.popId();
        ui.end();
    }
};
}  // namespace

// 1 ------------------------------------------------------------------------------------------------
TEST_CASE("outremonde bestiaire 1: the creatures met come back as written; absent, damaged or hostile, what can be read") {
    Save s;
    s.vues = {"radicelle", "akene", "aieule_racine"};
    const Json j = Json::parse(s.toJson().dump());  // through the text of a file
    CHECK(j["version"] == 1);                         // a key more, the same version: an older game keeps it (Save::extra)
    CHECK(j["vues"].is_array());
    CHECK(Save::fromJson(j).vues == s.vues);
    Json vieux = j;
    vieux.erase("vues");
    CHECK(Save::fromJson(vieux).vues.empty());  // a save of before: nothing guessed
    Json abime = j;
    abime["vues"] = Json::array({"radicelle", 7, nullptr, std::string(65, 'a'), "", Json::object(), "akene"});
    CHECK(Save::fromJson(abime).vues == std::set<std::string>({"radicelle", "akene"}));
    abime["vues"] = "radicelle";
    CHECK(Save::fromJson(abime).vues.empty());
    // A later version's file: read, shown, never written over.
    Json futur = j;
    futur["version"] = 2;
    const Save f = Save::fromJson(futur);
    CHECK(f.newer);
    CHECK(f.vues == s.vues);
    // What a later step keeps beside it goes back as it is.
    Json plus = j;
    plus["plus_tard"] = Json{{"a", 1}};
    CHECK(Save::fromJson(plus).toJson()["plus_tard"] == plus["plus_tard"]);
}

// 2 ------------------------------------------------------------------------------------------------
TEST_CASE("outremonde bestiaire 2: the list — every creature of the whole world, the regions built first, the guardians last; a beaten guardian was met") {
    const LevelData level = monde();
    const Layout lay = Layout::of(level);
    Save s;
    const std::vector<Fiche> neuf = outremonde::bestiaire(content(), level, s);
    // What is expected: every creature of L'Outremonde among the game's own definitions — the whole world, not only the
    // regions built; a region delivered without its name in the list would be missing here.
    std::set<std::string> attendus, listes;
    for (const EnemyDefinition* d : content().enemies())
        if (d->builtin && !d->outremonde.empty()) attendus.insert(d->id);
    for (const Fiche& f : neuf) {
        CHECK(f.def != nullptr);
        CHECK(listes.insert(f.def->id).second);  // once each
        CHECK(f.def->builtin);
        CHECK(f.def->outremonde == f.region.id);
        CHECK(!f.vue);  // a new game: every one a shadow
        CHECK(!f.vaincu);
        CHECK(f.ouverte == (lay.region(f.region.id) != nullptr));  // open: its rooms are in the world as built
        CHECK(!f.region.name.empty());
        CHECK(f.region.name != "Outremonde");  // a region delivered without its name in bestiaire(): named here first
    }
    CHECK(listes == attendus);
    // The regions still to come: after those built, each with its eight creatures then its guardian, in its colour.
    bool fermee = false;
    for (const Fiche& f : neuf) {
        if (fermee) CHECK(!f.ouverte);
        fermee = fermee || !f.ouverte;
    }
    for (const auto& [id, nom, gardien] : {std::tuple<const char*, const char*, const char*>{"conduits", "Les Conduits", "ver_conduits"},
                                            {"sables", "Les Sables creux", "reine_sables"},
                                            {"forge", "La Forge noyée", "fondeur"},
                                            {"lacs", "Les Lacs du dessous", "leviathan_pale"},
                                            {"cite", "La Cité des engrenages", "horloge_sans_aiguilles"},
                                            {"coeur", "Le Cœur de l'Outremonde", "coeur_lui_meme"},
                                            {"galeries", "Les Galeries de poussière", "tisseur_poussiere"},
                                            {"ciel", "Le Ciel des épaves", "amiral_fantome"}}) {
        if (lay.region(id)) continue;  // built since: the level names it
        std::vector<const Fiche*> l;
        for (const Fiche& f : neuf)
            if (f.region.id == id) l.push_back(&f);
        // 2.236: the Ondoyelle, a mount of the Lacs, waits with them; 2.242: the Scorielle, the Forge's lava mount.
        const size_t n = std::string_view(id) == "lacs" || std::string_view(id) == "forge" ? 10
                         : std::string_view(id) == "coeur"                                  ? 30  // 1er janvier: 20 creatures, 9 bosses, its guardian
                         : std::string_view(id) == "galeries"                               ? 30  // 1er janvier: 20 creatures, 9 bosses, the Tisseur
                         : std::string_view(id) == "ciel"                                   ? 30  // 1er janvier: 20 creatures, 9 bosses, the Amiral
                                                                                            : 9;
        CHECK(l.size() == n);
        if (l.size() != n) continue;
        CHECK(l[0]->region.name == nom);
        CHECK(l.back()->def->id == gardien);
        CHECK(l[0]->region.color == Color::fromHex(l.back()->def->barColor, Color::black()));
        CHECK(compte(neuf, true) >= 2);
    }
    // The Racines as delivered: fifty creatures (eight, the seven of the second wave, 2.201, the three thorns, 2.222, the
    // twelve of the third wave, 2.225, the ten of the fourth, 2.227, and the ten of the fifth, 2.231), then their nine champions (L'Écorcé, since 2.211 L'Épervière, Le Déraciné and
    // Haute-Voile, since 2.232 the five lords: La Roncière, Le Grand Gui, Le Pleure-Sève, Le Coprin, Le Lucane), then their guardian last.
    std::vector<const Fiche*> racines;
    for (const Fiche& f : neuf)
        if (f.region.id == "racines") racines.push_back(&f);
    // 2.236: and the three mounts of the Racines (Cerfrêne, Grimpaud, Cirrelle) once the world places them (their
    // definitions come with it: tools/contentgen/outremonde.py, then tools/levelgen/outremonde.py).
    const size_t betes = content().enemy("cerfrene") ? 53 : 50;
    CHECK(racines.size() == betes + 10);
    if (racines.size() == betes + 10) {
        for (size_t i = 0; i < betes; ++i) CHECK(!racines[i]->def->isBoss);
        std::set<std::string> champions;
        for (size_t i = betes; i < betes + 9; ++i) {
            CHECK(racines[i]->genre == Fiche::Genre::Champion);
            champions.insert(racines[i]->def->id);
        }
        CHECK((champions == std::set<std::string>{"ecorce", "eperviere", "deracine", "haute_voile", "ronciere", "grand_gui", "pleure_seve",
                                                  "coprin", "lucane"}));
        CHECK(racines.back()->def->id == "aieule_racine");
        CHECK(racines.back()->genre == Fiche::Genre::Gardien);
        CHECK(racines[0]->region.name == "Les Racines suspendues");
    }
    // Region by region, in the world's order; in each, the guardians last.
    for (size_t i = 1; i < neuf.size(); ++i) {
        const bool meme = neuf[i - 1].region.id == neuf[i].region.id;
        if (meme) CHECK(!(neuf[i - 1].def->isBoss && !neuf[i].def->isBoss));
        else
            for (size_t k = i + 1; k < neuf.size(); ++k) CHECK(neuf[k].region.id != neuf[i - 1].region.id);
    }
    // Met: by its definition's id. Unknown ids, a creature of the campaign, an object's id: nothing changes.
    // … nor a creature of a region not open (a file changed by hand): its shadow stays.
    s.vues = {"radicelle", "glowmite", "inconnue", kGardienne, ""};
    for (const Fiche& f : neuf)
        if (!f.ouverte) s.vues.insert(f.def->id);
    int vues = 0;
    for (const Fiche& f : outremonde::bestiaire(content(), level, s)) {
        CHECK(f.vue == (f.def->id == "radicelle"));
        CHECK(!f.vaincu);
        vues += f.vue ? 1 : 0;
    }
    CHECK(vues == 1);
    CHECK(outremonde::bestiaire(content(), level, s).size() == neuf.size());
    // The guardian taken (a save of before the bestiary too: 2.191 named her so): met and beaten, without « vues ».
    Save battue;
    battue.taken = {kGardienne};
    for (const Fiche& f : outremonde::bestiaire(content(), level, battue)) {
        CHECK(f.vue == (f.def->id == "aieule_racine"));
        CHECK(f.vaincu == (f.def->id == "aieule_racine"));
    }
    // An object taken that is no guardian reveals nothing, even named like a creature.
    Save autre;
    for (const LevelObject& o : level.objects)
        if (o.type == "enemy" && !o.prop<bool>("boss", false)) autre.taken.insert(o.id);
    autre.taken.insert("radicelle");
    CHECK(compte(outremonde::bestiaire(content(), level, autre), false, true) == 0);
    CHECK(compte(outremonde::bestiaire(content(), level, autre), true, true) == 0);
    // A level without regions (any level of the campaign), or whose only region has no creature: an empty list, no tab.
    CHECK(outremonde::bestiaire(content(), LevelData{}, s).empty());
    LevelData essai;
    essai.metadata = Json{{"outremonde", {{"regions", Json::array({{{"id", "antichambre"}, {"name", "L'Antichambre"}, {"color", "#ffffff"}}})}}}};
    CHECK(outremonde::bestiaire(content(), essai, s).empty());
    essai.metadata = Json{{"outremonde", {{"regions", Json::array({{{"id", ""}, {"name", ""}}})}}}};  // nor the campaign's (no region: "")
    CHECK(outremonde::bestiaire(content(), essai, s).empty());
}

// 3 ------------------------------------------------------------------------------------------------
TEST_CASE("outremonde bestiaire 3: every shadow of a region open can be lifted — each creature listed there is placed in the world, or called by one that is") {
    const LevelData level = monde();
    std::set<std::string> la;
    std::vector<std::string> file;
    // Every file of the world (2.211: three champions of the Racines are only in the second): a creature met there
    // lifts its shadow as well, the save keeps what was seen whatever the file.
    for (const outremonde::Monde::Fichier& fi : outremonde::Monde::lire().fichiers) {
        std::string err;
        const auto lu = outremonde::loadLevel(&err, fi.fichier.c_str());
        if (!lu) std::printf("  bestiaire : %s illisible : %s\n", fi.fichier.c_str(), err.c_str());
        CHECK(lu.has_value());
        if (!lu) continue;
        for (const LevelObject& o : lu->objects)
            if (o.type == "enemy" && la.insert(o.propStr("enemy")).second) file.push_back(o.propStr("enemy"));
    }
    while (!file.empty()) {  // what the creatures placed call, and what those call
        const EnemyDefinition* d = content().enemy(file.back());
        file.pop_back();
        if (!d) continue;
        auto ajoute = [&](const std::string& id) {
            if (!id.empty() && la.insert(id).second) file.push_back(id);
        };
        for (const AttackDef& a : d->attacks)
            if (a.type == AttackType::Summon) ajoute(a.summonId);
        if (d->deathSpawnCount > 0) ajoute(d->deathSpawnId);
    }
    const std::vector<Fiche> liste = outremonde::bestiaire(content(), level, Save{});
    CHECK(!liste.empty());
    for (const Fiche& f : liste) {
        // What the card shows comes from the definition: nothing invented here.
        CHECK(!f.def->name.empty());
        CHECK(!f.def->animation.empty());
        if (!f.ouverte) {  // a region still to come: nothing of it in the world, and its shadow says so
            CHECK(!la.contains(f.def->id));
            continue;
        }
        if (!la.contains(f.def->id)) std::printf("  bestiaire : « %s » (%s) ne se rencontre nulle part : son ombre ne se lèverait jamais\n", f.def->name.c_str(), f.def->id.c_str());
        CHECK(la.contains(f.def->id));
    }
}

// 4 ------------------------------------------------------------------------------------------------
TEST_CASE("outremonde bestiaire 4: a meeting in the real game loop — awake, on screen, in Nova's room; written at once, told once, kept") {
    Visite v(960, 540);
    CHECK(v.game && v.game->world() && v.game->inOutremonde());
    CHECK(v.w().training());  // nothing of it counts elsewhere
    CHECK(v.vues().empty());
    const std::set<std::string> galerie = v.g->collection.met;
    const size_t fiches = v.game->outremondeBestiaire().size();
    CHECK(fiches >= 9);
    CHECK(v.game->outremondePrendreNeuves().empty());

    // A creature in the camera's view but not in Nova's room is not met; the same one in her room is. The camera keeps to
    // the room she is in, so the rule shows where a room is smaller than the view: a nook dug at a room's edge.
    const Layout lay = Layout::of(v.w().level());
    bool essaye = false;
    for (const outremonde::Room& coin : lay.rooms) {
        if (!coin.id.starts_with("recoin_") || essaye) continue;
        const Rect salle = coin.rect;
        const Vec2 pieds{salle.center().x, salle.bottom() - 2.0f};
        auto tenir = [&] {  // held there (only the rule is tried, not the way in)
            v.w().player().teleportTo(pieds);
            v.w().player().vel = {};
        };
        for (int i = 0; i < 60; ++i) {  // the camera settles
            tenir();
            v.app.runFrames(1);
        }
        if (!v.vues().empty() || !v.w().player().alive() || lay.roomAt(v.w().player().box.center()) < 0) continue;
        if (lay.rooms[static_cast<size_t>(lay.roomAt(v.w().player().box.center()))].id != coin.id) continue;
        const Rect champ = v.w().camera().visibleArea(v.app.renderer().width(), v.app.renderer().height());
        const Vec2 dehors{salle.center().x, salle.y - 70.0f};  // above the nook, in the room it was dug from
        if (!champ.contains(dehors)) continue;
        essaye = true;
        Enemy* e = v.w().spawnEnemy(std::string("radicelle"), dehors, false, "essai");
        CHECK(e != nullptr);
        if (!e) break;
        for (int i = 0; i < 24; ++i) {  // held there: two checks of the gallery at least
            tenir();
            e->box.x = dehors.x - e->box.w * 0.5f;
            e->box.y = dehors.y - e->box.h * 0.5f;
            e->vel = {};
            CHECK(champ.intersects(e->box));
            CHECK(!salle.intersects(e->box));
            v.app.runFrames(1);
        }
        CHECK(e->alive());
        CHECK(!e->dormant());
        CHECK(v.vues().empty());
        CHECK(Save::load().vues.empty());
        for (int i = 0; i < 24; ++i) {
            tenir();
            e->box.x = pieds.x + 30.0f;
            e->box.y = pieds.y - e->box.h - 4.0f;
            e->vel = {};
            v.app.runFrames(1);
        }
        CHECK(v.vues() == std::set<std::string>({"radicelle"}));
    }
    CHECK(essaye);
    CHECK(Save::load().vues == std::set<std::string>({"radicelle"}));  // in the file, at once
    CHECK(v.g->collection.met == galerie);                             // not the campaign's gallery
    CHECK(v.game->outremondePrendreNeuves() == std::set<std::string>({"radicelle"}));
    CHECK(v.game->outremondePrendreNeuves().empty());  // told once
    // Met again: nothing new, nothing written again.
    v.app.runFrames(30);
    CHECK(v.game->outremondePrendreNeuves().empty());
    CHECK(v.game->outremondeBestiaire().size() == fiches);

    // The guardian: asleep in her lair, she does not count; her fight opened, she does.
    const LevelObject* g = v.pose("aieule_racine", true);
    CHECK(g != nullptr);
    if (g) {
        CHECK(g->id == kGardienne);
        Enemy* e = v.ennemi(g->id);
        CHECK(e != nullptr);
        if (e) {
            CHECK(e->dormant());
            // Asleep, on screen, in the room where Nova is: not met. Nova is held in a nook (never in the fight's zone,
            // which would wake her) and the sleeper is held beside her: only the rule is tried.
            const outremonde::Room* coin = nullptr;
            for (const outremonde::Room& r : lay.rooms)
                if (r.id.starts_with("recoin_") && !coin) coin = &r;
            CHECK(coin != nullptr);
            if (!coin) return;
            const Rect chez = e->box;
            const Vec2 pieds{coin->rect.center().x, coin->rect.bottom() - 2.0f};
            int endormie = 0;
            for (int i = 0; i < 90; ++i) {
                v.w().player().teleportTo(pieds);
                v.w().player().vel = {};
                e->box.x = pieds.x + 20.0f;
                e->box.y = pieds.y - e->box.h;
                v.app.runFrames(1);
                const Rect champ = v.w().camera().visibleArea(v.app.renderer().width(), v.app.renderer().height());
                if (i >= 60 && e->dormant() && champ.intersects(e->box) && coin->rect.intersects(e->box) &&
                    lay.roomAt(v.w().player().box.center()) >= 0 && lay.rooms[static_cast<size_t>(lay.roomAt(v.w().player().box.center()))].id == coin->id)
                    ++endormie;
            }
            CHECK(endormie >= 24);  // three checks of the gallery at least, the camera settled
            CHECK(e->dormant());
            CHECK(!v.vues().contains("aieule_racine"));
            CHECK(!Save::load().vues.contains("aieule_racine"));
            // Her fight opens: awake, still there, she is noted.
            e->wake(v.w());
            for (int i = 0; i < 20 && !v.vues().contains("aieule_racine"); ++i) {
                v.w().player().teleportTo(pieds);
                e->box.x = pieds.x + 20.0f;
                e->box.y = pieds.y - e->box.h;
                v.app.runFrames(1);
            }
            (void)chez;
            CHECK(v.vues().contains("aieule_racine"));
            CHECK(Save::load().vues.contains("aieule_racine"));
            for (const Fiche& f : v.game->outremondeBestiaire())
                if (f.def->id == "aieule_racine") CHECK(f.vue && !f.vaincu);
        }
    }
    // Met, then the visit made again before any pause (a life lost, « Recommencer »): still new in the next one, once.
    {
        Enemy* p = v.w().spawnEnemy(std::string("phyllie"), v.w().player().box.center() + Vec2{40.0f, -20.0f}, false, "essai3");
        CHECK(p != nullptr);
        for (int i = 0; i < 20 && !v.vues().contains("phyllie"); ++i) v.app.runFrames(1);
        CHECK(v.vues().contains("phyllie"));
        GameScene* avant = v.game;
        avant->restart();
        for (int i = 0; i < 60 && v.app.topScene() == avant; ++i) v.app.runFrames(5);
        v.app.runFrames(20);
        v.game = dynamic_cast<GameScene*>(v.app.topScene());
        CHECK(v.game && v.game != avant && v.game->world());
        if (!v.game) return;
        CHECK(v.vues().contains("phyllie"));
        const std::set<std::string> neuves = v.game->outremondePrendreNeuves();
        CHECK(neuves.contains("phyllie"));
        CHECK(v.game->outremondePrendreNeuves().empty());
    }
    // A mimic (the Perlaguet, an energy orb to the eye) in her room, on screen, awake: not met before it shows itself,
    // the bestiary must not give it away. It is held out of its reach, then beside her.
    {
        const Vec2 nova = v.w().player().box.center();
        const int room = lay.roomAt(nova);
        CHECK(room >= 0);
        if (room < 0) return;
        const Rect salle = lay.rooms[static_cast<size_t>(room)].rect;
        const float cote = salle.center().x >= nova.x ? 1.0f : -1.0f;  // toward the middle of the room
        Enemy* m = v.w().spawnEnemy(std::string("perlaguet"), nova + Vec2{cote * 100.0f, 0.0f}, false, "essai4");
        CHECK(m != nullptr);
        if (!m) return;
        auto tenir = [&](float dx) {
            const Vec2 n = v.w().player().box.center();
            m->box.x = n.x + dx - m->box.w * 0.5f;
            m->box.y = n.y - m->box.h * 0.5f;
            m->vel = {};
            v.app.runFrames(1);
        };
        for (int i = 0; i < 32; ++i) {  // two checks of the gallery at least (one every 0.25 s)
            tenir(cote * 100.0f);
            CHECK(v.w().camera().visibleArea(v.app.renderer().width(), v.app.renderer().height()).intersects(m->box));
            CHECK(salle.intersects(m->box));
        }
        CHECK(m->alive() && !m->dormant() && m->disguised());
        CHECK(!v.vues().contains("perlaguet"));
        for (int i = 0; i < 20 && !v.vues().contains("perlaguet"); ++i) tenir(cote * 40.0f);
        CHECK(!m->disguised());
        CHECK(v.vues().contains("perlaguet"));
        CHECK(Save::load().vues.contains("perlaguet"));
        CHECK(v.game->outremondePrendreNeuves().contains("perlaguet"));
    }
    // Kept at the next visit; nothing is « new » there (memory only).
    v.sortir();
    v.entrer();
    CHECK(v.game != nullptr);
    CHECK(v.vues().contains("radicelle"));
    CHECK(v.vues().contains("aieule_racine"));
    CHECK(v.game->outremondePrendreNeuves().empty());
    CHECK(v.g->collection.met == galerie);
}

// 5 ------------------------------------------------------------------------------------------------
TEST_CASE("outremonde bestiaire 4 bis: a save of before the bestiary — the creatures of the rooms already entered are known, none told as new") {
    // What 2.191 to 2.194 wrote: rooms entered, no « vues ». The room of this world that holds the fewest kinds of creatures.
    const LevelData level = monde();
    const Layout lay = Layout::of(level);
    std::map<std::string, std::set<std::string>> parSalle;  // room -> the creatures placed there (never a guardian)
    std::set<std::string> toutes;
    for (const LevelObject& o : level.objects) {
        if (o.type != "enemy" || o.prop<bool>("boss", false)) continue;
        const EnemyDefinition* d = content().enemy(o.propStr("enemy"));
        const int room = lay.roomAt(o.rect.center());
        if (!d || d->outremonde.empty() || room < 0) continue;
        parSalle[lay.rooms[static_cast<size_t>(room)].id].insert(d->id);
        toutes.insert(d->id);
    }
    CHECK(parSalle.size() >= 3);
    if (parSalle.empty()) return;
    const auto salle = std::min_element(parSalle.begin(), parSalle.end(), [](const auto& a, const auto& b) { return a.second.size() < b.second.size(); });
    const std::set<std::string> attendues = salle->second;
    CHECK(!attendues.empty());
    CHECK(attendues.size() < toutes.size());  // some creature lives only elsewhere: it stays a shadow

    Save vieux;
    vieux.visited = {salle->first};
    Json fichier = vieux.toJson();
    fichier.erase("vues");
    Visite v(960, 540);
    v.sortir();
    CHECK(FileUtil::saveJson(Save::file(), fichier));
    v.entrer();
    CHECK(v.game != nullptr);
    if (!v.game) return;
    CHECK(v.vues() == attendues);
    CHECK(v.game->outremondePrendreNeuves().empty());  // known already: no « nouvelle créature »
    int connues = 0;
    for (const Fiche& f : v.game->outremondeBestiaire()) {
        if (f.def->isBoss) continue;
        CHECK(f.vue == attendues.contains(f.def->id));
        connues += f.vue ? 1 : 0;
    }
    CHECK(connues == static_cast<int>(attendues.size()));

    // The same rooms in a save of this version (the key is there, empty): nothing is guessed.
    v.sortir();
    CHECK(vieux.write());
    v.entrer();
    CHECK(v.game != nullptr);
    if (v.game) CHECK(v.vues().empty());
}

TEST_CASE("outremonde bestiaire 5: a shadow tells nothing — no name, description nor attack before the meeting; then all of it, and the guardian's fight") {
    const EnemyDefinition* rad = content().enemy("radicelle");
    const EnemyDefinition* aieule = content().enemy("aieule_racine");
    CHECK(rad && aieule);
    if (!rad || !aieule) return;
    // What a shadow must not tell: its name, its description, the attacks that are its own (the guardian shares some names
    // with her creatures: « Pluie de samares »).
    auto connu = [](const std::string& lu, const EnemyDefinition& d, const std::vector<Fiche>& toutes) {
        bool attaque = false;
        for (const AttackDef& a : d.attacks) {
            bool partagee = false;
            for (const Fiche& o : toutes)
                if (o.vue && o.def != &d)
                    for (const AttackDef& b : o.def->attacks) partagee = partagee || b.name == a.name;
            attaque = attaque || (!partagee && lu.find(a.name) != std::string::npos);
        }
        return lu.find(d.name) != std::string::npos || attaque || lu.find(d.description.substr(0, 24)) != std::string::npos;
    };
    {
        Visite v;  // a new game: shadows only
        CHECK(v.ouvrirBestiaire());
        int fermees = 0;  // the first region and the one after it, not open yet: its shadows say so, guardian included
        for (int r = 0; r < 120 && v.ui().navigable("pause/best" + std::to_string(r)); ++r) {  // 2.201: the Racines take more rows
            CHECK(v.descendre("best" + std::to_string(r)));
            v.debutDeRangee(v.pause->bestiaire());
            for (int c = 0; c < 6; ++c) {
                const std::string lu = v.lu();
                for (const Fiche& f : v.pause->bestiaire().fiches) CHECK(!connu(lu, *f.def, v.pause->bestiaire().fiches));
                CHECK(lu.find("Points de vie") == std::string::npos);
                CHECK(lu.find("Attaques") == std::string::npos);
                const Fiche& f = v.pause->bestiaire().fiches[static_cast<size_t>(v.pause->bestiaire().choisi)];
                CHECK(lu.find(!f.ouverte ? "Région pas encore ouverte." : f.def->isBoss ? "Pas encore rencontré." : "Pas encore rencontrée.") != std::string::npos);
                fermees += f.ouverte ? 0 : 1;
                v.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
            }
        }
        CHECK(fermees > 0);
        CHECK(compte(v.pause->bestiaire().fiches, false, true) + compte(v.pause->bestiaire().fiches, true, true) == 0);
        verifierComptes(v);
        CHECK(v.ecrit("Gardien"));
    }
    {
        Save s;
        s.vues = {"radicelle", "aieule_racine"};
        Visite v(1280, 720, &s);
        CHECK(v.ouvrirBestiaire());
        // The first known creature is described as the tab opens.
        const OutremondeBestiaireVue& b = v.pause->bestiaire();
        CHECK(b.fiches[static_cast<size_t>(b.choisi)].vue);
        CHECK(compte(b.fiches, false, true) == 1);
        CHECK(compte(b.fiches, true, true) == 1);
        verifierComptes(v);
        bool radicelle = false, gardienne = false;
        for (int r = 0; r < 120 && v.ui().navigable("pause/best" + std::to_string(r)); ++r) {
            CHECK(v.descendre("best" + std::to_string(r)));
            v.debutDeRangee(v.pause->bestiaire());
            for (int c = 0; c < 6; ++c) {
                const std::string lu = v.lu();
                const Fiche& f = b.fiches[static_cast<size_t>(b.choisi)];
                for (const Fiche& o : b.fiches)
                    if (!o.vue) CHECK(!connu(lu, *o.def, b.fiches));
                if (f.def == nullptr) continue;
                if (f.def->id == "radicelle") {
                    radicelle = true;
                    CHECK(lu.find(rad->description.substr(0, 24)) != std::string::npos);
                    CHECK(lu.find("Points de vie") != std::string::npos);
                    CHECK(lu.find("Attaques") != std::string::npos);
                    CHECK(lu.find(rad->attacks.front().name) != std::string::npos);
                    CHECK(lu.find("Pas encore vaincu.") == std::string::npos || lu.find(aieule->name) != std::string::npos);
                }
                if (f.def->id == "aieule_racine") {
                    gardienne = true;
                    CHECK(lu.find(aieule->name) != std::string::npos);
                    CHECK(lu.find("Pas encore vaincu.") != std::string::npos);
                    CHECK(lu.find(aieule->attacks.front().name) != std::string::npos);
                    CHECK(lu.find("Vaincu ") == std::string::npos);
                }
                v.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
            }
        }
        CHECK(radicelle);
        CHECK(gardienne);
    }
    {
        Save s;  // beaten on an earlier visit (a save of before the bestiary: no « vues »)
        s.taken = {kGardienne};
        Visite v(1280, 720, &s);
        CHECK(v.ouvrirBestiaire());
        const std::string lu = v.lu();  // the only one known: described as the tab opens
        CHECK(lu.find(aieule->name) != std::string::npos);
        CHECK(lu.find("Vaincu") != std::string::npos);
        CHECK(lu.find("Pas encore vaincu.") == std::string::npos);
        CHECK(lu.find("Pas encore rencontré.") == std::string::npos);
        CHECK(compte(v.pause->bestiaire().fiches, false, true) == 0);
        CHECK(compte(v.pause->bestiaire().fiches, true, true) == 1);
        verifierComptes(v);
    }
}

// 6 ------------------------------------------------------------------------------------------------
TEST_CASE("outremonde bestiaire 6: at the keyboard, the pad and the mouse — the rows, the card pointed at; « Sac » keeps its rank; no list, no tab") {
    {
        Save s;
        s.vues = {"radicelle", "akene", "phyllie"};
        Visite v(1280, 720, &s);
        CHECK(v.ouvrirBestiaire());
        const std::vector<std::string> tabs = v.pause->tabs();
        CHECK(tabs.size() >= 5);
        CHECK(tabs[1] == "Carte");
        CHECK(tabs[2] == kOutremondeSacTab);
        CHECK(tabs.back() == "Réglages");
        CHECK(tabs[tabs.size() - 2] == kOutremondeBestiaireTab);
        const OutremondeBestiaireVue& b = v.pause->bestiaire();
        // ↓ to the first row, → changes the card, ↓ goes to the next row, in the same column.
        CHECK(v.descendre("best0"));
        const int a = b.choisi;
        CHECK(a == b.col);
        v.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
        CHECK(b.choisi == a + 1);
        v.press(SDL_SCANCODE_LEFT, SDLK_LEFT);
        v.press(SDL_SCANCODE_LEFT, SDLK_LEFT);  // bounded to the row
        CHECK(b.choisi == 0);
        CHECK(v.ui().focused("pause/best0"));
        v.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
        v.press(SDL_SCANCODE_DOWN, SDLK_DOWN);
        CHECK(v.ui().focused("pause/best1"));
        CHECK(b.choisi > 1);
        CHECK(b.col == 1);
        // The pad: the cross goes the same way.
        v.bouton(SDL_GAMEPAD_BUTTON_DPAD_UP);
        CHECK(v.ui().focused("pause/best0"));
        CHECK(b.choisi == 1);
        v.bouton(SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
        CHECK(b.choisi == 2);
        // Entrée and A have nothing to do there: nothing changes, nothing closes.
        v.press(SDL_SCANCODE_RETURN, SDLK_RETURN);
        v.bouton(SDL_GAMEPAD_BUTTON_SOUTH);
        CHECK(v.app.topScene() == v.pause);
        CHECK(b.choisi == 2);
        // The mouse: the case under it is described; the card stays when it leaves the grid.
        Rect r0, r1;
        CHECK(v.ui().navigableRect("pause/best0", r0));
        CHECK(v.ui().navigableRect("pause/best1", r1));
        v.souris({r0.x + 8.0f, r0.bottom() - 30.0f});
        CHECK(b.choisi == 0);
        v.souris({r1.x + 8.0f, r1.bottom() - 30.0f});
        const int survol = b.choisi;
        CHECK(survol > 2);
        v.souris({b.fiche.center().x, b.fiche.center().y});
        CHECK(b.choisi == survol);
        v.souris({2.0f, 2.0f});
        CHECK(b.choisi == survol);
        // The guardian's band is a row of its own, the last of the region.
        int rows = 0;
        while (v.ui().navigable("pause/best" + std::to_string(rows))) ++rows;
        CHECK(rows >= 3);
        // Page suiv. is this tab's own (the next region); on any other tab it still changes the tab, as Q / E do here.
        const int onglet = PauseMenu::drawnLast()->tab();
        v.press(SDL_SCANCODE_PAGEDOWN, SDLK_PAGEDOWN);
        CHECK(PauseMenu::drawnLast()->tab() == onglet);
        CHECK(b.fiches[static_cast<size_t>(b.choisi)].region.id != b.fiches.front().region.id);
        CHECK(b.col == 0);
        v.press(SDL_SCANCODE_Q, SDLK_Q);
        CHECK(PauseMenu::drawnLast()->tab() == onglet - 1);
        v.press(SDL_SCANCODE_PAGEDOWN, SDLK_PAGEDOWN);
        CHECK(PauseMenu::drawnLast()->tab() == onglet);
        v.app.runFrames(2);
        // The six tabs of a real visit: each label whole in the smallest window, in both languages.
        v.taille(960, 540);
        for (const char* langue : {"en", "fr"}) {
            v.langue(langue);
            v.app.runFrames(2);
            verifierImage(v, b, v.pause->menu(), v.pause->tabs(), langue);
        }
        // Échap resumes.
        v.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
        v.app.runFrames(3);
        CHECK(v.app.topScene() == v.game);
    }
    {
        // The mouse first, on a tab just opened: the keys go on from the row it points at, not from the row of the
        // creature described at the opening.
        Save s;
        s.vues = {"couvain"};  // the twelfth card by id (2.231; the Cupule in 2.227, the Glandin in 2.225, the Phyllie before): its row in view with the first one
        Visite v(1280, 720, &s);
        CHECK(v.ouvrirBestiaire());
        const OutremondeBestiaireVue& b = v.pause->bestiaire();
        auto rangee = [&](int r) { return v.ui().focused("pause/best" + std::to_string(r)); };
        auto dansLaGrille = [&] { return rangee(0) || rangee(1) || rangee(2); };
        CHECK(b.fiches[static_cast<size_t>(b.choisi)].def->id == "couvain");
        CHECK(b.choisi > 0);
        Rect r0, r1, reprendre;
        CHECK(v.ui().navigableRect("pause/best0", r0));
        CHECK(v.ui().navigableRect("pause/best1", r1));
        CHECK(v.ui().navigableRect("pause/resume", reprendre));
        v.souris({r0.x + 8.0f, r0.bottom() - 30.0f});
        CHECK(b.choisi == 0);
        v.press(SDL_SCANCODE_DOWN, SDLK_DOWN);
        CHECK(rangee(1));
        CHECK(b.choisi >= 4);  // in that row, the same column
        CHECK(b.col == 0);
        // The mouse on a card, then gone to an action (the focus with it): the keys, back to the grid, land on the row
        // of the creature described — it stays.
        v.souris({r1.x + 8.0f, r1.bottom() - 30.0f});
        const int decrite = b.choisi;
        CHECK(decrite >= 4);
        v.souris(reprendre.center());
        CHECK(!dansLaGrille());
        CHECK(b.choisi == decrite);
        for (int i = 0; i < 8 && !dansLaGrille(); ++i) v.press(SDL_SCANCODE_DOWN, SDLK_DOWN);
        v.app.runFrames(2);
        CHECK(rangee(1));
        CHECK(b.choisi == decrite);
    }
    {
        // The creatures met since the tab was last opened show their colours there: the first of them is described; once.
        Visite v;
        // … a creature of the campaign beside it is not this world's: never noted here (nor in the campaign's gallery).
        const std::set<std::string> galerie = v.g->collection.met;
        Enemy* e = v.w().spawnEnemy(std::string("phyllie"), v.w().player().box.center() + Vec2{50.0f, -20.0f}, false, "essai");
        Enemy* autre = v.w().spawnEnemy(std::string("glowmite"), v.w().player().box.center() + Vec2{-50.0f, -20.0f}, false, "essai2");
        CHECK(e != nullptr);
        CHECK(autre != nullptr);
        v.app.runFrames(12);
        CHECK(v.vues() == std::set<std::string>({"phyllie"}));
        CHECK(v.g->collection.met == galerie);
        CHECK(v.ouvrirBestiaire());
        const OutremondeBestiaireVue& b = v.pause->bestiaire();
        CHECK(b.neuves == std::set<std::string>({"phyllie"}));
        CHECK(b.fiches[static_cast<size_t>(b.choisi)].def->id == "phyllie");
        CHECK(b.depuis >= 0.0f);
        CHECK(v.ecrit("Phyllie"));  // its name at once: nothing waits for the colours
        // The keys reach the grid on its row: the new creature stays described, not the first of the list.
        // Its row: where its card is, the grid's columns counted (2.201: the Racines' list grew, its row with it).
        auto rangee = [&] {
            for (int r = 0; r < 120; ++r)
                if (v.ui().focused("pause/best" + std::to_string(r))) return r;
            return -1;
        };
        for (int i = 0; i < 8 && rangee() < 0; ++i) v.press(SDL_SCANCODE_DOWN, SDLK_DOWN);  // through the actions, then the tab
        v.app.runFrames(2);
        CHECK(rangee() >= 0);
        CHECK(b.fiches[static_cast<size_t>(b.choisi)].def->id == "phyllie");
        v.fermerPause();
        CHECK(v.ouvrirBestiaire());
        CHECK(v.pause->bestiaire().neuves.empty());
        CHECK(v.pause->bestiaire().fiches[static_cast<size_t>(v.pause->bestiaire().choisi)].def->id == "phyllie");  // the first known
    }
    {
        // Outside L'Outremonde: no list, no tab, nothing that tells of this world.
        Visite v;
        v.sortir();
        std::unique_ptr<Scene> scene = makeGameScene(*v.g, "aethra_01", PlayOptions{});
        GameScene* game = static_cast<GameScene*>(scene.get());
        CHECK(game != nullptr);
        if (game) {
            v.app.pushScene(std::move(scene));
            v.app.runFrames(20);
            CHECK(game->outremondeBestiaire().empty());
            CHECK(game->outremondePrendreNeuves().empty());
            PauseScene p(*v.g, *game);
            for (const std::string& t : p.tabs()) CHECK(t != kOutremondeBestiaireTab);
        }
    }
}

// 7 ------------------------------------------------------------------------------------------------
TEST_CASE("outremonde bestiaire 7: the tab measured — shadows, then all known, each card; three window sizes, French and English") {
    // One window for all, no world under it: the pause's frame around the real list (a screen of test), the window's
    // size and the language changed in place, two frames a key.
    Visite v(960, 540, nullptr, "fr", false);
    const LevelData level = monde();
    Save connu;
    for (const Fiche& f : outremonde::bestiaire(v.g->content, level, Save{})) connu.vues.insert(f.def->id);
    Save battu = connu;
    for (const LevelObject& o : level.objects)
        if (o.type == "enemy" && o.prop<bool>("boss", false)) battu.taken.insert(o.id);
    // 2.232: and those of the world's other files, which the bestiary reads through the index (seen from this file)
    const outremonde::Monde index = outremonde::Monde::lire();
    for (const outremonde::Monde::Fichier& f : index.fichiers)
        for (const outremonde::Monde::Fichier::Salle& salle : f.liste) battu.taken.insert(salle.gardiens.begin(), salle.gardiens.end());
    auto ecran = std::make_unique<Ecran>(*v.g);
    Ecran* e = ecran.get();
    // The tabs of a visit, as PauseScene::tabs() gives them (test 6 checks that list): six labels share the bar.
    e->onglets = {"\x1F" "onglet|Partie", "Carte", kOutremondeSacTab, "Pouvoirs", kOutremondeBestiaireTab, "Réglages"};
    v.app.pushScene(std::move(ecran));
    v.app.runFrames(3);
    constexpr std::pair<int, int> kTailles[] = {{960, 540}, {1280, 720}, {1920, 1080}};
    for (const auto& [w, h] : kTailles) {
        v.taille(w, h);
        for (const char* langue : {"fr", "en"}) {
            v.langue(langue);
            const std::string ou = std::string(langue) + " " + std::to_string(w) + "x" + std::to_string(h);
            for (const auto& [nom, save] : {std::pair<const char*, const Save*>{"ombres", nullptr}, {"connues", &connu}, {"vaincus", &battu}}) {
                e->vue = OutremondeBestiaireVue{};
                e->vue.fiches = outremonde::bestiaire(v.g->content, level, save ? *save : Save{}, &index);
                v.app.runFrames(2);
                const std::string quand = ou + ", " + nom;
                if (save == &battu) {  // only the guardians' bands change: each of them, « Vaincu » and its trophy
                    int gardiens = 0;
                    for (int r = 0; r < 120 && v.ui().navigable("pause/best" + std::to_string(r)); ++r) {
                        for (int i = 0; i < 280 && !v.ui().focused("pause/best" + std::to_string(r)); ++i) v.press(SDL_SCANCODE_DOWN, SDLK_DOWN, 2);
                        // A row of golden cases holds several bosses (the four champions of the Racines, 2.211): each of them.
                        v.debutDeRangee(e->vue);
                        std::set<int> faits;
                        for (int c = 0; c < 12 && faits.insert(e->vue.choisi).second; ++c, v.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT, 2)) {
                            const Fiche& f = e->vue.fiches[static_cast<size_t>(e->vue.choisi)];
                            if (!f.def->isBoss) break;
                            verifierImage(v, e->vue, e->menu, e->onglets, quand.c_str());
                            CHECK(v.ecrit(f.ouverte ? "Vaincu" : "Région pas encore ouverte."));  // a region to come: its band says so
                            ++gardiens;
                        }
                    }
                    CHECK(gardiens == compte(e->vue.fiches, true));  // every guardian's band was measured
                    continue;
                }
                CHECK(parcourir(v, e->vue, e->menu, e->onglets, quand.c_str()) == static_cast<int>(e->vue.fiches.size()));
            }
        }
    }
}

TEST_CASE("outremonde bestiaire 7 bis: a hundred cards — the last row reached with the keys, in view; a window too low draws its chips alone") {
    Visite v(960, 540, nullptr, "fr", false);
    const std::vector<Fiche> vrai = outremonde::bestiaire(v.g->content, monde(), Save{});
    CHECK(!vrai.empty());
    if (vrai.empty()) return;
    auto ecran = std::make_unique<Ecran>(*v.g);
    Ecran* e = ecran.get();
    for (int i = 0; i < 100; ++i) {
        Fiche f = vrai[static_cast<size_t>(i) % vrai.size()];
        f.region.id = "r" + std::to_string(i / 20);  // five regions of twenty
        f.vue = i % 3 != 0;
        e->vue.fiches.push_back(f);
    }
    v.app.pushScene(std::move(ecran));
    v.app.runFrames(5);
    int dernier = 0;
    while (v.ui().navigable("pause/best" + std::to_string(dernier + 1))) ++dernier;
    CHECK(dernier >= 20);
    {
        bool pluriel = false;  // several guardians: « gardiens »
        for (const Dessin& d : v.image()) pluriel = pluriel || d.text == i18n::tr("gardiens");
        CHECK(pluriel);
    }
    CHECK(v.descendre("best" + std::to_string(dernier)));
    v.app.runFrames(3);
    Rect r;
    CHECK(v.ui().navigableRect("pause/best" + std::to_string(dernier), r));
    CHECK(dedans(r, e->vue.grille, 1.0f));  // the scroll followed the focus
    CHECK(e->vue.choisi >= 99 - 12);
    // Back to the first row: its region's title in view with it.
    for (int i = 0; i < 280 && !v.ui().focused("pause/best0"); ++i) v.press(SDL_SCANCODE_UP, SDLK_UP);
    CHECK(v.ui().focused("pause/best0"));
    v.app.runFrames(3);
    CHECK(v.ui().navigableRect("pause/best0", r));
    CHECK(dedans(r, e->vue.grille, 1.0f));
    // The wheel over the grid (on its bar's lane: no case under the mouse) scrolls it; the card pointed at stays.
    const int choisi = e->vue.choisi;
    v.souris({e->vue.grille.right() - 3.0f, e->vue.grille.center().y});
    CHECK(e->vue.choisi == choisi);
    const float avant = r.y;
    {
        SDL_Event w{};
        w.type = SDL_EVENT_MOUSE_WHEEL;
        w.wheel.y = -2.0f;
        w.wheel.mouse_x = e->vue.grille.right() - 3.0f;
        w.wheel.mouse_y = e->vue.grille.center().y;
        SDL_PushEvent(&w);
        v.app.runFrames(3);
    }
    CHECK(v.ui().navigableRect("pause/best0", r));
    CHECK(r.y < avant - 20.0f);
    CHECK(e->vue.choisi == choisi);
    // The card stays when the mouse goes over it.
    v.souris(e->vue.fiche.center());
    CHECK(e->vue.choisi == choisi);
    // A tab with no room for a row: its chips alone, nothing begun (the new creatures wait for a drawing).
    e->vue = OutremondeBestiaireVue{};
    e->vue.fiches = vrai;
    e->garde = e->menu.layout().content.h;
    v.app.runFrames(3);
    CHECK(e->vue.grille.empty());
    CHECK(e->vue.fiche.empty());
    CHECK(e->vue.depuis < 0.0f);
    CHECK(!v.ui().navigable("pause/best0"));
    e->garde = 0.0f;
    v.app.runFrames(3);
    CHECK(!e->vue.grille.empty());
    CHECK(e->vue.depuis >= 0.0f);
}

// 8 ------------------------------------------------------------------------------------------------
TEST_CASE("outremonde bestiaire 8: the kinds — an elder form right after its species, the champions, wanderers and hidden bosses, the guardian last; two fields of display") {
    const LevelData level = monde();
    const EnemyDefinition* rad = content().enemy("radicelle");
    const EnemyDefinition* aieule = content().enemy("aieule_racine");
    const EnemyDefinition* glow = content().enemy("glowmite");
    CHECK(rad != nullptr);
    CHECK(aieule != nullptr);
    CHECK(glow != nullptr);
    if (!rad || !aieule || !glow) return;
    // No creature delivered carries them yet: definitions of trial, as the second wave will write them.
    auto essai = [](const EnemyDefinition& de, const char* id, const char* nom, const char* aineeDe, const char* genre, const char* region = "racines") {
        EnemyDefinition d = de;
        d.id = id;
        d.name = nom;
        d.elderOf = aineeDe;
        d.bossKind = genre;
        d.outremonde = region;
        d.builtin = true;
        return d;
    };
    const std::vector<EnemyDefinition> essais = {
        essai(*rad, "radicelle_ainee", "Zélée aînée", "radicelle", ""),      // by its name, the last of the creatures
        essai(*rad, "orpheline", "Aînée sans espèce", "inconnue", ""),       // its species is not there: its place by name
        essai(*rad, "exilee", "Exilée", "radicelle", "", "conduits"),        // its species is of another region
        essai(*aieule, "champ", "Zèbre champion", "", "champion"),
        essai(*aieule, "rodeur", "Bison errant", "", "errant"),
        essai(*aieule, "tapi", "Alpha caché", "", "cache"),
        essai(*aieule, "drole", "Aaa de quel genre", "", "nimporte"),        // a word not known: a guardian
    };
    std::vector<const EnemyDefinition*> tous = content().enemies();
    for (const EnemyDefinition& d : essais) tous.push_back(&d);
    std::stable_sort(tous.begin(), tous.end(), [](const EnemyDefinition* a, const EnemyDefinition* b) { return std::pair(a->isBoss, a->name) < std::pair(b->isBoss, b->name); });
    const std::vector<Fiche> l = outremonde::bestiaire(tous, level, Save{});
    auto rang = [&](const std::string& id) {
        for (size_t i = 0; i < l.size(); ++i)
            if (l[i].def->id == id) return static_cast<int>(i);
        return -1;
    };
    for (const EnemyDefinition& d : essais) CHECK(rang(d.id) >= 0);
    // The elder form: right after its species, whatever its name; marked.
    CHECK(rang("radicelle_ainee") == rang("radicelle") + 1);
    CHECK(l[static_cast<size_t>(rang("radicelle_ainee"))].ainee);
    CHECK(!l[static_cast<size_t>(rang("radicelle"))].ainee);
    CHECK(l[static_cast<size_t>(rang("orpheline"))].ainee);
    CHECK(l[static_cast<size_t>(rang("orpheline"))].region.id == "racines");
    CHECK(l[static_cast<size_t>(rang("exilee"))].region.id == "conduits");  // filed in its own region, never after a creature of another
    CHECK(rang("exilee") > rang("aieule_racine"));
    // In a region: the creatures, the champions, the wanderers, the hidden bosses, the guardians — never back.
    for (size_t i = 1; i < l.size(); ++i)
        if (l[i - 1].region.id == l[i].region.id) CHECK(static_cast<int>(l[i - 1].genre) <= static_cast<int>(l[i].genre));
    CHECK(l[static_cast<size_t>(rang("champ"))].genre == Fiche::Genre::Champion);
    CHECK(l[static_cast<size_t>(rang("rodeur"))].genre == Fiche::Genre::Errant);
    CHECK(l[static_cast<size_t>(rang("tapi"))].genre == Fiche::Genre::Cache);
    CHECK(l[static_cast<size_t>(rang("drole"))].genre == Fiche::Genre::Gardien);
    CHECK(l[static_cast<size_t>(rang("aieule_racine"))].genre == Fiche::Genre::Gardien);  // the field absent: a guardian
    CHECK(l[static_cast<size_t>(rang("radicelle"))].genre == Fiche::Genre::Creature);
    CHECK(rang("champ") < rang("rodeur"));
    CHECK(rang("rodeur") < rang("tapi"));
    CHECK(rang("tapi") < rang("aieule_racine"));
    // The region's colour stays its guardian's, not a champion's; a champion placed and taken is beaten like a guardian.
    CHECK(outremonde::bestiaire(tous, level, Save{}).size() == outremonde::bestiaire(content(), level, Save{}).size() + essais.size());
    // The two fields: written only when set (the definitions of before unchanged), read back, accepted by the rules of a
    // package without making a creature of this world, dropped by a copy and by a new name.
    CHECK(!rad->toJson().contains("bossKind"));
    CHECK(!rad->toJson().contains("elderOf"));
    const EnemyDefinition lue = EnemyDefinition::fromJson(essais[0].toJson());
    CHECK(lue.elderOf == "radicelle");
    CHECK(EnemyDefinition::fromJson(essais[3].toJson()).bossKind == "champion");
    EnemyDefinition paquet = *glow;  // a creature of a player that carries them
    paquet.bossKind = "champion";
    paquet.elderOf = "radicelle";
    EnemyCheck c;
    checkEnemyDefinition(EnemyRefs::ofGame(content()), paquet.toJson().dump(2), c);
    if (!c.ok()) std::printf("  bestiaire : un paquet qui porte bossKind / elderOf est refusé\n");
    CHECK(c.ok());
    std::vector<const EnemyDefinition*> avec = content().enemies();
    paquet.id = "du_joueur";
    paquet.builtin = false;
    avec.push_back(&paquet);
    CHECK(outremonde::bestiaire(avec, level, Save{}).size() == outremonde::bestiaire(content(), level, Save{}).size());  // not of this world
    const EnemyDefinition copie = duplicateForEditing(content(), essais[3]);
    CHECK(copie.bossKind.empty());
    CHECK(copie.elderOf.empty());
    CHECK(duplicateForEditing(content(), essais[0]).elderOf.empty());
    const Json renomme = Json::parse(renamedDefinition(essais[0].toJson().dump(2), "autre", "Autre"));
    CHECK(!renomme.contains("elderOf"));
    CHECK(!Json::parse(renamedDefinition(essais[3].toJson().dump(2), "autre2", "Autre")).contains("bossKind"));
}

// 9 ------------------------------------------------------------------------------------------------
TEST_CASE("outremonde bestiaire 9: from region to region with the pages, the pad and a chip; golden cases for the other bosses, an elder beside its species — measured") {
    Visite v(960, 540, nullptr, "fr", false);
    const std::vector<Fiche> vrai = outremonde::bestiaire(v.g->content, monde(), Save{});
    CHECK(!vrai.empty());
    if (vrai.empty()) return;
    // The list of a second wave, on the game's own drawings (no creature delivered has these kinds yet): in the first
    // region an elder met and one in shadow, then a champion met, a wanderer in shadow, a hidden boss beaten, the guardian.
    std::vector<Fiche> liste;
    const std::string premiere = vrai.front().region.id;
    int champion = -1, errant = -1, cache = -1, ainee = -1, aineeOmbre = -1;
    for (const Fiche& f : vrai) {
        if (f.region.id == premiere && f.def->isBoss && f.genre != Fiche::Genre::Gardien) continue;  // its own champion (2.201): the four below stand for it
        if (f.region.id != premiere || f.genre != Fiche::Genre::Gardien) {
            Fiche c = f;
            if (c.region.id == premiere) {
                const int k = static_cast<int>(liste.size());
                c.vue = k % 2 == 1;
                if (k == 1) c.ainee = true, ainee = k;
                if (k == 4) c.ainee = true, c.vue = false, aineeOmbre = k;
            }
            liste.push_back(c);
            continue;
        }
        for (Fiche::Genre ge : {Fiche::Genre::Champion, Fiche::Genre::Errant, Fiche::Genre::Cache, Fiche::Genre::Gardien}) {
            Fiche b = f;
            b.genre = ge;
            b.vue = ge != Fiche::Genre::Errant;
            b.vaincu = ge == Fiche::Genre::Cache;
            if (ge == Fiche::Genre::Champion) champion = static_cast<int>(liste.size());
            if (ge == Fiche::Genre::Errant) errant = static_cast<int>(liste.size());
            if (ge == Fiche::Genre::Cache) cache = static_cast<int>(liste.size());
            liste.push_back(b);
        }
    }
    CHECK(champion > 0);
    CHECK(errant == champion + 1);
    CHECK(cache == errant + 1);
    CHECK(ainee == 1);
    CHECK(aineeOmbre == 4);
    std::vector<int> debuts;  // where each region starts
    for (size_t i = 0; i < liste.size(); ++i)
        if (i == 0 || liste[i - 1].region.id != liste[i].region.id) debuts.push_back(static_cast<int>(i));
    CHECK(debuts.size() >= 3);
    if (debuts.size() < 3 || champion < 0) return;
    auto ecran = std::make_unique<Ecran>(*v.g);
    Ecran* e = ecran.get();
    e->onglets = {"\x1F" "onglet|Partie", "Carte", kOutremondeSacTab, "Pouvoirs", kOutremondeBestiaireTab, "Réglages"};
    e->vue.fiches = liste;
    v.app.pushScene(std::move(ecran));
    v.app.runFrames(5);
    const OutremondeBestiaireVue& b = e->vue;
    auto rangeeAuFocus = [&] {
        for (int r = 0; r < 80; ++r)
            if (v.ui().focused("pause/best" + std::to_string(r))) return r;
        return -1;
    };
    auto pastilles = [&](const char* quand) {
        // One chip a region, on its line above the grid and the card; none touches another; its words inside it.
        CHECK(b.pastilles.size() == debuts.size());
        CHECK(!b.regions.empty());
        CHECK(!contact(b.regions, b.grille));
        CHECK(!contact(b.regions, b.fiche));
        CHECK(b.regions.bottom() <= b.grille.y);
        for (size_t i = 0; i < b.pastilles.size(); ++i) {
            CHECK(dedans(b.pastilles[i], b.regions));
            for (size_t k = i + 1; k < b.pastilles.size(); ++k) CHECK(!contact(b.pastilles[i], b.pastilles[k]));
        }
        int mots = 0;
        for (const Dessin& d : v.image()) {
            if (d.text.empty() || d.box.empty() || !contact(encre(d.box), b.regions)) continue;
            bool dansUne = false;
            for (const Rect& p : b.pastilles) dansUne = dansUne || dedans(encre(d.box), p);
            if (!dansUne) std::printf("  bestiaire (%s) : « %s » sort de sa pastille de région\n", quand, d.text.c_str());
            CHECK(dansUne);
            ++mots;
        }
        return mots;
    };
    for (const char* langue : {"fr", "en"}) {
        v.langue(langue);
        e->vue = OutremondeBestiaireVue{};
        e->vue.fiches = liste;
        v.app.runFrames(3);
        const std::string quand = std::string("genres, ") + langue;
        CHECK(pastilles(quand.c_str()) > 0);  // four regions: something is written in them (their names, else their counts)
        // Every card, one after the other: nothing leaves its zone, nothing over anything.
        CHECK(parcourir(v, b, e->menu, e->onglets, quand.c_str()) == static_cast<int>(liste.size()));
        // The bosses by kind on one line, or one count for all: never both, never two lines of chips.
        const std::string lu = v.lu();
        const bool parGenre = lu.find(i18n::tr("champion") + " ") != std::string::npos, unSeul = lu.find(i18n::tr("\x1F" "plusieurs|boss") + " ") != std::string::npos;
        CHECK(parGenre != unSeul);
        std::vector<PauseMenu::Chip> uneLigne = {{7, Color::white(), "0/0", "créatures"}};
        CHECK(e->menu.chipLines(uneLigne) == 1);
    }
    v.langue("fr");
    e->vue = OutremondeBestiaireVue{};
    e->vue.fiches = liste;
    v.app.runFrames(3);
    // The other bosses: cases like the creatures', side by side in a row of their own; the guardian alone has the band.
    auto aller = [&](int i) {
        for (int r = 0; r < 80 && v.ui().navigable("pause/best" + std::to_string(r)); ++r) {
            for (int k = 0; k < 140 && !v.ui().focused("pause/best" + std::to_string(r)); ++k) v.press(SDL_SCANCODE_DOWN, SDLK_DOWN, 2);
            v.debutDeRangee(b);
            for (int c = 0; c < 12 && b.choisi != i; ++c) {
                const int avant = b.choisi;
                v.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT, 2);
                if (b.choisi == avant) break;
            }
            if (b.choisi == i) return true;
        }
        return false;
    };
    // On request only (COSMIC_BESTIAIRE_SHOTS=<folder>): what the three new things look like, with these cards of trial.
    auto capture = [&](const char* nom) {
        const char* ou = std::getenv("COSMIC_BESTIAIRE_SHOTS");
        if (!ou) return;
        v.app.requestScreenshot(std::string(ou) + "/" + nom + ".png");
        v.app.runFrames(2);
    };
    CHECK(aller(champion));
    capture("champion");
    const int rangChampion = rangeeAuFocus();
    CHECK(b.col == 0);  // the first boss starts a row
    CHECK(v.lu().find("Champion") != std::string::npos);
    CHECK(v.lu().find("Pas encore vaincu.") != std::string::npos);
    v.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT, 2);
    CHECK(b.choisi == errant);
    CHECK(rangeeAuFocus() == rangChampion);  // side by side
    {
        const std::string lu = v.lu();  // in shadow: its kind, nothing else
        CHECK(lu.find("Errant") != std::string::npos);
        CHECK(lu.find("Pas encore rencontré.") != std::string::npos);
        CHECK(lu.find("Points de vie") == std::string::npos);
    }
    v.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT, 2);
    CHECK(b.choisi == cache);
    CHECK(rangeeAuFocus() == rangChampion);
    CHECK(v.lu().find("Boss caché") != std::string::npos);
    CHECK(v.lu().find("Vaincu") != std::string::npos);
    v.press(SDL_SCANCODE_DOWN, SDLK_DOWN, 2);
    CHECK(rangeeAuFocus() == rangChampion + 1);  // the guardian: a row of its own, the band
    CHECK(b.fiches[static_cast<size_t>(b.choisi)].genre == Fiche::Genre::Gardien);
    Rect bande, casesBoss;
    CHECK(v.ui().navigableRect("pause/best" + std::to_string(rangChampion + 1), bande));
    CHECK(v.ui().navigableRect("pause/best" + std::to_string(rangChampion), casesBoss));
    // An elder form: its badge on its case (a shadow's too), « Forme aînée » on its card.
    CHECK(aller(ainee));
    capture("ainee");
    CHECK(v.lu().find("Forme aînée") != std::string::npos);
    CHECK(v.lu().find("Aînée ") != std::string::npos);
    CHECK(aller(aineeOmbre));
    {
        const std::string lu = v.lu();
        CHECK(lu.find("Forme aînée") != std::string::npos);
        CHECK(lu.find("Pas encore rencontrée.") != std::string::npos);
    }
    // From region to region. Page suiv.: the next region's first case, its title in view; the tab does not change.
    const int onglet = e->menu.tab();
    CHECK(aller(0));
    v.press(SDL_SCANCODE_PAGEDOWN, SDLK_PAGEDOWN);
    capture("saut");
    CHECK(b.choisi == debuts[1]);
    CHECK(b.col == 0);
    CHECK(e->menu.tab() == onglet);
    Rect r;
    CHECK(rangeeAuFocus() >= 0);
    CHECK(v.ui().navigableRect("pause/best" + std::to_string(rangeeAuFocus()), r));
    CHECK(dedans(r, b.grille, 1.0f));
    CHECK(std::abs(r.y - b.grille.y) < 2.0f);  // at the top of the grid
    v.press(SDL_SCANCODE_PAGEDOWN, SDLK_PAGEDOWN);
    CHECK(b.choisi == debuts[2]);
    v.press(SDL_SCANCODE_PAGEUP, SDLK_PAGEUP);
    CHECK(b.choisi == debuts[1]);
    v.press(SDL_SCANCODE_PAGEUP, SDLK_PAGEUP);
    v.press(SDL_SCANCODE_PAGEUP, SDLK_PAGEUP);  // before the first: nothing
    CHECK(b.choisi == debuts[0]);
    for (size_t i = 0; i < debuts.size() + 2; ++i) v.press(SDL_SCANCODE_PAGEDOWN, SDLK_PAGEDOWN);  // after the last: nothing
    CHECK(b.choisi == debuts.back());
    CHECK(e->menu.tab() == onglet);
    // The pad's triggers (the keys of « image précédente / suivante »): one region a press.
    auto gachette = [&](Action a) {
        v.app.input().simulateHeld(a, true);
        v.app.runFrames(3);
        v.app.input().simulateHeld(a, false);
        v.app.runFrames(3);
    };
    gachette(Action::ReplayFramePrev);
    CHECK(b.choisi == debuts[debuts.size() - 2]);
    gachette(Action::ReplayFrameNext);
    CHECK(b.choisi == debuts.back());
    // The mouse: a click on a region's chip.
    CHECK(b.pastilles.size() == debuts.size());
    if (b.pastilles.size() == debuts.size()) {
        v.clic(b.pastilles[0].center());
        CHECK(b.choisi == debuts[0]);
        v.clic(b.pastilles[2].center());
        CHECK(b.choisi == debuts[2]);
        CHECK(rangeeAuFocus() >= 0);
        // … then the keys go on from there.
        v.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
        CHECK(b.choisi == debuts[2] + 1);
    }
    // Said in the hints, when the others leave the room (a wide window): its words touch no other.
    v.taille(1920, 1080);
    v.app.runFrames(3);
    for (const char* langue : {"fr", "en"}) {
        v.langue(langue);
        v.app.runFrames(2);
        const std::vector<Dessin> image = v.image();
        const Dessin* dit = nullptr;
        for (const Dessin& d : image)
            if (d.text == i18n::tr("Régions")) dit = &d;
        CHECK(dit != nullptr);
        if (!dit) continue;
        for (const Dessin& d : image)
            if (&d != dit && !d.text.empty() && std::abs(d.box.center().y - dit->box.center().y) < dit->box.h) {
                // What is seen of it: a case of the grid cut by its scroll is not drawn under the hints (2.222: a row more).
                const Rect vu = d.clip.empty() ? encre(d.box) : encre(d.box).intersection(d.clip);
                if (contact(vu, encre(dit->box))) std::printf("  « %s » touche « %s » (%s)\n", d.text.c_str(), dit->text.c_str(), langue);
                CHECK(!contact(vu, encre(dit->box)));
            }
        CHECK(dit->box.right() <= v.ui().screenW());
    }
    // The measure asked for the day there are 285 sheets: what a walk through the whole bestiary leaves loaded (nothing
    // is given back yet; printed, not judged).
    std::printf("  bestiaire : %zu textures et %zu animations chargées après le parcours de %zu fiches\n", v.app.resources().textureCount(),
                v.app.resources().animationCount(), liste.size());
}
