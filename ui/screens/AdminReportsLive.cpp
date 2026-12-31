// ADMINISTRATION › Rapports › « Courbe en direct » (2.132, docs/PERFORMANCE.md): the frames of this session since
// the launch, read from perf::FrameHistory at each frame (nothing is copied but the columns in view).
//   · the curve: the frames per second (or the time of a frame) of each column, the band between its slowest and
//     its fastest frame behind it, the hitches (amber) and the stalls (red) marked on its top edge;
//   · the overview under it: the whole session, the part shown framed; a click or a drag there moves to that time;
//   · the mouse: the wheel zooms around the pointer, a drag scrolls; the keyboard: ← → move the cursor (the curve
//     scrolls at its ends), + − zoom, Origine (Home) the launch, Fin (End) the last frames; the gamepad: the cross,
//     the triggers or the right stick to zoom, LB / RB the launch / the last frames;
//   · « En direct » follows the last frames (scrolling back stops following; reaching the end again follows).
// Every value of a column is in its tooltip: when, how many frames, their average, the slowest and the fastest, the
// hitches with the action that caused them. Every text is measured: none over another, none out of its box.

#include <algorithm>
#include <cmath>
#include <format>

#include "engine/core/I18n.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/Perf.h"
#include "engine/input/InputManager.h"
#include "game/GameServices.h"
#include "ui/screens/AdminReports.h"
#include "ui/widgets/CosmicFrame.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

using charts::fz;

namespace {

constexpr const char* kIcons = "ui/report_icons.png";
const Color kCurve{90, 220, 255, 255};
const Color kGrid{33, 43, 66, 255};
const Color kAxis{61, 73, 102, 255};

/// "12,3" (French decimal comma, digits grouped by thousands).
std::string num(double v, int decimals = 0) {
    std::string s = std::format("{:.{}f}", v, decimals);
    std::string frac;
    if (const size_t dot = s.find('.'); dot != std::string::npos) {
        frac = "," + s.substr(dot + 1);
        s = s.substr(0, dot);
    }
    std::string grouped;
    for (size_t i = 0; i < s.size(); ++i) {
        if (i > 0 && s[i - 1] != '-' && (s.size() - i) % 3 == 0) grouped += ' ';
        grouped += s[i];
    }
    return grouped + frac;
}

std::string msText(double ms) { return num(ms, ms < 10.0 ? 1 : 0) + " ms"; }
std::string fpsText(double fps) { return num(fps, fps < 10.0 ? 1 : 0) + " images/s"; }

std::string durationText(double s) {
    if (s < 60.0) return num(s, s < 10.0 ? 1 : 0) + " s";
    const int64_t t = static_cast<int64_t>(std::lround(s));
    if (t < 3600) return std::format("{} min {:02} s", t / 60, t % 60);
    return std::format("{} h {:02} min", t / 3600, (t / 60) % 60);
}

/// "12:04", "1:02:04", "12:04,3" (the decimal sign of the language shown): a time since the launch, drawn as it is.
std::string clockText(double s, int decimals) {
    s = std::max(0.0, s);
    const double scale = std::pow(10.0, decimals);
    const int64_t units = static_cast<int64_t>(std::floor(s * scale + 1e-6));
    const int64_t whole = units / static_cast<int64_t>(scale);
    const int64_t h = whole / 3600, m = (whole / 60) % 60, sec = whole % 60;
    std::string out = h > 0 ? std::format("{}:{:02}:{:02}", h, m, sec) : std::format("{}:{:02}", m, sec);
    if (decimals > 0) {
        const int64_t frac = units % static_cast<int64_t>(scale);
        out += i18n::language() == Language::English ? "." : ",";
        out += std::format("{:0{}}", frac, decimals);
    }
    return out;
}

/// The value a column shows: frames per second, or the time of a frame.
float valueOf(const perf::Bucket& b, bool fps) { return fps ? b.avgFps() : b.avgMs(); }

}  // namespace

// ------------------------------------------------------------------ the row above the list

void AdminReports::drawLiveRow(const Rect& row) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    bool hovered = false;
    if (ui.hotspot("rowlive", row, &hovered)) select(kLive);
    const bool focus = ui.focused("rowlive");
    if (focus && !ui.usingPointer() && selected_ != kLive) select(kLive);
    const bool sel = selected_ == kLive;
    art.panel(row, ui.s(8), sel ? Color{26, 50, 76, 245} : hovered || focus ? Color{24, 34, 62, 240} : Color{16, 24, 46, 225});
    art.panel({row.x, row.y, ui.s(4), row.h}, ui.s(2), kCurve);
    if (sel || focus) art.rim(row, ui.s(8), ui.theme().accent.withAlphaF(sel ? 0.9f : 0.6f), ui.s(focus ? 2.0f : 1.0f));
    layout_.liveRow = row;
    layout_.rows.push_back(row);
    const float is = ui.s(36);
    ui.icon(kIcons, 0, 32, {row.x + ui.s(14), row.center().y - is * 0.5f, is, is});
    const float tx = row.x + ui.s(14) + is + ui.s(12), room = row.right() - ui.s(10) - tx;
    const float fsSub = fz(ui, 14);
    // « EN DIRECT » at the right, a dot that beats with the frames.
    const std::string tag = "EN DIRECT";
    const float tagW = std::min(room * 0.4f, ui.text().measure(tag, FontFace::Bold, ui.s(fsSub)).x);
    const float line1 = row.y + row.h * 0.3f;
    const float dot = ui.s(4) + ui.s(2) * (0.5f + 0.5f * std::sin(ui.time() * 6.0f));
    art.dot({row.right() - ui.s(10) - tagW - ui.s(12), line1}, dot, ui.theme().danger);
    text(tag, {row.right() - ui.s(10) - tagW, line1 - ui.s(10), tagW, ui.s(20)}, fsSub, ui.theme().danger, Align::Right, FontFace::Bold);
    text("Courbe en direct", {tx, line1 - ui.s(11), room - tagW - ui.s(32), ui.s(22)}, 17.0f, kCurve, Align::Left, FontFace::Bold);
    perf::FrameHistory& h = perf::monitor().history();
    const perf::FrameHistory::Live& lv = h.live();
    std::string sub = i18n::tr("Depuis le lancement : " + durationText(h.nowS()));
    if (lv.valid) sub = i18n::tr(fpsText(lv.fps)) + " · " + sub;
    text(i18n::keep(sub), {tx, row.y + row.h * 0.7f - ui.s(10), room, ui.s(20)}, fsSub, ui.theme().textDim);
}

// ------------------------------------------------------------------ the page

void AdminReports::drawLive(const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    art.panel(r, ui.s(10), Color{8, 12, 28, 150});
    const Rect in{r.x + ui.s(18), r.y + ui.s(14), r.w - ui.s(36), r.h - ui.s(28)};
    layout_.previewShown = true;
    perf::FrameHistory& h = perf::monitor().history();
    const double now = h.nowS();
    live_.update(now);
    // The head (fixed): its icon, its title, how long the session has lasted and how many frames.
    const float is = ui.s(44);
    ui.icon(kIcons, 0, 32, {in.x, in.y, is, is});
    const float tx = in.x + is + ui.s(14), troom = in.right() - tx;
    text("Courbe en direct", {tx, in.y, troom, ui.s(26)}, 22, kCurve, Align::Left, FontFace::Bold);
    text(i18n::keep(i18n::tr("Depuis le lancement : " + durationText(now)) + " · " + i18n::tr(num(static_cast<double>(h.frames())) + " images")),
         {tx, in.y + ui.s(26), troom, ui.s(20)}, fz(ui, 14), ui.theme().textDim);
    const float headH = std::max(is, ui.s(48)) + ui.s(12);
    art.flat({in.x, in.y + headH - ui.s(6), in.w, ui.s(1)}, 0.0f, ui.theme().accent.withAlpha(60));
    // The body, scrolled when the screen is short.
    const Rect view{in.x, in.y + headH, in.w, in.bottom() - in.y - headH};
    layout_.body = view;
    const float lane = ui.s(14);
    if (pendingScroll_ >= 0.0f) {
        ui.setScroll("previewlive", pendingScroll_);
        pendingScroll_ = -1.0f;
    }
    ui.beginScroll("previewlive", view, contentH_);
    clip_ = view;
    const float off = ui.scrollOffset();
    const float x = view.x, w = view.w - lane;
    float y = view.y - off + ui.s(4);
    const float y0 = y;
    // The figures of now and of the session.
    {
        const perf::FrameHistory::Live& lv = h.live();
        struct Card {
            std::string label, value;
            Color color;
        };
        auto health = [&](float fps) { return fps >= 55.0f ? ui.theme().success : fps >= 28.0f ? ui.theme().warm : ui.theme().danger; };
        const double avgFps = h.totalMs() > 0.0 ? 1000.0 * static_cast<double>(h.frames()) / h.totalMs() : 0.0;
        std::vector<Card> cards = {
            {"Maintenant", lv.valid ? fpsText(lv.fps) : std::string("—"), lv.valid ? health(lv.fps) : ui.theme().textDim},
            {"Temps d'une image", lv.valid ? msText(lv.ms) : std::string("—"), ui.theme().text},
            {"1 % bas (5 s)", lv.valid ? fpsText(lv.low1Fps) : std::string("—"), lv.valid ? health(lv.low1Fps) : ui.theme().textDim},
            {"Moyenne depuis le lancement", avgFps > 0.0 ? fpsText(avgFps) : std::string("—"), ui.theme().text},
            {"Saccades (≥ 50 ms)", num(static_cast<double>(h.hitches())), h.hitches() > 0 ? ui.theme().warm : ui.theme().success},
            {"Arrêts (≥ 250 ms)", num(static_cast<double>(h.stalls())), h.stalls() > 0 ? ui.theme().danger : ui.theme().success},
        };
        const float minW = ui.s(170), gap = ui.s(10), cardH = ui.s(70);
        const int cols = std::clamp(static_cast<int>((w + gap) / (minW + gap)), 1, 6);
        const float cw = (w - gap * static_cast<float>(cols - 1)) / static_cast<float>(cols);
        for (size_t i = 0; i < cards.size(); ++i) {
            const int c = static_cast<int>(i) % cols, row = static_cast<int>(i) / cols;
            const Rect card{x + static_cast<float>(c) * (cw + gap), y + static_cast<float>(row) * (cardH + gap), cw, cardH};
            art.panel(card, ui.s(8), Color{18, 28, 54, 230});
            text(cards[i].label, {card.x + ui.s(12), card.y + ui.s(8), card.w - ui.s(24), ui.s(20)}, fz(ui, 13), ui.theme().textDim);
            text(cards[i].value, {card.x + ui.s(12), card.y + ui.s(32), card.w - ui.s(24), ui.s(30)}, 24, cards[i].color, Align::Left, FontFace::Bold);
        }
        const int rows = (static_cast<int>(cards.size()) + cols - 1) / cols;
        y += static_cast<float>(rows) * (cardH + gap) + ui.s(10);
    }
    // The buttons: one after the other, measured, on the next line when the row is full.
    {
        const float bh = ui.s(40), fs = 17.0f, gapX = ui.s(10);
        struct Item {
            std::string id, label;
            int action;
            bool selected = false;
        };
        const std::vector<Item> items = {
            {"lvlive", "En direct", 0, live_.live},
            {"lvstart", "Lancement", 1},
            {"lvout", "Zoom −", 2},
            {"lvin", "Zoom +", 3},
            {"lvmode", liveFps_ ? "Courbe : images/s" : "Courbe : temps d'image", 4},
        };
        float bx = x;
        for (const Item& it : items) {
            float bw = ui.text().measure(it.label, FontFace::Bold, ui.s(fs)).x + ui.s(40);
            if (it.action == 4)  // as wide as its longer text (it never jumps)
                bw = std::max(ui.text().measure("Courbe : images/s", FontFace::Bold, ui.s(fs)).x,
                              ui.text().measure("Courbe : temps d'image", FontFace::Bold, ui.s(fs)).x) + ui.s(40);
            bw = std::min(bw, w);
            if (bx > x && bx + bw > x + w) {
                bx = x;
                y += bh + ui.s(8);
            }
            const Rect br{bx, y, bw, bh};
            UIContext::ButtonStyle st;
            st.fontSize = fs;
            st.selected = it.selected;
            if (cframe::button(ui, it.id, br, it.label, st)) {
                const double mid = live_.start(now) + live_.shownSpan(now) * 0.5;
                if (it.action == 0) live_.goLive(now);
                else if (it.action == 1) live_.goStart(now);
                else if (it.action == 2) live_.zoom(2.0, live_.live ? now : mid, now);
                else if (it.action == 3) live_.zoom(0.5, live_.live ? now : mid, now);
                else liveFps_ = !liveFps_;
            }
            if (br.bottom() > clip_.y && br.y < clip_.bottom()) layout_.buttons.push_back(br);
            bx += bw + gapX;
        }
        y += bh + ui.s(14);
    }
    // The curve, then the whole session under it.
    {
        const Rect cr{x, y, w, std::max(ui.s(200), std::min(ui.s(300), view.h * 0.55f))};
        drawLiveCurve(cr);
        y += cr.h + ui.s(10);
        const Rect ov{x, y, w, ui.s(44)};
        drawLiveOverview(ov);
        y += ov.h + ui.s(12);
    }
    y += wrapped("Molette : zoom autour du pointeur · glisser : remonter le temps · ← → : déplacer le curseur · + − : zoom · "
                 "Origine : le lancement · Fin : en direct. À la manette : la croix, les gâchettes, LB et RB.",
                 {x, y}, w, fz(ui, 14), ui.theme().textDim) +
         ui.s(8);
    contentH_ = y - y0 + ui.s(8);
    layout_.previewContent = contentH_;
    ui.endScroll();
    clip_ = {};
}

void AdminReports::drawLiveCurve(const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    Renderer& rr = ui.r();
    InputManager& input = ui.input();
    perf::FrameHistory& h = perf::monitor().history();
    const double now = h.nowS();
    const charts::Pointing pt = charts::pointing(ui, "livecurve", r);
    liveKeys_ = pt.keys;
    const float af = fz(ui, 13);
    const float lh = ui.text().measure("0", FontFace::Body, ui.s(af)).y;
    // The values of the y axis, measured (their widest gives the plot's left edge).
    const std::string widest = liveFps_ ? "9 999" : msText(888.0);
    const float lw = ui.text().measure(widest, FontFace::Body, ui.s(af)).x + ui.s(4);
    const Rect plot{r.x + lw + ui.s(10), r.y + ui.s(10), std::max(ui.s(60), r.w - lw - ui.s(18)), std::max(ui.s(60), r.h - ui.s(10) - lh - ui.s(12))};
    layout_.livePlot = plot;
    art.flat(plot, 0.0f, Color{10, 16, 34, 200});
    block(plot);

    // ---- input: the mouse (wheel, drag), the keyboard and the gamepad (focused).
    const int n = std::clamp(static_cast<int>(plot.w / std::max(1.0f, ui.s(2.0f))), 16, 1400);
    auto timeAtX = [&](float px) { return live_.start(now) + std::clamp((px - plot.x) / plot.w, 0.0f, 1.0f) * live_.shownSpan(now); };
    if (ui.acceptsInput()) {
        const Vec2 m = input.mousePos();
        if (pt.mouse && plot.contains(m)) {
            ui.claimWheel(r);
            if (input.wheel() != 0.0f) live_.zoom(std::pow(0.8, static_cast<double>(input.wheel())), timeAtX(m.x), now);
            if (input.mousePressed(SDL_BUTTON_LEFT)) {
                liveDrag_ = true;
                dragFromX_ = m.x;
                dragFromEnd_ = live_.end;
            }
        }
        if (liveDrag_) {
            if (input.mouseDown(SDL_BUTTON_LEFT)) {
                const double target = dragFromEnd_ - static_cast<double>(m.x - dragFromX_) / plot.w * live_.shownSpan(now);
                if (std::abs(m.x - dragFromX_) > ui.s(3)) live_.pan(target - live_.end, now);
            } else {
                liveDrag_ = false;
            }
        }
        if (pt.keys) {
            // ← →: the cursor; at an end, the curve scrolls by an eighth of what it shows.
            if (liveCursor_ < 0 || liveCursor_ >= n) liveCursor_ = n - 1;
            const int step = std::max(1, n / 60);
            if (input.menuPressed(Action::MenuLeft)) {
                if (liveCursor_ - step < 0) live_.pan(-live_.shownSpan(now) / 8.0, now);
                liveCursor_ = std::max(0, liveCursor_ - step);
            }
            if (input.menuPressed(Action::MenuRight)) {
                if (liveCursor_ + step >= n) live_.pan(live_.shownSpan(now) / 8.0, now);
                liveCursor_ = std::min(n - 1, liveCursor_ + step);
            }
            ui.consumeNavigation(true, false);
            const double at = live_.start(now) + (liveCursor_ + 0.5) / n * live_.shownSpan(now);
            if (input.commandPressed(Action::ViewZoomIn)) live_.zoom(0.8, at, now);
            if (input.commandPressed(Action::ViewZoomOut)) live_.zoom(1.25, at, now);
            const float dt = std::clamp(ui.dt(), 0.0f, 0.1f);
            const float lt = input.leftTrigger() > 0.08f ? input.leftTrigger() : 0.0f, rt = input.rightTrigger() > 0.08f ? input.rightTrigger() : 0.0f;
            const float ry = std::abs(input.rightStick().y) > 0.2f ? input.rightStick().y : 0.0f;
            const float rate = (rt - lt) * 1.6f - ry * 2.0f;
            if (rate != 0.0f) live_.zoom(std::exp(-static_cast<double>(rate * dt)), at, now);
            if (input.keyPressed(SDL_SCANCODE_HOME) || input.padPressed(Action::MenuTabPrev)) live_.goStart(now);
            if (input.keyPressed(SDL_SCANCODE_END) || input.padPressed(Action::MenuTabNext)) live_.goLive(now);
        }
    }
    live_.update(now);
    const double t0 = live_.start(now), t1 = live_.end, span = t1 - t0;

    // ---- the columns in view (no allocation once sized).
    liveCols_.resize(static_cast<size_t>(n));
    h.columns(t0, t1, liveCols_.data(), n);
    float top = liveFps_ ? 60.0f : 20.0f;
    for (const perf::Column& c : liveCols_)
        if (c.b.frames) top = std::max(top, valueOf(c.b, liveFps_));
    top *= 1.15f;
    auto X = [&](double t) { return plot.x + static_cast<float>((t - t0) / std::max(1e-9, span)) * plot.w; };
    auto Y = [&](float v) { return plot.y + (1.0f - std::clamp(v / top, 0.0f, 1.0f)) * plot.h; };
    // The grid and the values of the y axis.
    for (float v : charts::niceTicks(0.0f, top, std::clamp(static_cast<int>(plot.h / (lh * 2.4f)), 2, 6))) {
        const float yy = Y(v);
        art.line({plot.x, yy}, {plot.right(), yy}, 1.0f, kGrid);
        std::string l;
        if (liveFps_) {
            i18n::Verbatim raw;
            l = num(v);
        } else {
            l = msText(v);
        }
        text(l, {r.x, yy - lh * 0.5f, lw, lh}, af, ui.theme().textDim, Align::Right, FontFace::Body, liveFps_);
    }
    art.line({plot.x, plot.bottom()}, {plot.right(), plot.bottom()}, 1.0f, kAxis);
    // The times since the launch under it: a round step whose labels fit (measured), never one over another.
    {
        const int decimals = span < 20.0 ? 1 : 0;
        const float tw = ui.text().measure(clockText(t1, decimals), FontFace::Body, ui.s(af)).x + ui.s(24);
        static constexpr double kSteps[] = {0.1, 0.2, 0.5, 1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 900, 1800, 3600, 7200, 14400, 28800, 86400};
        double step = kSteps[std::size(kSteps) - 1];
        for (double s : kSteps)
            if (static_cast<float>(s / span) * plot.w >= tw) {
                step = s;
                break;
            }
        float lastRight = -1e9f;
        for (double t = std::ceil(t0 / step) * step; t <= t1 + 1e-9; t += step) {
            const std::string l = clockText(t, step < 1.0 ? 1 : 0);
            float lwid = 0.0f;
            {
                i18n::Verbatim raw;
                lwid = ui.text().measure(l, FontFace::Body, ui.s(af)).x;
            }
            // Right of the values of the y axis (the « 0 » of the curve sits just above them).
            const float left = std::clamp(X(t) - lwid * 0.5f, plot.x, std::max(plot.x, r.right() - lwid));
            if (left < lastRight + ui.s(12)) continue;
            art.line({X(t), plot.bottom()}, {X(t), plot.bottom() + ui.s(4)}, 1.0f, kAxis);
            text(l, {left, plot.bottom() + ui.s(6), lwid, lh}, af, ui.theme().textDim, Align::Left, FontFace::Body, true);
            lastRight = left + lwid;
        }
    }
    // ---- the band (slowest to fastest frame of each column), the curve, the hitches.
    rr.pushClip(plot);
    layout_.liveColumns = 0;
    layout_.liveMarks = 0;
    const float cw = plot.w / static_cast<float>(n);
    std::vector<Vec2>& pts = livePts_;
    pts.clear();
    for (int i = 0; i < n; ++i) {
        const perf::Column& c = liveCols_[static_cast<size_t>(i)];
        if (!c.b.frames) continue;
        ++layout_.liveColumns;
        const float cx = plot.x + (static_cast<float>(i) + 0.5f) * cw;
        if (c.b.frames > 1) {
            const float a = liveFps_ ? (c.b.maxMs > 0.0f ? 1000.0f / c.b.maxMs : 0.0f) : c.b.minMs;
            const float b = liveFps_ ? (c.b.minMs > 0.0f ? 1000.0f / c.b.minMs : top) : c.b.maxMs;
            art.line({cx, Y(a)}, {cx, Y(b)}, std::max(1.0f, cw), kCurve.withAlpha(60));
        }
        pts.push_back({cx, Y(valueOf(c.b, liveFps_))});
        if (c.b.hitches > 0) {
            const Color mc = c.b.stalls > 0 ? ui.theme().danger : ui.theme().warm;
            const float s = ui.s(5);
            art.spike({cx, plot.y}, {cx, plot.y + s * 1.6f}, 2.0f * s, mc);
            ++layout_.liveMarks;
        }
    }
    for (size_t i = 1; i < pts.size(); ++i) art.line(pts[i - 1], pts[i], std::max(1.5f, ui.s(2.0f)), kCurve);
    if (pts.size() == 1) art.dot(pts[0], ui.s(3), kCurve);
    // ---- the cursor (the mouse's column, else the keyboard's) and its tooltip.
    int cur = -1;
    if (pt.mouse && plot.contains(input.mousePos()) && !liveDrag_) cur = std::clamp(static_cast<int>((input.mousePos().x - plot.x) / cw), 0, n - 1);
    else if (pt.keys) cur = std::clamp(liveCursor_ < 0 ? n - 1 : liveCursor_, 0, n - 1);
    if (cur >= 0) {
        // The nearest column with frames (a zoomed curve has more columns than frames).
        int best = -1;
        for (int d = 0; d < n && best < 0; ++d) {
            if (cur - d >= 0 && liveCols_[static_cast<size_t>(cur - d)].b.frames) best = cur - d;
            else if (cur + d < n && liveCols_[static_cast<size_t>(cur + d)].b.frames) best = cur + d;
            if (d > n / 20 + 2) break;
        }
        const float cx = plot.x + (static_cast<float>(cur) + 0.5f) * cw;
        art.line({cx, plot.y}, {cx, plot.bottom()}, 1.0f, ui.theme().accent.withAlpha(140));
        if (best >= 0) {
            const perf::Column& c = liveCols_[static_cast<size_t>(best)];
            charts::Tip t;
            if (c.frameEndS >= 0.0) t.title = i18n::keep(i18n::tr("Image à") + " " + clockText(c.frameEndS, 3));
            else t.title = i18n::keep(clockText(c.spanT0, span < 60.0 ? 2 : 0) + " → " + clockText(c.spanT1, span < 60.0 ? 2 : 0));
            t.rows.push_back({kCurve, "images/s", num(c.b.avgFps(), 0)});
            t.rows.push_back({charts::kNoSwatch, c.b.frames == 1 ? "temps de l'image" : "temps moyen d'une image", msText(c.b.avgMs())});
            if (c.b.frames > 1) {
                t.rows.push_back({charts::kNoSwatch, "images", num(static_cast<double>(c.b.frames))});
                t.rows.push_back({charts::kNoSwatch, "la plus lente", msText(c.b.maxMs)});
                t.rows.push_back({charts::kNoSwatch, "la plus rapide", msText(c.b.minMs)});
            }
            if (c.b.hitches > 0) t.rows.push_back({ui.theme().warm, "saccades", num(static_cast<double>(c.b.hitches))});
            if (c.b.stalls > 0) t.rows.push_back({ui.theme().danger, "arrêts", num(static_cast<double>(c.b.stalls))});
            liveMarks_.resize(8);
            const int nm = h.marks(c.spanT0 - 1e-6, c.spanT1 + 1e-6, liveMarks_.data(), static_cast<int>(liveMarks_.size()));
            for (int k = 0; k < nm; ++k) {
                const perf::HitchMark& m = liveMarks_[static_cast<size_t>(k)];
                t.rows.push_back({m.ms >= perf::kStallMs ? ui.theme().danger : ui.theme().warm, msText(m.ms),
                                  m.what ? std::string(m.what) : std::string("aucune action mesurée")});
            }
            t.rows.push_back({charts::kNoSwatch, "depuis le lancement", durationText(c.frameEndS >= 0.0 ? c.frameEndS : c.spanT0)});
            const Rect item{cx - ui.s(3), plot.y, ui.s(6), plot.h};
            if (charts::showTip(ui, t, {cx, Y(valueOf(c.b, liveFps_))}, item)) tip_ = std::move(t);
        }
    }
    rr.popClip();
    if (pt.keys) art.rim(r.expanded(ui.s(2)), ui.s(6), ui.theme().accent.withAlpha(120), ui.s(1.5f));
}

void AdminReports::drawLiveOverview(const Rect& r) {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    Renderer& rr = ui.r();
    InputManager& input = ui.input();
    perf::FrameHistory& h = perf::monitor().history();
    const double now = h.nowS();
    const double whole = std::max(now, perf::TimeWindow::kMinSpan);
    const charts::Pointing pt = charts::pointing(ui, "liveoverview", r);
    layout_.liveOverview = r;
    art.panel(r, ui.s(6), Color{10, 16, 34, 200});
    block(r);
    // A click or a drag moves the window there (its middle at that time).
    if (ui.acceptsInput()) {
        const Vec2 m = input.mousePos();
        if (pt.mouse && r.contains(m) && input.mousePressed(SDL_BUTTON_LEFT)) overviewDrag_ = true;
        if (overviewDrag_) {
            if (input.mouseDown(SDL_BUTTON_LEFT)) {
                const double at = std::clamp((m.x - r.x) / r.w, 0.0f, 1.0f) * whole;
                live_.pan(at + live_.shownSpan(now) * 0.5 - live_.end, now);
            } else {
                overviewDrag_ = false;
            }
        }
        if (pt.keys) {
            // ← →: a whole window at a time.
            if (input.menuPressed(Action::MenuLeft)) live_.pan(-live_.shownSpan(now), now);
            if (input.menuPressed(Action::MenuRight)) live_.pan(live_.shownSpan(now), now);
            ui.consumeNavigation(true, false);
        }
    }
    live_.update(now);
    const int n = std::clamp(static_cast<int>(r.w / std::max(1.0f, ui.s(3.0f))), 8, 600);
    overviewCols_.resize(static_cast<size_t>(n));
    h.columns(0.0, whole, overviewCols_.data(), n);
    float top = 1.0f;
    for (const perf::Column& c : overviewCols_)
        if (c.b.frames) top = std::max(top, valueOf(c.b, liveFps_));
    const float cw = r.w / static_cast<float>(n);
    rr.pushClip(r);
    for (int i = 0; i < n; ++i) {
        const perf::Column& c = overviewCols_[static_cast<size_t>(i)];
        if (!c.b.frames) continue;
        const float v = std::clamp(valueOf(c.b, liveFps_) / top, 0.0f, 1.0f);
        const float bh = std::max(ui.s(1), v * (r.h - ui.s(8)));
        art.flat({r.x + i * cw, r.bottom() - ui.s(4) - bh, std::max(1.0f, cw - 1.0f), bh}, 0.0f, kCurve.withAlpha(110));
        if (c.b.hitches > 0) art.flat({r.x + i * cw, r.y + ui.s(2), std::max(1.0f, cw), ui.s(4)}, 0.0f, c.b.stalls > 0 ? ui.theme().danger : ui.theme().warm);
    }
    // The part shown by the curve, framed.
    const float a = r.x + static_cast<float>(live_.start(now) / whole) * r.w, b = r.x + static_cast<float>(live_.end / whole) * r.w;
    const Rect win{a, r.y, std::max(ui.s(4), b - a), r.h};
    art.flat(win, 0.0f, ui.theme().accent.withAlpha(40));
    art.rim(win, ui.s(4), ui.theme().accent, std::max(1.0f, ui.s(1.5f)));
    rr.popClip();
    if (pt.keys) art.rim(r.expanded(ui.s(2)), ui.s(6), ui.theme().accent.withAlpha(120), ui.s(1.5f));
}

}  // namespace cosmic
