#pragma once

#include <functional>
#include <optional>
#include <string_view>

#include "engine/core/Math.h"

namespace cosmic {

struct RenderContext;
struct AnimationSet;
struct AnimationClip;
struct LiquidShape;
struct LiquidSwell;
struct GeyserState;
class Texture;

/// The liquids' sheets (tools/assetgen/environment/liquid_visuals.py): 64 × 64 frames, each in a
/// gutter of 2 pixels that repeats it (the texture filter never reads the next frame of the sheet).
constexpr float kLiquidGutter = 2.0f;
/// Frame `frame` of a clip of a liquid's sheet: its picture, inside its gutter.
Rect liquidFrame(const AnimationSet& set, const AnimationClip& clip, int frame);

/// What a liquid is (its sheet's particles and how they fly).
enum class LiquidKind { Lava, Plasma, Tide, Acid, Embers, Souls };

/// The look of a body of liquid (display only): the bosses' floods, the raids' magma and acid, the
/// pools and curtains of the arenas. Its colours tint its sheet (tools/assetgen/environment/
/// liquid_visuals.py: animations/flood_<look>.json), which draws it: no shape is drawn by hand.
struct LiquidLook {
    Color shallow;                // the body just under its surface (its alpha: a little see-through)
    Color deep;                   // the body at its depth: darker, more opaque
    Color crest;                  // the bright line of its surface (additive)
    Color foam;                   // its foam, its glints, its bubbles (additive)
    Color light;                  // its glow (light map)
    bool glowsInside = false;     // acid, lava, plasma: lit from within too (not the dark water)
    LiquidKind kind = LiquidKind::Lava;
    const char* sheet = "animations/flood_lava.json";  // its textures
    float drift = 5.0f;           // px/s: its body and its surface drift sideways
    float fallSpeed = 70.0f;      // px/s: a curtain of it flows down (negative: up, fire and souls)
    float waves = 1.0f;           // the height of its swell (1: water; less: thick lava, a heap of bones)
    bool opaque = false;          // the raids' magma: nothing shows through it
    bool bubblesInside = false;   // see-through: bubbles rising inside it, not only at its surface
};

/// The look of a liquid (`BossHazards::Flood::look`, a damage zone's style): "" / "lava", "magma"
/// (the raids' molten rock: lava nothing shows through), "plasma", "tide" (the dark water of the
/// abyss), "acid", "embers" (the Phénix's nest), "souls" (the Liche's ossuary). `accent`: the boss's
/// light (the tide's crests, the acid's glow).
LiquidLook liquidLook(std::string_view look, Color accent);

/// The look of a pool (an object « liquid » of `kind`: water, lava, acid, icewater), the same as every other body of
/// liquid in the game: the lava's and the acid's own, the water's from the dark water's sheet in its own colours.
/// `waveHeight`: its « waveHeight » (its swell's height).
LiquidLook liquidPoolLook(std::string_view kind, float waveHeight = 1.0f);

/// The liquid of a damage zone's style (its pool, its curtain): "magma" (the raids'), "plasma",
/// "abyss" → "tide" (the dark water), "embers", "souls"; "toxic" → "acid" (its mist, or the
/// raids' acid over the actors).
std::string_view liquidOfZone(std::string_view style);

/// How a body of liquid moves at this moment (display only, from its own timing: never a rule).
struct LiquidMotion {
    float surge = 0.0f;   // 0..1: rising (swells rolling in from its walls, froth, more bubbles)
    float settle = 0.0f;  // 0..1: just risen (its waves dying down)
    float recede = 0.0f;  // 0..1: draining (0: not); traces above its surface fading with it
    float peakY = 0.0f;   // with recede: the highest surface it reached (its traces from there)
    /// A pool with waves (simulation 48): its surface at x (world y), the very one that hurts, in place of its own
    /// swell; `reach`: how high over its level it may rise (px).
    std::function<float(float)> surface;
    float reach = 0.0f;
};

/// The motion of a liquid that rises in `rise` s, stands `hold` s and drains in `fall` s, at `age`
/// (a boss's flood): its swells roll in while it rises (strongest when it rises fastest), die down
/// once it stands, its traces (from `peakY`, its highest surface) fade as it drains.
LiquidMotion liquidMotion(float age, float rise, float hold, float fall, float peakY);

/// The swell of a surface at x (world px, up > 0): waves of several lengths running along it, tall
/// swells rolling in from its walls while it rises, a meniscus against each wall. Whatever the
/// motion, never further than kMaxSwell from its level (what hurts is under its level).
constexpr float kMaxSwell = 9.0f;
float liquidSwell(float x, float t, float left, float right, float waves, const LiquidMotion& m);

/// Draws a body of liquid filling `body` from its surface (body.y, its swell, crest and skin) down
/// to body.bottom(), wall to wall (body.x .. body.right()): its textured body darker deeper, the
/// light under its surface, bubbles rising and popping, what flies over it, a soft edge against
/// each wall, its glow over it, and the traces it leaves as it drains. Solid down to
/// `solidBottom`, from there it fades out to body.bottom() (it melts into the ground under its
/// floor). `alpha` scales it (fading in). Display only (time-driven).
void drawLiquidBody(RenderContext& ctx, const Rect& body, float solidBottom, const LiquidLook& look, float t, float alpha = 1.0f,
                    const LiquidMotion& motion = {});

/// Draws a curtain or a cascade of liquid filling `r` (flowing along its height, its edges soft and
/// wavering, mist and splashes at its foot). `pouring`: a cascade still running down (its front at
/// r.bottom(), not standing on a floor). Display only.
void drawLiquidFall(RenderContext& ctx, const Rect& r, const LiquidLook& look, float t, float alpha = 1.0f, bool pouring = false);

/// The warning before a liquid rises from the floor at `floorY` (from `left` to `right`) up to
/// `levelY`: the floor cracking or seeping, bubbles multiplying, a haze rising to where it will
/// reach, its future crest shimmering there. `k`: 0 (just announced) .. 1 (it rises). Display only.
void drawLiquidWarning(RenderContext& ctx, float left, float right, float floorY, float levelY, const LiquidLook& look, float t, float k);

/// A damage zone drawn as its liquid (game/gameplay/entities/LiquidZones.cpp): a pool (wider than
/// tall) or a curtain of `style`'s liquid (liquidOfZone), fading in as it is switched on (`shown`
/// 0..1; it hurts at once: its swell rolls in as it appears); switched off, it drains away (a pool
/// sinks leaving its traces, a curtain falls away from its top). Display only.
void drawLiquidZone(RenderContext& ctx, const Rect& box, std::string_view style, bool active, float shown);

/// Lot E (2.236): a bubble of liquid floating in the air (an object « liquid » whose « forme » is not « bassin »):
/// its inside textured and moving, filling `shape` (clipped to its outline), its glowing membrane wobbling a little
/// (`wobble`: its « waveHeight »), the light it catches; `kind`: acid, water, lava, icewater. Everything comes from
/// the bubbles' sheet (tools/assetgen/environment/liquid_bubbles.py, animations/liquid_bubbles.json). Display only.
void drawLiquidBubble(RenderContext& ctx, const LiquidShape& shape, std::string_view kind, float t, float wobble = 1.0f);

/// Simulation 48: a geyser (object « geyser »): its foot welling as it warns, its column of `width` px rising from
/// `mouth` as high as `state` says, sliding up, its head of froth — pixel art from its sheet, never stretched
/// (tools/assetgen/environment/liquid_geysers.py, animations/liquid_geysers.json). `alpha` scales it. `surface`: a
/// mouth in a pool, the pool's level at rest — the jet is seen rising out of that flat surface, not through the pool
/// from its floor (a geyser comes out of a flat surface: the ground, a pool without waves). `kind` "sand": a pillar
/// of sand. Display only.
void drawGeyser(RenderContext& ctx, std::string_view kind, Vec2 mouth, float width, const GeyserState& state, float t,
                float alpha = 1.0f, std::optional<float> surface = std::nullopt);

/// A toxic mist hanging in a zone, drifting, rising from its floor (the acid's haze). Display only.
void drawToxicMist(RenderContext& ctx, const Rect& box, float shown);

}  // namespace cosmic
