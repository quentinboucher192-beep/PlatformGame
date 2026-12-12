// A PC short of memory (2.140: 7.8 GB, the system's commit nearly exhausted): what failed there never ends the game.
//  * The network thread: an exception of a transfer (std::bad_alloc while an installer was read into memory) is the
//    request's error, the thread goes on with the next one (OnlineClient).
//  * A download written to disk (HttpRequest::downloadTo): complete under its name, or nothing (DownloadFile).
//  * Opening a folder or an installer (SDL_OpenURL, which waits on Windows) on a thread of its own (UrlOpener).
//  * The textures nobody holds any more released (ResourceManager::releaseUnused), never one still held.
//  * The raids' optional files looked for where they are, without a warning for each one missing (Branch::builtinDir).

#include <SDL3/SDL.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <new>
#include <stdexcept>
#include <string>
#include <thread>

#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/Paths.h"
#include "engine/core/UrlOpener.h"
#include "engine/resources/ResourceManager.h"
#include "game/online/HttpTransport.h"
#include "game/online/OnlineClient.h"
#include "game/raid/RaidBranch.h"
#include "tests/TestFramework.h"

using namespace cosmic;
namespace fs = std::filesystem;

namespace {

/// A transport that fails as a PC short of memory does: the first request throws std::bad_alloc, the second a
/// std::runtime_error, the others are answered.
class FailingTransport : public IHttpTransport {
public:
    HttpResponse perform(const HttpRequest& rq) override {
        const int n = calls_++;
        if (n == 0) throw std::bad_alloc();
        if (n == 1) throw std::runtime_error("disque débranché");
        HttpResponse r;
        r.status = 200;
        r.body = "{\"ok\":true,\"data\":{\"url\":\"" + rq.url + "\"}}";
        return r;
    }
    const char* name() const override { return "test"; }

private:
    std::atomic<int> calls_{0};
};

fs::path scratch(const std::string& name) {
    fs::path dir = fs::temp_directory_path() / ("cosmic_low_memory_" + name + "_" + std::to_string(SDL_GetTicksNS()));
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    return dir;
}

std::string readAll(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

template <class Pred>
bool waitFor(Pred done, int ms = 5000) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    while (!done() && std::chrono::steady_clock::now() < end) std::this_thread::sleep_for(std::chrono::milliseconds(2));
    return done();
}

}  // namespace

TEST_CASE("low memory: an exception of a transfer is the request's error, the network thread goes on") {
    OnlineClient client(std::make_unique<FailingTransport>());
    HttpResponse got[3];
    std::atomic<int> answered{0};
    for (int i = 0; i < 3; ++i) {
        HttpRequest rq;
        rq.url = "http://127.0.0.1/api/v1/test/" + std::to_string(i);
        client.send(rq, [&, i](const HttpResponse& r) {
            got[i] = r;
            ++answered;
        });
    }
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (answered < 3 && std::chrono::steady_clock::now() < end) {
        client.poll();
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    CHECK(answered == 3);
    // std::bad_alloc: « mémoire insuffisante », a network error (never std::terminate).
    CHECK(got[0].networkFailure());
    CHECK(got[0].error == NetError::Other);
    CHECK(got[0].errorMessage == kOutOfMemoryMessage);
    // Another exception: its own message.
    CHECK(got[1].error == NetError::Other);
    CHECK(got[1].errorMessage.find("disque débranché") != std::string::npos);
    // The thread still runs: the next request is answered.
    CHECK(!got[2].networkFailure());
    CHECK(got[2].status == 200);
    CHECK(got[2].body.find("/api/v1/test/2") != std::string::npos);
}

TEST_CASE("low memory: a file downloaded to disk is complete under its name, or not there at all") {
    const fs::path dir = scratch("file");
    const fs::path target = dir / "sub" / "setup.exe";
    const fs::path part = DownloadFile::partPath(target);
    CHECK(part != target);
    {
        DownloadFile f(target);
        std::string err;
        CHECK(f.open(&err));
        CHECK(fs::exists(part));
        CHECK(!fs::exists(target));
        CHECK(f.write("abc", 3) && f.write("def", 3));
        CHECK(f.size() == 6);
        CHECK(f.commit(&err));
        CHECK(err.empty());
    }
    CHECK(readAll(target) == "abcdef");
    CHECK(!fs::exists(part));
    // An older file of that name is replaced only once the new one is complete.
    {
        DownloadFile f(target);
        CHECK(f.open(nullptr));
        CHECK(f.write("xy", 2));
        CHECK(readAll(target) == "abcdef");
        CHECK(f.commit(nullptr));
    }
    CHECK(readAll(target) == "xy");
    // Left without commit (a failure, a cancellation, an exception): the partial file removed, the target untouched.
    {
        DownloadFile f(target);
        CHECK(f.open(nullptr));
        CHECK(f.write("partial", 7));
        CHECK(fs::exists(part));
    }
    CHECK(!fs::exists(part));
    CHECK(readAll(target) == "xy");
    {
        DownloadFile f(dir / "other.bin");
        CHECK(f.open(nullptr));
        CHECK(f.write("z", 1));
        f.discard();
        CHECK(!fs::exists(DownloadFile::partPath(dir / "other.bin")));
    }
    CHECK(!fs::exists(dir / "other.bin"));
    // A folder that cannot be made (a file in its place): told, nothing written.
    {
        std::ofstream(dir / "blocker") << "x";
        DownloadFile f(dir / "blocker" / "setup.exe");
        std::string err;
        CHECK(!f.open(&err));
        CHECK(!err.empty());
    }
    CHECK(contentLength({{"content-length", "1234"}}) == 1234);
    CHECK(contentLength({{"content-length", "12a"}}) == -1);
    CHECK(contentLength({}) == -1);
    std::error_code ec;
    fs::remove_all(dir, ec);
}

TEST_CASE("low memory: a folder or an installer opens on a thread of its own, its outcome polled") {
    std::atomic<bool> release{false};
    std::atomic<int> calls{0}, finished{0};
    std::string seen;
    UrlOpener::setBackend([&](const std::string& url, std::string* error) {
        struct Finish {
            std::atomic<int>& n;
            ~Finish() { ++n; }
        } finish{finished};
        ++calls;
        seen = url;
        while (!release) std::this_thread::sleep_for(std::chrono::milliseconds(1));  // Windows' UAC waiting
        if (url.find("refus") != std::string::npos) {
            *error = "accès refusé";
            return false;
        }
        if (url.find("memoire") != std::string::npos) throw std::bad_alloc();
        if (url.find("panne") != std::string::npos) throw std::runtime_error("explorateur absent");
        return true;
    });
    UrlOpener o;
    CHECK(!o.pending());
    CHECK(!o.poll().has_value());  // nothing asked
    // Opened: pending until the system answered, the main thread never waits; the outcome given once.
    CHECK(o.open("file:///C:/Users/x/telechargements/setup.exe"));
    CHECK(o.pending());
    CHECK(!o.poll().has_value());
    CHECK(!o.open("file:///ailleurs"));  // one at a time
    release = true;
    CHECK(waitFor([&] { return !o.pending(); }));
    std::optional<bool> r = o.poll();
    CHECK(r.has_value() && *r);
    CHECK(!o.poll().has_value());
    CHECK(seen == "file:///C:/Users/x/telechargements/setup.exe");
    CHECK(calls == 1);
    // Refused by the system: false, its message kept for the log.
    CHECK(o.open("file:///refus"));
    CHECK(waitFor([&] { return !o.pending(); }));
    r = o.poll();
    CHECK(r.has_value() && !*r);
    CHECK(o.error() == "accès refusé");
    // An exception on the opener's thread (out of memory, any other): a failure, never the game ended.
    CHECK(o.open("file:///memoire"));
    CHECK(waitFor([&] { return !o.pending(); }));
    r = o.poll();
    CHECK(r.has_value() && !*r);
    CHECK(o.open("file:///panne"));
    CHECK(waitFor([&] { return !o.pending(); }));
    r = o.poll();
    CHECK(r.has_value() && !*r);
    CHECK(o.error() == "explorateur absent");
    // A screen closed while it opens: the thread ends on its own (it holds its own state).
    release = false;
    {
        UrlOpener gone;
        CHECK(gone.open("file:///plus-tard"));
    }
    release = true;
    CHECK(waitFor([&] { return finished == 5; }));
    CHECK(calls == 5);
    UrlOpener::setBackend({});
    CHECK(UrlOpener::fileUrl(fs::path("/home/nova/telechargements")) == "file:///home/nova/telechargements");
    CHECK(UrlOpener::fileUrl(fs::path("C:\\Users\\nova\\setup.exe")) == "file:///C:/Users/nova/setup.exe");
}

TEST_CASE("low memory: textures and animations nobody holds are released after a while, never one still held") {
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
    res.setSmallTextureGrace(-1.0);  // 2.143.1: the small images' own grace apart (checked at the end)
    TexturePtr dust = res.texture("textures/fx/dust.png");
    CHECK(dust != nullptr);
    CHECK(res.textureCount() == 1);
    AnimationSetPtr doors = res.animation("animations/arena_doors.json");
    CHECK(doors != nullptr);
    CHECK(res.animationCount() == 1);
    CHECK(res.textureCount() == 2);  // its sheet
    // Held (a scene's TexturePtr, an AnimationSetPtr): kept however long.
    CHECK(res.releaseUnused(1000.0, 60.0) == 0);
    CHECK(res.releaseUnused(5000.0, 60.0) == 0);
    CHECK(res.textureCount() == 2 && res.animationCount() == 1);
    // Let go: kept during the grace (the screen may come back), then released.
    dust.reset();
    CHECK(res.releaseUnused(5030.0, 60.0) == 0);
    CHECK(res.textureCount() == 2);
    // Asked for again meanwhile: its time starts again.
    TexturePtr again = res.texture("textures/fx/dust.png");
    CHECK(again != nullptr);
    again.reset();
    CHECK(res.releaseUnused(5070.0, 60.0) == 0);
    CHECK(res.releaseUnused(5091.0, 60.0) == 1);
    CHECK(res.textureCount() == 1);
    // The animation let go: it and its sheet go in the same pass (the sheet was held by the animation only).
    doors.reset();
    CHECK(res.releaseUnused(5100.0, 60.0) == 0);
    CHECK(res.releaseUnused(5200.0, 60.0) == 2);
    CHECK(res.textureCount() == 0 && res.animationCount() == 0);
    // Asked for again after its release: read again from its file.
    TexturePtr back = res.texture("textures/fx/dust.png");
    CHECK(back != nullptr && back->width() > 0);
    CHECK(res.textureCount() == 1);
    // 2.143.1: a small image (an icon, a tile) nobody holds is kept for the small images' grace (Application: 120 s,
    // 600 s while memory is not short), not read again from its file each time a screen comes back.
    res.setSmallTextureGrace(600.0);
    back.reset();
    CHECK(res.releaseUnused(5300.0, 60.0) == 0);
    CHECK(res.textureCount() == 1);
    CHECK(res.releaseUnused(5801.0, 60.0) == 1);
    CHECK(res.textureCount() == 0);
    app.shutdown();
}

TEST_CASE("low memory: the raids' files are looked for where they are (no warning for an optional one)") {
    // Asterion's branches, the Horloger's worlds and the trials of its gigabosses each have their folder.
    const fs::path arm = raid::Branch::builtinDir("bras_droit");
    CHECK(arm.filename() == "bras_droit" && arm.parent_path().filename() == "asterion");
    const fs::path serre = raid::Branch::builtinDir("horloger_serre");
    CHECK(serre.filename() == "serre" && serre.parent_path().filename() == "horloger");
    const fs::path jardinier = raid::Branch::builtinDir("jardinier");
    CHECK(jardinier.filename() == "jardinier" && jardinier.parent_path().filename() == "essais");
    for (const fs::path& d : {arm, serre, jardinier}) CHECK(fs::exists(d / "branch.json"));
    // Never outside data/raids.
    CHECK(raid::Branch::builtinDir("").empty());
    CHECK(raid::Branch::builtinDir("../levels").empty());
    CHECK(raid::Branch::builtinDir("Bras").empty());
    // A trial has no armoury of its own (armory.json, armory_lair.json): read all the same.
    CHECK(!fs::exists(jardinier / "armory.json"));
    CHECK(raid::Branch::builtin("jardinier") != nullptr);
    CHECK(!FileUtil::loadJsonIfExists(jardinier / "armory.json").has_value());
    CHECK(FileUtil::loadJsonIfExists(jardinier / "branch.json").has_value());
}
