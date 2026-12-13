#pragma once

// ADMINISTRATION's navigation (README « Administration »): the sections of the screen grouped by theme in a side
// panel — « Accueil », « Communauté », « Contenu du jeu », « Événements », « Outils » —, each with its icon, its
// label, the line under the breadcrumb that says what it is for and the words « Aller à… » also finds it by. The
// panel is docked with its labels or reduced to its icons (by the administrator, on a narrow window, or when the
// section needs the room); the section opened last and the panel's state are kept on this computer
// (<user>/admin/navigation.json, display only, never trusted).
//
// Everything here is pure or only measures texts (tests/test_admin_nav.cpp): the catalogue, the open strings
// (`--admin <open>`, the links between sections), the « Aller à… » search, the kept state, and every layout of the
// screen's frame — breadcrumb, panel, body, dashboard's cards, the search window — placed one after another and
// measured, nothing over anything at 1280 x 720 and 1920 x 1080, in French and in English.
//
// Adding a section: one row in catalog() (its id, group, label, icon, description, words), then its hooks in
// AdminScene (AdminScene::bindSections: enter, draw, modal…), and a card in AdminDashboard if it has figures to show.

#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Math.h"
#include "engine/core/Paths.h"
#include "engine/rendering/Text.h"

namespace cosmic {

class UIContext;

namespace adminnav {

enum class Group { Home, Community, Content, Events, Tools };
inline constexpr int kGroupCount = 5;
/// « Accueil », « Communauté », « Contenu du jeu », « Événements », « Outils » (French: translated when drawn).
const char* groupLabel(Group g);

/// One section of the screen.
struct Section {
    std::string id;           // its open string's first part ("players", "calendar"…), its name in the kept state
    Group group = Group::Home;
    std::string label;        // French, as the panel and the breadcrumb show it
    std::string glyph;        // its icon (ui/widgets/LineIcons.h)
    std::string description;  // French: what it is for, in one line (under the breadcrumb)
    std::string keywords;     // French words « Aller à… » also finds it by (translated too)
    std::string feature;      // the « NOUVEAU » novelty of its entry (data/news/new_features.json), "" none
    float minBodyW = 0.0f;    // the body width it needs (reference pixels): the panel is reduced to its icons below it
};

/// The sections, in the panel's order (groups together, in Group's order).
const std::vector<Section>& catalog();
/// The index of section `id` in `sections`, -1 when absent.
int indexOf(const std::vector<Section>& sections, const std::string& id);

/// An open string split: "players:Nova:confirm" → {"players", "Nova:confirm"}; "reports" → {"reports", ""}. A first
/// part that names no section gives an empty section (the screen then opens where it was left, or on the dashboard).
struct OpenString {
    std::string section, arg;
};
OpenString parseOpen(const std::string& open, const std::vector<Section>& sections);

// ------------------------------------------------------------------ « Aller à… »

/// One result of the search: a section, or (section -1) « Rechercher le joueur “xyz” » in Joueurs.
struct GotoResult {
    int section = -1;
    std::string player;
};
/// Whether `q` is a pseudonym the server searches (GET /admin/players?q=: 2 to 20 letters, digits, « _ . - »).
bool searchablePseudo(const std::string& q);
/// The sections whose label, group or words hold every word of `query` (accents and capitals ignored, in French and
/// as translated), best first: a label beginning with the query, then a label holding it, then the others (in the
/// panel's order within each). Then, when the query is a searchable pseudonym, « Rechercher le joueur ». An empty
/// query gives every section.
std::vector<GotoResult> gotoSearch(const std::vector<Section>& sections, const std::string& query);

// ------------------------------------------------------------------ kept state

/// What the screen keeps between sessions (display only).
struct NavState {
    std::string section;     // the section opened last ("" none)
    bool collapsed = false;  // the panel reduced to its icons by the administrator
    Json toJson() const;
    /// Never trusted: a section that is not one of `sections`, a value of the wrong kind… are ignored.
    static NavState fromJson(const Json& j, const std::vector<Section>& sections);
    /// Read from `file` (absent, unreadable, not JSON: the defaults).
    static NavState load(const fs::path& file, const std::vector<Section>& sections);
    /// Written to `file` through a temporary file, by a writing thread.
    bool save(const fs::path& file) const;
    bool operator==(const NavState& o) const { return section == o.section && collapsed == o.collapsed; }
};
/// <user>/admin/navigation.json.
fs::path stateFile();

// ------------------------------------------------------------------ the frame

/// Under this window width (pixels) the panel shows its icons only, whatever was chosen.
inline constexpr float kNarrowWidth = 1500.0f;

/// The screen's frame: the breadcrumb's row with « Retour », the description line, the panel, the body, the message
/// line under the body. One after another, nothing over anything.
struct FrameLayout {
    Rect header, back, description, panel, body, status;
    bool rail = false;
};
/// `rail`: the panel reduced to its icons.
FrameLayout frameLayout(const UIContext& ui, bool rail);
/// The room inside a section's frame (its panel's margins), as every section is drawn in it.
Rect bodyInner(const UIContext& ui, const Rect& body);
/// The panel must show its icons only for this section: the window is narrow, or the body with the panel docked is
/// narrower than the section needs.
bool railNeeded(const UIContext& ui, const Section& s);
/// The room section `id` gets when its panel is docked unless it needs the room (as ADMINISTRATION opens it with the
/// panel not reduced by choice): for the tests and anything drawing one section alone.
Rect sectionInner(const UIContext& ui, const std::string& id);

/// The breadcrumb « ADMINISTRATION › Communauté › Joueurs » in `header`: the chrome title, then the crumbs, measured;
/// the crumbs' letters made smaller, then the group left out, then the title smaller, then the section shortened —
/// never past the row.
struct CrumbsLayout {
    float titleSize = 34.0f;  // unscaled (cframe::title)
    Rect title;
    std::vector<Rect> seps;   // « › »
    Rect group, section;      // group.w 0: left out
    std::string groupShown, sectionShown;
    float crumbSize = 22.0f;
};
CrumbsLayout crumbsLayout(UIContext& ui, const Rect& header, const std::string& group, const std::string& section);

// ------------------------------------------------------------------ the panel

/// A row of the panel: a group's title (docked; a thin line when reduced) or a section's entry.
struct PanelRow {
    bool header = false;
    Group group = Group::Home;
    int section = -1;     // an entry: its index in the sections
    Rect r;               // where it is drawn before the list scrolls
    Rect icon, label, badge;
    std::string labelShown;
    float labelSize = 18.0f;
};
struct PanelLayout {
    Rect search, list, toggle;  // « Aller à… », the scrolled rows, « Réduire le panneau » / « Déplier le panneau »
    Rect searchIcon, searchText, searchHint;  // searchText.w 0 when reduced; searchHint.w 0 when it has no room
    std::string searchShown, hintShown;
    float searchSize = 17.0f, hintSize = 14.0f;
    Rect toggleIcon, toggleText;
    std::string toggleShown;
    float toggleSize = 15.0f;
    std::vector<PanelRow> rows;
    float content = 0.0f;  // the rows' height (more than list.h: the list scrolls)
    bool rail = false;
};
/// `badgeW[i]`: the room the entry of section i keeps at its right for its « NOUVEAU » pill or its count (0: none).
PanelLayout panelLayout(UIContext& ui, const Rect& panel, const std::vector<Section>& sections, bool rail, const std::vector<float>& badgeW);

// ------------------------------------------------------------------ the dashboard

/// The cards of the dashboard in `area`, packed in rows (`spans[i]`: the columns card i wants, 1 or 2): as many
/// columns as cards at least `minW` wide fit (1 to 3); the last card of a row takes what the row leaves. Rows share
/// the height (at least `minH`, at most `maxH`); taller than `area`: it scrolls (`content`, from area.y).
struct CardGrid {
    std::vector<Rect> cards;
    float content = 0.0f;
    int columns = 1;
};
CardGrid cardGrid(const UIContext& ui, const Rect& area, const std::vector<int>& spans, float minW = 400.0f, float minH = 210.0f,
                  float maxH = 330.0f, float gap = 18.0f);

// ------------------------------------------------------------------ « Aller à… » window

struct GotoLayout {
    Rect box, intro, field, list, hint;
    float rowH = 0.0f;
    float content = 0.0f;  // the results' height (more than list.h: they scroll)
};
GotoLayout gotoLayout(const UIContext& ui, int results);

/// "02/10/2026" (the local date of this computer), "—" when `iso` is not a date.
std::string dayText(const std::string& iso);
/// "16/11 · 02:14" (local time), with the year when it is not this one; "—" when `iso` is not a date.
std::string stampText(const std::string& iso);

/// The line of a Journal entry as ADMINISTRATION shows it (AdminScene's Journal, the dashboard's activity).
struct LogLine {
    std::string pill;
    Color color;
    std::string text;
};

}  // namespace adminnav
}  // namespace cosmic
