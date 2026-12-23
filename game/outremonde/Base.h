#pragma once

// L'Outremonde, étape 4 (docs/OUTREMONDE.md « La base »): the plot of the Seuil and what the player builds on it. A
// grid of cells (16 x 7 at its largest, as the design's), pieces of furniture taken from the bag and put down — each
// falls until it rests on the ground or on another one, none overlaps another —, the chests of the base (containers
// of étape 2) and the linked chest, whose contents every linked chest shares.
//
// `EtatBase` is what the save keeps (its key « base », absent in an older save: an empty plot); `Base` holds the rules
// and is reached from the visit's Partie (Partie::base). Every choice of the player is an order riding on the input
// of a step (game/outremonde/Commande.h, the orders 16 to 31): the interface alone never changes anything.

#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Math.h"
#include "game/outremonde/Commande.h"
#include "game/outremonde/Objets.h"

namespace cosmic {
class GameWorld;
struct LevelData;
}  // namespace cosmic

namespace cosmic::outremonde {

class Partie;

inline constexpr int kBaseColonnes = 16;   // the plot at its largest, in cells
inline constexpr int kBaseRangs = 7;
inline constexpr float kBaseCase = 24.0f;  // a cell, in world pixels
inline constexpr int kBaseNiveauMax = 4;   // the plot's sizes: 0 (the first) to 4, one more with each plan used
inline constexpr int kLieCases = 12;       // what the linked chests share
/// The plot in the world: its object (placed by tools/levelgen/outremonde_om_base.py), whose rect is the plot at its
/// largest — the ground under its last row.
inline constexpr const char* kTerrain = "om_terrain";

/// What a piece of furniture is for (the ones of a later step do nothing yet, and are not sold: Objet::pret).
enum class Usage : uint8_t { Decor, Coffre, CoffreLie, Lit, Fontaine, Etabli, Vitrine, Statue, Serre, Teleporteur, Niche };

struct Meuble {
    const char* id;  // its object in the catalogue
    int w, h;        // in cells
    Usage usage;
    int cases;       // a chest's slots (0: none)
};
/// The furniture of the design (its table FU, and the three it left out: wooden and crystal chests, the rug).
const std::vector<Meuble>& meubles();
const Meuble* meuble(const std::string& id);

/// The orders of the base (Ordre::Base…): 16 to 31.
enum class OrdreBase : uint8_t {
    Poser = 16,   // a: bag slot holding the piece, b: column, c: row asked (0: the ground); it falls from there
    Ranger = 17,  // a: column, b: row of one of its cells: back into the bag
    Bouger = 18,  // a: one of its cells (row * 16 + column), b: column, c: row asked
    Coffre = 19,  // a: a cell of the chest to open (row * 16 + column), 255: close it (Partie::coffreOuvert)
    Vendre = 20,  // a: bag slot (255: every treasure of the bag), b: how many of its pile (0: all of it); at the Brocante
    Fabriquer = 21,  // a: the recipe (its place in recettes()); in front of the workbench
    Agrandir = 23,  // a: bag slot holding a plan of the base: the plot grows by one size
    // 22 is Ordre::Voyager (Commande.h: the travel between balises, Partie's own) · 24-31: kept
};
constexpr Commande poser(int slot, int x, int y) {
    return {static_cast<Ordre>(OrdreBase::Poser), static_cast<uint8_t>(slot), static_cast<uint8_t>(x), static_cast<uint8_t>(y), false};
}
constexpr Commande ranger(int x, int y) { return {static_cast<Ordre>(OrdreBase::Ranger), static_cast<uint8_t>(x), static_cast<uint8_t>(y), 0, false}; }
constexpr Commande bouger(int deX, int deY, int x, int y) {
    return {static_cast<Ordre>(OrdreBase::Bouger), static_cast<uint8_t>(deY * 16 + deX), static_cast<uint8_t>(x), static_cast<uint8_t>(y), false};
}
constexpr Commande coffre(int x, int y) { return {static_cast<Ordre>(OrdreBase::Coffre), static_cast<uint8_t>(y * 16 + x), 0, 0, false}; }
constexpr Commande vendre(int slot, int n = 0) { return {static_cast<Ordre>(OrdreBase::Vendre), static_cast<uint8_t>(slot), static_cast<uint8_t>(n), 0, false}; }
constexpr Commande vendreTout() { return vendre(255); }
constexpr Commande agrandir(int slot) { return {static_cast<Ordre>(OrdreBase::Agrandir), static_cast<uint8_t>(slot), 0, 0, false}; }
constexpr Commande fabriquer(int recette) { return {static_cast<Ordre>(OrdreBase::Fabriquer), static_cast<uint8_t>(recette), 0, 0, false}; }
constexpr Commande fermerCoffre() { return {static_cast<Ordre>(OrdreBase::Coffre), 255, 0, 0, false}; }

/// What the workbench makes: one `produit` for shards and materials of the bag. A recipe is « open » when its product
/// and every material work in this version (Objet::pret): the others are shown closed, with what they wait for.
struct Recette {
    const char* produit;
    int eclats;
    std::vector<std::pair<const char*, int>> besoins;
};
const std::vector<Recette>& recettes();

/// The greenhouse: a life seed gives a vial every `kSerrePas` steps of the simulation played in the Otherworld (20
/// minutes of play — never the computer's clock), one waiting at most a seed, `kSerreGraines` seeds at most.
inline constexpr int kSerreGraines = 3;
inline constexpr int kSerrePas = 20 * 60 * 120;

/// A piece put down: its lower left cell (rows counted from the ground: 0 stands on it).
struct Pose {
    std::string id;
    int x = 0, y = 0;
    Conteneur coffre{0};  // what a chest holds (a linked chest holds nothing itself: EtatBase::lie)
};

struct EtatBase {
    int niveau = 0;
    std::vector<Pose> meubles;
    Conteneur lie{kLieCases};
    std::vector<std::string> trophees;  // the guardians whose reward was given (their kind: « aieule_racine »), in order
    bool dort = false;  // she sleeps in her bed: she comes back there, until she gets up or puts it away
    std::vector<int> graines;  // the seeds planted in the greenhouse: the steps each has grown (kSerrePas: a vial waits)
    bool vue = false;   // she walked on her plot once: what it is for was said (Base::accueillir), never again
    /// What a later version wrote and this one does not know — pieces of unknown id (with what their chest holds) and
    /// keys — and the known pieces that found no room: kept as read and written back, never shown nor used. Bounded:
    /// a file changed by hand does not grow.
    std::vector<Json> inconnus;
    Json autres = Json::object();
    static constexpr size_t kInconnusMax = 64, kInconnuOctets = 16384;
    static constexpr size_t kLusMax = 512;  // entries of « meubles » read: 16 × 7 cells and the 64 kept aside, with room to spare

    Json toJson() const;
    /// A damaged or hostile key gives what can be read of it: a piece out of the plot is dropped (what its chest held
    /// goes with it: a file changed by hand); one over another moves to the first free place, or is kept aside when
    /// there is none; a piece of unknown id is kept aside (`inconnus`); none: an empty plot.
    static EtatBase fromJson(const Json& j);
    bool operator==(const EtatBase& o) const { return toJson() == o.toJson(); }
};

class Base {
public:
    EtatBase etat;

    /// The base of a visit: read from the save's key, its orders given to the Partie (Partie::surOrdre), found by the
    /// world through Partie::base. `level`: where the plot stands (none there: the orders do nothing).
    /// `construit`: the level as built, before the save took the beaten guardians out of it (none: `level`).
    static std::shared_ptr<Base> creer(Partie& p, const Json& cle, const LevelData& level, const LevelData* construit = nullptr);
    explicit Base(Partie& p) : partie_(p) {}

    // ------------------------------------------------------------------------------------------- the plot's cells
    static int colonnes(int niveau);
    static int rangs(int niveau);
    int colonnes() const { return colonnes(etat.niveau); }
    int rangs() const { return rangs(etat.niveau); }
    /// The cells [x, x + w) x [y, y + h) are in the plot and hold nothing (but the piece `sauf`).
    bool libre(int x, int y, int w, int h, int sauf = -1) const;
    /// Where a piece asked at (x, y) comes to rest: it falls until the ground or another piece (-1: no room there).
    int repos(int x, int y, int w, int h, int sauf = -1) const;
    /// The piece holding the cell (-1: none).
    int en(int x, int y) const;
    /// The row a press on the cell (x, y) asks for: an occupied cell (but by `sauf`) aims at the first free row above.
    int rangVise(int x, int y, int sauf = -1) const;
    /// What the order would do with this piece asked at (x, y) — `tenu`: the piece moved (Bouger), -1: one of the bag
    /// (Poser): the row it ends at, everything fallen (-1: refused). The screen's preview and the orders agree by it.
    int viser(const Meuble& m, int tenu, int x, int y) const;

    // ------------------------------------------------------------------------------------------------- in the world
    bool placee() const { return placee_; }
    /// The plot at its largest and as it is now (world pixels); a piece's place.
    Rect terrainEntier() const { return terrain_; }
    /// Why a shop must not sell her this ("": it may): a bed when she has one — on the plot, in her bag, in a chest or
    /// in a bag she dropped.
    std::string invendable(const std::string& id) const;
    /// Nova stands on her plot: the first time ever, one sentence says what it is for (an empty plot only), kept in
    /// the save so that it is said once.
    void accueillir(GameWorld& w);
    /// A screen of the base opens: the sentence of the first steps leaves (it would show under the screen).
    void taire(GameWorld& w);
    /// That sentence is on screen: the hand waits for it (its invitation would be drawn under the sentence). Counted
    /// in steps of the simulation, not read from what the screen shows.
    bool accueilDit() const { return accueilReste_ > 0; }
    /// The sentence of the first steps, as this level makes it (the side the Brocante really stands on).
    const char* accueil() const;
    /// How many of an object her chests hold (the linked one too).
    int enCoffres(const std::string& id) const;
    Rect terrain() const;
    Rect rect(const Pose& p) const;
    Rect caseRect(int x, int y) const;
    /// Nova stands on the plot (its largest extent, a little around): the orders of the base are accepted there only.
    bool surPlace(const GameWorld& w) const;
    /// The chest open (the piece's index, -1: none): Partie::coffreOuvert points into it.
    int coffreOuvert() const { return ouvert_; }
    /// Closes the chest left open once Nova walked away from it (the plot's object calls it at each step).
    void veiller(GameWorld& w);

    void ordre(GameWorld& w, Commande k);
    /// The Brocante's place among the shops (-1: none), and what it gives for an object (0: it does not buy it —
    /// only what resells and works in this version).
    int brocante() const;
    int rachat(const std::string& id) const;
    /// The bag holds something the Brocante buys.
    bool aVendre() const;
    /// The guardians beaten (`taken`: what the save keeps as taken for good) give, once each, a statue and a plan of
    /// the base, and their trophy to the display case — also to who beat them before this version. A full bag: the
    /// reward waits, and retenter() gives it as soon as two slots are free. Returns how many were given now.
    int recompenser(GameWorld& w, const std::set<std::string>& taken, bool again = false);
    /// Each step (Partie::apresPas): a reward the full bag refused is tried again, without saying again that it waits.
    void retenter(GameWorld& w);
    /// The guardians of this world: the id of their object, their kind.
    const std::vector<std::pair<std::string, std::string>>& gardiens() const { return gardiens_; }
    /// The bag slot of a plan of the base (-1: none, or the plot is at its largest).
    int planEnSac() const;
    /// « Interagir » at a piece that needs no screen (the plot's hand calls it, in the simulation): the fountain gives
    /// every heart back, the bed becomes where she comes back. False: this piece does nothing that way.
    bool utiliser(GameWorld& w, int piece);
    /// Where a visit starts when she slept in her bed (the feet, in front of it); none: the last balise.
    std::optional<Vec2> reveil() const;
    /// A piece that is used (a chest, the bed, the fountain…) stands on the ground: Nova could not reach it higher.
    static bool auSol(const Meuble& m);
    /// Why a piece may not rest at this row ("": it may): what is used on another piece, a second bed.
    std::string refus(const Meuble& m, int rang, int sauf) const;
    // ------------------------------------------------------------------------- the workbench (BaseAtelier.cpp)
    /// The first piece of that use on the plot (-1: none), and whether Nova stands at it.
    int piece(Usage u) const;
    bool devant(const GameWorld& w, Usage u) const;
    /// The recipe's product and every material work in this version.
    bool recetteOuverte(const Recette& r) const;
    /// Why this recipe cannot be made now ("": it can): closed, materials or shards missing, no room in the bag,
    /// a second bed. What the screen greys its button by, and what the order answers.
    std::string recetteRefus(int recette) const;
    /// Display only: the workbench strikes for a moment after it made something (the world's time).
    bool auTravail(float temps) const { return temps < travail_; }
    // ------------------------------------------------------------------------------------------- the greenhouse
    /// The seeds whose vial waits.
    int mures() const;
    /// What « Interagir » does at the greenhouse now: « Cueillir », « Planter » or « Regarder ».
    const char* inviteSerre() const;
    /// Each step of the visit (Partie::apresPas): the seeds grow while the greenhouse stands on the plot.
    void pousser();

    /// The last notice of the base, and how many there were (the screens over the world show it themselves).
    const std::string& avis() const { return avis_; }
    int avisCompte() const { return avisCompte_; }

private:
    bool poser(GameWorld& w, int slot, int x, int y);
    bool ranger(GameWorld& w, int x, int y);
    bool bouger(GameWorld& w, int de, int x, int y);
    bool ouvrir(GameWorld& w, int cell);
    bool vendre(GameWorld& w, int slot, int n);
    bool agrandir(GameWorld& w, int slot);
    bool fabriquer(GameWorld& w, int recette);
    bool serre(GameWorld& w);
    void fermer();
    /// Every piece left hanging falls (after one was taken away or moved).
    void tasser();
    void dire(GameWorld& w, const std::string& text, bool bulle = false);

    Partie& partie_;
    Rect terrain_{};
    std::vector<std::pair<std::string, std::string>> gardiens_;
    int coteBrocante_ = 0;  // where the Brocante's stall stands from the plot, read in the level: +1 right, -1 left, 0 none
    std::set<std::string> attendus_;  // the guardians (their object's id) whose reward waits for room in the bag
    bool placee_ = false;
    int ouvert_ = -1;
    std::string avis_;
    int avisCompte_ = 0;
    int accueilReste_ = 0;  // steps left of the first visit's sentence
    float travail_ = 0.0f;  // the world's time until which the workbench strikes (display)
};

}  // namespace cosmic::outremonde
