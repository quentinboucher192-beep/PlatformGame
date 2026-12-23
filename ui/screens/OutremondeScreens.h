#pragma once

// L'Outremonde, étape 2 (docs/OUTREMONDE.md « Vies et objets »): its screens — the bag, a tab of the pause, and a shop.
// Nothing here changes the visit by itself: every choice is an order given to the game (GameScene::outremondeOrder),
// which reaches the world through an input of the visit (InputFrame::command).

#include <memory>

#include "engine/core/Scene.h"

namespace cosmic {

class GameServices;
class GameScene;
class PauseMenu;

/// What the pause keeps of the bag while it is open.
struct OutremondeSacVue {
    int col = 0;      // the column the keys are on, in the row that has the focus
    int choisi = 0;   // the slot described under the grid
    int tenu = -1;    // the slot picked up, waiting for where it goes (-1: none)
    int avis = -1;    // Partie::avisCompte() when the tab was first drawn: only a newer notice is shown
    bool armure = false;  // the row « Armure » was chosen: the pause opens its panel (makeOutremondeArmure)
};

/// The name of the tab (PauseScene::tabs).
inline constexpr const char* kOutremondeSacTab = "Sac";
/// The tab « Sac » of the pause, in the room left of the tab. True when the pause has to close (the object used takes
/// Nova elsewhere: a stone of return).
bool drawOutremondeSac(GameServices& g, GameScene& game, PauseMenu& menu, OutremondeSacVue& vue);

/// A shop of the catalogue (its place in Catalogue::boutiques), over the game: the world waits under it.
std::unique_ptr<Scene> makeOutremondeBoutique(GameServices& g, GameScene& game, int boutique);

}  // namespace cosmic
