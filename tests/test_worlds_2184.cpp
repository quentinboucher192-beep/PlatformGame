// 2.184 (simulation 33): the worlds of a level (docs/LEVEL_FORMAT.md, « worlds »): walled on both sides, read back
// only when they make sense; a level without any plays as before.

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
/// How far right Nova gets walking right for ten seconds, in a level of one world or of two.
float walkRight(bool worlds) {
    ContentDatabase content;
    content.reload();
    ResourceManager res;
    AudioSystem audio;
    res.init(nullptr, &audio);
    LevelData l = LevelData::makeEmpty("test_worlds", "Test", "sylvanox");
    l.intro.steps.clear();
    if (worlds) l.worlds = {{"w1", "Monde 1", l.bounds.x, 1000.0f}, {"w2", "Monde 2", l.bounds.x + 1256.0f, l.bounds.w - 1256.0f}};
    WorldServices s{res, audio, content, nullptr, 1.0f, 1.0f};
    GameWorld w(s, WorldMode::Arena);
    w.load(l);
    PlayerInput right;
    right.move = {1.0f, 0.0f};
    for (int i = 0; i < 1200; ++i) w.fixedUpdate(right, 1.0f / 120.0f);
    return w.player().box.right();
}
}  // namespace

TEST_CASE("worlds 2.184: a world is walled, the level reads its worlds back only when they make sense") {
    CHECK(walkRight(false) > 1100.0f);  // one world: nothing stops her there
    CHECK(walkRight(true) <= 1000.5f);  // two: the wall of the first world's right side

    LevelData l = LevelData::makeEmpty("w", "W", "sylvanox");
    l.worlds = {{"w1", "Monde 1", 0.0f, 1000.0f}, {"w2", "Sous-sol", 1256.0f, 1144.0f}};
    auto back = LevelData::fromJson(l.toJson());
    CHECK(back && back->worlds.size() == 2 && back->worlds[1].name == "Sous-sol" && back->worlds[1].x == 1256.0f);
    CHECK(back && back->worldAt({1100.0f, 10.0f}) == 0 && back->worldAt({1300.0f, 10.0f}) == 1);
    l.worlds[1].x = 900.0f;  // over the first one: the level is one world again
    back = LevelData::fromJson(l.toJson());
    CHECK(back && back->worlds.empty() && back->worldAt({0, 0}) == -1);
    LevelData one = LevelData::makeEmpty("o", "O", "sylvanox");
    CHECK(!one.toJson().contains("worlds"));  // the other levels keep their fingerprints
}
