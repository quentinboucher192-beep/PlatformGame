#pragma once
// 2.149 (docs/ASSET_OVERRIDES.md): the textures of the game replaced from the management site, kept on this computer.
//
// The pieces with no network and no screen (the service is game/online/AssetOverrideSync.h, the modal
// ui/screens/AssetUpdateScene.h):
//   · what may be replaced: a PNG under assets/, never a « locked » one (lockedReason: the catalogue writes it, the
//     server refuses it, the game ignores it);
//   · the server's list (GET /api/v1/assets/overrides) read, and what differs from what this computer holds (diff);
//   · the local store, <user folder>/asset_overrides/:
//         index.json           { "format": "cosmic.asset_overrides", "version": 1, "generation", "etag", "etagFor",
//                                "files": [ { "path", "revision", "sha256", "baseSha256", "trial", "date", "by",
//                                             "bytes", "width", "height", "file" } ] }
//         files/<k>-<sha>.png   the replacements (k: the first 16 hex digits of the SHA-256 of the asset path, so that
//                               two paths never share a file; <sha>: the file's SHA-256: a name never reused for other bytes)
//         incoming/            what is being downloaded (a « .part » renamed once complete)
//         originals.json       the SHA-256 of the installed originals that are replaced, kept by size and date
//     every write through a temporary file then a rename (never half a file);
//   · the checks before a file is used (at start, and before each update): its SHA-256 and its PNG size, the size of
//     the installed original (equal), and the original's own SHA-256 (baseSha256: else the original changed in another
//     version of the game, and the replacement is skipped);
//   · the « moment sûr »: the whitelist of the menus where the modal may open (Scene::safeMomentName).
// Everything here may run on a worker thread (no global state but the files named).

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Paths.h"
#include "engine/resources/HighRes.h"

namespace cosmic::assetovr {

/// Why `path` (relative to assets/) can never be replaced, nullptr when it can: "simulation" — an image the
/// deterministic simulation or the replays read (none in 2.149: docs/ASSET_OVERRIDES.md « Sécurité de la simulation »);
/// "data" — an image read as data and never drawn (the globe's hit-test map, assets/online/earth_countries.png).
const char* lockedReason(std::string_view path);
/// A path the game takes a replacement for: a safe relative path, a « .png », not locked.
bool replaceable(std::string_view path);

/// One replacement, as the server lists it or as the index keeps it.
struct Entry {
    std::string path;        // under assets/ (« sprites/player/nova.png »)
    int revision = 0;
    std::string sha256;      // of the replacement (64 lowercase hex digits)
    std::string baseSha256;  // of the original it replaces
    uint64_t bytes = 0;
    int width = 0, height = 0;  // the PNG's real size (2.151: the original's × scale)
    int scale = 1;           // 2.151: 1, 2 or 4 (docs/ASSET_OVERRIDES.md « Haute résolution »)
    bool trial = false;      // an administrator's trial, seen in their own game only
    std::string date;        // the server's publishedAt (as written)
    std::string by;          // who published it (the server's, shown as written)
    std::string file;        // the index only: its file under files/
    bool operator==(const Entry& o) const = default;
};

/// GET /api/v1/assets/overrides's `data` read. An entry is dropped (counted in `skipped`) when malformed, when its path
/// is not replaceable, when a SHA-256 is not 64 hex digits, its size not 1..16384, its weight not 1..64 Mo, or its path
/// listed twice (but for a trial and the published one: the trial is kept, as the contract has it). 2.151: its `scale`
/// (absent: 1) one of 1, 2, 4, its size a multiple of it, and above ×1 within hires::kMaxSide and hires::kMaxPixels.
/// `overrides` are sorted by path.
struct ServerList {
    bool ok = false;
    int64_t generation = -1;
    std::vector<Entry> overrides;
    int skipped = 0;
};
ServerList readServerList(const Json& data);

/// What differs between what this computer holds and what it should hold (the server's entries it can take).
struct Change {
    enum class Kind {
        Added,         // a new replacement (published)
        Changed,       // a published one replaced by another
        Removed,       // back to the original (restored, or a published one withdrawn)
        TrialAdded,    // an administrator's trial (over the published one or the original)
        TrialRemoved,  // the trial ended: back to the published one (`entry`) or to the original (no `entry`)
    };
    Kind kind = Kind::Added;
    std::string path;
    std::optional<Entry> entry;     // what is drawn after (none: the original)
    std::optional<Entry> previous;  // what was drawn before (none: the original)
    /// A file to download (the new one), none for a return to the original.
    bool needsFile() const { return entry.has_value(); }
};
/// Only real differences: the same path with the same file (SHA-256) and the same trial flag is no change (a revision
/// renumbered alone is none either). Sorted by path.
std::vector<Change> diff(const std::vector<Entry>& held, const std::vector<Entry>& wanted);
/// « Nouvelle », « Modifiée », « Retour à l'original », « Essai », « Fin de l'essai » (French, translated when drawn).
const char* kindLabel(Change::Kind k);
bool isTrialChange(Change::Kind k);

/// What the game knows of a file without decoding it: its SHA-256 (read whole, in pieces), its bytes, its PNG size.
struct FileFacts {
    std::string sha256;
    uint64_t bytes = 0;
    int width = 0, height = 0;  // 0: not a PNG
};
std::optional<FileFacts> readFacts(const fs::path& file);
/// The lowercase hex SHA-256 of a text (a file's name from its path).
std::string sha256Hex(std::string_view text);

/// The installed originals' facts, computed only for the replaced paths and kept by size and date
/// (originals.json): an original is read again only when the game installed another file there.
class OriginalsCache {
public:
    explicit OriginalsCache(fs::path file = {}) : file_(std::move(file)) {}
    void load();
    /// Written when something was computed (atomically). False when it could not be.
    bool save();
    /// The facts of the installed `path` (under `assetsDir`), nullopt when there is no such file.
    std::optional<FileFacts> facts(const fs::path& assetsDir, const std::string& path);
    /// How many originals were read whole since this cache was made (tests).
    int hashed() const { return hashed_; }

private:
    struct Kept {
        uint64_t bytes = 0;
        int64_t time = 0;
        FileFacts facts;
    };
    fs::path file_;
    std::map<std::string, Kept> kept_;
    int hashed_ = 0;
    bool dirty_ = false;
};

/// Why `e` cannot be drawn (French), "" when it can: its file (`file`: its facts, nullptr when unreadable) is the one the
/// server named (SHA-256, bytes) and a PNG of the size it announced; the installed original (`original`: nullptr when
/// absent) has the SHA-256 the replacement was made for (baseSha256), and the file is its size × 1, 2 or 4 (2.151: the
/// same scale on both axes, within the limits of hires::allowed, and the scale the server announced).
std::string check(const Entry& e, const FileFacts* file, const FileFacts* original);
/// 2.151: the scale of `e` over the installed original (hires::scaleOf of its announced size), 0 when not acceptable.
int scaleOver(const Entry& e, const FileFacts& original);

/// The index of the store (index.json).
struct Index {
    int64_t generation = -1;  // the server's counter for the list last applied in full
    std::string etag;         // that list's ETag (sent as If-None-Match)
    std::string etagFor;      // the account it was read with ("" without one)
    std::vector<Entry> entries;  // sorted by path
};

class Store {
public:
    explicit Store(fs::path root = {}) : root_(std::move(root)) {}
    const fs::path& root() const { return root_; }
    fs::path indexFile() const { return root_ / "index.json"; }
    fs::path filesDir() const { return root_ / "files"; }
    fs::path incomingDir() const { return root_ / "incoming"; }
    fs::path originalsFile() const { return root_ / "originals.json"; }
    fs::path fileOf(const Entry& e) const { return filesDir() / Paths::fromUtf8(e.file); }
    fs::path incomingOf(const Entry& e) const { return incomingDir() / Paths::fromUtf8(fileName(e.path, e.sha256)); }
    /// « <first 16 hex of SHA-256(path)>-<sha256>.png ».
    static std::string fileName(const std::string& path, const std::string& sha256);

    /// index.json read (absent, unreadable or of another format: an empty index). Entries whose path is not replaceable
    /// or whose file name is not the expected one are dropped.
    Index load() const;
    /// Written through a temporary file then renamed. False when it could not be.
    bool save(const Index& idx) const;
    /// The files under files/ that the index does not name removed, and (`incomingToo`) everything under incoming/;
    /// returns how many. Never while a file downloads.
    size_t collectGarbage(const Index& idx, bool incomingToo = true) const;

private:
    fs::path root_;
};

/// Index ⇄ JSON (the format above).
Json toJson(const Index& idx);
Index indexFromJson(const Json& j);

/// The entries of the index checked before they are drawn (at start): those whose file, size and original are right,
/// and the others with why (French).
struct Verified {
    std::vector<Entry> valid;
    std::vector<std::pair<Entry, std::string>> refused;
};
Verified verify(const Store& store, const fs::path& assetsDir, const std::vector<Entry>& entries, OriginalsCache& originals);

/// The server's entries this computer can take: its original installed here has the size and the SHA-256 the
/// replacement was made for (else skipped: the original changed in another version of the game). `skipped`: their paths.
std::vector<Entry> applicable(const std::vector<Entry>& server, const fs::path& assetsDir, OriginalsCache& originals,
                              std::vector<std::string>* skipped = nullptr);

/// An update put in the store: each downloaded file of `changes` checked (check()) and moved from incoming/ to files/
/// (a rename), then the index written with the result. A file refused keeps what was there before for its path (its
/// change in `refused`, with why); a return to the original always applies.
struct CommitResult {
    Index index;                                       // as written (or as it would have been)
    std::vector<std::pair<std::string, std::string>> refused;  // path, why (French)
    bool written = false;
    std::string error;  // French, when the index could not be written (nothing changed then)
};
CommitResult commit(const Store& store, const fs::path& assetsDir, const Index& current, const std::vector<Change>& changes,
                    int64_t generation, const std::string& etag, const std::string& etagFor, OriginalsCache& originals);

/// The files drawn instead of the installed ones (ResourceManager::setDisplayOverrides): path → file under files/ and
/// its scale (2.151).
std::map<std::string, hires::DisplayFile> displayFiles(const Store& store, const std::vector<Entry>& entries);

// ----------------------------------------------------------------------------------------- « moment sûr »

/// The menus where the textures may be replaced (Scene::safeMomentName): the main menu, the map of the planets, a
/// planet's levels, the settings opened from the menu, the achievements, the collection, the notifications,
/// ADMINISTRATION (but its TAS page), and the modal itself.
const std::vector<std::string>& safeScreens();
/// A safe moment: a stack of at least one scene, every one of the list; no change of the stack under way (a fade, a
/// scene about to come); no team game kept for its rejoin window.
bool safeMoment(const std::vector<std::string>& stack, bool stackChanging, bool teamGameKept);

}  // namespace cosmic::assetovr
