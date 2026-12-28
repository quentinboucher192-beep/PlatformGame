#pragma once

// L'Outremonde, 2.228 (docs/OUTREMONDE_VOYAGE.md « Éditer une salle »): an administrator edits one room of the world in
// the level editor (pause › Carte › Mode admin › « Éditer cette salle ») and sends it to Cosmic Online as a touch-up
// (« retouche », POST /outremonde/retouches). The site shows it at once; tools/levelgen/outremonde.py puts it back in the
// world each time it is built (data/outremonde/retouches/), and the players get it with the next world published.
// A room's objects are those whose centre it holds (Layout::roomAt): the same rule for the game, the server and the
// generator.

#include <string>

#include "engine/core/Json.h"
#include "game/levels/LevelData.h"
#include "game/outremonde/Outremonde.h"

namespace cosmic::outremonde {

/// The locked layer of the rock and the bridges of the rooms around, touching the room: seen in the editor (and its
/// test), never sent.
inline constexpr const char* kRetoucheAutour = "retouche_autour";
/// The start added for the editor's test when the room has none (at its arrival): never sent.
inline constexpr const char* kRetoucheDepart = "retouche_depart";

/// Room `room` of `world` (as built: no save applied) as a level of its own, to edit: its objects, the events they
/// start, the rock and bridges around (kRetoucheAutour), a start. `metadata.retouche` names the room and its box.
/// An index out of the layout: an empty level.
LevelData salleAEditer(const LevelData& world, const Layout& layout, int room);
/// The objects of `edited` (made by salleAEditer) whose centre has left the room: they would be another room's.
std::vector<std::string> horsDeLaSalle(const LevelData& edited);
/// What is sent of `edited`: {room, rect, objects, events}; what is only around, and the start added, left out; the
/// events whose source is no longer there too.
Json retoucheDe(const LevelData& edited);

}  // namespace cosmic::outremonde
