#pragma once
// « Nouvelles entités natives » (docs/ENEMY_FORMAT.md, docs/online/ENEMY_REVISIONS.md § 6): what a game downloads of the
// entities when it connects to Cosmic Online (at start, when it comes back online, then every 30 minutes). The
// manifest (GET /enemies/revisions) lists every entity revision with its SHA-256 (natives edited by an
// administrator, entities made online), the records choice of the campaign levels each one republished (2.150) and
// the animations and sheets of the entities made online; what this computer does not have, or has in another
// version, is downloaded here.
//
//   - 2.150: nothing starts before the update modal (ui/screens/AssetUpdateScene, the same as the textures') is open,
//     at a « moment sûr » (assetovr::safeMoment: a menu, never a level, a raid, a coop game, a replay, a film, the TAS
//     or an editor): open();
//   - the files come through the network thread (OnlineService::getBinary), one after the other, the bytes
//     received counted for the progress bar (by entity too);
//   - each entity revision, once its files are there, is checked on a worker thread (SHA-256 of the server's,
//     then for an entity made online every rule of an import: EnemyPackage), never on the main thread;
//   - a revision checked is given to the content on the main thread, between two frames, and only while no
//     level is being played;
//   - a file refused by the checks (SHA-256, a rule) is reported and skipped: the others are installed;
//   - a download that fails (network, server) leaves the update « Failed » once the others are done: « Réessayer »
//     (the failed revisions asked again) or « Jouer avec l'ancienne version »; 30 s without any progress (a stall):
//     the same choice at once. Playing with the old version keeps what was installed (the game is fully playable
//     offline) and the next reading of the manifest tries again.

#include <atomic>
#include <deque>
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

    enum class State {
        Idle,
        Waiting,   // an update waits for its modal (open())
        Running,   // its files come, are checked, are installed
        Failed,    // done, but some revisions could not be downloaded: « Réessayer » or « Jouer avec l'ancienne version »
        Finished,  // everything installed or refused (shown until acknowledge()), or the player kept the old version
    };

    /// A revision's step, as the modal shows it.
    enum class Step { Waiting, Downloading, Checking, Installed, Refused, Failed };
    struct JobStatus {
        Step step = Step::Waiting;
        std::string error;  // French: why it was refused or failed
        int64_t bytes = 0;  // its files' sizes (the manifest's)
        int64_t done = 0;   // the bytes of its files fully received
    };

    /// An entity of the update (its revisions downloaded together), as the modal lists it.
    struct Entity {
        std::string id;
        std::string name;  // an entity made online: the manifest's name (as written); a native: "" (the content's)
        bool created = false;
        int current = 0;   // its current revision in the manifest
        int newest = 0;    // the newest revision downloaded
        /// The current revision is among those downloaded (false: only older revisions, kept for the challenges and
        /// the level versions that still play them: nothing changes for the next games).
        bool changesCurrent = false;
        std::vector<size_t> jobs;
        /// The definition this game played before the update (begin(), before anything is installed): the newest
        /// revision it held below the current one, else a native's own definition; nullptr: none (an entity made
        /// online, new to this game).
        std::shared_ptr<const EnemyDefinition> before;
        int beforeRevision = 0;  // its revision (0: the game's own definition, or none)
        /// The records choices of the revisions after `beforeRevision` (merged: a level reset by one is reset), and
        /// whether every one of them listed its levels (a server before 2.150 does not: unknown, never guessed).
        std::vector<EnemyLevelRecords> levels;
        bool levelsListed = false;
    };

    /// Seconds without any progress after which « Réessayer » and « Jouer avec l'ancienne version » are offered.
    static constexpr float kStallSeconds = 30.0f;

    /// Prepares the download of `jobs` (empty: nothing changes, `finished({})` at once). `refs`: what the definitions
    /// may name (the game's lists, the entities of the manifest); `manifest`: the assets the server lists.
    /// `finished(errors)` once everything is installed or refused, or the player chose the old version. `content`:
    /// the definitions played before the update are kept for the modal (nullptr: none).
    void begin(std::vector<Job> jobs, EnemyRefs refs, std::map<std::string, EnemyAssetFile> manifest, std::function<void(const std::string&)> finished,
               const ContentDatabase* content = nullptr);
    /// The modal is open (a « moment sûr »): a download waiting may start.
    void open() { opened_ = true; }
    /// Every frame, main thread. `mayInstall`: no level is played (the content may change). Returns true when
    /// something was given to the content (fingerprints, ratings to refresh).
    bool update(float dt, bool mayInstall, ContentDatabase& content, EnemyRevisionStore& store);

    State state() const { return state_; }
    /// The modal is due: an update waits or runs, failed, or its end waits to be read.
    bool wantsScreen() const {
        return state_ == State::Waiting || state_ == State::Running || state_ == State::Failed || (state_ == State::Finished && !acknowledged_);
    }
    bool busy() const { return state_ == State::Waiting || state_ == State::Running; }
    int filesDone() const { return filesDone_; }
    int filesTotal() const { return filesTotal_; }
    int entitiesTotal() const { return static_cast<int>(entities_.size()); }
    const std::vector<Job>& jobs() const { return jobs_; }
    const std::vector<JobStatus>& status() const { return status_; }
    const std::vector<Entity>& entities() const { return entities_; }
    /// The bytes of the update, and those received (the revisions settled count whole; the file under way as it comes).
    int64_t bytesTotal() const;
    int64_t bytesDone() const;
    /// The same for one entity (its revisions).
    int64_t entityBytes(const Entity& e) const;
    int64_t entityBytesDone(const Entity& e) const;
    /// An entity's step: its revisions together (one at work: Downloading; all installed: Installed…).
    Step entityStep(const Entity& e) const;
    /// Why an entity was refused or failed ("" otherwise).
    std::string entityError(const Entity& e) const;
    /// 0..1: the bytes (1 once finished).
    float fraction() const;
    /// The entity being downloaded now ("" between two).
    std::string currentName() const;
    float stalledFor() const { return stall_; }
    bool stalled() const { return state_ == State::Running && stall_ >= kStallSeconds; }
    /// What was refused or failed (« name : why »), in the order of the revisions.
    std::vector<std::string> errors() const;
    /// « Réessayer » / « Jouer avec l'ancienne version » may be chosen: after a failure or a stall.
    bool offlineAllowed() const { return stalled() || state_ == State::Failed; }
    /// « Réessayer »: a stalled file asked again, or the revisions that failed downloaded again.
    void retry();
    /// « Jouer avec l'ancienne version »: the downloads stop, what was installed stays; the next reading of the
    /// manifest tries again.
    void playOffline();
    /// « Continuer »: the end read, the modal may close.
    void acknowledge() {
        if (state_ == State::Finished) acknowledged_ = true;
    }
    Fetch fetch;
    /// Where the animations and sheets of the entities made online are kept (EnemyRevisionStore::assetsDir).
    fs::path assetsDir;

    /// The jobs grouped by entity, with what each one played before (`content`, nullptr: unknown). Tests.
    static std::vector<Entity> group(const std::vector<Job>& jobs, const ContentDatabase* content);

private:
    static constexpr size_t kNone = static_cast<size_t>(-1);
    struct Pending {
        std::string definition;
    };
    void next();
    void startFile();
    void fail(size_t job, Step step, const std::string& why);
    void settle();
    void finish();

    State state_ = State::Idle;
    std::vector<Job> jobs_;
    std::vector<JobStatus> status_;
    std::vector<Entity> entities_;
    EnemyRefs refs_;
    std::map<std::string, EnemyAssetFile> manifest_;
    std::function<void(const std::string&)> finished_;
    std::deque<size_t> queue_;  // the jobs still to download, in order
    size_t job_ = kNone;        // the job being downloaded
    size_t file_ = 0;           // its file (assets first, then the definition)
    Pending pending_;
    bool waitingAnswer_ = false;
    std::shared_ptr<std::atomic<size_t>> received_;
    size_t expected_ = 0;
    size_t lastReceived_ = 0;
    struct Checked {
        size_t job = 0;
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
    bool opened_ = false;
    bool acknowledged_ = false;
    std::shared_ptr<int> life_ = std::make_shared<int>(0);  // a fetch answered after a reset is dropped
};

}  // namespace cosmic
