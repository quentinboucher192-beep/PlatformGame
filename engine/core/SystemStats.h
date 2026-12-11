#pragma once

// 2.132 (docs/PERFORMANCE.md « Ce qu'un rapport contient »): the memory of the game and of the computer, its
// processor and its graphics card, as a report tells them: in every report (performance, hang, crash), at the
// moment it is written — a crash's memory read inside its handler (memory() allocates nothing: Windows' own
// counters, Linux's /proc read into a buffer on the stack).

#include <cstdint>
#include <string>

#include "engine/core/Json.h"

namespace cosmic::sysinfo {

struct Memory {
    bool valid = false;
    // The game.
    uint64_t workingSet = 0;      // in RAM now (Linux: VmRSS)
    uint64_t peakWorkingSet = 0;  // the most it had in RAM (VmHWM)
    uint64_t privateBytes = 0;    // its own memory, RAM or page file (Windows: PrivateUsage; Linux: VmData)
    uint64_t commit = 0;          // committed (Windows: PagefileUsage; Linux: VmSize)
    uint64_t peakCommit = 0;      // Windows: PeakPagefileUsage
    uint64_t virtualSize = 0;     // its address space in use
    // The computer.
    uint64_t totalPhys = 0, availPhys = 0;
    uint64_t totalPageFile = 0, availPageFile = 0;  // Windows: the commit limit; Linux: the swap
    int loadPercent = -1;                           // the share of RAM in use
};
/// Now. Allocates nothing (usable inside a crash handler).
Memory memory();
Json toJson(const Memory& m);
/// "1,25 Go", "512 Mo" (French units).
std::string bytesText(uint64_t bytes);

/// The processor: its name (cpuid), its logical cores; the RAM of the computer (MB).
std::string cpuName();
int cpuCores();
int ramMb();

/// The graphics card (Windows: DXGI's first adapter, its driver's version; "" elsewhere or unknown).
struct Gpu {
    std::string name, driver;
    uint64_t videoMemory = 0;
    uint32_t vendor = 0, device = 0;
};
Gpu gpu();

}  // namespace cosmic::sysinfo
