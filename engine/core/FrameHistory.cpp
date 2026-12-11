#include "engine/core/FrameHistory.h"

#include <algorithm>
#include <cmath>

#include "engine/core/Perf.h"

namespace cosmic::perf {

void Bucket::add(float ms) {
    if (frames == 0) minMs = maxMs = ms;
    else minMs = std::min(minMs, ms), maxMs = std::max(maxMs, ms);
    sumMs += ms;
    ++frames;
    if (ms >= kHitchMs) ++hitches;
    if (ms >= kStallMs) ++stalls;
}

void Bucket::merge(const Bucket& o) {
    if (o.frames == 0) return;
    if (frames == 0) {
        *this = o;
        return;
    }
    sumMs += o.sumMs;
    minMs = std::min(minMs, o.minMs);
    maxMs = std::max(maxMs, o.maxMs);
    frames += o.frames;
    hitches += o.hitches;
    stalls += o.stalls;
}

void FrameHistory::reset() {
    std::fill(std::begin(end_), std::end(end_), 0.0);
    std::fill(std::begin(ms_), std::end(ms_), 0.0f);
    count_ = 0;
    lastEnd_ = 0.0;
    totalMs_ = 0.0;
    for (Second& s : seconds_) s = Second{};
    lastSecond_ = -1;
    for (Bucket& b : session_) b = Bucket{};
    slotS_ = kSessionSlotS;
    for (HitchMark& m : marks_) m = HitchMark{};
    markCount_ = 0;
    hitchesTotal_ = stallsTotal_ = 0;
    live_ = {};
    liveAt_ = -1.0;
}

void FrameHistory::addSession(double endS, float ms) {
    auto slotOf = [&] { return static_cast<int64_t>(std::floor(endS / slotS_)); };
    int64_t slot = slotOf();
    while (slot >= kSession) {
        // Every slot used: two neighbours become one, twice as long (the launch is kept, coarser).
        for (int i = 0; i < kSession / 2; ++i) {
            Bucket m = session_[2 * i];
            m.merge(session_[2 * i + 1]);
            session_[i] = m;
        }
        for (int i = kSession / 2; i < kSession; ++i) session_[i] = Bucket{};
        slotS_ *= 2.0;
        slot = slotOf();
    }
    session_[std::max<int64_t>(0, slot)].add(ms);
}

void FrameHistory::push(double endS, float ms, const char* culprit) {
    if (!(endS >= lastEnd_)) endS = lastEnd_;  // never back in time (NaN too)
    if (!(ms >= 0.0f)) ms = 0.0f;
    const size_t i = static_cast<size_t>(count_ % kFrames);
    end_[i] = endS;
    ms_[i] = ms;
    ++count_;
    lastEnd_ = endS;
    totalMs_ += ms;
    const int64_t sec = static_cast<int64_t>(std::floor(endS));
    Second& s = seconds_[static_cast<size_t>(sec % kSeconds)];
    if (s.index != sec) {
        s.index = sec;
        s.b = Bucket{};
    }
    s.b.add(ms);
    lastSecond_ = sec;
    addSession(endS, ms);
    if (ms >= kHitchMs) {
        ++hitchesTotal_;
        if (ms >= kStallMs) ++stallsTotal_;
        marks_[static_cast<size_t>(markCount_ % kMarks)] = {std::max(0.0, endS - static_cast<double>(ms) / 1000.0), ms, culprit};
        ++markCount_;
    }
}

double FrameHistory::coveredFrom(int level) const {
    if (level <= 0) {
        if (count_ <= static_cast<uint64_t>(kFrames)) return 0.0;
        const size_t o = static_cast<size_t>(count_ % kFrames);  // the oldest frame kept
        return std::max(0.0, end_[o] - static_cast<double>(ms_[o]) / 1000.0);
    }
    if (level == 1) return lastSecond_ < kSeconds ? 0.0 : static_cast<double>(lastSecond_ - kSeconds + 1);
    return 0.0;
}

int FrameHistory::levelFor(double t0) const {
    if (t0 >= coveredFrom(0)) return 0;
    if (t0 >= coveredFrom(1)) return 1;
    return 2;
}

int FrameHistory::columns(double t0, double t1, Column* out, int n) const {
    if (n <= 0 || !(t1 > t0)) return levelFor(t0);
    const double cw = (t1 - t0) / n;
    for (int c = 0; c < n; ++c) {
        out[c] = Column{};
        out[c].t0 = t0 + cw * c;
        out[c].t1 = t0 + cw * (c + 1);
    }
    auto into = [&](int c, const Bucket& b, double a, double z) {
        Column& col = out[c];
        if (col.b.frames == 0) col.spanT0 = a, col.spanT1 = z;
        else col.spanT0 = std::min(col.spanT0, a), col.spanT1 = std::max(col.spanT1, z);
        col.b.merge(b);
    };
    // A slot [a, z): in every column whose middle it holds, else in the column of its own middle.
    auto place = [&](const Bucket& b, double a, double z) {
        if (b.frames == 0 || z <= t0 || a >= t1) return;
        int first = static_cast<int>(std::ceil((a - t0) / cw - 0.5));
        int last = static_cast<int>(std::ceil((z - t0) / cw - 0.5)) - 1;
        first = std::max(first, 0);
        last = std::min(last, n - 1);
        if (first > last) {
            const int c = std::clamp(static_cast<int>(std::floor(((a + z) * 0.5 - t0) / cw)), 0, n - 1);
            into(c, b, a, z);
            return;
        }
        for (int c = first; c <= last; ++c) into(c, b, a, z);
    };
    const int level = levelFor(t0);
    if (level == 0) {
        // The frames are in order: the first one that ends at t0 or later, found by halves.
        uint64_t lo = count_ > static_cast<uint64_t>(kFrames) ? count_ - kFrames : 0, hi = count_;
        while (lo < hi) {
            const uint64_t mid = lo + (hi - lo) / 2;
            if (end_[static_cast<size_t>(mid % kFrames)] < t0) lo = mid + 1;
            else hi = mid;
        }
        for (uint64_t k = lo; k < count_; ++k) {
            const size_t i = static_cast<size_t>(k % kFrames);
            const double e = end_[i];
            if (e >= t1) break;
            const int c = std::clamp(static_cast<int>((e - t0) / cw), 0, n - 1);
            Bucket one;
            one.add(ms_[i]);
            into(c, one, e - static_cast<double>(ms_[i]) / 1000.0, e);
            out[c].frameEndS = out[c].b.frames == 1 ? e : -1.0;
        }
    } else if (level == 1) {
        const int64_t from = std::max<int64_t>(static_cast<int64_t>(std::floor(t0)), static_cast<int64_t>(coveredFrom(1)));
        const int64_t to = std::min<int64_t>(lastSecond_, static_cast<int64_t>(std::ceil(t1)));
        for (int64_t sec = std::max<int64_t>(0, from); sec <= to; ++sec) {
            const Second& s = seconds_[static_cast<size_t>(sec % kSeconds)];
            if (s.index == sec) place(s.b, static_cast<double>(sec), static_cast<double>(sec + 1));
        }
    } else {
        const int from = std::max(0, static_cast<int>(std::floor(t0 / slotS_)));
        const int to = std::min(kSession - 1, static_cast<int>(std::ceil(t1 / slotS_)));
        for (int i = from; i <= to; ++i) place(session_[i], slotS_ * i, slotS_ * (i + 1));
    }
    return level;
}

int FrameHistory::marks(double t0, double t1, HitchMark* out, int max) const {
    int n = 0;
    for (uint64_t k = markCount_ > static_cast<uint64_t>(kMarks) ? markCount_ - kMarks : 0; k < markCount_ && n < max; ++k) {
        const HitchMark& m = marks_[static_cast<size_t>(k % kMarks)];
        if (m.atS >= t0 && m.atS < t1) out[n++] = m;
    }
    return n;
}

const FrameHistory::Live& FrameHistory::live() {
    if (count_ == 0) return live_;
    if (live_.valid && lastEnd_ >= liveAt_ && lastEnd_ - liveAt_ < 0.25) return live_;
    liveAt_ = lastEnd_;
    const uint64_t oldest = count_ > static_cast<uint64_t>(kFrames) ? count_ - kFrames : 0;
    // The last half second (one frame at least).
    double sum = 0.0;
    uint32_t n = 0;
    for (uint64_t k = count_; k > oldest; --k) {
        const size_t i = static_cast<size_t>((k - 1) % kFrames);
        if (n > 0 && end_[i] <= lastEnd_ - kLiveWindowS) break;
        sum += ms_[i];
        ++n;
    }
    live_.ms = n ? static_cast<float>(sum / n) : 0.0f;
    live_.fps = sum > 0.0 ? static_cast<float>(1000.0 * n / sum) : 0.0f;
    // The 1 % slowest of the last five seconds.
    int m = 0;
    for (uint64_t k = count_; k > oldest && m < kLiveSample; --k) {
        const size_t i = static_cast<size_t>((k - 1) % kFrames);
        if (m > 0 && end_[i] <= lastEnd_ - kLowWindowS) break;
        scratch_[m++] = ms_[i];
    }
    // Their average (one frame at least): a stall among them weighs, as the players' benchmarks count it.
    const int k = std::clamp(static_cast<int>(std::ceil(m * 0.01)), 1, m);
    std::nth_element(scratch_, scratch_ + (m - k), scratch_ + m);
    double worst = 0.0;
    for (int i = m - k; i < m; ++i) worst += scratch_[i];
    worst /= k;
    live_.low1Fps = worst > 0.0 ? static_cast<float>(1000.0 / worst) : 0.0f;
    live_.valid = true;
    return live_;
}

// ------------------------------------------------------------------ TimeWindow

double TimeWindow::shownSpan(double now) const { return std::clamp(span, kMinSpan, std::max(kMinSpan, now)); }

void TimeWindow::update(double now) {
    const double s = shownSpan(now);
    if (live) end = std::max(now, s);
    else end = std::clamp(end, s, std::max(now, s));
}

void TimeWindow::zoom(double factor, double anchor, double now) {
    if (!(factor > 0.0)) return;
    update(now);
    const double s0 = shownSpan(now), st0 = end - s0;
    const double f = std::clamp(s0 > 0.0 ? (anchor - st0) / s0 : 1.0, 0.0, 1.0);
    span = std::clamp(s0 * factor, kMinSpan, std::max(kMinSpan, now));
    if (!live) {
        const double s1 = shownSpan(now);
        end = anchor - f * s1 + s1;
    }
    update(now);
}

void TimeWindow::pan(double seconds, double now) {
    update(now);
    if (seconds < 0.0) live = false;
    if (!live) end += seconds;
    update(now);
    if (!live && seconds > 0.0 && end >= now - 1e-9) live = true;
}

void TimeWindow::goLive(double now) {
    live = true;
    update(now);
}

void TimeWindow::goStart(double now) {
    live = false;
    end = shownSpan(now);
    update(now);
}

}  // namespace cosmic::perf
