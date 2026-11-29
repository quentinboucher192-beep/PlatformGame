#include "game/enemies/DeletedEnemies.h"

#include <algorithm>

#include "game/content/ContentDatabase.h"

namespace cosmic {

namespace {
bool places(const LevelObject& o, const std::string& enemyId) { return o.type == "enemy" && o.propStr("enemy") == enemyId; }
}  // namespace

int objectsPlacing(const LevelData& level, const std::string& enemyId) {
    return static_cast<int>(std::count_if(level.objects.begin(), level.objects.end(), [&](const LevelObject& o) { return places(o, enemyId); }));
}

std::vector<RemovedEnemyObject> removeDeletedEnemies(LevelData& level, const ContentDatabase& content) {
    std::vector<RemovedEnemyObject> out;
    const std::set<std::string> deleted = content.deletedEnemies();
    if (deleted.empty()) return out;
    auto gone = [&](const LevelObject& o) { return o.type == "enemy" && deleted.count(o.propStr("enemy")) > 0; };
    for (const LevelObject& o : level.objects)
        if (gone(o)) {
            const std::string id = o.propStr("enemy");
            const EnemyDefinition* d = content.enemy(id);
            out.push_back({o.id, id, d ? d->name : id, o.rect.center()});
        }
    level.objects.erase(std::remove_if(level.objects.begin(), level.objects.end(), gone), level.objects.end());
    return out;
}

LevelData withoutEntity(const LevelData& level, const std::string& enemyId) {
    LevelData out = level;
    out.objects.erase(std::remove_if(out.objects.begin(), out.objects.end(), [&](const LevelObject& o) { return places(o, enemyId); }), out.objects.end());
    return out;
}

}  // namespace cosmic
