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
#include <optional>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/core/FileUtil.h"
#include "engine/core/Random.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameRenderer.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/Entities.h"
#include "game/gameplay/entities/Mechanics6.h"
#include "game/online/LevelFingerprint.h"
#include "game/outremonde/Monde.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "tests/TestFramework.h"
#include "engine/core/Application.h"
#include "ui/screens/GameScene.h"
#include "game/GameServices.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/PauseMap.h"
#include <SDL3/SDL.h>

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
/// world runs: its creatures, its moving branches, its pickups). What these runs come to — first measured with the game of
/// the 2.194, before anything of the « grand monde » was written, and measured again each time a release changed the
/// delivered world on purpose (last: the 2.216, the crates carried in series and the summits they lead to). `kGoldenWorld`: the world and the creatures they were played on
/// (fingerprintGameplay): when a release or a creature's numbers change them on purpose, the test says so and gives the
/// new values to write here; a change of the engine that moves them without that is a regression.
constexpr const char* kGoldenWorld = "53d23f4355d1258e9f8301a23bea7bb9204ad65a526530f8375af2733036ef8b";  // 2.250.0 : 22 salles cachées à la Forge noyée (10 avant) ; 2.249.0 : jusqu'à 60 salles cachées par région, les recoins du Ressort couverts ; 2.248.0 : dix boss par région (les neuf champions et seigneurs des Conduits, la Broyeuse comprise), des boss plus durs, les salles des seigneurs de la Mer de nuages (mini-planètes, points de grappin, gravité inversée) ; 2.247.0 : les Conduits à 907 salles (conduits_2, conduits_3, conduits_4), le magma de « tenir bon » tenu par la roche, les coffres du rattrapage gelés (outremonde_rattrapage_livres.txt) ; 2.246.0 : la Forge noyée à 806 salles (forge_2, forge_3, forge_4), 14 coffres de bande rattrapés, le lot « tout caché » de Secrets (grottes des Lacs, salles ensevelies des Sables) ; 2.245.0 : les Sables creux à 815 salles (sables_2, sables_3, sables_4), 15 coffres de bande rattrapés aux Lacs (lacs, lacs_2, lacs_3), les mécanismes de la suite des Nuages ; des créatures plus vives (tools/contentgen/outremonde_creatures_vives.py) ; 2.244.0 : la Mer de nuages à 1 013 salles (nuages_2, nuages_3, nuages_4), une salle cachée de plus aux Racines (r10_17), une façade en mur secret sur chaque chambre de recoin (facade_<x>_<y>) ; 2.243.0 : les Lacs du dessous à 866 salles (lacs_2, lacs_3), les salles cachées accrochées (secret dans le secret) ; 2.242.0 : le platforming durci (tools/levelgen/outremonde_durcir.py), les recoins camouflés, 20 secondes épreuves, les arrivées admin hors des solides ; simulation 57 : des boss plus durs (tools/contentgen/outremonde_boss_durs.py) ; 2.241.0 : le monde gelé (trois abysses, 263 recoins, 163 petites épreuves) ; 30 décembre : les créatures ordinaires plus dangereuses (tools/contentgen/outremonde_durcir.py) ; 2.241.0 : les courants forts et les montures de l'eau (simulation 54) ; 2.240.0 : les tirs propres des créatures des Racines et le cri de chaque région pour ses boss ; quatre régions ouvertes (Sables creux, Forge noyée, Conduits, Lacs du dessous), 1 150 salles, et les boss de la Mer de nuages ; 2.239.0 : la Mer de nuages agrandie, 990 salles ; 2.237.0 : la Mer de nuages sans sol (le trou noir), la bergerie et le Berger des lunes, 934 salles ; 2.236.0 : les trois créatures et les trésors de la Mer de nuages, ses bulles, les montures et les rives du magma ; 2.235.0 : la Mer de nuages, 933 salles, ses mers d'orage bordées de nuage ; 2.232.0 : cinq seigneurs aux Racines, 893 salles ; 2.231.0 : dix créatures de plus aux Racines ; 2.229.0 : les caisses des perchoirs sans « back » ; 2.227.0 : dix créatures de plus aux Racines, L'Écorcé sans plaques (2.226.0 : les champions dans toute leur salle)
const Golden kGolden[] = {
    {"", 0x646824cab1089d12ull},
    {"balise_-10928_2536", 0x5143e64cabcd4576ull},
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
                    sameWorld ? "Le monde livré ne se joue PLUS comme avant alors que ni lui ni son bestiaire n'ont changé. Si une règle "
                                "du jeu a changé exprès (kSimulationVersion, réglages de Nova, vif), réécris kGolden ; sinon c'est "
                                "une régression du moteur : ne réécris rien. Ce que le jeu donne maintenant :"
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
    std::vector<LevelEntity*> weights;
    for (const auto& e : w.entities()) {
        if (dynamic_cast<PushBlockEntity*>(e.get()) || dynamic_cast<CarryBlockEntity*>(e.get())) weights.push_back(e.get());
        if (auto* mp = dynamic_cast<MovingPlatformEntity*>(e.get())) platforms.push_back(mp);
        if (auto* cz = dynamic_cast<CameraZoneEntity*>(e.get())) cameraZones.push_back(cz);
    }
    return platforms == w.movingPlatforms() && cameraZones == w.cameraZones() && weights == w.weights();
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
    // The blocks that hold a pressure plate down (GameWorld::weights), in a level that has some.
    const auto blocks = content.loadLevel("glacior_01");
    CHECK(blocks.has_value());
    LevelData visit = *blocks;
    visit.intro.steps.clear();
    CHECK(w.load(visit));
    w.seedGameplay(levelSeed(visit.id));
    CHECK(!w.weights().empty());
    bool same = kindsAreTheScan(w);
    int step = 0;
    for (const InputFrame& f : playedInputs(0x706c61ull, 600)) {
        stepWorld(w, f, kDt);
        if (++step == 300) w.weights().front()->removed = true;
        same = same && kindsAreTheScan(w);
    }
    CHECK(same);
}

namespace {

/// A save as the versions 2.191 to 2.194 write it: a balise touched, things taken, the map seen (two rooms and a
/// corridor of cells), a bag left on the ground, a portable balise set. Its places are pixels of the delivered file.
Json oldSave(const LevelData& delivered) {
    ExploredMap seen;
    seen.reset(delivered.bounds);
    const outremonde::Layout lay = outremonde::Layout::of(delivered);
    seen.mark(lay.rooms[0].rect);
    seen.mark(lay.rooms[7].rect);
    seen.mark(Rect{lay.rooms[7].rect.x - 320.0f, lay.rooms[7].rect.y + 128.0f, 320.0f, 64.0f});
    outremonde::Save s;
    s.visited = {lay.rooms[0].id, lay.rooms[7].id};
    for (const LevelObject& o : delivered.objects) {
        if (s.balise.empty() && o.type == "checkpoint") s.balise = o.id;
        if (s.taken.size() < 5 && outremonde::keptOnceTaken(o)) s.taken.insert(o.id);
    }
    s.mapCols = seen.cols;
    s.mapRows = seen.rows;
    s.map = seen.seen;
    outremonde::Etat e;
    const Rect in = lay.rooms[7].rect;
    e.chutes.push_back({in.x + 301.37f, in.y + 412.0f, {{"fiole", 2}}});
    e.camp = true;
    e.campX = in.x + 517.123f;
    e.campY = in.y + 288.0f;
    s.objets = e.toJson();
    return s.toJson();
}

/// The delivered world with its file's corner at the world's (origine 0, 0), as every delivered file was until 2.200.0
/// grew it six rooms to the left: the frame the saves of 2.191 to 2.199 were written in, kept for these tests.
std::optional<LevelData> atCorner(const std::optional<LevelData>& delivered) {
    if (!delivered) return std::nullopt;
    LevelData l = *delivered;
    l.metadata["outremonde"]["origine"] = {0, 0};
    return l;
}

/// The delivered world as a file that grew by `dx`, `dy` pixels to the left and upward: everything `dx`, `dy` farther
/// from its corner, the corner that much before the world's.
LevelData grownLeftAndUp(const LevelData& delivered, float dx, float dy) {
    LevelData l = delivered;
    l.bounds.w += dx;
    l.bounds.h += dy;
    for (LevelObject& o : l.objects) {
        o.rect.x += dx;
        o.rect.y += dy;
    }
    Json& om = l.metadata["outremonde"];
    om["origine"] = {-static_cast<int>(dx), -static_cast<int>(dy)};
    for (Json& r : om["rooms"]) {
        r["rect"][0] = r["rect"][0].get<double>() + dx;
        r["rect"][1] = r["rect"][1].get<double>() + dy;
    }
    return l;
}

}  // namespace

// Grand monde, step 2: the frame of the Seuil is frozen. The delivered file sits at the world's corner (origine 0, 0),
// and a save of the 2.191 to 2.194 goes through this version without a byte changed.
TEST_CASE("outremonde grand monde: a save of 2.191-2.194 is read in the delivered world and written back the same, to the byte") {
    std::string err;
    const auto loaded = outremonde::loadLevel(&err);
    CHECK(loaded.has_value());
    // 2.200.0: the world grew six rooms to the left, the Seuil's frame stayed (the same save lands at the same places of
    // the world: the next test, with a file that moved). The rest of this test is the file of before, at the corner.
    if (loaded) CHECK((outremonde::origineOf(*loaded) == Vec2{-6.0f * 1152.0f, 0.0f}));
    const auto level = atCorner(loaded);
    CHECK(level.has_value());
    CHECK(outremonde::origineOf(*level) == Vec2{});
    const Json old = oldSave(*level);
    CHECK(!old["map"].contains("origine"));
    outremonde::Save s = outremonde::Save::fromJson(old);
    s.poser(outremonde::origineOf(*level));
    CHECK(s.toJson().dump() == old.dump());
    // What a visit does with it, as the scene (GameScene::outremondeStart, outremondeSave): the map laid, then kept.
    ExploredMap seen;
    seen.reset(level->bounds);
    CHECK(seen.place(s.map, s.mapCols, s.mapRows, Vec2{static_cast<float>(s.mapX), static_cast<float>(s.mapY)}, level->bounds.pos() + s.repere));
    CHECK(seen.seen == s.map);
    s.objets = outremonde::Etat::fromJson(s.objets, 0).toJson();
    CHECK(s.toJson().dump() == old.dump());
    // A file that says nothing, or nonsense, is at the world's corner.
    LevelData odd = *level;
    for (const Json& v : {Json("left"), Json::array({1, 2, 3}), Json::array({0.5, 0}), Json::array({1.0e9, 0}), Json::array({"a", "b"})}) {
        odd.metadata["outremonde"]["origine"] = v;
        CHECK(outremonde::origineOf(odd) == Vec2{});
    }
}

TEST_CASE("outremonde grand monde: in a world grown to the left and upward, the same save lands at the same places") {
    std::string err;
    const auto level = atCorner(outremonde::loadLevel(&err));
    CHECK(level.has_value());
    const Vec2 d{5.0f * 1152.0f, 2.0f * 640.0f};  // five rooms to the left, two above (as tools/levelgen/outremonde_banc.py at 240 rooms)
    const LevelData grown = grownLeftAndUp(*level, d.x, d.y);
    CHECK((outremonde::origineOf(grown) == Vec2{-d.x, -d.y}));
    const Json old = oldSave(*level);

    outremonde::Save here = outremonde::Save::fromJson(old), there = outremonde::Save::fromJson(old);
    here.poser(outremonde::origineOf(*level));
    there.poser(outremonde::origineOf(grown));
    LevelData a = *level, b = grown;
    const outremonde::Start sa = outremonde::apply(a, here), sb = outremonde::apply(b, there);
    // The balise she comes back to, the bag left on the ground, the portable balise: the same places of the world.
    CHECK(sa.spawn.has_value());
    CHECK(sb.spawn.has_value());
    CHECK(*sb.spawn == *sa.spawn + d);
    CHECK(sa.hearts == sb.hearts);
    CHECK(sa.shards == sb.shards);
    const outremonde::Etat ea = outremonde::Etat::fromJson(here.objets, 0), eb = outremonde::Etat::fromJson(there.objets, 0);
    CHECK(ea.chutes.size() == 1);
    CHECK(eb.chutes.size() == 1);
    CHECK(std::abs(eb.chutes[0].x - (ea.chutes[0].x + d.x)) < 0.01f);
    CHECK(eb.chutes[0].y == ea.chutes[0].y + d.y);
    CHECK(eb.camp);
    CHECK(std::abs(eb.campX - (ea.campX + d.x)) < 0.01f);
    CHECK(eb.campY == ea.campY + d.y);
    const LevelObject* bagA = a.findObject(ea.chutes[0].id());
    const LevelObject* bagB = b.findObject(eb.chutes[0].id());
    CHECK(bagA != nullptr);
    CHECK(bagB != nullptr);
    if (bagA && bagB) CHECK(std::abs(bagB->rect.x - (bagA->rect.x + d.x)) < 0.01f);
    const outremonde::Layout la = outremonde::Layout::of(a), lb = outremonde::Layout::of(b);
    CHECK(la.roomAt({ea.campX, ea.campY - 8.0f}) >= 0);
    CHECK(la.roomAt({ea.campX, ea.campY - 8.0f}) == lb.roomAt({eb.campX, eb.campY - 8.0f}));

    // The map seen: the same cells, five rooms and two rooms farther from the corner.
    ExploredMap ma, mb;
    ma.reset(a.bounds);
    mb.reset(b.bounds);
    CHECK(ma.place(here.map, here.mapCols, here.mapRows, Vec2{}, a.bounds.pos() + here.repere));
    CHECK(mb.place(there.map, there.mapCols, there.mapRows, Vec2{}, b.bounds.pos() + there.repere));
    const int dc = static_cast<int>(d.x / mb.cell), dr = static_cast<int>(d.y / mb.cell);
    int seenA = 0, seenB = 0;
    bool same = true;
    for (int r = 0; r < ma.rows; ++r)
        for (int c = 0; c < ma.cols; ++c) {
            seenA += ma.at(c, r);
            same = same && ma.at(c, r) == mb.at(c + dc, r + dr);
        }
    for (int r = 0; r < mb.rows; ++r)
        for (int c = 0; c < mb.cols; ++c) seenB += mb.at(c, r);
    CHECK(same);
    CHECK(seenA > 0);
    CHECK(seenA == seenB);
    // A map that is not on the cells (a file changed by hand) is refused, nothing marked: the rooms entered are shown.
    ExploredMap off;
    off.reset(b.bounds);
    CHECK(!off.place(there.map, there.mapCols, there.mapRows, Vec2{7.0f, 0.0f}, b.bounds.pos() + there.repere));
    CHECK(off.empty());

    // Kept from the grown world (as GameScene::outremondeSave), the save says the same in the world's frame: what was
    // taken, the balise, the bag and the portable balise where they were; its map tells where its first cell is.
    there.objets = eb.toJson();
    there.mapCols = mb.cols;
    there.mapRows = mb.rows;
    there.map = mb.seen;
    there.mapX = static_cast<int>(std::lround(mb.bounds.x + there.repere.x));
    there.mapY = static_cast<int>(std::lround(mb.bounds.y + there.repere.y));
    const Json kept = there.toJson();
    CHECK(kept["visited"] == old["visited"]);
    CHECK(kept["taken"] == old["taken"]);
    CHECK(kept["checkpoint"] == old["checkpoint"]);
    CHECK(kept["version"] == old["version"]);
    CHECK(kept["map"]["origine"] == Json::array({-static_cast<int>(d.x), -static_cast<int>(d.y)}));
    CHECK(std::abs(kept["objets"]["chutes"][0]["x"].get<double>() - old["objets"]["chutes"][0]["x"].get<double>()) < 0.01);
    CHECK(kept["objets"]["chutes"][0]["y"] == old["objets"]["chutes"][0]["y"]);
    CHECK(std::abs(kept["objets"]["camp"]["x"].get<double>() - old["objets"]["camp"]["x"].get<double>()) < 0.01);
    // …and read again in the delivered world, it shows the same map, and is kept again without moving (no drift).
    outremonde::Save again = outremonde::Save::fromJson(kept);
    again.poser(outremonde::origineOf(*level));
    ExploredMap mc;
    mc.reset(a.bounds);
    CHECK(mc.place(again.map, again.mapCols, again.mapRows, Vec2{static_cast<float>(again.mapX), static_cast<float>(again.mapY)}, a.bounds.pos() + again.repere));
    CHECK(mc.seen == ma.seen);
    outremonde::Save twice = outremonde::Save::fromJson(kept);
    twice.poser(outremonde::origineOf(grown));
    twice.objets = outremonde::Etat::fromJson(twice.objets, 0).toJson();
    CHECK(twice.toJson()["objets"] == kept["objets"]);
}

namespace {

/// A scene of the game opened in a window that shows nothing, `fn` run on it.
template <class Make, class Fn>
void inGame(Make make, Fn fn) {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 960;
    cfg.height = 540;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    auto g = std::make_unique<GameServices>(app);
    g->loadAll();
    g->settings.gameplay.progressBar = 1;  // the bar asked for: only a level with an arrival shows it
    std::unique_ptr<Scene> scene = make(*g);
    CHECK(scene != nullptr);
    if (scene) {
        GameScene* game = static_cast<GameScene*>(scene.get());
        app.pushScene(std::move(scene));
        app.runFrames(1);
        fn(app, *game);
    }
    g->online.shutdown();
    app.shutdown();  // the scenes go while the services are there
}

}  // namespace

// Grand monde: the level's route (buildProgressTrack: a model of the whole level, for the progress bar and the pause's
// « Parcours ») is not drawn up in the Outremonde, a world with no arrival; a level of the campaign keeps its own.
TEST_CASE("outremonde grand monde: no route drawn up in the Outremonde, the campaign keeps its own (headless game loop)") {
    std::vector<float> checkpoints;
    int passed = 0;
    float at = 0.0f;
    inGame([](GameServices& g) { return makeOutremonde(g); }, [&](Application& app, GameScene& game) {
        CHECK(game.inOutremonde());
        CHECK(!game.routeAsked());
        app.runFrames(60);
        CHECK(!game.routeAsked());
        CHECK(!game.pauseRoute(checkpoints, passed, at));
        CHECK(!game.hud().hasProgressTrack());
    });
    inGame([](GameServices& g) { return makeGameScene(g, "sylvanox_01"); }, [&](Application& app, GameScene& game) {
        CHECK(!game.inOutremonde());
        CHECK(game.routeAsked());
        for (int i = 0; i < 6000 && !game.pauseRoute(checkpoints, passed, at); ++i) {  // leaves as soon as the route is there
            app.runFrames(1);
            SDL_Delay(10);
        }
        CHECK(game.pauseRoute(checkpoints, passed, at));
        CHECK(game.hud().hasProgressTrack());
    });
}

// The world grown to the east and to the south only (its corner where it was, more columns and rows): the map kept by a
// save is laid cell by cell, as to the north and west; before the grand monde only the rooms entered were left of it.
TEST_CASE("outremonde grand monde: the map of a save is kept cell by cell when the world grew east or south") {
    std::string err;
    const auto level = outremonde::loadLevel(&err);
    CHECK(level.has_value());
    const outremonde::Save s = outremonde::Save::fromJson(oldSave(*level));
    ExploredMap before, after;
    before.reset(level->bounds);
    CHECK(before.place(s.map, s.mapCols, s.mapRows, Vec2{}, level->bounds.pos()));
    Rect grown = level->bounds;
    grown.w += 3.0f * 1152.0f;
    grown.h += 2.0f * 640.0f;
    after.reset(grown);
    CHECK(after.cols > before.cols);
    CHECK(after.rows > before.rows);
    CHECK(after.place(s.map, s.mapCols, s.mapRows, Vec2{}, grown.pos()));
    bool same = true;
    int seen = 0;
    for (int r = 0; r < after.rows; ++r)
        for (int c = 0; c < after.cols; ++c) {
            same = same && after.at(c, r) == before.at(c, r);  // outside the old map: nothing seen
            seen += after.at(c, r);
        }
    CHECK(same);
    CHECK(seen > 0);
    // A smaller world (a save of a later version read by this one): what lies outside is dropped, the rest is in place.
    ExploredMap smaller;
    smaller.reset(level->bounds);
    CHECK(smaller.place(after.seen, after.cols, after.rows, Vec2{}, level->bounds.pos()));
    CHECK(smaller.seen == before.seen);
    // A list of cells that is not the size it says is no map.
    ExploredMap none;
    none.reset(level->bounds);
    CHECK(!none.place(s.map, s.mapCols + 1, s.mapRows, Vec2{}, level->bounds.pos()));
    std::vector<uint8_t> cut = s.map;
    cut.pop_back();  // a byte short
    CHECK(!none.place(cut, s.mapCols, s.mapRows, Vec2{}, level->bounds.pos()));
    CHECK(!none.place({}, 0, 0, Vec2{}, level->bounds.pos()));  // a save with no map
    CHECK(none.empty());
    // A cell written 2 (« known from a map read », 2.193 and 2.194) is a cell seen, never « known only ».
    std::vector<uint8_t> two = s.map;
    for (uint8_t& v : two) v = v ? 2 : 0;
    ExploredMap read;
    read.reset(level->bounds);
    CHECK(read.place(two, s.mapCols, s.mapRows, Vec2{}, level->bounds.pos()));
    CHECK(read.seen == before.seen);
    CHECK(!read.anyKnownOnly());
}

namespace {

/// The Outremonde opened by the real scene on `level` (a file of the test), the player's save being `save`.
template <class Fn>
void inWorld(const LevelData& level, const Json& save, Fn fn) {
    std::filesystem::create_directories(outremonde::Save::file().parent_path());
    CHECK(FileUtil::writeTextAtomic(outremonde::Save::file(), save.dump()));
    inGame(
        [&](GameServices& g) {
            PlayOptions opt;
            opt.level = level;
            opt.outremonde = true;
            return makeGameScene(g, outremonde::kLevelId, std::move(opt));
        },
        fn);
}

Json savedNow() {
    const auto text = FileUtil::readText(outremonde::Save::file());
    CHECK(text.has_value());
    return text ? Json::parse(*text, nullptr, false) : Json();
}

/// Cells seen by the scene that `wanted` (laid `dc`, `dr` cells farther) does not hold, and the reverse, away from Nova
/// (what she sees around her at the start of a visit is hers too).
int cellsApart(const ExploredMap& got, const ExploredMap& wanted, int dc, int dr, Vec2 nova) {
    int apart = 0;
    for (int r = 0; r < got.rows; ++r)
        for (int c = 0; c < got.cols; ++c) {
            const Vec2 at{got.bounds.x + (static_cast<float>(c) + 0.5f) * got.cell, got.bounds.y + (static_cast<float>(r) + 0.5f) * got.cell};
            if (std::abs(at.x - nova.x) < 1400.0f && std::abs(at.y - nova.y) < 900.0f) continue;
            const int wc = c - dc, wr = r - dr;
            const bool want = wc >= 0 && wr >= 0 && wc < wanted.cols && wr < wanted.rows && wanted.at(wc, wr) != 0;
            apart += (got.at(c, r) == 1) != want ? 1 : 0;
        }
    return apart;
}

}  // namespace

// Grand monde, step 2, by the scene itself (GameScene::outremondeStart, outremondeSave): a save of the 2.191 to 2.194
// opened in a file whose corner is five rooms to the left and two above the world's, then brought back to the delivered
// file. A wrong sign in the scene's conversion fails here.
TEST_CASE("outremonde grand monde: the scene opens a save in a file whose corner moved and writes it back in the world's frame (headless game loop)") {
    std::string err;
    const auto level = atCorner(outremonde::loadLevel(&err));
    CHECK(level.has_value());
    const Vec2 d{5.0f * 1152.0f, 2.0f * 640.0f};
    const LevelData grown = grownLeftAndUp(*level, d.x, d.y);
    const Json old = oldSave(*level);
    const std::filesystem::path file = outremonde::Save::file();
    const auto mine = FileUtil::readText(file);  // (the tests' own folder: put back as it was)

    // What the delivered file gives: the map, the bag, the portable balise (where she starts).
    outremonde::Save here = outremonde::Save::fromJson(old);
    LevelData a = *level;
    const outremonde::Start sa = outremonde::apply(a, here);
    CHECK(sa.spawn.has_value());
    const outremonde::Etat ea = outremonde::Etat::fromJson(here.objets, 0);
    ExploredMap wanted;
    wanted.reset(level->bounds);
    CHECK(wanted.place(here.map, here.mapCols, here.mapRows, Vec2{}, level->bounds.pos()));
    const outremonde::Layout lay = outremonde::Layout::of(*level);

    // 1. In the grown file: everything five rooms and two rooms farther from the file's corner.
    CHECK(ea.camp);
    int cols = 0, rows = 0;
    inWorld(grown, old, [&](Application& app, GameScene& game) {
        CHECK(game.inOutremonde());
        const Vec2 nova = game.world()->player().feet();
        CHECK((std::abs(nova.x - (ea.campX + d.x)) < 4.0f && std::abs(nova.y - (ea.campY + d.y)) < 24.0f));  // she starts at her portable balise, used up by it
        const ExploredMap& got = game.explored();
        cols = got.cols;
        rows = got.rows;
        CHECK(got.cols > wanted.cols);
        CHECK(cellsApart(got, wanted, static_cast<int>(d.x / got.cell), static_cast<int>(d.y / got.cell), nova) == 0);
        CHECK(game.outremondePartie() != nullptr);
        if (const outremonde::Partie* p = game.outremondePartie()) {
            CHECK(!p->etat.camp);
            CHECK(p->etat.chutes.size() == 1);
            if (!p->etat.chutes.empty()) CHECK((std::abs(p->etat.chutes[0].x - (ea.chutes[0].x + d.x)) < 0.01f && p->etat.chutes[0].y == ea.chutes[0].y + d.y));
        }
        app.runFrames(5);
    });
    // Written in the world's frame: the map says where its first cell is, the camp and the bag are where they were.
    // 2.208: the world in two files — the map kept spans this file as it is (grown) and the depths below, as indexed.
    Rect frame{grown.bounds.x - d.x, grown.bounds.y - d.y, grown.bounds.w, grown.bounds.h};
    const outremonde::Monde monde = outremonde::Monde::lire();
    for (size_t i = 1; i < monde.fichiers.size(); ++i) frame = frame.united(monde.fichiers[i].rect);
    ExploredMap world;
    world.reset(frame);
    CHECK(world.cols >= cols);  // (the grown file is shifted here, the depths stay where the index puts them)
    CHECK(world.rows > rows);
    Json kept = savedNow();
    CHECK(kept.is_object());
    CHECK((jfield(jfield(kept, "map"), "origine") == Json::array({static_cast<int>(frame.x), static_cast<int>(frame.y)})));
    CHECK(jfield(jfield(kept, "map"), "columns").get<int>() == world.cols);
    CHECK(jfield(jfield(kept, "map"), "rows").get<int>() == world.rows);
    {
        const outremonde::Etat e = outremonde::Etat::fromJson(jfield(kept, "objets"), 0);
        CHECK(!e.camp);
        CHECK(e.chutes.size() == 1);
        if (!e.chutes.empty()) CHECK((std::abs(e.chutes[0].x - ea.chutes[0].x) < 0.01f && e.chutes[0].y == ea.chutes[0].y));
    }

    // 2. Brought back to the delivered file (a smaller one: the map is cut to it). A room she entered whose cells the
    // cut took away is given back whole — here, a room named in `visited` that the map never held.
    const outremonde::Room& lost = lay.rooms[20];
    kept["visited"].push_back(lost.id);
    inWorld(*level, kept, [&](Application& app, GameScene& game) {
        const Vec2 nova = game.world()->player().feet();
        if (sa.spawn) CHECK((std::abs(nova.x - sa.spawn->x) < 4.0f && std::abs(nova.y - sa.spawn->y) < 24.0f));  // the balise, now
        const ExploredMap& got = game.explored();
        CHECK(got.cols == wanted.cols);
        ExploredMap with = wanted;
        with.mark(lost.rect);
        CHECK(cellsApart(got, with, 0, 0, nova) == 0);
        const Vec2 c = lost.rect.center();
        CHECK(got.at(static_cast<int>((c.x - got.bounds.x) / got.cell), static_cast<int>((c.y - got.bounds.y) / got.cell)) == 1);
        if (const outremonde::Partie* p = game.outremondePartie()) {
            CHECK(p->etat.chutes.size() == 1);
            if (!p->etat.chutes.empty()) CHECK((std::abs(p->etat.chutes[0].x - ea.chutes[0].x) < 0.01f && p->etat.chutes[0].y == ea.chutes[0].y));
        }
        app.runFrames(5);
    });
    // Back in the file of before: the map at the corner of the world it makes with the depths (no « origine » at 0, 0).
    Rect back = level->bounds;
    for (size_t i = 1; i < monde.fichiers.size(); ++i) back = back.united(monde.fichiers[i].rect);
    const Json backMap = jfield(savedNow(), "map");
    if (back.x == 0.0f && back.y == 0.0f) CHECK(!backMap.contains("origine"));
    else CHECK((jfield(backMap, "origine") == Json::array({static_cast<int>(back.x), static_cast<int>(back.y)})));

    // 3. A map that says a place off the cells (a file changed by hand): not laid askew — the rooms entered, whole.
    Json askew = old;
    askew["map"]["origine"] = {7, 3};
    inWorld(*level, askew, [&](Application&, GameScene& game) {
        const ExploredMap& got = game.explored();
        ExploredMap whole;
        whole.reset(level->bounds);
        whole.mark(lay.rooms[0].rect);
        whole.mark(lay.rooms[7].rect);
        CHECK(cellsApart(got, whole, 0, 0, game.world()->player().feet()) == 0);
    });
    // And what is no place at all is the world's corner: text, fractions, numbers out of any world, three of them.
    for (const Json& v : {Json("ouest"), Json::array({0.5, 0}), Json::array({1.0e12, 0}), Json::array({0, -20000000}), Json::array({64, 64, 64}), Json::array({"a", 1}), Json::object()}) {
        Json j = old;
        j["map"]["origine"] = v;
        const outremonde::Save s = outremonde::Save::fromJson(j);
        CHECK((s.mapX == 0 && s.mapY == 0));
        CHECK(s.map == here.map);
    }
    if (mine) FileUtil::writeTextAtomic(file, *mine);
    else std::filesystem::remove(file);
}

// ------------------------------------------------------------------------- the pause map's picture, sent to the graphics card
// 2.238 (docs/PERFORMANCE.md « Les envois à la carte graphique »): the picture of a world explored everywhere, drawn as
// GameScene::renderMapView draws it, each queue the renderer sends logged; what Direct3D 11 takes for them, as SDL fills
// its 8 vertex buffers (SDL_render_d3d11.c: each one sized to the longest queue it got, never smaller, mapped « discard »
// for every queue — a buffer anew from the driver while the card still reads the frame's earlier ones).
//
//   COSMIC_OM_BANC=<an outremonde.json> cosmic_tests "outremonde banc carte"
TEST_CASE("outremonde banc carte: the pause map's picture, the queues sent to the graphics card (COSMIC_OM_BANC)") {
    const char* file = std::getenv("COSMIC_OM_BANC");
    if (!file || !*file) return;
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 1600;
    cfg.height = 900;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    auto j = FileUtil::loadJson(file);
    CHECK(j.has_value());
    auto level = LevelData::fromJson(*j, nullptr);
    CHECK(level.has_value());
    if (!level) return;
    ContentDatabase content;
    content.reload();
    WorldServices sv{app.resources(), app.audio(), content, nullptr, 0.0f, 1.0f};
    auto w = std::make_unique<GameWorld>(sv, WorldMode::Play);
    CHECK(w->load(*level));
    GameRenderer gr;
    Renderer& r = app.renderer();
    gr.build(r, app.resources(), *w);
    // As drawPauseMap: the world's height in a map 620 pixels high, at most 4096 texels wide (MapPicture::kMaxWidth).
    const Rect box = level->bounds;
    const float k = 620.0f / box.h;
    const Rect cover{box.x, box.y, std::min(box.w, MapPicture::kMaxWidth / k), box.h};
    const int tw = static_cast<int>(std::ceil(cover.w * k)), th = static_cast<int>(std::ceil(cover.h * k));
    TexturePtr target = r.createTarget(tw, th, false);
    CHECK(target != nullptr);
    const std::function<bool(const Rect&)> all = [](const Rect&) { return true; };
    Json out;
    out["image"] = std::to_string(tw) + "x" + std::to_string(th);
    auto measure = [&](size_t bound) {
        std::vector<size_t> log;
        r.setMaxBatchVertices(bound);
        for (int pass = 0; pass < 2; ++pass) {  // the second: what a map opened again sends (the first images read)
            while (app.resources().pumpPrefetch(50.0) > 0) {}
            log.clear();
            r.setBatchLog(&log);
            r.setTarget(target);
            WorldView v;
            v.scale = k;
            v.screenW = tw;
            v.screenH = th;
            v.topLeft = cover.pos();
            RenderOptions opt;
            opt.lighting = false;
            opt.mapView = true;
            opt.shown = &all;
            opt.background = false;
            app.resources().beginSmallDraw();
            gr.render(r, app.resources(), *w, v, 1.0f, opt);
            app.resources().endSmallDraw();
            r.setTarget(nullptr);
            r.setBatchLog(nullptr);
        }
        // Direct3D 11 (192 octets for each 6 vertices of an image: 32 a vertex): 8 buffers in turn.
        size_t cap[8] = {}, taken = 0, most = 0, sum = 0;
        for (size_t i = 0; i < log.size(); ++i) {
            const size_t bytes = log[i] * 32;
            size_t& c = cap[i % 8];
            c = std::max(c, bytes);
            taken += c;
            most = std::max(most, bytes);
            sum += bytes;
        }
        // Then a frame of the game after it: about twenty queues of 100 Ko (chunks baked, the lights, the HUD).
        size_t after = 0;
        for (int i = 0; i < 20; ++i) after += std::max(cap[i % 8], size_t{100} << 10);
        r.setMaxBatchVertices(Renderer::kMaxBatchVertices);
        return Json{{"envois", log.size()},
                    {"plus_long_Ko", most >> 10},
                    {"sommets_Mo", static_cast<double>(sum) / (1 << 20)},
                    {"pilote_image_Mo", static_cast<double>(taken) / (1 << 20)},
                    {"pilote_image_suivante_Mo", static_cast<double>(after) / (1 << 20)}};
    };
    out["sans_borne"] = measure(0);
    out["borne"] = measure(Renderer::kMaxBatchVertices);
    std::printf("%s\n", out.dump(1).c_str());
    target.reset();
    w.reset();
    app.shutdown();
}
