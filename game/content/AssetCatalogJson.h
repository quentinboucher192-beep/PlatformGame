#pragma once
// The asset catalogue (game/content/AssetCatalog.h) written out as JSON, for the tools outside the game: the
// management site's asset pack (tools/assets/pack_assets.py, docs/ASSET_PACK.md) reads it.
//
//    CosmicPlatformer --headless --asset-catalog <out.json>
//
// builds the catalogue on the calling thread (a command-line run: no window, no frame to keep), writes it, exits 0
// (anything else: the message is in the log and on the error output).
//
// Format "cosmic.asset_catalog", version 1 (UTF-8, keys always in the same order, nothing that changes from one run to
// the next but the files themselves):
//   { "format", "formatVersion", "gameVersion", "assetCount", "unusedCount", "totalBytes",
//     "folders": [ { "key", "name", "parent" (its parent's key; null for the root), "depth", "order" (its rank among
//                    its parent's children), "count" (its assets and its subfolders'), "own" (filed directly here),
//                    "bytes" } … ]                         in the order of the tree: a folder before its children;
//     "assets":  [ { "path", "name", "type" ("image", "animation", "sound", "music", "font", "data"), "folder" (a
//                    folder's key), "bytes", "width", "height", "sheet", "frames",
//                    "clips": [ { "name", "frames", "seconds", "loop" } ], "durationMs", "sampleRate", "channels",
//                    "uses": [ { "kind" (the game's French label: « Boss », « Niveau »…), "kindId" ("boss", "level"…),
//                                "id", "name", "literal", "count" } ],
//                    "unused",
//                    "locked" (2.149: why the management site may never replace it — "simulation", "data" —, else null;
//                              docs/ASSET_OVERRIDES.md) } … ]   in the order of the tree too.
//   }

#include <cstdint>
#include <iosfwd>
#include <string>

namespace cosmic {

class AssetCatalog;
enum class AssetType : uint8_t;
enum class AssetUseKind : uint8_t;

/// "image", "animation", "sound", "music", "font", "data" (never translated: a key).
const char* assetTypeKey(AssetType t);
/// "core", "code", "cosmetic", "enemy", "boss", "level", "planet", "power", "story", "effect", "jukebox", "descriptor".
const char* assetUseKindKey(AssetUseKind k);

/// Writes `cat` to `out` (format above). False when the stream failed.
bool writeAssetCatalogJson(const AssetCatalog& cat, std::ostream& out, const std::string& gameVersion);

}  // namespace cosmic
