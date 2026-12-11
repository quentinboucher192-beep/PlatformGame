#pragma once

// A worker's result, taken on the main thread (2.132).
//
// std::async keeps what its task threw, and future::get() throws it again on the thread that takes the
// result. Taken without a guard, an error of a background computation (the route of a level, a file
// read...) ended the whole game: 2.131.0, « Plantage : exception non rattrapée » in GameScene::update,
// thrown again by the progress bar's route (trackFuture_.get()). Here such an error is told (the log,
// a breadcrumb of the hang and crash reports: « Échec en arrière-plan : … ») and the result is simply
// missing: the game goes on without it (no progress bar, no route), as when the level has no route.

#include <chrono>
#include <exception>
#include <future>
#include <optional>
#include <typeinfo>

namespace cosmic {

/// Tells that the worker computing `what` (a French string literal, e.g. « Parcours du niveau ») failed
/// with an exception of type `type` and message `message`: the log, and a breadcrumb on the main thread. Called
/// inside the catch, it also writes the report of the error avoided (task::reportCaught, Tasks.h): the type and
/// the message read from the exception itself, the task and the stack of the throw when COSMIC_ASYNC started it.
/// Never throws (a std::bad_alloc while telling it is swallowed: the game goes on).
void noteWorkerFailure(const char* what, const char* type, const char* message) noexcept;

/// `f`'s result once its worker is done (nullopt while it runs, when `f` holds nothing, or when the
/// worker threw: told by noteWorkerFailure, and `f` is then empty, never taken again).
template <class T>
std::optional<T> takeIfReady(std::future<T>& f, const char* what) {
    if (!f.valid() || f.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return std::nullopt;
    try {
        return f.get();
    } catch (const std::exception& e) {
        noteWorkerFailure(what, typeid(e).name(), e.what());
    } catch (...) {
        noteWorkerFailure(what, "?", "");
    }
    return std::nullopt;
}

/// The same, waiting for the worker (a scene leaving, a test): nullopt when `f` holds nothing or threw.
template <class T>
std::optional<T> takeWaiting(std::future<T>& f, const char* what) {
    if (!f.valid()) return std::nullopt;
    f.wait();
    return takeIfReady(f, what);
}

/// A shared result (several readers): a copy of it once its worker is done, nullopt while it runs, when `f` holds
/// nothing, or when the worker threw (told by noteWorkerFailure each time it is asked; `f` stays as it is).
template <class T>
std::optional<T> takeIfReady(const std::shared_future<T>& f, const char* what) {
    if (!f.valid() || f.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return std::nullopt;
    try {
        return f.get();
    } catch (const std::exception& e) {
        noteWorkerFailure(what, typeid(e).name(), e.what());
    } catch (...) {
        noteWorkerFailure(what, "?", "");
    }
    return std::nullopt;
}

template <class T>
std::optional<T> takeWaiting(const std::shared_future<T>& f, const char* what) {
    if (!f.valid()) return std::nullopt;
    f.wait();
    return takeIfReady(f, what);
}

/// A finished worker's result taken when the worker is known to be done (`f` ready): its value, or `fallback` when the
/// worker threw (told by noteWorkerFailure). For a result that has a natural "nothing" (an empty list, false).
template <class T>
T takeOr(std::future<T>& f, const char* what, T fallback) {
    if (auto v = takeWaiting(f, what)) return std::move(*v);
    return fallback;
}

}  // namespace cosmic
