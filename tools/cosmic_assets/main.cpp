// cosmic-assets (2.150): the command-line tool of the management site's assets (docs/online/API_KEYS.md).
// Every call goes to the site's asset routes with the API key (Authorization: Bearer cpk_…): the server decides what
// the key may do (its rights, never more than its owner's admin role); the tool only asks and shows the answer.

#include <cstdio>
#include "CosmicVersion.h"
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "game/online/HttpTransport.h"
#include "tools/cosmic_assets/CosmicAssets.h"
#include "tools/cosmic_assets/System.h"

#ifndef COSMIC_ASSETS_DEFAULT_SERVER
#define COSMIC_ASSETS_DEFAULT_SERVER ""
#endif

namespace fs = std::filesystem;
using namespace cosmic;
using namespace cosmic::assets_tool;

namespace {

constexpr const char* kApi = "/api/v1";
constexpr size_t kPngMax = 16u * 1024 * 1024;           // pngCheck.ts PNG_MAX_BYTES
constexpr size_t kShotMax = 2u * 1024 * 1024;           // assetComments.ts IMAGE_MAX_BYTES
constexpr size_t kCommentTextMax = 4000;                // assetComments.ts TEXT_MAX
constexpr size_t kDownloadMax = 512u * 1024 * 1024;     // an original, a sheet (.zip)
constexpr size_t kJsonMax = 64u * 1024 * 1024;          // the manifest of a large pack

bool isPng(const std::string& bytes) {
    static const unsigned char kSig[8] = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a};
    if (bytes.size() < 8) return false;
    for (int i = 0; i < 8; ++i)
        if (static_cast<unsigned char>(bytes[static_cast<size_t>(i)]) != kSig[i]) return false;
    return true;
}

std::string fileNameOf(const std::string& assetPath) {
    const size_t slash = assetPath.find_last_of('/');
    return slash == std::string::npos ? assetPath : assetPath.substr(slash + 1);
}

std::string stemOf(const std::string& name) {
    const size_t dot = name.find_last_of('.');
    return dot == std::string::npos || dot == 0 ? name : name.substr(0, dot);
}

std::string extOf(const std::string& name) {
    const size_t dot = name.find_last_of('.');
    return dot == std::string::npos || dot == 0 ? std::string() : name.substr(dot);
}

/// The server of the game installed with the tool (its data/online/config.json), else the one of its build.
std::string defaultServer() {
    const fs::path cfg = programFolder() / "data" / "online" / "config.json";
    std::string text;
    if (!programFolder().empty() && readFileBytes(cfg, 1024 * 1024, text, nullptr)) {
        const Json j = Json::parse(text, nullptr, false);
        if (j.is_object()) {
            std::string env = jstr(j, "environment", "production");
            if (const std::string e = envValue("COSMIC_ONLINE_ENV"); !e.empty()) env = e;
            const Json servers = jfield(j, "servers", Json::object());
            const std::string url = sanitizeServer(jstr(servers, env.c_str()));
            if (!url.empty()) return url;
        }
    }
    return sanitizeServer(COSMIC_ASSETS_DEFAULT_SERVER);
}

/// The game's dictionary, to show the server's French messages in English (installed with the game: data/i18n/en.json
/// next to the tool; in a build tree: the sources').
Dictionary loadDictionary() {
    Dictionary d;
    std::vector<fs::path> candidates;
    if (!programFolder().empty()) candidates.push_back(programFolder() / "data" / "i18n" / "en.json");
#ifdef COSMIC_ASSETS_SOURCE_DIR
    candidates.push_back(fs::path(COSMIC_ASSETS_SOURCE_DIR) / "data" / "i18n" / "en.json");
#endif
    for (const fs::path& p : candidates) {
        std::string text;
        if (!readFileBytes(p, 64u * 1024 * 1024, text, nullptr)) continue;
        const Json j = Json::parse(text, nullptr, false);
        if (j.is_object() && j.contains("strings") && j["strings"].is_object()) {
            d.strings = j["strings"];
            break;
        }
    }
    return d;
}

struct Reply {
    int exit = kOk;
    bool network = false;
    int status = 0;
    Json data;
    Json error;
    std::string requestId;
    HttpResponse res;
};

class Tool {
public:
    explicit Tool(Lang lang) : lang_(lang), http_(makePlatformTransport()) {
        if (lang_ == Lang::En) dict_ = loadDictionary();
    }

    int run(const Args& a) {
        if (a.command == "logout") return logout();
        if (int e = chooseServer(a)) return e;
        if (a.command == "login") return login();
        if (int e = chooseKey()) return e;
        if (a.command == "status") return status();
        if (a.command == "list") return list(a.positional.empty() ? std::string() : a.positional[0]);
        const std::string path = a.positional.at(0);
        if (a.command == "get") return get(a, path);
        if (a.command == "template") return templateZip(a, path);
        if (a.command == "propose") return propose(a, path);
        if (a.command == "comment") return comment(a, path);
        if (a.command == "comments") return comments(path);
        return kUsage;
    }

private:
    Lang lang_;
    Dictionary dict_;
    std::unique_ptr<IHttpTransport> http_;
    std::string server_, key_;
    bool keyFromEnv_ = false;
    SavedKey saved_;
    KeyLoad load_ = KeyLoad::Missing;
    std::string loadError_;

    std::string t(const Text& text, const std::vector<std::string>& args = {}) const { return tr(lang_, text, args); }
    void say(const std::string& s) const { std::cout << s << "\n" << std::flush; }
    void tell(const std::string& s) const { std::cerr << s << "\n" << std::flush; }

    // -------------------------------------------------------------- the server and the key

    int chooseServer(const Args& a) {
        load_ = loadKey(keyFilePath(), saved_, &loadError_);
        if (!a.server.empty()) {
            server_ = sanitizeServer(a.server);
            if (server_.empty()) {
                tell(t(kErrBadServer, {a.server}));
                return kUsage;
            }
        } else if (load_ == KeyLoad::Ok) {
            server_ = saved_.server;
        } else if (const std::string env = envValue("COSMIC_ONLINE_URL"); !env.empty()) {
            server_ = sanitizeServer(env);
            if (server_.empty()) {
                tell(t(kErrBadServer, {env}));
                return kUsage;
            }
        } else {
            server_ = defaultServer();
        }
        if (server_.empty()) {
            tell(t(kErrNoServer));
            return kUsage;
        }
        return kOk;
    }

    int chooseKey() {
        std::string env = envValue("COSMIC_ASSETS_KEY");
        while (!env.empty() && (env.back() == '\n' || env.back() == '\r' || env.back() == ' ')) env.pop_back();
        if (!env.empty()) {
            if (!looksLikeKey(env)) {
                tell(t(kEnvKeyBad));
                return kAuth;
            }
            key_ = env;
            keyFromEnv_ = true;
            return kOk;
        }
        if (load_ == KeyLoad::Unreadable) {
            tell(t(kKeyUnreadable, {loadError_}));
            return kAuth;
        }
        if (load_ == KeyLoad::Missing) {
            tell(t(kNoKey, {server_}));
            return kAuth;
        }
        if (saved_.server != server_) {
            // A key is only ever sent to the server it was checked with.
            tell(t(kKeyOtherServer, {saved_.server}));
            tell(t(kNoKey, {server_}));
            return kAuth;
        }
        key_ = saved_.key;
        return kOk;
    }

    // -------------------------------------------------------------- HTTP

    Reply call(const std::string& method, const std::string& route, std::string body = {}, const std::string& type = {},
               int timeoutMs = 30000, size_t maxBytes = 16u * 1024 * 1024, const fs::path& downloadTo = {}) {
        HttpRequest rq;
        rq.method = method;
        rq.url = server_ + kApi + route;
        rq.headers.push_back({"Authorization", "Bearer " + key_});
        rq.headers.push_back({"Accept", "application/json"});
        rq.headers.push_back({"X-Cosmic-Client", "cosmic-assets/" COSMIC_VERSION_STRING});
        if (!type.empty()) rq.headers.push_back({"Content-Type", type});
        rq.body = std::move(body);
        rq.timeoutMs = timeoutMs;
        rq.maxResponseBytes = maxBytes;
        rq.downloadTo = downloadTo;
        Reply r;
        r.res = http_->perform(rq);
        if (r.res.networkFailure()) {
            r.network = true;
            r.exit = r.res.error == NetError::Disk ? kLocal : kNetwork;
            return r;
        }
        r.status = r.res.status;
        const bool success = r.status >= 200 && r.status < 300;
        if (success && !downloadTo.empty()) return r;
        const Json j = Json::parse(r.res.body, nullptr, false);
        if (j.is_object()) r.requestId = jstr(j, "request_id");
        if (success && j.is_object() && j.value("ok", false)) {
            r.data = jfield(j, "data", Json::object());
            return r;
        }
        r.error = j.is_object() ? jfield(j, "error", Json()) : Json();
        r.exit = r.error.is_object() ? exitOfStatus(r.status, jstr(r.error, "code")) : (r.status >= 500 ? kNetwork : kRefused);
        if (success) r.exit = kRefused;  // a 2xx without the envelope
        return r;
    }

    std::string netText(NetError e) const {
        switch (e) {
            case NetError::Timeout: return t(kNetTimeout);
            case NetError::Dns: return t(kNetDns);
            case NetError::Connect: return t(kNetConnect);
            case NetError::Tls: return t(kNetTls);
            case NetError::TooLarge: return t(kNetTooLarge);
            case NetError::Unsupported: return t(kNetUnsupported);
            case NetError::Disk: return t(kNetDisk);
            default: return t(kNetOther);
        }
    }

    /// Says why a call failed; its exit code.
    int fail(const Reply& r) const {
        if (r.network) {
            tell(t(kNetUnreachable, {server_, netText(r.res.error)}));
            return r.exit;
        }
        if (r.error.is_object()) {
            tell(serverErrorText(lang_, r.error, r.status, dict_));
            const Json details = jfield(r.error, "details", Json());
            if (details.is_object() && details.contains("checks")) std::cerr << checksText(lang_, details["checks"], dict_);
        } else {
            tell(t(kServerBadAnswer, {std::to_string(r.status)}));
        }
        if (!r.requestId.empty()) tell(t(kServerRequest, {r.requestId}));
        return r.exit;
    }

    std::string q(const std::string& path) const { return urlEncode(path); }

    // -------------------------------------------------------------- commands

    int login() {
        tell(t(kLoginWhere));
        const std::string key = readSecret(t(kLoginPrompt));
        if (key.empty()) {
            tell(t(kLoginEmpty));
            return kAuth;
        }
        if (!looksLikeKey(key)) {
            tell(t(kLoginNotKey));
            return kAuth;
        }
        key_ = key;
        tell(t(kLoginChecking, {server_}));
        const Reply r = call("GET", "/site/keys/me");
        if (r.exit) return fail(r);
        std::cout << keyInfoText(lang_, r.data, server_);
        const fs::path file = keyFilePath();
        std::string error;
        if (file.empty() || !saveKey(file, {server_, key_}, &error)) {
            tell(t(kLoginSaveFailed, {file.empty() ? std::string("HOME / APPDATA ?") : error}));
            return kLocal;
        }
        say(t(kLoginSaved, {utf8Of(file)}));
        say(t(keyFileEncrypted() ? kLoginSavedWindows : kLoginSavedPosix));
        return kOk;
    }

    int logout() {
        bool existed = false;
        std::string error;
        if (!forgetKey(keyFilePath(), &existed, &error)) {
            tell(t(kLogoutFailed, {error}));
            return kLocal;
        }
        say(t(existed ? kLogoutDone : kLogoutNone));
        return kOk;
    }

    int status() {
        const Reply r = call("GET", "/site/keys/me");
        if (r.exit) return fail(r);
        std::cout << keyInfoText(lang_, r.data, server_);
        say(keyFromEnv_ ? t(kKeyFromEnv) : t(kKeyFromFile, {utf8Of(keyFilePath())}));
        return kOk;
    }

    int list(const std::string& folderQuery) {
        const Reply m = call("GET", "/site/assets/manifest", {}, {}, 60000, kJsonMax);
        if (m.exit) return fail(m);
        if (!m.data.contains("pack") || m.data["pack"].is_null()) {
            say(t(kNoPack));
            return kOk;
        }
        const Dictionary* dict = lang_ == Lang::En ? &dict_ : nullptr;
        const auto folder = findFolder(m.data, folderQuery, dict);
        if (!folder) {
            tell(t(kFolderNotFound, {folderQuery}));
            std::string roots;
            if (m.data.contains("folders") && m.data["folders"].is_array())
                for (const Json& f : m.data["folders"])
                    if (jstr(f, "parent").empty()) roots += (roots.empty() ? "" : ", ") + jstr(f, "name");
            if (!roots.empty()) tell(t(kFolderRoots, {roots}));
            return kRefused;
        }
        const Reply c = call("GET", "/site/assets/changes");
        if (c.exit) return fail(c);
        std::cout << listingText(lang_, m.data, *folder, c.data, dict);
        return kOk;
    }

    /// The target of a download: --out (a folder: the name inside it), else `name` here; refused when it exists
    /// without --force.
    std::optional<fs::path> targetOf(const Args& a, const std::string& name) const {
        fs::path target = a.out.empty() ? pathOf(name) : pathOf(a.out);
        std::error_code ec;
        if (!a.out.empty() && fs::is_directory(target, ec)) target /= pathOf(name);
        if (fs::exists(target, ec) && !a.force) {
            tell(t(kFileExists, {utf8Of(target)}));
            return std::nullopt;
        }
        return target;
    }

    int saved(const Reply& d, const fs::path& target, const std::string& what) const {
        if (d.exit) {
            if (d.network && d.res.error == NetError::Disk) {
                tell(t(kFileWriteFailed, {utf8Of(target), d.res.errorMessage}));
                return kLocal;
            }
            return fail(d);
        }
        say(t(kSaved, {utf8Of(d.res.file.empty() ? target : d.res.file), what, bytesText(lang_, static_cast<long long>(d.res.fileBytes))}));
        return kOk;
    }

    int get(const Args& a, const std::string& path) {
        const Reply h = call("GET", "/site/assets/revisions?path=" + q(path));
        if (h.exit) return fail(h);
        const long long n = a.original ? 0 : a.revision >= 0 ? a.revision : liveRevisionOf(h.data);
        const std::string name = fileNameOf(path);
        std::string route, what, fileName;
        if (n == 0) {
            route = "/site/assets/file?path=" + q(path) + "&download=1";
            what = t(kGetOriginal);
            fileName = name;
        } else {
            const auto id = revisionIdOf(h.data, n);
            if (!id) {
                tell(t(kNoSuchRevision, {path, std::to_string(n)}));
                return kRefused;
            }
            std::string status;
            for (const Json& r : jfield(h.data, "revisions", Json::array()))
                if (r.value("id", Json()) == Json(*id)) status = jstr(r, "status");
            route = "/site/assets/revision/file?id=" + std::to_string(*id) + "&download=1";
            what = t(kGetRevision, {std::to_string(n), statusText(lang_, status)});
            fileName = stemOf(name) + "-r" + std::to_string(n) + extOf(name);
        }
        const auto target = targetOf(a, fileName);
        if (!target) return kLocal;
        return saved(call("GET", route, {}, {}, 300000, kDownloadMax, *target), *target, what);
    }

    int templateZip(const Args& a, const std::string& path) {
        // 2.151: --scale 2 or 4, the sheet at that resolution (the server says when the file does not accept it).
        const std::string scaled = a.scale > 1 ? "-x" + std::to_string(a.scale) : std::string();
        const auto target = targetOf(a, stemOf(fileNameOf(path)) + "-fiche" + scaled + ".zip");
        if (!target) return kLocal;
        const std::string route = "/site/assets/template?path=" + q(path) + (a.scale > 1 ? "&scale=" + std::to_string(a.scale) : std::string());
        const int e = saved(call("GET", route, {}, {}, 300000, kDownloadMax, *target), *target, t(kTemplateWhat));
        if (e) return e;
        // The next step, unless the file may not be replaced (its sheet says so).
        const Reply h = call("GET", "/site/assets/revisions?path=" + q(path));
        if (!h.exit && jstr(jfield(h.data, "asset", Json::object()), "locked").empty()) say(t(kTemplateNext, {path}));
        return kOk;
    }

    /// A local PNG: its bytes, or the exit code (said).
    int readPng(const std::string& file, size_t max, std::string& bytes) const {
        const fs::path p = pathOf(file);
        bool tooBig = false;
        if (!readFileBytes(p, max, bytes, &tooBig)) {
            std::error_code ec;
            if (tooBig)
                tell(t(kFileTooBig, {file, bytesText(lang_, static_cast<long long>(fs::file_size(p, ec))), bytesText(lang_, static_cast<long long>(max))}));
            else tell(t(kFileUnreadable, {file}));
            return kLocal;
        }
        if (!isPng(bytes)) {
            tell(t(kFileNotPng, {file}));
            return kLocal;
        }
        return kOk;
    }

    int propose(const Args& a, const std::string& path) {
        std::string png;
        if (int e = readPng(a.file, kPngMax, png)) return e;
        tell(t(kProposeSending, {a.file, bytesText(lang_, static_cast<long long>(png.size())), path}));
        const Reply r = call("POST", "/site/assets/upload?path=" + q(path), std::move(png), "image/png", 180000);
        if (r.exit) return fail(r);  // ASSET_CHECKS_FAILED: its message says nothing was saved, then every check
        say(t(kProposeChecks));
        std::cout << checksText(lang_, jfield(r.data, "checks", Json::array()), dict_);
        const Json rev = jfield(r.data, "revision", Json::object());
        say(t(kProposeDone, {std::to_string(jget<long long>(rev, "revision", 0)), path}));
        return kOk;
    }

    int comment(const Args& a, const std::string& path) {
        std::string text = a.text == "-" ? readAllInput(64 * 1024) : a.text;
        while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' ')) text.pop_back();
        while (!text.empty() && (text.front() == '\n' || text.front() == '\r' || text.front() == ' ')) text.erase(text.begin());
        if (text.empty()) {
            tell(t(kTextEmpty));
            return kUsage;
        }
        if (codePoints(text) > kCommentTextMax) {
            tell(t(kTextTooLong, {std::to_string(kCommentTextMax), std::to_string(codePoints(text))}));
            return kUsage;
        }
        std::vector<std::string> shots(a.images.size());
        for (size_t i = 0; i < a.images.size(); ++i)
            if (int e = readPng(a.images[i], kShotMax, shots[i])) return e;

        Json body = {{"path", path}, {"text", text}};
        if (a.revision > 0) {
            const Reply h = call("GET", "/site/assets/revisions?path=" + q(path));
            if (h.exit) return fail(h);
            const auto id = revisionIdOf(h.data, a.revision);
            if (!id) {
                tell(t(kNoSuchRevision, {path, std::to_string(a.revision)}));
                return kRefused;
            }
            body["revision_id"] = *id;
        }
        if (a.reply > 0) body["parent"] = a.reply;
        Json ids = Json::array();
        for (size_t i = 0; i < shots.size(); ++i) {
            tell(t(kCommentUploading, {std::to_string(i + 1), bytesText(lang_, static_cast<long long>(shots[i].size()))}));
            const Reply r = call("POST", "/site/assets/comment-images", std::move(shots[i]), "image/png", 120000);
            if (r.exit) {
                if (!r.network && jstr(r.error, "code") == "COMMENT_IMAGE_REFUSED") tell(t(kCommentImageRefused, {a.images[i]}));
                return fail(r);
            }
            ids.push_back(jfield(jfield(r.data, "image", Json::object()), "id", Json()));
        }
        if (!ids.empty()) body["images"] = ids;
        const Reply r = call("POST", "/site/assets/comments", body.dump(), "application/json");
        if (r.exit) return fail(r);
        const std::string id = std::to_string(jget<long long>(jfield(r.data, "comment", Json::object()), "id", 0));
        say(a.reply > 0 ? t(kCommentReplyDone, {id, std::to_string(a.reply), path}) : t(kCommentDone, {id, path}));
        say(t(kCommentNote));
        return kOk;
    }

    int comments(const std::string& path) {
        const Reply r = call("GET", "/site/assets/comments?path=" + q(path));
        if (r.exit) return fail(r);
        std::cout << commentsText(lang_, r.data, dict_);
        return kOk;
    }
};

}  // namespace

int main(int argc, char** argv) {
    prepareConsole();
    const Args a = parseArgs(commandLine(argc, argv));
    const Lang lang = systemLanguage(a.lang);
    if (a.error) {
        std::cerr << tr(lang, *a.error, a.errorArgs) << "\n" << tr(lang, kSeeHelp) << "\n";
        return kUsage;
    }
    if (a.command == "version") {
        std::cout << "cosmic-assets " COSMIC_VERSION_STRING "\n";
        return kOk;
    }
    if (a.command == "help" || a.command.empty()) {
        if (a.command.empty()) std::cerr << tr(lang, kErrNoCommand) << "\n\n";
        (a.command.empty() ? std::cerr : std::cout) << helpText(lang, defaultServer());
        return a.command.empty() ? kUsage : kOk;
    }
    try {
        Tool tool(lang);
        return tool.run(a);
    } catch (const std::exception& e) {
        std::cerr << "cosmic-assets: " << e.what() << "\n";
        return kLocal;
    }
}
