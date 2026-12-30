#pragma once

#include "game/gameplay/entities/MechanicArt.h"
#include <string>
#include <vector>

#include "engine/animation/Animation.h"
#include "engine/camera/Camera.h"
#include "game/gameplay/Entity.h"
#include "game/gameplay/LiquidJets.h"
#include "game/gameplay/LiquidShape.h"
#include "game/levels/DecorAtlas.h"

namespace cosmic {

class Enemy;
struct PowerDefinition;

/// Helper: loads an animation set once and plays clips.
struct AnimatedSprite {
    AnimationSetPtr set;
    Animator anim;
    void load(ResourceManager& res, const std::string& path, const std::string& clip);
    void draw(RenderContext& ctx, Vec2 anchor, bool flip = false, Color tint = Color::white(), float angle = 0.0f,
              BlendMode blend = BlendMode::Alpha) const;
};

// ================================================== 2.80: passages that close behind a team

/// 2.80 (rules of cooperation 4, docs/COOP.md « Passages qui se ferment »): a passage told to close
/// (a door, a power gate formed again, a laser switched on by « close ») in a team or a raid zone
/// waits, open, until every player of the team still there is through it (GameWorld::teamThrough).
/// Its inner side: the side of the object that closed it (the action's « from »: the arena, the object
/// of the event — a trigger, a lever…); without one, the side the whole team is on. Alone, it closes at
/// once, as it always did.
struct PassageClosing {
    bool waiting = false;
    bool hasInner = false;
    Vec2 inner;  // a point on its inner side
    Rect span;   // what it closes (the door, the gate, the beam)
    /// Asked to close `span` by the object `params` names (« from »). True: close now; false: it waits.
    bool ask(GameWorld& w, const Rect& span, const Json& params);
    /// While it waits (every step): true once it may close (it stops waiting).
    bool ready(GameWorld& w);
};
/// The passage `e` waiting for the team before it closes (a door, a power gate, a laser), else nullptr.
const PassageClosing* passageWaiting(const LevelEntity& e);

// ================================================================ platforms

class MovingPlatformEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    Vec2 lastDelta() const { return delta_; }
    uint32_t colliderId() const { return collider_; }
    std::string debugInfo() const override;
    /// 2.79 (raids: the simulated players aim where it WILL be, game/raid/nav): the top-left of its box
    /// at each of the next `steps` steps if nothing changes its course — the very arithmetic of
    /// fixedUpdate (advanceRoute, routePos), so the prediction is exact; `rider`: someone stands on it (a
    /// platform that waits for a rider leaves). An orbit or a bubble: where it is. Reads only.
    void predict(int steps, float dt, bool rider, std::vector<Vec2>& out) const;
    bool predictable() const;
    bool waitsForRider() const { return triggered_ && !moving_; }
    /// Horlogerie (H11, a « Boucle »): back to where and how the level placed it.
    bool loopReset(GameWorld& w) override;

private:
    void advanceRoute(float& t, float& dir, float& wait, bool moving, float dt, float speed, float waitTime) const;
    Vec2 routePos(float t) const;
    uint32_t collider_ = 0;
    Vec2 start_, end_, delta_, prevPos_;
    float t_ = 0.0f, dir_ = 1.0f, wait_ = 0.0f, length_ = 1.0f;
    bool moving_ = true;
    bool triggered_ = false;
    // 2.33: in orbit around its starting place (an ellipse of radii |dx|, |dy|).
    bool orbit_ = false;
    // 2.187 (simulation 35): a route through several stops (`path`) or a closed circuit (`loop`): the stops
    // (top-left of its box, the first one again at the end of a circuit) and the distance run at each one.
    // Empty: the plain route start_ → end_.
    std::vector<Vec2> pts_;
    std::vector<float> cum_;
    bool loop_ = false;
    // 2.235 (simulation 45, the Mer de nuages): « weighted », it goes its way (dx, dy) while someone stands on it and
    // drifts back home at `back` px/s once left; `style`: drawn with a row of the one-way platforms' sheet (-1: engines).
    bool weighted_ = false;
    int styleRow_ = -1;
    Vec2 center_;
    float angle_ = 0.0f;
    TexturePtr tex_;
    Vec2 orbitPos(float angle) const;
    // 2.64: a carrying bubble (object type « bubble »): it waits where it was born, leaves when
    // Nova stands on it, goes once along its route, pops at the end (its collider off) and is
    // born again at its place `respawn` seconds later.
    bool bubble_ = false;
    bool popped_ = false;
    float reborn_ = 0.0f;   // seconds until it is born again (popped)
    float shown_ = 1.0f;    // display only: 0 → 1 as it grows back, the burst after a pop
    float burst_ = 0.0f;
    Vec2 burstAt_;
    void bubbleStep(GameWorld& w, float dt);
    void renderBubble(RenderContext& ctx) const;

public:
    bool isBubble() const { return bubble_; }
    bool popped() const { return popped_; }
    void update(GameWorld& w, float dt) override;
};

class CrumblePlatformEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    void onPlayerRespawn(GameWorld& w) override;
    /// 2.33: "break" (or "activate", "open"): it gives way at once, by an event.
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    /// 2.79 (raids, game/raid/nav): read only — its collider, its phase (0 firm, 1 shaking, 2 fallen) and
    /// the seconds left in it (a shaking platform falls when they run out; a fallen one comes back).
    uint32_t colliderId() const { return collider_; }
    int crumblePhase() const { return static_cast<int>(phase_); }
    float crumbleTimer() const { return timer_; }
    bool loopReset(GameWorld& w) override;  // Horlogerie (H11): firm again

private:
    void giveWay(GameWorld& w);
    /// 2.56, style « ember »: a perch of embers of the Phénix's nest; it catches fire under Nova,
    /// burns to ash, then is reborn from it (display only: the same simulation as any other).
    void renderEmber(RenderContext& ctx) const;
    enum class Phase { Solid, Shaking, Fallen } phase_ = Phase::Solid;
    uint32_t collider_ = 0;
    float timer_ = 0.0f;
    TexturePtr tex_;
    bool ember_ = false;
};

/// 2.57: an altar of the Liche's crypt (« Autel de la Liche »): a block of carved stone whose top
/// can be stood on (a ledge); the Liche floats over the altars of its arena and teleports between
/// them (game/enemies/LicheAttacks.cpp). Drawn by the game: its runes take the light of the boss's
/// phase and glow when the Liche floats over it, or is about to appear there.
class AltarEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void update(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;

private:
    uint32_t collider_ = 0;
    Color color_{170, 120, 255, 255};  // display: the soul fire of its runes
    float glow_ = 0.0f;                // display: how bright they burn (0 .. 1.5)
    bool crystal_ = false;             // display: it holds the phylactery
};

/// 2.58, the machinery of the Titan's foundry, drawn by the game (game/enemies/TitanAttacks.cpp
/// drives it through BossHazards):
///  * a conveyor belt (« Tapis roulant »): a strip of the floor (its rect: the top of the floor);
///    while the Titan runs its belts it carries Nova along, its arrows showing which way;
///  * a press (« Presse hydraulique »): its housing in the roof (its rect); its head and its rod come
///    down onto the surface under it when the Titan sets it off;
///  * a valve spot (« Vanne de pression »): a pipe and its flange on a wall or a ledge; when the Titan
///    stalls, a valve (an enemy to turn by hitting it) appears there.
class ConveyorEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    /// 2.176: « speed » (px/s, negative: to the left; 0: the Titan's, run by its attack): a belt of its own, always on,
    /// carrying the players standing on it (running against it still wins, a jump frees them).
    void fixedUpdate(GameWorld& w, float dt) override;
    void update(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;

private:
    float scroll_ = 0.0f;   // display: how far its slats have moved
    float speed_ = 0.0f;    // display: its speed now (px/s, signed)
    float warn_ = 0.0f;     // display: about to start (its arrows flash)
    Color color_{255, 194, 60, 255};
};

class PressEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void update(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;

private:
    bool busy_ = false;     // display: the Titan's press there is out (it draws the head)
    float hiss_ = 0.0f;
    Color color_{255, 194, 60, 255};
};

class ValveSpotEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void update(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;

private:
    float glow_ = 0.0f;     // display: a valve waits there to be turned
    Color color_{255, 194, 60, 255};
};

class PowerGateEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool onPowerHit(GameWorld& w, const std::string& power, const Rect& area) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    void onPlayerRespawn(GameWorld& w) override;
    const PassageClosing* closingWait() const { return closing_.waiting ? &closing_ : nullptr; }
    bool open() const { return broken_; }  // broken, dissolved, or (a herse d'horloge) raised

private:
    void destroy(GameWorld& w);
    void form(GameWorld& w);  // 2.80: formed again (« close », « enable »)
    std::string power_;
    uint32_t collider_ = 0;
    PassageClosing closing_;  // 2.80: formed again in a team: once the whole team is through
    bool broken_ = false;
    float crack_ = 0.0f;
    float hintCooldown_ = 0.0f;
    // 2.24x « time_slow », the herse d'horloge (the gate of the Cité des engrenages): raised only while time is slowed
    // near it, lowered again once the slow is over and nobody stands under it.
    void clockStep(GameWorld& w, float dt);
    bool opened_ = false;  // opened by an event: kept up
    float lift_ = 0.0f;  // 0 down, 1 raised: how far its bars are drawn up (display, follows broken_)
    AnimatedSprite sprite_;
    TexturePtr beam_, icons_;
    TexturePtr druse_;  // simulation 52 (display only): a Dash gate of the Cavernes de cristal wears their druse
};

class BouncePadEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void update(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool wantsPlayerOverlap() const override { return true; }
    void onPlayerStay(GameWorld& w, float dt) override;

private:
    AnimatedSprite sprite_;
    float cooldown_ = 0.0f;
};

class LadderEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void render(RenderContext& ctx) override;
    bool wantsPlayerOverlap() const override { return true; }
    void onPlayerStay(GameWorld& w, float dt) override;

private:
    TexturePtr tex_;
};

// ================================================================== hazards

class SpikesEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void render(RenderContext& ctx) override;
    bool wantsPlayerOverlap() const override { return true; }
    Rect overlapBox() const override { return hitbox_; }
    void onPlayerStay(GameWorld& w, float dt) override;

private:
    Rect hitbox_;
    TexturePtr tex_;
};

class LiquidEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool wantsPlayerOverlap() const override { return true; }
    /// A pool: its surface 5 px under its top. Lot E (2.236): a bubble (« forme »), the rectangle around its shape.
    /// Simulation 48: a pool with waves, from 5 px under its highest crest.
    Rect overlapBox() const override {
        return bubble() ? shape_.bounds : Rect{box.x, box.y - swell_.amp + 5, box.w, box.h + swell_.amp - 5};
    }
    /// A bubble: its shape, 3 px inside its membrane (game/gameplay/LiquidShape.h).
    bool overlaps(const Rect& body) const override;
    void onPlayerStay(GameWorld& w, float dt) override;
    void onPlayerEnter(GameWorld& w) override;

    bool swimmable() const;
    /// Lot E (2.236): a bubble floating in the air (any « forme » but « bassin »), crossed from every side.
    bool bubble() const { return form_ != LiquidForm::Bassin; }
    /// Its surface above x: a pool's top, a bubble's outline above x (a swimmer is held there). Simulation 48: a pool's
    /// waves (LiquidJets.h), at this step of its clock.
    float surfaceAt(float x) const;
    /// Simulation 48: its waves (« swell » and the like; none: a flat pool, as before) and their clock (its zone's).
    const LiquidSwell& swell() const { return swell_; }
    float swellClock() const { return swellClock_; }
    void digest(std::vector<float>& out) const override;
    bool loopReset(GameWorld& w) override;

private:
    LiquidSwell swell_;
    float swellClock_ = 0.0f;
    std::string kind_;
    TexturePtr tex_;
    float bubbleTimer_ = 0.0f;
    LiquidForm form_ = LiquidForm::Bassin;
    LiquidShape shape_;  // a bubble's shape, as it touches (3 px inside its membrane)
};

class DamageZoneEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool wantsPlayerOverlap() const override { return true; }
    void onPlayerStay(GameWorld& w, float dt) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    /// 2.72, style « magma » (the raids' rising magma, docs/RAIDS.md §15): it rises from the bottom
    /// of its box when switched on (`rise` seconds) and drains when switched off (`fall`); only the
    /// part under its surface hurts, the players as before and every enemy caught in it alike
    /// (not the bosses). Drawn over the players and the enemies: nothing shows through it, a
    /// glow at its surface above what it hides. « warn » (sent `warn` s before a rise) shows its
    /// telegraph: the level it will reach, glowing cracks, heat.
    Rect overlapBox() const override;
    /// 2.75: a raid's periodic liquid of another style (souls, plasma, embers…) is drawn over the actors
    /// too (prop « overActors », tools/levelgen/raid_asterion.py).
    bool drawnOverActors() const override { return magma_ || obj_.prop<bool>("overActors", false); }
    bool magma() const { return magma_; }
    bool loopReset(GameWorld& w) override;  // Horlogerie (H11): on or off as placed
    /// Share of the box under the magma now (0: drained, 1: full); the part that hurts.
    float magmaLevel() const { return level_; }
    Rect magmaBody() const;
    bool warning() const { return warnLeft_ > 0.0f; }
    /// 2.171, style « rising » (docs/LEVEL_FORMAT.md « Lave montante »): the lava of a tower, rising from the bottom of
    /// its box at the speed of the height it has reached (« speeds »: "tiles above the bottom:tiles per second,…"),
    /// stopping at its top; touching it is death. Each checkpoint taken remembers where it was; a respawn puts it back
    /// there, never closer than « margin » tiles under the player, and holds it « grace » seconds.
    bool rising() const { return rising_; }
    float surfaceY() const { return magmaBody().y; }
    /// 2.176 (« dir »: up, right, left): a wall of lava running sideways (the horizontal death wall), the same rules
    /// along x: « speeds » by the tiles its front has run, « margin », « maxGap » behind the player.
    int riseDir() const { return dir_; }  // 0 up, 1 right, 2 left
    /// Its front: the y of its surface (up), the x of its edge (right, left).
    float front() const;
    /// Tiles from its front to the player's nearest side (negative: already over them).
    float gapTo(const Rect& player) const;
    void onPlayerRespawn(GameWorld& w) override;

private:
    void renderMagma(RenderContext& ctx) const;
    void renderPlasma(RenderContext& ctx) const;
    void renderAbyss(RenderContext& ctx) const;  // 2.53: the dark water of the Kraken's arena
    void renderEmbers(RenderContext& ctx) const;  // 2.56: the embers under the ash of the Phénix's nest
    void renderSouls(RenderContext& ctx) const;   // 2.57: the ossuary of the Liche's crypt, its souls
    void renderSnow(RenderContext& ctx) const;    // raid « L'Horloger »: the Glacier's slow avalanche (textures)
    float tick_ = 0.0f;
    float fxTimer_ = 0.0f;
    float shown_ = 0.0f;  // display: fades in when enabled (2.33)
    // 2.72, style « magma »: its level (simulation), draining after « disable », the telegraph,
    // the enemies' burn, and what it hides (display: the x of each body under its surface).
    bool magma_ = false;
    bool draining_ = false;
    float level_ = 0.0f;
    float warnLeft_ = 0.0f;
    float enemyTick_ = 0.0f;
    std::vector<float> hidden_;
    // 2.171, style « rising » (simulation): the speeds by height, the hold after a respawn, the level remembered by the
    // last checkpoint taken.
    bool rising_ = false;
    std::vector<std::pair<float, float>> speeds_;  // (tiles above the bottom, tiles per second), by height
    float grace_ = 0.0f;
    float cpLevel_ = 0.0f;
    std::string cpSeen_;
    int dir_ = 0;
    float axisLength() const { return dir_ == 0 ? box.h : box.w; }
    float riseSpeed() const;
};

class SlowZoneEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool wantsPlayerOverlap() const override { return true; }
    void onPlayerStay(GameWorld& w, float dt) override;

private:
    float fxTimer_ = 0.0f;
};

class LaserEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    std::string debugInfo() const override;
    /// 2.79 (raids, game/raid/nav): read only — whether it fires `seconds` from now (its cycle: on, then
    /// off, the same arithmetic as fixedUpdate) and the segment it burns (from its emitter to the wall).
    bool firesIn(float seconds) const;
    Vec2 beamFrom() const { return origin(); }
    Vec2 beamTo() const;
    const PassageClosing* closingWait() const { return closing_.waiting ? &closing_ : nullptr; }
    bool loopReset(GameWorld& w) override;  // Horlogerie (H11): its cycle from the start

private:
    Vec2 origin() const;
    /// 2.80: what its beam crosses at most (from its emitter to the end of its reach).
    Rect reach() const;
    PassageClosing closing_;  // 2.80: « close » in a team: switched on once the whole team is through
    Vec2 endPoint() const { return end_; }
    float cycle_ = 0.0f;
    bool enabled_ = true;
    bool on_ = false;
    bool warning_ = false;
    float hitTimer_ = 0.0f;
    Vec2 end_;
    AnimatedSprite emitter_;
    TexturePtr beam_;
};

// ================================================================= pickups

class Player;
/// A crystal heart's gift to `p` (+`hearts` maximum, healed), shown at `at`; nothing during a daily challenge.
void grantHeartContainer(GameWorld& w, Player& p, int hearts, Vec2 at);

class CollectibleEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool wantsPlayerOverlap() const override { return true; }
    Rect overlapBox() const override { return box.expanded(3); }
    void onPlayerEnter(GameWorld& w) override;
    /// 2.33: a pickup hidden until an event ("spawn", "activate", "enable") shows it.
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    void makeDrop(float vx, float vy);
    Json keepState(GameWorld& w) const override;
    void restoreKept(GameWorld& w, const Json& state) override;
    /// Brought back by the boomerang blade (2.19): moved with it, picked up on reaching Nova.
    bool carriable() const { return type() == "shard" || type() == "energy_orb" || type() == "health_orb"; }
    void carryTo(Vec2 center) {
        box = Rect::fromCenter(center, box.size());
        base_ = center;
        dropping_ = false;
    }

private:
    AnimatedSprite sprite_;
    bool known_ = false;  // 2.172: a relic found in an earlier run (display only: drawn see-through)
    Vec2 base_;
    Vec2 vel_;
    bool dropping_ = false;
    float pickupDelay_ = 0.0f;
    float life_ = -1.0f;
    float seed_ = 0.0f;
    float clock_ = 0.0f;  // 2.112: the time it has run (its bobbing, simulation 22)
};

class PowerUnlockEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void render(RenderContext& ctx) override;
    void update(GameWorld& w, float dt) override;
    bool wantsPlayerOverlap() const override { return true; }
    void onPlayerEnter(GameWorld& w) override;
    const std::string& power() const { return power_; }
    /// The player took this tablet's power and left `dropped` in exchange: the tablet now
    /// offers the dropped power (nothing is ever lost, the player can come back for it).
    void exchange(GameWorld& w, const std::string& dropped);
    /// A challenge without checkpoints restarting: the tablet offers its own power again.
    void restore(GameWorld& w);
    /// A power station (tools/levelgen) that the challenge turned off: it offers nothing.
    bool disabledByChallenge(const GameWorld& w) const;
    /// Feedback of a power just obtained (title, sound, particles).
    static void celebrate(GameWorld& w, const PowerDefinition& def, Vec2 at, const std::string& message,
                          const std::string& dropped = {});

private:
    AnimatedSprite sprite_;
    std::string power_;
    float t_ = 0.0f;
    bool owned_ = false;  // display only (the player carries this power)
    bool stationOff_ = false;  // display only (a station a challenge turned off: dimmed)
};

// ============================================================= interactive

class CheckpointEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void update(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool wantsPlayerOverlap() const override { return true; }
    void onPlayerEnter(GameWorld& w) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    bool activated() const { return activated_; }
    Json keepState(GameWorld& w) const override;
    void restoreKept(GameWorld& w, const Json& state) override;

private:
    void activate(GameWorld& w, bool silent);
    AnimatedSprite sprite_;
    bool activated_ = false;
};

class ExitEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void update(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool wantsPlayerOverlap() const override { return true; }
    Rect overlapBox() const override { return box.expanded(-6); }
    void onPlayerEnter(GameWorld& w) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;

private:
    AnimatedSprite sprite_;
    bool locked_ = false;
    bool near_ = false;
};

class DoorEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    mechart::Look look_;  // 2.181: the terrain it stands in (its textures' colours; display only)
    void init(GameWorld& w) override;
    void update(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    bool isOpen() const { return open_; }
    void setOpen(GameWorld& w, bool open, bool silent = false);
    Json keepState(GameWorld& w) const override;
    void restoreKept(GameWorld& w, const Json& state) override;
    /// 2.80 (rules of cooperation 4): told to close (`params`: « from », the object that closes it): at once
    /// alone; in a team, once the whole team is through (it waits open).
    void close(GameWorld& w, const Json& params);
    void fixedUpdate(GameWorld& w, float dt) override;
    bool loopReset(GameWorld& w) override;  // Horlogerie (H11): open or closed as placed
    const PassageClosing* closingWait() const { return closing_.waiting ? &closing_ : nullptr; }
    /// Titan 20 / Horloger 4 (game/gameplay/ArenaStyles.h), display only: drawn in the style of a gigaboss's arena (the
    /// sheet arena_doors, its clips « <gigaboss>_closed », « _opening », « _open », « _closing »), animated by its state as
    /// before; its collider, its rules and its timing unchanged. -1, or a style without its clips: the usual door.
    void setStyle(GameWorld& w, int style);
    int style() const { return style_; }

private:
    std::string clip(const char* state) const { return prefix_ + state; }
    uint32_t collider_ = 0;
    PassageClosing closing_;  // 2.80
    bool open_ = false;
    bool initialOpen_ = false;
    AnimatedSprite sprite_;
    int style_ = -1;
    float lift_ = 0.0f;  // 2.181: how far its bars went up (display only)
    std::string prefix_;  // the clips' prefix of its style ("" the usual door)
};

class LeverEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void update(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool interactable() const override { return !(used_ && oneShot_) && timer_ <= 0.0f; }
    void interact(GameWorld& w) override;
    const char* interactPrompt() const override { return "Actionner"; }
    Json keepState(GameWorld& w) const override;
    void restoreKept(GameWorld& w, const Json& state) override;
    bool loopReset(GameWorld& w) override;  // Horlogerie (H11): not pulled yet
    /// 2.176 (« duration », seconds, 0: none): a lever on a timer opens its targets, then closes them when its countdown
    /// (drawn over it, ticking) runs out; it can be pulled again then.
    void fixedUpdate(GameWorld& w, float dt) override;
    float timeLeft() const { return timer_; }
    void digest(std::vector<float>& out) const override {
        if (timer_ > 0.0f) out.push_back(timer_);
    }

private:
    AnimatedSprite sprite_;
    bool on_ = false;
    bool used_ = false;
    bool oneShot_ = true;
    float timer_ = 0.0f;
};

/// 2.176, the mechanics of the editor (docs/LEVEL_FORMAT.md « Mécaniques 2.176 »).
/// A red or blue block: solid while its colour is the one switched on (« color »: red, solid at the start, or blue);
/// every « color_switch » of the level swaps them. One that becomes solid over a player waits until they are out.
class ColorBlockEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    mechart::Look look_;  // 2.181: the terrain it stands in (its textures' colours; display only)
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    void onPlayerRespawn(GameWorld& w) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    bool solid() const { return solid_; }
    void setOn(bool redOn);  // the colour switched on (true: red)
    /// 2.221 (simulation 40): « color » green, a passage: off at the start and for every switch, on while a lever (a
    /// timer: a few seconds), a plate or an event sends « open » / « on », off again at « close » / « off ».
    bool passage() const { return passage_; }
    void digest(std::vector<float>& out) const override { out.push_back(solid_ ? 1.0f : 0.0f), out.push_back(want_ ? 1.0f : 0.0f); }

private:
    bool red_ = true;
    bool passage_ = false;  // 2.221: green, driven by its senders only
    bool want_ = false;   // its colour is on (solid as soon as no player is inside)
    bool solid_ = false;
    uint32_t collider_ = 0;
    float flash_ = 0.0f;  // display: just swapped
};

/// The switch of the colour blocks: Nova touches it (again after leaving it) or an event (« toggle ») swaps every colour
/// block of the level; a respawn puts them back as at the start. 2.221 (simulation 40): with a « group », only the
/// blocks and switches of that group (an Outremonde room has its own).
class ColorSwitchEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool wantsPlayerOverlap() const override { return true; }
    void onPlayerEnter(GameWorld& w) override;
    void onPlayerRespawn(GameWorld& w) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    static void swapAll(GameWorld& w, bool redOn, const std::string& group = "");
    void digest(std::vector<float>& out) const override { out.push_back(red_ ? 1.0f : 0.0f); }

private:
    bool red_ = true;     // the colour switched on (red at the start)
    float flash_ = 0.0f;  // display
};

/// A platform on a beat: solid « on » seconds out of every « period », from « offset » (the level's clock); it blinks
/// « warn » seconds before it goes, a tick when it comes back. It never appears inside a player.
class BeatPlatformEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    mechart::Look look_;  // 2.181: the terrain it stands in (its textures' colours; display only)
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool solid() const { return solid_; }
    void digest(std::vector<float>& out) const override { out.push_back(solid_ ? 1.0f : 0.0f); }

private:
    float phase(const GameWorld& w) const;  // seconds into its period
    uint32_t collider_ = 0;
    bool solid_ = true;
    float time_ = 0.0f;  // display: the clock it was last stepped at
};

/// A floor boost: standing on it throws Nova along « dir » at « speed » at least; she keeps it in the air (long jumps).
class BoostPadEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    mechart::Look look_;  // 2.181: the terrain it stands in (its textures' colours; display only)
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;

private:
    float flash_ = 0.0f;  // display
};

/// 2.176: a crate Nova pushes by walking against it on the ground (at « speed », slower than her run); it falls,
/// carries whoever stands on it, never moves into a player; a death (or the action « reset ») puts it back.
class PushBlockEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    void onPlayerRespawn(GameWorld& w) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    void digest(std::vector<float>& out) const override { out.push_back(box.x), out.push_back(box.y), out.push_back(vy_); }
    void rideTo(GameWorld& w, const Rect& b) { vy_ = 0.0f, place(w, b, {}); }  // 2.229: on a moving platform
    uint32_t colliderId() const { return collider_; }  // 2.230: who stands on it rides with it

private:
    void place(GameWorld& w, const Rect& b, Vec2 vel);
    Rect home_;
    uint32_t collider_ = 0;
    float vy_ = 0.0f;
    float pushed_ = 0.0f;  // display: being pushed (its dust)
};

class ReceptorEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void update(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool onPowerHit(GameWorld& w, const std::string& power, const Rect& area) override;
    /// §41 (titan 16): « reset » switches it off again (a raid pair's half hit alone and not followed by the other
    /// within 3 s: game/raid/RaidRun); nothing in a level ever asks it.
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    Json keepState(GameWorld& w) const override;
    void restoreKept(GameWorld& w, const Json& state) override;
    bool loopReset(GameWorld& w) override;  // Horlogerie (H11): off

private:
    AnimatedSprite sprite_;
    bool on_ = false;
    float timer_ = 0.0f;
};

class SignEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void render(RenderContext& ctx) override;
    bool wantsPlayerOverlap() const override { return true; }
    Rect overlapBox() const override { return box.expanded(18); }
    void onPlayerEnter(GameWorld& w) override;
    bool interactable() const override { return !auto_; }
    void interact(GameWorld& w) override;
    const char* interactPrompt() const override { return "Lire"; }

private:
    AnimatedSprite sprite_;
    bool auto_ = true;
};

// =================================================================== zones

class TriggerEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void render(RenderContext& ctx) override;
    bool wantsPlayerOverlap() const override { return true; }
    void onPlayerEnter(GameWorld& w) override;
    void onPlayerExit(GameWorld& w) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    Json keepState(GameWorld& w) const override;
    void restoreKept(GameWorld& w, const Json& state) override;

private:
    bool fired_ = false;
};

class CombatZoneEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool wantsPlayerOverlap() const override { return true; }
    Rect overlapBox() const override { return box.expanded(-12); }
    void onPlayerEnter(GameWorld& w) override;
    void onPlayerRespawn(GameWorld& w) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    std::string debugInfo() const override;
    Json keepState(GameWorld& w) const override;
    void restoreKept(GameWorld& w, const Json& state) override;
    bool started() const { return started_; }
    bool cleared() const { return cleared_; }
    size_t waveCount() const { return waves_.size(); }
    /// Whether one of the arena's waves names this enemy object.
    bool lists(const std::string& objectId) const;
    /// Waves beaten so far (the current one counts once its last enemy is down).
    size_t wavesDone() const { return cleared_ ? waves_.size() : started_ ? wave_ + (waveDelay_ > 0.0f ? 1 : 0) : 0; }
    /// The waves an arena will have, read from the level (same rules as init()).
    static size_t countWaves(const LevelObject& zone, const LevelData& level);

    /// 2.62.2 (simulation 14): an ambush, an arena whose waves hold no boss (a boss's arena
    /// keeps its own rules: it starts again, the boss keeping its wounds). A fall during an
    /// ambush does not reset it: it waits as Nova left it (wave, enemies beaten, the others
    /// where they are with their life), its doors open to let her back in, and closing behind
    /// her as she comes back (suspend(), then onPlayerEnter()). An enemy of an ambush being
    /// fought that leaves the arena is brought back into it (bringBack()).
    bool ambush() const { return ambush_; }
    bool fighting() const { return started_ && !cleared_; }
    /// Waiting for Nova after her fall (its doors open).
    bool suspended() const { return suspended_; }
    /// The wave being fought (0-based; during the pause between two waves, the next one).
    size_t currentWave() const { return waveDelay_ > 0.0f ? wave_ + 1 : wave_; }
    /// The enemies listed by its waves (all waves).
    size_t enemyCount() const;
    /// Enemies still to beat: those alive of the current wave and every one of the waves to come.
    int enemiesLeft(GameWorld& w) const;
    /// The enemies of the current wave alive and awake (display: the HUD's arrows).
    std::vector<const Enemy*> fightingEnemies(GameWorld& w) const;
    /// Nova fell during the fight: an ambush waits for her, its doors open (no effect on
    /// another arena, nor on an ambush not being fought).
    void suspend(GameWorld& w);

private:
    void startWave(GameWorld& w, size_t index);
    void setDoors(GameWorld& w, bool open);
    void bringBack(GameWorld& w);
    /// Where an enemy brought back lands: its spawn point when it is in the arena and free,
    /// otherwise the free place of the arena nearest to it (on the ground for a walker).
    Vec2 returnPoint(GameWorld& w, const Enemy& e, Vec2 spawn) const;
    std::vector<std::vector<std::string>> waves_;
    std::vector<std::string> doors_;
    size_t wave_ = 0;
    bool started_ = false;
    bool cleared_ = false;
    bool ambush_ = false;
    bool suspended_ = false;
    float waveDelay_ = 0.0f;
};

class CameraZoneEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void render(RenderContext& ctx) override;
    const CameraZone& zone() const { return zone_; }
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;

private:
    CameraZone zone_;
};

class SecretAreaEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void render(RenderContext& ctx) override;
    bool wantsPlayerOverlap() const override { return true; }
    void onPlayerEnter(GameWorld& w) override;
    void update(GameWorld& w, float dt) override;
    float reveal() const { return reveal_; }

private:
    float reveal_ = 0.0f;
};

/// "enemy" objects: spawns (and re-spawns) an Enemy, possibly dormant until an event.
class EnemySpawnEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    Enemy* enemy(GameWorld& w) const;
    /// Recreates the enemy (combat zone reset). `dormant` overrides the object's prop.
    void respawn(GameWorld& w, bool dormant);
    /// Combat zone reset after the player's death: a boss comes back with the wounds it had
    /// (life and phase), a defeated boss stays defeated. Other enemies are recreated.
    void respawnKeepingWounds(GameWorld& w, bool dormant);
    bool enemyAlive(GameWorld& w) const;
    bool defeated() const { return defeated_; }
    /// Raid « L'Horloger » (GameWorld::finiteFoes): its enemy was there and is no more (slain, or gone with the zone's
    /// memory): it never comes back (a wave, a loop, an action « spawn »).
    bool slain(GameWorld& w) const;
    /// Where its enemy appears (the feet).
    Vec2 spawnFeet() const { return obj_.rect.bottomCenter(); }
    Json keepState(GameWorld& w) const override;
    void restoreKept(GameWorld& w, const Json& state) override;
    /// Horlogerie (H11): a « Boucle » brings its enemy back as placed (never a boss).
    bool loopReset(GameWorld& w) override;
    /// 2.218 (« armor », simulation 38): its enemy behind a carapace that nothing hurts, bared while a lever on a timer
    /// that targets it is open (« open » / « close »). The seconds left of the latest to close (0: covered).
    bool armored() const { return obj_.prop<bool>("armor", false); }
    float bareLeft(GameWorld& w) const;
    void digest(std::vector<float>& out) const override {
        if (!openBy_.empty()) out.push_back(static_cast<float>(openBy_.size()));
    }

private:
    int8_t boss_ = -1;  // 2.237: its « boss » prop (-1: not read yet)
    uint32_t enemyUid_ = 0;
    bool defeated_ = false;  // a boss beaten in an arena that was reset
    std::vector<std::string> openBy_;  // 2.218: the levers that bare its carapace now
    AnimationSetPtr previewAnim_;
};

// =================================================================== decor

class DecorEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void render(RenderContext& ctx) override;
    float fadeOverride = 1.0f;  // secret areas fade foreground decor

private:
    const DecorSprite* sprite_ = nullptr;
    TexturePtr tex_;
    Color tint_ = Color::white();
    float alpha_ = 1.0f;
    float animSpeed_ = 1.0f;
    float sway_ = 0.0f;
    bool glow_ = true;
    float seed_ = 0.0f;
};

class LightEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    /// L'Outremonde: an Ombre in its core (half its radius) is marked `lit` (Player::stepFormes melts her).
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
};

class EmitterEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void update(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;

private:
    float timer_ = 0.0f;
};

// ================================================================ abilities

/// Anchor for the Grappin power; glows when it is the current target.
class GrapplePointEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool targeted() const { return targeted_; }

private:
    AnimatedSprite sprite_;
    bool targeted_ = false;
    float range_ = 170.0f;
};

/// Rising wind column: lifts a gliding player, slows a falling one.
class UpdraftEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool wantsPlayerOverlap() const override { return true; }
    void onPlayerStay(GameWorld& w, float dt) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    bool blowing() const { return on_; }  // 2.79 (raids, game/raid/nav): read only

private:
    AnimatedSprite vent_;
    bool on_ = true;
    float fxTimer_ = 0.0f;
};

}  // namespace cosmic
