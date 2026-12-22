#pragma once

// L'Outremonde, le vif: what is drawn in the world around Nova — the plates of her armour turning around her, a plate that
// breaks or comes back, the effect of the armour, the grains of a victory. Display only: nothing here is written anywhere.

#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "game/outremonde/Vif.h"

namespace cosmic {
class GameWorld;
class ResourceManager;
struct RenderContext;
}  // namespace cosmic

namespace cosmic::outremonde {

/// Rows of kIconFrames frames of kIconCell pixels; the armours' icons (ArmureInfo::icone) follow these three.
inline constexpr const char* kVifSheet = "ui/outremonde_vif.png";
enum VifRang { VifGrains = 0, VifGoutte = 1, VifAnneau = 2 };

/// What is drawn around Nova and nothing else (dessinerVif goes through this list; the tests read it).
struct PlaqueVue {
    Vec2 centre;
    bool devant = false;
    bool petite = false;
};
std::vector<PlaqueVue> plaquesAutour(const GameWorld& w, float alpha, float time);
/// Called twice: before Nova is drawn (`devant` false), then after.
void dessinerVif(const GameWorld& w, RenderContext& ctx, bool devant);
/// A named frame of an armour's sheet (its .json is read once); nullptr when it is missing.
const Rect* cadreArmure(ResourceManager& res, Armure a, const std::string& nom);

}  // namespace cosmic::outremonde
