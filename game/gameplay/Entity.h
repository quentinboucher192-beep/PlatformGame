#pragma once

#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Math.h"
#include "engine/rendering/Parallax.h"
#include "engine/rendering/Renderer.h"
#include "game/levels/LevelData.h"

namespace cosmic {

class GameWorld;
class ResourceManager;
class TextRenderer;

/// Everything an entity needs to draw itself.
struct RenderContext {
    Renderer& r;
    ResourceManager& res;
    LightMap& lights;
    float alpha = 1.0f;   // interpolation between fixed steps
    float time = 0.0f;    // world time (animations)
    bool editor = false;  // editor preview: show invisible zones, no gameplay state
};

/// Base class of every interactive level object created from a LevelObject
/// (platforms, hazards, pickups, doors, zones, decor...).
class LevelEntity {
public:
    explicit LevelEntity(const LevelObject& obj) : box(obj.rect), obj_(obj), camo_(obj.prop<bool>("camoufle", false)) {}
    virtual ~LevelEntity() = default;

    const std::string& id() const { return obj_.id; }
    const std::string& type() const { return obj_.type; }
    const LevelObject& object() const { return obj_; }

    /// Called once every entity of the level exists (resolve targets, colliders).
    virtual void init(GameWorld& /*w*/) {}
    virtual void fixedUpdate(GameWorld& /*w*/, float /*dt*/) {}
    virtual void update(GameWorld& /*w*/, float /*dt*/) {}
    virtual void render(RenderContext& /*ctx*/) {}

    // Player overlap notifications (only if wantsPlayerOverlap()).
    virtual bool wantsPlayerOverlap() const { return false; }
    virtual Rect overlapBox() const { return box; }
    /// Whether a body touches it: its overlap box, unless it has a shape of its own (lot E, 2.236: a bubble of liquid).
    virtual bool overlaps(const Rect& body) const { return overlapBox().intersects(body); }
    virtual void onPlayerEnter(GameWorld& /*w*/) {}
    virtual void onPlayerStay(GameWorld& /*w*/, float /*dt*/) {}
    virtual void onPlayerExit(GameWorld& /*w*/) {}

    // Interaction (Interact button)
    virtual bool interactable() const { return false; }
    virtual void interact(GameWorld& /*w*/) {}
    virtual const char* interactPrompt() const { return "Interagir"; }

    /// Event actions: open, close, toggle, enable, disable, activate, spawn, break...
    virtual bool handleAction(GameWorld& /*w*/, const std::string& /*action*/, const Json& /*params*/) { return false; }
    /// Area hit by a player power (wave projectile, impulse shockwave, dash...).
    virtual bool onPowerHit(GameWorld& /*w*/, const std::string& /*power*/, const Rect& /*area*/) { return false; }
    /// The player respawned at a checkpoint.
    virtual void onPlayerRespawn(GameWorld& /*w*/) {}
    virtual std::string debugInfo() const { return {}; }
    /// 2.72 (raids, docs/RAIDS.md §15): what of this object a raid zone keeps when the group leaves it
    /// and comes back, or starts it again (a door opened, a lever pulled, a generator on, an arena
    /// cleared, an enemy beaten, a relic taken): null when nothing. restoreKept() puts it back on a
    /// world just loaded, silently (no event, no sound). Only raid::RaidRun calls them: the other
    /// modes keep their rules and digests.
    virtual Json keepState(GameWorld& /*w*/) const { return nullptr; }
    virtual void restoreKept(GameWorld& /*w*/, const Json& /*state*/) {}
    /// 2.72: drawn over the players and the enemies (the raids' rising magma: nothing shows through it).
    virtual bool drawnOverActors() const { return false; }

    /// Le camouflage (« camoufle », docs/OUTREMONDE.md « Les passages cachés »): a passage that only a form passes,
    /// drawn as the rock of its room (TerrainRenderer bakes its cells with the solid around it) until its form opens or
    /// goes through it; then it shows as it always did. Display only: its colliders and rules never change, it is in
    /// no digest. uncover() is called by the object itself when its form acts on it (GameRenderer then gives its
    /// cells back to the terrain).
    bool camouflaged() const { return camo_; }
    void uncover() { camo_ = false; }

    // ------------------------------------------- Horlogerie (simulation 23, game/gameplay/Clockwork.h)
    /// What of its state is not in its box (a clock, a spring, a phase): appended to the run's digest
    /// (simulationStateHash) only when not empty, so that every object of before keeps its digests.
    virtual void digest(std::vector<float>& /*out*/) const {}
    /// A « Boucle » (time_loop) brings what it holds back to its state at the load (not the players): true
    /// when this object knows how. Silent (no event, no sound).
    virtual bool loopReset(GameWorld& /*w*/) { return false; }
    /// Its own time is never scaled by a time field or a freeze (the fields themselves, the hourglasses, the
    /// metronomes, the loops: what makes the time of the others).
    virtual bool timeImmune() const { return false; }

    /// Horlogerie: the share of the world's time it lives at this step (a time field 0.5, a freeze 0, a winding
    /// key running down…): its fixedUpdate gets dt × timeScale. 1 in every level without clockwork.
    float timeScale = 1.0f;

    Rect box;
    int layerOrder = 0;
    bool foreground = false;
    bool active = true;
    bool visible = true;
    bool removed = false;
    bool playerInside = false;
    /// 2.62, a team (docs/COOP.md): bit n = player n+1 is inside. During a player's overlap
    /// callbacks, playerInside is that player's bit; after them, « anyone inside ».
    uint8_t insideMask = 0;
    /// 2.112 (simulation 22): the zone of the level it belongs to (GameWorld::zones): something that runs on its
    /// own time waits, as placed, until a player comes near that zone; -1: none (it always runs).
    int zone = -1;

protected:
    LevelObject obj_;

private:
    bool camo_ = false;  // display only (camouflaged())
};

}  // namespace cosmic
