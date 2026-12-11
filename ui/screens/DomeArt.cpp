// Raid 2 « L'HORLOGER » (docs/HORLOGER.md §23): the stage of LE DÔME, drawn with textures (see DomeArt.h).

#include "ui/screens/DomeArt.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

#include "engine/animation/Animation.h"
#include "engine/rendering/Renderer.h"
#include "engine/resources/ResourceManager.h"
#include "ui/online/RaidWidgets.h"
#include "ui/screens/HorlogerDome.h"
#include "ui/widgets/UIContext.h"

namespace cosmic::domeart {

namespace {

constexpr float kPi = 3.14159265f;
constexpr float kTau = 6.28318531f;
constexpr float kDeg = 57.2957795f;
// The sheets' scales (tools/assetgen/characters/horloger_dome.py).
constexpr float kRingUnits = 160.0f;      // horloger_dome_anneaux: a frame is 160 units around a portal
constexpr float kGaugeUnits = 133.3333f;  // horloger_dome_jauge
constexpr float kRimPx = 1.9f;            // horloger_dome_jante: pixels a unit (its pivot on the dial's centre)
constexpr float kHandPx = 1.5f;           // horloger_dome_aiguilles (its pivot on the axis)
constexpr float kRiftPx = 1.2f;           // horloger_dome_faille
constexpr int kMaxParticles = 14;

Color withA(Color c, float a) { return {c.r, c.g, c.b, static_cast<uint8_t>(std::clamp(a, 0.0f, 255.0f))}; }
Rect around(Vec2 c, float w, float h) { return {c.x - w * 0.5f, c.y - h * 0.5f, w, h}; }
const Color kViolet{180, 140, 255, 255};  // la Montée's

struct Sheet {
    AnimationSetPtr set;
    TexturePtr tex;
    explicit operator bool() const { return set && tex; }
    const AnimationClip* clip(const char* name) const { return set ? set->clip(name) : nullptr; }
    /// The frame `f` of a clip (clamped); false when there is no such clip.
    bool frame(const char* name, int f, Rect& out) const {
        const AnimationClip* c = clip(name);
        if (!c || c->frameCount() == 0) return false;
        out = set->frameRect(*c, std::clamp(f, 0, c->frameCount() - 1));
        return true;
    }
    /// The frame of a clip at `t` seconds (its own durations, looping).
    int frameAt(const char* name, float t) const {
        const AnimationClip* c = clip(name);
        if (!c || c->frameCount() == 0) return 0;
        const float total = std::max(0.01f, c->totalDuration());
        float local = std::fmod(std::max(0.0f, t), total), acc = 0.0f;
        for (int i = 0; i < c->frameCount(); ++i) {
            acc += c->durations[static_cast<size_t>(i)];
            if (local < acc) return i;
        }
        return c->frameCount() - 1;
    }
};

/// `smooth`: its texture smoothed (the Dôme's own pictures, drawn at any size); else the sheet's own (the films' pixel art).
Sheet load(ResourceManager& res, const std::string& path, bool smooth) {
    Sheet s;
    s.set = res.animation(path);
    if (s.set) s.tex = smooth ? res.texture(s.set->texturePath, false) : s.set->texture;
    return s;
}

/// A frame of a sheet into `dst` (turned by `deg` around `pivot`, dst-relative; its centre when null).
void sprite(Renderer& r, const Sheet& s, const char* clip, int f, const Rect& dst, Color tint = Color::white(), BlendMode blend = BlendMode::Alpha,
            float deg = 0.0f, const Vec2* pivot = nullptr) {
    Rect src;
    if (!s || tint.a == 0 || !s.frame(clip, f, src)) return;
    r.drawTexture(*s.tex, &src, dst, tint, blend, false, false, deg, pivot);
}

/// `src` of `tex` drawn into `dst`, only what falls in the disc (centre `c`, radius `rad`): horizontal bands, each cut
/// to the disc's chord at its widest (a band's corner never further than a band out of the disc: under the bezel).
void inDisc(Renderer& r, const Texture& tex, const Rect& src, const Rect& dst, Vec2 c, float rad, Color tint) {
    if (dst.w <= 0.0f || dst.h <= 0.0f || rad <= 1.0f) return;
    const float band = std::max(1.5f, rad / 16.0f);
    const float y0 = std::max(dst.y, c.y - rad), y1 = std::min(dst.bottom(), c.y + rad);
    for (float y = y0; y < y1 - 0.01f; y += band) {
        const float yb = std::min(y + band, y1);
        const float dy = (y <= c.y && yb >= c.y) ? 0.0f : std::min(std::abs(y - c.y), std::abs(yb - c.y));
        const float half = std::sqrt(std::max(0.0f, rad * rad - dy * dy));
        const float x0 = std::max(dst.x, c.x - half), x1 = std::min(dst.right(), c.x + half);
        if (x1 - x0 < 0.5f) continue;
        const Rect part{x0, y, x1 - x0, yb - y};
        const Rect sp{src.x + (x0 - dst.x) / dst.w * src.w, src.y + (y - dst.y) / dst.h * src.h, (x1 - x0) / dst.w * src.w, (yb - y) / dst.h * src.h};
        r.drawTexture(tex, &sp, part, tint);
    }
}

/// The stage on the screen: its window, a unit in pixels.
struct View {
    Rect stage;
    float k = 1.0f;
    Vec2 at(float x, float y) const { return {stage.x + x * k, stage.y + y * k}; }
    Vec2 at(Vec2 u) const { return at(u.x, u.y); }
};

float hourAngle(int hour) { return static_cast<float>(hour) / 12.0f * kTau - kPi * 0.5f; }

}  // namespace

// ---------------------------------------------------------------------------------------------- what it shows

Vec2 portalAt(int hour) {
    const float a = hourAngle(hour);
    return {kCentreX + std::cos(a) * kPortalOrbit, kCentreY + std::sin(a) * kPortalOrbit};
}

Anchor labelAt(int hour) {
    // The maquette's places: beside the portals of 2, 4, 8 and 10 h (outside the dial), over 12 h, under 6 h.
    switch (((hour % 12) + 12) % 12) {
        case 2: return {{655.0f, 185.0f}, 1};
        case 4: return {{655.0f, 555.0f}, 1};
        case 6: return {{410.0f, 681.0f}, 0};
        case 8: return {{165.0f, 555.0f}, -1};
        case 10: return {{165.0f, 185.0f}, -1};
        case 0: return {{410.0f, 59.0f}, 0};
        default: break;
    }
    // Another hour (a catalogue of other worlds): out of the dial along its hour.
    const float a = hourAngle(hour);
    const Vec2 p{kCentreX + std::cos(a) * (kDialR + 30.0f), kCentreY + std::sin(a) * (kDialR + 30.0f)};
    return {p, std::cos(a) > 0.3f ? 1 : std::cos(a) < -0.3f ? -1 : 0};
}

WorldLook lookOf(const raid::DomeWorld& w) {
    WorldLook l;
    l.open = w.open;
    l.repair = std::clamp(static_cast<float>(w.repair) / 100.0f, 0.0f, 1.0f);
    l.lawMad = w.repair < 100;
    l.boss = w.boss;
    if (w.world) {
        l.color = w.world->color;
        l.dir = w.world->dir;
        l.bossEnemy = w.world->bossEnemy;
        l.hour = w.world->hour;
    }
    return l;
}

std::string particleOf(const std::string& dir) {
    if (dir == "serre") return "leaf";
    if (dir == "glacier") return "snow";
    if (dir == "forge") return "ember";
    if (dir == "ruines") return "stone";
    if (dir == "archives") return "page";
    if (dir == "cadran") return "cog";
    return "mote";
}

CoreLook coreLookOf(const raid::DomeState& d) {
    CoreLook c;
    c.total = std::max(1, static_cast<int>(d.worlds.size()));
    c.fallen = std::clamp(d.fallen, 0, c.total);
    c.open = d.finalOpen;
    c.innomme = d.innomme;
    c.lit = c.open ? kSteps : static_cast<int>(std::lround(static_cast<float>(c.fallen) / static_cast<float>(c.total) * kSteps));
    return c;
}

std::string worldSub(const raid::DomeWorld& w) {
    if (!w.open) return "fermé · prochaine étape";
    if (w.boss == raid::BossState::Fallen) return "réparé · gardien tombé";
    if (w.boss == raid::BossState::Awake) return "gardien éveillé · " + std::to_string(std::clamp(w.bossHealth / 100, 0, 100)) + " %";
    return "réparé à " + std::to_string(w.repair) + " %";
}

std::string coreSub(const raid::DomeState& d) {
    if (d.innomme == raid::InnommeState::Pushed) return "ouverte · l'Innommé repoussé";
    if (d.finalOpen) return "ouverte · l'Innommé attend";
    return "scellée · " + std::to_string(d.fallen) + " / " + std::to_string(d.worlds.size()) + " gardiens tombés";
}

// ---------------------------------------------------------------------------------------------- its pictures

struct DomeStage::Art {
    Sheet pieces, rings, gauge, rim, hands, rift;              // horloger_dome.py (smoothed)
    Sheet gearG, gearM, gearP, escape, crown, flake, page;    // the films' (pixel art)
    TexturePtr dial, rays, vignette, sky, stars, streaks;
    std::unordered_map<std::string, Sheet> guardians;         // by enemy (their own sheets)
    std::unordered_map<std::string, TexturePtr> worlds;       // by folder (the films' pictures of the six worlds)
    ResourceManager* res = nullptr;

    const Sheet& guardian(const std::string& enemy) {
        auto it = guardians.find(enemy);
        if (it == guardians.end()) {
            const std::string path = "animations/" + enemy + ".json";
            it = guardians.emplace(enemy, enemy.empty() || !res->exists(path) ? Sheet{} : load(*res, path, false)).first;
        }
        return it->second;
    }
    const TexturePtr& world(const std::string& dir) {
        auto it = worlds.find(dir);
        if (it == worlds.end()) {
            // A world without its picture (another catalogue): its glass alone, never a checkerboard.
            const std::string path = "stories/horloger/monde_" + dir + ".png";
            it = worlds.emplace(dir, dir.empty() || !res->exists(path) ? TexturePtr{} : res->texture(path)).first;
        }
        return it->second;
    }
};

DomeStage::Art& DomeStage::art(ResourceManager& res) {
    if (art_ && art_->res == &res) return *art_;
    art_ = std::make_shared<Art>();
    Art& a = *art_;
    a.res = &res;
    a.pieces = load(res, "animations/horloger_dome_pieces.json", true);
    a.rings = load(res, "animations/horloger_dome_anneaux.json", true);
    a.gauge = load(res, "animations/horloger_dome_jauge.json", true);
    a.rim = load(res, "animations/horloger_dome_jante.json", true);
    a.hands = load(res, "animations/horloger_dome_aiguilles.json", true);
    a.rift = load(res, "animations/horloger_dome_faille.json", true);
    a.gearG = load(res, "animations/stories/horloger_engrenage_grand.json", false);
    a.gearM = load(res, "animations/stories/horloger_engrenage_moyen.json", false);
    a.gearP = load(res, "animations/stories/horloger_engrenage_petit.json", false);
    a.escape = load(res, "animations/stories/horloger_echappement.json", false);
    a.crown = load(res, "animations/stories/horloger_couronne.json", false);
    a.flake = load(res, "animations/stories/horloger_flocon.json", false);
    a.page = load(res, "animations/stories/horloger_page.json", false);
    a.dial = res.texture("ui/raids/dome/cadran.png", false);
    a.rays = res.texture("ui/raids/dome/rayons.png", false);
    a.vignette = res.texture("ui/raids/dome/vignette.png", false);
    a.sky = res.texture("ui/raids/dome/ciel.png", false);
    a.stars = res.texture("stories/horloger/etoiles.png");
    a.streaks = res.texture("stories/horloger/filantes.png");
    return a;
}

// ---------------------------------------------------------------------------------------------- particles and dust

float DomeStage::random() {
    seed_ = static_cast<uint32_t>((static_cast<uint64_t>(seed_) * 16807u) % 2147483647u);
    return static_cast<float>(seed_) / 2147483647.0f;
}

void DomeStage::spawn(size_t k, const WorldLook& w) {
    const Vec2 o = portalAt(w.hour);
    const float ang = random() * kTau;
    const bool law = w.lawMad;
    Particle p;
    p.p = {o.x + std::cos(ang) * kPortalR * 0.9f, o.y + std::sin(ang) * kPortalR * 0.9f};
    p.max = 2.5f + random() * 2.0f;
    p.rot = random() * kTau;
    p.spin = (random() - 0.5f) * 3.0f;
    p.frame = random() < 0.5f ? 0 : 1;
    p.angle = ang;
    p.radius = kPortalR + 16.0f + random() * 16.0f;
    const std::string kind = particleOf(w.dir);
    // Each world's law of time, mad then calmed (docs/HORLOGER.md: its law and its calm).
    if (kind == "leaf") {  // the vines grow too fast: the leaves burst out
        const float v = law ? 40.0f : 18.0f;
        p.v = {std::cos(ang) * v, std::sin(ang) * v + 8.0f};
        p.gravity = 14.0f;
        p.tint = random() < 0.5f ? 0 : 1;
    } else if (kind == "snow") {  // the snow falls in slow motion
        p.v = {std::cos(ang) * 6.0f, law ? 6.0f : 26.0f};
        p.max = law ? 5.0f : 2.6f;
    } else if (kind == "ember") {
        p.v = {(random() - 0.5f) * 18.0f, -30.0f - random() * 30.0f};
        p.max = 1.3f + random();
    } else if (kind == "stone") {  // the fallen stones rise again
        p.v = {std::cos(ang) * 8.0f, law ? -22.0f : 24.0f};
        p.tint = random() < 0.5f ? 0 : 1;
    } else if (kind == "page") {  // the pages stay frozen between two seconds
        p.v = {std::cos(ang) * 16.0f, std::sin(ang) * 16.0f + (law ? 0.0f : 10.0f)};
        p.frozen = law;
        p.max = 3.6f;
    } else if (kind == "cog") {  // the laws change hour after hour: the cogs turn either way
        p.max = 4.5f;
        p.dir = law ? (random() < 0.5f ? 1 : -1) : 1;
    } else {
        p.v = {std::cos(ang) * 10.0f, std::sin(ang) * 10.0f};
    }
    parts_[k].push_back(p);
}

void DomeStage::update(float dt, const raid::DomeState& d) {
    dt = std::clamp(dt, 0.0f, 0.05f);
    if (dust_.empty())
        for (int i = 0; i < 46; ++i) dust_.push_back({{random() * kStageW, random() * kStageH}, 4.0f + random() * 9.0f, random() * kTau});
    for (Mote& m : dust_) {
        m.p.y -= m.speed * dt;
        if (m.p.y < -4.0f) m.p.y = kStageH + 4.0f;
    }
    parts_.resize(d.worlds.size());
    spawnClock_.resize(d.worlds.size(), 0.0f);
    for (size_t k = 0; k < d.worlds.size(); ++k) {
        const WorldLook w = lookOf(d.worlds[k]);
        std::vector<Particle>& P = parts_[k];
        if (!w.open) {  // a closed world: nothing comes out of it
            P.clear();
            continue;
        }
        spawnClock_[k] += dt;
        while (spawnClock_[k] > 0.2f) {
            spawnClock_[k] -= 0.2f;
            if (P.size() < kMaxParticles) spawn(k, w);
        }
        const bool cog = particleOf(w.dir) == "cog";
        const Vec2 o = portalAt(w.hour);
        for (size_t i = P.size(); i-- > 0;) {
            Particle& p = P[i];
            p.life += dt;
            if (p.life > p.max) {
                P.erase(P.begin() + static_cast<std::ptrdiff_t>(i));
                continue;
            }
            if (cog) {
                const float a = p.angle + p.life * 0.9f * static_cast<float>(p.dir);
                p.p = {o.x + std::cos(a) * p.radius, o.y + std::sin(a) * p.radius};
                continue;
            }
            if (p.frozen && p.life > 0.45f) p.v = {0.0f, 0.0f};
            p.v.y += p.gravity * dt;
            p.p = p.p + p.v * dt;
            p.rot += p.spin * dt;
        }
    }
}

int DomeStage::particles() const {
    int n = 0;
    for (const auto& P : parts_) n += static_cast<int>(P.size());
    return n;
}

// ---------------------------------------------------------------------------------------------- the stage, layer by layer

namespace {

void gear(Renderer& r, const Sheet& s, float frameSize, const View& v, float x, float y, float scale, float ft, float alpha) {
    const AnimationClip* c = s.clip("tourne");
    if (!c) return;
    const int n = std::max(1, c->frameCount());
    const int f = ((static_cast<int>(std::floor(ft)) % n) + n) % n;
    const float side = frameSize * scale * v.k;
    sprite(r, s, "tourne", f, around(v.at(x, y), side, side), Color{255, 255, 255, static_cast<uint8_t>(alpha * 255.0f)});
}

}  // namespace

void drawEmblem(Renderer& r, ResourceManager& res, const Rect& box, float t, Color tint) {
    const Sheet big = load(res, "animations/stories/horloger_engrenage_grand.json", false);
    const Sheet mid = load(res, "animations/stories/horloger_engrenage_moyen.json", false);
    const float side = std::min(box.w, box.h);
    if (side <= 2.0f) return;
    const Vec2 c = box.center();
    auto frameOf = [](const Sheet& s, float ft) {
        const AnimationClip* clip = s.clip("tourne");
        const int n = clip ? std::max(1, clip->frameCount()) : 1;
        return ((static_cast<int>(std::floor(ft)) % n) + n) % n;
    };
    // The large gear at the upper left, the medium one meshed at its lower right, turning the other way.
    sprite(r, big, "tourne", frameOf(big, t * 6.0f), around({c.x - side * 0.14f, c.y - side * 0.08f}, side * 0.8f, side * 0.8f), tint);
    sprite(r, mid, "tourne", frameOf(mid, -t * 7.3f), around({c.x + side * 0.3f, c.y + side * 0.24f}, side * 0.52f, side * 0.52f), tint);
}

void DomeStage::draw(UIContext& ui, ResourceManager& res, const horlogerdome::Layout& l, const raid::DomeState& d, int selected, float t) {
    Art& a = art(res);
    Renderer& r = ui.r();
    const View v{l.stage, l.unit};
    const float k = v.k;
    if (l.stage.w < 2.0f || l.stage.h < 2.0f) return;
    std::vector<WorldLook> looks;
    for (const raid::DomeWorld& w : d.worlds) looks.push_back(lookOf(w));
    const CoreLook core = coreLookOf(d);
    const int coreSel = horlogerdome::coreIndex(d);
    const Vec2 C = v.at(kCentreX, kCentreY);
    const Color white = Color::white();
    r.pushClip(l.stage);

    // ------------------------------------------------------------------ its night, its stars, the worlds' halos
    if (a.sky) r.drawTexture(*a.sky, nullptr, l.stage);
    for (const WorldLook& w : looks) r.drawGlow(v.at(portalAt(w.hour)), 230.0f * k, withA(w.color, 38.0f), BlendMode::Alpha);
    if (a.stars) {
        const float sw = 480.0f * 2.75f * k, sh = 270.0f * 2.75f * k;
        for (float x = 0.0f; x < l.stage.w; x += sw) r.drawTexture(*a.stars, nullptr, {l.stage.x + x, l.stage.y, sw, sh});
        // A second veil, drifting and twinkling.
        const float ox = -std::fmod(t * 3.0f * k, sw);
        const Color tw = withA(white, (0.3f + 0.3f * std::sin(t * 1.7f)) * 255.0f);
        for (float x = ox - sw * 0.5f; x < l.stage.w; x += sw) r.drawTexture(*a.stars, nullptr, {l.stage.x + x, l.stage.y + 11.0f * k, sw, sh}, tw);
    }
    if (a.streaks) {
        const float w = 480.0f * 2.2f * k, h = 270.0f * 2.2f * k, ox = std::fmod(t * 70.0f * k, w);
        for (float x = ox - w; x < l.stage.w; x += w) r.drawTexture(*a.streaks, nullptr, {l.stage.x + x, l.stage.y + 30.0f * k, w, h}, withA(white, 56.0f));
    }
    // The gears of its corners.
    gear(r, a.gearG, 90.0f, v, 66.0f, 66.0f, 2.2f, t * 6.0f, 0.55f);
    gear(r, a.gearP, 42.0f, v, 176.0f, 30.0f, 1.8f, -t * 12.8f, 0.55f);
    gear(r, a.gearM, 74.0f, v, 70.0f, 668.0f, 2.4f, -t * 7.3f, 0.5f);
    gear(r, a.gearG, 90.0f, v, 815.0f, 680.0f, 2.4f, t * 5.5f, 0.5f);
    gear(r, a.gearP, 42.0f, v, 700.0f, 712.0f, 2.0f, -t * 11.8f, 0.55f);
    gear(r, a.gearM, 74.0f, v, 768.0f, 432.0f, 2.0f, -t * 6.7f, 0.45f);

    // ------------------------------------------------------------------ the pendulum and its escapement
    {
        const Vec2 pivot = v.at(843.0f, 22.0f);
        const float L = 300.0f * k, th = 0.12f * std::sin(t * kPi);
        const Vec2 bob{pivot.x + std::sin(th) * L, pivot.y + std::cos(th) * L};
        const Vec2 top{4.0f * k, 0.0f};
        sprite(r, a.pieces, "tige", 0, {pivot.x - 4.0f * k, pivot.y, 8.0f * k, L}, white, BlendMode::Alpha, -th * kDeg, &top);
        r.drawGlow(bob, 46.0f * k, Color{255, 214, 122, 89}, BlendMode::Alpha);
        sprite(r, a.pieces, "boule", 0, around(bob, 48.0f * k, 48.0f * k));
        sprite(r, a.escape, "regle", a.escape.frameAt("regle", t), {v.at(798.0f, 8.0f).x, v.at(798.0f, 8.0f).y, 90.0f * k, 78.0f * k});
    }

    // ------------------------------------------------------------------ the dial, its rays, each world's arc on its rim
    if (a.dial) r.drawTexture(*a.dial, nullptr, around(C, 624.0f * k, 624.0f * k));
    if (a.rays) r.drawTexture(*a.rays, nullptr, around(C, 560.0f * k, 560.0f * k), Color{255, 210, 122, 18}, BlendMode::Alpha, false, false, t * 0.03f * kDeg);
    if (a.rim) {
        const Rect rim{C.x - 126.0f / kRimPx * k, C.y - 586.0f / kRimPx * k, 252.0f / kRimPx * k, 32.0f / kRimPx * k};
        const Vec2 piv{126.0f / kRimPx * k, 586.0f / kRimPx * k};
        for (const WorldLook& w : looks) {
            const float deg = static_cast<float>(w.hour) * 30.0f;
            sprite(r, a.rim, "piste", 0, rim, white, BlendMode::Alpha, deg, &piv);
            if (w.repair > 0.0f) {
                const int f = std::clamp(static_cast<int>(std::lround(w.repair * 24.0f)) - 1, 0, 23);
                sprite(r, a.rim, "jauge", f, rim, w.color, BlendMode::Alpha, deg, &piv);
            }
        }
    }

    // ------------------------------------------------------------------ the hands: the hour follows the repair, the other ticks
    {
        float sum = 0.0f;
        for (const WorldLook& w : looks) sum += w.repair;
        const float p = looks.empty() ? 0.0f : sum / static_cast<float>(looks.size());
        const float ah = p * kTau - kPi * 0.5f + 0.006f * std::sin(t * kTau);
        const float fr = t - std::floor(t), e = std::min(1.0f, fr * 6.0f);
        const float am = (std::floor(t) + e * e * (3.0f - 2.0f * e)) / 60.0f * kTau - kPi * 0.5f;
        const Rect hand{C.x - 72.0f / kHandPx * k, C.y - 24.0f / kHandPx * k, 400.0f / kHandPx * k, 48.0f / kHandPx * k};
        const Vec2 axis{72.0f / kHandPx * k, 24.0f / kHandPx * k};
        sprite(r, a.hands, "minutes", 0, hand, white, BlendMode::Alpha, am * kDeg, &axis);
        sprite(r, a.hands, "heures", 0, hand, white, BlendMode::Alpha, ah * kDeg, &axis);
        sprite(r, a.pieces, "moyeu", 0, around(C, 32.0f * k, 32.0f * k));
    }
    // The six fell: a light falls from the dome on la Montée.
    if (core.open && core.innomme != raid::InnommeState::Pushed)
        sprite(r, a.pieces, "colonne", 0, {C.x - 44.0f * k, l.stage.y, 88.0f * k, 410.0f * k},
               Color{205, 175, 255, static_cast<uint8_t>((0.3f + 0.12f * std::sin(t * 3.0f)) * 255.0f)}, BlendMode::Additive);

    // ------------------------------------------------------------------ the six portals
    for (size_t i = 0; i < looks.size(); ++i) {
        const WorldLook& w = looks[i];
        const raid::DomeWorld& dw = d.worlds[i];
        const bool sel = selected == static_cast<int>(i);
        const Vec2 p = v.at(portalAt(w.hour));
        const float u = k * (sel ? 1.1f : 1.0f);  // a unit of this portal
        const float pr = kPortalR * u;
        const float kf = static_cast<float>(i);
        r.drawGlow(p, pr * 1.9f, withA(w.color, (sel ? 0.5f : 0.26f) * 255.0f), BlendMode::Alpha);
        const Rect ring = around(p, kRingUnits * u, kRingUnits * u);
        if (w.open) {
            // Its world behind its glass, drifting.
            if (const TexturePtr& tex = a.world(w.dir)) {
                const float h = pr * 2.3f, ww = h * 480.0f / 270.0f, ox = std::sin(t * 0.25f + kf) * (ww - pr * 2.0f) * 0.35f;
                const Rect src{0.0f, 0.0f, static_cast<float>(tex->width()), static_cast<float>(tex->height())};
                inDisc(r, *tex, src, {p.x - ww * 0.5f + ox, p.y - h * 0.5f, ww, h}, p, pr, white);
            }
            for (int s = 0; s < 3; ++s) {
                const float a0 = t * (1.0f + static_cast<float>(s) * 0.4f) + static_cast<float>(s) * 2.0f;
                sprite(r, a.rings, "remous", s, ring, withA(w.color, 90.0f), BlendMode::Additive, a0 * kDeg);
            }
            // Its guardian: asleep (dim, breathing), awake (its light, faster), fallen (grey, still).
            const Sheet& gs = a.guardian(w.bossEnemy);
            if (const AnimationClip* idle = gs ? gs.clip("idle") : nullptr; idle && idle->frameCount() > 0) {
                const bool fall = w.boss == raid::BossState::Fallen, awake = w.boss == raid::BossState::Awake;
                const int f = fall ? 0 : static_cast<int>(std::floor(t * (awake ? 7.0f : 2.0f))) % idle->frameCount();
                if (awake)
                    r.drawGlow({p.x, p.y + pr * 0.4f}, pr * 1.3f, Color{255, 70, 70, static_cast<uint8_t>((0.4f + 0.2f * std::sin(t * 6.0f)) * 255.0f)}, BlendMode::Alpha);
                const float dside = pr * 1.6f, by = p.y + pr * 0.95f + (awake ? 0.0f : std::sin(t * 1.5f) * 0.8f * k);
                const Color tint = awake ? white : fall ? Color{112, 112, 124, 217} : Color{200, 196, 205, 255};
                inDisc(r, *gs.tex, gs.set->frameRect(*idle, f), {p.x - dside * 0.5f, by - dside, dside, dside}, p, pr, tint);
            }
        } else if (const TexturePtr& tex = a.world(w.dir)) {
            // A closed world: its picture dim behind a shut iris.
            const Rect src{0.0f, 0.0f, static_cast<float>(tex->width()), static_cast<float>(tex->height())};
            const float h = pr * 2.3f;
            inDisc(r, *tex, src, around(p, h * 480.0f / 270.0f, h), p, pr, Color{110, 110, 130, 255});
        }
        sprite(r, a.rings, "ombre", 0, ring);
        if (!w.open) sprite(r, a.rings, "volet", 0, ring);
        sprite(r, a.rings, "lunette", 0, ring);
        // Its gauge: the repair from the top, clockwise; a gold halo once repaired, a spark at its head before.
        sprite(r, a.rings, "piste", 0, ring);
        if (w.repair > 0.0f) {
            const int f = std::clamp(static_cast<int>(std::lround(w.repair * 40.0f)) - 1, 0, 39);
            sprite(r, a.gauge, "jauge", f, around(p, kGaugeUnits * u, kGaugeUnits * u), w.color);
        }
        if (w.repair >= 1.0f) {
            sprite(r, a.rings, "halo", 0, ring, Color{255, 214, 122, static_cast<uint8_t>((0.3f + 0.3f * std::sin(t * 3.0f + kf)) * 255.0f)});
        } else if (w.repair > 0.0f) {
            const float a1 = -kPi * 0.5f + kTau * w.repair;
            const Vec2 head{p.x + std::cos(a1) * 63.0f * u, p.y + std::sin(a1) * 63.0f * u};
            r.drawGlow(head, 12.0f * u, withA(w.color, 200.0f), BlendMode::Alpha);
            r.drawGlow(head, 6.0f * u, Color{255, 255, 255, 230}, BlendMode::Additive);
        }
        if (dw.open && w.boss == raid::BossState::Awake) {
            const float grow = (72.0f + 3.0f * std::sin(t * 6.0f)) / 72.0f;
            // Awake: a red ring beating around it (never quite out: the state stays readable at every instant).
            sprite(r, a.rings, "alerte", 0, around(p, kRingUnits * u * grow, kRingUnits * u * grow),
                   Color{255, 90, 90, static_cast<uint8_t>((0.6f + 0.3f * std::sin(t * 6.0f)) * 255.0f)});
        }
        if (sel) sprite(r, a.rings, "selection", 0, ring, Color{255, 210, 122, 255}, BlendMode::Alpha, t * 30.0f / 78.0f * kDeg);
    }

    // ------------------------------------------------------------------ the particles of each world's law
    for (size_t i = 0; i < parts_.size() && i < looks.size(); ++i) {
        const WorldLook& w = looks[i];
        const std::string kind = particleOf(w.dir);
        for (size_t j = 0; j < parts_[i].size(); ++j) {
            const Particle& q = parts_[i][j];
            const float al = std::clamp(std::min({1.0f, q.life * 3.0f, (q.max - q.life) * 2.0f}), 0.0f, 1.0f) * 255.0f;
            const Vec2 s = v.at(q.p);
            if (kind == "leaf") {
                const Color c = q.tint == 0 ? Color{111, 220, 136, 255} : Color{63, 168, 90, 255};
                sprite(r, a.pieces, "feuille", 0, around(s, 12.8f * k, 12.8f * k), withA(c, al), BlendMode::Alpha, q.rot * kDeg);
            } else if (kind == "snow") {
                sprite(r, a.flake, "idle", q.frame, around(s, 12.0f * k, 12.0f * k), withA(white, al));
            } else if (kind == "ember") {
                const Color c{255, static_cast<uint8_t>(140.0f + 60.0f * std::sin(t * 20.0f + static_cast<float>(j))), 60, 255};
                sprite(r, a.pieces, "braise", 0, around(s, 10.7f * k, 10.7f * k), withA(c, al), BlendMode::Additive);
            } else if (kind == "stone") {
                const Color c = q.tint == 0 ? Color{138, 82, 200, 255} : Color{196, 178, 224, 255};
                sprite(r, a.pieces, "pierre", 0, around(s, 10.7f * k, 10.7f * k), withA(c, al), BlendMode::Alpha, q.rot * kDeg);
            } else if (kind == "page") {
                const float jx = q.frozen && q.life > 0.45f ? std::sin(t * 40.0f + static_cast<float>(j)) * 0.7f * k : 0.0f;
                sprite(r, a.page, "idle", q.frame, {s.x - 9.0f * k + jx, s.y - 7.0f * k, 18.0f * k, 15.0f * k}, withA(white, al));
            } else if (kind == "cog") {
                const int f = ((static_cast<int>(std::floor(t * 12.0f * static_cast<float>(q.dir) + 64.0f)) % 16) + 16) % 16;
                sprite(r, a.gearP, "tourne", f, around(s, 18.0f * k, 18.0f * k), withA(white, al));
            } else {
                sprite(r, a.pieces, "point", 0, around(s, 6.0f * k, 6.0f * k), withA(w.color, al), BlendMode::Additive);
            }
        }
    }

    // ------------------------------------------------------------------ la Montée vers l'atelier and l'Innommé
    // (none in a state without worlds: an event's state unknown, the mechanism alone — ui/screens/HorlogerFigure)
    if (!d.worlds.empty()) {
        const bool sel = selected == coreSel;
        const Vec2 base = v.at(410.0f, 410.0f);
        r.drawGlow(base, 150.0f * k, Color{180, 140, 255, static_cast<uint8_t>((core.open ? 0.45f : sel ? 0.3f : 0.18f) * 255.0f)}, BlendMode::Alpha);
        sprite(r, a.crown, "tourne", static_cast<int>(std::floor(t * 4.0f)) % 4,
               {base.x - 272.0f * 0.72f * k * 0.5f, base.y - 172.0f * 0.72f * k * 0.5f + 4.0f * k, 272.0f * 0.72f * k, 172.0f * 0.72f * k});
        struct Step {
            Vec2 at;
            float depth;
            bool on;
        };
        std::vector<Step> steps;
        for (int i = 0; i < kSteps; ++i) {
            const float th = static_cast<float>(i) * 0.62f + t * 0.5f, rad = 50.0f - static_cast<float>(i) * 1.6f;
            steps.push_back({{410.0f + std::cos(th) * rad, 410.0f - 14.0f - static_cast<float>(i) * 9.0f + std::sin(th) * rad * 0.32f}, std::sin(th), i < core.lit});
        }
        const float topU = 410.0f - 14.0f - static_cast<float>(kSteps - 1) * 9.0f;
        sprite(r, a.pieces, "colonne", 0, {base.x - 8.0f * k, v.at(0.0f, 410.0f - 14.0f - kSteps * 9.0f).y, 16.0f * k, (kSteps * 9.0f + 10.0f) * k},
               Color{225, 205, 255, static_cast<uint8_t>((core.open ? 0.6f : 0.22f) * 255.0f)}, BlendMode::Additive);
        std::stable_sort(steps.begin(), steps.end(), [](const Step& x, const Step& y) { return x.depth < y.depth; });
        for (const Step& s : steps) {
            const Vec2 sp = v.at(s.at);
            const float al = s.depth < 0.0f ? 0.6f * 255.0f : 255.0f;
            if (s.on) r.drawGlow(sp, 18.0f * k, Color{255, 214, 140, static_cast<uint8_t>(al * 0.5f)}, BlendMode::Additive);
            sprite(r, a.pieces, s.on ? "marche_on" : "marche_off", 0, around({sp.x - 2.0f * k, sp.y + 3.0f * k}, 32.0f * k, 32.0f * k), withA(white, al));
        }
        const Vec2 top = v.at(410.0f, topU);
        const Sheet& inn = a.guardian("innomme");
        const AnimationClip* idle = inn ? inn.clip("idle") : nullptr;
        if (core.innomme == raid::InnommeState::Pushed) {
            // Pushed back behind the watch: its rift closed, a calm light where it stood.
            r.drawGlow({top.x, top.y - 30.0f * k}, 44.0f * k, Color{255, 214, 122, 90}, BlendMode::Alpha);
        } else if (core.open) {
            sprite(r, a.rift, "faille", static_cast<int>(std::floor(t * 8.0f)) % 48, around({top.x, top.y - 44.0f * k}, 96.0f / kRiftPx * k, 64.0f / kRiftPx * k));
            if (idle && idle->frameCount() > 0) {
                const Rect src = inn.set->frameRect(*idle, static_cast<int>(std::floor(t * 6.0f)) % idle->frameCount());
                r.drawTexture(*inn.tex, &src, {top.x - 44.0f * k, top.y + 2.0f * k - 88.0f * k, 88.0f * k, 88.0f * k});
            }
        } else {
            // Sealed: l'Innommé in the dark behind the seal of the six, each sixth lit by its guardian's fall.
            r.drawGlow({top.x, top.y - 40.0f * k}, 44.0f * k, Color{140, 90, 230, 89}, BlendMode::Alpha);
            if (idle && idle->frameCount() > 0) {
                const Rect src = inn.set->frameRect(*idle, static_cast<int>(std::floor(t * 1.5f)) % idle->frameCount());
                r.drawTexture(*inn.tex, &src, {top.x - 40.0f * k, top.y - 2.0f * k - 80.0f * k, 80.0f * k, 80.0f * k}, Color{92, 88, 108, 217});
            }
            const Vec2 sc{top.x, top.y - 22.0f * k};
            for (size_t i = 0; i < looks.size() && i < 6; ++i) {
                const Color c = d.worlds[i].boss == raid::BossState::Fallen ? looks[i].color : Color{90, 100, 130, 178};
                sprite(r, a.pieces, "sceau_seg", 0, around(sc, 48.0f * k, 48.0f * k), c, BlendMode::Alpha, (static_cast<float>(i) * kTau / 6.0f + t * 0.3f) * kDeg);
            }
            sprite(r, a.pieces, "sceau_coeur", 0, around(sc, 48.0f * k, 48.0f * k), white, BlendMode::Alpha, t * 0.3f * kDeg);
        }
    }

    // ------------------------------------------------------------------ the labels
    {
        auto plate = [&](const Rect& box, const std::string& title, const std::string& sub, Color color, bool sel) {
            if (box.w <= 0.0f) return;
            card(r, res, box, 8.0f * k, sel ? raidui::kGold : withA(color, 204.0f), sel);
            dot(r, res, {box.x + 13.0f * k, box.y + 13.0f * k}, 8.0f * k, color);
            const float tx = box.x + 23.0f * k, room = box.right() - 6.0f * k - tx;
            raidui::fit(ui, title, {tx, box.y + 13.0f * k}, l.plateTitle, room, Color{243, 245, 251, 255}, FontFace::Bold);
            raidui::fit(ui, sub, {tx, box.y + 28.0f * k}, l.plateSub, room, Color{192, 200, 220, 255});
        };
        for (size_t i = 0; i < looks.size() && i < l.labels.size(); ++i) {
            const raid::DomeWorld& dw = d.worlds[i];
            plate(l.labels[i], dw.world ? dw.world->name : std::string("?"), worldSub(dw), looks[i].color, selected == static_cast<int>(i));
        }
        if (const raid::Horloger* h = raid::Horloger::builtin())
            plate(l.coreLabel, h->finalName, coreSub(d), kViolet, selected == coreSel);
    }

    // ------------------------------------------------------------------ the dust of the dome, its shadow
    for (const Mote& m : dust_) {
        const Vec2 s = v.at(m.p.x + std::sin(t * 0.5f + m.phase) * 6.0f, m.p.y);
        sprite(r, a.pieces, "point", 0, around(s, 4.0f * k, 4.0f * k), Color{255, 214, 140, static_cast<uint8_t>((0.22f + 0.18f * std::sin(t * 2.0f + m.phase)) * 255.0f)},
               BlendMode::Additive);
    }
    if (a.vignette) r.drawTexture(*a.vignette, nullptr, around(C, 1050.0f * k, 1050.0f * k));
    r.popClip();
    // Its window: a thin rim, its corners rounded.
    Rect frame;
    if (a.pieces && a.pieces.frame("cadre", 0, frame)) r.drawNineSlice(*a.pieces.tex, frame, 16.0f, l.stage, k);
}

// ---------------------------------------------------------------------------------------------- the panel's pieces

void DomeStage::card(Renderer& r, ResourceManager& res, const Rect& box, float radius, Color rim, bool strong) {
    const Sheet& s = art(res).pieces;
    Rect src;
    if (!s || box.w <= 0.0f || box.h <= 0.0f) return;
    const float bs = std::min({radius, box.w * 0.5f, box.h * 0.5f}) / 16.0f;
    if (s.frame("fond", 0, src)) r.drawNineSlice(*s.tex, src, 16.0f, box, bs);
    if (rim.a > 0 && s.frame(strong ? "bord_fort" : "bord", 0, src)) r.drawNineSlice(*s.tex, src, 16.0f, box, bs, rim);
}

void DomeStage::dot(Renderer& r, ResourceManager& res, Vec2 c, float size, Color color) { sprite(r, art(res).pieces, "pastille", 0, around(c, size, size), color); }

// ---------------------------------------------------------------------------------------------- tests

const std::vector<std::pair<std::string, std::vector<std::string>>>& clipsUsed() {
    static const std::vector<std::pair<std::string, std::vector<std::string>>> u = {
        {"horloger_dome_pieces", {"moyeu", "boule", "pastille", "point", "feuille", "braise", "pierre", "marche_on", "marche_off", "sceau_seg", "sceau_coeur",
                                  "colonne", "tige", "fond", "bord", "bord_fort", "cadre"}},
        {"horloger_dome_anneaux", {"lunette", "ombre", "remous", "piste", "halo", "alerte", "selection", "volet"}},
        {"horloger_dome_jauge", {"jauge"}},
        {"horloger_dome_jante", {"piste", "jauge"}},
        {"horloger_dome_aiguilles", {"heures", "minutes"}},
        {"horloger_dome_faille", {"faille"}},
        {"stories/horloger_engrenage_grand", {"tourne"}},
        {"stories/horloger_engrenage_moyen", {"tourne"}},
        {"stories/horloger_engrenage_petit", {"tourne"}},
        {"stories/horloger_echappement", {"regle"}},
        {"stories/horloger_couronne", {"tourne"}},
        {"stories/horloger_flocon", {"idle"}},
        {"stories/horloger_page", {"idle"}},
        {"innomme", {"idle"}},
    };
    return u;
}

const std::vector<std::string>& texturesUsed() {
    static const std::vector<std::string> t = {"ui/raids/dome/cadran.png", "ui/raids/dome/rayons.png", "ui/raids/dome/vignette.png",
                                               "ui/raids/dome/ciel.png",   "stories/horloger/etoiles.png", "stories/horloger/filantes.png"};
    return t;
}

}  // namespace cosmic::domeart
