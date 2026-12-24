#pragma once

#include <algorithm>
#include <atomic>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Paths.h"
#include "game/online/DeviceIdentity.h"
#include "game/online/Gifts.h"
#include "game/online/LatencyMeter.h"
#include "game/online/LevelFingerprint.h"
#include "game/online/LevelRatings.h"
#include "engine/core/MemoryHolders.h"
#include "game/online/OnlineCache.h"
#include "game/online/OnlineClient.h"
#include "game/online/OnlineRecord.h"
#include "game/online/OnlineSession.h"
#include "game/online/OnlineTypes.h"
#include "game/online/Replay.h"
#include "saves/Settings.h"

namespace cosmic {

/// Entry point of Cosmic Online for the rest of the game. Main thread only: every call
/// returns immediately and results arrive through callbacks run by update(). It owns the
/// network worker, the session (with automatic token refresh), the offline cache, the
/// queue of local performances and the in-game notifications. Nothing is sent to the
/// server unless the player uses an online feature or is logged in.
class OnlineService {
public:
    struct Notification {
        enum class Kind { Info, Success, Warning, Error, Record, Friend, Message, Workshop };
        Kind kind = Kind::Info;
        std::string title;
        std::string text;
        /// 0305: an invitation waiting for an answer (an administrator's test of a raid, a friend's team room, a clan's
        /// raid): shown during a run too, as a compact banner kept off the HUD (OnlineToasts), and answered from the
        /// pause (« Invitation reçue »).
        bool invitation = false;
    };
    /// 0305: an invitation still to answer, for the pause's « Invitation reçue » (docs/RAIDS.md §30, docs/COOP.md § 14).
    struct PendingInvitation {
        enum class Kind { RaidTest, CoopRoom, ClanRaid };
        Kind kind = Kind::RaidTest;
        std::string title;   // French: « Test de L'Horloger », « Salon de Nova », « Raid de clan »
        std::string from;    // who invites (a player's name, never translated; "" none)
        std::string detail;  // French: what (the server's sentence), or a level's title (`detailVerbatim`)
        bool detailVerbatim = false;
        std::string key;  // the test's id, the room and when it invited, the notification's id (dismissInvitation)
    };
    /// A verified record moved the player on a leaderboard (rank animation, globe glow).
    struct RankChange {
        std::string levelId;
        RunCategory category = RunCategory::AnyPercent;
        int previousRank = 0;  // 0 = was not ranked
        int rank = 0;
        int64_t timeMs = 0;
        bool personalBest = false;
    };

    OnlineService();
    ~OnlineService();
    OnlineService(const OnlineService&) = delete;
    OnlineService& operator=(const OnlineService&) = delete;

    /// `transport` null: the platform client (WinHTTP / libcurl). `userDir` holds the
    /// session file, the cache and the replays.
    void init(const OnlineSettings& settings, const std::string& serverOverride = {}, std::unique_ptr<IHttpTransport> transport = nullptr,
              fs::path userDir = {});
    void setSettings(const OnlineSettings& settings);
    /// Main thread, every frame: delivers network results, reconnection, periodic sync.
    void update(float dt);
    void shutdown();

    // ---------------------------------------------------------------- state
    OnlineState state() const;
    /// 2.72: the round trip to the server in milliseconds (« En ligne - 25ms »): the median of
    /// the last light requests timed on the network thread (LatencyMeter); -1 while none was
    /// measured or when the server is not reachable now.
    int latencyMs() const { return state() == OnlineState::Online ? latency_.ms() : -1; }
    const OnlineConfig& config() const { return config_; }
    const OnlineSettings& settings() const { return settings_; }
    bool usable() const;  // enabled, configured and compiled with HTTP
    bool loggedIn() const { return !tokens_.refreshToken.empty(); }
    const Json& profile() const { return profile_; }
    std::string playerId() const { return tokens_.playerId; }
    /// The account has the administrator role (2.40, from the server's profile): only shows the
    /// ADMINISTRATION entry; the server checks the role again on every admin request.
    bool isAdmin() const { return loggedIn() && profile_.is_object() && jstr(profile_, "role") == "admin"; }
    std::string username() const { return tokens_.username; }
    /// 2.47: this computer (its random id, its name) and the account it is bound to: one
    /// account per computer, an account usable on its own computer only (docs/online/DEVICES.md).
    const DeviceIdentity& device() const { return device_; }
    /// Renames this computer (here, and on the server when connected).
    void renameDevice(const std::string& name, ApiCallback cb = {});
    /// Called after a login or a registration (the session is open), and after a logout.
    std::function<void()> onSessionStarted;
    std::function<void()> onLoggedOut;
    const std::string& lastError() const { return lastError_; }
    size_t requestsInFlight() const { return client_ ? client_->pending() : 0; }
    const char* transportName() const { return client_ ? client_->transportName() : "aucun"; }

    // -------------------------------------------------------------- account
    void registerAccount(const Json& form, bool remember, ApiCallback cb);
    void login(const std::string& username, const std::string& password, bool remember, ApiCallback cb);
    void logout(bool allDevices, ApiCallback cb = {});
    bool hasSavedSession() const;
    void resumeSavedSession(ApiCallback cb = {});
    void refreshProfile(ApiCallback cb = {});
    void updateProfile(const Json& patch, ApiCallback cb);
    void deleteAccount(const std::string& password, ApiCallback cb);
    void exportData(ApiCallback cb);
    /// Asks the server whether `username` can be registered (same rules as the
    /// registration; never cached). data: {available, reason, message}.
    void checkUsername(const std::string& username, ApiCallback cb);

    // -------------------------------------------------------------- friends
    /// Friend requests received and not answered yet (last known), for the badges.
    int pendingFriendRequests() const { return pendingFriendRequests_; }
    /// Friends of the player (last known list).
    int friendCount() const { return static_cast<int>(friendIds_.size()); }
    const std::set<std::string>& friendIds() const { return friendIds_; }
    /// Reads the friend list now. It is also read every minute while connected: a new
    /// request, or a request of yours that was accepted, is notified once.
    void refreshFriends(ApiCallback cb = {});
    /// A screen that loaded GET /friends itself shares the answer (badges, notifications).
    void noteFriends(const Json& data);

    // --------------------------------------------------------------- social
    /// Unread messages of the player's conversations (last known), for the badges.
    int unreadMessages() const { return unreadMessages_; }
    /// The same, split between the private conversations and the groups.
    int unreadDirect() const { return unreadDirect_; }
    int unreadGroups() const { return unreadGroups_; }
    /// Unread messages of one conversation (last known; 0 when none).
    int unreadIn(const std::string& conversationId) const;
    /// Changes each time the counters above change (screens refresh their lists).
    int unreadRevision() const { return unreadRevision_; }
    /// A conversation read on screen: its counter drops to 0 at once, before the next read.
    void noteConversationRead(const std::string& conversationId);
    /// Reads GET /social/unread now. It is also read every 30 seconds while connected
    /// (the first time a second after the connection): each new message is notified
    /// once, except in the conversation open on screen.
    void refreshUnread(ApiCallback cb = {});
    /// The conversation shown by the SOCIAL screen ("" when none).
    void setOpenConversation(const std::string& id) { openConversation_ = id; }
    const std::string& openConversation() const { return openConversation_; }
    /// A screen that loaded GET /social/unread itself shares the answer.
    void noteUnread(const Json& data);
    /// 2.149 (docs/ASSET_OVERRIDES.md): the counter of the textures replaced on the server (`assetsGeneration` of the
    /// unread answer: raised by every publication, trial, end of a trial, return to an original), as last read; -1 while
    /// unknown (logged out, an older server). The game reads the list again when it differs from the one it last saw.
    int64_t assetsGeneration() const { return assetsGeneration_; }
    /// Éditeur du site (server/src/siteEditor.ts): the stamp of the campaign and the entities online (`contentStamp` of the
    /// unread answer: changes with every publication, return, entity or medal times); "" while unknown. A change: the
    /// manifests are read again at once (GameServices::updateCampaignRevisions).
    const std::string& contentStamp() const { return contentStamp_; }
    void noteContentStamp(const std::string& stamp) { contentStamp_ = stamp; }
    /// The publications this administrator asked from the management site, waiting for this game (0 for a player).
    int sitePublications() const { return sitePublications_; }
    /// 2.175: the levels this player sent from the community site, waiting for this game (GameServicesSiteQueue.cpp).
    int siteQueue() const { return siteQueue_; }
    /// One of them installed: counted down until the next reading of the server.
    void noteSiteQueueTaken() { siteQueue_ = std::max(0, siteQueue_ - 1); }
    /// 2.80 (docs/RAIDS.md « Tester avec des joueurs invités »): the invitations to an administrator's test of Asterion still to answer
    /// (read with the unread messages, every 30 s, or by the screen that answers them); each new one is
    /// told once by a toast. Entries as the server writes them (raidTests.ts pendingJson).
    const Json& testInvitations() const { return testInvites_; }
    void noteTestInvitations(const Json& list);
    /// 0305: the invitations still to answer now, newest kind first (the tests, the rooms, the clans' raids), from what
    /// was last read: the tests whose 3 minutes are not over by the server's clock, the rooms not started, the clans'
    /// raids (« invite », « call ») still unread.
    std::vector<PendingInvitation> pendingInvitations() const;
    /// 0305: the friends' rooms that invite this player (GET /coop/invitations: its `invitations`), as last read.
    const Json& coopInvitations() const { return coopInvites_; }
    /// A screen that read GET /coop/invitations shares the whole answer (the rooms, the tests): each new room is told once.
    void noteCoopInvitations(const Json& data);
    /// Reads GET /coop/invitations now (the rooms and the tests). Also read when the invitations' pulse changes.
    void refreshInvitations(ApiCallback cb = {});
    /// The unread notifications of a clan's raid that invite (« invite »: a raid in common; « call »: to register), as last read.
    const Json& clanRaidInvitations() const { return raidInviteNotes_; }
    /// A notification read on screen (its id): out of clanRaidInvitations() at once.
    void noteNotificationRead(const std::string& id);
    /// « Plus tard » on a room's invitation (PendingInvitation::key): no longer offered by the pause until it invites again.
    void dismissInvitation(const std::string& key) { dismissedInvites_.insert(key); }
    bool invitationDismissed(const std::string& key) const { return dismissedInvites_.count(key) > 0; }
    /// Seconds UTC by the server's clock (the skew of its last answer that gave its time).
    int64_t serverNow() const;
    /// 0305: the player's activity (GameServices::updatePresence): the invitations' pulse every 4 s while active, 15 s idle.
    void setPlayerIdle(bool idle) { playerIdle_ = idle; }
    /// Whether the server answers the invitations' pulse (false: an older server, the slower reads remain).
    bool pulseAvailable() const { return !pulseOff_; }

    // ---------------------------------------------------------- clans (2.66)
    /// The player's clan as last read (GET /clans/me: {clan, invitations, applications}), from the
    /// network or, offline, from the cache; null before the first answer and without an account.
    const Json& myClan() const { return myClan_; }
    /// The tag of the player's clan ("" without one, or while it is unknown).
    std::string myClanTag() const;
    /// The invitations to a clan the player received (last known), for the badge of CLANS.
    int clanInvitations() const;
    /// Reads GET /clans/me now (kept in the cache for offline display). Also read a moment after
    /// each login, then every five minutes while connected.
    void refreshMyClan(ApiCallback cb = {});
    /// A screen that read GET /clans/me, or changed the clan (created, joined, left…), shares it.
    void noteMyClan(const Json& data);

    // ------------------------------------------------------------------ gifts
    /// My gifts (« Cadeaux », GET /gifts/me) as last read: from the network or, offline, from the cache (the
    /// wrapped ones wait; what was opened is already in the rewards won). Read a moment after each login, then
    /// every five minutes while connected, and at once when a « gift » notification arrives.
    const std::vector<gifts::Gift>& myGifts() const { return gifts_; }
    /// The gifts still wrapped (the pill of CADEAUX, the main menu's alert).
    int giftsUnopened() const { return loggedIn() ? gifts::unopenedCount(gifts_) : 0; }
    /// At least one gift received: COSMIC ONLINE shows CADEAUX.
    bool hasGifts() const { return loggedIn() && !gifts_.empty(); }
    void refreshGifts(ApiCallback cb = {});
    /// A screen that read GET /gifts/me, or opened a gift (POST /gifts/{id}/open), shares it.
    void noteGifts(std::vector<gifts::Gift> list);
    void noteGiftOpened(const gifts::Gift& g) { gifts::applyOpened(gifts_, g); }

    // -------------------------------------------------------- notifications
    /// Unread notifications of the Cosmic Online centre (last known), for the badges.
    int unreadNotifications() const { return unreadNotifications_; }
    /// Reads the newest unread notifications now (also every minute while connected): the
    /// new ones are announced once by a toast.
    void refreshNotifications(ApiCallback cb = {});
    /// A screen that loaded GET /notifications (or marked some read) shares the counter.
    void noteNotificationsUnread(int unread) { unreadNotifications_ = std::max(0, unread); }
    /// 2.81: the events of the « heart_film » notifications read since the last call (Asterion fell: §43, « Le Balancier »
    /// watched with the clans of the fall; ui/screens/AsterionFilm reads the event and plays it at the server's time).
    std::vector<std::string> takeFilmNotices();

    // ------------------------------------------------------------ time played
    /// Time played in a level (official id, community level id, or "other"), counted on
    /// the player's online profile. Kept on disk until sent (only while logged in; the
    /// server caps it by the real time elapsed between two reports).
    void notePlaytime(const std::string& levelKey, double seconds);
    /// The achievements unlocked in this game (ids). Sent to the profile when the player is
    /// connected (and again after a change or another login): shown as declared by the game.
    void setAchievements(std::vector<std::string> ids);
    /// 2.50: while the progression of an old account migrated here waits to be restored, the
    /// list is ADDED to the account's (`merge: true`) instead of replacing it: the achievements
    /// the migration brought stay on the profile until the restoration brings them here too.
    void setAchievementsMerge(bool merge) { achievementsMerge_ = merge; }
    /// What the player wears (2.23): category → equipped item id (suit, trail, frame, title,
    /// victory). Sent to the profile once the achievements of the same player are there (the
    /// server checks the ids against them), again after each change or another login, a
    /// minute later after a failure; never while offline or logged out.
    void setCosmetics(std::map<std::string, std::string> equipped);
    /// Body of PUT /players/me/cosmetics for these ids (tests).
    static Json cosmeticsBody(const std::map<std::string, std::string>& equipped);
    /// Profile badges (2.41): the achievement ids shown on the profile, in their order (only
    /// those the game's own stars allow, shownBadges()). Sent like the items worn: once the
    /// achievements of the same player are there (the server counts the stars and checks the
    /// ids itself), again after each change or another login; never while offline or logged
    /// out (the choice stays in the Collection).
    void setBadges(std::vector<std::string> ids);
    /// 2.200: where Nova is in the Outremonde ({room, at, visited, done}), for the map of the site's wiki
    /// (PUT /players/me/outremonde). Sent at most every 10 s once it changes, a minute later after a
    /// failure; never while offline or logged out.
    void setOutremonde(Json live);
    /// Where the badges stand online: Local (logged out, offline, not sent yet), Published
    /// (the profile shows them), Refused (the server said no: badgesError(), not sent again
    /// until the choice or the achievements change).
    enum class BadgesState { Local, Published, Refused };
    BadgesState badgesState() const;
    const std::string& badgesError() const { return badgesError_; }
    /// Seconds waiting to be sent (tests, settings).
    double pendingPlaytime() const;
    void flushPlaytime(ApiCallback cb = {});

    // ------------------------------------------------------ campaign ratings
    /// Players' ratings of the official levels (2.19): the last averages received, kept on
    /// disk (online/level_ratings.json) and shown offline as received earlier. Read from the
    /// server only while logged in.
    const LevelRatingCache& levelRatings() const { return levelRatings_; }
    /// Reads GET /levels/ratings (logged in only; at most every 10 minutes unless `force`).
    void refreshLevelRatings(bool force = false, ApiCallback cb = {});
    /// A screen received a rating view (GET / PUT / DELETE /levels/{id}/rating): cached.
    void noteLevelRating(const Json& view);

    // ------------------------------------------------------ community levels
    /// Community level installed from ONLINE LEVELS under this local id: {id, version,
    /// level_hash, title, verified} (null when it is not one).
    const Json* communityInstall(const std::string& localLevelId) const;
    void noteCommunityInstall(const std::string& localLevelId, const Json& info);
    /// Every one (local id → info): copied for a search off the main thread (co-op lobby).
    const Json& communityInstalls() const { return communityInstalls_; }
    /// A completed run of an installed community level (replay attached): sent to its
    /// leaderboard; the result is notified (rank, or why the time was refused).
    /// An attempt of an EXTRÊME level's « course à la vérification »: declared, then its
    /// replay sent; the server computes the score (the game's value is only an estimate).
    struct RaceAttempt {
        std::string kind;       // "official" or "community"
        std::string levelId;    // official level id, or the community level's online id
        std::string levelHash;  // official: the ranked fingerprint
        int version = 0;        // community: the published version
        std::string title, attemptId;
        int64_t timeMs = 0;
        bool finished = false;
        std::vector<int> bosses;  // per mille of health removed, per boss of the layout
        std::vector<int> waves;   // per ambush of the layout
        float estimate = 0.0f;
    };
    void submitRaceAttempt(RaceAttempt a, std::vector<uint8_t> replay);
    /// 2.62: a team's attempt (Duo / Trio, docs/COOP.md § 6): `mode` "online", "lan" or "same_pc",
    /// `players` their account ids by seat; the replay is a team replay (format 5). The team is
    /// ranked once each player confirmed it (confirmCoopAttempt, from their own game).
    void submitCoopAttempt(RaceAttempt a, const std::string& mode, std::vector<std::string> players, std::vector<uint8_t> replay);
    /// 2.121: a team's TIME on a level that is not EXTRÊME (Duo / Trio time boards, docs/COOP.md § 13): only a
    /// level finished; `a.timeMs` the team's time. Checked by the server with the team replay; ranked once each
    /// player confirmed it. `done(status, rank)` (optional): « VERIFIED » / « REJECTED » / "" (not sent), the
    /// team's place once ranked (0: not yet).
    void submitCoopTime(RaceAttempt a, const std::string& mode, std::vector<std::string> players, std::vector<uint8_t> replay,
                        std::function<void(const std::string& status, int rank)> done = {});
    void confirmCoopAttempt(const std::string& attemptId);
    void submitCommunityRun(const std::string& localLevelId, int64_t timeMs, int deaths, const std::string& attemptId,
                            std::vector<uint8_t> replay);
    /// PUT / POST of raw bytes with the session (packages, replays).
    void sendBytes(const std::string& method, const std::string& path, std::string bytes, ApiCallback cb, int timeoutMs = 90000);

    // ----------------------------------------------------------------- data
    /// GET with the session when logged in. On network failure the last cached answer is
    /// delivered instead, flagged `fromCache` with its age.
    void get(const std::string& pathAndQuery, ApiCallback cb, bool useCache = true);
    /// `timeoutMs`: 0 = the default (15 s); long server operations (backups) give more. `cancel` (optional): setting it
    /// to true withdraws the request (a challenge run whose challenge changed meanwhile): one that has not left yet never
    /// leaves, one on its way is stopped as soon as possible; its callback then receives NetError::Cancelled.
    void send(const std::string& method, const std::string& path, const Json& body, ApiCallback cb, int timeoutMs = 0,
              std::shared_ptr<std::atomic<bool>> cancel = nullptr);
    /// The same with a body already written out as JSON text (2.55: the copy of the progression,
    /// written out off the main thread).
    void sendJsonText(const std::string& method, const std::string& path, std::string json, ApiCallback cb, int timeoutMs = 0);
    /// `received` (2.63.5): the bytes of the body received so far, updated by the transfer's
    /// thread (a progress bar), when given.
    void getBinary(const std::string& path, std::function<void(const HttpResponse&)> cb, size_t maxBytes = 2 * 1024 * 1024,
                   std::shared_ptr<std::atomic<size_t>> received = nullptr);
    /// The same for a large file (an installer): written straight to `to` by the network thread, never held in memory
    /// (HttpRequest::downloadTo). The answer's `file` names it once complete (a 2xx status); nothing is left at `to` otherwise.
    void getFile(const std::string& path, const std::filesystem::path& to, std::function<void(const HttpResponse&)> cb, size_t maxBytes,
                 std::shared_ptr<std::atomic<size_t>> received = nullptr);
    /// 2.149: GET of a JSON route with `If-None-Match: etag` (none when empty) and the session when logged in (renewed
    /// first when about to expire; without it when that fails): the raw answer — 304 when nothing changed, else its status,
    /// its JSON (`parsed`, read by the network thread) and its `etag` header. Never cached.
    void getConditional(const std::string& path, const std::string& etag, std::function<void(const HttpResponse&)> cb);
    /// POST of a JSON body whose answer is a file (the encrypted backups, ADMINISTRATION ›
    /// Sauvegardes): the session is renewed first when needed; errors come back as JSON. `downloadTo` (optional): the
    /// file is written there by the network thread (HttpRequest::downloadTo), never held in memory.
    void postForBinary(const std::string& path, const Json& body, std::function<void(const HttpResponse&)> cb, size_t maxBytes,
                       int timeoutMs = 600000, std::filesystem::path downloadTo = {});
    std::optional<OnlineCache::Entry> cached(const std::string& pathAndQuery);
    size_t clearCache();
    void checkConnection(ApiCallback cb = {});
    /// 2.62: a fresh access token for a connection the game opens itself (the WebSocket of a
    /// team's relay): `cb(token, serverUrl)` once renewed (an empty token when not logged in).
    void freshAccess(std::function<void(const std::string& token, const std::string& serverUrl)> cb);
    std::string cacheKey(const std::string& pathAndQuery) const;

    // -------------------------------------------------------------- records
    AttemptStore& attempts() { return attempts_; }
    LevelFingerprints& fingerprints() { return fingerprints_; }
    /// Called when a level is completed: keeps the run locally (with its replay) and sends
    /// it if the player is connected and automatic sync is on.
    OnlineAttempt* recordRun(const RunCandidate& run, const std::string& attemptId, const ReplayData* replay);
    /// Sends what is waiting and refreshes PENDING statuses. `claimUnowned` also sends
    /// runs finished while logged out (explicit "SUBMIT RECORD").
    void syncNow(bool claimUnowned = false);
    bool syncing() const { return syncing_; }
    int unsentCount() const;
    int pendingVerificationCount() const;
    /// Tells the service the player's rank seen on a board (notifies a record beaten by
    /// someone else, new players on the board).
    void observeBoard(const std::string& boardKey, int myRank, int total);

    // ------------------------------------------------------------ interface
    std::vector<Notification> takeNotifications();
    /// 0305: only the invitations waiting (Notification::invitation), the others kept for later (a run holds them).
    std::vector<Notification> takeInvitationNotifications();
    std::vector<RankChange> takeRankChanges();
    void notify(Notification::Kind kind, std::string title, std::string text);
    /// 0305: an invitation waiting for an answer (Notification::invitation): shown during a run too.
    void notifyInvitation(std::string title, std::string text);
    /// Something the achievements count happened online ("race_verified"), set by the game.
    std::function<void(const std::string&)> onAchievementEvent;

    /// Wraps a callback so that it is dropped if `owner` (a screen) no longer exists.
    template <typename F>
    static ApiCallback guard(const std::shared_ptr<int>& owner, F f) {
        std::weak_ptr<int> w = owner;
        return [w, f](const ApiResult& r) {
            if (w.lock()) f(r);
        };
    }

private:
    void call(const std::string& method, const std::string& path, std::string body, const std::string& contentType, bool auth,
              ApiCallback cb, bool retried = false, int timeoutMs = 0, std::shared_ptr<std::atomic<bool>> cancel = nullptr);
    void withRefresh(std::function<void(const ApiResult&)> then);
    /// getBinary / getFile: `to` empty keeps the body in memory.
    void fetchBinary(const std::string& path, std::filesystem::path to, std::function<void(const HttpResponse&)> cb, size_t maxBytes,
                     std::shared_ptr<std::atomic<size_t>> received);
    void sessionLost(const std::string& why);
    void applySession(const Json& data, bool remember);
    void noteResult(const ApiResult& r);
    ApiResult unusableResult() const;
    void syncStep();
    void finishSync();
    void applyRecordJson(OnlineAttempt& a, const Json& record, const Json& ranking);
    void saveAttempts();
    void loadKnownRanks();
    void loadFriendNotices();
    void resetFriends();

    std::unique_ptr<OnlineClient> client_;
    OnlineConfig config_;
    OnlineSettings settings_;
    SessionTokens tokens_;
    std::unique_ptr<SessionStore> store_;
    bool remember_ = true;
    Json profile_;
    OnlineCache cache_;
    memory::HolderScope cacheHolder_;  // 2.143.1: what the answers kept weigh (the reports)
    AttemptStore attempts_;
    LevelFingerprints fingerprints_;
    fs::path userDir_;
    bool initialized_ = false;
    bool unsupported_ = false;

    OnlineState netState_ = OnlineState::Idle;
    LatencyMeter latency_;  // 2.72: the samples of latencyMs()
    std::string lastError_;
    float retryTimer_ = 0.0f;
    float retryDelay_ = 15.0f;
    float pollTimer_ = 0.0f;
    bool checking_ = false;

    bool refreshing_ = false;
    std::vector<std::function<void(const ApiResult&)>> afterRefresh_;

    bool syncing_ = false;
    bool syncClaim_ = false;
    bool syncSentSomething_ = false;
    std::set<std::string> syncPolled_;

    float friendsTimer_ = 3.0f;
    bool friendsBusy_ = false;
    int pendingFriendRequests_ = 0;
    std::set<std::string> friendIds_;
    /// Per player: ids seen in the last friend list (to notify only what is new), and
    /// under "<id>/messages" the date of the newest message already notified.
    Json friendNotices_ = Json::object();
    void saveFriendNotices();

    Json communityInstalls_ = Json::object();
    void saveCommunityInstalls();

    LevelRatingCache levelRatings_;
    bool ratingsBusy_ = false;
    double ratingsReadAt_ = -1e9;  // steady seconds of the last successful read
    void saveLevelRatings();

    float socialTimer_ = 1.0f;
    bool socialBusy_ = false;
    int unreadMessages_ = 0;
    int unreadDirect_ = 0;
    int unreadGroups_ = 0;
    int unreadRevision_ = 0;
    std::map<std::string, int> unreadByConversation_;
    std::set<std::string> unreadGroupIds_;  // which of them are groups
    int64_t assetsGeneration_ = -1;          // 2.149
    std::string contentStamp_;               // site editor
    int sitePublications_ = 0;
    int siteQueue_ = 0;  // 2.175
    Json testInvites_ = Json::array();       // 2.80
    std::set<std::string> testInvitesTold_;  // 2.80: the invitations told (once each: the test and when it was sent)
    // 0305: the invitations' pulse (GET /invitations/pulse), the rooms that invite, the clans' raids that invite.
    float pulseTimer_ = 2.0f;
    bool pulseBusy_ = false, pulseOff_ = false, playerIdle_ = false, invitesBusy_ = false;
    std::string invitedAt_;  // the pulse's last `invited_at` ("" none yet)
    bool pulseKnown_ = false;
    void pulse();
    Json coopInvites_ = Json::array();
    std::set<std::string> coopInvitesTold_;  // the room and when it invited (once each)
    std::set<std::string> dismissedInvites_;  // dismissInvitation()
    Json raidInviteNotes_ = Json::array();
    int64_t skew_ = 0;  // the server's clock minus this computer's (seconds)
    void noteServerTime(const Json& data);
    std::string openConversation_;

    Json myClan_;  // 2.66: GET /clans/me
    bool clanBusy_ = false;
    float clanTimer_ = 2.0f;

    std::vector<gifts::Gift> gifts_;  // GET /gifts/me
    std::string giftsOwner_;          // the account they belong to
    bool giftsBusy_ = false, giftsRead_ = false;
    float giftsTimer_ = 3.0f;

    float notificationsTimer_ = 4.0f;
    bool notificationsBusy_ = false;
    int unreadNotifications_ = 0;
    void noteNotifications(const Json& data);
    std::vector<std::string> filmNotices_;   // 2.81: events of « heart_film » notifications not taken yet
    std::set<std::string> filmNoticesSeen_;  // each notification once per session

    /// {"player": id, "levels": {key: seconds}} (online/playtime.json).
    Json playtime_ = Json::object();
    float playtimeTimer_ = 20.0f;
    DeviceIdentity device_;  // 2.47 (online/device.json)
    std::vector<std::string> achievements_;
    bool achievementsMerge_ = false;
    std::string achievementsSentFor_;  // player whose profile has the current list
    bool achievementsBusy_ = false;
    float achievementsTimer_ = 5.0f;
    unsigned achievementsGen_ = 0;  // a change while a list is on its way: sent again
    std::map<std::string, std::string> cosmetics_;
    std::string cosmeticsSentFor_;  // player whose profile wears the current items
    bool cosmeticsBusy_ = false;
    float cosmeticsTimer_ = 3.0f;
    unsigned cosmeticsGen_ = 0;
    std::vector<std::string> badges_;
    Json outremonde_;
    unsigned outremondeGen_ = 0, outremondeSentGen_ = 0;
    std::string outremondeSentFor_;  // player whose account has outremondeSentGen_
    bool outremondeBusy_ = false;
    float outremondeTimer_ = 0.0f;
    bool badgesSet_ = false;      // the game said what to show (else nothing is sent)
    std::string badgesSentFor_;   // player whose profile has the current badges (or refused them)
    std::string badgesError_;     // the server's refusal ("" when accepted)
    bool badgesBusy_ = false;
    float badgesTimer_ = 3.0f;
    unsigned badgesGen_ = 0;
    bool playtimeBusy_ = false;
    void savePlaytime();

    std::deque<Notification> notifications_;
    std::vector<RankChange> rankChanges_;
    Json knownRanks_ = Json::object();
};

}  // namespace cosmic
