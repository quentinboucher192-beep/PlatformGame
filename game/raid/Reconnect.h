#pragma once

// 2.74 (raids, phase 7, docs/RAIDS.md §15): what a raid instance's game does when its link to the
// relay dies (no END from the relay: a network cut, the relay's object restarted). The relay keeps
// the player's seat 60 s, so the game connects again by itself during those 60 s: attempts at
// once, then after 1, 2, 4 and 8 s, then every 8 s. Each attempt is a return like any other (the
// history replayed off the main thread, then REJOIN). After 60 s the seat is free: the game stops
// and says so. Display and network only: nothing of it touches the simulation.

#include <cstdint>
#include <string>

namespace cosmic::raid {

/// 2.142 (docs/RAIDS.md §15, « Retour sans attente ni rembobinage »): the catch-up of a game that comes back into a
/// game under way (a return after a lost link, a late join, an invited player of a test, a spectator). Before, its
/// worker stopped as soon as it had played what had come so far, while the relay's history was still arriving: the
/// game said CATCHUP_DONE far behind, played the rest ON SCREEN (the game « rembobinée en accéléré »), and the relay
/// waited for its inputs from its step of return: every player of the instance stood still meanwhile. Now:
/// * the worker (off the main thread) stops only once the whole history is here and nothing more behind it
///   (NetCoopLink::settled: the steps given meanwhile, on their way over a slow link, too) and played: what comes after
///   is the live game;
/// * a worker done while the game is still far behind (the history went on arriving) plays again, off the screen;
/// * CATCHUP_DONE goes only once the game steps at the live edge (within half its input delay of the last step come,
///   nothing more on its way): its inputs reach the relay in time from the step of return it chooses (the relay's
///   next step + the delay + 1), nobody waits for it. Until then it is absent for everyone (standby frames: its
///   character waits where it was), as the relay already decided.
/// Display and network only: the frames played are the relay's, the same on every computer.
namespace catchup {
/// The worker's catch-up is over: the history whole, nothing more behind it, and played (within 2 steps of what came).
inline bool over(uint32_t tick, uint32_t available, bool settled) { return settled && tick + 2 >= available; }
/// The steps a game may still have to play on screen after its catch-up (1 s of the game): beyond, off the screen again.
constexpr uint32_t kMaxShownBehind = 120;
/// Once the worker is done: still so far behind that the rest is played off the main thread again.
inline bool stillBehind(uint32_t tick, uint32_t available) { return available > tick + kMaxShownBehind; }
/// How far behind the last step come a returning game may say its return: half its input delay (2 steps at least),
/// the other half for the round trip of its first input.
inline uint32_t liveGap(int inputDelay) { return inputDelay >= 4 ? static_cast<uint32_t>(inputDelay / 2) : 2u; }
/// The game steps at the live edge: its return can be said (CATCHUP_DONE), its inputs reach the relay in time.
inline bool live(uint32_t tick, uint32_t available, int inputDelay) { return available <= tick + liveGap(inputDelay); }
/// The steps RaidGameScene plays in one image (its budget aside): 4 when far behind (as before 2.142), 2 for a game
/// whose return waits a few steps from the live edge (never more than a few images), else 1.
inline int pace(uint32_t tick, uint32_t available, int inputDelay, bool returning) {
    if (available > tick + static_cast<uint32_t>(inputDelay > 0 ? inputDelay : 0) + 6u) return 4;
    return returning && !live(tick, available, inputDelay) ? 2 : 1;
}
}  // namespace catchup

class Reconnect {
public:
    /// The relay frees a seat absent this long.
    static constexpr float kWindow = 60.0f;
    /// The longest wait between two attempts.
    static constexpr float kMaxBackoff = 8.0f;

    /// The link died at `now` (seconds): the window opens (a second loss during it keeps it).
    void lost(float now);
    /// The game is back in the instance (the relay's GO came again): the window closes.
    void back();
    bool active() const { return active_; }
    /// True once when an attempt is due at `now` (the first one at once).
    bool due(float now);
    /// The attempt failed (refused before its GO, or no connection): the next one waits more.
    void failed(float now);
    /// 60 s have passed since the link died: the seat is free, the game stops.
    bool expired(float now) const { return active_ && now - since_ >= kWindow; }
    int attempts() const { return attempts_; }
    /// Seconds before the seat is freed (0 once expired).
    float remaining(float now) const;
    /// What the player reads while it connects again (French).
    std::string message(float now) const;
    /// What the player reads when it gave up (French).
    static std::string gaveUp();

private:
    bool active_ = false;
    float since_ = 0.0f;
    float nextAt_ = 0.0f;
    int attempts_ = 0;
    bool waiting_ = false;  // an attempt is under way (its GO, or its failure, not known yet)
};

}  // namespace cosmic::raid
