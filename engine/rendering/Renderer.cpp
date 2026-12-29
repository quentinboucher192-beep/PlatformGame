#include "engine/rendering/Renderer.h"

#include <algorithm>
#include <cmath>

#include "engine/core/Log.h"
#include "engine/rendering/ShapeProbe.h"

namespace cosmic {

namespace {
SDL_FColor fcolor(Color c) { return {c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, c.a / 255.0f}; }
SDL_FRect frect(const Rect& r) { return {r.x, r.y, r.w, r.h}; }
SDL_Vertex vert(Vec2 p, Color c, Vec2 uv = {}) { return {{p.x, p.y}, fcolor(c), {uv.x, uv.y}}; }
}  // namespace

SDL_BlendMode Renderer::toSdl(BlendMode b) {
    switch (b) {
        case BlendMode::Alpha: return SDL_BLENDMODE_BLEND;
        case BlendMode::Additive: return SDL_BLENDMODE_ADD;
        case BlendMode::Multiply: return SDL_BLENDMODE_MOD;
        case BlendMode::None: return SDL_BLENDMODE_NONE;
    }
    return SDL_BLENDMODE_BLEND;
}

bool Renderer::init(SDL_Window* window, bool vsync) {
    renderer_ = SDL_CreateRenderer(window, nullptr);
    if (!renderer_) {
        Log::error("SDL_CreateRenderer failed: {}", SDL_GetError());
        return false;
    }
    Log::info("Renderer: {}", SDL_GetRendererName(renderer_));
    setVSync(vsync);
    refreshOutputSize();

    makeGlow();
    return true;
}

void Renderer::makeGlow() {
    // Procedural smooth radial glow used for lights and bloom-like effects.
    const int gs = 128;
    SDL_Surface* s = SDL_CreateSurface(gs, gs, SDL_PIXELFORMAT_RGBA32);
    if (s) {
        auto* px = static_cast<uint8_t*>(s->pixels);
        for (int y = 0; y < gs; ++y) {
            for (int x = 0; x < gs; ++x) {
                float dx = (x + 0.5f) / gs * 2.0f - 1.0f;
                float dy = (y + 0.5f) / gs * 2.0f - 1.0f;
                float d = std::sqrt(dx * dx + dy * dy);
                float a = std::clamp(1.0f - d, 0.0f, 1.0f);
                a = a * a * (3.0f - 2.0f * a);  // smoothstep falloff
                uint8_t* p = px + y * s->pitch + x * 4;
                p[0] = p[1] = p[2] = 255;
                p[3] = static_cast<uint8_t>(a * 255.0f);
            }
        }
        glow_ = textureFromSurface(s, "<glow>", false);
        SDL_DestroySurface(s);
    }
}

void Renderer::deviceReset() {
    Texture::deviceReset();
    glow_.reset();
    makeGlow();
}

void Renderer::shutdown() {
    glow_.reset();
    if (renderer_) SDL_DestroyRenderer(renderer_);
    renderer_ = nullptr;
}

void Renderer::refreshOutputSize() {
    int w = 1, h = 1;
    SDL_GetCurrentRenderOutputSize(renderer_, &w, &h);
    width_ = std::max(1, w);
    height_ = std::max(1, h);
}

void Renderer::setVSync(bool on) {
    if (!SDL_SetRenderVSync(renderer_, on ? 1 : 0)) Log::warn("VSync change failed: {}", SDL_GetError());
}

void Renderer::beginFrame(Color clear) {
    refreshOutputSize();
    SDL_SetRenderDrawColor(renderer_, clear.r, clear.g, clear.b, 255);
    SDL_RenderClear(renderer_);
    drawCalls_ = 0;
}

void Renderer::present() {
    lastDrawCalls_ = drawCalls_;
    SDL_RenderPresent(renderer_);
    sent();
}

void Renderer::flush() {
    if (renderer_) SDL_FlushRenderer(renderer_);
    sent();
}

bool Renderer::setTargetRaw(SDL_Texture* t) {
    sent();
    return SDL_SetRenderTarget(renderer_, t);
}

void Renderer::queued(size_t verts) {
    batch_ += verts;
    if (maxBatch_ > 0 && batch_ >= maxBatch_) flush();
}

void Renderer::sent() {
    if (batch_ == 0) return;
    largestBatch_ = std::max(largestBatch_, batch_);
    if (batchLog_) batchLog_->push_back(batch_);
    batch_ = 0;
}

TexturePtr Renderer::createTarget(int w, int h, bool linearFilter, const char* source, int scale) {
    scale = std::max(1, scale);
    SDL_Texture* t = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, w * scale, h * scale);
    if (!t) {
        Log::error("Render target {}x{} creation failed: {}", w * scale, h * scale, SDL_GetError());
        return nullptr;
    }
    SDL_SetTextureScaleMode(t, linearFilter ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_PIXELART);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    return std::make_shared<Texture>(t, w, h, source ? source : "<target>", scale);
}

TexturePtr Renderer::textureFromSurface(SDL_Surface* surface, const std::string& source, bool pixelArt, int scale) {
    // 2.151: a scale the surface is not a whole multiple of (never from the checked files): drawn as it is (×1).
    if (scale > 1 && (surface->w % scale != 0 || surface->h % scale != 0)) scale = 1;
    scale = std::max(1, scale);
    SDL_Texture* t = SDL_CreateTextureFromSurface(renderer_, surface);
    if (!t) {
        Log::error("Texture creation failed for {}: {}", source, SDL_GetError());
        return nullptr;
    }
    SDL_SetTextureScaleMode(t, scaleModeFor(pixelArt, scale));
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    return std::make_shared<Texture>(t, surface->w / scale, surface->h / scale, source, scale);
}

SDL_FRect Renderer::texelRect(const Rect& src, int scale, float dstW, float dstH) {
    if (scale <= 1) return frect(src);
    const float k = static_cast<float>(scale);
    SDL_FRect s{src.x * k, src.y * k, src.w * k, src.h * k};
    // Enlarged (more screen pixels than texels), the smooth filter of the first and last pixels would read up to half a
    // texel beyond the rectangle (the neighbouring frame of a sheet: a line at its edge). Taken off each side: just what
    // keeps those pixels' centres half a texel inside, d = (N − n) / (2 (N − 1)) for n texels on N pixels. A copy texel
    // for pixel (a ×4 image at 4 screen pixels per world pixel, a tile into a chunk of its scale) or a reduction reads
    // nothing outside: kept exact. Measured (docs/ASSET_OVERRIDES.md « Haute résolution »): half a texel taken off
    // every scaled draw tripled the error of a ×4 sprite; this keeps it within 0.2 of the exact rectangle's (×2: 1.1).
    auto inset = [](float& pos, float& len, float screen) {
        screen = std::abs(screen);
        if (len < 2.0f || screen <= len + 0.01f || screen <= 1.0f) return;
        const float d = 0.5f * (screen - len) / (screen - 1.0f);
        pos += d;
        len -= 2.0f * d;
    };
    inset(s.x, s.w, dstW);
    inset(s.y, s.h, dstH);
    return s;
}

bool Renderer::setTarget(const TexturePtr& target) {
    // 2.229: a target made before the graphics card was reset is empty (Direct3D 11: SDL would read a null pointer):
    // the drawing stays where it was, and who keeps the target makes it again (stale()).
    if (target && target->stale()) return false;
    SDL_Texture* t = target ? target->sdl() : nullptr;
    if (target && !t) return false;
    sent();  // SDL sends the queue as the target changes
    return SDL_SetRenderTarget(renderer_, t);
}

Rect Renderer::snap(const Rect& r) const {
    float x0 = std::round(r.x), y0 = std::round(r.y);
    float x1 = std::round(r.x + r.w), y1 = std::round(r.y + r.h);
    return {x0, y0, x1 - x0, y1 - y0};
}

void Renderer::listenTexture(const Texture& tex, const Rect& dst, uint8_t alpha, float angleDeg, const Vec2* pivot) {
    if (!listener_ || alpha < ShapeListener::kMinAlpha) return;
    if (glow_ && &tex == glow_.get()) {
        listener_->glow(dst.center(), dst.w * 0.5f);  // a soft light: its core only
        return;
    }
    if (angleDeg == 0.0f) {
        listener_->rect(dst);
        return;
    }
    // Turned about its pivot (clockwise on screen, as SDL draws it): its four corners.
    const Vec2 c = pivot ? Vec2{dst.x + pivot->x, dst.y + pivot->y} : dst.center();
    const float a = angleDeg * kPi / 180.0f, cs = std::cos(a), sn = std::sin(a);
    auto turn = [&](Vec2 p) {
        const Vec2 d = p - c;
        return Vec2{c.x + d.x * cs - d.y * sn, c.y + d.x * sn + d.y * cs};
    };
    const Vec2 p0 = turn({dst.x, dst.y}), p1 = turn({dst.right(), dst.y}), p2 = turn({dst.right(), dst.bottom()}), p3 = turn({dst.x, dst.bottom()});
    listener_->triangle(p0, p1, p2);
    listener_->triangle(p0, p2, p3);
}

void Renderer::drawTexture(const Texture& tex, const Rect* src, const Rect& dst, Color tint, BlendMode blend,
                           bool flipX, bool flipY, float angleDeg, const Vec2* pivot) {
    SDL_Texture* t = tex.sdl();
    if (!t) return;
    listenTexture(tex, dst, tint.a, angleDeg, pivot);
    SDL_SetTextureColorMod(t, tint.r, tint.g, tint.b);
    SDL_SetTextureAlphaMod(t, faded(tint.a));
    SDL_SetTextureBlendMode(t, toSdl(blend));
    SDL_FRect s;
    // 2.151: the source in the texture's logical pixels, drawn from its texels (× its scale: a ×2 / ×4 replacement).
    if (src) s = texelRect(*src, tex.scale(), dst.w, dst.h);
    SDL_FRect d = frect(dst);
    int flip = SDL_FLIP_NONE;
    if (flipX) flip |= SDL_FLIP_HORIZONTAL;
    if (flipY) flip |= SDL_FLIP_VERTICAL;
    if (angleDeg != 0.0f || flip != SDL_FLIP_NONE) {
        SDL_FPoint c{dst.w * 0.5f, dst.h * 0.5f};
        if (pivot) c = {pivot->x, pivot->y};
        SDL_RenderTextureRotated(renderer_, t, src ? &s : nullptr, &d, angleDeg, &c, static_cast<SDL_FlipMode>(flip));
    } else {
        SDL_RenderTexture(renderer_, t, src ? &s : nullptr, &d);
    }
    ++drawCalls_;
    queued(6);
}

void Renderer::drawNineSlice(const Texture& tex, const Rect& src, float border, const Rect& dst, float borderScale,
                             Color tint) {
    SDL_Texture* t = tex.sdl();
    if (!t) return;
    listenTexture(tex, dst, tint.a, 0.0f, nullptr);
    SDL_SetTextureColorMod(t, tint.r, tint.g, tint.b);
    SDL_SetTextureAlphaMod(t, faded(tint.a));
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    // 2.151: the source and its border in texels (× the texture's scale), the corners drawn at the same size.
    const float k = static_cast<float>(tex.scale());
    SDL_FRect s{src.x * k, src.y * k, src.w * k, src.h * k};
    SDL_FRect d = frect(dst);
    SDL_RenderTexture9Grid(renderer_, t, &s, border * k, border * k, border * k, border * k,
                           (borderScale > 0.0f ? borderScale : 1.0f) / k, &d);
    ++drawCalls_;
    queued(9 * 6);
}

void Renderer::fillRect(const Rect& r, Color c, BlendMode blend) {
    if (listener_ && c.a >= ShapeListener::kMinAlpha) listener_->rect(r);
    SDL_SetRenderDrawBlendMode(renderer_, toSdl(blend));
    SDL_SetRenderDrawColor(renderer_, c.r, c.g, c.b, faded(c.a));
    SDL_FRect f = frect(r);
    SDL_RenderFillRect(renderer_, &f);
    ++drawCalls_;
    queued(6);
}

void Renderer::drawRect(const Rect& r, Color c, float t) {
    if (t <= 1.0f) {
        if (listener_ && c.a >= ShapeListener::kMinAlpha) listener_->rect(r);
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer_, c.r, c.g, c.b, faded(c.a));
        SDL_FRect f = frect(r);
        SDL_RenderRect(renderer_, &f);
        ++drawCalls_;
        queued(4 * 6);
        return;
    }
    fillRect({r.x, r.y, r.w, t}, c);
    fillRect({r.x, r.bottom() - t, r.w, t}, c);
    fillRect({r.x, r.y + t, t, r.h - 2 * t}, c);
    fillRect({r.right() - t, r.y + t, t, r.h - 2 * t}, c);
}

void Renderer::geometry(const std::vector<SDL_Vertex>& verts, const std::vector<int>& idx, BlendMode blend,
                        SDL_Texture* tex) {
    if (verts.empty()) return;
    if (listener_) {
        // Each triangle, unless all its corners are too faint to be seen.
        const float minA = static_cast<float>(ShapeListener::kMinAlpha) / 255.0f;
        const size_t n = idx.empty() ? verts.size() : idx.size();
        auto at = [&](size_t i) -> const SDL_Vertex& { return verts[idx.empty() ? i : static_cast<size_t>(idx[i])]; };
        for (size_t i = 0; i + 2 < n; i += 3) {
            const SDL_Vertex &a = at(i), &b = at(i + 1), &c = at(i + 2);
            if (std::max({a.color.a, b.color.a, c.color.a}) < minA) continue;
            listener_->triangle({a.position.x, a.position.y}, {b.position.x, b.position.y}, {c.position.x, c.position.y});
        }
    }
    const std::vector<SDL_Vertex>* drawn = &verts;
    if (opacity_ < 1.0f) {
        fadeVerts_ = verts;
        for (auto& v : fadeVerts_) v.color.a *= opacity_;
        drawn = &fadeVerts_;
    }
    SDL_SetRenderDrawBlendMode(renderer_, toSdl(blend));
    if (tex) SDL_SetTextureBlendMode(tex, toSdl(blend));
    SDL_RenderGeometry(renderer_, tex, drawn->data(), static_cast<int>(drawn->size()),
                       idx.empty() ? nullptr : idx.data(), static_cast<int>(idx.size()));
    ++drawCalls_;
    queued(idx.empty() ? drawn->size() : idx.size());
}

void Renderer::drawLine(Vec2 a, Vec2 b, Color c, float thickness, BlendMode blend) {
    if (thickness <= 1.0f) {
        if (listener_ && c.a >= ShapeListener::kMinAlpha) listener_->segment(a, b);
        SDL_SetRenderDrawBlendMode(renderer_, toSdl(blend));
        SDL_SetRenderDrawColor(renderer_, c.r, c.g, c.b, faded(c.a));
        SDL_RenderLine(renderer_, a.x, a.y, b.x, b.y);
        ++drawCalls_;
        queued(6);
        return;
    }
    Vec2 d = (b - a).normalized();
    Vec2 n{-d.y * thickness * 0.5f, d.x * thickness * 0.5f};
    scratchVerts_ = {vert(a + n, c), vert(b + n, c), vert(b - n, c), vert(a - n, c)};
    scratchIdx_ = {0, 1, 2, 0, 2, 3};
    geometry(scratchVerts_, scratchIdx_, blend);
}

void Renderer::fillCircle(Vec2 center, float radius, Color c, BlendMode blend) {
    int seg = std::clamp(static_cast<int>(radius * 0.8f), 12, 64);
    scratchVerts_.clear();
    scratchIdx_.clear();
    scratchVerts_.push_back(vert(center, c));
    for (int i = 0; i <= seg; ++i) {
        float a = 2.0f * kPi * i / seg;
        scratchVerts_.push_back(vert(center + Vec2{std::cos(a), std::sin(a)} * radius, c));
        if (i > 0) {
            scratchIdx_.push_back(0);
            scratchIdx_.push_back(i);
            scratchIdx_.push_back(i + 1);
        }
    }
    geometry(scratchVerts_, scratchIdx_, blend);
}

void Renderer::drawRing(Vec2 center, float radius, float thickness, Color c, BlendMode blend) {
    int seg = std::clamp(static_cast<int>(radius * 0.8f), 16, 96);
    scratchVerts_.clear();
    scratchIdx_.clear();
    float r0 = std::max(0.0f, radius - thickness * 0.5f), r1 = radius + thickness * 0.5f;
    for (int i = 0; i <= seg; ++i) {
        float a = 2.0f * kPi * i / seg;
        Vec2 d{std::cos(a), std::sin(a)};
        scratchVerts_.push_back(vert(center + d * r0, c));
        scratchVerts_.push_back(vert(center + d * r1, c));
        if (i > 0) {
            int b = (i - 1) * 2;
            scratchIdx_.insert(scratchIdx_.end(), {b, b + 1, b + 3, b, b + 3, b + 2});
        }
    }
    geometry(scratchVerts_, scratchIdx_, blend);
}

void Renderer::drawArc(Vec2 center, float radius, float thickness, float startRad, float endRad, Color c) {
    int seg = std::clamp(static_cast<int>(radius * std::abs(endRad - startRad) * 0.3f), 6, 96);
    scratchVerts_.clear();
    scratchIdx_.clear();
    float r0 = std::max(0.0f, radius - thickness * 0.5f), r1 = radius + thickness * 0.5f;
    for (int i = 0; i <= seg; ++i) {
        float a = startRad + (endRad - startRad) * i / seg;
        Vec2 d{std::cos(a), std::sin(a)};
        scratchVerts_.push_back(vert(center + d * r0, c));
        scratchVerts_.push_back(vert(center + d * r1, c));
        if (i > 0) {
            int b = (i - 1) * 2;
            scratchIdx_.insert(scratchIdx_.end(), {b, b + 1, b + 3, b, b + 3, b + 2});
        }
    }
    geometry(scratchVerts_, scratchIdx_, BlendMode::Alpha);
}

void Renderer::drawCircle(Vec2 center, float radius, Color c, float thickness) {
    drawRing(center, radius, std::max(1.0f, thickness), c);
}

void Renderer::fillGradientV(const Rect& r, Color top, Color bottom, BlendMode blend) {
    scratchVerts_ = {vert({r.x, r.y}, top), vert({r.right(), r.y}, top), vert({r.right(), r.bottom()}, bottom),
                     vert({r.x, r.bottom()}, bottom)};
    scratchIdx_ = {0, 1, 2, 0, 2, 3};
    geometry(scratchVerts_, scratchIdx_, blend);
}

void Renderer::fillGradientH(const Rect& r, Color left, Color right, BlendMode blend) {
    scratchVerts_ = {vert({r.x, r.y}, left), vert({r.right(), r.y}, right), vert({r.right(), r.bottom()}, right),
                     vert({r.x, r.bottom()}, left)};
    scratchIdx_ = {0, 1, 2, 0, 2, 3};
    geometry(scratchVerts_, scratchIdx_, blend);
}

void Renderer::fillRoundedRectGradient(const Rect& r, float radius, Color top, Color bottom) {
    radius = std::min({radius, r.w * 0.5f, r.h * 0.5f});
    if (radius <= 0.5f) {
        fillGradientV(r, top, bottom);
        return;
    }
    // Build the outline (corner arcs) as a convex fan with per-vertex colour.
    scratchVerts_.clear();
    scratchIdx_.clear();
    auto colAt = [&](float y) { return Color::lerp(top, bottom, std::clamp((y - r.y) / r.h, 0.0f, 1.0f)); };
    Vec2 c = r.center();
    scratchVerts_.push_back(vert(c, colAt(c.y)));
    const int seg = 6;
    const Vec2 centers[4] = {{r.right() - radius, r.y + radius},
                             {r.right() - radius, r.bottom() - radius},
                             {r.x + radius, r.bottom() - radius},
                             {r.x + radius, r.y + radius}};
    const float starts[4] = {-kPi / 2, 0, kPi / 2, kPi};
    for (int k = 0; k < 4; ++k) {
        for (int i = 0; i <= seg; ++i) {
            float a = starts[k] + (kPi / 2) * i / seg;
            Vec2 p = centers[k] + Vec2{std::cos(a), std::sin(a)} * radius;
            scratchVerts_.push_back(vert(p, colAt(p.y)));
        }
    }
    int n = static_cast<int>(scratchVerts_.size()) - 1;
    for (int i = 1; i <= n; ++i) {
        scratchIdx_.push_back(0);
        scratchIdx_.push_back(i);
        scratchIdx_.push_back(i == n ? 1 : i + 1);
    }
    geometry(scratchVerts_, scratchIdx_, BlendMode::Alpha);
}

void Renderer::fillRoundedRect(const Rect& r, float radius, Color c) { fillRoundedRectGradient(r, radius, c, c); }

void Renderer::drawRoundedRect(const Rect& r, float radius, Color c, float thickness) {
    radius = std::max(thickness, std::min({radius, r.w * 0.5f, r.h * 0.5f}));
    const int seg = 6;
    const Vec2 centers[4] = {{r.right() - radius, r.y + radius},
                             {r.right() - radius, r.bottom() - radius},
                             {r.x + radius, r.bottom() - radius},
                             {r.x + radius, r.y + radius}};
    const float starts[4] = {-kPi / 2, 0, kPi / 2, kPi};
    scratchVerts_.clear();
    scratchIdx_.clear();
    for (int k = 0; k < 4; ++k)
        for (int i = 0; i <= seg; ++i) {
            float a = starts[k] + (kPi / 2) * i / seg;
            Vec2 dir{std::cos(a), std::sin(a)};
            scratchVerts_.push_back(vert(centers[k] + dir * radius, c));
            scratchVerts_.push_back(vert(centers[k] + dir * (radius - thickness), c));
        }
    int n = static_cast<int>(scratchVerts_.size() / 2);
    for (int i = 0; i < n; ++i) {
        int a = i * 2, b = ((i + 1) % n) * 2;
        scratchIdx_.insert(scratchIdx_.end(), {a, b, b + 1, a, b + 1, a + 1});
    }
    geometry(scratchVerts_, scratchIdx_, BlendMode::Alpha);
}

void Renderer::fillConvexPolygon(const std::vector<Vec2>& pts, Color c, BlendMode blend) {
    if (pts.size() < 3) return;
    scratchVerts_.clear();
    scratchIdx_.clear();
    for (auto p : pts) scratchVerts_.push_back(vert(p, c));
    for (int i = 1; i + 1 < static_cast<int>(pts.size()); ++i) scratchIdx_.insert(scratchIdx_.end(), {0, i, i + 1});
    geometry(scratchVerts_, scratchIdx_, blend);
}

void Renderer::fillTriangle(Vec2 a, Vec2 b, Vec2 c, Color col, BlendMode blend) {
    scratchVerts_ = {vert(a, col), vert(b, col), vert(c, col)};
    scratchIdx_.clear();
    geometry(scratchVerts_, scratchIdx_, blend);
}

void Renderer::drawGlow(Vec2 center, float radius, Color c, BlendMode blend) {
    if (!glow_ || radius <= 0.5f) return;
    drawTexture(*glow_, nullptr, {center.x - radius, center.y - radius, radius * 2, radius * 2}, c, blend);
}

void Renderer::pushClip(const Rect& r) {
    Rect clip = r;
    if (!clipStack_.empty()) clip = clipStack_.back().intersection(r);
    clipStack_.push_back(clip);
    SDL_Rect ir{static_cast<int>(std::floor(clip.x)), static_cast<int>(std::floor(clip.y)),
                std::max(0, static_cast<int>(std::ceil(clip.w))), std::max(0, static_cast<int>(std::ceil(clip.h)))};
    SDL_SetRenderClipRect(renderer_, &ir);
}

void Renderer::popClip() {
    if (!clipStack_.empty()) clipStack_.pop_back();
    if (clipStack_.empty()) {
        SDL_SetRenderClipRect(renderer_, nullptr);
    } else {
        const Rect& c = clipStack_.back();
        SDL_Rect ir{static_cast<int>(c.x), static_cast<int>(c.y), static_cast<int>(c.w), static_cast<int>(c.h)};
        SDL_SetRenderClipRect(renderer_, &ir);
    }
}

// ------------------------------------------------------------------ world space

void Renderer::drawWorldTexture(const Texture& tex, const Rect* src, const Rect& worldDst, Color tint,
                                BlendMode blend, bool flipX, float angleDeg, const Vec2* worldPivotOffset,
                                bool flipY) {
    Rect d = snap(view_.toScreen(worldDst));
    if (d.right() < 0 || d.bottom() < 0 || d.x > width_ || d.y > height_) {
        if (angleDeg == 0.0f) return;
    }
    if (worldPivotOffset) {
        Vec2 p = *worldPivotOffset * view_.scale;
        drawTexture(tex, src, d, tint, blend, flipX, flipY, angleDeg, &p);
    } else {
        drawTexture(tex, src, d, tint, blend, flipX, flipY, angleDeg, nullptr);
    }
}

void Renderer::fillWorldRect(const Rect& r, Color c, BlendMode blend) { fillRect(snap(view_.toScreen(r)), c, blend); }

void Renderer::drawWorldRect(const Rect& r, Color c, float thicknessPx) {
    drawRect(snap(view_.toScreen(r)), c, thicknessPx);
}

void Renderer::drawWorldLine(Vec2 a, Vec2 b, Color c, float thicknessPx, BlendMode blend) {
    drawLine(view_.toScreen(a), view_.toScreen(b), c, thicknessPx, blend);
}

void Renderer::drawWorldGlow(Vec2 center, float radius, Color c, BlendMode blend) {
    drawGlow(view_.toScreen(center), radius * view_.scale, c, blend);
}

void Renderer::drawWorldCircle(Vec2 center, float radius, Color c, float thicknessPx) {
    drawRing(view_.toScreen(center), radius * view_.scale, thicknessPx, c);
}

void Renderer::fillWorldCircle(Vec2 center, float radius, Color c, BlendMode blend) {
    fillCircle(view_.toScreen(center), radius * view_.scale, c, blend);
}

}  // namespace cosmic
