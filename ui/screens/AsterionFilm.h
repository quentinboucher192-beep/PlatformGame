#pragma once
// 2.68: Asterion's mini-film (« ASTERION, LE DÉVOREUR DE MONDES », about two minutes in ten shots:
// data/raids/asterion_film.json, its scenes written by tools/assetgen/environment/story_asterion.py),
// played by the stories' scene (makeFilm) the first time the player would see the titan: before
// CLANS › RAIDS shows anything, before the sheet of a raid event, before any AsterionFigure is
// drawn. That first viewing cannot be skipped (no key, button or click; no hint); closing the
// game's window still closes the game. « Vu » is written in the progression (saves/progress.json,
// kept by the progression copies and the account migration: ProgressMerge) only when the film
// has played to its end: a first viewing interrupted plays again the next time. Afterwards,
// « Revoir la cinématique » on the RAIDS hero card plays it again, and that viewing may be left.
// Local content: offline as online. Display only (no simulation, no replay depends on it).

#include <functional>
#include <memory>
#include <string>

#include "engine/core/Math.h"
#include "engine/core/Json.h"
#include "engine/core/Scene.h"
#include "game/raid/Aftermath.h"

namespace cosmic {

class GameServices;
class Progression;
class UIContext;
struct BossStory;

namespace asterionfilm {

/// The film, read once (nullptr when its files cannot be read: then it never holds a screen).
std::shared_ptr<const BossStory> film();
/// Whether its first viewing is due: never played to its end in this progression.
bool due(const Progression& p);
/// The guard of every screen that shows Asterion (one call, first thing): when the first viewing
/// is due, pushes the film over the screen (once) and returns true — the caller then draws
/// nothing of the titan this frame. False otherwise (seen, no film). Automated runs (headless)
/// never start it by themselves, unless `autoplayHeadless` (tests).
bool hold(GameServices& g);
extern bool autoplayHeadless;
/// The film: its first viewing (`firstViewing`: locked; « vu » written at its end) or a replay
/// (may be left). nullptr without a film.
std::unique_ptr<Scene> make(GameServices& g, bool firstViewing, float atSeconds = -1.0f);
/// « Revoir la cinématique »: the width it needs (pixels), then the button drawn in `r` (keyboard,
/// gamepad, mouse); pressed, it plays the replay over the screen. False when there is no film.
float replayButtonWidth(UIContext& ui);
bool replayButton(GameServices& g, const std::string& id, const Rect& r);

/// 2.74 (phase 6): the film of Asterion's fall (« LA CHUTE D'ASTERION »: data/raids/asterion_victoire.json,
/// its scenes written by tools/assetgen/environment/story_asterion_victoire.py): the titan collapsing, its
/// heart going supernova, the clans' banners. Played for everyone of an instance at the step the server
/// validates the shared victory (over the raid's combat, which keeps running: `overRaid`), then from the
/// sheet of the event (« Revoir la victoire »). It may be left. nullptr without its files.
std::shared_ptr<const BossStory> victory();
std::unique_ptr<Scene> makeVictory(GameServices& g, bool overRaid);
float victoryButtonWidth(UIContext& ui);
bool victoryButton(GameServices& g, const std::string& id, const Rect& r);

/// §43 (the user's choice: one victory film only, « Après Asterion » removed): the viewing together after the fall is
/// « LE BALANCIER », the teaser of raid 2 (game/raid/Aftermath.h: its start stamped by the server, film_at, and the clans
/// present at the fall). Who: every player of a Heart instance (right after the victory film: playFall) and, at the
/// same server time, the online members of the clans present (their « heart_film » notification, read every minute:
/// updateParty). Never over a level: there, a notification offers it (NOTIFICATIONS › « Regarder le film »); it plays by
/// itself only in the menus or after the raid's victory film. A late joiner starts mid-film (« Depuis le début »
/// offered). Its end card (partyFilm: one shot added after « À SUIVRE ») names the clans of the fall, « ILS ÉTAIENT
/// LÀ », the viewer's own clan highlighted. Collection › Films keeps the Balancier as it is (no card).
/// The film played together: the Balancier and its end card (nullptr without its files).
std::shared_ptr<const BossStory> partyFilm();
/// Whether Asterion's fall is unlocked for this player (the victory film in the Collection): the server said so once (a
/// player who took part in an event whose Heart fell, or anyone once the world outcome « Asterion est tombé » is
/// official; kept in the progression for offline viewing).
bool fallUnlocked(const Progression& p);
/// What an answer of the server says (GET /raids/events/{id}: its `aftermath`, the time and the clans of the viewing
/// together; `eventId` its id): unlocks the fall, and notes what updateParty plays while it is live. `answerFresh`: not
/// from the cache (its server_time measures this computer's clock).
void noteEvent(GameServices& g, const Json& answer, const std::string& eventId, bool answerFresh = true);
/// 2.81: the overview of the raids (its events and their official results): an outcome « vaincu » unlocks the fall.
void noteOverview(GameServices& g, const Json& answer);
/// The viewing together with the clans of event `eventId` when known (else the card's generic text), played at the
/// server's time when it is live and `together`, else from its start. `overRaid`: over a raid's combat; `onClose`
/// once it is closed. nullptr without its files.
std::unique_ptr<Scene> makeParty(GameServices& g, const std::string& eventId, bool together, bool overRaid = false,
                                 std::function<void(bool)> onClose = {});
/// The validated fall (or a test's: `eventId` empty, nothing asked of the server): the victory film, then the Balancier
/// at the server's time (a test: from its start, the card's generic text); `then` once both are closed (ended or
/// left: §43, the raid's end screen).
void playFall(GameServices& g, const std::string& eventId, bool overRaid, std::function<void()> then = {});
/// §43: the raid lost (« Défaite : temps écoulé », « tous les groupes éliminés »): « ENCORE UN TOUR » (Asterion survived)
/// for its players, then `then` once it is closed.
void playDefeat(GameServices& g, bool overRaid, std::function<void()> then = {});
/// From a notification: plays the viewing together (while it is live), reading the event first when needed.
void watch(GameServices& g, const std::string& eventId);
/// The watch party, once an image (main loop): the « heart_film » notifications read, the film pushed in the menus at
/// its time, a toast in a level (never pushed over one).
void updateParty(GameServices& g, float dt);
/// Tests: forgets every party noted.
void resetParties();
/// Tests: the party noted for `eventId` (nullptr: none).
const aftermath::Party* partyOf(const std::string& eventId);

/// 2.82: the two transition films after Asterion, teasers of raid 2 (data/raids/asterion_balancier.json « LE BALANCIER »
/// and asterion_tour.json « ENCORE UN TOUR », their scenes written by tools/assetgen/environment/story_horloger.py),
/// both ending on the same three shots. Watched from Collection › Galerie › Films (open to everyone) and ADMINISTRATION ›
/// Films, from their start, with their normal controls (« Passer », « Quitter »). Local content: offline as online.
/// Display only. nullptr without their files.
std::shared_ptr<const BossStory> balancier();
std::shared_ptr<const BossStory> tour();
enum class Teaser { Balancier, Tour };
/// The film from `atSeconds` (negative: its start); nullptr without its files. `overRaid`: over a raid's combat (§43),
/// `onClose` once it is closed.
std::unique_ptr<Scene> makeTeaser(GameServices& g, Teaser which, float atSeconds = -1.0f, bool overRaid = false, std::function<void(bool)> onClose = {});

/// §43: « LE DÉVOREUR DE MONDES » at the player's first entry into an event's raid (before they are placed in its
/// instance, which plays on meanwhile): whether it is still to play for event `eventId` (never seen there), and
/// noted seen (the progression: a reconnection does not play it again). Headless runs never play it by themselves.
bool arenaIntroDue(GameServices& g, const std::string& eventId);
void arenaIntroSeen(GameServices& g, const std::string& eventId);
/// The film, skippable at once (« Passer », Échap, B, a click), `onClose` once it is closed (nullptr without its files).
std::unique_ptr<Scene> makeArenaIntro(GameServices& g, std::function<void(bool)> onClose);

}  // namespace asterionfilm

}  // namespace cosmic
