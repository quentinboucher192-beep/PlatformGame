#pragma once

#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "engine/rendering/Renderer.h"
#include "game/levels/LevelData.h"

namespace cosmic {

class ResourceManager;

struct Tileset {
    std::string name;
    TexturePtr texture;
    int tileSize = 16;
    int maskRow = 0, variantRow = 1, variantCount = 16, innerCornerRow = 2, topDecorRow = 3, topDecorCount = 8;
    int topDecorOffsetY = -12;
    Color mapColor{60, 80, 100, 255};
};

/// Autotiles the terrain (4-neighbour masks, interior variants, inner corners, surface
/// decoration) and bakes it into 256x256 chunk textures per layer, so a huge level costs
/// a handful of draw calls per frame.
/// 2.143 (docs/PERFORMANCE.md « Mémoire et chargements »): the chunks are baked around the view only — those drawn,
/// baked when first drawn (the same image as before), and a few around them ahead of the camera — and released a
/// while after they left the view (baked again if it comes back): a long raid zone kept its 190 chunks (60 MB) for
/// its whole life. The layout of the tiles is kept (a few bytes per tile) to bake them again.
class TerrainRenderer {
public:
    static constexpr int kChunkTiles = 16;
    static constexpr int kTile = 16;
    static constexpr int kMargin = 16;  // room for surface decoration overhang
    /// A chunk neither drawn nor next to the view for this long is released.
    static constexpr double kKeepSeconds = 3.0;
    /// At most this many chunks per layer (the least recently drawn released first, never one in view).
    static constexpr size_t kMaxChunksPerLayer = 160;
    /// bakeSome() bakes ahead at most this many chunks in all (the rest when they come into view).
    static constexpr size_t kMaxPrebaked = 96;
    /// Chunks next to the view baked ahead at most per layer drawn (the camera's way).
    static constexpr int kAheadPerDraw = 2;

    /// Lays the tiles out; each chunk is baked when it is first drawn (render()).
    void build(Renderer& r, ResourceManager& res, const LevelData& level);
    /// The same, baked ahead over several frames (a level drawn small in a menu, a loading): `prepare` lays the
    /// tiles out, then each `bakeSome` bakes chunks for about `budgetMs`, those meeting `first` (world area) before
    /// the others, up to kMaxPrebaked; render() draws them (and bakes any other it has to draw). Returns how many
    /// chunks bakeSome may still bake.
    void prepare(ResourceManager& res, const LevelData& level);
    size_t bakeSome(Renderer& r, double budgetMs, const Rect* first = nullptr);
    size_t pendingChunks() const;
    /// True if `material` has a tileset slot in the renderer.
    static bool supportsMaterial(const std::string& material);
    /// Draws a layer's chunks in view (baking the ones not baked yet, then a few next to the view), and releases those
    /// of the layer out of view for a while. Display only.
    void render(Renderer& r, const std::string& layerId);
    void clear();
    const Tileset* tileset(const std::string& material) const;
    /// Chunks baked and held now.
    size_t chunkCount() const;
    /// Chunks of the level that have something to draw (baked or not).
    size_t chunkSlots() const;
    /// Tests: the clock of render() (seconds; < 0: the real one).
    void setClockForTests(double seconds) { testClock_ = seconds; }

private:
    struct Chunk {
        int cx, cy;
        TexturePtr tex;     // nullptr: not baked (or released)
        double used = 0.0;  // when it was last drawn or next to the view
    };
    void loadTilesets(ResourceManager& res);
    struct Layer;  // a layer's tiles and one-way platforms, laid out (TerrainRenderer.cpp)
    void bake(Renderer& r, const Layer& layer, Chunk& c);
    double now() const;
    std::map<std::string, std::shared_ptr<Layer>> layers_;
    std::vector<std::pair<std::string, std::pair<int, int>>> todo_;  // chunks bakeSome bakes ahead (layer, cx, cy)
    std::map<std::string, Tileset> tilesets_;
    TexturePtr platforms_;
    std::map<std::string, int> platformRows_;
    std::map<std::string, std::vector<Chunk>> chunks_;  // every chunk of each layer, in drawing order (cx, then cy)
    double testClock_ = -1.0;
};

}  // namespace cosmic
