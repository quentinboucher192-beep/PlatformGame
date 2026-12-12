#include "engine/core/SystemProbe.h"

#include <exception>

#include "engine/core/Log.h"
#include "engine/core/Tasks.h"

namespace cosmic {

SystemProbe::~SystemProbe() {
    {
        std::lock_guard lock(mutex_);
        stopping_ = true;
        jobs_.clear();  // what was not started yet is dropped: the game is closing
    }
    wake_.notify_all();
    if (thread_.joinable()) thread_.join();
}

bool SystemProbe::startLocked() {
    if (thread_.joinable()) return true;
    try {
        thread_ = std::thread(COSMIC_THREAD_BODY([this] { loop(); }));
        return true;
    } catch (const std::exception& e) {  // no thread to be had: no measure (never on the main thread)
        Log::warn("Mesure de la mémoire indisponible : {}", e.what());
        return false;
    }
}

void SystemProbe::request(bool heap) {
    {
        std::lock_guard lock(mutex_);
        if (measureQueued_ || stopping_ || !startLocked()) return;
        measureQueued_ = true;
        jobs_.push_back([this, heap] {
            {
                std::lock_guard l(mutex_);
                measureQueued_ = false;  // from here a new request waits behind this one (never lost to a throw)
            }
            Result r;
            r.memory = sysinfo::memory();
            if (heap) r.heap = sysinfo::heap();
            std::lock_guard l(mutex_);
            r.serial = last_.serial + 1;
            last_ = r;
        });
    }
    wake_.notify_one();
}

bool SystemProbe::post(std::function<void()> job) {
    {
        std::lock_guard lock(mutex_);
        if (stopping_ || !startLocked()) return false;
        jobs_.push_back(std::move(job));
    }
    wake_.notify_one();
    return true;
}

SystemProbe::Result SystemProbe::latest() const {
    std::lock_guard lock(mutex_);
    return last_;
}

void SystemProbe::drain() {
    std::unique_lock lock(mutex_);
    idle_.wait(lock, [this] { return (jobs_.empty() && !running_) || stopping_; });
}

void SystemProbe::loop() {
    std::unique_lock lock(mutex_);
    while (true) {
        wake_.wait(lock, [this] { return stopping_ || !jobs_.empty(); });
        if (stopping_) break;
        std::function<void()> job = std::move(jobs_.front());
        jobs_.pop_front();
        running_ = true;
        lock.unlock();
        try {
            job();
        } catch (...) {
            task::noteFailureQuietly(__FILE__, __LINE__);  // a measure lost, the thread kept
        }
        lock.lock();
        running_ = false;
        if (jobs_.empty()) idle_.notify_all();
    }
    running_ = false;
    idle_.notify_all();
}

}  // namespace cosmic
