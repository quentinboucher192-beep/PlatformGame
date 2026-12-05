#include "game/gameplay/Clockwork.h"

#include <algorithm>
#include <cmath>

#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/ClockworkEntities.h"
#include "game/gameplay/entities/Entities.h"

namespace cosmic {

namespace {
// The BIOMES of tools/assetgen/environment/story_horloger_art.py: dark, base, light, its lights.
constexpr uint32_t kBiomes[kClockWorlds][4] = {
    {0x1a5a30, 0x3fa85a, 0x8fe8a0, 0xc8ffb0},  // serre
    {0x2f6aa8, 0x80c8f2, 0xe0f6ff, 0xe6fffb},  // glacier
    {0x6a2208, 0xe0701e, 0xffd070, 0xffe6a0},  // forge
    {0x3a2062, 0x8a52c8, 0xd6a8ff, 0xf0c8ff},  // ruines
    {0x4a4e5c, 0x9aa0ae, 0xe6eaf2, 0xffffff},  // archives
    {0x9a8048, 0xe8d49a, 0xfff8dc, 0xfff2c0},  // cadran
};
const char* const kWorldIds[kClockWorlds] = {"serre", "glacier", "forge", "ruines", "archives", "cadran"};
}  // namespace

int clockWorldIndex(const std::string& id) {
    for (int i = 0; i < kClockWorlds; ++i)
        if (id == kWorldIds[i]) return i;
    return kClockWorlds - 1;
}

Color clockWorldColor(int world, int shade) {
    const uint32_t v = kBiomes[std::clamp(world, 0, kClockWorlds - 1)][std::clamp(shade, 0, 3)];
    return Color{static_cast<uint8_t>(v >> 16), static_cast<uint8_t>((v >> 8) & 0xff), static_cast<uint8_t>(v & 0xff), 255};
}

bool TimeRegion::contains(Vec2 p) const {
    if (!ellipse) return area.contains(p);
    const float rx = area.w * 0.5f, ry = area.h * 0.5f;
    if (rx <= 0.0f || ry <= 0.0f) return false;
    const float dx = (p.x - (area.x + rx)) / rx, dy = (p.y - (area.y + ry)) / ry;
    return dx * dx + dy * dy <= 1.0f;
}

void Clockwork::clear() {
    active_ = false;
    clock_.clear();
    regions_.clear();
    inputs_.clear();
    echoes_.clear();
    shotSteps_.clear();
    frozenShots_ = 0;
}

void Clockwork::load(GameWorld& w) {
    clear();
    for (auto& e : w.entities())
        if (auto* c = dynamic_cast<ClockworkEntity*>(e.get())) clock_.push_back(c);
    active_ = !clock_.empty();
}

void Clockwork::beginStep(GameWorld& w, const PlayerInput* inputs, int count) {
    inputs_.assign(inputs, inputs + std::max(0, count));
    regions_.clear();
    for (ClockworkEntity* c : clock_)
        if (!c->removed && w.zoneAwake(c->zone)) c->timeRegions(regions_);
    for (auto& e : w.entities()) e->timeScale = e->timeImmune() || regions_.empty() ? 1.0f : scaleAt(e->box.center(), e.get());
    // H4: what a winding key drives lives at the pace of its spring (it slows down, then stops when it is flat).
    for (ClockworkEntity* c : clock_) {
        if (c->removed || !c->drivesTargets()) continue;
        const float k = c->drive();
        for (const std::string& id : clockIds(c->object().propStr("targets")))
            if (LevelEntity* t = w.entity(clockIdOf(id))) t->timeScale *= k;
    }
}

float Clockwork::scaleAt(Vec2 p, const LevelEntity* self) const {
    float f = 1.0f;
    for (const TimeRegion& r : regions_)
        if (r.source != self && r.contains(p)) f *= r.factor;
    return f;
}

float Clockwork::bodyScaleAt(Vec2 p) const {
    float f = 1.0f;
    for (const TimeRegion& r : regions_)
        if (r.factor > 0.0f && r.contains(p)) f *= r.factor;
    return f;
}

const PlayerInput& Clockwork::input(int i) const {
    return i >= 0 && i < static_cast<int>(inputs_.size()) ? inputs_[static_cast<size_t>(i)] : none_;
}

float Clockwork::enemyScale(const Enemy& e) const { return regions_.empty() ? 1.0f : scaleAt(e.center()); }

std::vector<ClockBody> Clockwork::bodies(GameWorld& w) {
    std::vector<ClockBody> out;
    auto addPlayer = [&](Player& p, int i) {
        if (!p.alive() || p.respawning()) return;
        ClockBody b;
        b.box = &p.box;
        b.prevBox = &p.prevBox;
        b.vel = &p.vel;
        b.ground = p.groundCollider();
        b.opt = p.moveOptions();
        b.slot = i;
        b.climbing = p.state() == PlayerState::Climb;
        b.ladder = p.ladderRect;
        b.grounded = p.grounded();
        out.push_back(b);
    };
    if (w.teamSize() <= 1) {
        addPlayer(w.playerAt(0), 0);
    } else {
        for (int i = 0; i < w.teamSize() && i < 8; ++i)
            if (w.member(i).presence == GameWorld::Presence::Playing) addPlayer(w.playerAt(i), i);
    }
    for (EchoBody& e : echoes_) {
        if (!e.shown()) continue;
        ClockBody b;
        b.box = &e.box;
        b.prevBox = &e.prevBox;
        b.vel = &e.vel;
        b.ground = e.ground;
        b.opt.ignoreTags = ColliderTag::Teammate;
        b.opt.dropThrough = e.dropThrough > 0.0f;
        b.slot = 8 + std::clamp(e.player, 0, 7);
        b.echo = true;
        b.grounded = e.grounded;
        out.push_back(b);
    }
    return out;
}

void Clockwork::carry(GameWorld& w, float dt) {
    // The echoes on the level's moving platforms, as the players (GameWorld::carryBodies).
    for (EchoBody& e : echoes_) {
        if (!e.shown() || !e.grounded || !e.ground) continue;
        for (auto& ent : w.entities()) {
            auto* mp = dynamic_cast<MovingPlatformEntity*>(ent.get());
            if (!mp || mp->colliderId() != e.ground) continue;
            const Vec2 d = mp->lastDelta();
            MoveOptions opt;
            opt.ignoreTags = ColliderTag::Teammate;
            w.physics().move(e.box, {d.x, 0.0f}, opt);
            e.box.y += d.y;
            e.prevBox = e.prevBox.translated(d);
            break;
        }
    }
    std::vector<ClockBody> list = bodies(w);
    for (ClockworkEntity* c : clock_)
        if (!c->removed && w.zoneAwake(c->zone)) c->carry(w, list, dt);
}

void Clockwork::restartEchoes(const LevelEntity* loop, std::vector<EchoBody> fresh) {
    echoes_.erase(std::remove_if(echoes_.begin(), echoes_.end(), [&](const EchoBody& e) { return e.loop == loop; }), echoes_.end());
    for (EchoBody& e : fresh) echoes_.push_back(std::move(e));
}

void Clockwork::stepEchoes(GameWorld& w, float dt) {
    for (EchoBody& e : echoes_) {
        if (!e.alive) continue;
        if (e.tick < e.start) {
            ++e.tick;
            continue;
        }
        stepEcho(w, e, dt * bodyScaleAt(e.box.center()));
        ++e.tick;
    }
    echoes_.erase(std::remove_if(echoes_.begin(), echoes_.end(), [](const EchoBody& e) { return !e.alive; }), echoes_.end());
}

void Clockwork::stepEcho(GameWorld& w, EchoBody& e, float dt) {
    // The movement of Nova (Player::stepMovement: run, jump and its buffer, coyote time, the double jump, the cut of a
    // jump, a fall through a one-way platform), played with the inputs the player gave a turn before.
    const PlayerConfig& cfg = w.playerAt(0).config();
    const size_t idx = static_cast<size_t>(e.tick - e.start);
    const PlayerInput in = idx < e.inputs.size() ? e.inputs[idx].toPlayerInput() : PlayerInput{};
    e.prevBox = e.box;
    e.coyote = std::max(0.0f, e.coyote - dt);
    e.jumpBuffer = std::max(0.0f, e.jumpBuffer - dt);
    e.dropThrough = std::max(0.0f, e.dropThrough - dt);
    if (in.isPressed(Action::Jump)) e.jumpBuffer = cfg.jumpBuffer;
    const float mx = in.move.x;
    float target = mx * cfg.maxRunSpeed;
    if (std::abs(mx) > 0.05f && std::abs(mx) < 0.6f) target = signf(mx) * std::max(cfg.walkSpeed * std::abs(mx) / 0.6f, 20.0f);
    float accel;
    if (e.grounded) {
        if (std::abs(target) < 0.01f) accel = cfg.groundDeceleration;
        else if (e.vel.x != 0.0f && signf(target) != signf(e.vel.x)) accel = cfg.turnAcceleration;
        else accel = std::abs(target) > std::abs(e.vel.x) ? cfg.groundAcceleration : cfg.groundDeceleration;
    } else {
        accel = (std::abs(target) > 0.01f ? cfg.airAcceleration : cfg.airDeceleration) * cfg.airControl;
    }
    e.vel.x = approach(e.vel.x, target, accel * dt);
    if (std::abs(mx) > 0.1f) e.facing = signf(mx);
    float g = cfg.gravity();
    if (e.vel.y > 0.0f) g *= cfg.fallGravityMultiplier;
    else if (std::abs(e.vel.y) < cfg.apexThreshold && in.isHeld(Action::Jump)) g *= cfg.apexGravityMultiplier;
    const float maxFall = in.move.y > 0.5f ? cfg.fastFallSpeed : cfg.maxFallSpeed;
    e.vel.y = std::min(e.vel.y + g * dt, maxFall);
    if (e.jumpCut && !in.isHeld(Action::Jump) && e.vel.y < 0.0f) {
        e.vel.y *= cfg.jumpCutMultiplier;
        e.jumpCut = false;
    }
    if (e.vel.y >= 0.0f) e.jumpCut = false;
    MoveOptions opt;
    opt.ignoreTags = ColliderTag::Teammate;
    if (e.grounded && e.jumpBuffer > 0.0f && in.move.y > 0.5f) {
        const Collider* ground = w.physics().groundBelow(e.box, opt);
        if (ground && ground->kind == ColliderKind::OneWay) {
            e.dropThrough = 0.22f;
            e.jumpBuffer = 0.0f;
            e.grounded = false;
            e.box.y += 1.0f;
        }
    }
    if (e.jumpBuffer > 0.0f) {
        if (e.grounded || e.coyote > 0.0f) {
            e.vel.y = -cfg.jumpVelocity();
            e.grounded = false;
            e.coyote = 0.0f;
            e.jumpBuffer = 0.0f;
            e.jumpCut = true;
        } else if (e.airJumps > 0) {
            --e.airJumps;
            e.vel.y = -cfg.doubleJumpVelocity();
            e.jumpBuffer = 0.0f;
            e.jumpCut = true;
        }
    }
    opt.dropThrough = e.dropThrough > 0.0f;
    const bool was = e.grounded;
    const MoveResult r = w.physics().move(e.box, e.vel * dt, opt);
    if (r.hitLeft || r.hitRight) e.vel.x = 0.0f;
    if (r.hitTop && e.vel.y < 0.0f) e.vel.y = 0.0f;
    if (r.hitBottom) {
        e.grounded = true;
        e.ground = r.groundId;
        if (e.vel.y > 0.0f) e.vel.y = 0.0f;
    } else if (e.vel.y >= 0.0f) {
        const Collider* gr = w.physics().groundBelow(e.box, opt);
        e.grounded = gr != nullptr;
        e.ground = gr ? gr->id : 0;
    } else {
        e.grounded = false;
        e.ground = 0;
    }
    if (was && !e.grounded && e.vel.y >= 0.0f) e.coyote = cfg.coyoteTime;
    if (e.grounded) e.airJumps = cfg.airJumps;
    // What it touches: a lever (Interagir, on the ground), a winding key or an hourglass (Attaque).
    if (e.levers && in.isPressed(Action::Interact) && e.grounded) {
        LevelEntity* best = nullptr;
        float bestD = 1e9f;
        for (auto& ent : w.entities()) {
            if (ent->removed || !ent->active || ent->type() != "lever" || !ent->interactable()) continue;
            if (!ent->box.expanded(8.0f).intersects(e.box)) continue;
            const float d = distance(ent->box.center(), e.box.center());
            if (d < bestD) bestD = d, best = ent.get();
        }
        if (best) best->interact(w);
    }
    if (in.isPressed(Action::Attack)) {
        const Rect slash = e.facing > 0.0f ? Rect{e.box.right(), e.box.y - 4.0f, cfg.attackRange.x, cfg.attackRange.y}
                                           : Rect{e.box.x - cfg.attackRange.x, e.box.y - 4.0f, cfg.attackRange.x, cfg.attackRange.y};
        for (ClockworkEntity* c : clock_)
            if (!c->removed && (c->type() == "winding_key" || c->type() == "frozen_hourglass")) c->onPowerHit(w, "melee", slash);
    }
    if (e.box.y > w.level().effectiveKillY()) e.alive = false;  // it falls out of the level: gone until the next turn
}

void Clockwork::syncFrozenShots(GameWorld& w) {
    int n = 0;
    if (!regions_.empty())
        for (const Projectile& p : w.projectiles()) {
            if (!p.alive || scaleAt(p.pos) > 0.0f) continue;
            // H10: a shot frozen in time no longer hurts and is a step (a one-way platform on its top).
            const float half = std::max(8.0f, p.radius + 3.0f);
            const Rect top{p.pos.x - half, p.pos.y - p.radius - 1.0f, half * 2.0f, 4.0f};
            if (n >= static_cast<int>(shotSteps_.size())) {
                shotSteps_.push_back(w.physics().add(top, ColliderKind::OneWay, ColliderTag::Moving, nullptr, true));
            } else {
                w.physics().setDynamicBox(shotSteps_[static_cast<size_t>(n)], top, {});
                w.physics().setEnabled(shotSteps_[static_cast<size_t>(n)], true);
            }
            ++n;
        }
    for (size_t k = static_cast<size_t>(n); k < shotSteps_.size(); ++k) w.physics().setEnabled(shotSteps_[k], false);
    frozenShots_ = n;
}

void Clockwork::digest(std::vector<float>& out) const {
    out.push_back(static_cast<float>(echoes_.size()));
    for (const EchoBody& e : echoes_) {
        out.push_back(e.box.x);
        out.push_back(e.box.y);
        out.push_back(e.vel.x);
        out.push_back(e.vel.y);
        out.push_back(static_cast<float>(e.tick));
    }
    out.push_back(static_cast<float>(frozenShots_));
}

}  // namespace cosmic
