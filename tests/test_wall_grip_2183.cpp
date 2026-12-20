// 2.183 (simulation 32): a terrain block may give no grip on its sides (docs/LEVEL_FORMAT.md, « grip »).

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/levels/ObjectTypes.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
/// Nova jumps against a tall wall at her right holding Right: whether she ever slides down it.
bool slidesOn(bool grip) {
    ContentDatabase content;
    content.reload();
    ResourceManager res;
    AudioSystem audio;
    res.init(nullptr, &audio);
    LevelData l = LevelData::makeEmpty("test_grip", "Test", "sylvanox");
    l.intro.steps.clear();
    WorldServices s{res, audio, content, nullptr, 1.0f, 1.0f};
    GameWorld probe(s, WorldMode::Arena);
    probe.load(l);
    const Rect start = probe.player().box;
    LevelObject wall;
    wall.id = "wall";
    wall.type = "solid";
    wall.layer = "terrain";
    wall.rect = {start.right() + 40.0f, start.bottom() - 400.0f, 64.0f, 400.0f};
    wall.props = Json::object();
    wall.props["grip"] = grip;
    l.objects.push_back(wall);
    GameWorld w(s, WorldMode::Arena);
    w.load(l);
    const float dt = 1.0f / 120.0f;
    PlayerInput right;
    right.move = {1.0f, 0.0f};
    for (int i = 0; i < 60; ++i) w.fixedUpdate(right, dt);
    PlayerInput jump = right;
    jump.held[static_cast<int>(Action::Jump)] = jump.pressed[static_cast<int>(Action::Jump)] = true;
    w.fixedUpdate(jump, dt);
    jump.pressed[static_cast<int>(Action::Jump)] = false;
    bool slid = false;
    for (int i = 0; i < 240; ++i) {
        w.fixedUpdate(i < 30 ? jump : right, dt);
        slid = slid || w.player().state() == PlayerState::WallSlide;
    }
    return slid;
}
}  // namespace

TEST_CASE("wall grip 2.183: Nova slides on a wall, never on one without grip; the editor offers the option") {
    CHECK(slidesOn(true));
    CHECK(!slidesOn(false));
    const ObjectTypeInfo* t = ObjectTypes::find("solid");
    bool offered = false;
    if (t)
        for (const auto& p : t->props) offered = offered || p.key == "grip";
    CHECK(offered);
}
