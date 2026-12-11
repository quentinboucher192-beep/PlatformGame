#pragma once

// 2.132 (docs/PERFORMANCE.md « Ce qu'un rapport contient »): what every report carries so that a bug can be fixed
// from it alone, read at the moment it is written (any thread):
//   · the build: version, commit, the program's own identity (its PDB's GUID and age, or its build-id);
//   · the memory now, and as it was at the launch and at each report of the session (its history);
//   · the game's context (DiagState.h: mode, step, bodies, connection, settings, resources), the last lines of
//     the log, the last inputs, the tasks that failed (Tasks.h), the modules loaded;
//   · the readable version of a report (a developer's text: summary, stacks, memory, context) and its export.
// Nothing personal: reports::write scrubs every string (the home folder « ~ », the secrets and addresses removed).

#include <optional>
#include <string>

#include "engine/core/Json.h"
#include "engine/core/Paths.h"

namespace cosmic::reports {

/// The build of the game: version, commit, the executable's identity.
Json buildInfo();
/// The memory now, noted in the history (`when`: « lancement », « rapport »…).
Json noteMemory(const char* when);
/// The history of the memory this session (the launch, then each report: the last 16).
Json memoryHistory();
/// Everything above added to `report` (its "memory", "memory_history", "build", "context" completed, "log",
/// "inputs", "worker_exceptions", "modules").
void addDebugInfo(Json& report);

/// A report as a developer reads it (Markdown): its summary, the crash or the hang, the stacks (the main
/// thread's, the other threads', the failed tasks'), the memory, the context, the log, the modules.
std::string toMarkdown(const Json& report);
/// The whole report as text to paste (« Copier le rapport »): its Markdown, then its JSON.
std::string clipboardText(const Json& report);
/// « Exporter »: one .zip next to the report (its JSON, its Markdown, its minidump when there is one).
/// Returns the archive's path.
std::optional<fs::path> exportZip(const fs::path& reportFile);

/// What could tell who the player is or open their account, removed from a text (any report string): a
/// token, a password, a session's secret, an Authorization header, an e-mail address, an IP address.
std::string stripSecrets(const std::string& s);
/// Whether a key of a JSON object names a secret (its value removed): token, password, secret, cookie…
bool secretKey(const std::string& key);

}  // namespace cosmic::reports
