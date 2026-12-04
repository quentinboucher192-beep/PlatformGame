#pragma once

// 2.117 — the launched start of a section training (docs/GHOST_RACING.md § « Départ lancé »), as
// Trackmania's launched checkpoints: training segment N ≥ 2 (or an enchaînement starting there)
// no longer replays segment N − 1 as a run-up. Nova starts one second before the checkpoint that
// opens N, in the real state of the replay that holds the player's best of N − 1 (their Sum of
// Best): that replay is played quietly from its own start up to 1 s (120 steps) before it crossed
// that checkpoint (SobPreroll), then that last second is played on screen by that run's OWN
// inputs, the player's ignored (« DÉPART LANCÉ »). The checkpoint crossed, Nova is the player's —
// exactly that run's state there — and the time starts. If the player holds nothing then, Nova
// keeps the horizontal direction that run held at that step until any input comes.
//
// Every step goes through InputFrame (what this class gives is what the attempt records), so an
// attempt's replay plays back exactly from its start. Nothing here changes the simulation's rules.
//
// Fallbacks: segment 1 starts at the level's start (no launched start); a segment N − 1 without a
// best, or whose best has no replay that still plays, gives a standing start at the checkpoint
// (« départ arrêté », the respawn of that checkpoint) — said, never a state made up.

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include "engine/core/Paths.h"
#include "game/gameplay/InputFrame.h"
#include "game/ghost/PersonalBests.h"

namespace cosmic {

class GameWorld;
struct ReplayData;

/// The launched second (seconds, steps of the simulation at 120 Hz).
constexpr float kLaunchSeconds = 1.0f;
constexpr int kLaunchSteps = 120;

/// Where a launched start comes from: the replay that holds the best of the segment before the
/// range trained (`before`, its end being the range's start).
struct LaunchPlan {
    PersonalBests::Range before;
    fs::path file;          // that replay (kept by PersonalBests)
    BestReplay replay;      // the segment on its chronometer, how it starts (its setup)
    float chrono = 0.0f;    // where Nova starts: kLaunchSeconds before its end, never before its start (0)
    float handoff = 0.0f;   // its chronometer when it crossed the checkpoint (the segment's end)
};

/// Why there is no launched start.
enum class LaunchMissing : uint8_t {
    None,
    FirstSegment,  // the range starts at the level's start: a run's own start
    NoBest,        // the segment before has no best yet
    NoReplay,      // its best has no replay kept
    NotPlayable,   // that replay is unreadable, of another simulation, or no longer plays the same
    Unavailable,   // no level version (an « Invincible » training: its run is not the replay's)
};

/// The launched start of a range starting at checkpoint `from` (its segment before starting at
/// `beforeFrom`, "" = the level's start); nullopt with the reason in `why`. Reads no file.
std::optional<LaunchPlan> planLaunchedStart(const PersonalBests& bests, const std::string& levelKey, const std::string& beforeFrom,
                                            const std::string& from, LaunchMissing* why = nullptr);

/// The replay of a plan, read and checked (exact, one player, this simulation); nullptr when it
/// cannot start an attempt (NotPlayable).
std::shared_ptr<ReplayData> readLaunchReplay(const LaunchPlan& plan);

/// The launched second and the hand-off, after SobPreroll has played `replay` up to its step `tick`
/// in the attempt's world. Feeds the frames of the next steps (the attempt steps the world with
/// them, records them) and watches the world after each.
class LaunchedStart {
public:
    LaunchedStart(std::shared_ptr<const ReplayData> replay, uint32_t tick, std::string checkpoint, float handoff, const GameWorld& w);

    /// The replay's inputs play, the player's are ignored.
    bool launching() const { return !handed_; }
    /// The checkpoint was crossed: Nova is the player's (with the time from that step).
    bool handedOff() const { return handed_; }
    /// The hand-off came at the checkpoint (false: the replay ended first, or never reached it).
    bool reached() const { return reached_; }
    /// After the hand-off, nothing held: Nova keeps the replay's horizontal direction.
    bool carrying() const { return carrying_; }
    /// The frame of the next step. Launching: the replay's own (`player` ignored; its training
    /// marks dropped). After: the player's, or the direction kept while the player holds nothing;
    /// its presses and releases follow the frame stepped before (a key held through the launched
    /// second is pressed at the hand-off).
    InputFrame frame(const InputFrame& player);
    /// After the step played with frame(): the hand-off once the checkpoint is lit by it; the
    /// direction kept no longer once Nova falls or the run stops.
    void afterStep(const GameWorld& w);
    /// Launching: the seconds left before the hand-off (its countdown), 0 after.
    float remaining(const GameWorld& w) const;
    /// The replay's chronometer at the checkpoint (where the attempt's time starts).
    float handoffChrono() const { return handoff_; }
    /// The chronometer when the time started (the hand-off; -1 before).
    float startedAt() const { return startedAt_; }
    /// Steps played since the launched second started.
    int steps() const { return steps_; }
    /// The replay's steps played so far (its preroll and the launched second): at the hand-off, the
    /// step that run crossed the checkpoint at.
    uint32_t tick() const { return tick_; }
    /// simulationStateHash of the world at the hand-off (0 before): that run's own state there.
    uint64_t handoffDigest() const { return digest_; }
    /// The horizontal part of the replay's frame at the hand-off (held directions and stick).
    const InputFrame& carried() const { return carry_; }
    /// An input frame with anything in it (an action held or pressed, the stick moved).
    static bool any(const InputFrame& f);

private:
    void handOff(const GameWorld& w, bool reached);

    std::shared_ptr<const ReplayData> replay_;
    uint32_t tick_ = 0;
    std::string checkpoint_;
    float handoff_ = 0.0f;
    float startedAt_ = -1.0f;
    int steps_ = 0;
    int deaths_ = 0;
    uint64_t digest_ = 0;
    bool handed_ = false, reached_ = false, carrying_ = false;
    InputFrame last_;   // the frame stepped last
    InputFrame carry_;  // the replay's direction at the hand-off
};

}  // namespace cosmic
