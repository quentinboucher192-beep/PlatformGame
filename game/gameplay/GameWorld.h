#pragma once

#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <unordered_set>
#include <vector>

#include "engine/camera/Camera.h"
#include "engine/core/Random.h"
#include "engine/input/InputManager.h"
#include "engine/physics/PhysicsWorld.h"
#include "engine/rendering/ParticleSystem.h"
#include "game/enemies/BossHazards.h"
#include "game/gameplay/ChallengeRules.h"
#include "game/gameplay/Clockwork.h"
#include "game/gameplay/Damage.h"
#include "game/gameplay/Entity.h"
#include "game/gameplay/LevelZones.h"
#include "game/gameplay/Projectile.h"
#include "game/gameplay/RunStats.h"
#include "game/gameplay/StartPos.h"
#include "game/gameplay/WorldListener.h"
#include "game/levels/Cinematic.h"
#include "game/levels/EventSystem.h"
#include "game/levels/LevelData.h"
#include "game/levels/LevelTimer.h"
#include "game/online/LevelFingerprint.h"
#include "game/player/Player.h"

namespace cosmic::outremonde {
class Partie;
}

namespace cosmic {

class AudioSystem;
class ResourceManager;
class ContentDatabase;
class Enemy;
class CombatZoneEntity;
class MovingPlatformEntity;
class CameraZoneEntity;
class LiquidEntity;
struct EnemyDefinition;

enum class WorldMode { Play, Editor, Arena };
enum class WorldState { Intro, Playing, Outro, Completed, Failed };

/// 2.92 (simulation 19): the first simulation where a level that opens on its intro waits for its
/// clock (GameWorld::startHeld): the level starts at the same step for everybody, the intro watched
/// or skipped. A replay recorded before plays with the rules of its time (GameWorld::simulationVersion).
constexpr int kHeldStartSimulation = 19;

/// 2.112 (simulation 22, docs/online/REPLAY_FORMAT.md): the first simulation where a level plays the same however soon or
/// late the players reach each of its parts. Every random choice is drawn from the stream of what makes it (an
/// enemy's own, Enemy::rng; seeded at its birth from the level's seed and its identity), never from one stream
/// shared by the whole level in the order of the steps; and each zone of the level (LevelZones: between two
/// checkpoints) waits, as placed, until a player comes near it, then runs on its own clock. A replay recorded
/// before plays with the rules of its time (one shared stream, everything running from the load).
constexpr int kZoneClockSimulation = 22;

/// Services the world uses (owned by the application / scene).
struct WorldServices {
    ResourceManager& res;
    AudioSystem& audio;
    const ContentDatabase& content;
    InputManager* input = nullptr;  // rumble
    float screenShake = 1.0f;
    float particleQuality = 1.0f;
};

/// Messages shown by the HUD (texts, hints, dialogues, boss titles).
struct WorldMessage {
    enum class Style { Hint, Title, Dialogue, Boss, Secret } style = Style::Hint;
    std::string speaker;
    std::string text;
    std::string subtitle;
    std::string detail;  // a power picked up: its characteristics (energy, damage, reach...)
    /// A power picked up: its id and the slot it went to; the HUD shows how to use it (the
    /// key of that slot, or the move / « passif » for a power that does not use it).
    std::string power;
    int powerSlot = -1;
    /// 2.84 (display only): the team member it is for (a power picked up, a power left): shown only on the
    /// computer of that player (GameWorld::viewers); -1: for everyone.
    int player = -1;
    /// 2.142.2 (display only): about something out of this computer's view when it was said (GameWorld::messageAt: a boss's
    /// phase out of the screen, an ambush elsewhere): never shown here. A team only; alone, always false.
    bool offView = false;
    float duration = 3.0f;
    float age = 0.0f;
};

/// The simulation of a level: player, enemies, entities, projectiles, physics, camera,
/// timer, events and cinematics. Also used by the level editor (render-only preview)
/// and by the enemy editor (test arena).
/// The level ceiling is this many pixels above the top of the level bounds (designed routes
/// may brush the top edge; nothing can go farther up).
constexpr float kCeilingMargin = 48.0f;

class GameWorld {
public:
    GameWorld(WorldServices services, WorldMode mode);
    ~GameWorld();
    GameWorld(const GameWorld&) = delete;
    GameWorld& operator=(const GameWorld&) = delete;

    bool load(const LevelData& level);
    void fixedUpdate(const PlayerInput& in, float dt);
    void update(float dt);

    /// Keys of the powers in this run (see Player::setKeysPerSlot): true for every run
    /// played since 2.24 (each power slot has its key, InputFrame bits PowerSlot1..8), false
    /// (the default, and the tests written before) for the replays recorded before, where
    /// each power had its own button. Set it before load(); set after load and before the
    /// first step, the start powers are granted again under the new rule if it changes them.
    void setKeysPerSlot(bool on);
    bool keysPerSlot() const { return keysPerSlot_; }
    /// 2.71: the rules of this run, as the version of the simulation that played it
    /// (kSimulationVersion, the default). A replay plays with the rules of the version that
    /// recorded it (ReplayData::simVersion; 0 for a replay recorded before 2.71, which did not
    /// say it): its strikes keep the rules of their time (Player::handleAttack). Changes no
    /// digest by itself.
    void setSimulationVersion(int version) { simVersion_ = version; }
    int simulationVersion() const { return simVersion_; }
    /// 2.92 (simulation 19, kHeldStartSimulation): a level that opens on its intro holds its start
    /// until its clock starts (the step where Nova can move: the intro over, watched to the end or
    /// skipped, and her materialisation done). Until then nothing of the run moves — events, the
    /// scenery's objects, enemies, dangers, shots, the simulation's time() — and the players only
    /// appear (Player::heldStep); the intro, the camera and what is only shown go on. Before, the
    /// level went on during the intro and the materialisation after a skip: it was not in the same
    /// state when Nova could move, whether the intro was watched or skipped. Never after the start
    /// (a death's respawn is not held); a replay recorded before plays with the rules of its time.
    bool startHeld() const { return startHeld_ && simVersion_ >= kHeldStartSimulation; }
    /// Titan 20 / Horloger 4 (game/raid/EntryFilms.h): a step of a raid's zone held for its gigaboss's entry film, in
    /// place of its step: nothing of the level moves (no event, enemy, danger, shot, nor the simulation's time()), the
    /// players only appear (Player::heldStep) and the frames are not read; the time shown goes on. The raid's run
    /// decides when (the same steps on every computer of the instance).
    void raidHoldStep(float dt);

    // ------------------------------------------------------------ access
    const LevelData& level() const { return level_; }
    /// 2.235: the settings of Nova's forms this visit plays with (its level's metadata.outremonde.reglagesFormes, read
    /// by load(); every value at its origin elsewhere: outremonde/FormesReglages.h).
    const outremonde::Reglages& formesReglages() const { return formesReglages_; }
    WorldMode mode() const { return mode_; }
    WorldState state() const { return state_; }
    /// The current player: player 1 outside any context; in a team (2.62, docs/COOP.md), the
    /// player being simulated during its step, the target of an enemy during that enemy's step,
    /// each player in turn inside forEachPlayer(). Alone, always the only player.
    Player& player() { return *cur_; }
    const Player& player() const { return *cur_; }
    PhysicsWorld& physics() { return physics_; }
    const PhysicsWorld& physics() const { return physics_; }
    Camera& camera() { return camera_; }
    ParticleSystem& particles() { return particles_; }
    LevelTimer& timer() { return timer_; }
    const LevelTimer& timer() const { return timer_; }
    RunStats& stats() { return stats_; }
    const RunStats& stats() const { return stats_; }
    EventSystem& events() { return events_; }
    CinematicPlayer& cinematic() { return cinematic_; }
    const CinematicPlayer& cinematic() const { return cinematic_; }
    ResourceManager& resources() { return services_.res; }
    AudioSystem& audio() { return services_.audio; }
    const ContentDatabase& content() const { return services_.content; }
    /// The definition an enemy has in this level (2.45): a campaign level bound to an enemy
    /// revision published online plays that revision, any other level the game's own.
    const EnemyDefinition* enemyDefinition(const std::string& id) const;
    /// The simulation's time (read by the run: the bobbing of the pickups, hashed in the digests):
    /// every step since the load but a held start (2.92, startHeld).
    float time() const { return time_; }
    /// The time shown (display only: the scenery's animations, liquids, lights): every step since the
    /// load, a held start included, so that the intro shows a living level. The same as time() but
    /// during a held start (2.92) and in a world whose rules are older.
    float shownTime() const { return shownTime_; }
    /// Gameplay randomness (attack choices, aims, drops...), only from fixedUpdate: with the same seed and the
    /// same inputs, a run plays out identically (replays, speedruns). 2.112 (simulation 22, kZoneClockSimulation):
    /// each choice is drawn from the stream of what makes it (`own`: an enemy's, Enemy::rng), so that what one
    /// thing draws never depends on when the players reached it nor on what anything else drew. There is no
    /// stream of the whole level any more: with the rules of 21 and before (a replay of before), every choice
    /// came from one stream shared in the order of the steps, given here in place of `own`.
    Random& gameplayStream(Random& own) { return ownStreams() ? own : sharedRng_; }
    /// The rules of 22 and after: own streams (gameplayStream) and zone clocks (zones).
    bool ownStreams() const { return simVersion_ >= kZoneClockSimulation; }
    /// Cosmetic randomness (sound pitch, particles): never affects the simulation.
    Random& fxRng() { return fxRng_; }
    /// Seeds the gameplay randomness (call before the first step): the level's seed, from which every stream
    /// is seeded with the identity of its owner (the enemies already there are seeded again).
    void seedGameplay(uint64_t seed);
    uint64_t gameplaySeed() const { return seed_; }

    // ------------------------------------------- 2.112 (simulation 22): the zones of the level
    /// The zones of the level and their clocks (LevelZones): what runs on its own time waits, as placed, until a
    /// player comes near its zone. Built at the load whatever the rules; only read with the rules of 22.
    const LevelZones& zones() const { return zones_; }
    /// Whether what belongs to `zone` runs now: always with the rules of 21 and before, or without a zone (-1).
    bool zoneAwake(int zone) const { return !ownStreams() || zones_.awake(zone); }
    /// Wakes a zone now (a boss fight starting in it; tests). Nothing with the rules of 21 and before.
    void wakeZone(int zone) {
        if (ownStreams()) zones_.wake(zone, time_);
    }
    /// Who brings an enemy into the world (its step, its death): the enemies it spawns take their streams from
    /// its own (Enemy::nextChildKey). The current one for the scope (restored after).
    class SpawnerScope {
    public:
        SpawnerScope(GameWorld& w, Enemy* e) : w_(w), prev_(w.spawner_) { w.spawner_ = e; }
        ~SpawnerScope() { w_.spawner_ = prev_; }
        SpawnerScope(const SpawnerScope&) = delete;
        SpawnerScope& operator=(const SpawnerScope&) = delete;

    private:
        GameWorld& w_;
        Enemy* prev_;
    };
    /// A training run (boss statistics → Entraînement), or a challenge run: nothing it does
    /// counts. Every recorder checks it (boss statistics, achievement counters, records,
    /// progression, creatures met). The simulation reads it once: a boss training ends at the
    /// player's first fall (its end screen), the player does not come back (2.41: nobody walks
    /// back into the arena behind that screen). Training runs are never recorded.
    void setTraining(bool on) { training_ = on; }
    /// 2.48: a hardcore (EXTRÊME) level played as a practice run: after a fall, Nova comes back
    /// where she last stood on solid ground, invulnerable for a moment, the level as it was
    /// (bosses keep their wounds). A training run: never a record, never ranked.
    void setPracticeRespawn(bool on) {
        practiceRespawn_ = on;
        if (on) training_ = true;
    }
    bool practiceRespawn() const { return practiceRespawn_; }
    /// 2.51: « Invincible » (administrators, training runs only): Nova takes no damage, and a fall
    /// into the void brings her back on her last solid ground. Never in a challenge run nor in a
    /// run that counts: a training run is never recorded nor ranked.
    void setInvincible(bool on) { invincible_ = on; }
    bool invincible() const { return invincible_ && training_ && !challenge_.has_value(); }
    /// 2.75: whether the current player is invincible: in a raid (an administrator's test) only seat 0,
    /// the administrator — the simulated players fall, go down and are revived like real players.
    /// 2.80: the seats invincible in a raid's test (bit = seat; 1, the administrator, unless told
    /// otherwise): a player the administrator invited and ticked « Invincible » (docs/RAIDS.md « Tester avec des joueurs invités »).
    bool invinciblePlayer() const { return invincible() && (!raidMode_ || ((invincibleSeats_ >> (curIndex_ & 31)) & 1u)); }
    /// Titan 13: the damage the players take here scaled (a raid's difficulty in the arena of a Gigaboss or of the
    /// Heart: 0.6 to 1.5); 1: as the level says. Each player carries the fractions from one blow to the next.
    void setHurtScale(float s) { hurtScale_ = s; }
    float hurtScale() const { return hurtScale_; }
    void setInvincibleSeats(uint32_t seats) { invincibleSeats_ = seats; }
    uint32_t invincibleSeats() const { return invincibleSeats_; }
    /// Puts an invincible Nova back on her last solid ground (instead of a fall); false when not invincible.
    bool rescueInvincible();
    /// 2.64, the tutorial (LevelData::tutorial): a fall never kills; Nova comes back at once on
    /// the last solid ground she stood on (never a moving platform nor a bubble), a moment
    /// invulnerable.
    void rescueGently();
    /// 2.64: an explanation card of the tutorial asked by the level (event action « tutorial »),
    /// each card once. The scene playing the level takes it after the step and stops the
    /// simulation while the card is open (display only: nothing of the run reads it back).
    void requestTutorialCard(const std::string& card);
    std::optional<std::string> takeTutorialCard();
    bool tutorialCardPending() const { return !tutorialCards_.empty(); }
    /// L'Outremonde, grand monde step 5: a couture pipe took Nova in — the scene opens the file `fichier` (an id of the
    /// world's index) with her coming out of its pipe `vers`. Asked once per trip; the scene takes it after the step.
    struct Couture {
        std::string fichier, vers;
    };
    void requestCouture(Couture c) { couture_ = std::move(c); }
    std::optional<Couture> takeCouture() { return std::exchange(couture_, std::nullopt); }
    /// The cards already asked for (shown or waiting), in their order.
    const std::vector<std::string>& tutorialCardsAsked() const { return tutorialAsked_; }
    bool training() const { return training_ || challenge_.has_value(); }
    /// 2.172: the level's relics found in earlier runs (display only: drawn see-through, the HUD's slots).
    void setKnownRelics(const std::vector<std::string>& ids);
    bool relicKnown(const std::string& id) const { return knownRelics_.count(id) > 0; }
    /// 2.172: the level's relics, left to right (the HUD's slots).
    std::vector<std::string> relicOrder() const;
    /// A daily challenge (2.32, simulation 11): its rules apply now (call it right after
    /// load(), before the first step: hearts, slots, imposed powers) and for the rest of the
    /// run (heart containers give nothing; stations off; checkpoints off, a death going back
    /// to the start with the challenge's start state). The run then counts for nothing else
    /// (training()). A world without a challenge plays exactly as before.
    void setChallenge(const ChallengeRules& rules);
    const ChallengeRules* challenge() const { return challenge_ ? &*challenge_ : nullptr; }
    /// The state of the gameplay randomness (the digests): the shared stream of the rules of 21 and before;
    /// from 22, the streams of every enemy (in the world's order) folded together.
    uint64_t gameplayRngState() const;

    std::vector<std::unique_ptr<LevelEntity>>& entities() { return entities_; }
    const std::vector<std::unique_ptr<LevelEntity>>& entities() const { return entities_; }
    /// The moving platforms and the camera zones among the entities, in the entities' order (grand monde, step 1:
    /// what carries the bodies and what frames the camera read these, no longer every entity of the world at
    /// every step). Kept with the list: rebuilt when an entity is added or removed.
    const std::vector<MovingPlatformEntity*>& movingPlatforms() const { return kinds().platforms; }
    const std::vector<CameraZoneEntity*>& cameraZones() const { return kinds().cameraZones; }
    /// The push blocks and the carry crates, in the entities' order: what can hold a pressure plate down (each plate
    /// read every entity of the world at every step: 69 % of the step of a world of 240 rooms with their mechanisms).
    const std::vector<LevelEntity*>& weights() const { return kinds().weights; }
    const std::vector<LiquidEntity*>& liquids() const { return kinds().liquids; }  // 2.230: a crate floats
    LevelEntity* entity(const std::string& id);
    std::vector<std::unique_ptr<Enemy>>& enemies() { return enemies_; }
    const std::vector<std::unique_ptr<Enemy>>& enemies() const { return enemies_; }
    /// 2.155, « Domptable »: the creatures left standing by their riders (Player::dismount), for the rest of the level.
    std::vector<ParkedMount>& parkedMounts() { return parked_; }
    const std::vector<ParkedMount>& parkedMounts() const { return parked_; }
    std::vector<Projectile>& projectiles() { return projectiles_; }
    const std::vector<Projectile>& projectiles() const { return projectiles_; }
    std::vector<WorldMessage>& messages() { return messages_; }
    /// 2.84 (display only, never part of the simulation): the team members played on this computer (bit i: member
    /// i), set by the scene; a message or a celebration meant for one player is shown only where that player plays.
    /// All bits (the default): everything is shown (alone, the editor, a test).
    uint64_t viewers = ~0ull;
    bool viewing(int member) const { return member < 0 || member >= 64 || ((viewers >> member) & 1ull) != 0; }
    bool shownHere(const WorldMessage& m) const { return viewing(m.player) && !m.offView; }
    /// 2.142.2 (display only, never part of the simulation; docs/COOP.md « Ce qui concerne votre écran »): whether what
    /// happens at `area` concerns this computer's screen. Alone: always (as before). A team (a raid, a co-op): only when it is
    /// in the last view drawn here (kSeenMargin around it). Its notices (a boss's phase, its sound, its flash) follow it.
    bool seenHere(const Rect& area) const;
    static constexpr float kSeenMargin = 48.0f;
    /// 2.142.2 (display only): whether `p` is a player of this computer (or the one its camera follows): what happens to
    /// them (the red flash of a blow) shows here. Alone: always.
    bool seenBy(const Player& p) const;
    /// Lasting effects of the guardians' attacks (2.19): pulls, frozen ground, lava tide,
    /// walls of thorns. Part of the simulation; cleared when the player respawns.
    BossHazards& hazards() { return hazards_; }
    const BossHazards& hazards() const { return hazards_; }
    /// Horlogerie (simulation 23, game/gameplay/Clockwork.h): the time of each thing, the bodies the clockwork carries,
    /// the echoes of Nova. Inactive (untouched) in a level without any clockwork object.
    Clockwork& clockwork() { return clockwork_; }
    const Clockwork& clockwork() const { return clockwork_; }


    // ----------------------------------------------- 2.62: cooperation (docs/COOP.md)
    /// 2.65: 8 players at most (a raid instance, docs/RAIDS.md); the cooperation of the EXTRÊME
    /// levels stays at 2 or 3 (its lobbies), with the same rules and digests as before.
    static constexpr int kMaxTeam = 8;
    static constexpr int kTeamRevives = 2;            // per team and per attempt
    static constexpr float kReviveSeconds = 2.0f;     // an ally stays this long near the soul
    static constexpr float kReviveReachX = 40.0f;     // « near »: feet within these distances
    static constexpr float kReviveReachY = 48.0f;
    static constexpr int kStandbyLimitTicks = 60 * 120;  // 60 s of standby: the player is gone
    static constexpr float kOffFrameSeconds = 3.0f;   // out of the team's frame this long: back
    /// The team's frame (simulation rule): the widest view of the camera, minus margins.
    static constexpr float kFrameWidth = Camera::kViewWidth / Camera::kMinFitZoom - 64.0f;
    static constexpr float kFrameHeight = Camera::kViewHeight / Camera::kMinFitZoom - 96.0f;
    /// Vacant (2.65, raids only): a seat nobody holds (yet, or again after 60 s of absence): not in
    /// play, invisible, ignored. A player who takes it joins at the zone's place (fresh vitals).
    /// Aside (rules of cooperation 5, raids included): a power tablet waits for this player's choice
    /// (TeamMember::offer): frozen where they stand, visible, intangible and invulnerable, ignored by the
    /// enemies; the world goes on for the others; back in play as soon as their frame brings the choice.
    enum class Presence : uint8_t { Playing, Down, Standby, Gone, Vacant, Aside };
    struct PowerOffer {
        std::string tabletId;  // entity offering the power
        std::string powerId;
        int conflictSlot = -1;  // >= 0: only this power can be replaced (same input)
        int player = 0;         // 2.62: the player of the team it is offered to
    };
    struct TeamMember {
        Player* player = nullptr;
        Presence presence = Presence::Playing;
        bool absent = false;       // its inputs carry InputFrame::Standby (the relay's decision)
        bool standbyInput = false; // this step's flag (fixedUpdateTeam)
        bool vacantInput = false;  // 2.65 (raids): this step's InputFrame::Vacant flag
        int standbyTicks = 0;      // steps of the current absence
        Vec2 soul;                 // Down: where its soul waits (feet)
        float revive = 0.0f;       // Down: seconds an ally has stayed near the soul
        float offFrame = 0.0f;     // Playing: seconds out of the team's frame
        bool inFrame = true;       // part of the group the frame keeps (the camera frames it)
        bool fell = false;         // its last fall was into the void (the soul goes to safe ground)
        int reviver = -1;          // 2.77: the ally reviving it this step (« Interagir » held near its soul)
        Vec2 safeFeet;             // where it last stood on solid ground (not on an ally)
        bool hasSafeFeet = false;
        LevelEntity* interactable = nullptr;
        uint32_t body = 0;         // collider of its body (ColliderTag::Teammate)
        int revived = 0, regrouped = 0, returned = 0;  // counters (replays, statistics)
        std::optional<PowerOffer> offer;  // Aside: the tablet waiting for its choice (rules of cooperation 5)
    };
    /// Players of this world (1 to 3), before load(). 1, the default, is the solo game: it
    /// plays exactly as before (same digests).
    void setTeamSize(int n);
    int teamSize() const { return team_.empty() ? 1 : static_cast<int>(team_.size()); }
    bool coop() const { return team_.size() > 1; }
    Player& playerAt(int i) { return team_.empty() ? player_ : *team_[static_cast<size_t>(i)].player; }
    const Player& playerAt(int i) const { return team_.empty() ? player_ : *team_[static_cast<size_t>(i)].player; }
    /// The team state of player `i` (a team only).
    const TeamMember& member(int i) const { return team_[static_cast<size_t>(i)]; }
    /// Index of the current player (see player()).
    int currentPlayer() const { return curIndex_; }
    int revivesLeft() const { return revivesLeft_; }
    int revivesUsed() const { return kTeamRevives - revivesLeft_; }
    /// 2.75 (raids): a player down comes back as many times as a teammate revives them (no limit:
    /// revivesLeft() stays as it was, the revivals are counted per player, TeamMember::revived).
    bool revivesUnlimited() const { return raidMode_; }
    /// Whether a soul can be revived now (a raid: always; a team: while revivals are left).
    bool canRevive() const { return raidMode_ || revivesLeft_ > 0; }
    /// Revivals done in this world (every player's).
    int revivalsDone() const {
        int n = 0;
        for (const TeamMember& m : team_) n += m.revived;
        return n;
    }
    /// 2.75: the rules of cooperation a team plays with (kCoopSimulationVersion; a team replay: the
    /// version it recorded, ReplayData::coopVersion). From 2 the players pass through each other (no
    /// body, nobody stands on an ally's head); 1 (the replays of 2.62 to 2.74): solid for each other.
    /// A raid world always lets its players pass through each other. 5: a revival gives back every heart (1 to 4: half,
    /// rounded up) and a tablet sets only its player aside (offersSetAside; 1 to 4: the whole world waits).
    void setCoopVersion(int version) { coopVersion_ = version; }
    int coopVersion() const { return coopVersion_; }
    bool solidTeammates() const { return !raidMode_ && coopVersion_ < 2; }
    /// 2.80 (rules of cooperation 4, docs/COOP.md « Passages qui se ferment »): a passage that closes
    /// behind the players (an arena's doors, a door, a gate or a laser an event closes) waits, open,
    /// for the whole team: a team or a raid zone from rules 4; never alone (the solo game is unchanged).
    bool passagesWait() const { return !team_.empty() && coopVersion_ >= 4; }
    /// A player a passage waits for: its number, how far from the passage (pixels), down (its soul).
    struct Straggler {
        int player = 0;
        float distance = 0.0f;
        bool down = false;
    };
    /// Whether every player of the team still there is through `passage`: on the side of `inner` (its
    /// inner side) or, without one, all on the same side. A player in play counts by its body (in the
    /// passage: not through), a player down by its soul while a revival can still raise them; a player
    /// in standby (disconnected), gone or elsewhere (a raid's other zones) does not count. `behind`: the
    /// players it waits for (nearest first). Alone: always true.
    bool teamThrough(const Rect& passage, const Vec2* inner, std::vector<Straggler>* behind = nullptr) const;
    /// A player was gone for good (60 s of standby): the attempt is ranked « incomplète ».
    bool teamIncomplete() const;
    /// Players in play (not down, in standby or gone), in order; each one is the current
    /// player during `f`. Alone: the only player, whatever its state (as the code was).
    template <class F>
    void forEachPlayer(F&& f) {
        if (team_.empty()) {
            f(player_);
            return;
        }
        Player* saved = cur_;
        const int savedIndex = curIndex_;
        for (size_t i = 0; i < team_.size(); ++i) {
            if (team_[i].presence != Presence::Playing) continue;
            cur_ = team_[i].player;
            curIndex_ = static_cast<int>(i);
            f(*team_[i].player);
        }
        cur_ = saved;
        curIndex_ = savedIndex;
    }
    /// Every player of the team but the gone ones (hidden ones too), each the current one
    /// during `f` (cinematics, scripted gifts). Alone: the only player.
    template <class F>
    void forEachTeammate(F&& f) {
        if (team_.empty()) {
            f(player_);
            return;
        }
        Player* saved = cur_;
        const int savedIndex = curIndex_;
        for (size_t i = 0; i < team_.size(); ++i) {
            if (team_[i].presence == Presence::Gone || team_[i].presence == Presence::Vacant) continue;
            cur_ = team_[i].player;
            curIndex_ = static_cast<int>(i);
            f(*team_[i].player);
        }
        cur_ = saved;
        curIndex_ = savedIndex;
    }
    /// The player an enemy at `from` aims at: the nearest in play (alive, then materialising,
    /// then falling), ties to the lowest number. Alone: the only player. In a world of floors
    /// (setFloors), the nearest of the floor of `from` first, else the nearest as before.
    Player& nearestPlayer(Vec2 from) { return playerAt(targetIndex(from)); }
    int targetIndex(Vec2 from) const;

    // ------------------------------------------- raid « L'Horloger »: the focus by floor (docs/HORLOGER.md §17)
    /// A world of floors (the 5 × 5 grid of the Horloger's worlds, metadata.raid.grid, set by raid::RaidRun before the first
    /// step): `limits[k]` is the height (world y) under which — at or above which on screen — a point is on floor k + 1 or
    /// higher (the bottom of the slab of floor k + 1: the slab belongs to the floor it carries). Empty: a world without floors,
    /// where nothing of this applies (solo, cooperation, Asterion, the guardians' arenas: their digests unchanged). There:
    /// * an enemy aims only at a player of its floor (aimIndex); nobody there, it aims at nobody (enemyBlind) and keeps its post
    ///   or its round;
    /// * an enemy hurts only a player of its floor (its blows, its shots, its hazards: FloorScope, damagePlayer);
    /// * an enemy shot dies when it leaves the floor it was fired on (at its floor or its ceiling; in the well and the lifts'
    ///   shafts, where nothing stops it, as it crosses the height of a slab) and steers only toward a player of that floor.
    /// The floor of a body is that of its centre, the well and the lifts included (by its height).
    void setFloors(std::vector<float> limits) { floorLimits_ = std::move(limits); }
    bool floored() const { return !floorLimits_.empty(); }
    const std::vector<float>& floorLimits() const { return floorLimits_; }
    /// The floor (0 = the first) of a point; -1 in a world without floors.
    int floorAt(Vec2 at) const {
        if (floorLimits_.empty()) return -1;
        int f = 0;
        for (float lim : floorLimits_) f += at.y <= lim ? 1 : 0;
        return f;
    }
    /// The player an enemy at `from` may aim at: without floors, targetIndex; with floors, the nearest of its floor, -1 when
    /// nobody of its floor is in play.
    int aimIndex(Vec2 from) const;
    /// The player an enemy shot steers toward (a homing shot): the nearest (without floors), else the nearest of the floor it
    /// was fired on; null when none.
    Player* shotAim(const Projectile& p);
    /// During an enemy's step: nobody of its floor to aim at (it sees nobody: Enemy::sense).
    bool enemyBlind() const { return enemyBlind_; }
    /// The floor whose players what hurts now may reach (an enemy's step, its shot, its hazard); -1 any.
    class FloorScope {
    public:
        FloorScope(GameWorld& w, int floor) : w_(w), prev_(w.hurtFloor_) { w.hurtFloor_ = floor; }
        ~FloorScope() { w_.hurtFloor_ = prev_; }
        FloorScope(const FloorScope&) = delete;
        FloorScope& operator=(const FloorScope&) = delete;

    private:
        GameWorld& w_;
        int prev_;
    };
    /// The floor of the enemy `uid` (-1: no floors, or no such enemy).
    int enemyFloor(uint32_t uid) const;

    // ------------------------------------------- raid « L'Horloger »: no endless foes (docs/HORLOGER.md §17)
    /// A world whose foes are finite (raid::RaidRun, every zone of the Horloger): an enemy killed never comes back — a time loop
    /// (H11) puts the living back in their place, never the dead; an ambush's wave never brings back one of its enemies slain
    /// before (a zone left and found again); an action « spawn » never raises a slain one; a summoner calls at most
    /// `maxSummoned` creatures in its whole life (not only at once). False everywhere else (nothing changes there).
    void setFiniteFoes(bool on) { finiteFoes_ = on; }
    bool finiteFoes() const { return finiteFoes_; }
    /// Whether a player in play satisfies `touches` (alone: the only player, as the code always
    /// tested it, alive or not).
    template <class Pred>
    bool anyPlayerWhere(Pred&& touches) {
        bool any = false;
        forEachPlayer([&](Player& p) {
            if (!any && touches(p)) any = true;
        });
        return any;
    }
    /// Hurts every player in play that `touches` (each the current player during its blow): an
    /// enemy's blow reaches every player it touches, not only its target. True if one was hurt.
    /// Alone: the test, then the blow, as before.
    template <class Pred>
    bool hurtPlayersWhere(Pred&& touches, const DamageInfo& d) {
        bool hurt = false;
        forEachPlayer([&](Player& p) {
            if (touches(p) && damagePlayer(d)) hurt = true;
        });
        return hurt;
    }
    bool playerIn(const Rect& area) {
        return anyPlayerWhere([&](const Player& p) { return area.intersects(p.box); });
    }
    bool hurtPlayersIn(const Rect& area, const DamageInfo& d) {
        return hurtPlayersWhere([&](const Player& p) { return area.intersects(p.box); }, d);
    }
    /// The current player for a scope (restored after).
    class PlayerScope {
    public:
        PlayerScope(GameWorld& w, int index) : w_(w), prev_(w.cur_), prevIndex_(w.curIndex_) {
            w.cur_ = &w.playerAt(index);
            w.curIndex_ = index;
        }
        ~PlayerScope() {
            w_.cur_ = prev_;
            w_.curIndex_ = prevIndex_;
        }
        PlayerScope(const PlayerScope&) = delete;
        PlayerScope& operator=(const PlayerScope&) = delete;

    private:
        GameWorld& w_;
        Player* prev_;
        int prevIndex_;
    };
    /// One step of a team: an input and a standby flag (InputFrame::Standby) per player; 2.65,
    /// raids: a vacant flag (InputFrame::Vacant) per player, or none.
    void fixedUpdateTeam(const PlayerInput* inputs, const bool* standby, int n, float dt, const bool* vacant = nullptr);

    // ----------------------------------------------- 2.65: raid instances (docs/RAIDS.md)
    /// A raid world (before load(), with setTeamSize): seats may be vacant (joined late, or
    /// freed after 60 s of absence), every player keeps their own camera (no team frame: no
    /// regrouping), and a team all down fails the zone (the raid run brings it back).
    void setRaidMode(bool on) { raidMode_ = on; }
    bool raidMode() const { return raidMode_; }
    /// 2.78 (raids): the players of the instance may be in several zones (one world each): the run
    /// judges the group's fall across them (raid::RaidRun), so this world never fails on its own when
    /// nobody is left in play in it (its players down wait there for an ally from another zone).
    void setRaidGroupRule(bool on) { raidGroupRule_ = on; }
    bool raidGroupRule() const { return raidGroupRule_; }
    /// 2.142 (an administrator's test only, raid::RaidRun::Test; never a real raid): a player back from standby (their
    /// link lost, then back) comes back where they stopped, never near an ally (docs/RAIDS.md « Tester avec des joueurs
    /// invités »). Its use is in the relay's frames (standby, then played): the same on every computer of the test.
    void setReturnInPlace(bool on) { returnInPlace_ = on; }
    bool returnInPlace() const { return returnInPlace_; }
    /// Display only: the player the camera follows (this computer's player: a raid; 2.131, a team online or on the
    /// local network), framed as a player alone is (the level's zoom, the look-ahead, the boss arenas); its soul while
    /// it is down. -1 (one PC): the camera frames the team. Nothing of it is read by the simulation.
    void setCameraFollow(int index) { cameraFollow_ = index; }
    int cameraFollow() const { return cameraFollow_; }
    /// What a player carries from a zone to the next (vitals, powers, presence).
    struct MemberCarry {
        int health = 0;
        float energy = 0.0f;
        std::vector<std::string> powers;
        Presence presence = Presence::Playing;
        bool absent = false;
        int standbyTicks = 0;
    };
    MemberCarry carryOf(int i) const;
    /// Gives back a player's carry after load(), at `feet` (a free spot near it).
    void restoreMember(int i, const MemberCarry& c, Vec2 feet);
    /// Where a player of the team may appear near `feet` (never in a wall nor in an ally).
    Vec2 freeSpot(Vec2 feet, int self) const;

    // --------------------------------------------------------- spawning
    Enemy* spawnEnemy(const EnemyDefinition& def, Vec2 feet, bool faceLeft, const std::string& objectId = {},
                      float patrol = 96.0f);
    Enemy* spawnEnemy(const std::string& defId, Vec2 feet, bool faceLeft, const std::string& objectId = {},
                      float patrol = 96.0f);
    void spawnProjectile(const Projectile& p);
    /// Enemy by unique id, including the ones spawned during this step (not yet in enemies()).
    Enemy* findEnemy(uint32_t uid) const;
    /// 2.240 (simulation 51, a boss that divides): its brood still alive (those it summoned, those spawned during this step
    /// included); `hp` (if given): their health plus what their own division would give (count x its health, down the line).
    int broodAlive(uint32_t summoner, float* hp = nullptr) const;
    /// A pickup thrown out at `pos` (an enemy's drop), its throw drawn from `stream` (the enemy's own).
    void spawnDrop(const std::string& type, Vec2 pos, Random& stream);

    // ------------------------------------------------------------ combat
    /// Damages enemies overlapping `area`; returns how many were hit.
    int damageEnemies(const Rect& area, const DamageInfo& dmg, const void* source = nullptr);
    /// Lets power-sensitive entities react (gates, receptors).
    /// `tag`: the attack it comes from when it is not the one in scope (a shot in flight: its own; 0 = attackTag()). It only
    /// tells powerHitObserver whose it is: nothing of the game reads it.
    bool powerHit(const std::string& power, const Rect& area, uint32_t tag = 0);
    bool damagePlayer(const DamageInfo& dmg);
    /// Simulation 55: a heart of `p` lost to her poison (or burn), counted as such by the statistics (« Ce qui vous
    /// touche »: Poison et brûlure). Player::stepAfflictions calls it.
    void afflictPlayer(Player& p, bool burn);
    /// L'Outremonde only (game/outremonde/Compagnons.h: the companion that parries): asked by Player::hurt for a blow that
    /// would land; true: the blow is stopped, nothing of it reaches her. Null everywhere else (the default).
    std::function<bool(Player&, const DamageInfo&)> blowGuard;

    /// The creature whose blow or shot is being dealt (HurtScope): its uid, 0 when none is known.
    uint32_t hurtEnemyUid() const;
    void onEnemyKilled(Enemy& e);

    // ------------------------------------------------------- feedback
    void playSound(const std::string& rel, Vec2 worldPos, float volume = 1.0f, float pitch = 1.0f);
    void playSound(const std::string& rel, float volume = 1.0f, float pitch = 1.0f);
    /// Keeps a looping sound playing while called every step (stops shortly after).
    void sustainSound(const std::string& key, const std::string& rel, float volume = 1.0f);

    // ------------- 2.129: who the screen shakes for (display only, never the simulation; docs/COOP.md « Secousses »)
    /// Alone, every shake below shakes the camera exactly as it always did. In a team (co-op on one PC, on the local
    /// network or online, a raid), this computer's view shakes only for its own players (viewers): what one of them does
    /// (its power, its blow that lands, its heavy landing, what it sets off) and what happens to it (hit, killed). What
    /// another player does or suffers never shakes it. The world's shakes (an enemy's or a boss's, a mechanism's, the
    /// level's) stay, weak (kWorldShakeShare of their strength, kWorldShakeMax at most), and only where this computer's
    /// player is concerned: their place in view, or its player in the fight there (the arena of the enemy).
    /// A shake caused by what steps now (ShakeScope): during a player's own step, that player's; elsewhere, the world's
    /// at the place of what steps (an enemy, an object, a shot); else the level's.
    void shake(float trauma);
    /// A player's own shake (what it does, what happens to it).
    void shakeBy(const Player& p, float trauma);
    /// Player `member`'s own shake (-1, or alone: the camera's, as shake()).
    void shakeMember(int member, float trauma);
    /// The world's shake at `area` (an enemy's or a boss's roar, its landing, a blast, a mechanism); `from`: the enemy whose
    /// fight it is (its arena counts as « concerned »).
    void shakeAt(const Rect& area, float trauma, const Enemy* from = nullptr);
    void shakeAt(Vec2 at, float trauma, const Enemy* from = nullptr) { shakeAt(Rect{at.x, at.y, 0.0f, 0.0f}, trauma, from); }
    /// The level's shake, everywhere at once (an event's « shake », a cinematic's): weak, for a player still in this world.
    void shakeLevel(float trauma);
    /// The world's share of a shake a player's step caused (a boss felled by its blow): every view but that player's
    /// (which shake() already shook) gets the world's weak part. Alone, or outside a player's step: nothing.
    void shakeWitnesses(const Rect& area, float trauma, const Enemy* from = nullptr);
    /// Whether this computer's view shakes for player `member`'s own shakes: one of its players (viewers); a spectator of a
    /// raid (every bit set): the player its camera follows. Alone: always.
    bool shakesFor(int member) const;
    static constexpr float kWorldShakeShare = 0.5f;
    static constexpr float kWorldShakeMax = 0.35f;
    /// What steps now, for shake(): a player's own step (`actor` >= 0), else a thing of the world covering `area` (an
    /// enemy: `from`). Display only: nothing of it is read by the simulation. Restored when it ends.
    class ShakeScope {
    public:
        ShakeScope(GameWorld& w, int actor) : ShakeScope(w, actor, Rect{}, nullptr) {}
        ShakeScope(GameWorld& w, const Rect& area, const Enemy* from = nullptr) : ShakeScope(w, -1, area, from) {}
        /// `actor` >= 0: that player's step; else the world's at `area`.
        ShakeScope(GameWorld& w, int actor, const Rect& area, const Enemy* from) : w_(w), prev_(w.shakeSource_) {
            w.shakeSource_ = {actor, actor < 0, area, actor < 0 ? from : nullptr};
        }
        ~ShakeScope() { w_.shakeSource_ = prev_; }
        ShakeScope(const ShakeScope&) = delete;
        ShakeScope& operator=(const ShakeScope&) = delete;

    private:
        GameWorld& w_;
        struct Source {
            int actor = -1;
            bool placed = false;
            Rect area;
            const Enemy* from = nullptr;
        } prev_;
        friend class GameWorld;
    };
    /// The player whose own step runs now (ShakeScope), -1 elsewhere. Display only.
    int shakeActor() const { return shakeSource_.actor; }

    void hitStop(float seconds) { hitStop_ = std::max(hitStop_, seconds); }
    /// The interpolation of the bodies drawn between two steps (display only, never the
    /// simulation): a step that left them where they were (a hit-stop, a power offer waiting)
    /// shows them at their last position instead of between it and the one before, which would
    /// make them tremble when the screen draws many images per step.
    float bodiesAlpha(float alpha) const { return frozenStep_ ? 1.0f : alpha; }
    /// The last step moved no body (a hit-stop, a power offer waiting, a step held): what counts time beside the
    /// world's own step (the Outremonde's cooldown of a power put away) stands still with it.
    bool frozenStep() const { return frozenStep_; }
    /// Time slow power: enemies and their shots run at `factor` speed for `seconds`.
    void slowTime(float seconds, float factor) {
        timeSlow_ = std::max(timeSlow_, seconds);
        timeSlowFactor_ = factor;
    }
    float timeSlowRemaining() const { return timeSlow_; }
    /// Raid « L'Horloger » (the Jardinier's « heure folle », docs/HORLOGER.md): the arena's own time runs `k` times
    /// faster for the enemies, their shots, the lasting effects of their attacks and the moving platforms (the
    /// players keep theirs; the time slow power still slows the rest). Set at each step by the gigaboss's routine,
    /// whose state decides it (part of the simulation); 1 everywhere else (nothing changes then).
    void setArenaTempo(float k) { arenaTempo_ = std::clamp(k, 0.25f, 4.0f); }
    float arenaTempo() const { return arenaTempo_; }
    /// Decoy (power « Leurre holographique », 2.19): for `seconds`, the enemies aim at `center`
    /// instead of Nova. Part of the simulation (set from the player's inputs only).
    void setDecoy(Vec2 center, float seconds, float facing = 1.0f) {
        decoyPos_ = center;
        decoyTimer_ = seconds;
        decoyDuration_ = seconds;
        decoyFacing_ = facing < 0.0f ? -1.0f : 1.0f;
    }
    void clearDecoy() { decoyTimer_ = 0.0f; }
    bool decoyActive() const { return decoyTimer_ > 0.0f; }
    Vec2 decoyPos() const { return decoyPos_; }
    float decoyRemaining() const { return decoyTimer_; }
    float decoyDuration() const { return decoyDuration_; }
    float decoyFacing() const { return decoyFacing_; }
    /// What an attack must touch to break the decoy: Nova's standing box around it.
    Rect decoyBox() const;
    /// Decoys broken by an attack (an enemy shot or blow reached the hologram).
    int decoysBroken() const { return decoysBroken_; }
    /// What the enemies aim at: the decoy while there is one, else Nova's centre.
    Vec2 enemyAim() const;
    void flash(Color c, float duration);
    /// 2.142.2 (display only): a flash for something at `area`: only where it is seen (seenHere).
    void flashAt(const Rect& area, Color c, float duration) {
        if (seenHere(area)) flash(c, duration);
    }
    void rumble(float low, float high, int ms);
    void message(WorldMessage msg);
    /// 2.142.2 (display only): a message about something at `area` (a boss's phase, an ambush): on the screens that see it
    /// only (WorldMessage::offView elsewhere; alone: as message()). `arenaOf`: also where a player of this computer is in
    /// that enemy's arena (its fight starting, its fall).
    void messageAt(WorldMessage msg, const Rect& area, const Enemy* arenaOf = nullptr) {
        msg.offView = !concernsHere(area, arenaOf);
        message(std::move(msg));
    }
    /// seenHere(area), or (`arenaOf`) a player of this computer in that enemy's arena. Display only.
    bool concernsHere(const Rect& area, const Enemy* arenaOf = nullptr) const {
        return seenHere(area) || (arenaOf && !team_.empty() && shakeConcerns(&area, arenaOf));
    }
    void hint(const std::string& text, float duration = 3.5f, int player = -1);
    /// 2.131 (display only, docs/COOP.md « Une indication pour toute l'équipe »): whether a notice of the level that a
    /// player's passing gives — a sign's hint, a gate's, the sealed portal's, an event's message on a player's entry —
    /// is shown now. Alone: always (as before). A team: the first time only: whoever triggered it, it counts for the
    /// whole team (shown to all as before), never again to a teammate passing there later. Forgotten at the load.
    bool teamNotice(const std::string& key);
    /// The player a notice about one player's own action is for (« Énergie insuffisante »): -1 alone (everybody), the
    /// current player in a team (its screen only).
    int ownNotice() const { return team_.empty() ? -1 : curIndex_; }
    Color flashColor() const;

    // ----------------------------------------------------- level logic
    /// Signals an event source (see LevelEvent): object id + trigger.
    void emit(const std::string& source, const std::string& trigger, const Json& params = Json::object());
    /// Optional listener of every emitted event (replay recording); never changes the game.
    std::function<void(const std::string& source, const std::string& trigger)> eventObserver;
    /// 2.192, L'Outremonde: its rules (lives, purse, bag, chests, shops: game/outremonde/Partie.h), stepped with the
    /// world (stepWorld); none anywhere else.
    std::shared_ptr<outremonde::Partie> outremonde;
    /// Raid 2 (docs/HORLOGER.md): optional listener of every blow and shot of the players that reaches the level (power,
    /// area, the attack's tag): the keys of a world's missions are wound by them (game/raid/Missions). Never changes the game.
    std::function<void(const std::string& power, const Rect& area, uint32_t tag)> powerHitObserver;
    void setCheckpoint(const std::string& id, Vec2 feet);
    Vec2 respawnPoint() const { return respawn_; }
    const std::string& checkpointId() const { return checkpointId_; }
    void onPlayerDeathAnimationDone();
    void respawnPlayer();
    void reachExit(const LevelEntity& exitEntity);
    void failLevel(const std::string& reason);
    const std::string& failReason() const { return failReason_; }
    /// Titan 23 / Horloger 6 (raids, docs/RAIDS.md « Le groupe de relève reprend tout tel quel »): a raid zone whose group
    /// was wiped (failLevel) plays again as it is for the group that relieves it: the level back in play, the controls
    /// given back; nothing else of the world changes (its enemies, bosses, mechanisms and checkpoint stay as they are).
    void resumeAfterWipe();
    /// Titan 23 / Horloger 6: a seat freed for the group of relief (its soul gone, the zone's start powers, every heart):
    /// whoever takes it next joins as a late player does (near an ally in play, else at the last checkpoint).
    void vacateSeat(int i) {
        if (i >= 0 && i < teamSize()) vacateMember(i);
    }
    void startBoss(Enemy& boss);
    Enemy* activeBoss() const { return boss_; }
    /// Arena of the boss fight in progress (the camera frames it), if any.
    const CameraZone* bossCameraZone() const { return boss_ && bossZone_ ? &*bossZone_ : nullptr; }
    /// The combat arena holding an enemy (named in its waves, or containing it).
    std::optional<Rect> arenaOf(const Enemy& e) const;
    /// 2.62.2: the level's ambushes (arenas without a boss, CombatZoneEntity::ambush()), and the
    /// one being fought (the one Nova is in first), nullptr when none.
    const std::vector<CombatZoneEntity*>& ambushes() const { return ambushes_; }
    CombatZoneEntity* activeAmbush() const;
    void setMusic(const std::string& rel);
    void restoreLevelMusic();
    LevelEntity* nearestInteractable() const {
        return team_.empty() ? interactable_ : team_[static_cast<size_t>(curIndex_)].interactable;
    }
    void lockCameraZone(const CameraZone* zone);
    void beginPlay();  // after the intro: start the timer, give control
    /// Skips the intro and starts playing at `feet` (editor "test from here").
    void startAt(Vec2 feet);
    /// The same, facing left or right, the respawn facing that way too (a boss training started
    /// in its arena, facing the boss: 2.41).
    void startAt(Vec2 feet, bool faceLeft);
    bool playerHidden() const { return player().state() == PlayerState::Hidden; }
    void addSecretFound(const std::string& id, const std::string& message);
    float lastSplitDelta() const { return lastSplitDelta_; }
    void setReferenceSplits(std::vector<float> splits) { referenceSplits_ = std::move(splits); }
    float splitFlashTimer() const { return splitFlash_; }

    // ------------------------------------------------- power slots
    /// A power tablet touched while every slot is taken (or with a power on the same
    /// input): the simulation waits for the player's choice, which arrives with the next
    /// input frame (InputFrame::choice) so replays reproduce it exactly. Alone (and a team of the
    /// rules of cooperation 1 to 4): the whole world waits (powerOffer()). From the rules of cooperation
    /// 5 (raids included): only that player waits, set aside (Presence::Aside), the world goes on for
    /// the others (powerOfferFor()).
    const std::optional<PowerOffer>& powerOffer() const { return powerOffer_; }
    /// The offer waiting for player `i`'s choice, whatever the rules (alone: the world's; a team of
    /// rules 1 to 4: the world's when it is theirs; rules 5: their own), nullptr when none.
    const PowerOffer* powerOfferFor(int i) const;
    /// Whether any player has an offer waiting (the world's, or a player set aside).
    bool anyPowerOffer() const;
    void offerPower(const std::string& tabletId, const std::string& powerId, int conflictSlot);
    /// Applies a choice: 1..8 replaces that slot, InputFrame::kChoiceLeave keeps the
    /// carried powers. Returns false if no offer is pending. The world's offer (alone, rules 1 to 4).
    bool resolvePowerOffer(uint8_t choice);
    /// Rules of cooperation 5: applies player `i`'s choice to their own offer; they come back
    /// in play where they were set aside. False when they have none.
    bool resolvePowerOffer(int i, uint8_t choice);
    /// Rules of cooperation 5 (raids included): a tablet offered to a player whose slots are full sets
    /// that player aside until they choose; the world goes on for the others. Rules 1 to 4: the world waits.
    bool offersSetAside() const { return !team_.empty() && coopVersion_ >= 5; }
    /// Whether `p` is a player of the team set aside by a power's choice (never hurt nor killed meanwhile).
    bool setAside(const Player& p) const;
    /// Bots and tests: answers every power offer at once with this choice (0 = wait for the
    /// input frames, as in a real game).
    uint8_t autoPowerChoice = 0;
    /// Demos (power guide): no sound.
    bool silent = false;
    /// 2.62: a team's catch-up (stepped by another thread, docs/COOP.md): no sound, no
    /// rumble, no particle; nothing of the simulation changes.
    void setQuiet(bool on) {
        quiet_ = on;
        silent = on;
        particles_.setQuality(on ? 0.0f : services_.particleQuality);
    }
    bool quiet() const { return quiet_; }
    /// 2.118: a world prepared out of sight (the next attempt's start, ui/screens/PreparedStart.h):
    /// quiet (no sound, rumble or particle) and its music and ambience only noted, never started or
    /// stopped, so that what is heard stays the run shown. Set before load(). setOffstage(false)
    /// shows it: quiet off, its music and ambience as they are now. Nothing of the simulation changes.
    void setOffstage(bool on);
    bool offstage() const { return offstage_; }

    // ---------------------------------------------------------- render
    /// Fill colour of the screen behind the parallax layers.
    Color backgroundColor() const { return level_.backgroundColor; }

    /// Callback used by the arena (enemy editor) to reset when the player dies.
    std::function<void()> onPlayerDied;

    // ------------------------------------------- 2.54: statistics (never the simulation)
    /// The listener of this run (game/records/PlayStats.h), or nullptr. Told what happens (a blow
    /// to Nova and where it came from, an instant fall, an attack of hers and what it reached);
    /// nothing it does is read back: a run plays the same with or without it.
    WorldListener* listener = nullptr;
    /// Nova's attacks are tagged: a swing or a power used gets a new tag (told to the listener),
    /// its shots carry it, and damage dealt while it is the current tag is credited to it.
    uint32_t newAttackTag(const std::string& power);
    uint32_t attackTag() const { return attackTag_; }

    // ------------------------------------ 2.91: training marks (never the simulation)
    /// The marks the player's inputs asked for at the step just simulated (the mark flags of
    /// InputFrame: a StartPos placed, the previous / next one chosen, a measure point placed),
    /// each with Nova's state after that step (game/gameplay/StartPos.h). Called by stepWorld;
    /// a read-only capture, never part of the simulation nor of its digest: a run plays the same
    /// with or without them, and its replay gives them back at the same steps.
    void noteMarks(uint8_t flags);
    /// The marks noted since the last call (the scene that plays, a replay viewer).
    std::vector<TrainingMark> takeMarks() { return std::exchange(marks_, {}); }
    /// The current tag while it lives (restored after).
    struct AttackScope {
        AttackScope(GameWorld& w, uint32_t tag) : w_(w), prev_(w.attackTag_) { w.attackTag_ = tag; }
        ~AttackScope() { w_.attackTag_ = prev_; }
        AttackScope(const AttackScope&) = delete;
        AttackScope& operator=(const AttackScope&) = delete;

    private:
        GameWorld& w_;
        uint32_t prev_;
    };
    /// Enemy::takeDamage: health taken from an enemy (credited to the current attack tag).
    void noteEnemyDamaged(const Enemy& e, const DamageInfo& dmg, float amount);
    /// 2.68: a blow stopped by the current player's shield (told to the listener).
    void noteBlocked(float amount) {
        if (listener) listener->blowBlocked(*this, amount);
    }
    /// 2.68 (raids, game/raid/Gigaboss): the players in play inside `area` take a blow of `boss`
    /// (its jets of magma): for the statistics and the raid's contributions, a blow of the boss.
    bool hurtPlayersByBoss(const Rect& area, const DamageInfo& d, const Enemy* boss, const std::string* attack);
    /// Player::kill: Nova falls (told to the listener when no blow caused it).
    void notePlayerKilled();

private:
    void buildStatic();
    void createEntities();
    void updatePlayerOverlaps(float dt);
    void updateProjectiles(float dt);
    void explodeProjectile(const Projectile& p, Vec2 at);
    /// 2.50: an enemy shot that leaves a burning cloud where it bursts (the dragon's fireballs).
    void cloudFromShot(const Projectile& p, Vec2 at);
    void updateEnemies(float dt);
    void updateCamera(float dt);
    /// The solo camera (2.131: also a team's followed player): its zone, a giant arena's lean toward the boss, the
    /// look-ahead, framing `at`.
    void followCamera(float dt, Vec2 at, Vec2 vel, float facing, bool grounded);
    void carryBodies();
    void checkKillPlane();
    void computeEnvironment();
    /// 2.19: an enemy shot or blow touching the decoy breaks it.
    void updateDecoy();
    /// 2.19: a frozen enemy is a platform (a one-way collider on the top of its box).
    void syncFrozenPlatforms();

    // 2.62: the team (empty alone: player_ is the only player).
    std::vector<TeamMember> team_;
    std::vector<std::unique_ptr<Player>> extraPlayers_;
    int teamWanted_ = 1;
    Player* cur_ = &player_;
    int curIndex_ = 0;
    int revivesLeft_ = kTeamRevives;
    int coopVersion_ = kCoopSimulationVersion;  // 2.75
    std::vector<PlayerInput> teamInputs_;
    bool raidMode_ = false;
    float hurtScale_ = 1.0f;  // titan 13: setHurtScale
    bool raidGroupRule_ = false;  // 2.78
    bool returnInPlace_ = false;  // 2.142: setReturnInPlace (a test only)
    int cameraFollow_ = -1;
    std::unordered_set<std::string> teamNotices_;  // 2.131: teamNotice
    void loadTeam();
    /// A power's choice applied for the player it was offered to (replaced, or left on its tablet).
    void applyPowerChoice(const PowerOffer& offer, uint8_t choice);
    void vacateMember(int i);
    void stepTeamPlayers(float dt);
    // 2.77 (rules of cooperation 3): a safe place (firm ground out of every liquid and danger), the
    // dangers of the level (cached), a soul lifted above a liquid rising over it.
    bool safeStand(const Player& p) const;
    bool inDanger(const Rect& body, bool whole) const;
    const std::vector<LevelEntity*>& harmful() const;
    void liftSoul(TeamMember& m);
    mutable std::vector<LevelEntity*> harmful_;
    mutable size_t harmfulFor_ = static_cast<size_t>(-1);
    size_t entityGen_ = 0;  // 2.77: entities added or removed during the run
    struct EntityKinds {
        std::vector<MovingPlatformEntity*> platforms;
        std::vector<CameraZoneEntity*> cameraZones;
        std::vector<LevelEntity*> weights;
        std::vector<LiquidEntity*> liquids;
        size_t madeFor = static_cast<size_t>(-1);  // entities_.size() + (entityGen_ << 32), as harmfulFor_
    };
    mutable EntityKinds kinds_;
    const EntityKinds& kinds() const;
    void teamBodies(int self, bool on);
    void updateTeamStandby();
    void updateTeamRules(float dt);
    void updateTeamCamera(float dt);
    void memberDown(int i);
    void reviveMember(int i);
    void regroupMember(int i, int toward);
    void checkTeamDown();
    bool solidMember(int i) const;
    bool teammateBody(uint32_t collider) const;
    /// The player an enemy shot touches first (alone: the only player, if alive).
    Player* shotTarget(const Projectile& p);
    int playerIndex(const Player& p) const;
    friend uint64_t simulationStateHash(const GameWorld& world);
    /// The enemy shots with rules of their own (a fuse, a mine, bounces, a split…): game/enemies/EnemyProjectiles.cpp.
    friend struct EnemyShots;

    Vec2 decoyPos_;
    float decoyTimer_ = 0.0f;
    float decoyDuration_ = 0.0f;
    float decoyFacing_ = 1.0f;
    int decoysBroken_ = 0;
    struct FrozenPlatform {
        uint32_t enemy = 0;     // Enemy::uid()
        uint32_t collider = 0;  // physics collider on its top
    };
    std::vector<FrozenPlatform> frozenPlatforms_;
    WorldServices services_;
    WorldMode mode_;
    WorldState state_ = WorldState::Intro;
    LevelData level_;
    outremonde::Reglages formesReglages_;  // 2.235 (formesReglages())
    std::map<std::string, int> enemyBinding_;  // the enemy revisions of the level (2.45)
    PhysicsWorld physics_;
    Camera camera_;
    ParticleSystem particles_;
    LevelTimer timer_;
    RunStats stats_;
    EventSystem events_;
    CinematicPlayer cinematic_;
    Player player_;
    std::vector<std::unique_ptr<LevelEntity>> entities_;
    std::vector<CombatZoneEntity*> ambushes_;  // 2.62.2 (load)
    std::unordered_map<std::string, LevelEntity*> entityById_;
    std::vector<std::unique_ptr<Enemy>> enemies_;
    // 2.237 (carryBodies): the creatures a moving platform could reach this step, and the cells of the platforms' tops.
    std::vector<Enemy*> carryRiders_;
    std::unordered_set<uint64_t> carryCells_;
    std::vector<ParkedMount> parked_;  // 2.155
    std::vector<std::unique_ptr<Enemy>> pendingEnemies_;
    std::vector<Projectile> projectiles_;
    std::vector<Projectile> pendingProjectiles_;
    std::vector<WorldMessage> messages_;
    BossHazards hazards_;
    Clockwork clockwork_;  // Horlogerie (simulation 23)
    Random sharedRng_{0xC0FFEE};  // the rules of 21 and before only (gameplayStream)
    Random fxRng_{0xF1F1F1};
    uint64_t seed_ = 0xC0FFEE;
    LevelZones zones_;            // 2.112 (simulation 22)
    Enemy* spawner_ = nullptr;    // 2.112: SpawnerScope
    /// 2.112: enemies brought in by nobody (a raid's script, an editor's arena) by key: their streams (spawnEnemy).
    std::map<uint64_t, uint32_t> spawnCounts_;
    /// The stream key of an enemy about to be born, and its zone (spawnEnemy).
    std::pair<uint64_t, int> birthOf(const EnemyDefinition& def, const std::string& objectId);
    /// 2.112: wakes the zones the players come near (every step, the rules of 22).
    void wakeZones();
    bool training_ = false;
    std::set<std::string> knownRelics_;  // 2.172 (setKnownRelics)
    bool invincible_ = false;
    uint32_t invincibleSeats_ = 1u;  // 2.80: in a raid's test (the administrator's seat by default)
    bool quiet_ = false;
    bool offstage_ = false;  // 2.118: setOffstage
    std::optional<ChallengeRules> challenge_;
    /// Challenge without checkpoints: a death goes back to the start with its start state,
    /// the power tablets as the level placed them (none lost, none exchanged).
    void restartChallenge();
    uint32_t nextEnemyUid_ = 1;
    int dropCounter_ = 0;

    Vec2 respawn_;
    bool respawnFaceLeft_ = false;
    std::string checkpointId_;
    float time_ = 0.0f;
    float shownTime_ = 0.0f;  // 2.92 (shownTime)
    bool startHeld_ = false;  // 2.92: the level opened on its intro and its clock has not started yet (startHeld)
    /// 2.92: a step of a held start: the players appear, the enemies placed at the load are shown
    /// (none of them steps), the camera follows.
    void heldStep(float dt);
    void startClock();  // the clock of the run starts (and the level with it, 2.92)
    float hitStop_ = 0.0f;
    bool frozenStep_ = false;  // the last step moved no body (bodiesAlpha; display only, not in the digests)
    float timeSlow_ = 0.0f;
    float timeSlowFactor_ = 1.0f;
    float arenaTempo_ = 1.0f;  // raid « L'Horloger » (setArenaTempo)
    std::vector<float> floorLimits_;  // raid « L'Horloger »: its floors (setFloors), empty: none
    int hurtFloor_ = -1;              // ... the floor what hurts now may reach (FloorScope), -1 any
    bool enemyBlind_ = false;         // ... the enemy stepping now has nobody of its floor to aim at
    bool finiteFoes_ = false;         // raid « L'Horloger »: an enemy killed never comes back (setFiniteFoes)
    std::optional<PowerOffer> powerOffer_;
    std::vector<TrainingMark> marks_;  // 2.91 (noteMarks)
    bool keysPerSlot_ = false;
    int simVersion_ = kSimulationVersion;  // 2.71
    Color flash_{255, 255, 255, 0};
    float flashTimer_ = 0.0f, flashDuration_ = 0.0f;
    Enemy* boss_ = nullptr;
    LevelEntity* interactable_ = nullptr;
    std::optional<CameraZone> lockedZone_;
    /// The arena of the boss being fought: the camera shows all of it (display only).
    std::optional<CameraZone> bossZone_;
    const CameraZone* activeZone_ = nullptr;
    int cameraWorld_ = -1;  // 2.184: the world the camera shows (LevelData::worlds), -1 none
    void frameWorld(Vec2 at);
    std::string failReason_;
    std::string currentMusic_;
    std::vector<float> referenceSplits_;
    float lastSplitDelta_ = 0.0f;
    float splitFlash_ = 0.0f;
    bool expiredHandled_ = false;
    bool timerPending_ = false;
    bool practiceRespawn_ = false;  // 2.48 (setPracticeRespawn)
    Vec2 safeFeet_{};               // where Nova last stood on solid ground (practice respawn)
    bool hasSafeFeet_ = false;
    std::vector<std::string> tutorialCards_;  // 2.64: asked, not yet taken by the scene
    std::optional<Couture> couture_;
    std::vector<std::string> tutorialAsked_;  // 2.64: every card asked (each once)
    void practiceRespawnNow();  // 2.47.1: the clock waits for the end of Nova's materialisation
    int fallGuard_ = 0;
    // 2.54, statistics only (WorldListener): what is stepping now, so that a blow to Nova knows
    // where it comes from; the tags of Nova's attacks; the serial of the shots.
    struct HurtScope {
        HurtScope(GameWorld& w, HurtOrigin o, const Enemy* e = nullptr, uint32_t shot = 0, const std::string* attack = nullptr);
        ~HurtScope();
        HurtScope(const HurtScope&) = delete;
        HurtScope& operator=(const HurtScope&) = delete;
        GameWorld& w;
        HurtOrigin origin;
        const Enemy* enemy;
        uint32_t shot;
        const std::string* attack;
    };
    HurtSource hurtSource(const DamageInfo* dmg) const;
    HurtOrigin hurtOrigin_ = HurtOrigin::Other;
    const Enemy* hurtEnemy_ = nullptr;
    uint32_t hurtShot_ = 0;
    const std::string* hurtAttack_ = nullptr;
    int inDamage_ = 0;
    uint32_t attackTag_ = 0;
    uint32_t attackSerial_ = 0;
    uint32_t shotSerial_ = 0;
    // 2.129, display only (ShakeScope): what steps now, for the screen's shakes.
    ShakeScope::Source shakeSource_;
    /// The world's weak shake when this computer's player is concerned (`area`: null for the level's).
    void worldShake(const Rect* area, const Enemy* from, float trauma);
    bool shakeConcerns(const Rect* area, const Enemy* from) const;

    friend class GameRenderer;
};

}  // namespace cosmic
