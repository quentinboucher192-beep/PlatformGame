#include "game/online/HttpTransport.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <system_error>

namespace cosmic {

const char* netErrorLabel(NetError e) {
    switch (e) {
        case NetError::None: return "aucune";
        case NetError::Timeout: return "délai dépassé";
        case NetError::Dns: return "serveur introuvable (DNS)";
        case NetError::Connect: return "connexion impossible";
        case NetError::Tls: return "connexion sécurisée refusée (TLS)";
        case NetError::Cancelled: return "annulée";
        case NetError::TooLarge: return "réponse trop volumineuse";
        case NetError::Unsupported: return "réseau non disponible dans cette version";
        case NetError::Other: return "erreur réseau";
        case NetError::Disk: return "écriture du fichier impossible";
    }
    return "erreur réseau";
}

bool isLoopbackHost(const std::string& host) {
    return host == "localhost" || host == "127.0.0.1" || host == "::1" || host == "[::1]";
}

bool parseHttpUrl(const std::string& url, ParsedUrl& out) {
    std::string rest;
    if (url.rfind("https://", 0) == 0) {
        out.https = true;
        rest = url.substr(8);
    } else if (url.rfind("http://", 0) == 0) {
        out.https = false;
        rest = url.substr(7);
    } else {
        return false;
    }
    size_t slash = rest.find('/');
    std::string authority = rest.substr(0, slash);
    out.pathAndQuery = slash == std::string::npos ? "/" : rest.substr(slash);
    if (authority.empty() || authority.find('@') != std::string::npos) return false;  // no credentials in URLs
    out.port = out.https ? 443 : 80;
    size_t colon = authority.rfind(':');
    if (colon != std::string::npos && authority.find(']') == std::string::npos) {
        std::string p = authority.substr(colon + 1);
        if (p.empty() || p.size() > 5 || !std::all_of(p.begin(), p.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)); }))
            return false;
        out.port = std::stoi(p);
        if (out.port <= 0 || out.port > 65535) return false;
        authority = authority.substr(0, colon);
    }
    out.host = authority;
    for (char c : out.host)
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '.' || c == '-' || c == ':' || c == '[' || c == ']')) return false;
    return !out.host.empty();
}

void parseHeaderLines(const std::string& raw, std::map<std::string, std::string>& out) {
    size_t pos = 0;
    while (pos < raw.size()) {
        size_t end = raw.find('\n', pos);
        if (end == std::string::npos) end = raw.size();
        std::string line = raw.substr(pos, end - pos);
        pos = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t colon = line.find(':');
        if (colon == std::string::npos || colon == 0) continue;
        std::string name = line.substr(0, colon);
        std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        size_t v = colon + 1;
        while (v < line.size() && (line[v] == ' ' || line[v] == '\t')) ++v;
        out[name] = line.substr(v);
    }
}

int64_t contentLength(const std::map<std::string, std::string>& headers) {
    auto it = headers.find("content-length");
    if (it == headers.end() || it->second.empty() || it->second.size() > 18) return -1;
    int64_t n = 0;
    for (char c : it->second) {
        if (c < '0' || c > '9') return -1;
        n = n * 10 + (c - '0');
    }
    return n;
}

// ------------------------------------------------------------------ a download written to disk

namespace fs = std::filesystem;

fs::path DownloadFile::partPath(const fs::path& target) {
    fs::path p = target;
    p += ".part";
    return p;
}

DownloadFile::DownloadFile(fs::path target) : target_(std::move(target)), part_(partPath(target_)) {}

DownloadFile::~DownloadFile() {
    if (!committed_) discard();
}

bool DownloadFile::open(std::string* error) {
    std::error_code ec;
    if (target_.has_parent_path()) fs::create_directories(target_.parent_path(), ec);
    out_ = std::make_unique<std::ofstream>(part_, std::ios::binary | std::ios::trunc);
    if (!*out_) {
        out_.reset();
        if (error) *error = "écriture impossible dans le dossier de destination";
        return false;
    }
    opened_ = true;
    size_ = 0;
    return true;
}

bool DownloadFile::write(const char* data, size_t n) {
    if (!out_ || n == 0) return out_ != nullptr;
    out_->write(data, static_cast<std::streamsize>(n));
    if (!*out_) return false;
    size_ += n;
    return true;
}

bool DownloadFile::commit(std::string* error) {
    if (!opened_ || !out_) {
        if (error) *error = "fichier non ouvert";
        return false;
    }
    out_->flush();
    const bool good = static_cast<bool>(*out_);
    out_->close();
    const bool closed = !out_->fail();
    out_.reset();
    if (!good || !closed) {
        discard();
        if (error) *error = "écriture du fichier impossible (disque plein ?)";
        return false;
    }
    std::error_code ec;
    fs::rename(part_, target_, ec);
    if (ec) {
        // Some file systems refuse to replace on rename: the older file first.
        fs::remove(target_, ec);
        fs::rename(part_, target_, ec);
    }
    if (ec) {
        discard();
        if (error) *error = "fichier impossible à remplacer";
        return false;
    }
    committed_ = true;
    return true;
}

void DownloadFile::discard() {
    if (out_) {
        out_->close();
        out_.reset();
    }
    if (opened_) {
        std::error_code ec;
        fs::remove(part_, ec);
        opened_ = false;
    }
}

}  // namespace cosmic
