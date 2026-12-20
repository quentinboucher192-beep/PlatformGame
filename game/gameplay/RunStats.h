#pragma once

#include <map>
#include <set>
#include <string>

namespace cosmic {

/// Statistics of the current attempt (feeds records, medals and the results screen).
struct RunStats {
    int deaths = 0;
    int shards = 0;
    int totalShards = 0;
    int relics = 0;
    int totalRelics = 0;
    int secrets = 0;
    int totalSecrets = 0;
    int kills = 0;
    /// The same kills by enemy family ("ground", "robot", "flying"...): counted for the
    /// achievements only, never read by the simulation (2.24).
    std::map<std::string, int> familyKills;
    int totalEnemies = 0;
    int scoreBonus = 0;  // collectible / enemy values
    int damageTaken = 0;
    int tamed = 0;  // 2.155: creatures tamed (achievements only, never read by the simulation)
    // 2.167 (achievements only, never read by the simulation): what the rider did, the bosses beaten.
    std::set<std::string> tamedSpecies;  // the ids of the creatures tamed
    int dismounts = 0;                   // got off a mount, or lost it
    float mountFlight = 0.0f;            // seconds in the air on a flying mount
    int bossKills = 0;
    int mountedBossKills = 0;            // of them, beaten while the player rode
    std::set<std::string> powersUsed;
    std::set<std::string> secretIds;
    std::set<std::string> enemyIds;  // 2.180: the level's enemies beaten, each counted once in `kills`
    std::set<std::string> relicIds;  // 2.172: the relics taken (records only: the level's relics found, never read by the simulation)

    int collectibles() const { return shards + relics; }
    int totalCollectibles() const { return totalShards + totalRelics; }
    int collectiblePercent() const {
        int t = totalCollectibles();
        return t > 0 ? (collectibles() * 100) / t : 100;
    }
};

}  // namespace cosmic
