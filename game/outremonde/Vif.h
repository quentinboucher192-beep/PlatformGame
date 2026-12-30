#pragma once

// L'Outremonde, le vif (docs/OUTREMONDE.md « Le vif et les armures »): the points earned there (creatures beaten, rooms
// entered), the vifs they give, the plates that take a blow in place of a heart. `Vif` is what the save keeps of it (key
// « vif » of outremonde.json); its rules are methods of Partie (Partie.h), written in Vif.cpp and stepped with the world
// of a visit. What the player chooses reaches them through the orders 49 to 52 (Commande.h).

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Math.h"

namespace cosmic::outremonde {

inline constexpr int64_t kPointsMax = 10'000'000;
inline constexpr int kReserveMax = 999, kPrixPremiere = 4, kPrixArmure = 8, kPrixReparer = 1;
inline constexpr int kPrixPlaque2 = 15, kPrixPlaque3 = 40, kPlaquesMax = 3;
inline constexpr int kPointsSalle = 100, kPointsEspece = 300, kUsureMax = 6;
inline constexpr int kReposPas = 20 * 60 * 120;  // steps played between two rests of the species (20 min)
inline constexpr int kMarquePas = 8 * 120, kGardienReposPas = 20 * 120, kGardienCoups = 8;
inline constexpr float kSouffle = 48.0f, kPresBalise = 48.0f;  // three tiles
// 2.244 (simulation 55), the armours of the regions: their effects, in steps of 120 a second and pixels of the world.
inline constexpr int kPrixUnisson = 30, kLiensMax = 2;
inline constexpr int kEclaircieTemps = 2 * 120, kCrouteTemps = 3 * 120, kTisonTemps = 4 * 120, kVoileTemps = 3 * 120;
inline constexpr int kConqueTemps = 3 * 120, kHaloTemps = 5 * 120, kProueTemps = 4 * 120, kFacetteTemps = 4 * 120;
inline constexpr float kEclaircieRayon = 320.0f, kTisonLarge = 48.0f, kConqueRayon = 80.0f, kCorolleRayon = 128.0f;
inline constexpr float kHaloRayon = 26.0f, kHaloTaille = 10.0f, kRessortEnergie = 75.0f;
inline constexpr int kCorollePetales = 3, kCorolleVitesse = 360;  // pixels a second
inline constexpr float kEclairDegats = 2.0f;  // the Éclaircie's bolt, on the creature that struck (a guardian too)

/// Their numbers travel in the orders and the bits of Vif::armures: a new one goes at the end (16 at most).
enum class Armure : uint8_t {
    Aucune = 0, Ramure = 1, Rancune = 2,
    // 2.244: one a region (docs/OUTREMONDE_VIF.md « Les armures »)
    Eclaircie = 3, Croute = 4, Tison = 5, Chaudronne = 6, Conque = 7, Ressort = 8, Corolle = 9, Halo = 10, Proue = 11, Facette = 12,
    Unisson = 13, Veilleuse = 14, Count
};
struct ArmureInfo {
    const char *id, *nom, *effet;  // the save's; French, translated where they are drawn (the panel's sentence)
    const char *planche, *cadres;  // its sheet and the frames of it (whole paths: tools/assets/code_refs.py reads them)
    int icone;                     // its row on ui/outremonde_vif.png
    // 2.244: where it belongs (a region's id; "" the Racines' two, always shown), the plan that teaches it (an object of
    // data/outremonde/objets.json, never in the bag), and what forging it takes from the bag besides the vifs.
    const char* region = "";
    const char* plan = "";
    const char* materiau = "";     // "" none; « * » the Unisson: kUnissonPart of each material of the others
    int combien = 0;
};
inline constexpr int kMateriauArmure = 6, kUnissonPart = 2;
const ArmureInfo& armureInfo(Armure a);
/// Armure::Count for an id the game does not know.
Armure armureDe(const std::string& id);
/// The armour this object teaches (« plan_tison »…), Armure::Count for any other object.
Armure armureDuPlan(const std::string& objet);
/// What forging it takes from the bag (the Unisson: two of each material of the regions' armours), in a fixed order.
std::vector<std::pair<std::string, int>> materiaux(Armure a);
/// The vifs earned with this many points, and the points it takes to have earned that many.
int gagnes(int64_t points);
int64_t seuil(int vifs);

struct Vif {
    int64_t points = 0;
    int depenses = 0;      // vifs spent
    uint16_t armures = 0;  // 1 << Armure
    std::set<std::string> inconnues;  // the ids of armours a later version forged: written back as read, 16 at most
    Armure portee = Armure::Aucune;
    uint16_t plans = 0;    // 1 << Armure: the plans learned (2.244)
    std::vector<Armure> liens;  // the Unisson worn: the armours whose effects it carries (kLiensMax at most, owned, never itself)
    int verses = 0;        // 0..55: 15 for the second plate, then 40 for the third
    int entieres = 0;      // whole plates, 0..plaques()
    bool miniBrisee = false;              // Mini's only plate broke: none for her until a repair
    std::map<std::string, int> especes;   // beaten at least once -> how weary (0..kUsureMax)
    int repos = 0;                        // steps toward the next rest
    std::set<std::string> payes;          // the rooms and the guardians' objects already paid
    int dits = 0;                         // notices given once for all: 1 weariness, 2 reserve full, 4 first armour

    int reserve() const;
    int plaques() const;                  // 0 without an armour
    int disponibles(bool mini) const;     // the blows her plates can take now
    bool possede(Armure a) const;
    /// Its plan is known (the Ramure and the Rancune need none).
    bool connait(Armure a) const;
    /// What a broken plate sets off now: the one worn, or the Unisson's two.
    std::vector<Armure> effets() const;
    Json toJson() const;
    /// A key absent, damaged or changed by hand gives a coherent state (each field within its bounds).
    static Vif fromJson(const Json& j);
    bool operator==(const Vif&) const = default;
};

/// Display only: never read by a rule, never saved. Instants in GameWorld::time().
struct VifVue {
    int gain = 0, tarif = 0;  // the last gain; 0 full price, 1 half, 2 one point
    float gainA = -10.0f, vifA = -10.0f, brisA = -10.0f, retourA = -10.0f;
    bool gainLieu = false;    // a creature gave it: grains leave its place
    Vec2 gainOu{}, brisOu{};
    int bris = 0;             // plates broken by the last blow
    bool brisMini = false;
    float eclairA = -10.0f;   // 2.244: the Éclaircie's flash
};

}  // namespace cosmic::outremonde
