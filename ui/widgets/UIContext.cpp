#include "ui/widgets/UIContext.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

#include "engine/rendering/HudArt.h"
#include "engine/core/Application.h"
#include "engine/core/I18n.h"

namespace cosmic {

namespace {
WidgetId fnv(const std::string& s, WidgetId seed = 2166136261u) {
    WidgetId h = seed;
    for (unsigned char c : s) {
        h ^= c;
        h *= 16777619u;
    }
    return h ? h : 1;
}
}  // namespace

Renderer& UIContext::r() { return app_->renderer(); }
TextRenderer& UIContext::text() { return app_->text(); }
InputManager& UIContext::input() { return app_->input(); }
float UIContext::screenW() const { return static_cast<float>(app_->renderer().width()); }
float UIContext::screenH() const { return static_cast<float>(app_->renderer().height()); }

WidgetId UIContext::id(const std::string& name) const {
    WidgetId h = 2166136261u;
    for (const auto& s : idStack_) h = fnv(s + "/", h);
    return fnv(name, h);
}

void UIContext::pushId(const std::string& name) { idStack_.push_back(name); }
void UIContext::popId() {
    if (!idStack_.empty()) idStack_.pop_back();
}

void UIContext::begin(Application& app, float dt) {
    app_ = &app;
    if (app.frameIndex() == frame_) return;
    frame_ = app.frameIndex();
    // A list left open by the previous frame (a screen that changed in the middle of it)
    // must not keep the whole screen clipped: it is closed here.
    while (!scrollStack_.empty()) {
        scrollStack_.pop_back();
        r().popClip();
    }
    ended_ = false;
    pillsDrawn_ = 0;
    dt_ = dt;
    time_ += dt;
    scale_ = std::max(0.5f, std::min(screenW() / 1920.0f, screenH() / 1080.0f));
    focusables_.clear();
    wheelClaimed_.swap(wheelClaims_);  // 2.77.1: the previous frame's claims of the wheel
    wheelClaims_.clear();
    focusSeen_ = false;
    changed_ = false;
    navConsumedH_ = false;
    navConsumedV_ = false;
    editingSeen_ = false;
    InputManager& in = app.input();
    if (in.mouseMovedThisFrame() || in.mousePressed(SDL_BUTTON_LEFT) || in.wheel() != 0.0f) pointerMode_ = true;
    if (in.anyMenuInput()) pointerMode_ = false;
    // Not tied to acceptsInput() here: the frame often begins in a covered scene (the run under the pause, its
    // sceneInput false), which would take Entrée / A from the overlay above it. A covered scene never uses it:
    // interact() refuses every input while !acceptsInput().
    // A text field being typed in is left with the gamepad's A or B (Entrée, Échap, Tab or a click were the only ways
    // out: a gamepad alone stayed locked in it). That press does nothing else: the field is not entered again, the
    // dialog behind is not closed.
    padLeftEdit_ = false;
    padLeavesText_ = padLeavesTextAsked_;
    padLeavesTextAsked_ = false;
    if (padLeavesText_ && editing_ != 0 && app.frameIndex() != editStartFrame_ && (in.padPressed(Action::MenuConfirm) || in.padPressed(Action::MenuBack))) {
        stopEditing();
        padLeftEdit_ = true;
    }
    confirm_ = editing_ == 0 && !padLeftEdit_ && in.menuPressed(Action::MenuConfirm);
    if (!in.mouseDown(SDL_BUTTON_LEFT) && !in.mouseReleased(SDL_BUTTON_LEFT)) active_ = 0;
    if (!in.mouseDown(SDL_BUTTON_LEFT)) scrollDrag_ = 0;
    if (focus_ != lastFocus_) {  // a new focus: its scroll region follows it once
        lastFocus_ = focus_;
        followedFocus_ = 0;
    }
}

bool UIContext::backPressed() const {
    return acceptsInput() && editing_ == 0 && !padLeftEdit_ && app_->input().menuPressed(Action::MenuBack) && !app_->input().capturing();
}

float UIContext::newPillFont(bool small) const {
    // Pixels on screen: never under 11.5 (the font loses its spaces under that).
    return std::max(11.5f, (small ? 10.5f : 12.0f) * scale_);
}

float UIContext::newPillWidth(bool small) {
    return text().measure("NOUVEAU", FontFace::Bold, newPillFont(small)).x + (small ? std::max(8.0f, s(10)) : s(14));
}

float UIContext::newPillHeight(bool small) const {
    const float px = newPillFont(small);
    return small ? std::max(s(15), px + 3.0f) : std::max(s(18), px + 4.0f);
}

Rect UIContext::drawNewPillIn(Vec2 c, float maxW) {
    HudArt art(r(), app_->resources());
    const float h = newPillHeight(true);
    const float w = std::min(newPillWidth(true), std::max(h, maxW));
    if (w >= newPillWidth(true) - 0.5f) return drawNewPill(c.x + w * 0.5f, c.y, true);
    ++pillsDrawn_;
    const Rect pill{c.x - w * 0.5f, c.y - h * 0.5f, w, h};
    const float pulse = 0.75f + 0.25f * std::sin(time_ * 4.0f);
    r().drawGlow(pill.center(), pill.w * 0.6f, Color{255, 196, 70, static_cast<uint8_t>(90 * pulse)});
    art.panel(pill, h * 0.5f, Color{255, 196, 70, 255});
    art.rim(pill, h * 0.5f, Color{120, 60, 0, 200}, std::max(1.0f, s(1.0f)));
    // Narrower than usual: the word fitted to it (no space in it, a smaller size stays readable).
    const float f = fitFont("NOUVEAU", FontFace::Bold, newPillFont(true) / scale_, w - std::max(4.0f, h * 0.35f), 0.5f);
    label("NOUVEAU", pill.center(), f, Color{40, 20, 0, 255}, Align::Center, FontFace::Bold, VAlign::Middle);
    return pill;
}

Rect UIContext::drawNewPill(float right, float y, bool small) {
    HudArt art(r(), app_->resources());
    ++pillsDrawn_;
    const float px = newPillFont(small), h = newPillHeight(small), w = newPillWidth(small);
    Rect pill{right - w, y - h * 0.5f, w, h};
    float pulse = 0.75f + 0.25f * std::sin(time_ * 4.0f);
    r().drawGlow(pill.center(), pill.w * 0.6f, Color{255, 196, 70, static_cast<uint8_t>(90 * pulse)});
    art.panel(pill, h * 0.5f, Color{255, 196, 70, 255});
    art.rim(pill, h * 0.5f, Color{120, 60, 0, 200}, std::max(1.0f, s(1.0f)));
    label("NOUVEAU", pill.center(), px / scale_, Color{40, 20, 0, 255}, Align::Center, FontFace::Bold, VAlign::Middle);
    return pill;
}

bool UIContext::newBadge(const std::string& name, const Rect& rc, const std::string& feature, bool drawPill, bool small) {
    if (!isNew(feature)) return false;
    WidgetId wid = id(name);
    BadgeState& st = badgeArmed_[wid];
    // Not drawn on the previous frame (a screen opened again, a list scrolled back): first sight.
    if (st.frame + 1 < frame_) st.armed = 0;
    st.frame = frame_;
    bool focusedNow = focus_ == wid;
    if (st.armed == 0) st.armed = focusedNow ? 2 : 1;
    else if (!focusedNow) st.armed = 1;
    bool clicked = false;
    if (acceptsInput()) {
        InputManager& in = app_->input();
        clicked = (mouseOver(rc) && in.mousePressed(SDL_BUTTON_LEFT)) || (focusedNow && in.menuPressed(Action::MenuConfirm));
    }
    if ((focusedNow && st.armed == 1) || clicked) {
        st.armed = 2;  // once per focus
        if (featureSeen) featureSeen(feature);
        // A novelty goes; a parent stays while something under it is still new.
        if (!isNew(feature)) return false;
    }
    if (!drawPill || clippedOut(rc)) return true;
    // On the top edge, at the right: over the frame, never over the widget's text.
    drawNewPill(rc.right() - s(6), rc.y, small);
    return true;
}

bool UIContext::mouseOver(const Rect& rc) const {
    Vec2 m = app_->input().mousePos();
    if (!rc.contains(m)) return false;
    if (!scrollStack_.empty() && !scrollStack_.back().view.contains(m)) return false;
    return true;
}

bool UIContext::mouseClicked(const Rect& rc) const {
    return acceptsInput() && mouseOver(rc) && app_->input().mousePressed(SDL_BUTTON_LEFT);
}

void UIContext::registerFocusable(WidgetId wid, const Rect& rc) {
    if (!acceptsInput()) return;
    Rect vis = rc;
    if (!scrollStack_.empty()) {
        // Focusable even if scrolled out; the scroll follows the focus when it moves (keys,
        // gamepad, a screen opening on an item), once: a list scrolled with the wheel or its
        // bar (2.39) is not brought back to the focus afterwards.
        if (focus_ == wid && focus_ != followedFocus_) {
            if (!scrollStack_.back().view.containsRect(rc)) scrollToFocus_ = wid;
            else followedFocus_ = wid;
        }
    }
    focusables_.push_back({wid, vis});
    if (wid == focus_) focusSeen_ = true;
}

bool UIContext::clippedOut(const Rect& rc) const {
    if (scrollStack_.empty()) return false;
    return !scrollStack_.back().view.intersects(rc);
}

float UIContext::anim(WidgetId wid, bool on, float speed) {
    float& a = anims_[wid];
    a = approach(a, on ? 1.0f : 0.0f, dt_ * speed);
    return a;
}

bool UIContext::interact(WidgetId wid, const Rect& rc, bool* hoveredOut) {
    registerFocusable(wid, rc);
    if (!acceptsInput()) {
        if (hoveredOut) *hoveredOut = false;
        return false;
    }
    InputManager& in = app_->input();
    // While a text is typed in, nothing else is pointed at — but a press takes its widget (and ends the typing): the
    // click is not lost on a widget drawn before the field, as it never was on one drawn after it.
    bool hovered = mouseOver(rc) && (editing_ == 0 || in.mousePressed(SDL_BUTTON_LEFT));
    // 2.84: a focus taken here (pointed at, clicked) is a focus seen this frame: the widget was registered just
    // above, before it had the focus, and end() dropped a focus it had not seen (no widget had it any more once
    // the mouse stopped: the Cosmic plates and diamonds, lit by the focus alone, went out ~0.1 s after a hover).
    if (hovered && pointerMode_ && in.mouseMovedThisFrame()) {
        focus_ = wid;
        focusSeen_ = true;
    }
    if (hoveredOut) *hoveredOut = hovered;
    bool clicked = false;
    if (hovered && in.mousePressed(SDL_BUTTON_LEFT)) {
        active_ = wid;
        focus_ = wid;
        focusSeen_ = true;
    }
    if (active_ == wid && in.mouseReleased(SDL_BUTTON_LEFT) && hovered) clicked = true;
    if (focus_ == wid && confirm_) {
        clicked = true;
        confirm_ = false;
    }
    return clicked;
}

void UIContext::end() {
    // 2.113: a scene drawn under another one (the pause under its « Fantômes » window, its « Touches de ce niveau »…)
    // never ends the frame: the scene on top does. Ending here dropped the focus the window above had given (its
    // widgets are drawn after) at every frame: no keyboard nor gamepad in those windows.
    if (ended_ || !sceneInput) return;
    ended_ = true;
    InputManager& in = app_->input();
    if (!focusSeen_) focus_ = 0;
    // 2.162.1: the field being edited was not drawn (another object selected, its panel closed): its edit ends, or
    // every button and shortcut stayed deaf until that field came back.
    if (editing_ != 0 && !editingSeen_) stopEditing();
    if (editing_ != 0 || !acceptsInput() || focusables_.empty()) return;
    Vec2 dir;
    if (in.menuPressed(Action::MenuUp) && !navConsumedV_) dir = {0, -1};
    else if (in.menuPressed(Action::MenuDown) && !navConsumedV_) dir = {0, 1};
    else if (in.menuPressed(Action::MenuLeft) && !navConsumedH_) dir = {-1, 0};
    else if (in.menuPressed(Action::MenuRight) && !navConsumedH_) dir = {1, 0};
    if (dir.lengthSq() == 0.0f) return;
    if (focus_ == 0) {
        focus_ = focusables_.front().id;
        return;
    }
    Rect cur;
    for (const auto& f : focusables_)
        if (f.id == focus_) cur = f.rect;
    Vec2 c = cur.center();
    WidgetId best = 0;
    float bestScore = 1e30f;
    for (const auto& f : focusables_) {
        if (f.id == focus_) continue;
        Vec2 d = f.rect.center() - c;
        float primary = d.dot(dir);
        if (primary <= 1.0f) continue;
        float ortho = std::abs(dir.x != 0 ? d.y : d.x);
        // Overlapping on the orthogonal axis counts as aligned.
        bool aligned = dir.x != 0 ? (f.rect.y < cur.bottom() && f.rect.bottom() > cur.y)
                                  : (f.rect.x < cur.right() && f.rect.right() > cur.x);
        float score = primary + (aligned ? 0.0f : ortho * 2.5f + 200.0f);
        if (score < bestScore) {
            bestScore = score;
            best = f.id;
        }
    }
    if (best == 0 && dir.y != 0) {
        // Wrap around vertically.
        const Focusable* pick = nullptr;
        for (const auto& f : focusables_) {
            if (!pick) pick = &f;
            if (dir.y > 0 ? f.rect.y < pick->rect.y : f.rect.y > pick->rect.y) pick = &f;
        }
        if (pick) best = pick->id;
    }
    if (best) {
        focus_ = best;
        app_->resources().playSound("sounds/ui_move.wav", 0.5f);
    }
}

// ================================================================ drawing

void UIContext::shadow(const Rect& rc, float radius, float depth) {
    HudArt art(r(), app_->resources());
    Renderer& rr = r();
    for (int i = 3; i >= 1; --i) {  // three soft layers, lower than the piece: it floats above the scene
        const float g = depth * static_cast<float>(i) / 3.0f;
        art.flat({rc.x - g * 0.4f, rc.y + g * 0.45f, rc.w + g * 0.8f, rc.h + g * 0.55f}, radius + g * 0.5f, Color{0, 2, 8, 26});
    }
}

void UIContext::dim(Color c) {
    HudArt art(r(), app_->resources());
    if (dimFrame_ != frame_ && dimFrame_ + 1 != frame_) dimStart_ = time_;  // a dialog that just opened
    dimFrame_ = frame_;
    const float k = std::clamp((time_ - dimStart_) / 0.16f, 0.0f, 1.0f), e = 1.0f - (1.0f - k) * (1.0f - k);
    Renderer& rr = r();
    const float w = screenW(), h = screenH(), v = std::min(w, h) * 0.22f;
    art.flat({0, 0, w, h}, 0.0f, c.withAlphaF(c.a / 255.0f * e));
    // The edges darker: the eye goes to the dialog in the middle.
    const Color edge{0, 0, 4, static_cast<uint8_t>(80.0f * e)}, none{0, 0, 4, 0};
    art.gradientV({0, 0, w, v}, edge, none);
    art.gradientV({0, h - v, w, v}, none, edge);
    art.gradientH({0, 0, v, h}, edge, none);
    art.gradientH({w - v, 0, v, h}, none, edge);
}

void UIContext::panel(const Rect& rc, bool highlight, float radius) {
    HudArt art(r(), app_->resources());
    Renderer& rr = r();
    float rad = s(radius);
    shadow(rc, rad, s(highlight ? 18.0f : 10.0f));
    art.panelGradient(rc, rad, theme_.panelLight, theme_.panel);
    // 2.159: glass: a light fading down from the top edge, and a lit line along that edge.
    art.sheen({rc.x + s(1), rc.y + s(1), rc.w - s(2), std::min(rc.h * 0.4f, s(90))}, rad, Color{190, 230, 255, 16}, Color{190, 230, 255, 0});
    const float lw = std::max(1.0f, s(1.0f)), half = rc.w * 0.5f - rad;
    if (half > 0.0f) {
        const Color lit = theme_.accent.withAlpha(highlight ? 150 : 90), none = theme_.accent.withAlpha(0);
        art.gradientH({rc.x + rad, rc.y, half, lw}, none, lit);
        art.gradientH({rc.center().x, rc.y, half, lw}, lit, none);
    }
    art.rim(rc, rad, highlight ? theme_.accent.withAlpha(150) : theme_.border, std::max(1.0f, s(1.5f)));
}

float UIContext::fitFont(const std::string& t, FontFace face, float size, float room, float minScale) {
    if (room <= 0.0f || t.empty()) return size;
    float tw = text().measure(t, face, s(size)).x;
    if (tw <= room) return size;
    const float least = size * minScale;
    float fs = size * std::max(minScale, room / tw);
    // Glyphs are rasterised at whole pixel sizes: the width does not shrink exactly in
    // proportion. A few small steps more make sure the text really fits.
    for (int i = 0; i < 8 && fs > least && text().measure(t, face, s(fs)).x > room; ++i) fs = std::max(least, fs * 0.96f);
    return fs;
}

std::string UIContext::elide(const std::string& source, FontFace face, float size, float room) {
    // Shortened in the language shown: the text as displayed is measured and cut (its pieces
    // are never looked up again). When it fits, the source is returned (translated when drawn).
    const std::string t = i18n::tr(source);
    i18n::Verbatim shown;
    if (room <= 0.0f || text().measure(t, face, s(size)).x <= room) return source;
    std::string cut = t;
    while (!cut.empty()) {
        // Drop one character (UTF-8: its continuation bytes too) and trailing spaces.
        size_t n = cut.size() - 1;
        while (n > 0 && (static_cast<unsigned char>(cut[n]) & 0xC0) == 0x80) --n;
        cut.resize(n);
        while (!cut.empty() && cut.back() == ' ') cut.pop_back();
        if (text().measure(cut + "…", face, s(size)).x <= room) return i18n::keep(cut + "…");
    }
    return "…";
}

Vec2 UIContext::label(const std::string& t, Vec2 pos, float size, Color c, Align a, FontFace face, VAlign va) {
    TextStyle st;
    st.face = face;
    st.size = s(size);
    st.color = c.a == 0 && c.r == 0 && c.g == 0 && c.b == 0 ? theme_.text : c;
    st.align = a;
    st.valign = va;
    return text().draw(t, pos, st);
}

Vec2 UIContext::labelWrapped(const std::string& t, Vec2 pos, float width, float size, Color c) {
    TextStyle st;
    st.size = s(size);
    st.color = c.a == 0 && c.r == 0 && c.g == 0 && c.b == 0 ? theme_.text : c;
    return text().drawWrapped(t, pos, width, st);
}

void UIContext::separator(Vec2 a, float width) {
    HudArt art(r(), app_->resources());
    art.gradientH({a.x, a.y, width, std::max(1.0f, s(1.5f))}, theme_.accent.withAlpha(0), theme_.accent.withAlpha(90));
}

void UIContext::icon(const std::string& texture, int index, int cell, const Rect& dst, Color tint) {
    auto tex = app_->resources().texture(texture);
    if (!tex) return;
    Rect src{static_cast<float>(index * cell), 0, static_cast<float>(cell), static_cast<float>(cell)};
    r().drawTexture(*tex, &src, dst, tint);
}

float UIContext::extremeBadge(Vec2 leftMid, float height, float alpha) {
    HudArt art(r(), app_->resources());
    if (height <= 0.0f) return 0.0f;
    // The picture holds its words: its English version when the game is in English.
    TexturePtr tex;
    if (i18n::language() == Language::English) tex = app_->resources().texture("ui/badge_extreme_en.png");
    if (!tex) tex = app_->resources().texture("ui/badge_extreme.png");
    if (tex && tex->height() > 0) {
        float w = height * static_cast<float>(tex->width()) / static_cast<float>(tex->height());
        r().drawTexture(*tex, nullptr, {leftMid.x, leftMid.y - height * 0.5f, w, height}, Color::white().withAlphaF(alpha));
        return w;
    }
    // Without the picture: the same words on a red plate.
    float fs = height * 0.55f;
    float w = text().measure("EXTRÊME", FontFace::Bold, fs).x + height;
    Rect rc{leftMid.x, leftMid.y - height * 0.5f, w, height};
    art.panel(rc, height * 0.3f, Color{170, 30, 40, 230}.withAlphaF(alpha));
    label("EXTRÊME", rc.center(), fs / scale(), Color::white().withAlphaF(alpha), Align::Center, FontFace::Bold, VAlign::Middle);
    return w;
}

void UIContext::drawFrame(const Rect& rc, float hot, bool focusedNow, bool primary, bool danger, bool enabled, bool selected) {
    HudArt art(r(), app_->resources());
    Renderer& rr = r();
    float rad = s(8);
    Color base = primary ? Color{20, 70, 80, 235} : Color{18, 26, 50, 225};
    if (danger) base = {70, 20, 35, 230};
    if (selected) base = Color::lerp(base, theme_.accent.withAlpha(235), 0.25f);
    Color top = Color::lerp(base, Color{40, 70, 110, 240}, hot * 0.7f);
    if (!enabled) top = base = Color{20, 22, 30, 180};
    if (enabled) shadow(rc, rad, s(4.0f) + s(4.0f) * hot);  // 2.159: raised, a little more under the pointer
    art.panelGradient(rc, rad, top, base);
    // 2.159: glass: the upper half lit, brighter under the pointer or the focus.
    art.sheen({rc.x + s(1), rc.y + s(1), rc.w - s(2), rc.h * 0.5f}, rad, Color{200, 235, 255, static_cast<uint8_t>(enabled ? 16.0f + 22.0f * hot : 6.0f)}, Color{200, 235, 255, 0});
    // The keyboard / gamepad focus breathes around the piece: easy to follow from the sofa.
    if (focusedNow && enabled && !pointerMode_) {
        const float p = 0.5f + 0.5f * std::sin(time_ * 4.5f), g = s(3.0f);
        art.rim({rc.x - g, rc.y - g, rc.w + 2.0f * g, rc.h + 2.0f * g}, rad + g, theme_.accent.withAlphaF(0.22f + 0.4f * p), std::max(1.0f, s(2.0f)));
    }
    Color edge = danger ? theme_.danger : (primary ? theme_.accent : theme_.border);
    edge = Color::lerp(edge.withAlpha(primary ? 120 : 70), theme_.accent, hot);
    art.rim(rc, rad, edge, std::max(1.0f, s(focusedNow ? 2.5f : 1.5f)));
    if (hot > 0.01f) {
        art.panel({rc.x + s(3), rc.y + s(6), s(4), rc.h - s(12)}, s(2), theme_.accent.withAlphaF(hot));
        rr.drawGlow(rc.center(), rc.w * 0.6f, theme_.accent.withAlphaF(0.10f * hot));
    }
}

// ================================================================ widgets

bool UIContext::hotspot(const std::string& name, const Rect& rc, bool* hovered) {
    WidgetId wid = id(name);
    if (clippedOut(rc)) {
        registerFocusable(wid, rc);
        return false;
    }
    return interact(wid, rc, hovered);
}

bool UIContext::mouseClick(const std::string& name, const Rect& rc, bool* hovered) {
    WidgetId wid = id(name);
    bool h = acceptsInput() && editing_ == 0 && mouseOver(rc);
    if (hovered) *hovered = h;
    if (!h) return false;
    InputManager& in = app_->input();
    if (in.mousePressed(SDL_BUTTON_LEFT)) active_ = wid;
    return active_ == wid && in.mouseReleased(SDL_BUTTON_LEFT);
}

bool UIContext::button(const std::string& name, const Rect& rc, const std::string& t, const ButtonStyle& st) {
    WidgetId wid = id(name);
    if (clippedOut(rc)) {
        registerFocusable(wid, rc);
        return false;
    }
    bool hovered = false;
    const bool enabled = st.enabled && !readOnly;  // a read-only form: nothing to do
    bool clicked = interact(wid, rc, &hovered) && enabled;
    bool isFocus = focus_ == wid;
    float hot = anim(wid, (hovered || isFocus) && enabled);
    Rect drawn = rc;
    float grow = s(4) * hot;
    drawn.x -= grow * 0.5f;
    drawn.w += grow;
    drawFrame(drawn, hot, isFocus, st.primary, st.danger, enabled, st.selected);
    if (st.lit) heldHighlight(drawn);
    float fs = st.fontSize > 0 ? st.fontSize : (st.small ? 20.0f : 26.0f);
    float textX = st.align == Align::Center ? drawn.center().x : drawn.x + s(20);
    if (!st.icon.empty() && st.iconIndex >= 0) {
        float is = rc.h * 0.62f;
        Rect ir{drawn.x + s(14), drawn.center().y - is * 0.5f, is, is};
        icon(st.icon, st.iconIndex, st.iconCell, ir, enabled ? Color::white() : Color{120, 120, 120, 255});
        if (st.align != Align::Center) textX = ir.right() + s(12);
    }
    // The label always stays inside the button: it shrinks to the available width.
    fs = fitFont(t, FontFace::Bold, fs, st.align == Align::Center ? drawn.w - s(20) : drawn.right() - textX - s(12));
    Color tc = enabled ? Color::lerp(theme_.text, Color::white(), hot) : theme_.textDim;
    if (st.lit) tc = Color::white();
    label(t, {textX, drawn.center().y}, fs, tc, st.align, FontFace::Bold, VAlign::Middle);
    if (clicked) app_->resources().playSound(st.danger ? "sounds/ui_back.wav" : "sounds/ui_confirm.wav", 0.6f);
    return clicked;
}

void UIContext::heldHighlight(const Rect& rc) {
    HudArt art(r(), app_->resources());
    Renderer& rr = r();
    const float rad = std::min(s(8), rc.h * 0.5f);
    art.panel(rc, rad, theme_.accent.withAlpha(80));
    // The glow stays inside the cell: its radius is half the smaller side.
    rr.drawGlow(rc.center(), std::min(rc.w, rc.h) * 0.5f, theme_.accent.withAlphaF(0.35f));
    art.rim(rc, rad, theme_.accent, std::max(1.0f, s(2.5f)));
}

bool UIContext::toggle(const std::string& name, const Rect& rc, const std::string& t, bool& value) {
    HudArt art(r(), app_->resources());
    WidgetId wid = id(name);
    bool hovered = false;
    bool clicked = interact(wid, rc, &hovered);
    bool isFocus = focus_ == wid;
    float hot = anim(wid, hovered || isFocus);
    if (isFocus && (input().menuPressed(Action::MenuLeft) || input().menuPressed(Action::MenuRight)) && acceptsInput() && !readOnly) {
        clicked = true;
        navConsumedH_ = true;
    }
    if (readOnly) clicked = false;
    if (clicked) {
        value = !value;
        changed_ = true;
        app_->resources().playSound("sounds/ui_move.wav", 0.6f);
    }
    if (clippedOut(rc)) return clicked;
    drawFrame(rc, hot, isFocus, false, false, !readOnly, false);
    // The label never runs under the switch: it shrinks to the room left of the track.
    float fs = fitFont(t, FontFace::Body, 22.0f, rc.w - s(20) - s(96), 0.6f);
    label(t, {rc.x + s(20), rc.center().y}, fs, readOnly ? theme_.textDim : theme_.text, Align::Left, FontFace::Body, VAlign::Middle);
    float on = anim(wid ^ 0x9e3779b9u, value, 10.0f);
    Rect track{rc.right() - s(84), rc.center().y - s(13), s(64), s(26)};
    art.panel(track, s(13), Color::lerp(Color{40, 50, 70, 255}, theme_.accent.withAlpha(readOnly ? 110 : 200), on));
    Vec2 knob{track.x + s(13) + (track.w - s(26)) * on, track.center().y};
    if (!readOnly && on > 0.01f) r().drawGlow(knob, s(22), theme_.accent.withAlphaF(0.3f * on));
    art.dot({knob.x, knob.y + s(1.5f)}, s(10), Color{0, 4, 12, 110});  // 2.159: the knob's shadow
    art.dot(knob, s(10), readOnly ? Color{150, 160, 175, 255} : Color::white());
    return clicked;
}

bool UIContext::slider(const std::string& name, const Rect& rc, const std::string& t, float& value, float minV, float maxV,
                       float step, const char* fmt) {
    HudArt art(r(), app_->resources());
    WidgetId wid = id(name);
    bool hovered = false;
    interact(wid, rc, &hovered);
    bool isFocus = focus_ == wid;
    float hot = anim(wid, hovered || isFocus);
    bool changedNow = false;
    Rect track{rc.x + rc.w * 0.45f, rc.center().y - s(4), rc.w * 0.42f, s(8)};
    InputManager& in = input();
    if (acceptsInput() && isFocus && !readOnly) {
        if (in.menuPressed(Action::MenuLeft)) {
            value = std::max(minV, value - step);
            changedNow = true;
            navConsumedH_ = true;
        }
        if (in.menuPressed(Action::MenuRight)) {
            value = std::min(maxV, value + step);
            changedNow = true;
            navConsumedH_ = true;
        }
    }
    if (acceptsInput() && !readOnly && active_ == wid && in.mouseDown(SDL_BUTTON_LEFT)) {
        float k = std::clamp((in.mousePos().x - track.x) / track.w, 0.0f, 1.0f);
        float v = minV + k * (maxV - minV);
        if (step > 0) v = std::round(v / step) * step;
        v = std::clamp(v, minV, maxV);
        if (v != value) {
            value = v;
            changedNow = true;
        }
    }
    if (changedNow) changed_ = true;
    if (clippedOut(rc)) return changedNow;
    drawFrame(rc, hot, isFocus, false, false, !readOnly, false);
    label(t, {rc.x + s(20), rc.center().y}, fitFont(t, FontFace::Body, 22.0f, track.x - rc.x - s(36)), readOnly ? theme_.textDim : theme_.text,
          Align::Left, FontFace::Body, VAlign::Middle);
    float k = maxV > minV ? (value - minV) / (maxV - minV) : 0.0f;
    art.panel(track, s(4), {40, 50, 70, 255});
    if (k > 0.0f) {  // 2.159: the filled part grows brighter towards the knob
        const Rect fill{track.x, track.y, track.w * k, track.h};
        if (readOnly) art.panel(fill, s(4), theme_.accent.withAlpha(110));
        else {
            art.panel(fill, s(4), Color::lerp(theme_.accent, Color{20, 60, 80, 255}, 0.45f));
            art.gradientH({fill.x + s(4), fill.y, std::max(0.0f, fill.w - s(4)), fill.h}, theme_.accent.withAlpha(0), theme_.accent);
        }
    }
    const Vec2 kn{track.x + track.w * k, track.center().y};
    if (!readOnly) r().drawGlow(kn, s(20) + s(8) * hot, theme_.accent.withAlphaF(0.18f + 0.25f * hot));
    art.dot({kn.x, kn.y + s(1.5f)}, s(9) + s(3) * hot, Color{0, 4, 12, 110});
    art.dot(kn, s(9) + s(3) * hot, readOnly ? Color{150, 160, 175, 255} : Color::white());
    char buf[32];
    std::snprintf(buf, sizeof(buf), fmt, value);
    label(buf, {rc.right() - s(16), rc.center().y}, 20, theme_.textDim, Align::Right, FontFace::Body, VAlign::Middle);
    return changedNow;
}

bool UIContext::sliderInt(const std::string& name, const Rect& rc, const std::string& t, int& value, int minV, int maxV) {
    float v = static_cast<float>(value);
    bool c = slider(name, rc, t, v, static_cast<float>(minV), static_cast<float>(maxV), 1.0f, "%.0f");
    value = static_cast<int>(std::lround(v));
    return c;
}

bool UIContext::cycle(const std::string& name, const Rect& rc, const std::string& t, int& index,
                      const std::vector<std::string>& options) {
    HudArt art(r(), app_->resources());
    if (options.empty()) return false;
    WidgetId wid = id(name);
    bool hovered = false;
    bool clicked = interact(wid, rc, &hovered);
    bool isFocus = focus_ == wid;
    float hot = anim(wid, hovered || isFocus);
    int n = static_cast<int>(options.size());
    bool changedNow = false;
    InputManager& in = input();
    // Without a caption the value uses the whole width.
    Rect left{t.empty() ? rc.x + s(6) : rc.x + rc.w * 0.45f, rc.y, s(36), rc.h};
    Rect right{rc.right() - s(44), rc.y, s(36), rc.h};
    if (readOnly) {
        // Nothing changes (the arrows move the focus instead).
    } else if (acceptsInput() && isFocus && in.menuPressed(Action::MenuLeft)) {
        index = (index - 1 + n) % n;
        changedNow = true;
        navConsumedH_ = true;
    } else if (acceptsInput() && isFocus && in.menuPressed(Action::MenuRight)) {
        index = (index + 1) % n;
        changedNow = true;
        navConsumedH_ = true;
    } else if (clicked) {
        bool leftSide = mouseOver(left) || (pointerMode_ && in.mousePos().x < rc.x + rc.w * 0.7f && mouseOver(rc));
        index = leftSide && pointerMode_ ? (index - 1 + n) % n : (index + 1) % n;
        changedNow = true;
    }
    index = std::clamp(index, 0, n - 1);
    if (changedNow) {
        changed_ = true;
        app_->resources().playSound("sounds/ui_move.wav", 0.6f);
    }
    if (clippedOut(rc)) return changedNow;
    drawFrame(rc, hot, isFocus, false, false, !readOnly, false);
    label(t, {rc.x + s(20), rc.center().y}, fitFont(t, FontFace::Body, 22.0f, left.x - rc.x - s(28)), readOnly ? theme_.textDim : theme_.text,
          Align::Left, FontFace::Body, VAlign::Middle);
    if (!readOnly) {  // no arrows on a value that cannot change
        // 2.159: drawn chevrons, pushed outwards for a moment when the value changes.
        const Color ac = Color::lerp(theme_.textDim, theme_.accent, hot);
        if (changedNow) anims_[wid ^ 0x2f6b1d3u] = 1.0f;
        const float a = s(6.5f), nudge = s(4.0f) * anim(wid ^ 0x2f6b1d3u, false, 5.0f);
        for (int side = -1; side <= 1; side += 2) {
            const Vec2 c = (side < 0 ? left : right).center() + Vec2{side * nudge, 0.0f};
            art.spike({c.x - side * a * 0.6f, c.y}, {c.x + side * a, c.y}, 2.0f * a, ac);  // a chevron (« pointe »)
        }
    }
    label(options[index], {(left.right() + right.x) * 0.5f, rc.center().y},
          fitFont(options[index], FontFace::Bold, 22.0f, right.x - left.right() - s(8), 0.5f),
          readOnly ? Color::lerp(theme_.textDim, theme_.text, 0.45f) : theme_.text, Align::Center, FontFace::Bold, VAlign::Middle);
    return changedNow;
}

bool UIContext::textField(const std::string& name, const Rect& rc, std::string& value, const std::string& placeholder,
                          size_t maxLen) {
    return textFieldImpl(name, rc, value, placeholder, maxLen, false);
}

bool UIContext::passwordField(const std::string& name, const Rect& rc, std::string& value, const std::string& placeholder,
                              size_t maxLen) {
    return textFieldImpl(name, rc, value, placeholder, maxLen, true);
}

void UIContext::editText(const std::string& name) {
    focus_ = editing_ = id(name);
    if (app_) editStartFrame_ = app_->frameIndex();
    editingSeen_ = true;  // its field may come later in the frame, or the next one
    caret_ = anchor_ = static_cast<size_t>(-1);  // at the end (clamped by the field)
    dragSelect_ = false;
    if (app_) input().startTextInput(app_->window());
}

void UIContext::stopEditing() {
    if (editing_ == 0) return;
    editing_ = 0;
    dragSelect_ = false;
    if (app_) input().stopTextInput(app_->window());
}

namespace {
// UTF-8 helpers of the text fields (byte offsets that never split a code point).
size_t utf8Prev(const std::string& s, size_t i) {
    if (i == 0) return 0;
    --i;
    while (i > 0 && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80) --i;
    return i;
}
size_t utf8Next(const std::string& s, size_t i) {
    if (i >= s.size()) return s.size();
    ++i;
    while (i < s.size() && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80) ++i;
    return i;
}
bool wordChar(unsigned char c) { return c >= 0x80 || std::isalnum(c) || c == '_' || c == '-'; }
size_t wordLeft(const std::string& s, size_t i) {
    while (i > 0 && !wordChar(static_cast<unsigned char>(s[utf8Prev(s, i)]))) i = utf8Prev(s, i);
    while (i > 0 && wordChar(static_cast<unsigned char>(s[utf8Prev(s, i)]))) i = utf8Prev(s, i);
    return i;
}
size_t wordRight(const std::string& s, size_t i) {
    while (i < s.size() && !wordChar(static_cast<unsigned char>(s[i]))) i = utf8Next(s, i);
    while (i < s.size() && wordChar(static_cast<unsigned char>(s[i]))) i = utf8Next(s, i);
    return i;
}
/// Keeps printable characters only (one line), within `room` bytes, whole code points.
std::string cleanInsert(const char* text, size_t room) {
    std::string out;
    for (const char* p = text; *p; ++p) {
        unsigned char c = static_cast<unsigned char>(*p);
        if (c < 32) continue;
        out.push_back(*p);
    }
    if (out.size() > room) {
        out.resize(room);
        while (!out.empty() && (static_cast<unsigned char>(out.back()) & 0xC0) == 0x80) out.pop_back();
        if (!out.empty() && (static_cast<unsigned char>(out.back()) & 0x80)) out.pop_back();  // lead byte left alone
    }
    return out;
}
}  // namespace

bool UIContext::textFieldImpl(const std::string& name, const Rect& rc, std::string& value, const std::string& placeholder,
                              size_t maxLen, bool mask) {
    HudArt art(r(), app_->resources());
    WidgetId wid = id(name);
    bool hovered = false;
    bool clicked = interact(wid, rc, &hovered);
    bool isFocus = focus_ == wid;
    InputManager& in = input();
    bool changedNow = false;
    const float fs = s(20);
    const float padX = s(10);
    // What is drawn: the text itself, or one dot per code point (passwords).
    auto shownOf = [&](const std::string& v) {
        if (!mask) return v;
        std::string m;
        for (unsigned char ch : v)
            if ((ch & 0xC0) != 0x80) m += "\xE2\x80\xA2";
        return m;
    };
    // Byte offset of `v` <-> offset in its shown form (identical unless masked).
    auto shownOffset = [&](const std::string& v, size_t i) {
        if (!mask) return i;
        size_t n = 0;
        for (size_t k = 0; k < i && k < v.size(); ++k)
            if ((static_cast<unsigned char>(v[k]) & 0xC0) != 0x80) ++n;
        return n * 3;
    };
    auto widthTo = [&](const std::string& v, size_t i) {
        i18n::Verbatim typed;  // the player's own text, measured as typed
        std::string shown = shownOf(v);
        size_t j = std::min(shownOffset(v, i), shown.size());
        return j == 0 ? 0.0f : text().measure(shown.substr(0, j), FontFace::Body, fs).x;
    };
    auto clampCaret = [&]() {
        caret_ = std::min(caret_, value.size());
        anchor_ = std::min(anchor_, value.size());
    };
    // Scroll of a long text so that the caret stays visible.
    auto shiftFor = [&]() {
        if (editing_ != wid || value.empty()) return 0.0f;
        i18n::Verbatim typed;
        float cx = widthTo(value, caret_);
        float room = rc.w - s(26);
        float total = text().measure(shownOf(value), FontFace::Body, fs).x;
        float sh = std::max(0.0f, total - room);           // the end visible by default
        sh = std::min(sh, std::max(0.0f, cx - s(8)));      // caret not hidden on the left
        return std::max(sh, cx - room);                     // nor on the right
    };
    auto caretAtMouse = [&]() {
        float x = in.mousePos().x - (rc.x + padX - shiftFor());
        size_t best = 0;
        float bestD = 1e9f;
        for (size_t i = 0;; i = utf8Next(value, i)) {
            float d = std::abs(widthTo(value, i) - x);
            if (d < bestD) {
                bestD = d;
                best = i;
            }
            if (i >= value.size()) break;
        }
        return best;
    };
    auto deleteSelection = [&]() {
        if (caret_ == anchor_) return false;
        size_t a = std::min(caret_, anchor_), b = std::max(caret_, anchor_);
        value.erase(a, b - a);
        caret_ = anchor_ = a;
        return true;
    };
    auto insertText = [&](const char* t) {
        clampCaret();
        deleteSelection();
        std::string ins = cleanInsert(t, maxLen > value.size() ? maxLen - value.size() : 0);
        if (ins.empty()) return false;
        value.insert(caret_, ins);
        caret_ += ins.size();
        anchor_ = caret_;
        return true;
    };

    if (readOnly && editing_ == wid) {  // became read-only while edited: the edit ends
        editing_ = 0;
        dragSelect_ = false;
        in.stopTextInput(app_->window());
    }
    if (readOnly) {
        // Shown, never edited.
    } else if (clicked && editing_ != wid) {
        editing_ = wid;
        editStartFrame_ = app_->frameIndex();
        in.startTextInput(app_->window());
        // Clicked: the caret where the click was; reached by keyboard / pad: at the end.
        caret_ = anchor_ = in.mousePressed(SDL_BUTTON_LEFT) && mouseOver(rc) ? caretAtMouse() : value.size();
        dragSelect_ = in.mousePressed(SDL_BUTTON_LEFT) && mouseOver(rc);
    } else if (editing_ == wid) {
        clampCaret();
        const bool ctrl = in.ctrl(), shift = in.shift();
        // Mouse: click to place the caret, shift-click or drag to select.
        if (in.mousePressed(SDL_BUTTON_LEFT) && mouseOver(rc)) {
            caret_ = caretAtMouse();
            if (!shift) anchor_ = caret_;
            dragSelect_ = true;
        } else if (dragSelect_ && in.mouseDown(SDL_BUTTON_LEFT)) {
            caret_ = caretAtMouse();
        } else if (!in.mouseDown(SDL_BUTTON_LEFT)) {
            dragSelect_ = false;
        }
        // Typed text (AltGr = Ctrl+Alt on Windows keyboards: never filtered by Ctrl).
        if (!in.textInput().empty()) changedNow |= insertText(in.textInput().c_str());
        if (ctrl && in.shortcutPressed(SDLK_A)) {
            anchor_ = 0;
            caret_ = value.size();
        }
        if (ctrl && (in.shortcutPressed(SDLK_C) || in.shortcutPressed(SDLK_X)) && !mask) {
            size_t a = std::min(caret_, anchor_), b = std::max(caret_, anchor_);
            // Nothing selected: the whole text (as many editors do for a one-line field).
            std::string part = a == b ? value : value.substr(a, b - a);
            if (!part.empty()) SDL_SetClipboardText(part.c_str());
            if (in.shortcutPressed(SDLK_X)) {
                if (a == b) {
                    value.clear();
                    caret_ = anchor_ = 0;
                    changedNow = !part.empty() || changedNow;
                } else {
                    changedNow |= deleteSelection();
                }
            }
        }
        if (ctrl && in.shortcutPressed(SDLK_V)) {
            if (char* clip = SDL_GetClipboardText()) {
                changedNow |= insertText(clip);
                SDL_free(clip);
            }
        }
        if (in.keyPressed(SDL_SCANCODE_BACKSPACE)) {
            if (!deleteSelection() && caret_ > 0) {
                size_t from = ctrl ? wordLeft(value, caret_) : utf8Prev(value, caret_);
                value.erase(from, caret_ - from);
                caret_ = anchor_ = from;
            }
            changedNow = true;
        }
        if (in.keyPressed(SDL_SCANCODE_DELETE)) {
            if (!deleteSelection() && caret_ < value.size()) {
                size_t to = ctrl ? wordRight(value, caret_) : utf8Next(value, caret_);
                value.erase(caret_, to - caret_);
            }
            changedNow = true;
        }
        auto move = [&](size_t to) {
            caret_ = to;
            if (!shift) anchor_ = caret_;
        };
        if (in.keyPressed(SDL_SCANCODE_LEFT)) {
            if (!shift && caret_ != anchor_) move(std::min(caret_, anchor_));
            else move(ctrl ? wordLeft(value, caret_) : utf8Prev(value, caret_));
        }
        if (in.keyPressed(SDL_SCANCODE_RIGHT)) {
            if (!shift && caret_ != anchor_) move(std::max(caret_, anchor_));
            else move(ctrl ? wordRight(value, caret_) : utf8Next(value, caret_));
        }
        if (in.keyPressed(SDL_SCANCODE_HOME)) move(0);
        if (in.keyPressed(SDL_SCANCODE_END)) move(value.size());
        bool clickedOutside = in.mousePressed(SDL_BUTTON_LEFT) && !mouseOver(rc);
        if (in.keyPressed(SDL_SCANCODE_RETURN) || in.keyPressed(SDL_SCANCODE_ESCAPE) || in.keyPressed(SDL_SCANCODE_TAB) ||
            clickedOutside || !acceptsInput()) {
            editing_ = 0;
            dragSelect_ = false;
            in.stopTextInput(app_->window());
        }
        clampCaret();
    }
    if (editing_ == wid) editingSeen_ = true;  // 2.162.1
    if (changedNow) changed_ = true;
    float hot = anim(wid, hovered || isFocus || editing_ == wid);
    if (clippedOut(rc)) return changedNow;
    Renderer& rr = r();
    art.panel(rc, s(6), editing_ == wid ? Color{10, 16, 32, 255} : Color{14, 20, 38, 235});
    art.rim(rc, s(6), editing_ == wid ? theme_.accent : Color::lerp(theme_.border, theme_.accent, hot * 0.6f), std::max(1.0f, s(1.5f)));
    rr.pushClip(rc.expanded(-s(4)));
    std::string shown = value.empty() && editing_ != wid ? placeholder : shownOf(value);
    // What the player typed is shown as typed (only the placeholder is translated).
    const bool typedText = !(value.empty() && editing_ != wid);
    Color c = value.empty() && editing_ != wid ? theme_.textDim : readOnly ? Color::lerp(theme_.textDim, theme_.text, 0.45f) : theme_.text;
    float shift = shiftFor();
    float x0 = rc.x + padX - shift;
    if (editing_ == wid && caret_ != anchor_) {
        // The selection, behind the text.
        float a = widthTo(value, std::min(caret_, anchor_)), b = widthTo(value, std::max(caret_, anchor_));
        art.flat({x0 + a, rc.center().y - s(12), b - a, s(24)}, 0.0f, theme_.accent.withAlpha(90));
    }
    {
        i18n::Verbatim typed(typedText);
        label(shown, {x0, rc.center().y}, 20, c, Align::Left, FontFace::Body, VAlign::Middle);
    }
    if (editing_ == wid && std::fmod(time_, 1.0f) < 0.6f) {
        float cx = x0 + widthTo(value, caret_) + s(1);
        art.flat({cx, rc.center().y - s(11), s(2), s(22)}, 0.0f, theme_.accent);
    }
    rr.popClip();
    return changedNow;
}

bool UIContext::numberField(const std::string& name, const Rect& rc, float& value, float step, float minV, float maxV,
                            const char* fmt) {
    HudArt art(r(), app_->resources());
    WidgetId wid = id(name);
    bool hovered = false;
    interact(wid, rc, &hovered);
    bool isFocus = focus_ == wid;
    float hot = anim(wid, hovered || isFocus);
    InputManager& in = input();
    bool changedNow = false;
    Rect minus{rc.x, rc.y, rc.h, rc.h}, plus{rc.right() - rc.h, rc.y, rc.h, rc.h};
    float mult = in.shift() ? 10.0f : (in.ctrl() ? 0.1f : 1.0f);
    if (acceptsInput() && !readOnly) {
        if ((isFocus && in.menuPressed(Action::MenuLeft)) || (mouseClicked(minus))) {
            value = std::max(minV, value - step * mult);
            changedNow = true;
            navConsumedH_ = navConsumedH_ || isFocus;
        }
        if ((isFocus && in.menuPressed(Action::MenuRight)) || (mouseClicked(plus))) {
            value = std::min(maxV, value + step * mult);
            changedNow = true;
            navConsumedH_ = navConsumedH_ || isFocus;
        }
        if (hovered && in.wheel() != 0.0f) {
            value = std::clamp(value + step * mult * (in.wheel() > 0 ? 1.0f : -1.0f), minV, maxV);
            changedNow = true;
        }
        // Drag horizontally on the value to scrub.
        if (active_ == wid && in.mouseDown(SDL_BUTTON_LEFT) && std::abs(in.mouseDelta().x) > 0.0f &&
            !minus.contains(in.mousePos()) && !plus.contains(in.mousePos())) {
            value = std::clamp(value + in.mouseDelta().x * step * 0.25f * mult, minV, maxV);
            changedNow = true;
        }
    }
    if (changedNow) changed_ = true;
    if (clippedOut(rc)) return changedNow;
    Renderer& rr = r();
    art.panel(rc, s(6), Color::lerp(Color{14, 20, 38, 235}, Color{24, 36, 64, 245}, hot));
    art.rim(rc, s(6), Color::lerp(theme_.border, theme_.accent, hot), std::max(1.0f, s(1.5f)));
    if (!readOnly) {  // no steps on a value that cannot change
        label("-", minus.center(), 22, theme_.textDim, Align::Center, FontFace::Bold, VAlign::Middle);
        label("+", plus.center(), 22, theme_.textDim, Align::Center, FontFace::Bold, VAlign::Middle);
    }
    char buf[48];
    std::snprintf(buf, sizeof(buf), fmt, value);
    label(buf, rc.center(), 20, readOnly ? Color::lerp(theme_.textDim, theme_.text, 0.45f) : theme_.text, Align::Center, FontFace::Body, VAlign::Middle);
    return changedNow;
}

bool UIContext::listItem(const std::string& name, const Rect& rc, const std::string& t, bool selected,
                         const std::string& sub, Color accent) {
    HudArt art(r(), app_->resources());
    WidgetId wid = id(name);
    bool hovered = false;
    bool clicked = interact(wid, rc, &hovered);
    if (clippedOut(rc)) return clicked;
    bool isFocus = focus_ == wid;
    float hot = anim(wid, hovered || isFocus);
    Renderer& rr = r();
    Color bg = selected ? Color{30, 70, 90, 235} : Color{16, 24, 46, 200};
    art.panel(rc, s(6), Color::lerp(bg, Color{36, 56, 96, 240}, hot * 0.6f));
    // 2.159: glass, a lit bar at the left under the pointer or the focus (when the row has no colour of its
    // own there), and the focus breathing around the row when it was reached with the keyboard or a gamepad.
    art.sheen({rc.x + s(1), rc.y + s(1), rc.w - s(2), rc.h * 0.5f}, s(6), Color{200, 235, 255, static_cast<uint8_t>(10.0f + 16.0f * hot)}, Color{200, 235, 255, 0});
    if (!accent.a && hot > 0.01f) art.panel({rc.x + s(4), rc.y + s(6), s(3), rc.h - s(12)}, s(1.5f), theme_.accent.withAlphaF(hot));
    if (isFocus && !pointerMode_) {
        const float p = 0.5f + 0.5f * std::sin(time_ * 4.5f);
        art.rim({rc.x - s(2), rc.y - s(2), rc.w + s(4), rc.h + s(4)}, s(8), theme_.accent.withAlphaF(0.2f + 0.35f * p), std::max(1.0f, s(1.5f)));
    }
    if (selected || hot > 0.01f)
        art.rim(rc, s(6), theme_.accent.withAlphaF(selected ? 0.8f : 0.5f * hot), std::max(1.0f, s(1.5f)));
    if (accent.a) art.panel({rc.x + s(4), rc.y + s(6), s(4), rc.h - s(12)}, s(2), accent);
    // Never past the item: the text is made smaller, then shortened with « … ».
    float x = rc.x + s(16), room = rc.right() - x - s(10);
    if (sub.empty()) {
        float fs = fitFont(t, FontFace::Body, 21, room, 0.75f);
        label(elide(t, FontFace::Body, fs, room), {x, rc.center().y}, fs, theme_.text, Align::Left, FontFace::Body, VAlign::Middle);
    } else {
        float fs = fitFont(t, FontFace::Bold, 21, room, 0.75f), ss = fitFont(sub, FontFace::Body, 16, room, 0.8f);
        label(elide(t, FontFace::Bold, fs, room), {x, rc.y + rc.h * 0.3f}, fs, theme_.text, Align::Left, FontFace::Bold, VAlign::Middle);
        label(elide(sub, FontFace::Body, ss, room), {x, rc.y + rc.h * 0.72f}, ss, theme_.textDim, Align::Left, FontFace::Body, VAlign::Middle);
    }
    if (clicked) app_->resources().playSound("sounds/ui_move.wav", 0.5f);
    return clicked;
}

bool UIContext::tabs(const std::string& name, const Rect& rc, const std::vector<std::string>& labels, int& active, const std::vector<int>& badges) {
    HudArt art(r(), app_->resources());
    if (labels.empty()) return false;
    int n = static_cast<int>(labels.size());
    bool changedNow = false;
    InputManager& in = input();
    if (acceptsInput() && editing_ == 0) {
        if (in.menuPressed(Action::MenuTabPrev)) {
            active = (active - 1 + n) % n;
            changedNow = true;
        }
        if (in.menuPressed(Action::MenuTabNext)) {
            active = (active + 1) % n;
            changedNow = true;
        }
    }
    float w = rc.w / n;
    // One size for every label of the bar (2.32.2): the largest at which each fits its tab.
    float common = 21.0f;
    for (const auto& l : labels) common = std::min(common, fitFont(l, FontFace::Bold, 21.0f, w - s(4) - s(10), 0.55f));
    for (int i = 0; i < n; ++i) {
        Rect tr{rc.x + i * w + s(2), rc.y, w - s(4), rc.h};
        WidgetId wid = id(name + "#" + std::to_string(i));
        bool hovered = mouseOver(tr);
        if (acceptsInput() && hovered && in.mousePressed(SDL_BUTTON_LEFT)) {
            active = i;
            changedNow = true;
        }
        float hot = anim(wid, hovered || i == active);
        Renderer& rr = r();
        art.panel(tr, s(6), Color::lerp(Color{16, 22, 42, 220}, Color{28, 64, 84, 240}, i == active ? 1.0f : hot * 0.4f));
        art.sheen({tr.x + s(1), tr.y + s(1), tr.w - s(2), tr.h * 0.5f}, s(6), Color{200, 235, 255, static_cast<uint8_t>(i == active ? 26 : 8.0f + 14.0f * hot)}, Color{200, 235, 255, 0});
        // The counter first (its own place at the right), then the label in what is left.
        int count = i < static_cast<int>(badges.size()) ? badges[static_cast<size_t>(i)] : 0;
        const bool urgent = count > 0;
        count = std::abs(count);
        Rect room = tr;
        if (count > 0) {
            std::string n = count > 99 ? "99+" : std::to_string(count);
            float bh = std::min(s(20), tr.h - s(8));
            float bw = std::max(bh, text().measure(n, FontFace::Bold, s(13)).x + s(10));
            Rect b{tr.right() - s(5) - bw, tr.center().y - bh * 0.5f, bw, bh};
            art.panel(b, bh * 0.5f, urgent ? theme_.danger : theme_.accent.withAlphaF(0.85f));
            label(n, b.center(), 13, urgent ? Color::white() : Color{6, 14, 24, 255}, Align::Center, FontFace::Bold, VAlign::Middle);
            room.w = b.x - s(3) - room.x;
        }
        float fs = std::min(common, fitFont(labels[i], FontFace::Bold, 21.0f, room.w - s(10), 0.55f));
        std::string shown = elide(labels[i], FontFace::Bold, fs, room.w - s(8));
        label(shown, room.center(), fs, i == active ? Color::white() : theme_.textDim, Align::Center, FontFace::Bold, VAlign::Middle);
    }
    // 2.159: the active tab's underline slides from the tab left to the new one, a light rising from it.
    float& at = anims_[id(name) ^ 0x7ab1e5u];
    at += (static_cast<float>(active) - at) * std::min(1.0f, dt_ * 14.0f);
    if (std::fabs(at - static_cast<float>(active)) < 0.002f) at = static_cast<float>(active);
    const Rect under{rc.x + at * w + s(10), rc.bottom() - s(3), w - s(20), s(3)};
    if (under.w > 0.0f) {
        Renderer& rr = r();
        art.gradientV({under.x, under.y - s(7), under.w, s(7)}, theme_.accent.withAlpha(0), theme_.accent.withAlpha(46));
        art.panel(under, s(1.5f), theme_.accent);
    }
    if (changedNow) {
        app_->resources().playSound("sounds/ui_move.wav", 0.6f);
        focus_ = 0;
    }
    return changedNow;
}

void UIContext::beginScroll(const std::string& name, const Rect& view, float contentHeight) {
    WidgetId wid = id(name);
    float& off = scrolls_[wid];
    float maxOff = std::max(0.0f, contentHeight - view.h);
    InputManager& in = input();
    // 2.77.1: not under a smaller widget that uses the wheel itself (a diagram's zoom, a legend scrolled inside).
    bool claimed = false;
    for (const Rect& c : wheelClaimed_)
        claimed = claimed || (c.contains(in.mousePos()) && c.w * c.h < view.w * view.h - 1.0f);
    if (acceptsInput() && view.contains(in.mousePos()) && in.wheel() != 0.0f && !claimed) off -= in.wheel() * s(60);
    off = std::clamp(off, 0.0f, maxOff);
    scrollStack_.push_back({wid, view, off, contentHeight});
    r().pushClip(view);
}

void UIContext::endScroll() {
    HudArt art(r(), app_->resources());
    if (scrollStack_.empty()) return;
    Scroll sc = scrollStack_.back();
    scrollStack_.pop_back();
    r().popClip();
    // Keep the focused widget visible.
    if (scrollToFocus_ != 0) {
        for (const auto& f : focusables_) {
            if (f.id != scrollToFocus_) continue;
            float& off = scrolls_[sc.id];
            if (f.rect.y < sc.view.y) off -= sc.view.y - f.rect.y + s(8);
            if (f.rect.bottom() > sc.view.bottom()) off += f.rect.bottom() - sc.view.bottom() + s(8);
            off = std::clamp(off, 0.0f, std::max(0.0f, sc.content - sc.view.h));
        }
        followedFocus_ = scrollToFocus_;
        scrollToFocus_ = 0;
    }
    // Scrollbar: held with the mouse (2.39). A press in its lane (the 12 px at the right of the
    // view, kept free by the lists) grabs the thumb where it is pressed, or makes it jump under
    // the pointer; while the button stays down the content follows the pointer, also outside
    // the lane. No other widget reacts to that press (it owns the mouse until released).
    if (sc.content > sc.view.h) {
        // 2.159: a shade at an edge with more behind it (the list goes on), and the bar's lane.
        const float offNow = scrolls_[sc.id], maxOffNow = sc.content - sc.view.h, fade = std::min(s(22), sc.view.h * 0.15f);
        const Color shade{0, 2, 8, 120}, none{0, 2, 8, 0};
        if (offNow > 0.5f) art.gradientV({sc.view.x, sc.view.y, sc.view.w - s(12), fade}, shade, none);
        if (offNow < maxOffNow - 0.5f) art.gradientV({sc.view.x, sc.view.bottom() - fade, sc.view.w - s(12), fade}, none, shade);
        art.panel({sc.view.right() - s(6), sc.view.y, s(4), sc.view.h}, s(2), Color{200, 230, 255, 14});
        float k = sc.view.h / sc.content;
        float barH = std::max(s(30), sc.view.h * k);
        const float travel = std::max(1.0f, sc.view.h - barH);
        const float maxOff = sc.content - sc.view.h;
        float y = sc.view.y + travel * std::clamp(sc.offset / std::max(1.0f, maxOff), 0.0f, 1.0f);
        InputManager& in = input();
        const Vec2 m = in.mousePos();
        const Rect lane{sc.view.right() - s(12), sc.view.y, s(12), sc.view.h};
        const bool overLane = acceptsInput() && lane.contains(m) && !clippedOut(lane);
        if (overLane && in.mousePressed(SDL_BUTTON_LEFT) && scrollDrag_ == 0) {
            scrollDrag_ = sc.id;
            scrollGrab_ = (m.y >= y && m.y <= y + barH) ? m.y - y : barH * 0.5f;
        }
        const bool dragging = scrollDrag_ == sc.id && in.mouseDown(SDL_BUTTON_LEFT) && acceptsInput();
        if (dragging) {
            y = std::clamp(m.y - scrollGrab_, sc.view.y, sc.view.y + travel);
            scrolls_[sc.id] = (y - sc.view.y) / travel * maxOff;
            active_ = sc.id;  // the press is the bar's: no button fires on its release
        }
        const float bw = dragging || overLane ? s(6) : s(4);
        art.panel({sc.view.right() - s(2) - bw, y, bw, barH}, bw * 0.5f, theme_.accent.withAlpha(dragging ? 235 : overLane ? 180 : 120));
    }
}

}  // namespace cosmic
