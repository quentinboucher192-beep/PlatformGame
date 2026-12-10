// 2.129 (docs/RAIDS.md « Les marques des gigaboss en textures »): what the raids' gigaboss draw over their arena (their
// zones, the seals of their targets, their gazes and chains, Skullmaw's eye-light, the Jardinier's shears and dial,
// Graviton's arrow, the carapace, the co-op plates) and the Horloger's mechanisms (its portal, its plates and lever, its
// keys, its bars) are textures, never plain shapes: no raw primitive left in the functions that draw them, every clip they
// draw exists in its sheet, the sheets are their generator's output, and the labels over the marks never overlap; the card
// of a gigaboss's arena never covers its title waking at the same time.

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "engine/animation/Animation.h"
#include "engine/core/FileUtil.h"
#include "engine/core/Paths.h"
#include "tests/TestFramework.h"
#include "ui/online/RaidHud.h"
#include "ui/screens/RaidMarkArt.h"

using namespace cosmic;

#ifdef _WIN32
#define COSMIC_RM_NULL "NUL"
#else
#define COSMIC_RM_NULL "/dev/null"
#endif

namespace {

std::string readSource(const std::string& rel) {
    std::ifstream in(Paths::installDir() / rel, std::ios::binary);
    if (!in) return {};
    std::ostringstream os;
    os << in.rdbuf();
    return os.str();
}

/// The text without its comments (// and /* */), its string literals emptied: only the code calls.
std::string codeOnly(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '/' && i + 1 < s.size() && s[i + 1] == '/') {
            while (i < s.size() && s[i] != '\n') ++i;
            out += '\n';
        } else if (s[i] == '/' && i + 1 < s.size() && s[i + 1] == '*') {
            i += 2;
            while (i + 1 < s.size() && !(s[i] == '*' && s[i + 1] == '/')) ++i;
            ++i;
        } else if (s[i] == '"') {
            out += '"';
            for (++i; i < s.size() && s[i] != '"'; ++i)
                if (s[i] == '\\') ++i;
            out += '"';
        } else {
            out += s[i];
        }
    }
    return out;
}

/// The body of the function whose definition starts with `head` (from its first brace to the matching one), "" if absent.
std::string bodyOf(const std::string& code, const std::string& head) {
    const size_t at = code.find(head);
    if (at == std::string::npos) return {};
    const size_t open = code.find('{', at);
    if (open == std::string::npos) return {};
    int depth = 0;
    for (size_t i = open; i < code.size(); ++i) {
        if (code[i] == '{') ++depth;
        if (code[i] == '}' && --depth == 0) return code.substr(open, i - open + 1);
    }
    return {};
}

/// The raw shapes the owner wants gone from these effects (only textures and soft lights remain).
const std::vector<std::string>& rawShapes() {
    static const std::vector<std::string> v = {"fillRect(",       "drawRect(",          "drawLine(",       "drawRing(",       "drawArc(",
                                               "fillTriangle(",   "fillCircle(",        "drawCircle(",     "fillRoundedRect(", "drawRoundedRect(",
                                               "fillConvexPolygon(", "fillGradientV(",  "fillGradientH(",  "fillWorldRect(",  "drawWorldRect(",
                                               "drawWorldLine(",  "drawWorldCircle(",   "fillWorldCircle(", "drawGeometry(",   "fillRoundedRectGradient("};
    return v;
}

std::vector<std::string> shapesIn(const std::string& code) {
    std::vector<std::string> found;
    for (const std::string& s : rawShapes())
        if (code.find(s) != std::string::npos) found.push_back(s);
    return found;
}

}  // namespace

TEST_CASE("raid marks: no raw shape left where the gigaboss's marks and the Horloger's mechanisms are drawn") {
    const std::string scene = codeOnly(readSource("ui/screens/RaidGameScene.cpp"));
    const std::string horloger = codeOnly(readSource("ui/online/HorlogerView.cpp"));
    const std::string art = codeOnly(readSource("ui/screens/RaidMarkArt.cpp"));
    if (scene.empty() || horloger.empty() || art.empty()) {
        std::printf("  (sources absentes : vérification des formes brutes des marques sautée)\n");
        return;
    }
    for (const char* fn : {"void drawGigabossWorld(", "void drawRoutineMarks(", "void drawSwitches("}) {
        const std::string body = bodyOf(scene, fn);
        CHECK(!body.empty());
        const std::vector<std::string> left = shapesIn(body);
        for (const std::string& s : left) std::printf("  %s : %s\n", fn, s.c_str());
        CHECK(left.empty());
        // Textures and soft lights only.
        CHECK(body.find("markart::") != std::string::npos);
    }
    for (const auto* src : {&horloger, &art}) {
        const std::vector<std::string> left = shapesIn(*src);
        for (const std::string& s : left) std::printf("  %s : %s\n", src == &art ? "RaidMarkArt.cpp" : "HorlogerView.cpp", s.c_str());
        CHECK(left.empty());
    }
}

TEST_CASE("raid marks: every clip drawn exists in its sheet, the sheets are their generator's output") {
    for (const auto& [sheet, clips] : markart::clipsUsed()) {
        const std::optional<Json> j = FileUtil::loadJson(Paths::assetsDir() / "animations" / (sheet + ".json"));
        CHECK(j.has_value());
        const auto set = AnimationSet::fromJson(*j, "animations/" + sheet + ".json");
        CHECK(set != nullptr);
        for (const std::string& c : clips) {
            if (!set->clip(c)) std::printf("  %s : clip « %s » absent\n", sheet.c_str(), c.c_str());
            CHECK(set->clip(c) != nullptr);
        }
    }
    // The seal's fill has its 24 steps, the zones loop on 6 frames.
    {
        const auto set = AnimationSet::fromJson(*FileUtil::loadJson(Paths::assetsDir() / "animations" / "raid_mark_seals.json"), "seals");
        CHECK(set->clip("fill")->frameCount() == 24);
    }
    CHECK(std::filesystem::exists(Paths::assetsDir() / "ui" / "gravity_arrow.png"));
    if (std::system("python3 -c \"import numpy, PIL\" > " COSMIC_RM_NULL " 2>&1") != 0) {
        std::printf("  (python3 + numpy + Pillow absents : vérification du générateur des marques sautée)\n");
        return;
    }
    CHECK(std::system("python3 tools/assetgen/characters/raid_marks.py --check > " COSMIC_RM_NULL " 2>&1") == 0);
}

TEST_CASE("raid marks: their labels are placed one after the other, never one over another, nor under a panel, nor off the screen") {
    const float W = 1600.0f, H = 900.0f;
    // Five labels wished at the same place (a Graviton sector and its arrow, Dreadfang's sweeps on near storeys…), one
    // more under a panel of the HUD, one off the top of the screen, one beside the team's names.
    std::vector<Rect> wished(5, Rect{700.0f, 400.0f, 160.0f, 22.0f});
    wished.push_back({20.0f, 300.0f, 140.0f, 22.0f});
    wished.push_back({900.0f, -10.0f, 120.0f, 22.0f});
    wished.push_back({1200.0f, 500.0f, 120.0f, 22.0f});
    const std::vector<Rect> panels = {{0.0f, 200.0f, 240.0f, 280.0f}};
    const std::vector<Rect> names = {{1180.0f, 495.0f, 160.0f, 20.0f}};
    const auto placed = markart::placeLabels(wished, names, panels, W, H, 2.0f);
    CHECK(placed.size() == wished.size());
    std::vector<Rect> shown;
    for (const auto& p : placed) {
        if (!p) continue;
        const Rect& r = *p;
        CHECK(r.x >= 0.0f && r.y >= 0.0f && r.right() <= W && r.bottom() <= H);
        for (const Rect& o : shown) CHECK(!o.intersects(r));
        for (const Rect& o : panels) CHECK(!o.intersects(r));
        for (const Rect& o : names) CHECK(!o.intersects(r));
        shown.push_back(r);
    }
    // The five at one place are all shown, stacked upward, each its own height.
    int stacked = 0;
    for (size_t i = 0; i < 5; ++i) stacked += placed[i] ? 1 : 0;
    CHECK(stacked == 5);
    CHECK(placed[1]->bottom() <= placed[0]->y);
    // The one wished off the top of the screen is left out (nothing drawn half out of it).
    CHECK(!placed[6].has_value());
}

TEST_CASE("raid HUD: the card of a gigaboss's arena never covers its title waking at the same time, nor a panel") {
    const float W = 1600.0f, H = 900.0f, bw = 640.0f, bh = 96.0f;
    // No title: where it always was (30 % of the screen's height).
    const std::optional<Rect> alone = raidhud::arenaIntroBox(W, H, bw, bh, 8.0f, {}, {});
    CHECK(alone.has_value());
    CHECK_NEAR(alone->y, H * 0.3f, 0.01);
    // A gigaboss's title and its description (Hud::titleRects: « SKULLMAW, LE CRÂNE QUI VOIT TOUT » and its paragraph).
    const std::vector<Rect> titles = {{180.0f, 280.0f, 1240.0f, 240.0f}};
    const std::vector<Rect> panels = {{10.0f, 200.0f, 230.0f, 300.0f}, {575.0f, 10.0f, 565.0f, 100.0f}};
    const std::optional<Rect> over = raidhud::arenaIntroBox(W, H, bw, bh, 8.0f, titles, panels);
    CHECK(over.has_value());
    CHECK(!over->intersects(titles[0]));
    for (const Rect& p : panels) CHECK(!over->intersects(p));
    CHECK(over->y >= 0.0f && over->bottom() <= H);
    CHECK(over->bottom() <= titles[0].y);  // over the title: room there
    // No room over it: under its description.
    const std::vector<Rect> high = {{180.0f, 100.0f, 1240.0f, 300.0f}};
    const std::optional<Rect> under = raidhud::arenaIntroBox(W, H, bw, bh, 8.0f, high, {});
    CHECK(under.has_value());
    CHECK(under->y >= high[0].bottom());
    // The hints' bubbles under the description (Hud::hintRects, passed with the panels): the card keeps off them too.
    const std::vector<Rect> bubbles = {{560.0f, 408.0f, 800.0f, 56.0f}};
    CHECK(!raidhud::arenaIntroBox(W, H, bw, bh, 8.0f, high, bubbles).has_value());  // the only free place was where they are
    const std::vector<Rect> lower = {{560.0f, 700.0f, 800.0f, 56.0f}};
    const std::optional<Rect> clear = raidhud::arenaIntroBox(W, H, bw, bh, 8.0f, high, lower);
    CHECK(clear.has_value());
    if (clear) CHECK(!clear->intersects(lower[0]));
    // No room at all: not drawn (the title says the same).
    const std::vector<Rect> all = {{0.0f, 0.0f, W, H}};
    CHECK(!raidhud::arenaIntroBox(W, H, bw, bh, 8.0f, all, {}).has_value());
}
