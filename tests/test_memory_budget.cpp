// 2.143 (docs/PERFORMANCE.md « Mémoire et chargements »): the images of a raid kept in memory only while they are drawn.
//  * A texture asked for is read when it is first drawn (its size known at once, from its file).
//  * prefetch…: decoded off the main thread, given to the graphics card by pumpPrefetch(); a draw meanwhile waits only
//    for its own image; an animation's visible boxes read with its sheet, the same as read alone.
//  * An image held but not drawn for a while gives its pixels back, and gets them again when it is next drawn.
//  * The terrain: its chunks baked when drawn (the same image as baked ahead), released after they left the view.
//  * The reports: the largest textures, whole items within the room of a slot.

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/DiagState.h"
#include "engine/core/Diagnostics.h"
#include "engine/core/Json.h"
#include "engine/core/Scene.h"
#include "game/GameServices.h"
#include "game/online/HttpTransport.h"
#include "engine/rendering/Parallax.h"
#include "engine/rendering/Text.h"
#include "engine/resources/ResourceManager.h"
#include "game/levels/LevelData.h"
#include "game/levels/TerrainRenderer.h"
#include "tests/TestFramework.h"

using namespace cosmic;
namespace fs = std::filesystem;

namespace {

bool initHeadless(Application& app) {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 320;
    cfg.height = 180;
    cfg.vsync = false;
    return app.init(cfg);
}

/// Cosmic Online without a server: every request answered « not found ».
class NoServer final : public IHttpTransport {
public:
    HttpResponse perform(const HttpRequest&) override {
        HttpResponse r;
        r.status = 404;
        r.body = R"({"ok":false,"error":{"code":"NOT_FOUND","message":"NOT_FOUND"},"request_id":"t"})";
        return r;
    }
    const char* name() const override { return "fake"; }
};

/// A screen that draws nothing: the main loop runs (it stops without a scene).
class Blank final : public Scene {
public:
    void render(float) override {}
};

/// pumpPrefetch() between "frames" until nothing is left (5 s at most).
bool drain(ResourceManager& res) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (res.pumpPrefetch(3.0) > 0 && std::chrono::steady_clock::now() < end)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    return res.prefetchPending() == 0;
}

/// A strip of ground 60 chunks long (2 rows: 120 chunks, more than kMaxPrebaked), and a one-way platform.
LevelData longGround() {
    LevelData level;
    LevelObject ground;
    ground.id = "sol";
    ground.type = "solid";
    ground.layer = "main";
    ground.rect = {0.0f, 192.0f, 60.0f * 256.0f, 160.0f};
    ground.props = Json{{"material", "ruin_stone"}};
    level.objects.push_back(ground);
    LevelObject plat;
    plat.id = "pont";
    plat.type = "oneway";
    plat.layer = "main";
    plat.rect = {300.0f, 120.0f, 96.0f, 16.0f};
    level.objects.push_back(plat);
    return level;
}

/// The pixels of `layer` drawn by `t` with the view at `x` (world), on a target of the window's size cleared to `bg`;
/// `shown`: by renderStill().
std::vector<uint8_t> drawn(Renderer& r, TerrainRenderer& t, float x, const std::function<bool(const Rect&)>* shown = nullptr, Color bg = {10, 20, 30, 255}) {
    TexturePtr target = r.createTarget(320, 180, false);
    WorldView v;
    v.topLeft = {x, 80.0f};
    v.scale = 1.0f;
    v.screenW = 320;
    v.screenH = 180;
    r.setView(v);
    r.setTarget(target);
    SDL_SetRenderDrawColor(r.sdl(), bg.r, bg.g, bg.b, 255);
    SDL_RenderClear(r.sdl());
    if (shown) t.renderStill(r, "main", *shown);
    else t.render(r, "main");
    SDL_Surface* s = SDL_RenderReadPixels(r.sdl(), nullptr);
    r.setTarget(nullptr);
    std::vector<uint8_t> out;
    if (!s) return out;
    SDL_Surface* rgba = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(s);
    if (!rgba) return out;
    for (int y = 0; y < rgba->h; ++y) {
        const uint8_t* row = static_cast<const uint8_t*>(rgba->pixels) + static_cast<size_t>(y) * static_cast<size_t>(rgba->pitch);
        out.insert(out.end(), row, row + static_cast<size_t>(rgba->w) * 4u);
    }
    SDL_DestroySurface(rgba);
    return out;
}

}  // namespace

TEST_CASE("memory budget: a texture is read when it is first drawn, its size known at once") {
    Application app;
    CHECK(initHeadless(app));
    ResourceManager& res = app.resources();
    res.clearCaches();
    TexturePtr dust = res.texture("textures/fx/dust.png");
    CHECK(dust != nullptr);
    CHECK(dust->width() == 80 && dust->height() == 16);  // read from the file's header
    CHECK(!dust->loaded());
    ResourceManager::Budget b = res.budget();
    CHECK(b.textures == 1 && b.waiting == 1 && b.textureBytes == 0);
    // Drawn: its pixels read then, and it weighs.
    CHECK(dust->sdl() != nullptr);
    CHECK(dust->loaded());
    b = res.budget();
    CHECK(b.waiting == 0 && b.textureBytes == 80u * 16u * 4u);
    CHECK(b.biggest.size() == 1 && b.biggest[0].name == "textures/fx/dust.png" && b.biggest[0].bytes() == 80u * 16u * 4u);
    // Asked for again: the same texture.
    CHECK(res.texture("textures/fx/dust.png") == dust);
    // A file that does not exist: the checkerboard, drawn at once.
    TexturePtr none = res.texture("textures/fx/aucune_image_de_ce_nom.png");
    CHECK(none != nullptr && none->sdl() != nullptr);
    app.shutdown();
}

TEST_CASE("memory budget: a prefetched image is decoded off the main thread and given a few each frame") {
    Application app;
    CHECK(initHeadless(app));
    ResourceManager& res = app.resources();
    res.clearCaches();
    res.prefetchTexture("textures/tiles/basalt.png");
    res.prefetchTexture("textures/fx/aucune_image_de_ce_nom.png");  // unknown: ignored, nothing logged
    CHECK(drain(res));
    TexturePtr basalt = res.texture("textures/tiles/basalt.png");
    CHECK(basalt != nullptr && basalt->loaded());  // its pixels there before it is drawn
    CHECK(basalt->width() == 256 && basalt->height() == 64);
    CHECK(res.budget().textureBytes == 256u * 64u * 4u);
    // Drawn before its decoding ended: waits for it (or reads it), never twice in the cache.
    res.prefetchTexture("textures/fx/smoke.png");
    TexturePtr smoke = res.texture("textures/fx/smoke.png");
    CHECK(smoke != nullptr && smoke->sdl() != nullptr);
    CHECK(drain(res));
    CHECK(res.texture("textures/fx/smoke.png") == smoke && smoke->loaded());
    CHECK(res.textureCount() == 2);
    // Asked for while held without its pixels: given them in place (every holder sees them).
    TexturePtr spark = res.texture("textures/fx/spark.png");
    CHECK(!spark->loaded());
    res.prefetchTexture("textures/fx/spark.png");
    CHECK(drain(res));
    CHECK(spark->loaded());
    CHECK(res.textureCount() == 3);
    app.shutdown();
}

TEST_CASE("memory budget: an animation's visible boxes read with its prefetched sheet are those read alone") {
    Application app;
    CHECK(initHeadless(app));
    ResourceManager& res = app.resources();
    const char* rel = "animations/arena_doors.json";
    auto boxes = [&](const AnimationSet& set) {
        std::vector<Rect> out;
        std::vector<std::string> names;  // in the same order for both sets
        for (const auto& [name, clip] : set.clips) names.push_back(name);
        std::sort(names.begin(), names.end());
        for (const std::string& n : names) {
            const AnimationClip& clip = set.clips.at(n);
            for (int f = 0; f < clip.frameCount(); ++f) out.push_back(res.visibleBox(set, set.frameRect(clip, f)));
        }
        return out;
    };
    res.clearCaches();
    AnimationSetPtr alone = res.animation(rel);
    CHECK(alone != nullptr && !alone->clips.empty());
    const std::vector<Rect> read = boxes(*alone);
    alone.reset();
    res.clearCaches();
    res.prefetchAnimation(rel);
    CHECK(drain(res));
    AnimationSetPtr pre = res.animation(rel);
    CHECK(pre != nullptr && pre->texture && pre->texture->loaded());
    const std::vector<Rect> prefetched = boxes(*pre);
    CHECK(prefetched.size() == read.size());
    bool same = prefetched.size() == read.size();
    int seen = 0;
    for (size_t i = 0; same && i < read.size(); ++i) {
        same = read[i].x == prefetched[i].x && read[i].y == prefetched[i].y && read[i].w == prefetched[i].w && read[i].h == prefetched[i].h;
        seen += read[i].w > 0.0f;
    }
    CHECK(same);
    CHECK(seen > 0);
    app.shutdown();
}

TEST_CASE("memory budget: an image held but not drawn for a while gives its pixels back, read again when drawn") {
    Application app;
    CHECK(initHeadless(app));
    ResourceManager& res = app.resources();
    res.clearCaches();
    const size_t before = res.pixelsDropped();
    Texture::setUseClock(1000);
    TexturePtr held = res.texture("textures/tiles/basalt.png");
    TexturePtr drawnOften = res.texture("textures/fx/dust.png");
    CHECK(held->sdl() && drawnOften->sdl());
    // Not idle long enough, or too small: kept.
    Texture::setUseClock(1030);
    drawnOften->sdl();
    CHECK(res.releaseUnused(1030.0, 60.0, 45.0, 0) == 0);
    CHECK(held->loaded());
    Texture::setUseClock(1050);
    CHECK(res.releaseUnused(1050.0, 60.0, 45.0, 1u << 20) == 0);  // 64 Ko: under the size asked
    CHECK(held->loaded());
    // Idle for 50 s: its pixels given back; the one drawn 20 s ago keeps them. Nothing released from the cache.
    CHECK(res.releaseUnused(1050.0, 60.0, 45.0, 0) == 0);
    CHECK(!held->loaded() && drawnOften->loaded());
    CHECK(res.pixelsDropped() == before + 1);
    CHECK(held->width() == 256 && held->height() == 64);
    CHECK(res.budget().waiting == 1);
    // Drawn again: read again from its file, the same texture for every holder.
    CHECK(held->sdl() != nullptr && held->loaded());
    CHECK(res.texture("textures/tiles/basalt.png") == held);
    // Nobody holds it any more: released as before (after the grace), never given its pixels back first.
    held.reset();
    Texture::setUseClock(1200);
    CHECK(res.releaseUnused(1200.0, 60.0, 45.0, 0) == 1);
    CHECK(drawnOften->loaded() == false);  // held, idle 170 s
    CHECK(res.textureCount() == 1);
    Texture::setUseClock(0);
    app.shutdown();
}

TEST_CASE("memory budget: the terrain's chunks are baked when drawn, the same image, and released out of view") {
    Application app;
    CHECK(initHeadless(app));
    Renderer& r = app.renderer();
    ResourceManager& res = app.resources();
    const LevelData level = longGround();
    const size_t live0 = Texture::liveCount(Texture::Kind::Terrain);

    // Baked ahead (a menu's preview): every chunk up to kMaxPrebaked.
    TerrainRenderer ahead;
    ahead.setClockForTests(100.0);
    ahead.prepare(res, level);
    const size_t slots = ahead.chunkSlots();
    CHECK(slots == 120);
    while (ahead.bakeSome(r, 50.0) > 0) {}
    CHECK(ahead.chunkCount() == TerrainRenderer::kMaxPrebaked);

    // Built for a game: nothing baked until drawn.
    TerrainRenderer lazy;
    lazy.build(r, res, level);
    CHECK(lazy.chunkSlots() == slots);
    CHECK(lazy.chunkCount() == 0);
    lazy.setClockForTests(100.0);
    for (float x : {0.0f, 180.0f, 300.0f}) {
        const std::vector<uint8_t> a = drawn(r, ahead, x);
        const std::vector<uint8_t> b = drawn(r, lazy, x);
        CHECK(!a.empty() && a.size() == b.size());
        CHECK(std::memcmp(a.data(), b.data(), a.size()) == 0);  // the same pixels
    }
    // Only around the view: those drawn and a few next to them.
    const size_t near = lazy.chunkCount();
    CHECK(near >= 2 && near <= 12);
    CHECK(Texture::liveCount(Texture::Kind::Terrain) == live0 + ahead.chunkCount() + near);
    // The camera goes far: the chunks left behind kept a while (it may come back), then released.
    lazy.setClockForTests(101.0);
    drawn(r, lazy, 30.0f * 256.0f);
    CHECK(lazy.chunkCount() > near);
    lazy.setClockForTests(105.0);
    drawn(r, lazy, 30.0f * 256.0f);
    CHECK(lazy.chunkCount() <= 12);
    // Back where it was: baked again, the same image.
    lazy.setClockForTests(106.0);
    ahead.setClockForTests(106.0);
    const std::vector<uint8_t> a = drawn(r, ahead, 0.0f);
    const std::vector<uint8_t> b = drawn(r, lazy, 0.0f);
    CHECK(!a.empty() && a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size()) == 0);
    // Gone with the renderer.
    lazy.clear();
    ahead.clear();
    CHECK(Texture::liveCount(Texture::Kind::Terrain) == live0);
    app.shutdown();
}

TEST_CASE("memory budget (2.193): the terrain drawn once for the pause map: the baked image, nothing baked nor kept") {
    Application app;
    CHECK(initHeadless(app));
    Renderer& r = app.renderer();
    ResourceManager& res = app.resources();
    const LevelData level = longGround();
    TerrainRenderer baked, still;
    baked.build(r, res, level);
    still.build(r, res, level);
    const size_t live0 = Texture::liveCount(Texture::Kind::Terrain);
    const std::function<bool(const Rect&)> all = [](const Rect&) { return true; };
    const Color dark{10, 20, 30, 255}, pale{240, 200, 90, 255};
    for (float x : {0.0f, 180.0f, 300.0f}) {
        const std::vector<uint8_t> a = drawn(r, still, x, &all, dark), b = drawn(r, still, x, &all, pale);
        CHECK(still.chunkCount() == 0);
        CHECK(Texture::liveCount(Texture::Kind::Terrain) == live0 + baked.chunkCount());
        const std::vector<uint8_t> c = drawn(r, baked, x);
        CHECK(!a.empty() && a.size() == b.size() && a.size() == c.size());
        if (a.size() != b.size() || a.size() != c.size()) break;
        // A texel's alpha counts twice through a baked chunk (drawn into it, then with it): the see-through pixels (they
        // change with the background, without being it) are left out, the others the same (2: the blend's rounding).
        size_t opaque = 0, empty = 0, seeThrough = 0, wrong = 0;
        for (size_t i = 0; i < a.size(); i += 4) {
            const bool solid = std::memcmp(&a[i], &b[i], 3) == 0;
            const bool none = a[i] == dark.r && a[i + 1] == dark.g && a[i + 2] == dark.b;
            if (!solid && !none) {
                ++seeThrough;
                continue;
            }
            (solid ? opaque : empty) += 1;
            for (size_t j = 0; j < 3; ++j)
                if (std::abs(int(a[i + j]) - int(c[i + j])) > 2) {
                    ++wrong;
                    break;
                }
        }
        CHECK(wrong == 0);
        CHECK(opaque > 320u * 60u && empty > 320u * 40u);
        CHECK(seeThrough * 10 < a.size() / 4);
    }
    // Chunks baked already are drawn as they are: the very same pixels, none more baked, none less.
    const size_t held = baked.chunkCount();
    CHECK(held > 0);
    const std::vector<uint8_t> a = drawn(r, baked, 300.0f, &all), b = drawn(r, baked, 300.0f);
    CHECK(!a.empty() && a == b);
    CHECK(baked.chunkCount() == held);
    // Nothing where it is refused: the left half of the view only (the chunks up to x = 256, their margin included).
    const std::function<bool(const Rect&)> left = [](const Rect& w) { return w.x < 0.0f; };
    const std::vector<uint8_t> half = drawn(r, still, 0.0f, &left), whole = drawn(r, still, 0.0f, &all);
    size_t beyond = 0, before = 0;
    for (size_t y = 0; y < 180; ++y)
        for (size_t x = 0; x < 320; ++x) {
            const uint8_t* q = &half[(y * 320 + x) * 4];
            const bool none = q[0] == dark.r && q[1] == dark.g && q[2] == dark.b;
            if (x >= 256) beyond += !none;
            else before += std::memcmp(q, &whole[(y * 320 + x) * 4], 4) != 0;
        }
    CHECK(beyond == 0 && before == 0);
    CHECK(still.chunkCount() == 0);
    app.shutdown();
}

TEST_CASE("memory budget (2.238): what is drawn goes to the graphics card in queues of at most 2 048 images, the same pixels") {
    // docs/PERFORMANCE.md « Les envois à la carte graphique »: SDL's Direct3D 11 buffers are sized to the longest queue
    // sent; the pause map drew a whole world in one, then one per chunk, and the driver held a buffer for each.
    Application app;
    CHECK(initHeadless(app));
    Renderer& r = app.renderer();
    ResourceManager& res = app.resources();
    const LevelData level = longGround();
    TerrainRenderer still;
    still.build(r, res, level);
    const std::function<bool(const Rect&)> all = [](const Rect&) { return true; };
    std::vector<size_t> log;
    r.setBatchLog(&log);
    r.setMaxBatchVertices(0);  // as before 2.238: one queue for the whole picture
    const std::vector<uint8_t> before = drawn(r, still, 0.0f, &all);
    size_t longest = 0;
    for (size_t n : log) longest = std::max(longest, n);
    r.setMaxBatchVertices(Renderer::kMaxBatchVertices);
    log.clear();
    r.resetBatchStats();
    const std::vector<uint8_t> after = drawn(r, still, 0.0f, &all);
    CHECK(!before.empty() && before == after);
    // A world's worth of images (10 000): in queues of the bound, never one longer (an image is 6 vertices).
    TexturePtr target = r.createTarget(320, 180, false);
    log.clear();
    r.resetBatchStats();
    r.setTarget(target);
    for (int i = 0; i < 10000; ++i) r.fillRect({static_cast<float>(i % 300), static_cast<float>((i / 300) % 170), 2, 2}, Color{200, 40, 40, 255});
    r.setTarget(nullptr);
    r.setBatchLog(nullptr);
    CHECK(r.largestBatchVertices() <= Renderer::kMaxBatchVertices);
    size_t sum = 0;
    for (size_t n : log) sum += n;
    CHECK(sum == 60000u);
    CHECK(log.size() >= sum / Renderer::kMaxBatchVertices);
    std::printf("  2.238: the ground drawn in one queue of %zu vertices before; 10 000 rectangles: %zu vertices at most in one now\n", longest, r.largestBatchVertices());
    app.shutdown();
}

TEST_CASE("memory budget: in the game a draw never decodes: the image is queued, drawn once a worker read it") {
    // 2.143.1 (docs/PERFORMANCE.md « Mémoire et chargements »): the game (drawWaits false) never reads a file at a draw.
    Application app;
    CHECK(initHeadless(app));
    ResourceManager& res = app.resources();
    res.clearCaches();
    res.setDrawWaits(false);
    TexturePtr dust = res.texture("textures/fx/dust.png");
    CHECK(dust != nullptr && !dust->loaded());
    const uint64_t missed = Texture::missedDraws();
    CHECK(dust->sdl() == nullptr);  // nothing drawn this frame, nothing read on this thread
    CHECK(!dust->loaded());
    CHECK(Texture::missedDraws() == missed + 1);
    const ResourceManager::Budget b = res.budget();
    CHECK(b.queued + b.decoding + b.sending + (res.prefetchPending() > 0 ? 1u : 0u) > 0);
    CHECK(drain(res));
    CHECK(dust->loaded() && dust->sdl() != nullptr);  // the next frames: drawn
    CHECK(res.texture("textures/fx/dust.png") == dust);
    // A sheet's visible boxes: never read at a draw either (the whole frame meanwhile), then the ones read alone.
    const char* rel = "animations/arena_doors.json";
    AnimationSetPtr set = res.animation(rel);
    CHECK(set != nullptr && !set->clips.empty());
    const AnimationClip& clip = set->clips.begin()->second;
    const Rect frame = set->frameRect(clip, 0);
    const Rect early = res.visibleBox(*set, frame);
    CHECK(early.w == 0.0f && early.h == 0.0f);
    CHECK(drain(res));
    const Rect later = res.visibleBox(*set, frame);
    res.setDrawWaits(true);
    res.clearCaches();
    AnimationSetPtr alone = res.animation(rel);
    const Rect read = res.visibleBox(*alone, alone->frameRect(alone->clips.begin()->second, 0));
    CHECK(later.x == read.x && later.y == read.y && later.w == read.w && later.h == read.h);
    app.shutdown();
}

TEST_CASE("memory budget: a large image goes to the graphics card in pieces, a few each frame, its holders served at the last") {
    Application app;
    CHECK(initHeadless(app));
    ResourceManager& res = app.resources();
    res.clearCaches();
    res.setDrawWaits(false);
    const size_t uploads = res.chunkedUploads(), pieces = res.piecesSent();
    TexturePtr earth = res.texture("online/earth_day.png", false);  // 2048 × 1024: 8 Mo of pixels
    CHECK(earth != nullptr && earth->width() == 2048 && earth->height() == 1024);
    CHECK(earth->sdl() == nullptr);  // queued
    // One piece per frame with no budget left: never the whole image in one frame.
    size_t frames = 0;
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!earth->loaded() && std::chrono::steady_clock::now() < end) {
        const size_t before = res.piecesSent();
        res.pumpPrefetch(0.0);
        CHECK(res.piecesSent() <= before + 1);
        if (res.piecesSent() > before) ++frames;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK(earth->loaded());
    CHECK(res.chunkedUploads() == uploads + 1);
    const size_t sent = res.piecesSent() - pieces;
    CHECK(sent == (8u << 20) / ResourceManager::kPieceBytes);  // 1 Mo each
    CHECK(frames == sent);
    CHECK(earth->sdl() != nullptr && res.texture("online/earth_day.png", false) == earth);
    // The same pixels as read at once (drawWaits: the automated checks).
    auto pixels = [&](const TexturePtr& t) {
        Renderer& r = app.renderer();
        TexturePtr target = r.createTarget(64, 32, false);
        r.setTarget(target);
        SDL_SetRenderDrawColor(r.sdl(), 0, 0, 0, 255);
        SDL_RenderClear(r.sdl());
        const SDL_FRect src{1000.0f, 500.0f, 64.0f, 32.0f}, dst{0.0f, 0.0f, 64.0f, 32.0f};
        SDL_RenderTexture(r.sdl(), t->sdl(), &src, &dst);
        SDL_Surface* sf = SDL_RenderReadPixels(r.sdl(), nullptr);
        r.setTarget(nullptr);
        std::vector<uint8_t> out;
        if (sf) {
            for (int y = 0; y < sf->h; ++y)
                out.insert(out.end(), static_cast<uint8_t*>(sf->pixels) + y * sf->pitch, static_cast<uint8_t*>(sf->pixels) + y * sf->pitch + sf->w * 4);
            SDL_DestroySurface(sf);
        }
        return out;
    };
    const std::vector<uint8_t> chunked = pixels(earth);
    earth.reset();
    res.clearCaches();
    res.setDrawWaits(true);
    TexturePtr whole = res.texture("online/earth_day.png", false);
    CHECK(whole->sdl() != nullptr);
    const std::vector<uint8_t> direct = pixels(whole);
    CHECK(!chunked.empty() && chunked == direct);
    app.shutdown();
}

TEST_CASE("memory budget (2.145): an image of 1 Mo or more goes in pieces too, each sized for the frame's budget, never two in a row past it") {
    Application app;
    CHECK(initHeadless(app));
    ResourceManager& res = app.resources();
    res.clearCaches();
    res.setDrawWaits(false);
    // 816 × 816 (2,5 Mo of pixels): sent whole before 2.145 (8 to 14 ms on a laptop's graphics card), in pieces now.
    const size_t uploads = res.chunkedUploads(), pieces = res.piecesSent();
    TexturePtr plasma = res.texture("sprites/objects/flood_plasma.png");
    CHECK(plasma != nullptr && plasma->width() == 816 && plasma->height() == 816);
    CHECK(plasma->sdl() == nullptr);  // drawn: queued
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!plasma->loaded() && std::chrono::steady_clock::now() < end) {
        res.pumpPrefetch(0.0);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK(plasma->loaded());
    CHECK(res.chunkedUploads() == uploads + 1);
    CHECK(res.piecesSent() - pieces == 3);  // 816 rows of 3 264 bytes: 321 rows a piece
    CHECK(res.uploadMsPerMb() > 0.0);        // the rate measured from them
    // The rate known, a frame with almost no budget sends one piece, as small as allowed: 2048 × 1024 (8 Mo) goes in
    // pieces of 256 Ko, one a frame.
    TexturePtr earth = res.texture("online/earth_day.png", false);
    CHECK(earth->sdl() == nullptr);
    const size_t before = res.piecesSent();
    const auto end2 = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!earth->loaded() && std::chrono::steady_clock::now() < end2) {
        const size_t n = res.piecesSent();
        res.pumpPrefetch(1e-6);
        CHECK(res.piecesSent() <= n + 1);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK(earth->loaded());
    CHECK(res.piecesSent() - before == (8u << 20) / ResourceManager::kMinPieceBytes);
    app.shutdown();
}

TEST_CASE("memory budget: the images of the zone shown are pinned: never released nor given back until the next zone") {
    Application app;
    CHECK(initHeadless(app));
    ResourceManager& res = app.resources();
    res.clearCaches();
    Texture::setUseClock(1000);
    res.prefetchTexture("textures/tiles/basalt.png", true, true);  // the zone's (prefetchAssets)
    res.pinTexture("textures/fx/smoke.png");                       // a boss's later phase: kept once read
    CHECK(res.pinnedCount() == 2);
    CHECK(drain(res));
    TexturePtr zone = res.texture("textures/tiles/basalt.png");
    TexturePtr other = res.texture("textures/tiles/basalt.png", false);  // the same file, not pinned (another key)
    CHECK(zone->loaded() && zone->sdl() && other->sdl());
    // Held, not drawn for 100 s: the pinned one keeps its pixels, the other gives them back.
    Texture::setUseClock(1100);
    CHECK(res.releaseUnused(1100.0, 60.0, 45.0, 0) == 0);
    CHECK(zone->loaded());
    CHECK(!other->loaded());
    // Nobody holds it any more: kept all the same while pinned.
    const size_t count = res.textureCount();
    zone.reset();
    CHECK(res.releaseUnused(1400.0, 60.0, 45.0, 0) == 0);
    CHECK(res.textureCount() == count);
    // The next zone: released as any other.
    res.unpinAll();
    CHECK(res.pinnedCount() == 0);
    CHECK(res.releaseUnused(1700.0, 60.0, 45.0, 0) == 1);
    CHECK(res.textureCount() == count - 1);
    Texture::setUseClock(0);
    app.shutdown();
}

TEST_CASE("memory budget: the report names every holder of memory (images, targets, decoded pixels, heap, online answers)") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 320;
    cfg.height = 180;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    const fs::path dir = fs::temp_directory_path() / ("cosmic_report_holders_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    // 2.146.1: the heap is measured only while « Surveillance des performances » is on (off by default; the settings
    // read by loadAll apply theirs).
    const bool wasMonitoring = diag::monitoring();
    {
        GameServices g(app);
        g.loadAll();
        diag::setMonitoring(true);
        g.online.init(OnlineSettings{}, "http://127.0.0.1:9", std::make_unique<NoServer>(), dir);  // the answers' cache registers
        app.pushScene(std::make_unique<Blank>());
        app.runFrames(1);
        diag::resetState();
        // The context is published about once a second; the system's measures (the heap…) are asked every 5th
        // publication (2.145.2) and published at the next one (2.146.1): up to about 7 s.
        for (int i = 0; i < 8; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1050));
            app.runFrames(1);
#if defined(__GLIBC__) || defined(_WIN32)
            if (diag::contextJson().contains("heap_mb") && diag::contextJson().contains("mem_other_mb")) break;
#else
            break;
#endif
        }
        const Json ctx = diag::contextJson();
        std::string missing;
        for (const char* k : {"texture_mb", "images_mb", "target_mb", "text_mb", "terrain_mb", "decoded_mb", "decoding", "sound_mb",
                              "online_cache_mb", "online_cache_entries"})
            if (!ctx.contains(k)) missing += std::string(k) + " ";
#if defined(__GLIBC__) || defined(_WIN32)
        for (const char* k : {"heap_mb", "mem_other_mb"})
            if (!ctx.contains(k)) missing += std::string(k) + " ";
#endif
        if (!missing.empty()) std::fprintf(stderr, "  missing from the report's context: %s\n", missing.c_str());
        CHECK(missing.empty());
        CHECK(ctx.value("decoding", std::string()).find("pin=") != std::string::npos);
        g.online.shutdown();
    }
    // Its holder gone: its keys leave the context at the next publication.
    std::this_thread::sleep_for(std::chrono::milliseconds(1100));
    app.runFrames(1);
    CHECK(!diag::contextJson().contains("online_cache_mb"));
    diag::resetState();
    diag::setMonitoring(wasMonitoring);
    app.shutdown();
    std::error_code ec;
    fs::remove_all(dir, ec);
}

TEST_CASE("memory budget: the report names the largest textures, whole ones within the room of a slot") {
    std::vector<ResourceManager::Budget::Item> top = {
        {"sprites/enemies/titanus_p2.png", 4096, 1792},
        {"sprites/enemies/titanus_p1.png", 4096, 1536},
        {"textures/fx/dust.png", 80, 16},
    };
    CHECK(Application::topTexturesText(top, 239) ==
          "sprites/enemies/titanus_p2.png 4096x1792 28 Mo, sprites/enemies/titanus_p1.png 4096x1536 24 Mo, "
          "textures/fx/dust.png 80x16 0 Mo");
    // No room for the second: the first only, never one cut.
    CHECK(Application::topTexturesText(top, 60) == "sprites/enemies/titanus_p2.png 4096x1792 28 Mo");
    CHECK(Application::topTexturesText(top, 10).empty());
    CHECK(Application::topTexturesText({}, 239).empty());
}

TEST_CASE("memory budget: after a reset of the graphics card, no texture made before reaches SDL, and all are made again") {
    // 2.229 (the crash report of 2.228): Direct3D lost its device; SDL made a new one, every texture made before empty.
    // LightMap::apply set its old target: SDL_SetRenderTarget read a null pointer (EXCEPTION_ACCESS_VIOLATION).
    Application app;
    CHECK(initHeadless(app));
    Renderer& r = app.renderer();
    ResourceManager& res = app.resources();
    res.clearCaches();
    TexturePtr dust = res.texture("textures/fx/dust.png");
    CHECK(dust->sdl() != nullptr);
    TexturePtr target = r.createTarget(64, 32, false);
    CHECK(r.setTarget(target));
    CHECK(SDL_GetRenderTarget(r.sdl()) == target->sdl());
    CHECK(r.setTarget(nullptr));
    TextStyle style;
    style.size = 20.0f;
    app.text().draw("Réinitialisée", {0.0f, 0.0f}, style);
    const size_t texts = app.text().cachedTextures();
    CHECK(texts >= 1);
    const size_t made = app.text().texturesMade();
    TerrainRenderer terrain;
    terrain.build(r, res, longGround());
    terrain.setClockForTests(100.0);
    const std::vector<uint8_t> before = drawn(r, terrain, 0.0f);
    CHECK(terrain.chunkCount() >= 1);
    LightMap lights;
    lights.add({160.0f, 90.0f}, 60.0f, Color{255, 200, 120, 255});
    WorldView v;
    v.screenW = 320;
    v.screenH = 180;
    lights.apply(r, v, Color{40, 40, 60, 255});
    const TexturePtr glow = r.glowTexture();

    r.deviceReset();  // what Application does on SDL_EVENT_RENDER_DEVICE_RESET

    // Every texture made before is dead: never handed to SDL.
    CHECK(target->stale() && dust->stale() && glow->stale());
    CHECK(res.deviceReset() >= 2);  // the dust, the terrain's tiles: to read again
    CHECK(!dust->loaded() && !dust->stale());
    CHECK(target->sdl() == nullptr);
    CHECK(!r.setTarget(target));
    CHECK(SDL_GetRenderTarget(r.sdl()) == nullptr);  // the drawing stays where it was
    // The renderer's glow made again.
    CHECK(r.glowTexture() && r.glowTexture() != glow && !r.glowTexture()->stale());
    // An image of the game: its pixels read again from its file at its next draw.
    CHECK(dust->sdl() != nullptr);
    CHECK(!dust->stale() && dust->loaded());
    // A text: made again.
    app.text().draw("Réinitialisée", {0.0f, 0.0f}, style);
    CHECK(app.text().texturesMade() == made + 1);
    CHECK(app.text().cachedTextures() == texts);
    // The terrain: its chunks baked again, the same pixels.
    const std::vector<uint8_t> after = drawn(r, terrain, 0.0f);
    CHECK(!before.empty() && before.size() == after.size() && std::memcmp(before.data(), after.data(), before.size()) == 0);
    // The lights: a new target (the old one never set), the window given back.
    lights.apply(r, v, Color{40, 40, 60, 255});
    CHECK(SDL_GetRenderTarget(r.sdl()) == nullptr);
    std::printf("[device reset] old target refused, image/text/terrain/glow made again\n");
    app.shutdown();
}
