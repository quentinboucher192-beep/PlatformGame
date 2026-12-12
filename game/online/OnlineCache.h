#pragma once

#include <atomic>
#include <chrono>
#include <map>
#include <memory>
#include <optional>
#include <string>

#include "engine/core/Json.h"
#include "engine/core/Paths.h"

namespace cosmic {

/// Last known answers of the server (leaderboards, globe, profiles), in memory and on disk,
/// so that the online screens still show something without network. Entries are never
/// presented as fresh: their age is always available.
/// 2.143.1 (docs/PERFORMANCE.md « Mémoire et chargements »): the files are written by a thread of their own, never in
/// the answer's callback on the main thread (an ADMINISTRATION's answer written there froze a frame 1,7 s on a PC whose
/// antivirus reads each file written); the answers are kept in memory within `maxBytes` (about) as well as `maxEntries`.
class OnlineCache {
public:
    struct Entry {
        Json data;
        Json meta;
        std::chrono::system_clock::time_point fetchedAt;
        double ageSeconds() const {
            return std::chrono::duration<double>(std::chrono::system_clock::now() - fetchedAt).count();
        }
    };

    /// `dir` empty: memory only.
    explicit OnlineCache(fs::path dir = {}, size_t maxEntries = 400, uint64_t maxBytes = kDefaultMaxBytes);
    /// The writes asked for are finished first.
    ~OnlineCache();
    OnlineCache(OnlineCache&&) noexcept;
    OnlineCache& operator=(OnlineCache&&) noexcept;
    OnlineCache(const OnlineCache&) = delete;
    OnlineCache& operator=(const OnlineCache&) = delete;

    void put(const std::string& key, const Json& data, const Json& meta = Json());
    std::optional<Entry> get(const std::string& key);
    /// Removes every entry (memory and disk). Returns the number of files deleted.
    size_t clear();
    size_t memoryEntries() const { return mem_.size(); }
    const fs::path& directory() const { return dir_; }
    /// 2.143.1: about what the answers kept in memory weigh (their text × kJsonOverhead), for the reports.
    uint64_t memoryBytes() const;
    /// 2.143.1: files still to write; flush() waits for them (tests).
    size_t pendingWrites() const;
    void flush();

    static constexpr uint64_t kDefaultMaxBytes = 24ull << 20;
    /// What a JSON document weighs in memory for each byte of its text (nlohmann::json's nodes, about).
    static constexpr uint64_t kJsonOverhead = 3;

private:
    struct Stored {
        std::shared_ptr<const Json> data, meta;
        std::chrono::system_clock::time_point fetchedAt;
        std::shared_ptr<std::atomic<uint64_t>> textBytes;  // measured by the writer (or when read from disk)
    };
    fs::path fileFor(const std::string& key) const;
    void prune();
    void trimMemory();

    fs::path dir_;
    size_t max_;
    uint64_t maxBytes_;
    std::map<std::string, Stored> mem_;
    struct Writer;  // its thread and its queue (OnlineCache.cpp)
    std::shared_ptr<Writer> writer_;
};

}  // namespace cosmic
