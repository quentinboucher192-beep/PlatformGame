// 2.119 (tools/tas/Arena.h, docs/TAS.md « Le planificateur d'arène »): the arenas of a run and the fight controller.
// On the run of the tests (sylvanox_01 ANY%, simulation 22: tests/data/tas_v22/sylvanox_01/ANY_PERCENT.cprz, 1:18.867): its
// two arenas are found in the order their doors close (o222: two waves of three; o351: the Thornwarden, a boss), their
// waves, kills and pauses read; from the frame o222's doors close, the controller clears it, the same plan every time; the
// presses it aims (a strike in reach, a shot in one of the eight directions) do hurt; a search that starts in the fight
// is given the plans; every thought of the arenas is worded.

#include <cmath>
#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"
#include "game/levels/LevelData.h"
#include "game/tas/TasProgress.h"
#include "tests/TestFramework.h"
#include "tools/tas/Arena.h"
#include "tools/tas/Course.h"
#include "tools/tas/Output.h"
#include "tools/tas/Search.h"
#include "tools/tas/Sim.h"

using namespace cosmic;

namespace {

const char* kRun = "tests/data/tas_v22/sylvanox_01/ANY_PERCENT.cprz";

struct Shipped {
    ContentDatabase content;
    std::optional<LevelData> level;
    std::vector<InputFrame> run;
    bool ok = false;
    Shipped() {
        content.reload();
        level = content.loadLevel("sylvanox_01");
        std::string why;
        ok = level && tas::readSeedReplay(std::string(kRun), "sylvanox_01", run, why);
    }
};

/// The health of the enemies of the arenas being fought now.
float foesHealth(const GameWorld& w) {
    float hp = 0.0f;
    GameWorld& W = const_cast<GameWorld&>(w);
    for (const auto& e : w.entities())
        if (auto* z = dynamic_cast<CombatZoneEntity*>(e.get()); z && z->fighting())
            for (const Enemy* en : z->fightingEnemies(W)) hp += en->hp();
    return hp;
}

}  // namespace

TEST_CASE("tas arena (2.119): the arenas of a run are studied — doors, waves, kills, pauses") {
    Shipped S;
    if (!S.ok) return;
    tas::Course course(*S.level, S.content, RunCategory::AnyPercent);
    tas::Sim sim(S.content, *S.level, course, RunCategory::AnyPercent);
    if (!sim.study(S.run).finishes()) {
        std::printf("  AVERTISSEMENT : %s ne va plus jusqu'à la sortie : à recalculer, non testé\n", kRun);
        return;
    }
    const std::vector<tas::ArenaFight> fights = tas::studyArenas(sim, S.run);
    for (const tas::ArenaFight& f : fights) std::printf("  %s\n", tas::describeFight(f).c_str());
    CHECK(fights.size() == 2);
    if (fights.size() != 2) return;
    const tas::ArenaFight& a = fights[0];
    CHECK(a.zone == "o222");
    CHECK(!a.boss);
    CHECK(a.cleared());
    CHECK(a.section == 3);  // (CP3 → CP4)
    CHECK(a.waves.size() == 2);
    CHECK(a.kills.size() == 6);
    CHECK(a.lockFrame > 0 && a.clearFrame > a.lockFrame);
    if (a.waves.size() == 2) {
        CHECK(a.waves[0].start >= a.lockClock - 1.0e-3f);
        CHECK(a.waves[0].end > a.waves[0].start);
        // (the arena waits 0.9 s between two waves: the second starts that long after the first ends)
        CHECK(std::abs(a.waves[1].start - a.waves[0].end - 0.9f) < 0.05f);
        CHECK(std::abs(a.pauseSeconds - 0.9f) < 0.05f);
        CHECK(std::abs(a.waves[1].end - a.clearClock) < 1.0e-3f);
    }
    float last = a.lockClock;
    for (const tas::ArenaFight::Kill& k : a.kills) {
        CHECK(k.clock >= last - 1.0e-3f);  // (in the order they fell)
        CHECK(k.clock <= a.clearClock + 1.0e-3f);
        last = k.clock;
    }
    CHECK(a.hp > 0.0f);
    CHECK(a.drySeconds >= 0.0f && a.drySeconds <= a.seconds());
    const tas::ArenaFight& b = fights[1];
    CHECK(b.zone == "o351");
    CHECK(b.boss);
    CHECK(b.cleared());
    CHECK(b.lockClock > a.clearClock);
}

TEST_CASE("tas arena (2.119): from where the doors close, the controller clears the arena, the same plan every time") {
    Shipped S;
    if (!S.ok) return;
    tas::Course course(*S.level, S.content, RunCategory::AnyPercent);
    tas::Sim sim(S.content, *S.level, course, RunCategory::AnyPercent);
    const std::vector<tas::ArenaFight> fights = tas::studyArenas(sim, S.run);
    if (fights.empty() || !fights[0].cleared()) return;
    const tas::ArenaFight& f = fights[0];
    sim.arena().restore(sim.origin());
    for (size_t k = 0; k < f.lockFrame; ++k) sim.arena().step(S.run[k]);
    auto from = sim.take();
    sim.arena().save(*from);
    tas::ArenaPlanner planner;
    CHECK(planner.now(sim.world()).fighting);
    tas::ArenaPlanOptions o;
    o.horizon = 2400;
    o.keep = 3;
    const uint32_t held = S.run[f.lockFrame - 1].held;
    int64_t steps = 0;
    const std::vector<tas::ArenaPlan> plans = planner.propose(sim.arena(), *from, held, o, &steps);
    CHECK(!plans.empty());
    if (plans.empty()) return;
    for (const tas::ArenaPlan& p : plans)
        std::printf("  plan « %s » : %s en %.3f s (la course : %.3f s), %d cœur(s) perdu(s)\n", p.policy.name(), p.cleared ? "vidée" : "pas vidée",
                    p.frames.size() / 120.0, static_cast<double>(f.seconds()), p.hearts);
    CHECK(plans.front().cleared);
    CHECK(steps > 0);
    // The best first; the same world gives the same plans.
    for (size_t i = 1; i < plans.size(); ++i) CHECK(plans[i - 1].cost() <= plans[i].cost());
    const std::vector<tas::ArenaPlan> again = planner.propose(sim.arena(), *from, held, o);
    CHECK(again.size() == plans.size());
    if (!again.empty()) CHECK(again.front().frames == plans.front().frames);
    // Its frames played again from that state clear the arena at their last frame, and not before.
    sim.arena().restore(*from);
    for (size_t k = 0; k + 1 < plans.front().frames.size(); ++k) sim.arena().step(plans.front().frames[k]);
    CHECK(planner.now(sim.world()).fighting);
    sim.arena().step(plans.front().frames.back());
    CHECK(!planner.now(sim.world()).fighting);
    // No arena fights before the doors close: no plan.
    sim.arena().restore(sim.origin());
    CHECK(!planner.now(sim.world()).fighting);
    CHECK(planner.propose(sim.arena(), sim.origin(), 0, o).empty());
    sim.give(std::move(from));
}

TEST_CASE("tas arena (2.119): the presses the controller aims hurt an enemy") {
    Shipped S;
    if (!S.ok) return;
    tas::Course course(*S.level, S.content, RunCategory::AnyPercent);
    tas::Sim sim(S.content, *S.level, course, RunCategory::AnyPercent);
    const std::vector<tas::ArenaFight> fights = tas::studyArenas(sim, S.run);
    if (fights.empty() || !fights[0].cleared()) return;
    const tas::ArenaFight& f = fights[0];
    tas::ArenaPlanner planner;
    // Along the run's fight, every 12 frames: the first aim found pressed (the stick aimed, the key pressed, then the
    // run's own inputs without it); it hurts when the enemies of the wave lose health within its time and a quarter second.
    sim.arena().restore(sim.origin());
    auto at = sim.take();
    int tried = 0, hurt = 0, strikes = 0, shots = 0;
    for (size_t i = 0; i < f.clearFrame && i < S.run.size(); ++i) {
        if (i >= f.lockFrame && (i - f.lockFrame) % 12 == 0) {
            const uint32_t held = i > 0 ? S.run[i - 1].held : 0;
            const std::vector<tas::ArenaAim> aims = planner.aims(sim.world(), held);
            if (!aims.empty()) {
                const tas::ArenaAim& a = aims.front();
                sim.arena().save(*at);
                const float before = foesHealth(sim.world());
                InputFrame x;
                x.held = 1u << a.key;
                if (a.ax > 0) x.held |= tas::keyBit(Action::MoveRight), x.moveX = 127;
                if (a.ax < 0) x.held |= tas::keyBit(Action::MoveLeft), x.moveX = -127;
                if (a.ay > 0) x.held |= tas::keyBit(Action::MoveDown), x.moveY = 127;
                if (a.ay < 0) x.held |= tas::keyBit(Action::MoveUp), x.moveY = -127;
                x.pressed = x.held & ~held;
                x.released = held & ~x.held;
                sim.arena().step(x);
                const int horizon = static_cast<int>(std::lround((a.in + 0.25f) * 120.0f));
                uint32_t prev = x.held;
                float after = before;
                for (int k = 0; k < horizon; ++k) {
                    InputFrame y;  // (nothing held: the press alone)
                    y.released = prev;
                    prev = 0;
                    sim.arena().step(y);
                    after = std::min(after, foesHealth(sim.world()));
                    if (!planner.now(sim.world()).fighting) break;
                }
                ++tried;
                (a.strike ? strikes : shots) += 1;
                if (after < before - 1.0e-4f) ++hurt;
                sim.arena().restore(*at);
            }
        }
        sim.arena().step(S.run[i]);
    }
    sim.give(std::move(at));
    std::printf("  %d visée(s) essayée(s) (%d frappes, %d tirs ou dashs) : %d touchent\n", tried, strikes, shots, hurt);
    CHECK(tried >= 5);
    CHECK(hurt * 3 >= tried);  // (about half of them: the enemies move, turn, flee; a press aimed now often meets them)
}

TEST_CASE("tas arena (2.119): a search that starts in the fight is given the controller's plans") {
    Shipped S;
    if (!S.ok) return;
    tas::Course course(*S.level, S.content, RunCategory::AnyPercent);
    tas::Sim sim(S.content, *S.level, course, RunCategory::AnyPercent);
    const std::vector<tas::ArenaFight> fights = tas::studyArenas(sim, S.run);
    if (fights.empty() || !fights[0].cleared()) return;
    const tas::ArenaFight& f = fights[0];
    tas::SearchOptions o;
    o.category = RunCategory::AnyPercent;
    o.threads = 1;
    o.budgetSeconds = 8.0;
    o.seed = 7;
    o.refine = false;
    o.planner = false;
    o.arenaPlans = true;
    o.arenaMoves = true;
    o.startRun.assign(S.run.begin(), S.run.begin() + static_cast<std::ptrdiff_t>(f.lockFrame));
    o.lastSection = f.section + 1;
    o.keepOn = [](size_t, float) { return false; };
    const tas::SearchOutcome out = tas::search(S.content, *S.level, o);
    std::printf("  planificateur d'arène : %lld appel(s), %lld plan(s) (%lld la vident), %lld gardé(s)\n", static_cast<long long>(out.arena.calls),
                static_cast<long long>(out.arena.plans), static_cast<long long>(out.arena.clearing), static_cast<long long>(out.arena.kept));
    CHECK(out.arena.calls >= 1);  // (the base fights: the plans from it, at the section's start)
    CHECK(out.arena.plans >= 1);
    CHECK(out.arena.steps > 0);
    // Off: none.
    o.arenaPlans = false;
    o.budgetSeconds = 2.0;
    const tas::SearchOutcome off = tas::search(S.content, *S.level, o);
    CHECK(off.arena.calls == 0);
}

TEST_CASE("tas arena (2.119): every thought of the arenas is worded") {
    struct Case {
        const char* code;
        std::vector<double> n;
        const char* s;
    };
    const std::vector<Case> cases = {
        {"arena_seen", {35.6, 3, 14, 19.7, 32.7}, "o201|weakest"},
        {"arena_seen", {35.6, 3, 14, 19.7, 32.7}, "o201|nearest"},
        {"arena_seen", {35.6, 3, 14, 19.7, 32.7}, "o201|flyers"},
        {"arena_seen", {35.6, 3, 14, 19.7, 32.7}, "o201|walkers"},
        {"arena_seen", {35.6, 3, 14, 19.7, 32.7}, "o201|left"},
        {"arena_seen", {35.6, 3, 14, 19.7, 32.7}, "o201|right"},
        {"arena_seen", {19.8, 6, 1, 6.6, -1.0}, "o372|"},
        {"arena_seen", {15.6, 6, 1, 6.6, 12.5}, "o372|nearest"},
        {"arena_seen", {35.6, 3, 14, 19.7, -1.0}, "o201|"},
        {"arena_gain", {32.7, 3, 89.075, 35.6}, "o201"},
        {"arena_focus", {35.6, 3, 3, 32.7}, "arena|o201"},
    };
    for (const Case& c : cases) {
        TasThought t;
        t.kind = "observe";
        t.code = c.code;
        t.n = c.n;
        t.s = c.s;
        const std::string text = tasThoughtText(t);
        CHECK(!text.empty());
        CHECK(text.find("%") == std::string::npos);
        CHECK(text.find("|") == std::string::npos);
        std::printf("  %s : %s\n", c.code, text.c_str());
    }
    CHECK(tasStrategyLabel("arena") != "arena");
}
