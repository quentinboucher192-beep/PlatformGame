#include "game/levels/LevelAnalyzer.h"

#include "game/gameplay/LiquidJets.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/player/LavaSuit.h"

#include "game/powers/PowerDefinition.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <queue>
#include <set>
#include <unordered_map>

#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"

namespace cosmic {

namespace {

constexpr float kCell = 8.0f;
constexpr float kInf = std::numeric_limits<float>::infinity();

struct Grid {
    int w = 0, h = 0;
    float ox = 0.0f, oy = 0.0f;
    std::vector<uint8_t> solid, deadly, platform, climb, water, updraft, bounce;
    std::vector<int> sat;  // summed-area table of solid (w+1) x (h+1)

    int idx(int x, int y) const { return y * w + x; }
    bool in(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h; }

    void init(const Rect& b) {
        // The grid starts at the level ceiling (kCeilingMargin above the bounds).
        ox = b.x;
        oy = b.y - kCeilingMargin;
        w = std::max(1, static_cast<int>(std::ceil(b.w / kCell)));
        h = std::max(1, static_cast<int>(std::ceil((b.h + kCeilingMargin) / kCell)));
        size_t n = static_cast<size_t>(w) * static_cast<size_t>(h);
        for (auto* v : {&solid, &deadly, &platform, &climb, &water, &updraft, &bounce}) v->assign(n, 0);
    }

    template <typename F>
    void forCells(const Rect& r, F f) const {
        int x0 = std::max(0, static_cast<int>(std::floor((r.x - ox) / kCell)));
        int y0 = std::max(0, static_cast<int>(std::floor((r.y - oy) / kCell)));
        int x1 = std::min(w - 1, static_cast<int>(std::ceil((r.right() - ox) / kCell)) - 1);
        int y1 = std::min(h - 1, static_cast<int>(std::ceil((r.bottom() - oy) / kCell)) - 1);
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) f(x, y);
    }
    void mark(std::vector<uint8_t>& layer, const Rect& r, uint8_t v = 1) {
        forCells(r, [&](int x, int y) { layer[static_cast<size_t>(idx(x, y))] = v; });
    }

    void buildSat() {
        sat.assign(static_cast<size_t>(w + 1) * static_cast<size_t>(h + 1), 0);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                sat[static_cast<size_t>((y + 1) * (w + 1) + x + 1)] = solid[static_cast<size_t>(idx(x, y))] + sat[static_cast<size_t>(y * (w + 1) + x + 1)] +
                                                                      sat[static_cast<size_t>((y + 1) * (w + 1) + x)] - sat[static_cast<size_t>(y * (w + 1) + x)];
    }
    /// Solid cells in [x0, x1] x [y0, y1] (outside the grid counts as solid at the top and
    /// the sides, open at the bottom).
    int solidIn(int x0, int y0, int x1, int y1) const {
        if (x0 < 0 || x1 >= w || y0 < 0) return 1;
        y1 = std::min(y1, h - 1);
        if (y1 < y0) return 0;
        auto at = [&](int x, int y) { return sat[static_cast<size_t>(y * (w + 1) + x)]; };
        return at(x1 + 1, y1 + 1) - at(x0, y1 + 1) - at(x1 + 1, y0) + at(x0, y0);
    }
};

struct Model {
    Grid g;
    int bw = 2, bh = 3;  // player box in cells
    std::vector<uint8_t> free, support, reach;
    /// 2.244: feet in the water of a rising current faster than she swims down (a Poisson's tank,
    /// outremonde_secrets.py): Nova is carried up, she never goes down into it.
    std::vector<uint8_t> lift;
    std::vector<float> riseBonus;
    std::unordered_map<int, std::vector<int>> warp;  // 2.185: linked portals (cell inside one -> out of the other)

    bool isFree(int x, int y) const { return g.in(x, y) && free[static_cast<size_t>(g.idx(x, y))]; }
    bool canEnter(int x, int y) const { return isFree(x, y) && !g.deadly[static_cast<size_t>(g.idx(x, y))]; }
};

bool hasPower(const std::set<std::string>& powers, const char* id) { return powers.count(id) > 0; }
size_t n0(const Grid& g) { return static_cast<size_t>(g.w) * static_cast<size_t>(g.h); }

/// Free cell nearest to `p` (feet position) within `radius` cells.
int nearestFree(const Model& m, Vec2 p, int radius) {
    int cx = static_cast<int>(std::floor((p.x - m.g.ox) / kCell));
    int cy = static_cast<int>(std::floor((p.y - m.g.oy - 0.01f) / kCell));
    int best = -1;
    float bestD = kInf;
    for (int dy = -radius; dy <= radius; ++dy)
        for (int dx = -radius; dx <= radius; ++dx) {
            int x = cx + dx, y = cy + dy;
            if (!m.canEnter(x, y)) continue;
            float d = static_cast<float>(dx * dx + dy * dy);
            if (d < bestD) {
                bestD = d;
                best = m.g.idx(x, y);
            }
        }
    return best;
}

/// Shortest route between two cells (px), with the path when requested. `to` < 0: every
/// distance from `from` (returned through `all`).
float shortest(const Model& m, int from, int to, std::vector<int>* path, std::vector<float>* all = nullptr) {
    const Grid& g = m.g;
    size_t n = static_cast<size_t>(g.w) * static_cast<size_t>(g.h);
    std::vector<float> dist(n, kInf);
    std::vector<int> parent(n, -1);
    using Item = std::pair<float, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<>> q;
    dist[static_cast<size_t>(from)] = 0.0f;
    q.push({0.0f, from});
    static const int dirs[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, 1}, {1, -1}, {-1, -1}};
    while (!q.empty()) {
        auto [d, c] = q.top();
        q.pop();
        if (d > dist[static_cast<size_t>(c)]) continue;
        if (c == to) break;
        int cx = c % g.w, cy = c / g.w;
        for (const auto& dv : dirs) {
            int nx = cx + dv[0], ny = cy + dv[1];
            if (!m.canEnter(nx, ny)) continue;
            int ni = g.idx(nx, ny);
            // Rising or moving sideways needs the reachable band; falling is always possible.
            if (!m.reach[static_cast<size_t>(ni)] && ny <= cy) continue;
            // 2.244: down into a rising current she cannot swim against, never.
            if (ny > cy && !m.lift.empty() && m.lift[static_cast<size_t>(ni)]) continue;
            // No corner cutting through solids.
            if (dv[0] != 0 && dv[1] != 0 && (!m.isFree(cx + dv[0], cy) || !m.isFree(cx, cy + dv[1]))) continue;
            float nd = d + ((dv[0] != 0 && dv[1] != 0) ? 1.41421356f : 1.0f) * kCell;
            if (nd < dist[static_cast<size_t>(ni)]) {
                dist[static_cast<size_t>(ni)] = nd;
                parent[static_cast<size_t>(ni)] = c;
                q.push({nd, ni});
            }
        }
        if (auto it = m.warp.find(c); it != m.warp.end())
            for (int ni : it->second)
                if (d + kCell < dist[static_cast<size_t>(ni)]) {
                    dist[static_cast<size_t>(ni)] = d + kCell;
                    parent[static_cast<size_t>(ni)] = c;
                    q.push({d + kCell, ni});
                }
    }
    if (all) *all = dist;
    if (to < 0) return 0.0f;
    float r = dist[static_cast<size_t>(to)];
    if (path && std::isfinite(r)) {
        path->clear();
        for (int c = to; c != -1; c = parent[static_cast<size_t>(c)]) path->push_back(c);
        std::reverse(path->begin(), path->end());
    }
    return r;
}

/// `closedDoors`: doors closed at the start (opened by levers, receptors or by winning an
/// arena) are walls. The shortest route is computed with them closed (nobody opens them
/// early), the intended route with them open (progression opens them).
Model buildModel(const LevelData& level, const ContentDatabase& content, const std::set<std::string>& powers, float& maxRise, float& airReach,
                 bool closedDoors = false) {
    Model m;
    Grid& g = m.g;
    g.init(level.bounds);
    const Json& pc = content.playerConfig();
    Vec2 size{10.0f, 22.0f};
    if (pc.contains("size") && pc["size"].is_array() && pc["size"].size() == 2) size = {pc["size"][0].get<float>(), pc["size"][1].get<float>()};
    m.bw = std::max(1, static_cast<int>(std::ceil(size.x / kCell)));
    m.bh = std::max(1, static_cast<int>(std::ceil(size.y / kCell)));

    // Abilities.
    float jump = jget<float>(pc, "jumpHeight", 58.0f);
    float airJump = jget<float>(pc, "doubleJumpHeight", 44.0f);
    int airJumps = jget<int>(pc, "airJumps", 1);
    float timeToApex = jget<float>(pc, "timeToApex", 0.38f);
    float gravity = 2.0f * jump / (timeToApex * timeToApex);
    float run = jget<float>(pc, "maxRunSpeed", 150.0f);
    auto param = [&](const char* id, const char* key, float def) {
        const PowerDefinition* d = content.power(id);
        return d ? d->param(key, def) : def;
    };
    if (hasPower(powers, "triple_jump")) airJumps += static_cast<int>(param("triple_jump", "jumps", 1.0f));
    maxRise = jump + airJump * static_cast<float>(airJumps);
    if (hasPower(powers, "impulse")) {
        float v = param("impulse", "velocity", 380.0f);
        maxRise += v * v / (2.0f * gravity);
    }
    if (hasPower(powers, "teleport")) maxRise += param("teleport", "distance", 80.0f);
    float airTime = 2.0f * timeToApex * static_cast<float>(1 + airJumps);
    airReach = run * airTime;
    if (hasPower(powers, "dash")) {
        float one = param("dash", "speed", 430.0f) * param("dash", "duration", 0.16f);
        airReach += one * (hasPower(powers, "air_dash") ? 2.0f : 1.0f);  // Air Dash: one more in the air
    }
    if (hasPower(powers, "teleport")) airReach += param("teleport", "distance", 80.0f);
    if (hasPower(powers, "glide")) airReach += maxRise / std::max(10.0f, param("glide", "fallSpeed", 52.0f)) * param("glide", "airSpeed", 175.0f);
    float grappleRange = hasPower(powers, "grapple") ? param("grapple", "range", 170.0f) : 0.0f;

    // Rasterisation.
    std::vector<Vec2> grapplePoints;
    bool lavaSuit = hasPower(powers, kLavaSuitPower);  // worn from the start (LevelAnalyzerOptions::extraPowers)
    // A suit lying in the level: a pickup, or L'Outremonde's « combinaison » (an « om_objet », kept for good once taken).
    for (const auto& o : level.objects)
        lavaSuit = lavaSuit || o.type == "lava_suit" || (o.type == "om_objet" && o.propStr("objet") == "combinaison");
    // 2.242: a mount that floats on lava (the Scorielle, EnemyMount::lava) in the level, or ridden from the start
    // (kLavaMountPower): the top of every lava pool carries her as a floor.
    bool lavaMount = hasPower(powers, kLavaMountPower);
    for (const auto& o : level.objects)
        if (o.type == "enemy")
            if (const EnemyDefinition* d = content.enemy(o.propStr("enemy")); d && d->mount && d->mount->lava) lavaMount = true;
    std::vector<Rect> lavaPools;  // swum with the suit, within its reserve (below)
    // 2.244: a cracked wall breaks under a bomb whose blast reaches it (BombEntity::blow, the same measure) or under the
    // Géante of L'Outremonde (a form, not Nova herself): without a bomb in reach, a wall for her.
    std::vector<std::pair<Vec2, float>> bombs;
    for (const auto& o : level.objects)
        if (o.type == "bomb") bombs.push_back({o.rect.center(), std::max(8.0f, o.prop<float>("radius", 64.0f))});
    auto blasted = [&](const Rect& b) {
        for (const auto& [c, r] : bombs) {
            const float dx = std::max({b.x - c.x, 0.0f, c.x - b.right()}), dy = std::max({b.y - c.y, 0.0f, c.y - b.bottom()});
            if (dx * dx + dy * dy <= r * r) return true;
        }
        return false;
    };
    std::vector<Rect> water, rising;  // 2.244: the water, and the rising currents faster than she swims down
    const float swim = jget<float>(pc, "swimSpeed", 90.0f);
    for (const auto& o : level.objects) {
        const std::string& t = o.type;
        if (t == "solid") {
            Rect r = o.rect;
            if (r.y <= level.bounds.y + 0.5f) {  // up to the ceiling, as the engine does
                r.h += r.y - (level.bounds.y - kCeilingMargin);
                r.y = level.bounds.y - kCeilingMargin;
            }
            if (o.prop<bool>("collision", true)) g.mark(g.solid, r);
        } else if (t == "door") {
            if (closedDoors && !o.prop<bool>("open", false)) g.mark(g.solid, o.rect);
        }
        else if (t == "power_gate") {
            {
                std::string need = o.propStr("power");
                bool open = powers.count(need) || (need == "impulse" && powers.count("plasma_bomb"));  // the bomb breaks rock too
                if (!open) g.mark(g.solid, o.rect);
            }
        } else if (t == "oneway" || t == "crumble_platform" || t == "moving_platform" || t == "beat_platform")
            g.mark(g.platform, o.rect);  // 1er janvier: a beat platform too (« plus dur » turns branches into them, in their place)
        else if (t == "ladder") g.mark(g.climb, o.rect);
        else if (t == "pipe") g.mark(g.solid, o.rect);  // 2.186 (its way through: a warp, below)
        else if (t == "cracked_wall") {
            if (!blasted(o.rect)) g.mark(g.solid, o.rect);
        } else if (t == "current") {
            if (o.propStr("dir", "right") == "up" && o.prop<bool>("active", true) && o.prop<float>("speed", 120.0f) > swim) rising.push_back(o.rect);
        }
        else if (t == "crevice" || t == "soft_earth" || t == "om_battant" || t == "om_grille" || t == "om_poussiere") g.mark(g.solid, o.rect);  // Outremonde: solid for Nova herself (her forms pass)
        else if (t == "hit_block") {
            // 2.186: a brick breaks from below or by a pound from above: a platform; the others stay solid, a vine
            // block grows its climbable column over it.
            const std::string c = o.propStr("contents", "brick");
            g.mark(c == "brick" || c.empty() ? g.platform : g.solid, o.rect);
            if (c == "vine")
                g.mark(g.climb, {o.rect.center().x - 8.0f, o.rect.y - 16.0f * static_cast<float>(std::max(1, o.prop<int>("count", 4))), 16.0f,
                                 16.0f * static_cast<float>(std::max(1, o.prop<int>("count", 4)))});
        }
        else if (t == "updraft") g.mark(g.updraft, o.rect);
        else if (t == "bounce_pad") g.mark(g.bounce, o.rect);
        else if (t == "grapple_point") grapplePoints.push_back(o.rect.center());
        else if (t == "black_hole") g.mark(g.deadly, o.rect);  // simulation 47: a fall into it costs hearts
        else if (t == "liquid") {
            std::string kind = o.propStr("kind", "water");
            // Simulation 50: a lava suit lying in the level, or worn from the start (kLavaSuitPower in extraPowers), is
            // counted as worn: the lava is swum as water within its reserve (below); acid always kills.
            if (kind == "lava" && lavaMount) g.mark(g.platform, {o.rect.x, o.rect.y, o.rect.w, 1.0f});  // her mount floats on it
            if (kind == "acid" || (kind == "lava" && !lavaSuit)) g.mark(g.deadly, o.rect);
            else g.mark(g.water, o.rect);
            if (kind == "water" || kind == "icewater") water.push_back(o.rect);
            if (kind == "lava" && lavaSuit) lavaPools.push_back(o.rect);
        } else if (t == "geyser") {
            // Simulation 47: its whole column (a jet of water carries like an updraft).
            const GeyserSpec gs = geyserSpecOf(o);
            const Rect col = geyserColumn(geyserMouth(o), gs.width, gs.height);
            const std::string gk = o.propStr("kind", "water");
            if (liquidHurts(gk)) g.mark(g.deadly, col);
            else if (gk != "sand") g.mark(g.updraft, col);  // a pillar of sand: only its top, a platform
        }
    }
    float killY = level.killY > 0.0f ? level.killY : level.bounds.bottom() + 64.0f;
    g.mark(g.deadly, {level.bounds.x, killY - 4.0f, level.bounds.w, level.bounds.bottom() + 64.0f - killY + 4.0f});
    g.buildSat();

    size_t n = static_cast<size_t>(g.w) * static_cast<size_t>(g.h);
    m.free.assign(n, 0);
    m.support.assign(n, 0);
    m.reach.assign(n, 0);
    m.riseBonus.assign(n, 0.0f);
    // Free: the player's box (bw x bh cells, feet on row y) holds no solid.
    for (int y = 0; y < g.h; ++y)
        for (int x = 0; x < g.w; ++x) m.free[static_cast<size_t>(g.idx(x, y))] = g.solidIn(x, y - m.bh + 1, x + m.bw - 1, y) == 0;
    // 2.244: the feet in the water of a rising current she cannot swim against.
    for (const Rect& c : rising)
        for (const Rect& wr : water) {
            const float x0 = std::max(c.x, wr.x), y0 = std::max(c.y, wr.y), x1 = std::min(c.right(), wr.right()), y1 = std::min(c.bottom(), wr.bottom());
            if (x0 >= x1 || y0 >= y1) continue;
            if (m.lift.empty()) m.lift.assign(n, 0);
            const int cx0 = std::max(0, static_cast<int>(std::floor((x0 - g.ox) / kCell)) - m.bw + 1);
            const int cx1 = std::min(g.w - 1, static_cast<int>(std::ceil((x1 - g.ox) / kCell)) - 1);
            const int cy0 = std::max(0, static_cast<int>(std::floor((y0 - g.oy) / kCell)));
            const int cy1 = std::min(g.h - 1, static_cast<int>(std::ceil((y1 - g.oy) / kCell)) - 1);
            for (int y = cy0; y <= cy1; ++y)
                for (int x = cx0; x <= cx1; ++x) m.lift[static_cast<size_t>(g.idx(x, y))] = 1;
        }

    // 2.242, the lava suit's reserve (kLavaReserve s at swimSpeed): a cell where her head is under the lava is swum
    // only within half of what the reserve swims from the nearest air (through the lava), so that no crossing under it
    // is longer than the reserve (generous: a straight crossing of exactly its length passes). Farther in, it kills.
    if (!lavaPools.empty()) {
        std::vector<uint8_t> under(n0(g), 0);
        Grid lava = g;
        std::fill(lava.water.begin(), lava.water.end(), uint8_t{0});
        for (const Rect& r : lavaPools) lava.mark(lava.water, r);
        auto submerged = [&](int x, int y) {
            const int head = y - m.bh + 1;
            return head >= 0 && lava.water[static_cast<size_t>(g.idx(x, head))] != 0;
        };
        const float reach = jget<float>(pc, "swimSpeed", 90.0f) * kLavaReserve * 0.5f;
        std::vector<float> d(n0(g), kInf);
        std::queue<int> q;
        for (int y = 0; y < g.h; ++y)
            for (int x = 0; x < g.w; ++x) {
                const size_t i = static_cast<size_t>(g.idx(x, y));
                if (!m.free[i]) continue;
                if (submerged(x, y)) under[i] = 1;
                else {
                    d[i] = 0.0f;
                    q.push(static_cast<int>(i));
                }
            }
        while (!q.empty()) {
            const int c = q.front();
            q.pop();
            const int cx = c % g.w, cy = c / g.w;
            for (const auto [dx, dy] : {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
                const int nx = cx + dx, ny = cy + dy;
                if (!g.in(nx, ny)) continue;
                const size_t j = static_cast<size_t>(g.idx(nx, ny));
                if (!m.free[j] || !under[j] || d[j] <= d[static_cast<size_t>(c)] + kCell) continue;
                d[j] = d[static_cast<size_t>(c)] + kCell;
                q.push(static_cast<int>(j));
            }
        }
        for (size_t i = 0; i < d.size(); ++i)
            if (under[i] && d[i] > reach) g.deadly[i] = 1;
    }

    auto anyIn = [&](const std::vector<uint8_t>& layer, int x0, int y0, int x1, int y1) {
        for (int y = std::max(0, y0); y <= std::min(g.h - 1, y1); ++y)
            for (int x = std::max(0, x0); x <= std::min(g.w - 1, x1); ++x)
                if (layer[static_cast<size_t>(g.idx(x, y))]) return true;
        return false;
    };
    float bounceBonus = 0.0f;
    for (const auto& o : level.objects)
        if (o.type == "bounce_pad") bounceBonus = std::max(bounceBonus, o.prop<float>("power", 600.0f));
    bounceBonus = bounceBonus * bounceBonus / (2.0f * gravity);

    for (int y = 0; y < g.h; ++y)
        for (int x = 0; x < g.w; ++x) {
            size_t i = static_cast<size_t>(g.idx(x, y));
            if (!m.free[i] || g.deadly[i]) continue;
            int top = y - m.bh + 1, right = x + m.bw - 1;
            bool floor = y + 1 >= g.h ? false : (g.solidIn(x, y + 1, right, y + 1) > 0 || anyIn(g.platform, x, y + 1, right, y + 1));
            bool wall = g.solidIn(x - 1, top, x - 1, y) > 0 || g.solidIn(right + 1, top, right + 1, y) > 0;
            bool special = anyIn(g.climb, x, top, right, y) || anyIn(g.water, x, top, right, y) || anyIn(g.updraft, x, top, right, y);
            bool grapple = false;
            if (grappleRange > 0.0f) {
                Vec2 c{g.ox + (static_cast<float>(x) + m.bw * 0.5f) * kCell, g.oy + (static_cast<float>(y) + 1.0f - m.bh * 0.5f) * kCell};
                for (const auto& gp : grapplePoints)
                    if ((gp - c).length() <= grappleRange) {
                        grapple = true;
                        break;
                    }
            }
            if (floor || wall || special || grapple) m.support[i] = 1;
            if (floor && anyIn(g.bounce, x, y + 1, right, y + 1)) m.riseBonus[i] = bounceBonus;
        }

    // Vertical band: free cells up to maxRise above a support in the same column.
    std::vector<uint8_t> band(n, 0);
    for (int x = 0; x < g.w; ++x) {
        float above = kInf;
        for (int y = g.h - 1; y >= 0; --y) {
            size_t i = static_cast<size_t>(g.idx(x, y));
            if (!m.free[i]) {
                above = kInf;
                continue;
            }
            if (m.support[i]) above = -m.riseBonus[i];
            else if (std::isfinite(above)) above += kCell;
            if (std::isfinite(above) && above <= maxRise) band[i] = 1;
            else if (std::isfinite(above) && above > maxRise) above = kInf;
        }
    }
    // Horizontal air travel from the band, through free cells only.
    for (int y = 0; y < g.h; ++y) {
        for (int pass = 0; pass < 2; ++pass) {
            float since = kInf;
            for (int k = 0; k < g.w; ++k) {
                int x = pass == 0 ? k : g.w - 1 - k;
                size_t i = static_cast<size_t>(g.idx(x, y));
                if (!m.free[i]) {
                    since = kInf;
                    continue;
                }
                if (band[i]) since = 0.0f;
                else if (std::isfinite(since)) since += kCell;
                if (std::isfinite(since) && since <= airReach) m.reach[i] = 1;
            }
        }
    }
    // 2.185: a portal sends the player out of its linked one (bottom centre), wherever its box touches it.
    for (const auto& o : level.objects) {
        if (o.type != "portal") continue;
        const std::string link = o.propStr("link");
        const LevelObject* other = nullptr;
        for (const auto& t : level.objects)
            if (t.type == "portal" && t.id == link && &t != &o) other = &t;
        if (!other) continue;
        const int to = nearestFree(m, other->rect.bottomCenter(), 4);
        if (to < 0) continue;
        const int x0 = static_cast<int>(std::floor((o.rect.x - g.ox) / kCell)) - m.bw, x1 = static_cast<int>(std::floor((o.rect.right() - g.ox) / kCell));
        const int y0 = static_cast<int>(std::floor((o.rect.y - g.oy) / kCell)), y1 = static_cast<int>(std::floor((o.rect.bottom() - g.oy) / kCell)) + m.bh;
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                if (!m.canEnter(x, y)) continue;
                const Rect box{g.ox + static_cast<float>(x) * kCell, g.oy + static_cast<float>(y + 1 - m.bh) * kCell, static_cast<float>(m.bw) * kCell,
                               static_cast<float>(m.bh) * kCell};
                if (box.intersects(o.rect)) m.warp[g.idx(x, y)].push_back(to);
            }
    }
    // 2.186: Down on a pipe's mouth sends the player out of its linked one (on top of an « up » one, under a « down » one).
    for (const auto& o : level.objects) {
        if (o.type != "pipe" || o.propStr("dir", "up") == "down") continue;
        const std::string link = o.propStr("link");
        const LevelObject* other = nullptr;
        for (const auto& t : level.objects)
            if (t.type == "pipe" && t.id == link && &t != &o) other = &t;
        if (!other) continue;
        const float cx = other->rect.center().x;
        const int to = nearestFree(m, other->propStr("dir", "up") == "down" ? Vec2{cx, other->rect.bottom() + 40.0f} : Vec2{cx, other->rect.y}, 4);
        if (to < 0) continue;
        const Rect mouth{o.rect.x + o.rect.w * 0.2f, o.rect.y - 4.0f, o.rect.w * 0.6f, 4.0f};
        const int x0 = static_cast<int>(std::floor((mouth.x - g.ox) / kCell)) - m.bw, x1 = static_cast<int>(std::floor((mouth.right() - g.ox) / kCell));
        const int y0 = static_cast<int>(std::floor((mouth.y - g.oy) / kCell)) - 1, y1 = static_cast<int>(std::floor((mouth.bottom() - g.oy) / kCell)) + m.bh;
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                if (!m.canEnter(x, y)) continue;
                const Rect box{g.ox + static_cast<float>(x) * kCell, g.oy + static_cast<float>(y + 1 - m.bh) * kCell, static_cast<float>(m.bw) * kCell,
                               static_cast<float>(m.bh) * kCell};
                if (box.intersects(mouth)) m.warp[g.idx(x, y)].push_back(to);
            }
    }
    return m;
}

std::set<std::string> powersFor(const LevelData& level, const LevelAnalyzerOptions& opt) {
    std::set<std::string> p(level.startPowers.begin(), level.startPowers.end());
    for (const auto& o : level.objects)
        if (o.type == "power_unlock") p.insert(o.propStr("power"));
        else if (o.type == "lava_suit") p.insert(kLavaSuitPower);  // 2.242: picked up in the level, as a power
    p.insert(opt.extraPowers.begin(), opt.extraPowers.end());
    return p;
}

Vec2 cellFeet(const Model& m, int c) {
    int x = c % m.g.w, y = c / m.g.w;
    return {m.g.ox + (static_cast<float>(x) + m.bw * 0.5f) * kCell, m.g.oy + (static_cast<float>(y) + 1.0f) * kCell};
}

}  // namespace

std::vector<float> routesFrom(const LevelData& level, const ContentDatabase& content, Vec2 from, const std::vector<Vec2>& targets,
                              const LevelAnalyzerOptions& opt) {
    float rise = 0.0f, reach = 0.0f;
    Model m = buildModel(level, content, powersFor(level, opt), rise, reach);
    std::vector<float> out(targets.size(), kInf), all;
    const int a = nearestFree(m, from, 6);
    if (a < 0) return out;
    shortest(m, a, -1, nullptr, &all);
    for (size_t i = 0; i < targets.size(); ++i)
        if (const int b = nearestFree(m, targets[i], 6); b >= 0) out[i] = all[static_cast<size_t>(b)];
    return out;
}

LevelAnalysis analyzeLevel(const LevelData& level, const ContentDatabase& content, const LevelAnalyzerOptions& opt) {
    LevelAnalysis a;
    auto powers = powersFor(level, opt);
    Model m = buildModel(level, content, powers, a.maxRise, a.airReach);         // progression: doors open
    Model strict = buildModel(level, content, powers, a.maxRise, a.airReach, true);  // doors closed
    const Grid& g = m.g;
    for (int x = 0; x < g.w && !a.reachesTop; ++x)
        for (int y = 0; y < m.bh + 1 && !a.reachesTop; ++y) a.reachesTop = m.reach[static_cast<size_t>(g.idx(x, y))] != 0;

    // Start, checkpoints (level order), exit.
    int start = -1, exitCell = -1;
    std::vector<int> cps;
    for (const auto& o : level.objects) {
        if (o.type == "player_start") start = nearestFree(m, o.rect.bottomCenter(), 4);
        else if (o.type == "exit") exitCell = nearestFree(m, o.rect.bottomCenter(), 6);
        else if (o.type == "checkpoint") {
            // Checkpoints of an optional detour or of an alternative route are not required.
            if (o.prop<bool>("optional", false)) continue;
            LevelAnalysis::Checkpoint cp;
            cp.label = o.propStr("label", o.id);
            cp.pos = o.rect.bottomCenter();
            int c = nearestFree(m, cp.pos, 6);
            if (c < 0) {
                a.problems.push_back("point de contrôle « " + cp.label + " » dans le décor");
                continue;
            }
            a.checkpoints.push_back(cp);
            cps.push_back(c);
        }
    }
    if (start < 0 || exitCell < 0) {
        a.problems.push_back(start < 0 ? "départ introuvable" : "sortie introuvable");
        return a;
    }
    std::vector<int> path;
    a.shortestRoute = shortest(m, start, exitCell, &path);
    a.reachable = std::isfinite(a.shortestRoute);
    if (!a.reachable) {
        a.problems.push_back("sortie inaccessible selon le modèle");
        return a;
    }
    for (int c : path) a.route.push_back(cellFeet(m, c));

    // Progress order of the checkpoints: their distance from the start (files do not
    // always list them in the order they are reached).
    std::vector<float> fromStart;
    shortest(m, start, -1, nullptr, &fromStart);
    std::vector<size_t> order(cps.size());
    for (size_t k = 0; k < order.size(); ++k) order[k] = k;
    std::stable_sort(order.begin(), order.end(),
                     [&](size_t l, size_t r) { return fromStart[static_cast<size_t>(cps[l])] < fromStart[static_cast<size_t>(cps[r])]; });
    {
        std::vector<int> c2;
        std::vector<LevelAnalysis::Checkpoint> p2;
        for (size_t k : order) {
            c2.push_back(cps[k]);
            p2.push_back(a.checkpoints[k]);
        }
        cps = std::move(c2);
        a.checkpoints = std::move(p2);
    }
    // Intended route: through every checkpoint in that order.
    int prev = start;
    a.intendedRoute = 0.0f;
    for (size_t k = 0; k <= cps.size(); ++k) {
        int target = k < cps.size() ? cps[k] : exitCell;
        std::vector<int> seg;
        float d = shortest(m, prev, target, &seg);
        for (int c : seg) a.intendedPath.push_back(cellFeet(m, c));
        if (!std::isfinite(d)) {
            a.problems.push_back(k < cps.size() ? "point de contrôle « " + a.checkpoints[k].label + " » inaccessible selon le modèle"
                                                : "sortie inaccessible après le dernier point de contrôle");
            break;
        }
        a.intendedRoute += d;
        prev = target;
    }
    a.ratio = a.intendedRoute > 0.0f ? a.shortestRoute / a.intendedRoute : 1.0f;
    if (a.ratio < opt.minRatio) {
        char buf[160];
        std::snprintf(buf, sizeof buf, "raccourci : la route la plus courte fait %.0f %% de la route prévue (%.0f px au lieu de %.0f)",
                      a.ratio * 100.0f, a.shortestRoute, a.intendedRoute);
        a.problems.push_back(buf);
    }
    // Doors closed at the start (arenas, levers, receptors): a local way around one makes it
    // useless (an arena skipped over the top...).
    for (const auto& o : level.objects) {
        if (o.type != "door" || o.prop<bool>("open", false)) continue;
        Vec2 feet = o.rect.bottomCenter();
        int before = nearestFree(strict, feet - Vec2{o.rect.w * 0.5f + 20.0f, 0.0f}, 3);
        int after = nearestFree(strict, feet + Vec2{o.rect.w * 0.5f + 20.0f, 0.0f}, 3);
        if (before < 0 || after < 0) continue;
        std::vector<int> around;
        float d = shortest(strict, before, after, &around);
        if (std::isfinite(d) && d < opt.doorDetour) {
            char buf[200];
            std::snprintf(buf, sizeof buf, "porte fermée %s (x=%.0f) contournable par un détour de %.0f px", o.id.c_str(), o.rect.x, d);
            a.problems.push_back(buf);
            LevelAnalysis::Bypass b;
            b.door = o.rect;
            for (int c : around) b.route.push_back(cellFeet(strict, c));
            a.doorBypasses.push_back(std::move(b));
        }
    }
    for (auto& cp : a.checkpoints) {
        float best = kInf;
        for (const auto& p : a.route) best = std::min(best, (p - cp.pos).length());
        cp.distanceToRoute = best;
        cp.skipped = best > opt.skipDistance;
        if (cp.skipped) {
            char buf[200];
            std::snprintf(buf, sizeof buf, "point de contrôle « %s » contourné (à %.0f px de la route la plus courte)", cp.label.c_str(), best);
            a.problems.push_back(buf);
        }
    }
    return a;
}

std::vector<Rect> suggestGates(const LevelData& level, const LevelAnalysis& a, float clearance, float width, bool deviationGates) {
    constexpr float kTile = 16.0f;
    constexpr float kPlayerHeight = 24.0f;
    // Optional high places (secrets, relics, hearts) must stay reachable: a gate never cuts
    // them; it is moved sideways instead (up to 128 px), or not placed.
    std::vector<Rect> protectedAreas;
    for (const auto& o : level.objects) {
        if (o.type == "secret_area" || o.type == "relic" || o.type == "heart_container") protectedAreas.push_back(o.rect.expanded(48.0f));
        // Designed vertical routes: vines / ladders, updrafts, grapple anchors.
        if (o.type == "ladder" || o.type == "updraft") protectedAreas.push_back(o.rect.expanded(24.0f));
        if (o.type == "grapple_point") protectedAreas.push_back(o.rect.expanded(64.0f));
    }
    auto clashes = [&](const Rect& r) {
        return std::any_of(protectedAreas.begin(), protectedAreas.end(), [&](const Rect& p) { return p.intersects(r); });
    };
    const float top = level.bounds.y - kCeilingMargin;  // gates start at the level ceiling
    std::vector<Rect> out;
    // Last resort: the column is cut around the protected areas it crosses (the hole is the
    // protected place itself, the analysis then checks that it is not a way through).
    auto split = [&](const Rect& r) {
        std::vector<std::pair<float, float>> holes;
        for (const auto& p : protectedAreas)
            if (p.intersects(r)) holes.push_back({p.y, p.bottom()});
        std::sort(holes.begin(), holes.end());
        float y = r.y;
        for (const auto& [h0, h1] : holes) {
            float end = std::floor(h0 / kTile) * kTile;
            if (end - y >= 2.0f * kTile) out.push_back({r.x, y, r.w, end - y});
            y = std::max(y, std::ceil(h1 / kTile) * kTile);
        }
        if (r.bottom() - y >= 2.0f * kTile) out.push_back({r.x, y, r.w, r.bottom() - y});
    };
    auto place = [&](Rect r) {
        if (!clashes(r)) {
            out.push_back(r);
            return;
        }
        for (float shift = kTile; shift <= 128.0f; shift += kTile)
            for (float dir : {-1.0f, 1.0f}) {
                Rect m = r.translated({dir * shift, 0.0f});
                // The bottom is recomputed for the new place (never across the intended route).
                float highest = kInf;
                for (const auto& p : a.intendedPath)
                    if (p.x >= m.x - kTile && p.x <= m.right() + kTile) highest = std::min(highest, p.y);
                if (!std::isfinite(highest)) continue;
                float bottom = std::floor((highest - kPlayerHeight - clearance) / kTile) * kTile;
                if (bottom - level.bounds.y < 2.0f * kTile) continue;
                m.h = std::min(m.h, bottom - top);
                if (!clashes(m)) {
                    out.push_back(m);
                    return;
                }
            }
        split(r);
    };
    for (const auto& cp : a.checkpoints) {
        if (!cp.skipped) continue;
        float x0 = std::floor((cp.pos.x - width * 0.5f) / kTile) * kTile;
        float x1 = x0 + width;
        float highest = kInf;
        for (const auto& p : a.intendedPath)
            if (p.x >= x0 - kTile && p.x <= x1 + kTile) highest = std::min(highest, p.y);
        if (!std::isfinite(highest)) continue;
        float bottom = std::floor((highest - kPlayerHeight - clearance) / kTile) * kTile;
        if (bottom - level.bounds.y < 2.0f * kTile) continue;
        place({x0, top, x1 - x0, bottom - top});
    }
    // Where the shortest route leaves the intended one to go over something (a hood, a wall):
    // a column at the start of each deviation, above the intended route.
    // (Disabled by default: the intended route is the shortest one through the checkpoints,
    // not always the designer's path; designed high routes would be cut.)
    if (deviationGates && std::any_of(a.checkpoints.begin(), a.checkpoints.end(), [](const auto& c) { return c.skipped; })) {
        auto distToIntended = [&](Vec2 p) {
            float best = kInf;
            for (const auto& q : a.intendedPath) best = std::min(best, (p - q).length());
            return best;
        };
        bool inside = false;
        for (size_t i = 0; i < a.route.size(); ++i) {
            const Vec2& p = a.route[i];
            bool away = distToIntended(p) > 128.0f && p.y < a.route[i > 0 ? i - 1 : 0].y + 1.0f;
            if (away && !inside) {
                // Deviation starts: gate just before this point, above the intended route there.
                float x0 = std::floor((p.x - width * 0.5f) / kTile) * kTile;
                float highest = kInf;
                for (const auto& q : a.intendedPath)
                    if (q.x >= x0 - kTile && q.x <= x0 + width + kTile) highest = std::min(highest, q.y);
                if (std::isfinite(highest)) {
                    float bottom = std::floor((highest - kPlayerHeight - clearance) / kTile) * kTile;
                    if (bottom - level.bounds.y >= 2.0f * kTile && bottom < p.y) place({x0, top, width, bottom - top});
                }
            }
            inside = away;
        }
    }
    // Above a door that can be walked around: a column from the top down to the door, as wide
    // as the detour's highest point needs (the wall around the door is extended upwards).
    for (const auto& b : a.doorBypasses) {
        float x0 = std::floor(b.door.x / kTile) * kTile;
        float x1 = std::max(x0 + kTile, std::ceil(b.door.right() / kTile) * kTile);
        float bottom = std::floor(b.door.y / kTile) * kTile;
        if (bottom - level.bounds.y < 2.0f * kTile) continue;
        place({x0, top, x1 - x0, bottom - top});
    }
    return out;
}

bool writeAnalysisImage(const LevelData& level, const ContentDatabase& content, const LevelAnalysis& a, const std::string& path,
                        const LevelAnalyzerOptions& opt) {
    float rise = 0.0f, reach = 0.0f;
    Model m = buildModel(level, content, powersFor(level, opt), rise, reach);
    const Grid& g = m.g;
    std::vector<uint8_t> px(static_cast<size_t>(g.w) * static_cast<size_t>(g.h) * 3, 0);
    auto put = [&](int x, int y, int r, int gg, int b) {
        if (!g.in(x, y)) return;
        size_t i = static_cast<size_t>(g.idx(x, y)) * 3;
        px[i] = static_cast<uint8_t>(r);
        px[i + 1] = static_cast<uint8_t>(gg);
        px[i + 2] = static_cast<uint8_t>(b);
    };
    for (int y = 0; y < g.h; ++y)
        for (int x = 0; x < g.w; ++x) {
            size_t i = static_cast<size_t>(g.idx(x, y));
            if (g.solid[i]) put(x, y, 96, 100, 116);
            else if (g.deadly[i]) put(x, y, 150, 30, 50);
            else if (g.platform[i]) put(x, y, 170, 150, 70);
            else if (m.reach[i]) put(x, y, 18, 64, 52);
            else put(x, y, 10, 12, 24);
        }
    auto toCell = [&](Vec2 p, int& x, int& y) {
        x = static_cast<int>(std::floor((p.x - g.ox) / kCell));
        y = static_cast<int>(std::floor((p.y - g.oy - 0.01f) / kCell));
    };
    for (const auto& p : a.intendedPath) {
        int x, y;
        toCell(p, x, y);
        put(x, y, 70, 200, 255);
    }
    for (const auto& b : a.doorBypasses)
        for (const auto& p : b.route) {
            int x, y;
            toCell(p, x, y);
            put(x, y, 255, 70, 230);
        }
    for (const auto& p : a.route) {
        int x, y;
        toCell(p, x, y);
        put(x, y, 255, 214, 60);
    }
    auto square = [&](Vec2 p, int r, int cr, int cg, int cb) {
        int x, y;
        toCell(p, x, y);
        for (int dy = -r; dy <= r; ++dy)
            for (int dx = -r; dx <= r; ++dx) put(x + dx, y + dy, cr, cg, cb);
    };
    for (const auto& cp : a.checkpoints) square(cp.pos, 3, cp.skipped ? 255 : 240, cp.skipped ? 50 : 240, cp.skipped ? 60 : 255);
    for (const auto& o : level.objects) {
        if (o.type == "player_start") square(o.rect.bottomCenter(), 3, 60, 255, 90);
        if (o.type == "exit") square(o.rect.bottomCenter(), 3, 255, 110, 255);
    }
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    std::fprintf(f, "P6\n%d %d\n255\n", g.w, g.h);
    std::fwrite(px.data(), 1, px.size(), f);
    std::fclose(f);
    return true;
}

std::vector<PowerSection> powerSections(const LevelData& level, const ContentDatabase& content, const std::vector<std::string>& preferred) {
    std::vector<PowerSection> out;
    std::set<std::string> all;
    for (const PowerDefinition* p : content.powers()) all.insert(p->id);
    float rise = 0.0f, air = 0.0f;
    Model m = buildModel(level, content, all, rise, air);
    // Start, checkpoints in progress order, exit (as analyzeLevel).
    Vec2 startFeet, exitFeet;
    bool hasStart = false, hasExit = false;
    std::vector<std::pair<std::string, Vec2>> cps;
    for (const auto& o : level.objects) {
        if (o.type == "player_start") startFeet = o.rect.bottomCenter(), hasStart = true;
        else if (o.type == "exit") exitFeet = o.rect.bottomCenter(), hasExit = true;
        else if (o.type == "checkpoint" && !o.prop<bool>("optional", false)) cps.push_back({o.propStr("label", o.id), o.rect.bottomCenter()});
    }
    int start = hasStart ? nearestFree(m, startFeet, 4) : -1;
    int exitCell = hasExit ? nearestFree(m, exitFeet, 6) : -1;
    if (start < 0 || exitCell < 0) return out;
    std::vector<float> fromStart;
    shortest(m, start, -1, nullptr, &fromStart);
    std::vector<std::pair<std::string, Vec2>> ordered;
    std::vector<std::pair<float, size_t>> keys;
    for (size_t k = 0; k < cps.size(); ++k) {
        int c = nearestFree(m, cps[k].second, 6);
        if (c < 0) continue;
        keys.push_back({fromStart[static_cast<size_t>(c)], k});
    }
    std::stable_sort(keys.begin(), keys.end());
    for (const auto& [d, k] : keys) ordered.push_back(cps[k]);
    // Sections and their route.
    std::vector<Vec2> ends;
    std::vector<std::vector<Vec2>> paths;
    {
        PowerSection s0;
        s0.pos = startFeet;
        out.push_back(s0);
        for (const auto& [label, pos] : ordered) {
            PowerSection s;
            s.label = label;
            s.pos = pos;
            out.push_back(s);
        }
        int prev = start;
        for (size_t k = 0; k < out.size(); ++k) {
            Vec2 to = k + 1 < out.size() ? out[k + 1].pos : exitFeet;
            ends.push_back(to);
            int target = nearestFree(m, to, 6);
            std::vector<int> seg;
            if (target >= 0) shortest(m, prev, target, &seg);
            std::vector<Vec2> pts;
            for (int c : seg) pts.push_back(cellFeet(m, c));
            paths.push_back(std::move(pts));
            if (target >= 0) prev = target;
        }
    }
    // Obstacles asking for a power, attached to the section whose route passes nearest.
    for (const auto& o : level.objects) {
        std::vector<std::string> need;
        if (o.type == "power_gate") need = {o.propStr("power")};
        else if (o.type == "grapple_point") need = {"grapple"};
        else if (o.type == "updraft") need = {"glide"};
        else if (o.type == "receptor") need = {"wave", "charge_shot"};
        if (need.empty()) continue;
        need.erase(std::remove_if(need.begin(), need.end(), [&](const std::string& p) { return !all.count(p); }), need.end());
        if (need.empty()) continue;
        Vec2 c = o.rect.center();
        float best = 1e18f;
        size_t bestK = 0;
        for (size_t k = 0; k < paths.size(); ++k)
            for (const Vec2& p : paths[k]) {
                float d = (p - c).lengthSq();
                if (d < best) best = d, bestK = k;
            }
        if (best > 320.0f * 320.0f) continue;  // off the route (secret, optional detour)
        auto& needs = out[bestK].needs;
        if (std::find(needs.begin(), needs.end(), need) == needs.end()) needs.push_back(need);
    }
    // Movement: can the end of each section be reached with its obstacle powers only?
    auto reaches = [&](const std::set<std::string>& powers, Vec2 from, Vec2 to) {
        float r2 = 0.0f, a2 = 0.0f;
        Model mm = buildModel(level, content, powers, r2, a2);
        int f = nearestFree(mm, from, 6), t = nearestFree(mm, to, 6);
        if (f < 0 || t < 0) return false;
        return std::isfinite(shortest(mm, f, t, nullptr));
    };
    std::vector<std::string> candidates;
    for (const auto& p : preferred)
        if (all.count(p)) candidates.push_back(p);
    for (const auto& p : all)
        if (std::find(candidates.begin(), candidates.end(), p) == candidates.end()) candidates.push_back(p);
    for (size_t k = 0; k < out.size(); ++k) {
        std::set<std::string> base;
        for (const auto& alt : out[k].needs) base.insert(alt.front());
        if (reaches(base, out[k].pos, ends[k])) continue;
        bool done = false;
        for (const auto& p : candidates) {
            if (base.count(p)) continue;
            auto with = base;
            with.insert(p);
            if (reaches(with, out[k].pos, ends[k])) {
                out[k].movement = {p};
                done = true;
                break;
            }
        }
        for (size_t i = 0; i < candidates.size() && !done; ++i)
            for (size_t j = i + 1; j < candidates.size() && !done; ++j) {
                if (base.count(candidates[i]) || base.count(candidates[j])) continue;
                auto with = base;
                with.insert(candidates[i]);
                with.insert(candidates[j]);
                if (reaches(with, out[k].pos, ends[k])) {
                    out[k].movement = {candidates[i], candidates[j]};
                    done = true;
                }
            }
        out[k].reachable = done;
    }
    return out;
}

/// Station tablets float above head height: walking past them takes nothing, a jump takes the
/// one wanted (one choice window at a time).
constexpr float kStationTabletHeight = 66.0f;

/// 2.158: a boss is never fought with the dash and the melee attack alone: one of these is
/// carried or offered by a station before it (the first one unless the level names others).
static const std::vector<std::string> kRangedPowers = {"wave", "charge_shot", "boomerang", "boomerang_charge", "plasma_bomb"};

/// `needsPower` of a level object: one power, or alternatives "a|b" (the first one is offered).
static std::vector<std::string> alternatives(const std::string& s) {
    std::vector<std::string> out;
    size_t from = 0;
    for (size_t bar; (bar = s.find('|', from)) != std::string::npos; from = bar + 1) out.push_back(s.substr(from, bar - from));
    out.push_back(s.substr(from));
    return out;
}

std::vector<PowerStation> planPowerStations(const LevelData& level, const ContentDatabase& content) {
    std::vector<PowerStation> stations;
    int slots = level.powerSlots();
    if (slots <= 0) return stations;
    // Every power of the game is available somewhere (start, tablets, the stations planned
    // here): the route is computed with all of them.
    std::set<std::string> all;
    for (const PowerDefinition* p : content.powers()) all.insert(p->id);
    float rise = 0.0f, air = 0.0f;
    Model m = buildModel(level, content, all, rise, air);
    const Grid& g = m.g;
    Vec2 startFeet, exitFeet;
    bool hasStart = false, hasExit = false;
    std::vector<std::pair<std::string, Vec2>> cps;
    for (const auto& o : level.objects) {
        if (o.type == "player_start") startFeet = o.rect.bottomCenter(), hasStart = true;
        else if (o.type == "exit") exitFeet = o.rect.bottomCenter(), hasExit = true;
        else if (o.type == "checkpoint" && !o.prop<bool>("optional", false)) cps.push_back({o.propStr("label", o.id), o.rect.bottomCenter()});
    }
    int start = hasStart ? nearestFree(m, startFeet, 4) : -1;
    int exitCell = hasExit ? nearestFree(m, exitFeet, 6) : -1;
    if (start < 0 || exitCell < 0) return stations;
    std::vector<float> fromStart;
    shortest(m, start, -1, nullptr, &fromStart);
    std::vector<std::pair<float, size_t>> keys;
    for (size_t k = 0; k < cps.size(); ++k) {
        int c = nearestFree(m, cps[k].second, 6);
        if (c >= 0) keys.push_back({fromStart[static_cast<size_t>(c)], k});
    }
    std::stable_sort(keys.begin(), keys.end());
    struct Section {
        std::string label;
        std::vector<int> path;
    };
    std::vector<Section> sections;
    {
        std::vector<std::pair<std::string, int>> marks = {{"", start}};
        for (const auto& [d, k] : keys) marks.push_back({cps[k].first, nearestFree(m, cps[k].second, 6)});
        marks.push_back({"#exit", exitCell});
        for (size_t i = 0; i + 1 < marks.size(); ++i) {
            Section s;
            s.label = marks[i].first;
            shortest(m, marks[i].second, marks[i + 1].second, &s.path);
            if (s.path.empty()) s.path.push_back(marks[i].second);
            sections.push_back(std::move(s));
        }
    }
    // Events on the route: obstacles (alternative powers) and existing tablets.
    struct Event {
        size_t section = 0;
        size_t at = 0;  // index in the section path
        std::vector<std::string> needs;
        std::string tablet;
        bool optional = false;  // off the route (relic, heart) or avoidable (timed hazard)
    };
    std::vector<Event> events;
    auto locate = [&](Vec2 c, size_t& sec, size_t& at) {
        float best = 1e18f;
        for (size_t k = 0; k < sections.size(); ++k)
            for (size_t i = 0; i < sections[k].path.size(); ++i) {
                float d = (cellFeet(m, sections[k].path[i]) - c).lengthSq();
                if (d < best) best = d, sec = k, at = i;
            }
        return best;
    };
    for (const auto& o : level.objects) {
        Event e;
        if (!o.propStr("needsPower").empty()) e.needs = alternatives(o.propStr("needsPower"));  // set by the level designer
        else if (o.type == "power_gate") {
            e.needs = {o.propStr("power")};
            if (e.needs.front() == "impulse") e.needs.push_back("plasma_bomb");  // the bomb breaks rock too
        }
        else if (o.type == "grapple_point") e.needs = {"grapple"};
        else if (o.type == "updraft") e.needs = {"glide"};
        else if (o.type == "receptor") e.needs = {"wave", "charge_shot"};
        else if (o.type == "enemy" && o.prop<bool>("boss", false)) e.needs = kRangedPowers;
        else if (o.type == "damage_zone" && o.prop<bool>("shieldProtects", false)) e.needs = {"shield"}, e.optional = true;
        else if (o.type == "power_unlock") e.tablet = o.propStr("power");
        else continue;
        e.needs.erase(std::remove_if(e.needs.begin(), e.needs.end(), [&](const std::string& p) { return !all.count(p); }), e.needs.end());
        if (e.needs.empty() && e.tablet.empty()) continue;
        // Off the route (a relic, a heart): still offered by the section's station, so that
        // everything stays collectible, but never counted in the slots the route needs.
        if (locate(o.rect.center(), e.section, e.at) > 320.0f * 320.0f) {
            if (!e.tablet.empty()) continue;
            e.optional = true;
        }
        events.push_back(e);
    }
    // Movement: powers the model needs, besides the obstacles' ones, to cross each section
    // (a higher ledge, a longer gap...). They are asked for at the start of the section.
    {
        std::vector<std::string> candidates(level.startPowers.begin(), level.startPowers.end());
        for (const auto& o : level.objects)
            if (o.type == "power_unlock") candidates.push_back(o.propStr("power"));
        for (const auto& p : all) candidates.push_back(p);
        std::vector<std::string> uniq;
        for (const auto& p : candidates)
            if (std::find(uniq.begin(), uniq.end(), p) == uniq.end() && all.count(p)) uniq.push_back(p);
        auto reaches = [&](const std::set<std::string>& powers, int from, int to) {
            float r2 = 0.0f, a2 = 0.0f;
            Model mm = buildModel(level, content, powers, r2, a2);
            int f = nearestFree(mm, cellFeet(m, from), 6), t = nearestFree(mm, cellFeet(m, to), 6);
            return f >= 0 && t >= 0 && std::isfinite(shortest(mm, f, t, nullptr));
        };
        for (size_t k = 0; k < sections.size(); ++k) {
            const auto& path = sections[k].path;
            std::set<std::string> base;
            for (const auto& e : events)
                if (e.section == k && !e.needs.empty()) base.insert(e.needs.front());
            if (reaches(base, path.front(), path.back())) continue;
            std::vector<std::string> add;
            for (const auto& p : uniq) {
                if (base.count(p)) continue;
                auto with = base;
                with.insert(p);
                if (reaches(with, path.front(), path.back())) {
                    add = {p};
                    break;
                }
            }
            for (size_t i = 0; i < uniq.size() && add.empty(); ++i)
                for (size_t j = i + 1; j < uniq.size() && add.empty(); ++j) {
                    if (base.count(uniq[i]) || base.count(uniq[j])) continue;
                    auto with = base;
                    with.insert(uniq[i]);
                    with.insert(uniq[j]);
                    if (reaches(with, path.front(), path.back())) add = {uniq[i], uniq[j]};
                }
            for (const auto& p : add) {
                Event e;
                e.section = k;
                e.at = 0;
                e.needs = {p};
                events.push_back(e);
            }
        }
    }
    std::stable_sort(events.begin(), events.end(), [](const Event& a, const Event& b) {
        return a.section != b.section ? a.section < b.section : a.at < b.at;
    });
    // Tablet spots: standing cells of the route, `dist` px after (or before) index `i`.
    // A station spot stands on solid ground (not a platform that moves or breaks) and has
    // room above it for the tablet (no solid between the feet and the tablet's top).
    auto grounded = [&](int c) {
        int x = c % g.w, y = c / g.w;
        if (y + 1 >= g.h || g.deadly[static_cast<size_t>(c)]) return false;
        if (g.solidIn(x, y + 1, x + m.bw - 1, y + 1) < m.bw) return false;
        int top = y - static_cast<int>(std::ceil((kStationTabletHeight + 12.0f) / kCell));
        return top >= 0 && g.solidIn(x - 1, top, x + m.bw, y) == 0;
    };
    auto spots = [&](const std::vector<int>& path, size_t from, int count, int dir) {
        std::vector<Vec2> out;
        Vec2 last{-1e9f, -1e9f};
        long i = static_cast<long>(from);
        while (static_cast<int>(out.size()) < count && i >= 0 && i < static_cast<long>(path.size())) {
            int c = path[static_cast<size_t>(i)];
            Vec2 f = cellFeet(m, c);
            if (grounded(c) && (out.empty() ? true : (f - last).length() >= 56.0f)) {
                out.push_back(f);
                last = f;
            }
            i += dir;
        }
        return out;
    };
    std::set<std::string> guaranteed(level.startPowers.begin(), level.startPowers.end());
    for (size_t k = 0; k < sections.size(); ++k) {
        const auto& path = sections[k].path;
        std::set<std::string> carried = guaranteed, offered, since;
        bool swapped = false;
        PowerStation head;
        head.section = sections[k].label;
        std::vector<PowerStation> mids;
        for (const auto& e : events) {
            if (e.section != k) continue;
            if (!e.tablet.empty()) {
                offered.insert(e.tablet);
                swapped = true;
                continue;
            }
            if (e.optional) {
                bool have = false;
                for (const auto& alt : e.needs) have = have || carried.count(alt) || offered.count(alt) || since.count(alt);
                if (!have) {
                    offered.insert(e.needs.front());
                    swapped = true;
                    head.tablets.push_back({e.needs.front(), {}});
                }
                continue;
            }
            std::string p = e.needs.front();
            bool have = false;
            for (const auto& alt : e.needs) {
                if (carried.count(alt) || offered.count(alt) || since.count(alt)) {
                    p = alt;
                    have = true;
                    break;
                }
            }
            if (!since.count(p) && static_cast<int>(since.size()) >= slots) {
                // More powers in a row than the slots: a station just before this obstacle.
                PowerStation mid;
                mid.section = sections[k].label;
                mid.midSection = true;
                size_t back = e.at > 22 ? e.at - 22 : 0;
                auto sp = spots(path, back, 1, -1);
                if (sp.empty()) sp = spots(path, back, 1, 1);
                if (!sp.empty()) mid.tablets.push_back({p, sp.front() - Vec2{0, kStationTabletHeight}});
                mid.sign = sp.empty() ? cellFeet(m, path[back]) : sp.front() - Vec2{40, 0};
                mids.push_back(mid);
                since = {p};
                carried.clear();
                offered = {p};
                swapped = true;
                continue;
            }
            since.insert(p);
            if (!have) {
                head.upcoming.push_back(p);
                offered.insert(p);
                swapped = true;
                head.tablets.push_back({p, {}});
            }
        }
        // Upcoming list of the section (for the sign) and tablet spots after its checkpoint.
        if (!head.tablets.empty()) {
            head.upcoming.assign(since.begin(), since.end());
            for (const auto& t : head.tablets)
                if (std::find(head.upcoming.begin(), head.upcoming.end(), t.first) == head.upcoming.end()) head.upcoming.push_back(t.first);
            int want = static_cast<int>(head.tablets.size()) + 1;  // + the sign
            auto sp = spots(path, std::min<size_t>(path.size() - 1, 9), want, 1);
            // Not enough standing room after the checkpoint: just before it (end of the
            // previous section), never on a moving platform or inside the scenery.
            auto addFrom = [&](const std::vector<Vec2>& more) {
                for (const Vec2& f : more) {
                    if (static_cast<int>(sp.size()) >= want) break;
                    bool clear = true;
                    for (const Vec2& q : sp) clear = clear && (f - q).length() >= 56.0f;
                    if (clear) sp.push_back(f);
                }
            };
            if (static_cast<int>(sp.size()) < want) addFrom(spots(path, std::min<size_t>(path.size() - 1, 8), want * 3, -1));
            if (static_cast<int>(sp.size()) < want && k > 0) {
                const auto& prevPath = sections[k - 1].path;
                addFrom(spots(prevPath, prevPath.size() - 1, want * 3, -1));
            }
            if (static_cast<int>(sp.size()) < want) addFrom(spots(path, 0, want * 6, 1));
            for (size_t i = 0; i < head.tablets.size(); ++i) {
                Vec2 f = i + 1 < sp.size() ? sp[i + 1] : cellFeet(m, path.front()) + Vec2{48.0f + 56.0f * static_cast<float>(i), 0.0f};
                head.tablets[i].second = f - Vec2{0, kStationTabletHeight};
            }
            head.sign = sp.empty() ? cellFeet(m, path.front()) + Vec2{24, 0} : sp.front();
            stations.push_back(head);
        }
        for (auto& mdl : mids) {
            mdl.upcoming = {mdl.tablets.empty() ? std::string() : mdl.tablets.front().first};
            stations.push_back(mdl);
        }
        if (swapped) guaranteed = since;
    }
    return stations;
}

struct LevelNavigator::Impl {
    Model m;
};

LevelNavigator::LevelNavigator(const LevelData& level, const ContentDatabase& content) : impl_(std::make_unique<Impl>()) {
    std::set<std::string> all;
    for (const PowerDefinition* p : content.powers()) all.insert(p->id);
    float rise = 0.0f, air = 0.0f;
    impl_->m = buildModel(level, content, all, rise, air);
}

LevelNavigator::~LevelNavigator() = default;

LevelNavigator::Field LevelNavigator::fieldTo(Vec2 targetFeet) const {
    const Model& m = impl_->m;
    const Grid& g = m.g;
    Field f;
    const int target = nearestFree(m, targetFeet, 6);
    if (target < 0) return f;
    f.dist.assign(static_cast<size_t>(g.w) * static_cast<size_t>(g.h), kInf);
    using Item = std::pair<float, int>;
    std::priority_queue<Item, std::vector<Item>, std::greater<>> q;
    f.dist[static_cast<size_t>(target)] = 0.0f;
    q.push({0.0f, target});
    static const int dirs[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, 1}, {1, -1}, {-1, -1}};
    while (!q.empty()) {
        auto [d, n] = q.top();
        q.pop();
        if (d > f.dist[static_cast<size_t>(n)]) continue;
        const int nx = n % g.w, ny = n / g.w;
        // The moves of shortest() that end in n, taken backwards: from c = n - dv.
        for (const auto& dv : dirs) {
            const int cx = nx - dv[0], cy = ny - dv[1];
            if (!m.canEnter(cx, cy)) continue;
            if (!m.reach[static_cast<size_t>(n)] && ny <= cy) continue;
            if (dv[0] != 0 && dv[1] != 0 && (!m.isFree(cx + dv[0], cy) || !m.isFree(cx, cy + dv[1]))) continue;
            const float nd = d + ((dv[0] != 0 && dv[1] != 0) ? 1.41421356f : 1.0f) * kCell;
            const int c = g.idx(cx, cy);
            if (nd < f.dist[static_cast<size_t>(c)]) {
                f.dist[static_cast<size_t>(c)] = nd;
                q.push({nd, c});
            }
        }
    }
    return f;
}

float LevelNavigator::distance(const Field& f, Vec2 feet) const {
    if (!f.valid()) return kInf;
    const Model& m = impl_->m;
    // The cell whose feet (cellFeet) are nearest.
    const int cx = static_cast<int>(std::floor((feet.x - m.g.ox) / kCell - static_cast<float>(m.bw) * 0.5f + 0.5f));
    const int cy = static_cast<int>(std::floor((feet.y - m.g.oy) / kCell - 0.5f));
    float best = kInf;
    for (int r = 0; r <= 3 && !std::isfinite(best); ++r)
        for (int dy = -r; dy <= r; ++dy)
            for (int dx = -r; dx <= r; ++dx) {
                if (std::max(std::abs(dx), std::abs(dy)) != r) continue;
                const int x = cx + dx, y = cy + dy;
                if (!m.g.in(x, y)) continue;
                const float d = f.dist[static_cast<size_t>(m.g.idx(x, y))];
                if (std::isfinite(d)) best = std::min(best, d + static_cast<float>(r) * kCell);
            }
    return best;
}

Vec2 LevelNavigator::snap(Vec2 p) const {
    const int c = nearestFree(impl_->m, p, 6);
    return c < 0 ? p : cellFeet(impl_->m, c);
}

std::vector<Vec2> intendedRoute(const LevelData& level, const ContentDatabase& content) {
    std::vector<Vec2> out;
    std::set<std::string> all;
    for (const PowerDefinition* p : content.powers()) all.insert(p->id);
    float rise = 0.0f, air = 0.0f;
    Model m = buildModel(level, content, all, rise, air);
    Vec2 startFeet, exitFeet;
    bool hasStart = false, hasExit = false;
    std::vector<Vec2> cps;
    for (const auto& o : level.objects) {
        if (o.type == "player_start") startFeet = o.rect.bottomCenter(), hasStart = true;
        else if (o.type == "exit") exitFeet = o.rect.bottomCenter(), hasExit = true;
        else if (o.type == "checkpoint" && !o.prop<bool>("optional", false)) cps.push_back(o.rect.bottomCenter());
    }
    int start = hasStart ? nearestFree(m, startFeet, 4) : -1;
    int exitCell = hasExit ? nearestFree(m, exitFeet, 6) : -1;
    if (start < 0 || exitCell < 0) return out;
    std::vector<float> fromStart;
    shortest(m, start, -1, nullptr, &fromStart);
    std::vector<std::pair<float, int>> order;
    for (const Vec2& c : cps) {
        int cell = nearestFree(m, c, 6);
        if (cell >= 0 && std::isfinite(fromStart[static_cast<size_t>(cell)])) order.push_back({fromStart[static_cast<size_t>(cell)], cell});
    }
    std::stable_sort(order.begin(), order.end());
    int prev = start;
    order.push_back({0.0f, exitCell});
    for (const auto& [d, target] : order) {
        std::vector<int> seg;
        if (!std::isfinite(shortest(m, prev, target, &seg))) continue;
        for (int c : seg) out.push_back(cellFeet(m, c));
        prev = target;
    }
    return out;
}

}  // namespace cosmic
