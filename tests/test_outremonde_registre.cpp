// Wiki de l'Outremonde (docs/online/WIKI_OUTREMONDE.md): the tables of the hidden world that live in the game's code
// and not in data/ — the forms (Formes.cpp), the armours and the prices of the vif (Vif.cpp), the companions' roles
// (Compagnons.cpp), the names of the regions whose creatures exist (FolderList.cpp) — exported as JSON in server/src/outremondeRegistre.json, read by the site's wiki
// (server/scripts/outremonde-catalog.mjs). This test is the exporter: it fails when the file differs from the game's
// tables and rewrites it with COSMIC_WRITE_OUTREMONDE_REGISTRE=1.

#include <cstdlib>
#include <iostream>
#include <set>

#include "engine/core/FileUtil.h"
#include "game/companion/Companion.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/outremonde/Compagnons.h"
#include "game/outremonde/Formes.h"
#include "game/outremonde/Objets.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "game/outremonde/Vif.h"
#include "tests/TestFramework.h"
#include "ui/widgets/FolderList.h"

using namespace cosmic;
using namespace cosmic::outremonde;

namespace {

Json exportRegistre() {
    Json formes = Json::array();
    for (int i = 0; i < kFormes; ++i) {
        const FormeInfo& f = formeInfo(static_cast<Forme>(i));
        formes.push_back({{"id", f.id},
                          {"name", f.name},
                          {"opens", f.opens},
                          {"limit", f.limit},
                          {"guardian", f.guardian},
                          {"ready", f.ready},
                          {"jump", f.jump},
                          {"attack", f.attack},
                          {"mount", f.mount},
                          {"hurtFactor", f.hurtFactor}});
    }
    Json armures = Json::array();
    for (int i = 1; i < static_cast<int>(Armure::Count); ++i) {
        const ArmureInfo& a = armureInfo(static_cast<Armure>(i));
        // 2.244: where it belongs, the plan that teaches it, what its forge takes from the bag (the vifs aside)
        Json mats = Json::array();
        for (const auto& [id, n] : materiaux(static_cast<Armure>(i))) mats.push_back({{"id", id}, {"n", n}});
        armures.push_back({{"id", a.id}, {"name", a.nom}, {"effect", a.effet}, {"region", a.region}, {"plan", a.plan}, {"materials", mats}});
    }
    Json roles = Json::array();
    for (const RoleInfo& r : outremonde::roles()) {
        std::string companion, kind;
        for (const CompanionSpecies& s : Companion::allSpecies())
            if (r.species == std::string(s.id)) {
                companion = s.defaultName;
                kind = s.kind;
            }
        roles.push_back({{"species", r.species}, {"companion", companion}, {"kind", kind}, {"id", r.id}, {"name", r.name}, {"text", r.text}, {"inService", r.inService}});
    }
    // The regions the bestiary knows (data/enemies: « outremonde »), under the name the editors file them.
    std::set<std::string> ids;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(fs::path(COSMIC_SOURCE_DIR) / "data" / "enemies", ec)) {
        if (entry.path().extension() != ".json") continue;
        if (const auto j = FileUtil::loadJson(entry.path()); j && !jstr(*j, "outremonde").empty()) ids.insert(jstr(*j, "outremonde"));
    }
    Json regions = Json::array();
    const std::string prefix = "Outremonde › ";
    for (const std::string& id : ids) {
        EnemyDefinition d;
        d.outremonde = id;
        const std::string folder = folders::enemyFolder(d);
        regions.push_back({{"id", id}, {"name", folder.starts_with(prefix) ? folder.substr(prefix.size()) : std::string()}});
    }
    // The key each kind of chest asks (Partie::cle); the pass opens them all.
    Json coffres = Json::array();
    for (const char* sorte : {"bois", "fer", "cristal"}) coffres.push_back({{"sorte", sorte}, {"key", Partie::cle(sorte)}});
    // How deep under its floor a « recoin » still is itself (Layout::roomAt: the pit dug under it), probed on the game's
    // own rule: the wiki puts an object in the room the game puts it in.
    Layout probe;
    probe.rooms.push_back({"recoin_0_0", "r", "cachee", Rect{0.0f, 0.0f, 64.0f, 64.0f}});
    int fosse = 0;
    while (fosse < 512 && probe.roomAt({32.0f, 64.0f + static_cast<float>(fosse) + 0.5f}) == 0) ++fosse;
    // What every guardian beaten gives, with the form of its room (Base::recompenser: a statue and a plan).
    Json trophees = Json::array({"statue", "plan"});
    Json treats = Json::array();
    for (int level = 1; level <= kMaxRoleLevel; ++level) treats.push_back(treatsFor(level));
    return {{"format", "cosmic.outremonde_registre"},
            {"generator", "tests/test_outremonde_registre.cpp"},
            {"regions", regions},
            {"coffres", coffres},
            {"recoinFosse", fosse},
            {"gardienRecompense", trophees},
            {"formes", formes},
            {"armures", armures},
            {"vif",
             {{"premiereArmure", kPrixPremiere},
              {"armure", kPrixArmure},
              {"reparer", kPrixReparer},
              {"plaque2", kPrixPlaque2},
              {"plaque3", kPrixPlaque3},
              {"plaquesMax", kPlaquesMax},
              {"reserveMax", kReserveMax},
              {"pointsSalle", kPointsSalle},
              {"pointsEspece", kPointsEspece},
              {"premierVif", seuil(1)}}},
            {"roles", roles},
            {"roleLevels", {{"max", kMaxRoleLevel}, {"treats", treats}}}};
}

}  // namespace

TEST_CASE("Outremonde registre: server/src/outremondeRegistre.json is the game's tables (site wiki)") {
    const fs::path file = fs::path(COSMIC_SOURCE_DIR) / "server" / "src" / "outremondeRegistre.json";
    auto have = FileUtil::loadJson(file);
    const Json want = exportRegistre();
    const char* write = std::getenv("COSMIC_WRITE_OUTREMONDE_REGISTRE");
    if (write && std::string(write) == "1") {
        CHECK(FileUtil::saveJson(file, want, 1));
        have = FileUtil::loadJson(file);
    }
    if (!have || *have != want)
        std::cerr << "  server/src/outremondeRegistre.json n'est plus à jour : COSMIC_WRITE_OUTREMONDE_REGISTRE=1 cosmic_tests \"Outremonde registre\"\n";
    CHECK(have.has_value() && *have == want);
    CHECK(want["formes"].size() == static_cast<size_t>(kFormes));
    CHECK(want["roles"].size() >= 9);
    CHECK(want["recoinFosse"].get<int>() > 0);
    // The guardians' reward is two objects of the catalogue that the game can give.
    for (const Json& id : want["gardienRecompense"]) {
        const Objet* o = Catalogue::jeu().objet(id.get<std::string>());
        CHECK(o != nullptr);
        CHECK(o && o->pret);
    }
}
