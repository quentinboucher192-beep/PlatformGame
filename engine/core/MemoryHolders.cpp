#include "engine/core/MemoryHolders.h"

#include <mutex>
#include <utility>

namespace cosmic::memory {

namespace {
struct Entry {
    int id = 0;
    Held held;
    std::function<Measure()> measure;
};
std::mutex g_mutex;  // registered from the main thread; a scene may be built by a loading's worker
std::vector<Entry>& entries() {
    static std::vector<Entry> e;
    return e;
}
int g_next = 0;
}  // namespace

int addHolder(const char* key, const char* countKey, std::function<Measure()> measure) {
    std::lock_guard<std::mutex> l(g_mutex);
    Entry e;
    e.id = g_next++;
    e.held.key = key;
    e.held.countKey = countKey;
    e.measure = std::move(measure);
    entries().push_back(std::move(e));
    return entries().back().id;
}

void removeHolder(int id) {
    std::lock_guard<std::mutex> l(g_mutex);
    auto& e = entries();
    for (auto it = e.begin(); it != e.end(); ++it)
        if (it->id == id) {
            e.erase(it);
            return;
        }
}

std::vector<Held> measureHolders() {
    std::vector<std::pair<Held, std::function<Measure()>>> copy;
    {
        std::lock_guard<std::mutex> l(g_mutex);
        for (const Entry& e : entries()) copy.emplace_back(e.held, e.measure);
    }
    // Several holders under one key (two worlds of a raid…): added together.
    std::vector<Held> out;
    for (auto& [h, fn] : copy) {
        const Measure m = fn ? fn() : Measure{};
        bool merged = false;
        for (Held& o : out)
            if (o.key == h.key) {
                o.measure.bytes += m.bytes;
                if (m.count >= 0) o.measure.count = (o.measure.count < 0 ? 0 : o.measure.count) + m.count;
                merged = true;
            }
        if (!merged) {
            Held n = h;
            n.measure = m;
            out.push_back(n);
        }
    }
    return out;
}

}  // namespace cosmic::memory
