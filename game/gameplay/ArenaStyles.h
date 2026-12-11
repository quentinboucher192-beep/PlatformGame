#pragma once

// Titan 20 / Horloger 4 (docs/RAIDS.md §51): the style of each gigaboss's arena, display only (never the simulation): the
// motif of the transition from the vestiaire into it (ui/screens/ArenaTransition), the doors that lead to it and those of its
// fight (DoorEntity::setStyle, tools/assetgen/characters/arena_art.py), the colours of its fight's title (Hud). The raids'
// fifteen gigaboss (Asterion's eight, the Horloger's seven), then the campaign's seven giga-boss.

#include <string>
#include <vector>

#include "engine/core/Math.h"

namespace cosmic {

class GameWorld;
struct LevelData;

constexpr int kArenaStyles = 22;
constexpr int kRaidArenaStyles = 15;  // the first fifteen: the raids' (their transition, their film)

/// The style of a gigaboss (its enemy id), -1: none.
int arenaStyleOf(const std::string& boss);
/// The gigaboss of a style (its enemy id), "" when out of range.
const char* arenaStyleBoss(int style);
/// The colours of its fight's title (the start of its fight, Hud::drawMessages): the text and its glow.
struct ArenaColors {
    Color title{255, 120, 140, 255};
    Color glow{255, 70, 90, 255};
};
ArenaColors arenaColors(int style);

/// The style of the gigaboss an object of `level` is (its « enemy »), -1: none.
int arenaStyleOfObject(const LevelData& level, const std::string& objectId);
/// Display only: these doors of `w` (object ids) drawn in `style` (DoorEntity::setStyle); any other object is left alone.
void styleDoors(GameWorld& w, const std::vector<std::string>& ids, int style);
/// Display only, at a world's load (GameWorld::load): the doors of each arena (« combat_zone ») whose waves list a giga-boss
/// with a style (the campaign's seven, a raid's) drawn in its style; they close at its fight's start as they always did.
void styleArenaDoors(GameWorld& w);

}  // namespace cosmic
