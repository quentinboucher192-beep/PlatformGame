#pragma once

#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

#include "engine/core/Math.h"

namespace cosmic {

enum class ColliderKind { Solid, OneWay };

/// Collider tags (bit flags) used by gameplay rules.
namespace ColliderTag {
constexpr uint32_t None = 0;
constexpr uint32_t Phase = 1u << 0;      // passable by the teleport power
constexpr uint32_t Breakable = 1u << 1;  // destroyed by dash
constexpr uint32_t Crumble = 1u << 2;    // crumbling platform
constexpr uint32_t Moving = 1u << 3;     // moving platform (carries bodies)
constexpr uint32_t Door = 1u << 4;
constexpr uint32_t Gate = 1u << 5;       // power gate
constexpr uint32_t Bounce = 1u << 6;
constexpr uint32_t EnemyOnly = 1u << 7;  // invisible wall for enemies only
constexpr uint32_t ShieldPass = 1u << 8; // plasma curtain: passable while the shield is active
/// 2.62: the body of a player of a team, solid for the other players only (never for the
/// enemies, the shots or the rays).
constexpr uint32_t Teammate = 1u << 9;
/// 2.183: a wall whose sides give no grip (« Accrochable sur les côtés » unchecked): no wall slide, no wall jump.
constexpr uint32_t NoGrip = 1u << 10;
/// 2.186: a hit block: a head that strikes it from below hits it (Player::moveAndCollide -> powerHit "bump").
constexpr uint32_t Bumpable = 1u << 11;
/// L'Outremonde, étape 3 (game/outremonde/Formes.h): a crack one tile wide, solid for everything but the Mini form.
constexpr uint32_t MiniPass = 1u << 12;
/// A wire: it only carries a light body (MoveOptions::light, the Mini form); nothing else ever meets it.
constexpr uint32_t LightOnly = 1u << 13;
/// Soft earth: solid for everything but the Foreuse form, which digs it (SoftEarthEntity).
constexpr uint32_t Soft = 1u << 14;
/// A grate (om_grille): solid for everything but the Ombre form, which slips between its bars.
constexpr uint32_t ShadowPass = 1u << 15;
}  // namespace ColliderTag

struct Collider {
    uint32_t id = 0;
    Rect box;
    ColliderKind kind = ColliderKind::Solid;
    uint32_t tags = 0;
    bool enabled = true;
    bool dynamic = false;
    Vec2 velocity;  // world px / s, for moving platforms
    void* owner = nullptr;
    float friction = 1.0f;  // surface grip (1 = normal, ice < 1)
};

struct MoveOptions {
    bool dropThrough = false;   // fall through one-way platforms
    uint32_t ignoreTags = 0;    // colliders with any of these tags are ignored
    bool isEnemy = false;       // enemies collide with EnemyOnly walls
    bool light = false;         // a light body: the wires (ColliderTag::LightOnly) carry it
};

struct MoveResult {
    bool hitLeft = false;
    bool hitRight = false;
    bool hitTop = false;
    bool hitBottom = false;
    uint32_t groundId = 0;
    uint32_t wallId = 0;
    uint32_t ceilingId = 0;
};

/// Axis-aligned collision world for the level: static solids in a uniform grid,
/// dynamic solids (moving platforms) checked linearly.
class PhysicsWorld {
public:
    static constexpr float kCellSize = 64.0f;

    void clear();
    uint32_t add(const Rect& box, ColliderKind kind, uint32_t tags = 0, void* owner = nullptr, bool dynamic = false);
    void remove(uint32_t id);
    Collider* get(uint32_t id);
    const Collider* get(uint32_t id) const;
    void setEnabled(uint32_t id, bool enabled);
    /// Moves a dynamic collider (moving platforms); `velocity` is stored for carrying.
    void setDynamicBox(uint32_t id, const Rect& box, Vec2 velocity);

    /// Moves `box` by `delta`, resolving collisions axis by axis.
    MoveResult move(Rect& box, Vec2 delta, const MoveOptions& opt = {}) const;

    bool overlapsSolid(const Rect& box, const MoveOptions& opt = {}) const;
    /// First solid overlapping `box` (or nullptr).
    const Collider* firstSolid(const Rect& box, const MoveOptions& opt = {}) const;
    /// Ground probe: collider directly under `box` (1 px), including one-way platforms.
    const Collider* groundBelow(const Rect& box, const MoveOptions& opt = {}) const;
    /// Raycast against solids. Returns hit fraction in [0, 1].
    std::optional<float> raycast(Vec2 from, Vec2 to, bool includeOneWay = false, uint32_t ignoreTags = 0) const;
    bool lineOfSight(Vec2 a, Vec2 b) const { return !raycast(a, b).has_value(); }

    template <typename F>
    void forEachIn(const Rect& area, F&& fn) const {
        std::vector<uint32_t> found;
        query(area, found);
        for (uint32_t idx : found) fn(colliders_[idx]);
    }

    const std::vector<Collider>& colliders() const { return colliders_; }

private:
    void query(const Rect& area, std::vector<uint32_t>& out) const;
    bool ignored(const Collider& c, const MoveOptions& opt) const;
    int64_t cellKey(int cx, int cy) const { return (static_cast<int64_t>(cx) << 32) ^ static_cast<uint32_t>(cy); }
    void insertGrid(uint32_t index);
    void removeGrid(uint32_t index);

    std::vector<Collider> colliders_;  // index = id - 1 (ids are never reused until clear)
    std::vector<uint32_t> dynamic_;
    std::unordered_map<int64_t, std::vector<uint32_t>> grid_;
    mutable std::vector<uint32_t> scratch_;
    mutable std::vector<uint32_t> stamp_;
    mutable uint32_t queryStamp_ = 0;
};

}  // namespace cosmic
