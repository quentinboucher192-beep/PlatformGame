#pragma once

// Crashes (docs/PERFORMANCE.md): each session of the game keeps a marker file open in the reports'
// folder (« session_<pid>.marker », locked while the game runs). It says which game this is; the
// watchdog notes its hang reports in it; a crash handler writes what it knows at the end of it — with
// only the system's write() on that file already open, nothing allocated:
//   · Windows: SetUnhandledExceptionFilter — the exception, its module and offset; an access violation's
//     kind (read, write, execute) and address (« pointeur nul »); a C++ exception's type and message read from
//     its throw record; the registers; the stack unwound from the faulting context, then every other thread's
//     (each suspended the time to read it), named by dbghelp with files and lines (the PDB next to the game);
//     the memory; a minidump written by a thread of its own (all threads, the memory they point to, the modules,
//     the handles), its error (GetLastError) when it fails;
//   · Linux: the signals SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT (on its own stack): the fault's address and
//     kind, the registers, the stack with each module's offset (addr2line), the main thread's when another one
//     crashed;
//   · everywhere: std::set_terminate (an exception nobody caught: its type and message), the game's context,
//     the last lines of the log, the breadcrumbs, the last inputs, the tasks that failed (Tasks.h) — 2.132.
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
/// 2.132: the modules loaded now (name, base, size, build identity) noted in the marker (again once the
/// window and its drivers are there).
void noteModules();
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
