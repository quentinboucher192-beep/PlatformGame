#pragma once

// Raid « L'Horloger »: L'INNOMMÉ, the true master of the Échappement, the last fight (docs/HORLOGER.md « La Montée, l'Horloger
// et l'Innommé »). An entity out of time (data/enemies/innomme.json: its shadow's sweep, its fragments of worlds, its seeking
// stars, its rain of stars), for eight players; around the rules of raid::Gigaboss (health for the seats, phases, fall):
//
// * it stands OUT OF TIME: nothing hurts it (its armour) except in its WINDOWS, which the group opens by fulfilling the
//   objective of the law it holds; a window lasts `exposed` s (it staggers as it opens);
// * ONE PHASE PER WORLD, in the order the worlds were repaired (Gigaboss::worldOrder: the server's, a test's session; the
//   order of the hours when none), each with its world's law — its danger (announced, then striking) and its objective:
//     - la croissance (la Serre): brambles growing a little wider at each blow; three knots of brambles to break;
//     - le ralenti (le Glacier): frost circles that slow whoever is caught in them; three hourglasses broken together;
//     - la boucle (la Forge): what the players did comes back (blows where they stood `back` s before); its balance wheel on
//       its back, only breaking while it is caught between players on both sides;
//     - le retour arrière (les Ruines): the mark comes before the blow (a column rising from it); three columns held together;
//     - le figé (les Archives): pages frozen in the air over the players, falling when the second ends; seals lit in order;
//     - l'instabilité (le Cadran): the law changes at each cycle, among the five others (announced on its dial);
// * then « La dernière seconde »: it ERASES seconds (bands of the arena, announced, then erased) while the Horloger holds the
//   watch with his four arms; its shadow hands come out on the four mechanisms of the watch and eat them; the group breaks
//   the hands and stands on the mechanisms to mend them; a cycle without a mechanism erased opens its window.
// A cycle (`law.cycle` s) without its objective fulfilled ends with « Le temps se venge »: a blow on every player in play
// (announced `law.announce` s before). Everything is announced and readable, never random (its choices: the players in
// turn, the steps of the fight).
//
// Its health shared by every instance that fights it (« world_boss »): the server keeps the largest part each instance reports
// and pushes it back once for all (the phases follow its health: another group's blows can bring the next law here).
//
// Its clocks are steps of the simulation (whole numbers in its digest). What it shows (its marks, the Horloger in his
// workshop and over the arena) is display only.

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "game/raid/GigabossRoutine.h"

namespace cosmic::raid {

class InnommeRoutine final : public GigabossRoutine {
public:
    static constexpr int kUnits = 10000;
    enum Law : int { Serre = 0, Glacier, Forge, Ruines, Archives, Cadran, Final };
    static const char* lawName(int law);    // « la croissance »
    static const char* worldName(int law);  // « la Serre d'Avant »

    void begin(GameWorld& w, const GigabossRules& rules) override;
    void step(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b) override;
    void fell(GameWorld& w, Gigaboss& g) override;
    uint64_t hash() const override;
    void marks(const GameWorld& w, const Gigaboss& g, std::vector<BossMark>& out) const override;
    void lines(const GameWorld& w, const Gigaboss& g, std::vector<BossLine>& out) const override;
    void threats(const Gigaboss& g, std::vector<Vec2>& out) const override;
    void targets(std::vector<uint32_t>& out) const override;
    int sharedOwn() const override { return own_; }
    float sharedEvery() const override { return reportEvery_; }

    /// A blow of its law: announced over `area` for `warn` steps, then it strikes (shown a little longer).
    struct Blow {
        int law = 0;
        Rect area;
        int t = 0, warn = 1;
        bool struck = false;
        float pageY = 0.0f;  // le figé: where its page hangs (it falls down the column)
    };

    // ------------------------------------------------------------------ what its tactic and its tests read
    int law() const { return law_; }              // the law it holds now (Final: the last seconds)
    int cycleLaw() const { return cycleLaw_; }    // the law of this cycle (l'instabilité: one of the five others)
    int phaseLaw(int phase) const;                // the law of a phase (1..7)
    const std::vector<int>& order() const { return order_; }
    int cycleStep() const { return cycle_; }
    int cycleSteps() const { return cycleS_; }
    int punishIn() const { return std::max(0, cycleS_ - cycle_); }
    const std::vector<Blow>& blows() const { return blows_; }
    const std::vector<uint32_t>& adds() const { return adds_; }  // knots, hourglasses, balance wheel, shadow hands
    bool objectiveUp() const { return objUp_; }
    int windows() const { return windows_; }
    int punishments() const { return punished_; }
    // la boucle: its balance wheel and the pinch
    uint32_t wheel() const { return law_ == Forge && !adds_.empty() ? adds_.front() : 0u; }
    int sidesNeeded() const { return need_; }
    int west() const { return west_; }
    int east() const { return east_; }
    float pinchReach() const { return pinch_; }
    // le ralenti: the hourglasses must break within this many steps of the first
    int syncLeft() const { return syncLeft_; }
    // the plates: le retour arrière's columns, le figé's seals, the last seconds' mechanisms
    const std::vector<Rect>& columns() const { return columns_; }
    const std::vector<Rect>& seals() const { return seals_; }
    const std::vector<Rect>& mechanisms() const { return mechs_; }
    int columnsNeeded() const { return colNeed_; }
    float columnHold(int k) const;
    const std::vector<int>& sequence() const { return seq_; }  // seal indices, in order
    int sequenceDone() const { return seqDone_; }
    int stability(int k) const { return k >= 0 && k < 4 ? stab_[static_cast<size_t>(k)] : 0; }  // per mille
    uint32_t handOn(int k) const { return k >= 0 && k < 4 ? hands_[static_cast<size_t>(k)] : 0u; }
    Rect arena() const { return {left_, top_, right_ - left_, floor_ - top_}; }

    // ------------------------------------------------------------------ its shared health (ten-thousandths)
    int sharedOthers() const { return applied_; }

private:
    void applyShared(GameWorld& w, Gigaboss& g, Enemy& b);
    void enterLaw(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b, int law);
    void startCycle(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b);
    void clearObjective(GameWorld& w, Contributions& c);
    void spawnObjective(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b);
    bool stepObjective(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b);
    void stepHazard(GameWorld& w, Gigaboss& g, Enemy& b, bool quiet);
    void stepBlows(GameWorld& w, Enemy& b);
    void stepFinal(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b);
    void punish(GameWorld& w, Gigaboss& g, Enemy& b);
    uint32_t spawnAdd(GameWorld& w, Gigaboss& g, Enemy& b, const std::string& id, Vec2 at);
    void pinch(GameWorld& w, const Enemy& b);
    Vec2 wheelSpot(const Enemy& b) const;
    int heldBy(GameWorld& w, const Rect& r) const;  // the seats standing on a plate (bits)
    /// The `k` spots nearest to the group (its players' mean x; ties: the first listed), from left to right; those
    /// under the body of `b` (or within reach of its brush) only when the others are too few.
    std::vector<Vec2> nearest(GameWorld& w, const Enemy& b, const std::vector<Vec2>& spots, int k) const;

    // Its rules (metadata.raid.gigaboss).
    int cycleS_ = 3600, firstS_ = 720, announceS_ = 480;
    float punishDamage_ = 2.0f, reportEvery_ = 10.0f;
    float left_ = 0.0f, right_ = 3200.0f, floor_ = 992.0f, top_ = 96.0f;
    Vec2 horloger_{0.0f, 0.0f};
    // the laws' dangers: every, warn (steps), width, height, damage
    struct Hazard {
        int every = 400, warn = 170;
        float width = 96.0f, height = 120.0f, damage = 1.0f, grow = 0.0f, slow = 0.5f, back = 8.0f;
        int count = 1;
        std::string name;
    };
    std::array<Hazard, 7> hz_{};
    int knots_ = 3, hourglasses_ = 3, syncS_ = 300, seqLength_ = 3, holdS_ = 240, hands_n_ = 2, handEveryS_ = 1080;
    float drain_ = 9.0f, repair_ = 22.0f, pinch_ = 420.0f, pinchH_ = 320.0f;
    Vec2 spot_{-150.0f, -230.0f};
    std::string knotEnemy_ = "jardinier_noeud", glassEnemy_ = "colosse_givre_sablier", wheelEnemy_ = "forgeron_fourneau_balancier",
                handEnemy_ = "innomme_main";
    std::vector<Vec2> knotSpots_, glassSpots_, handSpots_;
    std::vector<Vec2> objSpots_;  // the spots of this cycle's knots or hourglasses (nearest: where the group stands)
    std::vector<Rect> columns_, seals_, mechs_;

    // Its state.
    std::vector<int> order_;  // the six laws in the order of the phases
    int phase_ = 0, law_ = -1, cycleLaw_ = -1, cadranIdx_ = 0;
    int cycle_ = 0, hazardClock_ = 0, hazardCount_ = 0, cycles_ = 0;
    bool objUp_ = false, warned_ = false, windowOpen_ = false;
    int windows_ = 0, punished_ = 0;
    std::vector<uint32_t> adds_;
    std::vector<Blow> blows_;
    // la boucle: where each player stood, a sample a second (the last 16)
    std::vector<std::array<Vec2, 8>> trail_;
    int need_ = 0, west_ = 0, east_ = 0;
    bool pinched_ = false;
    float wheelFacing_ = 1.0f;
    // le ralenti
    int syncLeft_ = 0, glassBroken_ = 0;
    // le retour arrière
    std::array<int, 3> colHold_{};
    int colNeed_ = 3, colTogether_ = 0;
    // le figé
    std::vector<int> seq_;
    int seqDone_ = 0, seqHold_ = 0;
    // the last seconds
    std::array<int, 4> stab_{1000, 1000, 1000, 1000};
    std::array<uint32_t, 4> hands_{};
    int handClock_ = 0, handTurn_ = 0;
    bool erased_ = false;
    int applied_ = 0, own_ = 0;  // the others' part taken here, this instance's part reported
};

}  // namespace cosmic::raid
