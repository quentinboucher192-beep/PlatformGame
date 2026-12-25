#pragma once

// L'Outremonde, étape 2: its piece of the HUD, in place of the campaign's count of shards — the lives, the shards toward
// the next life, the purse; and the bar of objects under the powers. Measured before it is drawn: nothing overlaps, in French or in English.

#include <string>
#include <vector>

#include "engine/core/Math.h"

namespace cosmic {
class GameWorld;
class UIContext;
}  // namespace cosmic

namespace cosmic::outremonde {

inline constexpr const char* kHudSheet = "ui/outremonde_hud.png";
enum HudIcon { IconVie = 0, IconEclats = 1, IconBourse = 2 };  // the sheet's cells 3 and 4 are not drawn
/// The cell of a HUD icon at `time` (UIContext::icon(kHudSheet, cell, kIconCell, …)).
int hudCell(HudIcon icon, float time);
/// A cell of one of the step's sheets (kIconSheet, kHudSheet: rows of kIconFrames frames of kIconCell pixels), in `dst`.
void icone(UIContext& ui, const char* sheet, int cell, const Rect& dst, Color tint = Color::white());
/// « 1 240 »: a count of shards, its thousands apart.
std::string nombre(int n);

/// The room the block takes, centred on `o.x`, its top at `o.y` (Hud::area), and the block itself; both with the bar of the
/// vif (OutremondeVifHud.h), which keeps off `evite`.
Rect hudZone(UIContext& ui, const GameWorld& w, Vec2 o, float k, const std::vector<Rect>& evite = {});
void hudDessiner(UIContext& ui, const GameWorld& w, Vec2 o, float k, float time, const std::vector<Rect>& evite = {});

/// The bar of objects (docs/OUTREMONDE.md « La barre d'objets »), under the powers (Hud::drawPowers): its size, then the
/// bar itself, its top left at `o` — five slots, the key of each, how many are left, the chosen one's name and keys.
Vec2 barreTaille(UIContext& ui, float k);
void barreDessiner(UIContext& ui, const GameWorld& w, Vec2 o, float k, float time);

}  // namespace cosmic::outremonde
