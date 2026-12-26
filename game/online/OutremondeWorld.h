#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Paths.h"

namespace cosmic {

/// 2.216: L'Outremonde updated without a new installer (docs/online/OUTREMONDE_EN_LIGNE.md). A revision of the world's
/// files is published on Cosmic Online (tools/release/publish_outremonde.sh, GET /outremonde/monde); the game downloads
/// the one made for ITS version and ITS rules (`jeu`, `simulation`), checks every file against the manifest (size,
/// SHA-256, JSON) and keeps it in <user>/online/outremonde/r<n>/. It is played from the next start
/// (outremonde::setFolder): never in the middle of a game, so the index and the files of the world always agree. Any
/// doubt (another game, a file missing or changed, offline before the first download): the world installed.
struct OutremondeWorldRevision {
    struct File {
        std::string name;  // « monde.json », « outremonde.json », … « en.json » (the English of its texts)
        std::string sha256;
        int64_t bytes = 0;
    };
    int revision = 0;
    std::string jeu;
    int simulation = 0;
    std::vector<File> files;

    /// The manifest as the server sends it ({monde: {...}} or the object itself); nullopt: not one.
    static std::optional<OutremondeWorldRevision> parse(const Json& j);
    Json toJson() const;
    /// Made for this game: its version and its rules.
    bool suits(const std::string& gameVersion, int simulationVersion) const { return jeu == gameVersion && simulation == simulationVersion; }
};

class OutremondeWorldStore {
public:
    explicit OutremondeWorldStore(fs::path dir = {}) : dir_(std::move(dir)) {}
    void setDir(fs::path dir) { dir_ = std::move(dir); }
    const fs::path& dir() const { return dir_; }

    /// The revision kept (actif.json), if it is whole: every file of it there, of its size. Nothing: none kept.
    std::optional<OutremondeWorldRevision> kept() const;
    /// The folder to play from at start ("" : the world installed): the revision kept, made for this game.
    fs::path folderFor(const std::string& gameVersion, int simulationVersion) const;
    /// The server's revision is to download: made for this game, newer than the one kept.
    bool wants(const OutremondeWorldRevision& r, const std::string& gameVersion, int simulationVersion) const;
    /// Checks the bytes of every file (size, SHA-256, JSON) and writes them under r<n>/, then actif.json last (a
    /// revision half written is never taken). Any doubt: nothing kept, `error` says why. Off the main thread.
    bool keep(const OutremondeWorldRevision& r, const std::map<std::string, std::string>& bytes, std::string* error = nullptr) const;

private:
    fs::path dir_;
};

}  // namespace cosmic
