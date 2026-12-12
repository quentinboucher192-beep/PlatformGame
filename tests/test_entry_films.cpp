// Titan 20 / Horloger 4 (docs/RAIDS.md §51, docs/HORLOGER.md §25): the entry films of the raids' fifteen gigaboss. At the
// group's first arrival in the arena of a gigaboss (by a passage, the gigaboss still there), the simulation holds that zone
// a fixed number of steps (the transition, the film, its fade): nobody moves there, its gigaboss stays dormant, the bots
// wait, then the fight starts as before. Once per instance (never again on a return, never in an instance begun in the
// arena). The server knows the same steps (server/src/raidEntryFilms.json); the films, their art (the transitions, the
// arenas' doors) are drawn with textures only.

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "engine/animation/Animation.h"
#include "engine/audio/AudioSystem.h"
#include "engine/core/FileUtil.h"
#include "engine/core/Paths.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/BossStories.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/ArenaStyles.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/Entities.h"
#include "game/raid/EntryFilms.h"
#include "game/raid/RaidBranch.h"
#include "game/raid/RaidRun.h"
#include "tests/TestFramework.h"
#include "ui/screens/ArenaTransition.h"

using namespace cosmic;

#ifdef _WIN32
#define COSMIC_EF_NULL "NUL"
#else
#define COSMIC_EF_NULL "/dev/null"
#endif

namespace {

struct Svc {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    Svc() {
        content.reload();
        res.init(nullptr, &audio);
    }
    WorldServices ws() { return WorldServices{res, audio, content, nullptr, 0.0f, 1.0f}; }
};

std::vector<InputFrame> seats(int players, InputFrame f = {}) {
    std::vector<InputFrame> out(raid::kMaxInstancePlayers, f);
    for (int k = players; k < raid::kMaxInstancePlayers; ++k) {
        out[static_cast<size_t>(k)] = InputFrame{};
        out[static_cast<size_t>(k)].flags = InputFrame::Vacant;
    }
    return out;
}

void stepN(raid::RaidRun& run, int players, int n, uint32_t mask, InputFrame f = {}) {
    for (int t = 0; t < n; ++t) {
        auto fr = seats(players, f);
        run.step(fr.data(), static_cast<int>(fr.size()), mask);
    }
}

/// Titan 22 / Horloger 5 (docs/RAIDS.md §54): one step with « Interagir » pressed by seat 0 (a passage is taken with it).
void pressIn(raid::RaidRun& run, int players, uint32_t mask) {
    auto fr = seats(players);
    fr[0].held = fr[0].pressed = 1u << static_cast<int>(Action::Interact);
    run.step(fr.data(), static_cast<int>(fr.size()), mask);
}

InputFrame right() {
    InputFrame f;
    f.held = 1u << static_cast<int>(Action::MoveRight);
    f.moveX = 127;
    return f;
}

const raid::Passage* passageTo(const raid::RaidRun& run, int zone, int to) {
    const raid::ZoneRules* r = run.rulesOf(zone);
    if (!r) return nullptr;
    for (const raid::Passage& p : r->passages)
        if (p.to == to) return &p;
    return nullptr;
}

std::string readSource(const std::string& rel) {
    std::ifstream in(Paths::installDir() / rel, std::ios::binary);
    if (!in) return {};
    std::ostringstream os;
    os << in.rdbuf();
    return os.str();
}

/// The right arm (Pyroclast): every objective but its gigaboss, so that its lair is open.
struct Arm {
    const raid::Branch& b;
    uint32_t mask = 0;
    explicit Arm(const raid::Branch& br) : b(br) {
        for (const raid::ObjectiveInfo& o : b.objectives)
            if (o.role != "gigaboss") mask |= 1u << o.index;
    }
};

/// Seat 0 from zone 7 through the lair's vestiaire (its « Prêts » plate) into the lair (zone 8): the steps it took.
int intoLair(raid::RaidRun& run, int players, uint32_t mask) {
    const raid::Passage* toLair = passageTo(run, 7, 8);
    CHECK(toLair != nullptr);
    if (!toLair) return 0;
    stepN(run, players, 2, mask);
    run.worldOf(7)->playerAt(0).teleportTo({toLair->rect.center().x, toLair->rect.bottom() - 1.0f});
    int steps = 0;
    for (; steps < 20 && run.zoneOf(0) != raid::kLairArmory; ++steps) pressIn(run, players, mask);
    CHECK(run.zoneOf(0) == raid::kLairArmory);
    const raid::ZoneRules& ar = *run.rulesOf(raid::kLairArmory);
    run.worldOf(raid::kLairArmory)->playerAt(0).teleportTo({ar.coops[0].rect.center().x, ar.coops[0].rect.bottom() - 1.0f});
    for (; steps < 60 && run.zoneOf(0) == raid::kLairArmory; ++steps) stepN(run, players, 1, mask);
    CHECK(run.zoneOf(0) == 8);
    return steps;
}

}  // namespace

TEST_CASE("entry films: fifteen films, the game's table and the server's the same, each film of its length") {
    const auto& films = raid::entryFilms();
    CHECK(films.size() == 15u);
    const std::optional<Json> server = FileUtil::loadJson(Paths::installDir() / "server" / "src" / "raidEntryFilms.json");
    if (!server) {
        std::printf("  (server/src/raidEntryFilms.json absent : comparaison avec le serveur sautée)\n");
    } else {
        const Json& list = (*server)["films"];
        CHECK(list.size() == films.size());
        for (size_t i = 0; i < films.size() && i < list.size(); ++i) {
            const Json& j = list[i];
            CHECK(jstr(j, "boss") == films[i].boss);
            CHECK(jstr(j, "film") == films[i].film);
            CHECK(jstr(j, "catalog") == films[i].catalog);
            CHECK(jstr(j, "raid") == films[i].raid);
            CHECK(j.value("bit", -1) == films[i].bit);
            CHECK(std::abs(j.value("seconds", 0.0) - static_cast<double>(films[i].seconds)) < 1e-6);
            CHECK(j.value("hold_ticks", 0u) == raid::entryHoldTicks(films[i]));
        }
    }
    std::set<int> bits;
    std::set<int> styles;
    for (const raid::EntryFilm& f : films) {
        bits.insert(f.bit);
        CHECK(f.seconds >= 8.0f);
        CHECK(f.seconds <= 12.0f);
        CHECK(raid::entryFilmOf(f.boss) == &f);
        CHECK(raid::entryFilmById(f.film) == &f);
        // The hold: the transition, the film, its fade, in whole steps.
        CHECK(raid::entryHoldTicks(f) == static_cast<uint32_t>(std::lround((raid::kEntryLead + f.seconds + raid::kEntryFade) * kSimHz)));
        std::string err;
        const auto film = story::loadFilm(Paths::dataDir() / "raids" / (std::string(f.film) + ".json"), &err);
        if (!film) std::printf("  %s : %s\n", f.film, err.c_str());
        CHECK(film.has_value());
        if (film) {
            CHECK(!film->title.empty());
            CHECK(!film->shots.empty());
            CHECK(std::abs(story::duration(*film) - f.seconds) < 0.01f);
        }
        CHECK(std::filesystem::exists(Paths::assetsDir() / "ui" / "films" / (std::string(f.film) + ".png")));
        // Its arena's style: one of the raids' fifteen, its transition's sheet with its two clips.
        const int style = arenaStyleOf(f.boss);
        CHECK(style >= 0);
        CHECK(style < kRaidArenaStyles);
        styles.insert(style);
        const std::string sheet = ArenaTransition::sheetOf(style);
        const std::optional<Json> j = FileUtil::loadJson(Paths::assetsDir() / sheet);
        CHECK(j.has_value());
        if (j) {
            const auto set = AnimationSet::fromJson(*j, sheet);
            CHECK(set != nullptr);
            CHECK(set->clip("close") != nullptr);
            CHECK(set->clip("open") != nullptr);
            if (set->clip("close")) CHECK(set->clip("close")->frameCount() == 8);
            if (set->clip("open")) CHECK(set->clip("open")->frameCount() == 12);
        }
    }
    CHECK(bits.size() == 15u);
    CHECK(*bits.rbegin() == 14);
    CHECK(styles.size() == 15u);
    CHECK(raid::entryFilmOf("kraken") == nullptr);  // the campaign's giga-boss: no film, no hold
}

TEST_CASE("entry films: the transition's images follow its time (0.4 s closing, 0.7 s opening), covering at the switch") {
    CHECK(std::string(ArenaTransition::frameAt(0.0f, 8, 12).first) == "close");
    CHECK(ArenaTransition::frameAt(0.0f, 8, 12).second == 0);
    CHECK(ArenaTransition::frameAt(0.399f, 8, 12).second == 7);
    CHECK(std::string(ArenaTransition::frameAt(0.4f, 8, 12).first) == "open");
    CHECK(ArenaTransition::frameAt(0.4f, 8, 12).second == 0);
    CHECK(ArenaTransition::frameAt(1.099f, 8, 12).second == 11);
    CHECK(ArenaTransition::frameAt(5.0f, 8, 12).second == 11);
    ArenaTransition t;
    t.start(arenaStyleOf("skullmaw"));
    CHECK(t.active());
    t.update(0.5f);
    CHECK(t.active());
    t.update(0.65f);
    CHECK(!t.active());  // over: the arena alone
    t.start(arenaStyleOf("kraken"));  // the campaign: no transition (the same level)
    CHECK(!t.active());
}

TEST_CASE("entry films: the arenas' doors, in the style of their gigaboss (the raids' vestiaires, the campaign's arenas)") {
    const std::optional<Json> j = FileUtil::loadJson(Paths::assetsDir() / "animations" / "arena_doors.json");
    CHECK(j.has_value());
    if (!j) return;
    const auto set = AnimationSet::fromJson(*j, "animations/arena_doors.json");
    CHECK(set != nullptr);
    for (int s = 0; s < kArenaStyles; ++s) {
        const std::string b = arenaStyleBoss(s);
        for (const char* clip : {"_closed", "_opening", "_open", "_closing"}) {
            if (!set->clip(b + clip)) std::printf("  arena_doors : clip « %s%s » absent\n", b.c_str(), clip);
            CHECK(set->clip(b + clip) != nullptr);
        }
        if (const AnimationClip* c = set->clip(b + "_opening")) CHECK(c->next == b + "_open");
        if (const AnimationClip* c = set->clip(b + "_closing")) CHECK(c->next == b + "_closed");
        CHECK(arenaStyleOf(b) == s);
    }
    // The campaign's seven giga-boss's arenas: their two doors in their style.
    Svc svc;
    for (const auto& [level, boss] : {std::pair{"confins_01", "pyrrhax"}, std::pair{"confins_03", "kraken"}, std::pair{"noyau_03", "singularis"}}) {
        const auto data = svc.content.loadLevel(level);
        CHECK(data.has_value());
        if (!data) continue;
        GameWorld w(svc.ws(), WorldMode::Play);
        CHECK(w.load(*data));
        int styled = 0;
        for (const LevelObject& o : data->objects)
            if (o.type == "door")
                if (auto* d = dynamic_cast<DoorEntity*>(w.entity(o.id)); d && d->style() == arenaStyleOf(boss)) ++styled;
        if (styled != 2) std::printf("  %s : %d porte(s) au style de %s\n", level, styled, boss);
        CHECK(styled == 2);
    }
}

TEST_CASE("entry films: their art and their files are their generators' output; drawn with textures only") {
    for (const char* rel : {"ui/screens/ArenaTransition.cpp", "ui/screens/ArenaEntry.cpp"}) {
        const std::string src = readSource(rel);
        if (src.empty()) {
            std::printf("  (sources absentes : vérification des formes brutes sautée)\n");
            break;
        }
        for (const char* shape : {"fillRect(", "drawRect(", "drawLine(", "drawRing(", "drawArc(", "fillTriangle(", "fillCircle(", "drawCircle(",
                                  "fillRoundedRect(", "drawRoundedRect(", "fillConvexPolygon(", "fillGradientV(", "fillGradientH(", "drawGeometry(",
                                  "fillWorldRect(", "drawWorldLine(", "fillRoundedRectGradient("}) {
            if (src.find(shape) != std::string::npos) std::printf("  %s : %s\n", rel, shape);
            CHECK(src.find(shape) == std::string::npos);
        }
    }
    if (std::system("python3 -c \"import numpy, PIL\" > " COSMIC_EF_NULL " 2>&1") != 0) {
        std::printf("  (python3 + numpy + Pillow absents : vérification des générateurs sautée)\n");
        return;
    }
    CHECK(std::system("python3 tools/assetgen/characters/arena_art.py --check > " COSMIC_EF_NULL " 2>&1") == 0);
    CHECK(std::system("python3 tools/levelgen/entry_films.py --check > " COSMIC_EF_NULL " 2>&1") == 0);
}

TEST_CASE("entry films: the group's first arrival in Pyroclast's lair holds it for its film (nobody moves, the gigaboss waits), once") {
    Svc svc;
    const Arm arm(*raid::Branch::builtin());
    const raid::EntryFilm* film = raid::entryFilmOf("pyroclast");
    CHECK(film != nullptr);
    if (!film) return;
    const uint32_t hold = raid::entryHoldTicks(*film);
    raid::RaidRun run(svc.ws(), arm.b, raid::kMaxInstancePlayers);
    run.setQuiet(true);
    CHECK(run.begin(arm.mask, 7));
    CHECK(run.entryHold(8) == nullptr);
    intoLair(run, 2, arm.mask);
    // Held from the step of the arrival: its film, its steps.
    CHECK(run.entryHold(8) == film);
    CHECK(run.entryHoldTotal(8) == hold);
    CHECK(run.entryHoldElapsed(8) == 0u);
    CHECK((run.entrySeen() >> 8) & 1u);
    auto reports = run.takeReports();
    uint32_t arrival = 0;
    for (const raid::Report& r : reports)
        if (r.kind == raid::Report::Kind::Zones && r.zone == 8) arrival = r.tick;
    CHECK(arrival == run.tick());
    // Frozen: the player holding « right » does not move; the gigaboss stays waiting even with the player in its arena.
    GameWorld& w = *run.worldOf(8);
    const raid::ArenaInfo& arena = run.rulesOf(8)->arena;
    w.playerAt(0).teleportTo({arena.rect.center().x, arena.rect.bottom() - 40.0f});
    const Vec2 at = w.playerAt(0).feet();
    stepN(run, 2, static_cast<int>(hold) - 2, arm.mask, right());
    CHECK(run.entryHold(8) == film);
    CHECK(run.entryHoldElapsed(8) == hold - 2);
    CHECK(std::abs(w.playerAt(0).feet().x - at.x) < 0.01f);
    const raid::Gigaboss* gb = run.gigabossOf(8);
    CHECK(gb != nullptr);
    if (gb) CHECK(!gb->engaged());
    for (const raid::Report& r : run.takeReports()) CHECK(r.kind != raid::Report::Kind::Boss);
    // Over: the fight starts as before (its first report never before the hold's end).
    stepN(run, 2, 2, arm.mask);
    CHECK(run.entryHold(8) == nullptr);
    uint32_t fight = 0;
    for (int t = 0; t < 1200 && fight == 0; ++t) {
        stepN(run, 2, 1, arm.mask, right());
        for (const raid::Report& r : run.takeReports())
            if (r.kind == raid::Report::Kind::Boss && fight == 0) fight = r.tick;
    }
    CHECK(fight != 0u);
    CHECK(fight >= arrival + hold);
    // Back to the vestiaire and in again: never a second time in this instance.
    const raid::Passage* back = passageTo(run, 8, 7);
    if (back) {
        run.worldOf(8)->playerAt(0).teleportTo({back->rect.center().x, back->rect.bottom() - 1.0f});
        for (int t = 0; t < 20 && run.zoneOf(0) == 8; ++t) pressIn(run, 2, arm.mask);
        CHECK(run.zoneOf(0) == 7);
        // The vestiaire's « Prêts » plate opened its door once for the instance: now its passage is taken with « Interagir ».
        const raid::Passage* toArmory = passageTo(run, 7, 8);
        if (run.zoneOf(0) == 7 && toArmory) {
            run.worldOf(7)->playerAt(0).teleportTo({toArmory->rect.center().x, toArmory->rect.bottom() - 1.0f});
            for (int t = 0; t < 20 && run.zoneOf(0) == 7; ++t) pressIn(run, 2, arm.mask);
        }
        const raid::Passage* again = run.zoneOf(0) == raid::kLairArmory ? passageTo(run, raid::kLairArmory, 8) : nullptr;
        CHECK(again != nullptr);
        if (again) {
            run.worldOf(raid::kLairArmory)->playerAt(0).teleportTo({again->rect.center().x, again->rect.bottom() - 1.0f});
            for (int t = 0; t < 20 && run.zoneOf(0) == raid::kLairArmory; ++t) pressIn(run, 2, arm.mask);
            CHECK(run.zoneOf(0) == 8);
            CHECK(run.entryHold(8) == nullptr);
        }
    }
}

TEST_CASE("entry films: an instance begun in the arena (a retake there) plays no film; the hold is the same on two runs (lockstep)") {
    Svc svc;
    const Arm arm(*raid::Branch::builtin());
    {
        raid::RaidRun run(svc.ws(), arm.b, raid::kMaxInstancePlayers);
        run.setQuiet(true);
        CHECK(run.begin(arm.mask, 8));
        stepN(run, 2, 5, arm.mask);
        CHECK(run.entryHold(8) == nullptr);
    }
    raid::RaidRun a(svc.ws(), arm.b, raid::kMaxInstancePlayers), b(svc.ws(), arm.b, raid::kMaxInstancePlayers);
    a.setQuiet(true);
    b.setQuiet(true);
    CHECK(a.begin(arm.mask, 7));
    CHECK(b.begin(arm.mask, 7));
    intoLair(a, 2, arm.mask);
    intoLair(b, 2, arm.mask);
    CHECK(a.hash() == b.hash());
    for (int k = 0; k < 6; ++k) {
        stepN(a, 2, 300, arm.mask, right());
        stepN(b, 2, 300, arm.mask, right());
        CHECK(a.hash() == b.hash());
        CHECK(a.entryHoldElapsed(8) == b.entryHoldElapsed(8));
    }
}
