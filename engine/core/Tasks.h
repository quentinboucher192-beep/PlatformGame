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
#include "engine/core/WorkerResult.h"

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
/// The same, never throwing (a std::bad_alloc while recording it is swallowed): for the catch of a thread's body.
void noteFailureQuietly(const char* file, int line) noexcept;
/// The last failures of this session (16 at most), oldest first.
std::vector<Failure> failures();
size_t failureCount();
Json toJson(const Failure& f);
/// The type and the message of the exception being handled (inside a catch).
void describeCurrent(std::string& type, std::string& what);

/// The throw stacks (called once at the start; the tests too).
void installThrowStacks();

/// Inside a catch, where the game recovers from a task's exception (noteWorkerFailure, called by take() and by
/// takeIfReady of WorkerResult.h): a report written (a crash avoided: what failed, the task, its type, its message,
/// its stack, the memory; 5 a session at most). `what`: what the game goes on without, in French (« Parcours du
/// niveau »). Returns the report's file name ("" when none was written).
std::string reportCaught(const char* what);
/// Tests: the reports written by reportCaught this session counted from 0 again.
void resetReportCount();

/// The result of a finished task (waiting for it), or nothing when it failed: its exception recorded (run()),
/// told and reported (noteWorkerFailure) and the game goes on without it — instead of the exception reaching the
/// main thread. A result polled each frame goes through takeIfReady (WorkerResult.h), which does the same.
template <typename T>
std::optional<T> take(std::future<T>& f, const char* what) {
    try {
        return f.get();
    } catch (...) {
        noteWorkerFailure(what, nullptr, nullptr);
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

/// The body of a std::thread. An exception that leaves a thread's function ends the whole game (std::terminate: 2.140,
/// a std::bad_alloc of the network thread while an installer was downloaded). Wrapped here, it is recorded instead
/// (noteFailure: the log, this session's crash marker, failures()) and the thread simply ends. A thread whose loop must
/// outlive one failed step (the network thread, the writers) also catches around each step: this is the last net.
template <typename F>
auto guardThread(const char* file, int line, F&& body) {
    return [file, line, body = std::forward<F>(body)]() mutable noexcept {
        try {
            body();
        } catch (...) {
            noteFailureQuietly(file, line);
        }
    };
}

}  // namespace cosmic::task

/// std::async(std::launch::async, …) whose exceptions are recorded (Tasks.h).
#define COSMIC_ASYNC(...) ::cosmic::task::run(__FILE__, __LINE__, __VA_ARGS__)
/// std::thread(COSMIC_THREAD_BODY([this] { run(); })): no exception ever leaves the thread (Tasks.h, guardThread).
#define COSMIC_THREAD_BODY(...) ::cosmic::task::guardThread(__FILE__, __LINE__, __VA_ARGS__)
