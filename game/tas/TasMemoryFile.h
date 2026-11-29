#pragma once

// 2.104 (docs/TAS.md « Configurations mémorisées »): the memory of the TAS as the game reads it —
// <user dir>/tas/memory.json, written by cosmic_tas (tools/tas/Memory.h) for every level — to show
// each configuration solved (ADMINISTRATION › TAS › IA), play the run where it was learned, and say
// which runs can go faster since one was improved (« améliorable »).
//
// What an entry keeps besides its configuration, its maneuver and its lead:
// * where it was learned: the level and category, the run (its inputs' hash: the replay
//   <memory folder>/memory_runs/<hash>.cprz), the frame of the spot, the frame of the run it
//   re-joined, the frames the maneuver played from the spot to there (run-length coded);
// * the runs that use it (`usages`): level, category, the frame where, the end of its frames and the
//   hash of the run's inputs up to there, the lead of the maneuver then — a usage whose lead is below
//   the entry's is a run that can go faster (the configuration was improved since), until the next
//   training of its pair applies the new maneuver there (« applied ») or finds it gives nothing
//   there (« nothing »);
// * the lead it had before its last improvement, when it was learned.
// Entries written before 2.104 have none of these: they still load (no replay, no usage).

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Math.h"
#include "engine/core/Paths.h"
#include "game/gameplay/InputFrame.h"
#include "game/online/OnlineTypes.h"
#include "game/tas/TasProgress.h"

namespace cosmic {

inline constexpr const char* kTasMemoryFormat = "cosmic.tas.memory";

/// A run that uses a configuration of the memory.
struct TasMemoryUsage {
    static constexpr size_t kMax = 16;  // per entry (the oldest leave first)
    std::string level;
    RunCategory category = RunCategory::AnyPercent;
    int frame = 0, end = 0;  // the spot's start, the end of the maneuver's frames (from the load)
    uint64_t hash = 0;       // tasInputsHash(run, end)
    int lead = 0;            // the entry's lead (frames) when the run used it
    /// "" waiting, "applied" (the run updated), "nothing" (the new maneuver gives nothing there), 2.106: "tried"
    /// (« essayée 3 fois sans gain »: kMaxTries trainings applied it without a faster verified run; the alarm
    /// off until « Réessayer » resets `tries`).
    std::string resolved;
    static constexpr int kMaxTries = 3;
    int tries = 0;           // 2.106: the trainings that applied it without a faster verified run
    bool operator==(const TasMemoryUsage&) const = default;
    Json toJson() const;
    static std::optional<TasMemoryUsage> fromJson(const Json& j);
};

/// A configuration of the memory (tools/tas/Memory.h Remembered), as the game reads it.
struct TasMemoryRecord {
    int number = 0;  // its place in the file (« n°17 »)
    uint64_t key = 0;
    int dir = 1, speed = 0;
    bool grounded = true;
    int airJumps = 0, energy = 0;
    std::string powers;
    int rise = 0, riseAt = 0, gap = 0;
    TasManeuver maneuver;
    int leadFrames = 0, uses = 0;
    int64_t gainMs = 0;
    std::string level;
    bool placed = false;
    float x = 0.0f, y = 0.0f, clock = 0.0f;
    // Where it was learned (2.104).
    RunCategory category = RunCategory::AnyPercent;
    uint64_t runHash = 0;
    int frame = -1, joinAt = -1;
    std::vector<InputFrame> frames;
    std::vector<TasMemoryUsage> usages;
    int improvedFrom = 0;    // its lead before its last improvement (0: never improved)
    int64_t learnedAt = 0;   // when (seconds since 1970)
    std::vector<Vec2> path;  // 2.106: the way its maneuver goes (Nova's feet every 4 frames, world px; empty: not known yet)
    bool hasReplay() const { return runHash != 0 && frame >= 0 && joinAt >= 0 && !frames.empty(); }
    /// The runs using an older maneuver of it (their lead below the entry's), not resolved yet.
    std::vector<const TasMemoryUsage*> improvable() const;
    /// 2.106: those given up (« essayée 3 fois sans gain »), still below the entry's lead.
    std::vector<const TasMemoryUsage*> givenUp() const;
};

/// The entries of a memory file (numbered in its order); empty for anything else.
std::vector<TasMemoryRecord> tasMemoryParse(const std::string& text);
/// « 1d5373da1fe8b00a »
std::string tasHex(uint64_t v);
bool tasHexParse(const std::string& s, uint64_t& out);
/// The hash of a run's first `n` inputs (keys held, flags, choices, stick): the same run, the same hash.
uint64_t tasInputsHash(const std::vector<InputFrame>& run, size_t n);
/// Frames run-length coded (« 1a.7f.0*12,… ») and back (nothing for anything else, at most 1 200).
std::string tasFramesText(const std::vector<InputFrame>& frames);
std::vector<InputFrame> tasFramesFrom(const std::string& text);
/// The replay of the run an entry was learned on: <memory folder>/memory_runs/<hash>.cprz.
fs::path tasMemoryRunFile(const fs::path& memoryFile, uint64_t runHash);
/// `run`'s first `frame` inputs, then `frames` (their first presses recomputed from what was held
/// before), then `run` from `from` on (the same): the run where a maneuver was played.
std::vector<InputFrame> tasSpliceFrames(const std::vector<InputFrame>& run, size_t frame, const std::vector<InputFrame>& frames, size_t from);

/// « Saut », « Double saut », « Glissade puis double saut », « Pouvoir », « Course ».
std::string tasConfigName(const TasManeuver& m);
/// « au sol · élan 425 px/s · trou de 240 px · marche de 32 px à 144 px · 1 saut en l'air · pouvoirs : wave »
/// (pieces joined by « · »: the dictionary translates each one; the powers as written).
std::string tasConfigSituation(const TasMemoryRecord& e);

/// The comments of the configurations (this computer only): <user dir>/tas/memory_comments.json.
struct TasMemoryComment {
    std::string text, at;  // as written, ISO date
    bool operator==(const TasMemoryComment&) const = default;
};
using TasMemoryComments = std::vector<std::pair<uint64_t, std::vector<TasMemoryComment>>>;
TasMemoryComments tasMemoryCommentsParse(const std::string& text);
Json tasMemoryCommentsJson(const TasMemoryComments& c);

}  // namespace cosmic
