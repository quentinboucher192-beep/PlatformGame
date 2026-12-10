#pragma once

#include <array>
#include <string>

#include "engine/animation/Animation.h"
#include "engine/core/Math.h"
#include "engine/rendering/Renderer.h"

namespace cosmic {

struct RenderContext;
class ResourceManager;

/// 2.128: the marks of the bosses' attacks (their alerts, their hazards, their shots) drawn with
/// textures only: soft sprites (smoke, halos, marks on the ground, streaks, columns of light,
/// chevrons, dotted lines…) and pixel art (hazard stripes, digits, bones, tentacles, rocks, the
/// Titan's presses and missiles). No raw rectangle, line, circle or triangle: every call ends in
/// Renderer::drawWorldTexture (or drawWorldGlow), so the HUD's threat probe still hears every
/// shape (Renderer::listenTexture). Display only: it reads nothing of the simulation.
///
/// The sheets are made by tools/assetgen/characters/attack_fx.py:
///   animations/attack_soft.json  64x64 white frames, drawn with linear filtering and tinted;
///   animations/attack_fx.json    16x16 pixel art (stripes, digits, armour, bones, tentacles);
///   animations/attack_fx32.json  32x32 pixel art (rocks and their runes, missiles, pebbles);
///   animations/titan_press.json  16x22 (the Titan's press: head pieces, rod);
///   animations/quake_spike.json  32x64 (stone spikes and their veins).
/// A missing sheet draws nothing (never a fallback shape).
class AttackFx {
public:
    /// The soft frames (rows of attack_soft), in the order of the sheet.
    enum class Soft : uint8_t {
        Puff, Wisp, Halo, Mark, Streak, Beam, Chevron, Dash, Spark, Crack, Reticle, Swirl, Rune, RuneCircle, Flake, Fog, Veil,
        Trail, Lane, Pool, Shield, Arc, Count
    };
    /// The pixel-art sheets.
    enum class Sheet : uint8_t { Fx, Fx32, Press, Spike, Count };
    /// Frames of `mark`.
    static constexpr int kTarget = 0, kShadow = 1, kScorch = 2, kSigil = 3;

    explicit AttackFx(RenderContext& ctx);
    AttackFx(Renderer& r, ResourceManager& res, float time);

    Renderer& renderer() { return r_; }
    float time() const { return time_; }

    // ----------------------------------------------------------------- soft sprites
    /// A soft frame (its whole 64 px frame mapped to `size` world px) centred on `center`,
    /// turned `angleDeg` (clockwise on screen). `frame` wraps around the clip's frames.
    void soft(Soft s, int frame, Vec2 center, Vec2 size, Color tint, BlendMode blend = BlendMode::Additive, float angleDeg = 0.0f,
              bool flipX = false);
    /// A soft frame's texture (linear filtering) and source rectangle, for drawing in screen space
    /// (the Phénix's veil of ash). False: the sheet is missing.
    bool softFrame(Soft s, int frame, const Texture*& tex, Rect& src);
    /// The frame of an animated soft clip at the world's time (`fps` frames a second).
    int frameAt(Soft s, float fps, float offset = 0.0f);
    /// A soft line from `a` to `b`: `width` is its glow's width (its bright core about a sixth).
    void streak(Vec2 a, Vec2 b, float width, Color c, BlendMode blend = BlendMode::Additive);
    /// A dotted line: soft dashes `dash` long every `dash + gap`, `width` wide, the first at `phase`.
    void dashed(Vec2 a, Vec2 b, float width, Color c, float dash = 10.0f, float gap = 7.0f, float phase = 0.0f);
    /// An arrow head at `at` pointing along `dir` (a unit vector), `size` long (as the chevrons of
    /// old: its arms spread 1.2 × size). `solid`: a filled head instead of a stroke.
    void chevron(Vec2 at, Vec2 dir, float size, Color c, bool solid = false);
    /// A ring of light of radius `r`, about `thick` world px thick; `squash` flattens it (a ring on
    /// the ground seen slantwise).
    void halo(Vec2 c, float r, float thick, Color col, float squash = 1.0f, BlendMode blend = BlendMode::Additive);
    /// Pieces of 15° of a ring of radius `r` from `from` (radians) over `span`: a progress ring.
    void arcRing(Vec2 c, float r, float from, float span, Color col);
    /// A guard's arc (pieces of 36°) of radius `r` centred on `angle` (radians), `span` wide.
    void shieldArc(Vec2 c, float r, float angle, float span, Color col);
    /// A mark on the ground (a frame of `mark`: kTarget, kShadow, kScorch, kSigil), `half` its
    /// half width, flattened by `squash`.
    void groundMark(int frame, Vec2 at, float half, Color c, float squash = 0.3f, BlendMode blend = BlendMode::Additive);
    /// A column of light (the `beam` frames tiled along y) filling `r`, its streaks running down
    /// at `speed` world px a second.
    void column(const Rect& r, Color c, float speed = 0.0f, BlendMode blend = BlendMode::Additive);
    /// A lane (the `lane` frame tiled along the segment) from `a` to `b`, `width` wide.
    void lane(Vec2 a, Vec2 b, float width, Color c, float scroll = 0.0f);
    /// A crack of light along the ground from `x0` to `x1` at `y`, the frames chained (`seed`
    /// picks them), `height` world px for a 64 px frame.
    void crack(float x0, float x1, float y, float height, Color c, int seed = 0, BlendMode blend = BlendMode::Additive);
    /// A puff of smoke (a frame of `puff`, `variant` wraps) of about `radius` world px.
    void puff(Vec2 at, float radius, int variant, Color c, BlendMode blend = BlendMode::Alpha, float angleDeg = 0.0f);
    /// A wake from `tail` to `head`, `width` wide (bright at its head).
    void trail(Vec2 tail, Vec2 head, float width, Color c, BlendMode blend = BlendMode::Additive);

    // ----------------------------------------------------------------- pixel art
    /// A frame of a pixel-art sheet centred on `center`, `size` world px, turned `angleDeg`.
    void sprite(Sheet sheet, const char* clip, int frame, Vec2 center, Vec2 size, Color tint = Color::white(), float angleDeg = 0.0f,
                bool flipX = false, BlendMode blend = BlendMode::Alpha);
    /// The rows `v0` to `v1` (fractions of its height) of a frame drawn into `dst` (a rod cut
    /// where it ends).
    void spritePart(Sheet sheet, const char* clip, int frame, const Rect& dst, float v0, float v1, Color tint = Color::white());
    /// Hazard stripes (yellow and black) along the ground from `x0` to `x1`, `h` tall above `y`.
    void stripes(float x0, float x1, float y, float h, Color tint = Color::white());
    /// A short number (digits and '+') centred on `at`, `px` world px per font pixel, tinted `c`
    /// (a dark outline baked in the sheet).
    void number(const std::string& text, Vec2 at, float px, Color c);
    /// The frame count of a pixel-art clip (0: missing).
    int frames(Sheet sheet, const char* clip);

private:
    struct SoftClip {
        const AnimationClip* clip = nullptr;
        bool looked = false;
    };
    bool softReady();
    const AnimationClip* softClip(Soft s);
    bool softSrc(Soft s, int frame, Rect& src);
    const AnimationSet* sheet(Sheet s);

    Renderer& r_;
    ResourceManager& res_;
    float time_ = 0.0f;
    bool softLooked_ = false;
    AnimationSetPtr soft_;
    TexturePtr softTex_;
    std::array<SoftClip, static_cast<size_t>(Soft::Count)> softClips_{};
    std::array<AnimationSetPtr, static_cast<size_t>(Sheet::Count)> sheets_{};
    std::array<bool, static_cast<size_t>(Sheet::Count)> sheetLooked_{};
};

/// The dotted line drawn with the renderer alone (no sheet at hand): soft dashes of its glow
/// texture. `thicknessPx` in screen pixels, as the dotted lines of old.
void dashedGlow(Renderer& r, Vec2 a, Vec2 b, Color c, float thicknessPx, float dash = 10.0f, float gap = 7.0f);

}  // namespace cosmic
