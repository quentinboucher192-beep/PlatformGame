#include "ui/screens/RaidSheetSketch.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "engine/animation/Animation.h"
#include "engine/rendering/HudArt.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/enemies/BossAttackSheet.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/raid/RaidSheets.h"
#include "ui/screens/CreatureArt.h"

namespace cosmic {

namespace {

constexpr float kPi = 3.14159265f;

/// A long announce or hold drawn shorter (the loop stays short; the caption gives the real one).
float shown(float seconds, float fallback, float most = 3.0f) { return std::clamp(seconds > 0.0f ? seconds : fallback, 0.3f, most); }

/// The players of the drawing: three allies in their colours (a capsule and a head).
const Color kAllies[] = {{120, 220, 255, 255}, {255, 210, 122, 255}, {150, 255, 170, 255}, {255, 150, 210, 255}};

struct Ctx {
    GameServices& g;
    Renderer& r;
    Rect f;
    AnimationSetPtr fx;
    const EnemyDefinition* boss;
    Color tint;
    float t;
    mutable HudArt art;  // the pieces of ui/hud_parts.png the sketches are drawn with
    float floorY() const { return f.y + f.h * 0.84f; }
    float unit() const { return f.h / 180.0f; }  // the drawing's pixel (a frame 180 high)
};

void ally(const Ctx& c, Vec2 feet, int k, float alpha = 1.0f) {
    const float u = c.unit();
    const Color col = kAllies[k % 4].withAlphaF(alpha);
    c.art.panel({feet.x - 5.0f * u, feet.y - 16.0f * u, 10.0f * u, 13.0f * u}, 3.0f * u, col);
    c.art.dot({feet.x, feet.y - 20.0f * u}, 4.5f * u, col);
}

/// A clip of the gigaboss's effects sheet in `dst` (its frames at `fps`).
bool clip(const Ctx& c, const std::string& name, const Rect& dst, float fps, Color tint = Color::white(), bool flip = false) {
    if (name.empty() || !c.fx || !c.fx->texture) return false;
    const AnimationClip* cl = c.fx->clip(name);
    if (!cl || cl->frameCount() == 0) return false;
    const Rect src = c.fx->frameRect(*cl, static_cast<int>(c.t * fps) % cl->frameCount());
    c.r.drawTexture(*c.fx->texture, &src, dst, tint, BlendMode::Alpha, flip);
    return true;
}

/// A clip of the sheet (48 × 144) standing on `feet`, `h` high.
Rect clipBox(Vec2 feet, float h) { return {feet.x - h / 6.0f, feet.y - h, h / 3.0f, h}; }

/// The gigaboss itself, in `box` (its idle clip).
void bossAt(const Ctx& c, const Rect& box, Color mul = Color::white()) {
    if (c.boss) drawCreature(c.g, *c.boss, box, c.t, mul, "idle");
}

void ground(const Ctx& c) {
    c.art.gradientV({c.f.x, c.f.y, c.f.w, c.f.h}, Color{14, 18, 40, 255}, Color{6, 8, 18, 255});
    c.art.flat({c.f.x, c.floorY(), c.f.w, c.f.bottom() - c.floorY()}, 0.0f, Color{30, 26, 40, 255});
    c.art.flat({c.f.x, c.floorY(), c.f.w, std::max(1.0f, 2.0f * c.unit())}, 0.0f, c.tint.withAlpha(150));
}

/// Marks under every player, then the blow (falling from above, or out of the ground).
void marks(const Ctx& c, const raid::SheetSketch& k) {
    ground(c);
    const float u = c.unit();
    const int n = std::clamp(k.count > 0 ? k.count : 3, 1, 4);
    const float warn = shown(k.warn, 1.4f), cycle = warn + 1.4f, lt = std::fmod(c.t, cycle);
    bossAt(c, {c.f.x + c.f.w * 0.36f, c.f.y + 4.0f * u, c.f.w * 0.28f, c.f.h * 0.42f}, Color{255, 255, 255, 170});
    const float markW = 34.0f * u;
    for (int i = 0; i < n; ++i) {
        const float x0 = c.f.x + c.f.w * (static_cast<float>(i) + 1.0f) / static_cast<float>(n + 1);
        const Vec2 mark{x0, c.floorY()};
        // The player steps out once the mark is lit (half the announce), alternately left and right.
        const float out = std::clamp((lt - warn * 0.45f) / (warn * 0.35f), 0.0f, 1.0f);
        const float dir = i % 2 ? 1.0f : -1.0f;
        if (lt < warn + 0.6f) {
            const float p = std::clamp(lt / warn, 0.0f, 1.0f);
            c.art.ring(mark, markW * 0.5f, 2.0f * u, Color{255, 90, 40, static_cast<uint8_t>(120 + 120 * p)});
            c.art.arc(mark, markW * 0.35f, 3.0f * u, -kPi * 0.5f, -kPi * 0.5f + 2.0f * kPi * p, Color{255, 200, 120, 230});
        }
        ally(c, {x0 + dir * markW * 1.1f * out, c.floorY()}, i);
        if (lt >= warn && lt < warn + 0.6f) {  // the blow
            const float fall = std::clamp((warn + 0.25f - lt) / 0.25f, 0.0f, 1.0f);
            const float h = 70.0f * u;
            Rect dst = clipBox(mark, h);
            if (!k.rise) dst.y -= 60.0f * u * fall;
            if (!clip(c, k.clip, dst, 10.0f)) {  // no clip: a rock falling on the mark
                const float y = mark.y - 10.0f * u - 80.0f * u * fall;
                c.art.dot({mark.x, y}, 10.0f * u, Color{120, 104, 96, 255});
                c.art.ring({mark.x, y}, 10.0f * u, 2.0f * u, Color{60, 50, 48, 255});
            }
        }
    }
}

/// A gaze per player from its eye: it follows, freezes (brighter), fires along that line.
void beams(const Ctx& c, const raid::SheetSketch& k) {
    ground(c);
    const float u = c.unit();
    const float track = shown(k.track, 1.5f), lock = shown(k.lock, 0.45f, 1.5f), fire = shown(k.fire, 0.35f, 1.0f);
    const float cycle = track + lock + fire + 1.0f, lt = std::fmod(c.t, cycle);
    const Rect bb{c.f.center().x - c.f.w * 0.14f, c.f.y + 2.0f * u, c.f.w * 0.28f, c.f.h * 0.4f};
    bossAt(c, bb);
    const Vec2 eye{bb.center().x, bb.y + bb.h * 0.55f};
    for (int i = 0; i < 3; ++i) {
        const float base = c.f.x + c.f.w * (0.18f + 0.32f * static_cast<float>(i));
        auto where = [&](float time) { return base + std::sin(time * 1.7f + static_cast<float>(i) * 2.0f) * 24.0f * u; };
        const float aimT = std::min(lt, track);
        const Vec2 aim{where(std::floor(c.t / cycle) * cycle + aimT), c.floorY() - 10.0f * u};
        // The player: moving while tracked, stepping out of the line once it freezes.
        const float step = std::clamp((lt - track) / (lock + fire * 0.5f), 0.0f, 1.0f);
        const float px = lt < track ? where(c.t) : aim.x + (i % 2 ? 1.0f : -1.0f) * 30.0f * u * step;
        ally(c, {px, c.floorY()}, i);
        if (lt >= track + lock + fire) continue;
        const Vec2 d{aim.x - eye.x, aim.y - eye.y};
        const float len = std::max(1.0f, std::sqrt(d.x * d.x + d.y * d.y));
        const Vec2 end{eye.x + d.x / len * c.f.h * 1.6f, eye.y + d.y / len * c.f.h * 1.6f};
        if (lt < track) c.art.line(eye, end, 1.5f * u, c.tint.withAlpha(90));
        else if (lt < track + lock) c.art.line(eye, end, 2.5f * u, c.tint.withAlpha(200));
        else {
            c.art.line(eye, end, 9.0f * u, c.tint.withAlpha(140), BlendMode::Additive);
            c.art.line(eye, end, 3.0f * u, Color{255, 255, 255, 230});
        }
    }
}

/// Shockwaves (or a blade) along the floor; a player jumps over each.
void waves(const Ctx& c, const raid::SheetSketch& k) {
    ground(c);
    const float u = c.unit();
    const int storeys = std::clamp(k.storeys, 1, 3);
    const float cycle = 2.6f, lt = std::fmod(c.t, cycle), p = lt / cycle;
    std::vector<float> floors = {c.floorY()};
    for (int s = 1; s < storeys; ++s) {
        const float y = c.floorY() - static_cast<float>(s) * 46.0f * u;
        floors.push_back(y);
        c.art.flat({c.f.x + 8.0f * u, y, c.f.w - 16.0f * u, 3.0f * u}, 0.0f, Color{90, 96, 130, 255});
    }
    const float h = 46.0f * u;
    if (!k.wall) bossAt(c, {c.f.center().x - c.f.w * 0.12f, c.f.y + 4.0f * u, c.f.w * 0.24f, c.floorY() - c.f.y - 4.0f * u});
    for (size_t s = 0; s < floors.size(); ++s) {
        const float fy = floors[s];
        std::vector<std::pair<float, bool>> crests;  // x, mirrored
        if (k.wall) crests.push_back({c.f.x + c.f.w * (p * 1.2f - 0.1f), false});
        else {
            crests.push_back({c.f.center().x + c.f.w * 0.5f * p, false});
            crests.push_back({c.f.center().x - c.f.w * 0.5f * p, true});
        }
        // A player on this storey jumps as the crest passes under them.
        const float px = c.f.x + c.f.w * (s % 2 ? 0.28f : 0.78f);
        float lift = 0.0f;
        for (const auto& [x, flip] : crests) {
            const float dist = std::abs(x - px) / (40.0f * u);
            if (dist < 1.0f) lift = std::max(lift, std::cos(dist * kPi * 0.5f) * 30.0f * u);
            if (!clip(c, k.clip, clipBox({x, fy}, h), 12.0f, Color::white(), flip))
                c.art.spike({x, fy}, {x, fy - 16.0f * u}, 16.0f * u, c.tint);
        }
        ally(c, {px, fy - lift}, static_cast<int>(s));
    }
}

/// Plates held together (or targets broken together), then the gigaboss bare.
void plates(const Ctx& c, const raid::SheetSketch& k) {
    ground(c);
    const float u = c.unit();
    const int n = std::clamp(k.count > 0 ? k.count : 3, 1, 6);
    const float walk = 0.5f, hold = shown(k.hold, 3.0f), cycle = walk * static_cast<float>(n) + hold + 2.0f, lt = std::fmod(c.t, cycle);
    const float doneAt = walk * static_cast<float>(n) + hold;
    const bool done = lt >= doneAt;
    const Rect bb{c.f.center().x - c.f.w * 0.13f, c.f.y + 4.0f * u, c.f.w * 0.26f, c.f.h * 0.48f};
    if (done) c.r.drawGlow(bb.center(), bb.h * 0.7f, c.tint.withAlpha(static_cast<uint8_t>(120 + 100 * std::sin(c.t * 8.0f))));
    bossAt(c, bb);
    for (int i = 0; i < n; ++i) {
        const float x = c.f.x + c.f.w * (static_cast<float>(i) + 0.5f) / static_cast<float>(n);
        const bool high = n > 2 && i % 2 == 1;  // some on ledges: the group splits
        const float y = high ? c.floorY() - 52.0f * u : c.floorY();
        if (high) c.art.flat({x - 22.0f * u, y, 44.0f * u, 3.0f * u}, 0.0f, Color{90, 96, 130, 255});
        const float arrive = walk * static_cast<float>(i + 1);
        const bool on = lt >= arrive;
        const float held = std::clamp((lt - walk * static_cast<float>(n)) / hold, 0.0f, 1.0f);
        if (k.breaks) {
            // A target struck: cracks as the window runs, all break together at the end.
            const float rad = 11.0f * u;
            const Vec2 tc{x, y - 40.0f * u};
            if (!done) {
                c.art.dot(tc, rad, Color{150, 140, 170, 255});
                c.art.ring(tc, rad, 2.0f * u, c.tint);
                if (on) c.art.line({tc.x - rad * 0.6f, tc.y - rad * 0.4f}, {tc.x + rad * 0.5f * held, tc.y + rad * 0.5f}, 2.0f * u, Color{40, 30, 40, 255});
            } else {
                for (int s = 0; s < 6; ++s) {
                    const float a = static_cast<float>(s) * kPi / 3.0f;
                    const float dd = (lt - doneAt) * 40.0f * u;
                    c.art.dot({tc.x + std::cos(a) * dd, tc.y + std::sin(a) * dd}, 3.0f * u, Color{150, 140, 170, 200});
                }
            }
        } else {
            const std::string name = done && !k.clipDone.empty() ? k.clipDone : on && !k.clipHeld.empty() ? k.clipHeld : k.clip;
            if (!clip(c, name, clipBox({x, y}, 64.0f * u), 7.0f)) c.art.flat({x - 12.0f * u, y - 5.0f * u, 24.0f * u, 5.0f * u}, 0.0f, on ? c.tint : Color{120, 120, 140, 255});
            if (on && !done) {
                const Vec2 rc{x, y - 52.0f * u};
                c.art.ring(rc, 9.0f * u, 2.5f * u, Color{40, 30, 30, 200});
                c.art.arc(rc, 9.0f * u, 2.5f * u, -kPi * 0.5f, -kPi * 0.5f + 2.0f * kPi * held, Color{255, 210, 122, 255});
            }
        }
        // The player walks to it from the middle.
        const float wp = std::clamp(lt / arrive, 0.0f, 1.0f);
        const float sx = c.f.center().x + (static_cast<float>(i) - static_cast<float>(n - 1) * 0.5f) * 12.0f * u;
        const float px = sx + (x - sx) * wp + (k.breaks ? 16.0f * u : 0.0f);
        const float py = on ? y : c.floorY() + (y - c.floorY()) * std::clamp((wp - 0.7f) / 0.3f, 0.0f, 1.0f);
        ally(c, {px, py}, i);
    }
}

/// The arena cut in sectors: one announced, then turned over (its players fall upward).
void sectors(const Ctx& c, const raid::SheetSketch& k) {
    ground(c);
    const float u = c.unit();
    const int n = std::clamp(k.count > 0 ? k.count : 4, 2, 6);
    const float warn = shown(k.warn, 2.0f), on = shown(k.time, 4.5f), cycle = warn + on + 0.8f;
    const int idx = static_cast<int>(std::floor(c.t / cycle)) % n;
    const float lt = std::fmod(c.t, cycle);
    const float sw = c.f.w / static_cast<float>(n);
    c.art.flat({c.f.x, c.f.y, c.f.w, 4.0f * u}, 0.0f, Color{180, 120, 255, 180});  // the vault's field
    for (int i = 0; i < n; ++i) {
        const Rect band{c.f.x + sw * static_cast<float>(i), c.f.y, sw, c.floorY() - c.f.y};
        if (i > 0) c.art.flat({band.x, band.y, std::max(1.0f, u), band.h}, 0.0f, Color{80, 80, 120, 120});
        // A slab under which a player shelters.
        const Rect slab{band.center().x - 14.0f * u, c.f.y + 30.0f * u, 28.0f * u, 4.0f * u};
        c.art.flat(slab, 0.0f, Color{110, 110, 150, 255});
        if (i == idx && lt < warn + on) {
            const bool flipped = lt >= warn;
            const Color col = flipped ? Color{170, 110, 255, 70} : Color{255, 170, 60, static_cast<uint8_t>(30 + 40 * std::sin(c.t * 10.0f) * std::sin(c.t * 10.0f))};
            c.art.flat(band, 0.0f, col);
            c.art.rim(band, 0.0f, flipped ? Color{190, 140, 255, 230} : Color{255, 190, 90, 230}, 2.0f * u);
            for (int a = 0; a < 2; ++a) {
                const float ax = band.x + band.w * (0.3f + 0.4f * static_cast<float>(a));
                const float ay = band.y + band.h * 0.55f - std::fmod(c.t * 30.0f * u, 20.0f * u);
                c.art.spike({ax, ay}, {ax, ay - 9.0f * u}, 12.0f * u, Color{255, 230, 180, 220});
            }
        }
        // Its player: the one in the turned sector falls to the vault, under the slab it is safe.
        float py = c.floorY();
        if (i == idx && lt >= warn && lt < warn + on) py = std::max(slab.bottom() + 24.0f * u, c.floorY() - (lt - warn) * 220.0f * u);
        ally(c, {band.center().x + (i % 2 ? 12.0f : -12.0f) * u, py}, i);
    }
}

/// A tide rising over the arena; the players climb on the high platforms.
void tide(const Ctx& c, const raid::SheetSketch& k) {
    ground(c);
    const float u = c.unit();
    const float warn = shown(k.warn, 3.0f), hold = shown(k.time, 6.0f, 2.5f), cycle = warn + 1.0f + hold + 1.0f + 0.6f;
    const float lt = std::fmod(c.t, cycle);
    const float high = c.floorY() - 70.0f * u;
    for (float x : {0.22f, 0.5f, 0.78f}) c.art.flat({c.f.x + c.f.w * x - 26.0f * u, high, 52.0f * u, 4.0f * u}, 0.0f, Color{100, 130, 90, 255});
    float level = 0.0f;  // 0..1 of the tide's height
    if (lt >= warn && lt < warn + 1.0f) level = (lt - warn) / 1.0f;
    else if (lt >= warn + 1.0f && lt < warn + 1.0f + hold) level = 1.0f;
    else if (lt >= warn + 1.0f + hold && lt < warn + 2.0f + hold) level = 1.0f - (lt - warn - 1.0f - hold);
    const float top = c.floorY() - level * 52.0f * u;
    if (level > 0.0f) {
        c.art.flat({c.f.x, top, c.f.w, c.floorY() - top + 2.0f}, 0.0f, Color{90, 220, 80, 150});
        c.art.flat({c.f.x, top, c.f.w, 2.0f * u}, 0.0f, Color{190, 255, 150, 220});
    } else if (lt < warn) {
        const uint8_t a = static_cast<uint8_t>(60 + 60 * std::sin(c.t * 9.0f) * std::sin(c.t * 9.0f));
        c.art.flat({c.f.x, c.floorY() - 52.0f * u, c.f.w, 52.0f * u}, 0.0f, Color{120, 255, 100, static_cast<uint8_t>(a / 3)});
    }
    for (int i = 0; i < 3; ++i) {
        const float x = c.f.x + c.f.w * (0.22f + 0.28f * static_cast<float>(i));
        const float climb = std::clamp((lt - warn * 0.3f) / (warn * 0.5f), 0.0f, 1.0f);
        const float fall = std::clamp((lt - warn - 2.0f - hold) / 0.5f, 0.0f, 1.0f);
        const float y = c.floorY() + (high - c.floorY()) * std::max(0.0f, climb - fall);
        ally(c, {x, y}, i);
    }
}

/// Darkness: the eye-light sweeps the arena and shows the platforms it touches.
void cone(const Ctx& c, const raid::SheetSketch& k) {
    const float u = c.unit();
    c.art.flat(c.f, 0.0f, Color{3, 3, 8, 255});
    const Vec2 eye{c.f.center().x, c.f.y + 26.0f * u};
    bossAt(c, {eye.x - c.f.w * 0.1f, c.f.y - 10.0f * u, c.f.w * 0.2f, c.f.h * 0.34f}, Color{120, 110, 140, 255});
    const float period = std::clamp(k.period > 0.0f ? k.period : 7.0f, 2.0f, 8.0f);
    const float angle = kPi * 0.5f + std::sin(c.t * 2.0f * kPi / period) * 0.75f, spread = 0.28f;
    const float reach = c.f.h * 1.4f;
    const Vec2 a{eye.x + std::cos(angle - spread) * reach, eye.y + std::sin(angle - spread) * reach};
    const Vec2 b{eye.x + std::cos(angle + spread) * reach, eye.y + std::sin(angle + spread) * reach};
    c.art.ray(eye, (a + b) * 0.5f, (b - a).length(), Color{255, 240, 255, 90});  // the eye-light, a fading wedge
    const float ys[] = {0.84f, 0.62f, 0.72f, 0.5f, 0.66f};
    for (int i = 0; i < 5; ++i) {
        const float x = c.f.x + c.f.w * (0.1f + 0.2f * static_cast<float>(i));
        const float y = c.f.y + c.f.h * ys[i];
        const float pa = std::atan2(y - eye.y, x - eye.x);
        const bool lit = std::abs(pa - angle) < spread;
        c.art.flat({x - 26.0f * u, y, 52.0f * u, 4.0f * u}, 0.0f, lit ? Color{230, 220, 255, 255} : Color{24, 22, 34, 255});
        if (i == 2) ally(c, {x, y}, 0, lit ? 1.0f : 0.35f);
    }
}

/// Its reinforcements out of their holes (the sprites of the enemies its rules name).
void summon(const Ctx& c, const raid::SheetSketch& k) {
    ground(c);
    const float u = c.unit();
    const int holes = std::clamp(k.count > 0 ? k.count : 3, 1, 5);
    const float cycle = 2.8f;
    bossAt(c, {c.f.center().x - c.f.w * 0.12f, c.f.y + 2.0f * u, c.f.w * 0.24f, c.f.h * 0.46f}, Color{255, 255, 255, 190});
    for (int i = 0; i < holes; ++i) {
        const float x = c.f.x + c.f.w * (static_cast<float>(i) + 0.5f) / static_cast<float>(holes);
        c.art.flat({x - 18.0f * u, c.floorY() - 2.0f * u, 36.0f * u, 6.0f * u}, 0.0f, Color{8, 4, 12, 255});
        if (k.enemies.empty()) continue;
        const EnemyDefinition* e = c.g.content.enemy(k.enemies[static_cast<size_t>(i) % k.enemies.size()]);
        if (!e) continue;
        // Out of the hole, one after the other, then up and away.
        const float lt = std::fmod(c.t + static_cast<float>(i) * 0.45f, cycle);
        const float rise = std::clamp(lt / 0.6f, 0.0f, 1.0f);
        const float sz = 30.0f * u;
        const Rect box{x - sz * 0.5f + (lt > 0.6f ? (lt - 0.6f) * 18.0f * u * (i % 2 ? 1.0f : -1.0f) : 0.0f), c.floorY() - sz * rise, sz, sz};
        c.r.pushClip({c.f.x, c.f.y, c.f.w, c.floorY() - c.f.y});
        drawCreature(c.g, *e, box, c.t, Color::white(), "idle");
        c.r.popClip();
    }
    ally(c, {c.f.x + c.f.w * 0.08f, c.floorY()}, 0);
}

// ------------------------------------------------------------------ raid « L'Horloger » (the Jardinier)

/// Its shears: a wedge from its hinge toward a player, tinted as it is announced; the player climbs out of it; then its
/// two blades close on its middle.
void wedge(const Ctx& c, const raid::SheetSketch& k) {
    ground(c);
    const float u = c.unit();
    const float warn = shown(k.warn, 1.5f), snap = shown(k.time, 0.3f, 1.0f), cycle = warn + snap + 0.9f, lt = std::fmod(c.t, cycle);
    const Rect bb{c.f.x + c.f.w * 0.04f, c.f.y + 8.0f * u, c.f.w * 0.26f, c.floorY() - c.f.y - 8.0f * u};
    bossAt(c, bb);
    const Vec2 hinge{bb.right() - bb.w * 0.2f, bb.y + bb.h * 0.42f};
    const float shelf = c.floorY() - 60.0f * u;
    c.art.flat({c.f.x + c.f.w * 0.62f, shelf, c.f.w * 0.3f, 4.0f * u}, 0.0f, Color{90, 70, 48, 255});
    const Vec2 target{c.f.x + c.f.w * 0.76f, c.floorY() - 12.0f * u};
    const float aim = std::atan2(target.y - hinge.y, target.x - hinge.x), half = std::clamp(k.period > 0.0f ? k.period : 0.32f, 0.1f, 0.8f);
    const float reach = c.f.w * 0.92f;
    const float closing = std::clamp((lt - warn) / snap, 0.0f, 1.0f);
    const float off = lt < warn ? half : half * (1.0f - closing);
    const uint8_t fill = static_cast<uint8_t>(lt < warn ? 20 + 60 * (lt / warn) : 110);
    for (int s = 0; s < 8; ++s) {
        const float a0 = aim - off + 2.0f * off * static_cast<float>(s) / 8.0f, a1 = aim - off + 2.0f * off * static_cast<float>(s + 1) / 8.0f;
        const float am = (a0 + a1) * 0.5f;
        c.art.ray(hinge, hinge + Vec2{std::cos(am), std::sin(am)} * reach, 2.0f * reach * std::sin((a1 - a0) * 0.5f),
                  Color{255, 120, 100, static_cast<uint8_t>(std::min(255, fill * 2))});
    }
    for (float side : {-1.0f, 1.0f}) {
        const float a = aim + side * off;
        c.art.line(hinge, hinge + Vec2{std::cos(a), std::sin(a)} * reach, (lt < warn ? 2.0f : 4.0f) * u, lt < warn ? Color{255, 140, 120, 200} : Color{255, 246, 236, 255});
    }
    // One player climbs out of the wedge during the announce; another stays out of it.
    const float climb = std::clamp((lt - warn * 0.35f) / (warn * 0.4f), 0.0f, 1.0f);
    ally(c, {target.x, c.floorY() + (shelf - c.floorY()) * climb}, 0);
    ally(c, {c.f.x + c.f.w * 0.5f, shelf - 50.0f * u}, 1);
}

/// Its seeds: a mark under each player, the seed sprouting; one stays, the vine bursts and seizes them; another breaks its
/// knot. The vine's top is a platform.
void vines(const Ctx& c, const raid::SheetSketch& k) {
    ground(c);
    const float u = c.unit();
    const float grow = shown(k.warn, 2.0f), cycle = grow + 2.6f, lt = std::fmod(c.t, cycle);
    bossAt(c, {c.f.x + c.f.w * 0.02f, c.f.y + 8.0f * u, c.f.w * 0.22f, c.floorY() - c.f.y - 8.0f * u}, Color{255, 255, 255, 190});
    const float h = 90.0f * u;
    for (int i = 0; i < 3; ++i) {
        const float x = c.f.x + c.f.w * (0.38f + 0.2f * static_cast<float>(i));
        const Vec2 seed{x, c.floorY()};
        const bool stays = i == 1;
        const float out = stays ? 0.0f : std::clamp((lt - grow * 0.4f) / (grow * 0.3f), 0.0f, 1.0f);
        if (lt < grow) {
            const float p = std::clamp(lt / grow, 0.0f, 1.0f);
            c.art.ring(seed, 16.0f * u, 2.0f * u, Color{143, 232, 160, static_cast<uint8_t>(120 + 120 * p)});
            c.art.arc(seed, 11.0f * u, 3.0f * u, -kPi * 0.5f, -kPi * 0.5f + 2.0f * kPi * p, Color{200, 255, 210, 230});
            clip(c, "seed", clipBox(seed, h * 0.5f), 4.0f);
        } else {
            clip(c, lt < grow + 0.3f ? "vine_grow" : "vine", clipBox(seed, h), 10.0f);
        }
        const float dir = i == 0 ? -1.0f : 1.0f;
        ally(c, {x + dir * 30.0f * u * out, c.floorY()}, i);
        if (stays && lt >= grow) {
            // Seized: its knot (a ring of vines), broken by an ally a moment later.
            const bool broken = lt > grow + 1.6f;
            if (!broken) c.art.ring({x, c.floorY() - 12.0f * u}, 12.0f * u, 3.0f * u, Color{143, 232, 160, 255});
        }
    }
    // An ally on a vine's top (its platform).
    if (lt >= grow + 0.5f) ally(c, {c.f.x + c.f.w * 0.78f, c.floorY() - h * 0.66f}, 3);
}

/// Its brambles: from both walls toward the middle, the players pushed together; its spring jammed, they wither back.
void brambles(const Ctx& c, const raid::SheetSketch& k) {
    (void)k;
    ground(c);
    const float u = c.unit();
    const float cycle = 5.0f, lt = std::fmod(c.t, cycle);
    const float reach = lt < 3.6f ? std::clamp(lt / 3.6f, 0.0f, 1.0f) : std::clamp(1.0f - (lt - 3.6f) / 1.0f, 0.0f, 1.0f);
    const float w = c.f.w * 0.32f * reach, h = c.f.h * 0.5f;
    bossAt(c, {c.f.center().x - c.f.w * 0.1f, c.f.y + 8.0f * u, c.f.w * 0.2f, c.floorY() - c.f.y - 8.0f * u}, Color{255, 255, 255, 170});
    for (int side = 0; side < 2; ++side) {
        if (w < 1.0f) continue;
        const float x0 = side == 0 ? c.f.x : c.f.right() - w;
        for (float x = 0.0f; x < w; x += h / 3.0f) {
            const float tw = std::min(h / 3.0f, w - x);
            clip(c, "bramble", {side == 0 ? x0 + x : x0 + w - x - tw, c.floorY() - h, tw, h}, 6.0f, Color::white(), side == 1);
        }
    }
    const float squeeze = 0.32f * reach;
    for (int i = 0; i < 3; ++i) ally(c, {c.f.x + c.f.w * (0.14f + squeeze + (0.36f - squeeze * 0.6f) * static_cast<float>(i)), c.floorY()}, i);
}

/// L'heure folle: its dial racing, the shots across the arena faster, then faster still in a surge; the player keeps
/// their own pace.
void tempo(const Ctx& c, const raid::SheetSketch& k) {
    ground(c);
    const float u = c.unit();
    const float cycle = 4.0f, lt = std::fmod(c.t, cycle);
    const bool surge = lt > 2.2f;
    const float base = std::max(1.0f, k.hold > 0.0f ? k.hold : 1.25f), top = std::max(base, k.time > 0.0f ? k.time : 1.6f);
    const float speed = surge ? top : base;
    bossAt(c, {c.f.x + c.f.w * 0.04f, c.f.y + 8.0f * u, c.f.w * 0.24f, c.floorY() - c.f.y - 8.0f * u});
    const Vec2 dial{c.f.center().x + c.f.w * 0.12f, c.f.y + c.f.h * 0.26f};
    const float rad = c.f.h * 0.18f;
    c.art.flat(c.f, 0.0f, Color{143, 255, 240, static_cast<uint8_t>(surge ? 26 : 12)}, BlendMode::Additive);
    c.art.dot(dial, rad, Color{14, 30, 34, 230});
    c.art.ring(dial, rad, 2.0f * u, Color{255, 210, 122, 255});
    const float minute = c.t * 2.4f * speed * (lt > 1.6f && lt <= 2.2f ? 2.0f : 1.0f);
    c.art.line(dial, dial + Vec2{std::sin(minute), -std::cos(minute)} * rad * 0.75f, 2.0f * u, Color{143, 255, 240, 255});
    c.art.line(dial, dial + Vec2{std::sin(minute / 12.0f), -std::cos(minute / 12.0f)} * rad * 0.45f, 3.0f * u, Color{255, 210, 122, 255});
    for (int i = 0; i < 3; ++i) {  // its shots, faster at its tempo
        const float x = std::fmod(c.t * 70.0f * u * speed + static_cast<float>(i) * c.f.w * 0.3f, c.f.w * 0.7f);
        c.art.dot({c.f.x + c.f.w * 0.28f + x, c.floorY() - (24.0f + 18.0f * static_cast<float>(i)) * u}, 3.5f * u, Color{255, 220, 140, 255});
    }
    ally(c, {c.f.x + c.f.w * 0.5f + std::sin(c.t * 1.5f) * 30.0f * u, c.floorY()}, 0);  // the player, at their own pace
}

// ------------------------------------------------------------------ raid « L'Horloger » (the Colosse de givre)
// Textures only (the owner's rule): its effects sheet and the sheet of its marks of frost
// (tools/assetgen/environment/horloger_glace_fx.py).

/// A square box of `s` centred on `c` (the effects of its sheets are drawn about their centre).
Rect around(Vec2 c, float s) { return {c.x - s * 0.5f, c.y - s * 0.5f, s, s}; }

/// A clip of its marks of frost in `dst`: looping at `fps`, or its frame at `progress` (0..1) when `progress` >= 0.
bool frost(const Ctx& c, const std::string& name, const Rect& dst, float fps, float progress = -1.0f) {
    const AnimationSetPtr fx = c.g.app.resources().animation("animations/colosse_givre_marques.json");
    if (!fx || !fx->texture) return false;
    const AnimationClip* cl = fx->clip(name);
    if (!cl || cl->frameCount() == 0) return false;
    const int n = cl->frameCount();
    const int f = progress >= 0.0f ? std::clamp(static_cast<int>(progress * static_cast<float>(n - 1) + 0.5f), 0, n - 1)
                                   : static_cast<int>(c.t * fps) % n;
    const Rect src = fx->frameRect(*cl, f);
    c.r.drawTexture(*fx->texture, &src, dst, Color::white(), BlendMode::Alpha);
    return true;
}

/// Motes of frost from `a` to `b` (a line drawn in textures).
void motes(const Ctx& c, Vec2 a, Vec2 b, int n, float s) {
    for (int i = 1; i <= n; ++i) frost(c, "trace", around(a + (b - a) * (static_cast<float>(i) / static_cast<float>(n)), s), 8.0f);
}

/// Its hanging shards: they form round two players, hang aimed at where they stood (their lines of frost), then fly all at
/// once; one player stepped out of its line, the other did not.
void shards(const Ctx& c, const raid::SheetSketch& k) {
    ground(c);
    const float u = c.unit();
    const float hang = shown(k.warn, 2.0f), cycle = 0.5f + hang + 1.0f, lt = std::fmod(c.t, cycle);
    bossAt(c, {c.f.x + c.f.w * 0.02f, c.f.y + 8.0f * u, c.f.w * 0.24f, c.floorY() - c.f.y - 8.0f * u}, Color{255, 255, 255, 190});
    for (int i = 0; i < 2; ++i) {
        const Vec2 stood{c.f.x + c.f.w * (0.48f + 0.3f * static_cast<float>(i)), c.floorY() - 10.0f * u};
        const Vec2 from{stood.x + (i == 0 ? -1.0f : 1.0f) * c.f.w * 0.12f, c.f.y + c.f.h * 0.2f};
        const Vec2 d = stood - from;
        const float len = std::max(1.0f, d.length());
        const Vec2 dir{d.x / len, d.y / len};
        const bool flying = lt >= 0.5f + hang;
        const Vec2 at = from + dir * (flying ? (lt - 0.5f - hang) * c.f.h * 1.6f : 0.0f);
        if (!flying && lt >= 0.5f) motes(c, from, from + dir * len * 1.2f, 5, 10.0f * u);
        clip(c, lt < 0.5f ? "eclat_forme" : flying ? "eclat_vol" : "eclat", around(at, 30.0f * u), 8.0f, Color::white(), dir.x < 0.0f);
        // The first one steps out of its line while it hangs; the second one stays.
        const float out = i == 0 ? std::clamp((lt - 0.5f) / (hang * 0.6f), 0.0f, 1.0f) : 0.0f;
        ally(c, {stood.x + 34.0f * u * out, c.floorY()}, i);
    }
}

/// Its breath: motes of frost from it to a player that follow them, hold still, then freeze them in ice; an ally breaks it.
void freeze(const Ctx& c, const raid::SheetSketch& k) {
    ground(c);
    const float u = c.unit();
    const float warn = shown(k.warn, 1.6f), cycle = warn + 2.8f, lt = std::fmod(c.t, cycle);
    const Rect bb{c.f.x + c.f.w * 0.02f, c.f.y + 8.0f * u, c.f.w * 0.24f, c.floorY() - c.f.y - 8.0f * u};
    bossAt(c, bb);
    const Vec2 mouth{bb.right() - bb.w * 0.15f, bb.y + bb.h * 0.45f};
    const float walk = std::clamp(lt / warn, 0.0f, 1.0f);
    const Vec2 feet{c.f.x + c.f.w * (0.5f + 0.16f * walk), c.floorY()};
    if (lt < warn) {
        motes(c, mouth, {feet.x, feet.y - 10.0f * u}, 6, (8.0f + 6.0f * walk) * u);
        frost(c, "cible", around({feet.x, feet.y - 10.0f * u}, 40.0f * u), 8.0f, walk);
        ally(c, feet, 0);
    } else {
        const float since = lt - warn;
        ally(c, feet, 0);
        const Rect ice{feet.x - 20.0f * u, feet.y - 40.0f * u, 40.0f * u, 40.0f * u};
        if (since <= 1.6f) clip(c, since < 0.3f ? "gel_forme" : since > 1.0f ? "gel_fele" : "gel", ice, 8.0f);
        else if (since < 2.0f) clip(c, "gel_brise", ice, 12.0f);
        ally(c, {feet.x + 26.0f * u, c.floorY()}, 1);  // an ally comes and strikes the ice
    }
}

/// Its giant snowflakes: one falls slowly over each player onto its frost on the ground; they leave it before it crushes.
void flakes(const Ctx& c, const raid::SheetSketch& k) {
    ground(c);
    const float u = c.unit();
    const float fall = shown(k.warn, 3.0f), cycle = fall + 0.8f, lt = std::fmod(c.t, cycle);
    bossAt(c, {c.f.x + c.f.w * 0.02f, c.f.y + 8.0f * u, c.f.w * 0.22f, c.floorY() - c.f.y - 8.0f * u}, Color{255, 255, 255, 190});
    for (int i = 0; i < 2; ++i) {
        const float x = c.f.x + c.f.w * (0.5f + 0.28f * static_cast<float>(i));
        const float p = std::clamp(lt / fall, 0.0f, 1.0f);
        const float s = 36.0f * u;
        if (lt < fall) {
            frost(c, "marque_sol", {x - 28.0f * u, c.floorY() - 14.0f * u, 56.0f * u, 24.0f * u}, 8.0f, p);
            clip(c, "flocon", around({x, c.f.y + 6.0f * u + (c.floorY() - c.f.y - s) * p + s * 0.5f}, s), 4.0f);
        } else {
            clip(c, "flocon_impact", {x - s * 0.5f, c.floorY() - s, s, s}, 10.0f);
        }
        const float out = std::clamp((lt - fall * 0.3f) / (fall * 0.4f), 0.0f, 1.0f);
        ally(c, {x + (i == 0 ? -1.0f : 1.0f) * 34.0f * u * out, c.floorY()}, i);
    }
}

/// Its hourglass turned over: its ring of slowed time spreads round it; one player runs out of it, the one caught inside
/// moves slowly (its own ring of slowed time round them).
void slowRing(const Ctx& c, const raid::SheetSketch& k) {
    ground(c);
    const float u = c.unit();
    const float warn = shown(k.warn, 2.5f), cycle = warn + 2.2f, lt = std::fmod(c.t, cycle);
    const Rect bb{c.f.center().x - c.f.w * 0.11f, c.f.y + 8.0f * u, c.f.w * 0.22f, c.floorY() - c.f.y - 8.0f * u};
    bossAt(c, bb);
    const Vec2 cc = bb.center();
    const float rad = c.f.w * 0.3f;
    const float p = std::clamp(lt / warn, 0.0f, 1.0f);
    if (lt < warn) clip(c, "ralenti", {cc.x - rad * p, cc.y - rad * 0.62f * p, 2.0f * rad * p, 1.24f * rad * p}, 10.0f);
    const float slow = std::clamp(k.hold > 0.0f ? k.hold : 0.5f, 0.2f, 1.0f);
    ally(c, {cc.x + rad * 0.5f + rad * 0.7f * std::clamp((lt - warn * 0.2f) / (warn * 0.6f), 0.0f, 1.0f), c.floorY()}, 0);
    const float crawl = lt < warn ? std::sin(lt * 3.0f) * 18.0f * u : std::sin(lt * 3.0f * slow) * 18.0f * u * slow;
    ally(c, {cc.x - rad * 0.45f + crawl, c.floorY()}, 1);
    if (lt >= warn) clip(c, "ralenti", {cc.x - rad * 0.45f + crawl - 22.0f * u, c.floorY() - 18.0f * u, 44.0f * u, 26.0f * u}, 10.0f);
}

/// A clip of the sheet in a loop (its announce, then the danger itself when `clipHeld` is set).
void loop(const Ctx& c, const raid::SheetSketch& k) {
    ground(c);
    const float u = c.unit();
    bossAt(c, {c.f.x + 6.0f * u, c.f.y + 6.0f * u, c.f.w * 0.36f, c.floorY() - c.f.y - 6.0f * u});
    const float cycle = 2.4f, lt = std::fmod(c.t, cycle);
    const std::string name = !k.clipHeld.empty() && lt >= 1.2f ? k.clipHeld : k.clip;
    const float h = c.floorY() - c.f.y - 10.0f * u;
    if (!clip(c, name, clipBox({c.f.x + c.f.w * 0.68f, c.floorY()}, h), 9.0f)) c.r.drawGlow({c.f.x + c.f.w * 0.68f, c.f.center().y}, h * 0.3f, c.tint);
    ally(c, {c.f.x + c.f.w * 0.9f, c.floorY()}, 0);
}

}  // namespace

void drawRaidSketch(GameServices& g, const Rect& frame, const raid::SheetSketch& k, const std::string& fx, const EnemyDefinition* boss, Color tint,
                    float t) {
    Renderer& r = g.app.renderer();
    Ctx c{g, r, frame, fx.empty() ? AnimationSetPtr{} : g.app.resources().animation(fx), boss, tint, t, HudArt(r, g.app.resources())};
    if (k.kind == "mark") marks(c, k);
    else if (k.kind == "beam") beams(c, k);
    else if (k.kind == "wave") waves(c, k);
    else if (k.kind == "plates") plates(c, k);
    else if (k.kind == "zone") sectors(c, k);
    else if (k.kind == "rise") tide(c, k);
    else if (k.kind == "cone") cone(c, k);
    else if (k.kind == "summon") summon(c, k);
    else if (k.kind == "wedge") wedge(c, k);        // raid « L'Horloger »: the Jardinier
    else if (k.kind == "vine") vines(c, k);
    else if (k.kind == "brambles") brambles(c, k);
    else if (k.kind == "tempo") tempo(c, k);
    else if (k.kind == "shards") shards(c, k);      // raid « L'Horloger »: the Colosse de givre
    else if (k.kind == "freeze") freeze(c, k);
    else if (k.kind == "flakes") flakes(c, k);
    else if (k.kind == "slow") slowRing(c, k);
    else loop(c, k);
}

std::string raidSketchCaption(const raid::SheetSketch& k) {
    const std::string kind = k.kind;
    if (kind == "mark") return "Schéma animé · annonce " + sheetNumber(k.warn, 2) + " s, quittez la marque";
    if (kind == "beam") return "Schéma animé · suit " + sheetNumber(k.track, 2) + " s, se fige " + sheetNumber(k.lock, 2) + " s, tire";
    if (kind == "wave") return std::string("Schéma animé · sautez au passage");
    if (kind == "plates")
        return k.breaks ? "Schéma animé · " + std::to_string(k.count) + " cibles à briser en " + sheetNumber(k.hold, 2) + " s"
                        : "Schéma animé · " + std::to_string(k.count) + " à tenir ensemble, " + sheetNumber(k.hold, 2) + " s";
    if (kind == "zone") return "Schéma animé · annonce " + sheetNumber(k.warn, 2) + " s, puis " + sheetNumber(k.time, 2) + " s à l'envers";
    if (kind == "rise") return "Schéma animé · annonce " + sheetNumber(k.warn, 2) + " s, montez";
    if (kind == "summon") return "Schéma animé · " + std::to_string(k.count) + " trous, ses renforts en sortent";
    if (kind == "cone") return "Schéma animé · le faisceau balaie l'arène en " + sheetNumber(k.period, 2) + " s";
    if (kind == "wedge") return "Schéma animé · annonce " + sheetNumber(k.warn, 2) + " s, sortez du coin";
    if (kind == "vine") return "Schéma animé · une liane en " + sheetNumber(k.warn, 2) + " s, ne restez pas sur la graine";
    if (kind == "brambles") return std::string("Schéma animé · elles avancent des murs, reculent quand son ressort est bloqué");
    if (kind == "tempo") return "Schéma animé · ×" + sheetNumber(k.hold, 2) + ", puis ×" + sheetNumber(k.time, 2) + " ; vous gardez votre temps";
    if (kind == "shards") return "Schéma animé · suspendus " + sheetNumber(k.warn, 2) + " s, puis tous ensemble : quittez leur ligne";
    if (kind == "freeze") return "Schéma animé · il suit " + sheetNumber(k.warn, 2) + " s, gèle ; frappez la glace";
    if (kind == "flakes") return "Schéma animé · il tombe en " + sheetNumber(k.warn, 2) + " s : quittez sa marque";
    if (kind == "slow") return "Schéma animé · annonce " + sheetNumber(k.warn, 2) + " s, puis ×" + sheetNumber(k.hold, 2) + " dans le cercle";

    return std::string("Animation du combat, planche d'effets du gigaboss");
}

}  // namespace cosmic
