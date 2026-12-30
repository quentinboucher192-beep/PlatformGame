// Lot E (2.236): no liquid flying in the air, anywhere in the game. Every pool — an object « liquid » whose « forme » is
// « bassin », or a damage zone drawn as a pool of its liquid (game/gameplay/entities/LiquidZones.cpp) — is held: solid
// (« solid », « breakable », « crumble_wall ») or another pool against each of its sides over all its height, and under
// all its bottom, except where it meets the level's bounds or the edge of one of its worlds (2.184: « worlds », a void
// of LevelData::kWorldGap between two; 2 px of tolerance). A liquid that floats is a bubble
// (« forme » « bulle », « ovale », « capsule », « coussin »: tests/test_liquid_bubbles.cpp), never a pool.
//
// The damage zones drawn as a pool: « magma » wider than tall, « coulee » and « rising » (the raids' and the towers'
// molten rock, drawn even when « visible » is off), and, visible, « plasma », « abyss », « embers », « souls » wider than
// tall, and « toxic » with « overActors » wider than tall (the raids' acid reflux). Not pools: « toxic » otherwise (a mist
// hanging in the air, drawToxicMist), « snow » (an avalanche), a zone taller than wide of those liquids (a curtain
// pouring down, drawLiquidFall: a cascade, open on its sides), an invisible zone of the arenas' styles.
//
// Simulation 48 (game/gameplay/LiquidJets.h): a pool with waves (« swell ») is held on its sides up to its highest crest
// (« swell » tiles over its top, at most its depth less 8 px), not only up to its level at rest; and a geyser (« geyser »)
// bursts from a pool or from the ground: under its whole mouth (the middle of the bottom of its rectangle, « columnWidth »
// tiles wide) there is solid, or the mouth is inside a pool (at its floor or under its surface).

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

#include "engine/core/FileUtil.h"
#include "engine/core/Paths.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
constexpr float kTol = 2.0f;

struct Box {
    float x, y, w, h;
    float right() const { return x + w; }
    float bottom() const { return y + h; }
};

bool rectOf(const Json& o, Box& b) {
    if (!o.contains("rect") || !o["rect"].is_array() || o["rect"].size() != 4) return false;
    b = {o["rect"][0].get<float>(), o["rect"][1].get<float>(), o["rect"][2].get<float>(), o["rect"][3].get<float>()};
    return true;
}

std::string str(const Json& props, const char* key, const char* def) {
    return props.is_object() && props.contains(key) && props[key].is_string() ? props[key].get<std::string>() : std::string(def);
}

bool flag(const Json& props, const char* key, bool def) {
    return props.is_object() && props.contains(key) && props[key].is_boolean() ? props[key].get<bool>() : def;
}

/// Whether the object is a pool of liquid (see the top of the file).
bool pool(const Json& o, const Box& b) {
    const std::string type = o.value("type", "");
    const Json props = o.contains("props") ? o["props"] : Json::object();
    if (type == "liquid") return str(props, "forme", "bassin") == "bassin";
    if (type != "damage_zone") return false;
    const std::string style = str(props, "style", "toxic");
    if (style == "coulee" || style == "rising") return true;
    if (style == "magma") return b.w >= b.h;
    if (!flag(props, "visible", true)) return false;
    if (style == "plasma" || style == "abyss" || style == "embers" || style == "souls") return b.w >= b.h;
    if (style == "toxic") return flag(props, "overActors", false) && b.w >= b.h;
    return false;
}

float num(const Json& props, const char* key, float def) {
    return props.is_object() && props.contains(key) && props[key].is_number() ? props[key].get<float>() : def;
}

/// Simulation 48: how high the crests of a pool rise over its top (LiquidJets.cpp: liquidSwellOf).
float crestOf(const Json& o, const Box& b) {
    const Json props = o.contains("props") ? o["props"] : Json::object();
    if (o.value("type", "") != "liquid") return 0.0f;
    const float tiles = std::clamp(num(props, "swell", 0.0f), 0.0f, 8.0f);
    return std::min(tiles * 16.0f, std::max(0.0f, b.h - 8.0f));
}

/// The gaps of [a, b] the intervals leave (more than kTol each).
std::vector<std::pair<float, float>> gaps(std::vector<std::pair<float, float>> iv, float a, float b) {
    std::sort(iv.begin(), iv.end());
    std::vector<std::pair<float, float>> out;
    float cur = a;
    for (const auto& [s, e] : iv) {
        if (e <= a || s >= b) continue;
        if (s > cur + kTol) out.push_back({cur, s});
        cur = std::max(cur, e);
    }
    if (cur < b - kTol) out.push_back({cur, b});
    return out;
}

std::string describe(const std::vector<std::pair<float, float>>& g) {
    std::string s;
    for (const auto& [a, b] : g) {
        char buf[64];
        std::snprintf(buf, sizeof buf, " %.0f..%.0f", a, b);
        s += buf;
    }
    return s;
}

/// The pools of a level that are not held, one line each.
std::vector<std::string> unheld(const Json& level, const std::string& name) {
    std::vector<std::string> out;
    if (!level.is_object() || !level.contains("objects") || !level["objects"].is_array()) return out;
    Box bounds{-1e9f, -1e9f, 2e9f, 2e9f};
    if (level.contains("bounds") && level["bounds"].is_array() && level["bounds"].size() == 4)
        bounds = {level["bounds"][0].get<float>(), level["bounds"][1].get<float>(), level["bounds"][2].get<float>(), level["bounds"][3].get<float>()};
    // 2.184: the edges of its worlds are edges of the level.
    std::vector<float> edges{bounds.x, bounds.right()};
    if (level.contains("worlds") && level["worlds"].is_array())
        for (const Json& wd : level["worlds"])
            if (wd.is_object() && wd.contains("x") && wd.contains("w")) {
                edges.push_back(wd["x"].get<float>());
                edges.push_back(wd["x"].get<float>() + wd["w"].get<float>());
            }
    std::vector<Box> walls, rock, basins;
    std::vector<std::pair<const Json*, Box>> pools, geysers;
    for (const Json& o : level["objects"]) {
        Box b;
        if (!o.is_object() || !rectOf(o, b)) continue;
        const std::string type = o.value("type", "");
        if (type == "solid" || type == "breakable" || type == "crumble_wall") {
            walls.push_back(b);
            rock.push_back(b);
        }
        if (type == "geyser") geysers.push_back({&o, b});
        if (pool(o, b)) {
            walls.push_back(b);  // another pool against it holds it too
            basins.push_back(b);
            pools.push_back({&o, b});
        }
    }
    // Simulation 48: a geyser's mouth, on the ground or in a pool — and out of a flat surface: a pool without waves
    // (« swell » 0), or ground whose top is at its mouth from side to side.
    for (const auto& [o, b] : geysers) {
        const Json props = o->contains("props") ? (*o)["props"] : Json::object();
        const float w = std::clamp(num(props, "columnWidth", 2.0f), 1.0f, 16.0f) * 16.0f;
        const float cx = b.x + b.w * 0.5f, base = b.bottom();
        std::vector<std::pair<float, float>> iv, flat;
        bool inPool = false, waves = false;
        for (const Box& r : rock) {
            if (r.y <= base + kTol && r.bottom() > base) iv.push_back({r.x, r.right()});
            if (std::abs(r.y - base) <= kTol) flat.push_back({r.x, r.right()});
        }
        for (const auto& [po, r] : pools)
            if (r.y - kTol <= base && base <= r.bottom() + kTol && r.x - kTol <= cx && cx <= r.right() + kTol) {
                iv.push_back({r.x, r.right()});
                inPool = true;
                if (crestOf(*po, r) > 0.0f) waves = true;
            }
        char buf[160];
        std::snprintf(buf, sizeof buf, "%s %s geyser [%.0f,%.0f,%.0f,%.0f] :", name.c_str(), o->value("id", "?").c_str(), b.x, b.y, b.w, b.h);
        if (const auto g = gaps(iv, cx - w * 0.5f, cx + w * 0.5f); !g.empty())
            out.push_back(std::string(buf) + " bouche dans le vide (x" + describe(g) + ")");
        else if (waves)
            out.push_back(std::string(buf) + " bouche dans un bassin à vagues (un geyser sort d'une surface plate)");
        else if (!inPool && !gaps(flat, cx - w * 0.5f, cx + w * 0.5f).empty())
            out.push_back(std::string(buf) + " bouche hors d'un sol plat (un geyser sort d'une surface plate)");
    }
    for (const auto& [o, b] : pools) {
        std::string bad;
        auto side = [&](float px, const char* what) {
            if (px <= bounds.x + kTol || px >= bounds.right() - kTol) return;  // the level's edge
            for (float e : edges)
                if (std::abs(px - e) <= kTol) return;  // a world's edge
            std::vector<std::pair<float, float>> iv;
            for (const Box& r : walls)
                if (!(r.x == b.x && r.y == b.y && r.w == b.w && r.h == b.h) && r.x - kTol <= px && px <= r.right() + kTol) iv.push_back({r.y, r.bottom()});
            // Simulation 48: up to its highest crest.
            if (const auto g = gaps(iv, b.y - crestOf(*o, b), b.bottom()); !g.empty()) bad += std::string(" ") + what + " (y" + describe(g) + ")";
        };
        side(b.x, "gauche");
        side(b.right(), "droite");
        if (b.bottom() < bounds.bottom() - kTol) {
            std::vector<std::pair<float, float>> iv;
            for (const Box& r : walls)
                if (!(r.x == b.x && r.y == b.y && r.w == b.w && r.h == b.h) && r.y - kTol <= b.bottom() && b.bottom() <= r.bottom() + kTol)
                    iv.push_back({r.x, r.right()});
            if (const auto g = gaps(iv, b.x, b.right()); !g.empty()) bad += " dessous (x" + describe(g) + ")";
        }
        if (!bad.empty()) {
            char buf[160];
            std::snprintf(buf, sizeof buf, "%s %s %s [%.0f,%.0f,%.0f,%.0f] :", name.c_str(), o->value("id", "?").c_str(), o->value("type", "").c_str(),
                          b.x, b.y, b.w, b.h);
            out.push_back(buf + bad);
        }
    }
    return out;
}

std::vector<fs::path> levelFiles() {
    std::vector<fs::path> files;
    for (const char* dir : {"levels", "outremonde"}) {
        std::error_code ec;
        for (const auto& e : fs::directory_iterator(Paths::dataDir() / dir, ec))
            if (e.is_regular_file() && e.path().extension() == ".json") files.push_back(e.path());
    }
    std::sort(files.begin(), files.end());
    return files;
}
}  // namespace

TEST_CASE("liquid containment: the rule itself (held, open on a side, open under, at the level's edge, a bubble)") {
    auto level = [](std::vector<Json> objects) {  // a vector: one object stays a list on MSVC too
        return Json{{"bounds", {0, 0, 2000, 1000}}, {"objects", std::move(objects)}};
    };
    auto o = [](const char* id, const char* type, std::vector<float> r, Json props = Json::object()) {
        return Json{{"id", id}, {"type", type}, {"rect", r}, {"props", std::move(props)}};
    };
    const Json water = {{"kind", "water"}};
    // Held: banks of rock on both sides, a floor under it.
    CHECK(unheld(level({o("a", "liquid", {400, 600, 200, 100}, water), o("g", "solid", {300, 600, 100, 200}),
                        o("d", "solid", {600, 580, 100, 220}), o("s", "breakable", {380, 700, 240, 100})}),
                 "t")
              .empty());
    // Its surface 16 px over its banks: open on both sides.
    CHECK(unheld(level({o("a", "liquid", {400, 584, 200, 116}, water), o("g", "solid", {300, 600, 100, 200}),
                        o("d", "solid", {600, 600, 100, 200}), o("s", "solid", {380, 700, 240, 100})}),
                 "t")
              .size() == 1);
    // Nothing under a part of it.
    CHECK(unheld(level({o("a", "liquid", {400, 600, 200, 100}, water), o("g", "solid", {300, 600, 100, 200}),
                        o("d", "solid", {600, 600, 100, 200}), o("s", "solid", {380, 700, 120, 100})}),
                 "t")
              .size() == 1);
    // Against the level's edges (left and bottom): held there; two pools side by side hold each other.
    CHECK(unheld(level({o("a", "liquid", {0, 900, 300, 100}, water), o("b", "liquid", {300, 900, 300, 100}, {{"kind", "lava"}}),
                        o("d", "crumble_wall", {600, 880, 50, 120})}),
                 "t")
              .empty());
    // A bubble floats: never a pool. A toxic mist hangs in the air; an abyss pool must be held.
    CHECK(unheld(level({o("a", "liquid", {400, 200, 200, 200}, {{"kind", "water"}, {"forme", "bulle"}}),
                        o("m", "damage_zone", {800, 200, 200, 100}, {{"style", "toxic"}})}),
                 "t")
              .empty());
    CHECK(unheld(level({o("z", "damage_zone", {800, 200, 200, 100}, {{"style", "abyss"}})}), "t").size() == 1);
    CHECK(unheld(level({o("z", "damage_zone", {800, 200, 100, 400}, {{"style", "abyss"}})}), "t").empty());  // a curtain
    // 2.184: against the edge of a world (the void between two worlds), as against the level's.
    Json two = level({o("a", "liquid", {800, 900, 200, 100}, water), o("g", "solid", {700, 880, 100, 120})});
    CHECK(unheld(two, "t").size() == 1);
    two["worlds"] = Json::array({Json{{"id", "w1"}, {"x", 0}, {"w", 1000}}, Json{{"id", "w2"}, {"x", 1256}, {"w", 744}}});
    CHECK(unheld(two, "t").empty());
}

TEST_CASE("liquid containment: a pool's waves under its banks, a geyser's mouth on the ground or in a pool (simulation 48)") {
    auto level = [](std::vector<Json> objects) {  // a vector: one object stays a list on MSVC too
        return Json{{"bounds", {0, 0, 2000, 1000}}, {"objects", std::move(objects)}};
    };
    auto o = [](const char* id, const char* type, std::vector<float> r, Json props = Json::object()) {
        return Json{{"id", id}, {"type", type}, {"rect", r}, {"props", std::move(props)}};
    };
    // Lava at rest at y 600, crests 2 tiles (32 px) over it: banks up to 580 are too low, up to 560 hold it.
    const Json wavy = {{"kind", "lava"}, {"swell", 2.0}, {"swellLength", 12.0}};
    CHECK(unheld(level({o("a", "liquid", {400, 600, 200, 100}, wavy), o("g", "solid", {300, 580, 100, 220}),
                        o("d", "solid", {600, 580, 100, 220}), o("s", "solid", {380, 700, 240, 100})}),
                 "t")
              .size() == 1);
    CHECK(unheld(level({o("a", "liquid", {400, 600, 200, 100}, wavy), o("g", "solid", {300, 568, 100, 232}),
                        o("d", "solid", {600, 568, 100, 232}), o("s", "solid", {380, 700, 240, 100})}),
                 "t")
              .empty());
    // Its crests never rise more than its depth less 8 px: a pool 24 px deep with « swell » 4 needs banks 16 px over it.
    CHECK(unheld(level({o("a", "liquid", {400, 676, 200, 24}, {{"kind", "water"}, {"swell", 4.0}}), o("g", "solid", {300, 660, 100, 140}),
                        o("d", "solid", {600, 660, 100, 140}), o("s", "solid", {380, 700, 240, 100})}),
                 "t")
              .empty());
    // A geyser on the ground (its mouth on a floor), in a pool (on its floor), over the void (not held), on a ledge too
    // narrow for its mouth (3 tiles wide: 48 px, the ledge 32).
    const Json jet = {{"kind", "lava"}, {"columnWidth", 3.0}};
    CHECK(unheld(level({o("j", "geyser", {500, 684, 48, 16}, jet), o("s", "solid", {400, 700, 300, 100})}), "t").empty());
    CHECK(unheld(level({o("a", "liquid", {400, 600, 200, 100}, {{"kind", "lava"}}), o("g", "solid", {300, 600, 100, 200}),
                        o("d", "solid", {600, 600, 100, 200}), o("s", "solid", {380, 700, 240, 100}), o("j", "geyser", {476, 684, 48, 16}, jet)}),
                 "t")
              .empty());
    CHECK(unheld(level({o("j", "geyser", {500, 384, 48, 16}, jet), o("s", "solid", {400, 700, 300, 100})}), "t").size() == 1);
    CHECK(unheld(level({o("j", "geyser", {500, 684, 48, 16}, jet), o("s", "solid", {508, 700, 32, 100})}), "t").size() == 1);
    // Out of a flat surface only: not a pool with waves, not sunk in the rock (its top above the mouth).
    CHECK(unheld(level({o("a", "liquid", {400, 600, 200, 100}, {{"kind", "lava"}, {"swell", 1.0}}), o("g", "solid", {300, 560, 100, 240}),
                        o("d", "solid", {600, 560, 100, 240}), o("s", "solid", {380, 700, 240, 100}), o("j", "geyser", {476, 684, 48, 16}, jet)}),
                 "t")
              .size() == 1);
    CHECK(unheld(level({o("j", "geyser", {500, 684, 48, 16}, jet), o("s", "solid", {400, 690, 300, 100})}), "t").size() == 1);
    // Its mouth under a pool's surface (the geyser placed in the middle of its depth) is held by that pool.
    CHECK(unheld(level({o("a", "liquid", {400, 600, 200, 100}, {{"kind", "water"}}), o("g", "solid", {300, 600, 100, 200}),
                        o("d", "solid", {600, 600, 100, 200}), o("s", "solid", {380, 700, 240, 100}),
                        o("j", "geyser", {476, 634, 48, 16}, {{"kind", "water"}, {"columnWidth", 3.0}})}),
                 "t")
              .empty());
}

TEST_CASE("liquid containment: no pool of liquid flies, in any level of the campaign or of the Outremonde") {
    // Known debts, each still to fix (the line goes once it is held: a debt that is no longer one fails too). The
    // magma of « la coulée » and of « le magma gagne » is held by its banks since 2.236: none left.
    static const std::set<std::string> debts = {};
    std::vector<std::string> problems;
    std::set<std::string> owed;
    int levels = 0;
    for (const fs::path& f : levelFiles()) {
        const auto j = FileUtil::loadJson(f);
        if (!j) continue;
        ++levels;
        for (std::string& line : unheld(*j, Paths::toUtf8(f.filename()))) {
            const std::string key = line.substr(0, line.find(' ', line.find(' ') + 1));  // "file id"
            if (debts.count(key)) {
                owed.insert(key);
                continue;
            }
            problems.push_back(std::move(line));
        }
    }
    for (const std::string& line : problems) std::printf("  liquide non contenu : %s\n", line.c_str());
    for (const std::string& d : debts)
        if (!owed.count(d)) std::printf("  dette réglée, à retirer de la liste : %s\n", d.c_str());
    CHECK(levels >= 30);
    CHECK(problems.empty());
    CHECK(owed.size() == debts.size());
}
