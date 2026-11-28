// §43 (docs/RAIDS.md): the end of a raid. After its films, an end screen says how it ended, offers its results and
// counts down to the home screen by itself (« Continuer », Échap, B: at once); a test goes back where it was launched.
// Its parts measured at 1280 x 720 and 1920 x 1080, in French and in English: inside the screen, never over one another.
// And the film of the arena's entry: once per event (noted at once: a reconnection does not play it again), kept by the
// progression and its copies.

#include <SDL3/SDL.h>

#include <filesystem>
#include <memory>
#include <string>

#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "game/GameServices.h"
#include "game/online/ProgressMerge.h"
#include "game/progression/Progression.h"
#include "tests/TestFramework.h"
#include "ui/screens/AsterionFilm.h"
#include "ui/screens/Navigation.h"

using namespace cosmic;

namespace {

/// A screen under the end screen (a test's raid screen): it only draws.
class Under : public Scene {
public:
    void render(float) override {}
};

struct Rig {
    Application app;
    std::unique_ptr<GameServices> g;
    bool ok = false;
    Rig() {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        AppConfig cfg;
        cfg.headless = true;
        cfg.width = 1280;
        cfg.height = 720;
        cfg.vsync = false;
        ok = app.init(cfg);
        app.headlessDt = 1.0f / 10.0f;
        g = std::make_unique<GameServices>(app);
        g->loadAll();
        app.onSceneRender = [this](bool covered) { g->ui.sceneInput = !covered; };
        g->progression.tutorial = "finished";
        g->progression.asterionFilmSeen = true;
        g->settings.gameplay.attractTrailer = false;
        app.pushScene(makeMainMenu(*g));
        app.runFrames(3);
    }
    ~Rig() {
        app.shutdown();
        app.onSceneRender = nullptr;
        std::error_code ec;
        std::filesystem::remove(Paths::savesDir() / "progress.json", ec);
    }
};

bool overlaps(const Rect& a, const Rect& b) {
    return a.x < b.right() - 0.5f && b.x < a.right() - 0.5f && a.y < b.bottom() - 0.5f && b.y < a.bottom() - 0.5f;
}

}  // namespace

TEST_CASE("raid end (§43): the end screen says the outcome, offers its results, counts down to the home screen by itself; its buttons measured") {
    Rig r;
    CHECK(r.ok);
    RaidEndInfo info;
    info.eventId = "00000000-0000-4000-8000-000000000001";
    info.outcome = "defaite_temps";
    info.lines = {"Le Cœur d'Asterion est encore debout à la fin du raid : Asterion survit.",
                  "Les résultats comptent dès que le serveur les a validés : contributions, classements et récompenses dans « Résultats du raid »."};
    r.app.switchScene(makeRaidEnd(*r.g, info), 0.0f);
    r.app.runFrames(3);
    UIContext& ui = r.g->ui;
    for (auto size : {std::pair<int, int>{1280, 720}, std::pair<int, int>{1920, 1080}})
        for (Language lang : {Language::French, Language::English}) {
            r.app.setWindowSize(size.first, size.second);
            r.app.renderer().refreshOutputSize();
            i18n::setLanguage(lang);
            r.app.runFrames(2);
            Rect cont, res;
            CHECK(ui.navigableRect("raidend/continue", cont));
            CHECK(ui.navigableRect("raidend/results", res));
            const Rect screen{0, 0, ui.screenW(), ui.screenH()};
            CHECK(screen.containsRect(cont));
            CHECK(screen.containsRect(res));
            CHECK(!overlaps(cont, res));
            CHECK(ui.text().measure(i18n::tr("Résultats du raid"), FontFace::Bold, ui.s(14)).x <= res.w);
        }
    i18n::setLanguage(Language::French);
    r.app.setWindowSize(1280, 720);
    r.app.renderer().refreshOutputSize();
    // Still there before its time…
    r.app.runFrames((kRaidEndSeconds - 2) * 10);
    CHECK(ui.navigable("raidend/continue"));
    // …then the home screen, by itself (nobody waits).
    r.app.runFrames(60);
    CHECK(!ui.navigable("raidend/continue"));
    CHECK(r.app.sceneCount() == 1);
}

TEST_CASE("raid end (§43): « Continuer » at once; a test goes back where it was launched (its raid screen left too)") {
    Rig r;
    CHECK(r.ok);
    // A test: [menu, the test's screen, the end screen] → « Continuer » (Entrée, its focus) → the menu again.
    r.app.pushScene(std::make_unique<Under>());
    int back = 0;
    RaidEndInfo info;
    info.outcome = "victoire";
    info.test = true;
    info.lines = {"Test : rien n'est compté ni envoyé."};
    info.back = [&] {
        ++back;
        r.app.popScene();  // the test's own way back: its screen left
    };
    r.app.pushScene(makeRaidEnd(*r.g, info));
    r.app.runFrames(3);
    CHECK(r.app.sceneCount() == 3);
    CHECK(r.g->ui.navigable("raidend/continue"));
    CHECK(!r.g->ui.navigable("raidend/results"));  // a test: no results on a server
    SDL_Event down{};
    down.type = SDL_EVENT_KEY_DOWN;
    down.key.scancode = SDL_SCANCODE_RETURN;
    down.key.key = SDLK_RETURN;
    down.key.down = true;
    SDL_PushEvent(&down);
    r.app.runFrames(2);
    SDL_Event up = down;
    up.type = SDL_EVENT_KEY_UP;
    up.key.down = false;
    SDL_PushEvent(&up);
    r.app.runFrames(4);
    CHECK(back == 1);
    CHECK(r.app.sceneCount() == 1);
}

TEST_CASE("raid end (§43): the film of the arena's entry — once per event, noted at once, kept by the progression and its copies") {
    Rig r;
    CHECK(r.ok);
    asterionfilm::autoplayHeadless = true;
    r.g->progression.asterionIntroEvents.clear();
    CHECK(asterionfilm::arenaIntroDue(*r.g, "ev-a"));
    CHECK(!asterionfilm::arenaIntroDue(*r.g, ""));  // a test: no event, no film
    asterionfilm::arenaIntroSeen(*r.g, "ev-a");
    CHECK(!asterionfilm::arenaIntroDue(*r.g, "ev-a"));  // a reconnection: not again
    CHECK(asterionfilm::arenaIntroDue(*r.g, "ev-b"));   // another event: once more
    asterionfilm::arenaIntroSeen(*r.g, "ev-a");
    CHECK(r.g->progression.asterionIntroEvents.size() == 1);
    // Skippable at once: a film with its usual controls, its close told.
    bool closed = false;
    auto film = asterionfilm::makeArenaIntro(*r.g, [&](bool) { closed = true; });
    CHECK(film != nullptr);
    film.reset();
    // Kept: written and read back, the newest kIntroEventsKept, a copy's merged.
    for (int i = 0; i < 40; ++i) asterionfilm::arenaIntroSeen(*r.g, "ev-" + std::to_string(i));
    CHECK(r.g->progression.asterionIntroEvents.size() == Progression::kIntroEventsKept);
    CHECK(r.g->progression.asterionIntroEvents.back() == "ev-39");
    Progression p;
    p.fromJson(r.g->progression.toJson());
    CHECK(p.asterionIntroEvents == r.g->progression.asterionIntroEvents);
    const Json merged = mergeProgressJson(Json{{"asterionIntroEvents", {"a"}}}, Json{{"asterionIntroEvents", {"b"}}, {"asterionAftermath", true}});
    Progression m;
    m.fromJson(merged);
    CHECK(m.asterionIntroEvents.size() == 2);
    CHECK(m.asterionFallUnlocked);  // the fall unlocked on either side (its key of 2.81)
    asterionfilm::autoplayHeadless = false;
    (void)closed;
}
