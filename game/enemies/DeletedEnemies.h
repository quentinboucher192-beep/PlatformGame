#pragma once
// The entities made online then deleted by an administrator (ADMINISTRATION › Ennemis, « Supprimer… »,
// docs/ENEMY_FORMAT.md § 1): where a level places one, and a player's own level without them (the level editor
// removes them once, when the level is opened, and says which objects went: « N objets retirés : entité
// supprimée »). The level versions published online that hold one get their next version from the server
// (server/src/enemyDeletion.ts); their older versions keep playing it.

#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "game/levels/LevelData.h"

namespace cosmic {

class ContentDatabase;

/// The objects of a level that place `enemyId` (an "enemy" object naming it).
int objectsPlacing(const LevelData& level, const std::string& enemyId);

/// An object removed from a player's level: its id, the entity it placed (and its name when the game still has
/// it), where it was.
struct RemovedEnemyObject {
    std::string objectId;
    std::string enemyId;
    std::string enemyName;
    Vec2 at;
};

/// Removes from `level` every object placing an entity `content` says is deleted, and returns them (empty: the
/// level is unchanged).
std::vector<RemovedEnemyObject> removeDeletedEnemies(LevelData& level, const ContentDatabase& content);

/// The level without the objects placing `enemyId` (the next version of a level online, prepared by the
/// administrator's game: the server checks it is exactly that).
LevelData withoutEntity(const LevelData& level, const std::string& enemyId);

}  // namespace cosmic
