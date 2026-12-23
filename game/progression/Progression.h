#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

#include "engine/core/Json.h"

namespace cosmic {

class ContentDatabase;
struct PlanetData;
struct LevelEntry;
struct RunResult;
class RecordsManager;

/// "0 min", "45 min", "3 h 05 min": time played, in hours and minutes.
std::string playTimeText(double seconds);

/// Campaign progression: completed levels, unlocked planets, last played content
/// (saves/progress.json, versioned).
class Progression {
public:
    static constexpr int kVersion = 1;

    void load();
    bool save() const;

    bool levelCompleted(const std::string& levelId) const { return completed_.count(levelId) > 0; }
    void markCompleted(const std::string& levelId) { completed_.insert(levelId); }
    /// A finished run completes its level, never a training run (RunResult::training).
    /// Returns true when the level was not completed before.
    bool noteRun(const RunResult& run);
    /// 2.178: open when it asks no relic, was unlocked (« Débloquer »), or one of its levels was played or completed.
    bool planetUnlocked(const PlanetData& p, const ContentDatabase& content) const;
    bool planetCompleted(const PlanetData& p, const ContentDatabase& content) const;
    bool levelUnlocked(const LevelEntry& level, const ContentDatabase& content) const;
    int completedCount() const { return static_cast<int>(completed_.size()); }

    std::string lastPlanet = "sylvanox";
    std::string lastLevel;
    /// 2.145 (docs/COOP.md § 17): the level last chosen in « COOPÉRATION » (coopLevelKey: "campaign:<id>",
    /// "community:<online id>:<version>"), chosen again when the lobby opens ("" : none yet).
    std::string coopLevel;
    double playTimeSeconds = 0.0;
    /// Time played in one level (seconds, every session, finished or not).
    double levelPlayTime(const std::string& levelId) const {
        auto it = levelPlayTime_.find(levelId);
        return it == levelPlayTime_.end() ? 0.0 : it->second;
    }
    /// Adds a session to the total and to the level.
    void addPlayTime(const std::string& levelId, double seconds);
    bool introSeen = false;
    /// 2.64: the tutorial of the first launch (« Le premier envol de Nova »): "" not seen yet (it is
    /// due, whatever the progression: 2.62.2), "started", "skipped" or "finished" (seen). Never
    /// played twice, whatever its end.
    std::string tutorial;
    bool tutorialFinished() const { return tutorial == "finished"; }
    /// "finished" > "skipped" > "started" > "" (not seen): the furthest of two (copies, migration).
    static std::string furthestTutorial(const std::string& a, const std::string& b);
    /// L'Antichambre (docs/OUTREMONDE_ANTICHAMBRE.md), the Outremonde's entrance tutorial: "" not seen yet (the portal offers
    /// it), "skipped" or "finished" (its film joins the Films). Merged between devices by furthestTutorial.
    std::string outremondeTutorial;
    /// How many cards the Antichambre had when it was finished or skipped (0: before 2.199): fewer than today's, the
    /// real visit says once that there is something new in it.
    int outremondeCards = 0;
    /// 2.68: Asterion's film (ui/screens/AsterionFilm) played to its end: its first viewing (which
    /// nothing skips) is not due any more. Written only at its end; never lost by a copy or a
    /// migration (ProgressMerge: either side's).
    bool asterionFilmSeen = false;
    /// 2.81: Asterion's fall seen or official (ui/screens/AsterionFilm fallUnlocked): the server said so once (a player
    /// who took part in an event whose Heart fell, or anyone once the world outcome « Asterion est tombé » is official):
    /// the victory film in the Collection. Its key stays « asterionAftermath » (the film it also opened, « Après
    /// Asterion », was removed by §43): no progression loses it. Never lost by a copy or a migration (ProgressMerge).
    bool asterionFallUnlocked = false;
    /// §43: the raid events whose arena showed Asterion's film at the player's first entry (ui/screens/AsterionFilm
    /// arenaIntroDue): never again in that event (a reconnection, a return). The newest kIntroEventsKept; a copy or a
    /// migration keeps both sides' (ProgressMerge).
    std::vector<std::string> asterionIntroEvents;
    static constexpr size_t kIntroEventsKept = 32;
    /// 2.170: the events of Cosmic Online whose introduction was shown (ui/screens/EventIntroScene), the newest
    /// kIntroEventsKept; merged like asterionIntroEvents.
    std::vector<std::string> eventIntros;
    /// 2.134: the films of raid 2's end (ui/screens/HorlogerFilm), one bit each in the order of horlogerfilm::ids()
    /// (1 the revelation, 2 the apparition, 4 the victory, 8 after the credits): shown once to this player, then in the
    /// Collection. Never lost by a copy or a migration (ProgressMerge: either side's).
    int horlogerFilms = 0;
    /// Titan 20 / Horloger 4 (docs/RAIDS.md §51): the entry films of the raids' gigaboss this player saw (one bit each in the
    /// order of raid::entryFilms(): Asterion's eight, then the Horloger's seven), then in the Collection. Never lost by a
    /// copy or a migration (ProgressMerge: either side's).
    int entryFilms = 0;
    static constexpr int kEntryFilmsMask = 0x7FFF;
    /// 2.169: the last month whose recap (« Ton mois ») was opened from the main menu's announcement (its key,
    /// monthKey of game/records/YearReview.h; 0: none). Kept with the account (ProgressMerge: the later of both sides).
    int recapMonth = 0;
    /// 2.172: the campaign's medal stars (each official level's best medal: bronze 1 … platinum 4) and its relics found
    /// (of `total`), from the records (set by GameServices; none: 0).
    int campaignStars(const ContentDatabase& content) const;
    int campaignRelics(const ContentDatabase& content, int* total = nullptr) const;
    const RecordsManager* records = nullptr;
    /// 2.174: the relics the hidden world's portal (campaign map) asks; sealed until its levels exist.
    static constexpr int kPortalRelics = 30;
    /// 2.178: the secret relics a planet / a level asks (the server's number when it sent one, else the data's).
    int planetRelics(const PlanetData& p) const;
    int levelRelics(const LevelEntry& level, const ContentDatabase& content) const;
    /// 2.178: « Débloquer »: opens a locked planet (and its first level) or level when enough relics are found;
    /// false (nothing changes) otherwise. The caller saves.
    bool unlockPlanet(const PlanetData& p, const ContentDatabase& content);
    bool unlockLevel(const LevelEntry& level, const ContentDatabase& content);
    /// 2.178: what the server asks instead of the data (« planet:<id> » / « level:<id> » → relics), never saved here.
    std::map<std::string, int> relicOverrides;
    /// Reads the server's answer ({"planets": {id: n}, "levels": {id: n}}): ids and numbers checked, the rest ignored.
    void setRelicOverrides(const Json& j);
    /// 2.178: the planets and levels the player unlocked (« planet:<id> », « level:<id> »).
    std::set<std::string> unlocked;
    /// 2.174: the worlds and levels whose opening was shown (« planet:<id> », « level:<id> »), animated once each
    /// (ui/screens/UnlockReveal). `revealSeeded` false (a save of before 2.174): what is open now is taken as seen.
    std::set<std::string> revealed;
    bool revealSeeded = false;
    /// The planets (`planets`) or the levels of `planet` (`!planets`) open and not revealed yet, marked revealed now;
    /// on a save of before 2.174 everything open is marked without being returned. Nothing while everything is
    /// unlocked (test setting, admin preview): what opens then is not the player's.
    std::vector<std::string> takeReveals(const ContentDatabase& content, bool planets, const std::string& planet = {});
    bool unlockAll = false;  // from the settings: every level is playable (testing)

    Json toJson() const;
    void fromJson(const Json& j);
    void resetAll() { completed_.clear(); }

private:
    std::set<std::string> completed_;
    std::map<std::string, double> levelPlayTime_;
};

}  // namespace cosmic
