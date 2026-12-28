// 2.228: a room of L'Outremonde cut out of the world for the level editor and sent back as a touch-up
// (game/outremonde/Retouche.h, editors/level_editor/LevelEditorRetouche.cpp).

#include <memory>
#include <set>
#include <string>

#include "editors/level_editor/LevelEditorScene.h"
#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/core/Scene.h"
#include "game/GameServices.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Retouche.h"
#include "tests/TestFramework.h"
#include "ui/screens/Navigation.h"

using namespace cosmic;

namespace {

struct Blank : Scene {
    void render(float) override {}
};

/// The first room of the world one of whose objects starts an event, with the number of its objects.
int roomWithEvents(const LevelData& world, const outremonde::Layout& layout, size_t* owned) {
    for (const LevelEvent& e : world.events)
        if (const LevelObject* o = world.findObject(e.source))
            if (const int room = layout.roomAt(o->rect.center()); room >= 0) {
                *owned = 0;
                for (const LevelObject& x : world.objects) *owned += layout.roomAt(x.rect.center()) == room ? 1 : 0;
                return room;
            }
    return -1;
}

}  // namespace

TEST_CASE("outremonde retouche: a room cut out holds its objects and their events, the rock around locked, a start; what is sent "
          "leaves those out, and an object moved out of the room is told") {
    std::string err;
    const auto world = outremonde::loadLevel(&err);
    CHECK(world.has_value());
    if (!world) return;
    const outremonde::Layout layout = outremonde::Layout::of(*world);
    size_t owned = 0;
    const int room = roomWithEvents(*world, layout, &owned);
    CHECK(room >= 0);
    if (room < 0) return;
    const outremonde::Room& salle = layout.rooms[static_cast<size_t>(room)];
    const LevelData l = outremonde::salleAEditer(*world, layout, room);
    CHECK(l.id == "retouche_" + salle.id);
    CHECK(l.bounds.containsRect(salle.rect));
    const LevelLayer* autour = l.findLayer(outremonde::kRetoucheAutour);
    CHECK(autour && autour->locked);
    size_t mine = 0, around = 0, starts = 0;
    std::set<std::string> ids;
    for (const LevelObject& o : l.objects) {
        starts += o.type == "player_start" ? 1 : 0;
        if (o.layer == outremonde::kRetoucheAutour) {
            ++around;
            CHECK(o.type == "solid" || o.type == "oneway");
            CHECK(layout.roomAt(o.rect.center()) != room);
        } else if (o.id != outremonde::kRetoucheDepart) {
            ++mine;
            ids.insert(o.id);
            CHECK(layout.roomAt(o.rect.center()) == room);
        }
    }
    CHECK(mine == owned);  // every object of the room, nothing of another
    CHECK(around > 0);     // the walls of the rooms beside it
    CHECK(starts == 1);
    CHECK(!l.events.empty());
    for (const LevelEvent& e : l.events) CHECK(ids.contains(e.source));
    CHECK(outremonde::horsDeLaSalle(l).empty());
    // What is sent: the room's own objects and events, never what is only around, nor the start added.
    const Json sent = outremonde::retoucheDe(l);
    CHECK(sent["room"] == salle.id);
    CHECK(sent["objects"].size() == owned);
    CHECK(sent["events"].size() == l.events.size());
    for (const Json& o : sent["objects"]) CHECK(o.value("layer", "") != outremonde::kRetoucheAutour && o.value("id", "") != outremonde::kRetoucheDepart);
    // An object moved out of the room: another room's, said; its event no longer sent once it is deleted.
    LevelData moved = l;
    for (LevelObject& o : moved.objects)
        if (ids.contains(o.id)) {
            o.rect.x = salle.rect.right() + 200.0f;
            CHECK(outremonde::horsDeLaSalle(moved) == std::vector<std::string>{o.id});
            break;
        }
    LevelData gone = l;
    const std::string source = l.events.front().source;
    std::erase_if(gone.objects, [&](const LevelObject& o) { return o.id == source; });
    for (const Json& e : outremonde::retoucheDe(gone)["events"]) CHECK(e.value("source", "") != source);
    // The level round-trips (the editor's history is its JSON); a room out of the layout gives nothing.
    CHECK(LevelData::fromJson(l.toJson()).has_value());
    CHECK(outremonde::salleAEditer(*world, layout, -1).objects.empty());
    CHECK(outremonde::salleAEditer(*world, layout, static_cast<int>(layout.rooms.size())).objects.empty());
}

TEST_CASE("outremonde retouche: the editor opens the room alone and editable, one tab, its draft not offered when there is none") {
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
        i18n::setLanguage(Language::French);
        std::string err;
        const auto world = outremonde::loadLevel(&err);
        CHECK(world.has_value());
        if (!world) return;
        const outremonde::Layout layout = outremonde::Layout::of(*world);
        size_t owned = 0;
        const int room = roomWithEvents(*world, layout, &owned);
        LevelEditorScene scene(g, std::string{});
        scene.goRetouche(outremonde::salleAEditer(*world, layout, room));
        scene.onEnter();
        CHECK(scene.tabCount() == 1);
        CHECK(scene.shownLevel().id == "retouche_" + layout.rooms[static_cast<size_t>(room)].id);
        CHECK(!scene.shownDirty());
        std::string some;
        for (const LevelObject& o : scene.shownLevel().objects)
            if (o.layer != outremonde::kRetoucheAutour && o.id != outremonde::kRetoucheDepart) some = o.id;
        scene.moveForTest({some}, {16, 0});
        CHECK(scene.shownDirty());  // editable: not a read-only level
    }
    app.shutdown();
}
