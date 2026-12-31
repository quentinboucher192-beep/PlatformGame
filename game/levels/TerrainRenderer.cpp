#include "game/levels/TerrainRenderer.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <set>
#include <unordered_map>

#include <SDL3/SDL_timer.h>

#include "engine/core/Log.h"
#include "engine/core/Random.h"
#include "engine/resources/ResourceManager.h"
#include "game/outremonde/Camouflage.h"

namespace cosmic {

namespace {
// Every terrain material (same list as the `solid` object type); index + 1 is stored per tile.
// Titan 19: Aethra's two (sanctum_stone, nebula_rock) drawn with their own tiles (before: as ruin_stone).
// L'Outremonde's (Conduits, Sables creux, Forge noyée, Mer de nuages, Cité des engrenages) last, in the order of its regions: a new one goes at the END.
const char* kMaterials[] = {"ruin_stone", "ancient_metal", "crystal",     "root",      "basalt",       "obsidian",
                            "forge_metal", "glacier_ice",  "snow_rock",   "frost_metal", "sanctum_stone", "nebula_rock",
                            "conduit_iron", "hollow_sandstone", "drowned_slag", "cloud_bank",
                            "pale_limestone", "heart_stone",
                            "wreck_plank", "crystal_rock", "brass_cobble", "hanging_loam", "moon_regolith", "packed_dust"};
constexpr int kMaterialCount = static_cast<int>(sizeof(kMaterials) / sizeof(kMaterials[0]));

struct Grid {
    int x0 = 0, y0 = 0, w = 0, h = 0;
    std::vector<uint8_t> mat;  // 0 = empty, else material index + 1
    std::vector<uint8_t> deco; // surface decoration allowed
    std::vector<uint8_t> secret;  // 2.172: a secret wall's tile (joined to its neighbours, drawn apart over the actors)
    bool secretAt(int x, int y) const {
        if (secret.empty() || x < x0 || y < y0 || x >= x0 + w || y >= y0 + h) return false;
        return secret[(y - y0) * w + (x - x0)] != 0;
    }
    uint8_t at(int x, int y) const {
        if (x < x0 || y < y0 || x >= x0 + w || y >= y0 + h) return 0;
        return mat[(y - y0) * w + (x - x0)];
    }
    bool decoAt(int x, int y) const {
        if (x < x0 || y < y0 || x >= x0 + w || y >= y0 + h) return false;
        return deco[(y - y0) * w + (x - x0)] != 0;
    }
};

int floorDiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
}  // namespace

bool TerrainRenderer::supportsMaterial(const std::string& material) {
    for (const char* m : kMaterials)
        if (material == m) return true;
    return false;
}

void TerrainRenderer::loadTilesets(ResourceManager& res) {
    tilesets_.clear();
    for (const char* m : kMaterials) {
        auto j = res.json(std::string("textures/tiles/") + m + ".json");
        if (!j) continue;
        Tileset t;
        t.name = m;
        t.texture = res.texture(jstr(*j, "texture"));
        t.tileSize = jget<int>(*j, "tileSize", 16);
        t.maskRow = jget<int>(*j, "maskRow", 0);
        t.variantRow = jget<int>(*j, "variantRow", 1);
        t.variantCount = std::max(1, jget<int>(*j, "variantCount", 16));
        t.innerCornerRow = jget<int>(*j, "innerCornerRow", 2);
        t.topDecorRow = jget<int>(*j, "topDecorRow", 3);
        t.topDecorCount = std::max(1, jget<int>(*j, "topDecorCount", 8));
        t.topDecorOffsetY = jget<int>(*j, "topDecorOffsetY", -12);
        t.mapColor = colorFromJson(j->value("mapColor", Json()), t.mapColor);
        tilesets_[m] = t;
    }
    platformRows_.clear();
    if (auto pj = res.json("textures/tiles/platforms.json")) {
        platforms_ = res.texture(jstr(*pj, "texture", "textures/tiles/platforms.png"));
        if (pj->contains("styles") && (*pj)["styles"].is_object())
            for (auto& [k, v] : (*pj)["styles"].items())
                if (v.is_number_integer()) platformRows_[k] = v.get<int>();
    }
}

const Tileset* TerrainRenderer::tileset(const std::string& material) const {
    auto it = tilesets_.find(material);
    return it == tilesets_.end() ? nullptr : &it->second;
}

size_t TerrainRenderer::chunkCount() const {
    size_t n = 0;
    for (const auto& [k, v] : chunks_)
        for (const Chunk& c : v) n += c.tex ? 1 : 0;
    return n;
}

uint64_t TerrainRenderer::chunkBytes() const {
    uint64_t n = 0;
    for (const auto& [k, v] : chunks_)
        for (const Chunk& c : v) n += c.tex ? c.tex->bytes() : 0;
    return n;
}

size_t TerrainRenderer::chunkSlots() const {
    size_t n = 0;
    for (const auto& [k, v] : chunks_) n += v.size();
    return n;
}

void TerrainRenderer::clear() {
    chunks_.clear();
    layers_.clear();
    todo_.clear();
}

double TerrainRenderer::now() const {
    return testClock_ >= 0.0 ? testClock_ : static_cast<double>(SDL_GetTicksNS()) * 1e-9;
}

struct TerrainRenderer::Layer {
    Grid g;
    struct Platform {
        Rect rect;
        std::string style;
    };
    std::vector<Platform> plats;
    bool secretOnly = false;  // 2.172: « <layer>#secret »: only the secret walls' tiles of its layer
};

void TerrainRenderer::build(Renderer& r, ResourceManager& res, const LevelData& level) {
    // 2.143: nothing baked here: each chunk when it is first drawn (render), the same image.
    prepare(res, level);
    todo_.clear();
}

void TerrainRenderer::prepare(ResourceManager& res, const LevelData& level) {
    clear();
    loadTilesets(res);

    std::map<std::string, std::vector<const LevelObject*>> solidsByLayer, platformsByLayer;
    for (const auto& o : level.objects) {
        const LevelLayer* l = level.findLayer(o.layer);
        if (l && !l->visible) continue;
        if (o.type == "solid") solidsByLayer[o.layer].push_back(&o);
        if (o.type == "oneway") platformsByLayer[o.layer].push_back(&o);
    }
    // Les passages cachés: what is camouflaged takes the material, the decoration and the layer of the solid nearest
    // to it, its cells laid with that solid's (so the tiles around run on over it, edges and joints alike).
    struct CamoRect {
        Rect rect;
        int mi = 1;
        bool deco = false;
        size_t entry = 0;
    };
    std::map<std::string, std::vector<CamoRect>> camoByLayer;
    camo_.clear();
    if (camouflage_)
        for (const auto& o : level.objects) {
            if (!camo::bakedAsRock(o.type) || !o.prop<bool>("camoufle", false)) continue;
            // The solid it shares the longest edge with (the wall it is cut in, not the floor of another region it stands
            // on: its tiles then run on with that wall's); none touching it: the nearest one.
            const Vec2 c = o.rect.center();
            const Rect& a = o.rect;
            const LevelObject* best = nullptr;
            float bestD = 1e30f, bestEdge = 0.0f;
            for (const auto& q : level.objects) {
                if (q.type != "solid" || q.prop<bool>("secret", false)) continue;
                const LevelLayer* l = level.findLayer(q.layer);
                if (l && !l->visible) continue;
                const Rect& b = q.rect;
                const float ox = std::min(a.right(), b.right()) - std::max(a.x, b.x), oy = std::min(a.bottom(), b.bottom()) - std::max(a.y, b.y);
                const bool side = std::abs(a.right() - b.x) < 0.5f || std::abs(b.right() - a.x) < 0.5f;
                const bool above = std::abs(b.bottom() - a.y) < 0.5f, below = std::abs(a.bottom() - b.y) < 0.5f;
                // A floor under it counts half: at the foot of a wall, the wall it is cut in wins over the ground.
                const float edge = std::max({side && oy > 0.0f ? oy : 0.0f, above && ox > 0.0f ? ox : 0.0f, below && ox > 0.0f ? ox * 0.5f : 0.0f});
                const float dx = std::max({b.x - c.x, 0.0f, c.x - b.right()}), dy = std::max({b.y - c.y, 0.0f, c.y - b.bottom()});
                const float d = dx * dx + dy * dy;
                if (edge > bestEdge + 0.01f || (std::abs(edge - bestEdge) <= 0.01f && d < bestD)) bestEdge = edge, bestD = d, best = &q;
            }
            CamoRect cr;
            cr.rect = o.rect;
            const std::string m = best ? best->propStr("material", "ruin_stone") : std::string("ruin_stone");
            for (int i = 0; i < kMaterialCount; ++i)
                if (m == kMaterials[i]) cr.mi = i + 1;
            cr.deco = best && best->prop<bool>("decorTop", true);
            cr.entry = camo_.size();
            const std::string layerId = best ? best->layer : o.layer;
            camo_.push_back({o.id, layerId, {}, false});
            camoByLayer[layerId].push_back(cr);
        }
    std::set<std::string> layers;
    for (auto& [k, v] : solidsByLayer) layers.insert(k);
    for (auto& [k, v] : platformsByLayer) layers.insert(k);
    for (auto& [k, v] : camoByLayer) layers.insert(k);

    for (const auto& layerId : layers) {
        const auto& solids = solidsByLayer[layerId];
        const auto& plats = platformsByLayer[layerId];
        const auto& camos = camoByLayer[layerId];
        auto layer = std::make_shared<Layer>();
        // Tile grid covering every solid of the layer (and what is camouflaged as one).
        Grid& g = layer->g;
        if (!solids.empty() || !camos.empty()) {
            int minX = INT32_MAX, minY = INT32_MAX, maxX = INT32_MIN, maxY = INT32_MIN;
            auto cover = [&](const Rect& r) {
                minX = std::min(minX, static_cast<int>(std::floor(r.x / kTile)));
                minY = std::min(minY, static_cast<int>(std::floor(r.y / kTile)));
                maxX = std::max(maxX, static_cast<int>(std::ceil(r.right() / kTile)));
                maxY = std::max(maxY, static_cast<int>(std::ceil(r.bottom() / kTile)));
            };
            for (const auto* o : solids) cover(o->rect);
            for (const auto& c : camos) cover(c.rect);
            g.x0 = minX;
            g.y0 = minY;
            g.w = std::max(0, maxX - minX);
            g.h = std::max(0, maxY - minY);
            if (static_cast<int64_t>(g.w) * g.h > 4'000'000) {
                Log::error("Terrain layer '{}' too large to bake", layerId);
                continue;
            }
            g.mat.assign(static_cast<size_t>(g.w) * g.h, 0);
            g.deco.assign(static_cast<size_t>(g.w) * g.h, 0);
            for (const auto* o : solids)
                if (o->prop<bool>("secret", false)) g.secret.assign(static_cast<size_t>(g.w) * g.h, 0);
            for (const auto* o : solids) {
                int mi = 1;
                std::string m = o->propStr("material", "ruin_stone");
                for (int i = 0; i < kMaterialCount; ++i)
                    if (m == kMaterials[i]) mi = i + 1;
                bool deco = o->prop<bool>("decorTop", true);
                const bool secret = o->prop<bool>("secret", false);
                int tx0 = static_cast<int>(std::floor(o->rect.x / kTile)), tx1 = static_cast<int>(std::ceil(o->rect.right() / kTile));
                int ty0 = static_cast<int>(std::floor(o->rect.y / kTile)), ty1 = static_cast<int>(std::ceil(o->rect.bottom() / kTile));
                for (int y = ty0; y < ty1; ++y)
                    for (int x = tx0; x < tx1; ++x) {
                        size_t idx = static_cast<size_t>((y - g.y0) * g.w + (x - g.x0));
                        g.mat[idx] = static_cast<uint8_t>(mi);
                        g.deco[idx] = deco ? 1 : 0;
                        if (!g.secret.empty()) g.secret[idx] = secret ? 1 : 0;
                    }
            }
            // Camouflaged: on the cells no solid holds (the ones given back when it shows, reveal()).
            for (const auto& c : camos) {
                const int tx0 = static_cast<int>(std::floor(c.rect.x / kTile)), tx1 = static_cast<int>(std::ceil(c.rect.right() / kTile));
                const int ty0 = static_cast<int>(std::floor(c.rect.y / kTile)), ty1 = static_cast<int>(std::ceil(c.rect.bottom() / kTile));
                for (int y = ty0; y < ty1; ++y)
                    for (int x = tx0; x < tx1; ++x) {
                        const size_t idx = static_cast<size_t>((y - g.y0) * g.w + (x - g.x0));
                        if (g.mat[idx]) continue;
                        g.mat[idx] = static_cast<uint8_t>(c.mi);
                        g.deco[idx] = c.deco ? 1 : 0;
                        camo_[c.entry].cells.push_back({x, y});
                    }
            }
        }

        // Which chunks contain something?
        std::set<std::pair<int, int>> used;
        for (int y = 0; y < g.h; ++y)
            for (int x = 0; x < g.w; ++x)
                if (g.mat[static_cast<size_t>(y * g.w + x)])
                    used.insert({floorDiv(g.x0 + x, kChunkTiles), floorDiv(g.y0 + y, kChunkTiles)});
        for (const auto* p : plats) {
            int tx0 = static_cast<int>(std::floor(p->rect.x / kTile)), tx1 = static_cast<int>(std::ceil(p->rect.right() / kTile));
            int ty = static_cast<int>(std::floor(p->rect.y / kTile));
            for (int x = tx0; x < tx1; ++x) used.insert({floorDiv(x, kChunkTiles), floorDiv(ty, kChunkTiles)});
        }

        for (const auto* p : plats) layer->plats.push_back({p->rect, p->propStr("style", "ruin_bridge")});
        layers_[layerId] = layer;
        // In the order build() always baked them (layer, then chunk): the same drawing order.
        std::vector<Chunk>& list = chunks_[layerId];
        for (const auto& c : used) {
            todo_.push_back({layerId, c});
            list.push_back({c.first, c.second, nullptr, 0.0});
        }
        // 2.172: its secret walls, a layer of their own (GameRenderer draws it over the actors, fading).
        if (!g.secret.empty()) {
            auto hidden = std::make_shared<Layer>();
            hidden->g = g;
            hidden->secretOnly = true;
            std::set<std::pair<int, int>> cells;
            for (int y = 0; y < g.h; ++y)
                for (int x = 0; x < g.w; ++x)
                    if (g.secret[static_cast<size_t>(y * g.w + x)]) cells.insert({floorDiv(g.x0 + x, kChunkTiles), floorDiv(g.y0 + y, kChunkTiles)});
            const std::string id = layerId + "#secret";
            layers_[id] = hidden;
            for (const auto& c : cells) {
                todo_.push_back({id, c});
                chunks_[id].push_back({c.first, c.second, nullptr, 0.0});
            }
        }
    }
}

void TerrainRenderer::reveal(const std::string& objectId) {
    for (Camo& c : camo_) {
        if (c.shown || c.id != objectId) continue;
        c.shown = true;
        for (const std::string& id : {c.layer, c.layer + "#secret"}) {
            auto layer = layers_.find(id);
            if (layer == layers_.end()) continue;
            Grid& g = layer->second->g;
            std::set<std::pair<int, int>> stale;  // the chunks its cells and their neighbours are drawn in
            for (const auto& [x, y] : c.cells) {
                if (x < g.x0 || y < g.y0 || x >= g.x0 + g.w || y >= g.y0 + g.h) continue;
                const size_t idx = static_cast<size_t>((y - g.y0) * g.w + (x - g.x0));
                g.mat[idx] = 0;
                g.deco[idx] = 0;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx) stale.insert({floorDiv(x + dx, kChunkTiles), floorDiv(y + dy, kChunkTiles)});
            }
            if (auto list = chunks_.find(id); list != chunks_.end())
                for (Chunk& ch : list->second)
                    if (stale.count({ch.cx, ch.cy})) ch.tex.reset();  // baked again when next drawn (render)
        }
    }
}

bool TerrainRenderer::camouflaged(const std::string& objectId) const {
    for (const Camo& c : camo_)
        if (c.id == objectId) return !c.shown;
    return false;
}

size_t TerrainRenderer::pendingChunks() const {
    const size_t baked = chunkCount();
    if (baked >= kMaxPrebaked || chunkBytes() >= kMaxPrebakedBytes) return 0;  // 2.151: high-resolution chunks weigh more
    return std::min(todo_.size(), kMaxPrebaked - baked);
}

size_t TerrainRenderer::bakeSome(Renderer& r, double budgetMs, const Rect* first) {
    const auto start = std::chrono::steady_clock::now();
    const float chunkPx = static_cast<float>(kChunkTiles * kTile);
    const double t = now();
    // 2.151: before any view is drawn (a loading), the screen's scale at zoom 1 (Camera: 270 world pixels high).
    const float viewScale = viewScale_ > 0.0f ? viewScale_ : static_cast<float>(r.height()) / 270.0f;
    size_t done = 0;
    while (pendingChunks() > 0) {
        if (budgetMs >= 0.0 && done > 0 &&
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() >= budgetMs)
            break;
        size_t pick = 0;
        if (first) {
            // The chunks of the area asked first (the part shown), else the next one.
            for (size_t i = 0; i < todo_.size(); ++i) {
                const auto& [cx, cy] = todo_[i].second;
                Rect world{cx * chunkPx - kMargin, cy * chunkPx - kMargin, chunkPx + 2 * kMargin, chunkPx + 2 * kMargin};
                if (world.intersects(*first)) {
                    pick = i;
                    break;
                }
            }
        }
        auto [layerId, c] = todo_[pick];
        todo_.erase(todo_.begin() + static_cast<std::ptrdiff_t>(pick));
        auto it = layers_.find(layerId);
        auto list = chunks_.find(layerId);
        if (it != layers_.end() && list != chunks_.end())
            for (Chunk& ch : list->second)
                if (ch.cx == c.first && ch.cy == c.second && !ch.tex) {
                    bake(r, *it->second, ch, viewScale);
                    ch.used = t;  // baked ahead: kept as if just drawn
                }
        ++done;
    }
    return pendingChunks();
}

void TerrainRenderer::drawTiles(const Layer& layer, int cx, int cy, const std::function<void(const Texture&, const Rect&, const Rect&)>& out) const {
    const Grid& g = layer.g;
    auto draw = [&](const Tileset& ts, int col, int row, float wx, float wy) {
        const Rect src{static_cast<float>(col * ts.tileSize), static_cast<float>(row * ts.tileSize),
                       static_cast<float>(ts.tileSize), static_cast<float>(ts.tileSize)};
        out(*ts.texture, src, {wx, wy, kTile, kTile});
    };
    // Pass 1: tiles + inner corners
    for (int ty = cy * kChunkTiles; ty < (cy + 1) * kChunkTiles; ++ty) {
        for (int tx = cx * kChunkTiles; tx < (cx + 1) * kChunkTiles; ++tx) {
            uint8_t m = g.at(tx, ty);
            if (!m || g.secretAt(tx, ty) != layer.secretOnly) continue;
            const Tileset* ts = tileset(kMaterials[m - 1]);
            if (!ts || !ts->texture) continue;
            int mask = (g.at(tx, ty - 1) == m ? 1 : 0) | (g.at(tx + 1, ty) == m ? 2 : 0) |
                       (g.at(tx, ty + 1) == m ? 4 : 0) | (g.at(tx - 1, ty) == m ? 8 : 0);
            float wx = static_cast<float>(tx * kTile), wy = static_cast<float>(ty * kTile);
            if (mask == 15) {
                uint32_t h = hash2(tx, ty, 7);
                // Mostly the first variants, occasional details.
                int v = (h % 100) < 70 ? static_cast<int>(h % 4) : static_cast<int>((h >> 8) % ts->variantCount);
                draw(*ts, v, ts->variantRow, wx, wy);
                if (g.at(tx - 1, ty - 1) != m) draw(*ts, 0, ts->innerCornerRow, wx, wy);
                if (g.at(tx + 1, ty - 1) != m) draw(*ts, 1, ts->innerCornerRow, wx, wy);
                if (g.at(tx - 1, ty + 1) != m) draw(*ts, 2, ts->innerCornerRow, wx, wy);
                if (g.at(tx + 1, ty + 1) != m) draw(*ts, 3, ts->innerCornerRow, wx, wy);
            } else {
                draw(*ts, mask, ts->maskRow, wx, wy);
            }
        }
    }
    // Pass 2: surface decoration on exposed tops (drawn over neighbours' tiles)
    for (int ty = cy * kChunkTiles; ty < (cy + 1) * kChunkTiles; ++ty) {
        for (int tx = cx * kChunkTiles; tx < (cx + 1) * kChunkTiles; ++tx) {
            uint8_t m = g.at(tx, ty);
            if (!m || g.at(tx, ty - 1) || !g.decoAt(tx, ty) || g.secretAt(tx, ty) != layer.secretOnly) continue;
            const Tileset* ts = tileset(kMaterials[m - 1]);
            if (!ts || !ts->texture) continue;
            uint32_t h = hash2(tx, ty, 99);
            if (h % 10 < 2) continue;  // leave some bare spots
            int v = static_cast<int>((h >> 4) % ts->topDecorCount);
            draw(*ts, v, ts->topDecorRow, static_cast<float>(tx * kTile),
                 static_cast<float>(ty * kTile + ts->topDecorOffsetY));
        }
    }
    // One-way platforms
    if (platforms_ && !layer.secretOnly) {
        for (const auto& p : layer.plats) {
            int ty = static_cast<int>(std::floor(p.rect.y / kTile));
            if (floorDiv(ty, kChunkTiles) != cy) continue;
            auto it = platformRows_.find(p.style);
            int row = it == platformRows_.end() ? 0 : it->second;
            int cols = std::max(1, static_cast<int>(std::round(p.rect.w / kTile)));
            for (int i = 0; i < cols; ++i) {
                int tx = static_cast<int>(std::floor(p.rect.x / kTile)) + i;
                if (floorDiv(tx, kChunkTiles) != cx) continue;
                int col = cols == 1 ? 1 : (i == 0 ? 0 : (i == cols - 1 ? 2 : 1));
                out(*platforms_, {col * 16.0f, row * 16.0f, 16, 16}, {p.rect.x + i * 16.0f, p.rect.y, 16, 16});
            }
        }
    }
}

void TerrainRenderer::bake(Renderer& r, const Layer& layer, Chunk& chunk, float viewScale) {
    const Grid& g = layer.g;
    const int cx = chunk.cx, cy = chunk.cy;
    const int chunkPx = kChunkTiles * kTile;
    const int texSize = chunkPx + 2 * kMargin;
    // 2.151 (docs/ASSET_OVERRIDES.md « Haute résolution »): the chunk's scale is that of the finest tile set it draws (a
    // ×2 / ×4 replacement holding its own pixels; one reduced to ×1 counts ×1), no finer than the screen shows the world:
    // its detail reaches the window, its pixel art stays exact (×1 tiles enlarged by whole texels). ×1: as before.
    int scale = 1;
    {
        auto finer = [&](const TexturePtr& t) {
            if (t) scale = std::max(scale, t->scale());
        };
        for (int ty = cy * kChunkTiles; ty < (cy + 1) * kChunkTiles; ++ty)
            for (int tx = cx * kChunkTiles; tx < (cx + 1) * kChunkTiles; ++tx)
                if (const uint8_t m = g.at(tx, ty))
                    if (const Tileset* ts = tileset(kMaterials[m - 1])) finer(ts->texture);
        for (const auto& p : layer.plats)
            if (floorDiv(static_cast<int>(std::floor(p.rect.y / kTile)), kChunkTiles) == cy) finer(platforms_);
        scale = std::clamp(scale, 1, std::max(1, static_cast<int>(std::ceil(viewScale - 0.01f))));
    }
    const float k = static_cast<float>(scale);
    TexturePtr tex = r.createTarget(texSize, texSize, scale > 1, "<terrain>", scale);
    if (!tex) return;
    // 2.143.1: a tile set still waiting for its pixels (decoded by a worker, never at a draw) draws nothing: the chunk is
    // then not kept, baked again at its next draw (the same image once they are there).
    const uint64_t missed = Texture::missedDraws();
    SDL_Texture* below = SDL_GetRenderTarget(r.sdl());  // titan 20: given back (the window, or a target being drawn)
    // 2.143: baked while a frame is drawn (render): the renderer's own state put aside (an opacity, a listener of the
    // HUD), the target's view (clip, viewport, scale) being SDL's own for each target.
    const float opacity = r.opacity();
    ShapeListener* listener = r.listener();
    r.setOpacity(1.0f);
    r.setListener(nullptr);
    r.setTarget(tex);
    SDL_SetRenderDrawColor(r.sdl(), 0, 0, 0, 0);
    SDL_SetRenderDrawBlendMode(r.sdl(), SDL_BLENDMODE_NONE);
    SDL_RenderClear(r.sdl());
    const float ox = static_cast<float>(cx * chunkPx - kMargin);
    const float oy = static_cast<float>(cy * chunkPx - kMargin);
    // In the chunk's texels (× its scale): a tile of its own scale is copied texel for texel.
    drawTiles(layer, cx, cy, [&](const Texture& t, const Rect& src, const Rect& world) {
        r.drawTexture(t, &src, {(world.x - ox) * k, (world.y - oy) * k, world.w * k, world.h * k});
    });
    r.setTargetRaw(below);
    r.setOpacity(opacity);
    r.setListener(listener);
    if (Texture::missedDraws() != missed) return;
    chunk.tex = std::move(tex);
}

void TerrainRenderer::render(Renderer& r, const std::string& layerId) {
    auto it = chunks_.find(layerId);
    if (it == chunks_.end()) return;
    const auto layer = layers_.find(layerId);
    const Rect vis = r.view().visibleWorld();
    const float chunkPx = static_cast<float>(kChunkTiles * kTile);
    // Next to the view: a chunk on each side, baked ahead a few at a time (the camera's way, no frame baking many).
    const Rect ahead = vis.expanded(chunkPx);
    const double t = now();
    const float viewScale = r.view().scale;
    viewScale_ = viewScale;
    int bakedAhead = 0;
    size_t held = 0;
    uint64_t heldBytes = 0;  // 2.151: a ×4 chunk weighs 16 of ×1
    for (Chunk& c : it->second) {
        if (c.tex && c.tex->stale()) c.tex.reset();  // 2.229: baked before the graphics card was reset: baked again
        heldBytes += c.tex ? c.tex->bytes() : 0;
    }
    for (Chunk& c : it->second) {
        Rect world{c.cx * chunkPx - kMargin, c.cy * chunkPx - kMargin, chunkPx + 2 * kMargin, chunkPx + 2 * kMargin};
        if (world.intersects(vis)) {
            // In view: baked now if it is not (the same image as one baked ahead), then drawn.
            if (!c.tex && layer != layers_.end()) {
                bake(r, *layer->second, c, viewScale);
                heldBytes += c.tex ? c.tex->bytes() : 0;
            }
            if (c.tex) r.drawWorldTexture(*c.tex, nullptr, world);
            c.used = t;
        } else if (world.intersects(ahead)) {
            // Ahead only within the layer's weight (never baked to be released at once).
            if (!c.tex && layer != layers_.end() && bakedAhead < kAheadPerDraw && heldBytes < kMaxChunkBytesPerLayer) {
                bake(r, *layer->second, c, viewScale);
                heldBytes += c.tex ? c.tex->bytes() : 0;
                ++bakedAhead;
            }
            c.used = t;
        }
        held += c.tex ? 1 : 0;
    }
    // Released: out of view for a while; beyond the bounds, the least recently drawn first (never one in view or next
    // to it: those were drawn just now).
    for (Chunk& c : it->second)
        if (c.tex && c.used < t && t - c.used > kKeepSeconds) {
            heldBytes -= std::min(heldBytes, c.tex->bytes());
            c.tex.reset();
            --held;
        }
    while (held > kMaxChunksPerLayer || heldBytes > kMaxChunkBytesPerLayer) {
        Chunk* oldest = nullptr;
        for (Chunk& c : it->second)
            if (c.tex && c.used < t && (!oldest || c.used < oldest->used)) oldest = &c;
        if (!oldest) break;
        heldBytes -= std::min(heldBytes, oldest->tex->bytes());
        oldest->tex.reset();
        --held;
    }
}

void TerrainRenderer::renderStill(Renderer& r, const std::string& layerId, const std::function<bool(const Rect&)>& shown) const {
    const auto it = chunks_.find(layerId);
    const auto layer = layers_.find(layerId);
    if (it == chunks_.end() || layer == layers_.end()) return;
    const Rect vis = r.view().visibleWorld();
    const float chunkPx = static_cast<float>(kChunkTiles * kTile);
    for (const Chunk& c : it->second) {
        const Rect world{c.cx * chunkPx - kMargin, c.cy * chunkPx - kMargin, chunkPx + 2 * kMargin, chunkPx + 2 * kMargin};
        if (!world.intersects(vis) || !shown(world)) continue;
        if (c.tex) {
            r.drawWorldTexture(*c.tex, nullptr, world);
            continue;
        }
        // 2.238: no sending per chunk any more (each one took a whole vertex buffer anew from the Direct3D driver): the
        // renderer sends its queue every Renderer::kMaxBatchVertices, so it never grows with the world either.
        drawTiles(*layer->second, c.cx, c.cy, [&](const Texture& t, const Rect& src, const Rect& dst) { r.drawWorldTexture(t, &src, dst); });
    }
}

}  // namespace cosmic
