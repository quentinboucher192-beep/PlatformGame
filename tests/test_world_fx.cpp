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
#include "engine/rendering/HudArt.h"
#include "game/gameplay/WorldFx.h"
#include "ui/widgets/LineIcons.h"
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
            if (c == "drawGeometry(" && code.compare(at + c.size(), 7, "nullptr") != 0) continue;  // a textured mesh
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
    // The in-game bar is drawn with the pieces of ui/hud_parts.png (engine/rendering/HudArt.h); its status chips wait
    // for the icons of the « boss plus durs » work (poison, burn, slow, paralysis) to be converted with them.
    {"game/gameplay/Hud.cpp", "void Hud::drawStatus(", nullptr, nullptr, "les pastilles d'état du HUD (en cours de conversion)"},
    // 2.130: the liquids (LiquidBody, the damage zones and their variants, a guardian's tide of lava) are drawn
    // with textures too: nothing of theirs is set aside any more, they are checked like the rest of game/.
    {"game/gameplay/GameRenderer.cpp", "void GameRenderer::drawDebug(", nullptr, nullptr, "la vue de débogage (F3)"},
    // 2.193: the background has its own function (the pause map draws it apart from its kept picture).
    {"game/gameplay/GameRenderer.cpp", "void GameRenderer::renderBackground(", "// Background colour + parallax", "PERF_SCOPE",
     "la couleur de fond qui remplit l'écran"},
    {"game/gameplay/GameRenderer.cpp", "void GameRenderer::render(", "// Screen flash", "BlendMode::Additive);", "l'éclair qui remplit l'écran"},
    {"game/gameplay/entities/ZoneEntities.cpp", "void drawZone(", nullptr, nullptr, "le contour d'une zone dans l'éditeur (appelé sous ctx.editor)"},
    {"ui/screens/TutorialScenes.cpp", "void TutorialCardScene::drawPreview(", "r.fillRoundedRect({P.x + P.w * 0.68f", "nova_.draw(",
     "la plateforme dessinée de l'illustration d'une carte (interface)"},
    // Data drawn as it is: the hit parts' shapes (polygons read from assets/hitparts, their role's pattern) and the
    // transparency grid behind an asset's preview (an inspection guide).
    {"ui/widgets/HitPartsView.cpp", "void hatch(", nullptr, nullptr, "les hachures d'une partie touchable (donnée)"},
    {"ui/widgets/HitPartsView.cpp", "void drawPartPattern(", nullptr, nullptr, "le motif d'une partie touchable (donnée)"},
    {"ui/widgets/HitPartsView.cpp", "void drawPartOutline(", nullptr, nullptr, "le contour d'une partie touchable (donnée)"},
    {"ui/widgets/HitPartsView.cpp", "void drawPartSwatch(", nullptr, nullptr, "l'échantillon d'un rôle dans la légende (donnée)"},
    {"ui/widgets/HitPartsView.cpp", "void drawHitPieces(", nullptr, nullptr, "les polygones des parties touchables (donnée)"},
    {"ui/widgets/AssetPreview.cpp", "void checkerboard(", nullptr, nullptr, "le damier de transparence de l'aperçu (guide)"},
    {"ui/screens/ReplayGapView.cpp", "ChartOut drawChart(", nullptr, nullptr, "la courbe des écarts d'un replay (graphique de données)"},
    // The editors' guides in the world (validated by the player): the grid, the selection's frames, the measures, the
    // links between objects, the bounds of the level, the ranges of an enemy.
    {"editors/enemy_editor/EnemyEditorScene.cpp", "void EnemyEditorScene::drawArena(", nullptr, nullptr, "les portées et la boîte d'un ennemi (guides d'édition)"},
    {"editors/level_editor/LevelEditorLayout.cpp", "void LevelEditorScene::drawLinks(", nullptr, nullptr, "les cadres des objets liés (guides d'édition)"},
    {"editors/level_editor/LevelEditorLive.cpp", "void LevelEditorScene::drawLiveOverlay(", nullptr, nullptr, "la sélection d'un autre éditeur (guide d'édition)"},
    {"editors/level_editor/LevelEditorViewport.cpp", "void LevelEditorScene::drawOverlays(", nullptr, nullptr, "la grille, les sélections, les mesures et les limites (guides d'édition)"},
    {"editors/level_editor/LevelEditorWaves.cpp", "void LevelEditorScene::drawArenaWaveTags(", nullptr, nullptr, "le cadre des ennemis d'une vague (guide d'édition)"},
    {"ui/screens/EventAmbiance.cpp", "void EventAmbiance::render(", "if (veil_ > 0.0f)", ";", "le voile de l'éclipse qui remplit l'écran"},
};

/// What is checked besides every source of game/: the converted drawings of the interface's files.
const Part kChecked[] = {
    {"ui/screens/CosmeticFx.cpp"},  // the trails, the victories and the avatar frames (ui/hud_parts.png)
    {"ui/screens/TutorialScenes.cpp", "void drawBip("},
    {"ui/screens/TutorialScenes.cpp", "void drawSleepZ("},
    // The moving things of a card's illustration (its ground and its frame are the card's: interface).
    {"ui/screens/TutorialScenes.cpp", "void TutorialCardScene::drawPreview(", "switch (pv) {", "r.popClip();"},
    {"ui/screens/GameScene.cpp", "void GameScene::drawTutorialWorld("},
    {"ui/widgets/CompanionView.cpp"},  // 2.164: the companions, their eggs (companion_art.py)
    // The interface's widgets and the main menu, from ui/hud_parts.png and ui/line_icons.png (HudArt).
    {"ui/widgets/UIContext.cpp"},
    {"ui/widgets/LineIcons.cpp"},
    {"ui/widgets/CosmicStyle.cpp"},
    {"ui/widgets/CosmicStyle2.cpp"},
    {"ui/widgets/CosmicFrame.cpp"},
    {"ui/widgets/FpsPill.cpp"},
    {"ui/widgets/PowerLabels.cpp"},
    {"ui/widgets/FolderList.cpp"},
    {"ui/widgets/Glyphs.cpp"},
    {"ui/widgets/AsterionFigure.cpp"},
    {"ui/widgets/ExtremeFrame.cpp"},  // its flames (« flamme »), drips, embers, cracks and thorns
    {"ui/widgets/BossSheetWidgets.cpp"},
    {"ui/widgets/HeartSheetView.cpp"},
    {"ui/widgets/GigabossStatsView.cpp"},
    {"ui/widgets/CodeView.cpp"},
    {"ui/widgets/HitPartsView.cpp"},
    {"ui/widgets/AssetPreview.cpp"},
    // The player's screens (collection, challenges, statistics, pause, recaps, sheets, profile, gifts, menu...).
    {"ui/screens/CollectionScene.cpp"},
    {"ui/screens/ChallengeRewardsUi.cpp"},
    {"ui/screens/StatisticsLevels.cpp"},
    {"ui/screens/PauseMenu.cpp"},
    {"ui/screens/RaidRecapScene.cpp"},
    {"ui/screens/ReplayScene.cpp"},
    {"ui/screens/BossTrainingScene.cpp"},
    {"ui/screens/StatisticsScene.cpp"},
    {"ui/screens/OnlineRankingScene.cpp"},
    {"ui/screens/BossStoryScene.cpp"},
    {"ui/screens/RaidSheetsScene.cpp"},
    {"ui/screens/PlayerProfileScene.cpp"},
    {"ui/screens/ChallengesScene.cpp"},
    {"ui/screens/GiftsScene.cpp"},
    {"ui/screens/CoopLobbyScene.cpp"},
    {"ui/screens/MainMenuScene.cpp"},
    {"ui/screens/SocialScene.cpp"},
    {"ui/screens/GhostSetupScene.cpp"},
    {"ui/screens/TrainingMarksPanel.cpp"},
    {"ui/online/RaidHud.cpp"},
    // The other screens of the game and of the online play (all of ui/screens and ui/online but the administration,
    // the pause map and the tutorial's cards).
    {"ui/online/ClanWidgets.cpp"},
    {"ui/online/CommentsPanel.cpp"},
    {"ui/online/ContribBoard.cpp"},
    {"ui/online/ContribTable.cpp"},
    {"ui/online/GlobeRenderer.cpp"},
    {"ui/online/OnlineToasts.cpp"},
    {"ui/online/OnlineWidgets.cpp"},
    {"ui/online/RaidBotsUi.cpp"},
    {"ui/online/RaidChatUi.cpp"},
    {"ui/online/RaidMenu.cpp"},
    {"ui/online/RaidReviewsPanel.cpp"},
    {"ui/online/RaidTestGuests.cpp"},
    {"ui/online/RaidWidgets.cpp"},
    {"ui/online/RatingWidgets.cpp"},
    {"ui/screens/AchievementsScene.cpp"},
    {"ui/screens/AssetUpdateScene.cpp"},
    {"ui/screens/BossAttackPreview.cpp"},
    {"ui/screens/BossStatsScene.cpp"},
    {"ui/screens/ChainTrainingScene.cpp"},
    {"ui/screens/ChallengeUi.cpp"},
    {"ui/screens/ClanRaids.cpp"},
    {"ui/screens/ClanScene.cpp"},
    {"ui/screens/CommunityPublishScene.cpp"},
    {"ui/screens/CompanionScene.cpp"},
    {"ui/screens/ContentManagerScene.cpp"},
    {"ui/screens/CoopBoards.cpp"},
    {"ui/screens/CoopGameScene.cpp"},
    {"ui/screens/CoopLobbyParts.cpp"},
    {"ui/screens/CreatureArt.cpp"},
    {"ui/screens/DeviceLostUi.cpp"},
    {"ui/screens/DownedView.cpp"},
    {"ui/screens/DownloadedReplaysUi.cpp"},
    {"ui/screens/EggRevealScene.cpp"},
    {"ui/screens/EventAmbiance.cpp"},
    {"ui/screens/EventIntroScene.cpp"},
    {"ui/screens/FilmCatalog.cpp"},
    {"ui/screens/GameScene.cpp"},
    {"ui/screens/GhostOptionsScene.cpp"},
    {"ui/screens/GhostRun.cpp"},
    {"ui/screens/GiftArt.cpp"},
    {"ui/screens/HorlogerFigure.cpp"},
    {"ui/screens/HudEditorScene.cpp"},
    {"ui/screens/LevelPowerKeysScene.cpp"},
    {"ui/screens/LoadingScreen.cpp"},
    {"ui/screens/MenuBackground.cpp"},
    {"ui/screens/NotificationsScene.cpp"},
    {"ui/screens/OnlineAccountScene.cpp"},
    {"ui/screens/OnlineComputer.cpp"},
    {"ui/screens/OnlineLevelsScene.cpp"},
    {"ui/screens/OnlineMigration.cpp"},
    {"ui/screens/OnlineNav.cpp"},
    {"ui/screens/OnlineSettingsScene.cpp"},
    {"ui/screens/OnlineThreadScene.cpp"},
    {"ui/screens/OutremondeArmure.cpp"},
    {"ui/screens/OutremondeBase.cpp"},
    {"ui/screens/OutremondeCarte.cpp"},
    {"ui/screens/OutremondeCoffre.cpp"},
    {"ui/screens/OutremondeCompagnons.cpp"},
    {"ui/screens/OutremondeFormes.cpp"},
    {"ui/screens/OutremondeHud.cpp"},
    {"ui/screens/OutremondeNiche.cpp"},
    {"ui/screens/OutremondePouvoirs.cpp"},
    {"ui/screens/OutremondeScreens.cpp"},
    {"ui/screens/OutremondeVifHud.cpp"},
    {"ui/screens/PassageWaitView.cpp"},
    {"ui/screens/PauseScene.cpp"},
    {"ui/screens/PlanetMapScene.cpp"},
    {"ui/screens/PowerChoiceScene.cpp"},
    {"ui/screens/PowerGuideScene.cpp"},
    {"ui/screens/ProfileBadgesUi.cpp"},
    {"ui/screens/ProjectsScene.cpp"},
    {"ui/screens/RaceScene.cpp"},
    {"ui/screens/RaidBranchScene.cpp"},
    {"ui/screens/RaidContribScene.cpp"},
    {"ui/screens/RaidEndScene.cpp"},
    {"ui/screens/RaidEventScene.cpp"},
    {"ui/screens/RaidGameScene.cpp"},
    {"ui/screens/RaidResultsScene.cpp"},
    {"ui/screens/RaidRosterScene.cpp"},
    {"ui/screens/RaidSheetSketch.cpp"},
    {"ui/screens/RaidTestInviteScene.cpp"},
    {"ui/screens/RaidTitanScene.cpp"},
    {"ui/screens/RaidWorldScene.cpp"},
    {"ui/screens/ReplayCompareSetupScene.cpp"},
    {"ui/screens/ReplayDownloadUi.cpp"},
    {"ui/screens/ReplayGapView.cpp"},
    {"ui/screens/ResultsScene.cpp"},
    {"ui/screens/RewardsScene.cpp"},
    {"ui/screens/RoomSpectateScene.cpp"},
    {"ui/screens/SegmentsScene.cpp"},
    {"ui/screens/SettingsScene.cpp"},
    {"ui/screens/SobMontageScene.cpp"},
    {"ui/screens/SpectateScene.cpp"},
    {"ui/screens/StatisticsBoss.cpp"},
    {"ui/screens/TasHistoryScene.cpp"},
    {"ui/screens/TasSheetScene.cpp"},
    {"ui/screens/TasUi.cpp"},
    {"ui/screens/TrainingMarksScene.cpp"},
    {"ui/screens/TrainingSession.cpp"},
    {"ui/screens/TrainingStrip.cpp"},
    {"ui/screens/UnlockRevealScene.cpp"},
    {"ui/screens/YearReviewScene.cpp"},
    // The administration's screens (but its TAS curves: data) and the studio's (its drawing of an image's pixels,
    // StudioImage, is not the screen's).
    {"ui/screens/AdminAssets.cpp"},
    {"ui/screens/AdminBackups.cpp"},
    {"ui/screens/AdminCalendar.cpp"},
    {"ui/screens/AdminCampaign.cpp"},
    {"ui/screens/AdminClans.cpp"},
    {"ui/screens/AdminCreations.cpp"},
    {"ui/screens/AdminDashboard.cpp"},
    {"ui/screens/AdminEnemies.cpp"},
    {"ui/screens/AdminEnemiesDelete.cpp"},
    {"ui/screens/AdminEnemiesDialogs.cpp"},
    {"ui/screens/AdminGifts.cpp"},
    {"ui/screens/AdminModeration.cpp"},
    {"ui/screens/AdminNav.cpp"},
    {"ui/screens/AdminRaids.cpp"},
    {"ui/screens/AdminReports.cpp"},
    {"ui/screens/AdminReportsLive.cpp"},
    {"ui/screens/AdminScene.cpp"},
    {"ui/screens/AdminSiteLink.cpp"},
    {"ui/screens/AdminTas.cpp"},
    {"ui/screens/AdminTasAbout.cpp"},
    {"ui/screens/AdminTasBest.cpp"},
    {"ui/screens/AdminTasMap.cpp"},
    {"ui/screens/AdminTasMemory.cpp"},
    {"ui/screens/AdminTasMind.cpp"},
    {"ui/screens/AdminTasValue.cpp"},
    {"ui/screens/AdminTasWords.cpp"},
    {"ui/studio/Studio.cpp"},
    {"ui/studio/StudioCanvas.cpp"},
    {"ui/studio/StudioDoc.cpp"},
    {"ui/studio/StudioFrise.cpp"},
    {"ui/studio/StudioImport.cpp"},
    {"ui/studio/StudioSlicer.cpp"},
    // The editors' panels, menus and windows (their guides in the world are kept above).
    {"editors/enemy_editor/EnemyEditAccess.cpp"},
    {"editors/enemy_editor/EnemyEditorDev.cpp"},
    {"editors/enemy_editor/EnemyEditorFiles.cpp"},
    {"editors/enemy_editor/EnemyEditorMechanics.cpp"},
    {"editors/enemy_editor/EnemyEditorMenus.cpp"},
    {"editors/enemy_editor/EnemyEditorParts.cpp"},
    {"editors/enemy_editor/EnemyEditorProperties.cpp"},
    {"editors/enemy_editor/EnemyEditorPublish.cpp"},
    {"editors/enemy_editor/EnemyEditorScene.cpp"},
    {"editors/enemy_editor/EnemyEditorShots.cpp"},
    {"editors/level_editor/LevelEditorCampaign.cpp"},
    {"editors/level_editor/LevelEditorChat.cpp"},
    {"editors/level_editor/LevelEditorCycle.cpp"},
    {"editors/level_editor/LevelEditorDeleted.cpp"},
    {"editors/level_editor/LevelEditorDialogs.cpp"},
    {"editors/level_editor/LevelEditorFiles.cpp"},
    {"editors/level_editor/LevelEditorLayout.cpp"},
    {"editors/level_editor/LevelEditorLibInfo.cpp"},
    {"editors/level_editor/LevelEditorLive.cpp"},
    {"editors/level_editor/LevelEditorMenus.cpp"},
    {"editors/level_editor/LevelEditorObjectMenu.cpp"},
    {"editors/level_editor/LevelEditorPanels.cpp"},
    {"editors/level_editor/LevelEditorPowerKeys.cpp"},
    {"editors/level_editor/LevelEditorRetouche.cpp"},
    {"editors/level_editor/LevelEditorScene.cpp"},
    {"editors/level_editor/LevelEditorTools.cpp"},
    {"editors/level_editor/LevelEditorViewport.cpp"},
    {"editors/level_editor/LevelEditorWaves.cpp"},
    {"editors/level_editor/LevelEditorWorlds.cpp"},
    {"editors/shared/EditorExplorer.cpp"},
    {"editors/shared/EditorShell.cpp"},
    {"editors/shared/PropertyEditor.cpp"},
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

TEST_CASE("hud art: the sheet holds every piece of the interface it draws, it is its generator's output") {
    const auto j = FileUtil::loadJson(Paths::assetsDir() / "animations" / "hud_parts.json");
    CHECK(j.has_value());
    if (!j) return;
    const auto set = AnimationSet::fromJson(*j, "hud_parts");
    CHECK(set != nullptr);
    if (!set) return;
    CHECK((*j)["texture"].get<std::string>() == HudArt::texturePath());
    CHECK(fs::exists(Paths::assetsDir() / (*j)["texture"].get<std::string>()));
    int n = 0;
    const char* const* clips = hudArtClips(n);
    CHECK(n > 20);
    for (int i = 0; i < n; ++i) {
        // HudArt reads frame i at column i % 8, row i / 8 (the generator's order).
        const AnimationClip* c = set->clip(clips[i]);
        if (!c) std::printf("  hud_parts : clip « %s » absent\n", clips[i]);
        CHECK(c != nullptr);
        if (!c) continue;
        const Rect r = set->frameRect(*c, 0);
        CHECK(r.x == static_cast<float>(i % 8) * 64.0f);
        CHECK(r.y == static_cast<float>(i / 8) * 64.0f);
    }
    CHECK(set->clips.size() == static_cast<size_t>(n));  // and nothing more
    if (!fs::exists(Paths::installDir() / "tools" / "assetgen" / "hud_parts.py")) return;
    if (std::system("python3 -c \"import numpy, PIL\" > " COSMIC_WF_NULL " 2>&1") != 0) return;
    CHECK(std::system("python3 tools/assetgen/hud_parts.py --check > " COSMIC_WF_NULL " 2>&1") == 0);
}

TEST_CASE("line icons: the sheet holds one frame per icon, in the order of the ids, it is its generator's output") {
    namespace fs = std::filesystem;
    const fs::path png = Paths::assetsDir() / lineicon::sheetPath();
    CHECK(fs::exists(png));
    if (!fs::exists(png)) return;
    // PNG header: the width and height are big-endian at bytes 16 and 20.
    std::ifstream in(png, std::ios::binary);
    unsigned char h[24] = {};
    in.read(reinterpret_cast<char*>(h), 24);
    auto be = [&](int o) { return (h[o] << 24) | (h[o + 1] << 16) | (h[o + 2] << 8) | h[o + 3]; };
    CHECK(be(16) == 64 * static_cast<int>(lineicon::ids().size()));
    CHECK(be(20) == 64);
    const fs::path gen = Paths::installDir() / "tools" / "assetgen" / "line_icons.py";
    if (!fs::exists(gen)) return;
    std::ifstream g(gen);
    std::stringstream ss;
    ss << g.rdbuf();
    const std::string src = ss.str();
    const size_t start = src.find("IDS = [");
    CHECK(start != std::string::npos);
    size_t at = start;
    for (const std::string& id : lineicon::ids()) {
        const size_t f = src.find("\"" + id + "\"", at);
        CHECK(f != std::string::npos);
        if (f != std::string::npos) at = f;
    }
    if (std::system("python3 -c \"import numpy, PIL\" > " COSMIC_WF_NULL " 2>&1") != 0) return;
    CHECK(std::system("python3 tools/assetgen/line_icons.py --check > " COSMIC_WF_NULL " 2>&1") == 0);
}
