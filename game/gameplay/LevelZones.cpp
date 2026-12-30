#include "game/gameplay/LevelZones.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game/gameplay/LiquidJets.h"
#include "game/levels/LevelData.h"

namespace cosmic {

namespace {

/// Squared distance from `p` to the segment [a, b] (a point when a == b): products, sums, one division.
float distSqToSegment(Vec2 p, Vec2 a, Vec2 b) {
    const Vec2 ab = b - a, ap = p - a;
    const float len = ab.x * ab.x + ab.y * ab.y;
    float t = len > 0.0f ? (ap.x * ab.x + ap.y * ab.y) / len : 0.0f;
    t = std::clamp(t, 0.0f, 1.0f);
    const Vec2 q{a.x + ab.x * t - p.x, a.y + ab.y * t - p.y};
    return q.x * q.x + q.y * q.y;
}

}  // namespace

bool LevelZones::zoned(const std::string& t) {
    return t == "enemy" || t == "moving_platform" || t == "bubble" || t == "crumble_platform" || t == "laser" || t == "damage_zone" ||
           t == "slow_zone" || t == "updraft" || t == "shard" || t == "relic" || t == "health_orb" || t == "energy_orb" ||
           t == "heart_container" || t == "geyser" || t == "crusher" || clockwork(t);  // simulation 48: the geysers
}

bool LevelZones::clockwork(const std::string& t) {
    // Horlogerie (simulation 23): every mechanism runs on the clock of its zone (a zone plays the same whenever it is reached).
    return t == "gear" || t == "pendulum" || t == "escapement" || t == "winding_key" || t == "time_field" || t == "flash_vine" || t == "bud" ||
           t == "thorn_wall" || t == "snowflake" || t == "frozen_hourglass" || t == "time_loop" || t == "nova_echo" || t == "pressure_plate" ||
           t == "rewind_stone" || t == "rising_rubble" || t == "suspended_second" || t == "suspended_page" || t == "clock_hand" ||
           t == "hour_clock";
}

std::vector<Vec2> LevelZones::routePoints(const LevelObject& o) {
    std::vector<Vec2> pts{{0.0f, 0.0f}, {o.prop<float>("dx", 128.0f), o.prop<float>("dy", 0.0f)}};
    const std::string path = o.propStr("path");
    size_t i = 0;
    while (i < path.size() && pts.size() < 18) {
        size_t end = path.find(';', i);
        if (end == std::string::npos) end = path.size();
        float x = 0.0f, y = 0.0f;
        // A stop that does not read as two numbers is skipped (the editor shows the route it keeps).
        if (std::sscanf(path.substr(i, end - i).c_str(), " %f , %f", &x, &y) == 2 && std::isfinite(x) && std::isfinite(y))
            pts.push_back({std::clamp(x, -4000.0f, 4000.0f), std::clamp(y, -4000.0f, 4000.0f)});
        i = end + 1;
    }
    return pts;
}

void LevelZones::setRouteStop(LevelObject& o, int k, Vec2 d) {
    if (k == 1) {
        o.props["dx"] = d.x;
        o.props["dy"] = d.y;
        return;
    }
    std::vector<Vec2> pts = routePoints(o);
    if (k < 2 || k >= static_cast<int>(pts.size())) return;
    pts[static_cast<size_t>(k)] = d;
    std::string path;
    for (size_t i = 2; i < pts.size(); ++i)
        path += (i > 2 ? "; " : "") + std::to_string(std::lround(pts[i].x)) + "," + std::to_string(std::lround(pts[i].y));
    o.props["path"] = path;
}

Rect LevelZones::reach(const LevelObject& o) {
    Rect r = o.rect;
    if (o.type == "moving_platform" || o.type == "bubble") {
        const float dx = o.prop<float>("dx", 128.0f), dy = o.prop<float>("dy", 0.0f);  // as MovingPlatformEntity::init reads them
        if (o.prop<bool>("orbit", false)) {
            const Vec2 c = o.rect.center();
            const float rx = std::abs(dx) + o.rect.w * 0.5f, ry = std::abs(dy) + o.rect.h * 0.5f;
            r = {c.x - rx, c.y - ry, 2.0f * rx, 2.0f * ry};
        } else {
            const std::vector<Vec2> pts = routePoints(o);
            for (size_t k = 1; k < pts.size(); ++k) r = r.united(o.rect.translated(pts[k]));
        }
    } else if (o.type == "geyser") {
        // Simulation 47: its whole column (LiquidJets.h).
        const GeyserSpec g = geyserSpecOf(o);
        r = r.united(geyserColumn(geyserMouth(o), g.width, g.height));
    } else if (o.type == "crusher") {
        // Simulation 49: its whole way (CrusherEntity.h).
        r = r.united(o.rect.translated({o.prop<float>("dx", 0.0f), o.prop<float>("dy", 128.0f)}));
    } else if (o.type == "liquid") {
        const LiquidSwell s = liquidSwellOf(o);  // simulation 48: up to its crests
        r = {r.x, r.y - s.amp, r.w, r.h + s.amp};
    } else if (o.type == "enemy") {
        const float patrol = std::max(0.0f, o.prop<float>("patrol", 96.0f));
        r = {r.x - patrol, r.y, r.w + 2.0f * patrol, r.h};
    } else if (o.type == "pendulum") {
        // Horlogerie: as the entities read them (ClockworkEntities.cpp).
        const float l = o.rect.h, reachX = l + o.rect.w;
        r = {o.rect.center().x - reachX, o.rect.y, 2.0f * reachX, l + o.rect.w};
    } else if (o.type == "escapement") {
        const int n = std::max(1, o.prop<int>("steps", 4));
        r = r.united(o.rect.translated({o.prop<float>("dx", 0.0f) * static_cast<float>(n), o.prop<float>("dy", -16.0f) * static_cast<float>(n)}));
    } else if (o.type == "thorn_wall") {
        r = r.united(o.rect.translated({o.prop<float>("dx", 640.0f), o.prop<float>("dy", 0.0f)}));
    } else if (o.type == "snowflake") {
        const float sway = std::abs(o.prop<float>("sway", 6.0f));
        r = r.united(o.rect.translated({0.0f, o.prop<float>("fall", 192.0f)})).expanded(sway);
    } else if (o.type == "rewind_stone") {
        r = r.united(o.rect.translated({0.0f, o.prop<float>("drop", 96.0f)}));
    } else if (o.type == "suspended_page") {
        const float d = o.prop<float>("distance", 160.0f);
        r = r.united(o.rect.translated({0.0f, o.propStr("drift", "fall") == "fly" ? -d : d}));
    } else if (o.type == "clock_hand") {
        const float l = std::max(o.prop<float>("length", 160.0f), o.prop<float>("back", 32.0f)) + 8.0f;
        const Vec2 c = o.rect.center();
        r = {c.x - l, c.y - l, 2.0f * l, 2.0f * l};
    }
    return r;
}

void LevelZones::build(const LevelData& level) {
    clear();
    // The start as GameWorld::load places it (the last player_start), the first exit, the checkpoints.
    Vec2 start{level.bounds.x + 64.0f, level.bounds.y + 64.0f};
    Vec2 exit;
    bool hasExit = false;
    struct Cp {
        Vec2 feet;
        Rect box;
        float along = 0.0f;
    };
    std::vector<Cp> cps;
    for (const LevelObject& o : level.objects) {
        if (o.type == "player_start") start = o.rect.bottomCenter();
        else if (o.type == "exit" && !hasExit) exit = o.rect.bottomCenter(), hasExit = true;
        else if (o.type == "checkpoint" && !o.prop<bool>("optional", false)) cps.push_back({o.rect.bottomCenter(), o.rect});
    }
    // Their order: along the line from the start to the exit (without an exit: to the checkpoint farthest
    // from the start); the order of the level's objects on a tie.
    Vec2 end = exit;
    if (!hasExit) {
        float best = -1.0f;
        for (const Cp& c : cps) {
            const Vec2 d = c.feet - start;
            const float dd = d.x * d.x + d.y * d.y;
            if (dd > best) best = dd, end = c.feet;
        }
    }
    const Vec2 dir = end - start;
    for (Cp& c : cps) c.along = (c.feet.x - start.x) * dir.x + (c.feet.y - start.y) * dir.y;
    std::stable_sort(cps.begin(), cps.end(), [](const Cp& a, const Cp& b) { return a.along < b.along; });
    route.push_back(start);
    for (const Cp& c : cps) route.push_back(c.feet);
    if (hasExit) route.push_back(exit);
    zones.resize(cps.size() + 1);
    for (size_t k = 0; k < cps.size(); ++k) zones[k + 1].anchors.push_back(cps[k].box);
    zones[0].awake = true;  // the start: awake from the first step, as the whole level was before
    asleep_ = static_cast<int>(zones.size()) - 1;
}

int LevelZones::zoneOf(Vec2 p) const {
    if (zones.empty()) return -1;
    int best = 0;
    float bestD = 0.0f;
    for (size_t k = 0; k < zones.size(); ++k) {
        const Vec2 a = route[k], b = k + 1 < route.size() ? route[k + 1] : route[k];
        const float d = distSqToSegment(p, a, b);
        // A tie (a place right at a checkpoint) goes to the zone it opens.
        if (k == 0 || d <= bestD) {
            best = static_cast<int>(k);
            bestD = d;
        }
    }
    return best;
}

void LevelZones::wake(int zone, float now) {
    if (zone < 0 || zone >= count()) return;
    Zone& z = zones[static_cast<size_t>(zone)];
    if (z.awake) return;
    z.awake = true;
    z.wokeAt = now;
    --asleep_;
}

bool LevelZones::wakeNear(Vec2 centre, float now) {
    if (asleep_ <= 0) return false;
    const Rect area{centre.x - kWakeHalfWidth, centre.y - kWakeHalfHeight, 2.0f * kWakeHalfWidth, 2.0f * kWakeHalfHeight};
    bool any = false;
    for (size_t k = 0; k < zones.size(); ++k) {
        if (zones[k].awake) continue;
        for (const Rect& a : zones[k].anchors)
            if (a.intersects(area)) {
                wake(static_cast<int>(k), now);
                any = true;
                break;
            }
    }
    return any;
}

}  // namespace cosmic
