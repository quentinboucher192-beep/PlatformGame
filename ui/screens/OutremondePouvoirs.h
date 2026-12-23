#pragma once

// L'Outremonde, its powers (docs/OUTREMONDE_POUVOIRS.md): the tab « Pouvoirs » of the pause — the powers found, those Nova
// carries framed in gold, the tablets of this world still asleep. Nothing here changes the visit by itself: putting a
// power on or away is an order given to the game (GameScene::outremondeOrder, Commande::pouvoir).

namespace cosmic {

class GameServices;
class GameScene;
class PauseMenu;

/// What the pause keeps of the tab while it is open.
struct OutremondePouvoirsVue {
    int choisi = 0;  // the cell described under the grid: the powers found (Partie::trouves), then the sleeping tablets
    int avis = -1;   // Partie::avisCompte() when another cell was last shown: only a newer notice is shown
};

/// The name of the tab (PauseScene::tabs).
inline constexpr const char* kOutremondePouvoirsTab = "Pouvoirs";
/// The frame of a power carried: one row of kIconFrames frames of kIconCell pixels (tools/assetgen/outremonde_pouvoirs.py).
inline constexpr const char* kOutremondePouvoirsSheet = "ui/outremonde_pouvoirs.png";
/// The tablets, as the world shows them: a row of 8 frames per power (PowerDefinition::icon).
inline constexpr const char* kOutremondeTablettesSheet = "sprites/objects/power_unlock.png";
/// Columns of the grid (the keys go by rows: stops « pouv0 », « pouv1 »…).
inline constexpr int kOutremondePouvoirsCols = 10;

/// The tab « Pouvoirs » of the pause, in the room left of the tab.
void drawOutremondePouvoirs(GameServices& g, GameScene& game, PauseMenu& menu, OutremondePouvoirsVue& vue);

}  // namespace cosmic
