// 2.186 (simulation 34): the pipes (Down on the mouth: out of the linked pipe) and the hit blocks (a head from below,
// a ground pound from above) of docs/LEVEL_FORMAT.md « Tuyaux et blocs à frapper ».

#include <algorithm>
#include <cmath>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Mechanics8.h"
#include "game/levels/LevelAnalyzer.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
constexpr float kDt = 1.0f / 120.0f;

struct World {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    World() {
        content.reload();
        res.init(nullptr, &audio);
    }
    GameWorld& make(const LevelData& level) {
        WorldServices s{res, audio, content, nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Arena);
        w->load(level);
        return *w;
    }
};

LevelObject obj(const char* id, const char* type, Rect r, Json props = Json::object()) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = "gameplay";
    o.rect = r;
    o.props = std::move(props);
    return o;
}

LevelData level(std::vector<LevelObject> objs, std::vector<std::string> powers = {}) {
    LevelData l = LevelData::makeEmpty("test_pipes", "Test", "sylvanox");
    l.intro.steps.clear();
    l.startPowers = std::move(powers);
    for (auto& o : objs) l.objects.push_back(std::move(o));
    return l;
}

PlayerInput input(std::initializer_list<Action> held, std::initializer_list<Action> pressed = {}) {
    PlayerInput in;
    for (Action a : held) {
        in.held[static_cast<int>(a)] = true;
        if (a == Action::MoveRight) in.move.x = 1;
        if (a == Action::MoveLeft) in.move.x = -1;
        if (a == Action::MoveDown) in.move.y = 1;
        if (a == Action::MoveUp) in.move.y = -1;
    }
    for (Action a : pressed) in.pressed[static_cast<int>(a)] = true;
    return in;
}

void run(GameWorld& w, int frames, PlayerInput in = {}) {
    for (int i = 0; i < frames; ++i) w.fixedUpdate(in, kDt);
}

/// Nova jumps from where she stands and comes down again.
void jump(GameWorld& w) {
    w.fixedUpdate(input({Action::Jump}, {Action::Jump}), kDt);
    run(w, 25, input({Action::Jump}));
    run(w, 90);
}

HitBlockEntity* block(GameWorld& w, const char* id) { return dynamic_cast<HitBlockEntity*>(w.entity(id)); }
}  // namespace

TEST_CASE("pipes 2.186: Down on the mouth takes Nova through to the linked pipe, not straight back") {
    World env;
    GameWorld& w = env.make(level({obj("a", "pipe", {200, 768, 32, 32}, {{"link", "b"}}), obj("b", "pipe", {1400, 768, 32, 32}, {{"link", "a"}})}));
    w.player().teleportTo({216, 760});
    run(w, 30);
    CHECK(w.player().grounded());
    CHECK(w.player().feet().y < 769.0f);  // on its mouth
    run(w, 20, input({Action::MoveDown}));
    CHECK(w.player().inPipe());
    CHECK(w.player().invulnerable());
    run(w, 120, input({Action::MoveDown}));  // its way through, Down still held
    CHECK(!w.player().inPipe());
    CHECK(std::abs(w.player().box.center().x - 1416.0f) < 2.0f);
    CHECK(w.player().feet().y < 769.0f);  // standing on the other one
    run(w, 120, input({Action::MoveDown}));  // Down still held: it does not take her back
    CHECK(std::abs(w.player().box.center().x - 1416.0f) < 2.0f);
    run(w, 10);
    run(w, 150, input({Action::MoveDown}));  // let go, then Down again: back to the first
    CHECK(std::abs(w.player().box.center().x - 216.0f) < 2.0f);
}

TEST_CASE("pipes 2.186: out of a ceiling pipe Nova drops; a pipe without a link is only a way out") {
    World env;
    GameWorld& w = env.make(level({obj("a", "pipe", {200, 768, 32, 32}, {{"link", "b"}}),
                                   obj("b", "pipe", {1400, 560, 32, 48}, {{"link", "a"}, {"dir", "down"}}),
                                   obj("c", "pipe", {600, 768, 32, 32})}));
    w.player().teleportTo({216, 760});
    run(w, 30);
    run(w, 130, input({Action::MoveDown}));
    run(w, 120);
    CHECK(std::abs(w.player().box.center().x - 1416.0f) < 2.0f);
    CHECK(w.player().grounded());
    CHECK(w.player().feet().y > 795.0f);  // fell from it to the floor
    w.player().teleportTo({616, 760});
    run(w, 30);
    run(w, 130, input({Action::MoveDown}));
    CHECK(!w.player().inPipe());
    CHECK(std::abs(w.player().box.center().x - 616.0f) < 2.0f);  // no link: no way in
}

TEST_CASE("hit blocks 2.186: a head breaks a brick from below, a shard block gives one shard a hit (counted)") {
    World env;
    GameWorld& w = env.make(level({obj("brick", "hit_block", {300, 752, 16, 16}), obj("gems", "hit_block", {500, 752, 16, 16}, {{"contents", "shards"}, {"count", 2}})}));
    CHECK(w.stats().totalShards == 2);
    w.player().teleportTo({308, 800});
    run(w, 20);
    jump(w);
    CHECK(block(w, "brick") && block(w, "brick")->broken());
    w.player().teleportTo({508, 800});
    run(w, 20);
    for (int i = 0; i < 3; ++i) jump(w);
    CHECK(w.stats().shards == 2);  // two, then an empty block
    CHECK(block(w, "gems") && block(w, "gems")->left() == 0 && !block(w, "gems")->broken());
}

TEST_CASE("hit blocks 2.186: a ground pound breaks a brick floor from above, a heart block gives a heart") {
    World env;
    GameWorld& w = env.make(level({obj("f1", "hit_block", {192, 700, 16, 16}), obj("f2", "hit_block", {208, 700, 16, 16}),
                                   obj("h", "hit_block", {500, 752, 16, 16}, {{"contents", "heart"}})},
                                  {"ground_pound"}));
    w.player().teleportTo({208, 690});
    run(w, 60);
    CHECK(w.player().feet().y < 701.0f);  // standing on the bricks
    w.player().launch(w, {0, -260}, true);
    run(w, 20);
    w.fixedUpdate(input({Action::MoveDown, Action::Attack}, {Action::Attack}), kDt);
    run(w, 150);
    CHECK(w.player().feet().y > 795.0f);  // through to the ground
    CHECK(block(w, "f1")->broken());
    CHECK(block(w, "f2")->broken());
    const int before = w.player().maxHealth();
    w.player().teleportTo({508, 800});
    run(w, 20);
    jump(w);
    CHECK(w.player().maxHealth() == before + 1);
}

TEST_CASE("hit blocks 2.186: a vine block grows a vine Nova climbs") {
    World env;
    GameWorld& w = env.make(level({obj("v", "hit_block", {400, 752, 16, 16}, {{"contents", "vine"}, {"count", 6}})}));
    w.player().teleportTo({408, 800});
    run(w, 20);
    jump(w);
    run(w, 120);
    CHECK(block(w, "v")->vineRect().h == 96.0f);
    w.player().teleportTo({408, 752});  // on the block, at the vine's foot
    run(w, 20);
    run(w, 90, input({Action::MoveUp}));
    CHECK(w.player().state() == PlayerState::Climb);
    CHECK(w.player().feet().y < 720.0f);
}

TEST_CASE("pipes and blocks 2.186: the analyzer goes through a pipe; the sheet has every frame drawn") {
    World env;
    // A wall to the ceiling at x 800: the far side only through the pipes.
    LevelData l = level({obj("wall", "solid", {800, 0, 64, 800}), obj("a", "pipe", {200, 768, 32, 32}, {{"link", "b"}}),
                         obj("b", "pipe", {1400, 768, 32, 32}, {{"link", "a"}})});
    CHECK(std::isfinite(routesFrom(l, env.content, {100, 800}, {{1600, 800}})[0]));
    for (auto& o : l.objects)
        if (o.id == "a") o.props["link"] = "";
    CHECK(!std::isfinite(routesFrom(l, env.content, {100, 800}, {{1600, 800}})[0]));
    auto j = env.res.json("sprites/objects/pipes_blocks.json");
    CHECK(j.has_value());
    if (!j) return;
    const Json& f = (*j)["frames"];
    for (const char* n : {"pipe_lip", "pipe_body", "block_rune", "block_used", "brick0", "brick1", "brick2", "vine_seg", "vine_top"})
        CHECK(f.contains(n) && f[n].is_array() && f[n].size() == 4);
}

TEST_CASE("hit blocks 2.221: an invisible vine block lets Nova through from above, shows itself to a head from below") {
    World env;
    GameWorld& w = env.make(level({obj("v", "hit_block", {400, 752, 16, 16}, {{"contents", "vine"}, {"count", 6}, {"invisible", true}})}));
    CHECK(block(w, "v") && block(w, "v")->hidden());
    if (!block(w, "v")) return;
    w.player().teleportTo({408, 740});  // on top of it: nothing holds her
    run(w, 60);
    CHECK(w.player().feet().y > 795.0f);
    CHECK(block(w, "v")->hidden());  // falling through does not show it
    run(w, 20);
    jump(w);
    CHECK(!block(w, "v")->hidden());
    run(w, 120);
    CHECK(block(w, "v")->vineRect().h == 96.0f);
    w.player().teleportTo({408, 752});  // now it holds her, at the vine's foot
    run(w, 30);
    CHECK(w.player().feet().y < 753.0f);
}
