#pragma once

// Simulation 49 (La Forge noyée): the lava suit lying in a level (object « lava_suit », game/player/LavaSuit.h). Touched,
// Nova wears it for the rest of the run: she swims in the pools of lava while its reserve lasts. In L'Outremonde the suit
// is an object of the catalogue (« combinaison »: a chest, a shop, an « om_objet »), kept for good by the save.

#include "game/gameplay/entities/Entities.h"

namespace cosmic {

class LavaSuitEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool wantsPlayerOverlap() const override { return true; }
    void onPlayerEnter(GameWorld& w) override;

private:
    AnimatedSprite sprite_;
    float clock_ = 0.0f;
};

}  // namespace cosmic
