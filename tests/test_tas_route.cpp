// 2.123 (tools/tas/Route.h, docs/TAS.md « Le graphe de routes »): the route graph — the places where Nova can stand,
// joined by the moves found by simulating her physics — on a small level of its own (two ways over a pit: stepping stones
// below, a bridge above): its places and floors, the moves it finds (a double jump up to the bridge), its fastest itinerary
// and the one through other floors, the same graph every time, the route planner along an itinerary played in the real
// world to the exit; then on the runs of the tests (sylvanox_01 ANY%, simulation 22): each section of the 1:25.567 run
// against the graph (the run's start uses the double jump; the sections behind a moving platform have no itinerary; the
// graph is NOT a lower bound — the best run beats it in a section, so it is never used as one), the route planner along the
// last section's itineraries finishing that run sooner, the beam given the route plans (off: none); every thought worded.

#include <cmath>
#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/Entities.h"
#include "game/levels/LevelData.h"
#include "game/tas/TasCurve.h"
#include "game/tas/TasProgress.h"
#include "tests/TestFramework.h"
#include "tools/tas/Course.h"
#include "tools/tas/Output.h"
#include "tools/tas/Route.h"
#include "tools/tas/Search.h"
#include "tools/tas/Sim.h"

using namespace cosmic;

namespace {

const char* kSlow = "tests/data/tas_v22/sylvanox_01/ANY_PERCENT_receptor_wait.cprz";

LevelObject solid(const char* id, Rect r) {
    LevelObject o;
    o.id = id;
    o.type = "solid";
    o.layer = "terrain";
    o.rect = r;
    return o;
}

/// Two ways over a pit: three stepping stones 100 px below the start's floor (a drop, jumps, a double jump back up), or a
/// bridge 80 px above it (a double jump up, a run, a drop); the exit beyond.
LevelData twoWays() {
    LevelData l = LevelData::makeEmpty("test_route", "Test", "sylvanox");
    l.objects.clear();
    l.bounds = {0, 0, 2400, 1200};
    l.killY = 1150.0f;
    l.objects.push_back(solid("a", {0, 800, 400, 200}));
    l.objects.push_back(solid("bridge", {460, 720, 480, 20}));
    l.objects.push_back(solid("s1", {500, 900, 80, 20}));
    l.objects.push_back(solid("s2", {700, 900, 80, 20}));
    l.objects.push_back(solid("s3", {860, 880, 60, 20}));
    l.objects.push_back(solid("b", {1000, 800, 1200, 200}));
    LevelObject start;
    start.id = "start";
    start.type = "player_start";
    start.layer = "gameplay";
    start.rect = {160, 778, 10, 22};
    l.objects.push_back(start);
    LevelObject exit;
    exit.id = "exit";
    exit.type = "exit";
    exit.layer = "gameplay";
    exit.rect = {1480, 736, 40, 64};
    l.objects.push_back(exit);
    l.startPowers.clear();  // no dash, no impulse: the jumps only
    l.intro.steps.clear();
    return l;
}

struct Small {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    LevelData level = twoWays();
    std::unique_ptr<GameWorld> w;
    Small() {
        content.reload();
        res.init(nullptr, &audio);
        WorldServices ws{res, audio, content, nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(ws, WorldMode::Arena);
        w->load(level);
        for (int i = 0; i < 30; ++i) stepWorld(*w, InputFrame{}, kSimDt);
    }
};

struct Shipped {
    ContentDatabase content;
    std::optional<LevelData> level;
    std::vector<InputFrame> slow;
    bool ok = false;
    Shipped() {
        content.reload();
        level = content.loadLevel("sylvanox_01");
        std::string why;
        ok = level && tas::readSeedReplay(std::string(kSlow), "sylvanox_01", slow, why);
    }
};

std::string floors(const std::vector<int>& v) {
    std::string s;
    for (size_t i = 0; i < v.size(); ++i) s += (i ? "-" : "") + std::to_string(v[i]);
    return s;
}

}  // namespace

TEST_CASE("tas route (2.123): a small level's graph — its places, its floors, the moves of the real physics, the same every time") {
    Small S;
    const Player& p = S.w->player();
    CHECK(p.airJumpCount() == 1);
    tas::RouteGraph g;
    g.build(*S.w, S.content, {});
    std::printf("  %d places, %d sols, %zu mouvements, %d simulations ; au sol %.0f px/s (%.0f avec le dash)\n", g.size(), g.segments(), g.edgeCount(),
                g.stats().simulations, static_cast<double>(g.floorSpeed(false)), static_cast<double>(g.floorSpeed(true)));
    CHECK(g.size() > 50);
    CHECK(g.segments() == 6);  // the start's floor, the bridge, three stones, the far floor
    // Her speed along a floor: running (the slide chained is no faster), more with the dash chained (both simulated).
    CHECK(std::abs(g.floorSpeed(false) - p.config().maxRunSpeed) < 1.0f);
    CHECK(g.floorSpeed(true) > g.floorSpeed(false) * 1.4f);
    // From the start's floor up to the bridge (80 px: more than a jump, 58 px): only the double jump, found by simulating it.
    const int start = g.locate(p.feet());
    CHECK(start >= 0);
    const int startFloor = g.node(start).segment;
    const int bridge = g.on({700.0f, 720.0f});
    CHECK(bridge >= 0);
    int up = 0, single = 0;
    for (int i = 0; i < g.size(); ++i)
        for (const tas::RouteGraph::Edge& e : g.edges(i))
            if (g.node(i).segment == startFloor && g.node(e.to).segment == g.node(bridge).segment) {
                CHECK(e.frames > 10.0f);
                if (e.needs != 0u) continue;  // (a move with the dash or the impulse, kept beside: Nova has neither here)
                up += e.move == tas::RouteGraph::Move::DoubleJump ? 1 : 0;
                single += e.move == tas::RouteGraph::Move::Jump ? 1 : 0;
            }
    CHECK(up >= 1);
    CHECK(single == 0);
    // The same graph every time (a pure function of the world).
    tas::RouteGraph again;
    again.build(*S.w, S.content, {});
    CHECK(again.size() == g.size());
    CHECK(again.edgeCount() == g.edgeCount());
}

TEST_CASE("tas route (2.123): the fastest itinerary, and the ways through other floors") {
    Small S;
    tas::RouteGraph g;
    g.build(*S.w, S.content, {});
    const Rect goal = {1480, 736, 40, 64};
    const int from = g.locate(S.w->player().feet());
    const tas::RouteGraph::Itinerary best = g.fastest(from, goal, 0u);
    CHECK(best.found);
    if (!best.found) return;
    std::printf("  le plus rapide : %.3f s, sols %s, %d double(s) saut(s)\n", static_cast<double>(best.seconds()), floors(best.segments).c_str(), best.airJumps);
    CHECK(best.nodes.size() == best.edges.size() + 1);
    CHECK(best.segments.front() == g.node(from).segment);
    CHECK(best.segments.size() >= 3);
    // Its frames are its moves' (a walk at full speed, an air move its simulated steps).
    float sum = 0.0f;
    for (const tas::RouteGraph::Edge& e : best.edges) sum += e.move == tas::RouteGraph::Move::Walk ? e.frames * 150.0f / g.floorSpeed(false) : e.frames;
    CHECK(std::abs(sum - best.frames) < 0.5f);
    // ... and never less than her running time over the gap (no move here goes faster than the run, the jumps included).
    CHECK(best.seconds() >= (1480.0f - S.w->player().feet().x - 10.0f) / 150.0f * 0.97f);
    // The ways through other floors: the stones below and the bridge above.
    const std::vector<tas::RouteGraph::Itinerary> alts = g.alternatives(from, goal, 0u, 8, 1.5f);
    for (const auto& a : alts) std::printf("  itinéraire : %.3f s, sols %s\n", static_cast<double>(a.seconds()), floors(a.segments).c_str());
    CHECK(alts.size() >= 2);
    if (alts.size() < 2) return;
    CHECK(alts.front().segments == best.segments);
    CHECK(alts[1].segments != best.segments);
    CHECK(alts[1].frames >= best.frames);
    bool viaBridge = false, viaStones = false;
    const int bridge = g.node(g.on({700.0f, 720.0f})).segment, stone = g.node(g.on({540.0f, 900.0f})).segment;
    for (const auto& a : alts)
        for (int s : a.segments) viaBridge = viaBridge || s == bridge, viaStones = viaStones || s == stone;
    CHECK(viaBridge);
    CHECK(viaStones);
    // A floor change banned: the fastest goes another way, no faster.
    std::set<uint64_t> ban{(static_cast<uint64_t>(best.segments[0]) << 32) | static_cast<uint32_t>(best.segments[1])};
    const tas::RouteGraph::Itinerary other = g.fastest(from, goal, 0u, &ban);
    CHECK(other.found);
    CHECK(other.segments != best.segments);
    CHECK(other.frames >= best.frames);
}

TEST_CASE("tas route (2.123): the route planner along an itinerary, played in the real world, reaches the exit") {
    Small S;
    tas::Course course(S.level, S.content, RunCategory::AnyPercent);
    CHECK(course.sectionEnds().size() == 1);
    if (course.sectionEnds().empty()) return;
    const int target = course.sectionEnds()[0];
    tas::RouteGraph g;
    g.build(*S.w, S.content, {});
    const Rect goal = tas::waypointBox(*S.w, course, target);
    const std::vector<tas::RouteGraph::Itinerary> alts = g.alternatives(g.locate(S.w->player().feet()), goal, 0u, 2, 1.5f);
    CHECK(alts.size() >= 2);
    tas::RoutePlanner planner(course);
    for (const auto& it : alts) {
        const tas::Plan pl = planner.along(*S.w, g, it, target, 0, tas::PlanBudget{});
        // Played in the world itself (a copy of the level loaded anew: the plan from the same state).
        Small T;
        bool reached = false;
        uint32_t prev = 0;
        for (InputFrame f : pl.frames) {
            f.pressed = f.held & ~prev;
            f.released = prev & ~f.held;
            prev = f.held;
            stepWorld(*T.w, f, kSimDt);
            reached = reached || T.w->player().box.intersects(goal) || T.w->state() != WorldState::Playing;
        }
        std::printf("  sols %s : plan de %zu images (le graphe : %.0f), %s\n", floors(it.segments).c_str(), pl.frames.size(), static_cast<double>(it.frames),
                    reached ? "la sortie atteinte" : "la sortie manquée");
        CHECK(pl.arrives);
        CHECK(reached);
    }
}

TEST_CASE("tas route (2.123): the 1:25.567 run against the graph, section by section (never a bound)") {
    Shipped S;
    if (!S.ok) return;
    tas::Course course(*S.level, S.content, RunCategory::AnyPercent);
    tas::Sim sim(S.content, *S.level, course, RunCategory::AnyPercent);
    const tas::RunStudy g = sim.study(S.slow);
    CHECK(g.finishes());
    const tas::RouteStudy rs = tas::studyRoutes(sim, g, S.content);
    CHECK(rs.sections.size() == 7);
    if (rs.sections.size() != 7) return;
    for (const tas::RouteSection& r : rs.sections) std::printf("  %s\n", tas::describeRouteSection(r).c_str());
    // Section 1: the run starts with the double jump (Nova has it from the start), the graph has two ways there.
    const tas::RouteSection& s1 = rs.sections[0];
    CHECK(s1.runAirJumps >= 1);
    CHECK(s1.found && !s1.mechanism);
    CHECK(s1.routes >= 2);
    // Behind the moving platforms (section 3: o186 to o188; section 5: the lift o266): no itinerary — they are not in it.
    CHECK(!rs.sections[2].found);
    CHECK(!rs.sections[4].found);
    // Behind an arena's door (section 4): only with the doors open — a mechanism, never a round of the routes.
    CHECK(rs.sections[3].found && rs.sections[3].mechanism);
    // Never a lower bound: the best run is faster than the graph's fastest itinerary in a section (its moves are the
    // library's, not every move there is) — a bound must never exceed the truth, so the floor does not use it.
    bool beaten = false;
    for (const tas::RouteSection& r : rs.sections)
        if (r.found && !r.mechanism && r.runSeconds < r.fastest.seconds()) beaten = true;
    CHECK(beaten);
}

TEST_CASE("tas route (2.123): the route planner finishes the 1:25.567 run's last section sooner") {
    Shipped S;
    if (!S.ok) return;
    tas::Course course(*S.level, S.content, RunCategory::AnyPercent);
    tas::Sim sim(S.content, *S.level, course, RunCategory::AnyPercent);
    const tas::RunStudy g = sim.study(S.slow);
    const size_t last = course.sectionEnds().size() - 1;
    const size_t f0 = g.sectionStart(last);
    sim.arena().restore(sim.origin());
    for (size_t k = 0; k < f0; ++k) sim.arena().step(S.slow[k]);
    auto from = sim.take();
    sim.arena().save(*from);
    const int target = course.sectionEnds()[last];
    std::shared_ptr<const tas::RouteGraph> graph = tas::routeGraphFor(sim.world(), course, S.content, static_cast<int>(last), false);
    const std::vector<tas::RouteGraph::Itinerary> its =
        graph->alternatives(graph->locate(sim.world().player().feet()), tas::waypointBox(sim.world(), course, target), graph->carried(sim.world().player()), 3, 1.5f);
    CHECK(its.size() >= 2);
    tas::RoutePlanner planner(course);
    float best = 1.0e9f;
    for (const auto& it : its) {
        sim.arena().restore(*from);
        const tas::Plan pl = planner.along(sim.world(), *graph, it, target, S.slow[f0 - 1].held, tas::PlanBudget{});
        sim.arena().restore(*from);
        uint32_t prev = S.slow[f0 - 1].held;
        std::vector<InputFrame> frames = pl.frames;
        InputFrame tail;
        if (!frames.empty()) tail.held = frames.back().held & ~tas::keyBit(Action::Jump), tail.moveX = frames.back().moveX;
        for (int k = 0; k < 30; ++k) frames.push_back(tail);
        for (InputFrame f : frames) {
            f.pressed = f.held & ~prev;
            f.released = prev & ~f.held;
            prev = f.held;
            sim.arena().step(f);
            if (sim.atExit()) {
                best = std::min(best, sim.world().timer().elapsed());
                break;
            }
        }
    }
    sim.give(std::move(from));
    std::printf("  la dernière section suivie le long du graphe : fin à %.3f s (la course : %.3f s)\n", static_cast<double>(best), static_cast<double>(g.clock));
    CHECK(best < g.clock);
}

TEST_CASE("tas route (2.123): a search is given the route plans (off: none)") {
    Shipped S;
    if (!S.ok) return;
    tas::Course course(*S.level, S.content, RunCategory::AnyPercent);
    tas::Sim sim(S.content, *S.level, course, RunCategory::AnyPercent);
    const tas::RunStudy g = sim.study(S.slow);
    const size_t last = course.sectionEnds().size() - 1;
    tas::SearchOptions o;
    o.category = RunCategory::AnyPercent;
    o.threads = 1;
    o.budgetSeconds = 4.0;
    o.seed = 7;
    o.refine = false;
    o.planner = false;
    o.arenaPlans = false;
    o.routePlans = true;
    o.startRun.assign(S.slow.begin(), S.slow.begin() + static_cast<std::ptrdiff_t>(g.sectionStart(last)));
    const tas::SearchOutcome out = tas::search(S.content, *S.level, o);
    std::printf("  graphe des routes : %lld appel(s), %lld plan(s), %lld gardé(s), %lld arrivé(s), %lld section(s) gagnée(s)\n", static_cast<long long>(out.route.calls),
                static_cast<long long>(out.route.plans), static_cast<long long>(out.route.kept), static_cast<long long>(out.route.arrivals),
                static_cast<long long>(out.route.wins));
    CHECK(out.route.calls >= 1);
    CHECK(out.route.plans >= 1);
    CHECK(out.route.steps > 0);
    o.routePlans = false;
    o.budgetSeconds = 2.0;
    const tas::SearchOutcome off = tas::search(S.content, *S.level, o);
    CHECK(off.route.calls == 0);
}

TEST_CASE("tas route (2.123): every thought of the route graph is worded") {
    struct Case {
        const char* code;
        std::vector<double> n;
    };
    const std::vector<Case> cases = {
        {"route_seen", {2.833, 7, 3.242, 12}},
        {"route_gain", {0.059, 7, 85.508}},
        {"route_focus", {9.1, 1, 3, 8.6}},
    };
    for (const Case& c : cases) {
        TasThought t;
        t.kind = "observe";
        t.code = c.code;
        t.n = c.n;
        const std::string text = tasThoughtText(t);
        CHECK(!text.empty());
        CHECK(text.find("%") == std::string::npos);
        CHECK(text != c.code);
        std::printf("  %s : %s\n", c.code, text.c_str());
    }
    CHECK(tasStrategyLabel("route") != "route");
    CHECK(tasSourceLabel("route") != "route");
}
