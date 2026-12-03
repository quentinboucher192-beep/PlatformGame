// 2.113 (tools/tas/Assembly.h, docs/TAS.md « L'assemblage des meilleures sections »): since the simulation 22 a
// section plays the same whatever the time it is reached, so the best sections of several runs can be put end to end
// where their states at a boundary agree. On a real level (sylvanox_01 ANY%) and a short run of the simulation 22
// (tests/data/tas_assembly: computed by cosmic_tas, inputs only): two runs made from it — one slower in its first
// section (a pause at the start, before Nova moves: she reaches CP1 later in the same state), one slower further on
// (a pause after CP1) — are assembled into the faster sections of each, the join's states equal; a join whose states
// differ and whose raccord fails gives nothing; every run assembled is verified by the normal replay reader.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/levels/LevelData.h"
#include "game/online/LevelFingerprint.h"
#include "game/player/Player.h"
#include "tests/TestFramework.h"
#include "tools/tas/Assembly.h"
#include "tools/tas/Course.h"
#include "tools/tas/Output.h"
#include "tools/tas/Sim.h"
#include "tools/tas/Transposition.h"

using namespace cosmic;

namespace {

constexpr const char* kRun = "tests/data/tas_assembly/sylvanox_01_ANY_PERCENT.cprz";

int64_t ms(float s) { return static_cast<int64_t>(std::llround(static_cast<double>(s) * 1000.0)); }

/// The level, its fingerprint, the run of the simulation 22 (verified), its sections.
struct Fixture {
    ContentDatabase content;
    LevelFingerprints fps;
    std::optional<LevelData> level;
    const LevelFingerprint* fp = nullptr;
    std::vector<InputFrame> run;
    int64_t runMs = 0;
    std::vector<size_t> ends;  // the frame index just after each section's end
    bool ok = false;
    Fixture() {
        content.reload();
        auto l = content.loadLevel("sylvanox_01");
        if (!l) return;
        level = std::move(*l);
        fp = fps.get(content, "sylvanox_01");
        std::string why;
        if (!fp || !tas::readSeedReplay(kRun, "sylvanox_01", run, why)) {
            std::printf("  AVERTISSEMENT : %s illisible (%s) : non testé\n", kRun, why.c_str());
            return;
        }
        const tas::Verified v = tas::recordAndVerify(content, *level, *fp, RunCategory::AnyPercent, run, 0);
        if (!v.ok) {
            std::printf("  AVERTISSEMENT : la course de %s ne se vérifie plus (%s) : à recalculer, non testé\n", kRun, v.why.c_str());
            return;
        }
        runMs = v.record.timeMs;
        ends = tas::sectionEndsOf(content, *level, RunCategory::AnyPercent, run);
        ok = ends.size() >= 3;
    }
    int64_t verified(const std::vector<InputFrame>& r) const {
        const tas::Verified v = tas::recordAndVerify(content, *level, *fp, RunCategory::AnyPercent, r, 0);
        return v.ok ? v.record.timeMs : -1;
    }
};

/// `run` with `idle` frames of nothing held inserted before frame `at` (the presses of the next frame recomputed).
std::vector<InputFrame> withPause(const std::vector<InputFrame>& run, size_t at, int idle) {
    std::vector<InputFrame> out(run.begin(), run.begin() + static_cast<std::ptrdiff_t>(at));
    for (int i = 0; i < idle; ++i) {
        InputFrame f;
        f.released = i == 0 && !out.empty() ? out.back().held : 0u;
        out.push_back(f);
    }
    for (size_t i = at; i < run.size(); ++i) {
        InputFrame f = run[i];
        if (i == at) {
            f.pressed = f.held;
            f.released = 0;
        }
        out.push_back(f);
    }
    return out;
}

/// The frontier digest of `run` after `n` frames (at a boundary).
uint64_t frontierAfter(tas::Sim& sim, const std::vector<InputFrame>& run, size_t n) {
    sim.arena().restore(sim.origin());
    for (size_t i = 0; i < n && i < run.size(); ++i) sim.arena().step(run[i]);
    const GameWorld& w = sim.world();
    const uint64_t d = tas::frontierStateDigest(w, n > 0 ? run[n - 1].held : 0u, w.zones().zoneOf(w.player().feet()));
    sim.arena().restore(sim.origin());
    return d;
}

/// The run reaching CP1 `idle` frames later in the same state: a pause where Nova stands still in its first section,
/// the clock running (the level started) — her next frames play the same, the zones ahead wake at the same distance.
/// Empty when no such place keeps her state (what moves around her there would see the pause).
std::vector<InputFrame> lateRun(const Fixture& F, tas::Sim& sim, int idle) {
    const uint64_t want = frontierAfter(sim, F.run, F.ends[0]);
    std::vector<size_t> quiet;
    sim.arena().restore(sim.origin());
    for (size_t i = 0; i < F.ends[0] && quiet.size() < 8; ++i) {
        const GameWorld& w = sim.world();
        const Player& p = w.player();
        if (w.state() == WorldState::Playing && !w.startHeld() && !w.cinematic().active() && p.grounded() && p.vel.x == 0.0f && p.vel.y == 0.0f)
            if (quiet.empty() || i > quiet.back() + 30) quiet.push_back(i);
        sim.arena().step(F.run[i]);
    }
    sim.arena().restore(sim.origin());
    for (size_t at : quiet) {
        std::vector<InputFrame> r = withPause(F.run, at, idle);
        const std::vector<size_t> e = tas::sectionEndsOf(F.content, *F.level, RunCategory::AnyPercent, r);
        if (!e.empty() && e[0] == F.ends[0] + static_cast<size_t>(idle) && frontierAfter(sim, r, e[0]) == want) return r;
    }
    return {};
}

}  // namespace

TEST_CASE("tas assembly: the better section of each run, joined where their states are equal, verified") {
    Fixture F;
    if (!F.ok) return;
    tas::Course course(*F.level, F.content, RunCategory::AnyPercent);
    tas::Sim sim(F.content, *F.level, course, RunCategory::AnyPercent);
    // Late: a pause of 1 s where Nova stands still in the first section (that section 1 s slower, Nova then plays the
    // same: her state at CP1 is the run's).
    const std::vector<InputFrame> late = lateRun(F, sim, 120);
    CHECK(!late.empty());
    if (late.empty()) {
        std::printf("  aucun endroit de la première section où une pause garde l'état de Nova : non testé\n");
        return;
    }
    // Slow: a pause after CP1 where the run still finishes (its later sections slower).
    std::vector<InputFrame> slow;
    int64_t slowMs = -1;
    for (int idle : {60, 24, 8}) {
        for (size_t k = F.ends[0] + 30; k + 1 < F.ends.back() && slowMs < 0; k += 90) {
            std::vector<InputFrame> r = withPause(F.run, k, idle);
            const int64_t t = F.verified(r);
            if (t > F.runMs) slow = std::move(r), slowMs = t;
        }
        if (slowMs > 0) break;
    }
    const int64_t lateMs = F.verified(late);
    std::printf("  course %lld ms ; ralentie au départ %lld ms ; ralentie après CP1 %lld ms\n", static_cast<long long>(F.runMs), static_cast<long long>(lateMs),
                static_cast<long long>(slowMs));
    CHECK(lateMs == F.runMs + 1000);  // (the same run, a second later: the simulation 22)
    CHECK(slowMs > F.runMs);
    if (lateMs <= 0 || slowMs <= 0) return;
    // Their states at CP1: the same frontier (Nova, what lies ahead), whatever the clock.
    const std::vector<size_t> lateEnds = tas::sectionEndsOf(F.content, *F.level, RunCategory::AnyPercent, late);
    CHECK(lateEnds.size() == F.ends.size() && lateEnds[0] == F.ends[0] + 120);
    CHECK(frontierAfter(sim, slow, F.ends[0]) == frontierAfter(sim, late, lateEnds[0]));
    // The assembly of the two: the first section of the slow one, the rest of the late one — the run itself, faster
    // than both, its states equal at the join.
    tas::Assembly a(F.content, *F.level, RunCategory::AnyPercent);
    CHECK(a.add(late, "late"));
    CHECK(a.add(slow, "slow"));
    CHECK(!a.add(slow, "slow"));  // (the same inputs: once)
    tas::AssemblyOptions o;
    o.threads = 2;
    o.budgetSeconds = 120.0;
    const float beat = static_cast<float>(std::min(lateMs, slowMs)) / 1000.0f;
    const std::vector<tas::AssembledRun> got = a.assemble(beat, o);
    const tas::AssemblyStats st = a.stats();
    std::printf("  lot %d (%d entières), somme des meilleures sections %lld ms ; états égaux %d/%d, raccords %d/%d ; assemblée %lld ms\n", st.pool, st.whole,
                static_cast<long long>(st.sumOfBestMs), st.exactOk, st.exactTried, st.raccordOk, st.raccordTried,
                static_cast<long long>(got.empty() ? 0 : ms(got.front().clock)));
    CHECK(st.pool == 2 && st.whole == 2);
    CHECK(st.sharedStates >= 1);
    CHECK(std::llabs(st.sumOfBestMs - F.runMs) <= 3);  // (each section's best: the run's own, real; each rounded to the ms)
    CHECK(!got.empty());
    if (got.empty()) return;
    const tas::AssembledRun& best = got.front();
    CHECK(best.how == "exact");
    CHECK(ms(best.clock) == F.runMs);
    CHECK(best.joins.size() == 1 && best.joins.front() >= 1);  // (at CP1, or at a later boundary before the slow one's pause)
    CHECK(best.sources.size() == 2 && best.sources.front() == "slow" && best.sources.back() == "late");
    // Every run assembled verifies: the normal replay reader gives its time.
    for (const tas::AssembledRun& r : got) CHECK(F.verified(r.inputs) == ms(r.clock));
    // Nothing more to try: the same joins are not played twice.
    CHECK(a.assemble(beat, o).empty());
}

TEST_CASE("tas assembly: a join whose states differ and whose raccord fails gives nothing; what it gives verifies") {
    Fixture F;
    if (!F.ok) return;
    // The suffix: the run 2 s late (a pause before Nova moves). The prefix: the run through CP1 only, a pause of 0.5 s
    // just before CP1 — Nova reaches it later than the run, standing, not running: another state there.
    tas::Course course(*F.level, F.content, RunCategory::AnyPercent);
    tas::Sim sim(F.content, *F.level, course, RunCategory::AnyPercent);
    const std::vector<InputFrame> late = lateRun(F, sim, 240);
    if (late.empty()) return;
    const int64_t lateMs = F.verified(late);
    CHECK(lateMs == F.runMs + 2000);
    if (lateMs <= 0) return;
    const std::vector<size_t> lateEnds = tas::sectionEndsOf(F.content, *F.level, RunCategory::AnyPercent, late);
    std::vector<InputFrame> stop = withPause(F.run, F.ends[0] - 12, 60);
    const std::vector<size_t> stopEnds = tas::sectionEndsOf(F.content, *F.level, RunCategory::AnyPercent, stop);
    if (stopEnds.empty()) return;
    stop.resize(stopEnds[0]);  // (an early arrival: through its first section only)
    CHECK(frontierAfter(sim, stop, stop.size()) != frontierAfter(sim, late, lateEnds[0]));
    // Does the late run's rest finish faster from there, taken up anywhere near its boundary frame? (what a raccord tries)
    sim.arena().restore(sim.origin());
    for (const InputFrame& f : stop) sim.arena().step(f);
    auto at = sim.take();
    sim.arena().save(*at);
    float raccord = -1.0f;
    for (int d = -2; d <= 2; ++d) {
        const float c = sim.playToExit(*at, late, static_cast<size_t>(static_cast<int>(lateEnds[0]) + d), static_cast<float>(lateMs) / 1000.0f, nullptr,
                                       stop.back().held);
        if (c >= 0.0f && (raccord < 0.0f || c < raccord)) raccord = c;
    }
    sim.give(std::move(at));
    tas::Assembly a(F.content, *F.level, RunCategory::AnyPercent);
    CHECK(a.add(late, "late"));
    CHECK(a.add(stop, "early", 1, 0.0f));
    tas::AssemblyOptions o;
    o.threads = 2;
    o.budgetSeconds = 120.0;
    o.repair = false;  // (the raccord alone)
    o.realign = 2;
    const std::vector<tas::AssembledRun> got = a.assemble(static_cast<float>(lateMs) / 1000.0f, o);
    const tas::AssemblyStats st = a.stats();
    std::printf("  raccord à la main : %s ; assemblage : %zu course(s), raccords %d/%d\n", raccord >= 0.0f ? std::to_string(ms(raccord)).c_str() : "aucun", got.size(),
                st.raccordOk, st.raccordTried);
    CHECK(st.exactTried == 0);  // (no equal state: no exact join)
    CHECK(st.raccordTried >= 1);
    if (raccord < 0.0f) {
        CHECK(got.empty());  // the raccord fails: refused, nothing offered
    } else {
        std::printf("  (le raccord finit depuis cet état : le refus n'est pas testé ici)\n");
    }
    // With the repair (the rendez-vous): whatever it gives is faster and verifies.
    tas::Assembly b(F.content, *F.level, RunCategory::AnyPercent);
    b.add(late, "late");
    b.add(stop, "early", 1, 0.0f);
    o.repair = true;
    o.repairHorizon = 1.0f;
    for (const tas::AssembledRun& r : b.assemble(static_cast<float>(lateMs) / 1000.0f, o)) {
        CHECK(ms(r.clock) < lateMs);
        CHECK(F.verified(r.inputs) == ms(r.clock));
    }
}
