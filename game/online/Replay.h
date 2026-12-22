#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "game/gameplay/InputFrame.h"
#include "game/online/LevelFingerprint.h"

namespace cosmic {

class GameWorld;

/// This build's version of the game (Replay.cpp): a function, so that this header does not carry the version to
/// every file that includes it.
const char* thisGameVersion();

/// Replay of a run (format "CPRP", see docs/online/REPLAY_FORMAT.md).
///
/// Version 2 stores what is needed to play the run again exactly: the gameplay seed and the
/// input of every simulation step (run-length encoded), plus a digest of the simulation
/// state every 0.5 s to detect a desynchronisation. The viewer re-simulates the level: same
/// enemies, same attacks, same blocks breaking. It also keeps the version 1 trace (feet
/// position, state and health sampled at 30 Hz, discrete events), which the server analyses
/// and which old replays (version 1) only contain.
enum class ReplayEventType : uint8_t {
    Jump = 1,
    AirJump = 2,
    Death = 3,
    Respawn = 4,
    Pickup = 5,
    Power = 6,
    Checkpoint = 7,
    Damage = 8,
    Kill = 9,
    Teleport = 10,
    Finish = 11,
    BossHit = 12,      // arg: boss index in the race layout, value: health removed (per mille)
    WaveCleared = 13,  // arg: ambush index in the race layout, value: waves beaten
    Split = 14,        // 2.18: a checkpoint split; arg: split index (255 = more), value: low
                       //       16 bits of the split time in ms, the frame gives the rest
                       //       (ReplayData::splitTimeMs; Ghost Racing; ignored by the server)
    // 2.62, a team (format 5, docs/COOP.md § 5): in the trace of the player concerned.
    Revive = 15,       // revived by an ally (its trace jumps to where it appears)
    Regroup = 16,      // out of the team's frame for 3 s: back near an ally (the trace jumps)
    Standby = 17,      // disconnected: in standby
    Return = 18,       // back from standby near the team (the trace jumps)
    Gone = 19,         // 60 s of standby: gone for good (the team is « incomplète »)
    // 2.71: the version of the simulation that recorded an exact replay (value), written first
    // in the file, at frame 0, by serialize() and read back into ReplayData::simVersion by
    // parse(): never in ReplayData::events. Older games and the server ignore it.
    Simulation = 20,
};

enum class ReplayPickup : uint8_t { Shard = 0, Relic = 1, Health = 2, Energy = 3, HeartContainer = 4, Secret = 5 };

struct ReplayFrame {
    float x = 0.0f;  // feet, world pixels
    float y = 0.0f;
    uint8_t state = 0;  // PlayerState
    uint8_t flags = 0;  // ReplayFrame::Flag
    uint8_t health = 0;
    enum Flag : uint8_t { FacingLeft = 1, Grounded = 2, Invulnerable = 4, Gliding = 8, Shield = 16 };
};

struct ReplayEvent {
    uint32_t frame = 0;
    ReplayEventType type = ReplayEventType::Jump;
    uint8_t arg = 0;
    uint16_t value = 0;
};

/// Simulation digest at a step (see simulationStateHash).
struct ReplayCheck {
    uint32_t tick = 0;  // number of steps simulated
    uint64_t hash = 0;
};

struct ReplayData {
    /// 3 since 2.24: the recorded actions take 32 bits (keys of the power slots) and the
    /// input section says how the powers were used (keysPerSlot). Versions 1 and 2 are read.
    static constexpr uint16_t kFormatVersion = 3;
    /// 4 since 2.32: version 3 + the rules of a daily challenge (input flag 2 and a section
    /// after the state digests: u16 length, then the canonical form of the rules). Written
    /// only for a challenge run; every other run stays in version 3.
    static constexpr uint16_t kFormatChallenge = 4;
    /// Input flags of the version 3 input section.
    static constexpr uint16_t kInputKeysPerSlot = 1;
    /// Version 4: the run was played with challenge rules (section after the digests).
    static constexpr uint16_t kInputChallengeRules = 2;
    /// 5 since 2.62: a team's attempt (docs/COOP.md § 5): version 3 for player 1, then a team
    /// section (the other players' traces, events and inputs). The digests cover the team.
    static constexpr uint16_t kFormatTeam = 5;
    /// One state digest every kCheckTicks steps (0.5 s).
    static constexpr uint32_t kCheckTicks = 60;
    /// Longest run accepted (2 hours of steps).
    static constexpr uint32_t kMaxTicks = 120u * 7200u;
    static constexpr uint16_t kSampleHz = 30;
    static constexpr size_t kMaxRawBytes = 4 * 1024 * 1024;

    uint16_t sampleHz = kSampleHz;
    uint32_t durationMs = 0;
    std::string levelHash;  // 64 hex characters
    std::string attemptId;  // UUID v4
    std::string levelId;
    std::string gameVersion = thisGameVersion();
    std::vector<ReplayFrame> frames;
    std::vector<ReplayEvent> events;

    // Version 2: exact replay.
    uint16_t formatVersion = kFormatVersion;  // version read from the file
    uint64_t seed = 0;
    uint16_t tickHz = static_cast<uint16_t>(kSimHz);
    /// Keys of the powers in the run (GameWorld::setKeysPerSlot): true for a run played
    /// since 2.24, false for a version 2 file (one button per power).
    bool keysPerSlot = false;
    std::vector<InputFrame> inputs;  // one per simulation step since the level was loaded
    std::vector<ReplayCheck> checks;
    /// Version 4: canonical form of the challenge rules the run was played with (see
    /// ChallengeRules::canonical); empty for any other run (written in version 3).
    std::string challengeRules;
    /// 2.71: the version of the simulation that played the run (kSimulationVersion), so that
    /// a replay plays with the rules of its time (GameWorld::setSimulationVersion). 0 for an
    /// exact replay recorded before 2.71 (simulation 14 or earlier), which did not write it.
    /// In the file: an event ReplayEventType::Simulation first, at frame 0 (formats 2 to 5:
    /// the server and older games ignore an event they do not know).
    uint16_t simVersion = static_cast<uint16_t>(kSimulationVersion);
    bool exact() const { return formatVersion >= 2 && !inputs.empty(); }

    /// Version 5: the team (players 2 and 3; player 1 is the fields above).
    struct TeamPlayer {
        std::vector<ReplayFrame> frames;
        std::vector<ReplayEvent> events;
        std::vector<InputFrame> inputs;  // as many as player 1's
    };
    int teamSize() const { return 1 + static_cast<int>(team.size()); }
    std::vector<TeamPlayer> team;
    uint16_t coopVersion = 0;
    bool teamIncomplete = false;
    uint8_t revives = 0;
    /// The trace and the events of player `i` (0 = player 1).
    const std::vector<ReplayFrame>& framesOf(int i) const { return i <= 0 ? frames : team[static_cast<size_t>(i - 1)].frames; }
    const std::vector<ReplayEvent>& eventsOf(int i) const { return i <= 0 ? events : team[static_cast<size_t>(i - 1)].events; }

    /// Raw "CPRP" bytes.
    std::vector<uint8_t> serialize() const;
    static std::optional<ReplayData> parse(const std::vector<uint8_t>& raw, std::string* error = nullptr);
    /// Compressed "CPRZ" container (what is uploaded and saved).
    std::vector<uint8_t> encode() const;
    static std::optional<ReplayData> decode(const std::vector<uint8_t>& data, std::string* error = nullptr);

    size_t countEvents(ReplayEventType t) const;
    /// Interpolated frame at `seconds` (viewer).
    ReplayFrame sampleAt(float seconds) const;
    /// Time of a Split event, in ms since the start (exact).
    int64_t splitTimeMs(const ReplayEvent& e) const;
};

/// Index of a power id in the replay format (stable list); 255 if unknown.
uint8_t replayPowerIndex(const std::string& powerId);
const char* replayPowerId(uint8_t index);

/// Builds the replay while the level is played: call tick() after every fixed update and
/// forward world events with onWorldEvent().
class ReplayRecorder {
public:
    void begin(const std::string& levelId, const std::string& levelHash, const std::string& attemptId, uint64_t seed);
    bool active() const { return active_; }
    /// Input of the step about to be simulated (call before stepWorld).
    void recordInput(const InputFrame& f);
    /// After the step: samples the trace and adds a state digest every kCheckTicks steps
    /// (and notes the world's keys of the powers, ReplayData::keysPerSlot, and its challenge
    /// rules, ReplayData::challengeRules: a challenge run is written in version 4).
    void tick(const GameWorld& w);
    void onWorldEvent(const std::string& source, const std::string& trigger);
    /// 2.62: a team of `players` (2 or 3), right after begin(): the replay is written in format 5.
    void beginTeam(int players);
    /// A team's step: one input per player (instead of recordInput).
    void recordTeamInputs(const InputFrame* frames, int count);
    /// A world event and the player that made it (a team: jumps and powers in its own trace).
    void onWorldEvent(const std::string& source, const std::string& trigger, int player);
    /// Ends the recording when the level is completed (`elapsed` = timer value).
    void finish(const GameWorld& w, float elapsed);
    /// Ends the recording of an attempt that did not reach the end (an extreme level's race).
    void finishAttempt(const GameWorld& w, float elapsed);
    void abort() { active_ = false; }
    /// Progress of an extreme level's race (bosses' health, ambushes' waves) as events.
    void raceProgress(const std::vector<float>& bossRemoved, const std::vector<int>& wavesDone);
    const ReplayData& data() const { return data_; }
    ReplayData take();

private:
    void push(ReplayEventType t, uint8_t arg = 0, uint16_t value = 0);
    void check(const GameWorld& w);
    void sample(const GameWorld& w);

    ReplayData data_;
    bool active_ = false;
    bool started_ = false;
    int lastDeaths_ = 0, lastShards_ = 0, lastRelics_ = 0, lastSecrets_ = 0, lastKills_ = 0, lastDamage_ = 0;
    uint8_t lastState_ = 0;
    size_t lastSplits_ = 0;
    std::vector<uint16_t> lastBoss_;
    std::vector<int> lastWaves_;
    // 2.62, a team: each player's last state (deaths, revivals, standby... in its own trace).
    struct TeamTrack {
        uint8_t state = 0;
        int presence = 0, revived = 0, regrouped = 0, returned = 0;
    };
    std::vector<TeamTrack> track_;
    void teamTick(const GameWorld& w);
    void pushTo(int player, ReplayEventType t, uint8_t arg = 0, uint16_t value = 0);
    void sampleTeam(const GameWorld& w);
};

/// Plays a version 2 replay again: feeds the recorded inputs to a world loaded with the same
/// level (the caller loads it) and compares the state digests on the way. A mismatch means
/// the local simulation differs from the one that recorded the run (other level content,
/// other engine): the run is then no longer shown as exact.
class ReplaySimulator {
public:
    /// Seeds `world` with the replay's seed and gives it the replay's keys of the powers
    /// (ReplayData::keysPerSlot) and, for a challenge run (version 4), its rules
    /// (GameWorld::setChallenge). `world` must have just loaded the level.
    ReplaySimulator(const ReplayData& replay, GameWorld& world);
    bool finished() const { return tick_ >= replay_.inputs.size(); }
    uint32_t tick() const { return tick_; }
    uint32_t totalTicks() const { return static_cast<uint32_t>(replay_.inputs.size()); }
    /// Simulates one step. Returns false once finished or desynchronised.
    bool step();
    bool desynced() const { return desyncTick_ != 0; }
    /// Step at which the first digest differed (0 = never).
    uint32_t desyncTick() const { return desyncTick_; }
    /// Digests verified so far.
    size_t checksPassed() const { return checksPassed_; }
    const InputFrame* currentInput() const { return tick_ > 0 && tick_ <= replay_.inputs.size() ? &replay_.inputs[tick_ - 1] : nullptr; }

private:
    const ReplayData& replay_;
    GameWorld& world_;
    uint32_t tick_ = 0;
    size_t nextCheck_ = 0;
    size_t checksPassed_ = 0;
    uint32_t desyncTick_ = 0;
};

/// Random UUID v4 (attempt identifiers).
std::string makeUuidV4();

}  // namespace cosmic
