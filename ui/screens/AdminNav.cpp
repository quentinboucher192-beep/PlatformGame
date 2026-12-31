#include "ui/screens/AdminNav.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "game/online/OnlineSession.h"
#include "ui/widgets/CosmicFrame.h"
#include "ui/widgets/FolderList.h"
#include "ui/widgets/UIContext.h"

namespace cosmic::adminnav {

namespace {

// The frame (reference pixels of the 1920 x 1080 layout).
constexpr float kMarginX = 24.0f, kTop = 20.0f, kHeaderH = 54.0f, kDescGap = 2.0f, kDescH = 28.0f, kBodyGap = 12.0f;
constexpr float kPanelW = 272.0f, kRailW = 72.0f, kPanelGap = 16.0f, kStatusH = 34.0f, kBottom = 10.0f, kMaxW = 2400.0f;
constexpr float kBackW = 170.0f;
// The body of the sections that need the old full width (the calendar's eight columns and its editor, the TAS's
// curves, the Studio, the raids' two columns, the gifts' three, the reports' preview).
constexpr float kWide = 1760.0f;

/// The words of `s`, folded (accents and capitals ignored), split on spaces and signs.
std::vector<std::string> words(const std::string& s) {
    std::vector<std::string> out;
    std::string cur;
    for (char ch : folders::fold(s)) {
        const unsigned char c = static_cast<unsigned char>(ch);
        if (c >= 0x80 || std::isalnum(c)) {
            cur.push_back(ch);
        } else if (!cur.empty()) {
            out.push_back(cur);
            cur.clear();
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

}  // namespace

const char* groupLabel(Group g) {
    switch (g) {
        case Group::Home: return "Accueil";
        case Group::Community: return "Communauté";
        case Group::Content: return "Contenu du jeu";
        case Group::Events: return "Événements";
        case Group::Tools: return "Outils";
    }
    return "";
}

const std::vector<Section>& catalog() {
    // One row per section, in the panel's order. `minBodyW` kWide: the panel shows its icons only for it on a 16:9 window.
    static const std::vector<Section> v = {
        {"dashboard", Group::Home, "Tableau de bord", "dashboard",
         "Vue d'ensemble : joueurs, activité récente, événements, sauvegardes et cet ordinateur. Chaque carte ouvre sa section.",
         "accueil résumé vue d'ensemble chiffres", "", 0.0f},
        {"players", Group::Community, "Joueurs", "players",
         "Chercher un compte, voir sa fiche, changer son rôle, gérer son ordinateur ou migrer ses données.",
         "comptes pseudo rôle admin ordinateur migration fiche", "", 0.0f},
        {"clans", Group::Community, "Clans", "clans", "Renommer ou dissoudre un clan ; chaque action est inscrite au Journal.",
         "équipes tag renommer dissoudre", "admin.tab.clans", 0.0f},
        {"gifts", Group::Community, "Cadeaux", "gifts",
         "Offrir des récompenses du catalogue à des joueurs choisis ou à tous, et suivre les derniers envois.",
         "récompenses offrir envoyer colis", "", kWide},
        {"moderation", Group::Community, "Modération", "shield",
         "Commentaires signalés et records à vérifier : rétablir, supprimer, valider ou rejeter ; chaque décision va au Journal.",
         "signalements commentaires records vérifier valider rejeter replay triche", "", kWide},
        {"campaign", Group::Content, "Campagne", "campaign",
         "Les niveaux de la campagne et leurs révisions en ligne : modifier, publier, revenir à une révision.",
         "niveaux révisions publier planètes", "admin.tab.campaign", 0.0f},
        {"enemies", Group::Content, "Ennemis", "enemies",
         "Les entités du jeu : publier une révision, créer, dupliquer, importer, exporter, supprimer.",
         "entités boss monstres publier importer", "admin.tab.enemies", 0.0f},
        {"creations", Group::Content, "Créations", "creations",
         "Combinaisons, traînées, cadres et effets de victoire créés sur le serveur, et le Studio de leurs images.",
         "combinaisons traînées cadres effets studio images", "admin.tab.creations", kWide},
        {"assets", Group::Content, "Assets", "assets",
         "Tous les fichiers installés du jeu, rangés en arbre, avec leur aperçu et ce qui les utilise (lecture seule).",
         "fichiers images sons ressources", "admin.tab.assets", 0.0f},
        {"films", Group::Content, "Films", "films", "Tous les films et présentations du jeu, à revoir quel que soit leur verrou.",
         "vidéos histoires didacticiel bande-annonce", "admin.tab.films", 0.0f},
        {"calendar", Group::Events, "Défis", "calendar",
         "Le calendrier des défis du jour, de la semaine et du mois : niveau, règles, objectif, paliers et récompenses.",
         "calendrier défis jour semaine mois récompenses paliers", "admin.tab.calendar", kWide},
        {"raids", Group::Events, "Raids", "raids",
         "Programmer et publier les événements mondiaux des raids, les suivre en direct, tester un raid.",
         "événements mondiaux direct tester avis", "admin.tab.raids", kWide},
        {"log", Group::Tools, "Journal", "log", "Qui a fait quoi et quand, refus du serveur compris ; gardé 6 mois, sans adresse IP ni e-mail.",
         "historique actions refus", "", 0.0f},
        {"backups", Group::Tools, "Sauvegardes", "backups", "Copies complètes des données du serveur : créer, télécharger chiffré, importer.",
         "copie export import restauration", "admin.tab.backups", 0.0f},
        {"reports", Group::Tools, "Rapports", "reports",
         "Rapports de performance, de lenteur, de blocage et de plantage de cet ordinateur ; rien n'est envoyé.",
         "performance plantage blocage lenteur", "", kWide},
        {"tas", Group::Tools, "TAS", "tas", "Les courses de la machine améliorées sur cet ordinateur : entraîner, suivre la courbe, publier.",
         "machine entraînement courses ia", "", kWide},
    };
    return v;
}

int indexOf(const std::vector<Section>& sections, const std::string& id) {
    for (size_t i = 0; i < sections.size(); ++i)
        if (sections[i].id == id) return static_cast<int>(i);
    return -1;
}

OpenString parseOpen(const std::string& open, const std::vector<Section>& sections) {
    const size_t c = open.find(':');
    OpenString o;
    o.section = open.substr(0, c);
    if (c != std::string::npos) o.arg = open.substr(c + 1);
    if (indexOf(sections, o.section) < 0) return {};
    return o;
}

// ------------------------------------------------------------------ « Aller à… »

bool searchablePseudo(const std::string& q) {
    if (q.size() < 2 || q.size() > 20) return false;
    for (char ch : q) {
        const unsigned char c = static_cast<unsigned char>(ch);
        if (c >= 0x80 || !(std::isalnum(c) || c == '_' || c == '.' || c == '-')) return false;
    }
    return true;
}

std::vector<GotoResult> gotoSearch(const std::vector<Section>& sections, const std::string& query) {
    std::vector<GotoResult> out;
    const std::vector<std::string> want = words(query);
    std::vector<std::pair<int, int>> ranked;  // (rank, index)
    for (size_t i = 0; i < sections.size(); ++i) {
        const Section& s = sections[i];
        if (want.empty()) {
            ranked.push_back({0, static_cast<int>(i)});
            continue;
        }
        // Everything it is found by, in French and as translated.
        const std::string label = folders::fold(s.label), labelTr = folders::fold(i18n::tr(s.label));
        const std::string all = label + " " + labelTr + " " + folders::fold(groupLabel(s.group)) + " " + folders::fold(i18n::tr(groupLabel(s.group))) +
                                " " + folders::fold(s.keywords) + " " + folders::fold(i18n::tr(s.keywords)) + " " + s.id;
        const std::vector<std::string> have = words(all);
        bool every = true;
        for (const std::string& w : want) {
            bool found = false;
            for (const std::string& h : have) found = found || h.rfind(w, 0) == 0;  // a word beginning with it
            every = every && found;
        }
        if (!every) continue;
        const std::string q = folders::fold(query);
        const int rank = (label.rfind(q, 0) == 0 || labelTr.rfind(q, 0) == 0) ? 0
                         : (label.find(q) != std::string::npos || labelTr.find(q) != std::string::npos) ? 1
                                                                                                        : 2;
        ranked.push_back({rank, static_cast<int>(i)});
    }
    std::stable_sort(ranked.begin(), ranked.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (const auto& [rank, i] : ranked) out.push_back({i, {}});
    // Trimmed of the spaces around it: the pseudonym as the server searches it.
    std::string q = query;
    while (!q.empty() && q.front() == ' ') q.erase(q.begin());
    while (!q.empty() && q.back() == ' ') q.pop_back();
    if (searchablePseudo(q)) out.push_back({-1, q});
    return out;
}

// ------------------------------------------------------------------ kept state

Json NavState::toJson() const { return Json{{"version", 1}, {"section", section}, {"collapsed", collapsed}}; }

NavState NavState::fromJson(const Json& j, const std::vector<Section>& sections) {
    NavState s;
    if (!j.is_object()) return s;
    if (auto it = j.find("section"); it != j.end() && it->is_string()) {
        const std::string id = it->get<std::string>();
        if (id.size() <= 64 && indexOf(sections, id) >= 0) s.section = id;
    }
    if (auto it = j.find("collapsed"); it != j.end() && it->is_boolean()) s.collapsed = it->get<bool>();
    return s;
}

NavState NavState::load(const fs::path& file, const std::vector<Section>& sections) {
    try {
        if (auto j = FileUtil::loadJsonIfExists(file)) return fromJson(*j, sections);
    } catch (...) {
        // Unreadable: the defaults.
    }
    return {};
}

bool NavState::save(const fs::path& file) const { return FileUtil::writeTextAtomicSoon(file, toJson().dump(1)); }

fs::path stateFile() { return Paths::userDir() / "admin" / "navigation.json"; }

// ------------------------------------------------------------------ the frame

FrameLayout frameLayout(const UIContext& ui, bool rail) {
    FrameLayout L;
    L.rail = rail;
    const float W = std::min(ui.screenW() - 2.0f * ui.s(kMarginX), ui.s(kMaxW));
    const float x0 = (ui.screenW() - W) * 0.5f;
    const float backW = ui.s(kBackW);
    L.header = {x0, ui.s(kTop), W - backW - ui.s(20), ui.s(kHeaderH)};
    L.back = {x0 + W - backW, ui.s(kTop), backW, ui.s(kHeaderH)};
    L.description = {x0, L.header.bottom() + ui.s(kDescGap), W, ui.s(kDescH)};
    const float top = L.description.bottom() + ui.s(kBodyGap);
    const float statusY = ui.screenH() - ui.s(kBottom) - ui.s(kStatusH);
    const float panelW = ui.s(rail ? kRailW : kPanelW);
    L.panel = {x0, top, panelW, std::max(ui.s(100), statusY - ui.s(6) - top)};
    L.body = {L.panel.right() + ui.s(kPanelGap), top, W - panelW - ui.s(kPanelGap), L.panel.h};
    L.status = {L.body.x, statusY, L.body.w, ui.s(kStatusH)};
    return L;
}

Rect bodyInner(const UIContext& ui, const Rect& body) { return {body.x + ui.s(22), body.y + ui.s(18), body.w - ui.s(44), body.h - ui.s(36)}; }

bool railNeeded(const UIContext& ui, const Section& s) {
    if (ui.screenW() < kNarrowWidth) return true;
    return s.minBodyW > 0.0f && frameLayout(ui, false).body.w < ui.s(s.minBodyW) - 0.5f;
}

Rect sectionInner(const UIContext& ui, const std::string& id) {
    const std::vector<Section>& c = catalog();
    const int i = indexOf(c, id);
    const bool rail = i < 0 || railNeeded(ui, c[static_cast<size_t>(i)]);
    return bodyInner(ui, frameLayout(ui, rail).body);
}

CrumbsLayout crumbsLayout(UIContext& ui, const Rect& header, const std::string& group, const std::string& section) {
    CrumbsLayout L;
    const std::string kTitle = "ADMINISTRATION", kSep = "›";
    const float gap = ui.s(12);
    auto width = [&](const std::string& t, float size) { return ui.text().measure(t, FontFace::Bold, ui.s(size)).x; };
    // The title, then the crumbs at their size; too wide: smaller crumbs, then no group, then a smaller title.
    float titleSize = 34.0f, crumb = 22.0f;
    bool withGroup = !group.empty();
    auto total = [&](float ts, float cs, bool g) {
        const float tw = cframe::measureTitle(ui, kTitle, ts).x;
        const float sw = width(kSep, cs);
        float w = tw + gap + sw + gap + width(section, cs + 2.0f);
        if (g) w += gap + width(group, cs) + gap + sw;
        return w;
    };
    while (crumb > 18.0f && total(titleSize, crumb, withGroup) > header.w) crumb -= 1.0f;
    if (total(titleSize, crumb, withGroup) > header.w) withGroup = false;
    while (titleSize > 22.0f && total(titleSize, crumb, withGroup) > header.w) titleSize -= 2.0f;
    L.titleSize = titleSize;
    L.crumbSize = crumb;
    const Vec2 ts = cframe::measureTitle(ui, kTitle, titleSize, header.w * 0.6f);
    L.title = {header.x, header.center().y - ts.y * 0.5f, ts.x, ts.y};
    float x = L.title.right() + gap;
    auto sep = [&]() {
        const float sw = width(kSep, crumb);
        L.seps.push_back({x, header.y, sw, header.h});
        x += sw + gap;
    };
    if (withGroup) {
        sep();
        L.groupShown = group;
        const float gw = width(group, crumb);
        L.group = {x, header.y, gw, header.h};
        x += gw + gap;
    }
    sep();
    const float room = std::max(0.0f, header.right() - x);
    L.sectionShown = ui.elide(section, FontFace::Bold, crumb + 2.0f, room);
    L.section = {x, header.y, std::min(room, width(L.sectionShown, crumb + 2.0f)), header.h};
    return L;
}

// ------------------------------------------------------------------ the panel

PanelLayout panelLayout(UIContext& ui, const Rect& panel, const std::vector<Section>& sections, bool rail, const std::vector<float>& badgeW) {
    PanelLayout L;
    L.rail = rail;
    const float searchH = ui.s(44), toggleH = ui.s(38), gap = ui.s(10);
    L.search = {panel.x, panel.y, panel.w, searchH};
    L.toggle = {panel.x, panel.bottom() - toggleH, panel.w, toggleH};
    L.list = {panel.x, L.search.bottom() + gap, panel.w, std::max(0.0f, L.toggle.y - gap - (L.search.bottom() + gap))};
    // « Aller à… » and its shortcut; « Réduire le panneau ». Reduced: their icons only.
    const float is = ui.s(rail ? 22 : 20);
    if (rail) {
        L.searchIcon = Rect::fromCenter(L.search.center(), {is, is});
        L.toggleIcon = Rect::fromCenter(L.toggle.center(), {ui.s(20), ui.s(20)});
    } else {
        L.searchIcon = {L.search.x + ui.s(14), L.search.center().y - is * 0.5f, is, is};
        const float tx = L.searchIcon.right() + ui.s(10), right = L.search.right() - ui.s(12);
        const std::string label = "Aller à…", hint = "Ctrl+K";
        L.hintSize = 14.0f;
        const float hw = ui.text().measure(hint, FontFace::Body, ui.s(L.hintSize)).x;
        L.searchSize = 17.0f;
        const float lw = ui.text().measure(label, FontFace::Bold, ui.s(L.searchSize)).x;
        if (tx + lw + ui.s(12) + hw <= right) {
            L.hintShown = hint;
            L.searchHint = {right - hw, L.search.y, hw, L.search.h};
        }
        const float room = (L.searchHint.w > 0.0f ? L.searchHint.x - ui.s(12) : right) - tx;
        L.searchSize = ui.fitFont(label, FontFace::Bold, 17.0f, room, 0.75f);
        L.searchShown = ui.elide(label, FontFace::Bold, L.searchSize, room);
        L.searchText = {tx, L.search.y, std::min(room, ui.text().measure(L.searchShown, FontFace::Bold, ui.s(L.searchSize)).x), L.search.h};
        L.toggleIcon = {L.toggle.x + ui.s(14), L.toggle.center().y - ui.s(9), ui.s(18), ui.s(18)};
        const float ttx = L.toggleIcon.right() + ui.s(10), troom = L.toggle.right() - ui.s(12) - ttx;
        const std::string tl = "Réduire le panneau";
        L.toggleSize = ui.fitFont(tl, FontFace::Body, 15.0f, troom, 0.75f);
        L.toggleShown = ui.elide(tl, FontFace::Body, L.toggleSize, troom);
        L.toggleText = {ttx, L.toggle.y, std::min(troom, ui.text().measure(L.toggleShown, FontFace::Body, ui.s(L.toggleSize)).x), L.toggle.h};
    }
    // The rows: a title (or a line) per group, an entry per section.
    // Every entry without scrolling on a 16:9 window (sixteen sections included), reduced or not.
    const float entryH = ui.s(rail ? 42 : 38), headerH = ui.s(rail ? 12 : 24), entryGap = ui.s(2), headerGap = ui.s(rail ? 4 : 6);
    auto build = [&](float w) {
        L.rows.clear();
        float y = L.list.y;
        int group = -1;
        for (size_t i = 0; i < sections.size(); ++i) {
            const Section& s = sections[i];
            if (static_cast<int>(s.group) != group) {
                if (group >= 0) y += headerGap;
                group = static_cast<int>(s.group);
                PanelRow h;
                h.header = true;
                h.group = s.group;
                h.r = {L.list.x, y, w, headerH};
                if (!rail) {
                    const std::string t = groupLabel(s.group);
                    const float room = w - ui.s(24);
                    h.labelSize = ui.fitFont(t, FontFace::Bold, 14.0f, room, 0.8f);
                    h.labelShown = ui.elide(t, FontFace::Bold, h.labelSize, room);
                    h.label = {h.r.x + ui.s(12), h.r.y, std::min(room, ui.text().measure(h.labelShown, FontFace::Bold, ui.s(h.labelSize)).x), h.r.h};
                }
                L.rows.push_back(h);
                y += headerH + entryGap;
            }
            PanelRow e;
            e.group = s.group;
            e.section = static_cast<int>(i);
            e.r = {L.list.x, y, w, entryH};
            const float bw = i < badgeW.size() ? badgeW[i] : 0.0f;
            if (rail) {
                const float ris = ui.s(26);
                e.icon = Rect::fromCenter(e.r.center(), {ris, ris});
                // Its pill becomes a dot beside the icon's top right corner, inside the row, never over the icon.
                if (bw > 0.0f) {
                    const float d = ui.s(12);
                    e.badge = {std::min(e.icon.right() + ui.s(2), e.r.right() - d - ui.s(2)), e.r.y + ui.s(4), d, d};
                }
            } else {
                const float eis = ui.s(22);
                e.icon = {e.r.x + ui.s(12), e.r.center().y - eis * 0.5f, eis, eis};
                const float lx = e.icon.right() + ui.s(12);
                if (bw > 0.0f) e.badge = {e.r.right() - ui.s(10) - bw, e.r.y, bw, e.r.h};
                const float room = std::max(0.0f, (bw > 0.0f ? e.badge.x - ui.s(8) : e.r.right() - ui.s(12)) - lx);
                e.labelSize = ui.fitFont(s.label, FontFace::Bold, 18.0f, room, 0.8f);
                e.labelShown = ui.elide(s.label, FontFace::Bold, e.labelSize, room);
                e.label = {lx, e.r.y, std::min(room, ui.text().measure(e.labelShown, FontFace::Bold, ui.s(e.labelSize)).x), e.r.h};
            }
            L.rows.push_back(e);
            y += entryH + entryGap;
        }
        return y - L.list.y;
    };
    L.content = build(L.list.w);
    // Taller than the list: the rows leave the scroll bar's lane free.
    if (L.content > L.list.h + 0.5f) L.content = build(L.list.w - ui.s(14));
    return L;
}

// ------------------------------------------------------------------ the dashboard

CardGrid cardGrid(const UIContext& ui, const Rect& area, const std::vector<int>& spans, float minW, float minH, float maxH, float gap) {
    CardGrid G;
    const int n = static_cast<int>(spans.size());
    if (n == 0 || area.w <= 0.0f) return G;
    const float g = ui.s(gap);
    int cols = 3;
    while (cols > 1 && (area.w - g * static_cast<float>(cols - 1)) / static_cast<float>(cols) < ui.s(minW)) --cols;
    G.columns = cols;
    const float colW = (area.w - g * static_cast<float>(cols - 1)) / static_cast<float>(cols);
    // Rows: each card takes its span (at most the columns); a card that does not fit the row's rest starts the next one.
    struct Place {
        int row, col, span;
    };
    std::vector<Place> places;
    int row = 0, col = 0;
    for (int i = 0; i < n; ++i) {
        const int span = std::clamp(spans[static_cast<size_t>(i)], 1, cols);
        if (col + span > cols) {
            // The row's last card takes what is left.
            if (!places.empty() && places.back().row == row) places.back().span = cols - places.back().col;
            ++row;
            col = 0;
        }
        places.push_back({row, col, span});
        col += span;
    }
    if (!places.empty()) places.back().span = cols - places.back().col;
    const int rows = row + 1;
    float h = (area.h - g * static_cast<float>(rows - 1)) / static_cast<float>(rows);
    h = std::clamp(h, ui.s(minH), ui.s(maxH));
    for (const Place& p : places)
        G.cards.push_back({area.x + static_cast<float>(p.col) * (colW + g), area.y + static_cast<float>(p.row) * (h + g),
                           colW * static_cast<float>(p.span) + g * static_cast<float>(p.span - 1), h});
    G.content = static_cast<float>(rows) * h + g * static_cast<float>(rows - 1);
    return G;
}

// ------------------------------------------------------------------ « Aller à… » window

GotoLayout gotoLayout(const UIContext& ui, int results) {
    GotoLayout L;
    const float w = std::min(ui.s(780), ui.screenW() - ui.s(80));
    const float pad = ui.s(22);
    L.rowH = ui.s(46);
    const int shown = std::clamp(results, 1, 8);
    const float introH = ui.s(26), fieldH = ui.s(48), hintH = ui.s(26);
    float listH = static_cast<float>(shown) * L.rowH;
    float h = pad + introH + ui.s(8) + fieldH + ui.s(12) + listH + ui.s(10) + hintH + pad;
    const float maxH = ui.screenH() - ui.s(120);
    if (h > maxH) {
        listH = std::max(L.rowH, listH - (h - maxH));
        h = maxH;
    }
    L.box = {(ui.screenW() - w) * 0.5f, ui.s(90), w, h};
    float y = L.box.y + pad;
    L.intro = {L.box.x + pad, y, w - 2.0f * pad, introH};
    y += introH + ui.s(8);
    L.field = {L.box.x + pad, y, w - 2.0f * pad, fieldH};
    y += fieldH + ui.s(12);
    L.list = {L.box.x + pad, y, w - 2.0f * pad, listH};
    y += listH + ui.s(10);
    L.hint = {L.box.x + pad, y, w - 2.0f * pad, hintH};
    L.content = static_cast<float>(std::max(0, results)) * L.rowH;
    return L;
}

// ------------------------------------------------------------------ dates

namespace {

std::tm localTmOf(const std::string& iso, bool* ok) {
    std::tm tmv{};
    auto t = parseIsoUtc(iso);
    *ok = t.has_value();
    if (!t) return tmv;
    std::time_t tt = std::chrono::system_clock::to_time_t(*t);
#ifdef _WIN32
    localtime_s(&tmv, &tt);
#else
    localtime_r(&tt, &tmv);
#endif
    return tmv;
}

}  // namespace

std::string dayText(const std::string& iso) {
    bool ok = false;
    std::tm t = localTmOf(iso, &ok);
    if (!ok) return "—";
    char buf[48];
    std::snprintf(buf, sizeof buf, "%02d/%02d/%04d", t.tm_mday, t.tm_mon + 1, t.tm_year + 1900);
    return buf;
}

std::string stampText(const std::string& iso) {
    bool ok = false;
    std::tm t = localTmOf(iso, &ok);
    if (!ok) return "—";
    std::time_t now = std::time(nullptr);
    std::tm n{};
#ifdef _WIN32
    localtime_s(&n, &now);
#else
    localtime_r(&now, &n);
#endif
    char buf[64];
    if (t.tm_year == n.tm_year)
        std::snprintf(buf, sizeof buf, "%02d/%02d · %02d:%02d", t.tm_mday, t.tm_mon + 1, t.tm_hour, t.tm_min);
    else
        std::snprintf(buf, sizeof buf, "%02d/%02d/%04d · %02d:%02d", t.tm_mday, t.tm_mon + 1, t.tm_year + 1900, t.tm_hour, t.tm_min);
    return buf;
}

}  // namespace cosmic::adminnav
