// Projectiles à comportement (game/enemies/EnemyProjectiles.cpp, ShotRules, docs/ENEMY_FORMAT.md § 3.2): the shots
// of an entity's projectile attacks with rules of their own, played in a test room. Each rule does what the
// documentation says, plays the same twice (the same digest), and an attack without them is untouched.

#include <cmath>
#include <functional>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyPackage.h"
#include "game/enemies/ShotRules.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
constexpr float kDt = 1.0f / 120.0f;
constexpr float kFloor = 800.0f;

ContentDatabase& shotContent() {
    static ContentDatabase* c = nullptr;
    if (!c) {
        c = new ContentDatabase();
        c->reload();
    }
    return *c;
}

/// A test room: the usual floor (y 800), walls at x 40 and 1400, a ceiling (y 560), optional one-way ledges.
struct ShotRoom {
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    explicit ShotRoom(std::vector<Rect> ledges = {}, uint64_t seed = 11) {
        res.init(nullptr, &audio);
        LevelData l = LevelData::makeEmpty("test_enemy_shots", "Test", "sylvanox");
        l.intro.steps.clear();
        auto add = [&](const std::string& id, const std::string& type, Rect r) {
            LevelObject o;
            o.id = id;
            o.type = type;
            o.layer = "terrain";
            o.rect = r;
            o.props = {{"material", "ruin_stone"}};
            l.objects.push_back(o);
        };
        add("wall_l", "solid", {0, 400, 40, 400});
        add("wall_r", "solid", {1400, 400, 40, 400});
        add("ceiling", "solid", {0, 528, 2400, 32});
        for (size_t i = 0; i < ledges.size(); ++i) add("ledge" + std::to_string(i), "oneway", ledges[i]);
        WorldServices s{res, audio, shotContent(), nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Arena);
        w->seedGameplay(seed);
        w->load(l);
        w->silent = true;
        for (int i = 0; i < 30; ++i) step();
    }
    void step(const PlayerInput& in = {}) { w->fixedUpdate(in, kDt); }
    Player& p() { return w->player(); }
    void placePlayer(float x) {
        w->startAt({x, kFloor});
        for (int i = 0; i < 20; ++i) step();
    }
    /// A turret firing only `attack` (read from JSON: the game's own parsing), harmless to the touch.
    Enemy* spawn(const Json& attack, Vec2 feet, bool faceLeft = true) {
        EnemyDefinition d;
        d.id = "test_shooter";
        d.name = "Tireur d'essai";
        d.animation = "animations/glowmite.json";
        d.size = {14, 14};
        d.hp = 500.0f;
        d.contactDamage = 0.0f;
        d.movement = MovementType::Stationary;
        d.reaction = ReactionType::None;
        d.detectionRange = 2000.0f;
        d.loseRange = 4000.0f;
        d.needsLineOfSight = false;
        Json a = attack;
        a["id"] = "shot";
        if (!a.contains("cooldown")) a["cooldown"] = 60;
        if (!a.contains("range")) a["range"] = 2000;
        d.attacks.push_back(AttackDef::fromJson(a));
        Enemy* e = w->spawnEnemy(d, feet, faceLeft);
        step();
        return e;
    }
    /// The enemy shots with rules (alive).
    std::vector<const Projectile*> shots() const {
        std::vector<const Projectile*> v;
        for (const Projectile& q : w->projectiles())
            if (q.alive && q.rules && !q.fromPlayer) v.push_back(&q);
        return v;
    }
    /// Steps until `done` (at most `seconds`); true if it came.
    bool until(const std::function<bool()>& done, float seconds, const std::function<PlayerInput()>& input = {}) {
        for (int i = 0; i < static_cast<int>(seconds * 120.0f); ++i) {
            if (done()) return true;
            step(input ? input() : PlayerInput{});
        }
        return done();
    }
};

PlayerInput pressAttack() {
    PlayerInput in;
    in.pressed[static_cast<int>(Action::Attack)] = true;
    in.held[static_cast<int>(Action::Attack)] = true;
    return in;
}

PlayerInput runTo(float dir) {
    PlayerInput in;
    in.move = {dir, 0.0f};
    in.held[static_cast<int>(dir < 0 ? Action::MoveLeft : Action::MoveRight)] = true;
    return in;
}

/// A grenade lobbed at Nova: lands (about 1 s), lies, blows 2.5 s after its launch (36 px).
Json grenade() {
    return Json{{"type", "arc"},       {"damage", 1},          {"telegraph", 0.2},       {"projectile", "bomb"},
                {"projectileSpeed", 260}, {"gravity", 500},    {"explosionRadius", 36}, {"fuse", 2.5}};
}

/// The digest of a run of `steps` after the attack is forced (the same twice: deterministic).
uint64_t runDigest(const Json& attack, float playerX, float enemyX, int steps, const std::function<PlayerInput(int)>& input = {},
                   std::vector<Rect> ledges = {}) {
    ShotRoom r(ledges);
    r.placePlayer(playerX);
    Enemy* e = r.spawn(attack, {enemyX, kFloor});
    e->forceAttack(*r.w, "shot");
    for (int i = 0; i < steps; ++i) r.step(input ? input(i) : PlayerInput{});
    return simulationStateHash(*r.w);
}
}  // namespace

// ===================================================================== the format

TEST_CASE("Enemy shots: the rules are read, written only when set, and the attacks of before keep their JSON") {
    const AttackDef plain = AttackDef::fromJson(Json{{"id", "a"}, {"type", "projectile"}});
    CHECK(!plain.shot.any());
    const Json pj = plain.toJson();
    CHECK(!pj.contains("fuse"));
    const AttackDef g = AttackDef::fromJson(Json{{"id", "g"}, {"type", "arc"}, {"fuse", 2.5}});
    CHECK(g.shot.any() && std::abs(g.shot.fuse - 2.5f) < 1e-6f);
    CHECK(g.toJson().value("fuse", 0.0f) == 2.5f);
    CHECK(AttackDef::fromJson(Json{{"id", "g"}, {"type", "arc"}, {"fuse", 99}}).shot.fuse == 10.0f);  // clamped as played
    // Every native entity reads and writes the same JSON as before (their fingerprints).
    for (const EnemyDefinition* d : shotContent().enemies())
        for (const AttackDef& a : d->attacks) CHECK(!a.shot.any());
}

// ===================================================================== 1. à retardement

TEST_CASE("Enemy shots: a fuse lands, lies there counting down, then blows (radius, damage)") {
    ShotRoom r;
    r.placePlayer(300.0f);
    Enemy* e = r.spawn(grenade(), {560.0f, kFloor});
    const int hp = r.p().health;
    CHECK(e->forceAttack(*r.w, "shot"));
    CHECK(r.until([&] { return !r.shots().empty(); }, 2.0f));
    const Projectile* g = r.shots().front();
    CHECK(r.until([&] { return r.shots().empty() || r.shots().front()->st.resting; }, 3.0f));
    CHECK(!r.shots().empty());
    g = r.shots().front();
    CHECK(g->st.resting && g->vel.lengthSq() == 0.0f);
    CHECK(std::abs(g->pos.y - kFloor) < 8.0f);  // on the floor
    CHECK(r.p().health == hp);                   // it never hurts to the touch
    const float left = g->st.fuse;
    CHECK(left > 0.5f && left < 2.5f);
    r.step();
    CHECK(r.shots().size() == 1 && r.shots().front()->st.fuse < left);  // counting down
    // It lies where Nova stood (lobbed at her): staying there, its blast hurts her.
    CHECK(r.until([&] { return r.shots().empty(); }, 2.0f));
    CHECK(r.p().health < hp);
}

TEST_CASE("Enemy shots: out of a fuse's blast Nova is safe; its countdown ends on time") {
    ShotRoom r;
    r.placePlayer(300.0f);
    Enemy* e = r.spawn(grenade(), {560.0f, kFloor});
    const int hp = r.p().health;
    e->forceAttack(*r.w, "shot");
    CHECK(r.until([&] { return !r.shots().empty() && r.shots().front()->st.resting; }, 3.0f));
    float age = 0.0f;
    // She runs away from it (left) and is out of its 36 px when it blows.
    CHECK(r.until(
        [&] {
            if (!r.shots().empty()) age = r.shots().front()->age;
            return r.shots().empty();
        },
        3.0f, [] { return runTo(-1.0f); }));
    CHECK(r.p().health == hp);
    CHECK(std::abs(age - 2.5f) < 0.02f);  // its fuse, from its launch
}

TEST_CASE("Enemy shots: Nova's blow knocks a fuse away, it lies down again further and blows there") {
    ShotRoom r;
    r.placePlayer(300.0f);
    Enemy* e = r.spawn(grenade(), {560.0f, kFloor});
    const int hp = r.p().health;
    e->forceAttack(*r.w, "shot");
    CHECK(r.until([&] { return !r.shots().empty() && r.shots().front()->st.resting; }, 3.0f));
    const Vec2 lay = r.shots().front()->pos;
    // Nova faces it and strikes (the grenade lies at her feet).
    r.p().facing = lay.x >= r.p().center().x ? 1.0f : -1.0f;
    r.step(pressAttack());
    bool moved = false;
    CHECK(r.until(
        [&] {
            moved = moved || (!r.shots().empty() && !r.shots().front()->st.resting);
            return moved;
        },
        0.5f));
    CHECK(r.until([&] { return r.shots().empty() || r.shots().front()->st.resting; }, 2.0f));
    if (!r.shots().empty()) CHECK(distance(r.shots().front()->pos, lay) > 40.0f);
    CHECK(r.until([&] { return r.shots().empty(); }, 2.0f));
    CHECK(r.p().health == hp);  // knocked out of reach, its blast missed her
}

TEST_CASE("Enemy shots: a fuse plays the same twice") {
    CHECK(runDigest(grenade(), 300.0f, 560.0f, 400) == runDigest(grenade(), 300.0f, 560.0f, 400));
}
