#pragma once

// How a training shares its essayeurs out among the level's sections (docs/TAS.md « Le partage des
// essayeurs »). Before 2.111 the front (Search.h WindowPlanner, mode Frontier) took them all: every
// essayeur on the earliest section that still had potential, the rest of the level waiting its turn.
// Now the front keeps PRIORITY but gets a share: a bandit (UCB) over the sections, from what each one
// gave for the time it was given (milliseconds gained per CPU-minute, recent rounds weighing more), its
// gap to its theoretical time (Bound.h FinishBound: what may still be won there), and an exploration
// term for the sections searched the least. The section with the best score after the front gets the
// essayeurs the front does not need: the front keeps at least half of them, all of them when its score
// dominates (or when there is a single essayeur). An advice keeps its core, « Concentrer les essayeurs
// ici » takes the whole round, a branch's rounds are the branch's.
//
// Deterministic (no random draw): the same history gives the same plan. Generic: nothing here knows a level.

#include <vector>

namespace cosmic::tas {

class SectionAllocator {
public:
    explicit SectionAllocator(int sections = 0);
    int sections() const { return static_cast<int>(cpu_.size()); }
    /// What a round gave section `s` (0-based): the CPU time (wall seconds × essayeurs) and the gain (ms).
    void record(int s, double cpuSeconds, double gainMs);
    /// A round is over: what the sections gave before weighs less (kDiscount).
    void nextRound();
    /// Each section's gap to its theoretical time (s: its best time on the best run minus its lower bound).
    void setGaps(const std::vector<double>& gaps);
    /// Its score (higher: worth more time).
    double score(int s) const;
    struct Plan {
        int front = 0;             // 0-based
        int frontTrainers = 1;
        int other = -1;            // the section that shares the round (-1: none)
        int otherTrainers = 0;
    };
    /// The next round's essayeurs: `trainers` of them, the front `front` (0-based).
    Plan plan(int front, int trainers) const;
    /// 2.113 (docs/TAS.md « Les zones »): the section with the best score (0-based; the first of equals; -1:
    /// none), `except` left out — under the simulation 22 a section plays the same whatever the time it is
    /// reached, so the round's main search can go where the time pays, not only to the earliest section.
    int pick(int except = -1) const;
    /// Each section's share of all the CPU time given so far (0..1; all 0 before any).
    std::vector<double> shares() const;
    double cpu(int s) const { return s >= 0 && s < sections() ? cpu_[static_cast<size_t>(s)] : 0.0; }

    static constexpr double kDiscount = 0.8;    // per round, on the past gains and time (recent rounds weigh more)
    static constexpr double kExplore = 0.6;     // the exploration term's weight
    static constexpr double kGapWeight = 0.5;   // the gap term's weight (gap / largest gap)
    static constexpr double kFrontFloor = 0.5;  // the front's least share of the essayeurs

private:
    std::vector<double> cpu_, gain_, recentCpu_, recentGain_, gap_;
    std::vector<int> pulls_;
    int rounds_ = 0;
};

}  // namespace cosmic::tas
