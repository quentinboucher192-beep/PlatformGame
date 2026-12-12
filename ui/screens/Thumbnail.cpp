#include "ui/screens/Thumbnail.h"

#include <SDL3_image/SDL_image.h>

#include <algorithm>
#include <cstdio>
#include <system_error>

#include "engine/core/FileUtil.h"
#include "engine/core/Log.h"
#include "engine/core/Perf.h"
#include "engine/core/Tasks.h"
#include "engine/core/WorkerResult.h"
#include "game/GameServices.h"
#include "game/gameplay/GameRenderer.h"
#include "game/gameplay/GameWorld.h"

namespace cosmic {

std::shared_ptr<SDL_Surface> renderLevelThumbnailSurface(GameServices& g, const LevelData& level, const std::string& assetRoot,
                                                         const Vec2* focus) {
    Renderer& r = g.app.renderer();
    ResourceManager& res = g.app.resources();
    if (!assetRoot.empty()) res.pushMount(Paths::fromUtf8(assetRoot));
    std::shared_ptr<SDL_Surface> out;
    {
        ResourceManager::DrawWaitScope complete(res);  // 2.143.1: read back once: every image there
        WorldServices ws{res, g.app.audio(), g.content, nullptr, 0.0f, 1.0f};
        GameWorld world(ws, WorldMode::Editor);
        world.load(level);
        GameRenderer gr;
        gr.build(r, res, world);
        const int W = 480, H = 270;
        TexturePtr target = r.createTarget(W, H, true);
        if (target) {
            Vec2 c = focus ? *focus : world.respawnPoint() - Vec2{0, 40};
            WorldView view;
            view.scale = 1.0f;
            view.screenW = W;
            view.screenH = H;
            c.x = std::clamp(c.x, level.bounds.x + W * 0.5f, std::max(level.bounds.x + W * 0.5f, level.bounds.right() - W * 0.5f));
            c.y = std::clamp(c.y, level.bounds.y + H * 0.5f, std::max(level.bounds.y + H * 0.5f, level.bounds.bottom() - H * 0.5f));
            view.topLeft = {c.x - W * 0.5f, c.y - H * 0.5f};
            r.setTarget(target);
            // The renderer measures the screen through width()/height(); draw at target size.
            RenderOptions opt;
            opt.lighting = false;
            opt.editor = false;
            SDL_SetRenderDrawColor(r.sdl(), 0, 0, 0, 255);
            SDL_RenderClear(r.sdl());
            gr.render(r, res, world, view, 1.0f, opt);
            if (SDL_Surface* s = SDL_RenderReadPixels(r.sdl(), nullptr)) out.reset(s, SDL_DestroySurface);
            r.setTarget(nullptr);
        }
    }
    if (!assetRoot.empty()) res.popMount();
    return out;
}

std::vector<uint8_t> encodePng(SDL_Surface* s) {
    std::vector<uint8_t> out;
    if (!s) return out;
    SDL_IOStream* io = SDL_IOFromDynamicMem();
    if (io && IMG_SavePNG_IO(s, io, false)) {
        Sint64 size = SDL_GetIOSize(io);
        SDL_PropertiesID props = SDL_GetIOProperties(io);
        auto* mem = static_cast<uint8_t*>(SDL_GetPointerProperty(props, SDL_PROP_IOSTREAM_DYNAMIC_MEMORY_POINTER, nullptr));
        if (mem && size > 0) out.assign(mem, mem + size);
    }
    if (io) SDL_CloseIO(io);
    return out;
}

std::vector<uint8_t> renderLevelThumbnail(GameServices& g, const LevelData& level, const std::string& assetRoot,
                                          const Vec2* focus) {
    std::shared_ptr<SDL_Surface> s = renderLevelThumbnailSurface(g, level, assetRoot, focus);
    return encodePng(s.get());
}

TexturePtr textureFromPng(GameServices& g, const std::vector<uint8_t>& png) {
    if (png.empty()) return nullptr;
    SDL_IOStream* io = SDL_IOFromConstMem(png.data(), png.size());
    if (!io) return nullptr;
    SDL_Surface* s = IMG_Load_IO(io, true);
    if (!s) return nullptr;
    TexturePtr t = g.app.renderer().textureFromSurface(s, "<thumbnail>", true);
    SDL_DestroySurface(s);
    return t;
}

// ------------------------------------------------------------------------------------------------ LevelThumbnails

namespace {

/// The picture's version: a change of what renderLevelThumbnailSurface draws (its size, its options, the look of the tiles
/// it shows) changes it. 2.145.2: the only version in the picture's name (the game's own was there too: every update drew
/// every preview again, 26 to 94 ms each on the main thread of a slow PC, in the coop lobby's list).
constexpr const char* kPictureKind = "thumbnail-480x270-1";

/// A worker: the level's file read; its picture decoded from the cache folder when it is there, else the level parsed.
LevelThumbnails::Read readForThumbnail(const fs::path& levelFile, const fs::path& dir, const std::string& levelId) {
    LevelThumbnails::Read out;
    std::optional<std::vector<uint8_t>> bytes = FileUtil::readBinary(levelFile);
    if (!bytes || bytes->empty()) return out;
    if (!dir.empty()) {
        out.file = LevelThumbnails::fileName(levelId, *bytes);
        std::error_code ec;
        if (fs::is_regular_file(dir / out.file, ec))
            if (auto png = FileUtil::readBinary(dir / out.file); png && !png->empty())
                if (SDL_IOStream* io = SDL_IOFromConstMem(png->data(), png->size()))
                    if (SDL_Surface* s = IMG_Load_IO(io, true)) {
                        out.picture.reset(s, SDL_DestroySurface);
                        return out;
                    }
    }
    Json j = Json::parse(bytes->begin(), bytes->end(), nullptr, false);
    if (!j.is_discarded()) out.level = LevelData::fromJson(j);
    return out;
}

/// A worker: the picture written to the cache folder (through a temporary file: never a half-written picture), the
/// level's older pictures removed.
bool writeThumbnail(const std::shared_ptr<SDL_Surface>& s, const fs::path& dir, const std::string& file, const std::string& prefix) {
    std::vector<uint8_t> png = encodePng(s.get());
    if (png.empty()) return false;
    std::error_code ec;
    fs::create_directories(dir, ec);
    const fs::path tmp = dir / (file + ".tmp");
    if (!FileUtil::writeBinary(tmp, png)) return false;
    fs::rename(tmp, dir / file, ec);
    if (ec) {
        fs::remove(tmp, ec);
        return false;
    }
    for (const auto& e : fs::directory_iterator(dir, ec)) {
        const std::string name = Paths::toUtf8(e.path().filename());
        if (name != file && name.rfind(prefix, 0) == 0 && name.size() == file.size() && e.path().extension() == ".png") {
            std::error_code rm;
            fs::remove(e.path(), rm);
        }
    }
    return true;
}

}  // namespace

LevelThumbnails::LevelThumbnails(GameServices& g, fs::path cacheDir, size_t keep) : g_(g), dir_(std::move(cacheDir)), keep_(std::max<size_t>(1, keep)) {}

LevelThumbnails::~LevelThumbnails() { settle(); }

fs::path LevelThumbnails::defaultDir() { return Paths::userDir() / "cache" / "thumbnails"; }

std::string LevelThumbnails::fileName(const std::string& levelId, const std::vector<uint8_t>& levelBytes) {
    uint64_t h = 1469598103934665603ull;  // FNV-1a 64
    auto mix = [&h](const void* data, size_t n) {
        const auto* p = static_cast<const uint8_t*>(data);
        for (size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 1099511628211ull;
    };
    mix(levelBytes.data(), levelBytes.size());
    const std::string version = std::string("|") + kPictureKind;
    mix(version.data(), version.size());
    char hex[17];
    std::snprintf(hex, sizeof hex, "%016llx", static_cast<unsigned long long>(h));
    return FileUtil::slugify(levelId) + "_" + hex + ".png";
}

int LevelThumbnails::working() const {
    int n = 0;
    for (const auto& [id, e] : entries_) n += e.reading.valid() ? 1 : 0;
    return n;
}

LevelThumbnails::State LevelThumbnails::state(const std::string& levelId) const {
    auto it = entries_.find(levelId);
    return it == entries_.end() ? State::Unknown : it->second.state;
}

size_t LevelThumbnails::texturesKept() const {
    size_t n = 0;
    for (const auto& [id, e] : entries_) n += e.texture ? 1 : 0;
    return n;
}

void LevelThumbnails::settle() {
    for (auto& [id, e] : entries_)
        if (e.reading.valid()) e.reading.wait();
    for (auto& w : writing_)
        if (w.valid()) w.wait();
}

void LevelThumbnails::pump() {
    for (auto& [id, e] : entries_) {
        if (!e.reading.valid() || e.reading.wait_for(std::chrono::seconds(0)) != std::future_status::ready) continue;
        std::optional<Read> r = takeIfReady(e.reading, "Aperçu d'un niveau");
        if (r && r->picture) {
            // Read from the folder: only given to the graphics card here (480 × 270).
            e.texture = g_.app.renderer().textureFromSurface(r->picture.get(), "<thumbnail>", true);
            e.state = e.texture ? State::Ready : State::Missing;
            ++readFromCache_;
        } else if (r && r->level) {
            e.read = std::move(r);  // drawn at its turn (draw)
        } else {
            e.state = State::Missing;  // unreadable level (or the worker failed: told)
        }
    }
    for (auto it = writing_.begin(); it != writing_.end();) {
        if (it->valid() && it->wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
            ++it;
            continue;
        }
        if (it->valid()) (void)takeIfReady(*it, "Aperçu d'un niveau gardé sur le disque");
        it = writing_.erase(it);
    }
}

void LevelThumbnails::draw(const std::string& levelId, Entry& e) {
    PERF_SCOPE("Aperçu d'un niveau");
    Read r = std::move(*e.read);
    e.read.reset();
    std::shared_ptr<SDL_Surface> s = renderLevelThumbnailSurface(g_, *r.level, e.root);
    ++drawnHere_;
    if (s) e.texture = g_.app.renderer().textureFromSurface(s.get(), "<thumbnail>", true);
    e.state = e.texture ? State::Ready : State::Missing;
    if (s && !dir_.empty() && !r.file.empty()) {
        const std::string prefix = FileUtil::slugify(levelId) + "_";
        writing_.push_back(COSMIC_ASYNC([s, dir = dir_, file = r.file, prefix] { return writeThumbnail(s, dir, file, prefix); }));
    }
}

void LevelThumbnails::trim(const std::string& keepId) {
    // A level read but no longer asked for (the player went on to another one): not drawn, its data let go.
    const uint64_t frame = g_.app.frameIndex();
    for (auto it = entries_.begin(); it != entries_.end();) {
        if (it->first != keepId && it->second.read && it->second.used + 30 < frame) it = entries_.erase(it);
        else ++it;
    }
    // The pictures shown last kept; the others forgotten (read again from the folder when they come back).
    while (texturesKept() > keep_) {
        auto oldest = entries_.end();
        for (auto it = entries_.begin(); it != entries_.end(); ++it)
            if (it->second.texture && it->first != keepId && (oldest == entries_.end() || it->second.used < oldest->second.used)) oldest = it;
        if (oldest == entries_.end()) return;
        entries_.erase(oldest);
    }
}

TexturePtr LevelThumbnails::get(const std::string& levelId) {
    const uint64_t frame = g_.app.frameIndex();
    pump();
    auto it = entries_.find(levelId);
    if (it == entries_.end()) {
        const LevelEntry* le = g_.content.level(levelId);
        if (!le) {
            entries_[levelId].state = State::Missing;
            return nullptr;
        }
        if (working() >= 2) return nullptr;  // two levels read at a time: this one at a next frame
        Entry e;
        e.root = Paths::toUtf8(le->assetRoot);
        e.reading = COSMIC_ASYNC([file = le->path, dir = dir_, levelId] { return readForThumbnail(file, dir, levelId); });
        it = entries_.emplace(levelId, std::move(e)).first;
    }
    Entry& e = it->second;
    e.used = frame;
    if (e.state == State::Working && e.read && drawnAt_ != frame) {
        drawnAt_ = frame;
        draw(levelId, e);
    }
    trim(levelId);
    return e.texture;
}

}  // namespace cosmic
