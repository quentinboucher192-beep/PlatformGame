#include "engine/core/FramePacer.h"

namespace cosmic {

int fpsChoiceIndex(int limit) {
    for (int i = 0; i < kFpsChoiceCount; ++i)
        if (kFpsChoices[i] == limit) return i;
    return 0;
}

int sanitizeFpsLimit(int limit) { return kFpsChoices[fpsChoiceIndex(limit)]; }

void FramePacer::setLimit(int fps) {
    limit_ = fps > 0 ? fps : 0;
    periodNs_ = limit_ > 0 ? 1'000'000'000ull / static_cast<uint64_t>(limit_) : 0;
    deadlineNs_ = 0;
}

FramePacer::Wait FramePacer::plan(uint64_t nowNs) {
    Wait w;
    if (periodNs_ == 0) return w;
    if (deadlineNs_ == 0) deadlineNs_ = nowNs;  // the first frame: its rhythm starts now
    deadlineNs_ += periodNs_;
    if (deadlineNs_ <= nowNs) {
        // Late: no wait. More than a period late (a slow frame, a loading): a new rhythm from now,
        // never a burst of frames to catch up.
        if (nowNs - deadlineNs_ >= periodNs_) deadlineNs_ = nowNs;
        return w;
    }
    w.sleepNs = sleepPart(deadlineNs_ - nowNs);
    w.untilNs = deadlineNs_;
    return w;
}

}  // namespace cosmic
