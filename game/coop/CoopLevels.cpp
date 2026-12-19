#include "game/coop/CoopLevels.h"

#include <algorithm>
#include <format>
#include <sstream>

#include "engine/core/I18n.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/online/LevelFingerprint.h"
#include "game/progression/Progression.h"

namespace cosmic {

namespace {

void readBosses(const ContentDatabase& content, const LevelData& data, CoopLevel& l) {
    for (const auto& o : data.objects) {
        if (o.type != "enemy") continue;
        const EnemyDefinition* d = content.enemyFor(o.propStr("enemy"), data);
        if (d && d->isBoss) l.bosses.push_back(d->bossTitle.empty() ? d->name : d->bossTitle);
    }
}

}  // namespace

fs::path communityPackagePath(const fs::path& downloads, const std::string& communityId, int version) {
    return downloads / (communityId + "-v" + std::to_string(version) + ".cplanet");
}

const char* coopModeLabel(bool extreme) { return extreme ? "EXTRÊME · progression" : "au temps"; }

std::vector<CoopLevel> findCoopLevels(const ContentDatabase& content, const Json& installs, const fs::path& downloads) {
    std::vector<CoopLevel> out;
    // 2.121: the campaign, planet by planet in the order of play, each planet's levels in their order.
    for (const PlanetData* p : content.campaignPlanets()) {
        for (const LevelEntry* e : content.levelsForPlanet(p->id)) {
            auto data = content.loadLevel(e->id);
            if (!data) continue;
            CoopLevel l;
            l.id = e->id;
            l.name = data->name;
            l.planetId = p->id;
            l.planet = p->name;
            l.extreme = data->extreme && data->oneLife();
            readBosses(content, *data, l);
            out.push_back(std::move(l));
        }
    }
    // The community levels installed from Cosmic Online, each in its published version only.
    std::vector<CoopLevel> community;
    if (installs.is_object()) {
        for (const LevelEntry* e : content.levels()) {
            if (!content.campaignPlanetOf(e->id).empty()) continue;
            auto it = installs.find(e->id);
            if (it == installs.end() || !it->is_object()) continue;
            const Json& info = *it;
            CoopLevel l;
            l.community = true;
            l.communityId = jstr(info, "id");
            l.version = jget<int>(info, "version", 0);
            const std::string published = jstr(info, "level_hash");
            if (l.communityId.empty() || l.version <= 0 || published.size() != 64) continue;
            auto data = content.loadLevel(e->id);
            if (!data) continue;
            // Only a copy that plays exactly as the published version: the others of the team
            // download that version, and the run must be the same on every PC.
            l.hash = fingerprintGameplay(content, *data);
            if (l.hash != published) continue;
            l.id = e->id;
            l.name = !jstr(info, "title").empty() ? jstr(info, "title") : data->name;
            l.planetId = data->planet;
            if (const PlanetData* p = content.planet(data->planet)) l.planet = p->name;
            l.author = !jstr(info, "author").empty() ? jstr(info, "author") : !e->author.empty() ? e->author : data->author;
            l.extreme = data->extreme && data->oneLife();
            std::error_code ec;
            const fs::path pkg = communityPackagePath(downloads, l.communityId, l.version);
            if (!downloads.empty() && fs::is_regular_file(pkg, ec)) l.package = pkg;
            readBosses(content, *data, l);
            community.push_back(std::move(l));
        }
    }
    std::stable_sort(community.begin(), community.end(), [](const CoopLevel& a, const CoopLevel& b) { return a.name < b.name; });
    for (auto& l : community) out.push_back(std::move(l));
    return out;
}

std::string coopLevelKey(const CoopLevel& l) {
    return l.community ? "community:" + l.communityId + ":" + std::to_string(l.version) : "campaign:" + l.id;
}

int findCoopLevel(const std::vector<CoopLevel>& levels, const std::string& key) {
    if (key.empty()) return -1;
    for (size_t i = 0; i < levels.size(); ++i)
        if (coopLevelKey(levels[i]) == key) return static_cast<int>(i);
    // Another version of the same community level (updated since it was chosen): its newest here.
    if (key.rfind("community:", 0) == 0) {
        const size_t colon = key.find(':', 10);
        const std::string online = key.substr(10, colon == std::string::npos ? std::string::npos : colon - 10);
        int best = -1;
        for (size_t i = 0; i < levels.size(); ++i)
            if (levels[i].community && levels[i].communityId == online && (best < 0 || levels[i].version > levels[static_cast<size_t>(best)].version))
                best = static_cast<int>(i);
        return best;
    }
    if (key.rfind("campaign:", 0) == 0) return -1;
    // A level by its id on this PC.
    for (size_t i = 0; i < levels.size(); ++i)
        if (levels[i].id == key) return static_cast<int>(i);
    return -1;
}

namespace {

/// The letters a search folds (accents and capitals aside), by code point; nullptr: kept as they are.
const char* foldOf(uint32_t cp) {
    auto in = [cp](uint32_t lo, uint32_t hi) { return cp >= lo && cp <= hi; };
    if (in(0xC0, 0xC5) || in(0xE0, 0xE5)) return "a";
    if (cp == 0xC6 || cp == 0xE6) return "ae";
    if (cp == 0xC7 || cp == 0xE7) return "c";
    if (in(0xC8, 0xCB) || in(0xE8, 0xEB)) return "e";
    if (in(0xCC, 0xCF) || in(0xEC, 0xEF)) return "i";
    if (cp == 0xD1 || cp == 0xF1) return "n";
    if (in(0xD2, 0xD6) || in(0xF2, 0xF6)) return "o";
    if (in(0xD9, 0xDC) || in(0xF9, 0xFC)) return "u";
    if (cp == 0xDD || cp == 0xFD || cp == 0xFF || cp == 0x178) return "y";
    if (cp == 0x152 || cp == 0x153) return "oe";
    if (cp == 0x2019) return "'";
    return nullptr;
}

/// The code point of the UTF-8 sequence at `i` and its length (`n`); 0 for a byte that starts none.
uint32_t codePoint(const std::string& s, size_t i, size_t& n) {
    const auto b = [&s](size_t k) { return static_cast<uint32_t>(static_cast<unsigned char>(s[k])); };
    const uint32_t c = b(i);
    n = (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 1;
    if (n == 1 || i + n > s.size()) {
        n = 1;
        return 0;
    }
    uint32_t cp = c & (n == 2 ? 0x1F : n == 3 ? 0x0F : 0x07);
    for (size_t k = 1; k < n; ++k) {
        if ((b(i + k) & 0xC0) != 0x80) {
            n = 1;
            return 0;
        }
        cp = (cp << 6) | (b(i + k) & 0x3F);
    }
    return cp;
}

}  // namespace

std::string coopSearchFold(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size();) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c < 0x80) {
            out += static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
            ++i;
            continue;
        }
        size_t n = 1;
        const uint32_t cp = codePoint(text, i, n);
        if (const char* f = cp ? foldOf(cp) : nullptr) out += f;
        else out.append(text, i, n);  // another letter, as it is
        i += n;
    }
    return out;
}

bool coopLevelMatches(const CoopLevel& l, const std::string& query) {
    std::string hay;
    auto add = [&hay](std::string_view t) {
        hay += ' ';
        hay += coopSearchFold(std::string(t));
    };
    add(l.name);
    if (!l.community) add(i18n::display(l.name));  // as it reads in the language in use (a player's title never is translated)
    add(l.planet);
    add(i18n::display(l.planet));
    add(l.author);
    add(l.community ? "Communauté" : "Campagne");
    add(i18n::display(l.community ? "Communauté" : "Campagne"));
    if (l.extreme) {  // « EXTRÊME · progression »: its tag
        add(coopModeLabel(true));
        add(i18n::display(coopModeLabel(true)));
    }
    std::istringstream words(coopSearchFold(query));
    std::string w;
    while (words >> w)
        if (hay.find(w) == std::string::npos) return false;
    return true;
}

const CoopLevel* findRoomLevel(const std::vector<CoopLevel>& levels, const std::string& communityId, int version, const std::string& hash) {
    for (const CoopLevel& l : levels)
        if (l.community && l.communityId == communityId && l.version == version && !hash.empty() && l.hash == hash) return &l;
    return nullptr;
}

std::string coopLockReason(const CoopLevel& level, const Progression& progression, const ContentDatabase& content) {
    if (level.community || progression.unlockAll) return {};
    const LevelEntry* e = content.level(level.id);
    const PlanetData* p = content.planet(level.planetId);
    if (!e || !p) return {};
    if (!progression.planetUnlocked(*p, content)) return "planète pas encore ouverte";
    if (progression.levelUnlocked(*e, content)) return {};
    // The level before it on its planet, not finished yet.
    auto it = std::find(p->levels.begin(), p->levels.end(), level.id);
    if (it != p->levels.begin() && it != p->levels.end())
        if (const LevelEntry* prev = content.level(*(it - 1)); prev && !progression.levelCompleted(prev->id))
            return "terminez d'abord « " + prev->name + " »";
    // 2.174: done, but the medal stars it asks are not there yet.
    if (const int miss = progression.levelStars(*e, content) - progression.campaignStars(content); miss > 0)
        return std::format("encore {} étoiles de médailles", miss);
    return "verrouillé";
}

}  // namespace cosmic
