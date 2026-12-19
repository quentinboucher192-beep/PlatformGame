#include "game/progression/Progression.h"

#include <algorithm>
#include <cstdio>

#include "engine/core/Paths.h"
#include "game/content/ContentDatabase.h"
#include "game/records/Records.h"
#include "saves/SaveFile.h"

namespace cosmic {

namespace {
SaveFile progressFile() { return SaveFile("progress", Progression::kVersion); }
fs::path progressPath() { return Paths::savesDir() / "progress.json"; }
}  // namespace

std::string playTimeText(double seconds) {
    long long minutes = seconds > 0.0 ? static_cast<long long>(seconds / 60.0) : 0;
    if (minutes < 60) return std::to_string(minutes) + " min";
    char buf[48];
    std::snprintf(buf, sizeof buf, "%lld h %02lld min", minutes / 60, minutes % 60);
    return buf;
}

Json Progression::toJson() const {
    return {{"completedLevels", std::vector<std::string>(completed_.begin(), completed_.end())},
            {"lastPlanet", lastPlanet},
            {"lastLevel", lastLevel},
            {"coopLevel", coopLevel},
            {"playTimeSeconds", playTimeSeconds},
            {"levelPlayTime", levelPlayTime_},
            {"introSeen", introSeen},
            {"tutorial", tutorial},
            {"asterionFilmSeen", asterionFilmSeen},
            {"asterionAftermath", asterionFallUnlocked},  // its key of 2.81 (the victory film unlocked)
            {"asterionIntroEvents", asterionIntroEvents},
            {"eventIntros", eventIntros},
            {"horlogerFilms", horlogerFilms},
            {"entryFilms", entryFilms},
            {"recapMonth", recapMonth}};
}

void Progression::addPlayTime(const std::string& levelId, double seconds) {
    if (!(seconds > 0.0)) return;
    playTimeSeconds += seconds;
    if (!levelId.empty()) levelPlayTime_[levelId] += seconds;
}

void Progression::fromJson(const Json& j) {
    completed_.clear();
    for (const auto& id : jget<std::vector<std::string>>(j, "completedLevels", {})) completed_.insert(id);
    lastPlanet = jstr(j, "lastPlanet", "sylvanox");
    lastLevel = jstr(j, "lastLevel");
    coopLevel = jstr(j, "coopLevel").substr(0, 128);  // 2.145
    playTimeSeconds = jget<double>(j, "playTimeSeconds", 0.0);
    levelPlayTime_.clear();
    if (j.contains("levelPlayTime") && j["levelPlayTime"].is_object())
        for (auto it = j["levelPlayTime"].begin(); it != j["levelPlayTime"].end(); ++it)
            if (it.value().is_number() && it.value().get<double>() > 0.0) levelPlayTime_[it.key()] = it.value().get<double>();
    introSeen = jget<bool>(j, "introSeen", false);
    // 2.62.2: seen / not seen only. A progression written before the tutorial existed (no key), or
    // marked "before" by 2.61.x, has not seen it: it is offered once, like to a new player.
    tutorial = jstr(j, "tutorial", "");
    if (tutorial == "before") tutorial.clear();
    asterionFilmSeen = jget<bool>(j, "asterionFilmSeen", false);  // 2.68
    asterionFallUnlocked = jget<bool>(j, "asterionAftermath", false);  // 2.81 (its key kept)
    eventIntros.clear();  // 2.170: the events whose introduction was shown
    for (const auto& id : jget<std::vector<std::string>>(j, "eventIntros", {}))
        if (!id.empty() && id.size() <= 64 && eventIntros.size() < kIntroEventsKept) eventIntros.push_back(id);
    // §43: the events whose arena showed its film.
    asterionIntroEvents.clear();
    for (const auto& id : jget<std::vector<std::string>>(j, "asterionIntroEvents", {}))
        if (!id.empty() && id.size() <= 64 && asterionIntroEvents.size() < kIntroEventsKept) asterionIntroEvents.push_back(id);
    horlogerFilms = jget<int>(j, "horlogerFilms", 0) & 15;  // 2.134: the films of raid 2's end seen
    entryFilms = jget<int>(j, "entryFilms", 0) & kEntryFilmsMask;  // titan 20 / Horloger 4: the gigaboss's entry films seen
    recapMonth = std::max(0, jget<int>(j, "recapMonth", 0));  // 2.169: the last month's recap opened
}

std::string Progression::furthestTutorial(const std::string& a, const std::string& b) {
    auto rank = [](const std::string& s) { return s == "finished" ? 4 : s == "skipped" ? 3 : s == "started" ? 2 : 0; };
    return rank(b) > rank(a) ? b : a;
}

void Progression::load() {
    if (auto d = progressFile().load(progressPath())) fromJson(*d);
}

bool Progression::save() const { return progressFile().save(progressPath(), toJson()); }

bool Progression::noteRun(const RunResult& run) {
    if (run.training || !run.completed || run.levelId.empty()) return false;
    return completed_.insert(run.levelId).second;
}

bool Progression::planetCompleted(const PlanetData& p, const ContentDatabase& content) const {
    auto levels = content.levelsForPlanet(p.id);
    bool any = false;
    for (const auto* l : levels) {
        if (l->source != ContentSource::Builtin) continue;
        any = true;
        if (!levelCompleted(l->id)) return false;
    }
    return any;
}

bool Progression::planetUnlocked(const PlanetData& p, const ContentDatabase& content) const {
    if (content.levelsForPlanet(p.id).empty()) return false;  // nothing to play there (teasers)
    if (unlockAll) return true;
    // 2.172: a world where a level was already finished stays open (saves made before its stars were asked).
    for (const LevelEntry* l : content.levelsForPlanet(p.id))
        if (l->source == ContentSource::Builtin && levelCompleted(l->id)) return true;
    return ruleMet(p, content) && (p.stars <= 0 || campaignStars(content) >= p.stars);
}

int Progression::campaignStars(const ContentDatabase& content) const {
    if (!records) return 0;
    int stars = 0;
    for (const PlanetData* p : content.planets())
        for (const LevelEntry* l : content.levelsForPlanet(p->id))
            if (const LevelRecord* r = l->source == ContentSource::Builtin ? records->get(l->id) : nullptr) stars += static_cast<int>(r->bestMedal);
    return stars;
}

int Progression::campaignRelics(const ContentDatabase& content, int* total) const {
    int found = 0, all = 0;
    for (const PlanetData* p : content.planets())
        for (const LevelEntry* l : content.levelsForPlanet(p->id)) {
            if (l->source != ContentSource::Builtin) continue;
            all += static_cast<int>(l->relics.size());
            if (const LevelRecord* r = records ? records->get(l->id) : nullptr)
                for (const auto& id : l->relics) found += std::binary_search(r->relicsFound.begin(), r->relicsFound.end(), id) ? 1 : 0;
        }
    if (total) *total = all;
    return found;
}

bool Progression::ruleMet(const PlanetData& p, const ContentDatabase& content) const {
    const std::string& rule = p.unlock;
    if (rule == "always" || rule.empty()) return true;
    if (rule == "never") return false;
    if (rule.rfind("planets:", 0) == 0) {  // every planet of the list completed
        size_t start = 8;
        while (start <= rule.size()) {
            size_t end = rule.find(',', start);
            std::string id = rule.substr(start, end == std::string::npos ? std::string::npos : end - start);
            if (!id.empty()) {
                const PlanetData* other = content.planet(id);
                if (!other || !planetCompleted(*other, content)) return false;
            }
            if (end == std::string::npos) break;
            start = end + 1;
        }
        return true;
    }
    if (rule.rfind("planet:", 0) == 0) {
        const PlanetData* other = content.planet(rule.substr(7));
        return other && planetCompleted(*other, content);
    }
    if (rule.rfind("level:", 0) == 0) return levelCompleted(rule.substr(6));
    return true;
}

bool Progression::levelUnlocked(const LevelEntry& level, const ContentDatabase& content) const {
    if (level.source != ContentSource::Builtin || unlockAll) return true;
    const PlanetData* p = content.planet(level.planet);
    if (!p) return true;
    auto it = std::find(p->levels.begin(), p->levels.end(), level.id);
    if (it == p->levels.begin() || it == p->levels.end()) return true;
    return levelCompleted(*(it - 1));
}

}  // namespace cosmic
