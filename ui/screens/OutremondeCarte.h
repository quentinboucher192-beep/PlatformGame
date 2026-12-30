#pragma once

// L'Outremonde, la « Grande carte » (docs/OUTREMONDE_VOYAGE.md): a plan of the rooms entered, one rectangle each in the
// colour of its region, opened from the pause (tab « Carte »). Its tools are won by exploring; the first one, « Voyager »,
// jumps from balise to balise once a guardian is beaten. Nothing here changes the visit by itself: the travel is an order
// given to the game (GameScene::outremondeOrder, Ordre::Voyager), refused or accepted by the rules (Partie::refusVoyage).

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "engine/core/Scene.h"

namespace cosmic {

class GameServices;
class GameScene;

std::unique_ptr<Scene> makeOutremondeCarte(GameServices& g, GameScene& game);
/// 2.212, le mode admin de la pause (ui/screens/OutremondeAdmin.cpp): every room and boss of the world, a click away.
std::unique_ptr<Scene> makeOutremondeAdmin(GameServices& g, GameScene& game);

namespace outremonde::carte {

enum Direction { Droite = 0, Gauche = 1, Bas = 2, Haut = 3 };
/// The target an arrow jumps to from `courante` (-1: none that way): in a cone of 45° around the direction, the one with
/// the least « along + aside »; an empty cone: the same over the whole half-plane. Pure: every target of a layout is
/// reached from any other (tests « grande carte 4 »).
int cibleSuivante(const std::vector<Vec2>& points, int courante, Direction d);

/// What the screen drew last (tests): its parts, the rooms in the order a click tries them, the signs.
struct Trace {
    enum Signe { BaliseOuverte = 0, BaliseFermee = 1, BaliseVue = 2, Seuil = 3, Nova = 4 };
    struct Salle {
        int salle = -1;  // its place in the layout
        Rect r;
        bool visitee = false;
    };
    struct Marque {
        int salle = -1;
        Signe signe = Nova;
        Rect r;
    };
    Rect titre, onglet, pied, panneau, plan, bouton, fermer;
    std::vector<Salle> salles;
    std::vector<Marque> signes;
    int viseeSalle = -1;
    int viseeRang = -1;        // the balise aimed at: its rank, Partie::kVersSeuil, -1 none
    bool gagne = false;        // « Voyager » is won
    std::string refus;         // why the travel aimed at is refused ("": it is not)
    int aides = 0;             // the hints of the foot that had room
    uint64_t texteDe = 0, texteA = 0;  // TextRenderer::drawCount() before and after
    uint64_t images = 0;       // frames drawn since the game started
};
const Trace& trace();
/// The room of the trace a click at `p` aims at (-1: none).
int salleSous(const Trace& t, Vec2 p);
/// What the plan shows of a room of kind `kind` and region `region`: 2 entered (`visitee`: full; a hidden one in gold, in
/// « Secrets trouvés »), 1 known from a region's map read (`lues`: its outline), 0 nothing — a hidden room never entered
/// is not drawn, not even counted, whatever map was read.
int etatSalle(const std::string& kind, const std::string& region, bool visitee, const std::vector<std::string>& lues);

}  // namespace outremonde::carte

}  // namespace cosmic
