// L'Outremonde, étape 4: the workbench (what it makes with the materials of the bag) and the greenhouse (the life
// seeds that grow by the simulation's time). Members of Base; the rules of the plot are in Base.cpp.
#include "game/outremonde/Base.h"

#include <algorithm>
#include <format>

#include "game/gameplay/GameWorld.h"
#include "game/outremonde/Partie.h"

namespace cosmic::outremonde {

namespace {
constexpr float kPorteeAtelier = 12.0f;  // around the workbench or the greenhouse, still « at it »
}

const std::vector<Recette>& recettes() {
    // What only the Racines' driftwood makes first; then what waits for the materials of the regions to come.
    static const std::vector<Recette> all = {
        {"tapis", 0, {{"bois", 3}}},
        {"cbois", 20, {{"bois", 6}}},
        {"cfer", 0, {{"bois", 4}, {"pierre", 6}}},
        {"poche", 0, {{"pierre", 3}, {"soie", 4}}},
        {"ccristal", 0, {{"bois", 4}, {"cristal", 12}}},
        // 2.24x: the Amiral fantôme's plan (Ciel des épaves), the teleporter of the base.
        {"telep", 50, {{"plantelep", 1}, {"bois", 6}}},
    };
    return all;
}

int Base::piece(Usage u) const {
    for (size_t i = 0; i < etat.meubles.size(); ++i)
        if (const Meuble* m = meuble(etat.meubles[i].id); m && m->usage == u) return static_cast<int>(i);
    return -1;
}

bool Base::devant(const GameWorld& w, Usage u) const {
    if (!surPlace(w)) return false;
    for (const Pose& p : etat.meubles)
        if (const Meuble* m = meuble(p.id); m && m->usage == u && rect(p).expanded(kPorteeAtelier).intersects(w.player().box)) return true;
    return false;
}

bool Base::recetteOuverte(const Recette& r) const {
    const Catalogue& cat = partie_.catalogue();
    const Objet* made = cat.objet(r.produit);
    if (!made || !made->pret || made->pile <= 0) return false;
    return std::all_of(r.besoins.begin(), r.besoins.end(), [&](const auto& b) {
        const Objet* o = cat.objet(b.first);
        return o && o->pret;
    });
}

std::string Base::recetteRefus(int recette) const {
    if (recette < 0 || recette >= static_cast<int>(recettes().size())) return "Recette inconnue.";
    const Recette& r = recettes()[static_cast<size_t>(recette)];
    if (!recetteOuverte(r)) return "Cette recette attend une région pas encore ouverte.";
    const Catalogue& cat = partie_.catalogue();
    const Etat& e = partie_.etat;
    for (const auto& [id, n] : r.besoins)
        if (e.sac.compte(id) < n) return "Il te manque des matériaux.";
    if (e.bourse < r.eclats) return "Il te manque des éclats.";
    // A pocket she could never use is not made, as it is not sold (Partie::acheter).
    if (const Objet* o = cat.objet(r.produit); o->usage == "poche" && e.capacite + kPocheCases * partie_.possede(o->id) >= kSacMax)
        return "Le sac a déjà toutes ses cases.";
    // Room for what is made, once the materials have left the bag.
    Conteneur essai = e.sac;
    for (const auto& [id, n] : r.besoins) essai.retirer(id, n);
    if (essai.ajouter(cat, r.produit, 1) != 0) return "Fais de la place dans ton sac.";
    return {};
}

bool Base::fabriquer(GameWorld& w, int recette) {
    // Only at the workbench (as a purchase at its shop); everything is checked again here, whatever the screen showed.
    if (!devant(w, Usage::Etabli)) return false;
    if (const std::string no = recetteRefus(recette); !no.empty()) {
        dire(w, no);
        return false;
    }
    const Recette& r = recettes()[static_cast<size_t>(recette)];
    const Catalogue& cat = partie_.catalogue();
    Etat& e = partie_.etat;
    for (const auto& [id, n] : r.besoins) e.sac.retirer(id, n);
    e.bourse -= r.eclats;
    e.sac.ajouter(cat, r.produit, 1);
    partie_.marquer();
    travail_ = w.time() + 2.0f;
    w.playSound("sounds/ui_confirm.wav", 0.7f, 0.8f);
    dire(w, std::format("{} : fabriqué.", cat.objet(r.produit)->name));
    return true;
}

// ---------------------------------------------------------------------------------------------- the greenhouse

int Base::mures() const {
    return static_cast<int>(std::count_if(etat.graines.begin(), etat.graines.end(), [](int g) { return g >= kSerrePas; }));
}

const char* Base::inviteSerre() const {
    if (mures() > 0) return "Cueillir";
    if (static_cast<int>(etat.graines.size()) < kSerreGraines && partie_.etat.sac.compte("graine") > 0) return "Planter";
    return "Regarder";
}

void Base::pousser() {
    if (etat.graines.empty() || piece(Usage::Serre) < 0) return;
    for (int& g : etat.graines)
        if (g < kSerrePas && ++g >= kSerrePas) partie_.marquer();  // a vial waits: written in the save at once
}

bool Base::serre(GameWorld& w) {
    const Catalogue& cat = partie_.catalogue();
    Conteneur& sac = partie_.etat.sac;
    if (mures() > 0) {
        // Each seed whose vial waits gives it, while the bag takes them; the seed stays and grows another one.
        int given = 0;
        for (int& g : etat.graines)
            if (g >= kSerrePas && sac.ajouter(cat, "fiole", 1) == 0) {
                g = 0;
                ++given;
            }
        if (given == 0) {
            dire(w, "Fais de la place dans ton sac : une fiole t'attend dans la serre.", true);
            return true;
        }
        partie_.marquer();
        w.playSound("sounds/ui_confirm.wav", 0.7f, 1.2f);
        dire(w, given == 1 ? std::string("La serre te donne une fiole de soin.") : std::format("La serre te donne {} fioles de soin.", given), true);
        return true;
    }
    if (static_cast<int>(etat.graines.size()) < kSerreGraines && sac.compte("graine") > 0) {
        sac.retirer("graine", 1);
        etat.graines.push_back(0);
        partie_.marquer();
        w.playSound("sounds/ui_confirm.wav", 0.6f, 0.9f);
        dire(w, "Graine plantée : une fiole de soin dans 20 minutes de jeu.", true);
        return true;
    }
    if (etat.graines.empty()) {
        dire(w, "Ta serre est vide : plante-y une graine de vie.", true);
        return true;
    }
    const int most = *std::max_element(etat.graines.begin(), etat.graines.end());
    const int minutes = std::max(1, (kSerrePas - most + 60 * 120 - 1) / (60 * 120));
    dire(w, minutes == 1 ? std::string("Tes graines poussent : une fiole dans moins d'une minute de jeu.")
                         : std::format("Tes graines poussent : une fiole dans {} minutes de jeu.", minutes), true);
    return true;
}

}  // namespace cosmic::outremonde
