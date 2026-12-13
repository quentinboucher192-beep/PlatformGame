// cosmic-assets (2.150, tools/cosmic_assets, docs/online/API_KEYS.md): the command-line tool of the site's assets
// without its HTTP calls. Its texts and their English in data/i18n/en.json; the command line (options anywhere,
// --name=value, the options a command does not take, the errors); the server's address (https, http only towards
// this computer, no path); the key's shape and its file (round trip, refused contents, 0600 and a 0700 folder on
// POSIX, forgotten); the outputs: rights, dates, sizes, checks of an import in English through the dictionary,
// the folder found by its names or its id, a folder's listing, the « Avis », a server's refusal and its exit code.

#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "tests/TestFramework.h"
#include "tools/cosmic_assets/CosmicAssets.h"
#include "tools/cosmic_assets/System.h"

#ifndef _WIN32
#include <sys/stat.h>
#endif

using namespace cosmic;
using namespace cosmic::assets_tool;
namespace fs = std::filesystem;

namespace {

Json readJson(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return Json::parse(text, nullptr, false);
}

std::set<std::string> slotsOf(const std::string& s) {
    std::set<std::string> out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '{') continue;
        size_t j = i + 1;
        while (j < s.size() && std::isdigit(static_cast<unsigned char>(s[j]))) ++j;
        if (j > i + 1 && j < s.size() && s[j] == '}') out.insert(s.substr(i, j - i + 1));
    }
    return out;
}

bool contains(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

const std::string kKey = "cpk_" + std::string(43, 'A');

fs::path freshDir(const char* name) {
    std::random_device rd;
    const fs::path d = fs::temp_directory_path() / (std::string(name) + "-" + std::to_string(rd()));
    fs::remove_all(d);
    return d;
}

Json manifest() {
    return Json::parse(R"({
        "pack": {"game_version": "2.150.0", "asset_count": 4},
        "folders": [
            {"id": "characters", "name": "Personnages", "parent": "", "order": 1, "count": 3, "bytes": 5000},
            {"id": "characters/nova", "name": "Nova", "parent": "characters", "order": 0, "count": 2, "bytes": 4000},
            {"id": "elements", "name": "Éléments", "parent": "", "order": 2, "count": 1, "bytes": 2000000}
        ],
        "assets": [
            {"path": "sprites/player/nova.png", "folder": "characters/nova", "type": "image", "bytes": 3000, "width": 64, "height": 48, "locked": ""},
            {"path": "animations/nova.json", "folder": "characters/nova", "type": "animation", "bytes": 1000, "width": 0, "height": 0, "locked": ""},
            {"path": "sprites/kraken.png", "folder": "characters", "type": "image", "bytes": 1000, "width": 16, "height": 16, "locked": "simulation"},
            {"path": "sounds/jump.wav", "folder": "elements", "type": "sound", "bytes": 2000000}
        ]
    })");
}

}  // namespace

TEST_CASE("cosmic-assets: chaque texte a son anglais dans data/i18n/en.json") {
    const Json en = readJson(fs::path(COSMIC_SOURCE_DIR) / "data" / "i18n" / "en.json");
    CHECK(en.is_object() && en.contains("strings"));
    const Json& strings = en["strings"];
    std::map<std::string, std::string> seen;
    for (const Text& t : allTexts()) {
        const std::string fr = t.fr, english = t.en;
        CHECK(!fr.empty() && !english.empty());
        // The same slots in both languages.
        CHECK(slotsOf(fr) == slotsOf(english));
        // One French text, one English (the dictionary is keyed by the French).
        auto [it, fresh] = seen.emplace(fr, english);
        CHECK(fresh || it->second == english);
        if (!strings.contains(fr) || strings[fr] != english) {
            std::cerr << "  en.json : " << fr << " -> " << (strings.contains(fr) ? strings[fr].dump() : "(absent)") << " ; attendu : " << english << "\n";
            CHECK(strings.contains(fr) && strings[fr] == english);
        }
    }
    CHECK(allTexts().size() > 100);
    // The help in both languages: every command, the exit codes, the honest word on the key file.
    for (Lang lang : {Lang::Fr, Lang::En}) {
        const std::string help = helpText(lang, "https://serveur.example");
        for (const char* c : {"login", "logout", "status", "list", "get <", "template <", "--scale 2|4", "propose <", "comment <", "comments <", "--server", "--lang"})
            CHECK(contains(help, c));
        CHECK(contains(help, "https://serveur.example"));
        CHECK(contains(help, "COSMIC_ASSETS_KEY"));
#ifdef _WIN32
        CHECK(contains(help, "DPAPI"));
#else
        CHECK(contains(help, "0600"));
        CHECK(contains(help, lang == Lang::Fr ? "pas chiffrée" : "not encrypted"));
#endif
    }
    CHECK(contains(helpText(Lang::Fr, "x"), "Codes de sortie : 0 réussi"));
    CHECK(contains(helpText(Lang::En, "x"), "Exit codes: 0 success"));
    CHECK(tr(Lang::Fr, kFileExists, {"a.png"}) == "a.png existe déjà : --force pour le remplacer, ou --out pour un autre nom.");
    CHECK(fillSlots("{1}-{0}-{2}-{x}", {"a", "b"}) == "b-a--{x}");
    // The language: --lang, then LC_ALL / LC_MESSAGES / LANG, then the system's.
    CHECK(languageFrom("en", {"fr_FR.UTF-8"}, Lang::Fr) == Lang::En);
    CHECK(languageFrom("fr", {}, Lang::En) == Lang::Fr);
    CHECK(languageFrom("", {"", "fr_CA.UTF-8", "en_US"}, Lang::En) == Lang::Fr);
    CHECK(languageFrom("", {"C.UTF-8", "fr_FR"}, Lang::Fr) == Lang::En);
    CHECK(languageFrom("", {"", "", ""}, Lang::Fr) == Lang::Fr);
    CHECK(languageFrom("", {}, Lang::En) == Lang::En);
}

TEST_CASE("cosmic-assets: la ligne de commande") {
    auto P = [](std::vector<std::string> v) { return parseArgs(v); };
    Args a = P({});
    CHECK(a.command.empty() && !a.error);
    a = P({"--help"});
    CHECK(a.command == "help" && !a.error);
    a = P({"get", "--nope", "-h"});
    CHECK(a.command == "help" && !a.error);  // --help wins over a mistake
    CHECK(P({"--version"}).command == "version");
    CHECK(P({"help"}).command == "help");

    a = P({"--server", "https://a.example", "get", "sprites/a.png", "--out=b.png", "--force", "--lang", "EN"});
    CHECK(!a.error && a.command == "get" && a.positional == std::vector<std::string>{"sprites/a.png"});
    CHECK(a.server == "https://a.example" && a.out == "b.png" && a.force && a.lang == "en" && a.revision == -1 && !a.original);
    a = P({"get", "x.png", "--revision", "3"});
    CHECK(!a.error && a.revision == 3);
    a = P({"get", "x.png", "--revision=0"});
    CHECK(!a.error && a.revision == 0);
    a = P({"get", "x.png", "--original", "--revision", "2"});
    CHECK(a.error == &kErrConflict);
    a = P({"get", "x.png", "--revision", "-2"});
    CHECK(a.error == &kErrUnknownOption || a.error == &kErrBadNumber);
    a = P({"get", "x.png", "--revision", "abc"});
    CHECK(a.error == &kErrBadNumber && a.errorArgs == std::vector<std::string>{"--revision"});
    a = P({"get"});
    CHECK(a.error == &kErrNeedPath && a.errorArgs == std::vector<std::string>{"get"});
    a = P({"get", "a.png", "b.png"});
    CHECK(a.error == &kErrTooManyArgs && a.errorArgs == (std::vector<std::string>{"get", "b.png"}));
    a = P({"fetch", "a.png"});
    CHECK(a.error == &kErrUnknownCommand && a.errorArgs == std::vector<std::string>{"fetch"});
    a = P({"get", "a.png", "--bogus"});
    CHECK(a.error == &kErrUnknownOption && a.errorArgs == std::vector<std::string>{"--bogus"});
    a = P({"get", "a.png", "--out"});
    CHECK(a.error == &kErrMissingValue);
    a = P({"get", "a.png", "--lang", "de"});
    CHECK(a.error == &kErrBadLang && a.lang.empty());
    a = P({"list", "--file", "a.png"});
    CHECK(a.error == &kErrOptionNotFor && a.errorArgs == (std::vector<std::string>{"--file", "list"}));
    a = P({"login", "cpk_secret"});
    CHECK(a.error == &kErrTooManyArgs);  // the key is never taken from the command line
    a = P({"list"});
    CHECK(!a.error && a.positional.empty());
    a = P({"list", "Personnages/Nova"});
    CHECK(!a.error && a.positional.size() == 1);
    a = P({"list", "a", "b"});
    CHECK(a.error == &kErrTooManyArgs);

    a = P({"propose", "sprites/a.png"});
    CHECK(a.error == &kErrNeedFile);
    a = P({"propose", "sprites/a.png", "--file", "a_v2.png"});
    CHECK(!a.error && a.file == "a_v2.png");
    a = P({"comment", "sprites/a.png"});
    CHECK(a.error == &kErrNeedText);
    a = P({"comment", "sprites/a.png", "--text", "Bien", "--image", "1.png", "--image=2.png", "--revision", "2"});
    CHECK(!a.error && a.text == "Bien" && a.images.size() == 2 && a.revision == 2);
    a = P({"comment", "sprites/a.png", "--text", "-"});
    CHECK(!a.error && a.text == "-");
    a = P({"comment", "a", "--text", "x", "--image", "1", "--image", "2", "--image", "3", "--image", "4", "--image", "5"});
    CHECK(a.error == &kErrTooManyImages && a.errorArgs == std::vector<std::string>{"4"});
    a = P({"comment", "a", "--text", "x", "--reply", "0"});
    CHECK(a.error == &kErrBadNumber);
    a = P({"comment", "a", "--text", "x", "--reply", "12", "--revision", "1"});
    CHECK(a.error == &kErrConflict);
    a = P({"comment", "--text", "x", "--", "-odd.png"});
    CHECK(a.error == nullptr && a.command == "comment" && a.positional == std::vector<std::string>{"-odd.png"} && a.text == "x");
    a = P({"comments", "sprites/a.png", "--force"});
    CHECK(a.error == &kErrOptionNotFor);

    // 2.151: the sheet of a high-resolution texture, ×2 or ×4 of the original (template only).
    a = P({"template", "sprites/a.png"});
    CHECK(!a.error && a.scale == 1);
    a = P({"template", "sprites/a.png", "--scale", "2"});
    CHECK(!a.error && a.scale == 2);
    a = P({"template", "--scale=4", "sprites/a.png", "--out", "a.zip"});
    CHECK(!a.error && a.scale == 4 && a.out == "a.zip");
    a = P({"template", "sprites/a.png", "--scale", " 1 "});
    CHECK(!a.error && a.scale == 1);
    for (const char* bad : {"3", "8", "x2", "0", "-2"}) {
        a = P({"template", "sprites/a.png", "--scale", bad});
        CHECK(a.error == &kErrBadScale || a.error == &kErrUnknownOption);
        CHECK(a.scale == 1);
    }
    a = P({"template", "sprites/a.png", "--scale"});
    CHECK(a.error == &kErrMissingValue);
    a = P({"template", "sprites/a.png", "--scale="});
    CHECK(a.error == &kErrMissingValue);
    a = P({"propose", "sprites/a.png", "--file", "a.png", "--scale", "2"});
    CHECK(a.error == &kErrOptionNotFor && a.errorArgs == (std::vector<std::string>{"--scale", "propose"}));
    a = P({"get", "sprites/a.png", "--scale", "2"});
    CHECK(a.error == &kErrOptionNotFor);
}

TEST_CASE("cosmic-assets: adresse du serveur, forme de la clé, encodage") {
    CHECK(sanitizeServer(" https://cosmic.example/ ") == "https://cosmic.example");
    CHECK(sanitizeServer("https://cosmic.example:8443") == "https://cosmic.example:8443");
    CHECK(sanitizeServer("http://127.0.0.1:8787") == "http://127.0.0.1:8787");
    CHECK(sanitizeServer("http://localhost:8787/") == "http://localhost:8787");
    CHECK(sanitizeServer("http://cosmic.example").empty());     // plain http only towards this computer
    CHECK(sanitizeServer("https://cosmic.example/api").empty()); // no path
    CHECK(sanitizeServer("ftp://cosmic.example").empty());
    CHECK(sanitizeServer("cosmic.example").empty());
    CHECK(sanitizeServer("").empty());

    CHECK(looksLikeKey(kKey));
    CHECK(looksLikeKey("cpk_" + std::string(40, 'a') + "-_9"));
    CHECK(!looksLikeKey("cpk_" + std::string(42, 'a')));
    CHECK(!looksLikeKey("cpk_" + std::string(101, 'a')));
    CHECK(!looksLikeKey("cpx_" + std::string(43, 'a')));
    CHECK(!looksLikeKey("cpk_" + std::string(42, 'a') + "="));
    CHECK(!looksLikeKey("cpk_" + std::string(42, 'a') + " "));

    CHECK(urlEncode("sprites/player/nova.png") == "sprites/player/nova.png");
    CHECK(urlEncode("a b&c=d?é#") == "a%20b%26c%3Dd%3F%C3%A9%23");
}

TEST_CASE("cosmic-assets: le fichier de la clé") {
    const SavedKey k{"https://cosmic.example", kKey};
    const std::string text = encodeKeyFile(k);
    auto back = decodeKeyFile(text);
    CHECK(back && back->server == k.server && back->key == k.key);
    CHECK(!decodeKeyFile(""));
    CHECK(!decodeKeyFile("{}"));
    // Built outside CHECK: MSVC's preprocessor misreads a raw string with an odd number of quotes in a macro argument.
    const std::string wrongVersion = std::string(R"({"format":"cosmic.assets_key","formatVersion":2,"server":"https://a.example","key":")") + kKey + "\"}";
    const std::string plainHttp = std::string(R"({"format":"cosmic.assets_key","formatVersion":1,"server":"http://a.example","key":")") + kKey + "\"}";
    const std::string shortKey = R"({"format":"cosmic.assets_key","formatVersion":1,"server":"https://a.example","key":"cpk_short"})";
    CHECK(!decodeKeyFile(wrongVersion));
    CHECK(!decodeKeyFile(plainHttp));
    CHECK(!decodeKeyFile(shortKey));

    const fs::path dir = freshDir("cosmic-assets-key");
    const fs::path file = dir / "cosmic-platformer" / "cosmic-assets.key";
    SavedKey loaded;
    std::string error;
    CHECK(loadKey(file, loaded, &error) == KeyLoad::Missing);
    CHECK(saveKey(file, k, &error));
    CHECK(loadKey(file, loaded, &error) == KeyLoad::Ok);
    CHECK(loaded.server == k.server && loaded.key == k.key);
#ifdef _WIN32
    // DPAPI: the key is not in the file as text.
    {
        std::ifstream in(file, std::ios::binary);
        const std::string raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        CHECK(!contains(raw, kKey));
    }
    CHECK(keyFileEncrypted());
#else
    CHECK(!keyFileEncrypted());
    struct stat st {};
    CHECK(::stat(file.c_str(), &st) == 0);
    CHECK((st.st_mode & 0777) == 0600);
    CHECK(::stat(file.parent_path().c_str(), &st) == 0);
    CHECK((st.st_mode & 0777) == 0700);
    // Replaced in one step, still 0600 whatever the umask.
    const mode_t old = ::umask(0);
    CHECK(saveKey(file, {"https://other.example", kKey}, &error));
    ::umask(old);
    CHECK(::stat(file.c_str(), &st) == 0 && (st.st_mode & 0777) == 0600);
    CHECK(loadKey(file, loaded, &error) == KeyLoad::Ok && loaded.server == "https://other.example");
    CHECK(!fs::exists(fs::path(file).concat(".tmp")));
#endif
    // A damaged file: unreadable, never half a key.
    {
        std::ofstream out(file, std::ios::binary | std::ios::trunc);
        out << "pas une clé";
    }
    CHECK(loadKey(file, loaded, &error) == KeyLoad::Unreadable);
    bool existed = false;
    CHECK(forgetKey(file, &existed, &error) && existed);
    CHECK(!fs::exists(file));
    CHECK(forgetKey(file, &existed, &error) && !existed);
    fs::remove_all(dir);
}

TEST_CASE("cosmic-assets: les sorties") {
    // Numbers, sizes, dates, rights.
    CHECK(numberText(Lang::Fr, 1234567) == "1 234 567");
    CHECK(numberText(Lang::En, 1234567) == "1,234,567");
    CHECK(numberText(Lang::En, 12) == "12");
    CHECK(bytesText(Lang::Fr, 812) == "812 o");
    CHECK(bytesText(Lang::Fr, 12595) == "12,3 Ko");
    CHECK(bytesText(Lang::En, 12595) == "12.3 KB");
    CHECK(bytesText(Lang::En, 2048) == "2 KB");
    CHECK(bytesText(Lang::Fr, 2 * 1024 * 1024 + 600 * 1024) == "2,6 Mo");
    CHECK(dayOf(Lang::Fr, "2027-03-13T07:00:00.000Z") == "13/03/2027");
    CHECK(dayOf(Lang::En, "2027-03-13T07:00:00.000Z") == "2027-03-13");
    CHECK(dayOf(Lang::Fr, "?") == "?");
    CHECK(momentOf(Lang::Fr, "2027-03-13T07:05:09.000Z") == "13/03/2027 07:05 UTC");
    CHECK(typeText(Lang::Fr, "sound") == "Son" && typeText(Lang::En, "sound") == "Sound" && typeText(Lang::Fr, "zzz") == "Autre");
    CHECK(statusText(Lang::Fr, "published") == "En ligne" && statusText(Lang::En, "proposed") == "Pending");
    CHECK(codePoints("été") == 3);
    CHECK(rightsText(Lang::Fr, Json::parse(R"(["comment","read"])")) == "Lire et télécharger les assets · Commenter (donner un avis)");
    CHECK(rightsText(Lang::En, Json::parse(R"(["publish"])")) == "Publish for every player");
    CHECK(rightsText(Lang::Fr, Json::array()) == "aucun");

    // What a key is: never the key itself.
    const Json me = Json::parse(R"({"key":{"id":"k1","name":"Claude — avis","last4":"3f2a","masked":"cpk_••••3f2a","rights":["read","comment"],
        "expires_at":"2027-03-13T07:00:00.000Z"},"player":{"id":"p1","username":"Alice"},"server":{"environment":"staging"}})");
    const std::string info = keyInfoText(Lang::Fr, me, "https://cosmic.example");
    CHECK(contains(info, "Clé « Claude — avis » (cpk_••••3f2a)"));
    CHECK(contains(info, "Droits : Lire et télécharger les assets · Commenter (donner un avis)"));
    CHECK(contains(info, "Expire le 13/03/2027"));
    CHECK(contains(info, "Compte : Alice"));
    CHECK(contains(info, "Serveur : https://cosmic.example (staging)"));
    CHECK(!contains(info, "cpk_A"));
    CHECK(contains(keyInfoText(Lang::En, me, "https://cosmic.example"), "Expires on 2027-03-13"));

    // The checks of an import: in English through the game's dictionary, « i » for the ones that only inform.
    Dictionary dict;
    dict.strings = Json::parse(R"({"Taille : {0} × {1} pixels, comme l'original.": "Size: {0} × {1} pixels, as the original.",
        "Personnages": "Characters", "Données invalides.": "Invalid data."})");
    const Json checks = Json::parse(R"([
        {"id":"size","ok":true,"text":"Taille : 64 × 48 pixels, comme l'original.","template":"Taille : {0} × {1} pixels, comme l'original.","args":[64,48]},
        {"id":"unlocked","ok":true,"text":"Ce fichier peut être remplacé.","template":"Ce fichier peut être remplacé.","args":[]},
        {"id":"pixels","ok":false,"text":"Pixels illisibles.","template":"Pixels illisibles.","args":[]}])");
    const std::string fr = checksText(Lang::Fr, checks, dict);
    CHECK(contains(fr, "  [ok] Taille : 64 × 48 pixels, comme l'original.\n"));
    CHECK(contains(fr, "  [i] Ce fichier peut être remplacé.\n"));
    CHECK(contains(fr, "  [x] Pixels illisibles.\n"));
    const std::string en = checksText(Lang::En, checks, dict);
    CHECK(contains(en, "  [ok] Size: 64 × 48 pixels, as the original.\n"));
    CHECK(contains(en, "  [x] Pixels illisibles.\n"));  // no English: the server's French
    CHECK(dict.translate(Lang::Fr, "Personnages") == "Personnages" && dict.translate(Lang::En, "Personnages") == "Characters");

    // The folders: by the names the site shows, folded, in English, or by id.
    const Json m = manifest();
    CHECK(findFolder(m, "") == std::optional<std::string>(""));
    CHECK(findFolder(m, " / ") == std::optional<std::string>(""));
    CHECK(findFolder(m, "Personnages/Nova") == std::optional<std::string>("characters/nova"));
    CHECK(findFolder(m, "/personnages/nova/") == std::optional<std::string>("characters/nova"));
    CHECK(findFolder(m, "elements") == std::optional<std::string>("elements"));
    CHECK(findFolder(m, "ÉLÉMENTS") == std::optional<std::string>("elements"));
    CHECK(findFolder(m, "characters/nova") == std::optional<std::string>("characters/nova"));
    CHECK(!findFolder(m, "Characters/Nova/x"));
    CHECK(findFolder(m, "Characters/Nova", &dict) == std::optional<std::string>("characters/nova"));
    CHECK(!findFolder(m, "Personnages/Kraken"));
    CHECK(folderPath(m, "characters/nova") == "Personnages/Nova");

    const Json changes = Json::parse(R"({"changes":[{"path":"sprites/player/nova.png","published":{"revision":3},"proposals":[{"id":9},{"id":10}]},
        {"path":"sprites/kraken.png","published":null,"proposals":[{"id":4}]}]})");
    const std::string root = listingText(Lang::Fr, m, "", changes);
    CHECK(contains(root, "Paquet d'assets du jeu 2.150.0 : 4 assets."));
    CHECK(contains(root, "Racine du paquet d'assets"));
    CHECK(contains(root, "  Personnages/  (3 assets, 4,9 Ko)"));
    CHECK(contains(root, "  Éléments/  (1 asset, 1,9 Mo)"));
    CHECK(root.find("Personnages/") < root.find("Éléments/"));  // the manifest's order
    const std::string nova = listingText(Lang::Fr, m, "characters/nova", changes);
    CHECK(contains(nova, "Personnages/Nova  (characters/nova)"));
    CHECK(contains(nova, "  sprites/player/nova.png  Image · 64×48 · 2,9 Ko · révision 3 en ligne · 2 propositions en attente"));
    // 2.151: a published revision at ×2 or ×4 of the original says so.
    const Json hires = Json::parse(R"({"changes":[{"path":"sprites/player/nova.png","published":{"revision":4,"scale":2},"proposals":[]}]})");
    CHECK(contains(listingText(Lang::Fr, m, "characters/nova", hires), "  sprites/player/nova.png  Image · 64×48 · 2,9 Ko · révision 4 en ligne (×2)\n"));
    CHECK(contains(listingText(Lang::En, m, "characters/nova", hires, &dict), "revision 4 live (×2)"));
    CHECK(contains(nova, "  animations/nova.json  Animation · 1\u202f000 o"));
    const std::string top = listingText(Lang::En, m, "characters", changes, &dict);
    CHECK(contains(top, "Characters  (characters)"));
    CHECK(contains(top, "  Characters/Nova/  (2 assets, 3.9 KB)"));
    CHECK(contains(top, "  sprites/kraken.png  Image · 16×16 · 1,000 B · 1 pending proposal · cannot be replaced"));
    CHECK(contains(listingText(Lang::Fr, Json::parse(R"({"pack":{},"folders":[],"assets":[]})"), "", Json::object()), "Ce dossier est vide."));

    // A history: the id of a revision, the one published.
    const Json history = Json::parse(R"({"live_revision":2,"revisions":[{"id":null,"revision":0,"status":"original"},
        {"id":17,"revision":1,"status":"retired"},{"id":21,"revision":2,"status":"published"}]})");
    CHECK(revisionIdOf(history, 2) == std::optional<long long>(21));
    CHECK(!revisionIdOf(history, 0));
    CHECK(!revisionIdOf(history, 5));
    CHECK(liveRevisionOf(history) == 2 && liveRevisionOf(Json::object()) == 0);

    // The « Avis »: newest first as the server gives them, the revision, the key, the screenshots, the replies.
    const Json avis = Json::parse(R"({"path":"sprites/player/nova.png","total":2,"comments":[
        {"id":7,"text":"Les bords\nsont flous.","created_at":"2027-03-13T07:05:00.000Z","author":{"username":"Alice"},"automatic":true,
         "key":{"name":"Claude"},"revision":{"id":21,"revision":2},"images":[{"id":1},{"id":2}],
         "replies":[{"id":8,"text":"Corrigé.","created_at":"2027-03-13T09:00:00.000Z","author":{"username":"Bob"},"key":null,"revision":null,"images":[]}]}]})");
    const std::string list = commentsText(Lang::Fr, avis, dict);
    CHECK(contains(list, "Avis sous sprites/player/nova.png : 2"));
    CHECK(contains(list, "  n° 7 · 13/03/2027 07:05 UTC · Alice · sur la révision 2 · via la clé « Claude » (automatique) · 2 captures\n"));
    CHECK(contains(list, "    Les bords\n    sont flous.\n"));
    CHECK(contains(list, "      réponse n° 8 · 13/03/2027 09:00 UTC · Bob\n"));
    CHECK(commentsText(Lang::En, Json::parse(R"({"path":"a.png","comments":[]})"), dict) == "No comment under a.png.\n");

    // A server's refusal: its message through the dictionary, the fields of a validation error, the exit code.
    const Json error = Json::parse(R"({"code":"VALIDATION_ERROR","message":"Données invalides.","details":[{"field":"text","message":"entre 1 et 4000 caractères attendus"}]})");
    CHECK(serverErrorText(Lang::Fr, error, 400, dict) == "Refusé par le serveur (HTTP 400, VALIDATION_ERROR) : Données invalides.\n  · text : entre 1 et 4000 caractères attendus");
    CHECK(serverErrorText(Lang::En, error, 400, dict) == "Refused by the server (HTTP 400, VALIDATION_ERROR): Invalid data.\n  · text: entre 1 et 4000 caractères attendus");
    CHECK(exitOfStatus(401, "API_KEY_INVALID") == kAuth);
    CHECK(exitOfStatus(403, "API_KEY_RIGHT_MISSING") == kAuth);
    CHECK(exitOfStatus(403, "API_KEY_OWNER_NOT_ADMIN") == kAuth);
    CHECK(exitOfStatus(404, "ASSET_NOT_FOUND") == kRefused);
    CHECK(exitOfStatus(422, "ASSET_CHECKS_FAILED") == kRefused);
    CHECK(exitOfStatus(429, "RATE_LIMITED") == kRefused);
    CHECK(exitOfStatus(503, "ASSET_PACK_UNAVAILABLE") == kNetwork);
}
