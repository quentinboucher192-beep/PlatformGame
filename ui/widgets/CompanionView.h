#pragma once

#include "engine/core/Math.h"

namespace cosmic {

class Renderer;
class Companion;
struct CompanionLook;
struct WorldView;

/// 2.160: how the companion feels right now (its eyes, its bounce, its sparks).
enum class CompanionMood { Idle, Happy, Sad, Cheer, Sleep };

/// What the companion looks like: its stage (0: the egg), its colours, its motion.
struct CompanionPose {
    int stage = 1;
    Color core{120, 240, 255, 255}, glow{57, 240, 216, 255};
    bool shifting = false;    // the hue turns slowly (« Nébuleuse »)
    CompanionMood mood = CompanionMood::Idle;
    float moodTime = 0.0f;    // seconds since the mood began
    Vec2 velocity;            // screen pixels per second (its tail streams behind it)
    float lookX = 0.0f;       // -1 left .. 1 right (its eyes)
    float hatch = 0.0f;       // the egg: 0 whole .. 1 open (its cracks, its shaking)
    int stars = 0;            // 2.161: its star levels past Supernova (a crown of up to 10, a ring per 10)
    int species = 0;          // 2.162: Companion::allSpecies() index (0 Lumi, 1 Mousse… 7 Ombre, 8 Mirage): its own shape
    float alpha = 1.0f;
};

/// The pose of `c` (stage, colours) at rest.
CompanionPose companionPose(const Companion& c);
/// 2.163: the pose of another player's companion in coop (`l` as the relay gave it: bounded here).
CompanionPose companionPose(const CompanionLook& l);

/// Draws the companion centred on `centre` (screen pixels), `size` the diameter of its body, at time `t`
/// (seconds, its own clock: bobbing, blinking, orbiting sparks). 2.164: drawn with the sheets companion_<species> and
/// companion_parts (tools/assetgen/characters/companion_art.py); nothing without them (the tests).
void drawCompanion(Renderer& r, Vec2 centre, float size, const CompanionPose& p, float t);

/// 2.160: the companion in a level (display only, outside the simulation): it floats behind Nova's
/// shoulder on a spring, is glad of each shard, sad at a fall, cheers at the exit.
class CompanionFollower {
public:
    /// `centre`: Nova's centre (world pixels), `facing` her direction, `height` her box's height; `shards`,
    /// `deaths`: the run's counters so far; `finished`: the level is won.
    void update(Vec2 centre, float facing, float height, float dt, int shards, int deaths, bool finished);
    void reset() { placed_ = false; }
    /// Over the world (the camera `view`), `base` its stage and colours.
    void draw(Renderer& r, const WorldView& view, const CompanionPose& base) const;
    CompanionMood mood() const { return mood_; }

private:
    Vec2 pos_, vel_;
    bool placed_ = false;
    float t_ = 0.0f, moodT_ = 0.0f, lookX_ = 1.0f;
    CompanionMood mood_ = CompanionMood::Idle;
    int shards_ = -1, deaths_ = -1;
};

}  // namespace cosmic
