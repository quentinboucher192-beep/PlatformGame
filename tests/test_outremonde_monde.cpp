// L'Outremonde, grand monde, step 4 (docs/OUTREMONDE_GRAND_MONDE.md): the index of the world (data/outremonde/monde.json,
// game/outremonde/Monde.h) — it agrees with the files it names, a damaged one is refused, the game goes without it.

#include <algorithm>
#include <iterator>
#include <string>

#include "engine/core/FileUtil.h"
#include "engine/core/Paths.h"
#include "game/outremonde/Monde.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {

Json delivered() {
    const auto j = FileUtil::loadJson(Paths::dataDir() / outremonde::kMondeFile);
    CHECK(j.has_value());
    return j ? *j : Json();
}

}  // namespace

// The index is written from the files (tools/levelgen/outremonde_monde.py): a file regenerated without it is seen here.
TEST_CASE("outremonde monde: the index names every file of the world and agrees with each — place, rooms, regions, balises") {
    std::string why;
    const auto m = outremonde::Monde::fromJson(delivered(), &why);
    CHECK(m.has_value());
    if (!m) {
        std::printf("  %s\n", why.c_str());
        return;
    }
    CHECK(!m->fichiers.empty());
    CHECK(m->fichiers.front().fichier == outremonde::kLevelFile);  // where a game starts: the Seuil's file
    int rooms = 0;
    for (const outremonde::Monde::Fichier& f : m->fichiers) {
        std::string err;
        const auto level = outremonde::loadLevel(&err, f.fichier.c_str());
        CHECK(level.has_value());
        if (!level) continue;
        const std::string gap = m->ecart(f, *level);
        if (!gap.empty()) std::printf("  %s : %s — relancer tools/levelgen/outremonde_monde.py\n", f.fichier.c_str(), gap.c_str());
        CHECK(gap.empty());
        const outremonde::Layout lay = outremonde::Layout::of(*level);
        rooms += static_cast<int>(lay.rooms.size());
        // Every room is in its file's box, and the box's file is this one.
        for (const outremonde::Room& r : lay.rooms) {
            const Vec2 c = r.rect.center() + f.origine;
            CHECK(m->fichierA(c) == &f);
        }
        for (const std::string& id : f.regions) CHECK(m->fichierDe(id) != nullptr);  // a region's entry names its first file
    }
    CHECK(m->salles() == rooms);
    // The world of today (2.208, step 5): the Seuil and the Racines, then the Racines' depths below them, then (2.235)
    // the Mer de nuages below those, then (2.240) the Sables creux, the Forge noyée, the Conduits and the Lacs du dessous,
    // each below the one before — one frame (the same corner), the rock between two files in both.
    CHECK(m->fichiers.size() == 21);  // 2.243: the Lacs grow by two files below their grid (lacs_2, lacs_3); 2.244: the Clouds by three (nuages_2..4); 2.245: the Sands by three (sables_2..4); 2.246: the Forge by three (forge_2..4); 2.247: the Conduits by three (conduits_2..4)
    CHECK((m->fichiers[0].origine == Vec2{-6.0f * 1152.0f, 0.0f}));  // 2.200.0: the world grew six rooms to the left
    CHECK(m->fichiers[1].origine == m->fichiers[0].origine);
    CHECK(m->fichiers[1].rect.y == m->fichiers[0].rect.bottom() - 32.0f);
    CHECK(m->fichiers[1].regions == std::vector<std::string>{"racines"});
    CHECK(m->fichiers[2].origine == m->fichiers[0].origine);
    CHECK(m->fichiers[2].rect.y == m->fichiers[1].rect.bottom() - 32.0f);
    CHECK(m->fichiers[2].regions == std::vector<std::string>{"nuages"});
    // The index lists a region's files together, not top to bottom (2.244: nuages_2..4 lie below lacs_3): the stack by id.
    const char* const stack[] = {"nuages", "sables", "forge", "conduits", "lacs", "lacs_2", "lacs_3", "nuages_2", "nuages_3", "nuages_4",
                                 "sables_2", "sables_3", "sables_4", "forge_2", "forge_3", "forge_4",
                                 "conduits_2", "conduits_3", "conduits_4"};
    for (size_t i = 1; i < std::size(stack); ++i) {
        const auto* f = m->fichier(stack[i]);
        const auto* above = m->fichier(stack[i - 1]);
        CHECK(f != nullptr && above != nullptr);
        if (!f || !above) continue;
        CHECK(f->origine == m->fichiers[0].origine);
        CHECK(f->rect.y == above->rect.bottom() - 32.0f);
        if (i <= 4) {
            CHECK(f->regions == std::vector<std::string>{stack[i]});
            CHECK(m->fichierDe(stack[i]) == f);
        }
    }
    CHECK(m->regions.size() == 7);
    CHECK(m->fichierDe("nuages") == &m->fichiers[2]);
    CHECK(m->fichierDe("racines") == &m->fichiers[0]);
    CHECK(m->fichierDe("seuil") == &m->fichiers[0]);
    CHECK(m->fichierDe("ailleurs") == nullptr);
    CHECK(m->fichierA(m->fichiers[0].origine + Vec2{-50.0f, 10.0f}) == nullptr);
    CHECK(m->fichier("seuil") == &m->fichiers[0]);
    // What the game reads is this index.
    const outremonde::Monde read = outremonde::Monde::lire();
    CHECK(read.fichiers.size() == m->fichiers.size());
    CHECK(read.salles() == m->salles());
}

TEST_CASE("outremonde monde: a damaged or hostile index is refused whole, and the game then plays its one delivered file") {
    const Json good = delivered();
    CHECK(outremonde::Monde::fromJson(good).has_value());
    auto refused = [&](const char* what, const auto& change) {
        Json j = good;
        change(j);
        std::string why;
        const bool no = !outremonde::Monde::fromJson(j, &why).has_value();
        if (!no) std::printf("  accepté à tort : %s\n", what);
        CHECK(no);
        CHECK((no ? !why.empty() : true));
    };
    refused("not an object", [](Json& j) { j = Json::array(); });
    refused("another format", [](Json& j) { j["format"] = "cosmic-level"; });
    refused("a later version", [](Json& j) { j["version"] = 2; });
    refused("no file", [](Json& j) { j["fichiers"] = Json::array(); });
    refused("files that are text", [](Json& j) { j["fichiers"] = "tous"; });
    refused("a file out of the folder", [](Json& j) { j["fichiers"][0]["fichier"] = "outremonde/../levels/sylvanox_01.json"; });
    refused("a file elsewhere", [](Json& j) { j["fichiers"][0]["fichier"] = "levels/sylvanox_01.json"; });
    refused("an absolute path", [](Json& j) { j["fichiers"][0]["fichier"] = "/etc/passwd.json"; });
    refused("the index itself", [](Json& j) { j["fichiers"][0]["fichier"] = outremonde::kMondeFile; });
    refused("a file name that is a number", [](Json& j) { j["fichiers"][0]["fichier"] = 3; });
    refused("an identifier with a slash", [](Json& j) { j["fichiers"][0]["id"] = "a/b"; });
    refused("a place that is text", [](Json& j) { j["fichiers"][0]["origine"] = "ouest"; });
    refused("a place with fractions", [](Json& j) { j["fichiers"][0]["origine"] = {0.5, 0}; });
    refused("a place out of any world", [](Json& j) { j["fichiers"][0]["origine"] = {1.0e12, 0}; });
    refused("a box with no width", [](Json& j) { j["fichiers"][0]["rect"] = {0, 0, 0, 4512}; });
    refused("a box of three numbers", [](Json& j) { j["fichiers"][0]["rect"] = {0, 0, 10}; });
    refused("no room", [](Json& j) { j["fichiers"][0]["salles"] = 0; });
    refused("rooms that are text", [](Json& j) { j["fichiers"][0]["salles"] = "65"; });
    refused("balises below nothing", [](Json& j) { j["fichiers"][0]["balises"] = -1; });
    refused("a file with no region", [](Json& j) { j["fichiers"][0]["regions"] = Json::array(); });
    refused("a region with no entry", [](Json& j) { j["regions"].erase(1); });
    refused("a region of a file that is not there", [](Json& j) { j["regions"][1]["fichier"] = "ailleurs"; });
    refused("a region named twice", [](Json& j) { j["regions"].push_back(j["regions"][0]); });
    refused("a region its file does not hold", [](Json& j) { j["fichiers"][0]["regions"] = {"seuil"}; });
    refused("two files over each other", [](Json& j) {
        Json other = j["fichiers"][0];
        other["id"] = "essai";
        other["fichier"] = "outremonde/essai.json";
        other["regions"] = {"essai"};
        other["rect"][0] = 6400;
        j["fichiers"].push_back(other);
        j["regions"].push_back({{"id", "essai"}, {"name", "L'Essai"}, {"color", "#88aaff"}, {"fichier", "essai"}});
    });
    refused("one file named twice", [](Json& j) {
        Json other = j["fichiers"][0];
        other["id"] = "essai";
        other["regions"] = {"essai"};
        other["rect"][0] = 20000;
        j["fichiers"].push_back(other);
        j["regions"].push_back({{"id", "essai"}, {"name", "L'Essai"}, {"color", "#88aaff"}, {"fichier", "essai"}});
    });
    // Two files of one region may share the rock between them, two tiles, never more.
    auto below = [&](int shared) {
        Json j = good;
        Json other = j["fichiers"][0];
        other["id"] = "fond";
        other["fichier"] = "outremonde/fond.json";
        other["regions"] = {"racines"};
        int fond = 0;  // the lowest file of the world (800 salles par région: a suite is not the last one listed)
        for (const Json& g : j["fichiers"]) fond = std::max(fond, g["rect"][1].get<int>() + g["rect"][3].get<int>());
        other["rect"][1] = fond - shared;
        j["fichiers"].push_back(other);
        return outremonde::Monde::fromJson(j).has_value();
    };
    CHECK(below(32));
    CHECK(below(0));
    CHECK(!below(33));
    // A second file beside the first is a world of two files: the point says which.
    Json two = good;
    const int droite = good["fichiers"][0]["rect"][0].get<int>() + good["fichiers"][0]["rect"][2].get<int>();  // its right edge
    {
        Json other = two["fichiers"][0];
        other["id"] = "essai";
        other["fichier"] = "outremonde/essai.json";
        other["regions"] = {"essai"};
        other["origine"] = {droite, 0};
        other["rect"][0] = droite;
        two["fichiers"].push_back(other);
        two["regions"].push_back({{"id", "essai"}, {"name", "L'Essai"}, {"color", "#88aaff"}, {"fichier", "essai"}});
    }
    const auto m = outremonde::Monde::fromJson(two);
    CHECK(m.has_value());
    if (m) {
        CHECK(m->fichiers.size() == good["fichiers"].size() + 1);
        CHECK(m->fichierA({100.0f, 100.0f}) == &m->fichiers[0]);
        CHECK(m->fichierA({static_cast<float>(droite) + 44.0f, 100.0f}) == &m->fichiers.back());
        CHECK(m->fichierDe("essai") == &m->fichiers.back());
        CHECK(m->salles() == outremonde::Monde::fromJson(good)->salles() + m->fichiers[0].salles);
    }
    // Without an index: the delivered file, alone, at the corner — and the entry it gives disagrees with nothing asked of it.
    const outremonde::Monde alone = outremonde::Monde::seul();
    CHECK(alone.fichiers.size() == 1);
    CHECK(alone.fichiers[0].fichier == outremonde::kLevelFile);
    CHECK(alone.fichiers[0].origine == Vec2{});
    // The index absent, cut short or hostile on the disk: the game reads the world of one file, and that file opens.
    const std::filesystem::path dir = Paths::userDir() / "monde_essai";
    std::filesystem::create_directories(dir);
    const std::filesystem::path file = dir / "monde.json";
    std::filesystem::remove(file);
    auto alike = [&](const outremonde::Monde& m) { return m.fichiers.size() == 1 && m.fichiers[0].fichier == outremonde::kLevelFile && m.regions.empty(); };
    CHECK(alike(outremonde::Monde::lire(file)));
    for (const std::string text : {std::string("{\"format\": \"cosmic-outremonde-monde\", \"version\": 1, \"fichiers\": ["), std::string("[]"), std::string(),
                                   std::string("{\"format\":\"cosmic-outremonde-monde\",\"version\":1,\"fichiers\":[{\"id\":\"x\",\"fichier\":\"../save.json\"}],\"regions\":[]}")}) {
        CHECK(FileUtil::writeTextAtomic(file, text));
        CHECK(alike(outremonde::Monde::lire(file)));
    }
    CHECK(FileUtil::writeTextAtomic(file, good.dump()));
    CHECK(outremonde::Monde::lire(file).regions.size() == good["regions"].size());  // and a sound one is read from there
    std::filesystem::remove_all(dir);
    std::string err;
    CHECK(outremonde::loadLevel(&err, alone.fichiers[0].fichier.c_str()).has_value());
}
