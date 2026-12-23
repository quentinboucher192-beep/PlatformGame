#pragma once

// L'Outremonde, « le vif » (docs/OUTREMONDE.md): the panel « Armure » opened from the tab « Sac » of the pause — Nova and her
// plates, the armours, what they cost. Every choice is an order given to the game (GameScene::outremondeOrder), and what
// is refused, with its reason, comes from the game too (Partie::refusVif).

#include <memory>

#include "engine/core/Scene.h"

namespace cosmic {

class GameServices;
class GameScene;

/// Over the pause: the world waits under it.
std::unique_ptr<Scene> makeOutremondeArmure(GameServices& g, GameScene& game);

}  // namespace cosmic
