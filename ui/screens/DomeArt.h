#pragma once
// Raid 2 « L'HORLOGER » (docs/HORLOGER.md §23 « Le Dôme, un mécanisme vivant »), display only: the stage of LE DÔME drawn
// as the maquette the owner validated — a living mechanism: the gears of its corners turning, its pendulum and escapement,
// the brass dial and its rays, the hands (the hour hand follows the repair of the six worlds, the other ticks the
// seconds), six animated portals (each world's own picture drifting behind its glass, its guardian asleep, awake or fallen,
// its gauge, the particles of its law of time), la Montée at the centre (its crown, its steps lit one per guardian fallen,
// l'Innommé sealed behind the seal of the six, or waiting in its rift once the six fell) and the labels of each.
//
// Only textures and soft lights (tools/assetgen/characters/horloger_dome.py, the films' pictures of
// assets/stories/horloger/, the guardians' own sheets): never a plain shape. Every state drawn comes from the Dôme's state
// (raid::DomeState: the server's, or the administrators' local test): nothing is invented, nothing is sent; the particles
// and the dust have their own random numbers (never the game's).

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "engine/core/Math.h"
#include "game/raid/Horloger.h"

namespace cosmic {

class Renderer;
class ResourceManager;
class UIContext;

namespace horlogerdome {
struct Layout;
}

namespace domeart {

/// The maquette's Dôme, in its units (the game scales one unit to its screen: horlogerdome::Layout::unit).
constexpr float kStageW = 888.0f, kStageH = 740.0f;
constexpr float kCentreX = 410.0f, kCentreY = 370.0f;  // the dial's centre
constexpr float kDialR = 300.0f;                       // its radius
constexpr float kPortalOrbit = 215.0f;                 // the portals, from its centre
constexpr float kPortalR = 52.0f;                      // a portal's radius
constexpr float kPortalRing = 66.0f;                   // its gauge's outer edge (a portal's box: twice this)
/// La Montée and l'Innommé, in the dial's centre (their box, with their label).
constexpr float kCoreX0 = 298.0f, kCoreY0 = 230.0f, kCoreX1 = 522.0f, kCoreY1 = 515.0f;
constexpr float kCoreLabelY = 494.0f;
/// A label: its height, its fonts (units).
constexpr float kPlateH = 38.0f, kPlateTitle = 12.5f, kPlateSub = 11.5f;

/// A world's portal on the stage (units), by its hour on the dial.
Vec2 portalAt(int hour);
/// Where its label stands (units): `side` -1 its right edge there, 0 centred, 1 its left edge there.
struct Anchor {
    Vec2 at;
    int side = 0;
};
Anchor labelAt(int hour);

/// What the Dôme draws of a world, read from its state (never invented).
struct WorldLook {
    bool open = false;            // its map exists (closed: its iris shut, nothing moves in it)
    bool lawMad = true;           // its law of time still mad (repair under 100 %): its particles follow the law
    float repair = 0.0f;          // 0..1
    raid::BossState boss = raid::BossState::Asleep;
    Color color{255, 255, 255, 255};
    std::string dir, bossEnemy;   // « serre », « jardinier »
    int hour = 12;
};
WorldLook lookOf(const raid::DomeWorld& w);
/// The particles a world sheds (by its folder): « leaf », « snow », « ember », « stone », « page », « cog » (« mote »: another).
std::string particleOf(const std::string& dir);

/// The centre: how many steps of la Montée are lit (one per guardian fallen, all once the route is open), whether the six
/// fell (the rift open, l'Innommé waiting), l'Innommé pushed back.
struct CoreLook {
    int fallen = 0, total = 6, lit = 0;
    bool open = false;
    raid::InnommeState innomme = raid::InnommeState::Sealed;
};
constexpr int kSteps = 14;
CoreLook coreLookOf(const raid::DomeState& d);

/// The labels' second lines (French; translated as they are drawn).
std::string worldSub(const raid::DomeWorld& w);
std::string coreSub(const raid::DomeState& d);

/// The stage: its particles and its dust (display only), its textures, and everything it draws.
class DomeStage {
public:
    /// The particles of the worlds and the dust (`dt` in seconds; the Dôme's state as drawn).
    void update(float dt, const raid::DomeState& d);
    /// The stage of `l` (its window, its unit), `selected` the world chosen (its index; coreIndex: the centre). A state
    /// without worlds (an event's state unknown: ui/screens/HorlogerFigure) draws the mechanism alone, without la Montée;
    /// `l` without labels (its `labels` empty, its `coreLabel` empty) draws none.
    void draw(UIContext& ui, ResourceManager& res, const horlogerdome::Layout& l, const raid::DomeState& d, int selected, float clock);
    /// The particles alive (tests).
    int particles() const;
    /// A card of the Dôme (a label, the list's lines, the card of the world chosen, the panel): its dark glass, its rim
    /// tinted `rim` (`strong`: the thicker rim of the one chosen), its corners `radius` px — the labels' nine-slice.
    void card(Renderer& r, ResourceManager& res, const Rect& box, float radius, Color rim, bool strong);
    /// A world's coloured dot centred at `c`, `size` px across.
    void dot(Renderer& r, ResourceManager& res, Vec2 c, float size, Color color);

private:
    struct Particle {
        Vec2 p, v;
        float life = 0.0f, max = 3.0f, rot = 0.0f, spin = 0.0f, gravity = 0.0f, angle = 0.0f, radius = 0.0f;
        int frame = 0, dir = 1, tint = 0;
        bool frozen = false;
    };
    struct Mote {
        Vec2 p;
        float speed = 6.0f, phase = 0.0f;
    };
    struct Art;
    Art& art(ResourceManager& res);
    float random();
    void spawn(size_t k, const WorldLook& w);

    std::shared_ptr<Art> art_;  // its sheets and textures, loaded once (the resources outlive the scene)

    std::vector<std::vector<Particle>> parts_;
    std::vector<float> spawnClock_;
    std::vector<Mote> dust_;
    uint32_t seed_ = 12345u;
};

/// The Dôme's emblem in `box` (the pause's « Contributions »: its tile): two of its gears turning, meshed (the films' pixel
/// art, animated by `t`), tinted `tint`.
void drawEmblem(Renderer& r, ResourceManager& res, const Rect& box, float t, Color tint);

/// Every sheet and the clips the Dôme draws (tests: each exists in its sheet), and its single textures.
const std::vector<std::pair<std::string, std::vector<std::string>>>& clipsUsed();
const std::vector<std::string>& texturesUsed();

}  // namespace domeart

}  // namespace cosmic
