// L'Outremonde, étape 5 « Compagnons », its badge in the real game loop (headless): its fixed place at the bottom right,
// off the blocks of the HUD, the form's badge and Nova, a guardian awake or not; the companion's name never translated.
// Its rules: test_outremonde_compagnons.cpp.

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "engine/rendering/Renderer.h"
#include "engine/rendering/Text.h"
#include "game/GameServices.h"
#include "game/companion/Companion.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/Hud.h"
#include "game/outremonde/Base.h"
#include "game/outremonde/Compagnons.h"
#include "game/outremonde/Niche.h"
#include "game/outremonde/Formes.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "game/outremonde/Vif.h"
#include "tests/TestFramework.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/OutremondeCompagnons.h"
#include "ui/screens/TutorialScenes.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

namespace {
struct Drawn {
    std::string text;
    Rect box;
};

bool inside(const Rect& r, const Rect& box, float tol = 0.5f) {
    return r.x >= box.x - tol && r.y >= box.y - tol && r.right() <= box.right() + tol && r.bottom() <= box.bottom() + tol;
}
bool touching(const Rect& a, const Rect& b) {
    return !a.empty() && !b.empty() && a.x < b.right() - 0.5f && b.x < a.right() - 0.5f && a.y < b.bottom() - 0.5f && b.y < a.bottom() - 0.5f;
}

/// A visit in the real scene, a companion along, Mini owned (the form's badge is drawn), the vif's bar filled.
struct Visit {
    Application app;
    std::unique_ptr<GameServices> g;
    GameScene* game = nullptr;
    std::vector<Drawn> drawn;
    Companion was_;

    bool hadFile_ = false;

    /// `others`: hatched too, resting (the niche, the whistle).
    Visit(const std::string& species, const std::string& name, const std::vector<std::string>& others = {}) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        forget();
        hadFile_ = std::filesystem::exists(Paths::savesDir() / "companion.json");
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
        language("fr");
        app.text().setListener([this](std::string_view s, const Rect& box, const Rect&) {
            if (drawn.size() > 20000) drawn.clear();
            drawn.push_back({std::string(s), box});
        });
        was_ = g->companion;
        for (const std::string& id : others) {
            g->companion.choose(id);
            g->companion.hatched = true;
            g->companion.name.clear();
        }
        g->companion.choose(species);
        g->companion.hatched = true;
        g->companion.shown = true;
        g->companion.name = name;
        outremonde::Save s;
        s.visited = {"seuil"};
        s.formes.owned = outremonde::formeBit(outremonde::Forme::Mini);
        s.vif.points = outremonde::seuil(3) + 200;
        s.vif.dits = 7;
        CHECK(s.write());
        std::unique_ptr<Scene> scene = makeOutremonde(*g);
        game = static_cast<GameScene*>(scene.get());
        if (scene) app.pushScene(std::move(scene));
        app.runFrames(20);
    }
    ~Visit() {
        while (app.topScene()) {
            app.popScene();
            app.runFrames(2);
        }
        app.text().setListener(nullptr);
        app.onSceneRender = nullptr;
        g->companion = was_;
        // (a companion called at the niche is written to the profile's file: as it was before)
        std::error_code ec;
        if (hadFile_) was_.save();
        else std::filesystem::remove(Paths::savesDir() / "companion.json", ec);
        language("fr");
        g.reset();
        app.shutdown();
        forget();
    }
    static void forget() {
        std::error_code ec;
        std::filesystem::remove(outremonde::Save::file(), ec);
    }
    void language(const char* code) {
        g->settings.language = code;
        g->applySettings();
    }
    void size(int w, int h) {
        app.setWindowSize(w, h);
        app.renderer().refreshOutputSize();
        app.runFrames(3);
    }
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
        app.runFrames(3);
    }
    bool click(const std::string& id) {
        Rect r;
        if (!g->ui.navigableRect(id, r)) return false;
        const Vec2 c = r.center();
        SDL_Event move{};
        move.type = SDL_EVENT_MOUSE_MOTION;
        move.motion.x = c.x;
        move.motion.y = c.y;
        move.motion.xrel = 2;
        SDL_PushEvent(&move);
        app.runFrames(2);
        SDL_Event down{};
        down.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        down.button.button = SDL_BUTTON_LEFT;
        down.button.down = true;
        down.button.x = c.x;
        down.button.y = c.y;
        SDL_PushEvent(&down);
        SDL_Event up = down;
        up.type = SDL_EVENT_MOUSE_BUTTON_UP;
        up.button.down = false;
        SDL_PushEvent(&up);
        app.runFrames(3);
        return true;
    }
    bool open() { return app.topScene() != game; }
    void shot(const std::string& path) {
        for (int ahead = 0; ahead < 3; ++ahead) app.scheduledScreenshots.emplace_back(static_cast<int>(app.frameIndex()) + ahead, path);
        app.runFrames(3);
        app.scheduledScreenshots.clear();
    }
    GameWorld& w() { return *game->world(); }
    Rect screen() { return {0.0f, 0.0f, g->ui.screenW(), g->ui.screenH()}; }
    std::vector<Drawn> image() {
        drawn.clear();
        app.runFrames(1);
        return drawn;
    }
    /// The badge of this frame: on the screen, off every block of the HUD, off the form's badge, off Nova; its texts in it.
    void checkBadge(const char* what, const std::string& title) {
        w().messages().clear();
        app.runFrames(3);
        const std::vector<Drawn> texts = image();
        const Rect badge = game->companionBadge();
        const auto where = [&](const char* fault) { std::printf("  %s — %s : %.0f x %.0f, %s\n", fault, what, g->ui.screenW(), g->ui.screenH(), g->settings.language.c_str()); };
        CHECK(!badge.empty());
        if (badge.empty()) return;
        if (!inside(badge, screen())) where("badge hors de l'écran");
        CHECK(inside(badge, screen()));
        // Its corner: at the bottom, on the right half.
        CHECK(badge.bottom() > g->ui.screenH() - g->ui.s(40));
        CHECK(badge.center().x > g->ui.screenW() * 0.5f);
        for (int k = 0; k < Hud::kFadeBlocks; ++k) {
            if (touching(badge, game->hud().drawn(k))) where("badge sur un bloc du HUD");
            CHECK(!touching(badge, game->hud().drawn(k)));
        }
        const Rect form = game->formesHud().badge();
        CHECK(!form.empty());
        CHECK(!touching(badge, form));
        const Rect nova = game->companionBadgeNova();
        if (touching(badge, nova)) where("badge sur Nova");
        CHECK(!touching(badge, nova));
        int in = 0;
        bool named = false;
        for (const Drawn& d : texts) {
            if (!touching(d.box, badge)) continue;
            ++in;
            if (!inside(d.box, badge, 1.0f)) where("texte qui sort du badge");
            CHECK(inside(d.box, badge, 1.0f));
            named = named || d.text == title;
        }
        CHECK(in >= 2);  // its title, what it does now
        if (!named) where("titre du badge");
        CHECK(named);
    }
};
}  // namespace

TEST_CASE("outremonde compagnons écrans: the badge — its corner at the bottom right, off the HUD, the form's badge and Nova, a guardian awake or not") {
    Visit v("pyralis", "");
    CHECK(v.game && v.game->world() && v.game->outremondePartie());
    if (!v.game || !v.game->world()) return;
    CHECK(v.game->outremondeCompanions().active());
    const std::pair<int, int> sizes[] = {{960, 540}, {1280, 720}};
    for (const char* lang : {"fr", "en"}) {
        v.language(lang);
        const std::string title = std::string(lang) == "fr" ? "Braise · Attaquant · niv. 1" : "Braise · Striker · lv. 1";
        for (const auto& [wide, high] : sizes) {
            v.size(wide, high);
            v.checkBadge("au Seuil", title);
        }
    }
    // The guardian awake: its bar comes, the badge stays in its corner, off the bar.
    Enemy* guardian = nullptr;
    for (auto& e : v.w().enemies())
        if (e->def().isBoss) guardian = e.get();
    CHECK(guardian != nullptr);
    if (!guardian) return;
    v.w().player().setInvulnerable(100000.0f);
    v.w().player().teleportTo({guardian->box.center().x - 150.0f, guardian->box.bottom()});
    v.app.runFrames(4);
    guardian->wake(v.w());
    v.app.runFrames(40);
    CHECK(guardian->alive() && !guardian->dormant());
    for (const char* lang : {"fr", "en"}) {
        v.language(lang);
        const std::string title = std::string(lang) == "fr" ? "Braise · Attaquant · niv. 1" : "Braise · Striker · lv. 1";
        for (const auto& [wide, high] : sizes) {
            v.size(wide, high);
            v.w().player().teleportTo({guardian->box.center().x - 150.0f, v.w().player().box.bottom()});
            CHECK(!v.game->hud().drawn(static_cast<int>(HudElement::Boss)).empty());
            v.checkBadge("gardien éveillé", title);
        }
    }
}

TEST_CASE("outremonde compagnons écrans: the companion's name is shown as its player wrote it, in English too — « Clé » is not « Key »") {
    Visit v("lumi", "Clé");
    if (!v.game || !v.game->world()) return;
    CHECK(i18n::tr("Clé") == "Clé");
    v.language("en");
    CHECK(i18n::tr("Clé") == "Key");  // the word of the dictionary, where it is one
    v.size(1280, 720);
    v.w().messages().clear();
    v.app.runFrames(3);
    bool badge = false, translated = false;
    for (const Drawn& d : v.image()) {
        badge = badge || d.text == "Clé · Scout · lv. 1";
        translated = translated || d.text.find("Key ·") != std::string::npos;
    }
    CHECK(badge);
    CHECK(!translated);
    // The sentence said when the visit starts, and a treat's answer.
    std::string avis;
    outremonde::Save save;
    CHECK(v.game->outremondeCompanions().feed(save, avis));
    CHECK(avis.starts_with("Clé "));
    CHECK(i18n::tr(avis) == avis);
}

TEST_CASE("outremonde compagnons écrans: in English, what a companion says on arrival is whole — its name, its role and what it does, for the eight roles") {
    Visit v("lumi", "");
    if (!v.game || !v.game->world()) return;
    v.language("en");
    v.app.runFrames(3);
    static outremonde::Save save;
    for (const outremonde::RoleInfo& r : outremonde::roles()) {
        if (!r.inService) continue;
        Companion c;
        c.species = r.species;
        c.hatched = true;
        v.w().messages().clear();
        v.game->outremondeCompanions().start(v.w(), c, true, save);
        CHECK(v.w().messages().size() == 1);
        if (v.w().messages().empty()) continue;
        const std::string said = v.w().messages().back().text;
        const std::string role = i18n::tr(r.name), text = i18n::tr(r.text);
        CHECK(role != r.name);  // the dictionary has each of them, whole
        CHECK(text != r.text);
        const std::string whole = c.displayName() + " · " + role + ": " + text;
        if (said != whole) std::printf("  dit : « %s »\n  attendu : « %s »\n", said.c_str(), whole.c_str());
        CHECK(said == whole);
        CHECK(i18n::tr(said) == said);  // drawn as it stands
        // Its badge and the pause's line name it the same way.
        v.app.runFrames(3);
        bool badge = false;
        const std::string title = c.displayName() + " · " + role;
        for (const Drawn& d : v.image()) badge = badge || d.text.starts_with(title);
        if (!badge) std::printf("  badge : « %s… » pas dessiné\n", title.c_str());
        CHECK(badge);
    }
    Companion lumi;
    lumi.species = "lumi";
    lumi.hatched = true;
    v.game->outremondeCompanions().start(v.w(), lumi, true, save);
}

TEST_CASE("outremonde compagnons écrans: the real scene steps the role — the companion follows Nova, and Braise spits at a creature") {
    Visit v("pyralis", "");
    if (!v.game || !v.game->world()) return;
    OutremondeCompanions& oc = v.game->outremondeCompanions();
    CHECK(oc.active());
    CHECK(static_cast<bool>(v.w().blowGuard));
    Player& p = v.w().player();
    p.setInvulnerable(100000.0f);
    // Beside a creature of the world, awake or not: an ember leaves within its period.
    const Enemy* proche = nullptr;
    for (const auto& e : v.w().enemies())
        if (e->alive() && !e->def().isBoss && (!proche || std::abs(e->center().x - p.center().x) < std::abs(proche->center().x - p.center().x))) proche = e.get();
    CHECK(proche != nullptr);
    if (!proche) return;
    p.teleportTo({proche->box.center().x - 120.0f, proche->box.bottom()});
    v.app.runFrames(30 * 8);
    const outremonde::Worker& k = oc.roles().workers().front();
    CHECK(std::abs(k.pos.x - p.center().x) < 260.0f && std::abs(k.pos.y - p.center().y) < 260.0f);  // it came along: stepped by the scene
    CHECK(k.acts >= 1 || !proche->alive());
}

TEST_CASE("outremonde compagnons écrans: Ondine and a bag at its greatest — her arrival says so, and the pause's line follows the last pocket at once") {
    Visit v("aethra", "");
    if (!v.game || !v.game->world() || !v.w().outremonde) return;
    OutremondeCompanions& oc = v.game->outremondeCompanions();
    CHECK(oc.active());
    outremonde::Partie& partie = *v.w().outremonde;
    // Three pockets used: she lends her six slots.
    partie.etat.capacite = outremonde::kSacMax - 6;
    v.app.runFrames(3);
    CHECK(oc.lent() == 6);
    // The last pocket, used from the pause (a still step, no frame of the game): nothing left to lend, known at once.
    partie.etat.capacite = outremonde::kSacMax;
    v.game->outremondeOrder(0);
    CHECK(oc.lent() == 0);
    // Her arrival with that bag: not the « +6 cases » of her role.
    static outremonde::Save save;
    for (const char* code : {"fr", "en"}) {
        v.language(code);
        v.w().messages().clear();
        oc.start(v.w(), v.g->companion, true, save);
        CHECK(v.w().messages().size() == 1);
        if (v.w().messages().empty()) continue;
        const std::string said = v.w().messages().back().text;
        if (!said.ends_with(i18n::tr("Sac déjà au maximum"))) std::printf("  dit : « %s »\n", said.c_str());
        CHECK(said.ends_with(i18n::tr("Sac déjà au maximum")));
        CHECK(said.find("+6") == std::string::npos);
        CHECK(i18n::tr(said) == said);  // drawn as it stands
    }
    CHECK(i18n::tr("Sac déjà au maximum") != "Sac déjà au maximum");  // (English is the language left by the loop)
}

TEST_CASE("outremonde compagnons écrans: a hint wider than the screen is made smaller, then put on lines — its bubble stays on screen") {
    Visit v("lumi", "");
    if (!v.game || !v.game->world()) return;
    std::string wide;
    for (int i = 0; i < 16; ++i) wide += "Outremonde et Racines suspendues ";
    for (const auto& [w, h] : {std::pair{1280, 720}, std::pair{960, 540}}) {
        v.size(w, h);
        v.w().messages().clear();
        v.w().hint(wide, 6.0f);
        v.app.runFrames(12);
        const std::vector<Drawn> texts = v.image();
        CHECK(!v.game->hud().hintRects().empty());
        for (const Rect& r : v.game->hud().hintRects()) {
            if (!inside(r, v.screen())) std::printf("  bulle hors de l'écran en %d x %d : %.0f..%.0f sur %.0f\n", w, h, r.x, r.right(), v.g->ui.screenW());
            CHECK(inside(r, v.screen()));
        }
        for (const Drawn& d : texts)
            if (d.text.starts_with("Outremonde et Racines")) CHECK(inside(d.box, v.screen(), 1.0f));
    }
}

TEST_CASE("outremonde compagnons écrans: nothing of a role in a level of the campaign, a companion along or not") {
    Visit v("glacior", "");  // (its visit is left below: only its services are used)
    while (v.app.topScene()) {
        v.app.popScene();
        v.app.runFrames(2);
    }
    v.game = nullptr;
    std::unique_ptr<Scene> scene = makeGameScene(*v.g, "sylvanox_01");
    GameScene* game = static_cast<GameScene*>(scene.get());
    v.app.pushScene(std::move(scene));
    v.app.runFrames(30);
    CHECK(game->world() != nullptr);
    if (!game->world()) return;
    CHECK(!game->outremondeCompanions().active());
    CHECK(!static_cast<bool>(game->world()->blowGuard));
    CHECK(game->companionBadge().empty());
}

TEST_CASE("outremonde compagnons écrans: the niche's screen — opened by Interact, texts measured, every stop reached; « Emmener » by the keys, the collar by the mouse; both sizes, both languages") {
    for (const char* lang : {"fr", "en"})
        for (const int height : {540, 720}) {
            Visit v("lumi", "Clé", {"sylvanox", "glacior", "pyralis", "aethra", "noyau"});
            if (!v.game || !v.game->world() || !v.game->outremondePartie() || !v.game->outremondePartie()->base) return;
            v.language(lang);
            v.size(height * 16 / 9, height);
            const auto where = [&](const char* fault, const std::string& what = {}) { std::printf("  %s — %s, %d : %s\n", fault, lang, height, what.c_str()); };
            outremonde::Partie& p = *v.game->outremondePartie();
            outremonde::Base& b = *p.base;
            b.etat.vue = true;  // the first visit's sentence already said (as test_outremonde_base.cpp): it holds the hand back
            OutremondeCompanions& oc = v.game->outremondeCompanions();
            CHECK(oc.residents().size() == 6);
            // The niche bought before, put down on her plot (an order, as the base's screen gives it); Nova in front of it.
            CHECK(p.etat.sac.ajouter(p.catalogue(), outremonde::kNiche, 1) == 0);
            CHECK(p.etat.sac.ajouter(p.catalogue(), outremonde::kCollier, 1) == 0);
            int slot = -1;
            for (int i = 0; i < p.etat.sac.taille(); ++i)
                if (p.etat.sac.cases[static_cast<size_t>(i)].id == outremonde::kNiche) slot = i;
            const Rect cell = b.caseRect(0, 0);
            v.w().startAt({cell.center().x + cell.w * 0.5f, cell.bottom()});
            v.app.runFrames(20);
            v.game->outremondeOrder(outremonde::poser(slot, 0, 0).pack());
            CHECK(outremonde::niche(v.w()).has_value());
            v.app.runFrames(10);
            CHECK(outremonde::aLaNiche(v.w()));
            // (COSMIC_NICHE_SHOTS=<folder>: the captures asked with the step, at 960 × 540)
            const char* shots = std::getenv("COSMIC_NICHE_SHOTS");
            if (shots) setTutorialResources(&v.app.resources());  // the companions' own sheets, as the game sets them
            struct Unset {
                ~Unset() { setTutorialResources(nullptr); }
            } unset;
            if (shots && height == 540) v.shot(std::string(shots) + "/niche_monde_avant_" + lang + ".png");
            const std::vector<Drawn> before = v.image();
            v.key(SDL_SCANCODE_E, SDLK_E);
            v.app.runFrames(12);
            CHECK(v.open());
            if (!v.open()) {
                where("la niche ne s'ouvre pas");
                continue;
            }
            if (shots && height == 540) v.shot(std::string(shots) + "/niche_" + lang + ".png");
            // Its texts: on the screen, none over another.
            std::vector<Drawn> mine;
            for (const Drawn& d : v.image()) {
                const bool behind = std::any_of(before.begin(), before.end(), [&](const Drawn& a) {
                    return a.text == d.text && std::abs(a.box.x - d.box.x) < 1.0f && std::abs(a.box.y - d.box.y) < 1.0f;
                });
                if (!behind && d.box.w > 0.0f) mine.push_back(d);
            }
            CHECK(mine.size() >= 6 + 6 + 5);  // six names, six states, the title, the help, the chosen one, its role, the buttons
            for (size_t i = 0; i < mine.size(); ++i) {
                if (!inside(mine[i].box, v.screen())) where("texte hors de l'écran", mine[i].text);
                CHECK(inside(mine[i].box, v.screen()));
                for (size_t j = i + 1; j < mine.size(); ++j) {
                    if (touching(mine[i].box, mine[j].box)) where("textes l'un sur l'autre", mine[i].text + " / " + mine[j].text);
                    CHECK(!touching(mine[i].box, mine[j].box));
                }
            }
            // The player's own name, as written; the others' in their language of origin too (names are not translated).
            const auto shown = [&](const std::string& part) {
                for (const Drawn& d : v.image())
                    if (d.text.find(part) != std::string::npos) return true;
                return false;
            };
            CHECK(shown("Clé · "));
            CHECK(shown("Mousse · "));
            // Its stops: all there, on the screen, none over another, each text of a button inside it.
            std::vector<std::string> stops;
            for (int i = 0; i < 6; ++i) stops.push_back("omniche/c" + std::to_string(i));
            for (const char* id : {"omniche/take", "omniche/role", "omniche/close"}) stops.emplace_back(id);
            std::vector<Rect> rects;
            for (const std::string& id : stops) {
                Rect r;
                const bool there = v.g->ui.navigableRect(id, r);
                if (!there) where("arrêt absent", id);
                CHECK(there);
                CHECK(inside(r, v.screen()));
                for (const Rect& o : rects) CHECK(!touching(r, o));
                rects.push_back(r);
            }
            for (const Drawn& d : mine)
                for (size_t i = 6; i < rects.size(); ++i)
                    if (touching(d.box, rects[i])) {
                        if (!inside(d.box, rects[i], 1.0f)) where("texte qui sort de son bouton", d.text);
                        CHECK(inside(d.box, rects[i], 1.0f));
                    }
            // Every stop reached by the arrows alone, from the first: down the list, across, then the buttons.
            {
                std::set<std::string> reached;
                const auto note = [&] {
                    for (const std::string& id : stops)
                        if (v.g->ui.focused(id)) reached.insert(id);
                };
                note();
                for (const SDL_Scancode sc : {SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, SDL_SCANCODE_RIGHT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_UP, SDL_SCANCODE_UP,
                                              SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_UP, SDL_SCANCODE_UP, SDL_SCANCODE_UP}) {
                    v.key(sc, sc == SDL_SCANCODE_DOWN ? SDLK_DOWN : sc == SDL_SCANCODE_UP ? SDLK_UP : sc == SDL_SCANCODE_LEFT ? SDLK_LEFT : SDLK_RIGHT);
                    note();
                }
                // (« Emmener » and the collar's button are off while the one along is chosen: seven stops to reach)
                for (const std::string& id : stops)
                    if (id != "omniche/take" && id != "omniche/role" && !reached.count(id)) where("arrêt jamais atteint", id);
                CHECK(reached.size() >= 7);
                v.g->ui.setFocus("omniche/c0");
                v.app.runFrames(2);
            }
            // The keys: on the one along first; down to Mousse, Enter chooses it, Enter on « Emmener ».
            CHECK(v.g->ui.focused("omniche/c0"));
            v.key(SDL_SCANCODE_DOWN, SDLK_DOWN);
            CHECK(v.g->ui.focused("omniche/c1"));
            v.key(SDL_SCANCODE_RETURN, SDLK_RETURN);  // chosen: the keys are on « Emmener »
            CHECK(v.g->ui.focused("omniche/take"));
            v.key(SDL_SCANCODE_RETURN, SDLK_RETURN);
            CHECK(oc.active());
            if (oc.roles().workers().front().species != "sylvanox") where("Emmener au clavier", oc.roles().workers().front().species + " / " + oc.answer());
            CHECK(oc.roles().workers().front().species == "sylvanox");
            CHECK(v.g->companion.species == "sylvanox");
            CHECK(shown(std::string(lang) == std::string("fr") ? "Mousse te rejoint : Soigneur." : "Mousse joins you: Healer."));
            CHECK(v.open());
            // The mouse: « Mettre le collier » — Mousse wears it, the bag has none left.
            CHECK(v.click("omniche/role"));
            CHECK(v.game->outremondeSaveData().companions.collars.count("sylvanox") == 1);
            CHECK(p.etat.sac.compte(outremonde::kCollier) == 0);
            CHECK(oc.roles().workers().front().role == outremonde::Role::Soigneur);
            // Then Clé chosen, « Apprendre son rôle »: Mousse scouts from now on.
            CHECK(v.click("omniche/c0"));
            CHECK(v.click("omniche/role"));
            CHECK(oc.roles().workers().front().role == outremonde::Role::Eclaireur);
            CHECK(v.game->outremondeSaveData().companions.worn("sylvanox") == outremonde::Role::Eclaireur);
            CHECK(shown(std::string(lang) == std::string("fr") ? "Mousse devient Éclaireur." : "Mousse becomes Scout."));
            if (shots && height == 540) v.shot(std::string(shots) + "/niche_collier_" + lang + ".png");
            // Ondine chosen: her role is taught to nobody — the button is off, nothing changes.
            CHECK(v.click("omniche/c4"));
            v.click("omniche/role");
            CHECK(oc.roles().workers().front().role == outremonde::Role::Eclaireur);
            // Mousse itself chosen: « Reprendre son rôle », then Clé's again — as often as wanted.
            CHECK(v.click("omniche/c1"));
            CHECK(v.click("omniche/role"));
            CHECK(oc.roles().workers().front().role == outremonde::Role::Soigneur);
            CHECK(v.click("omniche/c0"));
            CHECK(v.click("omniche/role"));
            CHECK(oc.roles().workers().front().role == outremonde::Role::Eclaireur);
            // The texts again, after the answers: still none over another.
            const std::vector<Drawn> after = v.image();
            std::vector<Drawn> now;
            for (const Drawn& d : after) {
                const bool behind = std::any_of(before.begin(), before.end(), [&](const Drawn& a) {
                    return a.text == d.text && std::abs(a.box.x - d.box.x) < 1.0f && std::abs(a.box.y - d.box.y) < 1.0f;
                });
                if (!behind && d.box.w > 0.0f) now.push_back(d);
            }
            for (size_t i = 0; i < now.size(); ++i)
                for (size_t j = i + 1; j < now.size(); ++j) {
                    if (touching(now[i].box, now[j].box))
                        where("textes l'un sur l'autre (après)", now[i].text + " / " + now[j].text +
                              std::format(" [{:.1f},{:.1f} {:.1f}x{:.1f}] [{:.1f},{:.1f} {:.1f}x{:.1f}]", now[i].box.x, now[i].box.y, now[i].box.w,
                                          now[i].box.h, now[j].box.x, now[j].box.y, now[j].box.w, now[j].box.h));
                    CHECK(!touching(now[i].box, now[j].box));
                }
            // Escape closes; the badge names the companion called and the role it learnt.
            v.key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
            v.app.runFrames(6);
            CHECK(!v.open());
            if (shots && height == 540) v.shot(std::string(shots) + "/niche_monde_" + lang + ".png");
            v.checkBadge("après la niche", "Mousse · " + i18n::tr("Éclaireur") + " · " + (std::string(lang) == "fr" ? "niv. 1" : "lv. 1"));
        }
}
