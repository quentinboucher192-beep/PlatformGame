// Performance, reports, hangs and crashes (docs/PERFORMANCE.md): « Images par seconde » (the pacer, the
// setting, the interpolation of what is drawn between two steps), the performance monitor (frames,
// phases, actions, hitches and stalls, their culprit), the reports (written, listed, read, kept by kind,
// nothing personal in them), the watchdog (a hang detected, not a pause), the crash markers (a crash
// written by its handler, a session that ended without closing, a running game left alone), and
// ADMINISTRATION › Rapports (nothing over anything at 1280 × 720 and 1920 × 1080, in French and in English).

#include <SDL3/SDL.h>
#include "CosmicVersion.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

#if defined(__linux__)
#include <csignal>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#include "engine/audio/AudioSystem.h"
#include "engine/camera/Camera.h"
#include "engine/core/Application.h"
#include "engine/core/CrashGuard.h"
#include "engine/core/DiagState.h"
#include "engine/core/Diagnostics.h"
#include "engine/core/FileUtil.h"
#include "engine/core/FramePacer.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "engine/core/Perf.h"
#include "engine/core/SystemProbe.h"
#include "engine/core/PerfReport.h"
#include "engine/core/ReportExtras.h"
#include "engine/core/Reports.h"
#include "engine/core/Tasks.h"
#include "engine/core/Watchdog.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/online/Replay.h"
#include "saves/Settings.h"
#include "tests/TestFramework.h"
#include "ui/screens/AdminNav.h"
#include "ui/screens/AdminReports.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/FpsPill.h"
#include "ui/widgets/UIContext.h"

#ifdef _WIN32
#define COSMIC_PERF_NULL "NUL"
#else
#define COSMIC_PERF_NULL "/dev/null"
#endif

using namespace cosmic;

namespace {

constexpr uint64_t kMs = 1'000'000ull;
constexpr uint64_t kS = 1'000'000'000ull;

/// A folder of its own under the system's temporary folder, removed at the end.
struct TempDir {
    fs::path path;
    explicit TempDir(const char* tag) {
        path = fs::temp_directory_path() / (std::string("cosmic_perf_") + tag + "_" + makeUuidV4().substr(0, 8));
        std::error_code ec;
        fs::create_directories(path, ec);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
    size_t count(const std::string& prefix, const std::string& ext) const {
        size_t n = 0;
        std::error_code ec;
        for (fs::directory_iterator it(path, ec), end; !ec && it != end; it.increment(ec)) {
            const std::string name = Paths::toUtf8(it->path().filename());
            if (name.rfind(prefix, 0) == 0 && it->path().extension() == ext) ++n;
        }
        return n;
    }
};

bool overlaps(const Rect& a, const Rect& b) {
    return a.x < b.right() - 0.5f && b.x < a.right() - 0.5f && a.y < b.bottom() - 0.5f && b.y < a.bottom() - 0.5f;
}
bool inside(const Rect& in, const Rect& out) {
    return in.x >= out.x - 0.5f && in.y >= out.y - 0.5f && in.right() <= out.right() + 0.5f && in.bottom() <= out.bottom() + 0.5f;
}

/// A headless game (no window shown), over its menu.
struct Rig {
    Application app;
    std::unique_ptr<GameServices> g;
    Rig() {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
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
        g->progression.tutorial = "finished";
        g->settings.gameplay.attractTrailer = false;
        g->progression.asterionFilmSeen = true;
        app.pushScene(makeMainMenu(*g));
        app.runFrames(3);
    }
    ~Rig() {
        app.shutdown();
        app.onSceneRender = nullptr;
    }
};

/// A session of the monitor written by hand: `frames` frames of `ms` each from `t`.
void frames(perf::Monitor& m, uint64_t& t, int n, uint64_t ms) {
    for (int i = 0; i < n; ++i) {
        t += ms * kMs;
        m.tick(t);
    }
}

/// A performance snapshot with everything a report shows (actions, hitches, a stall, the timeline).
perf::Snapshot sampleSnapshot() {
    auto m = std::make_unique<perf::Monitor>();
    uint64_t t = 10 * kS;
    m->reset(t);
    m->tick(t);
    m->setScene("GameScene", t);
    m->setLevel("sylvanox_01");
    frames(*m, t, 700, 7);  // more than 5 s at about 140 images per second
    static const char* kLoad = "Chargement du niveau";
    static const char* kTexture = "Chargement d'une texture";
    static const char* kSave = "Écriture d'un fichier";
    for (int k = 0; k < 4; ++k) {
        m->enter(kLoad, t);
        m->enter(kTexture, t + 2 * kMs);
        m->leave(t + (60 + 40 * k) * kMs);
        m->leave(t + (70 + 40 * k) * kMs);
        t += (72 + 40 * k) * kMs;
        m->tick(t);
        frames(*m, t, 50, 7);
    }
    t += 7 * kMs;
    m->tick(t, 50000);  // 2.145: the page faults of the process so far (the next frame's are told)
    m->enter(kSave, t);
    m->leave(t + 320 * kMs);
    t += 322 * kMs;
    m->tick(t, 62345);
    frames(*m, t, 200, 7);
    m->addPhase(perf::Phase::Render, 3 * kMs);
    m->addPhase(perf::Phase::Simulation, 2 * kMs);
    frames(*m, t, 1, 7);
    return m->snapshot(t);
}

}  // namespace

// ------------------------------------------------------------------ « Images par seconde »

TEST_CASE("frame rate (perf): the choices of « Images par seconde », a saved value made valid") {
    CHECK(kFpsChoiceCount == 7);
    CHECK(kFpsChoices[0] == kFpsUnlimited && kFpsChoices[1] == kFpsVSync);
    CHECK(fpsChoiceIndex(kFpsUnlimited) == 0 && fpsChoiceIndex(kFpsVSync) == 1 && fpsChoiceIndex(144) == 4 && fpsChoiceIndex(240) == 6);
    CHECK(sanitizeFpsLimit(165) == 165);
    CHECK(sanitizeFpsLimit(kFpsVSync) == kFpsVSync);
    CHECK(sanitizeFpsLimit(75) == kFpsUnlimited);
    CHECK(sanitizeFpsLimit(-7) == kFpsUnlimited);
}

TEST_CASE("frame rate (perf): the settings — an old « vsync » file plays without a cap, the choice kept") {
    // A file of before the setting (vsync on): « Illimitées », as asked.
    Settings old = Settings::fromJson(Json::parse(R"({"graphics": {"vsync": true, "fullscreen": false}})"));
    CHECK(old.graphics.fpsLimit == kFpsUnlimited);
    Settings none = Settings::fromJson(Json::object());
    CHECK(none.graphics.fpsLimit == kFpsUnlimited);
    // A value that is not a choice: « Illimitées »; each choice read back as saved.
    CHECK(Settings::fromJson(Json::parse(R"({"graphics": {"fpsLimit": 999}})")).graphics.fpsLimit == kFpsUnlimited);
    for (int limit : kFpsChoices) {
        Settings s;
        s.graphics.fpsLimit = limit;
        const Json j = s.toJson();
        CHECK(Settings::fromJson(j).graphics.fpsLimit == limit);
        // The older versions still read a « vsync » switch: on only for the vertical synchronisation.
        CHECK(j["graphics"]["vsync"].get<bool>() == (limit == kFpsVSync));
    }
}

TEST_CASE("frame rate (perf): the pacer holds the cap's average, sleeps most of each wait, never bursts after a late frame") {
    FramePacer p;
    CHECK(!p.active());
    FramePacer::Wait w = p.plan(5 * kS);
    CHECK(w.sleepNs == 0 && w.untilNs == 0);  // unlimited: no wait at all
    p.setLimit(100);
    CHECK(p.active() && p.periodNs() == 10 * kMs);
    uint64_t now = 5 * kS;
    const uint64_t start = now;
    int waited = 0;
    for (int i = 0; i < 100; ++i) {
        now += 3 * kMs;  // the frame's own work
        w = p.plan(now);
        if (w.untilNs == 0) continue;
        ++waited;
        CHECK(w.untilNs > now);
        // Asleep but for the last moment (the precise wait).
        CHECK(w.sleepNs + FramePacer::kSpinNs == w.untilNs - now);
        now = w.untilNs;
    }
    CHECK(waited == 100);
    CHECK(now - start == 3 * kMs + 100 * 10 * kMs);  // the deadlines follow one another exactly
    // A frame far too late: no wait, and the next one keeps the cap (no frames in a row to catch up).
    now += 45 * kMs;
    w = p.plan(now);
    CHECK(w.untilNs == 0);
    now += 2 * kMs;
    w = p.plan(now);
    CHECK(w.untilNs >= now + 7 * kMs);
    // A short wait: only the precise part.
    CHECK(FramePacer::sleepPart(kMs) == 0);
    CHECK(FramePacer::sleepPart(5 * kMs) == 5 * kMs - FramePacer::kSpinNs);
    // Back to unlimited.
    p.setLimit(kFpsUnlimited);
    CHECK(!p.active() && p.plan(now).untilNs == 0);
}

TEST_CASE("frame rate (perf): the camera's position and zoom are drawn between the two last steps") {
    Camera cam;
    cam.setZoom(1.0f);
    cam.reset({1000.0f, 500.0f});
    cam.zoomTo(2.0f, 0.5f, Ease::Linear);
    for (int i = 0; i < 20; ++i) cam.fixedUpdate(kSimDt);
    const WorldView a = cam.view(1280, 720, 0.0f), b = cam.view(1280, 720, 1.0f), h = cam.view(1280, 720, 0.5f);
    CHECK(b.scale > a.scale);  // zooming in
    CHECK_NEAR(h.scale, (a.scale + b.scale) * 0.5f, 1e-3f);
    // At rest: every alpha draws the same view.
    for (int i = 0; i < 200; ++i) cam.fixedUpdate(kSimDt);
    CHECK_NEAR(cam.view(1280, 720, 0.0f).scale, cam.view(1280, 720, 1.0f).scale, 1e-4f);
}

TEST_CASE("frame rate (perf): a step that leaves the bodies where they were shows them at their last position") {
    ContentDatabase content;
    content.reload();
    ResourceManager res;
    AudioSystem audio;
    res.init(nullptr, &audio);
    auto level = content.loadLevel("sylvanox_01");
    CHECK(level.has_value());
    if (!level) return;
    WorldServices s{res, audio, content, nullptr, 0.0f, 1.0f};
    GameWorld w(s, WorldMode::Play);
    w.load(*level);
    w.seedGameplay(levelSeed("sylvanox_01"));
    for (int i = 0; i < 240; ++i) {
        InputFrame f;
        if (w.cinematic().active() && w.cinematic().skippable()) f.flags |= InputFrame::SkipCinematic;
        stepWorld(w, f, kSimDt);
    }
    CHECK_NEAR(w.bodiesAlpha(0.3f), 0.3f, 1e-6f);  // the bodies stepped: drawn between their steps
    const uint64_t before = simulationStateHash(w);
    CHECK(simulationStateHash(w) == before);  // asking changes nothing
    w.hitStop(0.05f);
    stepWorld(w, InputFrame{}, kSimDt);
    CHECK_NEAR(w.bodiesAlpha(0.3f), 1.0f, 1e-6f);  // frozen by the hit-stop: at their last position
    for (int i = 0; i < 12; ++i) stepWorld(w, InputFrame{}, kSimDt);
    CHECK_NEAR(w.bodiesAlpha(0.3f), 0.3f, 1e-6f);  // moving again
}

// ------------------------------------------------------------------ the monitor

TEST_CASE("perf monitor: quantiles of the frame histogram, the culprit of a slow frame") {
    std::vector<uint32_t> bins(2000, 0);
    bins[10] = 99;   // 99 frames of 1.0 ms
    bins[200] = 1;   // one of 20.0 ms
    CHECK_NEAR(perf::histogramQuantile(bins.data(), 2000, 0.1f, 0, 0.0f, 0.99), 20.1f, 1e-3f);
    CHECK_NEAR(perf::histogramQuantile(bins.data(), 2000, 0.1f, 0, 0.0f, 0.5), 1.1f, 1e-3f);
    CHECK_NEAR(perf::histogramQuantile(bins.data(), 2000, 0.1f, 1, 480.0f, 0.99), 480.0f, 1e-3f);
    CHECK(perf::histogramQuantile(bins.data(), 0, 0.1f, 0, 0.0f, 0.99) == 0.0f);
    // The deepest action that explains at least half of the longest one.
    perf::Candidate c[3] = {{"Changement d'écran", 0, 100.0f}, {"Chargement du niveau", 1, 80.0f}, {"Chargement d'une texture", 2, 10.0f}};
    CHECK(perf::culpritOf(c, 3) == 1);
    c[2].ms = 60.0f;
    CHECK(perf::culpritOf(c, 3) == 2);
    CHECK(perf::culpritOf(c, 0) == -1);
}

TEST_CASE("perf monitor: frames, phases, actions, hitches and stalls with their culprit, scene and level") {
    const perf::Snapshot s = sampleSnapshot();
    CHECK(s.frames > 1000);
    CHECK(s.hitches == 5 && s.stalls == 1);  // 72, 112, 152, 192 ms, then 322 ms
    CHECK_NEAR(s.worstMs, 322.0f, 0.01f);
    CHECK(s.avgFps() > 100.0 && s.avgFps() < 145.0);
    CHECK(s.p99Ms >= 6.9f);
    CHECK(s.scene == "GameScene" && s.level == "sylvanox_01");
    CHECK(s.phaseWorstMs[static_cast<int>(perf::Phase::Render)] >= 2.99f);
    CHECK(s.phaseAvgMs[static_cast<int>(perf::Phase::Simulation)] > 0.0);
    // The actions: the blocking ones first, with how often and how long.
    CHECK(s.actions.size() == 3);
    const perf::ActionStat* load = nullptr;
    const perf::ActionStat* save = nullptr;
    for (const perf::ActionStat& a : s.actions) {
        if (std::string(a.name) == "Chargement du niveau") load = &a;
        if (std::string(a.name) == "Écriture d'un fichier") save = &a;
    }
    CHECK(load && save);
    if (load) {
        CHECK(load->count == 4 && load->slow == 4 && load->blocking == 4);
        CHECK_NEAR(load->worstMs, 190.0f, 0.01f);
        CHECK(std::string(load->worstLevel.view()) == "sylvanox_01" && std::string(load->worstScene.view()) == "GameScene");
    }
    if (save) CHECK(save->count == 1 && save->blocking == 1 && save->worstMs >= 319.0f);
    // The hitches: each with the action that explains it (the texture inside the level's loading, when it
    // is most of it).
    CHECK(s.hitchList.size() == 5);
    for (const perf::Event& e : s.hitchList) CHECK(e.what != nullptr);
    CHECK(std::string(s.hitchList.back().what) == "Écriture d'un fichier");
    CHECK(std::string(s.hitchList.front().what) == "Chargement d'une texture");
    CHECK(s.hitchList.back().pageFaults == 12345 && s.hitchList.front().pageFaults == 0);  // 2.145 (0: not known)
    // The timeline: about one entry a second; the breadcrumbs: the screen, the stall.
    CHECK(s.timeline.size() >= 7);
    bool sawScreen = false, sawStall = false;
    for (const perf::Crumb& c : s.crumbs) {
        sawScreen = sawScreen || c.text == "Écran : GameScene";
        sawStall = sawStall || c.text.rfind("Arrêt : 322 ms", 0) == 0;
    }
    CHECK(sawScreen && sawStall);
    CHECK(s.noteworthy());
}

TEST_CASE("perf monitor (2.226): hours in one frame (the computer asleep) stay out of the averages and the hitches, one line says it") {
    auto m = std::make_unique<perf::Monitor>();
    uint64_t t = 10 * kS;
    m->reset(t);
    m->tick(t);
    frames(*m, t, 600, 16);
    const perf::Snapshot before = m->snapshot(t);
    t += 4ull * 3600 * kS;  // 4 h asleep, then the game goes on
    m->tick(t);
    frames(*m, t, 60, 16);
    const perf::Snapshot s = m->snapshot(t);
    CHECK(s.pauses == 1);
    CHECK_NEAR(s.pausedMs, 4.0 * 3600 * 1000, 1.0);
    CHECK(s.frames == before.frames + 60);
    CHECK(s.hitches == 0 && s.stalls == 0);
    CHECK(s.worstMs < 20.0f);
    CHECK(s.avgFps() > 55.0 && s.avgFps() < 70.0);
    bool said = false;
    for (const perf::Crumb& c : s.crumbs) said = said || c.text == "Pause de 240 min hors des mesures";
    CHECK(said);
    // A long but real frame (59 s) is still a stall.
    t += 59 * kS;
    m->tick(t);
    CHECK(m->snapshot(t).stalls == 1);
}

TEST_CASE("perf monitor (2.236.1): a minimised window's frames (slowed to 30 on purpose) stay out of the averages and the hitches") {
    // The 2.234.0 report: « 32 images/s en moyenne · 32 saccades » for a session left ten minutes minimised on the
    // notifications (kFpsBackground: 33,3 ms a frame, the system's sleeps sometimes 50 to 110 ms).
    auto m = std::make_unique<perf::Monitor>();
    uint64_t t = 10 * kS;
    m->reset(t);
    m->tick(t);
    frames(*m, t, 3000, 16);  // 50 s at 60 images/s
    const perf::Snapshot before = m->snapshot(t);
    m->setHidden(true, t);
    for (int i = 0; i < 18000; ++i) frames(*m, t, 1, i % 600 == 0 ? 90 : 33);  // 10 min at 30, a long sleep now and then
    m->setHidden(false, t);
    frames(*m, t, 600, 16);
    const perf::Snapshot s = m->snapshot(t);
    std::printf("[hidden] before %.1f fps, after %.1f fps, %llu hitches, %.0f s minimised apart\n", before.avgFps(), s.avgFps(),
                static_cast<unsigned long long>(s.hitches), s.hiddenMs / 1000.0);
    CHECK(s.frames == before.frames + 600);
    CHECK(s.hiddenFrames == 18000);
    CHECK(s.hiddenMs > 590000.0 && s.hiddenMs < 610000.0);
    CHECK(s.hitches == 0 && s.stalls == 0);
    CHECK(s.avgFps() > 55.0);
    CHECK(s.worstMs < 20.0f);
    bool down = false, up = false;
    for (const perf::Crumb& c : s.crumbs) {
        down = down || c.text == "Fenêtre réduite : hors des mesures";
        up = up || c.text.rfind("Fenêtre rétablie après", 0) == 0;
    }
    CHECK(down && up);
    const std::string summary = perf::summaryOf(s);
    CHECK(summary.find("10 min fenêtre réduite, hors des mesures") != std::string::npos);
    CHECK(summary.rfind("62 images/s", 0) == 0 || summary.rfind("63 images/s", 0) == 0);
}

TEST_CASE("perf monitor (2.237): half a minute under 20 images/s writes a « lenteur » report during the game") {
    // The 2.236.1 report (L'Outremonde, 1517 s): minutes at 15 to 35 images/s, written only because the player asked for
    // it; had the game been killed, nothing. Now the monitor counts the very slow seconds in a row…
    auto m = std::make_unique<perf::Monitor>();
    uint64_t t = 10 * kS;
    m->reset(t);
    m->tick(t);
    frames(*m, t, 600, 16);  // 10 s at 60
    CHECK(m->lowSeconds() == 0);
    frames(*m, t, 240, 150);  // 36 s at 6,7 images/s
    std::printf("[low fps] %d very slow seconds in a row\n", m->lowSeconds());
    CHECK(m->lowSeconds() >= perf::kLowFpsSeconds);
    frames(*m, t, 70, 16);  // a fast second: the count starts again
    CHECK(m->lowSeconds() == 0);
    frames(*m, t, 100, 150);
    CHECK(m->lowSeconds() > 0);
    m->setHidden(true, t);  // a minimised window is never « slow »
    frames(*m, t, 10, 150);
    CHECK(m->lowSeconds() == 0);
    m->setHidden(false, t);
    frames(*m, t, 30, 40);  // 25 images/s: slow, not very slow
    frames(*m, t, 1000, 40);
    CHECK(m->lowSeconds() == 0);

    // …and the diagnostics write the report from another thread (here: the job run when asked, as the probe would).
    TempDir dir("cosmic_low_fps");
    const fs::path reportsWere = reports::directory();
    reports::setDirectory(dir.path);
    const bool wasMonitoring = diag::monitoring();
    diag::Options o;
    o.crashGuard = false;
    o.watchdog = false;
    diag::start(o);
    diag::setMonitoring(true);
    perf::Monitor& live = perf::monitor();
    uint64_t lt = perf::nowNs();
    live.reset(lt);
    live.tick(lt);
    int posted = 0;
    auto post = [&](std::function<void()> job) {
        ++posted;
        job();
        return true;
    };
    for (int i = 0; i < 220; ++i) {
        frames(live, lt, 1, 150);
        diag::checkSustainedSlow(post);
    }
    CHECK(posted == 1);
    CHECK(live.lowSeconds() < perf::kLowFpsSeconds);
    const auto list = reports::list(dir.path);
    CHECK(list.size() == 1);
    if (!list.empty()) {
        CHECK(list.front().kind == reports::Kind::Slow);
        CHECK(list.front().trigger == "low_fps");
    }
    // Another half minute at once: no second report (10 minutes apart at least).
    for (int i = 0; i < 220; ++i) {
        frames(live, lt, 1, 150);
        diag::checkSustainedSlow(post);
    }
    CHECK(posted == 1);
    CHECK(reports::list(dir.path).size() == 1);
    diag::finish(false);
    diag::setMonitoring(wasMonitoring);
    live.reset(perf::nowNs());
    reports::setDirectory(reportsWere);
}

TEST_CASE("perf monitor: an action's thresholds (slow from 8 ms, blocking from 50 ms), the start of a session not held against it") {
    auto m = std::make_unique<perf::Monitor>();
    uint64_t t = kS;
    m->reset(t);
    m->tick(t);
    static const char* kA = "Lecture d'un fichier";
    for (uint64_t ms : {7ull, 8ull, 49ull, 50ull}) {
        m->enter(kA, t);
        m->leave(t + ms * kMs + kMs / 10);
        t += 60 * kMs;
    }
    m->tick(t);
    perf::Snapshot s = m->snapshot(t);
    CHECK(s.actions.size() == 1);
    if (!s.actions.empty()) {
        CHECK(s.actions[0].count == 4);
        CHECK(s.actions[0].slow == 3);
        CHECK(s.actions[0].blocking == 1);
    }
    CHECK(s.slowList.size() == 3);
    // A hitch in the first seconds (the game starting): no « lenteur » report for it.
    CHECK(s.hitches == 1);
    CHECK(!s.noteworthy());
    // Two more after them: still not enough; a third: worth a report.
    frames(*m, t, 800, 8);
    for (int k = 0; k < 2; ++k) {
        t += 80 * kMs;
        m->tick(t);
    }
    CHECK(!m->snapshot(t).noteworthy());
    t += 80 * kMs;
    m->tick(t);
    CHECK(m->snapshot(t).noteworthy());
    // A single stall after the start is.
    auto m2 = std::make_unique<perf::Monitor>();
    uint64_t t2 = kS;
    m2->reset(t2);
    m2->tick(t2);
    frames(*m2, t2, 800, 8);
    t2 += 300 * kMs;
    m2->tick(t2);
    CHECK(m2->snapshot(t2).noteworthy());
}

TEST_CASE("perf monitor (2.145): the part of « Rendu » no action measured, the wait of the screen, the frame outside the phases, a hitch's page faults") {
    auto m = std::make_unique<perf::Monitor>();
    uint64_t t = kS;
    uint64_t faults = 1000;
    m->reset(t);
    m->tick(t, faults);
    for (int i = 0; i < 800; ++i) {  // past the start of the session
        t += 8 * kMs;
        m->tick(t, faults += 3);
    }
    const char* kRender = perf::phaseName(perf::Phase::Render);
    const char* kPresent = perf::phaseName(perf::Phase::Present);
    static const char* kHud = "Rendu : interface du niveau";
    // A frame as the loop runs it: « Rendu » (the HUD measured inside it), then « Affichage à l'écran ».
    auto frame = [&](uint64_t renderMs, uint64_t hudMs, uint64_t presentMs, uint64_t outsideMs, uint64_t newFaults) {
        const uint64_t t0 = t;
        m->enter(kRender, t);
        m->enter(kHud, t + kMs / 2);
        m->leave(t + kMs / 2 + hudMs * kMs);
        t += renderMs * kMs;
        m->leave(t);
        m->addPhase(perf::Phase::Render, t - t0);
        m->endPhase(perf::Phase::Render, t - t0, t);
        const uint64_t p0 = t;
        m->enter(kPresent, t);
        t += presentMs * kMs;
        m->leave(t);
        m->addPhase(perf::Phase::Present, t - p0);
        m->endPhase(perf::Phase::Present, t - p0, t);
        t += outsideMs * kMs;
        m->tick(t, faults += newFaults);
    };
    frame(60, 10, 4, 0, 4321);  // 50 ms of « Rendu » that no part explains
    frame(5, 2, 70, 0, 12);     // the wait for the screen (the graphics card behind)
    frame(3, 1, 2, 80, 0);      // outside the phases (a screen changed between them, unmeasured)
    frame(4, 3, 2, 0, 7);       // an ordinary frame
    perf::Snapshot s = m->snapshot(t);
    CHECK(s.hitchList.size() == 3);
    if (s.hitchList.size() == 3) {
        const perf::Event& a = s.hitchList[0];
        CHECK(a.what != nullptr && std::string(a.what) == perf::kRenderRest);
        CHECK_NEAR(a.whatMs, 50.0f, 0.1f);
        CHECK_NEAR(a.phaseMs[static_cast<int>(perf::Phase::Render)], 60.0f, 0.1f);
        CHECK_NEAR(a.phaseMs[static_cast<int>(perf::Phase::Present)], 4.0f, 0.1f);
        CHECK(a.pageFaults == 4321);
        CHECK(s.hitchList[1].what != nullptr && std::string(s.hitchList[1].what) == "Affichage à l'écran");
        CHECK(s.hitchList[1].pageFaults == 12);
        CHECK(s.hitchList[2].what != nullptr && std::string(s.hitchList[2].what) == perf::kOutsidePhases);
        CHECK_NEAR(s.hitchList[2].whatMs, 80.0f, 0.1f);
    }
    // « Rendu : partie non détaillée »: its own line among the actions, at every frame (worst: 50 ms).
    const perf::ActionStat* rest = nullptr;
    for (const perf::ActionStat& a : s.actions)
        if (a.name && std::string(a.name) == perf::kRenderRest) rest = &a;
    CHECK(rest != nullptr);
    if (rest) {
        CHECK(rest->count == 4);
        CHECK_NEAR(rest->worstMs, 50.0f, 0.1f);
        CHECK(rest->blocking == 1);
    }
    // In the report: the hitch's phases and its page faults.
    const Json j = perf::reportJson(s, reports::Kind::Performance, "manual");
    CHECK(j["hitches"].size() == 3);
    if (j["hitches"].size() == 3) {
        const Json& h = j["hitches"][0];
        CHECK(h.value("page_faults", 0) == 4321);
        CHECK(h.contains("phases_ms") && std::abs(h["phases_ms"].value("Rendu", 0.0) - 60.0) < 0.2);
        CHECK(h.value("action", std::string()) == perf::kRenderRest);
        CHECK(!j["hitches"][2].contains("page_faults"));  // none: not written
    }
}

TEST_CASE("perf monitor: what the main thread does now, read from another thread (a hang's stack)") {
    auto m = std::make_unique<perf::Monitor>();
    uint64_t t = kS;
    m->reset(t);
    m->tick(t);
    frames(*m, t, 10, 8);
    m->setScene("LevelEditorScene", t);
    m->setLevel("pyralis_03");
    m->enter(perf::phaseName(perf::Phase::Update), t);
    m->enter("Éditeur : enregistrement du niveau", t + kMs);
    perf::HangState h;
    std::thread reader([&] { h = perf::hangState(*m, t + 6 * kS); });
    reader.join();
    CHECK(h.stack.size() == 2);
    if (h.stack.size() == 2) {
        CHECK(h.stack[0].name == "Mise à jour");
        CHECK(h.stack[1].name == "Éditeur : enregistrement du niveau");
        CHECK(h.stack[1].sinceMs > 5900.0 && h.stack[1].sinceMs < 6100.0);
    }
    CHECK(h.blockedS > 5.9 && h.blockedS < 6.1);
    CHECK(h.scene == "LevelEditorScene" && h.level == "pyralis_03");
    CHECK(h.recent.size() == 10);
    CHECK(!h.crumbs.empty());
    const Json j = perf::hangReportJson(h, 5.0);
    CHECK(j["type"] == "hang" && j["resolved"] == false && j["stack"].size() == 2);
    CHECK(jstr(j, "summary").rfind("Le jeu ne répond plus depuis 6 s", 0) == 0);
    const Json r = perf::resolvedHang(j, 7.25);
    CHECK(r["resolved"] == true);
    CHECK(jstr(r, "summary") == "Bloqué 7,3 s, puis le jeu a repris · Éditeur : enregistrement du niveau");
    m->leave(t + 7 * kS);
    m->leave(t + 7 * kS);
    CHECK(m->depth() == 0);
}

// ------------------------------------------------------------------ the reports

TEST_CASE("reports: a performance report written, listed and read back; its summary; nothing personal in it") {
    TempDir dir("write");
    const perf::Snapshot s = sampleSnapshot();
    const std::string summary = perf::summaryOf(s);
    CHECK(summary.find("images/s en moyenne") != std::string::npos);
    CHECK(summary.find(" · 5 saccades · 1 arrêt · Écriture d'un fichier : 320 ms") != std::string::npos);
    Json rep = perf::reportJson(s, reports::Kind::Performance, "manual");
    rep["context"]["note"] = "/home/someone/.local/share/Cosmic/saves/x.json";  // a path of the player's folder
    rep["context"]["note2"] = "C:\\Users\\Someone\\AppData\\Roaming\\Cosmic";
    const auto file = reports::write(rep, dir.path);
    CHECK(file.has_value());
    if (!file) return;
    CHECK(Paths::toUtf8(file->filename()).rfind("performance_", 0) == 0);
    const auto text = FileUtil::readText(*file);
    CHECK(text && text->find("someone") == std::string::npos && text->find("Someone") == std::string::npos);
    const auto list = reports::list(dir.path);
    CHECK(list.size() == 1);
    if (list.size() == 1) {
        CHECK(list[0].kind == reports::Kind::Performance && list[0].summary == summary && list[0].trigger == "manual");
        CHECK(list[0].version == COSMIC_VERSION_STRING && list[0].bytes > 0);
    }
    const auto back = reports::load(*file);
    CHECK(back.has_value());
    if (back) {
        CHECK(jstr(*back, "format") == "cosmic.report");
        CHECK((*back)["frames"]["hitches"] == 5 && (*back)["frames"]["stalls"] == 1);
        CHECK((*back)["actions"].size() == 3 && (*back)["phases"].size() == static_cast<size_t>(perf::kPhaseCount));
        CHECK(jstr((*back)["context"], "note").rfind("~/", 0) == 0);
        CHECK(jstr((*back)["context"], "note2") == "C:~\\AppData\\Roaming\\Cosmic");
        CHECK((*back)["system"].contains("os"));
    }
    // Not a report: skipped by the list.
    FileUtil::writeTextAtomic(dir.path / "performance_bad.json", "{\"format\": \"other\"}");
    CHECK(reports::list(dir.path).size() == 1);
    CHECK(reports::scrub("/home/alice/jeu") == "~/jeu");
    CHECK(reports::scrub("/Users/bob/Library") == "~/Library");
    CHECK(reports::kindFromId("hang") == reports::Kind::Hang && !reports::kindFromId("other"));
}

TEST_CASE("reports: the newest 30 of each kind are kept (a crash is never pushed out by performance reports), a dump goes with its report") {
    TempDir dir("prune");
    const Json crash = reports::header(reports::Kind::Crash, "Plantage : accès mémoire invalide (SIGSEGV)");
    const auto c1 = reports::write(crash, dir.path);
    CHECK(c1.has_value());
    if (c1) {
        fs::path dump = *c1;
        dump.replace_extension(".dmp");
        FileUtil::writeTextAtomic(dump, "MDMP");
    }
    const Json perfRep = reports::header(reports::Kind::Performance, "120 images/s en moyenne · aucune saccade");
    std::vector<fs::path> written;
    for (int i = 0; i < 34; ++i) {
        auto f = reports::write(perfRep, dir.path);
        CHECK(f.has_value());
        if (f) written.push_back(*f);
    }
    CHECK(dir.count("performance_", ".json") == reports::kKeep);
    CHECK(dir.count("crash_", ".json") == 1);
    // The oldest went, the newest stayed.
    CHECK(!fs::exists(written.front()) && fs::exists(written.back()));
    const auto list = reports::list(dir.path);
    CHECK(list.size() == reports::kKeep + 1);
    // Newest first.
    for (size_t i = 1; i < list.size(); ++i) CHECK(list[i - 1].created >= list[i].created);
    if (c1) {
        CHECK(reports::remove(*c1));
        CHECK(dir.count("crash_", ".json") == 0 && dir.count("crash_", ".dmp") == 0);
    }
}

// ------------------------------------------------------------------ the watchdog

TEST_CASE("watchdog: a hang after its threshold, its end, never while the game starts nor after a pause of the process") {
    Watchdog::Options o;
    o.hangSeconds = 5.0;
    o.pollSeconds = 0.25;
    o.pauseSlackSeconds = 2.0;
    Watchdog::State s;
    using E = Watchdog::Event;
    // No frame yet (the game loading): nothing.
    CHECK(Watchdog::check(s, 1 * kS, 0, o) == E::None);
    uint64_t beat = 2 * kS, now = 2 * kS;
    for (; now < beat + 4900 * kMs; now += 250 * kMs) CHECK(Watchdog::check(s, now, beat, o) == E::None);
    now = beat + 5000 * kMs;
    CHECK(Watchdog::check(s, now, beat, o) == E::Hang);
    CHECK(Watchdog::check(s, now + 250 * kMs, beat, o) == E::None);  // once
    CHECK(Watchdog::check(s, now + 500 * kMs, now + 400 * kMs, o) == E::Recover);
    CHECK(Watchdog::check(s, now + 750 * kMs, now + 700 * kMs, o) == E::None);
    // The whole process paused (asleep): woken 30 s later with an old beat, it starts counting again.
    Watchdog::State p;
    beat = 100 * kS;
    CHECK(Watchdog::check(p, beat + 100 * kMs, beat, o) == E::None);
    uint64_t at = beat + 30 * kS;
    CHECK(Watchdog::check(p, at, beat, o) == E::None);
    for (at += 250 * kMs; at < beat + 35 * kS; at += 250 * kMs) CHECK(Watchdog::check(p, at, beat, o) == E::None);
    CHECK(Watchdog::check(p, beat + 35 * kS, beat, o) == E::Hang);
}

TEST_CASE("watchdog: its thread reports a main thread that stops ticking, and its return; not one that ticks") {
    std::atomic<uint64_t> beat{0};
    std::atomic<int> hangs{0}, recovers{0};
    std::atomic<uint64_t> blocked{0};
    Watchdog w;
    w.onHang = [&](uint64_t, uint64_t) { ++hangs; };
    w.onRecover = [&](uint64_t ns) {
        blocked = ns;
        ++recovers;
    };
    Watchdog::Options o;
    o.hangSeconds = 0.3;
    o.pollSeconds = 0.02;
    w.start(o, [&] { return beat.load(); }, [] { return perf::nowNs(); });
    CHECK(w.running());
    // Ticking: no hang.
    for (int i = 0; i < 40; ++i) {
        beat = perf::nowNs();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    CHECK(hangs.load() == 0);
    // Stopped: a hang within the threshold and a few polls.
    const auto t0 = std::chrono::steady_clock::now();
    while (hangs.load() == 0 && std::chrono::steady_clock::now() - t0 < std::chrono::seconds(3)) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    CHECK(hangs.load() == 1);
    CHECK(std::chrono::steady_clock::now() - t0 >= std::chrono::milliseconds(250));
    // Back: told once, with how long it lasted.
    beat = perf::nowNs();
    const auto t1 = std::chrono::steady_clock::now();
    while (recovers.load() == 0 && std::chrono::steady_clock::now() - t1 < std::chrono::seconds(3)) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    CHECK(recovers.load() == 1);
    CHECK(blocked.load() >= 300 * kMs);
    w.stop();
    CHECK(!w.running() && w.hangs() == 1);
}

// ------------------------------------------------------------------ crashes

TEST_CASE("crash reports: what a session's marker says becomes a report (a crash, a hang never ended, an unexpected end)") {
    const std::string head = "cosmic-session 1\nversion=2.128.0\nstarted=2026-12-10T10:00:00Z\nos=Linux 6.8.0\nrenderer=opengl\n";
    // A crash written by its handler.
    auto r = crash::reportFromMarker(head + "crash=signal\ncode=SIGSEGV\naddress=0x0\nscene=GameScene\nlevel=sylvanox_01\n"
                                            "scope=Rendu\nscope=Chargement d'une texture\nstack-begin=\n"
                                            "/opt/cosmic/CosmicPlatformer(_ZN6cosmic9GameScene6renderEf+0x1a) [0x55d0c0ffee]\n"
                                            "/home/someone/lib/libc.so.6(+0x29d90) [0x7f00]\nstack-end=\nend=1\n",
                                     "2026-12-10T10:30:00Z");
    CHECK(r.has_value());
    if (r) {
        CHECK(jstr(*r, "type") == "crash" && jstr(*r, "trigger") == "signal" && jstr(*r, "created") == "2026-12-10T10:30:00Z");
        CHECK(jstr(*r, "summary") == "Plantage : accès mémoire invalide (SIGSEGV) · Chargement d'une texture");
        CHECK(jstr((*r)["crash"], "code") == "SIGSEGV");
        CHECK(jstr((*r)["context"], "scene") == "GameScene" && jstr((*r)["context"], "level") == "sylvanox_01");
        CHECK((*r)["stack"].size() == 2);
        if ((*r)["stack"].size() == 2) {
            const std::string f0 = (*r)["stack"][0].get<std::string>(), f1 = (*r)["stack"][1].get<std::string>();
#if defined(__GNUG__) && !defined(_MSC_VER)
            CHECK(f0 == "CosmicPlatformer · cosmic::GameScene::render(float)+0x1a [0x55d0c0ffee]");
#endif
            CHECK(f1.find("someone") == std::string::npos && f1.find("libc.so.6") != std::string::npos);
        }
        CHECK(jstr((*r)["system"], "renderer") == "opengl" && jstr(*r, "game_version") == "2.128.0");
    }
    // A hang reported, never resolved, then the game closed.
    r = crash::reportFromMarker(head + "hang=hang_20261210-101500-000_1.json\n", "2026-12-10T10:30:00Z");
    CHECK(r && jstr(*r, "trigger") == "closed_while_hung" && jstr(*r, "summary") == "Le jeu a été fermé pendant un blocage");
    CHECK(r && jstr(*r, "hang_report") == "hang_20261210-101500-000_1.json");
    // A hang resolved, then the game killed: an unexpected end.
    r = crash::reportFromMarker(head + "hang=h.json\nhang_resolved=h.json\n", "");
    CHECK(r && jstr(*r, "trigger") == "unexpected_exit" && jstr(*r, "summary") == "Le jeu s'est fermé de façon inattendue");
    // Not a marker.
    CHECK(!crash::reportFromMarker("hello", ""));
    // An uncaught exception: its message.
    r = crash::reportFromMarker(head + "crash=terminate\ncode=std::terminate\nmessage=vector::_M_range_check\n", "");
    CHECK(r && jstr((*r)["crash"], "message") == "vector::_M_range_check" && jstr((*r)["crash"], "description") == "exception non rattrapée");
}

TEST_CASE("crash reports: at the next start, the marker of a session that ended badly becomes a report (its dump kept with it)") {
    TempDir dir("collect");
    FileUtil::writeTextAtomic(dir.path / "session_999991.marker", "cosmic-session 1\nversion=2.128.0\ncrash=signal\ncode=SIGFPE\n");
    FileUtil::writeTextAtomic(dir.path / "session_999991.dmp", "MDMP");
    FileUtil::writeTextAtomic(dir.path / "session_999992.marker", "cosmic-session 1\nversion=2.128.0\n");
    FileUtil::writeTextAtomic(dir.path / "session_999993.marker", "not a marker");
    const auto written = crash::collect(dir.path);
    CHECK(written.size() == 2);
    CHECK(dir.count("session_", ".marker") == 0 && dir.count("session_", ".dmp") == 0);
    CHECK(dir.count("crash_", ".json") == 2 && dir.count("crash_", ".dmp") == 1);
    const auto list = reports::list(dir.path);
    int crashes = 0, unexpected = 0;
    for (const reports::Entry& e : list) {
        crashes += e.trigger == "signal";
        unexpected += e.trigger == "unexpected_exit";
    }
    CHECK(crashes == 1 && unexpected == 1);
    CHECK(crash::collect(dir.path).empty());  // once
}

#if defined(__linux__)
TEST_CASE("crash reports (Linux): a real crash is written by its handler; a running game's marker is left alone") {
    TempDir dir("signal");
    // A child process that crashes after installing the handlers.
    std::fflush(nullptr);
    pid_t child = fork();
    if (child == 0) {
        if (!crash::install(dir.path)) _exit(3);
        crash::note("scene", "GameScene");
        raise(SIGSEGV);
        _exit(4);
    }
    CHECK(child > 0);
    int status = 0;
    waitpid(child, &status, 0);
    CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGSEGV);
    auto written = crash::collect(dir.path);
    CHECK(written.size() == 1);
    if (written.size() == 1) {
        const auto j = reports::load(written[0]);
        CHECK(j.has_value());
        if (j) {
            CHECK(jstr(*j, "trigger") == "signal" && jstr((*j)["crash"], "code") == "SIGSEGV");
            CHECK(jstr(*j, "summary").rfind("Plantage : accès mémoire invalide (SIGSEGV)", 0) == 0);
#if defined(__GLIBC__)
            CHECK(!(*j)["stack"].empty());
#endif
        }
    }
    // A game running now (its marker locked): never collected; killed, then collected.
    int ready[2];
    CHECK(pipe(ready) == 0);
    std::fflush(nullptr);
    child = fork();
    if (child == 0) {
        close(ready[0]);
        const char ok = crash::install(dir.path) ? '1' : '0';
        if (write(ready[1], &ok, 1) != 1) _exit(5);
        for (;;) pause();
    }
    close(ready[1]);
    char ok = 0;
    CHECK(read(ready[0], &ok, 1) == 1 && ok == '1');
    close(ready[0]);
    CHECK(crash::collect(dir.path).empty());
    CHECK(dir.count("session_", ".marker") == 1);
    kill(child, SIGKILL);
    waitpid(child, &status, 0);
    written = crash::collect(dir.path);
    CHECK(written.size() == 1);
    if (written.size() == 1) {
        const auto j = reports::load(written[0]);
        CHECK(j && jstr(*j, "trigger") == "unexpected_exit");
    }
}
#endif

// ------------------------------------------------------------------ the generated icons

TEST_CASE("reports: the icons of ADMINISTRATION › Rapports are the generator's (same bytes)") {
    if (std::system("python3 -c \"import numpy, PIL\" > " COSMIC_PERF_NULL " 2>&1") != 0) {
        std::printf("  (python3 + numpy + Pillow absents : vérification des icônes des rapports sautée)\n");
        return;
    }
    CHECK(std::system("python3 tools/assetgen/environment/report_icons.py --check > " COSMIC_PERF_NULL " 2>&1") == 0);
}

// ------------------------------------------------------------------ ADMINISTRATION › Rapports

TEST_CASE("ADMINISTRATION > Rapports: the list and each kind of report fit at 1280 x 720 and 1920 x 1080, in French and in English") {
    TempDir dir("admin");
    reports::setDirectory(dir.path);
    // 2.132: what the game keeps for the reports (its context, its log, its inputs, its memory at the launch).
    diag::resetState();
    diag::setContext("mode", "solo");
    diag::setContext("sim_step", int64_t{4512});
    diag::setContext("top_textures", "sprites/bosses/thornwarden/sheet.png 4096x2048, ui/report_icons.png 128x32");
    diag::setContext("settings", "fps_limit=0 fullscreen=1 window=1920x1080 lang=fr");
    for (int i = 0; i < 12; ++i) diag::noteLogLine(i == 11 ? 3 : 1, "Chargement de sylvanox_0" + std::to_string(i % 9 + 1) + " : 312 objets, 18 textures");
    for (int i = 0; i < 20; ++i) {
        const unsigned char b[16] = {1, 0, 0, 0, static_cast<unsigned char>(i), 0, 0, 0, 0, 0, 0, 0, 127, 0, 0, 0};
        diag::noteInput(static_cast<uint64_t>(4492 + i), 0, b, 16);
    }
    reports::noteMemory("lancement");
    // One report of each kind, as the game writes them (with what a developer needs, 2.132).
    const perf::Snapshot snap = sampleSnapshot();
    for (auto [kind, trigger] : {std::pair{reports::Kind::Performance, "manual"}, std::pair{reports::Kind::Slow, "session_end"}}) {
        Json pr = perf::reportJson(snap, kind, trigger);
        reports::addDebugInfo(pr);
        CHECK(reports::write(pr, dir.path).has_value());
    }
    {
        auto m = std::make_unique<perf::Monitor>();
        uint64_t t = kS;
        m->reset(t);
        m->tick(t);
        frames(*m, t, 300, 8);
        m->setScene("GameScene", t);
        m->setLevel("sylvanox_01");
        m->enter(perf::phaseName(perf::Phase::Update), t);
        m->enter("Chargement du niveau", t + kMs);
        Json hang = perf::hangReportJson(perf::hangState(*m, t + 6 * kS), 5.0);
        // 2.132: the main thread's stack read by the watchdog, its registers.
        hang["main_thread"] = {{"stack",
                                {"cosmic::LevelAnalyzer::reach(cosmic::LevelData const&, cosmic::Vec2) · LevelAnalyzer.cpp:412 · CosmicPlatformer.exe+0x2f1a40",
                                 "cosmic::buildProgressTrack(cosmic::LevelData const&, cosmic::ContentDatabase const&) · LevelAnalyzer.cpp:120 · "
                                 "CosmicPlatformer.exe+0x2f0010",
                                 "cosmic::GameScene::onEnter() · GameScene.cpp:156 · CosmicPlatformer.exe+0x1a2b00"}},
                               {"registers", {{"rip", "0x00007ff6002f1a40"}, {"rsp", "0x000000e0c1aff000"}, {"rax", "0x0000000000000000"}}},
                               {"thread", "1234"}};
        reports::addDebugInfo(hang);
        CHECK(reports::write(perf::resolvedHang(hang, 6.5), dir.path).has_value());
        CHECK(reports::write(hang, dir.path).has_value());
    }
    // A crash as Windows writes it (2.132: the exception's type, the task, the memory, the threads, the modules).
    FileUtil::writeTextAtomic(
        dir.path / "session_999994.marker",
        "cosmic-session 1\nversion=2.131.0\nos=Windows 10.0 (build 19045)\ncores=8\nram_mb=16384\ncpu=AMD Ryzen 7 5800X 8-Core Processor\n"
        "renderer=direct3d11\ndisplay=1920 × 1080\ngpu=NVIDIA GeForce RTX 3060\ndriver=31.0.15.3699\ncommit=869f9a6abcde\n"
        "module=CosmicPlatformer.exe|0x00007ff600000000|9437184|65A1B2C3|{11112222-3333-4444-5555-666677778888}|1|CosmicPlatformer.pdb||2.131.0.0\n"
        "module=ntdll.dll|0x00007ffc8e000000|2064384|5A7B1C2D||0|||10.0.19041.3636\n"
        "ctx=mode=solo\nctx=sim_step=4512\nctx=textures=212\nctx=texture_mb=388\nctx=mem_working_mb=3920\n"
        "log=Chargement du niveau sylvanox_03\ninput=4511 0 0100000000000000000000007f000000\n"
        "worker_exception=GameScene.cpp:156 | 9876 | std::bad_alloc | bad allocation\n"
        "worker_frame=cosmic::buildProgressTrack · LevelAnalyzer.cpp:120 · CosmicPlatformer.exe+0x2f0010\n"
        "worker_frame=cosmic::LevelAnalyzer::reach · LevelAnalyzer.cpp:412 · CosmicPlatformer.exe+0x2f1a40\n"
        "crash=exception\ncode=EXCEPTION_CPP\nstatus=0xe06d7363\ncpp_type_raw=.?AVbad_alloc@std@@\nmessage=bad allocation\nthread=1234 principal\n"
        "scene=GameScene\nlevel=sylvanox_03\nscope=Mise à jour\n"
        "mem=working_set 4110417920\nmem=peak_working_set 4294967296\nmem=private 4200000000\nmem=commit 4300000000\n"
        "mem=total_phys 17179869184\nmem=avail_phys 104857600\nmem=load 99\nmem=total_page 19327352832\nmem=avail_page 52428800\n"
        "reg=rip 0x00007ffc8c1b5f69\nreg=rsp 0x000000e0c1aff000\nreg=rax 0x0000000000000000\n"
        "stack-begin=\nKERNELBASE.dll+0x35f69 RaiseException+0x69\n"
        "CosmicPlatformer.exe+0x1a2b40 cosmic::GameScene::update(float)+0x410 (C:\\a\\PlatformGame\\ui\\screens\\GameScene.cpp:1841)\nstack-end=\n"
        "thread-begin=5555 autre Audio\nCosmicPlatformer.exe+0x200000 cosmic::AudioSystem::updateLoops()+0x8\nthread-end=\n"
        "dump=0\ndump_error=MiniDumpWriteDump : erreur 0x8007000e (mémoire insuffisante)\n");
    FileUtil::writeTextAtomic(dir.path / "session_999995.marker", "cosmic-session 1\nversion=2.128.0\n");
    CHECK(crash::collect(dir.path).size() == 2);
    {
        // 2.132: a task that failed, the game going on without its result (its report).
        auto failing = COSMIC_ASYNC([]() -> int { throw std::bad_alloc(); });
        failing.wait();
        CHECK(!task::take(failing, "le tracé de la progression du niveau").has_value());
    }
    const auto all = reports::list(dir.path);
    CHECK(all.size() == 7);

    Rig rig;
    Application& app = rig.app;
    GameServices& g = *rig.g;
    {
        AdminReports page(g, [](const std::string&, bool) {});
        page.unfoldAll(true);  // 2.132: every section of the developer's part drawn and checked
        std::set<std::string> withSections;
        page.enter();
        page.settle();
        for (Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}})
            for (Language lang : {Language::French, Language::English})
                for (const reports::Entry& e : all) {
                    app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
                    app.renderer().refreshOutputSize();
                    i18n::setLanguage(lang);
                    page.open(e.file);
                    UIContext& ui = g.ui;
                    auto frame = [&](bool audit) {
                        app.runFrames(1);
                        app.renderer().refreshOutputSize();
                        ui.begin(app, 1.0f / 60.0f);
                        if (audit) i18n::startAudit();
                        // ADMINISTRATION's body for « reports », as AdminScene places it (its panel reduced when it needs the room).
                        const Rect inner = adminnav::sectionInner(ui, "reports");
                        page.draw(inner);
                        page.drawTooltip();
                        ui.end();
                        return inner;
                    };
                    page.enter(true);
                    page.settle();
                    frame(false);
                    page.settle();
                    frame(false);
                    const bool en = lang == Language::English;
                    const char* where = en ? "en" : "fr";
                    // The preview page after page (its whole content: every section is drawn once and checked).
                    float offset = 0.0f;
                    for (int pageNo = 0; pageNo < 40; ++pageNo) {
                        page.scrollPreview(offset);
                        const Rect inner = frame(en);
                        if (en) {
                            for (const auto& fnd : i18n::auditFindings()) {
                                std::printf("  [en %.0f %s] %s : « %s » (%s)\n", size.x, e.file.c_str(), fnd.reason.c_str(), fnd.text.c_str(), fnd.part.c_str());
                                CHECK(false);
                            }
                            i18n::stopAudit();
                        }
                        const AdminReportsLayout& L = page.lastLayout();
                        CHECK(page.selected() == e.file);
                        CHECK(L.previewShown);
                        CHECK(L.listed == static_cast<int>(all.size()));
                        CHECK(!L.rows.empty());
                        // The parts: in the panel, the toolbar above the list and the preview, side by side.
                        CHECK(inside(L.toolbar, inner) && inside(L.list, inner) && inside(L.preview, inner));
                        CHECK(L.toolbar.bottom() <= L.list.y && L.toolbar.bottom() <= L.preview.y);
                        CHECK(!overlaps(L.list, L.preview));
                        for (size_t a = 0; a < L.buttons.size(); ++a) {
                            CHECK(inside(L.buttons[a], inner));
                            for (size_t b = a + 1; b < L.buttons.size(); ++b) CHECK(!overlaps(L.buttons[a], L.buttons[b]));
                        }
                        for (const Rect& row : L.rows) CHECK(inside(row, L.list));
                        // Every text: in its part, in its room (fitted, shortened), over no other text, no button, no chart.
                        for (size_t a = 0; a < L.texts.size(); ++a) {
                            const AdminReportsLayout::Text& t = L.texts[a];
                            const Rect& part = t.area == 1 ? L.list : t.area == 2 ? L.preview : L.toolbar;
                            if (!inside(t.r, part)) std::printf("  [%s %.0f %s] hors de sa zone : « %s »\n", where, size.x, e.file.c_str(), t.text.c_str());
                            CHECK(inside(t.r, part));
                            float w = 0.0f;
                            {
                                std::optional<i18n::Verbatim> raw;
                                if (t.verbatim) raw.emplace();
                                w = ui.text().measure(t.text, t.face, ui.s(t.size)).x;
                            }
                            if (w > t.r.w + 1.0f) std::printf("  [%s %.0f] « %s » : %.1f > %.1f\n", where, size.x, t.text.c_str(), w, t.r.w);
                            CHECK(w <= t.r.w + 1.0f || t.r.h > ui.s(t.size) * 1.5f);  // a wrapped text: its lines inside
                            for (size_t b = a + 1; b < L.texts.size(); ++b) {
                                if (overlaps(t.r, L.texts[b].r))
                                    std::printf("  [%s %.0f] « %s » sur « %s »\n", where, size.x, t.text.c_str(), L.texts[b].text.c_str());
                                CHECK(!overlaps(t.r, L.texts[b].r));
                            }
                            for (const Rect& bt : L.buttons) CHECK(!overlaps(t.r, bt));
                            for (const Rect& bl : L.blocks) {
                                if (overlaps(t.r, bl)) std::printf("  [%s %.0f] « %s » sur un graphique\n", where, size.x, t.text.c_str());
                                CHECK(!overlaps(t.r, bl));
                            }
                        }
                        CHECK(L.previewContent > 0.0f);
                        // 2.132: the developer's sections, every one unfolded.
                        CHECK(L.sectionsOpen == static_cast<int>(L.sections.size()));
                        if (!L.sections.empty()) withSections.insert(e.file);
                        if (offset + L.body.h >= L.previewContent) break;
                        offset += L.body.h * 0.75f;
                    }
                }
        // 2.132: every report but the one of a session that ended without a word has its developer's sections.
        CHECK(withSections.size() == all.size() - 1);
        // « Générer un rapport de performance »: the monitor's snapshot written by a worker, then listed and selected.
        i18n::setLanguage(Language::French);
        page.setFilter(static_cast<int>(reports::Kind::Crash));
        const size_t before = reports::list(dir.path).size();
        perf::Monitor& live = perf::monitor();
        const uint64_t t0 = perf::nowNs();
        live.reset(t0);
        live.tick(t0);
        for (int i = 1; i <= 30; ++i) live.tick(t0 + static_cast<uint64_t>(i) * 8 * kMs);
        page.generate();
        page.settle();
        const auto after = reports::list(dir.path);
        CHECK(after.size() == before + 1);
        if (!after.empty()) {
            CHECK(after.front().kind == reports::Kind::Performance && after.front().trigger == "manual");
            CHECK(page.selected() == after.front().file);  // shown at once, whatever kind the list showed
        }
    }
    reports::setDirectory({});
}

// ------------------------------------------------------------------ 2.132: the history of the frames since the launch

TEST_CASE("frame history (perf): a fixed memory, every frame counted exactly, frame by frame then second by second") {
    // Bounded whatever the session lasts: no allocation, a fixed size (under a megabyte).
    CHECK(sizeof(perf::FrameHistory) < 1024u * 1024u);
    auto h = std::make_unique<perf::FrameHistory>();
    CHECK(h->frames() == 0 && h->nowS() == 0.0 && !h->live().valid);
    // 1000 frames of 8 ms: 8 seconds.
    for (int i = 1; i <= 1000; ++i) h->push(i * 0.008, 8.0f);
    CHECK(h->frames() == 1000);
    CHECK_NEAR(h->totalMs(), 8000.0, 1e-6);
    CHECK_NEAR(h->nowS(), 8.0, 1e-9);
    std::vector<perf::Column> cols(8);
    CHECK(h->columns(0.0, 8.0 + 1e-9, cols.data(), 8) == 0);  // frame by frame
    uint64_t n = 0;
    double sum = 0.0;
    for (const perf::Column& c : cols) {
        n += c.b.frames;
        sum += c.b.sumMs;
        CHECK(c.b.frames >= 124 && c.b.frames <= 126);
        CHECK_NEAR(c.b.avgFps(), 125.0f, 0.01f);
        CHECK(c.b.minMs == 8.0f && c.b.maxMs == 8.0f);
    }
    CHECK(n == 1000);
    CHECK_NEAR(sum, 8000.0, 1e-6);
    // One column per frame: when it ended, alone in it.
    std::vector<perf::Column> one(400);
    h->columns(7.0, 8.0 + 1e-9, one.data(), 400);
    int single = 0;
    for (const perf::Column& c : one)
        if (c.b.frames == 1 && c.frameEndS > 0.0) ++single;
    CHECK(single >= 125 && single <= 126);
    // The figures of now: 125 frames per second, 8 ms, the 1 % low too.
    {
        const perf::FrameHistory::Live& lv = h->live();
        CHECK(lv.valid);
        CHECK_NEAR(lv.fps, 125.0f, 0.5f);
        CHECK_NEAR(lv.ms, 8.0f, 0.01f);
        CHECK_NEAR(lv.low1Fps, 125.0f, 0.5f);
    }
    // A hitch of 60 ms (its action named), a stall of 300 ms, then the « 1 % bas » falls, not the average much.
    static const char* kLoad = "Chargement du niveau";
    double t = 8.0;
    t += 0.060;
    h->push(t, 60.0f, kLoad);
    t += 0.300;
    h->push(t, 300.0f, nullptr);
    for (int i = 0; i < 200; ++i) h->push(t += 0.008, 8.0f);
    CHECK(h->hitches() == 2 && h->stalls() == 1);
    perf::HitchMark marks[8];
    const int nm = h->marks(0.0, h->nowS() + 1.0, marks, 8);
    CHECK(nm == 2);
    if (nm == 2) {
        CHECK_NEAR(marks[0].atS, 8.0, 1e-6);  // when it started
        CHECK(marks[0].ms == 60.0f && marks[0].what == kLoad);
        CHECK(marks[1].ms == 300.0f && marks[1].what == nullptr);
    }
    for (int i = 0; i < 40; ++i) h->push(t += 0.008, 8.0f);  // the figures are kept a quarter of a second
    const perf::FrameHistory::Live lv = h->live();
    CHECK(lv.valid && lv.fps > 120.0f);
    CHECK(lv.low1Fps < 20.0f);  // the stall is among the 1 % slowest of the last five seconds
    // The second that holds the stall: in its column, exactly.
    std::vector<perf::Column> secs(10);
    h->columns(0.0, 10.0, secs.data(), 10);
    CHECK(secs[8].b.stalls == 1 && secs[8].b.hitches == 2 && secs[8].b.maxMs == 300.0f);
    // A time never goes back (a clock that jumps): the frame counted at the last time.
    const double last = h->nowS();
    h->push(last - 5.0, 8.0f);
    CHECK(h->nowS() == last);
    // Reset: nothing left.
    h->reset();
    CHECK(h->frames() == 0 && h->hitches() == 0 && h->totalMs() == 0.0);
}

TEST_CASE("frame history (perf): twelve hours at 40 images per second — the launch still there, coarser, every frame counted") {
    auto h = std::make_unique<perf::FrameHistory>();
    const int perSecond = 40;
    const int64_t seconds = 12 * 3600;
    const uint64_t total = static_cast<uint64_t>(seconds) * perSecond;
    uint64_t pushed = 0;
    for (int64_t s = 0; s < seconds; ++s)
        for (int k = 1; k <= perSecond; ++k) {
            // A hitch at 5 s, and one every six seconds after the first hour (more than the marks kept).
            const bool hitch = (s == 5 && k == 1) || (s >= 3600 && s % 6 == 0 && k == 1);
            h->push(static_cast<double>(s) + k / static_cast<double>(perSecond) - 1e-7, hitch ? 60.0f : 25.0f, hitch ? "Une action" : nullptr);
            ++pushed;
        }
    CHECK(h->frames() == total && pushed == total);
    const uint64_t hitches = 1 + static_cast<uint64_t>((seconds - 3600) / 6);
    CHECK(h->hitches() == hitches && h->stalls() == 0);
    CHECK_NEAR(h->totalMs(), 25.0 * static_cast<double>(total - hitches) + 60.0 * static_cast<double>(hitches), 1e-3);
    // Level 2: 2 048 slots of 10 s cover 5 h 41: twelve hours are in slots of 40 s.
    CHECK(h->sessionSlotS() == 40.0);
    CHECK(h->coveredFrom(2) == 0.0);
    CHECK_NEAR(h->coveredFrom(1), static_cast<double>(seconds - 3600), 1.0);
    CHECK(h->coveredFrom(0) > static_cast<double>(seconds) - 900.0);  // 32 768 frames: 13 min 39 s
    CHECK(h->levelFor(0.0) == 2 && h->levelFor(static_cast<double>(seconds) - 1800.0) == 1 && h->levelFor(static_cast<double>(seconds) - 60.0) == 0);
    // The whole session in 100 columns (each wider than a slot): every frame in one of them, the hitch of the launch too.
    std::vector<perf::Column> cols(100);
    CHECK(h->columns(0.0, static_cast<double>(seconds), cols.data(), 100) == 2);
    uint64_t n = 0, hit = 0;
    double sum = 0.0;
    for (const perf::Column& c : cols) {
        n += c.b.frames;
        hit += c.b.hitches;
        sum += c.b.sumMs;
    }
    CHECK(n == total && hit == hitches);
    CHECK_NEAR(sum, h->totalMs(), 1e-3);
    CHECK(cols[0].b.hitches == 1 && cols[0].b.maxMs == 60.0f);  // the one of the fifth second
    CHECK(cols[0].spanT0 == 0.0);
    // The last half hour second by second: 72 000 frames, exactly.
    std::vector<perf::Column> half(90);
    CHECK(h->columns(static_cast<double>(seconds) - 1800.0, static_cast<double>(seconds), half.data(), 90) == 1);
    n = 0;
    for (const perf::Column& c : half) {
        n += c.b.frames;
        CHECK(c.b.frames == 800);  // 20 s each
        CHECK_NEAR(c.spanT1 - c.spanT0, 20.0, 1e-9);
    }
    CHECK(n == 72000);
    // The last minute frame by frame.
    std::vector<perf::Column> minute(60);
    CHECK(h->columns(static_cast<double>(seconds) - 60.0, static_cast<double>(seconds), minute.data(), 60) == 0);
    n = 0;
    for (const perf::Column& c : minute) n += c.b.frames;
    CHECK(n == 2400);
    // The marks: the last 4 096 kept (oldest first), every hitch still counted.
    std::vector<perf::HitchMark> marks(8192);
    const int nm = h->marks(0.0, static_cast<double>(seconds) + 1.0, marks.data(), 8192);
    CHECK(nm == perf::FrameHistory::kMarks);
    CHECK(marks[0].atS < marks[static_cast<size_t>(nm - 1)].atS);
    CHECK(marks[0].what != nullptr && std::string(marks[0].what) == "Une action");
}

TEST_CASE("frame history (perf): the window of the curve — live, scrolled back to the launch, zoomed around a time") {
    perf::TimeWindow w;
    // A session shorter than the span: all of it.
    w.update(10.0);
    CHECK(w.live && w.end == 10.0 && w.start(10.0) == 0.0);
    // Live: the last minute.
    w.update(600.0);
    CHECK(w.end == 600.0 && w.start(600.0) == 540.0);
    // Back in time: no longer live; the session goes on, the window stays where it is.
    w.pan(-100.0, 600.0);
    CHECK(!w.live && w.end == 500.0);
    w.update(700.0);
    CHECK(!w.live && w.end == 500.0);
    // Forward to the end: live again.
    w.pan(250.0, 700.0);
    CHECK(w.live && w.end == 700.0);
    // Zoomed live: the right edge stays the last frame.
    w.zoom(0.5, 650.0, 700.0);
    CHECK(w.live && w.span == 30.0 && w.end == 700.0);
    // Zoomed back in time: the time under the pointer stays where it is on screen.
    w.span = 100.0;
    w.pan(-200.0, 700.0);
    CHECK(!w.live && w.end == 500.0 && w.start(700.0) == 400.0);
    w.zoom(0.5, 450.0, 700.0);
    CHECK_NEAR(w.shownSpan(700.0), 50.0, 1e-9);
    CHECK_NEAR(w.start(700.0), 425.0, 1e-9);
    CHECK_NEAR((450.0 - w.start(700.0)) / w.shownSpan(700.0), 0.5, 1e-9);
    // Never closer than a second, never wider than the session.
    for (int i = 0; i < 40; ++i) w.zoom(0.5, 440.0, 700.0);
    CHECK(w.shownSpan(700.0) == perf::TimeWindow::kMinSpan);
    for (int i = 0; i < 40; ++i) w.zoom(2.0, 440.0, 700.0);
    CHECK(w.shownSpan(700.0) == 700.0 && w.start(700.0) == 0.0 && w.end == 700.0);
    // The launch, then further back: the window stops at 0.
    w.span = 60.0;
    w.goStart(700.0);
    CHECK(!w.live && w.start(700.0) == 0.0 && w.end == 60.0);
    w.pan(-30.0, 700.0);
    CHECK(w.start(700.0) == 0.0);
    // « En direct ».
    w.goLive(800.0);
    CHECK(w.live && w.end == 800.0);
    w.update(900.0);
    CHECK(w.end == 900.0);
}

TEST_CASE("frame history (perf): the place of the FPS display — a free corner, moved past what takes it, never jumping") {
    const Rect screen{0, 0, 1280, 720};
    const Vec2 sz{300, 30};
    const float m = 14.0f;
    // Nothing taken: the bottom left.
    Rect r = FpsPill::place(screen, sz, m, {}, {});
    CHECK(r.x == 14.0f && r.y == 720.0f - 14.0f - 30.0f && r.w == 300.0f && r.h == 30.0f);
    // A block in the bottom left corner: above it.
    const Rect block{0, 600, 400, 120};
    r = FpsPill::place(screen, sz, m, {block}, {});
    CHECK(r.x == 14.0f && r.bottom() <= block.y - m + 0.01f);
    // A tall column on the left (above the middle): the bottom right.
    const Rect column{0, 200, 400, 520};
    r = FpsPill::place(screen, sz, m, {column}, {});
    CHECK(r.right() == 1280.0f - 14.0f && r.y == 720.0f - 14.0f - 30.0f);
    // The place of the previous frame, while free, even when an earlier corner is free again.
    const Rect previous = r;
    r = FpsPill::place(screen, sz, m, {}, previous);
    CHECK(r.x == previous.x && r.y == previous.y);
    // Never over a block it was given, wherever they are (or, all taken, its usual corner).
    uint64_t seed = 12345;
    auto rnd = [&](float a, float b) {
        seed = seed * 6364136223846793005ull + 1442695040888963407ull;
        return a + (b - a) * static_cast<float>((seed >> 33) % 100000) / 100000.0f;
    };
    const Rect fallback{14.0f, 720.0f - 14.0f - 30.0f, 300.0f, 30.0f};
    int placedFree = 0;
    for (int k = 0; k < 400; ++k) {
        std::vector<Rect> taken;
        const int count = static_cast<int>(rnd(0.0f, 7.0f));
        for (int i = 0; i < count; ++i) taken.push_back({rnd(0, 1200), rnd(0, 680), rnd(20, 500), rnd(20, 200)});
        r = FpsPill::place(screen, sz, m, taken, {});
        CHECK(screen.containsRect(r));
        bool free = true;
        for (const Rect& t : taken) free = free && !r.intersects(t);
        if (!free) CHECK(r.x == fallback.x && r.y == fallback.y);
        placedFree += free;
    }
    if (placedFree <= 250) std::printf("  placée libre %d fois sur 400\n", placedFree);
    CHECK(placedFree > 250);
}

TEST_CASE("ADMINISTRATION > Rapports: « Courbe en direct » fits at 1280 x 720 and 1920 x 1080, in French and in English, live and scrolled back") {
    TempDir dir("live");
    reports::setDirectory(dir.path);
    Rig rig;
    Application& app = rig.app;
    GameServices& g = *rig.g;
    // A session of two hours by hand: 60 then 144 images per second, hitches (one named), a stall at 10 minutes.
    // 2.249: the monitor's clock set to its end, so the real frames drawn below follow it (in a process older than two
    // hours, the runner's, they came hours later and the live curve showed only them).
    const uint64_t nowNs = perf::nowNs();
    perf::monitor().reset(nowNs - std::min<uint64_t>(nowNs, 7201ull * 1000000000ull));
    perf::FrameHistory& h = perf::monitor().history();
    h.reset();
    static const char* kLoad = "Chargement du niveau";
    double t = 0.0;
    for (int i = 0; t < 7200.0; ++i) {
        float ms = t < 3600.0 ? 16.6f : 6.9f;
        const char* what = nullptr;
        if (i % 9000 == 4500) ms = 80.0f, what = kLoad;
        if (i == 36000) ms = 400.0f;
        t += ms / 1000.0;
        h.push(t, ms, what);
    }
    CHECK(h.hitches() > 5 && h.stalls() == 1);
    {
        AdminReports page(g, [](const std::string&, bool) {});
        page.enter();
        page.settle();
        for (Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}})
            for (Language lang : {Language::French, Language::English})
                for (int view = 0; view < 3; ++view) {
                    app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
                    app.renderer().refreshOutputSize();
                    i18n::setLanguage(lang);
                    page.open(AdminReports::kLive);
                    page.setLiveFps(view != 2);
                    perf::TimeWindow& w = page.liveWindow();
                    UIContext& ui = g.ui;
                    auto frame = [&](bool audit) {
                        app.runFrames(1);
                        app.renderer().refreshOutputSize();
                        ui.begin(app, 1.0f / 60.0f);
                        if (audit) i18n::startAudit();
                        // ADMINISTRATION's body for « reports », as AdminScene places it (its panel reduced when it needs the room).
                        const Rect inner = adminnav::sectionInner(ui, "reports");
                        page.draw(inner);
                        page.drawTooltip();
                        ui.end();
                        return inner;
                    };
                    // 0: live (the last minute); 1: scrolled back to the launch, zoomed out to ten minutes (a stall in
                    // it); 2: the same in frame times.
                    if (view == 0) {
                        w.span = 60.0;
                        w.goLive(h.nowS());
                    } else {
                        w.span = 900.0;
                        w.goStart(h.nowS());
                    }
                    frame(false);
                    const bool en = lang == Language::English;
                    const char* where = en ? "en" : "fr";
                    float offset = 0.0f;
                    for (int pageNo = 0; pageNo < 10; ++pageNo) {
                        page.scrollPreview(offset);
                        const Rect inner = frame(en);
                        if (en) {
                            for (const auto& fnd : i18n::auditFindings()) {
                                std::printf("  [en %.0f live %d] %s : « %s » (%s)\n", size.x, view, fnd.reason.c_str(), fnd.text.c_str(), fnd.part.c_str());
                                CHECK(false);
                            }
                            i18n::stopAudit();
                        }
                        const AdminReportsLayout& L = page.lastLayout();
                        CHECK(page.selected() == AdminReports::kLive);
                        CHECK(L.previewShown);
                        CHECK(inside(L.liveRow, L.list));
                        CHECK(inside(L.toolbar, inner) && inside(L.list, inner) && inside(L.preview, inner));
                        CHECK(!overlaps(L.list, L.preview));
                        if (pageNo == 0) {
                            // The curve and the session under it, in the preview; the frames drawn, the hitches marked.
                            CHECK(inside(L.livePlot, L.preview) && inside(L.liveOverview, L.preview));
                            CHECK(!overlaps(L.livePlot, L.liveOverview));
                            CHECK(L.liveColumns > 20);
                            if (view == 0) CHECK(w.live && w.end == h.nowS());
                            else CHECK(!w.live && w.start(h.nowS()) == 0.0 && L.liveMarks >= 1);
                        }
                        for (size_t a = 0; a < L.buttons.size(); ++a) {
                            CHECK(inside(L.buttons[a], inner));
                            for (size_t b = a + 1; b < L.buttons.size(); ++b) CHECK(!overlaps(L.buttons[a], L.buttons[b]));
                        }
                        for (size_t a = 0; a < L.texts.size(); ++a) {
                            const AdminReportsLayout::Text& tx = L.texts[a];
                            const Rect& part = tx.area == 1 ? L.list : tx.area == 2 ? L.preview : L.toolbar;
                            if (!inside(tx.r, part)) std::printf("  [%s %.0f live %d] hors de sa zone : « %s »\n", where, size.x, view, tx.text.c_str());
                            CHECK(inside(tx.r, part));
                            float wd = 0.0f;
                            {
                                std::optional<i18n::Verbatim> raw;
                                if (tx.verbatim) raw.emplace();
                                wd = ui.text().measure(tx.text, tx.face, ui.s(tx.size)).x;
                            }
                            if (wd > tx.r.w + 1.0f && tx.r.h <= ui.s(tx.size) * 1.5f) std::printf("  [%s %.0f live %d] « %s » : %.1f > %.1f\n", where, size.x, view, tx.text.c_str(), wd, tx.r.w);
                            CHECK(wd <= tx.r.w + 1.0f || tx.r.h > ui.s(tx.size) * 1.5f);
                            for (size_t b = a + 1; b < L.texts.size(); ++b) {
                                if (overlaps(tx.r, L.texts[b].r))
                                    std::printf("  [%s %.0f live %d] « %s » sur « %s »\n", where, size.x, view, tx.text.c_str(), L.texts[b].text.c_str());
                                CHECK(!overlaps(tx.r, L.texts[b].r));
                            }
                            for (const Rect& bt : L.buttons) CHECK(!overlaps(tx.r, bt));
                            for (const Rect& bl : L.blocks) {
                                if (overlaps(tx.r, bl)) std::printf("  [%s %.0f live %d] « %s » sur la courbe\n", where, size.x, view, tx.text.c_str());
                                CHECK(!overlaps(tx.r, bl));
                            }
                        }
                        if (offset + L.body.h >= L.previewContent) break;
                        offset += L.body.h * 0.75f;
                    }
                }
        // The window's buttons do what they say: « Lancement » then « En direct ».
        i18n::setLanguage(Language::French);
        perf::TimeWindow& w = page.liveWindow();
        w.goStart(h.nowS());
        CHECK(!w.live);
        w.goLive(h.nowS());
        CHECK(w.live);
    }
    h.reset();
    reports::setDirectory({});
}

TEST_CASE("memory probe (2.146.1): the system asked about the memory by a thread of its own — measures in order, one waiting at most, never on the caller") {
    SystemProbe probe;
    CHECK(probe.latest().serial == 0);  // nothing measured yet
    const std::thread::id caller = std::this_thread::get_id();
    std::atomic<bool> elsewhere{false};
    std::atomic<int> order{0}, firstAt{-1}, secondAt{-1};
    CHECK(probe.post([&] {
        elsewhere = std::this_thread::get_id() != caller;
        firstAt = order++;
    }));
    probe.request(false);
    probe.request(false);  // the first still waits: nothing more asked
    CHECK(probe.post([&] { secondAt = order++; }));
    probe.drain();
    CHECK(elsewhere.load());
    CHECK(firstAt.load() == 0);
    CHECK(secondAt.load() == 1);
    const SystemProbe::Result r = probe.latest();
    CHECK(r.serial == 1);       // the two requests made one measure
    CHECK(!r.heap.valid);       // the heap only when asked (« Surveillance des performances »)
    probe.request(true);
    probe.drain();
    CHECK(probe.latest().serial == 2);
}
