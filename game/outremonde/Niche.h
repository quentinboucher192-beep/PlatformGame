#pragma once

// L'Outremonde, étape 5, « La niche et les deux objets de compagnon » (docs/OUTREMONDE.md): the niche of the base, the
// collar and the whistle. At the niche put down on her plot, Nova takes another of her hatched companions along, on the
// spot; a collar is put on the one along, for good, and that companion then takes the role of another hatched one as
// often as she likes (or its own back); the whistle calls the next hatched companion from anywhere. Every choice is an order riding on the input of a step (32 and 33,
// in the companions' range) or the bag's « Utiliser »: the world checks everything again, the screen alone changes
// nothing. The hatched companions are a condition of the visit's start (CompanionRoles::kennel).

#include <cstdint>
#include <optional>
#include <string>

#include "engine/core/Math.h"
#include "game/outremonde/Commande.h"
#include "game/outremonde/Compagnons.h"

namespace cosmic {
class GameWorld;
}

namespace cosmic::outremonde {

struct Objet;

/// The orders of the companions (Ordre::Compagnons…): 32 to 47.
enum class OrdreCompagnon : uint8_t {
    Emmener = 32,  // a: the companion's rank in roles(): it takes the place of the one along (at the niche)
    Role = 33,     // a: the role's rank in roles(): the companion along, a collar on, plays it from now on (at the niche)
    Collier = 34,  // a collar of the bag is put on the companion along, for good (at the niche)
    // 35-47: kept
};
constexpr Commande emmener(int rank) { return {static_cast<Ordre>(OrdreCompagnon::Emmener), static_cast<uint8_t>(rank), 0, 0, false}; }
constexpr Commande apprendre(int rank) { return {static_cast<Ordre>(OrdreCompagnon::Role), static_cast<uint8_t>(rank), 0, 0, false}; }
constexpr Commande equiper() { return {static_cast<Ordre>(OrdreCompagnon::Collier), 0, 0, 0, false}; }

/// The objects (data/outremonde/objets.json) and the event of the base's hand in front of a niche.
inline constexpr const char* kCollier = "collier";
inline constexpr const char* kSifflet = "sifflet";
inline constexpr const char* kNiche = "niche";
inline constexpr const char* kBaseNiche = "base_niche";

/// What an order of the niche did.
enum class Appel : uint8_t {
    Fait,
    PasLa,         // not at a niche (nor a whistle in the bag)
    Inconnu,       // not one of her hatched companions
    PasAppris,     // a role no collar teaches (out of service, the « Porteuse »'s)
    SansRole,      // this companion has no role of its own to change (the Mirage)
    DejaEquipe,    // it wears its collar already
    DejaLa,        // this companion is the one along
    Seul,          // no other hatched companion to call
    Personne,      // no companion along to give a role to
    SansCollier,   // it wears no collar (to change role); no collar in the bag (to put one on)
    DejaCeRole,
    SansMaitre,    // no hatched companion has this role to teach
};

/// The rank of a kind, of a role, in roles() (-1: none).
int rangEspece(const std::string& species);
int rangRole(Role r);

/// The niche put down on the plot (none: not put down, or no plot in this world).
std::optional<Rect> niche(const GameWorld& w);
/// Nova stands at it, on her plot.
bool aLaNiche(const GameWorld& w);

/// The companion of rank `rank` takes the place of the one along. `sifflet`: called by the whistle (in the bag), from
/// anywhere; else at the niche only.
Appel emmener(GameWorld& w, CompanionRoles& roles, const CompanionsSave& save, int rank, bool sifflet);
/// The whistle: the hatched companion after the one along (the first when none is along). `called`: its kind.
Appel siffler(GameWorld& w, CompanionRoles& roles, const CompanionsSave& save, std::string* called = nullptr);
/// At the niche, a collar of the bag is put on the companion along: its own for good (the collar leaves the bag).
Appel equiper(GameWorld& w, CompanionRoles& roles, CompanionsSave& save);
Appel peutEquiper(const GameWorld& w, const CompanionRoles& roles, const CompanionsSave& save);
/// At the niche, the companion along — a collar on — takes the role of rank `rank`: the one of another of her hatched
/// companions, or its own back. As often as she likes, for nothing.
Appel apprendre(GameWorld& w, CompanionRoles& roles, CompanionsSave& save, int rank);
/// What `apprendre` would answer, nothing changed.
Appel peutApprendre(const GameWorld& w, const CompanionRoles& roles, const CompanionsSave& save, int rank);
/// Why a shop must not sell her this ("": it may; French, i18n): a second niche, a second whistle, a whistle or a collar
/// with a single hatched companion, a second collar in hand (one ahead is enough), a collar when every companion wears
/// one — the shards stay in the purse.
std::string refusAchat(const GameWorld& w, const CompanionRoles& roles, const CompanionsSave& save, const Objet& o);

}  // namespace cosmic::outremonde
