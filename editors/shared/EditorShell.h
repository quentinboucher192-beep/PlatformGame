#pragma once

// The editors' shell (docs/EDITORS.md « Interface des éditeurs »): what makes the level editor and the entity editor
// look like a small desktop program, shared by both.
//
//   shell::MenuBar         Fichier, Édition, Affichage… : the titles in a bar, the open menu's drop-down (labels, the
//                          real shortcut at the right, greyed items, check marks, separators). Mouse; keyboard (F10 or
//                          Alt alone opens, arrows, Entrée, Échap); gamepad (the titles are stops of the navigation,
//                          A opens, the D-pad moves, B closes).
//   shell::ContextMenu     the same drop-down at a point (right click, Menu key, Maj+F10, the gamepad's Y).
//   shell::ConfirmBox      a question and its buttons (« Enregistrer », « Ne pas enregistrer », « Annuler »…).
//   shell::DocTabs         document tabs: name (shortened to fit), « ● » when unsaved, « × » closes, middle click closes,
//                          Ctrl+Tab / Ctrl+Maj+Tab, Ctrl+W, arrows when they overflow.
//   shell::CommandPalette  Ctrl+Maj+P: every menu command and the editor's own entries (files…) found by name.
//   shell::LayoutStore     the panels' sizes and which are shown, per editor (<user>/editor/layout.json, never trusted,
//                          written off the main thread).
//   EditorShell::splitter  a handle between two panels, dragged (or moved with the arrows once focused).
//   shell::statusBar       measured segments at the left and at the right of a bar, never over each other.
//
// Each piece is immediate-mode like UIContext. An editor builds its menus every frame (shell::Menu: items whose action
// calls the editor's existing functions) and, each frame:
//
//     shell_.beginFrame(ui, menus);                 // F10 / Alt, Ctrl+Maj+P, the gamepad's Y
//     ui.inputEnabled = !shell_.overlayOpen() && …;  // an open menu takes the input
//     shell_.menuBar.draw(ui, bar, x, menus);       // … the editor's panels …
//     ui.inputEnabled = …;
//     shell_.drawOverlays(ui, menus, paletteFiles); // last, over everything
//
// The geometry of every piece is a pure function of UIContext's measures (tests/test_editor_shell.cpp: nothing overlaps,
// every label fits its box at 1280 × 720 and 1920 × 1080, in French and in English).

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Math.h"
#include "engine/core/Paths.h"
#include "engine/rendering/Text.h"

namespace cosmic {

class UIContext;

namespace shell {

// ------------------------------------------------------------------ menus

/// One entry of a menu (or of a context menu).
struct MenuItem {
    std::string id;        // stable inside its menu ("save"); a separator needs none
    std::string label;     // French, translated when drawn (or the player's words: `verbatim`)
    std::string shortcut;  // the real shortcut, shown at the right ("Ctrl+S"); "" none
    std::function<void()> action;
    bool enabled = true;
    bool checkable = false;  // a check mark column: `checked` drawn as ✓
    bool checked = false;
    bool danger = false;
    bool separator = false;  // a line between groups, nothing else
    bool verbatim = false;   // the label is the player's own words (a level's name): never translated
};
MenuItem command(std::string id, std::string label, std::string shortcut, std::function<void()> action, bool enabled = true);
MenuItem toggle(std::string id, std::string label, std::string shortcut, bool checked, std::function<void()> action, bool enabled = true);
MenuItem separator();

struct Menu {
    std::string id;     // "file"
    std::string title;  // "Fichier"
    std::vector<MenuItem> items;
};

/// A drop-down's geometry: its panel at `anchor` (its top-left corner), kept inside the screen (moved left, or above
/// `flipAbove` — the point a context menu was opened at — when it would leave it). Labels at the left after the check
/// column, shortcuts right-aligned, at least `gap` apart; a screen too narrow shortens the labels with « … ».
struct MenuGeometry {
    Rect box;
    std::vector<Rect> rows;           // one per item (a separator: its thin band)
    std::vector<Rect> labelBoxes;     // the label of each item as drawn (empty for a separator)
    std::vector<Rect> shortcutBoxes;  // its shortcut as drawn (w = 0 when none)
    std::vector<std::string> labels;  // as drawn (shortened with « … » when needed)
    float labelSize = 16.0f, shortcutSize = 15.0f;
    Rect check(size_t i) const;       // where the check mark of item i goes
};
MenuGeometry menuGeometry(UIContext& ui, Vec2 anchor, const std::vector<MenuItem>& items, float minWidth = 0.0f, float flipAbove = -1.0f);

/// The menu bar's titles from `x` in the bar `r`, one after another, measured (`room`: the right edge they must stay
/// left of; titles that would pass it get smaller letters, then « … »).
struct MenuBarGeometry {
    std::vector<Rect> titles;
    std::vector<std::string> shown;
    float size = 16.0f;
    float right = 0.0f;  // the right edge of the last title
};
MenuBarGeometry menuBarGeometry(UIContext& ui, const Rect& r, float x, const std::vector<Menu>& menus, float room = -1.0f);

class MenuBar {
public:
    /// The titles in the bar (a stop of the navigation each: A / Entrée opens). Returns the right edge they use.
    float draw(UIContext& ui, const Rect& r, float x, const std::vector<Menu>& menus, float room = -1.0f);
    bool isOpen() const { return open_ >= 0; }
    int openIndex() const { return open_; }
    /// Opens menu `i` (`keyboard`: its first enabled item takes the focus).
    void openMenu(int i, bool keyboard);
    void close() { open_ = -1; }
    /// Last, over everything: the open menu's drop-down. Up / Down move, Left / Right go to the next menu, Entrée / A
    /// choose, Échap / B close; the mouse moves from title to title while one is open. The chosen item's action runs
    /// once the menu is closed.
    void drawDropdown(UIContext& ui, const std::vector<Menu>& menus);
    /// F10 or Alt pressed and released alone: the first menu opens (closes when open). Called by EditorShell.
    void handleKeys(UIContext& ui, const std::vector<Menu>& menus);

private:
    int open_ = -1;
    bool focusFirst_ = false;
    bool altDown_ = false, altClean_ = false;
    int openedFrame_ = 0;
    std::vector<Rect> titles_;  // drawn last frame
    Rect bar_;
};

class ContextMenu {
public:
    /// Opens at the point `at` (a right click: the mouse; a key or the gamepad: the row's corner) with `items`.
    void open(Vec2 at, std::vector<MenuItem> items, bool keyboard);
    bool isOpen() const { return open_; }
    void close() { open_ = false; }
    /// Last, over everything. The chosen item's action runs once the menu is closed (it may open another one).
    void draw(UIContext& ui);
    const std::vector<MenuItem>& items() const { return items_; }

private:
    std::vector<MenuItem> items_;
    Vec2 at_;
    bool open_ = false, focusFirst_ = false, justOpened_ = false;
};

// ---------------------------------------------------------- confirmation

struct ConfirmButton {
    std::string label;
    std::function<void()> action;  // empty: just closes
    bool primary = false, danger = false;
    bool cancel = false;  // what Échap / B does
};
/// The box's geometry: its title and text (wrapped to its width), its buttons in a row at the bottom right (measured;
/// they never overlap and never leave the box).
struct ConfirmGeometry {
    Rect box, title, text;
    std::string titleShown;  // shortened with « … » when even smaller letters do not fit
    std::vector<Rect> buttons;
    float titleSize = 24.0f, textSize = 18.0f, buttonSize = 18.0f;
};
/// `verbatim`: the title and the text are already in the player's language (translated parts around a level's name).
ConfirmGeometry confirmGeometry(UIContext& ui, const std::string& title, const std::string& text, const std::vector<ConfirmButton>& buttons,
                                bool verbatim = false);

class ConfirmBox {
public:
    void open(std::string title, std::string text, std::vector<ConfirmButton> buttons, bool verbatim = false);
    bool isOpen() const { return open_; }
    void close() { open_ = false; }
    void draw(UIContext& ui);

private:
    std::string title_, text_;
    std::vector<ConfirmButton> buttons_;
    bool open_ = false, focus_ = false, verbatim_ = false;
};

// --------------------------------------------------------------- tabs

struct DocTab {
    std::string title;
    bool dirty = false;     // « ● »: changes not saved
    bool readOnly = false;  // drawn dimmer (campaign, imported)
    bool verbatim = false;  // the player's own name for it
};
/// The tabs in `r` from tab `first`: each as wide as its name needs (between a minimum and a maximum, the name
/// shortened with « … » past it), its « ● » and its « × » inside it. When they do not all fit, « ‹ » and « › » at the
/// right end scroll them and only whole tabs are shown.
struct TabsGeometry {
    std::vector<Rect> tabs, closes, dots;  // per tab (empty rects for the tabs not shown)
    std::vector<std::string> shown;        // names as drawn
    std::vector<Rect> nameBoxes;
    Rect prev, next;                       // the scroll arrows (empty when everything fits)
    bool overflow = false;
    int first = 0, last = -1;              // the tabs shown, inclusive
    float size = 15.0f;
};
TabsGeometry tabsGeometry(UIContext& ui, const Rect& r, const std::vector<DocTab>& tabs, int first);

class DocTabs {
public:
    struct Result {
        int activate = -1;  // a tab clicked (or reached by Ctrl+Tab)
        int close = -1;     // its « × », a middle click, Ctrl+W
    };
    /// Draws the tabs and handles the mouse (and A / Entrée on a tab or its « × »). The active tab is kept in sight.
    Result draw(UIContext& ui, const Rect& r, const std::vector<DocTab>& tabs, int active);
    /// Ctrl+Tab, Ctrl+Maj+Tab, Ctrl+W (none while a text is typed).
    static Result keys(UIContext& ui, int count, int active);

private:
    int first_ = 0;
};

// ------------------------------------------------------------ palette

struct PaletteEntry {
    std::string label;     // French (or the player's words: `verbatim`)
    std::string detail;    // where it comes from (« Fichier », « Mes niveaux »)
    std::string shortcut;
    std::function<void()> action;
    bool enabled = true;
    bool verbatim = false;
};

class CommandPalette {
public:
    /// `typing`: the search field is edited at once (keyboard, mouse); from the gamepad the list is reached first.
    void open(UIContext& ui, bool typing);
    bool isOpen() const { return open_; }
    void close() { open_ = false; }
    void draw(UIContext& ui, const std::vector<Menu>& menus, const std::vector<PaletteEntry>& extra);
    /// The entries whose text holds every word of `query` (accents and capitals ignored), best first: those that
    /// start with it, then the others, each group in its order. Pure (tests).
    static std::vector<int> match(const std::vector<std::string>& texts, const std::string& query);

private:
    std::string query_;
    int selected_ = 0;
    bool open_ = false, typing_ = false, startTyping_ = false, focusList_ = false;
};

// ------------------------------------------------------------- layout

/// The panels of one editor: their sizes (UI units, before the screen's scale) and which are shown, kept in
/// <user>/editor/layout.json ({"version": 1, "<editor>": {"sizes": {…}, "shown": {…}}}) next to the other editors'.
/// Never trusted: a value of the wrong kind, out of its range or not finite is ignored (its default is used).
class LayoutStore {
public:
    explicit LayoutStore(std::string editor = {}) : editor_(std::move(editor)) {}
    /// The size `key` (its default when none was kept), clamped to [minV, maxV].
    float size(const std::string& key, float def, float minV, float maxV) const;
    void setSize(const std::string& key, float v);
    bool shown(const std::string& key, bool def = true) const;
    void setShown(const std::string& key, bool on);
    /// « Réinitialiser la disposition »: every size and panel back to its default.
    void reset();
    /// This editor's part, read from `whole` (the file's content).
    static LayoutStore fromJson(const std::string& editor, const Json& whole);
    /// This editor's part.
    Json toJson() const;
    /// Read from <user>/editor/layout.json (absent or unreadable: the defaults).
    void load();
    /// Written when something changed (each frame is fine: only once the mouse is released, off the main thread),
    /// keeping the other editors' parts.
    void saveIfChanged(UIContext& ui);
    static fs::path file();
    bool operator==(const LayoutStore& o) const { return sizes_ == o.sizes_ && shown_ == o.shown_; }

private:
    std::string editor_;
    std::map<std::string, float> sizes_;
    std::map<std::string, bool> shown_;
    bool changed_ = false;
};

// ------------------------------------------------------------- status

struct StatusItem {
    std::string text;
    Color color{};           // {} : the theme's dim text
    bool bold = false;
    bool verbatim = false;   // the player's own words
    std::function<void()> onClick;  // a small button (a stop of the navigation) instead of a text
    bool danger = false;     // its button in red
};
/// The segments of a status bar: those at the right from the right edge leftwards, whole; those at the left from the
/// left edge, the last one that does not fit shortened with « … » (the ones after it left out). A thin line between
/// two segments. Nothing overlaps.
struct StatusGeometry {
    std::vector<Rect> left, right;
    std::vector<std::string> leftShown, rightShown;  // "" : not shown
    std::vector<Rect> dividers;
    float size = 15.0f;
};
StatusGeometry statusGeometry(UIContext& ui, const Rect& r, const std::vector<StatusItem>& left, const std::vector<StatusItem>& right,
                              float size = 15.0f);
void statusBar(UIContext& ui, const Rect& r, const std::vector<StatusItem>& left, const std::vector<StatusItem>& right, float size = 15.0f);

}  // namespace shell

/// The pieces above, together, for one editor.
class EditorShell {
public:
    shell::MenuBar menuBar;
    shell::ContextMenu context;
    shell::ConfirmBox confirm;
    shell::CommandPalette palette;

    /// Once a frame, before anything is drawn: F10 / Alt (the menu bar), Ctrl+Maj+P (the palette), the gamepad's Y and
    /// the keyboard's context-menu keys (read by contextKeyPressed()).
    void beginFrame(UIContext& ui, const std::vector<shell::Menu>& menus);
    /// A menu, the palette or a question is open: the panels under it take no input (UIContext::inputEnabled).
    bool overlayOpen() const { return menuBar.isOpen() || context.isOpen() || confirm.isOpen() || palette.isOpen(); }
    /// Last, over everything else.
    void drawOverlays(UIContext& ui, const std::vector<shell::Menu>& menus, const std::vector<shell::PaletteEntry>& extra = {});
    /// The Menu key, Maj+F10 or the gamepad's Y (north) pressed this frame: the focused row's context menu.
    bool contextKeyPressed() const { return contextKey_; }
    /// A handle between two panels in `r` (`vertical`: a vertical bar dragged left / right). `value` (UI units) grows
    /// with the pointer's move times `sign`; clamped to [minV, maxV]. A stop of the navigation: once focused, the
    /// arrows move it. Returns true when the value changed.
    bool splitter(UIContext& ui, const std::string& name, const Rect& r, bool vertical, float& value, float minV, float maxV, float sign = 1.0f);

private:
    bool contextKey_ = false, padNorth_ = false;
    std::string dragging_;
    float dragFrom_ = 0.0f, dragValue_ = 0.0f;
};

}  // namespace cosmic
