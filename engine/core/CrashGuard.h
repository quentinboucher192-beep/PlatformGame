#pragma once

// Crashes (docs/PERFORMANCE.md): each session of the game keeps a marker file open in the reports'
// folder (« session_<pid>.marker », locked while the game runs). It says which game this is; the
// watchdog notes its hang reports in it; a crash handler writes what it knows at the end of it — with
// only the system's write() on that file already open, nothing allocated:
//   · Windows: SetUnhandledExceptionFilter (the exception, its module and offset, the stack by
//     CaptureStackBackTrace with names from dbghelp when the symbols are there, a small minidump);
//   · Linux: the signals SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT (backtrace(), on its own stack);
//   · everywhere: std::set_terminate (an exception nobody caught: its message).
// A clean exit removes the marker. At the next start, every marker no running game holds becomes a
// crash report (Reports.h): with the crash written in it, or « Le jeu s'est fermé de façon inattendue »
// when nothing could be written (killed, power cut) — and a hang that never ended says so.

#include <optional>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Paths.h"

namespace cosmic::crash {

/// The markers of earlier sessions that ended badly become crash reports in `reportsDir` (and the
/// markers are removed). Returns the reports written.
std::vector<fs::path> collect(const fs::path& reportsDir);
/// This session's marker opened (and locked) in `reportsDir`, the handlers installed.
bool install(const fs::path& reportsDir);
bool installed();
/// A line `key=value` added to the marker (the renderer, once known).
void note(const char* key, const std::string& value);
/// The watchdog wrote a hang report (`file`, its name) / the game recovered from it.
void noteHang(const std::string& file, bool resolved);
/// A clean end: the marker closed and removed.
void finish();

/// The crash report a marker's text gives (tests): nullopt when the marker is not a session's.
/// `markerTime`: when the marker was last written (ISO UTC), the report's date.
std::optional<Json> reportFromMarker(const std::string& text, const std::string& markerTime);
/// A symbol line of a stack as the system wrote it, made readable (demangled, no folder).
std::string cleanFrame(const std::string& line);

}  // namespace cosmic::crash
