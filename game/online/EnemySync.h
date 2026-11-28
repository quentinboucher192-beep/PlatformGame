#pragma once
// « Nouveaux contenus » (docs/ENEMY_FORMAT.md, docs/online/ENEMY_REVISIONS.md): what a game downloads of the
// entities when it connects to Cosmic Online (at start, when it comes back online, then every 30 minutes). The
// manifest (GET /enemies/revisions) lists every entity revision with its SHA-256 (natives edited by an
// administrator, entities made online) and the animations and sheets of the entities made online; what this
// computer does not have, or has in another version, is downloaded here.
//
//   - the files come through the network thread (OnlineService::getBinary), one after the other, the bytes
//     received counted for the progress bar;
//   - each entity revision, once its files are there, is checked on a worker thread (SHA-256 of the server's,
//     then for an entity made online every rule of an import: EnemyPackage), never on the main thread;
//   - a revision checked is given to the content on the main thread, between two frames, and only while no
//     level is being played (the blocking screen ui/screens/ContentSyncScene is shown meanwhile);
//   - a file refused (download failed, SHA-256, a rule) is reported and skipped: the others are installed;
//   - 30 s without any progress (a stall), or a failure: « Jouer hors ligne » may close the screen, the game
//     keeps what it has (fully playable offline) and tries again at the next connection.

#include <atomic>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "game/enemies/EnemyPackage.h"
#include "game/online/EnemyRevisions.h"
#include "game/online/HttpTransport.h"

namespace cosmic {

class ContentDatabase;

class EnemySync {
public:
    /// Downloads `path` (a server path), at most `maxBytes`, counting the bytes in `received`; `done` on the
    /// main thread (OnlineService::getBinary; a fake one in the tests).
    using Fetch = std::function<void(const std::string& path, size_t maxBytes, std::shared_ptr<std::atomic<size_t>> received,
                                     std::function<void(const HttpResponse&)> done)>;

    /// One entity revision to download and check: its definition and, for an entity made online, the files of
    /// its animation this computer misses.
    struct Job {
        EnemyRevisionFile rev;
        std::vector<EnemyAssetFile> assets;
    };

    enum class State { Idle, Waiting, Running, Finished };

    /// Seconds without any progress after which « Jouer hors ligne » is offered.
    static constexpr float kStallSeconds = 30.0f;

    /// Starts (or, while a level is played, prepares) the download of `jobs`. `refs`: what the definitions may
    /// name (the game's lists, the entities of the manifest); `manifest`: the assets the server lists.
    /// `finished(errors)` once everything is installed or refused, or the player chose to play offline.
    void begin(std::vector<Job> jobs, EnemyRefs refs, std::map<std::string, EnemyAssetFile> manifest, std::function<void(const std::string&)> finished);
    /// Every frame, main thread. `mayInstall`: no level is played (the content may change). Returns true when
    /// something was given to the content (fingerprints, ratings to refresh).
    bool update(float dt, bool mayInstall, ContentDatabase& content, EnemyRevisionStore& store);

    State state() const { return state_; }
    /// The blocking screen is due: a download is under way, or its failures wait to be read.
    bool wantsScreen() const { return state_ == State::Running || (state_ == State::Finished && !errors_.empty() && !acknowledged_); }
    bool busy() const { return state_ == State::Waiting || state_ == State::Running; }
    int filesDone() const { return filesDone_; }
    int filesTotal() const { return filesTotal_; }
    int entitiesTotal() const { return static_cast<int>(jobs_.size()); }
    /// 0..1: the files done and the bytes of the one under way.
    float fraction() const;
    /// The entity being downloaded now ("" between two).
    std::string currentName() const;
    float stalledFor() const { return stall_; }
    bool stalled() const { return state_ == State::Running && stall_ >= kStallSeconds; }
    const std::vector<std::string>& errors() const { return errors_; }
    /// « Jouer hors ligne » may be chosen: after a failure or a stall.
    bool offlineAllowed() const { return stalled() || (!errors_.empty() && (state_ == State::Running || state_ == State::Finished)); }
    /// « Jouer hors ligne »: the downloads stop, what was installed stays; the next connection tries again.
    void playOffline();
    /// The failures read: the screen closes.
    void acknowledge() { acknowledged_ = true; }
    Fetch fetch;
    /// Where the animations and sheets of the entities made online are kept (EnemyRevisionStore::assetsDir).
    fs::path assetsDir;

private:
    struct Pending {
        std::string definition;
    };
    void next();
    void startFile();
    void fail(const std::string& who, const std::string& why);
    void finish();

    State state_ = State::Idle;
    std::vector<Job> jobs_;
    EnemyRefs refs_;
    std::map<std::string, EnemyAssetFile> manifest_;
    std::function<void(const std::string&)> finished_;
    size_t job_ = 0;   // the job being downloaded
    size_t file_ = 0;  // its file (assets first, then the definition)
    Pending pending_;
    bool waitingAnswer_ = false;
    std::shared_ptr<std::atomic<size_t>> received_;
    size_t expected_ = 0;
    size_t lastReceived_ = 0;
    struct Checked {
        EnemyRevisionFile rev;
        std::string definition;
        std::future<CreatedEnemyCheck> check;  // an entity made online (worker thread)
        std::future<std::string> nativeCheck;  // a native's revision: its SHA-256 (worker thread); "" when good
    };
    std::vector<Checked> checking_;
    std::map<std::string, std::string> downloaded_;  // asset path -> bytes, of this download
    std::shared_future<void> chain_;                 // the last check started (they run one after the other)
    int filesDone_ = 0, filesTotal_ = 0;
    float stall_ = 0.0f;
    std::vector<std::string> errors_;
    bool acknowledged_ = false;
    std::shared_ptr<int> life_ = std::make_shared<int>(0);  // a fetch answered after a reset is dropped
};

}  // namespace cosmic
