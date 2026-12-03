#include "tools/tas/Features.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

#include "engine/physics/Collision.h"
#include "engine/physics/PhysicsWorld.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/player/Player.h"
#include "game/powers/Power.h"
#include "tools/tas/Course.h"

namespace cosmic::tas {

namespace {

float clampf(float v, float lim) { return std::isfinite(v) ? std::clamp(v, -lim, lim) : 0.0f; }

}  // namespace

ValueFeatures::ValueFeatures(const Course& course, const GameWorld& reference) : course_(course) {
    for (const Collider& c : reference.physics().colliders())
        if ((c.tags & ColliderTag::Moving) && c.dynamic) platforms_.push_back(c.id);
    const auto& wps = course.waypoints();
    float start = 0.0f;
    for (int end : course.sectionEnds()) {
        const float e = end >= 0 && end < static_cast<int>(wps.size()) ? wps[static_cast<size_t>(end)].cumulative : course.length();
        sectionStart_.push_back(start);
        sectionEnd_.push_back(e);
        start = e;
    }
}

int ValueFeatures::extract(const GameWorld& w, const Progress& p, float* out) const {
    std::fill(out, out + kFeatureCount, 0.0f);
    const Player& pl = w.player();
    const auto& wps = course_.waypoints();
    const int n = static_cast<int>(wps.size());
    const float len = std::max(1.0f, course_.length());
    const Vec2 feet = pl.feet(), center = pl.center();
    int k = 0;
    // Where she is on the way.
    out[k++] = std::clamp(p.potential / len, -0.5f, 1.5f);
    out[k++] = clampf((len - p.potential) / 1000.0f, 50.0f);
    float toNext = 0.0f;
    if (p.waypoint < n) toNext = std::max(0.0f, wps[static_cast<size_t>(p.waypoint)].cumulative - p.potential);
    out[k++] = clampf(toNext / 1000.0f, 20.0f);
    int section = 0;
    for (int end : course_.sectionEnds())
        if (p.waypoint > end) ++section;
    const int sections = static_cast<int>(sectionStart_.size());
    section = std::clamp(section, 0, std::max(0, sections - 1));
    out[k++] = sections > 0 ? static_cast<float>(section) / static_cast<float>(sections) : 0.0f;
    if (sections > 0) {
        const float a = sectionStart_[static_cast<size_t>(section)], b = sectionEnd_[static_cast<size_t>(section)];
        out[k] = std::clamp((p.potential - a) / std::max(1.0f, b - a), -0.5f, 1.5f);
        out[k + 1] = clampf((b - p.potential) / 1000.0f, 20.0f);
    }
    k += 2;
    if (p.waypoint < n) {
        const Vec2 d = wps[static_cast<size_t>(p.waypoint)].feet - feet;
        out[k] = clampf(d.x / 1000.0f, 4.0f);
        out[k + 1] = clampf(d.y / 1000.0f, 4.0f);
    }
    k += 2;
    if (n > 0) {
        const Vec2 d = wps.back().feet - feet;
        out[k] = clampf(d.x / 1000.0f, 8.0f);
        out[k + 1] = clampf(d.y / 1000.0f, 8.0f);
    }
    k += 2;
    out[k++] = n > 0 ? static_cast<float>(std::min(p.waypoint, n)) / static_cast<float>(n) : 0.0f;
    out[k++] = clampf(p.clock / 100.0f, 100.0f);

    // Her body.
    const Player::Motion m = pl.motion();
    out[k++] = clampf(pl.vel.x / 600.0f, 8.0f);
    out[k++] = clampf(pl.vel.y / 600.0f, 8.0f);
    out[k++] = clampf(pl.vel.length() / 600.0f, 8.0f);
    out[k++] = pl.grounded() ? 1.0f : 0.0f;
    out[k++] = pl.dashing() ? 1.0f : 0.0f;
    out[k++] = static_cast<float>(std::clamp(m.wallDir, -1, 1));
    out[k++] = pl.onLadder || pl.inWater ? 1.0f : 0.0f;
    out[k++] = pl.state() == PlayerState::Slide || pl.state() == PlayerState::Crouch || m.crouchBox ? 1.0f : 0.0f;
    out[k++] = static_cast<float>(pl.airJumpsLeft()) / static_cast<float>(std::max(1, pl.airJumpCount()));
    out[k++] = static_cast<float>(std::clamp(pl.airJumpsLeft(), 0, 6)) / 3.0f;
    out[k++] = pl.config().maxEnergy > 0.0f ? std::clamp(pl.energy / pl.config().maxEnergy, 0.0f, 2.0f) : 0.0f;
    out[k++] = static_cast<float>(std::max(0, pl.health)) / static_cast<float>(std::max(1, pl.maxHealth()));
    out[k++] = pl.facing < 0.0f ? -1.0f : 1.0f;
    out[k++] = m.coyote > 0.0f ? 1.0f : 0.0f;

    // Her powers.
    int ready = 0;
    std::array<float, 8> bins{};
    for (const auto& pw : pl.powers()) {
        const bool r = pw->ready(pl);
        ready += r ? 1 : 0;
        uint32_t h = 2166136261u;
        for (char c : pw->id()) h = (h ^ static_cast<uint8_t>(c)) * 16777619u;
        float& b = bins[h % 8u];
        b = std::max(b, r ? 1.0f : 0.5f);
    }
    const int powers = static_cast<int>(pl.powers().size());
    out[k++] = static_cast<float>(powers) / 4.0f;
    out[k++] = static_cast<float>(ready) / static_cast<float>(std::max(1, powers));
    for (float b : bins) out[k++] = b;

    // The world.
    out[k++] = static_cast<float>(p.milestones) / 10.0f;
    out[k++] = p.bosses / 4.0f;
    out[k++] = static_cast<float>(p.enemiesLeft) / 10.0f;
    out[k++] = p.fighting ? 1.0f : 0.0f;
    out[k++] = p.offer ? 1.0f : 0.0f;

    // The rays to the solids around her (one query of the physics, read only).
    {
        std::array<Vec2, kRays> dir{};
        std::array<float, kRays> hit{};
        for (int r = 0; r < kRays; ++r) {
            const float a = 6.28318530718f * static_cast<float>(r) / static_cast<float>(kRays);
            dir[static_cast<size_t>(r)] = {std::cos(a), std::sin(a)};
            hit[static_cast<size_t>(r)] = 1.0f;
        }
        const Rect area{center.x - kRayLength, center.y - kRayLength, 2.0f * kRayLength, 2.0f * kRayLength};
        w.physics().forEachIn(area, [&](const Collider& c) {
            if (!c.enabled || (c.tags & (ColliderTag::EnemyOnly | ColliderTag::Teammate))) return;
            for (int r = 0; r < kRays; ++r) {
                const Vec2 d = dir[static_cast<size_t>(r)];
                if (c.kind == ColliderKind::OneWay && d.y < 0.1f) continue;  // (a one-way platform stops her only from above)
                float t = 1.0f;
                if (Collision::segmentIntersectsRect(center, center + d * kRayLength, c.box, &t)) hit[static_cast<size_t>(r)] = std::min(hit[static_cast<size_t>(r)], std::clamp(t, 0.0f, 1.0f));
            }
        });
        for (float h : hit) out[k++] = h;
    }

    // The nearest enemies.
    {
        struct Near {
            float d2;
            Vec2 off;
            float hp;
        };
        std::array<Near, kEnemies> best{};
        int found = 0, count = 0;
        const float r2 = kEnemyRadius * kEnemyRadius;
        for (const auto& e : w.enemies()) {
            if (!e || !e->alive()) continue;
            const Vec2 off = e->box.center() - center;
            const float d2 = off.lengthSq();
            if (!(d2 <= r2)) continue;
            ++count;
            const Near x{d2, off, e->hpRatio()};
            // (insertion in the few nearest, the nearest first; ties by the order of the level's enemies)
            int at = found < kEnemies ? found : kEnemies;
            while (at > 0 && best[static_cast<size_t>(at - 1)].d2 > d2) --at;
            if (at >= kEnemies) continue;
            for (int j = std::min(found, kEnemies - 1); j > at; --j) best[static_cast<size_t>(j)] = best[static_cast<size_t>(j - 1)];
            best[static_cast<size_t>(at)] = x;
            found = std::min(kEnemies, found + 1);
        }
        for (int j = 0; j < kEnemies; ++j) {
            if (j < found) {
                const Near& x = best[static_cast<size_t>(j)];
                out[k] = x.off.x / kEnemyRadius;
                out[k + 1] = x.off.y / kEnemyRadius;
                out[k + 2] = std::clamp(x.hp, 0.0f, 1.0f);
                out[k + 3] = 1.0f;
            }
            k += 4;
        }
        out[k++] = static_cast<float>(std::min(count, 32)) / 8.0f;
    }

    // The nearest moving platforms: where they are from her and how they move (their phase).
    {
        struct Near {
            float d2;
            Vec2 off, vel;
        };
        std::array<Near, kPlatforms> best{};
        int found = 0;
        const float r2 = kPlatformRadius * kPlatformRadius;
        for (uint32_t id : platforms_) {
            const Collider* c = w.physics().get(id);
            if (!c || !c->enabled) continue;
            const Vec2 off = c->box.center() - center;
            const float d2 = off.lengthSq();
            if (!(d2 <= r2)) continue;
            int at = found < kPlatforms ? found : kPlatforms;
            while (at > 0 && best[static_cast<size_t>(at - 1)].d2 > d2) --at;
            if (at >= kPlatforms) continue;
            for (int j = std::min(found, kPlatforms - 1); j > at; --j) best[static_cast<size_t>(j)] = best[static_cast<size_t>(j - 1)];
            best[static_cast<size_t>(at)] = Near{d2, off, c->velocity};
            found = std::min(kPlatforms, found + 1);
        }
        for (int j = 0; j < kPlatforms; ++j) {
            if (j < found) {
                const Near& x = best[static_cast<size_t>(j)];
                out[k] = x.off.x / kPlatformRadius;
                out[k + 1] = x.off.y / kPlatformRadius;
                out[k + 2] = clampf(x.vel.x / 300.0f, 8.0f);
                out[k + 3] = clampf(x.vel.y / 300.0f, 8.0f);
                out[k + 4] = 1.0f;
            }
            k += 5;
        }
    }
    return k;
}

}  // namespace cosmic::tas
