#pragma once

// A slice of a round given to one strategy of the portfolio (docs/TAS.md « Le portefeuille »):
// the best run now, the frames it must keep, until when, and how to give back a faster run.

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <string>
#include <tuple>
#include <vector>

#include "engine/core/Math.h"
#include "game/gameplay/InputFrame.h"

namespace cosmic::tas {

struct Pruner;

/// A variation of what a player does from a savestate of the best run (frames counted from there):
/// the trajectory optimizer's (Trajectory.h), the memory's (Memory.h), an advice's (Advice.h).
struct Maneuver {
    static constexpr int16_t kHeld = 30000;  // a key never let go (until the variation ends)
    int8_t dir = 1;             // the run direction held: +1 right, -1 left
    bool momentum = false;      // the direction let go in the air while faster than a run
    bool fastFall = false;      // Down held while falling after the last jump is let go
    bool drop = false;          // the first press with Down: through a one-way platform
    int16_t slideAt = -1;       // Down pressed on the ground (a slide) at this frame
    int16_t pressAt = -1;       // the first jump press (-1: none)
    int16_t hold = kHeld;       // how long it is held (its height)
    int16_t gap = -1;           // frames between its release and the second press (-1: none)
    int16_t hold2 = kHeld;      // how long the second press is held (its height)
    int8_t key = -1;            // a power's key (an Action), pressed at keyAt for keyHold frames
    int8_t keyX = 0, keyY = 0;  // the direction held when it is pressed
    int16_t keyAt = -1, keyHold = 1;

    /// The frame of the second press (-1: none).
    int secondAt() const { return pressAt >= 0 && hold < kHeld && gap >= 0 ? pressAt + hold + gap : -1; }
    /// The last frame where a key of the variation changes (its decisions are all taken after it).
    int lastDecision() const;
    /// The first frame where it differs from running in its direction.
    int firstDecision() const;
    /// In French, for the log: « saut à +12 tenu 30 images, second appui 5 images après, tenu 18 ».
    std::string describe() const;
    auto tie() const { return std::tuple(dir, momentum, fastFall, drop, slideAt, pressAt, hold, gap, hold2, key, keyX, keyY, keyAt, keyHold); }
    bool operator<(const Maneuver& o) const { return tie() < o.tie(); }
    bool operator==(const Maneuver& o) const { return tie() == o.tie(); }
};

/// 2.104: what an essayeur plays now (the map of ADMINISTRATION › TAS): the anchor point (the best
/// run's clock and Nova's feet there), the variation, the way Nova goes (every `step` frames).
struct LiveTry {
    float clock = 0.0f;
    Vec2 feet;
    Maneuver m;
    std::string power;        // the power of m.key (its id), when one
    std::vector<Vec2> path;
    int step = 4;
    int advice = 0;           // an advice's (its id), 0: the trajectories'
};

/// A thought of the TAS's mind (docs/TAS.md « L'IA du TAS »): what it observed, remembered, decided,
/// gained — never a sentence: a code and its numbers, the game words it in the player's language
/// (game/tas/TasProgress.h, TasThought).
struct Thought {
    std::string kind;        // observe, memory, decide, gain, verify
    std::string code;        // what (TasThought::code)
    std::vector<double> n;   // its numbers
    std::string s;           // its word (a strategy, the powers...)
};

struct Slice {
    std::vector<InputFrame> best;  // the best run now (finishes the category)
    float bestClock = 0.0f;
    size_t keep = 0;               // its first frames stay exactly as they are (a window round)
    int firstSection = 0, lastSection = -1;  // the sections searched (0-based); lastSection < 0: to the exit
    std::chrono::steady_clock::time_point until;
    int threads = 1;
    uint64_t seed = 1;
    const Pruner* pruner = nullptr;  // branch-and-bound (none: nothing pruned)
    std::function<bool()> stopped;   // the search asked to end
    std::function<void(int64_t)> count;  // attempts simulated
    std::function<void(const std::string&)> log;
    /// A faster whole run (from the load, played again by the strategy from the load before):
    /// the search keeps it when it beats its best. Called from the strategy's threads.
    std::function<void(const std::vector<InputFrame>& run, float clock, const std::string& how)> offer;
    /// An early arrival that does not carry to the exit on the best run's rest (Trajectory.h): the
    /// run from the load through the end of section `through` (1-based), `lead` seconds ahead of
    /// the best run there. A branch may commit to it (Branch.h) and search the rest.
    std::function<void(const std::vector<InputFrame>& prefix, size_t through, float lead, const std::string& how)> onLead;
    std::function<void(const Thought&)> think;  // (none: not said)
    /// 2.104: the first essayeur of the slice (its cores are firstWorker, firstWorker + 1…), and what
    /// one of them plays now (`worker`: from 0 in the slice), a few times a second at most.
    int firstWorker = 0;
    std::function<void(int worker, const LiveTry&)> live;
    bool over() const { return (stopped && stopped()) || std::chrono::steady_clock::now() >= until; }
};

}  // namespace cosmic::tas
