#include "game/companion/Companion.h"

#include <algorithm>
#include <ctime>

#include "engine/core/Paths.h"
#include "game/content/ContentDatabase.h"
#include "game/cosmetics/Collection.h"
#include "game/levels/LevelData.h"
#include "game/progression/Progression.h"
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
/// 2.162: a save of 2.161 is the same file with Lumi only (no species, nothing in the stable).
Json identity(const Json& d) { return d; }
SaveFile companionFile() { return SaveFile("companion", Companion::kVersion, {Companion::migrateFromV1, identity}); }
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

const std::vector<CompanionSpecies>& Companion::allSpecies() {
    // In the campaign's order; each egg's story is said on the companion's screen.
    static const std::vector<CompanionSpecies> list = {
        {"lumi", "Lumi", "Étincelle cosmique", "", {120, 240, 255, 255}, {57, 240, 216, 255},
         "Cet œuf a voyagé jusqu'à Nova à travers les étoiles."},
        {"sylvanox", "Mousse", "Esprit-feuille", "sylvanox", {190, 255, 170, 255}, {70, 210, 110, 255},
         "Un œuf tiède trouvé au pied du grand arbre de Sylvanox, couvert de mousse."},
        {"pyralis", "Braise", "Salamandre de braise", "pyralis", {255, 206, 130, 255}, {255, 110, 40, 255},
         "Un œuf encore brûlant, tiré des cendres d'un volcan de Pyralis."},
        {"glacior", "Frimas", "Chouette de givre", "glacior", {236, 248, 255, 255}, {140, 200, 255, 255},
         "Un œuf couvert de givre, laissé dans un nid de glace des cimes de Glacior."},
        {"aethra", "Ondine", "Méduse céleste", "aethra", {255, 205, 240, 255}, {200, 110, 255, 255},
         "Un œuf translucide qui flottait entre les sanctuaires d'Aethra."},
        {"noyau", "Pépite", "Petite étoile", "noyau", {255, 250, 205, 255}, {255, 205, 60, 255},
         "Un éclat détaché du Noyau stellaire, qui bat comme un cœur."},
        {"drakonys", "Drakko", "Bébé dragon", "drakonys", {255, 186, 150, 255}, {235, 80, 70, 255},
         "Un œuf écailleux confié par les dragons de Drakonys à celle qui a traversé leur planète."},
        {"confins", "Ombre", "Ombre du vide", "confins", {72, 54, 112, 255}, {165, 90, 255, 255},
         "Un œuf noir comme le vide, revenu des Confins avec Nova."},
        // 2.168: won at an « Œuf mystère » event of Cosmic Online, never otherwise (last: the others keep their index).
        {"mirage", "Mirage", "Esprit prismatique", "", {236, 230, 255, 255}, {150, 120, 255, 255},
         "Un œuf mystère, sombre et chatoyant, reçu pendant un événement « Œuf mystère » de Cosmic Online.", true},
    };
    return list;
}

const CompanionSpecies& Companion::speciesOf(const std::string& id) {
    for (const auto& s : allSpecies())
        if (id == s.id) return s;
    return allSpecies().front();
}

bool Companion::speciesUnlocked(const CompanionSpecies& s, const Progression& p, const ContentDatabase& content) const {
    if (s.event) return std::find(eventEggs.begin(), eventEggs.end(), s.id) != eventEggs.end();
    if (!*s.planet) return true;
    const PlanetData* planet = content.planet(s.planet);
    return planet && p.planetCompleted(*planet, content);
}

int Companion::newEggs(const Progression& p, const ContentDatabase& content) const {
    int n = 0;
    for (const auto& s : allSpecies())
        if ((*s.planet || s.event) && s.id != species && !stable.contains(s.id) && speciesUnlocked(s, p, content)) ++n;
    return n;
}

bool Companion::setEventEggs(const WonRewards& won, bool all) {
    eventEggs.clear();
    for (const auto& s : allSpecies())
        if (s.event && (all || won.companion(s.id))) eventEggs.push_back(s.id);
    const CompanionSpecies& s = speciesInfo();
    if (!s.event || std::find(eventEggs.begin(), eventEggs.end(), s.id) != eventEggs.end()) return false;
    choose("lumi");
    return true;
}

std::vector<CompanionColour> Companion::paletteOf(const std::string& id) {
    std::vector<CompanionColour> list = colours();
    const CompanionSpecies& sp = speciesOf(id);
    if (*sp.planet || sp.event) {  // its own colour in place of Lumi's cyan
        list.front().name = "Naturel";
        list.front().core = sp.core;
        list.front().glow = sp.glow;
    }
    return list;
}

bool Companion::colourUnlocked(const CompanionColour& c) const {
    return level() >= c.level || std::find(keptColours.begin(), keptColours.end(), c.id) != keptColours.end();
}

CompanionColour Companion::colourInfo() const {
    const std::vector<CompanionColour> list = palette();
    for (const auto& c : list)
        if (colour == c.id && colourUnlocked(c)) return c;
    return list.front();
}

CompanionLook Companion::look() const {
    CompanionLook l;
    if (!hatched || !shown) return l;
    const auto& all = allSpecies();
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i].id == speciesInfo().id) l.species = static_cast<uint8_t>(i);
    l.stage = static_cast<uint8_t>(stage());
    const std::vector<CompanionColour> list = palette();
    const std::string chosen = colourInfo().id;
    for (size_t i = 0; i < list.size(); ++i)
        if (chosen == list[i].id) l.colour = static_cast<uint8_t>(i);
    l.stars = static_cast<uint16_t>(std::min(stars(), int{CompanionLook::kMaxLookStars}));
    return l;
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

CompanionGain Companion::noteRun(const RunResult& run, bool firstClear, int bossesBeaten, int today, int eventMultiplier,
                                 const std::string& eventTitle) {
    CompanionGain g;
    g.levelBefore = g.levelAfter = level();
    if (!shown) return g;  // 2.166: none taken along in the levels: none gains the lumen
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
    g.event = std::clamp(eventMultiplier, 1, 3);
    if (g.event > 1) g.eventTitle = eventTitle;
    g.total = g.base * g.multiplier * g.event;
    xp = static_cast<int>(std::min<long long>(static_cast<long long>(xp) + g.total, kMaxXp));
    g.levelAfter = level();
    lastGain = g;
    return g;
}

Json Companion::ownJson() const {
    return {{"hatched", hatched}, {"name", name}, {"xp", xp}, {"colour", colour}, {"seenLevel", seenLevel}, {"pets", pets},
            {"keptColours", keptColours},
            {"lastGain", {{"base", lastGain.base}, {"multiplier", lastGain.multiplier}, {"event", lastGain.event}, {"total", lastGain.total},
                          {"levelBefore", lastGain.levelBefore}, {"levelAfter", lastGain.levelAfter},
                          {"firstOfDay", lastGain.firstOfDay}, {"streak", lastGain.streak},
                          {"runOfDay", lastGain.runOfDay}, {"reduced", lastGain.reduced}}}};
}

Json Companion::toJson() const {
    Json j = ownJson();
    j["species"] = species;
    j["stable"] = stable;
    j["shown"] = shown;
    j["streak"] = streak;
    j["bestStreak"] = bestStreak;
    j["lastDay"] = lastDay;
    j["runsDay"] = runsDay;
    j["runsToday"] = runsToday;
    return j;
}

void Companion::fromJson(const Json& j) {
    shown = jget<bool>(j, "shown", true);
    streak = std::max(0, jget<int>(j, "streak", 0));
    bestStreak = std::max(streak, jget<int>(j, "bestStreak", 0));
    lastDay = std::max(0, jget<int>(j, "lastDay", 0));
    runsDay = std::max(0, jget<int>(j, "runsDay", 0));
    runsToday = std::max(0, jget<int>(j, "runsToday", 0));
    // 2.162: the others, each read back as its own fields (a known species only, never the active one).
    species = speciesOf(jstr(j, "species", "lumi")).id;
    stable = Json::object();
    if (j.contains("stable") && j["stable"].is_object())
        for (const auto& [id, own] : j["stable"].items())
            if (id != species && speciesOf(id).id == id && own.is_object()) {
                Companion other;
                other.species = id;
                other.loadOwn(own);
                stable[id] = other.ownJson();
            }
    loadOwn(j);
}

void Companion::loadOwn(const Json& j) {
    hatched = jget<bool>(j, "hatched", false);
    name = jstr(j, "name").substr(0, 64);
    xp = std::clamp(jget<int>(j, "xp", 0), 0, kMaxXp);
    colour = jstr(j, "colour", "cyan");
    seenLevel = std::clamp(jget<int>(j, "seenLevel", 1), 1, level());  // 2.161: never above the level
    pets = std::max(0, jget<int>(j, "pets", 0));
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
        lastGain.event = std::clamp(jget<int>(g, "event", 1), 1, 3);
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

void Companion::choose(const std::string& id) {
    const std::string next = speciesOf(id).id;
    if (next == species) return;
    stable[species] = ownJson();
    const Json own = stable.contains(next) ? stable[next] : Json::object();
    stable.erase(next);
    species = next;
    loadOwn(own);
}

int Companion::levelOfSpecies(const std::string& id) const {
    if (id == species) return level();
    return stable.contains(id) ? levelOf(jget<int>(stable[id], "xp", 0)) : 0;
}

bool Companion::hatchedOf(const std::string& id) const {
    if (id == species) return hatched;
    return stable.contains(id) && jget<bool>(stable[id], "hatched", false);
}

Json Companion::merge(const Json& mine, const Json& theirs) {
    if (!theirs.is_object() || theirs.empty()) return mine.is_object() ? mine : Json::object();
    if (!mine.is_object() || mine.empty()) return theirs;
    Companion a, b;
    a.fromJson(mine);
    b.fromJson(theirs);
    Companion out = a;  // the companion chosen, the looks, the names and the choices of this computer
    // 2.162: each species met on either side, its own fields merged one by one (the active one of this computer last).
    for (const auto& sp : allSpecies()) {
        const std::string id = sp.id;
        const bool inA = id == a.species || a.stable.contains(id), inB = id == b.species || b.stable.contains(id);
        if (!inB) continue;
        Companion x, y;
        if (id == a.species) x = a;
        else if (inA) x.species = id, x.loadOwn(a.stable[id]);
        if (id == b.species) y = b;
        else y.species = id, y.loadOwn(b.stable[id]);
        if (!inA) x = y;
        Companion m = x;
        m.hatched = x.hatched || y.hatched;
        m.xp = std::max(x.xp, y.xp);
        if (m.name.empty()) m.name = y.name;
        m.pets = std::max(x.pets, y.pets);
        for (const auto& c : y.keptColours)
            if (std::find(m.keptColours.begin(), m.keptColours.end(), c) == m.keptColours.end()) m.keptColours.push_back(c);
        m.seenLevel = std::min(m.seenLevel, m.level());
        if (id == out.species) out.loadOwn(m.ownJson());
        else out.stable[id] = m.ownJson();
    }
    const Companion& later = b.lastDay > a.lastDay ? b : a;  // the streak of the last day played
    out.lastDay = later.lastDay;
    out.streak = later.streak;
    out.bestStreak = std::max({a.bestStreak, b.bestStreak, out.streak});
    if (b.runsDay > a.runsDay) out.runsDay = b.runsDay, out.runsToday = b.runsToday;
    else if (b.runsDay == a.runsDay) out.runsToday = std::max(a.runsToday, b.runsToday);
    return out.toJson();
}

void Companion::load() {
    if (auto d = companionFile().load(companionPath())) fromJson(*d);
}

bool Companion::save() const { return companionFile().save(companionPath(), toJson()); }

}  // namespace cosmic
