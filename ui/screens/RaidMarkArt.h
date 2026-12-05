#pragma once

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "engine/core/Math.h"
#include "engine/rendering/Renderer.h"

namespace cosmic {

class ResourceManager;

/// 2.129 (docs/RAIDS.md « Les marques des gigaboss en textures »), display only: what the raids' gigaboss draw over their
/// arena (their zones, the seals of their targets, their gazes and chains, Skullmaw's eye-light, the Jardinier's shears
/// and dial, Graviton's arrow, the carapace) and the Horloger's mechanisms (its portal, its plates and lever, its keys,
/// its bars), drawn with the sheets of tools/assetgen/characters/raid_marks.py — never with plain shapes (a rectangle, a
/// line, a ring, a triangle): only textures and soft lights. Screen space; `clock` in seconds (the scene's).
namespace markart {

/// A zone's nappe (sheet raid_mark_zones, clip `theme`) over `area`: its texture repeated along its long side (`vertical`:
/// a column), soft across it (the zone's own edges at half its strength, a brighter rim inside them, a halo outside) and
/// at its two ends; its pattern streaming `flow` px a second along it (the wind of a sweep: toward where it goes).
struct Zone {
    Rect area;
    std::string theme = "heat";
    Color tint{255, 255, 255, 255};  // its alpha: the nappe's strength
    float flow = 0.0f;
    bool vertical = false;
    float glow = 0.35f;     // an additive pass over it, times tint's alpha (0: none)
    int seed = 0;           // its pattern's offset (two zones side by side never alike)
    float maxTexel = 0.0f;  // a texel never larger than this on screen (a thick zone: its inside repeated across); 0: any
};
void zone(Renderer& r, ResourceManager& res, const Zone& z, float clock);

/// `count` particles (raid_mark_motes, clip `kind`) drifting in `area` at `drift` px a second (they wrap inside it), each
/// fading in and out, `size` px; additive.
void motes(Renderer& r, ResourceManager& res, const Rect& area, const std::string& kind, Color tint, int count, Vec2 drift, float size, float clock,
           int seed);

/// A strip of raid_mark_strips (clip) from `a` to `b`: its start cap at a, its body repeated, its end cap at b; `thick` its
/// height on screen (the texture's 16 rows), `flipY` mirrored across it, `scroll` its body sliding along (px).
void strip(Renderer& r, ResourceManager& res, const std::string& clip, Vec2 a, Vec2 b, float thick, Color tint, float clock, float fps = 12.0f,
           BlendMode blend = BlendMode::Alpha, bool flipY = false, float scroll = 0.0f);

/// A seal of raid_mark_seals: its rune ring (turning, unless it lies on the ground), its fill (`progress` 0..1 from the top,
/// clockwise; < 0 none), `glyph` in its middle ("" none), a soft light under it. `radius`: its ring's; `squash` < 1: lying
/// on the ground (an ellipse); `strong`: the danger is on (it beats).
struct Seal {
    Vec2 center;
    float radius = 20.0f;
    Color tint{255, 255, 255, 255};
    float progress = -1.0f;
    std::string glyph;
    float squash = 1.0f;
    bool strong = false;
    bool ring = true;
    float light = 1.0f;  // the soft light under it (0: none)
};
void seal(Renderer& r, ResourceManager& res, const Seal& s, float clock);

/// A frame of a clip of a sheet (animations/<sheet>.json, its texture smoothed) into `dst`: the frame from clock * fps
/// (looping), or `frame` when >= 0. False when the clip does not exist.
bool sprite(Renderer& r, ResourceManager& res, const char* sheet, const std::string& clip, const Rect& dst, float clock, float fps,
            Color tint = Color::white(), BlendMode blend = BlendMode::Alpha, float angleDeg = 0.0f, int frame = -1, bool flipX = false,
            bool flipY = false);

/// A cone of raid_mark_cones (clip): from `apex` toward `angle` (radians), `half` its half-angle, `length` its reach.
void cone(Renderer& r, ResourceManager& res, const std::string& clip, Vec2 apex, float angle, float half, float length, Color tint, float clock,
          BlendMode blend = BlendMode::Additive, bool flipY = false);

/// The Jardinier's dial over `box`: its face, its hands at these angles (radians, clockwise from noon; the minute hand
/// tinted), a light behind it (`glow` 0..1).
void dial(Renderer& r, ResourceManager& res, const Rect& box, float minute, float hour, Color tint, float glow);

/// Graviton's arrow (assets/ui/gravity_arrow.png, tools/assetgen/boss_arrow.py) centred at `c`, `size` px, pointing at
/// `angle` (radians: 0 right, -pi/2 up).
void arrow(Renderer& r, ResourceManager& res, Vec2 c, float size, float angle, Color tint);

/// A label's capsule: its body tinted `fill`, its rim `rim`.
void pill(Renderer& r, ResourceManager& res, const Rect& box, Color fill, Color rim);
/// A bar: its track (when `track`), its fill from `from` to `to` (0..1 of its width) tinted `fill`.
void bar(Renderer& r, ResourceManager& res, const Rect& box, float from, float to, Color fill, bool track = true);
/// A panel (nine-slice of raid_mark_seals' `panel`), its corners `border` px.
void panel(Renderer& r, ResourceManager& res, const Rect& box, float border);
/// A pressure plate's glowing band along `band` (its rail at the bottom), tinted.
void plate(Renderer& r, ResourceManager& res, const Rect& band, Color tint, float clock);
/// A mechanism's brass base over `box`.
void socle(Renderer& r, ResourceManager& res, const Rect& box);

/// Labels written over the world, each wished at a place (its box), placed one after the other with
/// Hud::placeWorldLabel: moved up past those already placed (and `taken`), slid off the HUD's `panels`; nullopt when no
/// place is free (never one over another, never under a panel, never off the screen).
std::vector<std::optional<Rect>> placeLabels(const std::vector<Rect>& wished, std::vector<Rect> taken, const std::vector<Rect>& panels, float screenW,
                                             float screenH, float gap);

/// Every sheet and the clips this module draws (tests: each exists in its sheet).
const std::vector<std::pair<std::string, std::vector<std::string>>>& clipsUsed();

}  // namespace markart

}  // namespace cosmic
