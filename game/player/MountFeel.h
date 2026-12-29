#pragma once
// 2.168 (simulation 26, kMountFeelSimulation): how a ridden creature moves (Player::stepMountMove), and what its data are
// worth there (the mounts' guide shows it, ui/screens/MountGuideScene.cpp). docs/ENEMY_FORMAT.md § 2.18.

#include "game/enemies/EnemyDefinition.h"

namespace cosmic {

/// 2.168 (simulation 26, kMountFeelSimulation): how each kind of creature moves — the mockup validated in 2.167 —, worth
/// for its reference creature (data/enemies); another creature of its kind scales it by its own data (mountFeel).
struct MountFeel {
    float speed, accel, brake, turn, air, airBrake;  // px/s; px/s²: start, stop, turn on the ground, then in the air
    float height, apex, fallGravity, maxFall, regen;  // its jump (px, s to its top), × gravity falling, px/s, endurance/s
    float gallopSpeed = 0, gallopDelay = 0, gallopAccel = 0, bound = 1;                       // runner
    float glideSpeed = 0, glideFall = 0, beat = 0, beatMax = 0, beatCost = 0, beatEvery = 0;  // flyer: glide, wing beats
    float dive = 0, pullOut = 0, pullOutMax = 0;                                              // flyer: dive, pull-out
    float climb = 0, climbCost = 0, grip = 0, slip = 0, kickX = 0, kickY = 0, leap = 0, leapCost = 0;  // climber
    float swim = 0, swimAccel = 0, drag = 0, stroke = 0, strokeCost = 0, buoyancy = 0;                   // swimmer
    float refSpeed = 1, refJump = 1, refEffort = 1, refRegen = 1, refCost = 1;  // its reference creature's data
};
// drake_coureur: a trot, then its gallop after 0.55 s of run-up (a bound 30 % higher, its momentum kept in the air).
inline constexpr MountFeel kRunnerFeel{.speed = 180, .accel = 900, .brake = 1150, .turn = 1500, .air = 750, .airBrake = 220, .height = 94,
                       .apex = 0.4f, .fallGravity = 1.5f, .maxFall = 400, .regen = 35, .gallopSpeed = 270, .gallopDelay = 0.55f,
                       .gallopAccel = 240, .bound = 1.3f, .refSpeed = 1.6f, .refJump = 1.35f, .refEffort = 170, .refRegen = 35,
                       .refCost = 30};
// wyverne: Jump held beats its wings (each beat costs endurance), else it glides; Down dives, its speed given back.
inline constexpr MountFeel kFlyerFeel{.speed = 150, .accel = 1000, .brake = 1300, .turn = 1800, .air = 520, .airBrake = 90, .height = 50,
                      .apex = 0.36f, .fallGravity = 1.4f, .maxFall = 380, .regen = 40, .glideSpeed = 230, .glideFall = 55,
                      .beat = 215, .beatMax = 285, .beatCost = 10, .beatEvery = 0.28f, .dive = 500, .pullOut = 0.6f,
                      .pullOutMax = 340, .refSpeed = 1.25f, .refJump = 1.1f, .refEffort = 140, .refRegen = 30, .refCost = 25};
// drake_grimpeur: holds a wall it touches (almost free when still), hoists itself over its top, leaps or kicks off.
inline constexpr MountFeel kClimberFeel{.speed = 175, .accel = 1300, .brake = 1700, .turn = 2400, .air = 950, .airBrake = 400, .height = 66,
                        .apex = 0.36f, .fallGravity = 1.6f, .maxFall = 380, .regen = 35, .climb = 150, .climbCost = 16, .grip = 4,
                        .slip = 55, .kickX = 190, .kickY = 300, .leap = 330, .leapCost = 12, .refSpeed = 1.15f, .refJump = 1.05f,
                        .refEffort = 150, .refRegen = 35, .refCost = 20};
// drake_nageur: swims with momentum where it is steered, floats at the surface, Jump strikes with its tail.
inline constexpr MountFeel kSwimmerFeel{.speed = 125, .accel = 800, .brake = 1200, .turn = 1600, .air = 700, .airBrake = 350, .height = 44,
                        .apex = 0.34f, .fallGravity = 1.5f, .maxFall = 380, .regen = 35, .swim = 240, .swimAccel = 650, .drag = 380,
                        .stroke = 420, .strokeCost = 14, .buoyancy = 60, .refSpeed = 1.0f, .refJump = 1.0f, .refEffort = 260,
                        .refRegen = 35, .refCost = 10};
inline constexpr float kMountRegenDelay = 0.35f;  // s without effort before its endurance comes back
inline constexpr float kMountAirRegen = 0.25f;  // × its pace, a flyer gliding: never enough to stay up (a beat lifts 3 px a point)

inline MountFeel mountFeel(const EnemyMount& m) {
    MountFeel f = m.kind == MountKind::Flyer ? kFlyerFeel
                  : (m.kind == MountKind::Climber ? kClimberFeel : (m.kind == MountKind::Swimmer ? kSwimmerFeel : kRunnerFeel));
    const float s = m.speed / f.refSpeed, e = m.effortSpeed / f.refEffort, c = m.effortCost / f.refCost;
    for (float* v : {&f.speed, &f.gallopSpeed, &f.glideSpeed, &f.pullOutMax}) *v *= s;
    for (float* v : {&f.beat, &f.beatMax, &f.climb, &f.leap, &f.swim, &f.stroke}) *v *= e;
    for (float* v : {&f.beatCost, &f.climbCost, &f.grip, &f.leapCost, &f.strokeCost}) *v *= c;
    f.regen *= m.staminaRegen / f.refRegen;
    // 2.236 (the mounts of L'Outremonde): what a creature changes of its kind's feel on its own; at 1, nothing.
    for (float* v : {&f.accel, &f.brake, &f.turn, &f.air, &f.airBrake, &f.gallopAccel, &f.swimAccel}) *v *= m.accel;
    for (float* v : {&f.fallGravity, &f.maxFall, &f.dive}) *v *= m.weight;
    f.buoyancy /= m.weight;
    f.glideFall *= m.glide;
    return f;
}

/// Its jump speed (px/s): its data's `jump` against its reference creature's (the height grows as its square).
inline float mountJumpSpeed(const MountFeel& f, const EnemyMount& m) { return 2.0f * f.height / f.apex * (m.jump / f.refJump); }

}  // namespace cosmic
