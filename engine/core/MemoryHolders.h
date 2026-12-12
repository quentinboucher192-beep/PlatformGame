#pragma once

// 2.143.1 (docs/PERFORMANCE.md « Mémoire et chargements »): the holders of memory the engine does not know (the online
// answers kept, the worlds of a raid, the replays…) tell the reports what they weigh. Each registers a key of the
// game's context (DiagState.h: a string literal, « online_cache_mb ») and a function measuring it now, called once a
// second on the main thread by Application::publishDiagnostics(); the value is written in Mo (and its count, if any).

#include <cstdint>
#include <functional>
#include <vector>

namespace cosmic::memory {

struct Measure {
    uint64_t bytes = 0;
    int64_t count = -1;  // -1: none
};

/// Registered until remove(id) (main thread). `key` and `countKey` (nullptr: none) are string literals.
int addHolder(const char* key, const char* countKey, std::function<Measure()> measure);
void removeHolder(int id);

struct Held {
    const char* key = nullptr;
    const char* countKey = nullptr;
    Measure measure;
};
/// Every holder measured now (main thread).
std::vector<Held> measureHolders();

/// A holder for the time an object lives (RAII): registered at once, removed with it.
class HolderScope {
public:
    HolderScope() = default;
    HolderScope(const char* key, const char* countKey, std::function<Measure()> measure) : id_(addHolder(key, countKey, std::move(measure))) {}
    ~HolderScope() {
        if (id_ >= 0) removeHolder(id_);
    }
    HolderScope(const HolderScope&) = delete;
    HolderScope& operator=(const HolderScope&) = delete;
    HolderScope(HolderScope&& o) noexcept : id_(o.id_) { o.id_ = -1; }
    HolderScope& operator=(HolderScope&& o) noexcept {
        if (this != &o) {
            if (id_ >= 0) removeHolder(id_);
            id_ = o.id_;
            o.id_ = -1;
        }
        return *this;
    }

private:
    int id_ = -1;
};

}  // namespace cosmic::memory
