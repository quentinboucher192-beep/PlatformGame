#pragma once
// 2.143 (docs/PERFORMANCE.md « Mémoire et chargements »), display only: what drawing a world is about to ask for, read
// off the main thread before it is drawn (ResourceManager::prefetch…) — a raid zone being entered — instead of when each
// enemy, boss or decor first appears (a texture read then cost 30 to 70 ms of a frame).

#include <set>
#include <string>
#include <vector>

namespace cosmic {

class ContentDatabase;
class GameWorld;
class ResourceManager;
struct LevelData;

struct WorldAssets {
    std::vector<std::string> animations;  // read with their sheet (and the visible boxes of its frames)
    std::vector<std::string> textures;     // images drawn as they are (pixel art)
    std::vector<std::string> sounds;       // effects (the music is read as it plays)
    /// 2.143.1: the sheets of the bosses' later phases (read when the phase before comes: prefetchNextPhases), pinned:
    /// once read, never given back while the zone is shown.
    std::vector<std::string> laterSheets;
};

/// A level's files (packaging/DependencyCollector: its objects, its enemies and what they summon, its terrain's tiles,
/// its background, its sounds), less what every run loads anyway (DependencyCollector::coreRuntimeAssets) and the sheets
/// of a boss's phases after its second (prefetchNextPhases reads each one when the boss reaches the phase before).
WorldAssets levelAssets(const ContentDatabase& content, ResourceManager& res, const LevelData& level);
/// Every one of them prefetched (unknown files ignored). 2.143.1: and pinned (ResourceManager::unpinAll at the next zone).
void prefetchAssets(ResourceManager& res, const WorldAssets& assets);
/// 2.143.1 (docs/PERFORMANCE.md « Mémoire et chargements »): what every world of a raid draws besides its level — Nova
/// and the shots (DependencyCollector::coreRuntimeAssets: its sheets, its effects, the HUD's icons), the raid's minimap,
/// contributions and gravity arrow — and `extra` (the player's suit): prefetched and pinned with the zone shown.
void prefetchRuntime(ResourceManager& res, const std::vector<std::string>& extra = {});
/// The sheets of the next phase of each boss of `world` (alive) not asked for yet: prefetched, noted in `asked`.
void prefetchNextPhases(ResourceManager& res, const GameWorld& world, std::set<std::string>& asked);

}  // namespace cosmic
