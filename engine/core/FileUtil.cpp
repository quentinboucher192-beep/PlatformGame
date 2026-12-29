#include "engine/core/FileUtil.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <ctime>
#include <deque>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>
#include <system_error>
#include <thread>

#include "engine/core/BackgroundWrites.h"
#include "engine/core/Log.h"
#include "engine/core/Perf.h"
#include "engine/core/Tasks.h"

namespace cosmic::backgroundwrites {
namespace {
std::atomic<size_t> gPending{0};
}
void queued() { gPending.fetch_add(1, std::memory_order_relaxed); }
void written() {
    size_t n = gPending.load(std::memory_order_relaxed);
    while (n > 0 && !gPending.compare_exchange_weak(n, n - 1, std::memory_order_relaxed)) {}
}
size_t pending() { return gPending.load(std::memory_order_relaxed); }
}  // namespace cosmic::backgroundwrites

namespace cosmic::FileUtil {

namespace {
// 2.143.1: the thread writing the files asked for by writeTextAtomicSoon, one at a time, the oldest asked first.
struct WriteBehind {
    std::mutex m;
    std::condition_variable wake, idle;
    std::map<std::string, std::pair<fs::path, std::string>> pending;  // by path: the content to write
    std::deque<std::string> order;
    std::string inFlightKey;  // being written (its content still read through)
    std::string inFlight;
    bool busy = false, stop = false;
    std::atomic<bool> started{false}, enabled{false};
    std::thread thread;

    ~WriteBehind() {
        {
            std::lock_guard<std::mutex> l(m);
            stop = true;
        }
        wake.notify_all();
        if (thread.joinable()) thread.join();  // everything asked for written first
    }
    void start() {
        if (started.load()) return;
        started.store(true);
        thread = std::thread(COSMIC_THREAD_BODY([this] { run(); }));
    }
    void run() {
        for (;;) {
            fs::path path;
            {
                std::unique_lock<std::mutex> l(m);
                wake.wait(l, [&] { return stop || !order.empty(); });
                if (order.empty()) return;  // stopped, nothing left
                const std::string key = order.front();
                order.pop_front();
                auto it = pending.find(key);
                if (it == pending.end()) continue;
                path = std::move(it->second.first);
                inFlight = std::move(it->second.second);
                inFlightKey = key;
                pending.erase(it);
                busy = true;
            }
            const uint64_t t0 = perf::nowNs();
            bool ok = false;
            try {
                ok = writeTextAtomic(path, inFlight);
            } catch (...) {
                task::noteFailureQuietly(__FILE__, __LINE__);
            }
            const double ms = static_cast<double>(perf::nowNs() - t0) / 1e6;
            if (!ok) Log::error("Écriture en arrière-plan impossible : {}", Paths::toUtf8(path.filename()));
            else if (ms >= 250.0) Log::info("Écriture en arrière-plan lente : {} ({} ms)", Paths::toUtf8(path.filename()), static_cast<int>(ms));
            {
                std::lock_guard<std::mutex> l(m);
                busy = false;
                inFlightKey.clear();
                inFlight.clear();
                inFlight.shrink_to_fit();
            }
            backgroundwrites::written();
            idle.notify_all();
        }
    }
    /// The content waiting for `path`, if any.
    std::optional<std::string> waiting(const fs::path& path) {
        if (!started.load()) return std::nullopt;
        const std::string key = Paths::toUtf8(path);
        std::lock_guard<std::mutex> l(m);
        if (auto it = pending.find(key); it != pending.end()) return it->second.second;
        if (busy && inFlightKey == key) return inFlight;
        return std::nullopt;
    }
};
WriteBehind& writer() {
    static WriteBehind w;
    return w;
}
}  // namespace

namespace {
std::mutex frozenM;
fs::path frozenDir;
}  // namespace

void freezeWritesUnder(const fs::path& dir) {
    flushWrites();
    std::lock_guard<std::mutex> l(frozenM);
    frozenDir = dir.empty() ? fs::path() : dir.lexically_normal();
}

bool frozen(const fs::path& path) {
    std::lock_guard<std::mutex> l(frozenM);
    if (frozenDir.empty()) return false;
    const fs::path rel = path.lexically_normal().lexically_relative(frozenDir);
    return !rel.empty() && *rel.begin() != "..";
}

void setWriteBehind(bool on) { writer().enabled.store(on); }
bool writeBehind() { return writer().enabled.load(); }

bool writeTextAtomicSoon(const fs::path& path, std::string content) {
    if (frozen(path)) return true;  // 2.165: the admin preview, its saves never kept
    WriteBehind& w = writer();
    if (!w.enabled.load() || !perf::onMainThread()) return writeTextAtomic(path, content);
    {
        std::lock_guard<std::mutex> l(w.m);
        w.start();
        const std::string key = Paths::toUtf8(path);
        auto it = w.pending.find(key);
        if (it == w.pending.end()) {
            w.pending.emplace(key, std::make_pair(path, std::move(content)));
            w.order.push_back(key);
            backgroundwrites::queued();
        } else {
            it->second.second = std::move(content);  // the newest content; its place in the order kept
        }
    }
    w.wake.notify_one();
    return true;
}

size_t flushWrites() {
    WriteBehind& w = writer();
    if (!w.started.load()) return 0;
    std::unique_lock<std::mutex> l(w.m);
    const size_t n = w.pending.size() + (w.busy ? 1 : 0);
    w.idle.wait(l, [&] { return w.order.empty() && !w.busy; });
    return n;
}

size_t pendingWrites() {
    WriteBehind& w = writer();
    if (!w.started.load()) return 0;
    std::lock_guard<std::mutex> l(w.m);
    return w.pending.size() + (w.busy ? 1 : 0);
}

std::optional<std::string> readText(const fs::path& path) {
    if (auto w = writer().waiting(path)) return w;  // 2.143.1: asked to be written, not yet on disk
    PERF_SCOPE("Lecture d'un fichier");
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

std::optional<std::vector<uint8_t>> readBinary(const fs::path& path) {
    if (auto w = writer().waiting(path)) return std::vector<uint8_t>(w->begin(), w->end());  // 2.143.1
    PERF_SCOPE("Lecture d'un fichier");
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    in.seekg(0, std::ios::end);
    auto size = in.tellg();
    if (size < 0) return std::nullopt;
    in.seekg(0, std::ios::beg);
    std::vector<uint8_t> data(static_cast<size_t>(size));
    if (size > 0) in.read(reinterpret_cast<char*>(data.data()), size);
    if (!in) return std::nullopt;
    return data;
}

bool writeTextAtomic(const fs::path& path, const std::string& content) {
    PERF_SCOPE("Écriture d'un fichier");
    if (frozen(path)) return true;
    std::error_code ec;
    if (path.has_parent_path()) fs::create_directories(path.parent_path(), ec);
    fs::path tmp = path;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) {
            Log::error("Cannot write {}", Paths::toUtf8(tmp));
            return false;
        }
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
        out.flush();
        if (!out) {
            Log::error("Write failed for {}", Paths::toUtf8(tmp));
            return false;
        }
    }
    fs::rename(tmp, path, ec);
    if (ec) {
        // Fallback for filesystems refusing replace-on-rename.
        fs::remove(path, ec);
        fs::rename(tmp, path, ec);
        if (ec) {
            Log::error("Cannot replace {}: {}", Paths::toUtf8(path), ec.message());
            return false;
        }
    }
    return true;
}

bool writeBinary(const fs::path& path, const std::vector<uint8_t>& data) {
    PERF_SCOPE("Écriture d'un fichier");
    if (frozen(path)) return true;
    std::error_code ec;
    if (path.has_parent_path()) fs::create_directories(path.parent_path(), ec);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    return static_cast<bool>(out);
}

std::optional<Json> loadJson(const fs::path& path) {
    auto text = readText(path);
    if (!text) {
        Log::warn("JSON file not found: {}", Paths::toUtf8(path));
        return std::nullopt;
    }
    try {
        return Json::parse(*text);
    } catch (const Json::parse_error& e) {
        Log::error("JSON syntax error in {}: {}", Paths::toUtf8(path), e.what());
        return std::nullopt;
    }
}

std::optional<Json> loadJsonIfExists(const fs::path& path) {
    std::error_code ec;
    if (!writer().waiting(path) && !fs::exists(path, ec)) return std::nullopt;  // normal for an optional file: nothing in the log
    return loadJson(path);
}

bool saveJson(const fs::path& path, const Json& j, int indent) {
    return writeTextAtomic(path, j.dump(indent) + "\n");
}

bool saveJsonSoon(const fs::path& path, const Json& j, int indent) { return writeTextAtomicSoon(path, j.dump(indent) + "\n"); }

bool exists(const fs::path& path) {
    std::error_code ec;
    return fs::exists(path, ec) || writer().waiting(path).has_value();
}

std::string extensionLower(const fs::path& path) {
    std::string e = Paths::toUtf8(path.extension());
    for (auto& c : e) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return e;
}

std::string slugify(const std::string& text) {
    std::string out;
    for (unsigned char c : text) {
        if (std::isalnum(c) && c < 128) {
            out.push_back(static_cast<char>(std::tolower(c)));
        } else if (c == ' ' || c == '-' || c == '_' || c == '.') {
            if (!out.empty() && out.back() != '_') out.push_back('_');
        } else if (c >= 0xC0) {
            // Start byte of an accented UTF-8 letter: approximate by its base vowel class.
            if (!out.empty() && out.back() != '_') out.push_back('e');
        }
    }
    while (!out.empty() && out.back() == '_') out.pop_back();
    if (out.empty()) out = "item";
    if (out.size() > 48) out.resize(48);
    return out;
}

std::string nowString() {
    std::time_t t = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm tmv{};
#ifdef _WIN32
    localtime_s(&tmv, &t);
#else
    localtime_r(&t, &tmv);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &tmv);
    return buf;
}

}  // namespace cosmic::FileUtil
