#pragma once

// 2.63.5: the levels a team can play (docs/COOP.md § 9). A room plays one level in one version for
// everybody: a community level is found on a PC by its online id, its published version and its
// gameplay fingerprint, never by its name.
// 2.121 (docs/COOP.md § 10): EVERY level — the campaign's, planet by planet in the order the solo game
// plays them (locked as in solo, by this PC's progression: in a room, the host's), and the community
// levels installed from Cosmic Online (EXTRÊME or not) whose copy is their published version. An EXTRÊME
// level is ranked by progression (Duo / Trio of the « course à la vérification »), the others by time.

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

/// 2.121: a line of the lobby's level picker: a planet's heading, or a level (its index in the list).
struct CoopPickRow {
    bool heading = false;
    std::string title;  // the planet's name, or the level's
    std::string sub;     // a level: its version (community), its mode (EXTRÊME or by time), why it is locked
    std::string author;  // a community level: its author (a player's name: never translated)
    int level = -1;      // index in the list of levels
    bool locked = false;
    bool extreme = false;
};

/// 2.121: the picker's lines for one source (false: the campaign, by planet with a heading each; true: the
/// community, by name), each locked level with its reason (`lockOf(level)`, "" : open).
template <class LockOf>
std::vector<CoopPickRow> coopPickRows(const std::vector<CoopLevel>& levels, bool community, LockOf lockOf);

/// 2.121: the first open level of a source (-1 if none), and how many levels it has (locked ones too).
template <class LockOf>
int firstOpenCoopLevel(const std::vector<CoopLevel>& levels, bool community, LockOf lockOf) {
    for (size_t i = 0; i < levels.size(); ++i)
        if (levels[i].community == community && lockOf(levels[i]).empty()) return static_cast<int>(i);
    return -1;
}

/// 2.121: « EXTRÊME · progression » or « au temps »: how a level's Duo / Trio boards rank a team.
const char* coopModeLabel(bool extreme);

// ------------------------------------------------------------------ implementation of the templates

template <class LockOf>
std::vector<CoopPickRow> coopPickRows(const std::vector<CoopLevel>& levels, bool community, LockOf lockOf) {
    std::vector<CoopPickRow> rows;
    std::string planet;
    bool first = true;
    for (size_t i = 0; i < levels.size(); ++i) {
        const CoopLevel& l = levels[i];
        if (l.community != community) continue;
        if (!community && (first || l.planetId != planet)) {
            CoopPickRow h;
            h.heading = true;
            h.title = l.planet.empty() ? l.planetId : l.planet;
            rows.push_back(std::move(h));
            planet = l.planetId;
        }
        first = false;
        CoopPickRow r;
        r.level = static_cast<int>(i);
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
    return rows;
}

}  // namespace cosmic
