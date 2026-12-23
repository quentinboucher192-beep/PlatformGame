#include "tools/cosmic_assets/CosmicAssets.h"
#include "CosmicVersion.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <map>
#include <set>

#include "game/online/HttpTransport.h"

#ifndef COSMIC_VERSION_STRING
#define COSMIC_VERSION_STRING "?"
#endif

namespace cosmic::assets_tool {

namespace {

constexpr int kCommentTextMax = 4000;
constexpr int kCommentImagesMax = 4;

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

/// A text of the server's JSON (empty when it is not one).
std::string str(const Json& j, const char* key) {
    if (!j.is_object()) return {};
    auto it = j.find(key);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}

long long num(const Json& j, const char* key, long long def = 0) {
    if (!j.is_object()) return def;
    auto it = j.find(key);
    if (it == j.end() || !it->is_number()) return def;
    return it->is_number_integer() ? it->get<long long>() : static_cast<long long>(it->get<double>());
}

/// The text with its accents removed and in lower case (a folder searched « personnages/nova » finds
/// « Personnages/Nova »; « Éléments » is found as « elements »).
std::string fold(const std::string& s) {
    static const std::map<std::string, char> kAccents = {
        {"à", 'a'}, {"â", 'a'}, {"ä", 'a'}, {"á", 'a'}, {"À", 'a'}, {"Â", 'a'}, {"Ä", 'a'}, {"Á", 'a'}, {"ç", 'c'}, {"Ç", 'c'},
        {"é", 'e'}, {"è", 'e'}, {"ê", 'e'}, {"ë", 'e'}, {"É", 'e'}, {"È", 'e'}, {"Ê", 'e'}, {"Ë", 'e'}, {"î", 'i'}, {"ï", 'i'},
        {"í", 'i'}, {"Î", 'i'}, {"Ï", 'i'}, {"ô", 'o'}, {"ö", 'o'}, {"ó", 'o'}, {"Ô", 'o'}, {"Ö", 'o'}, {"ù", 'u'}, {"û", 'u'},
        {"ü", 'u'}, {"ú", 'u'}, {"Ù", 'u'}, {"Û", 'u'}, {"Ü", 'u'}, {"ÿ", 'y'}, {"ñ", 'n'}, {"Ñ", 'n'},
    };
    std::string out;
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            out += static_cast<char>(std::tolower(c));
            ++i;
            continue;
        }
        const size_t len = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;
        const std::string seq = s.substr(i, len);
        auto it = kAccents.find(seq);
        if (it != kAccents.end()) out += it->second;
        else out += seq;
        i += len;
    }
    return out;
}

/// A folder query or a folder path, without the slashes and spaces around it and with single slashes.
std::string normalPath(const std::string& raw) {
    std::string out;
    std::string part;
    auto flush = [&] {
        const std::string t = trim(part);
        if (!t.empty()) {
            if (!out.empty()) out += '/';
            out += t;
        }
        part.clear();
    };
    for (char c : raw) {
        if (c == '/' || c == '\\') flush();
        else part += c;
    }
    flush();
    return out;
}

const Json& arrayOf(const Json& j, const char* key) {
    static const Json kEmpty = Json::array();
    if (!j.is_object()) return kEmpty;
    auto it = j.find(key);
    return it != j.end() && it->is_array() ? *it : kEmpty;
}

/// A decimal number with one figure after the separator (12,3 / 12.3), without « ,0 ».
std::string oneDecimal(Lang lang, double v) {
    const long long tenths = static_cast<long long>(v * 10.0 + 0.5);
    std::string s = numberText(lang, tenths / 10);
    if (tenths % 10) s += (lang == Lang::Fr ? "," : ".") + std::to_string(tenths % 10);
    return s;
}

}  // namespace

// ------------------------------------------------------------------ texts

const std::vector<Text>& allTexts() {
#define COSMIC_ASSETS_LIST_TEXT(name, fr, en) name,
    static const std::vector<Text> kAll = {COSMIC_ASSETS_TEXTS(COSMIC_ASSETS_LIST_TEXT)};
#undef COSMIC_ASSETS_LIST_TEXT
    return kAll;
}

std::string fillSlots(const std::string& pattern, const std::vector<std::string>& args) {
    std::string out;
    out.reserve(pattern.size());
    for (size_t i = 0; i < pattern.size(); ++i) {
        if (pattern[i] == '{') {
            size_t j = i + 1;
            while (j < pattern.size() && std::isdigit(static_cast<unsigned char>(pattern[j]))) ++j;
            if (j > i + 1 && j < pattern.size() && pattern[j] == '}') {
                const size_t k = static_cast<size_t>(std::stoul(pattern.substr(i + 1, j - i - 1)));
                if (k < args.size()) out += args[k];
                i = j;
                continue;
            }
        }
        out += pattern[i];
    }
    return out;
}

std::string tr(Lang lang, const Text& text, const std::vector<std::string>& args) {
    return fillSlots(lang == Lang::Fr ? text.fr : text.en, args);
}

Lang languageFrom(const std::string& forced, const std::vector<std::string>& envValues, Lang fallback) {
    if (forced == "fr") return Lang::Fr;
    if (forced == "en") return Lang::En;
    for (const std::string& v : envValues) {
        if (v.empty()) continue;
        return lower(v).rfind("fr", 0) == 0 ? Lang::Fr : Lang::En;
    }
    return fallback;
}

// ------------------------------------------------------------------ arguments

Args parseArgs(const std::vector<std::string>& argv) {
    Args a;
    // The options that take a value, and the commands each option applies to (empty: every command).
    struct Option {
        bool value;
        std::set<std::string> commands;
    };
    static const std::map<std::string, Option> kOptions = {
        {"--server", {true, {}}},
        {"--lang", {true, {}}},
        {"--out", {true, {"get", "template"}}},
        {"--file", {true, {"propose"}}},
        {"--text", {true, {"comment"}}},
        {"--image", {true, {"comment"}}},
        {"--revision", {true, {"get", "comment"}}},
        {"--reply", {true, {"comment"}}},
        {"--scale", {true, {"template"}}},
        {"--force", {false, {"get", "template"}}},
        {"--original", {false, {"get"}}},
        {"--help", {false, {}}},
        {"-h", {false, {}}},
        {"--version", {false, {}}},
    };
    static const std::set<std::string> kCommands = {"login", "logout", "status", "list", "get", "template",
                                                    "propose", "comment", "comments", "help", "version"};
    auto fail = [&a](const Text& t, std::vector<std::string> args = {}) {
        if (!a.error) {
            a.error = &t;
            a.errorArgs = std::move(args);
        }
    };
    std::vector<std::string> used;  // the options given, checked against the command once it is known
    bool help = false, version = false, onlyPositional = false;
    std::vector<std::string> words;
    for (size_t i = 0; i < argv.size(); ++i) {
        const std::string& w = argv[i];
        if (onlyPositional || w.size() < 2 || w[0] != '-' || w == "-") {
            words.push_back(w);
            continue;
        }
        if (w == "--") {
            onlyPositional = true;
            continue;
        }
        std::string name = w, value;
        bool inlineValue = false;
        if (size_t eq = w.find('='); eq != std::string::npos && w.rfind("--", 0) == 0) {
            name = w.substr(0, eq);
            value = w.substr(eq + 1);
            inlineValue = true;
        }
        auto it = kOptions.find(name);
        if (it == kOptions.end()) {
            fail(kErrUnknownOption, {name});
            continue;
        }
        if (it->second.value && !inlineValue) {
            if (i + 1 >= argv.size()) {
                fail(kErrMissingValue, {name});
                continue;
            }
            value = argv[++i];
        }
        used.push_back(name);
        auto number = [&](long long& out, long long min) {
            const std::string t = trim(value);
            if (t.empty() || t.size() > 15 || !std::all_of(t.begin(), t.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)); }) ||
                std::stoll(t) < min) {
                fail(kErrBadNumber, {name});
                return;
            }
            out = std::stoll(t);
        };
        if (name == "--server") a.server = value;
        else if (name == "--lang") {
            a.lang = lower(trim(value));
            if (a.lang != "fr" && a.lang != "en") {
                a.lang.clear();
                fail(kErrBadLang);
            }
        } else if (name == "--out") a.out = value;
        else if (name == "--file") a.file = value;
        else if (name == "--text") a.text = value;
        else if (name == "--image") a.images.push_back(value);
        else if (name == "--revision") number(a.revision, 0);
        else if (name == "--reply") number(a.reply, 1);
        else if (name == "--scale") {
            const std::string v = trim(value);
            if (v == "1" || v == "2" || v == "4") a.scale = v[0] - '0';
            else if (!v.empty()) fail(kErrBadScale);
        } else if (name == "--force") a.force = true;
        else if (name == "--original") a.original = true;
        else if (name == "--help" || name == "-h") help = true;
        else if (name == "--version") version = true;
        if (it->second.value && value.empty() && name != "--text" && !a.error) fail(kErrMissingValue, {name});
    }
    if (!words.empty()) {
        a.command = words.front();
        a.positional.assign(words.begin() + 1, words.end());
    }
    if (help) {
        a.command = "help";
        a.error = nullptr;
        return a;
    }
    if (version) {
        a.command = "version";
        a.error = nullptr;
        return a;
    }
    if (a.error) return a;
    if (a.command.empty()) return a;  // no command: the help, with exit code 2 (main.cpp)
    if (!kCommands.count(a.command)) {
        fail(kErrUnknownCommand, {a.command});
        return a;
    }
    if (a.command == "help" || a.command == "version") return a;
    for (const std::string& o : used) {
        const auto& cmds = kOptions.at(o).commands;
        if (!cmds.empty() && !cmds.count(a.command)) {
            fail(kErrOptionNotFor, {o, a.command});
            return a;
        }
    }
    auto tooMany = [&](size_t keep) {
        std::string extra;
        for (size_t i = keep; i < a.positional.size(); ++i) extra += (extra.empty() ? "" : " ") + a.positional[i];
        fail(kErrTooManyArgs, {a.command, extra});
    };
    if (a.command == "login" || a.command == "logout" || a.command == "status") {
        if (!a.positional.empty()) tooMany(0);
    } else if (a.command == "list") {
        if (a.positional.size() > 1) tooMany(1);
    } else {
        if (a.positional.empty() || trim(a.positional[0]).empty()) fail(kErrNeedPath, {a.command});
        else if (a.positional.size() > 1) tooMany(1);
    }
    if (a.error) return a;
    if (a.command == "propose" && a.file.empty()) fail(kErrNeedFile);
    if (a.command == "comment") {
        if (a.text.empty()) fail(kErrNeedText);
        else if (static_cast<int>(a.images.size()) > kCommentImagesMax) fail(kErrTooManyImages, {std::to_string(kCommentImagesMax)});
    }
    if (a.command == "get" && a.original && a.revision > 0) fail(kErrConflict, {"--original", "--revision"});
    if (a.command == "comment" && a.reply > 0 && a.revision >= 0) fail(kErrConflict, {"--reply", "--revision"});
    return a;
}

std::string helpText(Lang lang, const std::string& defaultServer) {
    const std::string pad = "      ";
    std::string out;
    auto line = [&](const std::string& s) { out += s + "\n"; };
    auto command = [&](const std::string& syntax, const std::string& what) {
        line("  " + syntax);
        line(pad + what);
    };
    line(tr(lang, kHelpTitle, {COSMIC_VERSION_STRING}));
    line("");
    line(tr(lang, kHelpUsage));
    line("");
    line(tr(lang, kHelpCommands));
    command("login", tr(lang, kHelpLogin));
    command("logout", tr(lang, kHelpLogout));
    command("status", tr(lang, kHelpStatus));
    command(tr(lang, kHelpListSyntax), tr(lang, kHelpList));
    command(tr(lang, kHelpGetSyntax), tr(lang, kHelpGet));
    command(tr(lang, kHelpTemplateSyntax), tr(lang, kHelpTemplate));
    command(tr(lang, kHelpProposeSyntax), tr(lang, kHelpPropose));
    command(tr(lang, kHelpCommentSyntax), tr(lang, kHelpComment, {numberText(lang, kCommentTextMax), std::to_string(kCommentImagesMax)}));
    command(tr(lang, kHelpCommentsSyntax), tr(lang, kHelpComments));
    line("");
    line(tr(lang, kHelpOptions));
    line("  " + tr(lang, kHelpServer, {defaultServer.empty() ? "?" : defaultServer}));
    line("  " + tr(lang, kHelpLang));
    line("  " + tr(lang, kHelpHelp));
    line("");
#ifdef _WIN32
    line(tr(lang, kHelpKeyWindows));
#else
    line(tr(lang, kHelpKeyPosix));
#endif
    line(tr(lang, kHelpKeyEnv));
    line(tr(lang, kHelpExit));
    line(tr(lang, kHelpMore));
    return out;
}

// ------------------------------------------------------------------ the server

std::string sanitizeServer(const std::string& raw) {
    std::string url = trim(raw);
    while (!url.empty() && url.back() == '/') url.pop_back();
    ParsedUrl p;
    if (!parseHttpUrl(url, p)) return {};
    if (!p.https && !isLoopbackHost(p.host)) return {};
    if (p.pathAndQuery != "/" && !p.pathAndQuery.empty()) return {};  // the API lives at the root
    if (p.host.empty()) return {};
    return url;
}

std::string urlEncode(const std::string& s) {
    static const char* kHex = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : s) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~' || c == '/') out += static_cast<char>(c);
        else {
            out += '%';
            out += kHex[c >> 4];
            out += kHex[c & 15];
        }
    }
    return out;
}

bool looksLikeKey(const std::string& key) {
    if (key.rfind("cpk_", 0) != 0) return false;
    const std::string rest = key.substr(4);
    if (rest.size() < 43 || rest.size() > 100) return false;
    return std::all_of(rest.begin(), rest.end(), [](char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_'; });
}

std::string encodeKeyFile(const SavedKey& k) {
    Json j = {{"format", "cosmic.assets_key"}, {"formatVersion", 1}, {"server", k.server}, {"key", k.key}};
    return j.dump() + "\n";
}

std::optional<SavedKey> decodeKeyFile(const std::string& text) {
    Json j = Json::parse(text, nullptr, false);
    if (!j.is_object() || str(j, "format") != "cosmic.assets_key" || num(j, "formatVersion") != 1) return std::nullopt;
    SavedKey k{sanitizeServer(str(j, "server")), str(j, "key")};
    if (k.server.empty() || !looksLikeKey(k.key)) return std::nullopt;
    return k;
}

// ------------------------------------------------------------------ outputs

std::string numberText(Lang lang, long long n) {
    const bool negative = n < 0;
    std::string digits = std::to_string(negative ? -n : n);
    const std::string sep = lang == Lang::Fr ? " " : ",";
    std::string out;
    for (size_t i = 0; i < digits.size(); ++i) {
        if (i > 0 && (digits.size() - i) % 3 == 0) out += sep;
        out += digits[i];
    }
    return negative ? "-" + out : out;
}

std::string bytesText(Lang lang, long long n) {
    if (n < 1024) return tr(lang, kBytes, {numberText(lang, n)});
    if (n < 1024 * 1024) return tr(lang, kKilobytes, {oneDecimal(lang, static_cast<double>(n) / 1024.0)});
    return tr(lang, kMegabytes, {oneDecimal(lang, static_cast<double>(n) / (1024.0 * 1024.0))});
}

std::string typeText(Lang lang, const std::string& type) {
    static const std::map<std::string, const Text*> kTypes = {
        {"image", &kTypeImage}, {"animation", &kTypeAnimation}, {"sound", &kTypeSound}, {"music", &kTypeMusic},
        {"font", &kTypeFont},   {"data", &kTypeData},           {"text", &kTypeText},
    };
    auto it = kTypes.find(type);
    return tr(lang, it == kTypes.end() ? kTypeOther : *it->second);
}

std::string statusText(Lang lang, const std::string& status) {
    static const std::map<std::string, const Text*> kStatus = {
        {"original", &kStatusOriginal}, {"proposed", &kStatusProposed}, {"trial", &kStatusTrial},
        {"published", &kStatusPublished}, {"retired", &kStatusRetired}, {"rejected", &kStatusRejected},
    };
    auto it = kStatus.find(status);
    return it == kStatus.end() ? status : tr(lang, *it->second);
}

size_t codePoints(const std::string& utf8) {
    size_t n = 0;
    for (unsigned char c : utf8)
        if ((c & 0xC0) != 0x80) ++n;
    return n;
}

std::string rightsText(Lang lang, const Json& rights) {
    static const std::vector<std::pair<std::string, const Text*>> kRights = {
        {"read", &kRightRead}, {"comment", &kRightComment}, {"propose", &kRightPropose}, {"publish", &kRightPublish}};
    std::set<std::string> have;
    if (rights.is_array())
        for (const Json& r : rights)
            if (r.is_string()) have.insert(r.get<std::string>());
    std::string out;
    for (const auto& [id, text] : kRights)
        if (have.count(id)) out += (out.empty() ? "" : " · ") + tr(lang, *text);
    return out.empty() ? tr(lang, kNoRight) : out;
}

std::string dayOf(Lang lang, const std::string& iso) {
    if (iso.size() < 10 || iso[4] != '-' || iso[7] != '-') return iso;
    const std::string y = iso.substr(0, 4), m = iso.substr(5, 2), d = iso.substr(8, 2);
    return lang == Lang::Fr ? d + "/" + m + "/" + y : y + "-" + m + "-" + d;
}

std::string momentOf(Lang lang, const std::string& iso) {
    if (iso.size() < 16 || iso[10] != 'T' || iso[13] != ':') return dayOf(lang, iso);
    return dayOf(lang, iso) + " " + iso.substr(11, 5) + " UTC";
}

std::string keyInfoText(Lang lang, const Json& me, const std::string& server) {
    const Json key = me.is_object() && me.contains("key") ? me["key"] : Json::object();
    const Json player = me.is_object() && me.contains("player") ? me["player"] : Json::object();
    std::string masked = str(key, "masked");
    if (masked.empty()) masked = "cpk_••••" + str(key, "last4");
    std::string out;
    out += tr(lang, kInfoKey, {str(key, "name"), masked}) + "\n";
    out += tr(lang, kInfoRights, {rightsText(lang, key.is_object() && key.contains("rights") ? key["rights"] : Json::array())}) + "\n";
    out += tr(lang, kInfoExpires, {dayOf(lang, str(key, "expires_at"))}) + "\n";
    out += tr(lang, kInfoAccount, {str(player, "username")}) + "\n";
    std::string where = server;
    const Json info = me.is_object() && me.contains("server") ? me["server"] : Json::object();
    if (!str(info, "environment").empty()) where += " (" + str(info, "environment") + ")";
    out += tr(lang, kInfoServer, {where}) + "\n";
    return out;
}

std::string Dictionary::translate(Lang lang, const std::string& french) const {
    if (lang == Lang::Fr || !strings.is_object()) return french;
    auto it = strings.find(french);
    return it != strings.end() && it->is_string() && !it->get<std::string>().empty() ? it->get<std::string>() : french;
}

std::string checksText(Lang lang, const Json& checks, const Dictionary& dict) {
    // The checks that only inform (shown « i », as on the site: fiche.js INFO_CHECKS).
    static const std::set<std::string> kInfo = {"unlocked", "depth16", "color_profile"};
    std::string out;
    if (!checks.is_array()) return out;
    for (const Json& c : checks) {
        if (!c.is_object()) continue;
        const bool ok = c.value("ok", false);
        const std::string mark = !ok ? "[x]" : kInfo.count(str(c, "id")) ? "[i]" : "[ok]";
        std::string text = str(c, "text");
        const std::string pattern = str(c, "template");
        if (lang == Lang::En && !pattern.empty()) {
            const std::string en = dict.translate(lang, pattern);
            if (en != pattern) {
                std::vector<std::string> args;
                for (const Json& v : arrayOf(c, "args")) {
                    if (v.is_string()) args.push_back(v.get<std::string>());
                    else if (v.is_number_integer()) args.push_back(numberText(lang, v.get<long long>()));
                    else if (v.is_number()) {
                        char buf[32];
                        std::snprintf(buf, sizeof buf, "%g", v.get<double>());
                        args.push_back(buf);
                    }
                }
                text = fillSlots(en, args);
            }
        }
        out += "  " + mark + " " + text + "\n";
    }
    return out;
}

std::string folderPath(const Json& manifest, const std::string& id) {
    std::map<std::string, std::pair<std::string, std::string>> byId;  // id -> {name, parent}
    for (const Json& f : arrayOf(manifest, "folders")) byId[str(f, "id")] = {str(f, "name"), str(f, "parent")};
    std::vector<std::string> names;
    std::string cur = id;
    for (int guard = 0; !cur.empty() && guard < 64; ++guard) {
        auto it = byId.find(cur);
        if (it == byId.end()) break;
        names.push_back(it->second.first);
        cur = it->second.second;
    }
    std::string out;
    for (auto it = names.rbegin(); it != names.rend(); ++it) out += (out.empty() ? "" : "/") + *it;
    return out;
}

namespace {

/// The path of names of a folder as `lang` shows it (each name through the dictionary in English, as the site's tn()).
std::string shownPath(Lang lang, const Json& manifest, const std::string& id, const Dictionary* dict) {
    if (!dict || lang == Lang::Fr) return folderPath(manifest, id);
    std::string out;
    const std::string fr = folderPath(manifest, id);
    size_t start = 0;
    while (start <= fr.size()) {
        size_t slash = fr.find('/', start);
        if (slash == std::string::npos) slash = fr.size();
        out += (out.empty() ? "" : "/") + dict->translate(lang, fr.substr(start, slash - start));
        start = slash + 1;
    }
    return out;
}

}  // namespace

std::optional<std::string> findFolder(const Json& manifest, const std::string& query, const Dictionary* dict) {
    const std::string q = normalPath(query);
    if (q.empty()) return std::string();
    const Json& folders = arrayOf(manifest, "folders");
    for (const Json& f : folders)
        if (str(f, "id") == q || str(f, "id") == query) return str(f, "id");
    for (const Json& f : folders)
        if (folderPath(manifest, str(f, "id")) == q) return str(f, "id");
    const std::string fq = fold(q);
    for (const Json& f : folders) {
        const std::string id = str(f, "id");
        if (fold(folderPath(manifest, id)) == fq || fold(id) == fq) return id;
        if (dict && fold(shownPath(Lang::En, manifest, id, dict)) == fq) return id;
    }
    return std::nullopt;
}

std::string listingText(Lang lang, const Json& manifest, const std::string& folderId, const Json& changes, const Dictionary* dict) {
    std::string out;
    const Json pack = manifest.is_object() && manifest.contains("pack") ? manifest["pack"] : Json();
    out += tr(lang, kListPack, {str(pack, "game_version"), numberText(lang, num(pack, "asset_count"))}) + "\n";
    out += (folderId.empty() ? tr(lang, kListRoot) : shownPath(lang, manifest, folderId, dict) + "  (" + folderId + ")") + "\n";

    // Sub-folders, in the manifest's order (then by name), with their number of assets.
    std::vector<const Json*> subs;
    for (const Json& f : arrayOf(manifest, "folders"))
        if (str(f, "parent") == folderId) subs.push_back(&f);
    std::stable_sort(subs.begin(), subs.end(), [](const Json* a, const Json* b) {
        const long long oa = num(*a, "order"), ob = num(*b, "order");
        return oa != ob ? oa < ob : str(*a, "name") < str(*b, "name");
    });
    // Published revisions (2.151: and their scale, ×2 or ×4 of the original) and pending proposals, by path.
    struct State {
        long long published = 0, scale = 1;
        size_t proposals = 0;
    };
    std::map<std::string, State> state;
    for (const Json& c : arrayOf(changes, "changes")) {
        const Json pub = c.is_object() && c.contains("published") ? c["published"] : Json();
        state[str(c, "path")] = {pub.is_object() ? num(pub, "revision") : 0, pub.is_object() ? num(pub, "scale", 1) : 1, arrayOf(c, "proposals").size()};
    }
    std::vector<const Json*> assets;
    for (const Json& a : arrayOf(manifest, "assets"))
        if (str(a, "folder") == folderId) assets.push_back(&a);
    std::stable_sort(assets.begin(), assets.end(), [](const Json* a, const Json* b) { return str(*a, "path") < str(*b, "path"); });

    if (subs.empty() && assets.empty()) return out + "  " + tr(lang, kListEmpty) + "\n";
    if (!subs.empty()) {
        out += tr(lang, kListFolders) + "\n";
        for (const Json* f : subs) {
            const long long count = num(*f, "count");
            const std::string n = count == 1 ? tr(lang, kListAssetCount1) : tr(lang, kListAssetCountN, {numberText(lang, count)});
            out += "  " + shownPath(lang, manifest, str(*f, "id"), dict) + "/  (" + n + ", " + bytesText(lang, num(*f, "bytes")) + ")\n";
        }
    }
    if (!assets.empty()) {
        out += tr(lang, kListAssets) + "\n";
        for (const Json* a : assets) {
            std::vector<std::string> facts{typeText(lang, str(*a, "type"))};
            const long long w = num(*a, "width"), h = num(*a, "height");
            if (w > 0 && h > 0) facts.push_back(std::to_string(w) + "×" + std::to_string(h));
            facts.push_back(bytesText(lang, num(*a, "bytes")));
            auto it = state.find(str(*a, "path"));
            if (it != state.end()) {
                const State& s = it->second;
                if (s.published > 0)
                    facts.push_back(s.scale == 2 || s.scale == 4 ? tr(lang, kListPublishedScaled, {std::to_string(s.published), std::to_string(s.scale)})
                                                                 : tr(lang, kListPublished, {std::to_string(s.published)}));
                if (s.proposals == 1) facts.push_back(tr(lang, kListProposals1));
                else if (s.proposals > 1) facts.push_back(tr(lang, kListProposalsN, {std::to_string(s.proposals)}));
            }
            if (!str(*a, "locked").empty()) facts.push_back(tr(lang, kListLocked));
            std::string line;
            for (const std::string& f : facts) line += (line.empty() ? "" : " · ") + f;
            out += "  " + str(*a, "path") + "  " + line + "\n";
        }
    }
    return out;
}

std::optional<long long> revisionIdOf(const Json& history, long long number) {
    for (const Json& r : arrayOf(history, "revisions"))
        if (num(r, "revision", -1) == number && r.contains("id") && r["id"].is_number_integer()) return r["id"].get<long long>();
    return std::nullopt;
}

long long liveRevisionOf(const Json& history) { return num(history, "live_revision", 0); }

std::string commentsText(Lang lang, const Json& data, const Dictionary& dict) {
    (void)dict;
    const Json& comments = arrayOf(data, "comments");
    const std::string path = str(data, "path");
    if (comments.empty()) return tr(lang, kCommentsNone, {path}) + "\n";
    std::string out = tr(lang, kCommentsTitle, {path, numberText(lang, num(data, "total", static_cast<long long>(comments.size())))}) + "\n";
    auto one = [&](const Json& c, bool reply) {
        const Json author = c.contains("author") ? c["author"] : Json();
        std::string head = tr(lang, reply ? kCommentReply : kCommentHead,
                              {std::to_string(num(c, "id")), momentOf(lang, str(c, "created_at")), str(author, "username")});
        std::vector<std::string> extras;
        const Json rev = c.contains("revision") ? c["revision"] : Json();
        if (rev.is_object()) extras.push_back(tr(lang, kCommentAbout, {std::to_string(num(rev, "revision"))}));
        const Json key = c.contains("key") ? c["key"] : Json();
        if (key.is_object()) extras.push_back(tr(lang, kCommentViaKey, {str(key, "name")}));
        const size_t images = arrayOf(c, "images").size();
        if (images == 1) extras.push_back(tr(lang, kCommentImages1));
        else if (images > 1) extras.push_back(tr(lang, kCommentImagesN, {std::to_string(images)}));
        for (const std::string& e : extras) head += " · " + e;
        const std::string indent = reply ? "      " : "  ";
        out += indent + head + "\n";
        // The text, each of its lines indented.
        std::string text = str(c, "text");
        size_t start = 0;
        while (start <= text.size()) {
            size_t nl = text.find('\n', start);
            if (nl == std::string::npos) nl = text.size();
            out += indent + "  " + text.substr(start, nl - start) + "\n";
            start = nl + 1;
        }
    };
    for (const Json& c : comments) {
        out += "\n";
        one(c, false);
        for (const Json& r : arrayOf(c, "replies")) one(r, true);
    }
    return out;
}

std::string serverErrorText(Lang lang, const Json& error, int status, const Dictionary& dict) {
    const std::string code = str(error, "code");
    std::string message = dict.translate(lang, str(error, "message"));
    if (message.empty()) message = tr(lang, kServerBadAnswer, {std::to_string(status)});
    std::string out = tr(lang, kServerRefused, {std::to_string(status), code.empty() ? "?" : code, message});
    // Validation errors: each field and what it expects.
    const Json details = error.is_object() && error.contains("details") ? error["details"] : Json();
    if (code == "VALIDATION_ERROR" && details.is_array())
        for (const Json& d : details)
            if (d.is_object()) out += "\n" + tr(lang, kServerField, {str(d, "field"), dict.translate(lang, str(d, "message"))});
    return out;
}

int exitOfStatus(int status, const std::string& code) {
    if (status == 401 || code.rfind("API_KEY_", 0) == 0) return kAuth;
    if (status >= 500) return kNetwork;
    return kRefused;
}

}  // namespace cosmic::assets_tool
