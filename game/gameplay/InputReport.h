#pragma once

// 2.132 (docs/PERFORMANCE.md « Ce qu'un rapport contient »): the inputs a step of the simulation took, kept for the
// reports (the last ones, engine/core/DiagState.h). Read only: the simulation never sees it. The 16 bytes, in this
// order: held, pressed, released (32 bits each, little-endian, a bit per Action), moveX, moveY, flags, choice.

#include <cstdint>
#include <cstring>

#include "engine/core/DiagState.h"
#include "game/gameplay/InputFrame.h"

namespace cosmic {

inline void noteInputForReports(uint64_t step, int player, const InputFrame& f) {
    uint8_t b[16];
    for (int i = 0; i < 4; ++i) {
        b[i] = static_cast<uint8_t>(f.held >> (8 * i));
        b[4 + i] = static_cast<uint8_t>(f.pressed >> (8 * i));
        b[8 + i] = static_cast<uint8_t>(f.released >> (8 * i));
    }
    b[12] = static_cast<uint8_t>(f.moveX);
    b[13] = static_cast<uint8_t>(f.moveY);
    b[14] = f.flags;
    b[15] = f.choice;
    diag::noteInput(step, player, b, static_cast<int>(sizeof b));
}

}  // namespace cosmic
