#pragma once

#include <deque>
#include <future>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>

#include "engine/core/Scene.h"
#include "engine/input/InputScript.h"
#include "game/achievements/Achievements.h"
#include "game/gameplay/EnemyArrows.h"
#include "game/gameplay/GameRenderer.h"
#include "ui/screens/PowerChoiceScene.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/Hud.h"
#include "game/ghost/LaunchedStart.h"
#include "game/online/LevelFingerprint.h"
#include "game/online/Replay.h"
#include "game/outremonde/Outremonde.h"
#include "ui/screens/OutremondeCompagnons.h"
#include "ui/screens/OutremondeFormes.h"
#include "game/powers/PowerKeys.h"
#include "game/race/Race.h"
#include "game/records/BossStats.h"
#include "game/records/Records.h"
#include "ui/screens/CosmeticFx.h"
#include "ui/screens/EventAmbiance.h"
#include "ui/screens/GhostRun.h"
#include "ui/screens/PauseMap.h"
#include "ui/screens/PreparedStart.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/TrainingSession.h"
#include "game/companion/Companion.h"
#include "ui/widgets/CompanionView.h"
#include "ui/widgets/FpsPill.h"

namespace cosmic {

class PauseMenu;

class GameServices;
class GameScene;
class PlayStatsRecorder;
class SobPreroll;

/// Boss training: the end of a training run (Recommencer, Changer les réglages, Retour).
std::unique_ptr<Scene> makeBossTrainingEnd(GameServices& g, GameScene& game, const BossTrainingResult& result);

/// The end of a daily challenge run (2.32): time, new best, tier, streak, sending state.
struct ChallengeEndData {
    DailyChallenge challenge;
    bool practice = false;
    bool completed = false;
    std::string failReason;
    int64_t timeMs = 0;
    int deaths = 0;
    int damageTaken = 0;
    ChallengeTier tier = ChallengeTier::None;
    std::string attemptId;  // the run (its sending state is followed live)
    ChallengeService::RunReport report;
    /// « Plus loin » (2.34): the unfinished attempt of this run (a fall; without checkpoints,
    /// its first life), its progress and whether it went further than my best one.
    std::optional<ChallengeService::AttemptReport> attempt;
    ChallengeService::Streak streak;
    std::shared_ptr<ReplayData> replay;
};
std::unique_ptr<Scene> makeChallengeEnd(GameServices& g, GameScene& game, ChallengeEndData data);
/// 2.91: Pause › « Startpos et mesures » (a section training): the StartPos and the measure points
/// of this level version, to start from one, delete, rename, move; the display options.
std::unique_ptr<Scene> makeTrainingMarks(GameServices& g, GameScene& game);

/// Plays a level: simulation, rendering, HUD, pause menu and end of level.
class GameScene : public Scene, public PowerChoiceHost {
public:
    GameScene(GameServices& g, std::string levelId, PlayOptions opt);
    ~GameScene() override;

    void onEnter() override;
    void onExit() override;
    void onResume() override;
    void handleEvent(const SDL_Event& e) override;
    /// The giga boss whose story is being told over the run ("" when none): the run waits.
    const std::string& storyBoss() const { return storyBoss_; }
    void fixedUpdate(float dt) override;
    void update(float dt) override;
    void render(float alpha) override;
    void renderDebug() override;
    /// A run in progress is never disturbed by online notifications (they show afterwards).
    bool holdsNotifications() const override { return true; }
    /// An online invitation shows meanwhile as a small banner clear of the HUD, Nova and the boss (none over a
    /// cinematic, a story, a tutorial card or the end of the run).
    bool notificationAvoid(std::vector<Rect>& out) const override;
    // Pause, results, power choice... are scenes pushed on top: the pointer comes back with them.
    /// Étape 3 of the Outremonde: the pointer shows while the wheel of the forms is open, and a moment after the mouse
    /// moved once a form is owned (the badge and the wheel are aimed with it).
    bool hidesCursor() const override { return !(opt_.outremonde && omFormes_.pointerWanted()); }

    void restart();
    // 2.64, the tutorial (PlayOptions::tutorial) and its explanation cards (event action
    // « tutorial », in any level): the card due or open ("" none); while it is, the run waits
    // (not a step is simulated, as under the pause menu).
    bool tutorial() const { return opt_.tutorial; }
    /// 2.191: a visit of L'Outremonde (PlayOptions::outremonde): its rooms, its save.
    bool inOutremonde() const { return opt_.outremonde; }
    /// L'Antichambre, the Outremonde's entrance tutorial: this visit runs on a save that is never written.
    bool outremondeEssai() const { return opt_.outremondeEssai != nullptr; }
    /// Étape 5: the companion's role, in the pause (nothing outside the Outremonde).
    void outremondePause(PauseMenu& menu) const { omCompanions_.pause(menu); }
    /// Whether the companion works there (never in L'Antichambre: Bip is the one along, and its save is a trial).
    bool outremondeCompanionAtWork() const { return omCompanions_.active(); }
    const Hud::Exploration& exploration() const { return hud_.exploration(); }  // the rooms visited, as the HUD counts them
    /// 2.192, étape 2: its rules (lives, purse, bag; null outside L'Outremonde), and an order given from a screen that
    /// stops the world (the pause's bag, a shop): applied at once, through an input of the visit (InputFrame::command).
    outremonde::Partie* outremondePartie() { return omPartie_.get(); }
    void outremondeOrder(uint32_t command);
    /// The visit is about to be made again (a life lost, a stone of return): a screen over the game closes itself.
    bool outremondeLeaving() const;
    /// The bestiary of this visit (docs/OUTREMONDE_BESTIAIRE.md): empty outside L'Outremonde. Reads the world as built
    /// and the save of the visit, never the file (a pause must show this visit's).
    std::vector<outremonde::Fiche> outremondeBestiaire() const;
    /// The creatures met since the tab was last drawn (they show their colours there), then none.
    std::set<std::string> outremondePrendreNeuves() { return std::exchange(omNeuves_, {}); }
    const outremonde::Save& outremondeSaveData() const { return omSave_; }  // tests, the large map
    /// The large map (ui/screens/OutremondeCarte.h): the rooms of this world, the one Nova is in (-1: none yet).
    const outremonde::Layout& outremondeLayout() const { return omLayout_; }
    int outremondeRoom() const { return omRoom_; }
    /// 2.228: the file of L'Outremonde played, as built (no save applied): what the admin mode's « Éditer cette salle » cuts.
    const LevelData* outremondeBuilt() const { return opt_.level ? &*opt_.level : nullptr; }
    /// The pause's line « Grande carte »: what its tool still asks for, or what it does once won.
    std::string outremondeCarteLigne() const;
    const Rect& companionBadge() const { return omCompanionBadge_; }  // étape 5: where it was drawn (empty: none)
    const Rect& companionBadgeNova() const { return omBadgeNova_; }   // … and where Nova was on the screen then
    OutremondeCompanions& outremondeCompanions() { return omCompanions_; }
    const FormesHud& formesHud() const { return omFormes_; }  // étape 3: the badge and the wheel, as drawn
    FormesHud& formesHud() { return omFormes_; }
    /// Where the arrows towards the boss and the enemies out of view were drawn last (tests; empty: not drawn).
    const Rect& bossArrowDrawn() const { return bossArrowRect_; }
    const std::vector<Rect>& enemyArrowsDrawn() const { return enemyArrowAreas_; }
    const Hud& hud() const { return hud_; }
    /// 2.81: an administrator's replay of the tutorial (PlayOptions::tutorialReplay): nothing kept.
    bool tutorialReplay() const { return opt_.tutorial && opt_.tutorialReplay; }
    const std::string& tutorialCard() const { return tutorialCard_; }
    /// Captures (--outremonde-carte): that card of Bip first, whatever the level asks for.
    void showTutorialCard(const std::string& id) { tutorialCard_ = id; }
    /// A card's rank among the level's cards (1 = the first) and their number (« 3 / 9 »).
    std::pair<int, int> tutorialCardRank(const std::string& id) const;
    /// The tutorial left from its pause menu: skipped for good, back to the main menu.
    void leaveTutorial();
    /// 2.48: the same level again as a practice run (hardcore levels).
    void restartPractice();
    void quitToMenu();
    /// 0305 (the pause's « Invitation reçue »): the run left as QUITTER leaves it (its attempt, its spectators), for `next`.
    void leaveFor(std::unique_ptr<Scene> next);
    bool editorTest() const { return opt_.editorTest; }
    /// 2.113, the pause's chip and its QUITTER: what kind of run this is.
    bool bossTraining() const { return opt_.bossTraining.has_value(); }
    bool challenge() const { return opt_.challenge.has_value(); }
    bool workshop() const { return workshop_; }
    /// 2.113: the run's gap to the record's split at the last checkpoint passed (`out`, seconds, below 0 ahead), as the
    /// timer flashed it; false when the game has no reference there (no record, a training, no checkpoint passed yet).
    bool recordSplitDelta(float& out) const;
    /// 2.113: the pause's « Parcours »: where each checkpoint lies along the route (0..1, in order), how many were
    /// passed, where Nova is. False while the route is computed or when the level has none.
    bool pauseRoute(std::vector<float>& checkpoints, int& passed, float& at) const;
    /// The level's route was asked for (being drawn up, or there): never in the Outremonde.
    bool routeAsked() const { return trackFuture_.valid() || routeTrack_.valid(); }
    /// 2.113: what the pause shows of a section training, real data only: its segment's ends (French: « Départ »,
    /// « Arrivée », the checkpoints' labels), this attempt's number this session, the range's best (-1: none yet).
    struct TrainingPauseInfo {
        std::string from, to;
        int attempt = 0;
        float best = -1.0f;
    };
    TrainingPauseInfo trainingPauseInfo() const;
    bool sectionTraining() const { return opt_.training; }  // « Répéter un segment »: quitting returns to its setup
    /// 2.91: the training's StartPos and measure points (Pause › « Startpos et mesures »).
    TrainingSession& trainingSession() { return session_; }
    /// This level version (GhostStore::levelKey), empty when nothing is kept.
    std::string levelKey() const;
    /// The attempt again from the StartPos `id` (0: from the training's own start).
    void restartFrom(int startPosId);
    const std::string& levelName() const { return level_.name; }
    /// Answer of the power choice window (InputFrame::choice), used by the next step.
    void answerPowerOffer(uint8_t choice) override { pendingChoice_ = choice; }
    const std::string& levelId() const { return levelId_; }
    // Keys of the powers (2.31): each power keeps its own key in the level (the level's, the
    // player's, the suggestion); the slot keys of the input follow the powers carried.
    const LevelData& level() const { return level_; }
    /// The level the keys of the powers are resolved on, for the game and for « Touches de ce niveau » alike. In the
    /// Outremonde: the world as built — every tablet, found or not, in the world's order — without start powers
    /// (level() has the player's choice there, and no longer the tablets found).
    LevelData powerKeyLevel() const;
    const PowerKeyMap& powerKeys() const override { return powerKeys_; }
    /// Powers given besides the level's own (boss training): « Touches de ce niveau » lists them too.
    const std::vector<std::string>& powerKeyExtra() const { return powerKeyExtra_; }
    /// 2.51: « Invincible » (administrators, training runs only): can it be switched here, is it on.
    bool invincibleAllowed() const;
    bool invincible() const { return world_ && world_->invincible(); }
    void setInvincible(bool on);
    /// 2.50: the powers in hand, by slot (index = slot), for « Touches de ce niveau ».
    std::vector<std::string> carriedPowers() const;
    /// Resolves the keys again (the player changed theirs, or the settings) and binds them.
    void refreshPowerKeys();
    // Ghost Racing (pause menu → Fantômes).
    bool hasGhosts() const { return ghostRun_.active(); }
    bool ghostsVisible() const { return ghostRun_.visible(); }
    /// 2.113: shown or hidden, and kept (the setting « Afficher les fantômes », saved): the next attempt and the
    /// next runs start that way, in every mode that shows ghosts.
    void setGhostsVisible(bool on);
    void applyGhostSettings();
    GameWorld* world() override { return world_.get(); }
    /// 2.132: « Afficher les FPS » as drawn last (tests: nothing under it).
    const FpsPill& fpsPill() const { return fps_; }
    /// 2.117: a training's launched start (nullptr: none, or still prepared), and whether the replay
    /// played up to a start is being prepared (« Préparation… »); a standing start instead, why.
    const LaunchedStart* launchedStart() const { return launch_.get(); }
    bool preparing() const { return preroll_ != nullptr; }
    LaunchMissing standingReason() const { return standing_; }
    /// 2.118: the next attempt's start is ready (prepared during this one: « Recommencer » finds Nova
    /// there at once), and this attempt's own was prepared during the one before.
    bool nextStartReady() const { return spare_ && spare_->ready(); }
    bool startWasPrepared() const { return tookPrepared_; }
    /// This attempt's exact replay so far, encoded (empty: not recorded).
    std::vector<uint8_t> currentReplay() const { return attemptReplay(); }
    /// Where a training's texts were drawn last (the checks that nothing overlaps): its banner (the
    /// launched start's, or the attempt's end) when shown, its tag, its references, its panels, the
    /// HUD's blocks and the ghosts' box.
    struct TrainingLayout {
        bool bannerShown = false;
        Rect banner, tag, refs, ghosts;
        std::vector<Rect> panels, hud;
    };
    TrainingLayout trainingLayout() const;
    /// 2.51: the achievements' counters with what this run has added so far, as leaving it now
    /// would count them (the pause menu's « Succès suivis »); the saved ones when it counts for nothing.
    AchievementStats liveAchievementStats() const;
    /// What the player has seen of the level so far (the pause menu's map).
    const ExploredMap& explored() const { return explored_; }
    /// The level as it is, drawn small in `dst` (the pause map): `win` is the part of the world shown, at `scale`; `box`,
    /// all that was explored. 2.193: drawn once into a picture kept from one frame to the next (MapPicture).
    void renderMapView(const Rect& dst, const Rect& win, const Rect& box, float scale);
    /// Gives the picture's memory back (the pause opens, closes; the graphics card reset).
    /// The kept picture forgotten, and the images read only for it given back (2.236.1: ResourceManager::releaseSmall).
    void dropMapPicture();
    const MapPicture& mapPicture() const { return mapPicture_; }

private:
    ExploredMap explored_;
    MapPicture mapPicture_;
    void drawMapLevel(const WorldView& v);
    void finishRun(bool completed);
    std::string nextLevelId() const;

    GameServices& g_;
    std::string levelId_;
    PlayOptions opt_;
    /// Not in any planet's campaign (made in the editor, imported): leaving goes back to
    /// the WORKSHOP, no "next level", and "Continuer" keeps pointing at the campaign.
    bool workshop_ = false;
    uint8_t pendingChoice_ = 0;
    /// Route of the progress bar, computed off the main thread when the level starts.
    std::future<LevelProgressTrack> trackFuture_;
    LevelProgressTrack routeTrack_;     // 2.113: kept for the pause's « Parcours »
    std::vector<float> recordSplits_;   // 2.113: the record's splits the timer compares with (the pause's gap)
    LevelData level_;
    std::unique_ptr<GameWorld> world_;
    GameRenderer renderer_;
    Hud hud_;
    std::vector<Rect> bannerAvoid_;  // notificationAvoid(): what the last frame drew that a banner keeps off
    bool bannerOk_ = false;
    FpsPill fps_;  // 2.132: « Afficher les FPS »
    std::shared_ptr<ReplayData> lastReplay_;  // exact replay of the finished run (results screen)
    bool mounted_ = false;
    bool ended_ = false;
    bool loadFailed_ = false;
    std::string loadError_;
    float skipHold_ = 0.0f;
    float playTime_ = 0.0f;
    InputScript script_;
    // Cosmic Online: trace of the run (built-in levels started from the beginning only).
    ReplayRecorder recorder_;
    std::string attemptId_;
    std::optional<LevelFingerprint> fingerprint_;
    /// What the recorded replay is for: an official ranked run, a community level run, or
    /// the editor's completion run of a player level (needed to publish it).
    /// Local: any other level played from its start (workshop, imported), recorded for the
    /// ghosts only (nothing is sent).
    /// Training (2.60.3): a section training's attempt, kept on this computer only (its best
    /// attempt's replay), never sent.
    enum class RecordMode { None, Official, Community, EditorCompletion, Local, Challenge, Training };
    RecordMode recordMode_ = RecordMode::None;
    std::string gameplayHash_;
    // EXTRÊME level (one life) played from its start: the attempt joins the « course à la
    // vérification », whether it finishes or not (sent at the end, on a death or when left).
    void sendRaceAttempt(bool finished, std::vector<uint8_t> replay);
    void abandonRaceAttempt();
    RaceTracker race_;
    /// Boss fights of the run: statistics, sound of a phase beaten without a hit.
    BossFightTracker bossFights_;
    void bossFeedback();
    // « Histoire des giga-boss » (2.51): the fight against a giga boss whose story has not been
    // seen starts: its story is told over the run, which waits (not a step is simulated nor an
    // input recorded until it ends, as under the pause menu). `storyBoss_`: the boss whose story
    // is due or being told; `storyOpen_`: its scene was opened (cleared when it closes).
    void checkBossStory();
    // 2.64: the tutorial's cards (see tutorialCard()) and Bip, the small robot floating by Nova
    // (display only).
    void checkTutorialCard();
    void finishTutorial();
    /// The Antichambre's exit ring: « finished » written, its film, then the real visit.
    void finirEssai();
    void drawTutorialWorld(const WorldView& view, float alpha);
    std::string tutorialCard_;
    bool tutorialCardOpen_ = false;
    std::vector<std::string> tutorialOrder_;
    Vec2 bipPos_;
    // 2.191, L'Outremonde: its rooms, what was found (saved at once: a room entered, a find, a checkpoint), the room
    // Nova is in (-1: none yet), the region whose name was last shown.
    outremonde::Layout omLayout_;
    outremonde::Save omSave_;
    std::set<std::string> omNeuves_;  // the bestiary: met since its tab was last opened (memory only)
    bool omMotBestiaire_ = false;     // the first creature of a game met: its word waits for a free screen
    int omHearts_ = 0, omShards_ = 0;  // found on earlier visits (outremonde::Start)
    float omBackY_ = 0.0f;             // the height the backdrop is drawn around: the room's, eased from room to room
    int omRoom_ = -1;
    int omLiveRoom_ = -1;        // 2.200: the room last given to the site's map (OnlineService::setOutremonde)
    float omLiveTimer_ = 0.0f;
    std::string omRegion_;
    OutremondeCompanions omCompanions_;  // étape 5: the companion at work there (its role, its badge)
    Rect omCompanionBadge_, omBadgeNova_;
    void outremondePrepare();
    void outremondeStart();
    void outremondeEvent(const std::string& source, const std::string& trigger);
    void outremondeUpdate(float dt);
    void outremondeSave();
    // 2.192, étape 2 (game/outremonde/Partie.h): the rules of the visit, the shop to open, the visit starting again.
    std::shared_ptr<outremonde::Partie> omPartie_;
    // The bar of objects (docs/OUTREMONDE.md « La barre d'objets »): its orders, one per step (fixedUpdate puts them on the
    // recorded frame); keys 1 to 5 held at the last frame (a press is a new one, never the system's repeat); the usable
    // objects of the bag at the last frame (a new one goes in a free slot by an order too).
    std::deque<uint32_t> omOrdres_;
    uint8_t omTouches_ = 0;
    std::vector<std::string> omVus_;
    bool omVusPret_ = false;
    void outremondeBarre(InputManager& in);
    int omShop_ = -1;
    std::string omChest_;  // the chest of the world just opened: its opening is shown (ui/screens/OutremondeCoffre.h), "" none
    bool omNiche_ = false;  // étape 5: the niche's screen asked by the world (ui/screens/OutremondeNiche.h)
    std::string omBase_;  // étape 4: the screen of the base asked by the world (ui/screens/OutremondeBase.h), "" none
    bool omAgain_ = false;
    // Grand monde, step 5: the couture's pipes of this file (their rooms, the file each leads to), the other file read
    // ahead (its id), the passage asked (the world waits for the file, then the scene opens it); the world's whole frame
    // in this file's (the map kept for every file; empty: a world of one file).
    std::vector<std::pair<int, std::string>> omCoutures_;
    std::string omCoutureLu_;
    std::future<std::optional<LevelData>> omCoutureJob_;
    std::optional<GameWorld::Couture> omCouture_;
    Rect omCadre_;
    void outremondeCoudre();
    void outremondeFollow(bool top = true);
    void outremondeMaps();
    /// 2.236: her mount (Save::monture) where the visit starts: under her, or standing beside her.
    void outremondeMonture();
    FormesHud omFormes_;  // étape 3: the badge and the wheel of the forms (the mouse written into the frames)
    /// Étape 3: the forms the guardians beaten give (a new one: granted, kept, announced).
    void outremondeFormes(bool atOnce);
    void outremondeFormeNews();
    /// What the large map gained (a region's network lit), told once, in one title, when it would be seen.
    void outremondeCarteNews();
    void outremondeKeysAvis();
    /// The vif's notices said once for all (Partie::avisGardes): one shown when nothing would hide it.
    void outremondeVifAvis();
    /// The Antichambre gained cards since it was finished: said once, when it would be seen.
    void outremondeCartesAvis();
    /// An announcement would be seen now: the game plays, its messages are drawn, no title is on screen.
    bool outremondeAnnonce() const;
    std::vector<Rect> omArrowsWas_;  // the arrows' places the HUD was told to keep off (the badge does not)
    bool bipPlaced_ = false;
    float bipTime_ = 0.0f;
    std::string storyBoss_;
    bool forcedPhase_ = false;  // 2.58: a capture that forced a boss phase (still one once the phase is reached)
    bool storyOpen_ = false;
    /// A boss out of view: a textured arrow on the screen's border, turned towards it.
    void drawBossArrow(const WorldView& view);
    Rect bossArrowRect_;  // where it was drawn last (empty: not drawn), kept clear by the enemy arrows
    /// 2.52: the enemies already met that are out of view (display only): who was seen is noted
    /// each frame; one arrow per pack on the border (« ×N »), clear of the HUD, of the boss arrow,
    /// of the ghosts' box and of the banners.
    void drawEnemyArrows(const WorldView& view);
    /// 2.132: what the FPS keeps off (the HUD's blocks, the banners that stay).
    std::vector<Rect> fpsTaken();
    /// 2.81.2: the name of each power over its tablet or station (its icon and cost when there is
    /// room), never over the HUD, the arrows, the ghosts' box or the banners (display only).
    void drawPowerNames(const WorldView& view);
    EnemyArrows::Tracker metEnemies_;    // a new attempt is a new scene: nobody met yet
    std::vector<Rect> enemyArrowAreas_;  // where they were drawn last (the ghosts' names keep clear)
    std::future<std::vector<Vec2>> raceRouteFuture_;
    // Ghost Racing: ghosts of the run, this level version's hash, my best ghost's time.
    void startGhosts();
    void saveGhosts(const RunResult& r);
    GhostRun ghostRun_;
    bool ghostsHiddenHint_ = false;  // 2.113: ghosts hidden by the setting: said once the run is in play
    // Collection (2.19, display only): the equipped suit, trail and victory effect, and the
    // creatures met during this run (the gallery).
    void applyCosmetics();
    void noteCreaturesMet();
    TexturePtr suitTexture_;
    std::string trailLook_, victoryLook_;
    TrailFx trail_;
    CompanionFollower companion_;  // 2.160: display only
    CompanionGain companionGain_;  // what the run gave it (the results)
    bool showCompanion() const;
    float victoryT_ = -1.0f;
    EventAmbiance eventAmbiance_;  // 2.165: the ambiance of a running event (display only)
    Vec2 victoryAt_;
    float metTimer_ = 0.0f;
    bool collectionDirty_ = false;
    std::string ghostHash_;
    int64_t pbGhostMs_ = 0;
    /// 2.60.3: the Sum of Best of this level version when the run started, full runs and
    /// section trainings together (the ghosts' panel, the segments' summary); -1 unknown.
    float sobAtStart_ = -1.0f;
    // Achievements: what this run adds to the lifetime counters (once, at its end).
    void noteAchievementStats(bool completed, const RecordUpdate* upd);
    /// Adds this run's counters to `a` (false: a run that counts for nothing); `uses`: the
    /// player's power uses of the run.
    bool addRunCounters(AchievementStats& a, bool completed, int64_t& uses) const;
    bool statsNoted_ = false;
    // Boss training (PlayOptions::bossTraining): ends when the phase chosen (or the boss) is
    // beaten, or at the player's first death; then its end screen. Never a record.
    void updateBossTraining();
    void endBossTraining(bool won);
    float fightStart_ = -1.0f;
    int trainingPhase_ = 0;
    std::optional<BossTrainingResult> bossTrainingEnd_;
    float bossTrainingDelay_ = 0.0f;
    // Daily challenge (PlayOptions::challenge): its rules, its replay (format 4), its end.
    void startChallenge();
    void finishChallenge(bool completed);
    void drawChallengeBanner();
    std::string challengeHash_;      // fingerprint of the level as installed (sent with the run)
    bool challengeSendable_ = false;  // that fingerprint is the challenge's
    /// 2.45: the challenge's revision of a campaign level, played from a file kept on this
    /// computer (bundled or downloaded) while another revision is current: its fingerprint.
    std::string challengeRevisionHash_;
    // « Plus loin » (2.34, a challenge with a route): how far this attempt goes (display and
    // online only, the simulation is not touched). Without checkpoints an attempt is one
    // life: it is decided at the first death (the run goes on); else at a fall, a restart or
    // a return to the menu. Its replay (format 4) goes with it when it beats my best attempt.
    void takeChallengeAttempt(bool firstLife);
    RaceTracker challengeTrack_;
    std::future<std::vector<Vec2>> challengeRouteFuture_;
    bool attemptDone_ = false;
    std::optional<ChallengeService::AttemptReport> attemptReport_;
    // Training (Ghost Racing): a segment from a checkpoint, again and again, never a record.
    void startTraining();
    /// How this section training's attempt starts (the run, and its replay: 2.60.3).
    SectionTrainingStart trainingStart() const;
    void trainingSegmentDone();
    void drawTrainingBanner();
    /// Section training: the segment's references (best segment, in my record, best training
    /// time), always in view, clear of the HUD, of the tag `tagRect` and of the banner.
    void drawTrainingRefs(const Rect& tagRect, const Rect& banner);
    Rect trainingRefsRect_, trainingTagRect_, trainingBannerRect_;  // where they were drawn last
    float trainingBestBefore_ = -1.0f;  // the range's best before this attempt (-1: none)
    bool trainingNewBest_ = false;
    // 2.91: the personal Sum of Best of this attempt, training's StartPos and measure points.
    TrainingSession session_;
    /// This attempt's exact replay so far (encoded; empty: not recorded), for the bests it sets.
    std::vector<uint8_t> attemptReplay() const;
    /// The attempt ends (once): its passage joins the personal bests.
    PersonalBests::Added commitBests(float exitTime, const std::vector<uint8_t>* replay);
    /// 2.95: the run's segments resolved by the session go to the statistics (their times).
    void noteRunSegments();
    // 2.95: an attempt from a StartPos on the SOB path (game/ghost/SobPath.h): the replay that holds
    // its segment's best, played quietly up to it (a few milliseconds per frame, « Préparation… »),
    // then Nova is the player's — the real state of that run there.
    std::unique_ptr<SobPreroll> preroll_;
    bool worldStill_ = false;  // the last fixed step did not step the world (render: no interpolation)
    uint64_t diagSteps_ = 0;   // 2.132: the steps of this run, for the reports (DiagState.h)
    SectionTrainingStart sobSetup_;  // how that replay started: the attempt's own start
    bool sobStart_ = false;
    float attemptStart_ = 0.0f;      // the chronometer when the player took Nova (0: at the start)
    bool endLitBefore_ = false;      // the training's end lit by that replay already (never its end then)
    void startFromStartPos();
    void stepPreroll();
    /// The start prepared (`ok`: arrived; the replay's steps played, `tick`): the player's attempt from here.
    void finishPreroll(bool ok, uint32_t tick);
    void drawPreroll();
    // 2.118: the next attempt's start, prepared during this one (ui/screens/PreparedStart.h):
    // « Recommencer » finds Nova there at once instead of « Préparation… » again.
    struct NextStart {
        PreparedStart::Kind kind = PreparedStart::Kind::Launched;
        fs::path file;  // the replay this attempt started from (the best it holds)
        float chrono = 0.0f, handoff = 0.0f;
        std::shared_ptr<ReplayData> replay;
    };
    NextStart nextStart_;                    // how this attempt started (its replay kept for the next)
    std::shared_ptr<PreparedStart> spare_;   // the next one's, being prepared or ready
    std::shared_ptr<PreparedStart> taken_;   // this one's, prepared before (its recorder joins it in onEnter)
    bool spareRefused_ = false;              // that replay no longer plays the same: not prepared again
    bool tookPrepared_ = false;              // this attempt's start was (startWasPrepared)
    bool counted_ = false;                   // this attempt counts (onEnter), for the statistics begun later
    /// The attempt's world, as every run builds it (offstage: the next attempt's, out of sight).
    std::unique_ptr<GameWorld> newWorld(bool offstage);
    float worldShake() const;
    float worldParticles() const;
    /// The start prepared before, if it is this one (`kind`, that replay, that moment): its world
    /// taken as this attempt's (ready, or its preparation going on here). False: prepared here.
    bool takePrepared(PreparedStart::Kind kind, const fs::path& file, float chrono, float handoff);
    bool spareWanted() const;
    /// A little of each frame towards the next attempt's start (update()).
    void prepareSpare();
    /// The player's statistics, from where they take Nova (2.118: after a start prepared).
    void beginPlayStats();
    // 2.117: the launched start (game/ghost/LaunchedStart.h): the replay holding the best of the
    // segment before, prepared as above up to 1 s before the checkpoint, then that second played
    // on screen by its own inputs (« DÉPART LANCÉ »), the player's ignored; or a standing start.
    std::unique_ptr<LaunchedStart> launch_;
    std::shared_ptr<ReplayData> launchReplay_;  // while it is prepared
    float launchHandoff_ = 0.0f;                // its chronometer at the checkpoint
    LaunchMissing standing_ = LaunchMissing::None;  // a standing start instead, and why
    bool launchDecided_ = false;
    float handedFor_ = -1.0f;                   // seconds since the hand-off (« À VOUS », briefly)
    bool launching() const { return launch_ && launch_->launching(); }
    /// The launched start of this training (its plan, the replay up to 1 s before the checkpoint).
    void startLaunched();
    /// A standing start at the training's checkpoint instead (`why`, said once the session knows its names).
    void startStanding(LaunchMissing why);
    /// « Pas encore de meilleur temps sur A → B : départ arrêté à B »… (empty: none).
    std::string standingNote() const;
    /// « DÉPART LANCÉ » and its countdown, then « À VOUS » (centred, measured; `b` its place).
    void drawLaunchBanner(const Rect& b);
    /// The end-of-attempt banner, or the launched start's, is shown (kept clear by the others).
    bool bannerShown() const { return segmentBanner_ > 0.0f || launching() || (handedFor_ >= 0.0f && handedFor_ < kHandedShown); }
    static constexpr float kHandedShown = 0.9f;
    float segmentBanner_ = 0.0f;
    float segmentTime_ = 0.0f;
    float segmentBest_ = -1.0f;
    bool entryMissed_ = false;  // 2.95: the range's entry was not seen (a fall beyond it): not counted
    int64_t runJumps_ = 0;
    bool wasGliding_ = false;  // the glider opens without a « powerUsed » event: counted here
    std::map<std::string, int64_t> runPowers_;
    std::vector<std::string> runCheckpoints_;  // checkpoint ids, in the order reached
    std::string raceKind_, raceLevelId_, raceHash_, raceTitle_;
    // Live spectating (2.36): this run streamed for the friends who may watch (display and
    // online only: the inputs and digests are the replay's, the simulation is not touched).
    void startSpectate();
    void endSpectate(const char* reason);
    unsigned spectateToken_ = 0;     // 0: not streamed
    size_t spectateChecks_ = 0;      // digests of the recorder already given
    // Keys of the powers (2.31): see refreshPowerKeys.
    void syncPowerKeys();
    PowerKeyMap powerKeys_;
    std::vector<std::string> powerKeyExtra_;
    int raceVersion_ = 0;
    /// 2.54: the player's statistics of this run (read only, game/records/PlayStats.h). Last
    /// member: gone before the world it listens to.
    std::unique_ptr<PlayStatsRecorder> playStats_;
};

}  // namespace cosmic
