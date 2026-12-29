#pragma once

// 2.235 (docs/OUTREMONDE.md « Les formes de Nova », Réglages): every number that makes a form of Nova — its size, its
// speeds, its jump, its control in the air, what a blow costs it, the momentum of the Boule, the spring of the Ressort,
// the rotor of the Hélico — named, with its value of origin and its bounds. An administrator changes them on the site
// (Admin › Config › Formes de Nova; GET /api/v1/outremonde/formes, server/src/outremondeFormes.ts, the same table); the
// games read them, write them into the next visit built (appliquerReglagesFormes: metadata.outremonde.reglagesFormes of
// its level, only the values that differ) and keep them for offline play. A visit reads its own (GameWorld::load), so a
// visit replayed from its level and its inputs plays with the very same values.
//
// Light on purpose: GameWorld.h includes it. The Json side is in Formes.h.

#include <array>
#include <cstddef>
#include <cstdint>

namespace cosmic::outremonde {

/// In the order of the table (FormesReglages.cpp kTable, the site's sections): form by form.
enum class Reglage : uint8_t {
    // Mini
    MiniLargeur, MiniHauteur, MiniSaut, MiniVitesse, MiniMurX, MiniAttaqueX, MiniAttaqueY, MiniReculX, MiniReculY, MiniCoups,
    // Foreuse
    ForeuseLargeur, ForeuseHauteur, ForeuseVitesse, ForeuseMarche, ForeuseAir, ForeuseRecul, ForeuseCreuse, ForeuseCreuseElan, ForeuseCoups,
    // Boule
    BouleLargeur, BouleHauteur, BouleVitesse, BouleSaut, BouleElan, BouleRoule, BouleFrein, BouleAirPousse, BouleAirLibre, BouleRebondMin,
    BouleRebondGarde, BouleGouttierePoids, BouleGouttierePousse, BouleGouttierePrise, BouleGouttiereMax, BouleGouttiereChoc, BouleBattant,
    BouleCoups,
    // Géante
    GeanteTaille, GeanteVitesse, GeanteElan, GeanteVirage, GeanteSaut, GeanteMurX, GeanteGrimpe, GeanteNage, GeanteAttaque, GeanteDegats,
    GeanteRecul, GeanteEcrase, GeanteBrise, GeanteCoups,
    // Poisson
    PoissonLargeur, PoissonHauteur, PoissonBond, PoissonVitesse, PoissonMurX, PoissonGrimpe, PoissonNage, PoissonCourant, PoissonBrasse,
    PoissonArret, PoissonSurface, PoissonCoups,
    // Ressort
    RessortLargeur, RessortHauteur, RessortFoulee, RessortGrimpe, RessortPas, RessortSautCourt, RessortSautCharge, RessortCharge,
    RessortMur, RessortMurLibre, RessortMurVitesse, RessortMega, RessortMegaAvant, RessortMegaApres, RessortCoups,
    // Ombre
    OmbreDiscrete, OmbreFond, OmbreCoups,
    // Hélico
    HelicoLargeur, HelicoHauteur, HelicoVitesse, HelicoMontee, HelicoMonteeElan, HelicoRotor, HelicoRepos, HelicoSouffle,
    HelicoSouffleTemps, HelicoCoups,
    Count
};
inline constexpr int kReglages = static_cast<int>(Reglage::Count);

struct ReglageInfo {
    const char* id;  // the site's and the level's (« mini.largeur »)
    float origine;   // its value of origin: the form as it played before the site changed anything
    float min, max;  // what the server accepts and the game keeps (a value outside: brought back within)
    bool entier;     // a whole number (the hearts a blow costs)
};
const ReglageInfo& reglageInfo(Reglage r);
/// Reglage::Count for an id the game does not know.
Reglage reglageFromId(const char* id);

/// The values a visit plays with: each of the table, at its origin by default.
struct Reglages {
    std::array<float, kReglages> v{};
    Reglages();
    float operator[](Reglage r) const { return v[static_cast<std::size_t>(r)]; }
    /// `x` brought within its bounds (a whole number where it must be); a value that is not a number: its origin.
    void set(Reglage r, float x);
    /// Every value at its origin (the visits of before: nothing of them is hashed, nothing changes).
    bool origine() const;
    bool operator==(const Reglages&) const = default;
};
/// The values of origin (Reglages{}), built once.
const Reglages& reglagesOrigine();

}  // namespace cosmic::outremonde
