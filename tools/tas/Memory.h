#pragma once

// The memory of the TAS (docs/TAS.md « La mémoire »): the configurations the trajectory optimizer
// (Trajectory.h) has already solved — what is around Nova where a jump starts (the solids of a
// grid in front of her), how fast she goes, her jumps and energy left, her powers ready — with the
// best sequence of keys found there and what it gained. Met again, in this level or another, the
// configuration is played at once (« j'ai déjà fait cette configuration de saut ») instead of the
// thousands of variations of a search. Kept in one file of this computer, for every level.

#include <cstdint>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "game/tas/TasMemoryFile.h"
#include "tools/tas/Trajectory.h"

namespace cosmic {
class GameWorld;
}

namespace cosmic::tas {

/// What a configuration looks like (its key, and what a person reads of it).
struct Configuration {
    static constexpr int kCols = 16, kRows = 10, kCell = 16;
    uint64_t key = 0;
    int8_t dir = 1;
    int speed = 0;        // px/s along `dir`, by 25
    bool grounded = true;
    int airJumps = 0;
    int energy = 0;       // by 25
    std::string powers;   // the keys of the powers ready (« dash,wave »)
    int rise = 0;         // the highest solid in front of her above her feet (px; 0: none)
    int riseAt = 0;       // how far in front (px)
    int gap = 0;          // the widest run without ground in front of her (px)
    /// Read from the world where Nova is now, facing `dir`.
    static Configuration of(const GameWorld& w, int8_t dir);
};

/// One configuration solved.
struct Remembered {
    Configuration config;
    Maneuver maneuver;
    int leadFrames = 0;   // what it gained where it was found (frames ahead of the run then)
    int uses = 0;         // played again from memory
    int64_t gainMs = 0;   // the time it made the runs gain in all
    std::string level;    // where it was found first
    /// 2.104: where in `level` (Nova's feet at the spot's start, the clock there; placed: known — the
    /// entries learned before 2.104 have no place) and the power of maneuver.key (its id).
    bool placed = false;
    float x = 0.0f, y = 0.0f, clock = 0.0f;
    std::string power;
    /// 2.104 (game/tas/TasMemoryFile.h): where it was learned — the category, the run (its inputs'
    /// hash: its replay in memory_runs/), the spot's frame, the run's frame re-joined, the frames the
    /// maneuver played (run-length coded) —, the runs that use it, its lead before its last
    /// improvement, when it was learned.
    RunCategory category = RunCategory::AnyPercent;
    uint64_t runHash = 0;
    int frame = -1, joinAt = -1;
    std::string frames;
    std::vector<TasMemoryUsage> usages;
    int improvedFrom = 0;
    int64_t learnedAt = 0;
    std::vector<Vec2> path;  // 2.106: the way the maneuver goes (Nova's feet every kPathStep frames, to the join)
    static constexpr int kPathStep = 4;
    static constexpr size_t kPathMax = 160;
    Json toJson() const;
    static std::optional<Remembered> fromJson(const Json& j);
};

class TrajectoryMemory {
public:
    static constexpr size_t kMax = 4000;
    /// The file (empty: kept in memory only).
    explicit TrajectoryMemory(std::filesystem::path file = {});
    /// Read from the file (a missing or broken file: an empty memory).
    void load();
    /// The configuration's entry (nullopt: never solved).
    std::optional<Remembered> find(uint64_t key) const;
    /// Solved (or solved better: a larger lead): kept, and the file written.
    /// `place` (2.104): where (the spot's feet, its clock), `power`: the power of m.key, `learned`: the
    /// run and the frames (its replay). A larger lead than the one known replaces the maneuver: an
    /// improvement (its runs then « améliorable »: TasMemoryRecord::improvable).
    struct Learned {
        RunCategory category = RunCategory::AnyPercent;
        uint64_t runHash = 0;
        size_t frame = 0, joinAt = 0;
        std::vector<InputFrame> frames;
        std::vector<Vec2> path;  // 2.106: Nova's feet every kPathStep frames of the maneuver (the map of the configuration)
    };
    void remember(const Configuration& c, const Maneuver& m, int leadFrames, const std::string& level, const Vec2* place = nullptr, float clock = 0.0f,
                  const std::string& power = {}, const Learned* learned = nullptr);
    /// 2.104: a run that uses the configuration (its maneuver now); the same place of the same run once.
    void usedIn(uint64_t key, const TasMemoryUsage& u);
    /// 2.104: the usage at `frame` of a run of (level, category) brought up to the maneuver now:
    /// « applied » (the run updated) or « nothing » (it gives nothing there).
    void resolve(uint64_t key, const std::string& level, RunCategory category, int frame, const std::string& outcome);
    /// 2.106: a training applied it at that usage without a faster verified run: its count (the new one); the
    /// kMaxTries-th gives it up (resolved « tried »: the alarm off).
    int tried(uint64_t key, const std::string& level, RunCategory category, int frame);
    /// 2.106: « Réessayer »: the usage given up waits again, its count reset.
    void retry(uint64_t key, const std::string& level, RunCategory category, int frame);
    /// 2.106: an entry without the run it was learned on (learned before 2.104) gets it the first time a
    /// training plays it again and it joins: its replay kept then (« le replay sera enregistré à sa prochaine
    /// utilisation »). Nothing when it has one, or when its maneuver is not `m` any more.
    void keepRun(uint64_t key, const Maneuver& m, const Learned& learned, const Vec2& place, float clock);
    /// 2.104: taken away (« Oublier… »): true when it was there.
    bool forget(uint64_t key);
    /// 2.104: its number (its place in the file, from 1; 0: none), every entry (a copy).
    int numberOf(uint64_t key) const;
    std::vector<Remembered> all() const;
    /// Played again from memory, and what it gained.
    void used(uint64_t key, int64_t gainMs);
    size_t size() const;
    /// The entries that gained the most (for the screen).
    std::vector<Remembered> top(size_t n) const;
    /// 2.104: the entries learned in `level` with their place (the map), the largest leads first.
    std::vector<Remembered> here(const std::string& level, size_t n) const;

private:
    void save() const;
    std::filesystem::path file_;
    mutable std::mutex m_;
    /// One write of the file at a time, in the order of the changes: the trajectories, an advice's worker,
    /// the verifier (verdicts) and the progress writer (« Oublier… ») change the memory from their own
    /// threads, and two writes at once shared the file's temporary copy (a broken file: an empty memory).
    mutable std::mutex saveMutex_;
    std::vector<Remembered> entries_;
};

}  // namespace cosmic::tas
