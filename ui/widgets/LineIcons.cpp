#include "ui/widgets/LineIcons.h"

#include <algorithm>
#include <cmath>

#include "engine/rendering/Renderer.h"
#include "ui/widgets/UIContext.h"

namespace cosmic::lineicon {

namespace {

constexpr float kPi = 3.14159265f;

/// The drawing of one icon: points given in a 0..1 square mapped to the box.
struct Pen {
    Renderer& r;
    Rect b;     // the square
    Color c;
    float t;    // the stroke
    Vec2 p(float x, float y) const { return {b.x + x * b.w, b.y + y * b.h}; }
    float len(float v) const { return v * b.w; }
    void line(float x0, float y0, float x1, float y1) const { r.drawLine(p(x0, y0), p(x1, y1), c, t); }
    void poly(const std::vector<Vec2>& pts, bool closed) const {
        for (size_t i = 0; i + 1 < pts.size(); ++i) r.drawLine(p(pts[i].x, pts[i].y), p(pts[i + 1].x, pts[i + 1].y), c, t);
        if (closed && pts.size() > 2) r.drawLine(p(pts.back().x, pts.back().y), p(pts.front().x, pts.front().y), c, t);
        // Round joints: no gap at the corners of thick strokes.
        for (const Vec2& q : pts) r.fillCircle(p(q.x, q.y), t * 0.5f, c);
    }
    void ring(float x, float y, float rad) const { r.drawRing(p(x, y), len(rad), t, c); }
    void dot(float x, float y, float rad) const { r.fillCircle(p(x, y), len(rad), c); }
    void box(float x, float y, float w, float h, float rad) const {
        r.drawRoundedRect({b.x + x * b.w, b.y + y * b.h, w * b.w, h * b.h}, len(rad), c, t);
    }
    void fill(float x, float y, float w, float h, float rad) const {
        r.fillRoundedRect({b.x + x * b.w, b.y + y * b.h, w * b.w, h * b.h}, len(rad), c);
    }
    void arc(float x, float y, float rad, float a0, float a1) const { r.drawArc(p(x, y), len(rad), t, a0, a1, c); }
    /// An ellipse's outline (no primitive for it): a closed polyline.
    void ellipse(float x, float y, float rx, float ry, float a0 = 0.0f, float a1 = 2.0f * kPi) const {
        const int n = 28;
        Vec2 prev = p(x + rx * std::cos(a0), y + ry * std::sin(a0));
        for (int i = 1; i <= n; ++i) {
            const float a = a0 + (a1 - a0) * static_cast<float>(i) / n;
            const Vec2 q = p(x + rx * std::cos(a), y + ry * std::sin(a));
            r.drawLine(prev, q, c, t);
            prev = q;
        }
    }
};

}  // namespace

const std::vector<std::string>& ids() {
    static const std::vector<std::string> v = {"dashboard", "players", "clans",   "gifts",   "campaign", "enemies",      "creations",
                                               "assets",    "films",   "calendar", "raids",   "log",      "backups",      "reports",
                                               "tas",       "shield",  "search",  "chevron_left", "chevron_right", "close", "site"};
    return v;
}

bool known(const std::string& id) {
    const auto& v = ids();
    return std::find(v.begin(), v.end(), id) != v.end();
}

void draw(UIContext& ui, const std::string& id, const Rect& box, Color c) {
    const float side = std::min(box.w, box.h);
    if (side <= 1.0f) return;
    const Rect sq{box.center().x - side * 0.5f, box.center().y - side * 0.5f, side, side};
    const Pen pen{ui.r(), sq, c, std::max(1.2f, side * 0.085f)};
    if (id == "dashboard") {
        pen.box(0.10f, 0.10f, 0.34f, 0.34f, 0.06f);
        pen.fill(0.56f, 0.10f, 0.34f, 0.34f, 0.06f);
        pen.box(0.10f, 0.56f, 0.34f, 0.34f, 0.06f);
        pen.box(0.56f, 0.56f, 0.34f, 0.34f, 0.06f);
    } else if (id == "players") {
        pen.ring(0.50f, 0.32f, 0.17f);
        pen.arc(0.50f, 0.98f, 0.36f, kPi * 1.08f, kPi * 1.92f);
        pen.line(0.16f, 0.86f, 0.84f, 0.86f);
    } else if (id == "clans") {
        pen.line(0.22f, 0.08f, 0.22f, 0.94f);
        pen.poly({{0.22f, 0.12f}, {0.84f, 0.12f}, {0.70f, 0.31f}, {0.84f, 0.50f}, {0.22f, 0.50f}}, false);
    } else if (id == "gifts") {
        pen.box(0.14f, 0.42f, 0.72f, 0.48f, 0.04f);
        pen.box(0.08f, 0.28f, 0.84f, 0.16f, 0.03f);
        pen.line(0.50f, 0.28f, 0.50f, 0.90f);
        pen.ellipse(0.38f, 0.19f, 0.11f, 0.08f);
        pen.ellipse(0.62f, 0.19f, 0.11f, 0.08f);
    } else if (id == "campaign") {
        pen.ring(0.50f, 0.50f, 0.24f);
        pen.ellipse(0.50f, 0.50f, 0.44f, 0.14f, kPi * 0.05f, kPi * 0.95f);  // the ring, in front
        pen.line(0.08f, 0.47f, 0.24f, 0.44f);
        pen.line(0.92f, 0.47f, 0.76f, 0.44f);
    } else if (id == "enemies") {
        pen.ring(0.50f, 0.56f, 0.30f);
        pen.poly({{0.27f, 0.36f}, {0.16f, 0.10f}, {0.40f, 0.28f}}, false);
        pen.poly({{0.73f, 0.36f}, {0.84f, 0.10f}, {0.60f, 0.28f}}, false);
        pen.dot(0.39f, 0.54f, 0.06f);
        pen.dot(0.61f, 0.54f, 0.06f);
        pen.line(0.40f, 0.71f, 0.60f, 0.71f);
    } else if (id == "creations") {
        // A painter's palette: its outline with a notch, three paint spots.
        pen.arc(0.50f, 0.52f, 0.38f, kPi * 0.22f, kPi * 1.92f);
        pen.poly({{0.87f, 0.43f}, {0.68f, 0.53f}, {0.79f, 0.76f}}, false);
        pen.dot(0.34f, 0.38f, 0.07f);
        pen.dot(0.52f, 0.30f, 0.07f);
        pen.dot(0.34f, 0.62f, 0.07f);
    } else if (id == "assets") {
        pen.poly({{0.08f, 0.24f}, {0.38f, 0.24f}, {0.46f, 0.34f}, {0.92f, 0.34f}, {0.92f, 0.84f}, {0.08f, 0.84f}}, true);
        pen.line(0.08f, 0.44f, 0.92f, 0.44f);
    } else if (id == "site") {
        // A browser's window, an arrow leaving it (the management site opened outside the game).
        pen.box(0.08f, 0.16f, 0.84f, 0.68f, 0.08f);
        pen.line(0.08f, 0.34f, 0.92f, 0.34f);
        pen.dot(0.19f, 0.25f, 0.035f);
        pen.dot(0.29f, 0.25f, 0.035f);
        pen.line(0.38f, 0.72f, 0.64f, 0.46f);
        pen.poly({{0.46f, 0.46f}, {0.64f, 0.46f}, {0.64f, 0.64f}}, false);
    } else if (id == "films") {
        pen.box(0.08f, 0.20f, 0.84f, 0.60f, 0.08f);
        ui.r().fillTriangle(pen.p(0.42f, 0.36f), pen.p(0.42f, 0.64f), pen.p(0.66f, 0.50f), c);
        for (float x : {0.18f, 0.82f})
            for (float y : {0.31f, 0.50f, 0.69f}) pen.dot(x, y, 0.035f);
    } else if (id == "calendar") {
        pen.box(0.10f, 0.18f, 0.80f, 0.72f, 0.06f);
        pen.line(0.10f, 0.38f, 0.90f, 0.38f);
        pen.line(0.32f, 0.08f, 0.32f, 0.26f);
        pen.line(0.68f, 0.08f, 0.68f, 0.26f);
        for (float x : {0.30f, 0.50f, 0.70f})
            for (float y : {0.55f, 0.74f}) pen.dot(x, y, 0.045f);
    } else if (id == "raids") {
        // Two crossed swords.
        pen.line(0.16f, 0.16f, 0.78f, 0.78f);
        pen.line(0.84f, 0.16f, 0.22f, 0.78f);
        pen.line(0.58f, 0.80f, 0.80f, 0.58f);
        pen.line(0.42f, 0.80f, 0.20f, 0.58f);
        pen.dot(0.86f, 0.86f, 0.05f);
        pen.dot(0.14f, 0.86f, 0.05f);
    } else if (id == "log") {
        pen.box(0.16f, 0.08f, 0.68f, 0.84f, 0.06f);
        pen.line(0.30f, 0.30f, 0.70f, 0.30f);
        pen.line(0.30f, 0.50f, 0.70f, 0.50f);
        pen.line(0.30f, 0.70f, 0.56f, 0.70f);
    } else if (id == "backups") {
        // A stack of disks (a database).
        pen.ellipse(0.50f, 0.22f, 0.34f, 0.10f);
        pen.ellipse(0.50f, 0.50f, 0.34f, 0.10f, 0.0f, kPi);
        pen.ellipse(0.50f, 0.78f, 0.34f, 0.10f, 0.0f, kPi);
        pen.line(0.16f, 0.22f, 0.16f, 0.78f);
        pen.line(0.84f, 0.22f, 0.84f, 0.78f);
    } else if (id == "reports") {
        pen.line(0.10f, 0.88f, 0.90f, 0.88f);
        pen.fill(0.18f, 0.52f, 0.14f, 0.30f, 0.02f);
        pen.fill(0.43f, 0.26f, 0.14f, 0.56f, 0.02f);
        pen.fill(0.68f, 0.40f, 0.14f, 0.42f, 0.02f);
    } else if (id == "tas") {
        // A chip: its square, its pins, its core.
        pen.box(0.24f, 0.24f, 0.52f, 0.52f, 0.06f);
        pen.fill(0.38f, 0.38f, 0.24f, 0.24f, 0.03f);
        for (float k : {0.36f, 0.50f, 0.64f}) {
            pen.line(k, 0.08f, k, 0.22f);
            pen.line(k, 0.78f, k, 0.92f);
            pen.line(0.08f, k, 0.22f, k);
            pen.line(0.78f, k, 0.92f, k);
        }
    } else if (id == "shield") {
        pen.poly({{0.50f, 0.08f}, {0.86f, 0.22f}, {0.80f, 0.62f}, {0.50f, 0.92f}, {0.20f, 0.62f}, {0.14f, 0.22f}}, true);
        pen.poly({{0.34f, 0.50f}, {0.46f, 0.62f}, {0.68f, 0.38f}}, false);
    } else if (id == "search") {
        pen.ring(0.42f, 0.42f, 0.26f);
        pen.line(0.62f, 0.62f, 0.88f, 0.88f);
    } else if (id == "chevron_left") {
        pen.poly({{0.62f, 0.20f}, {0.32f, 0.50f}, {0.62f, 0.80f}}, false);
    } else if (id == "chevron_right") {
        pen.poly({{0.38f, 0.20f}, {0.68f, 0.50f}, {0.38f, 0.80f}}, false);
    } else if (id == "close") {
        pen.line(0.24f, 0.24f, 0.76f, 0.76f);
        pen.line(0.76f, 0.24f, 0.24f, 0.76f);
    }
}

}  // namespace cosmic::lineicon
