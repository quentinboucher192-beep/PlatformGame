// Horlogerie (simulation 23): the time itself — H5 Champ temporel, H10 Sablier gelé, H11 Boucle, H12 Écho de Nova,
// H16 Seconde suspendue and its pages.

#include <algorithm>
#include <cmath>

#include "engine/resources/ResourceManager.h"
#include "game/gameplay/entities/ClockworkCommon.h"
#include "game/gameplay/entities/Entities.h"

namespace cosmic {

using namespace clockwork;

namespace {
void ellipseLine(RenderContext& ctx, const Rect& r, Color c, float thick, float wobble, float t) {
    const Vec2 cc = r.center();
    const int n = 40;
    Vec2 last{};
    for (int k = 0; k <= n; ++k) {
        const float a = 2.0f * kPi * static_cast<float>(k) / static_cast<float>(n);
        const float wob = 1.0f + wobble * dmath::sin(a * 5.0f + t * 2.0f);
        const Vec2 p{cc.x + dmath::cos(a) * r.w * 0.5f * wob, cc.y + dmath::sin(a) * r.h * 0.5f * wob};
        if (k > 0) ctx.r.drawWorldLine(last, p, c, thick);
        last = p;
    }
}
}  // namespace

// =============================================================== H5 Champ temporel

void TimeFieldEntity::init(GameWorld& w) {
    ClockworkEntity::init(w);
    fx_ = w.resources().texture("sprites/objects/clockwork/temps_fx.png");
    factor_ = std::clamp(obj_.prop<float>("factor", 0.5f), 0.05f, 4.0f);
    on_ = obj_.prop<bool>("active", true);
}

void TimeFieldEntity::fixedUpdate(GameWorld& /*w*/, float dt) { clock_ += dt; }

void TimeFieldEntity::timeRegions(std::vector<TimeRegion>& out) const {
    if (!on_) return;
    TimeRegion r;
    r.area = box;
    r.ellipse = true;
    r.factor = factor_;
    r.source = this;
    out.push_back(r);
}

bool TimeFieldEntity::handleAction(GameWorld& /*w*/, const std::string& action, const Json&) {
    if (action == "activate" || action == "enable" || action == "open") on_ = true;
    else if (action == "disable" || action == "close") on_ = false;
    else if (action == "toggle") on_ = !on_;
    else return false;
    return true;
}

bool TimeFieldEntity::loopReset(GameWorld& /*w*/) {
    on_ = obj_.prop<bool>("active", true);
    return true;
}

void TimeFieldEntity::digest(std::vector<float>& out) const { out.push_back(on_ ? 1.0f : 0.0f); }

void TimeFieldEntity::render(RenderContext& ctx) {
    const bool slow = factor_ < 1.0f;
    const Color rim = slow ? shade(2) : shade(3);
    const float a = on_ ? 1.0f : 0.25f;
    const Vec2 c = box.center();
    if (fx_) {
        // The bubble, a texture (tools/assetgen/environment/horloger_glace_fx.py): its soft skin, its rings drifting in (slow
        // time) or out (fast time), in the colours of its world.
        const int n = static_cast<int>(std::floor(clock_ * 4.0f)) % 6;
        const Rect src{static_cast<float>((slow ? n : 5 - n) * 128), 0.0f, 128.0f, 128.0f};
        ctx.r.drawWorldTexture(*fx_, &src, box, rim.withAlphaF(0.9f * a));
    } else {
        // The bubble: its skin, rings drifting in (slow time) or out (fast time).
        ellipseLine(ctx, box, rim.withAlphaF(0.75f * a), 1.5f, 0.015f, clock_);
        for (int k = 0; k < 3; ++k) {
            float f = wrap(clock_ * 0.25f * (slow ? -1.0f : 1.0f) + static_cast<float>(k) / 3.0f, 1.0f);
            const Rect ring = Rect::fromCenter(c, {box.w * f, box.h * f});
            ellipseLine(ctx, ring, rim.withAlphaF(0.35f * a * (1.0f - f)), 1.0f, 0.0f, 0.0f);
        }
    }
    ctx.r.drawWorldGlow(c, std::min(box.w, box.h) * 0.55f, shade(1).withAlphaF(0.18f * a));
    if (sheet_) drawCell(ctx, slow ? 0 : 1, {32, 32}, Rect::fromCenter(c, {32, 32}), Color::white().withAlphaF(0.85f * a));
    ctx.lights.add(c, std::min(box.w, box.h) * 0.6f, rim.withAlphaF(0.5f * a));
}

// =============================================================== H10 Sablier gelé

void FrozenHourglassEntity::init(GameWorld& w) {
    ClockworkEntity::init(w);
    fx_ = w.resources().texture("sprites/objects/clockwork/temps_fx.png");
    radius_ = std::max(8.0f, obj_.prop<float>("radius", 120.0f));
    duration_ = std::max(0.1f, obj_.prop<float>("duration", 4.0f));
    cooldown_ = std::max(0.0f, obj_.prop<float>("cooldown", 1.0f));
}

void FrozenHourglassEntity::strike(GameWorld& w) {
    if (frozen_ > 0.0f || recharge_ > 0.0f) return;
    frozen_ = duration_;
    w.playSound("sounds/freeze.wav", box.center(), 0.9f);
    w.particles().emit("frost_burst", box.center(), 1.2f);
    w.emit(id(), "frozen");
}

bool FrozenHourglassEntity::onPowerHit(GameWorld& w, const std::string& /*power*/, const Rect& area) {
    if (!area.intersects(box.expanded(4.0f))) return false;
    strike(w);
    return true;
}

bool FrozenHourglassEntity::handleAction(GameWorld& w, const std::string& action, const Json&) {
    if (action != "activate" && action != "enable" && action != "open") return false;
    strike(w);
    return true;
}

void FrozenHourglassEntity::fixedUpdate(GameWorld& w, float dt) {
    clock_ += dt;
    if (frozen_ > 0.0f) {
        frozen_ -= dt;
        if (frozen_ <= 0.0f) {
            frozen_ = 0.0f;
            recharge_ = cooldown_;
            w.playSound("sounds/story_tock.wav", box.center(), 0.7f);
        }
    } else if (recharge_ > 0.0f) {
        recharge_ = std::max(0.0f, recharge_ - dt);
    }
}

void FrozenHourglassEntity::timeRegions(std::vector<TimeRegion>& out) const {
    if (frozen_ <= 0.0f) return;
    TimeRegion r;
    r.area = Rect::fromCenter(box.center(), {radius_ * 2.0f, radius_ * 2.0f});
    r.ellipse = true;
    r.factor = 0.0f;
    r.source = this;
    out.push_back(r);
}

void FrozenHourglassEntity::preview(GameWorld& /*w*/, float t) {
    // As if struck when its zone woke.
    clock_ = t;
    frozen_ = std::max(0.0f, duration_ - t);
    recharge_ = frozen_ > 0.0f ? 0.0f : std::max(0.0f, cooldown_ - (t - duration_));
}

bool FrozenHourglassEntity::loopReset(GameWorld& /*w*/) {
    frozen_ = recharge_ = 0.0f;
    return true;
}

void FrozenHourglassEntity::digest(std::vector<float>& out) const {
    out.push_back(frozen_);
    out.push_back(recharge_);
}

void FrozenHourglassEntity::render(RenderContext& ctx) {
    const Vec2 c = box.center();
    if (frozen_ > 0.0f) {
        // The frozen bubble, its rim shrinking as the time comes back.
        const float k = std::clamp(frozen_ / duration_, 0.0f, 1.0f);
        if (fx_) {
            // A texture (tools/assetgen/environment/horloger_glace_fx.py): its rim of frost, its inner rim closing.
            const int n = std::clamp(static_cast<int>((1.0f - k) * 6.0f), 0, 5);
            const Rect src{static_cast<float>((6 + n) * 128), 0.0f, 128.0f, 128.0f};
            ctx.r.drawWorldTexture(*fx_, &src, Rect::fromCenter(c, {radius_ * 2.0f, radius_ * 2.0f}), shade(3).withAlphaF(0.9f));
        } else {
            ctx.r.fillWorldCircle(c, radius_, shade(2).withAlphaF(0.10f));
            ctx.r.drawWorldCircle(c, radius_, shade(3).withAlphaF(0.8f), 1.5f);
            ctx.r.drawWorldCircle(c, radius_ * k, shade(1).withAlphaF(0.55f), 1.0f);
        }

        ctx.lights.add(c, radius_ * 0.8f, shade(3).withAlphaF(0.5f));
    } else if (ctx.editor) {
        ctx.r.drawWorldCircle(c, radius_, shade(2).withAlphaF(0.4f), 1.0f);
    }
    if (!sheet_) return;
    const int frame = frozen_ > 0.0f ? 0 : recharge_ > 0.0f ? 3 : 1 + static_cast<int>(clock_ * 4.0f) % 2;
    drawCell(ctx, frame, {24, 32}, box);
    ctx.lights.add(c, 36.0f, shade(3).withAlphaF(frozen_ > 0.0f ? 0.9f : 0.4f));
}

// =============================================================== H11 Boucle

void TimeLoopEntity::init(GameWorld& w) {
    ClockworkEntity::init(w);
    fx_ = w.resources().texture("sprites/objects/clockwork/boucle_fx.png");
    period_ = std::max(0.5f, obj_.prop<float>("period", 8.0f));
    phase_ = std::max(0.0f, obj_.prop<float>("phase", 0.0f));
    linked_ = clockIds(obj_.propStr("targets"));
    echoes_.clear();
    for (const LevelObject& o : w.level().objects)
        if (o.type == "nova_echo" && o.propStr("loop") == id()) {
            echoes_.push_back(o.id);
            levers_ = o.prop<bool>("levers", true);
        }
    tracks_.assign(GameWorld::kMaxTeam, Track{});
    turns_ = static_cast<int>(std::floor(phase_ / period_));
}

void TimeLoopEntity::record(GameWorld& w) {
    if (echoes_.empty()) return;
    const size_t cap = static_cast<size_t>(period_ * 120.0f * 4.0f) + 240;
    for (int i = 0; i < w.teamSize() && i < GameWorld::kMaxTeam; ++i) {
        Track& tr = tracks_[static_cast<size_t>(i)];
        if (!tr.started) {
            const Player& p = w.playerAt(i);
            const bool playing = w.teamSize() <= 1 || w.member(i).presence == GameWorld::Presence::Playing;
            if (!playing || !p.alive() || p.respawning() || !box.contains(p.center())) continue;
            tr.started = true;
            tr.start = ticks_;
            tr.box = p.box;
            tr.vel = p.vel;
            tr.facing = p.facing;
        }
        if (tr.inputs.size() < cap) tr.inputs.push_back(InputFrame::fromPlayerInput(w.clockwork().input(i)));
    }
}

void TimeLoopEntity::turn(GameWorld& w) {
    ticks_ = 0;
    w.emit(id(), "loop");
    w.playSound("sounds/story_gong.wav", box.center(), 0.6f, 1.2f);
    // What it holds comes back to its start (never the players).
    for (auto& e : w.entities()) {
        if (e.get() == this || e->removed || e->type() == "time_loop" || e->type() == "nova_echo") continue;
        const bool inside = box.contains(e->object().rect.center());
        const bool linked = std::find(linked_.begin(), linked_.end(), e->id()) != linked_.end();
        if (inside || linked) e->loopReset(w);
    }
    for (Projectile& p : w.projectiles())
        if (p.alive && box.contains(p.pos)) p.alive = false;
    // H12: the turn just over is played again by its echoes (one per player who came in).
    if (echoes_.empty()) return;
    std::vector<EchoBody> fresh;
    for (size_t i = 0; i < tracks_.size(); ++i) {
        Track& tr = tracks_[i];
        if (!tr.started || tr.inputs.empty()) continue;
        EchoBody e;
        e.player = static_cast<int>(i);
        e.loop = this;
        e.inputs = std::move(tr.inputs);
        e.start = tr.start;
        e.box = e.prevBox = tr.box;
        e.vel = tr.vel;
        e.facing = tr.facing;
        e.levers = levers_;
        fresh.push_back(std::move(e));
    }
    tracks_.assign(GameWorld::kMaxTeam, Track{});
    w.clockwork().restartEchoes(this, std::move(fresh));
}

void TimeLoopEntity::fixedUpdate(GameWorld& w, float dt) {
    clock_ += dt;
    const int k = static_cast<int>(std::floor((clock_ + phase_) / period_));
    if (k > turns_) {
        turns_ = k;
        turn(w);
    }
    record(w);
    ++ticks_;
}

void TimeLoopEntity::preview(GameWorld& /*w*/, float t) { clock_ = t; }

void TimeLoopEntity::digest(std::vector<float>& out) const {
    out.push_back(clock_);
    out.push_back(static_cast<float>(turns_));
    out.push_back(static_cast<float>(ticks_));
    for (const Track& tr : tracks_) out.push_back(tr.started ? static_cast<float>(tr.inputs.size()) : -1.0f);
}

void TimeLoopEntity::render(RenderContext& ctx) {
    const float into = wrap(clock_ + phase_, period_);
    const float left = period_ - into;
    const bool warn = left < std::min(1.5f, period_ * 0.3f);
    // The zone: its corners, glowing as the turn comes.
    const Color edge = (warn ? shade(3) : shade(1)).withAlphaF(ctx.editor ? 0.9f : 0.55f);
    if (fx_) {
        // Textures only (tools/assetgen/environment/horloger_forge_fx.py), in the colours of its world: a bracket of light at
        // each corner (« coin », mirrored), brighter as the turn comes; when it turns, its veil (« voile ») over the room and
        // the wave (« reflux ») sweeping it back to its start, from east to west.
        const float side = std::min(64.0f, std::min(box.w, box.h) * 0.45f);
        const Rect coin{0.0f, 0.0f, 128.0f, 128.0f};
        const Color lit = edge.withAlphaF(warn ? 0.95f : 0.6f);
        for (int k = 0; k < 4; ++k) {
            const bool fx = k % 2 != 0, fy = k / 2 != 0;
            const Rect dst{fx ? box.right() - side : box.x, fy ? box.bottom() - side : box.y, side, side};
            ctx.r.drawWorldTexture(*fx_, &coin, dst, lit, BlendMode::Additive, fx, 0.0f, nullptr, fy);
        }
        if (into < 0.35f && clock_ > 0.1f) {
            const float k = into / 0.35f;
            const Rect veil{128.0f, 0.0f, 128.0f, 128.0f};
            ctx.r.drawWorldTexture(*fx_, &veil, box, shade(3).withAlphaF(0.45f * (1.0f - k)), BlendMode::Additive);
            const Rect wave{static_cast<float>(256 + 128 * (static_cast<int>(clock_ * 12.0f) % 4)), 0.0f, 128.0f, 128.0f};
            const float ww = std::min(192.0f, box.w * 0.5f);
            const float x = box.right() - ww * 0.5f - (box.w) * k;
            ctx.r.drawWorldTexture(*fx_, &wave, {x - ww * 0.5f, box.y, ww, box.h}, shade(3).withAlphaF(0.8f * (1.0f - k * 0.6f)), BlendMode::Additive);
        }
    }
    if (ctx.editor) ctx.r.drawWorldRect(box, shade(1).withAlphaF(0.4f), 1.0f);
    // Its dial announces the turn: the hand goes round once per turn, red at the end.
    const Vec2 c{box.center().x, box.y + 22.0f};
    if (sheet_) {
        drawCell(ctx, warn ? 1 : 0, {32, 32}, Rect::fromCenter(c, {32, 32}));
        const float deg = 360.0f * into / period_;
        const Vec2 pv{4.0f, 14.0f};
        drawPart(ctx, *sheet_, world_, 32.0f, {64, 0, 8, 16}, {c.x - 4.0f, c.y - 14.0f, 8, 16}, Color::white(), deg, &pv);
    }
    ctx.lights.add(c, warn ? 70.0f : 44.0f, warn ? Color{255, 90, 60, 255} : shade(3));
}

// =============================================================== H12 Écho de Nova

void NovaEchoEntity::init(GameWorld& w) {
    ClockworkEntity::init(w);
    loop_ = obj_.propStr("loop");
    nova_ = w.resources().animation("animations/nova.json");
    system_ = &w.clockwork();
}

void NovaEchoEntity::render(RenderContext& ctx) {
    if (ctx.editor && sheet_) drawCell(ctx, 0, {24, 24}, box, Color::white().withAlphaF(0.8f));
    if (!system_ || !nova_ || !nova_->texture) return;
    const LevelEntity* myLoop = nullptr;
    for (const EchoBody& e : system_->echoes()) {
        if (!e.shown() || !e.loop || e.loop->id() != loop_) continue;
        myLoop = e.loop;
        const char* clip = e.grounded ? (std::abs(e.vel.x) > 8.0f ? "run" : "idle") : (e.vel.y < 0.0f ? "jump" : "fall");
        const AnimationClip* c = nova_->clip(clip);
        if (!c) c = nova_->clip("idle");
        if (!c) continue;
        const int frame = static_cast<int>(ctx.time * 10.0f) % std::max(1, c->frameCount());
        const Rect src = nova_->frameRect(*c, frame);
        const Vec2 f = lerpv(e.prevBox.bottomCenter(), e.box.bottomCenter(), ctx.alpha);
        const bool fl = e.facing < 0.0f;
        const Rect dst{f.x - (fl ? nova_->frameWidth - nova_->pivot.x : nova_->pivot.x), f.y - nova_->pivot.y, static_cast<float>(nova_->frameWidth),
                       static_cast<float>(nova_->frameHeight)};
        // A ghost of time: translucent cyan, a glow of its world's light around it.
        ctx.r.drawWorldTexture(*nova_->texture, &src, dst, Color{130, 235, 255, 140}, BlendMode::Alpha, fl);
        ctx.r.drawWorldTexture(*nova_->texture, &src, dst, Color{90, 220, 255, 90}, BlendMode::Additive, fl);
        ctx.r.drawWorldGlow(e.box.center(), 18.0f, shade(3).withAlphaF(0.35f));
        ctx.lights.add(e.box.center(), 40.0f, Color{120, 240, 255, 255});
    }
    (void)myLoop;
}

// =============================================================== H16 Seconde suspendue

void SuspendedSecondEntity::init(GameWorld& w) {
    ClockworkEntity::init(w);
    frozen_ = std::max(0.1f, obj_.prop<float>("frozen", 2.0f));
    running_ = std::max(0.1f, obj_.prop<float>("running", 2.0f));
    phase_ = std::max(0.0f, obj_.prop<float>("phase", 0.0f));
}

bool SuspendedSecondEntity::frozenAt(float t) const { return wrap(t + phase_, frozen_ + running_) < frozen_; }

float SuspendedSecondEntity::runningFor(float t) const {
    const float u = wrap(t + phase_, frozen_ + running_);
    return u < frozen_ ? 0.0f : u - frozen_;
}

void SuspendedSecondEntity::fixedUpdate(GameWorld& w, float dt) {
    const bool before = frozenAt(clock_);
    clock_ += dt;
    const bool after = frozenAt(clock_);
    if (before != after) w.playSound(after ? "sounds/story_tick.wav" : "sounds/story_tock.wav", box.center(), 0.6f, after ? 0.8f : 1.0f);
}

void SuspendedSecondEntity::timeRegions(std::vector<TimeRegion>& out) const {
    if (!frozenNow()) return;
    TimeRegion r;
    r.area = box;
    r.factor = 0.0f;
    r.source = this;
    out.push_back(r);
}

void SuspendedSecondEntity::preview(GameWorld& /*w*/, float t) { clock_ = t; }

void SuspendedSecondEntity::digest(std::vector<float>& out) const { out.push_back(clock_); }

void SuspendedSecondEntity::render(RenderContext& ctx) {
    const bool fz = frozenNow();
    if (fz) {
        ctx.r.fillWorldRect(box, shade(2).withAlphaF(0.10f));
        ctx.r.drawWorldRect(box, shade(3).withAlphaF(0.6f), 1.0f);
    } else if (ctx.editor) {
        ctx.r.drawWorldRect(box, shade(1).withAlphaF(0.5f), 1.0f);
    }
    if (!sheet_) return;
    // The metronome: still at the end of its swing while the second is suspended, swinging while time runs.
    const Vec2 base{box.x + 20.0f, box.y + 8.0f};
    const Rect body{base.x - 12.0f, base.y, 24, 32};
    drawCell(ctx, 0, {24, 32}, body);
    const float r = runningFor(clock_) / std::max(0.01f, running_);
    const float deg = fz ? -28.0f : -28.0f + 56.0f * smooth(r < 0.5f ? r * 2.0f : 2.0f - r * 2.0f);
    const Vec2 pv{4.0f, 28.0f};
    drawPart(ctx, *sheet_, world_, 32.0f, {24, 0, 8, 32}, {base.x - 4.0f, base.y - 2.0f, 8, 32}, Color::white(), deg, &pv);
    if (fz) drawPart(ctx, *sheet_, world_, 32.0f, {32, 0, 24, 32}, body, Color::white().withAlphaF(0.8f));
    ctx.lights.add(body.center(), 44.0f, fz ? shade(3) : shade(1).withAlphaF(0.5f));
}

void SuspendedPageEntity::init(GameWorld& w) {
    ClockworkEntity::init(w);
    home_ = box.pos();
    fly_ = obj_.propStr("drift", "fall") == "fly";
    distance_ = std::max(8.0f, obj_.prop<float>("distance", 160.0f));
    const std::string sid = obj_.propStr("second");
    second_ = dynamic_cast<SuspendedSecondEntity*>(w.entity(sid));
    if (!second_ && sid.empty())
        for (auto& e : w.entities())
            if (auto* s = dynamic_cast<SuspendedSecondEntity*>(e.get()); s && s->box.contains(box.center())) {
                second_ = s;
                break;
            }
    collider_ = w.physics().add({box.x, box.y, box.w, 4.0f}, ColliderKind::OneWay, ColliderTag::Moving, this, true);
}

Vec2 SuspendedPageEntity::offsetAt(float t, bool& solid, float& alpha) const {
    solid = true;
    alpha = 1.0f;
    if (!second_ || second_->frozenAt(t)) return {};
    const float len = second_->runningLength(), r = second_->runningFor(t);
    const float out = 0.6f * len;
    const float dir = fly_ ? -1.0f : 1.0f;
    if (r < out) {
        // Time comes back: it falls (or flies off), faster and faster, fading at the end.
        const float s = r / out;
        alpha = s < 0.75f ? 1.0f : 1.0f - (s - 0.75f) / 0.25f;
        solid = alpha > 0.5f;
        return {dmath::sin(s * 6.0f) * 3.0f * s, dir * distance_ * s * s};
    }
    // ...then glides back to its place, solid again only once the second is suspended.
    const float s = (r - out) / std::max(0.01f, len - out);
    solid = false;
    alpha = 0.25f + 0.75f * s;
    return {0.0f, dir * distance_ * 0.35f * (1.0f - smooth(s))};
}

void SuspendedPageEntity::place(GameWorld* w, float t, float /*dt*/) {
    const Vec2 off = offsetAt(t, solid_, alpha_);
    const Vec2 p = home_ + off;
    delta_ = p - box.pos();
    box.x = p.x;
    box.y = p.y;
    if (w) {
        w->physics().setEnabled(collider_, solid_);
        w->physics().setDynamicBox(collider_, {box.x, box.y, box.w, 4.0f}, delta_ / kSimDt);
    }
}

void SuspendedPageEntity::fixedUpdate(GameWorld& w, float dt) {
    clock_ += dt;
    place(&w, second_ ? second_->localClock() : clock_, dt);
}

void SuspendedPageEntity::carry(GameWorld& w, std::vector<ClockBody>& bodies, float /*dt*/) {
    if (solid_) carryRiders(w, bodies, collider_, delta_, false);
}

void SuspendedPageEntity::preview(GameWorld& /*w*/, float t) {
    clock_ = t;
    place(nullptr, t, 0.0f);
    delta_ = {};
}

void SuspendedPageEntity::render(RenderContext& ctx) {
    if (!sheet_) return;
    const bool moving = !(second_ && second_->frozenAt(second_->localClock()));
    const int frame = moving ? 1 : 0;
    drawPart(ctx, *sheet_, world_, 8.0f, {frame * 32.0f, 0, 32, 8}, {box.x, box.y, box.w, 8.0f}, Color::white().withAlphaF(alpha_), 0.0f, nullptr,
             moving && static_cast<int>(ctx.time * 8.0f) % 2 == 1);
    if (!moving) ctx.lights.add(box.center(), 24.0f, shade(3).withAlphaF(0.5f));
    if (ctx.editor) {
        const float d = fly_ ? -distance_ : distance_;
        ctx.r.drawWorldLine(home_ + Vec2{box.w * 0.5f, 4.0f}, home_ + Vec2{box.w * 0.5f, 4.0f + d}, shade(2).withAlphaF(0.4f), 1.0f);
    }
}

}  // namespace cosmic
