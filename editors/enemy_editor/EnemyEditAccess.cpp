#include "editors/enemy_editor/EnemyEditAccess.h"

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "game/content/ContentDatabase.h"

namespace cosmic {

EnemyEditAccess enemyEditAccess(const ContentDatabase& content, const std::string& id, bool admin) {
    EnemyEditAccess a;
    const EnemyDefinition* d = content.enemy(id);
    if (!d) return a;
    if (content.isNativeEnemy(id)) {
        if (!admin) return a;  // the campaign's entities: read-only for the player
        a.fields = true;
        a.publish = true;
        a.parts = true;  // written into data/enemies/<id>.json (EnemyEditorParts.cpp)
        return a;
    }
    if (content.isCreatedEnemy(id)) {
        // An entity made online by an administrator: read-only for the player (« Dupliquer pour modifier »);
        // its definition edited and published online in the administration, its sheet and clips its own
        // (replaced by an import, ADMINISTRATION › Ennemis).
        if (!admin) return a;
        a.fields = true;
        a.publish = true;
        return a;
    }
    if (admin) return a;  // the administration only publishes the entities online
    a.fields = a.id = a.animation = a.save = a.remove = true;
    return a;
}

EnemyDefinition duplicateForEditing(const ContentDatabase& content, const EnemyDefinition& source) {
    EnemyDefinition d = source;
    d.id = content.freeEnemyId(source.id + "_copie");
    d.name = source.name + " (copie)";
    d.builtin = false;
    d.sourcePath.clear();
    d.outremonde.clear();  // the mark of a native: a copy is filed and counted like any creature of a player
    d.bossKind.clear();    // … and is no boss of a kind of L'Outremonde, nor the elder form of a species
    d.elderOf.clear();
    return d;
}

}  // namespace cosmic
