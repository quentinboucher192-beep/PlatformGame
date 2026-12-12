#include "game/enemies/BossHazards.h"

#include <algorithm>
#include <cmath>

#include "engine/core/DetMath.h"
#include "engine/physics/Collision.h"
#include "engine/resources/ResourceManager.h"
#include "game/gameplay/AttackFx.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/LiquidBody.h"

namespace cosmic {

namespace {
float smooth(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
}  // namespace

Rect BossHazards::Cloud::current() const {
    if (spread <= 0.0f || age >= spread) return area;
    float k = smooth(age / spread);
    float o = std::clamp(originX, area.x, area.right());
    float l = o - (o - area.x) * k, r = o + (area.right() - o) * k;
    return {l, area.y, r - l, area.h};
}

Vec2 BossHazards::Crack::rockAt() const {
    float k = delay > 0.0f ? std::clamp(age / delay, 0.0f, 1.0f) : 1.0f;
    float y0 = fromY + half, y1 = at.y - half;
    return {at.x, y0 + (y1 - y0) * k * k};
}

float BossHazards::Flood::level() const {
    if (age < rise) return height * smooth(age / std::max(0.05f, rise));
    if (age < rise + hold) return height;
    return height * (1.0f - smooth((age - rise - hold) / std::max(0.05f, fall)));
}

float BossHazards::Press::headY() const {
    // At rest under its housing; it sinks a little while it warns, falls (faster and faster),
    // stays down, then rises.
    const float rest = top + kHead;
    if (safe) return rest;
    if (age < warn) return rest + 6.0f * std::clamp(age / std::max(0.05f, warn), 0.0f, 1.0f);
    const float low = rest + 6.0f;
    if (age < warn + kFall) {
        const float k = (age - warn) / kFall;
        return low + (floor - low) * k * k;
    }
    if (age < warn + kFall + down) return floor;
    const float k = std::clamp((age - warn - kFall - down) / kRise, 0.0f, 1.0f);
    return floor + (rest - floor) * smooth(k);
}

float BossHazards::Belt::running() const {
    if (age < warn) return 0.0f;
    const float k = std::min(1.0f, (age - warn) / 0.25f);
    const float end = std::clamp((warn + time - age) / 0.25f, 0.0f, 1.0f);
    return std::min(k, end);
}

// ================================================================ creation

void BossHazards::addPull(const Pull& p) {
    for (auto& q : pulls_)
        if (q.owner == p.owner) {
            q = p;
            return;
        }
    pulls_.push_back(p);
}

void BossHazards::addCloud(const Cloud& c) {
    // Several at once (a breath, fireballs): the oldest of an enemy go first past a dozen.
    int mine = cloudCount(c.owner);
    if (mine >= 12)
        for (auto it = clouds_.begin(); it != clouds_.end(); ++it)
            if (it->owner == c.owner) {
                clouds_.erase(it);
                break;
            }
    clouds_.push_back(c);
}

void BossHazards::addWind(const Wind& wd) {
    for (auto& x : winds_)
        if (x.owner == wd.owner) {
            x = wd;
            return;
        }
    winds_.push_back(wd);
}

void BossHazards::addCrack(const Crack& c) {
    // A quake opens many: the oldest of an enemy go first past two dozen.
    if (crackCount(c.owner) >= 24)
        for (auto it = cracks_.begin(); it != cracks_.end(); ++it)
            if (it->owner == c.owner) {
                cracks_.erase(it);
                break;
            }
    cracks_.push_back(c);
}

void BossHazards::addRune(const Rune& r) {
    // Two dozen at most per enemy: the oldest goes first.
    if (runeCount(r.owner) >= 24)
        for (auto it = runes_.begin(); it != runes_.end(); ++it)
            if (it->owner == r.owner) {
                runes_.erase(it);
                break;
            }
    runes_.push_back(r);
}

void BossHazards::addPress(const Press& p) { presses_.push_back(p); }

void BossHazards::addMissile(const Missile& m) {
    // A dozen at most per enemy: the oldest goes first.
    if (missileCount(m.owner) >= 12)
        for (auto it = missiles_.begin(); it != missiles_.end(); ++it)
            if (it->owner == m.owner) {
                missiles_.erase(it);
                break;
            }
    missiles_.push_back(m);
}

void BossHazards::addBelt(const Belt& b) {
    belts_.erase(std::remove_if(belts_.begin(), belts_.end(),
                                [&](const Belt& o) { return o.strip.x == b.strip.x && o.strip.y == b.strip.y && o.strip.w == b.strip.w; }),
                 belts_.end());
    belts_.push_back(b);
}

void BossHazards::addSteam(const Steam& s) { steams_.push_back(s); }

void BossHazards::addIce(GameWorld& w, uint32_t owner, const Rect& area, float grip, float seconds) {
    for (auto& i : ice_)
        if (i.owner == owner) {
            i.time = std::max(i.time, seconds);
            return;
        }
    Ice ice;
    ice.owner = owner;
    ice.area = area;
    ice.time = seconds;
    grip = std::clamp(grip, 0.05f, 1.0f);
    ice.grip = grip;
    for (const Collider& c : w.physics().colliders()) {
        if (!c.enabled || c.id == 0) continue;
        if (c.kind != ColliderKind::Solid && c.kind != ColliderKind::OneWay) continue;
        // A surface of the area: its top between the arena's ceiling and a little below its floor.
        if (c.box.y < area.y || c.box.y > area.bottom() + 4.0f) continue;
        float l = std::max(c.box.x, area.x), r = std::min(c.box.right(), area.right());
        if (r - l < 8.0f) continue;
        Collider* m = w.physics().get(c.id);
        if (!m) continue;
        // 2.134: a surface another frost holds already: its own grip is the one that frost saved (it saved the frozen grip, and
        // gave it back for ever when it melted after the other: Aurorax and its echo in one wave, the Horloger's raids).
        float own = m->friction;
        for (const Ice& o : ice_)
            for (const auto& [id, f] : o.saved)
                if (id == c.id) own = f;
        ice.saved.push_back({c.id, own});
        m->friction = std::min(m->friction, grip);
        ice.tops.push_back({l, c.box.y, r - l, 4.0f});
    }
    ice_.push_back(std::move(ice));
}

void BossHazards::addFlood(const Flood& f) {
    for (auto& g : floods_)
        if (g.owner == f.owner) {
            g = f;
            return;
        }
    floods_.push_back(f);
}

void BossHazards::addWall(GameWorld& w, uint32_t owner, const Rect& rect, float seconds, float damage, float inside,
                          const std::string& look, Color color) {
    Wall wall;
    wall.look = look;
    wall.side = inside >= 0.0f ? 1.0f : -1.0f;
    wall.color = color;
    wall.owner = owner;
    wall.rect = rect;
    wall.time = seconds;
    wall.damage = damage;
    w.forEachPlayer([&](Player& p) {  // 2.62: every player of a team (alone: the only one)
        if (!p.alive() || !p.box.intersects(rect)) return;
        // Never inside a wall: Nova is put on the cage's side of it.
        float x = inside >= 0.0f ? rect.right() + 0.5f : rect.x - p.box.w - 0.5f;
        Rect moved = p.box;
        moved.x = x;
        if (!w.physics().overlapsSolid(moved, p.moveOptions())) {
            p.box = moved;
            p.prevBox.x = x;
        }
    });
    wall.collider = w.physics().add(rect, ColliderKind::Solid);
    walls_.push_back(wall);
}

// ================================================================= removal

void BossHazards::restore(GameWorld& w, Ice& ice) {
    // Back to each surface's own grip (in reverse: overlapping frosts unwind cleanly).
    // 2.134: unless another frost still holds it — then its grip, the surface's own once the last one melts (whatever order
    // they melt in).
    ice.time = std::min(ice.time, 0.0f);  // melted: no longer one that holds a surface
    for (auto it = ice.saved.rbegin(); it != ice.saved.rend(); ++it) {
        Collider* c = w.physics().get(it->first);
        if (!c) continue;
        float grip = it->second;
        for (const Ice& o : ice_)
            if (&o != &ice && o.time > 0.0f)
                for (const auto& [id, f] : o.saved)
                    if (id == it->first) grip = std::min(grip, o.grip);
        c->friction = grip;
    }
    ice.saved.clear();
}

void BossHazards::endChannel(GameWorld& w, uint32_t owner) {
    pulls_.erase(std::remove_if(pulls_.begin(), pulls_.end(), [&](const Pull& p) { return p.owner == owner; }), pulls_.end());
    winds_.erase(std::remove_if(winds_.begin(), winds_.end(), [&](const Wind& x) { return x.owner == owner; }), winds_.end());
    walls_.erase(std::remove_if(walls_.begin(), walls_.end(),
                                [&](const Wall& wl) {
                                    if (wl.owner != owner) return false;
                                    w.physics().remove(wl.collider);
                                    return true;
                                }),
                 walls_.end());
}

void BossHazards::removeOwner(GameWorld& w, uint32_t owner) {
    if (empty()) return;
    endChannel(w, owner);
    for (auto it = ice_.rbegin(); it != ice_.rend(); ++it)
        if (it->owner == owner) restore(w, *it);
    ice_.erase(std::remove_if(ice_.begin(), ice_.end(), [&](const Ice& i) { return i.owner == owner; }), ice_.end());
    floods_.erase(std::remove_if(floods_.begin(), floods_.end(), [&](const Flood& f) { return f.owner == owner; }), floods_.end());
    clouds_.erase(std::remove_if(clouds_.begin(), clouds_.end(), [&](const Cloud& c) { return c.owner == owner; }), clouds_.end());
    cracks_.erase(std::remove_if(cracks_.begin(), cracks_.end(), [&](const Crack& c) { return c.owner == owner; }), cracks_.end());
    runes_.erase(std::remove_if(runes_.begin(), runes_.end(), [&](const Rune& r) { return r.owner == owner; }), runes_.end());
    presses_.erase(std::remove_if(presses_.begin(), presses_.end(), [&](const Press& p) { return p.owner == owner; }), presses_.end());
    missiles_.erase(std::remove_if(missiles_.begin(), missiles_.end(), [&](const Missile& m) { return m.owner == owner; }), missiles_.end());
    belts_.erase(std::remove_if(belts_.begin(), belts_.end(), [&](const Belt& b) { return b.owner == owner; }), belts_.end());
    steams_.erase(std::remove_if(steams_.begin(), steams_.end(), [&](const Steam& s) { return s.owner == owner; }), steams_.end());
}

void BossHazards::clear(GameWorld& w) {
    for (auto it = ice_.rbegin(); it != ice_.rend(); ++it) restore(w, *it);
    for (const Wall& wl : walls_) w.physics().remove(wl.collider);
    pulls_.clear();
    ice_.clear();
    floods_.clear();
    walls_.clear();
    clouds_.clear();
    winds_.clear();
    cracks_.clear();
    runes_.clear();
    presses_.clear();
    missiles_.clear();
    belts_.clear();
    steams_.clear();
    trails_.clear();
    trailTick_ = 0.0f;
}

bool BossHazards::hasIce(uint32_t owner) const {
    return std::any_of(ice_.begin(), ice_.end(), [&](const Ice& i) { return i.owner == owner; });
}
bool BossHazards::hasFlood(uint32_t owner) const {
    return std::any_of(floods_.begin(), floods_.end(), [&](const Flood& f) { return f.owner == owner; });
}
bool BossHazards::hasPull(uint32_t owner) const {
    return std::any_of(pulls_.begin(), pulls_.end(), [&](const Pull& p) { return p.owner == owner; });
}
bool BossHazards::hasWind(uint32_t owner) const {
    return std::any_of(winds_.begin(), winds_.end(), [&](const Wind& x) { return x.owner == owner; });
}
int BossHazards::cloudCount(uint32_t owner) const {
    return static_cast<int>(std::count_if(clouds_.begin(), clouds_.end(), [&](const Cloud& c) { return c.owner == owner; }));
}
int BossHazards::crackCount(uint32_t owner) const {
    return static_cast<int>(std::count_if(cracks_.begin(), cracks_.end(), [&](const Crack& c) { return c.owner == owner; }));
}
int BossHazards::runeCount(uint32_t owner) const {
    return static_cast<int>(std::count_if(runes_.begin(), runes_.end(), [&](const Rune& r) { return r.owner == owner; }));
}
int BossHazards::pressCount(uint32_t owner) const {
    return static_cast<int>(std::count_if(presses_.begin(), presses_.end(), [&](const Press& p) { return p.owner == owner; }));
}
int BossHazards::missileCount(uint32_t owner) const {
    return static_cast<int>(std::count_if(missiles_.begin(), missiles_.end(), [&](const Missile& m) { return m.owner == owner; }));
}
bool BossHazards::beltsRunning(uint32_t owner) const {
    return std::any_of(belts_.begin(), belts_.end(), [&](const Belt& b) { return b.owner == owner; });
}
const BossHazards::Belt* BossHazards::beltOn(const Rect& strip) const {
    for (const Belt& b : belts_)
        if (std::abs(b.strip.x - strip.x) < 1.0f && std::abs(b.strip.y - strip.y) < 1.0f && std::abs(b.strip.w - strip.w) < 1.0f) return &b;
    return nullptr;
}

// ================================================================= stepping

void BossHazards::fixedUpdate(GameWorld& w, float dt) {
    if (empty()) return;
    // 2.62: every player in play (alone: the only one), each exposed or not as at the start of
    // the step (whatever happens to it during the step, as it always was).
    bool exposedAt[GameWorld::kMaxTeam] = {};
    w.forEachPlayer([&](Player& p) {
        exposedAt[w.currentPlayer()] = p.alive() && !p.respawning() && w.state() == WorldState::Playing;
    });
    auto exposed = [&]() { return exposedAt[w.currentPlayer()]; };
    if (!trails_.empty()) stepTrails(w, dt);  // the enemy shots' trails (EnemyProjectiles.cpp)

    // Pulls: Nova drifts toward the centre (outside her own movement, so her controls stay
    // whole: running the other way always wins).
    for (Pull& pl : pulls_) {
        GameWorld::FloorScope reach(w, w.enemyFloor(pl.owner));  // raid « L'Horloger »: only the players of its owner's floor
        pl.age += dt;
        pl.time -= dt;
        w.forEachPlayer([&](Player& p) {
            if (!exposed()) return;
            Vec2 d = pl.center - p.center();
            float dist = d.length();
            if (dist > 1.0f && dist < pl.range) {
                float k = 0.5f + 0.5f * (1.0f - dist / pl.range);
                Vec2 drift = d / dist * (pl.speed * k);
                if (p.grounded()) drift.y = 0.0f;
                else drift.y = std::clamp(drift.y, -pl.speed * 0.6f, pl.speed * 0.6f);
                w.physics().move(p.box, drift * dt, p.moveOptions());
            }
            if (pl.core > 0.0f && pl.damage > 0.0f && Collision::circleIntersectsRect(pl.center, pl.core, p.box)) {
                DamageInfo dmg;
                dmg.amount = pl.damage;
                dmg.type = DamageType::Contact;
                dmg.lasting = true;  // 2.142.2: a pull's core (no red flash)
                dmg.source = pl.center;
                dmg.knockback = 240.0f;
                w.damagePlayer(dmg);
            }
        });
    }
    pulls_.erase(std::remove_if(pulls_.begin(), pulls_.end(), [](const Pull& pl) { return pl.time <= 0.0f; }), pulls_.end());

    // Frozen ground: its time, then the grip comes back.
    for (Ice& ice : ice_) {
        ice.age += dt;
        ice.time -= dt;
        if (ice.time <= 0.0f) restore(w, ice);
    }
    ice_.erase(std::remove_if(ice_.begin(), ice_.end(), [](const Ice& i) { return i.time <= 0.0f; }), ice_.end());

    // Lava tide: under its surface Nova is hurt and thrown back up.
    for (Flood& f : floods_) {
        GameWorld::FloorScope reach(w, w.enemyFloor(f.owner));  // raid « L'Horloger »: only the players of its owner's floor
        f.age += dt;
        w.forEachPlayer([&](Player& p) {
            if (!exposed() || f.level() < 2.0f) return;
            float cx = p.center().x;
            if (cx < f.left || cx > f.right) return;
            float surface = f.surfaceY();
            if (p.box.bottom() <= surface + 3.0f) return;
            DamageInfo dmg;
            dmg.amount = f.damage;
            dmg.type = DamageType::Hazard;
            dmg.lasting = true;  // 2.142.2: its tide (no red flash)
            dmg.source = {cx, p.box.bottom() + 24.0f};
            dmg.knockback = 120.0f;
            bool hurt = w.damagePlayer(dmg);
            if (p.alive() && p.vel.y > -200.0f) {
                p.launch(w, {p.vel.x * 0.5f, -390.0f}, false);
                if (hurt) w.particles().emit("fire_burst", {cx, surface}, 1.0f);
            }
        });
    }
    floods_.erase(std::remove_if(floods_.begin(), floods_.end(), [](const Flood& f) { return f.done(); }), floods_.end());

    // Walls of thorns: solid, and they prick.
    for (Wall& wl : walls_) {
        GameWorld::FloorScope reach(w, w.enemyFloor(wl.owner));  // raid « L'Horloger »: only the players of its owner's floor
        wl.age += dt;
        wl.time -= dt;
        if (wl.time <= 0.0f) {
            w.physics().remove(wl.collider);
            continue;
        }
        w.forEachPlayer([&](Player& p) {
            if (exposed() && wl.damage > 0.0f && p.box.expanded(1.5f).intersects(wl.rect)) {
                DamageInfo dmg;
                dmg.amount = wl.damage;
                dmg.type = DamageType::Contact;
                dmg.lasting = true;  // 2.142.2: its wall of thorns (no red flash)
                dmg.source = {wl.rect.center().x, p.center().y};
                dmg.knockback = 200.0f;
                w.damagePlayer(dmg);
            }
        });
    }
    walls_.erase(std::remove_if(walls_.begin(), walls_.end(), [](const Wall& wl) { return wl.time <= 0.0f; }), walls_.end());

    // The wind of the dragon's wings (2.50): Nova drifts away from it, horizontally (outside her
    // own movement: running against it still wins, a jump or a dash too).
    for (Wind& wd : winds_) {
        wd.age += dt;
        wd.time -= dt;
        w.forEachPlayer([&](Player& p) {
            if (!exposed()) return;
            Vec2 pc = p.center();
            float dist = distance(pc, wd.center);
            if (dist >= wd.range) return;
            float side = pc.x >= wd.center.x ? 1.0f : -1.0f;
            float k = (0.5f + 0.5f * (1.0f - dist / wd.range)) * std::min(1.0f, wd.age / 0.25f);
            w.physics().move(p.box, Vec2{side * wd.speed * k * dt, 0.0f}, p.moveOptions());
        });
    }
    winds_.erase(std::remove_if(winds_.begin(), winds_.end(), [](const Wind& x) { return x.time <= 0.0f; }), winds_.end());

    // Clouds of fire (2.50): they burn inside, then fade.
    for (Cloud& c : clouds_) {
        GameWorld::FloorScope reach(w, w.enemyFloor(c.owner));  // raid « L'Horloger »: only the players of its owner's floor
        c.age += dt;
        c.time -= dt;
        // Display only: smoke and flames rising from it (the effects' own random generator).
        c.emitTimer -= dt;
        if (c.emitTimer <= 0.0f && c.time > 0.3f) {
            c.emitTimer = c.ground ? 0.05f : 0.08f;
            Rect r = c.current();
            if (r.w > 2.0f) {
                Vec2 at{w.fxRng().range(r.x, r.right()), w.fxRng().range(r.y + r.h * 0.3f, r.bottom() - 2.0f)};
                // 2.53: the Kraken's ink sheds bubbles of its light, no smoke.
                // 2.56: the Phénix's ash sheds ash and a few embers.
                w.particles().emit(c.ink ? "bubbles" : (c.ash ? "ash_fall" : "fire_cloud"), at, 1.0f, {}, &c.color);
                if (w.fxRng().chance(0.35f) && !c.ink) w.particles().emit(c.ash ? "embers_rising" : "fire_smoke", at + Vec2{0.0f, -r.h * 0.3f}, 1.0f);
            }
        }
        w.forEachPlayer([&](Player& p) {
            if (!exposed() || c.damage <= 0.0f || !c.burning() || !c.current().intersects(p.box)) return;
            DamageInfo dmg;
            dmg.amount = c.damage;
            dmg.type = DamageType::Contact;
            dmg.lasting = true;  // 2.142.2: a burning circle (no red flash)
            dmg.source = {c.area.center().x, p.center().y + 6.0f};  // out of it by the nearest side
            dmg.knockback = 150.0f;
            if (w.damagePlayer(dmg)) w.particles().emit("fire_burst", p.center(), 0.8f);
        });
    }
    clouds_.erase(std::remove_if(clouds_.begin(), clouds_.end(), [](const Cloud& c) { return c.time <= 0.0f; }), clouds_.end());

    // The golem's quake (2.52): the cracks burst out of the ground, the rocks land on their marks.
    for (Crack& c : cracks_) {
        GameWorld::FloorScope reach(w, w.enemyFloor(c.owner));  // raid « L'Horloger »: only the players of its owner's floor
        const bool was = c.bursting();
        c.age += dt;
        if (!was && c.bursting()) {
            if (c.sun) {
                // 2.56: the column of sunlight strikes the ground.
                w.particles().emit("eruption_fire", c.at, 1.1f, {}, &c.color);
                w.particles().emit("embers_rising", c.at + Vec2{0.0f, -8.0f}, 1.0f, {}, &c.color);
                w.playSound("sounds/laser_fire.wav", c.at, 0.45f, 1.3f);
                w.shakeAt(c.at, 0.08f);  // 2.129: the world's, where it strikes
            } else if (c.rock) {
                w.particles().emit("rock_shatter", c.at + Vec2{0.0f, -c.half}, 0.9f);
                w.particles().emit("slam_dust", c.at, 0.8f);
                w.playSound("sounds/golem_slam.wav", c.at, 0.5f, 1.5f);
                w.shakeAt(c.at, 0.12f);  // 2.129: the world's, where it lands
            } else {
                w.particles().emit("quake_rocks", c.at, 1.0f);
                w.particles().emit("rune_glow", c.at + Vec2{0.0f, -6.0f}, 2.0f, {}, &c.color);
                w.particles().emit("slam_dust", c.at, 0.9f);
                w.playSound("sounds/root_burst.wav", c.at, 0.7f, 0.7f);
                w.shakeAt(c.at, 0.18f);  // 2.129: the world's, where it bursts
            }
        }
        if (c.hit || c.damage <= 0.0f) continue;
        Rect hurt;
        if (c.rock && !c.bursting()) {
            hurt = Rect::fromCenter(c.rockAt(), {c.half * 1.6f, c.half * 1.6f});  // the stone on its way down
        } else if (c.bursting() && c.age < c.delay + c.burst) {
            const float w2 = c.rock ? c.half * 1.3f : c.half;
            hurt = {c.at.x - w2, c.at.y - c.height, w2 * 2.0f, c.height};
        } else {
            continue;
        }
        w.forEachPlayer([&](Player& p) {  // every player it reaches in this step, once
            if (!exposed() || !hurt.intersects(p.box)) return;
            DamageInfo dmg;
            dmg.amount = c.damage;
            dmg.type = DamageType::Contact;
            dmg.source = c.rock && !c.bursting() ? c.rockAt() + Vec2{0.0f, -c.half} : Vec2{c.at.x, c.at.y + 12.0f};
            dmg.knockback = c.knockback;
            if (w.damagePlayer(dmg)) c.hit = true;
        });
    }
    cracks_.erase(std::remove_if(cracks_.begin(), cracks_.end(), [](const Crack& c) { return c.done(); }), cracks_.end());

    // 2.57, the Liche's runes: armed, Nova's feet make one burst; at their end they all burst.
    for (Rune& r : runes_) {
        GameWorld::FloorScope reach(w, w.enemyFloor(r.owner));  // raid « L'Horloger »: only the players of its owner's floor
        r.age += dt;
        if (r.bursting()) {
            r.burstAge += dt;
        } else {
            const bool stepped = r.armed() && w.anyPlayerWhere([&](const Player& p) { return exposed() && r.pad().intersects(p.box); });
            if (stepped || r.age >= r.arm + r.time) {
                r.burstAge = 0.0f;
                w.particles().emit("eruption_fire", r.at, 1.0f, {}, &r.color);
                w.particles().emit("rune_glow", r.at + Vec2{0.0f, -10.0f}, 2.0f, {}, &r.color);
                w.playSound("sounds/root_burst.wav", r.at, 0.55f, 1.35f);
                w.shakeAt(r.at, 0.08f);  // 2.129: the world's, where it bursts
            }
        }
        if (r.hit || r.damage <= 0.0f || !r.bursting() || r.burstAge > Rune::kBurst) continue;
        w.forEachPlayer([&](Player& p) {
            if (!exposed() || !r.pillar().intersects(p.box)) return;
            DamageInfo dmg;
            dmg.amount = r.damage;
            dmg.type = DamageType::Contact;
            dmg.source = {r.at.x, r.at.y + 14.0f};  // from under her: thrown up
            dmg.knockback = r.knockback;
            if (w.damagePlayer(dmg)) r.hit = true;
        });
    }
    runes_.erase(std::remove_if(runes_.begin(), runes_.end(), [](const Rune& r) { return r.done(); }), runes_.end());

    // 2.58, the Titan's presses: falling and down, the column under the head crushes (once).
    for (Press& pr : presses_) {
        GameWorld::FloorScope reach(w, w.enemyFloor(pr.owner));  // raid « L'Horloger »: only the players of its owner's floor
        const bool wasFalling = pr.age < pr.warn + Press::kFall;
        pr.age += dt;
        if (!pr.safe && wasFalling && pr.age >= pr.warn + Press::kFall) {
            w.particles().emit("slam_dust", {pr.x, pr.floor}, 1.6f);
            w.particles().emit("steam_burst", {pr.x, pr.top + 10.0f}, 0.6f);
            w.playSound("sounds/golem_slam.wav", {pr.x, pr.floor}, 0.75f, 1.25f);
            w.shakeAt(Vec2{pr.x, pr.floor}, 0.18f);  // 2.129: the world's, where it falls
        }
        if (pr.hit || pr.damage <= 0.0f || !pr.crushing()) continue;
        w.forEachPlayer([&](Player& p) {
            if (!exposed() || !pr.column().intersects(p.box)) return;
            DamageInfo dmg;
            dmg.amount = pr.damage;
            dmg.type = DamageType::Contact;
            dmg.source = {pr.x + (p.center().x >= pr.x ? -1.0f : 1.0f) * pr.half * 0.5f, p.center().y + 6.0f};  // thrown out sideways
            dmg.knockback = pr.knockback;
            if (w.damagePlayer(dmg)) pr.hit = true;
        });
    }
    presses_.erase(std::remove_if(presses_.begin(), presses_.end(), [](const Press& pr) { return pr.done(); }), presses_.end());

    // 2.58, its missiles: the reticle follows Nova (slower than she runs), locks, the missile falls.
    // 2.62: in a team, the nearest player in play.
    for (Missile& m : missiles_) {
        GameWorld::FloorScope reach(w, w.enemyFloor(m.owner));  // raid « L'Horloger »: only the players of its owner's floor
        const bool wasFlying = !m.landed();
        {
            GameWorld::PlayerScope target(w, w.targetIndex(m.at));
            const Player& p = w.player();
            if (!m.locked() && exposed()) {
                const Vec2 d = p.center() - m.at;
                const float len = d.length();
                const float step = Missile::kTrackSpeed * dt;
                m.at = len <= step ? p.center() : m.at + d / len * step;
            }
        }
        const bool wasTracking = !m.locked();
        m.age += dt;
        if (wasTracking && m.locked()) w.playSound("sounds/timer_tick.wav", m.at, 0.6f, 1.5f);
        if (!(wasFlying && m.landed())) continue;
        w.particles().emit("explosion", m.at, std::max(0.8f, m.radius / 30.0f));
        w.playSound("sounds/bomb_explode.wav", m.at, 0.7f, 1.1f);
        w.shakeAt(m.at, 0.2f);  // 2.129: the world's, where it lands
        w.forEachPlayer([&](Player& p) {
            if (!exposed() || m.damage <= 0.0f || !Collision::circleIntersectsRect(m.at, m.radius, p.box)) return;
            DamageInfo dmg;
            dmg.amount = m.damage;
            dmg.type = DamageType::Explosion;
            dmg.source = m.at + Vec2{0.0f, 8.0f};
            dmg.knockback = m.knockback;
            if (w.damagePlayer(dmg)) m.hit = true;
        });
    }
    missiles_.erase(std::remove_if(missiles_.begin(), missiles_.end(), [](const Missile& m) { return m.done(); }), missiles_.end());

    // 2.58, its belts: Nova standing on one is carried along (outside her own movement: running
    // against it still wins, a jump frees her).
    for (Belt& b : belts_) {
        b.age += dt;
        const float k = b.running();
        w.forEachPlayer([&](Player& p) {
            if (!exposed() || k <= 0.0f || !p.grounded()) return;
            const float feet = p.box.bottom();
            const float cx = p.center().x;
            if (std::abs(feet - b.strip.y) > 3.0f || cx < b.strip.x || cx > b.strip.right()) return;
            w.physics().move(p.box, Vec2{b.speed * k * dt, 0.0f}, p.moveOptions());
        });
    }
    belts_.erase(std::remove_if(belts_.begin(), belts_.end(), [](const Belt& b) { return b.done(); }), belts_.end());

    // 2.58, the jets of its vents: low along the ground, they scald (once) and push away.
    for (Steam& s : steams_) {
        GameWorld::FloorScope reach(w, w.enemyFloor(s.owner));  // raid « L'Horloger »: only the players of its owner's floor
        const bool wasWarning = s.age < s.warn;
        s.age += dt;
        if (wasWarning && s.blasting()) w.playSound("sounds/lava_rise.wav", s.from, 0.7f, 1.6f);
        if (s.hit || s.damage <= 0.0f || !s.blasting()) continue;
        w.forEachPlayer([&](Player& p) {
            if (!exposed() || !s.area().intersects(p.box)) return;
            DamageInfo dmg;
            dmg.amount = s.damage;
            dmg.type = DamageType::Contact;
            dmg.source = {s.from.x - s.dir * 20.0f, p.center().y + 4.0f};
            dmg.knockback = s.knockback;
            if (w.damagePlayer(dmg)) s.hit = true;
        });
    }
    steams_.erase(std::remove_if(steams_.begin(), steams_.end(), [](const Steam& s) { return s.done(); }), steams_.end());
}

void BossHazards::bendShot(Projectile& p, float dt) const {
    for (const Pull& pl : pulls_) {
        if (!pl.bendShots) continue;
        Vec2 to = pl.center - p.pos;
        float dist = to.length();
        if (dist < 1.0f || dist > pl.range) continue;
        float speed = p.vel.length();
        if (speed < 1.0f) continue;
        float want = dmath::atan2(to.y, to.x);
        float cur = dmath::atan2(p.vel.y, p.vel.x);
        float diff = want - cur;
        while (diff > kPi) diff -= 2.0f * kPi;
        while (diff < -kPi) diff += 2.0f * kPi;
        float rate = 3.6f * (1.0f - dist / pl.range) + 0.6f;  // rad/s, stronger near the hole
        float step = std::clamp(diff, -rate * dt, rate * dt);
        p.vel = Vec2{dmath::cos(cur + step), dmath::sin(cur + step)} * speed;
    }
}

// ================================================================== render

namespace {
/// A tentacle out of the floor (2.53, the Kraken's « Étau de tentacules »): it sways, its tip
/// curls over the cage, a row of suckers lit with the boss's light along its inner side.
/// 2.128: a chain of slices of its sheet (animations/attack_fx.json: `tentacle`, `tentacle_tip`).
void drawTentacle(RenderContext& ctx, AttackFx& afx, const BossHazards::Wall& wl, const Rect& vis, float t) {
    const float h = vis.h;
    if (h < 1.0f) return;
    const int n = std::max(4, static_cast<int>(h / 6.0f));
    const float base = vis.bottom(), cx = vis.center().x, side = wl.side, seed = wl.rect.x * 0.037f;
    auto at = [&](int i, float& rad) {
        const float s = static_cast<float>(i) / static_cast<float>(n);
        const float sway = (2.0f + 7.0f * s) * dmath::sin(t * 2.6f + s * 3.6f + seed);
        rad = 10.5f * (1.0f - 0.78f * s) + 1.2f;
        return Vec2{cx + sway + side * 16.0f * s * s * s, base - h * s};
    };
    const bool flip = side < 0.0f;
    float rad = 0.0f, r2 = 0.0f;
    // The tube: a section of the sheet (outlined on its sides only) from each point to the next,
    // turned along the tentacle, as wide as it is there (its body is 14 of its 16 px).
    for (int i = 0; i < n; ++i) {
        const Vec2 p = at(i, rad);
        const Vec2 q = at(i + 1, r2);
        const Vec2 d = q - p;
        const float wide = (std::max(rad, r2) + 1.5f) * 2.0f * 16.0f / 14.0f;
        afx.sprite(AttackFx::Sheet::Fx, "tentacle", 0, (p + q) * 0.5f, {wide, d.length() + 1.0f}, Color::white(),
                   radToDeg(dmath::atan2(d.y, d.x)) + 90.0f, flip);
    }
    // Its suckers along its inner side, lit with the boss's light.
    for (int i = 1; i < n; i += 3) {
        const Vec2 p = at(i, rad);
        const Vec2 q = p + Vec2{side * rad * 0.55f, 0.0f};
        const float pulse = 0.55f + 0.45f * dmath::sin(t * 5.0f - static_cast<float>(i) * 0.7f);
        const float cup = std::max(2.4f, rad * 0.75f) * 16.0f / 7.2f;
        afx.sprite(AttackFx::Sheet::Fx, "tentacle", 1, q, {cup, cup});
        ctx.r.drawWorldGlow(q, 5.0f + rad * 0.4f, wl.color.withAlpha(static_cast<uint8_t>(150 * pulse)));
    }
    const Vec2 tip = at(n, rad);
    const Vec2 below = at(n - 1, r2);
    afx.sprite(AttackFx::Sheet::Fx, "tentacle_tip", 0, tip + Vec2{side * 2.0f, -3.0f}, {16.0f, 16.0f}, Color::white(),
               radToDeg(dmath::atan2(tip.y - below.y, tip.x - below.x)) + 90.0f, flip);
    ctx.r.drawWorldGlow(tip, 9.0f, wl.color.withAlpha(160));
    ctx.lights.add(vis.center(), 60.0f, wl.color.withAlpha(200));
}

/// A wall of bones (2.57, the Liche's « Murs d'os »): bones stacked crosswise, a skull every so
/// often, ribs curling out of its sides, the soul fire of the phase glowing between them. Display
/// only (time-driven). 2.128: its bones, skulls and ribs are sprites (animations/attack_fx.json).
void drawBoneWall(RenderContext& ctx, AttackFx& afx, const BossHazards::Wall& wl, const Rect& vis, float t) {
    if (vis.h < 1.0f) return;
    const Color soul = wl.color;
    const float cx = vis.center().x;
    ctx.r.drawWorldGlow(vis.center(), std::max(vis.w * 2.0f, vis.h * 0.5f), soul.withAlpha(60));
    // The dark heart of the stack: a soft column of shadow.
    afx.column({cx - vis.w * 0.7f, vis.y, vis.w * 1.4f, vis.h}, Color{40, 34, 30, 230}, 0.0f, BlendMode::Alpha);
    const float boneLen = vis.w * 1.5f * 16.0f / 14.0f;  // the bone covers 14 px of its 16
    int k = 0;
    for (float y = vis.bottom() - 4.0f; y > vis.y + 2.0f; y -= 9.0f, ++k) {
        // A bone across the stack (alternating slants).
        const float slant = (k % 2 ? 1.0f : -1.0f) * 3.0f;
        afx.sprite(AttackFx::Sheet::Fx, "bone", k % 2, {cx, y}, {boneLen, boneLen}, Color::white(), radToDeg(dmath::atan2(-2.0f * slant, vis.w * 1.5f)));
        if (k % 4 == 2) {
            // A skull wedged in the stack, its eyes burning with the phase.
            const Vec2 sk{cx + (k % 8 == 2 ? -1.5f : 1.5f), y - 4.0f};
            afx.sprite(AttackFx::Sheet::Fx, "skull", 0, sk, {14.0f, 14.0f});
            const float flick = 0.7f + 0.3f * dmath::sin(t * 9.0f + y);
            for (float ex : {-1.75f, 1.75f})
                ctx.r.drawWorldGlow(sk + Vec2{ex, -0.5f}, 2.6f, soul.withAlpha(static_cast<uint8_t>(255 * flick)));
        }
        if (k % 3 == 1) {
            // A rib curling out of the side it faces (the cage's inside).
            const float dir = wl.side >= 0.0f ? 1.0f : -1.0f;
            const Vec2 r0{cx + dir * vis.w * 0.4f, y}, r2{cx + dir * vis.w * 1.3f, y - 11.0f};
            afx.sprite(AttackFx::Sheet::Fx, "rib", 0, (r0 + r2) * 0.5f, {vis.w * 0.9f * 16.0f / 11.0f, 11.0f * 16.0f / 10.0f}, Color::white(), 0.0f, dir < 0.0f);
        }
    }
    // Soul fire seeping between the bones.
    for (int i = 0; i < 3; ++i) {
        const float ph = std::fmod(t * 0.8f + static_cast<float>(i) / 3.0f, 1.0f);
        ctx.r.drawWorldGlow({cx, vis.bottom() - ph * vis.h}, 5.0f, soul.withAlpha(static_cast<uint8_t>(180 * (1.0f - ph))));
    }
    ctx.lights.add(vis.center(), 70.0f, soul);
}

/// A column of sunlight (2.56, the Phénix's « Colonnes solaires »): first a thread of light from
/// the roof and a mark burning brighter on the ground (it trembles at the end), then a beam of
/// white-hot light with the phase's colour around it, sparks at its foot, which fades. Display
/// only (time-driven). 2.128: the thread a soft streak, the mark a sigil, the beam a textured
/// column of light pouring down (animations/attack_soft.json).
void drawSunColumn(RenderContext& ctx, AttackFx& afx, const BossHazards::Crack& c, float t) {
    const Color col = c.color;
    const float top = c.at.y - c.height;
    const float h = c.half;
    if (!c.bursting()) {
        const float k = c.delay > 0.0f ? std::clamp(c.age / c.delay, 0.0f, 1.0f) : 1.0f;
        const float shake = k > 0.75f ? dmath::sin(t * 60.0f + c.at.x) * 1.0f : 0.0f;
        const float x = c.at.x + shake;
        // The thread from the roof, its edges where the column will burn.
        afx.streak({x, top}, {x, c.at.y}, 3.0f + 6.0f * k, col.withAlpha(static_cast<uint8_t>(40 + 120 * k)));
        if (k > 0.35f) {
            const uint8_t ea = static_cast<uint8_t>(60 * (k - 0.35f) / 0.65f);
            afx.streak({c.at.x - h, top}, {c.at.x - h, c.at.y}, 4.0f, col.withAlpha(ea));
            afx.streak({c.at.x + h, top}, {c.at.x + h, c.at.y}, 4.0f, col.withAlpha(ea));
        }
        // The mark on the ground: a sigil of light widening, a red glow under it.
        const float wdt = h * (0.6f + 0.8f * k);
        afx.groundMark(AttackFx::kSigil, c.at + Vec2{0.0f, -2.0f}, wdt, col.withAlpha(static_cast<uint8_t>(80 + 150 * k)), 0.3f);
        afx.streak({c.at.x - h * 1.3f, c.at.y - 1.0f}, {c.at.x + h * 1.3f, c.at.y - 1.0f}, 7.0f, Color{255, 80, 60, static_cast<uint8_t>(90 + 130 * k)});
        ctx.r.drawWorldGlow(c.at + Vec2{0.0f, -4.0f}, h * (0.8f + 1.2f * k), col.withAlpha(static_cast<uint8_t>(40 + 120 * k)));
        if (k > 0.5f) ctx.lights.add(c.at, 60.0f * k, col);
        return;
    }
    // The beam: it flashes in at once, burns, then thins out and fades.
    const float e = c.age - c.delay;
    const float in = std::clamp(e / 0.05f, 0.0f, 1.0f);
    const float out = 1.0f - std::clamp((e - c.burst) / 0.3f, 0.0f, 1.0f);
    const float a = in * out;
    if (a <= 0.0f) return;
    const float wdt = h * (0.55f + 0.45f * out);
    // Its light (the body of the beam texture is about 0.74 of its frame), then its white core.
    // (the bright body of a column is about half of its width: as wide as the beam that burns).
    afx.column({c.at.x - wdt * 2.0f, top, wdt * 4.0f, c.height}, col.withAlpha(static_cast<uint8_t>(255 * a)), 260.0f);
    afx.column({c.at.x - wdt, top, wdt * 2.0f, c.height}, Color{255, 252, 236, static_cast<uint8_t>(230 * a)}, 420.0f);
    // Ripples running down the beam (the light pouring from the roof).
    for (int i = 0; i < 4; ++i) {
        const float ph = std::fmod(t * 2.2f + static_cast<float>(i) * 0.25f, 1.0f);
        const float y = top + ph * c.height;
        afx.soft(AttackFx::Soft::Dash, 0, {c.at.x, y + 1.5f}, {(wdt * 2.0f + 6.0f) * 64.0f / 36.0f, 9.0f},
                 Color{255, 255, 255, static_cast<uint8_t>(110 * a * (1.0f - ph))});
    }
    afx.soft(AttackFx::Soft::Spark, afx.frameAt(AttackFx::Soft::Spark, 14.0f, c.at.x), c.at + Vec2{0.0f, -4.0f}, {h * 2.4f, h * 2.4f},
             Color{255, 250, 230, static_cast<uint8_t>(220 * a)});
    ctx.r.drawWorldGlow(c.at + Vec2{0.0f, -6.0f}, h * 2.2f, col.withAlpha(static_cast<uint8_t>(200 * a)));
    ctx.r.drawWorldGlow({c.at.x, top + 8.0f}, h * 1.6f, col.withAlpha(static_cast<uint8_t>(120 * a)));
    for (float y = top + 40.0f; y < c.at.y; y += 120.0f) ctx.lights.add({c.at.x, y}, 90.0f, col.withAlpha(static_cast<uint8_t>(255 * a)));
    ctx.lights.add(c.at, 120.0f, col);
}

/// A frame of a wall's sheet tiled up the wall from its foot (cropped at its top).
void drawWallClip(RenderContext& ctx, const AnimationSetPtr& set, const AnimationClip* clip, int frame, const Rect& r, const Rect& vis) {
    Rect src = set->frameRect(*clip, frame);
    float fw = static_cast<float>(set->frameWidth), fh = static_cast<float>(set->frameHeight);
    float scale = r.w * 1.6f / fw;
    for (float y = vis.bottom(); y > vis.y + 0.5f; y -= fh * scale) {
        float seg = std::min(fh * scale, y - vis.y);
        Rect s = src;
        s.y = src.y + src.h * (1.0f - seg / (fh * scale));
        s.h = src.h * (seg / (fh * scale));
        ctx.r.drawWorldTexture(*set->texture, &s, {r.center().x - fw * scale * 0.5f, y - seg, fw * scale, seg});
    }
}
}  // namespace

void BossHazards::render(RenderContext& ctx) const {
    if (empty()) return;
    // The art of 2.19 gives each effect its own sheet (animations/<name>.json).
    auto sheetOf = [&](const char* name) { return ctx.res.animation(std::string("animations/") + name + ".json"); };
    auto clipIn = [](const AnimationSetPtr& set, const char* clip) -> const AnimationClip* { return set && set->texture ? set->clip(clip) : nullptr; };
    const float t = ctx.time;
    AttackFx afx(ctx);  // 2.128: every mark a texture (game/gameplay/AttackFx.h)

    // 2.60: what does not hurt (frozen ground, the wind of wings, conveyor belts) is no threat
    // the HUD should fade over (Renderer::listener, RenderOptions::threats).
    ShapeListener* const threats = ctx.r.listener();
    struct Heard {
        Renderer& r;
        ShapeListener* l;
        ~Heard() { r.setListener(l); }
    } heard{ctx.r, threats};
    if (!trails_.empty()) renderTrails(ctx);  // the enemy shots' trails (EnemyProjectiles.cpp)

    // Frozen ground: a pale veil on every frozen surface.
    AnimationSetPtr fx = sheetOf("frost_floor");
    const AnimationClip* veil = clipIn(fx, "idle");
    ctx.r.setListener(nullptr);
    for (const Ice& ice : ice_) {
        float a = std::min({1.0f, ice.age / 0.35f, ice.time / 0.6f});
        if (a <= 0.0f || !veil) continue;
        // 2.128: it forms (`form`) and melts (`melt`) with the clips made for it.
        const AnimationClip* form = clipIn(fx, "form");
        const AnimationClip* melt = clipIn(fx, "melt");
        const AnimationClip* clip = veil;
        int frame = static_cast<int>(t * 8.0f) % std::max(1, veil->frameCount());
        if (form && ice.age < 0.35f) {
            clip = form;
            frame = std::min(form->frameCount() - 1, static_cast<int>(ice.age / 0.35f * static_cast<float>(form->frameCount())));
        } else if (melt && ice.time < 0.6f) {
            clip = melt;
            frame = std::min(melt->frameCount() - 1, static_cast<int>((1.0f - ice.time / 0.6f) * static_cast<float>(melt->frameCount())));
        }
        for (const Rect& top : ice.tops) {
            Rect src = fx->frameRect(*clip, frame);
            float fw = static_cast<float>(fx->frameWidth), fh = static_cast<float>(fx->frameHeight);
            for (float x = top.x; x < top.right(); x += fw) {
                float wdt = std::min(fw, top.right() - x);
                Rect s = src;
                s.w = src.w * (wdt / fw);
                ctx.r.drawWorldTexture(*fx->texture, &s, {x, top.y - fx->pivot.y, wdt, fh}, Color{255, 255, 255, static_cast<uint8_t>(230 * a)});
            }
            ctx.lights.add(top.center(), std::min(160.0f, top.w * 0.5f), Color{150, 220, 255, static_cast<uint8_t>(120 * a)});
        }
    }

    ctx.r.setListener(threats);

    // Lava tide (or star plasma 2.33, the dark water of the abyss 2.53, Voidworm's acid): a body of
    // liquid filling its span wall to wall, from its swell down into the ground under its floor
    // (game/gameplay/LiquidBody.h, 2.128: textured, its swells rolling in as it rises, settling,
    // its traces fading as it drains). Display only: its level is the rule.
    for (const Flood& f : floods_)
        drawLiquidBody(ctx, f.bodyRect(), f.floorY + Flood::kSolidBelow, liquidLook(f.look, f.color), t, std::clamp(f.level() * 0.5f, 0.0f, 1.0f),
                       liquidMotion(f.age, f.rise, f.hold, f.fall, f.floorY - f.height));

    // Walls of thorns (or of starlight, 2.33), rising out of the ground. 2.128: they rise and
    // wither with their own clips (`rise`, `wither`).
    AnimationSetPtr thornSheet = sheetOf("thorn_wall");
    AnimationSetPtr starFx = sheetOf("star_wall");
    for (const Wall& wl : walls_) {
        float grow = std::min(1.0f, wl.age / 0.2f) * std::min(1.0f, wl.time / 0.25f);
        Rect r = wl.rect;
        float h = r.h * grow;
        Rect vis{r.x, r.bottom() - h, r.w, h};
        if (wl.look == "tentacle") {
            drawTentacle(ctx, afx, wl, vis, t);
            continue;
        }
        if (wl.look == "bone") {  // 2.57: the Liche's walls of bones
            drawBoneWall(ctx, afx, wl, vis, t);
            continue;
        }
        const bool star = wl.look == "star";
        const AnimationSetPtr& thornFx = star && clipIn(starFx, "idle") ? starFx : thornSheet;
        const AnimationClip* thorn = clipIn(thornFx, "idle");
        if (star) ctx.r.drawWorldGlow(vis.center(), std::max(vis.w * 2.5f, vis.h * 0.6f), Color{120, 255, 190, 70});
        if (thorn) {
            const AnimationClip* clip = thorn;
            int frame = static_cast<int>(t * 8.0f) % std::max(1, thorn->frameCount());
            const AnimationClip* rise = clipIn(thornFx, "rise");
            const AnimationClip* wither = clipIn(thornFx, "wither");
            if (rise && wl.age < 0.2f) {
                clip = rise;
                frame = std::min(rise->frameCount() - 1, static_cast<int>(wl.age / 0.2f * static_cast<float>(rise->frameCount())));
            } else if (wither && wl.time < 0.25f) {
                clip = wither;
                frame = std::min(wither->frameCount() - 1, static_cast<int>((1.0f - wl.time / 0.25f) * static_cast<float>(wither->frameCount())));
            }
            drawWallClip(ctx, thornFx, clip, frame, r, vis);
        }
        ctx.lights.add(vis.center(), star ? 90.0f : 46.0f, star ? Color{150, 255, 200, 220} : Color{120, 255, 140, 160});
    }

    // Clouds of fire (2.50): puffs of smoke lit from inside, rolling in place, a hot edge below.
    // 2.128: the puffs of smoke are drawn (animations/attack_soft.json: `puff`).
    for (const Cloud& c : clouds_) {
        Rect r = c.current();
        float a = std::clamp(std::min(c.age / 0.2f, c.time / 0.7f), 0.0f, 1.0f);
        if (r.w < 1.0f || a <= 0.0f) continue;
        const Color fire = c.color;
        const int rows = std::max(1, static_cast<int>(std::lround(r.h / 30.0f)));
        const float step = 20.0f;
        for (int row = 0; row < rows; ++row) {
            float y = r.bottom() - (static_cast<float>(row) + 0.5f) * r.h / static_cast<float>(rows);
            for (float x = r.x + step * 0.5f; x < r.right(); x += step) {
                float seed = x * 0.071f + static_cast<float>(row) * 1.7f;
                float rad = r.h / static_cast<float>(rows) * (0.55f + 0.12f * dmath::sin(t * 2.3f + seed * 3.1f));
                Vec2 pc{x + 3.0f * dmath::sin(t * 1.7f + seed), y - 2.0f * dmath::sin(t * 2.9f + seed * 2.0f)};
                const int variant = static_cast<int>(x / step) + row * 3;
                const float roll = 14.0f * dmath::sin(t * 0.9f + seed);
                if (c.ash) {
                    // 2.56, the Phénix: thick grey ash billowing, embers glinting in it.
                    ctx.r.drawWorldGlow(pc, rad * 1.6f, fire.withAlpha(static_cast<uint8_t>(40 * a)));
                    // Thick, but Nova stays visible inside it (the ash veils, it never hides her).
                    afx.puff(pc, rad * 1.35f, variant, Color{92, 84, 80, static_cast<uint8_t>(110 * a)}, BlendMode::Alpha, roll);
                    afx.puff(pc + Vec2{-rad * 0.25f, -rad * 0.3f}, rad * 0.6f, variant + 1, Color{150, 140, 132, static_cast<uint8_t>(60 * a)}, BlendMode::Alpha,
                             -roll);
                    const float glint = 0.5f + 0.5f * dmath::sin(t * 7.0f + seed * 5.0f);
                    afx.soft(AttackFx::Soft::Spark, variant, pc + Vec2{rad * 0.2f, rad * 0.25f}, {rad * 0.9f, rad * 0.9f},
                             Color{255, 150, 70, static_cast<uint8_t>(220 * a * glint)});
                    continue;
                }
                if (c.ink) {
                    // 2.53, the Kraken: dense ink, only its rim lit by the light of its phase.
                    ctx.r.drawWorldGlow(pc, rad * 1.7f, fire.withAlpha(static_cast<uint8_t>(50 * a)));
                    afx.puff(pc + Vec2{-rad * 0.12f, -rad * 0.15f}, rad * 1.5f, variant, Color{fire.r, fire.g, fire.b, static_cast<uint8_t>(55 * a)},
                             BlendMode::Additive, roll);
                    afx.puff(pc, rad * 1.4f, variant, Color{16, 10, 34, static_cast<uint8_t>(225 * a)}, BlendMode::Alpha, roll);
                    continue;
                }
                ctx.r.drawWorldGlow(pc, rad * 1.9f, fire.withAlpha(static_cast<uint8_t>(95 * a)));
                afx.puff(pc, rad * 1.35f, variant, Color{58, 20, 16, static_cast<uint8_t>(140 * a)}, BlendMode::Alpha, roll);
                afx.puff(pc + Vec2{0.0f, rad * 0.25f}, rad * 0.85f, variant + 2, Color{fire.r, fire.g, fire.b, static_cast<uint8_t>(110 * a)}, BlendMode::Additive,
                         -roll);
            }
        }
        if (c.ground)
            afx.streak({r.x, r.bottom() - 1.5f}, {r.right(), r.bottom() - 1.5f}, 14.0f,
                       c.ink ? fire.withAlpha(static_cast<uint8_t>(150 * a)) : Color{255, 214, 120, static_cast<uint8_t>(200 * a)});
        for (float x = r.x + 40.0f; x < r.right(); x += 110.0f)
            ctx.lights.add({x, r.center().y}, 90.0f, fire.withAlpha(static_cast<uint8_t>(220 * a)));
        if (r.w < 80.0f) ctx.lights.add(r.center(), 80.0f, fire.withAlpha(static_cast<uint8_t>(220 * a)));
    }

    // The wind of its wings (2.50): streaks of ash blowing away from it on both sides (2.128:
    // wavering wisps, bright at their front).
    ctx.r.setListener(nullptr);
    for (const Wind& wd : winds_) {
        float a = std::clamp(std::min(wd.age / 0.25f, wd.time / 0.4f), 0.0f, 1.0f);
        float reach = std::min(wd.range, 720.0f);
        for (int k = 0; k < 28; ++k) {
            float side = k % 2 == 0 ? 1.0f : -1.0f;
            float ph = std::fmod(t * 1.5f + static_cast<float>(k) * 0.291f, 1.0f);
            float x = wd.center.x + side * (40.0f + ph * reach);
            float y = wd.center.y - 70.0f + std::fmod(static_cast<float>(k) * 37.0f, 300.0f);
            float len = 16.0f + 30.0f * (1.0f - ph);
            Color c{214, 200, 188, static_cast<uint8_t>(170 * a * (1.0f - ph))};
            afx.soft(AttackFx::Soft::Wisp, k + static_cast<int>(t * 10.0f), {x - side * len * 0.5f, y + 1.0f}, {len * 64.0f / 56.0f, 22.0f}, c,
                     BlendMode::Alpha, side * 2.5f, side < 0.0f);
        }
    }

    ctx.r.setListener(threats);

    // The golem's quake (2.52): glowing cracks that burst into stone spikes, rocks falling from
    // the roof onto their marks. 2.128: the cracks, the rocks and the spikes are drawn
    // (attack_soft `crack`, attack_fx32 `rock`, quake_spike `spike`).
    for (const Crack& c : cracks_) {
        const Color col = c.color;
        if (c.sun) {
            drawSunColumn(ctx, afx, c, t);
            continue;
        }
        if (c.rock) {
            const float k = c.delay > 0.0f ? std::clamp(c.age / c.delay, 0.0f, 1.0f) : 1.0f;
            if (!c.bursting()) {
                // Its mark: a shadow widening as it comes, a red glow under it.
                const float wdt = c.half * (1.2f + 1.4f * k);
                afx.groundMark(AttackFx::kShadow, c.at + Vec2{0.0f, -1.0f}, wdt, Color{14, 8, 6, static_cast<uint8_t>(80 + 140 * k)}, 0.25f,
                               BlendMode::Alpha);
                afx.streak({c.at.x - c.half * 1.5f, c.at.y - 1.0f}, {c.at.x + c.half * 1.5f, c.at.y - 1.0f}, 8.0f,
                           Color{255, 80, 60, static_cast<uint8_t>(100 + 120 * k)});
                // The stone: granite, a rune glowing on it, dust trailing above.
                const Vec2 rp = c.rockAt();
                const float rr = c.half;
                afx.trail(rp + Vec2{0.0f, -rr - 26.0f * k - 10.0f}, rp + Vec2{0.0f, -rr * 0.5f}, rr * 2.2f, Color{200, 190, 170, 90}, BlendMode::Alpha);
                const int f = static_cast<int>(c.at.x * 0.13f) & 3;
                const float side = rr * 2.0f * 32.0f / 25.0f;
                const float spin = rp.y * 1.2f;
                afx.sprite(AttackFx::Sheet::Fx32, "rock", f, rp, {side, side}, Color::white(), spin);
                afx.sprite(AttackFx::Sheet::Fx32, "rock_rune", f, rp, {side, side}, col, spin, false, BlendMode::Additive);
                ctx.r.drawWorldGlow(rp, rr * 1.6f, col.withAlpha(70));
            } else {
                const float f = std::clamp((c.age - c.delay) / 0.35f, 0.0f, 1.0f);
                ctx.r.drawWorldGlow(c.at + Vec2{0.0f, -c.half}, c.half * (1.5f + f), col.withAlpha(static_cast<uint8_t>(150 * (1.0f - f))));
                afx.puff(c.at + Vec2{0.0f, -c.half * 0.6f}, c.half * (0.8f + 1.0f * f), static_cast<int>(c.at.x) & 3,
                         Color{170, 160, 145, static_cast<uint8_t>(140 * (1.0f - f))}, BlendMode::Alpha);
            }
            continue;
        }
        const float h = c.half;
        if (!c.bursting()) {
            // A crack opening in the ground, brighter as it is about to burst; it trembles at the end.
            const float k = c.delay > 0.0f ? std::clamp(c.age / c.delay, 0.0f, 1.0f) : 1.0f;
            const float shake = k > 0.7f ? dmath::sin(t * 70.0f + c.at.x) * 1.2f : 0.0f;
            const Vec2 base = c.at + Vec2{shake, 0.0f};
            const float open = h * (0.4f + 0.6f * k);
            const int seed = static_cast<int>(c.at.x * 0.07f);
            afx.crack(base.x - open, base.x + open, base.y - 1.5f, 10.0f + 6.0f * k, Color{20, 12, 10, static_cast<uint8_t>(160 + 80 * k)}, seed,
                      BlendMode::Alpha);
            afx.crack(base.x - open, base.x + open, base.y - 1.5f, 8.0f + 6.0f * k, col.withAlpha(static_cast<uint8_t>(110 + 140 * k)), seed);
            ctx.r.drawWorldGlow(base + Vec2{0.0f, -2.0f}, h * (0.8f + 0.8f * k), col.withAlpha(static_cast<uint8_t>(40 + 110 * k)));
            if (k > 0.5f) ctx.lights.add(base, 50.0f * k, col);
            continue;
        }
        // The burst: stone spikes out of the ground, light under them; they sink back.
        const float e = c.age - c.delay;
        const float up = std::clamp(e / 0.06f, 0.0f, 1.0f) * (1.0f - std::clamp((e - c.burst) / 0.25f, 0.0f, 1.0f));
        if (up <= 0.0f) continue;
        const float top = c.height * up;
        ctx.r.drawWorldGlow(c.at + Vec2{0.0f, -top * 0.5f}, h + top * 0.5f, col.withAlpha(static_cast<uint8_t>(140 * up)));
        for (int i : {0, 2, 1}) {  // the middle one in front
            const float off = static_cast<float>(i - 1) * h * 0.62f;
            const float sh = top * (i == 1 ? 1.0f : 0.68f);
            const float hw = h * (i == 1 ? 0.5f : 0.38f);
            // The spike covers 26 of its 32 px across and 62 of its 64 px up.
            const Vec2 size{hw * 2.0f * 32.0f / 26.0f, sh * 64.0f / 62.0f};
            const Vec2 mid{c.at.x + off, c.at.y - size.y * 0.5f};
            const int f = i == 1 ? 0 : (i == 0 ? 1 : 2);
            afx.sprite(AttackFx::Sheet::Spike, "spike", f, mid, size);
            afx.sprite(AttackFx::Sheet::Spike, "spike_vein", f, mid, size, col.withAlpha(static_cast<uint8_t>(220 * up)), 0.0f, false, BlendMode::Additive);
        }
        ctx.lights.add(c.at + Vec2{0.0f, -top * 0.5f}, 70.0f, col);
    }

    // 2.57, the Liche's runes: a circle traced on the ground (seen slantwise), faint while it is
    // being traced, bright once armed, flickering before its end; its burst, a pillar of soul fire.
    // 2.128: the circle and its signs are drawn (attack_soft `runecircle`, `rune`), the pillar a
    // column of light.
    for (const Rune& r : runes_) {
        const Color col = r.color;
        if (r.bursting()) {
            const float e = r.burstAge;
            const float up = std::clamp(e / 0.05f, 0.0f, 1.0f) * (1.0f - std::clamp((e - Rune::kBurst) / 0.25f, 0.0f, 1.0f));
            if (up <= 0.0f) continue;
            const Rect pil = r.pillar();
            afx.column({pil.center().x - pil.w, pil.y, pil.w * 2.0f, pil.h}, col.withAlpha(static_cast<uint8_t>(255 * up)), -240.0f);
            afx.column({pil.center().x - pil.w * 0.45f, pil.y, pil.w * 0.9f, pil.h}, Color{240, 255, 236, static_cast<uint8_t>(220 * up)}, -360.0f);
            for (int i = 0; i < 4; ++i) {
                const float ph = std::fmod(t * 2.6f + static_cast<float>(i) * 0.25f, 1.0f);
                const float y = pil.bottom() - ph * pil.h;
                const float xo = dmath::sin(t * 9.0f + static_cast<float>(i) * 1.7f) * pil.w * 0.3f;
                ctx.r.drawWorldGlow({pil.center().x + xo, y}, 5.0f + 4.0f * (1.0f - ph), col.withAlpha(static_cast<uint8_t>(200 * up * (1.0f - ph))));
            }
            ctx.r.drawWorldGlow(r.at + Vec2{0.0f, -4.0f}, r.half * 2.0f, col.withAlpha(static_cast<uint8_t>(200 * up)));
            ctx.lights.add(r.at + Vec2{0.0f, -r.height * 0.5f}, 90.0f, col.withAlpha(static_cast<uint8_t>(255 * up)));
            continue;
        }
        const float k = r.arm > 0.0f ? std::clamp(r.age / r.arm, 0.0f, 1.0f) : 1.0f;
        float a = 0.25f + 0.55f * k;
        const float left = r.arm + r.time - r.age;
        if (r.armed()) {
            a = 0.8f + 0.2f * dmath::sin(t * 6.0f + r.at.x * 0.05f);
            if (left < Rune::kWarn) a = (static_cast<int>(t * 18.0f) % 2) ? 1.0f : 0.35f;  // about to burst
        }
        const Color c = col.withAlpha(static_cast<uint8_t>(255 * a));
        const float rx = r.half, ry = std::max(3.0f, r.half * 0.3f);
        const Vec2 o = r.at + Vec2{0.0f, -ry * 0.6f};
        if (r.armed()) {
            // The circle of runes (its outer ring at 28 of 32), its sign in the middle.
            afx.soft(AttackFx::Soft::RuneCircle, 0, o, {rx * 2.0f * 32.0f / 28.0f, ry * 2.0f * 32.0f / 28.0f}, c);
            afx.soft(AttackFx::Soft::Rune, r.glyph, o, {rx * 1.1f, ry * 2.4f}, c);
        } else {
            // Traced as it arms: soft strokes along the ellipse, more of it as it comes.
            constexpr int kSeg = 20;
            const int shown = std::max(2, static_cast<int>(static_cast<float>(kSeg) * k));
            for (int i = 0; i < shown; ++i) {
                const float a0 = 6.2831853f * static_cast<float>(i) / kSeg + static_cast<float>(r.glyph);
                const float a1 = 6.2831853f * static_cast<float>(i + 1) / kSeg + static_cast<float>(r.glyph);
                const Vec2 p0 = o + Vec2{dmath::cos(a0) * rx, dmath::sin(a0) * ry}, p1 = o + Vec2{dmath::cos(a1) * rx, dmath::sin(a1) * ry};
                const Vec2 d = p1 - p0;
                afx.soft(AttackFx::Soft::Dash, 0, (p0 + p1) * 0.5f, {d.length() * 64.0f / 36.0f + 1.0f, 5.0f}, c, BlendMode::Additive,
                         radToDeg(dmath::atan2(d.y, d.x)));
            }
        }
        ctx.r.drawWorldGlow(o, r.half * (0.8f + 0.5f * a), col.withAlpha(static_cast<uint8_t>(30 + 90 * a)));
        if (r.armed()) {
            // Wisps rising from it, faster as it is about to burst.
            const float speed = left < Rune::kWarn ? 3.0f : 1.2f;
            for (int i = 0; i < 2; ++i) {
                const float ph = std::fmod(t * speed + static_cast<float>(i) * 0.5f + r.at.x * 0.013f, 1.0f);
                ctx.r.drawWorldGlow(o + Vec2{(static_cast<float>(i) - 0.5f) * rx * 0.8f, -ph * 22.0f}, 3.0f,
                                    col.withAlpha(static_cast<uint8_t>(160 * (1.0f - ph))));
            }
            ctx.lights.add(o, 45.0f, col);
        }
    }

    // Pulls: a black hole (well) or air rushing in (vortex).
    AnimationSetPtr holeFx = sheetOf("void_well");
    const AnimationClip* hole = clipIn(holeFx, "idle");
    for (const Pull& pl : pulls_) {
        float a = std::min({1.0f, pl.age / 0.3f, pl.time / 0.3f});
        if (pl.core > 0.0f) {
            float r = pl.core * (0.6f + 0.4f * a);
            if (hole) {
                // 2.128: it opens and closes with its own clips.
                const AnimationClip* clip = hole;
                int frame = static_cast<int>(t * 10.0f) % std::max(1, hole->frameCount());
                const AnimationClip* open = clipIn(holeFx, "open");
                const AnimationClip* close = clipIn(holeFx, "close");
                if (open && pl.age < 0.3f) {
                    clip = open;
                    frame = std::min(open->frameCount() - 1, static_cast<int>(pl.age / 0.3f * static_cast<float>(open->frameCount())));
                } else if (close && pl.time < 0.3f) {
                    clip = close;
                    frame = std::min(close->frameCount() - 1, static_cast<int>((1.0f - pl.time / 0.3f) * static_cast<float>(close->frameCount())));
                }
                Rect src = holeFx->frameRect(*clip, frame);
                float s = r * 3.2f;
                ctx.r.drawWorldTexture(*holeFx->texture, &src, Rect::fromCenter(pl.center, {s, s}), Color{255, 255, 255, static_cast<uint8_t>(255 * a)});
            } else {
                ctx.r.drawWorldGlow(pl.center, r * 3.0f, Color{120, 60, 200, static_cast<uint8_t>(110 * a)});
            }
            ctx.lights.add(pl.center, r * 4.0f, Color{180, 120, 255, static_cast<uint8_t>(200 * a)});
        }
        // Streaks spiralling in (both kinds): where the pull reaches (2.128: wisps of air).
        float reach = std::min(pl.range, 260.0f);
        for (int k = 0; k < 14; ++k) {
            float phase = std::fmod(t * 0.9f + k * 0.37f, 1.0f);
            float rad = reach * (1.0f - phase) + (pl.core > 0.0f ? pl.core : 16.0f);
            float ang = k * 2.39996f + phase * 2.4f;
            Vec2 dir{dmath::cos(ang), dmath::sin(ang)};
            Vec2 p0 = pl.center + dir * rad;
            Vec2 p1 = pl.center + dir * (rad - 14.0f) + Vec2{-dir.y, dir.x} * 5.0f;
            Color c = pl.core > 0.0f ? Color{190, 150, 255, static_cast<uint8_t>(190 * a * phase)}
                                     : Color{215, 190, 255, static_cast<uint8_t>(170 * a * phase)};
            const Vec2 d = p1 - p0;
            afx.soft(AttackFx::Soft::Wisp, k, (p0 + p1) * 0.5f, {d.length() * 64.0f / 56.0f * 1.4f, 14.0f}, c, BlendMode::Additive,
                     radToDeg(dmath::atan2(d.y, d.x)));
        }
    }

    renderTitan(ctx);
}

void BossHazards::renderTitan(RenderContext& ctx) const {
    // 2.58, the Titan's machinery. Display only (time-driven). 2.128: drawn with textures (its
    // presses, its missiles and their reticles, the stripes, the chevrons of its belts).
    const float t = ctx.time;
    AttackFx afx(ctx);

    // Its belts: chevrons running along them (flashing before they start). 2.60: they do not
    // hurt, no threat the HUD should fade over.
    ShapeListener* const threats = ctx.r.listener();
    ctx.r.setListener(nullptr);
    for (const Belt& b : belts_) {
        const float k = b.running();
        const float dir = b.speed >= 0.0f ? 1.0f : -1.0f;
        const bool warn = b.age < b.warn;
        const uint8_t a = warn ? ((static_cast<int>(t * 10.0f) % 2) ? 230 : 70) : static_cast<uint8_t>(120 + 110 * k);
        const float shift = std::fmod(t * std::abs(b.speed) * (warn ? 0.0f : std::max(k, 0.3f)), 48.0f) * dir;
        for (float x = b.strip.x + 16.0f; x < b.strip.right() - 8.0f; x += 48.0f) {
            float cx = x + shift;
            if (cx < b.strip.x + 6.0f) cx += 48.0f;
            if (cx > b.strip.right() - 6.0f) cx -= 48.0f;
            afx.chevron({cx, b.strip.y - 9.0f}, {dir, 0.0f}, 8.0f, b.color.withAlpha(a));
        }
    }

    ctx.r.setListener(threats);

    // Its presses: stripes where they will stamp, the rod and the head coming down.
    for (const Press& pr : presses_) {
        const float x0 = pr.x - pr.half, w = pr.half * 2.0f;
        if (pr.safe) {
            // The column spared: a green light on the ground and up its column.
            const float pulse = 0.5f + 0.5f * dmath::sin(t * 6.0f);
            const float fade = std::min({1.0f, pr.age / 0.2f, (pr.warn + Press::kFall + pr.down + Press::kRise - pr.age) / 0.3f});
            if (fade <= 0.0f) continue;
            const uint8_t ga = static_cast<uint8_t>((120 + 100 * pulse) * fade);
            afx.groundMark(AttackFx::kSigil, {pr.x, pr.floor - 2.0f}, w * 0.4f, Color{90, 255, 140, ga}, 0.22f);
            afx.column({pr.x - (w - 20.0f), pr.top, (w - 20.0f) * 2.0f, pr.floor - pr.top}, Color{90, 255, 140, static_cast<uint8_t>(50 * fade)}, -90.0f);
            ctx.r.drawWorldGlow({pr.x, pr.floor - 6.0f}, pr.half * 0.7f, Color{90, 255, 140, static_cast<uint8_t>(90 * fade)});
            ctx.lights.add({pr.x, pr.floor - 20.0f}, 90.0f, Color{90, 255, 140, 255});
            continue;
        }
        if (pr.age < pr.warn) {
            // Stripes on the ground, faster as it is about to fall; its column lit.
            const float left = pr.warn - pr.age;
            const bool on = left > 0.45f ? (static_cast<int>(t * 6.0f) % 2 == 0) : (static_cast<int>(t * 16.0f) % 2 == 0);
            const uint8_t a = static_cast<uint8_t>(on ? 255 : 150);
            const float y = pr.floor;
            afx.stripes(x0 + 4.0f, x0 + w - 4.0f, y, 5.0f, Color{255, 255, 255, a});
            if (on) afx.streak({x0 + 4.0f, y - 2.5f}, {x0 + w - 4.0f, y - 2.5f}, 14.0f, Color{255, 200, 40, 90});
            const float k = std::clamp(pr.age / std::max(0.05f, pr.warn), 0.0f, 1.0f);
            // Its column lit, as wide as the press (the bright body of a column is half its width).
            afx.column({pr.x - (w - 8.0f), pr.top, (w - 8.0f) * 2.0f, y - pr.top}, Color{255, 120, 40, static_cast<uint8_t>(30 + 60 * k)}, 200.0f);
            ctx.r.drawWorldGlow({pr.x, y - 4.0f}, pr.half * 0.6f, pr.color.withAlpha(static_cast<uint8_t>(40 + 80 * k)));
        }
        // The rod (chrome) and the head (dark steel, a band of stripes, bolts): its sheet
        // (animations/titan_press.json), the rod tiled down from its housing.
        float hy = pr.headY();
        if (pr.age < pr.warn) hy += dmath::sin(t * 60.0f + pr.x) * 1.2f;  // it shudders
        const float headTop = hy - Press::kHead;
        if (headTop > pr.top + 1.0f) {
            const float rw = 16.0f * 16.0f / 12.0f, rh = 22.0f * 16.0f / 12.0f;  // the rod is 12 of its 16 px: as wide as before
            for (float y = pr.top; y < headTop; y += rh) {
                const float seg = std::min(rh, headTop - y);
                afx.spritePart(AttackFx::Sheet::Press, "rod", 0, {pr.x - rw * 0.5f, y, rw, seg}, 0.0f, seg / rh);
            }
        }
        const float piece = 16.0f;
        afx.sprite(AttackFx::Sheet::Press, "head_l", 0, {x0 + piece * 0.5f, headTop + Press::kHead * 0.5f}, {piece, Press::kHead});
        for (float x = x0 + piece; x < x0 + w - piece; x += piece) {
            const float pw = std::min(piece, x0 + w - piece - x);
            afx.sprite(AttackFx::Sheet::Press, "head_m", 0, {x + piece * 0.5f, headTop + Press::kHead * 0.5f}, {piece, Press::kHead});
            if (pw < piece) break;
        }
        afx.sprite(AttackFx::Sheet::Press, "head_r", 0, {x0 + w - piece * 0.5f, headTop + Press::kHead * 0.5f}, {piece, Press::kHead});
        if (pr.crushing()) {
            afx.streak({x0 - 2.0f, hy - 1.5f}, {x0 + w + 2.0f, hy - 1.5f}, 12.0f, pr.color.withAlpha(200));
            ctx.lights.add({pr.x, hy - 8.0f}, 70.0f, pr.color);
        }
    }

    // Its missiles: the reticle (yellow while it follows, red once locked, the ring of the time
    // left), the missile falling in the last part of its flight, the flash of its blast.
    for (const Missile& m : missiles_) {
        const bool locked = m.locked();
        const float spin = t * (locked ? 1.5f : 4.0f) + static_cast<float>(m.index);
        const Color c = locked ? Color{255, 70, 60, 255} : Color{255, 210, 60, 255};
        if (!m.landed()) {
            const float appear = std::min(1.0f, m.age / 0.2f);
            const uint8_t a = static_cast<uint8_t>(230 * appear);
            const float r = m.radius;
            const float side = 2.0f * r * 32.0f / 22.0f;  // the reticle's ring at 22 of 32
            // Alpha blended: the reticles of a salvo lie over one another without burning white.
            afx.soft(AttackFx::Soft::Reticle, locked ? 1 : 0, m.at, {side, side}, c.withAlpha(a), BlendMode::Alpha, radToDeg(spin));
            if (locked) {
                const float left = std::clamp(1.0f - (m.age - m.track) / std::max(0.05f, m.flight), 0.0f, 1.0f);
                afx.arcRing(m.at, r + 5.0f, -1.5707963f, 6.2831853f * left, Color{255, 90, 70, 170});
                afx.soft(AttackFx::Soft::Mark, AttackFx::kShadow, m.at, {r * 2.1f, r * 2.1f}, Color{255, 60, 40, static_cast<uint8_t>(20 + 30 * (1.0f - left))});
                // The missile comes down in the last 0.45 s of its flight.
                const float fall = m.age - (m.track + m.flight - 0.45f);
                if (fall > 0.0f) {
                    const float k = std::clamp(fall / 0.45f, 0.0f, 1.0f);
                    const Vec2 tip = m.at + Vec2{-40.0f * (1.0f - k), -340.0f * (1.0f - k * k)};
                    const Vec2 tail = tip + Vec2{-12.0f, -40.0f};
                    const Vec2 d = tip - tail;
                    afx.puff(tail + Vec2{-6.0f, -18.0f}, 9.0f, static_cast<int>(t * 6.0f) + m.index, Color{200, 200, 210, 130}, BlendMode::Alpha);
                    // Its body is 19 of its 32 px, its middle 5 px ahead of the frame's: twice its size.
                    afx.sprite(AttackFx::Sheet::Fx32, "missile", static_cast<int>(t * 16.0f) + m.index, (tail + tip) * 0.5f - d.normalized() * 10.0f,
                               {64.0f, 64.0f}, Color::white(), radToDeg(dmath::atan2(d.y, d.x)));
                    ctx.r.drawWorldGlow(tail, 9.0f, Color{255, 170, 70, 220});
                    ctx.lights.add(tail, 60.0f, Color{255, 170, 70, 255});
                }
            }
            // Its launch: a streak rising out of the Titan's back.
            if (m.age < 0.5f) {
                const float k = m.age / 0.5f;
                const Vec2 a0 = m.from + Vec2{0.0f, -260.0f * k * k}, a1 = a0 + Vec2{0.0f, 26.0f};
                afx.trail(a1 + Vec2{0.0f, 20.0f}, a0, 12.0f, Color{220, 224, 232, static_cast<uint8_t>(230 * (1.0f - k))}, BlendMode::Alpha);
                ctx.r.drawWorldGlow(a1, 8.0f, Color{255, 170, 70, static_cast<uint8_t>(220 * (1.0f - k))});
            }
            ctx.lights.add(m.at, 40.0f, c);
        } else {
            const float k = std::clamp((m.age - m.track - m.flight) / Missile::kBoom, 0.0f, 1.0f);
            ctx.r.drawWorldGlow(m.at, m.radius * (1.0f + k), Color{255, 200, 120, static_cast<uint8_t>(220 * (1.0f - k))});
            afx.halo(m.at, m.radius * (0.6f + 0.8f * k), 6.0f, Color{255, 140, 60, static_cast<uint8_t>(200 * (1.0f - k))});
            afx.puff(m.at + Vec2{0.0f, -m.radius * 0.3f}, m.radius * (0.4f + 0.6f * k), m.index, Color{120, 110, 104, static_cast<uint8_t>(160 * (1.0f - k))},
                     BlendMode::Alpha);
            ctx.lights.add(m.at, m.radius * 3.0f, Color{255, 160, 80, static_cast<uint8_t>(255 * (1.0f - k))});
        }
    }

    // The jets of its vents: puffs while they hiss, then a roaring jet of white steam.
    for (const Steam& s : steams_) {
        const Rect r = s.area();
        if (s.age < s.warn) {
            const float k = s.age / std::max(0.05f, s.warn);
            for (int i = 0; i < 3; ++i) {
                const Vec2 at = s.from + Vec2{s.dir * (8.0f + 10.0f * static_cast<float>(i)) * k, -6.0f - 3.0f * static_cast<float>(i)};
                afx.puff(at, 5.0f + 4.0f * k, i, Color{240, 240, 245, static_cast<uint8_t>(110 + 60 * k)}, BlendMode::Alpha, t * 60.0f);
            }
            continue;
        }
        const float end = s.warn + s.time;
        const float fade = s.age < end ? std::min(1.0f, (s.age - s.warn) / 0.1f) : std::clamp(1.0f - (s.age - end) / 0.4f, 0.0f, 1.0f);
        if (fade <= 0.0f) continue;
        // Its jet: a soft column of steam lying along the ground, puffs billowing in it.
        afx.soft(AttackFx::Soft::Beam, afx.frameAt(AttackFx::Soft::Beam, 16.0f), r.center(), {r.h * 1.5f, r.w}, Color{255, 255, 255, static_cast<uint8_t>(70 * fade)},
                 BlendMode::Additive, 90.0f);
        for (int i = 0; i < 9; ++i) {
            const float u = (static_cast<float>(i) + 0.5f) / 9.0f;
            const float wob = dmath::sin(t * 30.0f + static_cast<float>(i) * 1.7f) * 2.5f;
            const Vec2 at{s.from.x + s.dir * u * s.length, s.from.y - s.height * (0.35f + 0.25f * u) + wob};
            afx.puff(at, s.height * (0.4f + 0.45f * u), i + static_cast<int>(t * 8.0f), Color{245, 245, 250, static_cast<uint8_t>(170 * fade * (1.0f - 0.5f * u))},
                     BlendMode::Alpha, t * 90.0f * s.dir + static_cast<float>(i) * 40.0f);
        }
        ctx.lights.add(r.center(), 70.0f, Color{230, 230, 240, static_cast<uint8_t>(200 * fade)});
    }
}

}  // namespace cosmic
