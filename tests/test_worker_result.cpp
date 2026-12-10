// A worker's result taken on the main thread (engine/core/WorkerResult.h, 2.132): what a worker threw never
// ends the game. 2.131.0 crashed in GameScene::update: the progress bar's route (std::async) failed and
// trackFuture_.get() threw it again, uncaught (« Plantage : exception non rattrapée »).

#include <chrono>
#include <future>
#include <new>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "engine/core/Perf.h"
#include "engine/core/WorkerResult.h"
#include "tests/TestFramework.h"

using namespace cosmic;

TEST_CASE("worker result (2.132): a worker that threw is told, never thrown again on the main thread") {
    perf::setMainThread();
    // A result that is ready: taken once, then the future is empty.
    std::future<int> ok = std::async(std::launch::async, [] { return 42; });
    ok.wait();
    auto v = takeIfReady(ok, "Parcours du niveau");
    CHECK(v.has_value() && *v == 42);
    CHECK(!ok.valid());
    CHECK(!takeIfReady(ok, "Parcours du niveau").has_value());

    // A worker that threw (std::bad_alloc, as when memory runs out; a logic error): nothing thrown here,
    // no result, the future empty (never taken again), a breadcrumb for the next report.
    std::future<std::vector<int>> bad = std::async(std::launch::async, []() -> std::vector<int> { throw std::bad_alloc(); });
    bad.wait();
    bool threw = false;
    std::optional<std::vector<int>> r;
    try {
        r = takeIfReady(bad, "Parcours du niveau");
    } catch (...) {
        threw = true;
    }
    CHECK(!threw && !r.has_value());
    CHECK(!bad.valid());
    std::future<std::string> logic = std::async(std::launch::async, []() -> std::string { throw std::out_of_range("index 7"); });
    std::optional<std::string> text;
    std::optional<int> other;
    std::future<int> odd = std::async(std::launch::async, []() -> int { throw 7; });  // not an std::exception
    try {
        text = takeWaiting(logic, "Parcours de la course");
        other = takeWaiting(odd, "Parcours du défi");
    } catch (...) {
        threw = true;
    }
    CHECK(!threw && !text.has_value() && !other.has_value());
    bool told = false, toldLogic = false;
    for (const perf::Crumb& c : perf::monitor().recentCrumbs()) {
        told = told || c.text.rfind("Échec en arrière-plan : Parcours du niveau (", 0) == 0;
        toldLogic = toldLogic || (c.text.rfind("Échec en arrière-plan : Parcours de la course (", 0) == 0 && c.text.find("index 7") != std::string::npos);
    }
    CHECK(told);
    CHECK(toldLogic);

    // Still running: nothing yet, the future kept.
    std::promise<int> later;
    std::future<int> pending = later.get_future();
    CHECK(!takeIfReady(pending, "Parcours du niveau").has_value());
    CHECK(pending.valid());
    later.set_value(3);
    CHECK(takeIfReady(pending, "Parcours du niveau").value_or(0) == 3);
}
