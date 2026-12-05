#pragma once

// 2.123 (docs/TAS.md « Le graphe de routes »): the search optimises the way it has very well, but almost never tries a
// really different one — a start that works is kept, and nothing sends the beam back to look at that place again. The
// route graph is a map of the places where Nova can stand, joined by the jumps, double jumps, wall jumps, dashes and
// drops she can really do there, found by SIMULATING her physics (game/raid/nav/BodySim: the copy the planner plays,
// checked against the real Player), never guessed; each move costs the frames it took in that simulation.
//
// * The places: along the top of every solid floor, one-way platform and crumbling platform of a span of the level
//   (one every 16 px, room for her body above, out of spikes and deadly liquids), up the ladders. The places joined by
//   walking or a ladder are a floor (a segment).
// * The moves: walking along a floor (at her fastest sustained speed there, simulated: running, or the dash chained when
//   she carries it), climbing a ladder, and from each floor to each surface of another floor within reach, from its two
//   best takeoffs, standing and at full speed, every move of the raid's library (game/raid/nav/Maneuver.h: a drop, the
//   jumps held more or less, the double and triple jump, a dash in the air or on the ground, the long jump, the impulse,
//   the wall jumps of a chimney) and the climbs of a wall in front (Climb: the double jump, the slide that gives the air
//   jump back, the wall jump, the double jump straight up along the wall — as the runs climb): the FASTEST that lands on
//   that surface, per set of powers it needs (a move that needs the dash is kept beside the one that does not). The
//   bounce pads launch the body in the simulation as they launch Nova. A power gate whose power the level gives is open
//   in the copy; the moves that cross it need that power.
// * What Nova can do at a place depends on what she carries: the itinerary is searched on (place, powers), a tablet of
//   the span adding its power when the way passes it.
// * Not in it: the moving platforms (their place depends on their zone's clock: 2.120), the enemies, the grapple, the
//   glide and the teleport (BodySim does not play them), the doors that a mechanism opens (a closed door blocks; with
//   `openDoors`, it is open and the moves through it are marked: a section behind a mechanism is the waits' and the
//   arenas' — 2.118, 2.119).
//
// What uses it: studyRoutes (the best run's sections against the graph's fastest itinerary: --route-report), the route
// planner (RoutePlanner::along: the planner's copy aimed at each floor of the itinerary in turn, then at the section's
// end), the beam (SearchOptions::routePlans: those plans offered as leads, source « route ») and a training (main.cpp,
// planRoutes: a faster run verified at once, or the round on the section where a plan along an itinerary, played in the
// real game, beats the best run). Never a bound: an itinerary is made of the moves the library has, not of every move
// there is (docs/TAS.md: the best run beats it in a section, tests/test_tas_route.cpp).
//
// Deterministic, generic (nothing here knows a level). Tool code only: nothing of the simulation changes.

#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "game/gameplay/InputFrame.h"
#include "game/raid/nav/BodySim.h"
#include "tools/tas/Planner.h"

namespace cosmic {
class ContentDatabase;
class GameWorld;
class Player;
}  // namespace cosmic

namespace cosmic::tas {

class Course;
class Sim;
struct RunStudy;

class RouteGraph {
public:
    enum class Move : uint8_t { Walk, Climb, Drop, DropThrough, Jump, DoubleJump, TripleJump, WallJump, Dash, LongJump, Impulse };
    struct Node {
        Vec2 feet;
        int segment = -1;
        uint32_t surface = 0;  // the collider it stands on (a ladder: its own id)
        bool ladder = false;
    };
    struct Edge {
        int to = 0;
        float frames = 0.0f;   // the simulated move's steps to its landing (a walk: at full running speed)
        Move move = Move::Walk;
        uint32_t needs = 0;    // bits of powers()
        bool door = false;     // through a door closed in the world it was built from (Options::openDoors)
        bool running = false;  // an air move from a takeoff at full speed (else standing)
    };
    struct Options {
        float x0 = -1.0e9f, x1 = 1.0e9f;  // the span built (the level's x)
        bool openDoors = false;           // the closed doors open (the moves through them: Edge::door)
        int maxSimulations = 60000;       // a bound on the cost
    };
    /// Built from `w` now (its doors, its gates, its colliders) with the shipped powers of `content`.
    void build(const GameWorld& w, const ContentDatabase& content, const Options& o);

    int size() const { return static_cast<int>(nodes_.size()); }
    const Node& node(int i) const { return nodes_[static_cast<size_t>(i)]; }
    const std::vector<Edge>& edges(int i) const { return edges_[static_cast<size_t>(i)]; }
    size_t edgeCount() const;
    int segments() const { return segments_; }
    /// The powers a move or a gate may need, by bit (their ids: « dash », « impulse », « triple_jump », a gate's).
    const std::vector<std::string>& powers() const { return powers_; }
    uint32_t bit(const std::string& power) const;
    /// The powers `p` carries, as bits.
    uint32_t carried(const Player& p) const;
    /// The place under `feet` (within a few px), else the nearest within `reach` (one below preferred); -1.
    int locate(Vec2 feet, float reach = 48.0f) const;
    /// The place `feet` stands on exactly (14 px across, 6 px up or down), -1.
    int on(Vec2 feet) const;
    /// The powers a tablet gives at place `n` (a hop under it), as bits.
    uint32_t tabletBits(int n) const { return n >= 0 && n < size() ? tabletAt_[static_cast<size_t>(n)] : 0u; }

    struct Itinerary {
        bool found = false;
        float frames = 0.0f;
        std::vector<int> nodes;     // the start's to the goal's
        std::vector<Edge> edges;    // edges[i]: nodes[i] -> nodes[i + 1]
        std::vector<int> segments;  // the floors it stands on, in order
        bool door = false;          // through a door that was closed
        int airJumps = 0, wallJumps = 0, dashes = 0, impulses = 0;
        float seconds() const { return frames / 120.0f; }
    };
    /// The fastest itinerary from place `from` to a place where her body touches `goal`, carrying `carried` (bits), the
    /// tablets of the span on the way adding theirs; `banned`: floor changes it must not make (a << 32 | b).
    Itinerary fastest(int from, const Rect& goal, uint32_t carried, const std::set<uint64_t>* banned = nullptr) const;
    /// The place reachable from `from` (carrying `carried`, the tablets on the way adding theirs) nearest to `goal`'s
    /// centre (where a section with no itinerary is stuck), -1.
    int closest(int from, const Rect& goal, uint32_t carried) const;
    /// Itineraries through other floors (each the fastest with one more floor change of an earlier one banned), the
    /// fastest first, at most `k`, none slower than `ratio` × the fastest.
    std::vector<Itinerary> alternatives(int from, const Rect& goal, uint32_t carried, int k, float ratio) const;

    /// Her fastest sustained speed along a floor (px/s; simulated: the run, the slide chained, the dash and the long jump
    /// chained), without and with the dash: a walk's frames in an itinerary.
    float floorSpeed(bool dash) const { return floor_[dash ? 1 : 0]; }

    struct Stats {
        int simulations = 0;
        int64_t bodySteps = 0;
        int pairs = 0;
        int byMove[11] = {};
        double ms = 0.0;
    };
    const Stats& stats() const { return stats_; }
    static const char* moveName(Move m);

    static constexpr float kStep = 16.0f;
    static constexpr float kReachUp = 240.0f;
    static constexpr float kReachAcross = 320.0f;
    static constexpr float kReachDown = 480.0f;

private:
    void addEdge(int a, const Edge& e);
    std::vector<Node> nodes_;
    std::vector<std::vector<Edge>> edges_;
    int segments_ = 0;
    std::vector<std::string> powers_;
    struct Tablet {
        Rect box;
        uint32_t bit = 0;
    };
    std::vector<Tablet> tablets_;
    std::vector<uint32_t> tabletAt_;       // per node: the bits its body takes from a tablet
    std::vector<std::vector<int>> cols_;  // nodes by column of 64 px
    float colX0_ = 0.0f;
    float run_ = 150.0f, floor_[2] = {150.0f, 150.0f};
    Stats stats_;
};

/// One section of a run against the route graph (studyRoutes).
struct RouteSection {
    int section = 0;            // 0-based
    float clockFrom = 0.0f;     // the run's clock at its start
    float runSeconds = 0.0f;    // the run's time over it
    bool found = false;         // an itinerary to its end (doors as they were)
    bool mechanism = false;     // ... only through a door that was closed (built again with the doors open)
    RouteGraph::Itinerary fastest;
    int routes = 0;             // itineraries through different floors within RouteStudy::kRatio of the fastest
    float secondSeconds = -1.0f;  // the second of them (negative: none)
    std::vector<int> runSegments;  // the floors the run stood on, in order
    bool follows = false;       // the run's floors are the fastest itinerary's
    int runAirJumps = 0, runWallJumps = 0, runDashes = 0;  // what the run did in it
    int nodes = 0, edges = 0, simulations = 0;
    Vec2 stuck{-1.0f, -1.0f};  // no itinerary: the reachable place nearest to its end
    float floorRun = 0.0f, floorDash = 0.0f;  // RouteGraph::floorSpeed
    double ms = 0.0;
    float gap() const { return found ? runSeconds - fastest.seconds() : 0.0f; }
};
struct RouteStudy {
    std::vector<RouteSection> sections;
    float clock = -1.0f;
    double ms = 0.0;
    static constexpr float kRatio = 1.5f;
    static constexpr int kAlternatives = 12;
};
/// Each section of `g` (a run studied from the load, it finishes): the graph of its span built from the run's world at
/// the section's start, the fastest itinerary from where Nova is to the section's end with what she carries, the
/// distinct ways (other floors), the run's own floors and moves there.
RouteStudy studyRoutes(Sim& sim, const RunStudy& g, const ContentDatabase& content);
/// One line for the log (French, like the tool's log).
std::string describeRouteSection(const RouteSection& r);
/// An itinerary's moves through the air (French: the move, from where to where, its frames), for the log.
std::string describeItinerary(const RouteGraph& graph, const RouteGraph::Itinerary& it);

/// The section's graph (built at its start from the world, `w`) and its fastest itinerary to `target` (a waypoint of
/// `course`), cached per section and doors (one per thread; graphs shared by the threads of a process).
std::shared_ptr<const RouteGraph> routeGraphFor(const GameWorld& w, const Course& course, const ContentDatabase& content, int section, bool openDoors);
/// The box Nova must touch for waypoint `wp` of `course` in `w` (its entity's; else around its feet).
Rect waypointBox(const GameWorld& w, const Course& course, int wp);

/// The route planner: the planner's copy of Nova (BodySim, Terrain) aimed at each floor of an itinerary in turn — the
/// first arrival on it (anywhere on it) —, then at the waypoint; the plans chained in the copy. Stops at a tablet (her
/// powers change: the real game decides) or when a leg does not arrive. One per thread.
class RoutePlanner {
public:
    explicit RoutePlanner(const Course& course);
    ~RoutePlanner();
    RoutePlanner(const RoutePlanner&) = delete;
    RoutePlanner& operator=(const RoutePlanner&) = delete;
    /// From `w` now along `it` of `graph` to waypoint `target`: the frames (from now), where the copy says she is after
    /// each, whether the last leg arrived at the waypoint.
    Plan along(const GameWorld& w, const RouteGraph& graph, const RouteGraph::Itinerary& it, int target, uint32_t prevHeld, const PlanBudget& budget);
    PlanStats stats;

private:
    const Course& course_;
    std::unique_ptr<raid::nav::Terrain> terrain_;
};

/// What the route graph did in a search (all threads).
struct RouteStats {
    int64_t calls = 0;     // itineraries planned along (a section's start, a state of the beam)
    int64_t plans = 0;     // plans offered to the beam
    int64_t arriving = 0;  // ... that reach the section's end in the copy
    int64_t kept = 0;      // plans with a state the beam kept on its merit
    int64_t arrivals = 0;  // plans played to the section's end in the real game
    int64_t wins = 0;      // sections whose winner came from a route plan
    int64_t steps = 0;     // BodySim steps
    double ms = 0.0;       // time it took (the graphs built included)
    void add(const RouteStats& o) {
        calls += o.calls, plans += o.plans, arriving += o.arriving, kept += o.kept, arrivals += o.arrivals, wins += o.wins, steps += o.steps;
        ms += o.ms;
    }
};

}  // namespace cosmic::tas
