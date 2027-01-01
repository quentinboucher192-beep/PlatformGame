// The lords of the sky of the Mer de nuages (1 January, tools/contentgen/outremonde_nuages_seigneurs.py) and its fauna
// (tools/contentgen/outremonde_nuages_faune.py): all of them fly (the rooms have no floor), the lords afflict Nova up close
// (paralysis, poison, burn) and shoot fast; each lord is beaten by Nova's plain blade, and a fight played twice gives the
// same digest.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <vector>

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
        LevelData l = LevelData::makeEmpty("test_nuages_seigneurs", "Test", "aethra");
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

const std::vector<std::string> kLords = {"cyclonelle", "greleur", "embrasee", "tonnant", "nocturle", "serpentarc"};
const std::vector<std::string> kFauna = {"brisaile", "grelinette", "orageon", "flammeche", "voletine", "ombrelune",
                                         "bulleciel", "arcelet", "tournevent", "plumeau", "nimbule", "cometelle"};

bool harms(const AttackDef& a) { return a.stun > 0.0f || a.poison > 0.0f || a.burn > 0.0f || a.slow > 0.0f; }
bool shoots(const AttackDef& a) {
    return a.type == AttackType::Projectile || a.type == AttackType::Spread || a.type == AttackType::Rain || a.type == AttackType::Ring ||
           a.type == AttackType::Spiral || a.type == AttackType::CloudShot;
}
bool close(const AttackDef& a) {
    return a.type == AttackType::Melee || a.type == AttackType::Lunge || a.type == AttackType::Dive || a.type == AttackType::Blink;
}
}  // namespace

TEST_CASE("nuages lords: six flying champions, three phases, harmful blows up close, fast shots") {
    for (const std::string& id : kLords) {
        const EnemyDefinition* d = content().enemy(id);
        CHECK(d != nullptr);
        if (!d) continue;
        CHECK(d->isBoss);
        CHECK(d->builtin);
        CHECK(d->flying);  // the rooms of the Mer de nuages have no floor
        CHECK(d->outremonde == "nuages");
        CHECK(d->phases.size() == 3);
        CHECK(d->hp >= 90);
        int near = 0, bad = 0;
        for (const AttackDef& a : d->attacks) {
            CHECK(a.telegraph >= 0.7f);
            near += close(a);
            bad += harms(a);
            if (shoots(a)) CHECK(a.projectileSpeed >= 280.0f);
            if (close(a)) CHECK((a.damage >= 3.0f && harms(a)));  // up close, it hurts and afflicts
        }
        CHECK(near >= 1);
        CHECK(bad >= 3);
    }
}

TEST_CASE("nuages fauna: twelve flying creatures of the Mer de nuages, no slow shot") {
    for (const std::string& id : kFauna) {
        const EnemyDefinition* d = content().enemy(id);
        CHECK(d != nullptr);
        if (!d) continue;
        CHECK(!d->isBoss);
        CHECK(d->builtin);
        CHECK(d->flying);
        CHECK(d->outremonde == "nuages");
        CHECK(!d->attacks.empty());
        for (const AttackDef& a : d->attacks) {
            CHECK(a.telegraph >= 0.5f);
            if (shoots(a)) CHECK(a.projectileSpeed >= 240.0f);
        }
    }
}

TEST_CASE("nuages lords: their blows up close afflict Nova") {
    for (const std::string& id : kLords) {
        Sky r;
        Enemy* e = r.spawn(id.c_str(), {900, kFloor});
        CHECK(e != nullptr);
        if (!e) continue;
        e->box.x = r.p().center().x + 24.0f;  // just in front of Nova, at her height
        e->box.y = kFloor - e->box.h;
        const AttackDef* a = nullptr;
        for (const AttackDef& x : e->def().attacks)
            if (close(x) && !a) a = &x;
        CHECK(a != nullptr);
        if (!a) continue;
        r.p().setInvulnerable(0.0f);
        const int hp = r.p().health;
        CHECK(e->forceAttack(*r.w, a->id));
        const bool hit = r.until([&] { return r.p().health < hp; }, 5.0f);
        CHECK(hit);
        if (!hit) std::printf("  %s : %s n'a pas touché\n", id.c_str(), a->id.c_str());
        CHECK((r.p().stunned() || r.p().poisoned() || r.p().burning() || r.p().slowed()));
    }
}

TEST_CASE("nuages lords: each one is beaten by Nova's plain blade") {
    for (const std::string& id : kLords) {
        Sky r;
        Enemy* e = r.spawn(id.c_str(), {1100, kFloor - 160});
        CHECK(e != nullptr);
        if (e) r.w->startBoss(*e);
        const bool won = beatenByBlade(r, {id}, 400.0f);
        CHECK(won);
        if (!won) std::printf("  %s : pas battu\n", id.c_str());
    }
}

TEST_CASE("nuages lords and fauna: a fight played twice gives the same digest") {
    std::vector<std::string> all = kLords;
    all.insert(all.end(), kFauna.begin(), kFauna.end());
    for (const std::string& id : all) {
        auto fight = [&] {
            Sky r(9);
            Enemy* e = r.spawn(id.c_str(), {1000, kFloor - 160});
            if (!e) return uint64_t{0};
            for (int i = 0; i < 120 * 12; ++i) {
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
