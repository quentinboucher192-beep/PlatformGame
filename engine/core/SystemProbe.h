#pragma once

// 2.146.1 (docs/PERFORMANCE.md « Mesure de la mémoire »): what asks the system about the memory — the process's memory,
// the heap's summary (HeapSummary on Windows), the heap given back (HeapCompact) — done on a thread of its own, never
// on the main thread: on a PC short of memory, the heap's summary cost the main thread 10 to 56 ms every 5 s (reports
// of the 2.145.2, « Mesure de la mémoire »). The main thread asks (request, post) and reads the last measure finished
// (latest); it never waits for this thread.

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

#include "engine/core/SystemStats.h"

namespace cosmic {

class SystemProbe {
public:
    struct Result {
        sysinfo::Memory memory;
        sysinfo::Heap heap;  // valid only when it was asked (« Surveillance des performances »)
        uint64_t serial = 0;  // 0: nothing measured yet; each measure finished adds one
    };

    SystemProbe() = default;
    ~SystemProbe();
    SystemProbe(const SystemProbe&) = delete;
    SystemProbe& operator=(const SystemProbe&) = delete;

    /// A measure asked (the heap's summary too when `heap`): nothing when one already waits for the thread.
    void request(bool heap);
    /// Work for the probe's thread (a line of the log, the heap given back), after what was asked before it. False when
    /// no thread could be had (the work is then not done: never on the caller's thread).
    bool post(std::function<void()> job);
    /// The last measure finished. Never waits for the thread.
    Result latest() const;
    /// Waits until everything asked so far is done (the tests).
    void drain();

private:
    void loop();
    bool startLocked();

    mutable std::mutex mutex_;
    std::condition_variable wake_, idle_;
    std::deque<std::function<void()>> jobs_;
    bool measureQueued_ = false, stopping_ = false, running_ = false;
    Result last_;
    std::thread thread_;
};

}  // namespace cosmic
