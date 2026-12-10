#include "engine/core/WorkerResult.h"

#include <string>

#include "engine/core/Log.h"
#include "engine/core/Perf.h"

namespace cosmic {

void noteWorkerFailure(const char* what, const char* type, const char* message) {
    const std::string name = what ? what : "?";
    const std::string detail = std::string(type ? type : "?") + (message && *message ? std::string(" : ") + message : std::string());
    Log::error("Échec en arrière-plan ({}) : {}", name, detail);
    // A breadcrumb of the next hang or crash report (main thread only; elsewhere the log alone). A crumb
    // holds 80 bytes: the message (« bad allocation », « index 7 »...), else the type; both in the log.
    const std::string shortDetail = message && *message ? message : (type ? type : "?");
    perf::crumb("Échec en arrière-plan : " + name + " (" + shortDetail + ")");
}

}  // namespace cosmic
