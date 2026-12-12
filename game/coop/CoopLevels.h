#pragma once

// 2.63.5: the levels a team can play (docs/COOP.md § 9). A room plays one level in one version for
// everybody: a community level is found on a PC by its online id, its published version and its
// gameplay fingerprint, never by its name.
// 2.121 (docs/COOP.md § 12): EVERY level — the campaign's, planet by planet in the order the solo game
// plays them (locked as in solo, by this PC's progression: in a room, the host's), and the community
// levels installed from Cosmic Online (EXTRÊME or not) whose copy is their published version. An EXTRÊME
// level is ranked by progression (Duo / Trio of the « course à la vérification »), the others by time.
// 2.145 (docs/COOP.md § 17): ONE list to choose from — the campaign (planet by planet) then the community,
// a search over the name, the planet, the author and « EXTRÊME » (a tag, never a gate), and a choice kept
// by a key that never shifts when the list is read again (coopLevelKey), never by its row.

#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Paths.h"

namespace cosmic {

class ContentDatabase;
class Progression;

/// A level a team may play, as the co-op lobby offers it.
struct CoopLevel {
    std::string id;  // the level on this PC
    std::string name, planet, planetId, author;
    std::vector<std::string> bosses;
    bool community = false;
    /// 2.121: an EXTRÊME level (one life): its Duo / Trio boards are by progression, the others' by time.
    bool extreme = false;
    std::string communityId;  // community: its Cosmic Online id
    int version = 0;          // community: its published version
    std::string hash;         // community: its gameplay fingerprint (the published one)
    fs::path package;         // community: its package kept on this PC ("" : none)
};

/// The package downloaded for a community level's version (NIVEAUX EN LIGNE, the lobby).
fs::path communityPackagePath(const fs::path& downloads, const std::string& communityId, int version);

/// The campaign's levels (2.121: all of them, planet by planet in the order of play, each planet's in its
/// order; EXTRÊME or not), then the community levels installed from Cosmic Online (`installs`: local id →
/// {id, version, level_hash, title}) whose copy is the published version (its fingerprint is the published
/// `level_hash`), by name. Parses every level file: called off the main thread.
std::vector<CoopLevel> findCoopLevels(const ContentDatabase& content, const Json& installs, const fs::path& downloads);

/// The community level of a room on this PC: the same online id, the same version and the
/// same fingerprint; nullptr otherwise (another version would not play the same run).
const CoopLevel* findRoomLevel(const std::vector<CoopLevel>& levels, const std::string& communityId, int version, const std::string& hash);

/// 2.121: why a level is locked for this PC's player, as the solo game locks it ("" : open): its planet not
/// open yet, or the level before it on its planet not finished. A community level is never locked.
std::string coopLockReason(const CoopLevel& level, const Progression& progression, const ContentDatabase& content);

/// 2.145 (docs/COOP.md § 17): a level's key, the same however often the list is read again (a level installed, the
/// content reloaded): « campaign:<id> », or « community:<online id>:<version> ». The picker's lines are named by it (the
/// focus never jumps to another level), and the lobby remembers the last level chosen by it (Progression::coopLevel).
std::string coopLevelKey(const CoopLevel& level);

/// 2.145: the level of `key` (coopLevelKey) in `levels`, -1 if none. Also found: another version of the same community
/// level (its newest here: the level was updated since), and a level by its id on this PC (« Jouer en coop » of NIVEAUX
/// EN LIGNE, the game just played).
int findCoopLevel(const std::vector<CoopLevel>& levels, const std::string& key);

/// 2.145: lower case, without accents (é → e, œ → oe…): what the picker's search compares.
std::string coopSearchFold(const std::string& text);
/// 2.145: whether `query` (folded, words in any order) is in the level's name, its planet, its author, its source
/// (« Campagne », « Communauté ») or EXTRÊME — as written and as shown in the language in use. An empty query: every level.
bool coopLevelMatches(const CoopLevel& level, const std::string& query);

/// 2.121: a line of the lobby's level picker. 2.145: one list for every source — « Campagne » with a heading per planet
/// in the order of play, then « Communauté » —, EXTRÊME a tag of its line (never a list of its own).
struct CoopPickRow {
    enum class Kind { Group, Planet, Level, Note };
    Kind kind = Kind::Level;
    bool heading = false;  // a group's or a planet's heading
    std::string title;  // the group's (« Campagne », « Communauté »), the planet's name, the level's name, the note
    std::string sub;     // a level: its version (community), its mode (EXTRÊME or by time), why it is locked
    std::string author;  // a community level: its author (a player's name: never translated)
    std::string key;     // a level: coopLevelKey
    int level = -1;      // index in the list of levels
    bool locked = false;
    bool extreme = false;
};

/// 2.145: the picker's lines for `query` (coopLevelMatches; empty: every level): the campaign's levels under « Campagne »,
/// a heading per planet, then the community's under « Communauté » (by name), each locked level with its reason
/// (`lockOf(level)`, "" : open). A group without a level to show is left out; without any community level installed
/// (and no search), « Communauté » holds a note saying where they come from.
template <class LockOf>
std::vector<CoopPickRow> coopPickRows(const std::vector<CoopLevel>& levels, const std::string& query, LockOf lockOf);

/// 2.121: the first open level of a source (-1 if none), and how many levels it has (locked ones too).
template <class LockOf>
int firstOpenCoopLevel(const std::vector<CoopLevel>& levels, bool community, LockOf lockOf) {
    for (size_t i = 0; i < levels.size(); ++i)
        if (levels[i].community == community && lockOf(levels[i]).empty()) return static_cast<int>(i);
    return -1;
}

/// 2.121: « EXTRÊME · progression » or « au temps »: how a level's Duo / Trio boards rank a team.
const char* coopModeLabel(bool extreme);

/// 2.145: what the picker says when no community level is installed.
constexpr const char* kCoopNoCommunity = "Aucun niveau de la communauté installé : dans NIVEAUX EN LIGNE, « Jouer en coop… » sur un niveau l'ajoute ici.";

// ------------------------------------------------------------------ implementation of the templates

template <class LockOf>
std::vector<CoopPickRow> coopPickRows(const std::vector<CoopLevel>& levels, const std::string& query, LockOf lockOf) {
    std::vector<CoopPickRow> rows;
    auto group = [&rows](const char* title) {
        CoopPickRow g;
        g.kind = CoopPickRow::Kind::Group;
        g.heading = true;
        g.title = title;
        rows.push_back(std::move(g));
    };
    for (const bool community : {false, true}) {
        std::string planet;
        bool first = true;
        for (size_t i = 0; i < levels.size(); ++i) {
            const CoopLevel& l = levels[i];
            if (l.community != community || !coopLevelMatches(l, query)) continue;
            if (first) group(community ? "Communauté" : "Campagne");
            if (!community && (first || l.planetId != planet)) {
                CoopPickRow h;
                h.kind = CoopPickRow::Kind::Planet;
                h.heading = true;
                h.title = l.planet.empty() ? l.planetId : l.planet;
                rows.push_back(std::move(h));
                planet = l.planetId;
            }
            first = false;
            CoopPickRow r;
            r.level = static_cast<int>(i);
            r.key = coopLevelKey(l);
            r.title = l.name;
            r.extreme = l.extreme;
            const std::string why = lockOf(l);
            r.locked = !why.empty();
            if (community) {
                r.author = l.author;
                r.sub = "version " + std::to_string(l.version) + " · " + coopModeLabel(l.extreme);
            } else {
                r.sub = coopModeLabel(l.extreme);
            }
            if (r.locked) r.sub += " · " + why;
            rows.push_back(std::move(r));
        }
        if (community && first && query.empty()) {
            group("Communauté");
            CoopPickRow n;
            n.kind = CoopPickRow::Kind::Note;
            n.title = kCoopNoCommunity;
            rows.push_back(std::move(n));
        }
    }
    return rows;
}

}  // namespace cosmic
