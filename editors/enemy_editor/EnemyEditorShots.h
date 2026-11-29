#pragma once
// The enemy editor's « Projectiles à comportement » fields of an attack that fires projectiles (ShotRules,
// docs/ENEMY_FORMAT.md § 3.2): a section of its own under the attack's other fields (tab « Attaques »).

namespace cosmic {

struct AttackDef;
struct FieldRow;
class ResourceManager;
class UIContext;

/// Draws the fields of `a.shot` from `y` (moved below them); true when one changed.
bool editShotRules(UIContext& ui, FieldRow& row, float x, float& y, float w, AttackDef& a, ResourceManager& res);

}  // namespace cosmic
