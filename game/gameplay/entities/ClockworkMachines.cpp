// Horlogerie (simulation 23): the machines — H1 Engrenage, H2 Balancier, H3 Échappement, H4 Remontoir,
// H13 Plaque de pression, H17 Aiguille, H18 Heures.

#include <algorithm>
#include <cmath>

#include "engine/resources/ResourceManager.h"
#include "game/gameplay/WorldFx.h"
#include "game/gameplay/entities/ClockworkCommon.h"
#include "game/gameplay/entities/Entities.h"
#include "game/gameplay/entities/Mechanics6.h"

namespace cosmic {

using namespace clockwork;

// =============================================================== H1 Engrenage

void GearEntity::init(GameWorld& w) {
    ClockworkEntity::init(w);
    center_ = box.center();
    radius_ = std::max(12.0f, std::min(box.w, box.h) * 0.5f);
    teeth_ = std::clamp(obj_.prop<int>("teeth", 12), 6, 48);
    speed_ = degToRad(obj_.prop<float>("speed", 40.0f));
    running_ = obj_.prop<bool>("active", true);
    setTravel(0.0);
    prevTravel_ = travel_;
    prevAngle_ = angle_;
    if (obj_.prop<bool>("solid", true)) {
        const float h = radius_ * 0.5f;
        core_ = w.physics().add({center_.x - h, center_.y - h, 2.0f * h, 2.0f * h}, ColliderKind::Solid, ColliderTag::None, this);
    }
}

void GearEntity::resolveMaster(GameWorld& w) {
    if (masterResolved_) return;
    masterResolved_ = true;
    master_ = dynamic_cast<GearEntity*>(w.entity(obj_.propStr("master")));
    if (master_ == this) master_ = nullptr;
}

void GearEntity::setTravel(double travel) {
    travel_ = travel;
    const double turn = 2.0 * 3.14159265358979323846;
    angle_ = obj_.prop<float>("phase", 0.0f) * 2.0f * kPi + static_cast<float>(std::fmod(travel_, turn));
}

double GearEntity::travelAt(float t, int depth) const {
    // A gear driven by another turns the other way, by the ratio of their teeth; else at its own speed.
    if (master_ && depth < 8) return -master_->travelAt(t, depth + 1) * static_cast<double>(master_->teeth_) / static_cast<double>(teeth_);
    return obj_.prop<bool>("active", true) ? static_cast<double>(speed_) * static_cast<double>(t) : 0.0;
}

void GearEntity::fixedUpdate(GameWorld& w, float dt) {
    resolveMaster(w);
    prevTravel_ = travel_;
    prevAngle_ = angle_;
    if (master_ && master_->master_ != this) {
        setTravel(-master_->travel_ * static_cast<double>(master_->teeth_) / static_cast<double>(teeth_));
    } else if (running_) {
        clock_ += dt;
        setTravel(travel_ + static_cast<double>(speed_) * static_cast<double>(dt));
    }
    omega_ = static_cast<float>(travel_ - prevTravel_) / kSimDt;
}

bool GearEntity::surfaceAt(float x, float& y, float& slopeDeg) const {
    const float dx = x - center_.x;
    if (std::abs(dx) > radius_ * 0.86f) return false;
    const float h = std::sqrt(std::max(0.0f, radius_ * radius_ - dx * dx));
    y = center_.y - h;
    slopeDeg = radToDeg(dmath::atan2(dx, h));
    return true;
}

void GearEntity::carry(GameWorld& w, std::vector<ClockBody>& bodies, float dt) {
    const float turnDeg = radToDeg(static_cast<float>(travel_ - prevTravel_));
    rideSurface(
        w, bodies, pads_, [this](float x, float& y, float& s) { return surfaceAt(x, y, s); },
        [&](Vec2 p) { return turned(p, center_, turnDeg) - p; }, 36.0f, 56.0f, dt);
}

bool GearEntity::handleAction(GameWorld& /*w*/, const std::string& action, const Json&) {
    if (action == "activate" || action == "enable" || action == "open") running_ = true;
    else if (action == "disable" || action == "close") running_ = false;
    else if (action == "toggle") running_ = !running_;
    else return false;
    return true;
}

void GearEntity::preview(GameWorld& w, float t) {
    resolveMaster(w);
    clock_ = t;
    setTravel(travelAt(t));
    prevTravel_ = travel_;
    prevAngle_ = angle_;
}

float GearEntity::cycleLength() const { return std::min(120.0f, std::abs(speed_) > 1e-4f ? 2.0f * kPi / std::abs(speed_) : 0.0f); }

bool GearEntity::loopReset(GameWorld& w) {
    running_ = obj_.prop<bool>("active", true);
    setTravel(0.0);
    prevTravel_ = travel_;
    prevAngle_ = angle_;
    clock_ = 0.0f;
    pads_.disableAll(w);
    return true;
}

void GearEntity::digest(std::vector<float>& out) const {
    out.push_back(angle_);
    out.push_back(static_cast<float>(travel_));
    out.push_back(running_ ? 1.0f : 0.0f);
}

void GearEntity::render(RenderContext& ctx) {
    if (!sheet_) return;
    const float deg = radToDeg(angle_);
    const float toothH = std::clamp(radius_ * 0.18f, 5.0f, 12.0f);
    const float toothW = std::clamp(2.0f * kPi * radius_ / static_cast<float>(teeth_) * 0.55f, 4.0f, 18.0f);
    const float rd = radius_ - toothH + 1.0f;
    // The teeth (each turned about the centre), then the disc and its hub.
    for (int k = 0; k < teeth_; ++k) {
        const float a = deg + 360.0f * static_cast<float>(k) / static_cast<float>(teeth_);
        const Rect dst{center_.x - toothW * 0.5f, center_.y - radius_, toothW, toothH + 2.0f};
        const Vec2 pv{toothW * 0.5f, radius_};
        drawPart(ctx, *sheet_, world_, 64.0f, {96, 0, 16, 16}, dst, Color::white(), a, &pv);
    }
    const Rect disc{center_.x - rd, center_.y - rd, 2.0f * rd, 2.0f * rd};
    const Vec2 dp{rd, rd};
    drawPart(ctx, *sheet_, world_, 64.0f, {0, 0, 64, 64}, disc, Color::white(), deg, &dp);
    const float hr = std::max(6.0f, radius_ * 0.28f);
    drawPart(ctx, *sheet_, world_, 64.0f, {64, 0, 32, 32}, {center_.x - hr, center_.y - hr, 2.0f * hr, 2.0f * hr}, Color::white(), deg * 0.0f);
    ctx.lights.add(center_, radius_ * 1.6f, shade(3).withAlphaF(running_ ? 0.6f : 0.25f));
    if (ctx.editor) {
        // Its walkable crown (the top of its teeth, until it is too steep to stand).
        Vec2 last{};
        for (int k = 0; k <= 16; ++k) {
            const float x = center_.x - radius_ * 0.86f + radius_ * 1.72f * static_cast<float>(k) / 16.0f;
            float y = 0, s = 0;
            if (!surfaceAt(x, y, s)) continue;
            if (k > 0) ctx.r.drawWorldLine(last, {x, y}, shade(3).withAlphaF(0.8f), 1.0f);
            last = {x, y};
        }
    }
}

// =============================================================== H2 Balancier

void PendulumEntity::init(GameWorld& w) {
    ClockworkEntity::init(w);
    pivot_ = {box.center().x, box.y};
    length_ = std::max(16.0f, box.h - 8.0f);
    width_ = std::max(16.0f, box.w);
    amplitude_ = degToRad(std::clamp(obj_.prop<float>("amplitude", 40.0f), 0.0f, 85.0f));
    period_ = std::max(0.3f, obj_.prop<float>("period", 3.0f));
    phase_ = obj_.prop<float>("phase", 0.0f);
    grip_ = obj_.prop<bool>("grip", true);
    running_ = obj_.prop<bool>("active", true);
    bob_ = prevBob_ = bobAt(0.0f);
    lastGrip_ = gripRect();
    collider_ = w.physics().add({bob_.x - width_ * 0.5f, bob_.y - 6.0f, width_, 4.0f}, ColliderKind::OneWay, ColliderTag::Moving, this, true);
}

Vec2 PendulumEntity::bobAt(float t) const {
    const float th = amplitude_ * dmath::sin(2.0f * kPi * (t / period_ + phase_));
    return pivot_ + Vec2{dmath::sin(th), dmath::cos(th)} * length_;
}

Rect PendulumEntity::gripRect() const {
    // The lower part of its rod, where it can be held (it follows the rod).
    const Vec2 c = pivot_ + (bob_ - pivot_) * 0.72f;
    const float h = std::max(24.0f, length_ * 0.4f);
    return {c.x - 7.0f, c.y - h * 0.5f, 14.0f, h};
}

void PendulumEntity::place(GameWorld& w, float /*dt*/) {
    prevBob_ = bob_;
    bob_ = bobAt(clock_);
    delta_ = bob_ - prevBob_;
    bobVel_ = delta_ / kSimDt;  // the world's time (a step is a step, whatever the time field)
    w.physics().setDynamicBox(collider_, {bob_.x - width_ * 0.5f, bob_.y - 6.0f, width_, 4.0f}, bobVel_);
}

void PendulumEntity::fixedUpdate(GameWorld& w, float dt) {
    lastGrip_ = gripRect();  // where the climbers hold it (set by the overlaps of the step before)
    if (running_) clock_ += dt;
    place(w, dt);
}

void PendulumEntity::carry(GameWorld& w, std::vector<ClockBody>& bodies, float /*dt*/) {
    const Rect grip = gripRect();
    const Vec2 gripMove = grip.pos() - lastGrip_.pos();
    std::array<bool, kClockSlots> now{};
    for (ClockBody& b : bodies) {
        const size_t s = static_cast<size_t>(std::clamp(b.slot, 0, kClockSlots - 1));
        const bool riding = b.ground == collider_ && !b.climbing;
        const bool holding = grip_ && b.climbing && std::abs(b.ladder.x - lastGrip_.x) < 0.01f && std::abs(b.ladder.y - lastGrip_.y) < 0.01f;
        now[s] = riding || holding;
        if (holding) {
            // Held to its rod: carried with it (never into a wall).
            const Vec2 from = b.box->pos();
            w.physics().move(*b.box, gripMove, b.opt);
            *b.prevBox = b.prevBox->translated(b.box->pos() - from);
        }
        if (attached_[s] && !now[s] && b.vel->y < 0.0f) {
            // Let go at the right moment (a jump off it): she keeps its momentum.
            b.vel->x += bobVel_.x;
            b.vel->y += std::min(0.0f, bobVel_.y);
        }
    }
    carryRiders(w, bodies, collider_, delta_, false);
    attached_ = now;
}

void PendulumEntity::onPlayerStay(GameWorld& w, float /*dt*/) {
    if (!grip_) return;
    w.player().onLadder = true;
    w.player().ladderRect = gripRect();
}

bool PendulumEntity::handleAction(GameWorld& /*w*/, const std::string& action, const Json&) {
    if (action == "activate" || action == "enable" || action == "open") running_ = true;
    else if (action == "disable" || action == "close") running_ = false;
    else if (action == "toggle") running_ = !running_;
    else return false;
    return true;
}

void PendulumEntity::preview(GameWorld& /*w*/, float t) {
    clock_ = obj_.prop<bool>("active", true) ? t : 0.0f;
    bob_ = prevBob_ = bobAt(clock_);
    lastGrip_ = gripRect();
}

bool PendulumEntity::loopReset(GameWorld& w) {
    clock_ = 0.0f;
    running_ = obj_.prop<bool>("active", true);
    bob_ = bobAt(0.0f);
    prevBob_ = bob_;
    lastGrip_ = gripRect();
    delta_ = {};
    w.physics().setDynamicBox(collider_, {bob_.x - width_ * 0.5f, bob_.y - 6.0f, width_, 4.0f}, {});
    return true;
}

void PendulumEntity::render(RenderContext& ctx) {
    if (!sheet_) return;
    const Vec2 bob = lerpv(prevBob_, bob_, ctx.alpha);
    const Vec2 d = bob - pivot_;
    const float deg = -radToDeg(dmath::atan2(d.x, d.y));
    const float len = std::sqrt(d.x * d.x + d.y * d.y);
    // The rod in tiles, turned about the pivot.
    for (float y = 0.0f; y < len - 4.0f; y += 16.0f) {
        const float h = std::min(16.0f, len - 4.0f - y);
        const Vec2 pv{4.0f, -y};
        drawPart(ctx, *sheet_, world_, 16.0f, {48, 0, 8, h}, {pivot_.x - 4.0f, pivot_.y + y, 8.0f, h}, Color::white(), deg, &pv);
    }
    drawPart(ctx, *sheet_, world_, 16.0f, {32, 0, 16, 16}, {pivot_.x - 8.0f, pivot_.y - 8.0f, 16.0f, 16.0f});
    drawPart(ctx, *sheet_, world_, 16.0f, {0, 0, 32, 16}, {bob.x - width_ * 0.5f, bob.y - 6.0f, width_, 16.0f});
    ctx.lights.add(bob + Vec2{0.0f, 4.0f}, width_ * 1.4f, shade(3).withAlphaF(0.5f));
    if (ctx.editor) {
        // Its swing: the arc its weight travels.
        Vec2 last = pivot_ + Vec2{dmath::sin(-amplitude_), dmath::cos(-amplitude_)} * length_;
        for (int k = 1; k <= 12; ++k) {
            const float a = -amplitude_ + 2.0f * amplitude_ * static_cast<float>(k) / 12.0f;
            const Vec2 q = pivot_ + Vec2{dmath::sin(a), dmath::cos(a)} * length_;
            ctx.r.drawWorldLine(last, q, shade(3).withAlphaF(0.6f), 1.0f);
            last = q;
        }
    }
}

// =============================================================== H3 Échappement

void EscapementEntity::init(GameWorld& w) {
    ClockworkEntity::init(w);
    start_ = box.pos();
    step_ = {obj_.prop<float>("dx", 0.0f), obj_.prop<float>("dy", -16.0f)};
    steps_ = std::clamp(obj_.prop<int>("steps", 4), 1, 64);
    interval_ = std::max(0.1f, obj_.prop<float>("interval", 1.0f));
    move_ = std::clamp(obj_.prop<float>("move", 0.12f), 0.01f, interval_);
    const std::string back = obj_.propStr("back", "pingpong");
    back_ = back == "rewind" ? 1 : back == "loop" ? 2 : 0;
    phase_ = obj_.prop<float>("phase", 0.0f);
    solid_ = obj_.prop<bool>("solid", false);
    running_ = obj_.prop<bool>("active", true);
    const Vec2 p = posAt(0.0f);
    box.x = p.x;
    box.y = p.y;
    prevPos_ = p;
    const Rect col = solid_ ? box : Rect{box.x, box.y, box.w, 4.0f};
    collider_ = w.physics().add(col, solid_ ? ColliderKind::Solid : ColliderKind::OneWay, ColliderTag::Moving, this, true);
}

Vec2 EscapementEntity::posAt(float t) const {
    t = std::max(0.0f, t + phase_);
    const int k = static_cast<int>(std::floor(t / interval_));
    const float in = t - static_cast<float>(k) * interval_;
    const float s = smooth(in / move_);
    const int n = steps_;
    float from = 0.0f, to = 0.0f;
    if (back_ == 0) {  // forth notch by notch, then back the same way
        const int idx = k % (2 * n);
        if (idx < n) from = static_cast<float>(idx), to = from + 1.0f;
        else from = static_cast<float>(2 * n - idx), to = from - 1.0f;
    } else {
        const int idx = k % (n + 1);
        if (idx < n) {
            from = static_cast<float>(idx), to = from + 1.0f;
        } else if (back_ == 1) {  // back in one stroke, over a whole notch
            return start_ + step_ * (static_cast<float>(n) * (1.0f - smooth(in / interval_)));
        } else {  // starts again from its place
            return start_;
        }
    }
    return start_ + step_ * (from + (to - from) * s);
}

void EscapementEntity::fixedUpdate(GameWorld& w, float dt) {
    prevPos_ = box.pos();
    if (running_) {
        const int before = static_cast<int>(std::floor((clock_ + phase_) / interval_));
        clock_ += dt;
        const int after = static_cast<int>(std::floor((clock_ + phase_) / interval_));
        if (after != before) {
            tick_ = 0.2f;
            w.playSound(after % 2 ? "sounds/story_tock.wav" : "sounds/story_tick.wav", box.center(), 0.35f);
        }
    }
    if (tick_ > 0.0f) tick_ = std::max(0.0f, tick_ - dt);
    const Vec2 p = posAt(clock_);
    delta_ = p - prevPos_;
    box.x = p.x;
    box.y = p.y;
    // « Recommence au départ »: the notch it spends folded at its place, it holds nobody.
    const float t = clock_ + phase_;
    const bool folded = back_ == 2 && static_cast<int>(std::floor(t / interval_)) % (steps_ + 1) == steps_;
    w.physics().setEnabled(collider_, !folded);
    const Rect col = solid_ ? box : Rect{box.x, box.y, box.w, 4.0f};
    w.physics().setDynamicBox(collider_, col, delta_ / kSimDt);
}

void EscapementEntity::carry(GameWorld& w, std::vector<ClockBody>& bodies, float /*dt*/) { carryRiders(w, bodies, collider_, delta_, solid_); }

bool EscapementEntity::handleAction(GameWorld& /*w*/, const std::string& action, const Json&) {
    if (action == "activate" || action == "enable" || action == "open") running_ = true;
    else if (action == "disable" || action == "close") running_ = false;
    else if (action == "toggle") running_ = !running_;
    else return false;
    return true;
}

void EscapementEntity::preview(GameWorld& /*w*/, float t) {
    clock_ = obj_.prop<bool>("active", true) ? t : 0.0f;
    const Vec2 p = posAt(clock_);
    box.x = p.x;
    box.y = p.y;
    prevPos_ = p;
}

float EscapementEntity::cycleLength() const { return interval_ * static_cast<float>(back_ == 0 ? 2 * steps_ : steps_ + 1); }

bool EscapementEntity::loopReset(GameWorld& w) {
    clock_ = 0.0f;
    running_ = obj_.prop<bool>("active", true);
    const Vec2 p = posAt(0.0f);
    box.x = p.x;
    box.y = p.y;
    prevPos_ = p;
    delta_ = {};
    w.physics().setEnabled(collider_, true);
    w.physics().setDynamicBox(collider_, solid_ ? box : Rect{box.x, box.y, box.w, 4.0f}, {});
    return true;
}

void EscapementEntity::render(RenderContext& ctx) {
    if (!sheet_) return;
    const Vec2 p = lerpv(prevPos_, box.pos(), ctx.alpha);
    const float t = clock_ + phase_;
    const bool folded = back_ == 2 && static_cast<int>(std::floor(t / interval_)) % (steps_ + 1) == steps_;
    const Color tint = folded ? Color{255, 255, 255, 70} : Color::white();
    const int cols = std::max(1, static_cast<int>(std::round(box.w / 16.0f)));
    const int rows = std::max(1, static_cast<int>(std::round(box.h / 16.0f)));
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c) {
            const int cell = cols == 1 ? 1 : (c == 0 ? 0 : (c == cols - 1 ? 2 : 1));
            drawPart(ctx, *sheet_, world_, 16.0f, {cell * 16.0f, 0, 16, 16}, {p.x + c * 16.0f, p.y + r * 16.0f, 16, 16}, tint);
        }
    // Its catch: lit while it moves (tic… tac).
    const bool moving = (t - std::floor(t / interval_) * interval_) < move_ && running_;
    drawPart(ctx, *sheet_, world_, 16.0f, {moving || tick_ > 0.0f ? 64.0f : 48.0f, 0, 16, 16},
             {p.x + box.w * 0.5f - 8.0f, p.y + box.h * 0.5f - 8.0f, 16, 16}, tint);
    if (ctx.editor) {
        const Vec2 a = start_ + box.size() * 0.5f, b = a + step_ * static_cast<float>(steps_);
        for (int k = 0; k <= steps_; ++k) ctx.r.drawWorldRect(Rect::fromCenter(a + step_ * static_cast<float>(k), {4, 4}), shade(3).withAlphaF(0.7f));
        ctx.r.drawWorldLine(a, b, shade(2).withAlphaF(0.5f), 1.0f);
    }
}

// =============================================================== H4 Remontoir

void WindingKeyEntity::init(GameWorld& w) {
    ClockworkEntity::init(w);
    targets_ = clockIds(obj_.propStr("targets"));
    duration_ = std::max(0.1f, obj_.prop<float>("duration", 6.0f));
    ramp_ = std::clamp(obj_.prop<float>("ramp", 1.5f), 0.0f, duration_);
}

float WindingKeyEntity::drive() const {
    if (spring_ <= 0.0f) return 0.0f;
    return ramp_ <= 0.0f ? 1.0f : std::clamp(spring_ / ramp_, 0.0f, 1.0f);
}

void WindingKeyEntity::wind(GameWorld& w) {
    const bool flat = spring_ <= 0.0f;
    spring_ = duration_;
    w.playSound("sounds/story_servo.wav", box.center(), 0.7f, 1.2f);
    w.particles().emit("rune_glow", box.center(), 0.8f);
    if (flat) {
        actOn(w, targets_, "open", id());
        w.emit(id(), "wound");
    }
}

bool WindingKeyEntity::onPowerHit(GameWorld& w, const std::string& /*power*/, const Rect& area) {
    if (!area.intersects(box.expanded(4.0f))) return false;
    if (cooldown_ > 0.0f) return true;
    cooldown_ = 0.3f;
    wind(w);
    return true;
}

bool WindingKeyEntity::handleAction(GameWorld& w, const std::string& action, const Json&) {
    if (action == "activate" || action == "enable" || action == "open") {
        wind(w);
    } else if (action == "disable" || action == "close") {
        if (spring_ > 0.0f) {
            spring_ = 0.0f;
            actOn(w, targets_, "close", id());
            w.emit(id(), "unwound");
        }
    } else {
        return false;
    }
    return true;
}

void WindingKeyEntity::fixedUpdate(GameWorld& w, float dt) {
    clock_ += dt;
    cooldown_ = std::max(0.0f, cooldown_ - dt);
    if (spring_ <= 0.0f) return;
    turn_ += dt * drive();
    spring_ -= dt;
    if (spring_ <= 0.0f) {
        spring_ = 0.0f;
        actOn(w, targets_, "close", id());
        w.emit(id(), "unwound");
        w.playSound("sounds/story_tock.wav", box.center(), 0.6f, 0.7f);
    }
}

void WindingKeyEntity::preview(GameWorld& /*w*/, float t) {
    // As if struck when its zone woke: its spring running down.
    clock_ = t;
    spring_ = std::max(0.0f, duration_ - t);
    const float full = std::max(0.0f, duration_ - ramp_);
    turn_ = std::min(t, full) + (t > full ? (std::min(t, duration_) - full) * 0.5f : 0.0f);
}

bool WindingKeyEntity::loopReset(GameWorld& /*w*/) {
    spring_ = 0.0f;
    turn_ = 0.0f;
    clock_ = 0.0f;
    return true;
}

void WindingKeyEntity::digest(std::vector<float>& out) const {
    out.push_back(spring_);
    out.push_back(cooldown_);
}

void WindingKeyEntity::render(RenderContext& ctx) {
    if (!sheet_) return;
    const int frame = spring_ > 0.0f ? static_cast<int>(turn_ * 6.0f) % 4 : 0;
    drawCell(ctx, frame, {16, 24}, box);
    // Its spring: a ring of beads around it, emptying as it runs down (soft dots of WorldFx: lot D of the textures).
    WorldFx fx(ctx);
    const Vec2 c = box.center();
    const float k = std::clamp(spring_ / duration_, 0.0f, 1.0f);
    const int n = 16;
    for (int i = 0; i < n; ++i) {
        const float a = degToRad(i * 360.0f / n);
        const Vec2 dir{dmath::sin(a), -dmath::cos(a)};
        const bool lit = static_cast<float>(i) < k * n;
        fx.dot(c + dir * 16.0f, 1.3f, lit ? shade(3) : shade(0).withAlphaF(0.7f));
    }
    if (spring_ > 0.0f) ctx.lights.add(c, 40.0f, shade(3));
}

// =============================================================== H13 Plaque de pression

void PressurePlateEntity::init(GameWorld& w) {
    ClockworkEntity::init(w);
    targets_ = clockIds(obj_.propStr("targets"));
    invert_ = obj_.prop<bool>("invert", false);
    // Set into the floor (its rectangle's bottom on the ground): one walks onto it, nothing to climb.
}

void PressurePlateEntity::fixedUpdate(GameWorld& w, float dt) {
    clock_ += dt;
    bool down = false;
    for (const ClockBody& b : w.clockwork().bodies(w)) {
        const Rect& r = *b.box;
        if (r.right() > box.x + 2.0f && r.x < box.right() - 2.0f && r.bottom() >= box.y - 2.0f && r.bottom() <= box.bottom() + 2.0f && b.vel->y >= -1.0f) {
            down = true;
            break;
        }
    }
    // 2.176: a push block left on it holds it down too (2.180: a carry crate set down on it as well).
    for (const auto& e : w.entities()) {
        if (down) break;
        if (dynamic_cast<const PushBlockEntity*>(e.get()) || dynamic_cast<const CarryBlockEntity*>(e.get())) {
            const Rect& r = e->box;
            down = r.right() > box.x + 2.0f && r.x < box.right() - 2.0f && r.bottom() >= box.y - 2.0f && r.bottom() <= box.bottom() + 2.0f;
        }
    }
    if (!started_) {
        started_ = true;
        if (invert_ && !down) actOn(w, targets_, "open", id());  // inverted: open while nobody stands on it
    }
    if (down == pressed_) return;
    pressed_ = down;
    actOn(w, targets_, (down != invert_) ? "open" : "close", id());
    w.emit(id(), down ? "pressed" : "released");
    w.playSound(down ? "sounds/story_clang.wav" : "sounds/lever.wav", box.center(), 0.5f, down ? 1.4f : 1.1f);
}

bool PressurePlateEntity::loopReset(GameWorld& /*w*/) { return true; }  // what stands on it says how it is

void PressurePlateEntity::digest(std::vector<float>& out) const { out.push_back(pressed_ ? 1.0f : 0.0f); }

void PressurePlateEntity::render(RenderContext& ctx) {
    if (!sheet_) return;
    // Flush with the floor: 4 px out of it at rest, 2 when someone stands on it.
    const float sink = pressed_ ? 3.0f : 4.0f;  // (the pressed frame draws its plate 3 px lower)
    const int cols = std::max(1, static_cast<int>(std::round(box.w / 32.0f)));
    for (int c = 0; c < cols; ++c)
        drawPart(ctx, *sheet_, world_, 8.0f, {pressed_ ? 32.0f : 0.0f, 0, 32, 8}, {box.x + c * box.w / cols, box.bottom() - 8.0f + sink, box.w / cols, 8.0f});
    ctx.lights.add(box.center(), 30.0f, pressed_ ? shade(3) : shade(1).withAlphaF(0.4f));
}

// =============================================================== H17 Aiguille

void ClockHandEntity::init(GameWorld& w) {
    ClockworkEntity::init(w);
    pivot_ = box.center();
    length_ = std::max(16.0f, obj_.prop<float>("length", 160.0f));
    back_ = std::max(0.0f, obj_.prop<float>("back", 32.0f));
    speed_ = obj_.prop<float>("speed", 20.0f);
    start_ = obj_.prop<float>("angle", 90.0f);
    ticks_ = std::clamp(obj_.prop<int>("ticks", 0), 0, 360);
    maxSlope_ = std::clamp(obj_.prop<float>("maxSlope", 40.0f), 5.0f, 75.0f);
    running_ = obj_.prop<bool>("active", true);
    angle_ = prevAngle_ = angleAt(0.0f);
}

float ClockHandEntity::angleAt(float t) const {
    if (ticks_ <= 0) return start_ + speed_ * t;
    // A notch at a time, like the seconds hand: it jumps, then waits.
    const float step = 360.0f / static_cast<float>(ticks_);
    const float period = std::abs(speed_) > 1e-3f ? step / std::abs(speed_) : 1e9f;
    const float k = std::floor(t / period);
    const float moveFor = std::min(0.15f, period * 0.5f);
    const float s = smooth((t - k * period) / moveFor);
    return start_ + signf(speed_) * step * (k + s);
}

void ClockHandEntity::fixedUpdate(GameWorld& /*w*/, float dt) {
    prevAngle_ = angle_;
    if (running_) clock_ += dt;
    angle_ = angleAt(clock_);
    omega_ = (angle_ - prevAngle_) / kSimDt;
}

bool ClockHandEntity::surfaceAt(float x, float& y, float& slopeDeg) const {
    const float a = degToRad(angle_);
    const Vec2 d{dmath::sin(a), -dmath::cos(a)};
    // The upper edge of its bar (4 px from its axis line).
    Vec2 n{d.y, -d.x};
    if (n.y > 0.0f) n = n * -1.0f;
    if (n.y > -0.02f) return false;  // upright: nothing to stand on
    Vec2 p0 = pivot_ - d * back_ + n * 4.0f, p1 = pivot_ + d * length_ + n * 4.0f;
    if (p0.x > p1.x) std::swap(p0, p1);
    if (p1.x - p0.x < 2.0f || x < p0.x || x > p1.x) return false;
    y = p0.y + (x - p0.x) * (p1.y - p0.y) / (p1.x - p0.x);
    slopeDeg = radToDeg(dmath::atan2(p1.y - p0.y, p1.x - p0.x));
    return true;
}

void ClockHandEntity::carry(GameWorld& w, std::vector<ClockBody>& bodies, float dt) {
    const float turnDeg = angle_ - prevAngle_;
    rideSurface(
        w, bodies, pads_, [this](float x, float& y, float& s) { return surfaceAt(x, y, s); },
        [&](Vec2 p) { return turned(p, pivot_, turnDeg) - p; }, maxSlope_, std::min(82.0f, maxSlope_ + 26.0f), dt);
}

bool ClockHandEntity::handleAction(GameWorld& /*w*/, const std::string& action, const Json&) {
    if (action == "activate" || action == "enable" || action == "open") running_ = true;
    else if (action == "disable" || action == "close") running_ = false;
    else if (action == "toggle") running_ = !running_;
    else return false;
    return true;
}

void ClockHandEntity::preview(GameWorld& /*w*/, float t) {
    clock_ = obj_.prop<bool>("active", true) ? t : 0.0f;
    angle_ = prevAngle_ = angleAt(clock_);
}

float ClockHandEntity::cycleLength() const { return std::abs(speed_) > 1e-3f ? std::min(120.0f, 360.0f / std::abs(speed_)) : 0.0f; }

bool ClockHandEntity::loopReset(GameWorld& w) {
    clock_ = 0.0f;
    running_ = obj_.prop<bool>("active", true);
    angle_ = prevAngle_ = angleAt(0.0f);
    pads_.disableAll(w);
    return true;
}

void ClockHandEntity::digest(std::vector<float>& out) const {
    out.push_back(clock_);
    out.push_back(running_ ? 1.0f : 0.0f);
}

void ClockHandEntity::render(RenderContext& ctx) {
    if (!sheet_) return;
    const float deg = lerpf(prevAngle_, angle_, ctx.alpha) - 90.0f;  // the sheet's bar points right (three o'clock)
    const float total = back_ + length_;
    for (float x = 0.0f; x < total; x += 16.0f) {
        const float wpart = std::min(16.0f, total - x);
        const bool tip = x + 16.0f >= total, tail = x == 0.0f && back_ > 8.0f;
        const float col = tip ? 16.0f : tail ? 32.0f : 0.0f;
        const Vec2 pv{back_ - x, 8.0f};
        drawPart(ctx, *sheet_, world_, 16.0f, {col, 0, wpart, 16}, {pivot_.x - back_ + x, pivot_.y - 8.0f, wpart, 16.0f}, Color::white(), deg, &pv);
    }
    drawPart(ctx, *sheet_, world_, 16.0f, {48, 0, 16, 16}, {pivot_.x - 8.0f, pivot_.y - 8.0f, 16, 16});
    ctx.lights.add(pivot_, 48.0f, shade(3).withAlphaF(0.6f));
    if (ctx.editor) ctx.r.drawWorldCircle(pivot_, length_, shade(3).withAlphaF(0.35f), 1.0f);
}

// =============================================================== H18 Heures

void HourClockEntity::init(GameWorld& w) {
    ClockworkEntity::init(w);
    hour_ = std::max(0.1f, obj_.prop<float>("hour", 2.0f));
    start_ = std::clamp(obj_.prop<int>("start", 12), 1, 12);
    entries_ = clockIds(obj_.propStr("targets"));
    hours_ = obj_.propStr("hours", "3-5");
    activeMode_ = obj_.propStr("mode", "open") == "active";
    state_.assign(entries_.size(), -1);
    shown_ = hourAt(0.0f);
}

void HourClockEntity::setEntries(std::vector<std::string> entries) {
    entries_ = std::move(entries);
    state_.assign(entries_.size(), -1);
}

int HourClockEntity::hourAt(float t) const {
    const int h = start_ + static_cast<int>(std::floor(std::max(0.0f, t) / hour_));
    return (h - 1) % 12 + 1;
}

bool HourClockEntity::openAt(const std::string& entry, int hour) const {
    const size_t at = entry.find('@');
    return hourInWindow(at == std::string::npos ? hours_ : entry.substr(at + 1), hour);
}

void HourClockEntity::apply(GameWorld& w, bool /*first*/) {
    for (size_t i = 0; i < entries_.size(); ++i) {
        const int8_t open = openAt(entries_[i], shown_) ? 1 : 0;
        if (state_[i] == open) continue;
        state_[i] = open;
        const char* action = open ? (activeMode_ ? "enable" : "open") : (activeMode_ ? "disable" : "close");
        actOn(w, {entries_[i]}, action, id());
    }
}

void HourClockEntity::fixedUpdate(GameWorld& w, float dt) {
    clock_ += dt;
    const int h = hourAt(clock_);
    if (!started_) {
        started_ = true;
        shown_ = h;
        apply(w, true);
        return;
    }
    if (h == shown_) return;
    shown_ = h;
    w.emit(id(), "hour", {{"hour", h}});
    w.playSound(h % 2 ? "sounds/story_tick.wav" : "sounds/story_tock.wav", box.center(), 0.6f);
    if (h == 12) w.playSound("sounds/story_gong.wav", box.center(), 0.5f);
    apply(w, false);
}

void HourClockEntity::preview(GameWorld& w, float t) {
    clock_ = t;
    shown_ = hourAt(t);
    // The doors it opens, as they will be then (the editor's preview only: nothing else reads them).
    for (const std::string& e : entries_)
        if (auto* d = dynamic_cast<DoorEntity*>(w.entity(clockIdOf(e))); d && !activeMode_) d->setOpen(w, openAt(e, shown_), true);
}

bool HourClockEntity::loopReset(GameWorld& /*w*/) {
    clock_ = 0.0f;
    started_ = false;
    std::fill(state_.begin(), state_.end(), static_cast<int8_t>(-1));
    shown_ = hourAt(0.0f);
    return true;
}

void HourClockEntity::digest(std::vector<float>& out) const {
    out.push_back(clock_);
    out.push_back(static_cast<float>(shown_));
}

void HourClockEntity::render(RenderContext& ctx) {
    if (!sheet_) return;
    const float s = std::min(box.w, box.h);
    const Rect face{box.center().x - s * 0.5f, box.center().y - s * 0.5f, s, s};
    drawPart(ctx, *sheet_, world_, 48.0f, {0, 0, 48, 48}, face);
    const Vec2 c = face.center();
    // The hours of its default window, lit on the rim (soft dots of WorldFx: lot D of the textures).
    WorldFx fx(ctx);
    for (int h = 1; h <= 12; ++h) {
        if (!hourInWindow(hours_, h)) continue;
        const float a = degToRad(h * 30.0f);
        fx.dot(c + Vec2{dmath::sin(a), -dmath::cos(a)} * (s * 0.40f), std::max(1.5f, s * 0.05f), shade(3).withAlphaF(h == shown_ ? 1.0f : 0.55f));
    }
    // Its hand jumps from one hour to the next (a short swing at the turn of the hour).
    const float into = clock_ - std::floor(clock_ / hour_) * hour_;
    const float swing = clock_ > 0.0f ? smooth(into / std::min(0.2f, hour_ * 0.5f)) : 1.0f;
    const float deg = (static_cast<float>(shown_ % 12) - 1.0f + swing) * 30.0f;
    const Vec2 pv{4.0f * s / 48.0f, s * 0.5f};
    drawPart(ctx, *sheet_, world_, 48.0f, {48, 0, 8, 24}, {c.x - 4.0f * s / 48.0f, c.y - s * 0.5f, 8.0f * s / 48.0f, s * 0.5f}, Color::white(), deg, &pv);
    ctx.lights.add(c, s * 1.2f, shade(3).withAlphaF(0.6f));
}

}  // namespace cosmic
