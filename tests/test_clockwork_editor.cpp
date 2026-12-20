// Horlogerie (simulation 23): the level editor's side of the clockwork — the library's « Horlogerie » category among
// nine, the « Aperçu du cycle » panel (keyboard, gamepad and mouse; every label measured to fit, nothing over anything),
// and the preview itself (each mechanism where it will be at the cursor's moment).

#include <memory>

#include "editors/level_editor/LevelEditorScene.h"
#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/core/Scene.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/entities/ClockworkEntities.h"
#include "game/gameplay/entities/Entities.h"
#include "game/levels/ObjectTypes.h"
#include "tests/TestFramework.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

namespace {

bool inside(const Rect& outer, const Rect& in) { return in.w <= 0.0f || outer.expanded(0.5f).containsRect(in); }
bool apart(const Rect& a, const Rect& b) {
    if (a.w <= 0.0f || b.w <= 0.0f || a.h <= 0.0f || b.h <= 0.0f) return true;
    return !a.expanded(-0.25f).intersects(b.expanded(-0.25f));
}

struct Blank : Scene {
    void render(float) override {}
};

LevelObject object(const std::string& id, const std::string& type, Rect r, Json props = Json::object()) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = "gameplay";
    o.rect = r;
    Json p = ObjectTypes::find(type) ? ObjectTypes::find(type)->defaultProps() : Json::object();
    for (auto it = props.begin(); it != props.end(); ++it) p[it.key()] = it.value();
    o.props = p;
    return o;
}

}  // namespace

TEST_CASE("clockwork editor: « Horlogerie » in the library, the cycle preview's panel fits, and the preview moves the mechanisms") {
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
        // The library: nine categories, « Horlogerie » eighth, holding every clockwork object.
        const auto& cats = LevelEditorScene::libraryCategoryLabels();
        CHECK(cats.size() == 9 && cats[7] == "Horlogerie" && cats[8] == "Favoris");
        int listed = 0;
        for (const PaletteEntry& e : ObjectTypes::palette())
            if (const ObjectTypeInfo* t = ObjectTypes::find(e.type); t && t->category == ObjCategory::Clockwork) ++listed;
        CHECK(listed >= 19);

        for (const Language lang : {Language::French, Language::English}) {
            i18n::setLanguage(lang);
            for (const Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}}) {
                app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
                app.renderer().refreshOutputSize();
                app.runFrames(1);
                UIContext& ui = g.ui;
                ui.begin(app, 1.0f / 60.0f);
                // The library column of the editor (its right panel, LevelEditorScene::render).
                const float right = ui.s(430);
                const Rect lib{ui.screenW() - right + ui.s(10), ui.s(110), right - ui.s(20), ui.s(400)};
                float listTop = 0.0f;
                const auto cells = LevelEditorScene::libraryCategoryRects(ui, lib, &listTop);
                CHECK(cells.size() == 9);
                for (size_t i = 0; i < cells.size(); ++i) {
                    CHECK(inside(lib, cells[i]));
                    CHECK(cells[i].bottom() < listTop);
                    for (size_t k = i + 1; k < cells.size(); ++k) CHECK(apart(cells[i], cells[k]));
                    CHECK(ui.text().measure(cats[i], FontFace::Bold, ui.s(14)).x <= cells[i].w - ui.s(8));
                }
                // The cycle panel in the view, with and without the map of the level at its bottom right.
                const float left = ui.s(340), top = ui.s(62), status = ui.s(34), header = ui.s(40);
                const Rect vp{left, top + header, ui.screenW() - left - right, ui.screenH() - top - status - header};
                const float mw = std::min(ui.s(360), vp.w * 0.35f), mh = std::min(mw * 0.4f, vp.h * 0.3f);
                const Rect map{vp.right() - mw - ui.s(18), vp.bottom() - mh - ui.s(18) - ui.s(20), mw + ui.s(8), mh + ui.s(28)};
                for (const Rect avoid : {Rect{}, map}) {
                    for (bool playing : {false, true}) {
                        const auto L = LevelEditorScene::cyclePanelLayout(ui, vp, avoid, true, playing);
                        CHECK(inside(vp, L.panel));
                        CHECK(apart(L.panel, avoid));
                        const std::vector<Rect> parts = {L.title, L.time, L.close, L.back1, L.back, L.play, L.fwd, L.fwd1, L.slider};
                        for (size_t i = 0; i < parts.size(); ++i) {
                            CHECK(inside(L.panel, parts[i]));
                            for (size_t k = i + 1; k < parts.size(); ++k) CHECK(apart(parts[i], parts[k]));
                        }
                        CHECK(L.slider.w >= ui.s(120));
                        CHECK(ui.text().measure("Aperçu du cycle", FontFace::Bold, ui.s(L.titleSize)).x <= L.title.w + 0.5f);
                        CHECK(ui.text().measure("888,8 s / 888 s", FontFace::Body, ui.s(L.buttonSize)).x <= L.time.w + 0.5f);
                        CHECK(ui.text().measure("Fermer", FontFace::Bold, ui.s(L.buttonSize)).x <= L.close.w - ui.s(8));
                        CHECK(ui.text().measure(playing ? "Pause" : "Lecture", FontFace::Bold, ui.s(L.buttonSize)).x <= L.play.w - ui.s(8));
                        CHECK(ui.text().measure("+0,1 s", FontFace::Bold, ui.s(L.buttonSize)).x <= L.fwd.w - ui.s(8));
                    }
                    const auto closed = LevelEditorScene::cyclePanelLayout(ui, vp, avoid, false, false);
                    CHECK(inside(vp, closed.panel) && apart(closed.panel, avoid));
                    CHECK(ui.text().measure("Aperçu du cycle", FontFace::Bold, ui.s(closed.buttonSize)).x <= closed.panel.w - ui.s(8));
                }
                ui.end();
            }
        }
        i18n::setLanguage(Language::French);
        app.setWindowSize(1280, 720);
        app.renderer().refreshOutputSize();

        // The preview: a level with a few mechanisms, the cursor moved.
        LevelData level = LevelData::makeEmpty("lvl_horlogerie_editeur", "Horlogerie à l'essai", "sylvanox");
        level.objects.push_back(object("g1", "gear", {300, 600, 64, 64}, {{"speed", 90}}));
        level.objects.push_back(object("e1", "escapement", {500, 700, 48, 16}));
        level.objects.push_back(object("h1", "clock_hand", {700, 600, 16, 16}, {{"speed", 30}}));
        level.objects.push_back(object("k1", "winding_key", {900, 776, 16, 24}, {{"targets", "g2"}, {"duration", 2.0}, {"ramp", 1.0}}));
        level.objects.push_back(object("g2", "gear", {1000, 600, 64, 64}, {{"speed", 90}}));
        level.objects.push_back(object("c1", "hour_clock", {1200, 600, 48, 48}, {{"targets", "d1@3-5"}, {"hour", 1.0}}));
        level.objects.push_back(object("d1", "door", {1300, 736, 16, 64}));
        CHECK(g.content.saveUserLevel(level));
        g.content.reload();
        {
            LevelEditorScene scene(g, "lvl_horlogerie_editeur");
            scene.onEnter();
            scene.update(1.0f / 60.0f);
            GameWorld* w = scene.previewWorld();
            CHECK(w != nullptr);
            if (w) {
                auto* gear = dynamic_cast<GearEntity*>(w->entity("g1"));
                auto* esc = dynamic_cast<EscapementEntity*>(w->entity("e1"));
                auto* hand = dynamic_cast<ClockHandEntity*>(w->entity("h1"));
                auto* driven = dynamic_cast<GearEntity*>(w->entity("g2"));
                auto* door = dynamic_cast<DoorEntity*>(w->entity("d1"));
                CHECK(gear && esc && hand && driven && door);
                if (gear && esc && hand && driven && door) {
                    scene.setCycleTime(1.5f);
                    CHECK(std::abs(esc->box.y - esc->posAt(1.5f).y) < 0.01f);
                    CHECK(std::abs(hand->angleDeg() - hand->angleAt(1.5f)) < 0.01f);
                    CHECK(std::abs(gear->angle() - degToRad(135.0f)) < 1e-3f);
                    // What the key drives: as if struck at the start (a full second, then the half of the ramp's).
                    const float a1 = driven->angle();
                    scene.setCycleTime(5.0f);
                    CHECK(std::abs(driven->angle() - degToRad(90.0f * 1.5f)) < 1e-3f);  // 1 s + 0.5 s, then it stopped
                    CHECK(a1 != driven->angle());
                    // The hour clock: its door open at three, not at two.
                    scene.setCycleTime(3.2f);  // twelve + 3 h
                    CHECK(door->isOpen());
                    scene.setCycleTime(1.2f);
                    CHECK(!door->isOpen());
                }
            }
            scene.onExit();
        }
    }
    app.shutdown();
}

TEST_CASE("level editor 2.184: a portal placed is linked both ways to a portal still alone") {
    std::vector<LevelObject> objs{object("p1", "portal", {0, 0, 32, 48}), object("p2", "portal", {100, 0, 32, 48}, Json{{"link", "p9"}})};
    LevelObject a = object("p3", "portal", {200, 0, 32, 48});
    CHECK(LevelEditorScene::linkPortalPair(objs, a) == "p1");
    CHECK(a.propStr("link") == "p1" && objs[0].propStr("link") == "p3" && objs[1].propStr("link") == "p9");
    LevelObject b = object("p4", "portal", {300, 0, 32, 48});
    CHECK(LevelEditorScene::linkPortalPair(objs, b).empty());  // none alone: it waits for the next one
    CHECK(b.propStr("link").empty());
    LevelObject c = object("s1", "solid", {0, 0, 32, 32});
    CHECK(LevelEditorScene::linkPortalPair(objs, c).empty());
}

TEST_CASE("level editor 2.184: the ids of a link property, for the object menu's « Aller à »") {
    using V = std::vector<std::string>;
    CHECK(LevelEditorScene::refIds("") == V{});
    CHECK(LevelEditorScene::refIds("o1") == V{"o1"});
    CHECK((LevelEditorScene::refIds(" o1 , porte@3-5,, o7 ") == V{"o1", "porte", "o7"}));
}
