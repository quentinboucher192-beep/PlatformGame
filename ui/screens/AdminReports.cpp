#include "ui/screens/AdminReports.h"

#include <SDL3/SDL_clipboard.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <format>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/FramePacer.h"
#include "engine/core/I18n.h"
#include "engine/core/Log.h"
#include "engine/core/Perf.h"
#include "engine/core/PerfReport.h"
#include "engine/core/ReportExtras.h"
#include "engine/core/Tasks.h"
#include "game/GameServices.h"
#include "ui/widgets/CosmicFrame.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

using charts::fz;

namespace {

/// A report's summary as shown. Its pieces (« A · B ») that start with code — an exception's type and message
/// (« std::bad_alloc : bad allocation »), an assert's text, a file — are data, shown as they are; the others are
/// translated by the dictionary (their models: « venue de la tâche {0} », the task's file:line kept as it is). A
/// summary without such a piece is drawn as usual (translated when drawn).
std::string shownSummary(const std::string& s) {
    static const std::string_view kSep = " · ";
    auto technical = [](std::string_view piece) {
        const std::string_view first = piece.substr(0, piece.find(' '));
        return first.find("::") != std::string_view::npos || first.find('_') != std::string_view::npos ||
               first.find('/') != std::string_view::npos || first.find('\\') != std::string_view::npos ||
               first.find('`') != std::string_view::npos;
    };
    bool any = false;
    for (size_t start = 0;;) {
        const size_t f = s.find(kSep, start);
        any = any || technical(std::string_view(s).substr(start, f == std::string::npos ? std::string::npos : f - start));
        if (f == std::string::npos) break;
        start = f + kSep.size();
    }
    if (!any || i18n::language() == Language::French) return s;
    const i18n::Dictionary& english = i18n::dictionary(Language::English);
    std::string out;
    for (size_t start = 0;;) {
        const size_t f = s.find(kSep, start);
        const std::string piece = s.substr(start, f == std::string::npos ? std::string::npos : f - start);
        out += technical(piece) ? piece : english.translate(piece);
        if (f == std::string::npos) break;
        out += kSep;
        start = f + kSep.size();
    }
    return i18n::keep(out);
}

constexpr const char* kIcons = "ui/report_icons.png";  // tools/assetgen/environment/report_icons.py, in the order of reports::Kind

Color kindColor(reports::Kind k) {
    switch (k) {
        case reports::Kind::Performance: return {90, 220, 255, 255};
        case reports::Kind::Slow: return {255, 180, 80, 255};
        case reports::Kind::Hang: return {190, 130, 255, 255};
        case reports::Kind::Crash: return {255, 96, 110, 255};
    }
    return {226, 236, 245, 255};
}

/// The title of a report's preview.
const char* kindTitle(reports::Kind k) {
    switch (k) {
        case reports::Kind::Performance: return "Rapport de performance";
        case reports::Kind::Slow: return "Rapport de lenteur";
        case reports::Kind::Hang: return "Rapport de blocage";
        case reports::Kind::Crash: return "Rapport de plantage";
    }
    return "Rapport";
}

/// What wrote a report, in words.
std::string triggerText(const std::string& t) {
    if (t == "manual") return "écrit à la demande";
    if (t == "session_end") return "écrit à la fin de la session";
    if (t == "watchdog") return "écrit par la surveillance du jeu";
    if (t == "low_fps") return "écrit pendant la partie (images/s très basses)";
    if (t == "unexpected_exit") return "trouvé au lancement suivant";
    if (t == "closed_while_hung") return "trouvé au lancement suivant";
    if (t == "signal" || t == "exception" || t == "terminate") return "écrit au moment du plantage";
    return {};
}

/// "12,3" (French decimal comma, digits grouped by thousands).
std::string num(double v, int decimals = 0) {
    std::string s = std::format("{:.{}f}", v, decimals);
    std::string frac;
    if (const size_t dot = s.find('.'); dot != std::string::npos) {
        frac = "," + s.substr(dot + 1);
        s = s.substr(0, dot);
    }
    std::string sign;
    if (!s.empty() && s[0] == '-') {
        sign = "-";
        s = s.substr(1);
    }
    std::string grouped;
    for (size_t i = 0; i < s.size(); ++i) {
        if (i > 0 && (s.size() - i) % 3 == 0) grouped += ' ';
        grouped += s[i];
    }
    return sign + grouped + frac;
}

std::string msText(double ms) { return num(ms, ms < 10.0 ? 1 : 0) + " ms"; }

std::string durationText(double s) {
    if (s < 60.0) return num(s, s < 10.0 ? 1 : 0) + " s";
    const int64_t t = static_cast<int64_t>(std::lround(s));
    if (t < 3600) return std::format("{} min {:02} s", t / 60, t % 60);
    return std::format("{} h {:02} min", t / 3600, (t / 60) % 60);
}

std::string bytesText(int64_t b) {
    if (b < 1024) return std::format("{} o", b);
    if (b < 1024 * 1024) return num(static_cast<double>(b) / 1024.0, b < 10 * 1024 ? 1 : 0) + " Ko";
    return num(static_cast<double>(b) / (1024.0 * 1024.0), 1) + " Mo";
}

/// "10/12/2026 16:04" (local time) of "2026-12-10T15:04:05Z".
std::string localDate(const std::string& iso) {
    int y = 0, mo = 0, d = 0, h = 0, mi = 0, se = 0;
    if (std::sscanf(iso.c_str(), "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &se) < 5 || mo < 1 || mo > 12 || d < 1 || d > 31) return iso;
    using namespace std::chrono;
    const sys_seconds at = sys_days{year{y} / month{static_cast<unsigned>(mo)} / day{static_cast<unsigned>(d)}} + hours{h} + minutes{mi} + seconds{se};
    const std::time_t t = system_clock::to_time_t(at);
    std::tm tmv{};
#ifdef _WIN32
    localtime_s(&tmv, &t);
#else
    localtime_r(&t, &tmv);
#endif
    char buf[32];
    std::strftime(buf, sizeof buf, "%d/%m/%Y %H:%M", &tmv);
    return buf;
}

std::string fpsLimitText(int limit) {
    if (limit == kFpsUnlimited) return "Illimitées";
    if (limit == kFpsVSync) return "Synchronisation verticale";
    return std::format("{} images/s", limit);
}

double jnum(const Json& j, const char* key, double def = 0.0) {
    if (!j.is_object()) return def;
    auto it = j.find(key);
    return it != j.end() && it->is_number() ? it->get<double>() : def;
}

std::string jtext(const Json& j, const char* key) {
    if (!j.is_object()) return {};
    auto it = j.find(key);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}

// ------------------------------------------------------------------ 2.132: the developer's sections

/// A member of a report, or null (never inserted: the report is kept as it was read, for « Copier le rapport »).
const Json& field(const Json& j, const char* key) {
    static const Json kNull;
    if (!j.is_object()) return kNull;
    auto it = j.find(key);
    return it != j.end() ? *it : kNull;
}

/// A value as text: a string as it is, a number or a boolean written.
std::string valueText(const Json& v) {
    if (v.is_string()) return v.get<std::string>();
    if (v.is_null()) return {};
    return v.dump();
}

/// "812 Mo", "12,3 Go" (a number of megabytes).
std::string mbText(double mb) { return mb >= 10240.0 ? num(mb / 1024.0, 1) + " Go" : num(mb) + " Mo"; }

/// A frame of a stack, numbered: "0  cosmic::GameScene::update · GameScene.cpp:1841 · CosmicPlatformer.exe+0x1a2b".
std::string frameLine(size_t i, const Json& f) {
    std::string t = f.is_string() ? f.get<std::string>() : jtext(f, "text");
    if (t.empty()) t = jtext(f, "name");
    return std::to_string(i) + "  " + t;
}

/// The French name of a measure of the memory (in MB) of a report.
const char* memoryLabel(const std::string& k) {
    static const std::pair<const char*, const char*> kNames[] = {
        {"working_set_mb", "Mémoire de travail"},
        {"peak_working_set_mb", "Pic de la mémoire de travail"},
        {"private_mb", "Mémoire privée"},
        {"commit_mb", "Mémoire engagée"},
        {"peak_commit_mb", "Pic de la mémoire engagée"},
        {"virtual_mb", "Espace d'adressage réservé"},
        {"total_mb", "Mémoire de l'ordinateur"},
        {"available_mb", "Mémoire libre de l'ordinateur"},
        {"commit_limit_mb", "Limite de la mémoire engagée"},
        {"page_total_mb", "Limite de la mémoire engagée"},
        {"commit_available_mb", "Mémoire engageable restante"},
        {"page_available_mb", "Mémoire engageable restante"},
        {"swap_total_mb", "Mémoire d'échange"},
        {"swap_free_mb", "Mémoire d'échange libre"},
    };
    for (const auto& [key, label] : kNames)
        if (k == key) return label;
    return nullptr;
}

/// The French name of a key of the game's context (engine/core/DiagState.h).
const char* contextLabel(const std::string& k) {
    static const std::pair<const char*, const char*> kNames[] = {
        {"mode", "Mode de jeu"},
        {"sim_step", "Pas de la simulation"},
        {"entities", "Objets du niveau"},
        {"players", "Joueurs"},
        {"online", "Cosmic Online"},
        {"sim_version", "Version de la simulation"},
        {"ranking_generation", "Génération des classements"},
        {"settings", "Réglages"},
        {"textures", "Textures chargées"},
        {"texture_mb", "Mémoire des textures (Mo)"},
        {"animations", "Animations chargées"},
        {"sounds", "Sons chargés"},
        {"draw_calls", "Appels de dessin par image"},
        {"fps", "Images par seconde"},
        {"top_textures", "Plus grandes textures"},
        {"textures_waiting", "Textures sans leurs pixels (non dessinées)"},
        {"terrain_chunks", "Morceaux de terrain en mémoire"},
        {"terrain_mb", "Mémoire du terrain (Mo)"},
        {"text_mb", "Mémoire des textes (Mo)"},
        {"sound_mb", "Mémoire des sons (Mo)"},
        {"mem_working_mb", "Mémoire de travail (Mo)"},
        {"mem_commit_mb", "Mémoire engagée (Mo)"},
        {"mem_free_mb", "Mémoire libre de l'ordinateur (Mo)"},
        // 2.143.1: every holder of memory (docs/PERFORMANCE.md « Mémoire et chargements »).
        {"images_mb", "Images sur la carte graphique (Mo)"},
        {"target_mb", "Surfaces de dessin (Mo)"},
        {"decoded_mb", "Pixels décodés en attente et boîtes visibles (Mo)"},
        {"decoding", "Images en lecture (file + en cours + envoi)"},
        {"heap_mb", "Tas : utilisé / gardé (Mo)"},
        {"online_cache_mb", "Réponses en ligne gardées (Mo)"},
        {"online_cache_entries", "Réponses en ligne gardées"},
        {"raid_sim_mb", "Mondes du raid simulé (Mo, à leur construction)"},
        {"raid_sim_groups", "Groupes du raid simulé"},
        {"mem_other_mb", "Mémoire engagée non détaillée (Mo)"},
        {"screen", "Écran (bureau, échelle, pixels de la fenêtre)"},
    };
    for (const auto& [key, label] : kNames)
        if (k == key) return label;
    return nullptr;
}

}  // namespace

/// What a report shows, read once from its file (never from the JSON at each frame).
struct AdminReports::Preview {
    reports::Kind kind = reports::Kind::Performance;
    std::string file, created, version, summary, trigger;
    bool resolved = false;
    std::vector<std::pair<std::string, std::string>> system, context;
    // Performance, lenteur.
    struct Stat {
        std::string label, value;
        Color color;
    };
    std::vector<Stat> stats;
    std::vector<Vec2> avg, worst;  // the timeline (x: seconds), else the last frames (x: their index)
    bool perSecond = true;
    struct Phase {
        std::string name;
        double avgMs = 0.0, worstMs = 0.0;
    };
    std::vector<Phase> phases;
    struct Action {
        std::string name, scene, level;
        double count = 0, slow = 0, blocking = 0, totalMs = 0, avgMs = 0, worstMs = 0, worstAtS = 0;
    };
    std::vector<Action> actions;
    struct Hitch {
        double atS = 0, ms = 0, actionMs = 0;
        std::string action, scene, level;
        double pageFaults = 0;  // 2.145: the game's page faults during that frame (0: unknown)
    };
    std::vector<Hitch> hitches;
    std::vector<std::pair<double, std::string>> crumbs;
    // Blocage.
    std::vector<std::pair<std::string, double>> stack;  // outermost first
    // Plantage.
    std::vector<std::pair<std::string, std::string>> crash;
    std::vector<std::string> scopes, frames;
    // 2.132: what a developer needs (the sections that fold, « Copier le rapport », « Exporter »).
    std::shared_ptr<const Json> raw;  // the report as it was read
    struct Section {
        std::string title;  // French
        std::string count;  // after the title (a number)
        std::vector<std::pair<std::string, std::string>> pairs;
        bool verbatimValues = true;
        std::vector<std::string> lines;  // shown as they are (stacks, log, modules)
        std::vector<char> strong;        // per line: a title (a thread, a task)
        bool unfolded = false;           // at first
        bool history = false;            // the memory's history (Preview::history)
    };
    std::vector<Section> sections;
    struct MemRow {
        std::string at, when;  // when: translated already
        double working = -1, commit = -1, available = -1;
    };
    std::vector<MemRow> history;
    Language lang = Language::French;  // the words put together when it was read (read again in another language)
};

AdminReports::AdminReports(GameServices& g, std::function<void(const std::string&, bool)> say) : g_(g), say_(std::move(say)) {}

AdminReports::~AdminReports() { settle(); }

void AdminReports::settle() {
    for (int i = 0; i < 3; ++i) {
        if (writing_.valid()) writing_.wait();
        poll();
        if (listing_.valid()) listing_.wait();
        poll();
        if (detailLoad_.valid()) detailLoad_.wait();
        poll();
        if (exporting_.valid()) exporting_.wait();
        poll();
    }
}

void AdminReports::enter(bool force) {
    if (!loaded_ || force) startListing();
}

void AdminReports::open(const std::string& file) {
    if (file == "generate") {
        generateSoon_ = true;
        return;
    }
    if (file == kLive) {
        select(kLive);
        return;
    }
    wanted_ = file;
    scrollToSelected_ = true;
}

void AdminReports::startListing() {
    if (listing_.valid()) return;
    const fs::path dir = reports::directory();
    listing_ = COSMIC_ASYNC([dir] { return reports::list(dir); });
}

void AdminReports::poll() {
    if (std::optional<bool> opened = folderOpener_.poll())
        say_(*opened ? "Dossier des rapports ouvert." : "Le dossier ne s'ouvre pas sur cet ordinateur.", !*opened);
    if (listing_.valid() && listing_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        entries_ = task::take(listing_, "Liste des rapports").value_or(std::vector<reports::Entry>{});  // failed: none listed
        loaded_ = true;
        if (!wanted_.empty()) {
            for (const reports::Entry& e : entries_)
                if (e.file == wanted_) {
                    filter_ = filter_ >= 0 && filter_ != static_cast<int>(e.kind) ? -1 : filter_;
                    select(e.file);
                    scrollToSelected_ = true;
                }
            wanted_.clear();
        }
        // The selection gone (deleted, pruned): the first report shown (2.132: the live curve when there is none).
        const std::vector<int> list = shown();
        bool still = selected_ == kLive;
        for (int i : list) still = still || entries_[static_cast<size_t>(i)].file == selected_;
        if (!still) {
            selected_.clear();
            preview_.reset();
            select(list.empty() ? std::string(kLive) : entries_[static_cast<size_t>(list.front())].file);
        }
    }
    if (detailLoad_.valid() && detailLoad_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        std::optional<Json> j = task::take(detailLoad_, "Lecture d'un rapport").value_or(std::nullopt);  // failed: unreadable
        if (detailFor_ != selected_) {
            if (!selected_.empty()) select(selected_);  // chosen meanwhile: read now
        } else if (!j) {
            detailFailed_ = true;
        } else {
            auto p = std::make_unique<Preview>();
            p->file = detailFor_;
            p->kind = reports::kindFromId(jtext(*j, "type")).value_or(reports::Kind::Performance);
            p->created = jtext(*j, "created");
            p->version = jtext(*j, "game_version");
            p->summary = jtext(*j, "summary");
            p->trigger = jtext(*j, "trigger");
            p->resolved = j->value("resolved", false);
            const Json& sys = (*j)["system"];
            if (!jtext(sys, "os").empty()) p->system.push_back({"Système", jtext(sys, "os")});
            if (!jtext(sys, "renderer").empty()) p->system.push_back({"Rendu", jtext(sys, "renderer")});
            if (!jtext(sys, "display").empty()) p->system.push_back({"Affichage", jtext(sys, "display")});
            if (jnum(sys, "cpu_cores") > 0) p->system.push_back({"Processeurs logiques", num(jnum(sys, "cpu_cores"))});
            if (jnum(sys, "ram_mb") > 0) p->system.push_back({"Mémoire", num(jnum(sys, "ram_mb") / 1024.0, 1) + " Go"});
            if (sys.is_object() && sys.contains("fps_limit"))
                p->system.push_back({"Images par seconde", fpsLimitText(static_cast<int>(jnum(sys, "fps_limit")))});
            const Json& ctx = (*j)["context"];
            if (!jtext(ctx, "scene").empty()) p->context.push_back({"Écran", jtext(ctx, "scene")});
            if (!jtext(ctx, "level").empty()) p->context.push_back({"Niveau", jtext(ctx, "level")});
            if (const Json& crumbs = (*j)["breadcrumbs"]; crumbs.is_array())
                for (const Json& c : crumbs) p->crumbs.push_back({jnum(c, "at_s"), jtext(c, "text")});
            if (p->kind == reports::Kind::Performance || p->kind == reports::Kind::Slow) {
                const Json& f = (*j)["frames"];
                p->stats.push_back({"Images/s en moyenne", num(jnum(f, "avg_fps")), kindColor(reports::Kind::Performance)});
                p->stats.push_back({"Images/s du 1 % le plus lent", num(jnum(f, "low1_fps")), Color{226, 236, 245, 255}});
                p->stats.push_back({"Pire image", msText(jnum(f, "worst_ms")), Color{255, 180, 80, 255}});
                p->stats.push_back({"Saccades (≥ 50 ms)", num(jnum(f, "hitches")), jnum(f, "hitches") > 0 ? Color{255, 180, 80, 255} : Color{120, 230, 140, 255}});
                p->stats.push_back({"Arrêts (≥ 250 ms)", num(jnum(f, "stalls")), jnum(f, "stalls") > 0 ? Color{255, 96, 110, 255} : Color{120, 230, 140, 255}});
                p->stats.push_back({"Durée de la session", durationText(jnum(*j, "session_s")), Color{226, 236, 245, 255}});
                if (const Json& tl = (*j)["timeline"]; tl.is_array() && tl.size() >= 2) {
                    // One point a second; the seconds the window was idle (no frame) left out.
                    for (size_t i = 0; i < tl.size(); ++i) {
                        if (!tl[i].is_array() || tl[i].size() < 3 || tl[i][2].get<double>() <= 0) continue;
                        const float x = static_cast<float>(i);
                        p->avg.push_back({x, tl[i][0].get<float>()});
                        p->worst.push_back({x, tl[i][1].get<float>()});
                    }
                }
                if (p->avg.size() < 2) {
                    p->avg.clear();
                    p->worst.clear();
                    p->perSecond = false;
                    if (const Json& rc = (*j)["recent"]; rc.is_array())
                        for (size_t i = 0; i < rc.size(); ++i) p->avg.push_back({static_cast<float>(i), rc[i].get<float>()});
                }
                if (const Json& ph = (*j)["phases"]; ph.is_array())
                    for (const Json& x : ph) p->phases.push_back({jtext(x, "name"), jnum(x, "avg_ms"), jnum(x, "worst_ms")});
                if (const Json& ac = (*j)["actions"]; ac.is_array())
                    for (const Json& a : ac) {
                        Preview::Action pa;
                        pa.name = jtext(a, "name");
                        pa.scene = jtext(a, "worst_scene");
                        pa.level = jtext(a, "worst_level");
                        pa.count = jnum(a, "count");
                        pa.slow = jnum(a, "slow");
                        pa.blocking = jnum(a, "blocking");
                        pa.totalMs = jnum(a, "total_ms");
                        pa.avgMs = jnum(a, "avg_ms");
                        pa.worstMs = jnum(a, "worst_ms");
                        pa.worstAtS = jnum(a, "worst_at_s");
                        p->actions.push_back(std::move(pa));
                    }
                if (const Json& hs = (*j)["hitches"]; hs.is_array())
                    for (const Json& h : hs)
                        p->hitches.push_back({jnum(h, "at_s"), jnum(h, "ms"), jnum(h, "action_ms"), jtext(h, "action"), jtext(h, "scene"), jtext(h, "level"),
                                              jnum(h, "page_faults")});
                std::reverse(p->hitches.begin(), p->hitches.end());  // the last first
            } else if (p->kind == reports::Kind::Hang) {
                if (const Json& st = (*j)["stack"]; st.is_array())
                    for (const Json& f : st) p->stack.push_back({jtext(f, "name"), jnum(f, "since_ms")});
                if (const Json& rc = (*j)["recent"]; rc.is_array())
                    for (size_t i = 0; i < rc.size(); ++i) p->avg.push_back({static_cast<float>(i), rc[i].get<float>()});
                p->perSecond = false;
                using Pair = std::pair<std::string, std::string>;
                p->context.insert(p->context.begin(), Pair{"Seuil de la surveillance", durationText(jnum(*j, "threshold_s"))});
                p->context.insert(p->context.begin(), Pair{"Durée du blocage", durationText(jnum(*j, "blocked_s"))});
                p->context.insert(p->context.begin(), Pair{"État", p->resolved ? "Résolu : le jeu a repris" : "Non résolu"});
                p->context.push_back({"Moment de la session", durationText(jnum(*j, "session_s"))});
            } else {
                const Json& c = (*j)["crash"];
                if (!jtext(c, "description").empty()) p->crash.push_back({"Cause", jtext(c, "description")});
                if (!jtext(c, "code").empty()) p->crash.push_back({"Code", jtext(c, "code")});
                if (!jtext(c, "address").empty()) p->crash.push_back({"Adresse", jtext(c, "address")});
                if (!jtext(c, "message").empty()) p->crash.push_back({"Message", jtext(c, "message")});
                if (!jtext(*j, "session_started").empty()) p->crash.push_back({"Session commencée", localDate(jtext(*j, "session_started"))});
                if (j->value("dump", false)) p->crash.push_back({"Minidump", "enregistré à côté du rapport"});
                if (!jtext(*j, "hang_report").empty()) p->crash.push_back({"Rapport de blocage", jtext(*j, "hang_report")});
                if (const Json& sc = (*j)["scopes"]; sc.is_array())
                    for (auto it = sc.rbegin(); it != sc.rend(); ++it)
                        if (it->is_string()) p->scopes.push_back(it->get<std::string>());
                if (const Json& st = (*j)["stack"]; st.is_array())
                    for (const Json& f : st)
                        if (f.is_string()) p->frames.push_back(f.get<std::string>());
            }
            readDebug(*p, *j);
            p->raw = std::make_shared<const Json>(std::move(*j));
            preview_ = std::move(p);
            contentH_ = 0.0f;
            chartCursor_ = actionCursor_ = -1;
        }
    }
    if (exporting_.valid() && exporting_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        if (task::take(exporting_, "l'export d'un rapport").value_or(std::nullopt))
            say_("Export écrit à côté du rapport : un .zip (le rapport, sa version lisible, son minidump s'il en a un).", false);
        else
            say_("L'export ne s'écrit pas (dossier des rapports en lecture seule ?).", true);
    }
    if (writing_.valid() && writing_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        std::optional<fs::path> f = task::take(writing_, "Écriture d'un rapport de performance").value_or(std::nullopt);
        if (f) {
            say_("Rapport de performance écrit.", false);
            filter_ = -1;
            open(Paths::toUtf8(f->filename()));
            startListing();
        } else {
            say_("Le rapport ne s'écrit pas (dossier des rapports en lecture seule ?).", true);
        }
    }
}

void AdminReports::select(const std::string& file) {
    selected_ = file;
    detailFailed_ = false;
    if (file == kLive) {
        preview_.reset();
        return;
    }
    if (preview_ && preview_->file == file) return;
    preview_.reset();
    if (detailLoad_.valid()) return;  // read when the one under way is done (poll)
    fs::path path;
    for (const reports::Entry& e : entries_)
        if (e.file == file) path = e.path;
    if (path.empty()) return;
    detailFor_ = file;
    detailLoad_ = COSMIC_ASYNC([path] { return reports::load(path); });
}

std::vector<int> AdminReports::shown() const {
    std::vector<int> out;
    for (size_t i = 0; i < entries_.size(); ++i)
        if (filter_ < 0 || static_cast<int>(entries_[i].kind) == filter_) out.push_back(static_cast<int>(i));
    return out;
}

void AdminReports::generate() {
    if (writing_.valid()) return;
    // The snapshot on this thread (a copy of the monitor: a few milliseconds at most); the report
    // made and written by a worker.
    perf::Snapshot snap = perf::monitor().snapshot(perf::nowNs());
    if (snap.frames == 0) {
        say_("Pas encore assez d'images mesurées : réessayez dans un instant.", true);
        return;
    }
    const fs::path dir = reports::directory();
    writing_ = COSMIC_ASYNC([snap = std::move(snap), dir] {
        Json report = perf::reportJson(snap, reports::Kind::Performance, "manual");
        reports::addDebugInfo(report);  // the build, the memory and its history, the context, the log, the modules
        return reports::write(report, dir);
    });
}

void AdminReports::openFolder() {
    const fs::path dir = reports::directory();
    std::error_code ec;
    fs::create_directories(dir, ec);
    // Off the main thread: the file manager may take seconds to answer (ShellExecute), the game drawing meanwhile;
    // poll() says how it went.
    if (folderOpener_.open(UrlOpener::fileUrl(dir))) {
        say_("Ouverture du dossier…", false);
    } else {
        folderOpener_.poll();
        say_("Le dossier ne s'ouvre pas sur cet ordinateur.", true);
    }
}

// ------------------------------------------------------------------ drawing helpers

void AdminReports::text(const std::string& t, const Rect& box, float size, Color c, Align a, FontFace face, bool verbatim) {
    if (t.empty() || box.w <= 0.0f) return;
    UIContext& ui = g_.ui;
    std::optional<i18n::Verbatim> raw;
    if (verbatim) raw.emplace();
    const float fs = ui.fitFont(t, face, size, box.w, 0.8f);
    const std::string shownText = ui.elide(t, face, fs, box.w);
    const float w = std::min(box.w, ui.text().measure(shownText, face, ui.s(fs)).x);
    const float x = a == Align::Left ? box.x : a == Align::Right ? box.right() : box.center().x;
    ui.label(shownText, {x, box.center().y}, fs, c, a, face, VAlign::Middle);
    const float lh = ui.s(fs);
    const Rect r{a == Align::Left ? box.x : a == Align::Right ? box.right() - w : box.center().x - w * 0.5f, box.center().y - lh * 0.5f, w, lh};
    if (clip_.w > 0.0f && (r.y < clip_.y - 0.5f || r.bottom() > clip_.bottom() + 0.5f)) return;  // scrolled out (clipped)
    layout_.texts.push_back({r, shownText, fs, face, verbatim, area_});
}

float AdminReports::wrapped(const std::string& t, Vec2 pos, float width, float size, Color c, bool verbatim) {
    UIContext& ui = g_.ui;
    std::optional<i18n::Verbatim> raw;
    if (verbatim) raw.emplace();
    const Vec2 used = ui.labelWrapped(t, pos, width, size, c);
    const Rect r{pos.x, pos.y, std::min(width, used.x), used.y};
    if (!(clip_.w > 0.0f && (r.y < clip_.y - 0.5f || r.bottom() > clip_.bottom() + 0.5f))) layout_.texts.push_back({r, t, size, FontFace::Body, verbatim, area_});
    return used.y;
}

void AdminReports::block(const Rect& r) {
    Rect v = r;
    if (clip_.w > 0.0f) {
        const float top = std::max(r.y, clip_.y), bottom = std::min(r.bottom(), clip_.bottom());
        if (bottom <= top) return;  // scrolled out
        v.y = top;
        v.h = bottom - top;
    }
    layout_.blocks.push_back(v);
}

float AdminReports::heading(const std::string& title, float x, float y, float w) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    // A stop of the keyboard and the gamepad: the scroll follows it down the report.
    const float h = ui.s(34);
    const Rect r{x, y, w, h};
    const std::string id = "sec" + title;
    ui.hotspot(id, r);
    if (ui.focused(id) && !ui.usingPointer()) art.panel(r, ui.s(6), ui.theme().accent.withAlpha(40));
    text(title, {x + ui.s(4), y, w - ui.s(8), h}, 18, ui.theme().accent, Align::Left, FontFace::Bold);
    art.flat({x, y + h - ui.s(2), w, ui.s(1)}, 0.0f, ui.theme().accent.withAlpha(70));
    return y + h + ui.s(8);
}

void AdminReports::drawPairs(const std::vector<std::pair<std::string, std::string>>& pairs, float x, float& y, float w, bool verbatimValues) {
    if (pairs.empty()) return;
    UIContext& ui = g_.ui;
    const float fs = fz(ui, 15);
    float lw = 0.0f;
    for (const auto& [label, value] : pairs) lw = std::max(lw, ui.text().measure(label, FontFace::Body, ui.s(fs)).x);
    lw = std::min(lw + ui.s(16), w * 0.42f);
    const float rowH = ui.s(26);
    for (const auto& [label, value] : pairs) {
        text(label, {x, y, lw - ui.s(10), rowH}, fs, ui.theme().textDim);
        // Identifiers (a screen's class, a level's id, a code, an address) are shown as they are.
        const bool raw = verbatimValues || label == "Écran" || label == "Niveau" || label == "Code" || label == "Adresse" ||
                         label == "Message" || label == "Rapport de blocage" || label == "Système" || label == "Rendu" || label == "Nom" ||
                         label == "Type de l'exception" || label == "Adresse visée" || label == "Fil" || label == "Tâche" ||
                         label == "Erreur du minidump" || label == "Processeur" || label == "Carte graphique" || label == "Pilote graphique";
        text(value, {x + lw, y, w - lw, rowH}, fs, ui.theme().text, Align::Left, FontFace::Body, raw);
        y += rowH;
    }
    y += ui.s(10);
}

void AdminReports::drawCrumbs(const Preview& p, float x, float& y, float w) {
    if (p.crumbs.empty()) return;
    UIContext& ui = g_.ui;
    y = heading("Fil des événements", x, y, w);
    const float fs = fz(ui, 14), rowH = ui.s(24);
    const float tw = ui.text().measure("9 999,9 s", FontFace::Body, ui.s(fs)).x + ui.s(14);
    // The last ones first (the ones before what the report tells).
    const size_t n = std::min<size_t>(p.crumbs.size(), 24);
    for (size_t k = 0; k < n; ++k) {
        const auto& [at, t] = p.crumbs[p.crumbs.size() - 1 - k];
        text(num(at, 1) + " s", {x, y, tw - ui.s(10), rowH}, fs, ui.theme().textDim, Align::Right);
        // « Écran : GameScene »: the screen's class is an identifier, shown as it is (the word before it translated).
        static constexpr std::string_view kScreen = "Écran : ";
        // 2.132: « Échec en arrière-plan : Parcours du niveau (type : message) »: the words translated, the
        // exception's type and message (C++ library text) shown as they are.
        static constexpr std::string_view kWorker = "Échec en arrière-plan : ";
        std::string line = t;
        if (t.rfind(kScreen, 0) == 0) {
            line = i18n::keep(i18n::tr("Écran :") + " " + t.substr(kScreen.size()));
        } else if (t.rfind(kWorker, 0) == 0) {
            const std::string rest = t.substr(kWorker.size());
            const size_t open = rest.find(" (");
            const std::string what = rest.substr(0, open);
            line = i18n::keep(i18n::tr("Échec en arrière-plan :") + " " + i18n::tr(what) + (open == std::string::npos ? std::string() : rest.substr(open)));
        }
        text(line, {x + tw, y, w - tw, rowH}, fs, ui.theme().text);
        y += rowH;
    }
    y += ui.s(12);
}

// ------------------------------------------------------------------ the tab

void AdminReports::draw(const Rect& inner) {
    UIContext& ui = g_.ui;
    poll();
    if (generateSoon_ && !writing_.valid() && perf::monitor().frameCount() >= 240) {
        generateSoon_ = false;
        generate();
    }
    layout_ = {};
    clip_ = {};
    tip_ = {};
    liveKeys_ = false;  // set again by the live curve when it is drawn focused
    Rect area = inner;
    area_ = 0;
    drawToolbar(area);
    const float gap = ui.s(18);
    const float listW = std::clamp(area.w * 0.36f, std::min(ui.s(320), area.w * 0.5f), ui.s(560));
    const Rect list{area.x, area.y, listW, area.h};
    const Rect preview{list.right() + gap, area.y, area.right() - list.right() - gap, area.h};
    layout_.list = list;
    layout_.preview = preview;
    area_ = 1;
    drawList(list);
    area_ = 2;
    drawPreview(preview);
    area_ = 0;
    clip_ = {};
}

void AdminReports::drawToolbar(Rect& area) {
    UIContext& ui = g_.ui;
    const float bh = ui.s(42), fs = 18.0f, gapX = ui.s(10), gapY = ui.s(10);
    struct Item {
        std::string id, label;
        int action;  // 0..4 filter (-1..3), 10 generate, 11 folder, 12 refresh
        bool primary = false, selected = false, enabled = true;
    };
    int counts[reports::kKindCount] = {};
    for (const reports::Entry& e : entries_) ++counts[static_cast<int>(e.kind)];
    std::vector<Item> items;
    items.push_back({"gen", writing_.valid() ? "Écriture du rapport…" : "Générer un rapport de performance", 10, true, false, !writing_.valid()});
    items.push_back({"folder", "Ouvrir le dossier", 11, false, false, !folderOpener_.pending()});
    items.push_back({"refresh", "Actualiser", 12, false, false, !listing_.valid()});
    items.push_back({"fall", "Tous · " + std::to_string(entries_.size()), 0, false, filter_ < 0});
    for (int k = 0; k < reports::kKindCount; ++k)
        items.push_back({std::string("f") + reports::kindId(static_cast<reports::Kind>(k)),
                         std::string(reports::kindLabel(static_cast<reports::Kind>(k))) + " · " + std::to_string(counts[k]), k + 1, false, filter_ == k});
    // One after the other, measured; on the next line when the row is full (the filters start a line
    // of their own when the actions leave them too little room).
    float x = area.x, y = area.y;
    for (size_t i = 0; i < items.size(); ++i) {
        const Item& it = items[i];
        float w = ui.text().measure(it.label, FontFace::Bold, ui.s(fs)).x + ui.s(44);
        if (it.action == 10) {
            // As wide as its longer text (the label does not jump while it writes).
            w = std::max(ui.text().measure("Générer un rapport de performance", FontFace::Bold, ui.s(fs)).x,
                         ui.text().measure("Écriture du rapport…", FontFace::Bold, ui.s(fs)).x) + ui.s(44);
        }
        w = std::min(w, area.w);
        if (x > area.x && x + w > area.right()) {
            x = area.x;
            y += bh + gapY;
        }
        const Rect r{x, y, w, bh};
        UIContext::ButtonStyle st;
        st.primary = it.primary;
        st.selected = it.selected;
        st.enabled = it.enabled;
        st.fontSize = fs;
        if (cframe::button(ui, it.id, r, it.label, st)) {
            if (it.action == 10) generate();
            else if (it.action == 11) openFolder();
            else if (it.action == 12) startListing();
            else {
                filter_ = it.action - 1;
                scrollToSelected_ = true;
                const std::vector<int> list = shown();
                bool still = selected_ == kLive;
                for (int k : list) still = still || entries_[static_cast<size_t>(k)].file == selected_;
                if (!still && !list.empty()) select(entries_[static_cast<size_t>(list.front())].file);
            }
        }
        layout_.buttons.push_back(r);
        x += w + gapX;
        // The filters on their own line when the actions end the first one.
        if (i == 2) {
            float filtersW = 0.0f;
            for (size_t k = 3; k < items.size(); ++k) filtersW += ui.text().measure(items[k].label, FontFace::Bold, ui.s(fs)).x + ui.s(44) + gapX;
            if (x + filtersW - gapX > area.right()) {
                x = area.x;
                y += bh + gapY;
            } else {
                x += ui.s(14);
            }
        }
    }
    layout_.toolbar = {area.x, area.y, area.w, y + bh - area.y};
    const float used = y + bh + ui.s(16) - area.y;
    area.y += used;
    area.h -= used;
}

void AdminReports::drawList(const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    art.panel(r, ui.s(10), Color{8, 12, 28, 150});
    const float lane = ui.s(14);  // the scroll bar's lane
    const float rowH = ui.s(68), pitch = rowH + ui.s(6);
    // 2.132: the live curve, always at the top (not a file: never filtered, never scrolled away).
    drawLiveRow({r.x + ui.s(8), r.y + ui.s(8), r.w - ui.s(16) - lane, rowH});
    const Rect view{r.x + ui.s(8), r.y + ui.s(8) + pitch + ui.s(4), r.w - ui.s(16), r.h - ui.s(16) - pitch - ui.s(4)};
    art.flat({view.x, view.y - ui.s(6), view.w - lane, ui.s(1)}, 0.0f, ui.theme().accent.withAlpha(50));
    const std::vector<int> list = shown();
    layout_.listed = static_cast<int>(list.size());
    if (!loaded_) {
        text("Lecture des rapports…", {view.x, view.y, view.w, ui.s(30)}, fz(ui, 16), ui.theme().textDim);
        return;
    }
    if (list.empty()) {
        float y = view.y + ui.s(6);
        text(entries_.empty() ? "Aucun rapport pour l'instant." : "Aucun rapport de ce type.", {view.x + ui.s(6), y, view.w - ui.s(12), ui.s(30)}, 17,
             ui.theme().text, Align::Left, FontFace::Bold);
        y += ui.s(40);
        if (entries_.empty())
            wrapped("Les rapports apparaissent ici : à la demande (« Générer un rapport de performance »), après une session qui a eu des "
                    "saccades, quand le jeu ne répond plus pendant quelques secondes, ou après un plantage. Ils restent sur cet ordinateur : "
                    "rien n'est envoyé.",
                    {view.x + ui.s(6), y}, view.w - ui.s(12), fz(ui, 15), ui.theme().textDim);
        return;
    }
    const int n = static_cast<int>(list.size());
    if (scrollToSelected_) {
        for (int k = 0; k < n; ++k)
            if (entries_[static_cast<size_t>(list[static_cast<size_t>(k)])].file == selected_) {
                ui.setScroll("list", static_cast<float>(k) * pitch - view.h * 0.3f);
                ui.setFocus("row" + selected_);
            }
        scrollToSelected_ = false;
    }
    ui.beginScroll("list", view, static_cast<float>(n) * pitch);
    clip_ = view;
    const float off = ui.scrollOffset();
    // Only the rows in view (and one on each side, where the focus comes from) are drawn.
    const int first = std::max(0, static_cast<int>(off / pitch) - 1);
    const int last = std::min(n - 1, static_cast<int>((off + view.h) / pitch) + 1);
    const float fsTitle = 17.0f, fsSub = fz(ui, 14);
    for (int k = first; k <= last; ++k) {
        const reports::Entry& e = entries_[static_cast<size_t>(list[static_cast<size_t>(k)])];
        const Rect row{view.x, view.y - off + static_cast<float>(k) * pitch, view.w - lane, rowH};
        const std::string name = "row" + e.file;
        bool hovered = false;
        if (ui.hotspot(name, row, &hovered)) select(e.file);
        const bool focus = ui.focused(name);
        if (focus && !ui.usingPointer() && selected_ != e.file) select(e.file);
        if (row.bottom() < view.y || row.y > view.bottom()) continue;
        const bool sel = selected_ == e.file;
        const Color kc = kindColor(e.kind);
        art.panel(row, ui.s(8), sel ? Color{26, 50, 76, 245} : hovered || focus ? Color{24, 34, 62, 240} : Color{16, 24, 46, 225});
        art.panel({row.x, row.y, ui.s(4), row.h}, ui.s(2), kc);
        if (sel || focus) art.rim(row, ui.s(8), ui.theme().accent.withAlphaF(sel ? 0.9f : 0.6f), ui.s(focus ? 2.0f : 1.0f));
        const float is = ui.s(36);
        ui.icon(kIcons, static_cast<int>(e.kind), 32, {row.x + ui.s(14), row.center().y - is * 0.5f, is, is});
        if (row.y >= view.y - 0.5f && row.bottom() <= view.bottom() + 0.5f) layout_.rows.push_back(row);
        const float tx = row.x + ui.s(14) + is + ui.s(12);
        const float room = row.right() - ui.s(10) - tx;
        // Its kind (and a hang's outcome) at the left, its date at the right; its summary under them.
        const std::string date = localDate(e.created);
        const float dateW = std::min(room * 0.5f, ui.text().measure(date, FontFace::Body, ui.s(fsSub)).x);
        const float line1 = row.y + rowH * 0.3f;
        std::string kind = reports::kindLabel(e.kind);
        if (e.kind == reports::Kind::Hang) kind += e.resolved ? " · résolu" : " · non résolu";
        text(kind, {tx, line1 - ui.s(11), room - dateW - ui.s(12), ui.s(22)}, fsTitle, kc, Align::Left, FontFace::Bold);
        text(date, {row.right() - ui.s(10) - dateW, line1 - ui.s(10), dateW, ui.s(20)}, fsSub, ui.theme().textDim, Align::Right, FontFace::Body, true);
        text(shownSummary(e.summary), {tx, row.y + rowH * 0.7f - ui.s(10), room, ui.s(20)}, fsSub, ui.theme().textDim);
    }
    ui.endScroll();
    clip_ = {};
}

void AdminReports::drawPreview(const Rect& r) {
    if (selected_ == kLive) {
        drawLive(r);
        return;
    }
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    art.panel(r, ui.s(10), Color{8, 12, 28, 150});
    const Rect in{r.x + ui.s(18), r.y + ui.s(14), r.w - ui.s(36), r.h - ui.s(28)};
    if (selected_.empty()) {
        if (loaded_ && !shown().empty()) text("Choisissez un rapport dans la liste.", {in.x, in.y, in.w, ui.s(30)}, fz(ui, 16), ui.theme().textDim);
        return;
    }
    if (preview_ && preview_->lang != i18n::language()) {
        // 2.132: another language chosen meanwhile: read again (its titles of threads and tasks are put together then).
        const std::string file = preview_->file;
        preview_.reset();
        select(file);
    }
    if (!preview_) {
        text(detailFailed_ ? "Ce rapport ne se lit plus (fichier abîmé ou d'une autre version du jeu)." : "Lecture du rapport…", {in.x, in.y, in.w, ui.s(30)},
             fz(ui, 16), detailFailed_ ? ui.theme().danger : ui.theme().textDim);
        return;
    }
    const Preview& p = *preview_;
    layout_.previewShown = true;
    // The head (fixed): its icon, its title, when and by which version; « Supprimer » at the right.
    const float is = ui.s(44);
    ui.icon(kIcons, static_cast<int>(p.kind), 32, {in.x, in.y, is, is});
    const float delW = std::min(in.w * 0.3f, ui.text().measure("Supprimer", FontFace::Bold, ui.s(18)).x + ui.s(44));
    const Rect delR{in.right() - delW, in.y + ui.s(2), delW, ui.s(40)};
    UIContext::ButtonStyle del;
    del.danger = true;
    del.fontSize = 18.0f;
    if (cframe::button(ui, "delete", delR, "Supprimer", del)) confirmDelete_ = p.file;
    layout_.buttons.push_back(delR);
    const float tx = in.x + is + ui.s(14), troom = delR.x - ui.s(14) - tx;
    text(kindTitle(p.kind), {tx, in.y, troom, ui.s(26)}, 22, kindColor(p.kind), Align::Left, FontFace::Bold);
    std::string sub = localDate(p.created);
    if (!p.version.empty()) sub += " · v" + p.version;
    text(sub, {tx, in.y + ui.s(26), troom * 0.45f, ui.s(20)}, fz(ui, 14), ui.theme().textDim, Align::Left, FontFace::Body, true);
    if (const std::string t = triggerText(p.trigger); !t.empty())
        text(t, {tx + troom * 0.45f + ui.s(8), in.y + ui.s(26), troom * 0.55f - ui.s(8), ui.s(20)}, fz(ui, 14), ui.theme().textDim);
    float headH = std::max(is, ui.s(48)) + ui.s(12);
    {
        // 2.132: « Copier le rapport », « Exporter », measured, one after the other under the title.
        const float bh = ui.s(38), gap = ui.s(10), bfs = 16.0f;
        const std::string exportLabel = exporting_.valid() ? "Exportation…" : "Exporter";
        const float copyW = std::min((in.w - gap) * 0.5f, ui.text().measure("Copier le rapport", FontFace::Bold, ui.s(bfs)).x + ui.s(40));
        const float exportW = std::min((in.w - gap) * 0.5f, std::max(ui.text().measure("Exporter", FontFace::Bold, ui.s(bfs)).x,
                                                                      ui.text().measure("Exportation…", FontFace::Bold, ui.s(bfs)).x) +
                                                                 ui.s(40));
        const Rect copyR{in.x, in.y + headH - ui.s(4), copyW, bh};
        const Rect exportR{copyR.right() + gap, copyR.y, exportW, bh};
        UIContext::ButtonStyle st;
        st.fontSize = bfs;
        if (cframe::button(ui, "copy", copyR, "Copier le rapport", st)) copyReport();
        UIContext::ButtonStyle ex = st;
        ex.enabled = !exporting_.valid();
        if (cframe::button(ui, "export", exportR, exportLabel, ex)) exportReport();
        layout_.buttons.push_back(copyR);
        layout_.buttons.push_back(exportR);
        headH += bh + ui.s(8);
    }
    art.flat({in.x, in.y + headH - ui.s(6), in.w, ui.s(1)}, 0.0f, ui.theme().accent.withAlpha(60));
    // The body, scrolled.
    const Rect view{in.x, in.y + headH, in.w, in.bottom() - in.y - headH};
    layout_.body = view;
    const float lane = ui.s(14);
    if (pendingScroll_ >= 0.0f) {
        ui.setScroll("preview" + p.file, pendingScroll_);
        pendingScroll_ = -1.0f;
    }
    ui.beginScroll("preview" + p.file, view, contentH_);
    clip_ = view;
    const float off = ui.scrollOffset();
    const float x = view.x, w = view.w - lane;
    float y = view.y - off + ui.s(4);
    const float y0 = y;
    y += wrapped(shownSummary(p.summary), {x, y}, w, 17, ui.theme().text) + ui.s(14);
    if (p.kind == reports::Kind::Performance || p.kind == reports::Kind::Slow) drawPerformance(p, x, y, w);
    else if (p.kind == reports::Kind::Hang) drawHang(p, x, y, w);
    else drawCrash(p, x, y, w);
    drawSections(p, x, y, w);  // 2.132
    if (!p.system.empty()) {
        y = heading("Ordinateur", x, y, w);
        drawPairs(p.system, x, y, w, false);
    }
    y = heading("Fichier", x, y, w);
    {
        std::vector<std::pair<std::string, std::string>> file = {{"Nom", p.file}};
        for (const reports::Entry& e : entries_)
            if (e.file == p.file) file.push_back({"Taille", bytesText(e.bytes)});
        drawPairs(file, x, y, w, false);
    }
    contentH_ = y - y0 + ui.s(8);
    layout_.previewContent = contentH_;
    ui.endScroll();
    clip_ = {};
}

void AdminReports::drawPerformance(const Preview& p, float x, float& y, float w) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    // The figures: cards in a grid, as many a row as fit (never narrower than their room needs).
    {
        const float minW = ui.s(170), gap = ui.s(10), cardH = ui.s(70);
        const int cols = std::clamp(static_cast<int>((w + gap) / (minW + gap)), 1, 6);
        const float cw = (w - gap * static_cast<float>(cols - 1)) / static_cast<float>(cols);
        for (size_t i = 0; i < p.stats.size(); ++i) {
            const int c = static_cast<int>(i) % cols, row = static_cast<int>(i) / cols;
            const Rect card{x + static_cast<float>(c) * (cw + gap), y + static_cast<float>(row) * (cardH + gap), cw, cardH};
            art.panel(card, ui.s(8), Color{18, 28, 54, 230});
            text(p.stats[i].label, {card.x + ui.s(12), card.y + ui.s(8), card.w - ui.s(24), ui.s(20)}, fz(ui, 13), ui.theme().textDim);
            text(p.stats[i].value, {card.x + ui.s(12), card.y + ui.s(32), card.w - ui.s(24), ui.s(30)}, 24, p.stats[i].color, Align::Left, FontFace::Bold);
        }
        const int rows = (static_cast<int>(p.stats.size()) + cols - 1) / cols;
        y += static_cast<float>(rows) * (cardH + gap) + ui.s(10);
    }
    // The frame times over the session.
    if (!p.avg.empty()) {
        y = heading(p.perSecond ? "Temps d'image au fil de la session" : "Temps des dernières images", x, y, w);
        charts::LineSpec spec;
        float yMax = 0.0f;
        for (const Vec2& v : p.avg) yMax = std::max(yMax, v.y);
        for (const Vec2& v : p.worst) yMax = std::max(yMax, v.y);
        spec.yMin = 0.0f;
        spec.yMax = std::max(1.0f, yMax * 1.1f);
        charts::Series avg{p.perSecond ? "moyenne" : "image", kindColor(reports::Kind::Performance), charts::Series::Kind::Line, true, p.avg};
        spec.series.push_back(avg);
        if (!p.worst.empty()) spec.series.push_back({"pire", Color{255, 180, 80, 255}, charts::Series::Kind::Line, false, p.worst});
        spec.endLabels = !p.worst.empty();
        spec.integerX = true;
        spec.yLabel = [](float v) { return num(v, v < 10.0f && v != std::floor(v) ? 1 : 0) + " ms"; };
        const bool perSecond = p.perSecond;
        spec.xLabel = [perSecond](float v) { return perSecond ? durationText(v) : "n° " + std::to_string(static_cast<int>(std::lround(v)) + 1); };
        const std::vector<Vec2> avgPts = p.avg, worstPts = p.worst;
        spec.tip = [perSecond, avgPts, worstPts](float xv, charts::Tip& t) {
            const int i = static_cast<int>(std::lround(xv));
            t.title = perSecond ? "À " + durationText(xv) : "Image n° " + std::to_string(i + 1);
            for (const Vec2& v : avgPts)
                if (std::lround(v.x) == i) t.rows.push_back({Color{90, 220, 255, 255}, perSecond ? "moyenne" : "durée", msText(v.y)});
            for (const Vec2& v : worstPts)
                if (std::lround(v.x) == i) t.rows.push_back({Color{255, 180, 80, 255}, "pire image", msText(v.y)});
        };
        const Rect cr{x, y, w, ui.s(230)};
        charts::lineChart(ui, "frames", cr, spec, chartCursor_, tip_);
        block(cr);
        y += cr.h + ui.s(16);
    }
    // The phases of the loop: where a frame's time goes, on average.
    if (!p.phases.empty()) {
        y = heading("Phases de la boucle (moyenne par image)", x, y, w);
        std::vector<charts::Bar> bars;
        float maxV = 0.0f;
        for (const Preview::Phase& ph : p.phases) {
            charts::Bar b;
            b.label = ph.name;
            b.value = static_cast<float>(ph.avgMs);
            b.valueText = msText(ph.avgMs);
            b.color = kindColor(reports::Kind::Performance);
            b.tipTitle = ph.name;
            b.tipRows = {{charts::kNoSwatch, "moyenne par image", msText(ph.avgMs)}, {charts::kNoSwatch, "pire image", msText(ph.worstMs)}};
            maxV = std::max(maxV, b.value);
            bars.push_back(std::move(b));
        }
        const Rect br{x, y, w, charts::hBarsHeight(ui, bars.size())};
        charts::hBars(ui, "phases", br, bars, std::max(maxV, 0.01f), actionCursor_, tip_);
        block(br);
        y += br.h + ui.s(16);
    }
    // The slowest actions: what blocked the main thread, how often, how long.
    if (!p.actions.empty()) {
        y = heading("Actions les plus lentes", x, y, w);
        const float fs = fz(ui, 14), rowH = ui.s(28);
        const size_t n = std::min<size_t>(p.actions.size(), 14);
        auto colW = [&](const std::string& head, auto value) {
            float cw = ui.text().measure(head, FontFace::Bold, ui.s(fs)).x;
            for (size_t i = 0; i < n; ++i) cw = std::max(cw, ui.text().measure(value(p.actions[i]), FontFace::Body, ui.s(fs)).x);
            return cw + ui.s(18);
        };
        const float cCount = colW("Nombre", [](const Preview::Action& a) { return num(a.count); });
        const float cTotal = colW("Total", [](const Preview::Action& a) { return msText(a.totalMs); });
        const float cWorst = colW("Pire", [](const Preview::Action& a) { return msText(a.worstMs); });
        const float nameW = std::max(ui.s(80), w - cCount - cTotal - cWorst);
        float cx = x + nameW;
        text("Action", {x + ui.s(8), y, nameW - ui.s(16), rowH}, fs, ui.theme().textDim, Align::Left, FontFace::Bold);
        text("Nombre", {cx, y, cCount - ui.s(10), rowH}, fs, ui.theme().textDim, Align::Right, FontFace::Bold);
        text("Total", {cx + cCount, y, cTotal - ui.s(10), rowH}, fs, ui.theme().textDim, Align::Right, FontFace::Bold);
        text("Pire", {cx + cCount + cTotal, y, cWorst - ui.s(10), rowH}, fs, ui.theme().textDim, Align::Right, FontFace::Bold);
        y += rowH;
        for (size_t i = 0; i < n; ++i) {
            const Preview::Action& a = p.actions[i];
            const Rect row{x, y, w, rowH};
            const std::string id = "act" + std::to_string(i);
            // A stop of the keyboard and the gamepad (its tooltip: where its worst time was).
            const charts::Pointing pt = charts::pointing(ui, id, row);
            if (pt.any()) art.panel(row, ui.s(5), ui.theme().accent.withAlpha(pt.keys ? 46 : 26));
            else if (i % 2 == 1) art.flat(row, 0.0f, Color{255, 255, 255, 8});
            const Color wc = a.blocking > 0 ? Color{255, 96, 110, 255} : a.slow > 0 ? Color{255, 180, 80, 255} : ui.theme().text;
            text(a.name, {x + ui.s(8), y, nameW - ui.s(16), rowH}, fs, ui.theme().text);
            text(num(a.count), {cx, y, cCount - ui.s(10), rowH}, fs, ui.theme().textDim, Align::Right);
            text(msText(a.totalMs), {cx + cCount, y, cTotal - ui.s(10), rowH}, fs, ui.theme().textDim, Align::Right);
            text(msText(a.worstMs), {cx + cCount + cTotal, y, cWorst - ui.s(10), rowH}, fs, wc, Align::Right, FontFace::Bold);
            if (pt.any()) {
                charts::Tip t;
                t.title = a.name;
                t.rows.push_back({charts::kNoSwatch, "moyenne", msText(a.avgMs)});
                t.rows.push_back({charts::kNoSwatch, "lentes (≥ 8 ms)", num(a.slow)});
                t.rows.push_back({charts::kNoSwatch, "bloquantes (≥ 50 ms)", num(a.blocking)});
                t.rows.push_back({charts::kNoSwatch, "pire à", durationText(a.worstAtS)});
                if (!a.scene.empty()) t.rows.push_back({charts::kNoSwatch, "écran", i18n::keep(a.scene)});
                if (!a.level.empty()) t.rows.push_back({charts::kNoSwatch, "niveau", i18n::keep(a.level)});
                if (charts::showTip(ui, t, {row.center().x, row.y}, row)) tip_ = std::move(t);
            }
            y += rowH;
        }
        y += ui.s(14);
    }
    // The hitches, the last first.
    if (!p.hitches.empty()) {
        y = heading("Dernières saccades", x, y, w);
        const float fs = fz(ui, 14), rowH = ui.s(26);
        const float tw = ui.text().measure("9 999,9 s", FontFace::Body, ui.s(fs)).x + ui.s(14);
        const float mw = ui.text().measure("9 999 ms", FontFace::Bold, ui.s(fs)).x + ui.s(14);
        const size_t n = std::min<size_t>(p.hitches.size(), 12);
        for (size_t i = 0; i < n; ++i) {
            const Preview::Hitch& h = p.hitches[i];
            text(num(h.atS, 1) + " s", {x, y, tw - ui.s(10), rowH}, fs, ui.theme().textDim, Align::Right);
            text(msText(h.ms), {x + tw, y, mw - ui.s(10), rowH}, fs, h.ms >= perf::kStallMs ? Color{255, 96, 110, 255} : Color{255, 180, 80, 255}, Align::Right,
                 FontFace::Bold);
            const float ax = x + tw + mw, aw = x + w - ax;
            std::string where = h.scene;
            if (!h.level.empty()) where += (where.empty() ? "" : " · ") + h.level;
            float ww = 0.0f;
            if (!where.empty()) {
                i18n::Verbatim raw;  // identifiers (a screen's class, a level's id), drawn as they are
                ww = std::min(aw * 0.4f, ui.text().measure(where, FontFace::Body, ui.s(fs)).x);
            }
            std::string what = h.action.empty() ? std::string("aucune action mesurée") : h.action + " : " + msText(h.actionMs);
            // 2.145: the memory paged back in meanwhile (thousands: the system, not the game's own work).
            if (h.pageFaults >= 2.0) what += " · " + std::format("{} défauts de page", num(h.pageFaults));
            else if (h.pageFaults >= 1.0) what += " · " + std::format("{} défaut de page", num(h.pageFaults));
            text(what, {ax, y, aw - ww - (ww > 0.0f ? ui.s(12) : 0.0f), rowH}, fs, h.action.empty() ? ui.theme().textDim : ui.theme().text);
            if (ww > 0.0f) text(where, {x + w - ww, y, ww, rowH}, fs, ui.theme().textDim, Align::Right, FontFace::Body, true);
            y += rowH;
        }
        y += ui.s(12);
    }
    if (!p.context.empty()) {
        y = heading("Au moment du rapport", x, y, w);
        drawPairs(p.context, x, y, w, false);
    }
    drawCrumbs(p, x, y, w);
}

void AdminReports::drawHang(const Preview& p, float x, float& y, float w) {
    UIContext& ui = g_.ui;
    y = heading("Le blocage", x, y, w);
    drawPairs(p.context, x, y, w, false);
    if (!p.stack.empty()) {
        // Where the main thread was: the innermost action first.
        y = heading("Où en était le jeu", x, y, w);
        const float fs = fz(ui, 15), rowH = ui.s(26);
        const float sw = ui.text().measure("depuis 99 999 ms", FontFace::Body, ui.s(fz(ui, 14))).x + ui.s(10);
        for (auto it = p.stack.rbegin(); it != p.stack.rend(); ++it) {
            const bool top = it == p.stack.rbegin();
            text(it->first, {x + ui.s(8), y, w - sw - ui.s(16), rowH}, fs, top ? Color{190, 130, 255, 255} : ui.theme().text, Align::Left,
                 top ? FontFace::Bold : FontFace::Body);
            text("depuis " + msText(it->second), {x + w - sw, y, sw, rowH}, fz(ui, 14), ui.theme().textDim, Align::Right);
            y += rowH;
        }
        y += ui.s(12);
    }
    if (!p.avg.empty()) {
        y = heading("Les dernières images avant le blocage", x, y, w);
        charts::LineSpec spec;
        float yMax = 0.0f;
        for (const Vec2& v : p.avg) yMax = std::max(yMax, v.y);
        spec.yMin = 0.0f;
        spec.yMax = std::max(1.0f, yMax * 1.1f);
        spec.series.push_back({"image", Color{190, 130, 255, 255}, charts::Series::Kind::Line, true, p.avg});
        spec.integerX = true;
        spec.yLabel = [](float v) { return num(v, v < 10.0f && v != std::floor(v) ? 1 : 0) + " ms"; };
        spec.xLabel = [](float v) { return "n° " + std::to_string(static_cast<int>(std::lround(v)) + 1); };
        const std::vector<Vec2> pts = p.avg;
        spec.tip = [pts](float xv, charts::Tip& t) {
            const int i = static_cast<int>(std::lround(xv));
            t.title = "Image n° " + std::to_string(i + 1);
            for (const Vec2& v : pts)
                if (std::lround(v.x) == i) t.rows.push_back({Color{190, 130, 255, 255}, "durée", msText(v.y)});
        };
        const Rect cr{x, y, w, ui.s(200)};
        charts::lineChart(ui, "hangframes", cr, spec, chartCursor_, tip_);
        block(cr);
        y += cr.h + ui.s(16);
    }
    drawCrumbs(p, x, y, w);
}

void AdminReports::drawCrash(const Preview& p, float x, float& y, float w) {
    UIContext& ui = g_.ui;
    y = heading("Le plantage", x, y, w);
    drawPairs(p.crash, x, y, w, false);
    if (!p.context.empty()) drawPairs(p.context, x, y, w, false);
    if (!p.scopes.empty()) {
        y = heading("Actions en cours", x, y, w);
        const float fs = fz(ui, 15), rowH = ui.s(26);
        for (size_t i = 0; i < p.scopes.size(); ++i) {
            text(p.scopes[i], {x + ui.s(8), y, w - ui.s(16), rowH}, fs, i == 0 ? Color{255, 96, 110, 255} : ui.theme().text, Align::Left,
                 i == 0 ? FontFace::Bold : FontFace::Body);
            y += rowH;
        }
        y += ui.s(12);
    }
    y = heading("Pile d'appels", x, y, w);
    if (p.frames.empty()) {
        y += wrapped(p.trigger == "unexpected_exit" || p.trigger == "closed_while_hung"
                         ? "Aucune pile : le jeu a été arrêté sans pouvoir écrire ce qui se passait (fermé de force, coupure de courant, blocage)."
                         : "Aucune pile n'a pu être lue.",
                     {x, y}, w, fz(ui, 15), ui.theme().textDim) +
             ui.s(14);
    } else {
        const float fs = fz(ui, 13), rowH = ui.s(22);
        for (size_t i = 0; i < p.frames.size(); ++i) {
            text(std::to_string(i), {x, y, ui.s(28), rowH}, fs, ui.theme().textDim, Align::Right);
            text(p.frames[i], {x + ui.s(36), y, w - ui.s(36), rowH}, fs, ui.theme().text, Align::Left, FontFace::Body, true);
            y += rowH;
        }
        y += ui.s(12);
    }
}

// ------------------------------------------------------------------ 2.132: what a developer needs

void AdminReports::readDebug(Preview& p, const Json& j) {
    p.lang = i18n::language();
    // The crash's details: the exception's type, the memory access, the task it came from, the minidump's error.
    const Json& c = field(j, "crash");
    if (!jtext(c, "cpp_type").empty()) p.crash.push_back({"Type de l'exception", jtext(c, "cpp_type")});
    if (!jtext(c, "access").empty()) p.crash.push_back({"Accès", jtext(c, "access")});
    if (!jtext(c, "fault_address").empty()) p.crash.push_back({"Adresse visée", jtext(c, "fault_address")});
    if (field(c, "null_pointer").is_boolean() && field(c, "null_pointer").get<bool>()) p.crash.push_back({"Pointeur nul", "oui"});
    if (!jtext(c, "task").empty()) p.crash.push_back({"Tâche", jtext(c, "task")});
    if (!jtext(c, "thread").empty()) p.crash.push_back({"Fil", jtext(c, "thread")});
    if (!jtext(c, "without").empty()) p.crash.push_back({"Le jeu a continué sans", jtext(c, "without")});
    if (!jtext(j, "dump_error").empty()) p.crash.push_back({"Erreur du minidump", jtext(j, "dump_error")});
    const Json& sys = field(j, "system");
    if (!jtext(sys, "cpu").empty()) p.system.push_back({"Processeur", jtext(sys, "cpu")});
    if (!jtext(sys, "gpu").empty()) p.system.push_back({"Carte graphique", jtext(sys, "gpu")});
    if (!jtext(sys, "gpu_driver").empty()) p.system.push_back({"Pilote graphique", jtext(sys, "gpu_driver")});

    using Section = Preview::Section;
    auto add = [&p](Section s) {
        if (!s.pairs.empty() || !s.lines.empty() || s.history) p.sections.push_back(std::move(s));
    };
    auto line = [](Section& s, std::string t, bool strong = false) {
        s.lines.push_back(std::move(t));
        s.strong.push_back(strong ? 1 : 0);
    };
    auto stackLines = [&line](Section& s, const Json& st) {
        if (!st.is_array()) return;
        for (size_t i = 0; i < st.size(); ++i) line(s, frameLine(i, st[i]));
    };
    auto registers = [&](const Json& regs) {
        if (!regs.is_object() || regs.empty()) return;
        Section s;
        s.title = "Registres";
        for (auto it = regs.begin(); it != regs.end(); ++it) line(s, it.key() + "  " + valueText(it.value()));
        s.count = std::to_string(s.lines.size());
        add(std::move(s));
    };
    // The main thread at a hang (its stack read by the watchdog while it was stuck).
    if (const Json& mt = field(j, "main_thread"); mt.is_object()) {
        Section s;
        s.title = "Pile du fil principal";
        s.unfolded = true;
        if (!jtext(mt, "error").empty()) s.pairs.push_back({"Non lue", jtext(mt, "error")});
        stackLines(s, field(mt, "stack"));
        s.count = std::to_string(s.lines.size());
        add(std::move(s));
        registers(field(mt, "registers"));
    }
    // The tasks that failed (Tasks.h): where each exception was thrown.
    if (const Json& ws = field(j, "worker_exceptions"); ws.is_array() && !ws.empty()) {
        Section s;
        s.title = "Erreurs dans des tâches de fond";
        s.unfolded = true;
        s.count = std::to_string(ws.size());
        for (const Json& w : ws) {
            std::string head = jtext(w, "task") + " · " + jtext(w, "type");
            if (!jtext(w, "what").empty()) head += " : " + jtext(w, "what");
            if (!jtext(w, "thread").empty()) head += " · " + i18n::tr("fil") + " " + jtext(w, "thread");
            line(s, head, true);
            stackLines(s, field(w, "stack"));
        }
        add(std::move(s));
    }
    registers(field(j, "registers"));
    // Every other thread at the crash (Windows).
    if (const Json& ts = field(j, "threads"); ts.is_array() && !ts.empty()) {
        Section s;
        s.title = "Autres fils";
        s.count = std::to_string(ts.size());
        for (const Json& t : ts) {
            const std::string role = jtext(t, "role");
            const size_t sp = role.find(' ');
            std::string kind = role.substr(0, sp);
            const std::string name = sp == std::string::npos ? std::string() : role.substr(sp + 1);
            if (kind == "principal" || kind == "autre") kind = i18n::tr(kind);
            line(s, i18n::tr("Fil") + " " + jtext(t, "id") + (kind.empty() ? "" : " · " + kind) + (name.empty() ? "" : " · " + name), true);
            stackLines(s, field(t, "stack"));
        }
        add(std::move(s));
    }
    // The memory when the report was written: the process's, the computer's.
    if (const Json& m = field(j, "memory"); m.is_object() && !m.empty()) {
        Section s;
        s.title = "Mémoire";
        s.verbatimValues = false;
        static const char* kOrder[] = {"working_set_mb", "peak_working_set_mb", "private_mb",        "commit_mb",           "peak_commit_mb",
                                       "virtual_mb",     "total_mb",            "available_mb",      "commit_limit_mb",     "page_total_mb",
                                       "commit_available_mb", "page_available_mb", "swap_total_mb", "swap_free_mb"};
        for (const char* k : kOrder)
            for (const char* part : {"process", "system"})
                if (const Json& v = field(field(m, part), k); v.is_number() && v.get<double>() > 0) s.pairs.push_back({memoryLabel(k), mbText(v.get<double>())});
        if (const Json& load = field(field(m, "system"), "load_percent"); load.is_number() && load.get<double>() >= 0)
            s.pairs.push_back({"Mémoire de l'ordinateur utilisée", num(load.get<double>()) + " %"});
        add(std::move(s));
    }
    if (const Json& h = field(j, "memory_history"); h.is_array() && !h.empty()) {
        Section s;
        s.title = "Historique de la mémoire";
        s.history = true;
        s.count = std::to_string(h.size());
        for (const Json& e : h) {
            Preview::MemRow r;
            r.at = localDate(jtext(e, "at"));
            r.when = jtext(e, "when");
            r.working = jnum(field(e, "process"), "working_set_mb", -1.0);
            r.commit = jnum(field(e, "process"), "commit_mb", -1.0);
            r.available = jnum(field(e, "system"), "available_mb", -1.0);
            p.history.push_back(std::move(r));
        }
        add(std::move(s));
    }
    // The game's context (DiagState.h): its mode, its step, its resources… (the screen and the level are above,
    // except for a performance report).
    if (const Json& ctx = field(j, "context"); ctx.is_object()) {
        Section s;
        s.title = "Contexte du jeu";
        const bool perfKind = p.kind == reports::Kind::Performance || p.kind == reports::Kind::Slow;
        for (auto it = ctx.begin(); it != ctx.end(); ++it) {
            if (!perfKind && (it.key() == "scene" || it.key() == "level")) continue;
            const std::string v = valueText(it.value());
            if (v.empty()) continue;
            const char* label = it.key() == "scene" ? "Écran" : it.key() == "level" ? "Niveau" : contextLabel(it.key());
            s.pairs.push_back({label ? std::string(label) : i18n::keep(it.key()), v});
        }
        add(std::move(s));
    }
    if (const Json& lg = field(j, "log"); lg.is_array() && !lg.empty()) {
        Section s;
        s.title = "Dernières lignes du journal";
        s.count = std::to_string(lg.size());
        for (const Json& l : lg) line(s, l.is_string() ? l.get<std::string>() : jtext(l, "text"), jtext(l, "level") == "error");
        add(std::move(s));
    }
    if (const Json& in = field(j, "inputs"); in.is_array() && !in.empty()) {
        Section s;
        s.title = "Dernières entrées (pas · joueur · octets)";
        s.count = std::to_string(in.size());
        for (const Json& e : in) {
            if (e.is_string()) line(s, e.get<std::string>());
            else line(s, valueText(field(e, "frame")) + " · " + valueText(field(e, "player")) + " · " + jtext(e, "bytes"));
        }
        add(std::move(s));
    }
    if (const Json& mods = field(j, "modules"); mods.is_array() && !mods.empty()) {
        Section s;
        s.title = "Modules chargés";
        s.count = std::to_string(mods.size());
        for (const Json& m : mods) {
            std::string t = jtext(m, "name") + " @ " + jtext(m, "base") + " · " + valueText(field(m, "size"));
            if (!jtext(m, "version").empty()) t += " · v" + jtext(m, "version");
            if (!jtext(m, "timestamp").empty()) t += " · " + jtext(m, "timestamp");
            if (!jtext(m, "pdb_guid").empty()) t += " · " + jtext(m, "pdb") + " " + jtext(m, "pdb_guid") + "/" + valueText(field(m, "pdb_age"));
            if (!jtext(m, "build_id").empty()) t += " · build-id " + jtext(m, "build_id");
            line(s, t);
        }
        add(std::move(s));
    }
    if (const Json& b = field(j, "build"); b.is_object() && !b.empty()) {
        Section s;
        s.title = "Compilation";
        if (!jtext(b, "version").empty()) s.pairs.push_back({"Version", jtext(b, "version")});
        if (!jtext(b, "commit").empty()) s.pairs.push_back({"Commit", jtext(b, "commit")});
        if (!jtext(b, "compiler").empty()) s.pairs.push_back({"Compilateur", jtext(b, "compiler")});
        if (!jtext(b, "config").empty()) s.pairs.push_back({"Configuration", jtext(b, "config")});
        if (!jtext(b, "executable").empty()) s.pairs.push_back({"Exécutable", jtext(b, "executable")});
        if (const Json& pdb = field(b, "pdb"); pdb.is_object())
            s.pairs.push_back({"PDB", jtext(pdb, "name") + " " + jtext(pdb, "guid") + "/" + valueText(field(pdb, "age"))});
        if (!jtext(b, "timestamp").empty()) s.pairs.push_back({"Horodatage", jtext(b, "timestamp")});
        if (!jtext(b, "build_id").empty()) s.pairs.push_back({"Build-id", jtext(b, "build_id")});
        if (field(b, "symbols").is_boolean()) s.pairs.push_back({"Symboles", i18n::tr(field(b, "symbols").get<bool>() ? "chargés" : "non chargés")});
        add(std::move(s));
    }
}

void AdminReports::drawSections(const Preview& p, float x, float& y, float w) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    const float headH = ui.s(34), fs = fz(ui, 13), rowH = ui.s(22);
    for (const Preview::Section& s : p.sections) {
        bool open = s.unfolded;
        if (auto it = unfolded_.find(s.title); it != unfolded_.end()) open = it->second;
        if (unfoldAll_) open = *unfoldAll_;
        layout_.sections.push_back(s.title);
        layout_.sectionsOpen += open ? 1 : 0;
        // Its head: a stop of the keyboard and the gamepad; a click, Entrée or A folds or unfolds it.
        const Rect r{x, y, w, headH};
        const std::string id = "fold" + s.title;
        bool hovered = false;
        if (ui.hotspot(id, r, &hovered)) unfolded_[s.title] = !open;
        const bool focus = ui.focused(id) && !ui.usingPointer();
        if (focus || hovered) art.panel(r, ui.s(6), ui.theme().accent.withAlpha(focus ? 40 : 22));
        const float t = ui.s(6), cx = x + ui.s(12), cy = y + headH * 0.5f;
        if (open) art.spike({cx, cy - t * 0.5f}, {cx, cy + t * 0.8f}, 2.0f * t, ui.theme().accent);  // ▼
        else art.spike({cx - t * 0.5f, cy}, {cx + t * 0.8f, cy}, 2.0f * t, ui.theme().accent);       // ▶
        const float cfs = fz(ui, 14);
        const float cw = s.count.empty() ? 0.0f : std::min(w * 0.2f, ui.text().measure(s.count, FontFace::Body, ui.s(cfs)).x + ui.s(10));
        text(s.title, {x + ui.s(28), y, w - ui.s(32) - cw, headH}, 18, ui.theme().accent, Align::Left, FontFace::Bold);
        if (!s.count.empty()) text(s.count, {x + w - cw, y, cw - ui.s(4), headH}, cfs, ui.theme().textDim, Align::Right, FontFace::Body, true);
        art.flat({x, y + headH - ui.s(2), w, ui.s(1)}, 0.0f, ui.theme().accent.withAlpha(70));
        y += headH + ui.s(8);
        if (!open) continue;
        const float ix = x + ui.s(8), iw = w - ui.s(8);
        if (!s.pairs.empty()) drawPairs(s.pairs, ix, y, iw, s.verbatimValues);
        if (s.history && !p.history.empty()) {
            // The memory's history: when, why, and the three measures that tell a leak or a lack of memory.
            static constexpr float kCols[5] = {0.28f, 0.18f, 0.18f, 0.18f, 0.18f};
            static constexpr const char* kHeads[5] = {"Moment", "Occasion", "De travail", "Engagée", "Libre"};
            auto row = [&](const std::string* cells, bool head) {
                float cx2 = ix;
                for (int k = 0; k < 5; ++k) {
                    const float cwk = iw * kCols[k];
                    text(cells[k], {cx2, y, cwk - ui.s(10), rowH}, fs, head ? ui.theme().textDim : ui.theme().text, k < 2 ? Align::Left : Align::Right,
                         head ? FontFace::Bold : FontFace::Body, !head && k == 0);
                    cx2 += cwk;
                }
                y += rowH;
            };
            const std::string heads[5] = {kHeads[0], kHeads[1], kHeads[2], kHeads[3], kHeads[4]};
            row(heads, true);
            auto mb = [](double v) { return v >= 0.0 ? mbText(v) : std::string("—"); };
            for (const Preview::MemRow& m : p.history) {
                const std::string cells[5] = {m.at, m.when, mb(m.working), mb(m.commit), mb(m.available)};
                row(cells, false);
            }
            y += ui.s(10);
        }
        for (size_t i = 0; i < s.lines.size(); ++i) {
            const bool strong = i < s.strong.size() && s.strong[i];
            if (strong && i > 0) y += ui.s(6);
            const Rect lr{strong ? ix : ix + ui.s(12), y, strong ? iw : iw - ui.s(12), rowH};
            // Only the lines in view are drawn (a long log, many modules); the others count in the height.
            if (clip_.w <= 0.0f || (lr.bottom() >= clip_.y && lr.y <= clip_.bottom())) {
                text(s.lines[i], lr, fs, strong ? ui.theme().text : Color{200, 212, 228, 255}, Align::Left, strong ? FontFace::Bold : FontFace::Body, true);
                ++layout_.sectionLines;
            }
            y += rowH;
        }
        y += ui.s(12);
    }
}

void AdminReports::copyReport() {
    if (!preview_ || !preview_->raw) return;
    const std::string t = reports::clipboardText(*preview_->raw);
    if (SDL_SetClipboardText(t.c_str())) say_("Rapport copié dans le presse-papiers : à coller dans un message ou un fichier.", false);
    else say_("Le presse-papiers n'a pas pris le rapport.", true);
}

void AdminReports::exportReport() {
    if (exporting_.valid() || !preview_) return;
    fs::path path;
    for (const reports::Entry& e : entries_)
        if (e.file == preview_->file) path = e.path;
    if (path.empty()) return;
    exporting_ = COSMIC_ASYNC([path] { return reports::exportZip(path); });
}

void AdminReports::drawModal() {
    if (confirmDelete_.empty()) return;
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    ui.dim(Color{2, 4, 12, 185});
    const float w = std::min(ui.s(640), ui.screenW() - ui.s(40));
    float h = ui.s(250);
    Rect box{ui.screenW() * 0.5f - w * 0.5f, ui.screenH() * 0.5f - h * 0.5f, w, h};
    cframe::panel(ui, box, true, 18);
    art.rim(box, ui.s(18), ui.theme().danger.withAlphaF(0.8f), ui.s(1.5f));
    ui.pushId("confirmreport");
    const float x = box.x + ui.s(32), tw = box.w - ui.s(64);
    float y = box.y + ui.s(28);
    const std::string title = "Supprimer ce rapport ?";
    const float ts = ui.fitFont(title, FontFace::Title, 26, tw);
    ui.label(title, {x, y + ui.s(14)}, ts, ui.theme().danger, Align::Left, FontFace::Title, VAlign::Middle);
    y += ui.s(46);
    {
        i18n::Verbatim raw;
        ui.label(ui.elide(confirmDelete_, FontFace::Body, 16, tw), {x, y + ui.s(10)}, 16, ui.theme().text, Align::Left, FontFace::Body, VAlign::Middle);
    }
    y += ui.s(30);
    ui.labelWrapped("Le fichier est effacé de cet ordinateur (et son minidump, s'il en a un).", {x, y}, tw, 15, ui.theme().textDim);
    const float bh = ui.s(46), by = box.bottom() - bh - ui.s(24);
    const float cw = std::min(ui.s(190), tw * 0.45f), ow = std::min(ui.s(210), tw * 0.5f);
    UIContext::ButtonStyle ok;
    ok.danger = true;
    if (cframe::button(ui, "cancel", {box.right() - ui.s(32) - ow - ui.s(14) - cw, by, cw, bh}, "Annuler") || ui.backPressed()) {
        confirmDelete_.clear();
    } else if (cframe::button(ui, "ok", {box.right() - ui.s(32) - ow, by, ow, bh}, "Supprimer", ok)) {
        fs::path path;
        for (const reports::Entry& e : entries_)
            if (e.file == confirmDelete_) path = e.path;
        if (!path.empty() && reports::remove(path)) {
            say_("Rapport supprimé.", false);
            entries_.erase(std::remove_if(entries_.begin(), entries_.end(), [&](const reports::Entry& e) { return e.file == confirmDelete_; }), entries_.end());
            if (selected_ == confirmDelete_) {
                selected_.clear();
                preview_.reset();
                const std::vector<int> list = shown();
                if (!list.empty()) select(entries_[static_cast<size_t>(list.front())].file);
            }
        } else {
            say_("Le rapport ne s'efface pas (fichier en lecture seule ?).", true);
        }
        confirmDelete_.clear();
    }
    ui.popId();
}

void AdminReports::drawTooltip() {
    if (!tip_.show) return;
    charts::drawTip(g_.ui, tip_);
    tip_ = {};
}

}  // namespace cosmic
