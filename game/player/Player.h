#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <deque>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "engine/animation/Animation.h"
#include "engine/input/InputManager.h"
#include "engine/physics/PhysicsWorld.h"
#include "game/gameplay/Damage.h"
#include "game/outremonde/Formes.h"
#include "game/player/LavaSuit.h"
#include "game/player/PlayerConfig.h"
#include "game/powers/Power.h"

namespace cosmic {

class Enemy;
class GameWorld;
struct EnemyDefinition;
struct RenderContext;

enum class PlayerState {
    Idle,
    Run,
    Jump,
    Fall,
    WallSlide,
    Climb,
    Slide,
    Dash,
    Swim,
    Hurt,
    Dead,
    Respawn,
    Victory,
    Hidden,
    Crouch,  // 2.17: Down on the ground, even standing still (smaller hitbox to dodge)
};
const char* playerStateName(PlayerState s);

/// 2.71 (simulation 15): the direction of the basic attack, chosen when it starts: Up (Up
/// alone, on the ground or in the air), Down (Down alone, in the air only: on the ground Down
/// stays the crouch) or Forward.
enum class SlashDirection : uint8_t { Forward, Up, Down };
/// The first simulation where the attack keeps the aim it started with (its direction, and the
/// bounce of a strike downwards in the air: GameWorld::simulationVersion; a replay recorded
/// before plays with the rules of its time: the aim read at the moment of the hit).
constexpr int kAimedSlashSimulation = 15;
/// 2.90 (simulation 18): after a dash the player stays out of reach of the enemies' blows (their
/// strikes, shots, beams and contact) a little longer: its duration + kDashBlowGuardSeconds (0.31 s
/// for the dash of 0.16 s, 0.21 s before; the dash itself is not longer). The hazards of a level
/// (spikes) keep the guard of before (+0.05 s), so no route through a level changes. A replay
/// recorded before plays with the rules of its time.
constexpr int kLongDashGuardSimulation = 18;
constexpr float kDashGuardSeconds = 0.05f;
/// Simulation 20: the slide's hitbox (wider than the standing one) never starts inside a wall.
/// Before, Nova flush against a wall or a closed door who slid found herself a little inside it,
/// and the collisions only stop a wall ahead of the box: she went through it, whatever its
/// thickness (a closed door of an arena, the boss alive). Now the wider box is moved off the wall
/// it would overlap; without room for it, no slide. Likewise out of a slide under a low ceiling
/// (a dash, a bounce or a blow): the standing box is taken only where there is room for it, else
/// the slide's box is kept until there is (it went through the ceiling, upwards). A replay
/// recorded before plays with the rules of its time.
constexpr int kSlideInWallsSimulation = 20;
/// Simulation 21: a power used during a slide (or a climb) stands Nova up only where there is room
/// for it, like a dash, a bounce or a blow since simulation 20. Before, under a low ceiling, her
/// standing box started inside the block and she ran through it (the TAS's mind found it).
constexpr int kPowerStandUpSimulation = 21;
constexpr float kDashBlowGuardSeconds = 0.15f;
/// 2.155 (simulation 24), « Domptable » (game/player/PlayerMount.cpp): Interact tames a weakened creature that can be
/// ridden (EnemyDefinition::mount), and she rides it for the rest of the level. A replay recorded before never tames.
constexpr int kMountSimulation = 24;
/// 2.157 (simulation 25): a flyer is steered. Jump held in the air holds its height, Up climbs, Down comes down;
/// Jump let go, its wings slow its fall (Down alone dives). Before, held Jump only climbed and it fell like Nova.
constexpr int kFlyerControlSimulation = 25;
/// 2.157 (simulation 25): she sits on its saddle, `seat` of its height above its feet (docs/ENEMY_FORMAT.md), her hips
/// on it and her legs along its flank: her box over it is her height less this. Before, the seat was counted from its
/// top (she stood almost on the ground in front of a tall creature).
constexpr float kSeatedDrop = 6.0f;
/// 2.168 (simulation 26): each kind of creature moves its own way (PlayerMount.cpp, stepMountMove): a runner gallops
/// after a run-up, a flyer beats its wings and glides (its endurance back in the air too, slower), dives and pulls out,
/// a climber holds a wall it touches and hoists itself over its top, a swimmer swims with momentum, floats and strikes
/// with its tail. Before, every one moved as Nova with its multipliers (stepMountEffort; replays of 24 and 25).
constexpr int kMountFeelSimulation = 26;
constexpr float kMountJumpBuffer = 0.14f;  // s (simulation 26), Nova: PlayerConfig::jumpBuffer
constexpr float kMountCoyoteTime = 0.12f;  // s (simulation 26), Nova: PlayerConfig::coyoteTime
/// How far from her box she reaches a creature to tame or to ride (px).
constexpr float kMountReach = 10.0f;
/// 2.155: the keys of a ridden creature's attacks: Attack, then the keys of the power slots 1 to 3 (2.157: its bar in
/// the HUD shows them under its attacks).
inline constexpr Action kMountAttackKeys[4] = {Action::Attack, Action::PowerSlot1, Action::PowerSlot2, Action::PowerSlot3};

/// 2.155: the creature she rides. Its health takes the blows meant for her; its endurance pays for its flight, its
/// climb and its attacks. Simulation state (hashed while she rides), but its animation, which is display only.
struct Mount {
    std::shared_ptr<const EnemyDefinition> def;  // its own copy: the tamed creature leaves the level
    float hp = 0.0f;
    float stamina = 0.0f;
    std::array<float, 4> cooldown{};  // EnemyMount::kMaxAttacks
    float attackPose = 0.0f;          // display: its attack clip, her « cast » pose
    float hurtFlash = 0.0f;           // display
    bool exerting = false;            // its flight or climb this step (no endurance back)
    bool seated = false;              // 2.157 (simulation 25): on its saddle (kSeatedDrop), else as in simulation 24
    // 2.168 (simulation 26, stepMountMove): its own movement.
    float rest = 0.0f;          // s since its last effort (its endurance comes back after 0.35 s)
    float gallop = 0.0f;        // runner: s of run-up (its gallop once long enough)
    float beatTimer = 0.0f;     // flyer: s to its next wing beat while Jump is held
    float beatCooldown = 0.0f;  // flyer
    float dive = 0.0f;          // flyer: its fastest fall in this dive (px/s)
    bool onWall = false;        // climber: holding the wall on `wallSide`
    int wallSide = 1;
    float leap = 0.0f;          // climber: s of its leap along the wall
    float mantle = 0.0f;        // climber: s of hoisting itself over the top
    float stroke = 0.0f;        // swimmer: s of its tail stroke
    float strokeCooldown = 0.0f;
    bool wasInWater = false;    // swimmer
    Animator anim;                    // display only
};

/// 2.155: a creature a player left standing (GameWorld::parkedMounts): Interact rides it again, as it was left.
struct ParkedMount {
    std::shared_ptr<const EnemyDefinition> def;
    float hp = 0.0f;
    float stamina = 0.0f;
    Vec2 feet;
    float facing = 1.0f;
    Animator anim;  // display only
};

/// 2.236: a creature standing at `feet` as if she had left it there (its animation set: display), for
/// GameWorld::parkedMounts (L'Outremonde: her mount waiting where a visit starts).
ParkedMount parkedMount(GameWorld& w, std::shared_ptr<const EnemyDefinition> def, float hp, float stamina, Vec2 feet, float facing);

/// The player character: state machine, precise platforming physics, melee combat,
/// powers, health / energy and animation selection.
class Player {
public:
    void configure(const PlayerConfig& cfg, AnimationSetPtr anim);
    /// Places the player with its feet at `feet`. `materialize` plays the respawn effect.
    void spawn(GameWorld& w, Vec2 feet, bool faceLeft, bool materialize);

    void fixedUpdate(GameWorld& w, const PlayerInput& in, float dt);
    /// 2.92 (simulation 19): a step while the level's start is held (GameWorld::startHeld): she only
    /// appears (her materialisation goes on, then she waits as she appeared, standing: her pose at
    /// rest); nothing else of hers moves or counts down, so that she is the same when the clock
    /// starts, whether she appeared during the intro or after it was skipped.
    void heldStep(float dt);
    /// Display only (each image): the clip of its state, its frames advancing. Every player drawn needs
    /// it, a team's other players included (GameWorld::update).
    void update(GameWorld& w, float dt);
    void render(RenderContext& ctx) const;
    /// The dash afterimages alive (display only): each fades in kAfterimageLife seconds of the game's
    /// time (fixedUpdate), never more than kMaxAfterimages of them.
    static constexpr float kAfterimageLife = 0.25f;
    static constexpr size_t kMaxAfterimages = 10;
    size_t afterimageCount() const { return afterimages_.size(); }

    // ----------------------------------------------------------- state
    PlayerState state() const { return state_; }
    const PlayerConfig& config() const { return cfg_; }
    /// Nova's own, whatever form she is in (Outremonde, étape 3).
    const PlayerConfig& baseConfig() const { return baseCfg_; }
    bool grounded() const { return grounded_; }
    uint32_t groundCollider() const { return groundId_; }
    bool dead() const { return state_ == PlayerState::Dead; }
    bool alive() const { return state_ != PlayerState::Dead && state_ != PlayerState::Hidden; }
    bool invulnerable() const;
    Vec2 center() const { return box.center(); }
    Vec2 feet() const { return box.bottomCenter(); }
    Vec2 renderFeet(float alpha) const { return lerpv(prevBox.bottomCenter(), box.bottomCenter(), alpha); }

    // 2.181 (simulation 31): the gravity up in a « gravity_zone », the pull of a « mini_planet ». Both are marked by
    // their entity before her step. Her velocity is in her own frame (y toward her feet); her moves turn it into the
    // world's (upside down: y mirrored; around a planet: x along its ground, y toward its centre).
    void flipGravity() { flipMark_ = true; }
    bool gravityFlipped() const { return gdir_ < 0.0f; }
    /// In the field of the planet at `center` (`core`: its radius, px) this step; the nearest planet wins.
    void pullToward(Vec2 center, float core);
    bool orbiting() const { return orbiting_; }
    /// A velocity of the world's frame in hers (upside down: y mirrored), and back (the same mirror).
    Vec2 ownFrame(Vec2 v) const { return {v.x, v.y * gdir_}; }

    Rect box;
    Rect prevBox;
    Vec2 vel;
    float facing = 1.0f;
    float moveX = 0.0f;  // 2.176: the move asked this step (-1..1), for the push blocks
    int health = 5;
    float hurtCarry = 0.0f;  // titan 13: the fraction of a blow not taken yet (GameWorld::hurtScale)
    float energy = 100.0f;

    // -------------------------------------------------- damage / heal
    /// Returns true if the damage was taken.
    bool hurt(GameWorld& w, const DamageInfo& dmg);
    void kill(GameWorld& w);
    void heal(int amount) { health = std::min(maxHealth(), health + amount); }
    /// Hearts: configured maximum plus the heart containers collected in this level.
    int maxHealth() const { return cfg_.maxHealth + bonusHealth; }
    int bonusHealth = 0;
    void addEnergy(float amount) { energy = std::min(cfg_.maxEnergy, energy + amount); }
    bool spendEnergy(float amount);

    // --------------------------------------------------------- powers
    /// Keys of the powers (rule of the run, set before the start powers are granted):
    /// true since 2.24, each slot has its key (Action::PowerSlot1..8) and uses the power
    /// carried there; false for the replays recorded before, where each power had its own
    /// button (PowerDefinition::input) and two powers on the same button could not be
    /// carried together.
    void setKeysPerSlot(bool on);
    bool keysPerSlot() const { return keysPerSlot_; }
    /// Grants a power outright (start powers, scripted gifts, tests): the same power, or
    /// (keys per power) a power on the same exclusive input, is replaced; the slot limit is
    /// not checked.
    void grantPower(const PowerDefinition& def);
    /// Result of offering a power (tablet picked up).
    enum class Offer { Granted, AlreadyOwned, NeedsChoice };
    /// Grants the power if a slot is free and (keys per power) no carried power uses the
    /// same exclusive input; otherwise the player must choose (replace a power or leave the
    /// new one).
    Offer offerPower(const PowerDefinition& def);
    /// Index of the carried power the new one would have to replace because they share an
    /// exclusive input (-1 = none: any slot can be replaced; always -1 with keys per slot).
    int conflictingPower(const PowerDefinition& def) const;
    /// Replaces the power in `slot` by `def` and returns the id of the power removed.
    std::string replacePower(int slot, const PowerDefinition& def);
    /// Removes a carried power (tests, scripted levels). Returns false if not carried.
    bool removePower(const std::string& id);
    /// Powers the player can carry at once (0 = no limit), set by the level.
    void setPowerSlots(int slots) { powerSlots_ = std::max(0, slots); }
    int powerSlots() const { return powerSlots_; }
    void refreshPassivePowers();
    bool hasPower(const std::string& id) const;
    Power* power(const std::string& id);
    const std::vector<std::unique_ptr<Power>>& powers() const { return powers_; }
    void clearPowers() { powers_.clear(); }
    const std::set<std::string>& powersUsed() const { return powersUsed_; }

    // Used by powers
    void beginDash(const GameWorld& w, Vec2 dir, float speed, float duration);
    void endDash();
    bool dashing() const { return state_ == PlayerState::Dash; }
    Vec2 dashDirection() const { return dashDir_; }
    void restoreAirJumps() { airJumpsLeft_ = airJumpCount(); }
    /// Air jumps available after leaving the ground (double jump + upgrades).
    int airJumpCount() const { return cfg_.airJumps + extraAirJumps_; }
    int airJumpsLeft() const { return airJumpsLeft_; }
    /// Moves the box with the current velocity (used by powers that drive the movement).
    void physicsMove(GameWorld& w, float dt) { moveAndCollide(w, dt); }
    /// The power currently driving the movement (ground pound, grapple), if any.
    Power* movementPower() const;
    /// Glide (set every step by the glide power): capped fall speed and air speed.
    float glideFallSpeed = 0.0f;
    float glideAirSpeed = 0.0f;
    bool gliding() const { return glideFallSpeed > 0.0f; }
    /// Temporary slow (ice attacks, webs).
    void applySlow(float multiplier, float seconds);
    bool slowed() const { return slowTimer_ > 0.0f; }
    /// 2.236 (DamageInfo::stun): paralysed this long, her inputs ignored; never shortened by a weaker blow.
    void applyStun(float seconds);
    bool stunned() const { return stunTimer_ > 0.0f; }
    float stunLeft() const { return stunTimer_; }
    float slowLeft() const { return slowTimer_; }
    /// Simulation 57 (game/gameplay/Afflictions.h, DamageInfo::poison / burn): poisoned (a heart every kPoisonEvery s,
    /// never the last one; her healing vials heal half meanwhile) or burning (a heart every kBurnEvery s; water puts it
    /// out) this long; never shortened by a weaker blow. Simulation state, hashed while it lasts.
    void applyPoison(float seconds);
    void applyBurn(float seconds);
    bool poisoned() const { return poisonTimer_ > 0.0f; }
    bool burning() const { return burnTimer_ > 0.0f; }
    float poisonLeft() const { return poisonTimer_; }
    float burnLeft() const { return burnTimer_; }
    float poisonClock() const { return poisonClock_; }
    float burnClock() const { return burnClock_; }
    /// A healing vial of `hearts` (L'Outremonde's « soin »): poisoned, half of them, the half heart carried to the next
    /// vial taken while poisoned (vialCarry). The hearts healed.
    int vialHeal(int hearts);
    float vialCarry() const { return vialCarry_; }
    /// One heart lost to a poison or a burn (GameWorld::afflictPlayer calls it inside its statistics' scope): her hearts
    /// only (never a plate of armour, never the mount she rides). True when it killed her.
    bool afflictionBite(GameWorld& w, bool burn);
    /// 2.57, the Liche's « Maléfice »: for `seconds`, her jumps (from the ground, in the air, off a
    /// wall) reach only `heightRatio` of their height; the stronger curse and the longer time hold.
    void applyCurse(float heightRatio, float seconds);
    /// 2.109, « Voleur de pouvoir » (EnemyStealPower): one of her powers taken for `seconds` by the enemy `by` (its
    /// key does nothing, the HUD greys it with its time left); given back when the time is over or the thief dies.
    /// Simulation state (replays, the TAS): stepped in the fixed step, hashed while it lasts.
    void stealPower(const std::string& id, float seconds, uint32_t by);
    void returnStolenPower();
    bool powerStolen(const std::string& id) const { return stolenTimer_ > 0.0f && id == stolenPower_; }
    const std::string& stolenPower() const { return stolenPower_; }
    float stolenLeft() const { return stolenTimer_; }
    uint32_t stolenBy() const { return stolenBy_; }
    bool cursed() const { return curseTimer_ > 0.0f; }
    float curseTime() const { return curseTimer_; }
    float curseRatio() const { return curseTimer_ > 0.0f ? curseRatio_ : 1.0f; }
    void setShield(bool on) { shield_ = on; }
    bool shieldActive() const { return shield_; }
    void setCastPose(float seconds) { castTimer_ = seconds; }
    void teleportTo(Vec2 feet);
    void setInvulnerable(float seconds) { invulnTimer_ = std::max(invulnTimer_, seconds); }
    /// 2.90: out of reach of the enemies' blows only (not of the level's hazards) for `seconds`.
    void setBlowGuard(float seconds) { blowGuardTimer_ = std::max(blowGuardTimer_, seconds); }
    bool blowGuarded() const { return blowGuardTimer_ > 0.0f; }
    void setPhased(float seconds) { phasedTimer_ = seconds; }
    void launch(const GameWorld& w, Vec2 velocity, bool resetJumps);
    MoveOptions moveOptions() const;
    Vec2 aimDirection() const { return aim_; }
    /// 2.71: the attack under way (attacking()) and its direction (display, tests).
    bool attacking() const { return attackTimer_ > 0.0f; }
    SlashDirection slashDirection() const { return slashDir_; }
    /// The direction an attack started now would take (Up alone, Down alone in the air).
    SlashDirection slashDirectionFor(Vec2 aim, bool grounded) const;
    /// The area an attack in `dir` strikes, from the player's box now.
    Rect slashArea(SlashDirection dir) const;

    // ------------------------------------------------- environment (set by the world each step)
    bool onLadder = false;
    Rect ladderRect;
    bool inWater = false;
    /// L'Outremonde: the core of a light holds her Ombre this step (LightEntity sets it, stepFormes reads it).
    bool lit = false;
    float waterTop = 0.0f;  // 2.168: the surface of the water she is in (inWater), for a swimming creature
    bool waterLeap = false;
    /// Simulation 54: the slope of that surface under her (dy/dx, > 0: going down to the right), for a mount that surfs.
    float waterSlope = 0.0f;
    /// Simulation 54 (CurrentEntity): the share of a current's push she takes: her mount's (EnemyMount::current), none
    /// during the tail stroke of one that surfs (it goes through a current or a jet); 1 on foot.
    float currentShare() const;  // lot E (2.236): that surface is the top of a bubble (no bank there): Jump at it leaps out
    /// Simulation 50 (game/player/LavaSuit.h): she wears the lava suit (kept by the world for the whole run), and she is in a
    /// pool of lava this step (set by the world, as inWater: she swims there while the reserve lasts).
    bool lavaSuit = false;
    bool inLava = false;
    float lavaReserve() const { return lavaReserve_; }
    void refillLavaReserve() { lavaReserve_ = kLavaReserve; }
    /// The suit swims in the lava now: worn, and some reserve left.
    /// 2.242 (L'Outremonde, « lanterne_braise »): under the lava her light reaches about 15 tiles instead of 5. Display only
    /// (never hashed, never read by the simulation).
    bool lanterneBraise = false;
    /// 2.244 (simulation 56, L'Outremonde's armours: set and counted down by outremonde::Partie, steps of 1/120 s): the
    /// Chaudronne's steam hides her (no creature but a guardian sees her: Enemy::sense), and while the Facette shines a
    /// creature's shot that touches her goes back at its shooter (EnemyShots::touch).
    int voile = 0, reflet = 0;
    /// L'Outremonde, « lanterne » (the Cartographe's, in the bag): her light reaches about 14 tiles all around, the dark
    /// of the Galeries de poussière pushed back. Display only (never hashed, never read by the simulation).
    bool lanterne = false;
    bool swimsInLava() const { return lavaSuit && lavaReserve_ > 0.0f; }
    /// Simulation 50: she rides a creature that floats on lava (EnemyMount::lava); onLava: it is on a lava pool this step
    /// (set by the world), lavaTop its surface under her, lavaSlope its slope there (dy/dx, > 0: going down to the right).
    bool ridesLava() const;
    bool onLava = false;
    float lavaTop = 0.0f;
    float lavaSlope = 0.0f;
    /// A lava geyser burnt her mount (kGeyserBurnGrace): the jets spare her while it runs.
    float geyserGrace = 0.0f;
    float speedMultiplier = 1.0f;
    float updraft = 0.0f;         // upward wind speed of the updraft zone the player is in
    float groundFriction = 1.0f;  // friction of the material under the feet (ice < 1)

    // ------------------------------------------------------- control
    bool controlEnabled = true;
    void setCinematicWalk(float speed) { cinematicWalk_ = speed; }
    void setHidden(bool hidden);
    /// 2.186: held in a pipe for this step (PipeEntity, before the players move): her feet at `feet`, no control,
    /// no physics, no harm; drawn cut at the pipe's mouth `clipY` (`hideBelow`: what is under that line is inside).
    void holdInPipe(Vec2 feet, float clipY, bool hideBelow);
    bool inPipe() const { return pipeHold_ > 0.0f; }
    /// La Mer de nuages (simulation 47, BlackHoleEntity): held in a black hole for this step as in a pipe (no control, no
    /// physics, no harm), drawn whole, turned by `turnDeg` and shrunk to `scale` about her middle (display only).
    void holdInVortex(Vec2 feet, float turnDeg, float scale);
    /// 2.186: Down held at her last step (read by the pipes: entering takes a new press).
    bool downHeld() const { return downHeld_; }
    void startRespawnAnimation();
    void startVictory();
    void forceAnimation(const std::string& clip, float seconds);
    bool respawning() const { return state_ == PlayerState::Respawn; }

    /// 2.79 (raids: the simulated players' lookahead, game/raid/nav/BodySim): the private state of the
    /// movement, read only. A light copy of the physics plays a few steps ahead from it; nothing here
    /// changes the player.
    struct Motion {
        PlayerState state = PlayerState::Idle;
        bool grounded = false, jumpCut = false, crouchBox = false;
        uint32_t groundId = 0;
        int airJumpsLeft = 0, extraAirJumps = 0, wallDir = 0;
        float coyote = 0.0f, jumpBuffer = 0.0f, wallJumpLock = 0.0f, slideTimer = 0.0f, dropThrough = 0.0f;
        float attackTimer = 0.0f, attackCooldown = 0.0f, invuln = 0.0f, hurtTimer = 0.0f, phased = 0.0f;
        float slowTimer = 0.0f, slowMultiplier = 1.0f, curseTimer = 0.0f, curseRatio = 1.0f, energyRegenTimer = 0.0f;
        float stunTimer = 0.0f;  // 2.236
        float poisonTimer = 0.0f, burnTimer = 0.0f;  // simulation 57 (no effect on her movement: copied for the records)
        Vec2 dashDir;
        float dashSpeed = 0.0f, dashTimer = 0.0f;
    };
    Motion motion() const;

    // ------------------------------------------------- mount (2.155, « Domptable »)
    bool mounted() const { return mount_.has_value(); }
    const Mount* mount() const { return mount_ ? &*mount_ : nullptr; }
    /// Onto `def` (a creature just tamed, or one left standing) at its feet, with what it has left. false: no room for
    /// the two of them there (she stays as she was).
    /// `quiet` (2.236, a visit of L'Outremonde that starts on its mount): no notice when there is no room.
    bool mountUp(GameWorld& w, std::shared_ptr<const EnemyDefinition> shared, float hp, float stamina, Vec2 feet, float facing,
                 bool quiet = false);
    /// Off it (Interact): it stays standing where she leaves it (GameWorld::parkedMounts). A flyer anywhere, a swimmer
    /// in the water or on the ground, the others on the ground. false: not here.
    bool dismount(GameWorld& w);
    /// Its health at 0 (`eject`: she is thrown up, out of reach for a while) or her death: it runs away for good.
    void loseMount(GameWorld& w, bool eject);
    /// The box of the two of them (her seated on it).
    Vec2 mountedSize(const EnemyDefinition& def, bool seated) const;
    /// What Interact would ride or tame now (simulation 24): a creature left standing (index in
    /// GameWorld::parkedMounts), else the nearest one weak enough to tame; neither: parked < 0 and no enemy.
    struct MountTarget {
        int parked = -1;
        Enemy* enemy = nullptr;
    };
    MountTarget findMountTarget(const GameWorld& w) const;
    /// Where her sprite stands (display): her feet, or her seat on the creature she rides.
    Vec2 spriteFeet(float alpha) const;

    // ------------------------------------------------- forms (L'Outremonde, étape 3: game/outremonde/Formes.cpp)
    const outremonde::FormeState& formes() const { return formes_; }
    outremonde::Forme forme() const { return formes_.current(); }
    /// The Ombre picks nothing up and opens no chest.
    bool canTake() const { return formes_.current() != outremonde::Forme::Ombre; }
    /// The Ombre going slowly: no creature sees her (Enemy::sense; a boss always does).
    bool unseen(const outremonde::Reglages& r) const {
        const float sneak = r[outremonde::Reglage::OmbreDiscrete];
        return formes_.current() == outremonde::Forme::Ombre && vel.lengthSq() <= sneak * sneak;
    }
    /// The forms she owns and the one she is in, at a visit's start (Nova when there is no room for it here).
    void setFormes(GameWorld& w, uint16_t owned, outremonde::Forme current);
    /// One more form owned (a guardian's gift).
    void grantForme(outremonde::Forme f);
    /// Into `f` where its box has room (on her feet, or a little to a side); false: no room, she stays as she is.
    /// `quiet`: no sound, puff nor event (a visit's start).
    bool takeForme(GameWorld& w, outremonde::Forme f, bool quiet = false);
    /// The sheets of the forms (display only); a form without one keeps the sheet she has.
    void setFormeSheets(const outremonde::FormeSheets& sheets);
    /// The change of form shown (display only); false: nothing to show, the usual sprite is drawn.
    bool renderMorph(RenderContext& ctx, Vec2 feet, bool flip) const;
    /// Foreuse: in soft earth at this step (SoftEarthEntity, before the players move).
    void markInEarth() { formes_.earthMark = true; }
    /// The wheel may open at this step (not in the saddle, nor during a blow, a dash, a pipe, a cinematic).
    bool formeWheelAllowed() const;
    /// Boule: rolling by herself at this step (in the saddle the creature moves its own way, in the water she swims).
    bool rolling() const { return formes_.current() == outremonde::Forme::Boule && !mount_ && !inWater && gdir_ > 0.0f; }
    /// Boule: a gutter takes her `s` px along it, at `v` px/s in its direction (om_gouttiere).
    void takeRail(const outremonde::Rail& r, float s, float v);
    /// … and still has her at this step (told by the gutter before the players move: one that is gone, or asleep with
    /// its zone, lets her go).
    void holdRail(const outremonde::Rail& r) { formes_.railMark = formes_.railMark || formes_.rail == &r; }
    /// … and she is let go of it, where she is (her death, another place, another form…).
    void leaveRail() {
        formes_.rail = nullptr;
        formes_.railKey = 0;
        formes_.railMark = false;
        formes_.railS = formes_.railV = 0.0f;
    }

    // ---------------------------------------------------- animation
    Animator anim;
    /// Suit (2.19 cosmetics): a recoloured copy of the animation set's sheet, same layout.
    /// Display only, never read by the simulation.
    const Texture* skin = nullptr;
    float hurtFlash() const { return hurtFlash_; }

private:
    /// The wheel of the forms from this step's inputs (`in` is the wheel's while it is open), then this form's limits.
    void stepFormes(GameWorld& w, PlayerInput& in, float dt);
    /// Foreuse in soft earth: carried in every direction, no gravity.
    void stepDig(GameWorld& w, const PlayerInput& in, float dt);
    /// Boule: its momentum on the ground and in the air, its bounce off a wall; on a gutter, carried along it.
    void stepRoll(GameWorld& w, const PlayerInput& in, float dt);
    /// Poisson under water: she swims where the stick points (Jump rises), weightless; the surface holds her unless
    /// Jump is held, and then she leaps out with her speed.
    void stepFish(GameWorld& w, const PlayerInput& in, float dt);
    /// Ressort out of the water: on the ground she stands, hops along with the stick, charges her leap while Jump is
    /// held and leaps when it is let go; in the air a wall she meets springs her off it.
    void stepRotor(GameWorld& w, const PlayerInput& in, float dt);
    void stepSpring(GameWorld& w, const PlayerInput& in, float dt);
    void stepRail(GameWorld& w, const PlayerInput& in, float dt);
    PlayerConfig baseCfg_;       // Nova's own (cfg_ is the current form's)
    AnimationSetPtr baseAnim_;
    outremonde::FormeSheets formeSheets_;
    outremonde::FormeState formes_;
    void stepMovement(GameWorld& w, const PlayerInput& in, float dt);
    void stepClimb(GameWorld& w, const PlayerInput& in, float dt);
    void stepSlide(GameWorld& w, const PlayerInput& in, float dt);
    /// Size of the crouching hitbox (same width, a bit more than half the height).
    Vec2 crouchSize() const;
    bool crouchBox_ = false;  // the hitbox is the crouching one
    void tryJump(GameWorld& w, const PlayerInput& in);
    /// Off the ground at `vy` (< 0): its sound, its puff, the « jump » event.
    void takeOff(GameWorld& w, float vy);
    /// Down + Jump on a one-way platform: through it; true: done (the jump used).
    bool dropThrough(GameWorld& w, const PlayerInput& in);
    /// After a step of movement: run, idle, jump, fall or swim, and the running dust.
    void settleMoveState(GameWorld& w, float dt);
    void handlePowers(GameWorld& w, const PlayerInput& in, float dt);
    /// Gives each carried power its key (slot key or own input), after any change.
    void assignPowerKeys();
    bool sharesExclusiveInput(const Power& owned, const PowerDefinition& def, const Power& created) const;
    void handleAttack(GameWorld& w, const PlayerInput& in, float dt);
    void handleInteract(GameWorld& w, const PlayerInput& in);
    /// 2.155: tame, ride or get off (Interact with nothing else to use); true: done.
    bool handleMountInteract(GameWorld& w);
    void handleMountAttacks(GameWorld& w, const PlayerInput& in);
    void mountAttack(GameWorld& w, size_t i);
    /// Its flight (flyer), its climb (climber), its swim (swimmer) and its endurance back at rest; after the gravity.
    void stepMountEffort(GameWorld& w, const PlayerInput& in, float dt);
    /// 2.168 (simulation 26): the whole step of a creature's movement, its own way (kMountFeelSimulation).
    void stepMountMove(GameWorld& w, const PlayerInput& in, float dt);
    /// 2.168 (simulation 26): its jump speed (px/s, its data against its kind's reference creature).
    float mountJumpSpeed() const;
    void renderMount(RenderContext& ctx, Vec2 feet) const;
    void updateMountAnimation(float dt);
    void moveAndCollide(GameWorld& w, float dt);
    void onLanded(GameWorld& w, float impactSpeed);
    void setHitbox(Vec2 size);
    /// A box of `size` on her feet (under her, or over her when the gravity is up).
    Rect sizedBox(Vec2 size) const;
    /// 2.181: a step around a mini-planet (her powers and attacks rest there), and out of its field.
    void stepOrbit(GameWorld& w, const PlayerInput& in, float dt);
    void leaveOrbit();
    float gdir_ = 1.0f;  // 1: the gravity pulls down; -1: up (gravity_zone)
    bool flipMark_ = false, orbitMark_ = false, orbiting_ = false;
    Vec2 orbitCenter_;
    float orbitCore_ = 0.0f, orbitDist_ = 0.0f;
    float orbitAngle_ = -1.5707964f;  // where she stands on it (radians, from its centre; display reads it too)
    /// kSlideInWallsSimulation: the hitbox just made wider than `before` moved off the solids it
    /// overlaps (by what it grew); false: no room for it (the box is left as it is).
    bool fitWiderHitbox(const GameWorld& w, const Rect& before);
    /// Out of a slide (or a climb) into another state: the standing hitbox; kSlideInWallsSimulation:
    /// only where there is room for it, else the low box is kept and stands up as soon as there is.
    void standUpFromSlide(const GameWorld& w);
    int wallDirection(const GameWorld& w) const;
    void chooseAnimation();
    void onAnimEvent(GameWorld& w, const std::string& e);

    PlayerConfig cfg_;
    PlayerState state_ = PlayerState::Idle;
    bool grounded_ = false;
    bool wasGrounded_ = false;
    uint32_t groundId_ = 0;
    float coyoteTimer_ = 0.0f;
    float jumpBufferTimer_ = 0.0f;
    bool jumpCutAvailable_ = false;
    int airJumpsLeft_ = 1;
    int extraAirJumps_ = 0;
    int powerSlots_ = 0;
    bool keysPerSlot_ = false;
    float slowTimer_ = 0.0f;
    float slowMultiplier_ = 1.0f;
    float stunTimer_ = 0.0f;  // 2.236
    float poisonTimer_ = 0.0f, poisonClock_ = 0.0f;  // simulation 57: what is left of a poison, the time since its last heart
    float burnTimer_ = 0.0f, burnClock_ = 0.0f;      // ... of a burn
    float vialCarry_ = 0.0f;                         // the half heart a poisoned vial owes the next one
    void stepAfflictions(GameWorld& w, float dt);
    void takeAfflictions(GameWorld& w, const DamageInfo& dmg);
    float lavaReserve_ = kLavaReserve;  // simulation 50: the lava suit's reserve (seconds)
    float curseTimer_ = 0.0f;  // 2.57: the Liche's « Maléfice »
    std::string stolenPower_;  // 2.109: a power taken by a thief (stealPower)
    float stolenTimer_ = 0.0f;
    uint32_t stolenBy_ = 0;
    float curseRatio_ = 1.0f;
    float curseSpeed() const;  // the factor of her jump speeds while cursed (sqrt of the height ratio)
    float wallJumpLockTimer_ = 0.0f;
    int wallDir_ = 0;
    float slideTimer_ = 0.0f;
    float dropThroughTimer_ = 0.0f;
    float invulnTimer_ = 0.0f;
    float blowGuardTimer_ = 0.0f;  // 2.90: setBlowGuard
    float hurtTimer_ = 0.0f;
    float hurtFlash_ = 0.0f;
    float deathTimer_ = 0.0f;
    float respawnTimer_ = 0.0f;
    float energyRegenTimer_ = 0.0f;
    float attackTimer_ = 0.0f;
    float attackCooldown_ = 0.0f;
    bool attackHitDone_ = false;
    uint32_t meleeTag_ = 0;  // 2.54, statistics only: the tag of the last swing (GameWorld::newAttackTag)
    bool attackAir_ = false;
    SlashDirection slashDir_ = SlashDirection::Forward;  // 2.71: chosen when the attack starts
    Vec2 slashAim_{1, 0};                                 // 2.71: the aim held when it started
    /// The clip of the attack under way: its direction when the sheet has it (2.71).
    const char* attackClip() const;
    float castTimer_ = 0.0f;
    float interactTimer_ = 0.0f;
    float landTimer_ = 0.0f;
    float doubleJumpAnimTimer_ = 0.0f;
    float forcedAnimTimer_ = 0.0f;
    std::string forcedAnim_;
    float cinematicWalk_ = 0.0f;
    bool heldStill_ = false;  // 2.92, display only: held at the level's start (heldStep), shown standing
    float phasedTimer_ = 0.0f;
    float vortexTurn_ = 0.0f, vortexScale_ = 1.0f;  // display only: her turn and her size in a black hole (holdInVortex)
    float pipeHold_ = 0.0f, pipeClipY_ = 0.0f;  // 2.186: in a pipe (holdInPipe)
    bool downHeld_ = false;
    bool pipeHideBelow_ = true;
    float runDustTimer_ = 0.0f;
    bool footstepAlt_ = false;
    bool shield_ = false;
    Vec2 aim_{1, 0};

    // Dash
    Vec2 dashDir_;
    float dashSpeed_ = 0.0f;
    float dashTimer_ = 0.0f;
    struct Afterimage {
        Vec2 feet;
        Rect src;
        bool flip;
        float life;
    };
    std::deque<Afterimage> afterimages_;
    float afterimageTimer_ = 0.0f;

    std::optional<Mount> mount_;  // 2.155
    std::vector<std::unique_ptr<Power>> powers_;
    std::set<std::string> powersUsed_;
    GameWorld* world_ = nullptr;  // for animation event callbacks
};

}  // namespace cosmic
