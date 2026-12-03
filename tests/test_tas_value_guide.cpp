// The TAS's network in the search (tools/tas/ValueGuide.h, cosmic_tas --value; docs/TAS.md « Le réseau de neurones »):
// it re-orders the beam's candidates and re-allocates its moves without dropping a candidate or changing their number.

#include <algorithm>
#include <memory>
#include <numeric>
#include <optional>
#include <string>
#include <vector>

#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/levels/LevelData.h"
#include "game/online/LevelFingerprint.h"
#include "tests/TestFramework.h"
#include "tools/tas/Course.h"
#include "tools/tas/Features.h"
#include "tools/tas/Output.h"
#include "tools/tas/Sim.h"
#include "tools/tas/Value.h"
#include "tools/tas/ValueGuide.h"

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

TEST_CASE("tas value: the guide re-orders and re-allocates, never drops") {
    Level L;
    CHECK(L.ok);
    if (!L.ok) return;
    tas::Course course(*L.level, L.content, RunCategory::AnyPercent);
    tas::Sim sim(L.content, *L.level, course, RunCategory::AnyPercent);
    const tas::ValueFeatures fx(course, sim.world());
    tas::ValueGuide g(course, fx, sim.world());
    // Candidates: by the measure 0, 1, 2…; the network expects candidate 29 first, then 28….
    std::vector<tas::Progress> ps(30);
    std::vector<int> order(ps.size());
    for (size_t i = 0; i < ps.size(); ++i) {
        ps[i].clock = 5.0f;
        ps[i].value = 30.0f - static_cast<float>(i) * 0.5f;
        order[i] = static_cast<int>(i);
    }
    ps[7].value = -1.0f;  // (none: last of the network's order)
    g.order(order, [&](int i) -> const tas::Progress& { return ps[static_cast<size_t>(i)]; });
    std::vector<int> sorted = order;
    std::sort(sorted.begin(), sorted.end());
    std::vector<int> all(ps.size());
    std::iota(all.begin(), all.end(), 0);
    CHECK(sorted == all);
    CHECK(order[0] == 0);   // the measure's best stays first
    CHECK(order[1] == 29);  // then the network's
    CHECK(order[2] == 28);
    CHECK(order[3] == 1);   // one in three by the measure
    // Without a network, no allocation; with one, the same number of moves, half at least to each.
    CHECK(g.allocate(ps.size(), [&](size_t i) -> const tas::Progress& { return ps[i]; }, 14).empty());
    g.setModel(std::make_shared<const tas::Mlp>(tas::Mlp(tas::kFeatureCount, {16}, 1)));
    const std::vector<int> tries = g.allocate(ps.size(), [&](size_t i) -> const tas::Progress& { return ps[i]; }, 14);
    CHECK(tries.size() == ps.size());
    CHECK(std::accumulate(tries.begin(), tries.end(), 0) == static_cast<int>(ps.size()) * 14);
    CHECK(*std::min_element(tries.begin(), tries.end()) >= 7);
    CHECK(tries[29] > tries[0]);
    CHECK(tries[29] == *std::max_element(tries.begin(), tries.end()));
}
