// The history of the machine's runs (docs/TAS.md « Historique des TAS »):
//  * game/tas/TasHistory.h — the list's `history` read, checked and bounded, kept on disk (offline too),
//    forgotten for another server; only the revisions of the installed version and simulation are
//    downloaded, never one already here (the shipped run, the current one), never one refused; a revision
//    is PLAYED AGAIN like the current run before it is kept (a lying one is refused); its files are its own;
//  * ui/screens/TasRevisions.h — what each revision is to this game (playable: verified, or the shipped run
//    matched by version and time; pending; refused; another version of the level: « non rejouable »), its
//    label « TAS n°6 · 57,000 s · 29/11 », its gain over the previous one; the replay viewer's TAS reference
//    of a revision (ReplayGapSources);
//  * the screens — « Historique des TAS », Ghost Racing's rows, « Comparer deux replays », the viewer on a
//    revision — drawn at 1280 x 720 and 1920 x 1080, in French and English, nothing overlapping.

#include <SDL3/SDL.h>

#include <chrono>
#include <cstdio>
#include <memory>
#include <string>
#include <thread>

#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "game/online/LevelFingerprint.h"
#include "game/online/Replay.h"
#include "game/tas/TasFile.h"
#include "game/tas/TasHistory.h"
#include "game/tas/TasVerify.h"
#include "packaging/Sha256.h"
#include "tests/TasFixtures.h"
#include "tests/TestFramework.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/ReplayGapSources.h"
#include "ui/screens/TasCatalog.h"
#include "ui/screens/TasHistoryUi.h"
#include "ui/screens/TasRevisions.h"
#include "ui/screens/TasUi.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

namespace {

fs::path freshDir(const std::string& tag) {
    fs::path root = Paths::userDir() / ("tas_history_" + tag);
    std::error_code ec;
    fs::remove_all(root, ec);
    fs::create_directories(root, ec);
    return root;
}

/// A revision as the list gives it (`sha`: its files' fingerprints, the same character 64 times).
Json entry(const std::string& level, const std::string& cat, int revision, const std::string& hash, int64_t timeMs, bool current = false, int sim = kSimulationVersion,
           char sha = '1', int levelVersion = 1) {
    const std::string base = "/api/v1/tas/" + level + "/" + cat + "/" + std::to_string(revision);
    return {{"level_id", level},
            {"category", cat},
            {"revision", revision},
            {"level_hash", hash},
            {"level_version", levelVersion},
            {"sim_version", sim},
            {"time_ms", timeMs},
            {"published_at", "2026-11-29T10:00:00.000Z"},
            {"current", current},
            {"current_version", true},
            {"record_sha256", std::string(64, sha)},
            {"record_size", 900},
            {"replay_sha256", std::string(64, static_cast<char>(sha + 1))},
            {"replay_size", 4000},
            {"record_path", base + "/record"},
            {"replay_path", base + "/replay"}};
}

TasOnlineEntry parsed(const Json& j) {
    auto e = TasOnlineEntry::fromJson(j);
    CHECK(e.has_value());
    return e ? *e : TasOnlineEntry{};
}

TasRecord record(const std::string& level, RunCategory c, const std::string& hash, int64_t timeMs) {
    TasRecord r;
    r.levelId = level;
    r.levelHash = hash;
    r.levelVersion = 1;
    r.simVersion = kSimulationVersion;
    r.category = c;
    r.timeMs = timeMs;
    r.computedAt = "2026-11-19";
    r.replay = tasReplayFileName(c);
    return r;
}

// ------------------------------------------------------------------ the screens' rig (as tests/test_tas_screens.cpp)

constexpr const char* kLevel = "aethra_01";

struct RootGuard {
    ~RootGuard() { tas::catalog().setRoot(tasRoot()); }
};

struct Rig {
    Application app;
    std::unique_ptr<GameServices> g;
    Rig(int w, int h, Language l) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        AppConfig cfg;
        cfg.headless = true;
        cfg.width = w;
        cfg.height = h;
        cfg.vsync = false;
        app.init(cfg);
        app.headlessDt = 1.0f / 30.0f;
        g = std::make_unique<GameServices>(app);
        g->loadAll();
        app.onSceneRender = [this](bool covered) { g->ui.sceneInput = !covered; };
        g->progression.tutorial = "finished";
        g->settings.gameplay.attractTrailer = false;
        g->progression.asterionFilmSeen = true;
        g->settings.language = i18n::code(l);
        g->applySettings();
    }
    ~Rig() {
        i18n::stopAudit();
        app.shutdown();
        app.onSceneRender = nullptr;
        i18n::setLanguage(Language::French);
    }
};

/// A coherent exact replay of the level (feet along the ground, its checkpoints, finished).
ReplayData fakeRun(const std::string& levelHash, int64_t timeMs, const Json& splits) {
    ReplayData d;
    d.levelId = kLevel;
    d.levelHash = levelHash;
    d.attemptId = makeUuidV4();
    d.seed = 7;
    d.simVersion = static_cast<uint16_t>(kSimulationVersion);
    d.durationMs = static_cast<uint32_t>(timeMs);
    d.inputs.assign(static_cast<size_t>(timeMs) * 120 / 1000, InputFrame{});
    const size_t n = static_cast<size_t>(timeMs) * d.sampleHz / 1000 + 1;
    for (size_t i = 0; i < n; ++i) {
        ReplayFrame f;
        f.x = 200.0f + 7200.0f * static_cast<float>(i) / static_cast<float>(n - 1);
        f.y = 608.0f;
        f.flags = ReplayFrame::Grounded;
        d.frames.push_back(f);
    }
    for (const Json& s : splits)
        d.events.push_back({static_cast<uint32_t>(jget<int64_t>(s, "timeMs", 0) * d.sampleHz / 1000), ReplayEventType::Checkpoint, 0, 0});
    d.events.push_back({static_cast<uint32_t>(n - 1), ReplayEventType::Finish, 0, 0});
    return d;
}

/// The fixtures of tests/data/tas (the shipped runs here), for the installed version.
void install(const fs::path& root, const std::string& hash) {
    std::error_code ec;
    fs::remove_all(root, ec);
    for (const char* cat : {"ANY_PERCENT", "NO_DEATH", "HUNDRED_PERCENT"}) {
        auto j = FileUtil::loadJson(Paths::fromUtf8(std::string("tests/data/tas/") + kLevel + "/" + cat + ".json"));
        CHECK(j.has_value());
        Json t = *j;
        t["levelHash"] = hash;
        t["simVersion"] = kSimulationVersion;
        CHECK(FileUtil::writeTextAtomic(root / kLevel / (std::string(cat) + ".json"), t.dump(1)));
        CHECK(FileUtil::writeBinary(root / kLevel / jstr(t, "replay"), fakeRun(hash, jget<int64_t>(t, "timeMs", 60000), jfield(t, "splits", Json::array())).encode()));
    }
    tas::catalog().setRoot(root);
}

/// A revision verified here: its files in the history (from the shipped ANY% fixture, its time changed).
void verifiedRevision(TasHistoryStore& store, const Json& listed, const std::string& hash) {
    const TasOnlineEntry e = parsed(listed);
    auto j = FileUtil::loadJson(Paths::fromUtf8(std::string("tests/data/tas/") + kLevel + "/ANY_PERCENT.json"));
    CHECK(j.has_value());
    Json t = *j;
    t["levelHash"] = hash;
    t["simVersion"] = kSimulationVersion;
    t["timeMs"] = e.timeMs;
    auto rec = TasRecord::fromJson(t);
    CHECK(rec.has_value());
    if (!rec) return;
    rec->replay = TasHistoryStore::replayName(e);
    const std::vector<uint8_t> bytes = fakeRun(hash, e.timeMs, jfield(t, "splits", Json::array())).encode();
    CHECK(TasHistoryStore::writeFiles(store.recordPath(e), *rec, std::string(bytes.begin(), bytes.end())));
    store.noteVerified(e);
}

bool overlaps(const Rect& a, const Rect& b) {
    const float w = std::min(a.right(), b.right()) - std::max(a.x, b.x), h = std::min(a.bottom(), b.bottom()) - std::max(a.y, b.y);
    return w > 0.75f && h > 0.75f;
}

bool layoutOk = true;
void checkPieces(const std::string& screen, const char* where) {
    const tasui::Pieces& P = tasui::pieces(screen);
    CHECK(!P.items.empty());
    const Rect frame = P.frame.expanded(1.0f);
    for (size_t i = 0; i < P.items.size(); ++i) {
        const auto& [name, r] = P.items[i];
        const bool inside = frame.containsRect(r);
        if (!inside)
            std::fprintf(stderr, "  %s %s: « %s » outside (%g,%g %gx%g)\n", where, screen.c_str(), name.c_str(), r.x, r.y, r.w, r.h);
        layoutOk = layoutOk && inside;
        for (size_t k = i + 1; k < P.items.size(); ++k) {
            const bool over = overlaps(r, P.items[k].second);
            if (over) std::fprintf(stderr, "  %s %s: « %s » over « %s »\n", where, screen.c_str(), name.c_str(), P.items[k].first.c_str());
            layoutOk = layoutOk && !over;
        }
    }
}

}  // namespace

TEST_CASE("tas history: the list's history is read, checked, bounded and kept; another server forgets it") {
    const std::string h1(64, 'a'), h0(64, 'b');
    const std::string L = "sylvanox_01", C = "ANY_PERCENT";
    Json bad = entry(L, C, 6, h1, 70000);
    bad["record_sha256"] = "zz";  // not a SHA-256
    Json foreign = entry("aethra_01", C, 7, h1, 70000);  // another pair's run in this pair
    Json pair = {{"level_id", L},
                 {"category", C},
                 {"total", 9},
                 {"revisions", Json::array({entry(L, C, 5, h1, 72925, true), entry(L, C, 4, h1, 73250), entry(L, C, 4, h1, 73000), entry(L, C, 3, h1, 78483), bad,
                                            foreign, entry(L, C, 2, h0, 90000), entry(L, C, 1, h1, 83900, false, kSimulationVersion - 1)})}};
    TasHistoryStore store(freshDir("store"));
    CHECK(store.readList({{"runs", Json::array()}, {"history", Json::array({pair, "x", Json::object()})}}, "https://srv"));
    const TasHistoryPair* p = store.pair(L, RunCategory::AnyPercent);
    CHECK(p != nullptr);
    if (!p) return;
    CHECK(p->revisions.size() == 5);  // 5, 4, 3, 2, 1: the malformed one, the foreign one and the second n°4 left out
    CHECK(p->total == 9);
    CHECK(p->revisions.front().run.revision == 5 && p->revisions.back().run.revision == 1);
    CHECK(p->revisions.front().current && !p->revisions[1].current);
    CHECK(p->revisions[1].run.timeMs == 73250 && p->revisions.front().run.publishedAt == "2026-11-29T10:00:00.000Z");
    // A server before the history: nothing changes.
    CHECK(!store.readList({{"format", "cosmic.tas_runs"}, {"runs", Json::array()}}, "https://srv"));
    CHECK(store.pair(L, RunCategory::AnyPercent) != nullptr);
    // Kept, with its verdicts: read back the same (offline).
    const TasOnlineEntry r3 = parsed(entry(L, C, 3, h1, 78483));
    store.noteRefused(r3, "désynchronisé à 12,5 s");
    CHECK(store.save());
    TasHistoryStore again(store.dir());
    again.load();
    CHECK(again.server() == "https://srv");
    CHECK(again.pair(L, RunCategory::AnyPercent) && again.pair(L, RunCategory::AnyPercent)->revisions.size() == 5);
    CHECK(again.pair(L, RunCategory::AnyPercent)->revisions.front().current);
    CHECK(again.verdict(r3).status == "refused" && again.verdict(r3).why == "désynchronisé à 12,5 s");
    // A verdict is for those very files: other bytes under the same number have none.
    TasOnlineEntry other = r3;
    other.replaySha256 = std::string(64, '9');
    CHECK(again.verdict(other).status.empty());
    // To download: the installed version and this simulation, no verdict, not already here (n°5: the current run).
    const auto todo = again.wanted([&](const std::string& id) { return id == L ? h1 : std::string(); }, [](const TasOnlineEntry& e) { return e.revision == 5; });
    CHECK(todo.size() == 1);  // n°4 (n°3 refused, n°2 another version of the level, n°1 another simulation)
    CHECK(!todo.empty() && todo.front().revision == 4);
    CHECK(again.wanted([](const std::string&) { return std::string(); }, {}).empty());  // a level this game does not rank: nothing
    // Another server: its own history and numbers; the former one's verdicts and files are forgotten.
    CHECK(FileUtil::writeTextAtomic(again.dir() / L / "ANY_PERCENT.4.json", "{}"));
    CHECK(again.readList({{"history", Json::array()}}, "https://other"));
    CHECK(again.pair(L, RunCategory::AnyPercent) == nullptr);
    CHECK(again.verdict(r3).status.empty());
    CHECK(!fs::exists(again.dir() / L));
}

TEST_CASE("tas history: a run here counts as its revision (version and time); a revision's files are its own, read back only as listed") {
    const std::string h(64, 'a');
    const fs::path shipped = freshDir("shipped");
    const TasRecord s = record("sylvanox_01", RunCategory::AnyPercent, h, 83900);
    CHECK(writeTasFile(tasFilePath(s.levelId, s.category, shipped), s));
    CHECK(FileUtil::writeBinary(tasReplayPath(s, shipped), std::vector<uint8_t>{1, 2, 3}));
    CHECK(tasRunMatching(shipped, parsed(entry("sylvanox_01", "ANY_PERCENT", 1, h, 83900))).has_value());
    CHECK(!tasRunMatching(shipped, parsed(entry("sylvanox_01", "ANY_PERCENT", 1, h, 83901))));  // another time
    CHECK(!tasRunMatching(shipped, parsed(entry("sylvanox_01", "ANY_PERCENT", 1, std::string(64, 'b'), 83900))));  // another version
    CHECK(!tasRunMatching(shipped, parsed(entry("sylvanox_01", "ANY_PERCENT", 1, h, 83900, false, kSimulationVersion + 1))));

    TasHistoryStore store(freshDir("files"));
    const Json listed = entry("sylvanox_01", "ANY_PERCENT", 4, h, 73250);
    CHECK(store.readList({{"history", Json::array({Json{{"level_id", "sylvanox_01"}, {"category", "ANY_PERCENT"}, {"revisions", Json::array({listed})}}})}},
                         "https://srv"));
    const TasOnlineEntry e = parsed(listed);
    TasRecord r = record("sylvanox_01", RunCategory::AnyPercent, h, 73250);
    r.replay = TasHistoryStore::replayName(e);
    CHECK(r.replay == "ANY_PERCENT.4.cprz");
    CHECK(TasHistoryStore::writeFiles(store.recordPath(e), r, "CPRZ"));
    CHECK(store.recordPath(e).filename() == "ANY_PERCENT.4.json");
    CHECK(!store.verified(e));  // no verdict yet: never shown
    store.noteVerified(e);
    auto v = store.verified(e);
    CHECK(v.has_value() && v->sourceRoot == store.dir() && fs::is_regular_file(tasReplayPath(*v, store.dir())));
    // A record that does not say what the list says: not that revision.
    TasOnlineEntry lie = e;
    lie.timeMs -= 1;
    CHECK(!store.verified(lie));
}

// A revision is played again before it is kept, as the current run is: a machine's run of sylvanox_01 as a
// revision is verified, the same replay claiming a faster time is refused (and remembered).
// (2.112: the run of the tests, tests/TasFixtures.h's — the run shipped in data/tas is of the simulation 21.)
TEST_CASE("tas history: a downloaded revision is played again on the verifier's thread; one that does not reproduce is refused") {
    ContentDatabase content;
    content.reload();
    LevelFingerprints fps;
    auto shipped = test::tasFixture(content, fps);
    if (!shipped) return;
    auto replay = loadTasReplay(*shipped);
    CHECK(replay.has_value());
    if (!replay) return;
    TasHistoryStore store(freshDir("verify"));
    TasVerifier verifier;
    auto check = [&](const TasRecord& rec, const ReplayData& rep, int revision) {
        const std::vector<uint8_t> bytes = rep.encode();
        const std::string replayBytes(bytes.begin(), bytes.end());
        const std::string recordText = rec.toJson().dump(1);
        Json listed = entry(rec.levelId, categoryId(rec.category), revision, rec.levelHash, rec.timeMs);
        listed["record_sha256"] = Sha256::hex(recordText);
        listed["replay_sha256"] = Sha256::hex(replayBytes);
        listed["record_size"] = recordText.size();
        listed["replay_size"] = replayBytes.size();
        const TasOnlineEntry e = parsed(listed);
        auto read = TasOnlineStore::readDownload(e, recordText, replayBytes);
        CHECK(read.has_value());
        if (!read) return false;
        read->replay = TasHistoryStore::replayName(e);
        TasVerifier::Job job;
        job.entry = e;
        job.record = *read;
        job.recordText = recordText;
        job.replayBytes = replayBytes;
        job.userDir = Paths::userDir();
        verifier.submit(std::move(job));
        std::vector<TasVerifier::Result> results;
        for (int i = 0; i < 600 && results.empty(); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            results = verifier.poll();
        }
        CHECK(results.size() == 1);
        if (results.empty()) return false;
        TasVerifier::Result& res = results.front();
        if (res.check.ok) {
            CHECK(TasHistoryStore::writeFiles(store.recordPath(e), res.record, res.replayBytes));
            store.noteVerified(e);
        } else {
            store.noteRefused(e, res.check.why);
        }
        return res.check.ok;
    };
    TasRecord lie = *shipped;
    lie.timeMs -= 500;
    ReplayData lying = *replay;
    lying.durationMs = static_cast<uint32_t>(lie.timeMs);
    CHECK(!check(lie, lying, 2));
    CHECK(check(*shipped, *replay, 1));
    // The verified one is there (its replay next to it); the lying one only remembered, without files.
    std::error_code ec;
    CHECK(fs::is_regular_file(store.dir() / "sylvanox_01" / "ANY_PERCENT.1.cprz", ec));
    CHECK(fs::is_regular_file(store.dir() / "sylvanox_01" / "ANY_PERCENT.1.json", ec));
    CHECK(!fs::exists(store.dir() / "sylvanox_01" / "ANY_PERCENT.2.json", ec));
}

TEST_CASE("tas history: each revision as the screens see it, and every screen of the history drawn without overlap") {
    layoutOk = true;
    for (int size = 0; size < 2; ++size)
        for (Language lang : {Language::French, Language::English}) {
            const char* where = size ? (lang == Language::French ? "1920x1080 fr" : "1920x1080 en") : (lang == Language::French ? "1280x720 fr" : "1280x720 en");
            RootGuard guard;
            Rig rig(size ? 1920 : 1280, size ? 1080 : 720, lang);
            GameServices& g = *rig.g;
            const LevelFingerprint* fp = g.online.fingerprints().get(g.content, kLevel);
            CHECK(fp != nullptr);
            if (!fp) return;
            const std::string hash = fp->hash;
            install(Paths::userDir() / "tas_history_shipped", hash);
            g.tasHistory.start(freshDir("screens"), false);
            TasHistoryStore& store = g.tasHistory.store();
            // ANY%: n°1 of an older version of the level, n°2 the shipped run (same version and time), n°3 verified
            // here, n°4 refused, n°5 not downloaded yet, n°6 the current one, verified. NO DEATH: n°1, the shipped run.
            const std::string old(64, 'c');
            Json any = Json::array({entry(kLevel, "ANY_PERCENT", 6, hash, 57000, true, kSimulationVersion, '6'),
                                    entry(kLevel, "ANY_PERCENT", 5, hash, 58000, false, kSimulationVersion, '5'),
                                    entry(kLevel, "ANY_PERCENT", 4, hash, 58500, false, kSimulationVersion, '4'),
                                    entry(kLevel, "ANY_PERCENT", 3, hash, 59000, false, kSimulationVersion, '3'),
                                    entry(kLevel, "ANY_PERCENT", 2, hash, 60000, false, kSimulationVersion, '2'),
                                    entry(kLevel, "ANY_PERCENT", 1, old, 70000, false, kSimulationVersion, '1', 0)});
            Json list = {{"history", Json::array({Json{{"level_id", kLevel}, {"category", "ANY_PERCENT"}, {"total", 6}, {"revisions", any}},
                                                  Json{{"level_id", kLevel},
                                                       {"category", "NO_DEATH"},
                                                       {"total", 1},
                                                       {"revisions", Json::array({entry(kLevel, "NO_DEATH", 1, hash, 60000, true)})}}})}};
            g.tasHistory.onList(list, g.online.config().serverUrl);
            verifiedRevision(store, any[0], hash);
            verifiedRevision(store, any[3], hash);
            store.noteRefused(parsed(any[2]), "le replay se désynchronise au pas 3744");
            g.tasHistory.update(true);  // a new generation: the screens read it again

            const auto& revs = tas::revisions(g, kLevel, RunCategory::AnyPercent);
            CHECK(revs.size() == 6);
            if (revs.size() != 6) return;
            using S = tas::Revision::State;
            CHECK(revs[0].number == 6 && revs[0].playable() && revs[0].current && revs[0].stateText() == "actuel");
            CHECK(revs[1].number == 5 && revs[1].state == S::Pending && revs[1].waitsOnline);
            CHECK(revs[2].number == 4 && revs[2].state == S::Refused && !revs[2].playable());
            CHECK(revs[3].number == 3 && revs[3].playable() && revs[3].run->sourceRoot == store.dir());
            CHECK(revs[4].number == 2 && revs[4].playable() && revs[4].run->sourceRoot == Paths::userDir() / "tas_history_shipped");  // the shipped run
            CHECK(revs[5].number == 1 && revs[5].state == S::OtherLevel && revs[5].stateText() == "ancienne version du niveau : non rejouable");
            CHECK(revs[0].hasGain && revs[0].gainMs == 1000);  // 58,000 → 57,000
            CHECK(revs[3].hasGain && revs[3].gainMs == 1000);
            CHECK(!revs[4].hasGain);  // the first of its version (n°1 is of another one)
            CHECK(revs[0].label() == "TAS n°6 · 57,000 s · 29/11");
            CHECK(revs[0].ghost().meta.label == "TAS n°6" && revs[0].ghost().meta.source == "tas");
            CHECK(revs[0].key() == "tas:ANY_PERCENT:6");
            CHECK(tas::revisionByKey(g, kLevel, "tas:ANY_PERCENT:3") == &revs[3]);
            CHECK(tas::revisionByKey(g, kLevel, "tas:ANY_PERCENT:x") == nullptr);
            // NO DEATH: its n°1 is the shipped run; 100 %: no history, the shipped run alone (« TAS »).
            const auto& nd = tas::revisions(g, kLevel, RunCategory::NoDeath);
            CHECK(nd.size() == 1 && nd.front().number == 1 && nd.front().playable() && nd.front().current);
            const auto& full = tas::revisions(g, kLevel, RunCategory::HundredPercent);
            CHECK(full.size() == 1 && full.front().number == 0 && full.front().shipped && full.front().name() == "TAS");
            CHECK(tas::playableRevisions(g, kLevel).size() == 5);
            // The catalog's TAS (the shipped one) is n°2.
            const tas::TasRun* t = tas::catalog().tasFor(g, kLevel, RunCategory::AnyPercent);
            CHECK(t && tas::revisionOf(g, *t) && tas::revisionOf(g, *t)->number == 2);
            // The viewer's reference: a revision played here, never one that is not.
            auto ref = replaygap::prepareTas(g, kLevel, hash, "ANY_PERCENT", 3);
            CHECK(ref.missing.empty() && ref.file == revs[3].run->replayFile && ref.meta.label.rfind("TAS n°3", 0) == 0);
            CHECK(!replaygap::prepareTas(g, kLevel, hash, "ANY_PERCENT", 4).missing.empty());
            CHECK(!replaygap::prepareTas(g, kLevel, hash, "ANY_PERCENT", 1).missing.empty());

            if (lang == Language::English) i18n::startAudit();
            rig.app.pushScene(makeMainMenu(g));
            rig.app.runFrames(2);
            // « Historique des TAS », from the sheet, each category.
            for (RunCategory c : {RunCategory::AnyPercent, RunCategory::NoDeath, RunCategory::HundredPercent}) {
                CHECK(tasui::openHistory(g, kLevel, c));
                rig.app.runFrames(4);
                checkPieces("history", where);
                CHECK(g.ui.navigable("tashist/watch0") && g.ui.navigable("tashist/cmp0") && g.ui.navigable("tashist/back"));
                rig.app.popScene();
                rig.app.runFrames(1);
            }
            CHECK(tasui::openSheet(g, kLevel, RunCategory::AnyPercent));
            rig.app.runFrames(4);
            CHECK(g.ui.navigable("tassheet/history"));
            checkPieces("sheet", where);
            rig.app.popScene();
            rig.app.runFrames(1);
            // Ghost Racing: the row « TAS » (n°2 here) and a row for each other revision played here (n°6, n°3).
            {
                GhostSetupRequest req;
                req.tasCategory = "ANY_PERCENT";
                rig.app.pushScene(makeGhostSetup(g, kLevel, req));
                rig.app.runFrames(6);
                checkPieces("setup", where);
                bool r6 = false, r3 = false, r2 = false;
                for (const auto& [name, r] : tasui::pieces("setup").items) {
                    r6 = r6 || name == "row6/title";
                    r3 = r3 || name == "row3/title";
                    r2 = r2 || name == "row2/title";
                }
                CHECK(r6 && r3 && !r2);
                rig.app.popScene();
                rig.app.runFrames(1);
            }
            // « Comparer » of a revision: « Comparer deux replays », the revision and the current one chosen.
            const size_t before = rig.app.sceneCount();
            tasui::compareRevision(g, revs[3]);
            rig.app.runFrames(3);
            CHECK(rig.app.sceneCount() == before + 1 && g.ui.navigable("rcmp/go"));
            rig.app.popScene();
            rig.app.runFrames(1);
            // « Regarder »: the viewer on n°3, the level's TAS (n°2 here) as its reference.
            CHECK(tasui::watchRevision(g, tas::revisions(g, kLevel, RunCategory::AnyPercent)[3]));
            // 2.126: loaded off the main thread first (its loading screen meanwhile).
            for (int i = 0; i < 1500 && !g.ui.navigable("gap/tas"); ++i) {
                rig.app.runFrames(1);
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            CHECK(g.ui.navigable("gap/tas"));
            rig.app.popScene();
            rig.app.runFrames(1);
            // Not playable here: never watched.
            CHECK(!tasui::watchRevision(g, tas::revisions(g, kLevel, RunCategory::AnyPercent)[5]));
            if (lang == Language::English) {
                // Nothing left in French.
                std::vector<i18n::AuditFinding> wrong = i18n::auditFindings();
                for (size_t i = 0; i < wrong.size() && i < 30; ++i)
                    std::fprintf(stderr, "  %s [%s] %s -> %s\n", where, wrong[i].reason.c_str(), wrong[i].text.c_str(), wrong[i].shown.c_str());
                layoutOk = layoutOk && wrong.empty();
                i18n::stopAudit();
            }
            for (size_t k = rig.app.sceneCount(); k > 0; --k) rig.app.popScene();
            rig.app.runFrames(1);
            std::error_code ec;
            fs::remove_all(Paths::userDir() / "tas_history_shipped", ec);
        }
    CHECK(layoutOk);
}
