#pragma once
#include <algorithm>

// L'Outremonde, étape 2 (docs/OUTREMONDE.md « Les objets »): the catalogue of the objects (data/outremonde/objets.json:
// the 54 of the design, each with its icon on assets/ui/outremonde_objets.png) and what holds them — the bag, a chest:
// slots of piles, each object piled up to its own limit.

#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Math.h"

namespace cosmic::outremonde {

inline constexpr const char* kIconSheet = "ui/outremonde_objets.png";
inline constexpr int kIconCell = 32;    // a frame of an icon
inline constexpr int kIconFrames = 8;   // frames per icon, one row each (its place in the catalogue)
inline constexpr float kIconFps = 8.0f;
inline constexpr int kSacCases = 24;    // the bag at the start
inline constexpr int kSacMax = 48;      // with every pocket
inline constexpr int kPocheCases = 6;   // what a pocket adds
inline constexpr size_t kCartesMax = 32; // the regions a save may name
inline constexpr int kBoussolePas = 10 * 60 * 120;   // a Boussole des secrets: 10 minutes, in steps of the simulation (120 a second)
inline constexpr float kBoussolePortee = 960.0f;     // … and from how far a hidden room makes it stir (world pixels)
inline constexpr size_t kBoutiquesMax = 16; // the shops a save may name as opened
inline constexpr int kCasesMax = 96;    // the largest container a save may hold

struct Objet {
    std::string id, name, categorie;
    std::string description;  // what it does
    std::string where;        // where it is found
    int prix = 0;             // in shards, when a shop sells it (0: never sold)
    int pile = 0;             // the most in one slot (0: never in the bag: shards, relics)
    int revente = 0;          // what the Brocante gives for it (étape 4)
    std::string usage;        // what « Utiliser » does (""): soin, soin_total, vie, retour, bombe, givre, energie, corde
    /// Its effect works in this version: only then may a shop sell it or a chest hold it (tests/test_outremonde_objets.cpp).
    bool pret = false;
    int rang = 0;             // its place in the catalogue: the row of its icon, the order of « Trier »
};

struct Boutique {
    std::string id, name, description;
    std::vector<std::string> articles;
    /// What this keeper says of another shop (its id, the sentence) while Nova has never opened that one: what was
    /// sold here and is sold there now.
    std::vector<std::pair<std::string, std::string>> renvois;
};

class Catalogue {
public:
    /// The game's own (data/outremonde/objets.json), read once.
    static const Catalogue& jeu();
    /// 2.216: read again (a world revision downloaded, outremonde::setFolder), only at a « moment sûr »: a game already
    /// begun keeps the catalogue it began with.
    static void recharger();
    /// 2.216: the prices set on the site (Admin › Config › Prix des boutiques; GET /api/v1/outremonde/prices,
    /// {"prices": {id: n}}), applied over the world's file at once and at every reading of it. Only an object a shop sells
    /// (prix > 0) takes one, from 1 to 99 999; anything else is left out. `{}` or no "prices": the world's own again.
    static void setPrix(const Json& j);
    /// The prices of `j` that `setPrix` keeps (the same checks), applied to this catalogue.
    void appliquerPrix(const Json& j);
    static Catalogue fromJson(const Json& j);
    const Objet* objet(const std::string& id) const;
    const std::vector<Objet>& objets() const { return objets_; }
    const std::vector<std::string>& categories() const { return categories_; }
    const std::vector<Boutique>& boutiques() const { return boutiques_; }
    const Boutique* boutique(const std::string& id) const;
    int rangBoutique(const std::string& id) const;
    /// The cell of its icon at `time` seconds (UIContext::icon(kIconSheet, cell, kIconCell, …)).
    static int cell(const Objet& o, float time);

private:
    std::vector<Objet> objets_;
    std::vector<std::string> categories_;
    std::vector<Boutique> boutiques_;
};

struct Pile {
    std::string id;
    int n = 0;
    bool vide() const { return n <= 0 || id.empty(); }
    bool operator==(const Pile&) const = default;
};

/// Slots of piles: the bag, a chest. An object the catalogue does not know never gets in.
struct Conteneur {
    std::vector<Pile> cases;
    /// The slots that take something in: the first `ouvertes` (-1: all of them). The ones after are « en trop » (a
    /// bonus of capacity gone): what they hold stays and can be taken out or used, nothing goes in.
    int ouvertes = -1;

    explicit Conteneur(int n = kSacCases) : cases(static_cast<size_t>(n)) {}
    int taille() const { return static_cast<int>(cases.size()); }
    int accueil() const { return ouvertes < 0 ? taille() : std::min(ouvertes, taille()); }
    /// The slots « en trop » that are empty go (the ones still holding something close up after the open slots).
    /// True when a slot went or moved.
    bool resserrer();
    /// Grows to `n` slots (never shrinks: nothing is lost).
    void agrandir(int n);
    /// Adds `n` of an object: its piles first, then the free slots. Returns what did not fit.
    int ajouter(const Catalogue& c, const std::string& id, int n = 1);
    /// How many of `n` would fit.
    int place(const Catalogue& c, const std::string& id, int n) const;
    /// Takes `n` of an object, from its last piles first; false (and nothing taken) when there are fewer.
    bool retirer(const std::string& id, int n = 1);
    int compte(const std::string& id) const;
    bool videEntier() const;
    /// The pile of slot `de` goes to slot `a` of `vers` (this container or another): added to a pile of the same object
    /// (what does not fit stays), swapped with another object, or moved to a free slot. False when nothing moved.
    bool deplacer(const Catalogue& c, int de, Conteneur& vers, int a);
    /// Piles of the same object merged, in the order of the catalogue, from the first slot.
    void trier(const Catalogue& c);
    /// [[slot, id, n], …] of the slots holding something.
    Json toJson() const;
    /// A damaged or hostile list gives what can be read of it: unknown objects, slots out of the container and piles
    /// over their limit are dropped or cut.
    static Conteneur fromJson(const Catalogue& c, const Json& j, int cases);
};

}  // namespace cosmic::outremonde
