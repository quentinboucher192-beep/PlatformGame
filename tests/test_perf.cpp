// Performance, reports, hangs and crashes (docs/PERFORMANCE.md): « Images par seconde » (the pacer, the
// setting, the interpolation of what is drawn between two steps), the performance monitor (frames,
// phases, actions, hitches and stalls, their culprit), the reports (written, listed, read, kept by kind,
// nothing personal in them), the watchdog (a hang detected, not a pause), the crash markers (a crash
// written by its handler, a session that ended without closing, a running game left alone), and
// ADMINISTRATION › Rapports (nothing over anything at 1280 × 720 and 1920 × 1080, in French and in English).

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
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
#include "engine/core/FileUtil.h"
#include "engine/core/FramePacer.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "engine/core/Perf.h"
#include "engine/core/PerfReport.h"
#include "engine/core/Reports.h"
#include "engine/core/Watchdog.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/online/Replay.h"
#include "saves/Settings.h"
#include "tests/TestFramework.h"
#include "ui/screens/AdminReports.h"
#include "ui/screens/Navigation.h"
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
    m->enter(kSave, t);
    m->leave(t + 320 * kMs);
    t += 322 * kMs;
    m->tick(t);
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
    // One report of each kind, as the game writes them.
    const perf::Snapshot snap = sampleSnapshot();
    CHECK(reports::write(perf::reportJson(snap, reports::Kind::Performance, "manual"), dir.path).has_value());
    CHECK(reports::write(perf::reportJson(snap, reports::Kind::Slow, "session_end"), dir.path).has_value());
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
        CHECK(reports::write(perf::resolvedHang(hang, 6.5), dir.path).has_value());
        CHECK(reports::write(hang, dir.path).has_value());
    }
    FileUtil::writeTextAtomic(dir.path / "session_999994.marker",
                              "cosmic-session 1\nversion=2.128.0\ncrash=signal\ncode=SIGSEGV\naddress=0x10\nscene=GameScene\nlevel=sylvanox_01\n"
                              "scope=Rendu\nstack-begin=\n/opt/cosmic/CosmicPlatformer(_ZN6cosmic9GameScene6renderEf+0x1a) [0x55d0c0ffee]\n"
                              "/opt/cosmic/CosmicPlatformer(main+0x40) [0x55d0c0aaaa]\nstack-end=\n");
    FileUtil::writeTextAtomic(dir.path / "session_999995.marker", "cosmic-session 1\nversion=2.128.0\n");
    CHECK(crash::collect(dir.path).size() == 2);
    const auto all = reports::list(dir.path);
    CHECK(all.size() == 6);

    Rig rig;
    Application& app = rig.app;
    GameServices& g = *rig.g;
    {
        AdminReports page(g, [](const std::string&, bool) {});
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
                    // The body of ADMINISTRATION as AdminScene places it (its tabs on their own line: the least room).
                    auto frame = [&](bool audit) {
                        app.runFrames(1);
                        app.renderer().refreshOutputSize();
                        ui.begin(app, 1.0f / 60.0f);
                        if (audit) i18n::startAudit();
                        const float W = std::min(ui.screenW() - ui.s(96), ui.s(1760)), x0 = (ui.screenW() - W) * 0.5f;
                        const float bodyY = ui.s(36) + ui.s(52) + ui.s(22) + ui.s(52) + ui.s(16);
                        const Rect body{x0, bodyY, W, ui.screenH() - bodyY - ui.s(64)};
                        const Rect inner{body.x + ui.s(22), body.y + ui.s(18), body.w - ui.s(44), body.h - ui.s(36)};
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
                        if (offset + L.body.h >= L.previewContent) break;
                        offset += L.body.h * 0.75f;
                    }
                }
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
