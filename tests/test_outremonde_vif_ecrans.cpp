// L'Outremonde, « Le vif et deux armures », its screens in the real game loop (headless): the bar beside the block of the
// HUD, the plates around Nova, the panel « Armure » at the keyboard, the pad and the mouse, the line « Armure » of the tab
// « Sac », the sheets. Its rules: test_outremonde_vif.cpp.

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/core/Json.h"
#include "engine/core/Paths.h"
#include "engine/rendering/Renderer.h"
#include "engine/rendering/Text.h"
#include "game/GameServices.h"
#include "game/content/AssetCatalog.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/Hud.h"
#include "game/outremonde/Commande.h"
#include "game/outremonde/Formes.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "game/outremonde/Vif.h"
#include "game/outremonde/VifDessin.h"
#include "tests/TestFramework.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/OutremondeArmure.h"
#include "ui/screens/OutremondeHud.h"
#include "ui/screens/OutremondeVifHud.h"
#include "ui/screens/PauseMenu.h"
#include "ui/screens/PauseScene.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;
using outremonde::Armure;
using outremonde::Commande;
using outremonde::Forme;
using outremonde::formeBit;
using outremonde::Ordre;
using outremonde::seuil;
using outremonde::Vif;

namespace {
/// The window sizes every screen of the vif must hold: the smallest window, 4:3, a wide low one, the usual two.
constexpr std::pair<int, int> kTailles[] = {{960, 540}, {1024, 768}, {1280, 600}, {1280, 720}, {1920, 1080}};
constexpr const char* kArrets[] = {"a1", "a2", "verser", "reparer", "close"};
constexpr const char* kDejaEntieres = "Tes plaques sont déjà entières.";
constexpr const char* kEnMini = "En Mini, une seule plaque te suit ; brisée, elle ne revient qu'à la réparation.";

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

    Visite() {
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
        langue("fr");
        g.reset();
        app.shutdown();
        oublier();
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
    Rect ecran() { return {0.0f, 0.0f, g->ui.screenW(), g->ui.screenH()}; }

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
    void bas() { press(SDL_SCANCODE_DOWN, SDLK_DOWN); }
    void entree() { press(SDL_SCANCODE_RETURN, SDLK_RETURN); }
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
    void clic(Vec2 at) {
        SDL_Event e{};
        e.type = SDL_EVENT_MOUSE_MOTION;
        e.motion.x = at.x;
        e.motion.y = at.y;
        e.motion.xrel = 1.0f;
        SDL_PushEvent(&e);
        app.runFrames(2);
        for (const Uint32 type : {SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP}) {
            e = SDL_Event{};
            e.type = type;
            e.button.button = SDL_BUTTON_LEFT;
            e.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
            e.button.x = at.x;
            e.button.y = at.y;
            SDL_PushEvent(&e);
            app.runFrames(2);
        }
    }
    /// ↓ until that stop has the focus.
    bool descendre(const std::string& id) {
        for (int i = 0; i < 20 && !g->ui.focused(id); ++i) bas();
        return g->ui.focused(id);
    }
    /// The texts of one frame.
    std::vector<Dessin> image() {
        dessins.clear();
        app.runFrames(1);
        return dessins;
    }
    /// The words of one frame, one after the other: a sentence cut into lines reads whole.
    std::string lu() {
        std::string all;
        for (const Dessin& d : image()) all += d.text + " ";
        return all;
    }
    /// Beside the balise of the Seuil, lit; or where the visit starts, too far from it.
    void aLaBalise(bool pres) {
        for (const LevelObject& o : w().level().objects)
            if (o.type == (pres ? "checkpoint" : "player_start") && (!pres || o.id == "balise_1168_616")) w().player().teleportTo({o.rect.center().x, o.rect.bottom()});
        app.runFrames(5);
        CHECK(p().presBalise(w()) == pres);
    }
    /// The tab « Sac » of the pause.
    void ouvrirSac() {
        app.pushScene(std::make_unique<PauseScene>(*g, *game));
        app.runFrames(5);
        for (int i = 0; i < 4 && PauseMenu::drawnLast()->tab() != 2; ++i) press(SDL_SCANCODE_E, SDLK_E);
        CHECK(PauseMenu::drawnLast() && PauseMenu::drawnLast()->tab() == 2);
    }
};

Vif avec(int plaques, int vifs, Armure portee = Armure::Ramure) {
    Vif f;
    f.points = seuil(vifs);
    f.dits = 7;
    if (plaques > 0) {
        f.armures = static_cast<uint16_t>(1u << static_cast<int>(Armure::Ramure) | 1u << static_cast<int>(Armure::Rancune));
        f.portee = portee;
        f.verses = plaques >= 3 ? 55 : plaques == 2 ? 15 : 0;
        f.entieres = plaques;
    }
    return f;
}

/// The four blocks the bar keeps off, where the HUD draws them.
std::vector<Rect> voisins(Visite& v) {
    std::vector<Rect> out;
    const GameplaySettings& s = v.g->settings.gameplay;
    const Hud& hud = v.game->hud();
    for (const HudElement e : {HudElement::Vitals, HudElement::Powers, HudElement::Timer, HudElement::Boss})
        if (hudVisible(s, e)) out.push_back(hud.area(v.ui(), v.w(), e, hud.place(v.ui(), v.w(), s, e)));
    return out;
}

/// `f` in the game, and a gain fresh enough to be shown (« +620 »).
void avecGain(Visite& v, const Vif& f) {
    v.p().vif = f;
    if (v.w().time() - v.p().vue().gainA > 1.5f) {
        v.w().spawnEnemy(std::string("souchard"), v.w().player().feet() + Vec2{60.0f, 0.0f}, false, "essai")->kill(v.w());
        CHECK(v.p().vif.points > f.points);
    }
    v.p().vif = f;
}
}  // namespace

// 27 -----------------------------------------------------------------------------------------------
TEST_CASE("vif écrans 27: the bar — off its block, off the other blocks and on the screen, wherever the player put them") {
    Visite v;
    CHECK(v.game && v.game->world() && v.game->outremondePartie());
    v.p().etat.bourse = outremonde::kBourseMax;
    v.p().etat.barre[0] = "fiole";
    Vif plein = avec(3, 888);
    plein.points += 300;
    int reduites = 0, entieres = 0;
    for (const auto& t : kTailles) {
        const int largeur = t.first, hauteur = t.second;
        v.taille(largeur, hauteur);
        UIContext& ui = v.ui();
        const float W = ui.screenW(), H = ui.screenH();
        for (const float k : {0.5f, 1.0f, 1.4f, 2.0f}) {
            const std::vector<Rect> evite = voisins(v);
            CHECK(evite.size() >= 3);
            const Hud& hud = v.game->hud();
            const auto zoneDe = [&](HudElement e) { return hud.area(ui, v.w(), e, hud.place(ui, v.w(), v.g->settings.gameplay, e)); };
            const float haut = ui.s(8) * k, sous = ui.s(44) * k;  // from the anchor: up to the block's top, down to just under it
            std::vector<Vec2> places{{W * 0.5f, ui.s(34)}, {W * 0.5f, haut}, {W * 0.5f, H - sous}, {0.0f, H * 0.45f}, {W, H * 0.45f}};
            for (const HudElement e : {HudElement::Powers, HudElement::Timer, HudElement::Boss}) {
                const Rect r = zoneDe(e);
                if (!r.empty()) places.push_back({r.center().x, std::max(haut, r.y - sous)});
            }
            for (size_t i = 0; i < places.size(); ++i) {
                const Vec2 o = places[i];
                HudPlace& place = v.g->settings.gameplay.hud[HudElement::Collectibles];
                place.custom = i > 0;  // the first: the game's own place
                place.x = o.x / W;
                place.y = o.y / H;
                place.scale = k;
                const auto ici = [&](const char* what) { std::printf("  %s : %d x %d, échelle %.1f, place %d\n", what, largeur, hauteur, k, static_cast<int>(i)); };

                // Without a point: no bar at all.
                v.w().messages().clear();
                v.p().vif = plein;
                v.p().vif.points = 0;
                const Rect bloc = outremonde::hudZone(ui, v.w(), o, k, evite);
                CHECK(!bloc.empty());
                CHECK(outremonde::vifPlace(ui, v.w(), bloc, k, evite).zone.empty());
                const std::vector<Dessin> sans = v.image();

                avecGain(v, plein);
                const outremonde::VifPlace barre = outremonde::vifPlace(ui, v.w(), bloc, k, evite);
                const Rect tout = outremonde::hudZone(ui, v.w(), o, k, evite);
                CHECK(dedans(bloc, tout));
                if (barre.zone.empty()) {
                    CHECK_NEAR(tout.w, bloc.w, 0.5f);
                    CHECK_NEAR(tout.h, bloc.h, 0.5f);
                    if (i == 0 && k <= 1.0f) ici("pas de barre à la place habituelle");
                    CHECK(i > 0 || k > 1.0f);
                    continue;
                }
                ++(barre.reduite ? reduites : entieres);
                if (i == 0 && k == 1.0f) {
                    CHECK(!barre.reduite);
                    CHECK(barre.zone.y >= bloc.bottom());
                }
                if (!dedans(barre.zone, v.ecran())) ici("barre hors de l'écran");
                CHECK(dedans(barre.zone, v.ecran()));
                if (contact(barre.zone, bloc)) ici("barre sur son bloc");
                CHECK(!contact(barre.zone, bloc));
                for (const Rect& r : evite) {
                    if (contact(barre.zone, r)) ici("barre sur un autre bloc");
                    CHECK(!contact(barre.zone, r));
                }
                CHECK(dedans(barre.zone, tout));

                // What the game draws: the bar's texts are those the frame without it had not.
                v.w().messages().clear();
                const std::vector<Dessin> avecBarre = v.image();
                std::vector<const Dessin*> siens;
                for (const Dessin& d : avecBarre)
                    if (contact(encre(d.box), barre.zone) &&
                        std::none_of(sans.begin(), sans.end(), [&](const Dessin& s) { return s.text == d.text && std::abs(s.box.x - d.box.x) < 1.0f && std::abs(s.box.y - d.box.y) < 1.0f; }))
                        siens.push_back(&d);
                const bool reserve = std::any_of(siens.begin(), siens.end(), [](const Dessin* d) { return d->text == "888"; });
                if (!reserve) ici("réserve absente");
                CHECK(reserve);
                for (const Dessin* d : siens) {
                    if (!dedans(encre(d->box), barre.zone, 1.0f)) std::printf("  « %s » sort de la barre (fr, %d x %d)\n", d->text.c_str(), largeur, hauteur);
                    CHECK(dedans(encre(d->box), barre.zone, 1.0f));
                    for (const Dessin& other : avecBarre) {
                        if (&other == d || !contact(encre(d->box), encre(other.box))) continue;
                        std::printf("  se chevauchent (fr, %d x %d) : « %s » et « %s »\n", largeur, hauteur, d->text.c_str(), other.text.c_str());
                        CHECK(false);
                    }
                }
            }
        }
    }
    v.g->settings.gameplay.hud[HudElement::Collectibles] = HudPlace{};
    CHECK(entieres > 0);
    CHECK(reduites > 0);
}

// 28 -----------------------------------------------------------------------------------------------
TEST_CASE("vif écrans 28: a hidden room's sentence and a region's name never touch the bar, the largest scale included") {
    Visite v;
    CHECK(v.game && v.game->world() && v.game->outremondePartie());
    for (const auto& t : kTailles) {
        const int largeur = t.first, hauteur = t.second;
        v.taille(largeur, hauteur);
        for (const float k : {0.5f, 1.0f, 1.4f, 2.0f}) {
            // The game's own place, then on each side of the centre, just above the sentence: a bar beside a short one
            // would be under the longest one of its style.
            for (const float px : {0.0f, 0.25f, 0.75f}) {
                HudPlace& place = v.g->settings.gameplay.hud[HudElement::Collectibles];
                place = HudPlace{};
                place.custom = px > 0.0f;
                place.x = px;
                place.y = 0.2f - v.ui().s(42) * k / v.ui().screenH();
                place.scale = k;
                v.w().messages().clear();
                WorldMessage m;
                m.duration = 30.0f;
                m.style = WorldMessage::Style::Secret;
                m.text = "Une salle cachée dans les racines !";
                v.w().message(m);
                m.style = WorldMessage::Style::Title;
                m.text = "Les Racines";
                m.subtitle = "Salles visitées : 12 / 65";
                v.w().message(m);
                avecGain(v, avec(3, 888));
                v.app.runFrames(12);  // both fully shown
                const std::vector<Dessin> texts = v.image();
                const std::vector<Rect> evite = voisins(v);
                const Hud::Place at = v.game->hud().place(v.ui(), v.w(), v.g->settings.gameplay, HudElement::Collectibles);
                const Vif garde = v.p().vif;
                v.p().vif.points = 0;
                const Rect bloc = outremonde::hudZone(v.ui(), v.w(), at.o, at.k, evite);
                v.p().vif = garde;
                const Rect barre = outremonde::vifPlace(v.ui(), v.w(), bloc, at.k, evite).zone;
                if (k == 1.0f && px == 0.0f) CHECK(!barre.empty());
                for (const char* text : {"Une salle cachée dans les racines !", "Les Racines"}) {
                    const auto it = std::find_if(texts.begin(), texts.end(), [&](const Dessin& d) { return d.text == text; });
                    CHECK(it != texts.end());
                    if (contact(barre, encre(it->box)))
                        std::printf("  « %s » sur la barre (fr, %d x %d, échelle %.1f, place %.2f)\n", text, largeur, hauteur, k, px);
                    CHECK(!contact(barre, encre(it->box)));
                }
            }
        }
    }
    v.g->settings.gameplay.hud[HudElement::Collectibles] = HudPlace{};
}

// 29 -----------------------------------------------------------------------------------------------
TEST_CASE("vif écrans 29: the panel « Armure » — measured at five sizes, in both languages, each refusal shown whole") {
    Visite v;
    CHECK(v.game && v.game->world() && v.game->outremondePartie());
    v.aLaBalise(true);  // lit from now on
    struct Cas {
        const char* nom;
        bool pres;
        Vif vif;
        bool mini = false;
    };
    std::vector<Cas> cas{{"sans armure", true, avec(0, 3)}, {"trois plaques", true, avec(3, 60)}, {"réserve pleine", true, avec(3, 999, Armure::Rancune)},
                         {"rien en réserve", true, avec(2, 0)}, {"loin", false, avec(2, 200)}, {"Mini", true, avec(3, 60), true}};
    cas[2].vif.entieres = 1;
    cas[2].vif.miniBrisee = true;
    cas[3].vif.entieres = 0;
    cas[5].vif.entieres = 2;
    cas[5].vif.miniBrisee = true;
    std::set<std::string> refus;
    for (const auto& t : kTailles) {
        const int largeur = t.first, hauteur = t.second;
        v.taille(largeur, hauteur);
        for (const char* langue : {"fr", "en"}) {
            v.langue(langue);
            for (const Cas& c : cas) {
                v.w().player().setFormes(v.w(), c.mini ? formeBit(Forme::Mini) : 0, c.mini ? Forme::Mini : Forme::Nova);
                v.aLaBalise(c.pres);
                CHECK((v.w().player().forme() == Forme::Mini) == c.mini);
                v.p().vif = c.vif;
                v.w().messages().clear();
                v.app.runFrames(1);
                const std::vector<Dessin> dessous = v.image();  // the HUD of the game, drawn under the panel too
                v.app.pushScene(makeOutremondeArmure(*v.g, *v.game));
                v.app.runFrames(12);
                UIContext& ui = v.ui();
                std::vector<Rect> arrets;
                for (const char* id : kArrets) {
                    Rect r;
                    CHECK(ui.navigableRect(std::string("omarm/") + id, r));
                    if (!dedans(r, v.ecran())) std::printf("  %s hors de l'écran (%s, %d x %d, %s)\n", id, langue, largeur, hauteur, c.nom);
                    CHECK(dedans(r, v.ecran()));
                    for (const Rect& other : arrets) CHECK(!contact(r, other));
                    arrets.push_back(r);
                }
                const auto possede = [&](Armure a) { return v.p().vif.possede(a); };
                const Commande ordres[] = {Commande::vif(possede(Armure::Ramure) ? Ordre::VifPorter : Ordre::VifForger, 1),
                                           Commande::vif(possede(Armure::Rancune) ? Ordre::VifPorter : Ordre::VifForger, 2), Commande::vif(Ordre::VifVerser),
                                           Commande::vif(Ordre::VifReparer)};
                for (size_t a = 0; a < std::size(kArrets); ++a) {
                    ui.setFocus(std::string("omarm/") + kArrets[a]);
                    v.app.runFrames(2);
                    CHECK(ui.focused(std::string("omarm/") + kArrets[a]));
                    std::vector<Dessin> textes;
                    std::string lu;
                    for (const Dessin& d : v.image()) {
                        if (std::any_of(dessous.begin(), dessous.end(), [&](const Dessin& s) { return s.text == d.text && std::abs(s.box.x - d.box.x) < 1.0f && std::abs(s.box.y - d.box.y) < 1.0f; }))
                            continue;
                        if (d.box.w <= 0.0f) continue;
                        textes.push_back(d);
                        lu += d.text + " ";
                    }
                    CHECK(textes.size() >= 8);
                    CHECK((lu.find(i18n::tr(kEnMini)) != std::string::npos) == c.mini);  // one plate, whatever the count says
                    for (size_t i = 0; i < textes.size(); ++i) {
                        const Rect box = encre(textes[i].box);
                        if (!dedans(box, v.ecran())) std::printf("  hors de l'écran (%s, %d x %d, %s) : « %s »\n", langue, largeur, hauteur, c.nom, textes[i].text.c_str());
                        CHECK(dedans(box, v.ecran()));
                        for (const Rect& r : arrets) {
                            if (!r.contains(box.center())) continue;
                            if (!dedans(box, r, 1.0f)) std::printf("  sort de son bouton (%s, %d x %d, %s) : « %s »\n", langue, largeur, hauteur, c.nom, textes[i].text.c_str());
                            CHECK(dedans(box, r, 1.0f));
                        }
                        for (size_t j = i + 1; j < textes.size(); ++j) {
                            const bool over = contact(box, encre(textes[j].box));
                            if (over)
                                std::printf("  se chevauchent (%s, %d x %d, %s) : « %s » et « %s »\n", langue, largeur, hauteur, c.nom, textes[i].text.c_str(),
                                            textes[j].text.c_str());
                            CHECK(!over);
                        }
                    }
                    if (a < std::size(ordres) && std::string(langue) == "fr") {
                        const std::string phrase = v.p().refusVif(v.w(), ordres[a]);
                        if (phrase.empty()) continue;
                        refus.insert(phrase);
                        if (lu.find(phrase) == std::string::npos) std::printf("  refus non affiché (fr, %d x %d, %s) : « %s »\n", largeur, hauteur, c.nom, phrase.c_str());
                        CHECK(lu.find(phrase) != std::string::npos);
                    }
                }
                v.app.popScene();
                v.app.runFrames(2);
            }
        }
    }
    // Too far, worn already, an armour first, three plates, whole already, vifs missing (« already yours » and « not yours
    // yet » cannot be reached here: the same row forges, then wears).
    CHECK(refus.size() >= 6);
}

// 30 -----------------------------------------------------------------------------------------------
TEST_CASE("vif écrans 30: the panel at the keyboard, the pad and the mouse — every stop reached, every order given, the refusal of a button gone out") {
    Visite v;
    CHECK(v.game && v.game->world() && v.game->outremondePartie());
    v.aLaBalise(true);
    v.p().vif = avec(0, 60);
    Vif& f = v.p().vif;
    UIContext& ui = v.ui();
    const auto ouvert = [&] {
        Rect r;
        return ui.navigableRect("omarm/close", r);
    };
    const auto parcours = [&](const auto& suivant) {
        std::set<std::string> vus;
        for (int i = 0; i < 12; ++i) {
            for (const char* id : kArrets)
                if (ui.focused(std::string("omarm/") + id)) vus.insert(id);
            suivant();
        }
        return vus.size();
    };
    const auto a = [&](const char* id) { return v.descendre(std::string("omarm/") + id); };

    v.ouvrirSac();
    CHECK(v.descendre("pause/sacarmure"));
    v.entree();
    v.app.runFrames(12);
    CHECK(ouvert());
    CHECK(ui.focused("omarm/a1"));
    CHECK(parcours([&] { v.bas(); }) == std::size(kArrets));
    CHECK(a("a1"));
    v.entree();
    CHECK(f.possede(Armure::Ramure) && f.portee == Armure::Ramure);
    CHECK(f.depenses == 4);
    CHECK(a("a2"));
    v.entree();
    CHECK(f.possede(Armure::Rancune) && f.portee == Armure::Rancune);
    CHECK(f.depenses == 12);
    CHECK(a("a1"));
    v.entree();
    CHECK(f.portee == Armure::Ramure);
    CHECK(f.depenses == 12);
    CHECK(a("verser"));
    v.entree();
    CHECK(f.verses == 1);
    CHECK(v.lu().find("Un vif versé : 1 / 15.") != std::string::npos);
    // On a button gone out: the notice gives way to the reason.
    CHECK(a("reparer"));
    CHECK(v.lu().find(kDejaEntieres) != std::string::npos);
    v.entree();
    CHECK(f.depenses == 13);
    // Repaired, and staying there: the button is out now, and says why once the notice has been read (3 s).
    f.entieres = 0;
    v.app.runFrames(2);
    v.entree();
    CHECK(f.entieres == 1);
    CHECK(f.depenses == 14);
    CHECK(v.lu().find("Tes plaques sont réparées.") != std::string::npos);
    v.app.runFrames(100);
    CHECK(ui.focused("omarm/reparer"));
    CHECK(v.lu().find(kDejaEntieres) != std::string::npos);
    v.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
    v.app.runFrames(5);
    CHECK(!ouvert());
    CHECK(ui.focused("pause/sacarmure"));

    // The pad.
    v.bouton(SDL_GAMEPAD_BUTTON_SOUTH);
    v.app.runFrames(12);
    CHECK(ouvert());
    CHECK(parcours([&] { v.bouton(SDL_GAMEPAD_BUTTON_DPAD_DOWN); }) == std::size(kArrets));
    for (int i = 0; i < 12 && !ui.focused("omarm/a2"); ++i) v.bouton(SDL_GAMEPAD_BUTTON_DPAD_DOWN);
    v.bouton(SDL_GAMEPAD_BUTTON_SOUTH);
    CHECK(f.portee == Armure::Rancune);
    v.bouton(SDL_GAMEPAD_BUTTON_EAST);
    v.app.runFrames(5);
    CHECK(!ouvert());
    CHECK(ui.focused("pause/sacarmure"));

    // The mouse: a click on each stop.
    f = avec(0, 60);
    v.entree();
    v.app.runFrames(12);
    CHECK(ouvert());
    const auto cliquer = [&](const char* id) {
        Rect r;
        CHECK(ui.navigableRect(std::string("omarm/") + id, r));
        v.clic(r.center());
    };
    cliquer("a1");
    CHECK(f.portee == Armure::Ramure);
    cliquer("a2");
    CHECK(f.portee == Armure::Rancune);
    cliquer("verser");
    CHECK(f.verses == 1);
    f.entieres = 0;
    v.app.runFrames(2);
    cliquer("reparer");
    CHECK(f.entieres == 1);
    cliquer("close");
    v.app.runFrames(5);
    CHECK(!ouvert());
}

// 31 -----------------------------------------------------------------------------------------------
TEST_CASE("vif écrans 31: the line « Armure » of the tab « Sac » — a bag of 24 and of 48 slots, nothing over anything") {
    Visite v;
    CHECK(v.game && v.game->world() && v.game->outremondePartie());
    for (const int cases : {24, 48}) {
        v.p().etat.capacite = cases;
        v.p().demarrer(v.w(), 0);  // the bag opens to its capacity
        CHECK(v.p().etat.sac.taille() == cases);
        for (const auto& t : kTailles) {
            const int largeur = t.first, hauteur = t.second;
            v.taille(largeur, hauteur);
            for (const char* langue : {"fr", "en"}) {
                v.langue(langue);
                for (const int plaques : {0, 3}) {
                    v.p().vif = avec(plaques, 888);
                    v.ouvrirSac();
                    v.app.runFrames(20);
                    CHECK(v.descendre("pause/sacarmure"));
                    const std::vector<Dessin> tous = v.image();
                    const PauseMenu* m = PauseMenu::drawnLast();
                    CHECK(m != nullptr);
                    UIContext& ui = v.ui();
                    Rect ligne, r;
                    CHECK(ui.navigableRect("pause/sacarmure", ligne));
                    CHECK(dedans(ligne, m->layout().panel));
                    const bool grille = ui.navigableRect("pause/sac0", r);  // the grid still holds
                    if (!grille) std::printf("  plus de grille (%s, %d x %d, %d cases)\n", langue, largeur, hauteur, cases);
                    CHECK(grille);
                    for (const std::string& id : m->stopIds()) {
                        if (id == "sacarmure" || !ui.navigableRect("pause/" + id, r)) continue;
                        if (contact(ligne, r)) std::printf("  « Armure » sur %s (%s, %d x %d, %d cases)\n", id.c_str(), langue, largeur, hauteur, cases);
                        CHECK(!contact(ligne, r));
                    }
                    const auto [from, to] = m->textRange();
                    std::vector<std::pair<std::string, Rect>> textes;
                    for (const Dessin& d : tous) {
                        if (d.index <= from || d.index > to) continue;
                        Rect box = encre(d.box);
                        if (!d.clip.empty()) {
                            if (!d.clip.intersects(box)) continue;
                            box = d.clip.intersection(box);
                        }
                        textes.emplace_back(d.text, box);
                    }
                    CHECK(std::any_of(textes.begin(), textes.end(), [&](const auto& x) { return ligne.contains(x.second.center()); }));
                    for (size_t i = 0; i < textes.size(); ++i) {
                        const Rect& box = textes[i].second;
                        if (!dedans(box, v.ecran())) std::printf("  hors de l'écran (%s, %d x %d, %d cases) : « %s »\n", langue, largeur, hauteur, cases, textes[i].first.c_str());
                        CHECK(dedans(box, v.ecran()));
                        for (size_t j = i + 1; j < textes.size(); ++j) {
                            const bool over = contact(box, textes[j].second);
                            if (over)
                                std::printf("  se chevauchent (%s, %d x %d, %d cases) : « %s » et « %s »\n", langue, largeur, hauteur, cases, textes[i].first.c_str(),
                                            textes[j].first.c_str());
                            CHECK(!over);
                        }
                    }
                    v.app.popScene();
                    v.app.runFrames(2);
                }
            }
        }
    }
    // Only the armour of a later version: its plates are told, as in the panel, never a first armour for 4 vifs.
    v.langue("fr");
    v.p().vif = avec(0, 6);
    v.p().vif.inconnues = {"lointaine"};
    v.p().vif.verses = 15;
    v.p().vif.entieres = 1;
    v.ouvrirSac();
    v.app.runFrames(20);
    CHECK(v.descendre("pause/sacarmure"));
    const std::string lu = v.lu();
    CHECK(lu.find("Plaques : 1 / 2") != std::string::npos);
    CHECK(lu.find("Forge ta première armure") == std::string::npos);
    v.app.popScene();
    v.app.runFrames(2);
}

// 32 -----------------------------------------------------------------------------------------------
TEST_CASE("vif écrans 32: the sheets — the 36 frames of each armour, inside its image; the icons in theirs") {
    CHECK(outremonde::armureInfo(Armure::Ramure).icone == 3);
    CHECK(outremonde::armureInfo(Armure::Rancune).icone == 4);
    const auto vif = readPngSize(Paths::assetsDir() / "ui" / "outremonde_vif.png");
    CHECK(vif.has_value());
    CHECK((*vif == std::pair<int, int>{256, 32 * (3 + static_cast<int>(Armure::Count) - 1)}));  // three rows, then one an armour, of eight cells of 32
    const std::pair<const char*, int> familles[] = {{"flotte_g", 8}, {"brise_g", 6}, {"flotte_p", 8}, {"brise_p", 6}, {"effet", 8}};
    for (const auto& [nom, effet] : {std::pair<const char*, int>{"ramure", 96}, std::pair<const char*, int>{"rancune", 32}}) {
        const std::string base = std::string("outremonde_armure_") + nom;
        const auto taille = readPngSize(Paths::assetsDir() / "sprites" / "objects" / (base + ".png"));
        CHECK(taille.has_value());
        std::ifstream in(Paths::assetsDir() / "sprites" / "objects" / (base + ".json"), std::ios::binary);
        CHECK(in.good());
        const Json j = Json::parse(in, nullptr, false);
        CHECK(j.is_object() && j.contains("frames"));
        const Json& frames = j["frames"];
        CHECK(frames.size() == 36);
        const int cotes[] = {16, 24, 8, 12, effet};
        for (size_t k = 0; k < std::size(familles); ++k)
            for (int i = 0; i < familles[k].second; ++i) {
                const std::string id = familles[k].first + std::to_string(i);
                if (!frames.contains(id)) std::printf("  %s : cadre %s absent\n", nom, id.c_str());
                CHECK(frames.contains(id));
                const Json& r = frames[id];
                CHECK(r.is_array() && r.size() == 4);
                const int x = r[0].get<int>(), y = r[1].get<int>(), w = r[2].get<int>(), h = r[3].get<int>();
                CHECK(w == cotes[k] && h == cotes[k]);
                CHECK(x >= 0 && y >= 0 && x + w <= taille->first && y + h <= taille->second);
            }
    }
    // 2.244: the armours of the regions, the same frames (their effects at their own size), the icon a row each.
    for (int a = static_cast<int>(Armure::Eclaircie); a < static_cast<int>(Armure::Count); ++a) {
        const outremonde::ArmureInfo& info = outremonde::armureInfo(static_cast<Armure>(a));
        CHECK(info.icone == a + 2);
        const auto taille = readPngSize(Paths::assetsDir() / info.planche);
        CHECK(taille.has_value());
        std::ifstream in(Paths::assetsDir() / info.cadres, std::ios::binary);
        const Json j = Json::parse(in, nullptr, false);
        CHECK(j.is_object() && j.contains("frames") && j["frames"].size() == 36);
        if (!taille || !j.is_object() || !j.contains("frames")) continue;
        const int cotes[] = {16, 24, 8, 12, 0};
        for (size_t k = 0; k < std::size(familles); ++k)
            for (int i = 0; i < familles[k].second; ++i) {
                const std::string id = familles[k].first + std::to_string(i);
                CHECK(j["frames"].contains(id));
                if (!j["frames"].contains(id)) continue;
                const Json& r = j["frames"][id];
                const int x = r[0].get<int>(), y = r[1].get<int>(), w = r[2].get<int>(), h = r[3].get<int>();
                if (cotes[k] > 0) CHECK((w == cotes[k] && h == cotes[k]));
                CHECK(x >= 0 && y >= 0 && x + w <= taille->first && y + h <= taille->second);
            }
    }
}

// 33 -----------------------------------------------------------------------------------------------
TEST_CASE("vif écrans 33: the plates around Nova — as many as the blows they take, one small for Mini, none where she is not seen") {
    Visite v;
    CHECK(v.game && v.game->world() && v.game->outremondePartie());
    GameWorld& w = v.w();
    Player& nova = w.player();
    v.app.runFrames(60);  // she has appeared
    const auto plaques = [&](float time = 0.0f) { return outremonde::plaquesAutour(w, 1.0f, time); };
    const auto pretes = [&](int n, int entieres) {
        v.p().vif = avec(n, 60);
        v.p().vif.entieres = entieres;
    };
    pretes(1, 1);
    CHECK(plaques().size() == 1);
    CHECK(!plaques()[0].petite);
    pretes(3, 3);
    CHECK(plaques().size() == 3);
    pretes(3, 2);
    CHECK(plaques().size() == 2);
    pretes(3, 0);
    CHECK(plaques().empty());
    pretes(0, 0);
    CHECK(plaques().empty());

    // One turn: each passes before her and behind her, close to her.
    pretes(3, 3);
    std::set<size_t> devant, derriere;
    for (int i = 0; i < 64; ++i) {
        const auto vues = plaques(static_cast<float>(i) / 64.0f * 6.2832f / 1.6f);
        CHECK(vues.size() == 3);
        for (size_t k = 0; k < vues.size(); ++k) {
            (vues[k].devant ? devant : derriere).insert(k);
            CHECK(std::abs(vues[k].centre.x - nova.center().x) <= 22.5f);
            CHECK(std::abs(vues[k].centre.y - nova.center().y) <= 12.0f);
        }
    }
    CHECK(devant.size() == 3);
    CHECK(derriere.size() == 3);

    // Drawn for real: three plates, three drawings more (one frame with, two without, one with: the slow drift of the
    // particles cancels out).
    v.app.runFrames(30);
    int avecPlaques = 0, sansPlaques = 0;
    for (int i = 0; i < 40; ++i) {
        const bool avecElles = i % 4 == 0 || i % 4 == 3;
        pretes(3, avecElles ? 3 : 0);
        v.app.runFrames(1);
        (avecElles ? avecPlaques : sansPlaques) += v.app.renderer().drawCallsLastFrame();
    }
    if (avecPlaques < sansPlaques + 30) std::printf("  dessins : %d avec, %d sans\n", avecPlaques, sansPlaques);
    CHECK(avecPlaques >= sansPlaques + 30);  // 60 expected

    // In a pipe, while she changes form, once fallen: none.
    pretes(3, 3);
    nova.holdInPipe(nova.feet(), nova.feet().y, true);
    CHECK(nova.inPipe());
    CHECK(plaques().empty());
    v.app.runFrames(30);
    CHECK(!nova.inPipe());
    CHECK(plaques().size() == 3);
    nova.setFormes(w, formeBit(Forme::Mini), Forme::Nova);
    CHECK(nova.takeForme(w, Forme::Mini));
    CHECK(nova.formes().morph > 0.0f);
    CHECK(plaques().empty());
    v.app.runFrames(60);
    CHECK(nova.formes().morph <= 0.0f);
    pretes(3, 3);
    CHECK(plaques().size() == 1);
    CHECK(plaques()[0].petite);
    v.p().vif.entieres = 2;
    v.p().vif.miniBrisee = true;
    CHECK(plaques().empty());
    pretes(3, 3);
    nova.kill(w);
    CHECK(plaques().empty());
}

// 34 -----------------------------------------------------------------------------------------------
TEST_CASE("vif écrans 34: the bar as Mini — the plates she cannot use now are pale") {
    Visite v;
    CHECK(v.game && v.game->world() && v.game->outremondePartie());
    Player& nova = v.w().player();
    const auto dessin = [&](Forme forme, int plaques, bool brisee = false) {
        nova.setFormes(v.w(), formeBit(Forme::Mini), forme);
        CHECK(nova.forme() == forme);
        v.p().vif = avec(plaques, 60);
        v.p().vif.miniBrisee = brisee;
        Renderer& r = v.app.renderer();
        const outremonde::VifPlace p{{8.0f, 8.0f, 600.0f, 36.0f}, 1.0f, false};
        const TexturePtr cible = r.createTarget(640, 64, false);
        r.setTarget(cible);
        SDL_SetRenderDrawColor(r.sdl(), 0, 0, 0, 255);
        SDL_RenderClear(r.sdl());
        outremonde::vifDessiner(v.ui(), v.w(), p, 0.0f);
        SDL_Surface* s = SDL_RenderReadPixels(r.sdl(), nullptr);
        r.setTarget(nullptr);
        CHECK(s != nullptr);
        std::vector<uint8_t> out;
        for (int y = 0; y < s->h; ++y) {
            const auto* ligne = static_cast<const uint8_t*>(s->pixels) + static_cast<size_t>(y) * static_cast<size_t>(s->pitch);
            out.insert(out.end(), ligne, ligne + static_cast<size_t>(s->w) * SDL_BYTESPERPIXEL(s->format));
        }
        SDL_DestroySurface(s);
        return out;
    };
    const std::vector<uint8_t> trois = dessin(Forme::Nova, 3), une = dessin(Forme::Nova, 1);
    CHECK(trois == dessin(Forme::Nova, 3));
    CHECK(trois != une);
    const std::vector<uint8_t> mini = dessin(Forme::Mini, 3);
    CHECK(mini != trois);
    CHECK(mini != dessin(Forme::Mini, 3, true));  // the one she had broke: none is lit
    CHECK(dessin(Forme::Mini, 1) == une);         // her one plate protects her: lit
}

// 35 -----------------------------------------------------------------------------------------------
TEST_CASE("vif écrans 35: a notice said once for all waits until it is seen — a title, the focus mode — then shows once") {
    Visite v;
    CHECK(v.game && v.game->world() && v.game->outremondePartie());
    v.app.runFrames(60);
    GameWorld& w = v.w();
    const auto montre = [&](const std::string& t) {
        const auto& all = w.messages();
        return std::count_if(all.begin(), all.end(), [&](const WorldMessage& m) { return m.style == WorldMessage::Style::Hint && m.text == t; });
    };
    Vif f;
    f.points = seuil(4) - 1;
    f.dits = 3;  // the first armour alone is still to be told
    v.p().vif = f;
    w.messages().clear();
    WorldMessage titre;
    titre.style = WorldMessage::Style::Title;
    titre.text = "Les Racines";
    titre.duration = 30.0f;
    w.message(titre);
    w.spawnEnemy(std::string("souchard"), w.player().feet() + Vec2{60.0f, 0.0f}, false, "essai")->kill(w);
    CHECK(v.p().avisGardes().size() == 1);
    const std::string avis = v.p().avisGardes().front();
    v.app.runFrames(10);
    CHECK(v.p().avisGardes().size() == 1);
    CHECK(montre(avis) == 0);
    v.g->settings.gameplay.focusMode = true;
    w.messages().clear();
    v.app.runFrames(10);
    CHECK(v.p().avisGardes().size() == 1);
    CHECK(montre(avis) == 0);
    v.g->settings.gameplay.focusMode = false;
    v.app.runFrames(15);
    CHECK(v.p().avisGardes().empty());
    CHECK(montre(avis) == 1);
    const std::vector<Dessin> textes = v.image();
    CHECK(std::any_of(textes.begin(), textes.end(), [&](const Dessin& d) { return d.text == avis; }));
}
