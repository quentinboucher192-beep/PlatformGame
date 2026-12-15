// 2.162.1: a text field being edited that is no longer drawn (another object selected in the level editor, its panel
// closed) ends its edit at the frame's end — it kept every button and shortcut deaf until it came back.

#include <SDL3/SDL.h>

#include <memory>
#include <string>

#include "engine/core/Application.h"
#include "engine/core/Scene.h"
#include "game/GameServices.h"
#include "tests/TestFramework.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

namespace {
struct Blank : Scene {
    void render(float) override {}
};
}  // namespace

TEST_CASE("ui (2.162.1): a text field no longer drawn ends its edit; one drawn keeps it") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 1280;
    cfg.height = 720;
    cfg.vsync = false;
    app.init(cfg);
    auto g = std::make_unique<GameServices>(app);
    app.onSceneRender = [&](bool covered) { g->ui.sceneInput = !covered; };
    app.pushScene(std::make_unique<Blank>());
    UIContext& ui = g->ui;
    std::string value = "abc";
    const auto frame = [&](bool field, bool start = false) {
        app.runFrames(1);
        ui.begin(app, 1.0f / 60.0f);
        if (start) ui.editText("field");  // before its field, as the explorer's Ctrl+O does
        if (field) ui.textField("field", {20, 20, 300, 44}, value);
        ui.end();
    };
    frame(true, true);
    CHECK(ui.editingText());
    frame(true);
    frame(true);
    CHECK(ui.editingText());  // drawn: still edited
    frame(false);
    CHECK(!ui.editingText());  // gone: the edit ends with it
    // Started after its field this frame: a frame's grace, then drawn again it stays.
    app.runFrames(1);
    ui.begin(app, 1.0f / 60.0f);
    ui.editText("field");
    ui.end();
    CHECK(ui.editingText());
    frame(true);
    CHECK(ui.editingText());
    g->online.shutdown();
    app.onSceneRender = nullptr;
    g.reset();
    app.shutdown();
}
