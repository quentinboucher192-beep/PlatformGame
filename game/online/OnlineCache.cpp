#include "game/online/OnlineCache.h"

#include <algorithm>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

#include "engine/core/BackgroundWrites.h"
#include "engine/core/FileUtil.h"
#include "engine/core/Tasks.h"
#include "packaging/Sha256.h"

namespace cosmic {

namespace {
int64_t toEpoch(std::chrono::system_clock::time_point t) {
    return std::chrono::duration_cast<std::chrono::seconds>(t.time_since_epoch()).count();
}

/// The file of an entry, as `Json{{"format", …}, {"version", 1}, {"key", key}, {"fetched_at", …}, {"data", data},
/// {"meta", meta}}.dump()` writes it (its keys in order), without copying the answer into a new document.
std::string fileText(const std::string& key, int64_t fetchedAt, const Json& data, const Json& meta) {
    std::string t = "{\"data\":";
    t += data.dump();
    t += ",\"fetched_at\":" + std::to_string(fetchedAt) + ",\"format\":\"cosmic.online_cache\",\"key\":" + Json(key).dump() + ",\"meta\":";
    t += meta.dump();
    t += ",\"version\":1}";
    return t;
}
}  // namespace

// 2.143.1: the thread writing the files (one at a time, in the order asked), and pruning the folder now and then.
struct OnlineCache::Writer {
    struct Job {
        fs::path file;
        std::string key;
        int64_t fetchedAt = 0;
        std::shared_ptr<const Json> data, meta;
        std::shared_ptr<std::atomic<uint64_t>> textBytes;
    };
    fs::path dir;
    size_t max = 400;
    std::mutex m;
    std::condition_variable wake, idle;
    std::deque<Job> jobs;
    bool busy = false, stop = false;
    Job current;  // being written (busy)
    size_t sincePrune = 0;
    std::thread thread;

    Writer(fs::path d, size_t maxFiles) : dir(std::move(d)), max(maxFiles) {
        thread = std::thread(COSMIC_THREAD_BODY([this] { run(); }));
    }
    ~Writer() {
        {
            std::lock_guard<std::mutex> l(m);
            stop = true;
        }
        wake.notify_all();
        if (thread.joinable()) thread.join();
    }
    void push(Job j) {
        {
            std::lock_guard<std::mutex> l(m);
            jobs.push_back(std::move(j));
        }
        backgroundwrites::queued();
        wake.notify_one();
    }
    size_t pending() {
        std::lock_guard<std::mutex> l(m);
        return jobs.size() + (busy ? 1 : 0);
    }
    void flush() {
        std::unique_lock<std::mutex> l(m);
        idle.wait(l, [&] { return jobs.empty() && !busy; });
    }
    /// The newest answer waiting to be written to `file` (or being written), if any: read from memory, never waited for.
    std::optional<Job> find(const fs::path& file) {
        std::lock_guard<std::mutex> l(m);
        for (auto it = jobs.rbegin(); it != jobs.rend(); ++it)
            if (it->file == file) return *it;
        if (busy && current.file == file) return current;
        return std::nullopt;
    }
    void run() {
        for (;;) {
            Job j;
            {
                std::unique_lock<std::mutex> l(m);
                wake.wait(l, [&] { return stop || !jobs.empty(); });
                if (jobs.empty()) return;  // stopped, everything written
                j = std::move(jobs.front());
                jobs.pop_front();
                busy = true;
                current = j;
            }
            try {
                const std::string text = fileText(j.key, j.fetchedAt, *j.data, *j.meta);
                if (j.textBytes) j.textBytes->store(text.size());
                std::error_code ec;
                fs::create_directories(dir, ec);
                FileUtil::writeTextAtomic(j.file, text);
                if (++sincePrune >= 64) {
                    sincePrune = 0;
                    prune();
                }
            } catch (...) {  // out of memory, a full disk: this answer is not kept on disk
                task::noteFailureQuietly(__FILE__, __LINE__);
            }
            {
                std::lock_guard<std::mutex> l(m);
                busy = false;
                current = Job{};
            }
            backgroundwrites::written();
            idle.notify_all();
        }
    }
    /// The oldest files beyond `max` removed (the folder listed now and then, not at each answer).
    void prune() {
        std::error_code ec;
        std::vector<std::pair<fs::file_time_type, fs::path>> files;
        for (const auto& f : fs::directory_iterator(dir, ec))
            if (f.path().extension() == ".json") files.push_back({fs::last_write_time(f.path(), ec), f.path()});
        if (files.size() <= max) return;
        std::sort(files.begin(), files.end());
        for (size_t i = 0; i + max < files.size(); ++i) fs::remove(files[i].second, ec);
    }
};

OnlineCache::OnlineCache(fs::path dir, size_t maxEntries, uint64_t maxBytes) : dir_(std::move(dir)), max_(maxEntries), maxBytes_(maxBytes) {}

OnlineCache::~OnlineCache() = default;  // the writer (when this is its last owner) finishes its files, then stops
OnlineCache::OnlineCache(OnlineCache&&) noexcept = default;
OnlineCache& OnlineCache::operator=(OnlineCache&&) noexcept = default;

fs::path OnlineCache::fileFor(const std::string& key) const { return dir_ / (Sha256::hex(key).substr(0, 40) + ".json"); }

void OnlineCache::put(const std::string& key, const Json& data, const Json& meta) {
    Stored s;
    s.data = std::make_shared<const Json>(data);
    s.meta = std::make_shared<const Json>(meta);
    s.fetchedAt = std::chrono::system_clock::now();
    s.textBytes = std::make_shared<std::atomic<uint64_t>>(0);
    if (!dir_.empty()) {
        if (!writer_) writer_ = std::make_shared<Writer>(dir_, max_);
        writer_->push({fileFor(key), key, toEpoch(s.fetchedAt), s.data, s.meta, s.textBytes});
    } else {
        s.textBytes->store(data.dump().size() + meta.dump().size());  // memory only (tests): measured here
    }
    mem_[key] = std::move(s);
    if (mem_.size() > max_) prune();
    trimMemory();
}

std::optional<OnlineCache::Entry> OnlineCache::get(const std::string& key) {
    if (auto it = mem_.find(key); it != mem_.end()) return Entry{*it->second.data, *it->second.meta, it->second.fetchedAt};
    if (dir_.empty()) return std::nullopt;
    // An answer still waiting for its file (left the memory meanwhile): taken from the writer, never waited for.
    if (writer_)
        if (std::optional<Writer::Job> j = writer_->find(fileFor(key))) {
            Stored s{j->data, j->meta, std::chrono::system_clock::time_point(std::chrono::seconds(j->fetchedAt)), j->textBytes};
            Entry e{*s.data, *s.meta, s.fetchedAt};
            mem_[key] = std::move(s);
            trimMemory();
            return e;
        }
    auto text = FileUtil::readText(fileFor(key));
    if (!text) return std::nullopt;
    Json j = Json::parse(*text, nullptr, false);
    // The key is stored to rule out hash collisions and foreign files.
    if (!j.is_object() || jstr(j, "format") != "cosmic.online_cache" || jstr(j, "key") != key) return std::nullopt;
    Entry e;
    e.data = j.value("data", Json());
    e.meta = j.value("meta", Json());
    e.fetchedAt = std::chrono::system_clock::time_point(std::chrono::seconds(jget<int64_t>(j, "fetched_at", 0)));
    Stored s{std::make_shared<const Json>(e.data), std::make_shared<const Json>(e.meta), e.fetchedAt,
             std::make_shared<std::atomic<uint64_t>>(text->size())};
    mem_[key] = std::move(s);
    trimMemory();
    return e;
}

size_t OnlineCache::clear() {
    mem_.clear();
    size_t n = 0;
    if (dir_.empty()) return 0;
    if (writer_) writer_->flush();  // nothing written after the folder is emptied
    std::error_code ec;
    if (!fs::exists(dir_, ec)) return 0;
    for (const auto& f : fs::directory_iterator(dir_, ec)) {
        if (f.path().extension() == ".json" && fs::remove(f.path(), ec)) ++n;
    }
    return n;
}

uint64_t OnlineCache::memoryBytes() const {
    uint64_t b = 0;
    for (const auto& [k, s] : mem_) b += k.size() + (s.textBytes ? s.textBytes->load() : 0) * kJsonOverhead;
    return b;
}

size_t OnlineCache::pendingWrites() const { return writer_ ? writer_->pending() : 0; }

void OnlineCache::flush() {
    if (writer_) writer_->flush();
}

void OnlineCache::prune() {
    // Drop the oldest half of the memory entries; the files are pruned by the writer (beyond max_, the oldest).
    std::vector<std::pair<std::chrono::system_clock::time_point, std::string>> order;
    for (const auto& [k, e] : mem_) order.push_back({e.fetchedAt, k});
    std::sort(order.begin(), order.end());
    for (size_t i = 0; i < order.size() / 2; ++i) mem_.erase(order[i].second);
}

void OnlineCache::trimMemory() {
    // 2.143.1: beyond maxBytes_ (about), the oldest answers leave the memory (their files stay: read back if asked).
    uint64_t total = memoryBytes();
    if (total <= maxBytes_ || mem_.size() <= 1) return;
    std::vector<std::pair<std::chrono::system_clock::time_point, std::string>> order;
    for (const auto& [k, e] : mem_) order.push_back({e.fetchedAt, k});
    std::sort(order.begin(), order.end());
    for (size_t i = 0; i + 1 < order.size() && total > maxBytes_ / 4 * 3; ++i) {
        auto it = mem_.find(order[i].second);
        total -= std::min(total, it->first.size() + (it->second.textBytes ? it->second.textBytes->load() : 0) * kJsonOverhead);
        mem_.erase(it);
    }
}

}  // namespace cosmic
