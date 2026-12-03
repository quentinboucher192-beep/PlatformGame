#include "ui/screens/PauseLayout.h"

#include <algorithm>

namespace cosmic {

namespace {

/// The sizes of the frame, in reference pixels (1920 x 1080).
struct Sizes {
    float header, footer, resume, plate, choice, gap, tabs, title, clock, bannerH, padTop, padBottom, blockGap, row, contentTop, panelH;
};
// The approved mockup (1280 x 720) times 1.5, and the tightest a short window gets.
constexpr Sizes kRoomy{117, 69, 114, 78, 99, 18, 60, 45, 42, 51, 30, 21, 21, 66, 24, 912};
constexpr Sizes kTight{84, 54, 84, 58, 76, 10, 46, 34, 30, 40, 14, 10, 12, 52, 12, 640};
constexpr float kMargin = 20.0f;     // kept free around the panel (and its banner)
constexpr float kBannerGap = 12.0f;  // between the banner and the panel

float mix(float a, float b, float t) { return a + (b - a) * t; }

}  // namespace

float PauseMenuLayout::actionsHeight(bool restart, bool choice) const {
    // REPRENDRE, then RECOMMENCER, then (twice the gap: QUITTER stands apart) QUITTER.
    return resumeH + (restart ? gap + (choice ? choiceH : plateH) : 0.0f) + 2.0f * gap + plateH;
}

PauseMenuLayout pauseMenuLayout(float screenW, float screenH, float scale, bool banner) {
    PauseMenuLayout L;
    const float u = std::max(scale, 0.01f);
    L.unit = u;
    const float SW = screenW / u, SH = screenH / u;  // the window in reference pixels
    // How short the window is: the comfortable panel (and its banner) down to the tightest.
    const float roomy = kRoomy.panelH + (banner ? kRoomy.bannerH + kBannerGap : 0.0f);
    const float tight = kTight.panelH + (banner ? kTight.bannerH + kBannerGap : 0.0f);
    const float room = SH - 2.0f * kMargin;
    const float k = std::clamp((roomy - room) / std::max(1.0f, roomy - tight), 0.0f, 1.0f);
    L.k = k;
    auto S = [k](float Sizes::*m) { return mix(kRoomy.*m, kTight.*m, k); };
    const float bannerH = banner ? S(&Sizes::bannerH) : 0.0f;
    const float above = banner ? bannerH + kBannerGap : 0.0f;
    // Never taller than the window leaves (below the tightest size, only the tab's content gets shorter).
    const float ph = std::max(1.0f, std::min(S(&Sizes::panelH), room - above));
    // How narrow: the panel, its margins and its left column.
    const float pw = std::max(1.0f, std::min(1560.0f, SW - 2.0f * kMargin));
    const float kw = std::clamp((1560.0f - pw) / (1560.0f - 1100.0f), 0.0f, 1.0f);
    const float pad = mix(39.0f, 24.0f, kw), leftW = mix(450.0f, 380.0f, kw), colGap = mix(36.0f, 24.0f, kw);
    const float top = (SH - ph - above) * 0.5f;
    const float x0 = (SW - pw) * 0.5f;
    auto px = [u](float x, float y, float w, float h) { return Rect{x * u, y * u, w * u, h * u}; };
    if (banner) L.banner = px(x0, top, pw, bannerH);
    const float py = top + above;
    L.panel = px(x0, py, pw, ph);
    const float headerH = S(&Sizes::header), footerH = S(&Sizes::footer);
    L.header = px(x0, py, pw, headerH);
    L.footer = px(x0, py + ph - footerH, pw, footerH);
    const float y0 = py + headerH + S(&Sizes::padTop), y1 = py + ph - footerH - S(&Sizes::padBottom);
    const float bodyH = std::max(0.0f, y1 - y0);
    L.actions = px(x0 + pad, y0, leftW, bodyH);
    const float sx = x0 + pad + leftW + colGap;
    const float sw = std::max(0.0f, x0 + pw - pad - sx);
    L.side = px(sx, y0, sw, bodyH);
    const float tabsH = std::min(S(&Sizes::tabs), bodyH);
    L.tabs = px(sx, y0, sw, tabsH);
    const float cy = y0 + tabsH + S(&Sizes::contentTop);
    L.content = px(sx, std::min(cy, y1), sw, std::max(0.0f, y1 - cy));
    L.pad = pad * u;
    L.resumeH = S(&Sizes::resume) * u;
    L.plateH = S(&Sizes::plate) * u;
    L.choiceH = S(&Sizes::choice) * u;
    L.gap = S(&Sizes::gap) * u;
    L.blockGap = S(&Sizes::blockGap) * u;
    L.rowH = S(&Sizes::row) * u;
    L.titleSize = S(&Sizes::title) * u;
    L.clockSize = S(&Sizes::clock) * u;
    return L;
}

PauseTrackedFit pauseTrackedFit(int followed, bool note, float room, float unit) {
    PauseTrackedFit f;
    const float u = std::max(unit, 0.01f);
    f.headerH = 39.0f * u;
    f.noteH = note ? 27.0f * u : 0.0f;
    f.emptyH = 30.0f * u;
    const int n = std::clamp(followed, 0, 5);
    if (n == 0) {
        f.rowH = 0.0f;
        f.height = f.headerH + f.emptyH;
        return f;
    }
    const float withDesc = 75.0f * u, bare = 51.0f * u, moreH = 27.0f * u;
    f.rows = n;
    if (f.headerH + n * withDesc + f.noteH <= room) {
        f.rowH = withDesc;
    } else {
        // No description under the names; still too many: the rows that fit, the others counted on a line.
        f.description = false;
        f.rowH = bare;
        if (f.headerH + n * bare + f.noteH > room) {
            f.more = true;
            f.rows = std::clamp(static_cast<int>((room - f.headerH - f.noteH - moreH) / bare), 0, n);
        }
    }
    f.height = f.headerH + static_cast<float>(f.rows) * f.rowH + (f.more ? moreH : 0.0f) + f.noteH;
    return f;
}

}  // namespace cosmic
