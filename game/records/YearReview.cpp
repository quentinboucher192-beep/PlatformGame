#include "game/records/YearReview.h"

#include <algorithm>
#include <cstdio>

#include "game/achievements/Achievements.h"
#include "game/records/Records.h"

namespace cosmic {

namespace {

/// The day of a « 2026-11-14 21:39 » date (0 when it is not one).
int dayOfDate(const std::string& s) {
    int y = 0, m = 0, d = 0;
    if (std::sscanf(s.c_str(), "%4d-%2d-%2d", &y, &m, &d) != 3 || y < 1970 || m < 1 || m > 12 || d < 1 || d > 31) return 0;
    return daysFromCivil(y, m, d);
}

}  // namespace

int reviewYear(int today) {
    int y = 0, m = 0, d = 0;
    civilFromDays(today, y, m, d);
    return m == 1 ? y - 1 : y;
}

bool reviewSeason(int today) {
    int y = 0, m = 0, d = 0;
    civilFromDays(today, y, m, d);
    return m == 12 || m == 1;
}

YearReview computeYearReview(const YearReviewInputs& in) {
    YearReview r;
    r.year = in.year;
    r.from = daysFromCivil(in.year, 1, 1);
    r.to = std::min(daysFromCivil(in.year, 12, 31), in.today);
    auto inYear = [&r](int day) { return day >= r.from && day <= r.to; };
    std::map<std::string, int> finished;  // level → its runs finished in the year
    std::map<std::string, int> beaten;    // level → its PB beaten in the year
    if (in.stats) {
        const PlayStatsData& s = *in.stats;
        int run = 0, last = 0;
        for (const StatsDay& d : s.days) {  // in order
            if (!inYear(d.day)) continue;
            r.total.add(d.c);
            if (!d.c.played()) continue;
            ++r.daysPlayed;
            run = d.day == last + 1 ? run + 1 : 1;
            last = d.day;
            r.streak = std::max(r.streak, run);
            if (d.c.playSec > r.bestDaySec) r.bestDay = d.day, r.bestDaySec = d.c.playSec;
        }
        for (const StatsMonth& m : s.months)
            if (m.month / 12 == in.year) {
                r.total.add(m.c);
                r.byMonth = r.byMonth || m.c.played();
            }
        for (const auto& [id, b] : s.bosses) {
            int tries = 0, wins = 0, firstWin = 0;
            for (const BossAttemptRec& a : b.recent) {  // oldest first
                if (!inYear(a.day)) continue;
                ++tries;
                if (a.won && wins++ == 0) firstWin = tries;
            }
            if (wins == 0) continue;
            ++r.bossesBeaten;
            r.bossWins += wins;
            if (firstWin > r.toughTries) r.toughBoss = id, r.toughTries = firstWin;
        }
        for (const auto& [id, l] : s.runs) {
            for (const FinishRec& f : l.finishes) finished[id] += inYear(f.day) ? 1 : 0;
            // Each better PB of the year in its history; the gain from the PB before the first to the last.
            float prev = -1.0f, before = -1.0f, after = -1.0f;
            for (const SobPoint& p : l.history) {
                if (p.pb < 0.0f) continue;
                if (prev >= 0.0f && p.pb < prev && inYear(p.day)) {
                    if (beaten[id]++ == 0) before = prev;
                    after = p.pb;
                }
                prev = p.pb;
            }
            if (before > after && before - after > r.gain) r.gainLevel = id, r.gain = before - after;
        }
    }
    if (in.records)
        for (const auto& [id, planet] : in.levels) {
            const LevelRecord* rec = in.records->get(id);
            if (!rec) continue;
            int runs = 0, medal = 0;
            for (const RunResult& run : rec->leaderboard)
                if (inYear(dayOfDate(run.date))) {
                    ++runs;
                    medal = std::max(medal, std::clamp(static_cast<int>(run.medal), 0, 4));
                }
            // A run may be in both lists: the larger count, never their sum.
            finished[id] = std::max(finished[id], runs);
            if (medal > 0) ++r.medals[static_cast<size_t>(medal)];
            // Without a history: the best time set this year and better than the first completion was beaten at least once.
            if (beaten[id] == 0 && rec->bestTime > 0.0f && rec->bestTime < rec->firstCompletionTime && inYear(dayOfDate(rec->bestTimeDate)))
                beaten[id] = 1;
        }
    std::map<std::string, int> planets;
    for (const auto& [id, n] : finished) {
        if (n <= 0) continue;
        ++r.levelsFinished;
        if (n > r.topLevelRuns) r.topLevel = id, r.topLevelRuns = n;
        if (auto p = in.levels.find(id); p != in.levels.end() && !p->second.empty()) planets[p->second] += n;
    }
    for (const auto& [id, n] : planets)
        if (n > r.topPlanetRuns) r.topPlanet = id, r.topPlanetRuns = n;
    for (const auto& [id, n] : beaten)
        if (n > 0) r.pbBeaten += n, ++r.pbLevels;
    if (in.catalog && in.book) {
        std::string first;  // its date: the earliest
        int most = 0;
        for (const AchievementDef& a : in.catalog->achievements()) {
            const std::string date = in.book->unlockDate(a.id);
            const int day = dayOfDate(date);
            if (!inYear(day)) continue;
            ++r.achievements;
            r.stars += a.stars;
            if (first.empty() || date < first) first = date, r.firstAchievement = a.id, r.firstAchievementDay = day;
            if (a.stars > most) most = a.stars, r.hardestAchievement = a.id;
        }
    }
    return r;
}

}  // namespace cosmic
