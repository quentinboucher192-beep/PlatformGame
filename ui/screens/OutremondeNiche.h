#pragma once

// L'Outremonde, étape 5: the screen of the niche (game/outremonde/Niche.h), opened over the world when Nova calls at
// the niche put down on her plot. Her hatched companions, who is along, what each one does; « Emmener » and the collar
// are orders riding on the input of a step (GameScene::outremondeOrder): the screen alone changes nothing.

#include <memory>

namespace cosmic {

class Scene;
class GameScene;
struct GameServices;

std::unique_ptr<Scene> makeOutremondeNiche(GameServices& g, GameScene& game);

}  // namespace cosmic
