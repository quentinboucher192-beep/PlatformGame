#pragma once
// 2.151 (docs/ASSET_OVERRIDES.md « Haute résolution »): a texture replaced from the management site may be 2 or 4 times
// larger than its original (smooth art made at the screen's resolution). Display only: its logical size (what every
// source rectangle, frame grid and anchor counts in) is the original's; the simulation never reads an image.
// No SDL here: the store's checks (game/content/AssetOverrides) use it on their workers.

#include <cstdint>
#include <utility>

#include "engine/core/Paths.h"

namespace cosmic::hires {

/// The scales a replacement may have: ×1, ×2, ×4 (the same on both axes).
constexpr int kScales[] = {1, 2, 4};
/// A scale above 1 only while both sides stay at most this (2.154: what the cards of DirectX 11 hold; 8192 before)…
constexpr int kMaxSide = 16384;
/// …and its pixels at most this many (2.154: 256 Mo once decoded in RGBA, a giant boss's sheet at ×2; 64 Mo before).
constexpr int64_t kMaxPixels = 67'108'864;
/// The largest side every card takes (an older one: no more). A card that says it holds less than a file's side reads
/// that file at the largest scale it holds (ResourceManager::decideScale; ×1 always fits: the original's size).
constexpr int kCommonSide = 8192;

constexpr bool known(int s) { return s == 1 || s == 2 || s == 4; }

/// `s` is allowed for an original of ow × oh: one of kScales, and for s > 1 the limits above.
constexpr bool allowed(int ow, int oh, int s) {
    if (!known(s) || ow <= 0 || oh <= 0) return false;
    if (s == 1) return true;
    const int64_t w = static_cast<int64_t>(ow) * s, h = static_cast<int64_t>(oh) * s;
    return w <= kMaxSide && h <= kMaxSide && w * h <= kMaxPixels;
}

/// The scale of a w × h image over an original of ow × oh: 1, 2 or 4 when exact and allowed, 0 otherwise (a ×3, a size
/// that is not a multiple, a different ratio, beyond the limits).
constexpr int scaleOf(int w, int h, int ow, int oh) {
    for (int s : kScales)
        if (static_cast<int64_t>(ow) * s == w && static_cast<int64_t>(oh) * s == h) return allowed(ow, oh, s) ? s : 0;
    return 0;
}

/// « Paramètres › Graphismes › Textures haute résolution » (saves/Settings.h): what the game does with a ×2 / ×4 file.
enum class Mode : int {
    Auto = 0,  // drawn as it is while the high-resolution textures held stay within the budget; reduced to ×1 beyond it
    On = 1,    // always drawn as it is
    Off = 2,   // always reduced to ×1 when it is read (an area filter, on a worker)
};

/// Auto's budget: what the high-resolution textures holding their pixels may weigh together (their pixels × 4 bytes).
/// Measured for 2.151 (docs/ASSET_OVERRIDES.md « Haute résolution », 1920 × 1080): the heaviest scene of the game held
/// 90 Mo of images at ×1 (a gigaboss zone of a raid; 219 Mo for Collection › Galerie, a menu); 512 Mo is where the game
/// starts giving pixels back sooner (Application::kHeavyTextureBytes). 512 − 128 = 384 Mo: that scene and its ×2 / ×4
/// images stay under it. About twenty sheets of Nova at ×4 (18,75 Mo each).
constexpr uint64_t kAutoBudgetBytes = 384ull << 20;

/// A file drawn instead of an installed image (ResourceManager::setDisplayOverrides) and its scale over the original.
struct DisplayFile {
    fs::path file;
    int scale = 1;
    DisplayFile() = default;
    DisplayFile(fs::path f, int s = 1) : file(std::move(f)), scale(s) {}  // NOLINT: a path alone is a ×1 file
    bool operator==(const DisplayFile& o) const = default;
};

}  // namespace cosmic::hires
