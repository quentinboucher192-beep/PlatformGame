#include "engine/core/Diagnostics.h"

#include <atomic>
#include <memory>

#include <mutex>

#include "engine/core/CrashGuard.h"
#include "engine/core/Log.h"
#include "engine/core/Perf.h"
#include "engine/core/PerfReport.h"
#include "engine/core/ReportExtras.h"
#include "engine/core/StackTrace.h"
#include "engine/core/SystemStats.h"
#include "engine/core/Tasks.h"
#include "engine/core/Watchdog.h"

#ifndef COSMIC_BUILD_COMMIT
#define COSMIC_BUILD_COMMIT "inconnu"
#endif

namespace cosmic::diag {

namespace {

Watchdog g_watchdog;
std::mutex g_mutex;              // the hang being reported (the watchdog's thread and finish)
std::optional<fs::path> g_hangFile;
Json g_hangReport;
double g_hangSeconds = 5.0;
bool g_started = false;
// 2.146.1 (« Surveillance des performances », off by default): the watchdog's hang reports, the « lenteur » report of a
// session and the heap's summary only while it is on; the crash reports always (crash::install, never turned off).
std::atomic<bool> g_monitoring{false};
bool g_watchdogAllowed = false;  // Options::watchdog (off for the automated checks)
int g_liveReports = 0;           // 2.237: the « low_fps » reports of this session (checkSustainedSlow)
uint64_t g_lastLiveNs = 0;

/// 2.132: the main thread's stack at the moment of the hang (taken from this thread: Windows suspends it the time to
/// read its context, Linux asks it by a signal), its functions named, its registers.
Json mainThreadJson() {
    stack::Raw raw;
    std::vector<std::pair<std::string, uint64_t>> regs;
    std::string why;
    Json j = Json::object();
    if (!stack::captureMainThread(raw, &regs, &why)) {
        j["error"] = why;
        return j;
    }
    j["stack"] = stack::toJson(stack::symbolize(raw));
    Json r = Json::object();
    for (const auto& [name, v] : regs) r[name] = stack::hex(v);
    if (!r.empty()) j["registers"] = r;
    j["thread"] = std::to_string(stack::mainThreadId());
    return j;
}

void onHang(uint64_t /*beatNs*/, uint64_t nowNs) {
    // On the watchdog's thread: the main thread is stuck, what it was doing is read from the
    // monitor's atomics. The game is never stopped.
    Json mainThread = mainThreadJson();  // first: the moment of the hang
    const perf::HangState h = perf::hangState(perf::monitor(), nowNs);
    Json report = perf::hangReportJson(h, g_hangSeconds);
    report["main_thread"] = std::move(mainThread);
    reports::addDebugInfo(report);
    auto file = reports::write(report);
    {
        std::lock_guard lock(g_mutex);
        g_hangFile = file;
        g_hangReport = std::move(report);
    }
    const std::string where = h.stack.empty() ? std::string("?") : h.stack.back().name;
    Log::warn("Le jeu ne répond plus depuis {:.1f} s ({}) : rapport de blocage écrit", h.blockedS, where);
    if (file) crash::noteHang(Paths::toUtf8(file->filename()), false);
}

void onRecover(uint64_t blockedNs) {
    std::lock_guard lock(g_mutex);
    const double s = static_cast<double>(blockedNs) / 1e9;
    Log::info("Le jeu répond de nouveau après {:.1f} s de blocage", s);
    if (!g_hangFile) return;
    g_hangReport = perf::resolvedHang(std::move(g_hangReport), s);
    reports::rewrite(*g_hangFile, g_hangReport);
    crash::noteHang(Paths::toUtf8(g_hangFile->filename()), true);
    g_hangFile.reset();
}

void startWatchdog() {
    Watchdog::Options wo;
    wo.hangSeconds = g_hangSeconds;
    g_watchdog.onHang = onHang;
    g_watchdog.onRecover = onRecover;
    g_watchdog.start(wo, [] { return perf::monitor().lastTickNs(); }, [] { return perf::nowNs(); });
}

}  // namespace

std::vector<fs::path> start(const Options& o) {
    perf::setMainThread();
    stack::registerMainThread();  // 2.132: its stack readable by the watchdog
    task::installThrowStacks();   // 2.132: where an exception of a task was thrown
    reports::noteMemory("lancement");
    reports::SystemInfo info = reports::systemInfo();
    info.os = reports::osDescription();
    if (info.cores <= 0) info.cores = sysinfo::cpuCores();
    if (info.ramMb <= 0) info.ramMb = sysinfo::ramMb();
    reports::setSystemInfo(info);
    std::vector<fs::path> found;
    if (o.crashGuard) {
        found = crash::collect(reports::directory());
        for (const fs::path& f : found) Log::warn("Session précédente terminée anormalement : rapport {}", Paths::toUtf8(f.filename()));
        if (!crash::install(reports::directory())) Log::warn("Rapports de plantage indisponibles (dossier des rapports en lecture seule ?)");
    }
    g_hangSeconds = o.hangSeconds;
    g_watchdogAllowed = o.watchdog;
    if (o.watchdog && g_monitoring) startWatchdog();  // else when the setting turns it on (setMonitoring)
    g_started = true;
    return found;
}

void describeSystem(const reports::SystemInfo& info) {
    reports::SystemInfo s = info;
    if (s.os.empty()) s.os = reports::systemInfo().os;
    // 2.132: the processor, the graphics card and its driver, in every report.
    const sysinfo::Gpu gpu = sysinfo::gpu();
    if (s.cpu.empty()) s.cpu = sysinfo::cpuName();
    if (s.gpu.empty()) s.gpu = gpu.name;
    if (s.gpuDriver.empty()) s.gpuDriver = gpu.driver;
    if (s.cores <= 0) s.cores = sysinfo::cpuCores();
    if (s.ramMb <= 0) s.ramMb = sysinfo::ramMb();
    reports::setSystemInfo(s);
    crash::note("renderer", s.renderer);
    crash::note("display", s.display);
    // 2.132: the graphics card and its driver, the build, the modules now loaded (the drivers came with the window).
    if (!gpu.name.empty()) crash::note("gpu", gpu.name);
    if (!gpu.driver.empty()) crash::note("driver", gpu.driver);
    crash::note("commit", COSMIC_BUILD_COMMIT);
    crash::noteModules();
}

void setFpsLimit(int fpsLimit) {
    reports::SystemInfo s = reports::systemInfo();
    s.fpsLimit = fpsLimit;
    reports::setSystemInfo(s);
}

void setMonitoring(bool on) {
    if (g_monitoring.exchange(on) == on) return;
    Log::info("Surveillance des performances : {}", on ? "activée" : "désactivée");
    if (!g_started || !g_watchdogAllowed) return;
    if (on) startWatchdog();
    else g_watchdog.stop();
}

bool monitoring() { return g_monitoring.load(); }

void finish(bool sessionReport) {
    if (!g_started) return;
    g_started = false;
    g_watchdog.stop();
    if (sessionReport && g_monitoring && perf::onMainThread()) {
        const perf::Snapshot snap = perf::monitor().snapshot(perf::nowNs());
        if (snap.noteworthy()) {
            Json report = perf::reportJson(snap, reports::Kind::Slow, "session_end");
            reports::addDebugInfo(report);
            if (auto f = reports::write(report))
                Log::info("Session avec des saccades : rapport de lenteur {}", Paths::toUtf8(f->filename()));
        }
    }
    crash::finish();
}

bool checkSustainedSlow(const std::function<bool(std::function<void()>)>& post) {
    if (!g_started || !g_monitoring || !perf::onMainThread()) return false;
    perf::Monitor& m = perf::monitor();
    if (m.lowSeconds() < perf::kLowFpsSeconds) return false;
    m.clearLowSeconds();
    const uint64_t now = perf::nowNs();
    if (g_liveReports >= kMaxLiveSlowReports) return false;
    if (g_lastLiveNs != 0 && static_cast<double>(now - g_lastLiveNs) / 1e9 < kLiveSlowGapS) return false;
    auto snap = std::make_shared<perf::Snapshot>(m.snapshot(now));
    const bool posted = post([snap] {
        Json report = perf::reportJson(*snap, reports::Kind::Slow, "low_fps");
        reports::addDebugInfo(report);
        if (auto f = reports::write(report))
            Log::info("Images par seconde très basses depuis {} s : rapport de lenteur {}", perf::kLowFpsSeconds, Paths::toUtf8(f->filename()));
    });
    if (!posted) return false;
    ++g_liveReports;
    g_lastLiveNs = now;
    return true;
}

int hangsThisSession() { return g_watchdog.hangs(); }

}  // namespace cosmic::diag
