#pragma once

#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "game/levels/DifficultyRating.h"
#include "game/levels/LevelData.h"

namespace cosmic {

class ContentDatabase;

/// What the campaign steps did to one level (2.45).
struct CampaignPipelineReport {
    int gatesAdded = 0;      // seals: gates against the shortcuts found
    int stations = 0;        // power stations planned (each: a sign and its tablets)
    int tablets = 0;
    int stationsRemoved = 0; // the stations of before, replaced by the new plan
    bool sealsKept = false;     // 2.165: the seals changed by hand (kSealsByHand): none added
    bool stationsKept = false;  // 2.165: changed by hand in the editor (kStationsByHand): kept as they are, not planned again
    DifficultyRating rating;
    std::vector<std::string> notes;  // what the admin should know (a checkpoint skipped…)
};

/// 2.165: the level's metadata set by the editor once an administrator changes a power station by hand (a tablet
/// or a sign deleted, moved, added, its power changed): the pipeline keeps the stations as they are instead of
/// planning them again (a tablet deleted no longer comes back at the publication).
inline constexpr const char* kStationsByHand = "stationsByHand";
/// The station objects (tablets and signs placed by the pipeline) of a level's JSON (LevelData::toJson), in order:
/// their id, type, place and power (not their other properties: the editor fills in defaults when one is selected).
Json powerStationObjects(const Json& level);
/// 2.165: the same for the seals (gates against the shortcuts): once one is deleted, moved or added by hand, the
/// pipeline adds none (a gate deleted no longer comes back).
inline constexpr const char* kSealsByHand = "sealsByHand";
Json sealObjects(const Json& level);  // their id and place

/// The steps of the campaign pipeline of tools/levelgen, on ONE level edited by an
/// administrator before it is published as a revision (ADMINISTRATION › Campagne), so that it
/// stays as consistent as the generated levels:
///   1. seals (--seal-levels): the shortcut detector (analyzeLevel) and its gates
///      (suggestGates), solid columns of the level's most common material, added like
///      levelkit.apply_seals (ids seal_<n>, props.seal);
///   2. power stations (--plan-stations): the stations of before are removed (the generator
///      builds a level without them), then planPowerStations places the tablets and their
///      sign like levelkit.apply_power_slots;
///   3. rating (--rate-levels): rateDifficulty, sent with the revision.
/// `revision`: metadata.revision of the new revision (part of its fingerprint).
LevelData prepareCampaignRevision(const LevelData& level, const ContentDatabase& content, int revision, CampaignPipelineReport* report = nullptr);

}  // namespace cosmic
