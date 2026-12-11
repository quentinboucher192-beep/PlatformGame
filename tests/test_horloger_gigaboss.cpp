// The gigaboss of « L'Horloger » drawn before their fight is coded (docs/HORLOGER.md « Les gigaboss de l'Horloger »):
// le Colosse de givre, le Forgeron-fourneau, le Pèlerin, le Bibliothécaire, la Sentinelle
// (tools/assetgen/characters/boss_o_*.py). Their sheets are their generators' output; each has three phase sheets in the
// frames of the family (320 x 320, pivot [160, 308]) with the clips a boss plays, its own attacks' clips, its starting
// hit parts (profile « rig ») for every frame; and nothing of the game uses them yet (no data/enemies: no unfinished boss).

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "engine/animation/Animation.h"
#include "engine/core/FileUtil.h"
#include "engine/core/Paths.h"
#include "game/enemies/HitParts.h"
#include "tests/TestFramework.h"

#ifdef _WIN32
#define COSMIC_HORLO_NULL "NUL"
#else
#define COSMIC_HORLO_NULL "/dev/null"
#endif

using namespace cosmic;

namespace {

struct Giga {
    const char* sheet;
    const char* script;
    std::vector<const char*> clips;  // its own attacks' clips (besides the standard ones)
    std::vector<const char*> fx;     // the clips of its attacks' sheet
    bool fought = false;             // its fight is coded (data/enemies names its sheets: docs/HORLOGER.md)
};

const std::vector<Giga>& gigas() {
    static const std::vector<Giga> g = {
        {"colosse_givre", "boss_o_colosse.py", {"poing", "sablier", "suspension", "flocons", "gel"}, {"eclat", "flocon", "gel", "gel_brise", "ralenti"}, true},
        {"forgeron_fourneau", "boss_o_forgeron.py", {"frappe", "balayage", "rembobine"}, {"onde", "echo", "balancier", "balancier_brise", "rembobinage"}},
        {"pelerin", "boss_o_pelerin.py", {"frappe", "frappe_envers", "aiguilles", "retour", "colonnes"}, {"aiguille", "aiguille_retour", "marque_envers", "colonne"}},
        {"bibliothecaire", "boss_o_bibliothecaire.py", {"plume", "pages", "tampon", "coupe", "rayon", "fige"}, {"page", "page_figee", "sceau", "fige", "bras_brise"}},
        {"sentinelle_cadran", "boss_o_sentinelle.py", {"estoc", "balayage", "heure", "midi"}, {"chiffres", "case_sure", "case_alerte"}},
    };
    return g;
}

std::shared_ptr<AnimationSet> sheet(const std::string& rel) {
    if (auto j = FileUtil::loadJson(Paths::assetsDir() / rel)) return AnimationSet::fromJson(*j, rel);
    return nullptr;
}

}  // namespace

TEST_CASE("Horloger gigaboss: their sheets are their generators' output") {
    if (std::system("python3 -c \"import numpy, PIL\" > " COSMIC_HORLO_NULL " 2>&1") != 0) {
        std::printf("  (python3 + numpy + Pillow absents : vérification des générateurs des gigaboss de l'Horloger sautée)\n");
        return;
    }
    for (const Giga& g : gigas()) {
        const std::string cmd = std::string("python3 tools/assetgen/characters/") + g.script + " --check > " COSMIC_HORLO_NULL " 2>&1";
        const bool ok = std::system(cmd.c_str()) == 0;
        if (!ok) std::printf("  %s --check : la planche n'est pas la sortie du générateur\n", g.script);
        CHECK(ok);
    }
}

TEST_CASE("Horloger gigaboss: three phase sheets each, the clips of a boss and of their attacks, hit parts for every frame") {
    const char* standard[] = {"idle", "move", "telegraph", "attack", "telegraph_special", "special", "hurt", "roar", "death"};
    for (const Giga& g : gigas()) {
        for (const char* suffix : {"", "_p2", "_p3"}) {
            const std::string stem = std::string(g.sheet) + suffix;
            const std::string rel = "animations/" + stem + ".json";
            const auto set = sheet(rel);
            if (!set) std::printf("  absente : %s\n", rel.c_str());
            CHECK(set != nullptr);
            if (!set) continue;
            CHECK(set->frameWidth == 320 && set->frameHeight == 320);
            CHECK(FileUtil::exists(Paths::assetsDir() / set->texturePath));
            for (const char* c : standard) CHECK(set->clip(c) != nullptr);
            for (const char* c : g.clips) {
                if (!set->clip(c)) std::printf("  %s : pas de clip « %s »\n", stem.c_str(), c);
                CHECK(set->clip(c) != nullptr);
            }
            const AnimationClip* death = set->clip("death");
            CHECK(death && !death->loop && death->frameCount() >= 8);
            // Its starting hit parts: every frame of every clip has its pieces.
            const HitPartsSheet* hp = HitPartsSheet::of(rel);
            CHECK(hp != nullptr);
            if (!hp) continue;
            CHECK(hp->profile == "rig");
            CHECK(hp->parts.size() >= 6);
            for (const char* c : standard) {
                const AnimationClip* clip = set->clip(c);
                if (!clip) continue;
                for (int f = 0; f < clip->frameCount(); ++f) {
                    const auto* pieces = hp->frame(*set, *clip, f);
                    CHECK(pieces != nullptr);
                    if (c != std::string("death") && pieces) CHECK(!pieces->empty());
                }
            }
        }
        const auto fx = sheet(std::string("animations/") + g.sheet + "_fx.json");
        CHECK(fx != nullptr);
        if (!fx) continue;
        for (const char* c : g.fx) {
            if (!fx->clip(c)) std::printf("  %s_fx : pas de clip « %s »\n", g.sheet, c);
            CHECK(fx->clip(c) != nullptr);
        }
    }
    // The Sentinelle: twelve numerals, one per hour; its giant hands drawn over the arena.
    if (const auto fx = sheet("animations/sentinelle_cadran_fx.json"))
        if (const AnimationClip* n = fx->clip("chiffres")) CHECK(n->frameCount() == 12);
    const auto hands = sheet("animations/sentinelle_cadran_aiguilles.json");
    CHECK(hands && hands->clip("minute") && hands->clip("heure"));
}

TEST_CASE("Horloger gigaboss: no unfinished boss in the game — no enemy is drawn with their sheets until their fight is coded") {
    namespace fs = std::filesystem;
    std::error_code ec;
    int read = 0, fought = 0;
    for (const auto& e : fs::directory_iterator(Paths::dataDir() / "enemies", ec)) {
        if (e.path().extension() != ".json") continue;
        const auto text = FileUtil::readText(e.path());
        if (!text) continue;
        ++read;
        for (const Giga& g : gigas()) {
            if (std::string(g.sheet) == "forgeron_fourneau") continue;  // its fight is coded (tests/test_raid_forgeron.cpp)
            if (std::string(g.sheet) == "bibliothecaire") continue;     // its fight is coded (tests/test_raid_bibliothecaire.cpp)
            if (std::string(g.sheet) == "pelerin") continue;            // its fight is coded (tests/test_raid_pelerin.cpp)
            if (std::string(g.sheet) == "sentinelle_cadran") continue;  // hers too (tests/test_raid_sentinelle.cpp)
            const bool uses = text->find(std::string("animations/") + g.sheet) != std::string::npos;
            if (g.fought) {  // the Colosse de givre (its fight: game/raid/ColosseRoutine): its definition and its two small enemies
                fought += uses ? 1 : 0;
                continue;
            }
            if (uses) std::printf("  %s utilise déjà %s (son combat n'est pas codé)\n", e.path().filename().string().c_str(), g.sheet);
            CHECK(!uses);
        }
    }
    CHECK(read > 50);
    CHECK(fought == 3);  // colosse_givre, colosse_givre_sablier, colosse_givre_glace
}

