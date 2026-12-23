#include "game/outremonde/Niche.h"

#include <algorithm>

#include "game/gameplay/GameWorld.h"
#include "game/outremonde/Base.h"
#include "game/outremonde/Objets.h"
#include "game/outremonde/Partie.h"
#include "game/player/Player.h"

namespace cosmic::outremonde {

int rangEspece(const std::string& species) {
    const auto& all = roles();
    for (size_t i = 0; i < all.size(); ++i)
        if (species == all[i].species) return static_cast<int>(i);
    return -1;
}

int rangRole(Role r) {
    const auto& all = roles();
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i].role == r) return static_cast<int>(i);
    return -1;
}

std::optional<Rect> niche(const GameWorld& w) {
    const Base* b = w.outremonde ? w.outremonde->base.get() : nullptr;
    if (!b || !b->placee()) return std::nullopt;
    for (const Pose& p : b->etat.meubles)
        if (const Meuble* m = meuble(p.id); m && m->usage == Usage::Niche) return b->rect(p);
    return std::nullopt;
}

bool aLaNiche(const GameWorld& w) {
    const Base* b = w.outremonde ? w.outremonde->base.get() : nullptr;
    if (!b || !b->placee() || !b->surPlace(w)) return false;
    const Rect nova = w.player().box;
    return std::any_of(b->etat.meubles.begin(), b->etat.meubles.end(), [&](const Pose& p) {
        const Meuble* m = meuble(p.id);
        return m && m->usage == Usage::Niche && b->rect(p).expanded(2.0f).intersects(nova);
    });
}

Appel emmener(GameWorld& w, CompanionRoles& roles_, const CompanionsSave& save, int rank, bool sifflet) {
    const auto& all = roles();
    if (rank < 0 || rank >= static_cast<int>(all.size())) return Appel::Inconnu;
    const std::string species = all[static_cast<size_t>(rank)].species;
    if (!roles_.isHatched(species)) return Appel::Inconnu;
    const bool whistle = sifflet && w.outremonde && w.outremonde->etat.sac.compte(kSifflet) > 0;
    if (!whistle && !aLaNiche(w)) return Appel::PasLa;
    if (!w.player().alive()) return Appel::PasLa;
    if (!roles_.swap(w, species, save.level(species))) return Appel::DejaLa;
    return Appel::Fait;
}

Appel siffler(GameWorld& w, CompanionRoles& roles_, const CompanionsSave& save, std::string* called) {
    const std::vector<std::string>& hatched = roles_.hatched();
    const std::string along = roles_.active() ? roles_.workers().front().species : std::string();
    if (hatched.empty() || (hatched.size() == 1 && hatched.front() == along)) return Appel::Seul;
    // The one after the companion along, in the order of the roles; the first when none is along.
    size_t at = 0;
    if (const auto it = std::find(hatched.begin(), hatched.end(), along); it != hatched.end()) at = static_cast<size_t>(it - hatched.begin() + 1) % hatched.size();
    const std::string next = hatched[at];
    const Appel done = emmener(w, roles_, save, rangEspece(next), true);
    if (done == Appel::Fait && called) *called = next;
    return done;
}

Appel peutEquiper(const GameWorld& w, const CompanionRoles& roles_, const CompanionsSave& save) {
    if (!roles_.active()) return Appel::Personne;
    const std::string species = roles_.workers().front().species;
    const RoleInfo* own = roleOf(species);
    if (!own) return Appel::Personne;
    if (!aLaNiche(w)) return Appel::PasLa;
    if (!own->inService) return Appel::SansRole;
    if (save.collars.count(species)) return Appel::DejaEquipe;
    if (!w.outremonde || w.outremonde->etat.sac.compte(kCollier) < 1) return Appel::SansCollier;
    return Appel::Fait;
}

Appel equiper(GameWorld& w, CompanionRoles& roles_, CompanionsSave& save) {
    const Appel may = peutEquiper(w, roles_, save);
    if (may != Appel::Fait) return may;
    if (!w.outremonde->etat.sac.retirer(kCollier, 1)) return Appel::SansCollier;
    save.collars.insert(roles_.workers().front().species);
    w.outremonde->marquer();
    return Appel::Fait;
}

Appel peutApprendre(const GameWorld& w, const CompanionRoles& roles_, const CompanionsSave& save, int rank) {
    const auto& all = roles();
    if (!roles_.active()) return Appel::Personne;
    const std::string species = roles_.workers().front().species;
    const RoleInfo* own = roleOf(species);
    if (!own) return Appel::Personne;
    if (rank < 0 || rank >= static_cast<int>(all.size())) return Appel::PasAppris;
    const RoleInfo& target = all[static_cast<size_t>(rank)];
    if (!aLaNiche(w)) return Appel::PasLa;
    if (!own->inService) return Appel::SansRole;
    if (!save.collars.count(species)) return Appel::SansCollier;
    if (save.worn(species) == target.role) return Appel::DejaCeRole;
    if (target.role == own->role) return Appel::Fait;  // its own role back
    if (!collarTeaches(target)) return Appel::PasAppris;
    if (!roles_.isHatched(target.species)) return Appel::SansMaitre;
    return Appel::Fait;
}

Appel apprendre(GameWorld& w, CompanionRoles& roles_, CompanionsSave& save, int rank) {
    const Appel may = peutApprendre(w, roles_, save, rank);
    if (may != Appel::Fait) return may;
    const RoleInfo& target = roles()[static_cast<size_t>(rank)];
    const std::string species = roles_.workers().front().species;
    if (target.role == roleOf(species)->role) save.learned.erase(species);
    else save.learned[species] = target.id;
    roles_.wear(save);
    roles_.reworn(w);
    w.outremonde->marquer();
    return Appel::Fait;
}

std::string refusAchat(const GameWorld& w, const CompanionRoles& roles_, const CompanionsSave& save, const Objet& o) {
    const Partie* p = w.outremonde.get();
    if (!p) return {};
    const bool alone = roles_.hatched().size() < 2;
    if (o.id == kNiche) {
        if (niche(w) || p->possede(o.id) > 0) return "Tu as déjà une niche : une seule se pose sur ton terrain.";
    } else if (o.id == kSifflet) {
        if (p->possede(o.id) > 0) return "Tu as déjà ton sifflet : il ne s'use pas.";
        if (alone) return "Le sifflet appelle un autre de tes compagnons : fais-en d'abord éclore un deuxième.";
    } else if (o.id == kCollier) {
        if (alone) return "Le collier apprend à un compagnon le rôle d'un autre : fais-en d'abord éclore un deuxième.";
        if (p->possede(o.id) > 0) return "Tu as déjà un collier : mets-le à un compagnon, à la niche de ta base.";
        // Every kind with a role of its own wears one: no companion left to give it to, today or later.
        bool all = true;
        for (const RoleInfo& r : roles())
            if (r.inService && !save.collars.count(r.species)) all = false;
        if (all) return "Tous tes compagnons portent déjà leur collier.";
    }
    return {};
}

}  // namespace cosmic::outremonde
