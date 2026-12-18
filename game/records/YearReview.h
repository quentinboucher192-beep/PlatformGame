#pragma once

// « Ton année » (main menu in December and January, Statistiques all year): what the player's own saves say about one
// calendar year. Nothing new is recorded: it reads what the game already keeps with a date — the statistics' days and
// months, their boss attempts and the history of the PB (PlayStats.h), the dated runs of the local leaderboards
// (Records.h), the dates the achievements were unlocked. Display only: never the simulation, the replays nor the
// rankings. Where the saves cannot tell (a level finished more often than its kept runs show), it says less, never more.

#include <array>
#include <map>
#include <string>

#include "game/records/PlayStats.h"

namespace cosmic {

class AchievementBook;
class AchievementCatalog;
class RecordsManager;

/// The year told on `today` (days since 1970-01-01): this one, the previous one in January.
int reviewYear(int today);
/// The main menu offers it from 1 December to 31 January.
bool reviewSeason(int today);

/// What the review reads (each part optional: the tests build only what they need).
struct YearReviewInputs {
    int year = 0;
    int today = 0;  // the days after it are not told
    const PlayStatsData* stats = nullptr;
    const RecordsManager* records = nullptr;
    /// The levels whose records are read, each with its planet of the campaign ("" for the others).
    std::map<std::string, std::string> levels;
    const AchievementCatalog* catalog = nullptr;
    const AchievementBook* book = nullptr;
};

struct YearReview {
    int year = 0;
    int from = 0, to = 0;  // the days told: 1 January .. 31 December, or today
    // Time: the days of the year kept one by one, and its months kept merged (days older than 365).
    StatsCounters total;
    int daysPlayed = 0;    // days with a run that counts (StatsCounters::played), among those kept one by one
    bool byMonth = false;  // some of the year is only known by month: not in daysPlayed, the streak nor the best day
    int streak = 0;        // the most days played in a row
    int bestDay = 0;       // the day played the most (0: none), and its time
    double bestDaySec = 0.0;
    // Levels: their runs finished in the year (the statistics' last full runs, the local leaderboards' dated runs).
    int levelsFinished = 0;
    std::string topLevel;  // finished the most times, and how many
    int topLevelRuns = 0;
    std::string topPlanet;  // its levels finished the most times, and how many
    int topPlanetRuns = 0;
    // Records.
    int pbBeaten = 0;       // personal bests beaten in the year
    int pbLevels = 0;       // on that many levels
    std::string gainLevel;  // the level whose PB fell the most during the year, and by how much (seconds)
    float gain = 0.0f;
    std::array<int, 5> medals{};  // levels by the best medal of their runs of the year (Medal value; [0] unused)
    // Bosses: their attempts of the year.
    int bossesBeaten = 0, bossWins = 0;
    std::string toughBoss;  // the most attempts before its first victory of the year
    int toughTries = 0;     // those attempts, the victory included
    // Achievements unlocked in the year.
    int achievements = 0, stars = 0;
    std::string firstAchievement, hardestAchievement;  // the first unlocked, the one with the most stars
    int firstAchievementDay = 0;
};

YearReview computeYearReview(const YearReviewInputs& in);

}  // namespace cosmic
