#pragma once

// The performance reports (docs/PERFORMANCE.md): a snapshot of the monitor (Perf.h) as a report
// (Reports.h) — « performance » written on demand, « slow » (lenteur) at the end of a session that
// had hitches or stalls — and the hang reports of the watchdog (Watchdog.h).

#include <string>

#include "engine/core/Json.h"
#include "engine/core/Perf.h"
#include "engine/core/Reports.h"

namespace cosmic::perf {

/// The French summary of a session (« 143 images/s en moyenne · 2 saccades · Chargement du niveau : 412 ms »).
std::string summaryOf(const Snapshot& s);
/// A performance report of `s` (`kind`: Performance or Slow; `trigger`: « manual », « session_end »).
Json reportJson(const Snapshot& s, reports::Kind kind, const std::string& trigger);

/// What the main thread was doing when it stopped ticking (read from another thread).
struct HangState {
    double blockedS = 0.0;        // since its last frame
    double sessionS = 0.0;
    struct Frame {
        std::string name;
        double sinceMs = 0.0;     // how long it has been in it
    };
    std::vector<Frame> stack;     // outermost first
    std::string scene, level;
    std::vector<float> recent;    // the last frames (ms)
    std::vector<Crumb> crumbs;
};
HangState hangState(const Monitor& m, uint64_t nowNs);
/// The French summary of a hang (resolved: how long it lasted).
std::string hangSummary(const HangState& h, bool resolved, double blockedS);
Json hangReportJson(const HangState& h, double thresholdS);
/// The same report once the game ticks again: resolved, how long it was blocked.
Json resolvedHang(Json report, double blockedS);

}  // namespace cosmic::perf
