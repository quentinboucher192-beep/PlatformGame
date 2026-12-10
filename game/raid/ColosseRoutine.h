#pragma once

// Raid « L'Horloger »: LE COLOSSE DE GIVRE, gardien du Glacier de Demain (docs/HORLOGER.md « Le Colosse de givre »). A giant
// of packed snow and glacier ice under the dome of the Échappement, its frozen hourglass strapped on its back
// (data/enemies/colosse_givre.json: its punch, its spikes of ice, its hail, its rush on its fists, its leap), for eight
// players; around the rules of raid::Gigaboss (health and pressure for the seats, phases, weak points, fall), its routine:
//
// * « Éclats suspendus » (every phase): shards of ice form round each player in play (`count` each: two from its phase 3),
//   hang in the air `hang` seconds, aimed at where their player stood, then fly ALL AT ONCE in straight lines: whoever they
//   meet is hurt (a wall stops them). Out of their line before they fly;
// * « Souffle de givre » (every phase): its breath follows a player `warn` s, holds still `lock` s, then freezes whoever is
//   at its end (a wall between: sheltered) in a block of ice: held, hurt every `every` s, until its allies break
//   the ice by striking it (a rescue) or `hold` s pass. Two players at once from its phase 3;
// * « Flocons géants » (from phase `flakes.from`): a giant snowflake over each player in play falls slowly (`fall` s) onto
//   the surface under them, then crushes it (`radius` px each side). Off its mark before it lands;
// * « Le sablier retourné » (from phase `hourglass.from`): it lifts its hourglass and turns it over; a ring of slowed time
//   spreads round it (announced `warn` s): whoever is inside when it turns is slowed (× `slow`) for `time` s;
// * « Les balanciers gelés » (phases [carapace) of its rules, its frost armour: nothing hurts it): its four frozen pendulums
//   (the rules' vents) started together bring the time back: its armour bursts, it kneels, its hourglass bare (its weak
//   point) for the rules' `exposed` seconds.
//
// Its clocks are whole steps of the simulation, in its digest. What it shows (shards and their lines, its breath, the ice,
// the flakes and their marks, the ring of slowed time) is display only.

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "game/raid/GigabossRoutine.h"

namespace cosmic::raid {

class ColosseRoutine final : public GigabossRoutine {
public:
    void begin(GameWorld& w, const GigabossRules& r) override;
    void step(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b) override;
    void fell(GameWorld& w, Gigaboss& g) override;
    uint64_t hash() const override;
    void marks(const GameWorld& w, const Gigaboss& g, std::vector<BossMark>& out) const override;
    void lines(const GameWorld& w, const Gigaboss& g, std::vector<BossLine>& out) const override;
    void threats(const Gigaboss& g, std::vector<Vec2>& out) const override;
    void targets(std::vector<uint32_t>& out) const override;
    bool spared(int seat) const override;

    struct Shard {
        Vec2 at;             // where it is (world): where it formed, then along its flight
        Vec2 dir;            // its flight's direction (unit), aimed when it formed
        int seat = -1;       // the player it formed round
        int t = 0;           // steps since its volley began (forming, hanging, then flying)
        float flown = 0.0f;  // px flown
        bool hit = false;    // it struck someone
        bool gone = false;
    };
    struct Breath {
        int seat = -1;       // the player it follows
        Vec2 at;             // its end: on its player while it follows, then fixed
        int t = 0;           // steps since it began
    };
    struct Frozen {
        int seat = -1;
        Vec2 at;             // its feet, held there
        uint32_t ice = 0;    // its block of ice (an enemy to break), 0 none
        int left = 0;        // steps before the ice lets them go
        int sting = 0;       // steps before it hurts them again
    };
    struct Flake {
        Vec2 at;             // where it lands (the surface under its player)
        int seat = -1;
        int t = 0;           // steps since it began to fall
    };

    const std::vector<Shard>& shards() const { return shards_; }
    const std::vector<Breath>& breaths() const { return breaths_; }
    const std::vector<Frozen>& frozen() const { return frozen_; }
    const std::vector<Flake>& flakes() const { return flakes_; }
    /// Steps before its shards fly (0: flying, or none).
    int shardsIn() const;
    bool shardsFlying() const { return !shards_.empty() && shards_.front().t >= formS_ + hangS_; }
    float shardSize() const { return shardSize_; }
    float shardSpeed() const { return shardSpeed_; }
    /// Steps before a breath freezes (0: now), whether it still follows its player.
    int breathIn(const Breath& b) const { return std::max(0, warnS_ + lockS_ - b.t); }
    bool breathLocked(const Breath& b) const { return b.t >= warnS_; }
    float breathRadius() const { return breathRadius_; }
    Vec2 mouth(const Enemy& b) const;
    /// Steps before a flake lands; its height over its mark now.
    int flakeIn(const Flake& f) const { return std::max(0, fallS_ - f.t); }
    float flakeHeight(const Flake& f) const;
    float flakeRadius() const { return flakeRadius_; }
    /// The ring of slowed time: announced (steps before it turns, its centre and radius), -1 none.
    int hourglassIn() const { return turning_ ? std::max(0, hgWarnS_ - hgT_) : -1; }
    Vec2 ringAt() const { return ringAt_; }
    float ringRadius() const { return ringR_; }
    /// The seats it slowed, steps left (display, and the tactic).
    int slowLeft(int seat) const { return seat >= 0 && seat < 8 ? slowed_[seat] : 0; }
    bool frozenSeat(int seat) const;
    bool kneeling() const { return kneeling_; }
    /// The players its last volley of shards and its last flakes struck (bits by seat).
    uint8_t shardHits() const { return shardHits_; }
    uint8_t flakeHits() const { return flakeHits_; }
    /// Its health shared by every instance that fights it (a guardian of the Horloger, docs/HORLOGER.md), as the Jardinier's.
    int sharedOwn() const override { return own_; }
    float sharedEvery() const override { return reportEvery_; }
    int sharedOthers() const { return applied_; }
    static constexpr int kUnits = 10000;

private:
    void applyShared(GameWorld& w, Gigaboss& g, Enemy& b);
    void updateOwn(const Enemy& b);
    void stepShards(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b, int phase, bool quiet);
    void stepBreath(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b, int phase, bool quiet);
    void stepFrozen(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b);
    void stepFlakes(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b, int phase, bool quiet);
    void stepHourglass(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b, int phase, bool quiet);
    void freeze(GameWorld& w, Gigaboss& g, Enemy& b, int seat, Vec2 feet);
    void thaw(GameWorld& w, Frozen& f);
    void watch(Contributions& c) const;

    // Its rules (metadata.raid.gigaboss).
    float left_ = 0.0f, right_ = 6400.0f, floor_ = 0.0f;
    std::vector<float> shardPeriods_, shardHang_, shardCount_;
    float shardForm_ = 0.6f, shardSpeed_ = 760.0f, shardDistance_ = 300.0f, shardSize_ = 34.0f, shardDamage_ = 1.0f, shardFirst_ = 4.0f;
    std::string shardName_ = "Éclats suspendus";
    std::vector<float> breathPeriods_, breathCount_;
    float breathWarn_ = 1.6f, breathLock_ = 0.45f, breathRadius_ = 64.0f, breathHold_ = 7.0f, breathEvery_ = 2.5f, breathDamage_ = 1.0f,
          breathFirst_ = 9.0f;
    std::string iceEnemy_ = "colosse_givre_glace", breathName_ = "Souffle de givre";
    int flakeFrom_ = 2;
    std::vector<float> flakePeriods_;
    float flakeFall_ = 3.0f, flakeHeightPx_ = 520.0f, flakeRadius_ = 72.0f, flakeDamage_ = 2.0f, flakeFirst_ = 5.0f;
    std::string flakeName_ = "Flocon géant";
    int hgFrom_ = 3;
    float hgPeriod_ = 20.0f, hgWarn_ = 2.5f, hgRadius_ = 560.0f, hgSlow_ = 0.5f, hgTime_ = 6.0f, hgFirst_ = 6.0f;
    std::string hgName_ = "Sablier retourné";
    float jetH_ = 128.0f;  // the gust of a frozen pendulum (the rules' jet), for its drawing
    int formS_ = 0, hangS_ = 0, warnS_ = 0, lockS_ = 0, fallS_ = 0, hgWarnS_ = 0;

    // Its state.
    int phase_ = 0;
    std::vector<Shard> shards_;
    int shardClock_ = 0, shardVolley_ = 0;
    std::vector<Breath> breaths_;
    int breathClock_ = 0, breathVolley_ = 0;
    std::vector<Frozen> frozen_;
    std::vector<Flake> flakes_;
    int flakeClock_ = 0, flakeVolley_ = 0;
    bool turning_ = false;
    int hgClock_ = 0, hgT_ = 0, hgTurns_ = 0;
    Vec2 ringAt_;
    float ringR_ = 0.0f;
    int slowed_[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    bool flakesSaid_ = false, hgSaid_ = false, guardSaid_ = false, kneeling_ = false;
    uint8_t shardHits_ = 0, flakeHits_ = 0;
    Vec2 kneelAt_;
    int applied_ = 0, own_ = 0;  // the shared health: the others' part taken here, this instance's own
    float reportEvery_ = 10.0f;
};

}  // namespace cosmic::raid
