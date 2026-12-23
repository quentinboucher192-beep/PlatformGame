#pragma once

#include <algorithm>
#include <cstdint>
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
    int event = 1;       // 2.165: an event of Cosmic Online (« Pluie d'étoiles » : x2), on top of the day's bonus
    std::string eventTitle;  // its title as shown (the results screen), "" without one
    int total = 0;       // base * multiplier * event
    int levelBefore = 1, levelAfter = 1;
    bool firstOfDay = false;
    int streak = 0;      // days in a row with a level finished, this one included
    int runOfDay = 0;    // 2.161: the how-manieth level finished today
    bool reduced = false;  // 2.161: half the lumen, past the day's first kFullRunsPerDay levels
    std::string newEgg;    // 2.162: the kind of companion this run unlocked (its planet finished), else ""
};

/// A colour of the companion: unlocked at a level of its own.
struct CompanionColour {
    const char* id;
    const char* name;  // French (i18n)
    int level;
    Color core, glow;
    bool shifting = false;  // its hue turns slowly (« Nébuleuse »)
};

/// 2.163: what another player's game shows of a companion in coop (indices, so it crosses the network in five bytes);
/// species kNone: none (not hatched, or hidden).
struct CompanionLook {
    static constexpr uint8_t kNone = 255;
    uint8_t species = kNone;  // Companion::allSpecies() index
    uint8_t stage = 1;        // 1 « Étincelle » .. 5 « Supernova »
    uint8_t colour = 0;       // Companion::paletteOf(species) index
    uint16_t stars = 0;       // past Supernova (at most kMaxLookStars)
    static constexpr uint16_t kMaxLookStars = 9999;
    bool shown() const { return species != kNone; }
    bool operator==(const CompanionLook&) const = default;
};

/// 2.162: a kind of companion: Lumi (from the start), then one per planet, unlocked by finishing every level of it;
/// 2.168: the mirage, won at an « Œuf mystère » event of Cosmic Online.
struct CompanionSpecies {
    const char* id;
    const char* defaultName;  // a name, never translated
    const char* kind;         // French (i18n): « Esprit-feuille »…
    const char* planet;       // "" : Lumi (and an event's)
    Color core, glow;         // its own colour (the first of the palette)
    const char* story;        // French (i18n): where its egg comes from
    bool event = false;       // 2.168: won at an event only (the rewards Cosmic Online granted: Companion::eventEggs)
};

class Progression;
class ContentDatabase;
struct WonRewards;

/// 2.160: Nova's cosmic companion (docs/COMPANION.md). Display and progression only: the simulation,
/// the replays and the records never read it — but in the Outremonde, where it takes a role
/// (docs/OUTREMONDE.md, étape 5). It grows with the lumen of the levels finished (real
/// runs, never a training, a test from the editor or a practice), the first level of each day counting
/// double (triple from 7 days in a row). Saved in saves/companion.json and, 2.161, in the account's
/// copies of the progression (file « companion »).
/// 2.161: levels 1 to 50 (Supernova at 50, some three months of regular play), then « star » levels
/// without end at a fixed cost each; past the day's first 5 levels a run gives half.
class Companion {
public:
    static constexpr int kVersion = 3;  // 2.162: several companions (species, stable)
    static constexpr int kSupernovaLevel = 50;
    static constexpr int kStarCost = 2500;      // lumen of each star level past 50
    static constexpr int kFullRunsPerDay = 5;   // then half the lumen
    static constexpr int kMaxXp = 1'000'000'000;

    void load();
    bool save() const;
    Json toJson() const;
    void fromJson(const Json& j);

    // 2.162: the companion that follows Nova (CompanionSpecies::id); the fields down to lastGain are its own,
    // the others' wait in `stable` (species id → those fields), the day's counts and the streak are shared.
    std::string species = "lumi";
    Json stable = Json::object();
    bool hatched = false;
    std::string name;      // chosen by the player ("" : its species' name)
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
    /// 2.168: the event companions this account won, as the server's rewards say (setEventEggs): never saved with the
    /// companion nor read from it or from the account's copies, so neither file unlocks one by itself.
    std::vector<std::string> eventEggs;

    std::string displayName() const { return name.empty() ? speciesInfo().defaultName : name; }
    const CompanionSpecies& speciesInfo() const { return speciesOf(species); }
    /// 2.162: the colours of the active companion, its own first (« Cyan » for Lumi, « Naturel » for the others).
    std::vector<CompanionColour> palette() const { return paletteOf(species); }
    /// 2.163: the colours of the companion `id` (its own first).
    static std::vector<CompanionColour> paletteOf(const std::string& id);
    /// 2.163: what the others see of it in coop (none: not hatched, or hidden).
    CompanionLook look() const;
    /// 2.162: makes `id` the companion that follows Nova; the one before keeps its level, name and colour.
    void choose(const std::string& id);
    /// 2.166: `id` follows Nova in the levels and alone gains the lumen ("" : none follows her, the active one kept).
    /// True when something changed.
    bool takeAlong(const std::string& id) {
        const std::string was = species;
        const bool wasShown = shown;
        if (!id.empty()) choose(id);
        shown = !id.empty();
        return species != was || shown != wasShown;
    }
    /// 2.162: the level reached by `id` (the active one's, or the one kept for it; 0: never met).
    int levelOfSpecies(const std::string& id) const;
    bool hatchedOf(const std::string& id) const;
    int level() const { return levelOf(xp); }
    /// 2.161: the star levels past Supernova (level 51: 1 star).
    int stars() const { return std::max(0, level() - kSupernovaLevel); }
    bool colourUnlocked(const CompanionColour& c) const;
    /// 0: the egg (not hatched), then 1 « Étincelle », 2 « Lueur », 3 « Feu follet », 4 « Astre », 5 « Supernova ».
    int stage() const { return hatched ? stageOf(level()) : 0; }
    CompanionColour colourInfo() const;

    static int levelOf(int xp);
    /// Lumen needed in all to reach `level` (1: 0).
    static int xpForLevel(int level);
    static int stageOf(int level);
    /// The level at which `stage` begins.
    static int stageLevel(int stage);
    static const char* stageName(int stage);  // French (i18n)
    static const std::vector<CompanionColour>& colours();
    static const std::vector<CompanionSpecies>& allSpecies();
    static const CompanionSpecies& speciesOf(const std::string& id);  // unknown: Lumi
    /// 2.162: Lumi always; another once every level of its planet is finished; 2.168: an event's once won (eventEggs).
    bool speciesUnlocked(const CompanionSpecies& s, const Progression& p, const ContentDatabase& content) const;
    /// 2.162: the companions unlocked and never chosen yet (an egg waits for them on the companion's screen).
    int newEggs(const Progression& p, const ContentDatabase& content) const;
    /// 2.168: the event companions of `won` (GET /players/me/rewards, kind "companion"; every one with `all`: the
    /// admin's preview). One that follows Nova without being won gives its place to Lumi (its progress kept): true then.
    bool setEventEggs(const WonRewards& won, bool all = false);
    /// The local day of `unixTime` (days since 1970-01-01 in the computer's time zone).
    static int localDay(long long unixTime);

    /// The lumen of a finished run before the day's bonus: the level, a first completion, the shards,
    /// relics and secrets found, the bosses beaten, the medal.
    static int runLumen(const RunResult& run, bool firstClear, int bossesBeaten);
    /// Counts a finished run played on `today` (localDay); nothing for a training run or a run not finished.
    /// `eventMultiplier` (2.165): the lumen multiplier of the running event (1..3), `eventTitle` its title.
    CompanionGain noteRun(const RunResult& run, bool firstClear, int bossesBeaten, int today, int eventMultiplier = 1,
                          const std::string& eventTitle = {});
    /// 2.161: the companion of two copies of the progression (this computer's and the account's): the
    /// most lumen, the latest streak, the best of each count; the look chosen here stays.
    static Json merge(const Json& mine, const Json& theirs);
    /// 2.161: a save of 2.160 (levels 1 to 30): the colours it had unlocked are kept.
    static Json migrateFromV1(const Json& v1);

private:
    Json ownJson() const;          // the active companion's own fields
    void loadOwn(const Json& j);   // and back (missing: a new egg)
};

}  // namespace cosmic
