// The level editor opened for the first time (docs/EDITORS.md « Éditeur de niveaux »): what stopped a beginner. A level
// without a name never takes the id of one that exists; « Nouveau niveau » creates with Entrée, under a free id, and
// says in the dialog why it did not; a gamepad leaves a text field with A or B; an item of the library is placed without
// the mouse; the library's search reads every category; Échap gives up a link's choice or a gesture alone; Ctrl+Z with
// nothing to undo changes nothing; Ctrl+D keeps the clipboard; Alt + arrows moves the selection, not the view.

#include <memory>
#include <set>

#include <SDL3/SDL.h>

#include "editors/level_editor/LevelEditorScene.h"
#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "engine/core/Scene.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "game/levels/ObjectTypes.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {

struct Blank : Scene {
    void render(float) override {}
};

void key(SDL_Scancode sc, SDL_Keycode k) {
    SDL_Event down{};
    down.type = SDL_EVENT_KEY_DOWN;
    down.key.scancode = sc;
    down.key.key = k;
    down.key.down = true;
    SDL_PushEvent(&down);
    SDL_Event up = down;
    up.type = SDL_EVENT_KEY_UP;
    up.key.down = false;
    SDL_PushEvent(&up);
}

void pad(SDL_GamepadButton b) {
    SDL_Event down{};
    down.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    down.gbutton.button = static_cast<Uint8>(b);
    down.gbutton.down = true;
    SDL_PushEvent(&down);
    SDL_Event up = down;
    up.type = SDL_EVENT_GAMEPAD_BUTTON_UP;
    up.gbutton.down = false;
    SDL_PushEvent(&up);
}

void motion(Vec2 at, bool held) {
    SDL_Event e{};
    e.type = SDL_EVENT_MOUSE_MOTION;
    e.motion.x = at.x;
    e.motion.y = at.y;
    e.motion.xrel = 2;
    e.motion.state = held ? SDL_BUTTON_LMASK : 0;
    SDL_PushEvent(&e);
}

void button(Vec2 at, bool down) {
    SDL_Event e{};
    e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    e.button.button = SDL_BUTTON_LEFT;
    e.button.down = down;
    e.button.x = at.x;
    e.button.y = at.y;
    SDL_PushEvent(&e);
}

LevelObject object(const std::string& id, const std::string& type, Rect r) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = "gameplay";
    o.rect = r;
    return o;
}

int count(const LevelData& l, const std::string& type) {
    int n = 0;
    for (const LevelObject& o : l.objects) n += o.type == type;
    return n;
}

bool has(const std::vector<std::string>& rows, const std::string& start) {
    for (const std::string& r : rows)
        if (r.rfind(start, 0) == 0) return true;
    return false;
}

void firstUse(int width, int height, Language lang) {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = width;
    cfg.height = height;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    {
        GameServices g(app);
        g.loadAll();
        i18n::setLanguage(lang);
        // The player already has a level saved as « nouveau_niveau » (an editor opened without a level, saved once).
        LevelData first = LevelData::makeEmpty("nouveau_niveau", "Nouveau niveau", "sylvanox");
        first.objects.push_back(object("marque", "bomb", {400, 700, 32, 32}));
        CHECK(g.content.saveUserLevel(first));
        LevelData work = LevelData::makeEmpty("lvl_premier", "Premier", "sylvanox");
        work.objects.push_back(object("a", "bomb", {300, 700, 32, 32}));
        work.objects.push_back(object("b", "crate", {500, 700, 32, 32}));
        CHECK(g.content.saveUserLevel(work));
        g.content.reload();

        app.pushScene(std::make_unique<Blank>());
        app.pushScene(std::make_unique<LevelEditorScene>(g, ""));
        app.runFrames(1);
        auto* scene = dynamic_cast<LevelEditorScene*>(app.topScene());
        CHECK(scene != nullptr);
        if (scene) {
            app.runFrames(3);
            const auto level = [&]() -> const LevelData& { return scene->shownLevel(); };
            const auto obj = [&](const std::string& id) { return scene->shownLevel().findObject(id); };

            // ---- The editor opened without a level: an empty one under a FREE id; saving it leaves the other alone.
            const std::string untitled = level().id;
            CHECK(untitled != "nouveau_niveau" && untitled.rfind("nouveau_niveau", 0) == 0);
            key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);  // the explorer's filter, typed in at first
            app.runFrames(2);
            SDL_SetModState(SDL_KMOD_LCTRL);
            key(SDL_SCANCODE_S, SDLK_S);
            app.runFrames(2);
            SDL_SetModState(SDL_KMOD_NONE);
            g.content.reload();
            auto kept = g.content.loadLevel("nouveau_niveau");
            CHECK(kept && kept->findObject("marque") != nullptr);
            CHECK(g.content.level(untitled) != nullptr);

            // ---- « Nouveau niveau »: an id made from the name is made free; one typed and taken is refused and said in
            // the dialog; no name at all still creates.
            const std::string name = "Mon niveau " + std::to_string(width), slug = "mon_niveau_" + std::to_string(width);
            CHECK(scene->createForTest("", name) && level().id == slug);
            CHECK(scene->createForTest("", name) && level().id == slug + "_2" && level().name == name);
            const int tabs = scene->tabCount();
            CHECK(!scene->createForTest(slug, "Autre") && !scene->newErrorForTest().empty());
            CHECK(scene->tabCount() == tabs && level().id == slug + "_2");
            CHECK(scene->createForTest("", "") && level().id.rfind("nouveau_niveau", 0) == 0 && level().id != "nouveau_niveau" &&
                  level().id != untitled);
            // Ctrl+N then Entrée: created (the name field is typed in at once, Entrée is « Créer »).
            const std::string before = level().id;
            SDL_SetModState(SDL_KMOD_LCTRL);
            key(SDL_SCANCODE_N, SDLK_N);
            app.runFrames(2);
            SDL_SetModState(SDL_KMOD_NONE);
            CHECK(scene->newDialogOpen() && g.ui.editingText());
            app.runFrames(1);
            key(SDL_SCANCODE_RETURN, SDLK_RETURN);
            app.runFrames(3);
            CHECK(!scene->newDialogOpen() && level().id != before && g.content.level(level().id) != nullptr);
            // Échap while a field of the dialog is typed in ends the typing, the dialog stays; Échap again closes it.
            SDL_SetModState(SDL_KMOD_LCTRL);
            key(SDL_SCANCODE_N, SDLK_N);
            app.runFrames(2);
            SDL_SetModState(SDL_KMOD_NONE);
            key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
            app.runFrames(2);
            CHECK(scene->newDialogOpen() && !g.ui.editingText());
            key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
            app.runFrames(2);
            CHECK(!scene->newDialogOpen());

            // ---- The working level.
            CHECK(scene->openTab("lvl_premier", false));
            app.runFrames(3);
            // Ctrl+Z with nothing to undo: nothing changes, the level is not « modified ».
            SDL_SetModState(SDL_KMOD_LCTRL);
            key(SDL_SCANCODE_Z, SDLK_Z);
            app.runFrames(2);
            SDL_SetModState(SDL_KMOD_NONE);
            CHECK(!scene->shownDirty());

            // ---- The library's search reads every category: « checkpoint » typed over « Plateformes » (0) finds it, and
            // an enemy too; without a search, the category alone.
            scene->searchLibraryForTest("", 0);
            app.runFrames(2);
            CHECK(!has(scene->libraryRowsForTest(), "p:checkpoint:") && !scene->libraryRowsForTest().empty());
            scene->searchLibraryForTest("checkpoint", 0);
            app.runFrames(2);
            CHECK(has(scene->libraryRowsForTest(), "p:checkpoint:"));
            const auto enemies = g.content.enemies();
            if (!enemies.empty()) {
                scene->searchLibraryForTest(enemies.front()->id, 0);
                app.runFrames(2);
                CHECK(has(scene->libraryRowsForTest(), "e:" + enemies.front()->id));
            }

            // ---- Without the mouse: Entrée on a row of the library places the item at the centre of the view, selected.
            scene->searchLibraryForTest("checkpoint", 0);
            app.runFrames(2);
            int palette = -1;
            const auto& pal = ObjectTypes::palette();
            for (size_t i = 0; i < pal.size() && palette < 0; ++i)
                if (pal[i].type == "checkpoint") palette = static_cast<int>(i);
            CHECK(palette >= 0);
            const int checkpoints = count(level(), "checkpoint");
            // (Espace on that row places nothing: it is the key that pans the view, and a row clicked keeps the focus.)
            g.ui.setFocus("right/p" + std::to_string(palette));
            app.runFrames(1);
            key(SDL_SCANCODE_SPACE, SDLK_SPACE);
            app.runFrames(3);
            CHECK(count(level(), "checkpoint") == checkpoints && scene->placingForTest());
            g.ui.setFocus("right/p" + std::to_string(palette));
            app.runFrames(1);
            key(SDL_SCANCODE_RETURN, SDLK_RETURN);
            app.runFrames(3);
            CHECK(count(level(), "checkpoint") == checkpoints + 1 && scene->shownSelection().size() == 1);
            if (const LevelObject* c = scene->shownSelection().empty() ? nullptr : obj(*scene->shownSelection().begin())) {
                const Vec2 centre = scene->viewCentreForTest();
                CHECK(c->type == "checkpoint" && std::abs(c->rect.center().x - centre.x) <= 16.0f && std::abs(c->rect.center().y - centre.y) <= 16.0f);
            }
            CHECK(scene->shownDirty());
            // A type traced with the mouse (the ground) is placed too, at its default size.
            const int solids = count(level(), "solid");
            scene->placeForTest("solid");
            CHECK(count(level(), "solid") == solids + 1);

            // ---- A gamepad in a text field: A enters it, B leaves it — and does nothing else (the selection stays, no
            // menu opens); B again deselects; B with nothing left opens « Fichier » (the way out of the editor).
            scene->searchLibraryForTest("", 0);
            scene->selectForTest("a");
            app.runFrames(2);
            g.ui.setFocus("right/search");
            pad(SDL_GAMEPAD_BUTTON_SOUTH);
            app.runFrames(3);
            CHECK(g.ui.editingText());
            pad(SDL_GAMEPAD_BUTTON_EAST);
            app.runFrames(3);
            CHECK(!g.ui.editingText() && scene->shownSelection().count("a") == 1 && !scene->menuOpenForTest());
            pad(SDL_GAMEPAD_BUTTON_EAST);
            app.runFrames(3);
            CHECK(scene->shownSelection().empty() && !scene->menuOpenForTest());
            pad(SDL_GAMEPAD_BUTTON_EAST);
            app.runFrames(3);
            CHECK(scene->menuOpenForTest());
            pad(SDL_GAMEPAD_BUTTON_EAST);
            app.runFrames(3);
            CHECK(!scene->menuOpenForTest());

            // ---- A link being chosen: Échap gives it up alone, the object stays selected.
            scene->selectForTest("a");
            scene->pickForTest("targets");
            app.runFrames(2);
            key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
            app.runFrames(2);
            CHECK(!scene->pickingForTest() && scene->shownSelection().count("a") == 1);

            // ---- Ctrl+C then Ctrl+D of another object: the copy made by Ctrl+D is beside it, the clipboard still holds
            // the first (Ctrl+V pastes a bomb, not a crate).
            g.ui.clearFocus();
            scene->selectForTest("a");
            app.runFrames(2);
            SDL_SetModState(SDL_KMOD_LCTRL);
            key(SDL_SCANCODE_C, SDLK_C);
            app.runFrames(2);
            scene->selectForTest("b");
            app.runFrames(2);
            const int crates = count(level(), "crate"), bombs = count(level(), "bomb");
            key(SDL_SCANCODE_D, SDLK_D);
            app.runFrames(2);
            CHECK(count(level(), "crate") == crates + 1 && count(level(), "bomb") == bombs);
            if (const LevelObject* c = scene->shownSelection().size() == 1 ? obj(*scene->shownSelection().begin()) : nullptr)
                CHECK(c->type == "crate" && c->rect.x == 532.0f && c->rect.y == 700.0f);  // one width further (32 px), in sight
            key(SDL_SCANCODE_V, SDLK_V);
            app.runFrames(2);
            SDL_SetModState(SDL_KMOD_NONE);
            CHECK(count(level(), "bomb") == bombs + 1 && count(level(), "crate") == crates + 1);

            // ---- Alt + arrow: the selection moves by a step of the grid, the view does not.
            scene->selectForTest("a");
            app.runFrames(2);
            const Vec2 centre = scene->viewCentreForTest();
            SDL_SetModState(SDL_KMOD_LALT);
            key(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
            app.runFrames(2);
            SDL_SetModState(SDL_KMOD_NONE);
            CHECK(obj("a") && obj("a")->rect.x > 300.0f && obj("a")->rect.x <= 332.0f);
            CHECK(scene->viewCentreForTest().x == centre.x && scene->viewCentreForTest().y == centre.y);

            // ---- A move under way given up with Échap: the object back where it was, nothing written in the history.
            scene->selectForTest("b");
            app.runFrames(2);
            const float bx = obj("b")->rect.x;
            const size_t steps = scene->historySizeForTest();
            const Vec2 from = scene->screenOfForTest(obj("b")->rect.center()), to = from + Vec2{120, 0};
            motion(from, false);
            app.runFrames(1);
            button(from, true);
            app.runFrames(1);
            motion(to, true);
            app.runFrames(2);
            CHECK(obj("b") && obj("b")->rect.x != bx);
            key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
            app.runFrames(2);
            CHECK(obj("b") && obj("b")->rect.x == bx);
            button(to, false);
            app.runFrames(2);
            CHECK(obj("b") && obj("b")->rect.x == bx && scene->shownSelection().count("b") == 1);
            CHECK(scene->historySizeForTest() == steps);

            // ---- A click that does not move: the object is selected, not moved — even with an edge 3 px from a neighbour's,
            // where the alignment guides would stick it (it was moved, and the level marked as changed).
            scene->moveForTest({"a"}, {obj("b")->rect.x + 3.0f - obj("a")->rect.x, obj("b")->rect.y - 200.0f - obj("a")->rect.y});  // alone up there
            scene->selectForTest("a");
            app.runFrames(2);
            const float ax = obj("a")->rect.x;
            const size_t stepsBefore = scene->historySizeForTest();
            const Vec2 on = scene->screenOfForTest(obj("a")->rect.center());
            motion(on, false);
            app.runFrames(1);
            button(on, true);
            app.runFrames(3);
            button(on, false);
            app.runFrames(2);
            CHECK(obj("a") && obj("a")->rect.x == ax && scene->historySizeForTest() == stepsBefore && scene->shownSelection().count("a") == 1);

            // ---- Ctrl+V with the mouse over the view pastes under it, even after a key (Échap) was the last thing used.
            scene->selectForTest("a");
            app.runFrames(2);
            SDL_SetModState(SDL_KMOD_LCTRL);
            key(SDL_SCANCODE_C, SDLK_C);
            app.runFrames(2);
            SDL_SetModState(SDL_KMOD_NONE);
            const Vec2 middle = scene->viewCentreForTest();
            const Vec2 under = scene->screenOfForTest(middle + Vec2{96, 0});
            CHECK(scene->viewportForTest().contains(under));
            motion(under, false);
            app.runFrames(2);
            key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
            app.runFrames(2);
            SDL_SetModState(SDL_KMOD_LCTRL);
            key(SDL_SCANCODE_V, SDLK_V);
            app.runFrames(2);
            SDL_SetModState(SDL_KMOD_NONE);
            if (const LevelObject* c = scene->shownSelection().size() == 1 ? obj(*scene->shownSelection().begin()) : nullptr)
                CHECK(c->rect.center().x > middle.x + 48.0f);
            else
                CHECK(false);

            // ---- « Placez Nova » (Tester d'ici) keeps Échap for itself, not the other keys: Ctrl+S still saves.
            CHECK(scene->shownDirty());
            scene->novaForTest();
            app.runFrames(1);
            SDL_SetModState(SDL_KMOD_LCTRL);
            key(SDL_SCANCODE_S, SDLK_S);
            app.runFrames(2);
            SDL_SetModState(SDL_KMOD_NONE);
            CHECK(!scene->shownDirty());
            key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
            app.runFrames(2);

            // ---- Entrée on « Nouveau niveau » (the explorer's button) opens the dialog; it creates nothing by itself.
            {
                const int tabs = scene->tabCount();
                const std::string shown = level().id;
                g.ui.setFocus("files/newlevel");
                app.runFrames(1);
                key(SDL_SCANCODE_RETURN, SDLK_RETURN);
                app.runFrames(3);
                CHECK(scene->newDialogOpen() && scene->tabCount() == tabs && level().id == shown);
                key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
                app.runFrames(2);
                CHECK(!scene->newDialogOpen());
            }

            // ---- A long name used twice: the number survives the cut of the file name at 48 bytes — two ids, two files
            // (the second level was written over the first one's file).
            {
                const std::string longName = "La grande traversee des cavernes englouties de Pyralis " + std::to_string(width);
                CHECK(scene->createForTest("", longName));
                const std::string one = level().id;
                CHECK(scene->createForTest("", longName));
                const std::string two = level().id;
                CHECK(one != two && FileUtil::slugify(one) == one && FileUtil::slugify(two) == two && two.size() <= 48);
                CHECK(FileUtil::exists(Paths::userLevelsDir() / (one + ".json")) && FileUtil::exists(Paths::userLevelsDir() / (two + ".json")));
                CHECK(g.content.level(one) != nullptr && g.content.level(two) != nullptr);
            }

            // ---- A name that Windows keeps for itself (« Con », « Nul »…): the level gets a file it can have.
            while (scene->tabCount() > 2) scene->closeNowForTest(scene->tabCount() - 1);
            CHECK(scene->createForTest("", "Con") && level().id.rfind("con_", 0) == 0 && level().name == "Con");  // (« con_2 », or the next one free)
            CHECK(!scene->createForTest("nul", "Autre") && scene->newErrorForTest().rfind("Windows", 0) == 0);  // (its own reason)

            // ---- The last tab closed: an untitled level in its place; closed again, the same id (the tab being closed
            // no longer holds it: « Nouveau niveau 2 » did not become « 3 », then « 2 » again).
            while (scene->tabCount() > 1) scene->closeNowForTest(scene->tabCount() - 1);
            scene->closeNowForTest(0);
            app.runFrames(2);
            const std::string lastId = level().id;
            CHECK(lastId.rfind("nouveau_niveau", 0) == 0 && scene->tabCount() == 1);
            scene->closeNowForTest(0);
            app.runFrames(2);
            CHECK(level().id == lastId);

            // ---- The arrows go where the keyboard is: the view while the mouse is over it (no button takes them);
            // a button reached with the keyboard keeps them (the view stays still); Échap hands them back to the view.
            // (A key held is read from the system, which no test can press: the view says whether it listens.)
            const auto right = [&] {
                key(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
                app.runFrames(2);
                return scene->viewPansForTest();
            };
            key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);  // (whatever was selected or being placed is given up first)
            app.runFrames(2);
            key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
            app.runFrames(2);
            motion(scene->viewportForTest().center(), false);
            app.runFrames(2);
            CHECK(scene->viewKeysForTest() && !g.ui.hasFocus());
            CHECK(right());
            CHECK(!g.ui.hasFocus());
            // A shortcut whose key is also an arrow of the menus takes no button either (Alt + arrow, Ctrl+S).
            SDL_SetModState(SDL_KMOD_LALT);
            key(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
            app.runFrames(2);
            CHECK(!g.ui.hasFocus());
            SDL_SetModState(SDL_KMOD_LCTRL);
            key(SDL_SCANCODE_S, SDLK_S);
            app.runFrames(2);
            SDL_SetModState(SDL_KMOD_NONE);
            CHECK(!g.ui.hasFocus() && scene->viewKeysForTest());
            // The gamepad's cross goes to the panels (its right stick moves the view).
            pad(SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
            app.runFrames(2);
            CHECK(!scene->viewKeysForTest() && g.ui.hasFocus());
            CHECK(!right());
            CHECK(g.ui.hasFocus());
            key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);  // a button reached with the keys: Échap hands the arrows to the view
            app.runFrames(2);
            CHECK(scene->viewKeysForTest() && !g.ui.hasFocus());
            CHECK(right());
            key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);  // nothing left to give up: the arrows go to the panels
            app.runFrames(2);
            CHECK(!scene->viewKeysForTest());
            right();  // the first press takes a button
            CHECK(g.ui.hasFocus());
            CHECK(!right());
            CHECK(g.ui.hasFocus());

            // ---- « Depuis la vue… » without the mouse, a button focused: the arrows move the view (Nova is at its
            // centre), no button takes them; the status bar says the keys as long as she is to be placed.
            scene->novaForTest();
            app.runFrames(2);
            CHECK(right());
            CHECK(right());
            CHECK(!g.ui.hasFocus());
            CHECK(scene->statusHelpForTest().rfind("Clic, Entrée ou A : tester d'ici", 0) == 0);
            // Espace does not start the test (Espace + drag moves the view): she is still to be placed.
            const size_t scenes = app.sceneCount();
            key(SDL_SCANCODE_SPACE, SDLK_SPACE);
            app.runFrames(2);
            CHECK(scene->novaPlacingForTest() && app.sceneCount() == scenes);
            CHECK(scene->statusHelpForTest().rfind("Clic, Entrée ou A : tester d'ici", 0) == 0);
            key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
            app.runFrames(2);
            // (The test given up: the keys are back where they were — the panels —, not left stuck to the view.)
            CHECK(scene->statusHelpForTest().rfind("Clic, Entrée ou A", 0) != 0 && !scene->viewKeysForTest());
            // Entrée with a button focused: the test starts (or says what it lacks) and Nova is no longer to be placed.
            right();
            right();
            CHECK(g.ui.hasFocus());
            scene->novaForTest();
            app.runFrames(2);
            key(SDL_SCANCODE_RETURN, SDLK_RETURN);
            app.runFrames(2);
            CHECK(!scene->novaPlacingForTest());
            CHECK(app.sceneCount() == scenes + 1 || scene->messageForTest() == "Placez d'abord un départ du joueur");
            if (app.sceneCount() > scenes) {
                app.popScene();
                app.runFrames(2);
            }
            // A link being chosen while the view has the keys: the arrows reach its row in Structure all the same.
            motion(scene->viewportForTest().center(), false);
            app.runFrames(2);
            CHECK(scene->viewKeysForTest() && !g.ui.hasFocus());
            scene->pickForTest("a.target");
            app.runFrames(2);
            CHECK(scene->statusHelpForTest().rfind("Clic, ou sa ligne dans Structure", 0) == 0);
            // The mouse over the view: an arrow still moves it (the target may be out of sight), no button takes it.
            CHECK(right());
            CHECK(right());
            CHECK(!g.ui.hasFocus() && scene->pickingForTest());
            // The mouse out of the view: the arrows go to the panels (the row in Structure).
            motion(Vec2{scene->viewportForTest().x + 4.0f, 1.0f}, false);
            app.runFrames(2);
            right();
            right();
            CHECK(g.ui.hasFocus() && scene->pickingForTest());
            key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
            app.runFrames(2);
            CHECK(!scene->pickingForTest());
            key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);  // (the button reached with the keys given up: the view has them)
            app.runFrames(2);
            CHECK(scene->viewKeysForTest() && !g.ui.hasFocus());
            CHECK(scene->statusHelpForTest().rfind("Les flèches déplacent la vue", 0) == 0);  // the status bar says so

            // ---- A level just created (the explorer may hold the keyboard on its row): Échap hands the arrows to the view.
            key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
            app.runFrames(2);
            CHECK(!scene->viewKeysForTest());
            CHECK(scene->createForTest("", "Au clavier"));
            app.runFrames(2);
            key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
            app.runFrames(2);
            CHECK(scene->viewKeysForTest() && !g.ui.hasFocus());
            CHECK(right());

            // ---- A button reached with the keys, an object selected: the first Échap hands the arrows to the view (the
            // selection stays), the second one deselects.
            key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
            app.runFrames(2);
            CHECK(!scene->viewKeysForTest());
            scene->placeForTest("solid");
            app.runFrames(2);
            right();  // (the panels changed with the object placed: a button is reached again)
            right();
            CHECK(scene->shownSelection().size() == 1 && g.ui.hasFocus());
            key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
            app.runFrames(2);
            CHECK(scene->shownSelection().size() == 1 && !g.ui.hasFocus() && scene->viewKeysForTest());
            CHECK(scene->messageForTest() == "Les flèches déplacent la vue · Échap : désélectionner");  // what the next one does
            key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
            app.runFrames(2);
            CHECK(scene->shownSelection().empty());

            // ---- The explorer holds the keyboard (Ctrl+O, its filter): the mouse passing over the view does not take
            // it (Suppr and F2 stay the explorer's); a click in the view does.
            SDL_SetModState(SDL_KMOD_LCTRL);
            key(SDL_SCANCODE_O, SDLK_O);
            app.runFrames(2);
            SDL_SetModState(SDL_KMOD_NONE);
            key(SDL_SCANCODE_RETURN, SDLK_RETURN);  // the filter no longer typed in, the focus still in the explorer
            app.runFrames(2);
            CHECK(scene->explorerKeysForTest());
            const Vec2 over = scene->viewportForTest().center() + Vec2{40, 40};
            motion(over, false);
            app.runFrames(2);
            CHECK(scene->explorerKeysForTest() && g.ui.hasFocus());
            key(SDL_SCANCODE_S, SDLK_S);  // (the letters are the view's alone: the explorer keeps its row and the keyboard)
            app.runFrames(2);
            CHECK(scene->viewPansForTest() && scene->explorerKeysForTest() && g.ui.hasFocus());
            key(SDL_SCANCODE_D, SDLK_D);  // ZQSD still move the view while the explorer holds the arrows
            app.runFrames(2);
            CHECK(scene->viewPansForTest());
            button(over, true);
            app.runFrames(1);
            button(over, false);
            app.runFrames(2);
            CHECK(!scene->explorerKeysForTest() && scene->viewKeysForTest());  // (a click without a move gives the view the keys)
        }
        app.popScene();
    }
    i18n::setLanguage(Language::French);  // the next tests of the process read French
    SDL_SetModState(SDL_KMOD_NONE);
    app.shutdown();
}

}  // namespace

TEST_CASE("level editor, first use (1280 × 720, French): a free id, « Nouveau niveau », the gamepad, placing without the mouse, the search") {
    firstUse(1280, 720, Language::French);
}

TEST_CASE("level editor, first use (960 × 540, English): the same") { firstUse(960, 540, Language::English); }

// The file of a level is slugify(id), cut at 48 bytes: the number that makes a long name free must stay inside them, or
// the second level is written over the first. And an id whose autosave was left behind (an untitled level left without
// saving) is not handed out again: creating saves at once, which would remove that autosave.
TEST_CASE("level editor, new level: a long name used twice keeps both files, an autosave left behind is not taken") {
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
        i18n::setLanguage(Language::French);
        app.pushScene(std::make_unique<Blank>());
        app.pushScene(std::make_unique<LevelEditorScene>(g, ""));
        app.runFrames(4);
        auto* scene = dynamic_cast<LevelEditorScene*>(app.topScene());
        CHECK(scene != nullptr);
        if (scene) {
            const std::string name = "La grande traversée des cavernes englouties de Pyralis, partie 1";
            CHECK(scene->createForTest("", name));
            const std::string first = scene->shownLevel().id;
            LevelData built = scene->shownLevel();
            built.objects.push_back(object("marque", "bomb", {400, 700, 32, 32}));
            CHECK(g.content.saveUserLevel(built));
            CHECK(scene->createForTest("", name));
            const std::string second = scene->shownLevel().id;
            CHECK(second != first && FileUtil::slugify(second) == second);  // its file is its own
            g.content.reload();
            const auto kept = g.content.loadLevel(first);
            CHECK(kept && kept->findObject("marque") != nullptr);
            CHECK(g.content.level(second) != nullptr);

            // The next untitled id, with an autosave left behind: skipped, and the autosave stays.
            std::string next = "nouveau_niveau";
            for (int n = 2; g.content.level(next) != nullptr || FileUtil::exists(Paths::userLevelsDir() / (next + ".json")); ++n)
                next = "nouveau_niveau_" + std::to_string(n);
            const fs::path orphan = Paths::autosaveDir() / (next + ".json");
            CHECK(FileUtil::saveJson(orphan, built.toJson()));
            CHECK(scene->createForTest("", ""));
            CHECK(scene->shownLevel().id != next && scene->shownLevel().id.rfind("nouveau_niveau", 0) == 0);
            CHECK(FileUtil::exists(orphan));
            std::error_code ec;
            fs::remove(orphan, ec);
        }
        app.popScene();
    }
    SDL_SetModState(SDL_KMOD_NONE);
    app.shutdown();
}
