// Horlogerie (simulation 23): the worlds whose time went wrong — H6 Liane éclair, H7 Bourgeon, H8 Ronces envahissantes
// (Serre d'Avant), H9 Flocon porteur (Glacier de Demain), H14 Pierre à rebours, H15 Gravats montants (Ruines d'Aethra).

#include <algorithm>
#include <cmath>

#include "engine/resources/ResourceManager.h"
#include "game/gameplay/entities/ClockworkCommon.h"

namespace cosmic {

using namespace clockwork;

// =============================================================== H6 Liane éclair

void FlashVineEntity::init(GameWorld& w) {
    ClockworkEntity::init(w);
    ladder_ = obj_.propStr("form", "ladder") != "bridge";
    grow_ = std::max(0.05f, obj_.prop<float>("grow", 0.8f));
    hold_ = std::max(0.05f, obj_.prop<float>("hold", 1.6f));
    wither_ = std::max(0.05f, obj_.prop<float>("wither", 0.6f));
    rest_ = std::max(0.0f, obj_.prop<float>("rest", 1.2f));
    phase_ = std::max(0.0f, obj_.prop<float>("phase", 0.0f));
    if (!ladder_) collider_ = w.physics().add({box.x, box.y, 1.0f, 4.0f}, ColliderKind::OneWay, ColliderTag::Moving, this, true);
    apply(&w);
}

float FlashVineEntity::grownAt(float t, bool* withering) const {
    const float u = wrap(t + phase_, grow_ + hold_ + wither_ + rest_);
    if (withering) *withering = false;
    if (u < grow_) return smooth(u / grow_);
    if (u < grow_ + hold_) return 1.0f;
    if (u < grow_ + hold_ + wither_) {
        if (withering) *withering = true;
        return 1.0f - (u - grow_ - hold_) / wither_;
    }
    return 0.0f;
}

Rect FlashVineEntity::grown() const {
    if (ladder_) {
        const float h = box.h * growth_;
        return {box.x, box.bottom() - h, box.w, h};
    }
    const float wd = box.w * growth_;
    return obj_.flipX ? Rect{box.right() - wd, box.y, wd, box.h} : Rect{box.x, box.y, wd, box.h};
}

void FlashVineEntity::apply(GameWorld* w) {
    growth_ = grownAt(clock_, &withering_);
    if (!w || ladder_) return;
    // A bridge holds where it has grown (from its root); withering, it gives way from its tip.
    const Rect g = grown();
    const bool solid = g.w >= 8.0f;
    w->physics().setEnabled(collider_, solid);
    w->physics().setDynamicBox(collider_, {g.x, box.y, std::max(1.0f, g.w), 4.0f}, {});
}

void FlashVineEntity::fixedUpdate(GameWorld& w, float dt) {
    const float before = growth_;
    clock_ += dt;
    apply(&w);
    if (before <= 0.0f && growth_ > 0.0f) w.playSound("sounds/root_burst.wav", box.center(), 0.4f, 1.3f);
}

void FlashVineEntity::onPlayerStay(GameWorld& w, float /*dt*/) {
    if (!ladder_ || growth_ < 0.25f) return;  // a sprout is no ladder yet
    w.player().onLadder = true;
    w.player().ladderRect = grown();
}

void FlashVineEntity::preview(GameWorld& /*w*/, float t) {
    clock_ = t;
    apply(nullptr);
}

bool FlashVineEntity::loopReset(GameWorld& w) {
    clock_ = 0.0f;
    apply(&w);
    return true;
}

void FlashVineEntity::render(RenderContext& ctx) {
    if (!sheet_ || growth_ <= 0.0f) {
        if (ctx.editor) ctx.r.drawWorldRect(box, shade(2).withAlphaF(0.4f), 1.0f);
        return;
    }
    const Rect g = grown();
    const Color tint = withering_ ? Color{200, 180, 140, 255} : Color::white();
    if (ladder_) {
        const int cols = std::max(1, static_cast<int>(std::round(box.w / 16.0f)));
        const int n = std::max(1, static_cast<int>(std::ceil(g.h / 16.0f)));
        for (int c = 0; c < cols; ++c)
            for (int k = 0; k < n; ++k) {
                const float y = g.bottom() - (k + 1) * 16.0f;
                const bool tip = k == n - 1;
                const float col = withering_ ? 32.0f : tip ? 16.0f : 0.0f;
                const float top = std::max(y, g.y);
                drawPart(ctx, *sheet_, world_, 16.0f, {col, top - y, 16, 16 - (top - y)}, {box.x + c * box.w / cols, top, box.w / cols, 16 - (top - y)}, tint);
            }
    } else {
        const int n = std::max(1, static_cast<int>(std::ceil(g.w / 16.0f)));
        for (int k = 0; k < n; ++k) {
            const bool tip = k == n - 1;
            const float col = withering_ ? 80.0f : tip ? 64.0f : 48.0f;
            const float x = obj_.flipX ? g.right() - (k + 1) * 16.0f : g.x + k * 16.0f;
            const float left = std::max(x, g.x), right = std::min(x + 16.0f, g.right());
            if (right <= left) continue;
            drawPart(ctx, *sheet_, world_, 16.0f, {col + (left - x), 0, right - left, 16}, {left, box.y, right - left, 16}, tint, 0.0f, nullptr, obj_.flipX);
        }
    }
    ctx.lights.add(g.center(), std::max(g.w, g.h) * 0.6f, shade(3).withAlphaF(0.4f));
}

// =============================================================== H7 Bourgeon

void BudEntity::init(GameWorld& w) {
    ClockworkEntity::init(w);
    radius_ = std::max(8.0f, obj_.prop<float>("radius", 64.0f));
    stay_ = std::max(0.1f, obj_.prop<float>("stay", 2.5f));
    regrow_ = std::max(0.1f, obj_.prop<float>("regrow", 2.0f));
    collider_ = w.physics().add({box.x, box.y, box.w, 4.0f}, ColliderKind::OneWay, ColliderTag::None, this);
    w.physics().setEnabled(collider_, false);
}

void BudEntity::setPhase(GameWorld* w, Phase p) {
    phase_ = p;
    timer_ = p == Phase::Opening ? kOpening : p == Phase::Open ? stay_ : p == Phase::Withering ? kWither : p == Phase::Regrowing ? regrow_ : 0.0f;
    if (!w) return;
    w->physics().setEnabled(collider_, p == Phase::Open || p == Phase::Withering);
    if (p == Phase::Opening) w->playSound("sounds/story_glow.wav", box.center(), 0.5f, 1.3f);
    if (p == Phase::Withering) w->playSound("sounds/crumble.wav", box.center(), 0.35f, 1.5f);
}

void BudEntity::fixedUpdate(GameWorld& w, float dt) {
    clock_ += dt;
    if (phase_ == Phase::Closed) {
        const Vec2 c = box.center();
        for (const ClockBody& b : w.clockwork().bodies(w))
            if (distance(b.box->center(), c) <= radius_) {
                setPhase(&w, Phase::Opening);
                break;
            }
        return;
    }
    timer_ -= dt;
    if (phase_ == Phase::Withering && timer_ < kWither * 0.5f) w.physics().setEnabled(collider_, false);  // it gives way
    if (timer_ > 0.0f) return;
    switch (phase_) {
        case Phase::Opening: setPhase(&w, Phase::Open); break;
        case Phase::Open: setPhase(&w, Phase::Withering); break;
        case Phase::Withering: setPhase(&w, Phase::Regrowing); break;
        default: setPhase(&w, Phase::Closed); break;
    }
}

void BudEntity::preview(GameWorld& /*w*/, float t) {
    // As if Nova came near when its zone woke.
    clock_ = t;
    float u = t;
    if (u < kOpening) setPhase(nullptr, Phase::Opening), timer_ = kOpening - u;
    else if ((u -= kOpening) < stay_) setPhase(nullptr, Phase::Open), timer_ = stay_ - u;
    else if ((u -= stay_) < kWither) setPhase(nullptr, Phase::Withering), timer_ = kWither - u;
    else if ((u -= kWither) < regrow_) setPhase(nullptr, Phase::Regrowing), timer_ = regrow_ - u;
    else setPhase(nullptr, Phase::Closed);
}

bool BudEntity::loopReset(GameWorld& w) {
    setPhase(&w, Phase::Closed);
    return true;
}

void BudEntity::digest(std::vector<float>& out) const {
    out.push_back(static_cast<float>(phase_));
    out.push_back(timer_);
}

void BudEntity::render(RenderContext& ctx) {
    if (ctx.editor) ctx.r.drawWorldCircle(box.center(), radius_, shade(2).withAlphaF(0.3f), 1.0f);
    if (!sheet_) return;
    int frame = 0;
    float k = 1.0f;
    switch (phase_) {
        case Phase::Closed: frame = 0; break;
        case Phase::Opening: frame = timer_ > kOpening * 0.5f ? 1 : 2; break;
        case Phase::Open: frame = 2; break;
        case Phase::Withering: frame = 3; break;
        case Phase::Regrowing:
            frame = 4;
            k = 0.5f + 0.5f * (1.0f - timer_ / regrow_);
            break;
    }
    const float wd = box.w, h = box.w * 0.5f;
    const Rect dst{box.center().x - wd * 0.5f * k, box.y - 2.0f + h * (1.0f - k), wd * k, h * k};
    drawPart(ctx, *sheet_, world_, 24.0f, {frame * 48.0f, 0, 48, 24}, dst);
    if (phase_ == Phase::Open || phase_ == Phase::Opening) ctx.lights.add(box.center(), wd, shade(3).withAlphaF(0.5f));
}

// =============================================================== H8 Ronces envahissantes

void ThornWallEntity::init(GameWorld& w) {
    ClockworkEntity::init(w);
    start_ = box.pos();
    const Vec2 d{obj_.prop<float>("dx", 640.0f), obj_.prop<float>("dy", 0.0f)};
    length_ = std::sqrt(d.x * d.x + d.y * d.y);
    dir_ = length_ > 0.0f ? d / length_ : Vec2{};
    speed_ = std::max(1.0f, obj_.prop<float>("speed", 70.0f));
    moving_ = obj_.prop<bool>("active", false);
    hidden_ = obj_.prop<bool>("hidden", false);
}

void ThornWallEntity::placeAt(float d) {
    travelled_ = std::clamp(d, 0.0f, length_);
    box.x = start_.x + dir_.x * travelled_;
    box.y = start_.y + dir_.y * travelled_;
}

void ThornWallEntity::fixedUpdate(GameWorld& w, float dt) {
    clock_ += dt;
    if (!moving_ || done_) return;
    placeAt(travelled_ + speed_ * dt);
    w.sustainSound("thorn:" + id(), "sounds/thorn_wall.wav", 0.5f);
    if (travelled_ >= length_) {
        done_ = true;
        moving_ = false;
        w.particles().emit("crumble_debris", box.center(), 1.0f);
    }
}

void ThornWallEntity::onPlayerStay(GameWorld& w, float /*dt*/) {
    DamageInfo d;
    d.amount = static_cast<float>(std::max(1, obj_.prop<int>("damage", 1)));
    d.type = DamageType::Hazard;
    d.lasting = true;  // 2.142.2: thorns one stands in (no red flash)
    // Pushed out ahead of it (the way it comes).
    d.source = w.player().center() - (dir_.x != 0.0f || dir_.y != 0.0f ? dir_ : Vec2{1.0f, 0.0f}) * 12.0f;
    d.knockback = 200.0f;
    w.damagePlayer(d);
}

bool ThornWallEntity::handleAction(GameWorld& w, const std::string& action, const Json&) {
    if (action == "activate" || action == "enable" || action == "open") {
        if (asleep() && !done_) {  // 2.219: hidden, it bursts out of the ground where it waited
            w.particles().emit("crumble_debris", box.center(), 1.0f);
            w.playSound("sounds/root_burst.wav", box.center(), 0.8f);
        }
        if (!done_) moving_ = true;
    } else if (action == "disable" || action == "close") {
        moving_ = false;
    } else if (action == "toggle") {
        moving_ = !moving_ && !done_;
    } else {
        return false;
    }
    return true;
}

void ThornWallEntity::onPlayerRespawn(GameWorld& /*w*/) {
    if (!obj_.prop<bool>("resetOnRespawn", true)) return;
    done_ = false;
    moving_ = obj_.prop<bool>("active", false);
    placeAt(0.0f);
}

void ThornWallEntity::preview(GameWorld& /*w*/, float t) {
    // As if set off when its zone woke.
    clock_ = t;
    placeAt(speed_ * t);
}

float ThornWallEntity::cycleLength() const { return length_ / speed_; }

bool ThornWallEntity::loopReset(GameWorld& /*w*/) {
    done_ = false;
    moving_ = obj_.prop<bool>("active", false);
    placeAt(0.0f);
    return true;
}

void ThornWallEntity::digest(std::vector<float>& out) const {
    out.push_back(travelled_);
    out.push_back(moving_ ? 1.0f : 0.0f);
}

void ThornWallEntity::render(RenderContext& ctx) {
    if (ctx.editor) {
        ctx.r.drawWorldLine(obj_.rect.center(), obj_.rect.center() + dir_ * length_, shade(2).withAlphaF(0.6f), 1.0f);
        ctx.r.drawWorldRect(obj_.rect.translated(dir_ * length_), shade(2).withAlphaF(0.35f), 1.0f);
    }
    if (!sheet_ || (asleep() && !ctx.editor)) return;
    const float wig = moving_ ? dmath::sin(ctx.time * 9.0f) * 1.0f : 0.0f;
    const int cols = std::max(1, static_cast<int>(std::ceil(box.w / 32.0f)));
    const int rows = std::max(1, static_cast<int>(std::ceil(box.h / 32.0f)));
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c) {
            const float wd = std::min(32.0f, box.w - c * 32.0f), h = std::min(32.0f, box.h - r * 32.0f);
            drawPart(ctx, *sheet_, world_, 32.0f, {0, 0, wd, h}, {box.x + c * 32.0f + wig * (r % 2 ? 1.0f : -1.0f), box.y + r * 32.0f, wd, h});
        }
    // Its leading edge, spikes out, on the side it advances to.
    const bool left = dir_.x < 0.0f;
    for (int r = 0; r < rows; ++r) {
        const float h = std::min(32.0f, box.h - r * 32.0f);
        const float x = left ? box.x - 12.0f : box.right() - 4.0f;
        drawPart(ctx, *sheet_, world_, 32.0f, {32, 0, 16, h}, {x + wig, box.y + r * 32.0f, 16, h}, Color::white(), 0.0f, nullptr, left);
    }
}

// =============================================================== H9 Flocon porteur

void SnowflakeEntity::init(GameWorld& w) {
    ClockworkEntity::init(w);
    start_ = box.pos();
    fall_ = std::max(8.0f, obj_.prop<float>("fall", 192.0f));
    speed_ = std::max(1.0f, obj_.prop<float>("speed", 28.0f));
    respawn_ = std::max(0.0f, obj_.prop<float>("respawn", 0.8f));
    sway_ = obj_.prop<float>("sway", 6.0f);
    phase_ = std::clamp(obj_.prop<float>("phase", 0.0f), 0.0f, 1.0f);
    collider_ = w.physics().add({box.x, box.y, box.w, 4.0f}, ColliderKind::OneWay, ColliderTag::Moving, this, true);
    place(&w, 0.0f);
    prevPos_ = box.pos();
    delta_ = {};
}

Vec2 SnowflakeEntity::posAt(float t, bool& there, float& form) const {
    const float down = fall_ / speed_, cycle = down + respawn_;
    const float u = wrap(t + phase_ * cycle, cycle);
    if (u < down) {
        there = true;
        form = std::min(1.0f, u / 0.3f);
        const float y = u * speed_;
        return {start_.x + sway_ * dmath::sin(y * 0.035f), start_.y + y};
    }
    there = false;
    form = respawn_ > 0.0f ? (u - down) / respawn_ : 1.0f;
    return start_;
}

void SnowflakeEntity::place(GameWorld* w, float /*dt*/) {
    prevPos_ = box.pos();
    const Vec2 p = posAt(clock_, there_, form_);
    delta_ = there_ ? p - prevPos_ : Vec2{};
    if (delta_.y < -1.0f) delta_ = {};  // back at the top: nobody is carried there
    box.x = p.x;
    box.y = p.y;
    if (w) {
        w->physics().setEnabled(collider_, there_);
        w->physics().setDynamicBox(collider_, {box.x, box.y, box.w, 4.0f}, delta_ / kSimDt);
    }
}

void SnowflakeEntity::fixedUpdate(GameWorld& w, float dt) {
    clock_ += dt;
    place(&w, dt);
}

void SnowflakeEntity::carry(GameWorld& w, std::vector<ClockBody>& bodies, float /*dt*/) {
    if (there_) carryRiders(w, bodies, collider_, delta_, false);
}

void SnowflakeEntity::preview(GameWorld& /*w*/, float t) {
    clock_ = t;
    place(nullptr, 0.0f);
    prevPos_ = box.pos();
}

bool SnowflakeEntity::loopReset(GameWorld& w) {
    clock_ = 0.0f;
    place(&w, 0.0f);
    prevPos_ = box.pos();
    delta_ = {};
    return true;
}

void SnowflakeEntity::render(RenderContext& ctx) {
    if (ctx.editor) ctx.r.drawWorldLine(obj_.rect.center(), obj_.rect.center() + Vec2{0.0f, fall_}, shade(2).withAlphaF(0.5f), 1.0f);
    if (!sheet_) return;
    const Vec2 p = lerpv(prevPos_, box.pos(), there_ ? ctx.alpha : 1.0f);
    const float down = fall_ / speed_;
    const float u = wrap(clock_ + phase_ * (down + respawn_), down + respawn_);
    if (!there_) {
        // Forming again at the top.
        const float k = std::clamp(form_, 0.0f, 1.0f);
        drawPart(ctx, *sheet_, world_, 16.0f, {0, 0, 32, 16}, Rect::fromCenter(box.center(), {box.w * k, 16.0f * k}), Color::white().withAlphaF(k * 0.7f));
        return;
    }
    const bool melting = down - u < 0.4f;
    const int frame = melting ? 3 : static_cast<int>(ctx.time * 3.0f) % 3;
    drawPart(ctx, *sheet_, world_, 16.0f, {frame * 32.0f, 0, 32, 16}, {p.x, p.y - 2.0f, box.w, 16.0f}, Color::white().withAlphaF(std::max(0.3f, form_)));
    ctx.lights.add({p.x + box.w * 0.5f, p.y + 6.0f}, box.w, shade(3).withAlphaF(0.4f));
}

// =============================================================== H14 Pierre à rebours

void RewindStoneEntity::init(GameWorld& w) {
    ClockworkEntity::init(w);
    home_ = box;
    cycle_ = obj_.propStr("mode", "approach") == "cycle";
    drop_ = std::max(8.0f, obj_.prop<float>("drop", 96.0f));
    rise_ = std::max(0.05f, obj_.prop<float>("rise", 0.5f));
    stay_ = std::max(0.0f, obj_.prop<float>("stay", 0.0f));
    radius_ = std::max(8.0f, obj_.prop<float>("radius", 48.0f));
    period_ = std::max(0.5f, obj_.prop<float>("period", 4.0f));
    phase_ = std::max(0.0f, obj_.prop<float>("phase", 0.0f));
    up_ = cycle_ ? upAtCycle(0.0f) : 0.0f;
    box.y = home_.y + drop_ * (1.0f - smooth(up_));
    collider_ = w.physics().add(box, ColliderKind::Solid, ColliderTag::Moving, this, true);
    w.physics().setEnabled(collider_, up_ > 0.05f);
}

float RewindStoneEntity::upAtCycle(float t) const {
    // Rises, stays (its `stay`, else half its cycle), falls in 0.3 s, waits fallen.
    const float u = wrap(t + phase_, period_);
    const float hold = stay_ > 0.0f ? stay_ : std::max(0.0f, period_ * 0.5f - rise_);
    if (u < rise_) return u / rise_;
    if (u < rise_ + hold) return 1.0f;
    if (u < rise_ + hold + 0.3f) return 1.0f - (u - rise_ - hold) / 0.3f;
    return 0.0f;
}

float RewindStoneEntity::cycleLength() const { return cycle_ ? period_ : rise_ + stay_ + 0.3f; }

void RewindStoneEntity::place(GameWorld* w, float /*dt*/) {
    const float y = home_.y + drop_ * (1.0f - smooth(up_));
    delta_ = {0.0f, y - box.y};
    box.y = y;
    if (w) {
        w->physics().setEnabled(collider_, up_ > 0.05f);
        w->physics().setDynamicBox(collider_, box, delta_ / kSimDt);
    }
}

void RewindStoneEntity::fixedUpdate(GameWorld& w, float dt) {
    clock_ += dt;
    const float before = up_;
    if (cycle_) {
        up_ = upAtCycle(clock_);
    } else {
        // At the approach of a body it rises back into its place; it falls again after `stay` (never under a body).
        if (up_ <= 0.0f && !rising_) {
            for (const ClockBody& b : w.clockwork().bodies(w)) {
                const Vec2 c = b.box->center();
                if (std::abs(c.x - home_.center().x) <= radius_ + home_.w * 0.5f && c.y >= home_.y - 160.0f && c.y <= home_.y + drop_ + 48.0f) {
                    rising_ = true;
                    break;
                }
            }
        }
        if (rising_) {
            up_ = std::min(1.0f, up_ + dt / rise_);
            if (up_ >= 1.0f) {
                rising_ = false;
                held_ = 0.0f;
            }
        } else if (up_ >= 1.0f && stay_ > 0.0f) {
            bool carrying = false;
            for (const ClockBody& b : w.clockwork().bodies(w))
                if (b.ground == collider_) carrying = true;
            held_ += dt;
            if (held_ >= stay_ && !carrying) up_ = std::max(0.0f, up_ - dt / 0.3f);
        } else if (up_ > 0.0f && up_ < 1.0f) {
            up_ = std::max(0.0f, up_ - dt / 0.3f);
        }
    }
    if (before < 1.0f && up_ >= 1.0f) w.playSound("sounds/story_stone.wav", home_.center(), 0.5f, 1.2f);
    if (before >= 1.0f && up_ < 1.0f) w.particles().emit("crumble_debris", home_.center(), 0.6f);
    place(&w, dt);
}

void RewindStoneEntity::carry(GameWorld& w, std::vector<ClockBody>& bodies, float /*dt*/) {
    if (up_ > 0.05f) carryRiders(w, bodies, collider_, delta_, false);
}

void RewindStoneEntity::preview(GameWorld& /*w*/, float t) {
    clock_ = t;
    if (cycle_) {
        up_ = upAtCycle(t);
    } else {
        // As if approached when its zone woke.
        up_ = std::min(1.0f, t / rise_);
        if (stay_ > 0.0f && t > rise_ + stay_) up_ = std::max(0.0f, 1.0f - (t - rise_ - stay_) / 0.3f);
    }
    place(nullptr, 0.0f);
}

bool RewindStoneEntity::loopReset(GameWorld& w) {
    clock_ = 0.0f;
    rising_ = false;
    held_ = 0.0f;
    up_ = cycle_ ? upAtCycle(0.0f) : 0.0f;
    place(&w, 0.0f);
    delta_ = {};
    return true;
}

void RewindStoneEntity::digest(std::vector<float>& out) const {
    out.push_back(up_);
    out.push_back(held_);
    out.push_back(rising_ ? 1.0f : 0.0f);
}

void RewindStoneEntity::render(RenderContext& ctx) {
    if (ctx.editor) ctx.r.drawWorldRect(home_, shade(2).withAlphaF(0.45f), 1.0f);
    if (!sheet_) return;
    const int cols = std::max(1, static_cast<int>(std::round(box.w / 32.0f)));
    const float tilt = (1.0f - smooth(up_)) * 12.0f;
    for (int c = 0; c < cols; ++c) {
        const Rect dst{box.x + c * box.w / cols, box.y, box.w / cols, box.h};
        const Vec2 pv{dst.w * 0.5f, dst.h * 0.5f};
        drawPart(ctx, *sheet_, world_, 16.0f, {up_ > 0.9f ? 0.0f : 32.0f, 0, 32, 16}, dst, Color::white(), c % 2 ? tilt : -tilt, &pv);
    }
    if (up_ > 0.0f && up_ < 1.0f) ctx.lights.add(box.center(), box.w * 1.4f, shade(3).withAlphaF(0.7f));
}

// =============================================================== H15 Gravats montants

void RisingRubbleEntity::init(GameWorld& w) {
    ClockworkEntity::init(w);
    count_ = std::clamp(obj_.prop<int>("count", 3), 1, 12);
    speed_ = std::max(1.0f, obj_.prop<float>("speed", 40.0f));
    damage_ = std::max(0, obj_.prop<int>("damage", 1));
    phase_ = std::clamp(obj_.prop<float>("phase", 0.0f), 0.0f, 1.0f);
    size_ = std::clamp(box.w, 12.0f, 48.0f);
    pos_.assign(static_cast<size_t>(count_), {});
    delta_.assign(static_cast<size_t>(count_), {});
    shown_.assign(static_cast<size_t>(count_), 0.0f);
    for (int k = 0; k < count_; ++k) colliders_.push_back(w.physics().add({box.x, box.y, size_, 4.0f}, ColliderKind::OneWay, ColliderTag::Moving, this, true));
    place(&w, 0.0f);
    for (auto& d : delta_) d = {};
}

Vec2 RisingRubbleEntity::stoneAt(int k, float t, float& shown) const {
    const float path = std::max(1.0f, box.h - size_);
    const float s = wrap(t * speed_ + (static_cast<float>(k) / static_cast<float>(count_) + phase_) * path, path);
    const float edge = size_ * 0.5f;
    shown = std::clamp(s / edge, 0.0f, 1.0f) * std::clamp((path - s) / edge, 0.0f, 1.0f);
    return {box.center().x - size_ * 0.5f, box.bottom() - size_ - s};
}

void RisingRubbleEntity::place(GameWorld* w, float /*dt*/) {
    for (int k = 0; k < count_; ++k) {
        const size_t i = static_cast<size_t>(k);
        float shown = 0.0f;
        const Vec2 p = stoneAt(k, clock_, shown);
        delta_[i] = p - pos_[i];
        if (delta_[i].y > 1.0f) delta_[i] = {};  // formed again at the bottom
        pos_[i] = p;
        shown_[i] = shown;
        if (w) {
            w->physics().setEnabled(colliders_[i], shown > 0.5f);
            w->physics().setDynamicBox(colliders_[i], {p.x, p.y, size_, 4.0f}, delta_[i] / kSimDt);
        }
    }
}

void RisingRubbleEntity::fixedUpdate(GameWorld& w, float dt) {
    clock_ += dt;
    place(&w, dt);
    if (damage_ <= 0) return;
    // They hurt whoever hits them from below (their jagged underside).
    for (int k = 0; k < count_; ++k) {
        const size_t i = static_cast<size_t>(k);
        if (shown_[i] < 0.5f) continue;
        const Rect under{pos_[i].x + 2.0f, pos_[i].y + size_ * 0.5f, size_ - 4.0f, size_ * 0.5f};
        DamageInfo d;
        d.amount = static_cast<float>(damage_);
        d.type = DamageType::Hazard;
        d.source = {under.center().x, under.y};
        d.knockback = 150.0f;
        w.hurtPlayersWhere([&](const Player& p) { return p.box.intersects(under) && p.box.y > pos_[i].y + size_ * 0.35f; }, d);
    }
}

void RisingRubbleEntity::carry(GameWorld& w, std::vector<ClockBody>& bodies, float /*dt*/) {
    for (int k = 0; k < count_; ++k) {
        const size_t i = static_cast<size_t>(k);
        if (shown_[i] > 0.5f) carryRiders(w, bodies, colliders_[i], delta_[i], false);
    }
}

void RisingRubbleEntity::preview(GameWorld& /*w*/, float t) {
    clock_ = t;
    place(nullptr, 0.0f);
}

bool RisingRubbleEntity::loopReset(GameWorld& w) {
    clock_ = 0.0f;
    place(&w, 0.0f);
    for (auto& d : delta_) d = {};
    return true;
}

void RisingRubbleEntity::render(RenderContext& ctx) {
    if (ctx.editor) ctx.r.drawWorldRect(box, shade(2).withAlphaF(0.4f), 1.0f);
    if (!sheet_) return;
    for (int k = 0; k < count_; ++k) {
        const size_t i = static_cast<size_t>(k);
        if (shown_[i] <= 0.0f) continue;
        const bool top = pos_[i].y < box.y + box.h * 0.5f && shown_[i] < 1.0f;
        const int frame = top ? 3 : k % 3;
        drawPart(ctx, *sheet_, world_, 24.0f, {frame * 24.0f, 0, 24, 24}, {pos_[i].x, pos_[i].y, size_, size_}, Color::white().withAlphaF(shown_[i]));
        ctx.lights.add({pos_[i].x + size_ * 0.5f, pos_[i].y + size_}, size_, shade(3).withAlphaF(0.35f * shown_[i]));
    }
}

}  // namespace cosmic
