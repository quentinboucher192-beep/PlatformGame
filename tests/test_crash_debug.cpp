// 2.132 (docs/PERFORMANCE.md « Ce qu'un rapport contient »): what the reports carry so that a bug can be fixed from
// them alone — the game's own functions named in a real crash (Linux: its handler in a child process), the main
// thread's stack read from another thread while it is stuck, a task's exception recorded where it was thrown and
// the game going on without its result, the details of a Windows crash read back from a marker, the export (one
// .zip: the report, its readable version, its minidump), the clipboard's text, and nothing secret in any of it.

#include <miniz.h>
#include "CosmicVersion.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#if defined(__linux__)
#include <csignal>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#include "engine/core/CrashGuard.h"
#include "engine/core/DiagState.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "engine/core/ReportExtras.h"
#include "engine/core/Reports.h"
#include "engine/core/StackTrace.h"
#include "engine/core/SystemStats.h"
#include "engine/core/Tasks.h"
#include "game/online/Replay.h"
#include "tests/TestFramework.h"

#if defined(_MSC_VER)
#define COSMIC_TEST_NOINLINE __declspec(noinline)
#else
#define COSMIC_TEST_NOINLINE __attribute__((noinline))
#endif

using namespace cosmic;

#if defined(__GLIBC__)
// What a failed assert() calls (declared by <assert.h> only without NDEBUG).
extern "C" void __assert_fail(const char* assertion, const char* file, unsigned int line, const char* function) noexcept;
#endif

// The game's code as the reports must name it: functions with a name of their own (exported, -rdynamic; the PDB on
// Windows), never inlined.
namespace cosmic::crashtest {

volatile int* volatile g_nowhere = nullptr;
std::atomic<int> g_sink{0};

COSMIC_TEST_NOINLINE void writeThroughNull(int v) { *g_nowhere = v; }

// Nothing but the throw: an optimised build moves a throw under a condition to a « .cold » part of the function, a
// local symbol that only addr2line names (module and offset kept); this one stays the function itself.
[[noreturn]] COSMIC_TEST_NOINLINE void throwFromNamedFunction(int v) { throw std::runtime_error("boom " + std::to_string(v)); }

COSMIC_TEST_NOINLINE void spinInNamedFunction(std::atomic<bool>& inside, std::atomic<bool>& stop) {
    inside = true;
    volatile uint64_t n = 0;
    while (!stop.load(std::memory_order_relaxed)) n = n + 1;
    g_sink += static_cast<int>(n & 1);
}

}  // namespace cosmic::crashtest

namespace {

struct TempDir {
    fs::path path;
    explicit TempDir(const char* tag) {
        path = fs::temp_directory_path() / (std::string("cosmic_dbg_") + tag + "_" + makeUuidV4().substr(0, 8));
        std::error_code ec;
        fs::create_directories(path, ec);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

/// Reports written in `dir` while it lives, then the folder as it was.
struct ReportsIn {
    fs::path before;
    explicit ReportsIn(const fs::path& dir) : before(reports::directory()) { reports::setDirectory(dir); }
    ~ReportsIn() { reports::setDirectory(before); }
};

bool anyFunction(const std::vector<stack::Frame>& frames, const char* name) {
    for (const stack::Frame& f : frames)
        if (f.function.find(name) != std::string::npos) return true;
    return false;
}

bool anyLine(const Json& lines, const char* text) {
    if (!lines.is_array()) return false;
    for (const Json& l : lines) {
        const std::string s = l.is_string() ? l.get<std::string>() : l.is_object() ? jstr(l, "text") : l.dump();
        if (s.find(text) != std::string::npos) return true;
    }
    return false;
}

}  // namespace

TEST_CASE("crash debug: the readable name of an exception's type (MSVC's records, the C++ library's, typeid's)") {
    CHECK(stack::readableTypeName(".?AVbad_alloc@std@@") == "std::bad_alloc");
    CHECK(stack::readableTypeName(".?AVFailure@task@cosmic@@") == "cosmic::task::Failure");
    CHECK(stack::readableTypeName(".?AUInputFrame@cosmic@@") == "cosmic::InputFrame");
    CHECK(stack::readableTypeName("class std::runtime_error") == "std::runtime_error");
    CHECK(stack::readableTypeName("struct cosmic::InputFrame") == "cosmic::InputFrame");
#if defined(__GNUG__) && !defined(_MSC_VER)
    CHECK(stack::readableTypeName("St9bad_alloc") == "std::bad_alloc");
    CHECK(stack::readableTypeName(typeid(std::runtime_error).name()) == "std::runtime_error");
#endif
    CHECK(stack::readableTypeName(nullptr).empty());
}

TEST_CASE("crash debug: a task's exception is recorded where it was thrown, reported, and the game goes on without its result") {
    TempDir dir("task");
    ReportsIn in(dir.path);
    task::installThrowStacks();
    task::resetReportCount();  // other tests' failing tasks (worker result) wrote theirs
    const size_t before = task::failureCount();
    auto f = COSMIC_ASYNC([]() -> int {
        if (crashtest::g_sink.load() >= 0) crashtest::throwFromNamedFunction(7);
        return 0;
    });
    f.wait();
    CHECK(task::failureCount() == before + 1);
    // Recorded on the worker before it reached the future: its type, its message, its thread, its place.
    const std::vector<task::Failure> all = task::failures();
    CHECK(!all.empty());
    if (all.empty()) return;
    const task::Failure& x = all.back();
    CHECK(x.type == "std::runtime_error");
    CHECK(x.what == "boom 7");
    CHECK(x.task.rfind("test_crash_debug.cpp:", 0) == 0);
    CHECK(!x.thread.empty());
    CHECK(!x.stack.empty());
#if defined(__linux__) && defined(__GLIBC__)
    // The stack of the throw itself (the throw function's hook), the function that threw named.
    CHECK(x.throwSite);
    CHECK(anyFunction(x.stack, "throwFromNamedFunction"));
#endif
    // The game takes it where it used to crash: nothing, and a report that says what it goes on without.
    const auto result = task::take(f, "le tracé de la progression du niveau");
    CHECK(!result.has_value());
    CHECK(!f.valid());
    const auto list = reports::list(dir.path);
    CHECK(list.size() == 1);
    if (list.size() != 1) return;
    const auto j = reports::load(list[0].path);
    CHECK(j.has_value());
    if (!j) return;
    CHECK(list[0].kind == reports::Kind::Crash);
    CHECK(jstr(*j, "trigger") == "worker_exception");
    CHECK(jstr(*j, "summary").find("std::runtime_error : boom 7") != std::string::npos);
    CHECK(jstr(*j, "summary").find("test_crash_debug.cpp:") != std::string::npos);
    CHECK((*j)["crash"].value("recovered", false));
    CHECK(jstr((*j)["crash"], "without") == "le tracé de la progression du niveau");
    CHECK((*j)["stack"].is_array() && !(*j)["stack"].empty());
#if defined(__linux__) && defined(__GLIBC__)
    CHECK(anyLine((*j)["stack"], "throwFromNamedFunction"));
#endif
    CHECK((*j)["worker_exceptions"].is_array() && !(*j)["worker_exceptions"].empty());
    // What every report carries now: the build, the memory and its history, the modules.
    CHECK(jstr((*j)["build"], "version") == COSMIC_VERSION_STRING);
    CHECK((*j)["memory_history"].is_array() && !(*j)["memory_history"].empty());
    CHECK((*j)["modules"].is_array() && !(*j)["modules"].empty());
    const sysinfo::Memory m = sysinfo::memory();
    if (m.valid) CHECK((*j)["memory"]["process"].value("working_set_mb", int64_t(0)) > 0);
}

TEST_CASE("crash debug: the main thread's stack, read from another thread while it is stuck, names the function it is in") {
    std::atomic<bool> inside{false}, stop{false};
    std::thread stuck([&] {
        stack::registerMainThread();  // the « main » thread of this test
        crashtest::spinInNamedFunction(inside, stop);
    });
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!inside.load() && std::chrono::steady_clock::now() < until) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    stack::Raw raw;
    std::vector<std::pair<std::string, uint64_t>> regs;
    std::string why;
    const bool ok = stack::captureMainThread(raw, &regs, &why);
    stop = true;
    stuck.join();
    stack::registerMainThread();  // this thread again
    if (!ok) std::printf("  pile du fil principal non lue : %s\n", why.c_str());
    CHECK(ok);
    const std::vector<stack::Frame> frames = stack::symbolize(raw);
    CHECK(!frames.empty());
    const bool named = anyFunction(frames, "spinInNamedFunction");
    if (!named)
        for (const stack::Frame& f : frames) std::printf("    %s\n", stack::describe(f).c_str());
    CHECK(named);
#if defined(__x86_64__) || defined(_M_X64)
    CHECK(!regs.empty() && regs.front().first == "rip");
#endif
    // Never from the main thread itself.
    stack::Raw self;
    std::string why2;
    CHECK(!stack::captureMainThread(self, nullptr, &why2));
    CHECK(!why2.empty());
}

#if defined(__linux__)
TEST_CASE("crash debug (Linux): a real crash names the game's function, its module and offset, the null pointer written, the registers, the memory, the context") {
    TempDir dir("crash");
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (!crash::install(dir.path)) _exit(3);
        diag::setContext("mode", "test_crash");
        diag::noteLogLine(1, "Ligne du journal avant le plantage");
        const unsigned char in[4] = {1, 2, 3, 4};
        diag::noteInput(42, 0, in, 4);
        crashtest::writeThroughNull(1);
        _exit(4);
    }
    CHECK(child > 0);
    int status = 0;
    waitpid(child, &status, 0);
    CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGSEGV);
    const auto written = crash::collect(dir.path);
    CHECK(written.size() == 1);
    if (written.size() != 1) return;
    const auto j = reports::load(written[0]);
    CHECK(j.has_value());
    if (!j) return;
    const Json& c = (*j)["crash"];
    CHECK(jstr(c, "code") == "SIGSEGV");
    CHECK(c.value("null_pointer", false));
    CHECK(jstr(*j, "summary").find("pointeur nul") != std::string::npos);
#if defined(__GLIBC__)
    // The game's own function, demangled, and where it is in its module (for addr2line).
    const bool named = anyLine((*j)["stack"], "crashtest::writeThroughNull");
    if (!named)
        for (const Json& l : (*j)["stack"]) std::printf("    %s\n", l.dump().c_str());
    CHECK(named);
    CHECK(anyLine((*j)["stack"], "cosmic_tests+0x"));
#endif
#if defined(__x86_64__)
    CHECK(jstr(c, "access") == "accès en écriture");
    CHECK((*j)["registers"].is_object() && (*j)["registers"].contains("rip"));
#endif
    // The computer and the memory at the crash (2.131: 0 cores, 0 MB).
    CHECK((*j)["system"].value("cpu_cores", 0) > 0);
    CHECK((*j)["system"].value("ram_mb", 0) > 0);
    CHECK((*j)["memory"]["process"].value("working_set_mb", int64_t(0)) > 0);
    CHECK((*j)["memory"]["system"].value("total_mb", int64_t(0)) > 0);
    // What the game was doing: its context, its log, its inputs, its modules.
    CHECK(jstr((*j)["context"], "mode") == "test_crash");
    CHECK(anyLine((*j)["log"], "Ligne du journal avant le plantage"));
    CHECK(anyLine((*j)["inputs"], "42 0 01020304"));
    bool self = false;
    for (const Json& m : (*j)["modules"]) self = self || jstr(m, "name") == "cosmic_tests";
    CHECK(self);
}
#endif

#if defined(__GLIBC__)
TEST_CASE("crash debug (Linux): a failed assert gives its message (expression, file, line, function), not only SIGABRT") {
    TempDir dir("assert");
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (!crash::install(dir.path)) _exit(3);
        std::fclose(stderr);  // glibc prints the message too: not in the tests' output
        // What assert() calls when it fails (assert itself is compiled out of an optimised build).
        __assert_fail("niveau != nullptr", "game/Exemple.cpp", 321, "void cosmic::exemple()");
        _exit(4);
    }
    CHECK(child > 0);
    int status = 0;
    waitpid(child, &status, 0);
    CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    const auto written = crash::collect(dir.path);
    CHECK(written.size() == 1);
    if (written.size() != 1) return;
    const auto j = reports::load(written[0]);
    CHECK(j.has_value());
    if (!j) return;
    const std::string message = jstr((*j)["crash"], "message");
    if (message.find("niveau != nullptr") == std::string::npos) std::printf("  message : %s\n", message.c_str());
    CHECK(message.find("game/Exemple.cpp:321") != std::string::npos && message.find("niveau != nullptr") != std::string::npos);
    CHECK(jstr(*j, "summary").find("Assertion") != std::string::npos);
    CHECK(jstr((*j)["crash"], "code") == "SIGABRT");
}
#endif

TEST_CASE("crash debug: a marker with a Windows crash's details becomes a report (the exception's type and message, the task, the memory, the threads, the modules)") {
    const std::string marker =
        "cosmic-session 1\nversion=2.131.0\nstarted=2026-12-10T20:58:00Z\nos=Windows 10.0 (build 19045)\ncores=8\nram_mb=16384\n"
        "cpu=AMD Ryzen 7 5800X\nrenderer=direct3d11\ngpu=NVIDIA GeForce RTX 3060\ndriver=31.0.15.3699\ncommit=869f9a6abcde\n"
        "module=CosmicPlatformer.exe|0x00007ff600000000|9437184|65A1B2C3|{11112222-3333-4444-5555-666677778888}|1|CosmicPlatformer.pdb||2.131.0.0\n"
        "ctx=mode=solo\nctx=sim_step=4512\nlog=Chargement du niveau sylvanox_03\ninput=4511 0 0100000000000000000000000000ff00\n"
        "worker_exception=GameScene.cpp:156 | 9876 | std::bad_alloc | bad allocation\n"
        "worker_frame=cosmic::buildProgressTrack · LevelAnalyzer.cpp:120 · CosmicPlatformer.exe+0x1234\n"
        "crash=exception\ncode=EXCEPTION_CPP\nstatus=0xe06d7363\ncpp_type_raw=.?AVbad_alloc@std@@\nmessage=bad allocation\nthread=1234 principal\n"
        "mem=working_set 1073741824\nmem=commit 2147483648\nmem=total_phys 17179869184\nmem=avail_phys 104857600\nmem=load 99\n"
        "reg=rip 0x00007ff600001a2b\nreg=rsp 0x000000e0c1aff000\n"
        "stack-begin=\nCosmicPlatformer.exe+0x1a2b cosmic::GameScene::update+0x10 (GameScene.cpp:1841)\nstack-end=\n"
        "thread-begin=5555 autre Audio\nCosmicPlatformer.exe+0x2000 cosmic::AudioSystem::mix+0x8\nthread-end=\n"
        "dump=0\ndump_error=MiniDumpWriteDump : erreur 0x8007000e (mémoire insuffisante)\n";
    const auto r = crash::reportFromMarker(marker, "2026-12-10T21:02:05Z");
    CHECK(r.has_value());
    if (!r) return;
    CHECK(jstr(*r, "summary") ==
          "Plantage : exception non rattrapée (EXCEPTION_CPP) · std::bad_alloc : bad allocation · venue de la tâche GameScene.cpp:156");
    CHECK(jstr((*r)["crash"], "cpp_type") == "std::bad_alloc" && jstr((*r)["crash"], "message") == "bad allocation");
    CHECK(jstr((*r)["crash"], "thread") == "1234 principal");
    CHECK((*r)["system"].value("cpu_cores", 0) == 8 && (*r)["system"].value("ram_mb", 0) == 16384);
    CHECK(jstr((*r)["system"], "cpu") == "AMD Ryzen 7 5800X" && jstr((*r)["system"], "gpu") == "NVIDIA GeForce RTX 3060");
    CHECK(jstr((*r)["system"], "gpu_driver") == "31.0.15.3699" && jstr((*r)["build"], "commit") == "869f9a6abcde");
    CHECK((*r)["memory"]["process"].value("working_set_mb", int64_t(0)) == 1024);
    CHECK((*r)["memory"]["process"].value("commit_mb", int64_t(0)) == 2048);
    CHECK((*r)["memory"]["system"].value("available_mb", int64_t(0)) == 100);
    CHECK((*r)["memory"]["system"].value("load_percent", int64_t(0)) == 99);
    CHECK(jstr((*r)["registers"], "rip") == "0x00007ff600001a2b");
    CHECK(jstr((*r)["context"], "mode") == "solo" && jstr((*r)["context"], "sim_step") == "4512");
    CHECK((*r)["worker_exceptions"].size() == 1 && jstr((*r)["worker_exceptions"][0], "type") == "std::bad_alloc");
    CHECK((*r)["worker_exceptions"][0]["stack"].size() == 1);
    CHECK((*r)["stack"].size() == 1 && anyLine((*r)["stack"], "GameScene.cpp:1841"));
    CHECK((*r)["threads"].size() == 1 && jstr((*r)["threads"][0], "role") == "autre Audio");
    CHECK((*r)["modules"].size() == 1 && jstr((*r)["modules"][0], "pdb_guid") == "{11112222-3333-4444-5555-666677778888}");
    CHECK((*r)["modules"][0].value("pdb_age", 0) == 1 && jstr((*r)["modules"][0], "version") == "2.131.0.0");
    CHECK(!(*r).value("dump", true) && jstr(*r, "dump_error").find("0x8007000e") != std::string::npos);
    CHECK((*r)["log"].size() == 1 && (*r)["inputs"].size() == 1);
}

TEST_CASE("crash debug: « Exporter » writes one .zip (the report, its readable version, its minidump), « Copier le rapport » the same text") {
    TempDir dir("export");
    Json r = reports::header(reports::Kind::Crash, "Plantage : accès mémoire invalide (SIGSEGV)");
    r["trigger"] = "signal";
    r["crash"] = {{"code", "SIGSEGV"}, {"null_pointer", true}};
    r["stack"] = {"CosmicPlatformer · cosmic::GameScene::render(float)+0x1a [0x55d0c0ffee] · CosmicPlatformer+0x1a2b"};
    reports::addDebugInfo(r);
    const auto file = reports::write(r, dir.path);
    CHECK(file.has_value());
    if (!file) return;
    fs::path dmp = *file;
    dmp.replace_extension(".dmp");
    CHECK(FileUtil::writeTextAtomic(dmp, "MDMP-test"));
    const auto zip = reports::exportZip(*file);
    CHECK(zip.has_value());
    if (!zip) return;
    std::error_code ec;
    CHECK(fs::exists(*zip, ec) && fs::file_size(*zip, ec) > 0);
    mz_zip_archive a{};
    CHECK(mz_zip_reader_init_file(&a, Paths::toUtf8(*zip).c_str(), 0));
    CHECK(mz_zip_reader_get_num_files(&a) == 3);
    const std::string stem = Paths::toUtf8(file->stem());
    auto entry = [&](const std::string& name) {
        size_t size = 0;
        void* p = mz_zip_reader_extract_file_to_heap(&a, name.c_str(), &size, 0);
        std::string s = p ? std::string(static_cast<const char*>(p), size) : std::string();
        if (p) mz_free(p);
        return s;
    };
    const std::string json = entry(stem + ".json"), md = entry(stem + ".md"), dump = entry(stem + ".dmp");
    mz_zip_reader_end(&a);
    // The report as written, its readable version, its minidump.
    const auto onDisk = FileUtil::readText(*file);
    CHECK(onDisk && json == *onDisk);
    CHECK(dump == "MDMP-test");
    CHECK(md.find("# Rapport crash — Plantage : accès mémoire invalide (SIGSEGV)") != std::string::npos);
    for (const char* part : {"## Pile du plantage", "## Mémoire", "## Historique de la mémoire", "## Modules chargés", "## Retrouver les fonctions",
                             "cosmic::GameScene::render(float)"})
        if (md.find(part) == std::string::npos) {
            std::printf("  absent du .md : %s\n", part);
            CHECK(false);
        }
    // « Copier le rapport »: the readable version, then the JSON.
    const auto loaded = reports::load(*file);
    CHECK(loaded.has_value());
    if (loaded) {
        const std::string clip = reports::clipboardText(*loaded);
        CHECK(clip.rfind(reports::toMarkdown(*loaded), 0) == 0);
        CHECK(clip.find("## JSON") != std::string::npos && clip.find("\"format\": \"cosmic.report\"") != std::string::npos);
        // Copied or exported in English, the readable version is in English (the JSON stays as recorded).
        i18n::setLanguage(Language::English);
        const std::string en = reports::toMarkdown(*loaded);
        i18n::setLanguage(Language::French);
        for (const char* part : {"# Report ", "Crash: ", "## Crash stack", "## Memory history", "## Loaded modules", "## Finding the functions"})
            if (en.find(part) == std::string::npos) {
                std::printf("  absent du .md anglais : %s\n", part);
                CHECK(false);
            }
        CHECK(en.find("Retrouver") == std::string::npos && en.find("Pile du plantage") == std::string::npos);
    }
    // A report removed takes its export and its minidump with it.
    CHECK(reports::remove(*file));
    CHECK(!fs::exists(*zip, ec) && !fs::exists(dmp, ec));
}

TEST_CASE("crash debug: nothing secret in a report (tokens, passwords, sessions, e-mails, addresses, the home folder); versions kept") {
    const std::string s = reports::stripSecrets(
        "token=abc123 password: \"hunter2\" Authorization: Bearer xyz.abc refresh_token=r-77; mail moi@example.com ip 192.168.1.20 local 127.0.0.1 v2.131.0");
    for (const char* gone : {"abc123", "hunter2", "xyz.abc", "r-77", "moi@example.com", "192.168.1.20"})
        if (s.find(gone) != std::string::npos) {
            std::printf("  resté : %s dans « %s »\n", gone, s.c_str());
            CHECK(false);
        }
    CHECK(s.find("127.0.0.1") != std::string::npos && s.find("2.131.0") != std::string::npos);
    CHECK(s.find("Authorization: Bearer [retiré]") != std::string::npos);
    CHECK(reports::secretKey("refresh_token") && reports::secretKey("Password") && reports::secretKey("api_key") && !reports::secretKey("level"));
    // Written: a field named like a secret loses its value, every string is cleaned, a version stays whole.
    TempDir dir("secrets");
    Json r = reports::header(reports::Kind::Performance, "test");
    std::string home;
    if (const char* h = std::getenv("HOME")) home = h;
    if (const char* h = std::getenv("USERPROFILE"); home.empty() && h) home = h;
    r["context"] = {{"refresh_token", "r-123"}, {"note", "session_id=s-999 depuis 10.0.0.7"}, {"file", home + "/cosmic/save.json"}};
    r["log"] = {"connexion de joueur@mail.fr", "Authorization: Bearer tok-555"};
    r["build"] = {{"version", "2.131.0.4"}};
    const auto file = reports::write(r, dir.path);
    CHECK(file.has_value());
    if (!file) return;
    const auto j = reports::load(*file);
    CHECK(j.has_value());
    if (!j) return;
    const std::string all = j->dump();
    for (const char* gone : {"r-123", "s-999", "10.0.0.7", "joueur@mail.fr", "tok-555"})
        if (all.find(gone) != std::string::npos) {
            std::printf("  resté dans le rapport : %s\n", gone);
            CHECK(false);
        }
    CHECK(jstr((*j)["context"], "refresh_token") == "[retiré]");
    CHECK(jstr((*j)["build"], "version") == "2.131.0.4");
    if (home.size() > 3) {
        CHECK(all.find(home) == std::string::npos);
        CHECK(jstr((*j)["context"], "file").rfind("~", 0) == 0);
    }
}

TEST_CASE("crash debug: the game's context, its log and its inputs are kept for the reports without allocating, the last ones only") {
    diag::resetState();
    diag::setContext("mode", "solo");
    diag::setContext("sim_step", int64_t{1234});
    diag::setContext("mode", "coop_online");  // replaced, not added
    Json ctx = diag::contextJson();
    CHECK(jstr(ctx, "mode") == "coop_online" && jstr(ctx, "sim_step") == "1234");
    diag::clearContext("mode");
    ctx = diag::contextJson();
    CHECK(!ctx.contains("mode") && ctx.contains("sim_step"));
    for (int i = 0; i < diag::kLogLines + 10; ++i) diag::noteLogLine(1, "ligne " + std::to_string(i));
    const Json log = diag::logJson();
    CHECK(log.size() == static_cast<size_t>(diag::kLogLines));
    CHECK(jstr(log.front(), "text") == "ligne 10" && jstr(log.back(), "text") == "ligne " + std::to_string(diag::kLogLines + 9));
    for (int i = 0; i < diag::kInputs + 5; ++i) {
        const unsigned char b[2] = {static_cast<unsigned char>(i), 0xab};
        diag::noteInput(static_cast<uint64_t>(i), i % 2, b, 2);
    }
    const Json inputs = diag::inputsJson();
    CHECK(inputs.size() == static_cast<size_t>(diag::kInputs));
    CHECK(inputs.back().value("frame", uint64_t(0)) == static_cast<uint64_t>(diag::kInputs + 4));
    char last[8];
    std::snprintf(last, sizeof last, "%02xab", static_cast<unsigned>((diag::kInputs + 4) & 0xff));
    CHECK(jstr(inputs.back(), "bytes") == last);
    // The memory of now, the computer's figures (2.131's crash reports said 0 cores, 0 MB).
    CHECK(sysinfo::cpuCores() > 0 && sysinfo::ramMb() > 0);
    const sysinfo::Memory m = sysinfo::memory();
    CHECK(m.valid && m.workingSet > 0 && m.totalPhys > 0);
    diag::resetState();
}
