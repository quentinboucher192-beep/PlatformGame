// Lot D of the textures (docs/ASSET_SPEC.md § 18, game/gameplay/WorldFx.h): what the game world drew with plain shapes
// besides the bosses' attacks and the raids' marks — the revivals, the objects of the levels, the powers, the clockwork,
// the cosmetics' trails and victories, Bip and the tutorial's signs — is drawn with textures. No raw shape (rectangle,
// line, circle, triangle, arc, polygon) is left in the game's sources (game/) nor in the converted functions of the
// interface, except the explicit list below (each with its reason); every clip they draw exists in its sheet, and the
// sheets are the output of tools/assetgen/characters/world_fx.py.

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

#include "engine/animation/Animation.h"
#include "engine/core/FileUtil.h"
#include "engine/core/Paths.h"
#include "game/gameplay/WorldFx.h"
#include "tests/TestFramework.h"

using namespace cosmic;
namespace fs = std::filesystem;

#ifdef _WIN32
#define COSMIC_WF_NULL "NUL"
#else
#define COSMIC_WF_NULL "/dev/null"
#endif

namespace {

std::string readFile(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    std::string s = ss.str();
    // A Windows checkout has CRLF line ends; the searches below look for "\n" (as tests/test_liquid_body.cpp).
    s.erase(std::remove(s.begin(), s.end(), '\r'), s.end());
    return s;
}

/// The source without its comments nor the contents of its string literals (same length, blanked).
std::string codeOnly(const std::string& src) {
    std::string out = src;
    size_t i = 0;
    const size_t n = src.size();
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
        if (src[i] == '\'' && i + 2 < n && (src[i + 1] == '{' || src[i + 1] == '}') && src[i + 2] == '\'') {
            out[i + 1] = ' ';  // a brace as a character: not a block
            i += 3;
            continue;
        }
        ++i;
    }
    return out;
}

void blank(std::string& code, size_t a, size_t b) {
    for (size_t i = a; i < b && i < code.size(); ++i)
        if (code[i] != '\n') code[i] = ' ';
}

/// From an opening `open` ('(' or '{') at `at`, the position just after its closing match.
size_t closing(const std::string& code, size_t at, char open, char close) {
    int depth = 0;
    for (size_t i = at; i < code.size(); ++i) {
        if (code[i] == open) ++depth;
        if (code[i] == close && --depth == 0) return i + 1;
    }
    return code.size();
}

/// The level editor's outlines are no visual of the game: `if (ctx.editor…) …` (its block or its statement) and the rest of
/// the block after `if (!ctx.editor) return;` are blanked.
void blankEditor(std::string& code) {
    for (size_t at = code.find("if (ctx.editor"); at != std::string::npos; at = code.find("if (ctx.editor", at + 1)) {
        const size_t cond = code.find('(', at);
        size_t i = closing(code, cond, '(', ')');
        while (i < code.size() && (code[i] == ' ' || code[i] == '\n')) ++i;
        const size_t end = i < code.size() && code[i] == '{' ? closing(code, i, '{', '}') : code.find(';', i) + 1;
        blank(code, at, end);
    }
    const std::string ret = "if (!ctx.editor) return;";
    for (size_t at = code.find(ret); at != std::string::npos; at = code.find(ret, at + 1)) {
        int depth = 0;
        size_t i = at + ret.size();
        for (; i < code.size(); ++i) {
            if (code[i] == '{') ++depth;
            if (code[i] == '}' && depth-- == 0) break;
        }
        blank(code, at, i);
    }
}

/// The raw shapes of the Renderer: whatever is not a texture (drawWorldTexture, drawTexture, drawNineSlice) nor its
/// glow (drawWorldGlow, drawGlow).
const char* const kRaw[] = {"fillWorldRect(", "drawWorldRect(",     "drawWorldLine(", "drawWorldCircle(", "fillWorldCircle(",         "fillRect(",
                            "drawRect(",      "drawLine(",          "fillCircle(",    "drawCircle(",      "drawRing(",                "drawArc(",
                            "fillTriangle(",  "fillConvexPolygon(", "drawGeometry(",  "fillGradientV(",   "fillGradientH(",           "fillRoundedRect(",
                            "drawRoundedRect(", "fillRoundedRectGradient("};

/// Every raw shape called in `code` between `from` and `to`, as "file:line call".
std::vector<std::string> rawShapes(const std::string& name, const std::string& code, size_t from, size_t to) {
    std::vector<std::string> found;
    to = std::min(to, code.size());
    for (const char* call : kRaw) {
        const std::string c(call);
        for (size_t at = code.find(c, from); at != std::string::npos && at < to; at = code.find(c, at + 1)) {
            if (at == 0) continue;
            const char before = code[at - 1];
            if (before != '.' && before != '>') continue;  // a call on the renderer, not a longer name
            const int line = 1 + static_cast<int>(std::count(code.begin(), code.begin() + static_cast<std::ptrdiff_t>(at), '\n'));
            found.push_back(name + ":" + std::to_string(line) + " " + c);
        }
    }
    return found;
}

/// The bodies of the functions whose signature starts with `signature` (from it to its closing brace), in code without
/// comments.
std::vector<std::pair<size_t, size_t>> bodiesOf(const std::string& code, const std::string& signature) {
    std::vector<std::pair<size_t, size_t>> out;
    for (size_t a = code.find(signature); a != std::string::npos; a = code.find(signature, a + 1)) {
        const size_t open = code.find('{', a + signature.size());
        if (open == std::string::npos) break;
        out.push_back({a, closing(code, open, '{', '}')});
    }
    return out;
}

/// A part of a source: a whole file, or the functions starting with `signature`; `from`..`to` (texts of the source,
/// comments included) narrow it inside each (no `to`: to its end).
struct Part {
    const char* file;
    const char* signature = nullptr;
    const char* from = nullptr;
    const char* to = nullptr;
    const char* why = nullptr;  // for the parts left out: why they keep their shapes
};

std::vector<std::pair<size_t, size_t>> rangesOf(const std::string& src, const std::string& code, const Part& p) {
    std::vector<std::pair<size_t, size_t>> whole;
    if (p.signature) whole = bodiesOf(code, p.signature);
    else whole.push_back({0, code.size()});
    if (!p.from) return whole;
    std::vector<std::pair<size_t, size_t>> out;
    for (const auto& [a, b] : whole) {
        const size_t x = src.find(p.from, a);
        if (x == std::string::npos || x >= b) continue;
        const size_t y = p.to ? src.find(p.to, x + 1) : b;
        out.push_back({x, std::min(y == std::string::npos ? b : y, b)});
    }
    return out;
}

/// What keeps its shapes, and why (the interface, the editor's tools, the debug view, other works).
const Part kKept[] = {
    {"game/gameplay/Hud.cpp", nullptr, nullptr, nullptr, "le HUD : panneaux, jauges et icônes de l'interface"},
    {"game/gameplay/BossBadge.cpp", nullptr, nullptr, nullptr, "le badge des boss dans le HUD (interface)"},
    {"game/gameplay/HudTeam.cpp", "void Hud::drawTeamPanel(", nullptr, nullptr, "le panneau de l'équipe (interface)"},
    // 2.131: the arrow toward a soul out of view is textured (TeamArrows); only its name's pill keeps its shapes.
    {"game/gameplay/EnemyArrowsDraw.cpp", nullptr, nullptr, nullptr, "les flèches vers les ennemis (un autre travail)"},
    {"game/gameplay/TeamArrows.cpp", "void draw(", nullptr, nullptr,
     "la pastille du nom d'un coéquipier hors de l'écran (interface, travail des flèches)"},
    // 2.130: the liquids (LiquidBody, the damage zones and their variants, a guardian's tide of lava) are drawn
    // with textures too: nothing of theirs is set aside any more, they are checked like the rest of game/.
    {"game/gameplay/GameRenderer.cpp", "void GameRenderer::drawDebug(", nullptr, nullptr, "la vue de débogage (F3)"},
    // 2.193: the background has its own function (the pause map draws it apart from its kept picture).
    {"game/gameplay/GameRenderer.cpp", "void GameRenderer::renderBackground(", "// Background colour + parallax", "parallax_.update",
     "la couleur de fond qui remplit l'écran"},
    {"game/gameplay/GameRenderer.cpp", "void GameRenderer::render(", "// Screen flash", "BlendMode::Additive);", "l'éclair qui remplit l'écran"},
    {"game/gameplay/entities/ZoneEntities.cpp", "void drawZone(", nullptr, nullptr, "le contour d'une zone dans l'éditeur (appelé sous ctx.editor)"},
    // shortcut: the 2.176 mechanics are drawn in shapes until their sheets exist (tools/assetgen); convert them then.
    {"game/gameplay/entities/MechanicEntities.cpp", nullptr, nullptr, nullptr, "les mécaniques 2.176, en attendant leurs planches"},
    {"game/gameplay/entities/Mechanics3.cpp", nullptr, nullptr, nullptr, "les mécaniques 2.176, en attendant leurs planches"},
    {"game/gameplay/entities/Mechanics4.cpp", nullptr, nullptr, nullptr, "les mécaniques 2.176, en attendant leurs planches"},
    {"game/gameplay/entities/Mechanics5.cpp", nullptr, nullptr, nullptr, "les mécaniques 2.177, en attendant leurs planches"},
    {"game/gameplay/entities/Mechanics6.cpp", nullptr, nullptr, nullptr, "les mécaniques 2.179, en attendant leurs planches"},
    {"game/gameplay/entities/Mechanics7.cpp", nullptr, nullptr, nullptr, "gravité inversée et champ des mini-planètes : chevrons et anneau de lumière"},
    {"game/gameplay/entities/MechanicArt.cpp", "void fillMaterial(", nullptr, nullptr, "la teinte de la matière quand ses tuiles manquent"},
    {"game/gameplay/entities/InteractiveEntities.cpp", "void LeverEntity::render(", "// 2.176: its countdown", "ctx.lights.add({bar.x",
     "le compte à rebours du levier à chrono (une jauge)"},
    {"ui/screens/CosmeticFx.cpp", "void drawCustomFrame(", nullptr, nullptr, "les cadres d'avatar (interface)"},
    {"ui/screens/CosmeticFx.cpp", "void drawAvatarFrame(", nullptr, nullptr, "les cadres d'avatar (interface)"},
    {"ui/screens/TutorialScenes.cpp", "void TutorialCardScene::drawPreview(", "r.fillRoundedRect({P.x + P.w * 0.68f", "nova_.draw(",
     "la plateforme dessinée de l'illustration d'une carte (interface)"},
    // 2.195 (L'Antichambre): two cards show pieces of the interface itself — the rooms of the map as frames, the slots
    // of the « Sac » tab as that tab draws them. What moves in them (Nova, the objects) comes from the sheets.
    {"ui/screens/TutorialScenes.cpp", "void TutorialCardScene::drawPreview(", "const bool lit = x >= room.x;", "nova_.play(\"run\");",
     "les trois salles de la carte « Salles » : des cadres de carte (interface)"},
    {"ui/screens/TutorialScenes.cpp", "void TutorialCardScene::drawPreview(", "auto slot = [&](int i)", "const float cyc = std::fmod(t, 3.0f);",
     "les quatre cases de la carte « Sac » : les cases de l'onglet « Sac » (interface)"},
};

/// What is checked besides every source of game/: the converted drawings of the interface's files.
const Part kChecked[] = {
    {"ui/screens/CosmeticFx.cpp"},  // the trails and victories (the avatar frames are kept above)
    {"ui/screens/TutorialScenes.cpp", "void drawBip("},
    {"ui/screens/TutorialScenes.cpp", "void drawSleepZ("},
    // The moving things of a card's illustration (its ground and its frame are the card's: interface).
    {"ui/screens/TutorialScenes.cpp", "void TutorialCardScene::drawPreview(", "switch (pv) {", "r.popClip();"},
    {"ui/screens/GameScene.cpp", "void GameScene::drawTutorialWorld("},
    {"ui/widgets/CompanionView.cpp"},  // 2.164: the companions, their eggs (companion_art.py)
};

}  // namespace

TEST_CASE("world fx: no raw shape left in the world's drawings (lot D)") {
    const fs::path root = Paths::installDir();
    if (!fs::exists(root / "game" / "gameplay" / "WorldFx.cpp")) return;  // sources not here (installed game)
    std::vector<Part> parts;
    std::vector<std::string> names;  // keeps the paths of game/ alive for the parts
    {
        std::error_code ec;
        for (fs::recursive_directory_iterator it(root / "game", ec), end; !ec && it != end; it.increment(ec))
            if (it->is_regular_file() && it->path().extension() == ".cpp") names.push_back(fs::relative(it->path(), root).generic_string());
        std::sort(names.begin(), names.end());
    }
    CHECK(names.size() > 50);
    for (const std::string& n : names) parts.push_back({n.c_str()});
    for (const Part& p : kChecked) parts.push_back(p);

    std::map<std::string, std::pair<std::string, std::string>> files;  // file -> (source, code to check)
    std::vector<std::string> found;
    int keptUsed = 0;
    for (const Part& p : parts) {
        auto it = files.find(p.file);
        if (it == files.end()) {
            const std::string src = readFile(root / p.file);
            CHECK(!src.empty());
            std::string code = codeOnly(src);
            blankEditor(code);
            for (const Part& k : kKept) {
                if (std::string(k.file) != p.file) continue;
                const auto ranges = rangesOf(src, code, k);
                if (ranges.empty()) std::printf("  partie gardée introuvable : %s %s\n", k.file, k.signature ? k.signature : "");
                CHECK(!ranges.empty());
                for (const auto& [a, b] : ranges) blank(code, a, b);
                ++keptUsed;
            }
            it = files.emplace(p.file, std::make_pair(src, code)).first;
        }
        const auto& [src, code] = it->second;
        const auto ranges = rangesOf(src, code, p);
        if (ranges.empty()) std::printf("  partie introuvable : %s %s\n", p.file, p.signature ? p.signature : "");
        CHECK(!ranges.empty());
        for (const auto& [a, b] : ranges)
            for (const std::string& f : rawShapes(p.file, code, a, b)) found.push_back(f);
    }
    // Every kept part names a file that is checked (none is left over from a removed file).
    CHECK(keptUsed == static_cast<int>(sizeof(kKept) / sizeof(kKept[0])));
    std::sort(found.begin(), found.end());
    found.erase(std::unique(found.begin(), found.end()), found.end());
    for (const std::string& s : found) std::printf("  forme brute : %s\n", s.c_str());
    CHECK(found.empty());
}

TEST_CASE("world fx: the sheets hold every clip the game draws, they are their generator's output") {
    for (const auto& [sheet, clips] : worldFxClipsUsed()) {
        const auto j = FileUtil::loadJson(Paths::assetsDir() / sheet);
        CHECK(j.has_value());
        if (!j) continue;
        const auto set = AnimationSet::fromJson(*j, sheet);
        CHECK(set != nullptr);
        if (!set) continue;
        CHECK(fs::exists(Paths::assetsDir() / (*j)["texture"].get<std::string>()));
        for (const auto& [name, count] : clips) {
            const AnimationClip* c = set->clip(name);
            if (!c) std::printf("  %s : clip « %s » absent\n", sheet.c_str(), name.c_str());
            CHECK(c != nullptr);
            if (c) CHECK(c->frameCount() >= count);
        }
    }
    // The seal of a revival fills in 24 steps, as the raids' seals.
    {
        const auto j = FileUtil::loadJson(Paths::assetsDir() / "animations" / "revive_fx.json");
        CHECK(j.has_value());
        if (j) CHECK(AnimationSet::fromJson(*j, "revive_fx")->clip("fill")->frameCount() == 24);
    }
    // The cosmetics read the soft shape k at x = 64 k of one row, and the ring k at x = 128 k of another
    // (ui/screens/CosmeticFx.cpp, SoftShape and kRingRatios).
    const auto rowOrder = [](const char* sheet, const std::vector<std::string>& order, float frame) {
        const auto j = FileUtil::loadJson(Paths::assetsDir() / "animations" / sheet);
        CHECK(j.has_value());
        const auto set = j ? AnimationSet::fromJson(*j, sheet) : nullptr;
        CHECK(set != nullptr);
        for (size_t k = 0; set && k < order.size(); ++k) {
            const AnimationClip* c = set->clip(order[k]);
            CHECK(c != nullptr);
            if (!c) continue;
            const Rect r = set->frameRect(*c, 0);
            CHECK(r.x == frame * static_cast<float>(k));
            CHECK(r.y == 0.0f);
            CHECK(r.w == frame);
        }
    };
    rowOrder("cosmetic_soft.json", {"dot", "line", "star"}, 64.0f);
    rowOrder("cosmetic_rings_soft.json", {"ring_0", "ring_1", "ring_2", "ring_3", "ring_4", "ring_5"}, 128.0f);
    if (!fs::exists(Paths::installDir() / "tools" / "assetgen" / "characters" / "world_fx.py")) return;
    if (std::system("python3 -c \"import numpy, PIL\" > " COSMIC_WF_NULL " 2>&1") != 0) {
        std::printf("  (python3 + numpy + Pillow absents : vérification du générateur du lot D sautée)\n");
        return;
    }
    CHECK(std::system("python3 tools/assetgen/characters/world_fx.py --check > " COSMIC_WF_NULL " 2>&1") == 0);
}
