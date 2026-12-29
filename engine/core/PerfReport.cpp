#include "engine/core/PerfReport.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace cosmic::perf {

namespace {
double r2(double v) { return std::round(v * 100.0) / 100.0; }
double r1(double v) { return std::round(v * 10.0) / 10.0; }
/// "5,2" (French decimal comma; whole numbers without decimals).
std::string fr1(double v) {
    const double r = r1(v);
    if (r == std::floor(r)) return std::to_string(static_cast<int64_t>(r));
    std::string s = std::format("{:.1f}", r);
    std::replace(s.begin(), s.end(), '.', ',');
    return s;
}

Json eventJson(const Event& e) {
    Json j = {{"at_s", r1(e.atS)}, {"ms", r1(e.ms)}, {"scene", std::string(e.scene.view())}, {"level", std::string(e.level.view())}};
    if (e.what) {
        j["action"] = e.what;
        j["action_ms"] = r1(e.whatMs);
    }
    // 2.145: a frame's phases (the time of each, in the order of phaseName) and its page faults, when known.
    bool phases = false;
    for (float p : e.phaseMs) phases = phases || p > 0.0f;
    if (phases) {
        Json ph = Json::object();
        for (int i = 0; i < kPhaseCount; ++i)
            if (e.phaseMs[i] > 0.0f) ph[phaseName(static_cast<Phase>(i))] = r1(e.phaseMs[i]);
        j["phases_ms"] = ph;
    }
    if (e.pageFaults > 0) j["page_faults"] = e.pageFaults;
    return j;
}

Json crumbsJson(const std::vector<Crumb>& crumbs) {
    Json out = Json::array();
    for (const Crumb& c : crumbs) out.push_back({{"at_s", r1(c.atS)}, {"text", c.text}});
    return out;
}

}  // namespace

std::string summaryOf(const Snapshot& s) {
    std::string out = std::format("{} images/s en moyenne", static_cast<int64_t>(std::lround(s.avgFps())));
    // Each part whole (the translation finds it as it is): 0 and 1 are singular in French.
    if (s.hitches == 0) out += " · aucune saccade";
    else if (s.hitches == 1) out += " · 1 saccade";
    else out += std::format(" · {} saccades", s.hitches);
    if (s.stalls == 1) out += " · 1 arrêt";
    else if (s.stalls > 1) out += std::format(" · {} arrêts", s.stalls);
    // The worst blocking action (else the slowest one), when there is one.
    const ActionStat* worst = nullptr;
    for (const ActionStat& a : s.actions)
        if (a.slow > 0 && (!worst || a.worstMs > worst->worstMs)) worst = &a;
    if (worst) out += std::format(" · {} : {} ms", worst->name, static_cast<int64_t>(std::lround(worst->worstMs)));
    // 2.236.1: a minimised window's minutes, slowed on purpose, said apart (never in the average).
    if (s.hiddenMs >= 60000.0) out += std::format(" · {} min fenêtre réduite, hors des mesures", static_cast<int64_t>(std::lround(s.hiddenMs / 60000.0)));
    return out;
}

Json reportJson(const Snapshot& s, reports::Kind kind, const std::string& trigger) {
    Json j = reports::header(kind, summaryOf(s));
    j["trigger"] = trigger;
    j["session_s"] = r1(s.sessionS);
    j["thresholds"] = {{"slow_ms", kSlowMs}, {"blocking_ms", kBlockingMs}, {"hitch_ms", kHitchMs}, {"stall_ms", kStallMs}};
    const double low1 = s.p99Ms > 0.0f ? 1000.0 / s.p99Ms : 0.0, low01 = s.p999Ms > 0.0f ? 1000.0 / s.p999Ms : 0.0;
    j["frames"] = {{"count", s.frames},          {"avg_ms", r2(s.avgMs())},  {"avg_fps", r1(s.avgFps())}, {"p99_ms", r2(s.p99Ms)},
                   {"low1_fps", r1(low1)},       {"p999_ms", r2(s.p999Ms)}, {"low01_fps", r1(low01)},   {"worst_ms", r1(s.worstMs)},
                   {"hitches", s.hitches},       {"stalls", s.stalls},     {"pauses", s.pauses},
                   {"paused_s", r1(s.pausedMs / 1000.0)}, {"hidden_frames", s.hiddenFrames}, {"hidden_s", r1(s.hiddenMs / 1000.0)}};
    Json phases = Json::array();
    for (int i = 0; i < kPhaseCount; ++i)
        phases.push_back({{"name", phaseName(static_cast<Phase>(i))}, {"avg_ms", r2(s.phaseAvgMs[i])}, {"worst_ms", r1(s.phaseWorstMs[i])}});
    j["phases"] = phases;
    Json timeline = Json::array();
    for (const Second& sec : s.timeline) timeline.push_back({r2(sec.avgMs), r1(sec.maxMs), sec.frames});
    j["timeline"] = timeline;
    Json recent = Json::array();
    for (float ms : s.recent) recent.push_back(r2(ms));
    j["recent"] = recent;
    Json worst = Json::array(), hitches = Json::array(), slow = Json::array();
    for (const Event& e : s.worst) worst.push_back(eventJson(e));
    for (const Event& e : s.hitchList) hitches.push_back(eventJson(e));
    for (const Event& e : s.slowList) slow.push_back(eventJson(e));
    j["worst_frames"] = worst;
    j["hitches"] = hitches;
    j["slow_actions"] = slow;
    Json actions = Json::array();
    for (const ActionStat& a : s.actions)
        actions.push_back({{"name", a.name ? a.name : ""},
                           {"count", a.count},
                           {"slow", a.slow},
                           {"blocking", a.blocking},
                           {"total_ms", r1(a.totalMs)},
                           {"avg_ms", r2(a.count ? a.totalMs / static_cast<double>(a.count) : 0.0)},
                           {"worst_ms", r1(a.worstMs)},
                           {"worst_at_s", r1(a.worstAtS)},
                           {"worst_scene", std::string(a.worstScene.view())},
                           {"worst_level", std::string(a.worstLevel.view())}});
    j["actions"] = actions;
    j["breadcrumbs"] = crumbsJson(s.crumbs);
    j["context"] = {{"scene", s.scene}, {"level", s.level}};
    return j;
}

HangState hangState(const Monitor& m, uint64_t nowNs) {
    HangState h;
    const uint64_t beat = m.lastTickNs(), start = m.startNs();
    h.blockedS = beat && nowNs > beat ? static_cast<double>(nowNs - beat) / 1e9 : 0.0;
    h.sessionS = nowNs > start ? static_cast<double>(nowNs - start) / 1e9 : 0.0;
    const int d = m.depth();
    for (int i = 0; i < d; ++i) {
        const char* name = m.stackName(i);
        const uint64_t t0 = m.stackStartNs(i);
        h.stack.push_back({name ? name : "?", t0 && nowNs > t0 ? static_cast<double>(nowNs - t0) / 1e6 : 0.0});
    }
    Label sc, lv;
    m.readContext(sc, lv);
    h.scene = std::string(sc.view());
    h.level = std::string(lv.view());
    h.recent = m.recentFrames(240);
    h.crumbs = m.recentCrumbs();
    return h;
}

std::string hangSummary(const HangState& h, bool resolved, double blockedS) {
    const std::string where = h.stack.empty() ? std::string() : " · " + h.stack.back().name;
    if (resolved) return std::format("Bloqué {} s, puis le jeu a repris", fr1(blockedS)) + where;
    return std::format("Le jeu ne répond plus depuis {} s", fr1(blockedS)) + where;
}

Json hangReportJson(const HangState& h, double thresholdS) {
    Json j = reports::header(reports::Kind::Hang, hangSummary(h, false, h.blockedS));
    j["trigger"] = "watchdog";
    j["resolved"] = false;
    j["blocked_s"] = r1(h.blockedS);
    j["threshold_s"] = thresholdS;
    j["session_s"] = r1(h.sessionS);
    Json stack = Json::array();
    for (const HangState::Frame& f : h.stack) stack.push_back({{"name", f.name}, {"since_ms", r1(f.sinceMs)}});
    j["stack"] = stack;
    j["context"] = {{"scene", h.scene}, {"level", h.level}};
    Json recent = Json::array();
    for (float ms : h.recent) recent.push_back(r2(ms));
    j["recent"] = recent;
    j["breadcrumbs"] = crumbsJson(h.crumbs);
    return j;
}

Json resolvedHang(Json report, double blockedS) {
    report["resolved"] = true;
    report["blocked_s"] = r1(blockedS);
    std::string where;
    if (report.contains("stack") && report["stack"].is_array() && !report["stack"].empty())
        where = " · " + jstr(report["stack"].back(), "name");
    report["summary"] = std::format("Bloqué {} s, puis le jeu a repris", fr1(blockedS)) + where;
    return report;
}

}  // namespace cosmic::perf
