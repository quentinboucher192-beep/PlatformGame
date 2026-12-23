// L'Antichambre (docs/OUTREMONDE_ANTICHAMBRE.md): the Outremonde's entrance tutorial. A visit like any other, on a save
// that lives in memory: the player's outremonde.json is never written by it (the first test); a life lost after the
// balise comes back to it, anything else starts the trial afresh; each door opens to its gesture only; a script of
// inputs finishes the level without a teleport; the portal offers it once; its cards and welcomes never overlap.

#include <cctype>
#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/content/BossStories.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/Entities.h"
#include "game/online/ProgressMerge.h"
#include "game/outremonde/ObjetsMonde.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "game/progression/Progression.h"
#include "game/tutorial/Tutorial.h"
#include "tests/TestFramework.h"
#include "ui/screens/FilmCatalog.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/OutremondeScreens.h"
#include "ui/screens/OutremondeFilm.h"
#include "ui/screens/TutorialScenes.h"

using namespace cosmic;
using outremonde::Commande;
using outremonde::Etat;
using outremonde::Partie;
using outremonde::Save;

#ifdef _WIN32
#define COSMIC_NULL_DEVICE "NUL"
#else
#define COSMIC_NULL_DEVICE "/dev/null"
#endif

namespace {

constexpr float kT = 16.0f;

ContentDatabase& content() {
    static ContentDatabase c;
    static bool loaded = false;
    if (!loaded) {
        c.reload();
        loaded = true;
    }
    return c;
}

const LevelData& antichambre() {
    static LevelData level = [] {
        std::string err;
        auto l = outremonde::loadLevel(&err, outremonde::kAntichambreFile);
        if (!l) std::printf("  Antichambre illisible : %s\n", err.c_str());
        return l ? *l : LevelData{};
    }();
    return level;
}

Vec2 pieds(const LevelObject& o) { return {o.rect.center().x, o.rect.bottom()}; }

bool ouverte(GameWorld& w, const char* porte) {
    auto* d = dynamic_cast<DoorEntity*>(w.entity(porte));
    CHECK(d != nullptr);
    return d && d->isOpen();
}

int article(const char* objet) {
    const outremonde::Catalogue& cat = outremonde::Catalogue::jeu();
    const int rang = cat.rangBoutique("epicerie");
    CHECK(rang >= 0);
    const auto& a = cat.boutiques()[static_cast<size_t>(rang)].articles;
    const auto it = std::find(a.begin(), a.end(), objet);
    CHECK(it != a.end());
    return static_cast<int>(it - a.begin());
}

int caseDe(const Partie& p, const char* objet) {
    const auto& c = p.etat.sac.cases;
    const auto it = std::find_if(c.begin(), c.end(), [&](const outremonde::Pile& q) { return !q.vide() && q.id == objet; });
    return it == c.end() ? -1 : static_cast<int>(it - c.begin());
}

/// The trial as GameScene sets it up (the level as Save::essai() makes it, its rules), without the screens.
struct Essai {
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    std::shared_ptr<Partie> p = std::make_shared<Partie>();
    outremonde::Layout salles;
    std::vector<std::string> cartes;  // the cards asked for, in order
    std::set<std::string> vues;       // the rooms entered

    Essai() {
        LevelData level = antichambre();
        const Save s = Save::essai();
        const outremonde::Start st = outremonde::apply(level, s);
        salles = outremonde::Layout::of(level);
        res.init(nullptr, &audio);
        w = std::make_unique<GameWorld>(WorldServices{res, audio, content(), nullptr, 0.0f, 1.0f}, WorldMode::Play);
        w->setKeysPerSlot(true);
        CHECK(w->load(level));
        w->setTraining(true);
        w->seedGameplay(levelSeed(w->level().id));
        w->outremonde = p;
        p->etat = Etat::fromJson(s.objets, st.shards);
        p->demarrer(*w, st.hearts);
    }
    void step(InputFrame f = {}) {
        if (w->cinematic().active() && w->cinematic().skippable()) f.flags |= InputFrame::SkipCinematic;
        stepWorld(*w, f, kSimDt);
        while (auto c = w->takeTutorialCard()) cartes.push_back(*c);
        if (const int i = salles.roomAt(w->player().center()); i >= 0) vues.insert(salles.rooms[static_cast<size_t>(i)].id);
    }
    void steps(int n) {
        for (int i = 0; i < n; ++i) step();
    }
    /// An order given from the pause or the shop: a still step.
    void ordre(Commande k) {
        InputFrame f;
        f.command = k.surPlace().pack();
        step(f);
    }
    void poser(Vec2 at) {  // the tests of the doors only: the robot never does
        w->startAt(at);
        steps(60);
    }
    const LevelObject& objet(const char* id) {
        const LevelObject* o = w->level().findObject(id);
        CHECK(o != nullptr);
        static const LevelObject none;
        return o ? *o : none;
    }
};

/// A player's hands: inputs only, decided from what the world shows.
struct Pilote {
    Essai& e;
    InputFrame prev{};
    int pas = 0;

    const Player& nova() const { return e.w->player(); }
    float x() const { return nova().center().x; }
    void frame(int dir, bool jump = false, bool attack = false, bool dash = false, bool interact = false) {
        InputFrame f;
        auto hold = [&](Action a) { f.held |= 1u << static_cast<int>(a); };
        if (dir > 0) hold(Action::MoveRight);
        if (dir < 0) hold(Action::MoveLeft);
        f.moveX = static_cast<int8_t>(dir * 127);
        if (jump) hold(Action::Jump);
        if (attack) hold(Action::Attack);
        if (dash) hold(Action::PowerSlot1);
        if (interact) hold(Action::Interact);
        f.pressed = f.held & ~prev.held;
        f.released = prev.held & ~f.held;
        prev = f;
        e.step(f);
        ++pas;
    }
    int vers(float to) const { return to > x() + 3.0f ? 1 : to < x() - 3.0f ? -1 : 0; }
    void attendre(int n) {
        for (int i = 0; i < n; ++i) frame(0);
    }
    /// Walks (and falls) until she is at `tile`, on the ground.
    bool marcher(float tile, int max = 120 * 30) {
        const float to = tile * kT;
        for (int i = 0; i < max; ++i) {
            if (vers(to) == 0 && nova().grounded()) return true;
            frame(vers(to));
        }
        std::printf("  le robot n'atteint pas la tuile %.1f : x=%.0f (tuile %.1f) y=%.0f\n", tile, x(), x() / kT, nova().feet().y);
        return false;
    }
    /// A full jump, the double jump at its top, steering to `tile`; over once she stands again.
    bool sauter(float tile) {
        const float to = tile * kT;
        for (int i = 0; i < 34; ++i) frame(vers(to), true);
        frame(vers(to));
        for (int i = 0; i < 30; ++i) frame(vers(to), true);
        for (int i = 0; i < 120 * 4 && !nova().grounded(); ++i) frame(vers(to));
        attendre(6);
        return nova().grounded();
    }
    bool sur(float row) const { return nova().grounded() && std::abs(nova().feet().y - row * kT) < 2.0f; }
};

bool overlaps(const Rect& a, const Rect& b) {
    return a.x < b.right() - 0.5f && b.x < a.right() - 0.5f && a.y < b.bottom() - 0.5f && b.y < a.bottom() - 0.5f;
}
bool inside(const Rect& in, const Rect& out) {
    return in.x >= out.x - 0.5f && in.y >= out.y - 0.5f && in.right() <= out.right() + 0.5f && in.bottom() <= out.bottom() + 0.5f;
}

void pressKey(Application& app, SDL_Scancode sc, SDL_Keycode key) {
    SDL_Event down{};
    down.type = SDL_EVENT_KEY_DOWN;
    down.key.scancode = sc;
    down.key.key = key;
    down.key.down = true;
    SDL_PushEvent(&down);
    app.runFrames(2);
    SDL_Event up = down;
    up.type = SDL_EVENT_KEY_UP;
    up.key.down = false;
    SDL_PushEvent(&up);
    app.runFrames(2);
}

std::optional<std::string> octets() {
    FileUtil::flushWrites();
    std::error_code ec;
    if (!std::filesystem::exists(Save::file(), ec)) return std::nullopt;
    return FileUtil::readText(Save::file());
}

/// The headless game: `jouer(app, g)`.
template <class F>
void jeu(F jouer) {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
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
        g.progression.outremondeTutorial.clear();
        jouer(app, g);
        while (app.topScene()) {
            app.popScene();
            app.runFrames(2);
        }
    }
    app.shutdown();
    FileUtil::flushWrites();
}

/// The trial played in the real loop: its cards are read as they come (closed at once), and noted.
struct Partie2 {
    Application& app;
    GameServices& g;
    GameScene* game = nullptr;
    std::vector<std::string> cartes;

    GameWorld& w() { return *game->world(); }
    Partie& p() { return *game->outremondePartie(); }
    void commencer() {
        std::unique_ptr<Scene> s = makeOutremondeEssai(g);
        CHECK(s != nullptr);
        game = static_cast<GameScene*>(s.get());
        if (app.topScene()) app.switchScene(std::move(s), 0.0f);
        else app.pushScene(std::move(s));
        app.runFrames(10);
        CHECK(app.topScene() == game);
        CHECK(game->outremondeEssai() && game->inOutremonde() && game->world() && game->outremondePartie());
        cartes.clear();
        jouer(90);
    }
    void jouer(int frames) {
        for (int i = 0; i < frames; ++i) {
            app.runFrames(1);
            if (app.topScene() != game && app.sceneCount() == 2 && !game->tutorialCard().empty()) {
                cartes.push_back(game->tutorialCard());
                app.popScene();  // « Compris, je continue »
                app.runFrames(2);
            }
        }
    }
    /// The world is made again (a life lost, « Recommencer », a stone): the visit that takes its place.
    void relance() {
        GameScene* old = game;
        for (int i = 0; i < 400 && app.topScene() == old; ++i) app.runFrames(2);
        GameScene* next = dynamic_cast<GameScene*>(app.topScene());
        CHECK(next && next != old);
        if (!next || next == old) return;
        game = next;
        CHECK(game->outremondeEssai() && game->world() && game->outremondePartie());
        cartes.clear();
        jouer(90);
    }
    bool pres(const char* id) {
        const LevelObject* o = w().level().findObject(id);
        CHECK(o != nullptr);
        if (!o) return false;
        const Vec2 f = w().player().feet(), at = pieds(*o);
        return std::abs(f.x - at.x) < 24.0f && std::abs(f.y - at.y) < 48.0f;
    }
    bool auDepart() {
        for (const LevelObject& o : w().level().objects)
            if (o.type == "player_start") {
                const Vec2 f = w().player().feet(), at = pieds(o);
                return std::abs(f.x - at.x) < 24.0f && std::abs(f.y - at.y) < 48.0f;
            }
        return false;
    }
    void poser(const char* id, int frames = 120) {
        const LevelObject* o = w().level().findObject(id);
        CHECK(o != nullptr);
        if (!o) return;
        w().startAt(pieds(*o));
        jouer(frames);
    }
    /// A trial as new: five lives, two hearts of three, no power, the doors shut, at the arrival.
    void neuf() {
        CHECK(auDepart());
        CHECK(p().etat.vies == outremonde::kViesDepart);
        CHECK(p().etat.bourse == 0);
        CHECK(p().etat.sac.videEntier());
        CHECK(w().player().maxHealth() == outremonde::kCoeursDepart);
        CHECK(w().player().health == 2);
        CHECK(!w().player().hasPower("dash"));
        CHECK(!ouverte(w(), "ac_porte_a") && !ouverte(w(), "ac_porte_b") && !ouverte(w(), "ac_porte_c"));
        CHECK(std::find(cartes.begin(), cartes.end(), "om_monde") != cartes.end());  // its cards come again
    }
};

/// Test 1 and 2 together: the whole life of a trial, the player's file compared at each turn.
void vieDunEssai(bool avecSauvegarde) {
    std::error_code ec;
    FileUtil::flushWrites();
    std::filesystem::remove(Save::file(), ec);
    if (avecSauvegarde) {
        // A game of 2.192: rooms entered, a purse, a balise of the real world.
        const std::optional<LevelData> monde = outremonde::loadLevel();
        CHECK(monde.has_value());
        Save s;
        s.visited = {"seuil", "r1_0"};
        for (const LevelObject& o : monde->objects)
            if (o.type == "checkpoint") {
                s.balise = o.id;
                break;
            }
        Etat e;
        e.bourse = 77;
        e.ramasses = 177;
        e.vies = 3;
        s.objets = e.toJson();
        CHECK(s.write());
    }
    const std::optional<std::string> avant = octets();
    CHECK(avant.has_value() == avecSauvegarde);
    jeu([&](Application& app, GameServices& g) {
        auto intact = [&](const char* quand) {
            const std::optional<std::string> now = octets();
            if (now != avant) std::printf("  outremonde.json a changé : %s\n", quand);
            CHECK(now == avant);
        };
        Partie2 t{app, g};
        t.commencer();
        t.neuf();
        intact("à l'entrée");
        // A purchase, an object used.
        const int fiole = article("fiole");
        const int boutique = outremonde::Catalogue::jeu().rangBoutique("epicerie");
        t.poser("ac_lumen", 60);
        t.p().gagnerEclats(t.w(), 40);
        t.game->outremondeOrder(Commande::acheter(boutique, fiole).pack());
        CHECK(t.p().etat.sac.compte("fiole") == 1);
        t.jouer(90);
        CHECK(ouverte(t.w(), "ac_porte_a"));
        intact("après un achat");
        t.w().player().health = 2;  // startAt gave her hearts back
        t.game->outremondeOrder(Commande::utiliser(outremonde::kSac, caseDe(t.p(), "fiole")).pack());
        CHECK(t.w().player().health == 3);
        t.jouer(90);
        // Used two rooms away from its door (the natural gesture: the vial drunk at Lumen's): the door is open when she
        // comes to it, never a dead end.
        t.poser("ac_coffre");
        CHECK(ouverte(t.w(), "ac_porte_b"));
        intact("après un objet utilisé");
        // A life lost before the balise: nothing to come back to, the trial starts afresh.
        t.w().player().kill(t.w());
        t.relance();
        t.neuf();
        intact("après une vie perdue sans balise");
        // The balise, the Dash, then a life lost: back at the balise, one life less, the Dash kept, no card read twice.
        t.poser("ac_balise");
        CHECK(std::find(t.cartes.begin(), t.cartes.end(), "om_balise") != t.cartes.end());
        t.poser("ac_tablette");
        CHECK(t.w().player().hasPower("dash"));
        CHECK(std::find(t.cartes.begin(), t.cartes.end(), "om_pouvoir") != t.cartes.end());
        t.w().player().kill(t.w());
        t.relance();
        t.jouer(240);
        CHECK(t.pres("ac_balise"));
        CHECK(t.p().etat.vies == outremonde::kViesDepart - 1);
        CHECK(t.w().player().health == t.w().player().maxHealth());  // a life lost gives every heart back
        CHECK(t.w().player().hasPower("dash"));
        CHECK(t.w().entity("ac_tablette") == nullptr);
        CHECK(t.cartes.empty());
        intact("après une vie perdue après la balise");
        // « Recommencer »: afresh, whatever was reached.
        t.game->restart();
        t.relance();
        t.neuf();
        intact("après « Recommencer »");
        // The last life, lost after the balise: afresh too (no Seuil to wake at here).
        t.poser("ac_balise");
        t.p().etat.vies = 1;
        t.w().player().kill(t.w());
        t.relance();
        t.neuf();
        intact("après la dernière vie");
        // A stone of return used after the balise: afresh, and the trial can still be finished.
        t.poser("ac_balise");
        CHECK(t.p().donner(t.w(), "retour", 1) == 0);
        t.game->outremondeOrder(Commande::utiliser(outremonde::kSac, caseDe(t.p(), "retour")).pack());
        t.relance();
        t.neuf();
        CHECK(t.w().entity("ac_anneau") != nullptr && t.w().entity("ac_tablette") != nullptr && t.w().entity("ac_cristal") != nullptr);
        intact("après une pierre de retour");
        // Left on the way: skipped, the real visit takes its place — the file still as it was when the trial is left.
        CHECK(g.progression.outremondeTutorial.empty());
        t.game->quitToMenu();
        CHECK(g.progression.outremondeTutorial == "skipped");
        intact("à l'abandon");
        for (int i = 0; i < 200 && app.topScene() == t.game; ++i) app.runFrames(2);
        app.runFrames(30);
        GameScene* vraie = dynamic_cast<GameScene*>(app.topScene());
        CHECK(vraie && vraie->inOutremonde() && !vraie->outremondeEssai());
        {
            FileUtil::flushWrites();
            Progression lue;
            lue.load();
            CHECK(lue.outremondeTutorial == "skipped");
        }
        // Done again (as the pause's row starts it; the row itself is pressed in « its pause »), finished: « finished » written before the film, then the real visit.
        t.commencer();  // the real visit left: it saved its own game, as it does
        const std::optional<std::string> reference = octets();
        t.poser("ac_anneau", 1);
        for (int i = 0; i < 2400 && g.progression.outremondeTutorial != "finished"; ++i) t.jouer(1);
        CHECK(g.progression.outremondeTutorial == "finished");
        CHECK(octets() == reference);  // nothing of the trial written at its end either
        {
            FileUtil::flushWrites();
            Progression lue;
            lue.load();
            CHECK(lue.outremondeTutorial == "finished");  // on the disk before anything else is shown
        }
        for (int i = 0; i < 200 && app.topScene() == t.game; ++i) app.runFrames(2);
        app.runFrames(30);
        vraie = dynamic_cast<GameScene*>(app.topScene());
        CHECK(vraie && vraie->inOutremonde() && !vraie->outremondeEssai());
        // Skipped later on, it stays finished (its film stays in the Films).
        t.commencer();
        t.game->quitToMenu();
        CHECK(g.progression.outremondeTutorial == "finished");
        app.runFrames(60);
    });
    std::filesystem::remove(Save::file(), ec);
}

}  // namespace

TEST_CASE("outremonde antichambre: the player's save is never written by the trial — a game kept as it was, byte for byte") {
    vieDunEssai(true);
}

TEST_CASE("outremonde antichambre: no save before the trial, none made by it; a life lost comes back to the balise or starts afresh") {
    vieDunEssai(false);
}

TEST_CASE("outremonde antichambre: each door is shut before its gesture and opens after it") {
    if (antichambre().objects.empty()) return;
    const outremonde::Catalogue& cat = outremonde::Catalogue::jeu();
    const int boutique = cat.rangBoutique("epicerie");
    const int bombe = cat.objet("bombe")->prix, fiole = cat.objet("fiole")->prix;
    CHECK(bombe <= 40 && fiole <= 40);  // the orchard's forty shards pay either
    {
        // Door A: a purchase — a bomb as well as a vial; a purchase refused opens nothing.
        Essai e;
        e.steps(120);
        CHECK(!ouverte(*e.w, "ac_porte_a") && !ouverte(*e.w, "ac_porte_b") && !ouverte(*e.w, "ac_porte_c"));
        e.poser(pieds(e.objet("ac_lumen")));
        e.ordre(Commande::acheter(boutique, article("bombe")));  // an empty purse
        e.steps(120);
        CHECK(e.p->etat.sac.videEntier());
        CHECK(!ouverte(*e.w, "ac_porte_a"));
        e.p->gagnerEclats(*e.w, bombe);
        e.ordre(Commande::acheter(boutique, article("bombe")));
        CHECK(e.p->etat.sac.compte("bombe") == 1);
        CHECK(e.p->etat.bourse == 0);
        e.steps(5);
        CHECK(!ouverte(*e.w, "ac_porte_a"));  // half a second later, under the player's eyes
        e.steps(120);
        CHECK(ouverte(*e.w, "ac_porte_a"));
        CHECK(!ouverte(*e.w, "ac_porte_b") && !ouverte(*e.w, "ac_porte_c"));
        CHECK(std::any_of(e.w->messages().begin(), e.w->messages().end(), [](const WorldMessage& m) { return m.text == "La porte s'ouvre."; }));
    }
    {
        // Door B: an object used, the purse empty; an object refused (every heart already) opens nothing.
        Essai e;
        e.steps(120);
        e.w->player().health = e.w->player().maxHealth();
        e.p->donner(*e.w, "fiole", 1);
        e.ordre(Commande::utiliser(outremonde::kSac, caseDe(*e.p, "fiole")));
        e.steps(120);
        CHECK(e.p->etat.sac.compte("fiole") == 1);
        CHECK(!ouverte(*e.w, "ac_porte_b"));
        CHECK(e.p->etat.bourse == 0);
        e.p->donner(*e.w, "fgivre", 1);
        e.ordre(Commande::utiliser(outremonde::kSac, caseDe(*e.p, "fgivre")));
        CHECK(e.p->etat.sac.compte("fgivre") == 0);
        e.steps(120);
        CHECK(ouverte(*e.w, "ac_porte_b"));
        CHECK(!ouverte(*e.w, "ac_porte_a") && !ouverte(*e.w, "ac_porte_c"));
    }
    {
        // The chest: shut without its key, it gives what door B asks for — and the life the orchard started.
        Essai e;
        e.steps(120);
        const LevelObject& coffre = e.objet("ac_coffre");
        const std::vector<outremonde::Pile> butin = outremonde::butin(coffre);
        int eclats = 0;
        bool utilisable = false;
        for (const outremonde::Pile& q : butin) {
            if (q.id == "eclat") eclats += q.n;
            else if (const outremonde::Objet* o = cat.objet(q.id)) utilisable = utilisable || (o->pret && o->usage == "givre");
        }
        CHECK(utilisable);  // a frost vial is never refused
        CHECK(eclats + std::min(bombe, fiole) >= outremonde::kEclatsParVie);
        e.poser(pieds(coffre));
        e.step(InputFrame::fromPlayerInput([] {
            PlayerInput in;
            in.pressed[static_cast<int>(Action::Interact)] = in.held[static_cast<int>(Action::Interact)] = true;
            return in;
        }()));
        e.steps(120);
        CHECK(e.p->etat.bourse == 0);
        CHECK(e.cartes.empty() || e.cartes.back() != "om_sac");
    }
    {
        // Door C: the Marcotte beaten.
        Essai e;
        e.steps(120);
        Enemy* marcotte = nullptr;
        for (const auto& en : e.w->enemies())
            if (en->objectId() == "ac_marcotte") marcotte = en.get();
        CHECK(marcotte != nullptr);
        if (!marcotte) return;
        CHECK(marcotte->def().id == "marcotte");
        CHECK(!ouverte(*e.w, "ac_porte_c"));
        marcotte->kill(*e.w);
        e.steps(240);
        CHECK(ouverte(*e.w, "ac_porte_c"));
        CHECK(!ouverte(*e.w, "ac_porte_a") && !ouverte(*e.w, "ac_porte_b"));
    }
}

TEST_CASE("outremonde antichambre: a script of inputs finishes the trial — six rooms, nine cards, a life won, no teleport") {
    if (antichambre().objects.empty()) return;
    Essai e;
    Pilote r{e};
    const outremonde::Catalogue& cat = outremonde::Catalogue::jeu();
    const int boutique = cat.rangBoutique("epicerie");
    GameWorld& w = *e.w;
    Partie& p = *e.p;
    r.attendre(120);
    CHECK(w.player().health == 2 && w.player().maxHealth() == 3);
    CHECK(p.etat.vies == 5);
    // The orchard: the ground, then the branches (the ground alone pays nothing).
    CHECK(r.marcher(74.0f));
    CHECK(p.etat.bourse == 12);
    CHECK(r.marcher(68.0f) && r.sauter(68.0f));
    CHECK(r.sur(20.0f));
    CHECK(r.marcher(71.6f) && r.marcher(65.0f));
    CHECK(r.sauter(65.0f));
    CHECK(r.sur(16.0f));
    CHECK(r.marcher(65.6f) && r.marcher(56.3f));
    CHECK(p.etat.bourse >= cat.objet("fiole")->prix);
    r.marcher(54.0f);  // off the high branch, down on the first one
    CHECK(r.marcher(57.6f) && r.marcher(50.3f));
    CHECK(p.etat.bourse == 40);
    CHECK(w.stats().shards == 40);
    // Lumen: Interact opens the shop (the scene's), the purchase rides on a still step.
    CHECK(r.marcher(92.0f));
    CHECK(!ouverte(w, "ac_porte_a"));
    std::string ouvert;
    w.eventObserver = [&](const std::string& src, const std::string& trig) {
        if (trig == outremonde::kOuvrirBoutique) ouvert = src;
    };
    r.frame(0, false, false, false, true);
    CHECK(ouvert == "ac_lumen");
    w.eventObserver = nullptr;
    e.ordre(Commande::acheter(boutique, article("fiole")));
    CHECK(p.etat.sac.compte("fiole") == 1);
    r.attendre(90);
    CHECK(ouverte(w, "ac_porte_a"));
    // The chest: its key up on the ledge, by the branches.
    CHECK(r.marcher(138.0f));
    CHECK(!ouverte(w, "ac_porte_b"));
    CHECK(r.sauter(138.0f) && r.sur(20.0f));
    CHECK(r.marcher(134.6f));
    CHECK(r.sauter(131.0f) && r.sur(16.0f));
    CHECK(r.marcher(130.0f));
    CHECK(r.sauter(130.0f) && r.sur(12.0f));
    CHECK(r.marcher(125.6f));
    CHECK(r.sauter(119.0f) && r.sur(10.0f));
    CHECK(r.marcher(116.5f));
    CHECK(p.etat.sac.compte("clebronze") == 1);
    CHECK(r.marcher(123.5f) && r.sur(24.0f));
    CHECK(r.marcher(127.0f));
    r.frame(0, false, false, false, true);
    r.attendre(150);
    CHECK(p.etat.sac.compte("clebronze") == 0);
    CHECK(p.etat.sac.compte("fgivre") == 2);
    CHECK(p.etat.vies == 6);  // 40 and 80 shards picked up: the life is won for sure
    CHECK(!ouverte(w, "ac_porte_b"));
    e.ordre(Commande::utiliser(outremonde::kSac, caseDe(p, "fgivre")));
    r.attendre(90);
    CHECK(ouverte(w, "ac_porte_b"));
    // The balise nobody can miss, then the clearing.
    std::string balise;
    w.eventObserver = [&](const std::string& src, const std::string& trig) {
        if (trig == "checkpoint") balise = src;
    };
    CHECK(r.marcher(196.0f));
    CHECK(balise == "ac_balise");
    w.eventObserver = nullptr;
    CHECK(w.player().health == w.player().maxHealth());  // the balise gave the hearts back
    CHECK(!ouverte(w, "ac_porte_c"));
    auto marcotte = [&]() -> Enemy* {
        for (const auto& en : w.enemies())
            if (en->alive() && en->objectId() == "ac_marcotte") return en.get();
        return nullptr;
    };
    for (int i = 0; i < 120 * 90 && marcotte() && w.player().alive(); ++i) {
        const Enemy& m = *marcotte();
        const float dx = m.center().x - r.x();
        const bool loin = std::abs(dx) > 30.0f;
        // Close in; her shoots burst under Nova's feet: a jump as it gets ready, a blow when close.
        const bool saut = m.state() == EnemyState::Telegraph && (i / 12) % 2 == 0;
        r.frame(loin ? (dx > 0.0f ? 1 : -1) : (std::abs(w.player().facing - (dx > 0.0f ? 1.0f : -1.0f)) > 0.5f ? (dx > 0.0f ? 1 : -1) : 0), saut,
                !loin && i % 24 == 0);
    }
    CHECK(marcotte() == nullptr);
    CHECK(w.player().alive());
    r.attendre(120);
    CHECK(ouverte(w, "ac_porte_c"));
    // The Dash, the crystal wall, the ring.
    CHECK(r.marcher(242.0f));
    CHECK(w.player().hasPower("dash"));
    for (int i = 0; i < 120 * 20 && r.x() < 259.0f * kT; ++i) r.frame(1, false, false, r.x() > 250.0f * kT && i % 20 == 0);
    CHECK(r.x() >= 259.0f * kT);
    for (int i = 0; i < 120 * 30 && w.state() != WorldState::Completed; ++i) r.frame(r.vers(272.0f * kT));
    if (w.state() != WorldState::Completed)
        std::printf("  bloqué à x=%.0f (tuile %.1f), y=%.0f\n", r.x(), r.x() / kT, w.player().feet().y);
    CHECK(w.state() == WorldState::Completed);
    std::printf("  Antichambre finie en %.1f s de jeu, %d vies, %d cœurs\n", r.pas / 120.0, p.etat.vies, w.player().health);
    CHECK(e.cartes == tutorial::levelCards(w.level()));
    CHECK(e.cartes.size() == 9);
    CHECK(e.vues.size() == 6 && e.vues.size() == e.salles.rooms.size());
    CHECK(p.etat.vies >= 6);
    CHECK(w.stats().deaths == 0);
}

TEST_CASE("outremonde antichambre: its level — the cards in the catalogue's order, its events' targets, no boss, no tutorial rule") {
    const LevelData& level = antichambre();
    CHECK(!level.objects.empty());
    if (level.objects.empty()) return;
    CHECK(level.id == "outremonde_antichambre");
    CHECK(!level.tutorial);  // LevelData::tutorial would raise Nova where she falls: the lives are real here
    CHECK(level.startPowers.empty());
    std::vector<std::string> ids;
    for (const tutorial::Card& c : tutorial::outremondeCards()) {
        ids.push_back(c.id);
        CHECK(tutorial::card(c.id) == &c);
    }
    CHECK(ids.size() == 9);
    CHECK(tutorial::levelCards(level) == ids);
    CHECK(tutorial::cards().size() == 9);  // the first launch's are theirs
    for (const tutorial::Card& c : tutorial::cards()) CHECK(std::find(ids.begin(), ids.end(), c.id) == ids.end());
    for (const LevelEvent& ev : level.events) {
        CHECK(ev.source == "level" || ev.source == "sac" || ev.source == "dash" || level.findObject(ev.source) != nullptr);
        for (const EventAction& a : ev.actions) CHECK(a.target.empty() || level.findObject(a.target) != nullptr);
    }
    int ennemis = 0;
    for (const LevelObject& o : level.objects) {
        if (o.type != "enemy") continue;
        ++ennemis;
        CHECK(!o.prop<bool>("boss", false));
        const EnemyDefinition* d = content().enemy(o.propStr("enemy"));
        CHECK(d && !d->isBoss && !d->outremonde.empty());  // a creature of this world
    }
    CHECK(ennemis == 1);
    const outremonde::Layout lay = outremonde::Layout::of(level);
    CHECK(lay.rooms.size() == 6 && lay.regions.size() == 1);
    for (size_t i = 0; i + 1 < lay.rooms.size(); ++i) CHECK(lay.rooms[i].rect.right() == lay.rooms[i + 1].rect.x);
    // Nothing hurts before the balise: the only creature stands after it.
    const LevelObject* balise = level.findObject("ac_balise");
    const LevelObject* marcotte = level.findObject("ac_marcotte");
    CHECK(balise && marcotte && balise->rect.right() < marcotte->rect.x - 256.0f);
    // The trial's save: never written, two hearts of three.
    const Save essai = Save::essai();
    CHECK(essai.newer);
    CHECK(essai.write());
    CHECK(Etat::fromJson(essai.objets, 0).sante == 2);
    CHECK(Etat::fromJson(essai.objets, 0).vies == outremonde::kViesDepart);
}

TEST_CASE("outremonde antichambre: seen or not — kept by the progression, merged between devices, never anything else") {
    Progression p;
    CHECK(p.outremondeTutorial.empty());
    for (const char* st : {"skipped", "finished"}) {
        Progression q;
        q.outremondeTutorial = st;
        Progression back;
        back.fromJson(q.toJson());
        CHECK(back.outremondeTutorial == st);
    }
    for (const Json& odd : {Json("started"), Json("before"), Json(3), Json::array(), Json("FINISHED")}) {
        Progression q;
        q.fromJson(Json{{"outremondeTutorial", odd}});
        CHECK(q.outremondeTutorial.empty());
    }
    Progression old;
    old.fromJson(Json{{"tutorial", "finished"}});  // a progression of before: offered once
    CHECK(old.outremondeTutorial.empty() && old.tutorial == "finished");
    auto merged = [](const char* a, const char* b) {
        return jstr(mergeProgressJson(Json{{"outremondeTutorial", a}}, Json{{"outremondeTutorial", b}}), "outremondeTutorial");
    };
    CHECK(merged("", "").empty());
    CHECK(merged("", "skipped") == "skipped");
    CHECK(merged("finished", "skipped") == "finished");
    CHECK(merged("skipped", "finished") == "finished");
    CHECK(jstr(mergeProgressJson(Json::object(), Json{{"outremondeTutorial", "finished"}}), "outremondeTutorial") == "finished");
    CHECK(Progression::furthestTutorial("finished", "skipped") == "finished");
    // 2.199: how many cards it had when it was finished — kept, the larger of two devices, none in a file of before.
    Progression q;
    CHECK(q.outremondeCards == 0);
    q.outremondeCards = 9;
    Progression back;
    back.fromJson(q.toJson());
    CHECK(back.outremondeCards == 9);
    back.fromJson(Json{{"outremondeTutorial", "finished"}});
    CHECK(back.outremondeCards == 0);
    back.fromJson(Json{{"outremondeCards", nullptr}});  // a damaged key is ignored, like its neighbours
    CHECK(back.outremondeCards == 0);
    CHECK(mergeProgressJson(Json{{"outremondeCards", "9"}}, Json{{"outremondeCards", 7}}).value("outremondeCards", 0) == 7);
    CHECK(mergeProgressJson(Json{{"outremondeCards", 7}}, Json{{"outremondeCards", 9}}).value("outremondeCards", 0) == 9);
    CHECK(mergeProgressJson(Json{{"outremondeCards", 9}}, Json::object()).value("outremondeCards", 0) == 9);
}

TEST_CASE("outremonde antichambre: the portal offers it once — the welcome, its keys, then the real visit (headless game loop)") {
    std::error_code ec;
    FileUtil::flushWrites();
    std::filesystem::remove(Save::file(), ec);
    jeu([&](Application& app, GameServices& g) {
        // Nothing seen: the welcome (no game yet: « Aller au Seuil »).
        CHECK(accueilOutremonde() == Accueil::Outremonde);
        std::unique_ptr<Scene> s = makeOutremondeEntree(g);
        CHECK(s && dynamic_cast<GameScene*>(s.get()) == nullptr);
        Scene* accueil = s.get();
        app.pushScene(std::move(s));
        app.runFrames(120);
        // Échap: back to the planets' map, nothing decided, nothing written.
        pressKey(app, SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
        for (int i = 0; i < 200 && app.topScene() == accueil; ++i) app.runFrames(2);
        CHECK(app.topScene() != accueil && dynamic_cast<GameScene*>(app.topScene()) == nullptr);
        CHECK(g.progression.outremondeTutorial.empty());
        CHECK(!octets().has_value());
        // Again: Entrée on « Commencer le didacticiel » (the focus) starts the trial.
        s = makeOutremondeEntree(g);
        accueil = s.get();
        app.switchScene(std::move(s), 0.0f);
        app.runFrames(120);  // the map's fade ends, then the half second before the buttons answer
        CHECK(app.topScene() == accueil);
        pressKey(app, SDL_SCANCODE_RETURN, SDLK_RETURN);
        for (int i = 0; i < 200 && app.topScene() == accueil; ++i) app.runFrames(2);
        GameScene* essai = dynamic_cast<GameScene*>(app.topScene());
        CHECK(essai && essai->outremondeEssai());
        CHECK(g.progression.outremondeTutorial.empty());  // the game closed now: the welcome comes back
        // Skipped or finished: the portal leads to the real visit.
        for (const char* st : {"skipped", "finished"}) {
            g.progression.outremondeTutorial = st;
            std::unique_ptr<Scene> v = makeOutremondeEntree(g);
            GameScene* vraie = dynamic_cast<GameScene*>(v.get());
            CHECK(vraie && vraie->inOutremonde() && !vraie->outremondeEssai());
        }
        g.progression.outremondeTutorial.clear();
        // The second button (← from the focus, then Entrée): skipped, the Seuil.
        app.runFrames(90);  // the trial's fade ends
        while (app.topScene()) {  // its first card, then itself
            app.popScene();
            app.runFrames(2);
        }
        s = makeOutremondeEntree(g);
        accueil = s.get();
        app.pushScene(std::move(s));
        app.runFrames(120);
        CHECK(app.topScene() == accueil);
        {
            const TutorialWelcomeLayout W = layoutTutorialWelcome(g.ui, false, Accueil::Outremonde);
            if (W.skip.y > W.start.y) pressKey(app, SDL_SCANCODE_DOWN, SDLK_DOWN);  // one under the other…
            else pressKey(app, SDL_SCANCODE_LEFT, SDLK_LEFT);                        // …or side by side
            CHECK(g.ui.focused("twel/skip"));
        }
        pressKey(app, SDL_SCANCODE_RETURN, SDLK_RETURN);

        for (int i = 0; i < 200 && app.topScene() == accueil; ++i) app.runFrames(2);
        GameScene* vraie = dynamic_cast<GameScene*>(app.topScene());
        CHECK(vraie && vraie->inOutremonde() && !vraie->outremondeEssai());
        CHECK(g.progression.outremondeTutorial == "skipped");
        app.runFrames(30);
        // A player who has a game: « Reprendre ma partie ».
        while (app.topScene()) {
            app.popScene();
            app.runFrames(2);
        }
        CHECK(octets().has_value());  // the real visit saved the Seuil entered
        CHECK(accueilOutremonde() == Accueil::OutremondeReprise);
        // The film: without a screen (or without its file) what follows comes at once.
        bool suite = false;
        outremondefilm::play(g, [&] { suite = true; });
        CHECK(suite);
        CHECK(app.topScene() == nullptr);
    });
    std::filesystem::remove(Save::file(), ec);
}

TEST_CASE("outremonde antichambre: its pause — QUITTER in two presses skips it, « Refaire le didacticiel » starts it again; a trial that starts over says so") {
    std::error_code ec;
    FileUtil::flushWrites();
    std::filesystem::remove(Save::file(), ec);
    jeu([&](Application& app, GameServices& g) {
        g.settings.language = "fr";
        g.applySettings();
        std::set<std::string> dessines;
        app.text().setListener([&](std::string_view s, const Rect&, const Rect&) { dessines.insert(std::string(s)); });
        auto pause = [&](GameScene* game, const char* id) {
            pressKey(app, SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
            app.runFrames(30);
            CHECK(app.topScene() != game);
            for (int i = 0; i < 30 && !g.ui.focused(std::string("pause/") + id); ++i) pressKey(app, SDL_SCANCODE_DOWN, SDLK_DOWN);
            CHECK(g.ui.focused(std::string("pause/") + id));
        };
        // Whether a text drawn starts so, whatever its case (a plate's label is in capitals, its help may be wrapped).
        auto vu = [&](std::string debut) {
            auto maj = [](std::string v) {
                for (char& c : v) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                return v;
            };
            debut = maj(debut);
            for (const std::string& d : dessines)
                if (maj(d).rfind(debut, 0) == 0) return true;
            return false;
        };
        Partie2 t{app, g};
        t.commencer();
        // QUITTER: its label and its help, then armed by a first press (nothing decided), done by the second.
        dessines.clear();
        pause(t.game, "quit");
        app.runFrames(4);
        CHECK(vu("Passer le didacticiel"));
        CHECK(vu("Refaisable depuis la"));
        CHECK(vu("Repart du d"));  // « Recommencer »
        CHECK(!vu("Refaire le"));  // the real visit's row only
        pressKey(app, SDL_SCANCODE_RETURN, SDLK_RETURN);
        dessines.clear();
        app.runFrames(4);
        CHECK(vu("Confirmer : passer"));
        CHECK(g.progression.outremondeTutorial.empty());
        CHECK(app.sceneCount() == 2);
        pressKey(app, SDL_SCANCODE_RETURN, SDLK_RETURN);
        CHECK(g.progression.outremondeTutorial == "skipped");
        for (int i = 0; i < 200 && (app.topScene() == t.game || app.sceneCount() != 1); ++i) app.runFrames(2);
        app.runFrames(60);
        GameScene* vraie = dynamic_cast<GameScene*>(app.topScene());
        CHECK(vraie && vraie->inOutremonde() && !vraie->outremondeEssai());
        if (!vraie) return;
        // The real visit's pause: « Refaire le didacticiel », pressed — the trial again, the game kept as it was.
        dessines.clear();
        pause(vraie, "omessai");
        app.runFrames(4);
        CHECK(vu("Refaire le didacticiel"));
        CHECK(vu("Ta partie est gard"));
        Scene* const saPause = app.topScene();
        pressKey(app, SDL_SCANCODE_RETURN, SDLK_RETURN);
        for (int i = 0; i < 300 && (app.topScene() == vraie || app.topScene() == saPause); ++i) app.runFrames(2);
        app.runFrames(30);
        if (app.sceneCount() == 2) {  // the trial's first card, already
            app.popScene();
            app.runFrames(2);
        }
        GameScene* encore = dynamic_cast<GameScene*>(app.topScene());
        CHECK(encore && encore->outremondeEssai());
        if (!encore) return;
        CHECK(g.progression.outremondeTutorial == "skipped");
        const std::optional<std::string> gardee = octets();  // the real game, as the visit saved it when it was left
        CHECK(gardee.has_value());
        t.game = encore;
        t.jouer(90);
        // A stone of return: the trial starts over, and says so on arrival (not after a life lost at a balise, nor at its start).
        const char* mot = "Ici, c'est un essai : il reprend du début.";
        dessines.clear();
        t.jouer(30);
        CHECK(dessines.count(mot) == 0);
        CHECK(t.p().donner(t.w(), "retour", 1) == 0);
        t.game->outremondeOrder(Commande::utiliser(outremonde::kSac, caseDe(t.p(), "retour")).pack());
        t.relance();
        dessines.clear();
        t.jouer(120);
        CHECK(dessines.count(mot) == 1);
        t.neuf();
        CHECK(octets() == gardee);  // nothing of all this written in the player's game
        app.text().setListener(nullptr);
    });
    std::filesystem::remove(Save::file(), ec);
}

TEST_CASE("outremonde antichambre: up to date (2.199) — no treat at the trial's stall, the last life says the trial starts over, an older « finished » is told once, the first creature names the bestiary") {
    std::error_code ec;
    FileUtil::flushWrites();
    std::filesystem::remove(Save::file(), ec);
    jeu([&](Application& app, GameServices& g) {
        g.settings.language = "fr";
        g.applySettings();
        std::set<std::string> dessines;
        app.text().setListener([&](std::string_view s, const Rect&, const Rect&) { dessines.insert(std::string(s)); });
        auto vu = [&](const std::string& debut) {
            for (const std::string& d : dessines)
                if (d.rfind(debut, 0) == 0) return true;
            return false;
        };
        const int cartes = static_cast<int>(tutorial::outremondeCards().size());
        CHECK(cartes == 9);
        CHECK(tutorial::card("om_vif") && tutorial::card("om_seuil"));
        Partie2 t{app, g};
        t.commencer();
        // The trial's stall: what the real one sells, but the companions' treat (no companion here to eat it).
        int epicerie = -1;
        for (size_t i = 0; i < t.p().catalogue().boutiques().size(); ++i)
            if (t.p().catalogue().boutiques()[i].id == "epicerie") epicerie = static_cast<int>(i);
        CHECK(epicerie >= 0);
        t.poser("ac_lumen", 30);
        dessines.clear();
        app.pushScene(makeOutremondeBoutique(g, *t.game, epicerie));
        app.runFrames(20);
        CHECK(vu("Fiole de soin"));
        CHECK(!vu("Friandise"));
        CHECK(!vu("Les cartes ?"));  // no Cartographe stands in the trial
        app.popScene();
        app.runFrames(4);
        CHECK(app.topScene() == t.game);
        // The last life lost: the trial starts over, and says so.
        const char* mot = "Ici, c'est un essai : il reprend du début.";
        t.p().etat.vies = 1;
        t.w().player().kill(t.w());
        t.relance();
        dessines.clear();
        t.jouer(120);
        CHECK(vu(mot));
        t.neuf();
        // Finished before 2.199 (no count kept): the real visit says once that the Antichambre has something new.
        const char* nouveau = "Du nouveau dans l'Antichambre";
        g.progression.outremondeTutorial = "finished";
        g.progression.outremondeCards = 0;
        auto visite = [&]() -> GameScene* {
            std::unique_ptr<Scene> s = makeOutremondeEntree(g);
            GameScene* v = dynamic_cast<GameScene*>(s.get());
            CHECK(v && v->inOutremonde() && !v->outremondeEssai());
            if (!v) return nullptr;
            dessines.clear();
            app.switchScene(std::move(s), 0.0f);
            app.runFrames(90);
            return v;
        };
        g.settings.gameplay.focusMode = true;  // no message drawn: it is kept for later, never used up unseen
        GameScene* vraie = visite();
        if (!vraie) return;
        app.runFrames(600);
        CHECK(!vu(nouveau));
        CHECK(g.progression.outremondeCards == 0);
        g.settings.gameplay.focusMode = false;
        for (int i = 0; i < 900 && !vu(nouveau) && app.topScene() == vraie; ++i) app.runFrames(1);  // after the region's name
        CHECK(vu(nouveau));
        CHECK(g.progression.outremondeCards == cartes);
        {
            FileUtil::flushWrites();
            Progression lue;
            lue.load();
            CHECK(lue.outremondeCards == cartes);
        }
        // The first creature of the game met: where it is kept is said, once.
        const char* bestiaire = "Créature rencontrée";
        CHECK(!vu(bestiaire));
        CHECK(vraie->outremondeSaveData().vues.empty());
        const Enemy* bete = nullptr;
        for (const auto& e : vraie->world()->enemies())
            if (e->alive() && !e->def().outremonde.empty()) {
                bete = e.get();
                break;
            }
        CHECK(bete != nullptr);
        if (bete) {
            vraie->world()->startAt({bete->box.center().x - 60.0f, bete->box.bottom()});
            dessines.clear();
            for (int i = 0; i < 240 && vraie->outremondeSaveData().vues.empty(); ++i) app.runFrames(1);
            CHECK(!vraie->outremondeSaveData().vues.empty());
            // « Du nouveau… » is still on the screen: the word waits for it to go, never over it.
            CHECK(!vraie->world()->messages().empty());
            app.runFrames(6);
            CHECK(!vu(bestiaire));
            for (int i = 0; i < 1200 && !vu(bestiaire) && app.topScene() == vraie; ++i) app.runFrames(1);
            CHECK(vu(bestiaire));
        }
        // Entered again: neither is said twice (a creature of another kind met later says nothing either: vues is not empty).
        vraie = visite();
        if (!vraie) return;
        CHECK(!vu(nouveau));
        CHECK(!vu(bestiaire));
        // Finished today: nothing new to tell.
        CHECK(g.progression.outremondeCards == cartes);
        // Captures on demand (COSMIC_ANTICHAMBRE_SHOTS=<folder>): the two cards of 2.199 as the player reads them.
        if (const char* dossier = std::getenv("COSMIC_ANTICHAMBRE_SHOTS")) {
            Partie2 c{app, g};
            c.commencer();
            auto carte = [&](const char* id) {
                for (int i = 0; i < 600 && c.game->tutorialCard() != id; ++i) {
                    app.runFrames(1);
                    if (app.sceneCount() == 2 && !c.game->tutorialCard().empty() && c.game->tutorialCard() != id) {
                        app.popScene();
                        app.runFrames(2);
                    }
                }
                CHECK(c.game->tutorialCard() == id);
                app.runFrames(150);
                app.requestScreenshot(std::string(dossier) + "/" + id + "_" + g.settings.language + ".png");
                app.runFrames(3);
                if (app.sceneCount() == 2) app.popScene();
                app.runFrames(2);
            };
            for (const char* lang : {"fr", "en"}) {
                g.settings.language = lang;
                g.applySettings();
                c.commencer();
                c.poser("ac_balise", 30);
                for (const auto& en : c.w().enemies())
                    if (en->objectId() == "ac_marcotte") en->kill(c.w());
                carte("om_vif");
                c.poser("ac_zone_sortie", 0);
                carte("om_seuil");
            }
            g.settings.language = "fr";
            g.applySettings();
        }
        app.text().setListener(nullptr);
    });
    std::filesystem::remove(Save::file(), ec);
}

TEST_CASE("outremonde antichambre: its nine cards and its two welcomes never overlap nor overflow, at three sizes, in French and in English") {
    jeu([&](Application& app, GameServices& g) {
        std::unique_ptr<Scene> s = makeOutremondeEssai(g);
        CHECK(s != nullptr);
        if (!s) return;
        GameScene* game = static_cast<GameScene*>(s.get());
        app.pushScene(std::move(s));
        app.runFrames(5);
        const tutorial::Card* sac = tutorial::card("om_sac");
        CHECK(sac && sac->keys.size() == 2 && sac->keys[1].ensemble && sac->keys[1].actions.size() == 2 && !sac->keys[0].ensemble);
        for (Vec2 size : {Vec2{960, 540}, Vec2{1600, 900}, Vec2{1280, 720}}) {
            app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
            app.renderer().refreshOutputSize();
            for (Language lang : {Language::French, Language::English}) {
                i18n::setLanguage(lang);
                app.runFrames(1);
                g.ui.begin(app, 1.0f / 60.0f);
                const Rect screen{0, 0, g.ui.screenW(), g.ui.screenH()};
                for (const tutorial::Card& c : tutorial::outremondeCards()) {
                    if (lang == Language::English) {  // every text of a card has its English
                        CHECK(i18n::tr(c.title) != c.title);
                        CHECK(i18n::tr(c.text) != c.text);
                        for (const tutorial::KeyRow& k : c.keys) CHECK(k.label == "Dash" || i18n::tr(k.label) != k.label);
                    }
                    const std::string kicker = "BIP T'EXPLIQUE · 7 / 7";
                    const TutorialCardLayout L = layoutTutorialCard(g.ui, c, kicker, &game->powerKeys());
                    CHECK(inside(L.panel, screen));
                    std::vector<Rect> parts = {L.bip, L.kicker, L.title, L.preview, L.text, L.note, L.button};
                    for (const Rect& k : L.keys) parts.push_back(k.expanded(g.ui.s(8)));
                    for (size_t i = 0; i < parts.size(); ++i) {
                        CHECK(inside(parts[i], L.panel));
                        for (size_t j = i + 1; j < parts.size(); ++j) {
                            if (overlaps(parts[i], parts[j]))
                                std::printf("  carte %s : éléments %zu et %zu se chevauchent (%gx%g)\n", c.id.c_str(), i, j, size.x, size.y);
                            CHECK(!overlaps(parts[i], parts[j]));
                        }
                    }
                    CHECK(L.keys.size() == c.keys.size());
                    CHECK(g.ui.text().measure(c.title, FontFace::Title, L.titlePx).x <= L.title.w + 0.5f);
                    CHECK(g.ui.text().measure(kicker, FontFace::Bold, L.kickerPx).x <= L.kicker.w + 0.5f);
                    CHECK(g.ui.text().measureWrapped(c.text, FontFace::Body, L.textPx, L.text.w).y <= L.text.h + 0.5f);
                    CHECK(g.ui.text().measureWrapped(kTutorialPauseNote, FontFace::Body, L.notePx, L.note.w + 1.0f).y <= L.note.h + 0.5f);
                    CHECK(L.buttonText.x >= L.button.x && L.buttonText.right() + g.ui.s(14) + L.buttonGlyphW <= L.button.right() + 0.5f);
                    for (size_t k = 0; k < L.keys.size() && k < c.keys.size(); ++k)
                        CHECK(tutorialKeyRowWidth(g.ui, c.keys[k], &game->powerKeys(), L.keyPx, L.glyphH) <= L.keys[k].w + 0.5f);
                    CHECK(L.textPx >= 12.0f && L.notePx >= 12.0f && L.kickerPx >= 12.0f);
                }
                // The row « Haut + Interagir »: its « + » takes its room (wider than the two keys alone).
                {
                    tutorial::KeyRow haut = sac->keys[1], interagir = sac->keys[1], nom = sac->keys[1];
                    haut.actions.pop_back();
                    interagir.actions.erase(interagir.actions.begin());
                    nom.actions.clear();
                    const float px = std::max(g.ui.s(21), 12.0f), gh = std::max(g.ui.s(40), px * 1.6f);
                    auto width = [&](const tutorial::KeyRow& k) { return tutorialKeyRowWidth(g.ui, k, &game->powerKeys(), px, gh); };
                    const float plus = width(sac->keys[1]) - width(haut) - width(interagir) + width(nom);
                    CHECK(plus >= g.ui.text().measure("+", FontFace::Body, px).x + g.ui.s(12) - 0.5f);
                }
                for (Accueil a : {Accueil::Outremonde, Accueil::OutremondeReprise}) {
                    const TutorialWelcomeLayout W = layoutTutorialWelcome(g.ui, false, a);
                    CHECK(W.title == "L'Outremonde s'ouvre");
                    CHECK(W.skipText == (a == Accueil::Outremonde ? "Aller au Seuil" : "Reprendre ma partie"));
                    if (lang == Language::English)
                        for (const std::string& t : {W.title, W.text, W.startText, W.skipText}) CHECK(i18n::tr(t) != t);
                    CHECK(inside(W.panel, screen));
                    const std::vector<Rect> wp = {W.bip, W.titleRect, W.textRect, W.start, W.skip};
                    for (size_t i = 0; i < wp.size(); ++i) {
                        CHECK(inside(wp[i], W.panel));
                        for (size_t j = i + 1; j < wp.size(); ++j) CHECK(!overlaps(wp[i], wp[j]));
                    }
                    CHECK(g.ui.text().measure(W.title, FontFace::Title, W.titlePx).x <= W.titleRect.w + 0.5f);
                    CHECK(g.ui.text().measureWrapped(W.text, FontFace::Body, W.textPx, W.textRect.w).y <= W.textRect.h + 0.5f);
                    CHECK(g.ui.text().measure(W.startText, FontFace::Bold, W.buttonPx).x <= W.start.w - g.ui.s(28));
                    CHECK(g.ui.text().measure(W.skipText, FontFace::Bold, W.buttonPx).x <= W.skip.w - g.ui.s(28));
                }
            }
        }
        i18n::setLanguage(Language::French);
        app.setWindowSize(960, 540);
        app.renderer().refreshOutputSize();
    });
}

TEST_CASE("outremonde antichambre: its film — read from its files, in English too, listed for the player once the trial is finished") {
    jeu([&](Application&, GameServices& g) {
        CHECK(outremondefilm::film() != nullptr);
        if (auto f = outremondefilm::film()) {
            // Every line of it has its English: its title, its four captions, the title and the subtitle in the picture.
            std::vector<std::string> lignes = {f->title};
            int legendes = 0;
            for (const StoryShot& shot : f->shots) {
                if (!shot.text.empty()) {
                    lignes.push_back(shot.text);
                    ++legendes;
                }
                for (const StoryTitle& t : shot.titles) {
                    lignes.push_back(t.text);
                    lignes.push_back(t.subtitle);
                }
            }
            CHECK(f->shots.size() == 5 && legendes == 4 && lignes.size() == 7);
            CHECK(std::abs(story::duration(*f) - 31.0f) < 0.01f);
            i18n::setLanguage(Language::English);
            for (const std::string& l : lignes) CHECK(!l.empty() && i18n::tr(l) != l);
            i18n::setLanguage(Language::French);
        }
        auto listed = [&](bool forPlayer) -> std::optional<FilmEntry> {
            for (const FilmEntry& e : filmCatalog(g, forPlayer))
                if (e.id == "outremonde_seuil") return e;
            return std::nullopt;
        };
        CHECK(listed(false).has_value());  // administration: always
        for (const char* etat : {"", "skipped"}) {
            g.progression.outremondeTutorial = etat;
            CHECK(!listed(true).has_value());
        }
        g.progression.outremondeTutorial = "finished";
        const std::optional<FilmEntry> e = listed(true);
        CHECK(e.has_value());
        if (e) {
            CHECK(FileUtil::exists(Paths::assetsDir() / e->thumb));
            i18n::setLanguage(Language::English);
            CHECK(i18n::tr(e->kind) != e->kind);
            CHECK(i18n::tr(e->where) != e->where);
            i18n::setLanguage(Language::French);
            std::unique_ptr<Scene> s = makeFilmScene(g, *e);
            CHECK(s != nullptr);
        }
        g.progression.outremondeTutorial.clear();
    });
    // The film's files are the generator's, byte for byte (needs Python with numpy and Pillow; skipped without them).
    if (std::system("python3 -c \"import numpy, PIL\" > " COSMIC_NULL_DEVICE " 2>&1") != 0) {
        std::printf("  (python3 + numpy + Pillow absents : vérification du film de l'Outremonde sautée)\n");
        return;
    }
    // The pictures first (the world's rooms drawn in coupe.png and seve.png), then the film that places them: a world
    // that grew fails here, and BOTH are to be run again, in this order.
    const bool pictures = std::system("python3 tools/assetgen/environment/story_outremonde.py --check > " COSMIC_NULL_DEVICE " 2>&1") == 0;
    const bool film = std::system("python3 tools/levelgen/outremonde_film.py --check > " COSMIC_NULL_DEVICE " 2>&1") == 0;
    if (!pictures || !film)
        std::printf("  le film de l'Outremonde ne suit plus le monde (images %s, film %s) : relancer, dans cet ordre,\n"
                    "    python3 tools/assetgen/environment/story_outremonde.py\n    python3 tools/levelgen/outremonde_film.py\n"
                    "  puis tools/assets/asset_versions.py et code_refs.py\n",
                    pictures ? "à jour" : "DIFFÉRENTES", film ? "à jour" : "DIFFÉRENT");
    CHECK(pictures);
    CHECK(film);
    // The cards' sheet (rooms, slots of the bag) is its generator's too.
    CHECK(std::system("python3 tools/assetgen/outremonde_cartes.py --check > " COSMIC_NULL_DEVICE " 2>&1") == 0);
}

TEST_CASE("outremonde antichambre: the companion has no role there — none at work, no blow guarded, its row not in the pause; at work in the real visit") {
    std::error_code ec;
    std::filesystem::remove(Save::file(), ec);
    jeu([&](Application& app, GameServices& g) {
        g.companion.hatched = true;
        g.companion.shown = true;
        g.companion.species = "sylvanox";
        {
            Partie2 t{app, g};
            t.commencer();
            CHECK(t.game->outremondeEssai());
            CHECK(!t.game->outremondeCompanionAtWork());
            CHECK(!t.w().blowGuard);
            t.jouer(240);
            CHECK(!t.game->outremondeCompanionAtWork());
            // A treat of the bag is kept: nobody to eat it, nothing written.
            t.p().donner(t.w(), "friandise", 1);
            t.game->outremondeOrder(Commande::utiliser(outremonde::kSac, caseDe(t.p(), "friandise")).pack());
            CHECK(t.p().etat.sac.compte("friandise") == 1);
            CHECK(!octets().has_value());
        }
        while (app.topScene()) {
            app.popScene();
            app.runFrames(2);
        }
        // The same companion in the real visit: at work.
        std::unique_ptr<Scene> s = makeSeuil(g);
        GameScene* vraie = dynamic_cast<GameScene*>(s.get());
        CHECK(vraie != nullptr);
        app.pushScene(std::move(s));
        app.runFrames(30);
        CHECK(vraie && app.topScene() == vraie && vraie->outremondeCompanionAtWork());
    });
    std::filesystem::remove(Save::file(), ec);
}
