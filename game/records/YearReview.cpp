#include "game/records/YearReview.h"

#include <algorithm>
#include <cstdio>
#include <tuple>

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

int previousMonth(int today) {
    int y = 0, m = 0, d = 0;
    civilFromDays(today, y, m, d);
    return monthKey(y, m) - 1;
}

namespace {
/// The first and the last day of a year (`month` 0) or of one of its months.
std::pair<int, int> periodDays(int year, int month) {
    if (month == 0) return {daysFromCivil(year, 1, 1), daysFromCivil(year, 12, 31)};
    return {daysFromCivil(year, month, 1), (month == 12 ? daysFromCivil(year + 1, 1, 1) : daysFromCivil(year, month + 1, 1)) - 1};
}
bool monthIn(int key, int year, int month) { return month == 0 ? key / 12 == year : key == monthKey(year, month); }
}  // namespace

bool periodPlayed(const PlayStatsData& stats, int year, int month) {
    const auto [first, last] = periodDays(year, month);
    for (const StatsDay& d : stats.days)
        if (d.day >= first && d.day <= last && d.c.played()) return true;
    for (const StatsMonth& m : stats.months)
        if (monthIn(m.month, year, month) && m.c.played()) return true;
    return false;
}

int dueMonth(const PlayStatsData& stats, int today, int seen) {
    const int key = previousMonth(today);
    return key != seen && periodPlayed(stats, key / 12, key % 12 + 1) ? key : -1;
}

std::vector<RecapPeriod> recapPeriods(const PlayStatsData& stats, int today) {
    std::vector<RecapPeriod> out;
    const int now = previousMonth(today) + 1;  // the month in progress: not told until it ends
    int lastKey = -1;
    for (auto d = stats.days.rbegin(); d != stats.days.rend(); ++d) {  // newest first
        if (!d->c.played()) continue;
        int y = 0, m = 0, dd = 0;
        civilFromDays(d->day, y, m, dd);
        const int key = monthKey(y, m);
        if (key >= now || key == lastKey) continue;
        lastKey = key;
        out.push_back({y, m});
    }
    std::vector<int> years;
    for (const StatsDay& d : stats.days)
        if (d.c.played()) {
            int y = 0, m = 0, dd = 0;
            civilFromDays(d.day, y, m, dd);
            years.push_back(y);
        }
    for (const StatsMonth& m : stats.months)
        if (m.c.played()) years.push_back(m.month / 12);
    std::sort(years.rbegin(), years.rend());
    years.erase(std::unique(years.begin(), years.end()), years.end());
    for (int y : years) out.push_back({y, 0});
    return out;
}

YearReview computeYearReview(const YearReviewInputs& in) {
    YearReview r;
    r.year = in.year;
    r.month = in.month;
    std::tie(r.from, r.last) = periodDays(in.year, in.month);
    r.to = std::min(r.last, in.today);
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
            if (monthIn(m.month, in.year, in.month)) {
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
