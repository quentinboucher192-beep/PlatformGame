#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <iosfwd>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "engine/core/Json.h"

namespace cosmic {

/// Network failure (no HTTP status could be obtained). `Disk`: the file of a download written to disk
/// (HttpRequest::downloadTo) could not be written.
enum class NetError { None, Timeout, Dns, Connect, Tls, Cancelled, TooLarge, Unsupported, Other, Disk };
const char* netErrorLabel(NetError e);

/// The message of a transfer stopped for lack of memory (std::bad_alloc on the network thread).
inline constexpr const char* kOutOfMemoryMessage = "mémoire insuffisante";

struct HttpRequest {
    std::string method = "GET";
    std::string url;
    std::vector<std::pair<std::string, std::string>> headers;
    std::string body;
    int timeoutMs = 10000;
    size_t maxResponseBytes = 8 * 1024 * 1024;
    /// Set to true from any thread to abort the transfer as soon as possible.
    std::shared_ptr<std::atomic<bool>> cancel = std::make_shared<std::atomic<bool>>(false);
    /// 2.63.5: when set, the bytes of the body received so far (a progress bar).
    std::shared_ptr<std::atomic<size_t>> received;
    /// A large download (an installer, a backup) goes straight to disk instead of memory: the body of a 2xx
    /// answer is written chunk by chunk into `downloadTo` + ".part", renamed to `downloadTo` only once complete, and
    /// removed on any failure (network, cancellation, deadline, too large, disk full). `maxResponseBytes` and
    /// `received` apply to it as to a body in memory. Any other status keeps its body in memory (the server's error,
    /// at most kErrorBodyBytes). Empty: the body in memory, as before.
    std::filesystem::path downloadTo;
    static constexpr size_t kErrorBodyBytes = 1024 * 1024;
};

struct HttpResponse {
    int status = 0;  // 0 when `error` is set
    std::map<std::string, std::string> headers;  // lower-case names
    std::string body;
    NetError error = NetError::None;
    std::string errorMessage;
    /// 2.72: the round trip of the exchange, measured on the network thread by the transport:
    /// from the request sent to the first byte of the answer, without the name lookup, the
    /// connection and the TLS handshake when the transport tells them apart (libcurl); -1 when
    /// unknown (no answer). The game's « En ligne - 25ms » (LatencyMeter) comes from it.
    double roundTripMs = -1.0;
    /// With HttpRequest::downloadTo: the complete file the body was written to (empty when the body is in `body`),
    /// and its size.
    std::filesystem::path file;
    uint64_t fileBytes = 0;
    /// 2.143.1: a JSON body read by the network thread (OnlineClient), never on the main thread where the answer is
    /// handled; parseApiResponse takes its parts from it. nullptr: not JSON (or not read there).
    std::shared_ptr<Json> parsed;
    bool networkFailure() const { return error != NetError::None; }
    std::string header(const std::string& lowerName) const {
        auto it = headers.find(lowerName);
        return it == headers.end() ? std::string() : it->second;
    }
};

/// Blocking HTTP client used only by the network worker thread (never by the render loop).
/// Implementations: WinHTTP (Windows), libcurl (Linux / macOS). Builds without an HTTP
/// library get a transport that always reports NetError::Unsupported, so the game keeps
/// working offline.
class IHttpTransport {
public:
    virtual ~IHttpTransport() = default;
    virtual HttpResponse perform(const HttpRequest& request) = 0;
    virtual const char* name() const = 0;
};

std::unique_ptr<IHttpTransport> makePlatformTransport();

/// Splits an absolute http(s) URL. Returns false for anything else.
struct ParsedUrl {
    bool https = false;
    std::string host;
    int port = 0;
    std::string pathAndQuery = "/";
};
bool parseHttpUrl(const std::string& url, ParsedUrl& out);

/// Plain HTTP is only allowed towards the local machine (development server).
bool isLoopbackHost(const std::string& host);

/// Parses raw "Name: value\r\n" header lines into lower-case names.
void parseHeaderLines(const std::string& raw, std::map<std::string, std::string>& out);

/// The value of a "content-length" header when it is a plain number (else -1).
int64_t contentLength(const std::map<std::string, std::string>& headers);

/// The file of HttpRequest::downloadTo, written by the transports on their network thread: `target` + ".part"
/// while it arrives, renamed to `target` by commit() once complete. Destroyed without commit() (a failure, a
/// cancellation, a deadline, an exception), the partial file is removed: nothing half-written is ever left at `target`.
class DownloadFile {
public:
    explicit DownloadFile(std::filesystem::path target);
    ~DownloadFile();
    DownloadFile(const DownloadFile&) = delete;
    DownloadFile& operator=(const DownloadFile&) = delete;

    /// Creates the partial file (its folder too); false with `error` (French) when it cannot.
    bool open(std::string* error);
    bool write(const char* data, size_t n);
    uint64_t size() const { return size_; }
    /// Closes it and renames it to the target (replacing an older file); false with `error` (the partial file removed).
    bool commit(std::string* error);
    /// Closes and removes the partial file.
    void discard();
    const std::filesystem::path& target() const { return target_; }
    static std::filesystem::path partPath(const std::filesystem::path& target);

private:
    std::filesystem::path target_, part_;
    std::unique_ptr<std::ofstream> out_;
    uint64_t size_ = 0;
    bool opened_ = false, committed_ = false;
};

}  // namespace cosmic
