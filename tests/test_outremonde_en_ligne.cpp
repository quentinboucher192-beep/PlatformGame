// 2.216: L'Outremonde updated without a new installer (docs/online/OUTREMONDE_EN_LIGNE.md): a revision is kept only
// whole and checked, played only by the game it was made for, and the files it does not hold stay the installed ones.

#include <chrono>

#include "engine/core/FileUtil.h"
#include "game/online/OutremondeWorld.h"
#include "game/outremonde/Outremonde.h"
#include "packaging/Sha256.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
fs::path freshDir() {
    fs::path p = fs::temp_directory_path() / ("cosmic_om_monde_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(p);
    return p;
}

OutremondeWorldRevision revisionOf(int n, const std::map<std::string, std::string>& files, const std::string& jeu = "2.216.0", int sim = 37) {
    OutremondeWorldRevision r;
    r.revision = n;
    r.jeu = jeu;
    r.simulation = sim;
    for (const auto& [name, bytes] : files) r.files.push_back({name, Sha256::hex(bytes), static_cast<int64_t>(bytes.size())});
    return r;
}
}  // namespace

TEST_CASE("Outremonde en ligne: a revision is kept only whole and checked, and played only by the game it was made for") {
    const fs::path dir = freshDir();
    OutremondeWorldStore store(dir);
    const std::map<std::string, std::string> files = {{"monde.json", R"({"fichiers":[]})"}, {"outremonde.json", R"({"a":1})"}};
    const auto r1 = revisionOf(3, files);

    // The manifest as the server sends it ({monde: …}), and its refusals.
    const auto parsed = OutremondeWorldRevision::parse(Json{{"monde", r1.toJson()}});
    REQUIRE(parsed.has_value());
    CHECK(parsed->revision == 3);
    CHECK(parsed->files.size() == 2);
    CHECK(!OutremondeWorldRevision::parse(Json{{"monde", nullptr}}));
    Json noIndex = r1.toJson();
    noIndex["files"].erase(0);  // « monde.json » first (std::map order)
    CHECK(!OutremondeWorldRevision::parse(noIndex));
    Json climbing = r1.toJson();
    climbing["files"][1]["name"] = "../saves.json";
    CHECK(!OutremondeWorldRevision::parse(climbing));

    // Nothing kept: the installed world.
    CHECK(store.folderFor("2.216.0", 37).empty());
    CHECK(store.wants(r1, "2.216.0", 37));
    CHECK(!store.wants(r1, "2.217.0", 37));  // another game
    CHECK(!store.wants(r1, "2.216.0", 38));  // other rules

    // A file changed on the way, or one missing: nothing written.
    auto changed = files;
    changed["outremonde.json"] = R"({"a":2})";
    std::string why;
    CHECK(!store.keep(r1, changed, &why));
    CHECK(why.find("SHA-256") != std::string::npos);
    CHECK(!store.keep(r1, {{"monde.json", files.at("monde.json")}}, &why));
    CHECK(!FileUtil::exists(dir / "actif.json"));
    // Not JSON (its digest right): refused too.
    const auto notJson = revisionOf(3, {{"monde.json", "pas du json"}});
    CHECK(!store.keep(notJson, {{"monde.json", "pas du json"}}, &why));

    // Whole and checked: kept, played by this game only.
    REQUIRE(store.keep(r1, files, &why));
    CHECK(store.folderFor("2.216.0", 37) == dir / "r3");
    CHECK(store.folderFor("2.217.0", 37).empty());
    CHECK(!store.wants(r1, "2.216.0", 37));  // already there
    CHECK(store.wants(revisionOf(4, files), "2.216.0", 37));

    // A newer one replaces it, and the older folder goes.
    REQUIRE(store.keep(revisionOf(4, files), files, &why));
    CHECK(store.folderFor("2.216.0", 37) == dir / "r4");
    CHECK(!fs::exists(dir / "r3"));

    // A file of it damaged on the disk (another size): the installed world again.
    FileUtil::writeTextAtomic(dir / "r4" / "outremonde.json", "{}");
    CHECK(store.folderFor("2.216.0", 37).empty());
    fs::remove_all(dir);
}

TEST_CASE("Outremonde en ligne: the downloaded folder serves the files it holds, the installed world the others") {
    const fs::path dir = freshDir();
    FileUtil::writeTextAtomic(dir / "monde.json", "{}");
    outremonde::setFolder(dir);
    CHECK(outremonde::fileOf("outremonde/monde.json") == dir / "monde.json");
    CHECK(outremonde::fileOf("outremonde/profondeurs.json") == Paths::dataDir() / "outremonde/profondeurs.json");
    CHECK(outremonde::fileOf("levels/x.json") == Paths::dataDir() / "levels/x.json");  // never outside « outremonde/ »
    outremonde::setFolder({});
    CHECK(outremonde::fileOf("outremonde/monde.json") == Paths::dataDir() / "outremonde/monde.json");
    fs::remove_all(dir);
}
