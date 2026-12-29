#pragma once
// 2.181: the textures of the mechanics (sprites/objects/mechanics.png, made by tools/assetgen/environment/
// mechanics_art.py). A mechanic takes the colours of the place it stands in: its stone is the tiles of the terrain
// nearest to it (the planet's own material), its metal is tinted toward that material, and each object picks its own
// variants (a stable pick from its id), so that no two look alike. Display only: the simulation never reads it.

#include <cstdint>
#include <string>

#include "engine/core/Math.h"
#include "engine/rendering/Texture.h"

namespace cosmic {

class GameWorld;
class ResourceManager;
struct RenderContext;

namespace mechart {

/// The terrain a mechanic stands in: its material's tiles (interior variants) and its colour on the map.
struct Look {
    TexturePtr tiles;
    int tileSize = 16, variantRow = 1, variantCount = 16;
    Color tone{150, 150, 160, 255};  // the material's map colour
    bool valid() const { return tiles != nullptr; }
};

/// The material of the solid nearest to `r` (its centre), read once at init.
Look lookNear(GameWorld& w, const Rect& r);

/// A stable number from an object's id (its variants).
uint32_t seedOf(const std::string& id);

/// Draws the frame `name` of the sheet into `dst` (nothing when the sheet or the frame is missing).
bool draw(RenderContext& ctx, const std::string& name, const Rect& dst, Color tint = Color::white(), float angle = 0.0f,
          bool flipX = false);
/// 2.186: the same from another sheet of objects (`sheet`: "sprites/objects/pipes_blocks", its .png and .json);
/// `part` (in the frame's own pixels, from its top-left) draws a piece of the frame only.
bool drawSheet(RenderContext& ctx, const char* sheet, const std::string& name, const Rect& dst, Color tint = Color::white(),
               const Rect* part = nullptr, bool flipY = false);
/// Les parcours: the same, turned by `angle` degrees (clockwise on the screen) about the middle of `dst`.
bool drawSheetTurned(RenderContext& ctx, const char* sheet, const std::string& name, const Rect& dst, Color tint, float angle, bool flipX = false);
/// `base` + one of `count` variants ("crate" -> crate0, crate1…), picked by `seed`.
std::string variant(const char* base, int count, uint32_t seed);

/// Fills `r` with the material's interior tiles, one variant per cell picked by `seed` (and the cell).
void fillMaterial(RenderContext& ctx, const Look& look, const Rect& r, uint32_t seed, Color tint = Color::white());
/// Tiles a frame across `r` (cells of the frame's size, the last ones cropped), a variant per cell from `base`/`count`.
void tile(RenderContext& ctx, const char* base, int count, const Rect& r, uint32_t seed, Color tint = Color::white());
/// Bars of a gate over `r`: a top beam, bars with a crossbar here and there, spikes at the bottom (columns of 16).
void gate(RenderContext& ctx, const Rect& r, uint32_t seed, Color tint);
/// The riveted frame around `r` (9-slice of « rim »), tinted.
void rim(RenderContext& ctx, const Rect& r, Color tint);
/// The metal of a mechanic, tinted halfway toward the material's colour (it belongs to the place).
Color metal(const Look& look, Color base = {200, 200, 210, 255});

}  // namespace mechart
}  // namespace cosmic
