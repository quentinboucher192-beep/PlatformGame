// Campaign revisions published online by an administrator (2.45): a downloaded revision is
// played instead of the bundled level (content, fingerprint, offline after a restart), only
// once its SHA-256, its id, its revision number and its ranked fingerprint in this game are
// the server's; a broken or unknown file falls back to the bundled level; a challenge finds
// the revision it was drawn on; the campaign steps (seals, stations, rating) run on one level.

#include <algorithm>
#include "CosmicVersion.h"
#include <chrono>
#include <cstdio>
#include <set>

#include "engine/core/FileUtil.h"
#include "game/content/ContentDatabase.h"
#include "game/levels/CampaignPipeline.h"
#include "game/levels/LevelAnalyzer.h"
#include "game/online/CampaignRevisions.h"
#include "game/online/LevelFingerprint.h"
#include "game/progression/NewsCenter.h"
#include "game/records/Records.h"
#include "packaging/Sha256.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {

const char* kLevel = "aethra_01";
const char* kServer = "https://cosmic.test";

fs::path tempDir(const std::string& name) {
    fs::path p = fs::temp_directory_path() /
                 ("cosmic_campaign_" + name + "_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(p);
    return p;
}

struct Revision {
    CampaignRevisionFile file;
    std::string text;
};

/// A revision of kLevel as an administrator's game publishes it: the bundled level renamed,
/// a decor moved, at `version`.
Revision makeRevision(const ContentDatabase& content, int version, const std::string& name = "Nom publié en ligne") {
    auto level = content.loadLevel(kLevel);
    CHECK(level.has_value());
    level->name = name;
    level->metadata["revision"] = version;
    Revision r;
    r.text = level->toJson().dump(1) + "\n";
    r.file.levelId = kLevel;
    r.file.version = version;
    r.file.contentHash = CampaignRevisionStore::rankedHashOf(content, r.text);
    r.file.sha256 = Sha256::hex(r.text);
    r.file.size = static_cast<int64_t>(r.text.size());
    r.file.minGameVersion = "2.45.0";
    r.file.path = "/api/v1/campaign/levels/" + std::string(kLevel) + "/revisions/" + std::to_string(version) + "/file";
    CHECK(r.file.contentHash.size() == 64);
    return r;
}

Json fileJson(const CampaignRevisionFile& f) {
    return {{"version", f.version}, {"content_hash", f.contentHash}, {"sha256", f.sha256}, {"size", f.size},
            {"min_game_version", f.minGameVersion}, {"path", f.path}};
}

/// GET /campaign/revisions with kLevel at `current` (and `pinned` revisions a challenge plays).
Json manifest(const Revision& current, int maxVersion, const std::vector<const Revision*>& pinned = {}) {
    Json pins = Json::array();
    for (const Revision* p : pinned) pins.push_back(fileJson(p->file));
    return {{"format", "cosmic.campaign_revisions"},
            {"levels",
             {{{"level_id", kLevel},
               {"version", current.file.version},
               {"content_hash", current.file.contentHash},
               {"max_version", maxVersion},
               {"min_game_version", current.file.minGameVersion},
               {"file", fileJson(current.file)},
               {"rating", {{"version", 2}, {"score", 3.5}}},
               {"pinned", pins}}}}};
}

int bundledRevision(const ContentDatabase& content) { return CampaignRevisionStore::revisionOf(content.bundledLevelPath(kLevel)); }

}  // namespace

TEST_CASE("Campaign revisions: a downloaded revision is played instead of the bundled level, offline too") {
    ContentDatabase content;
    content.reload();
    const fs::path bundled = content.level(kLevel)->path;
    const std::string bundledName = content.level(kLevel)->name;
    const int v = bundledRevision(content) + 1;
    Revision rev = makeRevision(content, v);
    fs::path dir = tempDir("play");

    CampaignRevisionStore store(dir);
    store.load();
    auto todo = store.applyManifest(manifest(rev, v), kServer, content, "2.45.0");
    CHECK(todo.size() == 1);
    CHECK(todo[0].version == v && todo[0].sha256 == rev.file.sha256);
    std::string err;
    CHECK(store.install(content, todo[0], rev.text, &err));
    CHECK(err.empty());
    CHECK(store.save());
    // Nothing more to download once it is there.
    CHECK(store.applyManifest(manifest(rev, v), kServer, content, "2.45.0").empty());

    auto files = store.currentFiles(content, kServer, "2.45.0");
    CHECK(files.size() == 1 && files.count(kLevel));
    CHECK(content.setCampaignRevision(kLevel, files[kLevel]));
    CHECK(content.level(kLevel)->name == "Nom publié en ligne");
    CHECK(content.level(kLevel)->source == ContentSource::Builtin);
    CHECK(content.bundledLevelPath(kLevel) == bundled);
    auto played = content.loadLevel(kLevel);
    CHECK(played && played->name == "Nom publié en ligne");
    LevelFingerprints fps;
    const LevelFingerprint* fp = fps.get(content, kLevel);
    CHECK(fp && fp->hash == rev.file.contentHash && fp->version == v);
    // Kept across a reload of the content.
    content.reload();
    CHECK(content.level(kLevel)->path == files[kLevel]);
    // The rating of the publisher's game comes with it.
    const Json* rating = store.ratingOf(kLevel);
    CHECK(rating && jget<double>(*rating, "score", 0.0) == 3.5);

    // A restart without network: the last revision downloaded keeps working.
    CampaignRevisionStore offline(dir);
    offline.load();
    auto again = offline.currentFiles(content, kServer, "2.45.0");
    CHECK(again.size() == 1 && again[kLevel] == files[kLevel]);
    // Another server's revisions are never played.
    CHECK(offline.currentFiles(content, "https://autre.test", "2.45.0").empty());

    // A challenge drawn on the bundled revision still finds it; the downloaded one too.
    std::string bundledHash = CampaignRevisionStore::rankedHashOf(content, *FileUtil::readText(bundled));
    CHECK(offline.fileFor(content, kLevel, bundledHash) == bundled);
    CHECK(offline.fileFor(content, kLevel, rev.file.contentHash) == files[kLevel]);
    CHECK(!offline.fileFor(content, kLevel, std::string(64, 'a')));

    // Back to the bundled level.
    CHECK(content.setCampaignRevision(kLevel, {}));
    CHECK(content.level(kLevel)->path == bundled && content.level(kLevel)->name == bundledName);
    CHECK(content.level(kLevel)->bundledPath.empty());
    content.reload();
    CHECK(content.level(kLevel)->path == bundled);
    fs::remove_all(dir);
}

TEST_CASE("Campaign revisions: the hashes are checked, a broken or unknown file falls back to the bundled level") {
    ContentDatabase content;
    content.reload();
    const fs::path bundled = content.level(kLevel)->path;
    const int v = bundledRevision(content) + 1;
    Revision rev = makeRevision(content, v);
    fs::path dir = tempDir("hash");
    CampaignRevisionStore store(dir);
    std::string err;

    // Bytes that are not the server's file.
    CHECK(!store.install(content, rev.file, rev.text + " ", &err));
    CHECK(err.find("SHA-256") != std::string::npos);
    // The server's bytes but another fingerprint than announced (made for another game).
    CampaignRevisionFile wrongHash = rev.file;
    wrongHash.contentHash = std::string(64, 'b');
    CHECK(!store.install(content, wrongHash, rev.text, &err));
    CHECK(err.find("empreinte") != std::string::npos);
    // A revision number that is not the one announced.
    CampaignRevisionFile wrongVersion = rev.file;
    wrongVersion.version = v + 5;
    CHECK(!store.install(content, wrongVersion, rev.text, &err));
    // Not a level, or another level.
    std::string junk = "{ pas un niveau";
    CampaignRevisionFile broken = rev.file;
    broken.sha256 = Sha256::hex(junk);
    CHECK(!store.install(content, broken, junk, &err));
    Json other = Json::parse(rev.text);
    other["id"] = "aethra_02";
    std::string otherText = other.dump(1);
    CampaignRevisionFile otherFile = rev.file;
    otherFile.sha256 = Sha256::hex(otherText);
    CHECK(!store.install(content, otherFile, otherText, &err));
    CHECK(!FileUtil::exists(dir / (std::string(kLevel) + "-" + std::to_string(v + 5) + ".json")));

    // Installed, then damaged on disk: the bundled level is played again.
    store.applyManifest(manifest(rev, v), kServer, content, "2.45.0");
    CHECK(store.install(content, rev.file, rev.text, &err));
    store.save();
    auto files = store.currentFiles(content, kServer, "2.45.0");
    CHECK(files.size() == 1);
    CHECK(FileUtil::writeTextAtomic(files[kLevel], rev.text + "triché"));
    CHECK(store.currentFiles(content, kServer, "2.45.0").empty());
    // A file that is not a level of that id is never used by the content either.
    fs::path fake = dir / "fake.json";
    FileUtil::writeTextAtomic(fake, otherText);
    CHECK(!content.setCampaignRevision(kLevel, fake));
    CHECK(content.level(kLevel)->path == bundled);
    CHECK(!content.setCampaignRevision("no_such_level", fake));
    fs::remove_all(dir);
}

TEST_CASE("Campaign revisions: what the game downloads (newer game, newer bundled level, pinned, other hosts)") {
    ContentDatabase content;
    content.reload();
    const int bundled = bundledRevision(content);
    Revision rev = makeRevision(content, bundled + 1);
    Revision older = makeRevision(content, bundled + 2, "Révision d'un défi");
    Revision current = makeRevision(content, bundled + 3, "Révision actuelle");
    fs::path dir = tempDir("manifest");
    CampaignRevisionStore store(dir);

    // Made with a newer game: skipped.
    Revision future = rev;
    future.file.minGameVersion = "99.0.0";
    CHECK(store.applyManifest(manifest(future, bundled + 1), kServer, content, "2.45.0").empty());
    // The bundled level is newer than every revision the server knows: kept.
    CHECK(store.applyManifest(manifest(rev, bundled - 1), kServer, content, "2.45.0").empty());
    // A download path on another host is refused.
    Revision elsewhere = rev;
    elsewhere.file.path = "https://ailleurs.example/level.json";
    CHECK(store.applyManifest(manifest(elsewhere, bundled + 1), kServer, content, "2.45.0").empty());
    // A level this game does not have is ignored.
    Json unknown = manifest(rev, bundled + 1);
    unknown["levels"][0]["level_id"] = "niveau_inconnu";
    CHECK(store.applyManifest(unknown, kServer, content, "2.45.0").empty());

    // The current revision and the one a challenge still plays are both downloaded and kept.
    auto todo = store.applyManifest(manifest(current, bundled + 3, {&older}), kServer, content, "2.45.0");
    CHECK(todo.size() == 2);
    std::string err;
    CHECK(store.install(content, current.file, current.text, &err));
    CHECK(store.install(content, older.file, older.text, &err));
    CHECK(store.prune() == 0);
    CHECK(store.fileFor(content, kLevel, older.file.contentHash).has_value());
    // The challenge is over (no longer pinned): its revision is removed, the current one stays.
    store.applyManifest(manifest(current, bundled + 3), kServer, content, "2.45.0");
    CHECK(store.prune() == 1);
    CHECK(!store.fileFor(content, kLevel, older.file.contentHash).has_value());
    CHECK(store.currentFiles(content, kServer, "2.45.0").size() == 1);
    fs::remove_all(dir);
}

TEST_CASE("Campaign revisions: the campaign steps (seals, power stations, rating) on one edited level") {
    ContentDatabase content;
    content.reload();
    auto level = content.loadLevel(kLevel);
    CHECK(level && level->powerSlots() > 0);
    // What --plan-stations computes for this level without its stations, and the gates
    // --seal-levels finds.
    LevelData bare = *level;
    bare.objects.erase(std::remove_if(bare.objects.begin(), bare.objects.end(),
                                      [](const LevelObject& o) {
                                          return (o.type == "power_unlock" && o.prop<bool>("station", false)) || o.id.rfind("station_sign_", 0) == 0;
                                      }),
                       bare.objects.end());
    const auto plan = planPowerStations(bare, content);
    const auto gates = suggestGates(*level, analyzeLevel(*level, content));
    CampaignPipelineReport rep;
    LevelData out = prepareCampaignRevision(*level, content, 42, &rep);
    CHECK(jget<int>(out.metadata, "revision", 0) == 42);
    CHECK(rep.rating.score > 0.0f && rep.rating.score <= 5.0f);
    CHECK(rep.gatesAdded <= static_cast<int>(gates.size()));
    // The stations of the plan replace those of before, each with its sign and tablets.
    CHECK(rep.stationsRemoved > 0);
    if (rep.gatesAdded == 0) CHECK(rep.stations == static_cast<int>(plan.size()));
    int signs = 0, tablets = 0;
    for (const auto& o : out.objects) {
        if (o.type == "sign" && o.id.rfind("station_sign_", 0) == 0) ++signs;
        if (o.type == "power_unlock" && o.prop<bool>("station", false)) ++tablets;
    }
    CHECK(signs == rep.stations && tablets == rep.tablets && rep.stations > 0);
    std::set<std::string> ids;
    for (const auto& o : out.objects) CHECK(ids.insert(o.id).second);
    // A second pass on the prepared level adds no gate and places the same stations.
    CampaignPipelineReport rep2;
    LevelData twice = prepareCampaignRevision(out, content, 42, &rep2);
    CHECK(rep2.gatesAdded == 0 && rep2.stations == rep.stations && rep2.tablets == rep.tablets);
    CHECK(twice.objects.size() == out.objects.size());
    CHECK(twice.toJson().dump() == out.toJson().dump());
    // 2.165: a tablet deleted by hand in the editor (kStationsByHand) stays deleted at the next publication.
    LevelData edited = out;
    auto tablet = std::find_if(edited.objects.begin(), edited.objects.end(),
                               [](const LevelObject& o) { return o.type == "power_unlock" && o.prop<bool>("station", false); });
    CHECK(tablet != edited.objects.end());
    edited.objects.erase(tablet);
    CHECK(powerStationObjects(edited.toJson()) != powerStationObjects(out.toJson()));
    edited.metadata[kStationsByHand] = true;
    CampaignPipelineReport rep3;
    LevelData kept = prepareCampaignRevision(edited, content, 43, &rep3);
    CHECK(rep3.stationsKept && rep3.tablets == rep.tablets - 1 && rep3.stationsRemoved == 0);
    CHECK(powerStationObjects(kept.toJson()) == powerStationObjects(edited.toJson()));
    // Selecting an object in the editor fills in its default properties: not a change by hand.
    LevelData selected = out;
    for (auto& o : selected.objects) o.props["collision"] = true;
    CHECK(powerStationObjects(selected.toJson()) == powerStationObjects(out.toJson()));
    CHECK(sealObjects(selected.toJson()) == sealObjects(out.toJson()));
    // The same for the seals: with kSealsByHand none is added, even where the analyser wants a gate.
    LevelData unsealed = out;
    unsealed.objects.erase(std::remove_if(unsealed.objects.begin(), unsealed.objects.end(),
                                          [](const LevelObject& o) { return o.type == "solid" && o.prop<bool>("seal", false); }),
                           unsealed.objects.end());
    unsealed.metadata[kSealsByHand] = true;
    CampaignPipelineReport rep4;
    LevelData noSeal = prepareCampaignRevision(unsealed, content, 44, &rep4);
    CHECK(rep4.sealsKept && rep4.gatesAdded == 0 && sealObjects(noSeal.toJson()).empty());
    if (!sealObjects(out.toJson()).empty()) {  // without the mark, the gates the analyser wants come back
        unsealed.metadata.erase(kSealsByHand);
        CampaignPipelineReport rep5;
        prepareCampaignRevision(unsealed, content, 44, &rep5);
        CHECK(rep5.gatesAdded > 0);
    }
    // The fingerprint follows the revision number (a new hash for every revision).
    auto a = fingerprintRankedLevel(content, out.toJson());
    Json j = out.toJson();
    j["metadata"]["revision"] = 43;
    auto b = fingerprintRankedLevel(content, j);
    CHECK(a && b && a->hash != b->hash && a->version == 42 && b->version == 43);
}

TEST_CASE("Campaign revisions: the manifest names the first game of its generation of fingerprints") {
    // server/src/levelRegistration.mjs replaces a current revision made by an older game: no game of
    // this generation can play it (2.112 on staging: revisions of 2.46 left current, every game
    // playing its own file). The first game of the generation is a version, never newer than this one.
    const std::string since = kRankingGenerationSince;
    int a = -1, b = -1, c = -1;
    char tail = 0;
    CHECK(std::sscanf(since.c_str(), "%d.%d.%d%c", &a, &b, &c, &tail) == 3 && a >= 2 && b >= 0 && c >= 0);
    CHECK(!versionNewer(since, COSMIC_VERSION_STRING));
    CHECK(kRankingGeneration == 9 && since == "2.112.0");  // bumped together
    // The fields --online-manifest writes next to the levels (an empty content: no level to print).
    ContentDatabase empty;
    Json m = buildOnlineManifest(empty);
    CHECK(jstr(m, "format") == "cosmic.online_manifest" && jget<int>(m, "ranking_generation", 0) == kRankingGeneration);
    CHECK(jstr(m, "ranking_since") == since && jstr(m, "game_version") == COSMIC_VERSION_STRING);
}

TEST_CASE("campaign (2.158): before every boss, a ranged attack is carried from the start or offered by a tablet") {
    ContentDatabase content;
    content.reload();
    const std::set<std::string> ranged = {"wave", "charge_shot", "boomerang", "boomerang_charge", "plasma_bomb"};
    int bosses = 0;
    for (const LevelEntry* e : content.levels()) {
        if (e->source != ContentSource::Builtin) continue;
        auto level = content.loadLevel(e->id);
        if (!level || level->powerSlots() <= 0) continue;
        bool start = false;
        for (const auto& p : level->startPowers) start = start || ranged.count(p) > 0;
        for (const auto& b : level->objects) {
            if (b.type != "enemy" || !b.prop<bool>("boss", false)) continue;
            ++bosses;
            bool offered = start;
            for (const auto& o : level->objects)
                offered = offered || (o.type == "power_unlock" && ranged.count(o.propStr("power", "dash")) && o.rect.x < b.rect.x);
            if (!offered) std::printf("  %s : %s sans attaque à distance\n", e->id.c_str(), b.propStr("enemy").c_str());
            CHECK(offered);
        }
    }
    CHECK(bosses >= 30);
}

TEST_CASE("campaign (2.166): medal times published apart: the level gets them, its fingerprints stay, the medals follow") {
    ContentDatabase content;
    content.reload();
    auto file = FileUtil::loadJson(content.level(kLevel)->path);
    CHECK(file.has_value());
    const std::string hash = fingerprintRankedLevel(content, *file)->hash;
    Json level = {{"level_id", kLevel}, {"version", 1}, {"content_hash", hash}, {"max_version", 1}, {"min_game_version", "2.45.0"},
                  {"file", nullptr},     {"pinned", Json::array()},
                  // Never trusted as sent: a silver beyond a day, a platinum over 100 % of the collectibles.
                  {"medals", {{"silver", {{"maxTime", 999999}}}, {"gold", {{"maxTime", 100}}}, {"platinum", {{"maxTime", 50}, {"maxDeaths", 0}, {"minCollectiblesPercent", 250}}}}}};
    CampaignRevisionStore store(tempDir("medals"));
    store.load();
    store.applyManifest({{"format", "cosmic.campaign_revisions"}, {"levels", Json::array({level})}}, kServer, content, "2.166.0");
    std::string forHash;
    const Json* medals = store.medalsOf(kLevel, &forHash);
    CHECK(medals != nullptr);
    if (!medals) return;
    CHECK(forHash == hash);
    CHECK(jget<float>((*medals)["silver"], "maxTime", 0.0f) == 86400.0f);
    CHECK(jget<int>((*medals)["platinum"], "minCollectiblesPercent", 0) == 100);
    CHECK((*medals)["bronze"] == Json::object());

    // The level loaded has them; its file, its gameplay and ranked fingerprints stay (same records, same TAS).
    auto before = content.loadLevel(kLevel);
    content.setMedalTimes(kLevel, *medals);
    auto after = content.loadLevel(kLevel);
    CHECK(before.has_value() && after.has_value());
    if (!before || !after) return;
    CHECK(after->medals[2].maxTime == 100.0f);
    CHECK(after->medals[3].maxDeaths == 0);
    CHECK(fingerprintGameplay(content, *after) == fingerprintGameplay(content, *before));
    CHECK(fingerprintRankedLevel(content, *FileUtil::loadJson(content.level(kLevel)->path))->hash == hash);

    // A gold won under looser times is silver under these (2 minutes > 100 s): the run kept and the best medal follow.
    RecordsManager records;
    RunResult run;
    run.levelId = kLevel;
    run.completed = true;
    run.time = 120.0f;
    run.collectibles = run.totalCollectibles = 10;
    run.medal = Medal::Gold;
    run.date = "2026-12-17";
    records.submit(run);
    CHECK(records.get(kLevel)->bestMedal == Medal::Gold);
    CHECK(records.reevaluateMedals(*after));
    CHECK(records.get(kLevel)->bestMedal == Medal::Silver);
    CHECK(records.get(kLevel)->leaderboard.at(0).medal == Medal::Silver);
    CHECK(!records.reevaluateMedals(*after));  // nothing more to change

    // Back to the times of its file.
    content.setMedalTimes(kLevel, Json());
    CHECK(content.loadLevel(kLevel)->medals[2].maxTime == before->medals[2].maxTime);
    CHECK(content.medalTimes(kLevel).is_null());
}

TEST_CASE("Campaign revisions: the resynchronisation (stamp changed live, back online, periodic reading)") {
    CampaignResync r;
    const float frame = 1.0f / 60.0f;
    // The first stamp seen is the one the reading at start already covered: nothing.
    CHECK(!r.due(frame, true, false, true, "1.0.0.0.", false));
    // A publication (the stamp changes): read once, after the edge cache, never twice for the same stamp.
    CHECK(!r.due(frame, true, false, true, "2.0.0.0.", false));
    CHECK(!r.due(CampaignResync::kStampDelaySeconds - 1.0f, true, false, true, "2.0.0.0.", false));
    CHECK(r.due(2.0f, true, false, true, "2.0.0.0.", false));
    CHECK(!r.due(60.0f, true, false, true, "2.0.0.0.", false));
    // A reading under way, or no network: it waits, then happens.
    CHECK(!r.due(frame, true, false, true, "3.0.0.0.", false));
    CHECK(!r.due(30.0f, true, false, true, "3.0.0.0.", true));
    CHECK(!r.due(30.0f, true, false, false, "3.0.0.0.", false));
    CHECK(r.due(frame, true, false, true, "3.0.0.0.", false));
    // Offline then back online: read at once (kept while a reading is under way).
    CHECK(!r.due(frame, false, true, true, "3.0.0.0.", false));
    CHECK(!r.due(frame, true, false, true, "3.0.0.0.", true));
    CHECK(r.due(frame, true, false, true, "3.0.0.0.", false));
    CHECK(!r.due(frame, true, false, true, "3.0.0.0.", false));
    // Without a stamp (no account, an older server): every 10 minutes; with one: every 30 minutes as a safety net.
    CampaignResync none;
    CHECK(!none.due(CampaignResync::kPollNoStampSeconds - 1.0f, true, false, true, "", false));
    CHECK(none.due(2.0f, true, false, true, "", false));
    CampaignResync with;
    CHECK(!with.due(CampaignResync::kPollNoStampSeconds + 1.0f, true, false, true, "5.0.0.0.", false));
    CHECK(with.due(CampaignResync::kPollSeconds, true, false, true, "5.0.0.0.", false));
    // After a failure: tried again two minutes later.
    with.retryIn(120.0f, true);
    CHECK(!with.due(100.0f, true, false, true, "5.0.0.0.", false));
    CHECK(with.due(21.0f, true, false, true, "5.0.0.0.", false));
}
