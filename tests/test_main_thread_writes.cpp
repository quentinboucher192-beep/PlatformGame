// 2.143.1 (docs/PERFORMANCE.md « Écritures sans à-coup »): the files the game writes while it plays never cost the main
// thread a frame.
//  * An online answer kept on disk (an ADMINISTRATION's list: 1,7 s of one frame on a PC whose antivirus reads each
//    file written) is written by the cache's thread; the same file as before, read back by a new cache.
//  * The saves and the settings (FileUtil::writeTextAtomicSoon): written behind, through a temporary file then a
//    rename, read back at once (the content waiting), the last content asked for a file written; finished at the end.
//  * The answers' JSON is parsed by the network thread.

#include <chrono>
#include <string>
#include <thread>

#include "engine/core/BackgroundWrites.h"
#include "engine/core/FileUtil.h"
#include "engine/core/Json.h"
#include "engine/core/Paths.h"
#include "engine/core/Perf.h"
#include "game/online/CampaignRevisions.h"
#include "game/online/EnemyRevisions.h"
#include "game/online/OnlineCache.h"
#include "game/online/OnlineTypes.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {

/// How many times the main thread wrote a file since the monitor was reset (the action every write is measured by).
uint64_t mainThreadWrites() {
    const perf::Snapshot s = perf::monitor().snapshot(perf::nowNs());
    for (const perf::ActionStat& a : s.actions)
        if (a.name && std::string(a.name) == "Écriture d'un fichier") return a.count;
    return 0;
}

fs::path freshDir(const char* name) {
    const fs::path dir = fs::temp_directory_path() / (std::string(name) + "_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code ec;
    fs::create_directories(dir, ec);
    return dir;
}

/// An answer of the size of an ADMINISTRATION's list (a few hundred rows).
Json bigAnswer() {
    Json rows = Json::array();
    for (int i = 0; i < 600; ++i)
        rows.push_back({{"id", "00000000-0000-4000-8000-" + std::to_string(100000000000 + i)}, {"name", "Joueur " + std::to_string(i)}, {"score", i * 37}});
    return Json{{"rows", rows}, {"total", 600}};
}

}  // namespace

TEST_CASE("main thread writes: an online answer kept on disk is written by the cache's thread, never in the answer's callback") {
    perf::setMainThread();
    const fs::path dir = freshDir("cosmic_cache_writes");
    const Json data = bigAnswer();
    const Json meta{{"page", 1}};
    {
        OnlineCache cache(dir / "cache");
        for (int i = 0; i < 5; ++i) cache.put("/api/v1/admin/players?page=" + std::to_string(i), data, meta);
        // Kept in memory at once, the same answer.
        auto e = cache.get("/api/v1/admin/players?page=3");
        CHECK(e.has_value() && e->data == data && e->meta == meta);
        cache.flush();
        CHECK(cache.pendingWrites() == 0);
        CHECK(cache.memoryBytes() > 0);
    }
    // Not one file written by this thread (the monitor counts the main thread's writes only)…
    CHECK(mainThreadWrites() == 0);
    // … and every one on disk, read back by a new cache as before.
    size_t files = 0;
    std::error_code ec;
    for (const auto& f : fs::directory_iterator(dir / "cache", ec)) files += f.path().extension() == ".json" ? 1 : 0;
    CHECK(files == 5);
    OnlineCache again(dir / "cache");
    auto back = again.get("/api/v1/admin/players?page=4");
    CHECK(back.has_value() && back->data == data && back->meta == meta);
    {
        // A cache of a few kilobytes: the oldest answers leave the memory at once, their files perhaps not written yet;
        // read back whole all the same (from the writer's queue, or from the disk), never waited for.
        OnlineCache small(dir / "small", 400, 4096);
        for (int i = 0; i < 4; ++i) small.put("/k" + std::to_string(i), data, meta);
        auto first = small.get("/k0");
        CHECK(first.has_value() && first->data == data && first->meta == meta);
        small.flush();
    }
    CHECK(backgroundwrites::pending() == 0);
    // The probe works: a write by this thread is counted.
    CHECK(FileUtil::writeTextAtomic(dir / "direct.json", "{}"));
    CHECK(mainThreadWrites() == 1);
    fs::remove_all(dir, ec);
}

TEST_CASE("main thread writes: a save is written behind (temporary file, rename), read back at once, the last content kept") {
    perf::setMainThread();
    const fs::path dir = freshDir("cosmic_write_behind");
    const fs::path file = dir / "saves" / "settings.json";
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    const bool was = FileUtil::writeBehind();
    FileUtil::setWriteBehind(true);
    CHECK(FileUtil::writeTextAtomicSoon(file, "{\"a\":1}\n"));
    CHECK(FileUtil::writeTextAtomicSoon(file, "{\"a\":2}\n"));
    // Read back at once: the last content asked for, whether it is on disk yet or not.
    CHECK(FileUtil::exists(file));
    auto text = FileUtil::readText(file);
    CHECK(text.has_value() && *text == "{\"a\":2}\n");
    auto j = FileUtil::loadJson(file);
    CHECK(j.has_value() && (*j)["a"] == 2);
    FileUtil::flushWrites();
    CHECK(FileUtil::pendingWrites() == 0);
    CHECK(mainThreadWrites() == 0);  // written by the writing thread
    // On disk: the last content, no temporary file left beside it.
    FileUtil::setWriteBehind(false);
    text = FileUtil::readText(file);
    CHECK(text.has_value() && *text == "{\"a\":2}\n");
    size_t entries = 0;
    for (const auto& f : fs::directory_iterator(file.parent_path(), ec)) entries += f.is_regular_file() ? 1 : 0;
    CHECK(entries == 1);
    // Off: written at once, as in the automated checks and the tests.
    CHECK(FileUtil::writeTextAtomicSoon(file, "{\"a\":3}\n"));
    CHECK(FileUtil::pendingWrites() == 0);
    CHECK(mainThreadWrites() == 1);
    // Another thread than the main one: written at once too (it is not a frame).
    FileUtil::setWriteBehind(true);
    std::thread other([&] { CHECK(FileUtil::writeTextAtomicSoon(file, "{\"a\":4}\n")); });
    other.join();
    CHECK(FileUtil::pendingWrites() == 0);
    FileUtil::setWriteBehind(was);
    text = FileUtil::readText(file);
    CHECK(text.has_value() && *text == "{\"a\":4}\n");
    fs::remove_all(dir, ec);
}

TEST_CASE("main thread writes: an answer's JSON parsed by the network thread is the one the main thread would read") {
    perf::setMainThread();
    const Json body{{"ok", true}, {"data", bigAnswer()}, {"meta", {{"page", 2}}}, {"request_id", "t"}};
    HttpResponse parsedHere;
    parsedHere.status = 200;
    parsedHere.body = body.dump();
    HttpResponse parsedThere = parsedHere;
    parsedThere.parsed = std::make_shared<Json>(Json::parse(parsedThere.body));  // as OnlineClient's thread does
    const ApiResult a = parseApiResponse(parsedHere);
    const ApiResult b = parseApiResponse(parsedThere);
    CHECK(a.ok && b.ok);
    CHECK(a.data == b.data && a.meta == b.meta && a.status == b.status);
    CHECK(b.data == body["data"]);
}

TEST_CASE("main thread writes: the files Cosmic Online gives back at each start are written behind (2.237)") {
    // The 2.234.0 report: « Arrêt : 746 ms · Écriture d'un fichier » on the splash screen — the unlocks, the prices and
    // forces of L'Outremonde, the news, the indexes of the revisions, written again at each start by the main thread.
    perf::setMainThread();
    const fs::path dir = freshDir("cosmic_start_writes");
    const bool was = FileUtil::writeBehind();
    FileUtil::setWriteBehind(true);
    const uint64_t before = mainThreadWrites();
    const fs::path prices = dir / "online" / "outremonde_prices.json";
    CHECK(FileUtil::saveJsonSoon(prices, Json{{"prix", 3}}));
    CampaignRevisionStore campaign(dir / "online" / "campaign");
    CHECK(campaign.save());
    EnemyRevisionStore enemies(dir / "online" / "enemies");
    CHECK(enemies.save());
    // Read back at once (the content waiting)…
    auto j = FileUtil::loadJsonIfExists(prices);
    CHECK(j.has_value() && (*j)["prix"] == 3);
    FileUtil::flushWrites();
    // … none by the main thread, all on disk.
    CHECK(mainThreadWrites() == before);
    std::error_code ec;
    CHECK(fs::exists(prices, ec));
    CHECK(fs::exists(dir / "online" / "campaign" / "index.json", ec));
    CHECK(fs::exists(dir / "online" / "enemies" / "index.json", ec));
    FileUtil::setWriteBehind(was);
    fs::remove_all(dir, ec);
}
