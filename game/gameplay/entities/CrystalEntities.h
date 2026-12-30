#pragma once

// Simulation 52 (Les Cavernes de cristal): the crystals that are broken otherwise than by a power gate.
//
//   « crystal_block »  (Cristal résistant)  a solid crystal that takes « hits » blows before it shatters: a swing, a
//                       Dash, a mount's charge, bite or stomp, an Impulsion, a Frappe sismique, a charged shot. Each
//                       blow cracks it a little more; two blows of the same swing or Dash count once (kGuard).
//   « crystal_melt »   (Cristal fondant)    a solid crystal that no blow breaks: only fire melts it, the shots of a
//                       mount that spits fire (MountAttack::fire, the Scorielle's « Crachat de scorie »). It takes
//                       « heat » of them, glowing more at each, then melts away.
//
// Both are gone for good once broken (a death does not bring them back), and say what they want the first time they
// are struck in vain. In the Cavernes de cristal a Dash power gate wears the caverns' own druse (display only).

#include <cstdint>
#include <string>
#include <vector>

#include "engine/resources/ResourceManager.h"
#include "game/gameplay/Entity.h"

namespace cosmic {

/// The first rules that know these crystals and a mount's fire (game/online/LevelFingerprint.h, kSimulationVersion 52).
constexpr int kCrystalSimulation = 52;

/// The sheet of the caverns' crystals (tools/assetgen/environment/cristaux_cavernes.py): its rows, 4 stages each for
/// the two crystals (0: whole), then the druse of a Dash gate whole and cracked.
namespace cristaux {
constexpr const char* kSheet = "sprites/objects/cristaux_cavernes.png";
constexpr int kStages = 4;
constexpr int kRowBlock = 0;        // rows 0..3: the resistant crystal, more and more cracked
constexpr int kRowMelt = 4;         // rows 4..7: the melting crystal, hotter and hotter
constexpr int kRowDruse = 8;        // row 8: a Dash gate of the caverns; row 9: the same, cracked by a swing
/// Draws row `row` of the sheet over `r`, nine-sliced (corners of 16, its sides and middle tiled), animated.
void draw(RenderContext& ctx, const Texture& sheet, int row, const Rect& r, float phase, Color tint);
/// Whether the solid nearest to `r` is the rock of the Cavernes de cristal (« crystal_rock »): a Dash gate there wears
/// the caverns' druse.
bool inCaverns(GameWorld& w, const Rect& r);
}  // namespace cristaux

class CrystalBlockEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    /// After a blow, the next one counts only this much later (s): a swing or a Dash touching it for several steps
    /// counts once.
    static constexpr float kGuard = 0.3f;

    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool onPowerHit(GameWorld& w, const std::string& power, const Rect& area) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    void digest(std::vector<float>& out) const override;

    int hits() const { return need_; }
    int taken() const { return taken_; }
    bool broken() const { return broken_; }
    /// The powers whose blow counts (melee is a swing, mount a mount's charge, bite or stomp).
    static bool counts(const std::string& power);

private:
    void shatter(GameWorld& w);
    uint32_t collider_ = 0;
    int need_ = 3, taken_ = 0;
    float guard_ = 0.0f;
    bool broken_ = false;
    float flash_ = 0.0f;  // display: the light of the last blow
    TexturePtr sheet_;
};

class CrystalMeltEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;

    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool onPowerHit(GameWorld& w, const std::string& power, const Rect& area) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    void digest(std::vector<float>& out) const override;

    int heat() const { return need_; }
    int taken() const { return taken_; }
    bool melted() const { return melted_; }

private:
    void melt(GameWorld& w);
    uint32_t collider_ = 0;
    int need_ = 3, taken_ = 0;
    bool melted_ = false;
    float hintCooldown_ = 0.0f;
    float glow_ = 0.0f;  // display: the heat of the last shot
    TexturePtr sheet_;
};

}  // namespace cosmic
