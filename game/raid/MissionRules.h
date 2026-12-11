#pragma once

// Raid 2 « L'Horloger » (docs/HORLOGER.md): the missions of a world, as its level declares them (metadata.raid.missions,
// written by tools/levelgen/raid_horloger.py, pixels), and its central well (metadata.raid.well). Data only: the rules that
// play them are game/raid/Missions (in the simulation, run by raid::RaidRun).

#include <cstdint>
#include <string>
#include <vector>

#include "engine/core/Math.h"

namespace cosmic::raid {

/// The four missions of a world.
/// * Carry: pieces (cogs, springs) lying on the floors, brought back to the mechanism (`target`): Interagir picks one up;
///   carrying, neither dash nor shot (game/raid/Missions strips those keys from the frame); hit, the piece drops where the
///   player is and falls to the floor; anyone may pick it up again.
/// * Wind: keys (`keys`) hit (a blow, a shot) before their spring (`seconds`, longer when fewer play) runs out: done at the
///   step they are all wound at once.
/// * Hold: plates (`plates`, each its players) held at the same step while another player works the lever (`target`,
///   Interagir); the players asked shrink with the players in play (never a deadlock at 1 or 2: one player works the lever
///   alone, two hold one plate and work the lever).
/// * Defend: Interagir at the mechanism (`target`) starts its repair: `seconds` of it while waves (`waves`, one every `every`
///   seconds) attack it; each enemy within `radius` of it takes `damage` health a second from it (`hp`), and with none near
///   its health comes back (twice `damage` a second); under 35 % of its health the repair goes back (a quarter of its pace),
///   at none it falls back by a quarter (its health half restored).
/// Reinforcements (the owner's wish: mini-bosses of the campaign in the missions too): a Wind or Hold mission may have
/// `waves` as well: they come while it is under way (a key wound, a player on a plate), one every `every` seconds; a Carry
/// mission's pieces are guarded by enemies of the level itself. The waves of a mission done withdraw (gone).
/// HORLOGER_REVISION 2 (docs/HORLOGER.md §17): the waves of a mission are those of its list, each once, never again in a
/// loop (sized for the players in play: Missions::waveSize); a defence's list covers its repair (the generator checks it).
enum class MissionKind : uint8_t { Carry, Wind, Hold, Defend };
const char* missionKindId(MissionKind k);

struct MissionPlate {
    Rect rect;
    int players = 1;
};
struct MissionSpawn {
    std::string enemy;
    Vec2 at;  // the feet
};

struct MissionRules {
    std::string id;     // its objective in the world's catalog (role « mission »)
    int index = -1;     // its bit in the world's state
    MissionKind kind = MissionKind::Carry;
    std::string label;  // the catalog's (French; translated where it is drawn)
    std::string piece;  // Carry: « rouage », « ressort » (its sprite)
    /// The ambushes of the world before it (the gates between it and the well): it does nothing while one is to beat
    /// (« Embuscade à vaincre d'abord »).
    std::vector<std::string> ambushes;
    std::vector<int> ambushIndex;
    Rect target;              // Carry: where the pieces go; Hold: the lever; Defend: the mechanism
    std::vector<Vec2> pieces; // Carry: where each piece lies at first (feet)
    int need = 0;             // Carry: the pieces to bring
    std::vector<Rect> keys;   // Wind
    float seconds = 20.0f;    // Wind: a key's spring with 6 players or more; Defend: the repair's length
    std::vector<MissionPlate> plates;  // Hold
    int hp = 100;             // Defend
    float radius = 96.0f;
    int damage = 3;           // health a second per enemy near it
    float every = 14.0f;
    std::vector<std::vector<MissionSpawn>> waves;
};

/// The central well of a world (metadata.raid.well): its shaft (drawn open), the broken mechanism at its bottom (the pieces
/// go there, the great wheel is defended there, its gears come back as the world is repaired) and its portal's passage.
struct WellInfo {
    bool present = false;
    Rect rect;
    Rect mechanism;
    std::string portal;  // the id of the passage that opens at 100 %
    std::vector<Rect> balconies;  // one over the well on each side of every floor: its repair is shown there
};

/// Raid 2, les Archives Figées (docs/HORLOGER.md « Les registres »): a register (metadata.raid.sequences). Its book shows the
/// day its door opened: its three mechanisms (levers) worked one after the other, each at its own hour of its clock of the
/// hours (H18). The order and the hours come from the instance (RaidRun::sequenceOf); its objective (role « archive ») is
/// reported once its door opens; its ambushes (those of its wing under it) are what the server waits for.
struct SequenceRules {
    std::string id;     // its objective
    int index = -1;
    std::vector<std::string> levers;  // its three mechanisms, in their places' order
    std::string clock, door;
    Rect book, room;
    std::vector<std::string> ambushes;
};

}  // namespace cosmic::raid
