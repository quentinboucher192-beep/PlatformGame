#pragma once

// The reports of the game (docs/PERFORMANCE.md): JSON files in the user folder, `reports/`, read and
// shown by ADMINISTRATION › Rapports. Four kinds:
//   · performance  written on demand (« Générer un rapport de performance »): the frames, the phases of
//                  the loop, the slowest actions, the session's timeline (PerfReport.h);
//   · slow         « lenteur »: the same, written by itself at the end of a session that had hitches or
//                  stalls (what blocked the main thread, where);
//   · hang         « blocage »: the main thread stopped ticking for a while (Watchdog.h): where it was,
//                  its actions, the last frames, the breadcrumbs; marked resolved when the game recovers;
//   · crash        « plantage »: what the crash handler wrote (CrashGuard.h), or a session that ended
//                  without closing properly (« Le jeu s'est fermé de façon inattendue »).
// Nothing personal: no player name, no address, the home folder written « ~ » (scrub). Nothing is sent
// anywhere: the files stay on this computer. The newest kKeep of each kind are kept.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Paths.h"

namespace cosmic::reports {

enum class Kind { Performance, Slow, Hang, Crash };
inline constexpr int kKindCount = 4;
inline constexpr int kFormatVersion = 1;
/// The reports kept of each kind (the oldest beyond it are removed when one is written).
inline constexpr size_t kKeep = 30;

const char* kindId(Kind k);  // "performance", "slow", "hang", "crash"
std::optional<Kind> kindFromId(const std::string& id);
/// The French name of a kind (« Performance », « Lenteur », « Blocage », « Plantage »).
const char* kindLabel(Kind k);

/// The folder of the reports (created on demand). Default: <user folder>/reports.
void setDirectory(const fs::path& dir);
fs::path directory();

/// What the reports say about this computer (nothing personal).
struct SystemInfo {
    std::string os;        // « Windows 10.0 (build 19045) », « Linux 6.8.0 »
    std::string renderer;  // SDL's renderer (« direct3d11 », « opengl »…)
    std::string display;   // « 1920 × 1080 »
    int cores = 0;
    int ramMb = 0;
    int fpsLimit = 0;      // the « Images par seconde » setting (FramePacer.h)
    // 2.132: the processor, the graphics card and its driver (engine/core/SystemStats.h).
    std::string cpu, gpu, gpuDriver;
};
void setSystemInfo(const SystemInfo& s);
SystemInfo systemInfo();
/// The operating system and its version (no name of the computer nor of its user).
std::string osDescription();

/// `s` without what could tell who the player is: the home folder (and the user folder) become « ~ »,
/// whatever the slashes.
std::string scrub(const std::string& s);
/// Every string of `j` (keys and values) scrubbed.
Json scrubJson(const Json& j);

/// "2026-12-10T15:04:05Z" (UTC) of now.
std::string nowIso();
/// The common part of every report: format, kind, date, game version, system, summary (French).
Json header(Kind k, const std::string& summary);

/// Writes `report` (scrubbed) as a new file of `dir` (atomically), then keeps the newest kKeep of each kind.
/// Returns its path (nullopt when it cannot be written).
std::optional<fs::path> write(const Json& report, const fs::path& dir);
std::optional<fs::path> write(const Json& report);
/// Writes `report` over an existing report's file (a hang report resolved).
bool rewrite(const fs::path& file, const Json& report);
/// Removes the oldest reports of each kind of `dir` beyond `keep` (and the dump files that go with them).
void prune(const fs::path& dir, size_t keep = kKeep);

/// A report of the list (read from its file).
struct Entry {
    fs::path path;
    std::string file;      // its name
    Kind kind = Kind::Performance;
    std::string created;   // ISO UTC
    std::string version;   // of the game that wrote it
    std::string summary;   // French
    std::string trigger;   // « manual », « session_end », « watchdog », « signal »…
    bool resolved = false; // a hang the game recovered from
    int64_t bytes = 0;
};
/// Every report of `dir`, newest first (unreadable files skipped). Reads the files: off the main thread.
std::vector<Entry> list(const fs::path& dir);
/// One report's content (nullopt: unreadable, or not a report).
std::optional<Json> load(const fs::path& file);
/// Removes a report (and its dump file, if any).
bool remove(const fs::path& file);

}  // namespace cosmic::reports
