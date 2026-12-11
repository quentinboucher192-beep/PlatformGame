#pragma once

// 2.132 (docs/PERFORMANCE.md « Une erreur dans une tâche de fond »): the game's work off the main thread
// (loading a level's route, a replay, images, files…) starts with COSMIC_ASYNC instead of std::async. Same
// result (a std::future), but an exception that leaves the task is recorded before it reaches the future: which
// task (the file and line that started it), on which thread, its type and its message, and where it was thrown
// (the stack of the throw: Windows through a vectored handler of the C++ exceptions, Linux through the throw
// function itself; else the stack where it left the task). It goes in the breadcrumbs, in the log, in this
// session's crash marker (a crash that follows names the task, not only the main thread that called get()) and
// in failures(), for the report written where the game recovers from it.

#include <cstdint>
#include <exception>
#include <functional>
#include <future>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/StackTrace.h"

namespace cosmic::task {

struct Failure {
    std::string task;    // "GameScene.cpp:155": where it was started
    std::string type;    // "std::bad_alloc"
    std::string what;    // its message
    std::string thread;  // the worker's id
    std::string at;      // ISO UTC
    std::vector<stack::Frame> stack;  // where it was thrown (innermost first)
    bool throwSite = false;           // the stack is the throw's (else where it left the task)
};

/// Inside a catch: the exception being handled, recorded as leaving the task started at `file`:`line`.
void noteFailure(const char* file, int line);
/// The last failures of this session (16 at most), oldest first.
std::vector<Failure> failures();
size_t failureCount();
Json toJson(const Failure& f);
/// The type and the message of the exception being handled (inside a catch).
void describeCurrent(std::string& type, std::string& what);

/// The throw stacks (called once at the start; the tests too).
void installThrowStacks();

/// Inside a catch, where the game recovers from a task's exception (take()): logged, and a report written
/// (a crash avoided: what failed, the task, its type, its message, its stack, the memory; 5 a session at most).
/// `what`: what the game goes on without, in French (« le tracé de la progression du niveau »).
/// Returns the report's file name ("" when none was written).
std::string reportCaught(const char* what);

/// The result of a finished task, or nothing when it failed: its exception recorded (run()), reported
/// (reportCaught) and the game goes on without it — instead of the exception reaching the main thread.
template <typename T>
std::optional<T> take(std::future<T>& f, const char* what) {
    try {
        return f.get();
    } catch (...) {
        reportCaught(what);
        return std::nullopt;
    }
}

template <typename F, typename... A>
auto run(const char* file, int line, F&& f, A&&... a) {
    return std::async(
        std::launch::async,
        [file, line](auto&& fn, auto&&... args) -> decltype(auto) {
            try {
                return std::invoke(std::move(fn), std::move(args)...);
            } catch (...) {
                noteFailure(file, line);
                throw;
            }
        },
        std::forward<F>(f), std::forward<A>(a)...);
}

}  // namespace cosmic::task

/// std::async(std::launch::async, …) whose exceptions are recorded (Tasks.h).
#define COSMIC_ASYNC(...) ::cosmic::task::run(__FILE__, __LINE__, __VA_ARGS__)
