#include "engine/core/WorkerResult.h"

#include <exception>
#include <string>

#include "engine/core/Log.h"
#include "engine/core/Perf.h"
#include "engine/core/StackTrace.h"
#include "engine/core/Tasks.h"

namespace cosmic {

namespace {

void tellWorkerFailure(const char* what, const char* type, const char* message) {
    const std::string name = what ? what : "?";
    // Inside the catch (takeIfReady, task::take): the exception being handled gives its readable type
    // (« std::bad_alloc », not typeid's « St9bad_alloc ») and its message, whatever it is (an int thrown too).
    std::string t, m;
    if (std::current_exception()) task::describeCurrent(t, m);
    if (t.empty()) {
        t = type && *type ? stack::readableTypeName(type) : std::string();
        if (t.empty()) t = type && *type ? type : "?";
        m = message ? message : "";
    }
    const std::string detail = t + (m.empty() ? std::string() : " : " + m);
    Log::error("Échec en arrière-plan ({}) : {}", name, detail);
    // A breadcrumb of the next hang or crash report (main thread only; elsewhere the log alone). A crumb
    // holds 80 bytes: the message (« bad allocation », « index 7 »...), else the type; both in the log.
    const std::string shortDetail = m.empty() ? t : m;
    perf::crumb("Échec en arrière-plan : " + name + " (" + shortDetail + ")");
    // 2.132 (Tasks.h): the report of the error avoided, in ADMINISTRATION › Rapports — the task that failed, the
    // type, the message and the stack of the throw (recorded on the worker by COSMIC_ASYNC), the memory, the context.
    if (std::current_exception()) task::reportCaught(what);
}

}  // namespace

void noteWorkerFailure(const char* what, const char* type, const char* message) noexcept {
    try {
        tellWorkerFailure(what, type, message);
    } catch (...) {
        // Out of memory while telling it (the log, the report): the game goes on without them.
    }
}

}  // namespace cosmic
