#pragma once

// Folders by category in the long lists of the editors (docs/EDITORS.md « Dossiers ») : ADMINISTRATION › Ennemis,
// the enemy editor's list and the level editor's BIBLIOTHÈQUE (its enemies, its decor by world, the « Jeu » objects by
// kind, its favourites by category). Each element is filed in a folder (an enemy's family or « Boss », a decor's world…),
// each folder shown as a header row — its chevron (▸ closed, ▾ open), its name, how many elements it holds — that a
// click, Entrée or the gamepad's A opens or closes (a stop of the keyboard / gamepad navigation, like the rows).
//
// Which folders are closed is kept on this computer between sessions (<user>/editor/folders.json, next to the library's
// favourites), per list, and never trusted (a file that is not what it should be: every folder open). Every folder is
// open by default. While a search is typed every folder holding a match is shown open (a search never hides a match);
// an empty folder is not shown. Display only: nothing of a level, a run or the server depends on it.
//
// The grouping is pure (arrange: tests/test_folder_list.cpp); the header row is measured (headerLayout: its name
// shortened with « … » to the room left of its count, never over it).

#include <functional>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Math.h"
#include "engine/core/Paths.h"

namespace cosmic {

class UIContext;
struct EnemyDefinition;

namespace folders {

/// One element of a list to file.
struct Entry {
    std::string folder;  // its folder (French: translated when drawn)
    std::string name;    // what it is sorted by inside its folder (its name as shown)
    int index = -1;      // the caller's own index
};

/// One row of a list: a folder's header, or an element.
struct Row {
    bool header = false;
    std::string folder;  // a header: its folder; an element: the folder it is in
    int count = 0;       // a header: the elements of its folder (those the search keeps)
    bool open = true;    // a header: its elements follow it
    int index = -1;      // an element: the caller's index
};

/// `s` without its accents (French letters of UTF-8) nor capitals: the order inside a folder, the searches.
std::string fold(std::string_view s);

/// The rows of a list: the folders in `order` (a folder not named there comes after them, alphabetically), each
/// followed by its elements when it is open, alphabetical (accents and capitals ignored, then as written, then
/// by index). A folder with no element is not shown. `searching`: every folder shown is open, whatever `isOpen` says.
std::vector<Row> arrange(const std::vector<Entry>& entries, const std::vector<std::string>& order,
                         const std::function<bool(const std::string&)>& isOpen, bool searching);

/// The height of `rows` in a scrolled list (a header `headerH`, an element `itemH`, `gap` after each row).
float contentHeight(const std::vector<Row>& rows, float headerH, float itemH, float gap);

/// The folders closed in each list (every other folder is open).
class State {
public:
    bool isOpen(const std::string& list, const std::string& folder) const;
    void setOpen(const std::string& list, const std::string& folder, bool open);
    /// {"version": 1, "closed": {"<list>": ["<folder>", …]}}.
    Json toJson() const;
    /// Never trusted: anything else than that shape is ignored (a value of the wrong kind, too long a name, too many
    /// lists or folders): what is left of it, at worst every folder open.
    static State fromJson(const Json& j);
    /// Read from `file` (absent, unreadable or not JSON: every folder open).
    static State load(const fs::path& file);
    /// Written to `file` (through a temporary file; in the background in the game).
    bool save(const fs::path& file) const;
    bool operator==(const State& o) const { return closed_ == o.closed_; }

private:
    std::map<std::string, std::set<std::string>> closed_;
};

/// This computer's file: <user>/editor/folders.json.
fs::path stateFile();
/// The state of this computer's lists, read from stateFile() the first time (again if the user folder changed).
const State& shared();
/// Opens or closes a folder of a list, and writes stateFile() at once (in the background).
void setOpen(const std::string& list, const std::string& folder, bool open);
inline bool isOpen(const std::string& list, const std::string& folder) { return shared().isOpen(list, folder); }

/// An enemy's folder: « Boss » for a boss, else its family (Créature terrestre, Robot, …, Mini-boss). A native of
/// L'Outremonde, boss or not: « Outremonde › <its region> ».
std::string enemyFolder(const EnemyDefinition& d);
/// The order of those folders: the families in the order of the editor's « Famille », then « Boss », then
/// the regions of L'Outremonde in the order of the world.
const std::vector<std::string>& enemyFolderOrder();

/// A folder's header row, measured: its chevron at the left, its name after it, its count at the right.
struct HeaderLayout {
    Vec2 chevron;              // the centre of the chevron
    float chevronSize = 5;     // half its width (scaled)
    Rect name, count;          // the boxes of the texts (the name's as wide as drawn)
    std::string nameShown;     // the name as drawn: whole, or shortened with « … » to its room
    std::string countText;     // the count as drawn
    float nameSize = 16, countSize = 15;
};
HeaderLayout headerLayout(UIContext& ui, const Rect& r, const std::string& folder, int count, float size = 16);

struct HeaderOptions {
    bool interactive = true;  // a stop of the navigation, opened / closed (not while a search shows every folder open)
    bool visible = true;      // in its list's view (else only its stop is registered)
    float size = 16;          // its letters
};
/// Draws a folder's header in `r` and handles it (`name`: its stop). Returns true when it is activated: the caller
/// opens or closes the folder.
bool header(UIContext& ui, const std::string& name, const Rect& r, const std::string& folder, int count, bool open, const HeaderOptions& o = {});

}  // namespace folders

}  // namespace cosmic
