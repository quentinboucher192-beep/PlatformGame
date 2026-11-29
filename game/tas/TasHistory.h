#pragma once

// The history of the machine's runs published on Cosmic Online (docs/TAS.md « Historique des TAS »):
// every revision an administrator published for a level and a category, as the public list gives it
// (GET /api/v1/tas, its `history`), kept on this computer (<saves>/tas_online/history/index.json) so
// that it is shown offline too.
//
// A revision of the version of the level installed here (its ranked fingerprint) and of this game's
// simulation is downloaded in the background, once the current runs are (TasOnline.h), one at a time:
// its bytes checked against the list (SHA-256, size), its record against what the list says, then
// PLAYED AGAIN on a worker thread exactly as the current run is (TasVerifier, game/tas/TasVerify.h).
// Verified, its two files are written OFF THE MAIN THREAD in history/<level>/<CATEGORY>.<revision>.json
// and .cprz (the layout of data/tas, one pair of files per revision); refused, it is remembered (never
// downloaded again) and never shown as playable. A revision of another version of the level or of the
// simulation is never downloaded: it cannot be played again here (« ancienne version du niveau : non
// rejouable »), and is listed as such, never hidden, never faked.
//
// The run shipped with the game (data/tas) and the current run downloaded (TasOnline.h) COUNT AS THEIR
// REVISION when they are it: the same level, category, version of the level and of the simulation, and
// the same time (the server refuses a second run of the same time for a version): never downloaded again.

#include <cstdint>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Paths.h"
#include "game/tas/TasFile.h"
#include "game/tas/TasOnline.h"

namespace cosmic {

class OnlineService;
class ContentDatabase;
class LevelFingerprints;

/// One revision of a pair, as the list gives it.
struct TasHistoryEntry {
    TasOnlineEntry run;    // the server's fields (revision, time, date, version, files)
    bool current = false;  // the current run of the pair (the server's)
};

/// The revisions of a level in a category, newest first.
struct TasHistoryPair {
    std::string levelId;
    RunCategory category = RunCategory::AnyPercent;
    int total = 0;  // every revision the server has (it gives the newest ones only)
    std::vector<TasHistoryEntry> revisions;
};

/// What this computer knows of a revision: "verified" (its files in history/), "refused" (and why), or nothing.
struct TasHistoryVerdict {
    std::string status, why;
};

/// The history kept (<dir>/index.json) and the verified revisions' files (<dir>/<level>/).
class TasHistoryStore {
public:
    static constexpr size_t kMaxPairs = 512;
    static constexpr size_t kMaxRevisionsPerPair = 200;

    explicit TasHistoryStore(fs::path dir = {}) : dir_(std::move(dir)) {}
    void setDir(fs::path dir) { dir_ = std::move(dir); }
    const fs::path& dir() const { return dir_; }
    void load();
    /// The index as written (saveText(): on any thread).
    std::string indexText() const;
    bool save() const;
    static bool saveText(const fs::path& dir, const std::string& text);

    /// The `history` of the list just received from `server` replaces the one kept (another server: its
    /// files and verdicts are forgotten first, its revision numbers are its own). False when the list has
    /// none (a server before the history): nothing changes. Every entry is checked (TasOnlineEntry::fromJson,
    /// its pair's level and category); the bounds are this game's own.
    bool readList(const Json& data, const std::string& server);
    const std::string& server() const { return server_; }
    const TasHistoryPair* pair(const std::string& levelId, RunCategory c) const;
    const std::map<std::string, TasHistoryPair>& pairs() const { return pairs_; }

    TasHistoryVerdict verdict(const TasOnlineEntry& e) const;
    void noteVerified(const TasOnlineEntry& e);
    void noteRefused(const TasOnlineEntry& e, const std::string& why);

    /// <dir>/<level>/<CATEGORY>.<revision>.json, its replay "<CATEGORY>.<revision>.cprz" next to it.
    fs::path recordPath(const TasOnlineEntry& e) const;
    static std::string replayName(const TasOnlineEntry& e);
    /// The verified revision's record (its replay there: sourceRoot set), nullopt otherwise.
    std::optional<TasRecord> verified(const TasOnlineEntry& e) const;
    /// Writes a verified revision's files (on any thread): its replay, then its record (named for it).
    static bool writeFiles(const fs::path& recordFile, TasRecord rec, const std::string& replayBytes);

    /// The revisions to download: of the installed version (`hashOf`: its ranked fingerprint, "" none)
    /// and of this simulation, without a verdict, and not already here (`local`: the shipped or the
    /// current run is it). Newest first.
    std::vector<TasOnlineEntry> wanted(const std::function<std::string(const std::string&)>& hashOf,
                                       const std::function<bool(const TasOnlineEntry&)>& local) const;

private:
    static std::string verdictKey(const TasOnlineEntry& e);
    fs::path dir_;
    std::string server_;
    std::map<std::string, TasHistoryPair> pairs_;  // "<level>/<CATEGORY>"
    /// "<level>/<CATEGORY>/<revision>": {record_sha256, replay_sha256, status, why, checked_at}
    Json verdicts_ = Json::object();
};

/// The run kept in a folder of the layout of data/tas (`root`) when it IS revision `e`: the same level,
/// category, fingerprint, simulation and time, its replay there (sourceRoot set). Nullopt otherwise.
std::optional<TasRecord> tasRunMatching(const fs::path& root, const TasOnlineEntry& e);

/// The game's side: the history read with the list (TasOnline), the revisions of the installed version
/// downloaded one by one once the current runs are, checked on their own verifier's thread, written off
/// the main thread. Main thread (update()).
class TasHistory {
public:
    TasHistory(OnlineService& online, ContentDatabase& content, LevelFingerprints& fingerprints)
        : online_(online), content_(content), fingerprints_(fingerprints) {}
    ~TasHistory();
    TasHistory(const TasHistory&) = delete;
    TasHistory& operator=(const TasHistory&) = delete;

    /// <saves>/tas_online/history: the history kept (offline too); `fetch`: downloads allowed.
    void start(const fs::path& dir, bool fetch);
    /// The list GET /api/v1/tas just received from `server`.
    void onList(const Json& data, const std::string& server);
    /// Every frame; `idle`: the current runs are downloaded and checked (the history comes after them).
    void update(bool idle);

    const TasHistoryStore& store() const { return store_; }
    TasHistoryStore& store() { return store_; }
    /// Changes with every list and every verdict (the screens' caches).
    uint64_t generation() const { return generation_; }
    bool busy() const;
    /// The revision being downloaded or checked now.
    bool working(const TasOnlineEntry& e) const;
    /// Whether this game may download (online allowed): a revision not downloaded yet waits for it.
    bool fetching() const { return fetch_; }

private:
    struct Write {
        TasOnlineEntry entry;
        std::future<bool> done;
    };
    void pump();
    void changed();  // a new generation, unique to the whole game (the screens' caches outlive an instance)
    void saveSoon() { saveDirty_ = true; }
    OnlineService& online_;
    ContentDatabase& content_;
    LevelFingerprints& fingerprints_;
    TasHistoryStore store_;
    TasVerifier verifier_;
    std::optional<TasOnlineEntry> current_;  // being downloaded or checked
    std::vector<Write> writes_;
    std::future<bool> save_;
    std::set<std::string> skipped_;  // download failures: asked again with the next list
    bool fetch_ = false, dirty_ = false, saveDirty_ = false, wasIdle_ = false;
    uint64_t generation_ = 0;
    std::shared_ptr<int> life_ = std::make_shared<int>(0);
};

}  // namespace cosmic
