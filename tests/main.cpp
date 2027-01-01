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

/// --claim DIR: the test of rank `rank` is this process's if it is the first to make DIR/rank. A file that can neither be made
/// nor found there (the folder gone) runs the test all the same: twice is better than never.
bool claim(const std::filesystem::path& dir, int rank) {
    const auto path = dir / std::to_string(rank);
#ifdef _WIN32
    FILE* f = _wfopen(path.c_str(), L"wx");
#else
    FILE* f = std::fopen(path.c_str(), "wx");
#endif
    if (f) {
        std::fclose(f);
        return true;
    }
    std::error_code ec;
    return !std::filesystem::exists(path, ec);
}

/// The tests a run takes, in the registry's order (a part of a name; several separated by « | »).
bool wanted(const std::string& filter, const std::string& name) {
    if (filter.empty()) return true;
    for (size_t at = 0;;) {
        const size_t bar = filter.find('|', at);
        if (name.find(filter.substr(at, bar == std::string::npos ? std::string::npos : bar - at)) != std::string::npos) return true;
        if (bar == std::string::npos) return false;
        at = bar + 1;
    }
}

/// --jobs N: the suite over N processes of this program, each with its own temporary folder (so its user folder and files
/// apart). In one process the whole suite outgrew the CI's 6 hours a job (2.245: cut at 5 h 27). 2.249: each process takes the
/// next test nobody has taken yet (--claim), no longer every N-th one: a process that drew the long tests (the world rebuilt by
/// the generator, the raids simulated) left the others idle and the job cut at 6 h, three versions in a row.
int runJobs(const char* self, int jobs, const std::string& filter) {
    const auto base = std::filesystem::temp_directory_path() / "cosmic_tests_jobs";
    std::error_code ec;
    std::filesystem::remove_all(base, ec);
    const auto claims = base / "claims";
    std::filesystem::create_directories(claims, ec);
    std::vector<int> codes(static_cast<size_t>(jobs), 0);
    std::vector<std::string> lasts(static_cast<size_t>(jobs));
    std::vector<std::pair<long, std::string>> took;
    std::mutex out;
    std::vector<std::thread> threads;
    for (int k = 0; k < jobs; ++k) {
        const auto dir = base / ("t" + std::to_string(k));
        std::filesystem::create_directories(dir, ec);
        std::string cmd = quoted(self) + " --shard " + std::to_string(k) + "/" + std::to_string(jobs) + " --claim " +
                          quoted(claims.string()) + (filter.empty() ? "" : " " + quoted(filter)) + " 2>&1";
#ifdef _WIN32
        cmd = "set \"TMP=" + dir.string() + "\"&& set \"TEMP=" + dir.string() + "\"&& " + cmd;
#else
        cmd = "TMPDIR=" + quoted(dir.string()) + " " + cmd;
#endif
        // Lines are shown as they come, so a run cut by the CI's time limit still says how far it got.
        threads.emplace_back([&codes, &lasts, &out, &took, k, cmd] {
            FILE* pipe = popen(cmd.c_str(), "r");
            if (!pipe) { codes[static_cast<size_t>(k)] = -1; return; }
            char buf[4096];
            while (std::fgets(buf, sizeof buf, pipe)) {
                const std::string line = buf;
                if (line.find_first_not_of("\r\n") != std::string::npos) lasts[static_cast<size_t>(k)] = line;
                std::lock_guard<std::mutex> lock(out);
                std::cout << "[" << k << "] " << line << std::flush;
                long secs = 0;  // « [ OK ] name (12 s) »: the longest are listed at the end, where to look when the job runs long
                const size_t open = line.rfind(" (");
                if (line.rfind("[ OK ] ", 0) == 0 && open != std::string::npos && std::sscanf(line.c_str() + open, " (%ld s)", &secs) == 1)
                    took.emplace_back(secs, line.substr(7, open - 7));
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
    // Every test taken once: as many claims as tests to run (a sliced test runs in every process and claims nothing).
    long expected = 0, made = 0;
    for (const auto& t : cosmic::test::registry()) expected += !t.sliced && wanted(filter, t.name);
    for (const auto& e : std::filesystem::directory_iterator(claims, ec)) made += e.is_regular_file(ec);
    if (made != expected) {
        std::cout << "[FAIL] " << made << " tests taken by the processes, " << expected << " to run\n";
        ++failed;
    }
    std::sort(took.begin(), took.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    std::cout << "\nThe longest:\n";
    for (size_t i = 0; i < took.size() && i < 20; ++i) std::cout << "  " << took[i].first << " s  " << took[i].second << "\n";
    std::cout << "\n" << passed << " passed, " << failed << " failed, " << checks << " checks (" << jobs << " processes)\n";
    std::filesystem::remove_all(base, ec);
    return ok && failed == 0 ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
    int shard = 0, shards = 1, jobs = 1;
    std::string filter;
    std::filesystem::path claims;  // --claim DIR (given by --jobs): a test is taken by the first process free, not by its rank
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--jobs" && i + 1 < argc)
            jobs = std::max(1, std::atoi(argv[++i]));
        else if (a == "--shard" && i + 1 < argc)
            std::sscanf(argv[++i], "%d/%d", &shard, &shards);
        else if (a == "--claim" && i + 1 < argc)
            claims = argv[++i];  // as runJobs wrote it: the system's narrow encoding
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
    int passed = 0, failed = 0, rank = 0;
    for (auto& t : cosmic::test::registry()) {
        if (!wanted(filter, t.name)) {
            rank += !t.sliced;
            continue;
        }
        // A sliced test in every process, its share each; another one in one process: the first free (--claim) or every N-th.
        const bool turn = t.sliced || (claims.empty() ? rank % std::max(1, shards) == shard : claim(claims, rank));
        rank += !t.sliced;
        if (!turn) continue;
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
