#pragma once
// 2.143.1 (docs/PERFORMANCE.md « Écritures sans à-coup »): the files the game's writing threads still have to write
// (FileUtil::writeTextAtomicSoon: the saves, the settings; the online answers kept on disk: OnlineCache), counted for
// the screens that show it (ADMINISTRATION: « Enregistrement sur le disque… »). Any thread.

#include <cstddef>

namespace cosmic::backgroundwrites {

/// A file is now waiting for its writing thread.
void queued();
/// A waiting file was written (or could not be: told in the log).
void written();
/// How many are waiting now.
size_t pending();

}  // namespace cosmic::backgroundwrites
