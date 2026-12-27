#pragma once

#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Paths.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/levels/LevelData.h"
#include "game/planets/PlanetData.h"
#include "game/powers/PowerDefinition.h"

namespace cosmic {

enum class ContentSource { Builtin, User, Package };
const char* contentSourceLabel(ContentSource s);

struct LevelEntry {
    std::string id;
    std::string name;
    std::string description;
    std::string planet;
    std::string author;
    int difficulty = 1;
    /// 2.143: an EXTRÊME level with one life (LevelData: `extreme && oneLife()`), read with the rest of the catalogue: the
    /// screens that list levels never read a level's whole file for its frame or its badge.
    bool extreme = false;
    std::vector<std::string> relics;  // 2.172: its relics' ids, left to right (read with the catalogue)
    fs::path path;
    ContentSource source = ContentSource::Builtin;
    std::string packageId;
    fs::path assetRoot;        // assets folder mounted while playing / editing (packages)
    std::string assetPackage;  // user copy of an imported level: package providing its assets
    /// 2.45: the file shipped with the game when `path` is a campaign revision published
    /// online by an administrator and downloaded from Cosmic Online ("" otherwise).
    fs::path bundledPath;
};

struct PackageInfo {
    std::string id;
    std::string name;
    std::string author;
    std::string version;
    std::string levelId;
    std::string installedAt;
    fs::path root;
};

/// Registry of every piece of game content: planets, levels, enemies, powers and
/// particle effects, from the installation (built-in), the user folder (editor
/// creations) and imported packages.
class ContentDatabase {
public:
    /// Called first by every function below that changes the content (reload, levels, entities, packages): the
    /// game waits there for a reading of the content still under way on another thread (NewsCenter::finishScan),
    /// so that it never reads a list while it changes.
    std::function<void()> beforeChange;
    void reload();

    // Planets
    std::vector<const PlanetData*> planets() const;
    const PlanetData* planet(const std::string& id) const;
    /// The planets of the campaign (levels to play, no teaser) in the order they are
    /// played: each after the planets (or the level's planet) its `unlock` waits for, the
    /// easiest first among those open at the same time, then the nearest to the star.
    std::vector<const PlanetData*> campaignPlanets() const;

    // Levels
    std::vector<const LevelEntry*> levels() const;
    /// The campaign of a planet: only the levels its planet file declares, in that order.
    /// Levels made in the editor or imported alone stay in the WORKSHOP even when their
    /// "planet" field names this planet (it only chooses their look).
    std::vector<const LevelEntry*> levelsForPlanet(const std::string& planetId) const;
    /// Planet whose campaign lists this level ("" = a WORKSHOP level).
    std::string campaignPlanetOf(const std::string& levelId) const;
    const LevelEntry* level(const std::string& id) const;
    std::optional<LevelData> loadLevel(const std::string& id, std::string* error = nullptr) const;
    /// 2.166: the times of a campaign level's medals published apart from its revisions (Cosmic Online): loadLevel
    /// gives them instead of its file's (null: its file's again). Its file and its fingerprints stay as they are.
    void setMedalTimes(const std::string& levelId, Json medals);
    Json medalTimes(const std::string& levelId) const;
    bool saveUserLevel(const LevelData& level);
    bool deleteUserLevel(const std::string& id);
    bool levelIdExists(const std::string& id) const { return level(id) != nullptr; }
    /// 2.45: a campaign level reads this file (a revision downloaded from Cosmic Online,
    /// game/online/CampaignRevisions.h) instead of its bundled one: same id, still a built-in
    /// level; its name and description come from that file. An empty path: the bundled file
    /// again. Kept across reload(). False for a level that is not a built-in one, or a file
    /// that is not a level of that id.
    bool setCampaignRevision(const std::string& levelId, const fs::path& file);
    /// The file the game shipped for this built-in level ("" for any other level).
    fs::path bundledLevelPath(const std::string& levelId) const;

    // Enemies. Native (built-in) definitions are the ones the campaign uses: they can be
    // placed in any level but never replaced; a user file or a package that reuses a native
    // id is ignored (the editor saves a copy under a new id instead).
    std::vector<const EnemyDefinition*> enemies() const;
    const EnemyDefinition* enemy(const std::string& id) const;
    bool isNativeEnemy(const std::string& id) const;
    /// Fails for a native id.
    bool saveUserEnemy(const EnemyDefinition& def);
    /// The player's own file of an entity only (false for a package's: it goes with its package). 2.165: a copy of a
    /// package's entity deleted gives back the package's version.
    bool deleteUserEnemy(const std::string& id);
    /// 2.165: `sourcePath` is one of the player's own entity files (Paths::userEnemiesDir), not a package's.
    static bool isUserEnemyFile(const std::string& sourcePath);
    /// A free id derived from `base` (slugified) that is not used by any enemy.
    std::string freeEnemyId(const std::string& base) const;

    // Enemy revisions (2.45, ADMINISTRATION › Ennemis, docs/online/ENEMY_REVISIONS.md): the
    // definitions of native enemies published online by an administrator. Never global: a
    // level of the campaign plays a revision only through its binding (`metadata.enemyRevisions`
    // of its file, {"<enemy id>": <revision>}, part of its fingerprint), so every revision of a
    // level keeps the definitions it was published with (records, replays, ghosts, challenges).
    // Any other level (community, the player's own, a campaign level without that binding)
    // plays the game's own definition (enemy()). Kept across reload(); thread-safe.
    /// Adds (or replaces) revision `revision` of the native enemy `def.id`. False for a
    /// non-native id or a revision below 1. `created`: a revision of an entity made online by an
    /// administrator (never a native's id).
    bool setEnemyRevision(int revision, EnemyDefinition def, bool created = false);
    void removeEnemyRevision(const std::string& id, int revision);
    const EnemyDefinition* enemyRevision(const std::string& id, int revision) const;
    /// The binding of a level: {} unless it is a built-in level (campaign); only native ids. 2.224: L'Outremonde's
    /// own files (ids « outremonde », « outremonde_antichambre », never a level of the content) play setNativeCurrent's.
    std::map<std::string, int> enemyBindingOf(const std::string& levelId, const Json& metadata) const;
    std::map<std::string, int> enemyBindingOf(const LevelData& level) const { return enemyBindingOf(level.id, level.metadata); }
    /// The definition `id` plays with this binding: the bound revision (nullptr when this game
    /// does not have it), else the game's own definition.
    const EnemyDefinition* enemyFor(const std::string& id, const std::map<std::string, int>& binding) const;
    const EnemyDefinition* enemyFor(const std::string& id, const LevelData& level) const { return enemyFor(id, enemyBindingOf(level)); }

    // Entities made online by an administrator (ADMINISTRATION › Ennemis: « Créer », « Dupliquer »,
    // « Importer », docs/ENEMY_FORMAT.md): published on Cosmic Online, downloaded by every game. Their
    // revisions are kept with the natives' (setEnemyRevision(…, true)); the current one is what every
    // level not bound to another revision plays (enemy(), enemies()); a campaign level bound to one of
    // them plays that one, as for a native. Their animation and sheet are assets of
    // <user>/online/enemy_assets (always mounted). Read-only for the players. Kept across reload();
    // thread-safe.
    /// `id` made online, playing `revision` (which must have been given). False for a native's id.
    bool setCreatedEnemy(const std::string& id, int revision);
    bool isCreatedEnemy(const std::string& id) const;
    /// Its current revision (0: not an entity made online).
    int createdRevision(const std::string& id) const;
    std::vector<std::string> createdEnemies() const;
    /// Every entity made online forgotten, with its revisions (another server).
    void forgetCreatedEnemies();
    /// 2.224: each native's current revision online (given before: setEnemyRevision), what L'Outremonde plays.
    void setNativeCurrent(std::map<std::string, int> current);
    /// A native, or an entity made online: its definition comes from Cosmic Online's revisions.
    bool isOnlineEnemy(const std::string& id) const { return isNativeEnemy(id) || isCreatedEnemy(id); }
    /// Entities made online then deleted by an administrator (« Supprimer… », docs/ENEMY_FORMAT.md): still
    /// played by the level versions that hold them (enemy(), replays), never listed (enemies(): the palettes,
    /// the lists) nor placed again. Kept across reload(); thread-safe.
    void setDeletedEnemies(std::set<std::string> ids);
    bool isDeletedEnemy(const std::string& id) const;
    std::set<std::string> deletedEnemies() const;

    // Powers (native powers cannot be replaced by packages either)
    std::vector<const PowerDefinition*> powers() const;
    const PowerDefinition* power(const std::string& id) const;
    bool isNativePower(const std::string& id) const { return nativePowers_.count(id) > 0; }

    // Effects (particle presets) merged from every source
    const Json& effects() const { return effects_; }
    const Json& playerConfig() const { return playerConfig_; }

    // Packages
    const std::vector<PackageInfo>& packages() const { return packages_; }
    const PackageInfo* package(const std::string& id) const;
    bool removePackage(const std::string& id);

private:
    void loadPlanetsFrom(const fs::path& dir, const fs::path& assetRoot);
    void loadLevelFile(const fs::path& file, ContentSource src, const std::string& pkg, const fs::path& assetRoot);
    bool applyCampaignRevision(LevelEntry& e, const fs::path& file);
    /// A user level copied from an imported package keeps using that package's assets.
    void resolveAssetPackage(LevelEntry& e) const;
    void loadEnemiesFrom(const fs::path& dir, ContentSource src, const fs::path& assetRoot);
    void loadPowersFrom(const fs::path& dir, bool native);
    void loadEffectsFrom(const fs::path& dir, bool native);
    void loadPackage(const fs::path& root);

    std::map<std::string, PlanetData> planets_;
    std::map<std::string, LevelEntry> levels_;
    std::map<std::string, fs::path> campaignRevisions_;  // level id -> downloaded revision (2.45)
    std::map<std::string, EnemyDefinition> enemies_;
    /// Enemy revisions published online (2.45): id -> revision -> definition. Guarded (a
    /// revision is prepared off the main thread while the game may download another one).
    std::map<std::string, std::map<int, EnemyDefinition>> enemyRevisions_;
    std::shared_ptr<std::mutex> enemyRevisionsMutex_ = std::make_shared<std::mutex>();
    std::map<std::string, Json> medalTimes_;                                            // 2.166: setMedalTimes
    std::shared_ptr<std::mutex> medalTimesMutex_ = std::make_shared<std::mutex>();  // loadLevel runs on workers too
    /// The entities made online and the revision each one plays (guarded by the same mutex).
    std::map<std::string, int> created_;
    std::map<std::string, int> nativeCurrent_;  // 2.224: setNativeCurrent (guarded by the same mutex)
    std::set<std::string> deleted_;  // entities made online then deleted (guarded by the same mutex)
    std::map<std::string, PowerDefinition> powers_;
    std::vector<PackageInfo> packages_;
    std::set<std::string> nativePowers_;
    std::set<std::string> nativeEffects_;
    Json effects_ = Json::object();
    Json playerConfig_ = Json::object();
};

}  // namespace cosmic
