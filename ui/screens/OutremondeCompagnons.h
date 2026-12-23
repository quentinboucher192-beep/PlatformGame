#pragma once

// L'Outremonde, étape 5 (docs/OUTREMONDE.md, « Compagnons »): what the scene shows of the companions at work — the
// companion where its role takes it, its effects (animations/outremonde_compagnons.json, tools/assetgen/
// outremonde_compagnons.py), and the badge that says what it does and when it is ready. The rules themselves are
// outremonde::CompanionRoles (game/outremonde/Compagnons.h): nothing here is read by them.

#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "game/outremonde/Compagnons.h"
#include "ui/widgets/CompanionView.h"

namespace cosmic {

class Companion;
class GameWorld;
class PauseMenu;
class Renderer;
class ResourceManager;
class UIContext;
struct WorldView;
namespace outremonde {
struct FormeState;
struct Save;
}

class OutremondeCompanions {
public:
    /// A visit begins: `c` follows Nova there when `shown` (hatched, taken along), with its role's level from `save`.
    void start(GameWorld& w, const Companion& c, bool shown, outremonde::Save& save);
    bool active() const { return roles_.active(); }
    /// One fixed step, right after the world's.
    void step(GameWorld& w, const outremonde::Layout& layout, const outremonde::Save& save);
    /// Once per frame: the display's own clocks, what the scout says.
    void update(GameWorld& w, float dt);
    /// Over the world, under the HUD: the effects, then the companion(s). `mood`: the follower's (shards, falls).
    void drawWorld(Renderer& r, ResourceManager& res, const GameWorld& w, const WorldView& view, float alpha, const Companion& c,
                   CompanionMood mood);
    /// The badge: its role's icon, « name · role », its gauge and what it does now. Placed at the bottom of the screen,
    /// above whatever of `taken` (the HUD's blocks) stands there. Returns where it was drawn.
    /// `taken`: the blocks of the HUD it keeps off; `nova`: where she is on the screen (it fades over her).
    Rect drawHud(UIContext& ui, ResourceManager& res, const std::vector<Rect>& taken, const Rect& nova = {});
    /// Its place: the bottom right corner, slid to the left along the bottom past what stands there.
    static Rect placeHud(const UIContext& ui, const std::vector<Rect>& taken);
    /// The pause's « Partie » tab: who follows Nova and what its role does (nothing without a role in service, or no room).
    void pause(PauseMenu& menu) const;
    const outremonde::CompanionRoles& roles() const { return roles_; }
    outremonde::CompanionRoles& roles() { return roles_; }
    /// « Utiliser » on a treat of the bag (Partie::autreUsage, so through the inputs): the companion along eats it, its
    /// role's level follows at once. False with `avis` saying why when nobody can eat it.
    bool feed(outremonde::Save& save, std::string& avis);
    /// How large the companion is drawn beside Nova in the form she is in (étape 3): hers over Nova's height (a Mini:
    /// 10 / 22), never larger than itself, and from one to the other while her change shows. Display only.
    static float formScale(const outremonde::FormeState& f);
    /// What the badge says of a companion at work now (French, i18n).
    int lent() const { return lent_; }  // the slots a « Porteuse » really lends, as last read (-1: none read)
    /// `lent`: the slots the bag really took from a « Porteuse » (-1: not known, those of her role).
    static std::string stateText(const outremonde::Worker& k, int lent = -1);

private:
    outremonde::CompanionRoles roles_;
    std::string name_;  // the first one's, as the player named it
    std::string species_;
    float t_ = 0.0f;
    int lent_ = -1;  // the slots a « Porteuse » really lends (the bag has its greatest size)
    float hudFade_ = 1.0f, hudAt_ = 0.0f;  // the badge over Nova: faded as the blocks of the HUD (HudFade)
    int sensed_ = 0;    // the scout's acts already told
    std::vector<std::string> told_;
};

}  // namespace cosmic
