#pragma once

// Raid « L'Horloger »: LE BIBLIOTHÉCAIRE, gardien des Archives Figées (docs/HORLOGER.md « Les Archives Figées et leur
// gardien, le Bibliothécaire »). A librarian of six arms over his reading room (data/enemies/bibliothecaire.json: the ink of
// his quill, the pages of his book, his stamp, his paper-knife, the ray of his magnifying glass, the stars of his watch), for
// eight players; around the rules of raid::Gigaboss (health for the seats, phases, fall), its routine:
//
// * « Le temps figé »: the suspended second over his arena (its object, the rules' `second`) freezes time and lets it run
//   again in turn. While it is frozen, he and everything of his stand still: his head is bare (× `head.frozen`, × `head.running`
//   while time runs) and his short invulnerability still wears off;
// * « Pages-lames »: `pages.lead` s before each freeze his book throws a staircase of page-blades on each of his sides, each
//   reaching its place as time freezes: frozen shots are steps (Clockwork), up to his head;
// * his six arms each carry an attack and command a rule; each breaks once it took `arms.share` of his health (from its
//   phase on), its attack gone and its rule turned against him. Each thaw applies the rule of « Plateformes » (his pages fly
//   on, or back into him) and the rule announced at the freeze before (in turn among the arms of the phase): Vitesse (his
//   tempo), Mémoire (ink where the players stood), Gravité (his stamp, or a column lifting the players toward his head),
//   Ennemis (shards of star), Projectiles (a shard over each player, or the players' blows doubled).
//
// Its health shared by every instance that fights it (« world_boss »), as the Forgeron-fourneau's: the server keeps the
// largest part each instance reports and makes it fall once for all; the part reported is only ever what this instance
// really took (no rewind here: it never goes down), its health here never more than the world's.
//
// Its clocks are steps of the simulation (whole numbers in its digest). What it shows is display only.

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "game/raid/GigabossRoutine.h"

namespace cosmic {
class SuspendedSecondEntity;
struct Projectile;
}

namespace cosmic::raid {

class BibliothecaireRoutine final : public GigabossRoutine {
public:
    static constexpr int kUnits = 10000;
    static constexpr int kArms = 6;
    enum class Rule : uint8_t { Vitesse, Plateformes, Memoire, Gravite, Ennemis, Projectiles, None };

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

    struct Arm {
        std::string part, name;
        Rule rule = Rule::None;
        int from = 1;      // its phase
        int attack = -1;   // its attack (index in its definition), -1 none
        int watched = -1;  // its index in Enemy::watchParts
        bool on = false, broken = false;
        float base = 0.0f;  // what it took before its phase (not counted)
        uint32_t brokeAt = 0;
    };

    // ------------------------------------------------------------------ time
    bool frozen() const { return frozen_; }
    /// Steps before time freezes (0 while frozen), before it runs again (0 while it runs), and the steps of a freeze.
    int freezeIn() const { return frozen_ ? 0 : freezeIn_; }
    int thawIn() const { return frozen_ ? std::max(0, frozenS_ - frozenFor_) : 0; }
    int frozenSteps() const { return frozenS_; }
    int warnSteps() const { return warnS_; }
    int leadSteps() const { return leadS_; }
    /// The rule of the next thaw (announced `warn` s before the freeze), besides Plateformes.
    Rule nextRule() const { return next_; }
    static const char* ruleName(Rule r);
    // ------------------------------------------------------------------ his body
    const std::array<Arm, kArms>& arms() const { return arms_; }
    int armsBroken() const;
    bool broken(Rule r) const;
    /// A part of his (its name in data/enemies/hitparts) in the world (his facing), from his drawing's boxes.
    Rect partBox(const Enemy& b, const std::string& part) const;
    Rect headBox(const Enemy& b) const { return partBox(b, head_); }
    // ------------------------------------------------------------------ what threatens or helps
    /// Where the page-blades of the next freeze will hang (their tops), the ink and the stamp marks, the lift columns, the
    /// shards hanging over the players.
    const std::vector<Vec2>& stairs() const { return stairs_; }
    const std::vector<Rect>& inks() const { return inks_; }
    const std::vector<Rect>& stamps() const { return stamps_; }
    const std::vector<Rect>& lifts() const { return lifts_; }
    const std::vector<Vec2>& shards() const { return shards_; }
    int boostLeft() const { return boost_; }
    float pageRadius() const { return pageR_; }
    bool isPage(const Projectile& p) const;
    // ------------------------------------------------------------------ its shared health (ten-thousandths)
    int sharedOthers() const { return applied_; }
    int liveOwn(const Enemy& b) const;

private:
    SuspendedSecondEntity* second(GameWorld& w) const;
    void applyShared(GameWorld& w, Gigaboss& g, Enemy& b);
    void watch(Enemy& b);
    void stepArms(GameWorld& w, Gigaboss& g, Enemy& b);
    void stepTime(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b);
    void throwPages(GameWorld& w, Enemy& b);
    void onFreeze(GameWorld& w, Gigaboss& g, Enemy& b);
    void onThaw(GameWorld& w, Gigaboss& g, Enemy& b);
    void stepFrozen(GameWorld& w, Gigaboss& g, Enemy& b);
    void pickRule();
    void scaleParts(Enemy& b) const;
    void hurtSelf(GameWorld& w, Enemy& b, float share, Vec2 at);

    // Its rules (metadata.raid.gigaboss).
    std::string secondId_, pageName_ = "Pages-lames", head_ = "tête", minionEnemy_ = "eclat_stellaire";
    int warnS_ = 360, leadS_ = 144, pageSteps_ = 8;
    float pageFirst_ = 70.0f, pageRise_ = 56.0f, pageRun_ = 40.0f, pageNear_ = 96.0f, pageR_ = 12.0f, pageDamage_ = 1.0f;
    float headRunning_ = 0.25f, headFrozen_ = 3.0f, share_ = 0.08f;
    float tempoFast_ = 1.35f, tempoSlow_ = 0.6f;
    int tempoS_ = 480;
    float inkW_ = 110.0f, inkH_ = 96.0f, inkDamage_ = 1.0f, inkBack_ = 0.006f;
    int stampWarnS_ = 180;
    float stampW_ = 120.0f, stampH_ = 110.0f, stampDamage_ = 1.5f;
    float liftW_ = 84.0f, liftSpeed_ = 150.0f, liftNear_ = 150.0f;
    std::vector<int> minionCount_{2, 2, 3};
    int minionMax_ = 4;
    float shotDouble_ = 2.0f, shardOver_ = 150.0f, shardSpeed_ = 300.0f, shardR_ = 9.0f, shardDamage_ = 1.0f;
    float floor_ = 0.0f, left_ = 0.0f, right_ = 0.0f;
    float reportEvery_ = 10.0f;

    // Its state.
    int phase_ = 0;
    uint32_t ticks_ = 0;
    bool watched_ = false;
    int headIdx_ = -1;
    std::array<Arm, kArms> arms_{};
    bool frozen_ = false, wasFrozen_ = false, seen_ = false;
    int freezeIn_ = 0, frozenFor_ = 0, frozenS_ = 600;
    bool thrown_ = false, warned_ = false;
    Rule next_ = Rule::None;
    uint32_t rot_ = 0;
    std::vector<Vec2> stairs_, shards_;
    std::vector<Rect> inks_, stamps_, lifts_;
    std::vector<uint32_t> minions_;
    int tempoLeft_ = 0, boost_ = 0, shownThaw_ = 0;
    int freezes_ = 0;
    int applied_ = 0, own_ = 0;  // the others' part taken here, this instance's part reported
};

}  // namespace cosmic::raid
