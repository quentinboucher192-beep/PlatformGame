#pragma once

// L'Outremonde, étape 4 (docs/OUTREMONDE.md « La base »): the screens of the base, over the game (the world waits
// under them) — the plot laid out (a piece of the bag, then a cell; a piece put down taken, moved or put away), a
// chest of the base (its slots and the bag's). Nothing here changes the visit by itself: every choice is an order
// given to the game (GameScene::outremondeOrder), which reaches the world through an input of the visit.

#include <memory>
#include <string>

#include "engine/core/Scene.h"

namespace cosmic {

class GameServices;
class GameScene;

/// An event of the world that asks for one of these screens (game/outremonde/BaseMonde.h: kBaseAmenager, kBaseCoffre).
bool outremondeBaseEvenement(const std::string& trigger);
/// The screen that event asks for.
std::unique_ptr<Scene> makeOutremondeBase(GameServices& g, GameScene& game, const std::string& trigger);
/// The shop's screen shows « Vendre » when this shop is the Brocante and the bag holds something it buys; the screen
/// where the player sells (order 20), over the shop's.
bool outremondeVenteOuverte(GameScene& game, int boutique);
std::unique_ptr<Scene> makeOutremondeVente(GameServices& g, GameScene& game);

}  // namespace cosmic
