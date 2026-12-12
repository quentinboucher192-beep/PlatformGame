#include "engine/core/SystemStats.h"

#include <cstdio>
#include <cstring>
#include <thread>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <psapi.h>
#include <dxgi.h>
#else
#include <fcntl.h>
#include <sys/resource.h>
#include <unistd.h>
#if defined(__GLIBC__)
#include <malloc.h>
#endif
#endif

#if defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
#include <intrin.h>
#define COSMIC_CPUID_MSVC 1
#elif (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
#include <cpuid.h>
#define COSMIC_CPUID_GCC 1
#endif

namespace cosmic::sysinfo {

#ifndef _WIN32
namespace {
/// A /proc file read into `buf` (no allocation). Returns its length.
size_t readProc(const char* path, char* buf, size_t cap) {
    const int fd = ::open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return 0;
    size_t n = 0;
    while (n + 1 < cap) {
        const ssize_t r = ::read(fd, buf + n, cap - 1 - n);
        if (r <= 0) break;
        n += static_cast<size_t>(r);
    }
    ::close(fd);
    buf[n] = '\0';
    return n;
}

/// "VmRSS:	  123456 kB" → bytes (0 when absent).
uint64_t field(const char* text, const char* key) {
    const char* p = std::strstr(text, key);
    if (!p) return 0;
    p += std::strlen(key);
    while (*p == ' ' || *p == '\t' || *p == ':') ++p;
    uint64_t v = 0;
    while (*p >= '0' && *p <= '9') v = v * 10 + static_cast<uint64_t>(*p++ - '0');
    return v * 1024;
}
}  // namespace
#endif

Memory memory() {
    Memory m;
#ifdef _WIN32
    using Fn = BOOL(WINAPI*)(HANDLE, PPROCESS_MEMORY_COUNTERS, DWORD);
    static Fn getInfo = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "K32GetProcessMemoryInfo")));
    PROCESS_MEMORY_COUNTERS_EX pc{};
    pc.cb = sizeof pc;
    if (getInfo && getInfo(GetCurrentProcess(), reinterpret_cast<PPROCESS_MEMORY_COUNTERS>(&pc), sizeof pc)) {
        m.workingSet = pc.WorkingSetSize;
        m.peakWorkingSet = pc.PeakWorkingSetSize;
        m.privateBytes = pc.PrivateUsage;
        m.commit = pc.PagefileUsage;
        m.peakCommit = pc.PeakPagefileUsage;
        m.valid = true;
    }
    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof ms;
    if (GlobalMemoryStatusEx(&ms)) {
        m.totalPhys = ms.ullTotalPhys;
        m.availPhys = ms.ullAvailPhys;
        m.totalPageFile = ms.ullTotalPageFile;
        m.availPageFile = ms.ullAvailPageFile;
        m.loadPercent = static_cast<int>(ms.dwMemoryLoad);
        m.virtualSize = ms.ullTotalVirtual - ms.ullAvailVirtual;
        m.valid = true;
    }
#else
    char buf[4096];
    if (readProc("/proc/self/status", buf, sizeof buf)) {
        m.workingSet = field(buf, "VmRSS");
        m.peakWorkingSet = field(buf, "VmHWM");
        m.privateBytes = field(buf, "VmData");
        m.commit = field(buf, "VmSize");
        m.virtualSize = m.commit;
        m.valid = true;
    }
    char mi[4096];
    if (readProc("/proc/meminfo", mi, sizeof mi)) {
        m.totalPhys = field(mi, "MemTotal");
        m.availPhys = field(mi, "MemAvailable");
        m.totalPageFile = field(mi, "SwapTotal");
        m.availPageFile = field(mi, "SwapFree");
        if (m.totalPhys) m.loadPercent = static_cast<int>(100 - m.availPhys * 100 / m.totalPhys);
        m.valid = true;
    }
#endif
    return m;
}

uint64_t pageFaults() {
#ifdef _WIN32
    using Fn = BOOL(WINAPI*)(HANDLE, PPROCESS_MEMORY_COUNTERS, DWORD);
    static Fn getInfo = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "K32GetProcessMemoryInfo")));
    PROCESS_MEMORY_COUNTERS pc{};
    pc.cb = sizeof pc;
    if (getInfo && getInfo(GetCurrentProcess(), &pc, sizeof pc)) return pc.PageFaultCount;
    return 0;
#else
    rusage u{};
    if (getrusage(RUSAGE_SELF, &u) != 0) return 0;
    return static_cast<uint64_t>(u.ru_minflt) + static_cast<uint64_t>(u.ru_majflt);
#endif
}

#ifdef _WIN32
namespace {
// HeapSummary (Windows 10 and later), looked up at run time: its declaration depends on the SDK.
struct HeapSummaryData {
    DWORD cb;
    SIZE_T cbAllocated, cbCommitted, cbReserved, cbMaxReserve;
};
using HeapSummaryFn = BOOL(WINAPI*)(HANDLE, DWORD, HeapSummaryData*);
HeapSummaryFn heapSummaryFn() {
    static HeapSummaryFn fn = reinterpret_cast<HeapSummaryFn>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "HeapSummary")));
    return fn;
}
}  // namespace
#endif

Heap heap() {
    Heap h;
#ifdef _WIN32
    if (HeapSummaryFn fn = heapSummaryFn()) {
        HeapSummaryData d{};
        d.cb = sizeof d;
        if (fn(GetProcessHeap(), 0, &d)) {
            h.used = d.cbAllocated;
            h.committed = d.cbCommitted;
            h.valid = true;
        }
    }
#elif defined(__GLIBC__)
    const struct mallinfo2 mi = mallinfo2();
    h.used = static_cast<uint64_t>(mi.uordblks) + static_cast<uint64_t>(mi.hblkhd);
    h.committed = static_cast<uint64_t>(mi.arena) + static_cast<uint64_t>(mi.hblkhd);
    h.valid = true;
#endif
    return h;
}

bool trimHeap() {
#ifdef _WIN32
    return HeapCompact(GetProcessHeap(), 0) != 0 || GetLastError() == NO_ERROR;
#elif defined(__GLIBC__)
    malloc_trim(0);
    return true;
#else
    return false;
#endif
}

void tuneHeap() {
#if defined(__GLIBC__)
    mallopt(M_MMAP_THRESHOLD, 1 << 20);
#endif
}

std::string bytesText(uint64_t b) {
    char out[48];
    const double v = static_cast<double>(b);
    if (v >= 1024.0 * 1024.0 * 1024.0) std::snprintf(out, sizeof out, "%.2f Go", v / (1024.0 * 1024.0 * 1024.0));
    else if (v >= 1024.0 * 1024.0) std::snprintf(out, sizeof out, "%.0f Mo", v / (1024.0 * 1024.0));
    else std::snprintf(out, sizeof out, "%.0f Ko", v / 1024.0);
    for (char* p = out; *p; ++p)
        if (*p == '.') *p = ',';
    return out;
}

Json toJson(const Memory& m) {
    Json j = Json::object();
    if (!m.valid) return j;
    auto mb = [](uint64_t b) { return static_cast<int64_t>(b / (1024 * 1024)); };
    j["process"] = {{"working_set_mb", mb(m.workingSet)}, {"peak_working_set_mb", mb(m.peakWorkingSet)}, {"private_mb", mb(m.privateBytes)},
                    {"commit_mb", mb(m.commit)}, {"virtual_mb", mb(m.virtualSize)}};
    if (m.peakCommit) j["process"]["peak_commit_mb"] = mb(m.peakCommit);
    j["system"] = {{"total_mb", mb(m.totalPhys)}, {"available_mb", mb(m.availPhys)}, {"load_percent", m.loadPercent},
#ifdef _WIN32
                   {"commit_limit_mb", mb(m.totalPageFile)}, {"commit_available_mb", mb(m.availPageFile)}
#else
                   {"swap_total_mb", mb(m.totalPageFile)}, {"swap_free_mb", mb(m.availPageFile)}
#endif
    };
    return j;
}

std::string cpuName() {
    unsigned int r[12] = {};
#if defined(COSMIC_CPUID_MSVC)
    int info[4] = {};
    __cpuid(info, static_cast<int>(0x80000000u));
    if (static_cast<unsigned>(info[0]) < 0x80000004u) return {};
    for (unsigned i = 0; i < 3; ++i) {
        __cpuid(info, static_cast<int>(0x80000002u + i));
        std::memcpy(r + i * 4, info, sizeof info);
    }
#elif defined(COSMIC_CPUID_GCC)
    unsigned int a = 0, b = 0, c = 0, d = 0;
    if (!__get_cpuid(0x80000000u, &a, &b, &c, &d) || a < 0x80000004u) return {};
    for (unsigned i = 0; i < 3; ++i) __get_cpuid(0x80000002u + i, &r[i * 4], &r[i * 4 + 1], &r[i * 4 + 2], &r[i * 4 + 3]);
#else
    return {};
#endif
    char name[49] = {};
    std::memcpy(name, r, 48);
    std::string s = name;
    const size_t a0 = s.find_first_not_of(' ');
    return a0 == std::string::npos ? std::string() : s.substr(a0, s.find_last_not_of(' ') - a0 + 1);
}

int cpuCores() { return static_cast<int>(std::thread::hardware_concurrency()); }

int ramMb() {
#ifdef _WIN32
    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof ms;
    if (GlobalMemoryStatusEx(&ms)) return static_cast<int>(ms.ullTotalPhys / (1024 * 1024));
    return 0;
#else
    const long pages = sysconf(_SC_PHYS_PAGES), size = sysconf(_SC_PAGE_SIZE);
    return pages > 0 && size > 0 ? static_cast<int>(static_cast<uint64_t>(pages) * static_cast<uint64_t>(size) / (1024 * 1024)) : 0;
#endif
}

Gpu gpu() {
    Gpu g;
#ifdef _WIN32
    using Create = HRESULT(WINAPI*)(REFIID, void**);
    HMODULE dxgi = LoadLibraryW(L"dxgi.dll");
    if (!dxgi) return g;
    auto create = reinterpret_cast<Create>(reinterpret_cast<void*>(GetProcAddress(dxgi, "CreateDXGIFactory1")));
    IDXGIFactory1* f = nullptr;
    if (create && SUCCEEDED(create(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&f))) && f) {
        IDXGIAdapter1* a = nullptr;
        if (SUCCEEDED(f->EnumAdapters1(0, &a)) && a) {
            DXGI_ADAPTER_DESC1 d{};
            if (SUCCEEDED(a->GetDesc1(&d))) {
                char utf8[512] = {};
                WideCharToMultiByte(CP_UTF8, 0, d.Description, -1, utf8, static_cast<int>(sizeof utf8), nullptr, nullptr);
                g.name = utf8;
                g.vendor = d.VendorId;
                g.device = d.DeviceId;
                g.videoMemory = d.DedicatedVideoMemory;
            }
            LARGE_INTEGER v{};
            if (SUCCEEDED(a->CheckInterfaceSupport(__uuidof(IDXGIDevice), &v))) {
                char b[64];
                std::snprintf(b, sizeof b, "%u.%u.%u.%u", static_cast<unsigned>(HIWORD(v.HighPart)), static_cast<unsigned>(LOWORD(v.HighPart)),
                              static_cast<unsigned>(HIWORD(v.LowPart)), static_cast<unsigned>(LOWORD(v.LowPart)));
                g.driver = b;
            }
            a->Release();
        }
        f->Release();
    }
#endif
    return g;
}

}  // namespace cosmic::sysinfo
