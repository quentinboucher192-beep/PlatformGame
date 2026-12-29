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
    // 2.143.1: the format a large image is converted to by its worker (sent in pieces of rows: SDL_UpdateTexture).
    SDL_PixelFormat format = SDL_PIXELFORMAT_RGBA32;
    // Decoded and not given yet beyond this: the workers wait (the memory of a PC short of it). 2.143.1: 64 Mo (160
    // before: as much again of the processor's memory on a PC that had none to spare).
    static constexpr uint64_t kMaxDoneBytes = 64ull << 20;
    static uint64_t bytesOf(const SDL_Surface* s) {
        return s ? static_cast<uint64_t>(s->w) * static_cast<uint64_t>(s->h) * 4u : 0u;
    }
};

ResourceManager::ResourceManager() : cacheable_(heap::t_current == nullptr) {}

ResourceManager::~ResourceManager() {
    stopPrefetch();
    for (auto& [ptr, l] : lazy_)
        if (TexturePtr t = l.texture.lock()) t->setPixelSource(nullptr);
    // Pieces never sent (shutdown() not called): their pixels freed; their textures went with the renderer.
    for (Upload& u : uploads_) SDL_DestroySurface(u.surface);
}

void ResourceManager::init(Renderer* renderer, AudioSystem* audio) {
    renderer_ = renderer;
    audio_ = audio;
    owner_ = std::this_thread::get_id();
    // 2.143.1: a large image is sent in pieces in a format the renderer takes as it is (RGBA, else ARGB).
    uploadFormat_ = SDL_PIXELFORMAT_RGBA32;
    if (renderer_ && renderer_->sdl()) {
        const SDL_PropertiesID props = SDL_GetRendererProperties(renderer_->sdl());
        if (const auto* formats = static_cast<const SDL_PixelFormat*>(SDL_GetPointerProperty(props, SDL_PROP_RENDERER_TEXTURE_FORMATS_POINTER, nullptr))) {
            bool rgba = false, argb = false;
            for (const SDL_PixelFormat* f = formats; *f != SDL_PIXELFORMAT_UNKNOWN; ++f) {
                rgba = rgba || *f == SDL_PIXELFORMAT_RGBA32;
                argb = argb || *f == SDL_PIXELFORMAT_ARGB32;
            }
            if (!rgba && argb) uploadFormat_ = SDL_PIXELFORMAT_ARGB32;
        }
        // 2.154: what the card holds, for the ×2 / ×4 files larger than every card takes (decideScale).
        setMaxTextureSide(static_cast<int>(SDL_GetNumberProperty(props, SDL_PROP_RENDERER_MAX_TEXTURE_SIZE_NUMBER, 0)));
    }
    // Installed (native) assets always win; the user folder and packages only add new files. The animations and
    // sheets of the entities made online (docs/ENEMY_FORMAT.md) are always there too: every file is named after
    // its entity and its SHA-256 (animations/online/, sprites/enemies/online/), checked before it is kept.
    mounts_ = {Paths::assetsDir(), Paths::userDir() / "assets", Paths::userDir() / "online" / "enemy_assets"};
    mountsChanged();
}

void ResourceManager::shutdown() {
    stopPrefetch();
    dropUploads();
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
    mountsChanged();
}

void ResourceManager::popMount() {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (mounts_.size() > kBaseMounts) mounts_.pop_back();
    mountsChanged();
}

void ResourceManager::invalidateAnimation(const std::string& rel) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (auto p = resolve(rel)) {
        animations_.erase(Paths::toUtf8(*p));
        animationUsed_.erase(Paths::toUtf8(*p));
    }
}

void ResourceManager::mountsChanged() {
    // The paths found are kept by the mounts they were found with (a level's folder mounted around a call: the others'
    // stay); the next lookup takes the map of these mounts (nothing allocated here: a world in an arena mounts too).
    mountsDirty_ = true;
    foundNow_ = nullptr;
}

bool ResourceManager::caching() const {
    // Never in a world built inside an arena (the machine's search, docs/TAS.md « États sauvegardés »): its allocations
    // must stay those of its steps, whatever the time.
    return cacheable_ && heap::t_current == nullptr;
}

std::optional<fs::path> ResourceManager::lookUp(const std::string& rel) const {
    if (rel.empty() || !Paths::isSafeRelative(rel)) return std::nullopt;
    ++fileLookups_;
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

const ResourceManager::Found* ResourceManager::find(const std::string& rel) const {
    // 2.145 (docs/PERFORMANCE.md « Le HUD d'un raid »): a path found is kept kResolveKeepNs for these mounts. Before,
    // every texture asked for (each icon of the HUD, at every frame) asked the file system where its file was.
    const uint64_t now = SDL_GetTicksNS();
    if (now - foundSince_ >= kResolveKeepNs) {
        found_.clear();
        foundNow_ = nullptr;
        foundSince_ = now;
    }
    if (mountsDirty_) {
        mountsKey_.clear();
        for (const fs::path& m : mounts_) mountsKey_.append(Paths::toUtf8(m)).push_back('\n');
        mountsDirty_ = false;
    }
    if (!foundNow_) foundNow_ = &found_[mountsKey_];
    if (auto it = foundNow_->find(rel); it != foundNow_->end()) return &it->second;
    std::optional<fs::path> hit = lookUp(rel);
    if (!hit) return nullptr;  // never kept: a file written meanwhile (a download, the Studio) is found at once
    Found f;
    f.utf8 = Paths::toUtf8(*hit);
    f.path = std::move(*hit);
    return &foundNow_->insert_or_assign(rel, std::move(f)).first->second;
}

bool ResourceManager::exists(const std::string& rel) const {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (!caching()) return lookUp(rel).has_value();
    return find(rel) != nullptr;
}

std::optional<fs::path> ResourceManager::resolve(const std::string& rel) const {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (!caching()) return lookUp(rel);
    if (const Found* f = find(rel)) return f->path;
    return std::nullopt;
}

// ------------------------------------------------------------------- 2.149: images replaced for the display

const ResourceManager::Found* ResourceManager::overrideOf(const std::string& rel) const {
    if (overrideFound_.empty()) return nullptr;
    auto it = overrideFound_.find(rel);
    return it == overrideFound_.end() ? nullptr : &it->second;
}

std::optional<fs::path> ResourceManager::displayPath(const std::string& rel) const {
    if (const Found* o = overrideOf(rel)) return o->path;
    if (!caching()) return lookUp(rel);
    if (const Found* f = find(rel)) return f->path;
    return std::nullopt;
}

std::optional<fs::path> ResourceManager::resolveDisplay(const std::string& rel) const {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    return displayPath(rel);
}

int ResourceManager::scaleOf(const std::string& rel) const {
    const Found* o = overrideOf(rel);
    return o ? o->scale : 1;
}

int ResourceManager::displayScale(const std::string& rel) const {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    return scaleOf(rel);
}

// ------------------------------------------------------------------- 2.151: high-resolution replacements

SDL_Surface* ResourceManager::downscaleArea(SDL_Surface* src, int factor) {
    if (!src || factor < 1) return nullptr;
    SDL_Surface* in = src->format == SDL_PIXELFORMAT_RGBA32 ? src : SDL_ConvertSurface(src, SDL_PIXELFORMAT_RGBA32);
    if (!in) return nullptr;
    const int w = in->w / factor, h = in->h / factor;
    SDL_Surface* out = w > 0 && h > 0 ? SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32) : nullptr;
    if (out && SDL_LockSurface(in)) {
        if (SDL_LockSurface(out)) {
            const auto* sp = static_cast<const uint8_t*>(in->pixels);
            auto* dp = static_cast<uint8_t*>(out->pixels);
            const uint32_t n = static_cast<uint32_t>(factor * factor);
            for (int y = 0; y < h; ++y) {
                uint8_t* d = dp + static_cast<size_t>(y) * static_cast<size_t>(out->pitch);
                for (int x = 0; x < w; ++x, d += 4) {
                    // The colours weighed by their opacity (a transparent texel's colour counts for nothing), the
                    // opacity averaged: a smooth edge keeps its colour, never a dark fringe.
                    uint32_t r = 0, g = 0, b = 0, a = 0;
                    for (int j = 0; j < factor; ++j) {
                        const uint8_t* q = sp + static_cast<size_t>(y * factor + j) * static_cast<size_t>(in->pitch) + static_cast<size_t>(x * factor) * 4;
                        for (int i = 0; i < factor; ++i, q += 4) {
                            r += q[0] * q[3];
                            g += q[1] * q[3];
                            b += q[2] * q[3];
                            a += q[3];
                        }
                    }
                    if (a == 0) {
                        d[0] = d[1] = d[2] = d[3] = 0;
                        continue;
                    }
                    d[0] = static_cast<uint8_t>((r + a / 2) / a);
                    d[1] = static_cast<uint8_t>((g + a / 2) / a);
                    d[2] = static_cast<uint8_t>((b + a / 2) / a);
                    d[3] = static_cast<uint8_t>((a + n / 2) / n);
                }
            }
            SDL_UnlockSurface(out);
        } else {
            SDL_DestroySurface(out);
            out = nullptr;
        }
        SDL_UnlockSurface(in);
    } else if (out) {
        SDL_DestroySurface(out);
        out = nullptr;
    }
    if (in != src) SDL_DestroySurface(in);
    return out;
}

SDL_Surface* ResourceManager::decodeAt(const std::string& path, int fileScale, int keep) {
    SDL_Surface* s = IMG_Load(path.c_str());
    if (!s || fileScale <= 1 || keep >= fileScale || keep < 1) return s;
    // Off, or beyond Auto's budget: the ×2 / ×4 file read at ×1 here (a worker in the game), once.
    SDL_Surface* reduced = downscaleArea(s, fileScale / keep);
    SDL_DestroySurface(s);
    return reduced;
}

std::pair<int, int> ResourceManager::fileSize(const std::string& key, const std::string& path, int fileScale) const {
    if (auto it = textures_.find(key); it != textures_.end() && it->second)
        return {static_cast<int>(it->second->width()) * fileScale, static_cast<int>(it->second->height()) * fileScale};
    int w = 0, h = 0;
    if (pngSize(Paths::fromUtf8(path), w, h)) return {w, h};
    return {0, 0};
}

void ResourceManager::setMaxTextureSide(int side) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    maxTextureSide_ = side > 0 ? side : hires::kCommonSide;
}

int ResourceManager::decideScale(const std::string& key, int fileScale, int w, int h) {
    if (fileScale <= 1 || hiresMode_ == hires::Mode::Off) return 1;
    // 2.154: a card that holds less than this file's side (an older one: 8192) takes it at the largest scale it holds.
    int fit = fileScale;
    while (fit > 1 && std::max(w, h) / (fileScale / fit) > maxTextureSide_) fit /= 2;
    if ((hiresMode_ == hires::Mode::On && !shortOfMemory_) || fit == 1) return fit;
    if (hiresReserved_.count(key)) return fit;  // decided already for a job of the same file
    // Auto: the high-resolution images holding pixels, those being read, and this one, within the budget.
    const uint64_t bytes = static_cast<uint64_t>(w / (fileScale / fit)) * static_cast<uint64_t>(h / (fileScale / fit)) * 4u;
    if (Texture::hiresBytes() + hiresReservedBytes_ + bytes > hiresBudget_) return 1;
    hiresReserved_[key] = bytes;
    hiresReservedBytes_ += bytes;
    return fit;
}

void ResourceManager::releaseReserve(const std::string& key) {
    auto it = hiresReserved_.find(key);
    if (it == hiresReserved_.end()) return;
    hiresReservedBytes_ -= std::min(hiresReservedBytes_, it->second);
    hiresReserved_.erase(it);
}

ResourceManager::Decoded ResourceManager::makeJob(const std::string& key, const std::string& path, const std::string& rel, bool pixelArt,
                                                  int fileScale) {
    Decoded job;
    job.key = key;
    job.path = path;
    job.rel = rel;
    job.pixelArt = pixelArt;
    job.scale = std::max(1, fileScale);
    const auto [w, h] = fileSize(key, path, job.scale);
    job.keep = job.scale > 1 ? decideScale(key, job.scale, w, h) : 1;
    job.epoch = hiresEpoch_;
    return job;
}

void ResourceManager::setHiresMode(hires::Mode mode) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (mode == hiresMode_) return;
    hiresMode_ = mode;
    // What was decided before is no longer: the jobs under way are not given (hiresEpoch_), and every texture of a ×2 / ×4
    // file whose pixels are not at the scale the mode now gives is read again in place (Auto: those reduced to ×1 get
    // their chance again; those already at their own scale stay).
    ++hiresEpoch_;
    hiresReserved_.clear();
    hiresReservedBytes_ = 0;
    std::vector<std::pair<std::string, TexturePtr>> redo;
    for (const auto& [key, t] : textures_) {
        const size_t bar = key.rfind('|');
        if (!t || bar == std::string::npos) continue;
        auto fs = fileScale_.find(key.substr(0, bar));
        if (fs == fileScale_.end() || fs->second <= 1) continue;
        if (!t->loaded()) {
            forgetDecoded(key);  // read when it is next drawn, at the new mode's scale
            continue;
        }
        const bool own = t->scale() > 1;
        const bool stays = mode == hires::Mode::Off ? !own : own;
        if (!stays) redo.emplace_back(key, t);
    }
    for (const auto& [key, t] : redo) {
        const size_t bar = key.rfind('|');
        const std::string file = key.substr(0, bar);
        reloadInPlace(t, key, file, t->source(), key.compare(bar, std::string::npos, "|p") == 0, fileScale_[file]);
    }
    if (!redo.empty()) Log::info("Textures haute résolution : {} image(s) relue(s)", redo.size());
}

void ResourceManager::setShortOfMemory(bool shortOf) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (shortOf == shortOfMemory_) return;
    shortOfMemory_ = shortOf;
    if (hiresMode_ != hires::Mode::On) return;
    Log::info("Textures haute résolution : {}", shortOf ? "mémoire du PC presque pleine, limitées comme en Auto" : "mémoire de nouveau disponible");
    if (shortOf) keepToBudget();
}

void ResourceManager::keepToBudget() {
    // The images holding ×2 / ×4 pixels beyond Auto's budget: read again in place by a worker, the largest first, as a
    // change of the mode does (each decided again: ×1 beyond the budget).
    std::vector<std::pair<std::string, TexturePtr>> held;
    for (const auto& [key, t] : textures_)
        if (t && t->loaded() && t->scale() > 1 && key.rfind('|') != std::string::npos) held.emplace_back(key, t);
    std::sort(held.begin(), held.end(), [](const auto& a, const auto& b) { return a.second->bytes() > b.second->bytes(); });
    uint64_t total = Texture::hiresBytes();
    size_t redone = 0;
    for (const auto& [key, t] : held) {
        if (total <= hiresBudget_) break;
        const size_t bar = key.rfind('|');
        const std::string file = key.substr(0, bar);
        const auto fs = fileScale_.find(file);
        if (fs == fileScale_.end() || fs->second <= 1) continue;
        total -= std::min(total, t->bytes());
        releaseReserve(key);
        reloadInPlace(t, key, file, t->source(), key.compare(bar, std::string::npos, "|p") == 0, fs->second);
        ++redone;
    }
    if (redone > 0) Log::info("Textures haute résolution : {} image(s) relue(s) à ×1 (mémoire du PC presque pleine)", redone);
}

void ResourceManager::setHiresBudget(uint64_t bytes) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    hiresBudget_ = bytes;
}

size_t ResourceManager::reducedTextures() const {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    size_t n = 0;
    for (const auto& [key, t] : textures_) {
        if (!t || !t->loaded() || t->scale() > 1) continue;
        const size_t bar = key.rfind('|');
        if (bar == std::string::npos) continue;
        auto fs = fileScale_.find(key.substr(0, bar));
        if (fs != fileScale_.end() && fs->second > 1) ++n;
    }
    return n;
}

void ResourceManager::forgetDecoded(const std::string& key) {
    releaseReserve(key);  // 2.151: what it held of Auto's budget
    for (auto it = uploads_.begin(); it != uploads_.end();) {
        if (it->key != key) {
            ++it;
            continue;
        }
        if (it->texture) SDL_DestroyTexture(it->texture);
        SDL_DestroySurface(it->surface);
        it = uploads_.erase(it);
    }
    if (!prefetcher_) return;
    Prefetcher& p = *prefetcher_;
    std::lock_guard<std::mutex> l(p.m);
    for (auto it = p.queue.begin(); it != p.queue.end();) {
        if (it->key != key) {
            ++it;
            continue;
        }
        SDL_DestroySurface(it->surface);
        it = p.queue.erase(it);
    }
    for (auto it = p.done.begin(); it != p.done.end();) {
        if (it->key != key) {
            ++it;
            continue;
        }
        p.doneBytes -= std::min(p.doneBytes, Prefetcher::bytesOf(it->surface));
        SDL_DestroySurface(it->surface);
        it = p.done.erase(it);
    }
    // A worker on it now: its result lands in `done` under a key no texture is filed under any more; cached as it is
    // and released after the grace (its pixels are still those of its own file).
}

void ResourceManager::reloadInPlace(const TexturePtr& t, const std::string& key, const std::string& path, const std::string& rel,
                                    bool pixelArt, int scale) {
    if (!t || t == missing_) return;
    // Made off this thread and waiting for the old file's pixels (finishDeferred): read from the new file instead.
    for (auto it = deferred_.begin(); it != deferred_.end();) {
        if (it->texture != t) {
            ++it;
            continue;
        }
        SDL_DestroySurface(it->surface);
        it = deferred_.erase(it);
    }
    const bool held = t->loaded();
    if (held) t->dropPixels();
    // 2.151: its logical size stays (a ×2 / ×4 file is the original's size times its scale): nothing drawn moves.
    t->expectScale(scale);
    t->setPixelSource(this);
    lazy_[t.get()] = Lazy{t, key, path, rel, pixelArt, -1.0, scale};
    if (!held || !renderer_ || offThread()) return;
    // Shown until now: its new pixels decoded at once by a worker (given by pumpPrefetch, or by its next draw).
    reloading_.insert(key);
    queueDecode(makeJob(key, path, rel, pixelArt, scale));
}

std::vector<std::string> ResourceManager::setDisplayOverrides(DisplayOverrides files) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    std::vector<std::string> changed;
    for (const auto& [rel, file] : overrides_) {
        auto it = files.find(rel);
        if (it == files.end() || it->second != file) changed.push_back(rel);
    }
    for (const auto& [rel, file] : files)
        if (!overrides_.count(rel)) changed.push_back(rel);
    if (changed.empty()) return changed;
    std::sort(changed.begin(), changed.end());
    // The file each changed path was drawn from until now.
    std::unordered_map<std::string, std::string> before;
    for (const std::string& rel : changed)
        if (std::optional<fs::path> p = displayPath(rel)) before[rel] = Paths::toUtf8(*p);
    {
        heap::ArenaOutside normalHeap;  // kept like the paths found (never in a savestate's arena)
        overrides_ = std::move(files);
        overrideFound_.clear();
        fileScale_.clear();
        for (const auto& [rel, file] : overrides_) {
            const int scale = hires::known(file.scale) ? file.scale : 1;
            overrideFound_[rel] = Found{file.file, Paths::toUtf8(file.file), scale};
            if (scale > 1) fileScale_[Paths::toUtf8(file.file)] = scale;
        }
        found_.clear();
        foundNow_ = nullptr;
    }
    ++displayEpoch_;
    for (const std::string& rel : changed) {
        const std::optional<fs::path> now = displayPath(rel);
        const std::string after = now ? Paths::toUtf8(*now) : std::string();
        auto b = before.find(rel);
        const std::string was = b == before.end() ? std::string() : b->second;
        for (const bool pixelArt : {true, false}) {
            const char* suffix = pixelArt ? "|p" : "|l";
            const std::string oldKey = was + suffix, newKey = after + suffix;
            TexturePtr t;
            if (!was.empty()) {
                forgetDecoded(oldKey);
                failedLoads_.erase(oldKey);
                if (auto it = textures_.find(oldKey); it != textures_.end()) {
                    t = it->second;
                    textures_.erase(it);
                    textureUsed_.erase(oldKey);
                }
            }
            if (after.empty()) {  // no file at all now (the original gone): left as it was
                if (t) textures_[oldKey] = t;
                continue;
            }
            failedLoads_.erase(newKey);
            // Another texture filed under the new file already (none in practice): its pixels read again too.
            if (auto it = textures_.find(newKey); it != textures_.end() && it->second && it->second != t)
                reloadInPlace(it->second, newKey, after, rel, pixelArt, scaleOf(rel));
            if (t) {
                reloadInPlace(t, newKey, after, rel, pixelArt, scaleOf(rel));
                textures_[newKey] = t;
                textureUsed_[newKey] = clock_;
            }
            if (pinned_.erase(oldKey)) pinned_.insert(newKey);
        }
        // The visible boxes and the sheets of the animations follow the file now drawn.
        if (!was.empty()) visibleCells_.erase(was);
        if (!after.empty()) visibleCells_.erase(after);
        for (auto& [key, set] : animations_)
            if (set && set->texturePath == rel) set->textureFile = after;
    }
    return changed;
}

size_t ResourceManager::reloadsPending(const std::vector<std::string>& rels) const {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    size_t n = 0;
    for (const std::string& rel : rels) {
        const std::optional<fs::path> p = displayPath(rel);
        if (!p) continue;
        const std::string file = Paths::toUtf8(*p);
        for (const char* suffix : {"|p", "|l"}) {
            const std::string key = file + suffix;
            if (!reloading_.count(key)) continue;
            auto it = textures_.find(key);
            if (it == textures_.end() || !it->second || it->second->loaded()) continue;  // given its pixels, or gone
            auto lz = lazy_.find(it->second.get());
            if (lz != lazy_.end() && lz->second.failedAt >= 0.0) continue;  // unreadable: not waited for
            ++n;
        }
    }
    return n;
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
        if (TexturePtr made = renderer_->textureFromSurface(d.surface, d.source, d.pixelArt, d.scale)) d.texture->adopt(*made);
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
    int fileScale = 1, keep = 1;
    {
        std::lock_guard<std::recursive_mutex> lock(mutex_);
        path = displayPath(rel);
        if (!path) return texture(rel, pixelArt);  // missing: the usual warning and checkerboard
        fileScale = scaleOf(rel);
        key = Paths::toUtf8(*path) + (pixelArt ? "|p" : "|l");
        if (auto it = textures_.find(key); it != textures_.end()) {
            textureUsed_[key] = clock_;
            return it->second;
        }
        if (recentlyFailed(key)) return missingTexture();
        // 2.143.1 (docs/PERFORMANCE.md « Mémoire et chargements »): a PNG handed out without its pixels, as on the owner's
        // thread (texture()): a raid's seven worlds built by a worker no longer decode every image at once, all of them
        // then sent to the graphics card in one frame (finishDeferred); each one is read when it is first drawn, or before
        // by the prefetch.
        int w = 0, h = 0;
        const bool sized = pngSize(*path, w, h);
        if (sized && fileScale > 1 && (w % fileScale != 0 || h % fileScale != 0)) fileScale = 1;  // never from a checked file
        if (lazyTextures_ && renderer_ && sized) {
            // 2.151: a ×2 / ×4 file: the original's logical size, its pixels read at the scale decided when drawn.
            TexturePtr t = std::make_shared<Texture>(nullptr, w / fileScale, h / fileScale, rel, fileScale);
            t->setPixelSource(this);
            lazy_[t.get()] = Lazy{t, key, Paths::toUtf8(*path), rel, pixelArt, -1.0, fileScale};
            textures_[key] = t;
            textureUsed_[key] = clock_;
            return t;
        }
        // Read now (not lazily): its scale decided now, nothing reserved (the tests that read every image at once).
        keep = fileScale;
        if (fileScale > 1 && sized) {
            keep = decideScale(key, fileScale, w, h);
            releaseReserve(key);
        }
    }
    SDL_Surface* s = decodeAt(Paths::toUtf8(*path), fileScale, keep);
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
    if (keep > 1 && (s->w % keep != 0 || s->h % keep != 0)) keep = 1;
    TexturePtr t = std::make_shared<Texture>(nullptr, s->w / keep, s->h / keep, rel, keep);
    deferred_.push_back({t, s, pixelArt, rel, keep});
    textures_[key] = t;
    textureUsed_[key] = clock_;
    return t;
}

TexturePtr ResourceManager::texture(const std::string& rel, bool pixelArt) {
    if (offThread()) {
        bool known = false;
        {
            std::lock_guard<std::recursive_mutex> lock(mutex_);
            known = displayPath(rel).has_value();
        }
        if (known) return textureOffThread(rel, pixelArt);
    }
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    std::optional<fs::path> path;
    int fileScale = 1;  // 2.151: a replacement's scale over the original
    if (!caching()) {
        path = displayPath(rel);
        fileScale = scaleOf(rel);
    } else if (const Found* found = overrideOf(rel) ? overrideOf(rel) : find(rel)) {
        // 2.145: the texture already made, found without asking the file system nor building its key anew (an icon of
        // the HUD, at every frame).
        keyScratch_.assign(found->utf8).append(pixelArt ? "|p" : "|l");
        if (auto it = textures_.find(keyScratch_); it != textures_.end()) {
            if (auto used = textureUsed_.find(keyScratch_); used != textureUsed_.end()) used->second = clock_;
            else textureUsed_[keyScratch_] = clock_;
            if (!deferred_.empty() && !offThread()) fillDeferred(it->second);
            return it->second;
        }
        path = found->path;
        fileScale = found->scale;
    }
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
    const bool sized = pngSize(*path, w, h);
    if (sized && fileScale > 1 && (w % fileScale != 0 || h % fileScale != 0)) fileScale = 1;  // never from a checked file
    if (lazyTextures_ && sized) {
        // 2.151: a ×2 / ×4 file keeps the original's logical size; its pixels are read at the scale decided when drawn.
        TexturePtr t = std::make_shared<Texture>(nullptr, w / fileScale, h / fileScale, rel, fileScale);
        t->setPixelSource(this);
        lazy_[t.get()] = Lazy{t, key, Paths::toUtf8(*path), rel, pixelArt, -1.0, fileScale};
        textures_[key] = t;
        textureUsed_[key] = clock_;
        return t;
    }
    PERF_SCOPE("Chargement d'une texture");
    const int keep = fileScale > 1 && sized ? decideScale(key, fileScale, w, h) : 1;
    SDL_Surface* s = decodeAt(Paths::toUtf8(*path), fileScale, keep);
    releaseReserve(key);
    if (!s) {
        noteFailedLoad(key, rel);
        return missingTexture();
    }
    TexturePtr t = renderer_->textureFromSurface(s, rel, pixelArt, keep);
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
        if (caching())  // 2.145: one already read, found without a path built (a menu's Nova, at every frame)
            if (const Found* f = find(rel))
                if (auto it = animations_.find(f->utf8); it != animations_.end()) {
                    animationUsed_[f->utf8] = clock_;
                    return it->second;
                }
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
    if (auto file = displayPath(set->texturePath)) set->textureFile = Paths::toUtf8(*file);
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

ResourceManager::VisibleCells ResourceManager::readVisibleCells(SDL_Surface* loaded, int frameW, int frameH, int scale) {
    VisibleCells vc;
    vc.frameW = frameW;
    vc.frameH = frameH;
    if (!loaded || frameW <= 0 || frameH <= 0) return vc;
    // 2.151: a ×2 / ×4 sheet read at its scale: its frames that many texels on each side, the boxes told in the frame's
    // logical pixels (the texels seen, rounded outward).
    const int k = std::max(1, scale);
    const int logicalW = frameW, logicalH = frameH;
    frameW *= k;
    frameH *= k;
    // 2.143.1: a sheet decoded as RGBA already (the worker converts the large ones) is read as it is, not copied.
    SDL_Surface* s = loaded->format == SDL_PIXELFORMAT_RGBA32 ? loaded : SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_RGBA32);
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
            if (x1 >= x0 && y1 >= y0) {
                const int lx0 = x0 / k, ly0 = y0 / k;
                const int lx1 = std::min(logicalW, (x1 + k) / k), ly1 = std::min(logicalH, (y1 + k) / k);
                vc.cells[static_cast<size_t>(cy * cols + cx)] = {static_cast<float>(lx0), static_cast<float>(ly0), static_cast<float>(lx1 - lx0),
                                                                static_cast<float>(ly1 - ly0)};
            }
        }
    if (s != loaded) SDL_DestroySurface(s);
    return vc;
}

Rect ResourceManager::visibleBox(const AnimationSet& set, const Rect& src) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (set.textureFile.empty() || set.frameWidth <= 0 || set.frameHeight <= 0) return {};
    auto it = visibleCells_.find(set.textureFile);  // read each frame: no string built for it
    if (it == visibleCells_.end() || it->second.frameW != set.frameWidth || it->second.frameH != set.frameHeight) {
        // 2.143: read by the prefetch with the sheet's pixels when it was asked for (prefetchAnimation), else here.
        // 2.143.1: in the game, never here (a boss's sheet of 4096 × 1792 read and copied at a draw: up to seconds on a
        // PC short of memory, counted by no action): a worker reads them with the sheet; empty (the whole frame) meanwhile.
        if (!drawWaits_ && renderer_ && !offThread()) {
            Decoded job = makeJob(set.textureFile + "|p", set.textureFile, set.texturePath, true, scaleOf(set.texturePath));  // as animation() asks for its sheet
            job.frameW = set.frameWidth;
            job.frameH = set.frameHeight;
            queueDecode(std::move(job));
            return {};
        }
        PERF_SCOPE("Lecture des boîtes visibles d'une planche");
        SDL_Surface* loaded = IMG_Load(set.textureFile.c_str());
        it = visibleCells_.insert_or_assign(set.textureFile, readVisibleCells(loaded, set.frameWidth, set.frameHeight, scaleOf(set.texturePath))).first;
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
    b.pinned = pinned_.size();
    // 2.143.1: the pixels on the processor's side: a world's worker's (deferred_), being sent in pieces, decoded and waiting.
    auto surfaceBytes = [](const SDL_Surface* sf) {
        return sf ? static_cast<uint64_t>(sf->h > 0 ? sf->h : 0) * static_cast<uint64_t>(sf->pitch > 0 ? sf->pitch : 0) : 0u;
    };
    for (const Deferred& d : deferred_) b.decodedBytes += surfaceBytes(d.surface);
    for (const Upload& u : uploads_) b.decodedBytes += surfaceBytes(u.surface);
    b.sending = uploads_.size();
    for (const auto& [file, vc] : visibleCells_) b.boxesBytes += vc.cells.size() * sizeof(Rect) + file.size() + sizeof(VisibleCells);
    if (prefetcher_) {
        std::lock_guard<std::mutex> l(prefetcher_->m);
        b.decodedBytes += prefetcher_->doneBytes;
        b.queued = prefetcher_->queue.size();
        b.decoding = prefetcher_->busy.size();
    }
    for (const auto& [name, t] : textures_) {
        if (!t) continue;
        // 2.143: handed out without its pixels (never drawn yet): it weighs nothing.
        if (!t->loaded()) {
            ++b.waiting;
            continue;
        }
        const uint64_t bytes = t->bytes();
        b.textureBytes += bytes;
        if (t->scale() > 1) {
            ++b.hires;
            b.hiresBytes += bytes;
        } else if (!fileScale_.empty()) {
            const size_t bar = name.rfind('|');
            if (bar != std::string::npos)
                if (auto fs = fileScale_.find(name.substr(0, bar)); fs != fileScale_.end() && fs->second > 1) ++b.reduced;
        }
        if (top == 0) continue;
        // The `top` largest, kept sorted (a few entries: an insertion).
        auto at = std::find_if(b.biggest.begin(), b.biggest.end(), [&](const Budget::Item& i) { return i.bytes() < bytes; });
        if (at == b.biggest.end() && b.biggest.size() >= top) continue;
        b.biggest.insert(at, {t->source().empty() ? name : t->source(), t->pixelWidth(), t->pixelHeight()});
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
        // 2.143.1: a small image (an icon, a tile) kept longer when nobody holds it (smallGrace_); a pinned one (the
        // zone shown, its bosses' phases to come) kept as if held.
        const bool small = it->second && it->second->bytes() <= smallMaxBytes_;
        const double grace = small && smallGrace_ > graceSeconds ? smallGrace_ : graceSeconds;
        if (it->second.use_count() > 1 || pinned_.count(it->first)) {
            used = nowSeconds;
        } else if (nowSeconds - used >= grace) {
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
            if (!t || !t->loaded() || t->bytes() < idlePixelsMinBytes || t.use_count() <= 1 || pinned_.count(key)) continue;
            if (static_cast<double>(clock - std::min(clock, t->usedAt())) < idlePixelsSeconds) continue;
            const size_t bar = key.rfind('|');
            if (bar == std::string::npos || t->source().empty() || t->source().front() == '<') continue;
            bool waiting = false;
            for (const Deferred& d : deferred_) waiting = waiting || d.texture == t;
            if (waiting) continue;
            dropToLazy(key, t);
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

void ResourceManager::dropToLazy(const std::string& key, const TexturePtr& t) {
    const size_t bar = key.rfind('|');
    t->dropPixels();
    // 2.151: read again at the scale decided then (a ×2 / ×4 file: Auto's budget may have room again).
    const auto fs = fileScale_.find(key.substr(0, bar));
    const int scale = fs == fileScale_.end() ? 1 : fs->second;
    t->expectScale(scale);
    t->setPixelSource(this);
    lazy_[t.get()] = Lazy{t, key, key.substr(0, bar), t->source(), key.compare(bar, std::string::npos, "|p") == 0, -1.0, scale};
}

bool ResourceManager::pendingFor(const std::string& key) const {
    for (const Upload& u : uploads_)
        if (u.key == key) return true;
    if (!prefetcher_) return false;
    std::lock_guard<std::mutex> l(prefetcher_->m);
    if (prefetcher_->busy.count(key)) return true;
    for (const Decoded& d : prefetcher_->queue)
        if (d.key == key) return true;
    for (const Decoded& d : prefetcher_->done)
        if (d.key == key) return true;
    return false;
}

size_t ResourceManager::releaseSmall() {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (smallDraw_ > 0 || smallAsked_.empty() || !renderer_ || offThread()) return 0;
    size_t given = 0;
    for (auto it = smallAsked_.begin(); it != smallAsked_.end();) {
        auto t = textures_.find(*it);
        if (t == textures_.end() || !t->second) {  // released meanwhile
            it = smallAsked_.erase(it);
            continue;
        }
        const TexturePtr& tex = t->second;
        if (!tex->loaded()) {  // still being read (kept for a next call), or no longer read anywhere (forgotten)
            it = pendingFor(*it) ? std::next(it) : smallAsked_.erase(it);
            continue;
        }
        const size_t bar = it->rfind('|');
        if (bar != std::string::npos && !tex->source().empty() && tex->source().front() != '<' && !pinned_.count(*it)) {
            bool waiting = false;
            for (const Deferred& d : deferred_) waiting = waiting || d.texture == tex;
            if (!waiting) {
                dropToLazy(*it, tex);
                ++given;
            }
        }
        it = smallAsked_.erase(it);
    }
    return given;
}

size_t ResourceManager::smallHeld() const {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    return smallAsked_.size();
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
    if (!drawWaits_) {
        // 2.143.1 (the game): never read nor waited for here. A worker decodes it (first in its queue: drawn now), the
        // next frames give it to the graphics card (pumpPrefetch, within its budget); nothing is drawn meanwhile.
        if (hurry(l.key)) return;
        if (smallDraw_ > 0) {
            // 2.236.1: drawn small (the pause map): read at ×1, no part of Auto's budget, given back once drawn
            // (releaseSmall). One the game had queued already keeps its own job (only moved first), and stays.
            Decoded job;
            job.key = l.key;
            job.path = l.path;
            job.rel = l.rel;
            job.pixelArt = l.pixelArt;
            job.scale = std::max(1, l.scale);
            job.keep = 1;
            job.epoch = hiresEpoch_;
            if (!pendingFor(l.key)) smallAsked_.insert(l.key);
            queueDecode(std::move(job), true);
            return;
        }
        Decoded job = makeJob(l.key, l.path, l.rel, l.pixelArt, l.scale);
        job.wanted = true;
        queueDecode(std::move(job), true);
        return;
    }
    // Automated checks, tests: the draw waits for its decoding (a capture is exact at its frame).
    Decoded d;
    bool prefetched = takePrefetched(l.key, d);
    if (prefetched && d.epoch != hiresEpoch_) {  // 2.151: decided before a change of « Textures haute résolution »
        SDL_DestroySurface(d.surface);
        d.surface = nullptr;
        prefetched = false;
    }
    std::optional<perf::Scope> scope;
    scope.emplace(prefetched ? "Envoi d'une texture préchargée" : "Chargement d'une texture");
    // 2.151: a ×2 / ×4 file read at the scale decided (its own, or reduced to ×1).
    const auto [fw, fh] = prefetched ? std::pair<int, int>{} : fileSize(l.key, l.path, l.scale);
    const int keep = prefetched ? d.keep : smallDraw_ > 0 ? 1 : decideScale(l.key, l.scale, fw, fh);
    if (smallDraw_ > 0 && !prefetched) smallAsked_.insert(l.key);  // 2.236.1 (as above)
    SDL_Surface* s = prefetched ? d.surface : decodeAt(l.path, l.scale, keep);
    if (prefetched && d.frameW > 0 && !visibleCells_.count(d.path)) visibleCells_.emplace(d.path, std::move(d.cells));
    TexturePtr made = s ? renderer_->textureFromSurface(s, l.rel, l.pixelArt, keep) : nullptr;
    if (s) SDL_DestroySurface(s);
    releaseReserve(l.key);
    if (!made) {
        noteFailedLoad(l.key, l.rel);
        l.failedAt = clock_;
        return;
    }
    failedLoads_.erase(l.key);
    reloading_.erase(l.key);
    // Never a const texture really (made by make_shared above): its pixels given in place, every holder sees them.
    const_cast<Texture&>(t).adopt(*made);
    t.setPixelSource(nullptr);
    lazy_.erase(it);
}

void ResourceManager::queueDecode(Decoded job, bool urgent) {
    if (!prefetcher_) {
        prefetcher_ = std::make_unique<Prefetcher>();
        Prefetcher& p = *prefetcher_;
        p.format = uploadFormat_;
        // Two workers (one on a PC of two cores at most): a zone's few big sheets decoded side by side.
        const unsigned cores = std::thread::hardware_concurrency();
        const int n = cores > 2 ? 2 : 1;
        for (int i = 0; i < n; ++i)
            p.workers.emplace_back(COSMIC_THREAD_BODY([&p] {
                for (;;) {
                    Decoded d;
                    {
                        std::unique_lock<std::mutex> l(p.m);
                        // 2.143.1: a job drawn now (wanted) never waits for room.
                        p.wake.wait(l, [&] {
                            return p.stop || (!p.queue.empty() && (p.doneBytes < Prefetcher::kMaxDoneBytes || p.queue.front().wanted));
                        });
                        if (p.stop) return;
                        d = std::move(p.queue.front());
                        p.queue.pop_front();
                        p.busy.insert(d.key);
                    }
                    try {
                        // 2.151: a ×2 / ×4 file reduced to ×1 here when so decided (Off, beyond Auto's budget).
                        d.surface = decodeAt(d.path, d.scale, d.keep);
                        // 2.143.1: a large image converted here to the format its pieces are sent in (no copy on the
                        // main thread); its visible boxes read from it as it is.
                        if (d.surface && Prefetcher::bytesOf(d.surface) >= kChunkedBytes && d.surface->format != p.format) {
                            SDL_Surface* c = SDL_ConvertSurface(d.surface, p.format);
                            SDL_DestroySurface(d.surface);
                            d.surface = c;
                        }
                        if (d.surface && d.frameW > 0) d.cells = readVisibleCells(d.surface, d.frameW, d.frameH, d.keep);
                    } catch (...) {  // out of memory: this one is read again when it is drawn
                        task::noteFailureQuietly(__FILE__, __LINE__);
                        if (d.surface) SDL_DestroySurface(d.surface);
                        d.surface = nullptr;
                    }
                    {
                        std::lock_guard<std::mutex> l(p.m);
                        p.busy.erase(d.key);
                        p.doneBytes += Prefetcher::bytesOf(d.surface);
                        // Drawn while it waited: given first.
                        if (d.wanted) p.done.push_front(std::move(d));
                        else p.done.push_back(std::move(d));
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
        for (auto it = p.queue.begin(); it != p.queue.end(); ++it)
            if (it->key == job.key) {
                if (job.frameW > 0) {  // asked again as an animation's sheet: its boxes read too
                    it->frameW = job.frameW;
                    it->frameH = job.frameH;
                }
                if (urgent && it != p.queue.begin()) {
                    Decoded moved = std::move(*it);
                    moved.wanted = true;
                    p.queue.erase(it);
                    p.queue.push_front(std::move(moved));
                } else if (urgent) {
                    it->wanted = true;
                }
                p.wake.notify_one();
                return;
            }
        if (urgent) {
            job.wanted = true;
            p.queue.push_front(std::move(job));
        } else {
            p.queue.push_back(std::move(job));
        }
    }
    p.wake.notify_one();
}

bool ResourceManager::hurry(const std::string& key) {
    for (auto u = uploads_.begin(); u != uploads_.end(); ++u)
        if (u->key == key) {
            u->wanted = true;
            if (u != uploads_.begin()) {
                Upload moved = std::move(*u);
                uploads_.erase(u);
                uploads_.push_front(std::move(moved));
            }
            return true;
        }
    if (!prefetcher_) return false;
    Prefetcher& p = *prefetcher_;
    std::lock_guard<std::mutex> l(p.m);
    if (p.busy.count(key)) return true;  // decoding now: given first when done (marked by queueDecode before)
    for (auto it = p.done.begin(); it != p.done.end(); ++it)
        if (it->key == key) {
            if (it != p.done.begin()) {
                Decoded moved = std::move(*it);
                moved.wanted = true;
                p.done.erase(it);
                p.done.push_front(std::move(moved));
            } else {
                it->wanted = true;
            }
            return true;
        }
    return false;  // queued (moved first by queueDecode) or nowhere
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
    // A worker on it: its decoding only is waited for (started earlier, it ends sooner than a new one). drawWaits_ only:
    // the automated checks and the tests (the game never waits at a draw, 2.143.1).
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

uint64_t ResourceManager::place(Decoded& d) {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (d.frameW > 0) {
        auto vc = visibleCells_.find(d.path);
        if (vc == visibleCells_.end() || vc->second.frameW != d.frameW || vc->second.frameH != d.frameH) visibleCells_.insert_or_assign(d.path, std::move(d.cells));
    }
    if (d.epoch != hiresEpoch_) {
        // 2.151: decided before « Textures haute résolution » changed: not given (a texture drawn meanwhile asks again).
        SDL_DestroySurface(d.surface);
        d.surface = nullptr;
        return 0;
    }
    auto it = textures_.find(d.key);
    if (!d.surface) {
        releaseReserve(d.key);
        // Not decoded (out of memory, a damaged file): a texture drawn meanwhile asks again a few seconds later
        // (givePixels), never at every frame.
        if (it != textures_.end() && it->second)
            if (auto lz = lazy_.find(it->second.get()); lz != lazy_.end() && d.wanted) {
                if (!failedLoads_.count(d.key)) Log::error("Image illisible : {}", d.rel);
                failedLoads_[d.key] = clock_;
                lz->second.failedAt = clock_;
            }
        return 0;
    }
    if (it != textures_.end() && it->second && it->second->loaded()) {
        SDL_DestroySurface(d.surface);  // given its pixels meanwhile
        d.surface = nullptr;
        releaseReserve(d.key);
        return 0;
    }
    for (const Upload& u : uploads_)
        if (u.key == d.key) {  // being sent already (decoded twice: its boxes asked later)
            SDL_DestroySurface(d.surface);
            d.surface = nullptr;
            return 0;
        }
    // 2.143.1: a large image (a boss's sheet: up to 28 Mo) is sent in pieces of rows, a few each frame (pumpPrefetch),
    // never whole in one frame; its texture gets its pixels with the last piece. Not for the checks (drawWaits_).
    if (!drawWaits_ && Prefetcher::bytesOf(d.surface) >= kChunkedBytes) {
        SDL_Surface* surface = d.surface;
        d.surface = nullptr;
        if (surface->format != uploadFormat_) {  // converted by its worker; else (should not happen) here
            SDL_Surface* c = SDL_ConvertSurface(surface, uploadFormat_);
            SDL_DestroySurface(surface);
            surface = c;
        }
        SDL_Texture* tex = surface ? SDL_CreateTexture(renderer_->sdl(), uploadFormat_, SDL_TEXTUREACCESS_STATIC, surface->w, surface->h) : nullptr;
        if (!tex) {
            if (surface) Log::error("Texture creation failed for {}: {}", d.rel, SDL_GetError());
            SDL_DestroySurface(surface);
            releaseReserve(d.key);
            return 0;  // tried again when it is drawn
        }
        const int scale = d.keep > 1 && surface->w % d.keep == 0 && surface->h % d.keep == 0 ? d.keep : 1;
        SDL_SetTextureScaleMode(tex, Renderer::scaleModeFor(d.pixelArt, scale));
        SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
        Upload u{d.key, d.rel, d.pixelArt, surface, tex, 0, d.wanted, scale};
        if (d.wanted) uploads_.push_front(std::move(u));
        else uploads_.push_back(std::move(u));
        ++chunkedUploads_;
        return 0;
    }
    const uint64_t bytes = Prefetcher::bytesOf(d.surface);
    TexturePtr made = renderer_->textureFromSurface(d.surface, d.rel, d.pixelArt, d.keep);
    SDL_DestroySurface(d.surface);
    d.surface = nullptr;
    releaseReserve(d.key);  // its bytes, if they are above ×1, now counted by Texture::hiresBytes
    if (!made) return 0;  // tried again when it is drawn
    if (it != textures_.end() && it->second) {
        // Handed out already without its pixels: given them in place (every holder sees them).
        it->second->adopt(*made);
        it->second->setPixelSource(nullptr);
        lazy_.erase(it->second.get());
        reloading_.erase(d.key);
        return bytes;
    }
    // Not asked for yet: cached as it is (released after the grace when nobody takes it, releaseUnused).
    textures_[d.key] = made;
    textureUsed_[d.key] = clock_;
    return bytes;
}

bool ResourceManager::sendPiece(Upload& u, uint64_t maxBytes, uint64_t& sent) {
    SDL_Surface* sf = u.surface;
    const int pitch = std::max(1, sf->pitch);
    const int rows = std::max(1, std::min(sf->h - u.row, static_cast<int>(maxBytes / static_cast<uint64_t>(pitch))));
    sent = static_cast<uint64_t>(rows) * static_cast<uint64_t>(pitch);
    const SDL_Rect rect{0, u.row, sf->w, rows};
    if (!SDL_UpdateTexture(u.texture, &rect, static_cast<const uint8_t*>(sf->pixels) + static_cast<size_t>(u.row) * static_cast<size_t>(pitch), pitch))
        Log::error("Texture update failed for {}: {}", u.rel, SDL_GetError());
    u.row += rows;
    ++piecesSent_;
    if (u.row < sf->h) return false;
    // The last piece: its texture given to every holder (or cached when nobody asked yet).
    TexturePtr made = std::make_shared<Texture>(u.texture, sf->w / u.scale, sf->h / u.scale, u.rel, u.scale);
    u.texture = nullptr;
    SDL_DestroySurface(u.surface);
    u.surface = nullptr;
    failedLoads_.erase(u.key);
    releaseReserve(u.key);
    auto it = textures_.find(u.key);
    if (it != textures_.end() && it->second) {
        if (!it->second->loaded()) {
            it->second->adopt(*made);
            it->second->setPixelSource(nullptr);
            lazy_.erase(it->second.get());
        }
        reloading_.erase(u.key);
        return true;
    }
    textures_[u.key] = made;
    textureUsed_[u.key] = clock_;
    return true;
}

size_t ResourceManager::deviceReset() {
    if (!renderer_ || offThread()) return 0;
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    for (auto u = uploads_.begin(); u != uploads_.end();) {
        if (u->texture) SDL_DestroyTexture(u->texture);
        u->texture = SDL_CreateTexture(renderer_->sdl(), uploadFormat_, SDL_TEXTUREACCESS_STATIC, u->surface->w, u->surface->h);
        if (!u->texture) {  // its holders still wait for it: decoded again when drawn
            Log::error("Texture creation failed for {}: {}", u->rel, SDL_GetError());
            SDL_DestroySurface(u->surface);
            releaseReserve(u->key);
            u = uploads_.erase(u);
            continue;
        }
        SDL_SetTextureScaleMode(u->texture, Renderer::scaleModeFor(u->pixelArt, u->scale));
        SDL_SetTextureBlendMode(u->texture, SDL_BLENDMODE_BLEND);
        u->row = 0;
        ++u;
    }
    size_t n = 0;
    for (const auto& [key, t] : textures_) {
        if (!t || !t->stale()) continue;
        const size_t bar = key.rfind('|');
        if (bar == std::string::npos) continue;
        // As releaseUnused gives an idle image's pixels back: read again at the scale decided then.
        t->dropPixels();
        const auto fs = fileScale_.find(key.substr(0, bar));
        const int scale = fs == fileScale_.end() ? 1 : fs->second;
        t->expectScale(scale);
        t->setPixelSource(this);
        lazy_[t.get()] = Lazy{t, key, key.substr(0, bar), t->source(), key.compare(bar, std::string::npos, "|p") == 0, -1.0, scale};
        ++n;
    }
    return n;
}

void ResourceManager::dropUploads() {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    for (Upload& u : uploads_) {
        if (u.texture) SDL_DestroyTexture(u.texture);
        SDL_DestroySurface(u.surface);
        releaseReserve(u.key);
    }
    uploads_.clear();
}

void ResourceManager::prefetchTexture(const std::string& rel, bool pixelArt, bool pin) {
    if (!renderer_ || offThread() || rel.empty()) return;
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    auto path = displayPath(rel);
    if (!path) return;
    const std::string key = Paths::toUtf8(*path) + (pixelArt ? "|p" : "|l");
    if (pin) pinned_.insert(key);
    if (auto it = textures_.find(key); it != textures_.end() && it->second && it->second->loaded()) return;
    queueDecode(makeJob(key, Paths::toUtf8(*path), rel, pixelArt, scaleOf(rel)));
}

void ResourceManager::prefetchAnimation(const std::string& rel, bool pin) {
    if (!renderer_ || offThread() || rel.empty() || !exists(rel)) return;
    AnimationSetPtr set = animation(rel);  // its JSON (a few kilobytes); its sheet handed out without its pixels
    if (!set || set->texturePath.empty()) return;
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    auto path = displayPath(set->texturePath);
    if (!path) return;
    const std::string key = Paths::toUtf8(*path) + "|p";  // as animation() asks for it
    if (pin) pinned_.insert(key);
    const auto cells = visibleCells_.find(Paths::toUtf8(*path));
    const bool boxesKnown = cells != visibleCells_.end() && cells->second.frameW == set->frameWidth && cells->second.frameH == set->frameHeight;
    const auto it = textures_.find(key);
    if (boxesKnown && it != textures_.end() && it->second && it->second->loaded()) return;
    Decoded job = makeJob(key, Paths::toUtf8(*path), set->texturePath, true, scaleOf(set->texturePath));
    if (!boxesKnown) {
        job.frameW = set->frameWidth;
        job.frameH = set->frameHeight;
    }
    queueDecode(std::move(job));
}

bool ResourceManager::pinTexture(const std::string& rel, bool pixelArt) {
    if (rel.empty()) return false;
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (auto path = displayPath(rel)) return pinned_.insert(Paths::toUtf8(*path) + (pixelArt ? "|p" : "|l")).second;
    return false;
}

void ResourceManager::unpinTexture(const std::string& rel, bool pixelArt) {
    if (rel.empty()) return;
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (auto path = displayPath(rel)) pinned_.erase(Paths::toUtf8(*path) + (pixelArt ? "|p" : "|l"));
}

void ResourceManager::unpinAll() {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    pinned_.clear();
}

size_t ResourceManager::pinnedCount() const {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    return pinned_.size();
}

void ResourceManager::prefetchSound(const std::string& rel) {
    if (!audio_ || offThread() || rel.empty() || !exists(rel)) return;
    const std::string p = soundPath(rel);
    if (!p.empty()) audio_->prefetch(p, true);
}

size_t ResourceManager::pumpPrefetch(double budgetMs) {
    if (offThread()) return 0;
    const uint64_t t0 = SDL_GetPerformanceCounter(), freq = std::max<uint64_t>(1, SDL_GetPerformanceFrequency());
    auto msSince = [freq](uint64_t from) { return static_cast<double>(SDL_GetPerformanceCounter() - from) * 1000.0 / static_cast<double>(freq); };
    constexpr double kMb = 1024.0 * 1024.0;
    // 2.143.1: within the budget, in this order: the pieces of an image drawn while it waits, a decoded image drawn
    // while it waited, the pieces of the image being sent, the next decoded image. At least one, whatever the budget.
    // 2.145: after the first, the next one only when it should end within what is left of the budget (its bytes at the
    // rate measured so far; a piece made smaller to fit): never several large uploads in a row in one frame.
    for (size_t n = 0;; ++n) {
        const double spent = msSince(t0);
        if (n > 0 && spent >= budgetMs) break;
        const double left = budgetMs - spent;
        std::lock_guard<std::recursive_mutex> lock(mutex_);
        Decoded d;
        bool decoded = false;
        if (prefetcher_ && (uploads_.empty() || !uploads_.front().wanted)) {
            Prefetcher& p = *prefetcher_;
            std::lock_guard<std::mutex> l(p.m);
            if (!p.done.empty() && (uploads_.empty() || p.done.front().wanted)) {
                // A large one only gets its texture here (its pixels go in pieces): never held back.
                const uint64_t bytes = Prefetcher::bytesOf(p.done.front().surface);
                if (n > 0 && bytes < kChunkedBytes && uploadMsPerMb_ * static_cast<double>(bytes) / kMb > left) break;
                d = std::move(p.done.front());
                p.done.pop_front();
                p.doneBytes -= std::min(p.doneBytes, Prefetcher::bytesOf(d.surface));
                decoded = true;
            }
        }
        if (decoded) {
            prefetcher_->wake.notify_all();
            PERF_SCOPE("Envoi d'une texture préchargée");
            const uint64_t s0 = SDL_GetPerformanceCounter();
            if (const uint64_t whole = place(d)) noteUpload(whole, msSince(s0));  // sent whole (a large one: pieces)
            continue;
        }
        if (uploads_.empty()) break;
        uint64_t piece = kPieceBytes;
        if (budgetMs > 0.0 && uploadMsPerMb_ > 0.0) {
            const double fit = (n == 0 ? budgetMs : left) / uploadMsPerMb_ * kMb;
            if (n > 0 && fit < static_cast<double>(kMinPieceBytes)) break;
            piece = static_cast<uint64_t>(std::clamp(fit, static_cast<double>(kMinPieceBytes), static_cast<double>(kPieceBytes)));
        }
        PERF_SCOPE("Envoi d'une texture préchargée");
        const uint64_t s0 = SDL_GetPerformanceCounter();
        uint64_t sent = 0;
        const bool last = sendPiece(uploads_.front(), piece, sent);
        noteUpload(sent, msSince(s0));
        if (last) uploads_.pop_front();
    }
    return prefetchPending();
}

void ResourceManager::noteUpload(uint64_t bytes, double ms) {
    if (bytes < (64u << 10)) return;  // an icon: its cost is the call's, not its bytes'
    const double sample = std::min(ms / (static_cast<double>(bytes) / (1024.0 * 1024.0)), 1000.0);
    uploadMsPerMb_ = uploadMsPerMb_ > 0.0 ? uploadMsPerMb_ * 0.75 + sample * 0.25 : sample;
}

size_t ResourceManager::prefetchPending() const {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    size_t n = uploads_.size();
    if (!prefetcher_) return n;
    std::lock_guard<std::mutex> l(prefetcher_->m);
    return n + prefetcher_->queue.size() + prefetcher_->busy.size() + prefetcher_->done.size();
}

void ResourceManager::clearCaches() {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    dropUploads();
    pinned_.clear();
    smallAsked_.clear();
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
    {
        heap::ArenaOutside normalHeap;  // 2.145: the paths found were kept on the normal heap (caching())
        found_.clear();
        foundNow_ = nullptr;
    }
    textureUsed_.clear();
    animationUsed_.clear();
    failedLoads_.clear();
    soundPaths_.clear();
    visibleCells_.clear();
    reloading_.clear();
    hiresReserved_.clear();
    hiresReservedBytes_ = 0;
}

}  // namespace cosmic
