#pragma once

// Internal to the clockwork objects (ClockworkBase/Machines/Time/Nature.cpp): carrying the bodies, the shapes of the
// sprite sheets (tools/assetgen/characters/clockwork.py writes them), small helpers.

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include "engine/core/DetMath.h"
#include "engine/rendering/Renderer.h"
#include "game/gameplay/Clockwork.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/ClockworkEntities.h"

namespace cosmic::clockwork {

/// 3x² − 2x³ on [0, 1] (a smooth start and stop; only sums and products: the same everywhere).
inline float smooth(float x) {
    x = std::clamp(x, 0.0f, 1.0f);
    return x * x * (3.0f - 2.0f * x);
}
/// `t` modulo `m` in [0, m).
inline float wrap(float t, float m) {
    if (m <= 0.0f) return 0.0f;
    float r = std::fmod(t, m);
    return r < 0.0f ? r + m : r;
}

/// The row height of each sheet (one row per world).
inline float sheetRow(const std::string& type) {
    if (type == "gear") return 64.0f;
    if (type == "winding_key" || type == "bud" || type == "nova_echo" || type == "rising_rubble") return 24.0f;
    if (type == "time_field" || type == "thorn_wall" || type == "frozen_hourglass" || type == "time_loop" || type == "suspended_second") return 32.0f;
    if (type == "pressure_plate" || type == "suspended_page") return 8.0f;
    if (type == "hour_clock") return 48.0f;
    return 16.0f;
}

/// Draws the part `src` (x, y within the row of the entity's world, w, h) of a sheet at `dst`.
void drawPart(RenderContext& ctx, const Texture& sheet, int world, float row, Rect src, const Rect& dst, Color tint = Color::white(),
              float angleDeg = 0.0f, const Vec2* pivot = nullptr, bool flip = false);

/// Carries the bodies standing on `collider` by `d` (horizontally against the walls, vertically exactly, as the moving
/// platforms do), lifts those it rises into from below (their feet within its top), and — `pushSides`, a solid one —
/// pushes aside those it moves into (never into a wall: the move stops there). The enemies standing on it too.
void carryRiders(GameWorld& w, std::vector<ClockBody>& bodies, uint32_t collider, Vec2 d, bool pushSides);

/// A moving surface (a gear's crown, a hand): keeps a pad (a one-way collider) under each body over it; a body riding
/// it is moved as the surface moves under its feet (`moveOf`: how far the point of the surface under `p` moves at this
/// step), stays on it (snapped to its height), slides down it steeper than `slideFrom` degrees and falls off it
/// steeper than `dropFrom`. Never into a solid: a body the surface would lift into one is let go.
void rideSurface(GameWorld& w, std::vector<ClockBody>& bodies, SurfacePads& pads, const std::function<bool(float, float&, float&)>& surfaceAt,
                 const std::function<Vec2(Vec2)>& moveOf, float slideFrom, float dropFrom, float dt);

/// The point `p` turned by `deg` degrees (clockwise on screen) about `c`.
inline Vec2 turned(Vec2 p, Vec2 c, float deg) {
    const float a = degToRad(deg);
    const float cs = dmath::cos(a), sn = dmath::sin(a);
    const Vec2 r = p - c;
    return {c.x + r.x * cs - r.y * sn, c.y + r.x * sn + r.y * cs};
}

/// Sends `action` to every target of a list (« a, b@3-5 »), from `source` (a passage it closes waits on its side).
void actOn(GameWorld& w, const std::vector<std::string>& targets, const std::string& action, const std::string& source);

/// A small dial (the loop's, the metronome's): a ring and its ticks, `k` of it lit (0..1).
void drawDial(RenderContext& ctx, Vec2 c, float r, Color rim, Color lit, float k, float handDeg);

}  // namespace cosmic::clockwork
