#include "engine/core/Diagnostics.h"

#include <mutex>

#include "engine/core/CrashGuard.h"
#include "engine/core/Log.h"
#include "engine/core/Perf.h"
#include "engine/core/PerfReport.h"
#include "engine/core/Watchdog.h"

namespace cosmic::diag {

namespace {

Watchdog g_watchdog;
std::mutex g_mutex;              // the hang being reported (the watchdog's thread and finish)
std::optional<fs::path> g_hangFile;
Json g_hangReport;
double g_hangSeconds = 5.0;
bool g_started = false;

void onHang(uint64_t /*beatNs*/, uint64_t nowNs) {
    // On the watchdog's thread: the main thread is stuck, what it was doing is read from the
    // monitor's atomics. The game is never stopped.
    const perf::HangState h = perf::hangState(perf::monitor(), nowNs);
    Json report = perf::hangReportJson(h, g_hangSeconds);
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
    reports::SystemInfo info = reports::systemInfo();
    info.os = reports::osDescription();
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
    reports::setSystemInfo(s);
    crash::note("renderer", s.renderer);
    crash::note("display", s.display);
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
            if (auto f = reports::write(perf::reportJson(snap, reports::Kind::Slow, "session_end")))
                Log::info("Session avec des saccades : rapport de lenteur {}", Paths::toUtf8(f->filename()));
        }
    }
    crash::finish();
}

int hangsThisSession() { return g_watchdog.hangs(); }

}  // namespace cosmic::diag
