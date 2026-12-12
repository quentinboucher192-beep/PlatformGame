#include "game/content/WorldAssets.h"

#include <algorithm>

#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/levels/LevelData.h"
#include "packaging/Package.h"

namespace cosmic {

namespace {
bool endsWith(const std::string& s, const char* tail) {
    const std::string t(tail);
    return s.size() >= t.size() && s.compare(s.size() - t.size(), t.size(), t) == 0;
}
}  // namespace

WorldAssets levelAssets(const ContentDatabase& content, ResourceManager& res, const LevelData& level) {
    DependencyCollector collector(content, res);
    const DependencySet deps = collector.collect(level);
    std::set<std::string> skip;
    for (const std::string& a : DependencyCollector::coreRuntimeAssets()) skip.insert(a);
    // A boss's later phases: read when it reaches the phase before (prefetchNextPhases), not all at the zone's entry
    // (a gigaboss's sheet weighs up to 37 MB: three of them at once on a PC short of memory).
    std::set<std::string> later;
    const auto binding = content.enemyBindingOf(level);
    for (const std::string& id : deps.enemies)
        if (const EnemyDefinition* d = content.enemyFor(id, binding))
            for (size_t i = 2; i < d->phases.size(); ++i)
                if (!d->phases[i].animation.empty()) later.insert(d->phases[i].animation);
    for (const std::string& id : deps.enemies)
        if (const EnemyDefinition* d = content.enemyFor(id, binding)) {
            later.erase(d->animation);
            for (size_t i = 0; i < std::min<size_t>(2, d->phases.size()); ++i) later.erase(d->phases[i].animation);
        }
    // An animation's sheet is read with it (its visible boxes too); the sheet of a later phase waits with it.
    std::set<std::string> sheets;
    for (const std::string& a : deps.assets) {
        if (skip.count(a) || a.rfind("animations/", 0) != 0 || !endsWith(a, ".json")) continue;
        if (auto j = res.json(a)) {
            const std::string sheet = jstr(*j, "texture");
            if (later.count(a)) skip.insert(sheet);
            else sheets.insert(sheet);
        }
    }
    for (const std::string& s : sheets) skip.erase(s);  // also the sheet of a phase read now
    WorldAssets out;
    for (const std::string& a : later)
        if (auto j = res.json(a)) {
            const std::string sheet = jstr(*j, "texture");
            if (!sheet.empty() && !sheets.count(sheet)) out.laterSheets.push_back(sheet);
        }
    for (const std::string& a : deps.assets) {
        if (skip.count(a) || later.count(a)) continue;
        if (a.rfind("animations/", 0) == 0 && endsWith(a, ".json")) out.animations.push_back(a);
        else if (endsWith(a, ".png") && !sheets.count(a)) out.textures.push_back(a);
        else if (a.rfind("sounds/", 0) == 0 && endsWith(a, ".wav")) out.sounds.push_back(a);
    }
    return out;
}

void prefetchAssets(ResourceManager& res, const WorldAssets& assets) {
    for (const std::string& a : assets.animations) res.prefetchAnimation(a, true);
    for (const std::string& t : assets.textures) res.prefetchTexture(t, true, true);
    for (const std::string& s : assets.sounds) res.prefetchSound(s);
    for (const std::string& t : assets.laterSheets) res.pinTexture(t);
}

void prefetchRuntime(ResourceManager& res, const std::vector<std::string>& extra) {
    for (const std::string& a : DependencyCollector::coreRuntimeAssets()) {
        if (a.rfind("animations/", 0) == 0 && endsWith(a, ".json")) res.prefetchAnimation(a, true);
        else if (endsWith(a, ".png")) res.prefetchTexture(a, true, true);
    }
    for (const char* t : {"ui/raids/minimap.png", "ui/raids/contrib.png"}) res.prefetchTexture(t, true, true);
    res.prefetchTexture("ui/gravity_arrow.png", false, true);  // drawn smooth (RaidMarkArt)
    for (const std::string& t : extra) res.prefetchTexture(t, true, true);
}

void prefetchNextPhases(ResourceManager& res, const GameWorld& world, std::set<std::string>& asked) {
    for (const auto& e : world.enemies()) {
        if (!e || !e->alive()) continue;
        const EnemyDefinition& d = e->def();
        const size_t next = static_cast<size_t>(std::max(0, e->phaseIndex() + 1));
        if (!d.isBoss || next >= d.phases.size() || d.phases[next].animation.empty() || !d.assetRoot.empty()) continue;
        if (asked.insert(d.phases[next].animation).second) res.prefetchAnimation(d.phases[next].animation, true);
    }
}

}  // namespace cosmic
