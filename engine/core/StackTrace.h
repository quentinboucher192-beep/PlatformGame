#pragma once

// 2.132 (docs/PERFORMANCE.md « Ce qu'un rapport contient »): the stacks of the reports, readable by whoever fixes
// the bug from the report alone (nothing else to go on):
//   · a frame: its function (demangled, lambdas included), its source file and line when the symbols are there
//     (Windows: dbghelp with CosmicPlatformer.pdb installed next to the game; Linux: the names the program
//     exports, -rdynamic), always its module and the offset in it (« CosmicPlatformer.exe+0x1a2b3 »: WinDbg, or
//     `addr2line -f -C -e CosmicPlatformer 0x1a2b3`), and the modules' identities (Windows: the TimeDateStamp,
//     the PDB's GUID and age; Linux: the build-id) to find the very same build again;
//   · the main thread's stack taken from another thread (the watchdog, while the game is stuck): Windows
//     SuspendThread + GetThreadContext + unwinding (nothing allocated while it is suspended); Linux a signal to
//     the main thread whose handler records its backtrace; its registers too.

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "engine/core/Json.h"

namespace cosmic::stack {

inline constexpr int kMaxFrames = 64;

/// The addresses of a stack (no allocation to take them).
struct Raw {
    void* frames[kMaxFrames] = {};
    int count = 0;
};

/// The calling thread's stack; `skip`: the innermost frames left out (the callers of capture). No allocation.
int capture(void** out, int max, int skip = 0);

/// A frame made readable.
struct Frame {
    uint64_t address = 0;
    std::string module;       // its file name (no folder)
    uint64_t moduleBase = 0;
    uint64_t offset = 0;      // address - module base (the RVA)
    std::string function;     // "" when unknown
    uint64_t functionOffset = 0;
    std::string file;         // the source file (no folder), "" when unknown
    int line = 0;
};
/// Names, files and lines of `frames` (the first is the innermost). Allocates: never inside a crash handler.
std::vector<Frame> symbolize(void* const* frames, int n);
std::vector<Frame> symbolize(const Raw& raw);
/// "cosmic::GameScene::update(float) · GameScene.cpp:1841 · CosmicPlatformer.exe+0x1a2b3".
std::string describe(const Frame& f);
Json toJson(const Frame& f);
Json toJson(const std::vector<Frame>& frames);

/// A module of the process and what identifies its build.
struct Module {
    std::string name;  // file name
    uint64_t base = 0, size = 0;
    uint32_t timeDateStamp = 0;  // Windows: the link time written in the image
    std::string pdbName;         // Windows: the program database it was built with (file name)
    std::string pdbGuid;         // Windows: its signature ("{GUID}") and age: the PDB that matches exactly
    uint32_t pdbAge = 0;
    std::string buildId;         // Linux: the GNU build-id (hex)
    std::string version;         // Windows: the file version, when it has one
};
std::vector<Module> modules();
Json toJson(const Module& m);
/// The module that holds `address` (its name and base), from `mods`.
const Module* moduleOf(const std::vector<Module>& mods, uint64_t address);

/// The symbols, loaded once (Windows: dbghelp, the folder of the game first for its PDB). Thread-safe.
void initSymbols();
/// Whether functions can be named (Windows: dbghelp ready; Linux: dladdr).
bool symbolsReady();

/// Called on the main thread once (perf::setMainThread): its stack can then be taken from another thread.
void registerMainThread();
bool mainThreadRegistered();
/// The system's id of the main thread (0 before registerMainThread) and of the calling thread.
uint64_t mainThreadId();
uint64_t currentThreadId();
/// The main thread's stack and registers, taken from the calling thread (never the main thread itself).
/// `regs`: name and value of each register (x86-64). False when it could not be taken (in `why`).
bool captureMainThread(Raw& out, std::vector<std::pair<std::string, uint64_t>>* regs, std::string* why = nullptr,
                       int timeoutMs = 500);

/// "0x00007ff6a1b2c3d4".
std::string hex(uint64_t v);
/// A C++ type's name as the compiler writes it in its exception records, made readable:
/// ".?AVbad_alloc@std@@" (MSVC) or "St9bad_alloc" (Itanium) → "std::bad_alloc".
std::string readableTypeName(const char* raw);

#ifdef _WIN32
/// A C++ exception's record (code 0xE06D7363, an EXCEPTION_RECORD*): the decorated name of its type
/// (".?AVbad_alloc@std@@", the first of its catchable types: the most derived) and, when it derives from
/// std::exception, its object as one in `stdException` (else nullptr). Every pointer is checked readable first;
/// nothing allocated (a crash handler). nullptr: not a C++ throw, or a rethrow (throw;).
const char* cppExceptionType(const void* exceptionRecord, const void** stdException);
/// The frames of a thread from its CONTEXT (x64 unwinding tables; nothing allocated). 0 elsewhere.
int walkContext(const void* context, void** out, int max);
/// The registers of a CONTEXT, `fn(name, value, user)` (x64; nothing allocated).
void forEachRegister(const void* context, void (*fn)(const char* name, uint64_t value, void* user), void* user);
/// Another thread of this process (a HANDLE with THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT): stopped only the
/// time to read its registers (into `context`, a CONTEXT, when given), then its frames walked once it runs again —
/// a suspended thread may hold the lock of the loader the walk takes; its stack read while it runs is read under
/// a guard (MSVC: a fault ends the walk, the frames read kept). Returns the frames' count (0: not read).
int captureThread(void* thread, void** out, int max, void* context);
#endif

}  // namespace cosmic::stack
