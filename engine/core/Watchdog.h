#pragma once

// The watchdog (docs/PERFORMANCE.md): a thread that checks the main thread's heartbeat (the start of
// each frame, perf::Monitor::tick). When no frame has started for `hangSeconds`, the game is
// « bloqué »: onHang is called (on the watchdog's thread: the hang report is written from there,
// the game is never stopped); when the frames come back, onRecover tells how long it lasted.
// A pause of the whole process (the computer asleep, a debugger) is not a hang: when the watchdog
// itself wakes up far too late, it starts counting again from then.

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <thread>

namespace cosmic {

class Watchdog {
public:
    struct Options {
        double hangSeconds = 5.0;
        double pollSeconds = 0.25;
        /// The watchdog woke this much later than asked: the process was paused, not hung.
        double pauseSlackSeconds = 2.0;
    };

    /// The pure rule (tests/test_perf.cpp): one check at `nowNs`, the last beat at `beatNs`.
    struct State {
        bool hung = false;
        uint64_t hungBeat = 0;     // the beat the hang started after
        uint64_t lastCheck = 0;    // the previous check (0: none)
        uint64_t graceFrom = 0;    // counted from here at the earliest (after a pause of the process)
    };
    enum class Event { None, Hang, Recover };
    static Event check(State& s, uint64_t nowNs, uint64_t beatNs, const Options& o);

    using Clock = std::function<uint64_t()>;
    using Beat = std::function<uint64_t()>;
    /// On the watchdog's thread: the main thread stopped at `beatNs` (its last frame).
    std::function<void(uint64_t beatNs, uint64_t nowNs)> onHang;
    /// On the watchdog's thread: frames again after `blockedNs`.
    std::function<void(uint64_t blockedNs)> onRecover;

    ~Watchdog() { stop(); }
    void start(const Options& o, Beat beat, Clock clock);
    void stop();
    bool running() const { return thread_.joinable(); }
    int hangs() const { return hangs_.load(); }

private:
    void loop();

    Options options_;
    Beat beat_;
    Clock clock_;
    std::thread thread_;
    std::mutex mutex_;
    std::condition_variable wake_;
    bool stopping_ = false;
    std::atomic<int> hangs_{0};
};

}  // namespace cosmic
