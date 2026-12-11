#pragma once

// 2.132: the history of every frame since the game was launched (docs/PERFORMANCE.md « Courbe en
// direct »), kept by the performance monitor (Perf.h) on the main thread, without any allocation nor
// lock, in a bounded memory (a fixed size, about 0.7 MB, whatever the session lasts):
//   · level 0: the last kFrames frames, one by one (their end and their duration);
//   · level 1: the last hour, second by second (average, shortest and longest frame, hitches, stalls);
//   · level 2: the whole session in kSession slots, 10 s each at first; when they are all used, two
//     neighbours merge into one (20 s, then 40 s…): the launch is always there, only coarser.
// ADMINISTRATION › Rapports draws its live curve from it (columns), and the FPS display of the game
// (ui/widgets/FpsPill.h) its figures (live()). TimeWindow is the part of the session a curve shows,
// scrolled back to the launch and zoomed (a pure rule, tested on its own).

#include <cstdint>

namespace cosmic::perf {

/// Frames together: their count, total, shortest, longest, hitches and stalls (exact: merged by sums).
struct Bucket {
    double sumMs = 0.0;
    float minMs = 0.0f, maxMs = 0.0f;
    uint32_t frames = 0;
    uint32_t hitches = 0, stalls = 0;
    void add(float ms);
    void merge(const Bucket& o);
    float avgMs() const { return frames ? static_cast<float>(sumMs / frames) : 0.0f; }
    /// The frames per second of the average frame (0 without frames).
    float avgFps() const { return sumMs > 0.0 ? static_cast<float>(1000.0 * frames / sumMs) : 0.0f; }
};

/// One column of a curve: the frames that ended in [t0, t1).
struct Column {
    double t0 = 0.0, t1 = 0.0;
    /// The span the data merged in it really covers (a slot of 40 s drawn over several columns: its 40 s).
    double spanT0 = 0.0, spanT1 = 0.0;
    Bucket b;
    /// A single frame (level 0): when it ended; else -1.
    double frameEndS = -1.0;
};

/// A hitch (≥ kHitchMs) of the session: when it started, how long, the action that caused it.
struct HitchMark {
    double atS = 0.0;
    float ms = 0.0f;
    const char* what = nullptr;  // a string literal (PERF_SCOPE), nullptr: none measured
};

class FrameHistory {
public:
    static constexpr int kFrames = 1 << 15;        // the last frames, one by one
    static constexpr int kSeconds = 3600;          // the last hour, second by second
    static constexpr int kSession = 2048;          // the whole session
    static constexpr double kSessionSlotS = 10.0;  // a slot of level 2 at first
    static constexpr int kMarks = 4096;            // the last hitches
    static constexpr int kLiveSample = 4096;       // the frames the 1 % low is computed on, at most
    static constexpr double kLiveWindowS = 0.5;    // the instant figures: the last half second
    static constexpr double kLowWindowS = 5.0;     // the 1 % low: the last five seconds

    FrameHistory() { reset(); }
    void reset();

    // ------------------------------------------------------------------ main thread
    /// A frame of `ms` ended at `endS` (seconds since the launch, never decreasing). `culprit`: the
    /// action that caused a hitch (ignored below kHitchMs).
    void push(double endS, float ms, const char* culprit = nullptr);

    uint64_t frames() const { return count_; }
    /// The time of every frame together (ms): the average of the session is frames() / totalMs().
    double totalMs() const { return totalMs_; }
    /// The end of the last frame (seconds since the launch; 0 before any).
    double nowS() const { return lastEnd_; }
    /// The width of a slot of level 2 now (10 s, 20 s, 40 s…).
    double sessionSlotS() const { return slotS_; }
    /// The earliest time a level still has frame by frame (0), second by second (1): the launch for 2.
    double coveredFrom(int level) const;
    /// The finest level that still holds `t0` (0, 1 or 2).
    int levelFor(double t0) const;
    /// `n` columns over [t0, t1), from the finest level that holds t0 (no allocation). Returns that level.
    int columns(double t0, double t1, Column* out, int n) const;
    /// The hitches that started in [t0, t1) (the last kMarks of the session), oldest first; returns
    /// how many were written in `out` (at most `max`).
    int marks(double t0, double t1, HitchMark* out, int max) const;
    /// Every hitch and stall of the session (counted even when their marks are gone).
    uint64_t hitches() const { return hitchesTotal_; }
    uint64_t stalls() const { return stallsTotal_; }

    /// The figures of now: frames per second and frame time over the last half second, the « 1 % bas »
    /// (the frames per second of the 1 % slowest frames of the last five seconds, their average). Recomputed at most
    /// every 250 ms of frames (a partial sort of a fixed sample: no allocation).
    struct Live {
        float fps = 0.0f, ms = 0.0f, low1Fps = 0.0f;
        bool valid = false;
    };
    const Live& live();

private:
    struct Second {
        int64_t index = -1;  // the second it holds (-1: none)
        Bucket b;
    };
    void addSession(double endS, float ms);

    // Level 0.
    double end_[kFrames];
    float ms_[kFrames];
    uint64_t count_ = 0;
    double lastEnd_ = 0.0;
    double totalMs_ = 0.0;
    // Level 1.
    Second seconds_[kSeconds];
    int64_t lastSecond_ = -1;
    // Level 2.
    Bucket session_[kSession];
    double slotS_ = kSessionSlotS;
    // The hitches.
    HitchMark marks_[kMarks];
    uint64_t markCount_ = 0;
    uint64_t hitchesTotal_ = 0, stallsTotal_ = 0;
    // The live figures.
    Live live_;
    double liveAt_ = -1.0;
    float scratch_[kLiveSample];
};

/// The part of the session a curve shows: [end − span, end] (seconds since the launch). « En direct »
/// (live) follows the last frame; scrolling back stops following, until the end is reached again.
struct TimeWindow {
    static constexpr double kMinSpan = 1.0;  // the deepest zoom
    double span = 60.0;  // wanted (the session may still be shorter)
    double end = 0.0;
    bool live = true;

    /// The span shown when the session lasts `now` seconds.
    double shownSpan(double now) const;
    double start(double now) const { return end - shownSpan(now); }
    /// The session lasts `now`: followed while live, else kept inside [0, now].
    void update(double now);
    /// Zoomed by `factor` (below 1: closer) keeping the time `anchor` where it is on screen (live: the
    /// right edge stays the last frame).
    void zoom(double factor, double anchor, double now);
    /// Moved by `seconds` (below 0: back in time). Back at the last frame: live again.
    void pan(double seconds, double now);
    void goLive(double now);
    /// The beginning of the session (the launch) at the left edge.
    void goStart(double now);
};

}  // namespace cosmic::perf
