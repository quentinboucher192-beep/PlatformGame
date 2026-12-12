#include "engine/core/DiagState.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>

namespace cosmic::diag {

namespace {

void copyText(char* dst, size_t cap, std::string_view s) {
    const size_t n = std::min(cap - 1, s.size());
    std::memcpy(dst, s.data(), n);
    dst[n] = '\0';
}

struct ContextSlot {
    std::atomic<const char*> key{nullptr};
    std::atomic<uint32_t> seq{0};
    char value[240] = {};  // 2.143: 239 characters (the largest textures, named with their size)
};
ContextSlot g_context[kContextSlots];

struct LogSlot {
    std::atomic<uint32_t> seq{0};
    int level = 0;
    char text[200] = {};
};
LogSlot g_log[kLogLines];
std::atomic<uint32_t> g_logCount{0};

struct InputSlot {
    std::atomic<uint32_t> seq{0};
    uint64_t frame = 0;
    int player = 0;
    char hex[52] = {};
};
InputSlot g_inputs[kInputs];
std::atomic<uint32_t> g_inputCount{0};

template <typename Slot, typename F>
bool readSlot(const Slot& s, F&& copy) {
    const uint32_t s0 = s.seq.load(std::memory_order_acquire);
    if (s0 & 1u) return false;
    copy();
    std::atomic_thread_fence(std::memory_order_acquire);
    return s.seq.load(std::memory_order_relaxed) == s0;
}

}  // namespace

void setContext(const char* key, std::string_view value) {
    if (!key) return;
    ContextSlot* free = nullptr;
    for (ContextSlot& s : g_context) {
        const char* k = s.key.load(std::memory_order_acquire);
        if (k == key || (k && std::strcmp(k, key) == 0)) {
            s.seq.fetch_add(1, std::memory_order_acq_rel);
            copyText(s.value, sizeof s.value, value);
            s.seq.fetch_add(1, std::memory_order_acq_rel);
            return;
        }
        if (!k && !free) free = &s;
    }
    if (!free) return;
    free->seq.fetch_add(1, std::memory_order_acq_rel);
    copyText(free->value, sizeof free->value, value);
    free->seq.fetch_add(1, std::memory_order_acq_rel);
    free->key.store(key, std::memory_order_release);
}

void setContext(const char* key, int64_t value) {
    char b[32];
    std::snprintf(b, sizeof b, "%lld", static_cast<long long>(value));
    setContext(key, std::string_view(b));
}

void clearContext(const char* key) {
    for (ContextSlot& s : g_context) {
        const char* k = s.key.load(std::memory_order_acquire);
        if (k && (k == key || std::strcmp(k, key) == 0)) s.key.store(nullptr, std::memory_order_release);
    }
}

void forEachContext(void (*fn)(const char*, const char*, void*), void* user) {
    for (const ContextSlot& s : g_context) {
        const char* k = s.key.load(std::memory_order_acquire);
        if (!k) continue;
        char v[sizeof s.value];
        if (readSlot(s, [&] { std::memcpy(v, s.value, sizeof v); })) {
            v[sizeof v - 1] = '\0';
            fn(k, v, user);
        }
    }
}

Json contextJson() {
    Json j = Json::object();
    forEachContext([](const char* k, const char* v, void* u) { (*static_cast<Json*>(u))[k] = v; }, &j);
    return j;
}

void noteLogLine(int level, std::string_view text) {
    const uint32_t n = g_logCount.load(std::memory_order_relaxed);
    LogSlot& s = g_log[n % kLogLines];
    s.seq.fetch_add(1, std::memory_order_acq_rel);
    s.level = level;
    copyText(s.text, sizeof s.text, text);
    s.seq.fetch_add(1, std::memory_order_acq_rel);
    g_logCount.store(n + 1, std::memory_order_release);
}

void forEachLogLine(void (*fn)(int, const char*, void*), void* user) {
    const uint32_t n = g_logCount.load(std::memory_order_acquire);
    const uint32_t count = std::min<uint32_t>(n, kLogLines);
    for (uint32_t i = count; i > 0; --i) {
        const LogSlot& s = g_log[(n - i) % kLogLines];
        char t[sizeof s.text];
        int level = 0;
        if (readSlot(s, [&] {
                std::memcpy(t, s.text, sizeof t);
                level = s.level;
            })) {
            t[sizeof t - 1] = '\0';
            fn(level, t, user);
        }
    }
}

Json logJson() {
    Json a = Json::array();
    forEachLogLine(
        [](int level, const char* t, void* u) {
            static const char* kLevels[] = {"debug", "info", "warning", "error"};
            static_cast<Json*>(u)->push_back({{"level", kLevels[std::clamp(level, 0, 3)]}, {"text", t}});
        },
        &a);
    return a;
}

void noteInput(uint64_t frame, int player, const void* bytes, int size) {
    const uint32_t n = g_inputCount.load(std::memory_order_relaxed);
    InputSlot& s = g_inputs[n % kInputs];
    s.seq.fetch_add(1, std::memory_order_acq_rel);
    s.frame = frame;
    s.player = player;
    static const char* kHex = "0123456789abcdef";
    const auto* b = static_cast<const uint8_t*>(bytes);
    const int count = std::clamp(size, 0, static_cast<int>(sizeof s.hex - 1) / 2);
    for (int i = 0; i < count; ++i) {
        s.hex[2 * i] = kHex[b[i] >> 4];
        s.hex[2 * i + 1] = kHex[b[i] & 15];
    }
    s.hex[2 * count] = '\0';
    s.seq.fetch_add(1, std::memory_order_acq_rel);
    g_inputCount.store(n + 1, std::memory_order_release);
}

void forEachInput(void (*fn)(uint64_t, int, const char*, void*), void* user) {
    const uint32_t n = g_inputCount.load(std::memory_order_acquire);
    const uint32_t count = std::min<uint32_t>(n, kInputs);
    for (uint32_t i = count; i > 0; --i) {
        const InputSlot& s = g_inputs[(n - i) % kInputs];
        char h[sizeof s.hex];
        uint64_t frame = 0;
        int player = 0;
        if (readSlot(s, [&] {
                std::memcpy(h, s.hex, sizeof h);
                frame = s.frame;
                player = s.player;
            })) {
            h[sizeof h - 1] = '\0';
            fn(frame, player, h, user);
        }
    }
}

Json inputsJson() {
    Json a = Json::array();
    forEachInput([](uint64_t f, int p, const char* h, void* u) { static_cast<Json*>(u)->push_back({{"frame", f}, {"player", p}, {"bytes", h}}); }, &a);
    return a;
}

void resetState() {
    for (ContextSlot& s : g_context) s.key.store(nullptr);
    g_logCount = 0;
    g_inputCount = 0;
}

}  // namespace cosmic::diag
