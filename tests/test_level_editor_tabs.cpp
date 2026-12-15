// The level editor as a small program (docs/EDITORS.md « Éditeur de niveaux »): several levels in tabs, each keeping its
// own level, history, selection and changes while another one is shown; a tab holding changes never replaced and never
// closed without a question; eight tabs at most; a player's level moved to the bin and back.

#include <filesystem>
#include <memory>

#include "editors/level_editor/LevelEditorScene.h"
#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "engine/core/Scene.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {

struct Blank : Scene {
    void render(float) override {}
};

std::string levelId(int i) { return "lvl_onglet_" + std::to_string(i); }

}  // namespace

TEST_CASE("level editor tabs: each level keeps its own state, a changed tab is never replaced nor closed unasked, eight at most, "
          "the bin gives levels back") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 1280;
    cfg.height = 720;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    {
        GameServices g(app);
        g.loadAll();
        app.pushScene(std::make_unique<Blank>());
        for (int i = 0; i < 10; ++i) {
            LevelData l = LevelData::makeEmpty(levelId(i), "Onglet " + std::to_string(i), "sylvanox");
            LevelObject o;
            o.id = "p";
            o.type = "solid";
            o.layer = "gameplay";
            o.rect = {96, 600, 64, 32};
            l.objects.push_back(o);
            CHECK(g.content.saveUserLevel(l));
        }
        g.content.reload();
        i18n::setLanguage(Language::French);

        LevelEditorScene scene(g, levelId(0));
        scene.onEnter();
        CHECK(scene.tabCount() == 1 && scene.shownLevel().id == levelId(0));
        // A tab holding no change: the next level opened takes its place.
        CHECK(scene.openTab(levelId(1), false));
        CHECK(scene.tabCount() == 1 && scene.shownLevel().id == levelId(1));
        // Changed: the next level opens in a tab of its own, the first one keeps its level, its selection, its change.
        scene.moveForTest({"p"}, {16, 0});
        CHECK(scene.shownDirty());
        CHECK(scene.openTab(levelId(2), false));
        CHECK(scene.tabCount() == 2 && scene.shownTab() == 1 && scene.shownLevel().id == levelId(2));
        CHECK(!scene.shownDirty() && scene.shownSelection().empty());
        scene.showTab(0);
        CHECK(scene.shownLevel().id == levelId(1) && scene.shownDirty());
        CHECK(scene.shownSelection() == std::set<std::string>{"p"});
        const LevelObject* p = scene.shownLevel().findObject("p");
        CHECK(p && p->rect.x == 112.0f);
        // Back on the other one: its own level, untouched.
        scene.showTab(1);
        p = scene.shownLevel().findObject("p");
        CHECK(scene.shownLevel().id == levelId(2) && p && p->rect.x == 96.0f);
        // A level already open: its tab is shown, no second one.
        CHECK(scene.openTab(levelId(1), true));
        CHECK(scene.tabCount() == 2 && scene.shownTab() == 0);
        // A level that cannot be read: nothing changes.
        CHECK(!scene.openTab("lvl_introuvable", true));
        CHECK(scene.tabCount() == 2 && scene.shownTab() == 0 && scene.shownLevel().id == levelId(1));
        // Closing a tab holding changes asks first (Enregistrer / Ne pas enregistrer / Annuler): still open.
        scene.closeTab(0);
        CHECK(scene.questionOpen() && scene.tabCount() == 2);
        // Eight tabs at most: the ninth is refused.
        for (int i = 3; i < 10; ++i) scene.openTab(levelId(i), true);
        CHECK(scene.tabCount() == 8);
        // A tab holding no change closes at once, the one beside it shown.
        scene.closeTab(7);
        CHECK(scene.tabCount() == 7 && scene.shownTab() == 6);

        // The bin: the file moved to levels/trash (its tab closed when open), the level gone from the lists; restored,
        // it is back. A name of the bin that is not one of its plain files is never used.
        const fs::path bin = Paths::userLevelsDir() / "trash";
        scene.trashForTest(levelId(3));
        CHECK(scene.tabCount() == 6);
        CHECK(g.content.level(levelId(3)) == nullptr);
        CHECK(fs::exists(bin / (levelId(3) + ".json")));
        scene.trashForTest(levelId(9));
        CHECK(g.content.level(levelId(9)) == nullptr && fs::exists(bin / (levelId(9) + ".json")));
        scene.restoreForTest(levelId(9) + ".json");
        CHECK(g.content.level(levelId(9)) != nullptr && !fs::exists(bin / (levelId(9) + ".json")));
        scene.restoreForTest("../" + levelId(1) + ".json");
        scene.restoreForTest("index.json");
        CHECK(fs::exists(bin / (levelId(3) + ".json")) && g.content.level(levelId(3)) == nullptr);
        scene.onExit();
    }
    app.shutdown();
}

TEST_CASE("level editor (2.162.1): an arena's waves read as the game reads them, and written back") {
    using W = std::vector<std::vector<std::string>>;
    CHECK(parseArenaWaves("") == W{});
    const W two{{"o1", "o2"}, {"o3"}};
    CHECK(parseArenaWaves(" o1, o2 ;; o3 ,\n") == two);
    CHECK(parseArenaWaves(";,;") == W{});
    const W gap{{"o1", "o2"}, {}, {"o3"}}, back{{"a"}, {"b", "c"}};
    CHECK(joinArenaWaves(gap) == "o1,o2;o3");
    CHECK(parseArenaWaves(joinArenaWaves(back)) == back);
}
