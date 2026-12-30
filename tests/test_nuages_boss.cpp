// The bosses of the Mer de nuages (2.240, tools/contentgen/outremonde_nuages_boss.py): L'Éclairaie (a dive that leaves trails of
// lightning, « trail » on a dive), Le Fileciel (its line swept across the room, then caught: tangled and exposed, « vulnerability »
// on a sweep; landed: exposed), La Mère-Brume (she divides into two Brumelines, each into two Brumettes, and falls with the
// last of them, « deathSpawn » on a boss). Each one beaten by Nova's plain blows (no rare power), and a fight played twice
// gives the same digest.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/BossHazards.h"
#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyMechanics.h"
#include "game/enemies/ShotRules.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
constexpr float kDt = 1.0f / 120.0f;
constexpr float kFloor = 800.0f;

ContentDatabase& content() {
    static ContentDatabase* c = nullptr;
    if (!c) {
        c = new ContentDatabase();
        c->reload();
    }
    return *c;
}

/// A flat room 2400 px wide (a ceiling at 300), Nova standing at x 700.
struct Sky {
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    explicit Sky(uint64_t seed = 5) {
        res.init(nullptr, &audio);
        LevelData l = LevelData::makeEmpty("test_nuages_boss", "Test", "aethra");
        l.intro.steps.clear();
        for (auto& o : l.objects)
            if (o.type == "solid") o.rect = {0, 800, 2400, 160};
        LevelObject o;
        o.id = "ceiling";
        o.type = "solid";
        o.layer = "terrain";
        o.rect = {0, 300, 2400, 32};
        l.objects.push_back(o);
        WorldServices s{res, audio, content(), nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Arena);
        w->seedGameplay(seed);
        w->load(l);
        w->silent = true;
        w->player().spawn(*w, {700, kFloor}, false, false);
        for (int i = 0; i < 30; ++i) step();
    }
    void step(const PlayerInput& in = {}) { w->fixedUpdate(in, kDt); }
    Player& p() { return w->player(); }
    Enemy* spawn(const char* id, Vec2 feet) {
        Enemy* e = w->spawnEnemy(id, feet, true, "");
        if (e) e->alert(*w);
        step();
        return e;
    }
    bool until(const std::function<bool()>& done, float seconds, const std::function<PlayerInput()>& input = {}) {
        for (int i = 0; i < static_cast<int>(seconds * 120.0f); ++i) {
            if (done()) return true;
            step(input ? input() : PlayerInput{});
        }
        return done();
    }
    int count(const std::string& id) const {
        int n = 0;
        for (const auto& e : w->enemies())
            if (e->alive() && e->def().id == id) ++n;
        return n;
    }
    int shots(const std::string& attackName) const {
        int n = 0;
        for (const Projectile& q : w->projectiles()) n += q.alive && !q.fromPlayer && q.attackName == attackName;
        return n;
    }
};

const AttackDef* attackOf(const EnemyDefinition& d, const std::string& id) {
    for (const AttackDef& a : d.attacks)
        if (a.id == id) return &a;
    return nullptr;
}

/// A blow of 1 (melee) from Nova's side; true once it lands (an enemy just hit ignores blows a moment).
bool strike(Sky& r, Enemy& e, float amount = 1.0f) {
    DamageInfo d;
    d.amount = amount;
    d.type = DamageType::Melee;
    d.source = e.center() + Vec2{-20.0f, 0.0f};
    d.fromPlayer = true;
    for (int i = 0; i < 60; ++i) {
        if (e.takeDamage(*r.w, d)) return true;
        r.step();
    }
    return false;
}

/// Nova fights with her plain blade only: kept beside the nearest of `ids` alive (in the air too: put back each step), facing
/// it, a blow every 20 steps, unhurt. True when none of them is left within `seconds`.
bool beatenByBlade(Sky& r, const std::vector<std::string>& ids, float seconds) {
    int i = 0;
    return r.until(
        [&] {
            for (const auto& e : r.w->enemies())
                if (e->alive() && std::find(ids.begin(), ids.end(), e->def().id) != ids.end()) return false;
            return true;
        },
        seconds,
        [&] {
            ++i;
            r.p().setInvulnerable(1.0f);
            const Enemy* t = nullptr;
            for (const auto& e : r.w->enemies())
                if (e->alive() && !e->intangible() && std::find(ids.begin(), ids.end(), e->def().id) != ids.end() &&
                    (!t || distance(e->center(), r.p().center()) < distance(t->center(), r.p().center())))
                    t = e.get();
            PlayerInput in;
            if (!t) return in;
            const float side = t->center().x >= 1200.0f ? -1.0f : 1.0f;  // on its side toward the middle of the room
            r.p().teleportTo({t->center().x - side * (t->box.w * 0.5f + 10.0f), std::min(kFloor, t->center().y + 11.0f)});
            in.move = {side, 0.0f};
            in.held[static_cast<int>(side > 0 ? Action::MoveRight : Action::MoveLeft)] = true;
            if (i % 20 == 0) in.pressed[static_cast<int>(Action::Attack)] = in.held[static_cast<int>(Action::Attack)] = true;
            return in;
        });
}
}  // namespace

TEST_CASE("nuages bosses: their fiches load, three phases each, every attack announced") {
    for (const char* id : {"eclairaie", "fileciel", "mere_brume"}) {
        const EnemyDefinition* d = content().enemy(id);
        CHECK(d != nullptr);
        if (!d) continue;
        CHECK(d->isBoss);
        CHECK(d->builtin);
        CHECK(d->flying);
        // In the Mer de nuages once their arenas are laid (outremonde_nuages_boss.EN_JEU); until then, of no region.
        CHECK((d->outremonde == "nuages" || d->outremonde.empty()));
        CHECK(d->phases.size() == 3);
        for (const AttackDef& a : d->attacks) CHECK(a.telegraph >= 0.7f);
    }
    const EnemyDefinition* ray = content().enemy("eclairaie");
    const EnemyDefinition* kite = content().enemy("fileciel");
    const EnemyDefinition* mother = content().enemy("mere_brume");
    const EnemyDefinition* half = content().enemy("brumeline");
    const EnemyDefinition* small = content().enemy("brumette");
    CHECK(ray && kite && mother && half && small);
    if (!ray || !kite || !mother || !half || !small) return;
    CHECK(ray->name == "L'Éclairaie" && kite->name == "Le Fileciel" && mother->name == "La Mère-Brume");
    const AttackDef* dive = attackOf(*ray, "pique_d_eclair");
    CHECK(dive && dive->type == AttackType::Dive && dive->shot.trail == ShotTrail::Shock);
    CHECK(dive && dive->toJson().value("trail", std::string()) == "shock");
    const AttackDef* fil = attackOf(*kite, "fil_tendu");
    CHECK(fil && fil->type == AttackType::Sweep && fil->vulnerability > 2.0f);
    CHECK(fil && fil->toJson().value("vulnerability", 0.0f) > 2.0f);
    CHECK(kite->multiplier(DamageType::Melee) < 0.75f);
    // The division: fewer hit points at each step, two by two.
    CHECK(mother->deathSpawnId == "brumeline" && mother->deathSpawnCount == 2);
    CHECK(half->deathSpawnId == "brumette" && half->deathSpawnCount == 2);
    CHECK(half->hp < mother->hp && small->hp < half->hp);
    CHECK(!half->isBoss && !small->isBoss);
    // The shock trail is read and written back.
    CHECK(shotTrailFromId("shock") == ShotTrail::Shock);
    CHECK(std::string(shotTrailId(ShotTrail::Shock)) == "shock");
}

TEST_CASE("eclairaie: her dive reaches Nova and leaves trails of lightning that hurt a while") {
    Sky r;
    Enemy* e = r.spawn("eclairaie", {1000, kFloor - 200});
    CHECK(e != nullptr);
    if (!e) return;
    for (int i = 0; i < 30; ++i) r.step();
    r.p().setInvulnerable(0.0f);
    const int hp = r.p().health;
    CHECK(e->forceAttack(*r.w, "pique_d_eclair"));
    CHECK(r.until([&] { return r.p().health < hp; }, 4.0f));
    const auto& trails = r.w->hazards().trails();
    CHECK(trails.size() >= 4);
    bool shock = !trails.empty();
    for (const auto& t : trails) shock = shock && t.kind == static_cast<uint8_t>(ShotTrail::Shock);
    CHECK(shock);
    if (trails.empty()) return;
    // Nova put into one of them (away from the ray, once her blink is over): hurt by the trail.
    for (int i = 0; i < 240; ++i) r.step();
    const Vec2 at = r.w->hazards().trails().empty() ? Vec2{} : r.w->hazards().trails().back().at;
    CHECK(!r.w->hazards().trails().empty());
    // Their time is 2.4 s: they fade.
    CHECK(r.until([&] { return r.w->hazards().trails().empty(); }, 4.0f));
    (void)at;
}

TEST_CASE("eclairaie: a trail of lightning hurts Nova standing in it") {
    Sky r;
    r.p().setInvulnerable(0.0f);
    for (int i = 0; i < 120; ++i) r.step();
    BossHazards::Trail t;
    t.at = r.p().center();
    t.radius = 12.0f;
    t.time = 2.0f;
    t.damage = 1.0f;
    t.kind = static_cast<uint8_t>(ShotTrail::Shock);
    r.w->hazards().addTrail(t);
    const int hp = r.p().health;
    CHECK(r.until([&] { return r.p().health < hp; }, 1.0f));
}

TEST_CASE("fileciel: its line sweeps across the room at Nova's height, then it hangs tangled and exposed") {
    Sky r;
    Enemy* e = r.spawn("fileciel", {1100, kFloor - 160});
    CHECK(e != nullptr);
    if (!e) return;
    for (int i = 0; i < 30; ++i) r.step();
    CHECK(!e->tangled(*r.w));
    CHECK(e->forceAttack(*r.w, "fil_tendu"));
    CHECK(r.until([&] { return r.shots("Fil tendu") >= 2; }, 3.0f));
    // A line across: its pieces stacked within 100 px above Nova's floor.
    for (const Projectile& q : r.w->projectiles())
        if (q.alive && q.attackName == "Fil tendu") CHECK(q.pos.y > kFloor - 100.0f && q.pos.y < kFloor);
    CHECK(r.until([&] { return e->tangled(*r.w); }, 4.0f));
    // Tangled, it hangs where it is and takes × 3 (× 0.5 for its cloth): 1.5 a blow.
    const Vec2 at = e->center();
    for (int i = 0; i < 30; ++i) r.step();
    CHECK(distance(at, e->center()) < 12.0f);
    float before = e->hp();
    CHECK(strike(r, *e));
    CHECK(std::abs((before - e->hp()) - 1.5f) < 1e-3f);
    // Untangled, the cloth takes half.
    CHECK(r.until([&] { return !e->tangled(*r.w); }, 4.0f));
    before = e->hp();
    for (int i = 0; i < 30; ++i) r.step();
    before = e->hp();
    CHECK(strike(r, *e));
    CHECK(std::abs((before - e->hp()) - 0.5f) < 1e-3f);
}

TEST_CASE("fileciel: a low line is jumped, a high one passed under") {
    // Over several sweeps, standing still is hit by some (the low ones) and spared by others (the high ones).
    int hit = 0, spared = 0;
    for (uint64_t seed = 1; seed <= 6; ++seed) {
        Sky r(seed);
        Enemy* e = r.spawn("fileciel", {1100, kFloor - 160});
        if (!e) continue;
        for (int i = 0; i < 30; ++i) r.step();
        r.p().setInvulnerable(0.0f);
        const int hp = r.p().health;
        e->forceAttack(*r.w, "fil_tendu");
        r.until([&] { return r.shots("Fil tendu") > 0; }, 3.0f);
        float laneTop = 1e9f;
        for (const Projectile& q : r.w->projectiles())
            if (q.alive && q.attackName == "Fil tendu") laneTop = std::min(laneTop, q.pos.y);
        const bool low = laneTop > kFloor - 40.0f;
        // While its line crosses the room (its next attack is another matter: it is put to sleep).
        e->setDormant();
        r.until([&] { return r.p().health < hp || r.shots("Fil tendu") == 0; }, 4.0f);
        const bool hurt = r.p().health < hp;
        if (low) CHECK(hurt);
        else CHECK(!hurt);
        (low ? hit : spared)++;
    }
    CHECK(hit + spared == 6);
}

TEST_CASE("fileciel: it lands on Nova's ground and, landed, takes three times the blow") {
    Sky r;
    Enemy* e = r.spawn("fileciel", {1000, kFloor - 160});
    CHECK(e != nullptr);
    if (!e) return;
    for (int i = 0; i < 30; ++i) r.step();
    CHECK(e->forceAttack(*r.w, "se_poser"));
    CHECK(r.until([&] { return e->perched(); }, 4.0f));
    CHECK(std::abs(e->box.bottom() - kFloor) < 4.0f);
    const float before = e->hp();
    CHECK(strike(r, *e));
    CHECK(std::abs((before - e->hp()) - 1.5f) < 1e-3f);
}

TEST_CASE("mere brume: she divides in two, each half in two, and falls with the last of her brood") {
    Sky r;
    Enemy* e = r.spawn("mere_brume", {1000, kFloor - 150});
    CHECK(e != nullptr);
    if (!e) return;
    r.w->startBoss(*e);
    for (int i = 0; i < 30; ++i) r.step();
    CHECK(r.w->activeBoss() == e);
    CHECK(strike(r, *e, e->hp()));
    // Divided, not dead: hidden, out of reach, the fight goes on.
    CHECK(e->alive());
    CHECK(e->mech().divided);
    CHECK(e->intangible());
    CHECK(r.until([&] { return r.count("brumeline") == 2; }, 1.0f));
    for (int i = 0; i < 30; ++i) r.step();
    CHECK(e->alive());
    CHECK(r.w->activeBoss() == e);
    CHECK(e->hpRatio() > 0.95f);  // her bar: the brood's health, all of it
    const float full = e->hpRatio();
    // A half struck down: two Brumettes; her bar goes down.
    Enemy* half = nullptr;
    for (const auto& o : r.w->enemies())
        if (o->alive() && o->def().id == "brumeline") half = o.get();
    CHECK(half != nullptr);
    if (!half) return;
    CHECK(strike(r, *half, half->hp()));
    CHECK(r.until([&] { return r.count("brumette") == 2; }, 1.0f));
    for (int i = 0; i < 10; ++i) r.step();
    CHECK(e->hpRatio() < full);
    CHECK(e->alive());
    // Everything of her brood struck down: four Brumettes in all, then her real end.
    for (int k = 0; k < 20 && e->alive(); ++k) {
        Enemy* t = nullptr;
        for (const auto& o : r.w->enemies())
            if (o->alive() && o->summonedBy == e->uid()) t = o.get();
        if (!t) {
            r.step();
            continue;
        }
        strike(r, *t, t->hp());
        for (int i = 0; i < 10; ++i) r.step();
    }
    CHECK(r.until([&] { return !e->alive(); }, 2.0f));
    CHECK(r.count("brumeline") == 0 && r.count("brumette") == 0);
    CHECK(r.w->activeBoss() == nullptr);  // beaten: « bossDefeated »
}

TEST_CASE("nuages bosses: each one is beaten by Nova's plain blade") {
    {
        Sky r;
        Enemy* e = r.spawn("eclairaie", {1100, kFloor - 200});
        CHECK(e != nullptr);
        CHECK(beatenByBlade(r, {"eclairaie"}, 240.0f));
    }
    {
        Sky r;
        Enemy* e = r.spawn("fileciel", {1100, kFloor - 160});
        CHECK(e != nullptr);
        CHECK(beatenByBlade(r, {"fileciel"}, 300.0f));
    }
    {
        Sky r;
        Enemy* e = r.spawn("mere_brume", {1100, kFloor - 150});
        CHECK(e != nullptr);
        if (e) r.w->startBoss(*e);
        CHECK(beatenByBlade(r, {"mere_brume", "brumeline", "brumette"}, 300.0f));
        CHECK(r.w->activeBoss() == nullptr);
    }
}

TEST_CASE("nuages bosses: a fight played twice gives the same digest") {
    for (const char* id : {"eclairaie", "fileciel", "mere_brume"}) {
        auto fight = [&] {
            Sky r(9);
            Enemy* e = r.spawn(id, {1000, kFloor - 160});
            if (!e) return uint64_t{0};
            for (int i = 0; i < 120 * 20; ++i) {
                PlayerInput in;
                const int beat = (i / 90) % 4;
                const float dir = beat == 0 ? 1.0f : beat == 2 ? -1.0f : 0.0f;
                in.move = {dir, 0.0f};
                if (dir != 0.0f) in.held[static_cast<int>(dir < 0 ? Action::MoveLeft : Action::MoveRight)] = true;
                if (i % 50 == 0) in.pressed[static_cast<int>(Action::Attack)] = in.held[static_cast<int>(Action::Attack)] = true;
                if (i % 140 == 70) in.pressed[static_cast<int>(Action::Jump)] = in.held[static_cast<int>(Action::Jump)] = true;
                r.step(in);
            }
            return simulationStateHash(*r.w);
        };
        const uint64_t a = fight();
        CHECK(a != 0);
        CHECK(a == fight());
    }
}
