// L'Outremonde, voyager de balise en balise et la « Grande carte » (docs/OUTREMONDE_VOYAGE.md, lot 1): the rules
// (game/outremonde/Voyage.cpp) on a small world made here — a Seuil, two guarded regions, a region with no den —, the
// save's new keys, the screen (ui/screens/OutremondeCarte.cpp) in the real game loop.

#include "CosmicVersion.h"
#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/Entities.h"
#include "game/online/HttpTransport.h"
#include "game/online/OnlineService.h"
#include "game/outremonde/Base.h"
#include "game/outremonde/Commande.h"
#include "game/outremonde/Monde.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "saves/Settings.h"
#include "tests/TestFramework.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/OutremondeCarte.h"
#include "ui/screens/PauseMenu.h"
#include "ui/screens/PauseScene.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;
using outremonde::Commande;
using outremonde::Etat;
using outremonde::Layout;
using outremonde::Partie;
using outremonde::Save;
using outremonde::carte::cibleSuivante;
using outremonde::carte::Direction;

namespace voyage_essai {

constexpr float kDt = 1.0f / 120.0f;
constexpr int kSeuil = Partie::kVersSeuil;

constexpr const char* kSansSauvegarde = "Rien n'est enregistré pendant cette visite : le voyage est fermé.";
constexpr const char* kSansGardien = "Bats un premier gardien pour voyager.";
constexpr const char* kJamaisTouchee = "Tu n'as pas encore touché cette balise.";
constexpr const char* kRegionFermee = "Bats le gardien de cette région pour y voyager.";
constexpr const char* kSansAntre = "Le gardien de cette région n'est pas encore là.";
constexpr const char* kDuSeuil = "Vers cette balise, on ne part que du Seuil.";
constexpr const char* kDejaLa = "Tu y es déjà.";
constexpr const char* kCombat = "Pas en plein combat, ni dans l'antre d'un gardien.";
constexpr const char* kLoin = "Approche-toi d'une balise allumée, ou va au Seuil.";

ContentDatabase& content() {
    static ContentDatabase c;
    static bool loaded = false;
    if (!loaded) {
        c.reload();
        loaded = true;
    }
    return c;
}

LevelObject obj(const char* id, const char* type, Rect r, Json props = Json::object()) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = type == std::string("solid") ? "terrain" : "gameplay";
    o.rect = r;
    o.props = std::move(props);
    return o;
}

/// The world of these tests: a flat floor at y = 800, rooms 640 wide side by side, one more above.
///
///        | a3 |rc                           a3: above a1 (a ledge at y = 320); rc: a recoin in the empty cell beside it
///   s  | a1 | a2 | aA | b1 | b2 | bB | c1 | c2 | h
///   s: the Seuil (its own region, its own balise S0)      aA: the den of « racines » (one guardian, GA)
///   b*: « conduits », its den bB with TWO guardians (GB1, GB2)
///   c*: « sables », no den — and a boss outside any den (GX, in c2);  h: a hidden room of « sables », its balise H1
/// The balises, in the order of the file: S0, A1, A2, A3, B1, B2, C1, C2, H1 (the network: all but S0).
/// `vivants`: with the guardians as objects of the world played (the scene's tests); the rules' tests play without them.
LevelData monde() {
    LevelData l = LevelData::makeEmpty("test_voyage", "Test", "sylvanox");
    l.intro.steps.clear();
    l.bounds = {0, 0, 6400, 960};
    l.objects.clear();
    l.objects.push_back(obj("sol", "solid", {0, 800, 6400, 160}, Json{{"material", "ruin_stone"}}));
    l.objects.push_back(obj("corniche", "solid", {640, 320, 640, 16}, Json{{"material", "ruin_stone"}}));
    l.objects.push_back(obj("depart", "player_start", {188, 752, 24, 48}));
    const auto balise = [&](const char* id, float x, float sol = 800.0f) { l.objects.push_back(obj(id, "checkpoint", {x - 12.0f, sol - 48.0f, 24.0f, 48.0f})); };
    balise("S0", 400);
    balise("A1", 900);
    balise("A2", 1500);
    balise("A3", 900, 320);
    balise("B1", 2800);
    balise("B2", 3500);
    balise("C1", 4700);
    balise("C2", 5400);
    balise("H1", 6000);
    const auto gardien = [&](const char* id, float x) {
        l.objects.push_back(obj(id, "enemy", {x - 20.0f, 760.0f, 40.0f, 40.0f}, Json{{"enemy", "thornwarden"}, {"boss", true}, {"dormant", true}}));
    };
    gardien("GA", 2300);
    gardien("GB1", 4100);
    gardien("GB2", 4300);
    gardien("GX", 5600);
    Json regions = Json::array();
    const auto region = [&](const char* id, const char* name, const char* color) { regions.push_back(Json{{"id", id}, {"name", name}, {"color", color}}); };
    region("seuil", "Le Seuil", "#f2c36b");
    region("racines", "Les Racines suspendues", "#6fd58a");
    region("conduits", "Les Conduits", "#6fb0d5");
    region("sables", "Les Sables creux", "#d5b86f");
    Json rooms = Json::array();
    const auto room = [&](const char* id, const char* reg, const char* kind, float x, float y, float w = 640.0f, float h = 480.0f) {
        rooms.push_back(Json{{"id", id}, {"region", reg}, {"kind", kind}, {"rect", Json::array({x, y, w, h})}});
    };
    room("s", "seuil", "seuil", 0, 480);
    room("a1", "racines", "salle", 640, 480);
    room("a2", "racines", "sanctuaire", 1280, 480);
    room("aA", "racines", "gardien", 1920, 480);
    room("b1", "conduits", "salle", 2560, 480);
    room("b2", "conduits", "salle", 3200, 480);
    room("bB", "conduits", "gardien", 3840, 480);
    room("c1", "sables", "salle", 4480, 480);
    room("c2", "sables", "salle", 5120, 480);
    room("h", "sables", "cachee", 5760, 480);
    room("a3", "racines", "salle", 640, 0);
    room("recoin_80_24", "racines", "cachee", 1280, 400, 160, 80);
    l.metadata["outremonde"] = Json{{"regions", std::move(regions)}, {"rooms", std::move(rooms)}};
    return l;
}

/// The same world as it is played in the rules' tests: no creature in it (a guardian is beaten by its name in `taken`).
LevelData sansCreatures(LevelData l) {
    std::erase_if(l.objects, [](const LevelObject& o) { return o.type == "enemy"; });
    return l;
}

/// A visit of the world with its rules, as GameScene sets it up (outremondePrepare, outremondeStart): the network read
/// from the world as built, the arrival a travel asked for, the balise she arrives at lit.
struct Visite {
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    std::shared_ptr<Partie> p = std::make_shared<Partie>();
    Save save;  // what the scene would keep: `taken`, the checkpoint

    explicit Visite(const Save& s = {}, const LevelData& bati = monde(), std::optional<Vec2> ou = std::nullopt) : save(s) {
        res.init(nullptr, &audio);
        w = std::make_unique<GameWorld>(WorldServices{res, audio, content(), nullptr, 0.0f, 1.0f}, WorldMode::Play);
        CHECK(w->load(sansCreatures(bati)));
        w->setTraining(true);
        p->etat = Etat::fromJson(s.objets, 0);
        p->lireReseau(bati, Layout::of(bati), s);
        Vec2 depart{200.0f, 800.0f};  // the Seuil
        std::string allumee;
        if (!p->etat.auSeuil) {
            if (const Partie::Relais* r = p->arrivee()) {
                depart = r->pieds;
                save.balise = allumee = r->id;
            } else if (const LevelObject* cp = s.balise.empty() ? nullptr : bati.findObject(s.balise)) {
                depart = {cp->rect.center().x, cp->rect.bottom()};
                allumee = s.balise;
            }
        }
        if (ou) depart = *ou;
        w->startAt(depart);
        w->outremonde = p;
        p->demarrer(*w, 0);
        if (auto* cp = allumee.empty() ? nullptr : dynamic_cast<CheckpointEntity*>(w->entity(allumee))) cp->restoreKept(*w, Json{{"on", true}});
        step(2);
    }
    Player& nova() { return w->player(); }
    void step(int n = 1) {
        for (int i = 0; i < n; ++i) stepWorld(*w, InputFrame{}, kDt);
    }
    void aller(float x, float sol = 800.0f, int n = 6) {
        nova().teleportTo({x, sol});
        step(n);
    }
    void ordre(int rang) {
        InputFrame f;
        f.command = Commande::voyager(rang).surPlace().pack();
        stepWorld(*w, f, kDt);
    }
    int rang(const char* id) const { return p->rangDe(id); }
    void battre(std::initializer_list<const char*> gardiens) {
        for (const char* g : gardiens) save.taken.insert(g);
        p->lireGardiens(save.taken);
    }
    int dits(const std::string& text) const {
        const auto& m = w->messages();
        return static_cast<int>(std::count_if(m.begin(), m.end(), [&](const WorldMessage& x) { return x.text == text; }));
    }
    /// What the scene writes: the save of this visit as it stands.
    Save garder() const {
        Save s = save;
        s.objets = p->etat.toJson();
        s.balises = p->balises;
        s.balisesLues = true;
        if (p->suite() == Partie::Suite::Seuil) s.balise.clear();
        return Save::fromJson(s.toJson());  // through the file's own shape
    }
};

Save avec(std::initializer_list<const char*> gardiens, std::vector<std::string> balises = {}) {
    Save s;
    for (const char* g : gardiens) s.taken.insert(g);
    s.balises = std::move(balises);
    s.balisesLues = true;
    return s;
}

using Liste = std::vector<std::string>;

/// Every target is reached from every other with the arrows (the jumps make one strongly connected graph).
bool toutAtteint(const std::vector<Vec2>& points) {
    const int n = static_cast<int>(points.size());
    std::vector<std::vector<int>> vers(static_cast<size_t>(n)), depuis(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i)
        for (int d = 0; d < 4; ++d)
            if (const int j = cibleSuivante(points, i, static_cast<Direction>(d)); j >= 0) {
                vers[static_cast<size_t>(i)].push_back(j);
                depuis[static_cast<size_t>(j)].push_back(i);
            }
    const auto atteints = [&](const std::vector<std::vector<int>>& g) {
        std::vector<char> vu(static_cast<size_t>(n), 0);
        std::deque<int> file{0};
        vu[0] = 1;
        int compte = 1;
        while (!file.empty()) {
            const int a = file.front();
            file.pop_front();
            for (const int b : g[static_cast<size_t>(a)])
                if (!vu[static_cast<size_t>(b)]) vu[static_cast<size_t>(b)] = 1, ++compte, file.push_back(b);
        }
        return compte;
    };
    return n <= 1 || (atteints(vers) == n && atteints(depuis) == n);
}

/// A layout made with a fixed seed: `n` rooms among the cells of a square grid (their middles), `recoins` more targets low
/// against a wall of some of them.
std::vector<Vec2> disposition(uint32_t graine, int n, int cote, int recoins) {
    uint32_t etat = graine * 2654435761u + 12345u;
    const auto tirage = [&](uint32_t borne) {
        etat = etat * 1664525u + 1013904223u;
        return (etat >> 8) % borne;
    };
    std::vector<int> cases(static_cast<size_t>(cote * cote));
    for (size_t i = 0; i < cases.size(); ++i) cases[i] = static_cast<int>(i);
    for (size_t i = cases.size() - 1; i > 0; --i) std::swap(cases[i], cases[tirage(static_cast<uint32_t>(i + 1))]);
    cases.resize(static_cast<size_t>(n));
    std::vector<Vec2> out;
    for (const int c : cases) out.push_back({static_cast<float>(c % cote) * 1152.0f + 576.0f, static_cast<float>(c / cote) * 640.0f + 320.0f});
    for (int i = 0; i < recoins; ++i) {
        const int c = cases[static_cast<size_t>(i) * cases.size() / static_cast<size_t>(recoins)];
        out.push_back({static_cast<float>(c % cote) * 1152.0f + (tirage(2) ? 136.0f : 1016.0f), static_cast<float>(c / cote) * 640.0f + 592.0f});
    }
    return out;
}

// ------------------------------------------------------------------------------------------------ the real game loop

using outremonde::carte::Trace;

void touche(SDL_Scancode sc, SDL_Keycode k) {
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

void boutonManette(SDL_GamepadButton b) {
    SDL_Event down{};
    down.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    down.gbutton.button = static_cast<Uint8>(b);
    down.gbutton.down = true;
    SDL_PushEvent(&down);
    SDL_Event up = down;
    up.type = SDL_EVENT_GAMEPAD_BUTTON_UP;
    up.gbutton.down = false;
    SDL_PushEvent(&up);
}

void sourisVers(Vec2 p) {
    SDL_Event move{};
    move.type = SDL_EVENT_MOUSE_MOTION;
    move.motion.x = p.x;
    move.motion.y = p.y;
    move.motion.xrel = 2;
    SDL_PushEvent(&move);
}

void sourisBouton(Vec2 p, bool bas) {
    SDL_Event e{};
    e.type = bas ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    e.button.button = SDL_BUTTON_LEFT;
    e.button.down = bas;
    e.button.x = p.x;
    e.button.y = p.y;
    SDL_PushEvent(&e);
}

void molette(float y) {
    SDL_Event e{};
    e.type = SDL_EVENT_MOUSE_WHEEL;
    e.wheel.y = y;
    SDL_PushEvent(&e);
}

void oublier() {
    FileUtil::flushWrites();
    std::error_code ec;
    std::filesystem::remove(Save::file(), ec);
}
void ecrire(const Save& s) {
    CHECK(s.write());
    FileUtil::flushWrites();
}
Save relue() {
    FileUtil::flushWrites();
    return Save::load();
}

bool dedans(const Rect& r, const Rect& box, float tol = 0.5f) {
    return r.x >= box.x - tol && r.y >= box.y - tol && r.right() <= box.right() + tol && r.bottom() <= box.bottom() + tol;
}
bool dessus(const Rect& a, const Rect& b) { return a.x < b.right() - 0.5f && b.x < a.right() - 0.5f && a.y < b.bottom() - 0.5f && b.y < a.bottom() - 0.5f; }
/// What a text's letters cover: its box without the font's line spacing above and below.
Rect encre(const Rect& r) { return {r.x + 0.5f, r.y + r.h * 0.12f, std::max(0.0f, r.w - 1.0f), r.h * 0.76f}; }

bool pres(const GameWorld& w, Vec2 at) {
    const Vec2 p = w.player().feet();
    return std::abs(p.x - at.x) < 24.0f && std::abs(p.y - at.y) < 48.0f;
}

/// The titles on screen with these words.
int titres(GameWorld& w, const std::string& text, std::string* sous = nullptr) {
    int n = 0;
    for (const WorldMessage& m : w.messages())
        if (m.style == WorldMessage::Style::Title && m.text == text && m.age < m.duration) {
            ++n;
            if (sous) *sous = m.subtitle;
        }
    return n;
}

/// The world of these tests as the game plays it (its name is the Outremonde's).
LevelData mondeJoue() {
    LevelData l = monde();
    l.id = outremonde::kLevelId;
    return l;
}

/// A server that knows one administrator (2.212, le mode admin de la pause), and refuses the rest.
class ServeurAdmin final : public IHttpTransport {
public:
    HttpResponse perform(const HttpRequest& rq) override {
        const size_t api = rq.url.find("/api/");
        const std::string path = api == std::string::npos ? rq.url : rq.url.substr(api);
        if (path == "/api/v1/outremonde/comments" && rq.method == "POST") {  // 2.217: « Commenter cette salle »
            commentaires().push_back(Json::parse(rq.body, nullptr, false));
            return reply(201, {{"ok", true}, {"data", {{"id", static_cast<int>(commentaires().size())}}}, {"request_id", "t"}});
        }
        if (path == "/api/v1/auth/login")
            return reply(200, {{"ok", true},
                               {"data",
                                {{"player", {{"id", "00000000-0000-4000-8000-000000000001"}, {"username", "Nova"}, {"country_code", "FR"}, {"role", "admin"}}},
                                 {"session", {{"access_token", "access-token-000000000000000000"}, {"access_expires_at", "2099-01-01T00:00:00.000Z"},
                                              {"refresh_token", "refresh-token-00000000000000000"}, {"refresh_expires_at", "2099-02-01T00:00:00.000Z"}}}}},
                               {"request_id", "t"}});
        return reply(404, {{"ok", false}, {"error", {{"code", "NOT_FOUND"}, {"message", "NOT_FOUND"}}}, {"request_id", "t"}});
    }
    const char* name() const override { return "fake"; }
    /// The comments the admin mode sent, in order (their bodies).
    static std::vector<Json>& commentaires() {
        static std::vector<Json> v;
        return v;
    }

private:
    static HttpResponse reply(int status, const Json& body) {
        HttpResponse r;
        r.status = status;
        r.body = body.dump();
        r.headers["content-type"] = "application/json";
        return r;
    }
};

/// A headless game at `w` x `h` in `lang`, the texts drawn recorded.
struct Jeu {
    struct Dessin {
        std::string text;
        Rect box, clip;
        uint64_t index = 0;
    };
    Application app;
    std::unique_ptr<GameServices> g;
    std::vector<Dessin> dessins;

    Jeu(int w, int h, Language lang = Language::French) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        AppConfig cfg;
        cfg.headless = true;
        cfg.width = w;
        cfg.height = h;
        cfg.vsync = false;
        CHECK(app.init(cfg));
        app.headlessDt = 1.0f / 30.0f;
        g = std::make_unique<GameServices>(app);
        g->loadAll();
        app.onSceneRender = [this](bool covered) { g->ui.sceneInput = !covered; };
        g->progression.tutorial = "finished";
        g->settings.gameplay.attractTrailer = false;
        g->progression.asterionFilmSeen = true;
        g->settings.language = i18n::code(lang);
        g->applySettings();
        TextRenderer& t = app.text();
        t.setListener([this, &t](std::string_view s, const Rect& box, const Rect& clip) {
            if (dessins.size() > 20000) dessins.erase(dessins.begin(), dessins.begin() + 10000);
            dessins.push_back({std::string(s), box, clip, t.drawCount()});
        });
    }
    ~Jeu() {
        sortir();
        g->settings.language = i18n::code(Language::French);  // the next tests start in French, whatever stopped here
        g->saveSettings();
        app.text().setListener(nullptr);
        g->online.shutdown();
        app.shutdown();
        app.onSceneRender = nullptr;
        i18n::setLanguage(Language::French);
    }
    void sortir() {
        while (app.topScene()) {
            app.popScene();
            app.runFrames(2);
        }
        FileUtil::flushWrites();
    }
    /// The visit on top of the stack (made again after a travel), null when another scene is.
    GameScene* visite() { return dynamic_cast<GameScene*>(app.topScene()); }
    GameScene* entrer(PlayOptions opt = {}, const LevelData& l = mondeJoue()) {
        opt.level = l;
        opt.outremonde = true;
        app.pushScene(makeGameScene(*g, outremonde::kLevelId, std::move(opt)));
        app.runFrames(20);
        GameScene* game = visite();
        CHECK(game && game->world() && game->outremondePartie());
        return game;
    }
    void appuyer(SDL_Scancode sc, SDL_Keycode k, int images = 3) {
        touche(sc, k);
        app.runFrames(images);
    }
    void manette(SDL_GamepadButton b, int images = 3) {
        boutonManette(b);
        app.runFrames(images);
    }
    void clic(Vec2 p, int images = 3) {
        sourisVers(p);
        sourisBouton(p, true);
        sourisBouton(p, false);
        app.runFrames(images);
    }
    /// The pause over the visit, on its tab « Carte ».
    bool pause() {
        GameScene* game = visite();
        if (!game) return false;
        app.pushScene(std::make_unique<PauseScene>(*g, *game));
        app.runFrames(3);
        appuyer(SDL_SCANCODE_E, SDLK_E);
        app.runFrames(12);
        return PauseMenu::drawnLast() && PauseMenu::drawnLast()->tab() == 1 && app.sceneCount() == 2;
    }
    /// The large map over the pause (the row chosen), its first key read.
    bool carte() {
        if (!pause() || !g->ui.navigable("pause/grandecarte")) return false;
        g->ui.setFocus("pause/grandecarte");
        appuyer(SDL_SCANCODE_RETURN, SDLK_RETURN);
        app.runFrames(8);
        return ouverte();
    }
    bool ouverte() { return app.sceneCount() == 3; }
    /// Logged in as an administrator (a fake server).
    bool admin() {
        g->online.shutdown();
        const std::filesystem::path dir =
            std::filesystem::temp_directory_path() / ("cosmic_om_admin_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        g->online.init(OnlineSettings{}, "http://127.0.0.1:9", std::make_unique<ServeurAdmin>(), dir);
        bool done = false;
        g->online.login("Nova", "good password", true, [&](const ApiResult&) { done = true; });
        for (int i = 0; i < 300 && !(done && g->online.isAdmin()); ++i) {
            g->online.update(0.02f);
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return g->online.isAdmin();
    }
    std::vector<Dessin> entre(uint64_t de, uint64_t a) const {
        std::vector<Dessin> out;
        for (const Dessin& d : dessins)
            if (d.index > de && d.index <= a) out.push_back(d);
        return out;
    }
    std::vector<Dessin> textesPause() const {
        const PauseMenu* m = PauseMenu::drawnLast();
        return m ? entre(m->textRange().first, m->textRange().second) : std::vector<Dessin>{};
    }
    std::vector<Dessin> textesCarte() const { return entre(outremonde::carte::trace().texteDe, outremonde::carte::trace().texteA); }
    bool dit(const std::vector<Dessin>& textes, const std::string& mots) const {
        return std::any_of(textes.begin(), textes.end(), [&](const Dessin& d) { return d.text == mots; });
    }
};

/// The large map drawn last: its parts apart, every text whole, inside the window and its part, none over another; the
/// signs of a room inside it, none over another.
int verifierCarte(Jeu& jeu, const std::string& quoi, std::set<std::string>* montres = nullptr) {
    const Trace& t = outremonde::carte::trace();
    const float W = jeu.g->ui.screenW(), H = jeu.g->ui.screenH();
    int soucis = 0;
    auto rate = [&](const std::string& pourquoi) {
        if (++soucis <= 8) std::fprintf(stderr, "  grande carte %s, %.0fx%.0f (%s) : %s\n", quoi.c_str(), W, H, i18n::code(i18n::language()), pourquoi.c_str());
    };
    const std::pair<const char*, Rect> parts[] = {{"titre", t.titre}, {"onglet", t.onglet}, {"pied", t.pied}, {"panneau", t.panneau}, {"plan", t.plan}};
    for (size_t i = 0; i < std::size(parts); ++i) {
        if (parts[i].second.w <= 0.0f || parts[i].second.h <= 0.0f) rate(std::string(parts[i].first) + " vide");
        if (!dedans(parts[i].second, {0, 0, W, H})) rate(std::string(parts[i].first) + " hors de la fenêtre");
        for (size_t k = i + 1; k < std::size(parts); ++k)
            if (dessus(parts[i].second, parts[k].second)) rate(std::string(parts[i].first) + " sur " + parts[k].first);
    }
    if (!dedans(t.bouton, t.panneau) || !dedans(t.fermer, t.panneau) || dessus(t.bouton, t.fermer)) rate("les boutons du panneau");
    if (t.aides < 2) rate("moins de deux aides au pied");  // « Voyager » and « Fermer » at least
    const std::vector<Jeu::Dessin> textes = jeu.textesCarte();
    if (textes.empty()) rate("aucun texte");
    std::vector<Rect> boites;
    for (const Jeu::Dessin& d : textes) {
        if (montres) montres->insert(d.text);
        Rect b = encre(d.box);
        if (!d.clip.empty()) b = d.clip.intersects(b) ? d.clip.intersection(b) : Rect{};
        if (d.text.find("…") != std::string::npos) rate("« " + d.text + " » coupé");
        if (!dedans(b, {0, 0, W, H})) rate("« " + d.text + " » hors de la fenêtre");
        if (!dedans(b, t.titre, 1.0f) && !dedans(b, t.onglet, 1.0f) && !dedans(b, t.pied, 1.0f) && !dedans(b, t.panneau, 1.0f))
            rate("« " + d.text + " » hors de sa partie");
        if (dessus(b, t.bouton) && !dedans(b, t.bouton, 1.0f)) rate("« " + d.text + " » déborde du bouton");
        if (dessus(b, t.fermer) && !dedans(b, t.fermer, 1.0f)) rate("« " + d.text + " » déborde de « Fermer »");
        boites.push_back(b);
    }
    for (size_t i = 0; i < boites.size(); ++i)
        for (size_t k = i + 1; k < boites.size(); ++k)
            if (dessus(boites[i], boites[k])) rate("« " + textes[i].text + " » sur « " + textes[k].text + " »");
    for (size_t i = 0; i < t.signes.size(); ++i) {
        const auto salle = std::find_if(t.salles.begin(), t.salles.end(), [&](const Trace::Salle& s) { return s.salle == t.signes[i].salle; });
        if (salle == t.salles.end() || !dedans(t.signes[i].r, salle->r, 1.0f)) rate("un signe hors de sa salle");
        for (size_t k = i + 1; k < t.signes.size(); ++k)
            if (t.signes[i].salle == t.signes[k].salle && dessus(t.signes[i].r, t.signes[k].r)) rate("deux signes l'un sur l'autre");
    }
    CHECK(soucis == 0);
    return soucis;
}

/// A point of the plan a click aims this room at (the rooms drawn last), none when it is not in the frame.
std::optional<Vec2> pointDe(const Trace& t, int salle) {
    for (const Trace::Salle& s : t.salles) {
        if (s.salle != salle) continue;
        for (const float fy : {0.5f, 0.25f, 0.75f})
            for (const float fx : {0.5f, 0.25f, 0.75f}) {
                const Vec2 p{s.r.x + s.r.w * fx, s.r.y + s.r.h * fy};
                if (t.plan.contains(p) && outremonde::carte::salleSous(t, p) == salle) return p;
            }
    }
    return std::nullopt;
}

int salleNommee(const Layout& l, const std::string& id) {
    for (size_t i = 0; i < l.rooms.size(); ++i)
        if (l.rooms[i].id == id) return static_cast<int>(i);
    return -1;
}

}  // namespace voyage_essai

using namespace voyage_essai;

TEST_CASE("voyage 1 : une ancienne sauvegarde") {
    const LevelData bati = monde();
    const Layout lay = Layout::of(bati);
    {  // 2.191 to 2.197: no key « balises » — those of the rooms entered, the checkpoint last
        const Save s = Save::fromJson(Json{{"version", 1}, {"visited", {"s", "a1", "a2", "b1"}}, {"checkpoint", "A1"}});
        CHECK(!s.balisesLues);
        Partie p;
        p.lireReseau(bati, lay, s);
        CHECK(p.balises == Liste({"A2", "B1", "A1"}));
        // Written from then on: the count is not made twice.
        Save garde = s;
        garde.balises = p.balises;
        garde.balisesLues = true;
        const Save relue = Save::fromJson(garde.toJson());
        CHECK(relue.balisesLues && relue.balises == p.balises);
    }
    {  // the key there, empty (the game went through a 2.197 after this version): the checkpoint alone
        const Save s = Save::fromJson(Json{{"version", 1}, {"visited", {"s", "a1", "a2"}}, {"checkpoint", "A2"}, {"balises", Json::array()}});
        CHECK(s.balisesLues);
        Partie p;
        p.lireReseau(bati, lay, s);
        CHECK(p.balises == Liste({"A2"}));
    }
    {  // the Seuil's balise is no balise of the network; a save never read keeps no key
        const Save s = Save::fromJson(Json{{"version", 1}, {"visited", {"s"}}, {"checkpoint", "S0"}});
        Partie p;
        p.lireReseau(bati, lay, s);
        CHECK(p.balises.empty());
        CHECK(!s.toJson().contains("balises"));
    }
    {  // names the world no longer knows: kept in their place, never offered
        const Save s = Save::fromJson(Json{{"version", 1}, {"taken", {"GA"}}, {"balises", {"fantome", "A1", "ailleurs"}}});
        Partie p;
        p.lireReseau(bati, lay, s);
        CHECK(p.balises == Liste({"fantome", "A1", "ailleurs"}));
        CHECK(p.rangDe("fantome") < 0 && p.rangDe("ailleurs") < 0);
        CHECK(p.touchee(p.rangDe("A1")));
        CHECK(p.derniereDeSaRegion(p.rangDe("A1")));  // a name with no region is after it: it does not count
        p.noterBalise("A2");
        p.noterBalise("fantome");  // not of the network: nothing
        p.noterBalise("S0");
        CHECK(p.balises == Liste({"fantome", "A1", "ailleurs", "A2"}));
    }
    {  // a hostile file: bounds, kinds, doubles
        Json noms = Json::array();
        for (int i = 0; i < 6000; ++i) noms.push_back("b" + std::to_string(i));
        noms.push_back(42);
        noms.push_back(std::string(65, 'x'));
        noms.push_back("");
        noms.push_back(nullptr);
        const Save s = Save::fromJson(Json{{"version", 1}, {"balises", noms}, {"annonces", {"voyage:racines", 7, std::string(65, 'y')}}});
        CHECK(s.balises.size() == 4096);
        CHECK(s.balises.front() == "b1904" && s.balises.back() == "b5999");  // the last ones, in their order
        CHECK(s.annonces == std::set<std::string>({"voyage:racines"}));
        const Save d = Save::fromJson(Json{{"version", 1}, {"balises", {"A1", "A2", "A1", "A2", "A1"}}});
        CHECK(d.balises == Liste({"A2", "A1"}));  // a name written twice keeps its last place
        Json tasses = Json::array({"vieux"});  // 4095 names, then each of them again: the one before them still fits
        for (int k = 0; k < 2; ++k)
            for (int i = 0; i < 4095; ++i) tasses.push_back("c" + std::to_string(i));
        const Save t = Save::fromJson(Json{{"version", 1}, {"balises", tasses}});
        CHECK(t.balises.size() == 4096 && t.balises.front() == "vieux" && t.balises.back() == "c4094");
        const Save pasListe = Save::fromJson(Json{{"version", 1}, {"balises", "A1"}, {"annonces", 3}});
        CHECK(!pasListe.balisesLues && pasListe.balises.empty() && pasListe.annonces.empty());
        // The mark of a travel: a text of 1 to 64 characters, nothing else.
        CHECK(Etat::fromJson(Json{{"voyage", "A1"}}, 0).voyage == "A1");
        CHECK(Etat::fromJson(Json{{"voyage", 12}}, 0).voyage.empty());
        CHECK(Etat::fromJson(Json{{"voyage", std::string(65, 'z')}}, 0).voyage.empty());
        CHECK(Etat::fromJson(Json{{"voyage", ""}}, 0).voyage.empty());
        CHECK(!Etat{}.toJson().contains("voyage"));
    }
    {  // there and back, the same; the keys at the first level of the file, where a 2.197 keeps what it does not know
        Save s;
        s.balises = {"A1", "inconnue", "B2"};
        s.balisesLues = true;
        s.annonces = {"voyage:racines", "voyage:conduits"};
        Etat e;
        e.voyage = "B2";
        s.objets = e.toJson();
        const Json j = s.toJson();
        CHECK(j["balises"] == Json({"A1", "inconnue", "B2"}));
        CHECK(j["annonces"].size() == 2);
        CHECK(j["objets"]["voyage"] == "B2");
        CHECK(j["version"] == 1);
        const Save r = Save::fromJson(j);
        CHECK(r.balises == s.balises && r.annonces == s.annonces && r.balisesLues);
        CHECK(Etat::fromJson(r.objets, 0).voyage == "B2");
        CHECK(r.toJson() == j);
    }
}

TEST_CASE("voyage 2 : région par région") {
    const LevelData bati = monde();
    const Layout lay = Layout::of(bati);
    const Liste toutes{"A1", "A2", "A3", "B1", "B2", "C1", "C2", "H1"};
    Partie p;
    p.lireReseau(bati, lay, avec({}, toutes));
    CHECK(p.reseau().size() == 8);  // the Seuil's own balise is not of the network
    CHECK(p.rangDe("S0") < 0 && p.rangDe("A1") == 0 && p.rangDe("H1") == 7);
    CHECK(p.antres().size() == 2);
    CHECK(p.regionSeuil() == "seuil");
    // Nothing without a guardian, every balise touched.
    CHECK(!p.voyageGagne());
    CHECK(p.plafondCoeurs() == outremonde::kCoeursMax);
    for (const char* r : {"seuil", "racines", "conduits", "sables", "", "ailleurs"}) CHECK(!p.regionOuverte(r));
    for (int rang = 0; rang < 8; ++rang) CHECK(p.refusDestination(rang, true) == kSansGardien);
    CHECK(p.refusDestination(kSeuil, false) == kSansGardien);
    // The first one opens its region and the Seuil's: neither the other guarded region nor the one with no den.
    p.lireGardiens({"GA"});
    CHECK(p.voyageGagne());
    CHECK(p.regionOuverte("racines") && p.regionOuverte("seuil"));
    CHECK(!p.regionOuverte("conduits") && !p.regionOuverte("sables"));
    CHECK(p.regionAntre("conduits") && !p.regionAntre("sables") && !p.regionAntre("seuil"));
    for (const char* b : {"A1", "A2", "A3"}) CHECK(p.refusDestination(p.rangDe(b), false).empty());
    CHECK(p.refusDestination(kSeuil, false).empty());
    CHECK(p.refusDestination(p.rangDe("B1"), true) == kRegionFermee);
    CHECK(p.refusDestination(p.rangDe("C1"), true) == kSansAntre);
    // 2.24x: a teleporter on the plot of the base: every balise touched in a closed region, from the Seuil only.
    {
        CHECK(!p.teleporteur());
        p.base = std::make_shared<outremonde::Base>(p);
        CHECK(!p.teleporteur());  // a base with nothing on it
        p.base->etat.meubles.push_back({"telep", 0, 0, outremonde::Conteneur(0)});
        CHECK(p.teleporteur());
        CHECK(p.refusDestination(p.rangDe("B1"), true).empty());
        CHECK(p.refusDestination(p.rangDe("C1"), true).empty());
        CHECK(p.refusDestination(p.rangDe("B1"), false) == "Vers cette balise, on ne part que du Seuil, par le téléporteur de ta base.");
        CHECK(p.joignable(p.rangDe("B1")) && p.joignable(p.rangDe("A1")));
        p.base->etat.meubles.clear();
        CHECK(p.refusDestination(p.rangDe("B1"), true) == kRegionFermee);
        CHECK(!p.joignable(p.rangDe("B1")));
        p.base.reset();
    }
    // A den with two guardians: both.
    CHECK(p.plafondCoeurs() == outremonde::kCoeursMax + outremonde::kCoeursParAntre);  // 2.203: a den, five hearts more
    p.lireGardiens({"GA", "GB1", "GB2"});
    CHECK(p.plafondCoeurs() == outremonde::kCoeursMax + 2 * outremonde::kCoeursParAntre);
    p.lireGardiens({"GB1"});
    CHECK(p.plafondCoeurs() == outremonde::kCoeursMax);  // one guardian of two: nothing
    CHECK(!p.voyageGagne() && !p.regionOuverte("conduits"));
    p.lireGardiens({"GB2", "GB1"});
    CHECK(p.voyageGagne() && p.regionOuverte("conduits") && p.regionOuverte("seuil") && !p.regionOuverte("racines"));
    // A boss outside a den opens nothing.
    p.lireGardiens({"GX"});
    CHECK(!p.voyageGagne() && !p.regionOuverte("sables"));
    CHECK(p.plafondCoeurs() == outremonde::kCoeursMax);  // a boss outside a den: nothing either
    // The same answer during the visit (lireGardiens as the guardian falls) and at the next one (the save read).
    Partie q;
    q.lireReseau(bati, lay, avec({"GA", "GX"}, toutes));
    p.lireGardiens({"GA", "GX"});
    for (const char* r : {"seuil", "racines", "conduits", "sables"}) CHECK(p.regionOuverte(r) == q.regionOuverte(r));
    for (int rang = 0; rang < 8; ++rang)
        for (const bool duSeuil : {false, true}) CHECK(p.refusDestination(rang, duSeuil) == q.refusDestination(rang, duSeuil));
}

TEST_CASE("voyage 3 : chaque refus") {
    /// The order is refused with `message`: said once, nothing of the visit changed.
    const auto refuse = [](Visite& v, int rang, const char* message) {
        const Etat avant = v.p->etat;
        const Liste balises = v.p->balises;
        CHECK(v.p->refusVoyage(*v.w, rang) == message);
        v.ordre(rang);
        CHECK(v.dits(message) == 1);
        CHECK(v.p->etat == avant);
        CHECK(v.p->balises == balises);
        CHECK(v.p->suite() == Partie::Suite::Aucune);
        if (v.dits(message) != 1) std::printf("  attendu : %s\n", message);
    };
    {  // nothing is saved during this visit
        Save s = avec({"GA"}, {"A1", "A2"});
        s.newer = true;
        Visite v(s);
        refuse(v, v.rang("A1"), kSansSauvegarde);
        refuse(v, kSeuil, kSansSauvegarde);
    }
    {  // no guardian beaten
        Visite v(avec({}, {"A1", "A2"}));
        v.aller(900);
        refuse(v, v.rang("A2"), kSansGardien);
        refuse(v, kSeuil, kSansGardien);
    }
    {
        Visite v(avec({"GA"}, {"A2", "B1", "B2", "C1", "C2"}));
        v.aller(1500);  // at A2, lit by her touch
        CHECK(v.p->presBalise(*v.w));
        refuse(v, v.rang("A1"), kJamaisTouchee);
        refuse(v, v.rang("B1"), kRegionFermee);  // a closed region, not its last balise
        refuse(v, v.rang("C1"), kSansAntre);
        refuse(v, v.rang("B2"), kDuSeuil);       // its last one: from the Seuil only
        refuse(v, v.rang("C2"), kDuSeuil);
        refuse(v, v.rang("A2"), kDejaLa);
        // Far from any balise, outside the Seuil.
        v.aller(1300);
        CHECK(!v.p->presBalise(*v.w));
        refuse(v, kSeuil, kLoin);
        // In a den, its guardian beaten or not.
        v.aller(2100);
        refuse(v, kSeuil, kCombat);
        // At the Seuil: already there.
        v.aller(200);
        refuse(v, kSeuil, kDejaLa);
        // A guardian engaged, anywhere.
        v.aller(1500);
        Enemy* g = v.w->spawnEnemy("thornwarden", {1700.0f, 800.0f}, false, "essai_gardien");
        CHECK(g != nullptr);
        v.step();
        if (g) v.w->startBoss(*g);
        CHECK(v.w->activeBoss() != nullptr);
        refuse(v, kSeuil, kCombat);
    }
    {  // an ambush
        LevelData l = monde();
        l.objects.push_back(obj("mite", "enemy", {1000, 790, 14, 10}, Json{{"enemy", "glowmite"}, {"dormant", true}, {"patrol", 32}}));
        l.objects.push_back(obj("zone", "combat_zone", {800, 560, 400, 240}, Json{{"waves", "mite"}, {"lockCamera", false}, {"announce", false}}));
        Save s = avec({"GA"}, {"A1", "A2"});
        ResourceManager res;
        AudioSystem audio;
        res.init(nullptr, &audio);
        GameWorld w(WorldServices{res, audio, content(), nullptr, 0.0f, 1.0f}, WorldMode::Play);
        CHECK(w.load(l));
        w.setTraining(true);
        auto p = std::make_shared<Partie>();
        p->lireReseau(l, Layout::of(l), s);
        w.startAt({900.0f, 800.0f});
        w.outremonde = p;
        p->demarrer(w, 0);
        for (int i = 0; i < 30; ++i) stepWorld(w, InputFrame{}, kDt);
        CHECK(w.activeAmbush() != nullptr);
        CHECK(p->refusVoyage(w, kSeuil) == kCombat);
    }
    {  // a rank outside the list, Nova fallen, a departure already asked: nothing, no message
        Visite v(avec({"GA"}, {"A1", "A2"}));
        v.aller(900);
        const int avis = v.p->avisCompte();
        v.ordre(65534);
        v.ordre(8);
        CHECK(v.p->avisCompte() == avis && v.p->suite() == Partie::Suite::Aucune && v.p->etat.voyage.empty());
        v.ordre(v.rang("A2"));  // accepted
        CHECK(v.p->suite() == Partie::Suite::Retour && v.p->etat.voyage == "A2");
        const Etat parti = v.p->etat;
        v.ordre(kSeuil);        // a departure is already asked
        CHECK(v.p->etat == parti && v.p->avisCompte() == avis);
        Visite m(avec({"GA"}, {"A1", "A2"}));
        m.aller(900);
        m.nova().kill(*m.w);
        const Etat tombee = m.p->etat;
        m.ordre(m.rang("A2"));
        CHECK(m.p->etat.voyage.empty() && m.p->etat.auSeuil == tombee.auSeuil);
    }
}

TEST_CASE("voyage 4 : revenir d'où l'on part") {
    {  // (1) a closed region: A, then B touched, back to A still lit; leaving from A makes A the way back
        Visite v(avec({"GA"}));
        v.aller(2800);  // B1
        v.aller(3500);  // B2
        CHECK(v.p->balises == Liste({"B1", "B2"}));
        v.aller(2800);  // B1 again: lit already, touched no more
        CHECK(v.p->balises == Liste({"B1", "B2"}));
        v.ordre(kSeuil);
        CHECK(v.p->suite() == Partie::Suite::Retour && v.p->etat.auSeuil && v.p->etat.annonce == 0);
        CHECK(v.p->balises == Liste({"B2", "B1"}));
        Visite s(v.garder());
        CHECK(s.p->dansSeuil(*s.w));
        CHECK(!s.p->etat.auSeuil);
        CHECK(s.p->refusVoyage(*s.w, s.rang("B1")).empty());
        CHECK(s.p->refusVoyage(*s.w, s.rang("B2")) == kRegionFermee);
        // (5) … and from the Seuil only: from a balise of the open region, refused.
        s.aller(900);
        CHECK(s.p->refusVoyage(*s.w, s.rang("B1")) == kDuSeuil);
        // Back at the Seuil, the travel there.
        s.aller(200);
        s.ordre(s.rang("B1"));
        CHECK(s.p->suite() == Partie::Suite::Retour && s.p->etat.voyage == "B1");
        Visite la(s.garder());
        CHECK(std::abs(la.nova().feet().x - 2800.0f) < 4.0f);
        CHECK(la.p->etat.voyage.empty());  // the mark is used up
        CHECK(la.save.balise == "B1");     // … and her fall brings her back here
        CHECK(la.p->presBalise(*la.w));    // lit on arrival
    }
    {  // (2) arrived by a travel at D (B2), another one (B1) touched after it; leaving from D: the way back is D
        Save depart = avec({"GA"}, {"B1", "B2"});
        Etat e;
        e.voyage = "B2";
        depart.objets = e.toJson();
        Visite v(depart);
        CHECK(std::abs(v.nova().feet().x - 3500.0f) < 4.0f);
        v.aller(2800);  // B1, touched after
        CHECK(v.p->balises.back() == "B1");
        v.aller(3500);  // back to D, lit by her arrival
        CHECK(v.p->balises.back() == "B1");
        v.ordre(kSeuil);
        CHECK(v.p->suite() == Partie::Suite::Retour);
        CHECK(v.p->balises.back() == "B2");
        Visite s(v.garder());
        CHECK(s.p->refusVoyage(*s.w, s.rang("B2")).empty());
        CHECK(s.p->refusVoyage(*s.w, s.rang("B1")) == kRegionFermee);
    }
    {  // (3) an open region: arrived by a travel at X (A2), then the Seuil: X is the last one she stood at
        Save depart = avec({"GA"}, {"A2", "A1"});
        Etat e;
        e.voyage = "A2";
        depart.objets = e.toJson();
        Visite v(depart);
        CHECK(v.p->balises == Liste({"A1", "A2"}));
        v.ordre(kSeuil);
        Visite s(v.garder());
        CHECK(s.p->balises.back() == "A2");
        // (4) the Seuil's own balise and the walk to the shop change nothing.
        s.aller(400);  // S0, touched: every heart back, and that is all
        CHECK(s.w->checkpointId() == "S0");
        s.aller(600);
        CHECK(s.p->balises == Liste({"A1", "A2"}));
        CHECK(s.p->refusVoyage(*s.w, s.rang("A2")).empty());
    }
    {  // (6) the last life lost: the balises touched stay, the way back too
        Save depart = avec({"GA"}, {"B2", "B1"});
        Etat e;
        e.vies = 1;
        depart.objets = e.toJson();
        depart.balise = "B1";
        Visite v(depart);
        v.nova().kill(*v.w);
        v.step(4);
        CHECK(v.p->suite() == Partie::Suite::Seuil);
        const Save apres = v.garder();
        CHECK(apres.balise.empty());
        CHECK(apres.balises == Liste({"B2", "B1"}));
        Visite s(apres);
        CHECK(s.p->dansSeuil(*s.w));
        CHECK(s.p->refusVoyage(*s.w, s.rang("B1")).empty());
    }
}

TEST_CASE("voyage 5 : deux régions fermées entamées") {
    Visite v(avec({"GA"}, {"B1", "C2", "B2", "C1", "A1"}));
    CHECK(v.p->dansSeuil(*v.w));
    // From the Seuil: both ways back, one balise in each.
    CHECK(v.p->refusVoyage(*v.w, v.rang("B2")).empty());
    CHECK(v.p->refusVoyage(*v.w, v.rang("C1")).empty());
    CHECK(v.p->refusVoyage(*v.w, v.rang("B1")) == kRegionFermee);
    CHECK(v.p->refusVoyage(*v.w, v.rang("C2")) == kSansAntre);
    CHECK(v.p->refusVoyage(*v.w, v.rang("A1")).empty());
    // Going to one leaves the other's as it was.
    v.ordre(v.rang("C1"));
    Visite c(v.garder());
    CHECK(std::abs(c.nova().feet().x - 4700.0f) < 4.0f);
    c.ordre(kSeuil);
    Visite s(c.garder());
    CHECK(s.p->refusVoyage(*s.w, s.rang("B2")).empty());
    CHECK(s.p->refusVoyage(*s.w, s.rang("C1")).empty());
    CHECK(s.p->refusVoyage(*s.w, s.rang("C2")) == kSansAntre);
}

TEST_CASE("voyage 6 : mêmes entrées, même visite") {
    struct Fin {
        Json etat;
        Liste balises;
        Partie::Suite suite;
        uint64_t empreinte;
    };
    const auto jouer = [] {
        Visite v(avec({"GA"}, {"A2"}));
        v.aller(900, 800.0f, 20);
        InputFrame marche;
        marche.moveX = 127;
        for (int i = 0; i < 40; ++i) stepWorld(*v.w, marche, kDt);
        v.ordre(v.rang("B1"));  // refused
        v.aller(900, 800.0f, 3);
        v.ordre(v.rang("A2"));  // accepted
        v.step(5);
        return Fin{v.p->etat.toJson(), v.p->balises, v.p->suite(), simulationStateHash(*v.w)};
    };
    const Fin a = jouer(), b = jouer();
    CHECK(a.suite == Partie::Suite::Retour && a.etat["voyage"] == "A2");
    CHECK(a.etat == b.etat);
    CHECK(a.balises == b.balises && a.balises == Liste({"A2", "A1"}));
    CHECK(a.suite == b.suite);
    CHECK(a.empreinte == b.empreinte);  // (the digest does not see Etat: the three lines above do)
}

TEST_CASE("voyage 9 : le monde livré") {
    const std::optional<LevelData> level = outremonde::loadLevel();
    CHECK(level.has_value());
    if (!level) return;
    const Layout lay = Layout::of(*level);
    Partie p;
    p.lireReseau(*level, lay, Save{});
    // Every region but the Seuil's has its den.
    for (const outremonde::Region& r : lay.regions) CHECK(r.id == p.regionSeuil() || p.regionAntre(r.id));
    CHECK(p.regionSeuil() == "seuil");
    // The den of the Racines has one guardian: one more would close the region again for those who beat her.
    int racines = 0;
    for (const Partie::Antre& a : p.antres())
        if (a.region == "racines") {
            ++racines;
            CHECK(a.gardiens == Liste({"gardien_1888_4448"}));
        }
    CHECK(racines == 1);
    // No balise in a den, one at most in a room, none of the network in the Seuil.
    std::set<int> salles;
    for (const Partie::Relais& r : p.reseau()) {
        CHECK(r.salle >= 0);
        if (r.salle < 0) continue;
        const outremonde::Room& room = lay.rooms[static_cast<size_t>(r.salle)];
        CHECK(room.kind != "gardien" && room.kind != "seuil");
        CHECK(salles.insert(r.salle).second);
        CHECK(room.region == r.region);
    }
    CHECK(p.reseau().size() == 120);  // 2.207.0: 582 rooms, 8 balises more
    // Her guardian beaten: the whole network of today, and the Seuil.
    p.lireGardiens({"gardien_1888_4448"});
    CHECK(p.voyageGagne() && p.regionOuverte("racines") && p.regionOuverte("seuil"));
}

TEST_CASE("grande carte 4 : toute cible s'atteint aux flèches") {
    // The function alone, no world played. A lone target, two targets.
    CHECK(cibleSuivante({}, 0, Direction::Droite) == -1);
    CHECK(cibleSuivante({{0, 0}}, 0, Direction::Droite) == -1);
    const std::vector<Vec2> deux{{0, 0}, {100, 10}};
    CHECK(cibleSuivante(deux, 0, Direction::Droite) == 1 && cibleSuivante(deux, 0, Direction::Gauche) == -1);
    CHECK(cibleSuivante(deux, 1, Direction::Gauche) == 0);
    CHECK(cibleSuivante(deux, 0, Direction::Bas) == 1);  // outside the cone, in the half-plane: still reached
    // In the cone first: the target straight ahead wins over a nearer one far aside.
    const std::vector<Vec2> trois{{0, 0}, {300, 0}, {40, 200}};
    CHECK(cibleSuivante(trois, 0, Direction::Droite) == 1);
    CHECK(cibleSuivante(trois, 0, Direction::Bas) == 2);
    // The world delivered: its balises and the Seuil, then its 618 rooms (2.249.0: hidden rooms up to 60 a region; 601 until 2.248.0, 582 until 2.243.0).
    const std::optional<LevelData> level = outremonde::loadLevel();
    CHECK(level.has_value());
    if (level) {
        const Layout lay = Layout::of(*level);
        Partie p;
        p.lireReseau(*level, lay, Save{});
        std::vector<Vec2> balises, salles;
        for (const Partie::Relais& r : p.reseau()) balises.push_back(r.pieds);
        for (const outremonde::Room& r : lay.rooms) {
            salles.push_back(r.rect.center());
            if (r.kind == "seuil") balises.push_back(r.rect.center());
        }
        CHECK(balises.size() == 121 && salles.size() == 618);
        CHECK(toutAtteint(balises));
        CHECK(toutAtteint(salles));
    }
    // Layouts made with a fixed seed: 66 balises; 400 rooms and 40 recoins; 800 targets.
    int manques = 0;
    for (uint32_t g = 1; g <= 60; ++g) manques += !toutAtteint(disposition(g, 66, 20, 0));
    for (uint32_t g = 1; g <= 30; ++g) manques += !toutAtteint(disposition(g, 66, 20, 10));
    for (uint32_t g = 1; g <= 6; ++g) manques += !toutAtteint(disposition(g, 400, 20, 40));
    for (uint32_t g = 1; g <= 4; ++g) manques += !toutAtteint(disposition(g, 800, 40, 0));
    CHECK(manques == 0);
}

// ------------------------------------------------------------------------------------------------ the real game loop

TEST_CASE("voyage 7 : arrivée") {
    // The world as delivered: her bed is slept in AND a portable balise is set; the travel comes first, and uses neither.
    const std::optional<LevelData> level = outremonde::loadLevel();
    CHECK(level.has_value());
    if (!level) return;
    const Layout lay = Layout::of(*level);
    Partie lu;
    lu.lireReseau(*level, lay, Save{});
    CHECK(lu.reseau().size() >= 2);
    if (lu.reseau().size() < 2) return;
    const Partie::Relais x = lu.reseau()[0], y = lu.reseau()[1];
    CHECK(x.region == "racines" && y.region == "racines");
    const LevelObject* depart = nullptr;
    const LevelObject* baliseSeuil = nullptr;
    for (const LevelObject& o : level->objects) {
        if (o.type == "player_start") depart = &o;
        const int room = lay.roomAt(o.rect.center());
        if (o.type == "checkpoint" && room >= 0 && lay.rooms[static_cast<size_t>(room)].kind == "seuil") baliseSeuil = &o;
    }
    CHECK(depart && baliseSeuil);
    if (!depart || !baliseSeuil) return;
    oublier();
    {
        Save s;
        s.taken = {"gardien_1888_4448"};
        s.balise = y.id;
        s.balises = {x.id, y.id};
        s.balisesLues = true;
        for (const outremonde::Room& r : lay.rooms)
            if (r.region == "racines" || r.kind == "seuil") s.visited.insert(r.id);
        Etat e;
        e.sante = 2;
        e.camp = true;
        e.campX = y.pieds.x;
        e.campY = y.pieds.y;
        e.voyage = x.id;  // the game was left between the order and the arrival
        s.objets = e.toJson();
        s.repere = outremonde::origineOf(*level);  // its places in the file's frame, as the game holds them (2.200: the corner moved)
        s.extra = Json::object();
        s.extra["base"] = Json::parse(R"({"version":1,"niveau":0,"meubles":[{"id":"lit","x":0,"y":0}],"lit":true})");
        ecrire(s);
        Jeu jeu(960, 540);
        std::unique_ptr<Scene> scene = makeOutremonde(*jeu.g);
        CHECK(scene != nullptr);
        if (!scene) return;
        jeu.app.pushScene(std::move(scene));
        jeu.app.runFrames(20);
        GameScene* game = jeu.visite();
        CHECK(game && game->world() && game->outremondePartie());
        if (!game || !game->world() || !game->outremondePartie()) return;
        Partie* p = game->outremondePartie();
        CHECK(p->base && p->base->reveil().has_value());  // the bed is slept in
        CHECK(pres(*game->world(), x.pieds));             // … and she is at the balise chosen
        CHECK(p->etat.camp && p->etat.campX == y.pieds.x);  // the portable balise is still set
        CHECK(p->etat.voyage.empty());
        CHECK(game->world()->player().health == 2);  // lit as she arrives, no heart given back
        CHECK(game->outremondeSaveData().balise == x.id);
        CHECK(game->world()->messages().empty() || titres(*game->world(), "Ta carte s'enrichit") <= 1);
        const Save garde = relue();
        CHECK(garde.balise == x.id && Etat::fromJson(garde.objets, 0).voyage.empty() && Etat::fromJson(garde.objets, 0).camp);
        const auto forme = game->outremondeSaveData().formes.current;
        Json avant = p->etat.toJson();

        // From there to the other balise, by the order of the game.
        game->outremondeOrder(Commande::voyager(p->rangDe(y.id)).pack());
        CHECK(game->outremondeLeaving());
        jeu.app.runFrames(60);
        game = jeu.visite();
        CHECK(game && game->world() && game->outremondePartie());
        if (!game || !game->world() || !game->outremondePartie()) return;
        p = game->outremondePartie();
        CHECK(pres(*game->world(), y.pieds));
        CHECK(game->world()->player().health == 2);
        CHECK(game->outremondeSaveData().formes.current == forme);
        Json apres = p->etat.toJson();
        CHECK(apres == avant);  // hearts, bag, plates, the portable balise: as they were
        CHECK(p->balises == Liste({x.id, y.id}));

        // To the Seuil: the last balise stays hers, nothing of a stone of return is told, the Seuil's balise heals.
        game->outremondeOrder(Commande::voyager(kSeuil).pack());
        CHECK(game->outremondeLeaving());
        jeu.app.runFrames(60);
        game = jeu.visite();
        CHECK(game && game->world() && game->outremondePartie());
        if (!game || !game->world() || !game->outremondePartie()) return;
        p = game->outremondePartie();
        GameWorld& w = *game->world();
        CHECK(pres(w, {depart->rect.center().x, depart->rect.bottom()}));
        CHECK(relue().balise == y.id);
        for (const WorldMessage& m : w.messages()) CHECK(m.text.find("Pierre de retour") == std::string::npos);
        CHECK(!p->etat.auSeuil && p->etat.camp);
        CHECK(w.player().health == 2);
        w.player().teleportTo({baliseSeuil->rect.center().x, baliseSeuil->rect.bottom()});
        jeu.app.runFrames(12);
        CHECK(w.player().health == w.player().maxHealth());
    }
    oublier();
}

TEST_CASE("voyage 8 : fichier modifié, jeu coupé") {
    oublier();
    {
        Jeu jeu(960, 540);
        // A mark written by hand: toward a closed region (not its last balise), a name the world does not know, a balise
        // never touched. Dropped: the arrival is the ordinary one, at her last balise.
        for (const char* marque : {"B1", "fantome", "A3"}) {
            Save s = avec({"GA"}, {"B1", "B2", "A2", "A1"});
            s.visited = {"s", "a1", "a2", "b1", "b2"};
            s.balise = "A1";
            Etat e;
            e.voyage = marque;
            s.objets = e.toJson();
            ecrire(s);
            GameScene* game = jeu.entrer();
            if (game && game->world() && game->outremondePartie()) {
                CHECK(pres(*game->world(), {900.0f, 800.0f}));
                CHECK(game->outremondePartie()->etat.voyage.empty());
                CHECK(game->outremondeSaveData().balise == "A1");
                CHECK(game->outremondePartie()->balises == Liste({"B1", "B2", "A2", "A1"}));
            }
            jeu.sortir();
            const Save garde = relue();
            CHECK(Etat::fromJson(garde.objets, 0).voyage.empty());
            CHECK(garde.balise == "A1");
        }
        // The game left between the order and the visit made again: the next visit is at the destination.
        Save s = avec({"GA"}, {"A1", "A2"});
        s.visited = {"s", "a1", "a2"};
        s.balise = "A2";
        ecrire(s);
        GameScene* game = jeu.entrer();
        if (game && game->world() && game->outremondePartie()) {
            CHECK(pres(*game->world(), {1500.0f, 800.0f}));
            game->outremondeOrder(Commande::voyager(game->outremondePartie()->rangDe("A1")).pack());
            CHECK(game->outremondeLeaving());
        }
        jeu.sortir();  // no frame in between
        CHECK(Etat::fromJson(relue().objets, 0).voyage == "A1");
        game = jeu.entrer();
        if (game && game->world() && game->outremondePartie()) {
            CHECK(pres(*game->world(), {900.0f, 800.0f}));
            CHECK(game->outremondePartie()->etat.voyage.empty());
            CHECK(game->outremondePartie()->balises == Liste({"A2", "A1"}));
        }
        jeu.sortir();
        CHECK(relue().balise == "A1");
        CHECK(Etat::fromJson(relue().objets, 0).voyage.empty());
    }
    oublier();
}

TEST_CASE("voyage 10 : annonces") {
    const char* kTitre = "Ta carte s'enrichit";
    oublier();
    {
        Jeu jeu(960, 540);
        Save s;
        s.visited = {"s", "a1", "a2", "aA"};
        s.balise = "A2";
        ecrire(s);
        GameScene* game = jeu.entrer();
        CHECK(game != nullptr);
        if (!game) return;
        jeu.app.runFrames(200);  // the region's name, gone
        CHECK(titres(*game->world(), kTitre) == 0);  // no guardian beaten: nothing to tell
        CHECK(game->outremondeCarteLigne() == "Voyager : bats un gardien");
        // Her guardian beaten: told once « VAINCU » is over, in one title.
        WorldMessage vaincu;
        vaincu.style = WorldMessage::Style::Boss;
        vaincu.text = "VAINCU";
        vaincu.duration = 2.0f;
        game->world()->message(vaincu);
        game->world()->emit("GA", "bossDefeated");
        jeu.app.runFrames(30);
        CHECK(titres(*game->world(), kTitre) == 0);
        CHECK(game->outremondeCarteLigne() == "Voyager de balise en balise");  // won at once, told when there is room
        jeu.app.runFrames(50);
        std::string sous;
        CHECK(titres(*game->world(), kTitre, &sous) == 1);
        CHECK(sous == "Pause › Carte : voyager (Les Racines suspendues)");
        CHECK(relue().annonces == std::set<std::string>({"voyage:racines"}));
        jeu.app.runFrames(200);
        CHECK(titres(*game->world(), kTitre) == 0);  // never told again
        jeu.sortir();
        game = jeu.entrer();
        if (!game) return;
        for (int i = 0; i < 20; ++i) {
            jeu.app.runFrames(10);
            CHECK(titres(*game->world(), kTitre) == 0);  // nor at the next visit
        }
        // A den of two guardians: both.
        game->world()->emit("GB1", "bossDefeated");
        jeu.app.runFrames(60);
        CHECK(titres(*game->world(), kTitre) == 0);
        game->world()->emit("GB2", "bossDefeated");
        jeu.app.runFrames(20);
        CHECK(titres(*game->world(), kTitre, &sous) == 1);
        CHECK(sous == "Pause › Carte : voyager (Les Conduits)");
        CHECK(relue().annonces == std::set<std::string>({"voyage:racines", "voyage:conduits"}));
        jeu.sortir();

        // A game already far (a save of before this version): everything in one title, at its first visit.
        Save loin = avec({"GA", "GB1", "GB2", "GX"});
        loin.visited = {"s", "a1"};
        loin.balise = "A1";
        ecrire(loin);
        game = jeu.entrer();
        if (!game) return;
        int vus = 0;
        for (int i = 0; i < 40 && vus == 0; ++i) {
            jeu.app.runFrames(10);
            vus = titres(*game->world(), kTitre, &sous);
        }
        CHECK(vus == 1);
        CHECK(sous == "Pause › Carte : voyager (Les Racines suspendues, Les Conduits)");
        // The whole subtitle in English, with one region then two.
        i18n::setLanguage(Language::English);
        CHECK(i18n::tr(outremonde::annonceCarte({"Les Racines suspendues"})) == "Pause › Map: travel (The Hanging Roots)");
        CHECK(i18n::tr(sous) == "Pause › Map: travel (The Hanging Roots, The Conduits)");
        CHECK(i18n::tr(kTitre) == "Your map grows");
        i18n::setLanguage(Language::French);
        jeu.sortir();

        // The trial keeps nothing: it tells nothing.
        PlayOptions essai;
        essai.outremondeEssai = std::make_shared<const Save>(loin);
        game = jeu.entrer(std::move(essai));
        if (!game) return;
        for (int i = 0; i < 20; ++i) {
            jeu.app.runFrames(10);
            CHECK(titres(*game->world(), kTitre) == 0);
        }
        // … and the order is refused there, whatever its save in memory says.
        CHECK(game->outremondePartie()->refusVoyage(*game->world(), kSeuil) == kSansSauvegarde);
        game->outremondeOrder(Commande::voyager(kSeuil).pack());
        CHECK(!game->outremondeLeaving());
        jeu.sortir();
    }
    oublier();
}

TEST_CASE("grande carte 1 : la ligne de la pause") {
    oublier();
    for (const auto [w, h] : {std::pair{960, 540}, std::pair{1280, 720}}) {
        Jeu jeu(w, h);
        UIContext& ui = jeu.g->ui;
        for (const bool gagne : {false, true}) {
            Save s = gagne ? avec({"GA"}, {"A1"}) : Save{};
            s.visited = {"s", "a1"};
            s.balise = "A1";
            ecrire(s);
            GameScene* game = jeu.entrer();
            CHECK(game != nullptr);
            if (!game) return;
            CHECK(jeu.pause());
            const std::vector<Jeu::Dessin> textes = jeu.textesPause();
            CHECK(jeu.dit(textes, "Grande carte"));
            CHECK(jeu.dit(textes, gagne ? "Voyager de balise en balise" : "Voyager : bats un gardien"));
            Rect ligne;
            CHECK(ui.navigableRect("pause/grandecarte", ligne));
            CHECK(dedans(ligne, {0, 0, ui.screenW(), ui.screenH()}) && ligne.w > 0.0f && ligne.h > 0.0f);
            for (const Jeu::Dessin& d : textes) {
                if (d.text != "Grande carte" && d.text != "Voyager de balise en balise" && d.text != "Voyager : bats un gardien") continue;
                CHECK(dedans(encre(d.box), ligne, 1.0f));
                CHECK(d.text.find("…") == std::string::npos);
            }
            // Reached with the keys alone, then opened.
            for (int i = 0; i < 24 && !ui.focused("pause/grandecarte"); ++i) jeu.appuyer(i == 0 ? SDL_SCANCODE_RIGHT : SDL_SCANCODE_DOWN, i == 0 ? SDLK_RIGHT : SDLK_DOWN);
            CHECK(ui.focused("pause/grandecarte"));
            jeu.appuyer(SDL_SCANCODE_RETURN, SDLK_RETURN);
            jeu.app.runFrames(8);
            CHECK(jeu.ouverte());
            CHECK(outremonde::carte::trace().gagne == gagne);
            verifierCarte(jeu, gagne ? "ouverte" : "fermée");
            // Échap: the pause again, on its row.
            jeu.appuyer(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 4);
            CHECK(jeu.app.sceneCount() == 2);
            CHECK(ui.focused("pause/grandecarte"));
            jeu.sortir();
        }
        {  // A save of a later version: nothing is written, the travel is closed — the row and the screen say so.
            FileUtil::flushWrites();
            Json plusTard = avec({"GA"}, {"A1"}).toJson();
            plusTard["version"] = 99;
            plusTard["visited"] = {"s", "a1"};
            plusTard["checkpoint"] = "A1";
            CHECK(FileUtil::saveJson(Save::file(), plusTard));
            FileUtil::flushWrites();
            GameScene* game = jeu.entrer();
            if (!game) return;
            CHECK(game->outremondeSaveData().newer);
            CHECK(game->outremondeCarteLigne() == "Voyager : fermé pendant cette visite");
            CHECK(jeu.carte());
            CHECK(!outremonde::carte::trace().gagne);
            CHECK(outremonde::carte::trace().refus == kSansSauvegarde);
            CHECK(jeu.dit(jeu.textesCarte(), "fermé") && jeu.dit(jeu.textesCarte(), "Voyager : fermé pendant cette visite"));
            verifierCarte(jeu, "sauvegarde d'une version plus récente");
            jeu.appuyer(SDL_SCANCODE_RETURN, SDLK_RETURN);
            CHECK(jeu.ouverte() && !game->outremondeLeaving());
            jeu.sortir();
            oublier();
        }
        // The trial has no large map: nothing of it in its pause.
        PlayOptions essai;
        essai.outremondeEssai = std::make_shared<const Save>(avec({"GA"}, {"A1"}));
        GameScene* game = jeu.entrer(std::move(essai));
        if (!game) return;
        CHECK(jeu.pause());
        CHECK(!ui.navigable("pause/grandecarte"));
        CHECK(!jeu.dit(jeu.textesPause(), "Grande carte"));
        jeu.sortir();
    }
    oublier();
}

TEST_CASE("grande carte 2 : clavier, manette, souris") {
    oublier();
    {
        Jeu jeu(1280, 720);
        UIContext& ui = jeu.g->ui;
        const auto& tr = outremonde::carte::trace;
        auto depart = [&]() -> GameScene* {
            Save s = avec({"GA"}, {"A1", "A2"});
            s.visited = {"s", "a1", "a2"};
            s.balise = "A2";
            ecrire(s);
            GameScene* game = jeu.entrer();
            CHECK(game != nullptr);
            if (game) CHECK(pres(*game->world(), {1500.0f, 800.0f}));
            return game;
        };
        // ---- the keyboard
        GameScene* game = depart();
        if (!game) return;
        const Layout lay = game->outremondeLayout();
        const int rangA1 = game->outremondePartie()->rangDe("A1"), rangA2 = game->outremondePartie()->rangDe("A2");
        CHECK(jeu.carte());
        CHECK(tr().gagne && tr().viseeRang == kSeuil);  // at a balise: the Seuil is aimed at
        CHECK(tr().refus.empty());
        jeu.appuyer(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
        CHECK(tr().viseeRang == rangA1);
        jeu.appuyer(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
        CHECK(tr().viseeRang == rangA2);
        CHECK(tr().refus == kDejaLa);
        // Refused: it says why, nothing leaves, the screen stays.
        jeu.appuyer(SDL_SCANCODE_RETURN, SDLK_RETURN);
        CHECK(jeu.ouverte() && !game->outremondeLeaving());
        CHECK(jeu.dit(jeu.textesCarte(), kDejaLa));
        jeu.appuyer(SDL_SCANCODE_RIGHT, SDLK_RIGHT);  // nothing further that way
        CHECK(tr().viseeRang == rangA2);
        jeu.appuyer(SDL_SCANCODE_LEFT, SDLK_LEFT);
        CHECK(tr().viseeRang == rangA1 && tr().refus.empty());
        CHECK(tr().viseeSalle == salleNommee(lay, "a1"));
        // Échap comes back to the pause, on its row; nothing was chosen.
        jeu.appuyer(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 4);
        CHECK(jeu.app.sceneCount() == 2 && ui.focused("pause/grandecarte"));
        CHECK(!game->outremondeLeaving());
        // Opened again, aimed, Entrée: everything closes, she is there.
        jeu.appuyer(SDL_SCANCODE_RETURN, SDLK_RETURN);
        jeu.app.runFrames(8);
        CHECK(jeu.ouverte());
        jeu.appuyer(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
        CHECK(tr().viseeRang == rangA1);
        jeu.appuyer(SDL_SCANCODE_RETURN, SDLK_RETURN);
        jeu.app.runFrames(60);
        CHECK(jeu.app.sceneCount() == 1);
        game = jeu.visite();
        CHECK(game && game->world() && pres(*game->world(), {900.0f, 800.0f}));
        jeu.sortir();

        // ---- the gamepad
        game = depart();
        if (!game) return;
        CHECK(jeu.pause());
        ui.setFocus("pause/grandecarte");
        jeu.manette(SDL_GAMEPAD_BUTTON_SOUTH);
        jeu.app.runFrames(8);
        CHECK(jeu.ouverte());
        CHECK(tr().viseeRang == kSeuil);
        jeu.manette(SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
        CHECK(tr().viseeRang == rangA1);
        jeu.manette(SDL_GAMEPAD_BUTTON_NORTH);  // the next region entered: the Seuil's
        CHECK(lay.rooms[static_cast<size_t>(tr().viseeSalle)].region == "seuil");
        jeu.manette(SDL_GAMEPAD_BUTTON_WEST);  // … and the one before
        CHECK(lay.rooms[static_cast<size_t>(tr().viseeSalle)].region == "racines");
        jeu.manette(SDL_GAMEPAD_BUTTON_EAST, 4);  // B: the pause again
        CHECK(jeu.app.sceneCount() == 2 && ui.focused("pause/grandecarte"));
        jeu.manette(SDL_GAMEPAD_BUTTON_SOUTH);
        jeu.app.runFrames(8);
        CHECK(jeu.ouverte() && tr().viseeRang == kSeuil);
        jeu.manette(SDL_GAMEPAD_BUTTON_SOUTH);  // to the Seuil
        jeu.app.runFrames(60);
        CHECK(jeu.app.sceneCount() == 1);
        game = jeu.visite();
        CHECK(game && game->world() && pres(*game->world(), {200.0f, 800.0f}));
        jeu.sortir();

        // ---- the mouse
        game = depart();
        if (!game) return;
        CHECK(jeu.pause());
        Rect ligne;
        CHECK(ui.navigableRect("pause/grandecarte", ligne));
        jeu.clic(ligne.center());
        jeu.app.runFrames(8);
        CHECK(jeu.ouverte());
        CHECK(tr().viseeRang == kSeuil);
        const int a1 = salleNommee(lay, "a1"), a2 = salleNommee(lay, "a2");
        const std::optional<Vec2> surA1 = pointDe(tr(), a1), surA2 = pointDe(tr(), a2);
        CHECK(surA1 && surA2);
        if (!surA1 || !surA2) return;
        // A drag chooses nothing, wherever it starts and ends.
        sourisVers(*surA1);
        sourisBouton(*surA1, true);
        jeu.app.runFrames(2);
        sourisVers(*surA1 + Vec2{60.0f, 10.0f});
        jeu.app.runFrames(2);
        sourisBouton(*surA1 + Vec2{60.0f, 10.0f}, false);
        jeu.app.runFrames(3);
        CHECK(tr().viseeRang == kSeuil && jeu.ouverte());
        // The wheel neither.
        sourisVers(*surA2);
        molette(1.0f);
        jeu.app.runFrames(2);
        molette(-3.0f);
        jeu.app.runFrames(2);
        CHECK(tr().viseeRang == kSeuil && jeu.ouverte());
        // A click aims, and never travels.
        const std::optional<Vec2> encoreA1 = pointDe(tr(), a1);
        CHECK(encoreA1.has_value());
        if (!encoreA1) return;
        jeu.clic(*encoreA1);
        CHECK(tr().viseeSalle == a1 && tr().viseeRang == rangA1);
        CHECK(jeu.ouverte() && !game->outremondeLeaving());
        jeu.clic(*encoreA1);  // twice on the same room: still no travel
        CHECK(jeu.ouverte() && !game->outremondeLeaving());
        // « Fermer »: the pause; the button: the travel.
        jeu.clic(tr().fermer.center(), 4);
        CHECK(jeu.app.sceneCount() == 2);
        CHECK(ui.navigableRect("pause/grandecarte", ligne));
        jeu.clic(ligne.center());
        jeu.app.runFrames(8);
        CHECK(jeu.ouverte());
        const std::optional<Vec2> p = pointDe(tr(), a1);
        CHECK(p.has_value());
        if (!p) return;
        jeu.clic(*p);
        CHECK(tr().viseeRang == rangA1);
        jeu.clic(tr().bouton.center());
        jeu.app.runFrames(60);
        CHECK(jeu.app.sceneCount() == 1);
        game = jeu.visite();
        CHECK(game && game->world() && pres(*game->world(), {900.0f, 800.0f}));
        jeu.sortir();
    }
    oublier();
}

TEST_CASE("grande carte 3 : placement") {
    oublier();
    // The world made here, closed then open, in both languages: every aim the arrows and the regions give.
    for (const auto [w, h] : {std::pair{960, 540}, std::pair{1280, 720}, std::pair{1920, 1080}})
        for (const Language langue : {Language::French, Language::English}) {
            Jeu jeu(w, h, langue);
            std::set<std::string> montres;
            if (langue == Language::English) i18n::startAudit();
            for (const bool gagne : {false, true}) {
                Save s = gagne ? avec({"GA"}, {"B2", "B1", "C2", "C1", "A1", "A2"}) : avec({}, {"A1"});
                s.visited = {"s", "a1", "a2", "aA", "a3", "b1", "b2", "c1", "c2", "recoin_80_24"};
                s.balise = gagne ? "A2" : "A1";
                ecrire(s);
                GameScene* game = jeu.entrer();
                CHECK(game != nullptr);
                if (!game) return;
                CHECK(jeu.carte());
                const std::string quoi = gagne ? "ouverte" : "fermée";
                CHECK(outremonde::carte::trace().gagne == gagne);
                std::set<int> visees;
                std::set<std::string> refus;
                auto voir = [&] {
                    verifierCarte(jeu, quoi, &montres);
                    visees.insert(outremonde::carte::trace().viseeRang);
                    refus.insert(outremonde::carte::trace().refus);
                };
                voir();
                for (int region = 0; region < 4; ++region) {
                    for (int i = 0; i < 6; ++i) {
                        jeu.appuyer(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
                        voir();
                    }
                    for (const SDL_Scancode sc : {SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT}) {
                        jeu.appuyer(sc, SDL_GetKeyFromScancode(sc, SDL_KMOD_NONE, false));
                        voir();
                    }
                    jeu.appuyer(SDL_SCANCODE_TAB, SDLK_TAB);
                    voir();
                }
                // A refused press turns the sentence red: still in its place.
                jeu.appuyer(SDL_SCANCODE_RETURN, SDLK_RETURN, 1);
                if (jeu.ouverte()) voir();
                // Every balise of the rooms entered was aimed at, every kind of answer read.
                CHECK(visees.size() >= 8);
                if (gagne) {
                    for (const char* phrase : {kJamaisTouchee, kSansAntre, kDuSeuil, kDejaLa, kRegionFermee}) {
                        if (refus.count(phrase) != 1) std::fprintf(stderr, "  grande carte : jamais lu « %s »\n", phrase);
                        CHECK(refus.count(phrase) == 1);
                    }
                    CHECK(refus.count("") == 1);
                } else {
                    CHECK(refus == std::set<std::string>({kSansGardien}));
                }
                jeu.sortir();
            }
            if (langue == Language::English) {
                int faux = 0;
                for (const i18n::AuditFinding& f : i18n::auditFindings())
                    if (montres.count(f.shown)) {
                        if (++faux <= 12) std::fprintf(stderr, "  grande carte [%s] %s -> %s\n", f.reason.c_str(), f.text.c_str(), f.shown.c_str());
                    }
                CHECK(faux == 0);
                i18n::stopAudit();
                CHECK(montres.count("Large map") == 1 && montres.count("Travel") >= 1 && montres.count("Close") == 1);
            }
        }
    // The world as delivered at 960 x 540, its 618 rooms (2.249.0) entered: each one is aimed at by a click, the recoins too.
    {
        const std::optional<LevelData> level = outremonde::loadLevel();
        CHECK(level.has_value());
        if (!level) return;
        const Layout lay = Layout::of(*level);
        Partie lu;
        lu.lireReseau(*level, lay, Save{});
        Save s;
        s.taken = {"gardien_1888_4448"};
        for (const outremonde::Room& r : lay.rooms) s.visited.insert(r.id);
        for (const Partie::Relais& r : lu.reseau()) s.balises.push_back(r.id);
        s.balisesLues = true;
        s.balise = lu.reseau().empty() ? std::string() : lu.reseau().front().id;
        ecrire(s);
        Jeu jeu(960, 540);
        std::unique_ptr<Scene> scene = makeOutremonde(*jeu.g);
        CHECK(scene != nullptr);
        if (!scene) return;
        jeu.app.pushScene(std::move(scene));
        jeu.app.runFrames(20);
        CHECK(jeu.carte());
        if (!jeu.ouverte()) return;
        const auto& tr = outremonde::carte::trace;
        verifierCarte(jeu, "monde livré");
        std::set<int> faites;
        const int n = static_cast<int>(lay.rooms.size());
        CHECK(n == 618);
        // The view follows the aim: from room to room, each one comes into the frame; Tab changes the region.
        for (int tour = 0; tour < 4 * n && static_cast<int>(faites.size()) < n; ++tour) {
            int choisie = -1;
            std::optional<Vec2> p;
            for (int i = 0; i < n && choisie < 0; ++i)
                if (!faites.count(i))
                    if ((p = pointDe(tr(), i))) choisie = i;
            if (choisie < 0) {
                // Nothing left to aim in the frame: drag the plan toward the first room not aimed yet, as a player would
                // (clicking rooms in order can strand a corner the view never centred near). Tab without a room to measure.
                int reste = -1;
                for (int i = 0; i < n && reste < 0; ++i)
                    if (!faites.count(i)) reste = i;
                const Trace::Salle* v = nullptr;
                for (const Trace::Salle& s : tr().salles)
                    if (!v || lay.rooms[static_cast<size_t>(s.salle)].rect.w > lay.rooms[static_cast<size_t>(v->salle)].rect.w) v = &s;
                if (reste < 0 || !v) {
                    jeu.appuyer(SDL_SCANCODE_TAB, SDLK_TAB, 12);
                    continue;
                }
                const Rect& mv = lay.rooms[static_cast<size_t>(v->salle)].rect;
                const Rect& mr = lay.rooms[static_cast<size_t>(reste)].rect;
                const float k = v->r.w / mv.w;
                const Vec2 a = tr().plan.center(), cible = v->r.center() + (mr.center() - mv.center()) * k;
                const Vec2 d{std::clamp(a.x - cible.x, -0.4f * tr().plan.w, 0.4f * tr().plan.w), std::clamp(a.y - cible.y, -0.4f * tr().plan.h, 0.4f * tr().plan.h)};
                sourisVers(a);
                sourisBouton(a, true);
                jeu.app.runFrames(1);
                sourisVers(a + d);
                jeu.app.runFrames(1);
                sourisBouton(a + d, false);
                jeu.app.runFrames(2);
                continue;
            }
            jeu.clic(*p, 2);
            CHECK(tr().viseeSalle == choisie);
            if (tr().viseeSalle == choisie) faites.insert(choisie);
            else break;
            jeu.app.runFrames(10);  // the view comes to it
            verifierCarte(jeu, "monde livré, salle " + lay.rooms[static_cast<size_t>(choisie)].id);
        }
        for (int i = 0; i < n; ++i)  // before the CHECK, which ends the test
            if (!faites.count(i)) std::fprintf(stderr, "  grande carte : la salle %s ne se vise pas au clic\n", lay.rooms[static_cast<size_t>(i)].id.c_str());
        CHECK(static_cast<int>(faites.size()) == n);
        CHECK(!jeu.visite());  // … and no click travelled
        CHECK(jeu.ouverte());
    }
    oublier();
}

TEST_CASE("grande carte 5 : rien de caché") {
    oublier();
    {
        Jeu jeu(1280, 720);
        const auto& tr = outremonde::carte::trace;
        for (const bool trouvee : {false, true}) {
            Save s = avec({"GA"}, {"C1"});
            s.visited = {"s", "a1", "c1", "c2"};
            if (trouvee) s.visited.insert("h");
            s.balise = "C1";
            Etat e;
            e.cartes = {"sables", "racines"};  // their maps read: the rooms not entered are outlined, the hidden ones are not
            s.objets = e.toJson();
            ecrire(s);
            GameScene* game = jeu.entrer();
            CHECK(game != nullptr);
            if (!game) return;
            const Layout lay = game->outremondeLayout();
            const int h = salleNommee(lay, "h"), recoin = salleNommee(lay, "recoin_80_24"), a2 = salleNommee(lay, "a2"), c1 = salleNommee(lay, "c1");
            CHECK(h >= 0 && recoin >= 0 && a2 >= 0 && c1 >= 0);
            CHECK(jeu.carte());
            if (!jeu.ouverte()) return;
            bool hDessinee = false, hVisee = false, a2Dessinee = false;
            int rangs = 0;
            std::set<int> rangsVus;
            for (int region = 0; region < 4; ++region) {
                for (int i = 0; i < 6; ++i) {
                    for (const Trace::Salle& x : tr().salles) {
                        CHECK(x.salle != recoin);  // hidden, never entered: not drawn
                        hDessinee = hDessinee || x.salle == h;
                        if (x.salle == a2) {
                            a2Dessinee = true;
                            CHECK(!x.visitee);  // known from the map: its outline
                        }
                    }
                    for (const Trace::Marque& m : tr().signes) CHECK(m.salle != recoin && (trouvee || m.salle != h));
                    hVisee = hVisee || tr().viseeSalle == h;
                    CHECK(tr().viseeSalle != recoin);
                    rangsVus.insert(tr().viseeRang);
                    // No point of the plan aims at a room that is not drawn.
                    for (float y = tr().plan.y + 4.0f; y < tr().plan.bottom(); y += 12.0f)
                        for (float x = tr().plan.x + 4.0f; x < tr().plan.right(); x += 12.0f) {
                            // (a named point, a plain int: MSVC crashed evaluating « const int sous = salleSous(tr(), {x, y}) » as a constant, C1001)
                            const Vec2 point(x, y);
                            int sous = outremonde::carte::salleSous(tr(), point);
                            CHECK(sous != recoin && (trouvee || sous != h));
                        }
                    if (tr().viseeSalle == c1)
                        CHECK(jeu.dit(jeu.textesCarte(), trouvee ? "Salles visitées : 3 / 3" : "Salles visitées : 2 / 2"));  // the hidden one: counted once found
                    jeu.appuyer(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
                }
                jeu.appuyer(SDL_SCANCODE_TAB, SDLK_TAB);
            }
            (void)rangs;
            CHECK(a2Dessinee);
            CHECK(hDessinee == trouvee);
            const int rangH1 = game->outremondePartie()->rangDe("H1");
            CHECK((rangsVus.count(rangH1) == 1) == trouvee);  // its balise: a target once the room is entered
            CHECK(rangsVus.count(game->outremondePartie()->rangDe("C1")) == 1);
            (void)hVisee;
            jeu.sortir();
        }
    }
    oublier();
}

namespace {

/// The rank of a room in the world's admin list, -1 if absent.
int rangAdmin(const outremonde::Monde& m, const std::string& id, const outremonde::Monde::Fichier** dans = nullptr) {
    for (int r = 0;; ++r) {
        const outremonde::Monde::Fichier* f = nullptr;
        const outremonde::Monde::Fichier::Salle* s = m.salleDeRang(r, &f);
        if (!s) return -1;
        if (s->id == id) {
            if (dans) *dans = f;
            return r;
        }
    }
}

/// Where a room's admin arrival is, in its own file.
std::optional<Vec2> arriveeDe(const LevelData& level, const std::string& id) {
    for (const outremonde::Room& r : Layout::of(level).rooms)
        if (r.id == id) return r.arrivee;
    return std::nullopt;
}

}  // namespace

TEST_CASE("mode admin 1 : chaque salle du monde, ses boss, un point d'arrivée où Nova tient debout") {
    const outremonde::Monde m = outremonde::Monde::lire();
    CHECK(m.fichiers.size() == 21);  // seuil, profondeurs, nuages (2.235), sables, forge, conduits, lacs (2.240), lacs_2 et lacs_3 (2.243), nuages_2 à nuages_4 (2.244), sables_2 à sables_4 (2.245), forge_2 à forge_4 (2.246), conduits_2 à conduits_4 (2.247)
    std::set<std::string> boss;
    size_t total = 0, recoins = 0;
    int murs = 0;
    for (const outremonde::Monde::Fichier& f : m.fichiers) {
        total += f.liste.size();
        const std::optional<LevelData> level = outremonde::loadLevel(nullptr, f.fichier.c_str());
        CHECK(level.has_value());
        if (!level) continue;
        // Each room listed has its arrival, inside it, where Nova stands free of any solid.
        Jeu jeu(960, 540);
        PlayOptions opt;
        opt.level = *level;
        opt.outremonde = true;
        if (&f != &m.fichiers.front()) opt.outremondeFichier = f.id;
        jeu.app.pushScene(makeGameScene(*jeu.g, outremonde::kLevelId, std::move(opt)));
        jeu.app.runFrames(10);
        GameScene* game = jeu.visite();
        CHECK(game && game->world());
        if (!game || !game->world()) continue;
        GameWorld& w = *game->world();
        const Layout lay = Layout::of(*level);
        for (const outremonde::Room& x : lay.rooms) recoins += x.id.starts_with("recoin_") && !x.arrivee;
        for (const outremonde::Monde::Fichier::Salle& s : f.liste) {
            for (const std::string& b : s.boss) boss.insert(b);
            for (const std::string& b : s.boss) CHECK(jeu.g->content.enemy(b) != nullptr);
            const outremonde::Room* r = nullptr;
            for (const outremonde::Room& x : lay.rooms)
                if (x.id == s.id) r = &x;
            CHECK(r && r->arrivee);
            if (!r || !r->arrivee) continue;
            CHECK(r->rect.contains(*r->arrivee - Vec2{0.0f, 1.0f}));
            w.player().teleportTo(*r->arrivee);
            if (w.physics().overlapsSolid(w.player().box, w.player().moveOptions())) {
                if (++murs <= 8) std::printf("  %s : l'arrivée (%.0f, %.0f) est dans un solide\n", s.id.c_str(), r->arrivee->x, r->arrivee->y);
            }
        }
    }
    CHECK(murs == 0);
    CHECK(recoins > 0 && total + recoins == static_cast<size_t>(m.salles()));  // every room but the recoins (a nook, not a room)
    CHECK(boss == std::set<std::string>({"aieule_racine", "ecorce", "deracine", "eperviere", "haute_voile", "ronciere", "grand_gui", "pleure_seve",
                                         "coprin", "lucane", "berger_des_lunes",  // 2.237 : le Berger des lunes, dans sa bergerie
                                         "eclairaie", "fileciel", "mere_brume",  // 2.240 : les trois volants des Nuages
                                         "ver_conduits", "reine_sables", "fondeur", "leviathan_pale",  // 2.240-2.241 : Conduits, Sables, Forge, Lacs
                                         // 2.248 : dix boss par région, les champions et seigneurs dans leurs arènes
                                         "cyclonelle", "embrasee", "greleur", "nocturle", "serpentarc", "tonnant",  // Nuages
                                         "broyeuse", "chaudronnier", "etouffoir", "grand_piston", "manometre", "murene_cuivre", "rongefer", "siphon",
                                         "vanne_mere",  // Conduits
                                         "bousier", "ceraste", "charognard", "fourmilion", "fulgurine", "obelisque", "scolopendre", "scorpion_ambre",
                                         "trombe",  // Sables
                                         "cloche_noyee", "coulee_mere", "crassiere", "creuset_roi", "grue_noyee", "laminoir", "marteleur", "soufflerie",
                                         "tisonnier",  // Forge
                                         "ammonite_reine", "brochet_lame", "crabe_meule", "geysire", "meduse_cloche", "mere_vase", "silure_aveugle",
                                         "torpille_noire", "tourbillonneur"}));  // Lacs
    CHECK(m.types.size() >= 20 && m.types.at("halte") == "La halte");
    // Ranks run through the files one after the other.
    const size_t n0 = m.fichiers[0].liste.size();
    CHECK(m.salleDeRang(0) == &m.fichiers[0].liste[0]);
    const outremonde::Monde::Fichier* f = nullptr;
    CHECK(m.salleDeRang(static_cast<int>(n0), &f) == &m.fichiers[1].liste[0] && f == &m.fichiers[1]);
    CHECK(m.salleDeRang(static_cast<int>(total)) == nullptr && m.salleDeRang(-1) == nullptr);
    // The order and the mark it leaves in the save.
    const Commande k = Commande::unpack(Commande::admin(600).pack());
    CHECK(k.ordre == outremonde::Ordre::Admin && (static_cast<int>(k.b) << 8 | k.c) == 600);
    Etat e;
    CHECK(e.admin == -1 && !e.toJson().contains("admin"));
    e.admin = 600;
    CHECK(Etat::fromJson(e.toJson(), 0).admin == 600);
    for (const char* hostile : {R"({"admin":-5})", R"({"admin":"r0_47"})", R"({"admin":1e9})"})
        CHECK(Etat::fromJson(Json::parse(hostile), 0).admin == -1);
}

TEST_CASE("mode admin 3 : « Commenter cette salle » envoie la salle où est Nova, le texte et la version ; Retour quitte d'abord l'écriture") {
    oublier();
    ServeurAdmin::commentaires().clear();
    {
        Jeu jeu(960, 540);
        jeu.app.pushScene(makeOutremonde(*jeu.g));
        jeu.app.runFrames(20);
        GameScene* game = jeu.visite();
        CHECK(game && game->world() && game->outremondePartie());
        if (!game || !game->world()) return;
        const int i = game->outremondeRoom();
        CHECK(i >= 0 && i < static_cast<int>(game->outremondeLayout().rooms.size()));
        if (i < 0) return;
        const std::string salle = game->outremondeLayout().rooms[static_cast<size_t>(i)].id;
        CHECK(jeu.admin());
        CHECK(jeu.pause());
        jeu.g->ui.setFocus("pause/omadmin");
        jeu.appuyer(SDL_SCANCODE_RETURN, SDLK_RETURN);
        jeu.app.runFrames(6);
        CHECK(jeu.ouverte());
        CHECK(jeu.g->ui.navigable("omadmin/comment"));
        CHECK(!jeu.g->ui.navigable("omadmin/texte"));

        // Writing, then Retour: the remark is left, the mode stays open.
        jeu.g->ui.setFocus("omadmin/comment");
        jeu.appuyer(SDL_SCANCODE_RETURN, SDLK_RETURN);
        jeu.app.runFrames(4);
        CHECK(jeu.g->ui.navigable("omadmin/texte") && jeu.g->ui.navigable("omadmin/send") && jeu.g->ui.navigable("omadmin/cancel"));
        jeu.appuyer(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
        jeu.app.runFrames(4);
        CHECK(jeu.ouverte());
        CHECK(!jeu.g->ui.navigable("omadmin/texte") && jeu.g->ui.navigable("omadmin/comment"));

        // Written and sent: the server gets the room Nova stands in, the text, the game's version.
        jeu.g->ui.setFocus("omadmin/comment");
        jeu.appuyer(SDL_SCANCODE_RETURN, SDLK_RETURN);
        jeu.app.runFrames(4);
        SDL_Event ev{};
        ev.type = SDL_EVENT_TEXT_INPUT;
        ev.text.text = "La branche est trop haute";
        SDL_PushEvent(&ev);  // typed straight away: the field is being edited
        jeu.app.runFrames(3);
        jeu.appuyer(SDL_SCANCODE_RETURN, SDLK_RETURN);  // Entrée sends
        for (int k = 0; k < 300 && !jeu.g->ui.navigable("omadmin/comment"); ++k) {  // the answer comes back (a worker thread)
            jeu.g->online.update(0.02f);
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            jeu.app.runFrames(1);
        }
        CHECK(ServeurAdmin::commentaires().size() == 1);
        if (ServeurAdmin::commentaires().size() == 1) {
            const Json& c = ServeurAdmin::commentaires()[0];
            CHECK(c.value("room", std::string()) == salle);
            CHECK(c.value("text", std::string()) == "La branche est trop haute");
            CHECK(c.value("version", std::string()) == COSMIC_VERSION_STRING);
        }
        CHECK(jeu.ouverte());
        CHECK(!jeu.g->ui.navigable("omadmin/texte") && jeu.g->ui.navigable("omadmin/comment"));
        jeu.appuyer(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
        jeu.app.runFrames(4);
        CHECK(jeu.app.sceneCount() == 2);
    }
    oublier();
}

TEST_CASE("mode admin 2 : la pause l'offre aux seuls admins ; Nova part dans la salle choisie, d'un fichier à l'autre") {
    const outremonde::Monde m = outremonde::Monde::lire();
    const outremonde::Monde::Fichier* fe = nullptr;
    const outremonde::Monde::Fichier* fd = nullptr;
    const int ecorce = rangAdmin(m, "r2_14", &fe), deracine = rangAdmin(m, "r0_47", &fd);
    CHECK(ecorce >= 0 && deracine >= 0 && fe == &m.fichiers[0] && fd == &m.fichiers[1]);
    const std::optional<LevelData> seuil = outremonde::loadLevel();
    const std::optional<LevelData> bas = outremonde::loadLevel(nullptr, m.fichiers[1].fichier.c_str());
    CHECK(seuil && bas);
    if (ecorce < 0 || deracine < 0 || !seuil || !bas) return;
    const std::optional<Vec2> aEcorce = arriveeDe(*seuil, "r2_14"), aDeracine = arriveeDe(*bas, "r0_47");
    CHECK(aEcorce && aDeracine);
    if (!aEcorce || !aDeracine) return;
    oublier();
    {
        Jeu jeu(960, 540);
        jeu.app.pushScene(makeOutremonde(*jeu.g));
        jeu.app.runFrames(20);
        GameScene* game = jeu.visite();
        CHECK(game && game->world() && game->outremondePartie());
        if (!game || !game->world()) return;
        // Not an administrator: no row, and an order (a replay, a save written by hand) sends her nowhere new.
        CHECK(jeu.pause());
        CHECK(!jeu.g->ui.navigable("pause/omadmin"));
        jeu.app.popScene();
        jeu.app.runFrames(3);
        game->outremondeOrder(Commande::admin(ecorce).pack());
        CHECK(game->outremondeLeaving());
        jeu.app.runFrames(60);
        game = jeu.visite();
        CHECK(game && game->world() && game->outremondePartie());
        if (!game || !game->world() || !game->outremondePartie()) return;
        CHECK(!pres(*game->world(), *aEcorce));
        CHECK(game->outremondePartie()->etat.admin == -1);

        // An administrator: the row opens the list; back closes it.
        CHECK(jeu.admin());
        CHECK(jeu.pause());
        CHECK(jeu.g->ui.navigable("pause/omadmin"));
        jeu.g->ui.setFocus("pause/omadmin");
        jeu.appuyer(SDL_SCANCODE_RETURN, SDLK_RETURN);
        jeu.app.runFrames(6);
        CHECK(jeu.ouverte());
        CHECK(jeu.g->ui.navigable("omadmin/close"));
        jeu.appuyer(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
        jeu.app.runFrames(4);
        CHECK(jeu.app.sceneCount() == 2);
        jeu.app.popScene();
        jeu.app.runFrames(3);

        // In this file: at the room's arrival (seen as she lands there: since 2.222 an Épinette near it may hit her soon after).
        game->outremondeOrder(Commande::admin(ecorce).pack());
        bool arrivee = false;
        for (int i = 0; i < 60 && !arrivee; ++i) {
            jeu.app.runFrames(1);
            game = jeu.visite();
            arrivee = game && game->world() && pres(*game->world(), *aEcorce);
        }
        CHECK(game && game->world() && game->outremondePartie());
        if (!game || !game->world() || !game->outremondePartie()) return;
        CHECK(arrivee);
        CHECK(game->outremondePartie()->etat.admin == -1);

        // In the other file: that file opens, she is at the Déraciné's room.
        game->outremondeOrder(Commande::admin(deracine).pack());
        for (int i = 0; i < 200; ++i) {
            jeu.app.runFrames(5);
            game = jeu.visite();
            if (game && game->world() && game->outremondeSaveData().fichier == "profondeurs") break;
        }
        jeu.app.runFrames(20);
        game = jeu.visite();
        CHECK(game && game->world() && game->outremondePartie());
        if (!game || !game->world() || !game->outremondePartie()) return;
        CHECK(game->outremondeSaveData().fichier == "profondeurs");
        CHECK(pres(*game->world(), *aDeracine));
        CHECK(game->outremondePartie()->etat.admin == -1);
    }
    oublier();
}

TEST_CASE("mode admin 4 : « Toutes les formes à l'essai » donne les formes jouables aux seuls admins ; la sauvegarde garde les siennes") {
    // The order and the mark it leaves in the save.
    const Commande k = Commande::unpack(Commande::adminFormes(-1).pack());
    CHECK(k.ordre == outremonde::Ordre::Admin && k.a == 2 && (static_cast<int>(k.b) << 8 | k.c) == 0xFFFF);
    Etat e;
    CHECK(!e.essaiFormes && !e.toJson().contains("essaiFormes"));
    e.essaiFormes = true;
    CHECK(Etat::fromJson(e.toJson(), 0).essaiFormes);
    CHECK(!Etat::fromJson(Json::parse(R"({"essaiFormes":1})"), 0).essaiFormes);
    const uint16_t jouables = outremonde::formesJouables();
    CHECK((jouables & outremonde::formeBit(outremonde::Forme::Mini)) != 0);
    CHECK((jouables & outremonde::formeBit(outremonde::Forme::Nova)) == 0);
    for (int i = 1; i < outremonde::kFormes; ++i)
        CHECK(((jouables & outremonde::formeBit(static_cast<outremonde::Forme>(i))) != 0) == outremonde::formeInfo(static_cast<outremonde::Forme>(i)).ready);
    oublier();
    {
        Jeu jeu(960, 540);
        jeu.app.pushScene(makeOutremonde(*jeu.g));
        jeu.app.runFrames(20);
        GameScene* game = jeu.visite();
        CHECK(game && game->world() && game->outremondePartie());
        if (!game || !game->world()) return;
        const uint16_t siennes = game->outremondeSaveData().formes.owned;
        auto ordre = [&] {
            game->outremondeOrder(Commande::adminFormes(-1).pack());
            CHECK(game->outremondeLeaving());
            jeu.app.runFrames(60);
            game = jeu.visite();
            CHECK(game && game->world() && game->outremondePartie());
            return game && game->world() && game->outremondePartie();
        };
        // Not an administrator: the mark is kept (a replay, a save written by hand), nothing is given.
        if (!ordre()) return;
        CHECK(game->outremondePartie()->etat.essaiFormes);
        CHECK(game->world()->player().formes().owned == siennes);
        if (!ordre()) return;
        CHECK(!game->outremondePartie()->etat.essaiFormes);
        // An administrator: the folder is in the list; on trial, every playable form, her own forms kept in the save.
        CHECK(jeu.admin());
        CHECK(jeu.pause());
        jeu.g->ui.setFocus("pause/omadmin");
        jeu.appuyer(SDL_SCANCODE_RETURN, SDLK_RETURN);
        jeu.app.runFrames(6);
        CHECK(jeu.ouverte());
        CHECK(jeu.g->ui.navigable("omadmin/foldFormes de Nova"));
        // 2.238: filed by region, then by kind: a region's kinds show once it is open.
        CHECK(jeu.g->ui.navigable("omadmin/foldLes Racines suspendues"));
        CHECK(!jeu.g->ui.navigable("omadmin/foldLes Racines suspendues/Boss"));
        jeu.g->ui.setFocus("omadmin/foldLes Racines suspendues");
        jeu.appuyer(SDL_SCANCODE_RETURN, SDLK_RETURN);
        jeu.app.runFrames(4);
        CHECK(jeu.g->ui.navigable("omadmin/foldLes Racines suspendues/Boss"));
        jeu.app.popScene();
        jeu.app.popScene();
        jeu.app.runFrames(3);
        game = jeu.visite();
        if (!game || !ordre()) return;
        CHECK(game->outremondePartie()->etat.essaiFormes);
        CHECK(game->world()->player().formes().owned == (siennes | jouables));
        CHECK(game->outremondeSaveData().formes.owned == siennes);
        if (!ordre()) return;
        CHECK(game->world()->player().formes().owned == siennes);
    }
    oublier();
}
