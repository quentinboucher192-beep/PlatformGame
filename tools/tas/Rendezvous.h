#pragma once

// The rendez-vous (docs/TAS.md « Le rendez-vous »): the phase realignment (Phase.h) puts a run that is
// EARLY back on the reference run by waiting, which only works when what differs is the phase of the
// level's periodic elements. A run that left the reference another way — an arena cleared sooner,
// Nova somewhere else when it ends, faster or slower, with other enemies alive — no longer plays the
// reference's next frames at all (its EXIT STATE differs). The rendez-vous steers it back: from the
// deviated state, a short beam (moves of a player's inputs, as the search's) whose states are ranked by
// how close they come to a LATER state of the reference — Nova's place, speed, ground or air, jumps
// left, energy, and what the world did (doors, arenas, enemies beaten: Course::measure) — and how far
// ahead of it they are. When a state meets one of the reference's (as the trajectories' joins: 3 px,
// the same ground or air, 20 px/s, the same jumps left, no less energy, the same world), the
// reference's own inputs are spliced from there and played to the exit: a faster finish is a faster
// run (played again from the load by the caller, verified by the normal replay reader like any run).
//
// Duplicates are dropped by a transposition table (Transposition.h). Generic: nothing here knows a
// level; deterministic for a seed.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "game/gameplay/InputFrame.h"

namespace cosmic::tas {

class Sim;
struct RunStudy;

/// What the reference does that a meeting compares, after each of its frames (from the load).
struct RendezvousTrack {
    std::vector<uint8_t> grounded, state;
    std::vector<int8_t> airJumps;
    std::vector<float> energy;
    std::vector<uint64_t> world;  // what the world did (milestones, powers, arena being fought, enemies left)
    std::vector<uint64_t> random;  // the gameplay random generator's state (the enemies' and bosses' random choices)
    size_t size() const { return grounded.size(); }
};
/// The track of `ref` (studied), played again in `sim`.
RendezvousTrack rendezvousTrack(Sim& sim, const RunStudy& ref);

struct RendezvousOptions {
    float horizon = 3.0f;   // s of steering at most before the beam gives up
    int beam = 20;          // states per generation
    int moves = 10;         // moves tried per state
    int len = 12;           // frames per move
    float window = 5.0f;    // s of the reference, from where it was as far along the route, it may meet
    float pos = 3.0f, velX = 20.0f, velY = 40.0f;  // a meeting (as the trajectories' joins)
    float behind = 0.05f;   // s: a meeting at most this much later than the reference (a run that lost time may re-join behind it)
    int splices = 6;        // meetings played on to the exit (the largest leads first)
    int settle = 3;         // generations after the first meeting (a larger lead may come)
    bool table = true;      // the transposition table
    bool sameRandom = false;  // a meeting also needs the gameplay random generator in the same state (its next random choices the same)
    bool phase = true;      // no splice finishes: the reference's next sections realigned in phase after the meeting's section (Phase.h)
    int phaseTries = 2;     // ... for the best meetings
    uint64_t seed = 1;
};

struct RendezvousResult {
    bool met = false;             // a state of the reference reached
    int meetings = 0;             // meetings found (distinct reference frames)
    float lead = 0.0f;            // s ahead of the reference at the best meeting (negative: behind)
    size_t refFrame = 0;          // the reference's frame met there
    float meetClock = -1.0f;      // the clock there
    bool finished = false;        // a splice finished the category
    float finish = -1.0f;         // the fastest one's time
    std::vector<InputFrame> run;  // from the load: the prefix, the steering, the reference's rest (when finished)
    int splices = 0;              // splices played
    int64_t tried = 0;            // moves and splices simulated (attempts)
    int64_t duplicates = 0;       // states dropped by the transposition table
    float nearest = -1.0f;        // without a meeting: the closest the beam came to a later state of the reference (px, and 0.05 per px/s)
    /// Met but no splice finished: where the best meeting's splice stopped (the clock, Nova's x), and why
    /// ("death", "late": past the reference's time + 3 s, "end": out of the reference's frames).
    float failClock = -1.0f, failX = 0.0f;
    bool randomSame = false;  // the best meeting's random generator was the reference's there
    bool phased = false;      // the finish came from the phase realignment after the meeting (waits)
    std::string failWhy;
    std::string why;              // "met", "no_meet" (none in the horizon), "no_finish" (met, no splice finished), "stopped"
};

/// From the end of `prefix` (inputs from the load), toward the reference `ref` (studied, its `track`).
RendezvousResult rendezvous(Sim& sim, const RunStudy& ref, const RendezvousTrack& track, const std::vector<InputFrame>& prefix, const RendezvousOptions& o,
                            const std::function<bool()>& over = {});

}  // namespace cosmic::tas
