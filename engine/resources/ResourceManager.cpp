#include "engine/resources/ResourceManager.h"

#include <SDL3_image/SDL_image.h>

#include <algorithm>
#include <iterator>
#include <system_error>

#include "engine/core/ArenaHeap.h"
#include "engine/audio/AudioSystem.h"
#include "engine/core/FileUtil.h"
#include "engine/core/Log.h"
#include "engine/core/Perf.h"

namespace cosmic {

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
    clearCaches();
    missing_.reset();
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

Rect ResourceManager::visibleBox(const AnimationSet& set, const Rect& src) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (set.textureFile.empty() || set.frameWidth <= 0 || set.frameHeight <= 0) return {};
    auto it = visibleCells_.find(set.textureFile);  // read each frame: no string built for it
    if (it == visibleCells_.end() || it->second.frameW != set.frameWidth || it->second.frameH != set.frameHeight) {
        it = visibleCells_.insert_or_assign(set.textureFile, VisibleCells{}).first;
        VisibleCells& vc = it->second;
        vc.frameW = set.frameWidth;
        vc.frameH = set.frameHeight;
        SDL_Surface* loaded = IMG_Load(set.textureFile.c_str());
        SDL_Surface* s = loaded ? SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_RGBA32) : nullptr;
        if (loaded) SDL_DestroySurface(loaded);
        if (s) {
            const int cols = s->w / set.frameWidth, rows = s->h / set.frameHeight;
            vc.cols = std::max(0, cols);
            vc.cells.assign(static_cast<size_t>(std::max(0, cols * rows)), Rect{});
            const auto* px = static_cast<const uint8_t*>(s->pixels);
            for (int cy = 0; cy < rows; ++cy)
                for (int cx = 0; cx < cols; ++cx) {
                    int x0 = set.frameWidth, y0 = set.frameHeight, x1 = -1, y1 = -1;
                    for (int y = 0; y < set.frameHeight; ++y) {
                        const uint8_t* row = px + static_cast<size_t>(cy * set.frameHeight + y) * static_cast<size_t>(s->pitch) +
                                             static_cast<size_t>(cx * set.frameWidth) * 4;
                        for (int x = 0; x < set.frameWidth; ++x)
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
        }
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
        const uint64_t bytes = static_cast<uint64_t>(t->width()) * static_cast<uint64_t>(t->height()) * 4u;
        b.textureBytes += bytes;
        if (top == 0) continue;
        // The `top` largest, kept sorted (a few entries: an insertion).
        auto at = std::find_if(b.biggest.begin(), b.biggest.end(), [&](const Budget::Item& i) {
            return static_cast<uint64_t>(i.w) * static_cast<uint64_t>(i.h) * 4u < bytes;
        });
        if (at == b.biggest.end() && b.biggest.size() >= top) continue;
        b.biggest.insert(at, {name, t->width(), t->height()});
        if (b.biggest.size() > top) b.biggest.pop_back();
    }
    return b;
}

size_t ResourceManager::releaseUnused(double nowSeconds, double graceSeconds) {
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
    // The times of entries gone some other way (clearCaches, invalidateAnimation): forgotten.
    if (textureUsed_.size() > textures_.size())
        for (auto it = textureUsed_.begin(); it != textureUsed_.end();) it = textures_.count(it->first) ? std::next(it) : textureUsed_.erase(it);
    if (animationUsed_.size() > animations_.size())
        for (auto it = animationUsed_.begin(); it != animationUsed_.end();) it = animations_.count(it->first) ? std::next(it) : animationUsed_.erase(it);
    return released;
}

void ResourceManager::clearCaches() {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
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
