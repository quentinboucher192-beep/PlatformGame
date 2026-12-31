#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "engine/core/Log.h"
#include "engine/core/Paths.h"
#include "tests/TestFramework.h"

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
    std::vector<std::thread> threads;
    for (int k = 0; k < jobs; ++k) {
        const auto dir = base / ("t" + std::to_string(k));
        std::filesystem::create_directories(dir, ec);
        std::string cmd = quoted(self) + " --shard " + std::to_string(k) + "/" + std::to_string(jobs) +
                          (filter.empty() ? "" : " " + quoted(filter)) + " > " + quoted((dir / "out.txt").string()) + " 2>&1";
#ifdef _WIN32
        cmd = "set \"TMP=" + dir.string() + "\"&& set \"TEMP=" + dir.string() + "\"&& " + cmd;
#else
        cmd = "TMPDIR=" + quoted(dir.string()) + " " + cmd;
#endif
        threads.emplace_back([&codes, k, cmd] { codes[static_cast<size_t>(k)] = std::system(cmd.c_str()); });
    }
    for (auto& t : threads) t.join();
    long passed = 0, failed = 0, checks = 0;
    bool ok = true;
    for (int k = 0; k < jobs; ++k) {
        std::ifstream in(base / ("t" + std::to_string(k)) / "out.txt");
        std::stringstream text;
        text << in.rdbuf();
        std::cout << text.str();
        std::string line, last;
        while (std::getline(text, line))
            if (!line.empty()) last = line;
        long p = 0, f = 0, c = 0;
        if (std::sscanf(last.c_str(), "%ld passed, %ld failed, %ld checks", &p, &f, &c) != 3) {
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
        if (rank++ % std::max(1, shards) != shard || !wanted(t.name)) continue;
        try {
            t.fn();
            ++passed;
            std::cout << "[ OK ] " << t.name << "\n";
        } catch (const cosmic::test::Failure& f) {
            ++failed;
            std::cout << "[FAIL] " << t.name << "\n       " << f.message << "\n";
        } catch (const std::exception& e) {
            ++failed;
            std::cout << "[FAIL] " << t.name << " (exception: " << e.what() << ")\n";
        }
    }
    std::cout << "\n" << passed << " passed, " << failed << " failed, " << cosmic::test::checks() << " checks\n";
    std::filesystem::remove_all(tmp, ec);
    SDL_Quit();
    return failed == 0 ? 0 : 1;
}
