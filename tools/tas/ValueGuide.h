#pragma once

// The network in the search (docs/TAS.md « Le réseau de neurones », cosmic_tas --value): it ORDERS
// and ALLOCATES, it never prunes.
//
// * annotate: each state measured by the search gets Progress::value, the seconds the network
//   expects the level's clock to run to the finish — never less than an admissible bound to the
//   exit (TimeBound, tools/tas/Bound.h), 0 at the exit.
// * order: the beam's candidates, ranked by the course's measure, are re-ranked: two places in
//   three go by the earliest expected finish (clock + value), one in three keeps the measure's
//   order (the exploration's share); the beam keeps as many states as before, chosen the same way
//   (one per place and situation, a few at random).
// * allocate: the moves tried from each state of the beam: half of them at least for every state,
//   the rest to the states with the earliest expected finish (the total unchanged).
//
// The admissible bounds stay the only hard pruning (branch-and-bound, Bound.h). A run the search
// keeps is verified by the normal replay playback like any other: the network can make the search
// look elsewhere, never make a run faster than it is.
//
// The network is published by the learner (ValueSystem, tools/tas/ValueTrain.h) while the search
// runs: each call reads the latest one. With a network that does not change (--no-value-learn),
// the search stays deterministic for a seed and a number of essayeurs.

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>

#include "tools/tas/Bound.h"
#include "tools/tas/Features.h"
#include "tools/tas/Value.h"

namespace cosmic {
class GameWorld;
}

namespace cosmic::tas {

class Course;
struct Progress;

class ValueGuide {
public:
    /// `course` and `fx` must outlive it; `reference`: a world of the level just loaded (the bound's boxes).
    ValueGuide(const Course& course, const ValueFeatures& fx, const GameWorld& reference);

    void setModel(std::shared_ptr<const Mlp> m);
    std::shared_ptr<const Mlp> model() const;
    bool ready() const { return static_cast<bool>(model()); }

    /// The network's expected time to the finish (s) from `w` (measured as `p`), never under the
    /// admissible bound; negative without a network.
    float estimate(const GameWorld& w, const Progress& p) const;
    /// p.value = estimate (unchanged without a network).
    void annotate(const GameWorld& w, Progress& p) const;
    /// The admissible bound to the exit (s).
    float bound(const GameWorld& w) const;

    /// `order` (indices, by the course's measure, the best first) re-ranked: kValueShare of the
    /// places by clock + value (the earliest expected finish first), the others in the measure's order
    /// (the first place stays the measure's best).
    void order(std::vector<int>& order, const std::function<const Progress&(int)>& at) const;
    /// The moves of each of `n` states (`each` on average): at least kFloorShare × each to every
    /// one, the rest by rank of clock + value (more to the earliest expected finishes). Empty: as before.
    std::vector<int> allocate(size_t n, const std::function<const Progress&(size_t)>& at, int each) const;

    static constexpr float kValueShare = 2.0f / 3.0f;
    static constexpr float kFloorShare = 0.5f;

    /// What it did (the log): states annotated, the time spent on them.
    mutable std::atomic<int64_t> annotated{0}, nanos{0};

private:
    const Course& course_;
    const ValueFeatures& fx_;
    TimeBound bound_;
    int exit_ = 0;
    mutable std::mutex m_;
    std::shared_ptr<const Mlp> model_;
};

}  // namespace cosmic::tas
