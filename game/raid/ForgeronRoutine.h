#pragma once

// Raid « L'Horloger »: LE FORGERON-FOURNEAU, gardien de la Forge en Boucle (docs/HORLOGER.md « Le Forgeron-fourneau »). A
// smith that is its own furnace under the dome of the Échappement (data/enemies/forgeron_fourneau.json: its hammer blows —
// a slam whose shock waves run along the floor —, its sweep, the sparks of its chimney, its rain of slag, its rush), for
// eight players; around the rules of raid::Gigaboss (health for the seats, phases, fall), its routine:
//
// * « Rembobinage » (every phase): its fight runs in loops of `loop.period` s. At `loop.back` s before the end of a loop it
//   keeps the hour (its health then); `loop.warn` s before the end its balance wheel comes out on its back (an enemy, the
//   rules' `loop.enemy`); at the end, unless the wheel was broken, it rewinds its health to the hour it kept. The wheel only
//   breaks while the smith is caught between players on both of its sides (`loop.sides` a side by phase, within
//   `loop.pinch` px: fewer in play, one a side, none alone): « frappé de plusieurs côtés à la fois »;
// * « Échos de la boucle » (from phase `echoes.from`): each hammer blow of the loop before comes back at the same moment of
//   the loop, where it fell: announced `echoes.warn` s (a ghost hammer), then it strikes its spot and, from phase
//   `echoes.waves`, sends its shock waves again.
//
// Its health shared by every instance that fights it (« world_boss »): the server keeps the largest part each instance
// reports and makes it fall once for all. A rewind never gives back what the other instances took (it rewinds this
// instance's own part only, to the hour it kept), and the part reported is only what no rewind can take back any more: the
// part at the hour kept (or all of it once a rewind is cancelled, or at its fall). The reports stay true (never more than
// was really taken, never less than what was reported before: the server's MAX holds), and its health here is never more
// than the world's: everything reported, plus what the other instances took.
//
// Its clocks are steps of the simulation (whole numbers in its digest). What it shows (the echoes, its dial, the sides of
// the pinch) is display only.

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "game/raid/GigabossRoutine.h"

namespace cosmic::raid {

class ForgeronRoutine final : public GigabossRoutine {
public:
    static constexpr int kUnits = 10000;

    void begin(GameWorld& w, const GigabossRules& r) override;
    void step(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b) override;
    void fell(GameWorld& w, Gigaboss& g) override;
    uint64_t hash() const override;
    void marks(const GameWorld& w, const Gigaboss& g, std::vector<BossMark>& out) const override;
    void lines(const GameWorld& w, const Gigaboss& g, std::vector<BossLine>& out) const override;
    void threats(const Gigaboss& g, std::vector<Vec2>& out) const override;
    void targets(std::vector<uint32_t>& out) const override;
    int sharedOwn() const override { return own_; }
    float sharedEvery() const override { return reportEvery_; }

    /// A hammer blow of a loop: the step of its loop it fell at, where (its feet), its facing.
    struct Blow {
        int at = 0;
        float x = 0.0f, y = 0.0f, facing = 1.0f;
    };
    /// The echo of a blow of the loop before: announced for `warn` steps, then it strikes (shown a little longer).
    struct Echo {
        int t = 0;  // steps since it was announced
        float x = 0.0f, y = 0.0f, facing = 1.0f;
        bool struck = false;
    };

    // ------------------------------------------------------------------ the loop
    int loopStep() const { return loopPos_; }
    int loopSteps() const { return periodS_; }
    /// Steps before the end of the loop (its rewind, unless its balance wheel is broken).
    int rewindIn() const { return std::max(0, periodS_ - loopPos_); }
    /// Its balance wheel out on its back now (0: none).
    uint32_t balancier() const { return balancier_; }
    bool wheelBroken() const { return brokenNow_; }
    /// Players needed on each side now, those there (west, east), and whether it is caught between them.
    int sidesNeeded() const { return need_; }
    int west() const { return west_; }
    int east() const { return east_; }
    bool pinched() const { return pinched_; }
    float pinchReach() const { return pinch_; }
    float pinchHeight() const { return pinchH_; }
    /// Where its balance wheel hangs on its back.
    Vec2 wheelSpot(const Enemy& b) const;
    int rewinds() const { return rewinds_; }
    int breaks() const { return breaks_; }
    int lastGain() const { return lastGain_; }  // the ten-thousandths of its health its last rewind took back

    // ------------------------------------------------------------------ the echoes
    const std::vector<Blow>& blows() const { return blows_; }
    const std::vector<Blow>& lastLoop() const { return last_; }
    const std::vector<Echo>& echoes() const { return echoes_; }
    int echoWarn() const { return echoWarnS_; }
    Rect echoArea(const Echo& e) const { return {e.x - echoW_ * 0.5f, e.y - echoH_, echoW_, echoH_}; }
    bool echoesOn() const { return phase_ >= echoFrom_; }

    // ------------------------------------------------------------------ its shared health (ten-thousandths)
    int sharedOthers() const { return applied_; }
    /// This instance's part of its health now (some of it a rewind may still take back).
    int liveOwn(const Enemy& b) const;
    /// The part kept at the hour (what its next rewind comes back to).
    int kept() const { return kept_; }

private:
    void applyShared(GameWorld& w, Gigaboss& g, Enemy& b);
    void pinch(GameWorld& w, const Enemy& b);
    void stepBlows(const Enemy& b);
    void stepEchoes(GameWorld& w, Gigaboss& g, Enemy& b);
    void stepLoop(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b);
    void dropWheel(GameWorld& w, Contributions& c);
    void strikeEcho(GameWorld& w, Enemy& b, const Echo& e);

    // Its rules (metadata.raid.gigaboss).
    int periodS_ = 2400, backS_ = 1200, warnS_ = 840, firstS_ = 2400;
    std::string wheelEnemy_ = "forgeron_fourneau_balancier", loopName_ = "Rembobinage";
    Vec2 spot_{-200.0f, -200.0f};
    float pinch_ = 420.0f, pinchH_ = 320.0f, stagger_ = 3.0f;
    std::vector<int> sides_{1, 1, 2};
    int echoFrom_ = 2, echoWaves_ = 3, echoWarnS_ = 144;
    float echoW_ = 220.0f, echoH_ = 150.0f, echoDamage_ = 1.0f, waveSpeed_ = 360.0f, waveRange_ = 1100.0f, waveDamage_ = 1.0f;
    std::string echoName_ = "Écho d'un coup", hammer_ = "marteau";
    float reportEvery_ = 10.0f;

    // Its state.
    int phase_ = 0;
    uint32_t ticks_ = 0;
    int loopPos_ = 0, loops_ = 0;
    bool keptNow_ = false;      // the hour kept in this loop
    uint32_t balancier_ = 0;
    float wheelFacing_ = 1.0f;  // its facing while its wheel is out (it does not turn round)
    bool brokenNow_ = false;    // its balance wheel broken in this loop
    int need_ = 0, west_ = 0, east_ = 0;
    bool pinched_ = false;
    int rewinds_ = 0, breaks_ = 0, lastGain_ = 0, shownRewind_ = 0;
    bool hammering_ = false;
    std::vector<Blow> blows_, last_;
    size_t nextEcho_ = 0;
    std::vector<Echo> echoes_;
    int applied_ = 0, own_ = 0, kept_ = 0;  // the others' part taken here, this instance's part reported, the part at the hour kept
};

}  // namespace cosmic::raid
