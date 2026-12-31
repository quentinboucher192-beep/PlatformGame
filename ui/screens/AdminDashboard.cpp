#include "ui/screens/AdminDashboard.h"

#include <algorithm>
#include <chrono>
#include <ctime>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/I18n.h"
#include "engine/core/Tasks.h"
#include "engine/rendering/Renderer.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "game/online/OnlineService.h"
#include "game/online/Raids.h"
#include "game/tas/TasTraining.h"
#include "ui/online/OnlineWidgets.h"
#include "ui/online/RaidWidgets.h"
#include "ui/screens/AdminCalendar.h"
#include "ui/screens/ChallengeUi.h"
#include "ui/widgets/CosmicFrame.h"
#include "ui/widgets/LineIcons.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {

/// « automatique », « manuelle », « avant un import » (a copy's kind, as « Sauvegardes » names it).
std::string backupKind(const std::string& k) {
    if (k == "auto") return "automatique";
    if (k == "manual") return "manuelle";
    if (k == "pre_import") return "avant un import";
    return "";
}

/// « 14:32 » (this computer's time).
std::string clockNow() {
    const std::time_t now = std::time(nullptr);
    std::tm t{};
#ifdef _WIN32
    localtime_s(&t, &now);
#else
    localtime_r(&now, &t);
#endif
    char b[16];
    std::snprintf(b, sizeof b, "%02d:%02d", t.tm_hour, t.tm_min);
    return b;
}

}  // namespace

// ------------------------------------------------------------------ AdminCardText

AdminCardText::AdminCardText(UIContext& ui, const Rect& body) : ui_(ui), body_(body), y_(body.y) {}

bool AdminCardText::room(float h) {
    if (y_ + h > body_.bottom() + 0.5f) {
        ++dropped_;
        return false;
    }
    return true;
}

void AdminCardText::gap(float h) { y_ = std::min(body_.bottom(), y_ + ui_.s(h)); }

void AdminCardText::figures(const std::vector<std::pair<std::string, std::string>>& items, Color c) {
    // The figure's line, then its caption's, each as high as its letters (measured), one under the other.
    const float fh = ui_.text().measure("0", FontFace::Bold, ui_.s(34)).y, ch = ui_.text().measure("0", FontFace::Body, ui_.s(14)).y;
    const float h = fh + ui_.s(2) + ch + ui_.s(8);
    if (items.empty() || !room(h)) return;
    const float w = body_.w / static_cast<float>(items.size());
    const float fy = y_ + fh * 0.5f, cy = y_ + fh + ui_.s(2) + ch * 0.5f;
    for (size_t i = 0; i < items.size(); ++i) {
        const float x = body_.x + w * static_cast<float>(i), room = w - ui_.s(12);
        const std::string& fig = items[i].first;
        const float fs = ui_.fitFont(fig, FontFace::Bold, 34.0f, room, 0.5f);
        const std::string shown = ui_.elide(fig, FontFace::Bold, fs, room);
        const float fw = ui_.text().measure(shown, FontFace::Bold, ui_.s(fs)).x;
        ui_.label(shown, {x, fy}, fs, c, Align::Left, FontFace::Bold, VAlign::Middle);
        boxes_.push_back({x, fy - fh * 0.5f, std::min(room, fw), fh});
        const std::string& cap = items[i].second;
        const float cs = ui_.fitFont(cap, FontFace::Body, 14.0f, room, 0.8f);
        const std::string cshown = ui_.elide(cap, FontFace::Body, cs, room);
        const float cw = ui_.text().measure(cshown, FontFace::Body, ui_.s(cs)).x;
        ui_.label(cshown, {x, cy}, cs, ui_.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
        boxes_.push_back({x, cy - ch * 0.5f, std::min(room, cw), ch});
    }
    y_ += h;
}

void AdminCardText::line(const std::string& text, Color c, float size, FontFace face, bool verbatim) {
    const float h = ui_.s(size * 1.6f);
    if (text.empty() || !room(h)) return;
    i18n::Verbatim v(verbatim);
    const float fs = ui_.fitFont(text, face, size, body_.w, 0.8f);
    const std::string shown = ui_.elide(text, face, fs, body_.w);
    const Vec2 sz = ui_.text().measure(shown, face, ui_.s(fs));
    ui_.label(shown, {body_.x, y_ + h * 0.5f}, fs, c, Align::Left, face, VAlign::Middle);
    boxes_.push_back({body_.x, y_ + h * 0.5f - sz.y * 0.5f, std::min(body_.w, sz.x), sz.y});
    y_ += h;
}

void AdminCardText::pair(const std::string& label, const std::string& value, Color c, bool verbatim) {
    const float size = 15.0f, h = ui_.s(size * 1.7f);
    if (!room(h)) return;
    // The label at most half the line, the value in what it leaves.
    const float lroom = body_.w * 0.5f;
    const float ls = ui_.fitFont(label, FontFace::Body, size, lroom, 0.85f);
    const std::string lshown = ui_.elide(label, FontFace::Body, ls, lroom);
    const Vec2 lsz = ui_.text().measure(lshown, FontFace::Body, ui_.s(ls));
    const float cy = y_ + h * 0.5f;
    ui_.label(lshown, {body_.x, cy}, ls, ui_.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
    boxes_.push_back({body_.x, cy - lsz.y * 0.5f, std::min(lroom, lsz.x), lsz.y});
    const float vx = body_.x + std::min(lroom, lsz.x) + ui_.s(10), vroom = body_.right() - vx;
    if (vroom > ui_.s(20) && !value.empty()) {
        i18n::Verbatim v(verbatim);
        const float vs = ui_.fitFont(value, FontFace::Bold, size, vroom, 0.8f);
        const std::string vshown = ui_.elide(value, FontFace::Bold, vs, vroom);
        const Vec2 vsz = ui_.text().measure(vshown, FontFace::Bold, ui_.s(vs));
        ui_.label(vshown, {vx, cy}, vs, c, Align::Left, FontFace::Bold, VAlign::Middle);
        boxes_.push_back({vx, cy - vsz.y * 0.5f, std::min(vroom, vsz.x), vsz.y});
    }
    y_ += h;
}

void AdminCardText::entry(const std::string& stamp, const std::string& pill, Color pc, const std::string& actor, const std::string& text) {
    HudArt art(ui_.r());
    const float h = ui_.s(30);
    if (!room(h)) return;
    const float cy = y_ + h * 0.5f;
    float x = body_.x;
    if (!stamp.empty()) {
        const float sw = ui_.text().measure(stamp, FontFace::Body, ui_.s(14)).x;
        if (sw < body_.w * 0.3f) {
            ui_.label(stamp, {x, cy}, 14, ui_.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
            boxes_.push_back({x, cy - ui_.s(9), sw, ui_.s(18)});
            x += sw + ui_.s(10);
        }
    }
    if (!pill.empty()) {
        const float pw = ui_.text().measure(pill, FontFace::Bold, ui_.s(12)).x + ui_.s(16), ph = ui_.s(22);
        if (x + pw < body_.right() - ui_.s(60)) {
            const Rect pr{x, cy - ph * 0.5f, pw, ph};
            art.panel(pr, ph * 0.5f, pc.withAlphaF(0.14f));
            art.rim(pr, ph * 0.5f, pc, ui_.s(1));
            ui_.label(pill, pr.center(), 12, pc, Align::Center, FontFace::Bold, VAlign::Middle);
            boxes_.push_back(pr);
            x = pr.right() + ui_.s(10);
        }
    }
    // The administrator (a pseudonym, as its player wrote it), then the sentence in what is left.
    if (!actor.empty()) {
        i18n::Verbatim pseudo;
        const float aroom = (body_.right() - x) * 0.35f;
        const std::string a = ui_.elide(actor, FontFace::Bold, 15, aroom);
        const float aw = std::min(aroom, ui_.text().measure(a, FontFace::Bold, ui_.s(15)).x);
        if (aw > 0.0f) {
            ui_.label(a, {x, cy}, 15, ui_.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
            boxes_.push_back({x, cy - ui_.s(10), aw, ui_.s(20)});
            x += aw + ui_.s(8);
        }
    }
    const float troom = body_.right() - x;
    if (troom > ui_.s(30)) {
        const float ts = ui_.fitFont(text, FontFace::Body, 15, troom, 0.85f);
        const std::string shown = ui_.elide(text, FontFace::Body, ts, troom);
        const float tw = std::min(troom, ui_.text().measure(shown, FontFace::Body, ui_.s(ts)).x);
        ui_.label(shown, {x, cy}, ts, ui_.theme().text, Align::Left, FontFace::Body, VAlign::Middle);
        boxes_.push_back({x, cy - ui_.s(10), tw, ui_.s(20)});
    }
    y_ += h;
}

// ------------------------------------------------------------------ AdminDashboard

AdminDashboard::AdminDashboard(GameServices& g, std::function<bool(const ApiResult&)> lostRole, std::function<adminnav::LogLine(const Json&)> lineOf)
    : g_(g), lostRole_(std::move(lostRole)), lineOf_(std::move(lineOf)) {}

AdminDashboard::~AdminDashboard() = default;

void AdminDashboard::get(Answer& a, const std::string& path) {
    a.busy = true;
    a.error.clear();
    const int gen = ++a.gen;
    Answer* ap = &a;
    g_.online.get(path, OnlineService::guard(life_, [this, ap, gen](const ApiResult& r) {
                      if (gen != ap->gen) return;
                      ap->busy = false;
                      if (lostRole_(r)) return;
                      if (!r.ok) {
                          // Never the figures of before: what could not be read is said.
                          ap->loaded = false;
                          ap->error = r.networkFailure() ? std::string("Serveur injoignable : rien n'a pu être lu.")
                                                         : r.message.empty() ? std::string("Refusé par le serveur.") : r.message;
                          return;
                      }
                      ap->data = r.data;
                      ap->loaded = true;
                  }),
                  false);
}

void AdminDashboard::enter(bool force) {
    auto want = [force](const Answer& a) { return force || (!a.loaded && !a.busy); };
    if (want(players_)) get(players_, "/api/v1/admin/players?limit=1&filter=online");  // `total`: online; the server's totals
    if (want(log_)) get(log_, "/api/v1/admin/log?limit=6&kind=all");
    if (want(challenges_)) get(challenges_, "/api/v1/admin/challenges");  // the month of the server's day
    if (want(raids_)) get(raids_, "/api/v1/admin/raids");
    if (want(backups_)) get(backups_, "/api/v1/admin/backups");
    if (!listing_.valid() && (force || !reportsLoaded_)) {
        const fs::path dir = reports::directory();
        listing_ = COSMIC_ASYNC([dir] { return reports::list(dir); });
    }
    if (force || readAt_.empty()) readAt_ = clockNow();
}

void AdminDashboard::pollReports() {
    if (listing_.valid() && listing_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        reports_ = task::take(listing_, "Rapports du tableau de bord").value_or(std::vector<reports::Entry>{});
        reportsLoaded_ = true;
    }
}

bool AdminDashboard::ready(AdminCardText& t, const Answer& a) {
    if (a.loaded) return true;
    if (!a.error.empty()) t.line(a.error, g_.ui.theme().danger, 15);
    else t.line("Chargement…", g_.ui.theme().textDim);
    return false;
}

void AdminDashboard::playersCard(AdminCardText& t) {
    if (!ready(t, players_)) return;
    const Json& d = players_.data;
    const int all = jget<int>(d, "players_total", 0), online = jget<int>(d, "total", 0), admins = jget<int>(d, "admins_total", 0);
    t.figures({{std::to_string(all), all > 1 ? "comptes" : "compte"}, {std::to_string(online), "en ligne"}, {std::to_string(admins), admins > 1 ? "admins" : "admin"}},
              g_.ui.theme().accent);
    t.line("En ligne : présences masquées comprises.", g_.ui.theme().textDim, 14);
    const std::string latest = jstr(d, "latest_client_version");
    if (!latest.empty()) t.pair("Dernière version publiée", latest, g_.ui.theme().text);
}

void AdminDashboard::activityCard(AdminCardText& t) {
    if (!ready(t, log_)) return;
    const Json& list = jfield(log_.data, "entries", Json::array());
    if (!list.is_array() || list.empty()) {
        t.line("Rien n'est encore inscrit au Journal.", g_.ui.theme().textDim);
        return;
    }
    for (const Json& e : list) {
        const adminnav::LogLine l = lineOf_ ? lineOf_(e) : adminnav::LogLine{};
        const Json& who = jfield(e, "actor", Json());
        const std::string actor = who.is_object() ? jstr(who, "username", "compte supprimé") : std::string();
        t.entry(adminnav::stampText(jstr(e, "at")), l.pill, l.color, actor, actor.empty() ? "Système : " + l.text : l.text);
    }
}

void AdminDashboard::challengesCard(AdminCardText& t) {
    if (!ready(t, challenges_)) return;
    const std::vector<AdminChallengePeriod> periods = AdminChallengePeriod::listFromJson(challenges_.data);
    bool any = false;
    static const std::pair<const char*, const char*> kKinds[] = {{"daily", "Défi du jour"}, {"weekly", "Défi de la semaine"}, {"monthly", "Défi du mois"}};
    for (const auto& [kind, name] : kKinds)
        for (const AdminChallengePeriod& p : periods) {
            if (p.kind != kind || !p.running()) continue;
            any = true;
            if (!p.parsed) {
                t.pair(name, "pas encore tiré", g_.ui.theme().textDim);
                break;
            }
            // A campaign level by its name in this game; a community level by the title its author gave it.
            const DailyChallenge& c = *p.parsed;
            const std::string title = challenge_ui::levelTitle(g_, c);
            const bool verbatim = c.community();
            t.pair(name, title, g_.ui.theme().text, verbatim);
            break;
        }
    if (!any) t.line("Aucun défi en cours.", g_.ui.theme().textDim);
    // What waits for an administrator: periods to come with rewards set, results already in.
    int chosen = 0;
    for (const AdminChallengePeriod& p : periods)
        if (!p.past() && !p.running() && p.parsed && p.parsed->source == "admin") ++chosen;
    if (chosen > 0)
        t.line(std::to_string(chosen) + (chosen > 1 ? " défis à venir choisis par un admin" : " défi à venir choisi par un admin"), g_.ui.theme().textDim, 14);
}

void AdminDashboard::raidsCard(AdminCardText& t) {
    if (!ready(t, raids_)) return;
    const int64_t now = raidui::nowUtc(raidui::skewOf(raids_.data));
    std::vector<raids::Event> events;
    for (const Json& j : jfield(raids_.data, "events", Json::array())) {
        raids::Event e = raids::parseEvent(j);
        if (e.valid) events.push_back(std::move(e));
    }
    std::sort(events.begin(), events.end(), [](const raids::Event& a, const raids::Event& b) { return a.startsAt < b.startsAt; });
    const raids::Event* current = nullptr;
    const raids::Event* last = nullptr;
    int drafts = 0;
    for (const raids::Event& e : events) {
        const raids::State st = raids::stateAt(e, now);
        if (st == raids::State::Draft) ++drafts;
        if (st == raids::State::Finished) last = &e;
        const bool live = st == raids::State::Open || st == raids::State::Scheduled || st == raids::State::Imminent || st == raids::State::Running;
        if (live && (!current || (st == raids::State::Running && raids::stateAt(*current, now) != raids::State::Running))) current = &e;
    }
    if (current) {
        const raids::State st = raids::stateAt(*current, now);
        t.line(raids::eventName(*current), g_.ui.theme().text, 18, FontFace::Bold);
        t.line(raids::stateLabel(st) + " · " + raidui::whenShort(current->startsAt), current->suspended ? g_.ui.theme().danger : g_.ui.theme().accent, 15);
        if (current->suspended) t.line("Suspendu : rien ne compte jusqu'à la reprise.", g_.ui.theme().danger, 14);
        const int clans = current->clans, players = current->players;
        t.line(std::to_string(clans) + (clans > 1 ? " clans inscrits · " : " clan inscrit · ") + std::to_string(players) + (players > 1 ? " joueurs" : " joueur"),
               g_.ui.theme().textDim, 15);
    } else {
        t.line("Aucun événement mondial à venir.", g_.ui.theme().textDim);
        if (last) t.pair("Dernier", raids::eventName(*last) + " · " + raidui::whenShort(last->startsAt), g_.ui.theme().text);
    }
    if (drafts > 0) t.line(std::to_string(drafts) + (drafts > 1 ? " brouillons non publiés" : " brouillon non publié"), g_.ui.theme().warm, 15);
}

void AdminDashboard::backupsCard(AdminCardText& t) {
    if (!ready(t, backups_)) return;
    const Json& list = jfield(backups_.data, "backups", Json::array());
    const Json* readyCopy = nullptr;
    bool running = false;
    int total = 0;
    for (const Json& b : list) {
        if (!b.is_object()) continue;
        ++total;
        const std::string s = jstr(b, "status");
        if (s == "running") running = true;
        if (s == "ready" && !readyCopy) readyCopy = &b;  // newest first
    }
    if (backups_.data.contains("maintenance") && backups_.data["maintenance"].is_object())
        t.line("Maintenance en cours : les joueurs ne peuvent rien modifier.", g_.ui.theme().warm, 15, FontFace::Bold);
    if (readyCopy) {
        const std::string kind = backupKind(jstr(*readyCopy, "kind"));
        t.pair("Dernière copie prête", adminnav::stampText(jstr(*readyCopy, "created_at")) + (kind.empty() ? std::string() : " · " + kind), g_.ui.theme().text);
        const std::string age = OnlineUi::ageOf(jstr(*readyCopy, "created_at"));
        if (!age.empty()) t.line(age, g_.ui.theme().textDim, 14);
    } else {
        t.line("Aucune copie prête pour l'instant.", g_.ui.theme().warm);
    }
    t.line(std::to_string(total) + (total > 1 ? " copies sur le serveur" : " copie sur le serveur"), g_.ui.theme().textDim, 15);
    if (running) t.line("Une copie est en cours.", g_.ui.theme().warm, 15);
    const Json& imports = jfield(backups_.data, "imports", Json::array());
    if (imports.is_array() && !imports.empty()) {
        const int waiting = static_cast<int>(imports.size());
        t.line(std::to_string(waiting) + (waiting > 1 ? " imports laissés en attente" : " import laissé en attente"), g_.ui.theme().warm, 15);
    }
}

void AdminDashboard::computerCard(AdminCardText& t) {
    const UITheme& th = g_.ui.theme();
    if (!reportsLoaded_) {
        t.line("Lecture des rapports de cet ordinateur…", th.textDim);
    } else if (reports_.empty()) {
        t.line("Aucun rapport sur cet ordinateur.", th.textDim);
    } else {
        int n[reports::kKindCount] = {0, 0, 0, 0};
        int open = 0;
        for (const reports::Entry& e : reports_) {
            ++n[static_cast<int>(e.kind)];
            if (e.kind == reports::Kind::Hang && !e.resolved) ++open;
        }
        const int crash = n[static_cast<int>(reports::Kind::Crash)], hang = n[static_cast<int>(reports::Kind::Hang)];
        const int slow = n[static_cast<int>(reports::Kind::Slow)], perf = n[static_cast<int>(reports::Kind::Performance)];
        std::vector<std::string> parts;
        if (crash) parts.push_back(std::to_string(crash) + (crash > 1 ? " plantages" : " plantage"));
        if (hang) parts.push_back(std::to_string(hang) + (hang > 1 ? " blocages" : " blocage"));
        if (slow) parts.push_back(std::to_string(slow) + (slow > 1 ? " lenteurs" : " lenteur"));
        if (perf) parts.push_back(std::to_string(perf) + (perf > 1 ? " rapports de performance" : " rapport de performance"));
        std::string all;
        for (const std::string& p : parts) all += (all.empty() ? "" : " · ") + p;
        t.line(all, crash > 0 ? th.warm : th.text, 15, FontFace::Bold);
        if (open > 0) t.line(std::to_string(open) + (open > 1 ? " blocages non résolus" : " blocage non résolu"), th.warm, 14);
        const reports::Entry& last = reports_.front();  // newest first
        t.pair("Le plus récent", std::string(reports::kindLabel(last.kind)) + " · " + adminnav::stampText(last.created), th.text);
    }
    // The TAS's trainings of this computer (they go on while the page is left).
    const TasTraining& tas = g_.tasTraining;
    const TasTraining::Job* job = nullptr;
    for (const auto& j : tas.jobs())
        if (j && (j->state == TasTraining::JobState::Running || j->state == TasTraining::JobState::Acquiring)) job = j.get();
    if (job) {
        std::string level = job->pair.levelId;
        if (const LevelEntry* le = g_.content.level(level)) level = le->name;
        t.pair("TAS", "entraînement en cours : " + level + " (" + categoryLabel(job->pair.category) + ")", th.success);
    } else {
        t.pair("TAS", "aucun entraînement en cours", th.textDim);
    }
    if (!tas.queue().empty()) {
        const int queued = static_cast<int>(tas.queue().size());
        t.line(std::to_string(queued) + (queued > 1 ? " courses en file d'attente" : " course en file d'attente"), th.textDim, 14);
    }
}

std::vector<AdminCard> AdminDashboard::cards() {
    std::vector<AdminCard> c = {
        {"players", "Joueurs", "players", "Voir les joueurs", 1, [this](AdminCardText& t) { playersCard(t); }},
        {"calendar", "Défis", "calendar", "Ouvrir le calendrier", 1, [this](AdminCardText& t) { challengesCard(t); }},
        {"raids", "Raids", "raids", "Ouvrir les raids", 1, [this](AdminCardText& t) { raidsCard(t); }},
        {"log", "Activité récente", "log", "Tout le journal", 2, [this](AdminCardText& t) { activityCard(t); }},
        {"backups", "Sauvegardes", "backups", "Voir les copies", 1, [this](AdminCardText& t) { backupsCard(t); }},
        {"reports", "Cet ordinateur", "reports", "Voir les rapports", 1, [this](AdminCardText& t) { computerCard(t); }},
    };
    if (addCards) addCards(c);
    return c;
}

void AdminDashboard::draw(const Rect& in, const std::function<void(const std::string&)>& open) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    pollReports();
    ui.pushId("dash");
    layout_ = Layout{};
    // The top line: when the figures were read, « Actualiser ».
    const float topH = ui.s(44);
    layout_.top = {in.x, in.y, in.w, topH};
    {
        const std::string label = "Actualiser";
        const float bw = std::min(in.w * 0.4f, ui.text().measure(label, FontFace::Bold, ui.s(17)).x + ui.s(44));
        layout_.refresh = {in.right() - bw, in.y, bw, topH};
        UIContext::ButtonStyle st;
        st.small = true;
        st.fontSize = 17;
        if (cframe::button(ui, "refresh", layout_.refresh, label, st)) enter(true);
        const std::string note = "Lu à " + readAt_ + " · chaque carte ouvre sa section (clic, Entrée ou A).";
        const float room = layout_.refresh.x - ui.s(16) - in.x;
        const float fs = ui.fitFont(note, FontFace::Body, 15, room, 0.8f);
        ui.label(ui.elide(note, FontFace::Body, fs, room), {in.x, in.y + topH * 0.5f}, fs, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
    }
    const Rect area{in.x, in.y + topH + ui.s(16), in.w, in.bottom() - (in.y + topH + ui.s(16))};
    layout_.grid = area;
    std::vector<AdminCard> list = cards();
    std::vector<int> spans;
    for (const AdminCard& c : list) spans.push_back(c.span);
    const adminnav::CardGrid G = adminnav::cardGrid(ui, area, spans);
    const bool scrolls = G.content > area.h + 0.5f;
    if (scrolls) ui.beginScroll("cards", area, G.content);
    const float off = scrolls ? ui.scrollOffset() : 0.0f;
    for (size_t i = 0; i < list.size() && i < G.cards.size(); ++i) {
        const AdminCard& card = list[i];
        Rect r = G.cards[i];
        r.y -= off;
        if (scrolls) r.w -= ui.s(14);  // the scroll bar's lane kept free
        const std::string id = "card" + card.section + std::to_string(i);
        bool hov = false;
        if (ui.hotspot(id, r, &hov)) {
            if (card.action) card.action();
            else if (open) open(card.section);
        }
        const bool focus = ui.focused(id);
        layout_.cards.push_back(r);
        layout_.sections.push_back(card.section);
        if (r.bottom() < area.y || r.y > area.bottom()) {
            layout_.texts.emplace_back();
            continue;
        }
        const float rad = ui.s(12);
        art.panel(r, rad, focus || hov ? Color{24, 36, 72, 240} : Color{13, 21, 44, 228});
        art.rim(r, rad, ui.theme().accent.withAlphaF(focus ? 0.8f : hov ? 0.5f : 0.22f), std::max(1.0f, ui.s(focus ? 2.0f : 1.0f)));
        std::vector<Rect> texts;
        // The title row: its icon, its title, what the click does at the right (when there is room for both).
        const float pad = ui.s(18), rowH = ui.s(40);
        const Rect icon{r.x + pad, r.y + ui.s(14) + (rowH - ui.s(24)) * 0.5f, ui.s(24), ui.s(24)};
        lineicon::draw(ui, card.glyph, icon, ui.theme().accent);
        const float tx = icon.right() + ui.s(12), cy = r.y + ui.s(14) + rowH * 0.5f, right = r.right() - pad;
        const std::string link = (card.link.empty() ? std::string("Ouvrir") : card.link) + " ›";
        const float lw = ui.text().measure(link, FontFace::Body, ui.s(14)).x;
        const float titleW = ui.text().measure(card.title, FontFace::Bold, ui.s(19)).x;
        const bool showLink = tx + std::min(titleW, ui.s(120)) + ui.s(14) + lw <= right;
        const float troom = (showLink ? right - lw - ui.s(14) : right) - tx;
        const float ts = ui.fitFont(card.title, FontFace::Bold, 19, troom, 0.8f);
        const std::string tshown = ui.elide(card.title, FontFace::Bold, ts, troom);
        const float tw = std::min(troom, ui.text().measure(tshown, FontFace::Bold, ui.s(ts)).x);
        ui.label(tshown, {tx, cy}, ts, focus || hov ? Color::white() : ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
        texts.push_back({tx, cy - ui.s(12), tw, ui.s(24)});
        if (showLink) {
            ui.label(link, {right, cy}, 14, focus || hov ? ui.theme().accent : ui.theme().textDim, Align::Right, FontFace::Body, VAlign::Middle);
            texts.push_back({right - lw, cy - ui.s(9), lw, ui.s(18)});
        }
        // The body, its lines one under the other.
        const Rect body{r.x + pad, r.y + ui.s(14) + rowH + ui.s(8), r.w - 2.0f * pad, r.bottom() - ui.s(14) - (r.y + ui.s(14) + rowH + ui.s(8))};
        if (body.h > ui.s(10) && card.body) {
            ui.r().pushClip(body);
            AdminCardText t(ui, body);
            card.body(t);
            ui.r().popClip();
            texts.insert(texts.end(), t.boxes().begin(), t.boxes().end());
        }
        layout_.texts.push_back(std::move(texts));
    }
    if (scrolls) ui.endScroll();
    ui.popId();
}

}  // namespace cosmic
