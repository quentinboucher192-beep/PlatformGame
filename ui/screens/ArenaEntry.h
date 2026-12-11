#pragma once
// Titan 20 / Horloger 4 (docs/RAIDS.md §50, docs/HORLOGER.md §25), display only: the entry of a raid's gigaboss arena on this
// computer. The simulation holds the arena's zone at the group's first arrival (raid::RaidRun::entryHold, the same steps on
// every computer); this shows what the hold is for:
//
// * the transition from the vestiaire (ArenaTransition): each time the player followed (this player, or the one a spectator
//   watches) goes from the lair's vestiaire into an arena, at the step it happens (a replay: the recorded step), 0.4 s closing
//   on the vestiaire's last image, then 0.7 s opening on the arena; nothing waits for it, nothing is decided by it;
// * the film (data/raids/entree_<gigaboss>.json, tools/levelgen/entry_films.py): pushed over the raid once the transition is
//   over, its time read from the hold's steps (never its own), nothing skips it; noted in Progression::entryFilms (Collection ›
//   Galerie › Films);
// * the colours of the fight's title (Hud::setBossTitleColors), from the arena's style (game/gameplay/ArenaStyles.h).

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "engine/rendering/Renderer.h"
#include "ui/screens/ArenaTransition.h"

namespace cosmic {

class GameServices;
class Scene;
struct BossStory;

namespace raid {
class RaidRun;
struct EntryFilm;
}  // namespace raid

namespace arenaentry {

/// An entry film by its id (« entree_skullmaw »…), read once (nullptr when unknown or unreadable).
std::shared_ptr<const BossStory> film(const std::string& id);
/// One of them as a replay (Collection, ADMINISTRATION › Films); nullptr without its files.
std::unique_ptr<Scene> makeReplay(GameServices& g, const std::string& id);
/// Notes it seen (Progression::entryFilms, saved): from then on in this player's Films.
void noteSeen(GameServices& g, const raid::EntryFilm& f);

/// The film's time (seconds; < 0 during the transition before it) of a zone held for it; NaN when it is not held.
float filmClock(const raid::RaidRun& run, int zone);

/// Owned by the raid's screen: follows the zone shown, starts the transition, pushes the film.
class Director {
public:
    /// After the steps of this frame, for the zone shown (the seat followed). `live`: a film may be pushed now (not an
    /// automated run, not catching up, the raid's screen on top). The film's clock reads the run through `runNow` while
    /// `life` (the raid's screen) exists.
    void update(GameServices& g, const raid::RaidRun& run, std::weak_ptr<int> life, std::function<const raid::RaidRun*()> runNow, bool live,
                float dt);
    /// The zone shown changed (RaidGameScene::zoneReady): from `from` to `to`.
    void zoneChanged(const raid::RaidRun& run, int from, int to);
    /// Whether the zone shown is held for its film now (its arena's camera and its other films wait).
    bool holding() const { return holding_; }
    ArenaTransition& transition() { return transition_; }
    const ArenaTransition& transition() const { return transition_; }
    /// A new instance (another run): nothing pending.
    void reset();

private:
    ArenaTransition transition_;
    bool holding_ = false;
    int zone_ = -1;
    int pushedZone_ = -1;       // the hold whose film is pushed (never twice for one hold): its zone,
    uint32_t pushedStart_ = 0;  // and the run's step it started at
};

}  // namespace arenaentry

}  // namespace cosmic
