// The astres of the Mer de nuages (1 January, tools/levelgen/outremonde_nuages_astres.py), read back from the world as built:
// mini-planets over a cloud (their field empty of walls, its bottom a jump above the cloud), reversed-gravity zones under a slab of
// cloud bank with a cloud below (standing on it, Nova is out of the zone; a jump puts her in), and grapple anchors clear of any
// wall. The creatures of the region fly: none of its new ones stands on the black hole.
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include "game/levels/LevelData.h"
#include "game/outremonde/Outremonde.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
constexpr float kT = 16.0f;

bool overlaps(const Rect& a, const Rect& b) { return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; }

std::vector<LevelData> clouds() {
    std::vector<LevelData> out;
    for (const char* f : {"outremonde/nuages.json", "outremonde/nuages_2.json", "outremonde/nuages_3.json", "outremonde/nuages_4.json"}) {
        std::string err;
        auto l = outremonde::loadLevel(&err, f);
        CHECK(l.has_value());
        if (l) out.push_back(std::move(*l));
    }
    return out;
}

/// A cloud (a one-way platform; made crumbling by the hardening pass, it comes back) under the column [x0, x1], its top between `lo` and `hi` px below `y`.
bool cloudUnder(const LevelData& l, float x0, float x1, float y, float lo, float hi) {
    for (const LevelObject& o : l.objects)
        if ((o.type == "oneway" || o.type == "solid" || o.type == "crumble_platform") && o.rect.x <= x1 && x0 <= o.rect.x + o.rect.w && o.rect.y - y >= lo && o.rect.y - y <= hi)
            return true;
    return false;
}
}  // namespace

TEST_CASE("nuages astres: mini-planets, reversed gravity and grapple anchors, each one reached from a cloud") {
    const auto files = clouds();
    int planets = 0, zones = 0, anchors = 0;
    for (const LevelData& l : files) {
        for (const LevelObject& o : l.objects) {
            if (o.type == "mini_planet") {
                ++planets;
                for (const LevelObject& s : l.objects)
                    if (s.type == "solid" && s.prop<bool>("collision", true)) CHECK(!overlaps(s.rect, o.rect));  // its field empty of walls
                const float cx = o.rect.x + o.rect.w * 0.5f;
                CHECK(cloudUnder(l, cx - 8.0f, cx + 8.0f, o.rect.y + o.rect.h, 3.0f * kT, 7.0f * kT));  // a jump into the field
            } else if (o.type == "gravity_zone") {
                // Those of the sky only (a zone with a cloud bank slab on top): others belong to rooms of other kinds.
                bool slab = false;
                for (const LevelObject& s : l.objects)
                    if (s.type == "solid" && s.propStr("material") == "cloud_bank" && std::abs(s.rect.y + s.rect.h - o.rect.y) < 1.0f &&
                        s.rect.x <= o.rect.x && o.rect.x + o.rect.w <= s.rect.x + s.rect.w)
                        slab = true;
                if (!slab) continue;
                ++zones;
                CHECK(o.prop<bool>("active", false));
                // A cloud below, 4 tiles under the zone: Nova stands out of it, a jump takes her in; falling out, she lands on it.
                CHECK(cloudUnder(l, o.rect.x, o.rect.x + o.rect.w, o.rect.y + o.rect.h, 3.5f * kT, 4.5f * kT));
            } else if (o.type == "grapple_point") {
                ++anchors;
                for (const LevelObject& s : l.objects)
                    if (s.type == "solid" && s.prop<bool>("collision", true)) CHECK(!overlaps(s.rect, o.rect));
            }
        }
    }
    std::printf("  nuages : %d mini-planètes, %d zones de gravité, %d ancres\n", planets, zones, anchors);
    CHECK(planets >= 25);
    CHECK(zones >= 10);
    CHECK(anchors >= 20);
}

TEST_CASE("nuages astres: the new creatures and lords of the sky are in the rooms, the rare ones more common") {
    const auto files = clouds();
    std::map<std::string, int> n;
    for (const LevelData& l : files)
        for (const LevelObject& o : l.objects)
            if (o.type == "enemy") ++n[o.propStr("enemy")];
    for (const char* id : {"brisaile", "grelinette", "orageon", "flammeche", "voletine", "ombrelune", "bulleciel", "arcelet", "tournevent",
                           "plumeau", "nimbule", "cometelle"})
        CHECK(n[id] >= 10);
    for (const char* id : {"cyclonelle", "greleur", "embrasee", "tonnant", "nocturle", "serpentarc"}) CHECK(n[id] == 1);
    CHECK(n["jumeclair"] >= 100);  // 44 before
    CHECK(n["givron"] >= 35);  // 15 before
}
