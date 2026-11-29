// The enemy editor's « Projectiles à comportement » section (EnemyEditorShots.h): the ShotRules of an attack that
// fires projectiles, each field with the range the game plays it in (ShotRules::read, docs/ENEMY_FORMAT.md § 3.2).

#include "editors/enemy_editor/EnemyEditorShots.h"

#include <algorithm>
#include <string>
#include <vector>

#include "editors/shared/PropertyEditor.h"
#include "engine/resources/ResourceManager.h"
#include "game/enemies/EnemyDefinition.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

bool editShotRules(UIContext& ui, FieldRow& row, float x, float& y, float w, AttackDef& a, ResourceManager& res) {
    (void)res;
    ShotRules& s = a.shot;
    bool c = false;
    auto num = [&](const char* id, const char* label, float& v, float step, float lo, float hi, const char* fmt) {
        c |= ui.numberField(id, row.field(label), v, step, lo, hi, fmt);
    };
    ui.separator({x, y}, w);
    y += ui.s(12);
    const std::string title = "Projectiles à comportement";
    ui.label(title, {x, y}, ui.fitFont(title, FontFace::Bold, 21, w), ui.theme().accent, Align::Left, FontFace::Bold);
    y += ui.s(34);

    // À retardement: it lands and stays, counts down, blows (the explosion radius above, 0 = 40).
    num("sh_fuse", "Compte à rebours (s, 0 = non)", s.fuse, 0.25f, 0, 10, "%.2f");
    return c;
}

}  // namespace cosmic
