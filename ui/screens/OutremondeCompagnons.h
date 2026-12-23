#pragma once

// L'Outremonde, étape 5 (docs/OUTREMONDE.md, « Compagnons »): what the scene shows of the companions at work — the
// companion where its role takes it, its effects (animations/outremonde_compagnons.json, tools/assetgen/
// outremonde_compagnons.py), and the badge that says what it does and when it is ready. The rules themselves are
// outremonde::CompanionRoles (game/outremonde/Compagnons.h): nothing here is read by them.

#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "game/outremonde/Compagnons.h"
#include "game/outremonde/Niche.h"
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
    /// What kind of visit starts: the real one (a companion called at the niche is written to the profile's file), the
    /// trial of the antechamber (no companion there: no niche, no whistle, no role), a test's (as the real one, no file).
    enum class Kind { Visit, Trial, Test };
    void start(GameWorld& w, Companion& c, bool shown, outremonde::Save& save, Kind kind = Kind::Test);

    // ------------------------------------------------------------------ the niche, the collar, the whistle (Niche.h)
    /// One of the player's hatched companions, as the niche's screen lists them.
    struct Resident {
        std::string species, name;
        outremonde::Role role = outremonde::Role::None;  // the one it plays (its collar's, else its own)
        outremonde::Role own = outremonde::Role::None;
        int level = 1;
        bool along = false;
        bool collar = false;  // it wears its collar (it may change role at the niche)
        CompanionPose pose;  // its stage and colours, as its own screen shows it
    };
    const std::vector<Resident>& residents() const { return residents_; }
    /// The last answer of an order of the niche and how many there were (the screen shows the new ones).
    const std::string& answer() const { return answer_; }
    bool answerGood() const { return answerGood_; }
    int answers() const { return answers_; }
    /// What an order would answer (French, already made for the screen: i18n::keep).
    std::string answerText(outremonde::Appel a, const std::string& name) const;
    /// The collar a companion wears, drawn over it: `centre` and `size` its body's (screen pixels). The niche's list too.
    void drawCollar(Renderer& r, ResourceManager& res, Vec2 centre, float size, float alpha = 1.0f) const;
    /// « name · role · niveau N » of one of them (made for the screen: i18n::keep).
    std::string residentLine(const Resident& o) const;
    /// The name of one of her companions, as its player wrote it.
    std::string nameOf(const std::string& species) const;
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
    void order(GameWorld& w, outremonde::Save& save, outremonde::Commande k);
    bool whistle(GameWorld& w, outremonde::Save& save, std::string& avis);
    /// The companion along is not the profile's any more (an order called another): the profile follows, the list too.
    void sync(GameWorld& w);
    void guard(GameWorld& w);
    void list(const outremonde::Save& save);

    outremonde::CompanionRoles roles_;
    Companion* profile_ = nullptr;
    const outremonde::Save* save_ = nullptr;
    bool persist_ = false;
    std::vector<Resident> residents_;
    std::string answer_;
    bool answerGood_ = false;
    int answers_ = 0;
    float arrived_ = -100.0f, whistled_ = -100.0f, collared_ = -100.0f;  // when (t_): their effects
    std::string name_;  // the first one's, as the player named it
    std::string species_;
    float t_ = 0.0f;
    int lent_ = -1;  // the slots a « Porteuse » really lends (the bag has its greatest size)
    float hudFade_ = 1.0f, hudAt_ = 0.0f;  // the badge over Nova: faded as the blocks of the HUD (HudFade)
    int sensed_ = 0;    // the scout's acts already told
    std::vector<std::string> told_;
};

}  // namespace cosmic
