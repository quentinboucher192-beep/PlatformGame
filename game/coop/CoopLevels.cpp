#include "game/coop/CoopLevels.h"

#include <algorithm>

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
        if (const LevelEntry* prev = content.level(*(it - 1))) return "terminez d'abord « " + prev->name + " »";
    return "verrouillé";
}

}  // namespace cosmic
