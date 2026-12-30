#include "tools/tas/Route.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <queue>
#include <unordered_map>

#include "engine/physics/PhysicsWorld.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"
#include "game/levels/LevelData.h"
#include "game/player/Player.h"
#include "game/powers/Power.h"
#include "game/raid/nav/Maneuver.h"
#include "game/raid/nav/Terrain.h"
#include "tools/tas/Course.h"
#include "tools/tas/Sim.h"

namespace cosmic::tas {

using raid::nav::Body;
using raid::nav::BodySim;
using raid::nav::Harm;
using raid::nav::Kit;
using raid::nav::Program;

namespace {

constexpr float kColumn = 64.0f;
// What never blocks a body in the graph: the moving platforms (their place depends on their zone's clock), the players'
// bodies, the enemies' own walls.
constexpr uint32_t kIgnore = ColliderTag::Moving | ColliderTag::Teammate | ColliderTag::EnemyOnly;
constexpr float kTabletReach = 60.0f;  // px under a tablet a place takes it from (a hop)

double msSince(std::chrono::steady_clock::time_point t0) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); }

/// Its bit among the graph's powers, by behavior (the moves' needs: raid::nav::Need) or by id (a gate's).
uint32_t powerBit(const std::vector<std::string>& powers, const std::string& id, const std::string& behavior) {
    if (behavior == "dash") return raid::nav::NeedDash;
    if (behavior == "impulse") return raid::nav::NeedImpulse;
    if (behavior == "air_jump") return raid::nav::NeedExtraJump;
    for (size_t i = 3; i < powers.size(); ++i)
        if (powers[i] == id) return 1u << i;
    return 0;
}

/// The copy the moves are simulated in: the level's physics (the moving platforms off), the body's surroundings
/// (ladders, water, updrafts), the bounce pads (they launch the body as BouncePadEntity launches Nova), the lasting
/// dangers and the void.
struct Copy {
    PhysicsWorld ph;
    Rect bounds;
    float killY = 1.0e9f;
    std::vector<Rect> hazards;
    struct Env {
        Rect box;
        int kind = 0;  // 0 ladder, 1 water, 2 updraft
        float strength = 0.0f;
    };
    std::vector<Env> env;
    struct Pad {
        Rect box;
        float power = 430.0f;
    };
    std::vector<Pad> pads;
    struct Wall {
        Rect box;
        uint32_t bit = 0;  // a gate: its power; 0: a door
    };
    std::vector<Wall> opened;  // gates and doors open in the copy
};

class CopyArena : public raid::nav::Arena {
public:
    explicit CopyArena(const Copy& c) : c_(c) {}
    const PhysicsWorld& physics() const override { return c_.ph; }
    void begin() override {}
    void end() override {}
    void advance(Body& b, const BodySim& sim, int /*k*/) override {
        b.onLadder = false;
        b.inWater = false;
        b.updraft = 0.0f;
        b.speedMultiplier = 1.0f;
        for (const Copy::Env& e : c_.env) {
            if (!e.box.intersects(b.box)) continue;
            if (e.kind == 0) {
                b.onLadder = true;
                b.ladderRect = e.box;
            } else if (e.kind == 1) {
                b.inWater = true;
            } else {
                b.updraft = std::max(b.updraft, e.strength);
            }
        }
        // BouncePadEntity::onPlayerStay: falling onto it (her bottom within 10 px of its top) launches her up.
        for (const Copy::Pad& p : c_.pads) {
            if (!p.box.intersects(b.box) || b.vel.y < -10.0f || b.box.bottom() > p.box.y + 10.0f) continue;
            b.vel.y = -p.power;
            b.grounded = false;
            b.coyote = 0.0f;
            b.jumpCut = false;
            b.airJumpsLeft = sim.kit().airJumps;
            if (b.state == PlayerState::Slide || b.state == PlayerState::Climb || b.state == PlayerState::WallSlide) b.state = PlayerState::Jump;
        }
        ++steps;
    }
    Harm harm(const Rect& box, int /*k*/) const override {
        if (box.y > c_.killY || box.y > floorY) return Harm::Void;
        for (const Rect& h : c_.hazards)
            if (h.intersects(box)) return Harm::Hazard;
        return Harm::None;
    }
    float floorY = 1.0e9f;
    int64_t steps = 0;

private:
    const Copy& c_;
};

struct Blocks {
    std::vector<Rect> solids;
    std::vector<std::vector<int>> cols;
    float x0 = 0.0f;
    void index(const PhysicsWorld& ph, const Rect& bounds) {
        for (const Collider& c : ph.colliders())
            if (c.enabled && !c.dynamic && c.kind == ColliderKind::Solid && (c.tags & kIgnore) == 0) solids.push_back(c.box);
        x0 = bounds.x - 256.0f;
        cols.assign(static_cast<size_t>(std::max(1.0f, (bounds.w + 512.0f) / kColumn) + 1), {});
        for (size_t i = 0; i < solids.size(); ++i) {
            const int c0 = std::clamp(static_cast<int>((solids[i].x - x0) / kColumn), 0, static_cast<int>(cols.size()) - 1);
            const int c1 = std::clamp(static_cast<int>((solids[i].right() - x0) / kColumn), 0, static_cast<int>(cols.size()) - 1);
            for (int c = c0; c <= c1; ++c) cols[static_cast<size_t>(c)].push_back(static_cast<int>(i));
        }
    }
    bool blocked(const Rect& box) const {
        const int c0 = std::clamp(static_cast<int>((box.x - x0) / kColumn), 0, static_cast<int>(cols.size()) - 1);
        const int c1 = std::clamp(static_cast<int>((box.right() - x0) / kColumn), 0, static_cast<int>(cols.size()) - 1);
        for (int c = c0; c <= c1; ++c)
            for (int i : cols[static_cast<size_t>(c)])
                if (solids[static_cast<size_t>(i)].intersects(box)) return true;
        return false;
    }
};

/// Her fastest sustained speed along a flat floor (px/s), SIMULATED (BodySim from full running speed, 2.5 s): running,
/// the slide chained (Down pressed every few steps), and with the dash the dash chained (pressed as soon as it is ready)
/// and the long jump chained (the dash, then the jump during it, again at each landing) — the best of them.
float sustainedSpeed(const PlayerConfig& cfg, const Kit& kit, int64_t* steps) {
    PhysicsWorld flat;
    const uint32_t floor = flat.add({-200.0f, 0.0f, 6000.0f, 64.0f}, ColliderKind::Solid);
    const BodySim sim(cfg, kit);
    constexpr int kSteps = 300;
    const uint32_t right = 1u << static_cast<int>(Action::MoveRight), down = 1u << static_cast<int>(Action::MoveDown),
                   jump = 1u << static_cast<int>(Action::Jump), dash = kit.hasDash() ? 1u << kit.dashKey : 0u;
    float best = cfg.maxRunSpeed;
    auto trial = [&](const std::function<uint32_t(int, const Body&)>& keys) {
        Body b;
        b.box = Rect::fromBottomCenter({0.0f, 0.0f}, cfg.size);
        b.grounded = b.wasGrounded = true;
        b.groundId = floor;
        b.vel.x = cfg.maxRunSpeed;
        b.state = PlayerState::Run;
        b.airJumpsLeft = kit.airJumps;
        b.energy = cfg.maxEnergy;
        b.dashAir = kit.dashAirUses;
        uint32_t prev = right;
        for (int t = 0; t < kSteps; ++t) {
            raid::nav::Pad pad;
            pad.held = right | keys(t, b);
            pad.pressed = pad.held & ~prev;
            pad.mx = 127;
            pad.my = static_cast<int8_t>((pad.held & down) ? 127 : 0);
            prev = pad.held;
            sim.step(b, flat, pad);
        }
        if (steps) *steps += kSteps;
        if (b.box.y < 64.0f) best = std::max(best, b.feet().x / (static_cast<float>(kSteps) * kSimDt));
    };
    trial([](int, const Body&) { return 0u; });
    for (int period : {24, 36, 51, 60})
        for (int hold : {2, 6, 12, 24}) trial([&](int t, const Body&) { return t % period < hold ? down : 0u; });
    if (dash) {
        trial([&](int t, const Body&) { return t % 2 == 0 ? dash : 0u; });
        for (int at : {2, 4, 8}) {
            int since = -1;
            trial([&, at](int, const Body& b) {
                if (b.grounded && since < 0) since = 0;
                if (since < 0) return 0u;
                const int s = since++;
                if (s > at + 40) since = -1;
                return (s == 0 ? dash : 0u) | (s >= at && s < at + 30 ? jump : 0u);
            });
        }
        for (int period : {36, 54})
            trial([&](int t, const Body&) { return (t % 2 == 0 ? dash : 0u) | (t % period < 6 ? down : 0u); });
    }
    return best;
}

/// 2.123: a climb the raid's library has not — up a single wall in front of the takeoff, as the run of the tests climbs
/// the root o73 of sylvanox_01 (208 px, without the dash): the jump toward the wall, the double jump; falling against it
/// she slides, and the slide gives the air jumps back (BodySim, Player: entering WallSlide); then a wall jump (the jump
/// pressed while pushing toward the wall), the double jump after it, steered back toward the wall; and each time she slides
/// again, a « refill »: the direction let go for one step (the slide ends, the air jump it gave stays) and the jump pressed —
/// a double jump straight up along the wall. The impulse or an upward dash may end it.
struct Climb {
    int8_t dir = 1;           // toward the wall
    uint8_t before = 0;       // steps after the takeoff for the double jump before the wall (0: none)
    uint8_t impBefore = 0;    // ... for the impulse (0: none)
    uint8_t walls = 1;        // wall jumps (the first ones at each slide)
    uint8_t after = 0;        // steps after the last wall jump for the double jump (0: none)
    uint8_t refills = 0;      // then the double jumps straight up at each slide
    uint8_t impAfter = 0;     // steps after the last wall jump for the impulse (0: none)
    uint8_t dashAfter = 0;    // ... for a dash upward toward the target
    uint32_t needs() const {
        uint32_t n = 0;
        if (impBefore || impAfter) n |= raid::nav::NeedImpulse;
        if (dashAfter) n |= raid::nav::NeedDash;
        return n;
    }
};

/// Simulates `c` from `start` (on its feet) toward `targetX`: the steps to its landing, -1 when it does not land where
/// `accept` wants. `track`: the feet at each step.
int simulateClimb(const Climb& c, const Body& start, const BodySim& sim, raid::nav::Arena& arena, float targetX, const std::function<bool(const Body&)>& accept,
                  int maxSteps, std::vector<Vec2>& track) {
    const Kit& kit = sim.kit();
    const PlayerConfig& cfg = sim.config();
    const uint32_t jumpBit = 1u << static_cast<int>(Action::Jump);
    Body b = start;
    uint32_t prev = 0;
    int takeoff = -1, wallJumps = 0, refills = 0, lastWall = -1000, lastRefill = -1000;
    track.clear();
    arena.begin();
    for (int t = 0; t < maxSteps; ++t) {
        uint32_t held = 0;
        int mx = c.dir, my = 0;
        if (takeoff < 0 && !b.grounded && t > 0) takeoff = t;
        const bool slides = b.state == PlayerState::WallSlide;
        if (takeoff < 0) {
            held |= jumpBit;  // the jump, toward the wall
        } else {
            const int s = t - takeoff;
            if (wallJumps == 0 && refills == 0) {
                if (s < 40) held |= jumpBit;
                if (c.before && s == c.before) held &= ~jumpBit;
                if (c.before && s > c.before && s < c.before + 30) held |= jumpBit;
                if (c.impBefore && s == c.impBefore && kit.hasImpulse()) held |= 1u << kit.impulseKey;
            }
            if (wallJumps > 0) {
                const int a = t - lastWall;
                if (a < 18) held |= jumpBit;  // the wall jump held (let go at once, it is cut to half its height)
                mx = raid::nav::steerTo(targetX, b, cfg);
                if (wallJumps >= c.walls) {
                    if (c.after && a == c.after) held &= ~jumpBit;
                    if (c.after && a > c.after && a < c.after + 30) held |= jumpBit;
                    if (c.impAfter && a == c.impAfter && kit.hasImpulse()) held |= 1u << kit.impulseKey;
                    if (c.dashAfter && a == c.dashAfter && kit.hasDash()) held |= 1u << kit.dashKey, mx = c.dir, my = -1;
                }
            }
            if (refills > 0) {
                const int a = t - lastRefill;
                if (a < 30) held |= jumpBit;
                mx = raid::nav::steerTo(targetX, b, cfg);
                if (b.vel.y > 0.0f && std::abs(b.feet().x - targetX) > 2.0f) mx = c.dir;  // (falling: back against the wall, to slide)
            }
            if (slides && wallJumps < c.walls) {
                // The wall jump: pressed while pushing toward the wall (pushing away first would leave it: a double jump).
                held = (prev & jumpBit) ? 0u : jumpBit;
                mx = c.dir;
                if (held) lastWall = t, ++wallJumps;
            } else if (slides && wallJumps >= c.walls && refills < c.refills && b.vel.y < 38.0f) {  // (faster: a wall jump, 40 px/s)
                // The refill: the direction let go (the slide ends, its air jump stays), the jump pressed: straight up.
                held = (prev & jumpBit) ? 0u : jumpBit;
                mx = 0;
                if (held) lastRefill = t, ++refills;
            }
        }
        if (mx > 0) held |= 1u << static_cast<int>(Action::MoveRight);
        if (mx < 0) held |= 1u << static_cast<int>(Action::MoveLeft);
        if (my < 0) held |= 1u << static_cast<int>(Action::MoveUp);
        raid::nav::Pad pad;
        pad.held = held;
        pad.pressed = held & ~prev;
        pad.mx = static_cast<int8_t>(mx * 127);
        pad.my = static_cast<int8_t>(my * 127);
        prev = held;
        arena.advance(b, sim, t + 1);
        sim.step(b, arena.physics(), pad);
        track.push_back(b.feet());
        const Harm h = arena.harm(b.box, t + 1);
        if (h >= Harm::Hazard) break;
        if (takeoff >= 0 && b.grounded) {
            arena.end();
            return wallJumps + refills >= 1 && accept(b) ? t + 1 : -1;
        }
    }
    arena.end();
    return -1;
}

RouteGraph::Move moveOf(const Program& p, bool drop) {
    using M = RouteGraph::Move;
    if (p.wall > 0) return M::WallJump;
    if (p.impulse > 0) return M::Impulse;
    if (p.groundDash > 0 && p.jump > 0) return M::LongJump;
    if (p.dash > 0 || p.groundDash > 0) return M::Dash;
    if (p.air2 > 0) return M::TripleJump;
    if (p.air1 > 0) return M::DoubleJump;
    if (p.drop) return M::DropThrough;
    if (p.jump > 0) return M::Jump;
    return drop ? M::Drop : M::Jump;
}

}  // namespace

const char* RouteGraph::moveName(Move m) {
    switch (m) {
        case Move::Walk: return "marche";
        case Move::Climb: return "échelle";
        case Move::Drop: return "chute";
        case Move::DropThrough: return "à travers";
        case Move::Jump: return "saut";
        case Move::DoubleJump: return "double saut";
        case Move::TripleJump: return "triple saut";
        case Move::WallJump: return "saut au mur";
        case Move::Dash: return "dash";
        case Move::LongJump: return "saut long";
        case Move::Impulse: return "impulsion";
    }
    return "?";
}

size_t RouteGraph::edgeCount() const {
    size_t n = 0;
    for (const auto& e : edges_) n += e.size();
    return n;
}

uint32_t RouteGraph::bit(const std::string& power) const {
    for (size_t i = 0; i < powers_.size(); ++i)
        if (powers_[i] == power) return 1u << i;
    return 0;
}

uint32_t RouteGraph::carried(const Player& p) const {
    uint32_t bits = 0;
    for (const auto& pw : p.powers()) bits |= powerBit(powers_, pw->def().id, pw->def().behavior);
    if (p.airJumpCount() >= 2) bits |= raid::nav::NeedExtraJump;
    return bits;
}

void RouteGraph::addEdge(int a, const Edge& e) {
    if (a == e.to) return;
    for (Edge& x : edges_[static_cast<size_t>(a)])
        if (x.to == e.to && x.needs == e.needs && x.door == e.door) {
            if (e.frames < x.frames) x = e;
            return;
        }
    edges_[static_cast<size_t>(a)].push_back(e);
}

void RouteGraph::build(const GameWorld& w, const ContentDatabase& content, const Options& o) {
    const auto t0 = std::chrono::steady_clock::now();
    nodes_.clear();
    edges_.clear();
    tablets_.clear();
    tabletAt_.clear();
    cols_.clear();
    segments_ = 0;
    stats_ = {};
    powers_ = {"dash", "impulse", "triple_jump"};
    const Player& player = w.player();
    const PlayerConfig cfg = player.config();
    const Vec2 bodySize = cfg.size;
    const float halfW = bodySize.x * 0.5f;
    auto bodyAt = [&](Vec2 feet) { return Rect{feet.x - halfW, feet.y - bodySize.y, bodySize.x, bodySize.y - 0.5f}; };
    // The copy.
    Copy C;
    C.ph = w.physics();
    C.bounds = w.level().bounds;
    C.killY = w.level().effectiveKillY();
    for (const Collider& c : w.physics().colliders()) {
        Collider* mine = C.ph.get(c.id);
        if (!mine) continue;
        if (c.tags & (ColliderTag::Moving | ColliderTag::Teammate)) mine->enabled = false;
        if (c.tags & ColliderTag::Crumble) mine->enabled = true;  // (it holds the time of a step and a jump)
    }
    // The level's powers (the gates' first: their bits).
    bool tripleJump = false;
    std::vector<std::string> levelPowers = w.level().startPowers;
    for (const LevelObject& ob : w.level().objects)
        if (std::string id = ob.propStr("power"); !id.empty() && ob.type == "power_unlock") levelPowers.push_back(id);
    for (const std::string& id : levelPowers) {
        const PowerDefinition* d = content.power(id);
        if (d && d->behavior == "air_jump") tripleJump = true;
    }
    std::vector<std::pair<Rect, std::string>> tabletPowers;
    // Simulation 50: with the lava suit (worn, or lying in the level: LevelAnalyzer counts it worn too), a pool of lava is
    // swum like water (its reserve is not followed: the search plays every plan and drops what burns).
    bool suit = w.player().lavaSuit;
    for (const LevelObject& ob : w.level().objects) suit = suit || ob.type == "lava_suit";
    auto swims = [&](const LiquidEntity* l) { return l->swimmable() || (suit && l->object().propStr("kind", "water") == "lava"); };
    for (const auto& up : w.entities()) {
        const LevelEntity* e = up.get();
        if (!e || e->removed) continue;
        if (auto* sp = dynamic_cast<const SpikesEntity*>(e)) C.hazards.push_back(sp->overlapBox().expanded(2.0f));
        else if (auto* l = dynamic_cast<const LiquidEntity*>(e); l && !swims(l)) C.hazards.push_back(l->overlapBox().expanded(1.0f));
        else if (auto* dz = dynamic_cast<const DamageZoneEntity*>(e); dz && e->active) {
            const Rect r = dz->overlapBox();
            if (r.h > 0.5f) C.hazards.push_back(r.expanded(2.0f));
        }
        if (!e->active) continue;
        if (dynamic_cast<const LadderEntity*>(e)) C.env.push_back({e->overlapBox(), 0, 0.0f});
        else if (auto* lq = dynamic_cast<const LiquidEntity*>(e); lq && swims(lq)) C.env.push_back({e->overlapBox(), 1, 0.0f});
        else if (auto* u = dynamic_cast<const UpdraftEntity*>(e); u && u->blowing()) C.env.push_back({e->overlapBox(), 2, e->object().prop<float>("strength", 230.0f)});
        else if (dynamic_cast<const BouncePadEntity*>(e)) C.pads.push_back({e->box, e->object().prop<float>("power", 430.0f)});
        else if (auto* pu = dynamic_cast<const PowerUnlockEntity*>(e); pu && content.power(pu->power()))
            tabletPowers.push_back({pu->overlapBox(), pu->power()});
    }
    // The gates: open in the copy when the level gives their power (the moves through them need it); the closed doors:
    // open with `openDoors` (the moves through them marked).
    for (const Collider& c : w.physics().colliders()) {
        if (!c.enabled || c.dynamic || !c.owner) continue;
        const auto* e = static_cast<const LevelEntity*>(c.owner);
        if ((c.tags & ColliderTag::Gate) && dynamic_cast<const PowerGateEntity*>(e)) {
            const std::string power = e->object().propStr("power", "dash");
            if (std::find(levelPowers.begin(), levelPowers.end(), power) == levelPowers.end()) {
                bool held = false;
                for (const auto& pw : player.powers()) held = held || pw->def().id == power;
                if (!held) continue;  // (a power the level never gives: the gate stays a wall)
            }
            const PowerDefinition* d = content.power(power);
            uint32_t b = powerBit(powers_, power, d ? d->behavior : std::string());
            if (!b && powers_.size() < 32) {
                powers_.push_back(power);
                b = 1u << (powers_.size() - 1);
            }
            if (Collider* mine = C.ph.get(c.id)) mine->enabled = false;
            C.opened.push_back({c.box, b});
        } else if ((c.tags & ColliderTag::Door) && o.openDoors && c.kind == ColliderKind::Solid) {
            if (Collider* mine = C.ph.get(c.id)) mine->enabled = false;
            C.opened.push_back({c.box, 0u});
        }
    }
    // The tablets (once the gates' powers have their bits): those of a power a move or a gate needs.
    for (const auto& [box, power] : tabletPowers) {
        const PowerDefinition* d = content.power(power);
        if (const uint32_t b = powerBit(powers_, power, d ? d->behavior : std::string())) tablets_.push_back({box, b});
    }
    // The kit of the simulations: every move of the library the level may allow (each edge keeps what it needs).
    Kit kit;
    kit.airJumps = cfg.airJumps + (tripleJump || player.airJumpCount() >= 2 ? 1 : 0);
    kit.dashKey = static_cast<int>(Action::PowerSlot1);
    kit.impulseKey = static_cast<int>(Action::PowerSlot2);
    if (const PowerDefinition* d = content.power("dash")) {
        kit.dashCost = d->energyCost;
        kit.dashCooldown = d->cooldown;
        kit.dashSpeed = d->param("speed", 430.0f);
        kit.dashDuration = d->param("duration", 0.16f);
        kit.dashAirUses = static_cast<int>(d->param("airUses", 1));
    }
    if (const PowerDefinition* d = content.power("impulse")) {
        kit.impulseCost = d->energyCost;
        kit.impulseCooldown = d->cooldown;
        kit.impulseVelocity = d->param("velocity", 380.0f);
        kit.impulseAirUses = static_cast<int>(d->param("airUses", 1));
    }
    // Her speed along a floor, with and without the dash (simulated).
    {
        Kit bare = kit;
        bare.dashKey = bare.impulseKey = -1;
        run_ = cfg.maxRunSpeed;
        floor_[0] = sustainedSpeed(cfg, bare, &stats_.bodySteps);
        floor_[1] = std::max(floor_[0], sustainedSpeed(cfg, kit, &stats_.bodySteps));
    }
    Blocks B;
    B.index(C.ph, C.bounds);
    auto hazard = [&](const Rect& r) {
        for (const Rect& h : C.hazards)
            if (h.intersects(r)) return true;
        return false;
    };
    auto free = [&](Vec2 feet) {
        const Rect b = bodyAt(feet);
        return !B.blocked(b) && !hazard(b);
    };
    auto supported = [&](Vec2 feet) {
        const Rect probe{feet.x - halfW + 1.0f, feet.y - 1.0f, bodySize.x - 2.0f, 4.0f};
        bool any = false;
        C.ph.forEachIn(probe, [&](const Collider& c) {
            if (any || c.dynamic || (c.tags & kIgnore) || !c.enabled) return;
            if (c.box.intersects(probe) && c.box.y >= feet.y - 1.0f && c.box.y <= feet.y + 3.0f) any = true;
        });
        return any;
    };
    const float x0 = std::max(C.bounds.x, o.x0), x1 = std::min(C.bounds.right(), o.x1);
    // 1. The places: the top of every floor, one-way platform and crumbling platform of the span.
    std::map<std::pair<int, int>, int> seen;
    auto addNode = [&](Vec2 feet, uint32_t surface, bool ladder) {
        const std::pair<int, int> key{static_cast<int>(std::lround(feet.x / 8.0f)), static_cast<int>(std::lround(feet.y))};
        if (!ladder)
            if (auto it = seen.find(key); it != seen.end()) return it->second;
        Node n;
        n.feet = feet;
        n.surface = surface;
        n.ladder = ladder;
        nodes_.push_back(n);
        const int id = static_cast<int>(nodes_.size()) - 1;
        if (!ladder) seen[key] = id;
        return id;
    };
    for (const Collider& c : C.ph.colliders()) {
        if (c.dynamic || (c.tags & kIgnore) || !c.enabled) continue;
        const float top = c.box.y;
        if (top <= C.bounds.y + bodySize.y || top >= C.killY - 4.0f) continue;
        if (c.box.right() < x0 || c.box.x > x1) continue;
        const float a = std::max(c.box.x + halfW + 1.0f, x0), b = std::min(c.box.right() - halfW - 1.0f, x1);
        if (b < a && c.box.w < 6.0f) continue;
        const int n = b <= a ? 0 : static_cast<int>(std::ceil((b - a) / kStep));
        for (int k = 0; k <= n; ++k) {
            const float x = n == 0 ? std::clamp(c.box.center().x, x0, x1) : a + (b - a) * static_cast<float>(k) / static_cast<float>(n);
            const Vec2 feet{x, top};
            if (free(feet)) addNode(feet, c.id, false);
        }
    }
    // 2. The ladders, every 16 px.
    std::vector<std::pair<int, int>> ladders;
    uint32_t ladderId = 0x40000000u;
    for (const Copy::Env& e : C.env) {
        if (e.kind != 0 || e.box.right() < x0 || e.box.x > x1) continue;
        const int first = static_cast<int>(nodes_.size());
        ++ladderId;
        for (float y = e.box.y + 6.0f; y <= e.box.bottom() + 0.5f; y += kStep) {
            const Vec2 feet{e.box.center().x, std::min(y, e.box.bottom())};
            if (free(feet)) addNode(feet, ladderId, true);
        }
        const int last = static_cast<int>(nodes_.size()) - 1;
        if (last >= first) ladders.push_back({first, last});
    }
    edges_.assign(nodes_.size(), {});
    colX0_ = C.bounds.x - kColumn;
    const int columns = std::max(1, static_cast<int>((C.bounds.w + 2.0f * kColumn) / kColumn) + 1);
    cols_.assign(static_cast<size_t>(columns), {});
    for (int i = 0; i < size(); ++i) {
        const int b = std::clamp(static_cast<int>((nodes_[static_cast<size_t>(i)].feet.x - colX0_) / kColumn), 0, columns - 1);
        cols_[static_cast<size_t>(b)].push_back(i);
    }
    const float run = std::max(1.0f, cfg.maxRunSpeed);
    // 3. Walking: two places side by side at the same height, the floor between them (at her full running speed).
    for (int i = 0; i < size(); ++i) {
        const Node& a = nodes_[static_cast<size_t>(i)];
        if (a.ladder) continue;
        const int bi = std::clamp(static_cast<int>((a.feet.x - colX0_) / kColumn), 0, columns - 1);
        for (int bb = std::max(0, bi - 1); bb <= std::min(columns - 1, bi + 1); ++bb)
            for (int j : cols_[static_cast<size_t>(bb)]) {
                if (j <= i) continue;
                const Node& b = nodes_[static_cast<size_t>(j)];
                if (b.ladder || std::fabs(b.feet.y - a.feet.y) > 1.5f) continue;
                const float dx = std::fabs(b.feet.x - a.feet.x);
                if (dx > 20.0f || dx < 0.5f) continue;
                const Vec2 mid = (a.feet + b.feet) * 0.5f;
                if (!free(mid) || !supported(mid)) continue;
                Edge e;
                e.frames = dx / run * 120.0f;
                e.to = j;
                addEdge(i, e);
                e.to = i;
                addEdge(j, e);
            }
    }
    // 4. The ladders: their rungs, on and off at both ends.
    const float climb = std::max(1.0f, cfg.climbSpeed);
    for (const auto& [first, last] : ladders) {
        for (int k = first; k < last; ++k) {
            Edge e;
            e.move = Move::Climb;
            e.frames = std::fabs(nodes_[static_cast<size_t>(k + 1)].feet.y - nodes_[static_cast<size_t>(k)].feet.y) / climb * 120.0f;
            e.to = k + 1;
            addEdge(k, e);
            e.to = k;
            addEdge(k + 1, e);
        }
        for (int k : {first, last}) {
            const Node& l = nodes_[static_cast<size_t>(k)];
            const int bi = std::clamp(static_cast<int>((l.feet.x - colX0_) / kColumn), 0, columns - 1);
            for (int bb = std::max(0, bi - 1); bb <= std::min(columns - 1, bi + 1); ++bb)
                for (int j : cols_[static_cast<size_t>(bb)]) {
                    const Node& n = nodes_[static_cast<size_t>(j)];
                    if (n.ladder || std::fabs(n.feet.x - l.feet.x) > 30.0f || std::fabs(n.feet.y - l.feet.y) > 26.0f) continue;
                    Edge e;
                    e.move = Move::Climb;
                    e.frames = (n.feet - l.feet).length() / climb * 120.0f;
                    e.to = j;
                    addEdge(k, e);
                    e.to = k;
                    addEdge(j, e);
                }
        }
    }
    // 5. The floors: the places joined by walking or climbing.
    std::vector<int> seg(nodes_.size(), -1);
    for (int i = 0; i < size(); ++i) {
        if (seg[static_cast<size_t>(i)] >= 0) continue;
        const int id = segments_++;
        seg[static_cast<size_t>(i)] = id;
        std::vector<int> stack{i};
        while (!stack.empty()) {
            const int u = stack.back();
            stack.pop_back();
            for (const Edge& e : edges_[static_cast<size_t>(u)])
                if (seg[static_cast<size_t>(e.to)] < 0) {
                    seg[static_cast<size_t>(e.to)] = id;
                    stack.push_back(e.to);
                }
        }
    }
    for (int i = 0; i < size(); ++i) nodes_[static_cast<size_t>(i)].segment = seg[static_cast<size_t>(i)];
    // Each floor's extent (its places' x, the back and front of a takeoff).
    std::vector<float> segLo(static_cast<size_t>(segments_), 1.0e9f), segHi(static_cast<size_t>(segments_), -1.0e9f);
    for (const Node& n : nodes_) {
        segLo[static_cast<size_t>(n.segment)] = std::min(segLo[static_cast<size_t>(n.segment)], n.feet.x);
        segHi[static_cast<size_t>(n.segment)] = std::max(segHi[static_cast<size_t>(n.segment)], n.feet.x);
    }
    // The tablets each place takes (a hop under it).
    tabletAt_.assign(nodes_.size(), 0u);
    for (int i = 0; i < size(); ++i) {
        const Rect body = bodyAt(nodes_[static_cast<size_t>(i)].feet);
        for (const Tablet& t : tablets_) {
            const Rect reach{t.box.x, t.box.y, t.box.w, t.box.h + kTabletReach};
            if (reach.intersects(body)) tabletAt_[static_cast<size_t>(i)] |= t.bit;
        }
    }
    // 6. The moves through the air: for each pair of floors within reach, its best takeoffs, standing and at full speed,
    // every move of the library that lands on the other floor: the fastest per set of powers it needs.
    struct Cand {
        int from, to;
        float d;
    };
    std::map<std::pair<int, uint32_t>, std::vector<Cand>> pairs;  // (floor, surface): a floor joined by a ladder has several heights
    {
        std::map<uint32_t, Cand> best;  // per surface of another floor (its collider)
        const int reachCols = static_cast<int>(kReachAcross / kColumn) + 1;
        for (int i = 0; i < size(); ++i) {
            const Node& a = nodes_[static_cast<size_t>(i)];
            if (a.ladder) continue;
            best.clear();
            const int bi = std::clamp(static_cast<int>((a.feet.x - colX0_) / kColumn), 0, columns - 1);
            for (int bb = std::max(0, bi - reachCols); bb <= std::min(columns - 1, bi + reachCols); ++bb)
                for (int j : cols_[static_cast<size_t>(bb)]) {
                    const Node& b = nodes_[static_cast<size_t>(j)];
                    if (b.ladder || b.segment == a.segment) continue;
                    const float up = a.feet.y - b.feet.y, dx = std::fabs(b.feet.x - a.feet.x);
                    if (up > kReachUp || up < -kReachDown || dx > kReachAcross) continue;
                    const float d = dx + std::max(0.0f, up) * 1.5f + std::max(0.0f, -up) * 0.25f;
                    auto it = best.find(b.surface);
                    if (it == best.end() || d < it->second.d || (d == it->second.d && j < it->second.to)) best[b.surface] = {i, j, d};
                }
            for (const auto& [s, c] : best) pairs[{a.segment, s}].push_back(c);
        }
    }
    CopyArena arena(C);
    const BodySim sim(cfg, kit);
    std::vector<Program> lib;
    MoveOptions opt;
    opt.ignoreTags = ColliderTag::Teammate;
    // The reach of each move in the open, standing and running (a move that cannot get there even in the open is never
    // simulated toward a place).
    struct Envelope {
        Program p;
        bool running = false;
        std::vector<Vec2> at;
        std::vector<uint8_t> down;
    };
    std::vector<Envelope> envelopes;
    PhysicsWorld open;
    const uint32_t ledge = open.add({-400.0f, 0.0f, 406.0f, 16.0f}, ColliderKind::OneWay);
    auto envelope = [&](const Program& p0, bool running) -> const Envelope& {
        Program p = p0;
        p.dir = p.dir < 0 ? 1 : p.dir;
        p.steer = false;
        for (const Envelope& e : envelopes)
            if (e.p == p && e.running == running) return e;
        Envelope e;
        e.p = p;
        e.running = running;
        Body b;
        b.box = Rect::fromBottomCenter({0.0f, 0.0f}, bodySize);
        b.grounded = b.wasGrounded = true;
        b.groundId = ledge;
        b.airJumpsLeft = kit.airJumps;
        b.energy = cfg.maxEnergy;
        b.dashAir = kit.dashAirUses;
        b.impulseUses = kit.impulseAirUses;
        if (running && p.dir != 0) b.vel.x = run * static_cast<float>(p.dir), b.state = PlayerState::Run;
        raid::nav::Exec ex;
        bool left = false;
        for (int k = 1; k <= 200; ++k) {
            const raid::nav::Pad pad = raid::nav::padAt(p, k - 1, b, 1.0e9f, ex, kit, cfg);
            sim.step(b, open, pad);
            ++stats_.bodySteps;
            e.at.push_back(b.feet());
            e.down.push_back(b.vel.y > 0.0f ? 1 : 0);
            if (!b.grounded) left = true;
            if (left && b.grounded) break;
        }
        envelopes.push_back(std::move(e));
        return envelopes.back();
    };
    auto plausible = [&](const Program& p, bool running, float dx, float up) {
        if (p.wall) return true;
        const Envelope& e = envelope(p, running);
        const float need = std::fabs(dx) - 14.0f, ty = -up;
        float prevY = 0.0f;
        for (size_t k = 0; k < e.at.size(); ++k) {
            const Vec2 q = e.at[k];
            if (e.down[k] && prevY <= ty + 2.0f && q.y >= ty - 2.0f && q.x >= need) return true;
            prevY = q.y;
        }
        return false;
    };
    auto nearestOn = [&](Vec2 f, int segment) {
        int best = -1;
        float bd = 12.0f * 12.0f;
        const int bi = std::clamp(static_cast<int>((f.x - colX0_) / kColumn), 0, columns - 1);
        for (int bb = std::max(0, bi - 1); bb <= std::min(columns - 1, bi + 1); ++bb)
            for (int j : cols_[static_cast<size_t>(bb)]) {
                const Node& n = nodes_[static_cast<size_t>(j)];
                if (n.ladder || n.segment != segment || std::fabs(n.feet.y - f.y) > 1.5f) continue;
                const float d = (n.feet - f).lengthSq();
                if (d < bd || (d == bd && j < best)) bd = d, best = j;
            }
        return best;
    };
    // The climbs tried up a wall: the double jump before it or not, 0 to 2 wall jumps, the double jump after them at a few
    // moments, 0 to 4 refills; the impulse or an upward dash in the simplest ones.
    std::vector<Climb> climbs;
    for (uint8_t before : {uint8_t{0}, uint8_t{25}, uint8_t{40}})
        for (uint8_t walls : {uint8_t{0}, uint8_t{1}, uint8_t{2}})
            for (uint8_t after : {uint8_t{0}, uint8_t{16}, uint8_t{24}, uint8_t{28}, uint8_t{32}})
                for (uint8_t refills : {uint8_t{0}, uint8_t{1}, uint8_t{2}, uint8_t{4}})
                    for (int power = 0; power < 4; ++power) {
                        if (walls == 0 && (after || refills == 0)) continue;
                        if (power > 0 && (walls != 1 || refills > 1)) continue;
                        Climb cl;
                        cl.before = before;
                        cl.walls = walls;
                        cl.after = after;
                        cl.refills = refills;
                        if (power == 1) cl.impBefore = 26;
                        if (power == 2) cl.impAfter = 10;
                        if (power == 3) cl.dashAfter = 12;
                        if ((cl.impBefore || cl.impAfter) && !kit.hasImpulse()) continue;
                        if (cl.dashAfter && !kit.hasDash()) continue;
                        climbs.push_back(cl);
                    }
    std::vector<Vec2> track;
    for (auto& [key, list] : pairs) {
        std::sort(list.begin(), list.end(), [](const Cand& x, const Cand& y) { return x.d != y.d ? x.d < y.d : x.from < y.from; });
        int tried = 0;
        std::vector<float> takeoffs;
        for (const Cand& c : list) {
            if (tried >= 2 || stats_.simulations >= o.maxSimulations) break;
            const Node& A = nodes_[static_cast<size_t>(c.from)];
            bool near = false;
            for (float x : takeoffs) near = near || std::fabs(x - A.feet.x) < 32.0f;
            if (near) continue;
            takeoffs.push_back(A.feet.x);
            const Node& T = nodes_[static_cast<size_t>(c.to)];
            Body start;
            start.box = Rect::fromBottomCenter(A.feet, bodySize);
            if (C.ph.overlapsSolid(start.box, opt)) continue;
            const Collider* ground = C.ph.groundBelow(start.box, opt);
            if (!ground) continue;
            ++tried;
            ++stats_.pairs;
            const float dxT = T.feet.x - A.feet.x, up = A.feet.y - T.feet.y;
            start.grounded = start.wasGrounded = true;
            start.groundId = ground->id;
            start.facing = dxT < 0.0f ? -1.0f : 1.0f;
            start.aim = {start.facing, 0.0f};
            start.airJumpsLeft = kit.airJumps;
            start.energy = cfg.maxEnergy;
            start.dashAir = kit.dashAirUses;
            start.impulseUses = kit.impulseAirUses;
            // The library's moves, and its wall jumps off a wall on either side (the raid's only off a wall behind: a chimney;
            // a TAS also jumps into the wall in front, off it, and back over it with the double jump).
            raid::nav::library(lib, dxT, up, kit, ground->kind == ColliderKind::OneWay, 0);
            std::vector<int> wallSides;
            for (int side : {-1, 1}) {
                const Rect probe{A.feet.x + static_cast<float>(side) * 30.0f - 8.0f, A.feet.y - 60.0f, 16.0f, 50.0f};
                if (!B.blocked(probe) || up <= 40.0f) continue;
                wallSides.push_back(side);
                std::vector<Program> more;
                raid::nav::library(more, dxT, up, kit, ground->kind == ColliderKind::OneWay, side);
                for (const Program& p : more)
                    if (p.wall > 0 && std::find(lib.begin(), lib.end(), p) == lib.end()) lib.push_back(p);
            }
            arena.floorY = std::max(A.feet.y, T.feet.y) + 200.0f;
            const int targetSeg = T.segment;
            int landNode = -1;
            auto accept = [&](const Body& b, int) {
                landNode = -1;
                if (!b.grounded) return false;
                landNode = nearestOn(b.feet(), targetSeg);
                return landNode >= 0;
            };
            const float tx = T.feet.x;
            const int dir = dxT > 6.0f ? 1 : dxT < -6.0f ? -1 : 0;
            // A run-up: the floor goes on behind the takeoff (24 px at least).
            const bool runUp = dir != 0 && (dir > 0 ? A.feet.x - segLo[static_cast<size_t>(A.segment)] : segHi[static_cast<size_t>(A.segment)] - A.feet.x) >= 24.0f;
            for (const Program& p : lib) {
                for (int r = 0; r < (runUp ? 2 : 1); ++r) {
                    if (stats_.simulations >= o.maxSimulations) break;
                    const bool running = r == 1;
                    if (running && (p.wait > 0 || p.drop || p.wall > 0)) continue;
                    if (!plausible(p, running, dxT, up)) continue;
                    Body b = start;
                    if (running) b.vel.x = run * static_cast<float>(dir), b.state = PlayerState::Run;
                    ++stats_.simulations;
                    const raid::nav::Outcome out = raid::nav::simulate(p, b, 0, sim, arena, [&](int) { return tx; }, accept, p.wall > 0 ? 240 : 200, &track);
                    if (!out.accepted || landNode < 0) continue;
                    Edge e;
                    e.to = landNode;
                    e.frames = static_cast<float>(out.steps);
                    e.move = moveOf(p, T.feet.y > A.feet.y + 4.0f);
                    e.needs = p.needs();
                    e.running = running;
                    // Through a gate or a door open in the copy: its power, or a door's mark.
                    for (const Vec2& f : track) {
                        const Rect box = bodyAt(f);
                        for (const Copy::Wall& wl : C.opened)
                            if (wl.box.intersects(box)) {
                                if (wl.bit) e.needs |= wl.bit;
                                else e.door = true;
                            }
                    }
                    addEdge(c.from, e);
                    ++stats_.byMove[static_cast<int>(e.move)];
                }
            }
            // The climbs up a wall beside the takeoff (the target above it).
            for (const int side : wallSides)
                for (const Climb& cl : climbs) {
                    if (stats_.simulations >= o.maxSimulations) break;
                    Climb c2 = cl;
                    c2.dir = static_cast<int8_t>(side);
                    ++stats_.simulations;
                    const int steps = simulateClimb(c2, start, sim, arena, tx, [&](const Body& b) { return accept(b, 0); }, 360, track);
                    if (steps < 0 || landNode < 0) continue;
                    Edge e;
                    e.to = landNode;
                    e.frames = static_cast<float>(steps);
                    e.move = Move::WallJump;
                    e.needs = c2.needs();
                    for (const Vec2& f : track) {
                        const Rect box = bodyAt(f);
                        for (const Copy::Wall& wl : C.opened)
                            if (wl.box.intersects(box)) {
                                if (wl.bit) e.needs |= wl.bit;
                                else e.door = true;
                            }
                    }
                    addEdge(c.from, e);
                    ++stats_.byMove[static_cast<int>(e.move)];
                }
        }
    }
    // The walks across an open gate or door (the floor goes through it): what it needs.
    for (int i = 0; i < size(); ++i)
        for (Edge& e : edges_[static_cast<size_t>(i)]) {
            if (e.move != Move::Walk) continue;
            const Rect a = bodyAt(nodes_[static_cast<size_t>(i)].feet), b = bodyAt(nodes_[static_cast<size_t>(e.to)].feet);
            const Rect span{std::min(a.x, b.x), std::min(a.y, b.y), std::max(a.right(), b.right()) - std::min(a.x, b.x), a.h};
            for (const Copy::Wall& wl : C.opened)
                if (wl.box.intersects(span)) {
                    if (wl.bit) e.needs |= wl.bit;
                    else e.door = true;
                }
        }
    stats_.bodySteps += arena.steps;
    stats_.ms = msSince(t0);
}

int RouteGraph::on(Vec2 feet) const {
    if (cols_.empty()) return -1;
    const int columns = static_cast<int>(cols_.size());
    const int bi = std::clamp(static_cast<int>((feet.x - colX0_) / kColumn), 0, columns - 1);
    int best = -1;
    float bd = 1.0e18f;
    for (int bb = std::max(0, bi - 1); bb <= std::min(columns - 1, bi + 1); ++bb)
        for (int j : cols_[static_cast<size_t>(bb)]) {
            const Node& n = nodes_[static_cast<size_t>(j)];
            if (n.ladder || std::fabs(n.feet.x - feet.x) > 14.0f || std::fabs(n.feet.y - feet.y) > 6.0f) continue;
            const float d = (n.feet - feet).lengthSq();
            if (d < bd || (d == bd && j < best)) bd = d, best = j;
        }
    return best;
}

int RouteGraph::locate(Vec2 feet, float reach) const {
    if (const int n = on(feet); n >= 0) return n;
    if (cols_.empty()) return -1;
    const int columns = static_cast<int>(cols_.size());
    auto nearest = [&](Vec2 p, bool below) {
        const int b0 = std::clamp(static_cast<int>((p.x - reach - colX0_) / kColumn), 0, columns - 1);
        const int b1 = std::clamp(static_cast<int>((p.x + reach - colX0_) / kColumn), 0, columns - 1);
        int best = -1;
        float bd = reach * reach;
        for (int bb = b0; bb <= b1; ++bb)
            for (int j : cols_[static_cast<size_t>(bb)]) {
                const Node& n = nodes_[static_cast<size_t>(j)];
                if (below && n.feet.y < feet.y - 8.0f) continue;
                const float d = (n.feet - p).lengthSq();
                if (d < bd || (d == bd && j < best)) bd = d, best = j;
            }
        return best;
    };
    if (const int b = nearest(feet + Vec2{0.0f, 24.0f}, true); b >= 0) return b;
    return nearest(feet, false);
}

RouteGraph::Itinerary RouteGraph::fastest(int from, const Rect& goal, uint32_t carried, const std::set<uint64_t>* banned) const {
    Itinerary out;
    if (from < 0 || from >= size()) return out;
    const float halfW = 5.0f;
    auto bodyAt = [&](Vec2 feet) { return Rect{feet.x - halfW, feet.y - 22.0f, 2.0f * halfW, 21.5f}; };
    // States: a place and the powers carried there (a tablet on the way adds its own).
    auto key = [](int n, uint32_t m) { return (static_cast<uint64_t>(m) << 32) | static_cast<uint32_t>(n); };
    struct Back {
        uint64_t prev = 0;
        int edge = -1;  // index in the previous place's edges
        float g = 0.0f;
        bool closed = false;
    };
    std::unordered_map<uint64_t, Back> seen;
    using Item = std::pair<float, uint64_t>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
    const uint32_t m0 = carried | tabletAt_[static_cast<size_t>(from)];
    const uint64_t k0 = key(from, m0);
    seen[k0] = {k0, -1, 0.0f, false};
    open.push({0.0f, k0});
    uint64_t goalKey = 0;
    bool reached = false;
    while (!open.empty()) {
        const auto [g, k] = open.top();
        open.pop();
        Back& bk = seen[k];
        if (bk.closed || g > bk.g) continue;
        bk.closed = true;
        const int u = static_cast<int>(k & 0xFFFFFFFFu);
        const uint32_t m = static_cast<uint32_t>(k >> 32);
        if (bodyAt(nodes_[static_cast<size_t>(u)].feet).intersects(goal)) {
            goalKey = k;
            reached = true;
            break;
        }
        const auto& es = edges_[static_cast<size_t>(u)];
        const float walk = run_ / floor_[(m & raid::nav::NeedDash) ? 1 : 0];
        for (size_t ei = 0; ei < es.size(); ++ei) {
            const Edge& e = es[ei];
            if (e.needs & ~m) continue;
            const int su = nodes_[static_cast<size_t>(u)].segment, sv = nodes_[static_cast<size_t>(e.to)].segment;
            if (banned && su != sv && banned->count((static_cast<uint64_t>(su) << 32) | static_cast<uint32_t>(sv))) continue;
            const uint64_t nk = key(e.to, m | tabletAt_[static_cast<size_t>(e.to)]);
            const float ng = g + (e.move == Move::Walk ? e.frames * walk : e.frames);
            auto it = seen.find(nk);
            if (it != seen.end() && (it->second.closed || ng >= it->second.g)) continue;
            seen[nk] = {k, static_cast<int>(ei), ng, false};
            open.push({ng, nk});
        }
    }
    if (!reached) return out;
    out.found = true;
    out.frames = seen[goalKey].g;
    std::vector<std::pair<uint64_t, int>> chain;  // (state, edge index into its previous place's edges)
    for (uint64_t k = goalKey;;) {
        const Back& b = seen[k];
        chain.push_back({k, b.edge});
        if (b.edge < 0) break;
        k = b.prev;
    }
    std::reverse(chain.begin(), chain.end());
    for (size_t i = 0; i < chain.size(); ++i) {
        const int n = static_cast<int>(chain[i].first & 0xFFFFFFFFu);
        out.nodes.push_back(n);
        if (i > 0) {
            const int p = out.nodes[i - 1];
            const Edge& e = edges_[static_cast<size_t>(p)][static_cast<size_t>(chain[i].second)];
            out.edges.push_back(e);
            out.door = out.door || e.door;
        }
        const int s = nodes_[static_cast<size_t>(n)].segment;
        if (out.segments.empty() || out.segments.back() != s) out.segments.push_back(s);
    }
    for (const Edge& e : out.edges) {
        if (e.move == Move::DoubleJump || e.move == Move::LongJump) ++out.airJumps;
        if (e.move == Move::TripleJump) out.airJumps += 2;
        if (e.move == Move::WallJump) ++out.wallJumps;
        if (e.move == Move::Dash || e.move == Move::LongJump) ++out.dashes;
        if (e.move == Move::Impulse) ++out.impulses;
    }
    return out;
}

int RouteGraph::closest(int from, const Rect& goal, uint32_t carried) const {
    if (from < 0 || from >= size()) return -1;
    std::set<uint64_t> seen;
    std::vector<std::pair<int, uint32_t>> stack{{from, carried | tabletAt_[static_cast<size_t>(from)]}};
    seen.insert((static_cast<uint64_t>(stack.back().second) << 32) | static_cast<uint32_t>(from));
    int best = from;
    float bd = (nodes_[static_cast<size_t>(from)].feet - goal.center()).lengthSq();
    while (!stack.empty()) {
        const auto [u, m] = stack.back();
        stack.pop_back();
        const float d = (nodes_[static_cast<size_t>(u)].feet - goal.center()).lengthSq();
        if (d < bd || (d == bd && u < best)) bd = d, best = u;
        for (const Edge& e : edges_[static_cast<size_t>(u)]) {
            if (e.needs & ~m) continue;
            const uint32_t nm = m | tabletAt_[static_cast<size_t>(e.to)];
            if (seen.insert((static_cast<uint64_t>(nm) << 32) | static_cast<uint32_t>(e.to)).second) stack.push_back({e.to, nm});
        }
    }
    return best;
}

std::vector<RouteGraph::Itinerary> RouteGraph::alternatives(int from, const Rect& goal, uint32_t carried, int k, float ratio) const {
    std::vector<Itinerary> out;
    Itinerary best = fastest(from, goal, carried);
    if (!best.found) return out;
    const float limit = best.frames * ratio;
    std::set<std::vector<int>> seen{best.segments};
    std::deque<std::set<uint64_t>> todo;
    auto expand = [&](const Itinerary& it, const std::set<uint64_t>& bans) {
        for (size_t i = 0; i + 1 < it.segments.size(); ++i) {
            std::set<uint64_t> b = bans;
            b.insert((static_cast<uint64_t>(it.segments[i]) << 32) | static_cast<uint32_t>(it.segments[i + 1]));
            if (todo.size() < 400) todo.push_back(std::move(b));
        }
    };
    expand(best, {});
    out.push_back(std::move(best));
    int searches = 0;
    while (!todo.empty() && static_cast<int>(out.size()) < k && searches < 200) {
        const std::set<uint64_t> bans = std::move(todo.front());
        todo.pop_front();
        ++searches;
        Itinerary it = fastest(from, goal, carried, &bans);
        if (!it.found || it.frames > limit || !seen.insert(it.segments).second) continue;
        expand(it, bans);
        out.push_back(std::move(it));
    }
    std::stable_sort(out.begin(), out.end(), [](const Itinerary& a, const Itinerary& b) { return a.frames < b.frames; });
    return out;
}

// ------------------------------------------------------------------------------------------------ the study of a run

Rect waypointBox(const GameWorld& w, const Course& course, int wp) {
    const auto& wps = course.waypoints();
    if (wp < 0 || wp >= static_cast<int>(wps.size())) return {};
    const Waypoint& p = wps[static_cast<size_t>(wp)];
    for (const auto& e : w.entities()) {
        if (!e || e->removed) continue;
        const bool exit = p.kind == Waypoint::Kind::Exit && dynamic_cast<const ExitEntity*>(e.get());
        if (exit || (!p.objectId.empty() && e->object().id == p.objectId)) return e->overlapBox();
    }
    return Rect::fromBottomCenter(p.feet, {24.0f, 32.0f});
}

namespace {

/// The span of the level a section's graph covers: its start and its end, with room around (a way back, a detour).
std::pair<float, float> spanOf(Vec2 from, const Rect& goal) {
    constexpr float kMargin = 640.0f;
    return {std::min(from.x, goal.x) - kMargin, std::max(from.x, goal.right()) + kMargin};
}

struct GraphKey {
    std::string level;
    int section = 0;
    uint64_t doors = 0;
    bool open = false;
    uint32_t carried = 0;
    bool operator==(const GraphKey&) const = default;
};

uint64_t doorState(const GameWorld& w) {
    uint64_t h = 1469598103934665603ULL;
    for (const Collider& c : w.physics().colliders())
        if (c.tags & (ColliderTag::Door | ColliderTag::Gate | ColliderTag::Breakable)) h = (h ^ ((static_cast<uint64_t>(c.id) << 1) | (c.enabled ? 1u : 0u))) * 1099511628211ULL;
    return h;
}

}  // namespace

std::shared_ptr<const RouteGraph> routeGraphFor(const GameWorld& w, const Course& course, const ContentDatabase& content, int section, bool openDoors) {
    static std::mutex m;
    static std::vector<std::pair<GraphKey, std::shared_ptr<const RouteGraph>>> cache;
    const auto& ends = course.sectionEnds();
    if (section < 0 || section >= static_cast<int>(ends.size())) return nullptr;
    GraphKey key{w.level().id, section, doorState(w), openDoors, 0};
    for (const auto& pw : w.player().powers()) key.carried = key.carried * 31u + static_cast<uint32_t>(std::hash<std::string>{}(pw->def().id));
    {
        std::lock_guard<std::mutex> l(m);
        for (const auto& [k, g] : cache)
            if (k == key) return g;
    }
    auto g = std::make_shared<RouteGraph>();
    const Rect goal = waypointBox(w, course, ends[static_cast<size_t>(section)]);
    RouteGraph::Options o;
    std::tie(o.x0, o.x1) = spanOf(w.player().feet(), goal);
    o.openDoors = openDoors;
    g->build(w, content, o);
    std::lock_guard<std::mutex> l(m);
    for (const auto& [k, have] : cache)
        if (k == key) return have;
    cache.push_back({key, g});
    if (cache.size() > 64) cache.erase(cache.begin());
    return g;
}

RouteStudy studyRoutes(Sim& sim, const RunStudy& g, const ContentDatabase& content) {
    const auto t0 = std::chrono::steady_clock::now();
    RouteStudy out;
    out.clock = g.clock;
    const Course& course = sim.course();
    ArenaWorld& A = sim.arena();
    const size_t n = std::min({g.exitAt, g.frames.size(), g.clockAt.size() - 1});
    // One pass over the run: its savestate at each section's start, what Nova does at each frame.
    std::vector<std::unique_ptr<ArenaWorld::State>> starts;
    std::vector<uint8_t> grounded(n + 1, 0), airJump(n + 1, 0), wallJump(n + 1, 0), dash(n + 1, 0);
    A.restore(sim.origin());
    PlayerState lastState = PlayerState::Idle;
    int lastAir = -1;
    for (size_t i = 0; i <= n; ++i) {
        for (size_t s = starts.size(); s < g.ends.size() && g.sectionStart(s) == i; s = starts.size()) {
            auto st = sim.take();
            A.save(*st);
            starts.push_back(std::move(st));
        }
        const Player& p = sim.world().player();
        const Player::Motion mo = p.motion();
        grounded[i] = mo.grounded ? 1 : 0;
        if (!mo.grounded && lastAir >= 0 && mo.airJumpsLeft < lastAir && lastState != PlayerState::WallSlide) airJump[i] = 1;
        if (lastState == PlayerState::WallSlide && mo.state != PlayerState::WallSlide && p.vel.y < -50.0f) wallJump[i] = 1;
        if (mo.state == PlayerState::Dash && lastState != PlayerState::Dash) dash[i] = 1;
        lastState = mo.state;
        lastAir = mo.airJumpsLeft;
        if (i < n) A.step(g.frames[i]);
    }
    for (size_t s = 0; s < g.ends.size() && s < starts.size(); ++s) {
        RouteSection r;
        r.section = static_cast<int>(s);
        const size_t f0 = g.sectionStart(s), f1 = g.ends[s];
        r.clockFrom = g.clockAt[f0];
        r.runSeconds = g.clockAt[std::min(f1, g.clockAt.size() - 1)] - r.clockFrom;
        for (size_t i = f0 + 1; i <= f1 && i <= n; ++i) r.runAirJumps += airJump[i], r.runWallJumps += wallJump[i], r.runDashes += dash[i];
        const auto ts = std::chrono::steady_clock::now();
        A.restore(*starts[s]);
        const GameWorld& W = sim.world();
        const int target = course.sectionEnds()[s];
        const Rect goal = waypointBox(W, course, target);
        std::shared_ptr<const RouteGraph> graph = routeGraphFor(W, course, content, static_cast<int>(s), false);
        const uint32_t carried = graph->carried(W.player());
        int from = graph->locate(W.player().feet());
        std::vector<RouteGraph::Itinerary> alts = graph->alternatives(from, goal, carried, RouteStudy::kAlternatives, RouteStudy::kRatio);
        if (alts.empty()) {
            // Behind a mechanism? The doors open (the moves through them marked).
            std::shared_ptr<const RouteGraph> opened = routeGraphFor(W, course, content, static_cast<int>(s), true);
            from = opened->locate(W.player().feet());
            alts = opened->alternatives(from, goal, carried, RouteStudy::kAlternatives, RouteStudy::kRatio);
            if (!alts.empty()) {
                r.mechanism = true;
                graph = opened;
            }
        }
        if (alts.empty())
            if (const int c = graph->closest(graph->locate(W.player().feet()), goal, carried); c >= 0) r.stuck = graph->node(c).feet;
        r.nodes = graph->size();
        r.edges = static_cast<int>(graph->edgeCount());
        r.simulations = graph->stats().simulations;
        r.floorRun = graph->floorSpeed(false);
        r.floorDash = graph->floorSpeed(true);
        if (!alts.empty()) {
            r.found = true;
            r.fastest = alts.front();
            r.routes = static_cast<int>(alts.size());
            if (alts.size() > 1) r.secondSeconds = alts[1].seconds();
        }
        // The run's floors (where it stood, in order).
        A.restore(*starts[s]);
        for (size_t i = f0; i <= f1 && i <= n; ++i) {
            if (grounded[i]) {
                const int at = graph->on(sim.world().player().feet());
                if (at >= 0) {
                    const int sg = graph->node(at).segment;
                    if (r.runSegments.empty() || r.runSegments.back() != sg) r.runSegments.push_back(sg);
                }
            }
            if (i < f1 && i < n) A.step(g.frames[i]);
        }
        r.follows = r.found && r.runSegments == r.fastest.segments;
        r.ms = msSince(ts);
        out.sections.push_back(std::move(r));
    }
    for (auto& s : starts) sim.give(std::move(s));
    A.restore(sim.origin());
    out.ms = msSince(t0);
    return out;
}

std::string describeRouteSection(const RouteSection& r) {
    char line[600];
    auto floors = [](const std::vector<int>& v) {
        std::string s;
        for (size_t i = 0; i < v.size(); ++i) s += (i ? "-" : "") + std::to_string(v[i]);
        return s.empty() ? std::string("aucun") : s;
    };
    if (!r.found) {
        std::snprintf(line, sizeof line, "section %d : la course %.3f s (%d double(s) saut(s), %d saut(s) au mur, %d dash(s)) ; aucun itinéraire du graphe (%d places, %zu mouvements ; "
                      "bloqué en (%.0f, %.0f))",
                      r.section + 1, static_cast<double>(r.runSeconds), r.runAirJumps, r.runWallJumps, r.runDashes, r.nodes, static_cast<size_t>(r.edges),
                      static_cast<double>(r.stuck.x), static_cast<double>(r.stuck.y));
        return line;
    }
    std::string moves;
    std::map<std::string, int> count;
    for (const RouteGraph::Edge& e : r.fastest.edges)
        if (e.move != RouteGraph::Move::Walk) ++count[RouteGraph::moveName(e.move)];
    for (const auto& [m, c] : count) moves += (moves.empty() ? "" : ", ") + std::to_string(c) + " " + m;
    std::snprintf(line, sizeof line,
                  "section %d : la course %.3f s (%d double(s) saut(s), %d saut(s) au mur, %d dash(s)), le graphe %.3f s (%+.3f s)%s ; %d itinéraire(s) par d'autres sols à %.0f %% (le 2e : %.3f s) ; "
                  "sols de la course %s, du graphe %s%s ; mouvements du graphe : %s ; %d places, %d mouvements, %d simulations, au sol %.0f / %.0f px/s, %.0f ms",
                  r.section + 1, static_cast<double>(r.runSeconds), r.runAirJumps, r.runWallJumps, r.runDashes, static_cast<double>(r.fastest.seconds()),
                  static_cast<double>(r.fastest.seconds() - r.runSeconds), r.mechanism ? " (porte ouverte : un mécanisme)" : "", r.routes,
                  static_cast<double>((RouteStudy::kRatio - 1.0f) * 100.0f), static_cast<double>(r.secondSeconds), floors(r.runSegments).c_str(), floors(r.fastest.segments).c_str(),
                  r.follows ? " (les mêmes)" : "", moves.empty() ? "marche" : moves.c_str(), r.nodes, r.edges, r.simulations, static_cast<double>(r.floorRun),
                  static_cast<double>(r.floorDash), r.ms);
    return line;
}

std::string describeItinerary(const RouteGraph& graph, const RouteGraph::Itinerary& it) {
    std::string out;
    for (size_t i = 0; i < it.edges.size(); ++i) {
        const RouteGraph::Edge& e = it.edges[i];
        if (e.move == RouteGraph::Move::Walk || e.move == RouteGraph::Move::Climb) continue;
        const Vec2 a = graph.node(it.nodes[i]).feet, b = graph.node(it.nodes[i + 1]).feet;
        char line[160];
        std::snprintf(line, sizeof line, "%s%s (%.0f, %.0f) -> (%.0f, %.0f) %.0f images%s", out.empty() ? "" : " ; ", RouteGraph::moveName(e.move), static_cast<double>(a.x),
                      static_cast<double>(a.y), static_cast<double>(b.x), static_cast<double>(b.y), static_cast<double>(e.frames), e.running ? " (élan)" : "");
        out += line;
    }
    return out.empty() ? std::string("en marchant") : out;
}

// ------------------------------------------------------------------------------------------------ the route planner

RoutePlanner::RoutePlanner(const Course& course) : course_(course), terrain_(std::make_unique<raid::nav::Terrain>()) {}
RoutePlanner::~RoutePlanner() = default;

Plan RoutePlanner::along(const GameWorld& w, const RouteGraph& graph, const RouteGraph::Itinerary& it, int target, uint32_t prevHeld, const PlanBudget& budget) {
    Plan out;
    const Player& p = w.player();
    if (!it.found || w.cinematic().active() || w.powerOffer() || w.state() != WorldState::Playing) return out;
    if (p.state() == PlayerState::Dead || p.state() == PlayerState::Hidden || p.state() == PlayerState::Respawn) return out;
    // The legs: each floor the itinerary lands on (anywhere on it), then the waypoint; a tablet ends it.
    struct Leg {
        Rect box;
        int frames = 0;
        bool waypoint = false;
    };
    std::vector<Leg> legs;
    {
        float since = 0.0f;
        for (size_t i = 0; i < it.edges.size(); ++i) {
            since += it.edges[i].frames;
            const int a = it.nodes[i], b = it.nodes[i + 1];
            if (graph.node(a).segment == graph.node(b).segment) continue;
            // The floor it lands on: its places' extent.
            const int s = graph.node(b).segment;
            float lo = 1.0e9f, hi = -1.0e9f;
            const float y = graph.node(b).feet.y;
            for (int k = 0; k < graph.size(); ++k)
                if (graph.node(k).segment == s && std::fabs(graph.node(k).feet.y - y) < 1.5f) lo = std::min(lo, graph.node(k).feet.x), hi = std::max(hi, graph.node(k).feet.x);
            Leg L;
            L.box = {lo - 6.0f, y - 24.0f, hi - lo + 12.0f, 26.0f};
            L.frames = static_cast<int>(since);
            legs.push_back(L);
            since = 0.0f;
        }
        Leg L;
        L.box = waypointBox(w, course_, target);
        L.frames = static_cast<int>(since);
        L.waypoint = true;
        legs.push_back(L);
    }
    terrain_->sync(w, nullptr);
    Body body = Body::of(p);
    const BodySim sim(p.config(), Kit::of(p));
    const uint32_t carried = graph.carried(p);
    const int total = std::min(budget.horizon * 2, static_cast<int>(it.frames * 2.0f) + 480);
    terrain_->plan(total + budget.segment, body.grounded ? body.groundId : 0, body.feet());
    uint32_t held = prevHeld;
    raid::nav::Terrain::Run run;
    terrain_->begin(run);
    int played = 0;
    for (const Leg& L : legs) {
        if (played + 8 >= total) break;
        PlanGoal goal;
        goal.box = L.box;
        if (L.waypoint) goal.distance = [this, target](Vec2 f) { return course_.distanceTo(target, f); };
        PlanBudget b = budget;
        b.horizon = std::clamp(2 * L.frames + 240, 8, total - played);
        b.proposals = 1;
        // From where the legs before left the copy (its moving platforms at that step, its crumbling platforms).
        std::vector<Plan> plans = planOn(sim, body, held, terrain_->physics(), terrain_.get(), terrain_->killY(), goal, b, &stats, &run);
        if (plans.empty() || plans.front().frames.empty()) break;
        const Plan& pl = plans.front();
        // Its frames played again in the copy: the body and the run where the leg leaves them.
        terrain_->resume(run);
        for (const InputFrame& f : pl.frames) {
            raid::nav::Pad pad;
            pad.held = f.held;
            pad.pressed = f.pressed;
            pad.mx = f.moveX;
            pad.my = f.moveY;
            terrain_->advance(run, body, sim);
            sim.step(body, terrain_->physics(), pad);
            out.frames.push_back(f);
            out.feet.push_back(body.feet());
            held = f.held;
            ++played;
            ++stats.simSteps;
        }
        terrain_->end(run);
        out.dashes += pl.dashes;
        out.airJumps += pl.airJumps;
        out.wallJumps += pl.wallJumps;
        out.impulses += pl.impulses;
        if (!pl.arrives) break;
        if (L.waypoint) out.arrives = true;
        // A tablet where it landed: her powers change (the real game decides what follows).
        if (const int at = graph.on(body.feet()); at >= 0 && (graph.tabletBits(at) & ~carried) != 0) break;
    }
    terrain_->end(run);
    return out;
}

}  // namespace cosmic::tas
