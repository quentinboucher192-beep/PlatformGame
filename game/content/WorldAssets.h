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
};

/// A level's files (packaging/DependencyCollector: its objects, its enemies and what they summon, its terrain's tiles,
/// its background, its sounds), less what every run loads anyway (DependencyCollector::coreRuntimeAssets) and the sheets
/// of a boss's phases after its second (prefetchNextPhases reads each one when the boss reaches the phase before).
WorldAssets levelAssets(const ContentDatabase& content, ResourceManager& res, const LevelData& level);
/// Every one of them prefetched (unknown files ignored).
void prefetchAssets(ResourceManager& res, const WorldAssets& assets);
/// The sheets of the next phase of each boss of `world` (alive) not asked for yet: prefetched, noted in `asked`.
void prefetchNextPhases(ResourceManager& res, const GameWorld& world, std::set<std::string>& asked);

}  // namespace cosmic
