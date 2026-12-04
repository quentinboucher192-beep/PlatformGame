#pragma once

// 2.119 (docs/TAS.md « Le planificateur d'arène »): how the search clears an arena — a combat zone whose doors stay
// closed until its waves are beaten — as fast as it can.
//
// Measured first (studyArenas, `cosmic_tas --arena-report`): the best run of sylvanox_03 found by a training of 2.116
// (1:31.975) spends 35 s in its arena of 14 enemies (three waves, 58 health), half of it with too little energy for a
// shot: the beam's random moves strike where they happen to be, rarely aim a shot at the flyers above, and spend the
// energy on dashes before the doors close. Nothing told the search which enemy to beat first, where to stand while the
// next wave comes, or when to keep its energy for a shot.
//
// The planner: a fight controller played in the REAL world (never a copy: the enemies, their blows and their flights are
// the game's own) from a state of the search — each step, a target among the enemies of the wave being fought (by one of
// a few orders: the nearest, the weakest, the flyers first, the walkers first, from one side), the way to it, a strike
// when its box is in reach of the attack (forward, upward, downward in the air), a shot of a ranged power carried when a
// shot in one of the eight directions of the stick meets it (its flight and the target's own motion), a dash into it, a
// jump toward it; between two waves, to where the next one appears; the energy orbs of the arena when the energy runs
// short. Each order makes a plan; the plans that clear the arena first (no death, the category kept) are offered to the
// beam as leads (source « arena »), from the state of the beam that fights: their states join the beam on their merit,
// the beam branches from them. Generic: nothing here knows a level, an enemy or a power by name (a shot is a power with a
// damage, a speed and a range; a dash, one whose behaviour is « dash »).
//
// Tool code only: nothing of the simulation changes (kSimulationVersion, the fingerprints).

#include <cstdint>
#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "game/gameplay/InputFrame.h"
#include "game/online/OnlineTypes.h"
#include "game/tas/ArenaWorld.h"

namespace cosmic {
class GameWorld;
class CombatZoneEntity;
class EnemySpawnEntity;
class Enemy;
class LevelEntity;
}  // namespace cosmic

namespace cosmic::tas {

class Sim;

/// One arena as a run fights it, studied frame by frame from the load (studyArenas).
struct ArenaFight {
    std::string zone;          // the combat zone's object
    int section = -1;          // 0-based: the section of the run where its doors close
    bool boss = false;         // a boss among its enemies
    size_t lockFrame = 0, clearFrame = 0;  // frames from the load (clearFrame 0: not cleared in the frames played)
    float lockClock = -1.0f, clearClock = -1.0f;
    struct Wave {
        float start = -1.0f, end = -1.0f;  // its enemies woken; its last one beaten
        int enemies = 0;
        float hp = 0.0f;
    };
    std::vector<Wave> waves;
    struct Kill {
        std::string id, kind;  // the spawn object, its enemy's definition
        int wave = 0;
        float clock = -1.0f;   // when it fell (negative: not in the frames played)
        float hp = 0.0f;
        bool flying = false;
    };
    std::vector<Kill> kills;   // in the order they fell (those that did not, last)
    float pauseSeconds = 0.0f;    // between two waves (the arena waits)
    float drySeconds = 0.0f;      // fighting, in the stretches of kDry s or more where no enemy of the arena was hurt
    float noKeySeconds = 0.0f;    // fighting, no attack and no power key held
    float starvedSeconds = 0.0f;  // fighting, less energy than the cheapest power that hurts (carried)
    float energyIn = 0.0f, energyMin = 0.0f, energyOut = 0.0f;
    int hearts = 0;               // health lost during the fight
    int attacks = 0, shots = 0;   // attack presses; presses of the key of a power that hurts
    float hp = 0.0f;              // the health of all its enemies
    std::vector<float> phases;    // a boss: the clock of each change of phase
    static constexpr float kDry = 0.5f;
    bool cleared() const { return clearClock >= 0.0f; }
    float seconds() const { return cleared() ? clearClock - lockClock : -1.0f; }
};

/// The arenas `run` fights (from the load, to its end or the exit), in the order their doors close.
std::vector<ArenaFight> studyArenas(Sim& sim, const std::vector<InputFrame>& run);
/// One line for the log (French, like the tool's log): the fight, where its time went, the order of the kills.
std::string describeFight(const ArenaFight& f);

/// How the controller fights (one plan per policy).
struct FightPolicy {
    enum class Order : uint8_t { Nearest, Weakest, FlyersFirst, WalkersFirst, LeftFirst, RightFirst };
    Order order = Order::Nearest;
    float reserve = 0.0f;   // energy kept: a shot only above it
    bool dashTravel = true; // a dash toward a target far away on its level
    /// For the log: « proche », « faible »...
    const char* name() const;
};
/// The policies tried, in order (each one a plan).
std::vector<FightPolicy> fightPolicies();

/// One plan of the controller, from the state it was made from.
struct ArenaPlan {
    FightPolicy policy;
    std::vector<InputFrame> frames;  // played from that state (the first one's presses from the keys held before)
    bool cleared = false;   // every arena fighting there cleared at its last frame
    int left = 0;           // the enemies still to beat (the arenas fighting) at its end
    float hpLeft = 0.0f;    // their health
    int hearts = 0;         // health lost
    float clock = 0.0f;     // the level's clock at its end
    bool cut = false;       // Nova died in it: cut back to a second before, while she still had more than a heart
    /// The rank of a plan: cleared first (the earliest, a heart lost counting as kHeartFrames), then the fewest left.
    double cost() const;
    static constexpr double kHeartFrames = 30.0;
};

struct ArenaPlanOptions {
    int horizon = 2400;     // frames a plan plays at most (20 s)
    int tail = 0;           // frames played on after the clear (toward where the controller was going)
    size_t keep = 3;        // plans returned at most (the best first)
    RunCategory category = RunCategory::AnyPercent;
    int deaths = 0;         // deaths already in the run (one more: the plan is dropped)
    int damage = 0;         // blows already taken (Sans dégât: one more drops it)
};

/// The arenas of a world being fought now (their doors closed), and how much is left of them.
struct ArenaNow {
    bool fighting = false;
    int left = 0;           // enemies still to beat
    float hpLeft = 0.0f;
    size_t zones = 0;
};

/// A press that hurts an enemy of an arena being fought, from the state the world is in now (ArenaPlanner::aims): the
/// key, the stick when it is pressed (the aim: a strike forward, up or down; a shot in one of eight directions; a dash on
/// the level), how soon it meets the enemy. The beam's moves press them (Search.cpp: an aimed press is a rare draw among
/// its random moves — a shot up and to the side at a flyer, about one move in three hundred).
struct ArenaAim {
    int8_t key = -1;          // an Action (Attack, a power's slot key)
    int8_t ax = 0, ay = 0;    // the stick when it is pressed
    int8_t toward = 0;        // the way to the enemy it aims at (-1, 0, 1: the move goes on toward it)
    float in = 0.0f;          // s before it meets the enemy
    bool strike = false;      // the attack (not a power)
};

/// The fight controller (deterministic: the same world and policy give the same plan). One per thread: it remembers
/// the combat zones of the world it was last given (an entity keeps its address in a world and all its savestates).
class ArenaPlanner {
public:
    /// The arenas of `w` fighting now.
    ArenaNow now(const GameWorld& w);
    /// The plans from the state `from` of `A` (one per policy of fightPolicies(), the best `o.keep` returned, the best
    /// first; a plan that dies or breaks the category is dropped). `held`: the keys held before. `A` is left at `from`.
    /// `steps`: frames simulated (counted).
    std::vector<ArenaPlan> propose(ArenaWorld& A, const ArenaWorld::State& from, uint32_t held, const ArenaPlanOptions& o, int64_t* steps = nullptr);
    /// One plan with `policy` (the world played from where it is now; not restored).
    ArenaPlan play(ArenaWorld& A, uint32_t held, const FightPolicy& policy, const ArenaPlanOptions& o, int64_t* steps = nullptr);
    /// The presses that hurt an enemy of an arena being fought now: the attack when one is in its reach, the shots of the
    /// powers ready that meet one (the soonest per aim), a dash into one on its level; the soonest first, `most` at most.
    /// A key held in `held` is not pressed (it must be released first). Nothing when no arena fights.
    std::vector<ArenaAim> aims(const GameWorld& w, uint32_t held, size_t most = 4);

private:
    void bind(const GameWorld& w);
    const GameWorld* bound_ = nullptr;
    struct Zone {
        CombatZoneEntity* zone = nullptr;
        std::vector<std::vector<const EnemySpawnEntity*>> waves;  // its waves' spawns (where the next one appears)
    };
    std::vector<Zone> zones_;
};

}  // namespace cosmic::tas
