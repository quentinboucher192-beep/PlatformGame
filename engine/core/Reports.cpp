#include "engine/core/Reports.h"
#include "CosmicVersion.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <mutex>
#include <system_error>

#include "engine/core/FileUtil.h"
#include "engine/core/ReportExtras.h"
#include "engine/core/Log.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <sys/utsname.h>
#endif

namespace cosmic::reports {

namespace {
std::mutex g_mutex;
fs::path g_dir;
SystemInfo g_system;
std::mutex g_nameMutex;
std::string g_lastStamp;
int g_serial = 0;  // the reports written in the same millisecond (their names sort as written)

/// "20261210-150405-123": sorts as the time it was written (UTC).
std::string fileStamp() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t t = std::chrono::system_clock::to_time_t(now);
    const int ms = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000);
    std::tm u{};
#ifdef _WIN32
    gmtime_s(&u, &t);
#else
    gmtime_r(&t, &u);
#endif
    char b[64];
    std::snprintf(b, sizeof b, "%04d%02d%02d-%02d%02d%02d-%03d", u.tm_year + 1900, u.tm_mon + 1, u.tm_mday, u.tm_hour, u.tm_min, u.tm_sec, ms);
    return b;
}

/// The part of a report's file name that sorts it ("performance_20261210-150405-123_002.json" → "20261210-150405-123_002").
std::string sortKey(const std::string& file) {
    const size_t u = file.find('_');
    std::string k = u == std::string::npos ? file : file.substr(u + 1);
    if (const size_t dot = k.rfind('.'); dot != std::string::npos) k = k.substr(0, dot);
    return k;
}

bool isReportFile(const fs::path& p) {
    if (p.extension() != ".json") return false;
    const std::string name = Paths::toUtf8(p.filename());
    for (int i = 0; i < kKindCount; ++i)
        if (name.rfind(std::string(kindId(static_cast<Kind>(i))) + "_", 0) == 0) return true;
    return false;
}

std::vector<std::string> homes() {
    std::vector<std::string> out;
    for (const char* var : {"HOME", "USERPROFILE"}) {
        const char* v = std::getenv(var);
        if (!v || !*v) continue;
        std::string h = v;
        while (h.size() > 1 && (h.back() == '/' || h.back() == '\\')) h.pop_back();
        if (h.size() < 3) continue;  // never « / » alone
        out.push_back(h);
        std::string other = h;
        std::replace(other.begin(), other.end(), '\\', '/');
        if (other != h) out.push_back(other);
        other = h;
        std::replace(other.begin(), other.end(), '/', '\\');
        if (other != h) out.push_back(other);
    }
    std::sort(out.begin(), out.end(), [](const std::string& a, const std::string& b) { return a.size() > b.size(); });
    return out;
}

void replaceAll(std::string& s, const std::string& from, const std::string& to) {
    if (from.empty()) return;
    for (size_t at = s.find(from); at != std::string::npos; at = s.find(from, at + to.size())) s.replace(at, from.size(), to);
}
}  // namespace

const char* kindId(Kind k) {
    switch (k) {
        case Kind::Performance: return "performance";
        case Kind::Slow: return "slow";
        case Kind::Hang: return "hang";
        case Kind::Crash: return "crash";
    }
    return "performance";
}

std::optional<Kind> kindFromId(const std::string& id) {
    for (int i = 0; i < kKindCount; ++i)
        if (id == kindId(static_cast<Kind>(i))) return static_cast<Kind>(i);
    return std::nullopt;
}

const char* kindLabel(Kind k) {
    switch (k) {
        case Kind::Performance: return "Performance";
        case Kind::Slow: return "Lenteur";
        case Kind::Hang: return "Blocage";
        case Kind::Crash: return "Plantage";
    }
    return "Performance";
}

void setDirectory(const fs::path& dir) {
    std::lock_guard lock(g_mutex);
    g_dir = dir;
}

fs::path directory() {
    std::lock_guard lock(g_mutex);
    return g_dir.empty() ? Paths::userDir() / "reports" : g_dir;
}

void setSystemInfo(const SystemInfo& s) {
    std::lock_guard lock(g_mutex);
    g_system = s;
}

SystemInfo systemInfo() {
    std::lock_guard lock(g_mutex);
    return g_system;
}

std::string osDescription() {
#ifdef _WIN32
    // RtlGetVersion tells the real version (GetVersionEx is capped by the manifest).
    using Fn = LONG(WINAPI*)(OSVERSIONINFOW*);
    if (HMODULE ntdll = GetModuleHandleW(L"ntdll.dll"))
        if (auto fn = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(ntdll, "RtlGetVersion")))) {
            OSVERSIONINFOW v{};
            v.dwOSVersionInfoSize = sizeof v;
            if (fn(&v) == 0) {
                char b[96];
                std::snprintf(b, sizeof b, "Windows %lu.%lu (build %lu)", v.dwMajorVersion, v.dwMinorVersion, v.dwBuildNumber);
                return b;
            }
        }
    return "Windows";
#else
    utsname u{};
    if (uname(&u) == 0) return std::string(u.sysname) + " " + u.release + " (" + u.machine + ")";
    return "Unix";
#endif
}

namespace {
std::string scrubWith(const std::string& s, const std::vector<std::string>& hs) {
    std::string out = s;
    for (const std::string& h : hs) replaceAll(out, h, "~");
    // Any other home folder written in a path (« /home/<name>/ », « \Users\<name>\ »): its name hidden too.
    for (const char* root : {"/home/", "/Users/", "\\Users\\", "/users/", "\\users\\"}) {
        const std::string r = root;
        for (size_t at = out.find(r); at != std::string::npos; at = out.find(r, at + 1)) {
            const size_t nameStart = at + r.size();
            size_t end = nameStart;
            while (end < out.size() && out[end] != '/' && out[end] != '\\' && out[end] != '"' && out[end] != ' ' && out[end] != '\n') ++end;
            if (end == nameStart) continue;
            out.replace(at, end - at, "~");
        }
    }
    return out;
}

// 2.132: the secrets too (ReportExtras.h): a key that names one loses its value; every text loses the tokens, the
// passwords, the e-mail and IP addresses it holds (a version « 10.0.26100.1 » is no address: kept in a field named so).
Json scrubJsonWith(const Json& j, const std::vector<std::string>& hs, bool addresses = true) {
    if (j.is_string()) {
        std::string s = scrubWith(j.get<std::string>(), hs);
        return addresses ? stripSecrets(s) : s;
    }
    if (j.is_array()) {
        Json out = Json::array();
        for (const Json& v : j) out.push_back(scrubJsonWith(v, hs, addresses));
        return out;
    }
    if (j.is_object()) {
        Json out = Json::object();
        for (auto it = j.begin(); it != j.end(); ++it) {
            const std::string key = scrubWith(it.key(), hs);
            if (secretKey(key) && (it.value().is_string() || it.value().is_number())) out[key] = "[retiré]";
            else out[key] = scrubJsonWith(it.value(), hs, addresses && key.find("version") == std::string::npos);
        }
        return out;
    }
    return j;
}
}  // namespace

std::string scrub(const std::string& s) { return scrubWith(s, homes()); }

Json scrubJson(const Json& j) { return scrubJsonWith(j, homes()); }

std::string nowIso() {
    const std::time_t t = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm u{};
#ifdef _WIN32
    gmtime_s(&u, &t);
#else
    gmtime_r(&t, &u);
#endif
    char b[64];
    std::snprintf(b, sizeof b, "%04d-%02d-%02dT%02d:%02d:%02dZ", u.tm_year + 1900, u.tm_mon + 1, u.tm_mday, u.tm_hour, u.tm_min, u.tm_sec);
    return b;
}

Json header(Kind k, const std::string& summary) {
    const SystemInfo s = systemInfo();
    Json sys = {{"os", s.os.empty() ? osDescription() : s.os},
                {"renderer", s.renderer},
                {"display", s.display},
                {"cpu_cores", s.cores},
                {"ram_mb", s.ramMb},
                {"fps_limit", s.fpsLimit}};
    if (!s.cpu.empty()) sys["cpu"] = s.cpu;
    if (!s.gpu.empty()) sys["gpu"] = s.gpu;
    if (!s.gpuDriver.empty()) sys["gpu_driver"] = s.gpuDriver;
    return {{"format", "cosmic.report"},
            {"format_version", kFormatVersion},
            {"type", kindId(k)},
            {"created", nowIso()},
            {"game_version", std::string(COSMIC_VERSION_STRING)},
            {"summary", summary},
            {"system", sys}};
}

std::optional<fs::path> write(const Json& report, const fs::path& dir) {
    const auto kind = kindFromId(jstr(report, "type"));
    if (!kind) return std::nullopt;
    std::error_code ec;
    fs::create_directories(dir, ec);
    fs::path file;
    for (int attempt = 0; attempt < 100; ++attempt) {
        std::string stamp = fileStamp();
        {
            // "<stamp>_000", "_001"… for the reports of one millisecond: sorted as written (sortKey).
            std::lock_guard<std::mutex> lock(g_nameMutex);
            g_serial = stamp == g_lastStamp ? g_serial + 1 : 0;
            g_lastStamp = stamp;
            char serial[16];
            std::snprintf(serial, sizeof serial, "_%03d", g_serial % 1000);
            stamp += serial;
        }
        const std::string name = std::string(kindId(*kind)) + "_" + stamp + ".json";
        file = dir / name;
        if (!fs::exists(file, ec)) break;
    }
    if (!FileUtil::writeTextAtomic(file, scrubJson(report).dump(1) + "\n")) {
        Log::warn("Rapport impossible à écrire : {}", scrub(Paths::toUtf8(file)));
        return std::nullopt;
    }
    prune(dir);
    return file;
}

std::optional<fs::path> write(const Json& report) { return write(report, directory()); }

bool rewrite(const fs::path& file, const Json& report) { return FileUtil::writeTextAtomic(file, scrubJson(report).dump(1) + "\n"); }

void prune(const fs::path& dir, size_t keep) {
    // Kind by kind: a session's performance reports never push a crash out.
    std::error_code ec;
    std::vector<fs::path> files[kKindCount];
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec) || !isReportFile(it->path())) continue;
        const std::string name = Paths::toUtf8(it->path().filename());
        if (auto k = kindFromId(name.substr(0, name.find('_')))) files[static_cast<int>(*k)].push_back(it->path());
    }
    for (auto& list : files) {
        if (list.size() <= keep) continue;
        std::sort(list.begin(), list.end(), [](const fs::path& a, const fs::path& b) {
            return sortKey(Paths::toUtf8(a.filename())) > sortKey(Paths::toUtf8(b.filename()));
        });
        for (size_t i = keep; i < list.size(); ++i) reports::remove(list[i]);
    }
}

std::optional<Json> load(const fs::path& file) {
    auto text = FileUtil::readText(file);
    if (!text) return std::nullopt;
    Json j = Json::parse(*text, nullptr, false);
    if (j.is_discarded() || !j.is_object() || jstr(j, "format") != "cosmic.report" || !kindFromId(jstr(j, "type"))) return std::nullopt;
    return j;
}

std::vector<Entry> list(const fs::path& dir) {
    std::vector<Entry> out;
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_regular_file(ec) || !isReportFile(it->path())) continue;
        auto j = load(it->path());
        if (!j) continue;
        Entry e;
        e.path = it->path();
        e.file = Paths::toUtf8(it->path().filename());
        e.kind = *kindFromId(jstr(*j, "type"));
        e.created = jstr(*j, "created");
        e.version = jstr(*j, "game_version");
        e.summary = jstr(*j, "summary");
        e.trigger = jstr(*j, "trigger");
        e.resolved = jget<bool>(*j, "resolved", false);
        e.bytes = static_cast<int64_t>(it->file_size(ec));
        out.push_back(std::move(e));
    }
    std::sort(out.begin(), out.end(), [](const Entry& a, const Entry& b) {
        if (a.created != b.created) return a.created > b.created;
        return sortKey(a.file) > sortKey(b.file);
    });
    return out;
}

bool remove(const fs::path& file) {
    std::error_code ec;
    fs::path dump = file;
    dump.replace_extension(".dmp");
    fs::remove(dump, ec);
    fs::path zip = file;  // 2.132: its export (« Exporter »), when there is one
    zip.replace_extension(".zip");
    fs::remove(zip, ec);
    return fs::remove(file, ec) && !ec;
}

}  // namespace cosmic::reports
