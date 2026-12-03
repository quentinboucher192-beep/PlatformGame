// What the TAS's network learns from (tools/tas/Features.h, ValueData.h; docs/TAS.md « Le réseau de neurones »): the
// features of a state are the same twice, read nothing into the world and fill their list; the data keep a bounded
// reservoir in a versioned file (another level hash or simulation: nothing read).

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/levels/LevelData.h"
#include "game/online/LevelFingerprint.h"
#include "game/tas/ArenaWorld.h"
#include "tests/TestFramework.h"
#include "tools/tas/Course.h"
#include "tools/tas/Features.h"
#include "tools/tas/Output.h"
#include "tools/tas/Sim.h"
#include "tools/tas/ValueData.h"

using namespace cosmic;

namespace {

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
        ok = fp && tas::readSeedReplay(std::string("data/tas/sylvanox_01/ANY_PERCENT.cprz"), "sylvanox_01", run, why);
    }
};

}  // namespace

TEST_CASE("tas value: the data keep a bounded reservoir in a versioned file") {
    tas::ValueDataset d(tas::kFeatureCount, 100, 3);
    std::vector<float> x(static_cast<size_t>(tas::kFeatureCount), 0.0f);
    for (int i = 0; i < 1000; ++i) {
        x[0] = static_cast<float>(i);
        d.add(x.data(), static_cast<float>(i) * 0.01f, 1.0f, static_cast<uint32_t>(i / 10));
    }
    CHECK(d.size() == 100);
    CHECK(d.seen() == 1000);
    // Recent situations keep coming in (never less than kMinKeep of them).
    int late = 0;
    for (size_t i = 0; i < d.size(); ++i) late += d.x(i)[0] >= 500.0f ? 1 : 0;
    CHECK(late >= 40);
    // Held out by run: a run is wholly in the training or wholly in the validation.
    for (uint32_t r : d.rows(true)) CHECK(tas::ValueDataset::heldOut(d.run(r)));
    tas::ValueKey key;
    key.level = "sylvanox_01";
    key.levelHash = "abc";
    key.category = "ANY_PERCENT";
    key.simVersion = kSimulationVersion;
    const auto bytes = d.encode(key);
    const auto back = tas::ValueDataset::decode(bytes, key);
    CHECK(back.has_value());
    if (back) {
        CHECK(back->size() == d.size());
        CHECK(back->seen() == d.seen());
        CHECK(std::equal(back->y(), back->y() + back->size(), d.y()));
    }
    tas::ValueKey other = key;
    other.levelHash = "abd";
    CHECK(!tas::ValueDataset::decode(bytes, other).has_value());
    other = key;
    other.simVersion = kSimulationVersion + 1;
    CHECK(!tas::ValueDataset::decode(bytes, other).has_value());
    std::vector<uint8_t> cut(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(bytes.size() / 3));
    CHECK(!tas::ValueDataset::decode(cut, key).has_value());
}

TEST_CASE("tas value: the features of a state are the same twice and read nothing into the world") {
    Level L;
    CHECK(L.ok);
    if (!L.ok) return;
    tas::Course course(*L.level, L.content, RunCategory::AnyPercent);
    tas::Sim sim(L.content, *L.level, course, RunCategory::AnyPercent);
    const tas::ValueFeatures fx(course, sim.world());
    tas::ArenaWorld::State snap;
    int wp = 0, checked = 0;
    bool same = true, finite = true, untouched = true, full = true, restored = true;
    for (size_t i = 0; i < L.run.size() && checked < 40; ++i) {
        sim.arena().step(L.run[i]);
        if (i % 211 != 0) continue;
        const tas::Progress p = sim.measure(wp);
        wp = p.waypoint;
        const uint64_t before = sim.arena().digest();
        float a[tas::kFeatureCount], b[tas::kFeatureCount];
        full = full && fx.extract(sim.world(), p, a) == tas::kFeatureCount;
        fx.extract(sim.world(), p, b);
        same = same && std::equal(a, a + tas::kFeatureCount, b);
        for (float v : a) finite = finite && std::isfinite(v);
        untouched = untouched && sim.arena().digest() == before;
        // A savestate put back: the same numbers.
        sim.arena().save(snap);
        sim.arena().step(L.run[i + 1 < L.run.size() ? i + 1 : i]);
        sim.arena().restore(snap);
        fx.extract(sim.world(), p, b);
        restored = restored && std::equal(a, a + tas::kFeatureCount, b);
        ++checked;
    }
    std::printf("    %d états mesurés le long de la course livrée\n", checked);
    CHECK(checked >= 30);
    CHECK(full);
    CHECK(same);
    CHECK(finite);
    CHECK(untouched);
    CHECK(restored);
}
