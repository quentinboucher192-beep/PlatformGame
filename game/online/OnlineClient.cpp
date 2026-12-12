#include "game/online/OnlineClient.h"

#include <chrono>
#include <exception>
#include <filesystem>
#include <new>
#include <system_error>

#include "engine/core/Log.h"
#include "engine/core/Tasks.h"

namespace cosmic {

OnlineClient::OnlineClient(std::unique_ptr<IHttpTransport> transport) : transport_(std::move(transport)) {
    thread_ = std::thread(COSMIC_THREAD_BODY([this] { run(); }));
}

OnlineClient::~OnlineClient() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
        for (auto& j : queue_) j.request.cancel->store(true);
        if (runningCancel_) runningCancel_->store(true);
    }
    wake_.notify_all();
    if (thread_.joinable()) thread_.join();
}

OnlineClient::RequestId OnlineClient::send(HttpRequest request, Callback callback) {
    std::lock_guard<std::mutex> lock(mutex_);
    RequestId id = nextId_++;
    if (!request.cancel) request.cancel = std::make_shared<std::atomic<bool>>(false);
    queue_.push_back({id, std::move(request), std::move(callback)});
    wake_.notify_one();
    return id;
}

void OnlineClient::cancel(RequestId id) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto it = queue_.begin(); it != queue_.end(); ++it) {
        if (it->id != id) continue;
        HttpResponse r;
        r.error = NetError::Cancelled;
        r.errorMessage = "annulée";
        done_.push_back({id, std::move(r), std::move(it->callback)});
        queue_.erase(it);
        return;
    }
    if (running_ == id && runningCancel_) runningCancel_->store(true);
}

void OnlineClient::cancelAll() {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& j : queue_) {
        HttpResponse r;
        r.error = NetError::Cancelled;
        r.errorMessage = "annulée";
        done_.push_back({j.id, std::move(r), std::move(j.callback)});
    }
    queue_.clear();
    if (runningCancel_) runningCancel_->store(true);
}

size_t OnlineClient::poll() {
    std::vector<Done> ready;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        ready.swap(done_);
    }
    for (auto& d : ready)
        if (d.callback) d.callback(d.response);
    return ready.size();
}

size_t OnlineClient::pending() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.size() + done_.size() + (running_ ? 1 : 0);
}

bool OnlineClient::waitIdle(int timeoutMs) {
    std::unique_lock<std::mutex> lock(mutex_);
    return idle_.wait_for(lock, std::chrono::milliseconds(timeoutMs), [this] { return queue_.empty() && running_ == 0; });
}

namespace {

/// The transfer of `request`, whatever happens: an exception of the transport (std::bad_alloc while a large body
/// grows, a thread that cannot start…) becomes this request's error instead of leaving the network thread, which
/// would end the whole game (std::terminate: the crashes of 2.140 while an installer was downloaded).
HttpResponse performGuarded(IHttpTransport& transport, const HttpRequest& request) noexcept {
    bool memory = false;
    try {
        return transport.perform(request);
    } catch (const std::bad_alloc&) {
        memory = true;
    } catch (const std::exception& e) {
        try {
            HttpResponse r;
            r.error = NetError::Other;
            r.errorMessage = e.what();
            Log::error("Réseau : exception pendant une requête ({})", e.what());
            return r;
        } catch (...) {
            memory = true;
        }
    } catch (...) {
        try {
            HttpResponse r;
            r.error = NetError::Other;
            r.errorMessage = "exception inconnue";
            Log::error("Réseau : exception inconnue pendant une requête");
            return r;
        } catch (...) {
            memory = true;
        }
    }
    (void)memory;
    // Out of memory: what the transfer held is freed by now; a short message still fits.
    HttpResponse r;
    r.error = NetError::Other;
    try {
        r.errorMessage = kOutOfMemoryMessage;
        Log::error("Réseau : mémoire insuffisante pendant une requête");
    } catch (...) {
    }
    return r;
}

/// A file a request wrote (HttpRequest::downloadTo) that will not be handed over (the request was cancelled meanwhile).
void dropFile(const HttpResponse& r) noexcept {
    if (r.file.empty()) return;
    std::error_code ec;
    std::filesystem::remove(r.file, ec);
}

}  // namespace

void OnlineClient::run() {
    for (;;) {
        Job job;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            wake_.wait(lock, [this] { return stop_ || !queue_.empty(); });
            if (stop_) return;
            job = std::move(queue_.front());
            queue_.pop_front();
            running_ = job.id;
            runningCancel_ = job.request.cancel;
        }
        HttpResponse response;
        if (job.request.cancel->load()) {
            response.error = NetError::Cancelled;
            response.errorMessage = "annulée";
        } else {
            response = performGuarded(*transport_, job.request);
            // 2.143.1: a JSON answer read here (an ADMINISTRATION's list can weigh megabytes), not on the main thread.
            if (!response.networkFailure() && !response.body.empty() && response.body.front() == '{') {
                try {
                    response.parsed = std::make_shared<Json>(Json::parse(response.body, nullptr, false));
                } catch (...) {  // out of memory: read by the main thread as before
                    response.parsed.reset();
                }
            }
        }
        std::lock_guard<std::mutex> lock(mutex_);
        if (job.request.cancel->load() && response.error == NetError::None) {
            // Cancelled while the answer arrived: report the cancellation, not the data (nor its file).
            dropFile(response);
            response = HttpResponse{};
            response.error = NetError::Cancelled;
            response.errorMessage = "annulée";
        }
        // No memory even to queue the answer: a bare error instead (a request is always answered, never lost).
        bool room = false;
        try {
            done_.reserve(done_.size() + 1);
            room = true;
        } catch (...) {
            dropFile(response);
        }
        try {
            if (room) {
                done_.push_back({job.id, std::move(response), std::move(job.callback)});
            } else {
                HttpResponse bare;
                bare.error = NetError::Other;
                done_.push_back({job.id, std::move(bare), std::move(job.callback)});
            }
        } catch (...) {
            Log::error("Réseau : réponse perdue faute de mémoire (requête {})", job.id);
        }
        running_ = 0;
        runningCancel_.reset();
        if (queue_.empty()) idle_.notify_all();
    }
}

}  // namespace cosmic
