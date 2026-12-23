// L'Outremonde, le grand monde (docs/OUTREMONDE_GRAND_MONDE.md): what a world of N rooms costs — its file, its load, its
// memory, a step of the simulation, its save. The measures of that document come from here:
//
//   COSMIC_OM_BANC=<an outremonde.json> COSMIC_OM_BANC_OUT=<a .json to write> cosmic_tests "outremonde banc"
//
// Without COSMIC_OM_BANC the bench does nothing (it is no test: it checks nothing).

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/core/FileUtil.h"
#include "engine/core/Random.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/Entities.h"
#include "game/online/LevelFingerprint.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "tests/TestFramework.h"
#include "ui/screens/PauseMap.h"

using namespace cosmic;

namespace {
constexpr float kDt = 1.0f / 120.0f;

using Clock = std::chrono::steady_clock;
double msSince(Clock::time_point t) { return std::chrono::duration<double, std::milli>(Clock::now() - t).count(); }

/// Resident memory of this process, in MiB (Linux; 0 elsewhere).
double residentMiB() {
    std::ifstream f("/proc/self/statm");
    long pages = 0, resident = 0;
    if (!(f >> pages >> resident)) return 0.0;
    return static_cast<double>(resident) * 4096.0 / (1024.0 * 1024.0);
}

struct Steps {
    double mean = 0.0, p99 = 0.0, worst = 0.0;
    Json toJson() const { return {{"moyenne_ms", mean}, {"p99_ms", p99}, {"pire_ms", worst}}; }
};

template <typename F>
Steps timeSteps(int n, F&& step) {
    std::vector<double> t(static_cast<size_t>(n));
    for (double& v : t) {
        const auto a = Clock::now();
        step();
        v = msSince(a);
    }
    Steps s;
    for (double v : t) s.mean += v / n;
    std::sort(t.begin(), t.end());
    s.p99 = t[static_cast<size_t>(n * 99 / 100)];
    s.worst = t.back();
    return s;
}
}  // namespace

TEST_CASE("outremonde banc: what a world of N rooms costs (COSMIC_OM_BANC)") {
    const char* file = std::getenv("COSMIC_OM_BANC");
    if (!file || !*file) return;
    Json out;
    out["fichier_octets"] = static_cast<int64_t>(std::filesystem::file_size(file));
    const double base = residentMiB();

    auto t = Clock::now();
    auto j = FileUtil::loadJson(file);
    CHECK(j.has_value());
    out["lire_json_ms"] = msSince(t);
    t = Clock::now();
    std::string err;
    auto built = LevelData::fromJson(*j, &err);
    CHECK(built.has_value());
    out["niveau_ms"] = msSince(t);
    out["memoire_json_et_niveau_Mio"] = residentMiB() - base;
    j.reset();
    const LevelData& level = *built;
    out["objets"] = level.objects.size();
    out["evenements"] = level.events.size();

    t = Clock::now();
    const outremonde::Layout lay = outremonde::Layout::of(level);
    out["salles"] = lay.rooms.size();
    out["layout_ms"] = msSince(t);

    // A visit: the level copied, the save applied (GameScene::restart does both at each fall), the world built.
    t = Clock::now();
    LevelData visit = level;
    out["copie_ms"] = msSince(t);
    t = Clock::now();
    outremonde::apply(visit, outremonde::Save{});
    out["apply_ms"] = msSince(t);

    ContentDatabase content;
    content.reload();
    ResourceManager res;
    AudioSystem audio;
    res.init(nullptr, &audio);
    WorldServices sv{res, audio, content, nullptr, 0.0f, 1.0f};
    const double before = residentMiB();
    t = Clock::now();
    auto w = std::make_unique<GameWorld>(sv, WorldMode::Play);
    CHECK(w->load(visit));
    out["monde_ms"] = msSince(t);
    out["memoire_monde_Mio"] = residentMiB() - before;
    out["entites"] = w->entities().size();
    out["ennemis"] = w->enemies().size();
    out["colliders"] = w->physics().colliders().size();
    out["zones"] = w->zones().count();
    w->setTraining(true);
    auto partie = std::make_shared<outremonde::Partie>();
    w->outremonde = partie;
    partie->demarrer(*w, 0);
    partie->reprendreVif(*w, level, {}, {});

    const int n = 1200;  // ten seconds of play
    // As a visit starts: only the zones near the Seuil run.
    for (int i = 0; i < 240; ++i) stepWorld(*w, InputFrame{}, kDt);
    out["pas_au_seuil"] = timeSteps(n, [&] { stepWorld(*w, InputFrame{}, kDt); }).toJson();
    out["etat_ms"] = timeSteps(20, [&] { (void)simulationStateHash(*w); }).mean;
    // Everything explored in this visit: every zone awake.
    for (int z = 0; z < w->zones().count(); ++z) w->wakeZone(z);
    for (int i = 0; i < 240; ++i) stepWorld(*w, InputFrame{}, kDt);
    out["ennemis_eveilles"] = w->enemies().size();
    out["pas_tout_eveille"] = timeSteps(n, [&] { stepWorld(*w, InputFrame{}, kDt); }).toJson();
    out["update_ms"] = timeSteps(200, [&] { w->update(1.0f / 60.0f); }).toJson();

    // What the scene reads at each frame or step.
    const Vec2 nova = w->player().center();
    out["roomAt_ms"] = timeSteps(200, [&] { (void)lay.roomAt(nova); }).mean;
    const int here = std::max(0, lay.roomAt(nova));
    out["around_ms"] = timeSteps(20, [&] { (void)lay.around(here, 1); }).mean;

    // The save of a player who has seen and taken everything.
    outremonde::Save s;
    for (const outremonde::Room& r : lay.rooms) s.visited.insert(r.id);
    for (const LevelObject& o : level.objects)
        if (outremonde::keptOnceTaken(o)) s.taken.insert(o.id);
    ExploredMap seen;
    seen.reset(level.bounds);
    for (const outremonde::Room& r : lay.rooms) seen.mark(r.rect.expanded(-64.0f));  // walls not seen: runs as a real map has
    s.mapCols = seen.cols;
    s.mapRows = seen.rows;
    s.map = seen.seen;
    out["visited_ms"] = timeSteps(50, [&] { (void)s.visitedOf(lay); }).mean;
    t = Clock::now();
    const std::string text = s.toJson().dump(2);
    out["sauvegarde_texte_ms"] = msSince(t);
    out["sauvegarde_octets"] = text.size();
    out["sauvegarde_pris"] = s.taken.size();
    out["carte_cases"] = seen.seen.size();
    t = Clock::now();
    const outremonde::Save back = outremonde::Save::fromJson(Json::parse(text));
    out["sauvegarde_lire_ms"] = msSince(t);
    CHECK(back.taken.size() == s.taken.size());
    t = Clock::now();
    LevelData again = level;
    outremonde::apply(again, s);
    out["apply_tout_pris_ms"] = msSince(t);

    const std::string dump = out.dump(1);
    std::printf("%s\n", dump.c_str());
    if (const char* to = std::getenv("COSMIC_OM_BANC_OUT"); to && *to) std::ofstream(to) << dump << "\n";
}

// ------------------------------------------------------------------------------------------- the delivered world, to the bit
namespace {

/// Plausible play (as tests/test_determinism.cpp): runs, jumps, attacks, dashes, stops and turns.
std::vector<InputFrame> playedInputs(uint64_t seed, int ticks) {
    Random r(seed);
    std::vector<InputFrame> out;
    out.reserve(static_cast<size_t>(ticks));
    InputFrame prev, cur;
    int hold = 0;
    for (int i = 0; i < ticks; ++i) {
        if (hold-- <= 0) {
            cur = InputFrame{};
            const float k = r.unit();
            const int dir = k < 0.6f ? 1 : (k < 0.9f ? -1 : 0);
            if (dir > 0) cur.held |= 1u << static_cast<int>(Action::MoveRight);
            if (dir < 0) cur.held |= 1u << static_cast<int>(Action::MoveLeft);
            cur.moveX = static_cast<int8_t>(dir * 127);
            if (r.chance(0.5f)) cur.held |= 1u << static_cast<int>(Action::Jump);
            if (r.chance(0.2f)) cur.held |= 1u << static_cast<int>(Action::Attack);
            if (r.chance(0.08f)) cur.held |= 1u << static_cast<int>(Action::Dash);
            if (r.chance(0.05f)) {
                cur.held |= 1u << static_cast<int>(Action::MoveDown);
                cur.moveY = 127;
            }
            hold = r.rangeInt(4, 40);
        }
        InputFrame f = cur;
        f.pressed = static_cast<uint16_t>(f.held & ~prev.held);
        f.released = static_cast<uint16_t>(prev.held & ~f.held);
        out.push_back(f);
        prev = f;
    }
    return out;
}

uint64_t fold(uint64_t h, uint64_t v) {
    h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
    return h;
}

struct Golden {
    const char* from;   // "": the Seuil; else the balise she starts at
    uint64_t digest;    // every simulationStateHash of the run, folded
};

/// Fifteen seconds of play from the Seuil and from balises of the world as delivered, every zone awake (the whole
/// world runs: its creatures, its moving branches, its pickups). What these runs come to, with the game of the 2.194
/// before anything of the « grand monde » was written. `kGoldenWorld`: the world and the creatures they were played on
/// (fingerprintGameplay): when a release or a creature's numbers change them on purpose, the test says so and gives the
/// new values to write here; a change of the engine that moves them without that is a regression.
constexpr const char* kGoldenWorld = "4236ef4884ba38da42f50c21e106c8a08c5cedcb74498d2b9330b2f6b4aebde5";
const Golden kGolden[] = {
    {"", 0x3536e0bb84761a6aull},
    {"balise_-1808_2536", 0x678ee9ecd68ac9a4ull},
};

}  // namespace

TEST_CASE("outremonde grand monde: the delivered world plays the same to the bit (golden digests)") {
    std::string err;
    const auto level = outremonde::loadLevel(&err);
    CHECK(level.has_value());
    ContentDatabase content;
    content.reload();
    ResourceManager res;
    AudioSystem audio;
    res.init(nullptr, &audio);
    WorldServices sv{res, audio, content, nullptr, 0.0f, 1.0f};
    const std::string played = fingerprintGameplay(content, *level);

    // Where the runs start, one per region delivered: the Seuil, then the first balise of the Racines by name.
    std::vector<std::string> from{""};
    {
        std::vector<std::string> balises;
        for (const LevelObject& o : level->objects)
            if (o.type == "checkpoint") balises.push_back(o.id);
        std::sort(balises.begin(), balises.end());
        if (!balises.empty()) from.push_back(balises.front());
    }
    std::vector<uint64_t> got;
    for (size_t k = 0; k < from.size(); ++k) {
        LevelData visit = *level;
        outremonde::apply(visit, outremonde::Save{});
        GameWorld w(sv, WorldMode::Play);
        CHECK(w.load(visit));
        w.setTraining(true);
        w.seedGameplay(levelSeed(outremonde::kLevelId));
        auto partie = std::make_shared<outremonde::Partie>();
        w.outremonde = partie;
        partie->demarrer(w, 0);
        partie->reprendreVif(w, *level, {}, {});
        if (!from[k].empty()) {
            const LevelObject* cp = visit.findObject(from[k]);
            CHECK(cp != nullptr);
            w.startAt({cp->rect.center().x, cp->rect.bottom()});
        }
        for (int z = 0; z < w.zones().count(); ++z) w.wakeZone(z);
        uint64_t h = 0;
        for (const InputFrame& f : playedInputs(0x6f7574ull + k, 1800)) {
            stepWorld(w, f, kDt);
            h = fold(h, simulationStateHash(w));
        }
        got.push_back(h);
    }

    const bool sameWorld = played == kGoldenWorld;
    bool same = sameWorld && got.size() == std::size(kGolden);
    for (size_t k = 0; same && k < got.size(); ++k) same = from[k] == kGolden[k].from && got[k] == kGolden[k].digest;
    if (!same) {
        std::printf("  %s\n  constexpr const char* kGoldenWorld = \"%s\";\n",
                    sameWorld ? "Le monde livré ne se joue PLUS comme avant alors que ni lui ni son bestiaire n'ont changé : c'est une "
                                "régression du moteur. Ne réécris pas ces valeurs ; ce que le jeu donne maintenant :"
                              : "Si un chiffre du bestiaire ou du monde a changé exprès, réécris ces valeurs dans "
                                "tests/test_outremonde_charge.cpp (kGoldenWorld, kGolden) :",
                    played.c_str());
        for (size_t k = 0; k < got.size(); ++k) std::printf("    {\"%s\", 0x%016llxull},\n", from[k].c_str(), static_cast<unsigned long long>(got[k]));
    }
    CHECK(same);
}

namespace {

/// The lists the world keeps are what a scan of every entity gives, in the same order.
bool kindsAreTheScan(const GameWorld& w) {
    std::vector<MovingPlatformEntity*> platforms;
    std::vector<CameraZoneEntity*> cameraZones;
    for (const auto& e : w.entities()) {
        if (auto* mp = dynamic_cast<MovingPlatformEntity*>(e.get())) platforms.push_back(mp);
        if (auto* cz = dynamic_cast<CameraZoneEntity*>(e.get())) cameraZones.push_back(cz);
    }
    return platforms == w.movingPlatforms() && cameraZones == w.cameraZones();
}

}  // namespace

// Grand monde, step 1: what carries the bodies (carryBodies) and what frames the camera (followCamera) read two lists
// kept with the entities, where they scanned every entity of the world at every step. The lists must be the scan, at
// every step, whatever adds or removes an entity: a drop, an entity that goes, another world loaded.
TEST_CASE("outremonde grand monde: the platforms and camera zones kept are the scan of the entities, at every step") {
    ContentDatabase content;
    content.reload();
    ResourceManager res;
    AudioSystem audio;
    res.init(nullptr, &audio);
    WorldServices sv{res, audio, content, nullptr, 0.0f, 1.0f};
    std::string err;
    const auto om = outremonde::loadLevel(&err);
    CHECK(om.has_value());
    const auto campaign = content.loadLevel("noyau_02");
    CHECK(campaign.has_value());

    GameWorld w(sv, WorldMode::Play);
    for (int pass = 0; pass < 3; ++pass) {  // the same GameWorld loads one world, the other, then the first again
        LevelData visit = pass == 1 ? *campaign : *om;
        if (pass != 1) outremonde::apply(visit, outremonde::Save{});
        visit.intro.steps.clear();
        CHECK(w.load(visit));
        w.setTraining(true);
        w.seedGameplay(levelSeed(visit.id));
        CHECK(kindsAreTheScan(w));
        CHECK(!w.movingPlatforms().empty());
        CHECK(!w.cameraZones().empty());
        for (int z = 0; z < w.zones().count(); ++z) w.wakeZone(z);
        const size_t platforms = w.movingPlatforms().size();
        const size_t zones = w.cameraZones().size();
        bool same = true;
        int step = 0;
        Random drops(7);
        for (const InputFrame& f : playedInputs(0x6c6973ull + pass, 900)) {
            stepWorld(w, f, kDt);
            same = same && kindsAreTheScan(w);
            ++step;
            if (step == 200) {  // an entity is added in the middle of the list's life
                const size_t before = w.entities().size();
                w.spawnDrop("shard", w.player().box.center(), drops);
                CHECK(w.entities().size() == before + 1);
                same = same && kindsAreTheScan(w);
            }
            if (step == 400) w.movingPlatforms().front()->removed = true;  // a platform goes: purged at the step's end
            if (step == 600) w.cameraZones().back()->removed = true;
        }
        CHECK(same);
        if (w.movingPlatforms().size() != platforms - 1) std::printf("  pass %d: %zu platforms, %zu before\n", pass, w.movingPlatforms().size(), platforms);
        CHECK(w.movingPlatforms().size() == platforms - 1);
        CHECK(w.cameraZones().size() == zones - 1);
    }
}
