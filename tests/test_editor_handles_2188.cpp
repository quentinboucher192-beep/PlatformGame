// The level editor's orange handles (2.188, docs/EDITORS.md): a selected object's reach, direction and course are set
// with the mouse in the view, on the steps and within the bounds of their props, and each gesture is one change.

#include <memory>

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
        CHECK(g.content.saveUserLevel(l));
        g.content.reload();

        app.pushScene(std::make_unique<Blank>());
        app.pushScene(std::make_unique<LevelEditorScene>(g, "lvl_poignees"));
        app.runFrames(1);  // the push takes effect at the frame
        auto* scene = dynamic_cast<LevelEditorScene*>(app.topScene());
        CHECK(scene != nullptr);
        if (scene) {
            app.runFrames(3);
            // The handle at `from` (a point of the world) is pressed, dragged to `to`, let go.
            const auto drag = [&](const std::string& id, Vec2 from, Vec2 to) {
                scene->selectForTest(id);
                app.runFrames(2);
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
        }
        app.popScene();
    }
    app.shutdown();
}
