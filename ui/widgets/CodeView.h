#pragma once
// A block of code (JSON) shown as it is (never translated): fixed-width cells (each character centred in a cell
// of the same width, so the columns line up with the game's fonts), line numbers, long lines wrapped, a scroll
// bar, simple colours (keys, strings, numbers). Text is selected with the mouse (click, drag, Maj+click) and
// copied with Ctrl+C (Ctrl+A: everything). Editable when asked: typing, Entrée (keeps the indentation), Tab
// (two spaces), arrows, Origine / Fin, Pg.préc. / Pg.suiv., Ctrl+X / C / V / A, Échap to stop; a click
// elsewhere stops too. With the keyboard or a gamepad, Haut / Bas scroll it while it has the focus (then move
// on at its ends).

#include <string>
#include <vector>

#include "engine/core/Math.h"

namespace cosmic {

class UIContext;

struct CodeViewState {
    size_t caret = 0, anchor = 0;  // byte offsets (on code point boundaries): the selection runs between them
    float scroll = 0.0f;           // pixels
    bool dragging = false;
    bool scrollDrag = false;
    float scrollGrab = 0.0f;
    bool editing = false;
    bool startEdit = false;  // asked: the edit starts at the next frame (« Modifier le code »)
    int markLine = 0;     // 1-based line highlighted (an error), 0 for none
    int scrollTo = 0;     // asked: that line shown at the next frame (1-based), 0 for none
    size_t maxBytes = 256 * 1024;
};

/// The cut of the view (tests: every row fits, nothing goes past its rect).
struct CodeViewLayout {
    Rect text;          // where the code is drawn
    Rect gutter;        // the line numbers
    Rect bar;           // the scroll bar's lane ({} when everything fits)
    float cell = 0.0f;  // width of a cell
    float lineH = 0.0f;
    float fontPx = 0.0f;
    int columns = 0;    // cells per row
    int rows = 0;       // visual rows (wrapped lines)
    float contentH = 0.0f;
};

CodeViewLayout codeViewLayout(UIContext& ui, const Rect& r, const std::string& text, float fontSize = 14.0f);

/// Draws `text` in `r` (its focus stop is `name`). `editable`: it may be edited (Entrée / a click starts the
/// edit when the caller asks st.editing; returns true when `text` changed). Ctrl+C copies the selection.
bool codeView(UIContext& ui, const std::string& name, const Rect& r, std::string& text, CodeViewState& st, bool editable, float fontSize = 14.0f);

/// The selection of `st` in `text` ("" when none).
std::string codeSelection(const std::string& text, const CodeViewState& st);

}  // namespace cosmic
