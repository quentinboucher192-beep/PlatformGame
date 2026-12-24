#include "game/online/OnlineService.h"
#include "CosmicVersion.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>

#include "engine/core/FileUtil.h"
#include "engine/core/Log.h"
#include "engine/core/Perf.h"
#include "game/online/Raids.h"

namespace cosmic {

namespace {
constexpr float kMaxRetryDelay = 300.0f;
constexpr float kStatusPollSeconds = 90.0f;
constexpr float kFriendsPollSeconds = 60.0f;
constexpr float kSocialPollSeconds = 30.0f;
constexpr float kNotificationsPollSeconds = 60.0f;
constexpr float kPlaytimeSendSeconds = 120.0f;
/// 0305: the invitations' pulse (GET /invitations/pulse: on the server, the session's read and nothing else).
constexpr float kPulseActiveSeconds = 4.0f;
constexpr float kPulseIdleSeconds = 15.0f;

ApiResult localError(const std::string& code, const std::string& message) {
    ApiResult r;
    r.code = code;
    r.message = message;
    return r;
}

std::string urlEncode(const std::string& s) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : s) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out.push_back(static_cast<char>(c));
        else {
            out.push_back('%');
            out.push_back(hex[c >> 4]);
            out.push_back(hex[c & 15]);
        }
    }
    return out;
}

/// The same pseudonym, whatever the case and the spaces around (as the server compares them).
bool sameUsername(const std::string& a, const std::string& b) {
    auto norm = [](const std::string& s) {
        size_t x = s.find_first_not_of(" \t"), y = s.find_last_not_of(" \t");
        std::string out = x == std::string::npos ? std::string() : s.substr(x, y - x + 1);
        for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return out;
    };
    return norm(a) == norm(b);
}
}  // namespace

OnlineService::OnlineService() = default;

OnlineService::~OnlineService() { shutdown(); }

void OnlineService::init(const OnlineSettings& settings, const std::string& serverOverride, std::unique_ptr<IHttpTransport> transport,
                         fs::path userDir) {
    settings_ = settings;
    userDir_ = userDir.empty() ? Paths::userDir() : userDir;
    config_ = OnlineConfig::load(serverOverride, settings.serverOverride);
    if (!transport) transport = makePlatformTransport();
    unsupported_ = std::string(transport->name()) == "aucun";
    client_ = std::make_unique<OnlineClient>(std::move(transport));
    store_ = std::make_unique<SessionStore>(userDir_ / "online" / "session.json");
    cache_ = OnlineCache(userDir_ / "online" / "cache");
    cacheHolder_ = memory::HolderScope("online_cache_mb", "online_cache_entries",
                                       [this] { return memory::Measure{cache_.memoryBytes(), static_cast<int64_t>(cache_.memoryEntries())}; });
    attempts_ = AttemptStore(userDir_ / "saves" / "online_attempts.json", userDir_ / "online" / "replays");
    attempts_.load();
    device_ = DeviceIdentity::loadOrCreate(userDir_ / "online" / "device.json");
    loadKnownRanks();
    loadFriendNotices();
    if (auto t = FileUtil::readText(userDir_ / "online" / "community_installs.json")) {
        Json j = Json::parse(*t, nullptr, false);
        if (j.is_object()) communityInstalls_ = j;
    }
    if (auto t = FileUtil::readText(userDir_ / "online" / "level_ratings.json")) {
        Json j = Json::parse(*t, nullptr, false);
        if (!levelRatings_.fromJson(j, config_.serverUrl)) levelRatings_.clear();
    }
    if (auto t = FileUtil::readText(userDir_ / "online" / "playtime.json")) {
        Json j = Json::parse(*t, nullptr, false);
        if (j.is_object() && j.contains("levels") && j["levels"].is_object()) playtime_ = j;
    }
    initialized_ = true;
    Log::info("Cosmic Online : serveur {} ({}), client HTTP {}", config_.serverUrl.empty() ? "non configuré" : config_.serverUrl,
              config_.source, client_->transportName());
    // Automatic reconnection only with a saved session and the player's consent.
    if (usable() && settings_.autoLogin && hasSavedSession()) resumeSavedSession();
}

void OnlineService::setSettings(const OnlineSettings& s) {
    bool serverChanged = s.serverOverride != settings_.serverOverride;
    settings_ = s;
    if (serverChanged) {
        config_ = OnlineConfig::load({}, s.serverOverride);
        tokens_.clear();
        profile_ = Json();
        // The averages of another server are never shown for this one.
        if (levelRatings_.server() != config_.serverUrl) levelRatings_.clear();
    }
    if (!s.enabled && client_) client_->cancelAll();
}

void OnlineService::shutdown() {
    if (!initialized_) return;
    if (client_) client_->cancelAll();
    client_.reset();  // joins the network thread (transfers are aborted)
    attempts_.save();
    initialized_ = false;
}

bool OnlineService::usable() const { return initialized_ && settings_.enabled && !config_.serverUrl.empty() && !unsupported_; }

OnlineState OnlineService::state() const {
    if (!settings_.enabled) return OnlineState::Disabled;
    if (unsupported_) return OnlineState::Unsupported;
    if (config_.serverUrl.empty()) return OnlineState::NotConfigured;
    return netState_;
}

ApiResult OnlineService::unusableResult() const {
    switch (state()) {
        case OnlineState::Disabled: return localError("ONLINE_DISABLED", "Cosmic Online est désactivé dans les paramètres.");
        case OnlineState::NotConfigured:
            return localError("NOT_CONFIGURED", "Aucun serveur Cosmic Online n'est configuré pour cette version du jeu.");
        case OnlineState::Unsupported: return localError("UNSUPPORTED", "Cette version du jeu a été compilée sans client HTTP.");
        default: return localError("UNAVAILABLE", "Service en ligne indisponible.");
    }
}

// ------------------------------------------------------------------- update

void OnlineService::setAchievements(std::vector<std::string> ids) {
    if (ids == achievements_) return;
    achievements_ = std::move(ids);
    achievementsSentFor_.clear();  // to send again
    achievementsTimer_ = 5.0f;
    ++achievementsGen_;
}

void OnlineService::setCosmetics(std::map<std::string, std::string> equipped) {
    if (equipped == cosmetics_) return;
    cosmetics_ = std::move(equipped);
    cosmeticsSentFor_.clear();  // to send again
    cosmeticsTimer_ = 3.0f;     // a few « Équiper » in a row: one request
    ++cosmeticsGen_;
}

void OnlineService::setOutremonde(Json live) {
    if (live == outremonde_) return;
    outremonde_ = std::move(live);
    ++outremondeGen_;
}

void OnlineService::setBadges(std::vector<std::string> ids) {
    if (badgesSet_ && ids == badges_) return;
    badges_ = std::move(ids);
    badgesSet_ = true;
    badgesSentFor_.clear();  // to send again
    badgesError_.clear();
    badgesTimer_ = 3.0f;     // a few choices in a row: one request
    ++badgesGen_;
}

OnlineService::BadgesState OnlineService::badgesState() const {
    if (!loggedIn() || tokens_.playerId.empty() || badgesSentFor_ != tokens_.playerId) return BadgesState::Local;
    return badgesError_.empty() ? BadgesState::Published : BadgesState::Refused;
}

Json OnlineService::cosmeticsBody(const std::map<std::string, std::string>& equipped) {
    Json body = Json::object();
    for (const char* c : {"suit", "trail", "frame", "title", "victory"}) {
        auto it = equipped.find(c);
        body[c] = it == equipped.end() ? std::string() : it->second;
    }
    return body;
}

void OnlineService::update(float dt) {
    if (!initialized_ || !client_) return;
    {
        // The answers of the server, handled on the main thread: each must stay short.
        PERF_SCOPE("En ligne : réponses du serveur");
        client_->poll();
    }
    if (!usable()) return;
    // Reconnection with exponential backoff, only when there is something to do.
    if (netState_ == OnlineState::Offline && !checking_ && (loggedIn() || unsentCount() > 0)) {
        retryTimer_ -= dt;
        if (retryTimer_ <= 0.0f) {
            retryTimer_ = retryDelay_;
            retryDelay_ = std::min(kMaxRetryDelay, retryDelay_ * 2.0f);
            checkConnection([this](const ApiResult& r) {
                if (!r.ok) return;
                if (loggedIn() && profile_.is_null()) refreshProfile();
                if (loggedIn() && settings_.autoSync) syncNow();
            });
        }
    }
    // Friend requests: read on connection, then every minute.
    if (netState_ == OnlineState::Online && loggedIn() && !friendsBusy_) {
        friendsTimer_ -= dt;
        if (friendsTimer_ <= 0.0f) {
            friendsTimer_ = kFriendsPollSeconds;
            refreshFriends();
        }
    }
    // 0305: the invitations' pulse, every 4 s while the player is active (15 s idle): when someone invited this player since
    // the last one, the invitations are read at once (shown during a run too: OnlineToasts).
    if (netState_ == OnlineState::Online && loggedIn() && !pulseBusy_ && !pulseOff_) {
        pulseTimer_ -= dt;
        if (pulseTimer_ <= 0.0f) {
            pulseTimer_ = playerIdle_ ? kPulseIdleSeconds : kPulseActiveSeconds;
            pulse();
        }
    }
    // Unread messages: read on connection, then every 30 seconds.
    if (netState_ == OnlineState::Online && loggedIn() && !socialBusy_) {
        socialTimer_ -= dt;
        if (socialTimer_ <= 0.0f) {
            socialTimer_ = kSocialPollSeconds;
            refreshUnread();
        }
    }
    // 2.66: the player's clan (its tag, the invitations received): on connection, then every five minutes.
    if (netState_ == OnlineState::Online && loggedIn() && !clanBusy_) {
        clanTimer_ -= dt;
        if (clanTimer_ <= 0.0f) {
            clanTimer_ = 300.0f;
            refreshMyClan();
        }
    }
    // Gifts: on connection (offline: once, from the cache), then every five minutes.
    if (loggedIn() && !giftsBusy_ && (netState_ == OnlineState::Online || !giftsRead_)) {
        giftsTimer_ -= dt;
        if (giftsTimer_ <= 0.0f) {
            giftsTimer_ = 300.0f;
            refreshGifts();
        }
    }
    // Notification centre: read on connection, then every minute.
    if (netState_ == OnlineState::Online && loggedIn() && !notificationsBusy_) {
        notificationsTimer_ -= dt;
        if (notificationsTimer_ <= 0.0f) {
            notificationsTimer_ = kNotificationsPollSeconds;
            refreshNotifications();
        }
    }
    // Time played: sent a little after each session, then every two minutes if needed.
    if (netState_ == OnlineState::Online && loggedIn() && !playtimeBusy_ && pendingPlaytime() >= 1.0) {
        playtimeTimer_ -= dt;
        if (playtimeTimer_ <= 0.0f) {
            playtimeTimer_ = kPlaytimeSendSeconds;
            flushPlaytime();
        }
    }
    // Achievements: the list goes to the profile a few seconds after a change or a login.
    if (netState_ == OnlineState::Online && loggedIn() && !achievementsBusy_ && achievementsSentFor_ != tokens_.playerId) {
        achievementsTimer_ -= dt;
        if (achievementsTimer_ <= 0.0f) {
            achievementsTimer_ = 60.0f;  // after a failure: a minute later
            achievementsBusy_ = true;
            std::string who = tokens_.playerId;
            unsigned gen = achievementsGen_;
            Json body = {{"unlocked", achievements_}};
            if (achievementsMerge_) body["merge"] = true;
            send("PUT", "/api/v1/players/me/achievements", body, [this, who, gen](const ApiResult& r) {
                achievementsBusy_ = false;
                if (!r.ok || gen != achievementsGen_) return;
                achievementsSentFor_ = who;
                // The server checks the items worn against these achievements: sent again.
                cosmeticsSentFor_.clear();
                cosmeticsTimer_ = std::min(cosmeticsTimer_, 1.0f);
                // The badges too (2.41: their slots come from these stars).
                badgesSentFor_.clear();
                badgesError_.clear();
                badgesTimer_ = std::min(badgesTimer_, 1.0f);
            });
        }
    }
    // 2.200: the Outremonde for the map of the site's wiki: at most one request every 10 s (the server allows 120 in 10 min).
    outremondeTimer_ -= dt;
    if (netState_ == OnlineState::Online && loggedIn() && !outremonde_.is_null() && !outremondeBusy_ && outremondeTimer_ <= 0.0f &&
        (outremondeGen_ != outremondeSentGen_ || outremondeSentFor_ != tokens_.playerId)) {
        outremondeTimer_ = 10.0f;
        outremondeBusy_ = true;
        std::string who = tokens_.playerId;
        unsigned gen = outremondeGen_;
        send("PUT", "/api/v1/players/me/outremonde", outremonde_, [this, who, gen](const ApiResult& r) {
            outremondeBusy_ = false;
            if (!r.ok) {
                outremondeTimer_ = 60.0f;  // after a failure: a minute later
                return;
            }
            outremondeSentGen_ = gen;
            outremondeSentFor_ = who;
        });
    }
    // What the player wears (2.23): after the achievements of this player, then on change.
    if (netState_ == OnlineState::Online && loggedIn() && !cosmetics_.empty() && !cosmeticsBusy_ &&
        achievementsSentFor_ == tokens_.playerId && cosmeticsSentFor_ != tokens_.playerId) {
        cosmeticsTimer_ -= dt;
        if (cosmeticsTimer_ <= 0.0f) {
            cosmeticsTimer_ = 60.0f;  // after a failure: a minute later
            cosmeticsBusy_ = true;
            std::string who = tokens_.playerId;
            unsigned gen = cosmeticsGen_;
            send("PUT", "/api/v1/players/me/cosmetics", cosmeticsBody(cosmetics_), [this, who, gen](const ApiResult& r) {
                cosmeticsBusy_ = false;
                if (r.ok && gen == cosmeticsGen_) cosmeticsSentFor_ = who;
            });
        }
    }
    // Profile badges (2.41): after the achievements of this player, then on change. A refusal
    // (an id or a star the server does not count) is not sent again until something changes.
    if (netState_ == OnlineState::Online && loggedIn() && badgesSet_ && !badgesBusy_ && achievementsSentFor_ == tokens_.playerId &&
        badgesSentFor_ != tokens_.playerId) {
        badgesTimer_ -= dt;
        if (badgesTimer_ <= 0.0f) {
            badgesTimer_ = 60.0f;  // after a failure: a minute later
            badgesBusy_ = true;
            std::string who = tokens_.playerId;
            unsigned gen = badgesGen_;
            send("PUT", "/api/v1/players/me/badges", {{"badges", badges_}}, [this, who, gen](const ApiResult& r) {
                badgesBusy_ = false;
                if (gen != badgesGen_) return;
                if (r.ok) {
                    badgesSentFor_ = who;
                    badgesError_.clear();
                } else if (r.status == 400 || r.status == 403 || r.status == 404) {
                    badgesSentFor_ = who;
                    badgesError_ = r.message.empty() ? std::string("Refusés par le serveur.") : r.message;
                }
            });
        }
    }
    // PENDING records are re-checked from time to time while connected.
    if (netState_ == OnlineState::Online && loggedIn() && settings_.autoSync && !syncing_) {
        pollTimer_ += dt;
        if (pollTimer_ >= kStatusPollSeconds) {
            pollTimer_ = 0.0f;
            if (pendingVerificationCount() > 0 || unsentCount() > 0) syncNow();
        }
    }
}

void OnlineService::noteResult(const ApiResult& r) {
    if (r.net == NetError::Cancelled) return;
    if (r.networkFailure() || r.status >= 500 || r.code == "MALFORMED_RESPONSE") {
        if (netState_ != OnlineState::Offline) {
            Log::warn("Cosmic Online hors ligne : {}", r.message);
            retryTimer_ = retryDelay_ = 15.0f;
        }
        netState_ = OnlineState::Offline;
        latency_.clear();  // 2.72: measured again once the server answers
        lastError_ = r.message;
        return;
    }
    if (netState_ == OnlineState::Offline && r.status > 0) notify(Notification::Kind::Success, "Connexion rétablie", "Cosmic Online est de nouveau accessible.");
    netState_ = OnlineState::Online;
    retryDelay_ = 15.0f;
    if (r.ok) lastError_.clear();
}

void OnlineService::freshAccess(std::function<void(const std::string& token, const std::string& serverUrl)> cb) {
    withRefresh([this, cb = std::move(cb)](const ApiResult& r) { cb(r.ok ? tokens_.accessToken : std::string(), config_.serverUrl); });
}

void OnlineService::checkConnection(ApiCallback cb) {
    if (!usable()) {
        if (cb) cb(unusableResult());
        return;
    }
    checking_ = true;
    if (netState_ == OnlineState::Idle) netState_ = OnlineState::Connecting;
    call("GET", "/api/v1/health", {}, {}, false, [this, cb](const ApiResult& r) {
        checking_ = false;
        if (cb) cb(r);
    });
}

// --------------------------------------------------------------------- core

void OnlineService::call(const std::string& method, const std::string& path, std::string body, const std::string& contentType, bool auth,
                         ApiCallback cb, bool retried, int timeoutMs, std::shared_ptr<std::atomic<bool>> cancel) {
    if (!usable()) {
        if (cb) cb(unusableResult());
        return;
    }
    if (auth && !loggedIn()) {
        if (cb) cb(localError("NOT_LOGGED_IN", "Connectez-vous à Cosmic Online."));
        return;
    }
    if (auth && tokens_.accessExpiring()) {
        withRefresh([this, method, path, body, contentType, cb, timeoutMs, cancel](const ApiResult& r) {
            if (!r.ok) {
                if (cb) cb(r);
                return;
            }
            call(method, path, body, contentType, true, cb, true, timeoutMs, cancel);
        });
        return;
    }
    HttpRequest rq;
    rq.method = method;
    rq.url = config_.serverUrl + path;
    rq.headers.push_back({"Accept", "application/json"});
    rq.headers.push_back({"X-Cosmic-Client", "CosmicPlatformer/" COSMIC_VERSION_STRING});
    if (!contentType.empty()) rq.headers.push_back({"Content-Type", contentType});
    if (auth) rq.headers.push_back({"Authorization", "Bearer " + tokens_.accessToken});
    rq.body = std::move(body);
    rq.timeoutMs = timeoutMs > 0 ? timeoutMs : (method == "GET" ? 10000 : 15000);
    // The caller's own flag (send()): set before the network thread takes the request, it never leaves; set during the
    // transfer, the transport stops it. Either way the answer is NetError::Cancelled.
    if (cancel) rq.cancel = cancel;
    std::string bodyCopy = rq.body;
    client_->send(std::move(rq), [this, method, path, bodyCopy, contentType, auth, cb, retried, timeoutMs, cancel](const HttpResponse& http) {
        ApiResult r = parseApiResponse(http);
        noteResult(r);
        // 2.72: a light request answered (any status the server sends, not a failure of its
        // own): its round trip, timed on the network thread, is a sample of « En ligne - 25ms ».
        if (netState_ == OnlineState::Online && LatencyMeter::probe(path) && !http.networkFailure() && http.status > 0 && http.status < 500 &&
            http.roundTripMs >= 0.0)
            latency_.add(http.roundTripMs);
        if (!r.ok && r.status == 401 && auth && (r.code == "TOKEN_EXPIRED" || r.code == "INVALID_TOKEN")) {
            if (!retried) {
                // The access token died early (server restart, clock skew): refresh once.
                tokens_.accessToken.clear();
                withRefresh([this, method, path, bodyCopy, contentType, cb, timeoutMs, cancel](const ApiResult& rr) {
                    if (!rr.ok) {
                        if (cb) cb(rr);
                        return;
                    }
                    call(method, path, bodyCopy, contentType, true, cb, true, timeoutMs, cancel);
                });
                return;
            }
            sessionLost("Votre session n'est plus valide.");
        }
        if (cb) cb(r);
    });
}

void OnlineService::withRefresh(std::function<void(const ApiResult&)> then) {
    afterRefresh_.push_back(std::move(then));
    if (refreshing_) return;
    if (tokens_.refreshToken.empty()) {
        auto waiters = std::move(afterRefresh_);
        afterRefresh_.clear();
        ApiResult r = localError("NOT_LOGGED_IN", "Connectez-vous à Cosmic Online.");
        for (auto& w : waiters) w(r);
        return;
    }
    refreshing_ = true;
    Json body = {{"refresh_token", tokens_.refreshToken}};
    call("POST", "/api/v1/auth/refresh", body.dump(), "application/json", false, [this](const ApiResult& r) {
        refreshing_ = false;
        ApiResult outcome = r;
        if (r.ok && r.data.contains("session") && tokens_.fromApi(r.data["session"])) {
            if (remember_) store_->save(tokens_, config_.serverUrl);
        } else if (r.ok) {
            outcome = localError("MALFORMED_RESPONSE", "Réponse de renouvellement de session incomplète.");
        } else if (r.status == 401 || r.status == 403) {
            sessionLost(r.code == "SESSION_REVOKED" ? "Session révoquée par sécurité : reconnectez-vous."
                                                    : "Votre session a expiré : reconnectez-vous.");
        }
        auto waiters = std::move(afterRefresh_);
        afterRefresh_.clear();
        for (auto& w : waiters) w(outcome);
    });
}

void OnlineService::sessionLost(const std::string& why) {
    if (!loggedIn()) return;
    resetFriends();
    tokens_.clear();
    profile_ = Json();
    store_->erase();
    notify(Notification::Kind::Warning, "Déconnecté de Cosmic Online", why);
}

void OnlineService::applySession(const Json& data, bool remember) {
    remember_ = remember;
    resetFriends();
    if (data.contains("session")) tokens_.fromApi(data["session"]);
    if (data.contains("player") && data["player"].is_object()) {
        profile_ = data["player"];
        tokens_.playerId = jstr(profile_, "id");
        tokens_.username = jstr(profile_, "username");
    }
    if (remember) store_->save(tokens_, config_.serverUrl);
    else store_->erase();
    // 2.47: this computer is now bound to this account (the server bound it, or checked it).
    if (!tokens_.playerId.empty() && (device_.boundPlayer != tokens_.playerId || device_.boundUsername != tokens_.username)) {
        device_.boundPlayer = tokens_.playerId;
        device_.boundUsername = tokens_.username;
        device_.save(userDir_ / "online" / "device.json");
    }
}

void OnlineService::renameDevice(const std::string& name, ApiCallback cb) {
    std::string clean = DeviceIdentity::cleanName(name);
    if (clean.empty()) {
        if (cb) cb(localError("VALIDATION_ERROR", "Nom de l'ordinateur : de 1 à 40 caractères."));
        return;
    }
    device_.name = clean;
    device_.save(userDir_ / "online" / "device.json");
    if (!loggedIn() || !usable()) {
        if (cb) cb(localError("OFFLINE", "Nom gardé sur cet ordinateur."));
        return;
    }
    send("PATCH", "/api/v1/players/me/device", {{"name", clean}}, cb);
}

// ------------------------------------------------------------------ account

void OnlineService::registerAccount(const Json& form, bool remember, ApiCallback cb) {
    Json body = form;
    body["device"] = device_.toApi();  // 2.47: the account is bound to this computer
    call("POST", "/api/v1/auth/register", body.dump(), "application/json", false, [this, remember, cb](const ApiResult& r) {
        if (r.ok) {
            applySession(r.data, remember);
            notify(Notification::Kind::Success, "Compte créé", "Bienvenue dans Cosmic Online, " + tokens_.username + " !");
            if (onSessionStarted) onSessionStarted();
        }
        if (cb) cb(r);
    });
}

void OnlineService::login(const std::string& username, const std::string& password, bool remember, ApiCallback cb) {
    Json body = {{"username", username}, {"password", password}, {"device", device_.toApi()}};
    call("POST", "/api/v1/auth/login", body.dump(), "application/json", false, [this, username, remember, cb](const ApiResult& r) {
        if (r.ok) {
            // 2.47: what was played in local mode goes to the account (summary: GameServices).
            if (onSessionStarted) onSessionStarted();
            applySession(r.data, remember);
            notify(Notification::Kind::Success, "Connecté", "Connecté en tant que " + tokens_.username + ".");
            if (settings_.autoSync && unsentCount() > 0) syncNow();
        } else if (r.code == "ACCOUNT_CLOSED" && !device_.boundUsername.empty() && sameUsername(username, device_.boundUsername)) {
            // 2.50: the account this computer was bound to was migrated to another one and closed
            // (said only after its right password): the server released the computer, so may
            // this game: another account can be created or connected here.
            device_.boundPlayer.clear();
            device_.boundUsername.clear();
            device_.save(userDir_ / "online" / "device.json");
        }
        if (cb) cb(r);
    });
}

void OnlineService::logout(bool allDevices, ApiCallback cb) {
    if (!loggedIn()) {
        if (cb) cb(localError("NOT_LOGGED_IN", "Non connecté."));
        return;
    }
    Json body = {{"all", allDevices}};
    auto finish = [this, cb](const ApiResult& r) {
        // Locally the session ends whatever the server answered.
        resetFriends();
        tokens_.clear();
        profile_ = Json();
        store_->erase();
        if (onLoggedOut) onLoggedOut();
        if (cb) cb(r);
    };
    if (!usable()) {
        finish(localError("OFFLINE", "Déconnexion locale."));
        return;
    }
    call("POST", "/api/v1/auth/logout", body.dump(), "application/json", true, finish);
}

bool OnlineService::hasSavedSession() const { return store_ && store_->load(config_.serverUrl).has_value(); }

void OnlineService::resumeSavedSession(ApiCallback cb) {
    auto saved = store_ ? store_->load(config_.serverUrl) : std::nullopt;
    if (!saved) {
        if (cb) cb(localError("NO_SESSION", "Aucune session enregistrée."));
        return;
    }
    tokens_ = *saved;
    remember_ = true;
    netState_ = OnlineState::Connecting;
    withRefresh([this, cb](const ApiResult& r) {
        if (!r.ok) {
            if (cb) cb(r);
            return;
        }
        refreshProfile([this, cb](const ApiResult& me) {
            if (me.ok && settings_.autoSync && (unsentCount() > 0 || pendingVerificationCount() > 0)) syncNow();
            if (cb) cb(me);
        });
    });
}

void OnlineService::refreshProfile(ApiCallback cb) {
    call("GET", "/api/v1/auth/me", {}, {}, true, [this, cb](const ApiResult& r) {
        if (r.ok && r.data.contains("player")) {
            profile_ = r.data["player"];
            tokens_.playerId = jstr(profile_, "id");
            tokens_.username = jstr(profile_, "username");
            if (remember_) store_->save(tokens_, config_.serverUrl);
        }
        if (cb) cb(r);
    });
}

void OnlineService::updateProfile(const Json& patch, ApiCallback cb) {
    call("PATCH", "/api/v1/players/me", patch.dump(), "application/json", true, [this, cb](const ApiResult& r) {
        if (r.ok && r.data.contains("player")) {
            profile_ = r.data["player"];
            tokens_.username = jstr(profile_, "username", tokens_.username);
        }
        if (cb) cb(r);
    });
}

void OnlineService::deleteAccount(const std::string& password, ApiCallback cb) {
    Json body = {{"password", password}, {"confirm", "DELETE"}};
    std::string owner = tokens_.playerId;
    call("DELETE", "/api/v1/players/me", body.dump(), "application/json", true, [this, owner, cb](const ApiResult& r) {
        if (r.ok) {
            resetFriends();
            tokens_.clear();
            profile_ = Json();
            store_->erase();
            attempts_.removeOwner(owner);
            saveAttempts();
            // 2.47: the account is gone, this computer is free again.
            device_.boundPlayer.clear();
            device_.boundUsername.clear();
            device_.save(userDir_ / "online" / "device.json");
            cache_.clear();
            levelRatings_.clear();
            saveLevelRatings();
            notify(Notification::Kind::Info, "Compte supprimé", "Votre compte et vos données en ligne ont été effacés.");
        }
        if (cb) cb(r);
    });
}

void OnlineService::exportData(ApiCallback cb) { call("GET", "/api/v1/players/me/export", {}, {}, true, cb); }

// --------------------------------------------------------------------- data

std::string OnlineService::cacheKey(const std::string& pathAndQuery) const {
    return config_.serverUrl + "|" + tokens_.playerId + "|" + pathAndQuery;
}

void OnlineService::get(const std::string& pathAndQuery, ApiCallback cb, bool useCache) {
    std::string key = cacheKey(pathAndQuery);
    call("GET", pathAndQuery, {}, {}, loggedIn(), [this, key, cb, useCache](const ApiResult& r) {
        if (r.ok) {
            if (useCache) cache_.put(key, r.data, r.meta);
            if (cb) cb(r);
            return;
        }
        bool unreachable = r.networkFailure() || r.status >= 500 || r.code == "MALFORMED_RESPONSE";
        if (useCache && unreachable && r.net != NetError::Cancelled) {
            if (auto e = cache_.get(key)) {
                ApiResult c;
                c.ok = true;
                c.status = 0;
                c.data = e->data;
                c.meta = e->meta;
                c.fromCache = true;
                c.cacheAgeSeconds = e->ageSeconds();
                c.message = r.message;
                if (cb) cb(c);
                return;
            }
        }
        if (cb) cb(r);
    });
}

void OnlineService::send(const std::string& method, const std::string& path, const Json& body, ApiCallback cb, int timeoutMs,
                         std::shared_ptr<std::atomic<bool>> cancel) {
    call(method, path, body.is_null() ? std::string() : body.dump(), body.is_null() ? std::string() : "application/json", true, cb, false,
         timeoutMs, std::move(cancel));
}

void OnlineService::sendJsonText(const std::string& method, const std::string& path, std::string json, ApiCallback cb, int timeoutMs) {
    call(method, path, std::move(json), "application/json", true, std::move(cb), false, timeoutMs);
}

void OnlineService::sendBytes(const std::string& method, const std::string& path, std::string bytes, ApiCallback cb, int timeoutMs) {
    call(method, path, std::move(bytes), "application/octet-stream", true, std::move(cb), false, timeoutMs);
}

// ------------------------------------------------------------ community levels

const Json* OnlineService::communityInstall(const std::string& localLevelId) const {
    auto it = communityInstalls_.find(localLevelId);
    return it != communityInstalls_.end() && it->is_object() ? &*it : nullptr;
}

void OnlineService::noteCommunityInstall(const std::string& localLevelId, const Json& info) {
    communityInstalls_[localLevelId] = info;
    saveCommunityInstalls();
}

void OnlineService::saveCommunityInstalls() {
    std::error_code ec;
    fs::create_directories(userDir_ / "online", ec);
    FileUtil::writeTextAtomicSoon(userDir_ / "online" / "community_installs.json", communityInstalls_.dump(1));
}

void OnlineService::submitCommunityRun(const std::string& localLevelId, int64_t timeMs, int deaths, const std::string& attemptId,
                                       std::vector<uint8_t> replay) {
    const Json* info = communityInstall(localLevelId);
    if (!info) return;
    std::string title = jstr(*info, "title", localLevelId);
    if (!jget<bool>(*info, "verified", false)) {
        notify(Notification::Kind::Warning, "Temps non classé",
               "Votre copie de « " + title + " » diffère de la version publiée : retéléchargez-la depuis NIVEAUX EN LIGNE.");
        return;
    }
    if (!loggedIn() || !usable()) {
        notify(Notification::Kind::Info, "Temps non envoyé", "Connectez-vous à Cosmic Online pour classer vos temps sur « " + title + " ».");
        return;
    }
    std::string id = jstr(*info, "id");
    Json body = {{"version", jget<int>(*info, "version", 1)}, {"attempt_id", attemptId}, {"time_ms", timeMs}, {"deaths", deaths}};
    send("POST", "/api/v1/community/levels/" + id + "/records", body,
         [this, title, replay = std::move(replay)](const ApiResult& r) mutable {
             if (!r.ok) {
                 notify(Notification::Kind::Warning, "Temps non envoyé", r.message);
                 return;
             }
             std::string upload = jstr(r.data, "upload");
             if (upload.rfind("/api/v1/community/records/", 0) != 0) return;
             sendBytes("PUT", upload, std::string(replay.begin(), replay.end()), [this, title](const ApiResult& u) {
                 if (!u.ok) {
                     notify(Notification::Kind::Warning, "Replay non envoyé", u.message);
                     return;
                 }
                 const Json& rec = u.data.value("record", Json::object());
                 if (jstr(rec, "status") == "REPLAY_OK") {
                     int rank = u.data.contains("me") && u.data["me"].is_object() ? jget<int>(u.data["me"], "rank", 0) : 0;
                     notify(Notification::Kind::Record, "Temps classé", "« " + title + " » : " + (rank > 0 ? "rang " + std::to_string(rank) : "temps enregistré") + ".");
                 } else {
                     std::string why;
                     for (const auto& x : rec.value("reasons", Json::array()))
                         if (x.is_string()) why += (why.empty() ? "" : ", ") + x.get<std::string>();
                     notify(Notification::Kind::Warning, "Temps refusé", "Replay non conforme" + (why.empty() ? std::string{} : " : " + why) + ".");
                 }
             });
         });
}

void OnlineService::submitRaceAttempt(RaceAttempt a, std::vector<uint8_t> replay) {
    char est[32];
    std::snprintf(est, sizeof est, "%.1f", a.estimate);
    std::string pct = est;
    for (char& c : pct)
        if (c == '.') c = ',';
    if (!loggedIn() || !usable()) {
        notify(Notification::Kind::Info, "Progression non classée",
               "« " + a.title + " » : " + pct + " %. Connectez-vous à Cosmic Online pour entrer dans la course à la vérification.");
        return;
    }
    Json body = {{"kind", a.kind},          {"level_id", a.levelId}, {"attempt_id", a.attemptId}, {"time_ms", a.timeMs},
                 {"finished", a.finished},  {"bosses", a.bosses},    {"waves", a.waves}};
    if (a.kind == "official") body["level_hash"] = a.levelHash;
    else body["version"] = a.version;
    std::string title = a.title;
    send("POST", "/api/v1/races/runs", body, [this, title, pct, replay = std::move(replay)](const ApiResult& r) mutable {
        if (!r.ok) {
            notify(Notification::Kind::Warning, "Progression non envoyée", r.message);
            return;
        }
        std::string upload = jstr(r.data, "upload");
        if (upload.rfind("/api/v1/races/runs/", 0) != 0) return;
        sendBytes("PUT", upload, std::string(replay.begin(), replay.end()), [this, title, pct](const ApiResult& u) {
            if (!u.ok) {
                notify(Notification::Kind::Warning, "Progression non envoyée", u.message);
                return;
            }
            const Json& run = u.data.value("run", Json::object());
            if (jstr(run, "status") != "VERIFIED") {
                std::string why;
                for (const auto& x : run.value("reasons", Json::array()))
                    if (x.is_string()) why += (why.empty() ? "" : ", ") + x.get<std::string>();
                notify(Notification::Kind::Warning, "Progression refusée", "Replay non conforme" + (why.empty() ? std::string{} : " : " + why) + ".");
                return;
            }
            if (jget<bool>(u.data, "verifier", false)) {
                if (onAchievementEvent) onAchievementEvent("race_verified");
                notify(Notification::Kind::Record, "Niveau vérifié !", "Vous êtes le premier à finir « " + title + " » : vous en êtes le vérificateur.");
                return;
            }
            char sc[32];
            std::snprintf(sc, sizeof sc, "%.1f", jget<double>(run, "score", 0.0));
            std::string s = sc;
            for (char& c : s)
                if (c == '.') c = ',';
            int rank = jget<int>(run, "rank", 0);
            notify(Notification::Kind::Record, "Course à la vérification",
                   "« " + title + " » : " + s + " %" + (rank > 0 ? " — " + std::to_string(rank) + (rank == 1 ? "er" : "e") + " de la course." : "."));
        });
    });
}

void OnlineService::getBinary(const std::string& path, std::function<void(const HttpResponse&)> cb, size_t maxBytes,
                              std::shared_ptr<std::atomic<size_t>> received) {
    fetchBinary(path, {}, std::move(cb), maxBytes, std::move(received));
}

void OnlineService::getFile(const std::string& path, const std::filesystem::path& to, std::function<void(const HttpResponse&)> cb,
                            size_t maxBytes, std::shared_ptr<std::atomic<size_t>> received) {
    fetchBinary(path, to, std::move(cb), maxBytes, std::move(received));
}

void OnlineService::fetchBinary(const std::string& path, std::filesystem::path to, std::function<void(const HttpResponse&)> cb, size_t maxBytes,
                                std::shared_ptr<std::atomic<size_t>> received) {
    if (!usable()) {
        HttpResponse r;
        r.error = NetError::Unsupported;
        cb(r);
        return;
    }
    auto go = [this, path, to, cb, maxBytes, received](bool withSession) {
        HttpRequest rq;
        rq.url = config_.serverUrl + path;
        rq.received = received;
        rq.downloadTo = to;
        if (withSession && loggedIn() && !tokens_.accessToken.empty()) rq.headers.push_back({"Authorization", "Bearer " + tokens_.accessToken});
        // 2.63.8: an installer (~100 MB) on a slow line takes minutes: 30 min in all for the big
        // files (a stalled transfer still stops after 60 s without data).
        rq.timeoutMs = maxBytes > (64u << 20) ? 30 * 60 * 1000 : maxBytes > (2u << 20) ? 90000 : 20000;
        rq.maxResponseBytes = maxBytes;
        client_->send(std::move(rq), [cb](const HttpResponse& r) { cb(r); });
    };
    // A file only the session may read (2.50: the progression to restore, a project's content):
    // an access token about to expire is renewed first. If that fails, the request still goes,
    // without the session (a public file is still served; a private one answers its error).
    if (loggedIn() && tokens_.accessExpiring())
        withRefresh([go](const ApiResult& r) { go(r.ok); });
    else
        go(true);
}

void OnlineService::getConditional(const std::string& path, const std::string& etag, std::function<void(const HttpResponse&)> cb) {
    if (!usable()) {
        HttpResponse r;
        r.error = NetError::Unsupported;
        cb(r);
        return;
    }
    // 2.149 (docs/ASSET_OVERRIDES.md): a small JSON list read in the background (the textures replaced). With the session
    // when there is one (an administrator also gets their trials), the access token renewed first if it is about to
    // expire (else read without it). Not counted in the online state: a quiet reading, which says nothing to the player.
    auto go = [this, path, etag, cb](bool withSession) {
        HttpRequest rq;
        rq.url = config_.serverUrl + path;
        rq.headers.push_back({"Accept", "application/json"});
        rq.headers.push_back({"X-Cosmic-Client", "CosmicPlatformer/" COSMIC_VERSION_STRING});
        if (!etag.empty()) rq.headers.push_back({"If-None-Match", etag});
        if (withSession && loggedIn() && !tokens_.accessToken.empty()) rq.headers.push_back({"Authorization", "Bearer " + tokens_.accessToken});
        rq.timeoutMs = 15000;
        rq.maxResponseBytes = 2u << 20;
        client_->send(std::move(rq), [cb](const HttpResponse& r) { cb(r); });
    };
    if (loggedIn() && tokens_.accessExpiring())
        withRefresh([go](const ApiResult& r) { go(r.ok); });
    else
        go(true);
}

void OnlineService::postForBinary(const std::string& path, const Json& body, std::function<void(const HttpResponse&)> cb, size_t maxBytes,
                                  int timeoutMs, std::filesystem::path downloadTo) {
    auto go = [this, path, body, cb, maxBytes, timeoutMs, downloadTo]() {
        HttpRequest rq;
        rq.method = "POST";
        rq.url = config_.serverUrl + path;
        rq.headers.push_back({"Content-Type", "application/json"});
        if (loggedIn()) rq.headers.push_back({"Authorization", "Bearer " + tokens_.accessToken});
        rq.body = body.dump();
        rq.timeoutMs = timeoutMs;
        rq.maxResponseBytes = maxBytes;
        rq.downloadTo = downloadTo;
        client_->send(std::move(rq), [cb](const HttpResponse& r) { cb(r); });
    };
    if (!usable()) {
        HttpResponse r;
        r.error = NetError::Unsupported;
        cb(r);
        return;
    }
    if (loggedIn() && tokens_.accessExpiring())
        withRefresh([go, cb](const ApiResult& r) {
            if (r.ok) return go();
            HttpResponse fail;
            fail.status = r.status;
            fail.body = Json{{"error", {{"code", r.code}, {"message", r.message}}}}.dump();
            cb(fail);
        });
    else
        go();
}

std::optional<OnlineCache::Entry> OnlineService::cached(const std::string& pathAndQuery) { return cache_.get(cacheKey(pathAndQuery)); }

size_t OnlineService::clearCache() {
    levelRatings_.clear();
    std::error_code ec;
    size_t extra = fs::remove(userDir_ / "online" / "level_ratings.json", ec) ? 1 : 0;
    return cache_.clear() + extra;
}

// ---------------------------------------------------------- campaign ratings

void OnlineService::saveLevelRatings() {
    std::error_code ec;
    fs::create_directories(userDir_ / "online", ec);
    if (levelRatings_.server().empty()) {
        fs::remove(userDir_ / "online" / "level_ratings.json", ec);
        return;
    }
    FileUtil::writeTextAtomicSoon(userDir_ / "online" / "level_ratings.json", levelRatings_.toJson().dump());
}

void OnlineService::refreshLevelRatings(bool force, ApiCallback cb) {
    if (!usable() || !loggedIn()) {
        if (cb) cb(!usable() ? unusableResult() : localError("NOT_LOGGED_IN", "Connectez-vous à Cosmic Online."));
        return;
    }
    double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    if (ratingsBusy_ || (!force && levelRatings_.fresh() && now - ratingsReadAt_ < 600.0)) {
        if (cb) cb(localError("NOT_NEEDED", ""));
        return;
    }
    ratingsBusy_ = true;
    call("GET", "/api/v1/levels/ratings", {}, {}, true, [this, cb, now](const ApiResult& r) {
        ratingsBusy_ = false;
        int64_t unix = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
        if (r.ok && levelRatings_.applyList(r.data, config_.serverUrl, tokens_.playerId, unix)) {
            ratingsReadAt_ = now;
            saveLevelRatings();
        }
        if (cb) cb(r);
    });
}

void OnlineService::noteLevelRating(const Json& view) {
    if (levelRatings_.applyOne(view, config_.serverUrl, tokens_.playerId)) saveLevelRatings();
}

// ------------------------------------------------------------------ records

void OnlineService::saveAttempts() {
    if (!attempts_.save()) Log::warn("Cosmic Online : impossible d'enregistrer la file des performances");
}

OnlineAttempt* OnlineService::recordRun(const RunCandidate& run, const std::string& attemptId, const ReplayData* replay) {
    RunCandidate c = run;
    c.hasReplay = replay != nullptr && !replay->frames.empty();
    OnlineAttempt* a = attempts_.add(c, attemptId, loggedIn() ? tokens_.playerId : std::string());
    if (!a) return nullptr;
    if (c.hasReplay) {
        std::vector<uint8_t> bytes = replay->encode();
        std::error_code ec;
        fs::create_directories(attempts_.replayPath(attemptId).parent_path(), ec);
        if (bytes.empty() || !FileUtil::writeBinary(attempts_.replayPath(attemptId), bytes)) a->hasReplay = false;
    }
    saveAttempts();
    if (usable() && loggedIn() && settings_.autoSync) syncNow();
    return attempts_.find(attemptId);
}

int OnlineService::unsentCount() const {
    if (!loggedIn()) return 0;
    return attempts_.unsentCount(tokens_.playerId);
}

int OnlineService::pendingVerificationCount() const {
    int n = 0;
    for (const auto& a : attempts_.all()) {
        if (a.ownerId != tokens_.playerId) continue;
        for (const auto& s : a.submissions)
            if (s.status == RecordStatus::Pending && !s.recordId.empty()) ++n;
    }
    return n;
}

void OnlineService::syncNow(bool claimUnowned) {
    if (!usable() || !loggedIn()) return;
    syncClaim_ = syncClaim_ || claimUnowned;
    if (syncing_) return;
    syncing_ = true;
    syncSentSomething_ = false;
    syncPolled_.clear();
    syncStep();
}

void OnlineService::applyRecordJson(OnlineAttempt& a, const Json& record, const Json& ranking) {
    RunCategory cat;
    if (!categoryFromId(jstr(record, "category"), cat)) return;
    OnlineSubmission* s = a.submission(cat);
    if (!s) return;
    RecordStatus before = s->status;
    s->recordId = jstr(record, "id", s->recordId);
    s->status = recordStatusFromServer(jstr(record, "verification_status"));
    std::string note = jstr(record, "rejection_reason");
    if (note.empty()) note = jstr(record, "verification_notes");
    s->note = note;
    if (ranking.is_object()) {
        int prev = jget<int>(ranking, "previous_rank", 0);
        int rank = jget<int>(ranking, "rank", 0);
        if (s->status == RecordStatus::Verified) {
            s->previousRank = prev;
            s->rank = rank;
        }
        if (s->status == RecordStatus::Verified && jget<bool>(ranking, "personal_best_improved", false))
            rankChanges_.push_back({a.levelId, cat, prev, rank, a.timeMs, true});
    }
    if (before != s->status) {
        std::string what = std::string(categoryLabel(cat)) + " · " + a.levelId + " · " + formatRunTime(a.timeMs);
        if (s->status == RecordStatus::Verified)
            notify(Notification::Kind::Record, "Record vérifié", what + (s->rank > 0 ? " · n°" + std::to_string(s->rank) + " mondial" : ""));
        else if (s->status == RecordStatus::Rejected)
            notify(Notification::Kind::Error, "Record refusé", what + (s->note.empty() ? "" : " · " + s->note));
    }
}

void OnlineService::syncStep() {
    if (!usable() || !loggedIn()) {
        finishSync();
        return;
    }
    const std::string me = tokens_.playerId;
    // 1. Submissions not sent yet.
    for (auto& a : attempts_.all()) {
        bool owned = a.ownerId == me || (syncClaim_ && a.ownerId.empty());
        if (!owned) continue;
        for (auto& s : a.submissions) {
            if (s.status != RecordStatus::Local || s.blocked) continue;
            a.ownerId = me;  // claimed by the explicit SUBMIT RECORD
            std::string attemptId = a.attemptId;
            RunCategory cat = s.category;
            call("POST", "/api/v1/records/submit", a.submitBody(cat).dump(), "application/json", true, [this, attemptId, cat](const ApiResult& r) {
                OnlineAttempt* at = attempts_.find(attemptId);
                if (!at) return syncStep();
                OnlineSubmission* sub = at->submission(cat);
                if (r.ok && r.data.contains("record")) {
                    syncSentSomething_ = true;
                    applyRecordJson(*at, r.data["record"], jfield(r.data, "ranking", Json()));
                    saveAttempts();
                    return syncStep();
                }
                if (r.networkFailure() || r.status >= 500 || r.status == 429 || r.status == 401 || r.code == "NOT_LOGGED_IN" ||
                    r.code == "MALFORMED_RESPONSE") {
                    // Kept LOCAL: sent again when the connection / session comes back.
                    return finishSync();
                }
                if (r.code == "LEVEL_VERSION_PENDING") {
                    // The game is newer than the server's level list: kept LOCAL, sent later.
                    if (sub) sub->note = "Révision du niveau pas encore enregistrée sur le serveur : envoi automatique plus tard.";
                    saveAttempts();
                    return finishSync();
                }
                if (sub) {
                    // Refused for good by the server (version, category rules...).
                    sub->blocked = true;
                    sub->note = r.message;
                    if (r.code == "LEVEL_VERSION_MISMATCH" || r.code == "LEVEL_VERSION_RETIRED")
                        sub->note = "Version du niveau différente de celle du serveur : performance conservée en local.";
                    notify(Notification::Kind::Warning, "Performance non envoyée", sub->note);
                }
                saveAttempts();
                syncStep();
            });
            return;
        }
    }
    // 2. Replays of submitted attempts.
    for (auto& a : attempts_.all()) {
        if (a.ownerId != me || !a.hasReplay || a.replayUploaded) continue;
        const OnlineSubmission* target = nullptr;
        for (const auto& s : a.submissions)
            if (!s.recordId.empty() && s.status != RecordStatus::Rejected) target = &s;
        if (!target) continue;
        auto bytes = FileUtil::readBinary(attempts_.replayPath(a.attemptId));
        if (!bytes) {
            a.replayUploaded = true;  // file lost: nothing to upload
            continue;
        }
        std::string attemptId = a.attemptId;
        call("PUT", "/api/v1/records/" + target->recordId + "/replay", std::string(bytes->begin(), bytes->end()), "application/octet-stream", true,
             [this, attemptId](const ApiResult& r) {
                 OnlineAttempt* at = attempts_.find(attemptId);
                 if (!at) return syncStep();
                 if (r.ok) {
                     at->replayUploaded = true;
                     syncSentSomething_ = true;
                     if (r.data.contains("records") && r.data["records"].is_array())
                         for (const auto& item : r.data["records"]) applyRecordJson(*at, item.value("record", Json()), item.value("ranking", Json()));
                     saveAttempts();
                     return syncStep();
                 }
                 if (r.networkFailure() || r.status >= 500 || r.status == 429 || r.status == 401 || r.code == "MALFORMED_RESPONSE")
                     return finishSync();
                 // REPLAY_EXISTS, REPLAY_MALFORMED, RECORD_REJECTED...: do not retry forever.
                 at->replayUploaded = true;
                 if (r.code != "REPLAY_EXISTS") notify(Notification::Kind::Warning, "Replay refusé", r.message);
                 saveAttempts();
                 syncStep();
             },
             false, 30000);
        return;
    }
    // 3. Statuses of records waiting for verification.
    for (auto& a : attempts_.all()) {
        if (a.ownerId != me) continue;
        for (auto& s : a.submissions) {
            if (s.status != RecordStatus::Pending || s.recordId.empty() || syncPolled_.count(s.recordId)) continue;
            syncPolled_.insert(s.recordId);
            std::string attemptId = a.attemptId;
            call("GET", "/api/v1/records/" + s.recordId, {}, {}, true, [this, attemptId](const ApiResult& r) {
                OnlineAttempt* at = attempts_.find(attemptId);
                if (r.ok && at && r.data.contains("record")) {
                    Json ranking = Json::object();
                    if (r.data.contains("rank") && r.data["rank"].is_number()) ranking["rank"] = r.data["rank"];
                    applyRecordJson(*at, r.data["record"], ranking);
                    saveAttempts();
                } else if (r.networkFailure() || r.status >= 500) {
                    return finishSync();
                }
                syncStep();
            });
            return;
        }
    }
    finishSync();
}

void OnlineService::finishSync() {
    if (!syncing_) return;
    syncing_ = false;
    syncClaim_ = false;
    saveAttempts();
    if (syncSentSomething_) notify(Notification::Kind::Info, "Synchronisation terminée", "Vos performances ont été envoyées à Cosmic Online.");
}

// ------------------------------------------------------------------ friends

void OnlineService::checkUsername(const std::string& username, ApiCallback cb) {
    call("GET", "/api/v1/auth/username-available?username=" + urlEncode(username), {}, {}, false, std::move(cb));
}

void OnlineService::resetFriends() {
    pendingFriendRequests_ = 0;
    friendsTimer_ = 3.0f;
    unreadMessages_ = 0;
    unreadDirect_ = 0;
    unreadGroups_ = 0;
    unreadByConversation_.clear();
    unreadGroupIds_.clear();
    ++unreadRevision_;
    socialTimer_ = 1.0f;
    openConversation_.clear();
    unreadNotifications_ = 0;
    notificationsTimer_ = 4.0f;
    myClan_ = Json();
    clanTimer_ = 2.0f;
    gifts_.clear();
    giftsOwner_.clear();
    giftsRead_ = false;
    giftsTimer_ = 3.0f;
    // 0305: another account (or none): its own invitations, from its first pulse.
    pulseTimer_ = 2.0f;
    pulseKnown_ = false;
    pulseOff_ = false;
    invitedAt_.clear();
    testInvites_ = Json::array();
    coopInvites_ = Json::array();
    raidInviteNotes_ = Json::array();
    dismissedInvites_.clear();
}

// ------------------------------------------------------------------- gifts

void OnlineService::noteGifts(std::vector<gifts::Gift> list) {
    if (!loggedIn()) return;
    gifts_ = std::move(list);
    giftsOwner_ = tokens_.playerId;
    giftsRead_ = true;
}

void OnlineService::refreshGifts(ApiCallback cb) {
    if (!loggedIn()) {
        if (cb) cb(unusableResult());
        return;
    }
    giftsBusy_ = true;
    const std::string who = tokens_.playerId;
    get("/api/v1/gifts/me", [this, who, cb](const ApiResult& r) {
        giftsBusy_ = false;
        // An answer for an account that is no longer the one connected changes nothing.
        if (r.ok && tokens_.playerId == who) noteGifts(gifts::parseList(r.data));
        if (cb) cb(r);
    });
}

// ------------------------------------------------------------------- clans (2.66)

std::string OnlineService::myClanTag() const {
    if (!loggedIn() || !myClan_.is_object()) return {};
    const Json& c = jfield(myClan_, "clan", Json());
    return c.is_object() ? jstr(c, "tag") : std::string();
}

int OnlineService::clanInvitations() const {
    if (!loggedIn() || !myClan_.is_object()) return 0;
    const Json& inv = jfield(myClan_, "invitations", Json::array());
    return inv.is_array() ? static_cast<int>(inv.size()) : 0;
}

void OnlineService::noteMyClan(const Json& data) {
    if (loggedIn() && data.is_object() && data.contains("clan")) myClan_ = data;
}

void OnlineService::refreshMyClan(ApiCallback cb) {
    if (!loggedIn()) {
        if (cb) cb(unusableResult());
        return;
    }
    clanBusy_ = true;
    const std::string who = tokens_.playerId;
    get("/api/v1/clans/me", [this, who, cb](const ApiResult& r) {
        clanBusy_ = false;
        // An answer for an account that is no longer the one connected changes nothing.
        if (r.ok && tokens_.playerId == who) noteMyClan(r.data);
        if (cb) cb(r);
    });
}

// ------------------------------------------------------------ notification centre

void OnlineService::refreshNotifications(ApiCallback cb) {
    if (!loggedIn() || !usable()) {
        if (cb) cb(localError("NOT_LOGGED_IN", "Non connecté."));
        return;
    }
    notificationsBusy_ = true;
    std::string owner = tokens_.playerId;
    call("GET", "/api/v1/notifications?filter=unread&limit=5", {}, {}, true, [this, owner, cb](const ApiResult& r) {
        notificationsBusy_ = false;
        if (r.ok && owner == tokens_.playerId) noteNotifications(r.data);
        if (cb) cb(r);
    });
}

void OnlineService::noteNotifications(const Json& data) {
    const std::string me = tokens_.playerId;
    if (me.empty() || !data.is_object()) return;
    unreadNotifications_ = std::max(0, jget<int>(data, "unread", 0));
    // Each notification is announced once (newest date seen, kept with the friend notices).
    const std::string key = me + "/notifications";
    const bool first = !friendNotices_.contains(key) || !friendNotices_[key].is_string();
    // "0" sorts before every date: nothing seen yet, but the first reading is done.
    std::string seen = first ? std::string("0") : friendNotices_[key].get<std::string>();
    std::string newest = seen;
    std::vector<std::string> fresh;
    // 2.81, §43: « Le Balancier » with the clans of the fall (unread, each once per session, even at a first reading:
    // the film may still be playing).
    if (auto it = data.find("notifications"); it != data.end() && it->is_array())
        for (const auto& n : *it) {
            const Json d = n.is_object() ? n.value("data", Json::object()) : Json::object();
            if (jstr(n, "kind") != "raid" || !d.is_object() || jstr(d, "event") != "heart_film" || jstr(d, "event_id").empty()) continue;
            if (filmNoticesSeen_.insert(jstr(n, "id")).second) filmNotices_.push_back(jstr(d, "event_id"));
        }
    // 0305: a clan's raid that invites (« invite »: a raid in common; « call »: to register), unread: answered from the pause
    // too (« Invitation reçue »), told even during a run.
    std::vector<std::string> invites;
    Json clanInvites = Json::array();
    bool coopInvite = false;
    if (auto it = data.find("notifications"); it != data.end() && it->is_array())
        for (const auto& n : *it) {
            const Json d = n.is_object() ? n.value("data", Json::object()) : Json::object();
            const std::string kind = jstr(n, "kind"), event = d.is_object() ? jstr(d, "event") : std::string();
            const bool clanInvite = kind == "raid" && (event == "invite" || event == "call") && !jget<bool>(n, "read", false);
            if (clanInvite) clanInvites.push_back(n);
            std::string at = jstr(n, "created_at");
            if (at.empty() || at <= seen) continue;
            if (kind == "gift") giftsTimer_ = std::min(giftsTimer_, 0.5f);  // a gift arrived: the list follows
            newest = std::max(newest, at);
            // The invitations to a test or a room are told by their own reads (their window answers them): never twice.
            if (kind == "raid" && event == "test_invite") continue;
            if (kind == "coop_invite") {
                coopInvite = true;
                continue;
            }
            if (clanInvite) invites.push_back(jstr(n, "text"));
            else fresh.push_back(jstr(n, "text"));
        }
    raidInviteNotes_ = std::move(clanInvites);
    // A room invites (a server without the pulse, or between two pulses): its window's list, told from there.
    if (coopInvite && !invitesBusy_) refreshInvitations();
    if (newest == seen && !first) return;
    friendNotices_[key] = newest;
    saveFriendNotices();
    if (first) return;  // first reading on this computer: what is there is not "new"
    for (const std::string& t : invites) notifyInvitation("Raid de clan", t);
    if (fresh.size() == 1) notify(Notification::Kind::Workshop, "Cosmic Online", fresh.front());
    else if (!fresh.empty())
        notify(Notification::Kind::Workshop, std::to_string(unreadNotifications_) + " notifications non lues", fresh.front() + " (et d'autres : NOTIFICATIONS).");
}

std::vector<std::string> OnlineService::takeFilmNotices() {
    std::vector<std::string> out;
    out.swap(filmNotices_);
    return out;
}

// ------------------------------------------------------------------ time played

void OnlineService::notePlaytime(const std::string& levelKey, double seconds) {
    if (!loggedIn() || !(seconds > 0.0) || levelKey.empty()) return;
    if (jstr(playtime_, "player") != tokens_.playerId) playtime_ = {{"player", tokens_.playerId}, {"levels", Json::object()}};
    Json& levels = playtime_["levels"];
    levels[levelKey] = jget<double>(levels, levelKey.c_str(), 0.0) + std::min(seconds, 6.0 * 3600.0);
    savePlaytime();
    playtimeTimer_ = std::min(playtimeTimer_, 5.0f);
}

double OnlineService::pendingPlaytime() const {
    if (!playtime_.contains("levels") || !playtime_["levels"].is_object() || jstr(playtime_, "player") != tokens_.playerId) return 0.0;
    double total = 0.0;
    for (const auto& v : playtime_["levels"]) total += v.is_number() ? v.get<double>() : 0.0;
    return total;
}

void OnlineService::savePlaytime() {
    std::error_code ec;
    fs::create_directories(userDir_ / "online", ec);
    FileUtil::writeTextAtomicSoon(userDir_ / "online" / "playtime.json", playtime_.dump());
}

void OnlineService::flushPlaytime(ApiCallback cb) {
    if (!loggedIn() || !usable() || pendingPlaytime() < 1.0) {
        if (cb) cb(localError("NOTHING_TO_SEND", "Rien à envoyer."));
        return;
    }
    // Whole seconds only; the fractions stay for the next report.
    Json sessions = Json::array();
    Json sent = Json::object();
    for (auto it = playtime_["levels"].begin(); it != playtime_["levels"].end() && sessions.size() < 50; ++it) {
        long long secs = it.value().is_number() ? static_cast<long long>(it.value().get<double>()) : 0;
        if (secs < 1) continue;
        secs = std::min<long long>(secs, 6 * 3600);
        sessions.push_back({{"level_id", it.key()}, {"seconds", secs}});
        sent[it.key()] = secs;
    }
    if (sessions.empty()) {
        if (cb) cb(localError("NOTHING_TO_SEND", "Rien à envoyer."));
        return;
    }
    playtimeBusy_ = true;
    std::string owner = tokens_.playerId;
    call("POST", "/api/v1/players/me/playtime", Json{{"sessions", sessions}}.dump(), "application/json", true,
         [this, owner, sent, cb](const ApiResult& r) {
             playtimeBusy_ = false;
             // Sent (the server may have kept less: it never counts more than the real time),
             // or refused as invalid: either way these seconds are not sent again.
             bool done = r.ok || (r.status >= 400 && r.status < 500 && r.status != 401 && r.status != 429);
             if (done && owner == tokens_.playerId && jstr(playtime_, "player") == owner) {
                 Json& levels = playtime_["levels"];
                 for (auto it = sent.begin(); it != sent.end(); ++it) {
                     double left = jget<double>(levels, it.key().c_str(), 0.0) - it.value().get<double>();
                     if (left <= 0.0) levels.erase(it.key());
                     else levels[it.key()] = left;
                 }
                 savePlaytime();
             }
             if (cb) cb(r);
         });
}

void OnlineService::saveFriendNotices() {
    std::error_code ec;
    fs::create_directories(userDir_ / "online", ec);
    FileUtil::writeTextAtomicSoon(userDir_ / "online" / "friend_notices.json", friendNotices_.dump());
}

void OnlineService::loadFriendNotices() {
    if (auto t = FileUtil::readText(userDir_ / "online" / "friend_notices.json")) {
        Json j = Json::parse(*t, nullptr, false);
        if (j.is_object()) friendNotices_ = j;
    }
}

void OnlineService::refreshFriends(ApiCallback cb) {
    if (!loggedIn() || !usable()) {
        if (cb) cb(localError("NOT_LOGGED_IN", "Non connecté."));
        return;
    }
    friendsBusy_ = true;
    std::string owner = tokens_.playerId;
    call("GET", "/api/v1/friends", {}, {}, true, [this, owner, cb](const ApiResult& r) {
        friendsBusy_ = false;
        if (r.ok && owner == tokens_.playerId) noteFriends(r.data);
        if (cb) cb(r);
    });
}

void OnlineService::noteFriends(const Json& data) {
    const std::string me = tokens_.playerId;
    if (me.empty() || !data.is_object()) return;
    auto entries = [&](const char* key) {
        std::vector<std::pair<std::string, std::string>> v;  // id, username
        if (auto it = data.find(key); it != data.end() && it->is_array())
            for (const auto& f : *it)
                if (f.contains("player") && f["player"].is_object())
                    v.emplace_back(jstr(f["player"], "id"), jstr(f["player"], "username"));
        return v;
    };
    auto idSet = [](const Json& list) {
        std::set<std::string> s;
        if (list.is_array())
            for (const auto& x : list)
                if (x.is_string()) s.insert(x.get<std::string>());
        return s;
    };
    auto incoming = entries("incoming");
    auto outgoing = entries("outgoing");
    auto friends = entries("friends");
    Json& known = friendNotices_[me];
    const bool primed = known.is_object();
    std::set<std::string> seenIncoming = primed ? idSet(known.value("incoming", Json::array())) : std::set<std::string>{};
    std::set<std::string> wasOutgoing = primed ? idSet(known.value("outgoing", Json::array())) : std::set<std::string>{};

    std::vector<std::string> newRequests;
    for (const auto& [id, name] : incoming)
        if (!seenIncoming.count(id)) newRequests.push_back(name);
    if (newRequests.size() == 1)
        notify(Notification::Kind::Friend, "Demande d'ami", newRequests.front() + " veut devenir votre ami (En ligne → SOCIAL → Amis).");
    else if (newRequests.size() > 1)
        notify(Notification::Kind::Friend, "Demandes d'amis",
               std::to_string(newRequests.size()) + " joueurs veulent devenir vos amis (En ligne → SOCIAL → Amis).");
    for (const auto& [id, name] : friends)
        if (wasOutgoing.count(id)) notify(Notification::Kind::Friend, "Demande acceptée", name + " a accepté votre demande d'ami.");

    Json in = Json::array(), out = Json::array();
    for (const auto& e : incoming) in.push_back(e.first);
    for (const auto& e : outgoing) out.push_back(e.first);
    known = {{"incoming", in}, {"outgoing", out}};
    pendingFriendRequests_ = static_cast<int>(incoming.size());
    friendIds_.clear();
    for (const auto& f : friends) friendIds_.insert(f.first);
    saveFriendNotices();
}

// ------------------------------------------------------------------- social

void OnlineService::refreshUnread(ApiCallback cb) {
    if (!loggedIn() || !usable()) {
        if (cb) cb(localError("NOT_LOGGED_IN", "Non connecté."));
        return;
    }
    socialBusy_ = true;
    std::string owner = tokens_.playerId;
    call("GET", "/api/v1/social/unread", {}, {}, true, [this, owner, cb](const ApiResult& r) {
        socialBusy_ = false;
        if (r.ok && owner == tokens_.playerId) noteUnread(r.data);
        if (cb) cb(r);
    });
}

int OnlineService::unreadIn(const std::string& conversationId) const {
    auto it = unreadByConversation_.find(conversationId);
    return it == unreadByConversation_.end() ? 0 : it->second;
}

void OnlineService::noteConversationRead(const std::string& conversationId) {
    auto it = unreadByConversation_.find(conversationId);
    if (it == unreadByConversation_.end()) return;
    int n = it->second;
    unreadByConversation_.erase(it);
    unreadMessages_ = std::max(0, unreadMessages_ - n);
    if (unreadGroupIds_.erase(conversationId)) unreadGroups_ = std::max(0, unreadGroups_ - n);
    else unreadDirect_ = std::max(0, unreadDirect_ - n);
    ++unreadRevision_;
}

void OnlineService::noteUnread(const Json& data) {
    const std::string me = tokens_.playerId;
    if (me.empty() || !data.is_object()) return;
    // 2.149: the counter of the textures replaced on the server (an older server sends none: -1, the list read as without
    // an account).
    if (const Json g = jfield(data, "assetsGeneration"); g.is_number_integer()) assetsGeneration_ = std::max<int64_t>(0, g.get<int64_t>());
    if (const Json c = jfield(data, "contentStamp"); c.is_string()) contentStamp_ = c.get<std::string>();
    sitePublications_ = std::max(0, jget<int>(data, "sitePublications", 0));
    siteQueue_ = std::max(0, jget<int>(data, "siteQueue", 0));
    const int oldTotal = unreadMessages_;
    unreadMessages_ = std::max(0, jget<int>(data, "total", 0));
    // Split and per-conversation counts (an older server sends only the total).
    std::map<std::string, int> per;
    std::set<std::string> groupIds;
    if (auto it = data.find("conversations"); it != data.end() && it->is_array())
        for (const auto& c : *it) {
            std::string id = jstr(c, "conversation_id");
            int n = jget<int>(c, "unread", 0);
            if (id.empty() || n <= 0) continue;
            per[id] = std::min(n, 1000000);
            if (jstr(c, "kind") == "group") groupIds.insert(id);
        }
    int direct = std::max(0, jget<int>(data, "direct", 0));
    int groups = std::max(0, jget<int>(data, "groups", 0));
    if (oldTotal != unreadMessages_ || per != unreadByConversation_ || direct != unreadDirect_ || groups != unreadGroups_) ++unreadRevision_;
    unreadByConversation_ = std::move(per);
    unreadGroupIds_ = std::move(groupIds);
    unreadDirect_ = direct;
    unreadGroups_ = groups;
    const std::string key = me + "/messages";
    std::string seen = friendNotices_.contains(key) && friendNotices_[key].is_string() ? friendNotices_[key].get<std::string>() : std::string{};
    std::string newest = seen;
    struct Fresh {
        std::string sender, body, where;
    };
    std::vector<Fresh> fresh;
    if (auto it = data.find("latest"); it != data.end() && it->is_array())
        for (const auto& m : *it) {
            std::string at = jstr(m, "created_at");
            if (at.empty() || at <= seen) continue;  // ISO-8601 UTC dates compare as strings
            newest = std::max(newest, at);
            if (jstr(m, "conversation_id") == openConversation_) continue;  // already on screen
            std::string where = jstr(m, "kind") == "group" ? jstr(m, "name") : std::string{};
            fresh.push_back({jstr(m, "sender"), jstr(m, "body"), where});
        }
    if (fresh.size() == 1) {
        const Fresh& f = fresh.front();
        std::string body = f.body;
        if (body.size() > 110) {
            size_t cut = 107;  // never inside a UTF-8 sequence
            while (cut > 0 && (static_cast<unsigned char>(body[cut]) & 0xC0) == 0x80) --cut;
            body = body.substr(0, cut) + "…";
        }
        for (char& c : body)
            if (c == '\n') c = ' ';
        notify(Notification::Kind::Message, f.where.empty() ? "Message de " + f.sender : f.sender + " · " + f.where, body);
    } else if (fresh.size() > 1) {
        std::vector<std::string> names;
        for (const auto& f : fresh)
            if (std::find(names.begin(), names.end(), f.sender) == names.end()) names.push_back(f.sender);
        std::string who = names.front();
        for (size_t i = 1; i < names.size() && i < 3; ++i) who += ", " + names[i];
        if (names.size() > 3) who += "…";
        notify(Notification::Kind::Message, std::to_string(fresh.size()) + " nouveaux messages", "De " + who + " (En ligne → SOCIAL).");
    }
    if (newest != seen) {
        friendNotices_[key] = newest;
        saveFriendNotices();
    }
    // 2.80: an administrator's invitations to a test (an older server sends none: the list stays as it was).
    if (auto it = data.find("raid_test_invitations"); it != data.end() && it->is_array()) noteTestInvitations(*it);
}

void OnlineService::noteTestInvitations(const Json& list) {
    if (!list.is_array()) return;
    Json kept = Json::array();
    for (const Json& j : list)
        if (j.is_object() && !jstr(j, "test_id").empty()) kept.push_back(j);
    testInvites_ = std::move(kept);
    for (const Json& j : testInvites_) {
        // Each invitation once (the test and when it was sent: invited again after a refusal, it is told again).
        const std::string id = jstr(j, "test_id") + "|" + jstr(j, "created_at");
        if (jstr(j, "status") == "accepted" || !testInvitesTold_.insert(id).second) continue;  // accepted: only to come back
        const std::string admin = jstr(j.value("admin", Json::object()), "username");
        const std::string mode = jstr(j, "mode");
        // 0305: the raid named (Asterion or L'Horloger), the kind of test from its mode (the server's title names the raid too).
        const std::string what = mode == "zone" ? "une zone" : mode == "raid" ? "raid complet simulé" : jstr(j, "title", "administration");
        notifyInvitation(raids::horlogerTest(j) ? "Invitation à un test de L'Horloger" : "Invitation à un test d'Asterion",
                         (admin.empty() ? std::string("Un administrateur") : admin) + " vous invite (" + what +
                             ") : répondez dans COOPÉRATION (Invitations reçues) ou NOTIFICATIONS.");
    }
}

// ------------------------------------------------------------------ 0305: the invitations

void OnlineService::noteServerTime(const Json& data) {
    const auto t = raids::parseUtc(jstr(data, "server_time"));
    if (!t) return;
    const int64_t local = static_cast<int64_t>(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count());
    const int64_t d = *t - local;
    // A few seconds are the trip itself; beyond a day the clock is not trusted either way.
    skew_ = std::llabs(d) < 3 || std::llabs(d) > 86400 ? 0 : d;
}

int64_t OnlineService::serverNow() const {
    return static_cast<int64_t>(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count()) + skew_;
}

void OnlineService::pulse() {
    pulseBusy_ = true;
    const std::string owner = tokens_.playerId;
    call("GET", "/api/v1/invitations/pulse", {}, {}, true, [this, owner](const ApiResult& r) {
        pulseBusy_ = false;
        if (owner != tokens_.playerId) return;
        if (!r.ok) {
            if (r.status == 404) pulseOff_ = true;  // a server before 0305: the slower reads (30 s, 60 s) remain
            else if (r.status == 429) pulseTimer_ = 30.0f;
            return;
        }
        noteServerTime(r.data);
        const std::string at = jstr(r.data, "invited_at");
        const bool first = !pulseKnown_;
        if (!first && at == invitedAt_) return;
        pulseKnown_ = true;
        invitedAt_ = at;
        if (first && at.empty()) return;  // never invited
        // Invited since the last pulse (or before the first one): the rooms and the tests, the clans' raids at once.
        if (!invitesBusy_) refreshInvitations();
        if (!notificationsBusy_) refreshNotifications();
    });
}

void OnlineService::refreshInvitations(ApiCallback cb) {
    if (!loggedIn() || !usable()) {
        if (cb) cb(localError("NOT_LOGGED_IN", "Non connecté."));
        return;
    }
    invitesBusy_ = true;
    const std::string owner = tokens_.playerId;
    call("GET", "/api/v1/coop/invitations", {}, {}, true, [this, owner, cb](const ApiResult& r) {
        invitesBusy_ = false;
        if (r.ok && owner == tokens_.playerId) noteCoopInvitations(r.data);
        if (cb) cb(r);
    });
}

void OnlineService::noteCoopInvitations(const Json& data) {
    if (!data.is_object()) return;
    noteServerTime(data);
    if (auto it = data.find("raid_tests"); it != data.end() && it->is_array()) noteTestInvitations(*it);
    const auto it = data.find("invitations");
    if (it == data.end() || !it->is_array()) return;
    Json kept = Json::array();
    for (const Json& j : *it)
        if (j.is_object() && !jstr(j, "room").empty()) kept.push_back(j);
    coopInvites_ = std::move(kept);
    const int64_t now = serverNow();
    for (const Json& j : coopInvites_) {
        if (jget<bool>(j, "started", false)) continue;
        if (!coopInvitesTold_.insert(jstr(j, "room") + "|" + jstr(j, "at")).second) continue;
        // Told when it is new: sent in the last ten minutes (the game just started, or it came during this session).
        const auto at = raids::parseUtc(jstr(j, "at"));
        if (at && now - *at > 600) continue;
        const std::string host = jstr(j.value("host", Json::object()), "username");
        notifyInvitation("Invitation à jouer en équipe",
                         (host.empty() ? std::string("Un ami") : host) + " vous invite dans son salon : " + jstr(j, "title") + ".");
    }
}

void OnlineService::noteNotificationRead(const std::string& id) {
    Json kept = Json::array();
    for (const Json& n : raidInviteNotes_)
        if (jstr(n, "id") != id) kept.push_back(n);
    raidInviteNotes_ = std::move(kept);
}

std::vector<OnlineService::PendingInvitation> OnlineService::pendingInvitations() const {
    std::vector<PendingInvitation> out;
    if (!loggedIn()) return out;
    const int64_t now = serverNow();
    for (const Json& j : testInvites_) {
        if (jstr(j, "status") != "pending") continue;
        const auto end = raids::parseUtc(jstr(j, "expires_at"));
        if (end && *end <= now) continue;
        PendingInvitation p;
        p.kind = PendingInvitation::Kind::RaidTest;
        p.key = jstr(j, "test_id");
        p.title = raids::horlogerTest(j) ? "Test de L'Horloger" : "Test d'Asterion";
        p.from = jstr(j.value("admin", Json::object()), "username");
        p.detail = jstr(j, "mode") == "zone" ? "une zone" : "raid complet simulé";
        out.push_back(std::move(p));
    }
    for (const Json& j : coopInvites_) {
        if (jget<bool>(j, "started", false)) continue;
        PendingInvitation p;
        p.key = jstr(j, "room") + "|" + jstr(j, "at");
        if (dismissedInvites_.count(p.key)) continue;
        p.kind = PendingInvitation::Kind::CoopRoom;
        p.title = "Salon en équipe";
        p.from = jstr(j.value("host", Json::object()), "username");
        p.detail = jstr(j, "title");
        p.detailVerbatim = true;
        out.push_back(std::move(p));
    }
    for (const Json& n : raidInviteNotes_) {
        PendingInvitation p;
        p.kind = PendingInvitation::Kind::ClanRaid;
        p.key = jstr(n, "id");
        p.title = "Raid de clan";
        p.detail = jstr(n, "text");
        out.push_back(std::move(p));
    }
    return out;
}

// ---------------------------------------------------------------- interface

void OnlineService::loadKnownRanks() {
    if (auto t = FileUtil::readText(userDir_ / "online" / "known_ranks.json")) {
        Json j = Json::parse(*t, nullptr, false);
        if (j.is_object()) knownRanks_ = j;
    }
}

void OnlineService::observeBoard(const std::string& boardKey, int myRank, int total) {
    std::string key = tokens_.playerId + "|" + boardKey;
    Json prev = knownRanks_.contains(key) ? knownRanks_[key] : Json();
    if (prev.is_object()) {
        int oldRank = jget<int>(prev, "rank", 0);
        int oldTotal = jget<int>(prev, "total", 0);
        if (myRank > 0 && oldRank > 0 && myRank > oldRank)
            notify(Notification::Kind::Warning, "Record battu",
                   "Un autre joueur vous a dépassé : n°" + std::to_string(oldRank) + " → n°" + std::to_string(myRank) + ".");
        if (total > oldTotal && oldTotal > 0)
            notify(Notification::Kind::Info, "Classement",
                   std::to_string(total - oldTotal) + (total - oldTotal > 1 ? " nouveaux joueurs" : " nouveau joueur") + " dans ce classement.");
    }
    knownRanks_[key] = {{"rank", myRank}, {"total", total}};
    std::error_code ec;
    fs::create_directories(userDir_ / "online", ec);
    FileUtil::writeTextAtomicSoon(userDir_ / "online" / "known_ranks.json", knownRanks_.dump());
}

void OnlineService::notify(Notification::Kind kind, std::string title, std::string text) {
    notifications_.push_back({kind, std::move(title), std::move(text)});
    // Notifications wait during a run: keep enough of them (the oldest that is not an invitation goes first).
    while (notifications_.size() > 30) {
        auto it = std::find_if(notifications_.begin(), notifications_.end(), [](const Notification& n) { return !n.invitation; });
        notifications_.erase(it == notifications_.end() ? notifications_.begin() : it);
    }
}

void OnlineService::notifyInvitation(std::string title, std::string text) {
    notify(Notification::Kind::Friend, std::move(title), std::move(text));
    notifications_.back().invitation = true;
}

std::vector<OnlineService::Notification> OnlineService::takeNotifications() {
    std::vector<Notification> out(notifications_.begin(), notifications_.end());
    notifications_.clear();
    return out;
}

std::vector<OnlineService::Notification> OnlineService::takeInvitationNotifications() {
    std::vector<Notification> out;
    for (auto it = notifications_.begin(); it != notifications_.end();) {
        if (it->invitation) {
            out.push_back(std::move(*it));
            it = notifications_.erase(it);
        } else {
            ++it;
        }
    }
    return out;
}

std::vector<OnlineService::RankChange> OnlineService::takeRankChanges() {
    std::vector<RankChange> out;
    out.swap(rankChanges_);
    return out;
}

}  // namespace cosmic

// Helper used by screens building query strings.
namespace cosmic::online {
std::string encodeQueryValue(const std::string& v) { return urlEncode(v); }
}  // namespace cosmic::online
