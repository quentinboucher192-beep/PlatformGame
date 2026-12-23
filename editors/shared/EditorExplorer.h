#pragma once

// The editors' explorer (docs/EDITORS.md « Explorateur »): a tree of sections (« Mes niveaux », « Campagne »…), folders
// and items (the files an editor opens), with a filter box (accents and capitals ignored), each folder's open state kept
// (<user>/editor/folders.json, like the library's folders), a selection, and every action of a small file manager:
// double click / Entrée / A opens, a right click / the Menu key / Maj+F10 / the gamepad's Y opens the item's context menu
// (built by the editor, with the helpers below), F2 renames in place, Suppr deletes (the editor's « Supprimer… »), items
// are dragged onto folders with the mouse or moved with « Déplacer vers… » (keyboard, gamepad).
//
// The player's folders are VIRTUAL: a small file, <user>/editor/explorer.json ({"version": 1, "<scope>": {"folders":
// {"<section>": ["A", "A/B"]}, "items": {"<section>": {"<item id>": "A/B"}}, "recent": ["<ref>", …]}}), never trusted when read back
// (a value of the wrong kind, an invalid or too deep path, too many entries: ignored; an item whose folder is not
// there is at the root), written off the main thread. No file ever moves on the disk because of a folder.
//
// The tree is flattened by a pure function (flatten: tests/test_editor_shell.cpp).

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "editors/shared/EditorShell.h"
#include "engine/core/Json.h"
#include "engine/core/Math.h"
#include "engine/core/Paths.h"
#include "engine/rendering/Texture.h"

namespace cosmic {

class UIContext;
class EditorShell;

namespace explorer {

struct Section {
    std::string id;     // "mine"
    std::string title;  // « Mes niveaux » (French, translated when drawn)
    bool userFolders = false;              // the player's folders (Store); its items are moved between them
    bool ordered = false;                  // its items in the order given (Récents, Campagne), not alphabetical
    std::vector<std::string> folderOrder;  // its fixed folders (without user folders): this order first
    std::string empty;                     // shown under it when it holds nothing ("" : not shown at all then)
    bool startOpen = true;                 // open until the player closes it (Corbeille: closed)
    bool foldersStartOpen = true;          // its folders too (Campagne's planets: closed)
    bool verbatimFolders = false;          // its fixed folders are the player's own words (packages' names)
};

struct Item {
    std::string id;       // unique in the explorer ("mine:lvl_1", "recent:lvl_1")
    std::string ref;      // what it stands for, for the editor (a level's id, a file in the bin)
    std::string section;
    std::string folder;   // a fixed folder ("Sylvanox", "A/B"; "" : the section's root); with user folders: the Store's
    std::string name;
    std::string detail;   // its second line (planet, modified date…), as shown: the editor translates its parts
    std::string search;   // more words the filter finds it by (its id…)
    bool verbatim = false;   // its name is the player's own words (never translated)
    bool readOnly = false;   // never renamed nor moved
    bool marked = false;     // open in a tab: a dot at its right
    Color accent{};          // its glyph's colour (no thumbnail)
};

struct Row {
    enum class Kind { Section, Folder, Item, Empty };
    Kind kind = Kind::Item;
    int depth = 0;
    std::string key;      // "s:<section>", "f:<section>:<path>", "i:<item id>", "e:<section>"
    std::string section;
    std::string folder;   // a folder: its path; an item: its folder's path ("" : the root)
    std::string label;    // a section: its title; a folder: its last name; an empty row: the section's text
    int count = 0;        // a section or a folder: the items under it (those the filter keeps)
    bool open = true;
    bool user = false;    // a folder of the player's (renamed, deleted, a drop target); a section: it has such folders
    bool verbatim = false;  // a folder: its name is the player's own words
    int item = -1;        // an item: its index
};

/// A folder's path: names joined by '/', each 1 to 60 bytes, no control character, not « . » nor « .. », at most 6
/// deep, 300 bytes in all.
bool validFolderPath(const std::string& path);
/// "A/B" → "A"; "A" → "".
std::string parentOf(const std::string& path);
/// "A/B" → "B".
std::string leafOf(const std::string& path);
/// Whether `path` is `folder` or inside it.
bool within(const std::string& path, const std::string& folder);

/// The player's folders of one editor (the `scope` of explorer.json), each item's folder, and the recent files.
class Store {
public:
    /// The folders of `section`, sorted (a folder's parents are always there).
    const std::vector<std::string>& folders(const std::string& section) const;
    bool hasFolder(const std::string& section, const std::string& path) const;
    /// Adds the folder (and its parents). False when the path is invalid or too many folders exist.
    bool addFolder(const std::string& section, const std::string& path);
    /// Renames the folder `path` (its parent kept) to `name`: its sub-folders and items follow. False when the name is
    /// invalid or taken. `renamed`: the new path.
    bool renameFolder(const std::string& section, const std::string& path, const std::string& name, std::string* renamed = nullptr);
    /// Removes the folder: its items and sub-folders go to its parent (a sub-folder whose name is taken there merges).
    void removeFolder(const std::string& section, const std::string& path);
    /// The items directly or deeply in the folder (ids).
    std::vector<std::string> itemsWithin(const std::string& section, const std::string& path) const;
    /// « Nouveau dossier », « Nouveau dossier 2 »… : a name free under `parent`.
    std::string freeName(const std::string& section, const std::string& parent, const std::string& base) const;
    /// An item's folder ("" : the root, also when its folder is not one of `section`'s).
    std::string folderOf(const std::string& section, const std::string& itemId) const;
    /// Puts the item in the folder ("" : the root). False when that folder does not exist.
    bool setFolder(const std::string& section, const std::string& itemId, const std::string& path);
    void forget(const std::string& section, const std::string& itemId);
    /// The refs last opened, the newest first.
    const std::vector<std::string>& recent() const { return recent_; }
    void touchRecent(const std::string& ref, size_t keep = 12);
    void forgetRecent(const std::string& ref);

    Json toJson() const;
    /// Never trusted: anything else than the shape above is ignored.
    static Store fromJson(const Json& j);
    static fs::path file();
    /// The part `scope` of file() (absent, unreadable: empty).
    static Store load(const std::string& scope);
    /// Writes the part `scope` of file(), the other parts kept, off the main thread.
    void save(const std::string& scope) const;
    bool operator==(const Store& o) const { return folders_ == o.folders_ && items_ == o.items_ && recent_ == o.recent_; }

private:
    std::map<std::string, std::vector<std::string>> folders_;            // section → its folders, sorted
    std::map<std::string, std::map<std::string, std::string>> items_;    // section → item → folder
    std::vector<std::string> recent_;
};

/// The rows of the tree: each section (its header, then, when it is open, its folders — each followed by what it holds
/// when it is open — then its items), the folders before the items at each level. While `filter` is typed (every word
/// found in an item's name as shown, its French name, its detail, its search words or its folder; accents and capitals
/// ignored) only the items found are listed, every folder and section holding one shown open, the others hidden. A
/// section without anything shows its `empty` text (or nothing). `isOpen(key)`: a section's or a folder's state.
std::vector<Row> flatten(const std::vector<Section>& sections, const std::vector<Item>& items, const Store& store,
                         const std::function<bool(const std::string& key)>& isOpen, const std::string& filter);

/// The explorer on the screen.
class View {
public:
    explicit View(std::string scope = "levels") : scope_(std::move(scope)) {}

    struct Callbacks {
        std::function<void(const Item&, bool newTab)> open;  // double click, Entrée, A
        std::function<void(const Item*)> selected;           // the selection changed (nullptr: a folder, nothing)
        /// The context menu of a row (an item: `item` set). The helpers below give the explorer's own commands.
        std::function<void(const Row& row, const Item* item, std::vector<shell::MenuItem>& menu)> menu;
        /// F2 / « Renommer » on an item: its new name; false when refused.
        std::function<bool(const Item& item, const std::string& name)> rename;
        /// The small picture of an item, asked only for the rows in sight (nullptr: its glyph).
        std::function<TexturePtr(const Item& item)> thumbnail;
        /// The same for a picture that is a part of its texture (an animation's first frame on its sheet): `src` set to
        /// that part. Asked first when given; nullptr: `thumbnail`, then the glyph.
        std::function<TexturePtr(const Item& item, Rect& src)> thumbnailPart;
        /// A short message for the player (a name refused…), French.
        std::function<void(const std::string& message)> notify;
    };

    /// The filter box and the tree in `r`.
    void draw(UIContext& ui, EditorShell& shell, const Rect& r, const std::vector<Section>& sections, const std::vector<Item>& items,
              const Callbacks& cb);

    Store& store() { return store_; }
    const Store& store() const { return store_; }
    /// Reads the Store and the folders' state (once, when the editor opens).
    void load();
    void save() const { store_.save(scope_); }
    const std::string& scope() const { return scope_; }

    const std::string& selectedKey() const { return selected_; }
    /// The item selected among `items` (nullptr: none, or a folder).
    const Item* selectedItem(const std::vector<Item>& items) const;
    void select(const std::string& rowKey) { selected_ = rowKey; }
    /// Shows that item: its section and folders opened, selected, the list scrolled to it.
    void reveal(const std::string& itemId, const std::vector<Item>& items);
    /// Ctrl+O: the filter box is edited at the next frame (`edit` false, from a gamepad that cannot type: it only takes
    /// the focus, the tree's rows are one step below).
    void focusFilter(bool edit = true) {
        focusFilter_ = true;
        focusFilterEdit_ = edit;
    }
    /// The explorer has the keyboard (its row has the focus and the last click was in it): Suppr, F2 are its own.
    bool ownsKeys() const { return keysActive_ && focusInside_; }
    /// The editor's view keeps W/A/S/D (ZQSD) for itself: here they neither walk the tree nor fold it — the arrows do.
    bool arrowsOnly = false;

    // ---- the explorer's own commands, for the editor's context menus
    shell::MenuItem newFolderCommand(const std::string& section, const std::string& parent);
    shell::MenuItem renameCommand(const std::string& rowKey, bool enabled = true);
    /// « Déplacer vers… »: a second menu lists the section's folders.
    shell::MenuItem moveToCommand(EditorShell& shell, const Item& item);
    /// A user folder's « Nouveau dossier », « Renommer », « Supprimer le dossier… ».
    std::vector<shell::MenuItem> folderCommands(EditorShell& shell, const Row& row);
    /// Renames the row in place (a user folder, an item that can be).
    void startRename(const std::string& rowKey);
    /// Removes a user folder, asked first when it holds anything (its items go to its parent).
    void deleteFolder(EditorShell& shell, const std::string& section, const std::string& path);
    /// A section's or a folder's open state (with the section's start state).
    bool isOpen(const std::string& key) const;
    void setOpen(const std::string& key, bool open);

    std::string filter;

private:
    void openMenu(EditorShell& shell, const Row& row, const Item* item, Vec2 at, bool keyboard, const Callbacks& cb);
    /// « Déplacer vers… »: the folders under `folder` (a page of them), each a choice or a way further down.
    void browseMove(EditorShell& shell, const std::string& section, const std::string& itemId, const std::string& folder, size_t page);
    bool startState(const std::string& key) const;
    std::string list() const { return "explorer." + scope_; }
    void notify(const std::string& m) const {
        if (notify_) notify_(m);
    }
    std::string scope_;
    Store store_;
    std::string selected_;
    std::map<std::string, bool> startOpen_;  // section → its start state; "f:" + section → its folders'
    std::string renameKey_, renameText_;
    bool renameStart_ = false;
    bool focusFilter_ = false, focusFilterEdit_ = true;
    bool keysActive_ = false, focusInside_ = false;
    std::string revealKey_;
    // Drag and drop (mouse): the item pressed, then dragged once it moved far enough.
    std::string dragItem_;
    Vec2 dragFrom_;
    bool dragging_ = false;
    std::string dropSection_, dropFolder_;
    bool dropValid_ = false;
    // Double click
    std::string lastClick_;
    float lastClickTime_ = -10.0f;
    Vec2 menuAt_;
    UIContext* ui_ = nullptr;  // the last frame's (the commands' second menus)
    std::function<void(const std::string&)> notify_;
    std::map<std::string, std::string> titles_;  // section → its title
    std::string lastNotified_;
    bool dropPrev_ = false;
};

}  // namespace explorer
}  // namespace cosmic
