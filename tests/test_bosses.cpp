// Every boss fights in an arena: its attacks (including rain and eruptions) run without
// problems, the player can be hurt and slowed, phases change as it loses health and it dies.

#include <algorithm>
#include <cstdlib>
#include <set>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
constexpr float kDt = 1.0f / 120.0f;

LevelData arena() {
    LevelData l = LevelData::makeEmpty("test_boss_arena", "Arène", "sylvanox");
    l.intro.steps.clear();
    // Wide floor with a high ceiling, like the boss arenas of the levels.
    for (auto& o : l.objects)
        if (o.type == "solid") o.rect = {0, 800, 2400, 160};
    LevelObject ceiling;
    ceiling.id = "ceiling";
    ceiling.type = "solid";
    ceiling.layer = "terrain";
    ceiling.rect = {0, 340, 2400, 32};
    ceiling.props = {{"material", "ancient_metal"}};
    l.objects.push_back(ceiling);
    return l;
}
}  // namespace

TEST_CASE("bosses: every boss attacks, changes phase and dies") {
    ContentDatabase content;
    content.reload();
    ResourceManager res;
    AudioSystem audio;
    res.init(nullptr, &audio);
    int tested = 0;
    for (const EnemyDefinition* def : content.enemies()) {
        // 2.64: the tutorial's boss is gentle on purpose (two slow attacks: test_tutorial.cpp).
        if (!def->isBoss || !def->builtin || def->tutorial || !def->raid.empty()) continue;
        ++tested;
        WorldServices s{res, audio, content, nullptr, 1.0f, 1.0f};
        GameWorld w(s, WorldMode::Arena);
        CHECK(w.load(arena()));
        for (int i = 0; i < 30; ++i) w.fixedUpdate(PlayerInput{}, kDt);
        Vec2 feet = w.player().feet() + Vec2{260.0f, 0.0f};
        if (def->flying) feet.y -= 140.0f;
        Enemy* boss = w.spawnEnemy(def->id, feet, true);
        CHECK(boss != nullptr);
        std::set<std::string> used;
        bool hurt = false;
        int phases = 0;
        bool wearDue = false;
        // 2.56: a boss reborn from its ashes (the Phénix) has health given back and lies in its
        // ashes a while: one blow more, a little more time.
        bool rebirth = false;
        for (const BossPhase& ph : def->phases) rebirth = rebirth || ph.rebirth > 0.0f;
        const float last = def->phases.empty() ? 0.25f : def->phases.back().hpThreshold;
        // Fight: the player keeps full health so that every attack gets a chance to play.
        for (int step = 0; step < 120 * (rebirth ? 52 : 40); ++step) {
            int before = w.player().health;
            w.fixedUpdate(PlayerInput{}, kDt);
            if (w.player().health < before) hurt = true;
            if (!w.player().alive()) {
                w.player().spawn(w, {160, 800}, false, false);
            }
            w.player().health = w.player().maxHealth();
            if (boss->state() == EnemyState::Telegraph || boss->state() == EnemyState::Attack)
                used.insert(boss->currentAttackName());
            // Wear it down through its phases (never below a quarter of its health here). The
            // same blows for every boss: a dragon landed by its « Atterrissage » takes more
            // (2.50), so the blow waits for it to take off; the golem curled in its shell, dizzy
            // or out of sight (2.52) too.
            if (step % 700 == 699 && boss->hpRatio() > (rebirth ? last + 0.01f : 0.26f)) wearDue = true;
            // 2.57: a boss that hides its soul in its phylactery (the Liche): the crystal is broken
            // as soon as it stands (the blows wait for it).
            if (boss->warded())
                if (Enemy* crystal = w.findEnemy(boss->phylactery()); crystal && crystal->alive()) crystal->kill(w);
            // 2.58: a boss that stalls (the Titan): its valves are turned as soon as they stand.
            if (boss->stalled())
                for (uint32_t v : boss->valves())
                    if (Enemy* valve = w.findEnemy(v); valve && valve->alive()) valve->kill(w);
            if (wearDue && !boss->perched() && !boss->curled() && !boss->dizzy() && !boss->outOfSight() && !boss->inAshes() &&
                !boss->warded() && !boss->stalled()) {
                wearDue = false;
                DamageInfo d;
                d.amount = boss->maxHp() * 0.15f;
                // Reborn, it is worn down to its last phase, never to its death.
                if (rebirth) d.amount = std::min(d.amount, (boss->hp() - boss->maxHp() * (last - 0.01f)) / 1.2f);
                d.type = DamageType::ChargeShot;
                d.source = boss->center() - Vec2{20, 0};
                d.fromPlayer = true;
                const float hpBefore = boss->hp();
                boss->takeDamage(w, d);
                // 2.112: a blow it shrugs off (vanishing in a teleport, appearing) is tried again at the next step:
                // when its choices fall is its own stream's (simulation 22), not the test's.
                if (boss->hp() >= hpBefore) wearDue = true;
            }
            phases = std::max(phases, boss->phaseIndex() + 1);
        }
        if (used.size() < 3 || !hurt || phases < static_cast<int>(def->phases.size()))
            std::cout << "  " << def->id << " : " << used.size() << " attaques, blessé=" << hurt << ", phases=" << phases
                      << "/" << def->phases.size() << "\n";
        CHECK(used.size() >= 3);
        CHECK(hurt);
        CHECK(phases == static_cast<int>(def->phases.size()));
        // Finish it (the enemy object is destroyed once its death animation is over).
        uint32_t uid = boss->uid();
        auto find = [&]() -> Enemy* {
            for (auto& e : w.enemies())
                if (e->uid() == uid) return e.get();
            return nullptr;
        };
        for (int i = 0; i < 10; ++i) {
            Enemy* b = find();
            if (!b || !b->alive()) break;
            DamageInfo d;
            d.amount = b->maxHp();
            d.type = DamageType::ChargeShot;
            d.source = b->center();
            d.fromPlayer = true;
            b->takeDamage(w, d);
            // 2.240: a boss that divides (« deathSpawn », the Mère-Brume) falls with the last of its brood: they go too.
            if (b->def().deathSpawnCount > 0 && !b->def().deathSpawnId.empty())
                for (int k = 0; k < 3; ++k) {
                    for (int s = 0; s < 120; ++s) w.fixedUpdate(PlayerInput{}, kDt);
                    for (auto& e : w.enemies())
                        if (e->alive() && e->uid() != uid) {
                            DamageInfo f = d;
                            f.amount = e->maxHp();
                            f.source = e->center();
                            e->takeDamage(w, f);
                        }
                }
            for (int k = 0; k < 240; ++k) w.fixedUpdate(PlayerInput{}, kDt);
        }
        Enemy* b = find();
        CHECK(b == nullptr || !b->alive());
    }
    CHECK(tested >= 9);
}

namespace {
/// Arena with a high ledge out of melee reach (to test anti-camping). A boss that needs to see Nova (2.211: Le Déraciné,
/// Haute-Voile) gets a ledge it sees through, a branch: a solid one would hide the camper from it for good.
LevelData arenaWithLedge(bool seeThrough = false) {
    LevelData l = arena();
    LevelObject ledge;
    ledge.id = "ledge";
    ledge.type = seeThrough ? "oneway" : "solid";
    ledge.layer = "terrain";
    ledge.rect = {80, 640, 160, 16};
    ledge.props = {{"material", "ancient_metal"}};
    l.objects.push_back(ledge);
    return l;
}

struct FightStats {
    int hits = 0;
    int attacks = 0;
    std::set<std::string> used;
    bool enraged = false;
};

/// The player keeps moving (runs from one side to the other and jumps) or stays on the
/// ledge; the boss is never damaged. Counts the hits the player takes.
FightStats fight(const EnemyDefinition& def, bool camp, float seconds, uint64_t seed = 1234) {
    static ContentDatabase* content = nullptr;
    static ResourceManager* res = nullptr;
    static AudioSystem* audio = nullptr;
    if (!content) {
        content = new ContentDatabase();
        content->reload();
        audio = new AudioSystem();
        res = new ResourceManager();
        res->init(nullptr, audio);
    }
    WorldServices s{*res, *audio, *content, nullptr, 1.0f, 1.0f};
    GameWorld w(s, WorldMode::Arena);
    FightStats st;
    if (!w.load(arenaWithLedge(def.needsLineOfSight))) return st;
    w.seedGameplay(seed);
    if (camp) w.player().spawn(w, {160, 640}, false, false);
    else w.player().spawn(w, {700, 800}, false, false);
    for (int i = 0; i < 30; ++i) w.fixedUpdate(PlayerInput{}, kDt);
    Vec2 feet{1200.0f, 800.0f};
    if (def.flying) feet.y -= 140.0f;
    Enemy* boss = w.spawnEnemy(def.id, feet, true);
    if (!boss) return st;
    boss->alert(w);
    EnemyState last = EnemyState::Idle;
    float dir = 1.0f;
    for (int step = 0; step < static_cast<int>(seconds * 120.0f); ++step) {
        PlayerInput in;
        if (!camp) {
            float x = w.player().feet().x;
            if (x > 1500.0f) dir = -1.0f;
            if (x < 400.0f) dir = 1.0f;
            in.held[static_cast<int>(dir > 0 ? Action::MoveRight : Action::MoveLeft)] = true;
            in.move.x = dir;
            if (step % 80 == 0) in.pressed[static_cast<int>(Action::Jump)] = in.held[static_cast<int>(Action::Jump)] = true;
        }
        int before = w.player().health;
        w.fixedUpdate(in, kDt);
        if (w.player().health < before) {
            ++st.hits;
            if (std::getenv("COSMIC_DEBUG_BOSS") && def.id == std::getenv("COSMIC_DEBUG_BOSS"))
                std::printf("    HIT t=%.2f par %s (%s)\n", step / 120.0, boss->currentAttackName().c_str(), camp ? "perché" : "mobile");
        }
        w.player().health = w.player().maxHealth();
        if (!w.player().alive()) w.player().spawn(w, camp ? Vec2{160, 640} : Vec2{700, 800}, false, false);
        if (boss->state() == EnemyState::Telegraph && last != EnemyState::Telegraph) {
            ++st.attacks;
            st.used.insert(boss->currentAttackName());
        }
        last = boss->state();
        st.enraged = st.enraged || boss->enraged();
        if (std::getenv("COSMIC_DEBUG_BOSS") && def.id == std::getenv("COSMIC_DEBUG_BOSS") && camp && step % 30 == 0)
            std::printf("    t=%.2f boss=(%.0f,%.0f) %s %s joueur=(%.0f,%.0f) pv=%d\n", step / 120.0, boss->center().x, boss->box.bottom(),
                        enemyStateName(boss->state()), boss->currentAttackName().c_str(), w.player().feet().x, w.player().feet().y,
                        w.player().health);
    }
    return st;
}
}  // namespace

TEST_CASE("bosses: they read the fight — moving players get hit, campers get punished, long fights enrage") {
    ContentDatabase content;
    content.reload();
    struct Row {
        std::string id;
        FightStats moving, camping, late;
        bool rageInPhase = false;  // 2.33: Singularis enrages in its last phase only (test_singularis.cpp)
    };
    std::vector<Row> rows;
    for (const EnemyDefinition* def : content.enemies()) {
        if (!def->isBoss || !def->builtin || def->tutorial || !def->raid.empty()) continue;  // 2.64: the tutorial's is gentle on purpose; 2.68: a raid's is fought by 8 (tests/test_raid.cpp)
        // "Long" = 90 s, or longer for a boss whose rage comes later (the Astrarque: 90 s).
        float longFight = std::max(90.0f, def->enrageTime + 10.0f);
        Row r{def->id, fight(*def, false, 40.0f), fight(*def, true, 20.0f), fight(*def, false, longFight)};
        // 2.112: what a boss chooses comes from its own stream (simulation 22): the camper is watched in two fights of
        // 20 s (two seeds), so that the test reads the boss's rule, not the luck of one sequence of choices.
        r.camping.hits += fight(*def, true, 20.0f, 4321).hits;
        r.rageInPhase = def->enrageTime <= 0.0f && std::any_of(def->phases.begin(), def->phases.end(),
                                                               [](const BossPhase& p) { return p.enrageTime > 0.0f; });
        std::printf("  %-15s mobile : %2d coups / 40 s, %2d attaques (%zu diff.) | perché : %d coups / 2 × 20 s | 90 s : %d coups%s\n", r.id.c_str(),
                    r.moving.hits, r.moving.attacks, r.moving.used.size(), r.camping.hits, r.late.hits, r.late.enraged ? ", rage" : "");
        rows.push_back(r);
    }
    for (const Row& r : rows) {
        // Never idle for long. 2.76.2: 13 (was 14): with the rules of 17 a player who runs into a boss by parts is struck
        // by its whole body and thrown back (the player's rule); the Monolithe, which the runner used to cross, then
        // attacks 13 times in 40 s instead of 15 (a fight of more contact, not an idle boss).
        CHECK(r.moving.attacks >= 13);
        CHECK(r.moving.used.size() >= 3);  // varied (phase 1 only here)
        CHECK(r.moving.hits >= 4);         // aimed where the player goes
        CHECK(r.camping.hits >= 2);        // no safe spot (2.112: over the two fights, the luck of one sequence aside)
        CHECK(r.late.enraged || r.rageInPhase);  // a fight that drags on enrages it
    }
}
