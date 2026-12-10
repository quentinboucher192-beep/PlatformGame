#pragma once

// Images par seconde (docs/PERFORMANCE.md): the cap of the frames drawn, chosen in
// Paramètres › Graphismes. The 120 Hz simulation never depends on it (Application::kFixedHz):
// only the number of pictures drawn between two of its steps changes, the drawn positions being
// interpolated between the two last steps (Scene::render's alpha).
//
//   kFpsUnlimited   as fast as the computer draws (no vertical synchronisation, no wait);
//   kFpsVSync       the screen's own rate (vertical synchronisation);
//   any other       a cap: the frame ends waiting for its deadline, mostly asleep, the last
//                   moment (kSpinNs) in a precise wait, so that the cap costs no processor core.
//
// The pacer itself is pure arithmetic over a nanosecond clock (tests/test_perf.cpp): the loop asks
// it how long to sleep and until when to wait.

#include <cstdint>

namespace cosmic {

inline constexpr int kFpsUnlimited = 0;
inline constexpr int kFpsVSync = -1;
/// The choices of the setting, in its order (« Illimitées », « Synchronisation verticale », then the caps).
inline constexpr int kFpsChoices[] = {kFpsUnlimited, kFpsVSync, 60, 120, 144, 165, 240};
inline constexpr int kFpsChoiceCount = static_cast<int>(sizeof(kFpsChoices) / sizeof(kFpsChoices[0]));
/// A window in the background (minimised): never more than this many frames per second.
inline constexpr int kFpsBackground = 30;

/// The index of `limit` among kFpsChoices (0: unlimited for a value that is not a choice).
int fpsChoiceIndex(int limit);
/// A saved value made valid: one of kFpsChoices, else « Illimitées ».
int sanitizeFpsLimit(int limit);

class FramePacer {
public:
    /// The last part of a wait done by checking the clock rather than sleeping (sleeps are
    /// rounded up by the system by up to about a millisecond).
    static constexpr uint64_t kSpinNs = 1'200'000;

    /// 0 (or less): no cap. Starts a new rhythm at the next frame.
    void setLimit(int fps);
    int limit() const { return limit_; }
    bool active() const { return periodNs_ > 0; }
    uint64_t periodNs() const { return periodNs_; }

    struct Wait {
        uint64_t sleepNs = 0;   // asleep first
        uint64_t untilNs = 0;   // then waiting (precise) until this time; 0: no wait at all
    };
    /// At the end of a frame drawn at `nowNs`: how to wait for the next frame's start. The
    /// deadlines follow one another exactly (the average rate is the cap); a frame late by more
    /// than one period starts a new rhythm from now (no burst to catch up).
    Wait plan(uint64_t nowNs);
    /// The sleep part of a wait of `remainingNs` (what is left for the precise wait: kSpinNs).
    static uint64_t sleepPart(uint64_t remainingNs) { return remainingNs > kSpinNs ? remainingNs - kSpinNs : 0; }

private:
    int limit_ = 0;
    uint64_t periodNs_ = 0;
    uint64_t deadlineNs_ = 0;  // the start of the next frame (0: none yet)
};

}  // namespace cosmic
