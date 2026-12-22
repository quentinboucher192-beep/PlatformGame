// libcurl transport (Linux / macOS builds).

#include "game/online/HttpTransport.h"
#include "CosmicVersion.h"

#if defined(COSMIC_HTTP_CURL)

#include <curl/curl.h>

#include <algorithm>
#include <exception>
#include <new>
#include <optional>
#include <mutex>

namespace cosmic {

namespace {

struct Transfer {
    HttpResponse* response;
    const HttpRequest* request;
    CURL* handle = nullptr;
    std::string rawHeaders;
    bool tooLarge = false;
    // The body's destination, chosen with its first bytes (the status is known then): a file for a 2xx answer to a
    // request with downloadTo, else memory (at most kErrorBodyBytes for an error answer to such a request).
    bool decided = false;
    size_t limit = 0;
    uint64_t total = 0;
    std::optional<DownloadFile> file;
    bool diskError = false;
    std::string diskMessage;
    bool outOfMemory = false;
    std::string failure;  // another exception's message (never let it cross libcurl's C code)
};

/// The first bytes of the body: where it goes.
void decide(Transfer* t) {
    t->decided = true;
    const HttpRequest& rq = *t->request;
    long status = 0;
    curl_easy_getinfo(t->handle, CURLINFO_RESPONSE_CODE, &status);
    if (!rq.downloadTo.empty() && status >= 200 && status < 300) {
        t->limit = rq.maxResponseBytes;
        t->file.emplace(rq.downloadTo);
        if (!t->file->open(&t->diskMessage)) {
            t->file.reset();
            t->diskError = true;
        }
        return;
    }
    t->limit = rq.downloadTo.empty() ? rq.maxResponseBytes : std::min(rq.maxResponseBytes, HttpRequest::kErrorBodyBytes);
    // Its announced size, when it fits: room made once (no copy at each doubling of a large body).
    curl_off_t announced = -1;
    if (curl_easy_getinfo(t->handle, CURLINFO_CONTENT_LENGTH_DOWNLOAD_T, &announced) == CURLE_OK && announced > 0 &&
        static_cast<uint64_t>(announced) <= t->limit)
        t->response->body.reserve(static_cast<size_t>(announced));
}

size_t onBody(char* data, size_t size, size_t n, void* user) {
    auto* t = static_cast<Transfer*>(user);
    const size_t bytes = size * n;
    // Nothing may leave this callback by an exception (libcurl is C): the transfer stops instead, and says why.
    try {
        if (!t->decided) decide(t);
        if (t->diskError) return 0;  // aborts the transfer
        if (t->total + bytes > t->limit) {
            t->tooLarge = true;
            return 0;
        }
        if (t->file) {
            if (!t->file->write(data, bytes)) {
                t->diskError = true;
                t->diskMessage = "écriture du fichier impossible (disque plein ?)";
                return 0;
            }
        } else {
            t->response->body.append(data, bytes);
        }
        t->total += bytes;
        if (t->request->received) t->request->received->store(static_cast<size_t>(t->total));
        return bytes;
    } catch (const std::bad_alloc&) {
        t->outOfMemory = true;
    } catch (const std::exception& e) {
        t->failure = e.what();
    } catch (...) {
        t->failure = "exception inconnue";
    }
    return 0;
}

size_t onHeader(char* data, size_t size, size_t n, void* user) {
    auto* t = static_cast<Transfer*>(user);
    size_t bytes = size * n;
    try {
        if (t->rawHeaders.size() + bytes < 64 * 1024) t->rawHeaders.append(data, bytes);
    } catch (...) {
        t->outOfMemory = true;
        return 0;
    }
    return bytes;
}

int onProgress(void* user, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
    auto* t = static_cast<Transfer*>(user);
    return t->request->cancel && t->request->cancel->load() ? 1 : 0;
}

class CurlTransport final : public IHttpTransport {
public:
    CurlTransport() {
        static std::once_flag once;
        std::call_once(once, [] { curl_global_init(CURL_GLOBAL_DEFAULT); });
    }

    const char* name() const override { return "libcurl"; }

    HttpResponse perform(const HttpRequest& rq) override {
        HttpResponse res;
        ParsedUrl url;
        if (!parseHttpUrl(rq.url, url) || (!url.https && !isLoopbackHost(url.host))) {
            res.error = NetError::Other;
            res.errorMessage = "URL refusée (HTTPS obligatoire hors machine locale)";
            return res;
        }
        // Released however this ends (an exception included: the network thread reports it, OnlineClient::run).
        struct Easy {
            CURL* h = curl_easy_init();
            ~Easy() {
                if (h) curl_easy_cleanup(h);
            }
        } easy;
        struct Headers {
            curl_slist* list = nullptr;
            ~Headers() { curl_slist_free_all(list); }
        } headerList;
        CURL* h = easy.h;
        if (!h) {
            res.error = NetError::Other;
            res.errorMessage = "initialisation de libcurl impossible";
            return res;
        }
        Transfer t{&res, &rq};
        t.handle = h;
        curl_slist*& headers = headerList.list;
        for (const auto& [k, v] : rq.headers) headers = curl_slist_append(headers, (k + ": " + v).c_str());
        // No "Expect: 100-continue" round trip for uploads.
        headers = curl_slist_append(headers, "Expect:");
        curl_easy_setopt(h, CURLOPT_URL, rq.url.c_str());
        curl_easy_setopt(h, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(h, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 0L);
        curl_easy_setopt(h, CURLOPT_PROTOCOLS_STR, "http,https");
        curl_easy_setopt(h, CURLOPT_NOPROXY, "localhost,127.0.0.1,::1");
        curl_easy_setopt(h, CURLOPT_TIMEOUT_MS, static_cast<long>(rq.timeoutMs));
        curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT_MS, static_cast<long>(std::min(rq.timeoutMs, 6000)));
        // 2.63.8: a transfer that stalls (under 1 byte/s for 60 s) stops, whatever its whole limit.
        curl_easy_setopt(h, CURLOPT_LOW_SPEED_LIMIT, 1L);
        curl_easy_setopt(h, CURLOPT_LOW_SPEED_TIME, static_cast<long>(std::max(1, std::min(rq.timeoutMs, 60000) / 1000)));
        curl_easy_setopt(h, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(h, CURLOPT_SSL_VERIFYHOST, 2L);
        curl_easy_setopt(h, CURLOPT_USERAGENT, "CosmicPlatformer/" COSMIC_VERSION_STRING);
        curl_easy_setopt(h, CURLOPT_ACCEPT_ENCODING, "");
        curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, onBody);
        curl_easy_setopt(h, CURLOPT_WRITEDATA, &t);
        curl_easy_setopt(h, CURLOPT_HEADERFUNCTION, onHeader);
        curl_easy_setopt(h, CURLOPT_HEADERDATA, &t);
        curl_easy_setopt(h, CURLOPT_XFERINFOFUNCTION, onProgress);
        curl_easy_setopt(h, CURLOPT_XFERINFODATA, &t);
        curl_easy_setopt(h, CURLOPT_NOPROGRESS, 0L);
        if (rq.method == "GET") {
            curl_easy_setopt(h, CURLOPT_HTTPGET, 1L);
        } else {
            curl_easy_setopt(h, CURLOPT_CUSTOMREQUEST, rq.method.c_str());
            if (!rq.body.empty() || rq.method != "DELETE") {
                curl_easy_setopt(h, CURLOPT_POSTFIELDS, rq.body.data());
                curl_easy_setopt(h, CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(rq.body.size()));
            }
        }
        CURLcode rc = curl_easy_perform(h);
        long status = 0;
        curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &status);
        // 2.72: the round trip, request sent → first byte of the answer (microseconds from the
        // start: « pretransfer » once the name, the connection and TLS are done).
        curl_off_t sentUs = 0, firstByteUs = 0;
        double roundTripMs = -1.0;
        if (rc == CURLE_OK && curl_easy_getinfo(h, CURLINFO_PRETRANSFER_TIME_T, &sentUs) == CURLE_OK &&
            curl_easy_getinfo(h, CURLINFO_STARTTRANSFER_TIME_T, &firstByteUs) == CURLE_OK && firstByteUs > 0 && firstByteUs >= sentUs)
            roundTripMs = static_cast<double>(firstByteUs - sentUs) / 1000.0;
        if (rc != CURLE_OK) {
            res.status = 0;
            res.body.clear();
            t.file.reset();  // the partial file removed
            switch (rc) {
                case CURLE_OPERATION_TIMEDOUT: res.error = NetError::Timeout; break;
                case CURLE_COULDNT_RESOLVE_HOST:
                case CURLE_COULDNT_RESOLVE_PROXY: res.error = NetError::Dns; break;
                case CURLE_COULDNT_CONNECT: res.error = NetError::Connect; break;
                case CURLE_SSL_CONNECT_ERROR:
                case CURLE_PEER_FAILED_VERIFICATION:
                case CURLE_SSL_CERTPROBLEM:
                case CURLE_SSL_CIPHER:
                case CURLE_SSL_CACERT_BADFILE: res.error = NetError::Tls; break;
                case CURLE_ABORTED_BY_CALLBACK: res.error = NetError::Cancelled; break;
                case CURLE_WRITE_ERROR:
                    res.error = t.tooLarge ? NetError::TooLarge : t.diskError ? NetError::Disk : NetError::Other;
                    break;
                default: res.error = NetError::Other; break;
            }
            res.errorMessage = curl_easy_strerror(rc);
            if (t.diskError) res.errorMessage = t.diskMessage.empty() ? std::string(netErrorLabel(NetError::Disk)) : t.diskMessage;
            if (t.outOfMemory || rc == CURLE_OUT_OF_MEMORY) {
                res.error = NetError::Other;
                res.errorMessage = kOutOfMemoryMessage;
            } else if (!t.failure.empty()) {
                res.error = NetError::Other;
                res.errorMessage = t.failure;
            }
            return res;
        }
        res.status = static_cast<int>(status);
        res.roundTripMs = roundTripMs;
        if (!rq.downloadTo.empty() && status >= 200 && status < 300) {
            // A 2xx answer to a download written to disk: its file, complete (an empty body still makes one).
            if (!t.decided) {
                t.file.emplace(rq.downloadTo);
                if (!t.file->open(&t.diskMessage)) t.file.reset();
            }
            std::string err = t.diskMessage;
            if (!t.file || !t.file->commit(&err)) {
                t.file.reset();
                res.status = 0;
                res.body.clear();
                res.error = NetError::Disk;
                res.errorMessage = err.empty() ? std::string(netErrorLabel(NetError::Disk)) : err;
                return res;
            }
            res.file = rq.downloadTo;
            res.fileBytes = t.total;
        }
        // Keep only the headers of the final response block.
        size_t last = t.rawHeaders.rfind("HTTP/");
        parseHeaderLines(last == std::string::npos ? t.rawHeaders : t.rawHeaders.substr(last), res.headers);
        return res;
    }
};

}  // namespace

std::unique_ptr<IHttpTransport> makePlatformTransport() { return std::make_unique<CurlTransport>(); }

}  // namespace cosmic

#endif
