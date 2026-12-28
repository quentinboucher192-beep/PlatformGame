#pragma once

#include <SDL3/SDL.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

namespace cosmic {

/// RAII owner of an SDL_Texture.
class Texture {
public:
    /// 2.143 (docs/PERFORMANCE.md « Mémoire et chargements »): who gives its pixels to a texture handed out without them
    /// (ResourceManager: an image file is read when the texture is first drawn, not when a world asks for it). Main thread.
    class PixelSource {
    public:
        virtual void givePixels(const Texture& t) = 0;

    protected:
        ~PixelSource() = default;
    };

    /// 2.143 (the reports): what some textures are for, told by their source — the texts drawn (TextRenderer's cache,
    /// « <text> ») and the terrain's chunks (TerrainRenderer, « <terrain> »): how many live and what they weigh.
    /// 2.143.1: every texture holding its pixels is counted (Image: the images of the game, the ResourceManager's and
    /// the others — a screen's own previews, the globe —; Target: what a screen draws into, « <target> »).
    enum class Kind : uint8_t { Image, Text, Terrain, Target, Count };

    /// `w` × `h`: its logical size. 2.151 (docs/ASSET_OVERRIDES.md « Haute résolution »): `scale` texels per logical
    /// pixel (1, or 2 / 4 for a high-resolution replacement, a terrain chunk baked at the screen's scale): its SDL texture
    /// is (w × scale) × (h × scale). Every source rectangle stays in logical pixels (the Renderer multiplies them).
    Texture(SDL_Texture* handle, int w, int h, std::string source = {}, int scale = 1)
        : handle_(handle), usedAt_(useClock_.load(std::memory_order_relaxed)), width_(w), height_(h), scale_(scale > 1 ? scale : 1),
          source_(std::move(source)), kind_(kindOf(source_)), madeIn_(device_.load(std::memory_order_relaxed)) {
        if (handle_) tally(+1);
    }
    ~Texture() {
        if (handle_) {
            SDL_DestroyTexture(handle_);
            tally(-1);
        }
    }
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    /// Its SDL texture. 2.143: one handed out without its pixels gets them here, at its first use (a draw), from its
    /// PixelSource (main thread only; elsewhere, or while they cannot be read, nullptr: nothing is drawn).
    /// 2.143.1: never read there in the game: a texture whose pixels are not decoded yet asks for them (a worker decodes
    /// them, the next frames give them to the graphics card) and draws nothing meanwhile (missedDraws counts it).
    /// 2.229: one made before the graphics card was reset (stale()) is never handed to SDL: an image read from a file
    /// gives its old pixels back and asks for them again; any other (a target, a text, a terrain chunk) is nullptr, and
    /// who keeps it makes it again.
    SDL_Texture* sdl() const {
        if (handle_ && madeIn_ != device_.load(std::memory_order_relaxed)) {
            if (!pixels_) return nullptr;
            dropPixels();
        }
        if (!handle_ && pixels_) {
            pixels_->givePixels(*this);
            if (!handle_) missed_.fetch_add(1, std::memory_order_relaxed);
        }
        usedAt_ = useClock_.load(std::memory_order_relaxed);
        return handle_;
    }
    /// 2.143.1: draws of a texture still waiting for its pixels since the start (nothing drawn). What is drawn once and
    /// kept (a terrain chunk, a minimap, a preview) compares it before and after: changed, it is drawn again later.
    static uint64_t missedDraws() { return missed_.load(std::memory_order_relaxed); }
    /// 2.229 (the crash report of 2.228, docs/PERFORMANCE.md « La carte graphique réinitialisée »): the graphics card was
    /// reset (SDL_EVENT_RENDER_DEVICE_RESET: Direct3D lost its device, SDL made a new one). Every SDL texture made
    /// before is empty (Direct3D 11 frees its data: SDL_SetRenderTarget on one reads a null pointer). Main thread.
    static void deviceReset() { device_.fetch_add(1, std::memory_order_relaxed); }
    /// 2.229: it holds an SDL texture made before the last reset of the graphics card (dead: never given to SDL).
    bool stale() const { return handle_ && madeIn_ != device_.load(std::memory_order_relaxed); }
    /// Whether it holds its pixels now (never reads them).
    bool loaded() const { return handle_ != nullptr; }
    /// 2.143: when it was last used (sdl(): a draw), on the clock the application sets each frame (whole seconds).
    uint32_t usedAt() const { return usedAt_; }
    void touch() const { usedAt_ = useClock_.load(std::memory_order_relaxed); }
    static void setUseClock(uint32_t seconds) { useClock_.store(seconds, std::memory_order_relaxed); }
    static uint32_t useClock() { return useClock_.load(std::memory_order_relaxed); }
    /// 2.143, ResourceManager only (main thread, between two frames): its pixels given back to the memory (it keeps its
    /// size; they are read again from its file when it is next drawn, through its PixelSource).
    void dropPixels() const {
        if (!handle_) return;
        SDL_DestroyTexture(handle_);
        handle_ = nullptr;
        tally(-1);
    }
    /// 2.126: a texture asked for off the main thread (a world built by a loading's worker, ui/screens/LoadingScreen.h)
    /// is made there without its pixels, its size read from its file; the main thread gives it the pixels of `made`
    /// (ResourceManager::finishDeferred) before it is ever drawn. Only the main thread calls it.
    /// 2.151: its scale comes with the pixels (a ×4 file read as it is, or reduced to ×1); its logical size never changes.
    void adopt(Texture& made) {
        if (handle_) tally(-1);
        if (made.handle_) made.tally(-1);
        std::swap(handle_, made.handle_);
        std::swap(scale_, made.scale_);
        std::swap(madeIn_, made.madeIn_);
        if (handle_) tally(+1);
        if (made.handle_) made.tally(+1);
    }
    /// 2.151, ResourceManager only, while it holds no pixels: the scale its pixels are expected at (what bytes() tells).
    void expectScale(int s) {
        if (!handle_) scale_ = s > 1 ? s : 1;
    }
    /// 2.143, ResourceManager only (main thread): its pixels come from `s` at its first use (nullptr: no longer; they
    /// are then given by adopt()).
    void setPixelSource(PixelSource* s) const { pixels_ = s; }
    PixelSource* pixelSource() const { return pixels_; }
    /// Its logical size (in the pixels of the original image: what source rectangles count in).
    int width() const { return width_; }
    int height() const { return height_; }
    /// 2.151: texels per logical pixel (1, 2 or 4), and the size of its pixels.
    int scale() const { return scale_; }
    int pixelWidth() const { return width_ * scale_; }
    int pixelHeight() const { return height_ * scale_; }
    const std::string& source() const { return source_; }
    /// About what its pixels weigh (its texels × 4: what the graphics card keeps).
    uint64_t bytes() const {
        return static_cast<uint64_t>(width_ > 0 ? pixelWidth() : 0) * static_cast<uint64_t>(height_ > 0 ? pixelHeight() : 0) * 4u;
    }
    /// The textures of a kind alive now (any thread) and what they weigh.
    static uint64_t liveBytes(Kind k) {
        const int64_t b = live_[static_cast<size_t>(k)].bytes.load(std::memory_order_relaxed);
        return b > 0 ? static_cast<uint64_t>(b) : 0u;
    }
    static size_t liveCount(Kind k) {
        const int64_t n = live_[static_cast<size_t>(k)].count.load(std::memory_order_relaxed);
        return n > 0 ? static_cast<size_t>(n) : 0u;
    }
    /// 2.151: the images (Kind::Image) holding pixels above ×1 now, and what they weigh (the budget of « Textures haute
    /// résolution » › Auto, ResourceManager).
    static uint64_t hiresBytes() {
        const int64_t b = hires_.bytes.load(std::memory_order_relaxed);
        return b > 0 ? static_cast<uint64_t>(b) : 0u;
    }
    static size_t hiresCount() {
        const int64_t n = hires_.count.load(std::memory_order_relaxed);
        return n > 0 ? static_cast<size_t>(n) : 0u;
    }

private:
    static Kind kindOf(const std::string& source) {
        if (source == "<text>") return Kind::Text;
        if (source == "<terrain>") return Kind::Terrain;
        if (source == "<target>") return Kind::Target;
        return Kind::Image;
    }
    void tally(int64_t sign) const {
        Live& l = live_[static_cast<size_t>(kind_)];
        l.count.fetch_add(sign, std::memory_order_relaxed);
        l.bytes.fetch_add(sign * static_cast<int64_t>(bytes()), std::memory_order_relaxed);
        if (scale_ > 1 && kind_ == Kind::Image) {
            hires_.count.fetch_add(sign, std::memory_order_relaxed);
            hires_.bytes.fetch_add(sign * static_cast<int64_t>(bytes()), std::memory_order_relaxed);
        }
    }
    struct Live {
        std::atomic<int64_t> count{0}, bytes{0};
    };

    mutable SDL_Texture* handle_ = nullptr;
    mutable PixelSource* pixels_ = nullptr;
    mutable uint32_t usedAt_ = 0;
    int width_ = 0;
    int height_ = 0;
    int scale_ = 1;
    std::string source_;
    Kind kind_ = Kind::Image;
    uint32_t madeIn_ = 0;  // 2.229: device_ when handle_ was made
    static Live live_[static_cast<size_t>(Kind::Count)];
    static Live hires_;
    static std::atomic<uint32_t> useClock_;
    static std::atomic<uint64_t> missed_;
    static std::atomic<uint32_t> device_;
};

inline Texture::Live Texture::live_[static_cast<size_t>(Texture::Kind::Count)];
inline Texture::Live Texture::hires_;
inline std::atomic<uint32_t> Texture::useClock_{0};
inline std::atomic<uint64_t> Texture::missed_{0};
inline std::atomic<uint32_t> Texture::device_{0};

using TexturePtr = std::shared_ptr<Texture>;

}  // namespace cosmic
