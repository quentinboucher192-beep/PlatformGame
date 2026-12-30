// L'Outremonde, the looks of its regions (Les Conduits, Les Sables creux, La Forge noyée, La Mer de nuages, La Cité des
// engrenages; docs/OUTREMONDE.md,
// « Le décor d'une région »): their materials and platforms drawn from THEIR rows (an unknown name falls silently on
// ruin_stone or on row 0), the planes that drift with the world's shown time, a backdrop, a background colour and an
// ambient light per region with a short fade, and the same picture at every height of a tall world.
// Display only: nothing here is part of the simulation (tests/test_determinism.cpp keeps its digests).

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/Paths.h"
#include "engine/rendering/Parallax.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameRenderer.h"
#include "game/gameplay/GameWorld.h"
#include "game/levels/ObjectTypes.h"
#include "game/levels/TerrainRenderer.h"
#include "game/outremonde/Outremonde.h"
#include "tests/TestFramework.h"

using namespace cosmic;
namespace fs = std::filesystem;

#ifdef _WIN32
#define COSMIC_DECORS_NULL "NUL"
#else
#define COSMIC_DECORS_NULL "/dev/null"
#endif

namespace {

constexpr float kStep = 1.0f / 120.0f;
constexpr int kW = 480, kH = 270;  // the game's own view, one screen pixel a world pixel

const char* const kRegions[] = {"conduits", "sables", "forge", "nuages", "lacs", "coeur", "ciel", "cristal", "cite", "jardins", "archipel", "galeries"};  // 2.235 : la Mer de nuages ; les Lacs du dessous ; le Cœur ; le Ciel des épaves ; les Cavernes de cristal ; la Cité ; les Jardins à l'envers
const char* const kMaterials[] = {"conduit_iron", "hollow_sandstone", "drowned_slag", "cloud_bank", "pale_limestone", "heart_stone", "wreck_plank", "crystal_rock",
                                  "brass_cobble", "hanging_loam", "moon_regolith", "packed_dust"};
const char* const kStyles[] = {"conduit_pipe", "sand_shelf", "forge_grate", "cloud_puff", "calcite_ledge", "braid_ledge", "wreck_spar", "crystal_ledge",
                               "gear_catwalk", "garden_trellis", "moon_shard", "silk_beam"};
constexpr int kFirstRow = 8;  // of platforms.png: after sanctum_ledge (7), in the order of the regions

/// The window and the services a picture needs, once for the whole file.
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
    Renderer& r() { return app.renderer(); }
    ResourceManager& res() { return app.resources(); }
    WorldServices ws() { return WorldServices{app.resources(), app.audio(), content, nullptr, 0.0f, 1.0f}; }
};

Stage& stage() {
    static Stage s;
    CHECK(s.ok);
    return s;
}

/// An image file's pixels (RGBA rows).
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

Image asset(const std::string& rel) { return imageOf(IMG_Load(Paths::toUtf8(Paths::assetsDir() / Paths::fromUtf8(rel)).c_str())); }

const Color kClear{255, 0, 255, 255};  // a colour no decor has: what nothing covered

/// What `draw` puts on a target of w × h cleared to kClear.
template <class F>
Image shot(Renderer& r, int w, int h, F draw) {
    TexturePtr target = r.createTarget(w, h, false);
    r.setTarget(target);
    r.refreshOutputSize();
    SDL_SetRenderDrawColor(r.sdl(), kClear.r, kClear.g, kClear.b, 255);
    SDL_RenderClear(r.sdl());
    draw();
    Image out = imageOf(SDL_RenderReadPixels(r.sdl(), nullptr));
    r.setTarget(nullptr);
    r.refreshOutputSize();
    r.setView(WorldView{});
    return out;
}

/// The largest difference of a channel between two pictures (255 when they differ in size).
int worst(const Image& a, const Image& b) {
    if (a.px.size() != b.px.size() || a.px.empty()) return 255;
    int d = 0;
    for (size_t i = 0; i < a.px.size(); ++i) d = std::max(d, std::abs(static_cast<int>(a.px[i]) - static_cast<int>(b.px[i])));
    return d;
}

/// Pixels that differ by more than a rounding between two pictures.
size_t changed(const Image& a, const Image& b) {
    if (a.px.size() != b.px.size()) return a.px.size();
    size_t n = 0;
    for (size_t i = 0; i + 3 < a.px.size(); i += 4)
        n += (std::abs(a.px[i] - b.px[i]) > 2 || std::abs(a.px[i + 1] - b.px[i + 1]) > 2 || std::abs(a.px[i + 2] - b.px[i + 2]) > 2) ? 1 : 0;
    return n;
}

size_t uncovered(const Image& a) {
    size_t n = 0;
    for (size_t i = 0; i + 3 < a.px.size(); i += 4) n += (a.px[i] == kClear.r && a.px[i + 1] == kClear.g && a.px[i + 2] == kClear.b) ? 1 : 0;
    return n;
}

WorldView viewAt(Vec2 centre) {
    WorldView v;
    v.scale = 1.0f;
    v.screenW = kW;
    v.screenH = kH;
    v.topLeft = {centre.x - kW * 0.5f, centre.y - kH * 0.5f};
    return v;
}

bool havePython() { return std::system("python3 -c \"import json\" > " COSMIC_DECORS_NULL " 2>&1") == 0; }

/// The looks as tools/levelgen/outremonde_decors.py holds them (null without python3: the caller skips).
Json decors() {
    static Json d;
    static bool read = false;
    if (read) return d;
    read = true;
    if (!havePython()) {
        std::printf("  (python3 absent : les ambiances de tools/levelgen/outremonde_decors.py ne sont pas lues)\n");
        return d;
    }
    const fs::path file = fs::temp_directory_path() / "cosmic_outremonde_decors.json";
    const std::string cmd = "python3 tools/levelgen/outremonde_decors.py --json > \"" + Paths::toUtf8(file) + "\"";
    CHECK(std::system(cmd.c_str()) == 0);
    if (auto j = FileUtil::loadJson(file)) d = *j;
    CHECK(d.is_object() && d.size() == std::size(kRegions));
    return d;
}

std::vector<ParallaxLayerDef> planesOf(const Json& look) {
    std::vector<ParallaxLayerDef> out;
    for (const Json& p : look["background"]) out.push_back(ParallaxLayerDef::fromJson(p));
    return out;
}

LevelObject thing(const std::string& id, const char* type, Rect r, Json props) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = "terrain";
    o.rect = r;
    o.props = std::move(props);
    return o;
}

/// A tall world of rooms of 640 px: `regions` as metadata.outremonde.regions, one room of each stacked at the left
/// (region i: the rows i, i + n, ...), a floor in each, Nova's start in the first.
constexpr float kRoomW = 1152.0f, kRoomH = 640.0f;
constexpr int kRows = 7;
Rect roomRect(int row) { return {0.0f, static_cast<float>(row) * kRoomH, kRoomW, kRoomH}; }

LevelData tallWorld(const Json& regions) {
    LevelData l = LevelData::makeEmpty("test_outremonde_decors", "Essai des décors", "sylvanox");
    l.intro.steps.clear();
    l.objects.clear();
    l.bounds = {0.0f, 0.0f, kRoomW, kRoomH * kRows};
    Json rooms = Json::array();
    for (int row = 0; row < kRows; ++row) {
        const Rect r = roomRect(row);
        const std::string region = jstr(regions[static_cast<size_t>(row) % regions.size()], "id");
        rooms.push_back({{"id", "s" + std::to_string(row)}, {"region", region}, {"kind", "salle"}, {"rect", {r.x, r.y, r.w, r.h}}});
        l.objects.push_back(thing("sol" + std::to_string(row), "solid", {r.x, r.bottom() - 32.0f, r.w, 32.0f}, {{"material", "root"}}));
    }
    l.metadata["outremonde"] = {{"version", 1}, {"regions", regions}, {"rooms", rooms}};
    LevelObject start = thing("depart", "player_start", {200.0f, kRoomH - 32.0f - 48.0f, 32.0f, 48.0f}, Json::object());
    start.layer = "gameplay";
    l.objects.push_back(start);
    return l;
}

std::unique_ptr<GameWorld> worldOf(const LevelData& l) {
    auto w = std::make_unique<GameWorld>(stage().ws(), WorldMode::Play);
    CHECK(w->load(l));
    w->seedGameplay(1);
    return w;
}

/// Nova's feet on the floor of the room `row`.
Vec2 feetIn(int row) { return {roomRect(row).center().x, roomRect(row).bottom() - 32.0f}; }

/// The world moved on by `seconds`, the backdrop drawn every other step as the game draws it (the fade follows it).
void play(GameWorld& w, GameRenderer& gr, float seconds, const WorldView& v) {
    Renderer& r = stage().r();
    for (int i = 0; i < static_cast<int>(std::lround(seconds * 120.0f)); ++i) {
        w.fixedUpdate(PlayerInput{}, kStep);
        if (i % 2 == 1) shot(r, 16, 16, [&] { gr.renderBackground(r, w, v, false); });
    }
}

}  // namespace

TEST_CASE("outremonde decors: the materials and the platforms of the regions are drawn from THEIR rows") {
    Stage& s = stage();
    // Declared everywhere the game looks them up (an unknown name is drawn as ruin_stone, or as row 0, without a word).
    const ObjectTypeInfo* solid = ObjectTypes::find("solid");
    const ObjectTypeInfo* oneway = ObjectTypes::find("oneway");
    CHECK(solid && oneway);
    auto offers = [](const ObjectTypeInfo* t, const char* key, const char* value) {
        if (!t) return false;
        for (const auto& p : t->props)
            if (p.key == key) return std::find(p.options.begin(), p.options.end(), value) != p.options.end() && p.options.size() == p.optionLabels.size();
        return false;
    };
    const auto rows = s.res().json("textures/tiles/platforms.json");
    CHECK(rows.has_value());
    const Image sheet = asset("textures/tiles/platforms.png");
    CHECK(sheet.w == 48 && sheet.h == 16 * (kFirstRow + static_cast<int>(std::size(kStyles))));

    // One wall and one platform every 112 px: the picture grows with the regions (480 px held four, not five).
    const int shotW = 16 + 112 * static_cast<int>(std::size(kStyles));
    LevelData l = LevelData::makeEmpty("test_decors_rows", "Rangées", "sylvanox");
    l.objects.clear();
    l.bounds = {0.0f, 0.0f, static_cast<float>(shotW), 160.0f};
    for (int i = 0; i < static_cast<int>(std::size(kStyles)); ++i) {
        const float x = 16.0f + 80.0f * static_cast<float>(i);  // on the 16-pixel grid of the tiles, 80 px apart
        CHECK(TerrainRenderer::supportsMaterial(kMaterials[i]));
        CHECK(offers(solid, "material", kMaterials[i]));
        CHECK(offers(oneway, "style", kStyles[i]));
        CHECK(rows && jget<int>((*rows)["styles"], kStyles[i], -1) == kFirstRow + i);
        l.objects.push_back(thing("mur" + std::to_string(i), "solid", {x, 64.0f, 64.0f, 80.0f}, {{"material", kMaterials[i]}, {"decorTop", false}}));
        l.objects.push_back(thing("pont" + std::to_string(i), "oneway", {x + 16.0f, 16.0f, 48.0f, 16.0f}, {{"style", kStyles[i]}}));
    }
    TerrainRenderer terrain;
    terrain.build(s.r(), s.res(), l);
    const Image got = shot(s.r(), shotW, 160, [&] {
        WorldView v;
        v.screenW = shotW;
        v.screenH = 160;
        s.r().setView(v);
        terrain.render(s.r(), "terrain");
    });
    CHECK(got.w == shotW && got.h == 160);
    if (got.w != shotW || sheet.w != 48) return;
    auto same = [](const uint8_t* a, const uint8_t* b) { return a[0] == b[0] && a[1] == b[1] && a[2] == b[2]; };
    for (int i = 0; i < static_cast<int>(std::size(kStyles)); ++i) {
        const int x0 = 16 + 80 * i;
        // The tile in the middle of the wall (full on every side): one of the 16 insides of ITS sheet, never ruin_stone's.
        auto insideOf = [&](const Image& tiles) {
            for (int v = 0; v < 16; ++v) {
                bool all = true;
                for (int y = 0; y < 16 && all; ++y)
                    for (int x = 0; x < 16 && all; ++x) all = same(got.at(x0 + 32 + x, 64 + 32 + y), tiles.at(v * 16 + x, 16 + y));
                if (all) return true;
            }
            return false;
        };
        CHECK(insideOf(asset(std::string("textures/tiles/") + kMaterials[i] + ".png")));
        CHECK(!insideOf(asset("textures/tiles/ruin_stone.png")));
        // The platform of three cells: left cap, middle, right cap of ITS row; where the row is see-through, nothing.
        size_t solidPx = 0, wrong = 0, fromRow0 = 0;
        for (int y = 0; y < 16; ++y)
            for (int x = 0; x < 48; ++x) {
                const uint8_t* mine = sheet.at(x, (kFirstRow + i) * 16 + y);
                const uint8_t* drawn = got.at(x0 + 16 + x, 16 + y);
                if (mine[3] == 255) {
                    ++solidPx;
                    wrong += same(drawn, mine) ? 0 : 1;
                    fromRow0 += same(drawn, sheet.at(x, y)) && sheet.at(x, y)[3] == 255 ? 1 : 0;
                } else if (mine[3] == 0) {
                    wrong += same(drawn, &kClear.r) ? 0 : 1;
                }
            }
        std::printf("  %s / %s : rangée %d, %zu pixels pleins, %zu faux, %zu communs avec la rangée 0\n", kMaterials[i], kStyles[i], kFirstRow + i,
                    solidPx, wrong, fromRow0);
        CHECK(solidPx > 150);
        CHECK(wrong == 0);
        CHECK(fromRow0 < solidPx / 4);  // not the ruin bridge of row 0
    }
}

TEST_CASE("outremonde decors: the generators' files and the looks are up to date (--check)") {
    // Needs Python with numpy and Pillow (the asset tools); skipped without them.
    if (std::system("python3 -c \"import numpy, PIL\" > " COSMIC_DECORS_NULL " 2>&1") != 0) {
        std::printf("  (python3 + numpy + Pillow absents : vérification des décors de l'Outremonde sautée)\n");
        return;
    }
    CHECK(std::system("python3 tools/assetgen/environment/outremonde_conduits.py --check > " COSMIC_DECORS_NULL " 2>&1") == 0);
    CHECK(std::system("python3 tools/assetgen/environment/outremonde_sables.py --check > " COSMIC_DECORS_NULL " 2>&1") == 0);
    CHECK(std::system("python3 tools/assetgen/environment/outremonde_forge.py --check > " COSMIC_DECORS_NULL " 2>&1") == 0);
    CHECK(std::system("python3 tools/assetgen/environment/outremonde_lacs.py --check > " COSMIC_DECORS_NULL " 2>&1") == 0);
    CHECK(std::system("python3 tools/assetgen/environment/outremonde_coeur.py --check > " COSMIC_DECORS_NULL " 2>&1") == 0);
    CHECK(std::system("python3 tools/assetgen/environment/outremonde_cite.py --check > " COSMIC_DECORS_NULL " 2>&1") == 0);
    CHECK(std::system("python3 tools/levelgen/outremonde_decors.py --check > " COSMIC_DECORS_NULL " 2>&1") == 0);
}

TEST_CASE("outremonde decors: a plane that scrolls drifts with the world's shown time, the others stay") {
    Stage& s = stage();
    // The plane alone: not at the same place at t = 0 and at t = 10 s; back at t = 0, the same picture (a replay).
    ParallaxBackground drifting, still;
    drifting.load(s.res(), {ParallaxLayerDef::fromJson({{"texture", "backgrounds/outremonde_conduits/abyss.png"}, {"factor", {0.4, 0.2}}, {"scroll", {5, 0}}})}, 0.0f);
    still.load(s.res(), {ParallaxLayerDef::fromJson({{"texture", "backgrounds/outremonde_conduits/abyss.png"}, {"factor", {0.4, 0.2}}})}, 0.0f);
    CHECK(!drifting.empty());
    const WorldView v = viewAt({0.0f, 0.0f});
    auto at = [&](ParallaxBackground& p, float t) {
        p.setTime(t);
        return shot(s.r(), kW, kH, [&] { p.render(s.r(), v, false); });
    };
    const Image t0 = at(drifting, 0.0f), t10 = at(drifting, 10.0f), again = at(drifting, 0.0f);
    std::printf("  plan « scroll » : %zu pixels changés entre t = 0 et t = 10 s\n", changed(t0, t10));
    CHECK(changed(t0, t10) > 500);
    CHECK(worst(t0, again) == 0);
    CHECK(worst(at(still, 0.0f), at(still, 10.0f)) == 0);
    CHECK(worst(at(still, 0.0f), t0) == 0);  // at t = 0, where it was drawn before the clock ran

    // In the game: the renderer gives its planes the world's shown time (it gave them 0 for ever).
    LevelData l = LevelData::makeEmpty("test_decors_scroll", "Dérive", "sylvanox");
    l.intro.steps.clear();
    l.background.push_back(ParallaxLayerDef::fromJson({{"texture", "backgrounds/outremonde_conduits/abyss.png"}, {"factor", {0.4, 0.2}}, {"scroll", {5, 0}}}));
    auto w = worldOf(l);
    GameRenderer gr;
    gr.build(s.r(), s.res(), *w);
    const WorldView cam = viewAt(l.bounds.center());
    auto picture = [&] { return shot(s.r(), kW, kH, [&] { gr.renderBackground(s.r(), *w, cam, false); }); };
    const Image before = picture();
    CHECK(worst(before, picture()) == 0);  // the same shown time: the same picture
    const float shown = w->shownTime();
    for (int i = 0; i < 1200; ++i) w->fixedUpdate(PlayerInput{}, kStep);
    CHECK(w->shownTime() > shown + 9.0f);
    const Image after = picture();
    std::printf("  dans le jeu : %zu pixels changés après %.1f s montrées\n", changed(before, after), static_cast<double>(w->shownTime() - shown));
    CHECK(changed(before, after) > 500);
}

TEST_CASE("outremonde decors: a region reads its backdrop; without one it keeps the level's (the world as shipped too)") {
    // The world as shipped: Le Seuil and Les Racines suspendues declare nothing.
    std::string err;
    const auto shipped = outremonde::loadLevel(&err);
    CHECK(shipped.has_value());
    if (shipped) {
        const outremonde::Layout lay = outremonde::Layout::of(*shipped);
        CHECK(lay.regions.size() >= 2);
        for (const outremonde::Region& reg : lay.regions) {
            if (reg.id != "seuil" && reg.id != "racines") continue;
            CHECK(reg.background.empty());
            CHECK(!reg.backgroundColor && !reg.ambientLight);
        }
    }
    const Json looks = decors();
    if (!looks.is_object()) return;
    Json regions = Json::array();
    regions.push_back({{"id", "racines"}, {"name", "Les Racines suspendues"}, {"color", "#6fd58a"}});
    for (const char* id : kRegions) {
        Json r = {{"id", id}, {"name", id}, {"color", "#ffffff"}};
        for (const char* key : {"background", "backgroundColor", "ambientLight"}) r[key] = looks[id][key];
        regions.push_back(r);
    }
    regions.push_back({{"id", "lueur"}, {"name", "Une lumière seule"}, {"color", "#ffffff"}, {"ambientLight", "#102030"}});
    const LevelData l = tallWorld(regions);
    const outremonde::Layout lay = outremonde::Layout::of(l);
    const size_t n = std::size(kRegions) + 2;  // les Racines, les régions dessinées, une lumière seule
    CHECK(lay.regions.size() == n);
    if (lay.regions.size() != n) return;
    CHECK(lay.regions[0].background.empty() && !lay.regions[0].backgroundColor && !lay.regions[0].ambientLight);
    for (size_t i = 0; i < std::size(kRegions); ++i) {
        const outremonde::Region& reg = lay.regions[i + 1];
        const Json& look = looks[kRegions[i]];
        CHECK(reg.background.size() == look["background"].size());
        CHECK(reg.backgroundColor && *reg.backgroundColor == Color::fromHex(jstr(look, "backgroundColor")));
        CHECK(reg.ambientLight && *reg.ambientLight == Color::fromHex(jstr(look, "ambientLight")));
        // Every plane's image is in the game, and counted with the level (preloaded, packed with it).
        for (const ParallaxLayerDef& p : reg.background) CHECK(stage().res().exists(p.texture));
    }
    CHECK(lay.regions[n - 1].background.empty() && !lay.regions[n - 1].backgroundColor && lay.regions[n - 1].ambientLight);
    // A hostile list is cut short, a plane that is no object is dropped.
    Json many = Json::array();
    for (int i = 0; i < 40; ++i) many.push_back({{"texture", "backgrounds/outremonde_forge/far.png"}});
    many.push_back("x");
    LevelData h = l;
    h.metadata["outremonde"]["regions"] = Json::array({{{"id", "trop"}, {"background", many}, {"backgroundColor", 12}}});
    const outremonde::Layout cut = outremonde::Layout::of(h);
    CHECK(cut.regions.size() == 1 && cut.regions[0].background.size() == outremonde::kMaxRegionPlanes);
    CHECK(cut.regions[0].backgroundColor && *cut.regions[0].backgroundColor == h.backgroundColor);  // unreadable: the level's
}

TEST_CASE("outremonde decors: the game shows the region of Nova's room, and fades to the next one's backdrop") {
    Stage& s = stage();
    const Json looks = decors();
    if (!looks.is_object()) return;
    Json regions = Json::array();
    regions.push_back({{"id", "racines"}, {"name", "Les Racines suspendues"}, {"color", "#6fd58a"}});
    Json forge = {{"id", "forge"}, {"name", "La Forge noyée"}, {"color", "#ff5f3d"}};
    for (const char* key : {"background", "backgroundColor", "ambientLight"}) forge[key] = looks["forge"][key];
    regions.push_back(forge);
    const LevelData l = tallWorld(regions);  // rows 0, 2, 4, 6: racines; 1, 3, 5: forge
    auto w = worldOf(l);
    GameRenderer gr;
    gr.build(s.r(), s.res(), *w);
    // The same level with no region at all: what « the level's own backdrop » looks like.
    LevelData bare = l;
    bare.metadata = Json::object();
    auto wBare = worldOf(bare);
    GameRenderer grBare;
    grBare.build(s.r(), s.res(), *wBare);

    const Color forgeBack = Color::fromHex(jstr(looks["forge"], "backgroundColor")), forgeLight = Color::fromHex(jstr(looks["forge"], "ambientLight"));
    auto pictureOf = [&](GameRenderer& g, GameWorld& world, int row) {
        g.setParallaxReference(roomRect(row).center().y);  // as GameScene::outremondeUpdate
        const WorldView v = viewAt(roomRect(row).center());
        return shot(s.r(), kW, kH, [&] { g.renderBackground(s.r(), world, v, false); });
    };
    // On arrival (a room of Les Racines, which declares nothing): the level's backdrop, at once, no fade.
    w->startAt(feetIn(0));
    wBare->startAt(feetIn(0));
    const Image racines = pictureOf(gr, *w, 0);
    CHECK(gr.shownRegion() == "racines");
    CHECK(gr.regionFade() == 1.0f);
    CHECK(worst(racines, pictureOf(grBare, *wBare, 0)) == 0);
    CHECK(gr.backgroundColorShown(l) == l.backgroundColor);
    CHECK(gr.ambientLightShown(l) == l.ambientLight);
    CHECK(uncovered(racines) == 0);

    // Into a room of La Forge noyée: the fade starts from what was shown…
    w->startAt(feetIn(1));
    const Image entering = pictureOf(gr, *w, 0);
    CHECK(gr.shownRegion() == "forge");
    CHECK(gr.regionFade() < 0.05f);
    CHECK(changed(entering, racines) < static_cast<size_t>(kW * kH) / 100);
    // … is half way after 0.3 s (neither backdrop), and ends on the forge's own after 0.6 s.
    play(*w, gr, GameRenderer::kRegionFade * 0.5f, viewAt(roomRect(1).center()));
    CHECK(gr.regionFade() > 0.35f && gr.regionFade() < 0.65f);
    const Color half = gr.ambientLightShown(l);
    CHECK(!(half == l.ambientLight) && !(half == forgeLight));
    play(*w, gr, GameRenderer::kRegionFade * 0.5f + 0.1f, viewAt(roomRect(1).center()));
    CHECK(gr.regionFade() == 1.0f);
    CHECK(gr.backgroundColorShown(l) == forgeBack);
    CHECK(gr.ambientLightShown(l) == forgeLight);
    const Image shownForge = pictureOf(gr, *w, 1);
    // The forge's planes drawn alone, at the same shown time: the very picture the game ends on.
    ParallaxBackground alone;
    alone.load(s.res(), planesOf(looks["forge"]), roomRect(1).center().y);
    alone.setTime(w->shownTime());
    const WorldView v1 = viewAt(roomRect(1).center());
    const Image wanted = shot(s.r(), kW, kH, [&] {
        s.r().fillRect({0, 0, static_cast<float>(kW), static_cast<float>(kH)}, forgeBack);
        alone.render(s.r(), v1, false);
    });
    CHECK(worst(shownForge, wanted) == 0);
    CHECK(changed(shownForge, racines) > static_cast<size_t>(kW * kH) / 2);
    CHECK(uncovered(shownForge) == 0);

    // Back to Les Racines: the level's own again, after the fade; a rebuilt terrain keeps the region shown.
    w->startAt(feetIn(2));
    play(*w, gr, GameRenderer::kRegionFade + 0.2f, viewAt(roomRect(2).center()));
    CHECK(gr.shownRegion() == "racines" && gr.regionFade() == 1.0f);
    gr.rebuildTerrain(s.r(), s.res(), *w);
    CHECK(gr.shownRegion() == "racines" && gr.regionFade() == 1.0f);
    CHECK(gr.ambientLightShown(l) == l.ambientLight);
    wBare->startAt(feetIn(2));
    for (int i = 0; wBare->shownTime() < w->shownTime() - kStep * 0.5f && i < 2000; ++i) wBare->fixedUpdate(PlayerInput{}, kStep);
    CHECK(worst(pictureOf(gr, *w, 2), pictureOf(grBare, *wBare, 2)) == 0);
}

TEST_CASE("outremonde decors: the world as shipped is drawn as before, to the pixel (no region field: the level's own backdrop)") {
    Stage& s = stage();
    std::string err;
    const auto shipped = outremonde::loadLevel(&err);
    CHECK(shipped.has_value());
    if (!shipped) return;
    const LevelData& l = *shipped;
    const outremonde::Layout lay = outremonde::Layout::of(l);
    auto w = worldOf(l);
    GameRenderer gr;
    gr.build(s.r(), s.res(), *w);
    CHECK(w->shownTime() == 0.0f);
    // What the game drew before the regions could have a backdrop: the level's colour, then the level's planes.
    ParallaxBackground before;
    before.load(s.res(), l.background, l.bounds.center().y);
    size_t seen = 0;
    std::string last;
    for (const outremonde::Room& room : lay.rooms) {
        if (room.rect.h < 600.0f || room.region == last) continue;  // one room of each region, then the next one met
        last = room.region;
        ++seen;
        w->startAt({room.rect.center().x, room.rect.center().y});
        gr.setParallaxReference(room.rect.center().y);
        before.setReferenceY(room.rect.center().y);
        const WorldView v = viewAt(room.rect.center());
        const Image now = shot(s.r(), kW, kH, [&] { gr.renderBackground(s.r(), *w, v, false); });
        const Image was = shot(s.r(), kW, kH, [&] {
            s.r().fillRect({0, 0, static_cast<float>(kW), static_cast<float>(kH)}, l.backgroundColor);
            before.render(s.r(), v, false);
        });
        CHECK(worst(now, was) == 0);
        CHECK(uncovered(now) == 0);
        // (From one region to the next a fade runs, between two looks that are the same one: nothing to see.)
        CHECK(gr.backgroundColorShown(l) == l.backgroundColor);
        CHECK(gr.ambientLightShown(l) == l.ambientLight);
    }
    CHECK(seen >= 2);
    std::printf("  monde livré : %zu salles comparées au pixel\n", seen);
}

TEST_CASE("outremonde decors: the backdrop's clock neither jumps nor goes back in a pause, and stands still in the editor and the previews") {
    Stage& s = stage();
    const Json looks = decors();
    if (!looks.is_object()) return;
    Json region = {{"id", "conduits"}, {"name", "Les Conduits"}, {"color", "#ffffff"}};
    for (const char* key : {"background", "backgroundColor", "ambientLight"}) region[key] = looks["conduits"][key];
    LevelData l = tallWorld(Json::array({region}));
    l.background = planesOf(looks["conduits"]);  // the level's own planes scroll too: what the editor shows
    const WorldView v = viewAt(roomRect(0).center());
    auto picture = [&](GameRenderer& g, GameWorld& world) {
        g.setParallaxReference(roomRect(0).center().y);
        return shot(s.r(), kW, kH, [&] { g.renderBackground(s.r(), world, v, false); });
    };
    // A preview (a world built and never stepped): time 0, the picture of before.
    auto w = worldOf(l);
    GameRenderer gr;
    gr.build(s.r(), s.res(), *w);
    CHECK(w->shownTime() == 0.0f);
    const Image still = picture(gr, *w);
    // In game the clock only goes forward, by the steps played...
    float last = 0.0f;
    for (int i = 0; i < 360; ++i) {
        w->fixedUpdate(PlayerInput{}, kStep);
        CHECK(w->shownTime() >= last);
        CHECK(w->shownTime() - last < kStep * 1.5f);
        last = w->shownTime();
    }
    const Image playing = picture(gr, *w);
    CHECK(changed(playing, still) > 0);
    // ... and a pause, the map or a screen of the base (no step played, the world drawn or not): the same time, the
    // same picture on the way back, however long it lasted and whatever was drawn meanwhile.
    for (int i = 0; i < 50; ++i) {
        w->update(0.5f);  // the frames of a pause: the display's own clock, not the world's
        if (i % 10 == 0) shot(s.r(), 16, 16, [&] { gr.renderBackground(s.r(), *w, v, true); });  // the pause map
    }
    CHECK(w->shownTime() == last);
    CHECK(worst(picture(gr, *w), playing) == 0);

    // The editor's canvas: its world's shown time runs (objects move there), the backdrop stays the still picture.
    auto ed = std::make_unique<GameWorld>(s.ws(), WorldMode::Editor);
    CHECK(ed->load(l));
    GameRenderer grEd;
    grEd.build(s.r(), s.res(), *ed);
    const Image edBefore = picture(grEd, *ed);
    for (int i = 0; i < 600; ++i) ed->fixedUpdate(PlayerInput{}, kStep);
    CHECK(worst(picture(grEd, *ed), edBefore) == 0);
    CHECK(worst(edBefore, still) == 0);
    CHECK(grEd.shownRegion().empty());  // and no region followed there: the level's own backdrop, as before
}

TEST_CASE("outremonde decors: the same picture at the top, the middle and the bottom of a tall world; no bare band in a room") {
    Stage& s = stage();
    const Json looks = decors();
    if (!looks.is_object()) return;
    for (const char* id : kRegions) {
        Json region = {{"id", id}, {"name", id}, {"color", "#ffffff"}};
        for (const char* key : {"background", "backgroundColor", "ambientLight"}) region[key] = looks[id][key];
        const LevelData l = tallWorld(Json::array({region}));  // 4480 px tall, as the world shipped
        auto w = worldOf(l);
        GameRenderer gr;
        gr.build(s.r(), s.res(), *w);
        // The camera in the middle of a room, the reference where the game puts it (the middle of that room,
        // GameScene::outremondeUpdate): at the top, the middle and the bottom of the world, the very same picture.
        auto picture = [&](int row, float dy, bool front) {
            w->startAt(feetIn(row));
            gr.setParallaxReference(roomRect(row).center().y);
            const WorldView v = viewAt(roomRect(row).center() + Vec2{0.0f, dy});
            return shot(s.r(), kW, kH, [&] {
                if (front) {
                    RenderOptions opt;
                    opt.lighting = false;
                    gr.render(s.r(), s.res(), *w, v, 1.0f, opt);  // the world too: its foreground plane over it
                } else {
                    gr.renderBackground(s.r(), *w, v, false);
                }
            });
        };
        const Image top = picture(0, 0.0f, false), middle = picture(kRows / 2, 0.0f, false), bottom = picture(kRows - 1, 0.0f, false);
        CHECK(gr.shownRegion() == id);
        CHECK(worst(top, middle) == 0);
        CHECK(worst(top, bottom) == 0);
        CHECK(uncovered(top) == 0);
        // Without that reference (the level's middle, as after a build), a plane that follows the camera in height is
        // 2 km away at the top of this world: the two notes disagreed on this, and the game does re-centre per room.
        const bool moves = std::any_of(looks[id]["background"].begin(), looks[id]["background"].end(), [](const Json& p) {
            return !jget<bool>(p, "fill", false) && !jget<bool>(p, "foreground", false) && p["factor"][1].get<float>() != 0.0f;
        });
        gr.setParallaxReference(l.bounds.center().y);
        const WorldView vTop = viewAt(roomRect(0).center());
        const Image offCentre = shot(s.r(), kW, kH, [&] { gr.renderBackground(s.r(), *w, vTop, false); });
        CHECK((changed(offCentre, top) > 1000) == moves);
        CHECK(uncovered(offCentre) == 0);

        // In a room: the camera as high and as low as it goes (the room's edges). Nothing bare, and no plane's cut edge:
        // a plane with no « fillAbove » (« fillBelow ») is either still beyond the view's edge, or ends on see-through rows.
        const float reach = (kRoomH - static_cast<float>(kH)) * 0.5f;
        for (float dy : {-reach, reach}) {
            CHECK(uncovered(picture(1, dy, false)) == 0);
            CHECK(uncovered(picture(1, dy, true)) == 0);
        }
        for (const Json& p : looks[id]["background"]) {
            const ParallaxLayerDef d = ParallaxLayerDef::fromJson(p);
            if (d.fill || d.foreground) continue;
            const Image img = asset(d.texture);
            CHECK(img.h == 360);
            if (img.h != 360) continue;
            auto rowOpen = [&](int y) {
                for (int x = 0; x < img.w; ++x)
                    if (img.at(x, y)[3] != 0) return false;
                return true;
            };
            // Its top on the screen (view pixels from the view's top) when the camera is `dy` from the room's middle.
            auto topAt = [&](float dy) { return d.offset.y - dy * d.factor.y + static_cast<float>(kH) * 0.5f - static_cast<float>(img.h) * 0.5f; };
            const float highest = topAt(-reach), lowest = topAt(reach) + static_cast<float>(img.h);
            const bool cutAbove = !d.fillAbove.a && highest > 0.0f && !rowOpen(0);
            const bool cutBelow = !d.fillBelow.a && lowest < static_cast<float>(kH) && !rowOpen(img.h - 1);
            if (cutAbove || cutBelow) std::printf("  %s : bord coupé visible (haut %.0f, bas %.0f)\n", d.texture.c_str(), static_cast<double>(highest), static_cast<double>(lowest));
            CHECK(!cutAbove);
            CHECK(!cutBelow);
        }
        std::printf("  %s : même image en haut, au milieu et en bas du monde ; aucune bande dans une salle\n", id);
    }
}
