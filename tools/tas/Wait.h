#pragma once

// 2.117 (docs/TAS.md « Les attentes devant un mécanisme »): where the best run WAITS before a mechanism. Its progress
// along the route stalls while a passage ahead stays closed — a receptor not lit, a lever not pulled, an arena not
// cleared, a door — or until it boards a moving platform; read from the world as the run plays (the doors open or
// closed, what each one is opened by in the level, the arenas fighting, the platform under Nova's feet), never from a
// level's name. Measured on sylvanox_01: the best run of a training stood 6 s before the door o171, then fired the wave
// at the receptor o172 that opens it; the runs that fire at once are 4 to 6 s faster, and whether a training found that
// was luck.
//
// For a wait that a key acts on (a receptor: a power that lights it, fired or charged then let go, facing either way; a
// lever: Interact), the earliest frames of the best run where pressing it there does open the passage — the best run's
// other inputs kept as they are (probeEarliest) — and the candidates built from them (waitCandidates): the best run
// with that press, its wait skipped (its rest taken up after the passage opened, in the same world: the same
// milestones, Nova at the same place and speed). A candidate whose rest finishes sooner is a faster run; otherwise it is
// a way through the wait's section that a search of that section starts from (SearchOptions::waitLeads).
//
// Deterministic, generic. Tool code only: nothing of the simulation changes.

#include <cstdint>
#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "game/gameplay/InputFrame.h"

namespace cosmic::tas {

class Sim;
struct RunStudy;

/// A key pressed over the best run's own inputs (a power's, Interact): when, toward where, how long.
struct WaitPress {
    size_t at = 0;            // the best run's frame where it is pressed
    int8_t key = -1;          // an Action
    int8_t dirX = 0, dirY = 0;  // the direction held when it acts (pressed; a charged power: let go)
    int16_t hold = 1;         // the frames it is held (a charged power: its charge)
    std::string power;        // the power of `key` (its id; empty: Interact)
    size_t opens = 0;         // the frame the passage opened (from the load)
};

struct MechanismWait {
    enum class Kind : uint8_t { Receptor, Lever, Arena, Platform, Door };
    static constexpr size_t kNone = static_cast<size_t>(-1);
    Kind kind = Kind::Door;
    std::string mechanism;  // its object: the receptor, the lever, the arena, the platform (the door when nothing opens it)
    std::string door;       // the passage that stays closed (a door; empty for a platform)
    int section = 0;        // 0-based
    size_t from = 0;        // the best run's frame where its progress stalls
    size_t to = 0;          // ...where it goes on (past the stall)
    size_t acts = kNone;    // ...where the mechanism acted (the door opened, the platform boarded)
    float clockFrom = 0.0f, clockTo = 0.0f, clockActs = 0.0f;
    float seconds = 0.0f;   // the clock from `from` to `to`: the time the run stands there
    Vec2 feet;              // Nova where it stalls
    Vec2 at;                // the mechanism (the center of its box)
    /// probeEarliest: every key that opens the passage earlier, each at its earliest frame (the earliest first).
    std::vector<WaitPress> ways;
    bool probed = false;
    /// A key may act on it (a receptor, a lever): the probe and the candidates.
    bool actionable() const { return (kind == Kind::Receptor || kind == Kind::Lever) && !door.empty(); }
    /// For the log: « récepteur o172 (porte o171) ».
    std::string describe() const;
    /// The same wait on another best run (the same mechanism in the same section).
    std::string key() const { return std::to_string(section) + ":" + mechanism + ":" + door; }
};

struct WaitOptions {
    float minSeconds = 0.75f;  // a stall shorter than this is no wait
    float stallPx = 24.0f;     // the progress within this much of where it stalled: still stalled
};

/// What the waits of a run need of it, frame by frame (from the load to its exit).
struct WaitStudy {
    std::vector<MechanismWait> waits;  // the longest first
    std::vector<int16_t> milestones;   // Progress::milestones after i frames
};

/// The waits of `run` (studied from the load: `g`, which finishes), the longest first.
WaitStudy studyWaits(Sim& sim, const std::vector<InputFrame>& run, const RunStudy& g, const WaitOptions& o = {});

/// An actionable wait (MechanismWait::actionable): the earliest frame of `run`, from where Nova nears the mechanism to
/// where it acted in the run, at which each key (the powers carried that are not passive, Interact) pressed over the
/// run's inputs — toward the mechanism and away from it; a charged power held for its least and its full charge — opens
/// the passage sooner. Fills `w.ways` (the earliest first). `steps`: frames simulated (counted). False: none does.
bool probeEarliest(Sim& sim, const std::vector<InputFrame>& run, const RunStudy& g, MechanismWait& w, int64_t* steps = nullptr);

/// A candidate of a wait: the run with one of its ways pressed (at its earliest frame, or a few frames later), then,
/// near where the run began to wait, its rest taken up from the run's frame after the passage opened where Nova is
/// nearest to her state (the same milestones).
struct WaitCandidate {
    std::vector<InputFrame> frames;  // from the load: the press, then the run's rest (to its exit)
    WaitPress press;
    size_t switchAt = 0, joinAt = 0;  // its frame where the rest is taken up, and the run's frame it takes up (0, 0: the
                                      // press alone, the run's inputs after it as they are)
    int pause = 0;                    // frames Nova stands still before the rest is taken up (its moving elements met later)
    float lead = 0.0f;                // (joinAt - switchAt - pause) / 120: s ahead of the run there
    float clock = -1.0f;              // it finishes the category sooner than the run: its clock (else negative)
};
/// At most `count` candidates: those that finish sooner first (the fastest first), then the two joins with the largest
/// leads, then that join after a few pauses (0.4, 0.8, 1.6, 3.2 s: what follows met at other moments of its cycles; and
/// the shortest pause after which the run's rest still finishes sooner, a faster run), then the two earliest presses
/// alone.
std::vector<WaitCandidate> waitCandidates(Sim& sim, const RunStudy& g, const WaitStudy& study, const MechanismWait& w, size_t count,
                                          int64_t* steps = nullptr);

/// The run with `p` pressed over its inputs (the presses and releases recomputed around it).
std::vector<InputFrame> withPress(const std::vector<InputFrame>& run, const WaitPress& p);

}  // namespace cosmic::tas
