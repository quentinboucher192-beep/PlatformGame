// 2.111 (simulation 22, kZoneClockSimulation): a level plays the same however soon or late each of its parts is
// reached. Every enemy draws its choices from its own stream (seeded from the level's seed and its identity), and
// each zone of the level (between two checkpoints along its route) waits, as the level placed it, until a player
// comes near it, then runs on its own clock (docs/online/REPLAY_FORMAT.md, « Déterminisme »).

#include <cstdio>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/core/Random.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/Entities.h"
#include "game/online/LevelFingerprint.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {

struct ZoneWorld {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;

    explicit ZoneWorld(const std::string& levelId, int rules = kSimulationVersion) {
        content.reload();
        res.init(nullptr, &audio);
        auto level = content.loadLevel(levelId);
        CHECK(level.has_value());
        WorldServices s{res, audio, content, nullptr, 0.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Play);
        w->load(*level);
        w->setSimulationVersion(rules);
        w->seedGameplay(levelSeed(levelId));
    }
    void step(InputFrame f = {}) {
        if (w->cinematic().active() && w->cinematic().skippable()) f.flags |= InputFrame::SkipCinematic;
        stepWorld(*w, f, kSimDt);
    }
    void idle(int steps) {
        for (int i = 0; i < steps; ++i) step();
    }
    Enemy* enemyOf(const std::string& objectId) {
        auto* spawn = dynamic_cast<EnemySpawnEntity*>(w->entity(objectId));
        return spawn ? spawn->enemy(*w) : nullptr;
    }
    std::set<int> awakeZones() const {
        std::set<int> out;
        for (int k = 0; k < w->zones().count(); ++k)
            if (w->zones().zones[static_cast<size_t>(k)].awake) out.insert(k);
        return out;
    }
};

/// Plausible play (the same as tests/test_determinism.cpp): running, jumps, attacks, dashes.
std::vector<InputFrame> scripted(uint64_t seed, int ticks) {
    Random r(seed);
    std::vector<InputFrame> out;
    InputFrame prev, cur;
    int hold = 0;
    for (int i = 0; i < ticks; ++i) {
        if (hold-- <= 0) {
            cur = InputFrame{};
            const float k = r.unit();
            const int dir = k < 0.6f ? 1 : (k < 0.85f ? -1 : 0);
            if (dir > 0) cur.held |= 1u << static_cast<int>(Action::MoveRight);
            if (dir < 0) cur.held |= 1u << static_cast<int>(Action::MoveLeft);
            cur.moveX = static_cast<int8_t>(dir * 127);
            if (r.chance(0.45f)) cur.held |= 1u << static_cast<int>(Action::Jump);
            if (r.chance(0.35f)) cur.held |= 1u << static_cast<int>(Action::Attack);
            if (r.chance(0.08f)) cur.held |= 1u << static_cast<int>(Action::Dash);
            hold = r.rangeInt(4, 40);
        }
        InputFrame f = cur;
        f.pressed = static_cast<uint16_t>(f.held & ~prev.held);
        f.released = static_cast<uint16_t>(prev.held & ~f.held);
        out.push_back(f);
        prev = f;
    }
    return out;
}

struct Fnv {
    uint64_t h = 0xcbf29ce484222325ull;
    void bytes(const void* p, size_t n) {
        const auto* b = static_cast<const unsigned char*>(p);
        for (size_t i = 0; i < n; ++i) {
            h ^= b[i];
            h *= 0x100000001b3ull;
        }
    }
    void f32(float v) { bytes(&v, sizeof v); }
    void u64(uint64_t v) { bytes(&v, sizeof v); }
    void i32(int32_t v) { bytes(&v, sizeof v); }
    void rect(const Rect& r) {
        f32(r.x);
        f32(r.y);
        f32(r.w);
        f32(r.h);
    }
};

/// Everything of the zones `zones` (their enemies with their streams, their objects) and the player.
uint64_t zoneDigest(const GameWorld& w, const std::set<int>& zones, bool withPlayer) {
    Fnv f;
    for (const auto& e : w.enemies()) {
        if (!zones.count(e->zone)) continue;
        f.rect(e->box);
        f.f32(e->vel.x);
        f.f32(e->vel.y);
        f.f32(e->hp());
        f.i32(static_cast<int32_t>(e->state()));
        f.i32(e->phaseIndex());
        f.u64(e->rngState());
    }
    for (const auto& e : w.entities()) {
        if (!zones.count(e->zone)) continue;
        f.rect(e->box);
        f.i32((e->active ? 1 : 0) | (e->removed ? 2 : 0));
    }
    if (withPlayer) {
        const Player& p = w.player();
        f.rect(p.box);
        f.f32(p.vel.x);
        f.f32(p.vel.y);
        f.i32(p.health);
        f.i32(static_cast<int32_t>(p.state()));
    }
    return f.h;
}

/// The arena of Thornwarden in « sylvanox_01 » (after the checkpoint « Sanctuaire »).
constexpr Vec2 kArena{8912.0f + 96.0f, 768.0f - 64.0f};

/// What a run of « sylvanox_01 » gives in the arena of its boss: arrived there at once (`detour` false), or after
/// 20 s at the start, 6 s under the fire of the first sporeflower and its glowmite (they draw from their streams:
/// attacks, aims) and 3 s back at the start (`detour` true). Then the same 20 s of play from the arena.
struct ArenaRun {
    std::set<int> woken;            // the zones that woke as Nova appeared in the arena
    uint64_t atWake = 0;            // their state at that step (nothing of them had moved yet)
    std::vector<uint64_t> fight;    // their state and Nova's, every second of the fight
    std::vector<std::string> moves; // the boss's attacks, in order
    bool detourDrew = false;        // the detour made the sporeflower draw
};

ArenaRun arenaRun(bool detour, int rules, const std::set<int>* watch = nullptr) {
    ZoneWorld s("sylvanox_01", rules);
    ArenaRun out;
    s.step();  // the level's first step, at the start (the enemies placed at the load join the world)
    if (detour) {
        s.idle(20 * 120);
        Enemy* flower = s.enemyOf("o103");
        const uint64_t before = flower ? flower->rngState() : 0;
        s.w->startAt({2760.0f, 768.0f});
        s.idle(6 * 120);
        flower = s.enemyOf("o103");
        out.detourDrew = flower && flower->rngState() != before;
        s.w->startAt({144.0f, 928.0f});
        s.idle(3 * 120);
    }
    const std::set<int> before = s.awakeZones();
    s.w->startAt(kArena);
    s.step();
    for (int k : s.awakeZones())
        if (!before.count(k)) out.woken.insert(k);
    if (watch) out.woken = *watch;  // the rules of 21: no zone ever waits (the same zones watched)
    out.atWake = zoneDigest(*s.w, out.woken, false);
    const auto inputs = scripted(23, 20 * 120);
    std::string last;
    for (size_t i = 0; i < inputs.size(); ++i) {
        s.step(inputs[i]);
        if ((i + 1) % 120 == 0) out.fight.push_back(zoneDigest(*s.w, out.woken, true));
        Enemy* boss = s.enemyOf("o349");  // born again if a fall resets its arena
        if (boss && boss->alive() && boss->currentAttackName() != last) {
            last = boss->currentAttackName();
            if (!last.empty()) out.moves.push_back(last);
        }
    }
    return out;
}

}  // namespace

TEST_CASE("zones: a level's zones follow its checkpoints along the route, the start awake") {
    ZoneWorld s("sylvanox_01");
    const LevelZones& z = s.w->zones();
    CHECK(z.count() == 7);         // 6 checkpoints
    CHECK(z.route.size() == 8u);   // start, 6 checkpoints, exit
    for (size_t k = 1; k < z.route.size(); ++k) CHECK(z.route[k].x > z.route[k - 1].x);  // left to right, in order
    CHECK(z.zones[0].awake);
    for (int k = 1; k < z.count(); ++k) CHECK(!z.zones[static_cast<size_t>(k)].awake);
    // Each element in the zone of the stretch it stands on.
    CHECK(s.w->entity("o186")->zone == 2);  // a moving platform between « Canopée brisée » and « Jardins gardés »
    CHECK(s.w->entity("o364")->zone == 6);  // the last moving platform, after « Dernière ascension »
    CHECK(s.w->entity("o65")->zone == 1);
    Enemy* mite = s.enemyOf("o65");
    Enemy* boss = s.enemyOf("o349");
    CHECK(mite && mite->zone == 1);
    CHECK(boss && boss->zone == 5);
    // A checkpoint, a decor, a door: no zone (they always run).
    CHECK(s.w->entity("o63")->zone == -1);
    // A level without checkpoint is one zone, awake from the start.
    ZoneWorld rush("confins_01");
    CHECK(rush.w->zones().count() == 1);
    CHECK(rush.w->zones().allAwake());
}

TEST_CASE("zones: a zone waits as placed until a player comes near it, its checkpoint touched or jumped over") {
    ZoneWorld s("sylvanox_01");
    LevelEntity* platform = s.w->entity("o186");
    Enemy* sentinel = s.enemyOf("o181");
    CHECK(platform && sentinel);
    if (!platform || !sentinel) return;
    const Rect placed = platform->box;
    const Rect sentinelBox = sentinel->box;
    const uint64_t sentinelStream = sentinel->rngState();
    s.idle(10 * 120);  // 10 s at the start: zone 2 (and every zone after it) waits
    CHECK(!s.w->zones().zones[2].awake);
    CHECK(platform->box.x == placed.x && platform->box.y == placed.y);
    CHECK(sentinel->box.x == sentinelBox.x && sentinel->box.y == sentinelBox.y);
    CHECK(sentinel->rngState() == sentinelStream);
    // Nova high above the checkpoint « Canopée brisée » (o140), never touching it: its zone wakes all the same.
    auto* cp = dynamic_cast<CheckpointEntity*>(s.w->entity("o140"));
    CHECK(cp != nullptr);
    s.w->startAt({3840.0f, 500.0f});
    s.step();
    CHECK(s.w->zones().zones[2].awake);
    CHECK(cp && !cp->activated());
    CHECK(s.w->zones().zones[2].wokeAt > 5.0f);
    // From then on it runs: the platform leaves its place.
    s.idle(2 * 120);
    CHECK(platform->box.x != placed.x || platform->box.y != placed.y);
    // The rules of 21 (a replay of before): everything ran from the load.
    ZoneWorld old("sylvanox_01", 21);
    LevelEntity* p21 = old.w->entity("o186");
    old.idle(2 * 120);
    CHECK(p21 && (p21->box.x != placed.x || p21->box.y != placed.y));
}

TEST_CASE("zones: an enemy's stream comes from its identity, a spawned one's from its spawner's") {
    ZoneWorld s("sylvanox_01");
    Enemy* mite = s.enemyOf("o65");
    Enemy* other = s.enemyOf("o93");  // the same kind of enemy
    CHECK(mite && other);
    if (!mite || !other) return;
    const uint64_t seed = levelSeed("sylvanox_01");
    CHECK(mite->streamKey() == mixKeys(hashBytes("o65", 3), 0));  // its object, its first birth
    Random expected;
    expected.reseed(mixKeys(seed, mite->streamKey()));
    CHECK(mite->rngState() == expected.state());
    CHECK(mite->rngState() != other->rngState());
    // Born again there (an arena's wave, a reset): its next birth, its next stream.
    auto* spawn = dynamic_cast<EnemySpawnEntity*>(s.w->entity("o65"));
    spawn->respawn(*s.w, false);
    Enemy* again = s.enemyOf("o65");
    CHECK(again && again->streamKey() == mixKeys(hashBytes("o65", 3), 1));
    CHECK(again && again->zone == 1);
    // Brought into the world by an enemy (a summon, a split child...): from its key and its rank.
    const uint64_t parentKey = other->streamKey();
    Enemy* first = nullptr;
    Enemy* second = nullptr;
    {
        GameWorld::SpawnerScope scope(*s.w, other);
        first = s.w->spawnEnemy("glowmite", other->box.bottomCenter(), false);
        second = s.w->spawnEnemy("glowmite", other->box.bottomCenter(), false);
    }
    CHECK(first && first->streamKey() == mixKeys(parentKey, 1));
    CHECK(second && second->streamKey() == mixKeys(parentKey, 2));
    CHECK(first && first->zone == other->zone);
    // Brought by nobody (a raid's script): its kind and its rank, no zone.
    Enemy* loose = s.w->spawnEnemy("glowmite", {200.0f, 900.0f}, false);
    CHECK(loose && loose->zone == -1);
    CHECK(loose && loose->streamKey() == mixKeys(mixKeys(hashBytes("glowmite", 8), hashBytes("", 0)), 0));
}

TEST_CASE("zones: a later zone and its boss play the same whatever happened before, however late they are reached") {
    const ArenaRun direct = arenaRun(false, kSimulationVersion);
    const ArenaRun late = arenaRun(true, kSimulationVersion);
    CHECK(late.detourDrew);  // the detour did make an earlier enemy draw
    CHECK(!direct.woken.empty());
    CHECK(direct.woken == late.woken);
    CHECK(direct.woken.count(5) == 1);  // the boss's zone
    CHECK(direct.atWake == late.atWake);
    CHECK(direct.fight.size() == 20u);
    CHECK(direct.fight == late.fight);
    CHECK(!direct.moves.empty());
    CHECK(direct.moves == late.moves);
    std::printf("  combat de Thornwarden : %zu attaques, identiques après un détour de 29 s\n", direct.moves.size());
    // With the rules of 21 (one stream for the whole level, everything running from the load) the same detour
    // changes the zone met and the boss's fight: what the rules of 22 remove.
    const ArenaRun direct21 = arenaRun(false, 21, &direct.woken);
    const ArenaRun late21 = arenaRun(true, 21, &direct.woken);
    CHECK(direct21.fight != late21.fight);
}
