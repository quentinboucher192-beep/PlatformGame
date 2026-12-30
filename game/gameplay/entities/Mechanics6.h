#pragma once
// 2.179, lot 6 of the editor's mechanics (docs/LEVEL_FORMAT.md « Mécaniques 2.176 »): a logic circuit and a crate
// Nova carries and throws. Kept out of Entities.h: only the factory and their own file see them.

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "game/gameplay/Entity.h"

namespace cosmic {

/// A logic circuit: levers, plates and receptors target it; once « need » of its inputs are on (1: any of them,
/// as many as there are: all of them), it sends « open » to its « targets », and « close » when they drop below.
/// « invert » swaps the two. Each sender counts once (a lever's « toggle » switches its own input).
class CircuitEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void render(RenderContext& ctx) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    void digest(std::vector<float>& out) const override { out.push_back(float(count())), out.push_back(lit_ ? 1.0f : 0.0f); }
    int count() const;
    bool lit() const { return lit_; }

private:
    void settle(GameWorld& w);
    std::map<std::string, bool> inputs_;  // sender id → on
    bool lit_ = false;  // « need » reached
};

/// A crate Nova lifts with Interagir (on the ground, next to it) and throws with Interagir again, ahead of her.
/// Carried, it rides above her head and blocks nothing; on its own it falls, slides to a stop, and can be
/// stood on. Its carrier's death (or « reset ») puts it back, as does a fall of more than 10 tiles below its place
/// (« back »: that many px, 2.216). From kCarriedFirstSimulation, Interagir always takes the crate she carries (it threw
/// before only if it was the nearest thing to use, and lifted a second crate otherwise), and Down + Interagir sets it
/// down on the ground in front of her instead of throwing it. From kCrateRideSimulation (2.229), a throw leaves from
/// above her head as she is then (in front of her under a ceiling, if there is room there), on a player's
/// head it stops falling but goes on ahead (it froze in the air), it rides a moving platform (GameWorld::carryBodies),
/// and « back » brings it home only once it rests that far below its place, or at once below the level: never mid-air.
constexpr int kCarriedFirstSimulation = 37;
constexpr int kCrateRideSimulation = 43;
/// From kCrateRiderSimulation (2.230), a player standing on a crate or a push block that a moving platform carries goes
/// with it (she stayed where she was, and a rising one went up through her), and a crate floats in water, its top third
/// out (« float », on by default; lava and acid still sink it: it sank to the bottom of any liquid).
constexpr int kCrateRiderSimulation = 44;
class CarryBlockEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    void onPlayerRespawn(GameWorld& w) override;
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;
    bool interactable() const override { return true; }
    void interact(GameWorld& w) override;
    const char* interactPrompt() const override { return carrier_ < 0 ? "Porter" : hooked_ ? "Lâcher" : "Lancer (Bas : poser)"; }
    void digest(std::vector<float>& out) const override {
        out.push_back(box.x), out.push_back(box.y), out.push_back(vx_), out.push_back(vy_), out.push_back(float(carrier_));
    }
    bool carried() const { return carrier_ >= 0; }
    int carrier() const { return carrier_; }  // the index of the player holding it, -1: none
    void rideTo(GameWorld& w, const Rect& b) { vy_ = 0.0f, place(w, b, {}); }
    /// Simulation 54 (CurrentEntity): carried `d` px by a current (a rising one holds its fall).
    void drift(GameWorld& w, Vec2 d);  // 2.229: on a moving platform
    uint32_t colliderId() const { return collider_; }  // 2.230: who stands on it rides with it

private:
    void place(GameWorld& w, const Rect& b, Vec2 vel);
    Rect home_;
    uint32_t collider_ = 0;
    float vx_ = 0.0f, vy_ = 0.0f;
    int carrier_ = -1;  // index of the player holding it
    bool hooked_ = false;  // L'Outremonde: on the Hélico's hook, under her (where it is placed: its carrier's form and step)
};

}  // namespace cosmic
