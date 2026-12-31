// The editors' shell (EditorShell.h): menu bar, drop-downs and context menus, confirmation box, document tabs, command
// palette, panel layout store, splitters and status bar. Every geometry is measured (UIContext's text measures, the
// translated text) and laid out one piece after another.

#include "editors/shared/EditorShell.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>

#include "engine/rendering/HudArt.h"
#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/resources/ResourceManager.h"
#include "ui/widgets/FolderList.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace shell {

namespace {

constexpr Color kPanel{14, 20, 42, 252};
constexpr Color kShadow{2, 4, 12, 170};
constexpr Color kHover{36, 56, 96, 245};

/// The width of `t` at `size` (UI units) in `face`, as drawn (translated unless `verbatim`).
float textW(UIContext& ui, const std::string& t, FontFace face, float size, bool verbatim = false) {
    if (t.empty()) return 0.0f;
    i18n::Verbatim words(verbatim);
    return ui.text().measure(t, face, ui.s(size)).x;
}

/// `t` shortened with « … » to `room` (translated first unless `verbatim`).
std::string fitText(UIContext& ui, const std::string& t, FontFace face, float size, float room, bool verbatim = false) {
    i18n::Verbatim words(verbatim);
    return ui.elide(t, face, size, room);
}

void label(UIContext& ui, const std::string& t, Vec2 p, float size, Color c, Align a, FontFace face, bool verbatim = false) {
    i18n::Verbatim words(verbatim);
    ui.label(t, p, size, c, a, face, VAlign::Middle);
}

/// A check mark (the fonts have no such glyph): two strokes in a square of side `s` centred on `c`.
void checkMark(UIContext& ui, Vec2 c, float s, Color col) {
    HudArt art(ui.r(), ui.app().resources());
    const float t = std::max(1.5f, ui.s(2.2f));
    art.line({c.x - s * 0.45f, c.y + s * 0.02f}, {c.x - s * 0.12f, c.y + s * 0.35f}, t, col);
    art.line({c.x - s * 0.12f, c.y + s * 0.35f}, {c.x + s * 0.48f, c.y - s * 0.38f}, t, col);
}

/// « × »: two strokes in a square of side `s` centred on `c`.
void cross(UIContext& ui, Vec2 c, float s, Color col) {
    HudArt art(ui.r(), ui.app().resources());
    const float h = s * 0.5f, t = std::max(1.2f, ui.s(1.8f));
    art.line({c.x - h, c.y - h}, {c.x + h, c.y + h}, t, col);
    art.line({c.x - h, c.y + h}, {c.x + h, c.y - h}, t, col);
}

/// « ‹ » / « › »: a small triangle pointing left or right.
void chevron(UIContext& ui, Vec2 c, float s, bool right, Color col) {
    HudArt art(ui.r(), ui.app().resources());  // the frame « pointe » of ui/hud_parts.png
    if (right) art.spike({c.x - s * 0.5f, c.y}, {c.x + s * 0.6f, c.y}, 2.0f * s, col);
    else art.spike({c.x + s * 0.5f, c.y}, {c.x - s * 0.6f, c.y}, 2.0f * s, col);
}

void dropPanel(UIContext& ui, const Rect& box) {
    HudArt art(ui.r(), ui.app().resources());
    art.panel(box.translated({ui.s(3), ui.s(4)}), ui.s(8), kShadow);
    art.panel(box, ui.s(8), kPanel);
    art.rim(box, ui.s(8), ui.theme().accent.withAlphaF(0.5f), std::max(1.0f, ui.s(1.2f)));
}

/// The items of a drop-down (menu or context menu), drawn and handled. Returns the index of the item chosen, or -1.
/// `focusFirst`: the first enabled item takes the focus (opened from the keyboard or the gamepad).
int dropItems(UIContext& ui, const std::string& scope, const std::vector<MenuItem>& items, const MenuGeometry& g, bool& focusFirst) {
    HudArt art(ui.r(), ui.app().resources());
    dropPanel(ui, g.box);
    int chosen = -1;
    ui.pushId(scope);
    for (size_t i = 0; i < items.size(); ++i) {
        const MenuItem& it = items[i];
        const Rect& row = g.rows[i];
        if (it.separator) {
            art.flat({row.x + ui.s(8), row.center().y, row.w - ui.s(16), std::max(1.0f, ui.s(1))}, 0.0f, ui.theme().border);
            continue;
        }
        const std::string name = "i" + std::to_string(i) + "." + it.id;
        bool hovered = false;
        if (it.enabled) {
            if (focusFirst) {
                ui.setFocus(name);
                focusFirst = false;
            }
            if (ui.hotspot(name, row, &hovered)) chosen = static_cast<int>(i);
        }
        const bool focus = it.enabled && ui.focused(name);
        if (hovered || focus) {
            art.panel(row, ui.s(5), kHover);
            art.panel({row.x + ui.s(2), row.y + ui.s(6), ui.s(3), row.h - ui.s(12)}, ui.s(1.5f), ui.theme().accent);
        }
        const Color tc = !it.enabled ? ui.theme().textDim.withAlphaF(0.6f) : it.danger ? ui.theme().danger : (hovered || focus) ? Color::white() : ui.theme().text;
        if (it.checkable && it.checked) checkMark(ui, g.check(i).center(), ui.s(12), it.enabled ? ui.theme().accent : ui.theme().textDim);
        label(ui, g.labels[i], {g.labelBoxes[i].x, row.center().y}, g.labelSize, tc, Align::Left, FontFace::Body, it.verbatim);
        if (!it.shortcut.empty())
            label(ui, it.shortcut, {g.shortcutBoxes[i].x, row.center().y}, g.shortcutSize, it.enabled ? ui.theme().textDim : ui.theme().textDim.withAlphaF(0.5f),
                  Align::Left, FontFace::Body);
    }
    ui.popId();
    if (chosen >= 0) ui.app().resources().playSound("sounds/ui_confirm.wav", 0.5f);
    return chosen;
}

}  // namespace

MenuItem command(std::string id, std::string label, std::string shortcut, std::function<void()> action, bool enabled) {
    MenuItem m;
    m.id = std::move(id);
    m.label = std::move(label);
    m.shortcut = std::move(shortcut);
    m.action = std::move(action);
    m.enabled = enabled;
    return m;
}

MenuItem toggle(std::string id, std::string label, std::string shortcut, bool checked, std::function<void()> action, bool enabled) {
    MenuItem m = command(std::move(id), std::move(label), std::move(shortcut), std::move(action), enabled);
    m.checkable = true;
    m.checked = checked;
    return m;
}

MenuItem separator() {
    MenuItem m;
    m.separator = true;
    m.enabled = false;
    return m;
}

// ------------------------------------------------------------------ menu geometry

Rect MenuGeometry::check(size_t i) const {
    if (i >= rows.size()) return {};
    const Rect& r = rows[i];
    const float side = std::min(r.h, labelBoxes.empty() ? r.h : std::max(0.0f, labelBoxes[i].x - r.x));
    return {r.x, r.y, side, r.h};
}

MenuGeometry menuGeometry(UIContext& ui, Vec2 anchor, const std::vector<MenuItem>& items, float minWidth, float flipAbove) {
    MenuGeometry g;
    g.labelSize = 16.0f;
    g.shortcutSize = 14.0f;
    const float pad = ui.s(5), rowH = ui.s(34), sepH = ui.s(11), side = ui.s(12), gap = ui.s(30), margin = ui.s(8);
    bool anyCheck = false;
    float maxLabel = 0.0f, maxShortcut = 0.0f, height = 2.0f * pad;
    for (const MenuItem& it : items) {
        anyCheck = anyCheck || it.checkable;
        height += it.separator ? sepH : rowH;
        if (it.separator) continue;
        maxLabel = std::max(maxLabel, textW(ui, it.label, FontFace::Body, g.labelSize, it.verbatim));
        maxShortcut = std::max(maxShortcut, textW(ui, it.shortcut, FontFace::Body, g.shortcutSize));
    }
    const float labelLeft = side + (anyCheck ? ui.s(24) : 0.0f);
    float w = pad * 2.0f + labelLeft + maxLabel + (maxShortcut > 0.0f ? gap + maxShortcut : 0.0f) + side;
    w = std::max(w, minWidth);
    w = std::min(w, std::max(ui.s(120), ui.screenW() - 2.0f * margin));
    height = std::min(height, ui.screenH() - 2.0f * margin);
    Rect box{anchor.x, anchor.y, w, height};
    if (box.right() > ui.screenW() - margin) box.x = ui.screenW() - margin - w;
    box.x = std::max(margin, box.x);
    if (box.bottom() > ui.screenH() - margin) {
        if (flipAbove >= 0.0f && flipAbove - height >= margin) box.y = flipAbove - height;
        else box.y = std::max(margin, ui.screenH() - margin - height);
    }
    g.box = box;
    float y = box.y + pad;
    for (const MenuItem& it : items) {
        const float h = it.separator ? sepH : rowH;
        const Rect row{box.x + pad, y, box.w - 2.0f * pad, h};
        y += h;
        g.rows.push_back(row);
        if (it.separator) {
            g.labelBoxes.push_back({});
            g.shortcutBoxes.push_back({});
            g.labels.emplace_back();
            continue;
        }
        const float sw = textW(ui, it.shortcut, FontFace::Body, g.shortcutSize);
        const Rect sc{row.right() - side - sw, row.y, sw, row.h};
        const float lx = row.x + labelLeft;
        const float room = std::max(0.0f, (sw > 0.0f ? sc.x - gap : row.right() - side) - lx);
        std::string shown = fitText(ui, it.label, FontFace::Body, g.labelSize, room, it.verbatim);
        const float lw = std::min(room, textW(ui, shown, FontFace::Body, g.labelSize, it.verbatim));
        g.labels.push_back(shown);
        g.labelBoxes.push_back({lx, row.y, lw, row.h});
        g.shortcutBoxes.push_back(sc);
    }
    return g;
}

MenuBarGeometry menuBarGeometry(UIContext& ui, const Rect& r, float x, const std::vector<Menu>& menus, float room) {
    MenuBarGeometry g;
    g.size = 16.0f;
    const float padX = ui.s(12), gap = ui.s(2);
    const float limit = room > 0.0f ? room : r.right();
    float natural = 0.0f;
    for (const Menu& m : menus) natural += textW(ui, m.title, FontFace::Bold, g.size) + 2.0f * padX + gap;
    // Too long for the room: smaller letters (never below 80 %), then each title shortened.
    if (natural > limit - x && natural > 0.0f) g.size = std::max(g.size * 0.8f, g.size * (limit - x) / natural);
    const float h = std::min(r.h - ui.s(8), ui.s(34));
    float cx = x;
    const float per = menus.empty() ? 0.0f : std::max(0.0f, (limit - x) / static_cast<float>(menus.size()) - gap);
    for (const Menu& m : menus) {
        float tw = textW(ui, m.title, FontFace::Bold, g.size);
        std::string shown = m.title;
        if (tw + 2.0f * padX > per && natural > limit - x) {
            shown = fitText(ui, m.title, FontFace::Bold, g.size, std::max(0.0f, per - 2.0f * padX));
            tw = std::min(std::max(0.0f, per - 2.0f * padX), textW(ui, shown, FontFace::Bold, g.size));
        }
        const Rect t{cx, r.center().y - h * 0.5f, tw + 2.0f * padX, h};
        g.titles.push_back(t);
        g.shown.push_back(shown);
        cx = t.right() + gap;
    }
    g.right = g.titles.empty() ? x : g.titles.back().right();
    return g;
}

// ------------------------------------------------------------------ menu bar

float MenuBar::draw(UIContext& ui, const Rect& r, float x, const std::vector<Menu>& menus, float room) {
    HudArt art(ui.r(), ui.app().resources());
    bar_ = r;
    const MenuBarGeometry g = menuBarGeometry(ui, r, x, menus, room);
    titles_ = g.titles;
    if (open_ >= static_cast<int>(menus.size())) open_ = -1;
    ui.pushId("shell.menubar");
    int clicked = -1;
    for (size_t i = 0; i < menus.size(); ++i) {
        const Rect& t = g.titles[i];
        bool hovered = false;
        if (ui.hotspot(menus[i].id, t, &hovered)) clicked = static_cast<int>(i);
        const bool focus = ui.focused(menus[i].id);
        const bool open = open_ == static_cast<int>(i);
        if (open || hovered || focus) art.panel(t, ui.s(6), open ? Color{30, 70, 90, 245} : kHover);
        if (focus && !ui.usingPointer()) art.rim(t, ui.s(6), ui.theme().accent, std::max(1.0f, ui.s(1.5f)));
        label(ui, g.shown[i], t.center(), g.size, open || hovered || focus ? Color::white() : ui.theme().text, Align::Center, FontFace::Bold);
    }
    ui.popId();
    if (clicked >= 0) {
        if (open_ == clicked) close();
        else openMenu(clicked, !ui.usingPointer());
    }
    return g.right;
}

void MenuBar::openMenu(int i, bool keyboard) {
    open_ = i;
    focusFirst_ = keyboard;
    openedFrame_ = 1;  // the click that opened it is not a click outside it
}

void MenuBar::handleKeys(UIContext& ui, const std::vector<Menu>& menus) {
    InputManager& in = ui.input();
    if (menus.empty() || ui.editingText() || !ui.sceneInput) {
        altDown_ = altClean_ = false;
        return;
    }
    if (in.keyPressed(SDL_SCANCODE_F10) && !in.shift()) {
        if (isOpen()) close();
        else openMenu(0, true);
        altClean_ = false;
        return;
    }
    // Alt alone (pressed then released, nothing else meanwhile): Alt+clic, Alt+arrows, Alt+Entrée never open it.
    const bool alt = in.alt() && !in.ctrl();
    if (alt && !altDown_) altClean_ = true;
    if (alt) {
        bool other = in.mouseDown(SDL_BUTTON_LEFT) || in.mousePressed(SDL_BUTTON_RIGHT) || in.mousePressed(SDL_BUTTON_MIDDLE) || in.wheel() != 0.0f;
        for (int sc = SDL_SCANCODE_A; sc <= SDL_SCANCODE_RGUI && !other; ++sc)
            if (sc != SDL_SCANCODE_LALT && sc != SDL_SCANCODE_RALT && in.keyPressed(static_cast<SDL_Scancode>(sc))) other = true;
        if (other) altClean_ = false;
    } else if (altDown_ && altClean_) {
        if (isOpen()) close();
        else openMenu(0, true);
    }
    if (!alt) altClean_ = false;
    altDown_ = alt;
}

void MenuBar::drawDropdown(UIContext& ui, const std::vector<Menu>& menus) {
    if (open_ < 0 || open_ >= static_cast<int>(menus.size()) || open_ >= static_cast<int>(titles_.size())) {
        open_ = -1;
        return;
    }
    InputManager& in = ui.input();
    const bool fresh = openedFrame_ > 0;
    if (openedFrame_ > 0) --openedFrame_;
    // The mouse on the titles while a menu is open: pointing at another one opens it, a press on the open one closes.
    for (size_t i = 0; i < titles_.size() && !fresh; ++i) {
        if (!titles_[i].contains(in.mousePos())) continue;
        if (in.mousePressed(SDL_BUTTON_LEFT)) {
            if (static_cast<int>(i) == open_) {
                close();
                return;
            }
            openMenu(static_cast<int>(i), false);
        } else if (in.mouseMovedThisFrame() && static_cast<int>(i) != open_) {
            open_ = static_cast<int>(i);
        }
    }
    const Menu& m = menus[static_cast<size_t>(open_)];
    const Rect& t = titles_[static_cast<size_t>(open_)];
    const MenuGeometry g = menuGeometry(ui, {t.x, bar_.bottom() + ui.s(2)}, m.items, ui.s(240));
    // Left / Right: the menu next to it (the focus does not move that way).
    const int n = static_cast<int>(menus.size());
    if (ui.acceptsInput() && !ui.editingText() && n > 1) {
        int to = open_;
        if (in.menuPressed(Action::MenuLeft)) to = (open_ + n - 1) % n;
        if (in.menuPressed(Action::MenuRight)) to = (open_ + 1) % n;
        if (to != open_) {
            ui.consumeNavigation(true, false);
            open_ = to;
            focusFirst_ = true;
            return;  // drawn next frame, from its first item
        }
    }
    const int chosen = dropItems(ui, "shell.drop." + m.id, m.items, g, focusFirst_);
    bool closeNow = ui.backPressed() && !fresh;  // (the B that just opened it — the level editor, nothing left to cancel — is not its close)
    if (!fresh && in.mousePressed(SDL_BUTTON_LEFT) && !g.box.contains(in.mousePos()) && !bar_.contains(in.mousePos())) closeNow = true;
    if (!fresh && in.mousePressed(SDL_BUTTON_RIGHT) && !g.box.contains(in.mousePos())) closeNow = true;
    if (chosen >= 0) {
        std::function<void()> action = m.items[static_cast<size_t>(chosen)].action;
        close();
        if (action) action();
        return;
    }
    if (closeNow) close();
}

// ------------------------------------------------------------------ context menu

void ContextMenu::open(Vec2 at, std::vector<MenuItem> items, bool keyboard) {
    items_ = std::move(items);
    // Separators at the ends or one after another mean nothing.
    std::vector<MenuItem> clean;
    for (MenuItem& it : items_) {
        if (it.separator && (clean.empty() || clean.back().separator)) continue;
        clean.push_back(std::move(it));
    }
    while (!clean.empty() && clean.back().separator) clean.pop_back();
    items_ = std::move(clean);
    at_ = at;
    open_ = !items_.empty();
    focusFirst_ = keyboard;
    justOpened_ = true;
}

void ContextMenu::draw(UIContext& ui) {
    if (!open_) return;
    InputManager& in = ui.input();
    const MenuGeometry g = menuGeometry(ui, at_, items_, ui.s(220), at_.y);
    const int chosen = dropItems(ui, "shell.context", items_, g, focusFirst_);
    const bool fresh = justOpened_;
    justOpened_ = false;
    if (chosen >= 0) {
        std::function<void()> action = items_[static_cast<size_t>(chosen)].action;
        open_ = false;
        if (action) action();  // may open another menu (« Déplacer vers… »)
        return;
    }
    if (ui.backPressed()) open_ = false;
    if (!fresh && (in.mousePressed(SDL_BUTTON_LEFT) || in.mousePressed(SDL_BUTTON_RIGHT) || in.mousePressed(SDL_BUTTON_MIDDLE)) &&
        !g.box.contains(in.mousePos()))
        open_ = false;
}

// ------------------------------------------------------------------ confirmation

ConfirmGeometry confirmGeometry(UIContext& ui, const std::string& title, const std::string& text, const std::vector<ConfirmButton>& buttons,
                                bool verbatim) {
    ConfirmGeometry g;
    const float margin = ui.s(24), pad = ui.s(26), gap = ui.s(12), bh = ui.s(50);
    const float w = std::min(ui.s(720), ui.screenW() - 2.0f * margin);
    // The buttons' natural widths; too wide together: each its share, the letters made smaller to fit.
    std::vector<float> bw;
    float total = 0.0f;
    for (const ConfirmButton& b : buttons) {
        bw.push_back(std::max(ui.s(130), textW(ui, b.label, FontFace::Bold, g.buttonSize) + ui.s(36)));
        total += bw.back();
    }
    total += gap * static_cast<float>(std::max<size_t>(1, buttons.size()) - 1);
    const float room = w - 2.0f * pad;
    if (total > room && !buttons.empty()) {
        const float each = (room - gap * static_cast<float>(buttons.size() - 1)) / static_cast<float>(buttons.size());
        for (float& v : bw) v = each;
        for (const ConfirmButton& b : buttons) g.buttonSize = std::min(g.buttonSize, ui.fitFont(b.label, FontFace::Bold, 18.0f, each - ui.s(20), 0.6f));
    }
    float th = 0.0f, tx = 0.0f;
    {
        i18n::Verbatim words(verbatim);
        g.titleSize = ui.fitFont(title, FontFace::Bold, 24.0f, room, 0.7f);
        g.titleShown = ui.elide(title, FontFace::Bold, g.titleSize, room);
        th = ui.text().measure(g.titleShown, FontFace::Bold, ui.s(g.titleSize)).y;
        tx = ui.text().measureWrapped(text, FontFace::Body, ui.s(g.textSize), room).y;
    }
    const float h = pad + th + ui.s(14) + tx + ui.s(24) + bh + pad;
    g.box = {(ui.screenW() - w) * 0.5f, std::max(margin, (ui.screenH() - h) * 0.5f), w, h};
    g.title = {g.box.x + pad, g.box.y + pad, room, th};
    g.text = {g.box.x + pad, g.title.bottom() + ui.s(14), room, tx};
    float x = g.box.right() - pad;
    g.buttons.resize(buttons.size());
    for (size_t i = buttons.size(); i-- > 0;) {
        x -= bw[i];
        g.buttons[i] = {x, g.box.bottom() - pad - bh, bw[i], bh};
        x -= gap;
    }
    return g;
}

void ConfirmBox::open(std::string title, std::string text, std::vector<ConfirmButton> buttons, bool verbatim) {
    verbatim_ = verbatim;
    title_ = std::move(title);
    text_ = std::move(text);
    buttons_ = std::move(buttons);
    open_ = !buttons_.empty();
    focus_ = true;
}

void ConfirmBox::draw(UIContext& ui) {
    HudArt art(ui.r(), ui.app().resources());
    if (!open_) return;
    art.flat({0, 0, ui.screenW(), ui.screenH()}, 0.0f, {0, 0, 0, 150});
    const ConfirmGeometry g = confirmGeometry(ui, title_, text_, buttons_, verbatim_);
    ui.panel(g.box, true, 14);
    {
        i18n::Verbatim words(verbatim_);
        ui.label(g.titleShown, g.title.pos(), g.titleSize, ui.theme().text, Align::Left, FontFace::Bold);
        ui.labelWrapped(text_, g.text.pos(), g.text.w, g.textSize, ui.theme().textDim);
    }
    ui.pushId("shell.confirm");
    int chosen = -1;
    // The focus first on the primary answer, else on the last one (« Annuler »).
    int focusIndex = static_cast<int>(buttons_.size()) - 1;
    for (size_t i = 0; i < buttons_.size(); ++i)
        if (buttons_[i].primary) focusIndex = static_cast<int>(i);
    for (size_t i = 0; i < buttons_.size(); ++i) {
        const std::string name = "b" + std::to_string(i);
        if (focus_ && static_cast<int>(i) == focusIndex) {
            ui.setFocus(name);
            focus_ = false;
        }
        UIContext::ButtonStyle st;
        st.primary = buttons_[i].primary;
        st.danger = buttons_[i].danger;
        st.fontSize = g.buttonSize;
        if (ui.button(name, g.buttons[i], buttons_[i].label, st)) chosen = static_cast<int>(i);
    }
    ui.popId();
    if (chosen < 0 && ui.backPressed()) {
        for (size_t i = 0; i < buttons_.size(); ++i)
            if (buttons_[i].cancel) chosen = static_cast<int>(i);
        if (chosen < 0) {
            open_ = false;
            return;
        }
    }
    if (chosen >= 0) {
        std::function<void()> action = buttons_[static_cast<size_t>(chosen)].action;
        open_ = false;
        if (action) action();
    }
}

// ------------------------------------------------------------------ tabs

TabsGeometry tabsGeometry(UIContext& ui, const Rect& r, const std::vector<DocTab>& tabs, int first) {
    TabsGeometry g;
    const size_t n = tabs.size();
    g.tabs.assign(n, {});
    g.closes.assign(n, {});
    g.dots.assign(n, {});
    g.nameBoxes.assign(n, {});
    g.shown.assign(n, {});
    if (n == 0) return g;
    const float pad = ui.s(10), closeW = ui.s(24), dotW = ui.s(14), gap = ui.s(3), minW = ui.s(110), maxW = ui.s(280);
    const float arrowW = ui.s(28);
    std::vector<float> widths(n);
    float total = 0.0f;
    for (size_t i = 0; i < n; ++i) {
        const float natural = pad + (tabs[i].dirty ? dotW : 0.0f) + textW(ui, tabs[i].title, FontFace::Bold, g.size, tabs[i].verbatim) + ui.s(8) + closeW + ui.s(4) + 2.0f;  // (2 px: a name that just fits is never cut by the rounding of its measure)
        widths[i] = std::clamp(natural, minW, maxW);
        total += widths[i] + (i ? gap : 0.0f);
    }
    float avail = r.w;
    if (total > r.w) {
        g.overflow = true;
        avail = r.w - 2.0f * arrowW - ui.s(8);
    }
    first = g.overflow ? std::clamp(first, 0, static_cast<int>(n) - 1) : 0;
    if (g.overflow) {
        // No empty room at the end while earlier tabs are hidden.
        float used = 0.0f;
        for (int i = static_cast<int>(n) - 1; i >= 0; --i) {
            const float need = used + std::min(widths[static_cast<size_t>(i)], avail) + (used > 0.0f ? gap : 0.0f);
            if (need > avail) break;
            used = need;
            first = std::min(first, i);
        }
    }
    g.first = first;
    float x = r.x;
    for (int i = first; i < static_cast<int>(n); ++i) {
        float w = std::min(widths[static_cast<size_t>(i)], avail);
        if (x + w > r.x + avail + 0.5f && i > first) break;
        const Rect t{x, r.y, w, r.h};
        g.tabs[static_cast<size_t>(i)] = t;
        g.closes[static_cast<size_t>(i)] = {t.right() - ui.s(4) - closeW, t.center().y - closeW * 0.5f, closeW, closeW};
        float nx = t.x + pad;
        if (tabs[static_cast<size_t>(i)].dirty) {
            g.dots[static_cast<size_t>(i)] = {nx, t.center().y - dotW * 0.5f, dotW, dotW};
            nx += dotW;
        }
        const float room = std::max(0.0f, g.closes[static_cast<size_t>(i)].x - ui.s(8) - nx);
        g.shown[static_cast<size_t>(i)] = fitText(ui, tabs[static_cast<size_t>(i)].title, FontFace::Bold, g.size, room, tabs[static_cast<size_t>(i)].verbatim);
        g.nameBoxes[static_cast<size_t>(i)] = {nx, t.y, std::min(room, textW(ui, g.shown[static_cast<size_t>(i)], FontFace::Bold, g.size, tabs[static_cast<size_t>(i)].verbatim)), t.h};
        g.last = i;
        x = t.right() + gap;
    }
    if (g.overflow) {
        g.prev = {r.right() - 2.0f * arrowW - ui.s(4), r.y + ui.s(3), arrowW, r.h - ui.s(6)};
        g.next = {r.right() - arrowW, r.y + ui.s(3), arrowW, r.h - ui.s(6)};
    }
    return g;
}

DocTabs::Result DocTabs::draw(UIContext& ui, const Rect& r, const std::vector<DocTab>& tabs, int active) {
    HudArt art(ui.r(), ui.app().resources());
    Result res;
    if (tabs.empty()) return res;
    TabsGeometry g = tabsGeometry(ui, r, tabs, first_);
    // The active tab in sight.
    for (int guard = 0; guard < 16 && active >= 0 && active < static_cast<int>(tabs.size()) && (active < g.first || active > g.last); ++guard) {
        first_ = active < g.first ? active : first_ + 1;
        g = tabsGeometry(ui, r, tabs, first_);
    }
    first_ = g.first;
    InputManager& in = ui.input();
    ui.pushId("shell.tabs");
    for (int i = g.first; i <= g.last; ++i) {
        const size_t k = static_cast<size_t>(i);
        const Rect& t = g.tabs[k];
        bool hovered = false, closeHover = false;
        const std::string name = "t" + std::to_string(i);
        if (ui.hotspot(name, t, &hovered)) res.activate = i;
        if (ui.hotspot("x" + std::to_string(i), g.closes[k], &closeHover)) {
            res.close = i;
            res.activate = -1;
        }
        if (ui.acceptsInput() && ui.mouseOver(t) && in.mousePressed(SDL_BUTTON_MIDDLE)) res.close = i;
        const bool on = i == active, focus = ui.focused(name), closeFocus = ui.focused("x" + std::to_string(i));
        art.panel(t, ui.s(6), on ? Color{28, 44, 78, 250} : (hovered || focus) ? Color{22, 32, 60, 240} : Color{14, 20, 40, 230});
        if (on) art.flat({t.x + ui.s(6), t.bottom() - ui.s(3), t.w - ui.s(12), ui.s(3)}, 0.0f, ui.theme().accent);
        if (focus && !ui.usingPointer()) art.rim(t, ui.s(6), ui.theme().accent, std::max(1.0f, ui.s(1.5f)));
        if (tabs[k].dirty) art.dot(g.dots[k].center(), ui.s(4), ui.theme().warm);
        const Color tc = on ? Color::white() : tabs[k].readOnly ? ui.theme().textDim.withAlphaF(0.85f) : ui.theme().textDim;
        label(ui, g.shown[k], {g.nameBoxes[k].x, t.center().y}, g.size, tc, Align::Left, FontFace::Bold, tabs[k].verbatim);
        const Rect& c = g.closes[k];
        if (closeHover || closeFocus) art.panel(c, ui.s(4), Color{70, 30, 46, 230});
        if (closeFocus && !ui.usingPointer()) art.rim(c, ui.s(4), ui.theme().accent, std::max(1.0f, ui.s(1.2f)));
        cross(ui, c.center(), ui.s(9), closeHover || closeFocus ? Color::white() : ui.theme().textDim);
    }
    if (g.overflow) {
        bool hp = false, hn = false;
        const bool canPrev = g.first > 0, canNext = g.last + 1 < static_cast<int>(tabs.size());
        if (ui.hotspot("prev", g.prev, &hp) && canPrev) --first_;
        if (ui.hotspot("next", g.next, &hn) && canNext) ++first_;
        for (int k = 0; k < 2; ++k) {
            const Rect& a = k == 0 ? g.prev : g.next;
            const bool lit = k == 0 ? (hp || ui.focused("prev")) : (hn || ui.focused("next"));
            const bool can = k == 0 ? canPrev : canNext;
            art.panel(a, ui.s(5), lit && can ? kHover : Color{14, 20, 40, 230});
            chevron(ui, a.center(), ui.s(5), k == 1, can ? ui.theme().accent : ui.theme().textDim.withAlphaF(0.4f));
        }
        if (ui.acceptsInput() && ui.mouseOver(r) && in.wheel() != 0.0f) first_ = std::clamp(first_ + (in.wheel() > 0 ? -1 : 1), 0, static_cast<int>(tabs.size()) - 1);
    }
    ui.popId();
    return res;
}

DocTabs::Result DocTabs::keys(UIContext& ui, int count, int active) {
    Result res;
    InputManager& in = ui.input();
    if (count <= 0 || ui.editingText() || !ui.acceptsInput() || !in.ctrl()) return res;
    if (in.keyPressed(SDL_SCANCODE_TAB) && count > 1) res.activate = (active + (in.shift() ? count - 1 : 1)) % count;
    if (in.shortcutPressed(SDLK_W)) res.close = active;
    return res;
}

// ------------------------------------------------------------------ palette

std::vector<int> CommandPalette::match(const std::vector<std::string>& texts, const std::string& query) {
    std::vector<std::string> words;
    {
        const std::string q = folders::fold(query);
        std::string cur;
        for (char c : q) {
            if (c == ' ') {
                if (!cur.empty()) words.push_back(cur);
                cur.clear();
            } else {
                cur += c;
            }
        }
        if (!cur.empty()) words.push_back(cur);
    }
    std::vector<int> starts, others;
    for (size_t i = 0; i < texts.size(); ++i) {
        const std::string t = folders::fold(texts[i]);
        bool all = true;
        for (const std::string& w : words) all = all && t.find(w) != std::string::npos;
        if (!all) continue;
        (!words.empty() && t.rfind(words.front(), 0) == 0 ? starts : others).push_back(static_cast<int>(i));
    }
    starts.insert(starts.end(), others.begin(), others.end());
    return starts;
}

void CommandPalette::open(UIContext& ui, bool typing) {
    (void)ui;
    open_ = true;
    query_.clear();
    selected_ = 0;
    typing_ = typing;
    startTyping_ = typing;
    focusList_ = !typing;
}

void CommandPalette::draw(UIContext& ui, const std::vector<Menu>& menus, const std::vector<PaletteEntry>& extra) {
    HudArt art(ui.r(), ui.app().resources());
    if (!open_) return;
    // Every command of the menus (enabled ones), then the editor's own entries.
    std::vector<PaletteEntry> all;
    for (const Menu& m : menus)
        for (const MenuItem& it : m.items) {
            if (it.separator || !it.enabled || !it.action) continue;
            PaletteEntry e;
            e.label = it.label;
            e.detail = m.title;
            e.shortcut = it.shortcut;
            e.action = it.action;
            e.verbatim = it.verbatim;
            all.push_back(std::move(e));
        }
    for (const PaletteEntry& e : extra)
        if (e.enabled && e.action) all.push_back(e);
    std::vector<std::string> texts;
    texts.reserve(all.size());
    for (const PaletteEntry& e : all) {
        // Found by what is shown (the language in use) and by its French words.
        std::string shown = e.verbatim ? e.label : i18n::tr(e.label);
        texts.push_back(shown + " " + e.label + " " + i18n::tr(e.detail));
    }
    const std::vector<int> found = match(texts, query_);
    selected_ = found.empty() ? 0 : std::clamp(selected_, 0, static_cast<int>(found.size()) - 1);

    art.flat({0, 0, ui.screenW(), ui.screenH()}, 0.0f, {0, 0, 0, 120});
    const float w = std::min(ui.s(780), ui.screenW() - ui.s(48));
    const float rowH = ui.s(42), fieldH = ui.s(46), pad = ui.s(14);
    const int visible = std::max(1, std::min(10, static_cast<int>((ui.screenH() * 0.62f - fieldH - 3 * pad) / rowH)));
    const float listH = rowH * static_cast<float>(visible);
    const Rect box{(ui.screenW() - w) * 0.5f, ui.screenH() * 0.12f, w, pad + fieldH + pad + listH + pad};
    dropPanel(ui, box);
    InputManager& in = ui.input();
    ui.pushId("shell.palette");
    const Rect field{box.x + pad, box.y + pad, box.w - 2 * pad, fieldH};
    if (startTyping_) {
        ui.editText("q");
        startTyping_ = false;
    }
    const std::string before = query_;
    ui.textField("q", field, query_, "Commande ou fichier…", 80);
    if (query_ != before) selected_ = 0;
    const bool typing = ui.editingText();
    int run = -1;
    if (typing) {
        if (in.keyPressed(SDL_SCANCODE_DOWN)) ++selected_;
        if (in.keyPressed(SDL_SCANCODE_UP)) --selected_;
        selected_ = found.empty() ? 0 : std::clamp(selected_, 0, static_cast<int>(found.size()) - 1);
    }
    // Entrée in the field: the entry chosen (the field stops being edited on that key).
    if (typing_ && !typing && in.keyPressed(SDL_SCANCODE_RETURN) && !found.empty()) run = found[static_cast<size_t>(selected_)];
    const bool escaped = typing_ && !typing && in.keyPressed(SDL_SCANCODE_ESCAPE);
    typing_ = typing;
    const Rect list{box.x + pad, field.bottom() + pad, box.w - 2 * pad, listH};
    if (found.empty()) {
        ui.label("Aucune commande ne correspond.", {list.x + ui.s(8), list.y + rowH * 0.5f}, 16, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
    }
    ui.beginScroll("list", list, rowH * static_cast<float>(found.size()));
    float y = list.y - ui.scrollOffset();
    for (size_t k = 0; k < found.size(); ++k) {
        const PaletteEntry& e = all[static_cast<size_t>(found[k])];
        const Rect row{list.x, y, list.w - ui.s(14), rowH - ui.s(4)};
        y += rowH;
        const std::string name = "r" + std::to_string(k);
        if (focusList_ && k == 0) {
            ui.setFocus(name);
            focusList_ = false;
        }
        bool hovered = false;
        if (ui.hotspot(name, row, &hovered)) run = found[k];
        if (row.bottom() < list.y || row.y > list.bottom()) continue;
        const bool lit = hovered || ui.focused(name) || (typing && static_cast<int>(k) == selected_);
        if (lit) art.panel(row, ui.s(5), kHover);
        // The shortcut and the place at the right (measured), the label in what is left.
        float right = row.right() - ui.s(10);
        if (!e.shortcut.empty()) {
            const float sw = textW(ui, e.shortcut, FontFace::Body, 14);
            label(ui, e.shortcut, {right - sw, row.center().y}, 14, ui.theme().textDim, Align::Left, FontFace::Body);
            right -= sw + ui.s(18);
        }
        const float dw = std::min(textW(ui, e.detail, FontFace::Body, 14, e.verbatim), row.w * 0.35f);
        if (dw > 0.0f) {
            label(ui, fitText(ui, e.detail, FontFace::Body, 14, dw, false), {right - dw, row.center().y}, 14, ui.theme().accent.withAlphaF(0.8f), Align::Left,
                  FontFace::Body);
            right -= dw + ui.s(18);
        }
        const float lx = row.x + ui.s(12);
        label(ui, fitText(ui, e.label, FontFace::Body, 17, std::max(0.0f, right - lx), e.verbatim), {lx, row.center().y}, 17, lit ? Color::white() : ui.theme().text,
              Align::Left, FontFace::Body, e.verbatim);
    }
    ui.endScroll();
    ui.popId();
    if (run >= 0) {
        std::function<void()> action = all[static_cast<size_t>(run)].action;
        close();
        if (action) action();
        return;
    }
    if (escaped || ui.backPressed()) close();
    if (in.mousePressed(SDL_BUTTON_LEFT) && !box.contains(in.mousePos())) close();
}

// ------------------------------------------------------------------ layout

namespace {
constexpr size_t kMaxKeys = 64;
constexpr size_t kMaxKey = 64;
}  // namespace

float LayoutStore::size(const std::string& key, float def, float minV, float maxV) const {
    auto it = sizes_.find(key);
    const float v = it == sizes_.end() ? def : it->second;
    return std::clamp(v, minV, std::max(minV, maxV));
}

void LayoutStore::setSize(const std::string& key, float v) {
    if (!std::isfinite(v) || key.empty() || key.size() > kMaxKey) return;
    if (!sizes_.count(key) && sizes_.size() >= kMaxKeys) return;
    auto it = sizes_.find(key);
    if (it != sizes_.end() && std::abs(it->second - v) < 0.01f) return;
    sizes_[key] = v;
    changed_ = true;
}

bool LayoutStore::shown(const std::string& key, bool def) const {
    auto it = shown_.find(key);
    return it == shown_.end() ? def : it->second;
}

void LayoutStore::setShown(const std::string& key, bool on) {
    if (key.empty() || key.size() > kMaxKey) return;
    if (!shown_.count(key) && shown_.size() >= kMaxKeys) return;
    auto it = shown_.find(key);
    if (it != shown_.end() && it->second == on) return;
    shown_[key] = on;
    changed_ = true;
}

void LayoutStore::reset() {
    if (sizes_.empty() && shown_.empty()) return;
    sizes_.clear();
    shown_.clear();
    changed_ = true;
}

LayoutStore LayoutStore::fromJson(const std::string& editor, const Json& whole) {
    LayoutStore s(editor);
    if (!whole.is_object()) return s;
    auto part = whole.find(editor);
    if (part == whole.end() || !part->is_object()) return s;
    if (auto sz = part->find("sizes"); sz != part->end() && sz->is_object())
        for (auto it = sz->begin(); it != sz->end(); ++it)
            if (it.value().is_number()) {
                const double v = it.value().get<double>();
                if (std::isfinite(v) && std::abs(v) < 100000.0) s.setSize(it.key(), static_cast<float>(v));
            }
    if (auto sh = part->find("shown"); sh != part->end() && sh->is_object())
        for (auto it = sh->begin(); it != sh->end(); ++it)
            if (it.value().is_boolean()) s.setShown(it.key(), it.value().get<bool>());
    s.changed_ = false;
    return s;
}

Json LayoutStore::toJson() const {
    Json sizes = Json::object(), shown = Json::object();
    for (const auto& [k, v] : sizes_) sizes[k] = v;
    for (const auto& [k, v] : shown_) shown[k] = v;
    return Json{{"sizes", sizes}, {"shown", shown}};
}

fs::path LayoutStore::file() { return Paths::userDir() / "editor" / "layout.json"; }

void LayoutStore::load() {
    Json whole;
    try {
        if (auto j = FileUtil::loadJsonIfExists(file())) whole = *j;
    } catch (...) {
        // Unreadable: the defaults.
    }
    *this = fromJson(editor_, whole);
}

void LayoutStore::saveIfChanged(UIContext& ui) {
    if (!changed_ || editor_.empty() || ui.input().mouseDown(SDL_BUTTON_LEFT)) return;
    changed_ = false;
    // The other editors' parts kept as they are (each reads its own part, never trusting it).
    Json whole = Json::object();
    try {
        if (auto j = FileUtil::loadJsonIfExists(file()); j && j->is_object()) whole = *j;
    } catch (...) {
    }
    whole["version"] = 1;
    whole[editor_] = toJson();
    std::error_code ec;
    fs::create_directories(file().parent_path(), ec);
    FileUtil::writeTextAtomicSoon(file(), whole.dump(1));
}

// ------------------------------------------------------------------ status

StatusGeometry statusGeometry(UIContext& ui, const Rect& r, const std::vector<StatusItem>& left, const std::vector<StatusItem>& right, float size) {
    StatusGeometry g;
    g.size = size;
    const float pad = ui.s(12), gap = ui.s(22), btnPad = ui.s(24);
    auto width = [&](const StatusItem& it, const std::string& t) {
        return textW(ui, t, it.bold || it.onClick ? FontFace::Bold : FontFace::Body, size, it.verbatim) + (it.onClick ? btnPad : 0.0f);
    };
    g.right.assign(right.size(), {});
    g.rightShown.assign(right.size(), {});
    float x = r.right() - pad;
    float limitLeft = r.x + pad;
    for (size_t i = right.size(); i-- > 0;) {
        const float w = width(right[i], right[i].text);
        if (x - w < limitLeft + ui.s(40)) break;  // no room: the rest left out
        g.right[i] = {x - w, r.y + ui.s(3), w, r.h - ui.s(6)};
        g.rightShown[i] = right[i].text;
        if (x < r.right() - pad) g.dividers.push_back({x + gap * 0.5f, r.y + ui.s(7), std::max(1.0f, ui.s(1)), r.h - ui.s(14)});
        x -= w + gap;
    }
    const float limit = x + gap - ui.s(16);  // the left part stops before the right one
    g.left.assign(left.size(), {});
    g.leftShown.assign(left.size(), {});
    float lx = r.x + pad;
    for (size_t i = 0; i < left.size(); ++i) {
        const StatusItem& it = left[i];
        const FontFace face = it.bold || it.onClick ? FontFace::Bold : FontFace::Body;
        float w = width(it, it.text);
        std::string shown = it.text;
        if (lx + w > limit) {
            const float room = limit - lx - (it.onClick ? btnPad : 0.0f);
            if (it.onClick || room < textW(ui, "…", face, size) * 4.0f) break;
            shown = fitText(ui, it.text, face, size, room, it.verbatim);
            w = std::min(room, textW(ui, shown, face, size, it.verbatim));
        }
        if (i > 0 && !g.leftShown[i - 1].empty()) g.dividers.push_back({lx - gap * 0.5f, r.y + ui.s(7), std::max(1.0f, ui.s(1)), r.h - ui.s(14)});
        g.left[i] = {lx, r.y + ui.s(3), w, r.h - ui.s(6)};
        g.leftShown[i] = shown;
        lx += w + gap;
        if (shown != it.text) break;  // shortened: the ones after it are left out
    }
    return g;
}

void statusBar(UIContext& ui, const Rect& r, const std::vector<StatusItem>& left, const std::vector<StatusItem>& right, float size) {
    HudArt art(ui.r(), ui.app().resources());
    const StatusGeometry g = statusGeometry(ui, r, left, right, size);
    for (const Rect& d : g.dividers) art.flat(d, 0.0f, ui.theme().border);
    ui.pushId("shell.status");
    auto drawItem = [&](const StatusItem& it, const Rect& box, const std::string& shown, const std::string& name) {
        if (shown.empty()) return;
        if (it.onClick) {
            UIContext::ButtonStyle st;
            st.small = true;
            st.fontSize = size;
            st.danger = it.danger;
            i18n::Verbatim words(it.verbatim);
            if (ui.button(name, box, shown, st)) it.onClick();
            return;
        }
        const Color c = it.color.a == 0 ? ui.theme().textDim : it.color;
        label(ui, shown, {box.x, r.center().y}, size, c, Align::Left, it.bold ? FontFace::Bold : FontFace::Body, it.verbatim);
    };
    for (size_t i = 0; i < left.size(); ++i) drawItem(left[i], g.left[i], g.leftShown[i], "l" + std::to_string(i));
    for (size_t i = 0; i < right.size(); ++i) drawItem(right[i], g.right[i], g.rightShown[i], "r" + std::to_string(i));
    ui.popId();
}

}  // namespace shell

// ====================================================================== EditorShell

void EditorShell::beginFrame(UIContext& ui, const std::vector<shell::Menu>& menus) {
    InputManager& in = ui.input();
    const bool north = in.hasGamepad() && in.rawPadButton(SDL_GAMEPAD_BUTTON_NORTH);
    const bool padY = north && !padNorth_;
    padNorth_ = north;
    contextKey_ = ui.sceneInput && !ui.editingText() &&
                  (in.keyPressed(SDL_SCANCODE_APPLICATION) || (in.shift() && in.keyPressed(SDL_SCANCODE_F10)) || padY);
    if (!confirm.isOpen() && !palette.isOpen() && !context.isOpen()) menuBar.handleKeys(ui, menus);
    if (ui.sceneInput && !ui.editingText() && !confirm.isOpen() && in.ctrl() && in.shift() && in.shortcutPressed(SDLK_P)) {
        menuBar.close();
        context.close();
        if (palette.isOpen()) palette.close();
        else palette.open(ui, true);
    }
}

void EditorShell::drawOverlays(UIContext& ui, const std::vector<shell::Menu>& menus, const std::vector<shell::PaletteEntry>& extra) {
    // One at a time, the most recent on top: a question over a menu closes the menu.
    if (confirm.isOpen()) {
        menuBar.close();
        context.close();
        palette.close();
        confirm.draw(ui);
        return;
    }
    if (palette.isOpen()) {
        menuBar.close();
        context.close();
        palette.draw(ui, menus, extra);
        return;
    }
    if (menuBar.isOpen()) {
        context.close();
        menuBar.drawDropdown(ui, menus);
        return;
    }
    context.draw(ui);
}

bool EditorShell::splitter(UIContext& ui, const std::string& name, const Rect& r, bool vertical, float& value, float minV, float maxV, float sign) {
    HudArt art(ui.r(), ui.app().resources());
    InputManager& in = ui.input();
    const float old = value;
    bool hovered = false;
    ui.pushId("shell.split");
    ui.hotspot(name, r, &hovered);
    const bool focus = ui.focused(name);
    ui.popId();
    const float pos = vertical ? in.mousePos().x : in.mousePos().y;
    if (dragging_ == name) {
        if (in.mouseDown(SDL_BUTTON_LEFT)) value = std::clamp(dragValue_ + (pos - dragFrom_) / ui.scale() * sign, minV, std::max(minV, maxV));
        else dragging_.clear();
    } else if (dragging_.empty() && hovered && ui.acceptsInput() && in.mousePressed(SDL_BUTTON_LEFT)) {
        dragging_ = name;
        dragFrom_ = pos;
        dragValue_ = value;
    }
    if (focus && ui.acceptsInput() && !ui.editingText()) {
        float step = 0.0f;
        if (vertical) {
            if (in.menuPressed(Action::MenuLeft)) step = -20.0f;
            if (in.menuPressed(Action::MenuRight)) step = 20.0f;
        } else {
            if (in.menuPressed(Action::MenuUp)) step = -20.0f;
            if (in.menuPressed(Action::MenuDown)) step = 20.0f;
        }
        if (step != 0.0f) {
            value = std::clamp(value + step * sign, minV, std::max(minV, maxV));
            ui.consumeNavigation(vertical, !vertical);
        }
    }
    const bool lit = hovered || focus || dragging_ == name;
    const float t = lit ? std::max(2.0f, ui.s(3)) : std::max(1.0f, ui.s(1));
    const Rect line = vertical ? Rect{r.center().x - t * 0.5f, r.y, t, r.h} : Rect{r.x, r.center().y - t * 0.5f, r.w, t};
    art.flat(line, 0.0f, lit ? ui.theme().accent.withAlphaF(dragging_ == name ? 0.9f : 0.6f) : ui.theme().border);
    // A grip in its middle: three dots.
    const Vec2 c = r.center();
    for (int k = -1; k <= 1; ++k) {
        const Vec2 p = vertical ? Vec2{c.x, c.y + k * ui.s(7)} : Vec2{c.x + k * ui.s(7), c.y};
        art.dot(p, ui.s(lit ? 2.2f : 1.6f), lit ? ui.theme().accent : ui.theme().textDim.withAlphaF(0.6f));
    }
    return value != old;
}

}  // namespace cosmic
