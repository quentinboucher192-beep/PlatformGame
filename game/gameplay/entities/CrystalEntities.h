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
//   Simulation 55:
//   « crystal_regrow » (Cristal repoussant) a solid crystal that one blow shatters; it grows back « regrow » seconds
//                       later (never on a body: it waits until the place is clear), blinking its last second.
//   « crystal_chime »  (Cristal chantant)   a hanging crystal, not solid, that rings when struck; the chimes of one
//                       « group » struck in their « order » (1, 2, 3… its notches say which) open their « targets » for
//                       good; a chime struck out of turn puts the whole group out.
//
// The first two are gone for good once broken (a death does not bring them back), and say what they want the first time they
// are struck in vain. In the Cavernes de cristal a Dash power gate wears the caverns' own druse (display only).

#include <cstdint>
#include <string>
#include <vector>

#include "engine/resources/ResourceManager.h"
#include "game/gameplay/Entity.h"

namespace cosmic {

/// The first rules that know these crystals and a mount's fire (game/online/LevelFingerprint.h, kSimulationVersion 52).
constexpr int kCrystalSimulation = 52;
/// The first rules that know the regrowing crystal and the chimes (kSimulationVersion 54).
constexpr int kChimeSimulation = 55;

/// The sheet of the caverns' crystals (tools/assetgen/environment/cristaux_cavernes.py): its rows, 4 stages each for
/// the two crystals (0: whole), then the druse of a Dash gate whole and cracked.
namespace cristaux {
constexpr const char* kSheet = "sprites/objects/cristaux_cavernes.png";
constexpr int kStages = 4;
constexpr int kRowBlock = 0;        // rows 0..3: the resistant crystal, more and more cracked
constexpr int kRowMelt = 4;         // rows 4..7: the melting crystal, hotter and hotter
constexpr int kRowDruse = 8;        // row 8: a Dash gate of the caverns; row 9: the same, cracked by a swing
constexpr int kRowRegrow = 10;      // row 10: the regrowing crystal whole; row 11: its sprout, growing back
constexpr int kRowChime = 12;       // row 12: a chime at rest; row 13: a chime lit (struck in its turn)
constexpr int kRowNotches = 14;     // row 14: a chime's notches, read by pieces: unlit (0, 0, 8, 8), lit (8, 0, 8, 8)
/// Draws piece `src` (in a frame of row `row`, logical px) of the sheet over `dst`, animated with the rest.
void drawPiece(RenderContext& ctx, const Texture& sheet, int row, const Rect& src, const Rect& dst, float phase, Color tint);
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

class CrystalRegrowEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    /// The time it blinks before it grows back (s), and the time a blow keeps counting as one.
    static constexpr float kWarn = 1.0f;

    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool onPowerHit(GameWorld& w, const std::string& power, const Rect& area) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    void onPlayerRespawn(GameWorld& w) override;
    void digest(std::vector<float>& out) const override;

    float regrow() const { return regrow_; }
    bool broken() const { return broken_; }
    float left() const { return left_; }

private:
    void shatter(GameWorld& w);
    void grow(GameWorld& w);
    bool blocked(GameWorld& w);
    uint32_t collider_ = 0;
    float regrow_ = 4.0f, left_ = 0.0f;
    bool broken_ = false;
    TexturePtr sheet_;
};

class CrystalChimeEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;

    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool onPowerHit(GameWorld& w, const std::string& power, const Rect& area) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    void digest(std::vector<float>& out) const override;

    const std::string& group() const { return group_; }
    int order() const { return order_; }
    bool lit() const { return lit_; }
    bool solved() const { return solved_; }
    /// The powers that ring it: every blow of a resistant crystal, and the shots that reach it from afar.
    static bool rings(const std::string& power);

private:
    std::vector<CrystalChimeEntity*> members(GameWorld& w);
    std::string group_ = "a";
    int order_ = 1;
    bool lit_ = false, solved_ = false;
    float guard_ = 0.0f;
    float ring_ = 0.0f;  // display: the light of its note
    TexturePtr sheet_;
};

}  // namespace cosmic
