#pragma once

// 2.112: the pause menu redesigned (ui/screens/PauseMenu.h, README « Menu pause »), measured. The same frame in every
// mode: a header (PAUSE, the mode's chip, the level and the run's clock), the three actions in a column on the left
// (REPRENDRE, RECOMMENCER, QUITTER at the bottom), the tabs on the right (their bar, then their content), the hints at
// the bottom; online, a red banner over the panel. The comfortable sizes are those of the approved mockup (1280 x 720
// times 1.5, in reference pixels of a 1920 x 1080 window); a short window shrinks the bands and the plates together
// (never under their tightest sizes), a narrow one the panel and its left column: nothing leaves the window, nothing
// overlaps. Everything here is in screen pixels.

#include "engine/core/Math.h"

namespace cosmic {

struct PauseMenuLayout {
    float k = 0.0f;   // 0: the comfortable sizes .. 1: the tightest (a short window)
    float unit = 1.0f;  // screen pixels per reference pixel (UIContext::scale)
    Rect banner;      // online: the red banner over the panel (empty otherwise)
    Rect panel;
    Rect header;      // PAUSE, the chip, the level and the run's clock
    Rect actions;     // the left column (its plates; QUITTER at its bottom)
    Rect side;        // the right column: the tab bar, then the content
    Rect tabs;
    Rect content;
    Rect footer;      // the hints
    float pad = 0.0f;     // the panel's inner margin on the sides
    float resumeH = 0.0f;  // REPRENDRE (its help line under its label)
    float plateH = 0.0f;   // RECOMMENCER, QUITTER
    float choiceH = 0.0f;  // RECOMMENCER with a choice on its second line
    float gap = 0.0f;      // between the plates
    float blockGap = 0.0f;  // between the blocks of a tab
    float rowH = 0.0f;      // a row of a tab (its title, its description)
    float titleSize = 0.0f;  // « PAUSE » (Title face, pixels)
    float clockSize = 0.0f;  // the run's clock (Title face, pixels)
    /// What the plates of the column take: REPRENDRE, RECOMMENCER (`restart`; `choice`: with its choice), QUITTER.
    float actionsHeight(bool restart, bool choice) const;
};

/// The layout in a window of `screenW` x `screenH` pixels at UI scale `scale`; `banner`: the online banner above.
PauseMenuLayout pauseMenuLayout(float screenW, float screenH, float scale, bool banner);

/// « Succès suivis » in the tab « Partie »: how its rows fit the room left (`room`, pixels) at `unit`.
struct PauseTrackedFit {
    float headerH = 0.0f;  // the section's title line (and its button)
    float rowH = 0.0f;     // one achievement: its name and numbers, its description when `description`, its bar
    float noteH = 0.0f;    // « * compté après la partie, pas pendant »
    float emptyH = 0.0f;   // none followed: the line inviting to follow some
    bool description = true;
    int rows = 0;          // the rows shown (the others are counted on a line, « + n autres »)
    bool more = false;     // that line is shown
    float height = 0.0f;   // all of it
};
/// `followed` achievements followed (`note`: one of them is counted after the run only).
PauseTrackedFit pauseTrackedFit(int followed, bool note, float room, float unit);

}  // namespace cosmic
