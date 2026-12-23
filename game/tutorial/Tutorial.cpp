#include "game/tutorial/Tutorial.h"

#include <algorithm>

#include "engine/core/FileUtil.h"
#include "engine/core/Paths.h"
#include "game/progression/Progression.h"

namespace cosmic::tutorial {

const std::vector<Card>& cards() {
    static const std::vector<Card> v = {
        {"move", "Se déplacer",
         "Bonjour Nova, je suis Bip ! Pour marcher, utilise les touches de direction ou le stick gauche. Va vers la droite : la "
         "Pépinière d'étoiles t'attend.",
         {{"Marcher", {Action::MoveLeft, Action::MoveRight}, {}}},
         Preview::Walk},
        {"jump", "Sauter",
         "Appuie sur Saut pour bondir. Plus tu gardes la touche enfoncée, plus Nova monte haut : un petit appui pour une marche, un "
         "long pour le muret. En l'air, appuie encore une fois : double saut !",
         {{"Sauter", {Action::Jump}, {}}},
         Preview::Jump},
        {"mushroom", "Les champignons rebondissants",
         "Saute sur un champignon : il te renvoie très haut, tout seul. Profites-en pour atteindre la corniche et les éclats qui "
         "flottent en l'air !",
         {{"Sauter", {Action::Jump}, {}}},
         Preview::Bounce},
        {"shards", "Les éclats d'étoile",
         "Ton premier éclat ! Il y en a un peu partout : ramasse-les en passant. Ceux qui flottent très haut s'attrapent en "
         "rebondissant. Aucun n'est obligatoire.",
         {},
         Preview::Shards},
        {"attack", "Attaquer",
         "Chut… ces petites bêtes dorment et ne te feront aucun mal. Approche-toi et frappe-les : chaque coup les fait clignoter. "
         "Quand les trois sont parties, la porte du jardin s'ouvre. Avec Haut, tu frappes au-dessus de toi ; en l'air, avec Bas, "
         "en dessous.",
         {{"Attaquer", {Action::Attack}, {}}},
         Preview::Attack},
        {"power", "Ton premier pouvoir : la Ruée",
         "La tablette t'a donné la Ruée (le Dash) : Nova file d'un coup dans la direction choisie, même en l'air, et brise les murs "
         "de cristal. Elle prend un peu d'énergie, qui se recharge toute seule.",
         {{"Ruée", {}, "dash"}},
         Preview::Dash},
        {"bubbles", "Les bulles porteuses",
         "Pose-toi sur une bulle : elle t'emporte au-dessus du ruisseau, puis éclate au bout de sa route et renaît à sa place. "
         "Si tu tombes, je te ramène aussitôt sur la terre ferme.",
         {{"Sauter", {Action::Jump}, {}}},
         Preview::Bubble},
        {"lantern", "La lanterne",
         "Cette lanterne est un point de passage : si Nova perd toute sa vie, elle repart d'ici aussitôt, avec ses pouvoirs. Ici, "
         "rien n'est compté : ni le temps, ni les chutes.",
         {},
         Preview::Lantern},
        {"boss", "La gardienne câline",
         "Voici Mycélia, la gardienne câline ! Avant chaque attaque, elle se prépare un long moment : c'est le signal pour sauter "
         "ou filer avec la Ruée. Puis frappe-la jusqu'à vider sa barre de vie.",
         {{"Sauter", {Action::Jump}, {}}, {"Attaquer", {Action::Attack}, {}}, {"Ruée", {}, "dash"}},
         Preview::Boss},
    };
    return v;
}

const std::vector<Card>& outremondeCards() {
    static const std::vector<Card> v = {
        {"om_monde", "Un seul grand monde",
         "Ni chrono, ni ligne d'arrivée : un seul monde, fait de salles. Va où tu veux, reviens quand tu veux ; la carte de la pause "
         "se dessine à mesure, et gagne des outils quand tu explores. Ici, c'est un essai : ta vraie partie ne bouge pas.",
         {{"Voir la carte", {Action::Pause}, {}}},
         Preview::Salles},
        {"om_eclats", "Les éclats et Lumen",
         "Les éclats sont ta monnaie, et 100 ramassés donnent une vie. Il te manque un cœur : remplis ta bourse, puis achète une "
         "Fiole de soin à Lumen, au bout de la salle. Ton achat ouvrira la porte.",
         {{"Acheter", {Action::Interact}, {}}},
         Preview::Bourse},
        {"om_coffre", "Un coffre, une clé",
         "Un coffre en bois demande une clé de bronze. La sienne brille là-haut, sur la corniche : grimpe par les branches, "
         "prends-la et reviens ouvrir : aucun coup ne te touche pendant que tu l'ouvres. Dans l'Outremonde, la clé est souvent loin du coffre : bronze pour le bois, argent pour le fer, "
         "cristal pour le cristal.",
         {{"Sauter", {Action::Jump}, {}}, {"Ouvrir", {Action::Interact}, {}}},
         Preview::Coffre},
        {"om_sac", "Ton sac",
         "Ce que tu portes est dans ton sac : pause, onglet « Sac ». Choisis un objet, puis « Utiliser », ou « Objet rapide » pour "
         "t'en servir sans quitter le jeu. Un objet utilisé, et la porte de droite s'ouvre.",
         {{"Ouvrir la pause", {Action::Pause}, {}}, {"Objet rapide", {Action::MoveUp, Action::Interact}, {}, true}},
         Preview::Sac},
        {"om_balise", "Balises et vies",
         "Balise allumée : tes cœurs sont rendus, et tu repartiras d'ici. Plus de cœurs : une vie en moins. Plus de vies : retour "
         "au Seuil, la moitié de la bourse perdue, et ton sac t'attend où tu es tombée. Ici, l'essai reprend du début.",
         {},
         Preview::Lantern},
        {"om_creature", "Regarde son cœur",
         "Ici, chaque créature prévient : son cœur gonfle et blanchit juste avant l'attaque. Bouge à ce moment-là ! Leur contact, lui, blesse "
         "sans prévenir. Les pousses de la Marcotte jaillissent sous tes pieds : écarte-toi, puis frappe.",
         {{"Sauter", {Action::Jump}, {}}, {"Attaquer", {Action::Attack}, {}}},
         Preview::Annonce},
        {"om_vif", "Le vif et les armures",
         "En haut de l'écran, la goutte et sa barre : c'est le vif. Chaque salle nouvelle et chaque créature vaincue la remplissent. "
         "Avec 4 vifs, forge une "
         "armure près d'une balise allumée : pause, onglet « Sac ». Une plaque encaisse un coup à la place d'un cœur.",
         {},
         Preview::Vif},
        {"om_pouvoir", "Tes pouvoirs, un par un",
         "Dans l'Outremonde, tu commences sans tes pouvoirs : des tablettes te les rendent un par un, pour de bon. Choisis ceux que tu portes, quatre au plus : pause, onglet « Pouvoirs ». Voici le Dash, "
         "prêté pour cet essai : fonce dans le mur de cristal !",
         {{"Dash", {}, "dash"}},
         Preview::Dash},
        {"om_seuil", "Au Seuil et au-delà",
         "Derrière l'anneau, le Seuil : l'Épicerie, la Brocante et ta base à meubler. Ton compagnon t'y aide, ton bestiaire se "
         "remplit à chaque rencontre, et tout au fond une gardienne garde une forme nouvelle pour toi.",
         {},
         Preview::Seuil},
    };
    return v;
}

const Card* card(const std::string& id) {
    for (const auto* v : {&cards(), &outremondeCards()}) {
        auto it = std::find_if(v->begin(), v->end(), [&](const Card& c) { return c.id == id; });
        if (it != v->end()) return &*it;
    }
    return nullptr;
}

std::vector<std::string> levelCards(const LevelData& level) {
    std::vector<std::string> out;
    for (const LevelEvent& e : level.events)
        for (const EventAction& a : e.actions) {
            if (a.type != "tutorial") continue;
            std::string id = jstr(a.params, "card");
            if (!id.empty() && std::find(out.begin(), out.end(), id) == out.end()) out.push_back(std::move(id));
        }
    return out;
}

const std::vector<std::string>& learnt() {
    static const std::vector<std::string> v = {
        "Se déplacer et sauter", "Sauter plus haut, double saut", "Rebondir sur les champignons", "Ramasser les éclats",
        "Attaquer",              "Utiliser un pouvoir : la Ruée", "Voyager en bulle",             "Repartir d'une lanterne",
        "Vaincre un gardien",
    };
    return v;
}

// 2.62.2: seen / not seen only (an existing player who never saw it gets it once too).
bool due(const Progression& p) { return p.tutorial.empty() || p.tutorial == "before"; }

std::optional<LevelData> loadLevel(std::string* error) {
    const fs::path file = Paths::dataDir() / kLevelFile;
    auto j = FileUtil::loadJson(file);
    if (!j) {
        if (error) *error = "fichier introuvable : " + Paths::toUtf8(file);
        return std::nullopt;
    }
    return LevelData::fromJson(*j, error);
}

}  // namespace cosmic::tutorial
