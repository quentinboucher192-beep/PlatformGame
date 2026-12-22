#pragma once
// L'Outremonde, étape 3 (docs/OUTREMONDE.md « Les formes de Nova »): what the forms pass. A crack or a pipe one tile
// wide (solid for everything but the Mini form), a wire (it carries the Mini form only), soft earth (solid for
// everything but the Foreuse form, which digs it). Their rules run in fixedUpdate (simulation); their looks are
// display only (sprites/objects/outremonde_formes.png, tools/assetgen/environment/outremonde_formes_art.py).

#include <vector>

#include <map>
#include <string>

#include "game/gameplay/Entity.h"
#include "game/gameplay/EntityFactory.h"
#include "game/gameplay/entities/MechanicArt.h"

namespace cosmic {

/// A crack (« style » "fissure") or a pipe ("tuyau") one tile wide through a wall: solid, but the Mini form walks in.
class CreviceEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void render(RenderContext& ctx) override;
    bool tube() const { return obj_.propStr("style", "fissure") == "tuyau"; }
    /// It runs up and down (taller than wide).
    bool upright() const { return box.h > box.w; }

private:
    mechart::Look look_;
};

/// A wire stretched between two walls: a one-way floor that only the Mini form stands on (its top edge).
class WireEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    uint32_t collider() const { return collider_; }

private:
    uint32_t collider_ = 0;
    float sag_ = 0.0f;   // display: 0..1, someone stands on it
    float sagX_ = 0.0f;  // display: where
};

/// Soft earth: solid cells of one tile. The Foreuse form goes into it and moves freely in every direction inside
/// its box (Player::stepDig); each cell she touches is dug for good: an open tunnel for everybody.
class SoftEarthEntity : public LevelEntity {
public:
    static constexpr float kCell = 16.0f;
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    void digest(std::vector<float>& out) const override { out.push_back(static_cast<float>(dug_)); }
    int cols() const { return cols_; }
    int rows() const { return rows_; }
    int dug() const { return dug_; }
    bool dugAt(int cx, int cy) const { return cx >= 0 && cy >= 0 && cx < cols_ && cy < rows_ && cells_[cy * cols_ + cx].dug; }

private:
    struct Cell {
        uint32_t collider = 0;
        bool dug = false;
        float fresh = 0.0f;  // display: s since it was dug (crumbs)
    };
    Rect cellRect(int cx, int cy) const { return {box.x + cx * kCell, box.y + cy * kCell, std::min(kCell, box.right() - (box.x + cx * kCell)), std::min(kCell, box.bottom() - (box.y + cy * kCell))}; }
    std::vector<Cell> cells_;
    int cols_ = 0, rows_ = 0, dug_ = 0;
};

namespace outremonde {
/// What only a form passes (crevice, wire, soft_earth): L'Outremonde's own objects, as ObjetsMonde's — never in the
/// editor's list, so no level of a player holds one (a game of the same rules that does not know them would play another world).
void declarerFormes(std::map<std::string, EntityFactory::Creator>& registry);
}  // namespace outremonde

}  // namespace cosmic
