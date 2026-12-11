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
class ResourceManager {
public:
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

    void clearCaches();
    size_t textureCount() const { return textures_.size(); }
    size_t animationCount() const { return animations_.size(); }
    /// Releases what nobody uses any more: the textures and animations that only this cache still holds and that
    /// nobody asked for during the last `graceSeconds` (the screen that loaded them closed that long ago). Anything
    /// still held elsewhere (a TexturePtr, an AnimationSetPtr: a world, a scene, a sheet's texture, a texture waiting
    /// for its pixels) is never released; asked for again later, it is read again from its file. The owner's thread
    /// only, between two frames (Application::run), where no draw is under way. `nowSeconds`: any steady clock.
    /// Returns how many textures and animations were released.
    size_t releaseUnused(double nowSeconds, double graceSeconds);
    /// 2.132 (the reports, docs/PERFORMANCE.md): what the caches hold now — the textures, their pixels
    /// (width × height × 4: about what the graphics card keeps), the largest ones, the animations.
    struct Budget {
        size_t textures = 0, animations = 0;
        uint64_t textureBytes = 0;
        struct Item {
            std::string name;
            int w = 0, h = 0;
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
    TexturePtr missing_;
};

}  // namespace cosmic
