#pragma once

#include <algorithm>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Math.h"

namespace cosmic {

struct RunResult;

/// 2.160: what one finished run gave the companion (the results screen and the companion's screen).
struct CompanionGain {
    int base = 0;        // lumen of the run itself
    int multiplier = 1;  // the day's bonus: x2 on the first level finished of a day, x3 from 7 days in a row
    int total = 0;       // base * multiplier
    int levelBefore = 1, levelAfter = 1;
    bool firstOfDay = false;
    int streak = 0;      // days in a row with a level finished, this one included
    int runOfDay = 0;    // 2.161: the how-manieth level finished today
    bool reduced = false;  // 2.161: half the lumen, past the day's first kFullRunsPerDay levels
};

/// A colour of the companion: unlocked at a level of its own.
struct CompanionColour {
    const char* id;
    const char* name;  // French (i18n)
    int level;
    Color core, glow;
    bool shifting = false;  // its hue turns slowly (« Nébuleuse »)
};

/// 2.160: Nova's cosmic companion (docs/COMPANION.md). Display and progression only: the simulation,
/// the replays and the records never read it. It grows with the lumen of the levels finished (real
/// runs, never a training, a test from the editor or a practice), the first level of each day counting
/// double (triple from 7 days in a row). Saved in saves/companion.json and, 2.161, in the account's
/// copies of the progression (file « companion »).
/// 2.161: levels 1 to 50 (Supernova at 50, some three months of regular play), then « star » levels
/// without end at a fixed cost each; past the day's first 5 levels a run gives half.
class Companion {
public:
    static constexpr int kVersion = 2;
    static constexpr int kSupernovaLevel = 50;
    static constexpr int kStarCost = 2500;      // lumen of each star level past 50
    static constexpr int kFullRunsPerDay = 5;   // then half the lumen
    static constexpr int kMaxXp = 1'000'000'000;
    static constexpr const char* kDefaultName = "Lumi";

    void load();
    bool save() const;
    Json toJson() const;
    void fromJson(const Json& j);

    bool hatched = false;
    std::string name;      // chosen by the player ("" : « Lumi »)
    int xp = 0;            // lumen gathered in all
    std::string colour = "cyan";
    bool shown = true;     // follows Nova in the levels
    int streak = 0;        // days in a row with a level finished (the last one being lastDay)
    int bestStreak = 0;
    int lastDay = 0;       // local day (days since 1970-01-01) of the last level finished, 0: never
    int seenLevel = 1;     // the level last celebrated on its screen
    int pets = 0;          // caresses given (its screen)
    int runsDay = 0, runsToday = 0;  // 2.161: levels finished on the local day runsDay
    std::vector<std::string> keptColours;  // 2.161: unlocked under the rules of 2.160 (kept)
    CompanionGain lastGain;  // the last run's (shown on the companion's screen)

    std::string displayName() const { return name.empty() ? kDefaultName : name; }
    int level() const { return levelOf(xp); }
    /// 2.161: the star levels past Supernova (level 51: 1 star).
    int stars() const { return std::max(0, level() - kSupernovaLevel); }
    bool colourUnlocked(const CompanionColour& c) const;
    /// 0: the egg (not hatched), then 1 « Étincelle », 2 « Lueur », 3 « Feu follet », 4 « Astre », 5 « Supernova ».
    int stage() const { return hatched ? stageOf(level()) : 0; }
    const CompanionColour& colourInfo() const;

    static int levelOf(int xp);
    /// Lumen needed in all to reach `level` (1: 0).
    static int xpForLevel(int level);
    static int stageOf(int level);
    /// The level at which `stage` begins.
    static int stageLevel(int stage);
    static const char* stageName(int stage);  // French (i18n)
    static const std::vector<CompanionColour>& colours();
    /// The local day of `unixTime` (days since 1970-01-01 in the computer's time zone).
    static int localDay(long long unixTime);

    /// The lumen of a finished run before the day's bonus: the level, a first completion, the shards,
    /// relics and secrets found, the bosses beaten, the medal.
    static int runLumen(const RunResult& run, bool firstClear, int bossesBeaten);
    /// Counts a finished run played on `today` (localDay); nothing for a training run or a run not finished.
    CompanionGain noteRun(const RunResult& run, bool firstClear, int bossesBeaten, int today);
    /// 2.161: the companion of two copies of the progression (this computer's and the account's): the
    /// most lumen, the latest streak, the best of each count; the look chosen here stays.
    static Json merge(const Json& mine, const Json& theirs);
    /// 2.161: a save of 2.160 (levels 1 to 30): the colours it had unlocked are kept.
    static Json migrateFromV1(const Json& v1);
};

}  // namespace cosmic
