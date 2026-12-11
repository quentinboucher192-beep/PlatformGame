#include "engine/core/UrlOpener.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_misc.h>

#include <algorithm>
#include <atomic>
#include <exception>
#include <mutex>
#include <new>
#include <thread>
#include <utility>

#include "engine/core/Log.h"
#include "engine/core/Paths.h"

namespace cosmic {

/// What the opener's thread and the main thread share: the thread may outlive the UrlOpener (a screen closed while
/// Explorer starts), so it holds its own reference.
struct UrlOpener::Shared {
    enum : int { kPending = 0, kOpened = 1, kFailed = 2 };
    std::atomic<int> state{kPending};
    std::mutex m;
    std::string error;  // under `m`
};

namespace {

std::mutex g_backendMutex;
UrlOpener::Backend g_backend;  // empty: SDL_OpenURL

bool sdlOpen(const std::string& url, std::string* error) {
    if (SDL_OpenURL(url.c_str())) return true;
    if (error) *error = SDL_GetError();  // this thread's SDL error (SDL keeps one per thread)
    return false;
}

}  // namespace

void UrlOpener::setBackend(Backend backend) {
    std::lock_guard<std::mutex> lock(g_backendMutex);
    g_backend = std::move(backend);
}

bool UrlOpener::open(const std::string& url) {
    if (pending()) return false;
    error_.clear();
    Backend backend;
    {
        std::lock_guard<std::mutex> lock(g_backendMutex);
        backend = g_backend;
    }
    auto shared = std::make_shared<Shared>();
    shared_ = shared;
    bool started = false;
    try {
        std::thread([shared, url, backend = std::move(backend)]() noexcept {
            bool ok = false;
            std::string error;
            try {
                ok = backend ? backend(url, &error) : sdlOpen(url, &error);
            } catch (const std::exception& e) {
                ok = false;
                try {
                    error = e.what();
                } catch (...) {
                }
            } catch (...) {
                ok = false;
            }
            {
                std::lock_guard<std::mutex> lock(shared->m);
                std::swap(shared->error, error);
            }
            shared->state.store(ok ? Shared::kOpened : Shared::kFailed);
        }).detach();
        started = true;
    } catch (const std::exception& e) {
        // No thread could be started (the system out of resources): a failure, told by the next poll().
        shared->error = std::string("aucun fil d'exécution disponible (") + e.what() + ")";
        shared->state.store(Shared::kFailed);
    }
    return started;
}

bool UrlOpener::pending() const { return shared_ && shared_->state.load() == Shared::kPending; }

std::optional<bool> UrlOpener::poll() {
    if (!shared_) return std::nullopt;
    const int s = shared_->state.load();
    if (s == Shared::kPending) return std::nullopt;
    {
        std::lock_guard<std::mutex> lock(shared_->m);
        error_ = shared_->error;
    }
    shared_.reset();
    if (s == Shared::kFailed) Log::warn("Ouverture par le système impossible : {}", error_.empty() ? std::string("raison inconnue") : error_);
    return s == Shared::kOpened;
}

std::string UrlOpener::error() const {
    if (shared_ && shared_->state.load() != Shared::kPending) {
        std::lock_guard<std::mutex> lock(shared_->m);
        return shared_->error;
    }
    return error_;
}

std::string UrlOpener::fileUrl(const std::filesystem::path& path) {
    std::string p = Paths::toUtf8(path);
    std::replace(p.begin(), p.end(), '\\', '/');
    return (p.rfind('/', 0) == 0 ? "file://" : "file:///") + p;
}

}  // namespace cosmic
