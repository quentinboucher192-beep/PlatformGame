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
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "engine/core/Application.h"
#include "engine/resources/ResourceManager.h"
#include "game/levels/LevelData.h"
#include "game/levels/TerrainRenderer.h"
#include "tests/TestFramework.h"

using namespace cosmic;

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

/// The pixels of `layer` drawn by `t` with the view at `x` (world), on a target of the window's size.
std::vector<uint8_t> drawn(Renderer& r, TerrainRenderer& t, float x) {
    TexturePtr target = r.createTarget(320, 180, false);
    WorldView v;
    v.topLeft = {x, 80.0f};
    v.scale = 1.0f;
    v.screenW = 320;
    v.screenH = 180;
    r.setView(v);
    r.setTarget(target);
    SDL_SetRenderDrawColor(r.sdl(), 10, 20, 30, 255);
    SDL_RenderClear(r.sdl());
    t.render(r, "main");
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
