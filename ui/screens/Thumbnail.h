#pragma once

#include <SDL3/SDL.h>

#include <cstdint>
#include <future>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "engine/core/Paths.h"
#include "engine/rendering/Texture.h"
#include "game/levels/LevelData.h"

namespace cosmic {

class GameServices;

/// Renders a 480x270 preview of a level around `focus` (default: player start) and
/// returns it encoded as PNG (used in packages and the import preview).
std::vector<uint8_t> renderLevelThumbnail(GameServices& g, const LevelData& level, const std::string& assetRoot = {},
                                          const Vec2* focus = nullptr);
/// 2.143: the same picture, not encoded (nullptr when it cannot be made). Main thread (the renderer's).
std::shared_ptr<SDL_Surface> renderLevelThumbnailSurface(GameServices& g, const LevelData& level, const std::string& assetRoot = {},
                                                         const Vec2* focus = nullptr);
/// 2.143: an image encoded as PNG (empty when it fails). Any thread.
std::vector<uint8_t> encodePng(SDL_Surface* s);
/// Decodes PNG bytes into a texture.
TexturePtr textureFromPng(GameServices& g, const std::vector<uint8_t>& png);

/// 2.143 (docs/PERFORMANCE.md « Écrans sans à-coup »): the previews of the content's levels for a screen that shows them
/// one after another (CLASSEMENTS), made without a hitch. Asked for at each frame: nullptr until it is ready (the caller
/// draws its placeholder). The level's file is read on a worker; when the cache folder holds its picture (named after
/// the level's bytes and the game's version: a level changed, a new version, a new picture), the picture is decoded
/// there too and only given to the graphics card here. Otherwise the level is drawn here (the renderer is the main
/// thread's), one level a frame at most, and its picture written to the folder by a worker. The `keep` pictures shown
/// last stay in memory (the others are read again from the folder when they come back).
class LevelThumbnails {
public:
    /// `cacheDir` empty: no folder (each picture drawn once per screen).
    LevelThumbnails(GameServices& g, fs::path cacheDir, size_t keep = 8);
    ~LevelThumbnails();
    LevelThumbnails(const LevelThumbnails&) = delete;
    LevelThumbnails& operator=(const LevelThumbnails&) = delete;
    /// <user>/cache/thumbnails
    static fs::path defaultDir();

    TexturePtr get(const std::string& levelId);
    enum class State { Unknown, Working, Ready, Missing };
    State state(const std::string& levelId) const;

    /// Tests: every worker under way waited for (their results taken at the next get()).
    void settle();
    int drawnHere() const { return drawnHere_; }
    int readFromCache() const { return readFromCache_; }
    size_t texturesKept() const;
    /// The name of a level's picture in the cache folder (its id and a digest of its bytes and the game's version).
    static std::string fileName(const std::string& levelId, const std::vector<uint8_t>& levelBytes);

    /// What a worker read for one level: its picture from the folder, or the level to draw.
    struct Read {
        std::string file;                       // the picture's name in the cache folder ("" without one)
        std::shared_ptr<SDL_Surface> picture;   // decoded from the folder
        std::optional<LevelData> level;         // to draw here
    };

private:
    struct Entry {
        State state = State::Working;
        std::future<Read> reading;
        std::optional<Read> read;  // read, waiting for its turn to be drawn
        std::string root;          // the level's assets folder (packages)
        TexturePtr texture;
        uint64_t used = 0;  // the frame it was last asked at
    };
    void pump();
    void draw(const std::string& levelId, Entry& e);
    void trim(const std::string& keepId);
    int working() const;

    GameServices& g_;
    fs::path dir_;
    size_t keep_;
    std::map<std::string, Entry> entries_;
    std::vector<std::future<bool>> writing_;
    uint64_t drawnAt_ = UINT64_MAX;  // the frame of the last level drawn here
    int drawnHere_ = 0, readFromCache_ = 0;
};

}  // namespace cosmic
