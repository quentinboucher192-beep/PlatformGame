#include "engine/core/StackTrace.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>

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
#else
#include <csignal>
#include <dlfcn.h>
#include <sys/syscall.h>
#include <link.h>
#include <pthread.h>
#include <ucontext.h>
#include <unistd.h>
#if defined(__GLIBC__)
#include <execinfo.h>
#define COSMIC_STACK_BACKTRACE 1
#endif
#endif

#if defined(__GNUG__) && !defined(_MSC_VER)
#include <cxxabi.h>
#include <cstdlib>
#endif

namespace cosmic::stack {

std::string hex(uint64_t v) {
    char b[24];
    std::snprintf(b, sizeof b, "0x%016llx", static_cast<unsigned long long>(v));
    return b;
}

namespace {

std::string fileNameOf(const std::string& path) {
    const size_t s = path.find_last_of("/\\");
    return s == std::string::npos ? path : path.substr(s + 1);
}

std::string demangle(const char* name) {
    if (!name || !*name) return {};
#if defined(__GNUG__) && !defined(_MSC_VER)
    int status = 0;
    if (char* d = abi::__cxa_demangle(name, nullptr, nullptr, &status)) {
        std::string out = status == 0 ? std::string(d) : std::string(name);
        std::free(d);
        return out;
    }
#endif
    return name;
}

}  // namespace

std::string readableTypeName(const char* raw) {
    if (!raw || !*raw) return {};
    std::string s = raw;
    for (const char* p : {"class ", "struct "})  // MSVC's typeid names
        if (s.rfind(p, 0) == 0) return s.substr(std::strlen(p));
    // MSVC: ".?AVbad_alloc@std@@" (class) / ".?AU…" (struct): the names from the innermost, '@'-separated.
    if (s.rfind(".?A", 0) == 0 && s.size() > 4) {
        std::string body = s.substr(4);
        if (const size_t end = body.find("@@"); end != std::string::npos) body = body.substr(0, end);
        std::vector<std::string> parts;
        size_t at = 0;
        while (at <= body.size()) {
            const size_t next = body.find('@', at);
            parts.push_back(body.substr(at, next == std::string::npos ? std::string::npos : next - at));
            if (next == std::string::npos) break;
            at = next + 1;
        }
        std::string out;
        for (auto it = parts.rbegin(); it != parts.rend(); ++it) {
            if (it->empty()) continue;
            if (!out.empty()) out += "::";
            out += *it;
        }
        return out.empty() ? s : out;
    }
    // Itanium (GCC, Clang): "St9bad_alloc".
    std::string d = demangle(raw);
    return d.empty() ? s : d;
}

#ifdef _WIN32
namespace {
bool readable(const void* p, size_t n) {
    if (!p) return false;
    MEMORY_BASIC_INFORMATION mbi{};
    if (!VirtualQuery(p, &mbi, sizeof mbi) || mbi.State != MEM_COMMIT) return false;
    if (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return false;
    const auto* end = static_cast<const uint8_t*>(mbi.BaseAddress) + mbi.RegionSize;
    return static_cast<const uint8_t*>(p) + n <= end;
}
// The records MSVC writes for a throw (x64: offsets from the image's base).
struct ThrowInfoRva {
    uint32_t attributes;
    int32_t unwind, forwardCompat, catchableTypes;
};
struct CatchableTypeRva {
    uint32_t properties;
    int32_t type;
    int32_t mdisp, pdisp, vdisp;
    int32_t size, copy;
};
}  // namespace

const char* cppExceptionType(const void* record, const void** stdException) {
    if (stdException) *stdException = nullptr;
    const auto* er = static_cast<const EXCEPTION_RECORD*>(record);
    if (!er || er->ExceptionCode != 0xE06D7363 || er->NumberParameters < 3) return nullptr;
    const uint64_t magic = er->ExceptionInformation[0];
    if (magic != 0x19930520 && magic != 0x19930521 && magic != 0x19930522) return nullptr;
    const auto* object = reinterpret_cast<const uint8_t*>(er->ExceptionInformation[1]);
    const auto* info = reinterpret_cast<const ThrowInfoRva*>(er->ExceptionInformation[2]);
    const auto* base = er->NumberParameters >= 4 ? reinterpret_cast<const uint8_t*>(er->ExceptionInformation[3]) : nullptr;
    if (!info || !readable(info, sizeof *info)) return nullptr;  // a rethrow has no record of its own
#if defined(_WIN64)
    if (!base) return nullptr;
#else
    base = nullptr;  // 32 bits: plain pointers
#endif
    auto at = [&](int32_t rva) -> const uint8_t* { return base ? base + rva : reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(rva)); };
    const auto* arr = reinterpret_cast<const int32_t*>(at(info->catchableTypes));
    if (!readable(arr, sizeof(int32_t))) return nullptr;
    const int32_t n = arr[0];
    if (n <= 0 || n > 64 || !readable(arr, sizeof(int32_t) * static_cast<size_t>(n + 1))) return nullptr;
    const char* first = nullptr;
    for (int32_t i = 0; i < n; ++i) {
        const auto* ct = reinterpret_cast<const CatchableTypeRva*>(at(arr[1 + i]));
        if (!readable(ct, sizeof *ct)) continue;
        // TypeDescriptor: a vtable pointer, a spare pointer, then the decorated name.
        const auto* td = at(ct->type);
        if (!readable(td, 2 * sizeof(void*) + 8)) continue;
        const char* name = reinterpret_cast<const char*>(td + 2 * sizeof(void*));
        if (!first) first = name;
        if (stdException && object && std::strcmp(name, ".?AVexception@std@@") == 0 && readable(object + ct->mdisp, sizeof(void*)))
            *stdException = object + ct->mdisp;
    }
    return first;
}
#endif

// ------------------------------------------------------------------ capture of the calling thread

int capture(void** out, int max, int skip) {
    if (!out || max <= 0) return 0;
#ifdef _WIN32
    return static_cast<int>(CaptureStackBackTrace(static_cast<DWORD>(skip + 1), static_cast<DWORD>(std::min(max, 62)), out, nullptr));
#elif defined(COSMIC_STACK_BACKTRACE)
    void* tmp[kMaxFrames + 16];
    const int n = backtrace(tmp, std::min<int>(kMaxFrames + 16, max + skip + 1));
    int k = 0;
    for (int i = skip + 1; i < n && k < max; ++i) out[k++] = tmp[i];
    return k;
#else
    (void)skip;
    return 0;
#endif
}

// ------------------------------------------------------------------ symbols

namespace {
std::recursive_mutex g_symMutex;  // dbghelp is single-threaded
std::atomic<bool> g_symInit{false};
std::atomic<bool> g_symOk{false};
}  // namespace

void initSymbols() {
    std::lock_guard lock(g_symMutex);
    if (g_symInit.exchange(true)) return;
#ifdef _WIN32
    // The PDB next to the game first (the installer puts CosmicPlatformer.pdb there), then the usual places.
    wchar_t exe[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring dir = exe;
    if (const size_t s = dir.find_last_of(L"\\/"); s != std::wstring::npos) dir = dir.substr(0, s);
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES | SYMOPT_FAIL_CRITICAL_ERRORS | SYMOPT_NO_PROMPTS);
    g_symOk = SymInitializeW(GetCurrentProcess(), dir.c_str(), TRUE) == TRUE;
#else
    g_symOk = true;  // dladdr
#endif
}

bool symbolsReady() { return g_symOk.load(); }

std::vector<Frame> symbolize(void* const* frames, int n) {
    std::vector<Frame> out;
    if (!frames || n <= 0) return out;
    initSymbols();
    out.reserve(static_cast<size_t>(n));
#ifdef _WIN32
    std::lock_guard lock(g_symMutex);
    HANDLE proc = GetCurrentProcess();
    for (int i = 0; i < n; ++i) {
        Frame f;
        f.address = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(frames[i]));
        // A return address points after its call: its line is the call's (one byte before).
        const DWORD64 probe = f.address - (i > 0 && f.address > 0 ? 1 : 0);
        HMODULE mod = nullptr;
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               reinterpret_cast<LPCWSTR>(frames[i]), &mod) &&
            mod) {
            wchar_t path[MAX_PATH] = {};
            GetModuleFileNameW(mod, path, MAX_PATH);
            char utf8[MAX_PATH * 3] = {};
            WideCharToMultiByte(CP_UTF8, 0, path, -1, utf8, static_cast<int>(sizeof utf8), nullptr, nullptr);
            f.module = fileNameOf(utf8);
            f.moduleBase = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(mod));
            f.offset = f.address - f.moduleBase;
        }
        if (g_symOk) {
            alignas(SYMBOL_INFO) char buf[sizeof(SYMBOL_INFO) + 1024] = {};
            auto* sym = reinterpret_cast<SYMBOL_INFO*>(buf);
            sym->SizeOfStruct = sizeof(SYMBOL_INFO);
            sym->MaxNameLen = 1023;
            DWORD64 disp = 0;
            if (SymFromAddr(proc, probe, &disp, sym)) {
                f.function = sym->Name;
                f.functionOffset = f.address - sym->Address;
            }
            IMAGEHLP_LINE64 line{};
            line.SizeOfStruct = sizeof line;
            DWORD ldisp = 0;
            if (SymGetLineFromAddr64(proc, probe, &ldisp, &line) && line.FileName) {
                f.file = fileNameOf(line.FileName);
                f.line = static_cast<int>(line.LineNumber);
            }
        }
        out.push_back(std::move(f));
    }
#else
    for (int i = 0; i < n; ++i) {
        Frame f;
        f.address = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(frames[i]));
        const void* probe = reinterpret_cast<const void*>(f.address - (i > 0 && f.address > 0 ? 1 : 0));
        Dl_info info{};
#if defined(__GLIBC__)
        // With its symbol's size: an address past the end of the nearest exported symbol is in a function that
        // is not exported (static, in an anonymous namespace): its name stays unknown rather than a wrong one
        // (its module + offset still finds it, addr2line).
        ElfW(Sym)* sym = nullptr;
        const int found = dladdr1(probe, &info, reinterpret_cast<void**>(&sym), RTLD_DL_SYMENT);
        if (found != 0 && info.dli_sname && sym && sym->st_size > 0 &&
            reinterpret_cast<uintptr_t>(probe) >= reinterpret_cast<uintptr_t>(info.dli_saddr) + sym->st_size) {
            info.dli_sname = nullptr;
        }
#else
        const int found = dladdr(probe, &info);
#endif
        if (found != 0) {
            if (info.dli_fname) f.module = fileNameOf(info.dli_fname);
            f.moduleBase = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(info.dli_fbase));
            f.offset = f.address - f.moduleBase;
            if (info.dli_sname) {
                f.function = demangle(info.dli_sname);
                f.functionOffset = f.address - static_cast<uint64_t>(reinterpret_cast<uintptr_t>(info.dli_saddr));
            }
        }
        out.push_back(std::move(f));
    }
#endif
    return out;
}

std::vector<Frame> symbolize(const Raw& raw) { return symbolize(raw.frames, raw.count); }

std::string describe(const Frame& f) {
    std::string s = f.function.empty() ? std::string("?") : f.function;
    if (!f.file.empty()) s += " · " + f.file + ":" + std::to_string(f.line);
    char b[64];
    if (!f.module.empty()) {
        std::snprintf(b, sizeof b, "+0x%llx", static_cast<unsigned long long>(f.offset));
        s += " · " + f.module + b;
    } else {
        s += " · " + hex(f.address);
    }
    return s;
}

Json toJson(const Frame& f) {
    Json j = {{"address", hex(f.address)}, {"module", f.module}, {"offset", hex(f.offset)}, {"text", describe(f)}};
    if (!f.function.empty()) j["function"] = f.function;
    if (!f.file.empty()) {
        j["file"] = f.file;
        j["line"] = f.line;
    }
    return j;
}

Json toJson(const std::vector<Frame>& frames) {
    Json a = Json::array();
    for (const Frame& f : frames) a.push_back(toJson(f));
    return a;
}

// ------------------------------------------------------------------ modules

Json toJson(const Module& m) {
    Json j = {{"name", m.name}, {"base", hex(m.base)}, {"size", m.size}};
    if (m.timeDateStamp) {
        char b[16];
        std::snprintf(b, sizeof b, "%08X", m.timeDateStamp);
        j["timestamp"] = b;
    }
    if (!m.pdbGuid.empty()) {
        j["pdb"] = m.pdbName;
        j["pdb_guid"] = m.pdbGuid;
        j["pdb_age"] = m.pdbAge;
    }
    if (!m.buildId.empty()) j["build_id"] = m.buildId;
    if (!m.version.empty()) j["version"] = m.version;
    return j;
}

const Module* moduleOf(const std::vector<Module>& mods, uint64_t address) {
    for (const Module& m : mods)
        if (address >= m.base && address < m.base + m.size) return &m;
    return nullptr;
}

#ifdef _WIN32
namespace {
/// The CodeView record of a PE image in memory: its PDB name, GUID and age.
void readImageIdentity(const uint8_t* base, Module& m) {
    auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return;
    auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return;
    m.timeDateStamp = nt->FileHeader.TimeDateStamp;
    const IMAGE_DATA_DIRECTORY& dd = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG];
    if (!dd.VirtualAddress || !dd.Size) return;
    auto* dbg = reinterpret_cast<const IMAGE_DEBUG_DIRECTORY*>(base + dd.VirtualAddress);
    const size_t count = dd.Size / sizeof(IMAGE_DEBUG_DIRECTORY);
    for (size_t i = 0; i < count; ++i) {
        if (dbg[i].Type != IMAGE_DEBUG_TYPE_CODEVIEW || !dbg[i].AddressOfRawData || dbg[i].SizeOfData < 24) continue;
        const uint8_t* cv = base + dbg[i].AddressOfRawData;
        if (std::memcmp(cv, "RSDS", 4) != 0) continue;
        GUID g;
        std::memcpy(&g, cv + 4, sizeof g);
        uint32_t age = 0;
        std::memcpy(&age, cv + 20, 4);
        char b[64];
        std::snprintf(b, sizeof b, "{%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}", static_cast<unsigned long>(g.Data1), g.Data2, g.Data3, g.Data4[0],
                      g.Data4[1], g.Data4[2], g.Data4[3], g.Data4[4], g.Data4[5], g.Data4[6], g.Data4[7]);
        m.pdbGuid = b;
        m.pdbAge = age;
        const char* name = reinterpret_cast<const char*>(cv + 24);
        m.pdbName = fileNameOf(std::string(name, strnlen(name, dbg[i].SizeOfData - 24)));
        return;
    }
}

std::string fileVersion(const wchar_t* path) {
    using SizeFn = DWORD(WINAPI*)(LPCWSTR, LPDWORD);
    using InfoFn = BOOL(WINAPI*)(LPCWSTR, DWORD, DWORD, LPVOID);
    using QueryFn = BOOL(WINAPI*)(LPCVOID, LPCWSTR, LPVOID*, PUINT);
    static HMODULE ver = LoadLibraryW(L"version.dll");
    if (!ver) return {};
    auto size = reinterpret_cast<SizeFn>(reinterpret_cast<void*>(GetProcAddress(ver, "GetFileVersionInfoSizeW")));
    auto info = reinterpret_cast<InfoFn>(reinterpret_cast<void*>(GetProcAddress(ver, "GetFileVersionInfoW")));
    auto query = reinterpret_cast<QueryFn>(reinterpret_cast<void*>(GetProcAddress(ver, "VerQueryValueW")));
    if (!size || !info || !query) return {};
    DWORD h = 0;
    const DWORD n = size(path, &h);
    if (!n) return {};
    std::vector<uint8_t> data(n);
    if (!info(path, 0, n, data.data())) return {};
    VS_FIXEDFILEINFO* fi = nullptr;
    UINT len = 0;
    if (!query(data.data(), L"\\", reinterpret_cast<void**>(&fi), &len) || !fi) return {};
    char b[64];
    std::snprintf(b, sizeof b, "%u.%u.%u.%u", HIWORD(fi->dwFileVersionMS), LOWORD(fi->dwFileVersionMS), HIWORD(fi->dwFileVersionLS), LOWORD(fi->dwFileVersionLS));
    return b;
}
}  // namespace

std::vector<Module> modules() {
    std::vector<Module> out;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snap == INVALID_HANDLE_VALUE) return out;
    MODULEENTRY32W me{};
    me.dwSize = sizeof me;
    for (BOOL ok = Module32FirstW(snap, &me); ok; ok = Module32NextW(snap, &me)) {
        Module m;
        char utf8[MAX_PATH * 3] = {};
        WideCharToMultiByte(CP_UTF8, 0, me.szModule, -1, utf8, static_cast<int>(sizeof utf8), nullptr, nullptr);
        m.name = utf8;
        m.base = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(me.modBaseAddr));
        m.size = me.modBaseSize;
        readImageIdentity(me.modBaseAddr, m);
        m.version = fileVersion(me.szExePath);
        out.push_back(std::move(m));
    }
    CloseHandle(snap);
    return out;
}
#else
namespace {
int addModule(dl_phdr_info* info, size_t, void* data) {
    auto* out = static_cast<std::vector<Module>*>(data);
    Module m;
    std::string path = info->dlpi_name ? info->dlpi_name : "";
    if (path.empty() && out->empty()) {
        char exe[4096] = {};
        const ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
        if (n > 0) path.assign(exe, static_cast<size_t>(n));
    }
    if (path.empty()) return 0;  // the vDSO
    m.name = fileNameOf(path);
    uint64_t lo = UINT64_MAX, hi = 0;
    for (int i = 0; i < info->dlpi_phnum; ++i) {
        const ElfW(Phdr)& ph = info->dlpi_phdr[i];
        if (ph.p_type == PT_LOAD) {
            lo = std::min<uint64_t>(lo, ph.p_vaddr);
            hi = std::max<uint64_t>(hi, ph.p_vaddr + ph.p_memsz);
        } else if (ph.p_type == PT_NOTE && m.buildId.empty()) {
            const auto* p = reinterpret_cast<const uint8_t*>(info->dlpi_addr + ph.p_vaddr);
            const uint8_t* end = p + ph.p_memsz;
            while (p + sizeof(ElfW(Nhdr)) <= end) {
                const auto* nh = reinterpret_cast<const ElfW(Nhdr)*>(p);
                const uint8_t* name = p + sizeof(ElfW(Nhdr));
                const uint8_t* desc = name + ((nh->n_namesz + 3) & ~3u);
                if (desc + nh->n_descsz > end) break;
                if (nh->n_type == NT_GNU_BUILD_ID && nh->n_namesz == 4 && std::memcmp(name, "GNU", 4) == 0) {
                    static const char* kHex = "0123456789abcdef";
                    for (uint32_t k = 0; k < nh->n_descsz; ++k) {
                        m.buildId += kHex[desc[k] >> 4];
                        m.buildId += kHex[desc[k] & 15];
                    }
                    break;
                }
                p = desc + ((nh->n_descsz + 3) & ~3u);
            }
        }
    }
    m.base = static_cast<uint64_t>(info->dlpi_addr) + (lo == UINT64_MAX ? 0 : lo);
    m.size = hi > lo ? hi - lo : 0;
    out->push_back(std::move(m));
    return 0;
}
}  // namespace

std::vector<Module> modules() {
    std::vector<Module> out;
    dl_iterate_phdr(addModule, &out);
    return out;
}
#endif

// ------------------------------------------------------------------ the main thread, from another thread

namespace {
std::atomic<bool> g_mainRegistered{false};
#ifdef _WIN32
HANDLE g_mainThread = nullptr;
DWORD g_mainTid = 0;

#if defined(_M_X64) || defined(__x86_64__)
/// The frames of a suspended thread from its context (x64 unwinding tables: nothing allocated).
int walk(CONTEXT ctx, void** out, int max) {
    int n = 0;
    for (; n < max && ctx.Rip; ++n) {
        out[n] = reinterpret_cast<void*>(ctx.Rip);
        DWORD64 imageBase = 0;
        PRUNTIME_FUNCTION fn = RtlLookupFunctionEntry(ctx.Rip, &imageBase, nullptr);
        if (!fn) {  // a leaf function: its return address is on top of the stack
            MEMORY_BASIC_INFORMATION mbi{};
            if (!VirtualQuery(reinterpret_cast<void*>(ctx.Rsp), &mbi, sizeof mbi) || mbi.State != MEM_COMMIT) break;
            ctx.Rip = *reinterpret_cast<DWORD64*>(ctx.Rsp);
            ctx.Rsp += 8;
        } else {
            void* handlerData = nullptr;
            DWORD64 establisher = 0;
            RtlVirtualUnwind(UNW_FLAG_NHANDLER, imageBase, ctx.Rip, fn, &ctx, &handlerData, &establisher, nullptr);
        }
    }
    return n;
}

void registersOf(const CONTEXT& c, std::vector<std::pair<std::string, uint64_t>>& r) {
    r = {{"rip", c.Rip}, {"rsp", c.Rsp}, {"rbp", c.Rbp}, {"rax", c.Rax}, {"rbx", c.Rbx}, {"rcx", c.Rcx}, {"rdx", c.Rdx},
         {"rsi", c.Rsi}, {"rdi", c.Rdi}, {"r8", c.R8},   {"r9", c.R9},   {"r10", c.R10}, {"r11", c.R11}, {"r12", c.R12},
         {"r13", c.R13}, {"r14", c.R14}, {"r15", c.R15}, {"eflags", c.EFlags}};
}
#endif
#else
pthread_t g_mainPthread{};
int g_signal = 0;
std::atomic<int> g_request{0};  // 1: asked, 2: done
void* g_frames[kMaxFrames];
int g_count = 0;
uint64_t g_regs[18];
bool g_haveRegs = false;

void onCaptureSignal(int, siginfo_t*, void* uc) {
    if (g_request.load(std::memory_order_acquire) != 1) return;
#if defined(COSMIC_STACK_BACKTRACE)
    g_count = backtrace(g_frames, kMaxFrames);
#else
    g_count = 0;
#endif
    g_haveRegs = false;
#if defined(__x86_64__)
    if (uc) {
        const auto* ctx = static_cast<const ucontext_t*>(uc);
        const greg_t* g = ctx->uc_mcontext.gregs;
        const int ids[18] = {REG_RIP, REG_RSP, REG_RBP, REG_RAX, REG_RBX, REG_RCX, REG_RDX, REG_RSI, REG_RDI,
                             REG_R8,  REG_R9,  REG_R10, REG_R11, REG_R12, REG_R13, REG_R14, REG_R15, REG_EFL};
        for (int i = 0; i < 18; ++i) g_regs[i] = static_cast<uint64_t>(g[ids[i]]);
        g_haveRegs = true;
    }
#else
    (void)uc;
#endif
    g_request.store(2, std::memory_order_release);
}
#endif
}  // namespace

#ifdef _WIN32
int walkContext(const void* context, void** out, int max) {
#if defined(_M_X64) || defined(__x86_64__)
    if (!context) return 0;
    return walk(*static_cast<const CONTEXT*>(context), out, max);
#else
    (void)context;
    (void)out;
    (void)max;
    return 0;
#endif
}

#if defined(_M_X64) || defined(__x86_64__)
namespace {
/// The walk of a thread that runs again: its stack may change meanwhile. MSVC: a fault while reading it ends the
/// walk (the frames read so far kept); other compilers walk it the same, unguarded (their builds are not shipped).
int walkRunning(const CONTEXT& ctx, void** out, int max) {
    for (int i = 0; i < max; ++i) out[i] = nullptr;
#if defined(_MSC_VER)
    __try {
        return walk(ctx, out, max);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        int n = 0;
        while (n < max && out[n]) ++n;
        return n;
    }
#else
    return walk(ctx, out, max);
#endif
}
}  // namespace
#endif

int captureThread(void* thread, void** out, int max, void* context) {
#if defined(_M_X64) || defined(__x86_64__)
    HANDLE t = static_cast<HANDLE>(thread);
    if (!t || SuspendThread(t) == static_cast<DWORD>(-1)) return 0;
    CONTEXT ctx{};
    ctx.ContextFlags = CONTEXT_FULL;
    const BOOL got = GetThreadContext(t, &ctx);
    ResumeThread(t);  // before the walk: never a lock of the loader waited for while its holder is suspended
    if (!got) return 0;
    if (context) *static_cast<CONTEXT*>(context) = ctx;
    return walkRunning(ctx, out, max);
#else
    (void)thread;
    (void)out;
    (void)max;
    (void)context;
    return 0;
#endif
}

void forEachRegister(const void* context, void (*fn)(const char*, uint64_t, void*), void* user) {
#if defined(_M_X64) || defined(__x86_64__)
    if (!context) return;
    const CONTEXT& c = *static_cast<const CONTEXT*>(context);
    const struct {
        const char* name;
        uint64_t value;
    } regs[] = {{"rip", c.Rip}, {"rsp", c.Rsp}, {"rbp", c.Rbp}, {"rax", c.Rax}, {"rbx", c.Rbx}, {"rcx", c.Rcx},
                {"rdx", c.Rdx}, {"rsi", c.Rsi}, {"rdi", c.Rdi}, {"r8", c.R8},   {"r9", c.R9},   {"r10", c.R10},
                {"r11", c.R11}, {"r12", c.R12}, {"r13", c.R13}, {"r14", c.R14}, {"r15", c.R15}, {"eflags", c.EFlags}};
    for (const auto& r : regs) fn(r.name, r.value, user);
#else
    (void)context;
    (void)fn;
    (void)user;
#endif
}
#endif

uint64_t currentThreadId() {
#ifdef _WIN32
    return GetCurrentThreadId();
#else
    return static_cast<uint64_t>(syscall(SYS_gettid));
#endif
}

namespace {
std::atomic<uint64_t> g_mainId{0};
}

uint64_t mainThreadId() { return g_mainId.load(); }

void registerMainThread() {
    // Called again from another thread (the tests): that one is the main thread from now on.
    if (g_mainRegistered.load() && g_mainId.load() == currentThreadId()) return;
#ifdef _WIN32
    HANDLE h = nullptr;
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &h,
                         THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, 0))
        return;
    if (g_mainThread) CloseHandle(g_mainThread);
    g_mainThread = h;
    g_mainTid = GetCurrentThreadId();
#else
    if (!g_mainRegistered.load()) {
#if defined(SIGRTMIN)
        g_signal = SIGRTMIN + 4;
#else
        g_signal = SIGUSR2;
#endif
        struct sigaction sa{};
        sa.sa_sigaction = onCaptureSignal;
        sa.sa_flags = SA_SIGINFO | SA_RESTART;
        sigemptyset(&sa.sa_mask);
        if (sigaction(g_signal, &sa, nullptr) != 0) return;
#if defined(COSMIC_STACK_BACKTRACE)
        void* warm[2];
        backtrace(warm, 2);  // what backtrace() loads, loaded now (never inside the handler)
#endif
    }
    g_mainPthread = pthread_self();
#endif
    initSymbols();
    g_mainId = currentThreadId();
    g_mainRegistered = true;
}

bool mainThreadRegistered() { return g_mainRegistered.load(); }

bool captureMainThread(Raw& out, std::vector<std::pair<std::string, uint64_t>>* regs, std::string* why, int timeoutMs) {
    out.count = 0;
    auto fail = [&](const char* w) {
        if (why) *why = w;
        return false;
    };
    if (!g_mainRegistered.load()) return fail("fil principal inconnu");
#ifdef _WIN32
    if (GetCurrentThreadId() == g_mainTid) return fail("appelé depuis le fil principal");
#if defined(_M_X64) || defined(__x86_64__)
    (void)timeoutMs;
    // Stopped the time to read its registers (nothing allocated meanwhile: it may hold the heap's lock), then walked.
    CONTEXT ctx{};
    out.count = captureThread(g_mainThread, out.frames, kMaxFrames, &ctx);
    if (out.count <= 0) return fail("contexte du fil principal illisible (SuspendThread ou GetThreadContext)");
    if (regs) registersOf(ctx, *regs);
    return true;
#else
    (void)regs;
    (void)timeoutMs;
    return fail("architecture non prise en charge");
#endif
#else
    if (pthread_equal(pthread_self(), g_mainPthread)) return fail("appelé depuis le fil principal");
    int expected = 0;
    if (!g_request.compare_exchange_strong(expected, 1)) return fail("une capture est déjà en cours");
    if (pthread_kill(g_mainPthread, g_signal) != 0) {
        g_request = 0;
        return fail("signal refusé");
    }
    const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (g_request.load(std::memory_order_acquire) != 2) {
        if (std::chrono::steady_clock::now() > until) {
            // The handler may still run later: it only writes the fixed buffers, read by nobody until asked again.
            g_request = 0;
            return fail("le fil principal n'a pas répondu au signal");
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    // backtrace() inside the handler starts with the handler and the signal's trampoline, then the interrupted
    // instruction itself (the unwinder reads it from the signal's frame): from there.
    int first = -1;
    if (g_haveRegs)
        for (int i = 0; i < g_count && i < 8 && first < 0; ++i)
            if (reinterpret_cast<uintptr_t>(g_frames[i]) == static_cast<uintptr_t>(g_regs[0])) first = i;
    if (first < 0) {
        // Not found (no registers): past the handler (named by dladdr, or its own code) and the trampoline.
        first = 0;
        const uintptr_t handler = reinterpret_cast<uintptr_t>(&onCaptureSignal);
        for (int i = 0; i < g_count && i < 4; ++i) {
            const uintptr_t a = reinterpret_cast<uintptr_t>(g_frames[i]);
            Dl_info info{};
            const bool named = dladdr(g_frames[i], &info) && info.dli_sname && std::strstr(info.dli_sname, "onCaptureSignal");
            if (named || (a >= handler && a < handler + 512)) first = i + 1;
        }
        if (first < g_count && first > 0) ++first;  // the kernel's return trampoline (__restore_rt)
    }
    if (g_haveRegs) {
        // The interrupted instruction itself, first (backtrace's own copy of it is only a return address).
        out.frames[out.count++] = reinterpret_cast<void*>(static_cast<uintptr_t>(g_regs[0]));
        for (int i = first; i < g_count && out.count < kMaxFrames; ++i)
            if (g_frames[i] != out.frames[0]) out.frames[out.count++] = g_frames[i];
    } else {
        for (int i = first; i < g_count && out.count < kMaxFrames; ++i) out.frames[out.count++] = g_frames[i];
    }
    if (regs) {
        regs->clear();
        if (g_haveRegs) {
            static const char* kNames[18] = {"rip", "rsp", "rbp", "rax", "rbx", "rcx", "rdx", "rsi", "rdi",
                                             "r8",  "r9",  "r10", "r11", "r12", "r13", "r14", "r15", "eflags"};
            for (int i = 0; i < 18; ++i) regs->emplace_back(kNames[i], g_regs[i]);
        }
    }
    g_request = 0;
    return out.count > 0 || fail("pile vide");
#endif
}

}  // namespace cosmic::stack
