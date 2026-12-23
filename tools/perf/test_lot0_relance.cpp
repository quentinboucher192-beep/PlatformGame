// Lot 0 (docs/OUTREMONDE_VOYAGE.md, docs/PERFORMANCE.md) : la durée d'une relance de la visite de L'Outremonde, mesurée
// dans la vraie boucle, et celle d'une sauvegarde. Jamais compilé avec le jeu : seulement quand CMake reçoit
// -DCOSMIC_EXTRA_TESTS_DIR=<dépôt>/tools/perf ; lancé depuis une copie de cosmic_tests dans le dossier bin/ d'un monde
// d'essai (tools/perf/outremonde_grand_monde.py), dont il lit alors les données (Paths : bin/..).
#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>

#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/Paths.h"
#include "engine/core/Perf.h"
#include "game/GameServices.h"
#include "game/gameplay/GameWorld.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "tests/TestFramework.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"

using namespace cosmic;
using outremonde::Save;
namespace {
double ms(std::chrono::steady_clock::time_point a) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count(); }
void actions(const char* quand) {
    const perf::Snapshot s = perf::monitor().snapshot(perf::nowNs());
    std::printf("  [%s] %zu actions mesurées\n", quand, s.actions.size());
    for (const perf::ActionStat& a : s.actions)
        if (a.name && a.totalMs >= 20.0)
            std::printf("    %-34s %llu fois, total %.0f ms, pire %.0f ms\n", a.name, static_cast<unsigned long long>(a.count), a.totalMs, a.worstMs);
}
}  // namespace

TEST_CASE("lot0 relance: la durée d'une relance de la visite") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    perf::setMainThread();
    std::error_code ec;
    for (int tout = 0; tout < 2; ++tout) {
        std::filesystem::remove(Save::file(), ec);
        auto t = std::chrono::steady_clock::now();
        std::string erreur;
        const std::optional<LevelData> level = outremonde::loadLevel(&erreur);
        if (!level) std::printf("illisible : %s\n", erreur.c_str());
        CHECK(level.has_value());
        const outremonde::Layout lay = outremonde::Layout::of(*level);
        std::printf("monde : %zu salles, %zu objets, lu en %.0f ms ; sauvegarde : %s\n", lay.rooms.size(), level->objects.size(), ms(t),
                    tout ? "toutes les salles visitées" : "neuve");
        if (tout) {
            Save s;
            for (const outremonde::Room& r : lay.rooms) s.visited.insert(r.id);
            CHECK(s.write());
        }
        Application app;
        AppConfig cfg;
        cfg.headless = true;
        cfg.width = 1920;
        cfg.height = 1080;
        cfg.vsync = false;
        CHECK(app.init(cfg));
        {
            GameServices g(app);
            g.loadAll();
            t = std::chrono::steady_clock::now();
            std::unique_ptr<Scene> scene = makeOutremonde(g, PlayOptions{});
            CHECK(scene != nullptr);
            const double fabrique = ms(t);
            app.pushScene(std::move(scene));
            t = std::chrono::steady_clock::now();
            app.runFrames(1);
            std::printf("entrée : makeOutremonde %.0f ms, première image %.0f ms\n", fabrique, ms(t));
            t = std::chrono::steady_clock::now();
            app.runFrames(30);
            std::printf("30 images ordinaires : %.0f ms chacune\n", ms(t) / 30.0);
            actions("après l'entrée");
            for (int k = 0; k < 5; ++k) {
                GameScene* game = dynamic_cast<GameScene*>(app.topScene());
                CHECK(game && game->world());
                t = std::chrono::steady_clock::now();
                game->restart();
                const double appel = ms(t);
                double pire = 0.0, somme = 0.0;
                int images = 0;
                for (; images < 400 && app.topScene() == game; ++images) {
                    const auto f = std::chrono::steady_clock::now();
                    app.runFrames(1);
                    pire = std::max(pire, ms(f));
                    somme += ms(f);
                }
                const auto f = std::chrono::steady_clock::now();
                app.runFrames(1);
                const double suivante = ms(f);
                std::printf("relance %d : restart() %.0f ms ; %d images jusqu'au changement, la pire %.0f ms (toutes %.0f ms) ; l'image d'après %.0f ms\n", k + 1,
                            appel, images, pire, somme, suivante);
                app.runFrames(30);
            }
            actions("après 5 relances");
            while (app.topScene()) {
                app.popScene();
                app.runFrames(2);
            }
        }
        app.shutdown();
        std::filesystem::remove(Save::file(), ec);
    }
}

TEST_CASE("lot0 sauvegarde: écrire et relire outremonde.json d'une partie qui a tout visité") {
    // Sans construire le monde (un niveau de plus de 50 000 objets est refusé) : ses salles et ses objets lus du fichier.
    const auto fichier = Paths::dataDir() / outremonde::kLevelFile;
    auto t = std::chrono::steady_clock::now();
    const auto j = FileUtil::loadJson(fichier);
    CHECK(j.has_value());
    if (!j) return;
    std::error_code ec;
    std::printf("fichier du monde : %.1f Mo, lu et décodé (JSON seul) en %.0f ms\n", static_cast<double>(std::filesystem::file_size(fichier, ec)) / 1e6, ms(t));
    Save s;
    float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
    bool premier = true;
    for (const Json& r : (*j)["metadata"]["outremonde"]["rooms"]) {
        s.visited.insert(r["id"].get<std::string>());
        const Json& q = r["rect"];
        const float x = q[0].get<float>(), y = q[1].get<float>(), w = q[2].get<float>(), h = q[3].get<float>();
        x0 = premier ? x : std::min(x0, x), y0 = premier ? y : std::min(y0, y);
        x1 = premier ? x + w : std::max(x1, x + w), y1 = premier ? y + h : std::max(y1, y + h);
        premier = false;
    }
    // Tout ce qui se garde une fois pris : ici un objet sur trois, plus que ce qu'un monde en compte vraiment.
    size_t n = 0;
    for (const Json& o : (*j)["objects"])
        if (n++ % 3 == 0 && o.contains("id")) s.taken.insert(o["id"].get<std::string>());
    for (const std::string& id : s.visited) s.balises.push_back("balise_" + id);
    s.balisesLues = true;
    s.mapCols = static_cast<int>(std::ceil((x1 - x0) / 64.0f));  // ExploredMap::cell
    s.mapRows = static_cast<int>(std::ceil((y1 - y0) / 64.0f));
    s.map.assign(static_cast<size_t>(s.mapCols) * static_cast<size_t>(s.mapRows), 1);
    std::filesystem::remove(Save::file(), ec);
    for (int k = 0; k < 5; ++k) {
        t = std::chrono::steady_clock::now();
        CHECK(s.write());
        const double appel = ms(t);
        FileUtil::flushWrites();
        const double ecrit = ms(t);
        t = std::chrono::steady_clock::now();
        const Save relue = Save::load();
        std::printf("sauvegarde %d : %zu salles, %zu objets pris, carte %d x %d ; write() %.0f ms, sur le disque après %.0f ms, %.2f Mo ; relue en %.0f ms\n", k + 1,
                    s.visited.size(), s.taken.size(), s.mapCols, s.mapRows, appel, ecrit,
                    static_cast<double>(std::filesystem::file_size(Save::file(), ec)) / 1e6, ms(t));
        CHECK(relue.visited.size() == s.visited.size());
    }
    std::filesystem::remove(Save::file(), ec);
}
