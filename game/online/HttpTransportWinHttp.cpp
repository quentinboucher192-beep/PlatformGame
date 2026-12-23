// WinHTTP transport (Windows builds): part of the operating system, no extra DLL to ship.

#include "game/online/HttpTransport.h"
#include "CosmicVersion.h"

#if defined(COSMIC_HTTP_WINHTTP)

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <exception>
#include <mutex>
#include <new>
#include <optional>
#include <thread>
#include <vector>

namespace cosmic {

namespace {

std::wstring widen(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

std::string narrow(const wchar_t* w, size_t len) {
    if (len == 0) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w, static_cast<int>(len), nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, static_cast<int>(len), s.data(), n, nullptr, nullptr);
    return s;
}

struct Handle {
    HINTERNET h = nullptr;
    explicit Handle(HINTERNET x) : h(x) {}
    ~Handle() {
        if (h) WinHttpCloseHandle(h);
    }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
};

NetError mapError(DWORD e) {
    switch (e) {
        case ERROR_WINHTTP_TIMEOUT: return NetError::Timeout;
        case ERROR_WINHTTP_NAME_NOT_RESOLVED: return NetError::Dns;
        case ERROR_WINHTTP_CANNOT_CONNECT:
        case ERROR_WINHTTP_CONNECTION_ERROR: return NetError::Connect;
        case ERROR_WINHTTP_SECURE_FAILURE:
        case ERROR_WINHTTP_SECURE_INVALID_CERT:
        case ERROR_WINHTTP_SECURE_CERT_DATE_INVALID:
        case ERROR_WINHTTP_SECURE_CERT_CN_INVALID:
        case ERROR_WINHTTP_SECURE_INVALID_CA: return NetError::Tls;
        case ERROR_WINHTTP_OPERATION_CANCELLED: return NetError::Cancelled;
        default: return NetError::Other;
    }
}

/// Hard deadline and immediate cancellation for synchronous WinHTTP calls: a watchdog
/// closes the request handle, which makes the blocking call return at once. (WinHTTP's
/// own timeouts are also set, but some implementations, such as Wine's, ignore them.)
class Watchdog {
public:
    Watchdog(HINTERNET request, int deadlineMs, std::shared_ptr<std::atomic<bool>> cancel)
        : request_(request), cancel_(std::move(cancel)), deadline_(std::chrono::steady_clock::now() + std::chrono::milliseconds(deadlineMs)) {
        thread_ = std::thread([this] {
            try {
                run();
            } catch (...) {
                // Never out of this thread (std::terminate): the transfer then only keeps WinHTTP's own timeouts.
            }
        });
    }
    ~Watchdog() { stop(); }
    /// Stops watching; after this the handle is never touched by the watchdog.
    void stop() {
        {
            std::lock_guard<std::mutex> lock(m_);
            done_ = true;
        }
        cv_.notify_all();
        if (thread_.joinable()) thread_.join();
    }
    /// True if the watchdog closed the handle (the owner must not close it again).
    bool fired() const { return fired_; }
    NetError reason() const { return reason_; }

private:
    void run() {
        std::unique_lock<std::mutex> lock(m_);
        while (!done_) {
            cv_.wait_for(lock, std::chrono::milliseconds(40));
            if (done_) break;
            bool cancelled = cancel_ && cancel_->load();
            if (cancelled || std::chrono::steady_clock::now() >= deadline_) {
                reason_ = cancelled ? NetError::Cancelled : NetError::Timeout;
                fired_ = true;
                WinHttpCloseHandle(request_);
                break;
            }
        }
    }
    HINTERNET request_;
    std::shared_ptr<std::atomic<bool>> cancel_;
    std::chrono::steady_clock::time_point deadline_;
    std::mutex m_;
    std::condition_variable cv_;
    bool done_ = false;
    std::atomic<bool> fired_{false};
    NetError reason_ = NetError::None;
    std::thread thread_;
};

class WinHttpTransport final : public IHttpTransport {
public:
    WinHttpTransport() {
        session_ = WinHttpOpen(L"CosmicPlatformer/" COSMIC_VERSION_STRING, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
                               WINHTTP_NO_PROXY_BYPASS, 0);
        // Windows < 8.1 does not know AUTOMATIC_PROXY.
        if (!session_)
            session_ = WinHttpOpen(L"CosmicPlatformer/" COSMIC_VERSION_STRING, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
                                   WINHTTP_NO_PROXY_BYPASS, 0);
        if (session_) {
            DWORD protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
#ifdef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3
            protocols |= WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
#endif
            if (!WinHttpSetOption(session_, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols))) {
                protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
                WinHttpSetOption(session_, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols));
            }
        }
    }
    ~WinHttpTransport() override {
        if (session_) WinHttpCloseHandle(session_);
    }

    const char* name() const override { return "WinHTTP"; }

    HttpResponse perform(const HttpRequest& rq) override {
        HttpResponse res;
        DWORD lastError = 0;
        auto fail = [&](NetError e, const std::string& msg) {
            res.status = 0;
            res.body.clear();
            res.error = rq.cancel && rq.cancel->load() ? NetError::Cancelled : e;
            res.errorMessage = lastError ? msg + " (WinHTTP " + std::to_string(lastError) + ")" : msg;
            return res;
        };
        auto failLast = [&](const std::string& msg) {
            lastError = GetLastError();
            return fail(mapError(lastError), msg);
        };
        if (!session_) return fail(NetError::Other, "WinHTTP indisponible");
        ParsedUrl url;
        if (!parseHttpUrl(rq.url, url) || (!url.https && !isLoopbackHost(url.host)))
            return fail(NetError::Other, "URL refusée (HTTPS obligatoire hors machine locale)");
        std::string host = url.host;
        if (host.size() > 2 && host.front() == '[') host = host.substr(1, host.size() - 2);
        Handle connect(WinHttpConnect(session_, widen(host).c_str(), static_cast<INTERNET_PORT>(url.port), 0));
        if (!connect.h) return failLast("connexion impossible");
        std::wstring method = widen(rq.method);
        std::wstring path = widen(url.pathAndQuery);
        Handle request(WinHttpOpenRequest(connect.h, method.c_str(), path.c_str(), nullptr, WINHTTP_NO_REFERER,
                                          WINHTTP_DEFAULT_ACCEPT_TYPES, url.https ? WINHTTP_FLAG_SECURE : 0));
        if (!request.h) return failLast("requête impossible");
        int connectTimeout = std::min(rq.timeoutMs, 6000);
        // 2.63.8: send / receive are per operation (a stalled transfer), at most 60 s; the whole
        // transfer keeps rq.timeoutMs (the watchdog below), long for an installer.
        const int stall = std::min(rq.timeoutMs, 60000);
        WinHttpSetTimeouts(request.h, connectTimeout, connectTimeout, stall, stall);
        DWORD redirect = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
        WinHttpSetOption(request.h, WINHTTP_OPTION_REDIRECT_POLICY, &redirect, sizeof(redirect));
        if (isLoopbackHost(url.host)) {
            // The local development server is never reached through a proxy.
            WINHTTP_PROXY_INFO direct{WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr};
            WinHttpSetOption(request.h, WINHTTP_OPTION_PROXY, &direct, sizeof(direct));
        }
        std::wstring headers;
        for (const auto& [k, v] : rq.headers) headers += widen(k + ": " + v + "\r\n");
        if (rq.cancel && rq.cancel->load()) return fail(NetError::Cancelled, "annulée");
        HINTERNET raw = request.h;
        // The file of a download written to disk (HttpRequest::downloadTo): opened by exchange() once a 2xx status
        // arrived, renamed to its target only here, once the watchdog can no longer stop the transfer. Destroyed
        // without that (any failure, an exception), its partial file is removed.
        std::optional<DownloadFile> file;
        HttpResponse out;
        // Nothing may leave while the watchdog runs and the handle's fate is unknown: an exception (std::bad_alloc while
        // the body grows) only notes what happened here; it becomes this transfer's error once the watchdog stopped.
        enum class Caught { None, Memory, Other } caught = Caught::None;
        std::string caughtWhat;
        bool fired = false;
        NetError firedReason = NetError::None;
        {
            Watchdog dog(raw, rq.timeoutMs + 500, rq.cancel);
            try {
                out = exchange(raw, rq, headers, res, lastError, file);
            } catch (const std::bad_alloc&) {
                caught = Caught::Memory;
            } catch (const std::exception& e) {
                caught = Caught::Other;
                try {
                    caughtWhat = e.what();
                } catch (...) {
                    caught = Caught::Memory;
                }
            } catch (...) {
                caught = Caught::Other;
            }
            dog.stop();
            fired = dog.fired();
            firedReason = dog.reason();
        }
        if (fired) request.h = nullptr;  // already closed by the watchdog
        if (caught != Caught::None) {
            out = HttpResponse{};
            out.error = NetError::Other;
            out.errorMessage = caught == Caught::Memory ? std::string(kOutOfMemoryMessage)
                               : caughtWhat.empty()    ? std::string("exception inconnue")
                                                       : caughtWhat;
        }
        if (fired) {
            out.status = 0;
            out.body.clear();
            out.headers.clear();
            out.error = firedReason;
            out.errorMessage = firedReason == NetError::Timeout ? "délai dépassé" : "annulée";
        }
        if (out.networkFailure()) {
            out.status = 0;
            out.body.clear();
            file.reset();  // the partial file removed
            return out;
        }
        if (!rq.downloadTo.empty() && out.status >= 200 && out.status < 300) {
            std::string err;
            if (!file) {  // a 2xx answer without a body: an empty file all the same
                file.emplace(rq.downloadTo);
                if (!file->open(&err)) file.reset();
            }
            const uint64_t bytes = file ? file->size() : 0;
            if (!file || !file->commit(&err)) {
                file.reset();
                out.status = 0;
                out.body.clear();
                out.error = NetError::Disk;
                out.errorMessage = err.empty() ? std::string(netErrorLabel(NetError::Disk)) : err;
                return out;
            }
            out.file = rq.downloadTo;
            out.fileBytes = bytes;
        }
        return out;
    }

private:
    HttpResponse exchange(HINTERNET req, const HttpRequest& rq, const std::wstring& headers, HttpResponse res, DWORD& lastError,
                          std::optional<DownloadFile>& file) {
        auto fail = [&](NetError e, const std::string& msg) {
            res.status = 0;
            res.body.clear();
            res.error = rq.cancel && rq.cancel->load() ? NetError::Cancelled : e;
            res.errorMessage = lastError ? msg + " (WinHTTP " + std::to_string(lastError) + ")" : msg;
            return res;
        };
        auto failLast = [&](const std::string& msg) {
            lastError = GetLastError();
            return fail(mapError(lastError), msg);
        };
        struct {
            HINTERNET h;
        } request{req};
        // 2.72: the round trip, request sent → answer's headers received (the session keeps its
        // connections open: usually without a new connection nor a TLS handshake).
        const auto sendAt = std::chrono::steady_clock::now();
        BOOL sent = WinHttpSendRequest(request.h, headers.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : headers.c_str(),
                                       headers.empty() ? 0 : static_cast<DWORD>(-1L),
                                       rq.body.empty() ? WINHTTP_NO_REQUEST_DATA : const_cast<char*>(rq.body.data()),
                                       static_cast<DWORD>(rq.body.size()), static_cast<DWORD>(rq.body.size()), 0);
        if (!sent || !WinHttpReceiveResponse(request.h, nullptr)) return failLast("échange impossible");
        res.roundTripMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - sendAt).count();
        DWORD status = 0, size = sizeof(status);
        WinHttpQueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status,
                            &size, WINHTTP_NO_HEADER_INDEX);
        DWORD hdrBytes = 0;
        WinHttpQueryHeaders(request.h, WINHTTP_QUERY_RAW_HEADERS_CRLF, WINHTTP_HEADER_NAME_BY_INDEX, WINHTTP_NO_OUTPUT_BUFFER, &hdrBytes,
                            WINHTTP_NO_HEADER_INDEX);
        if (hdrBytes > 0 && hdrBytes < 128 * 1024) {
            std::wstring raw(hdrBytes / sizeof(wchar_t), L'\0');
            if (WinHttpQueryHeaders(request.h, WINHTTP_QUERY_RAW_HEADERS_CRLF, WINHTTP_HEADER_NAME_BY_INDEX, raw.data(), &hdrBytes,
                                    WINHTTP_NO_HEADER_INDEX))
                parseHeaderLines(narrow(raw.data(), hdrBytes / sizeof(wchar_t)), res.headers);
        }
        // Where the body goes: a file for a 2xx answer to a download written to disk (read through a fixed buffer,
        // never held whole), else memory (an error answer to such a download: kErrorBodyBytes at most).
        const bool toFile = !rq.downloadTo.empty() && status >= 200 && status < 300;
        const size_t limit = toFile || rq.downloadTo.empty() ? rq.maxResponseBytes : std::min(rq.maxResponseBytes, HttpRequest::kErrorBodyBytes);
        std::vector<char> chunk;
        if (toFile) {
            std::string err;
            file.emplace(rq.downloadTo);
            if (!file->open(&err)) {
                file.reset();
                return fail(NetError::Disk, err);
            }
            chunk.resize(64 * 1024);
        } else if (const int64_t announced = contentLength(res.headers); announced > 0 && static_cast<uint64_t>(announced) <= limit) {
            res.body.reserve(static_cast<size_t>(announced));  // its size known: room made once, no copy at each doubling
        }
        uint64_t total = 0;
        for (;;) {
            if (rq.cancel && rq.cancel->load()) return fail(NetError::Cancelled, "annulée");
            DWORD avail = 0;
            if (!WinHttpQueryDataAvailable(request.h, &avail)) return failLast("lecture impossible");
            if (avail == 0) break;
            if (total + avail > limit) return fail(NetError::TooLarge, "réponse trop volumineuse");
            DWORD read = 0;
            if (toFile) {
                const DWORD want = std::min<DWORD>(avail, static_cast<DWORD>(chunk.size()));
                if (!WinHttpReadData(request.h, chunk.data(), want, &read)) return failLast("lecture impossible");
                if (read > 0 && !file->write(chunk.data(), read)) return fail(NetError::Disk, "écriture du fichier impossible (disque plein ?)");
            } else {
                const size_t at = res.body.size();
                res.body.resize(at + avail);
                if (!WinHttpReadData(request.h, res.body.data() + at, avail, &read)) return failLast("lecture impossible");
                res.body.resize(at + read);
            }
            if (read == 0) break;  // the end of the answer
            total += read;
            if (rq.received) rq.received->store(static_cast<size_t>(total));
        }
        // 2.145.1: WinHTTP ends a body cut by the server (connection closed before its announced length) like a
        // complete one; never half an installer kept as a whole one (curl reports CURLE_PARTIAL_FILE).
        if (const int64_t announced = contentLength(res.headers); announced > 0 && total < static_cast<uint64_t>(announced))
            return fail(NetError::Other, "réponse incomplète");
        res.status = static_cast<int>(status);
        return res;
    }

private:
    HINTERNET session_ = nullptr;
};

}  // namespace

std::unique_ptr<IHttpTransport> makePlatformTransport() { return std::make_unique<WinHttpTransport>(); }

}  // namespace cosmic

#endif
