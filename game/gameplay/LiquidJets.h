#pragma once

// Simulation 48: the geysers (object « geyser ») and the waves of a pool (props « swell* » of an object « liquid »).
// Pure arithmetic shared by the simulation (what hurts, what lifts), the drawing (what is seen: the very same numbers)
// and the editors (what they outline). docs/LEVEL_FORMAT.md « Geysers et vagues ».

#include <string_view>

#include "engine/core/Math.h"

namespace cosmic {

struct LevelObject;

/// A tile of the editors' grid, in world px (« cases » of the props).
constexpr float kLiquidTile = 16.0f;

// ------------------------------------------------------------------------------------------------- the waves

/// How the waves of a pool move: running to the right, to the left, or swelling in place (standing waves).
enum class SwellMotion { Right, Left, Standing };

/// « swellMotion »: "right", "left", "standing" (anything else: Right).
SwellMotion swellMotion(std::string_view name);

/// The waves of a pool (props of an object « liquid » whose « forme » is « bassin »): its rectangle's top is the level
/// of the liquid at rest; a crest rises `amp` px above it, a trough sinks as deep under it.
struct LiquidSwell {
    float amp = 0.0f;       // px (« swell », in tiles; at most the pool's depth less 8 px)
    float length = 128.0f;  // px from one crest to the next (« swellLength », in tiles)
    float freq = 0.5f;      // crests passing a point each second, or swellings in place (« swellFrequency »)
    SwellMotion motion = SwellMotion::Right;
    bool on() const { return amp > 0.0f; }
    /// How far the surface stands above the level at rest at `x` px from the pool's left edge, at `t` s of its clock
    /// (negative: under it). Deterministic (engine/core/DetMath.h).
    float lift(float x, float t) const;
    /// The highest of lift() over [x0, x1] (px from the pool's left edge, x0 <= x1): exact (the crest inside the span
    /// when there is one, else the higher end).
    float highest(float x0, float x1, float t) const;
};

/// The waves of an object « liquid » of height `depth` px (none for a bubble or without « swell »).
LiquidSwell liquidSwellOf(const LevelObject& o);

// ------------------------------------------------------------------------------------------------ the geysers

/// The settings of a geyser (object « geyser »): its mouth at the middle of the bottom of its rectangle, its column
/// `width` px wide rising up to `height` px above it.
struct GeyserSpec {
    float width = 32.0f;   // « columnWidth » (tiles)
    float height = 128.0f; // « columnHeight » (tiles)
    float period = 4.0f;   // « period » (s): from one jet to the next
    float jet = 1.8f;      // « jetTime » (s): from the moment it leaves the mouth until it is back in
    float warn = 0.8f;     // « warnTime » (s): the bubbling at the mouth before it
    float phase = 0.0f;    // « phase » (s): its cycle moved on by that much
};

GeyserSpec geyserSpecOf(const LevelObject& o);

/// The rise and the fall of a jet (s): a quarter of it at most 0.3 s up, 0.3 of it at most 0.45 s down.
float geyserRiseTime(const GeyserSpec& g);
float geyserFallTime(const GeyserSpec& g);

/// Where a geyser stands `clock` s after its zone woke.
struct GeyserState {
    float height = 0.0f;  // px of column above the mouth (0: none)
    float warn = 0.0f;    // 0..1 while the mouth bubbles before a jet (1: it bursts out)
    bool jetting = false; // between the moment it leaves the mouth and the moment it is back in
};
GeyserState geyserAt(const GeyserSpec& g, float clock);

/// The mouth's centre (the middle of the bottom of the object's rectangle) and the column of `height` px over it.
Vec2 geyserMouth(const LevelObject& o);
Rect geyserColumn(Vec2 mouth, float width, float height);

/// Whether a liquid's kind hurts (« lava », « acid ») or not (« water », « icewater » carry; « sand », a geyser's pillar).
inline bool liquidHurts(std::string_view kind) { return kind != "water" && kind != "icewater" && kind != "sand"; }

}  // namespace cosmic
