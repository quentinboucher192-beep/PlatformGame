#pragma once

#include <string_view>
#include <vector>

#include "engine/core/Math.h"

namespace cosmic {

/// Lot E (2.236): the shape of an object « liquid » (prop « forme », game/levels/ObjectTypes.cpp). « bassin »: a pool
/// filling its rectangle, held by its banks (the rule of tests/test_liquid_containment.cpp); every other form is a
/// bubble floating in the air, inscribed in its rectangle, crossed from every side: one enters it, swims or burns in it
/// as in its liquid, leaves it by any edge and falls again.
enum class LiquidForm { Bassin, Bulle, Ovale, Capsule, Coussin };

/// The form of a prop's value ("bassin", "bulle", "ovale", "capsule", "coussin"; anything else: Bassin).
LiquidForm liquidForm(std::string_view name);

/// A rectangle with rounded corners whose corners are quarters of an ellipse of radii (rx, ry): a pool (no corner),
/// a round bubble (a square whose corners are half its side), an oval (an ellipse filling its rectangle), a capsule
/// (corners of half its short side), a cushion (corners of a quarter of it). Pure geometry: the simulation tests
/// overlaps with it (float arithmetic only, the same on every machine), the drawing outlines it.
struct LiquidShape {
    Rect bounds;      // the rectangle it fills (a round bubble: a square centred in the object's)
    float rx = 0.0f;  // its corners' radii (0: a plain rectangle)
    float ry = 0.0f;
    bool round() const { return rx > 0.0f && ry > 0.0f; }
    /// The rectangle its corners' centres span (bounds less the radii).
    Rect core() const { return {bounds.x + rx, bounds.y + ry, bounds.w - 2.0f * rx, bounds.h - 2.0f * ry}; }
};

/// The shape of `form` in `box`, `inset` px inside its outline (what touches it: a little inside its membrane).
LiquidShape liquidShape(const Rect& box, LiquidForm form, float inset = 0.0f);

/// Whether `r` overlaps the shape (strictly, as Rect::intersects).
bool shapeIntersects(const LiquidShape& s, const Rect& r);
/// Whether the point is inside the shape.
bool shapeContains(const LiquidShape& s, Vec2 p);
/// Its top at x: the y of its outline above x (at x out of it: the top of its corners' centres).
float shapeTopAt(const LiquidShape& s, float x);
/// Its bottom at x (likewise).
float shapeBottomAt(const LiquidShape& s, float x);

/// Its outline, clockwise (on screen) from the left end of its top, about one point every `step` px (at least 8 per corner).
std::vector<Vec2> shapeOutline(const LiquidShape& s, float step = 8.0f);

}  // namespace cosmic
