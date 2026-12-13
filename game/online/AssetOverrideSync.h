#pragma once
// 2.149 (docs/ASSET_OVERRIDES.md): the textures replaced from the management site, followed by the game.
//
//   · At start, what this computer holds (<user folder>/asset_overrides, game/content/AssetOverrides.h) is checked on a
//     worker thread (SHA-256, PNG size, the original's SHA-256) and drawn — offline too, without an account.
//   · Detection: with an account, `assetsGeneration` of GET /social/unread (OnlineService, every 30 s) — a change and
//     the list is read again; without one, GET /api/v1/assets/overrides?scales=1,2,4 at start and back to the main menu, at most every
//     5 minutes, with If-None-Match (304: nothing to do). The list is read with the session when there is one: an
//     administrator gets their own trials. It is compared with what is held on a worker (the originals' SHA-256 kept
//     by size and date): only a real difference (new, changed, removed, trial added or ended) makes an update.
//   · The update waits for a « moment sûr » (assetovr::safeMoment, main.cpp), then the blocking modal
//     (ui/screens/AssetUpdateScene) runs it: the files downloaded one after the other by the network thread
//     (OnlineService::getFile, the bytes counted), checked and copied into the store on a worker, the index written
//     atomically, the textures given their new files in place (ResourceManager::setDisplayOverrides), then « Continuer ».
//   · A failure (network, server): « Réessayer » or « Jouer avec l'ancienne version » — nothing changes and the game
//     tries again 5 minutes later. A file refused by the checks keeps the old version of its path (the others apply) and
//     is not offered again in this session.
// Main thread only; one worker job at a time.

#include <atomic>
#include <functional>
#include <future>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "game/content/AssetOverrides.h"
#include "game/online/HttpTransport.h"

namespace cosmic {

class OnlineService;
class ResourceManager;

class AssetOverrideSync {
public:
    /// 2.151: `scales=1,2,4` — this game draws the ×2 / ×4 replacements (docs/ASSET_OVERRIDES.md « Haute résolution »);
    /// without it (2.149, 2.150) the server leaves them out, and those games keep the original of such a path.
    static constexpr const char* kListRoute = "/api/v1/assets/overrides?scales=1,2,4";
    static constexpr const char* kFileRoute = "/api/v1/assets/overrides/file?sha=";
    /// Without an account: the list read at most this often (start, back to the main menu).
    static constexpr double kPollSeconds = 300.0;
    /// After a failure or « Jouer avec l'ancienne version »: the list read again (then the modal) this much later.
    static constexpr double kRetrySeconds = 300.0;
    /// A change of `assetsGeneration`, an account opened or closed: the list read at once, but at most this often.
    static constexpr double kGenerationGapSeconds = 10.0;
    /// Back online after a failed reading: read again after this.
    static constexpr double kOnlineAgainSeconds = 30.0;
    /// « Continuer » waits for the textures shown to have their new pixels, at most this long.
    static constexpr double kReloadWaitSeconds = 4.0;

    /// What it uses of the game (main.cpp; fakes in the tests).
    struct Hooks {
        OnlineService* online = nullptr;       // nullptr: the server is never asked (what is kept is still drawn)
        ResourceManager* resources = nullptr;  // nullptr: nothing drawn (tests of the store)
        /// After the files drawn changed (their asset paths): what keeps pixels of its own reads them again.
        std::function<void(const std::vector<std::string>&)> reloaded;
        /// Seconds on a steady clock (SDL_GetTicks by default).
        std::function<double()> now;
    };

    AssetOverrideSync() = default;
    AssetOverrideSync(const AssetOverrideSync&) = delete;
    AssetOverrideSync& operator=(const AssetOverrideSync&) = delete;
    /// Waits for its worker (a few files at most).
    ~AssetOverrideSync();

    /// The store at `root`, the installed assets at `assetsDir`: what it holds is checked then drawn. `fetch`: the server
    /// is asked (the game; not the automated checks).
    void start(fs::path root, fs::path assetsDir, Hooks hooks, bool fetch);
    /// Every frame, main thread: the worker's results, the requests due, the steps of an update.
    void update();
    /// Back to the main menu: the list read again (at most every kPollSeconds).
    void noteMainMenu();
    /// The list read now (the next update), whatever the clock (tests).
    void refreshNow() { wantList_ = true; listAt_ = -1e9; }

    enum class Phase {
        Idle,         // nothing to do (or checking)
        Ready,        // an update waits for its modal
        Downloading,  // the modal is open: the files come
        Copying,      // checked and copied into the store (a worker)
        Reloading,    // the textures given their new files
        Done,         // « Continuer »
        Failed,       // « Réessayer » / « Jouer avec l'ancienne version »
    };
    Phase phase() const { return phase_; }
    /// The modal is due: an update is ready (a real difference) and no modal is running it yet.
    bool wantsScreen() const { return phase_ == Phase::Ready; }
    /// The modal opened: the update starts.
    void begin();
    /// « Réessayer » (after a failure): the downloads start again (the files already here are kept). After a file the
    /// server no longer serves (404 OVERRIDE_NOT_FOUND: refused or withdrawn since the list), the list is read again
    /// first: the modal closes and comes back with the new one, if anything still changes.
    void retry();
    /// « Jouer avec l'ancienne version »: nothing changes; the list is read again kRetrySeconds later.
    void keepOld();
    /// « Continuer »: the files no longer named by the index removed (a worker).
    void finish();

    /// One file of the update, as the modal lists it.
    struct Item {
        enum class Step { Waiting, Downloading, Downloaded, Applied, Refused, Failed };
        assetovr::Change change;
        Step step = Step::Waiting;
        uint64_t received = 0;  // bytes, while it downloads
        std::string error;      // French: why it was refused or failed
        fs::path before;        // the file drawn before: the replacement held, else the installed original
        fs::path after;         // the file drawn after: the new one once here (empty before), the original for a return
    };
    const std::vector<Item>& items() const { return items_; }
    /// The bytes of the files to download, and those received (the files done and the one under way).
    uint64_t bytesTotal() const;
    uint64_t bytesDone() const;
    /// The bytes of the item `i` here (its download under way: those received so far).
    uint64_t itemBytesDone(size_t i) const;
    int filesTotal() const;
    int filesDone() const;
    /// 0..1: the bytes, then the copy and the reloading (the last 10 %).
    float fraction() const;
    /// Why the update failed (French), "" otherwise.
    const std::string& error() const { return error_; }
    /// Every change of the update is a trial's (the modal says « Essai de textures »).
    bool trialsOnly() const;

    /// What is drawn now (the index after its checks), and the index itself.
    const std::vector<assetovr::Entry>& held() const { return index_.entries; }
    const assetovr::Index& index() const { return index_; }
    const assetovr::Store& store() const { return store_; }
    /// The start's checks are done and their files drawn.
    bool started() const { return started_; }
    /// The paths whose file changed at the last application (start or update).
    const std::vector<std::string>& lastChanged() const { return lastChanged_; }
    /// The entries refused at start (why), the paths skipped in the last list (another version of the original).
    const std::vector<std::pair<assetovr::Entry, std::string>>& startRefused() const { return startRefused_; }
    const std::vector<std::string>& skipped() const { return skipped_; }
    /// A worker job runs (tests: wait for it).
    bool busy() const;
    /// Requests of the list sent since the start (tests).
    int listRequests() const { return listRequests_; }

private:
    double now() const;
    bool canAsk() const;
    void askList();
    void listAnswered(const HttpResponse& http, const std::string& account);
    void startDiff(const assetovr::ServerList& list, const std::string& etag, const std::string& account);
    void dropPending();
    std::string currentAccount() const;
    void nextDownload();
    void startCommit();
    void apply(bool fromStart);
    void fail(const std::string& why);
    void pollJobs();

    assetovr::Store store_;
    fs::path assetsDir_;
    Hooks hooks_;
    bool fetch_ = false;
    bool started_ = false;
    std::shared_ptr<int> life_ = std::make_shared<int>(0);  // the callbacks of OnlineService dropped once gone
    std::shared_ptr<assetovr::OriginalsCache> originals_;   // used by one worker job at a time

    assetovr::Index index_;
    std::vector<std::pair<assetovr::Entry, std::string>> startRefused_;
    std::vector<std::string> lastChanged_;

    // Reading the list.
    bool wantList_ = false, listBusy_ = false, listFailed_ = false;
    bool listStale_ = false;    // a file of the update answered 404: the list changed since it was read
    double listAt_ = -1e9;      // when the last reading was asked
    double retryAt_ = -1.0;     // after keepOld / a failure: the list read again then (< 0: none)
    int64_t seenGeneration_ = -1;      // the generation of the last list answered
    int64_t observedGeneration_ = -1;  // the last `assetsGeneration` of OnlineService looked at
    std::string account_;              // the account the last list was asked with
    bool accountKnown_ = false;
    int listRequests_ = 0;
    std::vector<std::string> refusedShas_;  // refused by the checks in this session: never offered again

    // The update.
    Phase phase_ = Phase::Idle;
    std::vector<assetovr::Change> changes_;
    int64_t pendingGeneration_ = -1;
    std::string pendingEtag_, pendingEtagFor_;
    std::vector<Item> items_;
    int downloading_ = -1;  // the item being downloaded
    std::shared_ptr<std::atomic<size_t>> received_;
    std::string error_;
    std::vector<std::string> reloadPaths_;
    double reloadSince_ = 0.0;

    // The worker's jobs (one at a time).
    struct StartResult {
        assetovr::Index index;
        assetovr::Verified verified;
    };
    struct DiffResult {
        std::vector<assetovr::Change> changes;
        std::vector<std::string> skipped;
        std::optional<assetovr::Index> index;  // nothing to do: the index written with the list's generation and ETag
    };
    std::future<StartResult> startJob_;
    std::future<DiffResult> diffJob_;
    std::future<assetovr::CommitResult> commitJob_;
    std::future<size_t> gcJob_;
    int64_t diffGeneration_ = -1;
    std::string diffEtag_, diffAccount_;
    std::vector<std::string> skipped_;  // the paths of the last list another version of the original keeps out
};

}  // namespace cosmic
