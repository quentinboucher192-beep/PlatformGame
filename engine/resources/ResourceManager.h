#pragma once

#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/animation/Animation.h"
#include "engine/core/Json.h"
#include "engine/core/Paths.h"
#include "engine/rendering/Renderer.h"

namespace cosmic {

class AudioSystem;

/// Loads and caches textures, animations, sounds and JSON from a stack of mount points.
/// Relative asset paths ("sprites/player/nova.png") are resolved against the mounts from
/// the most recent to the oldest, except that the installed (native) assets always win:
/// the user folder and packages can add files but never replace a native one.
/// Imported level packages push their own assets folder so a level always finds the
/// exact files it was exported with.
/// 2.143 (docs/PERFORMANCE.md « Mémoire et chargements »): an image (PNG) asked for on the main thread is handed out at
/// once with its size (read from its header) but without its pixels: they are read when it is first drawn
/// (Texture::sdl), or before, in the background, when a screen prefetched it. A world never drawn on this computer
/// (another zone of a raid, another group of a simulated raid) never loads its images.
class ResourceManager : private Texture::PixelSource {
public:
    ResourceManager();
    ResourceManager(const ResourceManager&) = delete;
    ResourceManager& operator=(const ResourceManager&) = delete;
    ~ResourceManager();
    void init(Renderer* renderer, AudioSystem* audio);
    void shutdown();

    /// The mounts set by init() (installation, user folder, the assets of the entities made online): never popped.
    static constexpr size_t kBaseMounts = 3;
    void pushMount(const fs::path& root);
    void popMount();
    const std::vector<fs::path>& mounts() const { return mounts_; }

    std::optional<fs::path> resolve(const std::string& rel) const;
    bool exists(const std::string& rel) const { return resolve(rel).has_value(); }

    /// Texture (pixel-art filtering by default). Missing files yield a visible
    /// checkerboard so problems are obvious, and an error is logged.
    TexturePtr texture(const std::string& rel, bool pixelArt = true);
    AnimationSetPtr animation(const std::string& rel);
    /// Drops a cached animation so the next request reloads it (editor changes).
    void invalidateAnimation(const std::string& rel);
    /// 2.60, display only: the box of the visible pixels of a frame of a sprite sheet (`src`: one
    /// of its frame rects), in the frame's own pixels. The sheet is read once from its file, then
    /// kept. Empty when unknown (no file, nothing visible): the caller takes the whole frame.
    Rect visibleBox(const AnimationSet& set, const Rect& src);
    std::optional<Json> json(const std::string& rel);
    /// Absolute path of a sound to hand to AudioSystem (empty if missing).
    std::string soundPath(const std::string& rel);
    /// The asset path a sound was resolved from by soundPath() ("" if unknown).
    std::string relativeSoundPath(const std::string& absolute) const;
    void playSound(const std::string& rel, float volume = 1.0f, float pitch = 1.0f, float pan = 0.0f);
    /// Sustained looping effect, see AudioSystem::sustainLoop().
    void sustainLoop(const std::string& key, const std::string& rel, float volume);

    /// 2.143: what a screen is about to draw (a raid zone being entered), read off the main thread: the image decoded by
    /// a worker (an animation: its JSON read now, its sheet decoded there with the visible boxes of its frames), then
    /// given to the graphics card by pumpPrefetch(), a few each frame. Drawn before, a texture only waits for its own
    /// decoding. A sound: loaded by a worker too (AudioSystem::prefetch). Unknown files are ignored (nothing logged).
    void prefetchTexture(const std::string& rel, bool pixelArt = true);
    void prefetchAnimation(const std::string& rel);
    void prefetchSound(const std::string& rel);
    /// Between two frames (Application::run): the images decoded meanwhile given to the graphics card for about
    /// `budgetMs` (at least one). Returns how many are still to come (queued, decoding or decoded).
    size_t pumpPrefetch(double budgetMs);
    size_t prefetchPending() const;
    /// 2.143, tests: images read at once when asked for (false: as before 2.143), or when first drawn (true, the game).
    void setLazyTextures(bool on) { lazyTextures_ = on; }

    void clearCaches();
    size_t textureCount() const { return textures_.size(); }
    size_t animationCount() const { return animations_.size(); }
    /// Releases what nobody uses any more: the textures and animations that only this cache still holds and that
    /// nobody asked for during the last `graceSeconds` (the screen that loaded them closed that long ago). Anything
    /// still held elsewhere (a TexturePtr, an AnimationSetPtr: a world, a scene, a sheet's texture, a texture waiting
    /// for its pixels) is never released; asked for again later, it is read again from its file. The owner's thread
    /// only, between two frames (Application::run), where no draw is under way. `nowSeconds`: any steady clock.
    /// Returns how many textures and animations were released.
    /// 2.143: `idlePixelsSeconds` ≥ 0: an image still held (a world kept but not drawn: another zone of a raid, another
    /// group of a simulated raid) not drawn for that long (Texture::usedAt, on Texture::useClock) and of at least
    /// `idlePixelsMinBytes` gives its pixels back; it keeps its size, and they are read again when it is next drawn.
    size_t releaseUnused(double nowSeconds, double graceSeconds, double idlePixelsSeconds = -1.0, uint64_t idlePixelsMinBytes = 1u << 20);
    /// 2.143: how many images gave their pixels back that way since the start (the log, tests).
    size_t pixelsDropped() const { return pixelsDropped_; }
    /// 2.132 (the reports, docs/PERFORMANCE.md): what the caches hold now — the textures, their pixels
    /// (width × height × 4: about what the graphics card keeps), the largest ones, the animations.
    /// 2.143: only the textures holding their pixels weigh (`waiting`: handed out without them, never drawn yet); an
    /// item's name is its asset path.
    struct Budget {
        size_t textures = 0, animations = 0, waiting = 0;
        uint64_t textureBytes = 0;
        struct Item {
            std::string name;
            int w = 0, h = 0;
            uint64_t bytes() const { return static_cast<uint64_t>(w) * static_cast<uint64_t>(h) * 4u; }
        };
        std::vector<Item> biggest;  // largest first
    };
    Budget budget(size_t top = 4) const;

    /// 2.62: a simulation stepped by another thread (a team's catch-up after a reconnection,
    /// docs/COOP.md) may ask for resources: the caches and the mounts are guarded, and a texture
    /// is never created off the thread that called init() (the renderer's). 2.126: a world built
    /// by a loading's worker (ui/screens/LoadingScreen.h) asks for its textures there: each one is
    /// made at once without its pixels (its size read from its file, the decoding done by the
    /// worker, out of the lock), and that thread gives them their pixels here, before they are
    /// drawn. `budgetMs`: about that many milliseconds at most (negative: all); returns how many
    /// textures still wait.
    size_t finishDeferred(double budgetMs = -1.0);
    /// Textures made off the owner's thread still waiting for their pixels.
    size_t deferredCount() const;

private:
    void givePixels(const Texture& t) override;
    TexturePtr missingTexture();
    TexturePtr textureOffThread(const std::string& rel, bool pixelArt);
    bool offThread() const { return renderer_ && std::this_thread::get_id() != owner_; }
    mutable std::recursive_mutex mutex_;
    std::thread::id owner_;
    std::vector<AnimationSetPtr> waitingTexture_;  // animations loaded off the owner's thread
    struct Deferred {
        TexturePtr texture;              // handed out already, without its pixels
        SDL_Surface* surface = nullptr;  // its pixels, decoded off the owner's thread
        bool pixelArt = true;
        std::string source;
    };
    std::vector<Deferred> deferred_;
    bool fillDeferred(const TexturePtr& t);  // the owner's thread, under the lock

    Renderer* renderer_ = nullptr;
    AudioSystem* audio_ = nullptr;
    std::vector<fs::path> mounts_;
    std::unordered_map<std::string, TexturePtr> textures_;
    std::unordered_map<std::string, AnimationSetPtr> animations_;
    // When each cached texture / animation was last asked for or seen held (releaseUnused's clock, the same keys).
    std::unordered_map<std::string, double> textureUsed_, animationUsed_;
    double clock_ = 0.0;  // the time of the last releaseUnused()
    static constexpr double kRetryFailedSeconds = 5.0;
    // A file whose decoding failed (out of memory, a damaged image): when, so that it is not read again every frame
    // (a few seconds later at most) and the log tells it once.
    std::unordered_map<std::string, double> failedLoads_;
    bool recentlyFailed(const std::string& key);
    void noteFailedLoad(const std::string& key, const std::string& rel);
    std::unordered_map<std::string, std::string> soundPaths_;
    struct VisibleCells {
        int frameW = 0, frameH = 0;  // the cut it was read with
        int cols = 0;
        std::vector<Rect> cells;  // row by row, in the frame's pixels
    };
    std::unordered_map<std::string, VisibleCells> visibleCells_;
    static VisibleCells readVisibleCells(SDL_Surface* loaded, int frameW, int frameH);
    TexturePtr missing_;

    // 2.143: the textures handed out without their pixels (by the texture's address; a texture gone is forgotten).
    struct Lazy {
        std::weak_ptr<Texture> texture;
        std::string key, path, rel;
        bool pixelArt = true;
        double failedAt = -1.0;  // its decoding failed then (tried again kRetryFailedSeconds later)
    };
    std::unordered_map<const Texture*, Lazy> lazy_;
    bool lazyTextures_ = true;
    size_t pixelsDropped_ = 0;
    static bool pngSize(const fs::path& file, int& w, int& h);
    // What a prefetch decodes and gives back (the workers never touch the caches).
    struct Decoded {
        std::string key, path, rel;
        bool pixelArt = true;
        int frameW = 0, frameH = 0;  // an animation's sheet: its visible boxes read too
        SDL_Surface* surface = nullptr;
        VisibleCells cells;
    };
    struct Prefetcher;  // its queue and its workers (ResourceManager.cpp)
    std::unique_ptr<Prefetcher> prefetcher_;
    void queueDecode(Decoded job);
    /// What the prefetch decoded for `key` (waiting for its decoding when a worker is on it): false when it has
    /// nothing for it (not asked, not started — then taken off the queue —, or failed).
    bool takePrefetched(const std::string& key, Decoded& out);
    void place(Decoded& d);  // a decoded image given to its texture (or cached), its boxes kept
    void stopPrefetch();
};

}  // namespace cosmic
