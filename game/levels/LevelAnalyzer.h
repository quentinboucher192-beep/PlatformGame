#pragma once

#include <memory>
#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "game/levels/LevelData.h"

namespace cosmic {

class ContentDatabase;

/// Shortcut detector for levels.
///
/// The level is rasterised at 8 px; a cell is free when the player's box fits there. The
/// player's abilities in this level (start powers, powers picked up) give how high above a
/// support it can rise (jumps, impulse, upward teleport) and how far it can travel in the air
/// (dash, glide). Supports are floors and platforms, walls (climbable with wall jumps),
/// ladders, updrafts, bounce pads and grapple points. Deadly liquids (lava swum with the lava suit) and the bottom of the
/// level are forbidden. The model is deliberately generous: it over-estimates what a very
/// good player can do, so a route it does not find does not exist.
///
/// The shortest possible route from the start to the exit is then compared with the intended
/// route, which goes through every checkpoint in order. A checkpoint far from the shortest
/// route, or a shortest route much shorter than the intended one, is reported.
struct LevelAnalysis {
    struct Checkpoint {
        std::string label;
        Vec2 pos;
        float distanceToRoute = 0.0f;  // px between the checkpoint and the shortest route
        bool skipped = false;
    };

    bool reachable = false;          // the exit can be reached at all
    float shortestRoute = 0.0f;      // px, start -> exit, any route
    float intendedRoute = 0.0f;      // px, start -> checkpoints in order -> exit
    float ratio = 1.0f;              // shortest / intended
    float maxRise = 0.0f;            // px a player can rise above a support (abilities)
    float airReach = 0.0f;           // px of horizontal travel in the air
    bool reachesTop = false;         // a reachable cell touches the top of the level
    std::vector<Checkpoint> checkpoints;
    std::vector<Vec2> route;         // shortest route (cell centres, feet)
    std::vector<Vec2> intendedPath;  // route through every checkpoint (feet)
    struct Bypass {
        Rect door;
        std::vector<Vec2> route;  // way around the closed door
    };
    std::vector<Bypass> doorBypasses;
    std::vector<std::string> problems;

    bool ok() const { return problems.empty(); }
};

/// 2.242 (La Forge noyée): the lava suit, counted as a power by the model: a « lava_suit » pickup in the level, or in
/// LevelAnalyzerOptions::extraPowers. With it the lava pools are swum as water within its 8 s reserve (from the nearest air,
/// no crossing under the lava longer than the reserve swims); the lava geysers still kill.
inline constexpr const char* kLavaSuitPower = "lava_suit";
/// 2.242: a mount that floats on lava (the Scorielle), counted as a power: an enemy whose mount floats on lava in the level,
/// or this in extraPowers (ridden from the start). With it the top of every lava pool is a floor.
inline constexpr const char* kLavaMountPower = "lava_mount";

struct LevelAnalyzerOptions {
    /// Shortest / intended below this ratio: shortcut.
    float minRatio = 0.85f;
    /// A checkpoint farther than this from the shortest route is skipped.
    float skipDistance = 192.0f;
    /// A closed door that can be walked around within this distance is useless.
    float doorDetour = 4000.0f;
    /// Powers available besides the level's start powers and pickups (campaign context). 2.242: kLavaSuitPower
    /// (« lava_suit ») for the lava suit worn from the start (L'Outremonde: the « combinaison » found).
    std::vector<std::string> extraPowers;
};

LevelAnalysis analyzeLevel(const LevelData& level, const ContentDatabase& content, const LevelAnalyzerOptions& opt = {});

/// 2.185: lengths (px) of the shortest routes from one feet position to others in the same
/// movement model (doors open, linked portals taken); infinite where there is none. Secrets are
/// checked with it: reachable from the start, and the exit reachable from them.
std::vector<float> routesFrom(const LevelData& level, const ContentDatabase& content, Vec2 from, const std::vector<Vec2>& targets,
                              const LevelAnalyzerOptions& opt = {});

/// Solid columns ("gates") hanging from the top of the level above every skipped
/// checkpoint, stopping `clearance` px above the intended route (never across it): the
/// route then has to pass by the checkpoint. Snapped to the 16 px tile grid.
std::vector<Rect> suggestGates(const LevelData& level, const LevelAnalysis& a, float clearance = 112.0f, float width = 48.0f,
                               bool deviationGates = false);

/// Power slots planning: the intended route cut at each checkpoint, and for every section
/// what its obstacles ask for (power gates, grapple points, updrafts, receptors) plus the
/// powers the movement model needs to reach the next checkpoint.
struct PowerSection {
    std::string label;  // checkpoint opening the section ("" = the start)
    Vec2 pos;           // its feet
    /// Obstacles on the route: each entry is satisfied by one of its powers.
    std::vector<std::vector<std::string>> needs;
    /// Extra powers the model needs to reach the end of the section with `needs` only.
    std::vector<std::string> movement;
    bool reachable = true;  // with needs + movement (false: more than single additions)
};
/// `preferred`: powers tried first when a section needs more movement (the level's core).
std::vector<PowerSection> powerSections(const LevelData& level, const ContentDatabase& content,
                                        const std::vector<std::string>& preferred = {});

/// Power stations: tablets placed on the route so that every obstacle asking for a power can
/// be passed with the level's power slots, whatever the player chose to carry before (a
/// power left on a tablet stays there, so nothing is ever lost).
struct PowerStation {
    std::string section;  // checkpoint opening the section ("" = start)
    bool midSection = false;
    Vec2 sign;            // feet of the sign announcing the powers of the section
    std::vector<std::pair<std::string, Vec2>> tablets;  // power, centre of the tablet
    std::vector<std::string> upcoming;                  // powers the section asks for
};
std::vector<PowerStation> planPowerStations(const LevelData& level, const ContentDatabase& content);

/// The intended route of the level (feet positions, start -> checkpoints in progress order
/// -> exit), computed with every power of the game: the progress bar measures along it.
std::vector<Vec2> intendedRoute(const LevelData& level, const ContentDatabase& content);

/// Distances TO a place over the movement model of the analysis (the moves shortest routes take,
/// reversed: falling anywhere, rising and moving sideways within the reach of a support), with
/// every power of the game and the doors open. The machine's search (docs/TAS.md) measures with
/// it how far Nova's feet are from the next checkpoint (or collectible, or the exit) along the
/// level's own geometry, wherever she is.
class LevelNavigator {
public:
    LevelNavigator(const LevelData& level, const ContentDatabase& content);
    ~LevelNavigator();
    LevelNavigator(const LevelNavigator&) = delete;
    LevelNavigator& operator=(const LevelNavigator&) = delete;

    /// Distances (px) from every cell to `targetFeet`; dist empty when the target is in no free cell.
    struct Field {
        std::vector<float> dist;
        bool valid() const { return !dist.empty(); }
    };
    Field fieldTo(Vec2 targetFeet) const;
    /// The distance from `feet` (the nearest cell of the model within a few cells that has one),
    /// infinity when none.
    float distance(const Field& f, Vec2 feet) const;
    /// The feet of the free cell nearest to `p` (`p` when none).
    Vec2 snap(Vec2 p) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

/// Writes a PPM picture of the analysis (terrain, reachable space, routes, checkpoints).
bool writeAnalysisImage(const LevelData& level, const ContentDatabase& content, const LevelAnalysis& a, const std::string& path,
                        const LevelAnalyzerOptions& opt = {});

}  // namespace cosmic
