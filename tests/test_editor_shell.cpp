// The editors' shell (editors/shared/EditorShell.h) and explorer (editors/shared/EditorExplorer.h): the measured
// geometry of the menus, the menu bar, the document tabs (their overflow), the confirmation box and the status bar
// (nothing overlaps, every label fits its box, in French and in English, at 1280 × 720 and 1920 × 1080), the command
// palette's search, the layout file and the explorer's file (never trusted), the folders (added, renamed, removed: their
// content follows) and the tree's rows (sections, folders, items, closed rows, the filter ignoring accents and capitals).

#include <SDL3/SDL.h>

#include <memory>
#include <set>
#include <string>
#include <vector>

#include "editors/shared/EditorExplorer.h"
#include "editors/shared/EditorShell.h"
#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/core/Scene.h"
#include "game/GameServices.h"
#include "tests/TestFramework.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

namespace {

bool inside(const Rect& outer, const Rect& in) { return in.w <= 0.0f || outer.expanded(0.5f).containsRect(in); }
bool apart(const Rect& a, const Rect& b) {
    if (a.w <= 0.0f || b.w <= 0.0f || a.h <= 0.0f || b.h <= 0.0f) return true;
    return !a.expanded(-0.25f).intersects(b.expanded(-0.25f));
}

struct Blank : Scene {
    void render(float) override {}
};

/// A menu as long as the level editor's: its longest labels and shortcuts.
std::vector<shell::MenuItem> sampleItems() {
    std::vector<shell::MenuItem> m;
    m.push_back(shell::command("new", "Nouveau niveau…", "Ctrl+N", [] {}));
    m.push_back(shell::command("open", "Ouvrir…", "Ctrl+O", [] {}));
    m.push_back(shell::separator());
    m.push_back(shell::command("save", "Enregistrer", "Ctrl+S", [] {}));
    m.push_back(shell::command("copy", "Enregistrer une copie…", "", [] {}, false));
    m.push_back(shell::command("restore", "Restaurer la sauvegarde automatique", "", [] {}));
    m.push_back(shell::toggle("grid", "Grille", "G", true, [] {}));
    m.push_back(shell::command("redo", "Rétablir", "Ctrl+Maj+Z", [] {}));
    m.push_back(shell::command("palette", "Palette de commandes…", "Ctrl+Maj+P", [] {}));
    m.push_back(shell::separator());
    m.push_back(shell::command("reset", "Réinitialiser la disposition", "", [] {}));
    shell::MenuItem mine = shell::command("level", "Un niveau au nom vraiment très très long écrit par le joueur", "", [] {});
    mine.verbatim = true;
    m.push_back(mine);
    return m;
}

std::vector<std::string> show(const std::vector<explorer::Row>& rows, const std::vector<explorer::Item>& items) {
    std::vector<std::string> out;
    for (const explorer::Row& r : rows) {
        const std::string pad(static_cast<size_t>(r.depth) * 2, ' ');
        switch (r.kind) {
            case explorer::Row::Kind::Section: out.push_back("[" + r.label + " " + std::to_string(r.count) + (r.open ? "]" : " fermé]")); break;
            case explorer::Row::Kind::Folder: out.push_back(pad + "<" + r.label + " " + std::to_string(r.count) + (r.open ? ">" : " fermé>")); break;
            case explorer::Row::Kind::Empty: out.push_back(pad + "(" + r.label + ")"); break;
            default: out.push_back(pad + items[static_cast<size_t>(r.item)].name); break;
        }
    }
    return out;
}

explorer::Item item(const std::string& section, const std::string& id, const std::string& name, const std::string& folder = "") {
    explorer::Item it;
    it.section = section;
    it.id = section + ":" + id;
    it.ref = id;
    it.name = name;
    it.folder = folder;
    return it;
}

}  // namespace

TEST_CASE("editor shell: menus, menu bar, tabs, confirmation and status bar measured (nothing overlaps, every label fits)") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 1280;
    cfg.height = 720;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    {
        GameServices g(app);
        g.loadAll();
        app.pushScene(std::make_unique<Blank>());
        for (const Language lang : {Language::French, Language::English}) {
            i18n::setLanguage(lang);
            for (const Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}}) {
                app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
                app.renderer().refreshOutputSize();
                app.runFrames(1);
                UIContext& ui = g.ui;
                ui.begin(app, 1.0f / 60.0f);
                const Rect screen{0, 0, ui.screenW(), ui.screenH()};
                const std::vector<shell::MenuItem> items = sampleItems();

                // ---- a drop-down, at the left, at the right edge (moved left), at the bottom (flipped above)
                for (const Vec2 at : {Vec2{ui.s(20), ui.s(60)}, Vec2{ui.screenW() - ui.s(30), ui.s(60)}, Vec2{ui.s(300), ui.screenH() - ui.s(40)}}) {
                    const shell::MenuGeometry m = shell::menuGeometry(ui, at, items, 0.0f, at.y);
                    CHECK(inside(screen, m.box));
                    CHECK(m.rows.size() == items.size() && m.labels.size() == items.size());
                    for (size_t i = 0; i < items.size(); ++i) {
                        CHECK(inside(m.box, m.rows[i]));
                        for (size_t k = i + 1; k < items.size(); ++k) CHECK(apart(m.rows[i], m.rows[k]));
                        if (items[i].separator) continue;
                        CHECK(inside(m.rows[i], m.labelBoxes[i]));
                        CHECK(inside(m.rows[i], m.shortcutBoxes[i]));
                        CHECK(apart(m.labelBoxes[i], m.shortcutBoxes[i]));
                        CHECK(apart(m.check(i), m.labelBoxes[i]));
                        // The label as drawn fits its box (translated unless the player's own words).
                        i18n::Verbatim words(items[i].verbatim);
                        const float w = ui.text().measure(m.labels[i], FontFace::Body, ui.s(m.labelSize)).x;
                        CHECK(w <= m.labelBoxes[i].w + 0.5f);
                        if (!items[i].shortcut.empty()) {
                            const float sw = ui.text().measure(items[i].shortcut, FontFace::Body, ui.s(m.shortcutSize)).x;
                            CHECK(sw <= m.shortcutBoxes[i].w + 0.5f);
                        }
                    }
                }
                // A context menu opened near the bottom goes above the point it was opened at.
                const shell::MenuGeometry low = shell::menuGeometry(ui, {ui.s(300), ui.screenH() - ui.s(40)}, items, 0.0f, ui.screenH() - ui.s(40));
                CHECK(low.box.bottom() <= ui.screenH() - ui.s(40) + 0.5f);

                // ---- the menu bar: titles one after another, inside the bar, left of `room`
                std::vector<shell::Menu> menus;
                for (const char* t : {"Fichier", "Édition", "Affichage", "Niveau", "Tester", "Aide"}) menus.push_back({t, t, {}});
                const Rect bar{0, 0, ui.screenW(), ui.s(44)};
                for (const float room : {-1.0f, ui.s(520)}) {
                    const shell::MenuBarGeometry b = shell::menuBarGeometry(ui, bar, ui.s(200), menus, room);
                    CHECK(b.titles.size() == menus.size());
                    for (size_t i = 0; i < b.titles.size(); ++i) {
                        CHECK(inside(bar, b.titles[i]));
                        for (size_t k = i + 1; k < b.titles.size(); ++k) CHECK(apart(b.titles[i], b.titles[k]));
                        CHECK(ui.text().measure(b.shown[i], FontFace::Bold, ui.s(b.size)).x <= b.titles[i].w + 0.5f);
                    }
                    if (room > 0.0f) CHECK(b.right <= room + 0.5f);
                }

                // ---- document tabs: few (no arrows), many (arrows, whole tabs only, the end filled)
                const Rect strip{ui.s(340), ui.s(60), ui.s(900), ui.s(36)};
                std::vector<shell::DocTab> few{{"Mon niveau", true, false, true}, {"Forêt de Sylvanox", false, true, false}};
                const shell::TabsGeometry t1 = shell::tabsGeometry(ui, strip, few, 0);
                CHECK(!t1.overflow && t1.prev.w <= 0.0f && t1.next.w <= 0.0f && t1.first == 0 && t1.last == 1);
                std::vector<shell::DocTab> many;
                for (int i = 0; i < 12; ++i)
                    many.push_back({"Niveau numéro " + std::to_string(i) + (i == 3 ? " au nom beaucoup trop long pour un onglet" : ""), i % 2 == 0, false, true});
                for (const int first : {0, 5, 11}) {
                    const shell::TabsGeometry t = shell::tabsGeometry(ui, strip, many, first);
                    CHECK(t.overflow && t.prev.w > 0.0f && t.next.w > 0.0f);
                    CHECK(inside(strip, t.prev) && inside(strip, t.next) && apart(t.prev, t.next));
                    CHECK(t.first <= t.last && t.last < 12 && t.first <= first);
                    if (first == 11) CHECK(t.last == 11 && t.first > 0);
                    for (int i = 0; i < 12; ++i) {
                        const size_t k = static_cast<size_t>(i);
                        if (i < t.first || i > t.last) {
                            CHECK(t.tabs[k].w <= 0.0f);
                            continue;
                        }
                        CHECK(inside(strip, t.tabs[k]));
                        CHECK(apart(t.tabs[k], t.prev) && apart(t.tabs[k], t.next));
                        CHECK(inside(t.tabs[k], t.closes[k]) && inside(t.tabs[k], t.nameBoxes[k]));
                        CHECK(apart(t.nameBoxes[k], t.closes[k]) && apart(t.dots[k], t.nameBoxes[k]));
                        for (int j = i + 1; j <= t.last; ++j) CHECK(apart(t.tabs[k], t.tabs[static_cast<size_t>(j)]));
                        i18n::Verbatim words(true);
                        CHECK(ui.text().measure(t.shown[k], FontFace::Bold, ui.s(t.size)).x <= t.nameBoxes[k].w + 0.5f);
                    }
                }

                // ---- the confirmation box: its title, its text and three long buttons inside it, apart
                std::vector<shell::ConfirmButton> answers{{"Tout enregistrer et quitter", {}, true, false, false},
                                                          {"Quitter sans enregistrer", {}, false, true, false},
                                                          {"Annuler", {}, false, false, true}};
                const shell::ConfirmGeometry c = shell::confirmGeometry(ui, "Modifications non enregistrées",
                                                                        "Trois niveaux ont des modifications non enregistrées.", answers);
                CHECK(inside(screen, c.box) && inside(c.box, c.title) && inside(c.box, c.text) && apart(c.title, c.text));
                for (size_t i = 0; i < c.buttons.size(); ++i) {
                    CHECK(inside(c.box, c.buttons[i]) && apart(c.buttons[i], c.text));
                    for (size_t k = i + 1; k < c.buttons.size(); ++k) CHECK(apart(c.buttons[i], c.buttons[k]));
                    CHECK(ui.text().measure(answers[i].label, FontFace::Bold, ui.s(c.buttonSize)).x <= c.buttons[i].w - ui.s(8));
                }

                // ---- the status bar: segments at the left and at the right, never over each other
                std::vector<shell::StatusItem> left{{"Mon niveau au nom très long", {}, true, true},
                                                    {"128 objets"},
                                                    {"3 sélectionnés"},
                                                    {"x 1 234  y 567"},
                                                    {"Zoom 125 %"},
                                                    {"Calque : Jeu"}};
                std::vector<shell::StatusItem> right{{"2 alertes", {}, false, false, [] {}, true}, {"Modifications non enregistrées"}};
                for (const float w : {ui.screenW(), ui.s(700)}) {
                    const Rect sb{0, ui.screenH() - ui.s(34), w, ui.s(34)};
                    const shell::StatusGeometry s = shell::statusGeometry(ui, sb, left, right);
                    std::vector<Rect> all;
                    for (size_t i = 0; i < s.left.size(); ++i)
                        if (!s.leftShown[i].empty()) {
                            all.push_back(s.left[i]);
                            i18n::Verbatim words(left[i].verbatim);
                            CHECK(ui.text().measure(s.leftShown[i], left[i].bold ? FontFace::Bold : FontFace::Body, ui.s(s.size)).x <= s.left[i].w + 0.5f);
                        }
                    for (size_t i = 0; i < s.right.size(); ++i)
                        if (!s.rightShown[i].empty()) all.push_back(s.right[i]);
                    CHECK(!s.leftShown[0].empty());
                    for (size_t i = 0; i < all.size(); ++i) {
                        CHECK(inside(sb, all[i]));
                        for (size_t k = i + 1; k < all.size(); ++k) CHECK(apart(all[i], all[k]));
                        for (const Rect& d : s.dividers) CHECK(apart(all[i], d));
                    }
                }
                ui.end();
            }
        }
        i18n::setLanguage(Language::French);
        app.setWindowSize(1280, 720);
        app.renderer().refreshOutputSize();
    }
    app.shutdown();
}

TEST_CASE("editor shell: the command palette's search ignores accents and capitals, the best matches first") {
    const std::vector<std::string> texts{"Enregistrer", "Annuler", "Ouvrir dans un nouvel onglet", "Réinitialiser la disposition",
                                         "Afficher la grille", "Grille"};
    CHECK(shell::CommandPalette::match(texts, "") == (std::vector<int>{0, 1, 2, 3, 4, 5}));
    CHECK(shell::CommandPalette::match(texts, "REINIT") == (std::vector<int>{3}));
    CHECK(shell::CommandPalette::match(texts, "grille") == (std::vector<int>{5, 4}));  // starting with it first
    CHECK(shell::CommandPalette::match(texts, "onglet ouvrir") == (std::vector<int>{2}));
    CHECK(shell::CommandPalette::match(texts, "zzz").empty());
}

TEST_CASE("editor shell: the layout file is never trusted, each editor reads its own part") {
    Json whole = Json::parse(R"({
        "version": 1,
        "levels": {"sizes": {"left": 380, "right": "wide", "explorer": 1e9, "split": -5, "ok": 0.5},
                   "shown": {"explorer": false, "library": "no", "map": 1}},
        "enemies": {"sizes": {"left": 200}}
    })");
    const shell::LayoutStore l = shell::LayoutStore::fromJson("levels", whole);
    CHECK(l.size("left", 340, 260, 600) == 380.0f);
    CHECK(l.size("right", 430, 300, 700) == 430.0f);      // a string: its default
    CHECK(l.size("explorer", 0.5f, 0.2f, 0.8f) == 0.5f);  // out of every range: ignored
    CHECK(l.size("split", 0.5f, 0.2f, 0.8f) == 0.2f);     // kept, clamped to its range
    CHECK(!l.shown("explorer", true));
    CHECK(l.shown("library", true) && l.shown("map", true));  // not booleans: their defaults
    CHECK(l.size("left", 340, 400, 600) == 400.0f);           // clamped
    CHECK(shell::LayoutStore::fromJson("enemies", whole).size("left", 300, 100, 500) == 200.0f);
    // Anything else than an object: the defaults.
    for (const char* bad : {"[]", "\"x\"", "{\"levels\": []}", "{\"levels\": {\"sizes\": [1, 2]}}", "null"}) {
        const shell::LayoutStore b = shell::LayoutStore::fromJson("levels", Json::parse(bad));
        CHECK(b.size("left", 340, 260, 600) == 340.0f && b.shown("explorer", true));
    }
    // Round trip; reset.
    shell::LayoutStore m("levels");
    m.setSize("left", 412);
    m.setShown("map", false);
    Json file = Json::object();
    file["levels"] = m.toJson();
    CHECK(shell::LayoutStore::fromJson("levels", file) == m);
    m.reset();
    CHECK(m.size("left", 340, 260, 600) == 340.0f && m.shown("map", true));
}

TEST_CASE("editor explorer: folder paths, the player's folders (added, renamed, removed) and their file, never trusted") {
    using namespace explorer;
    CHECK(validFolderPath("Mondes") && validFolderPath("Mondes/Glace") && validFolderPath("Été 2026"));
    CHECK(!validFolderPath("") && !validFolderPath("/a") && !validFolderPath("a/") && !validFolderPath("a//b"));
    CHECK(!validFolderPath("..") && !validFolderPath("a/../b") && !validFolderPath(" a") && !validFolderPath("a\tb"));
    CHECK(!validFolderPath(std::string(61, 'x')) && validFolderPath(std::string(60, 'x')));
    CHECK(!validFolderPath("1/2/3/4/5/6/7") && validFolderPath("1/2/3/4/5/6"));
    CHECK(!validFolderPath("bad\xC3"));
    CHECK(parentOf("A/B/C") == "A/B" && parentOf("A") == "" && leafOf("A/B") == "B" && leafOf("A") == "A");
    CHECK(within("A/B", "A") && within("A", "A") && !within("AB", "A") && within("A", ""));

    Store s;
    CHECK(s.addFolder("mine", "Mondes/Glace/Grottes"));  // its parents too
    CHECK(s.folders("mine") == (std::vector<std::string>{"Mondes", "Mondes/Glace", "Mondes/Glace/Grottes"}));
    CHECK(!s.addFolder("mine", "a/../b") && s.folders("other").empty());
    CHECK(s.setFolder("mine", "mine:lvl1", "Mondes/Glace") && s.setFolder("mine", "mine:lvl2", "Mondes/Glace/Grottes"));
    CHECK(!s.setFolder("mine", "mine:lvl3", "Absent"));
    CHECK(s.folderOf("mine", "mine:lvl1") == "Mondes/Glace" && s.folderOf("mine", "mine:lvl3") == "");
    CHECK(s.freeName("mine", "Mondes", "Glace") == "Glace 2" && s.freeName("mine", "", "Glace") == "Glace");
    // Renamed: its sub-folders and its items follow; a name taken next to it is refused.
    s.addFolder("mine", "Mondes/Feu");
    CHECK(!s.renameFolder("mine", "Mondes/Glace", "Feu"));
    CHECK(!s.renameFolder("mine", "Mondes/Glace", "a/b"));
    std::string renamed;
    CHECK(s.renameFolder("mine", "Mondes/Glace", "Givre", &renamed) && renamed == "Mondes/Givre");
    CHECK(s.hasFolder("mine", "Mondes/Givre/Grottes") && !s.hasFolder("mine", "Mondes/Glace"));
    CHECK(s.folderOf("mine", "mine:lvl1") == "Mondes/Givre" && s.folderOf("mine", "mine:lvl2") == "Mondes/Givre/Grottes");
    CHECK(s.itemsWithin("mine", "Mondes").size() == 2 && s.itemsWithin("mine", "Mondes/Feu").empty());
    // Removed: what it held goes one folder up (its sub-folder too).
    s.removeFolder("mine", "Mondes/Givre");
    CHECK(s.folders("mine") == (std::vector<std::string>{"Mondes", "Mondes/Feu", "Mondes/Grottes"}));
    CHECK(s.folderOf("mine", "mine:lvl1") == "Mondes" && s.folderOf("mine", "mine:lvl2") == "Mondes/Grottes");
    s.removeFolder("mine", "Mondes");
    CHECK(s.folderOf("mine", "mine:lvl1") == "" && s.folderOf("mine", "mine:lvl2") == "Grottes");
    // Recent files: the newest first, no double, bounded.
    s.touchRecent("a");
    s.touchRecent("b");
    s.touchRecent("a");
    CHECK(s.recent() == (std::vector<std::string>{"a", "b"}));
    for (int i = 0; i < 20; ++i) s.touchRecent("r" + std::to_string(i), 5);
    CHECK(s.recent().size() == 5 && s.recent().front() == "r19");
    // Round trip.
    CHECK(Store::fromJson(s.toJson()) == s);

    // Never trusted: wrong kinds, bad paths, items in folders that are not there, too many entries.
    const Json bad = Json::parse(R"({
        "folders": {"mine": ["Ok", "Ok/Sous", "../x", "", 3, "a//b", "1/2/3/4/5/6/7"], "other": "x", "third": [["A"]]},
        "items": {"mine": {"lvl1": "Ok/Sous", "lvl2": "Absent", "lvl3": 4, "": "Ok"}, "ghost": {"x": "Ok"}, "other": []},
        "recent": ["a", "a", 3, "", "b"]
    })");
    const Store t = Store::fromJson(bad);
    CHECK(t.folders("mine") == (std::vector<std::string>{"Ok", "Ok/Sous"}));
    CHECK(t.folders("other").empty() && t.folders("third").empty());
    CHECK(t.folderOf("mine", "lvl1") == "Ok/Sous" && t.folderOf("mine", "lvl2") == "" && t.folderOf("mine", "lvl3") == "");
    CHECK(t.folderOf("ghost", "x") == "");
    CHECK(t.recent() == (std::vector<std::string>{"a", "b"}));
    for (const char* wrong : {"[]", "\"x\"", "null", "{\"folders\": [\"A\"]}", "{\"recent\": {\"a\": 1}}"})
        CHECK(Store::fromJson(Json::parse(wrong)) == Store{});
    Json many = Json::object();
    many["folders"]["mine"] = Json::array();
    for (int i = 0; i < 400; ++i) many["folders"]["mine"].push_back("F" + std::to_string(i));
    CHECK(Store::fromJson(many).folders("mine").size() == 200);
}

TEST_CASE("editor explorer: the tree's rows (sections, folders before items, closed rows, the filter)") {
    using namespace explorer;
    std::vector<Section> sections(4);
    sections[0].id = "mine";
    sections[0].title = "Mes niveaux";
    sections[0].userFolders = true;
    sections[0].empty = "Aucun niveau";
    sections[1].id = "campaign";
    sections[1].title = "Campagne";
    sections[1].folderOrder = {"Sylvanox", "Glacior", "Pyralis"};
    sections[1].ordered = true;
    sections[2].id = "recent";
    sections[2].title = "Récents";
    sections[2].ordered = true;
    sections[2].empty = "Aucun fichier ouvert récemment";
    sections[3].id = "bin";
    sections[3].title = "Corbeille";
    sections[3].empty = "";  // nothing shown at all when empty
    std::vector<Item> items{item("mine", "b", "Bêta"),        item("mine", "a", "alpha"),          item("mine", "e", "Écran final"),
                            item("campaign", "p1", "Lave", "Pyralis"), item("campaign", "s2", "Forêt 2", "Sylvanox"),
                            item("campaign", "s1", "Forêt 1", "Sylvanox"), item("campaign", "g1", "Glace", "Glacior")};
    Store store;
    store.addFolder("mine", "Projets/Vieux");
    store.addFolder("mine", "Vide");
    store.setFolder("mine", "mine:e", "Projets");
    std::set<std::string> closed;
    auto isOpen = [&](const std::string& k) { return !closed.count(k); };

    CHECK(show(flatten(sections, items, store, isOpen, ""), items) ==
          (std::vector<std::string>{"[Mes niveaux 3]", "  <Projets 1>", "    <Vieux 0>", "    Écran final", "  <Vide 0>", "  alpha", "  Bêta",
                                    "[Campagne 4]", "  <Sylvanox 2>", "    Forêt 2", "    Forêt 1", "  <Glacior 1>", "    Glace", "  <Pyralis 1>",
                                    "    Lave", "[Récents 0]", "  (Aucun fichier ouvert récemment)", "[Corbeille 0]"}));
    // Closed: a section shows its header alone (its count kept), a folder its own row.
    closed = {"s:campaign", "f:mine:Projets"};
    CHECK(show(flatten(sections, items, store, isOpen, ""), items) ==
          (std::vector<std::string>{"[Mes niveaux 3]", "  <Projets 1 fermé>", "  <Vide 0>", "  alpha", "  Bêta", "[Campagne 4 fermé]", "[Récents 0]",
                                    "  (Aucun fichier ouvert récemment)", "[Corbeille 0]"}));
    // The filter: accents and capitals ignored, every word needed; only what holds a match, shown open.
    CHECK(show(flatten(sections, items, store, isOpen, "ECRAN"), items) ==
          (std::vector<std::string>{"[Mes niveaux 1]", "  <Projets 1>", "    Écran final"}));
    CHECK(show(flatten(sections, items, store, isOpen, "foret 1"), items) ==
          (std::vector<std::string>{"[Campagne 1]", "  <Sylvanox 1>", "    Forêt 1"}));
    CHECK(show(flatten(sections, items, store, isOpen, "sylvanox"), items) ==
          (std::vector<std::string>{"[Campagne 2]", "  <Sylvanox 2>", "    Forêt 2", "    Forêt 1"}));  // by its folder
    CHECK(flatten(sections, items, store, isOpen, "introuvable").empty());
    // Keys and kinds.
    closed.clear();
    const std::vector<Row> rows = flatten(sections, items, store, isOpen, "");
    CHECK(rows[0].key == "s:mine" && rows[0].user && rows[1].key == "f:mine:Projets" && rows[1].user && rows[1].verbatim);
    CHECK(rows[3].key == "i:mine:e" && rows[3].folder == "Projets" && rows[3].kind == Row::Kind::Item);
    CHECK(rows[8].key == "f:campaign:Sylvanox" && !rows[8].user);
}

TEST_CASE("editor explorer: drawn in a panel, every row in sight is a stop of the navigation inside it, apart from the others") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 1280;
    cfg.height = 720;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    {
        GameServices g(app);
        g.loadAll();
        app.pushScene(std::make_unique<Blank>());
        using namespace explorer;
        std::vector<Section> sections(2);
        sections[0].id = "mine";
        sections[0].title = "Mes niveaux";
        sections[0].userFolders = true;
        sections[1].id = "campaign";
        sections[1].title = "Campagne";
        std::vector<Item> items;
        for (int i = 0; i < 30; ++i) {
            Item it = item(i < 10 ? "mine" : "campaign", "l" + std::to_string(i), "Niveau " + std::to_string(i), i < 10 ? "" : "Sylvanox");
            it.detail = "Sylvanox · 2026-12-12 23:41";
            it.verbatim = i < 10;
            items.push_back(it);
        }
        View view("test");
        EditorShell shell;
        UIContext& ui = g.ui;
        const Rect panel{ui.s(10), ui.s(100), ui.s(330), ui.s(420)};
        for (int frame = 0; frame < 2; ++frame) {
            app.runFrames(1);
            ui.begin(app, 1.0f / 60.0f);
            shell.beginFrame(ui, {});
            view.draw(ui, shell, panel, sections, items, {});
            ui.end();
        }
        Rect field, prev;
        CHECK(ui.navigableRect("explorer.test/filter", field) && inside(panel, field));
        CHECK(ui.navigable("explorer.test/s:mine") && ui.navigable("explorer.test/i:mine:l0"));
        int seen = 0;
        bool havePrev = false;
        for (const std::string key : {"s:mine", "i:mine:l0", "i:mine:l1", "i:mine:l2", "s:campaign", "f:campaign:Sylvanox", "i:campaign:l10"}) {
            Rect rr;
            if (!ui.navigableRect("explorer.test/" + key, rr)) continue;
            if (rr.bottom() > panel.bottom()) continue;  // below the view: scrolled to when reached
            ++seen;
            CHECK(inside(panel, rr));
            CHECK(apart(rr, field));
            if (havePrev) CHECK(apart(prev, rr) && rr.y >= prev.bottom());
            prev = rr;
            havePrev = true;
        }
        CHECK(seen >= 5);
    }
    app.shutdown();
}
