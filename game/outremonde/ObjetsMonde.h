#pragma once

// L'Outremonde, étape 2: what stands in the world for the objects — a chest to open with a key (om_coffre), an object
// lying there (om_objet), the bag left where Nova lost her last life (om_sac), a shop's keeper (om_marchand). Placed by
// tools/levelgen/outremonde.py (never by the level editor: these types are not in its list); they act through the
// world's Partie (GameWorld::outremonde) and do nothing without one.

#include <map>

#include "game/gameplay/EntityFactory.h"
#include "game/gameplay/entities/Entities.h"
#include "game/outremonde/Objets.h"
#include "game/outremonde/Outremonde.h"

namespace cosmic::outremonde {

inline constexpr const char* kCoffre = "om_coffre";
inline constexpr const char* kObjet = "om_objet";
inline constexpr const char* kSacTombe = "om_sac";
inline constexpr const char* kMarchand = "om_marchand";
/// The crown of stars Nova wears at 99 lives: one per world, it follows her (added by appliquerObjets, never saved).
inline constexpr const char* kCouronne = "om_couronne";
/// 2.24x: a lock that bars the way (the gate of the Cœur de l'Outremonde): solid until a player carrying its key
/// (« objet », the Clé du Cœur by default) comes to it; then it opens, the key kept (it opens it again at each visit).
inline constexpr const char* kSerrure = "om_serrure";
/// The event a keeper emits when Nova talks to it (source: its object): the scene opens the shop.
inline constexpr const char* kOuvrirBoutique = "boutique";
/// The event a chest emits once opened and emptied into the bag (source: its object): the scene shows its opening.
inline constexpr const char* kButinCoffre = "om_butin";
/// Opening a chest shelters Nova: nothing hurts her for this long, in seconds of the world (which waits while the
/// opening is shown: the shelter runs once she has the hand again).
inline constexpr float kCoffreAbri = 2.0f;

/// The types above, given to the world's factory (EntityFactory::registry).
void declarer(std::map<std::string, EntityFactory::Creator>& registry);
class Partie;
/// What a chest of this kind (« bois », « fer », « cristal ») says to Nova without its key: the key, and where it is found
/// — in the bag she dropped with her last life when it lies there (`partie`), with the bag's region.
std::string sansCle(const std::string& sorte, const Partie* partie = nullptr);
/// keptOnceTaken: a chest opened and an object taken stay so.
bool objetGarde(const LevelObject& o);
/// A chest opened stays in the world, open (apply() removes the rest of what was taken).
bool resteVisible(const LevelObject& o);
/// The end of apply(): the chests opened marked so, the bags left on the ground put where they fell.
void appliquerObjets(LevelData& level, const Save& s);
/// What a chest holds: [[object, count], …] of its « butin ».
std::vector<Pile> butin(const LevelObject& coffre);

class CoffreEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool interactable() const override { return !ouvert_; }
    void interact(GameWorld& w) override;
    const char* interactPrompt() const override { return "Ouvrir"; }
    bool ouvert() const { return ouvert_; }

private:
    AnimatedSprite sprite_;
    std::string sorte_;
    bool ouvert_ = false;
};

class ObjetEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool wantsPlayerOverlap() const override { return true; }
    void onPlayerEnter(GameWorld& w) override;
    /// « hidden »: neither seen nor taken until an event shows it (« spawn »: what a guardian leaves when beaten).
    bool handleAction(GameWorld& w, const std::string& action, const Json& params) override;

private:
    AnimatedSprite sprite_;
    float clock_ = 0.0f, retry_ = 0.0f;
};

class SacTombeEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool wantsPlayerOverlap() const override { return true; }
    void onPlayerEnter(GameWorld& w) override;

private:
    AnimatedSprite sprite_;
    float retry_ = 0.0f;
};

class MarchandEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool wantsPlayerOverlap() const override { return true; }
    bool interactable() const override { return boutique_ >= 0; }
    void interact(GameWorld& w) override;
    const char* interactPrompt() const override { return "Acheter"; }

private:
    AnimatedSprite sprite_;
    int boutique_ = -1;
};

class SerrureEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool ouverte() const { return ouverte_; }

private:
    void ouvrir(GameWorld& w);
    AnimatedSprite sprite_;
    std::string objet_;
    uint32_t collider_ = 0;
    bool ouverte_ = false;
    float fondu_ = 0.0f;  // display: 1 when just opened, fading
    float rappel_ = 0.0f;  // seconds before it tells again what it waits for
};

class CouronneEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool portee() const { return portee_; }
    /// Where its foot is drawn, between Nova's two last steps (`alpha` 0..1).
    Vec2 posee(float alpha) const;

private:
    AnimatedSprite sprite_;
    const Player* nova_ = nullptr;  // the world's (it outlives its objects)
    bool portee_ = false;           // worn at this step
};

}  // namespace cosmic::outremonde
