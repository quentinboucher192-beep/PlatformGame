#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "engine/core/Log.h"
#include "engine/core/Paths.h"
#include "tests/TestFramework.h"

#ifdef _WIN32
#define popen _popen
#define pclose _pclose
#endif

namespace {

std::string quoted(const std::string& s) {
#ifdef _WIN32
    return "\"" + s + "\"";
#else
    std::string out = "'";
    for (char c : s) out += c == '\'' ? std::string("'\\''") : std::string(1, c);
    return out + "'";
#endif
}

/// --jobs N: the suite over N processes of this program, test k in process k % N, each with its own temporary folder (so its
/// user folder and files apart). In one process the whole suite outgrew the CI's 6 hours a job (2.245: cut at 5 h 27).
int runJobs(const char* self, int jobs, const std::string& filter) {
    const auto base = std::filesystem::temp_directory_path() / "cosmic_tests_jobs";
    std::error_code ec;
    std::filesystem::remove_all(base, ec);
    std::vector<int> codes(static_cast<size_t>(jobs), 0);
    std::vector<std::string> lasts(static_cast<size_t>(jobs));
    std::mutex out;
    std::vector<std::thread> threads;
    for (int k = 0; k < jobs; ++k) {
        const auto dir = base / ("t" + std::to_string(k));
        std::filesystem::create_directories(dir, ec);
        std::string cmd = quoted(self) + " --shard " + std::to_string(k) + "/" + std::to_string(jobs) +
                          (filter.empty() ? "" : " " + quoted(filter)) + " 2>&1";
#ifdef _WIN32
        cmd = "set \"TMP=" + dir.string() + "\"&& set \"TEMP=" + dir.string() + "\"&& " + cmd;
#else
        cmd = "TMPDIR=" + quoted(dir.string()) + " " + cmd;
#endif
        // Lines are shown as they come, so a run cut by the CI's time limit still says how far it got.
        threads.emplace_back([&codes, &lasts, &out, k, cmd] {
            FILE* pipe = popen(cmd.c_str(), "r");
            if (!pipe) { codes[static_cast<size_t>(k)] = -1; return; }
            char buf[4096];
            while (std::fgets(buf, sizeof buf, pipe)) {
                const std::string line = buf;
                if (line.find_first_not_of("\r\n") != std::string::npos) lasts[static_cast<size_t>(k)] = line;
                std::lock_guard<std::mutex> lock(out);
                std::cout << "[" << k << "] " << line << std::flush;
            }
            codes[static_cast<size_t>(k)] = pclose(pipe);
        });
    }
    for (auto& t : threads) t.join();
    long passed = 0, failed = 0, checks = 0;
    bool ok = true;
    for (int k = 0; k < jobs; ++k) {
        long p = 0, f = 0, c = 0;
        if (std::sscanf(lasts[static_cast<size_t>(k)].c_str(), "%ld passed, %ld failed, %ld checks", &p, &f, &c) != 3) {
            std::cout << "[FAIL] process " << k << "/" << jobs << " ended without its summary (code " << codes[static_cast<size_t>(k)] << ")\n";
            ++failed;
        }
        passed += p, failed += f, checks += c;
        ok = ok && codes[static_cast<size_t>(k)] == 0;
    }
    std::cout << "\n" << passed << " passed, " << failed << " failed, " << checks << " checks (" << jobs << " processes)\n";
    std::filesystem::remove_all(base, ec);
    return ok && failed == 0 ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
    int shard = 0, shards = 1, jobs = 1;
    std::string filter;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--jobs" && i + 1 < argc)
            jobs = std::max(1, std::atoi(argv[++i]));
        else if (a == "--shard" && i + 1 < argc)
            std::sscanf(argv[++i], "%d/%d", &shard, &shards);
        else
            filter = a;
    }
    if (jobs > 1) return runJobs(argv[0], jobs, filter);

    // Isolated user folder so tests never touch real saves.
    auto tmp = std::filesystem::temp_directory_path() / "cosmic_tests_user";
    std::error_code ec;
    std::filesystem::remove_all(tmp, ec);
    cosmic::Paths::init(cosmic::Paths::toUtf8(tmp));
    cosmic::Log::setMinLevel(cosmic::LogLevel::Error);

    // The filter: a part of the tests' names; several separated by « | » (a test after another one, as in the full run).
    std::vector<std::string> filters;
    if (!filter.empty()) {
        const std::string& f = filter;
        for (size_t at = 0;;) {
            const size_t bar = f.find('|', at);
            filters.push_back(f.substr(at, bar == std::string::npos ? std::string::npos : bar - at));
            if (bar == std::string::npos) break;
            at = bar + 1;
        }
    }
    auto wanted = [&filters](const std::string& name) {
        if (filters.empty()) return true;
        for (const std::string& f : filters)
            if (name.find(f) != std::string::npos) return true;
        return false;
    };
    int passed = 0, failed = 0, rank = 0;
    for (auto& t : cosmic::test::registry()) {
        const bool turn = t.sliced || rank++ % std::max(1, shards) == shard;  // a sliced test in every process, its share each
        if (!turn || !wanted(t.name)) continue;
        cosmic::test::slice() = t.sliced ? cosmic::test::Slice{shard, std::max(1, shards)} : cosmic::test::Slice{};
        const std::string name = std::string(t.name) + (t.sliced && shards > 1 ? " [" + std::to_string(shard) + "/" + std::to_string(shards) + "]" : "");
        const auto start = std::chrono::steady_clock::now();
        const auto took = [&start] {
            return " (" + std::to_string(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - start).count()) + " s)";
        };
        try {
            t.fn();
            ++passed;
            std::cout << "[ OK ] " << name << took() << std::endl;
        } catch (const cosmic::test::Failure& f) {
            ++failed;
            std::cout << "[FAIL] " << name << took() << "\n       " << f.message << std::endl;
        } catch (const std::exception& e) {
            ++failed;
            std::cout << "[FAIL] " << name << took() << " (exception: " << e.what() << ")" << std::endl;
        }
    }
    std::cout << "\n" << passed << " passed, " << failed << " failed, " << cosmic::test::checks() << " checks\n";
    std::filesystem::remove_all(tmp, ec);
    SDL_Quit();
    return failed == 0 ? 0 : 1;
}
