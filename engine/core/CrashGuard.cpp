#include "engine/core/CrashGuard.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <cwchar>
#include <exception>
#include <system_error>

#include "engine/core/FileUtil.h"
#include "engine/core/Perf.h"
#include "engine/core/Reports.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <dbghelp.h>
#include <csignal>
#else
#include <csignal>
#include <fcntl.h>
#include <sys/file.h>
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
bool g_symbols = false;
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
    char buf[600];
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

/// What the main thread was doing: its scene, its level, its actions (atomics only).
void writeContext() {
    perf::Label scene, level;
    perf::monitor().readContext(scene, level);
    rawLine("scene", scene.view());
    rawLine("level", level.view());
    const int d = perf::monitor().depth();
    for (int i = 0; i < d; ++i)
        if (const char* name = perf::monitor().stackName(i)) rawLine("scope", name);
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
        case 0xE06D7363: return "EXCEPTION_CPP";  // a C++ exception nobody caught
        case 0xC0000409: return "STATUS_STACK_BUFFER_OVERRUN";
        case 0xC0000374: return "STATUS_HEAP_CORRUPTION";
        default: return "EXCEPTION";
    }
}

/// "CosmicPlatformer.exe+0x1a2b3 cosmic::GameScene::render+0x12" (module file name only).
void frameLine(const char* key, void* addr) {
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
        alignas(SYMBOL_INFO) char buf[sizeof(SYMBOL_INFO) + 256] = {};
        auto* sym = reinterpret_cast<SYMBOL_INFO*>(buf);
        sym->SizeOfStruct = sizeof(SYMBOL_INFO);
        sym->MaxNameLen = 255;
        DWORD64 disp = 0;
        if (SymFromAddr(GetCurrentProcess(), reinterpret_cast<DWORD64>(addr), &disp, sym)) l.add(" ").add(sym->Name).add("+").hex(disp);
    }
    l.flush();
}

void writeStack(int skip) {
    void* frames[62] = {};
    const USHORT n = CaptureStackBackTrace(static_cast<DWORD>(skip), 62, frames, nullptr);
    for (USHORT i = 0; i < n; ++i) frameLine("frame", frames[i]);
}

void writeDump(EXCEPTION_POINTERS* ep) {
    if (!g_dumpPath[0]) return;
    HANDLE f = CreateFileW(g_dumpPath, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    MINIDUMP_EXCEPTION_INFORMATION mei{};
    mei.ThreadId = GetCurrentThreadId();
    mei.ExceptionPointers = ep;
    mei.ClientPointers = FALSE;
    const BOOL ok = MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), f, MiniDumpNormal, ep ? &mei : nullptr, nullptr, nullptr);
    CloseHandle(f);
    if (ok) rawLine("dump", "1");
}

LONG WINAPI onException(EXCEPTION_POINTERS* ep) {
    if (!g_crashed.exchange(true)) {
        const DWORD code = ep && ep->ExceptionRecord ? ep->ExceptionRecord->ExceptionCode : 0;
        void* addr = ep && ep->ExceptionRecord ? ep->ExceptionRecord->ExceptionAddress : nullptr;
        rawLine("crash", "exception");
        rawLine("code", describeException(code));
        Line l;
        l.add("status=").hex(code).flush();
        frameLine("address", addr);
        writeContext();
        rawLine("stack-begin", "");
        writeStack(0);
        rawLine("stack-end", "");
        writeDump(ep);
        rawLine("end", "1");
        FlushFileBuffers(g_file);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

void onAbortSignal(int) {
    if (!g_crashed.exchange(true)) {
        rawLine("crash", "signal");
        rawLine("code", describeSignal(SIGABRT));
        writeContext();
        rawLine("stack-begin", "");
        writeStack(1);
        rawLine("stack-end", "");
        writeDump(nullptr);
        rawLine("end", "1");
        FlushFileBuffers(g_file);
    }
}
#else
#if defined(COSMIC_HAS_BACKTRACE)
void writeStack() {
    void* frames[64];
    const int n = backtrace(frames, 64);
    rawLine("stack-begin", "");
    backtrace_symbols_fd(frames, n, g_fd);
    rawLine("stack-end", "");
}
#else
void writeStack() {}
#endif

alignas(16) char g_altStack[64 * 1024];

void onSignal(int sig, siginfo_t* info, void*) {
    if (!g_crashed.exchange(true)) {
        rawLine("crash", "signal");
        rawLine("code", describeSignal(sig));
        Line l;
        l.add("address=").hex(static_cast<uint64_t>(reinterpret_cast<uintptr_t>(info ? info->si_addr : nullptr))).flush();
        writeContext();
        writeStack();
        rawLine("end", "1");
    }
    // SA_RESETHAND: the default action now (the process ends as the system would have ended it).
    raise(sig);
}
#endif

[[noreturn]] void onTerminate() {
    if (!g_crashed.exchange(true)) {
        std::string what = "std::terminate";
        if (std::exception_ptr ep = std::current_exception()) {
            try {
                std::rethrow_exception(ep);
            } catch (const std::exception& e) {
                what = e.what();
            } catch (...) {
                what = "exception";
            }
        }
        rawLine("crash", "terminate");
        rawLine("code", "std::terminate");
        rawLine("message", what);
        writeContext();
#ifdef _WIN32
        rawLine("stack-begin", "");
        writeStack(1);
        rawLine("stack-end", "");
        writeDump(nullptr);
        rawLine("end", "1");
        FlushFileBuffers(g_file);
#else
        writeStack();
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
    if (code == "SIGFPE" || code == "EXCEPTION_INT_DIVIDE_BY_ZERO") return "erreur de calcul";
    if (code == "SIGILL" || code == "EXCEPTION_ILLEGAL_INSTRUCTION" || code == "EXCEPTION_PRIV_INSTRUCTION") return "instruction invalide";
    if (code == "SIGABRT" || code == "STATUS_STACK_BUFFER_OVERRUN") return "arrêt forcé";
    if (code == "STATUS_HEAP_CORRUPTION") return "mémoire corrompue";
    if (code == "std::terminate" || code == "EXCEPTION_CPP") return "exception non rattrapée";
    return "erreur inconnue";
}

}  // namespace

std::string cleanFrame(const std::string& line) {
    // glibc: "/folder/CosmicPlatformer(_ZN6cosmic9GameScene6renderEf+0x1a) [0x55d0c0ffee]".
    const size_t open = line.find('(');
    const size_t close = open == std::string::npos ? std::string::npos : line.find(')', open);
    if (open == std::string::npos || close == std::string::npos) return reports::scrub(line);
    std::string module = line.substr(0, open);
    if (const size_t slash = module.find_last_of("/\\"); slash != std::string::npos) module = module.substr(slash + 1);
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
    if (const size_t b = line.find('[', close); b != std::string::npos) address = " " + line.substr(b);
    return reports::scrub(module + (inner.empty() ? offset : " · " + inner + offset) + address);
}

std::optional<Json> reportFromMarker(const std::string& text, const std::string& markerTime) {
    if (text.rfind(kMagic, 0) != 0) return std::nullopt;
    std::string version, started, os, renderer, display, crashKind, code, status, address, message, scene, level, hang;
    bool hangResolved = false, dump = false, inStack = false;
    std::vector<std::string> scopes, stack;
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (inStack) {
            if (line.rfind("stack-end", 0) == 0) inStack = false;
            else if (!line.empty() && stack.size() < 80) stack.push_back(cleanFrame(line.rfind("frame=", 0) == 0 ? line.substr(6) : line));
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
        else if (key == "hang") hang = value, hangResolved = false;
        else if (key == "hang_resolved") hangResolved = value == hang || hang.empty() ? true : hangResolved;
        else if (key == "crash" && crashKind.empty()) crashKind = value;
        else if (key == "code") code = value;
        else if (key == "status") status = value;
        else if (key == "address") address = value;
        else if (key == "message") message = value;
        else if (key == "scene") scene = value;
        else if (key == "level") level = value;
        else if (key == "scope" && scopes.size() < 40) scopes.push_back(value);
        else if (key == "stack-begin") inStack = true;
        else if (key == "frame" && stack.size() < 80) stack.push_back(cleanFrame(value));
        else if (key == "dump") dump = value == "1";
    }
    std::string summary, trigger;
    if (!crashKind.empty()) {
        trigger = crashKind;
        summary = "Plantage : " + describeCode(code) + " (" + code + ")";
        if (!scopes.empty()) summary += " · " + scopes.back();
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
    if (!os.empty()) j["system"]["os"] = os;
    if (!renderer.empty()) j["system"]["renderer"] = renderer;
    if (!display.empty()) j["system"]["display"] = display;
    j["trigger"] = trigger;
    j["session_started"] = started;
    j["crash"] = {{"kind", crashKind.empty() ? trigger : crashKind},
                  {"code", code},
                  {"description", crashKind.empty() ? summary : describeCode(code)},
                  {"status", status},
                  {"address", address},
                  {"message", message}};
    j["context"] = {{"scene", scene}, {"level", level}};
    j["scopes"] = scopes;
    j["stack"] = stack;
    if (!hang.empty()) j["hang_report"] = hang;
    j["dump"] = dump;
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
                if (auto file = reports::write(*report, dir)) {
                    written.push_back(*file);
                    if (fs::exists(dumpFile, ec)) {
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
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    g_symbols = SymInitialize(GetCurrentProcess(), nullptr, TRUE) == TRUE;
#else
    g_fd = ::open(g_marker.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_APPEND | O_CLOEXEC, 0644);
    if (g_fd < 0) return false;
    flock(g_fd, LOCK_EX | LOCK_NB);
#if defined(COSMIC_HAS_BACKTRACE)
    void* warm[2];
    backtrace(warm, 2);  // loads what backtrace() needs now, never inside a crash
#endif
#endif
    rawWrite(kMagic, std::strlen(kMagic));
    rawWrite("\n", 1);
    rawLine("version", COSMIC_VERSION_STRING);
    rawLine("started", reports::nowIso());
    rawLine("os", reports::osDescription());
    g_installed = true;

    std::set_terminate(onTerminate);
#ifdef _WIN32
    SetUnhandledExceptionFilter(onException);
    std::signal(SIGABRT, onAbortSignal);
#else
    stack_t ss{};
    ss.ss_sp = g_altStack;
    ss.ss_size = sizeof g_altStack;
    sigaltstack(&ss, nullptr);  // a stack overflow is reported too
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
