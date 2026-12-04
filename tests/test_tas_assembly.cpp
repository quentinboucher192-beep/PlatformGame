// 2.114 (tools/tas/Assembly.h, docs/TAS.md « L'assemblage des meilleures sections »): since the simulation 22 a
// section plays the same whatever the time it is reached, so the best sections of several runs can be put end to end
// where their states at a boundary agree. On a real level (sylvanox_01 ANY%) and a run of the simulation 22
// (tests/data/tas_assembly: the first run of a cosmic_tas training of 2.114, 1:25.567; given a second where Nova stands
// still as soon as the level starts): two runs made from it — one slower in its first section (a pause where Nova stands
// still: she reaches CP1 later in the same state), one slower further on (a pause after CP1) — are assembled into the
// faster sections of each, the join's states equal; a join whose states differ and whose raccord fails gives nothing;
// every run assembled is verified by the normal replay reader.
// 2.115: a join inside a section (a run ahead where Nova is in the state she has in a slower run, then the slower run's
// rest) and the search from an early way that no join plays (docs/TAS.md « La recherche depuis une avance »): every run
// they give is verified, never through a solid.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/Entity.h"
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

/// The level, its fingerprint, the run of the simulation 22 (verified), its sections.
struct Fixture {
    ContentDatabase content;
    LevelFingerprints fps;
    std::optional<LevelData> level;
    const LevelFingerprint* fp = nullptr;
    std::vector<InputFrame> run;
    int64_t runMs = 0;
    std::vector<size_t> ends;  // the frame index just after each section's end
    std::unique_ptr<tas::Assembly> keys;  // (its boundaries' keys)
    bool ok = false;
    Fixture() {
        content.reload();
        auto l = content.loadLevel("sylvanox_01");
        if (!l) return;
        level = std::move(*l);
        fp = fps.get(content, "sylvanox_01");
        keys = std::make_unique<tas::Assembly>(content, *level, RunCategory::AnyPercent);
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
        if (ends.size() < 3) return;
        // A machine's run never stands still: the runs of the tests start with a second where Nova does (as soon as the
        // level starts), a place where a pause leaves her state as it is.
        if (quiet().empty()) {
            std::vector<InputFrame> r = withPause(run, firstPlaying(), 120);
            const tas::Verified w = tas::recordAndVerify(content, *level, *fp, RunCategory::AnyPercent, r, 0);
            if (!w.ok) {
                std::printf("  AVERTISSEMENT : la course de %s, une seconde immobile au départ, ne finit plus (%s) : non testé\n", kRun, w.why.c_str());
                return;
            }
            run = std::move(r);
            runMs = w.record.timeMs;
            ends = tas::sectionEndsOf(content, *level, RunCategory::AnyPercent, run);
        }
        ok = ends.size() >= 3;
    }
    /// The first frame where the level is played (its intro over, its clock started).
    size_t firstPlaying() const {
        tas::Course course(*level, content, RunCategory::AnyPercent);
        tas::Sim sim(content, *level, course, RunCategory::AnyPercent);
        for (size_t i = 0; i < run.size(); ++i) {
            const GameWorld& w = sim.world();
            if (w.state() == WorldState::Playing && !w.startHeld() && !w.cinematic().active()) return i;
            sim.arena().step(run[i]);
        }
        return 0;
    }
    /// The frames of the first section where Nova stands still, the level started (30 frames apart at least).
    std::vector<size_t> quiet() const {
        tas::Course course(*level, content, RunCategory::AnyPercent);
        tas::Sim sim(content, *level, course, RunCategory::AnyPercent);
        std::vector<size_t> out;
        for (size_t i = 0; i < ends[0] && out.size() < 8; ++i) {
            const GameWorld& w = sim.world();
            const Player& p = w.player();
            if (w.state() == WorldState::Playing && !w.startHeld() && !w.cinematic().active() && p.grounded() && p.vel.x == 0.0f && p.vel.y == 0.0f)
                if (out.empty() || i > out.back() + 30) out.push_back(i);
            sim.arena().step(run[i]);
        }
        return out;
    }
    int64_t verified(const std::vector<InputFrame>& r) const {
        const tas::Verified v = tas::recordAndVerify(content, *level, *fp, RunCategory::AnyPercent, r, 0);
        return v.ok ? v.record.timeMs : -1;
    }
};

/// The assembly's key of `run` after `n` frames (at the end of the first section: CP1).
uint64_t frontierAfter(const Fixture& F, tas::Sim& sim, const std::vector<InputFrame>& run, size_t n) {
    sim.arena().restore(sim.origin());
    for (size_t i = 0; i < n && i < run.size(); ++i) sim.arena().step(run[i]);
    const GameWorld& w = sim.world();
    const uint64_t d = F.keys->boundaryKey(w, n > 0 ? run[n - 1].held : 0u, 0);
    sim.arena().restore(sim.origin());
    return d;
}

/// The run reaching CP1 `idle` frames later in the same state: a pause where Nova stands still in its first section,
/// the clock running (the level started) — her next frames play the same, the zones ahead wake at the same distance.
/// Empty when no such place keeps her state (what moves around her there would see the pause).
std::vector<InputFrame> lateRun(const Fixture& F, tas::Sim& sim, int idle) {
    const uint64_t want = frontierAfter(F, sim, F.run, F.ends[0]);
    const std::vector<size_t> quiet = F.quiet();
    for (size_t at : quiet) {
        std::vector<InputFrame> r = withPause(F.run, at, idle);
        const std::vector<size_t> e = tas::sectionEndsOf(F.content, *F.level, RunCategory::AnyPercent, r);
        if (!e.empty() && e[0] == F.ends[0] + static_cast<size_t>(idle) && frontierAfter(F, sim, r, e[0]) == want) return r;
        std::printf("  (pause à l'image %zu : CP1 à l'image %zu au lieu de %zu, état %s)\n", at, e.empty() ? size_t(0) : e[0], F.ends[0] + static_cast<size_t>(idle),
                    !e.empty() && frontierAfter(F, sim, r, e[0]) == want ? "égal" : "autre");
    }
    std::printf("  (%zu endroit(s) où Nova est immobile dans la première section, sur %zu images)\n", quiet.size(), F.ends[0]);
    return {};
}

/// A way through CP1 EARLIER than `late` there, in another state (a pause in its first section while Nova runs: she
/// reaches CP1 later than the run, slower, the zone ahead woken earlier for her), whose raccord into `late` fails (its
/// rest from there, at its boundary frame ± 2 and where Nova was nearest, does not finish sooner). Empty: none found.
std::vector<InputFrame> failingPrefix(const Fixture& F, tas::Sim& sim, const std::vector<InputFrame>& late, int64_t lateMs, int* triedOut = nullptr) {
    const float beat = static_cast<float>(lateMs) / 1000.0f;
    const std::vector<size_t> lateEnds = tas::sectionEndsOf(F.content, *F.level, RunCategory::AnyPercent, late);
    const tas::RunStudy lateStudy = sim.study(late);
    const uint64_t lateKey = frontierAfter(F, sim, late, lateEnds[0]);
    // What a raccord tries, by hand: the late one's rest from the prefix's end, taken up at its boundary frame ± 2 and
    // where Nova was nearest; the fastest finish faster than the late one (negative: none).
    auto byHand = [&](const std::vector<InputFrame>& prefix) {
        sim.arena().restore(sim.origin());
        for (const InputFrame& f : prefix) sim.arena().step(f);
        auto at = sim.take();
        sim.arena().save(*at);
        std::vector<size_t> starts;
        for (int d = -2; d <= 2; ++d) starts.push_back(static_cast<size_t>(static_cast<int>(lateEnds[0]) + d));
        for (size_t x : lateStudy.nearest(sim.world().player().feet(), sim.world().player().vel, lateEnds[0], 120, 2)) starts.push_back(x);
        float best = -1.0f;
        for (size_t s0 : starts) {
            const float c = sim.playToExit(*at, late, s0, beat, nullptr, prefix.back().held);
            if (c >= 0.0f && ms(c) < lateMs && (best < 0.0f || c < best)) best = c;
        }
        sim.give(std::move(at));
        sim.arena().restore(sim.origin());
        return best;
    };
    // The first such prefix whose raccord fails (pauses of 0.75 s at a few places of the first section).
    std::vector<InputFrame> prefix;
    int tried = 0;
    for (size_t back = 60; back < F.ends[0] && prefix.empty() && tried < 12; back += 90, ++tried) {
        std::vector<InputFrame> r = withPause(F.run, F.ends[0] - back, 90);
        const std::vector<size_t> e = tas::sectionEndsOf(F.content, *F.level, RunCategory::AnyPercent, r);
        if (e.empty() || e[0] >= lateEnds[0]) continue;  // (it must be faster there than the late one)
        r.resize(e[0]);
        if (frontierAfter(F, sim, r, r.size()) == lateKey) continue;
        if (byHand(r) < 0.0f) prefix = std::move(r);
    }
    if (triedOut) *triedOut = tried;
    return prefix;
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
    CHECK(frontierAfter(F, sim, slow, F.ends[0]) == frontierAfter(F, sim, late, lateEnds[0]));
    // The assembly of the two: the first section of the slow one, the rest of the late one — the run itself, faster
    // than both, its states equal at the join.
    tas::Assembly a(F.content, *F.level, RunCategory::AnyPercent);
    CHECK(a.add(late, "late"));
    CHECK(a.add(slow, "slow"));
    CHECK(!a.add(slow, "slow"));  // (the same inputs: once)
    tas::AssemblyOptions o;
    o.threads = 2;
    o.budgetSeconds = 120.0;
    o.midJoins = false;  // (2.115: the joins inside a section and the search from an early way: their own tests below)
    o.research = false;
    const float beat = static_cast<float>(std::min(lateMs, slowMs)) / 1000.0f;
    const std::vector<tas::AssembledRun> got = a.assemble(beat, o);
    const tas::AssemblyStats st = a.stats();
    std::printf("  lot %d (%d entières), somme des meilleures sections %lld ms ; états égaux %d/%d, raccords %d/%d ; assemblée %lld ms\n", st.pool, st.whole,
                static_cast<long long>(st.sumOfBestMs), st.exactOk, st.exactTried, st.raccordOk, st.raccordTried,
                static_cast<long long>(got.empty() ? 0 : ms(got.front().clock)));
    CHECK(st.pool == 2 && st.whole == 2);
    CHECK(st.sharedStates >= 1);
    // Each section's best is at worst the run's own (each rounded to the ms): a section of the slow one, played after its
    // pause, may even be faster than the run's.
    CHECK(st.sumOfBestMs > 0 && st.sumOfBestMs <= F.runMs + 3);
    CHECK(!got.empty());
    if (got.empty()) return;
    for (const tas::AssembledRun& r : got)
        std::printf("    %s : %lld ms (prévu %lld), après la section %d, %s + %s\n", r.how.c_str(), static_cast<long long>(ms(r.clock)), static_cast<long long>(ms(r.predicted)),
                    r.joins.empty() ? 0 : r.joins.front(), r.sources.empty() ? "?" : r.sources.front().c_str(), r.sources.empty() ? "?" : r.sources.back().c_str());
    // The join at CP1, the states equal: the slow one's first section, the late one's rest — the run itself, faster
    // than both, exactly the time predicted.
    const auto exact = std::find_if(got.begin(), got.end(), [](const tas::AssembledRun& r) { return r.how == "exact" && r.joins == std::vector<int>{1}; });
    CHECK(exact != got.end());
    if (exact != got.end()) {
        CHECK(ms(exact->clock) == F.runMs);
        CHECK(ms(exact->predicted) == F.runMs);
        // (the run's own keys, frame by frame, to its exit)
        bool same = exact->inputs.size() <= F.run.size();
        for (size_t i = 0; same && i < exact->inputs.size(); ++i) same = exact->inputs[i].held == F.run[i].held && exact->inputs[i].moveX == F.run[i].moveX;
        CHECK(same);
        CHECK(exact->sources.size() == 2 && exact->sources.front() == "slow" && exact->sources.back() == "late");
    }
    CHECK(ms(got.front().clock) <= F.runMs);  // (the fastest first)
    // Every run assembled verifies: the normal replay reader gives its time.
    for (const tas::AssembledRun& r : got) CHECK(F.verified(r.inputs) == ms(r.clock));
    // Nothing more to try: the same joins are not played twice.
    CHECK(a.assemble(beat, o).empty());
}

TEST_CASE("tas assembly: a join whose states differ and whose raccord fails gives nothing; what it gives verifies") {
    Fixture F;
    if (!F.ok) return;
    tas::Course course(*F.level, F.content, RunCategory::AnyPercent);
    tas::Sim sim(F.content, *F.level, course, RunCategory::AnyPercent);
    // The suffix: the run 2 s late (a pause where Nova stands still). The prefix: the run through CP1 only, a pause in its
    // first section while Nova runs — she reaches CP1 later than the run, in another state (slower, the zone ahead woken
    // earlier for her): a prefix faster than the late one's, a join that predicts a gain.
    const std::vector<InputFrame> late = lateRun(F, sim, 240);
    if (late.empty()) return;
    const int64_t lateMs = F.verified(late);
    CHECK(lateMs == F.runMs + 2000);
    if (lateMs <= 0) return;
    const float beat = static_cast<float>(lateMs) / 1000.0f;
    int tried = 0;
    const std::vector<InputFrame> prefix = failingPrefix(F, sim, late, lateMs, &tried);
    std::printf("  préfixe dont le raccord échoue : %s (%d essayé(s))\n", prefix.empty() ? "aucun" : std::to_string(prefix.size()).c_str(), tried);
    if (prefix.empty()) {
        std::printf("  (chaque raccord finit depuis ces états : le refus n'est pas testé ici)\n");
    } else {
        // The assembly, the raccord alone: refused, nothing offered.
        tas::Assembly a(F.content, *F.level, RunCategory::AnyPercent);
        CHECK(a.add(late, "late"));
        CHECK(a.add(prefix, "early", 1, 0.0f));
        tas::AssemblyOptions o;
        o.threads = 2;
        o.budgetSeconds = 120.0;
        o.repair = false;
        o.midJoins = false;  // (2.115: their own tests below)
        o.research = false;
        const std::vector<tas::AssembledRun> got = a.assemble(beat, o);
        const tas::AssemblyStats st = a.stats();
        std::printf("  assemblage : %zu course(s), états égaux %d/%d, raccords %d/%d\n", got.size(), st.exactOk, st.exactTried, st.raccordOk, st.raccordTried);
        CHECK(st.pool == 2 && st.whole == 1);
        CHECK(st.exactTried == 0);  // (no equal state)
        CHECK(st.raccordTried == 1 && st.raccordOk == 0);
        CHECK(got.empty());
        // With the repair (the rendez-vous): whatever it gives is faster and verifies.
        tas::Assembly b(F.content, *F.level, RunCategory::AnyPercent);
        b.add(late, "late");
        b.add(prefix, "early", 1, 0.0f);
        o.repair = true;
        o.repairHorizon = 1.0f;
        const std::vector<tas::AssembledRun> repaired = b.assemble(beat, o);
        std::printf("  avec la réparation : %zu course(s)%s\n", repaired.size(), repaired.empty() ? "" : (", " + std::to_string(ms(repaired.front().clock)) + " ms").c_str());
        for (const tas::AssembledRun& r : repaired) {
            CHECK(r.how == "rendezvous");
            CHECK(ms(r.clock) < lateMs);
            CHECK(F.verified(r.inputs) == ms(r.clock));
        }
    }
}

TEST_CASE("tas assembly: a join inside a section (a run ahead, Nova in the state she has in a slower run) gives the run, verified") {
    Fixture F;
    if (!F.ok) return;
    tas::Course course(*F.level, F.content, RunCategory::AnyPercent);
    tas::Sim sim(F.content, *F.level, course, RunCategory::AnyPercent);
    // The slower run: a pause of 1 s where Nova stands still in the first section (every state after it is the run's,
    // 1 s later). Ahead of it: the run itself, but only to the middle of its second section (no whole run of its own).
    const std::vector<InputFrame> late = lateRun(F, sim, 120);
    if (late.empty()) return;
    const int64_t lateMs = F.verified(late);
    CHECK(lateMs == F.runMs + 1000);
    if (lateMs <= 0) return;
    const size_t cut = (F.ends[0] + F.ends[1]) / 2;
    const std::vector<InputFrame> ahead(F.run.begin(), F.run.begin() + static_cast<std::ptrdiff_t>(cut));
    tas::Assembly a(F.content, *F.level, RunCategory::AnyPercent);
    CHECK(a.add(late, "late"));
    CHECK(a.add(ahead, "ahead", 1, 0.0f));
    tas::AssemblyOptions o;
    o.threads = 2;
    o.budgetSeconds = 120.0;
    o.maxTries = 0;  // (no join at a checkpoint: the joins inside a section alone)
    o.midJoins = true;  // (off by default)
    o.research = false;
    const float beat = static_cast<float>(lateMs) / 1000.0f;
    const std::vector<tas::AssembledRun> got = a.assemble(beat, o);
    const tas::AssemblyStats st = a.stats();
    std::printf("  en cours de section : %d trouvée(s), %d essayée(s), %d plus rapide(s) ; la meilleure %lld ms (la course %lld ms, la lente %lld ms)\n", st.midFound,
                st.midTried, st.midOk, static_cast<long long>(got.empty() ? 0 : ms(got.front().clock)), static_cast<long long>(F.runMs), static_cast<long long>(lateMs));
    CHECK(st.exactTried == 0 && st.raccordTried == 0);
    CHECK(st.midFound >= 1);
    CHECK(st.midOk >= 1);
    CHECK(!got.empty());
    if (got.empty()) return;
    for (const tas::AssembledRun& r : got) {
        std::printf("    %s : %lld ms (prévu %lld), section %d, %s + %s\n", r.how.c_str(), static_cast<long long>(ms(r.clock)), static_cast<long long>(ms(r.predicted)),
                    r.joins.empty() ? 0 : r.joins.back(), r.sources.empty() ? "?" : r.sources.front().c_str(), r.sources.empty() ? "?" : r.sources.back().c_str());
        CHECK(r.how == "mid");
        CHECK(ms(r.clock) < lateMs);
        CHECK(F.verified(r.inputs) == ms(r.clock));  // (the normal replay reader gives its time)
        CHECK(sim.clipAt(r.inputs) < 0.0f);           // (never through a solid)
    }
    // The run's own states 1 s earlier: the run itself, the time predicted within two frames (the slower run's frame met
    // may be one or two away from the same state: a few px, the same speed within 20 px/s).
    CHECK(ms(got.front().clock) <= F.runMs);
    CHECK(std::any_of(got.begin(), got.end(), [&](const tas::AssembledRun& r) { return ms(r.clock) == F.runMs && std::abs(ms(r.predicted) - F.runMs) <= 17; }));
    // Nothing more to try: the same joins are not played twice.
    CHECK(a.assemble(beat, o).empty());
}

TEST_CASE("tas assembly: the search from an early way no join plays reaches the next checkpoint ahead, its arrivals pooled") {
    Fixture F;
    if (!F.ok) return;
    tas::Course course(*F.level, F.content, RunCategory::AnyPercent);
    tas::Sim sim(F.content, *F.level, course, RunCategory::AnyPercent);
    // The best run: the run 2 s late (a pause where Nova stands still). The way: through CP1 earlier than it, in another
    // state — Nova's own, only a zone's clock differs (it woke earlier for her) —, its raccord failing (as above).
    const std::vector<InputFrame> late = lateRun(F, sim, 240);
    if (late.empty()) return;
    const int64_t lateMs = F.verified(late);
    if (lateMs <= 0) return;
    const std::vector<InputFrame> prefix = failingPrefix(F, sim, late, lateMs);
    if (prefix.empty()) {
        std::printf("  (chaque raccord finit depuis ces états : la recherche n'est pas testée ici)\n");
        return;
    }
    tas::Assembly a(F.content, *F.level, RunCategory::AnyPercent);
    CHECK(a.add(late, "late"));
    CHECK(a.add(prefix, "early", 1, 0.0f));
    tas::AssemblyOptions o;
    o.threads = 2;
    o.budgetSeconds = 90.0;
    o.repair = false;
    o.midJoins = false;
    o.research = true;  // (off by default in a training)
    o.researchMinBudget = 0.0;
    o.researchSeconds = 60.0;
    o.researchDepth = 1;  // (the next section only)
    std::vector<std::string> said;
    o.log = [&](const std::string& s) { said.push_back(s); };
    const float beat = static_cast<float>(lateMs) / 1000.0f;
    const size_t before = a.size();
    const std::vector<tas::AssembledRun> got = a.assemble(beat, o);
    const tas::AssemblyStats st = a.stats();
    for (const std::string& s : said) std::printf("  %s\n", s.c_str());
    std::printf("  raccords %d/%d ; recherches %d (en avance %d), %d course(s) plus rapide(s), %lld essais ; lot %zu -> %zu ; la meilleure %lld ms (la lente %lld ms)\n",
                st.raccordOk, st.raccordTried, st.researchTried, st.researchAhead, st.researchOk, static_cast<long long>(st.researchExplored), before, a.size(),
                static_cast<long long>(got.empty() ? 0 : ms(got.front().clock)), static_cast<long long>(lateMs));
    CHECK(st.raccordTried == 1 && st.raccordOk == 0);  // (no raccord: the search alone)
    CHECK(st.researchTried == 1);
    CHECK(st.researchExplored > 0);
    CHECK(said.size() == 1 && said.front().find("Recherche depuis l'avance") == 0 && said.front().find("horloges") != std::string::npos);
    // Ahead at CP2 (the late run lost 2 s in the first section); its arrivals that do not re-join are the pool's (the next
    // calls search on from them).
    CHECK(st.researchAhead == 1);
    CHECK(a.size() > before);
    CHECK(a.pending() > 0);
    for (const tas::AssembledRun& r : got) {
        CHECK(r.how == "research");
        CHECK(ms(r.clock) < lateMs);
        CHECK(F.verified(r.inputs) == ms(r.clock));  // (the normal replay reader gives its time)
        CHECK(sim.clipAt(r.inputs) < 0.0f);           // (never through a solid)
        CHECK(r.joins == std::vector<int>{1});
    }
    // The same way is not searched again (the next call may search from the arrivals it left in the pool, at CP2).
    said.clear();
    o.researchSeconds = 5.0;
    o.researchLeast = 1.0;
    o.researchMax = 1;
    a.assemble(beat, o);
    for (const std::string& s : said) {
        std::printf("  (appel suivant) %s\n", s.c_str());
        CHECK(s.find("fin de la section 1 (early)") == std::string::npos);
    }
}

TEST_CASE("tas assembly: a training's early way at CP2, searched from its end, finishes sooner than its best run, verified") {
    // tests/data/tas_assembly: a training of 2.114 (sylvanox_01 ANY%, the simulation 22): its best run (1:25.517) and its
    // run so far in a branch round (--save-partial), through CP2 0.875 s earlier than the best run, in another state (its
    // energy, its place, the clock of the zone CP2 opens: no join plays from there).
    Fixture F;
    if (!F.ok) return;
    std::vector<InputFrame> best, lead;
    std::string why;
    if (!tas::readSeedReplay("tests/data/tas_assembly/sylvanox_01_best_85517.cprz", "sylvanox_01", best, why) ||
        !tas::readSeedReplay("tests/data/tas_assembly/sylvanox_01_lead_cp2.cprz", "sylvanox_01", lead, why)) {
        std::printf("  AVERTISSEMENT : courses illisibles (%s) : non testé\n", why.c_str());
        return;
    }
    const int64_t bestMs = F.verified(best);
    if (bestMs <= 0) {
        std::printf("  AVERTISSEMENT : la meilleure course ne se vérifie plus : à recalculer, non testé\n");
        return;
    }
    CHECK(bestMs == 85517);
    tas::Course course(*F.level, F.content, RunCategory::AnyPercent);
    tas::Sim sim(F.content, *F.level, course, RunCategory::AnyPercent);
    tas::Assembly a(F.content, *F.level, RunCategory::AnyPercent);
    CHECK(a.add(best, "best"));
    CHECK(a.add(lead, "lead", 2, 0.0f));
    tas::AssemblyOptions o;
    o.threads = 2;
    o.budgetSeconds = 150.0;
    o.repair = false;
    o.midJoins = false;
    o.research = true;  // (off by default in a training)
    o.researchMinBudget = 0.0;
    o.researchShare = 0.95;
    o.researchSeconds = 140.0;
    o.researchMax = 1;    // (the largest lead: at CP2)
    o.researchDepth = 1;  // (section 3 only)
    std::vector<std::string> said;
    o.log = [&](const std::string& s) { said.push_back(s); };
    const float beat = static_cast<float>(bestMs) / 1000.0f;
    const std::vector<tas::AssembledRun> got = a.assemble(beat, o);
    const tas::AssemblyStats st = a.stats();
    for (const std::string& s : said) std::printf("  %s\n", s.c_str());
    std::printf("  somme des meilleures sections %lld ms ; raccords %d/%d ; recherches %d (en avance %d), %d course(s) plus rapide(s) ; la meilleure %lld ms\n",
                static_cast<long long>(st.sumOfBestMs), st.raccordOk, st.raccordTried, st.researchTried, st.researchAhead, st.researchOk,
                static_cast<long long>(got.empty() ? 0 : ms(got.front().clock)));
    CHECK(st.pool == 2 && st.whole == 1);
    CHECK(st.raccordOk == 0);  // (no raccord plays from the lead's states)
    CHECK(st.researchTried == 1);
    CHECK(said.size() == 1 && said.front().find("fin de la section 2 (lead)") != std::string::npos);
    CHECK(st.researchAhead == 1);
    CHECK(!got.empty());
    for (const tas::AssembledRun& r : got) {
        CHECK(r.how == "research");
        CHECK(ms(r.clock) < bestMs);
        CHECK(F.verified(r.inputs) == ms(r.clock));  // (the normal replay reader gives its time)
        CHECK(sim.clipAt(r.inputs) < 0.0f);           // (never through a solid)
        CHECK(r.joins == std::vector<int>{2});
    }
}
