// Projectiles à comportement (game/enemies/EnemyProjectiles.cpp, ShotRules, docs/ENEMY_FORMAT.md § 3.2): the shots
// of an entity's projectile attacks with rules of their own, played in a test room. Each rule does what the
// documentation says, plays the same twice (the same digest), and an attack without them is untouched.

#include <cmath>
#include <functional>
#include <iostream>
#include <set>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyPackage.h"
#include "game/enemies/EnemyProjectiles.h"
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
    /// A shot of `attack` fired by `by` from `pos` at `vel` (its rules as the attack gives them), placed directly: the
    /// tests of a rule's motion, away from the aim of an attack.
    void launch(Enemy* by, const Json& attack, Vec2 pos, Vec2 vel, float life = 4.0f) {
        Json a = attack;
        a["id"] = "launched";
        const AttackDef def = AttackDef::fromJson(a);
        Projectile q;
        q.pos = q.prevPos = pos;
        q.vel = vel;
        q.gravity = def.gravity;
        q.damage = def.damage;
        q.clip = def.projectile;
        q.radius = def.projectileRadius > 0.0f ? def.projectileRadius : 4.5f;
        q.life = life;
        q.knockback = def.knockback;
        q.explosionRadius = def.explosionRadius;
        EnemyShots::arm(def, q, *by, 0, 1);
        w->spawnProjectile(q);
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

/// An enemy that never attacks by itself (its only attack out of reach, harmless): the shooter of launch().
Json idleShooter() { return Json{{"type", "projectile"}, {"range", 1}, {"damage", 0}}; }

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
    // 2.156: the dragons of Drakonys came with their rules (spores that leave a trail, bubbles that wave).
    const auto drakonys = [](const std::string& id) {
        return id.rfind("dragon_", 0) == 0 || id.rfind("echo_dragon_", 0) == 0 || id.rfind("dragonnet_", 0) == 0 || id == "tricephale";
    };
    // 2.227: so did the ten of the Racines' fourth wave (a pod that bursts, glue that sticks, seeds that weave, burrs that bounce).
    static const std::set<std::string> quatriemeVague{"gousset",   "ortille",   "libelline", "bourdonne", "resinelle",
                                                      "lierrette", "meandrine", "bardane",   "ecussonne", "brumille"};
    // 2.236: and the Virebise of the Mer de nuages (its crescent of wind comes back, « boomerang »); 2.237: Le Berger des
    // lunes, its guardian (his moon comes back and is sent back, his round circles him, his full moon bursts).
    // Le Ciel des épaves: the Canonnet's cannonball and the Amiral's bounce on the deck, the Poudrin's keg counts down.
    // 2.240: the bosses of the Mer de nuages (L'Éclairaie's dives leave lightning, the Mère-Brume's bubbles seek Nova and can be burst).
    // 30 décembre: and l'Archipel des lunes (moons that hang, hooks that follow and break, a comet that speeds up with a trail of
    // ice, dust that waits as a mine, moons that bounce from rock to rock); and les Jardins à l'envers (the Pendeloque's and the
    // Jardinier renversé's seeds lie as mines). 1er janvier: the whole Ciel des épaves (the Cabestan's and the
    // Sainte-Barbe's kegs bounce on the deck).
    static const std::set<std::string> ciel{"canonnet", "poudrin", "amiral_fantome"};
    static const std::set<std::string> bossNuages{"eclairaie", "mere_brume", "brumeline"};
    // 2.248: the definitive bestiaries: the Comételle's, the Embrasée's, the Grêleur's and the Torpille noire's dives leave a trail.
    static const std::set<std::string> sillages{"cometelle", "embrasee", "greleur", "torpille_noire"};
    for (const EnemyDefinition* d : shotContent().enemies())
        if (!drakonys(d->id) && !quatriemeVague.contains(d->id) && !ciel.contains(d->id) && d->id != "virebise" &&
            d->id != "berger_des_lunes" && !bossNuages.contains(d->id) && !sillages.contains(d->id) &&
            d->outremonde != "archipel" && d->outremonde != "jardins" && d->outremonde != "ciel")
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
    // Nova steps up to it, faces it and strikes.
    r.w->startAt({lay.x - 16.0f, kFloor});
    r.step();
    r.p().facing = 1.0f;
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

// ===================================================================== 2. rebond avancé

TEST_CASE("Enemy shots: bounces ricochet off the walls, their speed × bounceSpeed each time, then they burst") {
    ShotRoom r;
    r.placePlayer(200.0f);
    Enemy* e = r.spawn(idleShooter(), {700.0f, kFloor});
    r.launch(e, Json{{"type", "projectile"}, {"bounces", 2}, {"bounceSpeed", 0.5}}, {900.0f, 680.0f}, {300.0f, 0.0f}, 40.0f);
    r.step();
    CHECK(r.shots().size() == 1);
    std::vector<float> speeds;
    float last = 300.0f;
    CHECK(r.until(
        [&] {
            if (r.shots().empty()) return true;
            const float vx = r.shots().front()->vel.x;
            if ((vx > 0.0f) != (last > 0.0f)) speeds.push_back(vx);
            last = vx;
            return false;
        },
        30.0f));
    CHECK(speeds.size() == 2);  // two ricochets, then it burst on the third wall
    if (speeds.size() == 2) {
        CHECK(std::abs(speeds[0] + 150.0f) < 1.0f);  // back to the left at half its speed
        CHECK(std::abs(speeds[1] - 75.0f) < 1.0f);
    }
}

TEST_CASE("Enemy shots: a grenade hops lower and lower along the floor (bounceDamping), then lies down") {
    ShotRoom r;
    r.placePlayer(200.0f);
    Enemy* e = r.spawn(idleShooter(), {1300.0f, kFloor});
    r.launch(e, Json{{"type", "arc"}, {"gravity", 600}, {"fuse", 4}, {"bounces", 6}, {"bounceDamping", 0.5}}, {600.0f, 700.0f},
             {60.0f, 0.0f});
    r.step();
    std::vector<float> rebounds;
    float lastVy = 0.0f;
    CHECK(r.until(
        [&] {
            const auto s = r.shots();
            if (s.empty()) return true;
            if (lastVy > 0.0f && s.front()->vel.y < 0.0f) rebounds.push_back(-s.front()->vel.y);
            lastVy = s.front()->vel.y;
            return s.front()->st.resting;
        },
        4.0f));
    CHECK(rebounds.size() >= 2);
    for (size_t i = 1; i < rebounds.size(); ++i) CHECK(rebounds[i] < rebounds[i - 1] * 0.6f);
    CHECK(!r.shots().empty() && r.shots().front()->st.resting);
}

TEST_CASE("Enemy shots: falling, a grenade lands on a platform's top") {
    ShotRoom r({Rect{560.0f, 700.0f, 120.0f, 16.0f}});
    r.placePlayer(200.0f);
    Enemy* e = r.spawn(idleShooter(), {1300.0f, kFloor});
    r.launch(e, Json{{"type", "arc"}, {"gravity", 600}, {"fuse", 3}}, {620.0f, 600.0f}, {0.0f, 0.0f});
    CHECK(r.until([&] { return !r.shots().empty() && r.shots().front()->st.resting; }, 2.0f));
    CHECK(!r.shots().empty() && std::abs(r.shots().front()->pos.y - 700.0f) < 8.0f);  // on the ledge, not the floor
}

TEST_CASE("Enemy shots: Nova's blow parries a shot that bounces on her attacks, back at its shooter") {
    ShotRoom r;
    r.placePlayer(300.0f);
    Enemy* e = r.spawn(Json{{"type", "projectile"}, {"projectileSpeed", 140}, {"telegraph", 0.2}, {"bounceOnPlayerAttack", true}},
                       {560.0f, kFloor});
    const int hp = r.p().health;
    const float enemyHp = e->hp();
    e->forceAttack(*r.w, "shot");
    bool struck = false, parried = false;
    CHECK(r.until(
        [&] {
            for (const Projectile& q : r.w->projectiles()) parried = parried || (q.alive && q.fromPlayer && q.reflected);
            return parried;
        },
        3.0f,
        [&] {
            const auto s = r.shots();
            if (!struck && !s.empty() && std::abs(s.front()->pos.x - r.p().center().x) < 30.0f) {
                struck = true;
                return pressAttack();
            }
            return PlayerInput{};
        }));
    CHECK(parried);
    CHECK(r.until([&] { return e->hp() < enemyHp; }, 3.0f));  // it hurt its shooter
    CHECK(r.p().health == hp);
}

// ===================================================================== 3. fragmentation

TEST_CASE("Enemy shots: a split shot bursts into plain fragments, away from the wall it hits") {
    ShotRoom r;
    r.placePlayer(200.0f);
    Enemy* e = r.spawn(idleShooter(), {700.0f, kFloor});
    r.launch(e, Json{{"type", "projectile"}, {"damage", 2}, {"split", 5}, {"splitSpeed", 120}, {"splitDamage", 1}},
             {1300.0f, 680.0f}, {300.0f, 0.0f});
    r.step();  // in flight
    CHECK(r.until([&] { return r.shots().empty(); }, 2.0f));
    r.step();
    int fragments = 0;
    for (const Projectile& q : r.w->projectiles()) {
        if (!q.alive || q.fromPlayer || q.clip != "shard_small") continue;
        ++fragments;
        CHECK(!q.rules);           // plain shots: one level only
        CHECK(q.vel.x < 0.0f);     // away from the right wall
        CHECK(std::abs(q.vel.length() - 120.0f) < 1.0f);
        CHECK(q.damage == 1.0f);
    }
    CHECK(fragments == 5);
}

TEST_CASE("Enemy shots: at the end of its life a split shot bursts all around") {
    ShotRoom r;
    r.placePlayer(200.0f);
    Enemy* e = r.spawn(idleShooter(), {700.0f, kFloor});
    r.launch(e, Json{{"type", "projectile"}, {"split", 4}, {"splitProjectile", "drone_bolt"}}, {900.0f, 650.0f}, {100.0f, 0.0f}, 0.3f);
    r.step();  // in flight
    CHECK(r.until([&] { return r.shots().empty(); }, 1.0f));
    r.step();
    Vec2 sum;
    int n = 0;
    for (const Projectile& q : r.w->projectiles())
        if (q.alive && !q.fromPlayer && q.clip == "drone_bolt") {
            sum += q.vel;
            ++n;
        }
    CHECK(n == 4);
    CHECK(sum.length() < 1.0f);  // evenly round
}

// ===================================================================== 4. boomerang

TEST_CASE("Enemy shots: a boomerang goes out to its range, comes back to its shooter, hurts on both legs") {
    ShotRoom r;
    r.placePlayer(700.0f);
    Enemy* e = r.spawn(Json{{"type", "projectile"}, {"range", 600}, {"telegraph", 0.2}, {"projectileSpeed", 240}, {"boomerang", true}},
                       {960.0f, kFloor});
    const int hp = r.p().health;
    e->forceAttack(*r.w, "shot");
    CHECK(r.until([&] { return !r.shots().empty(); }, 2.0f));
    const Vec2 home = r.shots().front()->st.home;
    float farthest = 0.0f;
    bool out = false, back = false;
    CHECK(r.until(
        [&] {
            const auto s = r.shots();
            if (s.empty()) return true;
            farthest = std::max(farthest, distance(s.front()->pos, home));
            out = out || s.front()->st.hitOut;
            back = back || s.front()->st.hitBack;
            return false;
        },
        8.0f));
    CHECK(std::abs(farthest - 600.0f) < 6.0f);  // its range, then back
    CHECK(out);
    CHECK(back);
    CHECK(r.p().health == hp - 2);  // hurt on its way out and on its way back (1.5 s apart at least)
}

// ===================================================================== 5. mine de proximité

namespace {
Json mineShot() { return Json{{"type", "arc"}, {"gravity", 600}, {"mine", true}, {"armSeconds", 0.5}, {"triggerRadius", 30}}; }
}  // namespace

TEST_CASE("Enemy shots: a mine lies on the ground, arms, then Nova in its ring sets it off") {
    ShotRoom r;
    r.placePlayer(410.0f);  // right by where it lands
    Enemy* e = r.spawn(idleShooter(), {1300.0f, kFloor});
    const int hp = r.p().health;
    r.launch(e, mineShot(), {440.0f, 720.0f}, {0.0f, 0.0f});
    CHECK(r.until([&] { return !r.shots().empty() && r.shots().front()->st.resting; }, 2.0f));
    // Arming: never set off, never hurting to the touch, however near.
    float armed = 0.0f;
    CHECK(r.until(
        [&] {
            const auto s = r.shots();
            CHECK(!s.empty());
            if (s.empty()) return true;
            CHECK(s.front()->st.trigger < 0.0f || s.front()->st.arm <= 0.0f);
            return s.front()->st.arm <= 0.0f;
        },
        1.0f));
    CHECK(r.p().health == hp);
    // Armed, Nova inside its ring: set off at once, it blows 0.3 s later.
    r.step();
    CHECK(!r.shots().empty() && r.shots().front()->st.trigger > 0.0f);
    CHECK(r.until([&] {
        armed += kDt;
        return r.shots().empty();
    }, 1.0f));
    CHECK(std::abs(armed - 0.3f) < 0.03f);
    CHECK(r.p().health < hp);  // she stood in its blast
}

TEST_CASE("Enemy shots: a mine nobody comes near stays, then goes out harmless") {
    ShotRoom r;
    r.placePlayer(150.0f);
    Enemy* e = r.spawn(idleShooter(), {1300.0f, kFloor});
    const int hp = r.p().health;
    r.launch(e, mineShot(), {700.0f, 720.0f}, {0.0f, 0.0f});
    CHECK(r.until([&] { return !r.shots().empty() && r.shots().front()->st.resting; }, 2.0f));
    for (int i = 0; i < 120 * 5; ++i) r.step();
    CHECK(r.shots().size() == 1);  // still there, armed
    CHECK(r.until([&] { return r.shots().empty(); }, 12.0f));
    CHECK(r.p().health == hp);
}

// ===================================================================== 6. trajectoire ondulée

TEST_CASE("Enemy shots: a wave shot swings across its flight, a sine of its amplitude and frequency") {
    ShotRoom r;
    r.placePlayer(150.0f);
    Enemy* e = r.spawn(idleShooter(), {1300.0f, kFloor});
    r.launch(e, Json{{"type", "projectile"}, {"wave", 20}, {"waveFrequency", 1}}, {500.0f, 660.0f}, {100.0f, 0.0f});
    r.step();
    float lo = 0.0f, hi = 0.0f;
    for (int i = 1; i < 120; ++i) {
        const auto s = r.shots();
        CHECK(s.size() == 1);
        if (s.empty()) break;
        const float t = s.front()->age;
        const float dy = s.front()->pos.y - 660.0f;
        CHECK(std::abs(dy - 20.0f * std::sin(2.0f * kPi * t)) < 0.2f);
        CHECK(std::abs(s.front()->pos.x - (500.0f + 100.0f * t)) < 0.2f);  // its straight flight goes on
        CHECK(std::abs(s.front()->st.base.y - 660.0f) < 0.2f);
        lo = std::min(lo, dy);
        hi = std::max(hi, dy);
        r.step();
    }
    CHECK(hi > 19.5f);
    CHECK(lo < -19.5f);
}

// ===================================================================== 7. accélération

TEST_CASE("Enemy shots: an accelerating shot speeds up from a slow start to its top speed") {
    ShotRoom r;
    r.placePlayer(150.0f);
    Enemy* e = r.spawn(idleShooter(), {1300.0f, kFloor});
    r.launch(e, Json{{"type", "projectile"}, {"accel", 300}, {"maxSpeed", 200}}, {300.0f, 660.0f}, {50.0f, 0.0f});
    for (int i = 0; i < 30; ++i) r.step();  // 0.25 s
    CHECK(!r.shots().empty() && std::abs(r.shots().front()->vel.x - 125.0f) < 3.0f);
    for (int i = 0; i < 90; ++i) r.step();  // 1 s: capped
    CHECK(!r.shots().empty() && std::abs(r.shots().front()->vel.x - 200.0f) < 0.01f);
}

TEST_CASE("Enemy shots: a braking shot stops, hangs in the air, then bursts into its fragments") {
    ShotRoom r;
    r.placePlayer(150.0f);
    Enemy* e = r.spawn(idleShooter(), {1300.0f, kFloor});
    r.launch(e, Json{{"type", "projectile"}, {"accel", -400}, {"split", 4}}, {600.0f, 660.0f}, {200.0f, 0.0f}, 2.0f);
    for (int i = 0; i < 120; ++i) r.step();  // 1 s
    CHECK(r.shots().size() == 1);
    if (r.shots().empty()) return;
    const Projectile* s = r.shots().front();
    CHECK(s->st.hanging);
    CHECK(s->vel.lengthSq() == 0.0f);
    CHECK(std::abs(s->pos.x - 650.0f) < 2.0f);  // 200 × 0.5 - 400 × 0.5² / 2
    CHECK(std::abs(s->pos.y - 660.0f) < 0.01f);
    CHECK(r.until([&] { return r.shots().empty(); }, 1.5f));
    r.step();
    int fragments = 0;
    for (const Projectile& q : r.w->projectiles()) fragments += q.alive && q.clip == "shard_small" ? 1 : 0;
    CHECK(fragments == 4);
}

// ===================================================================== 8. traînée dangereuse

TEST_CASE("Enemy shots: a trail leaves patches along the path that last their time and hurt Nova inside") {
    ShotRoom r;
    r.placePlayer(150.0f);
    Enemy* e = r.spawn(idleShooter(), {1300.0f, kFloor});
    // Low over the floor, through where Nova will walk.
    r.launch(e, Json{{"type", "projectile"}, {"trail", "ice"}, {"trailDuration", 3}, {"trailSpacing", 20}, {"trailDamage", 1}},
             {300.0f, 792.0f}, {200.0f, 0.0f}, 1.0f);
    for (int i = 0; i < 120; ++i) r.step();
    const auto& trails = r.w->hazards().trails();
    CHECK(trails.size() >= 9);  // 200 px of flight, a patch every 20 px
    for (size_t i = 1; i < trails.size(); ++i) CHECK(std::abs(trails[i].at.x - trails[i - 1].at.x - 20.0f) < 2.5f);
    // Nova walks into them: slowed (ice) and hurt.
    const int hp = r.p().health;
    CHECK(r.until([&] { return r.p().health < hp; }, 2.0f, [] { return runTo(1.0f); }));
    CHECK(r.p().slowed());
    // They last their time, then go.
    for (int i = 0; i < 120 * 3; ++i) r.step();
    CHECK(r.w->hazards().trails().empty());
}

// ===================================================================== 9. traversant

TEST_CASE("Enemy shots: a piercing shot hurts Nova and flies on, through the walls with pierceWalls") {
    ShotRoom r;
    r.placePlayer(1000.0f);
    Enemy* e = r.spawn(idleShooter(), {200.0f, kFloor});
    const int hp = r.p().health;
    r.launch(e, Json{{"type", "projectile"}, {"pierce", 1}, {"pierceWalls", true}}, {800.0f, 789.0f}, {300.0f, 0.0f}, 3.0f);
    CHECK(r.until([&] { return r.p().health < hp; }, 2.0f));
    CHECK(r.shots().size() == 1);  // on through her
    CHECK(r.until([&] { return r.shots().empty() || r.shots().front()->pos.x > 1450.0f; }, 2.0f));
    CHECK(r.shots().size() == 1);  // and through the wall (x 1400)
    CHECK(r.p().health == hp - 1);  // never the same player twice
}

TEST_CASE("Enemy shots: rules that cannot go together are refused, with their reason") {
    ContentDatabase& content = shotContent();
    const EnemyRefs refs = EnemyRefs::ofGame(content);
    auto check = [&](const Json& attack) {
        Json d = {{"format", "cosmic.enemy"}, {"id", "tir_test"}, {"name", "Tir"}, {"animation", "animations/glowmite.json"},
                  {"attacks", Json::array({attack})}};
        EnemyCheck c;
        checkEnemyDefinition(refs, d.dump(2), c);
        return c.summary(10);
    };
    CHECK(check(Json{{"id", "a"}, {"type", "projectile"}, {"pierceWalls", true}, {"fuse", 2}}).find("attacks[0].pierceWalls : incompatible") !=
          std::string::npos);
    CHECK(check(Json{{"id", "a"}, {"type", "projectile"}, {"boomerang", true}, {"mine", true}}).find("attacks[0].boomerang : incompatible") !=
          std::string::npos);
    CHECK(check(Json{{"id", "a"}, {"type", "projectile"}, {"pierceWalls", true}, {"pierce", 2}}).empty());
}

// ===================================================================== 10. orbitaux avant tir

TEST_CASE("Enemy shots: orbiting shots circle their shooter, spread evenly, then fly at Nova") {
    ShotRoom r;
    r.placePlayer(300.0f);
    Enemy* e = r.spawn(Json{{"type", "projectile"}, {"count", 3}, {"telegraph", 0.2}, {"projectileSpeed", 200}, {"orbitFirst", 1.0},
                            {"orbitRadius", 30}},
                       {900.0f, kFloor});
    e->forceAttack(*r.w, "shot");
    CHECK(r.until([&] { return r.shots().size() == 3; }, 2.0f));
    for (int i = 0; i < 60; ++i) r.step();  // half its orbit
    auto s = r.shots();
    CHECK(s.size() == 3);
    if (s.size() != 3) return;
    for (const Projectile* q : s) CHECK(std::abs(distance(q->pos, e->center()) - 30.0f) < 0.5f);
    const float gap = std::abs(std::remainder(s[1]->st.angle - s[0]->st.angle, 2.0f * kPi));
    CHECK(std::abs(gap - 2.0f * kPi / 3.0f) < 0.01f);
    CHECK(r.until([&] { return r.shots().size() == 3 && r.shots().front()->st.orbit <= 0.0f; }, 1.0f));
    for (const Projectile* q : r.shots()) {
        CHECK(q->vel.x < 0.0f);  // at Nova, on the left
        CHECK(std::abs(q->vel.length() - 200.0f) < 0.5f);
    }
}

// ===================================================================== 11. destructible

TEST_CASE("Enemy shots: Nova shoots a destructible shot down in its hits, it pops harmless") {
    ShotRoom r;
    r.placePlayer(300.0f);
    Enemy* e = r.spawn(idleShooter(), {1300.0f, kFloor});
    const int hp = r.p().health;
    // Hanging still in front of her (a destructible that also splits: popped, it never does).
    const Vec2 at = r.p().center() + Vec2{14.0f, 0.0f};
    r.launch(e, Json{{"type", "projectile"}, {"shotHp", 2}, {"split", 4}}, at, {0.0f, 0.0f}, 10.0f);
    r.step();
    CHECK(r.shots().size() == 1 && r.shots().front()->st.hp == 2);
    r.p().facing = 1.0f;
    r.step(pressAttack());
    CHECK(r.until([&] { return !r.shots().empty() && r.shots().front()->st.hp == 1; }, 0.3f));
    for (int i = 0; i < 60; ++i) r.step();
    r.p().facing = 1.0f;
    r.step(pressAttack());
    CHECK(r.until([&] { return r.shots().empty(); }, 0.3f));
    r.step();
    for (const Projectile& q : r.w->projectiles()) CHECK(!(q.alive && q.clip == "shard_small"));  // no fragments
    CHECK(r.p().health == hp);
}

TEST_CASE("Enemy shots: one of Nova's shots is spent on a destructible shot") {
    ShotRoom r;
    r.placePlayer(200.0f);
    Enemy* e = r.spawn(idleShooter(), {1300.0f, kFloor});
    r.launch(e, Json{{"type", "projectile"}, {"shotHp", 1}}, {700.0f, 660.0f}, {0.0f, 0.0f}, 10.0f);
    Projectile mine;
    mine.pos = mine.prevPos = {600.0f, 660.0f};
    mine.vel = {300.0f, 0.0f};
    mine.fromPlayer = true;
    mine.type = DamageType::ChargeShot;
    mine.clip = "charge_shot";
    mine.life = 2.0f;
    r.w->spawnProjectile(mine);
    CHECK(r.until([&] { return r.shots().empty(); }, 1.0f));
    bool mineAlive = false;
    for (const Projectile& q : r.w->projectiles()) mineAlive = mineAlive || (q.alive && q.fromPlayer);
    CHECK(!mineAlive);  // spent on it
}

// ===================================================================== 12. collant

TEST_CASE("Enemy shots: a sticky shot sticks to the ceiling, stays its time, then drops and bursts below") {
    ShotRoom r;
    r.placePlayer(200.0f);
    Enemy* e = r.spawn(idleShooter(), {1300.0f, kFloor});
    r.launch(e, Json{{"type", "projectile"}, {"sticky", 1.0}}, {700.0f, 700.0f}, {0.0f, -300.0f});
    CHECK(r.until([&] { return !r.shots().empty() && r.shots().front()->st.stuck >= 0.0f; }, 1.0f));
    const Vec2 at = r.shots().front()->pos;
    CHECK(at.y < 570.0f);  // on the ceiling (its bottom at 560)
    for (int i = 0; i < 100; ++i) r.step();  // 0.83 s: still stuck
    CHECK(r.shots().size() == 1 && r.shots().front()->pos == at && r.shots().front()->vel.lengthSq() == 0.0f);
    float lowest = at.y;
    CHECK(r.until(
        [&] {
            if (r.shots().empty()) return true;
            lowest = std::max(lowest, r.shots().front()->pos.y);
            return false;
        },
        2.0f));
    CHECK(lowest > 780.0f);  // it fell to the floor, and burst there
}

TEST_CASE("Enemy shots: a sticky grenade stays stuck until its fuse blows") {
    ShotRoom r;
    r.placePlayer(200.0f);
    Enemy* e = r.spawn(idleShooter(), {1300.0f, kFloor});
    r.launch(e, Json{{"type", "projectile"}, {"sticky", 0.5}, {"fuse", 1.5}, {"explosionRadius", 30}}, {1300.0f, 660.0f},
             {300.0f, 0.0f});
    CHECK(r.until([&] { return !r.shots().empty() && r.shots().front()->st.stuck >= 0.0f; }, 1.0f));
    const Vec2 at = r.shots().front()->pos;
    CHECK(at.x > 1390.0f);  // on the right wall
    float age = 0.0f;
    CHECK(r.until(
        [&] {
            if (r.shots().empty()) return true;
            CHECK(r.shots().front()->pos == at);  // never drops
            age = r.shots().front()->age;
            return false;
        },
        2.0f));
    CHECK(std::abs(age - 1.5f) < 0.02f);
}

// ===================================================================== the demonstration entities

TEST_CASE("Enemy shots: the demonstration entities follow every rule, and each attack fires its behaviours the same twice") {
    // tests/data/enemy_shots: the packages of tools/assetgen/characters/demo_shooters.py (« Grenadier », « Lanceur de
    // lames », « Semeur de mines », « Tourelle à fragmentation »), as an administrator imports them.
    const fs::path dir = Paths::dataDir().parent_path() / "tests" / "data" / "enemy_shots";
    if (!fs::exists(dir)) return;  // an installation without the tests' data
    const EnemyRefs refs = EnemyRefs::ofGame(shotContent());
    int packages = 0, attacks = 0;
    for (const char* id : {"grenadier", "lanceur_lames", "semeur_mines", "tourelle_fragmentation"}) {
        std::string error;
        auto files = readEnemyPackage(dir / (std::string(id) + ".cenemy"), &error);
        CHECK(files.has_value());
        if (!files) continue;
        const EnemyCheck c = checkEnemyPackage(refs, *files);
        if (!c.ok()) std::cout << "       " << id << " : " << c.summary() << "\n";
        CHECK(c.ok());
        ++packages;
        for (const AttackDef& a : c.def.attacks) {
            CHECK((a.shot.any() || a.bounces > 0));
            auto run = [&]() {
                ShotRoom r;
                r.placePlayer(420.0f);
                EnemyDefinition one = c.def;
                one.animation = "animations/glowmite.json";  // its shots are what is played here, not its sheet
                one.attacks = {a};
                one.attacks[0].cooldown = 60.0f;
                Enemy* e = r.w->spawnEnemy(one, {700.0f, one.flying ? kFloor - 60.0f : kFloor}, true);
                r.step();
                CHECK(e->forceAttack(*r.w, a.id));
                bool fired = false;
                for (int i = 0; i < 120 * 4; ++i) {
                    r.step();
                    fired = fired || !r.shots().empty();
                }
                CHECK(fired);
                return simulationStateHash(*r.w);
            };
            CHECK(run() == run());
            ++attacks;
        }
    }
    CHECK(packages == 4);
    CHECK(attacks == 9);
}

TEST_CASE("Enemy shots: a fuse plays the same twice") {
    CHECK(runDigest(grenade(), 300.0f, 560.0f, 400) == runDigest(grenade(), 300.0f, 560.0f, 400));
}
