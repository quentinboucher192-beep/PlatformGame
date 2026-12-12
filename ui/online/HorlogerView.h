#pragma once
// Raid 2 « L'Horloger » (docs/HORLOGER.md): what the raid's screen shows of a world, display only (nothing of the simulation
// reads it): its missions over the world (the pieces and their carriers, the keys and their springs, the plates and the
// lever, the defended mechanisms and their bars), the central mechanism at the bottom of the well (its gears coming back with
// the repair, turning once it is whole), the repair on the balcony of every floor, the portal (shut: what it waits for; open:
// its light); its pills measured and kept inside the screen; the HUD's repair bar; the lines of « Ce qu'il reste à faire ».

#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "ui/online/RaidHud.h"

namespace cosmic {

class GameWorld;
class ResourceManager;
class UIContext;
struct WorldView;
namespace raid {
class RaidRun;
}

namespace horlogerview {

/// The world's missions, its well and its portal over the world (under the HUD).
void drawWorld(UIContext& ui, ResourceManager& res, const raid::RaidRun& run, const GameWorld& w, const WorldView& view, float clock);
/// Les Archives Figées: their registers (drawWorld draws them): the book on its lectern, the sketch it shows while someone
/// reads it, each lever's rank and hour (while it is read, or for good once another group transcribed it), its door's pill.
void drawRegisters(UIContext& ui, ResourceManager& res, const raid::RaidRun& run, const GameWorld& w, const WorldView& view, float clock);

/// The HUD's repair bar (in the place of the shared health of a boss: Paramètres › HUD › « Raids »): the world's repair for
/// every group (gold: done by the others, green: by this group), its title, its missions and its boss on the line under it.
struct RepairBar {
    float repair = 0.0f;  // 0 to 1
    float own = 0.0f;     // this group's part of it (missions done by this instance)
    std::string title, value, sub;
    bool whole = false;
};
RepairBar repairBar(const raid::RaidRun& run);
void drawRepairBar(UIContext& ui, const Rect& r, float k, const RepairBar& b);

/// The missions of the zone shown, as lines of « Ce qu'il reste à faire » (their progress, what they wait for). 2.142.2: only
/// those not done (none left: no line, not even the repair's), those of the floor of `me` (the player's place) first.
std::vector<raidhud::Line> missionLines(const raid::RaidRun& run, const GameWorld& w, const Vec2* me = nullptr);
/// The pill drawn over a point of the world (its text measured, smaller then shortened, kept in the screen, never under the
/// HUD's panels nor over another pill: under its point or a step higher, else not drawn); its box (empty: not drawn).
Rect pillOver(UIContext& ui, const Rect& over, const std::string& text, Color fill, Color ink);
/// The HUD's panels the pills keep off (the scene's, as drawn at its last frame).
void avoid(const std::vector<Rect>& hud);
/// 2.129: the pills drawn this frame (by drawWorld): the bosses' floating bars keep off them.
const std::vector<Rect>& drawn();

}  // namespace horlogerview
}  // namespace cosmic
