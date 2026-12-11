#include "engine/core/Tasks.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <mutex>
#include <sstream>
#include <thread>
#include <typeinfo>

#include "engine/core/CrashGuard.h"
#include "engine/core/Log.h"
#include "engine/core/Perf.h"
#include "engine/core/ReportExtras.h"
#include "engine/core/Reports.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#if defined(__GNUG__) && !defined(_MSC_VER)
#include <cxxabi.h>
#endif

namespace cosmic::task {

namespace detail {
/// The last exception thrown on this thread: its stack and its type (Windows: the vectored handler; Linux: the throw
/// function's hook, ThrowHook.cpp).
struct LastThrow {
    stack::Raw raw;
    const char* type = nullptr;  // decorated (MSVC) or mangled (Itanium) name, from the program's own records
    uint64_t serial = 0;
};
thread_local LastThrow t_last;
thread_local uint64_t t_serial = 0;

void noteThrow(const char* typeName, int skip) {
    t_last.raw.count = stack::capture(t_last.raw.frames, stack::kMaxFrames, skip + 1);
    t_last.type = typeName;
    t_last.serial = ++t_serial;
}
}  // namespace detail

namespace {

std::mutex g_mutex;
std::vector<Failure> g_failures;
size_t g_total = 0;
constexpr size_t kKeep = 16;

std::string threadId() {
    std::ostringstream os;
    os << std::this_thread::get_id();
    return os.str();
}

std::string baseName(const char* file) {
    std::string s = file ? file : "?";
    const size_t slash = s.find_last_of("/\\");
    return slash == std::string::npos ? s : s.substr(slash + 1);
}

#ifdef _WIN32
LONG WINAPI onFirstChance(EXCEPTION_POINTERS* ep) {
    if (!ep || !ep->ExceptionRecord || ep->ExceptionRecord->ExceptionCode != 0xE06D7363) return EXCEPTION_CONTINUE_SEARCH;
    const void* obj = nullptr;
    const char* type = stack::cppExceptionType(ep->ExceptionRecord, &obj);
    if (!type) return EXCEPTION_CONTINUE_SEARCH;  // a rethrow (throw;): the first throw's stack stays
    detail::noteThrow(type, 1);
    return EXCEPTION_CONTINUE_SEARCH;
}
#endif

}  // namespace

void describeCurrent(std::string& type, std::string& what) {
    type.clear();
    what.clear();
    std::exception_ptr e = std::current_exception();
    if (!e) return;
    try {
        std::rethrow_exception(e);
    } catch (const std::exception& x) {
        type = stack::readableTypeName(typeid(x).name());
        what = x.what();
    } catch (const std::string& s) {
        type = "std::string";
        what = s;
    } catch (const char* s) {
        type = "const char*";
        what = s ? s : "";
    } catch (...) {
#if defined(__GNUG__) && !defined(_MSC_VER)
        if (const std::type_info* t = abi::__cxa_current_exception_type()) type = stack::readableTypeName(t->name());
#endif
        if (type.empty()) type = "exception inconnue";
    }
    // MSVC's typeid names read "class std::bad_alloc".
    for (const char* p : {"class ", "struct "})
        if (type.rfind(p, 0) == 0) type = type.substr(std::char_traits<char>::length(p));
}

void noteFailure(const char* file, int line) {
    Failure f;
    f.task = baseName(file) + ":" + std::to_string(line);
    describeCurrent(f.type, f.what);
    f.thread = threadId();
    f.at = reports::nowIso();
    const detail::LastThrow& last = detail::t_last;
    // The last throw of this thread is this exception's only when their types agree (an exception thrown and
    // caught earlier in the task, then another one the hook did not see, would give a wrong place).
    if (last.raw.count > 0 && last.type && stack::readableTypeName(last.type) == f.type) {
        f.stack = stack::symbolize(last.raw);
        f.throwSite = true;
    } else {
        stack::Raw here;
        here.count = stack::capture(here.frames, stack::kMaxFrames, 1);
        f.stack = stack::symbolize(here);
    }
    detail::t_last.raw.count = 0;  // used: a later failure on this thread takes its own
    Log::error("Erreur dans une tâche de fond ({}, fil {}) : {} — {}", f.task, f.thread, f.type, f.what);
    // In this session's marker: a crash that follows (get() on the main thread) names this task.
    crash::note("worker_exception", f.task + " | " + f.thread + " | " + f.type + " | " + f.what);
    for (size_t i = 0; i < std::min<size_t>(f.stack.size(), 24); ++i) crash::note("worker_frame", stack::describe(f.stack[i]));
    std::lock_guard lock(g_mutex);
    g_failures.push_back(std::move(f));
    if (g_failures.size() > kKeep) g_failures.erase(g_failures.begin());
    ++g_total;
}

void noteFailureQuietly(const char* file, int line) noexcept {
    try {
        noteFailure(file, line);
    } catch (...) {
        // No memory left even to record it: the thread ends all the same, the game goes on.
    }
}

std::vector<Failure> failures() {
    std::lock_guard lock(g_mutex);
    return g_failures;
}

size_t failureCount() {
    std::lock_guard lock(g_mutex);
    return g_total;
}

Json toJson(const Failure& f) {
    return {{"task", f.task}, {"type", f.type},     {"what", f.what},           {"thread", f.thread},
            {"at", f.at},     {"throw_site", f.throwSite}, {"stack", stack::toJson(f.stack)}};
}

#if defined(__linux__) && defined(__GLIBC__) && !defined(COSMIC_NO_THROW_HOOK)
namespace detail {
bool throwHookLinked();
}
namespace {
bool g_throwHook = false;
}
#endif

void installThrowStacks() {
    static std::once_flag once;
    std::call_once(once, [] {
#ifdef _WIN32
        AddVectoredExceptionHandler(1, onFirstChance);
#endif
#if defined(__linux__) && defined(__GLIBC__) && !defined(COSMIC_NO_THROW_HOOK)
        // Linux: ThrowHook.cpp replaces the throw function itself (nothing to install; named here so that it is linked).
        g_throwHook = detail::throwHookLinked();
#endif
    });
}

namespace {
std::atomic<int> g_reportsWritten{0};
}

void resetReportCount() { g_reportsWritten = 0; }

std::string reportCaught(const char* what) {
    std::string type, message;
    describeCurrent(type, message);
    const std::string goesOn = what ? what : "";
    // Told in the log by noteWorkerFailure (WorkerResult.cpp), which calls this.
    if (g_reportsWritten.fetch_add(1) >= 5) return {};  // a task failing again and again: its first reports are enough
    // Its record (run() noted it on the worker): the last failure of this type.
    std::optional<Failure> f;
    for (const Failure& x : failures())
        if (x.type == type && x.what == message) f = x;
    // The type and the message apart (« · »), as in a crash's summary: technical words, shown as they are.
    std::string summary = "Erreur rattrapée dans une tâche de fond";
    summary += " · " + type + (message.empty() ? std::string() : " : " + message);
    if (f) summary += " · tâche " + f->task;
    Json j = reports::header(reports::Kind::Crash, summary);
    j["trigger"] = "worker_exception";
    j["crash"] = {{"kind", "worker_exception"},
                  {"code", "EXCEPTION_CPP"},
                  {"description", "exception d'une tâche de fond, rattrapée : le jeu a continué"},
                  {"cpp_type", type},
                  {"message", message},
                  {"recovered", true},
                  {"without", goesOn}};
    if (f) {
        j["crash"]["task"] = f->task;
        j["crash"]["thread"] = f->thread;
        Json stackLines = Json::array();
        for (const stack::Frame& fr : f->stack) stackLines.push_back(stack::describe(fr));
        j["stack"] = stackLines;
    } else {
        stack::Raw here;
        here.count = stack::capture(here.frames, stack::kMaxFrames, 1);
        Json stackLines = Json::array();
        for (const stack::Frame& fr : stack::symbolize(here)) stackLines.push_back(stack::describe(fr));
        j["stack"] = stackLines;
    }
    j["dump"] = false;
    reports::addDebugInfo(j);
    perf::Label scene, level;
    perf::monitor().readContext(scene, level);
    j["context"]["scene"] = std::string(scene.view());
    j["context"]["level"] = std::string(level.view());
    const auto file = reports::write(j);
    return file ? Paths::toUtf8(file->filename()) : std::string();
}

}  // namespace cosmic::task
