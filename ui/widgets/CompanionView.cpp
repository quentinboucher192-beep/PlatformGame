#include "ui/widgets/CompanionView.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>

#include "engine/rendering/Renderer.h"
#include "game/companion/Companion.h"
#include "ui/screens/TutorialScenes.h"  // sheetFrame, drawSleepZ: the generated sheets (lot D)

namespace cosmic {

namespace {
const Color kInk{18, 22, 46, 255};

Color fade(Color c, float a) { return c.withAlphaF(c.a / 255.0f * std::clamp(a, 0.0f, 1.0f)); }

// 2.162: Companion::allSpecies() order (2.168: the mirage, an event's).
enum : int { kLumi, kLeaf, kEmber, kOwl, kJelly, kStar, kDragon, kVoid, kMirage };

// 2.164: the sheets of tools/assetgen/characters/companion_art.py: 160-px frames, the body a disc of radius 32 at
// their centre, every part drawn where the body is drawn (its frame's centre on the body's).
constexpr float kBodyPx = 32.0f;   // the body's radius; an orb's
constexpr float kSparkPx = 64.0f;  // the arm of a sparkle, of a star
constexpr float kLeafPx = 128.0f;  // the falling leaf's length
constexpr float kRingPx = 72.0f;   // the ring's radius
const char* const kParts = "animations/companion_parts.json";

const char* sheetOf(int species) {
    static const char* const k[] = {"animations/companion_lumi.json",    "animations/companion_sylvanox.json", "animations/companion_pyralis.json",
                                    "animations/companion_glacior.json", "animations/companion_aethra.json",   "animations/companion_noyau.json",
                                    "animations/companion_drakonys.json", "animations/companion_confins.json", "animations/companion_mirage.json"};
    return k[std::clamp(species, 0, static_cast<int>(kMirage))];
}

/// 2.168: the mirage's colours, through the rainbow in turn (`turns` of it), pale as light through a prism.
Color prism(float turns) {
    auto channel = [turns](float n) {
        const float k = std::fmod(n + 6.0f * (turns - std::floor(turns)), 6.0f);
        return static_cast<uint8_t>(255.0f * (1.0f - 0.55f * std::clamp(std::min(k, 4.0f - k), 0.0f, 1.0f)));
    };
    return Color{channel(5.0f), channel(3.0f), channel(1.0f), 255};
}

/// The frame of `clip` (at `time` of its loop) centred on `c`, `scale` screen pixels per texel, tinted, turned by
/// `angle` radians about its centre, mirrored.
void sprite(Renderer& r, const char* sheet, const char* clip, float time, Vec2 c, float scale, Color tint, float angle = 0.0f,
            bool flip = false) {
    std::shared_ptr<Texture> tex;
    Rect src;
    if (tint.a == 0 || scale <= 0.0f || !sheetFrame(sheet, clip, true, tex, src, time)) return;
    const float w = src.w * scale, h = src.h * scale;
    r.drawTexture(*tex, &src, {c.x - w * 0.5f, c.y - h * 0.5f, w, h}, tint, BlendMode::Alpha, flip, false, angle * 180.0f / kPi);
}

void sparkle(Renderer& r, Vec2 c, float s, Color col) { sprite(r, kParts, "sparkle", 0.0f, c, s / kSparkPx, col); }
void orb(Renderer& r, Vec2 c, float radius, Color col) { sprite(r, kParts, "orb", 0.0f, c, radius / kBodyPx, col); }

void drawEgg(Renderer& r, Vec2 c, float R, const CompanionPose& p, float t) {
    const float a = p.alpha, k = R / kBodyPx;
    const float shake = p.hatch > 0.0f ? std::sin(t * 38.0f) * R * 0.07f * p.hatch : std::sin(t * 1.4f) * R * 0.02f;
    c.x += shake;
    r.drawGlow(c, R * (2.2f + 0.3f * std::sin(t * 2.0f) + 1.5f * p.hatch), fade(p.glow, (0.3f + 0.5f * p.hatch) * a));
    // 2.162: each species' egg takes on a little of its colour (the void's, dark); 2.168: the mirage's, dark violet,
    // a swirl shimmering through the rainbow on it in place of the spots.
    const Color shell = p.species == 0 ? Color{214, 224, 248, 255}
                        : p.species == kVoid ? Color{70, 60, 100, 255}
                        : p.species == kMirage ? Color{58, 36, 96, 255}
                                               : Color::lerp(Color{214, 224, 248, 255}, p.core, 0.35f);
    sprite(r, kParts, "egg", 0.0f, c, k, fade(shell, a));
    if (p.species == kMirage) sprite(r, sheetOf(kMirage), "egg_glyph", 0.0f, c, k, fade(prism(t * 0.15f), 0.9f * a));
    else sprite(r, kParts, "egg_spots", 0.0f, c, k, fade(p.glow, 0.55f * a));
    sprite(r, kParts, "egg_shine", 0.0f, c, k, fade(Color::white(), 0.75f * a));
    // Cracks, more and more, the light leaking through them.
    const int cracks = std::min(5, static_cast<int>(p.hatch * 5.0f + 0.999f));
    if (cracks <= 0) return;
    sprite(r, kParts, "egg_crack", static_cast<float>(cracks) - 0.5f, c, k, fade(p.core, a));  // fps 1: frame k at k + 0.5
    for (int i = 0; i < cracks; ++i)
        r.drawGlow({c.x - R * 0.52f + R * 0.28f * static_cast<float>(i), c.y + R * (-0.15f + 0.12f * static_cast<float>(i % 3))}, R * 0.5f,
                   fade(p.glow, 0.5f * a * p.hatch));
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
    if (p.species == kMirage && p.core == Companion::allSpecies()[kMirage].core) {
        // 2.168: the mirage in its own colour (« Naturel »): the rainbow, slowly (its glow, a little of it in its core).
        glow = Color::lerp(prism(t * 0.08f), p.glow, 0.3f);
        core = Color::lerp(Color::white(), glow, 0.2f);
    } else if (p.shifting) {  // « Nébuleuse »: violet, cyan, rose in turn
        const float k = 0.5f + 0.5f * std::sin(t * 0.7f), k2 = 0.5f + 0.5f * std::sin(t * 0.43f + 1.0f);
        glow = Color::lerp(Color::lerp(Color{176, 76, 255, 255}, Color{57, 240, 216, 255}, k), Color{255, 90, 160, 255}, k2 * 0.6f);
        core = Color::lerp(Color::white(), glow, 0.25f);
    }
    const int st = std::clamp(p.stage, 1, 5);
    const float mt = p.moodTime, k = R / kBodyPx;
    const char* const sheet = sheetOf(p.species);
    // Its bobbing, and the mood's bounce.
    float bob = std::sin(t * 2.3f) * R * 0.12f;
    if (p.mood == CompanionMood::Happy) bob -= std::fabs(std::sin(mt * 9.0f)) * R * 0.4f * std::max(0.0f, 1.0f - mt / 1.2f);
    if (p.mood == CompanionMood::Cheer) bob -= std::fabs(std::sin(mt * 7.0f)) * R * 0.45f;
    if (p.mood == CompanionMood::Sad) bob = std::sin(t * 1.2f) * R * 0.05f + R * 0.12f;
    if (p.mood == CompanionMood::Sleep) bob = std::sin(t * 0.9f) * R * 0.08f;
    const Vec2 c{c0.x, c0.y + bob};

    r.drawGlow(c, R * (2.3f + 0.35f * st + 0.15f * std::sin(t * 3.0f)), fade(glow, 0.32f * a));
    // Astre and Supernova: turning rays behind it; Supernova, a ring.
    if (st >= 4) sprite(r, kParts, st == 5 ? "rays10" : "rays8", 0.0f, c, k * (1.0f + 0.08f * std::sin(t * 3.0f)), fade(glow, 0.3f * a), t * 0.6f);
    if (st >= 5) sprite(r, kParts, "ring", 0.0f, c, R * 1.5f / kRingPx, fade(core, 0.55f * a));
    // The star's points, the shadow's wisps: turning behind it.
    if (p.species == kStar) sprite(r, sheet, "spin", t, c, k, fade(Color::lerp(glow, core, 0.3f), a), t * 0.4f);
    if (p.species == kVoid) sprite(r, sheet, "spin", t, c, k, fade(glow, 0.8f * a), t * 0.5f);
    if (p.species == kMirage) sprite(r, sheet, "spin", t, c, k, fade(Color::lerp(glow, Color::white(), 0.4f), 0.9f * a), -t * 0.3f);  // its prism shards
    // Its tail streams away from where it goes (drifting down when it stays still); the jellyfish has its tentacles.
    if (st >= 2 && p.species != kJelly) {
        const float speed = std::sqrt(p.velocity.x * p.velocity.x + p.velocity.y * p.velocity.y);
        Vec2 dir = speed > 12.0f ? Vec2{-p.velocity.x / speed, -p.velocity.y / speed} : Vec2{std::sin(t * 1.7f) * 0.35f, 1.0f};
        const float dl = std::sqrt(dir.x * dir.x + dir.y * dir.y);
        dir = {dir.x / dl, dir.y / dl};
        const Vec2 q{-dir.y, dir.x};
        const int n = 3 + st;
        for (int i = n; i >= 1; --i) {
            const float f = static_cast<float>(i) / n;
            const Vec2 pos = c + dir * (R * 0.5f * i) + q * (std::sin(t * 5.0f - i * 0.8f) * R * 0.14f * f);
            orb(r, pos, R * (0.7f - 0.55f * f), fade(Color::lerp(core, glow, f), (0.75f - 0.6f * f) * a));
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
            orb(r, o, R * (front ? 0.11f : 0.08f), fade(core, (front ? 1.0f : 0.6f) * a));
        }
    };
    orbit(false);
    // Its crest: two flames (Lueur), three (Feu follet), a crown (Astre, Supernova); the leaf spirit's, leaves.
    if (st >= 2) {
        const bool leaves = p.species == kLeaf;
        const char* crest = st == 2 ? (leaves ? "leaves2" : "crest2") : st == 3 ? (leaves ? "leaves3" : "crest3") : (leaves ? "leaves5" : "crest5");
        sprite(r, kParts, crest, t, c, k, fade(st >= 4 ? core : glow, 0.95f * a));
    }
    // 2.161: past Supernova, its star levels: a crown of stars over it (the last ten), a golden ring around it for
    // each ten (three at most).
    if (p.stars > 0) {
        const int shown = (p.stars - 1) % 10 + 1, rings = std::min(3, p.stars / 10);
        const Color gold{255, 226, 140, 255};
        for (int i = 0; i < rings; ++i)
            sprite(r, kParts, "ring", 0.0f, c, R * (1.62f + 0.16f * i) / kRingPx, fade(gold, (0.45f + 0.15f * std::sin(t * 2.0f + i)) * a));
        for (int i = 0; i < shown; ++i) {
            const float ang = -kPi * 0.85f + kPi * 0.7f * (shown == 1 ? 0.5f : static_cast<float>(i) / (shown - 1));
            const Vec2 o{c.x + std::cos(ang) * R * 1.4f, c.y + std::sin(ang) * R * 1.4f};
            const float s = R * (0.13f + 0.03f * std::sin(t * 5.0f + i * 0.9f));
            r.drawGlow(o, s * 2.2f, fade(gold, 0.45f * a));
            sprite(r, kParts, "star4", 0.0f, o, s * 1.6f / kSparkPx, fade(gold, a));
        }
    }
    // The body, its wings, tail, tentacles…: its glow, its core, what keeps its colours. The salamander is drawn
    // looking right (its tail on the left): mirrored when it looks left.
    const bool flip = p.species == kEmber && p.lookX <= 0.0f;
    sprite(r, sheet, "glow", t, c, k, fade(glow, a), 0.0f, flip);
    sprite(r, sheet, "core", t, c, k, fade(core, a), 0.0f, flip);
    sprite(r, sheet, "ink", t, c, k, fade(Color::white(), a), 0.0f, flip);
    // The face: its eyes look where it goes; a blink every few seconds (the owl's, larger, in its white rings; the
    // shadow's, glowing).
    const bool owl = p.species == kOwl;
    const Vec2 f{c.x + std::clamp(p.lookX, -1.0f, 1.0f) * R * 0.12f, c.y};
    const Color ink = p.species == kVoid ? fade(Color::lerp(glow, Color::white(), 0.6f), a) : fade(kInk, a);
    if (p.species == kVoid)
        for (int side = -1; side <= 1; side += 2) r.drawGlow({f.x + side * R * 0.34f, f.y + R * 0.04f}, R * 0.45f, fade(glow, 0.6f * a));
    const bool blink = std::fmod(t + 0.37f, 3.7f) < 0.12f;
    std::string eyes = "eyes_open";
    if (p.mood == CompanionMood::Happy || p.mood == CompanionMood::Cheer) eyes = "eyes_happy";
    else if (p.mood == CompanionMood::Sad) eyes = "eyes_sad";
    else if (p.mood == CompanionMood::Sleep || blink) eyes = "eyes_shut";
    const bool open = eyes == "eyes_open";
    if (owl) eyes += "_big";
    sprite(r, kParts, eyes.c_str(), 0.0f, f, k, ink);
    if (open) sprite(r, kParts, owl ? "glint_big" : "glint", 0.0f, f, k, fade(Color::white(), a));
    sprite(r, kParts, "cheeks", 0.0f, f, k, fade(Color::white(), a));
    // Its mouth: a smile, wide when happy, turned down when sad (the owl has its beak).
    if (!owl && p.mood != CompanionMood::Sleep)
        sprite(r, kParts, p.mood == CompanionMood::Sad ? "mouth_sad" : p.mood == CompanionMood::Idle ? "mouth_idle" : "mouth_smile", 0.0f, f, k, ink);
    orbit(true);
    // Cheering (a level finished, a level gained): sparkles burst around it.
    if (p.mood == CompanionMood::Cheer || (p.mood == CompanionMood::Happy && mt < 0.8f)) {
        const float kk = std::fmod(mt, 1.0f);
        for (int i = 0; i < 6; ++i) {
            const float ang = i * kPi / 3.0f + mt * 0.8f;
            sparkle(r, {c.x + std::cos(ang) * R * (1.1f + 1.4f * kk), c.y + std::sin(ang) * R * (1.1f + 1.4f * kk)}, R * 0.22f * (1.0f - kk),
                    fade(core, (1.0f - kk) * a));
        }
    }
    if (st >= 5) sparkle(r, {c.x + std::cos(t * 0.9f) * R * 1.5f, c.y + std::sin(t * 0.9f) * R * 1.5f}, R * 0.25f, fade(Color::white(), 0.8f * a));
    if (p.species == kEmber)  // embers rising off the salamander
        for (int i = 0; i < 4; ++i) {
            const float e = std::fmod(t * 0.6f + i * 0.25f, 1.0f);
            orb(r, {c.x + std::sin(t * 2.0f + i * 1.7f) * R * 0.6f, c.y - R * (0.6f + 1.6f * e)}, R * 0.07f * (1.0f - e),
                fade(Color{255, 170, 60, 255}, (1.0f - e) * a));
        }
    if (p.species == kLeaf)  // a leaf drifting down around the leaf spirit
        for (int i = 0; i < 2; ++i) {
            const float e = std::fmod(t * 0.25f + i * 0.5f, 1.0f), x = c.x + R * (i ? 1.2f : -1.3f) + std::sin(t * 2.0f + i) * R * 0.3f;
            const float ang = std::atan2(0.6f, std::sin(t * 3.0f + i));
            sprite(r, kParts, "leaf", 0.0f, {x, c.y - R * 1.2f + R * 2.4f * e}, R * 0.28f / kLeafPx, fade(glow, (1.0f - e) * a), ang);
        }
    if (p.mood == CompanionMood::Sleep)  // little « z » rising
        for (int i = 0; i < 3; ++i) {
            const float e = std::fmod(t * 0.4f + i / 3.0f, 1.0f);
            drawSleepZ(r, {c.x + R * (0.9f + 0.4f * e), c.y - R * (0.8f + 1.4f * e)}, R * (0.25f + 0.2f * e), fade(core, (1.0f - e) * a));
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
