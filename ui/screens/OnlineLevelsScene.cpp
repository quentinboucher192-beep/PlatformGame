// ONLINE LEVELS: levels published by the players (Cosmic Online). Lists (popular, hardest,
// recent, top rated, friends', search, mine, favorites), level card with its leaderboard,
// download and play (the package goes through the same checks as any imported .cplanet),
// ratings, favorites, comments, reports, the creator's profile. Nothing is invented: every
// list and number comes from the server.

#include <algorithm>
#include <cmath>
#include <map>

#include "engine/core/FileUtil.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/I18n.h"
#include "game/GameServices.h"
#include "game/online/Replay.h"
#include "game/progression/NewsCenter.h"
#include "game/online/LevelFingerprint.h"
#include "packaging/PackageImporter.h"
#include "ui/online/CommentsPanel.h"
#include "ui/online/OnlineWidgets.h"
#include "ui/screens/CoopGameScene.h"
#include "ui/screens/LevelPowerKeysScene.h"
#include "ui/screens/MenuBackground.h"
#include "ui/screens/AdminSiteLink.h"
#include "ui/screens/CoopBoards.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/OnlineNav.h"
#include "ui/screens/ReplayDownloadUi.h"
#include "ui/screens/Thumbnail.h"
#include "ui/widgets/LineIcons.h"

namespace cosmic {

namespace {

// 2.175 « Du site »: the levels sent from the community site (« Envoyer au jeu »), downloaded by GameServicesSiteQueue.cpp.
const char* kSorts[] = {"popular", "hardest", "recent", "top", "friends", "search", "mine", "favorites", "sent"};
constexpr int kSearchTab = 5, kFriendsTab = 4, kMineTab = 6, kFavoritesTab = 7, kSentTab = 8;
const char* kFavSorts[] = {"added", "title", "rating", "downloads", "updated"};
const std::vector<std::string> kFavSortLabels = {"Ajout le plus récent", "Titre", "Mieux notés", "Plus téléchargés", "Mis à jour récemment"};
const char* kFavFilters[] = {"all", "available", "unavailable"};
const std::vector<std::string> kFavFilterLabels = {"Tous", "Disponibles", "Indisponibles"};

std::string decimal(double v) {
    char b[32];
    std::snprintf(b, sizeof b, "%.1f", v);
    std::string t = b;
    if (auto p = t.find('.'); p != std::string::npos) t[p] = ',';
    return t;
}

std::string plural(int n, const char* one, const char* many) { return std::to_string(n) + " " + (n > 1 ? many : one); }

std::string timeText(int64_t ms) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%d:%02d.%03d", static_cast<int>(ms / 60000), static_cast<int>(ms / 1000 % 60), static_cast<int>(ms % 1000));
    return buf;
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

class OnlineLevelsScene : public Scene {
public:
    OnlineLevelsScene(GameServices& g, std::string wanted) : g_(g), ui_(g), comments_(g, ui_), wanted_(std::move(wanted)) {}

    void onEnter() override {
        g_.playMusic("music/menu_theme.ogg");
        bg_.init(g_);
        g_.ui.setFocus("online/nav/levels");
        autoPlay_ = g_.onlineOpen == "play-first";  // automated checks
        if (autoPlay_) {
            g_.onlineOpen.clear();
            tab_ = 2;
        }
        // Automated screenshots: "tab:N" opens a list, "creators" the creator search.
        if (g_.onlineOpen.rfind("tab:", 0) == 0) {
            tab_ = std::clamp(std::atoi(g_.onlineOpen.c_str() + 4), 0, kSentTab);
            g_.onlineOpen.clear();
        } else if (g_.onlineOpen == "creators") {
            tab_ = kSearchTab;
            searchCreators_ = true;
            g_.onlineOpen.clear();
        }
        load(false);
        if (!wanted_.empty()) openLevel(wanted_);
        requireAccount();
    }
    void onResume() override {
        accountAsked_ = false;
        load(false);
        if (!selected_.empty()) openLevel(selected_);
    }

    void update(float dt) override {
        bg_.update(dt);
        site_.update();
        requireAccount();
        if (autoPlay_ && !levels_.empty() && selected_.empty()) openLevel(jstr(levels_[0], "id"));
        if (autoPlay_ && detail_.contains("level") && !working_) {
            autoPlay_ = false;
            downloadAndPlay(detail_["level"]);
        }
        if (searchDirty_ > 0.0f && (searchDirty_ -= dt) <= 0.0f) load(false);
        if ((g_.onlineOpen == "comments" || g_.onlineOpen == "comments-replies") && detail_.contains("level")) {
            // From a notification ("Voir les commentaires"), or automated screenshots.
            if (g_.onlineOpen == "comments-replies") comments_.expandAll();
            g_.onlineOpen.clear();
            comments_.open(selected_, jstr(detail_["level"], "title"));
        }
    }

    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        HudArt art(ui.r(), ui.app().resources());
        layout();
        bg_.render(g_, 0.5f);
        bool modal = confirmReport_ || comments_.modal();
        // Under a screen pushed over this one (profile, account) nothing here reacts.
        const bool top = g_.app.topScene() == this;
        ui.inputEnabled = !modal && top;
        drawHeader();
        drawOnlineNav(g_, zoneA_, OnlineSection::Levels);
        if (comments_.isOpen()) {
            art.panel(zoneL_, ui.s(14), Color{8, 13, 30, 220});
            art.rim(zoneL_, ui.s(14), ui.theme().border, ui.s(1.2f));
            if (!comments_.draw(zoneL_)) comments_.close();
        } else {
            drawList();
        }
        drawDetail();
        ReplayDownloadUi::drawTip(g_);  // the download icons' tooltip, over the rest
        ui.inputEnabled = top;
        if (confirmReport_) drawReport();
        else if (comments_.modal()) comments_.drawModal();
        else if (ui.backPressed() && !ui.editingText()) {
            if (comments_.isOpen()) comments_.close();
            else if (!selected_.empty()) selected_.clear();
            else g_.app.switchScene(makeMainMenu(g_));
        }
        ui.inputEnabled = true;
        if (top) ui.end();
    }

private:
    void requireAccount() {
        if (g_.online.loggedIn()) {
            accountAsked_ = false;
            return;
        }
        if (accountAsked_ || g_.app.topScene() != this || g_.app.transitioning()) return;
        accountAsked_ = true;
        g_.app.pushScene(makeOnlineAccount(g_, !g_.settings.online.onboardingDone, true));
    }

    void say(const std::string& m, bool error) {
        status_ = m;
        statusError_ = error;
        statusT_ = g_.ui.time();
    }

    // ---------------------------------------------------------------- data
    void load(bool more) {
        if (busy_) return;
        std::string sort = kSorts[tab_];
        if (tab_ == kFavoritesTab) return loadFavorites(more);
        if (tab_ == kSentTab) return loadSent();
        if (tab_ == kSearchTab && searchCreators_) return loadCreators(more);
        if (sort == "search" && query_.size() < 2) {
            levels_ = Json::array();
            nextOffset_ = -1;
            loaded_ = true;
            return;
        }
        std::string path = "/api/v1/community/levels?limit=20&sort=" + (sort == "search" ? std::string("recent") : sort);
        if (sort == "search") path += "&q=" + urlEncode(query_);
        if (more && nextOffset_ > 0) path += "&offset=" + std::to_string(nextOffset_);
        busy_ = true;
        int gen = ++generation_;
        g_.online.get(
            path, OnlineService::guard(life_, [this, more, gen](const ApiResult& r) {
                if (gen != generation_) return;
                busy_ = false;
                loaded_ = true;
                if (!r.ok) return say(r.message, true);
                fromCache_ = r.fromCache;
                Json list = jfield(r.data, "levels", Json::array());
                if (more)
                    for (auto& l : list) levels_.push_back(l);
                else
                    levels_ = list;
                nextOffset_ = r.meta.is_object() && r.meta.contains("next_offset") && r.meta["next_offset"].is_number() ? r.meta["next_offset"].get<int>() : -1;
            }),
            !more);
    }

    void loadFavorites(bool more) {
        std::string path = std::string("/api/v1/community/favorites?limit=20&sort=") + kFavSorts[favSort_] + "&filter=" + kFavFilters[favFilter_];
        if (more && nextOffset_ > 0) path += "&offset=" + std::to_string(nextOffset_);
        busy_ = true;
        int gen = ++generation_;
        g_.online.get(
            path, OnlineService::guard(life_, [this, more, gen](const ApiResult& r) {
                if (gen != generation_) return;
                busy_ = false;
                loaded_ = true;
                if (!r.ok) return say(r.message, true);
                fromCache_ = r.fromCache;
                Json list = jfield(r.data, "favorites", Json::array());
                if (more)
                    for (auto& l : list) levels_.push_back(l);
                else
                    levels_ = list;
                nextOffset_ = r.meta.is_object() && r.meta.contains("next_offset") && r.meta["next_offset"].is_number() ? r.meta["next_offset"].get<int>() : -1;
            }),
            false);
    }

    /// « Du site »: everything sent from the community site, newest first (delivered or still waiting for this game).
    void loadSent() {
        busy_ = true;
        int gen = ++generation_;
        g_.online.get(
            "/api/v1/web/queue", OnlineService::guard(life_, [this, gen](const ApiResult& r) {
                if (gen != generation_) return;
                busy_ = false;
                loaded_ = true;
                if (!r.ok) return say(r.message, true);
                levels_ = jfield(r.data, "queue", Json::array());
                nextOffset_ = -1;
            }),
            false);
    }

    /// Creators (players with a published level), the most followed first; filtered by the
    /// beginning of their pseudonym.
    void loadCreators(bool more) {
        std::string path = "/api/v1/creators?limit=30&sort=followers";
        if (!query_.empty()) path += "&q=" + urlEncode(query_);
        if (more && nextOffset_ > 0) path += "&offset=" + std::to_string(nextOffset_);
        busy_ = true;
        int gen = ++generation_;
        g_.online.get(
            path, OnlineService::guard(life_, [this, more, gen](const ApiResult& r) {
                if (gen != generation_) return;
                busy_ = false;
                loaded_ = true;
                if (!r.ok) return say(r.message, true);
                Json list = jfield(r.data, "creators", Json::array());
                if (more)
                    for (auto& l : list) levels_.push_back(l);
                else
                    levels_ = list;
                nextOffset_ = r.meta.is_object() && r.meta.contains("next_offset") && r.meta["next_offset"].is_number() ? r.meta["next_offset"].get<int>() : -1;
            }),
            false);
    }

    void setFavorite(const std::string& id, bool on) {
        g_.online.send(on ? "POST" : "DELETE", "/api/v1/community/levels/" + id + "/favorite", Json(),
                       OnlineService::guard(life_, [this, id, on](const ApiResult& r) {
                           if (!r.ok) return say(r.message, true);
                           say(on ? "Ajouté à vos favoris." : "Retiré de vos favoris.", false);
                           if (detail_.contains("level") && jstr(detail_["level"], "id") == id) {
                               detail_["level"]["my_favorite"] = on;
                               detail_["level"]["favorites"] = jget<int>(r.data, "favorites", 0);
                           }
                           if (tab_ == kFavoritesTab) load(false);
                       }));
    }

    void openLevel(const std::string& id) {
        selected_ = id;
        detail_ = Json::object();
        g_.online.get(
            "/api/v1/community/levels/" + id, OnlineService::guard(life_, [this, id](const ApiResult& r) {
                if (id != selected_) return;
                if (!r.ok) {
                    say(r.message, true);
                    if (r.status == 404) selected_.clear();
                    return;
                }
                detail_ = r.data;
                const Json& l = detail_.value("level", Json::object());
                loadCoopBoards(id, jget<int>(l, "version", 1), jget<bool>(l, "extreme", false));  // 2.121: every level
            }),
            false);
    }

    /// The board of a size (Duo, Trio) of a level's version: 2.63.5, by progression (EXTRÊME); 2.121, by time (the others).
    coopboard::Ref coopRef(const std::string& id, int version, bool extreme, int size) const {
        coopboard::Ref ref;
        ref.extreme = extreme;
        ref.kind = "community";
        ref.levelId = id;
        ref.version = version;
        ref.size = size;
        return ref;
    }

    /// 2.63.5: the Duo and Trio boards of a level's current version (their best team). 2.121: every level.
    void loadCoopBoards(const std::string& id, int version, bool extreme) {
        coopBoards_[0] = coopBoards_[1] = Json();
        coopExtreme_ = extreme;
        for (int size = 2; size <= 3; ++size)
            g_.online.get(coopboard::query(coopRef(id, version, extreme, size)),
                          OnlineService::guard(life_, [this, id, size](const ApiResult& r) {
                              if (id != selected_) return;
                              coopBoards_[size - 2] = r.ok ? r.data : Json{{"error", r.message.empty() ? std::string("indisponible") : r.message}};
                          }),
                          false);
    }

    /// « Duo · Nova + Lyra · 87,5 % »: the best team of a board, or why there is none.
    std::string coopBest(int size) const {
        const Json& b = coopBoards_[size - 2];
        std::string t = size == 2 ? "Duo" : "Trio";
        if (b.is_null()) return t + " · chargement…";
        if (b.contains("error")) return t + " · classement indisponible";
        const Json ranking = b.value("ranking", Json::array());
        if (!ranking.is_array() || ranking.empty()) return t + " · aucune équipe classée";
        std::string names;
        for (const auto& p : ranking[0].value("players", Json::array())) names += (names.empty() ? "" : " + ") + jstr(p, "username");
        // 2.121: a level that is not EXTRÊME is ranked by time.
        if (!coopExtreme_) return t + " · " + names + " · " + formatRunTime(jget<int64_t>(ranking[0], "time_ms", 0));
        return t + " · " + names + " · " + decimal(jget<double>(ranking[0], "score", 0.0)) + " %";
    }

    void openCoop(const std::string& localId) { g_.app.switchScene(makeCoopLobby(g_, std::nullopt, localId), 0.3f); }

    TexturePtr thumbnail(const std::string& id) {
        auto it = thumbs_.find(id);
        if (it != thumbs_.end()) return it->second;
        thumbs_[id] = nullptr;
        g_.online.getBinary("/api/v1/community/levels/" + id + "/thumbnail", [this, id, life = std::weak_ptr<int>(life_)](const HttpResponse& r) {
            if (!life.lock() || r.status != 200 || r.body.size() < 8) return;
            thumbs_[id] = textureFromPng(g_, std::vector<uint8_t>(r.body.begin(), r.body.end()));
        });
        return nullptr;
    }

    /// Local level installed from this community level (any version), "" if none.
    std::string installedId(const std::string& communityId, int* version = nullptr, bool* verified = nullptr) const {
        for (const LevelEntry* e : g_.content.levels()) {
            const Json* info = g_.online.communityInstall(e->id);
            if (info && jstr(*info, "id") == communityId) {
                if (version) *version = jget<int>(*info, "version", 0);
                if (verified) *verified = jget<bool>(*info, "verified", false);
                return e->id;
            }
        }
        return {};
    }

    void downloadAndPlay(const Json& level) {
        std::string id = jstr(level, "id");
        int version = jget<int>(level, "version", 1);
        std::string title = jstr(level, "title");
        std::string author = jstr(level.value("author", Json::object()), "username");
        // A version published before the 2.17 rules (energy costs, minions) has another
        // gameplay fingerprint: its times are no longer ranked until a new version.
        std::string minGame;
        for (const auto& v : detail_.value("versions", Json::array()))
            if (jget<int>(v, "version", 0) == version) minGame = jstr(v, "min_game_version");
        bool olderRules = !minGame.empty() && versionNewer("2.17.0", minGame);
        working_ = true;
        say("Téléchargement…", false);
        g_.online.getBinary(
            "/api/v1/community/levels/" + id + "/package",
            [this, id, version, title, author, olderRules, life = std::weak_ptr<int>(life_)](const HttpResponse& r) {
                if (!life.lock()) return;
                working_ = false;
                if (r.status != 200) return say(r.networkFailure() ? "Connexion impossible : " + r.errorMessage : "Téléchargement refusé (" + std::to_string(r.status) + ").", true);
                fs::path dir = Paths::userDir() / "online" / "downloads";
                std::error_code ec;
                fs::create_directories(dir, ec);
                fs::path file = dir / (id + "-v" + std::to_string(version) + ".cplanet");
                if (!FileUtil::writeBinary(file, std::vector<uint8_t>(r.body.begin(), r.body.end()))) return say("Écriture impossible.", true);
                // The same verifications as any imported package (paths, types, sizes, hashes...).
                PackageImporter imp(g_.content);
                PackageInspection insp = imp.inspect(file);
                if (!insp.valid) return say("Package refusé : " + (insp.errors.empty() ? std::string("invalide") : insp.errors.front()), true);
                std::string installed, err;
                if (!imp.install(insp, ConflictPolicy::Replace, &installed, &err)) return say("Installation impossible : " + err, true);
                g_.content.reload();
                g_.ratings.contentChanged();
                auto lvl = g_.content.loadLevel(installed);
                if (!lvl) return say("Niveau installé illisible.", true);
                std::string serverHash = r.header("x-level-hash");
                bool verified = !serverHash.empty() && fingerprintGameplay(g_.content, *lvl) == serverHash;
                g_.online.noteCommunityInstall(installed, {{"id", id},
                                                           {"version", version},
                                                           {"level_hash", serverHash},
                                                           {"title", title},
                                                           {"author", author},
                                                           {"verified", verified}});
                if (!verified)
                    say(olderRules ? "Publié avant les règles de la 2.17 : vos temps n'y sont plus classés tant que son auteur n'en publie pas une nouvelle version."
                                   : "Installé, mais cette copie diffère de la version publiée : vos temps n'y seront pas classés.",
                        true);
                if (coopAfterInstall_) {
                    // 2.63.5: « Jouer en coop »: the lobby, on this level (its published version only).
                    coopAfterInstall_ = false;
                    if (verified) openCoop(installed);  // 2.121: every level of the community, EXTRÊME or not
                    return;
                }
                if (ghostAfterInstall_) {
                    ghostAfterInstall_ = false;
                    GhostSetupRequest q;
                    q.fromOnline = true;
                    g_.app.pushScene(makeGhostSetup(g_, installed, q));
                } else {
                    play(installed);
                }
            },
            16u << 20);
    }

    void play(const std::string& localId) {
        PlayOptions po;
        po.fromOnline = true;
        g_.app.switchScene(makeGameScene(g_, localId, po));
    }

    // -------------------------------------------------------------- layout
    void layout() {
        UIContext& ui = g_.ui;
        float W = ui.screenW(), H = ui.screenH(), m = ui.s(22);
        header_ = {0, 0, W, ui.s(64)};
        zoneA_ = {m, header_.bottom() + ui.s(8), ui.s(272), H - header_.bottom() - ui.s(8) - m};
        zoneD_ = {W - m - ui.s(500), zoneA_.y, ui.s(500), zoneA_.h};
        zoneL_ = {zoneA_.right() + ui.s(18), zoneA_.y, zoneD_.x - ui.s(18) - zoneA_.right() - ui.s(18), zoneA_.h};
    }

    void drawHeader() {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        art.gradientV(header_, Color{6, 10, 24, 230}, Color{6, 10, 24, 0});
        Vec2 tsz = drawOnlineTitle(g_, {ui.s(32), header_.center().y});
        ui.label("Niveaux de la communauté", {ui.s(32) + tsz.x + ui.s(18), header_.center().y + ui.s(3)}, 19, ui.theme().textDim, Align::Left,
                 FontFace::Body, VAlign::Middle);
        ui_.drawConnection({zoneD_.right() - ui.s(240), header_.center().y});
        // 2.175: « Ouvrir mon compte sur le site » (the community site, signed in), left of the connection.
        const float titleEnd = ui.s(32) + tsz.x + ui.s(18) + ui.text().measure(i18n::tr("Niveaux de la communauté"), FontFace::Body, ui.s(19)).x + ui.s(24);
        site_.drawButtons(ui, zoneD_.right() - ui.s(256), header_.center().y - ui.s(20), ui.s(40), titleEnd);
    }

    void drawList() {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        art.panel(zoneL_, ui.s(14), Color{8, 13, 30, 220});
        art.rim(zoneL_, ui.s(14), ui.theme().border, ui.s(1.2f));
        ui.pushId("levels/list");
        int tab = tab_;
        ui.tabs("tabs", {zoneL_.x + ui.s(12), zoneL_.y + ui.s(12), zoneL_.w - ui.s(24), ui.s(40)},
                {"Populaires", "Plus durs", "Récents", "Mieux notés", "Amis", "Recherche", "Les miens", "Favoris", "Du site"}, tab);
        if (tab != tab_) {
            tab_ = tab;
            levels_ = Json::array();
            loaded_ = false;
            load(false);
        }
        float y = zoneL_.y + ui.s(64);
        if (tab_ == kSearchTab) {
            std::string before = query_;
            float mw = ui.s(300);
            int mode = searchCreators_ ? 1 : 0;
            ui.tabs("mode", {zoneL_.x + ui.s(12), y, mw, ui.s(42)}, {"Niveaux", "Créateurs"}, mode);
            if ((mode == 1) != searchCreators_) {
                searchCreators_ = mode == 1;
                levels_ = Json::array();
                loaded_ = false;
                load(false);
            }
            ui.textField("q", {zoneL_.x + ui.s(22) + mw, y, zoneL_.w - ui.s(34) - mw, ui.s(42)}, query_,
                         searchCreators_ ? "Début du pseudonyme (vide : les plus suivis)" : "Titre ou pseudonyme de l'auteur (2 lettres au moins)", 60);
            if (query_ != before) searchDirty_ = 0.4f;
            y += ui.s(52);
        }
        if (tab_ == kFavoritesTab) {
            float half = (zoneL_.w - ui.s(24) - ui.s(10)) * 0.5f;
            int sort = favSort_, filter = favFilter_;
            ui.cycle("favsort", {zoneL_.x + ui.s(12), y, half, ui.s(42)}, "Tri", sort, kFavSortLabels);
            ui.cycle("favfilter", {zoneL_.x + ui.s(22) + half, y, half, ui.s(42)}, "Afficher", filter, kFavFilterLabels);
            if (sort != favSort_ || filter != favFilter_) {
                favSort_ = sort;
                favFilter_ = filter;
                load(false);
            }
            y += ui.s(52);
        }
        Rect view{zoneL_.x + ui.s(12), y, zoneL_.w - ui.s(24), zoneL_.bottom() - y - ui.s(12)};
        if (levels_.empty()) {
            std::string empty = !loaded_ || busy_ ? "Chargement…"
                                : tab_ == kSearchTab && searchCreators_ ? "Aucun créateur ne correspond."
                                : tab_ == kSearchTab ? (query_.size() < 2 ? "Tapez au moins deux lettres." : "Aucun niveau ne correspond.")
                                : tab_ == kFriendsTab ? "Vos amis n'ont pas encore publié de niveau."
                                : tab_ == kMineTab ? "Vous n'avez rien publié : ATELIER → Mes niveaux → Publier."
                                : tab_ == kSentTab ? "Rien reçu du site : sur le site communautaire, « Envoyer au jeu » met un niveau ici."
                                : tab_ == kFavoritesTab ? (favFilter_ == 0 ? "Aucun favori : ouvrez un niveau et choisissez « Ajouter aux favoris »."
                                                                           : "Aucun favori dans cette catégorie.")
                                            : "Aucun niveau publié pour l'instant : soyez le premier (ATELIER → Mes niveaux → Publier).";
            ui.labelWrapped(empty, {view.x + ui.s(8), view.y + ui.s(8)}, view.w - ui.s(16), 17, ui.theme().textDim);
            drawStatus({view.x, view.bottom() - ui.s(30), view.w, ui.s(28)});
            ui.popId();
            return;
        }
        const float rh = ui.s(112), gap = ui.s(8);
        float content = static_cast<float>(levels_.size()) * (rh + gap) + (nextOffset_ > 0 ? ui.s(60) : 0.0f);
        ui.beginScroll("cards", view, content);
        float cy = view.y - ui.scrollOffset();
        for (const auto& l : levels_) {
            std::string id = jstr(l, tab_ == kFavoritesTab || tab_ == kSentTab ? "level_id" : "id");
            const bool listed = tab_ != kFavoritesTab && tab_ != kSentTab;  // a list of the server's cards (its status shown)
            Rect row{view.x, cy, view.w - ui.s(12), rh};
            if (tab_ == kSearchTab && searchCreators_) {
                if (cy > view.y - rh && cy < view.bottom()) drawCreator(l, id, row);
                cy += rh + gap;
                continue;
            }
            if (tab_ == kFavoritesTab && !jget<bool>(l, "available", false)) {
                if (cy > view.y - rh && cy < view.bottom()) drawUnavailableFavorite(l, id, row);
                cy += rh + gap;
                continue;
            }
            if (cy > view.y - rh && cy < view.bottom()) {
                UIContext::ButtonStyle st;
                st.selected = id == selected_;
                if (ui.button("c" + id, row, "", st)) openLevel(id);
                Rect th{row.x + ui.s(8), row.y + ui.s(8), (rh - ui.s(16)) * 16.0f / 9.0f, rh - ui.s(16)};
                art.panel(th, ui.s(6), Color{6, 9, 20, 255});
                if (TexturePtr t = thumbnail(id)) ui.r().drawTexture(*t, nullptr, th);
                float tx = th.right() + ui.s(14);
                float room = row.right() - tx - ui.s(12);
                std::string title = jstr(l, "title");
                bool extreme = jget<bool>(l, "extreme", false);
                float titleX = tx;
                if (extreme) titleX += ui.extremeBadge({tx, row.y + ui.s(24)}, ui.s(26)) + ui.s(10);
                float titleRoom = row.right() - titleX - ui.s(12);
                if (l.contains("best") && l["best"].is_object())
                    titleRoom -= ui.text().measure("Record " + timeText(jget<int64_t>(l["best"], "time_ms", 0)) + " · " + jstr(l["best"], "player"), FontFace::Bold,
                                                   ui.s(14)).x + ui.s(16);
                {
                    i18n::Verbatim playerWords;  // a community level keeps its author's title
                    float tf = ui.fitFont(title, FontFace::Bold, 20, titleRoom, 0.75f);
                    ui.label(ui.elide(title, FontFace::Bold, tf, titleRoom), {titleX, row.y + ui.s(24)}, tf, ui.theme().text, Align::Left,
                             FontFace::Bold, VAlign::Middle);
                }
                std::string sub;
                if (tab_ == kSentTab) {
                    sub = "par " + jstr(l.value("author", Json::object()), "username") + "  ·  v" + std::to_string(jget<int>(l, "version", 1)) +
                          "  ·  envoyé " + OnlineUi::ageOf(jstr(l, "sent_at"));
                } else if (tab_ == kFavoritesTab) {
                    sub = "par " + jstr(l, "author_name") + "  ·  v" + std::to_string(jget<int>(l, "version", 1)) + "  ·  favori " +
                          OnlineUi::ageOf(jstr(l, "favorited_at"));
                } else {
                    const Json& a = l.value("author", Json::object());
                    const PlanetData* pl = g_.content.planet(jstr(l, "planet"));
                    sub = "par " + jstr(a, "username") + "  ·  " + (pl ? pl->name : jstr(l, "planet")) + "  ·  v" + std::to_string(jget<int>(l, "version", 1));
                }
                float subRoom = room;
                if (listed && jstr(l, "status") != "published")
                    subRoom -= ui.text().measure("masqué (signalements)", FontFace::Bold, ui.s(14)).x + ui.s(20);
                ui.label(sub, {tx, row.y + ui.s(52)}, ui.fitFont(sub, FontFace::Body, 15, subRoom), ui.theme().textDim, Align::Left, FontFace::Body,
                         VAlign::Middle);
                std::string stats;
                if (tab_ == kSentTab) {
                    // What the game did with it, never a number the queue does not give.
                    stats = !jget<bool>(l, "available", true) ? "Retiré par son auteur."
                            : jstr(l, "delivered_at").empty() ? "En attente : le jeu le télécharge tout seul."
                                                              : "Installé : ouvrez-le pour jouer.";
                    ui.label(stats, {tx, row.y + ui.s(78)}, ui.fitFont(stats, FontFace::Body, 14, room), ui.theme().warm, Align::Left, FontFace::Body,
                             VAlign::Middle);
                    cy += rh + gap;
                    continue;
                }
                if (extreme) {
                    const Json& vf = l.value("verified", Json());
                    if (vf.is_object()) stats = "Vérifié par " + (jstr(vf, "player").empty() ? std::string("un joueur") : jstr(vf, "player")) + "  ·  ";
                    else if (l.contains("race_best") && l["race_best"].is_number())
                        stats = "Non vérifié, meilleure progression " + decimal(l["race_best"].get<double>()) + " %  ·  ";
                    else stats = "Non vérifié  ·  ";
                }
                if (l.contains("difficulty") && l["difficulty"].is_number()) stats += "Difficulté " + decimal(l["difficulty"].get<double>()) + "/5  ·  ";
                const Json& rt = l.value("rating", Json::object());
                if (rt.is_object() && rt.contains("average") && rt["average"].is_number())
                    stats += "note " + decimal(rt["average"].get<double>()) + "/5 (" + std::to_string(jget<int>(rt, "count", 0)) + ")  ·  ";
                stats += plural(jget<int>(l, "downloads", 0), "téléchargement", "téléchargements") + "  ·  " +
                         plural(jget<int>(l, "favorites", 0), "favori", "favoris") + "  ·  " +
                         plural(jget<int>(l, "comments", 0), "commentaire", "commentaires");
                ui.label(stats, {tx, row.y + ui.s(78)}, ui.fitFont(stats, FontFace::Body, 14, room), ui.theme().warm, Align::Left, FontFace::Body,
                         VAlign::Middle);
                if (l.contains("best") && l["best"].is_object())
                    ui.label("Record " + timeText(jget<int64_t>(l["best"], "time_ms", 0)) + " · " + jstr(l["best"], "player"),
                             {row.right() - ui.s(14), row.y + ui.s(24)}, 14, ui.theme().accent, Align::Right, FontFace::Bold, VAlign::Middle);
                if (listed && jstr(l, "status") != "published")
                    ui.label(jstr(l, "status") == "hidden" ? "masqué (signalements)" : "brouillon", {row.right() - ui.s(14), row.y + ui.s(52)}, 14,
                             ui.theme().danger, Align::Right, FontFace::Bold, VAlign::Middle);
            }
            cy += rh + gap;
        }
        if (nextOffset_ > 0) {
            UIContext::ButtonStyle st;
            st.small = true;
            st.enabled = !busy_;
            if (ui.button("more", {view.center().x - ui.s(150), cy + ui.s(8), ui.s(300), ui.s(42)}, busy_ ? "Chargement…" : "Afficher plus", st)) load(true);
        }
        ui.endScroll();
        if (fromCache_)
            ui.label("Hors ligne : liste en cache", {view.right(), zoneL_.y + ui.s(64) - ui.s(8)}, 13, ui.theme().warm, Align::Right, FontFace::Body,
                     VAlign::Middle);
        ui.popId();
    }

    /// A favorite whose level is gone (removed, hidden or no longer public): kept with the
    /// title and author it had, and can be removed from the favorites.
    void drawUnavailableFavorite(const Json& l, const std::string& id, const Rect& row) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        art.panel(row, ui.s(8), Color{14, 18, 32, 200});
        art.rim(row, ui.s(8), ui.theme().border.withAlphaF(0.5f), ui.s(1));
        float rh = row.h;
        Rect th{row.x + ui.s(8), row.y + ui.s(8), (rh - ui.s(16)) * 16.0f / 9.0f, rh - ui.s(16)};
        art.panel(th, ui.s(6), Color{10, 12, 22, 255});
        ui.label("indisponible", th.center(), 13, ui.theme().textDim, Align::Center, FontFace::Body, VAlign::Middle);
        float tx = th.right() + ui.s(14);
        float bw = ui.s(200);
        float room = row.right() - tx - bw - ui.s(24);
        std::string title = jstr(l, "title");
        ui.label(title, {tx, row.y + ui.s(24)}, ui.fitFont(title, FontFace::Bold, 20, room), ui.theme().textDim, Align::Left, FontFace::Bold, VAlign::Middle);
        std::string sub = "par " + jstr(l, "author_name") + "  ·  favori " + OnlineUi::ageOf(jstr(l, "favorited_at"));
        ui.label(sub, {tx, row.y + ui.s(52)}, ui.fitFont(sub, FontFace::Body, 15, room), ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
        std::string why = jstr(l, "unavailable_reason");
        std::string text = why == "deleted" ? "Indisponible : retiré par son auteur"
                         : why == "hidden"  ? "Indisponible : masqué après des signalements"
                                            : "Indisponible : ce niveau n'est plus public";
        ui.label(text, {tx, row.y + ui.s(78)}, ui.fitFont(text, FontFace::Body, 14, room), ui.theme().danger, Align::Left, FontFace::Body, VAlign::Middle);
        UIContext::ButtonStyle d;
        d.small = true;
        d.danger = true;
        if (ui.button("unfav" + id, {row.right() - bw - ui.s(12), row.center().y - ui.s(20), bw, ui.s(40)}, "Retirer des favoris", d)) setFavorite(id, false);
    }

    void drawCreator(const Json& c, const std::string& id, const Rect& row) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        if (ui.button("cr" + id, row, "")) g_.app.pushScene(makePlayerProfile(g_, id));
        float av = row.h - ui.s(24);
        ui_.drawAvatar(jstr(c, "avatar", "avatar_01"), id, {row.x + ui.s(12), row.y + ui.s(12), av, av});
        float tx = row.x + av + ui.s(30), room = row.right() - tx - ui.s(16);
        std::string name = jstr(c, "username");
        Vec2 ns = ui.label(name, {tx, row.y + ui.s(28)}, ui.fitFont(name, FontFace::Bold, 21, room * 0.6f), ui.theme().text, Align::Left, FontFace::Bold,
                           VAlign::Middle);
        float cw = ui.text().measure("CRÉATEUR", FontFace::Bold, ui.s(12)).x + ui.s(16);
        Rect chip{tx + ns.x + ui.s(12), row.y + ui.s(28) - ui.s(11), cw, ui.s(22)};
        art.panel(chip, ui.s(11), ui.theme().warm.withAlphaF(0.22f));
        ui.label("CRÉATEUR", chip.center(), 12, ui.theme().warm, Align::Center, FontFace::Bold, VAlign::Middle);
        if (jget<bool>(c, "following", false))
            ui.label("SUIVI", {row.right() - ui.s(16), row.y + ui.s(28)}, 15, ui.theme().success, Align::Right, FontFace::Bold, VAlign::Middle);
        std::string stats = plural(jget<int>(c, "levels", 0), "niveau publié", "niveaux publiés") + "  ·  " +
                            plural(jget<int>(c, "followers", 0), "abonné", "abonnés") + "  ·  " +
                            plural(jget<int>(c, "downloads", 0), "téléchargement", "téléchargements");
        ui.label(stats, {tx, row.y + ui.s(62)}, ui.fitFont(stats, FontFace::Body, 15, room), ui.theme().warm, Align::Left, FontFace::Body, VAlign::Middle);
        std::string last = "dernier niveau " + OnlineUi::ageOf(jstr(c, "last_published_at"));
        ui.label(last, {tx, row.y + ui.s(88)}, ui.fitFont(last, FontFace::Body, 14, room), ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
    }

    void drawStatus(const Rect& r) {
        UIContext& ui = g_.ui;
        if (status_.empty() || ui.time() - statusT_ > 8.0f) return;
        ui.labelWrapped(status_, {r.x, r.y}, r.w, 15, statusError_ ? ui.theme().danger : ui.theme().success);
    }

    void drawDetail() {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        art.panel(zoneD_, ui.s(14), Color{8, 13, 30, 225});
        art.rim(zoneD_, ui.s(14), ui.theme().border, ui.s(1.2f));
        ui.pushId("levels/detail");
        float x = zoneD_.x + ui.s(20), w = zoneD_.w - ui.s(40), y = zoneD_.y + ui.s(18);
        if (selected_.empty() || !detail_.contains("level")) {
            ui.label(selected_.empty() ? "Choisissez un niveau" : "Chargement…", {zoneD_.center().x, zoneD_.y + ui.s(60)}, 20, ui.theme().textDim,
                     Align::Center, FontFace::Bold, VAlign::Middle);
            ui.labelWrapped("Les niveaux sont créés par les joueurs dans l'ATELIER. Chacun a été terminé par son auteur avant d'être "
                            "publié. Les temps de chaque niveau sont classés après vérification de leur replay.",
                            {x, zoneD_.y + ui.s(100)}, w, 15, ui.theme().textDim);
            drawStatus({x, zoneD_.bottom() - ui.s(70), w, ui.s(60)});
            ui.popId();
            return;
        }
        const Json& l = detail_["level"];
        std::string id = jstr(l, "id");
        Rect th{x, y, w, w * 9.0f / 16.0f};
        art.panel(th, ui.s(8), Color{6, 9, 20, 255});
        if (TexturePtr t = thumbnail(id)) ui.r().drawTexture(*t, nullptr, th);
        y = th.bottom() + ui.s(12);
        std::string title = jstr(l, "title");
        bool extreme = jget<bool>(l, "extreme", false);
        {
            float tx = x;
            if (extreme) tx += ui.extremeBadge({x, y + ui.s(14)}, ui.s(30)) + ui.s(12);
            i18n::Verbatim playerWords;  // the author's title
            float tf = ui.fitFont(title, FontFace::Title, 24, x + w - tx, 0.7f);
            ui.label(ui.elide(title, FontFace::Title, tf, x + w - tx), {tx, y + ui.s(14)}, tf, ui.theme().text, Align::Left, FontFace::Title, VAlign::Middle);
        }
        y += ui.s(34);
        const Json& a = l.value("author", Json::object());
        bool mine = jstr(a, "id") == g_.online.playerId();
        {
            // The author's name opens the creator's profile.
            std::string who = "par " + jstr(a, "username") + (mine ? " (vous)" : "");
            UIContext::ButtonStyle as;
            as.small = true;
            as.fontSize = 15;
            float aw = std::min(w * 0.55f, ui.text().measure(who, FontFace::Bold, ui.s(15)).x + ui.s(24));
            if (ui.button("author", {x, y, aw, ui.s(30)}, who, as) && !jstr(a, "id").empty()) g_.app.pushScene(makePlayerProfile(g_, jstr(a, "id")));
            std::string info = "version " + std::to_string(jget<int>(l, "version", 1)) + "  ·  " + std::to_string(jget<int>(l, "downloads", 0)) +
                               " téléch.  ·  " + plural(jget<int>(l, "completions", 0), "fin", "fins");
            float room = w - aw - ui.s(12);
            ui.label(info, {x + aw + ui.s(12), y + ui.s(15)}, ui.fitFont(info, FontFace::Body, 14, room), ui.theme().textDim, Align::Left, FontFace::Body,
                     VAlign::Middle);
        }
        y += ui.s(38);
        std::string desc = jstr(l, "description");
        if (!desc.empty()) {
            i18n::Verbatim playerWords;  // the author's description
            Vec2 sz = ui.labelWrapped(desc, {x, y}, w, 15, ui.theme().text);
            y += std::min(sz.y, ui.s(80)) + ui.s(8);
        }
        // EXTRÊME: one life, published without verification; its race decides who verifies it.
        if (extreme) {
            const Json& vf = l.value("verified", Json());
            std::string state;
            Color sc = ui.theme().warm;
            if (vf.is_object()) {
                state = "Vérifié par " + (jstr(vf, "player").empty() ? std::string("un joueur") : jstr(vf, "player"));
                if (std::string at = jstr(vf, "at"); at.size() >= 10) state += " le " + at.substr(8, 2) + "/" + at.substr(5, 2) + "/" + at.substr(0, 4);
            } else {
                sc = Color{255, 140, 60, 255};
                state = "Pas encore vérifié : une seule vie, le premier à finir le vérifie";
                if (l.contains("race_best") && l["race_best"].is_number()) state += " (meilleure progression " + decimal(l["race_best"].get<double>()) + " %)";
            }
            ui.label(state, {x, y + ui.s(10)}, ui.fitFont(state, FontFace::Bold, 15, w), sc, Align::Left, FontFace::Bold, VAlign::Middle);
            y += ui.s(28);
        }
        // Play
        int ver = 0;
        bool verified = false;
        std::string local = installedId(id, &ver, &verified);
        int current = jget<int>(l, "version", 1);
        UIContext::ButtonStyle p;
        p.primary = true;
        p.enabled = !working_;
        std::string playLabel = local.empty() ? "Télécharger et jouer" : (ver == current ? "Jouer" : "Mettre à jour et jouer (v" + std::to_string(current) + ")");
        // Every button of the card: one font and one size, the largest at which each label
        // fits whole in its button (2.32.2).
        const bool fav = jget<bool>(l, "my_favorite", false);
        const int favs = jget<int>(l, "favorites", 0), coms = jget<int>(l, "comments", 0);
        const float half = (w - ui.s(10)) * 0.5f;
        const std::string favLabel = (fav ? "Dans vos favoris (" : "Ajouter aux favoris (") + std::to_string(favs) + ")";
        const std::string comLabel = "Commentaires (" + std::to_string(coms) + ")";
        float cardFont = 20.0f;
        {
            std::vector<std::pair<std::string, float>> all = {{working_ ? "Téléchargement…" : playLabel, w}, {"Course contre un fantôme…", w},
                                                              {"Touches des pouvoirs…", w}, {favLabel, half}, {comLabel, half}};
            all.push_back({"Jouer en coop…", half});  // 2.121: every level
            if (extreme) all.push_back({"Course à la vérification", half});
            for (const auto& [label, bw] : all) cardFont = std::min(cardFont, ui.fitFont(label, FontFace::Bold, 20.0f, bw - ui.s(24), 0.55f));
        }
        p.fontSize = cardFont;
        if (ui.button("play", {x, y, w, ui.s(48)}, working_ ? "Téléchargement…" : playLabel, p)) {
            ghostAfterInstall_ = false;
            coopAfterInstall_ = false;
            if (!local.empty() && ver == current) play(local);
            else downloadAndPlay(l);
        }
        y += ui.s(58);
        {
            // Ghost Racing: the world record, friends' records, mine (installed first if needed).
            UIContext::ButtonStyle gs;
            gs.small = true;
            gs.fontSize = cardFont;
            gs.enabled = !working_;
            if (ui.button("ghosts", {x, y, w, ui.s(42)}, "Course contre un fantôme…", gs)) {
                if (!local.empty() && ver == current) {
                    GhostSetupRequest q;
                    q.fromOnline = true;
                    g_.app.pushScene(makeGhostSetup(g_, local, q));
                } else {
                    ghostAfterInstall_ = true;
                    coopAfterInstall_ = false;
                    downloadAndPlay(l);
                }
            }
            y += ui.s(52);
        }
        if (!local.empty() && ver == current) {
            // The keys of its powers (2.31), for this player, before playing (installed only).
            if (keysLevelId_ != local) {
                keysLevelId_ = local;
                keysLevel_ = g_.content.loadLevel(local);
                if (keysLevel_ && levelKeyPowers(*keysLevel_, g_.content).empty()) keysLevel_.reset();
            }
            if (keysLevel_) {
                UIContext::ButtonStyle ks;
                ks.small = true;
                ks.enabled = !working_;
                const std::string label = "Touches des pouvoirs…";
                ks.fontSize = cardFont;
                bool openKeys = ui.button("powerkeys", {x, y, w, ui.s(42)}, label, ks);
                ui.newBadge("powerkeys", {x, y, w, ui.s(42)}, "pause.level_keys");  // « NOUVEAU » (2.31)
                if (openKeys && ks.enabled) g_.app.pushScene(makeLevelPowerKeys(g_, *keysLevel_));
                y += ui.s(52);
            }
        }
        {
            // 2.63.5: the level in co-op (the lobby, on this version: downloaded first if needed),
            // its race (Solo), and its Duo and Trio boards' best teams (each opens its board).
            // 2.121: every level; one that is not EXTRÊME has no race, its Duo and Trio are by time.
            UIContext::ButtonStyle cs;
            cs.small = true;
            cs.fontSize = cardFont;
            cs.enabled = !working_;
            const Rect coopR{x, y, extreme ? half : w, ui.s(42)};
            if (ui.button("coop", coopR, "Jouer en coop…", cs)) {
                ghostAfterInstall_ = false;
                if (!local.empty() && ver == current && verified) {
                    openCoop(local);
                } else {
                    coopAfterInstall_ = true;
                    downloadAndPlay(l);
                }
            }
            ui.newBadge("coop", coopR, "online.levels.coop");  // « NOUVEAU » (2.63.5)
            UIContext::ButtonStyle rs;
            rs.small = true;
            rs.fontSize = cardFont;
            if (extreme && ui.button("race", {x + half + ui.s(10), y, half, ui.s(42)}, "Course à la vérification", rs))
                g_.app.pushScene(makeRaceBoard(g_, "community", id, current));
            y += ui.s(52);
            for (int size = 2; size <= 3; ++size) {
                const std::string t = coopBest(size);
                UIContext::ButtonStyle bs;
                bs.small = true;
                bs.fontSize = std::min(cardFont, 16.0f);
                const Rect br{x + (size - 2) * (half + ui.s(10)), y, half, ui.s(36)};
                if (ui.button(size == 2 ? "duo" : "trio", br, ui.elide(t, FontFace::Bold, bs.fontSize, br.w - ui.s(28)), bs)) {
                    if (extreme) g_.app.pushScene(makeRaceBoard(g_, "community", id, current, {}, size));
                    else {
                        coopboard::Ref ref = coopRef(id, current, false, size);
                        ref.title = title;
                        g_.app.pushScene(makeCoopTimeBoard(g_, ref));  // 2.121: by time
                    }
                }
            }
            y += ui.s(46);
        }
        // Favorites and comments.
        {
            UIContext::ButtonStyle fs;
            fs.small = true;
            fs.fontSize = cardFont;
            fs.selected = fav;
            fs.primary = fav;
            if (ui.button("favorite", {x, y, half, ui.s(42)}, favLabel, fs))
                setFavorite(id, !fav);
            UIContext::ButtonStyle cs;
            cs.small = true;
            cs.fontSize = cardFont;
            cs.selected = comments_.isOpen() && comments_.levelId() == id;
            if (ui.button("comments", {x + half + ui.s(10), y, half, ui.s(42)}, comLabel, cs)) {
                if (cs.selected) comments_.close();
                else comments_.open(id, title);
            }
            y += ui.s(52);
        }
        // Rating
        if (!mine) {
            int myStars = l.contains("my_rating") && l["my_rating"].is_number() ? l["my_rating"].get<int>() : 0;
            ui.label("Votre note", {x, y + ui.s(18)}, 15, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
            for (int s = 1; s <= 5; ++s) {
                UIContext::ButtonStyle st;
                st.small = true;
                st.selected = s <= myStars;
                if (ui.button("star" + std::to_string(s), {x + ui.s(110) + (s - 1) * ui.s(50), y, ui.s(44), ui.s(38)}, std::to_string(s), st)) {
                    g_.online.send("POST", "/api/v1/community/levels/" + id + "/rate", {{"stars", s}}, OnlineService::guard(life_, [this, id](const ApiResult& r) {
                        say(r.ok ? "Merci pour votre note." : r.message, !r.ok);
                        if (r.ok) {
                            g_.achievements.stats().insert("rated_levels", id);
                            g_.checkAchievements();
                            g_.achievements.save();
                            openLevel(id);
                        }
                    }));
                }
            }
            ui.label("/ 5", {x + ui.s(110) + 5 * ui.s(50) + ui.s(4), y + ui.s(19)}, 15, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
            y += ui.s(46);
            UIContext::ButtonStyle d;
            d.small = true;
            d.danger = true;
            d.fontSize = std::min(cardFont, ui.fitFont("Signaler", FontFace::Bold, 20.0f, ui.s(160) - ui.s(24), 0.55f));
            if (ui.button("report", {x, y, ui.s(160), ui.s(36)}, "Signaler", d)) {
                confirmReport_ = true;
                reportReason_ = 0;
            }
            y += ui.s(48);
        } else {
            UIContext::ButtonStyle d;
            d.small = true;
            d.danger = true;
            if (ui.button("remove", {x, y, w, ui.s(40)}, confirmRemove_ ? "Confirmer : retirer ce niveau des NIVEAUX EN LIGNE" : "Retirer de la publication", d)) {
                if (!confirmRemove_) confirmRemove_ = true;
                else {
                    confirmRemove_ = false;
                    g_.online.send("DELETE", "/api/v1/community/levels/" + id, Json(), OnlineService::guard(life_, [this](const ApiResult& r) {
                        say(r.ok ? "Niveau retiré." : r.message, !r.ok);
                        if (r.ok) {
                            selected_.clear();
                            load(false);
                        }
                    }));
                }
            }
            y += ui.s(50);
        }
        // Leaderboard of the current version
        const Json& b = detail_.value("leaderboard", Json::object());
        ui.label("Classement (version " + std::to_string(jget<int>(b, "version", current)) + ")", {x, y + ui.s(10)}, 16, ui.theme().accent, Align::Left,
                 FontFace::Bold, VAlign::Middle);
        y += ui.s(26);
        ui.labelWrapped("Temps comptés après vérification du replay (structure, version, durée, trajectoire), non re-simulés.", {x, y}, w, 12,
                        ui.theme().textDim);
        y += ui.s(30);
        Json entries = b.value("entries", Json::array());
        Rect list{x, y, w, zoneD_.bottom() - y - ui.s(76)};
        if (entries.empty()) {
            ui.label("Pas encore de temps classé : à vous !", {x, y + ui.s(14)}, 15, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
        } else {
            ui.beginScroll("board", list, static_cast<float>(entries.size()) * ui.s(34));
            float ey = list.y - ui.scrollOffset();
            for (const auto& e : entries) {
                bool me = jget<bool>(e, "me", false);
                ui.label("#" + std::to_string(jget<int>(e, "rank", 0)), {x, ey + ui.s(15)}, 15, me ? ui.theme().accent : ui.theme().textDim, Align::Left,
                         FontFace::Bold, VAlign::Middle);
                // The replay of each ranked time (2.32.2), left of the time; 2.45: its download
                // (kept on this computer) left of it. The name takes what they leave.
                const std::string tt = timeText(jget<int64_t>(e, "time_ms", 0));
                float tw = ui.text().measure(tt, FontFace::Bold, ui.s(15)).x;
                const std::string rid = jstr(e, "record_id");
                const std::string who = jstr(e["player"], "username");
                float nameRight = x + w - ui.s(12) - tw - ui.s(12);
                if (!rid.empty()) {
                    Rect vb{x + w - ui.s(12) - tw - ui.s(12) - ui.s(36), ey + ui.s(3), ui.s(36), ui.s(24)};
                    UIContext::ButtonStyle vst;
                    vst.small = true;
                    vst.enabled = fetchingReplay_.empty();
                    if (ui.button("rep/" + rid, vb, "", vst)) watchCommunityReplay(rid, who);
                    Vec2 c = vb.center();
                    Color tc = vst.enabled ? ui.theme().accent : ui.theme().textDim;
                    lineicon::draw(ui, "play", Rect::fromCenter(c, {ui.s(24), ui.s(24)}), tc);
                    Rect db{vb.x - ui.s(6) - ui.s(36), vb.y, ui.s(36), ui.s(24)};
                    ReplayDownloadUi::icon(g_, "dl/" + rid, db,
                                           ReplayDownloadUi::request("community", rid, "/api/v1/community/records/" + rid + "/replay", who, who, local, title,
                                                                     "Niveau de la communauté · version " + std::to_string(jget<int>(b, "version", current)),
                                                                     jget<int64_t>(e, "time_ms", 0), jstr(e, "achieved_at", jstr(e, "created_at"))));
                    nameRight = db.x - ui.s(8);
                }
                {
                    i18n::Verbatim verbatim;  // a pseudonym
                    const float room = nameRight - (x + ui.s(54));
                    if (room > ui.s(20))
                        ui.label(ui.elide(who, FontFace::Body, 15, room), {x + ui.s(54), ey + ui.s(15)}, 15, me ? ui.theme().accent : ui.theme().text,
                                 Align::Left, FontFace::Body, VAlign::Middle);
                }
                ui.label(tt, {x + w - ui.s(12), ey + ui.s(15)}, 15, ui.theme().text, Align::Right, FontFace::Bold, VAlign::Middle);
                ey += ui.s(34);
            }
            ui.endScroll();
        }
        if (b.contains("me") && b["me"].is_object())
            ui.label("Votre meilleur : rang " + std::to_string(jget<int>(b["me"], "rank", 0)) + " · " + timeText(jget<int64_t>(b["me"], "time_ms", 0)),
                     {x, zoneD_.bottom() - ui.s(64)}, 15, ui.theme().accent, Align::Left, FontFace::Bold, VAlign::Middle);
        drawStatus({x, zoneD_.bottom() - ui.s(46), w, ui.s(40)});
        ui.popId();
    }

    /// Downloads a ranked time's replay (public once checked), then plays it.
    void watchCommunityReplay(const std::string& recordId, const std::string& who) {
        // 2.45: downloaded on this computer, it plays from its copy (no network needed).
        if (auto rep = ReplayDownloadUi::localCopy(g_, ReplayLibrary::makeId("community", recordId))) {
            g_.app.pushScene(makeLocalReplayViewer(g_, std::move(*rep), "Replay de " + who));
            return;
        }
        fetchingReplay_ = recordId;
        say("Téléchargement du replay…", false);
        g_.online.getBinary(
            "/api/v1/community/records/" + recordId + "/replay",
            [this, who, alive = std::weak_ptr<int>(life_)](const HttpResponse& r) {
                if (alive.expired()) return;
                fetchingReplay_.clear();
                if (r.status != 200 || r.body.empty())
                    return say(r.networkFailure() ? std::string("Connexion impossible : replay indisponible pour l'instant.")
                                                  : "Replay indisponible (" + std::to_string(r.status) + ").",
                               true);
                std::string err;
                auto rep = ReplayData::decode(std::vector<uint8_t>(r.body.begin(), r.body.end()), &err);
                if (!rep) return say("Replay illisible : " + err, true);
                say("", false);
                g_.app.pushScene(makeLocalReplayViewer(g_, std::move(*rep), "Replay de " + who));
            },
            16u << 20);
    }

    void drawReport() {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        ui.dim(Color{2, 4, 12, 170});
        Rect box{ui.screenW() * 0.5f - ui.s(320), ui.screenH() * 0.5f - ui.s(150), ui.s(640), ui.s(300)};
        art.panel(box, ui.s(18), Color{9, 14, 32, 250});
        art.rim(box, ui.s(18), ui.theme().accent.withAlphaF(0.55f), ui.s(1.5f));
        ui.pushId("levels/report");
        ui.labelWrapped("Signaler ce niveau aux modérateurs ? Après plusieurs signalements, il est masqué en attendant leur décision.",
                        {box.x + ui.s(30), box.y + ui.s(30)}, box.w - ui.s(60), 17, ui.theme().text);
        static const std::vector<std::string> reasons = {"Contenu inapproprié", "Niveau impossible ou cassé", "Plagiat", "Autre"};
        ui.cycle("reason", {box.x + ui.s(30), box.y + ui.s(120), box.w - ui.s(60), ui.s(42)}, "Motif", reportReason_, reasons);
        UIContext::ButtonStyle d;
        d.danger = true;
        if (ui.button("ok", {box.x + ui.s(30), box.bottom() - ui.s(70), ui.s(240), ui.s(46)}, "Signaler", d)) {
            confirmReport_ = false;
            std::string id = selected_;
            g_.online.send("POST", "/api/v1/community/levels/" + id + "/report", {{"reason", reasons[static_cast<size_t>(reportReason_)]}},
                           OnlineService::guard(life_, [this](const ApiResult& r) { say(r.ok ? "Niveau signalé. Merci." : r.message, !r.ok); }));
        } else if (ui.button("cancel", {box.right() - ui.s(210), box.bottom() - ui.s(70), ui.s(180), ui.s(46)}, "Annuler") || ui.backPressed()) {
            confirmReport_ = false;
        }
        ui.popId();
    }

    GameServices& g_;
    OnlineUi ui_;
    CommentsPanel comments_;
    MenuBackground bg_;
    std::string fetchingReplay_;  // record whose replay is downloading
    std::shared_ptr<int> life_ = std::make_shared<int>(0);
    /// 2.175: « Ouvrir mon compte sur le site » (AdminSiteLink for every player: the community site).
    AdminSiteLink site_{g_, [this](const std::string& m, bool e) { say(m, e); }, nullptr, true};
    std::string wanted_;
    bool accountAsked_ = false;
    Rect header_, zoneA_, zoneL_, zoneD_;
    int tab_ = 0;
    int favSort_ = 0, favFilter_ = 0;
    bool searchCreators_ = false;
    std::string query_;
    float searchDirty_ = 0.0f;
    Json levels_ = Json::array();
    int nextOffset_ = -1;
    bool busy_ = false, loaded_ = false, fromCache_ = false;
    int generation_ = 0;
    std::string selected_;
    Json detail_ = Json::object();
    std::map<std::string, TexturePtr> thumbs_;
    bool working_ = false, autoPlay_ = false;
    bool ghostAfterInstall_ = false;
    bool coopAfterInstall_ = false;  // 2.63.5: « Jouer en coop » after the download
    Json coopBoards_[2];             // 2.63.5: the Duo and Trio boards of the level shown
    bool coopExtreme_ = false;       // 2.121: by progression (EXTRÊME) or by time
    std::string keysLevelId_;               // the installed level whose power keys can be set (2.31)
    std::optional<LevelData> keysLevel_;    // loaded once; empty when none of its powers has a key  // « Course contre un fantôme » on a level to install first
    bool confirmReport_ = false, confirmRemove_ = false;
    int reportReason_ = 0;
    std::string status_;
    bool statusError_ = false;
    float statusT_ = 0.0f;
};

}  // namespace

std::unique_ptr<Scene> makeOnlineLevels(GameServices& g, const std::string& communityId) {
    return std::make_unique<OnlineLevelsScene>(g, communityId);
}

}  // namespace cosmic
