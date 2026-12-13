#pragma once

// cosmic-assets (2.151, docs/online/API_KEYS.md): the command-line tool of the site de gestion's assets, for an
// administrator and the agents that run commands. It talks to the Cosmic Online server with an API key
// (`Authorization: Bearer cpk_…`), never with a password or a game session: login (the key, asked without echo,
// checked by the server, kept on this computer), logout, list, get, template, propose, comment, status.
//
// This header holds the parts without side effects (tested by tests/test_cosmic_assets.cpp): the arguments, the
// texts in French and English, the server's address, the key file's contents, the folder search, the outputs.
// KeyStore.cpp holds what touches the system (the protected key file, the console, the language), main.cpp the
// commands and their HTTP calls (game/online/HttpTransport: WinHTTP on Windows, libcurl elsewhere).

#include <optional>
#include <string>
#include <vector>

#include "engine/core/Json.h"

namespace cosmic::assets_tool {

enum class Lang { Fr, En };

/// Exit codes (documented in --help and docs/online/API_KEYS.md).
enum Exit : int {
    kOk = 0,
    kRefused = 1,   // the server refused what was asked (checks failed, unknown asset, a comment refused…)
    kUsage = 2,     // the command line is wrong
    kAuth = 3,      // no key, or the key is refused (unknown, revoked, expired, a right missing, no longer admin)
    kNetwork = 4,   // the server cannot be reached, or is unavailable
    kLocal = 5,     // a local file cannot be read or written
};

// ------------------------------------------------------------------ texts

/// Every text the tool prints: French, and its English (also in data/i18n/en.json, checked by the tests).
struct Text {
    const char* fr;
    const char* en;
};

/// The tool's texts, for the tests (each French one must have this English in data/i18n/en.json).
const std::vector<Text>& allTexts();

/// `text` in `lang`, its slots {0}, {1}… filled with `args`.
std::string tr(Lang lang, const Text& text, const std::vector<std::string>& args = {});
/// Fills the slots {0}, {1}… of `pattern`.
std::string fillSlots(const std::string& pattern, const std::vector<std::string>& args);

/// The language from the environment's values (LC_ALL, LC_MESSAGES, LANG): French when the first set one starts with
/// "fr", else English. `forced` ("fr" / "en", from --lang) wins.
Lang languageFrom(const std::string& forced, const std::vector<std::string>& envValues);

// ------------------------------------------------------------------ arguments

struct Args {
    std::string command;                  // login, logout, status, list, get, template, propose, comment, help, version
    std::vector<std::string> positional;  // after the command
    std::string server, lang, out, file, text;
    std::vector<std::string> images;
    long long revision = 0;  // comment --revision <id>
    long long reply = 0;     // comment --reply <comment id>
    bool force = false;      // get / template: replace an existing file
    bool original = false;   // get: the pack's original even when a revision is published
    /// Empty when the line holds; else what is wrong (French and English, by the language of the caller).
    std::vector<std::string> errorArgs;
    const Text* error = nullptr;
};

/// The command line (without the program's name). Options may come anywhere: --name value or --name=value.
Args parseArgs(const std::vector<std::string>& argv);

/// The help (--help, or a command line that does not hold), in `lang`.
std::string helpText(Lang lang, const std::string& defaultServer);

// ------------------------------------------------------------------ the server

/// An address of a Cosmic Online server as the game takes it: https (http only towards this computer), no path,
/// no trailing slash. Empty when it does not hold.
std::string sanitizeServer(const std::string& raw);

/// `s` for a query string (RFC 3986 unreserved kept, the rest %XX of its UTF-8 bytes).
std::string urlEncode(const std::string& s);

/// The shape of a key (`cpk_` + 43 to 100 base64url characters); the server says whether it is real.
bool looksLikeKey(const std::string& key);

/// The contents of the key file (before its protection): {format, server, key}; and back. nullopt when unreadable.
struct SavedKey {
    std::string server;
    std::string key;
};
std::string encodeKeyFile(const SavedKey& k);
std::optional<SavedKey> decodeKeyFile(const std::string& text);

// ------------------------------------------------------------------ outputs

/// The rights of a key, in `lang` (« Lire · Commenter »).
std::string rightsText(Lang lang, const Json& rights);
/// A date of the server (ISO 8601) as a day: 13/03/2027 (French), 2027-03-13 (English).
std::string dayOf(Lang lang, const std::string& iso);
/// GET /site/keys/me: what the key is (name, last 4 characters, rights, expiry, account, server). Never the key.
std::string keyInfoText(Lang lang, const Json& me, const std::string& server);

/// The texts of the game's dictionary (data/i18n/en.json "strings"), to show the server's French messages in
/// English when the tool is installed with the game; empty elsewhere (the French text is shown).
struct Dictionary {
    Json strings = Json::object();
    std::string translate(Lang lang, const std::string& french) const;
};

/// The checks of an import (pngCheck.ts: {id, ok, text, template, args}), one per line: [ok] / [x] / [i].
std::string checksText(Lang lang, const Json& checks, const Dictionary& dict);

/// The folder of the manifest named by `query`: its path of names as the site shows it (« Personnages/Nova »,
/// case and accents as written, or folded), or its id (« characters/nova »). Empty query: the root (""). nullopt
/// when none.
std::optional<std::string> findFolder(const Json& manifest, const std::string& query);
/// The path of names of a folder (« Personnages/Nova »).
std::string folderPath(const Json& manifest, const std::string& id);
/// The listing of a folder: its sub-folders, then its assets (path, type, size, a published revision).
std::string listingText(Lang lang, const Json& manifest, const std::string& folderId, const Json& changes);

/// The message of a server's error in `lang` (its French message through the dictionary when it has it).
std::string serverErrorText(Lang lang, const Json& error, int status, const Dictionary& dict);
/// The exit code of a refused request: kAuth for the key's refusals, kNetwork for 5xx, else kRefused.
int exitOfStatus(int status, const std::string& code);

}  // namespace cosmic::assets_tool
