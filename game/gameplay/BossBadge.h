#pragma once

#include <string>
#include <vector>

#include "engine/core/Math.h"

namespace cosmic {

class Renderer;
class ResourceManager;
struct EnemyDefinition;

/// Badge of a boss: a hexagon framing its portrait (a frame of its own sprite, so every
/// boss looks different) or the symbol chosen in the enemy editor ("Aspect"). Drawn on the
/// level progress bar, in the enemy editor and in the level editor's inspector.
namespace BossBadge {
const std::vector<std::string>& icons();       // "portrait", "crown", "skull"...
const std::vector<std::string>& iconLabels();  // French names
Color color(const EnemyDefinition& d);
/// `radius`: inner radius in pixels. `defeated` greys it and crosses it out.
/// portrait (2.189): the boss itself whatever its bar icon (a list of bosses: who it is, not its symbol on the bar).
void draw(Renderer& r, ResourceManager& res, const EnemyDefinition& d, Vec2 center, float radius, bool defeated, float time,
          bool portrait = false);
/// 2.189: the creature itself in `box` (the first image of its idle, its visible pixels, fitted): false without its picture
/// yet (not decoded: drawn a few frames later). Any enemy, a boss or not (ADMINISTRATION › Ennemis lists them so).
bool drawPortrait(Renderer& r, ResourceManager& res, const EnemyDefinition& d, const Rect& box, Color tint = Color::white());
}  // namespace BossBadge

}  // namespace cosmic
