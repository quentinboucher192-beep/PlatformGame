#include "ui/screens/PauseMap.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"
#include "game/levels/ObjectTypes.h"
#include "game/outremonde/ObjetsMonde.h"
#include "game/outremonde/Partie.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

void ExploredMap::reset(const Rect& levelBounds) {
    bounds = levelBounds;
    cols = std::max(1, static_cast<int>(std::ceil(bounds.w / cell)));
    rows = std::max(1, static_cast<int>(std::ceil(bounds.h / cell)));
    seen.assign(static_cast<size_t>(cols) * static_cast<size_t>(rows), 0);
}

bool ExploredMap::place(const std::vector<uint8_t>& cells, int cellCols, int cellRows, Vec2 first, Vec2 mine) {
    if (cols == 0 || cellCols <= 0 || cellRows <= 0 || cells.size() != static_cast<size_t>(cellCols) * static_cast<size_t>(cellRows)) return false;
    const float dx = (first.x - mine.x) / cell, dy = (first.y - mine.y) / cell;
    if (dx != std::floor(dx) || dy != std::floor(dy) || std::abs(dx) > 1.0e6f || std::abs(dy) > 1.0e6f) return false;
    const int dc = static_cast<int>(dx), dr = static_cast<int>(dy);
    for (int r = std::max(0, -dr); r < cellRows && r + dr < rows; ++r)
        for (int c = std::max(0, -dc); c < cellCols && c + dc < cols; ++c)
            if (cells[static_cast<size_t>(r) * static_cast<size_t>(cellCols) + static_cast<size_t>(c)] != 0)
                seen[static_cast<size_t>(r + dr) * static_cast<size_t>(cols) + static_cast<size_t>(c + dc)] = 1;
    return true;
}

void ExploredMap::mark(const Rect& area) {
    if (cols == 0) return;
    int c0 = std::max(0, static_cast<int>(std::floor((area.x - bounds.x) / cell)));
    int r0 = std::max(0, static_cast<int>(std::floor((area.y - bounds.y) / cell)));
    // The right and bottom edges excluded (as seenAny): a room on the cells never uncovers its neighbour, hidden perhaps.
    int c1 = std::min(cols, static_cast<int>(std::ceil((area.right() - bounds.x) / cell)));
    int r1 = std::min(rows, static_cast<int>(std::ceil((area.bottom() - bounds.y) / cell)));
    for (int r = r0; r < r1; ++r)
        for (int c = c0; c < c1; ++c) seen[static_cast<size_t>(r * cols + c)] = 1;
}

void ExploredMap::markKnown(const Rect& area) {
    if (cols == 0) return;
    const int c0 = std::max(0, static_cast<int>(std::floor((area.x - bounds.x) / cell)));
    const int r0 = std::max(0, static_cast<int>(std::floor((area.y - bounds.y) / cell)));
    const int c1 = std::min(cols, static_cast<int>(std::ceil((area.right() - bounds.x) / cell)));
    const int r1 = std::min(rows, static_cast<int>(std::ceil((area.bottom() - bounds.y) / cell)));
    for (int r = r0; r < r1; ++r)
        for (int c = c0; c < c1; ++c)
            if (uint8_t& v = seen[static_cast<size_t>(r * cols + c)]; v == 0) v = 2;
}

bool ExploredMap::anyKnownOnly() const { return std::any_of(seen.begin(), seen.end(), [](uint8_t v) { return v == 2; }); }

std::vector<uint8_t> ExploredMap::seenOnly() const {
    std::vector<uint8_t> out(seen.size());
    std::transform(seen.begin(), seen.end(), out.begin(), [](uint8_t v) { return static_cast<uint8_t>(v == 1 ? 1 : 0); });
    return out;
}

bool ExploredMap::seenPoint(Vec2 p) const {
    return at(static_cast<int>(std::floor((p.x - bounds.x) / cell)), static_cast<int>(std::floor((p.y - bounds.y) / cell)));
}

bool ExploredMap::seenAny(const Rect& area) const {
    const int c0 = std::max(0, static_cast<int>(std::floor((area.x - bounds.x) / cell)));
    const int r0 = std::max(0, static_cast<int>(std::floor((area.y - bounds.y) / cell)));
    const int c1 = std::min(cols, static_cast<int>(std::ceil((area.right() - bounds.x) / cell)));
    const int r1 = std::min(rows, static_cast<int>(std::ceil((area.bottom() - bounds.y) / cell)));
    for (int r = r0; r < r1; ++r)
        for (int c = c0; c < c1; ++c)
            if (at(c, r)) return true;
    return false;
}

bool ExploredMap::empty() const { return std::none_of(seen.begin(), seen.end(), [](uint8_t v) { return v != 0; }); }

Rect ExploredMap::seenBox() const {
    int c0 = cols, r0 = rows, c1 = -1, r1 = -1;
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c)
            if (at(c, r)) {
                c0 = std::min(c0, c);
                r0 = std::min(r0, r);
                c1 = std::max(c1, c);
                r1 = std::max(r1, r);
            }
    if (c1 < 0) return {};
    return {bounds.x + c0 * cell, bounds.y + r0 * cell, (c1 - c0 + 1) * cell, (r1 - r0 + 1) * cell};
}

Rect MapPicture::coverFor(const Rect& box, const Rect& win, float scale) {
    const float most = std::max(kMaxWidth, std::ceil(win.w * scale) + 2.0f) / scale;  // (a window wider than 4096 px still fits)
    if (box.w <= most) return box;
    const float px = 1.0f / scale;  // one kept for the start on a whole pixel: the end never falls short of the box
    const float x = std::clamp(win.center().x - (most - px) * 0.5f, box.x, box.right() - (most - px));
    const float x0 = box.x + std::floor((x - box.x) * scale) / scale;
    return {x0, box.y, std::min(most, box.right() - x0), box.h};
}

bool MapPicture::holds(const Rect& b, const Rect& win, float s, float t) const {
    // Half a pixel of the map: the window's own rounding never counts as leaving it.
    return s == scale && t == time && b == box && cover.expanded(0.5f / s).containsRect(win);
}

bool MapPicture::needed(const Rect& b, const Rect& win, float s, float t, size_t pending) const {
    if (!holds(b, win, s, t)) return true;
    if (complete) return false;
    return stalled ? waited >= kStalledFrames : pending == 0 || waited >= kRetryFrames;
}

void MapPicture::begin(const Rect& b, const Rect& win, float s, float t) {
    if (holds(b, win, s, t)) {
        ++retries;
        if (stalled) ++stalledRetries;
        return;
    }
    cover = coverFor(b, win, s);
    box = b;
    scale = s;
    time = t;
    retries = stalledRetries = 0;
}

void MapPicture::end(bool missed, size_t pending) {
    stalled = missed && pending == 0;
    complete = !missed || retries >= kMaxRetries || (stalled && stalledRetries >= kMaxStalled);
    waited = 0;
}

Color mapKeyColor(const std::string& key) {
    if (key == "clebronze") return {218, 138, 70, 255};
    if (key == "cleargent") return {212, 222, 236, 255};
    if (key == "clecristal") return {96, 186, 255, 255};
    return {0, 0, 0, 0};
}

Color mapChestColor(const std::string& kind) {
    const Color c = mapKeyColor(outremonde::Partie::cle(kind));
    return c.a > 0 ? c : mapKeyColor(outremonde::Partie::cle("bois"));  // an unknown kind is wooden (CoffreEntity::init)
}

namespace {
constexpr Color kInk{6, 8, 16, 255};
}

void drawMapChest(Renderer& r, Vec2 m, float u, Color c) {
    HudArt art(r);
    const Rect f{m.x - u * 1.7f, m.y - u * 1.35f, u * 3.4f, u * 2.7f};
    art.flat(f.expanded(1.5f), 0.0f, kInk);
    art.flat(f, 0.0f, c);
    // Its lid, and its lock hanging from it.
    art.flat({f.x, f.y + u * 0.9f, f.w, std::max(1.0f, u * 0.35f)}, 0.0f, kInk);
    art.flat({m.x - u * 0.35f, f.y + u * 0.9f, u * 0.7f, u * 0.9f}, 0.0f, kInk);
}

void drawSecretGem(Renderer& r, ResourceManager& res, const Rect& dst, float time) {
    const TexturePtr tex = res.texture("ui/map/secret_gem.png", false);
    if (!tex) return;
    // Its glint now and then: three frames of it, then the stone at rest a while (frame 0).
    const int step = static_cast<int>(time * 8.0f) % 16;
    const int f = step < 4 ? step : 0;
    const float cell = static_cast<float>(tex->height());
    const Rect src{cell * static_cast<float>(f), 0.0f, cell, cell};
    r.drawTexture(*tex, &src, dst);
}

void drawMapKey(Renderer& r, Vec2 m, float u, Color c) {
    HudArt art(r);
    const Vec2 ring{m.x - u, m.y};
    const Rect stem{ring.x + u * 0.7f, m.y - u * 0.3f, u * 2.2f, u * 0.6f};
    const Rect bit{stem.right() - u * 0.6f, stem.y, u * 0.6f, u * 1.3f};
    art.dot(ring, u + 1.5f, kInk);
    art.flat(stem.expanded(1.5f), 0.0f, kInk);
    art.flat(bit.expanded(1.5f), 0.0f, kInk);
    art.ring(ring, u * 0.7f, u * 0.6f, c);
    art.flat(stem, 0.0f, c);
    art.flat(bit, 0.0f, c);
}

PauseMapView drawPauseMap(UIContext& ui, GameWorld& world, const ExploredMap& seen, const Rect& area,
                          const std::function<void(const Rect& dst, const Rect& win, const Rect& box, float scale)>& drawLevel, float pan) {
    HudArt art(ui.r(), ui.app().resources());
    Renderer& r = ui.r();
    PauseMapView out;
    if (seen.cols == 0 || seen.empty()) {
        ui.labelWrapped("Rien d'exploré pour l'instant.", {area.x, area.y}, area.w, 16, ui.theme().textDim);
        return out;
    }
    const Player& player = world.player();
    // The window shown: what was explored, at the frame's proportions. Wider than the frame:
    // the part around the player, which can be scrolled.
    const Rect box = seen.seenBox().expanded(seen.cell * 0.5f);
    const float aspect = area.w / area.h;
    Rect win = box;
    const float fitW = std::max(box.h * aspect, 960.0f);
    const float k = std::min(area.w / std::min(box.w, fitW), area.h / box.h);
    if (box.w > fitW) {
        float centred = player.center().x - fitW * 0.5f;
        out.minPan = box.x - centred;
        out.maxPan = box.right() - fitW - centred;
        float x = std::clamp(centred + pan, box.x, box.right() - fitW);
        // Scrolled by whole pixels: the kept picture, the fog and the markers stay lined up, never blurred.
        x = box.x + std::floor((x - box.x) * k) / k;
        win = {x, box.y, fitW, box.h};
    }
    Rect dst{std::floor(area.center().x - win.w * k * 0.5f), std::floor(area.center().y - win.h * k * 0.5f), std::floor(win.w * k), std::floor(win.h * k)};
    out.dst = dst;
    out.scale = k;
    auto toMap = [&](Vec2 p) { return Vec2{dst.x + (p.x - win.x) * k, dst.y + (p.y - win.y) * k}; };
    auto rectToMap = [&](Rect w) -> Rect {
        float x0 = std::max(w.x, win.x), y0 = std::max(w.y, win.y), x1 = std::min(w.right(), win.right()), y1 = std::min(w.bottom(), win.bottom());
        if (x1 <= x0 || y1 <= y0) return {};
        Vec2 a = toMap({x0, y0}), b = toMap({x1, y1});
        return {a.x, a.y, b.x - a.x, b.y - a.y};
    };
    // The real level, small.
    drawLevel(dst, win, box, k);
    // What was never seen stays hidden, with soft edges.
    r.pushClip(dst);
    const Color fog{7, 10, 22, 255};
    const float feather = seen.cell * k * 0.35f;
    int c0 = std::max(0, static_cast<int>((win.x - seen.bounds.x) / seen.cell) - 1), c1 = std::min(seen.cols - 1, static_cast<int>((win.right() - seen.bounds.x) / seen.cell) + 1);
    int r0 = std::max(0, static_cast<int>((win.y - seen.bounds.y) / seen.cell) - 1), r1 = std::min(seen.rows - 1, static_cast<int>((win.bottom() - seen.bounds.y) / seen.cell) + 1);
    for (int pass = 0; pass < 2; ++pass)
        for (int row = r0; row <= r1; ++row) {
            int c = c0;
            while (c <= c1) {
                if (seen.at(c, row)) {
                    ++c;
                    continue;
                }
                int start = c;
                while (c <= c1 && !seen.at(c, row)) ++c;
                Rect cells{seen.bounds.x + start * seen.cell, seen.bounds.y + row * seen.cell, (c - start) * seen.cell, seen.cell};
                Rect m = rectToMap(cells);
                if (m.w <= 0.0f) continue;
                if (pass == 0) art.flat(m.expanded(feather), 0.0f, fog.withAlphaF(0.45f));  // the soft edge
                else art.flat(m.expanded(0.5f), 0.0f, fog);
            }
        }
    // Known from a region's map only (L'Outremonde): shown, under a dark veil — darker than where she has been.
    for (int row = r0; row <= r1; ++row) {
        int c = c0;
        while (c <= c1) {
            if (!seen.knownOnly(c, row)) {
                ++c;
                continue;
            }
            const int start = c;
            while (c <= c1 && seen.knownOnly(c, row)) ++c;
            const Rect m = rectToMap({seen.bounds.x + start * seen.cell, seen.bounds.y + row * seen.cell, (c - start) * seen.cell, seen.cell});
            if (m.w > 0.0f) art.flat(m, 0.0f, kMapKnownVeil);
        }
    }
    // Outside the level itself: hidden too.
    Rect lv = rectToMap(seen.bounds);
    if (lv.w > 0.0f) {
        if (lv.x > dst.x) art.flat({dst.x, dst.y, lv.x - dst.x, dst.h}, 0.0f, fog);
        if (lv.right() < dst.right()) art.flat({lv.right(), dst.y, dst.right() - lv.right(), dst.h}, 0.0f, fog);
        if (lv.y > dst.y) art.flat({dst.x, dst.y, dst.w, lv.y - dst.y}, 0.0f, fog);
        if (lv.bottom() < dst.bottom()) art.flat({dst.x, lv.bottom(), dst.w, dst.bottom() - lv.bottom()}, 0.0f, fog);
    }
    // Markers over the drawing, only where the player has been (outlined, to read on any art).
    const float u = std::max(ui.s(4), 3.0f);
    const Color ink = kInk;
    for (const auto& e : world.entities()) {
        if (e->removed || !e->active) continue;
        Vec2 p = e->box.center();
        if (!seen.seenPoint(p) || !win.contains(p)) continue;
        Vec2 m = toMap(p);
        if (auto* cp = dynamic_cast<const CheckpointEntity*>(e.get())) {
            Rect f{m.x - u, m.y - u * 1.5f, u * 2, u * 3};
            art.flat(f.expanded(1.5f), 0.0f, ink);
            art.flat(f, 0.0f, cp->activated() ? ui.theme().success : Color{150, 160, 180, 255});
        } else if (dynamic_cast<const ExitEntity*>(e.get())) {
            Rect f{m.x - u * 1.4f, m.y - u * 1.8f, u * 2.8f, u * 3.6f};
            art.flat(f.expanded(1.5f), 0.0f, ink);
            art.flat(f, 0.0f, Color{255, 206, 84, 255});
        } else if (auto* pu = dynamic_cast<const PowerUnlockEntity*>(e.get())) {
            if (pu->power().empty() || player.hasPower(pu->power())) continue;
            float d = u * 1.9f, o = d + 2.0f;
            Color c{190, 110, 255, 255};
            art.sprite("losange_plat", m, 2.0f * o, ink);  // ui/hud_parts.png: the diamond reaches its frame's edges
            art.sprite("losange_plat", m, 2.0f * d, c);
        } else if (dynamic_cast<const outremonde::SacTombeEntity*>(e.get())) {  // 2.192: the bag left where the last life was lost
            const float d = u * 2.0f, o = d + 3.0f;
            art.spike({m.x, m.y - o * 0.8f}, {m.x, m.y + o}, 2.0f * o, ink);
            art.spike({m.x, m.y - d * 0.8f}, {m.x, m.y + d}, 2.0f * d, Color{255, 112, 92, 255});
        } else if (auto* chest = dynamic_cast<const outremonde::CoffreEntity*>(e.get())) {  // 2.193: with the key it asks for, one colour
            if (!chest->ouvert()) drawMapChest(r, m, u, mapChestColor(chest->object().propStr("sorte", "bois")));
        } else if (dynamic_cast<const outremonde::ObjetEntity*>(e.get())) {
            if (const Color c = mapKeyColor(e->object().propStr("objet")); c.a > 0) drawMapKey(r, m, u, c);
        } else if (dynamic_cast<const CollectibleEntity*>(e.get()) && e->visible) {
            art.dot(m, u * 0.9f + 1.5f, ink);
            art.dot(m, u * 0.9f, Color{255, 230, 120, 255});
        }
    }
    // L'Outremonde: a hidden room once entered (and only then: before, it is not even on the map), its gold gem at the
    // top of what was seen of it.
    if (const outremonde::Partie* om = world.outremonde.get(); om && om->visitees)
        for (const auto& room : om->salles().rooms) {
            if (room.kind != "cachee" || !om->visitees->contains(room.id) || !room.rect.intersects(win)) continue;
            const Vec2 c{room.rect.center().x, room.rect.y + std::min(room.rect.h * 0.5f, 3.0f * seen.cell)};
            if (!seen.seenPoint(c)) continue;
            const Vec2 m = toMap(c);
            const float d = u * 2.0f + 2.0f;
            drawSecretGem(r, world.resources(), {m.x - d, m.y - d, 2.0f * d, 2.0f * d}, ui.time());
        }
    Vec2 pm = toMap(player.center());
    if (dst.contains(pm)) {
        art.ring(pm, u * 2.6f, 2.0f, ui.theme().accent);
        art.ring(pm, u * 2.6f + 2.0f, 1.0f, ink);
    }
    r.popClip();
    art.rim(dst, 0.0f, ui.theme().border, 1.0f);
    return out;
}

}  // namespace cosmic
