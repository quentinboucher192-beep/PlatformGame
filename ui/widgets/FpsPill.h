#pragma once

// 2.132: « Afficher les FPS » (Paramètres › Graphismes), the same everywhere a run is played or watched
// (alone, the tutorial, a challenge, a section or boss training, a team on one PC, on the local network or
// online, a raid, a replay, the Sum of Best, a player watched): a dark pill with the frames per second of
// now, the time of a frame and the « 1 % bas » (perf::FrameHistory::live()), drawn last, over everything.
//
// Its place is measured, never guessed: the first corner of the screen (bottom left, bottom right, top right,
// top left, then the middle of the bottom and of the top) free of what the scene draws there for good (its
// HUD's blocks, its banners, its panels), moved away from the edge past them when they take the corner; the
// place of the previous frame is kept while it stays free (the pill never jumps). What moves over the
// picture (the arrows towards the enemies, the names of the powers, the floating bars of the bosses, the
// banners placed in a free spot) keeps off it: each scene adds rect() to its lists of places kept clear.
// Display only: nothing of a run depends on it.

#include <cstdint>
#include <string>
#include <vector>

#include "engine/core/Math.h"

namespace cosmic {

class UIContext;

class FpsPill {
public:
    /// The box of the pill this frame (empty: the setting is off).
    const Rect& rect() const { return rect_; }
    /// Places the pill for this frame, off `taken` (the scene's blocks that stay); `on`: the setting.
    void layout(UIContext& ui, bool on, const std::vector<Rect>& taken);
    /// Draws it at rect() with the figures of now (nothing when it is off).
    void draw(UIContext& ui);
    /// Tests: the texts it drew the last time (as shown).
    const std::vector<std::string>& texts() const { return texts_; }
    /// Tests: the pill drawn last by any scene (its box, its texts as shown) and how many were drawn.
    static const Rect& lastDrawnRect();
    static const std::vector<std::string>& lastDrawnTexts();
    static uint64_t drawCount();

    /// Its size (measured from its widest figures in the language shown: it never changes with them).
    static Vec2 size(UIContext& ui);
    /// The rule of its place (tests): `screen`, the pill's `size`, the `margin` from the edges and between
    /// blocks, the blocks `taken`, the place of the previous frame (kept while free).
    static Rect place(const Rect& screen, Vec2 size, float margin, const std::vector<Rect>& taken, const Rect& previous);

private:
    Rect rect_, previous_;
    std::vector<std::string> texts_;
};

}  // namespace cosmic
