// Lot E (2.236): the shapes of the objects « liquid » (LiquidShape.h).

#include "game/gameplay/LiquidShape.h"

#include <algorithm>
#include <cmath>

namespace cosmic {

LiquidForm liquidForm(std::string_view name) {
    if (name == "bulle") return LiquidForm::Bulle;
    if (name == "ovale") return LiquidForm::Ovale;
    if (name == "capsule") return LiquidForm::Capsule;
    if (name == "coussin") return LiquidForm::Coussin;
    return LiquidForm::Bassin;
}

LiquidShape liquidShape(const Rect& box, LiquidForm form, float inset) {
    LiquidShape s;
    s.bounds = box;
    const float m = std::min(box.w, box.h);
    switch (form) {
        case LiquidForm::Bassin: break;
        case LiquidForm::Bulle:
            s.bounds = {box.x + (box.w - m) * 0.5f, box.y + (box.h - m) * 0.5f, m, m};
            s.rx = s.ry = m * 0.5f;
            break;
        case LiquidForm::Ovale:
            s.rx = box.w * 0.5f;
            s.ry = box.h * 0.5f;
            break;
        case LiquidForm::Capsule: s.rx = s.ry = m * 0.5f; break;
        case LiquidForm::Coussin: s.rx = s.ry = m * 0.25f; break;
    }
    if (inset > 0.0f) {
        const float i = std::min(inset, std::min(s.bounds.w, s.bounds.h) * 0.25f);
        s.bounds = {s.bounds.x + i, s.bounds.y + i, s.bounds.w - 2.0f * i, s.bounds.h - 2.0f * i};
        if (s.round()) {
            s.rx = std::max(0.5f, s.rx - i);
            s.ry = std::max(0.5f, s.ry - i);
        }
    }
    return s;
}

bool shapeIntersects(const LiquidShape& s, const Rect& r) {
    if (!s.bounds.intersects(r)) return false;
    if (!s.round()) return true;
    // Scaled so its corners are circles of radius rx: `r` touches it when its distance to the corners' centres'
    // rectangle is under rx (exact for every rectangle).
    const Rect c = s.core();
    const float gx = std::max(0.0f, std::max(c.x - r.right(), r.x - c.right()));
    const float gy = std::max(0.0f, std::max(c.y - r.bottom(), r.y - c.bottom())) * (s.rx / s.ry);
    return gx * gx + gy * gy < s.rx * s.rx;
}

bool shapeContains(const LiquidShape& s, Vec2 p) {
    if (p.x < s.bounds.x || p.x > s.bounds.right() || p.y < s.bounds.y || p.y > s.bounds.bottom()) return false;
    if (!s.round()) return true;
    const Rect c = s.core();
    const float dx = std::max(0.0f, std::max(c.x - p.x, p.x - c.right())) / s.rx;
    const float dy = std::max(0.0f, std::max(c.y - p.y, p.y - c.bottom())) / s.ry;
    return dx * dx + dy * dy <= 1.0f;
}

namespace {
/// How far up (or down) from its corners' centres its outline is at x.
float halfHeightAt(const LiquidShape& s, float x) {
    if (!s.round()) return 0.0f;
    const Rect c = s.core();
    const float dx = std::max(0.0f, std::max(c.x - x, x - c.right())) / s.rx;
    if (dx >= 1.0f) return 0.0f;
    return s.ry * std::sqrt(1.0f - dx * dx);
}
}  // namespace

float shapeTopAt(const LiquidShape& s, float x) { return s.round() ? s.core().y - halfHeightAt(s, x) : s.bounds.y; }

float shapeBottomAt(const LiquidShape& s, float x) { return s.round() ? s.core().bottom() + halfHeightAt(s, x) : s.bounds.bottom(); }

std::vector<Vec2> shapeOutline(const LiquidShape& s, float step) {
    std::vector<Vec2> out;
    const Rect b = s.bounds;
    step = std::max(1.0f, step);
    auto edge = [&](Vec2 a, Vec2 z) {
        const float len = std::sqrt((z.x - a.x) * (z.x - a.x) + (z.y - a.y) * (z.y - a.y));
        const int n = std::max(1, static_cast<int>(std::ceil(len / step)));
        for (int i = 0; i < n; ++i) out.push_back({a.x + (z.x - a.x) * i / n, a.y + (z.y - a.y) * i / n});
    };
    if (!s.round()) {
        edge({b.x, b.y}, {b.right(), b.y});
        edge({b.right(), b.y}, {b.right(), b.bottom()});
        edge({b.right(), b.bottom()}, {b.x, b.bottom()});
        edge({b.x, b.bottom()}, {b.x, b.y});
        return out;
    }
    const Rect c = s.core();
    constexpr float kQuarter = 1.57079633f;
    const float arc = kQuarter * 0.5f * (s.rx + s.ry);
    const int n = std::max(8, static_cast<int>(std::ceil(arc / step)));
    auto corner = [&](Vec2 o, float from) {
        for (int i = 0; i < n; ++i) {
            const float a = from + kQuarter * i / n;
            out.push_back({o.x + std::cos(a) * s.rx, o.y + std::sin(a) * s.ry});
        }
    };
    if (c.w > 0.01f) edge({c.x, b.y}, {c.right(), b.y});
    corner({c.right(), c.y}, -kQuarter);
    if (c.h > 0.01f) edge({b.right(), c.y}, {b.right(), c.bottom()});
    corner({c.right(), c.bottom()}, 0.0f);
    if (c.w > 0.01f) edge({c.right(), b.bottom()}, {c.x, b.bottom()});
    corner({c.x, c.bottom()}, kQuarter);
    if (c.h > 0.01f) edge({b.x, c.bottom()}, {b.x, c.y});
    corner({c.x, c.y}, 2.0f * kQuarter);
    return out;
}

}  // namespace cosmic
