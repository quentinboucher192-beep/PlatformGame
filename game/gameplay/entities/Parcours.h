#pragma once
// Les parcours (docs/LEVEL_FORMAT.md « Surface rebondissante », docs/OUTREMONDE.md « Les parcours de la Boule »): the
// tilted bounce surface (« bounce_slope »), and how each form of Nova takes a bounce and a boost (surfaceFeel, shared
// with the boost pads, MechanicEntities.cpp). Their rules run in fixedUpdate, before the players move (simulation);
// their looks are display only (sprites/objects/parcours.png, tools/assetgen/environment/parcours_art.py).

#include <array>

#include "engine/core/Math.h"
#include "game/gameplay/Entity.h"
#include "game/outremonde/Formes.h"

namespace cosmic {

class Player;

/// How a form takes what throws it. `bounce` multiplies the restitution of a bounce surface, `lift` its minimal bounce,
/// `boost` the speed a boost pad gives. Nova (and every player of the campaign, who owns no form): 1, 1, 1 for a pad,
/// a « simple bounce » (0.75 of the restitution) on a surface. The Boule gives back all its momentum (that is its
/// game); the Ressort a little more than it got; the Mini, light, is sent higher; the Géante, heavy, keeps half of it
/// and is thrown less far; the Foreuse, a machine, even less; the Hélico, held by its rotor, a little.
struct SurfaceFeel {
    float bounce = 1.0f;
    float lift = 1.0f;
    float boost = 1.0f;
};
SurfaceFeel surfaceFeel(outremonde::Forme f);

/// The geometry of a tilted bounce surface: a line of `length` px through `centre`, `angle` degrees from the level (> 0:
/// its right end higher). Its normal points to its upper side (up when level).
struct BounceLine {
    Vec2 centre;
    float length = 0.0f;
    Vec2 along{1.0f, 0.0f};    // unit, from its left end to its right one
    Vec2 normal{0.0f, -1.0f};  // unit, its upper side
    static BounceLine of(const Rect& box, float angleDeg);
    /// What a body moving at `v` leaves with after a bounce off it: its speed across the line given back × `restitution`,
    /// no less than `minimum` and no more than `maximum` (px/s), the way the line faces; its speed along the line kept.
    /// The whole speed is held under `maximum`. `side`: +1 the body is on its upper side, -1 under it.
    Vec2 reflect(Vec2 v, float side, float restitution, float minimum, float maximum) const;
};

/// « bounce_slope »: a bounce surface laid at an angle (« angle », in degrees) as long as its rectangle is wide, through
/// its centre. Nothing stands on it: whoever comes at it (from above or from under, any form) bounces off, with the
/// momentum it brought: its speed across the surface given back × « restitution » (no less than « min », at most
/// « max » px/s), its speed along it kept — the faster it comes, the faster it leaves, the way the angle sends it.
/// Each form its own way (surfaceFeel). A dash, a grapple, a ground pound, a pipe, a gutter or soft earth go through it.
class BounceSlopeEntity : public LevelEntity {
public:
    using LevelEntity::LevelEntity;
    void init(GameWorld& w) override;
    void fixedUpdate(GameWorld& w, float dt) override;
    void render(RenderContext& ctx) override;
    const BounceLine& line() const { return line_; }
    /// The player's box touches the line (or crossed it since her last step): +1 / -1 the side she comes from, 0 none.
    int touching(const Player& p) const;

private:
    BounceLine line_;
    float hit_ = 0.0f;   // display: s since the last bounce (the membrane dips, then rings)
    float hitU_ = 0.0f;  // display: where along it (px from its centre)
};

}  // namespace cosmic
