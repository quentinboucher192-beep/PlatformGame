#pragma once
// Les passages cachés (docs/OUTREMONDE.md « Les passages cachés »): a passage that only a form passes, with the prop
// « camoufle », is drawn as the rock of its room (TerrainRenderer bakes its cells with the solid next to it, so its edges
// and joints run on as if it were that solid) until its form opens it or goes through it. The only clue left: now and
// then, a thread of dust carried out of it by a draught (bubbles under water), on the sides it opens on. Display only:
// nothing here is in the simulation (the particles have their own random numbers, update() runs once per frame).

#include <cstdint>
#include <string>

#include "engine/core/Math.h"

namespace cosmic {

class GameWorld;
class LevelEntity;

namespace camo {

/// The objects that may be camouflaged (the passages of the forms: crevice, soft_earth, om_battant, cracked_wall,
/// om_grille, om_poussiere, and the Boule's gutter om_gouttiere): the level editor shows their « camoufle » box.
bool camouflable(const std::string& type);
/// Those of them drawn as rock (TerrainRenderer): the walls — not the gutter, a line nobody stands on, which is simply
/// not drawn until a Boule rides it (rock there would tell of a wall that is not).
bool bakedAsRock(const std::string& type);

/// Where the clue of a camouflaged passage comes from: up to four sides of its box that open on the room.
struct Hint {
    int sides = 0;         // how many of `at`/`dir` are set (0: nothing to show)
    Vec2 at[4], dir[4];    // the middle of an open side (world px), and outward
    bool wet[4] = {false, false, false, false};  // that side opens under a liquid: bubbles
    float wait = 0.0f;     // s before the next thread
    uint32_t seed = 0, count = 0;
};

/// Its open sides, from the level's solids (read once, at init). A box that opens on no side gets none.
Hint hintFor(GameWorld& w, const LevelEntity& e);
/// Called from the object's update() while it is camouflaged: a thread of dust (or bubbles) every 5 to 9 s, near the
/// players only (out of sight nobody would see it).
void tick(GameWorld& w, const LevelEntity& e, Hint& h, float dt);

}  // namespace camo
}  // namespace cosmic
