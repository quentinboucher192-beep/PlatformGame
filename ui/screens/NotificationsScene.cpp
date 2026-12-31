// Notifications of the main menu: new campaign levels, powers, monsters and bosses, campaign
// levels modified (records dropped), the version installed and newer installers to download;
// and, in a second tab, the Cosmic Online notification centre (creators followed, favorites
// updated, comments, reactions, followers), read from the server: mark read, delete, filter,
// and categories the player can turn off.

#include <algorithm>
#include <functional>
#include <cmath>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>

#include "engine/core/FileUtil.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/Paths.h"
#include "engine/core/UrlOpener.h"
#include "game/GameServices.h"
#include "game/online/Raids.h"
#include "packaging/Sha256.h"
#include "ui/widgets/CosmicFrame.h"
#include "ui/online/OnlineWidgets.h"
#include "ui/screens/MenuBackground.h"
#include "game/online/Raids.h"
#include "ui/screens/AsterionFilm.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/OnlineMigration.h"

namespace cosmic {

namespace {

struct KindStyle {
    const char* glyph;
    Color color;
    const char* name;
};

KindStyle styleOf(const std::string& kind) {
    if (kind == "level") return {"N", {57, 240, 216, 255}, "Nouveau niveau"};
    if (kind == "level_changed") return {"M", {255, 179, 71, 255}, "Niveau modifié"};
    if (kind == "record") return {"R", {255, 77, 109, 255}, "Record"};
    if (kind == "power") return {"P", {176, 76, 255, 255}, "Pouvoir"};
    if (kind == "enemy") return {"E", {255, 138, 92, 255}, "Monstre"};
    if (kind == "boss") return {"B", {255, 217, 138, 255}, "Boss"};
    if (kind == "update") return {"", {120, 230, 140, 255}, "Mise à jour"};
    if (kind == "rules") return {"!", {255, 217, 138, 255}, "Règles"};  // 2.112: new rules of the simulation
    return {"i", {127, 184, 255, 255}, "Version"};
}

/// Cosmic Online notification kinds (server NOTIFICATION_KINDS).
struct OnlineKind {
    const char* kind;
    const char* glyph;
    Color color;
    const char* name;      // on the card
    const char* setting;   // in the settings
};
const std::vector<OnlineKind>& onlineKinds() {
    static const std::vector<OnlineKind> k = {
        {"new_level", "N", {57, 240, 216, 255}, "Créateur suivi", "Nouveau niveau d'un créateur que je suis"},
        {"level_update", "M", {255, 179, 71, 255}, "Favori mis à jour", "Nouvelle version d'un de mes favoris"},
        {"comment_reply", "R", {127, 184, 255, 255}, "Réponse", "Réponse à un de mes commentaires"},
        {"comment_reaction", "J", {255, 120, 170, 255}, "Réaction", "Réaction à un de mes commentaires"},
        {"level_comment", "C", {150, 170, 255, 255}, "Commentaire", "Commentaire sur un de mes niveaux"},
        {"new_follower", "A", {120, 230, 140, 255}, "Abonné", "Nouvel abonné"},
        {"project_invite", "P", {176, 76, 255, 255}, "Projet", "Invitation à un projet"},
        {"project_role", "P", {176, 76, 255, 255}, "Projet", "Changement de mon rôle dans un projet"},
        {"project_version", "V", {176, 76, 255, 255}, "Version", "Nouvelle version nommée d'un projet"},
        {"project_mention", "@", {176, 76, 255, 255}, "Projet", "Mention dans un projet"},
        {"project_reply", "R", {176, 76, 255, 255}, "Projet", "Réponse à mes messages d'un projet"},
        {"project_removed", "P", {255, 120, 120, 255}, "Projet", "Retrait d'un projet"},
        {"race_verified", "X", {255, 140, 60, 255}, "EXTRÊME", "Vérification d'un niveau EXTRÊME que j'ai tenté"},
        {"run_comment", "C", {150, 170, 255, 255}, "Commentaire", "Commentaire sur une de mes courses"},
        {"record_beaten", "R", {255, 214, 90, 255}, "Record battu", "Mon record mondial battu par un autre joueur"},
        {"challenge_featured", "D", {255, 204, 84, 255}, "Défi du jour", "Mon niveau choisi comme défi du jour"},
        {"challenge_reward", "T", {255, 214, 90, 255}, "Récompense de défi", "Récompense gagnée à un défi"},
        {"security", "!", {255, 138, 61, 255}, "Sécurité", "Mon compte et son ordinateur (connexion refusée ailleurs…)"},
        {"clan", "K", {166, 107, 255, 255}, "Clan", "Mon clan (invitation, candidature à traiter, exclusion, rôle de chef)"},
        {"raid", "R", {255, 138, 76, 255}, "Raid", "Raids de clan (événements, rappels, inscriptions, invitations)"},
        {"gift", "G", {255, 205, 110, 255}, "Cadeau", "Cadeau reçu d'un administrateur (COSMIC ONLINE › CADEAUX)"},
    };
    return k;
}
const OnlineKind& onlineKind(const std::string& kind) {
    for (const auto& k : onlineKinds())
        if (kind == k.kind) return k;
    return onlineKinds().front();
}
const char* kOnlineFilters[] = {"all", "unread", "creators", "comments", "projects"};

std::string sizeText(int64_t bytes) {
    if (bytes <= 0) return "";
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.0f Mo", static_cast<double>(bytes) / (1024.0 * 1024.0));
    return buf;
}

class NotificationsScene : public Scene {
public:
    // 2.149: a « moment sûr » for the modal « Nouvelles textures » (assetovr::safeScreens).
    const char* safeMomentName() const override { return "notifications"; }
    explicit NotificationsScene(GameServices& g, int tab) : g_(g), ui_(g), tab_(tab) {}

    void onEnter() override {
        g_.ui.setFocus("news/back");
        if (g_.online.usable()) g_.checkForUpdate();
        // 2.80: an administrator's invitations to a test of a raid, read now (the strip at the top answers them).
        if (g_.online.loggedIn())
            g_.online.get("/api/v1/raid-tests/invitations", OnlineService::guard(life_, [this](const ApiResult& r) {
                              if (r.ok && !r.fromCache) g_.online.noteTestInvitations(jfield(r.data, "invitations", Json::array()));
                          }),
                          false);
        if (tab_ == 1) loadOnline(false);
        if (g_.onlineOpen == "notif-settings") {  // automated screenshots
            g_.onlineOpen.clear();
            settingsOpen_ = true;
            loadSettings();
        }
    }
    void onResume() override {
        if (tab_ == 1) loadOnline(false);
    }
    void onExit() override { g_.news.markAllRead(); }
    void update(float dt) override {
        t_ += dt;
        bg_.update(dt);
        // « Ouvrir le dossier » of an installer: the file manager answered (started off the main thread).
        if (std::optional<bool> opened = folderOpener_.poll()) folderNote_ = *opened ? std::string() : "Le dossier ne s'ouvre pas sur cet ordinateur.";
    }

    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        HudArt art(ui.r(), ui.app().resources());
        bg_.render(g_, 0.55f);
        float W = std::min(ui.screenW() - ui.s(120), ui.s(1240));
        float x0 = (ui.screenW() - W) * 0.5f;
        float y = ui.s(48);
        cframe::title(ui, "NOTIFICATIONS", {x0, y + ui.s(26)}, 44, Align::Left, VAlign::Middle, W - ui.s(280) - ui.s(196) - ui.s(20));
        ui.pushId("news");
        const bool top = g_.app.topScene() == this;
        ui.inputEnabled = top;
        UIContext::ButtonStyle st;
        st.small = true;
        st.enabled = tab_ == 0 ? g_.news.unread() > 0 : g_.online.unreadNotifications() > 0;
        float bw = ui.s(280);
        if (cframe::button(ui, "readall", {x0 + W - bw - ui.s(196), y, bw, ui.s(52)}, "Tout marquer comme lu", st)) {
            if (tab_ == 0) g_.news.markAllRead();
            else readAll();
        }
        if (cframe::back(ui, "back", {x0 + W - ui.s(180), y, ui.s(180), ui.s(52)}) || ui.backPressed()) {
            g_.app.switchScene(makeMainMenu(g_), 0.3f);
            ui.inputEnabled = true;
            ui.popId();
            ui.end();
            return;
        }
        y += ui.s(72);
        if (const Json& tests = g_.online.testInvitations(); g_.online.loggedIn() && tests.is_array() && !tests.empty()) {
            // 2.80: an administrator invites this player to a test of a raid (3 minutes to answer): the window that answers.
            // 0305: the raid named (Asterion or L'Horloger), as the server says it.
            int n = 0;
            bool horloger = false;
            for (const Json& x : tests)
                if (jstr(x, "status") != "accepted" && ++n == 1) horloger = raids::horlogerTest(x);
            if (n == 0) horloger = raids::horlogerTest(tests.front());
            const std::string t = n > 1    ? std::to_string(n) + " invitations à un test de raid : répondre"
                                  : n == 1 ? std::string(horloger ? "Un administrateur vous invite à un test de L'Horloger : répondre"
                                                                  : "Un administrateur vous invite à un test d'Asterion : répondre")
                                           : std::string(horloger ? "Revenir dans le test de L'Horloger que vous avez accepté"
                                                                  : "Revenir dans le test d'Asterion que vous avez accepté");
            UIContext::ButtonStyle is;
            is.primary = true;
            is.fontSize = ui.fitFont(t, FontFace::Bold, 22, std::min(W, ui.s(900)) - ui.s(24));
            if (cframe::button(ui, "raidtest", {x0, y, std::min(W, ui.s(900)), ui.s(50)}, t, is)) g_.app.pushScene(makeRaidTestInvites(g_));
            y += ui.s(64);
        }
        {
            int localN = g_.news.unread(), onlineN = g_.online.loggedIn() ? g_.online.unreadNotifications() : 0;
            int tab = tab_;
            cframe::tabs(ui, "source", {x0, y, std::min(W, ui.s(720)), ui.s(46)},
                    {"Nouveautés du jeu" + (localN > 0 ? " (" + std::to_string(localN) + ")" : std::string()),
                     "Cosmic Online" + (onlineN > 0 ? " (" + std::to_string(onlineN) + ")" : std::string())},
                    tab);
            if (tab != tab_) {
                tab_ = tab;
                if (tab_ == 1) loadOnline(false);
            }
            y += ui.s(62);
        }
        if (tab_ == 1) {
            drawOnline(x0, y, W);
            ui.inputEnabled = true;
            ui.popId();
            if (top) ui.end();
            return;
        }
        const auto& items = g_.news.items();
        if (items.empty()) {
            ui.labelWrapped(g_.news.scanned() ? "Rien de nouveau pour l'instant. Les nouveaux niveaux, pouvoirs, monstres et boss, les records "
                                                "à refaire après une modification et les nouvelles versions du jeu apparaîtront ici."
                                              : "Recherche des nouveautés…",
                            {x0, y}, W, 22, ui.theme().textDim);
            ui.inputEnabled = true;
            ui.popId();
            if (top) ui.end();
            return;
        }
        // Card heights from the wrapped text (nothing overlaps).
        float textW = W - ui.s(120) - ui.s(300);
        std::vector<float> heights;
        float total = 0.0f;
        // 2.76.2: a text the server already gave in English (an installer's notes) is shown as given.
        const bool english = i18n::language() == Language::English;
        auto body = [english](const NewsCenter::Item& it) -> const std::string& { return english && !it.textEn.empty() ? it.textEn : it.text; };
        for (const auto& it : items) {
            float th = 0.0f;
            {
                i18n::Verbatim given(english && !it.textEn.empty());
                th = it.text.empty() ? 0.0f : ui.text().measureWrapped(body(it), FontFace::Body, ui.s(18), textW).y;
            }
            float h = std::max(ui.s(100), ui.s(70) + th + ui.s(22));
            // Its buttons and its note inside the card (the game's own texts: translated, as drawn).
            if (it.kind == "update") h = std::max(h, updateCardHeight(it));
            heights.push_back(h);
            total += h + ui.s(12);
        }
        Rect view{x0, y, W, ui.screenH() - y - ui.s(40)};
        ui.beginScroll("list", view, total);
        float cy = view.y - ui.scrollOffset();
        for (size_t i = 0; i < items.size(); ++i) {
            const auto& it = items[i];
            Rect card{x0, cy, W - ui.s(14), heights[i]};
            cy += heights[i] + ui.s(12);
            if (card.bottom() < view.y || card.y > view.bottom()) continue;
            KindStyle k = styleOf(it.kind);
            cframe::panel(ui, card, !it.read, 12);
            if (!it.read) art.panel({card.x, card.y + ui.s(10), ui.s(4), card.h - ui.s(20)}, ui.s(2), k.color);
            Vec2 ic{card.x + ui.s(52), card.y + ui.s(48)};
            ui.r().drawGlow(ic, ui.s(40), k.color.withAlpha(it.read ? 40 : 90));
            art.dot(ic, ui.s(26), Color{8, 12, 26, 255});
            art.ring(ic, ui.s(26), ui.s(2.5f), k.color);
            if (k.glyph[0]) {
                ui.label(k.glyph, ic, 24, k.color, Align::Center, FontFace::Bold, VAlign::Middle);
            } else {  // download arrow
                art.line(ic + Vec2{0, -ui.s(11)}, ic + Vec2{0, ui.s(4)}, ui.s(3.5f), k.color);
                art.spike(ic + Vec2{0, ui.s(1)}, ic + Vec2{0, ui.s(11)}, ui.s(18), k.color);
                art.flat({ic.x - ui.s(11), ic.y + ui.s(13), ui.s(22), ui.s(3)}, 0.0f, k.color);
            }
            float tx = card.x + ui.s(100);
            float titleRoom = card.right() - tx - ui.s(320);
            ui.label(it.title, {tx, card.y + ui.s(16)}, ui.fitFont(it.title, FontFace::Bold, 22, titleRoom), ui.theme().text, Align::Left,
                     FontFace::Bold);
            ui.label(std::string(k.name) + "  ·  " + it.date, {tx, card.y + ui.s(46)}, 15, k.color.withAlpha(200));
            if (!it.text.empty()) {
                i18n::Verbatim given(english && !it.textEn.empty());
                ui.labelWrapped(body(it), {tx, card.y + ui.s(70)}, textW, 18, ui.theme().textDim);
            }
            actions(it, card);
        }
        ui.endScroll();
        ui.inputEnabled = true;
        ui.popId();
        if (top) ui.end();
    }

private:
    // ------------------------------------------------------- Cosmic Online
    void loadOnline(bool more) {
        if (!g_.online.loggedIn()) return;
        std::string path = std::string("/api/v1/notifications?limit=30&filter=") + kOnlineFilters[filter_];
        if (more && nextOffset_ > 0) path += "&offset=" + std::to_string(nextOffset_);
        busy_ = true;
        int gen = ++generation_;
        g_.online.get(
            path, OnlineService::guard(life_, [this, more, gen](const ApiResult& r) {
                if (gen != generation_) return;
                busy_ = false;
                loaded_ = true;
                if (!r.ok) return say(r.message, true);
                Json list = jfield(r.data, "notifications", Json::array());
                // §52: an event deleted before its start says when it was to start, at this computer's time.
                for (Json& n : list)
                    if (n.is_object()) n["text"] = raids::notificationText(n);
                if (more)
                    for (auto& n : list) online_.push_back(n);
                else
                    online_ = list;
                g_.online.noteNotificationsUnread(jget<int>(r.data, "unread", 0));
                nextOffset_ = r.meta.is_object() && r.meta.contains("next_offset") && r.meta["next_offset"].is_number() ? r.meta["next_offset"].get<int>() : -1;
            }),
            false);
    }

    void loadSettings() {
        g_.online.get("/api/v1/notifications/settings", OnlineService::guard(life_, [this](const ApiResult& r) {
                          if (!r.ok) return say(r.message, true);
                          settings_ = jfield(r.data, "settings", Json::object());
                      }),
                      false);
    }

    void say(const std::string& m, bool error) {
        status_ = m;
        statusError_ = error;
        statusT_ = g_.ui.time();
    }

    void readAll() {
        g_.online.send("POST", "/api/v1/notifications/read-all", Json(), OnlineService::guard(life_, [this](const ApiResult& r) {
                           if (!r.ok) return say(r.message, true);
                           g_.online.noteNotificationsUnread(0);
                           loadOnline(false);
                       }));
    }

    void markRead(const std::string& id, std::function<void()> then = {}) {
        g_.online.send("POST", "/api/v1/notifications/" + id + "/read", Json(), OnlineService::guard(life_, [this, then](const ApiResult& r) {
                           if (!r.ok) return say(r.message, true);
                           if (then) then();
                           else loadOnline(false);
                       }));
    }

    static std::string securityReason(const Json& n) { return n.contains("data") && n["data"].is_object() ? jstr(n["data"], "reason") : std::string(); }

    /// 2.50: the progression migrated here, read again from the server (restored meanwhile?).
    void openRestore() {
        g_.migration.refreshRestore(g_.online, [this, life = std::weak_ptr<int>(life_)] {
            if (life.expired()) return;
            const Json& restore = g_.migration.pendingRestore();
            if (restore.is_object()) g_.app.pushScene(makeProgressRestore(g_, restore));
            else say("Aucune progression n'attend plus d'être restaurée sur ce compte.", false);
        });
    }

    /// Where a notification leads (nothing for kinds that have no screen yet).
    std::string openLabel(const Json& n) const {
        std::string kind = jstr(n, "kind");
        if ((kind == "new_level" || kind == "level_update") && !jstr(n, "level_id").empty()) return "Voir le niveau";
        if ((kind == "comment_reply" || kind == "comment_reaction" || kind == "level_comment" || kind == "run_comment") && !jstr(n, "level_id").empty())
            return "Voir les commentaires";
        if (kind == "new_follower" && n.contains("actor") && n["actor"].is_object()) return "Voir le profil";
        if (kind == "project_invite") return "Voir l'invitation";
        if ((kind == "project_role" || kind == "project_version" || kind == "project_mention" || kind == "project_reply") && n.contains("data") &&
            !jstr(n["data"], "project_id").empty())
            return "Voir le projet";
        if (kind == "project_removed") return "Mes projets";
        if (kind == "race_verified" && (!jstr(n, "level_id").empty() || (n.contains("data") && !jstr(n["data"], "official").empty()))) return "Voir le niveau";
        if (kind == "record_beaten" && n.contains("data") && !jstr(n["data"], "official").empty()) return "Voir le classement";
        if (kind == "challenge_featured") return "Voir les défis";
        if (kind == "challenge_reward") return "Voir la Collection";
        if (kind == "gift") return "Voir mes cadeaux";
        // 2.66: a clan still there (a dissolved one has no page any more).
        if (kind == "clan" && n.contains("data") && jstr(n["data"], "event") != "dissolved" && !jstr(n["data"], "clan_id").empty()) return "Voir le clan";
        // 2.80: an administrator's invitation to a test, while it waits for an answer.
        if (kind == "raid" && n.contains("data") && jstr(n["data"], "event") == "test_invite") {
            const std::string id = jstr(n["data"], "test_id");
            for (const Json& t : g_.online.testInvitations())
                if (jstr(t, "test_id") == id) return "Répondre à l'invitation";
            return {};
        }
        // 2.81, §43: Asterion fell: « Le Balancier », watched with the clans of the fall (their names at its end).
        if (kind == "raid" && n.contains("data") && !jstr(n["data"], "event_id").empty() && jstr(n["data"], "event") == "heart_film" &&
            asterionfilm::partyFilm())
            return "Regarder le film";
        // Clan raids: the sheet of the event (§52: neither a cancelled one nor one deleted since, which have nothing more to show).
        if (raids::notificationOpensEvent(n)) return "Voir l'événement";
        if (kind == "security") {
            // 2.50: a refused login was the player on a new computer: the migration starts here.
            if (g_.migration.available() && securityReason(n) == "login_refused") return "C'était moi : préparer une migration";
            // 2.50: an old account's data migrated here, its computer's progression to restore.
            if (g_.migration.available() && securityReason(n) == "migration_in" && jstr(n["data"], "action") == "progress_restore")
                return "Restaurer la progression";
            return "Voir le compte";  // 2.47: ONLINE SETTINGS › Cet ordinateur
        }
        return {};
    }

    void open(const Json& n) {
        std::string kind = jstr(n, "kind");
        std::string id = jstr(n, "id");
        bool unread = !jget<bool>(n, "read", false);
        auto go = [this, n, kind]() {
            if (kind == "security") {  // 2.47: the account and its computer
                if (g_.migration.available() && securityReason(n) == "login_refused") g_.app.pushScene(makeMigrationPrepare(g_));
                else if (g_.migration.available() && securityReason(n) == "migration_in" && jstr(n["data"], "action") == "progress_restore")
                    openRestore();
                else g_.app.pushScene(makeOnlineSettings(g_, 3));
                return;
            }
            if (kind == "raid" && jstr(n["data"], "event") == "test_invite") {  // 2.80: answered in its window
                g_.app.pushScene(makeRaidTestInvites(g_));
                return;
            }
            if (kind == "raid" && jstr(n["data"], "event") == "heart_film" && asterionfilm::partyFilm()) {  // §43: the Balancier, with the clans
                asterionfilm::watch(g_, jstr(n["data"], "event_id"));
                return;
            }
            if (kind == "raid") {  // the sheet of a clan raid event
                g_.app.pushScene(makeRaidEvent(g_, jstr(n["data"], "event_id")));
                return;
            }
            if (kind == "clan") {  // 2.66: the clan's page (an invitation is answered there)
                g_.app.switchScene(makeClans(g_, n.contains("data") ? jstr(n["data"], "clan_id") : std::string{}), 0.3f);
                return;
            }
            if (kind == "gift") {  // gifts of an administrator, to open
                g_.online.refreshGifts();
                g_.app.switchScene(makeGifts(g_), 0.3f);
                return;
            }
            if (kind == "challenge_reward") {  // 2.43: rewards won at a challenge, to equip
                g_.challenges.refreshMine();
                g_.app.switchScene(makeCollection(g_, 0), 0.3f);
                return;
            }
            if (kind == "challenge_featured") {  // 2.32: my level is (or will be) a challenge
                // 2.33: of the day, of the week or of the month (its tab, or its card once over).
                std::string cid = n.contains("data") && n["data"].is_object() ? jstr(n["data"], "challenge_id") : std::string();
                g_.app.switchScene(cid.empty() ? makeChallenges(g_) : makeChallengesOn(g_, cid), 0.3f);
                return;
            }
            if (kind == "new_follower") {
                g_.app.pushScene(makePlayerProfile(g_, jstr(n["actor"], "id")));
                return;
            }
            if (kind == "project_invite") {
                g_.onlineOpen = "project-invitations";
                g_.app.switchScene(makeProjects(g_));
                return;
            }
            if (kind == "project_role" || kind == "project_version" || kind == "project_mention" || kind == "project_reply") {
                g_.app.switchScene(makeProjects(g_, n.contains("data") ? jstr(n["data"], "project_id") : std::string{}));
                return;
            }
            if (kind == "project_removed") {
                g_.app.switchScene(makeProjects(g_));
                return;
            }
            if (kind == "record_beaten") {
                // My world record taken: the level's world ranking, where the new record is.
                std::string official = n.contains("data") ? jstr(n["data"], "official") : std::string{};
                if (!official.empty()) g_.app.switchScene(makeOnlineRanking(g_, official));
                return;
            }
            if (kind == "race_verified" && jstr(n, "level_id").empty()) {
                // A campaign level: its world ranking (the race is opened from there).
                std::string official = n.contains("data") ? jstr(n["data"], "official") : std::string{};
                if (!official.empty()) g_.app.switchScene(makeOnlineRanking(g_, official));
                return;
            }
            // Comments of the campaign (2.19): an official level or a run, opened from its ranking.
            std::string thread = n.contains("data") ? jstr(n["data"], "thread") : std::string{};
            if (thread.rfind("level:", 0) == 0 || thread.rfind("run:", 0) == 0 || thread.rfind("race:", 0) == 0 || thread.rfind("coop:", 0) == 0) {
                g_.onlineOpen = "thread:" + thread;
                g_.app.switchScene(makeOnlineRanking(g_, jstr(n, "level_id")));
                return;
            }
            if (kind == "run_comment") return;  // always has its thread
            if (kind == "comment_reply" || kind == "comment_reaction" || kind == "level_comment") g_.onlineOpen = "comments";
            g_.app.switchScene(makeOnlineLevels(g_, jstr(n, "level_id")));
        };
        if (unread) markRead(id, go);
        else go();
    }

    void drawOnline(float x0, float y, float W) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        if (!g_.online.loggedIn()) {
            ui.labelWrapped("Connectez-vous à Cosmic Online (menu En ligne) pour recevoir les notifications des créateurs que vous suivez, de vos "
                            "favoris et de vos commentaires. Le jeu reste entièrement jouable sans compte.",
                            {x0, y}, W, 20, ui.theme().textDim);
            return;
        }
        // Filters and settings.
        int filter = filter_;
        float fw = std::min(W - ui.s(240), ui.s(860));
        cframe::tabs(ui, "filter", {x0, y, fw, ui.s(42)}, {"Toutes", "Non lues", "Créateurs", "Commentaires", "Projets"}, filter);
        if (filter != filter_) {
            filter_ = filter;
            loadOnline(false);
        }
        if (cframe::diamond(ui, "settings", {x0 + W - ui.s(220), y, ui.s(220), ui.s(42)}, settingsOpen_ ? "Fermer les réglages" : "Réglages", "settings",
                            settingsOpen_)) {
            ui.app().resources().playSound("sounds/ui_confirm.wav", 0.6f);
            settingsOpen_ = !settingsOpen_;
            if (settingsOpen_) loadSettings();
        }
        y += ui.s(56);
        float bottom = ui.screenH() - ui.s(40);
        if (!status_.empty() && ui.time() - statusT_ < 8.0f) {
            ui.label(status_, {x0, bottom}, ui.fitFont(status_, FontFace::Body, 15, W), statusError_ ? ui.theme().danger : ui.theme().success, Align::Left,
                     FontFace::Body, VAlign::Middle);
        }
        bottom -= ui.s(24);
        if (settingsOpen_) {
            drawSettings({x0, y, W, bottom - y});
            return;
        }
        if (online_.empty()) {
            ui.labelWrapped(!loaded_ || busy_ ? "Chargement…"
                                              : filter_ == 1 ? "Aucune notification non lue."
                                                             : "Aucune notification pour l'instant. Suivez des créateurs, ajoutez des niveaux à vos favoris "
                                                               "et commentez : leurs nouveautés apparaîtront ici.",
                            {x0, y}, W, 20, ui.theme().textDim);
            return;
        }
        // Cards sized from their text (nothing overlaps).
        const float bw = ui.s(240);
        float textW = W - ui.s(100) - bw - ui.s(40);
        std::vector<float> heights;
        float total = 0.0f;
        for (const auto& n : online_) {
            float th = ui.text().measureWrapped(jstr(n, "text"), FontFace::Body, ui.s(19), textW).y;
            float h = std::max(ui.s(118), ui.s(54) + th + ui.s(16));
            heights.push_back(h);
            total += h + ui.s(10);
        }
        if (nextOffset_ > 0) total += ui.s(60);
        Rect view{x0, y, W, bottom - y};
        ui.beginScroll("online", view, total);
        float cy = view.y - ui.scrollOffset();
        for (size_t i = 0; i < online_.size(); ++i) {
            const Json n = online_[i];
            Rect card{x0, cy, W - ui.s(14), heights[i]};
            cy += heights[i] + ui.s(10);
            if (card.bottom() < view.y || card.y > view.bottom()) continue;
            const OnlineKind k = onlineKind(jstr(n, "kind"));
            bool unread = !jget<bool>(n, "read", false);
            cframe::panel(ui, card, unread, 12);
            if (unread) art.panel({card.x, card.y + ui.s(10), ui.s(4), card.h - ui.s(20)}, ui.s(2), k.color);
            Vec2 ic{card.x + ui.s(50), card.y + ui.s(46)};
            if (n.contains("actor") && n["actor"].is_object()) {
                ui_.drawAvatar(jstr(n["actor"], "avatar", "avatar_01"), jstr(n["actor"], "id"), {ic.x - ui.s(26), ic.y - ui.s(26), ui.s(52), ui.s(52)});
                art.ring(ic, ui.s(27), ui.s(2.0f), k.color);
            } else {
                art.dot(ic, ui.s(26), Color{8, 12, 26, 255});
                art.ring(ic, ui.s(26), ui.s(2.5f), k.color);
                ui.label(k.glyph, ic, 24, k.color, Align::Center, FontFace::Bold, VAlign::Middle);
            }
            float tx = card.x + ui.s(100);
            std::string meta = std::string(k.name) + "  ·  " + OnlineUi::ageOf(jstr(n, "created_at")) + (unread ? "  ·  non lue" : "");
            ui.label(meta, {tx, card.y + ui.s(26)}, ui.fitFont(meta, FontFace::Body, 15, textW), k.color.withAlpha(220), Align::Left, FontFace::Body,
                     VAlign::Middle);
            ui.labelWrapped(jstr(n, "text"), {tx, card.y + ui.s(46)}, textW, 19, unread ? ui.theme().text : ui.theme().textDim);
            // Actions.
            std::string id = jstr(n, "id");
            float bx = card.right() - bw - ui.s(16), by = card.y + ui.s(12);
            UIContext::ButtonStyle st;
            st.small = true;
            st.fontSize = 16;
            std::string go = openLabel(n);
            if (!go.empty()) {
                UIContext::ButtonStyle ps = st;
                ps.primary = true;
                if (cframe::button(ui, "open" + id, {bx, by, bw, ui.s(30)}, go, ps)) open(n);
                by += ui.s(34);
            }
            if (unread && cframe::button(ui, "read" + id, {bx, by, bw, ui.s(30)}, "Marquer comme lue", st)) markRead(id);
            if (unread) by += ui.s(34);
            UIContext::ButtonStyle ds = st;
            ds.danger = true;
            if (cframe::button(ui, "del" + id, {bx, by, bw, ui.s(30)}, "Supprimer", ds)) {
                g_.online.send("DELETE", "/api/v1/notifications/" + id, Json(), OnlineService::guard(life_, [this](const ApiResult& r) {
                                   if (!r.ok) return say(r.message, true);
                                   loadOnline(false);
                               }));
            }
        }
        if (nextOffset_ > 0) {
            UIContext::ButtonStyle st;
            st.small = true;
            st.enabled = !busy_;
            if (cframe::button(ui, "more", {view.center().x - ui.s(160), cy + ui.s(8), ui.s(320), ui.s(42)}, busy_ ? "Chargement…" : "Plus de notifications", st))
                loadOnline(true);
        }
        ui.endScroll();
    }

    void drawSettings(const Rect& area) {
        UIContext& ui = g_.ui;
        Vec2 hs = ui.labelWrapped("Choisissez les notifications Cosmic Online que vous recevez. Une catégorie désactivée n'est plus enregistrée par le "
                                  "serveur ; les autres joueurs n'en sont pas informés.",
                                  {area.x, area.y}, area.w, 17, ui.theme().textDim);
        float y = area.y + hs.y + ui.s(16);
        if (!settings_.is_object() || settings_.empty()) {
            ui.label("Chargement…", {area.x, y + ui.s(14)}, 16, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
            return;
        }
        float colW = (area.w - ui.s(20)) * 0.5f;
        int i = 0;
        for (const auto& k : onlineKinds()) {
            // Only the kinds this server knows (a newer kind on an older server: not offered).
            if (!settings_.contains(k.kind) || std::string_view(k.kind) == "security") continue;  // 2.47: the security alerts are never turned off
            float cx = area.x + (i % 2) * (colW + ui.s(20));
            float cy = y + (i / 2) * ui.s(56);
            bool on = jget<bool>(settings_, k.kind, true);
            bool before = on;
            ui.toggle(std::string("set/") + k.kind, {cx, cy, colW, ui.s(46)}, k.setting, on);
            if (on != before) {
                settings_[k.kind] = on;
                g_.online.send("PUT", "/api/v1/notifications/settings", {{k.kind, on}}, OnlineService::guard(life_, [this](const ApiResult& r) {
                                   if (!r.ok) return say(r.message, true);
                                   settings_ = jfield(r.data, "settings", settings_);
                                   say("Réglage enregistré.", false);
                               }));
            }
            ++i;
        }
    }

    void actions(const NewsCenter::Item& it, const Rect& card) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        Rect b{card.right() - ui.s(296), card.y + ui.s(18), ui.s(276), ui.s(50)};
        UIContext::ButtonStyle st;
        st.small = true;
        if (it.kind == "level" || it.kind == "level_changed" || it.kind == "record") {
            if (g_.content.level(it.target) && cframe::button(ui, "play" + it.id, b, it.kind == "record" ? "Refaire un record" : "Jouer", st))
                g_.app.switchScene(makeGameScene(g_, it.target), 0.5f);
            return;
        }
        if (it.kind != "update") return;
        // Installer: downloaded and checked (SHA-256) by g_.updates, shared with the main
        // menu's alert; then run (the game closes) or its folder opened.
        const std::string version = it.target;
        UpdateInstaller::State us = g_.updates.state(version);
        if (us == UpdateInstaller::State::Downloading || us == UpdateInstaller::State::Checking) {
            // 2.63.8: a progress bar (Mo received / expected) while it downloads.
            auto [got, total] = g_.updates.progress(version);
            std::string label = "Vérification…";
            if (us == UpdateInstaller::State::Downloading) {
                const int gotMb = static_cast<int>(got / (1024 * 1024)), totalMb = static_cast<int>(total / (1024 * 1024));
                label = total > 0 ? std::to_string(gotMb) + " / " + std::to_string(totalMb) + " Mo" : std::to_string(gotMb) + " Mo…";
            }
            const float lf = ui.fitFont(label, FontFace::Bold, 18, b.w, 0.6f);
            ui.label(label, {b.center().x, b.y + b.h * 0.35f}, lf, ui.theme().accent, Align::Center, FontFace::Bold, VAlign::Middle);
            const float k = us == UpdateInstaller::State::Checking ? 1.0f
                            : total > 0 ? std::clamp(static_cast<float>(static_cast<double>(got) / static_cast<double>(total)), 0.0f, 1.0f)
                                        : 0.0f;
            Rect bar{b.x, b.y + b.h * 0.72f, b.w, ui.s(8)};
            art.panel(bar, ui.s(4), Color{40, 50, 70, 255});
            art.panel({bar.x, bar.y, bar.w * k, bar.h}, ui.s(4), ui.theme().accent);
        } else if (us == UpdateInstaller::State::Ready || us == UpdateInstaller::State::Launching) {
            // Started off the main thread (Windows asks the player's permission meanwhile): the main loop closes the
            // game once it started; the note below says what to do meanwhile, or what went wrong.
            st.primary = true;
            st.enabled = us == UpdateInstaller::State::Ready;
            if (cframe::button(ui, "run" + it.id, b, "Lancer l'installateur", st)) g_.updates.launch(version);
            UIContext::ButtonStyle s2;
            s2.small = true;
            s2.enabled = !folderOpener_.pending();
            const Rect dir = folderButton(b);
            if (cframe::button(ui, "dir" + it.id, dir, "Ouvrir le dossier", s2)) {
                folderNote_.clear();
                folderNoteFor_ = version;
                folderOpener_.open(UrlOpener::fileUrl(g_.updates.file(version).parent_path()));
            }
        } else {
            st.primary = true;
            st.enabled = g_.online.usable() && !it.download.empty();
            std::string label = "Télécharger (.exe" + (it.size > 0 ? ", " + sizeText(it.size) : std::string()) + ")";
            if (cframe::button(ui, "dl" + it.id, b, label, st)) g_.updates.download(it, false);
        }
        // The note under the buttons (measured with the card: never over the next one).
        if (const Note n = updateNote(it); !n.text.empty())
            ui.labelWrapped(n.text, {b.x, noteTop(it, b)}, b.w, 15, n.error ? ui.theme().danger : ui.theme().textDim);
    }

    /// An installer's card: its second button (« Ouvrir le dossier »), under the first one.
    Rect folderButton(const Rect& b) const { return {b.x, b.bottom() + g_.ui.s(8), b.w, g_.ui.s(42)}; }
    bool twoButtons(const NewsCenter::Item& it) const {
        const UpdateInstaller::State us = g_.updates.state(it.target);
        return us == UpdateInstaller::State::Ready || us == UpdateInstaller::State::Launching;
    }
    float noteTop(const NewsCenter::Item& it, const Rect& b) const { return (twoButtons(it) ? folderButton(b).bottom() : b.bottom()) + g_.ui.s(6); }

    struct Note {
        std::string text;
        bool error = false;
    };
    /// What an installer's card says under its buttons: what to do while it starts, a folder opening, what went wrong.
    Note updateNote(const NewsCenter::Item& it) const {
        const std::string& version = it.target;
        const UpdateInstaller::State us = g_.updates.state(version);
        if (us == UpdateInstaller::State::Downloading || us == UpdateInstaller::State::Checking) return {};
        if (us == UpdateInstaller::State::Launching) return {UpdateInstaller::launchingText(), false};
        if (us == UpdateInstaller::State::Ready && folderNoteFor_ == version) {
            if (folderOpener_.pending()) return {"Ouverture du dossier…", false};
            if (!folderNote_.empty()) return {folderNote_, true};
        }
        return {g_.updates.error(version), true};
    }

    /// The room an installer's card needs below its top for its buttons and its note.
    float updateCardHeight(const NewsCenter::Item& it) const {
        UIContext& ui = g_.ui;
        const Rect b{0.0f, ui.s(18), ui.s(276), ui.s(50)};
        const UpdateInstaller::State us = g_.updates.state(it.target);
        float bottom = us == UpdateInstaller::State::Downloading || us == UpdateInstaller::State::Checking ? b.bottom()
                       : twoButtons(it)                                                                    ? folderButton(b).bottom()
                                                                                                           : b.bottom();
        if (const Note n = updateNote(it); !n.text.empty()) bottom = noteTop(it, b) + ui.text().measureWrapped(n.text, FontFace::Body, ui.s(15), b.w).y;
        return bottom + ui.s(14);
    }

    GameServices& g_;
    OnlineUi ui_;
    cframe::Backdrop bg_;
    int tab_ = 0;
    // Cosmic Online centre.
    int filter_ = 0;
    Json online_ = Json::array();
    Json settings_ = Json::object();
    int nextOffset_ = -1, generation_ = 0;
    bool busy_ = false, loaded_ = false, settingsOpen_ = false;
    std::string status_;
    bool statusError_ = false;
    float statusT_ = -100.0f;
    float t_ = 0.0f;
    UrlOpener folderOpener_;               // an installer's « Ouvrir le dossier »
    std::string folderNote_, folderNoteFor_;  // its failure, for that version's card
    std::shared_ptr<int> life_ = std::make_shared<int>(0);
};

}  // namespace

std::unique_ptr<Scene> makeNotifications(GameServices& g, int tab) { return std::make_unique<NotificationsScene>(g, tab); }

}  // namespace cosmic
