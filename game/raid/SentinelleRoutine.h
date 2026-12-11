#pragma once

// Raid « L'Horloger »: LA SENTINELLE, gardienne du Cadran Central (docs/HORLOGER.md « Le Cadran Central et sa gardienne, la
// Sentinelle »). A knight of porcelain and gold whose face is a clock (data/enemies/sentinelle_cadran.json: the thrust of her
// lance, the sweeps of her giant hands — forward, backward —), for eight players; around the rules of raid::Gigaboss (health
// for the seats, phases, fall), her routine:
//
// * « Les heures » (every phase): every `hours.period` s (by phase) the hour turns, announced `hours.warn` s before by its
//   numeral over her head. Each hour plays the law of a world (`concepts`), the six of the raid together:
//     I, VII    « Les ronces » (the Serre: growth): a column of brambles under each player, where they stand at the announce;
//     II, VIII  « Le gel » (the Glacier: slowness): frost on the densest pack of players (struck and slowed);
//     III, IX   « La même heure » (the Forge: the loop): the hour before comes back, at the same places;
//     IV, X     « À rebours » (the Ruines: backward): her hands sweep backward (her attack `concepts.rebours.attack`);
//     V, XI     « La mémoire » (the Archives): she strikes where each player stood `concepts.memoire.back` s before;
//     VI        « L'instabilité » (the Cadran): the arena's tempo changes for an hour (faster, then slower, in turn);
// * « Elle vous observe » (from phase `observe.from`): during each hour she counts what the players do (still, near her, high
//   up, in a pack); the next hour is the one that counters what most did (its numeral announced as always, and what she saw);
// * « Midi » (every `noon.every` hours, by phase): both hands join on XII; `noon.safe` cells of the dial (one in each group
//   of cells) are shown `noon.warn` s, then whoever is outside them is struck. Every safe cell held by a player on the floor
//   (fewer players: as many cells as players) puts her back on time: stunned `noon.stun` s, bare `exposed` s (× exposedMult).
//
// Her health shared by every instance that fights her (« world_boss »), as the Forgeron-fourneau's: what the other instances
// took (validated by the server) is taken here too, and the part reported is what this instance took.
//
// Her clocks are steps of the simulation (whole numbers in its digest); her choices read only the world (the players'
// places) and her own counters: the same inputs, the same hours. What she shows (the dial, the numerals, the cells, the
// hands) is display only.

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "game/raid/GigabossRoutine.h"

namespace cosmic::raid {

class SentinelleRoutine final : public GigabossRoutine {
public:
    static constexpr int kUnits = 10000;

    /// The law of an hour (its numeral: I and VII Ronces, II and VIII Gel… XII Midi).
    enum class Law : uint8_t { Ronces = 0, Gel, Boucle, Rebours, Memoire, Instabilite, Midi, None };
    static Law lawOf(int hour);
    /// « Les ronces », « Le gel »… (French, its rules' names).
    const std::string& lawName(Law l) const;
    /// What a player does against it (French, short).
    static const char* advice(Law l);
    /// « I » … « XII ».
    static const char* numeral(int hour);

    void begin(GameWorld& w, const GigabossRules& r) override;
    void step(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b) override;
    void fell(GameWorld& w, Gigaboss& g) override;
    uint64_t hash() const override;
    void marks(const GameWorld& w, const Gigaboss& g, std::vector<BossMark>& out) const override;
    void lines(const GameWorld& w, const Gigaboss& g, std::vector<BossLine>& out) const override;
    void threats(const Gigaboss& g, std::vector<Vec2>& out) const override;
    int sharedOwn() const override { return own_; }
    float sharedEvery() const override { return reportEvery_; }

    /// An area of the hour announced (its law's blow strikes it): where, its law, frost (slows).
    struct Mark {
        Rect area;
        Law law = Law::Ronces;
        int seat = -1;  // the player it was laid under (the brambles, the memory): out of it at the strike, dodged
    };

    // ------------------------------------------------------------------ its hours
    int hour() const { return hour_; }             // the hour struck last (0: none yet)
    int nextHour() const { return next_; }         // the hour announced (0: none now)
    Law nextLaw() const { return next_ ? nextLaw_ : Law::None; }
    /// Steps before the hour announced strikes (0: none announced).
    int strikeIn() const { return next_ ? left_ : 0; }
    int announceSteps() const { return warnNow_; }
    /// Steps before the next announce (when none is announced).
    int announceIn() const { return next_ ? 0 : std::max(0, announceAt_ - clock_); }
    int hourSteps() const { return periodNow_; }
    int clock() const { return clock_; }
    const std::vector<Mark>& marked() const { return marks_; }
    /// The hours before noon (0: noon is the hour announced).
    int hoursToNoon() const;
    int hoursStruck() const { return struck_; }
    int noons() const { return noons_; }
    int noonsHeld() const { return held_; }
    /// What she saw during the hour (still, near, high, pack) and the hour she chose from it.
    const std::array<int, 4>& seen() const { return seen_; }
    bool observing() const { return phase_ >= observeFrom_; }
    /// What she saw most that chose the hour announced ("" none: in order).
    const std::string& reason() const { return reason_; }

    // ------------------------------------------------------------------ noon
    bool noonOn() const { return next_ == 12; }
    int cellCount() const { return cellCount_; }
    Rect cellRect(int k) const;   // the cell's column on the floor (its whole height over the floor up to the vault)
    Rect cellFloor(int k) const;  // the floor of the cell (where a player holds it)
    const std::vector<int>& safeCells() const { return safe_; }
    /// The safe cells of a noon in this phase: one in each group of cellCount() / safeCount() cells.
    int safeCount() const { return safeFor(); }
    /// The safe cells held now and those needed (fewer players: as many as players).
    int cellsHeld() const { return heldNow_; }
    int cellsNeeded() const { return needNow_; }

    // ------------------------------------------------------------------ the instability
    float tempo() const { return tempo_; }
    /// The arena's tempo of its instability (×1000: a whole number in its digest).
    int tempoMilli() const { return static_cast<int>(tempo_ * 1000.0f + 0.5f); }

    // ------------------------------------------------------------------ its shared health (ten-thousandths)
    int sharedOthers() const { return applied_; }

private:
    void applyShared(GameWorld& w, Gigaboss& g, Enemy& b);
    void observe(GameWorld& w, const Enemy& b);
    void remember(GameWorld& w);
    int choose(Gigaboss& g);
    void announce(GameWorld& w, Gigaboss& g, Enemy& b);
    void strikeHour(GameWorld& w, Contributions& c, Gigaboss& g, Enemy& b);
    void markLaw(GameWorld& w, Law l, const Enemy& b);
    void countCells(GameWorld& w);
    int periodFor(int phase) const;
    int noonEvery() const;
    int safeFor() const;

    // Its rules (metadata.raid.gigaboss).
    std::vector<int> periodS_{960, 840, 720};
    int warnS_ = 192, firstS_ = 600;
    std::string names_[7] = {"Les ronces", "Le gel", "La même heure", "À rebours", "La mémoire", "L'instabilité", "Midi"};
    float roncesW_ = 112.0f, roncesH_ = 176.0f, roncesDamage_ = 1.0f;
    float gelR_ = 300.0f, gelSlow_ = 0.5f, gelSeconds_ = 4.0f, gelDamage_ = 1.0f;
    std::string reboursAttack_ = "rebours";
    int memoireBackS_ = 360;
    float memoireW_ = 128.0f, memoireH_ = 160.0f, memoireDamage_ = 1.0f;
    std::vector<float> tempos_{1.4f, 0.6f};
    int observeFrom_ = 2, observeEveryS_ = 60;
    std::vector<int> noonEvery_{12, 8, 6}, noonSafe_{4, 3, 3};
    int noonWarnS_ = 720;
    float noonDamage_ = 3.0f, noonStun_ = 6.0f, noonHeight_ = 96.0f;
    float cellX0_ = 0.0f, cellW_ = 512.0f;
    int cellCount_ = 12;
    float top_ = 0.0f, floor_ = 0.0f;
    Vec2 dial_;
    float dialR_ = 416.0f;
    std::vector<std::string> sweeps_{"balayage", "rebours", "dernier_balayage"};
    std::string hands_ = "animations/sentinelle_cadran_aiguilles.json";
    float reportEvery_ = 10.0f;

    // Its state.
    int phase_ = 0;
    uint32_t ticks_ = 0;
    int clock_ = 0, announceAt_ = 0, periodNow_ = 960;
    int hour_ = 0, next_ = 0, left_ = 0, warnNow_ = 0;
    Law nextLaw_ = Law::None, lastLaw_ = Law::None;
    int sinceNoon_ = 0, struck_ = 0, noons_ = 0, held_ = 0, instab_ = 0;
    int shownStrike_ = 0;  // steps its last blow stays shown (display)
    std::vector<Mark> marks_, lastMarks_;
    std::vector<int> safe_;
    int heldNow_ = 0, needNow_ = 0;
    float tempo_ = 1.0f;
    bool tempoOn_ = false;
    // What she saw during the hour: still, near, high, pack (player-samples); the reason of the hour chosen.
    std::array<int, 4> seen_{};
    std::string reason_;
    int sampleIn_ = 0;
    std::array<Vec2, 8> lastSeen_{};
    // Where each seat stood, every observe step (the memory): a ring of samples.
    static constexpr int kTrail = 24;
    std::array<std::array<Vec2, 8>, kTrail> trail_{};
    std::array<std::array<bool, 8>, kTrail> trailOn_{};
    int trailAt_ = 0, trailN_ = 0, trailIn_ = 0;
    int applied_ = 0, own_ = 0;
};

}  // namespace cosmic::raid
