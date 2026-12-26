#pragma once

// Horlogerie (simulation 23): the eighteen mechanisms of the Échappement (raid 2, docs/RAIDS.md §34) as level objects,
// playable in any level (alone, in a team, in a raid's zones) and placed in the level editor (category « Horlogerie »).
// docs/LEVEL_FORMAT.md « Horlogerie » lists each object and its properties. Everything here is simulation: each object
// runs on its own clock (the time since its zone woke, LevelZones), scaled by the time fields and freezes around it
// (Clockwork), never on the display's time. preview() (the editor's « Aperçu du cycle ») shows the state an object will
// have t seconds after its zone woke, nobody touching it — the same arithmetic as its step.

#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "engine/animation/Animation.h"
#include "game/gameplay/Clockwork.h"
#include "game/gameplay/Entity.h"

namespace cosmic {

/// The ids of a list (« a, b; c »); an id may carry its hours (« porte@3-5 »): see hourWindow.
std::vector<std::string> clockIds(const std::string& list);
/// The id of « porte@3-5 » (« porte »).
std::string clockIdOf(const std::string& entry);
/// Whether `hour` (1..12) is in the window « 3-5, 9, 11-1 » (wrapping past 12). Empty: never.
bool hourInWindow(const std::string& window, int hour);

/// Base of every clockwork object: its clock, its world (colours), its sprite sheet (sprites/objects/clockwork).
class ClockworkEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void digest(std::vector<float>& out) const override { out.push_back(clock_); }

    /// The regions of time it makes now (a field, a freeze).
    virtual void timeRegions(std::vector<TimeRegion>& /*out*/) const {}
    /// Carries the bodies standing on it or hanging from it (after the moving platforms carried theirs).
    virtual void carry(GameWorld& /*w*/, std::vector<ClockBody>& /*bodies*/, float /*dt*/) {}
    /// The editor's preview: its state `t` seconds after its zone woke, nobody touching it.
    virtual void preview(GameWorld& w, float t);
    /// Its cycle (seconds; the preview's slider spans the longest), 0: none.
    virtual float cycleLength() const { return 0.0f; }
    /// A winding key: how much it drives the mechanisms it is linked to (1 wound, 0 flat), and which.
    virtual float drive() const { return 1.0f; }
    virtual bool drivesTargets() const { return false; }
    int world() const { return world_; }
    float clock() const { return clock_; }

protected:
    /// Draws cell (`col`, row = its world) of its sheet (cells of `cell` px) at `dst`, turned `angleDeg` about `pivot`
    /// (from dst's top-left, world px).
    void drawCell(RenderContext& ctx, int col, Vec2 cell, const Rect& dst, Color tint = Color::white(), float angleDeg = 0.0f,
                  const Vec2* pivot = nullptr, bool flip = false) const;
    Color shade(int s) const { return clockWorldColor(world_, s); }
    float clock_ = 0.0f;
    int world_ = 5;
    TexturePtr sheet_;
    std::string sheetName_;
};

/// Keeps one one-way collider per body slot under the body's feet on a moving surface (a gear's crown, a hand): a
/// chain of platform segments carried by the surface, each one where a body stands. surfaceAt() gives the surface.
struct SurfacePads {
    std::array<uint32_t, kClockSlots> pad{};
    std::array<float, kClockSlots> padY{};
    std::array<bool, kClockSlots> on{};
    bool owns(uint32_t collider) const;
    void disableAll(GameWorld& w);
};

// ---------------------------------------------------------------- H1 Engrenage
class GearEntity : public ClockworkEntity {
public:
    using ClockworkEntity::ClockworkEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    void carry(GameWorld& w, std::vector<ClockBody>& bodies, float dt) override;
    void preview(GameWorld& w, float t) override;
    float cycleLength() const override;
    bool loopReset(GameWorld& w) override;
    void digest(std::vector<float>& out) const override;
    float angle() const { return angle_; }    // radians, clockwise
    float omega() const { return omega_; }    // rad/s now (clockwise > 0)
    int teeth() const { return teeth_; }
    float radius() const { return radius_; }
    /// The top of its crown at `x` (false off its walkable arc).
    bool surfaceAt(float x, float& y, float& slopeDeg) const;

private:
    /// How far it has turned `t` seconds after its zone woke (radians, clockwise), its phase aside.
    double travelAt(float t, int depth = 0) const;
    void resolveMaster(GameWorld& w);
    void setTravel(double travel);
    GearEntity* master_ = nullptr;
    bool masterResolved_ = false;
    double travel_ = 0.0, prevTravel_ = 0.0;  // turned since the start (double: hours of play stay exact to the pixel)
    float angle_ = 0.0f, prevAngle_ = 0.0f, omega_ = 0.0f;
    float speed_ = 0.0f, radius_ = 48.0f;
    int teeth_ = 12;
    bool running_ = true;
    Vec2 center_;
    uint32_t core_ = 0;
    SurfacePads pads_;
};

// ---------------------------------------------------------------- H2 Balancier
class PendulumEntity : public ClockworkEntity {
public:
    using ClockworkEntity::ClockworkEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    void carry(GameWorld& w, std::vector<ClockBody>& bodies, float dt) override;
    bool wantsPlayerOverlap() const override { return grip_; }
    Rect overlapBox() const override { return gripRect(); }
    void onPlayerStay(GameWorld& w, float dt) override;
    void preview(GameWorld& w, float t) override;
    float cycleLength() const override { return period_; }
    bool loopReset(GameWorld& w) override;
    Vec2 bob() const { return bob_; }
    Vec2 bobVelocity() const { return bobVel_; }
    uint32_t colliderId() const { return collider_; }
    Rect gripRect() const;

private:
    Vec2 bobAt(float t) const;
    void place(GameWorld& w, float dt);
    Vec2 pivot_, bob_, prevBob_, bobVel_, delta_;
    float length_ = 96.0f, amplitude_ = 0.7f, period_ = 3.0f, phase_ = 0.0f, width_ = 32.0f;
    bool grip_ = true, running_ = true;
    uint32_t collider_ = 0;
    std::array<bool, kClockSlots> attached_{};
    Rect lastGrip_;  // its rod's grip before this step's swing (what a climber holds)
};

// ---------------------------------------------------------------- H3 Échappement
class EscapementEntity : public ClockworkEntity {
public:
    using ClockworkEntity::ClockworkEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    void carry(GameWorld& w, std::vector<ClockBody>& bodies, float dt) override;
    void preview(GameWorld& w, float t) override;
    float cycleLength() const override;
    bool loopReset(GameWorld& w) override;
    uint32_t colliderId() const { return collider_; }
    /// Where its box is `t` seconds into its run (the step's arithmetic).
    Vec2 posAt(float t) const;

private:
    Vec2 start_, step_, delta_, prevPos_;
    int steps_ = 4;
    float interval_ = 1.0f, move_ = 0.12f, phase_ = 0.0f;
    int back_ = 0;  // 0 pingpong, 1 rewind, 2 loop
    bool solid_ = false, running_ = true;
    uint32_t collider_ = 0;
    float tick_ = 0.0f;  // display: the click of its last notch
};

// ---------------------------------------------------------------- H4 Remontoir
class WindingKeyEntity : public ClockworkEntity {
public:
    using ClockworkEntity::ClockworkEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool onPowerHit(GameWorld& w, const std::string& power, const Rect& area) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    void preview(GameWorld& w, float t) override;
    float cycleLength() const override { return duration_; }
    bool loopReset(GameWorld& w) override;
    void digest(std::vector<float>& out) const override;
    float drive() const override;
    bool drivesTargets() const override { return true; }
    void wind(GameWorld& w);
    float spring() const { return spring_; }
    float duration() const { return duration_; }
    float rampTime() const { return ramp_; }
    const std::vector<std::string>& targets() const { return targets_; }

private:
    std::vector<std::string> targets_;
    float duration_ = 6.0f, ramp_ = 1.5f, spring_ = 0.0f, cooldown_ = 0.0f, turn_ = 0.0f;
};

// ---------------------------------------------------------------- H5 Champ temporel
class TimeFieldEntity : public ClockworkEntity {
public:
    using ClockworkEntity::ClockworkEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    bool timeImmune() const override { return true; }
    void timeRegions(std::vector<TimeRegion>& out) const override;
    bool loopReset(GameWorld& w) override;
    void digest(std::vector<float>& out) const override;
    float factor() const { return factor_; }
    bool on() const { return on_; }

private:
    float factor_ = 0.5f;
    bool on_ = true;
    TexturePtr fx_;  // its bubble (sprites/objects/clockwork/temps_fx.png)
};

// ---------------------------------------------------------------- H6 Liane éclair
class FlashVineEntity : public ClockworkEntity {
public:
    using ClockworkEntity::ClockworkEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool wantsPlayerOverlap() const override { return ladder_; }
    Rect overlapBox() const override { return grown(); }
    void onPlayerStay(GameWorld& w, float dt) override;
    void preview(GameWorld& w, float t) override;
    float cycleLength() const override { return grow_ + hold_ + wither_ + rest_; }
    bool loopReset(GameWorld& w) override;
    /// How grown it is at `t` (0 none … 1 whole) and whether it withers (display).
    float grownAt(float t, bool* withering = nullptr) const;
    Rect grown() const;
    float growth() const { return growth_; }

private:
    void apply(GameWorld* w);
    bool ladder_ = true;
    float grow_ = 0.8f, hold_ = 1.6f, wither_ = 0.6f, rest_ = 1.2f, phase_ = 0.0f;
    float growth_ = 0.0f;
    bool withering_ = false;
    uint32_t collider_ = 0;
};

// ---------------------------------------------------------------- H7 Bourgeon
class BudEntity : public ClockworkEntity {
public:
    using ClockworkEntity::ClockworkEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    void preview(GameWorld& w, float t) override;
    float cycleLength() const override { return kOpening + stay_ + kWither + regrow_; }
    bool loopReset(GameWorld& w) override;
    void digest(std::vector<float>& out) const override;
    enum class Phase { Closed, Opening, Open, Withering, Regrowing };
    Phase phase() const { return phase_; }
    static constexpr float kOpening = 0.3f;
    static constexpr float kWither = 0.5f;

private:
    void setPhase(GameWorld* w, Phase p);
    Phase phase_ = Phase::Closed;
    float timer_ = 0.0f, radius_ = 64.0f, stay_ = 2.5f, regrow_ = 2.0f;
    uint32_t collider_ = 0;
};

// ---------------------------------------------------------------- H8 Ronces envahissantes
class ThornWallEntity : public ClockworkEntity {
public:
    using ClockworkEntity::ClockworkEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    bool wantsPlayerOverlap() const override { return !asleep(); }
    Rect overlapBox() const override { return box.expanded(-3.0f); }
    void onPlayerStay(GameWorld& w, float dt) override;
    void onPlayerRespawn(GameWorld& w) override;
    void preview(GameWorld& w, float t) override;
    float cycleLength() const override;
    bool loopReset(GameWorld& w) override;
    void digest(std::vector<float>& out) const override;
    bool moving() const { return moving_; }
    float travelled() const { return travelled_; }
    /// 2.219 (simulation 39): « hidden », not there before it sets off nor once at the end of its course.
    bool asleep() const { return hidden_ && (done_ || (!moving_ && travelled_ <= 0.0f)); }

private:
    void placeAt(float d);
    Vec2 start_, dir_;
    float length_ = 0.0f, speed_ = 70.0f, travelled_ = 0.0f;
    bool moving_ = false, done_ = false, hidden_ = false;
};

// ---------------------------------------------------------------- H9 Flocon porteur
class SnowflakeEntity : public ClockworkEntity {
public:
    using ClockworkEntity::ClockworkEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    void carry(GameWorld& w, std::vector<ClockBody>& bodies, float dt) override;
    void preview(GameWorld& w, float t) override;
    float cycleLength() const override { return fall_ / speed_ + respawn_; }
    bool loopReset(GameWorld& w) override;
    /// Its top-left at `t` (and whether it is there: false while it forms again at the top).
    Vec2 posAt(float t, bool& there, float& form) const;
    uint32_t colliderId() const { return collider_; }

private:
    void place(GameWorld* w, float dt);
    Vec2 start_, delta_, prevPos_;
    float fall_ = 192.0f, speed_ = 28.0f, respawn_ = 0.8f, sway_ = 6.0f, phase_ = 0.0f;
    bool there_ = true;
    float form_ = 1.0f;
    uint32_t collider_ = 0;
};

// ---------------------------------------------------------------- H10 Sablier gelé
class FrozenHourglassEntity : public ClockworkEntity {
public:
    using ClockworkEntity::ClockworkEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool onPowerHit(GameWorld& w, const std::string& power, const Rect& area) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    bool timeImmune() const override { return true; }
    void timeRegions(std::vector<TimeRegion>& out) const override;
    void preview(GameWorld& w, float t) override;
    float cycleLength() const override { return duration_ + cooldown_; }
    bool loopReset(GameWorld& w) override;
    void digest(std::vector<float>& out) const override;
    void strike(GameWorld& w);
    bool freezing() const { return frozen_ > 0.0f; }

private:
    float radius_ = 120.0f, duration_ = 4.0f, cooldown_ = 1.0f;
    float frozen_ = 0.0f, recharge_ = 0.0f;
    TexturePtr fx_;  // its frozen bubble (sprites/objects/clockwork/temps_fx.png)
};

// ---------------------------------------------------------------- H11 Boucle
class TimeLoopEntity : public ClockworkEntity {
public:
    using ClockworkEntity::ClockworkEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool timeImmune() const override { return true; }
    void preview(GameWorld& w, float t) override;
    float cycleLength() const override { return period_; }
    void digest(std::vector<float>& out) const override;
    /// Brings what it holds back to its start (not the players); its echoes begin.
    void turn(GameWorld& w);
    int turns() const { return turns_; }
    float left() const { return period_ - std::fmod(clock_ + phase_, period_); }
    bool records() const { return !echoes_.empty(); }

private:
    struct Track {
        bool started = false;
        int start = 0;
        Rect box;
        Vec2 vel;
        float facing = 1.0f;
        std::vector<InputFrame> inputs;
    };
    void record(GameWorld& w);
    float period_ = 8.0f, phase_ = 0.0f;
    int turns_ = 0, ticks_ = 0;
    std::vector<std::string> linked_;
    std::vector<std::string> echoes_;  // the nova_echo objects it feeds
    bool levers_ = true;
    std::vector<Track> tracks_;
    TexturePtr fx_;  // its corners, its veil and the wave of its turn (sprites/objects/clockwork/boucle_fx.png)
};

// ---------------------------------------------------------------- H12 Écho de Nova
class NovaEchoEntity : public ClockworkEntity {
public:
    using ClockworkEntity::ClockworkEntity;
    void init(GameWorld& w) override;
    void render(RenderContext& ctx) override;
    const std::string& loopId() const { return loop_; }
    bool levers() const { return obj_.prop<bool>("levers", true); }

private:
    std::string loop_;
    AnimationSetPtr nova_;
    const Clockwork* system_ = nullptr;  // its world's clockwork (the echoes it shows)
};

// ---------------------------------------------------------------- H13 Plaque de pression
class PressurePlateEntity : public ClockworkEntity {
public:
    using ClockworkEntity::ClockworkEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool loopReset(GameWorld& w) override;
    void digest(std::vector<float>& out) const override;
    bool pressed() const { return pressed_; }

private:
    std::vector<std::string> targets_;
    bool pressed_ = false, invert_ = false, started_ = false;
    uint32_t collider_ = 0;
};

// ---------------------------------------------------------------- H14 Pierre à rebours
class RewindStoneEntity : public ClockworkEntity {
public:
    using ClockworkEntity::ClockworkEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    void carry(GameWorld& w, std::vector<ClockBody>& bodies, float dt) override;
    void preview(GameWorld& w, float t) override;
    float cycleLength() const override;
    bool loopReset(GameWorld& w) override;
    void digest(std::vector<float>& out) const override;
    /// 0: fallen, 1: in its place.
    float up() const { return up_; }

private:
    void place(GameWorld* w, float dt);
    float upAtCycle(float t) const;
    Rect home_;
    bool cycle_ = false;
    float drop_ = 96.0f, rise_ = 0.5f, stay_ = 0.0f, radius_ = 48.0f, period_ = 4.0f, phase_ = 0.0f;
    float up_ = 0.0f, held_ = 0.0f;
    bool rising_ = false;
    Vec2 delta_;
    uint32_t collider_ = 0;
};

// ---------------------------------------------------------------- H15 Gravats montants
class RisingRubbleEntity : public ClockworkEntity {
public:
    using ClockworkEntity::ClockworkEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    void carry(GameWorld& w, std::vector<ClockBody>& bodies, float dt) override;
    void preview(GameWorld& w, float t) override;
    float cycleLength() const override { return box.h / speed_; }
    bool loopReset(GameWorld& w) override;
    /// Stone k's top-left at `t` and whether it shows (it forms at the bottom, crumbles at the top).
    Vec2 stoneAt(int k, float t, float& shown) const;
    int count() const { return count_; }

private:
    void place(GameWorld* w, float dt);
    int count_ = 3;
    float speed_ = 40.0f, size_ = 24.0f, phase_ = 0.0f;
    int damage_ = 1;
    std::vector<uint32_t> colliders_;
    std::vector<Vec2> pos_, delta_;
    std::vector<float> shown_;
    float hitCooldown_ = 0.0f;
};

// ---------------------------------------------------------------- H16 Seconde suspendue (+ ses pages)
class SuspendedSecondEntity : public ClockworkEntity {
public:
    using ClockworkEntity::ClockworkEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool timeImmune() const override { return true; }
    void timeRegions(std::vector<TimeRegion>& out) const override;
    void preview(GameWorld& w, float t) override;
    float cycleLength() const override { return frozen_ + running_; }
    void digest(std::vector<float>& out) const override;
    bool frozenNow() const { return frozenAt(clock_); }
    bool frozenAt(float t) const;
    /// Seconds into its running half (0 while frozen), and its length.
    float runningFor(float t) const;
    float runningLength() const { return running_; }
    float localClock() const { return clock_; }

private:
    float frozen_ = 2.0f, running_ = 2.0f, phase_ = 0.0f;
};

class SuspendedPageEntity : public ClockworkEntity {
public:
    using ClockworkEntity::ClockworkEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool timeImmune() const override { return true; }
    void carry(GameWorld& w, std::vector<ClockBody>& bodies, float dt) override;
    void preview(GameWorld& w, float t) override;
    bool loopReset(GameWorld& w) override { return false; }
    /// Its offset from its place and whether it is solid, at its second's time `t`.
    Vec2 offsetAt(float t, bool& solid, float& alpha) const;

private:
    void place(GameWorld* w, float secondTime, float dt);
    SuspendedSecondEntity* second_ = nullptr;
    bool fly_ = false, solid_ = true;
    float distance_ = 160.0f, alpha_ = 1.0f;
    Vec2 home_, delta_;
    uint32_t collider_ = 0;
};

// ---------------------------------------------------------------- H17 Aiguille
class ClockHandEntity : public ClockworkEntity {
public:
    using ClockworkEntity::ClockworkEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    void carry(GameWorld& w, std::vector<ClockBody>& bodies, float dt) override;
    void preview(GameWorld& w, float t) override;
    float cycleLength() const override;
    bool loopReset(GameWorld& w) override;
    void digest(std::vector<float>& out) const override;
    /// Its angle in degrees, clockwise from twelve o'clock.
    float angleDeg() const { return angle_; }
    float angleAt(float t) const;
    /// The top edge of its bar at `x`; its slope (degrees from the horizontal).
    bool surfaceAt(float x, float& y, float& slopeDeg) const;
    Vec2 pivot() const { return pivot_; }

private:
    Vec2 pivot_;
    float length_ = 160.0f, back_ = 32.0f, speed_ = 20.0f, start_ = 90.0f, maxSlope_ = 40.0f;
    int ticks_ = 0;
    float angle_ = 90.0f, prevAngle_ = 90.0f, omega_ = 0.0f;  // degrees, degrees per second
    float travel_ = 0.0f;  // degrees turned since the start (its clock driven)
    bool running_ = true;
    SurfacePads pads_;
};

// ---------------------------------------------------------------- H18 Heures
class HourClockEntity : public ClockworkEntity {
public:
    using ClockworkEntity::ClockworkEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool timeImmune() const override { return false; }
    void preview(GameWorld& w, float t) override;
    float cycleLength() const override { return hour_ * 12.0f; }
    bool loopReset(GameWorld& w) override;
    void digest(std::vector<float>& out) const override;
    /// The hour shown (1..12) at its time `t`.
    int hourAt(float t) const;
    int hour() const { return shown_; }
    /// Whether target `id` (or its entry) is open / active at `hour`.
    bool openAt(const std::string& entry, int hour) const;
    const std::vector<std::string>& entries() const { return entries_; }
    /// Le Cadran Central (game/raid/RaidRun): its entries dealt again before its first step (the instance's seed), or none
    /// (its world repaired: it rules nothing any more). What it switched stays as it is until told otherwise.
    void setEntries(std::vector<std::string> entries);
    /// Seconds an hour lasts.
    float hourLength() const { return hour_; }

private:
    void apply(GameWorld& w, bool first);
    float hour_ = 2.0f;
    int start_ = 12, shown_ = 12;
    bool started_ = false, activeMode_ = false;
    std::string hours_;
    std::vector<std::string> entries_;
    std::vector<int8_t> state_;  // per entry: -1 unknown, 0 closed, 1 open
};

}  // namespace cosmic
