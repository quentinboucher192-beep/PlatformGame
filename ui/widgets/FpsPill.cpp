#include "ui/widgets/FpsPill.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/I18n.h"
#include "engine/core/Perf.h"
#include "engine/rendering/Renderer.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {

constexpr float kFont = 16.0f;

Rect g_lastRect;
std::vector<std::string> g_lastTexts;
uint64_t g_draws = 0;

/// Never below 11.5 pixels on screen (the font loses its spaces under that).
float fontOf(const UIContext& ui) { return std::max(kFont, 11.5f / ui.s(1.0f)); }

/// "6,9 ms" (a decimal comma: translated as a model « {0} ms »).
std::string msText(float ms) {
    char b[32];
    ms = std::clamp(ms, 0.0f, 9999.0f);  // never wider than size() measured
    std::snprintf(b, sizeof b, ms < 10.0f ? "%.1f ms" : "%.0f ms", static_cast<double>(ms));
    std::string s = b;
    for (char& c : s)
        if (c == '.') c = ',';
    return s;
}

std::string intText(float v) {
    char b[16];
    std::snprintf(b, sizeof b, "%d", static_cast<int>(std::lround(std::clamp(v, 0.0f, 9999.0f))));
    return b;
}

Color health(const UIContext& ui, float fps) {
    if (fps >= 55.0f) return ui.theme().success;
    if (fps >= 28.0f) return ui.theme().warm;
    return ui.theme().danger;
}

}  // namespace

const Rect& FpsPill::lastDrawnRect() { return g_lastRect; }
const std::vector<std::string>& FpsPill::lastDrawnTexts() { return g_lastTexts; }
uint64_t FpsPill::drawCount() { return g_draws; }

Vec2 FpsPill::size(UIContext& ui) {
    const float fs = fontOf(ui);
    float w = 0.0f;
    {
        i18n::Verbatim raw;
        w += ui.text().measure("8888", FontFace::Bold, ui.s(fs)).x * 2.0f;  // the figures, at their widest
    }
    w += ui.text().measure("FPS", FontFace::Body, ui.s(fs)).x;
    w += std::max(ui.text().measure(msText(8.8f), FontFace::Body, ui.s(fs)).x, ui.text().measure(msText(8888.0f), FontFace::Body, ui.s(fs)).x);
    w += ui.text().measure("1 % bas", FontFace::Body, ui.s(fs)).x;
    w += ui.s(6) * 2.0f + ui.s(22) * 2.0f;  // the spaces after the figures, the separators
    w += ui.s(16) * 2.0f;                   // the pill's ends
    return {std::ceil(w), std::ceil(ui.s(fs + 14.0f))};
}

Rect FpsPill::place(const Rect& screen, Vec2 sz, float margin, const std::vector<Rect>& taken, const Rect& previous) {
    auto free = [&](const Rect& r) {
        if (!screen.containsRect(r)) return false;
        for (const Rect& t : taken)
            if (t.w > 0.0f && t.h > 0.0f && r.expanded(margin * 0.5f).intersects(t)) return false;
        return true;
    };
    if (previous.w == sz.x && previous.h == sz.y && free(previous)) return previous;
    const float l = screen.x + margin, rgt = screen.right() - margin - sz.x, mid = screen.center().x - sz.x * 0.5f;
    const float top = screen.y + margin, bottom = screen.bottom() - margin - sz.y;
    struct Corner {
        float x, y;
        bool fromBottom;
    };
    const Corner corners[] = {{l, bottom, true}, {rgt, bottom, true}, {rgt, top, false}, {l, top, false}, {mid, bottom, true}, {mid, top, false}};
    for (const Corner& c : corners) {
        Rect r{c.x, c.y, sz.x, sz.y};
        // Moved away from its edge past what takes the corner, never beyond the middle of the screen.
        for (int step = 0; step < 32; ++step) {
            if (free(r)) return r;
            float next = r.y;
            bool any = false;
            for (const Rect& t : taken) {
                if (t.w <= 0.0f || t.h <= 0.0f || !r.expanded(margin * 0.5f).intersects(t)) continue;
                const float y = c.fromBottom ? t.y - margin - sz.y : t.bottom() + margin;
                next = any ? (c.fromBottom ? std::min(next, y) : std::max(next, y)) : y;
                any = true;
            }
            if (!any) break;  // out of the screen
            if (c.fromBottom ? next < screen.center().y : next + sz.y > screen.center().y) break;
            r.y = next;
        }
    }
    return {l, bottom, sz.x, sz.y};  // everything taken: its usual corner
}

void FpsPill::layout(UIContext& ui, bool on, const std::vector<Rect>& taken) {
    if (!on) {
        rect_ = previous_ = {};
        return;
    }
    rect_ = place({0.0f, 0.0f, ui.screenW(), ui.screenH()}, size(ui), ui.s(14), taken, previous_);
    previous_ = rect_;
}

void FpsPill::draw(UIContext& ui) {
    texts_.clear();
    if (rect_.w <= 0.0f) return;
    const perf::FrameHistory::Live& lv = perf::monitor().history().live();
    const float fs = fontOf(ui);
    Renderer& r = ui.r();
    HudArt art(r, ui.app().resources());
    art.panel(rect_, rect_.h * 0.5f, Color{8, 12, 26, 220});
    const Color edge = lv.valid ? health(ui, lv.fps) : ui.theme().textDim;
    art.rim(rect_, rect_.h * 0.5f, edge.withAlpha(150), std::max(1.0f, ui.s(1.5f)));
    const float cy = rect_.center().y;
    float x = rect_.x + ui.s(16);
    auto piece = [&](const std::string& t, FontFace face, Color c, bool raw, float after) {
        std::optional<i18n::Verbatim> v;
        if (raw) v.emplace();
        const Vec2 used = ui.label(t, {x, cy}, fs, c, Align::Left, face, VAlign::Middle);
        texts_.push_back(raw ? t : i18n::tr(t));
        x += used.x + after;
    };
    auto dot = [&] {  // 22 px with the space after the piece before it (size())
        x += ui.s(5);
        art.dot({x, cy}, std::max(1.0f, ui.s(1.6f)), ui.theme().textDim);
        x += ui.s(11);
    };
    if (!lv.valid) {
        piece("FPS", FontFace::Body, ui.theme().textDim, false, 0.0f);
    } else {
        piece(intText(lv.fps), FontFace::Bold, health(ui, lv.fps), true, ui.s(6));
        piece("FPS", FontFace::Body, ui.theme().textDim, false, ui.s(6));
        dot();
        piece(msText(lv.ms), FontFace::Body, ui.theme().text, false, ui.s(6));
        dot();
        piece("1 % bas", FontFace::Body, ui.theme().textDim, false, ui.s(6));
        piece(intText(lv.low1Fps), FontFace::Bold, health(ui, lv.low1Fps), true, 0.0f);
    }
    g_lastRect = rect_;
    g_lastTexts = texts_;
    ++g_draws;
}

}  // namespace cosmic
