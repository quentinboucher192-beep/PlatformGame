// The level editor's orange handles (2.188, docs/EDITORS.md): a selected object's reach, direction and course are set
// with the mouse in the view, on the steps and within the bounds of their props, and each gesture is one change. A move
// (2.189) sticks to the edges and centres of its neighbours rather than to the grid, and Alt+drag moves a copy.

#include <cstdio>
#include <memory>
#include <set>

#include <SDL3/SDL.h>

#include "editors/level_editor/LevelEditorScene.h"
#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/core/Scene.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {

struct Blank : Scene {
    void render(float) override {}
};

LevelObject object(const std::string& id, const std::string& type, Rect r, Json props) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = "gameplay";
    o.rect = r;
    o.props = std::move(props);
    return o;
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

}  // namespace

TEST_CASE("editor handles 2.188: a reach, a direction, a notch and a vertical course are dragged in the view, on their steps") {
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
        LevelData l = LevelData::makeEmpty("lvl_poignees", "Poignées", "sylvanox");
        l.objects.push_back(object("b", "bomb", {300, 500, 32, 32}, {{"radius", 64}}));
        l.objects.push_back(object("k", "boost_pad", {600, 500, 64, 16}, {{"dir", "right"}}));
        l.objects.push_back(object("e", "escapement", {900, 500, 96, 16}, {{"dx", 32}, {"dy", -16}, {"steps", 4}}));
        l.objects.push_back(object("f", "snowflake", {1200, 400, 48, 16}, {{"fall", 64}}));
        l.objects.push_back(object("m", "bomb", {300, 800, 32, 32}, {}));
        l.objects.push_back(object("t", "solid", {480, 900, 48, 32}, {}));
        l.objects.push_back(object("g1", "bomb", {900, 800, 32, 32}, {{"group", "g1"}}));
        l.objects.push_back(object("g2", "bomb", {960, 800, 32, 32}, {{"group", "g1"}}));
        CHECK(g.content.saveUserLevel(l));
        g.content.reload();

        app.pushScene(std::make_unique<Blank>());
        app.pushScene(std::make_unique<LevelEditorScene>(g, "lvl_poignees"));
        app.runFrames(1);  // the push takes effect at the frame
        auto* scene = dynamic_cast<LevelEditorScene*>(app.topScene());
        CHECK(scene != nullptr);
        if (scene) {
            app.runFrames(3);
            // The point `from` of the world (a handle, an object) is pressed, dragged to `to`, let go.
            const auto gesture = [&](Vec2 from, Vec2 to) {
                const Vec2 a = scene->screenOfForTest(from), b = scene->screenOfForTest(to);
                motion(a, false);
                app.runFrames(1);
                button(a, true);
                app.runFrames(1);
                motion((a + b) * 0.5f, true);
                app.runFrames(1);
                motion(b, true);
                app.runFrames(1);
                button(b, false);
                app.runFrames(2);
            };
            const auto drag = [&](const std::string& id, Vec2 from, Vec2 to) {
                scene->selectForTest(id);
                app.runFrames(2);
                gesture(from, to);
            };
            const auto obj = [&](const std::string& id) { return scene->shownLevel().findObject(id); };

            // A bomb's reach: its handle on the right of its centre, the radius on the prop's 8 px steps.
            drag("b", {316 + 64, 516}, {316 + 97, 516});
            CHECK(obj("b") && obj("b")->prop<float>("radius", 0.0f) == 96.0f);
            CHECK(scene->shownDirty());
            // Beyond its bounds: held at its maximum (320).
            drag("b", {316 + 96, 516}, {316 + 2000, 516});
            CHECK(obj("b") && obj("b")->prop<float>("radius", 0.0f) == 320.0f);

            // A booster's arrow (48 px beyond its edge) pulled to its left: the nearest of its directions.
            drag("k", {632 + 32 + 48, 508}, {632 - 90, 512});
            CHECK(obj("k") && obj("k")->propStr("dir") == "left");

            // An escapement's second notch: the step is its place / 2, on 8 px.
            drag("e", {948 + 64, 508 - 32}, {948 + 64, 508 - 48});
            CHECK(obj("e") && obj("e")->prop<float>("dx", 0.0f) == 32.0f && obj("e")->prop<float>("dy", 0.0f) == -24.0f);

            // A snowflake's fall: the end of its course below it.
            drag("f", {1224, 408 + 64}, {1224, 408 + 128});
            CHECK(obj("f") && obj("f")->prop<float>("fall", 0.0f) == 128.0f);

            // Nothing else moved.
            CHECK(obj("b") && obj("b")->rect.x == 300.0f && obj("k")->rect.x == 600.0f && obj("e")->rect.x == 900.0f &&
                  obj("f")->rect.y == 400.0f);

            // 2.189: a bomb brought 1 px from the centre of a platform 48 px wide sticks to it (the grid would put it 4 px
            // aside); far from any line, it keeps to the grid.
            drag("m", {316, 816}, {316 + 189, 816});
            CHECK(obj("m") && obj("m")->rect.x == 488.0f && obj("m")->rect.y == 800.0f);
            drag("m", {504, 816}, {504, 816 + 37});
            CHECK(obj("m") && obj("m")->rect.x == 488.0f && obj("m")->rect.y == 832.0f);
            // Alt+drag: the bomb stays, its copy (a new id, selected) is where the mouse let go; one change.
            const auto count = [&](const std::string& type) {
                int n = 0;
                for (const LevelObject& o : scene->shownLevel().objects) n += o.type == type;
                return n;
            };
            SDL_SetModState(SDL_KMOD_LALT);
            drag("m", {504, 848}, {504 + 64, 848});
            SDL_SetModState(SDL_KMOD_NONE);
            CHECK(obj("m") && obj("m")->rect.x == 488.0f && obj("m")->rect.y == 832.0f);
            CHECK(count("bomb") == 5 && scene->shownSelection().size() == 1 && !scene->shownSelection().count("m"));
            if (const LevelObject* c = scene->shownSelection().empty() ? nullptr : obj(*scene->shownSelection().begin()))
                CHECK(c->type == "bomb" && c->rect.x == 552.0f && c->rect.y == 832.0f);
            // A group copied (Alt+drag of the whole group): a group of its own, the first one untouched.
            scene->selectForTest("g1");
            scene->moveForTest({"g1", "g2"}, {0, 0});
            app.runFrames(2);
            SDL_SetModState(SDL_KMOD_LALT);
            gesture({916, 816}, {916, 816 + 96});
            SDL_SetModState(SDL_KMOD_NONE);
            CHECK(count("bomb") == 7 && scene->shownSelection().size() == 2);
            std::set<std::string> groups;
            for (const std::string& id : scene->shownSelection())
                if (const LevelObject* c = obj(id)) groups.insert(c->propStr("group"));
            CHECK(groups.size() == 1 && !groups.count("g1") && !groups.count(""));
            CHECK(obj("g1") && obj("g1")->rect.y == 800.0f && obj("g1")->propStr("group") == "g1" && obj("g2")->propStr("group") == "g1");

            // 2.189: every entry of the library shows a picture of what it places (its image, Nova for the start, or the
            // object drawn by the game), never the colour of its type alone.
            std::vector<std::string> bare;
            const auto& pal = ObjectTypes::palette();
            for (size_t i = 0; i < pal.size(); ++i)
                if (!scene->libraryPictureForTest(static_cast<int>(i))) bare.push_back(pal[i].label + " (" + pal[i].type + ")");
            for (const std::string& b : bare) std::printf("  sans image : %s\n", b.c_str());
            CHECK(bare.empty());
        }
        app.popScene();
    }
    app.shutdown();
}
