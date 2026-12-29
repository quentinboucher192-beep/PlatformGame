#pragma once

// The diagnostics of one session of the game (docs/PERFORMANCE.md), started by main():
//   · the performance monitor measures the main thread (Perf.h);
//   · the reports go to <user folder>/reports (Reports.h);
//   · the sessions before that ended badly become crash reports, this session's marker is opened
//     and the crash handlers installed (CrashGuard.h);
//   · the watchdog writes a hang report when no frame starts for a while, and marks it resolved
//     when the game comes back (Watchdog.h);
//   · at a clean end, a « lenteur » report when the session had stalls or hitches (PerfReport.h).
// 2.146.1: the watchdog and the « lenteur » report only with « Surveillance des performances » (setMonitoring, off by
// default); the crash reports always.
// Nothing is sent anywhere: the reports stay on this computer.

#include <functional>
#include <optional>
#include <vector>

#include "engine/core/Paths.h"
#include "engine/core/Reports.h"

namespace cosmic::diag {

struct Options {
    bool crashGuard = true;  // the marker and the handlers (off: automated checks that crash on purpose)
    bool watchdog = true;    // off for automated checks (headless: frames may wait on purpose)
    double hangSeconds = 5.0;
};

/// After Paths::init: everything above started. Returns the crash reports written now for the
/// earlier sessions (the game may tell the player that it closed unexpectedly).
std::vector<fs::path> start(const Options& o);
/// After the window opened: what the reports say of the computer (and the marker, for a crash).
void describeSystem(const reports::SystemInfo& info);
/// The « Images par seconde » setting changed (the reports tell it).
void setFpsLimit(int fpsLimit);
/// 2.146.1: « Surveillance des performances » (Paramètres › Graphismes, off by default): on, the watchdog writes its
/// hang reports, a session with hitches ends with a « lenteur » report and the heap's summary is measured (by a worker,
/// Application). Off, none of them. The crash reports never depend on it: always on.
void setMonitoring(bool on);
bool monitoring();
/// A clean end: the watchdog stopped, the session's « lenteur » report written when worth it
/// (`sessionReport`), the marker removed.
void finish(bool sessionReport);
/// 2.237 (main thread, each frame, after the monitor's tick): when the game has stayed under perf::kLowFps for
/// perf::kLowFpsSeconds seconds in a row, a « lenteur » report written now (trigger « low_fps »), not only at the end:
/// a game killed or crashed while it crawls still leaves it. The snapshot is taken here, the report built and written by
/// `post` (another thread: the frame never waits); at most kMaxLiveSlowReports a session, kLiveSlowGapS apart. Only
/// with « Surveillance des performances ». Returns true when a report was asked.
inline constexpr int kMaxLiveSlowReports = 3;
inline constexpr double kLiveSlowGapS = 600.0;
bool checkSustainedSlow(const std::function<bool(std::function<void()>)>& post);
/// The hang reports the watchdog wrote during this session.
int hangsThisSession();

}  // namespace cosmic::diag
