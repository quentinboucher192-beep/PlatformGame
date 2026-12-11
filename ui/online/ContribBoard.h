#pragma once

// The tab « Contributions » of a raid's pause (docs/RAIDS.md « Le tableau des contributions par boss »), in every mode: a
// raid online, an administrator's test, « Simuler un raid complet », Asterion and L'Horloger (the Dôme too, its own button).
//
// * One entry per boss of the raid being played: Asterion's seven gigaboss and the Cœur; L'Horloger's Dôme (the repair of
//   its six worlds, the missions of each player), its six guardians and l'Innommé. Each with its animated sprite (the
//   bestiary's, as the raids' sheets draw it; the Dôme: its turning gear and escapement) and its life: its health and phase
//   when this computer or the server really knows them, « vaincu » and when, « pas encore atteint », endormi, scellé.
// * Each player's numbers in the boss chosen (everything raid::Contributions counts: damage to the boss and in all, weak
//   points broken, mechanisms, support, deaths, revives done and received, objectives, missions, time in play, present at
//   its fall), sorted by any column, the details of the focused player under the table.
// * « Raid entier », each group by its name, « Mon groupe »: what this computer simulates (its own instance; every group of
//   the simulated raid), and online the other groups of the player's clan from the server (GET …/contributions: validated
//   data only). A number nobody knows is written « — » and said so, never invented.
//
// Display only: the model is made from the simulations and the server's answer, nothing here touches a run.

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "engine/core/Math.h"

namespace cosmic {

class GameServices;
class UIContext;
namespace raid {
class RaidRun;
class RaidSimulation;
struct DomeState;
}  // namespace raid
namespace raids {
struct Board;
}

namespace contribboard {

/// One player's numbers in one entry (their instances there added up). `record`: the record's numbers are known (the
/// gigaboss's damage, weak points, vents, time…); `zones`: the zones' tables' (mechanisms, deaths, revives…).
struct Stats {
    bool record = false;
    int64_t bossDamage = 0, damage = 0, avoided = 0;  // tenths
    int blocks = 0, rescues = 0, vents = 0, weakPoints = 0, objectives = 0;
    uint32_t ticks = 0;
    bool atFall = false;  // in play when the gigaboss fell
    bool zones = false;
    bool zonesV2 = true;  // deaths, revives, mini-bosses known (every table of 2.78 on)
    int64_t zoneBoss = 0, zoneDamage = 0, miniDamage = 0;  // tenths
    int support = 0, mechanisms = 0, zoneObjectives = 0, deaths = 0, revives = 0, revived = 0;
    std::vector<std::string> missions;  // L'Horloger: the missions they took part in (their names)
    void add(const Stats& o);
};

struct Line {
    std::string name;
    bool verbatim = true;  // a player's name (as written); false: a French text (« Joueur parti (place 3) »)
    Color color{94, 224, 255, 255};
    bool me = false;
    int group = -1;  // its group (Model::groups)
    Stats s;
};

/// What is known of a boss's life.
enum class Life : uint8_t { Unknown, NotReached, Sealed, Asleep, Fighting, Fallen };

/// L'Horloger: a world's repair in the Dôme's entry.
struct World {
    std::string name;
    Color color{255, 255, 255, 255};
    int repair = -1;  // 0 to 100, -1 unknown
};

struct Entry {
    enum class Kind : uint8_t { Dome, Boss, Final } kind = Kind::Boss;
    std::string branch;  // its branch's id (« asterion_crane », « horloger_serre », « dome »)
    std::string part;    // « crane », « horloger_serre »
    std::string name;    // the boss (« Skullmaw », « Le Jardinier », « Le Dôme »)
    std::string place;   // its part, its world (« CRÂNE », « La Serre d'Avant »)
    std::string enemy;   // its sprite (the bestiary's id), "" none
    Color color{94, 224, 255, 255};
    Life life = Life::Unknown;
    int precision = 0;      // where its life comes from: 0 nothing, 1 the server, 2 a simulation on this computer
    float health = -1.0f;   // 0..1, -1 unknown
    int phase = 0;          // 0 unknown
    bool shared = false;    // one health for every group (the Cœur, a guardian, l'Innommé)
    std::string when;       // its fall (« reste 47:30 »), "" unknown
    std::string note;       // what is (not) known of it, in French
    std::vector<std::string> fights;  // the fights of each group (« [AUBE]·1 · phase 2 »), as the server tells them
    int groupsHere = -1;    // the groups in its branch now (-1 unknown)
    int repair = -1;        // L'Horloger: its world's repair (asleep until 100)
    std::vector<World> worlds;  // the Dôme: each world's repair
    std::vector<Line> lines;
};

struct Group {
    std::string name;
    bool verbatim = false;  // « [AUBE]·2 » (as the server writes it); false: « Groupe 3 », in French
    bool mine = false;
};

struct Model {
    std::string raid = "asterion";
    std::vector<Group> groups;
    int mine = -1;  // my group (index), -1 none
    std::vector<Entry> entries;
    std::string source;   // where the numbers come from (French, one line)
    std::string missing;  // what is not known yet (French), "" nothing
};

// ------------------------------------------------------------------------------------- the model

/// The raid's entries (Asterion: the seven gigaboss, then the Cœur; L'Horloger: the Dôme, the six guardians, l'Innommé),
/// nothing known yet.
Model base(const std::string& raid);
/// The entry of a branch (its id or its part), -1 none.
int entryOf(const Model& m, const std::string& branch);
/// A group (its index; the existing one of that name).
int addGroup(Model& m, const std::string& name, bool verbatim, bool mine);

/// Who a seat of an instance is (`later`: a newer holder of that seat exists: this one left).
struct Seat {
    std::string name;
    bool verbatim = true;
    Color color{94, 224, 255, 255};
    bool me = false;
};
using SeatFn = std::function<Seat(int seat, bool later)>;

/// An instance simulated on this computer (online, a test, a simulated group): its players' records, zones and missions
/// in its branch's entry (L'Horloger: and in the Dôme's).
void addRun(Model& m, int group, const raid::RaidRun& run, const SeatFn& who);
/// The life of the run's gigaboss from its own simulation (its lair: its health and phase, the Cœur's and the guardians'
/// shared health as given to it; fallen: `fallenWhen`).
void lifeFromRun(Model& m, const raid::RaidRun& run, const std::string& fallenWhen);
/// L'Horloger's local test (ADMINISTRATION): the Dôme and each guardian's state from the session's worlds (no health).
void fromDome(Model& m, const raid::DomeState& d);
/// « Simuler un raid complet »: every group (its stints in other branches too), every part's life. `who(group, seat)`;
/// `when(tick)` the raid's clock at a step; `mine`: the group whose place this computer holds (-1 none).
void fromSimulation(Model& m, const raid::RaidSimulation& sim, int mine, const std::function<Seat(int group, int seat)>& who,
                    const std::function<std::string(uint32_t tick)>& when);
/// The server's answer: my clan's groups (all but the instance this computer plays live: `liveGroup` its number, 0 none,
/// `liveBranch` its branch), every boss's life (unless a simulation here knows it better). `when(seconds ago)`.
void addServer(Model& m, const raids::Board& b, int liveGroup, const std::string& liveBranch, const std::function<std::string(int ago)>& when);

// ------------------------------------------------------------------------------------- what is shown

struct View {
    int entry = 0;   // the boss chosen
    int choice = 0;  // 0 « Raid entier », 1..n a group, n + 1 « Mon groupe » (when known)
    int sort = 0;    // a column of the entry (sortChoices)
};
/// « Raid entier », each group by its name, « Mon groupe » when this computer's group is known (French, or a group's name).
std::vector<std::string> groupChoices(const Model& m);
/// The group a choice shows (-1: every group).
int groupOfChoice(const Model& m, int choice);
/// The columns of an entry (its sort keys), in French.
std::vector<std::string> columns(const Entry& e);
/// A line's value in column `c` (-1 unknown: « — »).
int64_t value(const Entry& e, const Line& l, int c);
/// The lines of the entry for that view: the group chosen, sorted by its column (best first, then by name).
std::vector<Line> shown(const Model& m, const Entry& e, const View& v);
/// Its life in words (« 62 % · phase 2 », « Vaincu · reste 47:30 », « Pas encore atteint »…), French; short: for a tile.
std::string lifeText(const Entry& e, bool shortly = false);
/// The details of a line (« Dégâts totaux 12 345 · évités 120 · … »), « · » between its parts, in the language shown
/// (each part translated by itself: draw it with i18n::keep).
std::string details(const Entry& e, const Line& l);

// ------------------------------------------------------------------------------------- drawing

/// The navigation of the place it is drawn in (the pause: PauseMenu's stops; ← → on a choice).
struct Nav {
    std::function<void(const std::string& id, bool choice)> stop;  // a stop drawn here (its hotspot), in order
    std::function<int(const std::string& id)> step;                 // ← → on that choice this frame (-1, 0, 1)
};
/// Its widgets' names (relative to the id scope it is drawn in).
inline const char* kGroupId = "contrib/group";
inline const char* kSortId = "contrib/sort";
inline const char* kStripId = "contrib/bosses";
std::string rowId(int i);
/// The board in `area`: the group and sort choices, the bosses' strip (sprite, life), the boss chosen (its bar, its
/// note), its players' table (scrolled), the focused player's details. Everything measured into its place.
void draw(GameServices& g, const Rect& area, const Model& m, View& v, const Nav& nav, float t);
/// The boxes of its texts drawn last (tests: none over another, none out of `area`).
const std::vector<Rect>& drawnTexts();

}  // namespace contribboard
}  // namespace cosmic
