// The rising liquids (the bosses' floods: lava, star plasma, the abyss's dark water, Voidworm's
// acid) are drawn as a body filling their span wall to wall, from their surface down into the
// ground under their floor, see-through near the surface and darker deeper (display only).
// 2.128: every liquid (floods, the raids' magma and acid, the arenas' pools and curtains, their
// warnings) is drawn from generated sheets, never a shape by hand; its surface moves in waves, never
// far from its level; its rise, its standing and its draining show (display only: the rules stay).

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "engine/core/FileUtil.h"
#include "engine/core/Paths.h"
#include "game/enemies/BossHazards.h"
#include "game/gameplay/LiquidBody.h"
#include "tests/TestFramework.h"

using namespace cosmic;
namespace fs = std::filesystem;

#ifdef _WIN32
#define COSMIC_LQ_NULL "NUL"
#else
#define COSMIC_LQ_NULL "/dev/null"
#endif

TEST_CASE("liquids: a flood's body spans its whole width and reaches under its floor at every age") {
    BossHazards::Flood f;
    f.left = 320.0f;
    f.right = 2240.0f;
    f.floorY = 800.0f;
    f.height = 150.0f;
    f.rise = 2.5f;
    f.hold = 6.0f;
    f.fall = 2.0f;
    for (float age : {0.3f, 1.25f, 2.5f, 5.0f, 9.0f, 10.2f}) {
        f.age = age;
        const Rect b = f.bodyRect();
        CHECK(b.x == f.left);
        CHECK(b.right() == f.right);
        CHECK(b.y == f.surfaceY());
        // Filled down to its floor and under it (no floating ribbon), whatever its level.
        CHECK(b.bottom() >= f.floorY + BossHazards::Flood::kSolidBelow);
        CHECK(b.h >= f.level() + BossHazards::Flood::kSolidBelow);
    }
}

TEST_CASE("liquids: each look is see-through at its surface, darker and denser deeper") {
    for (const char* look : {"", "lava", "plasma", "tide", "acid", "embers", "souls"}) {
        const LiquidLook l = liquidLook(look, Color{157, 255, 58, 255});
        CHECK(l.shallow.a < 255);
        CHECK(l.shallow.a >= 150);  // a body, not a veil
        CHECK(l.deep.a >= l.shallow.a);
        CHECK(l.deep.r + l.deep.g + l.deep.b < l.shallow.r + l.shallow.g + l.shallow.b);
    }
    // The acid takes the boss's light at its crest; the dark water does not glow from within.
    CHECK(liquidLook("acid", Color{157, 255, 58, 255}).crest.g == 255);
    CHECK(liquidLook("acid", Color{157, 255, 58, 255}).glowsInside);
    CHECK(!liquidLook("tide", Color{157, 255, 58, 255}).glowsInside);
    // The raids' magma: lava nothing shows through.
    CHECK(liquidLook("magma", Color{}).opaque);
    CHECK(std::string(liquidLook("magma", Color{}).sheet) == liquidLook("lava", Color{}).sheet);
    CHECK(!liquidLook("lava", Color{}).opaque);
    // A damage zone's style is one of them.
    CHECK(liquidOfZone("abyss") == "tide");
    CHECK(liquidOfZone("toxic") == "acid");
    CHECK(liquidOfZone("souls") == "souls");
    CHECK(liquidOfZone("magma") == "magma");
}

TEST_CASE("liquids (2.128): each look has its sheet, with every row the drawing reads") {
    const std::vector<std::string> sheets = {liquidLook("lava", {}).sheet,   liquidLook("plasma", {}).sheet, liquidLook("tide", {}).sheet,
                                             liquidLook("acid", {}).sheet,   liquidLook("embers", {}).sheet, liquidLook("souls", {}).sheet};
    for (size_t i = 0; i < sheets.size(); ++i)
        for (size_t j = i + 1; j < sheets.size(); ++j) CHECK(sheets[i] != sheets[j]);  // one each
    for (const std::string& s : sheets) {
        auto j = FileUtil::loadJson(Paths::assetsDir() / Paths::fromUtf8(s));
        CHECK(j.has_value());
        if (!j) continue;
        CHECK((*j)["frameWidth"].get<int>() == 64 + 2 * static_cast<int>(kLiquidGutter));  // 64 × 64 in their gutter
        CHECK((*j)["frameHeight"].get<int>() == 64 + 2 * static_cast<int>(kLiquidGutter));
        CHECK(fs::exists(Paths::assetsDir() / Paths::fromUtf8((*j)["texture"].get<std::string>())));
        for (const char* clip : {"body", "surface", "crest", "glow", "fall", "edge", "bubble", "mote", "seep", "trace", "mist", "depth"})
            CHECK((*j)["clips"].contains(clip));
        CHECK((*j)["clips"]["bubble"]["count"].get<int>() >= 12);  // rising (0..4), surfacing and popping (5..11)
    }
}

TEST_CASE("liquids (2.128): the sheets are their generator's output") {
    // Needs Python with numpy and Pillow (the asset tools); skipped without them.
    if (std::system("python3 -c \"import numpy, PIL\" > " COSMIC_LQ_NULL " 2>&1") != 0) {
        std::printf("  (python3 + numpy + Pillow absents : vérification du générateur des liquides sautée)\n");
        return;
    }
    CHECK(std::system("python3 tools/assetgen/environment/liquid_visuals.py --check > " COSMIC_LQ_NULL " 2>&1") == 0);
}

TEST_CASE("liquids (2.128): the surface moves in waves, never far from its level, never in columns") {
    const float left = 100.0f, right = 1700.0f;
    for (const LiquidMotion m : {LiquidMotion{}, LiquidMotion{1.0f, 0.0f, 0.0f, 0.0f}, LiquidMotion{0.0f, 1.0f, 0.0f, 0.0f},
                                 LiquidMotion{0.6f, 0.4f, 0.0f, 0.0f}}) {
        for (float waves : {0.2f, 0.8f, 1.0f, 1.25f}) {
            double sum = 0.0;
            int n = 0;
            float lo = 1e9f, hi = -1e9f;
            for (float t : {0.0f, 1.7f, 5.3f, 33.3f}) {
                float prev = liquidSwell(left, t, left, right, waves, m);
                for (float x = left; x <= right; x += 1.0f) {
                    const float h = liquidSwell(x, t, left, right, waves, m);
                    // What hurts is under its level: the drawn surface stays close to it.
                    CHECK(std::fabs(h) <= kMaxSwell);
                    // A smooth crest (a pixel further, it hardly moves): no steps, no columns.
                    CHECK(std::fabs(h - prev) < 0.9f);
                    prev = h;
                    sum += h;
                    ++n;
                    lo = std::min(lo, h);
                    hi = std::max(hi, h);
                }
            }
            CHECK(std::fabs(sum / n) < 1.6);  // around its level, not above nor under it
            CHECK(hi - lo > 0.5f);             // it moves
        }
    }
    // While it rises, its swells are taller than at rest.
    float rest = 0.0f, rising = 0.0f;
    for (float x = 200.0f; x < 1600.0f; x += 3.0f) {
        rest = std::max(rest, std::fabs(liquidSwell(x, 2.0f, left, right, 1.0f, {})));
        rising = std::max(rising, std::fabs(liquidSwell(x, 2.0f, left, right, 1.0f, {1.0f, 0.0f, 0.0f, 0.0f})));
    }
    CHECK(rising > rest + 2.0f);
}

TEST_CASE("liquids (2.128): a flood swells as it rises, settles, leaves its traces as it drains (display only)") {
    BossHazards::Flood f;
    f.left = 0.0f;
    f.right = 800.0f;
    f.floorY = 600.0f;
    f.height = 120.0f;
    f.rise = 1.0f;
    f.hold = 4.0f;
    f.fall = 1.0f;
    f.age = 0.5f;
    CHECK(liquidMotion(f.age, f.rise, f.hold, f.fall, f.floorY - f.height).surge > 0.95f);  // rising fastest
    CHECK(liquidMotion(f.age, f.rise, f.hold, f.fall, f.floorY - f.height).recede == 0.0f);
    f.age = 1.05f;
    CHECK(liquidMotion(f.age, f.rise, f.hold, f.fall, f.floorY - f.height).surge == 0.0f);
    CHECK(liquidMotion(f.age, f.rise, f.hold, f.fall, f.floorY - f.height).settle > 0.8f);  // just risen
    f.age = 4.5f;
    CHECK(liquidMotion(f.age, f.rise, f.hold, f.fall, f.floorY - f.height).settle == 0.0f);
    f.age = 5.5f;
    CHECK(std::fabs(liquidMotion(f.age, f.rise, f.hold, f.fall, f.floorY - f.height).recede - 0.5f) < 0.01f);
    CHECK(liquidMotion(f.age, f.rise, f.hold, f.fall, f.floorY - f.height).peakY == f.floorY - f.height);  // its traces from its highest
    // Its level (the rule) is the same as ever: a smooth rise and fall.
    f.age = 0.5f;
    CHECK(std::fabs(f.level() - 60.0f) < 0.01f);
    f.age = 3.0f;
    CHECK(f.level() == 120.0f);
}

namespace {
std::string readSource(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    std::string s = ss.str();
    // 2.130: the Windows checkout has CRLF line ends; the searches below look for "\n".
    s.erase(std::remove(s.begin(), s.end(), '\r'), s.end());
    return s;
}

/// The shapes drawn by hand: what the liquids must never be made of (only drawWorldTexture and
/// drawWorldGlow).
std::vector<std::string> handDrawn(const std::string& code) {
    std::vector<std::string> found;
    for (const char* call : {"fillWorldRect", "drawWorldRect", "drawWorldLine", "drawWorldCircle", "fillWorldCircle", "fillRect(", "drawRect(",
                             "drawLine(", "fillCircle(", "drawCircle(", "fillGradientV", "fillGradientH", "fillTriangle", "fillConvexPolygon",
                             "drawRing(", "drawArc(", "drawGeometry(", "fillRoundedRect", "dashedLine(", "drawRoundedRect"})
        if (code.find(call) != std::string::npos) found.push_back(call);
    return found;
}

std::string between(const std::string& code, const std::string& from, const std::string& to) {
    const size_t a = code.find(from);
    if (a == std::string::npos) return {};
    const size_t b = code.find(to, a + from.size());
    return code.substr(a, b == std::string::npos ? std::string::npos : b - a);
}
}  // namespace

TEST_CASE("liquids (2.128): nothing of them is drawn by hand (rectangles, lines, circles, gradients)") {
    const fs::path root = Paths::installDir();
    if (!fs::exists(root / "game" / "gameplay" / "LiquidBody.cpp")) return;  // sources not here (installed game)
    // The liquids' own files, whole.
    for (const char* f : {"game/gameplay/LiquidBody.cpp", "game/gameplay/entities/LiquidZones.cpp"}) {
        const std::string code = readSource(root / f);
        CHECK(!code.empty());
        const auto found = handDrawn(code);
        for (const std::string& c : found) std::printf("  %s : %s\n", f, c.c_str());
        CHECK(found.empty());
    }
    // The floods in the bosses' hazards, their warning in the guardians' attacks, the zones' dispatch.
    const std::string hz = readSource(root / "game/enemies/BossHazards.cpp");
    const std::string floods = between(hz, "// Lava tide (or star plasma", "// Walls of thorns");
    CHECK(!floods.empty());
    CHECK(handDrawn(floods).empty());
    CHECK(floods.find("drawLiquidBody") != std::string::npos);
    const std::string ga = readSource(root / "game/enemies/GuardianAttacks.cpp");
    const std::string warn = between(ga, "case AttackType::Flood:\n            // 2.128", "case AttackType::Well:");
    CHECK(!warn.empty());
    CHECK(handDrawn(warn).empty());
    CHECK(warn.find("drawLiquidWarning") != std::string::npos);
    const std::string ze = readSource(root / "game/gameplay/entities/HazardEntities.cpp");
    const std::string zone = between(ze, "    if (magma_) {\n        renderMagma(ctx);", "void DamageZoneEntity::loopReset");
    const std::string zoneRender = between(ze, "    if (magma_) {\n        renderMagma(ctx);", "\n}\n");
    CHECK(!zoneRender.empty());
    CHECK(handDrawn(zoneRender).empty());
    (void)zone;
}
