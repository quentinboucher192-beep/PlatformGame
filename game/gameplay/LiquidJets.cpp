// Simulation 47: the geysers and the waves of a pool (LiquidJets.h).

#include "game/gameplay/LiquidJets.h"

#include <algorithm>
#include <cmath>

#include "engine/core/DetMath.h"
#include "game/levels/LevelData.h"

namespace cosmic {

namespace {
constexpr float kTau = 6.28318530717958647692f;

float finite(float v, float def) { return std::isfinite(v) ? v : def; }

/// The fractional part of v (in [0, 1)).
float frac(float v) { return v - std::floor(v); }

/// 0..1 eased in and out (3k² - 2k³).
float smooth(float k) {
    k = std::clamp(k, 0.0f, 1.0f);
    return k * k * (3.0f - 2.0f * k);
}
}  // namespace

// ------------------------------------------------------------------------------------------------- the waves

SwellMotion swellMotion(std::string_view name) {
    if (name == "left") return SwellMotion::Left;
    if (name == "standing") return SwellMotion::Standing;
    return SwellMotion::Right;
}

float LiquidSwell::lift(float x, float t) const {
    if (!on()) return 0.0f;
    const float u = x / length;
    if (motion == SwellMotion::Standing) return amp * dmath::cos(kTau * frac(u)) * dmath::sin(kTau * frac(freq * t));
    const float run = motion == SwellMotion::Right ? frac(u - frac(freq * t)) : frac(u + frac(freq * t));
    return amp * dmath::sin(kTau * run);
}

float LiquidSwell::highest(float x0, float x1, float t) const {
    if (!on()) return 0.0f;
    if (x1 < x0) std::swap(x0, x1);
    const float ends = std::max(lift(x0, t), lift(x1, t));
    if (x1 - x0 >= length) {  // a whole wave inside: its crest
        if (motion != SwellMotion::Standing) return amp;
        return std::abs(amp * dmath::sin(kTau * frac(freq * t)));
    }
    // The crest nearest after x0: where the wave's phase is a quarter (running) or where cos is ±1 (standing).
    float crest;
    if (motion == SwellMotion::Standing) {
        const float s = dmath::sin(kTau * frac(freq * t));
        const float off = s >= 0.0f ? 0.0f : 0.5f;  // cos = 1 at whole lengths, -1 at half ones
        crest = (std::ceil(x0 / length - off) + off) * length;
    } else {
        const float shift = motion == SwellMotion::Right ? frac(freq * t) : -frac(freq * t);
        crest = (std::ceil(x0 / length - shift - 0.25f) + shift + 0.25f) * length;
    }
    if (crest <= x1) return std::max(ends, lift(crest, t));
    return ends;
}

LiquidSwell liquidSwellOf(const LevelObject& o) {
    LiquidSwell s;
    if (o.type != "liquid" || o.propStr("forme", "bassin") != "bassin") return s;
    const float tiles = std::clamp(finite(o.prop<float>("swell", 0.0f), 0.0f), 0.0f, 8.0f);
    s.amp = std::min(tiles * kLiquidTile, std::max(0.0f, o.rect.h - 8.0f));
    s.length = std::clamp(finite(o.prop<float>("swellLength", 12.0f), 12.0f), 2.0f, 200.0f) * kLiquidTile;
    s.freq = std::clamp(finite(o.prop<float>("swellFrequency", 0.5f), 0.5f), 0.05f, 4.0f);
    s.motion = swellMotion(o.propStr("swellMotion", "right"));
    return s;
}

// ------------------------------------------------------------------------------------------------ the geysers

GeyserSpec geyserSpecOf(const LevelObject& o) {
    GeyserSpec g;
    g.width = std::clamp(finite(o.prop<float>("columnWidth", 2.0f), 2.0f), 1.0f, 16.0f) * kLiquidTile;
    g.height = std::clamp(finite(o.prop<float>("columnHeight", 8.0f), 8.0f), 1.0f, 60.0f) * kLiquidTile;
    g.period = std::clamp(finite(o.prop<float>("period", 4.0f), 4.0f), 0.5f, 60.0f);
    g.jet = std::clamp(finite(o.prop<float>("jetTime", 1.8f), 1.8f), 0.2f, 60.0f);
    g.warn = std::clamp(finite(o.prop<float>("warnTime", 0.8f), 0.8f), 0.0f, 10.0f);
    g.phase = std::clamp(finite(o.prop<float>("phase", 0.0f), 0.0f), 0.0f, 60.0f);
    return g;
}

float geyserRiseTime(const GeyserSpec& g) { return std::min(0.3f, g.jet * 0.25f); }
float geyserFallTime(const GeyserSpec& g) { return std::min(0.45f, g.jet * 0.3f); }

GeyserState geyserAt(const GeyserSpec& g, float clock) {
    GeyserState s;
    const float rise = geyserRiseTime(g), fall = geyserFallTime(g);
    if (g.jet >= g.period) {  // never back in: it rises once (after its warning) and stands
        const float t = clock + g.phase;
        if (t < g.warn) {
            s.warn = g.warn > 0.0f ? t / g.warn : 1.0f;
            return s;
        }
        s.jetting = true;
        s.height = g.height * smooth((t - g.warn) / std::max(rise, 1e-3f));
        return s;
    }
    const float warn = std::min(g.warn, g.period - g.jet);  // the warning fits between two jets
    // The cycle: the warning, then the jet (up, standing, down), then the rest; `phase` moves it on.
    const float c = std::fmod(clock + g.phase, g.period);
    if (c < warn) {
        s.warn = c / warn;
        return s;
    }
    const float j = c - warn;
    if (j >= g.jet) return s;
    s.jetting = true;
    if (j < rise)
        s.height = g.height * smooth(j / rise);
    else if (j > g.jet - fall)
        s.height = g.height * (1.0f - smooth((j - (g.jet - fall)) / fall));
    else
        s.height = g.height;
    return s;
}

Vec2 geyserMouth(const LevelObject& o) { return {o.rect.x + o.rect.w * 0.5f, o.rect.bottom()}; }

Rect geyserColumn(Vec2 mouth, float width, float height) { return {mouth.x - width * 0.5f, mouth.y - height, width, height}; }

}  // namespace cosmic
