#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Paths.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/enemies/EnemyPackage.h"

namespace cosmic {

class ContentDatabase;

/// 2.150: a campaign level an entity revision republished, with the administrator's choice about its records
/// (the manifest's `levels: [{level_id, records}]`; docs/online/ENEMY_REVISIONS.md).
struct EnemyLevelRecords {
    std::string levelId;
    bool reset = true;  // "reset": new boards (the old ones archived); "keep": the bests carried over
};

/// A revision of a native enemy published online by an administrator (2.45, ADMINISTRATION ›
/// Ennemis, docs/online/ENEMY_REVISIONS.md): its definition file, downloaded from Cosmic Online.
struct EnemyRevisionFile {
    std::string enemyId;
    int revision = 0;
    std::string sha256;  // of the file's bytes
    int64_t size = 0;
    std::string minGameVersion;
    std::string path;  // where to download it (server path)
    /// An entity made online by an administrator (docs/ENEMY_FORMAT.md), not a native: checked with every rule
    /// of an import, its animation and its sheet with it.
    bool created = false;
    std::string name;       // its name (the manifest's)
    std::string animation;  // its animation (an asset of the game, or one of its own: animations/online/…)
    /// 2.150 (the modal « Nouvelles entités natives »): the entity's current revision in the manifest, and the
    /// records choice of the campaign levels this revision republished. `levelsListed`: the server gave the list
    /// (a server before 2.150 does not: the choice is unknown, never guessed).
    int current = 0;
    std::vector<EnemyLevelRecords> levels;
    bool levelsListed = false;
};

/// The `levels` of a manifest's revision (2.150): the well-formed entries (a campaign level's id, "reset" or "keep"),
/// at most 200; `listed`: the field is a list. Anything else is skipped (a game before 2.150 ignores the field).
std::vector<EnemyLevelRecords> parseLevelRecords(const Json& revision, bool* listed = nullptr);

/// An animation or a sheet of an entity made online (named after the entity and its SHA-256), as the manifest
/// lists it: kept in <user>/online/enemy_assets/<path>.
struct EnemyAssetFile {
    std::string path;     // "animations/online/<id>_<sha12>.json", "sprites/enemies/online/<id>_<sha12>.png"
    std::string kind;     // "animation" or "sprite"
    std::string sha256;
    int64_t size = 0;
    std::string url;      // where to download it (server path)
    std::string texture;  // an animation: its sheet's path
};

/// What checking an entity made online found (any thread): its definition read, or why it is refused.
struct CreatedEnemyCheck {
    bool ok = false;
    std::string error;
    EnemyDefinition def;
};

/// The enemy revisions kept on this computer (<user>/online/enemies/): the last manifest read
/// (GET /enemies/revisions) and the definitions downloaded and checked (SHA-256 of the bytes =
/// the server's, the game's format, this id, a native of this game). Every revision is kept:
/// a campaign level revision names the revisions it plays (its binding), and an older level
/// revision (a challenge, a replay) keeps playing the definitions it was published with. They
/// are never global: ContentDatabase::enemyFor() gives them to the levels bound to them only.
/// Works offline after one reading; a revision made for a newer game is ignored.
class EnemyRevisionStore {
public:
    explicit EnemyRevisionStore(fs::path dir = {}) : dir_(std::move(dir)) {}
    void setDir(fs::path dir) { dir_ = std::move(dir); }
    const fs::path& dir() const { return dir_; }
    /// Reads index.json (nothing kept when it is missing or unreadable).
    void load();
    bool save() const;

    /// The manifest just received from `server`: kept, and the revisions this game does not have
    /// yet are returned, to download then install(). A revision for a newer game, or of an enemy
    /// that is not a native of this game, is skipped. Another server than the one of the files
    /// kept: they are forgotten (its revision numbers are its own), the content too.
    std::vector<EnemyRevisionFile> applyManifest(const Json& data, const std::string& server, ContentDatabase& content, const std::string& gameVersion);
    /// Checks a downloaded definition and keeps it (online/enemies/<id>-<revision>.json); the
    /// content gets it at once. On failure nothing is kept and `error` says why.
    bool install(ContentDatabase& content, const EnemyRevisionFile& f, const std::string& bytes, std::string* error = nullptr);
    /// Gives the content every revision kept for `server` (startup, offline too; again after each
    /// reading). A damaged file, or one made for a newer game, is skipped. Returns how many.
    int applyTo(ContentDatabase& content, const std::string& server, const std::string& gameVersion) const;
    /// 2.10x: the animations and sheets of the entities made online, as the last manifest lists them, that
    /// this computer does not have (or whose file changed).
    std::vector<EnemyAssetFile> missingAssets() const;
    /// The asset of the last manifest at `path` (nullopt: unknown).
    std::optional<EnemyAssetFile> manifestAsset(const std::string& path) const;
    /// Where the assets of the entities made online are kept (mounted by ResourceManager).
    void setAssetsDir(fs::path dir) { assetsDir_ = std::move(dir); }
    const fs::path& assetsDir() const { return assetsDir_; }
    /// Checks a revision of an entity made online with every rule of an import (EnemyPackage): its definition
    /// (SHA-256 of the server's), its animation and its sheet (`downloaded`: path -> bytes just downloaded,
    /// checked against the manifest's SHA-256; the others read from the disk, checked again). The assets
    /// downloaded are written (their names hold their SHA-256: never replaced). Any thread.
    static CreatedEnemyCheck checkCreated(const EnemyRefs& refs, const EnemyRevisionFile& f, const std::string& definition,
                                          const std::map<std::string, std::string>& downloaded, const std::map<std::string, EnemyAssetFile>& manifest,
                                          const fs::path& assetsDir);
    /// Keeps a revision checked by checkCreated (main thread): its file, the index, the content.
    bool keepCreated(ContentDatabase& content, const EnemyRevisionFile& f, const std::string& definition, EnemyDefinition def,
                     std::string* error = nullptr);
    /// Assets this game published itself (ADMINISTRATION › Ennemis): kept in the index like the manifest's until
    /// the next reading of the manifest lists them.
    void noteAssets(const std::vector<EnemyAssetFile>& assets);
    static Json assetToJson(const EnemyAssetFile& f);
    static std::optional<EnemyAssetFile> assetFromJson(const Json& j);
    /// The entities made online kept for `server` (id -> name).
    std::map<std::string, std::string> createdEnemies(const std::string& server) const;
    /// The entities made online then deleted (the manifest's `deleted`, and those this game deleted itself): their
    /// files kept for the level versions that hold them, the content told (ContentDatabase::setDeletedEnemies).
    std::set<std::string> deletedEnemies() const;
    void noteDeleted(ContentDatabase& content, const std::string& id);
    /// The assets of the last manifest (path -> file), for checkCreated.
    std::map<std::string, EnemyAssetFile> manifestAssets() const;

    /// The current revision online of a native enemy (0: the game's own definition), as the last
    /// manifest of `server` says.
    int currentRevision(const std::string& enemyId, const std::string& server) const;
    /// Every current revision online (enemy id -> revision), as the last manifest of `server` says.
    std::map<std::string, int> currentRevisions(const std::string& server) const;

    /// A definition file as the game reads it: the enemy format, of `enemyId`, a native of this
    /// game. nullopt (and `error`) otherwise.
    static std::optional<EnemyDefinition> parseDefinition(const ContentDatabase& content, const std::string& enemyId, const std::string& text,
                                                          std::string* error = nullptr);

private:
    fs::path fileOf(const std::string& enemyId, int revision) const;
    void forget(ContentDatabase& content);
    /// Gives the content the current revision of each entity made online (the newest kept when it is not).
    void applyCreated(ContentDatabase& content) const;

    fs::path dir_;
    fs::path assetsDir_;
    /// {"format", "server", "current": {id: revision}, "files": {"<id>:<revision>": {enemy_id,
    ///  revision, sha256, size, min_game_version, created}}, "created": {id: name},
    ///  "assets": {path: {kind, sha256, size, url, texture}} (the last manifest's)}
    Json index_ = Json::object();
};

}  // namespace cosmic
