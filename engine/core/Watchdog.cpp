#include "engine/core/Watchdog.h"

#include <algorithm>
#include <chrono>
#include <exception>

#include "engine/core/Log.h"
#include "engine/core/Tasks.h"

namespace cosmic {

Watchdog::Event Watchdog::check(State& s, uint64_t nowNs, uint64_t beatNs, const Options& o) {
    const uint64_t hangNs = static_cast<uint64_t>(o.hangSeconds * 1e9);
    const uint64_t slackNs = static_cast<uint64_t>((o.pollSeconds + o.pauseSlackSeconds) * 1e9);
    // Woken far too late: the whole process was paused (asleep, a debugger): count from now.
    if (s.lastCheck != 0 && nowNs > s.lastCheck && nowNs - s.lastCheck > slackNs) s.graceFrom = nowNs;
    s.lastCheck = nowNs;
    if (s.hung) {
        if (beatNs != s.hungBeat) {
            s.hung = false;
            return Event::Recover;
        }
        return Event::None;
    }
    if (beatNs == 0) return Event::None;  // no frame yet: the game is starting
    const uint64_t from = std::max(beatNs, s.graceFrom);
    if (nowNs > from && nowNs - from >= hangNs) {
        s.hung = true;
        s.hungBeat = beatNs;
        return Event::Hang;
    }
    return Event::None;
}

void Watchdog::start(const Options& o, Beat beat, Clock clock) {
    stop();
    options_ = o;
    beat_ = std::move(beat);
    clock_ = std::move(clock);
    {
        std::lock_guard lock(mutex_);
        stopping_ = false;
    }
    try {
        thread_ = std::thread(COSMIC_THREAD_BODY([this] { loop(); }));
    } catch (const std::exception& e) {  // no thread to be had: the game runs without its hang watch
        Log::warn("Surveillance des blocages indisponible : {}", e.what());
    }
}

void Watchdog::stop() {
    if (!thread_.joinable()) return;
    {
        std::lock_guard lock(mutex_);
        stopping_ = true;
    }
    wake_.notify_all();
    thread_.join();
}

void Watchdog::loop() {
    State s;
    uint64_t hangBeat = 0;
    const auto period = std::chrono::nanoseconds(static_cast<int64_t>(options_.pollSeconds * 1e9));
    std::unique_lock lock(mutex_);
    while (!stopping_) {
        wake_.wait_for(lock, period, [this] { return stopping_; });
        if (stopping_) break;
        const uint64_t now = clock_(), beat = beat_();
        const Event e = check(s, now, beat, options_);
        if (e == Event::None) continue;
        lock.unlock();  // the callbacks write files: never under the lock stop() takes
        try {
            if (e == Event::Hang) {
                ++hangs_;
                hangBeat = beat;
                if (onHang) onHang(beat, now);
            } else if (onRecover) {
                const uint64_t back = beat_();
                onRecover(back > hangBeat ? back - hangBeat : now - hangBeat);
            }
        } catch (...) {  // a report that could not be written (out of memory, disk full): the watch goes on
            task::noteFailureQuietly(__FILE__, __LINE__);
        }
        lock.lock();
    }
}

}  // namespace cosmic
