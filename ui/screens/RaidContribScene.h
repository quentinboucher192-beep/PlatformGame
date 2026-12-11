#pragma once

// 2.142: « Contributions » outside a raid's pause (docs/RAIDS.md « Le tableau des contributions par boss »): the same board
// as the pause's tab (ui/online/ContribBoard), opened from the Dôme of L'Horloger (its button « Contributions »). Online:
// GET /raids/events/{id}/contributions (my clan's groups, every boss: validated data only), every 10 s; the administrators'
// local test of the Dôme: the worlds' repairs and the guardians' states of the session (no player's numbers outside a world:
// said so). Keyboard (↑ ↓, ← → on a choice, Échap), gamepad (stick, B) and mouse.

#include <memory>
#include <string>

namespace cosmic {

class GameServices;
class Scene;

struct RaidContribSetup {
    std::string eventId;  // "": the administrators' local test
    std::string raid = "asterion";  // « asterion », « horloger »
};
std::unique_ptr<Scene> makeRaidContributions(GameServices& g, RaidContribSetup setup);

}  // namespace cosmic
