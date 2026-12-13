// 2.149 (docs/ASSET_OVERRIDES.md): the textures replaced from the management site.
//  * The server's list read (only what the game can take: a safe PNG path, never a locked file), compared with what this
//    computer holds (only real differences: new, changed, back to the original, a trial added or ended).
//  * The store: its index written through a temporary file then renamed, read back, the files no longer named removed.
//  * The checks: a file refused when its SHA-256 or its size is not the one announced, when the installed original is not
//    the one it was made for (baseSha256) — the originals' SHA-256 kept by size and date, computed again only when they
//    change.
//  * ResourceManager: the replacement drawn before the installed file, in place (the texture every holder has gets the new
//    pixels), and back to the original.
//  * The « moment sûr »: the whitelist of the menus.
//  * The modal measured at 1280 x 720 and 1920 x 1080 in French and in English: nothing overlaps, every text in its room.
//  * The service against a fake server: an update downloaded, checked, copied and drawn, « Continuer » by the keyboard;
//    If-None-Match (304: nothing); a return to the original; a failure (« Réessayer », « Jouer avec l'ancienne version »);
//    a file refused; what is held applied at start without the server, a damaged file set aside.

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <miniz.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <fstream>
#include <iostream>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Json.h"
#include "engine/core/Paths.h"
#include "engine/core/Scene.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/content/AssetOverrides.h"
#include "game/online/AssetOverrideSync.h"
#include "game/online/HttpTransport.h"
#include "game/online/OnlineService.h"
#include "tests/TestFramework.h"
#include "ui/screens/AssetUpdateScene.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;
using assetovr::Change;
using assetovr::Entry;

namespace {

fs::path freshDir(const std::string& tag) {
    static int n = 0;
    const fs::path d = fs::temp_directory_path() /
                       ("cosmic_asset_ovr_" + tag + "_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "_" + std::to_string(++n));
    fs::create_directories(d);
    return d;
}

/// A PNG of w x h filled with `c`.
void writePng(const fs::path& file, int w, int h, Color c) {
    SDL_Surface* s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
    SDL_FillSurfaceRect(s, nullptr, SDL_MapSurfaceRGBA(s, c.r, c.g, c.b, c.a));
    fs::create_directories(file.parent_path());
    IMG_SavePNG(s, Paths::toUtf8(file).c_str());
    SDL_DestroySurface(s);
}

/// The colour of the pattern below at (x, y): every pixel different along both axes (a pass of the interlacing put in
/// the wrong place shows).
Color patternAt(int x, int y) { return Color{static_cast<uint8_t>(x * 3), static_cast<uint8_t>(y * 15), static_cast<uint8_t>(200 - x), 255}; }

/// A PNG the site accepts (stb_image reads it) but IMG_SavePNG never writes: RGBA of 16 bits per channel, Adam7 interlaced,
/// filled with patternAt.
void writeDeepPng(const fs::path& file, int w, int h) {
    auto be32 = [](std::string& o, uint32_t v) {
        for (int i = 3; i >= 0; --i) o.push_back(static_cast<char>((v >> (8 * i)) & 0xFF));
    };
    auto chunk = [&](std::string& o, const char* type, const std::string& data) {
        be32(o, static_cast<uint32_t>(data.size()));
        const std::string body = std::string(type, 4) + data;
        o += body;
        be32(o, static_cast<uint32_t>(mz_crc32(MZ_CRC32_INIT, reinterpret_cast<const unsigned char*>(body.data()), body.size())));
    };
    std::string ihdr;
    be32(ihdr, static_cast<uint32_t>(w));
    be32(ihdr, static_cast<uint32_t>(h));
    ihdr += std::string{static_cast<char>(16), static_cast<char>(6), 0, 0, static_cast<char>(1)};  // 16 bits, RGBA, Adam7
    // The seven passes, each a small image of its own (filter 0 on each line).
    const int pass[7][4] = {{0, 0, 8, 8}, {4, 0, 8, 8}, {0, 4, 4, 8}, {2, 0, 4, 4}, {0, 2, 2, 4}, {1, 0, 2, 2}, {0, 1, 1, 2}};
    std::string raw;
    for (const auto& p : pass) {
        const int pw = w > p[0] ? (w - p[0] + p[2] - 1) / p[2] : 0, ph = h > p[1] ? (h - p[1] + p[3] - 1) / p[3] : 0;
        if (pw == 0 || ph == 0) continue;
        for (int j = 0; j < ph; ++j) {
            raw.push_back(0);
            for (int i = 0; i < pw; ++i) {
                const Color c = patternAt(p[0] + i * p[2], p[1] + j * p[3]);
                for (uint8_t v : {c.r, c.g, c.b, c.a}) {
                    raw.push_back(static_cast<char>(v));  // v × 257: the high byte and the low byte are v
                    raw.push_back(static_cast<char>(v));
                }
            }
        }
    }
    mz_ulong packedSize = mz_compressBound(static_cast<mz_ulong>(raw.size()));
    std::string packed(packedSize, '\0');
    CHECK(mz_compress(reinterpret_cast<unsigned char*>(packed.data()), &packedSize, reinterpret_cast<const unsigned char*>(raw.data()),
                      static_cast<mz_ulong>(raw.size())) == MZ_OK);
    packed.resize(packedSize);
    std::string png("\x89PNG\r\n\x1a\n", 8);
    chunk(png, "IHDR", ihdr);
    chunk(png, "IDAT", packed);
    chunk(png, "IEND", "");
    fs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << png;
}

std::string readAll(const fs::path& f) {
    std::ifstream in(f, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

assetovr::FileFacts factsOf(const fs::path& f) {
    auto x = assetovr::readFacts(f);
    CHECK(x.has_value());
    return *x;
}

Entry entryFor(const std::string& path, const fs::path& file, const fs::path& original, int revision = 1, bool trial = false) {
    const auto f = factsOf(file), o = factsOf(original);
    Entry e;
    e.path = path;
    e.revision = revision;
    e.sha256 = f.sha256;
    e.baseSha256 = o.sha256;
    e.bytes = f.bytes;
    e.width = f.width;
    e.height = f.height;
    e.trial = trial;
    e.date = "2026-12-01T10:00:00Z";
    e.by = "Lea";
    return e;
}

Json serverJson(const Entry& e) {
    return Json{{"path", e.path},    {"revision", e.revision}, {"sha256", e.sha256}, {"bytes", e.bytes},     {"width", e.width},
                {"height", e.height}, {"baseSha256", e.baseSha256}, {"trial", e.trial}, {"publishedAt", e.date}, {"by", e.by}};
}

bool inside(const Rect& outer, const Rect& in) { return in.w <= 0.0f || outer.expanded(0.5f).containsRect(in); }
bool apart(const Rect& a, const Rect& b) {
    if (a.w <= 0.0f || b.w <= 0.0f || a.h <= 0.0f || b.h <= 0.0f) return true;
    return !a.expanded(-0.25f).intersects(b.expanded(-0.25f));
}
bool allApart(const std::vector<Rect>& rs) {
    for (size_t i = 0; i < rs.size(); ++i)
        for (size_t k = i + 1; k < rs.size(); ++k)
            if (!apart(rs[i], rs[k])) {
                std::cout << "       overlap " << i << " / " << k << "\n";
                return false;
            }
    return true;
}

/// The colour drawn by `t` at the centre of a target of its size.
Color centreOf(Renderer& r, const Texture& t) {
    TexturePtr target = r.createTarget(t.width(), t.height(), false);
    r.setTarget(target);
    SDL_SetRenderDrawColor(r.sdl(), 0, 0, 0, 255);
    SDL_RenderClear(r.sdl());
    const SDL_FRect dst{0, 0, static_cast<float>(t.width()), static_cast<float>(t.height())};
    SDL_RenderTexture(r.sdl(), t.sdl(), nullptr, &dst);
    SDL_Surface* s = SDL_RenderReadPixels(r.sdl(), nullptr);
    r.setTarget(nullptr);
    Color c{0, 0, 0, 0};
    if (!s) return c;
    SDL_ReadSurfacePixel(s, t.width() / 2, t.height() / 2, &c.r, &c.g, &c.b, &c.a);
    SDL_DestroySurface(s);
    return c;
}

bool sameRgb(Color a, Color b) { return std::abs(a.r - b.r) <= 2 && std::abs(a.g - b.g) <= 2 && std::abs(a.b - b.b) <= 2; }

bool drain(ResourceManager& res) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (res.pumpPrefetch(3.0) > 0 && std::chrono::steady_clock::now() < end) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    return res.prefetchPending() == 0;
}

/// A screen that draws nothing and says it is a menu where the textures may be replaced (or not).
struct Menu final : Scene {
    explicit Menu(const char* name) : name_(name) {}
    void render(float) override {}
    const char* safeMomentName() const override { return name_; }
    const char* name_;
};

void key(SDL_Scancode sc, SDL_Keycode k) {
    SDL_Event down{};
    down.type = SDL_EVENT_KEY_DOWN;
    down.key.scancode = sc;
    down.key.key = k;
    down.key.down = true;
    SDL_PushEvent(&down);
    SDL_Event up = down;
    up.type = SDL_EVENT_KEY_UP;
    up.key.down = false;
    SDL_PushEvent(&up);
}

// ------------------------------------------------------------------ a fake server

/// GET /api/v1/assets/overrides (its ETag, 304 for If-None-Match) and /file?sha= (the bytes it was given, or an error).
class TextureServer final : public IHttpTransport {
public:
    HttpResponse perform(const HttpRequest& rq) override {
        const size_t api = rq.url.find("/api/");
        const std::string path = api == std::string::npos ? rq.url : rq.url.substr(api);
        std::lock_guard<std::mutex> lock(m);
        if (path == AssetOverrideSync::kListRoute) {
            ++lists;
            lastIfNoneMatch.clear();
            for (const auto& [k, v] : rq.headers)
                if (k == "If-None-Match") lastIfNoneMatch = v;
            if (!lastIfNoneMatch.empty() && lastIfNoneMatch == etag) {
                ++notModified;
                HttpResponse r;
                r.status = 304;
                return r;
            }
            HttpResponse r = reply(200, {{"ok", true}, {"data", {{"generation", generation}, {"overrides", overrides}}}, {"request_id", "t"}});
            r.headers["etag"] = etag;
            return r;
        }
        const std::string filePrefix = AssetOverrideSync::kFileRoute;
        if (path.rfind(filePrefix, 0) == 0) {
            ++files;
            const std::string sha = path.substr(filePrefix.size());
            if (fileStatus == 404)  // as the server answers for a file refused or withdrawn
                return reply(404, {{"ok", false}, {"error", {{"code", "OVERRIDE_NOT_FOUND"}, {"message", "absent"}}}, {"request_id", "t"}});
            if (fileStatus != 200) return reply(fileStatus, {{"ok", false}, {"error", {{"code", "INTERNAL"}, {"message", "panne"}}}, {"request_id", "t"}});
            auto it = bytes.find(sha);
            if (it == bytes.end()) return reply(404, {{"ok", false}, {"error", {{"code", "OVERRIDE_NOT_FOUND"}, {"message", "absent"}}}, {"request_id", "t"}});
            HttpResponse r;
            r.status = 200;
            if (it->second.size() > rq.maxResponseBytes) {
                r.status = 0;
                r.error = NetError::TooLarge;
                return r;
            }
            if (!rq.downloadTo.empty()) {
                DownloadFile out(rq.downloadTo);
                std::string err;
                if (!out.open(&err) || !out.write(it->second.data(), it->second.size()) || !out.commit(&err)) {
                    r.status = 0;
                    r.error = NetError::Disk;
                    return r;
                }
                r.file = rq.downloadTo;
                r.fileBytes = it->second.size();
            } else {
                r.body = it->second;
            }
            if (rq.received) rq.received->store(it->second.size());
            return r;
        }
        return reply(404, {{"ok", false}, {"error", {{"code", "NOT_FOUND"}, {"message", "NOT_FOUND"}}}, {"request_id", "t"}});
    }
    const char* name() const override { return "fake"; }

    void publish(int64_t gen, const std::vector<Entry>& list, const std::string& tag) {
        std::lock_guard<std::mutex> lock(m);
        generation = gen;
        overrides = Json::array();
        for (const Entry& e : list) overrides.push_back(serverJson(e));
        etag = tag;
    }
    void serve(const std::string& sha, const fs::path& file) {
        std::lock_guard<std::mutex> lock(m);
        bytes[sha] = readAll(file);
    }
    void failFiles(int status) {
        std::lock_guard<std::mutex> lock(m);
        fileStatus = status;
    }
    int listCount() {
        std::lock_guard<std::mutex> lock(m);
        return lists;
    }
    int notModifiedCount() {
        std::lock_guard<std::mutex> lock(m);
        return notModified;
    }
    std::string ifNoneMatch() {
        std::lock_guard<std::mutex> lock(m);
        return lastIfNoneMatch;
    }

private:
    static HttpResponse reply(int status, const Json& body) {
        HttpResponse r;
        r.status = status;
        r.body = body.dump();
        r.headers["content-type"] = "application/json";
        return r;
    }
    std::mutex m;
    int64_t generation = 0;
    Json overrides = Json::array();
    std::string etag;
    std::map<std::string, std::string> bytes;
    int fileStatus = 200;
    int lists = 0, files = 0, notModified = 0;
    std::string lastIfNoneMatch;
};

}  // namespace

TEST_CASE("asset overrides: the server's list read, only what the game can take") {
    CHECK(assetovr::lockedReason("online/earth_countries.png") == std::string("data"));
    CHECK(assetovr::lockedReason("sprites/player/nova.png") == nullptr);
    CHECK(assetovr::replaceable("sprites/player/nova.png"));
    for (const char* bad : {"", "online/earth_countries.png", "../x.png", "/abs/x.png", "sprites\\x.png", "sprites/x.json", "sprites/x.PNG",
                            "sprites/./x.png", "a//b.png", "sprites/x:y.png"})
        CHECK(!assetovr::replaceable(bad));

    const std::string A(64, 'a'), B(64, 'b'), C(64, 'c'), D(64, 'd');
    auto item = [](const std::string& path, const std::string& sha, const std::string& base, bool trial) {
        return Json{{"path", path}, {"revision", 3}, {"sha256", sha}, {"baseSha256", base}, {"bytes", 1234}, {"width", 256}, {"height", 64},
                    {"trial", trial}, {"publishedAt", "2026-12-01T10:00:00Z"}, {"by", "Lea"}};
    };
    Json list = Json::array();
    list.push_back(item("sprites/player/nova.png", A, B, false));
    Json byObject = item("ui/app_icon.png", std::string(64, 'C'), D, true);  // upper case digits: lowered
    byObject["by"] = {{"pseudo", "Max"}};
    list.push_back(byObject);
    list.push_back(item("online/earth_countries.png", A, B, false));  // locked
    list.push_back(item("../evil.png", A, B, false));
    list.push_back(item("sprites/x.json", A, B, false));
    list.push_back(item("sprites/a.png", "xyz", B, false));
    Json noWidth = item("sprites/b.png", A, B, false);
    noWidth["width"] = 0;
    list.push_back(noWidth);
    Json heavy = item("sprites/c.png", A, B, false);
    heavy["bytes"] = 70ll * 1024 * 1024;
    list.push_back(heavy);
    Json floaty = item("sprites/d.png", A, B, false);
    floaty["revision"] = 2.5;
    list.push_back(floaty);
    list.push_back(42);
    // The same path twice: a published one and an administrator's trial — the trial kept.
    list.push_back(item("textures/fx/dust.png", A, B, false));
    list.push_back(item("textures/fx/dust.png", C, B, true));
    // Twice published: ambiguous, dropped.
    list.push_back(item("textures/fx/smoke.png", A, B, false));
    list.push_back(item("textures/fx/smoke.png", C, B, false));

    const assetovr::ServerList L = assetovr::readServerList({{"generation", 7}, {"overrides", list}});
    CHECK(L.ok && L.generation == 7);
    CHECK(L.overrides.size() == 3);
    CHECK(L.skipped == 8 + 1 + 2);
    CHECK(L.overrides[0].path == "sprites/player/nova.png" && L.overrides[1].path == "textures/fx/dust.png" && L.overrides[2].path == "ui/app_icon.png");
    CHECK(L.overrides[0].sha256 == A && L.overrides[0].baseSha256 == B && L.overrides[0].revision == 3 && !L.overrides[0].trial);
    CHECK(L.overrides[0].width == 256 && L.overrides[0].height == 64 && L.overrides[0].bytes == 1234u && L.overrides[0].by == "Lea");
    CHECK(L.overrides[1].trial && L.overrides[1].sha256 == C);
    CHECK(L.overrides[2].sha256 == C && L.overrides[2].by == "Max" && L.overrides[2].trial);
    CHECK(!assetovr::readServerList(Json::array()).ok);
    CHECK(!assetovr::readServerList({{"overrides", Json::array()}}).ok);  // no generation
    CHECK(!assetovr::readServerList({{"generation", 1}, {"overrides", Json::object()}}).ok);
    const auto empty = assetovr::readServerList({{"generation", 0}, {"overrides", Json::array()}});
    CHECK(empty.ok && empty.overrides.empty() && empty.skipped == 0);
}

TEST_CASE("asset overrides: only real differences make an update") {
    auto e = [](const std::string& path, char sha, bool trial, int revision = 1) {
        Entry x;
        x.path = path;
        x.sha256 = std::string(64, sha);
        x.baseSha256 = std::string(64, 'f');
        x.trial = trial;
        x.revision = revision;
        x.width = x.height = 16;
        x.bytes = 100;
        return x;
    };
    const std::vector<Entry> held = {e("a.png", '1', false), e("b.png", '2', false), e("c.png", '3', true), e("d.png", '4', false),
                                     e("e.png", '5', true),  e("h.png", '9', false)};
    const std::vector<Entry> wanted = {e("a.png", '1', false, 7),  // renumbered only: nothing
                                       e("b.png", '6', false), e("d.png", '7', true), e("e.png", '8', false), e("f.png", 'a', false),
                                       e("g.png", 'b', true)};
    const std::vector<Change> d = assetovr::diff(held, wanted);
    CHECK(d.size() == 7);
    std::map<std::string, const Change*> by;
    for (const Change& c : d) by[c.path] = &c;
    CHECK(!by.count("a.png"));
    CHECK(by["b.png"]->kind == Change::Kind::Changed && by["b.png"]->needsFile() && by["b.png"]->previous->sha256 == std::string(64, '2'));
    CHECK(by["c.png"]->kind == Change::Kind::TrialRemoved && !by["c.png"]->needsFile());  // the trial ended: the original
    CHECK(by["d.png"]->kind == Change::Kind::TrialAdded && by["d.png"]->previous.has_value());  // a trial over a published one
    CHECK(by["e.png"]->kind == Change::Kind::TrialRemoved && by["e.png"]->needsFile());  // the trial ended: the published one
    CHECK(by["f.png"]->kind == Change::Kind::Added && !by["f.png"]->previous);
    CHECK(by["g.png"]->kind == Change::Kind::TrialAdded && !by["g.png"]->previous);
    CHECK(by["h.png"]->kind == Change::Kind::Removed && !by["h.png"]->needsFile());
    CHECK(std::is_sorted(d.begin(), d.end(), [](const Change& x, const Change& y) { return x.path < y.path; }));
    CHECK(assetovr::diff(held, held).empty());
    CHECK(assetovr::diff({}, {}).empty());
    CHECK(assetovr::isTrialChange(Change::Kind::TrialAdded) && assetovr::isTrialChange(Change::Kind::TrialRemoved));
    CHECK(!assetovr::isTrialChange(Change::Kind::Added) && !assetovr::isTrialChange(Change::Kind::Removed));
    CHECK(std::string(assetovr::kindLabel(Change::Kind::Removed)) == "Retour à l'original");
}

TEST_CASE("asset overrides: the store's index written atomically, read back, the files no longer named removed") {
    const fs::path root = freshDir("store");
    const assetovr::Store st(root / "asset_overrides");
    CHECK(st.load().entries.empty() && st.load().generation == -1);  // nothing yet
    assetovr::Index idx;
    idx.generation = 5;
    idx.etag = "\"g5\"";
    idx.etagFor = "";
    for (const char* p : {"sprites/player/nova.png", "ui/app_icon.png"}) {
        Entry e;
        e.path = p;
        e.revision = 2;
        e.sha256 = std::string(64, p[0] == 's' ? 'a' : 'b');
        e.baseSha256 = std::string(64, 'c');
        e.bytes = 4321;
        e.width = 32;
        e.height = 16;
        e.trial = p[0] == 'u';
        e.date = "2026-12-01T10:00:00Z";
        e.by = "Lea";
        e.file = assetovr::Store::fileName(e.path, e.sha256);
        idx.entries.push_back(e);
    }
    CHECK(assetovr::Store::fileName("sprites/player/nova.png", std::string(64, 'a')) ==
          assetovr::sha256Hex("sprites/player/nova.png").substr(0, 16) + "-" + std::string(64, 'a') + ".png");
    CHECK(st.save(idx));
    CHECK(fs::exists(st.indexFile()));
    {
        fs::path tmp = st.indexFile();
        tmp += ".tmp";
        CHECK(!fs::exists(tmp));  // written through a temporary file, renamed
    }
    const assetovr::Index back = st.load();
    CHECK(back.generation == 5 && back.etag == "\"g5\"" && back.etagFor.empty());
    CHECK(back.entries == idx.entries);
    const Json j = Json::parse(readAll(st.indexFile()));
    CHECK(jstr(j, "format") == "cosmic.asset_overrides" && jget<int>(j, "version", 0) == 1 && j.at("files").size() == 2);

    // A damaged index: nothing held (the installed files drawn). An entry with another file name, or a locked path: dropped.
    FileUtil::writeTextAtomic(st.indexFile(), "{ pas du JSON");
    CHECK(st.load().entries.empty());
    Json bad = assetovr::toJson(idx);
    bad["files"][0]["file"] = "../../evil.png";
    bad["files"][1]["path"] = "online/earth_countries.png";
    const assetovr::Index dropped = assetovr::indexFromJson(bad);
    CHECK(dropped.entries.empty());
    Json other = assetovr::toJson(idx);
    other["format"] = "autre";
    CHECK(assetovr::indexFromJson(other).entries.empty());

    // The files: those named kept, the others removed; incoming/ emptied only when asked.
    CHECK(st.save(idx));
    fs::create_directories(st.filesDir());
    fs::create_directories(st.incomingDir());
    for (const Entry& e : idx.entries) std::ofstream(st.fileOf(e)) << "x";
    std::ofstream(st.filesDir() / "ancien-0000.png") << "x";
    std::ofstream(st.incomingDir() / "encours.png.part") << "x";
    CHECK(st.collectGarbage(idx, false) == 1);
    CHECK(fs::exists(st.incomingDir() / "encours.png.part"));
    CHECK(st.collectGarbage(idx, true) == 1);
    CHECK(!fs::exists(st.incomingDir() / "encours.png.part"));
    for (const Entry& e : idx.entries) CHECK(fs::exists(st.fileOf(e)));
    CHECK(assetovr::displayFiles(st, idx.entries).at("ui/app_icon.png") == st.fileOf(idx.entries[1]));
    fs::remove_all(root);
}

TEST_CASE("asset overrides: a file refused when its SHA-256, its size or its original are not those announced") {
    const fs::path root = freshDir("checks");
    const fs::path assets = root / "assets";
    const std::string path = "sprites/test/hero.png";
    const fs::path original = assets / "sprites/test/hero.png";
    writePng(original, 16, 8, Color{220, 30, 30, 255});
    const fs::path blue = root / "blue.png", small = root / "small.png", text = root / "text.png";
    writePng(blue, 16, 8, Color{30, 60, 220, 255});
    writePng(small, 8, 8, Color{30, 60, 220, 255});
    std::ofstream(text) << "pas une image";
    const assetovr::Store st(root / "asset_overrides");
    assetovr::OriginalsCache oc(st.originalsFile());

    const auto orig = oc.facts(assets, path);
    CHECK(orig && orig->width == 16 && orig->height == 8 && oc.hashed() == 1);
    CHECK(oc.facts(assets, path)->sha256 == orig->sha256 && oc.hashed() == 1);  // kept by size and date: not read again
    CHECK(!oc.facts(assets, "sprites/test/absent.png"));
    CHECK(!oc.facts(assets, "online/earth_countries.png"));  // locked: never looked at

    const Entry e = entryFor(path, blue, original);
    const auto blueF = factsOf(blue), smallF = factsOf(small), textF = factsOf(text);
    CHECK(blueF.width == 16 && blueF.height == 8 && textF.width == 0);
    CHECK(assetovr::check(e, &blueF, &*orig).empty());
    CHECK(!assetovr::check(e, nullptr, &*orig).empty());
    Entry wrongSha = e;
    wrongSha.sha256 = std::string(64, 'a');
    CHECK(assetovr::check(wrongSha, &blueF, &*orig).find("SHA-256") != std::string::npos);
    Entry wrongBytes = e;
    wrongBytes.bytes += 1;
    CHECK(!assetovr::check(wrongBytes, &blueF, &*orig).empty());
    // A PNG of another size than announced; announced at another size than the original's.
    Entry smallE = entryFor(path, small, original);
    smallE.width = 16;
    CHECK(assetovr::check(smallE, &smallF, &*orig).find("8 × 8") != std::string::npos);
    smallE.width = 8;
    CHECK(assetovr::check(smallE, &smallF, &*orig).find("16 × 8") != std::string::npos);
    Entry textE = entryFor(path, text, original);
    CHECK(assetovr::check(textE, &textF, &*orig) == "Ce fichier n'est pas une image PNG.");
    Entry otherBase = e;
    otherBase.baseSha256 = std::string(64, 'b');
    CHECK(!assetovr::check(otherBase, &blueF, &*orig).empty());
    CHECK(!assetovr::check(e, &blueF, nullptr).empty());

    // applicable: only the entries made for the original installed here.
    Entry otherPath = otherBase;
    otherPath.path = "sprites/test/hero2.png";
    writePng(assets / "sprites/test/hero2.png", 16, 8, Color{1, 2, 3, 255});
    std::vector<std::string> skipped;
    const auto ok = assetovr::applicable({e, otherPath}, assets, oc, &skipped);
    CHECK(ok.size() == 1 && ok[0].path == path && ok[0].file == assetovr::Store::fileName(path, e.sha256));
    CHECK(skipped == std::vector<std::string>{"sprites/test/hero2.png"});

    // commit: the file checked then moved into files/, the index written; a bad one refused (the old version kept).
    assetovr::Index current;
    Entry incoming = e;
    fs::create_directories(st.incomingDir());
    fs::copy_file(blue, st.incomingOf(incoming));
    Change add;
    add.kind = Change::Kind::Added;
    add.path = path;
    add.entry = e;
    auto r = assetovr::commit(st, assets, current, {add}, 3, "\"g3\"", "", oc);
    CHECK(r.written && r.refused.empty() && r.error.empty());
    CHECK(r.index.entries.size() == 1 && r.index.entries[0].file == assetovr::Store::fileName(path, e.sha256));
    CHECK(r.index.generation == 3 && r.index.etag == "\"g3\"");
    CHECK(fs::exists(st.fileOf(r.index.entries[0])) && !fs::exists(st.incomingOf(incoming)));
    CHECK(st.load().entries == r.index.entries);
    // A file whose bytes are not the ones announced: refused, removed; the old version stays; no ETag kept.
    Entry liar = entryFor(path, small, original, 2);
    liar.sha256 = std::string(64, 'e');
    std::ofstream(st.incomingOf(liar), std::ios::binary) << readAll(small);
    Change change;
    change.kind = Change::Kind::Changed;
    change.path = path;
    change.entry = liar;
    change.previous = r.index.entries[0];
    const auto r2 = assetovr::commit(st, assets, r.index, {change}, 4, "\"g4\"", "", oc);
    CHECK(r2.written && r2.refused.size() == 1 && r2.refused[0].first == path);
    CHECK(r2.index.entries == r.index.entries && r2.index.etag.empty() && r2.index.generation == 4);
    CHECK(!fs::exists(st.incomingOf(liar)));
    // Back to the original: always applies.
    Change back;
    back.kind = Change::Kind::Removed;
    back.path = path;
    back.previous = r.index.entries[0];
    const auto r3 = assetovr::commit(st, assets, r2.index, {back}, 5, "\"g5\"", "", oc);
    CHECK(r3.written && r3.index.entries.empty() && st.load().entries.empty());

    // verify: the file held checked again (a file damaged on disk is set aside).
    fs::copy_file(blue, st.fileOf(r.index.entries[0]), fs::copy_options::overwrite_existing);
    auto v = assetovr::verify(st, assets, r.index.entries, oc);
    CHECK(v.valid.size() == 1 && v.refused.empty());
    std::ofstream(st.fileOf(r.index.entries[0]), std::ios::binary | std::ios::app) << "abîmé";
    v = assetovr::verify(st, assets, r.index.entries, oc);
    CHECK(v.valid.empty() && v.refused.size() == 1);

    // The originals' cache kept on disk: read back, nothing hashed again; an original changed (another version of the
    // game): read again, and the replacement made for the old one no longer fits.
    CHECK(oc.save());
    assetovr::OriginalsCache again(st.originalsFile());
    again.load();
    CHECK(again.facts(assets, path)->sha256 == orig->sha256 && again.hashed() == 0);
    writePng(original, 16, 8, Color{20, 200, 20, 255});
    fs::last_write_time(original, fs::last_write_time(original) + std::chrono::seconds(10));
    const auto changed = again.facts(assets, path);
    CHECK(again.hashed() == 1 && changed && changed->sha256 != orig->sha256);
    CHECK(!assetovr::check(e, &blueF, &*changed).empty());
    CHECK(assetovr::applicable({e}, assets, again).empty());
    fs::remove_all(root);
}

TEST_CASE("asset overrides: the « moment sûr » — only the menus of the list, nothing under way") {
    using assetovr::safeMoment;
    CHECK(safeMoment({"main_menu"}, false, false));
    CHECK(safeMoment({"main_menu", "settings"}, false, false));
    CHECK(safeMoment({"main_menu", "planet_map", "level_select"}, false, false));
    CHECK(safeMoment({"main_menu", "achievements"}, false, false));
    CHECK(safeMoment({"main_menu", "collection"}, false, false));
    CHECK(safeMoment({"main_menu", "notifications"}, false, false));
    CHECK(safeMoment({"main_menu", "admin"}, false, false));
    CHECK(safeMoment({"main_menu", "asset_update"}, false, false));
    CHECK(!safeMoment({}, false, false));
    CHECK(!safeMoment({"main_menu", ""}, false, false));          // a level, a raid, a replay, a film, the TAS, an editor…
    CHECK(!safeMoment({"", "settings"}, false, false));           // the settings opened from a level's pause
    CHECK(!safeMoment({"main_menu"}, true, false));               // a fade, a scene about to come
    CHECK(!safeMoment({"main_menu"}, false, true));               // a coop game kept for its rejoin window
    CHECK(!safeMoment({"main_menu", "statistics"}, false, false));
}

TEST_CASE("asset overrides: a replaced image drawn at once, every holder of its texture sees the new pixels") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 320;
    cfg.height = 180;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    ResourceManager& res = app.resources();
    res.clearCaches();
    const fs::path root = freshDir("mount");
    const std::string rel = "textures/fx/dust.png";
    const fs::path installed = *res.resolve(rel);
    const fs::path magenta = root / "dust_magenta.png";
    writePng(magenta, 80, 16, Color{255, 0, 255, 255});

    TexturePtr held = res.texture(rel);
    CHECK(held && held->width() == 80 && held->height() == 16);
    const Color before = centreOf(app.renderer(), *held);
    CHECK(!sameRgb(before, Color{255, 0, 255, 255}));
    AnimationSetPtr anim = res.animation("animations/arena_doors.json");
    CHECK(anim && anim->texturePath == "sprites/fx/arena_doors.png");
    const std::string sheetFile = anim->textureFile;

    // Replaced: the same texture, its new pixels (read from the replacement); the installed file still what resolve() says.
    const std::vector<std::string> changed = res.setDisplayOverrides({{rel, magenta}});
    CHECK(changed == std::vector<std::string>{rel});
    CHECK(res.resolveDisplay(rel) == magenta);
    CHECK(res.resolve(rel) == installed);
    CHECK(res.texture(rel) == held);
    CHECK(drain(res));
    CHECK(res.reloadsPending(changed) == 0);
    CHECK(sameRgb(centreOf(app.renderer(), *held), Color{255, 0, 255, 255}));
    CHECK(sameRgb(centreOf(app.renderer(), *res.texture(rel, false)), Color{255, 0, 255, 255}));  // smoothed too
    CHECK(res.setDisplayOverrides({{rel, magenta}}).empty());  // the same files: nothing to do

    // A PNG of 16 bits per channel, interlaced (the site takes them: stb_image reads them, as SDL_LoadPNG_IO does here):
    // its facts read, the checks passed, every pixel decoded in its place, drawn by the texture already held.
    const fs::path deep = root / "dust_deep.png";
    writeDeepPng(deep, 80, 16);
    {
        const auto facts = factsOf(deep);
        CHECK(facts.width == 80 && facts.height == 16);
        const Entry e = entryFor(rel, deep, installed);
        const auto original = factsOf(installed);
        CHECK(assetovr::check(e, &facts, &original).empty());
        SDL_Surface* s = IMG_Load(Paths::toUtf8(deep).c_str());
        CHECK(s && s->w == 80 && s->h == 16);
        int wrong = 0;
        for (int y = 0; s && y < 16; ++y)
            for (int x = 0; x < 80; ++x) {
                Color c{};
                SDL_ReadSurfacePixel(s, x, y, &c.r, &c.g, &c.b, &c.a);
                const Color want = patternAt(x, y);
                if (c.r != want.r || c.g != want.g || c.b != want.b || c.a != want.a) ++wrong;
            }
        CHECK(wrong == 0);
        if (s) SDL_DestroySurface(s);
    }
    CHECK(res.setDisplayOverrides({{rel, deep}}) == std::vector<std::string>{rel});
    CHECK(drain(res));
    CHECK(sameRgb(centreOf(app.renderer(), *held), patternAt(40, 8)));
    CHECK(res.setDisplayOverrides({{rel, magenta}}) == std::vector<std::string>{rel});
    CHECK(drain(res));
    CHECK(sameRgb(centreOf(app.renderer(), *held), Color{255, 0, 255, 255}));

    // A sheet replaced: the animations already made follow it.
    const fs::path sheet = root / "doors.png";
    const auto sheetFacts = factsOf(Paths::fromUtf8(sheetFile));
    CHECK(sheetFacts.width > 0 && sheetFacts.height > 0);
    writePng(sheet, sheetFacts.width, sheetFacts.height, Color{0, 255, 0, 255});
    CHECK(res.setDisplayOverrides({{rel, magenta}, {"sprites/fx/arena_doors.png", sheet}}) == std::vector<std::string>{"sprites/fx/arena_doors.png"});
    CHECK(anim->textureFile == Paths::toUtf8(sheet));
    CHECK(res.animation("animations/arena_doors.json")->textureFile == Paths::toUtf8(sheet));

    // Back to the installed files: the same texture again, its own pixels.
    const auto back = res.setDisplayOverrides({});
    CHECK(back.size() == 2);
    CHECK(res.resolveDisplay(rel) == installed);
    CHECK(res.texture(rel) == held);
    CHECK(drain(res));
    CHECK(sameRgb(centreOf(app.renderer(), *held), before));
    CHECK(anim->textureFile == sheetFile);
    app.shutdown();
    fs::remove_all(root);
}

TEST_CASE("asset overrides: the modal at 960×540, 1280×720 and 1920×1080 (FR / EN), nothing overlaps, every text in its room") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 1280;
    cfg.height = 720;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    {
        GameServices g(app);
        g.loadAll();
        app.pushScene(std::make_unique<Menu>("main_menu"));
        // The real menus say their name; the others none.
        CHECK(std::string(makeMainMenu(g)->safeMomentName()) == "main_menu");
        CHECK(std::string(makePlanetMap(g)->safeMomentName()) == "planet_map");
        CHECK(std::string(makeSettingsScene(g, false)->safeMomentName()) == "settings");
        CHECK(std::string(makeAchievements(g)->safeMomentName()) == "achievements");
        CHECK(std::string(makeCollection(g)->safeMomentName()) == "collection");
        CHECK(std::string(makeNotifications(g)->safeMomentName()) == "notifications");
        CHECK(std::string(makeStatistics(g)->safeMomentName()).empty());
        CHECK(std::string(makePowerGuide(g)->safeMomentName()).empty());
        CHECK(std::string(makeAssetUpdate(g)->safeMomentName()) == "asset_update");

        for (const Language lang : {Language::French, Language::English}) {
            i18n::setLanguage(lang);
            for (const Vec2 size : {Vec2{960, 540}, Vec2{1280, 720}, Vec2{1920, 1080}}) {
                app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
                app.renderer().refreshOutputSize();
                app.runFrames(1);
                app.renderer().refreshOutputSize();
                UIContext& ui = g.ui;
                ui.begin(app, 1.0f / 60.0f);
                const float W = ui.screenW(), H = ui.screenH();
                CHECK(W == size.x && H == size.y);
                const Rect screen{0, 0, W, H};
                for (int stage = 0; stage < 4; ++stage) {
                    assetupdate::Texts t;
                    t.title = stage == 2 ? "Essai de textures" : stage == 3 ? "Nouvelles entités et textures" : "Nouvelles textures";
                    if (stage == 3) {
                        // 2.150: with entities too, two tabs over the body.
                        t.tabs = {"Entités", "Textures"};
                        t.tabBadges = {-14, -12};
                        t.tab = 1;
                    }
                    t.note = "Affichage seulement : tes records et tes replays ne changent pas.";
                    t.subtitle = "L'équipe a modifié 12 textures. Le jeu reprend dès qu'elles sont copiées sur ton PC. Les essais sont visibles "
                                 "seulement par toi.";
                    t.counter = "2 sur 12 · gardien_des_cristaux_chantants_de_la_foret_profonde.png · Retour à l'original";
                    t.caption = stage == 1 ? "Le fichier reçu n'est pas celui annoncé (empreinte SHA-256 différente)."
                                           : "sprites/enemies/gardien_des_cristaux_chantants_de_la_foret_profonde.png · 2048 × 2048 · r12";
                    t.captionDanger = stage == 1;
                    for (int i = 0; i < 12; ++i) {
                        assetupdate::Row row;
                        row.name = "gardien_des_cristaux_chantants_" + std::to_string(i) + ".png";
                        row.sub = i % 2 ? "Retour à l'original" : "Fin de l'essai";
                        row.state = i == 3 ? "En attente" : i == 4 ? "100 %" : "Rétabli";
                        t.rows.push_back(row);
                    }
                    t.selected = 9;
                    t.step = stage == 1 ? "Téléchargement impossible : vérifie ta connexion à Internet."
                                        : "Téléchargement de gardien_des_cristaux_chantants_de_la_foret_profonde.png…";
                    t.amount = "999,9 Mo / 999,9 Mo · 100 %";
                    t.footer = stage == 1 ? "Sans Internet, le jeu garde l'ancienne version et réessaiera plus tard, à un moment sûr."
                                          : "Ne ferme pas le jeu : la copie se termine dans un instant.";
                    t.buttons = stage == 1 ? std::vector<std::string>{"Réessayer", "Jouer avec l'ancienne version"} : std::vector<std::string>{"Continuer"};
                    t.fraction = 0.45f;
                    const assetupdate::Layout L = assetupdate::layout(ui, t);
                    CHECK(inside(screen, L.panel));
                    for (const Rect& r : {L.icon, L.title, L.subtitle, L.card, L.list, L.note, L.step, L.amount, L.bar, L.footer}) CHECK(inside(L.panel, r));
                    std::vector<Rect> top = {L.icon, L.title, L.subtitle, L.card, L.list, L.note, L.step, L.amount, L.bar, L.footer};
                    CHECK((L.tabs.w > 0) == (stage == 3));
                    if (stage == 3) {
                        CHECK(inside(L.panel, L.tabs));
                        top.push_back(L.tabs);
                    }
                    for (const Rect& b : L.buttons) {
                        CHECK(inside(L.panel, b));
                        top.push_back(b);
                    }
                    CHECK(allApart(top));
                    // The card.
                    for (const Rect& r : {L.counter, L.beforeLabel, L.afterLabel, L.beforeBox, L.afterBox, L.arrow, L.caption}) CHECK(inside(L.card, r));
                    CHECK(allApart({L.counter, L.beforeLabel, L.afterLabel, L.beforeBox, L.afterBox, L.arrow, L.caption}));
                    CHECK(L.beforeBox.h >= ui.s(80) && L.beforeBox.w >= ui.s(150));
                    // The list: the selected row shown, each row inside, apart from the others.
                    CHECK(L.visibleRows >= 3);
                    CHECK(L.firstRow <= 9 && 9 < L.firstRow + L.visibleRows);
                    std::vector<Rect> rows;
                    for (const assetupdate::RowLayout& R : L.rows) {
                        CHECK(inside(L.list, R.box));
                        rows.push_back(R.box);
                        for (const Rect& r : {R.thumb, R.name, R.sub, R.state}) CHECK(inside(R.box, r));
                        CHECK(allApart({R.thumb, R.name, R.state}) && allApart({R.thumb, R.sub, R.state}) && apart(R.name, R.sub));
                        {
                            i18n::Verbatim v;
                            CHECK(ui.text().measure(R.nameShown, FontFace::Body, ui.s(R.nameSize)).x <= R.name.w + 0.5f);
                        }
                        CHECK(ui.text().measure(R.subShown, FontFace::Body, ui.s(R.subSize)).x <= R.sub.w + 0.5f);
                        CHECK(ui.text().measure(t.rows[static_cast<size_t>(R.index)].state, FontFace::Bold, ui.s(R.stateSize)).x <= R.state.w + 0.5f);
                    }
                    CHECK(allApart(rows));
                    // Every text in its room.
                    CHECK(ui.text().measure(t.title, FontFace::Bold, ui.s(L.titleSize)).x <= L.title.w + 0.5f);
                    CHECK(ui.text().measureWrapped(t.subtitle, FontFace::Body, ui.s(L.subtitleSize), L.subtitle.w).y <= L.subtitle.h + 0.5f);
                    CHECK(ui.text().measureWrapped(t.note, FontFace::Body, ui.s(L.noteSize), L.note.w).y <= L.note.h + 0.5f);
                    CHECK(ui.text().measureWrapped(t.footer, FontFace::Body, ui.s(L.footerSize), L.footer.w).y <= L.footer.h + 0.5f);
                    CHECK(ui.text().measure(L.counterShown, FontFace::Body, ui.s(L.counterSize)).x <= L.counter.w + 0.5f);
                    CHECK(ui.text().measure(L.stepShown, FontFace::Body, ui.s(L.stepSize)).x <= L.step.w + 0.5f);
                    CHECK(ui.text().measure(L.captionShown, FontFace::Body, ui.s(L.captionSize)).x <= L.caption.w + 0.5f);
                    CHECK(ui.text().measure(t.amount, FontFace::Bold, ui.s(L.amountSize)).x <= L.amount.w + 0.5f);
                    CHECK(ui.text().measure(t.before, FontFace::Bold, ui.s(L.labelSize)).x <= L.beforeLabel.w);
                    CHECK(ui.text().measure(t.after, FontFace::Bold, ui.s(L.labelSize)).x <= L.afterLabel.w);
                    for (size_t i = 0; i < L.buttons.size(); ++i)
                        CHECK(ui.text().measure(t.buttons[i], FontFace::Bold, ui.s(L.buttonSize)).x <= L.buttons[i].w - ui.s(20) + 0.5f);
                }
                ui.end();
            }
        }
        i18n::setLanguage(Language::French);
        app.popScene();
        app.runFrames(1);
    }
    app.shutdown();
}

TEST_CASE("asset overrides: the service against a fake server — downloaded, checked, copied, drawn; 304; restored; failures") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 1280;
    cfg.height = 720;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    app.headlessDt = 1.0f / 30.0f;
    const fs::path root = freshDir("service");
    {
        GameServices g(app);
        g.loadAll();
        app.onSceneRender = [&g](bool covered) { g.ui.sceneInput = !covered; };
        std::vector<std::string> drawn;
        app.text().setListener([&drawn](std::string_view s, const Rect&, const Rect&) {
            if (drawn.size() > 20000) drawn.clear();
            drawn.emplace_back(s);
        });
        auto server = std::make_unique<TextureServer>();
        TextureServer& srv = *server;
        g.online.shutdown();
        g.online.init(OnlineSettings{}, "http://127.0.0.1:9", std::move(server), root / "online");
        ResourceManager& res = app.resources();
        const std::string rel = "textures/fx/dust.png";
        const fs::path installed = *res.resolve(rel);
        const fs::path magenta = root / "magenta.png", green = root / "green.png";
        writePng(magenta, 80, 16, Color{255, 0, 255, 255});
        writePng(green, 80, 16, Color{0, 255, 0, 255});
        const Entry pink = entryFor(rel, magenta, installed, 1);
        srv.serve(pink.sha256, magenta);
        srv.publish(1, {pink}, "\"g1\"");
        TexturePtr held = res.texture(rel);
        const Color original = centreOf(app.renderer(), *held);

        double clock = 1000.0;
        std::vector<std::vector<std::string>> reloaded;
        AssetOverrideSync& sync = g.assetOverrides;
        const fs::path store = root / "asset_overrides";
        AssetOverrideSync::Hooks hooks;
        hooks.online = &g.online;
        hooks.resources = &res;
        hooks.reloaded = [&reloaded](const std::vector<std::string>& p) { reloaded.push_back(p); };
        hooks.now = [&clock] { return clock; };
        sync.start(store, Paths::assetsDir(), hooks, true);
        app.pushScene(std::make_unique<Menu>("main_menu"));
        auto step = [&](int n = 1) {
            for (int i = 0; i < n; ++i) {
                g.online.update(0.02f);
                sync.update();
                openAssetUpdateIfDue(g);  // as main.cpp: at a « moment sûr » only
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
                app.runFrames(1);
            }
        };
        auto until = [&](auto f, int tries = 1500) {
            for (int i = 0; i < tries && !f(); ++i) step();
            return f();
        };
        auto shows = [&](const std::string& s) { return std::find(drawn.begin(), drawn.end(), s) != drawn.end(); };
        // The modal as it is now, drawn in English: nothing left in French (i18n audit of every text drawn).
        auto englishOnly = [&](const std::string& title, const std::string& button) {
            i18n::setLanguage(Language::English);
            i18n::startAudit();
            drawn.clear();
            step(3);
            const auto found = i18n::auditFindings();
            i18n::stopAudit();
            i18n::setLanguage(Language::French);
            for (const auto& f : found) std::cout << "       " << f.reason << " : " << f.text << " | " << f.part << "\n";
            return found.empty() && shows(title) && shows(button);  // drawn in English indeed
        };

        // 1. A new texture: the modal opens at once over the menu, the file comes, « Continuer » with Entrée.
        CHECK(until([&] { return g.assetUpdateShown && sync.phase() == AssetOverrideSync::Phase::Done; }));
        CHECK(sync.items().size() == 1 && sync.items()[0].change.kind == Change::Kind::Added);
        CHECK(sync.items()[0].step == AssetOverrideSync::Item::Step::Applied);
        CHECK(sync.bytesDone() == sync.bytesTotal() && sync.bytesTotal() == pink.bytes && sync.fraction() == 1.0f);
        CHECK(res.resolveDisplay(rel) == sync.store().fileOf(sync.held().at(0)));
        CHECK(sync.held().size() == 1 && sync.held()[0].sha256 == pink.sha256);
        CHECK(sync.store().load().entries == sync.held());
        CHECK(!reloaded.empty() && reloaded.back() == std::vector<std::string>{rel});
        CHECK(drain(res));
        CHECK(sameRgb(centreOf(app.renderer(), *held), Color{255, 0, 255, 255}));
        drawn.clear();
        step(2);
        CHECK(shows("Nouvelles textures") && shows("Continuer") && shows("Affichage seulement : tes records et tes replays ne changent pas."));
        CHECK(shows("Terminé : 1 texture mise à jour"));
        CHECK(englishOnly("New textures", "Continue"));
        key(SDL_SCANCODE_RETURN, SDLK_RETURN);
        CHECK(until([&] { return !g.assetUpdateShown && sync.phase() == AssetOverrideSync::Phase::Idle; }, 200));
        CHECK(srv.listCount() == 1);

        // 2. Read again: If-None-Match, 304, nothing to do.
        sync.refreshNow();
        CHECK(until([&] { return srv.listCount() == 2 && !sync.busy(); }));
        step(5);
        CHECK(srv.ifNoneMatch() == "\"g1\"" && srv.notModifiedCount() == 1);
        CHECK(!sync.wantsScreen() && !g.assetUpdateShown);

        // 3. Back to the original: the modal again, then the installed file drawn.
        srv.publish(2, {}, "\"g2\"");
        sync.refreshNow();
        CHECK(until([&] { return g.assetUpdateShown && sync.phase() == AssetOverrideSync::Phase::Done; }));
        CHECK(sync.items().size() == 1 && sync.items()[0].change.kind == Change::Kind::Removed);
        CHECK(res.resolveDisplay(rel) == installed && sync.held().empty());
        CHECK(drain(res));
        CHECK(sameRgb(centreOf(app.renderer(), *held), original));
        sync.finish();
        CHECK(until([&] { return !g.assetUpdateShown && !sync.busy(); }, 300));
        {
            std::error_code ec;
            size_t left = 0;
            for (fs::directory_iterator it(sync.store().filesDir(), ec), end; !ec && it != end; it.increment(ec)) ++left;
            CHECK(left == 0);  // the replaced revision's file removed
        }

        // 4. The server fails to send the file: « Réessayer », then « Jouer avec l'ancienne version » (nothing changes).
        srv.publish(3, {pink}, "\"g3\"");
        srv.failFiles(500);
        sync.refreshNow();
        CHECK(until([&] { return sync.phase() == AssetOverrideSync::Phase::Failed; }));
        CHECK(!sync.error().empty() && sync.items()[0].step == AssetOverrideSync::Item::Step::Failed);
        drawn.clear();
        step(2);
        CHECK(shows("Réessayer") && shows("Jouer avec l'ancienne version"));
        CHECK(englishOnly("New textures", "Retry"));
        sync.retry();
        CHECK(until([&] { return sync.phase() == AssetOverrideSync::Phase::Failed; }));
        sync.keepOld();
        CHECK(until([&] { return !g.assetUpdateShown; }, 200));
        CHECK(sync.phase() == AssetOverrideSync::Phase::Idle && res.resolveDisplay(rel) == installed && sync.held().empty());
        // Tried again 5 minutes later (the modal comes back), the server well again.
        srv.failFiles(200);
        const int lists = srv.listCount();
        step(20);
        CHECK(srv.listCount() == lists);  // not before the time
        clock += AssetOverrideSync::kRetrySeconds + 1.0;
        CHECK(until([&] { return g.assetUpdateShown && sync.phase() == AssetOverrideSync::Phase::Done; }));
        CHECK(res.resolveDisplay(rel) != installed && sync.held().size() == 1);
        sync.finish();
        CHECK(until([&] { return !g.assetUpdateShown && !sync.busy(); }, 300));

        // 5. A file whose bytes are not the ones announced: refused, the version drawn kept, not offered again.
        Entry lie = entryFor(rel, green, installed, 2);
        lie.sha256 = std::string(64, 'e');
        srv.serve(lie.sha256, green);
        srv.publish(4, {lie}, "\"g4\"");
        sync.refreshNow();
        CHECK(until([&] { return g.assetUpdateShown && sync.phase() == AssetOverrideSync::Phase::Done; }));
        CHECK(sync.items()[0].step == AssetOverrideSync::Item::Step::Refused && !sync.items()[0].error.empty());
        CHECK(sync.held().size() == 1 && sync.held()[0].sha256 == pink.sha256);
        sync.finish();
        CHECK(until([&] { return !g.assetUpdateShown && !sync.busy(); }, 300));
        sync.refreshNow();
        const int before = srv.listCount();
        CHECK(until([&] { return srv.listCount() > before && !sync.busy(); }));
        step(5);
        CHECK(!sync.wantsScreen());

        // 5b. An administrator's trial whose file the server no longer serves (404 OVERRIDE_NOT_FOUND): « Réessayer »
        // reads the list again first, the modal comes back with it.
        const Entry trial = entryFor(rel, green, installed, 3, true);
        srv.serve(trial.sha256, green);
        srv.publish(5, {trial}, "\"g5\"");
        srv.failFiles(404);
        sync.refreshNow();
        CHECK(until([&] { return sync.phase() == AssetOverrideSync::Phase::Failed; }));
        CHECK(sync.items().size() == 1 && sync.items()[0].change.kind == Change::Kind::TrialAdded && sync.trialsOnly());
        CHECK(sync.items()[0].error == "Ce fichier n'est plus proposé par le serveur.");
        srv.failFiles(200);
        const int listsBefore404 = srv.listCount();
        sync.retry();
        CHECK(sync.phase() == AssetOverrideSync::Phase::Idle);
        CHECK(until([&] { return srv.listCount() > listsBefore404 && g.assetUpdateShown && sync.phase() == AssetOverrideSync::Phase::Done; }));
        CHECK(sync.held().size() == 1 && sync.held()[0].sha256 == trial.sha256 && sync.held()[0].trial);
        drawn.clear();
        step(2);
        CHECK(shows("Essai de textures"));
        CHECK(englishOnly("Texture trial", "Continue"));
        CHECK(drain(res));
        CHECK(sameRgb(centreOf(app.renderer(), *held), Color{0, 255, 0, 255}));
        sync.finish();
        CHECK(until([&] { return !g.assetUpdateShown && !sync.busy(); }, 300));

        // 5c. The trial ended (« Terminer l'essai » or refused): out of the list, the published version back — its file
        // downloaded again (removed with the revision it replaced).
        srv.publish(6, {pink}, "\"g6\"");
        sync.refreshNow();
        CHECK(until([&] { return g.assetUpdateShown && sync.phase() == AssetOverrideSync::Phase::Done; }));
        CHECK(sync.items().size() == 1 && sync.items()[0].change.kind == Change::Kind::TrialRemoved);
        CHECK(sync.items()[0].step == AssetOverrideSync::Item::Step::Applied);
        CHECK(sync.held().size() == 1 && sync.held()[0].sha256 == pink.sha256 && !sync.held()[0].trial);
        CHECK(res.resolveDisplay(rel) == sync.store().fileOf(sync.held()[0]));
        CHECK(drain(res));
        CHECK(sameRgb(centreOf(app.renderer(), *held), Color{255, 0, 255, 255}));
        sync.finish();
        CHECK(until([&] { return !g.assetUpdateShown && !sync.busy(); }, 300));

        // 6. A restart without the server: what is held drawn at once; a damaged file set aside.
        res.setDisplayOverrides({});
        {
            AssetOverrideSync offline;
            AssetOverrideSync::Hooks h;
            h.resources = &res;
            offline.start(store, Paths::assetsDir(), h, false);
            for (int i = 0; i < 500 && !offline.started(); ++i) {
                offline.update();
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
            CHECK(offline.started() && offline.held().size() == 1 && offline.startRefused().empty());
            CHECK(res.resolveDisplay(rel) == offline.store().fileOf(offline.held()[0]));
            std::ofstream(offline.store().fileOf(offline.held()[0]), std::ios::binary | std::ios::app) << "abîmé";
        }
        res.setDisplayOverrides({});
        {
            AssetOverrideSync offline;
            AssetOverrideSync::Hooks h;
            h.resources = &res;
            offline.start(store, Paths::assetsDir(), h, false);
            for (int i = 0; i < 500 && !offline.started(); ++i) {
                offline.update();
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
            CHECK(offline.started() && offline.held().empty() && offline.startRefused().size() == 1);
            CHECK(res.resolveDisplay(rel) == installed);
            CHECK(offline.store().load().entries.empty() && offline.store().load().etag.empty());
        }
        app.text().setListener(nullptr);
        g.online.shutdown();
        app.popScene();  // the menu (the modal closed itself)
        app.runFrames(1);
        app.onSceneRender = nullptr;
    }
    app.shutdown();
    fs::remove_all(root);
}
