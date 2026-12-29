#pragma once

#include <SDL3/SDL.h>

#include <vector>

#include "engine/core/Math.h"
#include "engine/rendering/ShapeProbe.h"
#include "engine/rendering/Texture.h"

namespace cosmic {

enum class BlendMode { Alpha, Additive, Multiply, None };

/// Mapping between world coordinates (pixels of the art) and screen pixels.
struct WorldView {
    Vec2 topLeft;       // world point shown at screen pixel (0, 0)
    float scale = 1.0f; // screen pixels per world pixel
    int screenW = 1;    // size of the viewport in pixels
    int screenH = 1;
    Vec2 origin;        // screen position of the viewport's top-left (editors' sub-views)

    Vec2 toScreen(Vec2 w) const { return (w - topLeft) * scale; }
    Vec2 toWorld(Vec2 s) const { return s / scale + topLeft; }
    Rect toScreen(const Rect& r) const {
        Vec2 p = toScreen(r.pos());
        return {p.x, p.y, r.w * scale, r.h * scale};
    }
    Rect visibleWorld() const {
        Vec2 tl = toWorld(origin);
        return {tl.x, tl.y, screenW / scale, screenH / scale};
    }
};

/// Thin, stateful wrapper around SDL_Renderer with 2D primitives used by the game,
/// the UI and the editors. Screen-space functions take pixels; world-space functions
/// go through the current WorldView.
class Renderer {
public:
    bool init(SDL_Window* window, bool vsync);
    void shutdown();

    SDL_Renderer* sdl() const { return renderer_; }
    int width() const { return width_; }
    int height() const { return height_; }
    void refreshOutputSize();
    void setVSync(bool on);

    void beginFrame(Color clear);
    void present();

    /// A texture to draw into; `source` names it (« <target> »; 2.143: « <terrain> » for the terrain's chunks, counted
    /// apart in the reports: Texture::Kind). 2.151: `scale` texels per logical pixel (w × h logical; what is drawn into it
    /// is in its texels).
    TexturePtr createTarget(int w, int h, bool linearFilter, const char* source = "<target>", int scale = 1);
    /// 2.151 (docs/ASSET_OVERRIDES.md « Haute résolution »): `scale` > 1 — the surface is that many texels per logical
    /// pixel (a ×2 / ×4 replacement): its texture's logical size is the surface's divided by it, and it is filtered
    /// smoothly (scaleModeFor), whatever `pixelArt`.
    TexturePtr textureFromSurface(SDL_Surface* surface, const std::string& source, bool pixelArt, int scale = 1);
    /// The filter of an image: PIXELART for pixel art at ×1 (sharp texels, their edges smoothed when enlarged by a
    /// fraction), LINEAR for a smooth image and for any ×2 / ×4 one (measured: docs/ASSET_OVERRIDES.md « Filtrage »).
    static SDL_ScaleMode scaleModeFor(bool pixelArt, int scale) {
        return pixelArt && scale <= 1 ? SDL_SCALEMODE_PIXELART : SDL_SCALEMODE_LINEAR;
    }
    /// 2.151: a source rectangle in a texture's logical pixels → its texels (× its scale). Enlarged on screen, a texture
    /// above ×1 takes just enough off each side (at most half a texel) for the smooth filter never to read the
    /// neighbouring frame of a sheet (a line at a frame's edge); a copy texel for pixel or a reduction stays exact.
    static SDL_FRect texelRect(const Rect& src, int scale, float dstW, float dstH);
    /// nullptr = window. 2.229: false (nothing changed) for a target made before the graphics card was reset.
    bool setTarget(const TexturePtr& target);
    /// 2.229: SDL_EVENT_RENDER_DEVICE_RESET (Application): every texture made before is dead (Texture::stale()); the
    /// renderer's own (the glow) made again.
    void deviceReset();
    const TexturePtr& glowTexture() const { return glow_; }

    // ------------------------------------------------------------- screen space
    void drawTexture(const Texture& tex, const Rect* src, const Rect& dst, Color tint = Color::white(),
                     BlendMode blend = BlendMode::Alpha, bool flipX = false, bool flipY = false,
                     float angleDeg = 0.0f, const Vec2* pivot = nullptr);
    /// Draws a texture with 9-slice scaling (border in source pixels, scaled by `borderScale`).
    void drawNineSlice(const Texture& tex, const Rect& src, float border, const Rect& dst, float borderScale,
                       Color tint = Color::white());
    void fillRect(const Rect& r, Color c, BlendMode blend = BlendMode::Alpha);
    void drawRect(const Rect& r, Color c, float thickness = 1.0f);
    void drawLine(Vec2 a, Vec2 b, Color c, float thickness = 1.0f, BlendMode blend = BlendMode::Alpha);
    void fillCircle(Vec2 center, float radius, Color c, BlendMode blend = BlendMode::Alpha);
    void drawCircle(Vec2 center, float radius, Color c, float thickness = 1.0f);
    void fillGradientV(const Rect& r, Color top, Color bottom, BlendMode blend = BlendMode::Alpha);
    void fillGradientH(const Rect& r, Color left, Color right, BlendMode blend = BlendMode::Alpha);
    void fillRoundedRect(const Rect& r, float radius, Color c);
    void fillRoundedRectGradient(const Rect& r, float radius, Color top, Color bottom);
    void drawRoundedRect(const Rect& r, float radius, Color c, float thickness = 1.0f);
    void fillConvexPolygon(const std::vector<Vec2>& pts, Color c, BlendMode blend = BlendMode::Alpha);
    void fillTriangle(Vec2 a, Vec2 b, Vec2 c, Color col, BlendMode blend = BlendMode::Alpha);
    void drawGlow(Vec2 center, float radius, Color c, BlendMode blend = BlendMode::Additive);
    void drawRing(Vec2 center, float radius, float thickness, Color c, BlendMode blend = BlendMode::Alpha);
    void drawArc(Vec2 center, float radius, float thickness, float startRad, float endRad, Color c);

    void pushClip(const Rect& r);
    void popClip();
    /// The clip in force (nullptr: none).
    const Rect* currentClip() const { return clipStack_.empty() ? nullptr : &clipStack_.back(); }

    /// 2.60, display only: every colour drawn is multiplied by this opacity (0..1), textures
    /// and text included (a block of the HUD faded over the action). Restore it after use.
    void setOpacity(float k) { opacity_ = std::clamp(k, 0.0f, 1.0f); }
    float opacity() const { return opacity_; }
    /// 2.60, display only: told about every shape drawn while it is set, before the opacity
    /// (ShapeBounds: what a block of the HUD covers; CoverageProbe: which blocks the boss's
    /// attacks touch). nullptr: none. Restore the previous one after use.
    void setListener(ShapeListener* l) { listener_ = l; }
    ShapeListener* listener() const { return listener_; }
    /// Raw triangles (screen space), optionally textured: meshes such as the online globe.
    void drawGeometry(const Texture* tex, const std::vector<SDL_Vertex>& verts, const std::vector<int>& idx,
                      BlendMode blend = BlendMode::Alpha) {
        geometry(verts, idx, blend, tex ? tex->sdl() : nullptr);
    }

    // -------------------------------------------------------------- world space
    void setView(const WorldView& v) { view_ = v; }
    const WorldView& view() const { return view_; }
    void drawWorldTexture(const Texture& tex, const Rect* src, const Rect& worldDst, Color tint = Color::white(),
                          BlendMode blend = BlendMode::Alpha, bool flipX = false, float angleDeg = 0.0f,
                          const Vec2* worldPivotOffset = nullptr, bool flipY = false);
    void fillWorldRect(const Rect& r, Color c, BlendMode blend = BlendMode::Alpha);
    void drawWorldRect(const Rect& r, Color c, float thicknessPx = 1.0f);
    void drawWorldLine(Vec2 a, Vec2 b, Color c, float thicknessPx = 1.0f, BlendMode blend = BlendMode::Alpha);
    void drawWorldGlow(Vec2 center, float radius, Color c, BlendMode blend = BlendMode::Additive);
    void drawWorldCircle(Vec2 center, float radius, Color c, float thicknessPx = 1.0f);
    void fillWorldCircle(Vec2 center, float radius, Color c, BlendMode blend = BlendMode::Alpha);

    /// Statistics for the debug overlay.
    int drawCallsLastFrame() const { return lastDrawCalls_; }

    /// 2.238 (docs/PERFORMANCE.md « Les envois à la carte graphique »): what is drawn goes to the graphics card at least
    /// every this many vertices (Direct3D 11 makes 6 of each image: 2 048 images, 384 Ko). SDL sizes each of its 8
    /// vertex buffers to the longest queue it ever sent and never makes one smaller, and every later sending, however
    /// small, takes a whole buffer anew from the driver while the card still reads the last one: one long queue (the
    /// whole Outremonde drawn for the pause map), then a sending per chunk, and the driver held 3 Go.
    static constexpr size_t kMaxBatchVertices = 12288;
    /// Sends what is queued now (SDL_FlushRenderer), the count started again.
    void flush();
    /// SDL_SetRenderTarget with a target kept as SDL's own (one given back after drawing into another): SDL sends the
    /// queue as the target changes, the count starts again.
    bool setTargetRaw(SDL_Texture* t);
    /// The longest queue sent since resetBatchStats (vertices, as counted here); tests and measures.
    size_t largestBatchVertices() const { return largestBatch_; }
    void resetBatchStats() { largestBatch_ = 0; }
    /// Tests and measures: another bound (0: none, as before 2.238); each queue sent, in vertices, given to `log`.
    void setMaxBatchVertices(size_t n) { maxBatch_ = n; }
    void setBatchLog(std::vector<size_t>* log) { batchLog_ = log; }

    static SDL_BlendMode toSdl(BlendMode b);

private:
    void geometry(const std::vector<SDL_Vertex>& verts, const std::vector<int>& idx, BlendMode blend,
                  SDL_Texture* tex = nullptr);
    Rect snap(const Rect& r) const;
    uint8_t faded(uint8_t a) const {
        return opacity_ >= 1.0f ? a : static_cast<uint8_t>(static_cast<float>(a) * opacity_ + 0.5f);
    }
    void listenTexture(const Texture& tex, const Rect& dst, uint8_t alpha, float angleDeg, const Vec2* pivot);
    /// `verts` more queued (as Direct3D 11 counts them: 6 an image); past maxBatch_, sent (flush).
    void queued(size_t verts);
    /// SDL sent the queue itself (a target changed, the frame presented): the count starts again.
    void sent();

    SDL_Renderer* renderer_ = nullptr;
    int width_ = 1;
    int height_ = 1;
    WorldView view_;
    TexturePtr glow_;
    void makeGlow();
    std::vector<Rect> clipStack_;
    std::vector<SDL_Vertex> scratchVerts_;
    std::vector<int> scratchIdx_;
    int drawCalls_ = 0;
    int lastDrawCalls_ = 0;
    size_t batch_ = 0;         // vertices queued since the last sending (2.238)
    size_t largestBatch_ = 0;  // the longest queue sent since resetBatchStats
    size_t maxBatch_ = kMaxBatchVertices;
    std::vector<size_t>* batchLog_ = nullptr;
    float opacity_ = 1.0f;
    ShapeListener* listener_ = nullptr;
    std::vector<SDL_Vertex> fadeVerts_;
};

/// 2.60, display only: a group of shapes drawn at an opacity (times the renderer's own), and
/// measured: area() is what they really cover on screen (a block of the HUD). The renderer's
/// opacity and listener are given back at the end of the group.
class DrawGroup {
public:
    DrawGroup(Renderer& r, float opacity) : r_(r), opacity_(r.opacity()), listener_(r.listener()) {
        r_.setOpacity(opacity_ * opacity);
        r_.setListener(&bounds_);
    }
    ~DrawGroup() {
        r_.setListener(listener_);
        r_.setOpacity(opacity_);
    }
    DrawGroup(const DrawGroup&) = delete;
    DrawGroup& operator=(const DrawGroup&) = delete;
    Rect area() const { return bounds_.area(); }

private:
    Renderer& r_;
    float opacity_;
    ShapeListener* listener_;
    ShapeBounds bounds_;
};

}  // namespace cosmic
