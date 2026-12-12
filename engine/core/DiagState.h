#pragma once

// 2.132 (docs/PERFORMANCE.md « Ce qu'un rapport contient »): what the game is doing now, kept for the reports in
// fixed buffers (nothing allocated to write it, read without a lock by a crash handler or the watchdog):
//   · the context: the mode (solo, coop, raid, replay, TAS…), the step of the simulation, the bodies of the world,
//     the state of the connection… — a value per key, set by the scenes on the main thread;
//   · the last lines of the log (Log.cpp writes each one here too);
//   · the last steps' inputs (the InputFrame of each player, as the simulation took them).
// A line being written while it is read is skipped (a counter, odd while writing).

#include <cstdint>
#include <string_view>

#include "engine/core/Json.h"

namespace cosmic::diag {

inline constexpr int kContextSlots = 48;  // 2.143: 24 before (the memory's holders added); 2.143.1: 32 before
inline constexpr int kLogLines = 48;
inline constexpr int kInputs = 96;

/// `key` must be a string literal (kept as its pointer). Main thread.
void setContext(const char* key, std::string_view value);
void setContext(const char* key, int64_t value);
/// Removed (a scene left).
void clearContext(const char* key);
/// Each key and value of now, without allocation: `fn(key, value, user)`.
void forEachContext(void (*fn)(const char* key, const char* value, void* user), void* user);
Json contextJson();

/// A line of the log (any thread; Log serializes them).
void noteLogLine(int level, std::string_view text);
/// The kept lines, oldest first: `fn(level, text, user)` (no allocation).
void forEachLogLine(void (*fn)(int level, const char* text, void* user), void* user);
Json logJson();

/// The inputs of a step: `frame` of the simulation, `player`, the InputFrame's bytes (up to 24).
void noteInput(uint64_t frame, int player, const void* bytes, int size);
/// "frame player hex" lines, oldest first (no allocation).
void forEachInput(void (*fn)(uint64_t frame, int player, const char* hex, void* user), void* user);
Json inputsJson();

/// Tests: everything forgotten.
void resetState();

}  // namespace cosmic::diag
