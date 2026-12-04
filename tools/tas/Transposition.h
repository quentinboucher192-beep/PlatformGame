#pragma once

// The transposition table of the search (docs/TAS.md « La table de transposition »): a state of the
// world reached again is not searched again. Keyed on an exact digest of the state — the replays'
// digest (simulationStateHash: Nova, the enemies, the projectiles, every entity, the gameplay random
// generator) WITHOUT the clock, plus what that digest leaves out of Nova (her movement's private
// state: jumps left, coyote time, buffered jump, wall, slide and dash timers, attack cooldown; her
// energy; each power's cooldown) and the keys held (the next presses depend on them). The same key
// at the same frame is the same state (a duplicate); at a later frame, it is the same state reached
// later (dominated: the earlier one can do everything it can, sooner). Either way it is dropped; the
// earliest arrival is kept.
//
// Bounded: entries are grouped in bands of frames, each band an LRU of at most `perBand` keys, and
// at most `bands` bands (the band furthest from the frames being searched goes first). Counted: the
// keys looked up, the hits (states dropped), the evictions.
//
// What the digest does not see (an enemy's own timers, a projectile's life left) can make two states
// with the same key differ: such a state is then dropped wrongly. The search never trusts a run for
// that: every run kept is played again from the load and verified by the normal replay reader.

#include <cstddef>
#include <cstdint>
#include <list>
#include <memory>
#include <unordered_map>
#include <vector>

namespace cosmic {
class GameWorld;
}

namespace cosmic::tas {

/// 2.113: whether the table may judge `w` now: the level playing, its clock started, no cinematic. While a level waits
/// for its clock (its intro, then Nova appearing) or a cinematic plays, the world does not move with the steps: every
/// state has the digest of the one before (the cinematic's and the appearance's own timers are not in it), so each one
/// was « reached earlier » and was dropped — every candidate of a generation, and the beam started its section again,
/// over and over (sylvanox_01: about 110 generations and 14 restarts before the clock started, at every search from the
/// level's start).
bool transposable(const GameWorld& w);

/// The digest of the state for the table (see above). `held`: the keys held at the last step.
uint64_t searchStateDigest(const GameWorld& w, uint32_t held);

/// 2.114 (docs/TAS.md « L'assemblage des meilleures sections », tools/tas/Assembly.h): the state at a section's
/// boundary as far as what comes NEXT can tell (the rules of 22: each zone plays on its own clock, from its waking).
/// searchStateDigest's Nova and keys held (the clock left out), the damage and collectibles counted, every zone awake
/// or not and, from `zoneFrom` on, the steps since it woke; then what lies ahead — the enemies (their own random
/// stream too), the objects, the projectiles that can still reach her — and of the zones BEHIND (before `zoneFrom`),
/// only what carries over: their enemies still alive, the pickups taken, and whatever is within `near` px of Nova
/// (an enemy that follows her, a platform by the checkpoint). Two runs with the same frontier digest at a boundary
/// play the same from there whatever their times: a section of one can follow the other's. What it cannot see (an
/// element's own timer, a zone behind reached again) is caught by the verification of every run assembled.
uint64_t frontierStateDigest(const GameWorld& w, uint32_t held, int zoneFrom, float near = 320.0f);

class TranspositionTable {
public:
    explicit TranspositionTable(size_t perBand = 8192, size_t bands = 64, uint32_t bandFrames = 120);
    /// True when `key` was already reached at `frame` or earlier (the state is to be dropped);
    /// otherwise it is kept as reached at `frame` (an earlier frame replaces a later one).
    bool seen(uint64_t key, uint32_t frame);
    void clear();
    size_t size() const { return map_.size(); }
    int64_t lookups() const { return lookups_; }
    int64_t hits() const { return hits_; }
    int64_t evictions() const { return evictions_; }

private:
    struct Entry {
        uint32_t frame = 0;
        uint32_t band = 0;
        std::list<uint64_t>::iterator at;
    };
    struct Band {
        uint32_t id = 0;
        std::list<uint64_t> lru;  // most recent first
    };
    Band& band(uint32_t id);
    void evict(Band& b);
    void dropFarthestBand(uint32_t from);
    size_t perBand_, bands_;
    uint32_t bandFrames_;
    std::unordered_map<uint64_t, Entry> map_;
    // The bands, any order, each on the heap so that it never moves: an Entry keeps an iterator into its
    // band's list. (2.111.1: a std::vector<Band> copied its bands when it grew on MSVC, whose std::list
    // move constructor is not noexcept — the entries' iterators then pointed into freed lists and the
    // search crashed on Windows; libstdc++ moves them, which hid it on Linux.)
    std::vector<std::unique_ptr<Band>> list_;
    int64_t lookups_ = 0, hits_ = 0, evictions_ = 0;
};

}  // namespace cosmic::tas
