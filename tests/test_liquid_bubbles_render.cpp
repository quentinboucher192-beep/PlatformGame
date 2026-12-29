// Lot E (2.236): the picture of a bubble of liquid (game/gameplay/LiquidBubble.cpp), drawn by the game's own renderer
// offscreen: every liquid in every floating form covers its shape, and nothing outside it, its glow aside.

#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "engine/core/Application.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameRenderer.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/LiquidShape.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {

constexpr int kW = 480, kH = 270;
const Rect kBubble{900.0f, 380.0f, 240.0f, 200.0f};  // wider than tall: the forms differ

struct Stage {
    Application app;
    ContentDatabase content;
    bool ok = false;
    Stage() {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        AppConfig cfg;
        cfg.headless = true;
        cfg.width = kW;
        cfg.height = kH;
        cfg.vsync = false;
        ok = app.init(cfg);
        content.reload();
    }
    WorldServices ws() { return WorldServices{app.resources(), app.audio(), content, nullptr, 0.0f, 1.0f}; }
};

Stage& stage() {
    static Stage s;
    CHECK(s.ok);
    return s;
}

struct Image {
    int w = 0, h = 0;
    std::vector<uint8_t> px;
    const uint8_t* at(int x, int y) const { return px.data() + (static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)) * 4; }
};

Image imageOf(SDL_Surface* raw) {
    Image out;
    SDL_Surface* s = raw ? SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGBA32) : nullptr;
    if (raw) SDL_DestroySurface(raw);
    if (!s) return out;
    out.w = s->w;
    out.h = s->h;
    for (int y = 0; y < s->h; ++y) {
        const uint8_t* row = static_cast<const uint8_t*>(s->pixels) + static_cast<size_t>(y) * static_cast<size_t>(s->pitch);
        out.px.insert(out.px.end(), row, row + static_cast<size_t>(s->w) * 4u);
    }
    SDL_DestroySurface(s);
    return out;
}

LevelData level(const char* kind, const char* forme) {
    LevelData l = LevelData::makeEmpty("test_bulles_image", "Test", "sylvanox");
    l.intro.steps.clear();
    if (kind) {
        LevelObject o;
        o.id = "bulle";
        o.type = "liquid";
        o.layer = "gameplay";
        o.rect = kBubble;
        o.props = {{"kind", kind}, {"forme", forme}};
        l.objects.push_back(o);
    }
    return l;
}

/// The level drawn with the camera on the bubble's middle, lighting off (the same in both pictures).
Image picture(const LevelData& l) {
    Stage& s = stage();
    Renderer& r = s.app.renderer();
    auto w = std::make_unique<GameWorld>(s.ws(), WorldMode::Play);
    CHECK(w->load(l));
    w->seedGameplay(1);
    GameRenderer gr;
    gr.build(r, s.app.resources(), *w);
    WorldView v;
    v.scale = 1.0f;
    v.screenW = kW;
    v.screenH = kH;
    v.topLeft = {kBubble.center().x - kW * 0.5f, kBubble.center().y - kH * 0.5f};
    TexturePtr target = r.createTarget(kW, kH, false);
    r.setTarget(target);
    r.refreshOutputSize();
    SDL_SetRenderDrawColor(r.sdl(), 0, 0, 0, 255);
    SDL_RenderClear(r.sdl());
    RenderOptions opt;
    opt.lighting = false;
    gr.render(r, s.app.resources(), *w, v, 1.0f, opt);
    Image out = imageOf(SDL_RenderReadPixels(r.sdl(), nullptr));
    r.setTarget(nullptr);
    r.refreshOutputSize();
    r.setView(WorldView{});
    return out;
}

bool differs(const Image& a, const Image& b, int x, int y) {
    const uint8_t* p = a.at(x, y);
    const uint8_t* q = b.at(x, y);
    return std::abs(p[0] - q[0]) > 2 || std::abs(p[1] - q[1]) > 2 || std::abs(p[2] - q[2]) > 2;
}

}  // namespace

TEST_CASE("liquid bubbles: every liquid in every floating form is drawn over its shape, and only there") {
    const Image bare = picture(level(nullptr, nullptr));
    CHECK(bare.w == kW && bare.h == kH);
    if (bare.w != kW || bare.h != kH) return;
    const float ox = kBubble.center().x - kW * 0.5f, oy = kBubble.center().y - kH * 0.5f;
    for (const char* kind : {"water", "acid", "lava", "icewater"}) {
        for (const char* forme : {"bulle", "ovale", "capsule", "coussin"}) {
            const LiquidShape shape = liquidShape(kBubble, liquidForm(forme), 0.0f);
            const Image shot = picture(level(kind, forme));
            CHECK(shot.w == kW && shot.h == kH);
            if (shot.w != kW || shot.h != kH) continue;
            size_t inside = 0, insideCovered = 0, farOutside = 0;
            const LiquidShape inner = liquidShape(kBubble, liquidForm(forme), 8.0f);  // clear of the wobbling rim
            for (int y = 0; y < kH; ++y) {
                for (int x = 0; x < kW; ++x) {
                    const Vec2 p{ox + x + 0.5f, oy + y + 0.5f};
                    const bool d = differs(shot, bare, x, y);
                    if (shapeContains(inner, p)) {
                        ++inside;
                        insideCovered += d ? 1 : 0;
                    }
                    // Well away from the shape (its glow and wobble stay within 48 px of its frame).
                    const Rect& b = shape.bounds;
                    const Rect halo{b.x - 48.0f, b.y - 48.0f, b.w + 96.0f, b.h + 96.0f};
                    if (!halo.contains(p)) farOutside += d ? 1 : 0;
                }
            }
            if (inside == 0 || insideCovered * 10 < inside * 9 || farOutside != 0)
                std::printf("  %s %s: %zu/%zu inside, %zu far outside\n", kind, forme, insideCovered, inside, farOutside);
            CHECK(inside > 0);
            CHECK(insideCovered * 10 >= inside * 9);  // its inside is painted, nearly all of it
            CHECK(farOutside == 0);
        }
    }
}
