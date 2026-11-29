#pragma once

// The history of a level's TAS as the screens show it (docs/TAS.md « Historique des TAS »): every revision
// an administrator published (game/tas/TasHistory.h: the server's history, kept on this computer), newest
// first, each one with what this game can do with it:
//
//   * PLAYABLE — its files are here and it was played again exactly by this game: verified after its
//     download (history/), or it is the run shipped with the game (data/tas) or the current run downloaded
//     (TasOnline), matched by version and time. Only those are offered to race, watch and compare
//     (Ghost Racing, the replay viewer's references, « Comparer deux replays », « Historique des TAS »);
//   * PENDING — of this version, not downloaded and checked yet (online: in the background, after the
//     current runs);
//   * REFUSED — downloaded, it did not replay exactly here: never shown as a run, the reason said;
//   * OTHER VERSION — of another version of the level or of the simulation: « ancienne version du
//     niveau : non rejouable », listed, never hidden, never faked.
//
// The screens ask every frame: the list is built once per level, category, version and change of the
// history (TasHistory::generation), then kept. Pointers stay valid until the next change (use them within
// a frame).

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "game/ghost/Ghost.h"
#include "game/online/OnlineTypes.h"
#include "ui/screens/TasCatalog.h"

namespace cosmic {

class GameServices;

namespace tas {

struct Revision {
    enum class State { Playable, Pending, Refused, OtherLevel, OtherSim };
    int number = 0;  // the server's revision; 0: a run here that no history names (shipped, offline)
    RunCategory category = RunCategory::AnyPercent;
    std::string levelId, levelHash;
    int levelVersion = 0, simVersion = 0;
    int64_t timeMs = 0;
    std::string date;      // published (ISO), else when it was computed (« 2026-11-28 »)
    bool current = false;  // the server's current run of the pair
    bool shipped = false;  // number 0: the run shipped with the game
    State state = State::Pending;
    std::string why;       // Refused: the reason (French)
    bool working = false;  // Pending: being downloaded or checked now
    bool waitsOnline = false;  // Pending: online is off (nothing is downloaded)
    bool newer = false;    // OtherLevel / OtherSim: newer than this game's (an update brings it)
    std::optional<TasRun> run;  // Playable: its record and its replay here
    bool hasGain = false;
    int64_t gainMs = 0;  // vs the previous revision of the same version (> 0: faster than it)

    bool playable() const { return state == State::Playable && run.has_value(); }
    /// « TAS n°5 » (« TAS » for a run no history names).
    std::string name() const;
    /// « TAS n°5 · 1:12,925 · 29/11 ».
    std::string label() const;
    /// « actuel », « rejouable », « ancienne version du niveau : non rejouable »…
    std::string stateText() const;
    /// « tas:ANY_PERCENT:5 » (« Comparer deux replays »: its row).
    std::string key() const;
    /// Its run as a ghost (playable only), named name().
    GhostEntry ghost() const;
};

/// The revisions of the TAS of `levelId` in `c`, newest first (a run no history names last).
const std::vector<Revision>& revisions(GameServices& g, const std::string& levelId, RunCategory c);
/// Revision `number` of the level in `c`, nullptr when unknown.
const Revision* revision(GameServices& g, const std::string& levelId, RunCategory c, int number);
/// The playable revisions of the level, every category (each one newest first).
std::vector<const Revision*> playableRevisions(GameServices& g, const std::string& levelId);
/// The revision of a key (« tas:ANY_PERCENT:5 »), nullptr when it is none.
const Revision* revisionByKey(GameServices& g, const std::string& levelId, const std::string& key);
/// The revision the TAS of the catalog is (its version and time), nullptr when no history names it.
const Revision* revisionOf(GameServices& g, const TasRun& t);
/// « +0,325 s plus rapide » … the gain of a revision over the previous one (« — » none).
std::string gainText(const Revision& r);

}  // namespace tas
}  // namespace cosmic
