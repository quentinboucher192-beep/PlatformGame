// The TAS's mind (tools/tas/Trajectory.h, Memory.h, Director.h; docs/TAS.md « L'IA du TAS »): the
// memory keeps the best maneuver of a configuration (a larger lead replaces it, a smaller one does
// not), on disk and back, a broken file being an empty memory; on a machine's run of sylvanox_01
// (ANY%, tests/TasFixtures.h's, the simulation 22), the trajectories find the double jump at 62.8 s
// (more than a second ahead), and the second time the memory plays it at once; a join that keeps a
// lead to CP1 is offered to a branch; the run never goes through a solid; every thought is worded,
// and the progress file keeps the mind.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "engine/core/FileUtil.h"
#include "engine/core/Paths.h"
#include "game/content/ContentDatabase.h"
#include "game/levels/LevelData.h"
#include "game/online/LevelFingerprint.h"
#include "game/tas/TasFile.h"
#include "game/tas/TasProgress.h"
#include "tests/TasFixtures.h"
#include "tests/TestFramework.h"
#include "tools/tas/Course.h"
#include "tools/tas/Memory.h"
#include "tools/tas/Output.h"
#include "tools/tas/Sim.h"
#include "tools/tas/Trajectory.h"

using namespace cosmic;
namespace fs = std::filesystem;

namespace {

tas::Configuration config(uint64_t key, int rise) {
    tas::Configuration c;
    c.key = key;
    c.speed = 400;
    c.grounded = true;
    c.airJumps = 1;
    c.rise = rise;
    c.riseAt = 64;
    return c;
}

tas::Maneuver doubleJump(int16_t hold) {
    tas::Maneuver m;
    m.pressAt = 0;
    m.hold = hold;
    m.gap = 19;
    m.hold2 = 44;
    return m;
}

/// No text left with a format's mark, none empty.
bool worded(const std::string& s) {
    if (s.empty() || s.find("{0}") != std::string::npos) return false;
    for (const char* mark : {"%s", "%d", "%.", "%l", "%z", "%f"})
        if (s.find(mark) != std::string::npos) return false;
    return true;
}

}  // namespace

TEST_CASE("tas mind: the memory keeps the best maneuver of a configuration, on disk and back") {
    const fs::path dir = fs::temp_directory_path() / ("cosmic_tas_mind_" + std::to_string(reinterpret_cast<uintptr_t>(&dir) & 0xffffff));
    std::error_code ec;
    fs::create_directories(dir, ec);
    const fs::path file = dir / "memory.json";
    {
        tas::TrajectoryMemory mem(file);
        mem.load();  // no file yet: empty
        CHECK(mem.size() == 0);
        mem.remember(config(0x1234, 96), doubleJump(13), 148, "sylvanox_01");
        CHECK(mem.size() == 1);
        CHECK(mem.find(0x1234).has_value() && mem.find(0x1234)->leadFrames == 148 && mem.find(0x1234)->maneuver == doubleJump(13));
        mem.remember(config(0x1234, 96), doubleJump(10), 100, "sylvanox_02");  // smaller lead: kept as it was
        CHECK(mem.find(0x1234)->maneuver == doubleJump(13));
        mem.remember(config(0x1234, 96), doubleJump(10), 160, "sylvanox_02");  // larger: replaces it
        CHECK(mem.find(0x1234)->maneuver == doubleJump(10) && mem.find(0x1234)->leadFrames == 160);
        CHECK(mem.find(0x1234)->level == "sylvanox_01");  // where it was found first
        mem.remember(config(0x99, 48), doubleJump(20), 12, "sylvanox_03");
        mem.used(0x1234, 50);
        mem.used(0x1234, 70);
        CHECK(mem.find(0x1234)->uses == 2 && mem.find(0x1234)->gainMs == 120);
        CHECK(!mem.find(0x4242).has_value());
        const auto top = mem.top(1);
        CHECK(top.size() == 1 && top[0].config.key == 0x1234);  // the one that gained the most first
    }
    {
        tas::TrajectoryMemory back(file);
        back.load();
        CHECK(back.size() == 2);
        const auto r = back.find(0x1234);
        CHECK(r.has_value());
        if (r) {
            CHECK(r->maneuver == doubleJump(10) && r->leadFrames == 160 && r->uses == 2 && r->gainMs == 120);
            CHECK(r->config.rise == 96 && r->config.speed == 400 && r->config.airJumps == 1 && r->level == "sylvanox_01");
        }
    }
    // A broken file, another format: an empty memory (never a crash).
    for (const char* text : {"{oops", "{\"format\":\"other\",\"entries\":[]}", "[1,2,3]"}) {
        FileUtil::writeTextAtomic(file, text);
        tas::TrajectoryMemory broken(file);
        broken.load();
        CHECK(broken.size() == 0);
    }
    fs::remove_all(dir, ec);
}

TEST_CASE("tas mind: the memory written from several threads at once stays whole on disk") {
    // The trajectories, an advice's worker, the verifier's verdicts and the progress writer (« Oublier… ») change the
    // memory from their own threads; each change writes the file. Two writes at once shared its temporary copy: a
    // broken file (an empty memory at the next training) or an older list written last (configurations lost).
    const fs::path dir = fs::temp_directory_path() / ("cosmic_tas_mind_mt_" + std::to_string(reinterpret_cast<uintptr_t>(&dir) & 0xffffff));
    std::error_code ec;
    fs::create_directories(dir, ec);
    const fs::path file = dir / "memory.json";
    constexpr int kThreads = 6, kEach = 40;
    for (int trial = 0; trial < 3; ++trial) {
        fs::remove(file, ec);
        {
            tas::TrajectoryMemory mem(file);
            mem.load();
            std::vector<std::thread> pool;
            for (int t = 0; t < kThreads; ++t)
                pool.emplace_back([&mem, t] {
                    for (int k = 0; k < kEach; ++k) {
                        const uint64_t key = 0x10000u + static_cast<uint64_t>(t) * 1000u + static_cast<uint64_t>(k);
                        mem.remember(config(key, 16 * (k % 8)), doubleJump(static_cast<int16_t>(8 + k % 30)), 6 + k, "sylvanox_0" + std::to_string(1 + t % 4));
                        if (k % 5 == 0) mem.used(key, 10);
                    }
                });
            for (auto& th : pool) th.join();
            CHECK(mem.size() == static_cast<size_t>(kThreads * kEach));
        }
        tas::TrajectoryMemory back(file);
        back.load();
        CHECK(back.size() == static_cast<size_t>(kThreads * kEach));
        CHECK(back.find(0x10000u + 1000u * (kThreads - 1) + (kEach - 1)).has_value());
    }
    fs::remove_all(dir, ec);
}

// 2.112: on the run of the tests (1:25.417, the simulation 22). Before, on the run of 2.100 (the simulation 21), one
// place did it all: the double jump at 7.9 s re-joined the run more than a second earlier and kept its lead to CP1 (not
// to the exit: the level's moving parts out of phase). Under the zones' own clocks of the simulation 22 a lead of more
// than a second is found on this run only at the door of the arena of section 6, which starts its clock as she enters:
// re-joining 3.7 s earlier in it, the run's rest no longer fits its enemies, the lead is kept nowhere. The lead kept to
// CP1 and offered to a branch is checked where this run has one: the slide and double jump at 3.2 s.
TEST_CASE("tas mind: the trajectories find the double jump at 62.8 s, the memory plays it again at once; a lead kept to CP1 goes to a branch") {
    ContentDatabase content;
    content.reload();
    LevelFingerprints fps;
    auto level = content.loadLevel("sylvanox_01");
    if (!level) return;
    std::vector<InputFrame> best;
    std::string why;
    if (!tas::readSeedReplay(test::tasFixtureReplay(), "sylvanox_01", best, why)) return;
    tas::Course course(*level, content, RunCategory::AnyPercent);
    std::vector<std::unique_ptr<tas::Sim>> own;
    std::vector<tas::Sim*> sims;
    for (int i = 0; i < 2; ++i) {
        own.push_back(std::make_unique<tas::Sim>(content, *level, course, RunCategory::AnyPercent));
        sims.push_back(own.back().get());
    }
    // The run never goes through a solid (the check every kept run passes).
    CHECK(sims[0]->clipAt(best) < 0.0f);
    const tas::RunStudy study0 = sims[0]->study(best);
    // A run of an older simulation no longer reaches the exit (2.112): the fixture is to be computed again.
    if (!study0.finishes()) {
        test::tasFixtureOutdated();
        return;
    }
    const float bestClock = study0.clock;
    CHECK(bestClock > 80.0f);

    tas::TrajectoryMemory mem;  // kept in memory only
    std::mutex m;
    std::vector<TasThought> thoughts;
    size_t leads = 0;
    float leadSeconds = 0.0f;
    auto slice = [&] {
        tas::Slice s;
        s.best = best;
        s.bestClock = bestClock;
        s.until = std::chrono::steady_clock::now() + std::chrono::minutes(5);
        s.threads = static_cast<int>(sims.size());
        s.seed = 3;
        s.offer = [](const std::vector<InputFrame>&, float, const std::string&) {};
        s.onLead = [&](const std::vector<InputFrame>& prefix, size_t through, float lead, const std::string&) {
            std::lock_guard<std::mutex> l(m);
            if (!prefix.empty() && through >= 1 && lead > 0.0f) ++leads, leadSeconds = std::max(leadSeconds, lead);
        };
        s.think = [&](const tas::Thought& t) {
            std::lock_guard<std::mutex> l(m);
            TasThought out;
            out.kind = t.kind, out.code = t.code, out.n = t.n, out.s = t.s;
            thoughts.push_back(std::move(out));
        };
        return s;
    };
    tas::TrajectoryOptimizer::Options o;
    o.fromClock = 62.6f;  // (the door of the arena of section 6: 3.7 s ahead where it re-joins the run)
    o.toClock = 63.0f;
    o.memory = &mem;
    o.level = "sylvanox_01";

    tas::TrajectoryOptimizer first(o);
    const tas::TrajectoryStats a = first.run(sims, slice());
    CHECK(first.exhausted());
    CHECK(!first.spots().empty());
    if (first.spots().empty()) return;
    const tas::TrajectorySpot sp = first.spots().front();
    std::printf("  trajectoires : %.3f s, %lld variations, %d images d'avance (%s)\n", static_cast<double>(sp.clock), static_cast<long long>(sp.tried), sp.lead,
                sp.best.describe().c_str());
    CHECK(sp.clock > 62.7f && sp.clock < 63.0f);
    CHECK(sp.joined && sp.lead >= 120);         // more than a second ahead where it re-joins the run
    CHECK(sp.best.secondAt() > sp.best.pressAt);  // a double jump
    CHECK(a.learned >= 1 && mem.size() >= 1);    // remembered

    // The same place again, the memory helping: played at once, the same lead, far fewer attempts.
    tas::TrajectoryOptimizer second(o);
    const tas::TrajectoryStats b = second.run(sims, slice());
    CHECK(b.recalled >= 1);
    CHECK(!second.spots().empty());
    if (!second.spots().empty()) {
        std::printf("  de mémoire : %lld variation(s) au lieu de %lld, %d images d'avance\n", static_cast<long long>(second.spots().front().tried),
                    static_cast<long long>(sp.tried), second.spots().front().lead);
        CHECK(second.spots().front().lead == sp.lead);
        // Far fewer: no grid, only the refinement around the maneuver remembered and the extras — the keys of the four
        // powers she carries there among them (206 variations against 1 736; at 7.9 s on the run of 2.100, before any
        // power, it was more than ten times fewer).
        CHECK(second.spots().front().tried * 8 < sp.tried);
    }
    // A join that does not carry to the exit on the run's rest but keeps a lead to the end of a section: offered to a
    // branch. On this run, at 3.2 s: a slide then a double jump re-join the run 0.158 s earlier and keep 0.142 s at CP1
    // (on the run of 2.100 it was the double jump at 7.9 s, more than a second ahead there).
    const size_t leadsBefore = leads;
    tas::TrajectoryOptimizer::Options o1 = o;
    o1.fromClock = 3.1f;
    o1.toClock = 3.4f;
    tas::TrajectoryOptimizer third(o1);
    third.run(sims, slice());
    CHECK(third.exhausted());
    CHECK(third.spots().size() == 1);
    if (third.spots().empty()) return;
    const tas::TrajectorySpot cp = third.spots().front();
    std::printf("  avance gardée : %.3f s, %d images d'avance, %.3f s encore à la fin de la section %zu (%s)\n", static_cast<double>(cp.clock), cp.lead,
                static_cast<double>(cp.leadSeconds), cp.leadThrough, cp.best.describe().c_str());
    CHECK(cp.joined && cp.lead > 0 && cp.best.secondAt() > cp.best.pressAt);  // a double jump, earlier where it re-joins
    CHECK(cp.leadThrough >= 1 && cp.leadSeconds > 0.1f);                      // still ahead at CP1
    CHECK(leads > leadsBefore && leadSeconds > 0.1f);                         // offered to a branch
    // Every thought said is worded in the player's language, none left with a format's mark.
    bool sawTrajectory = false, sawRecall = false;
    for (const TasThought& t : thoughts) {
        CHECK(worded(tasThoughtText(t)));
        sawTrajectory = sawTrajectory || t.code == "spot" || t.code == "lead" || t.code == "trajectory";
        sawRecall = sawRecall || t.code == "recall";
    }
    CHECK(sawTrajectory && sawRecall);
}

TEST_CASE("tas mind (2.113): the trajectories never search before the clock starts") {
    // A run of the simulation 22 (sylvanox_01 ANY%, 1:18.867, found from scratch by a training of 2.113's diagnosis):
    // before 2.113 its first places were at 0,000 s (Nova appearing, the clock not started): a variation there
    // « joined 0,608 s earlier » in frames — the intro skipped sooner — with the same clock, and the memory learned
    // the level's start as a configuration worth 0,608 s.
    ContentDatabase content;
    content.reload();
    auto level = content.loadLevel("sylvanox_01");
    if (!level) return;
    std::vector<InputFrame> run;
    std::string why;
    CHECK(tas::readSeedReplay(std::string("tests/data/tas_v22/sylvanox_01/ANY_PERCENT.cprz"), "sylvanox_01", run, why));
    tas::Course course(*level, content, RunCategory::AnyPercent);
    tas::Sim sim(content, *level, course, RunCategory::AnyPercent);
    const tas::RunStudy g = sim.study(run);
    if (!g.finishes()) {
        std::printf("  AVERTISSEMENT : tests/data/tas_v22/sylvanox_01/ANY_PERCENT.cprz ne va plus jusqu'à la sortie : à recalculer, non testé\n");
        return;
    }
    CHECK(std::abs(g.clock - 78.867f) < 0.01f);
    const std::vector<tas::TrajectoryPlace> places = tas::trajectoryPlaces(sim, run, g, tas::TrajectoryOptimizer::Options{});
    CHECK(places.size() > 10);
    for (const tas::TrajectoryPlace& p : places) CHECK(p.clock > 0.0f);
}

TEST_CASE("tas mind (2.116): a receptor passed is lit turned back, the wait before its door skipped, the lead offered to a branch") {
    // A run of a 2.114 training (sylvanox_01 ANY%, 1:25.567): past the receptor o172 at 25,8 s, it stands 6 s before the door
    // o171, then turns and fires the wave (31,88 s). The trajectories only fired a power facing the spot's way and looked for
    // a re-join 2 s after their variations: neither the fire turned back, nor a re-join 5,5 s later, was ever found.
    ContentDatabase content;
    content.reload();
    auto level = content.loadLevel("sylvanox_01");
    if (!level) return;
    std::vector<InputFrame> best;
    std::string why;
    CHECK(tas::readSeedReplay(std::string("tests/data/tas_v22/sylvanox_01/ANY_PERCENT_receptor_wait.cprz"), "sylvanox_01", best, why));
    tas::Course course(*level, content, RunCategory::AnyPercent);
    std::vector<std::unique_ptr<tas::Sim>> own;
    std::vector<tas::Sim*> sims;
    for (int i = 0; i < 2; ++i) {
        own.push_back(std::make_unique<tas::Sim>(content, *level, course, RunCategory::AnyPercent));
        sims.push_back(own.back().get());
    }
    const tas::RunStudy g = sims[0]->study(best);
    if (!g.finishes()) {
        std::printf("  AVERTISSEMENT : tests/data/tas_v22/sylvanox_01/ANY_PERCENT_receptor_wait.cprz ne va plus jusqu'à la sortie : à recalculer, non testé\n");
        return;
    }
    std::mutex m;
    float bestLead = 0.0f;
    size_t leadThrough = 0;
    auto run = [&](bool back) {
        tas::Slice s;
        s.best = best;
        s.bestClock = g.clock;
        s.until = std::chrono::steady_clock::now() + std::chrono::minutes(3);
        s.threads = static_cast<int>(sims.size());
        s.seed = 3;
        s.offer = [](const std::vector<InputFrame>&, float, const std::string&) {};
        s.onLead = [&](const std::vector<InputFrame>& prefix, size_t through, float lead, const std::string&) {
            std::lock_guard<std::mutex> l(m);
            if (!prefix.empty() && lead > bestLead) bestLead = lead, leadThrough = through;
        };
        tas::TrajectoryOptimizer::Options o;
        o.fromClock = 25.95f;  // (the spot just past the receptor)
        o.toClock = 26.1f;
        o.backKeys = back;
        tas::TrajectoryOptimizer t(o);
        t.run(sims, s);
        int lead = 0;
        for (const tas::TrajectorySpot& sp : t.spots()) lead = std::max(lead, sp.joined ? sp.lead : 0);
        return lead;
    };
    // Without the option (the default): nothing re-joins the run more than a third of a second earlier.
    CHECK(run(false) < 60);
    CHECK(bestLead < 1.0f);
    // With --back-keys: the wave fired turned back, the run re-joined more than 5 s earlier past the door; its rest from there does not
    // reach the end of the section (the platforms of the same zone met at another moment): offered as a lead inside
    // section 3 (after its 2 sections), for a branch to search on.
    CHECK(run(true) >= 600);
    CHECK(bestLead > 5.0f && leadThrough == 2);
}

TEST_CASE("tas mind: every thought is worded, the progress file keeps the mind") {
    TasProgress p;
    p.levelId = "sylvanox_01";
    p.category = RunCategory::AnyPercent;
    p.phase = TasPhase::Searching;
    p.director = true;
    const std::vector<std::pair<std::string, std::vector<double>>> codes = {
        {"spot", {1236, 7.908, 0.5}},
        {"no_gain", {1236, 1412}},
        {"places_done", {83.9}},
        {"recall", {1236, 96, 400}},
        {"recall_miss", {1236, 96, 400}},
        {"learn", {96, 64, 400, 1.233}},
        {"trajectory", {1.233, 1236, 0, 13, 32, 44}},
        {"trajectory", {1.233, 1236, 0, 13, 32, -1}},
        {"trajectory", {0.5, 1236, 2, -1, -1, -1}},
        {"trajectory", {0.5, 1236, 2, 20, -1, -1}},
        {"lead", {1.225, 1, 1236}},
        {"branch", {1, 1.225}},
        {"plan_places_left", {3, 1, 1, -1}},
        {"plan_places_left", {1, 1, 1, -1}},
        {"plan_places_left", {4, 0, 1, -1}},
        {"plan_places_left", {1, 0, 1, -1}},
        {"plan_after_gain", {4, 1, -1}},
        {"plan_bandit", {42, 3, 1, -1}},
        {"verified", {83.4}},
        {"clip", {49.567, 76.85}},
    };
    int64_t at = 0;
    for (const auto& [code, n] : codes) {
        TasThought t;
        t.atMs = at += 1000;
        t.kind = "observe";
        t.code = code;
        t.n = n;
        t.s = code == "plan_bandit" ? "trajectory:3,explore:1" : "";
        const std::string text = tasThoughtText(t);
        CHECK(worded(text));
        if (!worded(text)) std::printf("  pensée %s : « %s »\n", code.c_str(), text.c_str());
        p.thoughts.push_back(t);
    }
    p.workers = {{"trajectory", 2, -1, 1200}, {"explore", 0, 3, 40}};
    for (const TasWorker& w : p.workers) CHECK(worded(tasWorkerText(w)));
    TasMemoryEntry e;
    e.rise = 96, e.riseAt = 64, e.speed = 400, e.powers = "dash", e.leadFrames = 148, e.uses = 2, e.gainMs = 1233, e.level = "sylvanox_01";
    p.memoryTop = {e};
    p.memorySize = 12;
    CHECK(worded(tasMemoryText(e)));
    const auto back = TasProgress::fromJson(p.toJson());
    CHECK(back.has_value());
    if (back) {
        CHECK(back->director && back->memorySize == 12 && back->memoryTop == p.memoryTop && back->workers == p.workers);
        CHECK(back->thoughts.size() == p.thoughts.size());
        if (back->thoughts.size() == p.thoughts.size())
            for (size_t i = 0; i < p.thoughts.size(); ++i) CHECK(back->thoughts[i].code == p.thoughts[i].code && back->thoughts[i].atMs == p.thoughts[i].atMs);
    }
    // Bounded: never more than the last kMax thoughts kept.
    for (int i = 0; i < 100; ++i) p.thoughts.push_back(p.thoughts.front());
    const auto bounded = TasProgress::fromJson(p.toJson());
    CHECK(bounded && bounded->thoughts.size() <= TasThought::kMax);
}
