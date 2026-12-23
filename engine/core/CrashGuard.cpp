#include "engine/core/CrashGuard.h"
#include "CosmicVersion.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <cwchar>
#include <exception>
#include <map>
#include <system_error>

#include "engine/core/DiagState.h"
#include "engine/core/FileUtil.h"
#include "engine/core/Perf.h"
#include "engine/core/Reports.h"
#include "engine/core/StackTrace.h"
#include "engine/core/SystemStats.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <dbghelp.h>
#include <tlhelp32.h>
#include <csignal>
#else
#include <csignal>
#include <dlfcn.h>
#include <link.h>
#include <fcntl.h>
#include <sys/file.h>
#include <ucontext.h>
#include <unistd.h>
#if defined(__GLIBC__)
#include <execinfo.h>
#define COSMIC_HAS_BACKTRACE 1
#endif
#endif

#if defined(__GNUG__) && !defined(_MSC_VER)
#include <cxxabi.h>
#include <cstdlib>
#endif

namespace cosmic::crash {

namespace {

constexpr const char* kMagic = "cosmic-session 1";
std::atomic<bool> g_installed{false};
std::atomic<bool> g_crashed{false};
fs::path g_marker;

#ifdef _WIN32
HANDLE g_file = INVALID_HANDLE_VALUE;
wchar_t g_dumpPath[1024] = {};
#else
int g_fd = -1;
#endif

// ------------------------------------------------------------------ raw writes (no allocation)

void rawWrite(const char* s, size_t n) {
#ifdef _WIN32
    if (g_file == INVALID_HANDLE_VALUE) return;
    DWORD done = 0;
    WriteFile(g_file, s, static_cast<DWORD>(n), &done, nullptr);
#else
    if (g_fd < 0) return;
    while (n > 0) {
        const ssize_t w = ::write(g_fd, s, n);
        if (w <= 0) return;
        s += w;
        n -= static_cast<size_t>(w);
    }
#endif
}

/// A line written in one call (lines of several threads never mix), cut at its buffer's size.
struct Line {
    char buf[700];
    size_t n = 0;
    Line& add(const char* s) {
        while (s && *s && n < sizeof buf - 2) {
            const char c = *s++;
            buf[n++] = (c == '\n' || c == '\r') ? ' ' : c;  // one line, whatever the text holds
        }
        return *this;
    }
    Line& add(std::string_view s) {
        for (char c : s) {
            if (n >= sizeof buf - 2) break;
            buf[n++] = (c == '\n' || c == '\r') ? ' ' : c;
        }
        return *this;
    }
    Line& hex(uint64_t v) {
        char t[19] = "0x";
        for (int i = 0; i < 16; ++i) t[2 + i] = "0123456789abcdef"[(v >> (60 - 4 * i)) & 0xF];
        t[18] = '\0';
        return add(t);
    }
    Line& num(uint64_t v) {
        char t[24];
        int k = 0;
        do {
            t[k++] = static_cast<char>('0' + v % 10);
            v /= 10;
        } while (v && k < 23);
        while (k > 0 && n < sizeof buf - 2) buf[n++] = t[--k];
        return *this;
    }
    void flush() {
        buf[n++] = '\n';
        rawWrite(buf, n);
        n = 0;
    }
};

void rawLine(const char* key, std::string_view value) {
    Line l;
    l.add(key).add("=").add(value).flush();
}

/// What the main thread was doing: its scene, its level, its actions, the game's context, the last lines of
/// the log, the breadcrumbs, the last inputs (atomics and fixed buffers only).
void writeContext() {
    perf::Label scene, level;
    perf::monitor().readContext(scene, level);
    rawLine("scene", scene.view());
    rawLine("level", level.view());
    const int d = perf::monitor().depth();
    for (int i = 0; i < d; ++i)
        if (const char* name = perf::monitor().stackName(i)) rawLine("scope", name);
    diag::forEachContext([](const char* k, const char* v, void*) { Line().add("ctx=").add(k).add("=").add(v).flush(); }, nullptr);
    perf::monitor().forEachCrumb(
        [](double atS, const char* text, void*) {
            Line l;
            l.add("crumb=").num(static_cast<uint64_t>(atS * 10.0 + 0.5)).add(" ").add(text).flush();  // tenths of a second
        },
        nullptr);
    diag::forEachLogLine([](int, const char* text, void*) { rawLine("log", text); }, nullptr);
    diag::forEachInput(
        [](uint64_t frame, int player, const char* hex, void*) {
            Line l;
            l.add("input=").num(frame).add(" ").num(static_cast<uint64_t>(player)).add(" ").add(hex).flush();
        },
        nullptr);
}

/// The memory of now (Windows' counters, Linux's /proc: nothing allocated).
void writeMemory() {
    const sysinfo::Memory m = sysinfo::memory();
    if (!m.valid) return;
    const struct {
        const char* key;
        uint64_t v;
    } rows[] = {{"working_set", m.workingSet}, {"peak_working_set", m.peakWorkingSet}, {"private", m.privateBytes}, {"commit", m.commit},
                {"peak_commit", m.peakCommit},  {"virtual", m.virtualSize},           {"total_phys", m.totalPhys},  {"avail_phys", m.availPhys},
                {"total_page", m.totalPageFile}, {"avail_page", m.availPageFile}};
    for (const auto& r : rows) Line().add("mem=").add(r.key).add(" ").num(r.v).flush();
    if (m.loadPercent >= 0) Line().add("mem=load ").num(static_cast<uint64_t>(m.loadPercent)).flush();
}

void writeThreadLine() {
    const uint64_t me = stack::currentThreadId(), main = stack::mainThreadId();
    Line l;
    l.add("thread=").num(me).add(main != 0 && me == main ? " principal" : " autre");
    l.flush();
}

const char* describeSignal(int sig) {
    switch (sig) {
        case SIGSEGV: return "SIGSEGV";
        case SIGFPE: return "SIGFPE";
        case SIGILL: return "SIGILL";
        case SIGABRT: return "SIGABRT";
#ifdef SIGBUS
        case SIGBUS: return "SIGBUS";
#endif
        default: return "SIGNAL";
    }
}

#ifdef _WIN32
const char* describeException(DWORD code) {
    switch (code) {
        case EXCEPTION_ACCESS_VIOLATION: return "EXCEPTION_ACCESS_VIOLATION";
        case EXCEPTION_STACK_OVERFLOW: return "EXCEPTION_STACK_OVERFLOW";
        case EXCEPTION_ILLEGAL_INSTRUCTION: return "EXCEPTION_ILLEGAL_INSTRUCTION";
        case EXCEPTION_INT_DIVIDE_BY_ZERO: return "EXCEPTION_INT_DIVIDE_BY_ZERO";
        case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: return "EXCEPTION_ARRAY_BOUNDS_EXCEEDED";
        case EXCEPTION_IN_PAGE_ERROR: return "EXCEPTION_IN_PAGE_ERROR";
        case EXCEPTION_PRIV_INSTRUCTION: return "EXCEPTION_PRIV_INSTRUCTION";
        case EXCEPTION_DATATYPE_MISALIGNMENT: return "EXCEPTION_DATATYPE_MISALIGNMENT";
        case EXCEPTION_FLT_DIVIDE_BY_ZERO: return "EXCEPTION_FLT_DIVIDE_BY_ZERO";
        case EXCEPTION_FLT_INVALID_OPERATION: return "EXCEPTION_FLT_INVALID_OPERATION";
        case 0xE06D7363: return "EXCEPTION_CPP";  // a C++ exception nobody caught
        case 0xC0000409: return "STATUS_STACK_BUFFER_OVERRUN";
        case 0xC0000374: return "STATUS_HEAP_CORRUPTION";
        case 0xC0000017: return "STATUS_NO_MEMORY";
        default: return "EXCEPTION";
    }
}

std::atomic<bool> g_symbols{false};

/// "CosmicPlatformer.exe+0x1a2b3 cosmic::GameScene::render+0x12 (GameScene.cpp:1841)" (module file name only).
void frameLine(const char* key, void* addr, bool returnAddress) {
    Line l;
    l.add(key).add("=");
    HMODULE mod = nullptr;
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(addr), &mod) &&
        mod) {
        wchar_t path[MAX_PATH] = {};
        GetModuleFileNameW(mod, path, MAX_PATH);
        const wchar_t* name = path;
        for (const wchar_t* p = path; *p; ++p)
            if (*p == L'\\' || *p == L'/') name = p + 1;
        char utf8[MAX_PATH * 3] = {};
        WideCharToMultiByte(CP_UTF8, 0, name, -1, utf8, static_cast<int>(sizeof utf8), nullptr, nullptr);
        l.add(utf8).add("+").hex(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(addr) - reinterpret_cast<uintptr_t>(mod)));
    } else {
        l.hex(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(addr)));
    }
    if (g_symbols) {
        const DWORD64 probe = reinterpret_cast<DWORD64>(addr) - (returnAddress ? 1 : 0);
        alignas(SYMBOL_INFO) char buf[sizeof(SYMBOL_INFO) + 512] = {};
        auto* sym = reinterpret_cast<SYMBOL_INFO*>(buf);
        sym->SizeOfStruct = sizeof(SYMBOL_INFO);
        sym->MaxNameLen = 511;
        DWORD64 disp = 0;
        if (SymFromAddr(GetCurrentProcess(), probe, &disp, sym)) l.add(" ").add(sym->Name).add("+").hex(reinterpret_cast<DWORD64>(addr) - sym->Address);
        IMAGEHLP_LINE64 line{};
        line.SizeOfStruct = sizeof line;
        DWORD ldisp = 0;
        if (SymGetLineFromAddr64(GetCurrentProcess(), probe, &ldisp, &line) && line.FileName) {
            const char* file = line.FileName;
            for (const char* p = line.FileName; *p; ++p)
                if (*p == '\\' || *p == '/') file = p + 1;
            l.add(" (").add(file).add(":").num(line.LineNumber).add(")");
        }
    }
    l.flush();
}

void writeFrames(void* const* frames, int n) {
    for (int i = 0; i < n; ++i) frameLine("frame", frames[i], i > 0);
}

void writeStackFrom(const CONTEXT* ctx, int skip) {
    void* frames[stack::kMaxFrames] = {};
    int n = 0;
    if (ctx) n = stack::walkContext(ctx, frames, stack::kMaxFrames);
    if (n == 0) n = static_cast<int>(CaptureStackBackTrace(static_cast<DWORD>(skip + 1), 62, frames, nullptr));
    rawLine("stack-begin", "");
    writeFrames(frames, n);
    rawLine("stack-end", "");
}

void writeRegisters(const CONTEXT* ctx) {
    stack::forEachRegister(ctx, [](const char* name, uint64_t v, void*) { Line().add("reg=").add(name).add(" ").hex(v).flush(); }, nullptr);
}

#if defined(_MSC_VER)
/// what() of a thrown std::exception, read in a crash: a damaged object gives nothing rather than a second crash.
const char* safeWhat(const std::exception* e) {
    __try {
        return e->what();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}
#endif

/// The other threads of the game, each stopped the time to read its stack (nothing allocated while stopped).
void writeOtherThreads() {
    constexpr int kThreads = 40, kDepth = 32;
    static DWORD ids[kThreads];
    static void* frames[kThreads][kDepth];
    static int depth[kThreads];
    int count = 0;
    const DWORD self = GetCurrentThreadId(), pid = GetCurrentProcessId();
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    THREADENTRY32 te{};
    te.dwSize = sizeof te;
    for (BOOL ok = Thread32First(snap, &te); ok && count < kThreads; ok = Thread32Next(snap, &te)) {
        if (te.th32OwnerProcessID != pid || te.th32ThreadID == self) continue;
        HANDLE t = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_LIMITED_INFORMATION, FALSE, te.th32ThreadID);
        if (!t) continue;
        // Each one stopped only the time to read its registers, walked once it runs again (StackTrace.h).
        depth[count] = stack::captureThread(t, frames[count], kDepth, nullptr);
        ids[count++] = te.th32ThreadID;
        CloseHandle(t);
    }
    CloseHandle(snap);
    using DescFn = HRESULT(WINAPI*)(HANDLE, PWSTR*);
    static DescFn describe = reinterpret_cast<DescFn>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetThreadDescription")));
    const uint64_t main = stack::mainThreadId();
    for (int i = 0; i < count; ++i) {
        Line l;
        l.add("thread-begin=").num(ids[i]).add(ids[i] == main ? " principal" : " autre");
        if (describe) {
            if (HANDLE t = OpenThread(THREAD_QUERY_LIMITED_INFORMATION, FALSE, ids[i])) {
                PWSTR name = nullptr;
                if (SUCCEEDED(describe(t, &name)) && name) {
                    char utf8[256] = {};
                    WideCharToMultiByte(CP_UTF8, 0, name, -1, utf8, static_cast<int>(sizeof utf8), nullptr, nullptr);
                    if (utf8[0]) l.add(" ").add(utf8);
                    LocalFree(name);
                }
                CloseHandle(t);
            }
        }
        l.flush();
        writeFrames(frames[i], depth[i]);
        rawLine("thread-end", "");
    }
}

// The minidump, written by a thread of its own that waits from the start (MiniDumpWriteDump should not run on the
// thread that crashed): every thread, the memory their stacks point to, the modules (unloaded too), the handles.
HANDLE g_dumpRequest = nullptr, g_dumpDone = nullptr;
EXCEPTION_POINTERS* g_dumpEp = nullptr;
DWORD g_dumpTid = 0;
BOOL g_dumpOk = FALSE;
DWORD g_dumpError = 0;
const char* g_dumpStep = "";
const char* g_dumpFlags = "";
LONGLONG g_dumpBytes = 0;

void dumpNow() {
    g_dumpOk = FALSE;
    g_dumpError = 0;
    HANDLE f = CreateFileW(g_dumpPath, GENERIC_READ | GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) {
        g_dumpError = GetLastError();
        g_dumpStep = "CreateFile";
        return;
    }
    MINIDUMP_EXCEPTION_INFORMATION mei{};
    mei.ThreadId = g_dumpTid;
    mei.ExceptionPointers = g_dumpEp;
    mei.ClientPointers = FALSE;
    const auto full = static_cast<MINIDUMP_TYPE>(MiniDumpWithIndirectlyReferencedMemory | MiniDumpScanMemory | MiniDumpWithThreadInfo |
                                                 MiniDumpWithUnloadedModules | MiniDumpWithHandleData);
    g_dumpFlags = "complet";
    g_dumpOk = MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), f, full, g_dumpEp ? &mei : nullptr, nullptr, nullptr);
    if (!g_dumpOk) {
        // Its error (an HRESULT in GetLastError), then a smaller dump (the memory may be short).
        g_dumpError = GetLastError();
        g_dumpStep = "MiniDumpWriteDump";
        SetFilePointer(f, 0, nullptr, FILE_BEGIN);
        SetEndOfFile(f);
        g_dumpFlags = "normal";
        g_dumpOk = MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), f, MiniDumpNormal, g_dumpEp ? &mei : nullptr, nullptr, nullptr);
    }
    LARGE_INTEGER size{};
    if (GetFileSizeEx(f, &size)) g_dumpBytes = size.QuadPart;
    CloseHandle(f);
    if (!g_dumpOk || g_dumpBytes == 0) {
        DeleteFileW(g_dumpPath);  // never an empty file that passes for a dump
        g_dumpOk = FALSE;
    }
}

DWORD WINAPI dumpThread(void*) {
    WaitForSingleObject(g_dumpRequest, INFINITE);
    dumpNow();
    SetEvent(g_dumpDone);
    return 0;
}

void writeDump(EXCEPTION_POINTERS* ep) {
    if (!g_dumpPath[0]) return;
    g_dumpEp = ep;
    g_dumpTid = GetCurrentThreadId();
    if (g_dumpRequest && g_dumpDone) {
        SetEvent(g_dumpRequest);
        if (WaitForSingleObject(g_dumpDone, 60000) != WAIT_OBJECT_0) {
            rawLine("dump_error", "le fil du minidump n'a pas répondu en 60 s");
            return;
        }
    } else {
        dumpNow();  // no thread of its own (it could not start): from here
    }
    if (g_dumpOk) {
        rawLine("dump", "1");
        rawLine("dump_flags", g_dumpFlags);
        Line().add("dump_bytes=").num(static_cast<uint64_t>(g_dumpBytes)).flush();
    }
    if (g_dumpError) {
        Line l;
        l.add("dump_error=").add(g_dumpStep).add(" GetLastError ").hex(g_dumpError);
        if (g_dumpOk) l.add(" (puis réussi en ").add(g_dumpFlags).add(")");
        l.flush();
    }
}

void writeAccessViolation(const EXCEPTION_RECORD* er) {
    if (!er || er->NumberParameters < 2) return;
    if (er->ExceptionCode != EXCEPTION_ACCESS_VIOLATION && er->ExceptionCode != EXCEPTION_IN_PAGE_ERROR) return;
    const ULONG_PTR how = er->ExceptionInformation[0];
    rawLine("access", how == 0 ? "accès en lecture" : how == 1 ? "accès en écriture" : how == 8 ? "accès en exécution" : "accès inconnu");
    const uint64_t at = er->ExceptionInformation[1];
    Line().add("fault_address=").hex(at).flush();
    if (at < 0x10000) rawLine("null_pointer", "1");
}

void writeCppException(const EXCEPTION_RECORD* er) {
    if (!er || er->ExceptionCode != 0xE06D7363) return;
    const void* asStd = nullptr;
    if (const char* type = stack::cppExceptionType(er, &asStd)) rawLine("cpp_type_raw", type);
#if defined(_MSC_VER)
    if (asStd)
        if (const char* what = safeWhat(static_cast<const std::exception*>(asStd))) rawLine("message", what);
#endif
}

LONG WINAPI onException(EXCEPTION_POINTERS* ep) {
    if (!g_crashed.exchange(true)) {
        const EXCEPTION_RECORD* er = ep ? ep->ExceptionRecord : nullptr;
        const DWORD code = er ? er->ExceptionCode : 0;
        void* addr = er ? er->ExceptionAddress : nullptr;
        rawLine("crash", "exception");
        rawLine("code", describeException(code));
        Line().add("status=").hex(code).flush();
        frameLine("address", addr, false);
        writeThreadLine();
        writeAccessViolation(er);
        writeCppException(er);
        writeRegisters(ep ? ep->ContextRecord : nullptr);
        writeMemory();
        writeContext();
        writeStackFrom(ep ? ep->ContextRecord : nullptr, 0);
        writeOtherThreads();
        writeDump(ep);
        rawLine("end", "1");
        FlushFileBuffers(g_file);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

/// The C library stopping the game (an invalid parameter, a pure virtual call): as an abort, with its reason. The
/// library would end the process by a fast fail, which no exception filter sees; the report is written first.
[[noreturn]] void stopFromLibrary(const char* code, std::string_view message) {
    if (!g_crashed.exchange(true)) {
        rawLine("crash", "signal");
        rawLine("code", code);
        rawLine("message", message);
        writeThreadLine();
        writeMemory();
        writeContext();
        writeStackFrom(nullptr, 2);
        writeOtherThreads();
        writeDump(nullptr);
        rawLine("end", "1");
        FlushFileBuffers(g_file);
    }
    TerminateProcess(GetCurrentProcess(), 0xC0000409);  // STATUS_STACK_BUFFER_OVERRUN, as the fast fail would
    for (;;) Sleep(INFINITE);
}

void onInvalidParameter(const wchar_t* expression, const wchar_t* function, const wchar_t* file, unsigned int line, uintptr_t) {
    // The debug library names the expression, the function and the place; the release one gives nothing.
    char b[600];
    if (function && file)
        std::snprintf(b, sizeof b, "paramètre invalide : %ls dans %ls (%ls:%u)", expression ? expression : L"?", function, file, line);
    else
        std::snprintf(b, sizeof b, "paramètre invalide passé à une fonction de la bibliothèque C");
    stopFromLibrary("INVALID_PARAMETER", b);
}

void onPureCall() { stopFromLibrary("PURE_VIRTUAL_CALL", "appel d'une fonction virtuelle pure (objet en cours de destruction ?)"); }

void onAbortSignal(int) {
    if (!g_crashed.exchange(true)) {
        rawLine("crash", "signal");
        rawLine("code", describeSignal(SIGABRT));
        writeThreadLine();
        writeMemory();
        writeContext();
        writeStackFrom(nullptr, 1);
        writeOtherThreads();
        writeDump(nullptr);
        rawLine("end", "1");
        FlushFileBuffers(g_file);
    }
}
#else
/// A frame as glibc writes it, then its module and the offset in it (for addr2line): one line each.
void writeFrames(void* const* frames, int n) {
    for (int i = 0; i < n; ++i) {
        Line l;
        l.add("frame=");
        Dl_info info{};
        const uintptr_t a = reinterpret_cast<uintptr_t>(frames[i]);
        void* probe = reinterpret_cast<void*>(a - (i > 0 ? 1 : 0));
#if defined(__GLIBC__)
        ElfW(Sym)* sym = nullptr;
        const int found = dladdr1(probe, &info, reinterpret_cast<void**>(&sym), RTLD_DL_SYMENT);
        // Past the end of the nearest exported symbol: a function not exported (its name unknown, not a wrong one).
        if (found != 0 && info.dli_sname && sym && sym->st_size > 0 &&
            reinterpret_cast<uintptr_t>(probe) >= reinterpret_cast<uintptr_t>(info.dli_saddr) + sym->st_size)
            info.dli_sname = nullptr;
#else
        const int found = dladdr(probe, &info);
#endif
        if (found != 0 && info.dli_fname) {
            l.add(info.dli_fname).add("(");
            if (info.dli_sname) l.add(info.dli_sname).add("+").hex(a - reinterpret_cast<uintptr_t>(info.dli_saddr));
            l.add(") [").hex(a).add("] ");
            const char* base = info.dli_fname;
            for (const char* p = info.dli_fname; *p; ++p)
                if (*p == '/') base = p + 1;
            l.add(base).add("+").hex(a - reinterpret_cast<uintptr_t>(info.dli_fbase));
        } else {
            l.add("[").hex(a).add("]");
        }
        l.flush();
    }
}

void writeStack() {
#if defined(COSMIC_HAS_BACKTRACE)
    void* frames[64];
    const int n = backtrace(frames, 64);
    rawLine("stack-begin", "");
    writeFrames(frames, n);
    rawLine("stack-end", "");
#endif
}

/// The main thread's stack when another thread crashed (a signal to it, answered in its handler).
void writeMainThread() {
    const uint64_t main = stack::mainThreadId();
    if (main == 0 || main == stack::currentThreadId()) return;
    stack::Raw raw;
    if (!stack::captureMainThread(raw, nullptr, nullptr, 300)) return;
    Line().add("thread-begin=").num(main).add(" principal").flush();
    writeFrames(raw.frames, raw.count);
    rawLine("thread-end", "");
}

alignas(16) char g_altStack[64 * 1024];

// glibc writes the message of what aborts (a failed assert: « file:line: function: Assertion `x' failed. », its heap
// checks: « free(): invalid pointer »…) in __abort_msg before abort(). Found once at the start (dlsym is not for a
// signal handler), read by the SIGABRT handler: the report says why, not only « SIGABRT ».
struct AbortMessage {
    unsigned int size;  // of the whole block (mmap'ed by glibc)
    char text[1];
};
AbortMessage* const* g_abortMessage = nullptr;

void writeAbortMessage() {
    const AbortMessage* m = g_abortMessage ? *g_abortMessage : nullptr;
    if (!m || m->size <= sizeof(unsigned int)) return;
    const size_t room = std::min<size_t>(m->size - sizeof(unsigned int), 1500);
    const size_t len = strnlen(m->text, room);
    if (len) rawLine("message", std::string_view(m->text, len));
}

void onSignal(int sig, siginfo_t* info, void* uc) {
    if (!g_crashed.exchange(true)) {
        rawLine("crash", "signal");
        rawLine("code", describeSignal(sig));
        if (sig == SIGABRT) writeAbortMessage();
        const uint64_t at = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(info ? info->si_addr : nullptr));
        Line().add("address=").hex(at).flush();
        writeThreadLine();
        if (sig == SIGSEGV || sig == SIGBUS) {
            Line().add("fault_address=").hex(at).flush();
            if (at < 0x10000) rawLine("null_pointer", "1");
#if defined(__x86_64__)
            if (uc) {
                // The page fault's error code: bit 1 a write, bit 4 an instruction fetch.
                const greg_t err = static_cast<const ucontext_t*>(uc)->uc_mcontext.gregs[REG_ERR];
                rawLine("access", (err & 16) ? "accès en exécution" : (err & 2) ? "accès en écriture" : "accès en lecture");
            }
#endif
        }
#if defined(__x86_64__)
        if (uc) {
            const greg_t* g = static_cast<const ucontext_t*>(uc)->uc_mcontext.gregs;
            const struct {
                const char* name;
                int id;
            } regs[] = {{"rip", REG_RIP}, {"rsp", REG_RSP}, {"rbp", REG_RBP}, {"rax", REG_RAX}, {"rbx", REG_RBX}, {"rcx", REG_RCX},
                        {"rdx", REG_RDX}, {"rsi", REG_RSI}, {"rdi", REG_RDI}, {"r8", REG_R8},   {"r9", REG_R9},   {"r10", REG_R10},
                        {"r11", REG_R11}, {"r12", REG_R12}, {"r13", REG_R13}, {"r14", REG_R14}, {"r15", REG_R15}, {"eflags", REG_EFL}};
            for (const auto& r : regs) Line().add("reg=").add(r.name).add(" ").hex(static_cast<uint64_t>(g[r.id])).flush();
        }
#else
        (void)uc;
#endif
        writeMemory();
        writeContext();
        writeStack();
        writeMainThread();
        rawLine("end", "1");
    }
    // SA_RESETHAND: the default action now (the process ends as the system would have ended it).
    raise(sig);
}
#endif

[[noreturn]] void onTerminate() {
    if (!g_crashed.exchange(true)) {
        // An exception nobody caught: its type and its message (the exception being handled, rethrown here).
        std::string type, what = "std::terminate";
        if (std::exception_ptr ep = std::current_exception()) {
            try {
                std::rethrow_exception(ep);
            } catch (const std::exception& e) {
                what = e.what();
                type = typeid(e).name();
            } catch (...) {
                what = "exception";
#if defined(__GNUG__) && !defined(_MSC_VER)
                if (const std::type_info* t = abi::__cxa_current_exception_type()) type = t->name();
#endif
            }
        }
        rawLine("crash", "terminate");
        rawLine("code", "std::terminate");
        rawLine("message", what);
        if (!type.empty()) rawLine("cpp_type_raw", type);
        writeThreadLine();
        writeMemory();
        writeContext();
#ifdef _WIN32
        writeStackFrom(nullptr, 1);
        writeOtherThreads();
        writeDump(nullptr);
        rawLine("end", "1");
        FlushFileBuffers(g_file);
#else
        writeStack();
        writeMainThread();
        rawLine("end", "1");
#endif
    }
    std::abort();
}

/// A marker held by a running game (locked).
bool inUse(const fs::path& p) {
#ifdef _WIN32
    HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_SHARING_VIOLATION;
    CloseHandle(h);
    return false;
#else
    const int fd = ::open(p.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return false;
    const bool locked = flock(fd, LOCK_EX | LOCK_NB) != 0;
    ::close(fd);
    return locked;
#endif
}

std::string isoOf(fs::file_time_type t) {
    using namespace std::chrono;
    const auto sys = time_point_cast<system_clock::duration>(t - fs::file_time_type::clock::now() + system_clock::now());
    const std::time_t tt = system_clock::to_time_t(sys);
    std::tm u{};
#ifdef _WIN32
    gmtime_s(&u, &tt);
#else
    gmtime_r(&tt, &u);
#endif
    char b[64];
    std::snprintf(b, sizeof b, "%04d-%02d-%02dT%02d:%02d:%02dZ", u.tm_year + 1900, u.tm_mon + 1, u.tm_mday, u.tm_hour, u.tm_min, u.tm_sec);
    return b;
}

/// The French words of a crash's code.
std::string describeCode(const std::string& code) {
    if (code == "SIGSEGV" || code == "EXCEPTION_ACCESS_VIOLATION" || code == "SIGBUS" || code == "EXCEPTION_IN_PAGE_ERROR")
        return "accès mémoire invalide";
    if (code == "EXCEPTION_STACK_OVERFLOW") return "dépassement de la pile";
    if (code == "SIGFPE" || code == "EXCEPTION_INT_DIVIDE_BY_ZERO" || code == "EXCEPTION_FLT_DIVIDE_BY_ZERO" || code == "EXCEPTION_FLT_INVALID_OPERATION")
        return "erreur de calcul";
    if (code == "SIGILL" || code == "EXCEPTION_ILLEGAL_INSTRUCTION" || code == "EXCEPTION_PRIV_INSTRUCTION") return "instruction invalide";
    if (code == "SIGABRT" || code == "STATUS_STACK_BUFFER_OVERRUN") return "arrêt forcé";
    if (code == "INVALID_PARAMETER") return "paramètre invalide";
    if (code == "PURE_VIRTUAL_CALL") return "appel virtuel pur";
    if (code == "STATUS_HEAP_CORRUPTION") return "mémoire corrompue";
    if (code == "STATUS_NO_MEMORY") return "mémoire épuisée";
    if (code == "std::terminate" || code == "EXCEPTION_CPP") return "exception non rattrapée";
    return "erreur inconnue";
}

void writeModuleLines(const std::vector<stack::Module>& mods) {
    for (const stack::Module& m : mods) {
        Line l;
        l.add("module=").add(m.name).add("|").hex(m.base).add("|").num(m.size).add("|");
        if (m.timeDateStamp) {
            char b[16];
            std::snprintf(b, sizeof b, "%08X", m.timeDateStamp);
            l.add(b);
        }
        l.add("|").add(m.pdbGuid).add("|").num(m.pdbAge).add("|").add(m.pdbName).add("|").add(m.buildId).add("|").add(m.version);
        l.flush();
    }
}

}  // namespace

std::string cleanFrame(const std::string& line) {
    // glibc: "/folder/CosmicPlatformer(_ZN6cosmic9GameScene6renderEf+0x1a) [0x55d0c0ffee] CosmicPlatformer+0x1a2b3".
    const size_t open = line.find('(');
    const size_t close = open == std::string::npos ? std::string::npos : line.find(')', open);
    if (open == std::string::npos || close == std::string::npos) return reports::scrub(line);
    std::string module = line.substr(0, open);
    if (const size_t slash = module.find_last_of("/\\"); slash != std::string::npos) module = module.substr(slash + 1);
    if (module.find(' ') != std::string::npos) return reports::scrub(line);  // Windows: "Module.exe+0x… name+0x… (file:line)"
    std::string inner = line.substr(open + 1, close - open - 1);
    std::string offset;
    if (const size_t plus = inner.rfind('+'); plus != std::string::npos) {
        offset = inner.substr(plus);
        inner = inner.substr(0, plus);
    }
#if defined(__GNUG__) && !defined(_MSC_VER)
    if (!inner.empty()) {
        int status = 0;
        if (char* d = abi::__cxa_demangle(inner.c_str(), nullptr, nullptr, &status)) {
            if (status == 0) inner = d;
            std::free(d);
        }
    }
#endif
    std::string address;
    if (const size_t b = line.find('[', close); b != std::string::npos) {
        const size_t e = line.find(']', b);
        address = " " + line.substr(b, e == std::string::npos ? std::string::npos : e - b + 1);
        if (e != std::string::npos && e + 1 < line.size()) {
            std::string rva = line.substr(e + 1);
            const size_t a0 = rva.find_first_not_of(' ');
            if (a0 != std::string::npos) address += " · " + rva.substr(a0);
        }
    }
    return reports::scrub(module + (inner.empty() ? offset : " · " + inner + offset) + address);
}

std::optional<Json> reportFromMarker(const std::string& text, const std::string& markerTime) {
    if (text.rfind(kMagic, 0) != 0) return std::nullopt;
    std::string version, started, os, renderer, display, cpu, gpu, driver, commit, crashKind, code, status, address, message, scene, level, hang;
    std::string cppType, access, faultAddress, threadLine, dumpError, dumpFlags;
    int cores = 0, ramMb = 0;
    int64_t dumpBytes = 0;
    bool hangResolved = false, dump = false, nullPointer = false;
    std::vector<std::string> scopes, stack, logLines;
    Json registers = Json::object(), memory = Json::object(), ctx = Json::object(), crumbs = Json::array(), inputs = Json::array();
    Json threads = Json::array(), workers = Json::array();
    std::map<std::string, Json> modules;  // by name: the last line of each (noted again after the window opened)
    int inBlock = 0;                       // 1: the crash's stack; 2: another thread's
    Json* thread = nullptr;
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (inBlock == 1) {
            if (line.rfind("stack-end", 0) == 0) inBlock = 0;
            else if (!line.empty() && stack.size() < 80) stack.push_back(cleanFrame(line.rfind("frame=", 0) == 0 ? line.substr(6) : line));
            continue;
        }
        if (inBlock == 2) {
            if (line.rfind("thread-end", 0) == 0) inBlock = 0;
            else if (thread && !line.empty() && (*thread)["stack"].size() < 48)
                (*thread)["stack"].push_back(cleanFrame(line.rfind("frame=", 0) == 0 ? line.substr(6) : line));
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = line.substr(0, eq), value = line.substr(eq + 1);
        if (key == "version") version = value;
        else if (key == "started") started = value;
        else if (key == "os") os = value;
        else if (key == "renderer") renderer = value;
        else if (key == "display") display = value;
        else if (key == "cpu") cpu = value;
        else if (key == "gpu") gpu = value;
        else if (key == "driver") driver = value;
        else if (key == "commit") commit = value;
        else if (key == "cores") cores = std::atoi(value.c_str());
        else if (key == "ram_mb") ramMb = std::atoi(value.c_str());
        else if (key == "hang") hang = value, hangResolved = false;
        else if (key == "hang_resolved") hangResolved = value == hang || hang.empty() ? true : hangResolved;
        else if (key == "crash" && crashKind.empty()) crashKind = value;
        else if (key == "code") code = value;
        else if (key == "status") status = value;
        else if (key == "address") address = cleanFrame(value);
        else if (key == "message") message = value;
        else if (key == "cpp_type_raw") cppType = stack::readableTypeName(value.c_str());
        else if (key == "access") access = value;
        else if (key == "fault_address") faultAddress = value;
        else if (key == "null_pointer") nullPointer = value == "1";
        else if (key == "thread") threadLine = value;
        else if (key == "scene") scene = value;
        else if (key == "level") level = value;
        else if (key == "scope" && scopes.size() < 40) scopes.push_back(value);
        else if (key == "stack-begin") inBlock = 1;
        else if (key == "frame" && stack.size() < 80) stack.push_back(cleanFrame(value));
        else if (key == "thread-begin" && threads.size() < 48) {
            const size_t sp = value.find(' ');
            threads.push_back({{"id", value.substr(0, sp)}, {"role", sp == std::string::npos ? "" : value.substr(sp + 1)}, {"stack", Json::array()}});
            thread = &threads.back();
            inBlock = 2;
        } else if (key == "reg") {
            const size_t sp = value.find(' ');
            if (sp != std::string::npos) registers[value.substr(0, sp)] = value.substr(sp + 1);
        } else if (key == "mem") {
            const size_t sp = value.find(' ');
            if (sp != std::string::npos) memory[value.substr(0, sp)] = std::strtoll(value.c_str() + sp + 1, nullptr, 10);
        } else if (key == "ctx") {
            const size_t e2 = value.find('=');
            if (e2 != std::string::npos) ctx[value.substr(0, e2)] = value.substr(e2 + 1);
        } else if (key == "crumb" && crumbs.size() < 60) {
            const size_t sp = value.find(' ');
            crumbs.push_back({{"at_s", std::strtoll(value.c_str(), nullptr, 10) / 10.0}, {"text", sp == std::string::npos ? "" : value.substr(sp + 1)}});
        } else if (key == "log" && logLines.size() < 60) {
            logLines.push_back(value);
        } else if (key == "input" && inputs.size() < 120) {
            inputs.push_back(value);
        } else if (key == "worker_exception" && workers.size() < 16) {
            // "task | thread | type | what".
            std::vector<std::string> parts;
            size_t p0 = 0;
            for (int k = 0; k < 3; ++k) {
                const size_t p1 = value.find(" | ", p0);
                if (p1 == std::string::npos) break;
                parts.push_back(value.substr(p0, p1 - p0));
                p0 = p1 + 3;
            }
            parts.push_back(value.substr(p0));
            parts.resize(4);
            workers.push_back({{"task", parts[0]}, {"thread", parts[1]}, {"type", parts[2]}, {"what", parts[3]}, {"stack", Json::array()}});
        } else if (key == "worker_frame" && !workers.empty() && workers.back()["stack"].size() < 32) {
            workers.back()["stack"].push_back(value);
        } else if (key == "module") {
            std::vector<std::string> f;
            size_t p0 = 0;
            while (true) {
                const size_t p1 = value.find('|', p0);
                f.push_back(value.substr(p0, p1 == std::string::npos ? std::string::npos : p1 - p0));
                if (p1 == std::string::npos) break;
                p0 = p1 + 1;
            }
            f.resize(9);
            Json m = {{"name", f[0]}, {"base", f[1]}, {"size", std::strtoll(f[2].c_str(), nullptr, 10)}};
            if (!f[3].empty()) m["timestamp"] = f[3];
            if (!f[4].empty()) m["pdb_guid"] = f[4], m["pdb_age"] = std::atoi(f[5].c_str()), m["pdb"] = f[6];
            if (!f[7].empty()) m["build_id"] = f[7];
            if (!f[8].empty()) m["version"] = f[8];
            modules[f[0]] = m;
        } else if (key == "dump") {
            dump = value == "1";
        } else if (key == "dump_error") {
            dumpError = value;
        } else if (key == "dump_flags") {
            dumpFlags = value;
        } else if (key == "dump_bytes") {
            dumpBytes = std::strtoll(value.c_str(), nullptr, 10);
        }
    }
    std::string summary, trigger;
    if (!crashKind.empty()) {
        trigger = crashKind;
        summary = "Plantage : " + describeCode(code) + " (" + code + ")";
        if (!cppType.empty()) summary += " · " + cppType + (message.empty() || message == "std::terminate" ? std::string() : " : " + message);
        else if (!message.empty() && message != "std::terminate") {  // an assert, the C library's reason (whole in the crash block)
            size_t cut = message.size() > 160 ? 157 : message.size();
            while (cut > 0 && cut < message.size() && (static_cast<unsigned char>(message[cut]) & 0xC0) == 0x80) --cut;  // whole characters
            summary += " · " + message.substr(0, cut) + (cut < message.size() ? "…" : "");
        }
        if (nullPointer) summary += " · pointeur nul";
        if (!workers.empty()) summary += " · venue de la tâche " + workers.back().value("task", std::string("?"));
        else if (!scopes.empty()) summary += " · " + scopes.back();
    } else if (!hang.empty() && !hangResolved) {
        trigger = "closed_while_hung";
        summary = "Le jeu a été fermé pendant un blocage";
    } else {
        trigger = "unexpected_exit";
        summary = "Le jeu s'est fermé de façon inattendue";
    }
    Json j = reports::header(reports::Kind::Crash, summary);
    j["created"] = markerTime.empty() ? reports::nowIso() : markerTime;
    if (!version.empty()) j["game_version"] = version;
    // The computer as the crashed session knew it (not the one reading the marker).
    if (!os.empty()) j["system"]["os"] = os;
    if (!renderer.empty()) j["system"]["renderer"] = renderer;
    if (!display.empty()) j["system"]["display"] = display;
    if (cores > 0) j["system"]["cpu_cores"] = cores;
    if (ramMb > 0) j["system"]["ram_mb"] = ramMb;
    if (!cpu.empty()) j["system"]["cpu"] = cpu;
    if (!gpu.empty()) j["system"]["gpu"] = gpu;
    if (!driver.empty()) j["system"]["gpu_driver"] = driver;
    if (!commit.empty()) j["build"] = {{"commit", commit}};
    j["trigger"] = trigger;
    j["session_started"] = started;
    j["crash"] = {{"kind", crashKind.empty() ? trigger : crashKind},
                  {"code", code},
                  {"description", crashKind.empty() ? summary : describeCode(code)},
                  {"status", status},
                  {"address", address},
                  {"message", message}};
    if (!cppType.empty()) j["crash"]["cpp_type"] = cppType;
    if (!access.empty()) j["crash"]["access"] = access;
    if (!faultAddress.empty()) j["crash"]["fault_address"] = faultAddress;
    if (nullPointer) j["crash"]["null_pointer"] = true;
    if (!threadLine.empty()) j["crash"]["thread"] = threadLine;
    j["context"] = {{"scene", scene}, {"level", level}};
    for (auto it = ctx.begin(); it != ctx.end(); ++it) j["context"][it.key()] = it.value();
    j["scopes"] = scopes;
    j["stack"] = stack;
    if (!registers.empty()) j["registers"] = registers;
    if (!memory.empty()) {
        auto mb = [&](const char* k) { return memory.contains(k) ? memory[k].get<int64_t>() / (1024 * 1024) : int64_t(0); };
        j["memory"] = {{"process",
                        {{"working_set_mb", mb("working_set")}, {"peak_working_set_mb", mb("peak_working_set")}, {"private_mb", mb("private")},
                         {"commit_mb", mb("commit")}, {"peak_commit_mb", mb("peak_commit")}, {"virtual_mb", mb("virtual")}}},
                       {"system",
                        {{"total_mb", mb("total_phys")}, {"available_mb", mb("avail_phys")}, {"load_percent", memory.value("load", int64_t(-1))},
                         {"page_total_mb", mb("total_page")}, {"page_available_mb", mb("avail_page")}}}};
    }
    if (!threads.empty()) j["threads"] = threads;
    if (!workers.empty()) j["worker_exceptions"] = workers;
    if (!crumbs.empty()) j["breadcrumbs"] = crumbs;
    if (!logLines.empty()) j["log"] = logLines;
    if (!inputs.empty()) j["inputs"] = inputs;
    if (!modules.empty()) {
        Json mods = Json::array();
        for (auto& [name, m] : modules) mods.push_back(m);
        j["modules"] = mods;
    }
    if (!hang.empty()) j["hang_report"] = hang;
    j["dump"] = dump;
    if (!dumpError.empty()) j["dump_error"] = dumpError;
    if (!dumpFlags.empty()) j["dump_flags"] = dumpFlags;
    if (dumpBytes > 0) j["dump_bytes"] = dumpBytes;
    return j;
}

std::vector<fs::path> collect(const fs::path& dir) {
    std::vector<fs::path> written;
    std::error_code ec;
    std::vector<fs::path> markers;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const std::string name = Paths::toUtf8(it->path().filename());
        if (name.rfind("session_", 0) == 0 && it->path().extension() == ".marker") markers.push_back(it->path());
    }
    for (const fs::path& m : markers) {
        if (m == g_marker || inUse(m)) continue;  // a game running now
        const std::string when = isoOf(fs::last_write_time(m, ec));
        auto text = FileUtil::readText(m);
        fs::path dumpFile = m;
        dumpFile.replace_extension(".dmp");
        if (text) {
            if (auto report = reportFromMarker(*text, when)) {
                const bool dumpThere = fs::exists(dumpFile, ec) && fs::file_size(dumpFile, ec) > 0;
                if (!dumpThere) (*report)["dump"] = false;
                if (auto file = reports::write(*report, dir)) {
                    written.push_back(*file);
                    if (dumpThere) {
                        fs::path keep = *file;
                        keep.replace_extension(".dmp");
                        fs::rename(dumpFile, keep, ec);
                    }
                }
            }
        }
        fs::remove(dumpFile, ec);
        fs::remove(m, ec);
    }
    return written;
}

bool install(const fs::path& dir) {
    if (g_installed.load()) return true;
    std::error_code ec;
    fs::create_directories(dir, ec);
#ifdef _WIN32
    const unsigned long pid = GetCurrentProcessId();
#else
    const long pid = static_cast<long>(getpid());
#endif
    g_marker = dir / ("session_" + std::to_string(pid) + ".marker");
#ifdef _WIN32
    g_file = CreateFileW(g_marker.c_str(), FILE_APPEND_DATA | SYNCHRONIZE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (g_file == INVALID_HANDLE_VALUE) return false;
    fs::path dump = g_marker;
    dump.replace_extension(".dmp");
    const std::wstring w = dump.wstring();
    if (w.size() < sizeof g_dumpPath / sizeof g_dumpPath[0]) std::wcscpy(g_dumpPath, w.c_str());
    stack::initSymbols();
    g_symbols = stack::symbolsReady();
    // The minidump's own thread, waiting from now (it never runs before a crash).
    g_dumpRequest = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    g_dumpDone = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (g_dumpRequest && g_dumpDone) {
        if (HANDLE t = CreateThread(nullptr, 256 * 1024, dumpThread, nullptr, 0, nullptr)) {
            CloseHandle(t);
        } else {
            CloseHandle(g_dumpRequest);
            CloseHandle(g_dumpDone);
            g_dumpRequest = g_dumpDone = nullptr;
        }
    }
#else
    g_fd = ::open(g_marker.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_APPEND | O_CLOEXEC, 0644);
    if (g_fd < 0) return false;
    flock(g_fd, LOCK_EX | LOCK_NB);
#if defined(COSMIC_HAS_BACKTRACE)
    void* warm[2];
    backtrace(warm, 2);  // loads what backtrace() needs now, never inside a crash
#endif
    Dl_info warmInfo{};
    dladdr(reinterpret_cast<void*>(&install), &warmInfo);
#endif
    rawWrite(kMagic, std::strlen(kMagic));
    rawWrite("\n", 1);
    rawLine("version", COSMIC_VERSION_STRING);
    rawLine("started", reports::nowIso());
    rawLine("os", reports::osDescription());
    // The computer, known now: a crash report tells it (2.131 left it at 0).
    rawLine("cores", std::to_string(sysinfo::cpuCores()));
    rawLine("ram_mb", std::to_string(sysinfo::ramMb()));
    if (const std::string c = sysinfo::cpuName(); !c.empty()) rawLine("cpu", c);
    g_installed = true;
    noteModules();

    std::set_terminate(onTerminate);
#ifdef _WIN32
    SetUnhandledExceptionFilter(onException);
    std::signal(SIGABRT, onAbortSignal);
    _set_invalid_parameter_handler(onInvalidParameter);
    _set_purecall_handler(onPureCall);
#else
    stack_t ss{};
    ss.ss_sp = g_altStack;
    ss.ss_size = sizeof g_altStack;
    sigaltstack(&ss, nullptr);  // a stack overflow is reported too
    g_abortMessage = reinterpret_cast<AbortMessage* const*>(dlsym(RTLD_DEFAULT, "__abort_msg"));
    struct sigaction sa{};
    sa.sa_sigaction = onSignal;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESETHAND;
    sigemptyset(&sa.sa_mask);
    for (int sig : {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT}) sigaction(sig, &sa, nullptr);
#endif
    return true;
}

bool installed() { return g_installed.load(); }

void note(const char* key, const std::string& value) {
    if (g_installed.load()) rawLine(key, value);
}

void noteModules() {
    if (g_installed.load()) writeModuleLines(stack::modules());
}

void noteHang(const std::string& file, bool resolved) {
    if (g_installed.load()) rawLine(resolved ? "hang_resolved" : "hang", file);
}

void finish() {
    if (!g_installed.exchange(false)) return;
#ifdef _WIN32
    if (g_file != INVALID_HANDLE_VALUE) CloseHandle(g_file);
    g_file = INVALID_HANDLE_VALUE;
#else
    if (g_fd >= 0) ::close(g_fd);
    g_fd = -1;
#endif
    std::error_code ec;
    fs::remove(g_marker, ec);
}

}  // namespace cosmic::crash
