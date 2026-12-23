// The asset catalogue written out as JSON (game/content/AssetCatalogJson.h, `--asset-catalog`, read by
// tools/assets/pack_assets.py): valid JSON, the same bytes for the same catalogue, the folders in the order of the
// tree (a folder before its children), every asset in a folder that exists, the counts and weights consistent with the
// assets, every field of an entry written (a small catalogue made here, then the game's own).

#include <chrono>
#include "CosmicVersion.h"
#include <cstdio>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <string>

#include "engine/core/Json.h"
#include "engine/core/Paths.h"
#include "game/content/AssetCatalog.h"
#include "game/content/AssetCatalogJson.h"
#include "game/content/ContentDatabase.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {

fs::path freshDir(const char* name) {
    const fs::path dir = fs::temp_directory_path() / (std::string(name) + "_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    return dir;
}

void writeFile(const fs::path& file, const std::string& bytes) {
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    std::ofstream f(file, std::ios::binary);
    f.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

std::string be32(uint32_t v) { return {char(v >> 24), char((v >> 16) & 0xFF), char((v >> 8) & 0xFF), char(v & 0xFF)}; }
std::string le32(uint32_t v) { return {char(v & 0xFF), char((v >> 8) & 0xFF), char((v >> 16) & 0xFF), char(v >> 24)}; }
std::string le16(uint16_t v) { return {char(v & 0xFF), char(v >> 8)}; }

/// The start of a PNG: what readPngSize reads (signature, IHDR's size).
std::string pngHead(uint32_t w, uint32_t h) {
    std::string s = "\x89PNG\r\n\x1A\n";
    s += be32(13) + "IHDR" + be32(w) + be32(h) + std::string("\x08\x06\x00\x00\x00", 5) + be32(0);
    return s;
}

/// A WAV of `ms` milliseconds of silence (16-bit mono, 8 kHz).
std::string wav(int ms) {
    const uint32_t rate = 8000, bytes = rate * 2u * static_cast<uint32_t>(ms) / 1000u;
    std::string s = "RIFF" + le32(36 + bytes) + "WAVE";
    s += "fmt " + le32(16) + le16(1) + le16(1) + le32(rate) + le32(rate * 2) + le16(2) + le16(16);
    s += "data" + le32(bytes) + std::string(bytes, '\0');
    return s;
}

std::string dump(const AssetCatalog& cat, const std::string& version) {
    std::ostringstream out;
    CHECK(writeAssetCatalogJson(cat, out, version));
    return out.str();
}

/// What every catalogue written must satisfy (the pack tool relies on it).
void checkStructure(const Json& j) {
    CHECK(j.is_object());
    CHECK(jstr(j, "format") == "cosmic.asset_catalog");
    CHECK(jget<int>(j, "formatVersion", 0) == 1);
    CHECK(!jstr(j, "gameVersion").empty());
    const Json& folders = j.at("folders");
    const Json& assets = j.at("assets");
    CHECK(folders.is_array() && !folders.empty());
    CHECK(assets.is_array());
    CHECK(jget<size_t>(j, "assetCount", 0) == assets.size());

    // Folders: unique keys, the root first (parent null), every other one after its parent, one level deeper.
    std::map<std::string, size_t> folderAt;
    std::map<std::string, std::vector<std::string>> children;
    for (size_t i = 0; i < folders.size(); ++i) {
        const Json& f = folders[i];
        const std::string key = jstr(f, "key");
        CHECK(folderAt.emplace(key, i).second);
        if (i == 0) {
            CHECK(f.at("parent").is_null());
            CHECK(jget<int>(f, "depth", -1) == 0);
            continue;
        }
        CHECK(f.at("parent").is_string());
        const std::string parent = f.at("parent").get<std::string>();
        auto p = folderAt.find(parent);
        CHECK(p != folderAt.end());  // its parent came before it
        CHECK(jget<int>(f, "depth", -1) == jget<int>(folders[p->second], "depth", -1) + 1);
        CHECK(jget<int>(f, "order", -1) == static_cast<int>(children[parent].size()));  // its rank among its siblings
        children[parent].push_back(key);
        CHECK(!jstr(f, "name").empty());
    }
    // The tree order (depth first): each folder's parent is on the path from the root to the folder before it, so a
    // folder's descendants come right after it, together.
    std::vector<std::string> path = {jstr(folders[0], "key")};
    for (size_t i = 1; i < folders.size(); ++i) {
        const std::string parent = folders[i].at("parent").get<std::string>();
        while (!path.empty() && path.back() != parent) path.pop_back();
        CHECK(!path.empty());
        path.push_back(jstr(folders[i], "key"));
    }

    // Assets: unique paths, a known type, a folder that exists; the folders' counts and weights add up.
    static const std::set<std::string> kTypes = {"image", "animation", "sound", "music", "font", "data"};
    std::set<std::string> paths;
    std::map<std::string, int> own;
    std::map<std::string, uint64_t> ownBytes;
    int unused = 0;
    uint64_t total = 0;
    for (const Json& a : assets) {
        CHECK(paths.insert(jstr(a, "path")).second);
        CHECK(kTypes.count(jstr(a, "type")) == 1);
        const std::string folder = jstr(a, "folder");
        CHECK(folderAt.count(folder) == 1);
        ++own[folder];
        const uint64_t bytes = jget<uint64_t>(a, "bytes", 0);
        ownBytes[folder] += bytes;
        total += bytes;
        CHECK(a.at("unused").is_boolean());
        unused += a.at("unused").get<bool>() ? 1 : 0;
        // 2.149: « locked » always written: null, or why the management site may never replace the file.
        CHECK(a.at("locked").is_null() || a.at("locked").is_string());
        CHECK((jstr(a, "path") == "online/earth_countries.png") == (a.at("locked").is_string() && a.at("locked").get<std::string>() == "data"));
        // Every field of an entry is there, with its kind.
        for (const char* k : {"path", "name", "type", "folder", "sheet"}) CHECK(a.at(k).is_string());
        for (const char* k : {"bytes", "width", "height", "frames", "durationMs", "sampleRate", "channels"}) CHECK(a.at(k).is_number_integer());
        int frames = 0;
        for (const Json& c : a.at("clips")) {
            CHECK(c.at("name").is_string() && c.at("frames").is_number_integer() && c.at("seconds").is_number() && c.at("loop").is_boolean());
            frames += c.at("frames").get<int>();
        }
        CHECK(frames == jget<int>(a, "frames", -1));
        for (const Json& u : a.at("uses")) {
            CHECK(!jstr(u, "kind").empty() && !jstr(u, "kindId").empty());
            CHECK(u.at("name").is_string() && u.at("id").is_string() && u.at("literal").is_boolean());
            CHECK(jget<int>(u, "count", 0) >= 1);
        }
    }
    CHECK(jget<int>(j, "unusedCount", -1) == unused);
    CHECK(jget<uint64_t>(j, "totalBytes", 0) == total);
    // A folder's count and weight: its own assets and its subfolders'.
    std::function<std::pair<int, uint64_t>(const std::string&)> sum = [&](const std::string& key) {
        std::pair<int, uint64_t> s{own[key], ownBytes[key]};
        for (const std::string& c : children[key]) {
            const auto cs = sum(c);
            s.first += cs.first;
            s.second += cs.second;
        }
        return s;
    };
    for (const Json& f : folders) {
        const auto s = sum(jstr(f, "key"));
        CHECK(jget<int>(f, "own", -1) == own[jstr(f, "key")]);
        CHECK(jget<int>(f, "count", -1) == s.first);
        CHECK(jget<uint64_t>(f, "bytes", 0) == s.second);
    }
    CHECK(jget<int>(folders[0], "count", -1) == static_cast<int>(assets.size()));
    // In the order of the tree: the assets of a folder (and of its subfolders) one after the other.
    std::map<std::string, size_t> lastSeen;
    std::string prevFolder;
    for (size_t i = 0; i < assets.size(); ++i) {
        const std::string f = jstr(assets[i], "folder");
        if (f != prevFolder) CHECK(lastSeen.count(f) == 0);  // never back to a folder left
        lastSeen[f] = i;
        prevFolder = f;
    }
}

const Json* entry(const Json& j, const std::string& path) {
    for (const Json& a : j.at("assets"))
        if (jstr(a, "path") == path) return &a;
    return nullptr;
}

}  // namespace

TEST_CASE("asset catalogue JSON: a small catalogue, every field written, the same bytes twice") {
    const fs::path root = freshDir("cosmic_catalog_json");
    const fs::path assets = root / "assets", data = root / "data";
    fs::create_directories(data);
    writeFile(assets / "sprites/enemies/blob.png", pngHead(64, 32));
    writeFile(assets / "animations/blob.json",
              R"({"texture": "sprites/enemies/blob.png", "frameWidth": 16, "frameHeight": 16, "pivot": [8, 16],
                  "clips": {"idle": {"row": 0, "count": 4, "fps": 8}, "hurt": {"row": 1, "count": 2, "fps": 10, "loop": false}}})");
    writeFile(assets / "sounds/ui_click.wav", wav(250));
    writeFile(assets / "music/theme.ogg", "not an ogg");
    writeFile(assets / "fonts/Test.ttf", std::string(100, '\x01'));
    writeFile(assets / "fonts/OFL-Test.txt", "SIL Open Font License");
    writeFile(assets / "stories/horloger_1.png", pngHead(320, 180));
    writeFile(assets / Paths::fromUtf8("ui/écaille d'or.png"), pngHead(24, 24));

    ContentDatabase content;  // nothing loaded: no user but the animation describing its sheet
    const AssetCatalog cat = AssetCatalog::build(assets, data, content);
    CHECK(cat.assets().size() == 8);
    const std::string text = dump(cat, "9.8.7");
    CHECK(text == dump(cat, "9.8.7"));  // the same catalogue, the same bytes
    const Json j = Json::parse(text);
    checkStructure(j);
    CHECK(jstr(j, "gameVersion") == "9.8.7");

    const Json* anim = entry(j, "animations/blob.json");
    CHECK(anim);
    CHECK(jstr(*anim, "type") == "animation");
    CHECK(jstr(*anim, "sheet") == "sprites/enemies/blob.png");
    CHECK(jget<int>(*anim, "width", 0) == 16 && jget<int>(*anim, "height", 0) == 16);
    CHECK(jget<int>(*anim, "frames", 0) == 6);
    CHECK(anim->at("clips").size() == 2);
    CHECK(jstr(anim->at("clips")[0], "name") == "idle");  // in the sheet's order (row, then start)
    CHECK(jget<double>(anim->at("clips")[0], "seconds", 0.0) == 0.5);
    CHECK(anim->at("clips")[1].at("loop").get<bool>() == false);
    const Json* sheet = entry(j, "sprites/enemies/blob.png");
    CHECK(sheet);
    CHECK(jstr(*sheet, "type") == "image");
    CHECK(jget<int>(*sheet, "width", 0) == 64 && jget<int>(*sheet, "height", 0) == 32);
    CHECK(jstr(*sheet, "folder") == jstr(*anim, "folder"));  // an animation goes with its sheet
    // The sheet is described by its animation: that use written, the sheet still unused by the game.
    CHECK(sheet->at("uses").size() == 1);
    CHECK(jstr(sheet->at("uses")[0], "kindId") == "descriptor");
    CHECK(jstr(sheet->at("uses")[0], "kind") == "Décrit par");
    CHECK(jstr(sheet->at("uses")[0], "name") == "animations/blob.json");
    CHECK(sheet->at("unused").get<bool>());
    const Json* sound = entry(j, "sounds/ui_click.wav");
    CHECK(sound);
    CHECK(jstr(*sound, "type") == "sound");
    CHECK(jget<int64_t>(*sound, "durationMs", 0) == 250);
    CHECK(jget<int>(*sound, "sampleRate", 0) == 8000 && jget<int>(*sound, "channels", 0) == 1);
    CHECK(jstr(*sound, "folder") == "sounds/interface");
    CHECK(jstr(*entry(j, "music/theme.ogg"), "type") == "music");
    CHECK(jget<int64_t>(*entry(j, "music/theme.ogg"), "durationMs", -1) == 0);  // unknown
    CHECK(jstr(*entry(j, "fonts/Test.ttf"), "type") == "font");
    CHECK(jstr(*entry(j, "fonts/OFL-Test.txt"), "type") == "data");
    // Accents and quotes written as they are (UTF-8), read back the same.
    const Json* accent = entry(j, "ui/écaille d'or.png");
    CHECK(accent);
    CHECK(jstr(*accent, "name") == "écaille d'or.png");
    CHECK(jget<uint64_t>(*accent, "bytes", 0) == pngHead(24, 24).size());
    std::error_code ec;
    fs::remove_all(root, ec);
}

TEST_CASE("asset catalogue JSON: the game's catalogue, consistent and complete") {
    ContentDatabase content;
    content.reload();
    const AssetCatalog cat = AssetCatalog::build(Paths::assetsDir(), Paths::dataDir(), content);
    CHECK(cat.assets().size() > 100);
    const Json j = Json::parse(dump(cat, COSMIC_VERSION_STRING));
    checkStructure(j);
    CHECK(jstr(j, "gameVersion") == COSMIC_VERSION_STRING);
    CHECK(j.at("folders").size() == cat.folders().size());
    // Every file it names is installed, with that size.
    for (const Json& a : j.at("assets")) {
        const fs::path file = Paths::assetsDir() / Paths::fromUtf8(jstr(a, "path"));
        std::error_code ec;
        CHECK(fs::file_size(file, ec) == jget<uint64_t>(a, "bytes", 0));
        CHECK(!ec);
    }
    // Something of each kind the site shows: an animation with its sheet and clips, a used asset with its users.
    bool animation = false, used = false;
    for (const Json& a : j.at("assets")) {
        animation = animation || (jstr(a, "type") == "animation" && !jstr(a, "sheet").empty() && !a.at("clips").empty());
        used = used || (!a.at("unused").get<bool>() && !a.at("uses").empty());
    }
    CHECK(animation && used);
}
