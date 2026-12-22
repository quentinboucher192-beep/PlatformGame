#pragma once
// The entities made by an administrator (ADMINISTRATION › Ennemis: « Créer », « Dupliquer », « Importer »,
// « Exporter », docs/ENEMY_FORMAT.md): the format of their three files, the rules every one of them must
// follow, and the `.cenemy` package that carries them.
//
//   enemy.json      the definition (format cosmic.enemy), as EnemyDefinition::fromJson reads it, but checked
//                   strictly: every field known, every enum value known, every number within its range, every
//                   name it gives (projectile, effect, sound, entity, clip, attack) one that exists;
//   animation.json  its sprite sheet's cut (texture, frameWidth, frameHeight, pivot, clips);
//   sprite.png      its sheet: RGBA 8 bits, one row per clip, frames from left to right, exactly
//                   frameWidth × (largest count) wide and frameHeight × (rows used) high.
//
// The rules are data (enemyFormatRules): the server keeps a copy of them (server/src/enemyFormat.json, checked
// by tests/test_enemy_package.cpp) and checks every file again with them (server/src/enemyFormat.ts).

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Paths.h"
#include "game/enemies/EnemyDefinition.h"

namespace cosmic {

class ContentDatabase;
class ResourceManager;

namespace enemyformat {
constexpr int kIdMin = 3;
constexpr int kIdMax = 40;
constexpr int kSheetMax = 2048;  // a sheet: at most 2048 × 2048 pixels
constexpr int kFrameMax = 256;   // a frame: at most 256 × 256 pixels
constexpr size_t kEnemyMaxBytes = 256 * 1024;
constexpr size_t kAnimationMaxBytes = 64 * 1024;
constexpr size_t kSpriteMaxBytes = 4 * 1024 * 1024;
/// The package: a ZIP of exactly these three files.
constexpr const char* kExtension = ".cenemy";
constexpr const char* kEnemyFile = "enemy.json";
constexpr const char* kAnimationFile = "animation.json";
constexpr const char* kSpriteFile = "sprite.png";
/// Where an entity made online keeps its own animation and sheet (paths of the game's assets, under
/// <user>/online/enemy_assets, named after the entity and the SHA-256 of the file: never replaced).
constexpr const char* kOnlineAnimationDir = "animations/online/";
constexpr const char* kOnlineSpriteDir = "sprites/enemies/online/";
}  // namespace enemyformat

/// What the names given by a definition may be: the game's own lists.
struct EnemyRefs {
    std::set<std::string> projectiles;  // clips of animations/projectiles.json and of the sheets after it (kMoreProjectiles)
    std::set<std::string> beams;        // clips of animations/beams.json
    std::set<std::string> effects;      // particle presets (data/effects)
    std::set<std::string> sounds;       // "sounds/<file>" of the installed assets
    std::set<std::string> enemies;      // every entity (natives, made online, the player's)
    /// The animations an entity may reuse as they are (path -> its clips): the natives', and those of the
    /// entities made online.
    std::map<std::string, std::set<std::string>> animations;
    /// From the content (its entities, its effects) and the installed assets.
    static EnemyRefs ofGame(const ContentDatabase& content, ResourceManager* res = nullptr);
};

struct EnemyProblem {
    std::string file;  // "enemy.json", "animation.json", "sprite.png" ("" : the whole)
    std::string text;  // French (translated when drawn)
    int line = 0;      // 1-based line of that file (0: unknown)
};

/// The three files of an entity, as bytes.
struct EnemyFiles {
    std::string enemy;
    std::string animation;
    std::string sprite;
};

/// What a check found: the problems, and what could be read.
struct EnemyCheck {
    std::vector<EnemyProblem> problems;
    Json enemy;      // the definition as parsed (null when it is not JSON)
    Json animation;  // the animation as parsed
    EnemyDefinition def;
    std::set<std::string> clipsNeeded;  // the clips its definition plays
    int frameW = 0, frameH = 0;         // from its animation
    int columns = 0, rows = 0;          // largest count, rows used
    int sheetW = 0, sheetH = 0;         // its PNG
    bool ok() const { return problems.empty(); }
    void add(const std::string& file, const std::string& text, int line = 0) { problems.push_back({file, text, line}); }
    /// « enemy.json, ligne 12 : … » for the first `max` problems, one per line.
    std::string summary(size_t max = 6) const;
};

/// 3 to 40 characters among a-z, 0-9 and _.
bool validEnemyId(const std::string& id);

/// The definition alone: JSON, format cosmic.enemy, its id, every field known and of its type, every number in
/// its range, every enum value known, every name it gives existing (`refs`), its attacks' ids unique and those
/// its phases name its own. `animation`: what its "animation" field must be ("" : any animation of
/// refs.animations; "animation.json" in a package).
void checkEnemyDefinition(const EnemyRefs& refs, const std::string& text, EnemyCheck& out, const std::string& animation = {});
/// Its animation (after the definition): the format, the frame and its pivot, every clip, those its
/// definition plays (idle, hurt, death; move, walk or run unless stationary; the telegraphAnim and attackAnim
/// of each attack). `texture`: what its "texture" must be ("" : any).
void checkEnemyAnimation(const std::string& text, EnemyCheck& out, const std::string& texture = {});
/// Its sheet (after the animation): a PNG, RGBA 8 bits, exactly the size its animation says, at most
/// 2048 × 2048. `decode`: the pixels read too (SDL_image), not only the header.
void checkEnemySprite(const std::string& png, EnemyCheck& out, bool decode = true);
/// The clips a definition plays, checked against the clips of an animation already in the game.
void checkEnemyClips(const std::set<std::string>& clips, EnemyCheck& out, const std::string& file = enemyformat::kAnimationFile);
/// The three files in their package form (enemy.json → "animation.json" → "sprite.png").
EnemyCheck checkEnemyPackage(const EnemyRefs& refs, const EnemyFiles& files);

/// The rules as data: the server's copy (server/src/enemyFormat.json) and the documentation.
Json enemyFormatRules(const EnemyRefs& refs);

// ------------------------------------------------------------------ the .cenemy package

/// Writes the package (a ZIP of enemy.json, animation.json, sprite.png), atomically.
bool writeEnemyPackage(const EnemyFiles& files, const fs::path& path, std::string* error = nullptr);
/// Reads a package: exactly those three files, nothing else, each within its size. Not checked further.
std::optional<EnemyFiles> readEnemyPackage(const fs::path& path, std::string* error = nullptr);
std::optional<EnemyFiles> readEnemyPackageBytes(std::vector<uint8_t> data, std::string* error = nullptr);
/// Three files chosen together, told apart by their content (never their name): one PNG, one JSON of format
/// cosmic.enemy, one JSON with clips (the animation).
std::optional<EnemyFiles> sortLooseFiles(const std::vector<fs::path>& paths, std::string* error = nullptr);

/// Pretty JSON (2 spaces) of a text, or the text itself when it is not JSON.
std::string prettyJson(const std::string& text);
/// The files with their paths rewritten: enemy.json's "animation" and animation.json's "texture".
EnemyFiles withPaths(const EnemyFiles& f, const std::string& animation, const std::string& texture);
/// The package form: "animation.json" and "sprite.png".
EnemyFiles packageForm(const EnemyFiles& f);
/// The paths an entity made online keeps its files under: named after it and the SHA-256 of the file.
std::string onlineSpritePath(const std::string& id, const std::string& png);
std::string onlineAnimationPath(const std::string& id, const std::string& animationText);
/// The online form of a package (its sheet's path first, then its animation's, which names the sheet).
EnemyFiles onlineForm(const EnemyFiles& f, const std::string& id);
/// The definition with another id (and name), its text pretty-printed.
std::string renamedDefinition(const std::string& text, const std::string& id, const std::string& name = {});

/// The files of an entity of the game: its definition as the game reads it (toJson), its animation and its
/// sheet as the assets give them (`res`: its mounts). nullopt (and `error`) when one is missing.
std::optional<EnemyFiles> enemyFilesOf(const EnemyDefinition& def, ResourceManager& res, std::string* error = nullptr);
/// A free id for a copy of `id`: "<id>_copie", then "<id>_copie_2"…, within 40 characters.
std::string copyIdFor(const std::string& id, const std::function<bool(const std::string&)>& taken);
/// A free id derived from `wanted` (« Renommer »): "<wanted>_2", "<wanted>_3"…
std::string freeIdFor(const std::string& wanted, const std::function<bool(const std::string&)>& taken);

/// The line of each value of a JSON text, by its path ("attacks[2].damage", "boss.phases[0]"); used to show
/// where a problem is.
std::map<std::string, int> jsonLines(const std::string& text);

// ------------------------------------------------------------------ the three files as a folder, one at a time

/// What a file of an entity is, told by its content (never its name): a definition (a JSON of format
/// cosmic.enemy), an animation (a JSON with clips or frameWidth), a sheet (the PNG signature), a .cenemy package
/// (the ZIP signature), or nothing of these (`reason`: why, in French).
enum class EnemyFileKind { Definition, Animation, Sprite, Package, Unknown };
EnemyFileKind enemyFileKind(const std::string& bytes, std::string* reason = nullptr);
/// The slot of a kind (Definition 0, Animation 1, Sprite 2; -1 otherwise), and the file of each slot.
int enemySlotOf(EnemyFileKind k);
const char* enemySlotFile(int slot);

/// The three slots of « Importer… » (enemy.json, animation.json, sprite.png): files dropped on the window or chosen
/// one at a time, in any order, across several drops, each put in the slot its content says.
struct EnemySlots {
    struct Slot {
        std::string name;   // the file's name, as given ("": empty)
        std::string bytes;  // its content (kept only when it is taken)
        std::string error;  // refused: why (French, short)
        bool filled() const { return error.empty() && !name.empty(); }
        bool empty() const { return name.empty(); }
    };
    Slot slot[3];
    /// A file's content offered. `want`: the slot it was chosen for (-1: any, its content decides). Returns the slot
    /// that took it, or -1 with `error` (« nom : pourquoi »): a file chosen for a slot it is not for, or too large
    /// for it, leaves its reason in that slot; a file of no kind leaves it in the slot named like it, if any.
    int offer(const std::string& name, const std::string& bytes, int want = -1, std::string* error = nullptr);
    /// The same, read from a file (at most the sheet's size).
    int add(const fs::path& path, int want = -1, std::string* error = nullptr);
    void clear(int i) { slot[i] = Slot{}; }
    int count() const;
    bool complete() const { return count() == 3; }
    /// The three files (complete() only), with the names they were given (« a.json · b.json · c.png »).
    EnemyFiles files() const;
    std::string names() const;
};

/// The files of a folder dropped or chosen: its .json and .png at its top (sorted by name), and its .cenemy
/// packages. False (`error`) when it cannot be listed.
bool listEnemyFolder(const fs::path& dir, std::vector<fs::path>& files, std::vector<fs::path>& packages, std::string* error = nullptr);

/// The folder « Exporter » writes beside the package: enemy.json, animation.json and sprite.png exactly as the
/// package has them (it imports again as it is).
bool writeEnemyFolder(const EnemyFiles& files, const fs::path& dir, std::string* error = nullptr);
/// « Exporter »: `<dir>/<id>.cenemy` and the folder `<dir>/<id>/`, neither over an existing one (`<id>_2`, `<id>_3`…
/// for both). `files`: package form. An empty `package` (and `error`) when nothing could be written; a package
/// written without its folder keeps `folderError`.
struct EnemyExport {
    fs::path package, folder;
    std::string error, folderError;
};
EnemyExport exportEnemyFiles(const EnemyFiles& files, const fs::path& dir, const std::string& id);

}  // namespace cosmic
