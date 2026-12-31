// ADMINISTRATION (2.40): the screen of the accounts with the administrator role. It only exists for them (the main
// menu shows no entry otherwise, and the server answers like an unknown route to any other account, on every request).
// Its sections (AdminNav.h: the catalogue, the open strings, the layouts) are grouped in a side panel:
//   Accueil         « Tableau de bord » (AdminDashboard.cpp): cards of real figures, each opening its section;
//   Communauté      « Joueurs »: search by username, filter (all, admins, online), the sheet of the player chosen beside
//                   the list (account, presence, country, game version, levels published) and its actions: profile,
//                   levels played, role given or removed after a confirmation (never one's own, never the last admin:
//                   refused by the server), computer (2.47), data moved (2.50), a gift; the admins always listed below;
//                   « Clans » (2.66, AdminClans.cpp), « Cadeaux » (AdminGifts.cpp: rewards given to players);
//   Contenu du jeu  « Campagne » (2.45), « Ennemis » (2.46), « Créations » (the suits, trails, avatar frames, victory
//                   effects and their Studio), « Assets » (2.63, read only), « Films » (2.81, local content);
//   Événements      « Défis » (2.41, AdminCalendar.cpp: the challenges' calendar), « Raids » (the world events);
//   Outils          « Journal »: who did what and when, the server's refusals included; no IP, no e-mail;
//                   « Sauvegardes », « Rapports » (this computer's reports, nothing sent), « TAS » (this computer's runs).
// The header says where one is (« ADMINISTRATION › Communauté › Joueurs ») and what the section is for; « Aller à… »
// (Ctrl+K) finds a section by its words, or a player by its pseudonym; LB / RB go to the previous / next section; the
// panel shows its icons only when chosen, on a narrow window or for a section that needs the room (kept on this
// computer with the section opened last: adminnav::NavState). Every section writes its messages on the same line.
// 2.148: « Ouvrir le site de gestion » (AdminSiteLink.h), in the header of « Assets » and as the dashboard's « Site de
// gestion » card: the management site opened in the browser, signed in by a link of one use.
// The country, the last activity and the presence of a player appear only as they share them; 2.75: for moderation,
// the presence and last activity with their real state when the player hides them (marked « masquée »), and a profile
// that is not public (« profil masqué »): the server sends them to administrators only.

#include <algorithm>
#include <chrono>
#include <ctime>
#include <functional>
#include <format>
#include <memory>
#include <string>
#include <vector>

#include "engine/core/BackgroundWrites.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/I18n.h"
#include "game/levels/LevelTimer.h"
#include "game/GameServices.h"
#include "game/content/AssetCatalog.h"
#include "game/online/AdminView.h"
#include "game/online/Clans.h"
#include "game/online/OnlineSession.h"
#include "game/progression/NewsCenter.h"
#include "ui/widgets/CosmicFrame.h"
#include "ui/online/OnlineWidgets.h"
#include "ui/screens/OnlineMigration.h"
#include "ui/screens/AdminAssets.h"
#include "ui/screens/AdminBackups.h"
#include "ui/screens/AdminCampaign.h"
#include "ui/screens/AdminClans.h"
#include "ui/screens/AdminRaids.h"
#include "ui/screens/AdminReports.h"
#include "game/online/Raids.h"
#include "ui/online/RaidWidgets.h"
#include "ui/screens/AdminCalendar.h"
#include "ui/screens/AdminCreations.h"
#include "ui/screens/AdminDashboard.h"
#include "ui/screens/AdminEnemies.h"
#include "ui/screens/AdminGifts.h"
#include "ui/screens/AdminNav.h"
#include "ui/screens/AdminModeration.h"
#include "ui/screens/AdminSiteLink.h"
#include "ui/screens/AdminTas.h"
#include "ui/screens/GiftArt.h"
#include "ui/screens/ChallengeRewardsUi.h"
#include "ui/screens/ChallengeUi.h"
#include "ui/screens/FilmCatalog.h"
#include "ui/screens/MenuBackground.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/LineIcons.h"

namespace cosmic {

namespace {

using adminnav::dayText;
using adminnav::stampText;

std::string presenceText(const std::string& p) {
    if (p == "online") return "en ligne";
    if (p == "away") return "absent";
    if (p == "hidden") return "masquée";
    return "hors ligne";
}

const char* kFilters[] = {"all", "admins", "online"};
const char* kKinds[] = {"all", "role", "challenge", "campaign", "creation", "enemy", "clan", "coop", "raid", "gift", "moderation", "refused"};

/// "20/11" of "2026-11-20".
std::string shortDate(const std::string& date) { return date.size() >= 10 ? date.substr(8, 2) + "/" + date.substr(5, 2) : date; }

/// "1:45" (whole seconds), else "1:45.250".
std::string tierTimeText(int64_t ms) {
    if (ms <= 0) return "—";
    if (ms % 1000 != 0) return formatRunTime(ms);
    int64_t s = ms / 1000;
    char b[32];
    if (s >= 3600) std::snprintf(b, sizeof b, "%d:%02d:%02d", static_cast<int>(s / 3600), static_cast<int>((s / 60) % 60), static_cast<int>(s % 60));
    else std::snprintf(b, sizeof b, "%d:%02d", static_cast<int>(s / 60), static_cast<int>(s % 60));
    return b;
}

class AdminScene : public Scene {
public:
    // 2.149: a « moment sûr » for the modal « Nouvelles textures » (assetovr::safeScreens), but on the TAS page.
    const char* safeMomentName() const override { return current() == "tas" ? "" : "admin"; }
    AdminScene(GameServices& g, std::string open)
        : g_(g), ui_(g), calendar_(g, ui_, [this](const std::string& m, bool e) { say(m, e); }, [this](const ApiResult& r) { return lostRole(r); }),
          backups_(g, [this](const std::string& m, bool e) { say(m, e); }, [this](const ApiResult& r) { return lostRole(r); }),
          campaign_(g, [this](const std::string& m, bool e) { say(m, e); }, [this](const ApiResult& r) { return lostRole(r); }),
          creations_(g, [this](const std::string& m, bool e) { say(m, e); }, [this](const ApiResult& r) { return lostRole(r); }),
          enemies_(g, [this](const std::string& m, bool e) { say(m, e); }, [this](const ApiResult& r) { return lostRole(r); }),
          clans_(g, [this](const std::string& m, bool e) { say(m, e); }, [this](const ApiResult& r) { return lostRole(r); }),
          assets_(g, [this](const std::string& m, bool e) { say(m, e); }, [this](const std::string& id) { showEnemy(id); }),
          raids_(g, [this](const std::string& m, bool e) { say(m, e); }, [this](const ApiResult& r) { return lostRole(r); }),
          films_(g, false),
          gifts_(g, [this](const std::string& m, bool e) { say(m, e); }, [this](const ApiResult& r) { return lostRole(r); }),
          tas_(g, [this](const std::string& m, bool e) { say(m, e); }, [this](const ApiResult& r) { return lostRole(r); }),
          reports_(g, [this](const std::string& m, bool e) { say(m, e); }),
          moderation_(g, [this](const std::string& m, bool e) { say(m, e); }, [this](const ApiResult& r) { return lostRole(r); }),
          dashboard_(g, [this](const ApiResult& r) { return lostRole(r); }, [this](const Json& e) { return lineOf(e); }),
          site_(g, [this](const std::string& m, bool e) { say(m, e); }, [this](const ApiResult& r) { return lostRole(r); }) {
        assets_.setSiteLink(&site_);
        bindSections();
        addModerationCard();
        nav_ = adminnav::NavState::load(adminnav::stateFile(), sections_);
        // The open string (`--admin <open>`, the ways back from another screen): "<section>[:<what in it>]". None (or
        // an unknown one): the section opened last on this computer, else the dashboard.
        const adminnav::OpenString o = adminnav::parseOpen(open, sections_);
        const std::string first = !o.section.empty() ? o.section : !nav_.section.empty() ? nav_.section : std::string("dashboard");
        section_ = std::max(0, adminnav::indexOf(sections_, first));
        if (o.section == "reports" && !o.arg.empty()) reports_.open(o.arg);      // "reports:<file>": that report selected
        if (o.section == "moderation" && !o.arg.empty()) moderation_.open(o.arg);  // "moderation:comments|records"
        if (o.section == "creations" && !o.arg.empty()) creations_.open(o.arg);  // 2.59 "creations:<kind>[:new|:<id>]"
        if (o.section == "assets" && !o.arg.empty()) assets_.open(o.arg);        // 2.63: the way back from a sheet
        if (o.section == "campaign" && !o.arg.empty()) campaignSelect_ = o.arg;  // 2.45: that level's history open
        if (o.section == "calendar" && !o.arg.empty()) calendar_.open(o.arg);    // "calendar:YYYY-MM[:<id>[:objectif]]"
        if (o.section == "players" && !o.arg.empty()) {
            // "players:<search>[:confirm]" (automated screenshots: the role's window open on the first result).
            const size_t c = o.arg.find(':');
            search_ = o.arg.substr(0, c);
            autoConfirm_ = c != std::string::npos && o.arg.substr(c + 1) == "confirm";
            autoSelect_ = true;
        }
        // 2.61: the Studio's « Donner en récompense… »: the challenges' calendar, where a challenge to come gets its
        // rewards (the creation is in the list of its kind there).
        creations_.giveReward = [this](const std::string&, const std::string& name) {
            openSection(adminnav::indexOf(sections_, "calendar"));
            say("Choisissez un défi à venir, puis « Récompenses » : « " + name + " » est dans la liste des créations.", false);
        };
    }

    void onEnter() override {
        g_.ui.setFocus("admin/nav/" + sections_[static_cast<size_t>(section_)].id);
        if (!g_.online.loggedIn()) return leave();
        if (g_.online.profile().is_null()) g_.online.refreshProfile();
        reloadAll();
    }
    void onResume() override { reloadAll(); }

    void handleEvent(const SDL_Event& e) override {
        // Files dragged over the window (from their entry to their drop or their exit): « Ennemis »'s drop zone lit.
        if (e.type == SDL_EVENT_DROP_BEGIN || e.type == SDL_EVENT_DROP_POSITION) enemies_.dragOver(current() == "enemies");
        else if (e.type == SDL_EVENT_DROP_COMPLETE) enemies_.dragOver(false);
        // 2.61: a file dropped on the window goes to the Studio (Créations › Studio › Importer).
        if (e.type == SDL_EVENT_DROP_FILE && e.drop.data) {
            // An entity's files (a .cenemy, or its three files) dropped on « Ennemis »: imported.
            if (current() == "enemies") return enemies_.dropFile(e.drop.data);
            if (current() != "creations") openSection(adminnav::indexOf(sections_, "creations"));
            creations_.dropFile(e.drop.data);
        }
    }

    void update(float dt) override {
        bg_.update(dt);
        // The profile known, without the role: nothing to show (the server would refuse anyway).
        if (g_.online.profile().is_object() && !g_.online.isAdmin()) return leave();
        if (searchDirty_ && g_.ui.time() - searchT_ > 0.35f) {
            searchDirty_ = false;
            offset_ = 0;
            loadPlayers();
        }
    }

    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        site_.update();  // 2.148: the browser's outcome (its own thread), the link's expiry
        // A focus given after the widgets of a frame were drawn (a window closed, a section opened): from this one.
        if (!refocus_.empty()) {
            ui.setFocus(refocus_);
            refocus_.clear();
        }
        bg_.render(g_, 0.6f);
        const adminnav::Section& sec = sections_[static_cast<size_t>(section_)];
        const Hooks& h = hooks_[static_cast<size_t>(section_)];
        const bool modal = !confirmId_.empty() || devicePlayer_.is_object() || modalSection() >= 0;
        const bool overlay = gotoOpen_ || drawer_;
        const bool top = g_.app.topScene() == this;
        ui.inputEnabled = top && !modal && !overlay;
        // The panel with its labels, or its icons only: chosen, on a narrow window, or for a section that needs the room.
        const bool forced = adminnav::railNeeded(ui, sec);
        const bool rail = nav_.collapsed || forced;
        if (!rail) drawer_ = false;
        const adminnav::FrameLayout F = adminnav::frameLayout(ui, rail);
        navTip_ = {};
        ui.pushId("admin");
        drawCrumbs(F);
        // Esc / B: back to the menu, once the section has nothing of its own to cancel (2.61: the Studio's selection…).
        const bool back = cframe::back(ui, "back", F.back) || (!modal && !overlay && !(h.capturesBack && h.capturesBack()) && ui.backPressed());
        // Ctrl+K: « Aller à… », from anywhere on the screen (a field being typed in included).
        if (top && !modal && !gotoOpen_ && ui.input().ctrl() && ui.input().shortcutPressed(SDLK_K)) openGoto(true);
        drawNav(F.panel, rail, forced, false);
        if (h.ownFrame) {
            if (h.draw) h.draw(F.body);  // its own panels (the calendar: the month and the editor)
        } else {
            cframe::panel(ui, F.body, false, 14);
            if (h.draw) h.draw(adminnav::bodyInner(ui, F.body));
        }
        // LB / RB: the previous or next section, unless the section uses them now (the TAS's curve tabs, the live curve).
        if (ui.acceptsInput() && !ui.editingText() && !(h.capturesTabs && h.capturesTabs()) && pending_ < 0) {
            const int n = static_cast<int>(sections_.size());
            if (ui.input().menuPressed(Action::MenuTabPrev)) pending_ = (section_ + n - 1) % n;
            else if (ui.input().menuPressed(Action::MenuTabNext)) pending_ = (section_ + 1) % n;
        }
        drawStatus(F.status);
        ui.popId();
        ui.inputEnabled = top;
        // The windows, over everything: the players' (role, computer), a section's, « Aller à… », the panel unfolded.
        const int ms = modalSection();
        if (!confirmId_.empty()) drawConfirm();
        else if (devicePlayer_.is_object()) drawDevice();  // 2.47
        else if (ms >= 0) hooks_[static_cast<size_t>(ms)].drawModal();
        else if (gotoOpen_) drawGoto();
        else if (drawer_) {
            // The frame it opens in: drawn, but the click that opened it is not a click on it as well.
            const bool first = drawerFirst_;
            if (first) ui.inputEnabled = false;
            drawNav({F.panel.x, F.panel.y, ui.s(272), F.panel.h}, false, false, true);
            ui.inputEnabled = top;
            drawerFirst_ = false;
        }
        // 2.60: the tooltip of the section (an exclusive item, a curve's point…), then the panel's, over everything.
        if (confirmId_.empty() && !devicePlayer_.is_object() && !gotoOpen_ && !drawer_ && (ms < 0 || ms == section_)) {
            const Hooks& now = hooks_[static_cast<size_t>(section_)];
            if (now.drawTooltip) now.drawTooltip();
            if (!navTip_.text.empty() && ms < 0) drawNavTip();
        }
        ui.end();
        if (pending_ >= 0) {
            const int next = pending_;
            pending_ = -1;
            openSection(next);
        }
        if (back) g_.app.switchScene(makeMainMenu(g_), 0.3f);
    }

private:
    // ------------------------------------------------------------- sections
    /// What ADMINISTRATION does with a section (adminnav::catalog()'s row of the same index).
    struct Hooks {
        std::function<void(bool)> enter;        // shown (everything read again with `true`)
        std::function<void(const Rect&)> draw;  // its body: inside the frame's panel, or the whole body (ownFrame)
        std::function<bool()> modal;            // a window of its own takes the input
        std::function<void()> drawModal;
        std::function<void()> drawTooltip;   // over everything, while no other window is open
        std::function<bool()> capturesBack;  // Échap / B first cancels something of its own
        std::function<bool()> capturesTabs;  // LB / RB are its own now
        std::function<void()> leave;         // another section is opened (a sound stops…)
        std::function<int()> badge;          // a count on its entry (something waits for an administrator), 0 none
        bool ownFrame = false;               // draws its own panels in the body
    };

    /// Each section's hooks. A new section: its row in adminnav::catalog(), its hooks here, its card in the dashboard.
    void bindSections() {
        hooks_.assign(sections_.size(), Hooks{});
        auto bind = [this](const char* id, Hooks h) {
            const int i = adminnav::indexOf(sections_, id);
            if (i >= 0) hooks_[static_cast<size_t>(i)] = std::move(h);
        };
        bind("dashboard", {.enter =
                               [this](bool f) {
                                   dashboard_.enter(f);
                                   if (f || moderation_.pending() < 0) moderation_.loadSummary();  // its card
                               },
                           .draw = [this](const Rect& r) { dashboard_.draw(r, [this](const std::string& id) { go(id); }); }});
        // The players and the admins are read with the screen (reloadAll), not again at each visit.
        bind("players", {.draw = [this](const Rect& r) { drawPlayers(r); }});
        bind("clans", {.enter = [this](bool f) { clans_.enter(f); },
                       .draw = [this](const Rect& r) { clans_.draw(r); },
                       .modal = [this] { return clans_.modal(); },
                       .drawModal = [this] { clans_.drawModal(); }});
        bind("moderation", {.enter = [this](bool f) { moderation_.enter(f); },
                            .draw = [this](const Rect& r) { moderation_.draw(r); },
                            .modal = [this] { return moderation_.modal(); },
                            .drawModal = [this] { moderation_.drawModal(); },  // « Supprimer ce commentaire ? », « Rejeter ce record ? »
                            .drawTooltip =
                                [this] {
                                    if (!moderation_.modal()) moderation_.drawTooltip();  // what each decision does
                                },
                            .capturesBack = [this] { return moderation_.capturesBack(); },
                            .badge = [this] { return std::max(0, moderation_.pending()); }});  // what waits for a decision
        bind("gifts", {.enter = [this](bool f) { gifts_.enter(f); }, .draw = [this](const Rect& r) { gifts_.draw(r); }});
        bind("campaign", {.enter =
                              [this](bool f) {
                                  campaign_.enter(f, campaignSelect_);
                                  campaignSelect_.clear();
                              },
                          .draw = [this](const Rect& r) { campaign_.draw(r); },
                          .modal = [this] { return campaign_.modal(); },
                          .drawModal = [this] { campaign_.drawModal(); }});
        bind("enemies", {.enter = [this](bool f) { enemies_.enter(f); },
                         .draw = [this](const Rect& r) { enemies_.draw(r); },
                         .modal = [this] { return enemies_.modal(); },
                         .drawModal = [this] { enemies_.drawModal(); },  // create, import, export
                         .drawTooltip =
                             [this] {
                                 if (!enemies_.modal()) enemies_.drawTooltip();  // why « Supprimer… » is greyed
                             },
                         .capturesBack = [this] { return enemies_.capturesBack(); }});
        bind("creations", {.enter = [this](bool f) { creations_.enter(f); },
                           .draw = [this](const Rect& r) { creations_.draw(r); },
                           .modal = [this] { return creations_.modal(); },
                           .drawModal = [this] { creations_.drawModal(); },  // 2.61: the Studio's windows
                           .drawTooltip =
                               [this] {
                                   if (!creations_.modal()) creations_.drawTooltip();
                               },
                           .capturesBack = [this] { return creations_.capturesBack(); }});
        bind("assets", {.enter = [this](bool) { assets_.enter(); },
                        .draw = [this](const Rect& r) { assets_.draw(r); },
                        .leave = [this] { assets_.leave(); }});  // its sound stops
        bind("films", {.draw = [this](const Rect& r) { films_.draw(r); }});  // 2.81
        bind("calendar", {.enter = [this](bool f) { calendar_.enter(f); },
                          .draw = [this](const Rect& r) { calendar_.draw(r); },
                          .modal = [this] { return calendar_.modal(); },
                          .drawModal = [this] { calendar_.drawModal(); },
                          .drawTooltip = [this] { calendar_.drawTooltip(); },  // a challenge's rewards
                          .ownFrame = true});
        bind("raids", {.enter = [this](bool f) { raids_.enter(f); },
                       .draw = [this](const Rect& r) { raids_.draw(r); },
                       .modal = [this] { return raids_.modal(); },
                       .drawModal = [this] { raids_.drawModal(); }});
        bind("log", {.enter = [this](bool) { loadLog(false); }, .draw = [this](const Rect& r) { drawLog(r); }});
        bind("backups", {.enter = [this](bool f) { backups_.enter(f); },
                         .draw = [this](const Rect& r) { backups_.draw(r); },
                         .modal = [this] { return backups_.modal(); },
                         .drawModal = [this] { backups_.drawModal(); }});
        bind("reports", {.enter = [this](bool f) { reports_.enter(f); },
                         .draw = [this](const Rect& r) { reports_.draw(r); },
                         .modal = [this] { return reports_.modal(); },
                         .drawModal = [this] { reports_.drawModal(); },  // « Supprimer ce rapport ? »
                         .drawTooltip =
                             [this] {
                                 if (!reports_.modal()) reports_.drawTooltip();  // a chart's point, an action's row
                             },
                         .capturesTabs = [this] { return reports_.capturesTabs(); }});
        bind("tas", {.enter = [this](bool f) { tas_.enter(f); },
                     .draw = [this](const Rect& r) { tas_.draw(r); },
                     .drawTooltip = [this] { tas_.drawTooltip(); },  // the training curve's point or window
                     .capturesBack = [this] { return tas_.capturesBack(); },
                     .capturesTabs = [this] { return tas_.capturesTabs(); }});  // 2.98: the curve's own tabs
    }

    /// The dashboard's « Modération » card: what waits for a decision (the summary's counts, read with the dashboard).
    void addModerationCard() {
        dashboard_.addCards = [this](std::vector<AdminCard>& cards) {
            AdminCard card{"moderation", "Modération", "shield", "Ouvrir la modération", 1, [this](AdminCardText& t) {
                               const auto& th = g_.ui.theme();
                               if (moderation_.pending() < 0) {
                                   if (!moderation_.summaryError().empty()) t.line(moderation_.summaryError(), th.danger, 15);
                                   else t.line("Chargement…", th.textDim);
                                   return;
                               }
                               const int c = moderation_.commentsReported(), r = moderation_.recordsPending();
                               t.figures({{std::to_string(c), c > 1 ? "commentaires signalés" : "commentaire signalé"},
                                          {std::to_string(r), r > 1 ? "records à vérifier" : "record à vérifier"}},
                                         c + r > 0 ? th.danger : th.accent);
                               if (c + r == 0) t.line("Rien n'attend de décision.", th.textDim, 14);
                               else if (moderation_.commentsHidden() > 0)
                                   t.pair("Masqués en attente", std::to_string(moderation_.commentsHidden()), th.textDim);
                           }};
            cards.insert(cards.begin() + std::min<size_t>(1, cards.size()), std::move(card));
            // 2.148: « Site de gestion » (administrators, Cosmic Online reachable): the card opens the site itself; once the
            // browser failed, it copies the link.
            if (site_.available()) {
                const bool copy = site_.canCopy();
                AdminCard site{"assets", "Site de gestion", "site", copy ? sitelink::copyLabel() : site_.flow().busy() ? sitelink::busyLabel() : sitelink::openLabel(),
                               1, [this](AdminCardText& t) { siteCard(t); }};
                site.action = [this] {
                    if (site_.canCopy()) site_.copy();
                    else site_.start();
                };
                cards.push_back(std::move(site));
            }
            // 2.165: « Aperçu : tout débloqué » (GameServices::setAdminPreview), on and off from its card.
            AdminCard preview{"dashboard", "Aperçu : tout débloqué", "gifts", g_.adminPreview() ? "Désactiver l'aperçu" : "Activer l'aperçu", 1,
                              [this](AdminCardText& t) {
                                  const auto& th = g_.ui.theme();
                                  t.line("Succès, récompenses, planètes et compagnons au niveau max, pour voir le jeu complet.", th.text, 15);
                                  t.line("Rien n'est gardé : à la désactivation, vos sauvegardes reprennent telles qu'avant.", th.textDim, 14);
                                  t.gap(6);
                                  if (g_.adminPreview()) t.line("Actif : rien n'est enregistré ni envoyé au compte.", th.success, 15);
                                  else t.line("Désactivé", th.textDim, 15);
                              }};
            preview.action = [this] {
                g_.setAdminPreview(!g_.adminPreview());
                g_.online.notify(OnlineService::Notification::Kind::Info, g_.adminPreview() ? "Aperçu activé : tout est débloqué" : "Aperçu désactivé",
                                 g_.adminPreview() ? "Rien n'est enregistré tant qu'il est actif." : "Votre partie reprend telle qu'avant.");
            };
            cards.push_back(std::move(preview));
        };
    }

    /// The « Site de gestion » card's lines: what it is, then where the action stands (its message, as it is said).
    void siteCard(AdminCardText& t) {
        const auto& th = g_.ui.theme();
        const sitelink::Flow& f = site_.flow();
        t.line("Les assets du jeu, dans ton navigateur.", th.text, 16);
        t.line("Connexion par un lien à usage unique, créé pour ton compte.", th.textDim, 14);
        t.gap(6);
        if (f.state() == sitelink::Flow::State::Asking) t.line("Création du lien…", th.textDim, 15);
        else if (f.state() == sitelink::Flow::State::Opening) t.line("Ouverture du navigateur…", th.textDim, 15);
        else if (!f.message().empty()) t.line(f.message(), f.messageIsError() ? th.danger : th.success, 15);
    }

    const std::string& current() const { return sections_[static_cast<size_t>(section_)].id; }

    /// The section whose window is open (the current one first), -1 none.
    int modalSection() const {
        const Hooks& h = hooks_[static_cast<size_t>(section_)];
        if (h.modal && h.modal()) return section_;
        for (size_t i = 0; i < hooks_.size(); ++i)
            if (hooks_[i].modal && hooks_[i].modal() && hooks_[i].drawModal) return static_cast<int>(i);
        return -1;
    }

    /// Opens section `id` once this frame is drawn (a click, Entrée, A, LB / RB, a dashboard card).
    void go(const std::string& id) {
        const int i = adminnav::indexOf(sections_, id);
        if (i >= 0) pending_ = i;
    }

    /// Section `i` shown now: the one left is told, its novelty seen, what it shows read, the choice kept.
    void openSection(int i) {
        if (i < 0 || i >= static_cast<int>(sections_.size())) return;
        UIContext& ui = g_.ui;
        drawer_ = false;
        refocus_ = "admin/nav/" + sections_[static_cast<size_t>(i)].id;
        if (i == section_) return;
        if (hooks_[static_cast<size_t>(section_)].leave) hooks_[static_cast<size_t>(section_)].leave();
        section_ = i;
        const adminnav::Section& s = sections_[static_cast<size_t>(i)];
        if (ui.featureSeen && ui.isNew(s.feature)) ui.featureSeen(s.feature);
        if (hooks_[static_cast<size_t>(i)].enter) hooks_[static_cast<size_t>(i)].enter(false);
        nav_.section = s.id;
        nav_.save(adminnav::stateFile());
    }

    // ------------------------------------------------------------- the header
    /// « ADMINISTRATION › Communauté › Joueurs », measured into the row beside « Retour », and the section's purpose under it.
    void drawCrumbs(const adminnav::FrameLayout& F) {
        UIContext& ui = g_.ui;
        const adminnav::Section& s = sections_[static_cast<size_t>(section_)];
        const std::string group = s.group == adminnav::Group::Home ? std::string() : std::string(adminnav::groupLabel(s.group));
        const adminnav::CrumbsLayout C = adminnav::crumbsLayout(ui, F.header, group, s.label);
        const float cy = F.header.center().y;
        cframe::title(ui, "ADMINISTRATION", {C.title.x, cy}, C.titleSize, Align::Left, VAlign::Middle, F.header.w * 0.6f);
        for (const Rect& r : C.seps) ui.label("›", {r.x, cy}, C.crumbSize, ui.theme().textDim, Align::Left, FontFace::Bold, VAlign::Middle);
        if (C.group.w > 0.0f) ui.label(C.groupShown, {C.group.x, cy}, C.crumbSize, ui.theme().textDim, Align::Left, FontFace::Bold, VAlign::Middle);
        ui.label(C.sectionShown, {C.section.x, cy}, C.crumbSize + 2.0f, ui.theme().accent, Align::Left, FontFace::Bold, VAlign::Middle);
        const Rect& d = F.description;
        const float fs = ui.fitFont(s.description, FontFace::Body, 16, d.w, 0.8f);
        ui.label(ui.elide(s.description, FontFace::Body, fs, d.w), {d.x, d.center().y}, fs, ui.theme().textDim, Align::Left, FontFace::Body,
                 VAlign::Middle);
    }

    // ------------------------------------------------------------- the panel
    /// The panel (or, `drawer`, the panel unfolded over the body while the section needs the room): « Aller à… », the
    /// groups and their sections, « Réduire le panneau ». ↑ ↓ go from one to the next (round), → into the section.
    void drawNav(const Rect& area, bool rail, bool forced, bool drawer) {
        UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
        InputManager& in = ui.input();
        if (drawer) {
            // Over the body: a veil, the panel, everything else waits; a click outside, Échap or B folds it (not in the
            // frame it opens in).
            art.flat({0, 0, ui.screenW(), ui.screenH()}, 0.0f, Color{2, 4, 12, 150});
            const bool outside = in.mousePressed(SDL_BUTTON_LEFT) && !area.contains(in.mousePos());
            if (!drawerFirst_ && ui.acceptsInput() && (outside || ui.backPressed())) {
                drawer_ = false;
                refocus_ = "admin/nav/toggle";
            }
        }
        std::vector<int> counts(sections_.size(), 0);
        std::vector<float> badgeW(sections_.size(), 0.0f);
        for (size_t i = 0; i < sections_.size(); ++i) {
            counts[i] = hooks_[i].badge ? std::max(0, hooks_[i].badge()) : 0;
            if (counts[i] > 0) badgeW[i] = rail ? 1.0f : countWidth(counts[i]);
            else if (ui.isNew(sections_[i].feature)) badgeW[i] = rail ? 1.0f : ui.newPillWidth(true);
        }
        const adminnav::PanelLayout P = adminnav::panelLayout(ui, area, sections_, rail, badgeW);
        art.panel(area, ui.s(14), drawer ? Color{10, 16, 34, 250} : Color{8, 13, 30, 215});
        art.rim(area, ui.s(14), ui.theme().accent.withAlphaF(drawer ? 0.5f : 0.16f), std::max(1.0f, ui.s(1.0f)));
        ui.pushId(drawer ? "drawer" : "nav");
        // ↑ ↓ among the panel's stops, round (the focus set before they are drawn: seen this frame).
        std::vector<std::string> stops{"goto"};
        for (const adminnav::PanelRow& row : P.rows)
            if (!row.header) stops.push_back(sections_[static_cast<size_t>(row.section)].id);
        stops.push_back("toggle");
        panelKeys(stops);

        // « Aller à… »
        {
            bool hov = false;
            if (ui.hotspot("goto", P.search, &hov)) openGoto(!in.padPressed(Action::MenuConfirm));
            const bool foc = ui.focused("goto");
            const Rect b = P.search.expanded(-ui.s(4));
            art.panel(b, ui.s(10), foc || hov ? Color{26, 40, 78, 255} : Color{15, 23, 48, 255});
            art.rim(b, ui.s(10), ui.theme().accent.withAlphaF(foc ? 0.9f : hov ? 0.5f : 0.25f), std::max(1.0f, ui.s(foc ? 1.5f : 1.0f)));
            lineicon::draw(ui, "search", P.searchIcon, ui.theme().accent);
            if (!rail) {
                ui.label(P.searchShown, {P.searchText.x, P.search.center().y}, P.searchSize, ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
                if (!P.hintShown.empty())
                    ui.label(P.hintShown, {P.searchHint.x, P.search.center().y}, P.hintSize, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
            } else if (foc || hov) {
                navTip_ = {P.search, "Aller à… (Ctrl+K)"};
            }
        }

        // The groups and their sections.
        const bool scroll = P.content > P.list.h + 0.5f;
        if (scroll) ui.beginScroll("list", P.list, P.content);
        const float off = scroll ? ui.scrollOffset() : 0.0f;
        for (const adminnav::PanelRow& row : P.rows) {
            Rect r = row.r;
            r.y -= off;
            if (row.header) {
                if (rail) art.flat({r.x + ui.s(16), r.center().y, r.w - ui.s(32), std::max(1.0f, ui.s(1.0f))}, 0.0f, ui.theme().accent.withAlphaF(0.18f));
                else ui.label(row.labelShown, {row.label.x, r.center().y}, row.labelSize, ui.theme().textDim, Align::Left, FontFace::Bold, VAlign::Middle);
                continue;
            }
            const size_t i = static_cast<size_t>(row.section);
            const adminnav::Section& s = sections_[i];
            bool hov = false;
            if (ui.hotspot(s.id, r, &hov)) {
                go(s.id);
                if (drawer) drawer_ = false;
            }
            const bool foc = ui.focused(s.id), cur = static_cast<int>(i) == section_;
            const Rect hl{r.x + ui.s(6), r.y + ui.s(1), r.w - ui.s(12), r.h - ui.s(2)};
            if (cur) {
                art.panel(hl, ui.s(8), ui.theme().accent.withAlphaF(0.16f));
                art.panel({hl.x, hl.y + ui.s(7), ui.s(3), hl.h - ui.s(14)}, ui.s(1.5f), ui.theme().accent);
            } else if (foc || hov) {
                art.panel(hl, ui.s(8), Color{255, 255, 255, 16});
            }
            if (foc) art.rim(hl, ui.s(8), ui.theme().accent.withAlphaF(0.85f), std::max(1.0f, ui.s(1.5f)));
            Rect icon = row.icon;
            icon.y -= off;
            lineicon::draw(ui, s.glyph, icon, cur ? ui.theme().accent : foc || hov ? ui.theme().text : ui.theme().textDim);
            if (!rail)
                ui.label(row.labelShown, {row.label.x, r.center().y}, row.labelSize, cur ? Color::white() : ui.theme().text, Align::Left, FontFace::Bold,
                         VAlign::Middle);
            // Its « NOUVEAU » until it is opened (or focused), or the count of what waits in it.
            const bool fresh = ui.newBadge(s.id, r, s.feature, false, true);
            Rect badge = row.badge;
            badge.y -= off;
            if (badge.w > 0.0f) {
                if (counts[i] > 0) drawCount(badge, counts[i], rail);
                else if (fresh && rail) art.dot(badge.center(), badge.w * 0.4f, Color{255, 196, 70, 255});
                else if (fresh) ui.drawNewPill(badge.right(), r.center().y, true);
            }
            if (rail && (foc || hov)) {
                std::string tip = s.label;
                if (counts[i] > 0) tip += " · " + std::to_string(counts[i]);
                else if (fresh) tip += " · NOUVEAU";
                navTip_ = {r, tip};
            }
        }
        if (scroll) ui.endScroll();

        // « Réduire le panneau » / « Déplier le panneau » (kept on this computer), or the panel unfolded over the
        // section that needs the room.
        {
            bool hov = false;
            if (ui.hotspot("toggle", P.toggle, &hov)) {
                if (drawer) {
                    drawer_ = false;
                    refocus_ = "admin/nav/toggle";
                } else if (!rail) {
                    nav_.collapsed = true;
                    nav_.save(adminnav::stateFile());
                } else if (!forced) {
                    nav_.collapsed = false;
                    nav_.save(adminnav::stateFile());
                } else {
                    drawer_ = true;
                    drawerFirst_ = true;
                    refocus_ = "drawer/" + current();  // its entries are seen from the next frame
                }
            }
            const bool foc = ui.focused("toggle");
            const Rect b = P.toggle.expanded(-ui.s(4));
            if (foc || hov) art.panel(b, ui.s(8), Color{255, 255, 255, 16});
            if (foc) art.rim(b, ui.s(8), ui.theme().accent.withAlphaF(0.85f), std::max(1.0f, ui.s(1.5f)));
            const Color c = foc || hov ? ui.theme().text : ui.theme().textDim;
            lineicon::draw(ui, rail ? "chevron_right" : "chevron_left", P.toggleIcon, c);
            if (!rail)
                ui.label(P.toggleShown, {P.toggleText.x, P.toggle.center().y}, P.toggleSize, c, Align::Left, FontFace::Body, VAlign::Middle);
            else if (foc || hov)
                navTip_ = {P.toggle, forced ? "Afficher les noms des sections" : "Déplier le panneau"};
        }
        ui.popId();
    }

    /// The room the count of an entry takes (its pill).
    float countWidth(int n) {
        UIContext& ui = g_.ui;
        return std::max(ui.s(24), ui.text().measure(std::to_string(n), FontFace::Bold, ui.s(13)).x + ui.s(14));
    }

    /// What waits in a section: a red pill with its count (a dot when the panel shows its icons only).
    void drawCount(const Rect& badge, int n, bool rail) {
        UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
        const Color red = ui.theme().danger;
        if (rail) {
            art.dot(badge.center(), badge.w * 0.45f, red);
            return;
        }
        const float h = ui.s(22);
        const Rect p{badge.right() - countWidth(n), badge.center().y - h * 0.5f, countWidth(n), h};
        art.panel(p, h * 0.5f, red);
        i18n::Verbatim number;
        ui.label(std::to_string(n), p.center(), 13, Color::white(), Align::Center, FontFace::Bold, VAlign::Middle);
    }

    /// ↑ ↓ in the panel: the stop before or after the focused one, round (→ and ← go on to the section as usual).
    void panelKeys(const std::vector<std::string>& stops) {
        UIContext& ui = g_.ui;
        if (!ui.acceptsInput() || ui.editingText() || stops.empty()) return;
        InputManager& in = ui.input();
        const int dir = in.menuPressed(Action::MenuUp) ? -1 : in.menuPressed(Action::MenuDown) ? 1 : 0;
        if (dir == 0) return;
        const int n = static_cast<int>(stops.size());
        for (int i = 0; i < n; ++i)
            if (ui.focused(stops[static_cast<size_t>(i)])) {
                ui.setFocus(stops[static_cast<size_t>((i + n + dir) % n)]);
                ui.consumeNavigation(false, true);
                g_.app.resources().playSound("sounds/ui_move.wav", 0.5f);
                return;
            }
    }

    /// The name of a reduced panel's entry (pointed at or focused), beside it, over everything.
    void drawNavTip() {
        UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
        const float fs = 16.0f, padX = ui.s(12);
        const float room = ui.screenW() - navTip_.at.right() - ui.s(20) - 2.0f * padX;
        const std::string t = ui.elide(navTip_.text, FontFace::Bold, fs, room);
        const float w = std::min(room, ui.text().measure(t, FontFace::Bold, ui.s(fs)).x) + 2.0f * padX, h = ui.s(34);
        const Rect box{navTip_.at.right() + ui.s(10), navTip_.at.center().y - h * 0.5f, w, h};
        art.panel(box, ui.s(8), Color{14, 22, 46, 250});
        art.rim(box, ui.s(8), ui.theme().accent.withAlphaF(0.6f), std::max(1.0f, ui.s(1.0f)));
        ui.label(t, {box.x + padX, box.center().y}, fs, ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
    }

    // ------------------------------------------------------------- « Aller à… »
    void openGoto(bool edit) {
        gotoOpen_ = true;
        gotoFirst_ = true;
        gotoEdit_ = edit;
        gotoQ_.clear();
        gotoSel_ = 0;
        gotoScroll_ = 0.0f;
        drawer_ = false;
        g_.ui.stopEditing();
    }

    void closeGoto(const std::string& focus = "admin/nav/goto") {
        gotoOpen_ = false;
        g_.ui.stopEditing();
        refocus_ = focus;
    }

    /// « Aller à… » (Ctrl+K, the panel's first entry): a section by its name or its words, in French or as translated,
    /// accents and capitals ignored; or « Rechercher le joueur » in Joueurs. ↑ ↓ (typing) or the focus choose, Entrée or
    /// A opens, Échap, B or a click outside closes.
    void drawGoto() {
        UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
        InputManager& in = ui.input();
        const std::vector<adminnav::GotoResult> res = adminnav::gotoSearch(sections_, gotoQ_);
        const int n = static_cast<int>(res.size());
        gotoSel_ = std::clamp(gotoSel_, 0, std::max(0, n - 1));
        const adminnav::GotoLayout L = adminnav::gotoLayout(ui, n);
        ui.dim(Color{2, 4, 12, 185});
        cframe::panel(ui, L.box, true, 18);
        ui.pushId("goto");
        // The frame it opens in: the click, Entrée or A that opened it does nothing more here.
        const bool first = gotoFirst_;
        if (first) {
            gotoFirst_ = false;
            if (gotoEdit_) ui.editText("q");
            else if (n > 0) ui.setFocus("r0");
        }
        const bool typing = !first && ui.editingText();  // before the field: its Entrée ends the typing in its own call
        {
            const std::string intro = "Aller à une section, ou rechercher un joueur par son pseudo.";
            const float fs = ui.fitFont(intro, FontFace::Body, 16, L.intro.w, 0.8f);
            ui.label(ui.elide(intro, FontFace::Body, fs, L.intro.w), {L.intro.x, L.intro.center().y}, fs, ui.theme().textDim, Align::Left, FontFace::Body,
                     VAlign::Middle);
        }
        const std::string before = gotoQ_;
        ui.textField("q", L.field, gotoQ_, "Nom d'une section ou pseudo d'un joueur", 40);
        if (gotoQ_ != before) gotoSel_ = 0;
        int chosen = -1;
        if (typing && n > 0) {
            if (in.keyPressed(SDL_SCANCODE_DOWN)) gotoSel_ = std::min(n - 1, gotoSel_ + 1);
            if (in.keyPressed(SDL_SCANCODE_UP)) gotoSel_ = std::max(0, gotoSel_ - 1);
            if (in.keyPressed(SDL_SCANCODE_RETURN) || in.keyPressed(SDL_SCANCODE_KP_ENTER)) chosen = gotoSel_;
            // The chosen row stays in view while typing.
            const float y = static_cast<float>(gotoSel_) * L.rowH;
            float& scroll = gotoScroll_;
            if (y < scroll) scroll = y;
            if (y + L.rowH > scroll + L.list.h) scroll = y + L.rowH - L.list.h;
            ui.setScroll("list", scroll);
        }
        const bool scroll = L.content > L.list.h + 0.5f;
        if (scroll) ui.beginScroll("list", L.list, L.content);
        const float off = scroll ? ui.scrollOffset() : 0.0f;
        if (!typing) gotoScroll_ = off;
        if (n == 0) {
            const std::string none = "Aucune section ne correspond.";
            ui.label(ui.elide(none, FontFace::Body, 17, L.list.w), {L.list.x + ui.s(12), L.list.y + L.rowH * 0.5f}, 17, ui.theme().textDim, Align::Left,
                     FontFace::Body, VAlign::Middle);
        }
        for (int i = 0; i < n; ++i) {
            const Rect r{L.list.x, L.list.y + static_cast<float>(i) * L.rowH - off, L.list.w - (scroll ? ui.s(14) : 0.0f), L.rowH - ui.s(4)};
            const std::string name = "r" + std::to_string(i);
            bool hov = false;
            if (ui.hotspot(name, r, &hov)) chosen = i;
            if (ui.focused(name) || (hov && in.mouseMovedThisFrame())) gotoSel_ = i;
            const bool sel = i == gotoSel_;
            if (r.bottom() < L.list.y || r.y > L.list.bottom()) continue;
            if (sel) {
                art.panel(r, ui.s(8), ui.theme().accent.withAlphaF(0.16f));
                art.rim(r, ui.s(8), ui.theme().accent.withAlphaF(0.7f), std::max(1.0f, ui.s(1.0f)));
            }
            const adminnav::GotoResult& g = res[static_cast<size_t>(i)];
            const float is = ui.s(24), cy = r.center().y;
            const Rect icon{r.x + ui.s(12), cy - is * 0.5f, is, is};
            const float tx = icon.right() + ui.s(14), right = r.right() - ui.s(14);
            if (g.section >= 0) {
                const adminnav::Section& s = sections_[static_cast<size_t>(g.section)];
                lineicon::draw(ui, s.glyph, icon, sel ? ui.theme().accent : ui.theme().textDim);
                // Its group at the right when there is room for both, its label before it.
                const std::string group = adminnav::groupLabel(s.group);
                const float gw = ui.text().measure(group, FontFace::Body, ui.s(15)).x;
                const bool showGroup = tx + ui.text().measure(s.label, FontFace::Bold, ui.s(18)).x + ui.s(20) + gw <= right;
                const float room = (showGroup ? right - gw - ui.s(20) : right) - tx;
                const float fs = ui.fitFont(s.label, FontFace::Bold, 18, room, 0.8f);
                ui.label(ui.elide(s.label, FontFace::Bold, fs, room), {tx, cy}, fs, sel ? Color::white() : ui.theme().text, Align::Left, FontFace::Bold,
                         VAlign::Middle);
                if (showGroup) ui.label(group, {right, cy}, 15, ui.theme().textDim, Align::Right, FontFace::Body, VAlign::Middle);
            } else {
                lineicon::draw(ui, "players", icon, sel ? ui.theme().accent : ui.theme().textDim);
                // « Rechercher le joueur » then the pseudonym as typed (never translated).
                const std::string lead = "Rechercher le joueur";
                const float lw = std::min((right - tx) * 0.6f, ui.text().measure(lead, FontFace::Body, ui.s(18)).x);
                ui.label(ui.elide(lead, FontFace::Body, 18, lw + 1.0f), {tx, cy}, 18, ui.theme().text, Align::Left, FontFace::Body, VAlign::Middle);
                const float px = tx + lw + ui.s(10), room = right - px;
                if (room > ui.s(30)) {
                    i18n::Verbatim typed;
                    ui.label(ui.elide("« " + g.player + " »", FontFace::Bold, 18, room), {px, cy}, 18, ui.theme().accent, Align::Left, FontFace::Bold,
                             VAlign::Middle);
                }
            }
        }
        if (scroll) ui.endScroll();
        {
            const std::string hint = "Entrée ou A : ouvrir · ↑ ↓ : choisir · Échap ou B : fermer";
            const float fs = ui.fitFont(hint, FontFace::Body, 14, L.hint.w, 0.8f);
            ui.label(ui.elide(hint, FontFace::Body, fs, L.hint.w), {L.hint.x, L.hint.center().y}, fs, ui.theme().textDim, Align::Left, FontFace::Body,
                     VAlign::Middle);
        }
        const bool outside = !first && in.mousePressed(SDL_BUTTON_LEFT) && !L.box.contains(in.mousePos());
        if (first) chosen = -1;
        if (chosen >= 0 && chosen < n) {
            const adminnav::GotoResult g = res[static_cast<size_t>(chosen)];
            if (g.section >= 0) {
                go(sections_[static_cast<size_t>(g.section)].id);
                closeGoto("admin/nav/" + sections_[static_cast<size_t>(g.section)].id);
            } else {
                // Joueurs, searched for that pseudonym (the only player found is shown in the sheet).
                search_ = g.player;
                searchDirty_ = false;
                filter_ = 0;
                offset_ = 0;
                autoSelect_ = true;
                loadPlayers();
                go("players");
                closeGoto("admin/nav/players");
            }
        } else if (!first && ((typing && in.keyPressed(SDL_SCANCODE_ESCAPE)) || ui.backPressed() || outside)) {
            closeGoto();
        }
        ui.popId();
    }

    void leave() {
        if (left_) return;
        left_ = true;
        g_.app.switchScene(makeMainMenu(g_), 0.2f);
    }

    void say(const std::string& m, bool error) {
        status_ = m;
        statusError_ = error;
        statusT_ = g_.ui.time();
    }
    /// The server answered « unknown route »: this account is no longer admin.
    bool lostRole(const ApiResult& r) {
        if (r.status != 404 || r.code != "NOT_FOUND") return false;
        g_.online.refreshProfile();
        leave();
        return true;
    }

    void reloadAll() {
        loadPlayers();
        loadAdmins();
        // The moderation's counts (its entry's badge, the dashboard's card), unless the section shown reads them itself.
        if (current() != "moderation" && current() != "dashboard") moderation_.loadSummary();
        const Hooks& h = hooks_[static_cast<size_t>(section_)];
        if (h.enter) h.enter(true);
    }

    /// ADMINISTRATION › Assets › « Fiche » of a native enemy: its page in « Ennemis ».
    void showEnemy(const std::string& id) {
        openSection(adminnav::indexOf(sections_, "enemies"));
        enemies_.show(id);
    }

    void loadPlayers() {
        std::string path = std::string("/api/v1/admin/players?limit=50&filter=") + kFilters[filter_] + "&offset=" + std::to_string(offset_);
        if (search_.size() >= 2) path += "&q=" + online::encodeQueryValue(search_);
        int gen = ++playersGen_;
        busy_ = true;
        g_.online.get(path, OnlineService::guard(life_, [this, gen](const ApiResult& r) {
                          if (gen != playersGen_) return;
                          busy_ = false;
                          if (lostRole(r)) return;
                          if (!r.ok) {
                              // Nothing read yet: the list says why (the figures of before stay otherwise).
                              if (!loadedPlayers_)
                                  playersError_ = r.networkFailure() ? std::string("Serveur injoignable : rien n'a pu être lu.")
                                                  : r.message.empty() ? std::string("Refusé par le serveur.") : r.message;
                              return say(r.message, true);
                          }
                          players_ = r.data;
                          loadedPlayers_ = true;
                          playersError_.clear();
                          refreshSelected();
                          const Json rows = players_.value("players", Json::array());
                          if (autoSelect_) {
                              autoSelect_ = false;
                              if (rows.is_array() && rows.size() == 1) select(rows[0], "r");
                          }
                          if (autoConfirm_) {
                              autoConfirm_ = false;
                              for (const auto& p : rows)
                                  if (jstr(p, "id") != g_.online.playerId()) {
                                      select(p, "r");
                                      askRole(p);
                                      break;
                                  }
                          }
                      }),
                      false);
    }

    void loadAdmins() {
        g_.online.get("/api/v1/admin/players?limit=100&filter=admins", OnlineService::guard(life_, [this](const ApiResult& r) {
                          if (lostRole(r)) return;
                          if (!r.ok) return;
                          admins_ = jfield(r.data, "players", Json::array());
                          refreshSelected();
                      }),
                      false);
    }

    void loadLog(bool more) {
        std::string path = std::string("/api/v1/admin/log?limit=50&kind=") + kKinds[kind_];
        if (actor_ > 0 && actor_ - 1 < static_cast<int>(admins_.size())) path += "&actor=" + jstr(admins_[actor_ - 1], "id");
        int offset = more ? static_cast<int>(log_.size()) : 0;
        if (offset > 0) path += "&offset=" + std::to_string(offset);
        int gen = ++logGen_;
        g_.online.get(path, OnlineService::guard(life_, [this, gen, more](const ApiResult& r) {
                          if (gen != logGen_) return;
                          if (lostRole(r)) return;
                          if (!r.ok) return say(r.message, true);
                          Json list = jfield(r.data, "entries", Json::array());
                          if (!more) log_ = Json::array();
                          for (auto& e : list) log_.push_back(e);
                          logMore_ = jget<bool>(r.data, "has_more", false);
                          loadedLog_ = true;
                      }),
                      false);
    }

    /// A row of small buttons, the chosen one highlighted; returns the right edge.
    float chips(const std::string& id, float x, float y, float h, const std::vector<std::string>& labels, int& active, float maxRight = 0.0f) {
        UIContext& ui = g_.ui;
        // The row never passes `maxRight`: the labels get smaller (down to 12) until it fits.
        int font = 16;
        auto rowWidth = [&](int f) {
            float w = 0.0f;
            for (const std::string& l : labels) w += ui.text().measure(l, FontFace::Bold, ui.s(static_cast<float>(f))).x + ui.s(36) + ui.s(8);
            return w - ui.s(8);
        };
        while (maxRight > 0.0f && font > 12 && x + rowWidth(font) > maxRight) --font;
        for (size_t i = 0; i < labels.size(); ++i) {
            UIContext::ButtonStyle st;
            st.small = true;
            st.selected = static_cast<int>(i) == active;
            st.fontSize = font;
            float w = ui.text().measure(labels[i], FontFace::Bold, ui.s(static_cast<float>(font))).x + ui.s(36);
            if (cframe::button(ui, id + std::to_string(i), {x, y, w, h}, labels[i], st)) active = static_cast<int>(i);
            x += w + ui.s(8);
        }
        return x - ui.s(8);
    }

    // ------------------------------------------------------------- Joueurs
    // The list (who, where, present or not, last seen, game version, role) and, beside it, the sheet of the player
    // chosen in it: everything the server sends about the account, and what can be done for it.
    static constexpr int kColumns = 6;
    struct Columns {
        float x[kColumns + 1];
    };
    Columns columns(const Rect& r) const {
        static const float share[kColumns] = {0.33f, 0.13f, 0.16f, 0.15f, 0.13f, 0.10f};
        Columns c{};
        c.x[0] = r.x;
        for (int i = 0; i < kColumns; ++i) c.x[i + 1] = c.x[i] + r.w * share[i];
        return c;
    }

    void drawPlayers(const Rect& in) {
        UIContext& ui = g_.ui;
        ui.pushId("players");
        float y = in.y, fh = ui.s(46);
        std::string before = search_;
        const float searchW = std::min(ui.s(420), in.w * 0.3f);
        ui.textField("search", {in.x, y, searchW, fh}, search_, "Rechercher un pseudo (2 lettres au moins)", 20);
        if (search_ != before) {
            searchDirty_ = true;
            searchT_ = ui.time();
        }
        int filter = filter_;
        float chipsRight = chips("filter", in.x + searchW + ui.s(16), y, fh, {"Tous", "Admins", "En ligne"}, filter, in.right() - ui.s(220));
        if (filter != filter_) {
            filter_ = filter;
            offset_ = 0;
            loadPlayers();
        }
        {
            std::string info;
            if (loadedPlayers_) {
                int total = jget<int>(players_, "total", 0), all = jget<int>(players_, "players_total", 0), adm = jget<int>(players_, "admins_total", 0);
                info = std::to_string(total) + (total > 1 ? " joueurs trouvés" : " joueur trouvé") + " sur " + std::to_string(all) + " · " +
                       std::to_string(adm) + (adm > 1 ? " admins" : " admin");
            } else {
                info = playersError_.empty() ? "Chargement…" : playersError_;
            }
            float room = in.right() - chipsRight - ui.s(20);
            float fs = ui.fitFont(info, FontFace::Body, 16, room);
            ui.label(ui.elide(info, FontFace::Body, fs, room), {in.right(), y + fh * 0.5f}, fs, playersError_.empty() ? ui.theme().textDim : ui.theme().danger,
                     Align::Right, FontFace::Body, VAlign::Middle);
        }
        y += fh + ui.s(14);

        // The sheet at the right, the lists in what it leaves.
        const float sheetW = std::clamp(in.w * 0.3f, ui.s(360), ui.s(460));
        const Rect sheet{in.right() - sheetW, y, sheetW, in.bottom() - y};
        const Rect left{in.x, y, sheet.x - ui.s(18) - in.x, in.bottom() - y};
        drawSheet(sheet);

        // The admins, always listed at the bottom; the results above them.
        int nAdmins = static_cast<int>(admins_.size());
        float rowH = ui.s(52), gap = ui.s(6), pagerH = ui.s(44);
        float adminsH = ui.s(36) + std::min(3, std::max(1, nAdmins)) * (rowH + gap);
        Rect results{left.x, y, left.w, left.bottom() - pagerH - ui.s(14) - adminsH - ui.s(10) - y};
        drawHeader({results.x, results.y, results.w - ui.s(16), ui.s(26)});
        Rect list{results.x, results.y + ui.s(30), results.w, results.h - ui.s(30)};
        const Json& rows = players_.is_object() ? players_["players"] : Json();
        int n = rows.is_array() ? static_cast<int>(rows.size()) : 0;
        if (n == 0) {
            const std::string t = !playersError_.empty() ? playersError_ : loadedPlayers_ ? "Aucun joueur ne correspond." : "Chargement…";
            const float fs = ui.fitFont(t, FontFace::Body, 18, list.w - ui.s(20), 0.8f);
            ui.label(ui.elide(t, FontFace::Body, fs, list.w - ui.s(20)), {list.center().x, list.y + ui.s(40)}, fs,
                     playersError_.empty() ? ui.theme().textDim : ui.theme().danger, Align::Center, FontFace::Body, VAlign::Middle);
        }
        // 2.75: the chosen player's latest levels unfold under its row (« Niveaux joués »), the rows after it lower.
        float listH = 0.0f;
        for (int i = 0; i < n; ++i) listH += rowH + gap + levelsHeight(rows[i], "r");
        ui.beginScroll("list", list, listH);
        float ry = list.y - ui.scrollOffset();
        for (int i = 0; i < n; ++i) {
            const Rect row{list.x, ry, list.w - ui.s(16), rowH};
            drawPlayerRow(rows[i], row, "r");
            const float extra = levelsHeight(rows[i], "r");
            if (extra > 0.0f) drawLevels(rows[i], {row.x + ui.s(24), row.bottom() + ui.s(4), row.w - ui.s(24), extra - ui.s(4)});
            ry += rowH + gap + extra;
        }
        ui.endScroll();

        // Admins
        float ay = results.bottom() + ui.s(10);
        ui.label("Admins", {left.x, ay + ui.s(14)}, 19, ui.theme().accent, Align::Left, FontFace::Bold, VAlign::Middle);
        float aw = ui.text().measure("Admins", FontFace::Bold, ui.s(19)).x;
        {
            const std::string t = "toujours affichés ici, recherche ou pas";
            const float room = left.w - aw - ui.s(14);
            ui.label(ui.elide(t, FontFace::Body, 15, room), {left.x + aw + ui.s(14), ay + ui.s(14)}, 15, ui.theme().textDim, Align::Left, FontFace::Body,
                     VAlign::Middle);
        }
        Rect alist{left.x, ay + ui.s(36), left.w, adminsH - ui.s(36)};
        float adminsListH = 0.0f;
        for (int i = 0; i < nAdmins; ++i) adminsListH += rowH + gap + levelsHeight(admins_[i], "a");
        ui.beginScroll("admins", alist, adminsListH);
        float ay2 = alist.y - ui.scrollOffset();
        for (int i = 0; i < nAdmins; ++i) {
            const Rect row{alist.x, ay2, alist.w - ui.s(16), rowH};
            drawPlayerRow(admins_[i], row, "a");
            const float extra = levelsHeight(admins_[i], "a");
            if (extra > 0.0f) drawLevels(admins_[i], {row.x + ui.s(24), row.bottom() + ui.s(4), row.w - ui.s(24), extra - ui.s(4)});
            ay2 += rowH + gap + extra;
        }
        ui.endScroll();

        // Pager
        float py = left.bottom() - pagerH;
        float bw = std::min(ui.s(170), left.w * 0.2f);
        UIContext::ButtonStyle st;
        st.small = true;
        st.enabled = offset_ > 0 && !busy_;
        float hintRoom = left.w - 2 * bw - ui.s(40);
        std::string hint = "Clic, Entrée ou A sur une ligne : sa fiche à droite · clic sur un pseudo : son profil";
        float hs = ui.fitFont(hint, FontFace::Body, 15, hintRoom);
        ui.label(ui.elide(hint, FontFace::Body, hs, hintRoom), {left.x, py + pagerH * 0.5f}, hs, ui.theme().textDim, Align::Left, FontFace::Body,
                 VAlign::Middle);
        if (cframe::button(ui, "prev", {left.right() - 2 * bw - ui.s(10), py, bw, pagerH}, "Précédents", st)) {
            offset_ = std::max(0, offset_ - 50);
            loadPlayers();
        }
        st.enabled = jget<bool>(players_, "has_more", false) && !busy_;
        if (cframe::button(ui, "next", {left.right() - bw, py, bw, pagerH}, "Suivants", st)) {
            offset_ += 50;
            loadPlayers();
        }
        ui.popId();
    }

    void drawHeader(const Rect& r) {
        UIContext& ui = g_.ui;
        Columns c = columns(r);
        static const char* titles[] = {"Joueur", "Pays", "Présence", "Dernière activité", "Version du jeu", "Rôle"};
        for (int i = 0; i < kColumns; ++i) {
            float room = c.x[i + 1] - c.x[i] - ui.s(14);
            std::string t = ui.elide(titles[i], FontFace::Bold, 14, room);
            ui.label(t, {c.x[i] + ui.s(12), r.y + r.h * 0.5f}, 14, ui.theme().textDim, Align::Left, FontFace::Bold, VAlign::Middle);
            if (i == 4) {
                // 2.51: « NOUVEAU » after the title of the version column, only when it fits whole.
                float tw = ui.text().measure(t, FontFace::Bold, ui.s(14)).x;
                Rect tr{c.x[i] + ui.s(12), r.y, tw, r.h};
                float pw = ui.newPillWidth(true);
                bool fits = tr.right() + ui.s(6) + pw <= c.x[i + 1] - ui.s(2);
                if (ui.newBadge("hdrversion", tr, "admin.players.version", false, true) && fits)
                    ui.drawNewPill(tr.right() + ui.s(6) + pw, r.y + r.h * 0.5f, true);
            }
        }
    }

    void cell(const Columns& c, int col, const Rect& row, const std::string& t, Color color, FontFace face = FontFace::Body) {
        UIContext& ui = g_.ui;
        float room = c.x[col + 1] - c.x[col] - ui.s(16);
        ui.label(ui.elide(t, face, 16, room), {c.x[col] + ui.s(12), row.y + row.h * 0.5f}, 16, color, Align::Left, face, VAlign::Middle);
    }

    /// 2.51: the game version the player's client declared last (header X-Cosmic-Client), « à jour »
    /// or « ancienne » against the latest published installer (the date is in « Ordinateur »).
    void drawVersionCell(const Columns& c, int col, const Rect& row, const Json& p) {
        UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
        const std::string v = jstr(p, "client_version");
        const std::string latest = jstr(players_, "latest_client_version");
        if (v.empty()) {
            cell(c, col, row, "inconnue", ui.theme().textDim);
            return;
        }
        const bool old = !latest.empty() && versionNewer(latest, v);
        const std::string tag = latest.empty() ? "" : (old ? "ancienne" : "à jour");
        const float x = c.x[col] + ui.s(12), room = c.x[col + 1] - c.x[col] - ui.s(16);
        const float vw = std::min(room, ui.text().measure(v, FontFace::Bold, ui.s(16)).x);
        const Color tagColor = old ? ui.theme().warm : ui.theme().accent;
        ui.label(ui.elide(v, FontFace::Bold, 16, room), {x, row.y + row.h * 0.5f}, 16, ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
        // The tag goes after the number only when it fits whole; otherwise it is left out (the sheet still says it).
        if (!tag.empty()) {
            const float tw = ui.text().measure(tag, FontFace::Bold, ui.s(12)).x + ui.s(12);
            Rect pr{x + vw + ui.s(6), row.y + row.h * 0.5f - ui.s(10), tw, ui.s(20)};
            if (pr.right() <= c.x[col + 1] - ui.s(4)) {
                art.panel(pr, ui.s(10), tagColor.withAlphaF(0.16f));
                ui.label(tag, {pr.center().x, pr.center().y}, 12, tagColor, Align::Center, FontFace::Bold, VAlign::Middle);
            }
        }
    }

    /// The sentence of the « Ordinateur » window about the game version (2.51).
    std::string versionSentence(const Json& p) const {
        const std::string v = jstr(p, "client_version");
        if (v.empty()) return "Version du jeu : inconnue (aucune connexion depuis la version 2.51).";
        const std::string latest = jstr(players_, "latest_client_version");
        std::string t = "Version du jeu installée : " + v + " (déclarée par son jeu " + OnlineUi::ageOf(jstr(p, "client_version_at")) + ")";
        if (latest.empty()) return t + ".";
        return t + (versionNewer(latest, v) ? ", la dernière publiée est la " + latest + "." : ", c'est la dernière publiée.");
    }

    /// A player's row: chosen (click, Entrée, A) its sheet is shown beside the list; its pseudonym and its avatar open
    /// its profile (mouse).
    void drawPlayerRow(const Json& p, const Rect& row, const std::string& prefix) {
        UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
        std::string id = jstr(p, "id");
        bool me = id == g_.online.playerId();
        bool admin = jstr(p, "role") == "admin";
        bool rowHov = false;
        if (ui.hotspot("row" + prefix + id, row, &rowHov)) select(p, prefix);
        const bool foc = ui.focused("row" + prefix + id), sel = id == selectedId_;
        Color bgc = admin ? Color{30, 26, 22, 235} : Color{18, 26, 50, 235};
        if (rowHov || foc) bgc = admin ? Color{42, 36, 28, 245} : Color{26, 38, 72, 245};
        art.panel(row, ui.s(8), bgc);
        if (sel) {
            art.panel(row, ui.s(8), ui.theme().accent.withAlphaF(0.12f));
            art.panel({row.x, row.y + ui.s(8), ui.s(3), row.h - ui.s(16)}, ui.s(1.5f), ui.theme().accent);
        }
        if (foc) art.rim(row, ui.s(8), ui.theme().accent.withAlphaF(0.85f), std::max(1.0f, ui.s(1.5f)));
        Columns c = columns(row);
        // Player: avatar, name (opens the profile), « vous ».
        float av = row.h - ui.s(14);
        Rect ar{row.x + ui.s(12), row.y + ui.s(7), av, av};
        ui_.drawAvatar(jstr(p, "avatar", "avatar_01"), id, ar);
        std::string pres = jstr(p, "presence");
        if (pres == "online" || pres == "away" || pres == "hidden") {
            float rad = std::max(ui.s(5), av * 0.14f);
            drawPresenceDot(ui, {ar.right() - rad * 0.6f, ar.bottom() - rad * 0.6f}, rad, pres, ui.s(2));
        }
        float nx = ar.right() + ui.s(12);
        // 2.75: a profile that is not public: « profil masqué » (administrators only, for moderation).
        const bool profHidden = jget<bool>(p, "profile_hidden", false), presHidden = jget<bool>(p, "presence_hidden", false);
        const std::string tag = me ? "vous" : profHidden ? "profil masqué" : "";
        float pillW = tag.empty() ? 0.0f : ui.text().measure(i18n::tr(tag), FontFace::Bold, ui.s(13)).x + ui.s(18);
        if (!tag.empty() && pillW > (c.x[1] - nx) * 0.55f) pillW = 0.0f;  // no room: the presence column says it instead
        float room = c.x[1] - nx - ui.s(10) - (pillW > 0.0f ? pillW + ui.s(8) : 0.0f);
        std::string name;
        float nw = 0.0f;
        {
            i18n::Verbatim pseudo;  // the pseudonym as its player chose it
            name = ui.elide(jstr(p, "username"), FontFace::Bold, 17, room);
            nw = ui.text().measure(name, FontFace::Bold, ui.s(17)).x;
        }
        Rect nameR{nx, row.y, nw, row.h};
        bool hov = false;
        if (ui.mouseClick("name" + prefix + id, nameR, &hov)) g_.app.pushScene(makePlayerProfile(g_, id));
        {
            i18n::Verbatim pseudo;
            ui.label(name, {nx, row.y + row.h * 0.5f}, 17, hov ? ui.theme().accent : ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
        }
        if (pillW > 0.0f) {
            const Color tc = me ? ui.theme().warm : ui.theme().textDim;
            Rect pr{nx + nw + ui.s(8), row.y + row.h * 0.5f - ui.s(11), pillW, ui.s(22)};
            art.panel(pr, ui.s(11), tc.withAlphaF(0.16f));
            art.rim(pr, ui.s(11), tc, ui.s(1));
            ui.label(tag, {pr.center().x, pr.center().y}, 13, tc, Align::Center, FontFace::Bold, VAlign::Middle);
        }
        std::string country = jstr(p, "country_code");
        cell(c, 1, row, country.empty() ? "masqué" : ui_.countryName(country), country.empty() ? ui.theme().textDim : ui.theme().text);
        {
            float dx = c.x[2] + ui.s(12);
            drawPresenceDot(ui, {dx + ui.s(5), row.y + row.h * 0.5f}, ui.s(5), pres, 0.0f);
            float r2 = c.x[3] - dx - ui.s(30);
            // 2.75: the real state of a hidden presence, marked (the server sends it to administrators only).
            const std::string pt = std::string(presenceText(pres)) + (presHidden ? " · masquée" : "") + (profHidden && pillW <= 0.0f ? " · profil masqué" : "");
            ui.label(ui.elide(pt, FontFace::Body, 16, r2), {dx + ui.s(16), row.y + row.h * 0.5f}, 16,
                     pres == "hidden" || presHidden ? ui.theme().textDim : ui.theme().text, Align::Left, FontFace::Body, VAlign::Middle);
        }
        std::string seen = jstr(p, "last_seen_at");
        // 2.76.2: the French text, translated whole when drawn (a translated piece in it stayed English in French terms).
        cell(c, 3, row, seen.empty() ? "masquée" : OnlineUi::ageOf(seen) + (presHidden ? " · masquée" : ""), seen.empty() ? ui.theme().textDim : ui.theme().text);
        drawVersionCell(c, 4, row, p);
        cell(c, 5, row, admin ? "admin" : "joueur", admin ? ui.theme().warm : ui.theme().text, admin ? FontFace::Bold : FontFace::Body);
    }

    /// The player whose sheet is shown (`prefix`: the list its row is in, for its levels unfolded under it).
    void select(const Json& p, const std::string& prefix) {
        const std::string id = jstr(p, "id");
        if (!expanded_.empty() && expanded_ != prefix + id) expanded_.clear();
        selectedId_ = id;
        selected_ = p;
        selPrefix_ = prefix;
    }

    /// The sheet's player as the lists read again know it (its role changed, its presence…).
    void refreshSelected() {
        if (selectedId_.empty()) return;
        const Json& rows = players_.is_object() ? players_["players"] : Json();
        if (rows.is_array())
            for (const Json& p : rows)
                if (jstr(p, "id") == selectedId_) {
                    selected_ = p;
                    return;
                }
        for (const Json& p : admins_)
            if (jstr(p, "id") == selectedId_) {
                selected_ = p;
                return;
            }
    }

    /// The sheet of the chosen player: who, the account's state, where it plays from, its game, what it published;
    /// then what can be done (its profile, its levels played, its role, its computer, its data moved, a gift).
    void drawSheet(const Rect& r) {
        UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
        art.panel(r, ui.s(12), Color{12, 19, 40, 235});
        art.rim(r, ui.s(12), ui.theme().accent.withAlphaF(0.22f), std::max(1.0f, ui.s(1.0f)));
        const float pad = ui.s(18);
        const Rect in{r.x + pad, r.y + pad, r.w - 2.0f * pad, r.h - 2.0f * pad};
        if (!selected_.is_object()) {
            const std::string t = "Choisissez un joueur dans la liste : sa fiche s'affiche ici, avec ce que vous pouvez faire pour lui.";
            ui.labelWrapped(t, {in.x, in.y + ui.s(6)}, in.w, 17, ui.theme().textDim);
            return;
        }
        const Json& p = selected_;
        const std::string id = jstr(p, "id"), name = jstr(p, "username");
        const bool me = id == g_.online.playerId(), admin = jstr(p, "role") == "admin";
        // The facts, a label and its value each.
        struct Fact {
            std::string label, value;
            Color color;
            bool verbatim = false;
        };
        std::vector<Fact> facts;
        {
            const std::string status = jstr(p, "account_status", "active"), closed = jstr(p, "closed_at");
            if (!closed.empty()) facts.push_back({"Compte", "fermé le " + dayText(closed) + " : données migrées vers un autre compte", ui.theme().warm});
            else if (status == "suspended") facts.push_back({"Compte", "suspendu", ui.theme().danger});
            else if (status == "active") facts.push_back({"Compte", "actif", ui.theme().success});
            else facts.push_back({"Compte", "inactif", ui.theme().textDim});
            const std::string pres = jstr(p, "presence");
            const bool presHidden = jget<bool>(p, "presence_hidden", false);
            facts.push_back({"Présence", std::string(presenceText(pres)) + (presHidden ? " · masquée" : ""),
                             pres == "online" ? ui.theme().success : ui.theme().text});
            const std::string seen = jstr(p, "last_seen_at");
            facts.push_back({"Dernière activité", seen.empty() ? "masquée" : OnlineUi::ageOf(seen), seen.empty() ? ui.theme().textDim : ui.theme().text});
            const std::string country = jstr(p, "country_code");
            facts.push_back({"Pays", country.empty() ? "masqué" : ui_.countryName(country), country.empty() ? ui.theme().textDim : ui.theme().text});
            facts.push_back({"Inscrit le", dayText(jstr(p, "created_at")), ui.theme().text});
            const std::string v = jstr(p, "client_version"), latest = jstr(players_, "latest_client_version");
            if (v.empty()) facts.push_back({"Version du jeu", "inconnue", ui.theme().textDim});
            else if (latest.empty()) facts.push_back({"Version du jeu", v, ui.theme().text, true});
            else if (versionNewer(latest, v)) facts.push_back({"Version du jeu", v + " · ancienne (dernière : " + latest + ")", ui.theme().warm});
            else facts.push_back({"Version du jeu", v + " · à jour", ui.theme().accent});
            const int made = jget<int>(p, "creations", 0);
            facts.push_back({"Niveaux publiés", made == 0 ? std::string("aucun") : std::to_string(made), made == 0 ? ui.theme().textDim : ui.theme().text});
            facts.push_back({"Profil", jget<bool>(p, "profile_hidden", false) ? "masqué" : "public", ui.theme().text});
        }
        // The actions, one under the other.
        struct SheetAction {
            std::string id, label;
            bool enabled = true, selected = false, danger = false;
        };
        std::vector<SheetAction> actions;
        actions.push_back({"profile", "Voir le profil"});
        actions.push_back({"levels", "Niveaux joués", true, expanded_ == selPrefix_ + id});
        actions.push_back({"role", admin ? "Retirer le rôle admin…" : "Donner le rôle admin…", !me && !busyRole_, false, admin});
        actions.push_back({"device", "Ordinateur…"});
        if (g_.migration.available()) actions.push_back({"migrate", "Migrer les données…"});
        const bool usable = jstr(p, "account_status", "active") == "active" && jstr(p, "closed_at").empty();
        actions.push_back({"gift", "Envoyer un cadeau…", usable});

        const float headH = ui.s(76), factH = ui.s(30), btnH = ui.s(44), btnGap = ui.s(8);
        const float content = headH + ui.s(8) + static_cast<float>(facts.size()) * factH + ui.s(18) + ui.s(28) +
                              static_cast<float>(actions.size()) * (btnH + btnGap) + (me ? ui.s(26) : 0.0f);
        const bool scroll = content > in.h + 0.5f;
        ui.pushId("sheet");
        if (scroll) ui.beginScroll("view", in, content);
        const float w = in.w - (scroll ? ui.s(16) : 0.0f);
        float y = in.y - (scroll ? ui.scrollOffset() : 0.0f);
        // Who: the avatar, the pseudonym, its role and tags.
        {
            const float av = ui.s(64);
            const Rect ar{in.x, y + (headH - av) * 0.5f, av, av};
            ui_.drawAvatar(jstr(p, "avatar", "avatar_01"), id, ar);
            const float tx = ar.right() + ui.s(14), room = in.x + w - tx;
            {
                i18n::Verbatim pseudo;
                const float fs = ui.fitFont(name, FontFace::Bold, 24, room, 0.7f);
                ui.label(ui.elide(name, FontFace::Bold, fs, room), {tx, y + headH * 0.32f}, fs, ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
            }
            std::string tags = admin ? "admin" : "joueur";
            if (me) tags += " · vous";
            if (jget<bool>(p, "profile_hidden", false)) tags += " · profil masqué";
            const float fs = ui.fitFont(tags, FontFace::Bold, 15, room, 0.8f);
            ui.label(ui.elide(tags, FontFace::Bold, fs, room), {tx, y + headH * 0.72f}, fs, admin ? ui.theme().warm : ui.theme().textDim, Align::Left,
                     FontFace::Bold, VAlign::Middle);
            y += headH + ui.s(8);
        }
        // The facts: the labels in a column as wide as the widest needs (at most 45 %), the values after.
        {
            float lw = 0.0f;
            for (const Fact& f : facts) lw = std::max(lw, ui.text().measure(f.label, FontFace::Body, ui.s(15)).x);
            lw = std::min(lw, w * 0.45f);
            for (const Fact& f : facts) {
                const float cy = y + factH * 0.5f;
                ui.label(ui.elide(f.label, FontFace::Body, 15, lw), {in.x, cy}, 15, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
                const float vx = in.x + lw + ui.s(14), room = in.x + w - vx;
                i18n::Verbatim v(f.verbatim);
                const float fs = ui.fitFont(f.value, FontFace::Bold, 15, room, 0.8f);
                ui.label(ui.elide(f.value, FontFace::Bold, fs, room), {vx, cy}, fs, f.color, Align::Left, FontFace::Bold, VAlign::Middle);
                y += factH;
            }
            y += ui.s(18);
        }
        ui.label("Actions", {in.x, y + ui.s(12)}, 16, ui.theme().accent, Align::Left, FontFace::Bold, VAlign::Middle);
        y += ui.s(28);
        for (const SheetAction& a : actions) {
            UIContext::ButtonStyle st;
            st.small = true;
            st.enabled = a.enabled;
            st.selected = a.selected;
            st.danger = a.danger;
            st.fontSize = ui.fitFont(a.label, FontFace::Bold, 17, w - ui.s(28), 0.7f);
            if (cframe::button(ui, a.id, {in.x, y, w, btnH}, ui.elide(a.label, FontFace::Bold, st.fontSize, w - ui.s(28)), st)) sheetAction(a.id, p);
            y += btnH + btnGap;
        }
        if (me) {
            const std::string t = "Votre propre rôle ne se change pas ici.";
            ui.label(ui.elide(t, FontFace::Body, 14, w), {in.x, y + ui.s(10)}, 14, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
        }
        if (scroll) ui.endScroll();
        ui.popId();
    }

    void sheetAction(const std::string& action, const Json& p) {
        const std::string id = jstr(p, "id");
        if (action == "profile") {
            g_.app.pushScene(makePlayerProfile(g_, id));
        } else if (action == "levels") {
            toggleLevels(p, selPrefix_);
        } else if (action == "role") {
            askRole(p);
        } else if (action == "device") {
            openDevice(p);
        } else if (action == "migrate") {
            g_.app.pushScene(makeAdminMigration(g_, p));  // 2.50: the data of this player moved to another account
        } else if (action == "gift") {
            // ADMINISTRATION › Cadeaux, the player among the chosen ones: the rewards and the message are still to choose.
            gifts_.choosePlayer(id, jstr(p, "username"));
            go("gifts");
            say("« " + jstr(p, "username") + " » est parmi les joueurs choisis : choisissez les récompenses, puis « Envoyer ».", false);
        }
    }

    // ------------------------------------------------------------- 2.75: latest levels played

    void toggleLevels(const Json& p, const std::string& prefix) {
        const std::string key = prefix + jstr(p, "id");
        if (expanded_ == key) {
            expanded_.clear();
            return;
        }
        expanded_ = key;
        levelsOffset_ = 0;
        loadLevels(jstr(p, "id"));
    }

    void loadLevels(const std::string& id) {
        levelsFor_ = id;
        levelsData_ = Json();
        levelsError_.clear();
        g_.online.get("/api/v1/admin/players/" + id + "/levels?limit=10&offset=" + std::to_string(levelsOffset_),
                      OnlineService::guard(life_, [this, id](const ApiResult& r) {
                          if (levelsFor_ != id) return;
                          if (lostRole(r)) return;
                          if (!r.ok) {
                              levelsError_ = r.message;
                              return;
                          }
                          levelsData_ = r.data;
                      }),
                      false);
    }

    /// The height of the levels unfolded under a row (0 when folded): a title, a line per level, the pager.
    float levelsHeight(const Json& p, const std::string& prefix) const {
        if (expanded_ != prefix + jstr(p, "id")) return 0.0f;
        const UIContext& ui = g_.ui;
        const Json list = levelsData_.is_object() ? levelsData_.value("levels", Json::array()) : Json::array();
        const int n = list.is_array() ? static_cast<int>(list.size()) : 0;
        const bool pager = levelsOffset_ > 0 || jget<bool>(levelsData_, "has_more", false);
        return ui.s(46) + ui.s(26) + static_cast<float>(std::max(1, n)) * ui.s(34) + (pager ? ui.s(46) : 0.0f) + ui.s(14);
    }

    /// The player's latest levels played, newest first (the server's: the time the game reported per level,
    /// the best attempt and the attempts sent, its replay): « Regarder » when it can be watched.
    void drawLevels(const Json& p, const Rect& r) {
        UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
        art.panel(r, ui.s(8), Color{12, 18, 38, 240});
        art.rim(r, ui.s(8), ui.theme().accent.withAlpha(90), ui.s(1));
        const float x = r.x + ui.s(14), w = r.w - ui.s(28);
        float y = r.y + ui.s(8);
        const int total = jget<int>(levelsData_, "total", 0);
        std::string title = "Derniers niveaux joués par " + jstr(p, "username");
        if (levelsData_.is_object()) title += " · " + std::to_string(total) + (total > 1 ? " niveaux" : " niveau");
        const float tf = ui.fitFont(title, FontFace::Bold, 16, w);
        ui.label(ui.elide(title, FontFace::Bold, tf, w), {x, y + ui.s(14)}, tf, ui.theme().accent, Align::Left, FontFace::Bold, VAlign::Middle);
        y += ui.s(34);
        const Json list = levelsData_.is_object() ? levelsData_.value("levels", Json::array()) : Json::array();
        if (!levelsError_.empty() || !list.is_array() || list.empty()) {
            const std::string t = !levelsError_.empty() ? levelsError_ : !levelsData_.is_object() ? "Chargement…" : "Aucun niveau joué connu du serveur.";
            const float fs = ui.fitFont(t, FontFace::Body, 15, w);
            ui.label(ui.elide(t, FontFace::Body, fs, w), {x, y + ui.s(22)}, fs, levelsError_.empty() ? ui.theme().textDim : ui.theme().danger, Align::Left,
                     FontFace::Body, VAlign::Middle);
            return;
        }
        // Columns: level, played on, best (time or progress), attempts, replay.
        static const float share[5] = {0.34f, 0.17f, 0.27f, 0.10f, 0.12f};
        float cx[6];
        cx[0] = x;
        for (int i = 0; i < 5; ++i) cx[i + 1] = cx[i] + w * share[i];
        static const char* heads[5] = {"Niveau", "Joué le", "Meilleur : temps ou progression", "Tentatives", "Replay"};
        for (int i = 0; i < 5; ++i) {
            const float room = cx[i + 1] - cx[i] - ui.s(10);
            const float fs = ui.fitFont(heads[i], FontFace::Bold, 13, room);
            ui.label(ui.elide(heads[i], FontFace::Bold, fs, room), {cx[i], y + ui.s(10)}, fs, ui.theme().textDim, Align::Left, FontFace::Bold, VAlign::Middle);
        }
        y += ui.s(26);
        auto cell = [&](int i, const std::string& t, Color c, float cy, bool verbatim = false) {
            const float room = cx[i + 1] - cx[i] - ui.s(10);
            i18n::Verbatim v(verbatim);
            const float fs = ui.fitFont(t, FontFace::Body, 15, room);
            ui.label(ui.elide(t, FontFace::Body, fs, room), {cx[i], cy}, fs, c, Align::Left, FontFace::Body, VAlign::Middle);
        };
        for (const Json& l : list) {
            const float cy = y + ui.s(16);
            cell(0, jstr(l, "title"), ui.theme().text, cy);
            cell(1, dayText(jstr(l, "last_played_at")), ui.theme().text, cy);
            const Json& best = jfield(l, "best", Json());
            const int secs = jget<int>(l, "seconds", 0);
            std::string b;
            if (best.is_object()) {
                b = LevelTimer::format(static_cast<float>(jget<int64_t>(best, "time_ms", 0)) / 1000.0f);
                const int tot = jget<int>(best, "total_collectibles", 0);
                if (tot > 0) b += " · " + std::to_string(jget<int>(best, "collectibles", 0)) + " / " + std::to_string(tot);
                if (!jget<bool>(best, "verified", false)) b += " · " + i18n::tr("en vérification");
            } else {
                b = i18n::tr("aucun record") + " · " + std::to_string(std::max(1, secs / 60)) + " " + i18n::tr("min de jeu");
            }
            cell(2, b, best.is_object() ? ui.theme().text : ui.theme().textDim, cy, true);
            cell(3, std::to_string(jget<int>(l, "attempts", 0)), ui.theme().text, cy, true);
            const Json& rep = jfield(l, "replay", Json());
            const Rect bb{cx[4], y + ui.s(2), cx[5] - cx[4] - ui.s(4), ui.s(30)};
            // 2.75.3: an administrator also watches a replay not verified yet, or refused (`watchable`; its
            // status said while it plays); a technical impossibility keeps its reason.
            if (rep.is_object() && (jget<bool>(rep, "available", false) || jget<bool>(rep, "watchable", false))) {
                UIContext::ButtonStyle st;
                st.small = true;
                st.fontSize = 14;
                const std::string label = ui.elide("Regarder", FontFace::Bold, 14, bb.w - ui.s(12));
                if (cframe::button(ui, "watch" + jstr(rep, "record_id"), bb, label, st)) g_.app.pushScene(makeReplayViewer(g_, jstr(rep, "record_id")));
            } else {
                cell(4, rep.is_object() ? jstr(rep, "reason", "indisponible") : std::string("—"), ui.theme().textDim, cy);
            }
            y += ui.s(34);
        }
        if (levelsOffset_ > 0 || jget<bool>(levelsData_, "has_more", false)) {
            UIContext::ButtonStyle st;
            st.small = true;
            const float bw = std::min(ui.s(200), w * 0.4f);
            st.enabled = levelsOffset_ > 0;
            if (cframe::button(ui, "lnewer", {x, y + ui.s(6), bw, ui.s(36)}, "‹ Plus récents", st)) {
                levelsOffset_ = std::max(0, levelsOffset_ - 10);
                loadLevels(levelsFor_);
            }
            st.enabled = jget<bool>(levelsData_, "has_more", false);
            if (cframe::button(ui, "lolder", {x + w - bw, y + ui.s(6), bw, ui.s(36)}, "Plus anciens ›", st)) {
                levelsOffset_ += 10;
                loadLevels(levelsFor_);
            }
        }
    }

    // ------------------------------------------------------------- computer (2.47)
    void openDevice(const Json& p) {
        devicePlayer_ = p;
        deviceData_ = Json();
        loadDevice();
        g_.ui.setFocus("device/close");
    }

    void loadDevice() {
        const std::string id = jstr(devicePlayer_, "id");
        g_.online.get("/api/v1/admin/players/" + id + "/device", OnlineService::guard(life_, [this, id](const ApiResult& r) {
                          if (jstr(devicePlayer_, "id") != id) return;
                          if (lostRole(r)) return;
                          if (!r.ok) {
                              say(r.message, true);
                              devicePlayer_ = Json();
                              return;
                          }
                          deviceData_ = r.data;
                      }),
                      false);
    }

    void deviceAction(const Json& body, const std::string& done) {
        busyDevice_ = true;
        g_.online.send("POST", "/api/v1/admin/players/" + jstr(devicePlayer_, "id") + "/device", body,
                       OnlineService::guard(life_, [this, done](const ApiResult& r) {
                           busyDevice_ = false;
                           if (lostRole(r)) return;
                           if (!r.ok) return say(r.message, true);
                           say(done, false);
                           loadDevice();
                       }));
    }

    void drawDevice() {
        UIContext& ui = g_.ui;
        const std::string name = jstr(devicePlayer_, "username");
        ui.dim(Color{2, 4, 12, 185});
        Rect box{ui.screenW() * 0.5f - ui.s(400), ui.screenH() * 0.5f - ui.s(290), ui.s(800), ui.s(580)};
        cframe::panel(ui, box, true, 18);
        ui.pushId("device");
        float x = box.x + ui.s(32), w = box.w - ui.s(64), y = box.y + ui.s(28);
        std::string title = "Ordinateur de " + name;
        ui.label(title, {x, y + ui.s(16)}, ui.fitFont(title, FontFace::Title, 26, w), ui.theme().accent, Align::Left, FontFace::Title, VAlign::Middle);
        y += ui.s(52);
        if (!deviceData_.is_object()) {
            ui.label("Lecture…", {x, y + ui.s(10)}, 17, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
        } else {
            const Json& d = jfield(deviceData_, "device", Json());
            std::string bound = d.is_object() ? "Lié à « " + jstr(d, "name") + " » depuis le " + stampText(jstr(d, "bound_at")) + "."
                                              : std::string("Aucun ordinateur lié (le compte se liera à sa prochaine connexion).");
            if (jget<bool>(deviceData_, "rebind_allowed", false)) bound += " Délié : la prochaine connexion, depuis n'importe quel ordinateur, le liera de nouveau.";
            y += ui.labelWrapped(bound, {x, y}, w, 17, ui.theme().text).y + ui.s(8);
            y += ui.labelWrapped(versionSentence(devicePlayer_), {x, y}, w, 16, ui.theme().textDim).y + ui.s(14);
            ui.label("Tentatives refusées depuis un autre ordinateur", {x, y + ui.s(10)}, 16, ui.theme().textDim, Align::Left, FontFace::Bold, VAlign::Middle);
            y += ui.s(28);
            const Json& attempts = jfield(deviceData_, "attempts", Json::array());
            if (attempts.empty()) {
                ui.label("Aucune.", {x, y + ui.s(10)}, 16, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
                y += ui.s(30);
            }
            int shown = 0;
            for (const Json& a : attempts) {
                if (++shown > 5) break;
                std::string c = jstr(a, "country");
                std::string t = stampText(jstr(a, "created_at")) + (c.empty() ? std::string() : " · " + ui_.countryName(c));
                float bw = ui.s(250);
                ui.label(ui.elide(t, FontFace::Body, 16, w - bw - ui.s(12)), {x, y + ui.s(20)}, 16, ui.theme().text, Align::Left, FontFace::Body, VAlign::Middle);
                UIContext::ButtonStyle st;
                st.small = true;
                st.enabled = !busyDevice_;
                if (cframe::button(ui, "bind" + std::to_string(jget<int64_t>(a, "id", 0)), {x + w - bw, y, bw, ui.s(40)}, "Lier à cet ordinateur", st))
                    deviceAction(Json{{"action", "bind"}, {"attempt_id", jget<int64_t>(a, "id", 0)}}, name + " est lié à cet ordinateur.");
                y += ui.s(48);
            }
            y += ui.s(6);
            ui.labelWrapped("Chaque action est inscrite au Journal et le joueur reçoit une notification « Sécurité ».", {x, y}, w, 15, ui.theme().textDim);
        }
        float bh = ui.s(48), by = box.bottom() - bh - ui.s(24);
        UIContext::ButtonStyle un;
        un.danger = true;
        un.enabled = !busyDevice_ && deviceData_.is_object() && !jget<bool>(deviceData_, "rebind_allowed", false);
        if (cframe::button(ui, "unbind", {x, by, ui.s(330), bh}, "Délier (nouvel ordinateur autorisé)", un))
            deviceAction(Json{{"action", "unbind"}}, name + " est délié : sa prochaine connexion le liera de nouveau.");
        // 2.50: the data of this player moved to another account (when the server offers it).
        if (g_.migration.available()) {
            const float mx = x + ui.s(330) + ui.s(14), mw = box.right() - ui.s(32) - ui.s(170) - ui.s(14) - mx;
            UIContext::ButtonStyle ms;
            ms.enabled = !busyDevice_;
            ms.fontSize = ui.fitFont("Migrer les données…", FontFace::Bold, 20, mw - ui.s(24));
            if (mw > ui.s(120) && cframe::button(ui, "migrate", {mx, by, mw, bh}, "Migrer les données…", ms)) {
                const Json p = devicePlayer_;
                devicePlayer_ = Json();
                g_.app.pushScene(makeAdminMigration(g_, p));
            }
        }
        if (cframe::button(ui, "close", {box.right() - ui.s(32) - ui.s(170), by, ui.s(170), bh}, "Fermer") || ui.backPressed()) devicePlayer_ = Json();
        ui.popId();
    }

    void askRole(const Json& p) {
        confirmId_ = jstr(p, "id");
        confirmPlayer_ = p;
        g_.ui.setFocus("confirm/cancel");
    }

    void drawConfirm() {
        UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
        bool grant = jstr(confirmPlayer_, "role") != "admin";
        std::string name = jstr(confirmPlayer_, "username");
        ui.dim(Color{2, 4, 12, 185});
        Rect box{ui.screenW() * 0.5f - ui.s(340), ui.screenH() * 0.5f - ui.s(190), ui.s(680), ui.s(380)};
        Color edge = grant ? ui.theme().warm : ui.theme().danger;
        cframe::panel(ui, box, true, 18);
        art.rim(box, ui.s(18), edge.withAlphaF(0.8f), ui.s(1.5f));
        ui.pushId("confirm");
        float x = box.x + ui.s(32), w = box.w - ui.s(64), y = box.y + ui.s(30);
        std::string title = grant ? "Donner le rôle admin ?" : "Retirer le rôle admin ?";
        float ts = ui.fitFont(title, FontFace::Title, 26, w);
        ui.label(title, {x, y + ui.s(16)}, ts, edge, Align::Left, FontFace::Title, VAlign::Middle);
        y += ui.s(52);
        Rect ar{x, y, ui.s(52), ui.s(52)};
        ui_.avatarsOpenProfile = false;
        ui_.drawAvatar(jstr(confirmPlayer_, "avatar", "avatar_01"), confirmId_, ar);
        ui_.avatarsOpenProfile = true;
        ui.label(ui.elide(name, FontFace::Bold, 22, w - ui.s(70)), {ar.right() + ui.s(14), y + ui.s(16)}, 22, ui.theme().text, Align::Left, FontFace::Bold,
                 VAlign::Middle);
        std::string country = jstr(confirmPlayer_, "country_code");
        std::string sub = (country.empty() ? std::string("pays masqué") : ui_.countryName(country)) + " · inscrit le " + dayText(jstr(confirmPlayer_, "created_at"));
        ui.label(ui.elide(sub, FontFace::Body, 16, w - ui.s(70)), {ar.right() + ui.s(14), y + ui.s(40)}, 16, ui.theme().textDim, Align::Left, FontFace::Body,
                 VAlign::Middle);
        y += ui.s(74);
        std::string text = grant ? name + " pourra ouvrir l'écran Administration : nommer d'autres admins ou leur retirer le rôle, et lire le journal."
                                 : name + " n'aura plus accès à l'écran Administration. Il doit toujours rester au moins un admin.";
        Vec2 used = ui.labelWrapped(text, {x, y}, w, 17, ui.theme().text);
        y += used.y + ui.s(12);
        ui.labelWrapped("L'action est inscrite au journal avec votre pseudo.", {x, y}, w, 15, ui.theme().textDim);
        float bh = ui.s(48), by = box.bottom() - bh - ui.s(26);
        UIContext::ButtonStyle ok;
        ok.primary = grant;
        ok.danger = !grant;
        if (cframe::button(ui, "cancel", {box.right() - ui.s(32) - ui.s(170) - ui.s(14) - ui.s(230), by, ui.s(170), bh}, "Annuler") || ui.backPressed()) {
            confirmId_.clear();
        } else if (cframe::button(ui, "ok", {box.right() - ui.s(32) - ui.s(230), by, ui.s(230), bh}, grant ? "Donner le rôle" : "Retirer le rôle", ok)) {
            setRole(confirmId_, grant, name);
            confirmId_.clear();
        }
        ui.popId();
    }

    void setRole(const std::string& id, bool admin, const std::string& name) {
        busyRole_ = true;
        g_.online.send("POST", "/api/v1/admin/players/" + id + "/role", Json{{"admin", admin}},
                       OnlineService::guard(life_, [this, admin, name](const ApiResult& r) {
                           busyRole_ = false;
                           if (lostRole(r)) return;
                           if (!r.ok) say(r.message, true);
                           else say(admin ? name + " est maintenant admin." : name + " n'est plus admin.", false);
                           reloadAll();
                       }));
    }

    // ------------------------------------------------------------- Journal
    /// A Journal entry as shown: its pill (kind) and its sentence (the dashboard's « Activité récente » too).
    using LogLine = adminnav::LogLine;

    /// "du jour du 20/11", "de la semaine 48", "du mois de décembre 2026".
    static std::string periodPhrase(const Json& ch) {
        std::string kind = jstr(ch, "kind"), period = jstr(ch, "period");
        if (kind == "weekly") return "de la semaine " + std::to_string(period.size() > 6 ? std::atoi(period.substr(6).c_str()) : 0);
        if (kind == "monthly") return "du mois de " + challenge_ui::frenchMonth(period);
        return "du jour du " + shortDate(jstr(ch, "start", period));
    }

    /// "Les Plaines de Givre · 3 cœurs · sans checkpoint · Argent 1:45 · Or 1:20 sans dégât".
    std::string challengeSummary(const Json& ch) {
        const Json& lv = jfield(ch, "level", Json());
        std::string title = jstr(lv, "title");
        if (jstr(lv, "source") == "campaign")
            if (const LevelEntry* le = g_.content.level(jstr(lv, "id"))) title = le->name;
        std::string out = title.empty() ? std::string("?") : title;
        const Json& rules = jfield(ch, "rules", Json());
        if (rules.is_object()) {
            int hearts = jget<int>(rules, "hearts", 0);
            out += " · " + std::to_string(hearts) + (hearts > 1 ? " cœurs" : " cœur");
            if (!jget<bool>(rules, "checkpoints", true)) out += " · sans checkpoint";
            if (!jget<bool>(rules, "stations", true)) out += " · sans station";
            std::vector<std::string> powers;
            for (const Json& p : jfield(rules, "powers", Json::array()))
                if (p.is_string()) powers.push_back(p.get<std::string>());
            if (powers.size() == 1) out += " · " + challenge_ui::powerList(g_, powers) + " imposé";
            else if (powers.size() > 1) out += " · " + challenge_ui::powerList(g_, powers) + " imposés";
        }
        const Json& tiers = jfield(ch, "tiers", Json());
        if (tiers.is_object()) {
            bool noDamage = jget<bool>(tiers, "gold_no_damage", true);
            if (jstr(ch, "objective") == "finish")
                out += " · finir le niveau · Bronze " + std::to_string(jget<int>(tiers, "bronze_progress", 50)) + " % · Argent " +
                       std::to_string(jget<int>(tiers, "silver_progress", 80)) + " % · Or" + (noDamage ? std::string(" sans dégât") : std::string(" en finissant"));
            else
                out += " · Argent " + tierTimeText(jget<int64_t>(tiers, "silver_ms", 0)) + " · Or " + tierTimeText(jget<int64_t>(tiers, "gold_ms", 0)) +
                       (noDamage ? std::string(" sans dégât") : std::string());
        }
        return out;
    }

    /// « Or », « Argent », « Cyan », « Violet »: a title's colour (2.43).
    static std::string colorName(const std::string& c) {
        return c == "silver" ? "Argent" : c == "cyan" ? "Cyan" : c == "violet" ? "Violet" : "Or";
    }

    /// « combinaison #c8e1ff, accent #78c8ff, écharpe #ebf5ff »: the colours of a creation as the
    /// Journal keeps them; 2.59, a trail, a frame or a victory effect: « Comète, début #ffd75a,
    /// fin #9646ff, largeur 140 %, durée 700 ms, étincelles ».
    static std::string colorsText(const Json& creation) {
        const Json& c = jfield(creation, "colors", Json());
        if (!c.is_object()) return "couleurs inconnues";
        const std::string kind = jstr(creation, "kind", "suit");
        if (kind == "suit") return "combinaison " + jstr(c, "suit", "?") + ", accent " + jstr(c, "accent", "?") + ", écharpe " + jstr(c, "scarf", "?");
        std::string style = creationStyleName(kind, jstr(creation, "style"));
        if (style.empty()) style = "style inconnu";
        if (kind == "trail")
            return style + ", début " + jstr(c, "start", "?") + ", fin " + jstr(c, "end", "?") + ", largeur " + std::to_string(jget<int>(creation, "width", 0)) +
                   " %, durée " + std::to_string(jget<int>(creation, "life_ms", 0)) + " ms" +
                   (jget<bool>(creation, "particles", false) ? ", étincelles" : ", sans étincelles");
        if (kind == "frame") return style + ", bord " + jstr(c, "border", "?") + ", lueur " + jstr(c, "glow", "?");
        return style + ", principale " + jstr(c, "main", "?") + ", secondaire " + jstr(c, "second", "?");
    }

    /// The rewards of a challenge as the Journal keeps them: « Titre « X » (Or atteint) · Cadre Y (Top 10 final) » (2.43).
    static std::string rewardsSummary(const Json& list) {
        std::string out;
        if (!list.is_array()) return out;
        for (const Json& r : list) {
            if (!r.is_object()) continue;
            ChallengePrize p;
            p.condition = jstr(r, "condition");
            p.value = jget<int>(r, "value", 0);
            const std::string category = jstr(r, "category");
            std::string one = cosmeticCategorySingular(category == "title" || jstr(r, "kind") == "title" ? "title" : category) + " « " + jstr(r, "name") + " »";
            one += " (" + prizeConditionShort(p) + ")";
            out += (out.empty() ? "" : " · ") + one;
        }
        return out;
    }

    LogLine lineOf(const Json& e) {
        UIContext& ui = g_.ui;
        // ADMINISTRATION › Modération: a reported comment restored or removed, a held record validated or rejected.
        bool removal = false;
        if (std::string t = AdminModeration::journalText(e, &removal); !t.empty())
            return {"Modération", removal ? ui.theme().danger : ui.theme().success, t};
        std::string action = jstr(e, "action");
        std::string target = e.contains("target") && e["target"].is_object() ? jstr(e["target"], "username", "un compte supprimé") : "";
        std::string reason = jstr(e, "reason");
        const Json& ch = jfield(e, "challenge", Json());
        // 2.66: ADMINISTRATION › Clans: a clan renamed or dissolved, or a rename refused.
        if (const Json clan = jfield(e, "clan", Json()); clan.is_object()) {
            const std::string now = "« " + clans::tagged(jstr(clan, "name"), jstr(clan, "tag")) + " »";
            const Json prev = jfield(clan, "previous", Json());
            const std::string before = prev.is_object() ? "« " + clans::tagged(jstr(prev, "name"), jstr(prev, "tag")) + " »" : now;
            const std::string why = reason.empty() ? std::string() : " · motif : " + reason;
            if (action == "admin_clan_renamed") return {"Clan", ui.theme().warm, "a renommé le clan " + before + " en " + now + why};
            if (action == "admin_clan_dissolved") {
                const int members = jget<int>(clan, "members", 0);
                return {"Clan", ui.theme().danger,
                        "a dissous le clan " + now + " (" + std::to_string(members) + (members > 1 ? " membres)" : " membre)") + why};
            }
            if (action == "admin_refused")
                return {"Refus", ui.theme().textDim, "a tenté de renommer le clan " + before + " en " + now + " : refusé, ce tag est déjà pris"};
        }
        // 2.165: the site's « Événements » (docs/online/EVENTS.md): an event scheduled, changed, stopped early or deleted.
        if (const Json ev = jfield(e, "live_event", Json()); ev.is_object()) {
            const std::string title = "« " + jstr(ev, "title") + " »";
            if (action == "admin_event_created") return {"Événement", ui.theme().success, "a programmé l'événement " + title};
            if (action == "admin_event_updated") return {"Événement", ui.theme().accent, "a modifié l'événement " + title};
            if (action == "admin_event_stopped") return {"Événement", ui.theme().danger, "a arrêté l'événement " + title + " avant sa fin"};
            if (action == "admin_event_deleted") return {"Événement", ui.theme().danger, "a supprimé l'événement " + title};
        }
        // ADMINISTRATION › Cadeaux: rewards sent to players, or the unopened gifts of a send withdrawn.
        if (const Json gift = jfield(e, "gift", Json()); gift.is_object()) {
            std::string what;
            const Json& rw = jfield(gift, "rewards", Json::array());
            if (rw.is_array())
                for (const Json& x : rw) {
                    const gifts::Reward one{jstr(x, "kind"), jstr(x, "id"), jstr(x, "name")};
                    what += (what.empty() ? "" : ", ") + giftart::rewardName(g_, one);
                }
            const int players = jget<int>(gift, "recipients", 0), n = jget<int>(gift, "gifts", 0);
            const std::string toWhom = std::to_string(players) + (players > 1 ? " joueurs" : " joueur");
            if (action == "admin_gift_sent") {
                const int skipped = jget<int>(gift, "skipped", 0);
                return {"Cadeau", ui.theme().success,
                        "a envoyé " + std::to_string(n) + (n > 1 ? " cadeaux (" : " cadeau (") + what + ") à " + toWhom +
                            (skipped > 0 ? " · " + std::to_string(skipped) + (skipped > 1 ? " ignorés" : " ignoré") : std::string())};
            }
            if (action == "admin_gift_cancelled") {
                const int c = jget<int>(gift, "cancelled", 0);
                return {"Cadeau", ui.theme().danger,
                        "a retiré " + std::to_string(c) + (c > 1 ? " cadeaux non ouverts (" : " cadeau non ouvert (") + what + ")"};
            }
        }
        // ADMINISTRATION › TAS: a machine's run published (improved on an administrator's computer).
        if (const Json tas = jfield(e, "tas", Json()); tas.is_object() && action == "admin_tas_published") {
            const std::string levelId = jstr(tas, "level_id");
            const LevelEntry* level = g_.content.level(levelId);
            RunCategory cat = RunCategory::AnyPercent;
            const std::string catText = categoryFromId(jstr(tas, "category"), cat) ? std::string(categoryLabel(cat)) : jstr(tas, "category");
            const int64_t prev = jget<int64_t>(tas, "previous_ms", 0);
            return {"TAS", ui.theme().success,
                    "a publié la course de la machine de " + (level && !level->name.empty() ? level->name : levelId) + " (" + catText + ") : " +
                        formatRunTime(jget<int64_t>(tas, "time_ms", 0)) + (prev > 0 ? " (avant : " + formatRunTime(prev) + ")" : std::string())};
        }
        // 2.148 (site.ts): the site de gestion — a one-time login link made from this screen, a session opened with it.
        if (action == "admin_site_link") return {"Site", ui.theme().accent, "a créé un lien de connexion au site de gestion"};
        if (action == "site_login") return {"Site", ui.theme().accent, "s'est connecté au site de gestion"};
        // 2.149 (docs/ASSET_OVERRIDES.md): a texture replaced from the management site — proposed, tried by an
        // administrator in their own game, published to every player, refused, or given back its original.
        if (const Json a = jfield(e, "asset", Json()); a.is_object() && action.rfind("admin_asset_", 0) == 0) {
            const std::string path = jstr(a, "path", "?");
            const int rev = jget<int>(a, "revision", 0), prev = jget<int>(a, "previous_revision", 0);
            const int w = jget<int>(a, "width", 0), h = jget<int>(a, "height", 0);
            // 2.151: a high-resolution revision (×2 or ×4 of the original; width and height are its PNG's own).
            const int scale = jget<int>(a, "scale", 1);
            const int64_t bytes = jget<int64_t>(a, "bytes", 0);
            // The pieces after the sentence, each translated on its own (« · » between them).
            std::vector<std::string> facts;
            if (w > 0 && h > 0) facts.push_back(std::format("{} × {}", w, h));
            if (scale == 2 || scale == 4) facts.push_back(std::format("×{}", scale));
            if (bytes > 0) facts.push_back(formatBytes(static_cast<uint64_t>(bytes)));
            auto line = [](std::string head, const std::vector<std::string>& more) {
                for (const std::string& m : more) head += " · " + m;
                return head;
            };
            if (action == "admin_asset_uploaded") return {"Textures", ui.theme().accent, line(std::format("a proposé la révision {} de {}", rev, path), facts)};
            if (action == "admin_asset_trial")
                return {"Textures", ui.theme().warm, line(std::format("essaie la révision {} de {} dans son jeu", rev, path), facts)};
            // The trial ended without a decision (the site's « Terminer l'essai »): the administrator's game back to
            // the published version, or to the original.
            if (action == "admin_asset_trial_ended")
                return {"Textures", ui.theme().textDim, std::format("a terminé l'essai de la révision {} de {}", rev, path)};
            if (action == "admin_asset_published") {
                facts.push_back(prev > 0 ? std::format("remplace la révision {}", prev) : std::string("remplace l'original"));
                return {"Textures", ui.theme().success, line(std::format("a publié la révision {} de {}", rev, path), facts)};
            }
            if (action == "admin_asset_rejected")
                return {"Textures", ui.theme().danger,
                        line(std::format("a refusé la révision {} de {}", rev, path), reason.empty() ? std::vector<std::string>{} : std::vector<std::string>{"motif : " + reason})};
            if (action == "admin_asset_restored")
                return {"Textures", ui.theme().warm,
                        line(std::format("a rendu l'original à {}", path), prev > 0 ? std::vector<std::string>{std::format("révision {} retirée", prev)} : std::vector<std::string>{})};
            // 2.150 (assetComments.ts): a comment (« Avis ») under the texture, on the site or through an API key; it
            // never publishes nor refuses anything.
            if (action == "admin_asset_commented") {
                std::vector<std::string> more;
                if (const Json k = jfield(e, "key", Json()); k.is_object()) more.push_back(std::format("via la clé « {} »", jstr(k, "name", "?")));
                const int shots = jget<int>(jfield(e, "asset_comment", Json()), "images", 0);
                if (shots > 0) more.push_back(shots > 1 ? std::format("{} captures", shots) : std::string("1 capture"));
                return {"Textures", ui.theme().accent,
                        line(rev > 0 ? std::format("a donné un avis sur la révision {} de {}", rev, path) : std::format("a donné un avis sur {}", path), more)};
            }
        }
        // 2.150 (apiKeys.ts, docs/online/API_KEYS.md): an API key of the management site created or revoked by its
        // owner, or one of its uses refused (once an hour per key and reason). The Journal never holds the key itself.
        if (const Json k = jfield(e, "key", Json()); k.is_object() && action.rfind("admin_key_", 0) == 0) {
            const std::string name = jstr(k, "name", "?"), masked = "cpk_••••" + jstr(k, "last4", "????");
            if (action == "admin_key_created") return {"Clés API", ui.theme().accent, std::format("a créé la clé API « {} » ({})", name, masked)};
            if (action == "admin_key_revoked") return {"Clés API", ui.theme().warm, std::format("a révoqué la clé API « {} » ({})", name, masked)};
            if (action == "admin_key_refused") {
                if (reason == "expired") return {"Clés API", ui.theme().danger, std::format("clé API « {} » ({}) refusée : elle a expiré", name, masked)};
                if (reason == "revoked") return {"Clés API", ui.theme().danger, std::format("clé API « {} » ({}) refusée : elle a été révoquée", name, masked)};
                if (reason == "role")
                    return {"Clés API", ui.theme().danger, std::format("clé API « {} » ({}) refusée : son compte n'est plus administrateur", name, masked)};
                return {"Clés API", ui.theme().danger, std::format("clé API « {} » ({}) refusée : il lui manque le droit « {} »", name, masked, jstr(k, "right", "?"))};
            }
        }
        // 0305 (coopRooms.ts): an administrator seated in someone else's online room changed its level before the game.
        if (const Json coop = jfield(e, "coop", Json()); coop.is_object() && action == "admin_coop_level_changed") {
            auto title = [](const Json& l) { return l.is_object() ? "« " + jstr(l, "title", jstr(l, "id", "?")) + " »" : std::string("« ? »"); };
            const std::string from = title(jfield(coop, "from", Json())), to = title(jfield(coop, "to", Json()));
            return {"Coop", ui.theme().warm,
                    target.empty() ? "a changé le niveau du salon d'un joueur : " + from + " → " + to
                                   : "a changé le niveau du salon de " + target + " : " + from + " → " + to};
        }
        // ADMINISTRATION › Raids: a world event created, edited, published, deleted (§52; cancelled before it).
        if (const Json raid = jfield(e, "raid", Json()); raid.is_object()) {
            std::string what = "l'événement mondial " + jstr(raid, "name", "Asterion");
            if (const std::string f = jstr(raid, "format"); !f.empty()) what += " (" + raids::formatLabel(f) + ")";
            if (auto t = raids::parseUtc(jstr(raid, "starts_at"))) what += " du " + raidui::whenShort(*t);
            const std::string why = reason.empty() ? std::string() : " · motif : " + reason;
            if (action == "admin_raid_created") return {"Raid", ui.theme().warm, "a créé le brouillon de " + what};
            if (action == "admin_raid_updated") return {"Raid", ui.theme().warm, "a modifié " + what};
            if (action == "admin_raid_published") {
                const int n = jget<int>(raid, "notified", 0);
                return {"Raid", ui.theme().success, "a publié " + what + " : " + std::to_string(n) + (n > 1 ? " joueurs prévenus" : " joueur prévenu")};
            }
            if (action == "admin_raid_cancelled") return {"Raid", ui.theme().danger, "a annulé " + what + why};
            // §52 (docs/RAIDS.md): deleted, in the state it had (a draft, before its start: who was told, once finished: its
            // catch-up sessions deleted with it; the rewards granted stay).
            if (action == "admin_raid_deleted") {
                const std::string state = jstr(raid, "state");
                const int n = jget<int>(raid, "notified", 0), c = jget<int>(raid, "catchups", 0);
                std::string done;
                if (state == "brouillon") done = "a supprimé le brouillon de " + what;
                else if (state == "a_venir") done = "a supprimé " + what + " avant son début : " + std::to_string(n) + (n > 1 ? " joueurs prévenus" : " joueur prévenu");
                else {
                    done = "a supprimé " + what + ", terminé : récompenses gardées";
                    if (c > 0) done += c > 1 ? " · " + std::to_string(c) + " sessions de rattrapage supprimées" : std::string(" · sa session de rattrapage supprimée");
                }
                return {"Raid", ui.theme().danger, done + why};
            }
            // 2.69 (phase 5): suspended, resumed, its map checked, a catch-up session opened.
            if (action == "admin_raid_suspended") return {"Raid", ui.theme().danger, "a suspendu " + what + why};
            if (action == "admin_raid_resumed") {
                const int m = jget<int>(raid, "extended_minutes", 0);
                return {"Raid", ui.theme().success, "a repris " + what + (m > 0 ? " (fin repoussée de " + std::to_string(m) + " min)" : std::string())};
            }
            if (action == "admin_raid_map_validated")
                return jget<bool>(raid, "ok", false) ? LogLine{"Raid", ui.theme().success, "a validé la carte de " + what + " : " + jstr(raid, "summary")}
                                                     : LogLine{"Raid", ui.theme().danger, "a vérifié la carte de " + what + " : refusée"};
            if (action == "admin_raid_catchup") {
                const int d = jget<int>(raid, "days", 0);
                return {"Raid", ui.theme().warm, "a ouvert une session de rattrapage de " + what + " (" + std::to_string(d) + (d > 1 ? " jours)" : " jour)")};
            }
            // 2.77.4 (raidReviews.ts): a player's review of the event, its comment masked or restored.
            if (action == "admin_raid_review_hidden")
                return {"Raid", ui.theme().danger, "a masqué le commentaire de " + jstr(raid, "review_author", "?") + " sur " + what};
            if (action == "admin_raid_review_restored")
                return {"Raid", ui.theme().success, "a rétabli le commentaire de " + jstr(raid, "review_author", "?") + " sur " + what};
        }
        if (action == "admin_role_granted")
            return {"Rôle", ui.theme().warm, jstr(e, "by") == "migration" ? "a nommé " + target + " premier admin (mise en service)" : "a donné le rôle admin à " + target};
        if (action == "admin_role_revoked") return {"Rôle", ui.theme().danger, "a retiré le rôle admin à " + target};
        // 2.47: the computer an account is bound to.
        if (action == "admin_device_unbound") return {"Compte", ui.theme().warm, "a délié " + target + " de son ordinateur"};
        if (action == "admin_device_bound") return {"Compte", ui.theme().warm, "a lié " + target + " à un nouvel ordinateur"};
        // 2.75: moderation: a player's latest levels looked at, a replay watched through a privacy lock.
        if (action == "admin_player_levels_viewed") return {"Compte", ui.theme().textDim, "a consulté les derniers niveaux joués de " + target};
        // 2.75.3: a profile or a replay hidden from the other players, seen by an administrator; one entry
        // per player and per hour of consultations (`count`, `last_at`), with the locks lifted.
        if (action == "admin_profile_viewed" || action == "admin_replay_viewed") {
            const Json& lj = e.contains("locks") && e["locks"].is_array() ? e["locks"] : e.value("lock", Json());
            const std::string locks = adminview::joinLabels(adminview::lockLabels(lj));
            const std::string grouped = adminview::groupedText(jget<int>(e, "count", 1), stampText(jstr(e, "last_at")));
            std::string text;
            if (action == "admin_profile_viewed") {
                text = "a consulté le profil de " + target + (locks.empty() ? std::string(" (profil public)") : " · vu malgré : " + locks);
            } else {
                std::string levels;
                if (e.contains("items") && e["items"].is_array())
                    for (const Json& i : e["items"])
                        if (i.is_string()) levels += (levels.empty() ? "" : ", ") + i.get<std::string>();
                if (levels.empty()) levels = jstr(e, "level_title");
                text = "a regardé un replay de " + target + (levels.empty() ? std::string() : " (" + levels + ")") + (locks.empty() ? std::string() : " · vu malgré : " + locks);
            }
            if (!grouped.empty()) text += " · " + grouped;
            return {"Compte", locks.empty() ? ui.theme().textDim : ui.theme().warm, text};
        }
        // 2.50: an account's data migrated to another one, by an admin or by the player with a code.
        const Json& mig = jfield(e, "migration", Json());
        if (mig.is_object() && (action == "admin_account_migrated" || action == "account_migrated")) {
            const std::string from = "« " + jstr(jfield(mig, "from", Json()), "username", "un compte supprimé") + " »";
            const std::string to = "« " + jstr(jfield(mig, "to", Json()), "username", "un compte supprimé") + " »";
            std::string text = action == "account_migrated" ? "a récupéré les données de " + from + " avec un code de migration"
                                                            : std::string(jstr(mig, "mode") == "replace" ? "a remplacé les données de " + to + " par celles de " + from
                                                                                                         : "a migré les données de " + from + " vers " + to);
            if (action == "admin_account_migrated") {
                std::string parts;
                for (const Json& i : jfield(mig, "items", Json::array())) {
                    const std::string id = i.is_string() ? i.get<std::string>() : std::string();
                    const char* p = id == "records" ? "records" : id == "achievements" ? "succès" : id == "rewards" ? "récompenses" : id == "playtime" ? "temps joué"
                                    : id == "levels" ? "niveaux et projets" : id == "progress" ? "progression" : nullptr;
                    if (p) parts += (parts.empty() ? "" : ", ") + std::string(p);
                }
                if (!parts.empty()) text += " · " + parts;
            }
            if (jget<bool>(mig, "close_source", false)) text += " · " + from + " fermé";
            if (!jstr(mig, "backup_id").empty()) text += " · sauvegarde " + jstr(mig, "backup_id");
            return {"Compte", ui.theme().warm, text};
        }
        if (action == "backup_created" && jstr(e, "reason") == "migration")
            return {"Sauvegarde", Color{185, 200, 218, 255}, "a fait une sauvegarde complète avant une migration (" + jstr(e, "backup_id") + ")"};
        if (action == "admin_refused" && jstr(e, "role").empty() && !target.empty() &&
            (reason == "CONFIRMATION_REQUIRED" || reason == "TARGET_NOT_FOUND" || reason == "SAME_ACCOUNT" || reason == "SOURCE_INACTIVE" ||
             reason == "TARGET_INACTIVE" || reason == "OWN_ACCOUNT" || reason == "IMPORT_IN_PROGRESS" || reason == "LAST_ADMIN")) {
            // A migration refused (its details carry no role, unlike a role refused).
            const std::string why = reason == "CONFIRMATION_REQUIRED" ? std::string("confirmation manquante")
                                    : reason == "IMPORT_IN_PROGRESS"  ? std::string("un import était en cours")
                                                                      : migrationProblemText(reason);
            return {"Refus", ui.theme().textDim, "migration des données de " + target + " refusée : " + why};
        }
        if (action == "admin_challenge_set" && ch.is_object()) {
            // 2.41: « a choisi le défi du jour du 20/11 : … (remplace le tirage « … ») ».
            std::string text = "a choisi le défi " + periodPhrase(ch) + " : " + challengeSummary(ch);
            const Json& rep = jfield(ch, "replaced", Json());
            if (rep.is_object() && !jstr(rep, "title").empty())
                text += jstr(rep, "source") == "auto" ? " (remplace le tirage « " + jstr(rep, "title") + " »)" : " (remplace « " + jstr(rep, "title") + " »)";
            // 2.60: changed while it ran, nobody had a result on it.
            if (jget<bool>(ch, "running", false)) text += " · en cours, sans résultat";
            return {"Défi", ui.theme().accent, text};
        }
        if (action == "admin_challenge_reset" && ch.is_object()) {
            std::string text = "a remis au tirage le défi " + periodPhrase(ch);
            const Json& drawn = jfield(ch, "drawn", Json());
            if (drawn.is_object() && !jstr(drawn, "title").empty()) text += " (tiré à nouveau : « " + jstr(drawn, "title") + " »)";
            else if (!jstr(ch, "draws_on").empty()) text += " (tirage le " + shortDate(jstr(ch, "draws_on")) + ")";
            if (jget<bool>(ch, "running", false)) text += " · en cours, sans résultat";
            return {"Défi", Color{185, 200, 218, 255}, text};
        }
        if (action == "admin_challenge_rewards" && ch.is_object()) {
            // 2.43: « a fixé les récompenses du défi du jour du 20/11 : Titre « … » (Or atteint) · … ».
            const std::string list = rewardsSummary(jfield(ch, "rewards", Json()));
            if (list.empty()) return {"Défi", Color{185, 200, 218, 255}, "a retiré les récompenses du défi " + periodPhrase(ch)};
            return {"Défi", ui.theme().accent, "a fixé les récompenses du défi " + periodPhrase(ch) + " : " + list};
        }
        // 2.45: a native entity's revision published with the levels that use it, or refused.
        const Json& en = jfield(e, "enemy", Json());
        if (en.is_object()) {
            std::string ename = jstr(en, "enemy_name", jstr(en, "enemy_id"));
            if (const EnemyDefinition* d = g_.content.enemy(jstr(en, "enemy_id"))) ename = d->name;
            if (action == "admin_enemy_created") {
                // An entity made online (ADMINISTRATION › Ennemis: « Créer nouveau », « Dupliquer », « Importer… »).
                const std::string origin = jstr(en, "origin");
                const std::string how = origin == "duplicate" ? std::string("en dupliquant une entité") : origin == "import" ? std::string("par un import")
                                                                                                                             : std::string("depuis « Créer nouveau »");
                return {"Ennemi", ui.theme().violet, "a créé en ligne l'entité « " + ename + " » (" + jstr(en, "enemy_id") + ") " + how};
            }
            if (action == "admin_enemy_deleted") {
                // « Supprimer… »: a tombstone, the levels holding it re-versioned without its objects.
                std::string text = "a supprimé l'entité « " + ename + " » (" + jstr(en, "enemy_id") + ")";
                const Json& levels = jfield(en, "levels", Json::array());
                if (levels.empty()) text += " · aucun niveau en ligne ne la plaçait";
                for (const Json& l : levels)
                    text += " · « " + jstr(l, "level_name", jstr(l, "level_id")) + " » version " + std::to_string(jget<int>(l, "version", 0)) + " sans ses " +
                            std::to_string(jget<int>(l, "objects", 0)) + " objets";
                return {"Ennemi", ui.theme().danger, text};
            }
            if (action == "admin_enemy_published") {
                std::string text = "a publié la révision " + std::to_string(jget<int>(en, "revision", 0)) + " de l'entité « " + ename + " »";
                const Json& levels = jfield(en, "levels", Json::array());
                if (levels.empty()) text += " (aucun niveau de la campagne ne l'utilise)";
                for (const Json& l : levels) {
                    std::string lname = jstr(l, "level_name", jstr(l, "level_id"));
                    if (const LevelEntry* le = g_.content.level(jstr(l, "level_id"))) lname = le->name;
                    const int carried = jget<int>(l, "carried_bests", 0);
                    text += " · « " + lname + " » révision " + std::to_string(jget<int>(l, "version", 0)) + " (" +
                            (jstr(l, "records") == "keep" ? "pas de changement majeur, classements gardés, " + std::to_string(carried) +
                                                                (carried > 1 ? " meilleurs temps reportés)" : " meilleur temps reporté)")
                                                          : std::string("records réinitialisés)"));
                }
                return {"Ennemi", ui.theme().warm, text};
            }
            std::string why = reason == "BASE_CHANGED" ? std::string("la définition ou un niveau en ligne avait changé entre-temps")
                                                       : std::string("refus du serveur");
            return {"Refus", ui.theme().textDim, "publication d'une révision de l'entité « " + ename + " » refusée : " + why};
        }
        // 2.45: a campaign revision published, made current again, or refused.
        const Json& camp = jfield(e, "campaign", Json());
        if (camp.is_object()) {
            std::string lname = jstr(camp, "level_name", jstr(camp, "level_id"));
            if (const LevelEntry* le = g_.content.level(jstr(camp, "level_id"))) lname = le->name;
            const std::string records = jstr(camp, "records") == "keep"
                                            ? "pas de changement majeur, aucun classement remis à zéro (" +
                                                  std::to_string(jget<int>(camp, "carried_bests", 0)) + " meilleurs temps reportés)"
                                            : std::string("records réinitialisés");
            const std::string rev = std::to_string(jget<int>(camp, "version", 0));
            if (action == "admin_campaign_published")
                return {"Campagne", ui.theme().warm, "a publié la révision " + rev + " de « " + lname + " » (remplace la révision " +
                                                         std::to_string(jget<int>(camp, "from_version", 0)) + ") · " + records};
            if (action == "admin_campaign_reverted")
                return {"Campagne", Color{185, 200, 218, 255}, "a remis en ligne la révision " + rev + " de « " + lname + " » (à la place de la révision " +
                                                                   std::to_string(jget<int>(camp, "from_version", 0)) + ") · " + records};
            // 2.166: the times of the medals alone (no new revision).
            if (action == "admin_campaign_medals")
                return {"Campagne", ui.theme().accent, "a changé les temps des médailles de « " + lname + " » (révision " + rev + ", sans nouvelle révision)"};
            std::string why = reason == "BASE_CHANGED" ? std::string("la révision en ligne avait changé entre-temps") : std::string("refus du serveur");
            std::string what = jstr(camp, "action") == "revert"   ? "remise en ligne d'une révision de « " + lname + " »"
                               : jstr(camp, "action") == "medals" ? "publication des temps des médailles de « " + lname + " »"
                                                                   : "publication d'une révision de « " + lname + " »";
            return {"Refus", ui.theme().textDim, what + " refusée : " + why};
        }
        // A creation of « Créations » (a suit; 2.59 a trail, a frame, a victory effect): created,
        // edited, archived, restored, or refused.
        const Json& crea = jfield(e, "creation", Json());
        if (crea.is_object()) {
            const std::string kind = jstr(crea, "kind", "suit");
            const bool fem = kind != "frame" && kind != "victory";
            const std::string noun = kind == "trail" ? "la traînée" : kind == "frame" ? "le cadre" : kind == "victory" ? "l'effet de victoire" : "la combinaison";
            const std::string name = "« " + jstr(crea, "name", "?") + " »";
            if (action == "admin_creation_created") return {"Création", ui.theme().accent, "a créé " + noun + " " + name + " (" + colorsText(crea) + ")"};
            if (action == "admin_creation_updated") {
                const Json& prev = jfield(crea, "previous", Json());
                std::string text = "a modifié " + noun + " " + name + " (" + colorsText(crea) + ")";
                if (prev.is_object()) {
                    if (jstr(prev, "name") != jstr(crea, "name")) text += " · ancien nom « " + jstr(prev, "name") + " »";
                    if (colorsText(prev) != colorsText(crea)) text += (kind == "suit" ? " · anciennes couleurs " : " · avant : ") + colorsText(prev);
                }
                return {"Création", ui.theme().accent, text};
            }
            if (action == "admin_creation_archived") return {"Création", Color{185, 200, 218, 255}, "a archivé " + noun + " " + name};
            if (action == "admin_creation_restored") return {"Création", ui.theme().accent, "a restauré " + noun + " " + name};
            // 2.61: its image, sent from the Studio (or refused).
            const Json& img = jfield(e, "image", Json());
            if (action == "admin_creation_image")
                return {"Création", ui.theme().accent, "a envoyé l'image de " + noun + " " + name + " (" + std::to_string(jget<int>(img, "width", 0)) + " × " +
                                                           std::to_string(jget<int>(img, "height", 0)) + " px, " +
                                                           std::to_string((jget<int>(img, "bytes", 0) + 1023) / 1024) + " Ko)"};
            const std::string act = jstr(crea, "action");
            if (act == "image") {
                const std::string why = reason == "NOT_PNG"                  ? std::string("pas un fichier PNG valide")
                                        : reason == "IMAGE_TOO_LARGE"        ? std::string("image trop lourde")
                                        : reason == "IMAGE_BAD_SIZE"         ? std::string("mauvaises dimensions")
                                        : reason == "UNSUPPORTED_MEDIA_TYPE" ? std::string("pas une image PNG")
                                        : reason == "CREATION_NOT_FOUND"     ? std::string("création introuvable")
                                        : reason == "CREATION_ARCHIVED"      ? std::string(fem ? "elle est archivée" : "il est archivé")
                                        : reason == "VALIDATION_ERROR"       ? std::string("réglages de l'image invalides")
                                                                             : std::string("refus du serveur");
                return {"Refus", ui.theme().textDim, "envoi de l'image de " + noun + " " + name + " refusé : " + why};
            }
            const std::string what = act == "create"    ? "création de " + noun + " " + name
                                     : act == "update"  ? "modification de " + noun + " " + name
                                     : act == "restore" ? "restauration de " + noun + " " + name
                                                        : "archivage de " + noun + " " + name;
            std::string why = "refus du serveur";
            if (reason == "CREATION_EXISTS")
                why = kind == "trail"     ? "une traînée porte déjà ce nom"
                      : kind == "frame"   ? "un cadre porte déjà ce nom"
                      : kind == "victory" ? "un effet de victoire porte déjà ce nom"
                                          : "une combinaison porte déjà ce nom";
            else if (reason == "CREATION_CHANGED") why = fem ? "elle avait changé entre-temps" : "il avait changé entre-temps";
            else if (reason == "CREATION_ARCHIVED") why = fem ? "elle est archivée" : "il est archivé";
            else if (reason == "VALIDATION_ERROR") why = kind == "suit" ? "nom ou couleurs invalides" : "nom, couleurs ou réglages invalides";
            return {"Refus", ui.theme().textDim, what + " refusée : " + why};
        }
        const Json& title = jfield(e, "title", Json());
        if (action == "admin_title_created" && title.is_object())
            return {"Défi", ui.theme().accent, "a créé le titre « " + jstr(title, "text") + " » (" + colorName(jstr(title, "color")) + ")"};
        if (title.is_object() && !ch.is_object()) {
            // A title refused by the server.
            std::string why = reason == "TITLE_EXISTS" ? std::string("il existe déjà") : reason == "VALIDATION_ERROR" ? std::string("texte ou couleur invalide")
                                                                                                                       : std::string("refus du serveur");
            return {"Refus", ui.theme().textDim, "création du titre « " + jstr(title, "text") + " » refusée : " + why};
        }
        if (ch.is_object()) {
            // A change of the calendar refused by the server.
            const std::string act = jstr(ch, "action");
            std::string what = (act == "reset" ? "retour au tirage du défi " : act == "rewards" ? "modification des récompenses du défi " : "modification du défi ") +
                               periodPhrase(ch);
            std::string why = reason == "CHALLENGE_STARTED"    ? std::string("déjà commencé")
                              : reason == "CHALLENGE_HAS_RESULTS" ? std::string("des joueurs y ont déjà un résultat")
                              : reason == "VALIDATION_ERROR"   ? std::string(act == "rewards" ? "récompenses invalides" : "règles invalides")
                              : reason == "LEVEL_UNAVAILABLE"  ? std::string("niveau indisponible")
                              : reason == "FINISH_NEEDS_ROUTE" ? std::string("« Finir le niveau » sans parcours tracé")
                              : reason == "NOT_CHOSEN"         ? std::string("c'était déjà le tirage")
                                                               : std::string("refus du serveur");
            return {"Refus", ui.theme().textDim, what + " refusée : " + why};
        }
        bool grant = jstr(e, "role") == "admin";
        std::string tried = (grant ? "donner le rôle admin à " : "retirer le rôle admin à ") + target;
        std::string text;
        if (reason == "OWN_ROLE") text = "a tenté de changer son propre rôle : refusé";
        else if (reason == "LAST_ADMIN") text = "a tenté de " + tried + " : refusé, il doit rester un admin";
        else if (reason == "ACCOUNT_SUSPENDED") text = "a tenté de " + tried + " : refusé, compte suspendu";
        else if (reason == "ROLE_CHANGED") text = "a tenté de " + tried + " : refusé, le rôle avait changé entre-temps";
        else text = "a tenté de " + tried + " : refusé";
        return {"Refus", ui.theme().textDim, text};
    }

    void drawLog(const Rect& in) {
        UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
        ui.pushId("log");
        float y = in.y, fh = ui.s(46);
        int kind = kind_;
        float kr = chips("kind", in.x, y, fh, {"Toutes les actions", "Rôles", "Défis", "Campagne", "Créations", "Ennemis", "Clans", "Coop", "Raids", "Cadeaux", "Modération", "Refus"}, kind, in.right());
        std::vector<std::string> who{"Tous"};
        for (const auto& a : admins_) who.push_back(jstr(a, "username"));
        int actor = std::min(actor_, static_cast<int>(who.size()) - 1);
        // The admin's choice after the chips when it has room there, else on the line below.
        float cycleX = kr + ui.s(16);
        if (in.right() - cycleX < ui.s(240)) {
            y += fh + ui.s(10);
            cycleX = in.x;
        }
        float cycleW = std::min(ui.s(400), in.right() - cycleX);
        ui.cycle("actor", {cycleX, y, cycleW, fh}, "Admin", actor, who);
        if (kind != kind_ || actor != actor_) {
            kind_ = kind;
            actor_ = actor;
            loadLog(false);
        }
        std::string keep = "Gardé 6 mois · ni adresse IP ni e-mail";
        float room = in.right() - (cycleX + ui.s(20) + cycleW);
        if (room > ui.s(120)) {
            float ks = ui.fitFont(keep, FontFace::Body, 15, room);
            ui.label(ui.elide(keep, FontFace::Body, ks, room), {in.right(), y + fh * 0.5f}, ks, ui.theme().textDim, Align::Right, FontFace::Body, VAlign::Middle);
        }
        y += fh + ui.s(14);

        float c1 = in.x + ui.s(12), c2 = in.x + in.w * 0.15f, c3 = in.x + in.w * 0.31f;
        ui.label("Quand", {c1, y + ui.s(13)}, 14, ui.theme().textDim, Align::Left, FontFace::Bold, VAlign::Middle);
        ui.label("Admin", {c2, y + ui.s(13)}, 14, ui.theme().textDim, Align::Left, FontFace::Bold, VAlign::Middle);
        ui.label("Action", {c3, y + ui.s(13)}, 14, ui.theme().textDim, Align::Left, FontFace::Bold, VAlign::Middle);
        y += ui.s(30);
        float gap = ui.s(6), moreH = logMore_ ? ui.s(54) : 0.0f;
        Rect list{in.x, y, in.w, in.bottom() - y - moreH};
        int n = log_.is_array() ? static_cast<int>(log_.size()) : 0;
        if (n == 0)
            ui.label(loadedLog_ ? "Rien d'inscrit pour ces filtres." : "Chargement…", {list.center().x, list.y + ui.s(40)}, 18, ui.theme().textDim,
                     Align::Center, FontFace::Body, VAlign::Middle);
        // Each row as high as its sentence needs (a challenge's wraps, never cut).
        std::vector<LogLine> lines;
        std::vector<float> heights;
        float content = 0.0f;
        const float rowRight = list.right() - ui.s(16) - ui.s(12);
        for (int i = 0; i < n; ++i) {
            lines.push_back(lineOf(log_[i]));
            float pw = ui.text().measure(lines.back().pill, FontFace::Bold, ui.s(13)).x + ui.s(20);
            float tw = rowRight - (c3 + pw + ui.s(12));
            float th = ui.text().measureWrapped(lines.back().text, FontFace::Body, ui.s(16), tw).y;
            heights.push_back(std::max(ui.s(50), th + ui.s(22)));
            content += heights.back() + gap;
        }
        ui.beginScroll("entries", list, content);
        float ry = list.y - ui.scrollOffset();
        for (int i = 0; i < n; ++i) {
            const Json& e = log_[i];
            Rect row{list.x, ry, list.w - ui.s(16), heights[static_cast<size_t>(i)]};
            ry += row.h + gap;
            if (row.bottom() < list.y || row.y > list.bottom()) continue;
            art.panel(row, ui.s(8), Color{18, 26, 50, 235});
            // The time and the admin on the first line (centred on a one-line row).
            float cy = row.y + ui.s(25);
            ui.label(ui.elide(stampText(jstr(e, "at")), FontFace::Body, 16, c2 - c1 - ui.s(10)), {c1, cy}, 16, ui.theme().text, Align::Left, FontFace::Body,
                     VAlign::Middle);
            const Json& who2 = e.contains("actor") ? e["actor"] : Json();
            float av = ui.s(34);
            if (who2.is_object()) {
                Rect ar{c2, cy - av * 0.5f, av, av};
                ui_.drawAvatar(jstr(who2, "avatar", "avatar_01"), jstr(who2, "id"), ar);
                i18n::Verbatim pseudo;  // the pseudonym as its player chose it
                ui.label(ui.elide(jstr(who2, "username", "compte supprimé"), FontFace::Bold, 16, c3 - ar.right() - ui.s(24)), {ar.right() + ui.s(10), cy}, 16,
                         ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
            } else {
                art.dot({c2 + av * 0.5f, cy}, av * 0.5f, Color{86, 100, 126, 255});
                ui.label("Système", {c2 + av + ui.s(10), cy}, 16, ui.theme().textDim, Align::Left, FontFace::Bold, VAlign::Middle);
            }
            drawAction(lines[static_cast<size_t>(i)], {c3, row.y, row.right() - c3 - ui.s(12), row.h});
        }
        ui.endScroll();
        if (logMore_) {
            UIContext::ButtonStyle st;
            st.small = true;
            if (cframe::button(ui, "more", {in.right() - ui.s(220), in.bottom() - ui.s(44), ui.s(220), ui.s(44)}, "Plus anciens", st)) loadLog(true);
        }
        ui.popId();
    }

    void drawAction(const LogLine& l, const Rect& r) {
        UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
        float ph = ui.s(24), pw = ui.text().measure(l.pill, FontFace::Bold, ui.s(13)).x + ui.s(20);
        Rect pr{r.x, r.y + ui.s(25) - ph * 0.5f, pw, ph};
        art.panel(pr, ph * 0.5f, l.color.withAlphaF(0.14f));
        art.rim(pr, ph * 0.5f, l.color, ui.s(1));
        ui.label(l.pill, pr.center(), 13, l.color, Align::Center, FontFace::Bold, VAlign::Middle);
        float tx = pr.right() + ui.s(12), room = r.right() - tx;
        float th = ui.text().measureWrapped(l.text, FontFace::Body, ui.s(16), room).y;
        // One line: centred on the pill; more: from the top of the row.
        float ty = th <= ui.s(30) ? pr.center().y - th * 0.5f : r.y + ui.s(11);
        ui.labelWrapped(l.text, {tx, ty}, room, 16, ui.theme().text);
    }

    /// The message line under the section, the same for every section (what was done, what the server refused), or
    /// the files waiting for their writing thread.
    void drawStatus(const Rect& r) {
        UIContext& ui = g_.ui;
        // 2.143.1 (docs/PERFORMANCE.md « Écritures sans à-coup »): the answers kept on disk and the saves are written by
        // threads of their own, never in a frame of this screen: while some wait (more than a moment), said here.
        const size_t writing = backgroundwrites::pending();
        if (writing == 0) writingSince_ = -1.0f;
        else if (writingSince_ < 0.0f) writingSince_ = ui.time();
        const Vec2 c = r.center();
        if (status_.empty() || ui.time() - statusT_ > 6.0f) {
            if (writing == 0 || ui.time() - writingSince_ < 0.4f) return;
            const std::string line = "Enregistrement sur le disque : " + std::to_string(writing) + (writing > 1 ? " fichiers en attente" : " fichier en attente");
            const float fs = ui.fitFont(line, FontFace::Body, 15, r.w);
            ui.label(ui.elide(line, FontFace::Body, fs, r.w), c, fs, ui.theme().textDim, Align::Center, FontFace::Body, VAlign::Middle);
            return;
        }
        const float fs = ui.fitFont(status_, FontFace::Bold, 17, r.w);
        ui.label(ui.elide(status_, FontFace::Bold, fs, r.w), c, fs, statusError_ ? ui.theme().danger : ui.theme().success, Align::Center, FontFace::Bold,
                 VAlign::Middle);
    }

    GameServices& g_;
    float writingSince_ = -1.0f;  // 2.143.1: since when files wait for their writing thread (drawStatus)
    OnlineUi ui_;
    AdminCalendar calendar_;  // « Calendrier des défis » (2.42)
    AdminBackups backups_;    // « Sauvegardes » (2.43)
    AdminCampaign campaign_;  // « Campagne » (2.45)
    std::string campaignSelect_;
    AdminCreations creations_;  // « Créations »: the suits, trails, frames and victory effects made on the server
    AdminEnemies enemies_;  // « Ennemis » (2.46)
    AdminClans clans_;      // « Clans » (2.66)
    AdminAssets assets_;    // « Assets » (2.63)
    AdminRaids raids_;      // « Raids » (clan raids, phase 1)
    FilmList films_;  // 2.81: ADMINISTRATION › Films
    AdminGifts gifts_;  // « Cadeaux »: rewards given to players
    AdminTas tas_;      // « TAS »: the machine's runs improved on this computer
    AdminReports reports_;  // « Rapports »: the performance, hang and crash reports of this computer
    AdminModeration moderation_;  // « Modération »: the reported comments, the records held for review
    AdminDashboard dashboard_;  // « Tableau de bord »: the screen's home
    AdminSiteLink site_;        // 2.148: « Ouvrir le site de gestion » (the Assets' header, a dashboard's card)
    std::vector<adminnav::Section> sections_ = adminnav::catalog();
    std::vector<Hooks> hooks_;  // one per section
    adminnav::NavState nav_;    // the section opened last, the panel reduced (this computer, display only)
    cframe::Backdrop bg_;
    std::shared_ptr<int> life_ = std::make_shared<int>(0);
    int section_ = 0, pending_ = -1;  // the section shown; the one to open once the frame is drawn (-1 none)
    std::string refocus_;             // the focus to give at the next frame ("" none)
    bool drawer_ = false, drawerFirst_ = false;  // the reduced panel unfolded over the body
    struct NavTip {
        Rect at;
        std::string text;
    } navTip_;  // the name of the reduced panel's entry pointed at
    // « Aller à… »
    bool gotoOpen_ = false, gotoFirst_ = false, gotoEdit_ = false;
    std::string gotoQ_;
    int gotoSel_ = 0;
    float gotoScroll_ = 0.0f;
    bool left_ = false;
    // Joueurs
    std::string search_;
    bool searchDirty_ = false;
    float searchT_ = 0.0f;
    int filter_ = 0, offset_ = 0, playersGen_ = 0;
    bool busy_ = false, busyRole_ = false, loadedPlayers_ = false, autoConfirm_ = false;
    bool autoSelect_ = false;   // the only player found is shown in the sheet (« Aller à… », "players:<search>")
    std::string playersError_;  // why nothing could be read (shown while nothing is)
    std::string selectedId_, selPrefix_ = "r";  // the sheet's player; the list its row is in ("r" results, "a" admins)
    Json selected_;
    Json players_ = Json::object();
    Json admins_ = Json::array();
    std::string confirmId_;
    Json devicePlayer_, deviceData_;  // 2.47: « Ordinateur de … »
    std::string expanded_;            // 2.75: the row unfolded (list prefix + player id), "" none
    std::string levelsFor_, levelsError_;
    Json levelsData_;                 // 2.75: GET /admin/players/{id}/levels
    int levelsOffset_ = 0;
    bool busyDevice_ = false;
    Json confirmPlayer_;
    // Journal
    int kind_ = 0, actor_ = 0, logGen_ = 0;
    bool logMore_ = false, loadedLog_ = false;
    Json log_ = Json::array();
    // Messages
    std::string status_;
    bool statusError_ = false;
    float statusT_ = -100.0f;
};

}  // namespace

std::unique_ptr<Scene> makeAdmin(GameServices& g, const std::string& open) { return std::make_unique<AdminScene>(g, open); }

}  // namespace cosmic
