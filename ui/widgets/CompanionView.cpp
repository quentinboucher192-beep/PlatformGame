#include "ui/widgets/CompanionView.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "engine/rendering/Renderer.h"
#include "game/companion/Companion.h"

namespace cosmic {

namespace {
const Color kInk{18, 22, 46, 255};

Color fade(Color c, float a) { return c.withAlphaF(c.a / 255.0f * std::clamp(a, 0.0f, 1.0f)); }

/// A four-pointed sparkle.
void sparkle(Renderer& r, Vec2 c, float s, Color col) {
    r.fillTriangle({c.x, c.y - s}, {c.x - s * 0.22f, c.y}, {c.x + s * 0.22f, c.y}, col);
    r.fillTriangle({c.x, c.y + s}, {c.x - s * 0.22f, c.y}, {c.x + s * 0.22f, c.y}, col);
    r.fillTriangle({c.x - s, c.y}, {c.x, c.y - s * 0.22f}, {c.x, c.y + s * 0.22f}, col);
    r.fillTriangle({c.x + s, c.y}, {c.x, c.y - s * 0.22f}, {c.x, c.y + s * 0.22f}, col);
}

void drawEgg(Renderer& r, Vec2 c, float R, const CompanionPose& p, float t) {
    const float a = p.alpha;
    const float shake = p.hatch > 0.0f ? std::sin(t * 38.0f) * R * 0.07f * p.hatch : std::sin(t * 1.4f) * R * 0.02f;
    c.x += shake;
    r.drawGlow(c, R * (2.2f + 0.3f * std::sin(t * 2.0f) + 1.5f * p.hatch), fade(p.glow, (0.3f + 0.5f * p.hatch) * a));
    std::vector<Vec2> pts;
    for (int i = 0; i < 28; ++i) {
        const float th = i * 2.0f * kPi / 28.0f, s = std::sin(th);
        pts.push_back({c.x + std::cos(th) * R * 0.8f, c.y + s * R * (s < 0.0f ? 1.18f : 0.92f)});
    }
    r.fillConvexPolygon(pts, fade(Color{214, 224, 248, 255}, a));
    // Its spots, then the light at its top.
    const Vec2 spots[] = {{-0.35f, -0.45f}, {0.3f, -0.1f}, {-0.2f, 0.35f}, {0.4f, 0.45f}, {0.05f, -0.8f}};
    for (const Vec2& s : spots) r.fillCircle({c.x + s.x * R, c.y + s.y * R}, R * 0.12f, fade(p.glow, 0.55f * a));
    r.fillCircle({c.x - R * 0.3f, c.y - R * 0.55f}, R * 0.16f, fade(Color::white(), 0.7f * a));
    // Cracks, more and more, the light leaking through them.
    const int cracks = static_cast<int>(p.hatch * 5.0f + 0.999f);
    for (int k = 0; k < cracks; ++k) {
        const float y = c.y + R * (-0.15f + 0.12f * static_cast<float>(k % 3)), x0 = c.x - R * 0.7f + R * 0.28f * static_cast<float>(k);
        Vec2 prev{x0, y};
        for (int z = 1; z <= 4; ++z) {
            const Vec2 nx{x0 + R * 0.09f * z, y + ((z % 2) ? -R * 0.09f : R * 0.05f)};
            r.drawLine(prev, nx, fade(p.core, a), std::max(1.0f, R * 0.05f));
            prev = nx;
        }
        r.drawGlow({x0 + R * 0.18f, y}, R * 0.5f, fade(p.glow, 0.5f * a * p.hatch));
    }
}
}  // namespace

CompanionPose companionPose(const Companion& c) {
    CompanionPose p;
    p.stage = c.stage();
    const CompanionColour& col = c.colourInfo();
    p.core = col.core;
    p.glow = col.glow;
    p.shifting = col.shifting;
    p.stars = c.hatched ? c.stars() : 0;
    return p;
}

void drawCompanion(Renderer& r, Vec2 c0, float size, const CompanionPose& p, float t) {
    const float R = size * 0.5f, a = p.alpha;
    if (R < 1.0f || a <= 0.0f) return;
    if (p.stage <= 0) {
        drawEgg(r, c0, R, p, t);
        return;
    }
    Color core = p.core, glow = p.glow;
    if (p.shifting) {  // « Nébuleuse »: violet, cyan, rose in turn
        const float k = 0.5f + 0.5f * std::sin(t * 0.7f), k2 = 0.5f + 0.5f * std::sin(t * 0.43f + 1.0f);
        glow = Color::lerp(Color::lerp(Color{176, 76, 255, 255}, Color{57, 240, 216, 255}, k), Color{255, 90, 160, 255}, k2 * 0.6f);
        core = Color::lerp(Color::white(), glow, 0.25f);
    }
    const int st = std::clamp(p.stage, 1, 5);
    const float mt = p.moodTime;
    // Its bobbing, and the mood's bounce.
    float bob = std::sin(t * 2.3f) * R * 0.12f;
    if (p.mood == CompanionMood::Happy) bob -= std::fabs(std::sin(mt * 9.0f)) * R * 0.4f * std::max(0.0f, 1.0f - mt / 1.2f);
    if (p.mood == CompanionMood::Cheer) bob -= std::fabs(std::sin(mt * 7.0f)) * R * 0.45f;
    if (p.mood == CompanionMood::Sad) bob = std::sin(t * 1.2f) * R * 0.05f + R * 0.12f;
    if (p.mood == CompanionMood::Sleep) bob = std::sin(t * 0.9f) * R * 0.08f;
    const Vec2 c{c0.x, c0.y + bob};

    r.drawGlow(c, R * (2.3f + 0.35f * st + 0.15f * std::sin(t * 3.0f)), fade(glow, 0.32f * a));
    // Astre and Supernova: turning rays behind it.
    if (st >= 4) {
        const int n = st == 5 ? 10 : 8;
        for (int i = 0; i < n; ++i) {
            const float ang = t * 0.6f + i * 2.0f * kPi / n, len = R * (1.65f + 0.3f * std::sin(t * 3.0f + i));
            const Vec2 d{std::cos(ang), std::sin(ang)}, q{-d.y, d.x};
            r.fillTriangle(c + q * (R * 0.2f), c - q * (R * 0.2f), c + d * len, fade(glow, 0.28f * a));
        }
    }
    if (st >= 5) r.drawRing(c, R * 1.5f, std::max(1.0f, R * 0.07f), fade(core, 0.55f * a));
    // Its tail streams away from where it goes (drifting down when it stays still).
    if (st >= 2) {
        const float speed = std::sqrt(p.velocity.x * p.velocity.x + p.velocity.y * p.velocity.y);
        Vec2 dir = speed > 12.0f ? Vec2{-p.velocity.x / speed, -p.velocity.y / speed} : Vec2{std::sin(t * 1.7f) * 0.35f, 1.0f};
        const float dl = std::sqrt(dir.x * dir.x + dir.y * dir.y);
        dir = {dir.x / dl, dir.y / dl};
        const Vec2 q{-dir.y, dir.x};
        const int n = 3 + st;
        for (int k = n; k >= 1; --k) {
            const float f = static_cast<float>(k) / n;
            const Vec2 pos = c + dir * (R * 0.5f * k) + q * (std::sin(t * 5.0f - k * 0.8f) * R * 0.14f * f);
            r.fillCircle(pos, R * (0.7f - 0.55f * f), fade(Color::lerp(core, glow, f), (0.75f - 0.6f * f) * a));
        }
    }
    // Feu follet and after: sparks orbiting it.
    auto orbit = [&](bool front) {
        if (st < 3) return;
        const int n = st - 1;
        for (int i = 0; i < n; ++i) {
            const float ang = t * 1.8f + i * 2.0f * kPi / n;
            if ((std::sin(ang) > 0.0f) != front) continue;
            const Vec2 o{c.x + std::cos(ang) * R * 1.4f, c.y + std::sin(ang) * R * 0.5f - std::cos(ang) * R * 0.2f};
            r.drawGlow(o, R * 0.45f, fade(glow, 0.5f * a));
            r.fillCircle(o, R * (front ? 0.11f : 0.08f), fade(core, (front ? 1.0f : 0.6f) * a));
        }
    };
    orbit(false);
    // Its crest: two flames (Lueur), three (Feu follet), a crown (Astre, Supernova).
    if (st >= 2) {
        const int n = st == 2 ? 2 : st == 3 ? 3 : 5;
        for (int i = 0; i < n; ++i) {
            const float spread = n == 2 ? 0.5f : 0.38f, ang = -kPi / 2.0f + (i - (n - 1) * 0.5f) * spread;
            const float len = R * (st >= 4 ? 0.62f : 0.55f) * (1.0f + 0.12f * std::sin(t * 6.0f + i * 1.3f)) * (i == (n - 1) / 2 && n % 2 ? 1.25f : 1.0f);
            const Vec2 d{std::cos(ang), std::sin(ang)}, q{-d.y, d.x}, base = c + d * (R * 0.82f);
            r.fillTriangle(base + q * (R * 0.2f), base - q * (R * 0.2f), base + d * len, fade(st >= 4 ? core : glow, 0.95f * a));
        }
    }
    // 2.161: past Supernova, its star levels: a crown of sparkles over it (the last ten), a golden
    // ring around it for each ten (three at most).
    if (p.stars > 0) {
        const int shown = (p.stars - 1) % 10 + 1, rings = std::min(3, p.stars / 10);
        const Color gold{255, 226, 140, 255};
        for (int i = 0; i < rings; ++i)
            r.drawArc(c, R * (1.62f + 0.16f * i), std::max(1.0f, R * 0.05f), 0.0f, 2.0f * kPi,
                      fade(gold, (0.35f + 0.15f * std::sin(t * 2.0f + i)) * a));
        for (int i = 0; i < shown; ++i) {
            const float ang = -kPi * 0.85f + kPi * 0.7f * (shown == 1 ? 0.5f : static_cast<float>(i) / (shown - 1));
            const Vec2 o{c.x + std::cos(ang) * R * 1.4f, c.y + std::sin(ang) * R * 1.4f};
            const float s = R * (0.13f + 0.03f * std::sin(t * 5.0f + i * 0.9f));
            r.drawGlow(o, s * 2.2f, fade(gold, 0.45f * a));
            r.fillTriangle({o.x - s, o.y}, {o.x + s, o.y}, {o.x, o.y - s * 1.6f}, fade(gold, a));
            r.fillTriangle({o.x - s, o.y}, {o.x + s, o.y}, {o.x, o.y + s * 1.6f}, fade(gold, a));
            r.fillTriangle({o.x, o.y - s}, {o.x, o.y + s}, {o.x - s * 1.6f, o.y}, fade(gold, a));
            r.fillTriangle({o.x, o.y - s}, {o.x, o.y + s}, {o.x + s * 1.6f, o.y}, fade(gold, a));
        }
    }
    // The body: a rim of its glow, its core, a light.
    r.fillCircle(c, R, fade(Color::lerp(glow, kInk, 0.15f), a));
    r.fillCircle({c.x - R * 0.06f, c.y - R * 0.08f}, R * 0.86f, fade(core, a));
    r.fillCircle({c.x - R * 0.36f, c.y - R * 0.4f}, R * 0.2f, fade(Color::white(), 0.75f * a));
    // The face: its eyes look where it goes; a blink every few seconds.
    const float ex = R * 0.34f, ey = c.y + R * 0.04f, look = std::clamp(p.lookX, -1.0f, 1.0f) * R * 0.12f, er = R * 0.15f;
    const Color ink = fade(kInk, a);
    const bool blink = std::fmod(t + 0.37f, 3.7f) < 0.12f;
    for (int side = -1; side <= 1; side += 2) {
        const Vec2 e{c.x + side * ex + look, ey};
        switch (p.mood) {
            case CompanionMood::Happy:
            case CompanionMood::Cheer:
                r.drawArc({e.x, e.y + er * 0.5f}, er, std::max(1.0f, R * 0.07f), kPi * 1.1f, kPi * 1.9f, ink);
                break;
            case CompanionMood::Sleep:
                r.drawLine({e.x - er, e.y}, {e.x + er, e.y}, ink, std::max(1.0f, R * 0.06f));
                break;
            case CompanionMood::Sad:
                r.fillCircle({e.x, e.y + er * 0.3f}, er * 0.8f, ink);
                r.drawLine({e.x - er * side, e.y - er * 1.6f}, {e.x + er * side, e.y - er * 1.1f}, ink, std::max(1.0f, R * 0.05f));
                break;
            default:
                if (blink) r.drawLine({e.x - er, e.y}, {e.x + er, e.y}, ink, std::max(1.0f, R * 0.06f));
                else {
                    r.fillCircle(e, er, ink);
                    r.fillCircle({e.x - er * 0.35f, e.y - er * 0.4f}, er * 0.35f, fade(Color::white(), a));
                }
        }
        r.fillCircle({c.x + side * ex * 1.45f + look, ey + R * 0.28f}, R * 0.1f, fade(Color{255, 120, 170, 255}, 0.45f * a));
    }
    // Its mouth: a smile, wide when happy, turned down when sad.
    const Vec2 m{c.x + look, c.y + R * 0.3f};
    if (p.mood == CompanionMood::Sad) r.drawArc({m.x, m.y + R * 0.12f}, R * 0.12f, std::max(1.0f, R * 0.05f), kPi * 1.2f, kPi * 1.8f, ink);
    else if (p.mood != CompanionMood::Sleep)
        r.drawArc({m.x, m.y - R * 0.06f}, R * (p.mood == CompanionMood::Idle ? 0.1f : 0.16f), std::max(1.0f, R * 0.05f), kPi * 0.2f, kPi * 0.8f, ink);
    orbit(true);
    // Cheering (a level finished, a level gained): sparkles burst around it.
    if (p.mood == CompanionMood::Cheer || (p.mood == CompanionMood::Happy && mt < 0.8f)) {
        const float k = std::fmod(mt, 1.0f);
        for (int i = 0; i < 6; ++i) {
            const float ang = i * kPi / 3.0f + mt * 0.8f;
            sparkle(r, {c.x + std::cos(ang) * R * (1.1f + 1.4f * k), c.y + std::sin(ang) * R * (1.1f + 1.4f * k)}, R * 0.22f * (1.0f - k),
                    fade(core, (1.0f - k) * a));
        }
    }
    if (st >= 5) sparkle(r, {c.x + std::cos(t * 0.9f) * R * 1.5f, c.y + std::sin(t * 0.9f) * R * 1.5f}, R * 0.25f, fade(Color::white(), 0.8f * a));
    if (p.mood == CompanionMood::Sleep)  // little « z » rising: circles
        for (int i = 0; i < 3; ++i) {
            const float k = std::fmod(t * 0.4f + i / 3.0f, 1.0f);
            r.drawRing({c.x + R * (0.9f + 0.4f * k), c.y - R * (0.8f + 1.4f * k)}, R * (0.08f + 0.08f * k), std::max(1.0f, R * 0.03f),
                       fade(core, (1.0f - k) * a));
        }
}

void CompanionFollower::update(Vec2 centre, float facing, float height, float dt, int shards, int deaths, bool finished) {
    t_ += dt;
    moodT_ += dt;
    const Vec2 target{centre.x - facing * height * 0.75f, centre.y - height * 0.85f + std::sin(t_ * 1.3f) * height * 0.08f};
    if (!placed_ || std::fabs(target.x - pos_.x) + std::fabs(target.y - pos_.y) > height * 12.0f) {  // a respawn far away: there at once
        pos_ = target;
        vel_ = {};
        placed_ = true;
    }
    // A soft spring: it lags behind Nova and catches up.
    const Vec2 acc = (target - pos_) * 38.0f - vel_ * 9.0f;
    vel_ = vel_ + acc * dt;
    pos_ = pos_ + vel_ * dt;
    lookX_ += (std::clamp(vel_.x / 120.0f + facing * 0.5f, -1.0f, 1.0f) - lookX_) * std::min(1.0f, dt * 6.0f);
    auto feel = [this](CompanionMood m) {
        if (mood_ != m || m == CompanionMood::Happy) moodT_ = 0.0f;
        mood_ = m;
    };
    if (finished) {
        if (mood_ != CompanionMood::Cheer) feel(CompanionMood::Cheer);
    } else if (deaths_ >= 0 && deaths > deaths_) feel(CompanionMood::Sad);
    else if (shards_ >= 0 && shards > shards_) feel(CompanionMood::Happy);
    else if (mood_ != CompanionMood::Idle && mood_ != CompanionMood::Cheer && moodT_ > (mood_ == CompanionMood::Sad ? 2.2f : 1.2f))
        feel(CompanionMood::Idle);
    shards_ = shards;
    deaths_ = deaths;
}

void CompanionFollower::draw(Renderer& r, const WorldView& view, const CompanionPose& base) const {
    if (!placed_) return;
    CompanionPose p = base;
    p.mood = mood_;
    p.moodTime = moodT_;
    p.velocity = vel_ * view.scale;
    p.lookX = lookX_;
    drawCompanion(r, view.toScreen(pos_), 13.0f * view.scale, p, t_);
}

}  // namespace cosmic
