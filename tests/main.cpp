#include <SDL3/SDL.h>

#include <filesystem>
#include <string>
#include <vector>

#include "engine/core/Log.h"
#include "engine/core/Paths.h"
#include "tests/TestFramework.h"

int main(int argc, char** argv) {
    // Isolated user folder so tests never touch real saves.
    auto tmp = std::filesystem::temp_directory_path() / "cosmic_tests_user";
    std::error_code ec;
    std::filesystem::remove_all(tmp, ec);
    cosmic::Paths::init(cosmic::Paths::toUtf8(tmp));
    cosmic::Log::setMinLevel(cosmic::LogLevel::Error);

    // The filter: a part of the tests' names; several separated by « | » (a test after another one, as in the full run).
    std::vector<std::string> filters;
    if (argc > 1) {
        std::string f = argv[1];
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
    int passed = 0, failed = 0;
    for (auto& t : cosmic::test::registry()) {
        if (!wanted(t.name)) continue;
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
