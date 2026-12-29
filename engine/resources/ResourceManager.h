#pragma once

#include <algorithm>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "engine/animation/Animation.h"
#include "engine/core/Json.h"
#include "engine/core/Paths.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/HighRes.h"

namespace cosmic {

class AudioSystem;

/// Loads and caches textures, animations, sounds and JSON from a stack of mount points.
/// Relative asset paths ("sprites/player/nova.png") are resolved against the mounts from
/// the most recent to the oldest, except that the installed (native) assets always win:
/// the user folder and packages can add files but never replace a native one. 2.149: only the images replaced by
/// the management site, checked by the game (setDisplayOverrides), are drawn instead of the installed ones.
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
    bool exists(const std::string& rel) const;

    /// 2.149 (docs/ASSET_OVERRIDES.md): images replaced for the display only — an asset path (« sprites/player/nova.png »)
    /// → the file drawn instead (a replacement kept in the user folder and checked by the game, game/content/
    /// AssetOverrides.h). It comes before the installed file for the textures and the sheets of the animations
    /// (texture(), animation(), the prefetch, the pins, visibleBox); resolve() and exists() still give the installed file
    /// (a level's export, an entity's publication never take a replacement). The simulation never reads an image's pixels.
    /// 2.151: with its scale over the original (×1, ×2, ×4; docs/ASSET_OVERRIDES.md « Haute résolution »): a texture of a
    /// ×2 / ×4 file keeps the original's logical size (its pixels / its scale), every source rectangle stays the same.
    using DisplayOverrides = std::map<std::string, hires::DisplayFile>;
    /// Replaces the whole table (the owner's thread, between two frames). Every texture already handed out for a path
    /// whose file changed gets the new file's pixels in place — its holders (a world, a scene, an animation's sheet, a
    /// pinned image) see them at their next draw: its pixels are given back and read again from the new file (queued for
    /// the prefetch at once when it held them); what was decoded, sent in pieces or read from the old file (visible boxes)
    /// is forgotten. Returns the asset paths whose file changed (added, changed, removed).
    std::vector<std::string> setDisplayOverrides(DisplayOverrides files);
    const DisplayOverrides& displayOverrides() const { return overrides_; }
    /// The file drawn for `rel`: its replacement when there is one, else the installed one (resolve()).
    std::optional<fs::path> resolveDisplay(const std::string& rel) const;
    /// 2.151: the scale of that file over the original (1 without a replacement, or for a ×1 one).
    int displayScale(const std::string& rel) const;

    /// 2.151, « Paramètres › Graphismes › Textures haute résolution »: what a ×2 / ×4 file gives — its own pixels (On;
    /// Auto while the high-resolution images holding pixels, Texture::hiresBytes, and those being read stay within the
    /// budget), or its pixels reduced to ×1 when they are read (Off; Auto beyond the budget), by an area filter on the
    /// worker that decodes it. A change reads again, in place, the textures it concerns. The owner's thread.
    void setHiresMode(hires::Mode mode);
    hires::Mode hiresMode() const { return hiresMode_; }
    /// Auto's budget in bytes (hires::kAutoBudgetBytes; the tests set their own).
    void setHiresBudget(uint64_t bytes);
    uint64_t hiresBudget() const { return hiresBudget_; }
    /// 2.237 (docs/PERFORMANCE.md « Activées, sur un PC à court de mémoire »): the computer short of memory
    /// (Application: 85 % in use or less than 1,5 Go free). « Activées » then keeps to Auto's budget — the images beyond it
    /// read again at ×1, the largest first — until it has memory again (new images then at their own scale). The owner's thread.
    void setShortOfMemory(bool shortOf);
    /// « Activées » kept to Auto's budget now (the settings and the reports say it).
    bool hiresGuarded() const { return hiresMode_ == hires::Mode::On && shortOfMemory_; }
    /// 2.154: the largest texture side the graphics card holds (init: what the renderer says; hires::kCommonSide when it
    /// says nothing; the tests set their own). A ×2 / ×4 file larger than that is read at the largest scale it holds.
    void setMaxTextureSide(int side);
    int maxTextureSide() const { return maxTextureSide_; }
    /// The textures of ×2 / ×4 files holding pixels reduced to ×1 now (Off, or beyond Auto's budget).
    size_t reducedTextures() const;
    /// 2.151: `s` (any format) reduced `factor` times on each side, each pixel the average of its factor × factor
    /// (colours weighed by their opacity: no dark fringe on a smooth edge). A new RGBA32 surface (the caller frees it),
    /// nullptr when it cannot be. Any thread.
    static SDL_Surface* downscaleArea(SDL_Surface* s, int factor);
    /// A PNG's size read from its header (false: not a PNG). Any thread.
    static bool pngSize(const fs::path& file, int& w, int& h);
    /// Raised by each change of the replacements (what keeps pixels read from a file, a recoloured suit, reads it again).
    uint64_t displayEpoch() const { return displayEpoch_; }
    /// The textures of these paths that held their pixels when setDisplayOverrides() changed their file and do not
    /// hold the new ones yet (decoding, being sent): the update waits for 0 before « Continuer ».
    size_t reloadsPending(const std::vector<std::string>& rels) const;
    /// 2.145 (docs/PERFORMANCE.md « Le HUD d'un raid »): where a file was found is kept this long for the mounts in force
    /// (a file added or removed meanwhile is seen after it at most); a file not found is always looked for again.
    static constexpr uint64_t kResolveKeepNs = 1'000'000'000ull;
    /// 2.145, tests and reports: how many times the file system was asked where a file is, since the start.
    uint64_t fileLookups() const { return fileLookups_; }

    /// Texture (pixel-art filtering by default). Missing files yield a visible
    /// checkerboard so problems are obvious, and an error is logged.
    TexturePtr texture(const std::string& rel, bool pixelArt = true);
    AnimationSetPtr animation(const std::string& rel);
    /// animation(rel) when that file is there, else nullptr without an error in the log (a sheet the game may not have).
    AnimationSetPtr animationIfExists(const std::string& rel) { return exists(rel) ? animation(rel) : nullptr; }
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
    /// 2.143.1: `pin`: what the screen shows now (a raid zone, its bosses' phases) — never given back to the memory
    /// while pinned (releaseUnused), until unpinAll() (the next zone).
    void prefetchTexture(const std::string& rel, bool pixelArt = true, bool pin = false);
    void prefetchAnimation(const std::string& rel, bool pin = false);
    void prefetchSound(const std::string& rel);
    /// 2.143.1: an image kept once it has its pixels (a boss's later phase: read when it comes, then kept), not read now.
    /// Returns whether it was pinned now (false: pinned already, by another screen, or not found).
    bool pinTexture(const std::string& rel, bool pixelArt = true);
    /// 2.229: one pin taken away (a screen that pinned its own images while it is shown: a story, the trailer); only
    /// what pinTexture() answered true for, so that the pins of the screen below stay.
    void unpinTexture(const std::string& rel, bool pixelArt = true);
    void unpinAll();
    size_t pinnedCount() const;
    /// Between two frames (Application::run): the images decoded meanwhile given to the graphics card for about
    /// `budgetMs` (at least one piece), those drawn while they waited first. 2.143.1: a large image (2.145: ≥ 1 Mo) goes
    /// in pieces of rows (1 Mo at most), over as many frames as it takes. 2.145: the next image or piece is started only
    /// when it should end within the budget (its bytes at the rate measured so far), and a piece is made smaller (down
    /// to kMinPieceBytes) when a whole one would not fit: never a burst of uploads in one frame. Returns how many are
    /// still to come (queued, decoding, decoded or being sent).
    size_t pumpPrefetch(double budgetMs);
    size_t prefetchPending() const;
    /// 2.236.1 (docs/PERFORMANCE.md « La carte de la pause »): images drawn small — the pause map's picture, the whole level
    /// a few times smaller than in the game. Between begin and end, an image whose pixels are asked for is read at ×1
    /// (a ×2 / ×4 file reduced, never its own pixels: up to 16 times less memory), and remembered; releaseSmall() gives
    /// back the pixels so read once the picture holds them (read again, at the scale decided then, when next drawn).
    /// Nested calls count. The owner's thread.
    void beginSmallDraw() { ++smallDraw_; }
    void endSmallDraw() { smallDraw_ = std::max(0, smallDraw_ - 1); }
    bool smallDrawing() const { return smallDraw_ > 0; }
    /// The images read for a small drawing that hold their pixels give them back (those still being read are kept for
    /// a next call; those no longer read anywhere forgotten). Never during a small drawing. Returns how many gave them.
    size_t releaseSmall();
    /// The images read for a small drawing not given back yet (held or still being read).
    size_t smallHeld() const;
    /// 2.143, tests: images read at once when asked for (false: as before 2.143), or when first drawn (true, the game).
    void setLazyTextures(bool on) { lazyTextures_ = on; }
    /// 2.143.1: a texture drawn before its pixels are decoded waits for them (true: the automated checks, headless,
    /// whose captures must be exact; tests), or draws nothing until a worker decoded them and pumpPrefetch() gave them
    /// to the graphics card (false: the game — never a decoding on the main thread at a draw). The same for the
    /// visible boxes of a sheet (visibleBox: empty, the whole frame, meanwhile).
    void setDrawWaits(bool on) { drawWaits_ = on; }
    bool drawWaits() const { return drawWaits_; }
    /// 2.143.1: what is drawn once and kept (a level's preview read back, a creation's image): its draws wait for their
    /// pixels while it lives (as before 2.143.1), the image complete.
    class DrawWaitScope {
    public:
        explicit DrawWaitScope(ResourceManager& r) : r_(r), was_(r.drawWaits_) { r_.drawWaits_ = true; }
        ~DrawWaitScope() { r_.drawWaits_ = was_; }
        DrawWaitScope(const DrawWaitScope&) = delete;
        DrawWaitScope& operator=(const DrawWaitScope&) = delete;

    private:
        ResourceManager& r_;
        bool was_;
    };
    /// 2.143.1: images small enough (at most `maxBytes` of pixels: icons, tiles) released only after `seconds` nobody
    /// held them (≤ 0: the grace given to releaseUnused). They weigh little; asked again, each one would wait for its
    /// decoding a few frames.
    void setSmallTextureGrace(double seconds, uint64_t maxBytes = 256u << 10) {
        smallGrace_ = seconds;
        smallMaxBytes_ = maxBytes;
    }

    void clearCaches();
    /// 2.229 (docs/PERFORMANCE.md « La carte graphique réinitialisée »): after Renderer::deviceReset (every texture made
    /// before is dead): each image gives its dead pixels back and reads them again from its file when it is next drawn;
    /// an image being sent in pieces is sent again from its first row (its decoded pixels kept). Main thread. Returns the
    /// images to read again.
    size_t deviceReset();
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
        /// 2.143.1: the pixels decoded on the processor's side, not on the graphics card yet (waiting for pumpPrefetch,
        /// being sent in pieces, a world's worker's), the jobs queued or decoding, the visible boxes kept, the pinned.
        uint64_t decodedBytes = 0, boxesBytes = 0;
        size_t queued = 0, decoding = 0, sending = 0, pinned = 0;
        /// 2.151: the textures holding ×2 / ×4 pixels and what they weigh; those of ×2 / ×4 files reduced to ×1.
        uint64_t hiresBytes = 0;
        size_t hires = 0, reduced = 0;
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

    /// 2.143.1, tests: how many large images were sent in pieces, and how many pieces, since the start.
    size_t piecesSent() const { return piecesSent_; }
    size_t chunkedUploads() const { return chunkedUploads_; }
    /// 2.143.1: an image of at least this many bytes of pixels is sent to the graphics card in pieces of kPieceBytes at
    /// most (2.145: 1 Mo, was 4: an image of 2 to 4 Mo, sent whole, took 8 to 14 ms on a laptop's graphics card),
    /// converted to their format by its worker.
    static constexpr uint64_t kChunkedBytes = 1ull << 20;
    static constexpr uint64_t kPieceBytes = 1ull << 20;
    /// 2.145: the smallest piece (pumpPrefetch sizes them for the budget from the rate measured).
    static constexpr uint64_t kMinPieceBytes = 256ull << 10;
    /// 2.145, tests and reports: milliseconds per Mo given to the graphics card lately (0: not measured yet).
    double uploadMsPerMb() const { return uploadMsPerMb_; }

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
        int scale = 1;                   // 2.151: of its pixels
    };
    std::vector<Deferred> deferred_;
    bool fillDeferred(const TexturePtr& t);  // the owner's thread, under the lock

    Renderer* renderer_ = nullptr;
    AudioSystem* audio_ = nullptr;
    std::vector<fs::path> mounts_;
    // 2.145: where each asset path was found (resolve), by the mounts in force (their paths, joined): an icon drawn at
    // every frame asked the file system at every frame (one or two queries each, slow on Windows with an antivirus).
    struct Found {
        fs::path path;
        std::string utf8;  // Paths::toUtf8(path): the caches' keys start with it
        int scale = 1;     // 2.151: a replacement's scale over the original
    };
    using FoundMap = std::unordered_map<std::string, Found>;
    mutable std::unordered_map<std::string, FoundMap> found_;  // by mountsKey_
    mutable FoundMap* foundNow_ = nullptr;                     // found_[mountsKey_] (nullptr: looked up again)
    mutable uint64_t foundSince_ = 0;                          // SDL_GetTicksNS of the last time it was emptied
    mutable uint64_t fileLookups_ = 0;
    mutable std::string mountsKey_;
    mutable bool mountsDirty_ = true;
    std::string keyScratch_;  // a cache key built without allocating (under the lock)
    bool cacheable_ = true;   // made on the normal heap (not inside an arena: the machine's search)
    void mountsChanged();
    bool caching() const;
    /// Where `rel` is, asking the file system (as before 2.145).
    std::optional<fs::path> lookUp(const std::string& rel) const;
    /// Where `rel` is (kept), nullptr when not found. Valid until the next lookup. Under the lock, caching() only.
    const Found* find(const std::string& rel) const;
    // 2.149: the replacements drawn instead of the installed files (setDisplayOverrides), the same as Found entries.
    DisplayOverrides overrides_;
    std::unordered_map<std::string, Found> overrideFound_;
    uint64_t displayEpoch_ = 0;
    // The keys given new pixels that held their pixels then (reloadsPending). A key names a file whose bytes never
    // change (an installed file, or a replacement named after its SHA-256): what was decoded for a key stays right.
    std::unordered_set<std::string> reloading_;
    /// The replacement of `rel`, nullptr when it has none. Under the lock.
    const Found* overrideOf(const std::string& rel) const;
    /// Where `rel` is drawn from: its replacement, else find() (caching()) or lookUp(). Under the lock.
    std::optional<fs::path> displayPath(const std::string& rel) const;
    /// 2.151: the scale of the file drawn for `rel` (under the lock).
    int scaleOf(const std::string& rel) const;
    /// A texture handed out given the pixels of `path` in place (setDisplayOverrides): its own dropped, read again.
    void reloadInPlace(const TexturePtr& t, const std::string& key, const std::string& path, const std::string& rel, bool pixelArt,
                       int scale = 1);
    // 2.151: « Textures haute résolution ». The scale a ×2 / ×4 file's pixels are read at is chosen when they are asked
    // for (decideScale, the owner's thread): its own when the mode allows it, its bytes then reserved until its texture
    // holds them (or the job is dropped), so that images read side by side never pass the budget together.
    hires::Mode hiresMode_ = hires::Mode::Auto;
    bool shortOfMemory_ = false;
    void keepToBudget();
    uint64_t hiresBudget_ = hires::kAutoBudgetBytes;
    std::unordered_map<std::string, uint64_t> hiresReserved_;  // by cache key
    uint64_t hiresReservedBytes_ = 0;
    uint64_t hiresEpoch_ = 0;  // a change of the mode or of the budget: what was decoded before it is not given
    std::unordered_map<std::string, int> fileScale_;  // a replacement's file (utf8) → its scale (above 1 only)
    int maxTextureSide_ = hires::kCommonSide;
    /// The scale to read `key` at, its file being `w` × `h` pixels at `fileScale`: that scale, or the largest one the card
    /// holds (2.154), reserved; or 1 (Off, beyond Auto's budget). Under the lock.
    int decideScale(const std::string& key, int fileScale, int w, int h);
    void releaseReserve(const std::string& key);
    /// The pixels of `path` at its own scale, w × h (a texture handed out already: its size, else its file's header; 0 × 0
    /// unknown).
    std::pair<int, int> fileSize(const std::string& key, const std::string& path, int fileScale) const;
    /// IMG_Load, reduced from `fileScale` to `keep` when they differ (any thread).
    static SDL_Surface* decodeAt(const std::string& path, int fileScale, int keep);
    /// What the prefetch and the uploads hold for `key` (a file no longer drawn), forgotten.
    void forgetDecoded(const std::string& key);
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
    /// 2.151: `scale`: texels per logical pixel of `loaded` (the boxes are in the frame's logical pixels).
    static VisibleCells readVisibleCells(SDL_Surface* loaded, int frameW, int frameH, int scale = 1);
    TexturePtr missing_;

    // 2.143: the textures handed out without their pixels (by the texture's address; a texture gone is forgotten).
    struct Lazy {
        std::weak_ptr<Texture> texture;
        std::string key, path, rel;
        bool pixelArt = true;
        double failedAt = -1.0;  // its decoding failed then (tried again kRetryFailedSeconds later)
        int scale = 1;           // 2.151: of its file over the original
    };
    std::unordered_map<const Texture*, Lazy> lazy_;
    bool lazyTextures_ = true;
    bool drawWaits_ = true;  // 2.143.1: Application sets it (false in the game)
    double smallGrace_ = -1.0;
    uint64_t smallMaxBytes_ = 256u << 10;
    std::unordered_set<std::string> pinned_;  // 2.143.1: cache keys (path|p, path|l)
    size_t pixelsDropped_ = 0;
    int smallDraw_ = 0;                          // 2.236.1: beginSmallDraw / endSmallDraw
    std::unordered_set<std::string> smallAsked_;  // 2.236.1: cache keys read at ×1 for a small drawing
    /// 2.236.1: `key` (its texture `t`, holding pixels) gives them back, read again from its file when next drawn.
    void dropToLazy(const std::string& key, const TexturePtr& t);
    /// 2.236.1: something decodes or sends `key` (queued, decoding, decoded, being sent).
    bool pendingFor(const std::string& key) const;
    size_t piecesSent_ = 0, chunkedUploads_ = 0;
    // 2.143.1: a large image being sent in pieces of rows (pumpPrefetch), its texture handed out without its pixels
    // until the last piece.
    struct Upload {
        std::string key, rel;
        bool pixelArt = true;
        SDL_Surface* surface = nullptr;  // converted to the upload's format by the worker
        SDL_Texture* texture = nullptr;  // the graphics card's, filled row by row
        int row = 0;                     // the next row to send
        bool wanted = false;             // drawn while it waits: sent first
        int scale = 1;                   // 2.151: of its pixels
    };
    std::deque<Upload> uploads_;
    // One piece of `maxBytes` at most (`sent`: its bytes); true when it was the last (the texture given to its holders).
    bool sendPiece(Upload& u, uint64_t maxBytes, uint64_t& sent);
    // 2.145: the rate of the uploads (ms per Mo, a running average of the images and pieces of 64 Ko or more).
    double uploadMsPerMb_ = 0.0;
    void noteUpload(uint64_t bytes, double ms);
    void dropUploads();
    SDL_PixelFormat uploadFormat_ = SDL_PIXELFORMAT_RGBA32;
    // What a prefetch decodes and gives back (the workers never touch the caches).
    struct Decoded {
        std::string key, path, rel;
        bool pixelArt = true;
        bool wanted = false;  // 2.143.1: drawn while it waited (sent first)
        int frameW = 0, frameH = 0;  // an animation's sheet: its visible boxes read too
        SDL_Surface* surface = nullptr;
        VisibleCells cells;
        // 2.151: the scale of its file over the original, the one its pixels are kept at (decideScale), and when it was
        // decided (hiresEpoch_: a result decided before a change is not given).
        int scale = 1, keep = 1;
        uint64_t epoch = 0;
    };
    /// A job for `key` (its file `path` at `fileScale`), its scale decided.
    Decoded makeJob(const std::string& key, const std::string& path, const std::string& rel, bool pixelArt, int fileScale);
    struct Prefetcher;  // its queue and its workers (ResourceManager.cpp)
    std::unique_ptr<Prefetcher> prefetcher_;
    /// `urgent`: drawn now (2.143.1): to the front of the queue (or of what waits to be sent).
    void queueDecode(Decoded job, bool urgent = false);
    /// What the prefetch decoded for `key` (waiting for its decoding when a worker is on it): false when it has
    /// nothing for it (not asked, not started — then taken off the queue —, or failed). drawWaits_ only.
    bool takePrefetched(const std::string& key, Decoded& out);
    /// 2.143.1: `key` asked for by a draw (never waiting): its job or its pieces moved first; false when nothing
    /// decodes or sends it (it is then queued).
    bool hurry(const std::string& key);
    uint64_t place(Decoded& d);  // a decoded image given to its texture (or cached), its boxes kept; its bytes when sent whole
    void stopPrefetch();
};

}  // namespace cosmic
