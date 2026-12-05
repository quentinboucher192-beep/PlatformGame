#pragma once

// Raid « L'Horloger »: LE JARDINIER, gardien de la Serre d'Avant (docs/HORLOGER.md « Le Jardinier »). A gardener of
// brass and green under the dome of the Échappement (data/enemies/jardinier.json: its tracing root, its volley of
// thorns, its spring's leap, its rain of pollen, its arbour of thorns, its rush), for eight players; around the rules
// of raid::Gigaboss (health and pressure for the seats, phases, weak points, fall), its routine:
//
// * « Coup de cisailles » (every phase): its shears open toward a player — a wedge from their hinge, `reach` long,
//   announced `warn` s — then snap shut in `snap` s: their blades sweep from its edges to its middle, cutting whoever
//   is inside, within reach, with no wall nor vine between the hinge and them (a vine in the wedge is cut). Two cuts
//   from its phase `double`, toward two players;
// * « Semis » (every phase): a seed under each player in play; in `grow` seconds of the greenhouse it bursts into a
//   vine `height` high: whoever still stands on it is seized at its foot (held, hurt every `every` s) until another
//   breaks its knot (a rescue) or `hold` s pass. The vine stands `life` s: its top a platform (a one-way collider of
//   the world), its stalk a shelter from the shears;
// * « Les ronces » (from phase `brambles.from`): brambles advance from both walls along the floor and the lowest
//   storeys (`height`), up to `max` px each side, while its bark holds; they wither back to the walls while its
//   spring is jammed. Whoever is in them is hurt;
// * « Les remontoirs » (phases [carapace) of its rules, its bark: nothing hurts it): its four winding keys (the
//   rules' vents) held together jam its spring: it slumps on the floor, its balance wheel and two springs (weak
//   points) bare for the rules' `exposed` seconds;
// * « L'heure folle » (from phase `tempo.from`): the greenhouse's time runs faster — its blows, its shots, the lasting
//   effects of its attacks, its moving platforms (GameWorld::setArenaTempo), its vines, its brambles, its shears —
//   at `base`, in surges at `surge` announced `warn` s before by a ticking that runs wild; the players keep their own
//   time (their time slow power still slows the rest). Back to normal while its spring is jammed.
//
// Its own clocks run on the arena's time: milli-steps (kMilli a step at the normal tempo), whole numbers in its
// digest. What it shows (wedges, seeds, vines, brambles, its dial) is display only.

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "game/raid/GigabossRoutine.h"

namespace cosmic::raid {

class JardinierRoutine final : public GigabossRoutine {
public:
    /// The arena's time a step at the normal tempo.
    static constexpr int kMilli = 1000;

    void begin(GameWorld& w, const GigabossRules& r) override;
    void step(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b) override;
    void fell(GameWorld& w, Gigaboss& g) override;
    uint64_t hash() const override;
    void marks(const GameWorld& w, const Gigaboss& g, std::vector<BossMark>& out) const override;
    void lines(const GameWorld& w, const Gigaboss& g, std::vector<BossLine>& out) const override;
    void threats(const Gigaboss& g, std::vector<Vec2>& out) const override;
    void targets(std::vector<uint32_t>& out) const override;
    bool spared(int seat) const override;

    struct Cut {
        Vec2 pivot;          // its hinge (world), fixed when it opens
        float aim = 0.0f;    // the middle of its wedge (radians)
        float half = 0.3f;   // half its opening (radians)
        int seat = -1;       // the player it opened toward
        int t = 0;           // arena milli-steps since it opened (negative: a second cut waiting its turn)
        uint8_t hit = 0;     // the players it cut
    };
    struct Vine {
        Vec2 at;             // its seed: the middle (x) of the mark, the surface it fell on (y)
        int seat = -1;       // the player it was sown under
        int t = 0;           // arena milli-steps since it was sown
        bool grown = false;
        int age = 0;         // arena milli-steps since it grew
        uint32_t collider = 0;  // its top (a one-way platform of the world), 0 none
        int held = -1;       // the player seized at its foot (-1 none)
        int holdLeft = 0;    // arena milli-steps before it lets them go
        int sting = 0;       // arena milli-steps before it hurts them again
        uint32_t knot = 0;   // its knot (an enemy to break), 0 none
        bool gone = false;   // withered (cut, or its time over): removed at the end of the step
    };

    const std::vector<Cut>& cuts() const { return cuts_; }
    const std::vector<Vine>& vines() const { return vines_; }
    bool opening(const Cut& k) const { return k.t >= 0 && k.t < warnM_; }
    bool snapping(const Cut& k) const { return k.t >= warnM_ && k.t < warnM_ + snapM_; }
    /// 0..1: its announce (opening), then how far its blades closed (snapping).
    float cutProgress(const Cut& k) const;
    /// Its blades' angle from its middle now (half while it is announced, 0 once closed).
    float bladeOffset(const Cut& k) const;
    /// Steps (at the tempo now) before its blades start closing; 0 while they close.
    int cutIn(const Cut& k) const;
    float reach() const { return reach_; }
    /// Steps (at the tempo now) before a seed bursts into its vine (0 once grown).
    int growIn(const Vine& v) const;
    float seedReach() const { return seedReach_; }
    float vineHeight() const { return vineH_; }
    float vineWidth() const { return vineW_; }
    /// A vine's stalk (world): what shelters from the shears; its top is the platform.
    Rect stalk(const Vine& v) const;
    bool seized(int seat) const;
    /// The brambles of side 0 (west) or 1 (east): px from their wall, their rectangle (world, empty: none).
    float bramble(int side) const { return static_cast<float>(bramble_[side & 1]) / 1024.0f; }
    Rect brambleRect(int side) const;
    float brambleHeight() const { return brambleH_; }
    /// The tempo of the greenhouse now (1: normal), surging, announced (its ticking running wild).
    float tempo() const { return static_cast<float>(tempoMilli_) / static_cast<float>(kMilli); }
    bool surging() const { return surging_; }
    bool tempoWarning() const { return tempoWarn_; }
    float surgeTempo() const { return surge_; }
    bool slumped() const { return slumped_; }
    /// Its health shared by every instance that fights it (a guardian of the Horloger, docs/HORLOGER.md): what the other
    /// instances took (RAID_STATE, taken here at the same step on every computer) and this instance's own part, in
    /// ten-thousandths of its health; it falls once for all.
    int sharedOwn() const override { return own_; }
    float sharedEvery() const override { return reportEvery_; }
    int sharedOthers() const { return applied_; }
    static constexpr int kUnits = 10000;

private:
    void applyShared(GameWorld& w, Gigaboss& g, Enemy& b);
    void updateOwn(const Enemy& b);
    void stepTempo(GameWorld& w, Gigaboss& g, Enemy& b, int phase, bool bare);
    void stepCuts(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b, int phase);
    void stepVines(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b, int phase);
    void stepBrambles(GameWorld& w, Gigaboss& g, Enemy& b, int phase, bool bare);
    void sow(GameWorld& w, Gigaboss& g, Enemy& b);
    void wither(GameWorld& w, Vine& v, bool burst);
    void release(GameWorld& w, Vine& v);
    void watch(Contributions& c) const;
    int milli(float seconds) const;  // seconds of the arena -> its milli-steps

    // Its rules (metadata.raid.gigaboss).
    std::vector<float> cutPeriods_, cutOpen_;
    float warn_ = 1.5f, snap_ = 0.3f, reach_ = 1500.0f, cutDamage_ = 2.0f;
    int cutDouble_ = 3;
    Vec2 pivot_{100.0f, -330.0f};
    std::string cutName_ = "Coup de cisailles";
    std::vector<float> seedPeriods_;
    float grow_ = 2.0f, seedReach_ = 30.0f, vineH_ = 96.0f, vineW_ = 48.0f, life_ = 10.0f, hold_ = 6.0f, every_ = 2.5f, seedDamage_ = 1.0f;
    float seedFirst_ = 7.0f;
    std::string knotEnemy_ = "jardinier_noeud", vineName_ = "Liane";
    int brambleFrom_ = 2;
    std::vector<float> brambleSpeed_;
    float brambleMax_ = 680.0f, brambleH_ = 216.0f, retreat_ = 160.0f, brambleDamage_ = 1.0f, left_ = 0.0f, right_ = 3200.0f, floor_ = 0.0f;
    std::string brambleName_ = "Ronces";
    int tempoFrom_ = 3;
    float base_ = 1.25f, surge_ = 1.6f, tempoPeriod_ = 22.0f, tempoWarnS_ = 3.0f, tempoTime_ = 8.0f, tempoFirst_ = 6.0f;
    int warnM_ = 0, snapM_ = 0;

    // Its state.
    int phase_ = 0;
    uint32_t ticks_ = 0;
    std::vector<Cut> cuts_;
    int cutClock_ = 0, cutVolley_ = 0;
    std::vector<Vine> vines_;
    int seedClock_ = 0, seedVolley_ = 0;
    int bramble_[2] = {0, 0};  // 1/1024 px from each wall
    int tempoMilli_ = kMilli, tempoClock_ = 0, tickClock_ = 0;
    uint32_t tocks_ = 0;  // its ticks heard (tick, tock…)
    bool surging_ = false, tempoWarn_ = false, tempoSaid_ = false, bramblesSaid_ = false, guardSaid_ = false, slumped_ = false;
    Vec2 slumpAt_;
    int applied_ = 0, own_ = 0;  // the shared health: the others' part taken here, this instance's own
    float reportEvery_ = 10.0f;
};

}  // namespace cosmic::raid
