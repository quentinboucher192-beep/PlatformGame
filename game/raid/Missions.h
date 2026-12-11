#pragma once

// Raid 2 « L'Horloger » (docs/HORLOGER.md): the four missions of a world, played in the simulation. raid::RaidRun keeps one
// Missions per zone world (the world of la Serre d'Avant has eight) and runs it around each step of that world, at the same
// step on every computer of the instance; its state is in the run's digest. Nothing here reads the clock, the camera, the
// network or the interface: only the frames of the step, the world and the world's state (the missions already done, by
// this instance or another one: RAID_STATE).
//
// * before the world's step: the frame of a player carrying a piece loses its dash and its shots (the keys of those powers),
//   and every seat's health is noted (a player hit drops their piece);
// * after it: pickups (Interagir near a piece), drops (hit, down, gone), deliveries (the carrier in the mechanism), the
//   pieces falling to the floor (a piece dropped in the void goes back to its place), the keys wound by the players' blows
//   and shots (GameWorld::powerHitObserver) and their springs running down, the plates held and the lever worked, the
//   defence of a mechanism (its waves, its health, its repair going on or back).
//
// A mission done is told to the run (`done`): its objective, its alert, the contribution of each player who took part
// (`helpers`: the carriers of its pieces, the players who wound its keys, those on its plates and at its lever, those who
// defended it), and its report « mission » to the server (accepted by the consensus of the instance).

#include <cstdint>
#include <string>
#include <vector>

#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/raid/RaidBranch.h"

namespace cosmic::raid {

struct MissionPiece {
    Vec2 at, home;        // its feet now, and where it lies at first
    int carrier = -1;     // the seat carrying it, -1 none
    bool delivered = false;
    float vy = 0.0f;      // falling
    uint8_t carried = 0;  // the seats that carried it (bit = seat)
};

struct MissionState {
    bool done = false;
    uint8_t helpers = 0;  // the seats that took part (bit = seat)
    // Carry
    std::vector<MissionPiece> pieces;
    int delivered = 0;
    // Wind: the steps left of each key's spring
    std::vector<int> wind;
    // Defend
    bool started = false;
    int progress = 0;    // steps of repair done
    int hp = 0;          // its health × kSimHz
    int waveTimer = 0;   // steps before the next wave (Defend, and the reinforcements of Wind and Hold)
    int wave = 0;        // waves sent
    int setbacks = 0;    // times its health fell to nothing
    int steps = 0;       // steps since it started
    std::vector<uint32_t> foes;  // the enemies of its waves (uid)
};

/// A blow or a shot of a player this step (GameWorld::powerHitObserver), for the keys.
struct MissionHit {
    std::string power;
    Rect area;
    int who = -1;  // the seat whose attack it is (-1 unknown)
};

/// A mission done this step: its index in ZoneRules::missions and who took part.
struct MissionDone {
    int mission = -1;
    uint8_t helpers = 0;
};

class Missions {
public:
    /// The missions of a zone just loaded, those done in `mask` done already.
    void load(const ZoneRules& rules, uint32_t mask);
    bool empty() const { return states_.empty(); }
    /// Before the world steps: the carriers' frames lose their dash and their shots; every seat's health noted.
    void before(const GameWorld& w, InputFrame* frames, int count);
    /// After the world stepped (see the header). `hits` is consumed.
    void after(GameWorld& w, const InputFrame* frames, int count, const ZoneRules& rules, uint32_t mask, std::vector<MissionHit>& hits,
               std::vector<MissionDone>& done, std::vector<std::string>& alerts);
    /// A seat leaves this zone (a passage): its piece drops where it stands.
    void release(GameWorld& w, int seat);
    /// The world's state changed (another group did a mission): those done here too (their pieces dropped, their waves gone).
    void sync(GameWorld& w, const ZoneRules& rules, uint32_t mask);
    uint64_t hash() const;
    const std::vector<MissionState>& states() const { return states_; }

    // ------------------------------------------------------------------ rules shared with the screens and the bots
    /// Every ambush before the mission beaten (in `mask`): else it does nothing yet.
    static bool available(const MissionRules& m, uint32_t mask);
    static int ambushesLeft(const MissionRules& m, uint32_t mask);
    /// The steps a key's spring lasts with `playing` players in play in the zone (longer when fewer play).
    static int springSteps(const MissionRules& m, int playing);
    /// The players each plate asks for with `playing` players in play: one of them works the lever, the others are shared
    /// between the plates in their order (never more than a plate wants): 1 player: no plate, 2: one player on the first.
    static std::vector<int> plateNeeds(const MissionRules& m, int playing);
    /// The players in play in a world (on their feet, not reappearing), as a mask of seats.
    static uint8_t inPlay(const GameWorld& w);
    /// A piece's box (16 × 16 over its feet), its pickup reach.
    static Rect pieceBox(Vec2 feet) { return Rect{feet.x - 8.0f, feet.y - 16.0f, 16.0f, 16.0f}; }
    static constexpr float kPickupReach = 14.0f;
    /// The share of its health under which a defended mechanism's repair goes back.
    static constexpr int kDamagedPercent = 35;
    /// Docs/HORLOGER.md §17 (« aucune réapparition infinie »): a mission's waves are those of its list, each once. The
    /// enemies of a wave of `listed` with `playing` players in play: all of them from four players, else a share (its first
    /// ones, never none: 1 player a quarter, 2 a half, 3 three quarters, rounded up).
    static size_t waveSize(size_t listed, int playing);
    /// The waves of its list still to come.
    static int wavesLeft(const MissionRules& m, const MissionState& s);
    /// The seat carrying a piece of a mission (-1 none), and which (mission, piece).
    int carrierPiece(int seat, int* mission = nullptr) const;
    /// What a mission shows (its line in « Ce qu'il reste à faire », the pill over it): its progress (0 to 1) and a short
    /// count (« 2 / 3 pièces », « 1 / 3 clés », « 3 / 4 sur les plaques », « 45 % · 80 PV »).
    struct View {
        float progress = 0.0f;
        std::string count;
        bool available = false, done = false, started = false;
        int hpPercent = 100;
        bool damaged = false;
    };
    View view(const MissionRules& m, size_t index, const GameWorld& w, uint32_t mask) const;

private:
    void drop(GameWorld& w, MissionPiece& p, int seat);
    void fall(const GameWorld& w, MissionPiece& p) const;
    void clearFoes(GameWorld& w, MissionState& s);
    /// Its foes still alive kept (the dead forgotten); while `engaged`, a wave every `every` seconds (the first at once),
    /// never more than `cap` of its foes at once; the waves of its list each once (HORLOGER_REVISION 2: never in a loop),
    /// each one's size for the `playing` players in play (waveSize).
    void waves(GameWorld& w, const MissionRules& m, MissionState& s, bool engaged, size_t cap, int playing);
    std::vector<MissionState> states_;
    int health_[kMaxInstancePlayers] = {};
};

}  // namespace cosmic::raid
