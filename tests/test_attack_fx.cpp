// 2.128: the marks of the bosses' attacks are textures (game/gameplay/AttackFx.h). No raw shape
// (rectangle, line, circle, triangle, arc) is left in the files that draw the attacks, alerts and
// shots of the campaign bosses and the guardians; the sheets made by
// tools/assetgen/characters/attack_fx.py hold every clip the game asks for.

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "engine/core/FileUtil.h"
#include "engine/core/Paths.h"
#include "tests/TestFramework.h"

using namespace cosmic;
namespace fs = std::filesystem;

namespace {

std::string readFile(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

/// The source without its comments nor the contents of its string literals (same length, blanked).
std::string codeOnly(const std::string& src) {
    std::string out = src;
    size_t i = 0, n = src.size();
    while (i < n) {
        if (src[i] == '/' && i + 1 < n && src[i + 1] == '/') {
            while (i < n && src[i] != '\n') out[i++] = ' ';
            continue;
        }
        if (src[i] == '/' && i + 1 < n && src[i + 1] == '*') {
            while (i + 1 < n && !(src[i] == '*' && src[i + 1] == '/')) {
                if (src[i] != '\n') out[i] = ' ';
                ++i;
            }
            if (i + 1 < n) out[i] = out[i + 1] = ' ';
            i += 2;
            continue;
        }
        if (src[i] == '"') {
            ++i;
            while (i < n && src[i] != '"' && src[i] != '\n') {
                if (src[i] == '\\' && i + 1 < n) out[i++] = ' ';
                out[i++] = ' ';
            }
            ++i;
            continue;
        }
        ++i;
    }
    return out;
}

/// The raw shapes of the Renderer: whatever is not a texture (drawWorldTexture, drawTexture) nor its
/// glow (drawWorldGlow, drawGlow).
const char* const kRaw[] = {"fillWorldRect(",   "drawWorldRect(", "drawWorldLine(", "drawWorldCircle(", "fillWorldCircle(", "fillRect(",
                            "drawRect(",        "drawLine(",      "fillCircle(",    "drawCircle(",      "drawRing(",        "drawArc(",
                            "fillTriangle(",    "fillConvexPolygon(", "drawGeometry(", "fillGradientV(", "fillGradientH(",  "fillRoundedRect(",
                            "drawRoundedRect("};

/// Every raw shape called in `code` (between `from` and `to`), as "file:line call".
std::vector<std::string> rawShapes(const std::string& name, const std::string& code, size_t from = 0, size_t to = std::string::npos) {
    std::vector<std::string> found;
    to = std::min(to, code.size());
    for (const char* call : kRaw) {
        const std::string c(call);
        for (size_t at = code.find(c, from); at != std::string::npos && at < to; at = code.find(c, at + 1)) {
            // A call (".fill…(" or "->fill…("), not a longer name that ends the same way.
            if (at == 0) continue;
            const char before = code[at - 1];
            if (before != '.' && before != '>') continue;
            const int line = 1 + static_cast<int>(std::count(code.begin(), code.begin() + static_cast<std::ptrdiff_t>(at), '\n'));
            found.push_back(name + ":" + std::to_string(line) + " " + c);
        }
    }
    return found;
}

/// The body of `signature` (from it to the next definition at the start of a line).
std::pair<size_t, size_t> bodyOf(const std::string& code, const std::string& signature) {
    const size_t a = code.find(signature);
    if (a == std::string::npos) return {std::string::npos, std::string::npos};
    size_t b = code.find("\nvoid ", a + signature.size());
    if (b == std::string::npos) b = code.find("\n}  // namespace", a);
    return {a, b == std::string::npos ? code.size() : b};
}

}  // namespace

TEST_CASE("attack fx: no raw shape left in the bosses' attacks, alerts and shots") {
    const fs::path root = Paths::installDir();
    if (!fs::exists(root / "game" / "enemies" / "BossHazards.cpp")) return;  // sources not here (installed game)
    // Whole files: every shape they draw is an attack, an alert, a hazard or a shot.
    const char* const whole[] = {"game/enemies/BossHazards.cpp",     "game/enemies/EnemyAttacks.cpp",   "game/enemies/GuardianAttacks.cpp",
                                 "game/enemies/DragonAttacks.cpp",   "game/enemies/GolemAttacks.cpp",   "game/enemies/LicheAttacks.cpp",
                                 "game/enemies/PhoenixAttacks.cpp",  "game/enemies/TitanAttacks.cpp",   "game/enemies/EnemyProjectiles.cpp",
                                 "game/enemies/EnemyProjectilesTrail.cpp", "game/enemies/EnemyMechanicsRender.cpp", "game/gameplay/AttackFx.cpp"};
    std::vector<std::string> found;
    for (const char* f : whole) {
        const std::string code = codeOnly(readFile(root / f));
        CHECK(!code.empty());
        size_t skipFrom = std::string::npos, skipTo = std::string::npos;
        if (std::string(f) == "game/enemies/GuardianAttacks.cpp") {
            // The alert of the lava's tide (« Marée de lave ») belongs to the liquids' work: if it still
            // draws its line of old, it is not counted here.
            const size_t a = code.find("case AttackType::Flood:\n            if (tele && path_.size() == 2)");
            if (a != std::string::npos) {
                skipFrom = a;
                skipTo = code.find("case AttackType::Well:", a);
            }
        }
        for (const std::string& s : rawShapes(f, code)) {
            const int line = std::stoi(s.substr(s.find(':') + 1));
            const size_t pos = [&] {
                size_t p = 0;
                for (int l = 1; l < line && p != std::string::npos; ++l) p = code.find('\n', p) + 1;
                return p;
            }();
            if (skipFrom != std::string::npos && pos >= skipFrom && pos < skipTo) continue;
            found.push_back(s);
        }
    }
    // GameRenderer: its veil of ash and the shots it draws (the rest of the file is another matter).
    const std::string gr = codeOnly(readFile(root / "game" / "gameplay" / "GameRenderer.cpp"));
    for (const char* fn : {"void GameRenderer::drawAshVeil(", "void GameRenderer::drawProjectiles("}) {
        const auto [a, b] = bodyOf(gr, fn);
        CHECK(a != std::string::npos);
        if (a == std::string::npos) continue;
        for (const std::string& s : rawShapes("game/gameplay/GameRenderer.cpp", gr, a, b)) found.push_back(s);
    }
    for (const std::string& s : found) std::printf("  forme brute : %s\n", s.c_str());
    CHECK(found.empty());
    // The helpers copied from file to file are gone: one module draws the chevrons, the dotted
    // lines and the stripes.
    for (const char* f : {"game/enemies/DragonAttacks.cpp", "game/enemies/GolemAttacks.cpp", "game/enemies/PhoenixAttacks.cpp",
                          "game/enemies/TitanAttacks.cpp", "game/enemies/GuardianAttacks.cpp"}) {
        const std::string code = codeOnly(readFile(root / f));
        CHECK(code.find("void chevron(") == std::string::npos);
        CHECK(code.find("void stripes(") == std::string::npos);
    }
}

TEST_CASE("attack fx: the sheets hold every clip the game draws") {
    struct Want {
        const char* sheet;
        int frameW, frameH;
        std::vector<std::pair<const char*, int>> clips;  // name, frames at least
    };
    const std::vector<Want> wants = {
        {"animations/attack_soft.json", 64, 64,
         {{"puff", 4}, {"wisp", 4}, {"halo", 4}, {"mark", 4}, {"streak", 1}, {"beam", 4}, {"chevron", 2}, {"dash", 1}, {"spark", 4}, {"crack", 4},
          {"reticle", 2}, {"swirl", 1}, {"glyph", 4}, {"runecircle", 1}, {"flake", 4}, {"fog", 1}, {"veil", 1}, {"trail", 1}, {"lane", 1}, {"pool", 2},
          {"shield", 1}, {"arc", 1}}},
        {"animations/attack_fx.json", 16, 16,
         {{"stripes", 1}, {"digits", 11}, {"plate", 1}, {"chip", 3}, {"dent", 2}, {"bone", 2}, {"skull", 1}, {"rib", 1}, {"tentacle", 2},
          {"tentacle_tip", 1}}},
        {"animations/attack_fx32.json", 32, 32, {{"rock", 4}, {"rock_rune", 4}, {"missile", 4}, {"pebble", 4}}},
        {"animations/titan_press.json", 16, 22, {{"head_l", 1}, {"head_m", 1}, {"head_r", 1}, {"rod", 1}}},
        {"animations/quake_spike.json", 32, 64, {{"spike", 3}, {"spike_vein", 3}}},
        // The shots drawn by hand until 2.128, and the clips of 2.19 used at last.
        {"animations/projectiles.json", 16, 16, {{"feather", 4}, {"soul", 4}, {"bone", 4}, {"mine", 4}}},
        {"animations/eclipse_ring.json", 16, 16, {{"segment", 4}, {"edge", 4}}},
        {"animations/root_spike.json", 32, 64, {{"travel", 4}, {"erupt", 5}}},
        {"animations/thorn_wall.json", 32, 96, {{"rise", 5}, {"idle", 4}, {"wither", 5}}},
        {"animations/star_wall.json", 32, 96, {{"rise", 5}, {"idle", 4}, {"wither", 5}}},
        {"animations/void_well.json", 64, 64, {{"open", 5}, {"idle", 6}, {"close", 4}}},
        {"animations/shadow_mark.json", 32, 32, {{"appear", 4}, {"idle", 4}, {"strike", 4}}},
        {"animations/frost_floor.json", 16, 16, {{"form", 4}, {"idle", 6}, {"melt", 4}}},
    };
    for (const Want& w : wants) {
        auto j = FileUtil::loadJson(Paths::assetsDir() / w.sheet);
        CHECK(j.has_value());
        if (!j) continue;
        CHECK((*j)["frameWidth"].get<int>() == w.frameW);
        CHECK((*j)["frameHeight"].get<int>() == w.frameH);
        const std::string tex = (*j)["texture"].get<std::string>();
        CHECK(fs::exists(Paths::assetsDir() / tex));
        for (const auto& [name, count] : w.clips) {
            const bool has = (*j)["clips"].contains(name);
            if (!has) std::printf("  %s : pas de clip %s\n", w.sheet, name);
            CHECK(has);
            if (has) CHECK((*j)["clips"][name]["count"].get<int>() >= count);
        }
    }
}
