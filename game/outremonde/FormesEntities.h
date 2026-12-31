#pragma once
// L'Outremonde, étape 3 (docs/OUTREMONDE.md « Les formes de Nova »): what the forms pass. A crack or a pipe one tile
// wide (solid for everything but the Mini form), a wire (it carries the Mini form only), soft earth (solid for
// everything but the Foreuse form, which digs it), a gutter (a slope or a loop: it carries the Boule form only) and
// a flap (solid; only a Boule launched fast enough pushes it open). Their rules run in fixedUpdate (simulation);
// their looks are display only (sprites/objects/outremonde_formes.png and outremonde_boule.png,
// tools/assetgen/environment/outremonde_formes_art.py and outremonde_boule_art.py).

#include <vector>

#include <map>
#include <string>

#include "game/gameplay/Entity.h"
#include "game/gameplay/EntityFactory.h"
#include "game/gameplay/entities/MechanicArt.h"
#include "game/outremonde/Camouflage.h"
#include "game/outremonde/Formes.h"

namespace cosmic {

/// A crack (« style » "fissure") or a pipe ("tuyau") one tile wide through a wall: solid, but the Mini form walks in.
class CreviceEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    /// Les passages cachés: camouflaged, it shows once its form is at it (display only, Camouflage.h).
    void update(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool tube() const { return obj_.propStr("style", "fissure") == "tuyau"; }
    /// It runs up and down (taller than wide).
    bool upright() const { return box.h > box.w; }

private:
    mechart::Look look_;
    camo::Hint hint_;  // display only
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
    /// Les passages cachés: camouflaged, it shows once its form is at it (display only, Camouflage.h).
    void update(GameWorld& w, float dt) override;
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
    camo::Hint hint_;  // display only
};

/// A gutter (« om_gouttiere »): no wall and no floor for anybody — a line across its rectangle that carries the Boule
/// form alone. « style » "pente": from the bottom of one side to the top of the other (« flip »: it rises to the left),
/// a level length at each end; "looping": along its bottom, once around a ring as tall as it, and on; "quart" (les
/// parcours): a quarter pipe, along its bottom then up a quarter of a ring to its right side (« flip »: its left one),
/// which throws her straight up and takes her back when she falls onto it. Her speed follows her weight along it
/// (Player::stepRail): a slope is climbed with momentum or rolled back down, a ring is gone around only by a Boule
/// launched fast enough. « vitesse_min » (px/s, a ring only; 0: none): a Boule that came into the ring slower than
/// this lets go of it in its upper half and falls. To Nova and the other forms it is a backdrop they walk through
/// (nothing to stand on, nothing to be caught in). Keep its rectangle free of walls.
class GutterEntity : public LevelEntity, public outremonde::Rail {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    /// Les passages cachés: camouflaged, it is not drawn until a Boule rides it (display only).
    void update(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    bool loop() const { return loop_; }
    bool quarter() const { return quarter_; }
    /// « vitesse_min »: the speed a Boule must have come into the ring with to hold on over its top (px/s; 0: none).
    float holdSpeed() const { return hold_; }
    /// The share of her weight that holds a Boule `s` px along it at `v` px/s: false, a ring's upper half lets her go.
    bool holds(const PlayerConfig& boule, float s, float v) const;
    float length() const override { return len_; }
    Vec2 at(float s) const override;
    Vec2 tangent(float s) const override;
    uint32_t railKey() const override { return key_; }
    /// The speed a Boule needs at the foot of this ring to go around it without pushing (px/s); 0: a slope.
    float ringSpeed(const PlayerConfig& boule, const outremonde::Reglages& r = outremonde::reglagesOrigine()) const;
    /// How much it shows as a way (display): 0 for Nova and the other forms, 1 for the Boule.
    float shown() const { return shown_; }

private:
    int segment(float s) const;
    std::vector<Vec2> pts_;     // the line of her centre
    std::vector<float> along_;  // px from its start to each point
    float len_ = 0.0f, ring_ = 0.0f;
    float foot_ = 0.0f, hub_ = 0.0f;  // her centre's height at the ring's foot, and its centre's (y)
    float hold_ = 0.0f;
    bool loop_ = false, quarter_ = false;
    uint32_t key_ = 0;
    float shown_ = 0.0f;  // display: 0 (she is not the Boule: a faint line, set back) .. 1 (her way, lit)
};

/// A flap (« om_battant »): a wall for everybody. A Boule that comes at it at kFlapSpeed or more pushes it open and
/// goes through; it falls shut behind her — once nobody (a player, a creature, a pushed block) is in its way: it never
/// shuts on anyone. A companion has no body: a flap shut on it holds nothing back (Compagnons.cpp, eye()).
class FlapEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    /// Les passages cachés: camouflaged, it shows once its form is at it (display only, Camouflage.h).
    void update(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    void digest(std::vector<float>& out) const override {
        out.push_back(open_ ? 1.0f : 0.0f);
        out.push_back(hold_);
    }
    bool open() const { return open_; }

private:
    bool clear(GameWorld& w) const;
    uint32_t collider_ = 0;
    bool open_ = false;
    float hold_ = 0.0f;   // s it stays open with nobody in it
    float swing_ = 0.0f;  // display: 0 shut .. 1 pushed flat
    float side_ = 1.0f;   // display: the way it was pushed
    mechart::Look look_;
    camo::Hint hint_;  // display only
};

/// A grate (« om_grille »): iron bars from its top down, solid for everybody but the Ombre form, which slips through.
class GrilleEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    /// Les passages cachés: camouflaged, it shows once its form is at it (display only, Camouflage.h).
    void update(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;

private:
    mechart::Look look_;
    camo::Hint hint_;  // display only
};

/// A dust cloud (« om_poussiere »): a wall for everybody; the Hélico's rotor, lifting her within kHelicoBlow px of it
/// for kHelicoBlowTime s, blows it away for the rest of the visit.
class PoussiereEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    /// Les passages cachés: camouflaged, it shows once its form is at it (display only, Camouflage.h).
    void update(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    void digest(std::vector<float>& out) const override { out.push_back(blow_), out.push_back(gone_ ? 1.0f : 0.0f); }
    bool gone() const { return gone_; }

private:
    mechart::Look look_;
    uint32_t collider_ = 0;
    float blow_ = 0.0f;  // s the rotor has worked at it
    float blowTime_ = outremonde::kHelicoBlowTime;  // the visit's (display: how thin it shows)
    bool gone_ = false;
    camo::Hint hint_;  // display only
};

namespace outremonde {
/// What only a form passes (crevice, wire, soft_earth, om_gouttiere, om_battant, om_grille, om_poussiere): L'Outremonde's own objects, as ObjetsMonde's — never in the
/// editor's list, so no level of a player holds one (a game of the same rules that does not know them would play another world).
void declarerFormes(std::map<std::string, EntityFactory::Creator>& registry);
}  // namespace outremonde

}  // namespace cosmic
