// 2.120 (tools/tas/Platform.h, docs/TAS.md « Les plateformes et l'horloge des zones »): the moving platforms run on their
// zone's clock. On the runs of the tests (sylvanox_01 ANY%, simulation 22: tests/data/tas_v22/sylvanox_01/ANY_PERCENT.cprz,
// 1:18.867, and ANY_PERCENT_receptor_wait.cprz, 1:25.567): the level's cycles and their zones, each zone's clock counted
// from its wake; the platform passages of a run (the three platforms of section 3 boarded in order, each with its zone's
// clock); the raccord at CP2 of the faster run's arrival with the slower run's rest, which fails with the zone's clock
// 90 frames apart (2.115's case); the boarding planner near the platforms, and its plans given to a search there (off:
// none); every thought of the platforms worded.

#include <cmath>
#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/levels/LevelData.h"
#include "game/tas/TasCurve.h"
#include "game/tas/TasProgress.h"
#include "tests/TestFramework.h"
#include "tools/tas/Course.h"
#include "tools/tas/Output.h"
#include "tools/tas/Platform.h"
#include "tools/tas/Search.h"
#include "tools/tas/Sim.h"

using namespace cosmic;

namespace {

const char* kRun = "tests/data/tas_v22/sylvanox_01/ANY_PERCENT.cprz";
const char* kSlow = "tests/data/tas_v22/sylvanox_01/ANY_PERCENT_receptor_wait.cprz";

struct Shipped {
    ContentDatabase content;
    std::optional<LevelData> level;
    std::vector<InputFrame> run, slow;
    bool ok = false;
    Shipped() {
        content.reload();
        level = content.loadLevel("sylvanox_01");
        std::string why;
        ok = level && tas::readSeedReplay(std::string(kRun), "sylvanox_01", run, why) && tas::readSeedReplay(std::string(kSlow), "sylvanox_01", slow, why);
    }
};

const tas::ZoneCycle* cycleOf(const std::vector<tas::ZoneCycle>& cs, const std::string& id) {
    for (const tas::ZoneCycle& c : cs)
        if (c.id == id) return &c;
    return nullptr;
}

}  // namespace

TEST_CASE("tas platform (2.120): the level's cycles, their zones, each zone's clock from its wake") {
    Shipped S;
    if (!S.ok) return;
    tas::Course course(*S.level, S.content, RunCategory::AnyPercent);
    tas::Sim sim(S.content, *S.level, course, RunCategory::AnyPercent);
    sim.arena().restore(sim.origin());
    const std::vector<tas::ZoneCycle> cs = tas::zoneCycles(sim.world());
    for (const tas::ZoneCycle& c : cs)
        std::printf("  %s : zone %d, période %.3f s (%d images)\n", c.id.c_str(), c.zone, static_cast<double>(c.period), c.periodFrames);
    // The three platforms and the laser of section 3 (zone 2), the elevator of the last section (zone 6).
    for (const char* id : {"o185", "o186", "o187", "o188"}) {
        const tas::ZoneCycle* c = cycleOf(cs, id);
        CHECK(c != nullptr);
        if (c) CHECK(c->zone == 2);
    }
    const tas::ZoneCycle* o186 = cycleOf(cs, "o186");
    const tas::ZoneCycle* o364 = cycleOf(cs, "o364");
    CHECK(o364 != nullptr && o364->zone == 6);
    CHECK(o186 != nullptr && o186->kind == tas::ZoneCycle::Kind::Platform && o186->collider != 0);
    if (o186) CHECK(std::abs(o186->period - 2.0f * (144.0f / 45.0f + 0.5f)) < 1.0e-3f);  // (there and back, its waits)
    CHECK(cycleOf(cs, "o185") && cycleOf(cs, "o185")->kind == tas::ZoneCycle::Kind::Laser);
    // At the load only the start's zone is awake; along the run each zone's clock counts its frames from its wake.
    std::vector<int> z = tas::zoneSteps(sim.world());
    CHECK(z.size() == 7);
    if (z.size() < 3) return;
    CHECK(z[0] == 0);
    CHECK(z[2] == -1);
    int wokeAt = -1;
    for (size_t i = 0; i < S.run.size() && i < 4000; ++i) {
        sim.arena().step(S.run[i]);
        z = tas::zoneSteps(sim.world());
        if (wokeAt < 0 && z[2] >= 0) wokeAt = static_cast<int>(i);
        if (wokeAt >= 0) CHECK(z[2] == static_cast<int>(i) - wokeAt);
    }
    CHECK(wokeAt > 0);
}

TEST_CASE("tas platform (2.120): a run's platform passages, each boarding with its zone's clock") {
    Shipped S;
    if (!S.ok) return;
    tas::Course course(*S.level, S.content, RunCategory::AnyPercent);
    tas::Sim sim(S.content, *S.level, course, RunCategory::AnyPercent);
    const tas::PlatformStudy ps = tas::studyPlatforms(sim, S.run);
    if (ps.clock < 0.0f) {
        std::printf("  AVERTISSEMENT : %s ne va plus jusqu'à la sortie : à recalculer, non testé\n", kRun);
        return;
    }
    for (const tas::PlatformPassage& p : ps.passages) std::printf("  %s\n", tas::describePassage(p).c_str());
    CHECK(ps.passages.size() == 3);
    if (ps.passages.empty()) return;
    const tas::PlatformPassage& p = ps.passages[0];
    CHECK(p.zone == 2);
    CHECK(p.section == 2);
    CHECK(p.wokeAt > 0.0f && p.wokeAt < p.clockFrom);  // (the zone woke a screen before: in section 2)
    CHECK(p.boardings.size() == 3);
    if (p.boardings.size() == 3) {
        CHECK(p.boardings[0].id == "o186");
        CHECK(p.boardings[1].id == "o187");
        CHECK(p.boardings[2].id == "o188");
        for (const auto& b : p.boardings) {
            CHECK(b.zoneStep == static_cast<int>(b.frame - p.wokeFrame));  // (the zone's clock: the frames since its wake)
            CHECK(b.phase >= 0.0f && b.phase < 1.0f);
            CHECK(b.frame >= p.from && b.frame <= p.to);
        }
    }
    // This run boards them as they come: no wait, no fall.
    CHECK(p.waiting < 0.1f);
    CHECK(p.fallen < 0.1f);
    CHECK(p.riding > 0.0f);
}

TEST_CASE("tas platform (2.120): a raccord fails at CP2 with the zone's clock 90 frames apart") {
    Shipped S;
    if (!S.ok) return;
    tas::Course course(*S.level, S.content, RunCategory::AnyPercent);
    tas::Sim sim(S.content, *S.level, course, RunCategory::AnyPercent);
    if (!sim.study(S.run).finishes() || !sim.study(S.slow).finishes()) return;
    tas::ClockJoinOptions o;
    o.section = 1;  // (CP2)
    const std::vector<tas::ClockJoin> js = tas::clockJoins(sim, {S.run, S.slow}, o);
    for (const tas::ClockJoin& j : js) std::printf("  %s\n", tas::describeJoin(j).c_str());
    CHECK(js.size() == 1);
    if (js.empty()) return;
    const tas::ClockJoin& j = js[0];
    CHECK(j.prefix == 0 && j.suffix == 1);
    CHECK(j.lead > 0.4f && j.lead < 0.7f);
    CHECK(j.joined < 0.0f);
    CHECK(j.novaPx < 8.0f);
    CHECK(j.clockDiffers());
    CHECK(j.zoneFrom == 2);
    CHECK(!j.delta.empty() && j.delta[0] == 90);  // (the zone woke 90 frames later for the faster run: younger)
    // Each cycle of zone 2 with the difference modulo its period; no pause shorter than the lead puts them back in phase.
    CHECK(j.phases.size() == 4);
    for (const auto& ph : j.phases) CHECK(ph.offset == 90 % ph.period);
    CHECK(j.paused < 0.0f);
}

TEST_CASE("tas platform (2.120): a search near the platforms is given the boarding planner's plans") {
    Shipped S;
    if (!S.ok) return;
    tas::Course course(*S.level, S.content, RunCategory::AnyPercent);
    tas::Sim sim(S.content, *S.level, course, RunCategory::AnyPercent);
    const tas::PlatformStudy ps = tas::studyPlatforms(sim, S.run);
    if (ps.passages.empty()) return;
    const tas::PlatformPassage& p = ps.passages[0];
    // The boarding planner from a second before the passage: the area found (its zone awake), plans through it.
    sim.arena().restore(sim.origin());
    const size_t s0 = p.from - 120;
    for (size_t i = 0; i < s0; ++i) sim.arena().step(S.run[i]);
    tas::BoardingPlanner bp(course);
    const tas::PlatformArea* area = bp.areaNear(sim.world(), 400.0f);
    CHECK(area != nullptr);
    if (!area) return;
    CHECK(area->zone == 2);
    CHECK(area->platforms.size() == 3);
    const std::vector<tas::Plan> plans = bp.propose(sim.world(), *area, course.sectionEnds()[2], S.run[s0 - 1].held, tas::PlanBudget{});
    std::printf("  %zu plan(s) d'embarquement, %lld pas simulés\n", plans.size(), static_cast<long long>(bp.stats.simSteps));
    CHECK(!plans.empty());
    // In the search: the beam's states near the platforms get the plans (source « platform »); off: none.
    tas::SearchOptions o;
    o.category = RunCategory::AnyPercent;
    o.threads = 1;
    o.budgetSeconds = 6.0;
    o.seed = 7;
    o.refine = false;
    o.planner = false;
    o.arenaPlans = false;
    o.platformPlans = true;
    o.startRun.assign(S.run.begin(), S.run.begin() + static_cast<std::ptrdiff_t>(s0));
    o.lastSection = p.section + 1;
    o.keepOn = [](size_t, float) { return false; };
    const tas::SearchOutcome out = tas::search(S.content, *S.level, o);
    std::printf("  plans d'embarquement : %lld appel(s), %lld plan(s), %lld gardé(s), %lld arrivé(s)\n", static_cast<long long>(out.platform.calls),
                static_cast<long long>(out.platform.plans), static_cast<long long>(out.platform.kept), static_cast<long long>(out.platform.arrivals));
    CHECK(out.platform.calls >= 1);
    CHECK(out.platform.plans >= 1);
    CHECK(out.platform.steps > 0);
    o.platformPlans = false;
    o.budgetSeconds = 2.0;
    const tas::SearchOutcome off = tas::search(S.content, *S.level, o);
    CHECK(off.platform.calls == 0);
}

TEST_CASE("tas platform (2.120): every thought of the platforms is worded") {
    struct Case {
        const char* code;
        std::vector<double> n;
        const char* s;
    };
    const std::vector<Case> cases = {
        {"platform_seen", {2.7, 3, 0.4, 2.3}, "2|o186"},
        {"platform_gain", {1.25, 3, 79.5}, "2|o186"},
        {"platform_focus", {2.7, 3, 4, 1.9}, "platform|2|o186"},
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
        CHECK(text != c.code);
        std::printf("  %s : %s\n", c.code, text.c_str());
    }
    CHECK(tasStrategyLabel("platform") != "platform");
    CHECK(tasSourceLabel("platform") != "platform");
}
