#pragma once

#include <SDL3_ttf/SDL_ttf.h>

#include <algorithm>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <unordered_map>

#include "engine/core/Math.h"
#include "engine/rendering/Renderer.h"

namespace cosmic {

enum class FontFace { Title, Body, Bold, Count };
enum class Align { Left, Center, Right };
enum class VAlign { Top, Middle, Bottom };

struct TextStyle {
    FontFace face = FontFace::Body;
    float size = 24.0f;  // pixel height
    Color color = Color::white();
    Align align = Align::Left;
    VAlign valign = VAlign::Top;
    bool shadow = false;
    Color shadowColor = {0, 0, 0, 160};
    float shadowOffset = 2.0f;
    float glow = 0.0f;  // >0 draws an additive halo of this radius (pixels)
    Color glowColor = {57, 240, 216, 90};
};

/// TTF text drawing with a texture cache (white glyph textures tinted per draw).
class TextRenderer {
public:
    bool init(Renderer& renderer, const std::string& titleFont, const std::string& bodyFont,
              const std::string& boldFont);
    void shutdown();

    /// Call once per frame: evicts textures not used recently (endFrameAt with the steady clock).
    void endFrame();
    /// 2.143 (docs/PERFORMANCE.md « Écrans sans à-coup »): the same at a chosen time (seconds of any steady clock; the
    /// tests). A text's texture is kept while it was drawn during the last `keepSeconds` (a screen left and opened again
    /// finds its texts ready, whatever the frame rate: 180 frames were 0.7 s at 250 images per second), and the textures
    /// weigh `maxBytes` at most (width × height × 4): beyond, the least recently drawn go first (never one drawn during
    /// the frame that ends). The wrapped sizes measured are kept the same way (a bounded count of them).
    void endFrameAt(double nowSeconds);
    struct CachePolicy {
        double keepSeconds = 60.0;
        size_t maxBytes = size_t{48} << 20;
        size_t maxSizes = 16384;  // wrapped sizes kept (a few bytes each, the text's key aside)
    };
    void setCachePolicy(const CachePolicy& p) { policy_ = p; }
    const CachePolicy& cachePolicy() const { return policy_; }
    /// 2.145 (docs/PERFORMANCE.md « Le menu principal »): while one is held, the texts drawn or measured are kept
    /// `seconds` after their last use when that is longer than the policy's keepSeconds (the memory bound still applies).
    /// The main menu holds one: back from a long game, its texts are ready instead of all made again in one frame.
    class KeepScope {
    public:
        KeepScope(TextRenderer& t, double seconds) : t_(t), prev_(t.keepFor_) { t.keepFor_ = std::max(prev_, seconds); }
        ~KeepScope() { t_.keepFor_ = prev_; }
        KeepScope(const KeepScope&) = delete;
        KeepScope& operator=(const KeepScope&) = delete;

    private:
        TextRenderer& t_;
        double prev_;
    };

    Vec2 measure(std::string_view text, FontFace face, float size);
    /// Draws single-line text; returns its size.
    Vec2 draw(std::string_view text, Vec2 pos, const TextStyle& style);
    /// Draws word-wrapped text within `maxWidth`; returns its size.
    Vec2 drawWrapped(std::string_view text, Vec2 pos, float maxWidth, const TextStyle& style);
    /// 2.143: the size drawWrapped gives the same text, without making its texture (SDL_ttf's own line breaking,
    /// TTF_GetStringSizeWrapped: exactly the texture's width and height), kept for the next frames. Measuring every
    /// card of a long list each frame costs a lookup, and only the cards shown are ever rasterised.
    Vec2 measureWrapped(std::string_view text, FontFace face, float size, float maxWidth);

    bool ready() const { return ready_; }

    /// 2.113, tests only: told about every text drawn on the screen (not into a texture), as displayed (translated),
    /// with the box it takes and the clip in force (empty: none). Display only; nullptr: none.
    using DrawListener = std::function<void(std::string_view shown, const Rect& box, const Rect& clip)>;
    void setListener(DrawListener l) { listener_ = std::move(l); }
    /// Texts drawn since the start (draw, drawWrapped): which ones a part of a screen drew (tests).
    uint64_t drawCount() const { return drawCount_; }
    /// 2.143 (tests, the reports): the text textures kept, what they weigh, the wrapped sizes kept, and how many
    /// textures were made since the start (a measure makes none).
    size_t cachedTextures() const { return cache_.size(); }
    size_t cachedBytes() const { return bytes_; }
    size_t cachedSizes() const { return sizes_.size(); }
    /// 2.143.1 (the reports): the fonts open (one per face and size, each with its glyphs).
    size_t openFonts() const { return fonts_.size(); }
    uint64_t texturesMade() const { return made_; }

private:
    struct Cached {
        TexturePtr texture;
        double lastUsed = 0.0;  // the time of the frame that last drew it
        uint64_t frame = 0;     // that frame
        size_t bytes = 0;
        double keep = 0.0;  // 2.145: kept this long after lastUsed when longer than the policy's (KeepScope)
    };
    struct Measured {
        Vec2 size;
        double lastUsed = 0.0;
        double keep = 0.0;
    };
    TTF_Font* font(FontFace face, int px);
    /// The cache key of a text (in key_, overwritten by the next call).
    const std::string& keyOf(std::string_view text, FontFace face, int px, int wrap);
    std::string key_;
    const Cached* get(std::string_view text, FontFace face, int px, int wrap);
    /// 2.145: the size of one line of text as shown (translated, its face chosen), kept with the measured sizes.
    Vec2 lineSize(std::string_view shown, FontFace face, int px, float size);
    /// The least recently drawn textures released until they weigh `target` bytes at most (none of this frame's).
    void trimTextures(size_t target);
    void trimSizes(size_t target);
    Vec2 place(Vec2 pos, Vec2 size, const TextStyle& style) const;

    Renderer* renderer_ = nullptr;
    std::string files_[static_cast<int>(FontFace::Count)];
    std::map<std::pair<int, int>, TTF_Font*> fonts_;
    std::unordered_map<std::string, Cached> cache_;
    std::unordered_map<std::string, Measured> sizes_;  // measureWrapped's sizes, same keys
    CachePolicy policy_;
    uint64_t frame_ = 0;
    double now_ = 0.0;      // the time given by the last endFrameAt (init: the steady clock)
    double sweptAt_ = 0.0;  // the last pass over the caches
    size_t bytes_ = 0;      // what cache_'s textures weigh
    uint64_t made_ = 0;
    bool ready_ = false;
    double keepFor_ = 0.0;  // 2.145: the KeepScope held (0: none)
    DrawListener listener_;
    uint64_t drawCount_ = 0;
    void tell(std::string_view shown, const Rect& box);
};

}  // namespace cosmic
