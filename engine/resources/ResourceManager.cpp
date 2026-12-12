#include "engine/resources/ResourceManager.h"

#include <SDL3_image/SDL_image.h>

#include <algorithm>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <iterator>
#include <system_error>
#include <unordered_set>

#include "engine/core/ArenaHeap.h"
#include "engine/audio/AudioSystem.h"
#include "engine/core/FileUtil.h"
#include "engine/core/Log.h"
#include "engine/core/Perf.h"
#include "engine/core/Tasks.h"

namespace cosmic {

// 2.143: the prefetch's queue and its workers. They only decode files (IMG_Load) and read the visible boxes of a sheet:
// never a cache, never the renderer; what they made waits in `done` for pumpPrefetch() (or for a texture drawn first).
struct ResourceManager::Prefetcher {
    std::mutex m;
    std::condition_variable wake;  // a job queued, room in `done`, or the end
    std::condition_variable made;  // a job finished
    std::deque<Decoded> queue;
    std::unordered_set<std::string> busy;  // the keys a worker decodes now
    std::deque<Decoded> done;
    uint64_t doneBytes = 0;
    bool stop = false;
    std::vector<std::thread> workers;
    // Decoded and not given yet beyond this: the workers wait (the memory of a PC short of it).
    static constexpr uint64_t kMaxDoneBytes = 160ull << 20;
    static uint64_t bytesOf(const SDL_Surface* s) {
        return s ? static_cast<uint64_t>(s->w) * static_cast<uint64_t>(s->h) * 4u : 0u;
    }
};

ResourceManager::ResourceManager() = default;

ResourceManager::~ResourceManager() {
    stopPrefetch();
    for (auto& [ptr, l] : lazy_)
        if (TexturePtr t = l.texture.lock()) t->setPixelSource(nullptr);
}

void ResourceManager::init(Renderer* renderer, AudioSystem* audio) {
    renderer_ = renderer;
    audio_ = audio;
    owner_ = std::this_thread::get_id();
    // Installed (native) assets always win; the user folder and packages only add new files. The animations and
    // sheets of the entities made online (docs/ENEMY_FORMAT.md) are always there too: every file is named after
    // its entity and its SHA-256 (animations/online/, sprites/enemies/online/), checked before it is kept.
    mounts_ = {Paths::assetsDir(), Paths::userDir() / "assets", Paths::userDir() / "online" / "enemy_assets"};
}

void ResourceManager::shutdown() {
    stopPrefetch();
    {
        std::lock_guard<std::recursive_mutex> lock(mutex_);
        // A texture still held somewhere never asks this manager for its pixels any more (nothing drawn).
        for (auto& [ptr, l] : lazy_)
            if (TexturePtr t = l.texture.lock()) t->setPixelSource(nullptr);
        lazy_.clear();
    }
    clearCaches();
    missing_.reset();
}

void ResourceManager::stopPrefetch() {
    if (!prefetcher_) return;
    Prefetcher& p = *prefetcher_;
    {
        std::lock_guard<std::mutex> l(p.m);
        p.stop = true;
    }
    p.wake.notify_all();
    for (std::thread& t : p.workers)
        if (t.joinable()) t.join();
    for (Decoded& d : p.queue) SDL_DestroySurface(d.surface);
    for (Decoded& d : p.done) SDL_DestroySurface(d.surface);
    prefetcher_.reset();
}

// 2.126: a loading's worker resolves its level's files while the main thread may mount another folder.
void ResourceManager::pushMount(const fs::path& root) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    mounts_.push_back(root);
}

void ResourceManager::popMount() {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (mounts_.size() > kBaseMounts) mounts_.pop_back();
}

void ResourceManager::invalidateAnimation(const std::string& rel) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (auto p = resolve(rel)) {
        animations_.erase(Paths::toUtf8(*p));
        animationUsed_.erase(Paths::toUtf8(*p));
    }
}

std::optional<fs::path> ResourceManager::resolve(const std::string& rel) const {
    if (rel.empty() || !Paths::isSafeRelative(rel)) return std::nullopt;
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    fs::path r = Paths::fromUtf8(Paths::normalizeSlashes(rel));
    std::error_code ec;
    // Native assets cannot be replaced: the installation folder is searched first, then the
    // most recently mounted roots (package being played, then the user folder).
    if (!mounts_.empty()) {
        fs::path p = mounts_.front() / r;
        if (fs::is_regular_file(p, ec)) return p;
    }
    for (auto it = mounts_.rbegin(); it != mounts_.rend(); ++it) {
        if (it == std::prev(mounts_.rend())) break;
        fs::path p = *it / r;
        if (fs::is_regular_file(p, ec)) return p;
    }
    return std::nullopt;
}

TexturePtr ResourceManager::missingTexture() {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (missing_ || !renderer_) return missing_;
    SDL_Surface* s = SDL_CreateSurface(16, 16, SDL_PIXELFORMAT_RGBA32);
    if (!s) return nullptr;
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) {
            uint8_t* p = static_cast<uint8_t*>(s->pixels) + y * s->pitch + x * 4;
            bool on = ((x / 4) + (y / 4)) % 2 == 0;
            p[0] = on ? 255 : 30;
            p[1] = 0;
            p[2] = on ? 255 : 30;
            p[3] = 255;
        }
    if (offThread()) {
        // 2.126: its pixels given by the owner's thread (finishDeferred).
        missing_ = std::make_shared<Texture>(nullptr, s->w, s->h, "<missing>");
        deferred_.push_back({missing_, s, true, "<missing>"});
        return missing_;
    }
    missing_ = renderer_->textureFromSurface(s, "<missing>", true);
    SDL_DestroySurface(s);
    return missing_;
}

bool ResourceManager::fillDeferred(const TexturePtr& t) {
    for (auto it = deferred_.begin(); it != deferred_.end(); ++it) {
        if (it->texture != t) continue;
        Deferred d = std::move(*it);
        deferred_.erase(it);
        if (TexturePtr made = renderer_->textureFromSurface(d.surface, d.source, d.pixelArt)) d.texture->adopt(*made);
        SDL_DestroySurface(d.surface);
        return true;
    }
    return false;
}

TexturePtr ResourceManager::textureOffThread(const std::string& rel, bool pixelArt) {
    // 2.126: asked for by a loading's worker. The file is decoded here, out of the lock (the main thread never waits
    // for it); the texture is handed out at once without its pixels, its size known; the owner's thread gives it its
    // pixels (finishDeferred) before it is drawn.
    std::optional<fs::path> path;
    std::string key;
    {
        std::lock_guard<std::recursive_mutex> lock(mutex_);
        path = resolve(rel);
        if (!path) return texture(rel, pixelArt);  // missing: the usual warning and checkerboard
        key = Paths::toUtf8(*path) + (pixelArt ? "|p" : "|l");
        if (auto it = textures_.find(key); it != textures_.end()) {
            textureUsed_[key] = clock_;
            return it->second;
        }
        if (recentlyFailed(key)) return missingTexture();
    }
    SDL_Surface* s = IMG_Load(Paths::toUtf8(*path).c_str());
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (auto it = textures_.find(key); it != textures_.end()) {  // made meanwhile by another thread
        if (s) SDL_DestroySurface(s);
        textureUsed_[key] = clock_;
        return it->second;
    }
    if (!s) {
        noteFailedLoad(key, rel);
        return missingTexture();
    }
    failedLoads_.erase(key);
    TexturePtr t = std::make_shared<Texture>(nullptr, s->w, s->h, rel);
    deferred_.push_back({t, s, pixelArt, rel});
    textures_[key] = t;
    textureUsed_[key] = clock_;
    return t;
}

TexturePtr ResourceManager::texture(const std::string& rel, bool pixelArt) {
    if (offThread()) {
        bool known = false;
        {
            std::lock_guard<std::recursive_mutex> lock(mutex_);
            known = resolve(rel).has_value();
        }
        if (known) return textureOffThread(rel, pixelArt);
    }
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    auto path = resolve(rel);
    if (!path) {
        heap::ArenaOutside normalHeap;  // what was warned is global: never in a savestate's arena (engine/core/ArenaHeap.h)
        static std::mutex warnedMutex;  // shared by every ResourceManager (one per world in the machine's search)
        std::lock_guard<std::mutex> warnedLock(warnedMutex);
        static std::unordered_map<std::string, bool> warned;
        if (!warned[rel]) {
            Log::error("Texture not found: {}", rel);
            warned[rel] = true;
        }
        return missingTexture();
    }
    std::string key = Paths::toUtf8(*path) + (pixelArt ? "|p" : "|l");
    auto it = textures_.find(key);
    if (it != textures_.end()) {
        textureUsed_[key] = clock_;
        // Made off this thread and not given its pixels yet: given them now, before it is drawn.
        if (!deferred_.empty() && !offThread()) fillDeferred(it->second);
        return it->second;
    }
    if (!renderer_ || offThread()) return nullptr;  // 2.62: created by the owner's thread only
    // A file that could not be decoded a moment ago (out of memory): not read again at every frame meanwhile.
    if (recentlyFailed(key)) return missingTexture();
    // 2.143: a PNG handed out at once, its size read from its header; its pixels when it is first drawn (givePixels),
    // or before by the prefetch. Nothing in the simulation reads a texture (only its drawing does).
    int w = 0, h = 0;
    if (lazyTextures_ && pngSize(*path, w, h)) {
        TexturePtr t = std::make_shared<Texture>(nullptr, w, h, rel);
        t->setPixelSource(this);
        lazy_[t.get()] = Lazy{t, key, Paths::toUtf8(*path), rel, pixelArt, -1.0};
        textures_[key] = t;
        textureUsed_[key] = clock_;
        return t;
    }
    PERF_SCOPE("Chargement d'une texture");
    SDL_Surface* s = IMG_Load(Paths::toUtf8(*path).c_str());
    if (!s) {
        noteFailedLoad(key, rel);
        return missingTexture();
    }
    TexturePtr t = renderer_->textureFromSurface(s, rel, pixelArt);
    SDL_DestroySurface(s);
    if (!t) {
        noteFailedLoad(key, rel);
        return missingTexture();
    }
    failedLoads_.erase(key);
    textures_[key] = t;
    textureUsed_[key] = clock_;
    return t;
}

bool ResourceManager::recentlyFailed(const std::string& key) {
    auto it = failedLoads_.find(key);
    if (it == failedLoads_.end()) return false;
    // Tried again a few seconds later (memory may have been freed meanwhile): the clock moves once a second.
    return clock_ - it->second < kRetryFailedSeconds;
}

void ResourceManager::noteFailedLoad(const std::string& key, const std::string& rel) {
    // Told once (not at each new try while memory stays short); the next success forgets it.
    if (!failedLoads_.count(key)) Log::error("IMG_Load({}) failed: {}", rel, SDL_GetError());
    failedLoads_[key] = clock_;
}

AnimationSetPtr ResourceManager::animation(const std::string& rel) {
    std::optional<fs::path> path;
    std::string key;
    {
        std::lock_guard<std::recursive_mutex> lock(mutex_);
        path = resolve(rel);
        if (!path) {
            Log::error("Animation not found: {}", rel);
            return nullptr;
        }
        key = Paths::toUtf8(*path);
        auto it = animations_.find(key);
        if (it != animations_.end()) {
            animationUsed_[key] = clock_;
            return it->second;
        }
    }
    // 2.126: read and its sheet decoded out of the lock (a loading's worker never makes the main thread wait).
    auto j = FileUtil::loadJson(*path);
    if (!j) return nullptr;
    auto set = AnimationSet::fromJson(*j, rel);
    set->texture = texture(set->texturePath);
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    animationUsed_[key] = clock_;
    if (auto it = animations_.find(key); it != animations_.end()) return it->second;  // made meanwhile by another thread
    if (!set->texture && offThread()) waitingTexture_.push_back(set);  // 2.62: finishDeferred()
    if (auto file = resolve(set->texturePath)) set->textureFile = Paths::toUtf8(*file);
    animations_[key] = set;
    return set;
}

size_t ResourceManager::finishDeferred(double budgetMs) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (offThread()) return deferred_.size();
    for (auto& set : waitingTexture_)
        if (set && !set->texture) set->texture = texture(set->texturePath);
    waitingTexture_.clear();
    const uint64_t t0 = SDL_GetPerformanceCounter(), freq = std::max<uint64_t>(1, SDL_GetPerformanceFrequency());
    while (!deferred_.empty()) {
        if (budgetMs >= 0.0 && static_cast<double>(SDL_GetPerformanceCounter() - t0) * 1000.0 >= budgetMs * static_cast<double>(freq)) break;
        fillDeferred(deferred_.back().texture);
    }
    return deferred_.size();
}

size_t ResourceManager::deferredCount() const {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    return deferred_.size();
}

ResourceManager::VisibleCells ResourceManager::readVisibleCells(SDL_Surface* loaded, int frameW, int frameH) {
    VisibleCells vc;
    vc.frameW = frameW;
    vc.frameH = frameH;
    if (!loaded || frameW <= 0 || frameH <= 0) return vc;
    SDL_Surface* s = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_RGBA32);
    if (!s) return vc;
    const int cols = s->w / frameW, rows = s->h / frameH;
    vc.cols = std::max(0, cols);
    vc.cells.assign(static_cast<size_t>(std::max(0, cols * rows)), Rect{});
    const auto* px = static_cast<const uint8_t*>(s->pixels);
    for (int cy = 0; cy < rows; ++cy)
        for (int cx = 0; cx < cols; ++cx) {
            int x0 = frameW, y0 = frameH, x1 = -1, y1 = -1;
            for (int y = 0; y < frameH; ++y) {
                const uint8_t* row = px + static_cast<size_t>(cy * frameH + y) * static_cast<size_t>(s->pitch) + static_cast<size_t>(cx * frameW) * 4;
                for (int x = 0; x < frameW; ++x)
                    if (row[x * 4 + 3] > 24) {  // seen (the faintest edges of the art do not count)
                        x0 = std::min(x0, x);
                        x1 = std::max(x1, x);
                        y0 = std::min(y0, y);
                        y1 = std::max(y1, y);
                    }
            }
            if (x1 >= x0 && y1 >= y0)
                vc.cells[static_cast<size_t>(cy * cols + cx)] = {static_cast<float>(x0), static_cast<float>(y0), static_cast<float>(x1 - x0 + 1),
                                                                static_cast<float>(y1 - y0 + 1)};
        }
    SDL_DestroySurface(s);
    return vc;
}

Rect ResourceManager::visibleBox(const AnimationSet& set, const Rect& src) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (set.textureFile.empty() || set.frameWidth <= 0 || set.frameHeight <= 0) return {};
    auto it = visibleCells_.find(set.textureFile);  // read each frame: no string built for it
    if (it == visibleCells_.end() || it->second.frameW != set.frameWidth || it->second.frameH != set.frameHeight) {
        // 2.143: read by the prefetch with the sheet's pixels when it was asked for (prefetchAnimation), else here.
        SDL_Surface* loaded = IMG_Load(set.textureFile.c_str());
        it = visibleCells_.insert_or_assign(set.textureFile, readVisibleCells(loaded, set.frameWidth, set.frameHeight)).first;
        if (loaded) SDL_DestroySurface(loaded);
    }
    const VisibleCells& vc = it->second;
    if (vc.cols <= 0 || src.x < 0.0f || src.y < 0.0f) return {};
    const int cx = static_cast<int>(src.x) / set.frameWidth, cy = static_cast<int>(src.y) / set.frameHeight;
    if (cx >= vc.cols) return {};
    const size_t i = static_cast<size_t>(cy * vc.cols + cx);
    return i < vc.cells.size() ? vc.cells[i] : Rect{};
}

std::optional<Json> ResourceManager::json(const std::string& rel) {
    auto path = resolve(rel);  // guarded; the file read out of the lock
    if (!path) return std::nullopt;
    return FileUtil::loadJson(*path);
}

std::string ResourceManager::soundPath(const std::string& rel) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    std::string key;
    for (const auto& m : mounts_) key += Paths::toUtf8(m) + ";";
    key += rel;
    auto it = soundPaths_.find(key);
    if (it != soundPaths_.end()) return it->second;
    auto p = resolve(rel);
    std::string out = p ? Paths::toUtf8(*p) : std::string();
    if (!p) Log::warn("Sound not found: {}", rel);
    soundPaths_[key] = out;
    return out;
}

std::string ResourceManager::relativeSoundPath(const std::string& absolute) const {
    if (absolute.empty()) return {};
    for (const auto& [key, abs] : soundPaths_)
        if (abs == absolute) {
            size_t semi = key.rfind(';');
            return semi == std::string::npos ? key : key.substr(semi + 1);
        }
    return {};
}

void ResourceManager::playSound(const std::string& rel, float volume, float pitch, float pan) {
    if (!audio_ || rel.empty()) return;
    std::string p = soundPath(rel);
    if (!p.empty()) audio_->playSound(p, volume, pitch, pan);
}

void ResourceManager::sustainLoop(const std::string& key, const std::string& rel, float volume) {
    if (!audio_ || rel.empty()) return;
    std::string p = soundPath(rel);
    if (!p.empty()) audio_->sustainLoop(key, p, volume);
}

ResourceManager::Budget ResourceManager::budget(size_t top) const {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    Budget b;
    b.textures = textures_.size();
    b.animations = animations_.size();
    for (const auto& [name, t] : textures_) {
        if (!t) continue;
        // 2.143: handed out without its pixels (never drawn yet): it weighs nothing.
        if (!t->loaded()) {
            ++b.waiting;
            continue;
        }
        const uint64_t bytes = t->bytes();
        b.textureBytes += bytes;
        if (top == 0) continue;
        // The `top` largest, kept sorted (a few entries: an insertion).
        auto at = std::find_if(b.biggest.begin(), b.biggest.end(), [&](const Budget::Item& i) { return i.bytes() < bytes; });
        if (at == b.biggest.end() && b.biggest.size() >= top) continue;
        b.biggest.insert(at, {t->source().empty() ? name : t->source(), t->width(), t->height()});
        if (b.biggest.size() > top) b.biggest.pop_back();
    }
    return b;
}

size_t ResourceManager::releaseUnused(double nowSeconds, double graceSeconds, double idlePixelsSeconds, uint64_t idlePixelsMinBytes) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    clock_ = nowSeconds;
    if (offThread()) return 0;  // the owner's thread only (no draw under way there between two frames)
    size_t released = 0;
    // A cached entry nobody else holds (use_count 1: only this map) and nobody asked for during the grace: released.
    // Held anywhere else (a world, a scene, a sheet's texture, an animation of the cache, a texture waiting for its
    // pixels in deferred_ or an animation in waitingTexture_), it only has its time refreshed. Every holder of a
    // texture or an animation beyond the call that asked for it keeps a TexturePtr / AnimationSetPtr (the raw
    // pointers kept between frames, a player's skin, a particle's texture, are taken from such a holder).
    // The animations first: one released lets its sheet's texture go in the same pass.
    for (auto it = animations_.begin(); it != animations_.end();) {
        double& used = animationUsed_[it->first];
        if (it->second.use_count() > 1) {
            used = nowSeconds;
        } else if (nowSeconds - used >= graceSeconds) {
            animationUsed_.erase(it->first);
            it = animations_.erase(it);
            ++released;
            continue;
        }
        ++it;
    }
    for (auto it = textures_.begin(); it != textures_.end();) {
        double& used = textureUsed_[it->first];
        if (it->second.use_count() > 1) {
            used = nowSeconds;
        } else if (nowSeconds - used >= graceSeconds) {
            textureUsed_.erase(it->first);
            it = textures_.erase(it);
            ++released;
            continue;
        }
        ++it;
    }
    // 2.143: an image held but not drawn for a while (a world kept, never shown now) gives its pixels back; read again
    // from its file when it is next drawn. Never one waiting for its pixels already, nor one made off this thread.
    if (idlePixelsSeconds >= 0.0 && renderer_) {
        const uint32_t clock = Texture::useClock();
        for (const auto& [key, t] : textures_) {
            if (!t || !t->loaded() || t->bytes() < idlePixelsMinBytes || t.use_count() <= 1) continue;
            if (static_cast<double>(clock - std::min(clock, t->usedAt())) < idlePixelsSeconds) continue;
            const size_t bar = key.rfind('|');
            if (bar == std::string::npos || t->source().empty() || t->source().front() == '<') continue;
            bool waiting = false;
            for (const Deferred& d : deferred_) waiting = waiting || d.texture == t;
            if (waiting) continue;
            t->dropPixels();
            t->setPixelSource(this);
            lazy_[t.get()] = Lazy{t, key, key.substr(0, bar), t->source(), key.compare(bar, std::string::npos, "|p") == 0, -1.0};
            ++pixelsDropped_;
        }
    }
    // 2.143: the textures handed out without pixels that are gone: forgotten.
    for (auto it = lazy_.begin(); it != lazy_.end();) it = it->second.texture.expired() ? lazy_.erase(it) : std::next(it);
    // The times of entries gone some other way (clearCaches, invalidateAnimation): forgotten.
    if (textureUsed_.size() > textures_.size())
        for (auto it = textureUsed_.begin(); it != textureUsed_.end();) it = textures_.count(it->first) ? std::next(it) : textureUsed_.erase(it);
    if (animationUsed_.size() > animations_.size())
        for (auto it = animationUsed_.begin(); it != animationUsed_.end();) it = animations_.count(it->first) ? std::next(it) : animationUsed_.erase(it);
    return released;
}

// ------------------------------------------------------------------- 2.143: pixels when first drawn, prefetch

bool ResourceManager::pngSize(const fs::path& file, int& w, int& h) {
    // The PNG's signature, then its first chunk, IHDR: width and height (big-endian) at bytes 16 and 20.
    std::ifstream in(file, std::ios::binary);
    unsigned char b[24] = {};
    if (!in.read(reinterpret_cast<char*>(b), sizeof b)) return false;
    static const unsigned char kSig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    if (!std::equal(kSig, kSig + 8, b) || b[12] != 'I' || b[13] != 'H' || b[14] != 'D' || b[15] != 'R') return false;
    auto be = [&](int at) { return (uint32_t(b[at]) << 24) | (uint32_t(b[at + 1]) << 16) | (uint32_t(b[at + 2]) << 8) | uint32_t(b[at + 3]); };
    const uint32_t pw = be(16), ph = be(20);
    if (pw == 0 || ph == 0 || pw > 32768 || ph > 32768) return false;
    w = static_cast<int>(pw);
    h = static_cast<int>(ph);
    return true;
}

void ResourceManager::givePixels(const Texture& t) {
    if (!renderer_ || offThread()) return;  // the renderer's thread only (nothing drawn elsewhere)
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    auto it = lazy_.find(&t);
    if (it == lazy_.end() || it->second.texture.lock().get() != &t) {
        t.setPixelSource(nullptr);  // unknown here (should not happen): nothing more asked
        return;
    }
    Lazy& l = it->second;
    // Its decoding failed a moment ago (out of memory): tried again a few seconds later, not at every frame.
    if (l.failedAt >= 0.0 && clock_ - l.failedAt < kRetryFailedSeconds) return;
    Decoded d;
    const bool prefetched = takePrefetched(l.key, d);
    std::optional<perf::Scope> scope;
    scope.emplace(prefetched ? "Envoi d'une texture préchargée" : "Chargement d'une texture");
    SDL_Surface* s = prefetched ? d.surface : IMG_Load(l.path.c_str());
    if (prefetched && d.frameW > 0 && !visibleCells_.count(d.path)) visibleCells_.emplace(d.path, std::move(d.cells));
    TexturePtr made = s ? renderer_->textureFromSurface(s, l.rel, l.pixelArt) : nullptr;
    if (s) SDL_DestroySurface(s);
    if (!made) {
        noteFailedLoad(l.key, l.rel);
        l.failedAt = clock_;
        return;
    }
    failedLoads_.erase(l.key);
    // Never a const texture really (made by make_shared above): its pixels given in place, every holder sees them.
    const_cast<Texture&>(t).adopt(*made);
    t.setPixelSource(nullptr);
    lazy_.erase(it);
}

void ResourceManager::queueDecode(Decoded job) {
    if (!prefetcher_) {
        prefetcher_ = std::make_unique<Prefetcher>();
        Prefetcher& p = *prefetcher_;
        // Two workers (one on a PC of two cores at most): a zone's few big sheets decoded side by side.
        const unsigned cores = std::thread::hardware_concurrency();
        const int n = cores > 2 ? 2 : 1;
        for (int i = 0; i < n; ++i)
            p.workers.emplace_back(COSMIC_THREAD_BODY([&p] {
                for (;;) {
                    Decoded d;
                    {
                        std::unique_lock<std::mutex> l(p.m);
                        p.wake.wait(l, [&] { return p.stop || (!p.queue.empty() && p.doneBytes < Prefetcher::kMaxDoneBytes); });
                        if (p.stop) return;
                        d = std::move(p.queue.front());
                        p.queue.pop_front();
                        p.busy.insert(d.key);
                    }
                    try {
                        d.surface = IMG_Load(d.path.c_str());
                        if (d.surface && d.frameW > 0) d.cells = readVisibleCells(d.surface, d.frameW, d.frameH);
                    } catch (...) {  // out of memory: this one is read again when it is drawn
                        task::noteFailureQuietly(__FILE__, __LINE__);
                        if (d.surface) SDL_DestroySurface(d.surface);
                        d.surface = nullptr;
                    }
                    {
                        std::lock_guard<std::mutex> l(p.m);
                        p.busy.erase(d.key);
                        p.doneBytes += Prefetcher::bytesOf(d.surface);
                        p.done.push_back(std::move(d));
                    }
                    p.made.notify_all();
                }
            }));
    }
    Prefetcher& p = *prefetcher_;
    {
        std::lock_guard<std::mutex> l(p.m);
        if (p.busy.count(job.key)) return;
        for (const Decoded& d : p.done)
            if (d.key == job.key) return;
        for (Decoded& d : p.queue)
            if (d.key == job.key) {
                if (job.frameW > 0) {  // asked again as an animation's sheet: its boxes read too
                    d.frameW = job.frameW;
                    d.frameH = job.frameH;
                }
                return;
            }
        p.queue.push_back(std::move(job));
    }
    p.wake.notify_one();
}

bool ResourceManager::takePrefetched(const std::string& key, Decoded& out) {
    if (!prefetcher_) return false;
    Prefetcher& p = *prefetcher_;
    std::unique_lock<std::mutex> l(p.m);
    for (auto it = p.queue.begin(); it != p.queue.end(); ++it)
        if (it->key == key) {  // not started: read by the caller now
            p.queue.erase(it);
            return false;
        }
    // A worker on it: its decoding only is waited for (started earlier, it ends sooner than a new one).
    p.made.wait(l, [&] { return !p.busy.count(key); });
    for (auto it = p.done.begin(); it != p.done.end(); ++it)
        if (it->key == key) {
            out = std::move(*it);
            p.done.erase(it);
            p.doneBytes -= std::min(p.doneBytes, Prefetcher::bytesOf(out.surface));
            l.unlock();
            p.wake.notify_all();
            if (!out.surface) return false;  // its decoding failed: read again by the caller
            return true;
        }
    return false;
}

void ResourceManager::place(Decoded& d) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (d.frameW > 0) {
        auto vc = visibleCells_.find(d.path);
        if (vc == visibleCells_.end() || vc->second.frameW != d.frameW || vc->second.frameH != d.frameH) visibleCells_.insert_or_assign(d.path, std::move(d.cells));
    }
    if (!d.surface) return;  // not decoded (out of memory?): read again when it is drawn
    auto it = textures_.find(d.key);
    if (it != textures_.end() && it->second && it->second->loaded()) {
        SDL_DestroySurface(d.surface);  // given its pixels meanwhile
        d.surface = nullptr;
        return;
    }
    TexturePtr made = renderer_->textureFromSurface(d.surface, d.rel, d.pixelArt);
    SDL_DestroySurface(d.surface);
    d.surface = nullptr;
    if (!made) return;  // tried again when it is drawn
    if (it != textures_.end() && it->second) {
        // Handed out already without its pixels: given them in place (every holder sees them).
        it->second->adopt(*made);
        it->second->setPixelSource(nullptr);
        lazy_.erase(it->second.get());
        return;
    }
    // Not asked for yet: cached as it is (released after the grace when nobody takes it, releaseUnused).
    textures_[d.key] = made;
    textureUsed_[d.key] = clock_;
}

void ResourceManager::prefetchTexture(const std::string& rel, bool pixelArt) {
    if (!renderer_ || offThread() || rel.empty()) return;
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    auto path = resolve(rel);
    if (!path) return;
    const std::string key = Paths::toUtf8(*path) + (pixelArt ? "|p" : "|l");
    if (auto it = textures_.find(key); it != textures_.end() && it->second && it->second->loaded()) return;
    Decoded job;
    job.key = key;
    job.path = Paths::toUtf8(*path);
    job.rel = rel;
    job.pixelArt = pixelArt;
    queueDecode(std::move(job));
}

void ResourceManager::prefetchAnimation(const std::string& rel) {
    if (!renderer_ || offThread() || rel.empty() || !exists(rel)) return;
    AnimationSetPtr set = animation(rel);  // its JSON (a few kilobytes); its sheet handed out without its pixels
    if (!set || set->texturePath.empty()) return;
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    auto path = resolve(set->texturePath);
    if (!path) return;
    const std::string key = Paths::toUtf8(*path) + "|p";  // as animation() asks for it
    const auto cells = visibleCells_.find(Paths::toUtf8(*path));
    const bool boxesKnown = cells != visibleCells_.end() && cells->second.frameW == set->frameWidth && cells->second.frameH == set->frameHeight;
    const auto it = textures_.find(key);
    if (boxesKnown && it != textures_.end() && it->second && it->second->loaded()) return;
    Decoded job;
    job.key = key;
    job.path = Paths::toUtf8(*path);
    job.rel = set->texturePath;
    job.pixelArt = true;
    if (!boxesKnown) {
        job.frameW = set->frameWidth;
        job.frameH = set->frameHeight;
    }
    queueDecode(std::move(job));
}

void ResourceManager::prefetchSound(const std::string& rel) {
    if (!audio_ || offThread() || rel.empty() || !exists(rel)) return;
    const std::string p = soundPath(rel);
    if (!p.empty()) audio_->prefetch(p, true);
}

size_t ResourceManager::pumpPrefetch(double budgetMs) {
    if (!prefetcher_ || offThread()) return 0;
    Prefetcher& p = *prefetcher_;
    const uint64_t t0 = SDL_GetPerformanceCounter(), freq = std::max<uint64_t>(1, SDL_GetPerformanceFrequency());
    for (size_t n = 0;; ++n) {
        Decoded d;
        {
            std::lock_guard<std::mutex> l(p.m);
            if (p.done.empty()) break;
            if (n > 0 && static_cast<double>(SDL_GetPerformanceCounter() - t0) * 1000.0 >= budgetMs * static_cast<double>(freq)) break;
            d = std::move(p.done.front());
            p.done.pop_front();
            p.doneBytes -= std::min(p.doneBytes, Prefetcher::bytesOf(d.surface));
        }
        p.wake.notify_all();
        PERF_SCOPE("Envoi d'une texture préchargée");
        place(d);
    }
    std::lock_guard<std::mutex> l(p.m);
    return p.queue.size() + p.busy.size() + p.done.size();
}

size_t ResourceManager::prefetchPending() const {
    if (!prefetcher_) return 0;
    std::lock_guard<std::mutex> l(prefetcher_->m);
    return prefetcher_->queue.size() + prefetcher_->busy.size() + prefetcher_->done.size();
}

void ResourceManager::clearCaches() {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (prefetcher_) {
        // What was prefetched and not given yet: forgotten too (a worker's current job still lands in `done`).
        Prefetcher& p = *prefetcher_;
        std::lock_guard<std::mutex> l(p.m);
        for (Decoded& d : p.queue) SDL_DestroySurface(d.surface);
        for (Decoded& d : p.done) SDL_DestroySurface(d.surface);
        p.queue.clear();
        p.done.clear();
        p.doneBytes = 0;
    }
    for (Deferred& d : deferred_) SDL_DestroySurface(d.surface);
    deferred_.clear();
    textures_.clear();
    animations_.clear();
    textureUsed_.clear();
    animationUsed_.clear();
    failedLoads_.clear();
    soundPaths_.clear();
    visibleCells_.clear();
}

}  // namespace cosmic
