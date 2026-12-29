// 2.151 (docs/ASSET_OVERRIDES.md « Haute résolution »): a texture replaced by a file 2 or 4 times larger than its original.
//  * The scales accepted (×1, ×2, ×4, the same on both axes, within the graphics cards' limits), a ×3 refused; the server's
//    list and the store's index with their `scale` (absent: ×1, as every list and index before it).
//  * The texture keeps the original's logical size: a ×2 / ×4 sheet drawn with the same logical rectangles gives the
//    same picture (a sharp enlargement of the original drawn texel for pixel), its source rectangles multiplied by its
//    scale in one place (Renderer), an animation's frames, pivot and visible boxes unchanged.
//  * « Textures haute résolution »: Auto (within a budget), Activées, Désactivées (reduced to ×1 when read, by an area
//    filter), a change read again in place; Auto's budget never passed, even by images read side by side.
//  * The terrain's chunks baked at the tile set's scale (no finer than the screen), within their weight.
//  * The store held on this computer with a ×2 file: checked and drawn at start, offline.

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/Json.h"
#include "engine/core/Paths.h"
#include "engine/resources/HighRes.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/AssetOverrides.h"
#include "game/levels/LevelData.h"
#include "game/levels/TerrainRenderer.h"
#include "game/online/AssetOverrideSync.h"
#include "saves/Settings.h"
#include "tests/TestFramework.h"

using namespace cosmic;
using assetovr::Entry;

namespace {

fs::path freshDir(const std::string& tag) {
    static int n = 0;
    const fs::path d = fs::temp_directory_path() / ("cosmic_hires_" + tag + "_" +
                                                    std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "_" +
                                                    std::to_string(++n));
    fs::create_directories(d);
    return d;
}

bool initHeadless(Application& app, int w = 320, int h = 180) {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = w;
    cfg.height = h;
    cfg.vsync = false;
    return app.init(cfg);
}

SDL_Surface* rgbaOf(SDL_Surface* s) {
    SDL_Surface* c = s ? SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32) : nullptr;
    if (s) SDL_DestroySurface(s);
    return c;
}

/// `src` enlarged `k` times, each pixel a block of k × k (a sharp enlargement: reduced again, the same pixels).
SDL_Surface* enlarged(SDL_Surface* src, int k) {
    SDL_Surface* out = SDL_CreateSurface(src->w * k, src->h * k, SDL_PIXELFORMAT_RGBA32);
    for (int y = 0; y < out->h; ++y)
        for (int x = 0; x < out->w; ++x)
            std::memcpy(static_cast<uint8_t*>(out->pixels) + static_cast<size_t>(y) * static_cast<size_t>(out->pitch) + static_cast<size_t>(x) * 4,
                        static_cast<const uint8_t*>(src->pixels) + static_cast<size_t>(y / k) * static_cast<size_t>(src->pitch) +
                            static_cast<size_t>(x / k) * 4,
                        4);
    return out;
}

/// The installed image `rel` enlarged `k` times, written to `file`.
void writeEnlarged(const std::string& rel, int k, const fs::path& file) {
    SDL_Surface* src = rgbaOf(IMG_Load(Paths::toUtf8(Paths::assetsDir() / Paths::fromUtf8(rel)).c_str()));
    CHECK(src);
    SDL_Surface* big = enlarged(src, k);
    fs::create_directories(file.parent_path());
    CHECK(IMG_SavePNG(big, Paths::toUtf8(file).c_str()));
    SDL_DestroySurface(big);
    SDL_DestroySurface(src);
}

void writePng(const fs::path& file, int w, int h, Color c) {
    SDL_Surface* s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
    SDL_FillSurfaceRect(s, nullptr, SDL_MapSurfaceRGBA(s, c.r, c.g, c.b, c.a));
    fs::create_directories(file.parent_path());
    IMG_SavePNG(s, Paths::toUtf8(file).c_str());
    SDL_DestroySurface(s);
}

/// What `draw` puts on a cleared target of w × h, its pixels (RGBA).
template <class F>
std::vector<uint8_t> shot(Renderer& r, int w, int h, F draw) {
    TexturePtr target = r.createTarget(w, h, false);
    r.setTarget(target);
    SDL_SetRenderDrawColor(r.sdl(), 10, 20, 30, 255);
    SDL_RenderClear(r.sdl());
    draw();
    SDL_Surface* s = rgbaOf(SDL_RenderReadPixels(r.sdl(), nullptr));
    r.setTarget(nullptr);
    std::vector<uint8_t> out;
    if (!s) return out;
    for (int y = 0; y < s->h; ++y) {
        const uint8_t* row = static_cast<const uint8_t*>(s->pixels) + static_cast<size_t>(y) * static_cast<size_t>(s->pitch);
        out.insert(out.end(), row, row + static_cast<size_t>(s->w) * 4u);
    }
    SDL_DestroySurface(s);
    return out;
}

/// The largest difference of a channel between two pictures of the same size (255 when they differ in size).
int worst(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
    if (a.size() != b.size() || a.empty()) return 255;
    int d = 0;
    for (size_t i = 0; i < a.size(); ++i) d = std::max(d, std::abs(static_cast<int>(a[i]) - static_cast<int>(b[i])));
    return d;
}

/// Pixels not of the clear colour (something drawn).
size_t painted(const std::vector<uint8_t>& px) {
    size_t n = 0;
    for (size_t i = 0; i + 3 < px.size(); i += 4) n += (px[i] != 10 || px[i + 1] != 20 || px[i + 2] != 30) ? 1 : 0;
    return n;
}

bool drain(ResourceManager& res) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (res.pumpPrefetch(3.0) > 0 && std::chrono::steady_clock::now() < end) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    return res.prefetchPending() == 0;
}

assetovr::FileFacts factsOf(const fs::path& f) {
    auto x = assetovr::readFacts(f);
    CHECK(x.has_value());
    return *x;
}

Entry entryFor(const std::string& path, const fs::path& file, const fs::path& original, int scale) {
    const auto f = factsOf(file), o = factsOf(original);
    Entry e;
    e.path = path;
    e.revision = 1;
    e.sha256 = f.sha256;
    e.baseSha256 = o.sha256;
    e.bytes = f.bytes;
    e.width = f.width;
    e.height = f.height;
    e.scale = scale;
    e.date = "2026-12-13T10:00:00Z";
    e.by = "Lea";
    return e;
}

}  // namespace

TEST_CASE("high-res textures: ×1, ×2 and ×4 accepted, the same on both axes, within the limits; ×3 refused") {
    CHECK(hires::scaleOf(16, 8, 16, 8) == 1);
    CHECK(hires::scaleOf(32, 16, 16, 8) == 2);
    CHECK(hires::scaleOf(64, 32, 16, 8) == 4);
    CHECK(hires::scaleOf(48, 24, 16, 8) == 0);  // ×3
    CHECK(hires::scaleOf(32, 24, 16, 8) == 0);  // not the same on both axes
    CHECK(hires::scaleOf(33, 16, 16, 8) == 0);
    CHECK(hires::scaleOf(128, 64, 16, 8) == 0);  // ×8
    // 2.154: both sides at most 16384, at most 67 108 864 pixels (256 Mo in RGBA); 8192 and 16 777 216 before.
    CHECK(hires::allowed(2048, 2048, 4));        // 8192 × 8192: exactly 64 M pixels
    CHECK(!hires::allowed(2049, 2048, 4));
    CHECK(hires::allowed(5664, 248, 2));         // the hour hand of the clockmaker's film: 11328 wide
    CHECK(!hires::allowed(5664, 248, 4));        // 22656 wide
    CHECK(!hires::allowed(320, 4100, 4));        // a side of 16400
    CHECK(hires::allowed(3840, 2560, 2));        // a giant boss's sheet: ×2 (7680 × 5120)…
    CHECK(!hires::allowed(3840, 2560, 4));       // …not ×4
    CHECK(hires::allowed(320, 960, 4));          // Nova: 1280 × 3840
    CHECK(hires::allowed(8000, 8000, 1));        // ×1 is never limited here

    // The server's list: its `scale` read (absent: 1, as from every server before 2.151), a ×3 or a size that is not a
    // multiple of it, or beyond the limits, skipped (the original kept for that path).
    const std::string A(64, 'a'), B(64, 'b');
    auto item = [&](const char* path, int w, int h, Json scale) {
        Json j{{"path", path}, {"revision", 2}, {"sha256", A}, {"baseSha256", B}, {"bytes", 1000}, {"width", w}, {"height", h},
               {"trial", false}, {"publishedAt", "2026-12-13T10:00:00Z"}, {"by", "Lea"}};
        if (!scale.is_null()) j["scale"] = scale;
        return j;
    };
    const Json data{{"generation", 9},
                     {"overrides", Json::array({item("sprites/a.png", 32, 16, Json()), item("sprites/b.png", 64, 32, 2), item("sprites/c.png", 128, 64, 4),
                                                item("sprites/d.png", 48, 24, 3), item("sprites/e.png", 66, 32, 4), item("sprites/f.png", 16384, 16384, 4),
                                                item("sprites/g.png", 64, 32, "2")})}};
    const assetovr::ServerList list = assetovr::readServerList(data);
    CHECK(list.ok);
    CHECK(list.skipped == 4);
    CHECK(list.overrides.size() == 3);
    CHECK(list.overrides[0].path == "sprites/a.png");
    CHECK(list.overrides[0].scale == 1);
    CHECK(list.overrides[1].scale == 2);
    CHECK(list.overrides[2].scale == 4);
    CHECK(list.overrides[2].width == 128);  // the real size, as the server says

    // The checks against the installed original (its size read from the shipped file).
    const fs::path root = freshDir("checks"), assets = root / "assets";
    const std::string path = "sprites/x.png";
    const fs::path original = assets / "sprites" / "x.png";
    writePng(original, 16, 8, Color{40, 80, 120, 255});
    const fs::path x2 = root / "x2.png", x3 = root / "x3.png", x4 = root / "x4.png";
    writePng(x2, 32, 16, Color{255, 0, 255, 255});
    writePng(x3, 48, 24, Color{255, 0, 255, 255});
    writePng(x4, 64, 32, Color{255, 0, 255, 255});
    const auto o = factsOf(original);
    {
        const Entry e = entryFor(path, x2, original, 2);
        const auto f = factsOf(x2);
        CHECK(assetovr::check(e, &f, &o).empty());
        CHECK(assetovr::scaleOver(e, o) == 2);
        Entry wrong = e;
        wrong.scale = 4;  // announced ×4, a ×2 file
        CHECK(assetovr::check(wrong, &f, &o) == "Image ×2 de l'original, annoncée ×4.");
    }
    {
        const Entry e = entryFor(path, x4, original, 4);
        const auto f = factsOf(x4);
        CHECK(assetovr::check(e, &f, &o).empty());
    }
    {
        const Entry e = entryFor(path, x3, original, 1);
        const auto f = factsOf(x3);
        CHECK(assetovr::check(e, &f, &o) == "Image de 48 × 24 : une texture de remplacement mesure ×1, ×2 ou ×4 de l'original (16 × 8).");
        CHECK(assetovr::scaleOver(e, o) == 0);
    }
    // applicable(): a ×2 kept with its scale, a ×3 skipped (as a server that let one through would have it).
    {
        assetovr::OriginalsCache cache;
        std::vector<std::string> skipped;
        Entry three = entryFor(path, x3, original, 1);
        const auto kept = assetovr::applicable({entryFor(path, x2, original, 2)}, assets, cache, &skipped);
        CHECK(kept.size() == 1);
        CHECK(kept[0].scale == 2);
        CHECK(assetovr::applicable({three}, assets, cache, &skipped).empty());
        CHECK(skipped == std::vector<std::string>{path});
    }
    // The index keeps the scale; one written before 2.151 (no « scale ») reads as ×1.
    {
        assetovr::Index idx;
        idx.generation = 3;
        Entry e = entryFor(path, x4, original, 4);
        e.file = assetovr::Store::fileName(e.path, e.sha256);
        idx.entries = {e};
        const assetovr::Index back = assetovr::indexFromJson(assetovr::toJson(idx));
        CHECK(back.entries.size() == 1);
        CHECK(back.entries[0].scale == 4);
        Json old = assetovr::toJson(idx);
        old["files"][0].erase("scale");
        old["files"][0]["width"] = 16;
        old["files"][0]["height"] = 8;
        const assetovr::Index before = assetovr::indexFromJson(old);
        CHECK(before.entries.size() == 1);
        CHECK(before.entries[0].scale == 1);
        const auto files = assetovr::displayFiles(assetovr::Store(root / "store"), back.entries);
        CHECK(files.at(path).scale == 4);
    }
    // A game of 2.151 asks for the ×2 / ×4 files; without `scales` the server leaves them out (2.149, 2.150).
    CHECK(std::string(AssetOverrideSync::kListRoute) == "/api/v1/assets/overrides?scales=1,2,4");
    fs::remove_all(root);
}

TEST_CASE("high-res textures: a ×2 and a ×4 image drawn with the same logical rectangles, their source rectangles scaled") {
    // The source rectangle in texels: × the scale; half a texel kept off each side unless copied texel for pixel.
    {
        const SDL_FRect copy = Renderer::texelRect({1, 2, 3, 4}, 4, 12, 16);
        CHECK(copy.x == 4.0f);
        CHECK(copy.y == 8.0f);
        CHECK(copy.w == 12.0f);
        CHECK(copy.h == 16.0f);
        // Enlarged: 12 texels on 30 pixels, 16 on 40: (N − n) / (2 (N − 1)) taken off each side.
        const SDL_FRect scaled = Renderer::texelRect({1, 2, 3, 4}, 4, 30, 40);
        CHECK_NEAR(scaled.x, 4.0 + 18.0 / 58.0, 1e-4);
        CHECK_NEAR(scaled.w, 12.0 - 18.0 / 29.0, 1e-4);
        CHECK_NEAR(scaled.y, 8.0 + 24.0 / 78.0, 1e-4);
        CHECK_NEAR(scaled.h, 16.0 - 24.0 / 39.0, 1e-4);
        // The first pixel's centre half a texel inside the rectangle: nothing of the neighbouring frame read.
        CHECK_NEAR(scaled.x + 0.5 * scaled.w / 30.0, 4.5, 1e-4);
        // Reduced (720p: a ×4 image on 2.67 pixels per world pixel): exact, nothing beyond it is read anyway.
        const SDL_FRect reduced = Renderer::texelRect({1, 2, 3, 4}, 4, 8, 10.7f);
        CHECK(reduced.x == 4.0f);
        CHECK(reduced.w == 12.0f);
        CHECK(reduced.h == 16.0f);
        const SDL_FRect one = Renderer::texelRect({1, 2, 3, 4}, 1, 30, 40);
        CHECK(one.x == 1.0f);
        CHECK(one.w == 3.0f);
        CHECK(Renderer::scaleModeFor(true, 1) == SDL_SCALEMODE_PIXELART);
        CHECK(Renderer::scaleModeFor(true, 4) == SDL_SCALEMODE_LINEAR);
        CHECK(Renderer::scaleModeFor(false, 1) == SDL_SCALEMODE_LINEAR);
    }

    Application app;
    CHECK(initHeadless(app));
    Renderer& r = app.renderer();
    ResourceManager& res = app.resources();
    res.clearCaches();
    res.setHiresMode(hires::Mode::On);
    const fs::path root = freshDir("draw");
    const std::string rel = "textures/fx/dust.png";  // 80 × 16
    const fs::path x2 = root / "dust_x2.png", x4 = root / "dust_x4.png";
    writeEnlarged(rel, 2, x2);
    writeEnlarged(rel, 4, x4);

    TexturePtr held = res.texture(rel);
    CHECK(held);
    CHECK(held->width() == 80);
    CHECK(held->height() == 16);
    // The picture of the original enlarged by the window (4 screen pixels per logical pixel), whole and a frame of it.
    const Rect frame{16, 0, 32, 16};
    auto whole = [&](int k) { return shot(r, 80 * k, 16 * k, [&] { r.drawTexture(*held, nullptr, {0, 0, 80.0f * k, 16.0f * k}); }); };
    auto part = [&](int k) { return shot(r, 32 * k, 16 * k, [&] { r.drawTexture(*held, &frame, {0, 0, 32.0f * k, 16.0f * k}); }); };
    const auto one4 = whole(4), onePart4 = part(4), one2 = whole(2), onePart2 = part(2);
    CHECK(held->scale() == 1);
    CHECK(painted(one4) > 0);

    for (const int k : {2, 4}) {
        const auto changed = res.setDisplayOverrides({{rel, hires::DisplayFile(k == 2 ? x2 : x4, k)}});
        CHECK(changed == std::vector<std::string>{rel});
        CHECK(res.texture(rel) == held);  // the same texture: every holder sees it
        CHECK(res.displayScale(rel) == k);
        CHECK(drain(res));
        // Its logical size unchanged, its pixels k times more.
        CHECK(held->width() == 80);
        CHECK(held->height() == 16);
        CHECK(whole(k).size() == (k == 2 ? one2 : one4).size());
        CHECK(held->loaded());
        CHECK(held->scale() == k);
        CHECK(held->pixelWidth() == 80 * k);
        CHECK(held->pixelHeight() == 16 * k);
        CHECK(held->bytes() == 80ull * k * 16ull * k * 4ull);
        // Drawn with the same rectangles at k screen pixels per logical pixel: the same picture as the original's.
        CHECK(worst(whole(k), k == 2 ? one2 : one4) <= 2);
        CHECK(worst(part(k), k == 2 ? onePart2 : onePart4) <= 2);
    }
    // Back to the original (hot reload both ways): the same texture, ×1 again, the same picture.
    CHECK(res.setDisplayOverrides({}) == std::vector<std::string>{rel});
    CHECK(drain(res));
    CHECK(worst(whole(4), one4) == 0);
    CHECK(held->scale() == 1);
    held.reset();
    res.clearCaches();
    app.shutdown();
    fs::remove_all(root);
}

TEST_CASE("high-res textures: an animation's frames, pivot and visible boxes unchanged by a ×2 sheet, drawn in the same place") {
    Application app;
    CHECK(initHeadless(app));
    Renderer& r = app.renderer();
    ResourceManager& res = app.resources();
    res.clearCaches();
    res.setHiresMode(hires::Mode::On);
    const fs::path root = freshDir("anim");
    AnimationSetPtr set = res.animation("animations/arena_doors.json");
    CHECK(set);
    CHECK(set->texture);
    const AnimationClip* clip = set->clip("skullmaw_opening");
    CHECK(clip);
    const Rect src = set->frameRect(*clip, 2);
    const Vec2 pivot = set->pivot;
    const int w = set->texture->width(), h = set->texture->height();
    const Rect box = res.visibleBox(*set, src);
    CHECK(box.w > 0.0f);
    // The frame drawn at its anchor (the pivot on a point of the world), the view at 2 screen pixels per world pixel.
    auto draw = [&] {
        return shot(r, 160, 160, [&] {
            WorldView v;
            v.topLeft = {0.0f, 0.0f};
            v.scale = 2.0f;
            v.screenW = 160;
            v.screenH = 160;
            r.setView(v);
            const Vec2 anchor{40.0f, 72.0f};
            r.drawWorldTexture(*set->texture, &src, {anchor.x - pivot.x, anchor.y - pivot.y, src.w, src.h});
        });
    };
    const auto before = draw();
    CHECK(painted(before) > 0);

    const fs::path sheet = root / "doors_x2.png";
    writeEnlarged(set->texturePath, 2, sheet);
    res.setDisplayOverrides({{set->texturePath, hires::DisplayFile(sheet, 2)}});
    CHECK(drain(res));
    CHECK(set->textureFile == Paths::toUtf8(sheet));
    CHECK(set->texture->width() == w);
    CHECK(set->texture->height() == h);
    CHECK(set->frameRect(*clip, 2).x == src.x);
    CHECK(set->frameRect(*clip, 2).y == src.y);
    CHECK(set->pivot.x == pivot.x);
    CHECK(set->pivot.y == pivot.y);
    const auto after = draw();
    CHECK(set->texture->scale() == 2);
    CHECK(worst(after, before) <= 2);  // the same pixels in the same place: the anchor has not moved
    // The visible boxes read from the ×2 sheet, told in the frame's logical pixels: the same as the original's.
    const Rect box2 = res.visibleBox(*set, src);
    CHECK(box2.x == box.x);
    CHECK(box2.y == box.y);
    CHECK(box2.w == box.w);
    CHECK(box2.h == box.h);
    res.setDisplayOverrides({});
    set.reset();
    res.clearCaches();
    app.shutdown();
    fs::remove_all(root);
}

TEST_CASE("high-res textures: « Textures haute résolution » — Auto, Activées, Désactivées (reduced to ×1 when read)") {
    // The area filter: each pixel the average of its block, the colours weighed by their opacity.
    {
        SDL_Surface* s = SDL_CreateSurface(4, 2, SDL_PIXELFORMAT_RGBA32);
        auto put = [&](int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
            uint8_t* p = static_cast<uint8_t*>(s->pixels) + static_cast<size_t>(y) * static_cast<size_t>(s->pitch) + static_cast<size_t>(x) * 4;
            p[0] = r;
            p[1] = g;
            p[2] = b;
            p[3] = a;
        };
        // Left block: two opaque reds, two transparent whites. Right block: a grey ramp, opaque.
        put(0, 0, 255, 0, 0, 255);
        put(1, 0, 255, 255, 255, 0);
        put(0, 1, 255, 255, 255, 0);
        put(1, 1, 255, 0, 0, 255);
        put(2, 0, 0, 0, 0, 255);
        put(3, 0, 100, 100, 100, 255);
        put(2, 1, 200, 200, 200, 255);
        put(3, 1, 100, 100, 100, 255);
        SDL_Surface* d = ResourceManager::downscaleArea(s, 2);
        CHECK(d);
        CHECK(d->w == 2);
        CHECK(d->h == 1);
        const uint8_t* p = static_cast<const uint8_t*>(d->pixels);
        CHECK(p[0] == 255);  // red, never lightened by the transparent white
        CHECK(p[1] == 0);
        CHECK(p[3] == 128);  // half covered
        CHECK(p[4] == 100);  // (0 + 100 + 200 + 100) / 4
        CHECK(p[7] == 255);
        SDL_DestroySurface(d);
        SDL_DestroySurface(s);
    }
    // Saved with the settings: « auto » (the default, a file before 2.151 too), « on », « off ».
    {
        Settings s;
        CHECK(s.graphics.hiresTextures == 0);
        for (int mode : {0, 1, 2}) {
            s.graphics.hiresTextures = mode;
            const Json j = s.toJson();
            CHECK(jstr(j["graphics"], "hiresTextures") == (mode == 0 ? "auto" : mode == 1 ? "on" : "off"));
            CHECK(Settings::fromJson(j).graphics.hiresTextures == mode);
        }
        Json old = s.toJson();
        old["graphics"].erase("hiresTextures");
        CHECK(Settings::fromJson(old).graphics.hiresTextures == 0);
    }

    Application app;
    CHECK(initHeadless(app));
    Renderer& r = app.renderer();
    ResourceManager& res = app.resources();
    res.clearCaches();
    const fs::path root = freshDir("modes");
    const std::string rel = "textures/fx/dust.png";
    const fs::path x4 = root / "dust_x4.png";
    writeEnlarged(rel, 4, x4);
    TexturePtr held = res.texture(rel);
    auto picture = [&] { return shot(r, 320, 64, [&] { r.drawTexture(*held, nullptr, {0, 0, 320, 64}); }); };
    const auto original = picture();
    // At ×2 the texture is filtered (linear): compared at its own size (160 × 32), where it is drawn texel for texel.
    auto half = [&] { return shot(r, 160, 32, [&] { r.drawTexture(*held, nullptr, {0, 0, 160, 32}); }); };
    const auto originalHalf = half();
    res.setDisplayOverrides({{rel, hires::DisplayFile(x4, 4)}});
    CHECK(drain(res));

    // Désactivées: read at ×1 (its logical size, 80 × 16 texels), the same picture as the original's.
    res.setHiresMode(hires::Mode::Off);
    CHECK(drain(res));
    CHECK(worst(picture(), original) <= 2);
    CHECK(held->scale() == 1);
    CHECK(held->pixelWidth() == 80);
    CHECK(held->width() == 80);
    CHECK(res.reducedTextures() == 1);
    CHECK(res.budget().reduced == 1);
    // Activées: read again in place at ×4.
    res.setHiresMode(hires::Mode::On);
    CHECK(res.texture(rel) == held);
    CHECK(drain(res));
    CHECK(worst(picture(), original) <= 2);
    CHECK(held->scale() == 4);
    CHECK(held->pixelWidth() == 320);
    CHECK(res.reducedTextures() == 0);
    CHECK(res.budget().hires == 1);
    // Auto within its budget: as it is; beyond it: reduced.
    res.setHiresMode(hires::Mode::Auto);
    CHECK(held->scale() == 4);  // already held at its own scale: kept
    res.setHiresBudget(1024);
    res.setHiresMode(hires::Mode::Off);
    res.setHiresMode(hires::Mode::Auto);
    CHECK(drain(res));
    picture();
    CHECK(held->scale() == 1);  // 320 × 64 × 4 bytes > 1 Ko
    res.setHiresBudget(hires::kAutoBudgetBytes);
    res.setHiresMode(hires::Mode::Off);
    res.setHiresMode(hires::Mode::Auto);
    CHECK(drain(res));
    picture();
    CHECK(held->scale() == 4);
    // 2.154: a card that holds less than the file's side gets the largest scale it holds (×2 here), ×1 below that.
    const int side = res.maxTextureSide();
    CHECK(side >= hires::kCommonSide);
    res.setMaxTextureSide(160);
    res.setHiresMode(hires::Mode::Off);
    res.setHiresMode(hires::Mode::On);
    CHECK(drain(res));
    CHECK(worst(half(), originalHalf) <= 2);
    CHECK(held->scale() == 2);
    CHECK(held->pixelWidth() == 160);
    CHECK(held->width() == 80);
    res.setMaxTextureSide(100);
    res.setHiresMode(hires::Mode::Off);
    res.setHiresMode(hires::Mode::Auto);
    CHECK(drain(res));
    picture();
    CHECK(held->scale() == 1);
    res.setMaxTextureSide(side);
    res.setDisplayOverrides({});
    held.reset();
    res.clearCaches();
    app.shutdown();
    fs::remove_all(root);
}

TEST_CASE("high-res textures: Auto's budget — never passed, even by images read side by side; room again once released") {
    Application app;
    CHECK(initHeadless(app));
    ResourceManager& res = app.resources();
    res.clearCaches();
    res.setHiresMode(hires::Mode::Auto);
    const fs::path root = freshDir("budget");
    const std::vector<std::string> rels = {"textures/fx/particle.png", "textures/fx/spark.png", "textures/fx/star.png"};  // 8 × 8 each
    ResourceManager::DisplayOverrides files;
    uint64_t one = 0;
    for (const std::string& rel : rels) {
        const fs::path f = root / (std::to_string(files.size()) + "_x4.png");
        writeEnlarged(rel, 4, f);
        files[rel] = hires::DisplayFile(f, 4);
        int w = 0, h = 0;
        CHECK(ResourceManager::pngSize(f, w, h));
        one = std::max<uint64_t>(one, static_cast<uint64_t>(w) * static_cast<uint64_t>(h) * 4u);
    }
    res.setDisplayOverrides(files);
    const uint64_t base = Texture::hiresBytes();
    // Room for two of them at most: the three read side by side by the workers, two at ×4, one reduced.
    res.setHiresBudget(base + 2 * one + one / 2);
    std::vector<TexturePtr> held;
    for (const std::string& rel : rels) held.push_back(res.texture(rel));
    for (const std::string& rel : rels) res.prefetchTexture(rel);
    CHECK(drain(res));
    int at4 = 0, at1 = 0;
    for (const TexturePtr& t : held) {
        CHECK(t->loaded());
        at4 += t->scale() == 4 ? 1 : 0;
        at1 += t->scale() == 1 ? 1 : 0;
        CHECK(t->width() * t->scale() == t->pixelWidth());
    }
    CHECK(at4 == 2);
    CHECK(at1 == 1);
    CHECK(Texture::hiresBytes() - base <= res.hiresBudget() - base);
    CHECK(res.budget().hires == static_cast<size_t>(at4));
    CHECK(res.budget().reduced == static_cast<size_t>(at1));
    // A ×4 image released: its room comes back; one reduced, read again (its pixels given back), gets its ×4.
    TexturePtr reduced, big;
    for (const TexturePtr& t : held) (t->scale() == 1 ? reduced : big) = t;
    CHECK(reduced);
    CHECK(big);
    big->dropPixels();
    CHECK(Texture::hiresBytes() - base <= one);
    res.setHiresMode(hires::Mode::Off);  // what was decided is forgotten…
    res.setHiresMode(hires::Mode::Auto);  // …and read again in place
    CHECK(drain(res));
    reduced->sdl();
    CHECK(drain(res));
    CHECK(reduced->scale() == 4);
    held.clear();
    reduced.reset();
    big.reset();
    res.setDisplayOverrides({});
    res.setHiresBudget(hires::kAutoBudgetBytes);
    res.clearCaches();
    CHECK(Texture::hiresBytes() == base);
    app.shutdown();
    fs::remove_all(root);
}

TEST_CASE("high-res textures: the terrain's chunks baked at the tile set's scale, no finer than the screen, within their weight") {
    Application app;
    CHECK(initHeadless(app));
    Renderer& r = app.renderer();
    ResourceManager& res = app.resources();
    res.clearCaches();
    res.setHiresMode(hires::Mode::On);
    const fs::path root = freshDir("terrain");
    LevelData level;
    LevelObject ground;
    ground.id = "sol";
    ground.type = "solid";
    ground.layer = "main";
    ground.rect = {0.0f, 192.0f, 40.0f * 256.0f, 160.0f};
    ground.props = Json{{"material", "ruin_stone"}};
    level.objects.push_back(ground);
    auto view = [&](TerrainRenderer& t, float x, float scale) {
        return shot(r, 320, 180, [&] {
            WorldView v;
            v.topLeft = {x, 170.0f};
            v.scale = scale;
            v.screenW = 320;
            v.screenH = 180;
            r.setView(v);
            t.render(r, "main");
        });
    };
    TerrainRenderer plain;
    plain.build(r, res, level);
    const auto before4 = view(plain, 100.0f, 4.0f);
    CHECK(painted(before4) > 0);
    const size_t chunks1 = plain.chunkCount();
    CHECK(plain.chunkBytes() == chunks1 * 288ull * 288ull * 4ull);  // ×1: as before
    plain.clear();

    const std::string tiles = "textures/tiles/ruin_stone.png";
    const fs::path x4 = root / "ruin_stone_x4.png";
    writeEnlarged(tiles, 4, x4);
    res.setDisplayOverrides({{tiles, hires::DisplayFile(x4, 4)}});
    TerrainRenderer fine;
    fine.build(r, res, level);
    const auto after4 = view(fine, 100.0f, 4.0f);
    CHECK(worst(after4, before4) <= 2);  // the same picture (a sharp ×4 of the tiles, copied texel for texel)
    CHECK(fine.chunkCount() > 0);
    CHECK(fine.chunkBytes() == fine.chunkCount() * 1152ull * 1152ull * 4ull);  // 288 × 4 texels a side
    // Drawn at 2 screen pixels per world pixel: the chunks baked then at ×2 (no finer than the screen).
    TerrainRenderer half;
    half.build(r, res, level);
    view(half, 100.0f, 2.0f);
    CHECK(half.chunkCount() > 0);
    CHECK(half.chunkBytes() == half.chunkCount() * 576ull * 576ull * 4ull);
    // Along the whole ground: never more than a layer's weight (the chunks in view always kept).
    for (int i = 0; i < 40; ++i) {
        fine.setClockForTests(10.0 + 0.01 * i);  // within the time a chunk out of view is kept: only the weight releases
        view(fine, i * 256.0f, 4.0f);
        CHECK(fine.chunkBytes() <= TerrainRenderer::kMaxChunkBytesPerLayer);
    }
    CHECK(fine.chunkCount() > 2);
    fine.clear();
    half.clear();
    res.setDisplayOverrides({});
    res.clearCaches();
    app.shutdown();
    fs::remove_all(root);
}

TEST_CASE("high-res textures: a ×2 file held on this computer, checked and drawn at start, offline") {
    Application app;
    CHECK(initHeadless(app));
    ResourceManager& res = app.resources();
    res.clearCaches();
    res.setHiresMode(hires::Mode::On);
    const fs::path root = freshDir("store");
    const std::string rel = "textures/fx/dust.png";
    const fs::path installed = *res.resolve(rel);
    const fs::path x2 = root / "x2.png", x3 = root / "x3.png";
    writeEnlarged(rel, 2, x2);
    writeEnlarged(rel, 3, x3);
    assetovr::Store store(root / "asset_overrides");
    fs::create_directories(store.filesDir());
    Entry e = entryFor(rel, x2, installed, 2);
    e.file = assetovr::Store::fileName(e.path, e.sha256);
    fs::copy_file(x2, store.fileOf(e));
    // A ×3 of another path (announced ×1, its index readable): refused by the checks at start, its original kept.
    const std::string rel3 = "textures/fx/spark.png";
    writeEnlarged(rel3, 3, x3);
    Entry e3 = entryFor(rel3, x3, *res.resolve(rel3), 1);
    e3.file = assetovr::Store::fileName(e3.path, e3.sha256);
    fs::copy_file(x3, store.fileOf(e3));
    assetovr::Index idx;
    idx.generation = 4;
    idx.entries = {e, e3};
    CHECK(store.save(idx));
    CHECK(store.load().entries.size() == 2);
    TexturePtr held = res.texture(rel);
    AssetOverrideSync sync;
    AssetOverrideSync::Hooks hooks;
    hooks.resources = &res;
    sync.start(store.root(), Paths::assetsDir(), hooks, false);
    for (int i = 0; i < 1000 && !sync.started(); ++i) {
        sync.update();
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    CHECK(sync.started());
    CHECK(sync.held().size() == 1);
    CHECK(sync.held()[0].scale == 2);
    CHECK(sync.startRefused().size() == 1);
    CHECK(sync.startRefused()[0].first.path == rel3);
    CHECK(res.resolveDisplay(rel) == store.fileOf(sync.held()[0]));
    CHECK(res.displayScale(rel) == 2);
    CHECK(res.resolveDisplay(rel3) == *res.resolve(rel3));  // the ×3 refused: the original kept
    CHECK(drain(res));
    held->sdl();
    CHECK(held->scale() == 2);
    CHECK(held->width() == 80);
    held.reset();
    res.setDisplayOverrides({});
    res.clearCaches();
    app.shutdown();
    fs::remove_all(root);
}

TEST_CASE("high-res textures: an image read for the pause map (drawn small) is read at ×1, then given back (2.236.1)") {
    // The 2.235.0 report: the pause map of L'Outremonde drew the whole level in its picture, and every enemy's sheet it
    // reached was read at its own scale (×4: 168 Mo for one boss) — the textures from 502 Mo to 1078 Mo on a PC with
    // 52 Mo free, the graphics driver stopped 7 to 12 s.
    Application app;
    CHECK(initHeadless(app));
    Renderer& r = app.renderer();
    ResourceManager& res = app.resources();
    res.clearCaches();
    const fs::path root = freshDir("small");
    const std::string rel = "textures/fx/dust.png";
    const fs::path x4 = root / "dust_x4.png";
    writeEnlarged(rel, 4, x4);
    res.setHiresMode(hires::Mode::On);
    res.setDisplayOverrides({{rel, hires::DisplayFile(x4, 4)}});
    CHECK(drain(res));
    TexturePtr held = res.texture(rel);
    auto draw = [&] { shot(r, 80, 16, [&] { r.drawTexture(*held, nullptr, {0, 0, 80, 16}); }); };
    // Its pixels given back, read again when next drawn (as in the game: the image of an enemy far away).
    auto giveBack = [&] {
        res.releaseUnused(0.0, 1e9, 0.0, 0);
        CHECK(!held->loaded());
    };
    const auto original = shot(r, 80, 16, [&] { r.drawTexture(*held, nullptr, {0, 0, 80, 16}); });
    CHECK(held->scale() == 4);
    giveBack();

    for (bool waits : {true, false}) {
        res.setDrawWaits(waits);
        // Drawn small: read at ×1 (16 times lighter), remembered; nothing given back during the drawing.
        res.beginSmallDraw();
        draw();
        CHECK(res.releaseSmall() == 0);
        res.endSmallDraw();
        CHECK(drain(res));
        if (!waits) draw();  // the game's way: decoded by a worker, given at a next frame
        CHECK(drain(res));
        CHECK(held->loaded());
        CHECK(held->scale() == 1);
        CHECK(held->pixelWidth() == 80);
        CHECK(held->bytes() == 80u * 16u * 4u);
        CHECK(res.budget().hires == 0);
        CHECK(res.smallHeld() == 1);
        CHECK(worst(shot(r, 80, 16, [&] { r.drawTexture(*held, nullptr, {0, 0, 80, 16}); }), original) <= 2);
        // Given back once the pause closes; the game's next draw reads it at its own scale again.
        CHECK(res.releaseSmall() == 1);
        CHECK(!held->loaded());
        CHECK(res.smallHeld() == 0);
        draw();
        CHECK(drain(res));
        if (!waits) draw();
        CHECK(drain(res));
        CHECK(held->loaded());
        CHECK(held->scale() == 4);
        CHECK(held->bytes() == 320u * 64u * 4u);
        // One the game holds already: drawn small as it is, never given back.
        res.beginSmallDraw();
        draw();
        res.endSmallDraw();
        CHECK(res.smallHeld() == 0);
        CHECK(res.releaseSmall() == 0);
        CHECK(held->loaded());
        CHECK(held->scale() == 4);
        std::printf("[small draw] %s: map image %u bytes instead of %u, given back after\n", waits ? "sync" : "async", 80u * 16u * 4u, 320u * 64u * 4u);
        giveBack();
    }
    res.setDrawWaits(true);
    res.setDisplayOverrides({});
    res.setHiresMode(hires::Mode::Auto);
    held.reset();
    res.clearCaches();
    app.shutdown();
    fs::remove_all(root);
}

TEST_CASE("high-res textures: « Activées » keeps to Auto's budget while the PC is short of memory (2.237)") {
    // The 2.235.0 reports: « Activées », 1 060 Mo of ×2 / ×4 images on a PC with 52 Mo free (an Intel card taking its
    // memory in the PC's): L'Outremonde at 7 images/s, the driver stopped 7 to 12 s.
    Application app;
    CHECK(initHeadless(app));
    Renderer& r = app.renderer();
    ResourceManager& res = app.resources();
    res.clearCaches();
    const fs::path root = freshDir("guard");
    const std::string rel = "textures/fx/dust.png";
    const fs::path x4 = root / "dust_x4.png";
    writeEnlarged(rel, 4, x4);
    res.setHiresMode(hires::Mode::On);
    res.setHiresBudget(1000);  // less than one ×4 image (320 × 64 × 4 bytes)
    res.setDisplayOverrides({{rel, hires::DisplayFile(x4, 4)}});
    CHECK(drain(res));
    TexturePtr held = res.texture(rel);
    auto draw = [&] { shot(r, 80, 16, [&] { r.drawTexture(*held, nullptr, {0, 0, 80, 16}); }); };
    draw();
    CHECK(drain(res));
    CHECK(held->scale() == 4);  // « Activées »: beyond the budget, as it is
    CHECK(!res.hiresGuarded());
    // The PC short of memory: read again at ×1 (Auto's budget), still drawn.
    res.setShortOfMemory(true);
    CHECK(res.hiresGuarded());
    CHECK(drain(res));
    draw();
    CHECK(drain(res));
    CHECK(held->loaded());
    CHECK(held->scale() == 1);
    CHECK(res.budget().hiresBytes == 0);
    // Memory again: what is read from then on at its own scale.
    res.setShortOfMemory(false);
    CHECK(!res.hiresGuarded());
    res.releaseUnused(0.0, 1e9, 0.0, 0);
    draw();
    CHECK(drain(res));
    draw();
    CHECK(held->scale() == 4);
    // Auto and Off never concerned.
    res.setHiresMode(hires::Mode::Auto);
    res.setShortOfMemory(true);
    CHECK(!res.hiresGuarded());
    res.setShortOfMemory(false);
    res.setHiresBudget(hires::kAutoBudgetBytes);
    res.setDisplayOverrides({});
    held.reset();
    res.clearCaches();
    app.shutdown();
    fs::remove_all(root);
}
