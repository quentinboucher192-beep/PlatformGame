#include "ui/widgets/CodeView.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/I18n.h"
#include "engine/input/InputManager.h"
#include "engine/rendering/Renderer.h"
#include "ui/widgets/UIContext.h"

namespace cosmic {

namespace {

/// The byte offset of each code point of `t`, and its end.
std::vector<size_t> codePoints(const std::string& t) {
    std::vector<size_t> cps;
    cps.reserve(t.size() + 1);
    for (size_t i = 0; i < t.size(); ++i)
        if ((static_cast<unsigned char>(t[i]) & 0xC0) != 0x80) cps.push_back(i);
    cps.push_back(t.size());
    return cps;
}

struct Row {
    size_t cpStart, cpEnd;  // code points of the row (its line's '\n' excluded)
    int line;               // 0-based
    bool first;             // the first row of its line (its number shown)
};

/// The visual rows: each line cut every `columns` code points.
std::vector<Row> rowsOf(const std::string& t, const std::vector<size_t>& cps, int columns) {
    std::vector<Row> rows;
    const size_t n = cps.size() - 1;
    const size_t cols = static_cast<size_t>(std::max(1, columns));
    size_t start = 0;
    int line = 0;
    for (size_t i = 0; i <= n; ++i) {
        const bool end = i == n || t[cps[i]] == '\n';
        if (!end) continue;
        size_t a = start;
        bool first = true;
        do {
            const size_t b = std::min(i, a + cols);
            rows.push_back({a, b, line, first});
            first = false;
            a = b;
        } while (a < i);
        start = i + 1;
        ++line;
    }
    return rows;
}

size_t cpIndexOf(const std::vector<size_t>& cps, size_t byte) {
    auto it = std::lower_bound(cps.begin(), cps.end(), byte);
    return static_cast<size_t>(it - cps.begin());
}

/// The row holding code point `cp` (a caret at the very end of a wrapped row belongs to the next one).
size_t rowOf(const std::vector<Row>& rows, size_t cp) {
    for (size_t i = 0; i < rows.size(); ++i) {
        const bool last = i + 1 == rows.size() || rows[i + 1].line != rows[i].line;
        if (cp >= rows[i].cpStart && (cp < rows[i].cpEnd || (last && cp == rows[i].cpEnd))) return i;
    }
    return rows.empty() ? 0 : rows.size() - 1;
}

enum class Tok { Plain, Key, Str, Num, Word, Punct };

/// Colours of a line of JSON, one per code point of the row range.
void colourLine(const std::string& t, const std::vector<size_t>& cps, size_t a, size_t b, std::vector<Tok>& out) {
    out.assign(b - a, Tok::Plain);
    size_t i = a;
    while (i < b) {
        const char c = t[cps[i]];
        if (c == '"') {
            size_t j = i + 1;
            while (j < b && t[cps[j]] != '"') j += t[cps[j]] == '\\' ? 2 : 1;
            j = std::min(j, b - 1);
            size_t k = j + 1;
            while (k < b && t[cps[k]] == ' ') ++k;
            const Tok tk = k < b && t[cps[k]] == ':' ? Tok::Key : Tok::Str;
            for (size_t x = i; x <= j && x < b; ++x) out[x - a] = tk;
            i = j + 1;
        } else if ((c >= '0' && c <= '9') || c == '-') {
            size_t j = i;
            while (j < b && std::string("0123456789-+.eE").find(t[cps[j]]) != std::string::npos) out[j++ - a] = Tok::Num;
            i = j;
        } else if (c >= 'a' && c <= 'z') {
            size_t j = i;
            while (j < b && t[cps[j]] >= 'a' && t[cps[j]] <= 'z') out[j++ - a] = Tok::Word;
            i = j;
        } else {
            if (c == '{' || c == '}' || c == '[' || c == ']' || c == ',' || c == ':') out[i - a] = Tok::Punct;
            ++i;
        }
    }
}

std::string clean(const char* in) {
    std::string out;
    for (const char* p = in; *p; ++p) {
        const unsigned char c = static_cast<unsigned char>(*p);
        if (c == '\r') continue;
        if (c == '\t') out += "  ";
        else if (c == '\n' || c >= 0x20) out += static_cast<char>(c);
    }
    return out;
}

}  // namespace

std::string codeSelection(const std::string& text, const CodeViewState& st) {
    const size_t a = std::min({st.caret, st.anchor, text.size()}), b = std::min(std::max(st.caret, st.anchor), text.size());
    return a < b ? text.substr(a, b - a) : std::string();
}

CodeViewLayout codeViewLayout(UIContext& ui, const Rect& r, const std::string& text, float fontSize) {
    CodeViewLayout L;
    L.fontPx = ui.s(fontSize);
    {
        i18n::Verbatim code;
        L.cell = std::ceil(ui.text().measure("0", FontFace::Body, L.fontPx).x);
        // The widest of the usual characters: none goes past its cell.
        for (const char* w : {"m", "w", "M", "W", "@", "%"}) L.cell = std::max(L.cell, std::ceil(ui.text().measure(w, FontFace::Body, L.fontPx).x * 0.86f));
    }
    L.lineH = std::ceil(L.fontPx * 1.38f);
    size_t lines = 1;
    for (char c : text) lines += c == '\n';
    const int digits = std::max(2, static_cast<int>(std::to_string(lines).size()));
    const float pad = ui.s(8);
    L.gutter = {r.x + pad, r.y + pad, digits * L.cell + ui.s(6), r.h - 2 * pad};
    const float barW = ui.s(10);
    const float x0 = L.gutter.right() + ui.s(10);
    // Wrapped as if the bar were there, then without it when everything fits.
    for (int pass = 0; pass < 2; ++pass) {
        const bool withBar = pass == 0;
        const float right = r.right() - pad - (withBar ? barW + ui.s(6) : 0.0f);
        L.text = {x0, r.y + pad, std::max(L.cell, right - x0), r.h - 2 * pad};
        L.columns = std::max(1, static_cast<int>(std::floor(L.text.w / L.cell)));
        const auto cps = codePoints(text);
        L.rows = static_cast<int>(rowsOf(text, cps, L.columns).size());
        L.contentH = static_cast<float>(L.rows) * L.lineH;
        if (withBar && L.contentH <= L.text.h) continue;  // fits: no bar
        if (withBar) {
            L.bar = {r.right() - pad - barW, r.y + pad, barW, r.h - 2 * pad};
            break;
        }
    }
    return L;
}

bool codeView(UIContext& ui, const std::string& name, const Rect& r, std::string& text, CodeViewState& st, bool editable, float fontSize) {
    HudArt art(ui.r(), ui.app().resources());
    InputManager& in = ui.input();
    const CodeViewLayout L = codeViewLayout(ui, r, text, fontSize);
    auto cps = codePoints(text);
    auto rows = rowsOf(text, cps, L.columns);
    bool changed = false;
    // Its focus stop (keyboard, gamepad), clicked to select.
    bool hovered = false;
    const bool clicked = ui.hotspot(name, r, &hovered);
    // Reached by the keyboard or a gamepad (Entrée / A): its edit, when it may be edited.
    if (clicked && editable && !st.editing && !in.mouseReleased(SDL_BUTTON_LEFT)) st.startEdit = true;
    if (st.startEdit && editable && ui.acceptsInput()) {
        ui.editText(name);
        st.editing = true;
    }
    st.startEdit = false;
    const bool focus = ui.focused(name);
    if (!editable) st.editing = false;
    if (st.editing && !ui.editing(name)) st.editing = false;  // the edit ended elsewhere (2.162.1: or went to another field)
    st.caret = std::min(st.caret, text.size());
    st.anchor = std::min(st.anchor, text.size());
    const bool over = ui.mouseOver(r);
    auto clampScroll = [&]() { st.scroll = std::clamp(st.scroll, 0.0f, std::max(0.0f, L.contentH - L.text.h)); };
    auto cpAtMouse = [&]() -> size_t {
        const Vec2 m = in.mousePos();
        if (rows.empty()) return 0;
        const int ri = std::clamp(static_cast<int>(std::floor((m.y - L.text.y + st.scroll) / L.lineH)), 0, static_cast<int>(rows.size()) - 1);
        const Row& row = rows[static_cast<size_t>(ri)];
        const int col = std::clamp(static_cast<int>(std::lround((m.x - L.text.x) / L.cell)), 0, static_cast<int>(row.cpEnd - row.cpStart));
        return row.cpStart + static_cast<size_t>(col);
    };
    auto showCaret = [&]() {
        const size_t ri = rowOf(rows, cpIndexOf(cps, st.caret));
        const float y = static_cast<float>(ri) * L.lineH;
        if (y < st.scroll) st.scroll = y;
        if (y + L.lineH > st.scroll + L.text.h) st.scroll = y + L.lineH - L.text.h;
        clampScroll();
    };
    if (st.scrollTo > 0) {
        for (size_t i = 0; i < rows.size(); ++i)
            if (rows[i].line == st.scrollTo - 1) {
                st.scroll = static_cast<float>(i) * L.lineH - L.text.h * 0.3f;
                break;
            }
        st.scrollTo = 0;
    }
    if (ui.acceptsInput()) {
        // The wheel, over it.
        if (over && in.wheel() != 0.0f) {
            st.scroll -= in.wheel() * L.lineH * 3.0f;
            ui.claimWheel(r);
        }
        // The scroll bar held with the mouse.
        if (L.bar.w > 0.0f) {
            const float thumbH = std::max(ui.s(24), L.bar.h * L.text.h / std::max(L.contentH, 1.0f));
            const float maxScroll = std::max(1.0f, L.contentH - L.text.h);
            const float thumbY = L.bar.y + (L.bar.h - thumbH) * (st.scroll / maxScroll);
            if (in.mousePressed(SDL_BUTTON_LEFT) && ui.mouseOver(L.bar)) {
                st.scrollDrag = true;
                const float my = in.mousePos().y;
                st.scrollGrab = (my >= thumbY && my <= thumbY + thumbH) ? my - thumbY : thumbH * 0.5f;
            }
            if (st.scrollDrag) {
                if (!in.mouseDown(SDL_BUTTON_LEFT)) st.scrollDrag = false;
                else st.scroll = (in.mousePos().y - st.scrollGrab - L.bar.y) / std::max(1.0f, L.bar.h - thumbH) * maxScroll;
            }
        }
        // Selecting with the mouse (never over the bar).
        const bool inText = over && !(L.bar.w > 0.0f && ui.mouseOver(L.bar));
        if (in.mousePressed(SDL_BUTTON_LEFT) && inText) {
            st.caret = cps[std::min(cpAtMouse(), cps.size() - 1)];
            if (!in.shift()) st.anchor = st.caret;
            st.dragging = true;
            if (editable && !st.editing) {  // a click in an editable code: its edit (again)
                ui.editText(name);
                st.editing = true;
            }
        } else if (st.dragging && in.mouseDown(SDL_BUTTON_LEFT)) {
            st.caret = cps[std::min(cpAtMouse(), cps.size() - 1)];
            const float my = in.mousePos().y;
            // Dragged above or below: it scrolls, 30 lines a second whatever the frame rate.
            const float by = L.lineH * 30.0f * std::min(ui.dt(), 0.1f);
            if (my < L.text.y) st.scroll -= by;
            if (my > L.text.bottom()) st.scroll += by;
        } else if (!in.mouseDown(SDL_BUTTON_LEFT)) {
            st.dragging = false;
        }
        if (st.editing && in.mousePressed(SDL_BUTTON_LEFT) && !over) {
            st.editing = false;
            ui.stopEditing();
        }
        const bool mine = focus || st.editing || st.dragging || (over && in.mouseDown(SDL_BUTTON_LEFT));
        const bool ctrl = in.ctrl(), shift = in.shift();
        if (mine || st.caret != st.anchor) {
            if (ctrl && in.shortcutPressed(SDLK_A) && (focus || st.editing)) {
                st.anchor = 0;
                st.caret = text.size();
            }
            if (ctrl && in.shortcutPressed(SDLK_C)) {
                const std::string part = codeSelection(text, st);
                if (!part.empty()) SDL_SetClipboardText(part.c_str());
            }
        }
        if (st.editing) {
            ui.consumeNavigation(true, true);
            auto delSel = [&]() {
                if (st.caret == st.anchor) return false;
                const size_t a = std::min(st.caret, st.anchor), b = std::max(st.caret, st.anchor);
                text.erase(a, b - a);
                st.caret = st.anchor = a;
                return true;
            };
            auto insert = [&](const std::string& s) {
                delSel();
                if (s.empty() || text.size() + s.size() > st.maxBytes) return;
                text.insert(st.caret, s);
                st.caret += s.size();
                st.anchor = st.caret;
                changed = true;
            };
            auto move = [&](size_t to) {
                st.caret = to;
                if (!shift) st.anchor = st.caret;
            };
            if (!in.textInput().empty()) insert(clean(in.textInput().c_str()));
            if (ctrl && in.shortcutPressed(SDLK_X)) {
                const std::string part = codeSelection(text, st);
                if (!part.empty()) {
                    SDL_SetClipboardText(part.c_str());
                    changed |= delSel();
                }
            }
            if (ctrl && in.shortcutPressed(SDLK_V))
                if (char* clip = SDL_GetClipboardText()) {
                    insert(clean(clip));
                    SDL_free(clip);
                }
            cps = codePoints(text);
            rows = rowsOf(text, cps, L.columns);
            size_t cp = cpIndexOf(cps, st.caret);
            if (in.keyPressed(SDL_SCANCODE_RETURN) || in.keyPressed(SDL_SCANCODE_KP_ENTER)) {
                // A new line with the indentation of this one.
                size_t ls = text.rfind('\n', st.caret == 0 ? std::string::npos : st.caret - 1);
                ls = ls == std::string::npos ? 0 : ls + 1;
                size_t ind = ls;
                while (ind < text.size() && text[ind] == ' ' && ind < st.caret) ++ind;
                insert("\n" + std::string(ind - ls, ' '));
            }
            if (in.keyPressed(SDL_SCANCODE_TAB)) insert("  ");
            if (in.keyPressed(SDL_SCANCODE_BACKSPACE)) {
                if (!delSel() && st.caret > 0) {
                    const size_t from = cps[cp - 1];
                    text.erase(from, st.caret - from);
                    st.caret = st.anchor = from;
                }
                changed = true;
            }
            if (in.keyPressed(SDL_SCANCODE_DELETE)) {
                if (!delSel() && st.caret < text.size()) text.erase(st.caret, cps[cp + 1] - st.caret);
                changed = true;
            }
            cps = codePoints(text);
            rows = rowsOf(text, cps, L.columns);
            cp = cpIndexOf(cps, st.caret);
            const size_t ri = rowOf(rows, cp);
            const int col = rows.empty() ? 0 : static_cast<int>(cp - rows[ri].cpStart);
            auto toRow = [&](int target) {
                if (rows.empty()) return;
                const size_t t = static_cast<size_t>(std::clamp(target, 0, static_cast<int>(rows.size()) - 1));
                const size_t c = rows[t].cpStart + std::min(static_cast<size_t>(col), rows[t].cpEnd - rows[t].cpStart);
                move(cps[c]);
            };
            const int page = std::max(1, static_cast<int>(L.text.h / L.lineH) - 1);
            if (in.keyPressed(SDL_SCANCODE_LEFT)) {
                if (!shift && st.caret != st.anchor) move(std::min(st.caret, st.anchor));
                else if (cp > 0) move(cps[cp - 1]);
            }
            if (in.keyPressed(SDL_SCANCODE_RIGHT)) {
                if (!shift && st.caret != st.anchor) move(std::max(st.caret, st.anchor));
                else if (cp + 1 < cps.size()) move(cps[cp + 1]);
            }
            if (in.keyPressed(SDL_SCANCODE_UP)) toRow(static_cast<int>(ri) - 1);
            if (in.keyPressed(SDL_SCANCODE_DOWN)) toRow(static_cast<int>(ri) + 1);
            if (in.keyPressed(SDL_SCANCODE_PAGEUP)) toRow(static_cast<int>(ri) - page);
            if (in.keyPressed(SDL_SCANCODE_PAGEDOWN)) toRow(static_cast<int>(ri) + page);
            if (in.keyPressed(SDL_SCANCODE_HOME) && !rows.empty()) move(ctrl ? 0 : cps[rows[ri].cpStart]);
            if (in.keyPressed(SDL_SCANCODE_END) && !rows.empty()) move(ctrl ? text.size() : cps[rows[ri].cpEnd]);
            if (in.keyPressed(SDL_SCANCODE_ESCAPE)) {
                st.editing = false;
                ui.stopEditing();
            }
            if (st.editing && (changed || in.keyPressed(SDL_SCANCODE_LEFT) || in.keyPressed(SDL_SCANCODE_RIGHT) || in.keyPressed(SDL_SCANCODE_UP) ||
                               in.keyPressed(SDL_SCANCODE_DOWN) || in.keyPressed(SDL_SCANCODE_PAGEUP) || in.keyPressed(SDL_SCANCODE_PAGEDOWN) ||
                               in.keyPressed(SDL_SCANCODE_HOME) || in.keyPressed(SDL_SCANCODE_END)))
                showCaret();
        } else if (focus && !in.ctrl()) {
            // The keyboard or a gamepad reads it: Haut / Bas scroll, then move on at its ends.
            const float maxScroll = std::max(0.0f, L.contentH - L.text.h);
            if (in.menuPressed(Action::MenuDown) && st.scroll < maxScroll - 0.5f) {
                st.scroll += L.lineH * 3.0f;
                ui.consumeNavigation(false, true);
            }
            if (in.menuPressed(Action::MenuUp) && st.scroll > 0.5f) {
                st.scroll -= L.lineH * 3.0f;
                ui.consumeNavigation(false, true);
            }
        }
    }
    clampScroll();
    st.caret = std::min(st.caret, text.size());
    st.anchor = std::min(st.anchor, text.size());

    // ---------------------------------------------------------------- drawing
    Renderer& rr = ui.r();
    const UITheme& th = ui.theme();
    art.panel(r, ui.s(8), st.editing ? Color{8, 12, 26, 250} : Color{10, 14, 30, 240});
    art.rim(r, ui.s(8), st.editing ? th.accent : focus ? th.accent.withAlpha(170) : th.border, std::max(1.0f, ui.s(st.editing ? 2.0f : 1.0f)));
    art.flat({L.gutter.x - ui.s(4), r.y + ui.s(2), L.gutter.w + ui.s(6), r.h - ui.s(4)}, 0.0f, Color{16, 22, 44, 200});
    rr.pushClip({r.x + ui.s(2), L.text.y, r.w - ui.s(4), L.text.h});
    const size_t first = static_cast<size_t>(std::max(0.0f, std::floor(st.scroll / L.lineH)));
    const size_t selA = cpIndexOf(cps, std::min(st.caret, st.anchor)), selB = cpIndexOf(cps, std::max(st.caret, st.anchor));
    const size_t caretCp = cpIndexOf(cps, st.caret);
    const size_t caretRow = st.editing ? rowOf(rows, caretCp) : rows.size();
    std::vector<Tok> toks;
    i18n::Verbatim code;  // the code as it is, never translated
    for (size_t i = first; i < rows.size(); ++i) {
        const float y = L.text.y + static_cast<float>(i) * L.lineH - st.scroll;
        if (y > L.text.bottom()) break;
        const Row& row = rows[i];
        if (st.markLine > 0 && row.line == st.markLine - 1) art.flat({L.text.x - ui.s(4), y, L.text.w + ui.s(4), L.lineH}, 0.0f, th.danger.withAlpha(60));
        if (row.first)
            ui.label(std::to_string(row.line + 1), {L.gutter.right(), y + L.lineH * 0.5f}, fontSize * 0.9f,
                     st.markLine == row.line + 1 ? th.danger : th.textDim.withAlpha(150), Align::Right, FontFace::Body, VAlign::Middle);
        // The selection behind the text (a selected line break: one more cell).
        const size_t a = std::max(selA, row.cpStart), b = std::min(selB, row.cpEnd + (row.cpEnd < cps.size() - 1 ? 1 : 0));
        if (selA != selB && a < b)
            art.flat({L.text.x + static_cast<float>(a - row.cpStart) * L.cell, y, static_cast<float>(b - a) * L.cell, L.lineH}, 0.0f, th.accent.withAlpha(80));
        colourLine(text, cps, row.cpStart, row.cpEnd, toks);
        for (size_t c = row.cpStart; c < row.cpEnd; ++c) {
            const size_t from = cps[c], to = cps[c + 1];
            if (text[from] == ' ') continue;
            const Tok t = toks[c - row.cpStart];
            const Color col = t == Tok::Key ? th.accent : t == Tok::Str ? th.warm : t == Tok::Num ? Color{196, 150, 255, 255}
                              : t == Tok::Word ? Color{120, 200, 255, 255} : t == Tok::Punct ? th.textDim : th.text;
            TextStyle ts;
            ts.face = FontFace::Body;
            ts.size = L.fontPx;
            ts.color = col;
            ts.align = Align::Center;
            ts.valign = VAlign::Middle;
            ui.text().draw(std::string_view(text).substr(from, to - from), {L.text.x + (static_cast<float>(c - row.cpStart) + 0.5f) * L.cell, y + L.lineH * 0.5f},
                           ts);
        }
        if (st.editing && std::fmod(ui.time(), 1.0f) < 0.6f && caretRow == i)
            art.flat({L.text.x + static_cast<float>(caretCp - row.cpStart) * L.cell - ui.s(1), y + ui.s(2), ui.s(2), L.lineH - ui.s(4)}, 0.0f, th.accent);
    }
    rr.popClip();
    if (L.bar.w > 0.0f) {
        const float thumbH = std::max(ui.s(24), L.bar.h * L.text.h / std::max(L.contentH, 1.0f));
        const float maxScroll = std::max(1.0f, L.contentH - L.text.h);
        const float thumbY = L.bar.y + (L.bar.h - thumbH) * (st.scroll / maxScroll);
        art.panel(L.bar, L.bar.w * 0.5f, Color{20, 28, 52, 220});
        art.panel({L.bar.x, thumbY, L.bar.w, thumbH}, L.bar.w * 0.5f, (st.scrollDrag || ui.mouseOver(L.bar)) ? th.accent : th.accent.withAlpha(140));
    }
    (void)hovered;
    return changed;
}

}  // namespace cosmic
