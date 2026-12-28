#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "engine/core/Scene.h"
#include "game/gameplay/BossTraining.h"
#include "game/ghost/GhostStore.h"
#include "game/ghost/SobMontage.h"
#include "game/levels/LevelData.h"
#include "game/online/DailyChallenges.h"
#include "game/online/Gifts.h"

namespace cosmic {

struct ReplayData;
struct LiveEvent;
struct EnemyDefinition;
struct GameplaySettings;
struct PreparedStart;
namespace outremonde {
struct Save;
}

class GameServices;

/// Options for starting a level.
struct PlayOptions {
    /// Play this level data directly (editor test) instead of loading `levelId`.
    std::optional<LevelData> level;
    bool editorTest = false;
    /// Asset root to mount (package levels being edited).
    std::string assetRoot;
    /// Start at this position (feet, world pixels) and skip the intro.
    std::optional<Vec2> spawn;
    /// Launched from ONLINE ("Jouer ce niveau"): leaving the level goes back to ONLINE on
    /// this level, never to the campaign; no "next level".
    bool fromOnline = false;
    /// Automated screenshots: open the pause menu as soon as the level is playing.
    bool openPause = false;
    float pauseAfter = 0.0f;  // screenshots: open the pause menu after this many seconds of play
    /// Automated screenshots: the active boss uses this attack whenever it can.
    std::string forceBossAttack;
    /// Automated screenshots (2.157): Nova starts riding this creature (an enemy with a `mount` block); never counts.
    std::string rideMount;
    /// Automated screenshots (2.33): the active boss jumps to this phase (1 = the first) as
    /// soon as its fight starts; one more than its phases = its last stand.
    int forceBossPhase = 0;
    /// Ghost Racing: the ghosts chosen before the start (`ghostsChosen` false: the default
    /// ones, i.e. my best time if the setting asks for it). Kept when the run restarts.
    std::vector<GhostEntry> ghosts;
    bool ghostsChosen = false;
    /// Training (Ghost Racing): starts at this checkpoint (level object id), compares with
    /// the ghosts from there; never a record, never progression, never sent online.
    bool training = false;
    /// 2.48: a hardcore (EXTRÊME) level as a practice run: Nova comes back where she fell,
    /// invulnerable for a moment; never a record, never ranked (GameWorld::setPracticeRespawn).
    bool practiceRespawn = false;
    std::string trainingCheckpoint;
    std::string trainingEnd;                 // the checkpoint ending the segment ("" = the exit)
    /// 2.117: a launched start (game/ghost/LaunchedStart.h, docs/GHOST_RACING.md § « Départ lancé »):
    /// the segment before `trainingCheckpoint` starts at this boundary ("" = the level's start). The
    /// attempt starts 1 s before `trainingCheckpoint` in the real state of the replay that holds that
    /// segment's best, that second played by that run's own inputs; the player takes Nova at the
    /// checkpoint. Without such a replay: a standing start at `trainingCheckpoint` (`spawn`,
    /// `trainingPowers`). nullopt: no launched start (the level's start, a StartPos, a standing start).
    std::optional<std::string> trainingLaunchFrom;
    std::vector<std::string> trainingPowers; // tablets picked up before the start, in route order
    /// The powers chosen in the training setup (2.30.2): exactly `trainingPowers` are carried
    /// (the level's start powers only if chosen too). False: the start powers plus the tablets.
    bool trainingPowersChosen = false;
    /// What the training setup showed for this segment (display only, -1 unknown): its best
    /// duration in full runs and its duration in the personal best run.
    float trainingBest = -1.0f;
    float trainingPbSegment = -1.0f;
    /// 2.91: the attempt starts from this StartPos (game/gameplay/StartPos.h; its id in
    /// StartPosStore), not from `trainingCheckpoint` (still the training's own start, to go back to).
    std::optional<StartPosState> trainingStartPos;
    int trainingStartPosId = 0;
    /// 2.95: said as the attempt starts (a StartPos that could not be used: « à replacer »).
    std::string trainingNote;
    /// 2.118: the start of this attempt, prepared during the one before (ui/screens/PreparedStart.h):
    /// taken only for the very same start (else dropped), never kept beyond the attempt it opens.
    std::shared_ptr<PreparedStart> preparedStart;
    /// 2.91: launched from « Segments et enchaînements »: leaving goes back there.
    bool trainingFromChains = false;
    /// 2.91: the replay of the best time of the range trained (an enchaînement's record, a
    /// segment's best) runs as a ghost (« Fantôme » of the training screen).
    bool trainingBestGhost = true;
    /// Boss training (boss statistics → Entraînement): set up with the world, never recorded.
    std::optional<BossTrainingSetup> bossTraining;
    /// A daily challenge (2.32): its rules apply to the world (GameWorld::setChallenge). A
    /// run of the day's challenge is kept as a local result and sent; `practice` (« S'entraîner »,
    /// « Rejouer » an archive) keeps nothing: hors classement. Never a level record either way.
    struct Challenge {
        DailyChallenge challenge;
        bool practice = false;
    };
    std::optional<Challenge> challenge;
    /// 2.64: the tutorial of the first launch (`level` holds it, game/tutorial/Tutorial.h): a
    /// training run (nothing of it counts), Bip by Nova, its explanation cards; its end card
    /// leads to the map of Sylvanox. Left from its pause menu, it is skipped for good.
    bool tutorial = false;
    /// 2.81: ADMINISTRATION › Films › « Rejouer le didacticiel »: the tutorial again from its start, for an
    /// administrator, that touches nothing: its state in the progression stays as it was (never « started »,
    /// « skipped » nor « finished »), no souvenir, no title worn, nothing counted (a training run, as always); left or
    /// finished, it goes back to ADMINISTRATION › Films.
    bool tutorialReplay = false;
    /// 2.191: L'Outremonde (`level` holds it as the save makes it, game/outremonde/Outremonde.h; `spawn` its last
    /// checkpoint): a run that counts for nothing in the records, its finds kept in its own save; left, the map.
    bool outremonde = false;
    /// L'Antichambre (docs/OUTREMONDE_ANTICHAMBRE.md): a visit of the Outremonde on a save that lives in memory only
    /// (Save::essai: never written), in the trial level; null: a real visit, on the player's save.
    std::shared_ptr<const outremonde::Save> outremondeEssai;
    /// The bestiary: the creatures met and not yet shown in the pause's tab, handed from a visit to the one made again
    /// (a life lost, « Recommencer », a stone of return): they still show their colours there. Memory only.
    std::set<std::string> outremondeNeuves;
    /// Grand monde, step 5 (docs/OUTREMONDE_GRAND_MONDE.md): the file of the world `level` is, its id in the index
    /// ("": the first, the Seuil's); and the couture's pipe she comes out of there ("": none, the save says where).
    std::string outremondeFichier, outremondeCouture;
};

/// A finished run's segments (results screen → Segments): this run, my best segments, my
/// record's segments, the ghosts raced, the history of my runs of this level version.
struct SegmentSummary {
    std::string levelName;
    std::string levelKey;                 // GhostStore::levelKey (history)
    std::string levelId;                  // the level played (« Comparer des replays »)
    std::vector<std::string> names;       // checkpoint names, in the order reached
    std::vector<float> splits;            // this run (cumulative)
    float time = 0.0f;
    std::vector<float> bestSegments;      // my best ones before this run (-1 unknown)
    /// 2.60.3: the Sum of Best before this run, full runs and section trainings together (-1:
    /// unknown, the sum of `bestSegments` is shown).
    float sob = -1.0f;
    std::vector<float> pbSplits;          // my record's splits before this run
    float pbTime = 0.0f;
    struct Ghost {
        std::string name;
        std::string recordId;             // an online record (2.60.3: the world record's own column)
        Color color;
        std::vector<float> splits;
        float duration = 0.0f;
        float gap = 0.0f;                 // this run's time - the ghost's
        bool sameVersion = true;
    };
    std::vector<Ghost> ghosts;
    /// 2.60.3, online only: the level version (GhostStore::levelKey's hash), its leaderboard
    /// (GET path, empty: none) and where its records' verified replays are (« <base><id>/replay »).
    std::string levelHash;
    std::string wrBoard;
    std::string wrReplayBase;
};
std::unique_ptr<Scene> makeSegments(GameServices& g, std::shared_ptr<const SegmentSummary> s);

/// What the pre-race screen opens with: an online record to race against (preselected and
/// downloaded at once), and where the run came from.
struct GhostSetupRequest {
    std::string recordId;
    bool fromOnline = false;
    /// Back from a section training (2.31): the training on, at the same segment (its start
    /// checkpoint, "" = the level's start).
    bool training = false;
    std::string trainingCheckpoint;
    /// 2.91: back from an attempt launched by « Segments et enchaînements »: that screen again,
    /// on the same range (checkpoint ids, "" = the level's start / its exit).
    bool chains = false;
    std::string chainFrom, chainTo;
    /// The TAS of this category (« ANY_PERCENT »…) checked on arrival (« Course contre le fantôme TAS »).
    std::string tasCategory;
};

/// 2.91: ENTRAÎNEMENT › « Segments et enchaînements » and « Startpos et mesures » (ui/screens/
/// ChainTrainingScene.cpp): what the ghost setup knows of the level when it opens it.
struct ChainTrainingRequest {
    std::string levelId, levelName, levelHash;  // the version: GhostStore::levelKey(levelId, levelHash)
    Rect levelBounds;                           // the level (its strip, left to right)
    struct Point {
        std::string id, label;  // a checkpoint
        Vec2 feet;
        float at = 0.0f;  // along the route (0..1)
    };
    std::vector<Point> checkpoints;                      // in the route's order
    std::vector<std::pair<float, std::string>> tablets;  // the power tablets along the route (at, power)
    std::vector<std::string> startPowers;                // the level's start powers
    int powerSlots = 0;                                  // the level's slots (0: no limit)
    std::vector<GhostEntry> ghosts;                      // the ghosts chosen in the setup
    bool fromOnline = false;
    std::string from, to;  // the range shown first (both empty with `pickFirst`: the first segment)
    bool pickFirst = true;
    int tab = 0;  // 0: Segments et enchaînements, 1: Startpos et mesures
};
std::unique_ptr<Scene> makeChainTraining(GameServices& g, ChainTrainingRequest req);

// Factories of every screen (implemented next to each scene).
std::unique_ptr<Scene> makeSplashScene(GameServices& g);
/// 2.64: the tutorial of the first launch: its welcome (« Commencer » / « Passer », confirmed),
/// then the tutorial itself (nullptr from makeTutorialRun when its level cannot be read).
/// `outremonde`: the welcome of the Outremonde's entrance tutorial (start it, or go to the Seuil; Back: the map).
std::unique_ptr<Scene> makeTutorialWelcome(GameServices& g, bool outremonde = false);
std::unique_ptr<Scene> makeTutorialRun(GameServices& g);
/// 2.81: the tutorial replayed by an administrator (PlayOptions::tutorialReplay): nothing of it is kept.
std::unique_ptr<Scene> makeTutorialReplay(GameServices& g);
/// 2.191: L'Outremonde, from the campaign map's portal (nullptr when its level cannot be read).
std::unique_ptr<Scene> makeOutremonde(GameServices& g, PlayOptions opt = {});
/// L'Antichambre, the Outremonde's entrance tutorial (nullptr when its level cannot be read): `opt` as makeOutremonde's.
std::unique_ptr<Scene> makeOutremondeEssai(GameServices& g, PlayOptions opt = {});
/// From the portal: the tutorial's welcome while Progression::outremondeTutorial is empty, else the Outremonde.
std::unique_ptr<Scene> makeOutremondeEntree(GameServices& g);
/// The real visit (the Seuil, or the player's last balise); the planets' map when the world cannot be read.
std::unique_ptr<Scene> makeSeuil(GameServices& g);
std::unique_ptr<Scene> makeMainMenu(GameServices& g);
/// ADMINISTRATION (2.40, admin role only). `open`: "<section>[:<what>]", a section of adminnav::catalog() (none: the one
/// opened last on this computer, else "dashboard"): "players:<search>[:confirm]", "calendar[:<YYYY-MM>[:<challenge id>
/// [:objectif]]]" (« Défis »), "campaign[:<level id>]", "assets[:<asset path>]" (that asset selected: the way back from
/// a sheet), "reports[:<file>]", "creations[:…]", "log", "gifts", "raids", "films", "clans", "backups", "enemies", "tas".
std::unique_ptr<Scene> makeAdmin(GameServices& g, const std::string& open = {});
std::unique_ptr<Scene> makePlanetMap(GameServices& g);
/// `levelId`: the level selected on arrival (else the last one played). `fromBoss`: opened
/// from the statistics of this boss (« Retour » goes back there instead of the planet map).
/// `fromAsset` (2.63): opened from ADMINISTRATION › Assets on this asset (« Retour » goes back there).
std::unique_ptr<Scene> makeLevelSelect(GameServices& g, const std::string& planetId, const std::string& levelId = {},
                                       const std::string& fromBoss = {}, const std::string& fromAsset = {});
std::unique_ptr<Scene> makeGameScene(GameServices& g, const std::string& levelId, PlayOptions opt = {});
/// `tab` (2.65): the tab opened first (-1: the first one); `player`: on one PC with a team
/// (GameServices::localTeam), whose controls the keyboard and gamepad tabs show first.
std::unique_ptr<Scene> makeSettingsScene(GameServices& g, bool overlay, int tab = -1, int player = 0);
/// HUD editor: place and size every HUD element; "Enregistrer" writes the layout into `target`.
/// `tab`: the tab opened first, 0 « HUD complet », 1 « Mode concentré » (the pause's « › » on that
/// row), 2 « Raids ».
std::unique_ptr<Scene> makeHudEditor(GameServices& g, GameplaySettings& target, int tab = 0);
/// Notifications of the main menu (new content, records dropped, new installer); `tab` 1:
/// the Cosmic Online notification centre.
std::unique_ptr<Scene> makeNotifications(GameServices& g, int tab = 0);
/// Before a run: the ghosts to race against (mine, downloaded, online) and the training mode.
std::unique_ptr<Scene> makeGhostSetup(GameServices& g, const std::string& levelId, GhostSetupRequest req = {});
/// 2.60.3, section training › « Regarder »: the Sum of Best of a level version watched, its best
/// segments one after the other (full runs and section trainings), each from its exact replay.
struct SobMontageRequest {
    std::string levelId;
    std::string levelHash;  // the version every replay must be of (GhostStore::levelKey)
    std::string levelName;
    MontagePlan plan;
    std::vector<std::string> names;  // one per segment of the plan (« Départ du niveau → Seuil I »)
    /// A segment of the TAS (« meilleur temps trouvé par la machine », ui/screens/TasUi.h): said so, in
    /// its colour, never as the player's Sum of Best.
    bool tas = false;
};
std::unique_ptr<Scene> makeSobMontage(GameServices& g, SobMontageRequest req);
class GameScene;
/// Ghost Racing options (opacity, colours, HUD): from the pause menu (`game`: the run, whose
/// ghosts follow the changes at once) or from the pre-race screen (nullptr).
std::unique_ptr<Scene> makeGhostOptions(GameServices& g, GameScene* game);
/// Main menu → Succès: every achievement on a spider web (categories, stars), or as a list.
std::unique_ptr<Scene> makeAchievements(GameServices& g);
/// 2.51: Succès over a paused run (pause › Succès suivis › Modifier), on its « Suggestions »
/// tab; « Retour » goes back to the pause menu.
std::unique_ptr<Scene> makeAchievementsFromPause(GameServices& g);
/// 2.84 (tests): SUCCÈS's banner of the unlocks new since the last visit as laid out now: its frame, then
/// « Voir les nouveaux », the title, each name shown and « +K »; empty when `s` is not SUCCÈS or nothing is new.
std::vector<Rect> achievementsFreshPieces(const Scene* s);
/// Main menu → Collection: Vestiaire, Route des étoiles, Musiques (jukebox), Galerie.
std::unique_ptr<Scene> makeCollection(GameServices& g, int tab = 0);
/// 2.160: « COMPAGNON » (docs/COMPANION.md): the egg, the companion's level, streak, stages, colours, name.
std::unique_ptr<Scene> makeCompanionScene(GameServices& g);
/// The Collection's Vestiaire on one reward (its category, the item selected), over the
/// screen it was opened from (2.35: a reward of the challenges).
std::unique_ptr<Scene> makeCollectionOn(GameServices& g, const std::string& itemId);
/// End of a level: the rewards just unlocked by the stars (equip now or later).
std::unique_ptr<Scene> makeNewRewards(GameServices& g);
/// 2.169.1: the « Œuf mystère »'s egg just won (`species`), an animation not skippable, then « Continuer ».
std::unique_ptr<Scene> makeEggReveal(GameServices& g, const std::string& species);
/// 2.174: what opened (Progression::revealed): its words, its pictures (a planet's illustration, or a level's background
/// layers back to front) and its colour; several in a row, one after the other (UnlockRevealScene).
struct UnlockReveal {
    std::string kicker;  // French: « NOUVEAU MONDE DÉCOUVERT »…
    std::string name;    // the world's or the level's name
    std::vector<std::string> textures;
    bool planet = true;
    Color color{};
};
std::unique_ptr<Scene> makeUnlockReveal(GameServices& g, std::vector<UnlockReveal> items);
/// 2.170: opens the introduction of an event of Cosmic Online not seen yet, when the scene on top allows it
/// (Scene::announcementMoment); every frame (main.cpp). True when it opened.
bool openEventIntroIfDue(GameServices& g);
/// 2.170.1: that introduction again (the main menu's event line, clicked).
std::unique_ptr<Scene> makeEventIntro(GameServices& g, const LiveEvent& e);
/// Main menu → Statistiques (2.54): the player's own statistics, kept on this computer. `tab`:
/// 0 Vue d'ensemble, 1 Combat, 2 Boss, 3 Niveaux, 4 Passages difficiles, 5 Données et sauvegarde.
std::unique_ptr<Scene> makeStatistics(GameServices& g, int tab = 0);
/// « Ton année » (main menu in December and January, Statistiques all year): the player's year told in full-screen cards,
/// from their own saves only (game/records/YearReview.h). Pushed over the screen it is opened from; `card`: the card shown
/// first (screenshots).
std::unique_ptr<Scene> makeYearReview(GameServices& g, int card = 0, int year = 0, int month = 0);  // 2.169: a month too
/// 2.84: the levels Statistiques offers, by planet: every planet of the campaign in its order with its levels in
/// theirs (from the content), then « Autres niveaux »: the other levels for which `hasData` is true.
struct StatsLevelGroup {
    std::string planetId;  // "" for « Autres niveaux »
    std::string name;
    std::vector<std::string> levels;
};
std::vector<StatsLevelGroup> statisticsLevelGroups(const GameServices& g, const std::function<bool(const std::string&)>& hasData);
/// 2.84: the bosses of Statistiques › Boss: the ones fought (most recent first), then every other boss of the
/// content (guardians, giga-bosses, the raids' gigaboss and heart) and of the older boss statistics.
std::vector<std::string> statisticsBosses(const GameServices& g);
/// Statistiques › Boss › « Fiches des boss »: the bosses (victories, without being hit, per
/// phase, how they look, where to fight them). `bossId`: the boss selected on arrival.
/// `fromAsset` (2.63): opened from ADMINISTRATION › Assets on this asset (« Retour » goes back there).
std::unique_ptr<Scene> makeBossStats(GameServices& g, const std::string& bossId = {}, const std::string& fromAsset = {});
/// Boss statistics → Entraînement: hearts, power slots, powers and phase, then the boss's arena.
/// `phase` (2.54, « Passages difficiles »): the phase chosen on arrival (0 = the first, -1 every
/// phase; -2: the last choice for this boss).
std::unique_ptr<Scene> makeBossTraining(GameServices& g, const std::string& bossId, int phase = -2);
/// Main menu → Défis (2.33): `tab` 0 « Jour », 1 « Semaine », 2 « Mois », 3 « Calendrier »
/// (`select`: the month "YYYY-MM" shown there, or the challenge whose card is open).
std::unique_ptr<Scene> makeChallenges(GameServices& g, int tab = 0, const std::string& select = {});
/// The Défis screen on a challenge: its kind's tab while it runs, else the calendar on its card.
std::unique_ptr<Scene> makeChallengesOn(GameServices& g, const std::string& challengeId);
/// Before a challenge run (pushed over the Défis screen): the level, what changes today,
/// the tiers, the ghost, the connection. `practice`: hors classement.
std::unique_ptr<Scene> makeChallengeStart(GameServices& g, const std::string& challengeId, bool practice);
/// A challenge run straight away, without ghost (automated checks: --challenge-play);
/// nullptr when the challenge or its level is not on this computer.
std::unique_ptr<Scene> makeChallengeRun(GameServices& g, const std::string& challengeId, bool practice);
/// Help: every power of the player with a live example (pushed over the current screen).
std::unique_ptr<Scene> makePowerGuide(GameServices& g, int page = 0);
/// 2.157 (pause menu): the creatures Nova rides or can tame in this level, their attacks, keys and movement.
std::unique_ptr<Scene> makeMountGuide(GameServices& g, std::vector<EnemyDefinition> defs);
std::unique_ptr<Scene> makeLevelEditor(GameServices& g, const std::string& levelId);
/// ADMINISTRATION › Campagne (2.45): a campaign level edited as a new revision, published online
/// (« Publier la révision… ») from the revision `baseVersion` that is current on the server.
std::unique_ptr<Scene> makeLevelEditorCampaign(GameServices& g, const std::string& levelId, int baseVersion, const std::string& baseHash);
/// 2.228: a room of L'Outremonde (outremonde::salleAEditer) touched up and sent to Cosmic Online (LevelEditorRetouche.cpp).
std::unique_ptr<Scene> makeLevelEditorRetouche(GameServices& g, LevelData room);
/// Live editing of a collaborative project in the level editor (`levelId`: its local copy).
std::unique_ptr<Scene> makeLevelEditorLive(GameServices& g, const std::string& levelId, const std::string& projectId, const std::string& role);
/// Automated screenshots: the level editor with its help open.
std::unique_ptr<Scene> makeLevelEditorHelp(GameServices& g, const std::string& levelId);
std::unique_ptr<Scene> makeEnemyEditor(GameServices& g, const std::string& enemyId = {}, int tab = 0);
/// 2.45, ADMINISTRATION › Ennemis: the enemy editor on one native entity, whose definition is
/// edited and published online as revision `baseRevision` + 1 (0: the game's own definition),
/// with the campaign levels that use it. Pushed over the administration (« Retour » pops it).
std::unique_ptr<Scene> makeEnemyEditorAdmin(GameServices& g, const std::string& enemyId, int baseRevision);
/// The WORKSHOP (reached from ONLINE): the player's levels, imported levels, .cplanet
/// export/import, enemy editor.
/// `importFile`: a .cplanet file to analyse immediately (double-click / command line).
/// `tab`: 0 Mes niveaux, 1 Niveaux importés, 2 Exporter, 3 Importer, 4 Éditeur d'ennemis.
std::unique_ptr<Scene> makeContentManager(GameServices& g, const std::string& importFile = {}, int tab = 0);
// Cosmic Online
std::unique_ptr<Scene> makeOnlineRanking(GameServices& g, const std::string& levelId = {});
/// Account overlay: create an account or log in. `onboarding` shows the first-visit
/// explanation (what is shared, location consent). `required`: the ONLINE section needs
/// an account, so leaving without one returns to the main menu (the game itself never
/// needs an account).
std::unique_ptr<Scene> makeOnlineAccount(GameServices& g, bool onboarding, bool required = false);
/// ONLINE LEVELS: the players' published levels (popular, hardest, recent, top rated,
/// friends', search, mine), download and play, ratings, reports, per-level leaderboards.
std::unique_ptr<Scene> makeOnlineLevels(GameServices& g, const std::string& communityId = {});
/// ONLINE → PROJETS: collaborative projects (roles, invitations, revisions); `projectId`
/// opens that project.
std::unique_ptr<Scene> makeProjects(GameServices& g, const std::string& projectId = {});
/// Where the level editor goes when it closes: back to PROJETS for the working copy of a
/// project, to the WORKSHOP otherwise.
std::unique_ptr<Scene> makeEditorExit(GameServices& g, const std::string& levelId);
/// WORKSHOP → Mes niveaux → Publier en ligne.
std::unique_ptr<Scene> makeCommunityPublish(GameServices& g, const std::string& levelId);
/// SOCIAL (in ONLINE): conversations with friends, groups, friends, blocked players.
/// `conversationId`: open this conversation; `tab`: 0 Discussions, 1 Amis, 2 Bloqués.
std::unique_ptr<Scene> makeSocial(GameServices& g, const std::string& conversationId = {}, int tab = 0);
/// ONLINE › CLANS (2.66): the player's clan, the search of the clans, their ranking, the creation
/// of a clan. `clanId`: that clan's page on arrival. `pushed`: opened over another screen (a
/// profile, SOCIAL): « Retour » pops it instead of going back to the ONLINE screens.
std::unique_ptr<Scene> makeClans(GameServices& g, const std::string& clanId = {}, bool pushed = false);
/// ONLINE › CADEAUX: the gifts an administrator gave me (to open, opened, all) and the one chosen; `select`: that gift.
std::unique_ptr<Scene> makeGifts(GameServices& g, int64_t select = 0);
/// The opening of a gift (pushed over its screen): `gift` wrapped is opened by Cosmic Online first; `replay`
/// (« Revoir l'ouverture ») and `preview` (ADMINISTRATION › Cadeaux › « Aperçu de l'ouverture ») play it with
/// the reward they know, asking nothing of the server.
struct GiftOpening {
    gifts::Gift gift;
    bool replay = false;
    bool preview = false;
};
std::unique_ptr<Scene> makeGiftOpening(GameServices& g, GiftOpening opening);
/// The sheet of a clan raid event (CLANS › RAIDS, phase 1 of « Asterion »), pushed over the current screen.
std::unique_ptr<Scene> makeRaidEvent(GameServices& g, const std::string& eventId);
/// 2.65, raids phase 2 (docs/RAIDS.md): the map of a branch of the titan (2.68: any of the seven,
/// by its part: « crane », « bras_droit »…) of an event (zones and their state, the groups and where
/// they are, the links of the titan, « Rejoindre » / « Aider »), pushed.
std::unique_ptr<Scene> makeRaidBranch(GameServices& g, const std::string& eventId, const std::string& part = "bras_droit");
/// 2.68, raids phase 4: the global map of the titan (its seven branches, their progress, the links
/// between them, the groups, the alerts; a branch opens its map), pushed.
std::unique_ptr<Scene> makeRaidTitan(GameServices& g, const std::string& eventId);
/// 2.68: where the players of my clan are placed (branch, group), moved and rebalanced by the raid
/// leader, the chief or an officer, pushed.
std::unique_ptr<Scene> makeRaidRoster(GameServices& g, const std::string& eventId);
/// 2.68, raids phase 3: the results of an event (validated tables only: clans, players in every
/// category, the gigaboss's fights) and my rewards to claim, pushed.
std::unique_ptr<Scene> makeRaidResults(GameServices& g, const std::string& eventId);
/// §43 (docs/RAIDS.md): the end of a raid, after its films (the victory and « Le Balancier », or « Encore un tour »):
/// how it ended, its results one press away, then the home screen by itself after kRaidEndSeconds (« Continuer »: at
/// once). `outcome`: the server's (victoire, defaite_temps, defaite_groupes) or the simulation's; `lines`: what else it
/// says (measured); a test (`test`) goes back where it was launched instead (`back`, after this screen is closed).
struct RaidEndInfo {
    std::string eventId, outcome;
    std::vector<std::string> lines;
    bool test = false;
    std::function<void()> back;
};
constexpr int kRaidEndSeconds = 20;
std::unique_ptr<Scene> makeRaidEnd(GameServices& g, RaidEndInfo info);
/// 2.69, raids phase 5: the world rankings of a world event (the world's progress and final result,
/// every clan, the groups, the players in every category, my clan; validated results only, what
/// waits for its majority apart; the official result once frozen) and my rewards of it, pushed.
std::unique_ptr<Scene> makeRaidWorld(GameServices& g, const std::string& eventId);
/// 2.73: the sheets of Asterion and of its seven gigaboss (CLANS › RAIDS › « Fiches », the sheet of an
/// event, a lair of a branch map), visible whether they were met or not, pushed. `sheet`: "asterion"
/// or a gigaboss's (« skullmaw »…); `tab`: the tab shown first.
/// Raid 2: the other raids' sheets are shown only for a raid whose world event the server publishes (scheduled or running:
/// raidSheetsShown); `preview` (ADMINISTRATION › Raids, the documentation's captures) shows them all.
/// The list holds the bosses of ONE raid, the raid of `sheet` (« jardinier »: L'Horloger's), titled after it.
std::unique_ptr<Scene> makeRaidSheets(GameServices& g, const std::string& sheet = "asterion", int tab = 0, bool preview = false);
/// The sheets of raid `raid` (« asterion », « horloger »: the event card or the sheet of an event of that raid), its first
/// sheet open, only its bosses listed; its sheets are kept even when no world event of it is still published (the event the
/// player comes from is one). `raid` "" (no raid named: CLANS › RAIDS without an event): the raids shown each get a tab
/// (« Asterion », « L'Horloger ») over the list, never both lists mixed; a single raid shown: no tab.
std::unique_ptr<Scene> makeRaidSheetsOf(GameServices& g, const std::string& raid);
/// Raid 2: the raids whose gigaboss's sheets a player is shown besides Asterion's: those with a world event the server published,
/// scheduled or running, in the last GET /raids known (offline: its cached copy); none without one (never invented).
std::set<std::string> raidSheetsShown(GameServices& g);
/// The raid of event `eventId` (« asterion », « horloger ») from the answers kept (its sheet GET /raids/events/{id}, the raids'
/// tab GET /raids: raids::raidOfEvent); "" when neither is known (never guessed). Nothing is asked.
std::string raidOfEventKnown(GameServices& g, const std::string& eventId);
/// The instance a player enters (POST /raids/events/{id}/branches/{part}/join): its event, id, clan,
/// group and branch (its part).
struct RaidEntry {
    std::string eventId, instanceId, clanTag;
    int group = 1;
    std::string branch = "bras_droit";
    /// 2.75: the zone its games start in (a group taking a wiped zone again: that zone; 0: the
    /// branch's start), and whether this player only watches (their group was wiped: spectator).
    int startZone = 0;
    bool spectator = false;
    bool finished = false;  // §42: their group finished its branch before the seven: they watch the other groups
    /// Raid « L'Horloger », the final route: the worlds in the order they were repaired (the server's, its join answer's
    /// `instance.order`: their index in the order of the hours), l'Innommé's phases on every computer of the instance.
    std::vector<int> order;
    /// Titan 23 / Horloger 6 (docs/RAIDS.md « Le groupe de relève reprend tout tel quel »): a relief instance replays the wiped
    /// instance's steps first (`prelude` of them, the server's): its run is that group's, wiped, until the relief's first step.
    uint32_t prelude = 0;
};
/// 2.75: the instance a join answered (POST …/join, …/retake): its fields, as RaidEntry keeps them.
inline void readRaidEntry(RaidEntry& e, const Json& data) {
    const Json& i = data.value("instance", Json::object());
    e.instanceId = jstr(i, "id");
    e.clanTag = jstr(i, "clan_tag");
    e.group = jget<int>(i, "group", 1);
    e.branch = jstr(i, "part", e.branch);
    e.startZone = jget<int>(i, "start_zone", 0);
    e.spectator = jget<bool>(data, "spectator", false);
    e.finished = jget<bool>(data, "finished", false);  // §42
    e.prelude = static_cast<uint32_t>(std::max(0, jget<int>(i, "prelude", 0)));  // titan 23
    e.order.clear();
    for (const auto& k : i.value("order", Json::array()))
        if (k.is_number_integer() && k.get<int>() >= 0 && k.get<int>() < 6) e.order.push_back(k.get<int>());
}
/// The combat of a raid instance (up to 8 players in lockstep), in place of the current screen.
std::unique_ptr<Scene> makeRaidGame(GameServices& g, RaidEntry entry);
/// 2.80 (docs/RAIDS.md « Tester avec des joueurs invités »): a player the administrator invites to their test (chosen before the launch:
/// the test then goes through the server, the invitation leaves at once).
struct RaidTestGuest {
    std::string id, name;
    bool admin = false;      // an administrator (allowed like any player)
    int group = 0;           // the group of the whole raid's simulation (0: a zone)
    bool invincible = false;
};
/// 2.144 (docs/RAIDS.md « Tester avec des joueurs invités »): the test opened on the server from its settings (its lobby: the
/// invited players wait there for « Lancer »): its id, the settings the server has and their revision. Empty: none.
struct RaidTestLobby {
    std::string testId, mode;
    Json config;
    int rev = 0;
};
/// 2.68: an administrator's test of a raid (ADMINISTRATION › Raids › « Tester Asterion »): a
/// branch of the catalog (raid::Branch::all) and one of its zones, solo and local, never reported
/// (no consensus, branch state, ranking, contribution nor reward), invincible when asked, the
/// gigaboss scaled for `players` and started at `startPhase`. Pushed over the administration.
struct RaidTestSetup {
    std::string branch;  // raid::Branch::id
    int zone = 1;
    int players = 2;
    int startPhase = 1;
    int difficulty = 3;  // titan 13: « Difficulté » of the test (1 to 5: the Gigaboss' and the Heart's health and damage)
    bool invincible = true;
    /// « Joueurs simulés invincibles » (a test only, as in « Simuler un raid complet »: what is tested is not their survival).
    bool botsInvincible = false;
    /// 2.74 (phase 6), the Cœur d'Asterion: the parts of the titan simulated as fallen (bit p = the part p
    /// of raid::AsterionHeartRoutine::Part: their « modifier » links on in the test's branch state) and the
    /// relics validated; ignored by the seven branches.
    uint32_t parts = 0x7Fu;
    int relics = 0;
    /// 2.70, captures for the documentation only (`--raid-test`, never without --headless:
    /// docs/BUILDING.md): no account needed (the test stays solo, local and never reported),
    /// each seat played by its script (`scripts[i]`, InputScript's format; "" leaves seat 0 to
    /// this computer and the other seats vacant), appearing at `spawns[i]` when given.
    bool capture = false;
    std::vector<std::string> scripts;
    std::vector<std::optional<Vec2>> spawns;
    /// 2.77: « Niveau des joueurs simulés » (0 Débutant, 1 Confirmé, 2 Expert: reaction and precision).
    int skill = 1;
    /// 2.78, captures (`--raid-contrib`): the « Tableau des contributions » opens over the raid's menu at the
    /// first zone finished (the real numbers of the test, nothing sent).
    bool openContrib = false;
    /// 2.113, captures (`--pause`, `--pause-after <s>`): the pause opens once the test has played that long (0: never).
    float pauseAfter = 0.0f;
    /// Raid « L'Horloger », captures (`--raid-bot`): seat 0 played by the AI from the start (as after 15 s without a key).
    bool adminBot = false;
    /// Le Cadran Central: the seed that deals the rules of its rooms (raid::RaidRun::setRuleSeed): each entry of the Dôme's
    /// local test its own (`--rule-seed` for the captures); 0: the generator's order.
    uint32_t ruleSeed = 0;
    /// 2.80: the players invited (none: the test stays local and offline).
    std::vector<RaidTestGuest> guests;
    /// 2.144: its lobby open on the server (the test then goes through it, launched by its screen).
    RaidTestLobby lobby;
};
std::unique_ptr<Scene> makeRaidTest(GameServices& g, RaidTestSetup setup);
/// 2.77: « Simuler un raid complet » (ADMINISTRATION › Raids › Tester Asterion, docs/RAIDS.md §21): the
/// whole clan raid played locally by simulated players (raid::RaidSimulation), the administrator free to
/// take a place in any group or to watch one; nothing is ever sent (no network, no report, no reward).
struct RaidSimSetup {
    /// Raid 2: the raid simulated (its catalogue's id: raid::SimSetup::raid; Asterion by default).
    std::string raid = "asterion";
    int players = 35;      // §41 (titan 16): the raid's players (14 to 56, the administrator's place counted) over seven groups
    bool fullGroups = false;  // 2.77.3: « Joueurs par groupe »: the administrator's seat of the other groups played too
    int skill = 1;         // 0 Débutant, 1 Confirmé, 2 Expert
    int difficulty = 3;    // titan 13: « Difficulté » (1 to 5)
    int background = 1;    // the groups not watched: 1 (as the one watched), 2 or 4 steps each (« accéléré »)
    bool invincible = true;
    bool botsInvincible = false;  // the simulated players too (a test only: their survival is not what is tested)
    bool capture = false;  // captures for the documentation (headless only): no account needed
    int panel = -1;        // captures: the raid's panel open on that tab (0 groups … 3 titan's map)
    /// 2.80: the players invited, each in a group (none: the simulation stays local and offline).
    std::vector<RaidTestGuest> guests;
    /// 2.144: its lobby open on the server (the simulation then goes through it, launched by its screen).
    RaidTestLobby lobby;
};
std::unique_ptr<Scene> makeRaidSim(GameServices& g, RaidSimSetup setup);
/// 2.80 (docs/RAIDS.md « Tester avec des joueurs invités »): an invited player joins an administrator's test they accepted (the server's
/// answer: the test, its settings and fingerprint, their group and « Invincible »), in place of the current screen.
struct RaidTestJoin {
    std::string testId, mode, fingerprint, adminName;
    Json config;
    int group = 0;
    int rev = 0;           // 2.144: the revision of its settings (its relay's GO names it: « raid_test:<rev> »)
    bool started = false;  // 2.144: launched already (this player waits for the next launch), else in its lobby
};
std::unique_ptr<Scene> makeRaidTestJoin(GameServices& g, RaidTestJoin join);
/// 2.80: the invitations to an administrator's test still to answer (accept, decline), over the current screen.
std::unique_ptr<Scene> makeRaidTestInvites(GameServices& g);
/// 0305 (the pause's « Invitation reçue »): every invitation still to answer — the administrators' tests, the friends'
/// rooms, the clans' raids — over the run. `leave`: how the run is left for the screen an invitation leads to (the test,
/// the room's lobby, the raid's sheet: « Quitter la partie et rejoindre »); empty: joining waits for the end of the run
/// (an editor's test, the tutorial), only answering a test or dismissing stays possible.
std::unique_ptr<Scene> makeInvitationsReceived(GameServices& g, std::function<void(std::unique_ptr<Scene>)> leave);
/// The pause's row for them: its label (« Invitation reçue », « Invitations reçues (3) ») and its second line (the first
/// one: what and who, already displayed text); false when none waits.
bool invitationRow(GameServices& g, std::string& label, std::string& sub);
/// 2.77, captures for the documentation (headless only): the settings of « Simuler un raid complet ».
std::unique_ptr<Scene> makeRaidSimMenu(GameServices& g);
/// 2.70, captures for the documentation only (`--coop-test`, never without --headless): a team
/// of `players` (2 or 3) on one PC playing the EXTRÊME level `levelId`, each seat played by its
/// script (`scripts[i]`, InputScript's format), appearing at `spawns[i]` when given; never
/// ranked (one PC), as any game on one PC.
struct CoopCapture {
    std::string levelId;
    int players = 2;
    std::vector<std::string> scripts;
    std::vector<std::optional<Vec2>> spawns;
    /// 2.131 (--coop-view <seat>): the screen of that seat as a team online shows it (its camera follows it alone, its
    /// solo HUD, the others' arrows); -1: one PC's shared screen.
    int view = -1;
};
std::unique_ptr<Scene> makeCoopCapture(GameServices& g, CoopCapture capture);
/// The sheet of the clan whose tag is `tag` (2.63.6: a « [TAG] » clicked before a name in a
/// ranking or in SOCIAL), pushed over the current screen; found by GET /clans?q=.
std::unique_ptr<Scene> makeClanByTag(GameServices& g, const std::string& tag);
/// SOCIAL › Amis › « Regarder » (2.36, pushed over SOCIAL): a friend's run, live, re-simulated
/// from the inputs their game streams (read only; the friend is never told).
std::unique_ptr<Scene> makeSpectate(GameServices& g, const std::string& playerId, const std::string& name, const std::string& avatar);
/// SOCIAL › Amis › « Regarder », a friend in a raid or an online coop room (pushed over SOCIAL): the room the server finds,
/// re-simulated from its relay's history through a socket that only watches (never a seat; the friend is never told).
std::unique_ptr<Scene> makeRoomSpectate(GameServices& g, const std::string& playerId, const std::string& name, const std::string& avatar);
/// Profile of a player (pushed over the current screen): records, creator card and
/// creations, followers, time played, follow / friend / block.
std::unique_ptr<Scene> makePlayerProfile(GameServices& g, const std::string& playerId);
/// `tab`: 0 Préférences, 1 Compte et confidentialité, 2 Amis.
std::unique_ptr<Scene> makeOnlineSettings(GameServices& g, int tab = 0);
/// « Course à la vérification » of an EXTRÊME level (pushed over the current screen):
/// `kind` "official" (campaign level, `levelHash` optional) or "community" (online id,
/// `version` 0 = the current one). `size` (2.63.5): the board shown first, 1 Solo, 2 Duo, 3 Trio.
std::unique_ptr<Scene> makeRaceBoard(GameServices& g, const std::string& kind, const std::string& levelId, int version = 0,
                                     const std::string& levelHash = {}, int size = 1);
/// 2.84: the replay of an attempt `entry` of a race board (`size` 1: Solo, 2 or 3: a team), from its copy on this
/// computer or downloaded; `status` gets « Téléchargement du replay… », then "" (it plays) or why it cannot. Nothing
/// happens once `life` has expired (the caller left).
void watchRaceAttempt(GameServices& g, const Json& entry, int size, std::weak_ptr<int> life, std::function<void(const std::string&)> status);
/// « Avis et commentaires » (pushed over ONLINE, 2.19): `thread` = "level:<official level
/// id>" (the players' rating and the level's comments) or "run:<record id>" (the comments of
/// a run of the leaderboards; `levelId` names its level until the record is read).
std::unique_ptr<Scene> makeOnlineThread(GameServices& g, const std::string& thread, const std::string& levelId = {});
/// Downloads and plays back the replay of a verified record.
std::unique_ptr<Scene> makeReplayViewer(GameServices& g, const std::string& recordId);
/// Plays a replay already in memory (the run just finished, a .cprz file).
/// 2.75.3: `adminNote`, « Vu en tant qu'admin (…) » shown all along (a replay an administrator watches through a lock).
/// 2.104: `at` (seconds): where the playback starts (ADMINISTRATION › TAS › a configuration of the memory).
std::unique_ptr<Scene> makeLocalReplayViewer(GameServices& g, ReplayData replay, const std::string& title, const std::string& adminNote = {}, double at = 0.0);

}  // namespace cosmic
