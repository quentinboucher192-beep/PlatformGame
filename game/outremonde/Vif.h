#pragma once

// L'Outremonde, le vif (docs/OUTREMONDE.md « Le vif et les armures »): the points earned there (creatures beaten, rooms
// entered), the vifs they give, the plates that take a blow in place of a heart. `Vif` is what the save keeps of it (key
// « vif » of outremonde.json); its rules are methods of Partie (Partie.h), written in Vif.cpp and stepped with the world
// of a visit. What the player chooses reaches them through the orders 49 to 52 (Commande.h).

#include <cstdint>
#include <map>
#include <set>
#include <string>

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

/// Their numbers travel in the orders: a new one goes at the end.
enum class Armure : uint8_t { Aucune = 0, Ramure = 1, Rancune = 2, Count };
struct ArmureInfo {
    const char *id, *nom, *effet;  // the save's; French, translated where they are drawn (the panel's sentence)
    const char *planche, *cadres;  // its sheet and the frames of it (whole paths: tools/assets/code_refs.py reads them)
    int icone;                     // its row on ui/outremonde_vif.png
};
const ArmureInfo& armureInfo(Armure a);
/// Armure::Count for an id the game does not know.
Armure armureDe(const std::string& id);
/// The vifs earned with this many points, and the points it takes to have earned that many.
int gagnes(int64_t points);
int64_t seuil(int vifs);

struct Vif {
    int64_t points = 0;
    int depenses = 0;      // vifs spent
    uint16_t armures = 0;  // 1 << Armure
    std::set<std::string> inconnues;  // the ids of armours a later version forged: written back as read, 16 at most
    Armure portee = Armure::Aucune;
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
};

}  // namespace cosmic::outremonde
