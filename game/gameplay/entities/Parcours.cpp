// Les parcours: the tilted bounce surface, and how each form takes a bounce or a boost (Parcours.h).

#include "game/gameplay/entities/Parcours.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "engine/core/DetMath.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/MechanicArt.h"
#include "game/player/Player.h"

namespace cosmic {

using outremonde::Forme;

namespace {
constexpr const char* kSheet = "sprites/objects/parcours";
constexpr float kHalf = 4.0f;  // half the plate's thickness: a body bounces off its face, not off its middle line

void drawTurned(RenderContext& ctx, const std::string& name, const Rect& dst, Color tint, float angle, bool flipX = false) {
    mechart::drawSheetTurned(ctx, kSheet, name, dst, tint, angle, flipX);
}

float dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }
}  // namespace

SurfaceFeel surfaceFeel(Forme f) {
    switch (f) {
        case Forme::Boule: return {1.0f, 1.0f, 1.0f};
        case Forme::Ressort: return {1.1f, 1.2f, 1.0f};
        case Forme::Mini: return {0.85f, 1.2f, 1.0f};
        case Forme::Geante: return {0.5f, 0.7f, 0.7f};
        case Forme::Foreuse: return {0.45f, 0.7f, 0.6f};
        case Forme::Helico: return {0.6f, 0.85f, 0.8f};
        case Forme::Poisson: return {0.75f, 1.0f, 0.8f};
        default: return {0.75f, 1.0f, 1.0f};  // Nova, the Ombre
    }
}

BounceLine BounceLine::of(const Rect& box, float angleDeg) {
    BounceLine l;
    const double a = static_cast<double>(std::clamp(angleDeg, -90.0f, 90.0f)) * 0.017453292519943295;
    const float c = static_cast<float>(dmath::cos(a)), s = static_cast<float>(dmath::sin(a));  // (the same on every platform)
    l.centre = box.center();
    l.length = std::max(8.0f, box.w);
    l.along = {c, -s};
    l.normal = {-s, -c};
    return l;
}

Vec2 BounceLine::reflect(Vec2 v, float side, float restitution, float minimum, float maximum) const {
    const float across = dot(v, normal);
    const Vec2 kept = v - normal * across;
    const float back = std::clamp(std::abs(across) * restitution, minimum, maximum);
    Vec2 out = kept + normal * (side * back);
    const float len = out.length();
    if (len > maximum && len > 0.0f) out = out * (maximum / len);
    return out;
}

void BounceSlopeEntity::init(GameWorld&) { line_ = BounceLine::of(box, obj_.prop<float>("angle", 0.0f)); }

int BounceSlopeEntity::touching(const Player& p) const {
    const Vec2 c = p.box.center(), was = p.prevBox.center();
    const Vec2 n = line_.normal, t = line_.along;
    // The body's reach across the line and along it (its box seen from the line).
    const float across = std::abs(n.x) * p.box.w * 0.5f + std::abs(n.y) * p.box.h * 0.5f + kHalf;
    const float along = std::abs(t.x) * p.box.w * 0.5f + std::abs(t.y) * p.box.h * 0.5f;
    const float u = dot(c - line_.centre, t);
    if (std::abs(u) > line_.length * 0.5f + along * 0.5f) return 0;
    const float d = dot(c - line_.centre, n), before = dot(was - line_.centre, n);
    const float side = before != 0.0f ? signf(before) : (d != 0.0f ? signf(d) : 1.0f);
    if (side * d >= across) return 0;  // clear of it
    if (side * before < -across) return 0;  // (it came from far on the other side: a teleport, not a crossing)
    return side > 0.0f ? 1 : -1;
}

void BounceSlopeEntity::fixedUpdate(GameWorld& w, float dt) {
    hit_ += dt;  // display only
    const float restitution = obj_.prop<float>("restitution", 0.9f);
    const float minimum = obj_.prop<float>("min", 260.0f);
    const float maximum = std::max(minimum, obj_.prop<float>("max", 900.0f));
    w.forEachPlayer([&](Player& p) {
        // What moves her by itself goes through it: a dash, a power that drives her, a pipe, a gutter, soft earth.
        if (!p.alive() || p.respawning() || p.inPipe() || p.orbiting() || p.formes().rail || p.formes().inEarth || p.state() == PlayerState::Dash ||
            p.state() == PlayerState::Victory || p.movementPower())
            return;
        const int side = touching(p);
        if (side == 0) return;
        const Vec2 n = line_.normal;
        const float s = static_cast<float>(side);
        if (dot(p.vel, n) * s >= 0.0f) return;  // already on her way off it
        const SurfaceFeel feel = surfaceFeel(p.mounted() ? Forme::Nova : p.forme());
        const Vec2 out = line_.reflect(p.vel, s, restitution * feel.bounce, minimum * feel.lift, maximum);
        // Out of it on her side (never into a wall), then thrown.
        const float across = std::abs(n.x) * p.box.w * 0.5f + std::abs(n.y) * p.box.h * 0.5f + kHalf;
        const float depth = across + 0.25f - s * dot(p.box.center() - line_.centre, n);
        if (depth > 0.0f) w.physics().move(p.box, n * (s * depth), p.moveOptions());
        p.launch(w, out, true);
        if (std::abs(out.x) > 20.0f) p.facing = signf(out.x);
        if (hit_ > 0.12f) {
            w.playSound("sounds/bounce.wav", p.box.center(), 0.8f, std::clamp(1.25f - out.length() / 2400.0f, 0.8f, 1.2f));
            w.particles().emit("bounce_spores", line_.centre + line_.along * dot(p.box.center() - line_.centre, line_.along), 0.8f);
            w.emit(id(), "activate");
        }
        hit_ = 0.0f;
        hitU_ = dot(p.box.center() - line_.centre, line_.along);
    });
}

void BounceSlopeEntity::render(RenderContext& ctx) {
    // Its plate along the line, a tile of 16 px at a time (a cap at each end), turned with it; where it was just struck,
    // the membrane rings (four frames); a chevron on its face shows the way it throws (display only).
    const BounceLine l = ctx.editor ? BounceLine::of(box, obj_.prop<float>("angle", 0.0f)) : line_;
    const float rot = std::atan2(l.along.y, l.along.x) * 57.29578f;
    const uint32_t seed = mechart::seedOf(id());
    const float half = l.length * 0.5f;
    const float ring = ctx.editor ? 1.0f : std::clamp(hit_ / 0.32f, 0.0f, 1.0f);
    const int count = std::max(1, static_cast<int>(std::ceil((l.length - 8.0f) / 16.0f - 0.01f)));
    const float step = (l.length - 8.0f) / static_cast<float>(count);
    for (int i = 0; i < count; ++i) {
        const float u = -half + 4.0f + step * (static_cast<float>(i) + 0.5f);
        const Vec2 c = l.centre + l.along * u;
        const Rect dst{c.x - step * 0.5f - 0.3f, c.y - kHalf, step + 0.6f, kHalf * 2.0f};
        drawTurned(ctx, mechart::variant("slope", 3, seed + static_cast<uint32_t>(i) * 7U), dst, Color::white(), rot);
        if (ring < 1.0f && std::abs(u - hitU_) < 24.0f) {
            const int frame = std::min(3, static_cast<int>(ring * 4.0f));
            drawTurned(ctx, "slope_ring" + std::to_string(frame), dst, Color{255, 255, 255, static_cast<uint8_t>(255.0f * (1.0f - ring * 0.6f))}, rot);
        }
    }
    for (const float e : {-1.0f, 1.0f}) {
        const Vec2 c = l.centre + l.along * (e * (half - 2.0f));
        drawTurned(ctx, "slope_end", {c.x - 4.0f, c.y - kHalf, 8.0f, kHalf * 2.0f}, Color::white(), rot, e > 0.0f);
    }
    const int frame = static_cast<int>(ctx.time * 6.0f + static_cast<float>(seed % 4U)) & 3;
    const Vec2 a = l.centre + l.normal * (kHalf + 6.0f);
    drawTurned(ctx, "slope_arrow" + std::to_string(frame), {a.x - 4.0f, a.y - 4.0f, 8.0f, 8.0f}, Color{255, 255, 255, 200}, rot);
    ctx.lights.add(l.centre, std::max(30.0f, half * 0.8f) + (ring < 1.0f ? 30.0f * (1.0f - ring) : 0.0f), {224, 138, 255, 255});
}

}  // namespace cosmic
