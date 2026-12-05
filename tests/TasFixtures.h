#pragma once

// The run of the simulation in force that the TAS tests start from (tests/data), never the run shipped in data/tas:
// that one is shown to the players and computed again by the administrator himself, whatever the tests need.
//
//   tests/data/tas_sim23/sylvanox_01/ANY_PERCENT.json, .cprz — a whole record of the machine, laid out as data/tas
//   holds one: sylvanox_01 ANY% (version 9 of the level), 1:25.417, simulation 23, 0 death, 0 damage, 19 collectibles
//   of 75. Found by cosmic_tas 2.114 itself, under the simulation 22: `cosmic_tas sylvanox_01 ANY_PERCENT --seed-replay
//   tests/data/tas_assembly/sylvanox_01_best_85517.cprz --trajectories --budget 20 --threads 2 --no-memory --out
//   tests/data/tas_sim22` (from the best run of a 20-minute training of 2.114, 1:25.517: 0.1 s gained in section 5).
//   Simulation 23 (the clockwork objects, none in sylvanox_01): the same inputs play to the bit (the replay's positions,
//   events and simulation digests unchanged), so the run was verified again and written as it is by the code with
//   which cosmic_tas keeps a run (tas::recordAndVerify, then writeTasFile), not searched again: the numbers the tests
//   derive from it still hold.
//
// When a later simulation or another version of the level leaves it behind, tasFixture() says so (« à recalculer, non
// testé ») and the tests that need it skip loudly, as for a shipped run of another version, instead of failing
// obscurely. To compute it again: the same command from a run of the new rules (and the numbers the tests derive from
// it, each said where it is checked).

#include <cstdio>
#include <optional>
#include <string>

#include "engine/core/Paths.h"
#include "game/content/ContentDatabase.h"
#include "game/online/LevelFingerprint.h"
#include "game/tas/TasFile.h"

namespace cosmic::test {

/// The record's folder (<root>/<levelId>/<CATEGORY>.json, as data/tas).
inline fs::path tasFixtureRoot() { return fs::path("tests/data/tas_sim23"); }
/// Its replay (sylvanox_01 ANY%).
inline std::string tasFixtureReplay() { return "tests/data/tas_sim23/sylvanox_01/ANY_PERCENT.cprz"; }
/// Its time (ms), what the tests that play it expect.
inline constexpr int64_t kTasFixtureMs = 85417;

/// The record when it is of this version of sylvanox_01 and of this simulation (the rule of tasFor); otherwise said,
/// and nothing.
inline std::optional<TasRecord> tasFixture(const ContentDatabase& content, LevelFingerprints& fingerprints) {
    auto r = tasFor(content, fingerprints, "sylvanox_01", RunCategory::AnyPercent, tasFixtureRoot());
    if (!r)
        std::printf("  AVERTISSEMENT : %s n'est pas de cette version du niveau ou de cette simulation (%d) : à recalculer, non testé\n",
                    tasFixtureReplay().c_str(), kSimulationVersion);
    return r;
}

/// Said by a test whose study of the run finds it no longer reaches the exit (the rules changed since it was computed).
inline void tasFixtureOutdated() {
    std::printf("  AVERTISSEMENT : %s ne va plus jusqu'à la sortie avec les règles de cette simulation (%d) : à recalculer, non testé\n",
                tasFixtureReplay().c_str(), kSimulationVersion);
}

/// tasFixture(), for a test that has no content at hand.
inline bool tasFixturePlays() {
    ContentDatabase content;
    content.reload();
    LevelFingerprints fingerprints;
    return tasFixture(content, fingerprints).has_value();
}

}  // namespace cosmic::test
