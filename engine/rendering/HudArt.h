#pragma once

#include "engine/core/Math.h"
#include "engine/rendering/Renderer.h"
#include "engine/rendering/Texture.h"

namespace cosmic {

class ResourceManager;

/// The pieces of the interface drawn with textures (CLAUDE.md « Graphismes »): the plates, rims, gauges, dots, rings,
/// arcs, lines and fades that the in-game bar (game/gameplay/Hud.cpp) and its neighbours drew with plain shapes. Every
/// call ends in Renderer::drawTexture on the sheet animations/hud_parts.json (ui/hud_parts.png, made by
/// tools/assetgen/hud_parts.py): white frames tinted with the colour asked, drawn with linear filtering. A missing
/// sheet draws nothing (never a fallback shape). Screen space; display only.
class HudArt {
public:
    HudArt(Renderer& r, ResourceManager& res);
    /// The same with the sheet's texture already found (`sheet`: texturePath(), drawn with linear filtering).
    HudArt(Renderer& r, TexturePtr sheet);
    /// The same for a drawing that has the renderer alone: the sheet the last HudArt made from the resources found
    /// (the interface makes one every frame; main() also hands it at start, setShared). Display only.
    explicit HudArt(Renderer& r);
    static void setShared(TexturePtr sheet);
    /// The sheet's texture (ui/hud_parts.png).
    static const char* texturePath();

    /// A plate of dark glass (its sheen over it) filling `box`, its corners rounded `radius` px, tinted `fill`.
    void panel(const Rect& box, float radius, Color fill);
    /// The same plate, its colour going from `top` to `bottom` (the panels and buttons of the menus).
    void panelGradient(const Rect& box, float radius, Color top, Color bottom);
    /// A plain plate of glass light (no grain) from `top` to `bottom`: a sheen, a highlight band.
    void sheen(const Rect& box, float radius, Color top, Color bottom);
    /// Its rim, about `thickness` px thick (the nearest of the sheet's rims at that radius), tinted `c`; a radius of 0:
    /// a square frame of four strips exactly `thickness` thick.
    void rim(const Rect& box, float radius, Color c, float thickness);
    /// A gauge's fill: shaded, its colour going from `top` to `bottom` (the two equal: a single colour).
    void gauge(const Rect& box, float radius, Color top, Color bottom);
    /// A gauge's fill with square ends, its colour going from `left` to `right`.
    void gaugeH(const Rect& box, Color left, Color right, BlendMode blend = BlendMode::Alpha);
    /// A flat plate (a band, a tick, a cover), its corners rounded `radius` px (0: square, its edge soft).
    void flat(const Rect& box, float radius, Color c, BlendMode blend = BlendMode::Alpha);
    /// A shaded dot (a sphere with its highlight) of radius `radius`.
    void dot(Vec2 c, float radius, Color col, BlendMode blend = BlendMode::Alpha);
    /// A flat disc of radius `radius`.
    void disc(Vec2 c, float radius, Color col, BlendMode blend = BlendMode::Alpha);
    /// A flat ellipse (the disc stretched), and an elliptic ring about `thickness` px thick (the rings stretched).
    void ellipse(Vec2 c, float rx, float ry, Color col, BlendMode blend = BlendMode::Alpha);
    void ellipseRing(Vec2 c, float rx, float ry, float thickness, Color col, BlendMode blend = BlendMode::Alpha);
    /// A ring at `radius`, about `thickness` px thick.
    void ring(Vec2 c, float radius, float thickness, Color col, BlendMode blend = BlendMode::Alpha);
    /// An arc at `radius` from `startRad` to `endRad` (y down: clockwise on screen), round ends.
    void arc(Vec2 c, float radius, float thickness, float startRad, float endRad, Color col, BlendMode blend = BlendMode::Alpha);
    /// A line from `a` to `b`, `thickness` px across.
    void line(Vec2 a, Vec2 b, float thickness, Color col, BlendMode blend = BlendMode::Alpha);
    /// The same in the world: `a`, `b` (and `c`, `radius`) in world pixels, through the renderer's view; the thickness
    /// stays in screen pixels.
    void worldLine(Vec2 a, Vec2 b, float thickness, Color col, BlendMode blend = BlendMode::Alpha);
    void worldRing(Vec2 c, float radius, float thickness, Color col, BlendMode blend = BlendMode::Alpha);
    /// Where a fade is opaque.
    enum class Side : uint8_t { Left, Right, Top, Bottom };
    /// A fade filling `box`: `c` at its side `opaque`, nothing at the other.
    void fade(const Rect& box, Color c, Side opaque, BlendMode blend = BlendMode::Alpha);
    /// A streak of light filling `box` across its height, bright at its side `bright` (Left or Right), nothing at the other.
    void streak(const Rect& box, Color c, Side bright, BlendMode blend = BlendMode::Additive);
    /// A vertical gradient filling `box` (as Renderer::fillGradientV): two fades, `top` opaque at its top, `bottom` at its bottom.
    void gradientV(const Rect& box, Color top, Color bottom, BlendMode blend = BlendMode::Alpha);
    /// The same across: `left` opaque at its left, `right` at its right.
    void gradientH(const Rect& box, Color left, Color right, BlendMode blend = BlendMode::Alpha);
    /// A spike (« pointe ») from the middle of its base `base` to its tip `tip`, `width` across its base.
    void spike(Vec2 base, Vec2 tip, float width, Color c, BlendMode blend = BlendMode::Alpha);
    /// A ray of light from `from` (bright, narrow) to `to` (faded out, `width` across there): the frame « rai ».
    void ray(Vec2 from, Vec2 to, float width, Color c, BlendMode blend = BlendMode::Additive);
    /// A tongue of fire from `base` (its width there) to `tip` (the frame « flamme »).
    void flame(Vec2 base, Vec2 tip, float width, Color c, BlendMode blend = BlendMode::Alpha);
    /// A cut gem (« gemme ») from its back `back` to its tip `tip`, `width` across: its upper facets `c`, its lower darker.
    void gem(Vec2 back, Vec2 tip, float width, Color c, BlendMode blend = BlendMode::Alpha);
    /// Any frame of the sheet (`clip`: crane, crane_yeux, coche, croix, losange, etincelle…) into `dst`.
    void sprite(const char* clip, const Rect& dst, Color tint = Color::white(), BlendMode blend = BlendMode::Alpha, float angleDeg = 0.0f,
                bool flipX = false, bool flipY = false);
    /// The same, `size` px a side, centred on `c`.
    void sprite(const char* clip, Vec2 c, float size, Color tint = Color::white(), BlendMode blend = BlendMode::Alpha, float angleDeg = 0.0f) {
        sprite(clip, Rect{c.x - size * 0.5f, c.y - size * 0.5f, size, size}, tint, blend, angleDeg);
    }
    /// A frame drawn as a nine-slice into `box`: its corners `radius` px (the frames' border is 16 px).
    void nineSlice(const char* clip, const Rect& box, float radius, Color tint, BlendMode blend = BlendMode::Alpha);

    /// The texture and source of a frame. False: the sheet or the clip is missing.
    bool frameOf(const char* clip, const Texture*& tex, Rect& src);

private:
    Renderer& r_;
    TexturePtr tex_;
};

/// Every frame of the sheet, in its order (tests: the animation set names them at these places).
const char* const* hudArtClips(int& count);

}  // namespace cosmic
