#pragma once

// Raid « L'Horloger »: LE PÈLERIN, gardien des Ruines d'Aethra (docs/HORLOGER.md « Les Ruines d'Aethra et leur gardien, le
// Pèlerin »). A tall pilgrim who walks time backward under the dome of the Échappement (data/enemies/pelerin.json: its
// staff, its blows played backward — the mark of the impact first, then the blow —, its slide), for eight players; around
// the rules of raid::Gigaboss (health and pressure for the seats, phases, fall), its routine:
//
// * « Aiguilles du retour » (every phase): the hands of its halo, announced `warn` s by their dotted lines and the ring at
//   their end, fly out from its halo along their lines (to `range` px or a wall), hang `hang` s at their end (each one an
//   enemy), then come back to the very place they were thrown from, along the same line. A flying hand hurts whoever it
//   meets. From phase 2 a second ring comes « à rebours »: its hands appear at their end first (between the others), hang,
//   then fly in to it. Phase 3: a wheel of 24;
// * « Le renvoi »: a hanging hand struck down is sent back to it (it flies to it, harmless, and takes `share` of its
//   health). `need` of one volley sent back (fewer when fewer play) and it is « désaccordé »: the rules' exposure (its
//   damage taken × exposedMult, slowed), the rest of its volley falls, and its next annulation breaks;
// * « Colonnes du retour » (every phase): under `count` players a spot announced `warn` s, then a column of the ruins rises
//   there (a blow), its top a platform for `stay` s; then it falls, its stones lying there;
// * « L'annulation » (from phase `annul.from`): every `periods` s, announced `warn` s by its dial running backward; `back`
//   s before it strikes, each player's place is pinned (shown); when it strikes, every player in play goes back to their
//   pin (unless something solid stands there now), and its fallen columns stand again. Never health: what anyone took
//   stays taken (the shared health and its reports never go back);
// * « Pierres en orbite » (from phase 2): stones of the ruins circling it, their way turned over every `flip` s.
//
// Its clocks are whole steps of the simulation, in its digest. What it shows (lines, rings, pins, its dial) is display only.

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "game/raid/GigabossRoutine.h"

namespace cosmic::raid {

class PelerinRoutine final : public GigabossRoutine {
public:
    void begin(GameWorld& w, const GigabossRules& r) override;
    void step(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b) override;
    void fell(GameWorld& w, Gigaboss& g) override;
    uint64_t hash() const override;
    void marks(const GameWorld& w, const Gigaboss& g, std::vector<BossMark>& out) const override;
    void lines(const GameWorld& w, const Gigaboss& g, std::vector<BossLine>& out) const override;
    void threats(const Gigaboss& g, std::vector<Vec2>& out) const override;
    void targets(std::vector<uint32_t>& out) const override;

    enum class Leg : uint8_t {
        Warn,  // announced: its line and the ring at its end
        Out,   // flying out from where it was thrown
        Hang,  // hanging at its end (an enemy: struck down, it is sent back)
        Back,  // coming back to where it was thrown (or, à rebours, flying in to it)
        Sent,  // sent back: flying to the Pilgrim, harmless
        Gone,
    };
    struct Needle {
        Vec2 from;            // where it was thrown (its halo then): where it comes back to
        Vec2 to;              // its end (its range, or a wall)
        Vec2 at;              // where it is now
        Leg leg = Leg::Warn;
        int t = 0;            // steps in this leg
        bool inward = false;  // à rebours: it appears at its end, then flies in
        uint8_t hit = 0;      // the seats it struck on this leg (bits)
        uint32_t enemy = 0;   // while it hangs
    };
    struct Column {
        Vec2 at;              // its foot (the surface under its player)
        int t = 0;            // steps since it was announced
        bool risen = false;
        bool fallen = false;  // fallen: its stones lie there, it stands again at the next annulation
        bool again = false;   // stood again by an annulation (no blow)
        uint32_t collider = 0;
        int seat = -1;
    };
    struct Pin {
        bool on = false;
        Vec2 feet;
    };

    const std::vector<Needle>& needles() const { return needles_; }
    const std::vector<Column>& columns() const { return columns_; }
    /// Steps before a needle leaves its place now (its flight out, or its way back): 0 flying, -1 nothing coming.
    int needleIn(const Needle& n) const;
    float needleSize() const { return size_; }
    float needleSpeed() const { return speed_; }
    /// Its volley's hands sent back, how many it takes now (0: no volley).
    int sentBack() const { return sent_; }
    int need() const { return need_; }
    /// Since the fight began: its volleys, its hands sent back.
    int volleys() const { return volleys_; }
    int totalSent() const { return totalSent_; }
    /// Steps before a column rises (0: risen), its width and height.
    int columnIn(const Column& c) const { return c.risen || c.fallen ? 0 : std::max(0, colWarnS_ - c.t); }
    float columnWidth() const { return colW_; }
    float columnHeight() const { return colH_; }
    /// The annulation: steps before it strikes (-1: none announced), the places pinned, whether its next one will break.
    int annulIn() const { return annulWarnT_ >= 0 ? std::max(0, annulWarnS_ - annulWarnT_) : -1; }
    const Pin& pin(int seat) const { return pins_[static_cast<size_t>(std::clamp(seat, 0, 7))]; }
    bool annulBroken() const { return broken_; }
    int annulments() const { return annuls_; }
    int fizzles() const { return fizzles_; }
    int detuned() const { return detunes_; }
    /// Its stones in orbit (world, their centres) and their size; steps before their way turns over.
    std::vector<Vec2> stones(const Enemy& b) const;
    float stoneSize() const { return stoneSize_; }
    int flipIn() const { return std::max(0, flipS_ - flipT_); }
    /// Where its hands are thrown from (its halo).
    Vec2 halo(const Enemy& b) const;
    int sharedOwn() const override { return own_; }
    float sharedEvery() const override { return reportEvery_; }
    int sharedOthers() const { return applied_; }
    static constexpr int kUnits = 10000;

private:
    void applyShared(GameWorld& w, Gigaboss& g, Enemy& b);
    void updateOwn(const Enemy& b);
    void stepNeedles(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b, int phase, bool quiet);
    void volley(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b, int phase);
    void hang(GameWorld& w, Gigaboss& g, Enemy& b, Needle& n);
    void drop(GameWorld& w, Contributions& c, bool all);
    void watch(Contributions& c) const;
    void stepColumns(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b, int phase, bool quiet);
    void raise(GameWorld& w, Column& col);
    void lower(GameWorld& w, Column& col);
    void stepAnnul(GameWorld& w, Gigaboss& g, Enemy& b, int phase, bool quiet);
    void stepOrbit(GameWorld& w, Contributions& c, Enemy& b, int phase);

    // Its rules (metadata.raid.gigaboss).
    float left_ = 0.0f, right_ = 6400.0f, floor_ = 0.0f;
    std::vector<float> periods_, out_, inward_, hangs_;
    float warn_ = 1.4f, speed_ = 560.0f, range_ = 720.0f, size_ = 26.0f, damage_ = 1.0f, first_ = 5.0f;
    std::string needleName_ = "Aiguille du retour", needleEnemy_ = "pelerin_aiguille";
    std::vector<float> need8_;
    float share_ = 0.004f, stagger_ = 2.5f;
    std::vector<float> colPeriods_, colCount_;
    float colWarn_ = 1.6f, colH_ = 112.0f, colW_ = 64.0f, colStay_ = 8.0f, colDamage_ = 1.0f, colFirst_ = 8.0f;
    std::string colName_ = "Colonne du retour";
    int annulFrom_ = 2;
    std::vector<float> annulPeriods_;
    float annulWarn_ = 4.0f, annulBack_ = 3.0f, annulFirst_ = 9.0f;
    std::string annulName_ = "L'annulation";
    std::vector<float> orbitCount_, orbitSpeed_;
    float orbitRadius_ = 230.0f, flip_ = 8.0f, stoneSize_ = 40.0f, stoneDamage_ = 1.0f;
    std::string orbitName_ = "Pierre en orbite";
    int warnS_ = 1, colWarnS_ = 1, colStayS_ = 1, annulWarnS_ = 1, annulBackS_ = 1, flipS_ = 1;

    // Its state.
    int phase_ = 0;
    std::vector<Needle> needles_;
    int needleClock_ = 0, volleys_ = 0, hangS_ = 1, sent_ = 0, need_ = 0, totalSent_ = 0;
    bool volleyOn_ = false;
    std::vector<Column> columns_;
    int colClock_ = 0, colVolleys_ = 0;
    std::array<Pin, 8> pins_{};
    int annulClock_ = 0, annulWarnT_ = -1, annuls_ = 0, fizzles_ = 0, detunes_ = 0;
    bool annulSaid_ = false, orbitSaid_ = false, broken_ = false;
    float orbitAngle_ = 0.0f;
    int orbitDir_ = 1, flipT_ = 0;
    int applied_ = 0, own_ = 0;  // the shared health: the others' part taken here, this instance's own
    float reportEvery_ = 10.0f;
};

}  // namespace cosmic::raid
