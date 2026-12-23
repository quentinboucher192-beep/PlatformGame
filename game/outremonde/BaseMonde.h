#pragma once

// L'Outremonde, étape 4: what stands in the world for the base — the plot (om_terrain, placed by
// tools/levelgen/outremonde_om_base.py: its paving, its post, every piece of furniture put down on it) and « the
// hand » (om_base_main, added by appliquerBase: the one thing to interact with on the plot — the piece Nova stands
// at, else the plot itself, laid out from its screen). They read the visit's Base (Partie::base) and do nothing
// without one.

#include <map>
#include <string>

#include "game/gameplay/EntityFactory.h"
#include "game/gameplay/entities/Entities.h"
#include "game/outremonde/Base.h"

namespace cosmic::outremonde {

inline constexpr const char* kBaseMain = "om_base_main";
/// The events the hand emits (source: its object): the scene opens the screen (ui/screens/OutremondeBase.h).
inline constexpr const char* kBaseAmenager = "base_amenager";
inline constexpr const char* kBaseCoffre = "base_coffre";
inline constexpr const char* kBaseEtabli = "base_etabli";

/// The furniture's sheet (tools/assetgen/outremonde_base.py): one row a clip, 8 frames of 72 x 48, each piece drawn
/// from the lower left corner of its frame.
inline constexpr const char* kMeublesSheet = "sprites/objects/outremonde_meubles.png";
inline constexpr const char* kMeublesAnim = "animations/outremonde_meubles.json";
inline constexpr int kMeubleW = 72, kMeubleH = 48, kMeubleFrames = 8;
inline constexpr float kMeubleFps = 8.0f;
/// The row of a clip (« lit », « cbois_ouvert », « dalle »…), -1 when there is none.
int rangImage(const std::string& clip);
/// The clips of the sheet, in the order of its rows.
const std::vector<std::string>& clipsImages();
/// The part of the sheet holding a piece of w x h cells at `time` (logical pixels of the texture).
Rect srcImage(int rang, float time, int w, int h);
/// The clip a piece shows (a chest open in front of Nova is open).
std::string clipDe(const Pose& p, bool ouvert, bool garnie = false);  // `garnie`: a display case holding a trophy

/// The sheet of the workbench at work and of the greenhouse that grows (tools/assetgen/outremonde_atelier.py): the
/// same frames, a row a clip.
inline constexpr const char* kAtelierSheet = "sprites/objects/outremonde_atelier.png";
inline constexpr const char* kAtelierAnim = "animations/outremonde_atelier.json";
const std::vector<std::string>& clipsAtelier();
int rangAtelier(const std::string& clip);
/// What a piece of the plot shows at `at`, back to front: the part of which sheet goes where. A chest open is open,
/// the workbench strikes while it makes (`travail`), the greenhouse shows each seed as far as it has grown. The world
/// and the screen « Ta base » draw the plot by it.
struct ImagePiece {
    bool atelier;  // of kAtelierSheet (else kMeublesSheet)
    Rect src, dst;
};
std::vector<ImagePiece> imagesPiece(const Base& b, size_t piece, float time, const Rect& at, bool travail = false);

/// The types above, given to the world's factory.
void declarerBase(std::map<std::string, EntityFactory::Creator>& registry);
/// The end of apply(): the hand added to a world that has a plot.
void appliquerBase(LevelData& level);

class TerrainEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;

private:
    TexturePtr sheet_, atelier_;
    const Base* base_ = nullptr;
    float clock_ = 0.0f;
};

class MainEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void fixedUpdate(GameWorld& w, float dt) override;
    bool interactable() const override { return active_; }
    void interact(GameWorld& w) override;
    const char* interactPrompt() const override { return prompt_; }
    /// The piece it would act on (-1: the plot itself, laid out).
    int cible() const { return cible_; }

private:
    bool active_ = false;
    int cible_ = -1;
    const char* prompt_ = "Aménager";
};

}  // namespace cosmic::outremonde
