#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "engine/rendering/Texture.h"

namespace cosmic {

class GameWorld;
class Renderer;
class ResourceManager;
class UIContext;

/// What the player has seen of the level (cells of the camera's view since the level began).
/// Display only: it never takes part in the simulation (replays stay exact).
struct ExploredMap {
    Rect bounds;
    float cell = 64.0f;
    int cols = 0, rows = 0;
    std::vector<uint8_t> seen;  // 0 never seen, 1 seen by the player, 2 known from a map only (L'Outremonde: a region's map read)

    void reset(const Rect& levelBounds);
    void mark(const Rect& area);
    /// Grand monde, step 2: the cells of a map kept by a save (`cols` × `rows`, its first cell at the world pixel
    /// `first`) laid where they are in this one, whose first cell is at the world pixel `mine`: the world grew, or the
    /// file's corner moved, the places seen are the same places. False, nothing changed: no such map, or one that is
    /// not on this one's cells.
    bool place(const std::vector<uint8_t>& cells, int cellCols, int cellRows, Vec2 first, Vec2 mine);
    /// Known from a map: shown, darker than what was seen (the cells already seen stay as they are; mark() takes them later).
    void markKnown(const Rect& area);
    /// Shown, but never seen by the player.
    bool knownOnly(int c, int r) const { return c >= 0 && r >= 0 && c < cols && r < rows && seen[static_cast<size_t>(r * cols + c)] == 2; }
    bool anyKnownOnly() const;
    /// What the player saw herself (what a save keeps: the maps read are told again from their list).
    std::vector<uint8_t> seenOnly() const;
    bool at(int c, int r) const { return c >= 0 && r >= 0 && c < cols && r < rows && seen[static_cast<size_t>(r * cols + c)] != 0; }
    bool seenPoint(Vec2 p) const;
    /// At least one seen cell lies under `area`.
    bool seenAny(const Rect& area) const;
    bool empty() const;
    /// The smallest rectangle holding every seen cell.
    Rect seenBox() const;
};

/// The level's picture of the pause map (2.193): drawn once into `target`, shown again on the following frames. What it
/// must hold and when it is drawn again are decided here, without the renderer; GameScene::renderMapView draws it.
struct MapPicture {
    static constexpr float kMaxWidth = 4096.0f;  // texels
    static constexpr int kRetryFrames = 10;      // while images are still being read, drawn again this often
    static constexpr int kMaxRetries = 60;       // at most (an image the card refuses is asked for again forever)
    // Missing with nothing being read: its decoding failed (out of memory, a damaged file). The engine asks for it again
    // only after 5 s (ResourceManager::kRetryFailedSeconds): drawn again a few times, these frames apart, then given up.
    static constexpr int kStalledFrames = 480;
    static constexpr int kMaxStalled = 3;

    TexturePtr target;           // nullptr: could not be created (the level is then drawn directly)
    Rect box;                    // the explored box it was drawn for
    Rect cover;                  // the part of the world it holds
    float scale = 0.0f;          // texels (screen pixels) per world pixel
    float time = 0.0f;           // GameWorld::shownTime()
    bool complete = false;       // no image was missing, or it was given up
    bool stalled = false;        // images were missing with nothing being read
    int retries = 0, stalledRetries = 0;
    int waited = 0;              // frames since it was drawn

    /// The whole box when it fits in kMaxWidth, else a slice of that width around `win`, inside the box, starting on a
    /// whole pixel of the map.
    static Rect coverFor(const Rect& box, const Rect& win, float scale);
    /// It is the picture asked for (complete or not).
    bool holds(const Rect& box, const Rect& win, float scale, float time) const;
    /// It must be drawn now. `pending`: the images still being read (ResourceManager::prefetchPending).
    bool needed(const Rect& box, const Rect& win, float scale, float time, size_t pending) const;
    /// Before it is drawn: what it will hold (unchanged when it is only drawn again for its missing images).
    void begin(const Rect& box, const Rect& win, float scale, float time);
    /// After: `missed`, an image was drawn without its pixels.
    void end(bool missed, size_t pending);
};

/// The veil over the rooms known from a map only (the map and its legend).
inline constexpr Color kMapKnownVeil{7, 10, 22, 150};

/// The colour a key (« clebronze »…) and the chests it opens (« bois »…: outremonde::Partie::cle) share on the map;
/// transparent for an object that is not one of these keys.
Color mapKeyColor(const std::string& key);
Color mapChestColor(const std::string& kind);
/// The markers of a closed chest and of a key, outlined, centred on `m`, about 4 × `u` wide (the map and its legend).
void drawMapChest(Renderer& r, Vec2 m, float u, Color c);
void drawMapKey(Renderer& r, Vec2 m, float u, Color c);
/// Les passages cachés: the gold gem of a hidden room found (ui/map/secret_gem.png, four frames of a glint), in `dst`
/// (square), at `time` s. Nothing when the picture is missing.
void drawSecretGem(Renderer& r, ResourceManager& res, const Rect& dst, float time);

/// The map of the pause menu in `area`: only what was explored, with the checkpoints, the
/// exit, the power tablets holding a power the player does not carry (a power left there in
/// exchange, for instance) and the objects still on the ground.
/// Where the map was drawn, and how far it can be scrolled (wider than its frame).
struct PauseMapView {
    Rect dst;
    float scale = 1.0f;          // screen pixels per world pixel
    float minPan = 0.0f, maxPan = 0.0f;  // world units, relative to the window centred on the player
};

/// `drawLevel(dst, win, box, scale)` draws the real level: the part `win` of the world in `dst`, at `scale`; `box`: all
/// that was explored (what scrolling the map can show). The map fills `area`, centred on the player and moved by `pan`
/// (world units) when wider than it.
PauseMapView drawPauseMap(UIContext& ui, GameWorld& world, const ExploredMap& seen, const Rect& area,
                          const std::function<void(const Rect& dst, const Rect& win, const Rect& box, float scale)>& drawLevel, float pan);

}  // namespace cosmic
