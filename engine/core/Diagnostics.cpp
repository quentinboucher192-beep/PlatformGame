#include "engine/core/Diagnostics.h"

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
    if (o.watchdog) {
        g_hangSeconds = o.hangSeconds;
        Watchdog::Options wo;
        wo.hangSeconds = o.hangSeconds;
        g_watchdog.onHang = onHang;
        g_watchdog.onRecover = onRecover;
        g_watchdog.start(wo, [] { return perf::monitor().lastTickNs(); }, [] { return perf::nowNs(); });
    }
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

void finish(bool sessionReport) {
    if (!g_started) return;
    g_started = false;
    g_watchdog.stop();
    if (sessionReport && perf::onMainThread()) {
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

int hangsThisSession() { return g_watchdog.hangs(); }

}  // namespace cosmic::diag
