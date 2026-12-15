#include "game/companion/Companion.h"

#include <algorithm>
#include <ctime>

#include "engine/core/Paths.h"
#include "game/levels/LevelData.h"
#include "game/records/Records.h"
#include "saves/SaveFile.h"

namespace cosmic {

namespace {
SaveFile companionFile() { return SaveFile("companion", Companion::kVersion); }
fs::path companionPath() { return Paths::savesDir() / "companion.json"; }

/// Days since 1970-01-01 of a civil date (H. Hinnant's days_from_civil).
int daysFromCivil(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<int>(doe) - 719468;
}
}  // namespace

const std::vector<CompanionColour>& Companion::colours() {
    static const std::vector<CompanionColour> list = {
        {"cyan", "Cyan", 1, {120, 240, 255, 255}, {57, 240, 216, 255}},
        {"ambre", "Ambre", 3, {255, 206, 120, 255}, {255, 160, 60, 255}},
        {"violet", "Violet", 6, {206, 150, 255, 255}, {176, 76, 255, 255}},
        {"rose", "Rose", 9, {255, 164, 206, 255}, {255, 90, 160, 255}},
        {"emeraude", "Émeraude", 13, {150, 255, 180, 255}, {60, 220, 120, 255}},
        {"solaire", "Solaire", 17, {255, 244, 150, 255}, {255, 200, 40, 255}},
        {"givre", "Givre", 21, {226, 246, 255, 255}, {150, 200, 255, 255}},
        {"nebuleuse", "Nébuleuse", 25, {255, 255, 255, 255}, {200, 120, 255, 255}, true},
        {"supernova", "Supernova", 30, {255, 250, 235, 255}, {255, 214, 120, 255}},
    };
    return list;
}

const CompanionColour& Companion::colourInfo() const {
    for (const auto& c : colours())
        if (colour == c.id && level() >= c.level) return c;
    return colours().front();
}

int Companion::xpForLevel(int level) {
    level = std::clamp(level, 1, kMaxLevel);
    const int n = level - 1;
    return 60 * n + 12 * n * (n - 1);
}

int Companion::levelOf(int xp) {
    int l = 1;
    while (l < kMaxLevel && xp >= xpForLevel(l + 1)) ++l;
    return l;
}

int Companion::stageOf(int level) {
    if (level >= 30) return 5;
    if (level >= 20) return 4;
    if (level >= 12) return 3;
    if (level >= 5) return 2;
    return 1;
}

int Companion::stageLevel(int stage) {
    static const int at[] = {0, 1, 5, 12, 20, 30};
    return at[std::clamp(stage, 0, 5)];
}

const char* Companion::stageName(int stage) {
    static const char* names[] = {"Œuf stellaire", "Étincelle", "Lueur", "Feu follet", "Astre", "Supernova"};
    return names[std::clamp(stage, 0, 5)];
}

int Companion::localDay(long long unixTime) {
    const std::time_t t = static_cast<std::time_t>(unixTime);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    return daysFromCivil(tm.tm_year + 1900, static_cast<unsigned>(tm.tm_mon + 1), static_cast<unsigned>(tm.tm_mday));
}

int Companion::runLumen(const RunResult& run, bool firstClear, int bossesBeaten) {
    if (run.training || !run.completed) return 0;
    int l = 30;                                        // the level finished
    if (firstClear) l += 60;                           // for the first time
    l += std::min(60, std::max(0, run.collectibles));  // the shards (at most 60)
    l += 15 * std::clamp(run.relics, 0, 10);
    l += 20 * std::clamp(run.secrets, 0, 10);
    l += 40 * std::clamp(bossesBeaten, 0, 10);
    static const int medal[] = {0, 10, 20, 35, 50};
    l += medal[std::clamp(static_cast<int>(run.medal), 0, 4)];
    return l;
}

CompanionGain Companion::noteRun(const RunResult& run, bool firstClear, int bossesBeaten, int today) {
    CompanionGain g;
    g.levelBefore = g.levelAfter = level();
    g.base = runLumen(run, firstClear, bossesBeaten);
    if (g.base <= 0) return g;
    if (lastDay != today) {  // the first level finished today: the day's bonus, the streak goes on or starts again
        streak = lastDay > 0 && lastDay == today - 1 ? streak + 1 : 1;
        bestStreak = std::max(bestStreak, streak);
        lastDay = today;
        g.firstOfDay = true;
        g.multiplier = streak >= 7 ? 3 : 2;
    }
    g.streak = streak;
    g.total = g.base * g.multiplier;
    xp = std::min(xp + g.total, xpForLevel(kMaxLevel) * 4);
    g.levelAfter = level();
    lastGain = g;
    return g;
}

Json Companion::toJson() const {
    return {{"hatched", hatched}, {"name", name},           {"xp", xp},         {"colour", colour},       {"shown", shown},
            {"streak", streak},   {"bestStreak", bestStreak}, {"lastDay", lastDay}, {"seenLevel", seenLevel}, {"pets", pets},
            {"lastGain", {{"base", lastGain.base}, {"multiplier", lastGain.multiplier}, {"total", lastGain.total},
                          {"levelBefore", lastGain.levelBefore}, {"levelAfter", lastGain.levelAfter},
                          {"firstOfDay", lastGain.firstOfDay}, {"streak", lastGain.streak}}}};
}

void Companion::fromJson(const Json& j) {
    hatched = jget<bool>(j, "hatched", false);
    name = jstr(j, "name").substr(0, 64);
    xp = std::max(0, jget<int>(j, "xp", 0));
    colour = jstr(j, "colour", "cyan");
    shown = jget<bool>(j, "shown", true);
    streak = std::max(0, jget<int>(j, "streak", 0));
    bestStreak = std::max(streak, jget<int>(j, "bestStreak", 0));
    lastDay = std::max(0, jget<int>(j, "lastDay", 0));
    seenLevel = std::clamp(jget<int>(j, "seenLevel", 1), 1, kMaxLevel);
    pets = std::max(0, jget<int>(j, "pets", 0));
    lastGain = {};
    if (j.contains("lastGain") && j["lastGain"].is_object()) {
        const Json& g = j["lastGain"];
        lastGain.base = jget<int>(g, "base", 0);
        lastGain.multiplier = jget<int>(g, "multiplier", 1);
        lastGain.total = jget<int>(g, "total", 0);
        lastGain.levelBefore = jget<int>(g, "levelBefore", 1);
        lastGain.levelAfter = jget<int>(g, "levelAfter", 1);
        lastGain.firstOfDay = jget<bool>(g, "firstOfDay", false);
        lastGain.streak = jget<int>(g, "streak", 0);
    }
}

void Companion::load() {
    if (auto d = companionFile().load(companionPath())) fromJson(*d);
}

bool Companion::save() const { return companionFile().save(companionPath(), toJson()); }

}  // namespace cosmic
