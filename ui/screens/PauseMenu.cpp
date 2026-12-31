#include "ui/screens/PauseMenu.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "engine/rendering/HudArt.h"
#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/resources/ResourceManager.h"
#include "game/levels/LevelTimer.h"
#include "ui/widgets/Glyphs.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {

constexpr Color kCyan{94, 224, 255, 255};
constexpr Color kGold{255, 205, 110, 255};
constexpr Color kRed{255, 106, 106, 255};
constexpr Color kViolet{190, 150, 255, 255};  // 0305: « Invitation reçue »
constexpr Color kGreen{110, 225, 150, 255};
constexpr Color kAmber{255, 180, 74, 255};
constexpr Color kInk{226, 236, 245, 255};
constexpr Color kDim{140, 160, 185, 255};
constexpr Color kLine{94, 224, 255, 44};
constexpr const char* kHudIcons = "ui/icons_hud.png";

/// A font size (reference pixels, as UIContext::label takes it) never under 11.5 pixels on screen.
float readable(UIContext& ui, float ref) { return std::max(ref, 11.5f / ui.scale()); }
float width(UIContext& ui, const std::string& t, FontFace f, float ref) { return ui.text().measure(t, f, ui.s(ref)).x; }
/// A line of text at that size (the font's line, the same for every text; a figure: never judged by the i18n audit).
float lineHeight(UIContext& ui, FontFace f, float ref) { return ui.text().measure("0", f, ui.s(ref)).y; }

/// `s` (already displayed text) cut in two at the space nearest its middle; the second empty when there is none.
std::pair<std::string, std::string> halves(const std::string& s) {
    size_t best = std::string::npos;
    const size_t mid = s.size() / 2;
    for (size_t i = 0; i < s.size(); ++i)
        if (s[i] == ' ' && (best == std::string::npos || (i > mid ? i - mid : mid - i) < (best > mid ? best - mid : mid - best))) best = i;
    if (best == std::string::npos) return {s, {}};
    return {s.substr(0, best), s.substr(best + 1)};
}

/// The words of `source` (translated first) in at most `maxLines` lines no wider than `room` at `size`, the last one
/// shortened when words are left over; the lines are displayed text (i18n::keep).
std::vector<std::string> wrapped(UIContext& ui, const std::string& source, FontFace face, float size, float room, int maxLines, bool verbatim) {
    std::string text;
    if (verbatim) text = source;
    else text = i18n::tr(source);
    i18n::Verbatim shown;
    std::vector<std::string> words, lines;
    std::string w;
    for (char ch : text) {
        if (ch == ' ') {
            if (!w.empty()) words.push_back(w);
            w.clear();
        } else {
            w += ch;
        }
    }
    if (!w.empty()) words.push_back(w);
    std::string cur;
    size_t i = 0;
    for (; i < words.size(); ++i) {
        const std::string cand = cur.empty() ? words[i] : cur + " " + words[i];
        if (!cur.empty() && width(ui, cand, face, size) > room) {
            lines.push_back(cur);
            cur = words[i];
            if (static_cast<int>(lines.size()) == maxLines) break;
        } else {
            cur = cand;
        }
    }
    if (static_cast<int>(lines.size()) < maxLines) {
        if (!cur.empty()) lines.push_back(cur);
    } else if (!lines.empty()) {
        std::string rest = lines.back();
        for (; i < words.size(); ++i) rest += " " + words[i];
        lines.back() = rest;
    }
    for (std::string& l : lines) l = i18n::keep(ui.elide(l, face, size, room));
    return lines;
}

/// A plate's label in capitals for `room` pixels: one line, shrunk to 80 % at most, else two lines (the words split
/// near the middle), each shortened if it must. `size` is the plate's label size (reference pixels).
struct PlateLabel {
    std::vector<std::string> lines;
    float size = 0.0f;
};
PlateLabel plateLabel(UIContext& ui, const std::string& label, float size, float room) {
    PlateLabel p;
    const std::string s = i18n::keep(cstyle::upper(i18n::tr(label)));
    i18n::Verbatim shown;
    p.size = ui.fitFont(s, FontFace::Bold, size, room, 0.8f);
    if (width(ui, s, FontFace::Bold, p.size) <= room + 0.5f) {
        p.lines = {s};
        return p;
    }
    auto [a, b] = halves(s);
    if (b.empty()) {
        p.lines = {i18n::keep(ui.elide(s, FontFace::Bold, p.size, room))};
        return p;
    }
    const float two = size * 0.86f;
    p.size = std::min(ui.fitFont(a, FontFace::Bold, two, room, 0.75f), ui.fitFont(b, FontFace::Bold, two, room, 0.75f));
    p.lines = {i18n::keep(ui.elide(a, FontFace::Bold, p.size, room)), i18n::keep(ui.elide(b, FontFace::Bold, p.size, room))};
    return p;
}

const PauseMenu* gDrawnLast = nullptr;

}  // namespace

// ------------------------------------------------------------------ frame

const PauseMenu* PauseMenu::drawnLast() { return gDrawnLast; }

PauseMenu::~PauseMenu() {
    if (gDrawnLast == this) gDrawnLast = nullptr;
}

std::vector<std::string> PauseMenu::stopIds() const {
    std::vector<std::string> out;
    for (const Stop& s : lastStops_) out.push_back(s.id);
    return out;
}

void PauseMenu::open(UIContext& ui, float t) {
    t0_ = t;
    tab_ = 0;
    armed_ = false;
    lastStops_.clear();
    lastAction_ = "resume";
    pendingFocus_.clear();
    keys_.reset();
    opening_ = true;
    card_.flicker(t);
    title_.restart(t);
    ui.setFocus("resume");
}

void PauseMenu::begin(UIContext& ui, InputManager& in, const Spec& spec, float t, float dt, const cstyle::Motion& m) {
    HudArt art(ui.r(), ui.app().resources());
    ui_ = &ui;
    in_ = &in;
    gDrawnLast = this;
    quitTop_ = 0.0f;
    textFrom_ = ui.text().drawCount();
    t_ = t;
    dt_ = dt;
    m_ = m;
    online_ = spec.online;
    restartOffered_ = spec.restart;
    pagesTab_ = spec.pagesTab;
    pagesHint_ = spec.pagesHint;
    pauseKeyResumes_ = spec.pauseKeyResumes;
    tabCount_ = std::max<int>(1, static_cast<int>(spec.tabs.size()));
    tab_ = std::clamp(tab_, 0, tabCount_ - 1);
    mapTab_ = spec.mapTab >= 0 && spec.mapTab == tab_;
    stops_.clear();
    resumeAsked_ = false;
    restartKey_ = false;
    choiceStep_ = 0;
    pageStep_ = 0;
    arrowFor_.clear();
    pan_ = 0.0f;
    tabChanged_ = false;
    // The frame it opens: the press that opened it (Échap is the pause key and « back ») never closes it, even a tap
    // shorter than a frame (already released, FreshKeys cannot tell).
    firstFrame_ = opening_;
    opening_ = false;
    keys_.update(in);
    ui.consumeNavigation(keys_.waitingH(), keys_.waitingV());  // titan 13: nothing moved by a direction held since it opened
    L_ = pauseMenuLayout(ui.screenW(), ui.screenH(), ui.scale(), spec.online);
    y_ = L_.content.y;
    reserved_ = 0.0f;
    if (!pendingFocus_.empty()) {
        ui.setFocus(pendingFocus_);
        pendingFocus_.clear();
    }
    // The veil: online, lighter on the right (the player's character stays in view).
    const float k = std::clamp((t - t0_) / 0.25f, 0.0f, 1.0f);
    const float W = ui.screenW(), H = ui.screenH();
    if (spec.online) {
        const Color dark{4, 6, 14, 255};
        art.gradientH({0, 0, W * 0.7f, H}, dark.withAlphaF(0.78f * k), dark.withAlphaF(0.45f * k));
        art.gradientH({W * 0.7f, 0, W * 0.3f, H}, dark.withAlphaF(0.45f * k), dark.withAlphaF(0.25f * k));
    } else {
        art.flat({0, 0, W, H}, 0.0f, Color{4, 6, 14, 255}.withAlphaF(0.70f * k));
    }
    if (spec.online && !L_.banner.empty()) {
        // « La partie continue pendant la pause : vous pouvez encore être touché »: in red, impossible to miss.
        const Rect b = L_.banner;
        const float u = L_.unit;
        art.panel(b, 9.0f * u, Color{60, 12, 20, 245});
        art.rim(b, 9.0f * u, kRed, std::max(1.0f, 1.5f * u));
        const float is = std::min(b.h * 0.62f, 27.0f * u);
        const float fs = ui.fitFont(spec.banner, FontFace::Bold, readable(ui, 21.0f), b.w - is - 60.0f * u, 0.8f);
        const std::string shown = ui.elide(spec.banner, FontFace::Bold, fs, b.w - is - 60.0f * u);
        const float tw = width(ui, shown, FontFace::Bold, fs);
        const float x = b.center().x - (is + 15.0f * u + tw) * 0.5f;
        cstyle::menuIcon(ui, "online", {x, b.center().y - is * 0.5f, is, is}, 0.0f, Color{255, 214, 214, 255});
        ui.label(shown, {x + is + 15.0f * u, b.center().y}, fs, Color{255, 214, 214, 255}, Align::Left, FontFace::Bold, VAlign::Middle);
    }
    navigate(spec);
    const float cu = cstyle::CosmicLayout::of(W, H).unit;
    // Under the holographic glass, a dark backing: nothing of the HUD shows through the menu's texts (online too; the
    // veil around it stays light).
    art.panel(L_.panel, 14.0f * cu, Color{6, 10, 24, 255}.withAlphaF(0.85f * k));
    card_.begin(ui, L_.panel, t, cu, m);
    drawHeader(spec);
    drawTabs(spec);
}

const PauseMenu::Stop* PauseMenu::focusedStop() const {
    for (const Stop& s : lastStops_)
        if (ui_->focused(s.id)) return &s;
    return nullptr;
}

void PauseMenu::navigate(const Spec& spec) {
    UIContext& ui = *ui_;
    InputManager& in = *in_;
    if (!ui.acceptsInput()) return;
    // The tabs: LB / RB (Q / E), a fresh press only.
    int step = 0;
    // A tab walked by pages keeps Page préc. / Page suiv. (the second keys of the tabs) and takes the pad's triggers.
    if (spec.pagesTab >= 0 && spec.pagesTab == tab_) {
        const bool avant = in.keyPressed(SDL_SCANCODE_PAGEUP), apres = in.keyPressed(SDL_SCANCODE_PAGEDOWN);
        if (avant != apres) pageStep_ = apres ? 1 : -1;
        else if (in.keyPressedFor(Action::ReplayFramePrev) || in.padPressed(Action::ReplayFramePrev)) pageStep_ = -1;
        else if (in.keyPressedFor(Action::ReplayFrameNext) || in.padPressed(Action::ReplayFrameNext)) pageStep_ = 1;
        if (avant || apres) step = 0;
        else if (tabCount_ > 1 && keys_.fresh(in, Action::MenuTabPrev)) step = -1;
        else if (tabCount_ > 1 && keys_.fresh(in, Action::MenuTabNext)) step = 1;
    } else if (tabCount_ > 1 && keys_.fresh(in, Action::MenuTabPrev)) step = -1;
    else if (tabCount_ > 1 && keys_.fresh(in, Action::MenuTabNext)) step = 1;
    if (step != 0) {
        tab_ = (tab_ + step + tabCount_) % tabCount_;
        tabChanged_ = true;
        armed_ = false;
        mapTab_ = spec.mapTab >= 0 && spec.mapTab == tab_;
        ui.app().resources().playSound("sounds/ui_move.wav", 0.6f);
    }
    const Stop* cur = focusedStop();
    // ↑ ↓: the actions, then the tab's rows, around.
    const bool up = keys_.pressed(in, Action::MenuUp), down = keys_.pressed(in, Action::MenuDown);
    if ((up || down) && !lastStops_.empty()) {
        const int n = static_cast<int>(lastStops_.size());
        int i = -1;
        for (int j = 0; j < n; ++j)
            if (cur == &lastStops_[static_cast<size_t>(j)]) i = j;
        // A tab just changed: its rows are not known yet; from a row, the actions' first one.
        int next = i < 0 ? 0 : (i + (down ? 1 : n - 1)) % n;
        if (tabChanged_ && next >= 0 && !lastStops_[static_cast<size_t>(next)].action) next = 0;
        ui.setFocus(lastStops_[static_cast<size_t>(next)].id);
        ui.app().resources().playSound("sounds/ui_move.wav", 0.5f);
        armed_ = false;
        cur = nullptr;
    }
    ui.consumeNavigation(false, true);  // never the spatial move: the order is the menu's
    // ← →: a choice, the « › » of a row, the map, else between the actions and the rows.
    const bool left = keys_.pressed(in, Action::MenuLeft), right = keys_.pressed(in, Action::MenuRight);
    if (cur && (left || right)) {
        if (cur->choice) {
            choiceStep_ = right ? 1 : -1;
        } else if (cur->arrow && right) {
            if (keys_.fresh(in, Action::MenuRight)) arrowFor_ = cur->id;
        } else if (mapTab_) {
            // the map pans (below)
        } else if (cur->action && right && !tabChanged_) {  // (a tab just changed: its rows are not known yet)
            for (const Stop& s : lastStops_)
                if (!s.action) {
                    ui.setFocus(s.id);
                    ui.app().resources().playSound("sounds/ui_move.wav", 0.5f);
                    armed_ = false;
                    break;
                }
        } else if (!cur->action && left) {
            ui.setFocus(lastAction_);
            ui.app().resources().playSound("sounds/ui_move.wav", 0.5f);
        }
    }
    ui.consumeNavigation(true, false);
    if (mapTab_ && !(cur && cur->choice) && !keys_.waitingH())
        pan_ = (in.held(Action::MenuRight) ? 1.0f : 0.0f) - (in.held(Action::MenuLeft) ? 1.0f : 0.0f);
    // Échap / B: an armed QUITTER is cancelled first; else (the pause key too) the game resumes.
    const bool back = !firstFrame_ && ui.backPressed() && !keys_.waiting(Action::MenuBack);
    const bool pauseKey = !firstFrame_ && pauseKeyResumes_ && keys_.pressed(in, Action::Pause) && t_ - t0_ > 0.1f;
    if (back || pauseKey) {
        if (armed_) armed_ = false;
        else resumeAsked_ = true;
    }
    restartKey_ = restartOffered_ && keys_.fresh(in, Action::Restart);
}

void PauseMenu::drawHeader(const Spec& spec) {
    UIContext& ui = *ui_;
    HudArt art(ui.r(), ui.app().resources());
    const Header& hd = spec.header;
    const Rect h = L_.header;
    const float u = L_.unit, pad = L_.pad, cy = h.center().y;
    art.flat({h.x + pad, h.bottom() - std::max(1.0f, u), h.w - 2.0f * pad, std::max(1.0f, u)}, 0.0f, kLine);
    float x = h.x + pad;
    const float right = h.right() - pad;
    // At the right: the run's clock, the gap before it; the level's name above them.
    const float clockW = hd.clock.empty() ? 0.0f : ui.text().measure(hd.clock, FontFace::Title, L_.clockSize).x;
    const std::string delta = hd.hasDelta ? LevelTimer::formatDelta(hd.delta) : std::string();
    const float dfs = readable(ui, 19.5f);
    const float deltaW = delta.empty() ? 0.0f : width(ui, delta, FontFace::Bold, dfs) + 21.0f * u;
    const float runW = clockW + (deltaW > 0.0f ? deltaW + 15.0f * u : 0.0f);
    // « PAUSE », a third of the header at most.
    const float cu = cstyle::CosmicLayout::of(ui.screenW(), ui.screenH()).unit;
    const Vec2 ts = title_.draw(ui, "PAUSE", {x, cy}, L_.titleSize, (h.w - 2.0f * pad) * 0.3f, Align::Left, t_, m_, cu);
    titleBox_ = {x, cy - ts.y * 0.5f, ts.x, ts.y};
    x += ts.x + 24.0f * u;
    // The chip: what is left before the run's block (the level's name, if longer, is shortened rather than the chip).
    const float chipRoom = right - runW - 24.0f * u - x - 30.0f * u;
    if (!hd.chip.empty() && chipRoom > 40.0f * u) {
        const std::string chip = i18n::keep(cstyle::upper(i18n::tr(hd.chip)));
        const float room = chipRoom;
        const float cf = ui.fitFont(chip, FontFace::Bold, readable(ui, 18.0f), room, 0.75f);
        const std::string shown = i18n::keep(ui.elide(chip, FontFace::Bold, cf, room));
        const float cw = width(ui, shown, FontFace::Bold, cf) + 30.0f * u;
        const float ch = lineHeight(ui, FontFace::Bold, cf) + 12.0f * u;
        const Rect c{x, cy - ch * 0.5f, cw, ch};
        const float pulse = hd.pulse && !m_.reduced ? 0.5f + 0.5f * std::sin(t_ * 3.9f) : 0.0f;
        if (pulse > 0.0f) ui.r().drawGlow(c.center(), c.w * 0.62f, hd.chipColor.withAlphaF(0.30f * pulse));
        art.panel(c, 6.0f * u, hd.chipColor.withAlphaF(0.12f + 0.10f * pulse));
        art.rim(c, 6.0f * u, hd.chipColor, std::max(1.0f, 1.5f * u));
        ui.label(shown, c.center(), cf, hd.chipColor, Align::Center, FontFace::Bold, VAlign::Middle);
        chipBox_ = c;
        x = c.right() + 24.0f * u;
    }
    const float lfs = readable(ui, 19.5f);
    const float lh = hd.level.empty() ? 0.0f : lineHeight(ui, FontFace::Body, lfs);
    const float ch = hd.clock.empty() ? 0.0f : ui.text().measure("0", FontFace::Title, L_.clockSize).y;
    const float top = cy - (lh + ch) * 0.5f;
    if (!hd.clock.empty()) {
        const float clockY = top + lh + ch * 0.5f;
        ui.label(hd.clock, {right, clockY}, L_.clockSize / ui.scale(), kInk, Align::Right, FontFace::Title, VAlign::Middle);
        if (!delta.empty()) {
            // Green ahead, red behind (against the record's split at the last checkpoint passed).
            const bool ahead = hd.delta <= 0.0f;
            const Color c = ahead ? kGreen : kRed;
            const float dh = lineHeight(ui, FontFace::Bold, dfs) + 6.0f * u;
            const Rect d{right - clockW - 15.0f * u - deltaW, clockY - dh * 0.5f, deltaW, dh};
            art.panel(d, 4.5f * u, c.withAlphaF(0.14f));
            ui.label(delta, d.center(), dfs, c, Align::Center, FontFace::Bold, VAlign::Middle);
        }
    }
    if (!hd.level.empty() && right - x > 40.0f * u) {
        const float room = right - x;
        std::optional<i18n::Verbatim> verbatim;
        if (hd.levelVerbatim) verbatim.emplace();
        const std::string shown = ui.elide(hd.level, FontFace::Body, lfs, room);
        ui.label(shown, {right, top + lh * 0.5f}, lfs, kDim, Align::Right, FontFace::Body, VAlign::Middle);
    }
}

void PauseMenu::drawTabs(const Spec& spec) {
    UIContext& ui = *ui_;
    HudArt art(ui.r(), ui.app().resources());
    const Rect r = L_.tabs;
    const float u = L_.unit;
    art.flat({r.x, r.bottom() - std::max(1.0f, u), r.w, std::max(1.0f, u)}, 0.0f, kLine);
    if (spec.tabs.empty()) return;
    const bool several = spec.tabs.size() > 1;
    const float gh = std::min(r.h * 0.5f, 30.0f * u);
    const float prevW = several ? Glyphs::measureAction(ui, Action::MenuTabPrev, gh) : 0.0f;
    const float nextW = several ? Glyphs::measureAction(ui, Action::MenuTabNext, gh) : 0.0f;
    const float bumperGap = several ? 12.0f * u : 0.0f;
    const float padX = 24.0f * u;
    // The labels in capitals, one size for all: the largest at which every one fits between the bumpers.
    std::vector<std::string> labels;
    float textW = 0.0f;
    float fs = readable(ui, 21.0f);
    for (const std::string& t : spec.tabs) {
        labels.push_back(i18n::keep(cstyle::upper(i18n::tr(t))));
        textW += width(ui, labels.back(), FontFace::Bold, fs);
    }
    const float n = static_cast<float>(labels.size());
    const float inner = r.w - prevW - nextW - 2.0f * bumperGap - 2.0f * padX * n;
    if (textW > inner && textW > 0.0f) fs = std::max(readable(ui, 1.0f), fs * std::max(0.6f, inner / textW));
    float x = r.x;
    const float cy = r.center().y;
    int clicked = -1;
    if (several) {
        const Rect pb{x, cy - gh * 0.5f, prevW, gh};
        Glyphs::drawAction(ui, Action::MenuTabPrev, {x, cy}, gh);
        if (ui.mouseClick("tab_prev", pb)) clicked = (tab_ + tabCount_ - 1) % tabCount_;
        x += prevW + bumperGap;
    }
    tabBoxes_.clear();
    for (size_t i = 0; i < labels.size(); ++i) {
        const float room = std::max(0.0f, (r.right() - nextW - bumperGap) - x - 2.0f * padX);
        const std::string shown = i18n::keep(ui.elide(labels[i], FontFace::Bold, fs, room));
        const float w = width(ui, shown, FontFace::Bold, fs) + 2.0f * padX;
        const Rect tr{x, r.y, w, r.h};
        bool hovered = false;
        if (ui.mouseClick("tab" + std::to_string(i), tr, &hovered)) clicked = static_cast<int>(i);
        const bool sel = static_cast<int>(i) == tab_;
        const float hot = anims_.step("tab" + std::to_string(i), sel || hovered, dt_, 12.0f);
        ui.label(shown, tr.center(), fs, Color::lerp(kDim, kInk, sel ? 1.0f : hot * 0.6f), Align::Center, FontFace::Bold, VAlign::Middle);
        if (sel) art.flat({tr.x + 6.0f * u, r.bottom() - 3.0f * u, tr.w - 12.0f * u, 3.0f * u}, 0.0f, kCyan);
        tabBoxes_.push_back(tr);
        x += w;
    }
    if (several) {
        x += bumperGap;
        const Rect nb{x, cy - gh * 0.5f, nextW, gh};
        Glyphs::drawAction(ui, Action::MenuTabNext, {x, cy}, gh);
        if (ui.mouseClick("tab_next", nb)) clicked = (tab_ + 1) % tabCount_;
    }
    if (clicked >= 0 && clicked != tab_) {
        tab_ = clicked;
        tabChanged_ = true;
        armed_ = false;
        mapTab_ = spec.mapTab >= 0 && spec.mapTab == tab_;
        ui.app().resources().playSound("sounds/ui_move.wav", 0.6f);
    }
}

bool PauseMenu::end() {
    UIContext& ui = *ui_;
    HudArt art(ui.r(), ui.app().resources());
    const float u = L_.unit;
    // The hints at the bottom, as many as fit; with QUITTER armed, what confirms and what cancels.
    const Rect f = L_.footer;
    art.flat({f.x + L_.pad, f.y, f.w - 2.0f * L_.pad, std::max(1.0f, u)}, 0.0f, kLine);
    const float gh = std::min(f.h * 0.5f, 30.0f * u);
    struct Item {
        Action a;
        Action pair;  // drawn before it (Onglets: LB then RB); Action::Count: none
        std::string text;
    };
    std::vector<Item> items;
    if (armed_) {
        items = {{Action::MenuConfirm, Action::Count, "Confirmer"}, {Action::MenuBack, Action::Count, "Annuler"}};
    } else {
        items = {{Action::MenuConfirm, Action::Count, "Valider"}, {Action::MenuBack, Action::Count, "Reprendre"}};
        if (tabCount_ > 1) items.push_back({Action::MenuTabNext, Action::MenuTabPrev, "Onglets"});
        if (restartOffered_) items.push_back({Action::Restart, Action::Count, "Recommencer"});
    }
    float x = f.x + L_.pad;
    const float maxX = f.right() - L_.pad, cy = f.center().y, gap = 39.0f * u;
    bool tout = true;
    for (const Item& it : items) {
        const float pw = it.pair != Action::Count ? Glyphs::measureAction(ui, it.pair, gh) + gh * 0.15f : 0.0f;
        const float w = pw + cstyle::hintWidth(ui, it.a, it.text, gh);
        if (x + w > maxX) {
            tout = false;
            break;
        }
        if (it.pair != Action::Count) Glyphs::drawAction(ui, it.pair, {x, cy}, gh);
        Glyphs::drawHint(ui, it.a, it.text, {x + pw, cy}, gh);
        x += w + gap;
    }
    // The pages of this tab, last, when the rest left the room: the two keys (the keyboard's, else the pad's), its words.
    if (tout && !armed_ && pagesTab_ >= 0 && pagesTab_ == tab_ && !pagesHint_.empty()) {
        const bool pad = Glyphs::showsPad(ui);
        auto touche = [&](bool apres, Vec2 at, bool draw) {
            if (pad) return draw ? Glyphs::drawAction(ui, apres ? Action::ReplayFrameNext : Action::ReplayFramePrev, at, gh)
                                 : Glyphs::measureAction(ui, apres ? Action::ReplayFrameNext : Action::ReplayFramePrev, gh);
            return Glyphs::drawBinding(ui, apres ? SDL_SCANCODE_PAGEDOWN : SDL_SCANCODE_PAGEUP, PadBinding{}, false, at, gh, draw);
        };
        const std::string texte = i18n::keep(i18n::tr(pagesHint_));
        const float tw = ui.text().measure(texte, FontFace::Body, gh * 0.62f).x;
        const float k1 = touche(false, {}, false), k2 = touche(true, {}, false), entre = gh * 0.15f, avantTexte = gh * 0.3f;
        if (x + k1 + entre + k2 + avantTexte + tw <= maxX) {
            touche(false, {x, cy}, true);
            touche(true, {x + k1 + entre, cy}, true);
            TextStyle st;
            st.size = gh * 0.62f;
            st.color = ui.theme().text;
            st.valign = VAlign::Middle;
            st.shadow = true;
            ui.text().draw(texte, {x + k1 + entre + k2 + avantTexte, cy}, st);
        }
    }
    card_.end(ui, t_);
    if (armed_ && !ui.focused("quit")) armed_ = false;
    for (const Stop& s : stops_)
        if (s.action && ui.focused(s.id)) lastAction_ = s.id;
    // A tab changed while one of its rows had the focus: the new tab's first row (else REPRENDRE) at the next frame.
    if (tabChanged_) {
        bool seen = false;
        for (const Stop& s : stops_) seen = seen || ui.focused(s.id);
        if (!seen) {
            pendingFocus_ = "resume";
            for (const Stop& s : stops_)
                if (!s.action) {
                    pendingFocus_ = s.id;
                    break;
                }
        }
    }
    lastStops_ = stops_;
    textTo_ = ui.text().drawCount();
    return resumeAsked_;
}

void PauseMenu::note(const std::string& id, bool action, bool choice, bool arrow) { stops_.push_back({id, action, choice, arrow}); }

int PauseMenu::choiceStep(const std::string& id) const { return ui_ && ui_->focused(id) ? choiceStep_ : 0; }

// ------------------------------------------------------------------ the actions

bool PauseMenu::plate(const std::string& id, const PlateSpec& s, const Rect& r) {
    UIContext& ui = *ui_;
    const float pu = r.h <= 0.0f ? 1.0f : unitOf(r.h, s.big);
    cstyle::PlateEx p;
    p.plate = {"", "", s.icon, s.accent};
    p.plate.feature = s.feature;
    p.selected = s.selected;
    // The label and its second line are drawn here (in the room the plate keeps at its right), measured.
    p.rightW = std::max(10.0f * pu, r.w - (cstyle::plateLabelLeft() + cstyle::plateLabelRightPad(true)) * pu);
    p.drawRight = [&](const Rect& room, float k) {
        const float size = 21.0f * pu / ui.scale();
        const PlateLabel lab = plateLabel(ui, s.label, size, room.w);
        const float lh = lineHeight(ui, FontFace::Bold, lab.size) * 0.98f;
        const float sf = readable(ui, 13.0f * pu / ui.scale());
        // The help line on two lines rather than cut (the plate is as high as they need: plateHeight).
        const std::vector<std::string> subLines = s.drawSub || s.sub.empty() ? std::vector<std::string>{} : wrapped(ui, s.sub, FontFace::Body, sf, room.w, 2, false);
        const float subLineH = lineHeight(ui, FontFace::Body, sf);
        const float sh = s.drawSub ? s.subH : subLineH * static_cast<float>(subLines.size());
        const float block = lh * static_cast<float>(lab.lines.size()) + (sh > 0.0f ? 4.0f * pu + sh : 0.0f);
        float y = room.center().y - block * 0.5f;
        const Color ink = Color::lerp(kInk, Color::white(), k);
        for (const std::string& l : lab.lines) {
            ui.label(l, {room.x, y + lh * 0.5f}, lab.size, ink, Align::Left, FontFace::Bold, VAlign::Middle);
            y += lh;
        }
        if (sh <= 0.0f) return;
        y += 4.0f * pu;
        if (s.drawSub) {
            s.drawSub(Rect{room.x, y, room.w, sh}, k);
            return;
        }
        for (const std::string& l : subLines) {
            ui.label(l, {room.x, y + subLineH * 0.5f}, sf, s.subColor, Align::Left, FontFace::Body, VAlign::Middle);
            y += subLineH;
        }
    };
    const float appear = m_.reduced ? 1.0f : std::clamp((t_ - t0_ - 0.03f * static_cast<float>(stops_.size())) / 0.22f, 0.0f, 1.0f);
    return cstyle::plateButtonEx(ui, anims_, id, r, p, pu, appear, t_, dt_, m_);
}

float PauseMenu::unitOf(float h, bool big) const {
    // The plates' unit (screen pixels per plate pixel): REPRENDRE's label a little larger, never small text.
    (void)h;
    const float base = L_.plateH / 58.0f;
    return big ? base * 1.12f : base;
}

float PauseMenu::plateHeight(const std::string& label, const std::string& sub, bool big, float extraSub) {
    // The plate's own height, or more when its label takes two lines (measured as plate() draws it).
    UIContext& ui = *ui_;
    const float base = big ? L_.resumeH : (extraSub > 0.0f ? L_.choiceH : L_.plateH);
    const float pu = unitOf(base, big);
    const float w = plateWidth();
    const float room = std::max(10.0f * pu, w - (cstyle::plateLabelLeft() + cstyle::plateLabelRightPad(true)) * pu);
    const PlateLabel lab = plateLabel(ui, label, 21.0f * pu / ui.scale(), room);
    const float lh = lineHeight(ui, FontFace::Bold, lab.size) * 0.98f;
    const float sf = readable(ui, 13.0f * pu / ui.scale());
    const float sh = extraSub > 0.0f ? extraSub
                     : sub.empty()   ? 0.0f
                                     : lineHeight(ui, FontFace::Body, sf) * static_cast<float>(wrapped(ui, sub, FontFace::Body, sf, room, 2, false).size());
    const float block = lh * static_cast<float>(lab.lines.size()) + (sh > 0.0f ? 4.0f * pu + sh : 0.0f);
    return std::max(base, block + 18.0f * pu);
}

float PauseMenu::plateWidth() const {
    // The focused plate slides right and glows: its room kept inside the column.
    return std::max(1.0f, L_.actions.w - 24.0f * unitOf(L_.plateH, false));
}

bool PauseMenu::resume(const std::string& help) {
    note("resume", true);
    PlateSpec s;
    s.label = "Reprendre";
    s.sub = help;
    s.icon = "continue";
    s.accent = kGold;
    s.big = true;
    const float h = plateHeight(s.label, help, true);
    actionsY_ = L_.actions.y;
    const Rect r{L_.actions.x, actionsY_, plateWidth(), h};
    actionsY_ = r.bottom() + L_.gap;
    const bool act = plate("resume", s, r);
    if (act) resumeAsked_ = true;
    return act;
}

bool PauseMenu::restart(const std::string& help, const std::vector<std::string>& choices, int& choice) {
    UIContext& ui = *ui_;
    HudArt art(ui.r(), ui.app().resources());
    const bool hasChoice = choices.size() > 1;
    note("restart", true, hasChoice);
    if (hasChoice) {
        const int n = static_cast<int>(choices.size());
        choice = std::clamp(choice, 0, n - 1);
        if (choiceStep_ != 0 && ui.focused("restart")) {
            choice = (choice + choiceStep_ + n) % n;
            ui.app().resources().playSound("sounds/ui_move.wav", 0.5f);
        }
    }
    PlateSpec s;
    s.label = "Recommencer";
    s.sub = help;
    s.icon = "challenges";
    s.accent = kCyan;
    const float u = L_.unit;
    const float cfs = readable(ui, 16.5f);
    const float pillH = lineHeight(ui, FontFace::Bold, cfs) + 6.0f * u;
    if (hasChoice) {
        s.subH = pillH;
        s.drawSub = [&](const Rect& line, float) {
            // The choices side by side (the chosen one filled), each a click away; shortened together if they must.
            const float gap = 9.0f * u, padX = 12.0f * u;
            std::vector<std::string> shown;
            float total = 0.0f;
            for (const std::string& c : choices) {
                shown.push_back(i18n::keep(i18n::tr(c)));
                total += width(ui, shown.back(), FontFace::Bold, cfs) + 2.0f * padX;
            }
            total += gap * static_cast<float>(choices.size() - 1);
            const float each = total > line.w ? (line.w - gap * static_cast<float>(choices.size() - 1)) / static_cast<float>(choices.size()) : 0.0f;
            float x = line.x;
            for (size_t i = 0; i < shown.size(); ++i) {
                std::string t = shown[i];
                float w = width(ui, t, FontFace::Bold, cfs) + 2.0f * padX;
                if (each > 0.0f && w > each) {
                    t = i18n::keep(ui.elide(t, FontFace::Bold, cfs, std::max(0.0f, each - 2.0f * padX)));
                    w = each;
                }
                const Rect pr{x, line.center().y - pillH * 0.5f, w, pillH};
                const bool sel = static_cast<int>(i) == choice;
                if (sel) art.panel(pr, 4.0f * u, kCyan);
                else art.rim(pr, 4.0f * u, Color{58, 74, 114, 255}, std::max(1.0f, 1.5f * u));
                ui.label(t, pr.center(), cfs, sel ? Color{7, 16, 24, 255} : kDim, Align::Center, FontFace::Bold, VAlign::Middle);
                if (ui.mouseClick("restart_choice" + std::to_string(i), pr)) {
                    choice = static_cast<int>(i);
                    ui.setFocus("restart");
                }
                x += w + gap;
            }
        };
    }
    const float h = plateHeight(s.label, help, false, hasChoice ? pillH : 0.0f);
    const Rect r{L_.actions.x, actionsY_, plateWidth(), h};
    actionsY_ = r.bottom() + L_.gap;
    const bool act = plate("restart", s, r);
    return act || restartKey_;
}

bool PauseMenu::quit(const std::string& label, const std::string& armedLabel, const std::string& consequence) {
    UIContext& ui = *ui_;
    HudArt art(ui.r(), ui.app().resources());
    note("quit", true);
    PlateSpec s;
    s.label = armed_ && !armedLabel.empty() ? armedLabel : label;
    s.sub = consequence;
    s.icon = "quit";
    s.accent = kRed;
    s.selected = armed_;
    if (armed_) s.subColor = Color{255, 196, 196, 255};
    // Its height for the longer of its two labels: it never jumps when it is armed.
    float h = plateHeight(label, consequence, false);
    if (!armedLabel.empty()) h = std::max(h, plateHeight(armedLabel, consequence, false));
    const Rect r{L_.actions.x, std::max(actionsY_ + L_.gap, L_.actions.bottom() - h), plateWidth(), h};
    // Apart from the others: a line over it.
    const float u = L_.unit;
    art.flat({r.x, r.y - L_.gap, L_.actions.w - 24.0f * u, std::max(1.0f, u)}, 0.0f, kLine);
    quitTop_ = r.y - L_.gap;
    const bool act = plate("quit", s, r);
    if (!act) return false;
    if (armedLabel.empty() || armed_) {
        armed_ = false;
        return true;
    }
    armed_ = true;
    ui.app().resources().playSound("sounds/ui_confirm.wav", 0.4f);
    return false;
}

bool PauseMenu::invitation(const std::string& label, const std::string& sub) {
    PlateSpec s;
    s.label = label;
    s.sub = sub;
    s.icon = "coop";
    s.accent = kViolet;
    s.subColor = Color{214, 196, 255, 255};
    const float h = plateHeight(label, sub, false);
    // After the other actions, above QUITTER's line (measured: none when the column has no room left).
    if (quitTop_ <= 0.0f || actionsY_ + h > quitTop_ - L_.gap * 0.5f) return false;
    const auto quit = std::find_if(stops_.begin(), stops_.end(), [](const Stop& st) { return st.id == "quit"; });
    stops_.insert(quit, Stop{"invitation", true});
    const Rect r{L_.actions.x, actionsY_, plateWidth(), h};
    actionsY_ = r.bottom() + L_.gap;
    return plate("invitation", s, r);
}

// ------------------------------------------------------------------ the tab

float PauseMenu::room() const { return L_.content.bottom() - y_ - reserved_; }

Rect PauseMenu::take(float h) {
    if (h <= 0.0f || h > room() + 0.5f) return {};
    const Rect r{L_.content.x, y_, L_.content.w, h};
    y_ += h + L_.blockGap;
    return r;
}

void PauseMenu::reserveRows(int n, float extra) { reserved_ += static_cast<float>(std::max(0, n)) * (L_.rowH + 6.0f * L_.unit) + extra; }

int PauseMenu::chipLines(const std::vector<Chip>& list) const {
    // The same widths as chips() below (a chip wider than the line is shortened there: one line of its own).
    UIContext& ui = *ui_;
    if (list.empty()) return 0;
    const float u = L_.unit;
    const float vfs = readable(ui, 24.0f), lfs = readable(ui, 18.0f);
    const float h = std::max(51.0f * u - L_.k * 9.0f * u, lineHeight(ui, FontFace::Bold, vfs) + 10.0f * u);
    const float is = std::min(24.0f * u, h * 0.55f), padX = 15.0f * u, gapIn = 9.0f * u, gap = 12.0f * u;
    const float W = L_.content.w;
    int lines = 1;
    float x = 0.0f;
    for (const Chip& c : list) {
        const std::string label = i18n::keep(i18n::tr(c.label));
        i18n::Verbatim v;
        const float vw = width(ui, c.value, FontFace::Bold, vfs), lw = label.empty() ? 0.0f : width(ui, label, FontFace::Body, lfs);
        const float w = std::min(W, padX + is + gapIn + vw + (lw > 0.0f ? gapIn + lw : 0.0f) + padX);
        if (x > 0.0f && x + w > W) {
            x = 0.0f;
            ++lines;
        }
        x += w + gap;
    }
    return lines;
}

void PauseMenu::chips(const std::vector<Chip>& list) {
    UIContext& ui = *ui_;
    HudArt art(ui.r(), ui.app().resources());
    if (list.empty()) return;
    const float u = L_.unit;
    const float vfs = readable(ui, 24.0f), lfs = readable(ui, 18.0f);
    const float h = std::max(51.0f * u - L_.k * 9.0f * u, lineHeight(ui, FontFace::Bold, vfs) + 10.0f * u);
    const float is = std::min(24.0f * u, h * 0.55f), padX = 15.0f * u, gapIn = 9.0f * u, gap = 12.0f * u;
    const float W = L_.content.w;
    struct Placed {
        Rect r;
        std::string value, label;
    };
    std::vector<Placed> placed;
    float x = 0.0f, y = 0.0f;
    for (const Chip& c : list) {
        std::string value = c.value;
        std::string label = i18n::keep(i18n::tr(c.label));
        float vw, lw;
        {
            i18n::Verbatim v;
            vw = width(ui, value, FontFace::Bold, vfs);
            lw = label.empty() ? 0.0f : width(ui, label, FontFace::Body, lfs);
        }
        float w = padX + is + gapIn + vw + (lw > 0.0f ? gapIn + lw : 0.0f) + padX;
        if (w > W) {
            // Too wide alone: the value is shortened (the label kept).
            const float vr = std::max(0.0f, W - (padX * 2 + is + gapIn + (lw > 0.0f ? gapIn + lw : 0.0f)));
            i18n::Verbatim v;
            value = i18n::keep(ui.elide(value, FontFace::Bold, vfs, vr));
            vw = width(ui, value, FontFace::Bold, vfs);
            w = padX + is + gapIn + vw + (lw > 0.0f ? gapIn + lw : 0.0f) + padX;
        }
        if (x > 0.0f && x + w > W) {
            x = 0.0f;
            y += h + gap;
        }
        placed.push_back({Rect{x, y, std::min(w, W), h}, value, label});
        x += w + gap;
    }
    const Rect area = take(y + h);
    if (area.empty()) return;
    for (size_t i = 0; i < placed.size(); ++i) {
        const Chip& c = list[i];
        const Rect r = placed[i].r.translated({area.x, area.y});
        art.panel(r, 9.0f * u, Color{20, 30, 58, 180});
        art.rim(r, 9.0f * u, Color{255, 255, 255, 16}, std::max(1.0f, u));
        float cx = r.x + padX;
        ui.icon(kHudIcons, c.icon, 16, {cx, r.center().y - is * 0.5f, is, is}, c.iconColor);
        cx += is + gapIn;
        {
            i18n::Verbatim v;
            const Vec2 vs = ui.label(placed[i].value, {cx, r.center().y}, vfs, kInk, Align::Left, FontFace::Bold, VAlign::Middle);
            cx += vs.x + gapIn;
            if (!placed[i].label.empty()) ui.label(placed[i].label, {cx, r.center().y}, lfs, kDim, Align::Left, FontFace::Body, VAlign::Middle);
        }
    }
}

void PauseMenu::route(const Route& r) {
    UIContext& ui = *ui_;
    HudArt art(ui.r(), ui.app().resources());
    const float u = L_.unit;
    const float hfs = readable(ui, 18.0f), nfs = readable(ui, 16.5f);
    const float headH = lineHeight(ui, FontFace::Bold, hfs) + 6.0f * u;
    const float railH = 57.0f * u - L_.k * 9.0f * u;
    const Rect area = take(headH + railH);
    if (area.empty()) return;
    // « PARCOURS » and where the player is.
    const int m = static_cast<int>(r.checkpoints.size());
    const int pct = static_cast<int>(std::lround(std::clamp(r.at, 0.0f, 1.0f) * 100.0f));
    const std::string right = m > 0 ? "point de passage " + std::to_string(std::clamp(r.passed, 0, m)) + " sur " + std::to_string(m) + " · " +
                                          std::to_string(pct) + " %"
                                    : std::to_string(pct) + " % du parcours";
    const std::string title = i18n::keep(cstyle::upper(i18n::tr("Parcours")));
    const float tw = width(ui, title, FontFace::Bold, hfs);
    ui.label(title, {area.x, area.y + headH * 0.5f}, hfs, kDim, Align::Left, FontFace::Bold, VAlign::Middle);
    const float rroom = area.w - tw - 24.0f * u;
    if (rroom > 0.0f) {
        const float f = ui.fitFont(right, FontFace::Body, hfs, rroom, 0.85f);
        ui.label(ui.elide(right, FontFace::Body, f, rroom), {area.right(), area.y + headH * 0.5f}, f, kDim, Align::Right, FontFace::Body, VAlign::Middle);
    }
    // The rail, its checkpoints (numbered while the numbers do not touch), where the player is.
    const float x0 = area.x + 18.0f * u, x1 = area.right() - 18.0f * u;
    const float ly = area.y + headH + railH * 0.36f;
    const float lt = 4.5f * u;
    auto X = [&](float f) { return x0 + (x1 - x0) * std::clamp(f, 0.0f, 1.0f); };
    art.panel({x0, ly - lt * 0.5f, x1 - x0, lt}, lt * 0.5f, Color{36, 48, 78, 255});
    art.panel({x0, ly - lt * 0.5f, std::max(lt, X(r.at) - x0), lt}, lt * 0.5f, kCyan);
    float lastRight = -1e9f;
    const float numY = ly + railH * 0.42f;
    for (int i = 0; i < m; ++i) {
        const float cx = X(r.checkpoints[static_cast<size_t>(i)]);
        const bool ok = i < r.passed;
        art.flat({cx - 1.5f * u, ly - 13.5f * u, 3.0f * u, 27.0f * u}, 0.0f, ok ? kGreen : Color{70, 85, 124, 255});
        const std::string num = std::to_string(i + 1);
        const float nw = width(ui, num, FontFace::Body, nfs);
        if (cx - nw * 0.5f > lastRight + 6.0f * u && cx + nw * 0.5f <= area.right() && cx - nw * 0.5f >= area.x) {
            ui.label(num, {cx, numY}, nfs, ok ? kGreen : kDim, Align::Center, FontFace::Body, VAlign::Middle);
            lastRight = cx + nw * 0.5f;
        }
    }
    const Vec2 you{X(r.at), ly};
    art.dot(you, 13.5f * u, kCyan);
    art.dot(you, 9.0f * u, Color{6, 18, 28, 255});
    if (!m_.reduced) ui.r().drawGlow(you, 24.0f * u, kCyan.withAlpha(90));
}

float PauseMenu::sectionHeight() {
    UIContext& ui = *ui_;
    return std::max(39.0f * L_.unit, lineHeight(ui, FontFace::Bold, readable(ui, 16.5f)) + 14.0f * L_.unit);
}

bool PauseMenu::section(const std::string& title, const std::string& right, const std::string& id, const std::string& button, const std::string& feature) {
    UIContext& ui = *ui_;
    HudArt art(ui.r(), ui.app().resources());
    const float u = L_.unit;
    const float hfs = readable(ui, 18.0f);
    const float bfs = readable(ui, 16.5f);
    const float h = sectionHeight();
    if (!id.empty()) reserved_ = std::max(0.0f, reserved_ - h - L_.blockGap);  // its own room was kept
    const Rect area = take(h);
    if (area.empty()) return false;
    float roomRight = area.right();
    bool pressed = false;
    if (!button.empty()) {
        note(id, false);
        const std::string b = i18n::keep(cstyle::upper(i18n::tr(button)));
        const float bw = std::min(area.w * 0.6f, width(ui, b, FontFace::Bold, bfs) + 30.0f * u);
        const Rect br{area.right() - bw, area.y + 3.0f * u, bw, h - 6.0f * u};
        pressed = ui.hotspot(id, br);
        const float k = anims_.step("sec/" + id, ui.focused(id), dt_, 12.0f);
        art.panel(br, 6.0f * u, Color::lerp(Color{18, 28, 56, 255}, Color{30, 70, 104, 255}, k));
        art.rim(br, 6.0f * u, Color::lerp(Color{58, 74, 114, 255}, kCyan, k), std::max(1.0f, 1.5f * u));
        ui.label(i18n::keep(ui.elide(b, FontFace::Bold, bfs, bw - 20.0f * u)), br.center(), bfs, Color::lerp(kInk, Color::white(), k), Align::Center,
                 FontFace::Bold, VAlign::Middle);
        roomRight = br.x - 12.0f * u;
        if (!feature.empty() && ui.newBadge(id, br, feature, false, true)) {
            const float pw = ui.newPillWidth(true);
            if (roomRight - pw > area.x + 60.0f * u) {
                ui.drawNewPill(roomRight, br.center().y, true);
                roomRight -= pw + 12.0f * u;
            }
        }
    }
    if (roomRight - area.x < 20.0f * u) return pressed;
    const std::string t = i18n::keep(cstyle::upper(i18n::tr(title)));
    const float tf = ui.fitFont(t, FontFace::Bold, hfs, roomRight - area.x, 0.8f);
    const std::string ts = i18n::keep(ui.elide(t, FontFace::Bold, tf, roomRight - area.x));
    const Vec2 sz = ui.label(ts, {area.x, area.center().y}, tf, kDim, Align::Left, FontFace::Bold, VAlign::Middle);
    if (!right.empty()) {
        const float rw = width(ui, right, FontFace::Body, hfs);
        if (area.x + sz.x + 15.0f * u + rw <= roomRight)
            ui.label(right, {area.x + sz.x + 15.0f * u, area.center().y}, hfs, kDim, Align::Left, FontFace::Body, VAlign::Middle);
    }
    return pressed;
}

void PauseMenu::text(const std::string& t, int maxLines, bool verbatim) {
    UIContext& ui = *ui_;
    const float fs = readable(ui, 18.0f);
    const std::vector<std::string> lines = wrapped(ui, t, FontFace::Body, fs, L_.content.w, maxLines, verbatim);
    if (lines.empty()) return;
    const float lh = lineHeight(ui, FontFace::Body, fs);
    const Rect area = take(lh * static_cast<float>(lines.size()));
    if (area.empty()) return;
    float y = area.y;
    for (const std::string& l : lines) {
        ui.label(l, {area.x, y + lh * 0.5f}, fs, kDim, Align::Left, FontFace::Body, VAlign::Middle);
        y += lh;
    }
}

Rect PauseMenu::rowRect() {
    const float h = L_.rowH;
    if (y_ + h > L_.content.bottom() + 0.5f) return {};
    const Rect r{L_.content.x, y_, L_.content.w, h};
    y_ += h + 6.0f * L_.unit;
    reserved_ = std::max(0.0f, reserved_ - (h + 6.0f * L_.unit));
    return r;
}

float PauseMenu::switchWidth(bool unranked) {
    UIContext& ui = *ui_;
    const float u = L_.unit, sfs = readable(ui, 16.5f);
    auto word = [](const char* french) { return i18n::keep(cstyle::upper(i18n::tr(french))); };
    float w = std::max(width(ui, word("\x1F" "interrupteur|Activé"), FontFace::Bold, sfs), width(ui, word("\x1F" "interrupteur|Désactivé"), FontFace::Bold, sfs));
    if (unranked) w = std::max(w, width(ui, word("non classé"), FontFace::Bold, sfs));
    return w + 12.0f * u + 57.0f * u;
}

void PauseMenu::drawSwitch(const Rect& r, bool on, bool unranked, Color c) {
    // The state's word (« NON CLASSÉ » under « ACTIVÉ ») against the switch, at the right of `r`.
    UIContext& ui = *ui_;
    HudArt art(ui.r(), ui.app().resources());
    const float u = L_.unit, sfs = readable(ui, 16.5f);
    auto word = [](const char* french) { return i18n::keep(cstyle::upper(i18n::tr(french))); };
    const Rect track{r.right() - 57.0f * u, r.center().y - 15.0f * u, 57.0f * u, 30.0f * u};
    art.panel(track, track.h * 0.5f, on ? c.withAlpha(215) : Color{40, 50, 74, 255});
    art.dot({on ? track.right() - track.h * 0.5f : track.x + track.h * 0.5f, track.center().y}, track.h * 0.36f, Color::white());
    const float tx = track.x - 12.0f * u;
    const float lh = lineHeight(ui, FontFace::Bold, sfs) * 0.95f;
    if (on && unranked && 2.0f * lh <= r.h) {
        ui.label(word("\x1F" "interrupteur|Activé"), {tx, r.center().y - lh * 0.5f}, sfs, c, Align::Right, FontFace::Bold, VAlign::Middle);
        ui.label(word("non classé"), {tx, r.center().y + lh * 0.5f}, sfs, kAmber, Align::Right, FontFace::Bold, VAlign::Middle);
    } else {
        ui.label(word(on ? "\x1F" "interrupteur|Activé" : "\x1F" "interrupteur|Désactivé"), {tx, r.center().y}, sfs, on ? c : Color{140, 152, 186, 255},
                 Align::Right, FontFace::Bold, VAlign::Middle);
    }
}

bool PauseMenu::rowFrame(const Row& r, const Rect& rect, float rightW, float& k, Rect& text) {
    UIContext& ui = *ui_;
    HudArt art(ui.r(), ui.app().resources());
    const float u = L_.unit;
    const bool act = ui.hotspot(r.id, rect);
    k = anims_.step("row/" + r.id, ui.focused(r.id), dt_, 12.0f);
    if (k > 0.01f) {
        art.panel(rect, 9.0f * u, kCyan.withAlphaF(0.10f * k));
        art.rim(rect, 9.0f * u, kCyan.withAlphaF(0.45f * k), std::max(1.0f, 1.5f * u));
    }
    const float is = std::min(30.0f * u, rect.h * 0.6f);
    cstyle::menuIcon(ui, r.icon, {rect.x + 18.0f * u, rect.center().y - is * 0.5f, is, is}, 0.0f, r.accent);
    const float x0 = rect.x + 18.0f * u + is + 18.0f * u;
    text = {x0, rect.y, std::max(0.0f, rect.right() - 18.0f * u - rightW - (rightW > 0.0f ? 18.0f * u : 0.0f) - x0), rect.h};
    if (text.w < 20.0f * u) return act;  // no room for words (never the case at the sizes of the layout)
    const float tfs = readable(ui, 22.5f), dfs = readable(ui, 18.0f);
    const float th = lineHeight(ui, FontFace::Bold, tfs), dh = r.desc.empty() ? 0.0f : lineHeight(ui, FontFace::Body, dfs);
    const float top = rect.center().y - (th + dh * 0.95f) * 0.5f;
    ui.label(ui.elide(r.title, FontFace::Bold, tfs, text.w), {text.x, top + th * 0.5f}, tfs, Color::lerp(kInk, Color::white(), k), Align::Left,
             FontFace::Bold, VAlign::Middle);
    if (!r.desc.empty()) {
        std::optional<i18n::Verbatim> v;
        if (r.descVerbatim) v.emplace();
        ui.label(ui.elide(r.desc, FontFace::Body, dfs, text.w), {text.x, top + th + dh * 0.95f * 0.5f}, dfs, kDim, Align::Left, FontFace::Body,
                 VAlign::Middle);
    }
    return act;
}

bool PauseMenu::row(const Row& r) {
    UIContext& ui = *ui_;
    const Rect rect = rowRect();
    if (rect.empty()) return false;
    note(r.id, false);
    const float u = L_.unit;
    const float afs = readable(ui, 27.0f);
    const float aw = width(ui, "›", FontFace::Bold, afs);
    const bool isNew = !r.feature.empty() && ui.isNew(r.feature);
    const float pw = isNew ? ui.newPillWidth(true) + 12.0f * u : 0.0f;
    float k = 0.0f;
    Rect text;
    const bool act = rowFrame(r, rect, aw + pw, k, text);
    const float right = rect.right() - 18.0f * u;
    ui.label("›", {right, rect.center().y}, afs, Color::lerp(kDim, kCyan, k), Align::Right, FontFace::Bold, VAlign::Middle);
    if (isNew && ui.newBadge(r.id, rect, r.feature, false, true)) ui.drawNewPill(right - aw - 12.0f * u, rect.center().y, true);
    return act;
}

bool PauseMenu::switchRow(const Row& r, bool on, bool unranked, bool* arrow) {
    UIContext& ui = *ui_;
    HudArt art(ui.r(), ui.app().resources());
    const Rect rect = rowRect();
    if (rect.empty()) return false;
    note(r.id, false, false, arrow != nullptr);
    const float u = L_.unit;
    const float sw = switchWidth(unranked);
    const float abw = arrow ? 42.0f * u : 0.0f;
    const float abGap = arrow ? 12.0f * u : 0.0f;
    float k = 0.0f;
    Rect text;
    bool act = rowFrame(r, rect, sw + abGap + abw, k, text);
    const float right = rect.right() - 18.0f * u;
    drawSwitch({right - abw - abGap - sw, rect.y, sw, rect.h}, on, unranked, r.accent);
    if (arrow) {
        // Its « › »: the screen that goes with the setting (→ on the row, or a click here; the row's click is the switch).
        const Rect ab{right - abw, rect.center().y - std::min(rect.h - 8.0f * u, 48.0f * u) * 0.5f, abw, std::min(rect.h - 8.0f * u, 48.0f * u)};
        bool over = false;
        if (ui.mouseClick(r.id + "_hud", ab, &over)) {
            *arrow = true;
            act = false;
        }
        if (arrowFor_ == r.id) *arrow = true;
        const float hot = std::max(over ? 1.0f : 0.0f, k);
        art.panel(ab, 6.0f * u, Color::lerp(Color{22, 36, 74, 235}, Color{30, 70, 104, 245}, hot));
        art.rim(ab, 6.0f * u, Color::lerp(Color{44, 58, 104, 255}, kCyan, hot), std::max(1.0f, 1.5f * u));
        ui.label("›", ab.center(), readable(ui, 27.0f), Color::lerp(Color{140, 152, 186, 255}, Color::white(), hot), Align::Center, FontFace::Bold,
                 VAlign::Middle);
    }
    return act;
}

void PauseMenu::members(const std::vector<Member>& list) {
    UIContext& ui = *ui_;
    HudArt art(ui.r(), ui.app().resources());
    if (list.empty()) return;
    const float u = L_.unit;
    const float nfs = readable(ui, 21.0f), wfs = readable(ui, 16.5f), tfs = readable(ui, 15.0f);
    const float lineH = std::max(54.0f * u - L_.k * 8.0f * u, lineHeight(ui, FontFace::Bold, nfs) + lineHeight(ui, FontFace::Body, wfs) + 6.0f * u);
    const float gap = 9.0f * u;
    // As many lines as fit; the others counted on a last one.
    const float moreH = lineHeight(ui, FontFace::Body, wfs) + 4.0f * u;
    int shown = static_cast<int>(list.size());
    auto need = [&](int n, bool more) { return static_cast<float>(n) * lineH + static_cast<float>(std::max(0, n - 1)) * gap + (more ? gap + moreH : 0.0f); };
    while (shown > 0 && need(shown, shown < static_cast<int>(list.size())) > room() + 0.5f) --shown;
    const bool more = shown < static_cast<int>(list.size());
    const Rect area = take(need(shown, more));
    if (area.empty()) return;
    float y = area.y;
    for (int i = 0; i < shown; ++i) {
        const Member& m = list[static_cast<size_t>(i)];
        const Rect r{area.x, y, area.w, lineH};
        y += lineH + gap;
        art.panel(r, 9.0f * u, Color{20, 30, 58, 160});
        const float av = std::min(39.0f * u, lineH - 12.0f * u);
        const Vec2 c{r.x + 15.0f * u + av * 0.5f, r.center().y};
        art.dot(c, av * 0.5f, m.color);
        {
            // The name's first letter in the disc (a player's words).
            i18n::Verbatim v;
            size_t n = 1;
            while (n < m.name.size() && (static_cast<unsigned char>(m.name[n]) & 0xC0) == 0x80) ++n;
            const std::string initial = m.name.empty() ? std::string("?") : cstyle::upper(m.name.substr(0, n));
            ui.label(initial, c, readable(ui, 18.0f), Color{6, 16, 24, 255}, Align::Center, FontFace::Bold, VAlign::Middle);
        }
        // At the right: « À TERRE », else the hearts (as a number when they do not fit).
        float right = r.right() - 15.0f * u;
        float tail = 0.0f;
        if (m.down) {
            const std::string t = i18n::keep(cstyle::upper(i18n::tr("À terre")));
            const float tw = width(ui, t, FontFace::Bold, tfs) + 15.0f * u;
            const float th = lineHeight(ui, FontFace::Bold, tfs) + 6.0f * u;
            const Rect tag{right - tw, r.center().y - th * 0.5f, tw, th};
            art.panel(tag, 4.5f * u, kRed);
            ui.label(t, tag.center(), tfs, Color{28, 6, 6, 255}, Align::Center, FontFace::Bold, VAlign::Middle);
            tail = tw;
        } else if (m.hearts >= 0 && m.maxHearts > 0) {
            const float hs = 21.0f * u;
            const float hw = static_cast<float>(m.maxHearts) * (hs + 3.0f * u);
            if (hw <= r.w * 0.35f) {
                for (int k = 0; k < m.maxHearts; ++k)
                    ui.icon(kHudIcons, k < m.hearts ? 0 : 1, 16, {right - hw + static_cast<float>(k) * (hs + 3.0f * u), r.center().y - hs * 0.5f, hs, hs});
                tail = hw;
            } else {
                const std::string t = std::to_string(m.hearts) + " / " + std::to_string(m.maxHearts);
                const float tw = width(ui, t, FontFace::Bold, wfs);
                ui.icon(kHudIcons, 0, 16, {right - tw - hs - 6.0f * u, r.center().y - hs * 0.5f, hs, hs});
                ui.label(t, {right, r.center().y}, wfs, kInk, Align::Right, FontFace::Bold, VAlign::Middle);
                tail = tw + hs + 6.0f * u;
            }
        }
        const float x0 = c.x + av * 0.5f + 15.0f * u;
        const float tw = right - tail - 15.0f * u - x0;
        if (tw < 20.0f * u) continue;
        const float nh = lineHeight(ui, FontFace::Bold, nfs), wh = m.where.empty() ? 0.0f : lineHeight(ui, FontFace::Body, wfs);
        const float top = r.center().y - (nh + wh) * 0.5f;
        {
            i18n::Verbatim v;
            ui.label(ui.elide(m.name, FontFace::Bold, nfs, tw), {x0, top + nh * 0.5f}, nfs, kInk, Align::Left, FontFace::Bold, VAlign::Middle);
        }
        if (!m.where.empty()) {
            std::optional<i18n::Verbatim> v;
            if (m.whereVerbatim) v.emplace();
            ui.label(ui.elide(m.where, FontFace::Body, wfs, tw), {x0, top + nh + wh * 0.5f}, wfs, kDim, Align::Left, FontFace::Body, VAlign::Middle);
        }
    }
    if (more) {
        const int rest = static_cast<int>(list.size()) - shown;
        const std::string t = "+ " + std::to_string(rest) + (rest > 1 ? " autres joueurs" : " autre joueur");
        ui.label(ui.elide(t, FontFace::Body, wfs, area.w), {area.x, y + moreH * 0.5f}, wfs, kDim, Align::Left, FontFace::Body, VAlign::Middle);
    }
}

}  // namespace cosmic
