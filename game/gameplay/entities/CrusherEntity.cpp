// Simulation 50: the crusher blocks (CrusherEntity.h). Their rules run in fixedUpdate (simulation, on their zone's
// clock); their looks (render) are display only and read the very same box.

#include "game/gameplay/entities/CrusherEntity.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "engine/core/DetMath.h"
#include "engine/physics/PhysicsWorld.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/MechanicArt.h"
#include "game/player/Player.h"

namespace cosmic {

namespace {
/// The looks of sprites/objects/crusher.png (tools/assetgen/environment/crusher.py): two rows each, at rest and hot.
constexpr const char* kStyles[] = {"forge", "basalt", "steel"};
constexpr float kFrame = 48.0f;  // a frame (logical px), in a cell with a gutter of 2 around it
constexpr float kCell = 52.0f;
constexpr float kGut = 2.0f;
constexpr float kSlice = 16.0f;  // the corners and the tiles of its sides
constexpr int kFrames = 8;
constexpr float kFps = 8.0f;
}  // namespace

void CrusherEntity::init(GameWorld& w) {
    const std::string m = obj_.propStr("mode", "slam");
    mode_ = m == "route" ? Mode::Route : m == "watch" ? Mode::Watch : Mode::Slam;
    home_ = obj_.rect.pos();
    way_ = {obj_.prop<float>("dx", 0.0f), obj_.prop<float>("dy", 128.0f)};
    length_ = way_.length();
    const float speed = std::clamp(obj_.prop<float>("speed", 80.0f), 4.0f, 2000.0f);
    const float slam = std::clamp(obj_.prop<float>("slamSpeed", 640.0f), 16.0f, 4000.0f);
    const float back = std::clamp(obj_.prop<float>("backSpeed", 70.0f), 4.0f, 2000.0f);
    rest_ = std::clamp(obj_.prop<float>("rest", 1.5f), 0.0f, 60.0f);
    warn_ = mode_ == Mode::Route ? 0.0f : std::clamp(obj_.prop<float>("warn", 0.5f), 0.0f, 10.0f);
    hold_ = std::clamp(obj_.prop<float>("hold", 0.6f), 0.0f, 60.0f);
    if (mode_ == Mode::Route) {
        // There and back at an even speed, waiting « wait » at each end.
        rest_ = hold_ = std::clamp(obj_.prop<float>("wait", 0.6f), 0.0f, 60.0f);
        goTime_ = backTime_ = std::max(kSimDt, length_ / speed);
    } else {
        // Speeding up from rest to « slamSpeed » at its end (its mean speed is half of it), back at « backSpeed ».
        goTime_ = std::max(kSimDt, 2.0f * length_ / slam);
        backTime_ = std::max(kSimDt, length_ / back);
        if (mode_ == Mode::Slam) rest_ = std::max(0.0f, rest_ - warn_);  // its warning is the end of its rest
    }
    running_ = obj_.prop<bool>("active", true);
    stage_ = Stage::Rest;
    t_ = 0.0f;
    const std::string st = obj_.propStr("style", "forge");
    style_ = 0;
    for (int i = 0; i < 3; ++i)
        if (st == kStyles[i]) style_ = i;
    sheet_ = w.resources().texture("sprites/objects/crusher.png");
    // « phase »: its cycle moved on by so much (to set several out of step); « watch » waits for a player whatever it.
    if (mode_ != Mode::Watch && running_) {
        const float cyc = cycleLength();
        float ph = std::max(0.0f, obj_.prop<float>("phase", 0.0f));
        if (cyc > 0.0f) ph = std::fmod(ph, cyc);
        while (ph > 0.0f) {
            const float d = duration(stage_) - t_;
            if (ph < d) {
                t_ += ph;
                break;
            }
            ph -= d;
            t_ = 0.0f;
            stage_ = next(stage_);
        }
    }
    const float k = progress();
    box.x = home_.x + way_.x * k;
    box.y = home_.y + way_.y * k;
    prevPos_ = box.pos();
    collider_ = w.physics().add(box, ColliderKind::Solid, ColliderTag::Moving, this, true);
}

float CrusherEntity::duration(Stage s) const {
    switch (s) {
        case Stage::Rest: return rest_;
        case Stage::Warn: return warn_;
        case Stage::Go: return goTime_;
        case Stage::Hold: return hold_;
        case Stage::Back: return backTime_;
    }
    return 0.0f;
}

CrusherEntity::Stage CrusherEntity::next(Stage s) const {
    switch (s) {
        case Stage::Rest: return Stage::Warn;
        case Stage::Warn: return Stage::Go;
        case Stage::Go: return Stage::Hold;
        case Stage::Hold: return Stage::Back;
        case Stage::Back: return Stage::Rest;
    }
    return Stage::Rest;
}

float CrusherEntity::cycleLength() const { return rest_ + warn_ + goTime_ + hold_ + backTime_; }

float CrusherEntity::progressOf(Stage s, float t) const {
    switch (s) {
        case Stage::Rest:
        case Stage::Warn: return 0.0f;
        case Stage::Go: {
            const float u = std::clamp(t / goTime_, 0.0f, 1.0f);
            return mode_ == Mode::Route ? u : u * u;  // a slam speeds up all the way
        }
        case Stage::Hold: return 1.0f;
        case Stage::Back: return 1.0f - std::clamp(t / backTime_, 0.0f, 1.0f);
    }
    return 0.0f;
}

Rect CrusherEntity::sweep() const { return obj_.rect.united(obj_.rect.translated(way_)); }

bool CrusherEntity::someoneInWay(GameWorld& w) const {
    const Rect band = sweep();
    return w.anyPlayerWhere([&](const Player& p) { return p.alive() && !p.respawning() && band.intersects(p.box); });
}

void CrusherEntity::advance(GameWorld& w, float dt) {
    if (!running_) return;
    t_ += dt;
    // Several stages in one step only when they are shorter than it (« rest » 0…): the time left goes on.
    for (int guard = 0; guard < 6; ++guard) {
        if (stage_ == Stage::Rest && mode_ == Mode::Watch) {
            // On the watch: its rest over, it slams as soon as someone is in its way.
            if (t_ < rest_ || !someoneInWay(w)) return;
            t_ = 0.0f;
            stage_ = Stage::Warn;
            continue;
        }
        const float d = duration(stage_);
        if (t_ < d) return;
        t_ -= d;
        const Stage was = stage_;
        stage_ = next(stage_);
        if (mode_ == Mode::Watch && stage_ == Stage::Rest) t_ = 0.0f;  // its rest counts from its return
        // Its sounds (display only).
        if (was == Stage::Go && mode_ != Mode::Route) {
            const Rect face = way_.y > 0.0f   ? Rect{box.x, box.bottom() - 2.0f, box.w, 4.0f}
                              : way_.y < 0.0f ? Rect{box.x, box.y - 2.0f, box.w, 4.0f}
                              : way_.x > 0.0f ? Rect{box.right() - 2.0f, box.y, 4.0f, box.h}
                                              : Rect{box.x - 2.0f, box.y, 4.0f, box.h};
            w.playSound("sounds/golem_slam.wav", face.center(), 0.6f, 0.9f + 0.002f * std::min(box.w, 100.0f));
            w.particles().emit(way_.y >= 0.0f ? "dust_land" : "stone_debris", face.center(), std::clamp(box.w / 48.0f, 0.6f, 2.0f));
            w.shakeAt(face, 0.18f);
        } else if (stage_ == Stage::Warn && warn_ > 0.0f) {
            w.playSound("sounds/story_servo.wav", box.center(), 0.4f, 0.8f);
        } else if (stage_ == Stage::Back && mode_ != Mode::Route) {
            w.playSound("sounds/story_chain.wav", box.center(), 0.3f, 0.9f);
        }
    }
}

void CrusherEntity::pushBodies(GameWorld& w, const Rect& from, const Rect& to) {
    const Vec2 d = to.pos() - from.pos();
    // Its own collider stays where it was while it pushes (behind what it pushes: never in the way), but not under a
    // rider: she goes down with it.
    w.physics().setEnabled(collider_, false);
    const bool vertical = std::abs(d.y) >= std::abs(d.x);
    // The way out of it for a body overlapping `to`: along its motion, or by the nearest side when it barely overlaps.
    auto pushOf = [&](const Rect& b) -> Vec2 {
        const float side = std::min(b.right() - to.x, to.right() - b.x);  // across a vertical motion
        const float level = std::min(b.bottom() - to.y, to.bottom() - b.y);  // across a horizontal one
        if (vertical) {
            if (side <= kSideSlip) return {b.center().x < to.center().x ? to.x - b.right() : to.right() - b.x, 0.0f};
            return {0.0f, d.y > 0.0f ? to.bottom() - b.y : to.y - b.bottom()};
        }
        if (level <= kSideSlip) return {0.0f, b.center().y < to.center().y ? to.y - b.bottom() : to.bottom() - b.y};
        return {d.x > 0.0f ? to.right() - b.x : to.x - b.right(), 0.0f};
    };
    const Rect core = to.expanded(-kCrushSlack);
    w.forEachPlayer([&](Player& p) {
        if (!p.alive() || p.respawning()) return;
        MoveOptions opt = p.moveOptions();
        opt.ignoreTags |= ColliderTag::Teammate;
        // Standing on it: carried, as by a moving platform (a ceiling or a wall stops her: then it is under her).
        if (p.groundCollider() == collider_ && std::abs(p.box.bottom() - from.y) <= 2.0f) {
            const Rect before = p.box;
            w.physics().move(p.box, {d.x, 0.0f}, opt);
            w.physics().move(p.box, {0.0f, d.y}, opt);
            if (p.box.bottom() > to.y && p.box.bottom() < to.y + 2.0f) {  // back on its top, exactly (never into a ceiling)
                const Rect snapped{p.box.x, to.y - p.box.h, p.box.w, p.box.h};
                if (!w.physics().overlapsSolid(snapped, opt)) p.box = snapped;
            }
            p.prevBox = p.prevBox.translated(p.box.pos() - before.pos());
        }
        if (!p.box.intersects(to)) return;
        const Rect before = p.box;
        w.physics().move(p.box, pushOf(p.box), opt);
        p.prevBox = p.prevBox.translated(p.box.pos() - before.pos());
        if (p.box.intersects(core)) {
            // Caught between it and a solid: crushed (a life lost, back at the checkpoint, as in the other traps).
            w.particles().emit("stone_debris", p.center(), 1.2f);
            w.playSound("sounds/pound_impact.wav", p.center(), 0.8f, 0.8f);
            p.kill(w);
        }
    });
    for (auto& e : w.enemies()) {
        if (!e->alive() || !w.zoneAwake(e->zone) || !e->box.intersects(to)) continue;
        MoveOptions opt;
        opt.isEnemy = true;
        w.physics().move(e->box, pushOf(e->box), opt);
        if (e->box.intersects(core) && !e->def().isBoss) e->kill(w);  // a small creature caught dies; a boss is only pushed
    }
    w.physics().setEnabled(collider_, true);
}

void CrusherEntity::fixedUpdate(GameWorld& w, float dt) {
    prevPos_ = box.pos();
    const Rect from = box;
    advance(w, dt);
    const float k = progress();
    const Vec2 p{home_.x + way_.x * k, home_.y + way_.y * k};
    const Rect to{p.x, p.y, box.w, box.h};
    if (p.x != from.x || p.y != from.y) pushBodies(w, from, to);
    box = to;
    w.physics().setDynamicBox(collider_, box, (box.pos() - from.pos()) * (dt > 0.0f ? 1.0f / dt : 0.0f));
    shake_ = stage_ == Stage::Warn && warn_ > 0.0f ? std::clamp(t_ / warn_, 0.0f, 1.0f) : 0.0f;
}

bool CrusherEntity::handleAction(GameWorld& /*w*/, const std::string& action, const Json&) {
    if (action == "activate" || action == "enable" || action == "open") running_ = true;
    else if (action == "disable" || action == "close") running_ = false;
    else if (action == "toggle") running_ = !running_;
    else return false;
    return true;
}

void CrusherEntity::digest(std::vector<float>& out) const {
    out.push_back(static_cast<float>(stage_));
    out.push_back(t_);
    out.push_back(running_ ? 1.0f : 0.0f);
}

bool CrusherEntity::loopReset(GameWorld& w) {
    stage_ = Stage::Rest;
    t_ = 0.0f;
    running_ = obj_.prop<bool>("active", true);
    box.x = home_.x;
    box.y = home_.y;
    prevPos_ = box.pos();
    w.physics().setDynamicBox(collider_, box, {});
    return true;
}

std::string CrusherEntity::debugInfo() const {
    static const char* names[] = {"repos", "alerte", "aller", "tient", "retour"};
    char buf[96];
    std::snprintf(buf, sizeof buf, "%s %.2f s, %.0f %%%s", names[static_cast<int>(stage_)], t_, progress() * 100.0f, running_ ? "" : " (arrêté)");
    return buf;
}

void CrusherEntity::render(RenderContext& ctx) {
    Vec2 pos = lerpv(prevPos_, box.pos(), ctx.alpha);
    // Its warning: a shake growing to the slam (display only).
    if (shake_ > 0.0f) pos.x += dmath::sin(ctx.time * 70.0f) * 1.5f * shake_;
    const Rect r{pos.x, pos.y, box.w, box.h};
    // Hot while it shakes and slams, cooling as it holds.
    float hot = 0.0f;
    if (mode_ != Mode::Route) {
        if (stage_ == Stage::Warn) hot = shake_;
        else if (stage_ == Stage::Go) hot = 1.0f;
        else if (stage_ == Stage::Hold) hot = hold_ > 0.0f ? 1.0f - std::clamp(t_ / hold_, 0.0f, 1.0f) : 0.0f;
    }
    const int frame = static_cast<int>(ctx.time * kFps + home_.x * 0.013f) % kFrames;
    auto nine = [&](int row, Color tint) {
        if (!sheet_) return;
        const float sx = kGut + static_cast<float>(frame) * kCell, sy = kGut + static_cast<float>(row) * kCell;
        // Columns and rows of the box: its corners, its sides tiled, its middle tiled.
        auto spans = [](float len, std::vector<std::pair<float, float>>& out, std::vector<int>& part) {
            out.clear();
            part.clear();
            const float c = std::min(kSlice, len * 0.5f);
            out.push_back({0.0f, c});
            part.push_back(0);
            for (float x = c; x < len - c - 0.01f; x += kSlice) {
                out.push_back({x, std::min(kSlice, len - c - x)});
                part.push_back(1);
            }
            out.push_back({len - c, c});
            part.push_back(2);
        };
        std::vector<std::pair<float, float>> cx, cy;
        std::vector<int> px, py;
        spans(r.w, cx, px);
        spans(r.h, cy, py);
        for (size_t j = 0; j < cy.size(); ++j)
            for (size_t i = 0; i < cx.size(); ++i) {
                // The source: the corner, side or middle of the 48 px frame (the end of a corner cut short is its edge).
                const float wx = cx[i].second, wy = cy[j].second;
                const float ox = px[i] == 0 ? 0.0f : px[i] == 1 ? kSlice : kFrame - wx;
                const float oy = py[j] == 0 ? 0.0f : py[j] == 1 ? kSlice : kFrame - wy;
                const Rect src{sx + ox, sy + oy, wx, wy};
                ctx.r.drawWorldTexture(*sheet_, &src, {r.x + cx[i].first, r.y + cy[j].first, wx, wy}, tint);
            }
    };
    if (sheet_) {
        nine(style_ * 2, Color::white());
        if (hot > 0.0f) nine(style_ * 2 + 1, Color::white().withAlphaF(hot));
    } else {
        mechart::Look none;  // its sheet missing: the tint of its stone, as every mechanic draws it then
        none.tone = {70, 60, 58, 255};
        mechart::fillMaterial(ctx, none, r, 0);
    }
    static const Color glow[] = {{255, 120, 40, 255}, {255, 90, 30, 255}, {120, 200, 255, 255}};
    ctx.lights.add(r.center(), std::max(r.w, r.h) * (0.55f + 0.45f * hot), glow[style_].withAlphaF(0.35f + 0.65f * hot));
    if (ctx.editor) {
        // Its way: the outline of its far end and a line to it.
        const Rect end = obj_.rect.translated(way_);
        ctx.r.drawWorldLine(obj_.rect.center(), end.center(), {255, 170, 90, 200}, 1.0f);
        ctx.r.drawWorldRect(end, {255, 170, 90, 150}, 1.0f);
        if (mode_ == Mode::Watch) ctx.r.drawWorldRect(sweep(), {255, 90, 60, 90}, 1.0f);
    }
}

}  // namespace cosmic
