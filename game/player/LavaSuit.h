#pragma once

// Simulation 50 (La Forge noyée): the lava suit. An object of L'Outremonde (« combinaison », data/outremonde/objets.json,
// kept for good in the save: Etat::combinaison) or a pickup of a level (« lava_suit »): in a pool of lava she swims as in
// water while its reserve lasts; the reserve empties in the lava and fills again out of it. Empty in the lava, or without
// the suit, the lava kills as it always did. The jets of the geysers still kill (only the pools are swum).

namespace cosmic {

/// The first rules that know the suit (game/online/LevelFingerprint.h, kSimulationVersion 50).
constexpr int kLavaSuitSimulation = 50;
/// Its reserve, full (seconds in the lava).
constexpr float kLavaReserve = 8.0f;
/// How fast it fills again out of the lava (seconds of reserve per second).
constexpr float kLavaRefill = 2.0f;

// The lava mount (EnemyMount::lava, the Scorielle of La Forge noyée): ridden, it floats on a lava pool (Player::floatOnLava).
constexpr int kLavaMountSimulation = 50;
/// How deep it rides in the lava (px of its box under the surface).
constexpr float kLavaFloatSink = 6.0f;
/// How hard it is held to the surface (1/s: the share of the gap closed in a second), and its top speed there (px/s).
constexpr float kLavaFloatSpring = 18.0f;
constexpr float kLavaFloatMaxRise = 420.0f;
/// The slope of a wave pushes it down the slope (px/s² for a slope of 1): it surfs.
constexpr float kLavaSurf = 1400.0f;
/// Left alone on the lava, its drift slows by this share a second (the waves' slopes still carry it).
constexpr float kLavaFloatDrag = 1.5f;
/// After a lava geyser burnt her mount: the jets spare her for this long (s), the time to be thrown out of them.
constexpr float kGeyserBurnGrace = 1.0f;

}  // namespace cosmic
