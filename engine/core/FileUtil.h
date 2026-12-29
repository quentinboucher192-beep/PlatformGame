#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Paths.h"

namespace cosmic {

namespace FileUtil {

std::optional<std::string> readText(const fs::path& path);
std::optional<std::vector<uint8_t>> readBinary(const fs::path& path);

/// Writes through a temporary file then renames it, so a crash never leaves a
/// half-written save behind.
bool writeTextAtomic(const fs::path& path, const std::string& content);
bool writeBinary(const fs::path& path, const std::vector<uint8_t>& data);

/// 2.143.1 (docs/PERFORMANCE.md « Écritures sans à-coup »): the saves (SaveFile), the settings and the small files of
/// Cosmic Online written by a thread of their own instead of the main thread (a PC whose antivirus reads each file
/// written spent 120 to 1 700 ms of a frame there), still through a temporary file then a rename. The last content asked
/// for a file wins (an older one not written yet is dropped); readText / readBinary / loadJson of a file waiting read
/// that content. Only once setWriteBehind(true) (the game, not the checks nor the tests) and from the main thread;
/// else written at once. Returns false only when written at once and it failed.
bool writeTextAtomicSoon(const fs::path& path, std::string content);
/// 2.237: saveJson the same way (the small files Cosmic Online gives back at each start: 0,75 s of one frame on a PC
/// whose antivirus reads each file written, a report of 2.234.0).
bool saveJsonSoon(const fs::path& path, const Json& j, int indent = 2);
void setWriteBehind(bool on);
bool writeBehind();
/// Every write asked for done (the end of the game; tests). Returns how many were waiting.
size_t flushWrites();
size_t pendingWrites();

/// 2.165 (ADMINISTRATION › « Aperçu : tout débloqué »): the writes of files under `dir` are skipped (and reported done)
/// until called again with an empty path; every write waiting is done first. `frozen` tells whether `path` is skipped.
void freezeWritesUnder(const fs::path& dir);
bool frozen(const fs::path& path);

/// Parses a JSON file. Logs and returns nullopt on I/O or syntax errors.
std::optional<Json> loadJson(const fs::path& path);
/// The same for a file that may normally be absent (an optional part of a catalogue): nullopt, without a word in the
/// log, when there is no such file; a file there but unreadable or malformed is still logged.
std::optional<Json> loadJsonIfExists(const fs::path& path);
bool saveJson(const fs::path& path, const Json& j, int indent = 2);

bool exists(const fs::path& path);
std::string extensionLower(const fs::path& path);

/// Lowercase ASCII identifier made of [a-z0-9_] (used for ids, file names).
std::string slugify(const std::string& text);

/// Current local date-time as "YYYY-MM-DD HH:MM".
std::string nowString();

}  // namespace FileUtil

}  // namespace cosmic
