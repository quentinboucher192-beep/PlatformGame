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

// 2.162: Companion::allSpecies() order.
enum : int { kLumi, kLeaf, kEmber, kOwl, kJelly, kStar, kDragon, kVoid };

/// A leaf (an almond) from `base` towards `dir` (unit).
void leaf(Renderer& r, Vec2 base, Vec2 dir, float len, float width, Color col) {
    const Vec2 q{-dir.y, dir.x};
    r.fillConvexPolygon({base, base + dir * (len * 0.3f) + q * (width * 0.8f), base + dir * (len * 0.65f) + q * (width * 0.7f), base + dir * len,
                         base + dir * (len * 0.65f) - q * (width * 0.7f), base + dir * (len * 0.3f) - q * (width * 0.8f)},
                        col);
}

/// What each species has behind its body: wings, points, wisps, tentacles, a curled tail.
void drawBehind(Renderer& r, Vec2 c, float R, const CompanionPose& p, Color core, Color glow, int st, float t, float a) {
    switch (p.species) {
        case kEmber: {  // a salamander's curled tail, a flame at its tip, and its four little feet
            const float side = p.lookX > 0.0f ? -1.0f : 1.0f;
            Vec2 prev{c.x + side * R * 0.7f, c.y + R * 0.45f};
            for (int k = 1; k <= 6; ++k) {
                const float f = k / 6.0f, ang = f * 2.4f + std::sin(t * 3.0f) * 0.2f;
                const Vec2 pt{c.x + side * R * (0.8f + 0.55f * std::sin(ang)), c.y + R * (0.55f - 0.7f * f + 0.15f * std::cos(ang))};
                r.drawLine(prev, pt, fade(Color::lerp(glow, core, f), a), std::max(1.0f, R * (0.26f - 0.03f * k)));
                prev = pt;
            }
            r.drawGlow(prev, R * 0.5f, fade(Color{255, 140, 40, 255}, 0.6f * a));
            r.fillTriangle({prev.x - R * 0.1f, prev.y}, {prev.x + R * 0.1f, prev.y}, {prev.x, prev.y - R * (0.35f + 0.08f * std::sin(t * 12.0f))},
                           fade(Color{255, 220, 120, 255}, a));
            for (int i = 0; i < 4; ++i) {
                const float fx = -0.6f + 0.4f * i, step = std::sin(t * 6.0f + i * 1.6f) * R * 0.05f;
                r.fillCircle({c.x + fx * R, c.y + R * 0.9f + step}, R * 0.16f, fade(Color::lerp(glow, kInk, 0.2f), a));
            }
            break;
        }
        case kOwl: {  // its wings, beating slowly
            const float beat = 0.35f + std::sin(t * 4.0f) * 0.35f;  // its angle under the horizontal
            for (int side = -1; side <= 1; side += 2) {
                const Vec2 root{c.x + side * R * 0.75f, c.y - R * 0.05f};
                const float len = R * (0.9f + 0.08f * st);
                const Vec2 tip = root + Vec2{side * std::cos(beat), std::sin(beat)} * len;
                r.fillTriangle(root + Vec2{0.0f, -R * 0.35f}, root + Vec2{0.0f, R * 0.4f}, tip, fade(Color::lerp(glow, Color::white(), 0.3f), a));
                r.fillTriangle(root + Vec2{0.0f, R * 0.1f}, root + Vec2{0.0f, R * 0.45f}, tip + Vec2{0.0f, R * 0.25f}, fade(glow, 0.8f * a));
            }
            break;
        }
        case kDragon: {  // bat wings, a membrane between their fingers
            const float beat = std::sin(t * 5.0f) * 0.25f;
            for (int side = -1; side <= 1; side += 2) {
                const Vec2 root{c.x + side * R * 0.55f, c.y - R * 0.35f};
                const float s = R * (0.95f + 0.1f * st);
                const Vec2 top = root + Vec2{side * s * 0.75f, -s * (0.75f + beat)}, mid = root + Vec2{side * s * 1.05f, -s * (0.1f + beat * 0.5f)},
                           low = root + Vec2{side * s * 0.65f, s * 0.35f};
                r.fillTriangle(root, top, mid, fade(Color::lerp(glow, kInk, 0.15f), a));
                r.fillTriangle(root, mid, low, fade(Color::lerp(glow, kInk, 0.3f), a));
                r.drawLine(root, top, fade(core, a), std::max(1.0f, R * 0.06f));
                r.drawLine(root, mid, fade(core, 0.8f * a), std::max(1.0f, R * 0.05f));
            }
            break;
        }
        case kStar: {  // five points, turning slowly, longer stage after stage
            const int n = 5;
            for (int i = 0; i < n; ++i) {
                const float ang = -kPi * 0.5f + t * 0.4f + i * 2.0f * kPi / n, len = R * (1.35f + 0.08f * st);
                const Vec2 d{std::cos(ang), std::sin(ang)}, q{-d.y, d.x};
                r.fillTriangle(c + q * (R * 0.42f), c - q * (R * 0.42f), c + d * len, fade(Color::lerp(glow, core, 0.3f), a));
            }
            break;
        }
        case kJelly: {  // its tentacles, waving under it
            const int n = 4 + std::min(st, 3);
            for (int i = 0; i < n; ++i) {
                const float x0 = c.x + R * (-0.7f + 1.4f * (n == 1 ? 0.5f : static_cast<float>(i) / (n - 1)));
                for (int k = 1; k <= 7; ++k) {
                    const float f = k / 7.0f;
                    const Vec2 pt{x0 + std::sin(t * 2.5f - k * 0.7f + i) * R * 0.18f * f, c.y + R * (0.35f + 0.24f * k)};
                    r.fillCircle(pt, R * (0.12f - 0.012f * k), fade(Color::lerp(core, glow, f), (0.9f - 0.6f * f) * a));
                }
            }
            break;
        }
        case kVoid: {  // wisps of shadow, flickering all around
            const int n = 7 + st;
            for (int i = 0; i < n; ++i) {
                const float ang = i * 2.0f * kPi / n + t * 0.5f, len = R * (1.25f + 0.25f * std::sin(t * 4.0f + i * 2.1f));
                const Vec2 d{std::cos(ang), std::sin(ang)}, q{-d.y, d.x};
                r.fillTriangle(c + q * (R * 0.35f), c - q * (R * 0.35f), c + d * len + q * (R * 0.25f * std::sin(t * 3.0f + i)),
                               fade(Color::lerp(glow, kInk, 0.45f), 0.75f * a));
            }
            break;
        }
        default: break;
    }
}

/// What each species has on its body: a sprout, ear tufts, horns, a frill.
void drawOnBody(Renderer& r, Vec2 c, float R, const CompanionPose& p, Color core, Color glow, int st, float t, float a) {
    switch (p.species) {
        case kLeaf: {  // a sprout on its head, two leaves
            const Vec2 top{c.x, c.y - R * 0.9f};
            const float sway = std::sin(t * 2.0f) * 0.25f;
            r.drawLine(top, top + Vec2{sway * R * 0.3f, -R * 0.35f}, fade(Color{60, 140, 70, 255}, a), std::max(1.0f, R * 0.07f));
            const Vec2 tip = top + Vec2{sway * R * 0.3f, -R * 0.35f};
            leaf(r, tip, Vec2{-0.8f + sway, -0.6f}.normalized(), R * 0.5f, R * 0.16f, fade(Color::lerp(glow, Color{40, 120, 50, 255}, 0.2f), a));
            leaf(r, tip, Vec2{0.8f + sway, -0.6f}.normalized(), R * 0.5f, R * 0.16f, fade(glow, a));
            break;
        }
        case kOwl:  // its ear tufts
            for (int side = -1; side <= 1; side += 2) {
                const Vec2 b{c.x + side * R * 0.55f, c.y - R * 0.7f};
                r.fillTriangle(b + Vec2{-R * 0.2f, R * 0.05f}, b + Vec2{R * 0.2f, R * 0.05f}, b + Vec2{side * R * 0.25f, -R * 0.45f}, fade(glow, a));
            }
            break;
        case kDragon:  // two horns, cream
            for (int side = -1; side <= 1; side += 2) {
                const Vec2 b{c.x + side * R * 0.45f, c.y - R * 0.75f};
                r.fillTriangle(b + Vec2{-R * 0.14f, R * 0.08f}, b + Vec2{R * 0.14f, R * 0.08f}, b + Vec2{side * R * 0.3f, -R * (0.45f + 0.04f * st)},
                               fade(Color{255, 236, 196, 255}, a));
            }
            break;
        case kJelly:  // a frill along the rim of its dome
            for (int i = 0; i < 7; ++i) {
                const float x = c.x + R * (-0.85f + i * 0.283f);
                r.fillCircle({x, c.y + R * 0.62f}, R * 0.17f, fade(Color::lerp(glow, core, 0.4f), 0.9f * a));
            }
            break;
        default: break;
    }
}
}  // namespace

namespace {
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
    // 2.162: each species' egg takes on a little of its colour (the void's, dark).
    const Color shell = p.species == 0 ? Color{214, 224, 248, 255}
                        : p.species == kVoid ? Color{70, 60, 100, 255}
                                             : Color::lerp(Color{214, 224, 248, 255}, p.core, 0.35f);
    r.fillConvexPolygon(pts, fade(shell, a));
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
    const auto& all = Companion::allSpecies();
    for (size_t i = 0; i < all.size(); ++i)
        if (c.species == all[i].id) p.species = static_cast<int>(i);
    return p;
}

CompanionPose companionPose(const CompanionLook& l) {
    CompanionPose p;
    const auto& all = Companion::allSpecies();
    p.species = l.species < all.size() ? l.species : 0;
    p.stage = std::clamp(int{l.stage}, 1, 5);
    const std::vector<CompanionColour> list = Companion::paletteOf(all[static_cast<size_t>(p.species)].id);
    const CompanionColour& col = l.colour < list.size() ? list[l.colour] : list.front();
    p.core = col.core;
    p.glow = col.glow;
    p.shifting = col.shifting;
    p.stars = std::min(int{l.stars}, int{CompanionLook::kMaxLookStars});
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
    drawBehind(r, c, R, p, core, glow, st, t, a);  // 2.162
    // Its tail streams away from where it goes (drifting down when it stays still); the jellyfish has its tentacles.
    if (st >= 2 && p.species != kJelly) {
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
            if (p.species == kLeaf) leaf(r, base, d, len * 1.1f, R * 0.17f, fade(st >= 4 ? core : glow, 0.95f * a));  // 2.162: leaves
            else r.fillTriangle(base + q * (R * 0.2f), base - q * (R * 0.2f), base + d * len, fade(st >= 4 ? core : glow, 0.95f * a));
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
    r.fillCircle({c.x - R * 0.36f, c.y - R * 0.4f}, R * 0.2f, fade(Color::white(), (p.species == kVoid ? 0.25f : 0.75f) * a));
    drawOnBody(r, c, R, p, core, glow, st, t, a);  // 2.162
    // The face: its eyes look where it goes; a blink every few seconds (the owl's, larger, in white rings; the
    // shadow's, glowing).
    const float ex = R * 0.34f, ey = c.y + R * 0.04f, look = std::clamp(p.lookX, -1.0f, 1.0f) * R * 0.12f;
    const float er = R * (p.species == kOwl ? 0.18f : 0.15f);
    const Color ink = p.species == kVoid ? fade(Color::lerp(glow, Color::white(), 0.6f), a) : fade(kInk, a);
    if (p.species == kOwl)
        for (int side = -1; side <= 1; side += 2) r.fillCircle({c.x + side * ex + look * 0.5f, ey}, er * 1.65f, fade(Color::white(), 0.9f * a));
    if (p.species == kVoid)
        for (int side = -1; side <= 1; side += 2) r.drawGlow({c.x + side * ex + look, ey}, er * 3.0f, fade(glow, 0.6f * a));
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
    if (p.species == kOwl)  // a beak in place of a mouth
        r.fillTriangle({m.x - R * 0.1f, m.y - R * 0.08f}, {m.x + R * 0.1f, m.y - R * 0.08f}, {m.x, m.y + R * 0.1f}, fade(Color{255, 190, 90, 255}, a));
    else if (p.mood == CompanionMood::Sad) r.drawArc({m.x, m.y + R * 0.12f}, R * 0.12f, std::max(1.0f, R * 0.05f), kPi * 1.2f, kPi * 1.8f, ink);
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
    if (p.species == kEmber)  // embers rising off the salamander
        for (int i = 0; i < 4; ++i) {
            const float k = std::fmod(t * 0.6f + i * 0.25f, 1.0f);
            r.fillCircle({c.x + std::sin(t * 2.0f + i * 1.7f) * R * 0.6f, c.y - R * (0.6f + 1.6f * k)}, R * 0.07f * (1.0f - k),
                         fade(Color{255, 170, 60, 255}, (1.0f - k) * a));
        }
    if (p.species == kLeaf)  // a leaf drifting down around the leaf spirit
        for (int i = 0; i < 2; ++i) {
            const float k = std::fmod(t * 0.25f + i * 0.5f, 1.0f), x = c.x + R * (i ? 1.2f : -1.3f) + std::sin(t * 2.0f + i) * R * 0.3f;
            leaf(r, {x, c.y - R * 1.2f + R * 2.4f * k}, Vec2{std::sin(t * 3.0f + i), 0.6f}.normalized(), R * 0.28f, R * 0.09f, fade(glow, (1.0f - k) * a));
        }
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
