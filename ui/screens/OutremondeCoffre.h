#pragma once

// L'Outremonde, étape 2: the opening of a chest of the world (wood, iron, crystal), as the gifts open — the chest
// shakes, bursts open, and what it held rises from it. Display only: the world gave everything already.

#include <memory>
#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "engine/core/Scene.h"
#include "game/outremonde/Objets.h"

namespace cosmic {

class GameServices;
class GameScene;
class UIContext;

namespace outremondecoffre {

inline constexpr float kBoom = 1.1f;             // the chest bursts open
inline constexpr float kStagger = 0.12f;         // between two objects rising
inline constexpr float kReveal = kBoom + 0.95f;  // the texts and « Continuer » appear

/// Where everything stands for `n` objects, one under the other: the chest's name, the icons, each object's name and
/// how many under its icon, the chest (its base, `px` screen pixels per pixel of its sheet), « Continuer ».
struct Layout {
    Rect title, button;
    std::vector<Rect> icons, names, counts;
    Vec2 base;
    float px = 1.0f;
};
Layout layout(UIContext& ui, int n);

}  // namespace outremondecoffre

/// The opening of a chest of kind `sorte` that held `butin`, over the game: the world waits under it.
std::unique_ptr<Scene> makeOutremondeCoffre(GameServices& g, GameScene& game, const std::string& sorte, std::vector<outremonde::Pile> butin);

}  // namespace cosmic
