// « Des créatures plus vives »: how much the ordinary creatures of L'Outremonde's open regions (those whose bestiary is in
// the world: the Racines, the Conduits, the Sables, the Forge, the Lacs, the Mer de nuages) threaten a Nova who only runs.
// The runner, in three styles of 40 s each (summed): at full speed, back and forth between 120 and 380 px of the creature;
// at full speed between 140 and 600 px (long runs); walking (75 px/s) between 100 and 300 px. A jump every 1.5 s, never
// a blow, her hearts filled again at once; we count the attacks the creature starts and the hearts she loses.
// A shot she walks out of, a charge that never reaches her: few hearts. The table is printed with
// COSMIC_CREATURE_BENCH=1 (a minute or two); without it, three creatures only, checked to attack.
//   COSMIC_CREATURE_BENCH=1 build/bin/cosmic_tests "creature bench"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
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

struct Arena {
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    Arena() {
        res.init(nullptr, &audio);
        LevelData l = LevelData::makeEmpty("test_creature_bench", "Test", "aethra");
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
        w->seedGameplay(7);
        w->load(l);
        w->silent = true;
        w->player().spawn(*w, {900, kFloor}, false, false);
        for (int i = 0; i < 30; ++i) w->fixedUpdate({}, kDt);
    }
};

struct Result {
    int attacks = 0;  // attacks started (a wind-up seen)
    int blows = 0;    // times her hearts went down
    int hearts = 0;   // hearts lost in all
};

const std::set<std::string>& openRegions() {
    static const std::set<std::string> r{"racines", "conduits", "sables", "forge", "lacs", "nuages"};
    return r;
}

/// The ordinary creatures of the open regions: neither a boss nor a mount.
std::vector<std::string> openCreatures() {
    std::vector<std::string> ids;
    for (const EnemyDefinition* d : content().enemies())
        if (d && !d->isBoss && !d->mount && openRegions().count(d->outremonde)) ids.push_back(d->id);
    std::sort(ids.begin(), ids.end());
    return ids;
}

struct Style {
    float near, far, stick;
};

Result run(const std::string& id, float seconds, const Style& st) {
    Arena r;
    Result out;
    const EnemyDefinition* def = content().enemy(id);
    if (!def) return out;
    Enemy* e = r.w->spawnEnemy(id, {1200.0f, def->flying ? kFloor - 120.0f : kFloor}, true, "");
    if (!e) return out;
    e->alert(*r.w);
    r.w->fixedUpdate({}, kDt);
    Player& p = r.w->player();
    float dir = -1.0f;
    EnemyState last = e->state();
    const int steps = static_cast<int>(seconds * 120.0f);
    for (int i = 0; i < steps && e->alive(); ++i) {
        const float dx = p.center().x - e->center().x;
        const float away = dx >= 0.0f ? 1.0f : -1.0f;
        if (std::abs(dx) < st.near) dir = away;
        else if (std::abs(dx) > st.far) dir = -away;
        if (p.center().x < 80.0f) dir = 1.0f;
        if (p.center().x > 2320.0f) dir = -1.0f;
        PlayerInput in;
        in.move = {dir * st.stick, 0.0f};
        if (st.stick >= 1.0f) in.held[static_cast<int>(dir > 0 ? Action::MoveRight : Action::MoveLeft)] = true;
        if (i % 180 == 0) in.pressed[static_cast<int>(Action::Jump)] = in.held[static_cast<int>(Action::Jump)] = true;
        const int before = p.health;
        r.w->fixedUpdate(in, kDt);
        if (e->state() == EnemyState::Telegraph && last != EnemyState::Telegraph) ++out.attacks;
        if (const char* dbg = std::getenv("COSMIC_CREATURE_DEBUG"); dbg && id == dbg && i % 20 == 0) {
            std::printf("  t=%.2f nova=(%.0f,%.0f) bête=(%.0f,%.0f) état=%d", i / 120.0f, p.center().x, p.center().y, e->center().x,
                        e->center().y, static_cast<int>(e->state()));
            for (const Projectile& q : r.w->projectiles())
                if (q.alive) std::printf(" [%.0f,%.0f v%.0f,%.0f]", q.pos.x, q.pos.y, q.vel.x, q.vel.y);
            std::printf("\n");
        }
        last = e->state();
        if (p.health < before) {
            ++out.blows;
            out.hearts += before - p.health;
        }
        if (!p.alive()) p.spawn(*r.w, {900, kFloor}, false, false);
        p.health = p.maxHealth();
    }
    return out;
}
}  // namespace

TEST_CASE("creature bench: the ordinary creatures of L'Outremonde's open regions, against a Nova who only runs") {
    const bool all = std::getenv("COSMIC_CREATURE_BENCH") != nullptr;
    std::vector<std::string> ids = all ? openCreatures() : std::vector<std::string>{"lierrette", "tenaillon", "virebise"};
    CHECK(ids.size() >= 3);
    if (all) std::printf("\n%-20s %-9s %8s %6s %7s\n", "créature", "région", "attaques", "coups", "cœurs");
    for (const std::string& id : ids) {
        Result res;
        for (const Style& st : {Style{120.0f, 380.0f, 1.0f}, Style{140.0f, 600.0f, 1.0f}, Style{100.0f, 300.0f, 0.5f}}) {
            const Result one = run(id, 40.0f, st);
            res.attacks += one.attacks;
            res.blows += one.blows;
            res.hearts += one.hearts;
        }
        if (all) {
            const EnemyDefinition* d = content().enemy(id);
            std::printf("%-20s %-9s %8d %6d %7d\n", id.c_str(), d ? d->outremonde.c_str() : "?", res.attacks, res.blows, res.hearts);
        } else {
            CHECK(res.attacks > 0);
        }
    }
}
