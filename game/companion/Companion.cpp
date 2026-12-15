#include "game/companion/Companion.h"

#include <algorithm>
#include <ctime>

#include "engine/core/Paths.h"
#include "game/levels/LevelData.h"
#include "game/records/Records.h"
#include "saves/SaveFile.h"

namespace cosmic {

namespace {
/// 2.161: the colours a companion of 2.160 had unlocked (its levels 1 to 30, quicker) stay unlocked;
/// its level is counted again with the slower rules.
Json migrateV1Impl(const Json& d) {
    Json out = d.is_object() ? d : Json::object();
    const int xp = std::max(0, jget<int>(out, "xp", 0));
    int old = 1;
    while (old < 30 && xp >= 60 * old + 12 * old * (old - 1)) ++old;
    static const std::pair<const char*, int> at[] = {{"ambre", 3}, {"violet", 6}, {"rose", 9}, {"emeraude", 13},
                                                     {"solaire", 17}, {"givre", 21}, {"nebuleuse", 25}, {"supernova", 30}};
    Json kept = Json::array();
    for (const auto& [id, lv] : at)
        if (old >= lv) kept.push_back(id);
    out["keptColours"] = kept;
    return out;
}
SaveFile companionFile() { return SaveFile("companion", Companion::kVersion, {Companion::migrateFromV1}); }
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
        {"ambre", "Ambre", 4, {255, 206, 120, 255}, {255, 160, 60, 255}},
        {"violet", "Violet", 8, {206, 150, 255, 255}, {176, 76, 255, 255}},
        {"rose", "Rose", 13, {255, 164, 206, 255}, {255, 90, 160, 255}},
        {"emeraude", "Émeraude", 18, {150, 255, 180, 255}, {60, 220, 120, 255}},
        {"solaire", "Solaire", 25, {255, 244, 150, 255}, {255, 200, 40, 255}},
        {"givre", "Givre", 32, {226, 246, 255, 255}, {150, 200, 255, 255}},
        {"nebuleuse", "Nébuleuse", 40, {255, 255, 255, 255}, {200, 120, 255, 255}, true},
        {"supernova", "Supernova", 50, {255, 250, 235, 255}, {255, 214, 120, 255}},
    };
    return list;
}

bool Companion::colourUnlocked(const CompanionColour& c) const {
    return level() >= c.level || std::find(keptColours.begin(), keptColours.end(), c.id) != keptColours.end();
}

const CompanionColour& Companion::colourInfo() const {
    for (const auto& c : colours())
        if (colour == c.id && colourUnlocked(c)) return c;
    return colours().front();
}

int Companion::xpForLevel(int level) {
    level = std::clamp(level, 1, kSupernovaLevel + kMaxXp / kStarCost);
    if (level > kSupernovaLevel) return xpForLevel(kSupernovaLevel) + kStarCost * (level - kSupernovaLevel);
    const int n = level - 1;
    return 120 * n + 30 * n * (n - 1);
}

int Companion::levelOf(int xp) {
    const int top = xpForLevel(kSupernovaLevel);
    if (xp >= top) return kSupernovaLevel + (std::min(xp, kMaxXp) - top) / kStarCost;
    int l = 1;
    while (xp >= xpForLevel(l + 1)) ++l;
    return l;
}

int Companion::stageOf(int level) {
    if (level >= 50) return 5;
    if (level >= 32) return 4;
    if (level >= 18) return 3;
    if (level >= 8) return 2;
    return 1;
}

int Companion::stageLevel(int stage) {
    static const int at[] = {0, 1, 8, 18, 32, 50};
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
    if (runsDay != today) runsDay = today, runsToday = 0;
    g.runOfDay = ++runsToday;
    g.reduced = runsToday > kFullRunsPerDay;
    if (g.reduced) g.base = (g.base + 1) / 2;
    g.streak = streak;
    g.total = g.base * g.multiplier;
    xp = static_cast<int>(std::min<long long>(static_cast<long long>(xp) + g.total, kMaxXp));
    g.levelAfter = level();
    lastGain = g;
    return g;
}

Json Companion::toJson() const {
    return {{"hatched", hatched}, {"name", name},           {"xp", xp},         {"colour", colour},       {"shown", shown},
            {"streak", streak},   {"bestStreak", bestStreak}, {"lastDay", lastDay}, {"seenLevel", seenLevel}, {"pets", pets},
            {"runsDay", runsDay}, {"runsToday", runsToday},   {"keptColours", keptColours},
            {"lastGain", {{"base", lastGain.base}, {"multiplier", lastGain.multiplier}, {"total", lastGain.total},
                          {"levelBefore", lastGain.levelBefore}, {"levelAfter", lastGain.levelAfter},
                          {"firstOfDay", lastGain.firstOfDay}, {"streak", lastGain.streak},
                          {"runOfDay", lastGain.runOfDay}, {"reduced", lastGain.reduced}}}};
}

void Companion::fromJson(const Json& j) {
    hatched = jget<bool>(j, "hatched", false);
    name = jstr(j, "name").substr(0, 64);
    xp = std::clamp(jget<int>(j, "xp", 0), 0, kMaxXp);
    colour = jstr(j, "colour", "cyan");
    shown = jget<bool>(j, "shown", true);
    streak = std::max(0, jget<int>(j, "streak", 0));
    bestStreak = std::max(streak, jget<int>(j, "bestStreak", 0));
    lastDay = std::max(0, jget<int>(j, "lastDay", 0));
    seenLevel = std::clamp(jget<int>(j, "seenLevel", 1), 1, level());  // 2.161: never above the level
    pets = std::max(0, jget<int>(j, "pets", 0));
    runsDay = std::max(0, jget<int>(j, "runsDay", 0));
    runsToday = std::max(0, jget<int>(j, "runsToday", 0));
    keptColours.clear();
    if (j.contains("keptColours") && j["keptColours"].is_array())
        for (const Json& c : j["keptColours"])
            if (c.is_string()) {
                const std::string id = c.get<std::string>();
                const bool known = std::any_of(colours().begin(), colours().end(), [&](const CompanionColour& k) { return id == k.id; });
                if (known && std::find(keptColours.begin(), keptColours.end(), id) == keptColours.end()) keptColours.push_back(id);
            }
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
        lastGain.runOfDay = jget<int>(g, "runOfDay", 0);
        lastGain.reduced = jget<bool>(g, "reduced", false);
    }
}

Json Companion::migrateFromV1(const Json& v1) { return migrateV1Impl(v1); }

Json Companion::merge(const Json& mine, const Json& theirs) {
    if (!theirs.is_object() || theirs.empty()) return mine.is_object() ? mine : Json::object();
    if (!mine.is_object() || mine.empty()) return theirs;
    Companion a, b;
    a.fromJson(mine);
    b.fromJson(theirs);
    Companion out = a;  // the look, the name and the choices of this computer
    out.hatched = a.hatched || b.hatched;
    out.xp = std::max(a.xp, b.xp);
    if (out.name.empty()) out.name = b.name;
    const Companion& later = b.lastDay > a.lastDay ? b : a;  // the streak of the last day played
    out.lastDay = later.lastDay;
    out.streak = later.streak;
    out.bestStreak = std::max({a.bestStreak, b.bestStreak, out.streak});
    if (b.runsDay > a.runsDay) out.runsDay = b.runsDay, out.runsToday = b.runsToday;
    else if (b.runsDay == a.runsDay) out.runsToday = std::max(a.runsToday, b.runsToday);
    out.pets = std::max(a.pets, b.pets);
    for (const auto& c : b.keptColours)
        if (std::find(out.keptColours.begin(), out.keptColours.end(), c) == out.keptColours.end()) out.keptColours.push_back(c);
    out.seenLevel = std::min(out.seenLevel, out.level());
    return out.toJson();
}

void Companion::load() {
    if (auto d = companionFile().load(companionPath())) fromJson(*d);
}

bool Companion::save() const { return companionFile().save(companionPath(), toJson()); }

}  // namespace cosmic
