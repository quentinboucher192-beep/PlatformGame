#pragma once

// L'Outremonde, étape 3: the forms and the world — which forms the guardians beaten have given, and the objects only
// a form passes (a crack, a wire, soft earth: game/outremonde/FormesEntities.cpp).

#include "game/outremonde/Outremonde.h"

namespace cosmic::outremonde {

/// The forms won so far: one per room that gives a form (Room metadata « forme ») whose guardians — the bosses the
/// level `built` (as generated, before the save is applied) places in that room — are all in `save.taken`.
/// Hung on the room, never on a boss' id: a guardian replaced by another creature gives the same form.
uint16_t formesEarned(const LevelData& built, const Layout& layout, const Save& save);

/// The forms a room of this world gives (beaten or not): a save owns no other (one edited by hand, or of a world
/// that gave more).
uint16_t formesOffered(const LevelData& built);

}  // namespace cosmic::outremonde
