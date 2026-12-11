#pragma once

// Raid 2 « L'HORLOGER » (docs/HORLOGER.md): the raid's catalog (data/raids/horloger/horloger.json, written by
// tools/levelgen/raid_horloger.py; the server has its copy, server/src/raidHorloger.json) and the state the Dôme shows.
//
// The Échappement is a watch as big as a moon near Lyse; under its dome, six worlds laid out as the hours of a dial (la Serre
// d'Avant at 2, le Glacier de Demain at 4, la Forge en Boucle at 6, les Ruines d'Aethra at 8, les Archives Figées at 10, le
// Cadran Central at 12). Each world is shared by every group of the event: its state of repair (0 to 100 %, the weight of its
// missions done by any instance, accepted once for all by the consensus), its boss (asleep until the world is repaired,
// awake once its portal is open, fallen once for all: one health shared by every instance that fights it). Once the six
// bosses fell, the final route « La Montée vers l'atelier » (no ambush) leads every group to the Clockmaker, and the last
// fight, l'Innommé, the true master, is shared by every group (one health for every instance, one phase per world in the order
// the worlds were repaired: docs/HORLOGER.md « La Montée, l'Horloger et l'Innommé »). A world whose map does not exist yet is
// CLOSED (its reason said: never an empty map).

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Math.h"

namespace cosmic::raid {

class Branch;

struct HorlogerWorld {
    std::string part;       // « horloger_serre » (raid::Branch::builtin, the server's branch id)
    std::string dir;        // « serre »
    int hour = 12;          // its place on the dial (2, 4 … 12)
    std::string name, law, calm, boss, bossEnemy, reason;
    Color color{255, 255, 255, 255};
    bool open = false;      // its map exists
};

class Horloger {
public:
    bool parse(const Json& j, std::string* error = nullptr);
    /// The raid of the game's data, read once (null when it cannot be read).
    static const Horloger* builtin();
    const HorlogerWorld* world(const std::string& part) const;
    /// The world's branch (its zones, missions, arena) when it is open, else null.
    static const Branch* branchOf(const HorlogerWorld& w);

    int revision = 0;
    int minutes = 120;  // the raid's length: lost at its end if l'Innommé still stands (the owner's decision)
    std::string name;
    std::vector<HorlogerWorld> worlds;  // in the order of the hours
    std::string finalId, finalName, finalDescription, finalSealed;
    std::string finalDir;     // « montee » (data/raids/horloger/montee)
    bool finalOpen = false;   // its map exists (it opens once the six guardians fell)
    std::string innommeName, innommeDescription;
    /// The world of a part as its index in the order of the hours (0 la Serre … 5 le Cadran: InnommeRoutine::Law), -1 none.
    int indexOf(const std::string& part) const;
};

/// What the Dôme shows of a world: from the server (GET /raids/events/{id}/horloger) or the administrators' local test.
enum class BossState : uint8_t { Asleep, Awake, Fallen };
const char* bossStateText(BossState s);  // « endormi », « éveillé », « tombé »
/// L'Innommé: sealed (the six guardians not all fallen), open (the final route open: it waits in the workshop), pushed back
/// behind the watch (its shared health gone: once for all).
enum class InnommeState : uint8_t { Sealed, Open, Pushed };
const char* innommeStateText(InnommeState s);  // « scellé », « ouvert », « repoussé »

struct DomeMission {
    std::string id, label, kind;
    int weight = 0;
    bool done = false;
    std::string by;  // who did it (« [AUBE]·2 », « Groupe 1 », « vous »), "" unknown
};
struct DomeWorld {
    const HorlogerWorld* world = nullptr;
    bool open = false;
    std::string reason;  // closed: why
    int repair = 0;      // 0 to 100
    std::vector<DomeMission> missions;
    BossState boss = BossState::Asleep;
    int bossHealth = 10000;  // ten-thousandths left of its shared health (awake), 0 fallen
    int groups = 0;          // the groups (instances) in it now
    bool mine = false;       // my group is in it
};
struct DomeState {
    std::vector<DomeWorld> worlds;  // in the order of the hours
    int fallen = 0;                 // bosses fallen (of six)
    bool finalOpen = false;         // the six fallen
    bool local = false;             // the administrators' local test (nothing from the server)
    std::string note;               // a line under the title (the server's state, the test's)
    InnommeState innomme = InnommeState::Sealed;
    int innommeHealth = 10000;      // ten-thousandths left of its shared health
    int finalGroups = 0;            // the groups on the final route now
    bool finalMine = false;         // my group is on it
    std::vector<int> order;         // the worlds in the order they were repaired (their index in the order of the hours)
};

/// The Dôme of a local test: each world's state from its masks (bit = objective of its catalog), the instance's own.
DomeState localDome(const Horloger& h, const std::map<std::string, uint32_t>& masks);
/// The Dôme from the server's answer (`horloger` of GET /raids/events/{id}/horloger).
DomeState domeFromServer(const Horloger& h, const Json& answer);
/// The boss's state of a world from its mask: fallen (its objective done), awake (the world repaired), else asleep.
BossState bossStateOf(const Branch& b, uint32_t mask);

/// The administrators' local test of the raid (ADMINISTRATION › Raids › « L'Horloger »): each world's state kept for the
/// session (what the tests did in it: their branch state when they ended), so the Dôme shows the repair. Never sent.
std::map<std::string, uint32_t>& localMasks();
/// The local test: the worlds in the order the session's tests repaired them (their parts), and the administrators' « six
/// gardiens tombés » (a test state only, never online: the final route opens in the test even for a world still closed).
std::vector<std::string>& localRepairs();
bool& localSixFallen();
/// The local test's order of the Innommé's phases: the worlds repaired in the session, then the others in the order of the hours.
std::vector<int> localOrder(const Horloger& h);
/// « Marquer les six gardiens tombés (test) »: each open world's every objective done (repaired, its guardian fallen), the
/// worlds not repaired yet added to the order in the order of the hours, and the six counted as fallen.
void markSixFallen(const Horloger& h);
/// A world of the local test as its test ended (its branch state): repaired now, it takes its place in the order.
void noteLocalRepair(const std::string& part, bool repaired);

}  // namespace cosmic::raid
