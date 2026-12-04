// The training of the TAS's network (tools/tas/ValueTrain.h; docs/TAS.md « Le réseau de neurones »): the labels are the
// time left on a run, a network learns them, its files are versioned, its estimate is never under the admissible bound;
// the progress file keeps its line (ADMINISTRATION › TAS, the IA tab).

#include <cmath>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/Paths.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/levels/LevelData.h"
#include "game/online/LevelFingerprint.h"
#include "game/tas/TasProgress.h"
#include "tests/TestFramework.h"
#include "tools/tas/Course.h"
#include "tools/tas/Output.h"
#include "tools/tas/Sim.h"
#include "tools/tas/ValueData.h"
#include "tools/tas/ValueGuide.h"
#include "tools/tas/ValueTrain.h"
#include "ui/screens/AdminTasValue.h"

using namespace cosmic;

namespace {

/// 2.112: a machine's run of the simulation 22 (the run shipped in data/tas is of the 21st and no longer plays to the
/// exit): the best run of a 20-minute training of 2.114, 1:25.517 — not tests/TasFixtures.h's (1:25.417), whose id puts
/// it among the runs held out of the training (one in eight, ValueDataset::heldOut): learned alone, it would train
/// nothing.
constexpr const char* kRun = "tests/data/tas_assembly/sylvanox_01_best_85517.cprz";

struct Level {
    ContentDatabase content;
    LevelFingerprints fps;
    std::optional<LevelData> level;
    const LevelFingerprint* fp = nullptr;
    std::vector<InputFrame> run;
    bool ok = false;
    Level() {
        content.reload();
        auto l = content.loadLevel("sylvanox_01");
        if (!l) return;
        level = std::move(*l);
        fp = fps.get(content, "sylvanox_01");
        std::string why;
        ok = fp && tas::readSeedReplay(std::string(kRun), "sylvanox_01", run, why);
    }
};

}  // namespace

TEST_CASE("tas value: the labels are the time left on a run, and a network learns them") {
    Level L;
    CHECK(L.ok);
    if (!L.ok) return;
    tas::ValueSystem::Setup s;
    s.content = &L.content;
    s.level = &*L.level;
    s.levelId = "sylvanox_01";
    s.levelHash = L.fp->hash;
    s.dir = fs::temp_directory_path() / "cosmic_tas_value_test";
    std::error_code ec;
    fs::remove_all(s.dir, ec);
    tas::ValueSystem vs(s);
    // Its situations from the load, every 8 frames: the label is the clock still to run (0 at the exit).
    tas::ValueDataset d;
    tas::CollectOptions o;
    // A run of an older simulation no longer reaches the exit (2.112: the 21st's, under the rules of the 22nd): to be
    // computed again, said, not tested.
    if (!vs.sim().study(L.run).finishes()) {
        std::printf("  AVERTISSEMENT : %s ne va plus jusqu'à la sortie avec les règles de cette simulation (%d) : à recalculer, non testé\n", kRun,
                    kSimulationVersion);
        return;
    }
    CHECK(!tas::ValueDataset::heldOut(tas::valueRunId(L.run)));  // (a run the training learns: see kRun)
    const int added = tas::collectRun(vs.sim(), vs.features(), L.run, o, d);
    CHECK(added > 500);
    bool decreasing = true;
    for (size_t i = 1; i < d.size(); ++i) decreasing = decreasing && d.y(i) <= d.y(i - 1);
    CHECK(decreasing);
    const tas::Verified v = tas::recordAndVerify(L.content, *L.level, *L.fp, RunCategory::AnyPercent, L.run, 0);
    CHECK(v.ok);
    if (v.ok && d.size() > 0) {
        // (the first situation: its clock has hardly run, if at all; the last: the exit a few frames away)
        const float total = static_cast<float>(v.record.timeMs) / 1000.0f;
        CHECK(d.y(0) <= total + 0.001f && d.y(0) >= total - 0.1f);
        CHECK(d.y(d.size() - 1) >= 0.0f && d.y(d.size() - 1) < 0.1f);
    }
    // A partial run with a given finish: its situations from `from` on only.
    tas::ValueDataset part;
    tas::CollectOptions po;
    po.from = 3000;
    po.finish = 99.0f;
    const int partAdded = tas::collectRun(vs.sim(), vs.features(), std::vector<InputFrame>(L.run.begin(), L.run.begin() + 4000), po, part);
    CHECK(partAdded == 126);  // (one every 8 frames, frames 3000 to 4000 included: the run alive all along, whatever run it is)
    // The network learns the run (its own error on it, after training on it: an upper bound of what it can do).
    vs.offerWhole(L.run);
    CHECK(vs.ingest() == static_cast<size_t>(added));
    tas::ValueTrainOptions t;
    t.epochs = 60;
    t.hidden = {32, 32};
    const tas::ValueReport r = vs.train(t);
    CHECK(r.epochs == 60);
    const tas::ValueError e = vs.accuracyAlong(L.run);
    std::printf("    la course de la machine apprise : %zu situations, erreur %.0f ms (p90 %.0f ms)\n", e.n, e.maeMs, e.p90Ms);
    CHECK(e.n == static_cast<size_t>(added));
    CHECK(e.maeMs < 2000.0);
    // Its line in the progress file, its files written (versioned: another hash reads nothing).
    const TasValue line = tas::valueStatusOf(vs);
    CHECK(line.samples == static_cast<int64_t>(added));
    CHECK(!line.trainedAt.empty());
    CHECK(vs.save());
    {
        tas::ValueSystem again(s);
        again.load();
        CHECK(again.model() != nullptr);
        CHECK(again.data().size() == vs.data().size());
        tas::ValueSystem::Setup other = s;
        other.levelHash = "0000";
        tas::ValueSystem none(other);
        none.load();
        CHECK(none.model() == nullptr);
        CHECK(none.data().size() == 0);
    }
    // The guide: the bound to the exit is never above the time the run really took from there; its estimate never under it.
    tas::Sim& sim = vs.sim();
    sim.arena().restore(sim.origin());
    int wp = 0;
    bool admissible = true, floored = true;
    for (size_t i = 0; i < L.run.size(); ++i) {
        sim.arena().step(L.run[i]);
        if (i % 300 != 0) continue;
        const tas::Progress p = sim.measure(wp);
        wp = p.waypoint;
        if (p.finished) break;
        const float left = static_cast<float>(v.record.timeMs) / 1000.0f - p.clock;
        const float b = vs.guide().bound(sim.world());
        admissible = admissible && b <= left + 1e-3f;
        floored = floored && vs.guide().estimate(sim.world(), p) >= b;
    }
    CHECK(admissible);
    CHECK(floored);
    fs::remove_all(s.dir, ec);
}

TEST_CASE("tas value: the progress file keeps the network's line") {
    TasProgress p;
    p.levelId = "sylvanox_01";
    CHECK(!p.toJson().contains("value"));
    p.value = TasValue{412000, 180, 420, "2026-12-03T10:00:00Z"};
    const auto back = TasProgress::fromJson(p.toJson());
    CHECK(back.has_value());
    if (!back) return;
    CHECK(back->value == p.value);
    CHECK(tasadmin::valueLineText(*p.value) == "Réseau : 412 000 situations apprises · erreur ±0,18 s");
    CHECK(tasadmin::valueLineText(TasValue{900, 0, 0, ""}) == "Réseau : 900 situations recueillies, pas encore entraîné");
    // Trained, its error not measured yet (no run held out): no « ±0,00 s » made up.
    CHECK(tasadmin::valueLineText(TasValue{900, 0, 0, "2026-12-03T10:00:00Z"}) == "Réseau : 900 situations apprises");
    CHECK(tasadmin::valueLineText(TasValue{}).empty());
    // Numbers out of range are clamped.
    Json j = p.toJson();
    j["value"]["maeMs"] = -5;
    j["value"]["samples"] = 1.0e12;
    const auto clamped = TasProgress::fromJson(j);
    CHECK(clamped && clamped->value && clamped->value->maeMs == 0 && clamped->value->samples == 1000000000);
}
