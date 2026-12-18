// Notifications of the main menu: new content, campaign levels modified (records dropped),
// versions and installers.

#include "engine/core/FileUtil.h"
#include "engine/core/Paths.h"
#include "game/content/ContentDatabase.h"
#include "game/online/LevelFingerprint.h"
#include "game/progression/NewsCenter.h"
#include "game/records/Records.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
NewsCenter::Snapshot snap(std::map<std::string, std::string> levels, std::vector<std::string> powers = {"dash"},
                          std::vector<std::string> enemies = {"glowmite"}, std::vector<std::string> bosses = {"sentinel"}) {
    NewsCenter::Snapshot s;
    s.levels = std::move(levels);
    for (const auto& [id, h] : s.levels) s.levelNames[id] = id;
    for (const auto& p : powers) s.powers.push_back({p, p});
    for (const auto& e : enemies) s.enemies.push_back({e, e});
    for (const auto& b : bosses) s.bosses.push_back({b, b});
    return s;
}
bool has(const NewsCenter& n, const std::string& kind) {
    for (const auto& it : n.items())
        if (it.kind == kind) return true;
    return false;
}
}  // namespace

TEST_CASE("news: versions compare numerically") {
    CHECK(versionNewer("2.10.0", "2.4.1"));
    CHECK(versionNewer("2.4.1", "2.4.0"));
    CHECK(!versionNewer("2.4.0", "2.4.0"));
    CHECK(!versionNewer("1.9.9", "2.0.0"));
}

TEST_CASE("news: first launch is quiet, then new content and modified levels are announced") {
    RecordsManager records;
    NewsCenter n;
    n.apply(snap({{"a_01", "h1"}}), records, "2.4.0", Json::object());
    CHECK(has(n, "version"));
    CHECK(!has(n, "level"));
    CHECK(!has(n, "power"));
    n.markAllRead();
    CHECK(n.unread() == 0);
    // Next version: one new level, a level changed, a new power, monster and boss.
    n.apply(snap({{"a_01", "h2"}, {"a_02", "x"}}, {"dash", "time_slow"}, {"glowmite", "golem"}, {"sentinel", "astrarch"}), records, "2.5.0",
            Json{{"2.5.0", {"ligne 1", "ligne 2"}}});
    CHECK(has(n, "level"));
    CHECK(has(n, "level_changed"));
    CHECK(has(n, "power"));
    CHECK(has(n, "enemy"));
    CHECK(has(n, "boss"));
    bool changelog = false;
    for (const auto& it : n.items()) changelog |= it.kind == "version" && it.text.find("ligne 2") != std::string::npos;
    CHECK(changelog);
    int before = n.unread();
    // The same state again adds nothing.
    n.apply(snap({{"a_01", "h2"}, {"a_02", "x"}}, {"dash", "time_slow"}, {"glowmite", "golem"}, {"sentinel", "astrarch"}), records, "2.5.0",
            Json::object());
    CHECK(n.unread() == before);
}

TEST_CASE("news: a best time set on another version of the level is dropped and announced") {
    RecordsManager records;
    RunResult run;
    run.levelId = "a_01";
    run.completed = true;
    run.time = 95.5f;
    run.medal = Medal::Gold;
    run.levelHash = "h1";
    records.submit(run);
    CHECK(records.get("a_01")->bestTime > 0.0f);
    NewsCenter n;
    n.apply(snap({{"a_01", "h1"}}), records, "2.4.0", Json::object());
    CHECK(!has(n, "record"));  // same version of the level: kept
    CHECK(records.get("a_01")->bestTime > 0.0f);
    n.apply(snap({{"a_01", "h2"}}), records, "2.4.0", Json::object());
    CHECK(has(n, "record"));
    CHECK(records.get("a_01")->bestTime == 0.0f);
    CHECK(records.get("a_01")->completions == 1);  // the history of the player stays
    // A record without fingerprint (set before 2.4.0) is from an older version.
    RunResult old;
    old.levelId = "b_01";
    old.completed = true;
    old.time = 50.0f;
    records.submit(old);
    n.apply(snap({{"a_01", "h2"}, {"b_01", "z"}}), records, "2.4.0", Json::object());
    CHECK(records.get("b_01")->bestTime == 0.0f);
}

// 2.49.1: a best time set on a revision downloaded from Cosmic Online was dropped at every start
// (compared with the bundled file): « NOUVEAU RECORD » at the next finish, though the rankings
// were kept. It is now only checked against the revisions.
TEST_CASE("news: a best time set on a downloaded revision is never dropped at start; a kept revision keeps it") {
    RecordsManager records;
    NewsCenter n;
    n.apply(snap({{"a_01", "bundled"}}), records, "2.49.1", Json::object());
    RunResult run;
    run.levelId = "a_01";
    run.completed = true;
    run.time = 80.0f;
    run.levelHash = "revision_gameplay";  // the revision downloaded, not the bundled file
    run.rankedHash = "ranked_r2";
    records.submit(run);
    for (int start = 0; start < 3; ++start) n.apply(snap({{"a_01", "bundled"}}), records, "2.49.1", Json::object());
    CHECK(records.get("a_01")->bestTime == 80.0f);
    CHECK(!has(n, "record"));
    // A slower run is no new best.
    RunResult slower = run;
    slower.time = 85.0f;
    CHECK(!records.submit(slower).newBestTime);
    // Its revision, kept: published with « Garder les records » (no major change).
    CHECK(records.carryBest("a_01", "ranked_r3"));
    CHECK(records.get("a_01")->rankedHash == "ranked_r3");
    CHECK(records.get("a_01")->bestTime == 80.0f);
    n.noteRevision("a_01", "Niveau A", "ranked_r3", true, std::nullopt);
    CHECK(has(n, "level_changed"));
    CHECK(!has(n, "record"));
    CHECK(!records.submit(slower).newBestTime);
    // The best time and its revision survive a restart of the game (saved with the records).
    LevelRecord back = LevelRecord::fromJson(records.get("a_01")->toJson());
    CHECK(back.rankedHash == "ranked_r3");
    CHECK(RunResult::fromJson(run.toJson()).rankedHash == "ranked_r2");
    // A revision with its rankings reset (a major change): the best time no longer counts.
    auto old = records.invalidateBest("a_01");
    CHECK(old && old->bestTime == 80.0f);
    n.noteRevision("a_01", "Niveau A", "ranked_r4", false, old);
    CHECK(has(n, "record"));
    CHECK(records.submit(slower).newBestTime);  // a real new best now
    // A best time on the bundled level of before an update is still dropped by the update.
    RecordsManager r2;
    NewsCenter n2;
    n2.apply(snap({{"b_01", "v1"}}), r2, "2.49.1", Json::object());
    RunResult b;
    b.levelId = "b_01";
    b.completed = true;
    b.time = 40.0f;
    b.levelHash = "v1";
    r2.submit(b);
    n2.apply(snap({{"b_01", "v2"}}), r2, "2.50.0", Json::object());
    CHECK(r2.get("b_01")->bestTime == 0.0f);
    CHECK(has(n2, "record"));
}

// 2.112 (simulation 22, ranking generation 9): new rules of the simulation. One news says why every level's
// fingerprint changed and every record stops counting (never a « Niveau modifié » per level); a record of before is
// never kept, not even on a version kept without a major change; the next start says nothing more.
TEST_CASE("news: new rules of the simulation (a new generation of the rankings) reset every record, said once") {
    const fs::path file = Paths::savesDir() / "news.json";
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    // What a game of 2.110 saved: the levels it saw, no generation (8 then).
    const Json known = {{"levels", {{"a_01", "h1"}, {"a_02", "k1"}}}, {"powers", {"dash"}}, {"enemies", {"glowmite"}}, {"bosses", {"sentinel"}}};
    CHECK(FileUtil::saveJson(file, Json{{"format", "cosmic.news"}, {"version", 1}, {"lastVersion", "2.110.0"}, {"known", known}, {"items", Json::array()}}));
    RecordsManager records;
    for (const char* id : {"a_01", "a_02"}) {
        RunResult run;
        run.levelId = id;
        run.completed = true;
        run.time = 70.0f;
        run.medal = Medal::Gold;
        run.levelHash = std::string(id) == "a_01" ? "h1" : "k1";
        records.submit(run);
    }
    NewsCenter n;
    n.load();
    CHECK(n.knownGeneration() == 8);
    CHECK(n.rulesChanged());
    NewsCenter::Snapshot now = snap({{"a_01", "h2"}, {"a_02", "k2"}});
    now.keptLevels["a_02"] = {"k1"};  // a_02's version of before kept without a major change: not across new rules
    n.apply(now, records, "2.112.0", Json::object());
    CHECK(has(n, "rules"));
    CHECK(!has(n, "level_changed"));
    CHECK(records.get("a_01")->bestTime == 0.0f);
    CHECK(records.get("a_02")->bestTime == 0.0f);
    int lost = 0;
    for (const auto& it : n.items())
        if (it.kind == "record") {
            ++lost;
            CHECK(it.text.find("nouvelles règles") != std::string::npos);
        }
    CHECK(lost == 2);
    CHECK(n.knownGeneration() == kRankingGeneration);
    CHECK(n.rulesChanged());  // for the rest of this session (the revisions checked after the news)
    CHECK(n.save());
    // The next start: nothing more, the rules are known.
    NewsCenter next;
    next.load();
    CHECK(next.knownGeneration() == kRankingGeneration);
    CHECK(!next.rulesChanged());
    const size_t before = next.items().size();
    next.apply(now, records, "2.112.0", Json::object());
    CHECK(next.items().size() == before);
    // A fresh install: no generation seen, nothing to say.
    fs::remove(file, ec);
    NewsCenter fresh;
    fresh.load();
    CHECK(fresh.knownGeneration() == 0);
    CHECK(!fresh.rulesChanged());
}

TEST_CASE("news: a newer installer is offered once") {
    NewsCenter n;
    n.offerRelease("9.9.9", 31000000, std::string(64, 'a'), "/api/v1/client/download/9.9.9", "");
    n.offerRelease("9.9.9", 31000000, std::string(64, 'a'), "/api/v1/client/download/9.9.9", "");
    int updates = 0;
    for (const auto& it : n.items()) updates += it.kind == "update" ? 1 : 0;
    CHECK(updates == 1);
    CHECK(n.items().front().download == "/api/v1/client/download/9.9.9");
}

TEST_CASE("news: a new version is looked for live and announced once per session") {
    const std::string sha(64, 'a');
    ReleaseWatch w;
    // Cosmic Online off: never asked.
    CHECK(!w.tick(1.0f, false, false));
    // It becomes usable: asked at once, then not before 10 minutes.
    CHECK(w.tick(0.016f, true, false));
    w.sent();
    CHECK(!w.tick(1.0f, true, false));
    CHECK(w.busy());
    w.answered(true);
    CHECK(!w.tick(ReleaseWatch::kPeriodSeconds - 2.0f, true, false));
    CHECK(w.tick(2.0f, true, false));
    w.sent();
    // The server cannot be reached: tried again 2 minutes later, not 10.
    w.answered(false);
    CHECK(!w.tick(ReleaseWatch::kRetrySeconds - 1.0f, true, true));
    CHECK(w.tick(1.0f, true, true));
    // 2.170.3: the events' watch, every 2 minutes once answered.
    ReleaseWatch ev(120.0f);
    CHECK(ev.tick(0.016f, true, false));
    ev.sent();
    ev.answered(true);
    CHECK(!ev.tick(119.0f, true, false));
    CHECK(ev.tick(1.0f, true, false));
    w.sent();
    w.answered(false);
    // The connection comes back (another request went through): asked at once.
    CHECK(w.tick(0.016f, true, false));
    w.sent();
    w.answered(true);
    CHECK(!w.tick(1.0f, true, false));
    // A login wakes it; a check under way is never doubled.
    w.wake();
    CHECK(w.tick(0.016f, true, false));
    w.sent();
    w.wake();
    CHECK(!w.tick(0.016f, true, false));
    w.answered(true);
    CHECK(!w.tick(0.016f, true, false));
    // Cosmic Online turned off then on again (settings): asked at once.
    CHECK(!w.tick(1.0f, false, false));
    CHECK(w.tick(0.016f, true, false));
    // Once per version and per session; a doubtful answer is never announced.
    CHECK(w.announce("2.83.0", sha));
    CHECK(!w.announce("2.83.0", sha));
    CHECK(w.announce("2.84.0", sha));
    CHECK(!w.announce("2.85.0", "abc"));
    CHECK(!w.announce("2.85.0", std::string(64, 'z')));
    CHECK(!w.announce("2.85", sha));
    CHECK(!w.announce("2.85.0 <b>", sha));
    CHECK(!w.announce("", sha));
    CHECK(w.announce("2.85.0", sha));
}
