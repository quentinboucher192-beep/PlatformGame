#pragma once

// What the screens of L'Outremonde share (OutremondeScreens.cpp, OutremondeArmure.cpp): their colours, a line fitted to its
// room, a button drawn here. Included by those .cpp files only.

#include <algorithm>
#include <string>

#include "engine/core/I18n.h"
#include "engine/core/Math.h"
#include "ui/widgets/UIContext.h"

namespace cosmic::outremonde::outils {

inline constexpr Color kOr{242, 195, 107, 255};
inline constexpr Color kCyan{57, 240, 216, 255};
inline constexpr Color kCase{14, 22, 46, 235};
inline constexpr Color kBord{58, 74, 114, 255};

inline float readable(UIContext& ui, float ref) { return std::max(ref, 11.5f / ui.scale()); }
inline float width(UIContext& ui, const std::string& t, FontFace face, float size) { return ui.text().measure(t, face, ui.s(size)).x; }
inline float lineHeight(UIContext& ui, FontFace face, float size) {
    i18n::Verbatim sample;  // not a text of the game
    return ui.text().measure("Éj", face, ui.s(size)).y;
}

/// One line, fitted then shortened to `room` pixels, its middle at `pos.y`.
inline void ligne(UIContext& ui, const std::string& t, Vec2 pos, float size, float room, Color c, FontFace face = FontFace::Body, Align a = Align::Left) {
    if (room <= 4.0f || t.empty()) return;
    const float fs = ui.fitFont(t, face, size, room, 0.8f);
    ui.label(ui.elide(t, face, fs, room), pos, fs, c, a, face, VAlign::Middle);
}

/// A button drawn here (its label fitted to it); true when pressed while enabled.
inline bool bouton(UIContext& ui, const std::string& id, const Rect& r, const std::string& text, bool enabled, float size) {
    const bool pressed = ui.hotspot(id, r) && enabled;
    const bool on = ui.focused(id);
    const float rad = std::min(r.h * 0.25f, ui.s(8));
    ui.r().fillRoundedRect(r, rad, !enabled ? Color{14, 20, 40, 200} : on ? Color{30, 70, 104, 255} : Color{18, 28, 56, 255});
    ui.r().drawRoundedRect(r, rad, on ? (enabled ? kCyan : ui.theme().textDim) : kBord, std::max(1.0f, ui.s(1.5f)));
    ligne(ui, text, r.center(), size, r.w - ui.s(20), !enabled ? ui.theme().textDim.withAlpha(150) : on ? Color::white() : ui.theme().text, FontFace::Bold,
          Align::Center);
    return pressed;
}

}  // namespace cosmic::outremonde::outils
