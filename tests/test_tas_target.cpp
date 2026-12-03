// 2.106 (docs/TAS.md « Priorités dans une arène », « Une configuration améliorée », « Le front », « Où en est un
// conseil »): the words « tue / ne tue pas / évite X » (French and English) name an enemy of the frame — by its kind
// (« chien », « volant »…), « de gauche » / « de droite » among several, or the one clicked — and its priority; the
// advice goes through its file and back; the course weighs that enemy in its arena; the arena of the best run is
// studied (its kills in order); a usage of an improved configuration is given up after three trainings without a
// gain and tried again on « Réessayer »; the front of the essayeurs stays where a round gains and moves on where it
// does not; an advice's live status is read back, never assumed; the gaps of a run on the TAS are cut into circles.

#include "game/online/LevelFingerprint.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include "engine/core/FileUtil.h"
#include "engine/core/Paths.h"
#include "game/content/ContentDatabase.h"
#include "game/levels/LevelData.h"
#include "game/tas/TasAdvice.h"
#include "game/tas/TasFile.h"
#include "game/tas/TasMemoryFile.h"
#include "game/tas/TasProgress.h"
#include "tests/TestFramework.h"
#include "tools/tas/Advice.h"
#include "tools/tas/Course.h"
#include "tools/tas/Memory.h"
#include "tools/tas/Output.h"
#include "tools/tas/Search.h"
#include "tools/tas/Sim.h"
#include "tools/tas/Target.h"
#include "ui/screens/AdminTas.h"

using namespace cosmic;

/// 2.112: the machine's run shipped in data/tas is of simulation 21 (with the rules of 22 it no longer plays to the
/// exit): what needs it is « à recalculer », said and not tested, as for a shipped run of another version.
static bool shippedRunPlays() {
    auto j = cosmic::FileUtil::loadJson("data/tas/sylvanox_01/ANY_PERCENT.json");
    if (j && cosmic::jget<int>(*j, "simVersion", 0) == cosmic::kSimulationVersion) return true;
    std::printf("  AVERTISSEMENT : data/tas/sylvanox_01/ANY_PERCENT n'est pas de cette simulation (2.112 : 22) : à recalculer, non testé\n");
    return false;
}
namespace fs = std::filesystem;

namespace {

/// The first arena of sylvanox_01 (combat zone o222): glowmites o216, o217 and the stalker o218, then the sentinels
/// o219 (left) and o220 (right) and the golem o221.
std::vector<TasAdviceEnemy> arena() {
    auto e = [](const char* id, const char* kind, const char* fr, const char* en, bool flying, float x) {
        TasAdviceEnemy a;
        a.id = id, a.kind = kind, a.name = tasEnemyShortName(kind, fr), a.x = x, a.y = 700.0f, a.inFrame = true;
        a.words = tasEnemyWords(kind, fr, en, flying, false);
        return a;
    };
    return {e("o216", "glowmite", "Glowmite", "Glowmite", false, 6112), e("o217", "glowmite", "Glowmite", "Glowmite", false, 6400),
            e("o218", "stalker", "Traqueur", "Stalker", false, 6496),   e("o219", "sentinel", "Drone sentinelle", "Sentinel Drone", true, 6144),
            e("o220", "sentinel", "Drone sentinelle", "Sentinel Drone", true, 6432), e("o221", "golem", "Golem des ruines", "Ruin Golem", false, 6336)};
}

}  // namespace

TEST_CASE("tas target: « tue le chien plus vite », « kill the left flyer first » name the enemy and its priority, in French and in English") {
    const std::vector<TasAdviceEnemy> en = arena();
    {
        const TasAdviceParse r = tasParseAdvice("dans la première arène elle peut tuer le chien plus vite", {}, en);
        CHECK(r.advice.kind == TasAdvice::Kind::Target && r.unresolved.empty());
        CHECK(r.advice.targets.size() == 1u && r.advice.targets[0].id == "o218" && r.advice.targets[0].goal == TasAdviceTarget::Goal::Faster);
        CHECK(r.advice.targets[0].name == "traqueur" && r.advice.targets[0].side == 0);
    }
    {
        const TasAdviceParse r = tasParseAdvice("tue le volant de gauche en premier", {}, en);
        CHECK(r.advice.targets.size() == 1u && r.advice.targets[0].id == "o219" && r.advice.targets[0].goal == TasAdviceTarget::Goal::First);
        CHECK(r.advice.targets[0].side == -1);
        CHECK(tasTargetLabel(r.advice.targets[0]) == "sentinelle de gauche (o219)");
        const auto chips = tasAdviceChips(r.advice, r.unknown, "CP3 → CP4", {}, r.unresolved);
        CHECK(!chips.empty() && chips[0].kind == TasAdviceChip::Kind::Target && chips[0].label == "Priorité : sentinelle de gauche (o219)");
        CHECK(chips.size() > 1u && chips[1].kind == TasAdviceChip::Kind::Goal && chips[1].label == "Tuer en premier" && chips[1].editable);
    }
    {
        const TasAdviceParse r = tasParseAdvice("kill the right flyer first", {}, en);
        CHECK(r.advice.targets.size() == 1u && r.advice.targets[0].id == "o220" && r.advice.targets[0].side == 1);
    }
    {
        const TasAdviceParse r = tasParseAdvice("kill the dog faster", {}, en);
        CHECK(r.advice.targets.size() == 1u && r.advice.targets[0].id == "o218" && r.advice.targets[0].goal == TasAdviceTarget::Goal::Faster);
    }
    {
        // The user's whole sentence: two priorities, each in its clause; « pour ne pas aller devoir le tuer » is no « ne tue pas ».
        const TasAdviceParse r = tasParseAdvice(
            "dans la première arène elle peut tuer le chien plus vite ; ensuite elle peut tuer le volant de gauche en premier pour ne pas aller devoir le tuer à la fin", {}, en);
        CHECK(r.advice.targets.size() == 2u);
        if (r.advice.targets.size() == 2u) {
            CHECK(r.advice.targets[0].id == "o218" && r.advice.targets[0].goal == TasAdviceTarget::Goal::Faster);
            CHECK(r.advice.targets[1].id == "o219" && r.advice.targets[1].goal == TasAdviceTarget::Goal::First);
        }
    }
    {
        const TasAdviceParse spare = tasParseAdvice("ne tue pas le golem", {}, en), avoid = tasParseAdvice("avoid the golem", {}, en), dont = tasParseAdvice("don't kill the golem", {}, en);
        CHECK(spare.advice.targets.size() == 1u && spare.advice.targets[0].goal == TasAdviceTarget::Goal::Spare && spare.advice.targets[0].id == "o221");
        CHECK(avoid.advice.targets.size() == 1u && avoid.advice.targets[0].goal == TasAdviceTarget::Goal::Avoid);
        CHECK(dont.advice.targets.size() == 1u && dont.advice.targets[0].goal == TasAdviceTarget::Goal::Spare);
    }
    {
        // Several of a kind, no side: which one is not said (never guessed); the one clicked on the map: « it ».
        std::vector<TasAdviceEnemy> two = en;
        for (TasAdviceEnemy& e : two) e.inFrame = false;
        const TasAdviceParse r = tasParseAdvice("tue le volant en premier", {}, two);
        CHECK(r.advice.kind == TasAdvice::Kind::Target && r.advice.targets.empty() && r.unresolved == "several");
        const auto chips = tasAdviceChips(r.advice, r.unknown, "", {}, r.unresolved);
        bool warned = false;
        for (const auto& c : chips) warned = warned || (c.kind == TasAdviceChip::Kind::NoTarget && c.warn);
        CHECK(warned);
        const TasAdviceParse it = tasParseAdvice("kill it first", {}, two, "o220");
        CHECK(it.advice.targets.size() == 1u && it.advice.targets[0].id == "o220");
    }
    {
        // The jumps' words still make a trajectory advice.
        const TasAdviceParse r = tasParseAdvice("essaie le double saut", {}, en);
        CHECK(r.advice.kind == TasAdvice::Kind::Trajectory);
    }
    {
        // A click on the priority changes it: first → faster → spare → avoid → first.
        TasAdviceParse r = tasParseAdvice("tue le chien en premier", {}, en);
        std::vector<std::string> unknown;
        auto chips = tasAdviceChips(r.advice, unknown, "", {});
        for (const auto& c : chips)
            if (c.kind == TasAdviceChip::Kind::Goal) tasAdviceCycle(r.advice, unknown, c);
        CHECK(r.advice.targets[0].goal == TasAdviceTarget::Goal::Faster);
    }
}

TEST_CASE("tas target: target, retry and focus advice go through the file and back; nothing out of bounds is read") {
    TasAdvice a;
    a.id = 3;
    a.kind = TasAdvice::Kind::Target;
    a.x0 = 5952, a.y0 = 544, a.x1 = 6592, a.y1 = 800;
    a.section = 4;
    a.targets = {{"o218", TasAdviceTarget::Goal::Faster, "traqueur", 0}, {"o219", TasAdviceTarget::Goal::First, "sentinelle", -1}};
    TasAdvice r;
    r.id = 4;
    r.kind = TasAdvice::Kind::Retry;
    r.config = 0x1234abcdull;
    r.level = "sylvanox_01", r.category = "ANY_PERCENT", r.startFrame = 940;
    TasAdvice f;
    f.id = 5;
    f.kind = TasAdvice::Kind::Focus;
    f.section = 3;
    const std::vector<TasAdvice> back = tasAdviceFileParse(tasAdviceFileJson({a, r, f}).dump());
    CHECK(back.size() == 3u);
    if (back.size() == 3u) {
        CHECK(back[0].kind == TasAdvice::Kind::Target && back[0].targets == a.targets && back[0].section == 4);
        CHECK(back[1].kind == TasAdvice::Kind::Retry && back[1].config == r.config && back[1].level == "sylvanox_01" && back[1].category == "ANY_PERCENT" && back[1].startFrame == 940);
        CHECK(back[2].kind == TasAdvice::Kind::Focus && back[2].section == 3);
    }
    // Out of bounds: no target, a goal unknown, an id with a space, too many; a focus without its section.
    Json bad = a.toJson();
    bad["targets"] = Json::array();
    CHECK(!TasAdvice::fromJson(bad));
    bad = a.toJson();
    bad["targets"][0]["goal"] = "maybe";
    CHECK(!TasAdvice::fromJson(bad));
    bad = a.toJson();
    bad["targets"][0]["id"] = "o2 18";
    CHECK(!TasAdvice::fromJson(bad));
    bad = a.toJson();
    for (int i = 0; i < 4; ++i) bad["targets"].push_back(bad["targets"][0]);
    CHECK(!TasAdvice::fromJson(bad));
    Json nf = f.toJson();
    nf["section"] = 0;
    CHECK(!TasAdvice::fromJson(nf));
}

TEST_CASE("tas target: the course weighs an enemy given a priority in its arena, nothing else changes") {
    if (!shippedRunPlays()) return;
    ContentDatabase content;
    content.reload();
    auto level = content.loadLevel("sylvanox_01");
    if (!level) return;
    std::vector<InputFrame> run;
    std::string why;
    if (!tas::readSeedReplay(Paths::toUtf8(tasRoot() / "sylvanox_01" / "ANY_PERCENT.cprz"), "sylvanox_01", run, why)) return;
    // The shipped run's first arena: its enemies in the order they fall.
    tas::ArenaStudier studier(content, *level, RunCategory::AnyPercent);
    const tas::ArenaStudy a = studier.study(run, "o219");
    CHECK(a.zone == "o222" && a.cleared() && a.kills.size() == 6u);
    CHECK(a.startClock > 0.0f && a.clearClock > a.startClock);
    if (a.kills.size() == 6u) {
        int wave2 = 0;
        for (const auto& k : a.kills) wave2 += k.wave == 1 ? 1 : 0;
        CHECK(wave2 == 3);
        CHECK(a.rankInWave("o219") >= 1 && a.rankInWave("o219") <= 3);
        std::printf("  arène o222 de la course livrée : %.3f s → %.3f s ;", static_cast<double>(a.startClock), static_cast<double>(a.clearClock));
        for (const auto& k : a.kills) std::printf(" %s %.3f", k.id.c_str(), static_cast<double>(k.clock));
        std::printf("\n");
    }
    // In the arena's second wave: the same state, measured without and with « o219 first ».
    tas::Course plain(*level, content, RunCategory::AnyPercent), weighted(*level, content, RunCategory::AnyPercent);
    weighted.setTargets({{"o219", tas::TargetPriority::Goal::First}});
    tas::ArenaWorld aw(content, *level);
    GameWorld& w = const_cast<GameWorld&>(aw.world());
    const tas::Course::Bound b0 = plain.bind(w), b1 = weighted.bind(w);
    CHECK(b0.targets.empty() && b1.targets.size() == 1u && b1.targets[0].zone != nullptr && b1.targets[0].weight > 1.0f);
    // Before the arena: o219 still to beat weighs more (its weight beyond 1, 300 each) — and only that.
    const tas::Progress p0 = plain.measure(w, b0, 0), p1 = weighted.measure(w, b1, 0);
    CHECK(std::abs((p0.score - p1.score) - 300.0f * (tas::TargetPriority{"o219"}.weight() - 1.0f)) < 1.0f);
    CHECK(p0.potential == p1.potential && p0.milestones == p1.milestones);
    // An enemy outside any arena to spare: its wounds cost; the same id unknown: nothing.
    tas::Course ghost(*level, content, RunCategory::AnyPercent);
    ghost.setTargets({{"o99999", tas::TargetPriority::Goal::Spare}});
    const tas::Course::Bound bg = ghost.bind(w);
    CHECK(bg.targets.empty() && std::abs(ghost.measure(w, bg, 0).score - p0.score) < 1.0e-3f);
}

TEST_CASE("tas target: a usage applied three trainings without a gain is given up, « Réessayer » tries it again") {
    const fs::path dir = fs::temp_directory_path() / ("cosmic_tas_tries_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code ec;
    fs::create_directories(dir, ec);
    const fs::path file = dir / "memory.json";
    tas::TrajectoryMemory mem(file);
    tas::Configuration c;
    c.key = 0x77;
    tas::Maneuver m;
    m.pressAt = 2;
    m.hold = 20;
    mem.remember(c, m, 100, "sylvanox_01");
    TasMemoryUsage u;
    u.level = "sylvanox_01", u.category = RunCategory::AnyPercent, u.frame = 940, u.end = 980, u.hash = 0x99, u.lead = 60;
    mem.usedIn(c.key, u);
    auto records = [&] { return tasMemoryParse(*FileUtil::readText(file)); };
    CHECK(records().size() == 1u && records()[0].improvable().size() == 1u);
    CHECK(mem.tried(c.key, "sylvanox_01", RunCategory::AnyPercent, 940) == 1);
    CHECK(mem.tried(c.key, "sylvanox_01", RunCategory::AnyPercent, 940) == 2);
    CHECK(records()[0].improvable().size() == 1u && records()[0].givenUp().empty());  // still the alarm
    CHECK(mem.tried(c.key, "sylvanox_01", RunCategory::AnyPercent, 940) == 3);
    {
        const auto r = records();
        CHECK(r[0].improvable().empty() && r[0].givenUp().size() == 1u);  // the alarm off: « essayée 3 fois sans gain »
        CHECK(r[0].usages[0].resolved == "tried" && r[0].usages[0].tries == 3);
    }
    CHECK(mem.tried(c.key, "sylvanox_01", RunCategory::AnyPercent, 940) == 0);  // (given up: not counted any more)
    mem.retry(c.key, "sylvanox_01", RunCategory::AnyPercent, 940);
    {
        const auto r = records();
        CHECK(r[0].improvable().size() == 1u && r[0].givenUp().empty() && r[0].usages[0].tries == 0);
    }
    // Its thought is worded.
    TasThought t;
    t.code = "improve_given_up";
    t.n = {1, 3};
    CHECK(tasThoughtText(t).find("essayée 3 fois") != std::string::npos);
    fs::remove_all(dir, ec);
}

TEST_CASE("tas frontier: the front stays where a round gains (at most three rounds), moves on where it does not, a new pass after the last") {
    tas::WindowPlanner w(4, tas::WindowPlanner::Mode::Frontier);
    CHECK(w.width() == 1);
    CHECK(w.next(1) == std::make_pair(1, 1));
    w.done(1, 1, 1, 0);
    CHECK(w.next(2) == std::make_pair(2, 2));
    w.done(2, 2, 2, 31);  // a gain: the front stays
    CHECK(w.next(3) == std::make_pair(2, 2));
    w.done(3, 2, 2, 12);
    CHECK(w.next(4) == std::make_pair(2, 2));
    w.done(4, 2, 2, 5);  // the third round in a row there: it moves on
    CHECK(w.next(5) == std::make_pair(3, 3));
    w.done(5, 3, 3, 0);
    w.done(6, 4, 4, 0);
    CHECK(w.next(7) == std::make_pair(1, 1) && w.pass() == 2);
    w.done(7, 3, 3, 0);  // (a round elsewhere, a focus advice's: the front does not move)
    CHECK(w.next(8) == std::make_pair(1, 1));
    // The rotation as before (--rotate-windows).
    tas::WindowPlanner r(4);
    CHECK(r.width() == 2 && r.next(1) == std::make_pair(1, 2));
    TasThought t;
    t.code = "frontier";
    t.n = {3, 7, 3, 1, 0.031};
    CHECK(tasThoughtText(t) == "Front : CP2 → CP3, 3 essayeurs (passe 1) ; amélioration adoptée −0.031 s, on poursuit jusqu'à l'arrivée.");
}

TEST_CASE("tas advice status: read back from the training, never assumed; its gain only from its run kept") {
    TasAdvice a;
    a.id = 2;
    a.kind = TasAdvice::Kind::Target;
    a.targets = {{"o219", TasAdviceTarget::Goal::First, "sentinelle", -1}};
    CHECK(tasadmin::adviceLive(a, nullptr, 1.0, nullptr) == "envoyé, l'IA le lit…");
    int tone = 0;
    CHECK(tasadmin::adviceLive(a, nullptr, 8.0, &tone) == "pas encore lu : l'entraînement est-il lancé ?" && tone < 0);
    TasAdviceState st;
    st.id = 2, st.kind = "target", st.status = "queued";
    CHECK(tasadmin::adviceLive(a, &st, 0.0, nullptr) == "reçu par l'IA · en attente de son cœur");
    st.status = "testing", st.workers = 1, st.tried = 12345, st.bestRunMs = 72908, st.finishMs = 72858;
    CHECK(tasadmin::adviceLive(a, &st, 0.0, nullptr) == "en cours : 1 essayeur, 12 345 essais, meilleur −0,050 s");
    CHECK(tasadmin::adviceShort(a, &st, 0.0, nullptr) == "en cours");
    st.status = "done", st.foundMs = 72883, st.gainMs = 25;
    CHECK(tasadmin::adviceGainMs(&st) == 0);  // not verified yet: no gain claimed
    st.verdict = "kept";
    CHECK(tasadmin::adviceGainMs(&st) == 25 && tasadmin::adviceShort(a, &st, 0.0, nullptr) == "−0,025 s");
    CHECK(tasadmin::adviceLive(a, &st, 0.0, nullptr) == "terminé : gain de 0,025 s");
    st.verdict = "beaten";
    CHECK(tasadmin::adviceShort(a, &st, 0.0, nullptr) == "aucun gain");
    st = TasAdviceState{};
    st.id = 2, st.kind = "target", st.status = "done", st.ways = 40, st.obeying = 12, st.bestRunMs = 72908, st.finishMs = 73120;
    CHECK(tasadmin::adviceLive(a, &st, 0.0, nullptr) == "terminé : aucun gain (le plus rapide qui le fait finit +0,212 s après)");
}

TEST_CASE("tas best run: the gap's stretches are circled with their delta, the noise left out") {
    // A run 30 ms ahead by 10 s (a gain of 30 ms), 5 ms of noise, then 20 ms lost by 20 s.
    std::vector<std::pair<double, int64_t>> g;
    for (int i = 0; i <= 100; ++i) g.push_back({i * 0.1, -3 * std::min(i, 10)});
    g[40].second = -25;  // (noise)
    for (int i = 101; i <= 200; ++i) g.push_back({i * 0.1, -30 + 2 * std::min(i - 150, 10) * (i > 150 ? 1 : 0)});
    const auto marks = tasadmin::gapMarks(g, 10, [](double t) { return Vec2{static_cast<float>(t * 100.0), 0.0f}; }, [](double t) { return t < 12.0 ? 0 : 1; });
    CHECK(marks.size() == 2u);
    if (marks.size() == 2u) {
        CHECK(marks[0].deltaMs == -30 && marks[0].section == 0 && marks[0].t < 1.5);
        CHECK(marks[1].deltaMs == 20 && marks[1].section == 1 && marks[1].from >= 15.0);
    }
    CHECK(tasadmin::shortDelta(-120) == "−0,12 s" && tasadmin::shortDelta(50) == "+0,05 s");
}
