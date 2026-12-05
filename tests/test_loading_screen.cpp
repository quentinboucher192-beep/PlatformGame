// 2.126 — opening a run to watch never blocks the main thread (ui/screens/LoadingScreen.h, docs/GHOST_RACING.md
// § « Lecteur de replay avancé »):
//  * BackgroundLoad: the work on its own thread, its bar that only grows, « Annuler » that stops it at once;
//  * « Regarder le TAS » (tasui::watch) from a moment of its route: the viewer is there at once and draws its loading
//    screen while the worker reads the replay, builds the level and simulates up to that moment; the bar goes up to
//    100 %; the run then shown is the very state of the old synchronous path (the same step, the same digest), and so
//    is a jump back once the copies of the level are loaded off the main thread (ReplayPlayback::Options);
//  * « Annuler » (Échap) stops the worker and goes back at once;
//  * the loading screen at several window sizes, in French and English, its error too: nothing overlaps, everything
//    inside its panel and the window, every text translated.

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>
#include <string>
#include <thread>

#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "game/GameServices.h"
#include "game/gameplay/InputFrame.h"
#include "game/ghost/ReplayPlayback.h"
#include "game/online/LevelFingerprint.h"
#include "game/online/Replay.h"
#include "game/tas/TasFile.h"
#include "tests/TasFixtures.h"
#include "tests/TestFramework.h"
#include "ui/screens/LoadingScreen.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/TasCatalog.h"
#include "ui/screens/TasUi.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

namespace {

using Clock = std::chrono::steady_clock;
double msSince(Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); }

struct Rig {
    Application app;
    std::unique_ptr<GameServices> g;
    Rig(int w, int h, Language l = Language::French) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        AppConfig cfg;
        cfg.headless = true;
        cfg.width = w;
        cfg.height = h;
        cfg.vsync = false;
        app.init(cfg);
        app.headlessDt = 1.0f / 60.0f;
        g = std::make_unique<GameServices>(app);
        g->loadAll();
        app.onSceneRender = [this](bool covered) { g->ui.sceneInput = !covered; };
        g->progression.tutorial = "finished";
        g->settings.gameplay.attractTrailer = false;
        g->progression.asterionFilmSeen = true;
        g->settings.language = i18n::code(l);
        g->applySettings();
    }
    ~Rig() {
        tas::catalog().setRoot(tasRoot());
        i18n::stopAudit();
        app.shutdown();
        app.onSceneRender = nullptr;
        i18n::setLanguage(Language::French);
    }
};

void pressEscape(Application& app) {
    SDL_Event down{};
    down.type = SDL_EVENT_KEY_DOWN;
    down.key.scancode = SDL_SCANCODE_ESCAPE;
    down.key.key = SDLK_ESCAPE;
    down.key.down = true;
    SDL_PushEvent(&down);
    app.runFrames(1);
    SDL_Event up = down;
    up.type = SDL_EVENT_KEY_UP;
    up.key.down = false;
    SDL_PushEvent(&up);
}

bool overlaps(const Rect& a, const Rect& b) {
    const float w = std::min(a.right(), b.right()) - std::max(a.x, b.x), h = std::min(a.bottom(), b.bottom()) - std::max(a.y, b.y);
    return w > 0.75f && h > 0.75f;
}

/// The loading screen drawn last: every piece inside its panel, the panel inside the window, nothing over anything.
bool layoutOk(const char* where, float screenW, float screenH) {
    const LoadingPieces& P = loadingScreenPieces();
    bool ok = !P.items.empty();
    const Rect window{0, 0, screenW, screenH};
    if (!window.expanded(0.5f).containsRect(P.frame)) {
        std::fprintf(stderr, "  %s: the panel (%g,%g %gx%g) leaves the window\n", where, P.frame.x, P.frame.y, P.frame.w, P.frame.h);
        ok = false;
    }
    const Rect frame = P.frame.expanded(1.0f);
    for (size_t i = 0; i < P.items.size(); ++i) {
        const auto& [name, r] = P.items[i];
        if (!frame.containsRect(r)) {
            std::fprintf(stderr, "  %s: « %s » (%g,%g %gx%g) outside its panel\n", where, name.c_str(), r.x, r.y, r.w, r.h);
            ok = false;
        }
        for (size_t k = i + 1; k < P.items.size(); ++k)
            if (overlaps(r, P.items[k].second)) {
                std::fprintf(stderr, "  %s: « %s » over « %s »\n", where, name.c_str(), P.items[k].first.c_str());
                ok = false;
            }
    }
    return ok;
}

bool has(const char* piece) {
    for (const auto& [name, r] : loadingScreenPieces().items)
        if (name == piece) return true;
    return false;
}

/// The machine's record of tests/data/tas_sim23 as the level's TAS (nullptr when it is of another version: said).
const tas::TasRun* fixtureTas(GameServices& g) {
    if (!test::tasFixture(g.content, g.online.fingerprints())) return nullptr;
    tas::catalog().setRoot(test::tasFixtureRoot());
    return tas::catalog().tasFor(g, "sylvanox_01", RunCategory::AnyPercent);
}

}  // namespace

TEST_CASE("loading: the work runs on its own thread, its bar only grows, « Annuler » stops it at once") {
    {
        BackgroundLoad job;
        std::atomic<bool> onMain{true};
        const auto main = std::this_thread::get_id();
        job.start([&](BackgroundLoad::Progress& p) -> std::string {
            onMain = std::this_thread::get_id() == main;
            p.step("Lecture du replay", 0.0f, 0.5f);
            p.within(0.5f);
            p.within(0.2f);  // never backwards
            p.step("Avance jusqu'à " + loadingMoment(42.5), 0.5f, 1.0f);
            p.within(1.0f);
            return {};
        });
        while (!job.poll()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        CHECK(!onMain.load());
        CHECK(!job.failed());
        CHECK(job.fraction() >= 0.999f);
        CHECK(job.step() == "Avance jusqu'à 0:42,5");
        CHECK(!job.poll());  // once
    }
    {
        // A work that only stops when told: cancel() returns at once, nothing kept, « annulé ».
        BackgroundLoad job;
        std::atomic<int> rounds{0};
        job.start([&](BackgroundLoad::Progress& p) -> std::string {
            p.step("Avance jusqu'à 1:00,0", 0.0f, 1.0f);
            while (!p.cancelled()) {
                ++rounds;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            return {};
        });
        while (rounds.load() < 3) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        CHECK(job.running());
        const auto t0 = Clock::now();
        job.cancel();
        CHECK(msSince(t0) < 500.0);
        CHECK(!job.running());
        CHECK(job.failed());
        CHECK(job.error() == "Chargement annulé.");
    }
    {
        // An error is the work's own words; an exception is caught (never the game ended).
        BackgroundLoad job;
        job.start([](BackgroundLoad::Progress&) -> std::string { return "Ce niveau n'est pas installé dans votre jeu."; });
        while (!job.poll()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        CHECK(job.failed() && job.error() == "Ce niveau n'est pas installé dans votre jeu.");
        job.start([](BackgroundLoad::Progress&) -> std::string { throw std::runtime_error("disque"); });
        while (!job.poll()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        CHECK(job.failed() && job.error().find("disque") != std::string::npos);
    }
    CHECK(loadingMoment(0.0) == "0:00,0" && loadingMoment(85.417) == "1:25,4" && loadingMoment(600.04) == "10:00,0");
}

TEST_CASE("loading: « Regarder le TAS » from 1:05 opens at once, its bar goes to 100 %, the run is the synchronous path's state") {
    Rig rig(1600, 900);
    GameServices& g = *rig.g;
    const tas::TasRun* t = fixtureTas(g);
    if (!t) return;  // said by tasFixture()
    rig.app.pushScene(makeMainMenu(g));
    rig.app.runFrames(2);
    const size_t before = rig.app.sceneCount();
    constexpr double kAt = 65.0;
    // The click and the next image: the viewer is there, its loading screen drawn; the worker still runs.
    const auto t0 = Clock::now();
    CHECK(tasui::watch(g, *t, kAt));
    rig.app.runFrames(1);
    const double first = msSince(t0);
    CHECK(rig.app.sceneCount() == before + 1);
    const uint64_t framesAtStart = loadingScreenPieces().frames;
    CHECK(has("bar") && has("percent") && has("button"));
    // Image after image while it loads: the bar only grows, the steps follow one another, up to 100 %.
    float last = loadingScreenPieces().fraction, top = last;
    bool monotonic = true, sawSeek = false, sawLevel = false;
    uint32_t tick = 0;
    uint64_t hash = 0;
    const auto t1 = Clock::now();
    for (int i = 0; i < 6000 && !replayViewerState(*rig.app.topScene(), tick, hash); ++i) {
        rig.app.runFrames(1);
        const LoadingPieces& P = loadingScreenPieces();
        if (P.frames > framesAtStart) {
            monotonic = monotonic && P.fraction + 1e-4f >= last;
            last = P.fraction;
            top = std::max(top, P.fraction);
            sawSeek = sawSeek || P.step == "Avance jusqu'à 1:05,0";
            sawLevel = sawLevel || P.step == "Préparation du niveau" || P.step == "Construction du niveau";
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    const double total = msSince(t1);
    const uint64_t drawn = loadingScreenPieces().frames - framesAtStart;
    std::printf("  clic + 1re image : %.1f ms ; chargement : %.0f ms, %llu images de l'écran de chargement\n", first, total,
                static_cast<unsigned long long>(drawn));
    CHECK(replayViewerState(*rig.app.topScene(), tick, hash));
    CHECK(monotonic);
    CHECK(top >= 0.999f);  // the bar drawn full before the run
    CHECK(sawSeek && sawLevel);
    // The screen kept its pace: it was drawn image after image while the worker ran (a synchronous loading draws none).
    CHECK(drawn >= 3);
    // The very state of the old synchronous path at that step: the level loaded and played on the main thread.
    {
        auto rep = loadTasReplay(*t, tas::catalog().root());
        CHECK(rep.has_value());
        auto level = g.content.loadLevel("sylvanox_01");
        CHECK(level.has_value());
        WorldServices ws{g.app.resources(), g.app.audio(), g.content, nullptr, 1.0f, 0.7f};
        ReplayPlayback sync(ws, *level, *rep);
        sync.seekTime(kAt);
        sync.finishSeek();
        CHECK(sync.tick() == tick);
        CHECK(simulationStateHash(sync.world()) == hash);
        std::printf("  pas %u, empreinte %016llx : la même que le chemin synchrone\n", tick, static_cast<unsigned long long>(hash));
    }
    rig.app.popScene();
    rig.app.runFrames(2);
    CHECK(rig.app.sceneCount() == before);
}

TEST_CASE("loading: a playback built off the main thread, its copies and a jump back loaded there, plays the same states") {
    Rig rig(1280, 720);
    GameServices& g = *rig.g;
    if (!test::tasFixture(g.content, g.online.fingerprints())) return;
    auto bytes = FileUtil::readBinary(Paths::fromUtf8(test::tasFixtureReplay()));
    CHECK(bytes.has_value());
    auto rep = ReplayData::decode(*bytes);
    CHECK(rep.has_value());
    auto level = g.content.loadLevel("sylvanox_01");
    CHECK(level.has_value());
    WorldServices ws{g.app.resources(), g.app.audio(), g.content, nullptr, 1.0f, 0.7f};
    // The old way: everything on this thread.
    ReplayPlayback sync(ws, *level, *rep);
    auto stateAt = [&](uint32_t tick) {
        sync.seekTick(tick);
        sync.finishSeek();
        return simulationStateHash(sync.world());
    };
    // The new way: built and sought by a worker, shown here, its copies and a jump back loaded off this thread.
    std::unique_ptr<ReplayPlayback> bg;
    std::thread worker([&] {
        ReplayPlayback::Options o;
        o.offstage = true;
        o.backgroundSpares = true;
        bg = std::make_unique<ReplayPlayback>(ws, *level, *rep, ReplayPlayback::Setup{}, o);
        bg->seekTick(6000);
        bg->finishSeek();
    });
    worker.join();
    g.app.resources().finishDeferred();
    CHECK(!bg->shown() && bg->world().offstage());
    bg->show();
    CHECK(bg->shown() && !bg->world().offstage());
    CHECK(simulationStateHash(bg->world()) == stateAt(6000));
    // Its points de reprise kept by a thread of their own while it plays on.
    for (int i = 0; i < 3000 && bg->resumePoints().size() < 3; ++i) {
        for (int k = 0; k < 2; ++k) bg->step();
        bg->maintain(100000);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    CHECK(bg->resumePoints().size() == 3);
    const uint32_t now = bg->tick();
    CHECK(simulationStateHash(bg->world()) == stateAt(now));
    // A jump back to one of them, then before all of them (the level loaded again off this thread): the same states.
    bg->seekTick(now - 200);
    while (!bg->advance(100000)) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    CHECK(bg->lastResume() > 0);
    CHECK(simulationStateHash(bg->world()) == stateAt(now - 200));
    bg->seekTick(300);
    CHECK(bg->seeking());
    while (!bg->advance(100000)) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    CHECK(bg->lastResume() == 0 && bg->tick() == 300);
    CHECK(!bg->world().offstage());
    CHECK(simulationStateHash(bg->world()) == stateAt(300));
    g.app.resources().finishDeferred();
    CHECK(g.app.resources().deferredCount() == 0);
}

TEST_CASE("loading: « Annuler » (Échap) stops the worker and goes back at once") {
    Rig rig(1280, 720);
    GameServices& g = *rig.g;
    const tas::TasRun* t = fixtureTas(g);
    if (!t) return;
    rig.app.pushScene(makeMainMenu(g));
    rig.app.runFrames(2);
    const size_t before = rig.app.sceneCount();
    CHECK(tasui::watch(g, *t, 80.0));
    rig.app.runFrames(2);
    CHECK(rig.app.sceneCount() == before + 1);
    uint32_t tick = 0;
    uint64_t hash = 0;
    CHECK(!replayViewerState(*rig.app.topScene(), tick, hash));  // still loading
    const auto t0 = Clock::now();
    pressEscape(rig.app);
    rig.app.runFrames(2);
    const double cancelMs = msSince(t0);
    std::printf("  annulé en %.0f ms\n", cancelMs);
    CHECK(rig.app.sceneCount() == before);
    CHECK(cancelMs < 3000.0);
    // Opened again and left with its button (the mouse): the same.
    CHECK(tasui::watch(g, *t, 80.0));
    rig.app.runFrames(2);
    CHECK(rig.app.sceneCount() == before + 1);
    rig.app.popScene();  // what the button does
    rig.app.runFrames(2);
    CHECK(rig.app.sceneCount() == before);
}

TEST_CASE("loading: the loading screen at every window size, in French and English, its error too: nothing overlaps") {
    bool ok = true;
    const int sizes[][2] = {{800, 600}, {1280, 720}, {1920, 1080}, {2560, 1440}, {3840, 2160}};
    for (const auto& sz : sizes)
        for (Language lang : {Language::French, Language::English}) {
            char where[64];
            std::snprintf(where, sizeof where, "%dx%d %s", sz[0], sz[1], lang == Language::French ? "fr" : "en");
            Rig rig(sz[0], sz[1], lang);
            GameServices& g = *rig.g;
            const tas::TasRun* t = fixtureTas(g);
            if (!t) return;
            if (lang == Language::English) i18n::startAudit();
            rig.app.pushScene(makeMainMenu(g));
            rig.app.runFrames(2);
            // Loading: the bar, its step, its percentage, « Annuler ».
            CHECK(tasui::watch(g, *t, 80.0));
            bool seen = false;
            for (const auto t0 = Clock::now(); !seen && msSince(t0) < 60000.0;) {
                rig.app.runFrames(1);
                seen = has("bar") && loadingScreenPieces().step.rfind("Avance jusqu", 0) == 0;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            if (!seen)
                std::fprintf(stderr, "  %s: step « %s », error « %s », %.0f %%\n", where, loadingScreenPieces().step.c_str(), loadingScreenPieces().error.c_str(),
                             loadingScreenPieces().fraction * 100.0f);
            CHECK(seen);
            ok = layoutOk(where, static_cast<float>(sz[0]), static_cast<float>(sz[1])) && ok;
            rig.app.popScene();
            rig.app.runFrames(2);
            // A loading that fails: its error instead of the bar, « Retour ».
            ReplayData other;
            other.levelId = "niveau_absent";
            other.levelHash = std::string(64, 'b');
            other.formatVersion = 2;
            other.inputs.assign(120, InputFrame{});
            rig.app.pushScene(makeLocalReplayViewer(g, other, "Votre partie"));
            for (const auto t0 = Clock::now(); !has("error") && msSince(t0) < 30000.0;) rig.app.runFrames(1);
            CHECK(has("error") && !has("bar"));
            CHECK(loadingScreenPieces().error == "Ce niveau n'est pas installé dans votre jeu.");
            ok = layoutOk(where, static_cast<float>(sz[0]), static_cast<float>(sz[1])) && ok;
            rig.app.popScene();
            rig.app.runFrames(2);
            if (lang == Language::English) {
                std::vector<i18n::AuditFinding> wrong = i18n::auditFindings();
                for (size_t i = 0; i < wrong.size() && i < 20; ++i)
                    std::fprintf(stderr, "  %s [%s] %s -> %s\n", where, wrong[i].reason.c_str(), wrong[i].text.c_str(), wrong[i].shown.c_str());
                ok = ok && wrong.empty();
                i18n::stopAudit();
            }
        }
    CHECK(ok);
}
