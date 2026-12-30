#pragma once

// Simulation 53 (2.241, Les Lacs du dessous en profondeur): the strong currents and the mounts of the water.
// - CurrentEntity (game/gameplay/entities/Mechanics3.h): a current carries the creatures, the crates no one carries and the
//   mounts too (EnemyMount::current: the share of its push they take), turns as a whirlpool and beats on a cycle (a jet).
// - A swimmer that surfs (EnemyMount::surf, the Ondoyelle): at the surface it rides the water kWaterSurfSink deep, held to
//   it as the waves rise and fall, pushed down their slopes; its tail stroke goes through a current or a jet.
// - A swimmer that dives (EnemyMount::dive, the Plombeline): left alone under the water it keeps its depth; Down sends it
//   down faster (kDiveDown).

namespace cosmic {

constexpr int kStrongCurrentsSimulation = 53;
/// How deep a surfing mount rides (share of its height under the surface), how hard it is held there (1/s), its top rise.
constexpr float kWaterSurfSink = 0.4f;
constexpr float kWaterSurfSpring = 16.0f;
constexpr float kWaterSurfMaxRise = 380.0f;
/// The slope of a wave pushes it down the slope (px/s² for a slope of 1).
constexpr float kWaterSurf = 1100.0f;
/// Its top speed on the surface (× its swim speed): the waves carry it past its own.
constexpr float kWaterSurfTop = 1.5f;
/// A diver steered down goes this much faster than it swims (× its swim speed).
constexpr float kDiveDown = 1.35f;

}  // namespace cosmic
