// 2.111: the search converts its potential into runs (docs/TAS.md « Le plancher », « Le rendez-vous »,
// « La table de transposition », « Le partage des essayeurs », « Pourquoi une section est bloquée »):
// the bound to the FINISH never says more than the time left (on a machine's run, frame by frame), the split
// rule spares a state that carries a lead; the transposition table drops a state reached again, keeps the
// earliest, stays bounded; the rendez-vous steers a run that left the best run back onto it and the run it
// gives finishes as it says (verified by the normal replay reader); the allocator keeps the front first and
// gives a share where the time pays; the progress file keeps the theoretical times, the diagnostics, the
// search's efficiency and the allocation, and the game words every diagnostic.
// (2.112: the machine's run is tests/TasFixtures.h's, of the simulation 22.)

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/levels/LevelData.h"
#include "game/online/LevelFingerprint.h"
#include "game/tas/TasProgress.h"
#include "tests/TasFixtures.h"
#include "tests/TestFramework.h"
#include "tools/tas/Allocation.h"
#include "tools/tas/Bound.h"
#include "tools/tas/Course.h"
#include "tools/tas/Output.h"
#include "tools/tas/Rendezvous.h"
#include "tools/tas/Search.h"
#include "tools/tas/Sim.h"
#include "tools/tas/Transposition.h"

using namespace cosmic;

namespace {

struct Shipped {
    ContentDatabase content;
    LevelFingerprints fps;
    std::optional<LevelData> level;
    const LevelFingerprint* fp = nullptr;
    std::vector<InputFrame> best;
    bool ok = false;
    Shipped() {
        content.reload();
        auto l = content.loadLevel("sylvanox_01");
        if (!l) return;
        level = std::move(*l);
        fp = fps.get(content, "sylvanox_01");
        std::string why;
        ok = fp && tas::readSeedReplay(test::tasFixtureReplay(), "sylvanox_01", best, why);
    }
};

size_t sectionOf(const tas::Course& course, int wp) {
    size_t s = 0;
    for (int e : course.sectionEnds())
        if (wp > e) ++s;
    return std::min(s, course.sectionEnds().size() - 1);
}

}  // namespace

TEST_CASE("tas finish bound: never above the time left to the finish; the split rule spares a state that carries a lead") {
    Shipped S;
    if (!S.ok) return;
    tas::Course course(*S.level, S.content, RunCategory::AnyPercent);
    tas::Sim sim(S.content, *S.level, course, RunCategory::AnyPercent);
    const tas::RunStudy g = sim.study(S.best);
    // A run of an older simulation no longer reaches the exit (2.112): the fixture is to be computed again.
    if (!g.finishes()) {
        test::tasFixtureOutdated();
        return;
    }
    sim.arena().restore(sim.origin());
    tas::FinishBound fb(course, sim.world(), &S.content);
    fb.observe(g.maxSpeedX, g.maxSpeed);
    // The route's arenas noted as the run fights them; the bound checked at every frame on the way.
    int wp = 0, checked = 0;
    float worst = 1.0e9f;
    for (size_t i = 0; i < g.exitAt; ++i) {
        sim.arena().step(S.best[i]);
        const tas::Progress p = sim.measure(wp);
        wp = p.waypoint;
        if (p.finished) break;
        const size_t s = sectionOf(course, wp);
        fb.noteRoute(sim.world(), s);
        if (i % 30 != 0) continue;
        const float lb = fb.toFinish(sim.world(), s, course.sectionEnds()[s]);
        worst = std::min(worst, g.clock - p.clock - lb);
        ++checked;
    }
    std::printf("  borne de la fin : jamais au-dessus du temps restant (écart minimal %.3f s sur %d images) ; plancher %.3f s pour %.3f s\n", static_cast<double>(worst),
                checked, static_cast<double>(fb.total()), static_cast<double>(g.clock));
    CHECK(checked > 100);
    CHECK(worst >= 0.0f);
    CHECK(fb.total() > 0.0f && fb.total() <= g.clock);
    float waits = 0.0f;
    for (size_t s = 0; s < fb.sections(); ++s) {
        const float actual = g.splitAt(s) - (s == 0 ? 0.0f : g.splitAt(s - 1));
        CHECK(fb.section(s) <= actual + 1.0e-3f);  // each section's theoretical time is a lower bound of its time
        waits += fb.waits(s);
    }
    for (size_t s = 0; s < fb.sections(); ++s) std::printf("  section %zu : plancher %.3f s (attentes %.3f s), réel %.3f s\n", s + 1, static_cast<double>(fb.section(s)), static_cast<double>(fb.waits(s)), static_cast<double>(g.splitAt(s) - (s == 0 ? 0.0f : g.splitAt(s - 1))));
    CHECK(waits >= tas::FinishBound::kWaveDelay);  // the arenas of the route wait between their waves
    // The same numbers from the helper the training uses.
    const std::vector<float> t = tas::theoreticalTimes(sim, g, &S.content);
    CHECK(t.size() == fb.sections());
    for (size_t s = 0; s < t.size() && s < fb.sections(); ++s) CHECK(std::abs(t[s] - fb.section(s)) < 1.0e-4f);
    // The rules. Never the best run's own states, whatever the rule.
    tas::Pruner pr = tas::Pruner::from(fb.near(), g, 0.0f);
    pr.finish = &fb;
    for (tas::Pruner::Rule rule : {tas::Pruner::Rule::Split, tas::Pruner::Rule::Finish, tas::Pruner::Rule::Hybrid}) {
        pr.rule = rule;
        sim.arena().restore(sim.origin());
        wp = 0;
        int pruned = 0;
        for (size_t i = 0; i < g.exitAt; ++i) {
            sim.arena().step(S.best[i]);
            const tas::Progress p = sim.measure(wp);
            wp = p.waypoint;
            if (p.finished) break;
            const size_t s = sectionOf(course, wp);
            if (i % 10 == 0 && pr.prune(sim.world(), s, course.sectionEnds()[s], p.clock, pr.startSplit[s])) ++pruned;
        }
        CHECK(pruned == 0);
    }
    // A state 0.5 s behind the best run's split near the end of a section: the split rule drops it; the hybrid
    // rule keeps it when its section started EARLIER than the best run's (it carries a lead: only the finish judges).
    const size_t s = 3;
    const size_t at = g.ends[s] - 10;
    sim.arena().restore(sim.origin());
    for (size_t i = 0; i < at; ++i) sim.arena().step(S.best[i]);
    const float late = g.clockAt[at] + 0.5f;
    pr.rule = tas::Pruner::Rule::Split;
    CHECK(pr.why(sim.world(), s, course.sectionEnds()[s], late, pr.startSplit[s] - 1.0f) == tas::Pruner::kSplit);
    pr.rule = tas::Pruner::Rule::Hybrid;
    CHECK(pr.why(sim.world(), s, course.sectionEnds()[s], late, pr.startSplit[s] - 1.0f) == tas::Pruner::kKept);
    CHECK(pr.why(sim.world(), s, course.sectionEnds()[s], late, pr.startSplit[s]) == tas::Pruner::kSplit);  // (on the best run's line: as before)
    // Hopeless for the finish: dropped by the finish rule whatever it carries.
    CHECK(pr.why(sim.world(), s, course.sectionEnds()[s], g.clock + 1.0f, pr.startSplit[s] - 1.0f) == tas::Pruner::kFinish);
}

// 2.111.1 (docs/TAS.md « Le plancher »): each section's floor counts only the powers Nova can have there, their
// energy and cooldowns: on sylvanox_01 the first section (no power yet) is no longer 1.9 s for a 9.7 s best; never
// above any run of the level's TAS (the shipped one, an older one, the published revision 26, and since 2.112 the run
// of the tests, of the simulation 22), frame by frame.
TEST_CASE("tas floor: only the powers she can have, their energy and cooldowns; never above a real run, frame by frame") {
    Shipped S;
    if (!S.ok) return;
    tas::Course course(*S.level, S.content, RunCategory::AnyPercent);
    tas::Sim sim(S.content, *S.level, course, RunCategory::AnyPercent);
    // The kits in route order: nothing in the first section, the dash from the second (its tablet is there).
    sim.arena().restore(sim.origin());
    {
        tas::FinishBound fb(course, sim.world(), &S.content);
        CHECK(fb.sections() == 7);
        if (fb.sections() < 2) return;
        CHECK(fb.kit(0).powers.empty());
        CHECK(std::find(fb.kit(1).powers.begin(), fb.kit(1).powers.end(), "dash") != fb.kit(1).powers.end());
        CHECK(fb.kit(0).uses.size() == 1);  // (a knockback only)
        // Section 1, before any run: the floor of 2.111 said 1.9 s (every power of the level, +25 %); now her run and
        // her slide alone (≥ 5 s for its 1 380 px).
        std::printf("  section 1 : plancher %.3f s (2.111 : %.3f s)\n", static_cast<double>(fb.section(0)), static_cast<double>(fb.looseSection(0)));
        CHECK(fb.looseSection(0) < 2.5f);
        CHECK(fb.section(0) >= 5.0f);
    }
    int runs = 0;
    const std::string fixture = test::tasFixtureReplay();
    for (const char* file : {"tests/data/tas_old/sylvanox_01/ANY_PERCENT.cprz", "data/tas/sylvanox_01/ANY_PERCENT.cprz", "tests/data/tas_rev26/sylvanox_01/ANY_PERCENT.cprz",
                             fixture.c_str()}) {
        std::vector<InputFrame> run;
        std::string why;
        if (!tas::readSeedReplay(std::string(file), "sylvanox_01", run, why)) continue;
        // The run under the rules it was found with: this simulation's, or an older one's (2.112: these runs are of
        // the simulation 21; the floor counts Nova's movement, which the later rules did not change).
        std::unique_ptr<tas::Sim> own;
        tas::RunStudy g;
        int version = kSimulationVersion;
        for (; version >= 21; --version) {
            own = std::make_unique<tas::Sim>(S.content, *S.level, course, RunCategory::AnyPercent, version);
            g = own->study(run);
            if (g.finishes()) break;
        }
        if (!g.finishes()) continue;  // (a run of another version of the level)
        tas::Sim& sm = *own;
        ++runs;
        sm.arena().restore(sm.origin());
        tas::FinishBound fb(course, sm.world(), &S.content);
        fb.observe(g.maxSpeedX, g.maxSpeed);
        int wp = 0, checked = 0;
        float worst = 1.0e9f;
        for (size_t i = 0; i < g.exitAt; ++i) {
            sm.arena().step(run[i]);
            const tas::Progress p = sm.measure(wp);
            wp = p.waypoint;
            if (p.finished) break;
            const size_t s = sectionOf(course, wp);
            fb.noteRoute(sm.world(), s);
            if (i % 10 != 0) continue;
            worst = std::min(worst, g.clock - p.clock - fb.toFinish(sm.world(), s, course.sectionEnds()[s]));
            ++checked;
        }
        std::printf("  %s (simulation %d, %.3f s) : plancher %.3f s, jamais au-dessus du temps restant (écart minimal %.3f s sur %d images)\n", file, version, static_cast<double>(g.clock),
                    static_cast<double>(fb.total()), static_cast<double>(worst), checked);
        CHECK(checked > 300);
        CHECK(worst >= 0.0f);
        float loose = 0.0f;
        for (size_t s = 0; s < fb.sections(); ++s) {
            const float actual = g.splitAt(s) - (s == 0 ? 0.0f : g.splitAt(s - 1));
            std::printf("    section %zu : plancher %.3f s (2.111 : %.3f s), réel %.3f s\n", s + 1, static_cast<double>(fb.section(s)),
                        static_cast<double>(fb.looseSection(s)), static_cast<double>(actual));
            CHECK(fb.section(s) <= actual + 1.0e-3f);
            CHECK(fb.section(s) + 1.0e-4f >= fb.looseSection(s));  // (never looser than before)
            loose += fb.looseSection(s);
        }
        CHECK(fb.total() >= 1.6f * loose);  // (far tighter than the 2.111 one)
        // Never the run's own states, whatever the rule.
        tas::Pruner pr = tas::Pruner::from(fb.near(), g, 0.0f);
        pr.finish = &fb;
        for (tas::Pruner::Rule rule : {tas::Pruner::Rule::Finish, tas::Pruner::Rule::Hybrid}) {
            pr.rule = rule;
            sm.arena().restore(sm.origin());
            wp = 0;
            int pruned = 0;
            for (size_t i = 0; i < g.exitAt; ++i) {
                sm.arena().step(run[i]);
                const tas::Progress p = sm.measure(wp);
                wp = p.waypoint;
                if (p.finished) break;
                const size_t s = sectionOf(course, wp);
                if (i % 10 == 0 && pr.prune(sm.world(), s, course.sectionEnds()[s], p.clock, pr.startSplit[s])) ++pruned;
            }
            CHECK(pruned == 0);
        }
    }
    CHECK(runs >= 3);  // (four runs: one may be of another version of the level)
}

TEST_CASE("tas transposition: a state reached again is dropped, the earliest kept, the table bounded") {
    tas::TranspositionTable t(16, 2, 120);
    CHECK(!t.seen(42, 10));
    CHECK(t.seen(42, 10));   // the same state, the same frame: a duplicate
    CHECK(t.seen(42, 300));  // later: dominated
    CHECK(!t.seen(42, 8));   // earlier: kept (it replaces the later one)
    CHECK(t.seen(42, 9));
    CHECK(t.hits() == 3 && t.lookups() == 5);
    for (uint64_t k = 0; k < 100; ++k) t.seen(1000 + k, 50);
    CHECK(t.size() <= 16);  // one band: its LRU keeps 16
    for (uint32_t band = 0; band < 6; ++band)
        for (uint64_t k = 0; k < 20; ++k) t.seen(5000 + band * 100 + k, band * 120);
    CHECK(t.size() <= 32);  // two bands at most
    CHECK(t.evictions() > 0);
    // The digest: the same state in two worlds is the same key; another key held, another key.
    Shipped S;
    if (!S.ok) return;
    tas::Course course(*S.level, S.content, RunCategory::AnyPercent);
    tas::Sim a(S.content, *S.level, course, RunCategory::AnyPercent), b(S.content, *S.level, course, RunCategory::AnyPercent);
    for (size_t i = 0; i < 600; ++i) a.arena().step(S.best[i]), b.arena().step(S.best[i]);
    const uint32_t held = S.best[599].held;
    CHECK(tas::searchStateDigest(a.world(), held) == tas::searchStateDigest(b.world(), held));
    CHECK(tas::searchStateDigest(a.world(), held) != tas::searchStateDigest(a.world(), held ^ tas::keyBit(Action::Jump)));
    b.arena().step(S.best[600]);
    CHECK(tas::searchStateDigest(a.world(), held) != tas::searchStateDigest(b.world(), S.best[600].held));
}

TEST_CASE("tas transposition (2.113): the level's intro is never judged by the table; the beam does not start it again and again") {
    Shipped S;
    if (!S.level) return;
    // sylvanox_01 opens on its intro, then Nova appears; the level waits for its clock. Whatever is pressed, the world
    // after 16 steps has the digest of the world before (the intro's and the appearance's own timers are not in it):
    // « reached earlier », every candidate of the beam was dropped and the section started again (14 times, 110
    // generations, before 2.113).
    tas::Course course(*S.level, S.content, RunCategory::AnyPercent);
    tas::Sim sim(S.content, *S.level, course, RunCategory::AnyPercent);
    CHECK(sim.world().state() == WorldState::Intro);
    CHECK(!tas::transposable(sim.world()));
    InputFrame right;
    right.held = tas::keyBit(Action::MoveRight);
    right.moveX = 127;
    for (int i = 0; i < 16; ++i) sim.arena().step(right);
    CHECK(sim.world().state() == WorldState::Intro);
    CHECK(!tas::transposable(sim.world()));
    int cine = 0;
    for (int i = 0; i < 120 * 30 && sim.world().state() == WorldState::Intro; ++i) sim.arena().step(tas::playerFrame(sim.world(), right, cine));
    CHECK(sim.world().state() == WorldState::Playing);
    // Then Nova appears, the clock not started yet: not judged either (her appearance's timer is not in the digest).
    CHECK(sim.world().startHeld());
    CHECK(!tas::transposable(sim.world()));
    {
        const uint64_t before = tas::searchStateDigest(sim.world(), right.held);
        for (int i = 0; i < 8; ++i) sim.arena().step(tas::playerFrame(sim.world(), right, cine));
        if (sim.world().startHeld()) CHECK(tas::searchStateDigest(sim.world(), right.held) == before);  // (why the table cannot judge it)
    }
    for (int i = 0; i < 120 * 30 && sim.world().startHeld(); ++i) sim.arena().step(tas::playerFrame(sim.world(), right, cine));
    CHECK(!sim.world().startHeld() && !sim.world().cinematic().active());
    CHECK(tas::transposable(sim.world()));
    // A search from the level's start, the table on: never « plus aucun état en vie » in the intro.
    tas::SearchOptions o;
    o.budgetSeconds = 6.0;
    o.threads = 1;
    o.planner = false;
    o.refine = false;
    std::vector<std::string> lines;
    std::mutex m;
    o.log = [&](const std::string& s) {
        std::lock_guard<std::mutex> l(m);
        lines.push_back(s);
    };
    const tas::SearchOutcome r = tas::search(S.content, *S.level, o);
    int restarts = 0;
    for (const std::string& s : lines) restarts += s.find("plus aucun état en vie") != std::string::npos ? 1 : 0;
    CHECK(restarts == 0);
    CHECK(r.explored > 0);
}

TEST_CASE("tas transposition (2.111.1): bands created, refreshed and dropped many times, every entry still where it was") {
    // 2.111.1: the bands lived in a std::vector<Band>; on MSVC (std::list's move constructor not noexcept) growing it
    // copied every band, and the entries' iterators pointed into freed lists: cosmic_tas crashed on Windows ~20 s into a
    // search. The bands are on the heap now; this walks them through every path (new band, refresh, earlier frame
    // moving an entry to another band, eviction, farthest band dropped) many times, checking the answers.
    tas::TranspositionTable t(32, 5, 120);
    int64_t expectHits = 0;
    for (uint32_t round = 0; round < 40; ++round) {
        const uint32_t base = (round % 9) * 120;
        for (uint64_t k = 0; k < 24; ++k) {
            const uint64_t key = 100000 + round * 1000 + k;
            CHECK(!t.seen(key, base + 60));  // new
            CHECK(t.seen(key, base + 60));   // again: dropped
            ++expectHits;
            CHECK(!t.seen(key, base + 1));   // earlier, maybe another band: kept, moved
            CHECK(t.seen(key, base + 200));  // later than its earliest: dropped
            ++expectHits;
        }
    }
    CHECK(t.hits() == expectHits);
    CHECK(t.size() <= 32 * 5);
    t.clear();
    CHECK(t.size() == 0);
    CHECK(!t.seen(7, 3));
    CHECK(t.seen(7, 3));
}

TEST_CASE("tas rendezvous: a run that left the best run is steered back onto it; the run it gives finishes as it says, verified") {
    Shipped S;
    if (!S.ok) return;
    tas::Course course(*S.level, S.content, RunCategory::AnyPercent);
    tas::Sim sim(S.content, *S.level, course, RunCategory::AnyPercent);
    const tas::RunStudy g = sim.study(S.best);
    if (!g.finishes()) {
        test::tasFixtureOutdated();
        return;
    }
    const tas::RendezvousTrack track = tas::rendezvousTrack(sim, g);
    CHECK(track.size() == g.exitAt + 1);
    // The best run's own state at 5 s: it meets the best run at once, and the best run's rest spliced there finishes
    // as the best run does; the run it gives, from the load, is verified by the normal replay reader.
    size_t cut = 0;
    while (cut < g.exitAt && g.clockAt[cut] < 5.0f) ++cut;
    tas::RendezvousOptions o0;
    o0.horizon = 0.5f;
    const tas::RendezvousResult r0 = tas::rendezvous(sim, g, track, std::vector<InputFrame>(S.best.begin(), S.best.begin() + static_cast<std::ptrdiff_t>(cut)), o0);
    std::printf("  rendez-vous sans écart : %s, %d rencontre(s), avance %.3f s, fin %.3f s (la meilleure course %.3f s)\n", r0.why.c_str(), r0.meetings,
                static_cast<double>(r0.lead), static_cast<double>(r0.finish), static_cast<double>(g.clock));
    CHECK(r0.met && r0.finished && r0.refFrame > cut);
    if (r0.finished) {
        CHECK(r0.finish <= g.clock + 1.0e-4f);
        const tas::RunStudy mine = sim.study(r0.run);
        CHECK(mine.finishes() && std::abs(mine.clock - r0.finish) < 1.0e-4f);
        const tas::Verified v = tas::recordAndVerify(S.content, *S.level, *S.fp, RunCategory::AnyPercent, r0.run, 0);
        CHECK(v.ok);
        if (v.ok) CHECK(v.record.timeMs == static_cast<int64_t>(std::llround(static_cast<double>(r0.finish) * 1000.0)));
    }
    // A run that left it: Nova stops a tenth of a second where the best run runs on the ground. The beam steers her
    // back onto the best run's path (a later state of it: place, speed, ground, jumps, energy, world), behind it by
    // about what she lost; whether its rest still finishes from there is the level's (what moves with time).
    auto runs = [&](size_t i) {
        for (size_t k = i; k < i + 60 && k < track.size(); ++k)
            if (!track.grounded[k] || std::abs(g.vel[k].x) < 140.0f) return false;
        return true;
    };
    while (cut + 60 < g.exitAt && !runs(cut)) ++cut;
    std::vector<InputFrame> prefix(S.best.begin(), S.best.begin() + static_cast<std::ptrdiff_t>(cut));
    for (int k = 0; k < 12; ++k) prefix.push_back(InputFrame{});
    tas::repressRun(prefix, cut, prefix.size());
    tas::RendezvousOptions o;
    o.behind = 0.5f;  // (it lost time: it may re-join behind the best run)
    o.phase = false;  // (the steering only: the realignment is Phase.h's, measured on the level)
    o.horizon = 3.0f;
    const tas::RendezvousResult r = tas::rendezvous(sim, g, track, prefix, o);
    std::printf("  rendez-vous après un arrêt de 0,1 s : %s, %d rencontre(s), avance %.3f s (image %zu), %s, %lld essais, %lld doublons\n", r.why.c_str(), r.meetings,
                static_cast<double>(r.lead), r.refFrame, r.finished ? "finit" : ("la suite s'arrête : " + r.failWhy).c_str(), static_cast<long long>(r.tried),
                static_cast<long long>(r.duplicates));
    CHECK(r.met && r.refFrame > cut && r.lead <= 0.0f && r.lead >= -0.15f);
    CHECK(r.splices > 0);
    // Deterministic: the same seed, the same meeting.
    const tas::RendezvousResult again = tas::rendezvous(sim, g, track, prefix, o);
    CHECK(again.met == r.met && again.refFrame == r.refFrame && again.finished == r.finished && std::abs(again.lead - r.lead) < 1.0e-6f);
}

TEST_CASE("tas allocation: the front keeps priority, a share goes where the time pays") {
    tas::SectionAllocator a(5);
    // One essayeur: the front's.
    tas::SectionAllocator::Plan p = a.plan(2, 1);
    CHECK(p.front == 2 && p.frontTrainers == 1 && p.other < 0);
    // Three: the front keeps at least half of them, another section gets the rest.
    p = a.plan(2, 3);
    CHECK(p.frontTrainers >= 2 && p.frontTrainers + p.otherTrainers == 3 && p.other >= 0 && p.other != 2);
    // A section that gains for its time draws the share.
    for (int r = 0; r < 4; ++r) {
        a.record(2, 600.0, 0.0);
        a.record(4, 300.0, 120.0);
        a.nextRound();
    }
    p = a.plan(2, 3);
    CHECK(p.other == 4);
    // The gap to the theoretical time pulls too (a section never searched, the largest gap).
    tas::SectionAllocator b(4);
    b.setGaps({0.1, 0.1, 6.0, 0.1});
    CHECK(b.plan(0, 2).other == 2);
    // The shares: of the CPU time given, summing to 1.
    const std::vector<double> sh = a.shares();
    double sum = 0.0;
    for (double x : sh) sum += x;
    CHECK(std::abs(sum - 1.0) < 1.0e-9 && sh[2] > sh[4] && sh[0] == 0.0);
    // Deterministic.
    tas::SectionAllocator c(5);
    for (int r = 0; r < 4; ++r) {
        c.record(2, 600.0, 0.0);
        c.record(4, 300.0, 120.0);
        c.nextRound();
    }
    CHECK(c.plan(2, 3).other == a.plan(2, 3).other && c.plan(2, 3).frontTrainers == a.plan(2, 3).frontTrainers);
}

TEST_CASE("tas progress: the theoretical times, the diagnostics, the search's efficiency and the allocation read back; every diagnostic worded") {
    TasProgress p;
    p.levelId = "sylvanox_01";
    p.category = RunCategory::AnyPercent;
    p.phase = TasPhase::Searching;
    const std::vector<TasSectionDiag> diags = {{kTasDiagAbsorbed, "", 1667, 7.4},  {kTasDiagAbsorbed, "", 250, 0.0}, {kTasDiagDeviated, "", 2475, 0.0},
                                               {kTasDiagDeviated, "", 0, 0.0},     {kTasDiagOptimal, "", 0, 0.0},    {kTasDiagExploring, "", 0, 0.0},
                                               {kTasDiagUntried, "", 0, 0.0}};
    for (TasSectionDiag d : diags) {
        d.text = tasSectionDiagText(d);
        CHECK(!d.text.empty() && !tasSectionDiagLabel(d.kind).empty());
        p.sectionTheory.push_back({4321, d});
    }
    p.theoreticalTotalMs = 30247;
    p.search = {1234567, 8910, 2345.5};
    p.allocation = {{4, 2, 0.6}, {5, 1, 0.3}, {1, 0, 0.1}};
    const auto back = TasProgress::fromJson(p.toJson());
    CHECK(back.has_value());
    if (back) {
        CHECK(back->sectionTheory == p.sectionTheory);
        CHECK(back->theoreticalTotalMs == 30247 && back->search == p.search && back->allocation == p.allocation);
    }
    // An unknown diagnostic is left out, out-of-range numbers bounded; a file of before 2.111: nothing.
    Json j = p.toJson();
    j["sectionTheory"][0]["diag"]["kind"] = "cheat";
    j["allocation"][0]["share"] = 7.0;
    j["search"]["prunedByBound"] = -5;
    const auto odd = TasProgress::fromJson(j);
    CHECK(odd && odd->sectionTheory[0].diag.kind.empty() && odd->allocation[0].share <= 1.0 && odd->search.prunedByBound == 0);
    Json old = p.toJson();
    for (const char* k : {"sectionTheory", "theoreticalTotalMs", "search", "allocation"}) old.erase(k);
    const auto before = TasProgress::fromJson(old);
    CHECK(before && before->sectionTheory.empty() && before->theoreticalTotalMs == 0 && before->allocation.empty());
    // The new thoughts are worded.
    const std::vector<std::pair<std::string, std::vector<double>>> codes = {
        {"rendezvous", {4, 1.667, 1.2, 70.1}}, {"rendezvous", {4, 1.667, 0.1, 0.0}}, {"rendezvous_miss", {4, 2.475, 38}}, {"share", {4, 2, 5, 1}}};
    for (const auto& [code, n] : codes) {
        TasThought t;
        t.kind = "observe";
        t.code = code;
        t.n = n;
        const std::string text = tasThoughtText(t);
        CHECK(text.size() > 20 && text.find(code) == std::string::npos);
    }
}
