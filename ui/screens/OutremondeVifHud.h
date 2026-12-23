#pragma once

// L'Outremonde, le vif: its bar on the HUD, beside the block of the lives and the purse (OutremondeHud.h). Numbers and
// drawings only. One function decides where it goes: what reserves its room and what draws it never disagree.

#include <vector>

#include "engine/core/Math.h"

namespace cosmic {
class GameWorld;
class UIContext;
}  // namespace cosmic

namespace cosmic::outremonde {

/// Where the bar goes, its scale, and whether only the drop, the reserve and the plates are left. Empty zone: nothing to draw.
struct VifPlace {
    Rect zone;
    float k = 1.0f;
    bool reduite = false;
};
/// The bar's place around `bloc` (its zone on the screen), off the rects of `evite`: the first free one of six, empty when
/// there is none, or while no point was won.
VifPlace vifPlace(UIContext& ui, const GameWorld& w, const Rect& bloc, float k, const std::vector<Rect>& evite);
void vifDessiner(UIContext& ui, const GameWorld& w, const VifPlace& p, float time);

}  // namespace cosmic::outremonde
