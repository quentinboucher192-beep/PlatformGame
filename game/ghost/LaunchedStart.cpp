#include "game/ghost/LaunchedStart.h"

#include <algorithm>
#include <cstdlib>

#include "engine/core/FileUtil.h"
#include "game/gameplay/GameWorld.h"
#include "game/ghost/KeptReplays.h"
#include "game/online/Replay.h"
#include "game/player/Player.h"

namespace cosmic {

namespace {

constexpr uint32_t bit(Action a) { return 1u << static_cast<int>(a); }
constexpr uint32_t kHorizontal = bit(Action::MoveLeft) | bit(Action::MoveRight);
/// A stick moved less than this (of 127) is no input of the player's (its rest, a worn stick).
constexpr int kStickRest = 32;

}  // namespace

std::optional<LaunchPlan> planLaunchedStart(const PersonalBests& bests, const std::string& levelKey, const std::string& beforeFrom,
                                            const std::string& from, LaunchMissing* why) {
    LaunchMissing reason = LaunchMissing::None;
    std::optional<LaunchPlan> out;
    const PersonalBests::Record* r = from.empty() || levelKey.empty() ? nullptr : bests.record(levelKey, beforeFrom, from);
    if (from.empty()) {
        reason = LaunchMissing::FirstSegment;
    } else if (!r || r->best <= 0.0f) {
        reason = LaunchMissing::NoBest;
    } else if (!r->replay.has() || bests.replayPath(levelKey, r->replay.file).empty()) {
        reason = LaunchMissing::NoReplay;
    } else {
        LaunchPlan p;
        p.before = {beforeFrom, from};
        p.file = bests.replayPath(levelKey, r->replay.file);
        p.replay = r->replay;
        p.handoff = r->replay.end;
        p.chrono = std::max(0.0f, r->replay.end - kLaunchSeconds);  // never before the replay's own start
        out = std::move(p);
    }
    if (why) *why = reason;
    return out;
}

std::shared_ptr<ReplayData> readLaunchReplay(const LaunchPlan& plan) {
    const uint64_t size = keptreplays::fileSize(plan.file);
    if (size == 0 || size > keptreplays::kMaxFileBytes) return nullptr;
    auto bytes = FileUtil::readBinary(plan.file);
    if (!bytes) return nullptr;
    auto d = ReplayData::decode(*bytes);
    // Exact, one player, of this simulation (an attempt goes on with its rules), long enough.
    if (!d || !d->exact() || !d->team.empty() || d->simVersion != static_cast<uint16_t>(kSimulationVersion)) return nullptr;
    if (static_cast<float>(d->durationMs) / 1000.0f + 0.05f < plan.handoff) return nullptr;
    return std::make_shared<ReplayData>(std::move(*d));
}

LaunchedStart::LaunchedStart(std::shared_ptr<const ReplayData> replay, uint32_t tick, std::string checkpoint, float handoff, const GameWorld& w)
    : replay_(std::move(replay)), tick_(tick), checkpoint_(std::move(checkpoint)), handoff_(handoff) {
    deaths_ = w.stats().deaths;
    if (!checkpoint_.empty() && w.checkpointId() == checkpoint_) handOff(w, true);  // already there: nothing to launch
}

bool LaunchedStart::any(const InputFrame& f) {
    return f.held != 0 || f.pressed != 0 || std::abs(static_cast<int>(f.moveX)) >= kStickRest || std::abs(static_cast<int>(f.moveY)) >= kStickRest;
}

InputFrame LaunchedStart::frame(const InputFrame& player) {
    InputFrame f;
    if (!handed_) {
        // The launched second: that run's own inputs, as recorded (a training mark of its own is
        // dropped: it changes nothing of the run, and the marks are the player's).
        if (replay_ && tick_ < replay_->inputs.size()) {
            f = replay_->inputs[tick_++];
            f.flags &= static_cast<uint8_t>(~InputFrame::kMarkFlags);
        }
        last_ = f;
        return f;
    }
    f = player;
    if (carrying_) {
        if (any(player)) {
            carrying_ = false;  // the player's inputs from now on
        } else {
            f.held |= carry_.held;
            f.moveX = carry_.moveX;
        }
    }
    // Pressed and released against the frame stepped before (the replay's at the hand-off).
    f.pressed |= f.held & ~last_.held;
    f.released |= last_.held & ~f.held;
    last_ = f;
    return f;
}

void LaunchedStart::afterStep(const GameWorld& w) {
    if (!handed_) {
        ++steps_;
        if (w.checkpointId() == checkpoint_) handOff(w, true);
        // The replay ended first, or never reaches it (a safety: it reaches it in kLaunchSteps).
        else if (!replay_ || tick_ >= replay_->inputs.size() || steps_ > kLaunchSteps * 4) handOff(w, false);
        return;
    }
    if (carrying_ && (w.stats().deaths != deaths_ || !w.player().alive() || w.state() != WorldState::Playing)) carrying_ = false;
}

float LaunchedStart::remaining(const GameWorld& w) const {
    if (handed_) return 0.0f;
    return std::clamp(handoff_ - w.timer().elapsed(), 0.0f, kLaunchSeconds);
}

void LaunchedStart::handOff(const GameWorld& w, bool reached) {
    handed_ = true;
    reached_ = reached;
    startedAt_ = w.timer().elapsed();
    digest_ = simulationStateHash(w);  // once per attempt: the state the player is given
    deaths_ = w.stats().deaths;
    carry_ = InputFrame{};
    carry_.held = last_.held & kHorizontal;
    carry_.moveX = last_.moveX;
    carrying_ = reached && (carry_.held != 0 || carry_.moveX != 0);
}

}  // namespace cosmic
