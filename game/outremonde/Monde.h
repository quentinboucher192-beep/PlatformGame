#pragma once

// L'Outremonde, grand monde (docs/OUTREMONDE_GRAND_MONDE.md, step 4): the index of the world.
// The world is one or several level files (one for a group of regions). `data/outremonde/monde.json`, written by
// tools/levelgen/outremonde_monde.py from the files themselves, says where each sits in the world and what it holds,
// so that nothing has to open them all: the game, the map, the travel between balises and the site's wiki see ONE world.
// A point of the world = a point of the file + its `origine` (outremonde::origineOf).

#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Math.h"
#include "game/outremonde/Outremonde.h"

namespace cosmic::outremonde {

inline constexpr const char* kMondeFile = "outremonde/monde.json";

struct Monde {
    /// One level file of the world.
    struct Fichier {
        std::string id;       // short, lasting: what a save names
        std::string fichier;  // under the data folder (« outremonde/outremonde.json »)
        Vec2 origine;         // its corner in the world (the file's own `origine`)
        Rect rect;            // its box in the world
        std::vector<std::string> regions;
        int salles = 0;
        int balises = 0;
    };
    /// A region, and the file it is in (an index into `fichiers`).
    struct Lieu {
        Region region;
        int fichier = 0;
    };
    std::vector<Fichier> fichiers;  // never empty; the first is where a game starts
    std::vector<Lieu> regions;      // in the order they open

    /// The world of before the index, and of a game whose index cannot be read: the one delivered file, at the corner.
    static Monde seul();
    /// What `j` says, each field checked. A damaged or hostile index (no file, a name out of the Outremonde's folder,
    /// two files over each other, a region nowhere) gives nothing: `error` says why.
    static std::optional<Monde> fromJson(const Json& j, std::string* error = nullptr);
    /// The index of this game's data; none or unreadable: `seul()` (said in the log), the game stays playable.
    static Monde lire();
    /// The same, of this file (the tests).
    static Monde lire(const std::filesystem::path& file);

    const Fichier* fichier(const std::string& id) const;
    /// The file holding this region, the first of them for a region cut in several files (null: none).
    const Fichier* fichierDe(const std::string& region) const;
    /// The file whose box holds this point of the world (null: none).
    const Fichier* fichierA(Vec2 monde) const;
    int salles() const;
    /// What is wrong between this entry and the file it names, as read (empty: they agree): the index is written
    /// from the files, and a file changed without it must be seen at once.
    std::string ecart(const Fichier& f, const LevelData& level) const;
};

}  // namespace cosmic::outremonde
