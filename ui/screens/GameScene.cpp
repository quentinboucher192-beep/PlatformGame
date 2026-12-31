#include "game/outremonde/FormesMonde.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "ui/screens/GameScene.h"
#include "CosmicVersion.h"

#include "game/gameplay/EnemyArrowsDraw.h"

#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <ctime>
#include <cmath>
#include <cstdio>
#include <format>

#include "engine/core/FileUtil.h"
#include "engine/core/WorkerResult.h"
#include "engine/core/I18n.h"
#include "engine/core/Log.h"
#include "engine/core/DiagState.h"
#include "engine/core/Perf.h"
#include "engine/core/Tasks.h"
#include "game/GameServices.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/BossTraining.h"
#include "game/gameplay/InputReport.h"
#include "game/gameplay/entities/Entities.h"
#include "game/gameplay/RunCounters.h"
#include "game/ghost/SobPath.h"
#include "game/ghost/StartPosStore.h"
#include "game/levels/LevelAnalyzer.h"
#include "game/online/LevelFingerprint.h"
#include "game/records/PlayStats.h"
#include "ui/screens/BossStoryScene.h"
#include "ui/screens/DeviceLostUi.h"
#include "ui/screens/PauseScene.h"
#include "game/outremonde/Base.h"
#include "game/outremonde/ObjetsMonde.h"
#include "game/outremonde/Monde.h"
#include "game/outremonde/Partie.h"
#include "ui/screens/OutremondeBase.h"
#include "ui/screens/OutremondeNiche.h"
#include "ui/screens/OutremondeCoffre.h"
#include "ui/screens/OutremondeFilm.h"
#include "ui/screens/OutremondeScreens.h"
#include "ui/screens/PowerChoiceScene.h"
#include "ui/screens/ResultsScene.h"
#include "ui/screens/TutorialScenes.h"
#include "ui/widgets/Glyphs.h"
#include "ui/widgets/PowerLabels.h"
#include "game/tutorial/Tutorial.h"

namespace cosmic {

std::unique_ptr<Scene> makeGameScene(GameServices& g, const std::string& levelId, PlayOptions opt) {
    return std::make_unique<GameScene>(g, levelId, std::move(opt));
}

namespace {

/// 2.81: while an administrator replays the tutorial (PlayOptions::tutorialReplay), the music it plays is not
/// « heard » for the Collection's jukebox (nothing of the replay is kept): the audio's hook is set aside, then given
/// back when the last such run is gone.
struct QuietMusic {
    int depth = 0;
    std::function<void(const std::string&)> saved;
};
QuietMusic g_quietMusic;

/// « R / Vue : recommencer »: the quick restart's key and button as the player set them (2.93).
std::string restartHint(const InputManager& in) { return Glyphs::keyAndButton(in, Action::Restart) + " : recommencer"; }
}  // namespace

GameScene::GameScene(GameServices& g, std::string levelId, PlayOptions opt)
    : g_(g), levelId_(std::move(levelId)), opt_(std::move(opt)) {
    if (opt_.tutorial && opt_.tutorialReplay && g_quietMusic.depth++ == 0) {
        g_quietMusic.saved = std::move(g_.app.audio().onMusicStarted);
        g_.app.audio().onMusicStarted = nullptr;
    }
}

GameScene::~GameScene() {
    if (opt_.tutorial && opt_.tutorialReplay && --g_quietMusic.depth == 0) {
        g_.app.audio().onMusicStarted = std::move(g_quietMusic.saved);
        g_quietMusic.saved = nullptr;
    }
}

void GameScene::onEnter() {
    g_.keptGame.reset();  // 2.144: another game starts: the coop game kept for its rejoin window is freed (memory)
    PERF_SCOPE("Chargement du niveau");
    // 2.132: what the reports tell of this run (DiagState.h).
    diag::setContext("mode", opt_.tutorial         ? "tutorial"
                             : opt_.bossTraining   ? "boss_training"
                             : opt_.challenge      ? (opt_.challenge->practice ? "challenge_practice" : "challenge")
                             : opt_.training       ? "training"
                             : opt_.editorTest     ? "editor_test"
                             : opt_.trainingLaunchFrom ? "training_launch"
                                                                  : "solo");
    diag::setContext("sim_step", int64_t{0});
    ResourceManager& res = g_.app.resources();
    // 2.45: a challenge keeps the revision of the campaign level it was drawn on: played from
    // the file of that revision kept on this computer (bundled or downloaded) when another
    // revision is current.
    std::optional<LevelData> challengeRevision;
    if (!opt_.level && opt_.challenge && !opt_.challenge->challenge.community()) {
        const std::string& want = opt_.challenge->challenge.level.hash;
        const LevelFingerprint* fp = g_.online.fingerprints().get(g_.content, levelId_);
        if (!fp || fp->hash != want)
            if (auto file = g_.campaignRevisions.fileFor(g_.content, levelId_, want))
                if (auto j = FileUtil::loadJson(*file))
                    if ((challengeRevision = LevelData::fromJson(*j))) challengeRevisionHash_ = want;
    }
    if (opt_.level) {
        level_ = *opt_.level;
        levelId_ = level_.id;
        if (opt_.outremonde) outremondePrepare();
    } else if (challengeRevision) {
        level_ = std::move(*challengeRevision);
    } else if (auto lvl = g_.content.loadLevel(levelId_, &loadError_)) {
        level_ = *lvl;
    } else {
        loadFailed_ = true;
        Log::error("Cannot load level {}: {}", levelId_, loadError_);
        return;
    }
    perf::setLevel(levelId_);  // the reports tell where an action was slow
    workshop_ = !opt_.editorTest && g_.content.campaignPlanetOf(levelId_).empty();
    std::string root = opt_.assetRoot;
    if (root.empty())
        if (const LevelEntry* e = g_.content.level(levelId_)) root = Paths::toUtf8(e->assetRoot);
    if (!root.empty()) {
        res.pushMount(Paths::fromUtf8(root));
        mounted_ = true;
    }
    world_ = newWorld(false);
    applyCosmetics();
    // Boss training: set up with the world (start, hearts, powers, phase), marked as training.
    if (opt_.bossTraining) {
        if (!applyBossTraining(*world_, *opt_.bossTraining))
            Log::warn("Entraînement : boss {} introuvable dans {}", opt_.bossTraining->bossId, levelId_);
    } else if (opt_.spawn && !opt_.training) {
        world_->startAt(*opt_.spawn);  // a section training starts in startTraining (its replay the same way)
    }
    // Daily challenge: its rules right after the load (simulation 11), its own recording.
    if (opt_.challenge) startChallenge();
    // 2.48: a hardcore level played as a practice run (respawn where Nova fell, not ranked).
    if (opt_.practiceRespawn && level_.extreme && !opt_.challenge && !opt_.bossTraining) world_->setPracticeRespawn(true);
    // 2.64: the tutorial counts for nothing (no record, ranking, achievement, statistics, nothing
    // online); it is started: never offered again.
    if (opt_.tutorial) {
        world_->setTraining(true);
        // 2.81: an administrator's replay leaves the progression as it is.
        if (!opt_.tutorialReplay && g_.progression.tutorial != "finished" && g_.progression.tutorial != "skipped") {
            g_.progression.tutorial = "started";
            g_.progression.save();
        }
    }
    if (opt_.outremonde) outremondeStart();
    tutorialOrder_ = tutorial::levelCards(level_);
    // 2.51: « Invincible » (administrators): training runs only, never a run that counts.
    if (invincibleAllowed() && g_.settings.gameplay.adminInvincible) {
        world_->setTraining(true);
        world_->setInvincible(true);
    }
    // Keys of the powers (2.31): the level's key powers, and those a training or a challenge gives.
    if (opt_.bossTraining) powerKeyExtra_ = opt_.bossTraining->powers;
    if (opt_.challenge) powerKeyExtra_ = opt_.challenge->challenge.rules.powers;
    refreshPowerKeys();
    if (opt_.outremonde) outremondeKeysAvis();
    const bool counted = !world_->training();  // a training (or challenge) run records nothing
    // 2.95: an attempt from a StartPos starts once the level version is known (startFromStartPos);
    // 2.117: a launched start too (startLaunched).
    if (opt_.training && !opt_.trainingStartPos && !opt_.trainingLaunchFrom) startTraining();
    if (!opt_.trainingNote.empty()) world_->hint(opt_.trainingNote, 4.0f);
    if (const LevelRecord* rec = g_.records.get(levelId_); rec && !opt_.training && counted) {
        world_->setReferenceSplits(rec->bestSplits);
        recordSplits_ = rec->bestSplits;
    }
    {
        PERF_SCOPE("Préparation du rendu du niveau");
        renderer_.build(g_.app.renderer(), res, *world_);
    }
    Hud::warmUp(*world_);  // 2.60: where Nova and the bosses show (the HUD fades over them)
    // The route: the progress bar's (when shown) and, 2.113, the pause's « Parcours » (always).
    // Not in the Outremonde: a world to explore has no arrival (no bar, no « Parcours »), and the route's model of the
    // whole level weighs about 0.2 MB a room there (docs/OUTREMONDE_GRAND_MONDE.md).
    if (!opt_.outremonde) trackFuture_ = COSMIC_ASYNC([level = level_, &content = g_.content] { return buildProgressTrack(level, content); });
    if (!opt_.editorTest && !opt_.training && counted) {
        g_.records.registerAttempt(levelId_);
        if (!workshop_) {
            g_.progression.lastLevel = levelId_;
            g_.progression.lastPlanet = level_.planet;
        }
    }
    g_.app.input().consumePlayerInput();  // drop the menu's pending presses
    if (!g_.inputScript.empty()) script_.parse(g_.inputScript);
    // Cosmic Online: official levels and community levels played from their start can be
    // ranked; a player level finished in an editor test (from its start) can be published.
    if (!opt_.spawn && counted && !opt_.training) {
        bool community = !opt_.editorTest && !opt_.level && g_.online.communityInstall(levelId_) != nullptr;
        if (opt_.editorTest || community) {
            gameplayHash_ = fingerprintGameplay(g_.content, level_);
            attemptId_ = makeUuidV4();
            recorder_.begin(levelId_, gameplayHash_, attemptId_, world_->gameplaySeed());
            recordMode_ = community ? RecordMode::Community : RecordMode::EditorCompletion;
        } else if (!opt_.level) {
            if (const LevelFingerprint* fp = g_.online.fingerprints().get(g_.content, levelId_)) {
                fingerprint_ = *fp;
                attemptId_ = makeUuidV4();
                recorder_.begin(levelId_, fp->hash, attemptId_, world_->gameplaySeed());
                recordMode_ = RecordMode::Official;
            }
        }
        if (recordMode_ == RecordMode::None && !opt_.level) {
            // Any other level played from its start: recorded for the ghosts only.
            gameplayHash_ = fingerprintGameplay(g_.content, level_);
            attemptId_ = makeUuidV4();
            recorder_.begin(levelId_, gameplayHash_, attemptId_, world_->gameplaySeed());
            recordMode_ = RecordMode::Local;
        }
        if (level_.extreme && level_.oneLife() && (recordMode_ == RecordMode::Official || recordMode_ == RecordMode::Community)) {
            raceTitle_ = level_.name;
            if (recordMode_ == RecordMode::Official) {
                raceKind_ = "official";
                raceLevelId_ = levelId_;
                raceHash_ = fingerprint_->hash;
            } else if (const Json* c = g_.online.communityInstall(levelId_)) {
                raceKind_ = "community";
                raceLevelId_ = jstr(*c, "id");
                raceVersion_ = jget<int>(*c, "version", 0);
                if (!jstr(*c, "title").empty()) raceTitle_ = jstr(*c, "title");
            }
            // The route is the one declared online (same computation), off the main thread.
            race_.begin(buildRaceLayout(level_, g_.content, false));
            raceRouteFuture_ = COSMIC_ASYNC([level = level_, &content = g_.content] { return raceRoute(intendedRoute(level, content)); });
        }
    }
    world_->eventObserver = [this](const std::string& src, const std::string& trig) {
        if (recordMode_ != RecordMode::None) recorder_.onWorldEvent(src, trig);
        if (preroll_) return;
        if (opt_.outremonde) outremondeEvent(src, trig);  // 2.95: the replay played up to a StartPos is the attempt's start, nothing of the run
        bossFights_.onWorldEvent(src, trig);
        if (ended_) return;
        if (trig == "jump" && src == "player") ++runJumps_;
        else if (trig == "powerUsed") ++runPowers_[src];
        else if (trig == "checkpoint") {
            runCheckpoints_.push_back(src);
            // 2.91: on the chronometer of its split (exact), for the personal Sum of Best.
            const auto& splits = world_->timer().splits();
            session_.onCheckpoint(src, splits.empty() ? world_->timer().elapsed() : splits.back());
        }
    };
    // Ghost Racing: the hash of this exact version of the level (the one its replays carry).
    if (!opt_.editorTest && !opt_.level && counted) {
        if (recordMode_ == RecordMode::Official && fingerprint_) ghostHash_ = fingerprint_->hash;
        else if (!gameplayHash_.empty()) ghostHash_ = gameplayHash_;
        else if (const LevelFingerprint* fp = g_.online.fingerprints().get(g_.content, levelId_)) ghostHash_ = fp->hash;
        else ghostHash_ = fingerprintGameplay(g_.content, level_);
        if (opt_.training && opt_.trainingStartPos) startFromStartPos();  // 2.95: its level version known
        else if (opt_.training && opt_.trainingLaunchFrom) startLaunched();  // 2.117
        startGhosts();
    }
    if (opt_.training && opt_.trainingStartPos && !sobStart_) {
        // No level version (an « Invincible » training): the training's own start.
        opt_.trainingStartPos.reset();
        opt_.trainingStartPosId = 0;
        if (opt_.trainingLaunchFrom) startStanding(LaunchMissing::Unavailable);
        else startTraining();
    }
    // 2.117: no level version (an « Invincible » training: its run is not the replay's): standing start.
    if (opt_.training && opt_.trainingLaunchFrom && !opt_.trainingStartPos && !launchDecided_) startStanding(LaunchMissing::Unavailable);
    // 2.60.3: a section training is recorded for this computer only (never sent, never ranked):
    // its best attempt keeps its replay, which plays the segment again exactly (« Regarder »).
    if (opt_.training && counted && !ghostHash_.empty() && !opt_.editorTest && !opt_.level) {
        attemptId_ = makeUuidV4();
        recorder_.begin(levelId_, ghostHash_, attemptId_, world_->gameplaySeed());
        recordMode_ = RecordMode::Training;
    }
    {
        // 2.91: what this attempt gives the personal Sum of Best (a run from the level's start, a
        // section training, an enchaînement, an attempt from a StartPos), and training's marks.
        TrainingSession::Setup ss;
        if (!ghostHash_.empty()) {
            ss.levelKey = GhostStore::levelKey(levelId_, ghostHash_);
        } else if (opt_.training && !opt_.editorTest && !opt_.level) {
            // 2.95: a training that counts nothing (« Invincible », administrators) keeps its StartPos and
            // measure points all the same: before, without a level version, F5 to F8 did nothing at all.
            const LevelFingerprint* fp = g_.online.fingerprints().get(g_.content, levelId_);
            ss.levelKey = GhostStore::levelKey(levelId_, fp ? fp->hash : fingerprintGameplay(g_.content, level_));
        }
        ss.training = opt_.training;
        ss.counts = counted && !ss.levelKey.empty() && !opt_.editorTest && !opt_.level && !opt_.challenge && !opt_.bossTraining && !opt_.tutorial &&
                    !world_->practiceRespawn() && (opt_.training || !opt_.spawn);
        ss.from = opt_.trainingCheckpoint;
        ss.to = opt_.trainingEnd;
        ss.startPosId = opt_.trainingStartPos ? opt_.trainingStartPosId : 0;
        if (opt_.training) ss.start = trainingStart();
        ss.launched = opt_.training && !opt_.trainingStartPos && launchReplay_ != nullptr;  // 2.117 (2.146.2: its first segment counts)
        static std::map<std::string, int> attempts;  // this session's attempts, per range (« ESSAI n »)
        if (opt_.training) ss.attempt = ++attempts[ss.levelKey + "|" + ss.from + "|" + ss.to];
        session_.begin(g_, level_, std::move(ss));
    }
    // 2.117: a standing start instead of the launched one: said (its names known now).
    if (standing_ != LaunchMissing::None) world_->hint(standingNote(), 4.5f);
    startSpectate();
    counted_ = counted;
    opt_.preparedStart.reset();  // 2.118: taken (startLaunched, startFromStartPos) or not this start: never kept
    if (taken_) {
        // 2.118: prepared during the attempt before: its steps are this attempt's first ones.
        if (recordMode_ == RecordMode::Training && taken_->recorder.active()) {
            recorder_ = std::move(taken_->recorder);
            attemptId_ = taken_->attemptId;
        } else if (recordMode_ == RecordMode::Training) {
            recorder_.abort();  // never a replay without its start (not prepared that way: never so)
            recordMode_ = RecordMode::None;
        }
        const bool ready = taken_->ready();
        const uint32_t tick = taken_->tick;
        taken_.reset();
        if (ready) {
            finishPreroll(true, tick);  // Nova is there at once
            return;
        }
    }
    // 2.118: a start being prepared (a StartPos, a launched start): the statistics from where the
    // player takes Nova (finishPreroll), never the replay played up to there.
    if (!preroll_) beginPlayStats();
}

void GameScene::beginPlayStats() {
    // 2.54: the player's statistics (they read the run, never change it); a classic campaign level
    // from its start counts its segments too.
    // 2.191: none in the Outremonde (a training world that is no training: its hours would be counted as one).
    if (opt_.tutorial || opt_.outremonde || playStats_ || !world_) return;
    const bool counted = counted_;
    playStats_ = g_.playStats.beginRun(
        *world_, PlayStatsRun{levelId_, &level_, opt_.editorTest, opt_.training,
                              counted && !opt_.training && !workshop_ && !opt_.spawn && !opt_.level && !level_.extreme, ghostHash_,
                              // 2.60.3: a section training of such a level: its segment's time joins the Sum of Best.
                              counted && opt_.training && !workshop_ && !opt_.level && !level_.extreme && !ghostHash_.empty()},
        g_.content);
}

std::unique_ptr<GameWorld> GameScene::newWorld(bool offstage) {
    // The attempt's world, as every run builds it (and a replay plays it); 2.118: the next
    // attempt's start prepared during this one is built here too, out of sight (setOffstage).
    ResourceManager& res = g_.app.resources();
    WorldServices ws{res, g_.app.audio(), g_.content, &g_.app.input(), worldShake(), worldParticles()};
    auto w = std::make_unique<GameWorld>(ws, WorldMode::Play);
    if (offstage) w->setOffstage(true);  // before its load: its music and ambience never heard
    // 2.24: each power slot has its key (Paramètres › Clavier / souris, Manette).
    w->setKeysPerSlot(true);
    w->load(level_);
    // 2.172: the relics already brought to the exit, shown see-through (display only, as Mario's star coins).
    if (const LevelRecord* rec = g_.records.get(levelId_)) w->setKnownRelics(rec->relicsFound);
    // Same randomness for every player of this level (and in its replays).
    w->seedGameplay(levelSeed(levelId_));
    return w;
}

float GameScene::worldShake() const { return g_.settings.graphics.screenShake; }

float GameScene::worldParticles() const {
    return g_.settings.graphics.particleQuality == 0 ? 0.4f : g_.settings.graphics.particleQuality == 1 ? 0.7f : 1.0f;
}

void GameScene::startSpectate() {
    // A run of a campaign level, of an installed community level or of a challenge, from its
    // start: never an editor test, a training, a boss training or a level given as data.
    if (opt_.editorTest || opt_.training || opt_.bossTraining || opt_.spawn || opt_.level || !recorder_.active() || !world_) return;
    SpectateHeader h;
    if (recordMode_ == RecordMode::Challenge && opt_.challenge) {
        const DailyChallenge& c = opt_.challenge->challenge;
        if (!challengeSendable_) return;  // another version of the level: a friend could not follow
        h.levelSource = c.level.source;
        h.levelId = c.level.levelId;
        h.levelVersion = c.level.version;
        h.levelHash = challengeHash_;
        h.challengeId = c.id;
    } else if (recordMode_ == RecordMode::Official && fingerprint_) {
        h.levelSource = "campaign";
        h.levelId = levelId_;
        h.levelVersion = fingerprint_->version;
        h.levelHash = fingerprint_->hash;
    } else if (const Json* c = g_.online.communityInstall(levelId_); recordMode_ == RecordMode::Community && c) {
        h.levelSource = "community";
        h.levelId = jstr(*c, "id");
        h.levelVersion = jget<int>(*c, "version", 0);
        h.levelHash = gameplayHash_;
    } else {
        return;
    }
    h.runId = makeUuidV4();  // its own id (never the attempt's, sent with a record)
    h.seed = world_->gameplaySeed();
    h.keysPerSlot = world_->keysPerSlot();
    h.simVersion = kSimulationVersion;
    h.gameVersion = COSMIC_VERSION_STRING;
    spectateToken_ = g_.spectate.begin(std::move(h));
    spectateChecks_ = 0;
}

void GameScene::endSpectate(const char* reason) {
    if (!spectateToken_) return;
    g_.spectate.end(spectateToken_, reason);
    spectateToken_ = 0;
}

void GameScene::startChallenge() {
    const DailyChallenge& c = opt_.challenge->challenge;
    world_->setChallenge(c.rules);
    hud_.setChallengeTiers(static_cast<float>(c.silverMs) / 1000.0f, static_cast<float>(c.goldMs) / 1000.0f, c.goldNoDamage, c.finishObjective);
    // The level as installed: its fingerprint goes with the run (the server compares it with
    // the challenge's); the replay is written in version 4 (the rules after the digests).
    if (!challengeRevisionHash_.empty()) {
        challengeHash_ = challengeRevisionHash_;  // the challenge's revision, checked by fileFor
    } else if (!c.community()) {
        if (const LevelFingerprint* fp = g_.online.fingerprints().get(g_.content, levelId_)) challengeHash_ = fp->hash;
    } else {
        challengeHash_ = fingerprintGameplay(g_.content, level_);
    }
    if (challengeHash_.empty()) challengeHash_ = fingerprintGameplay(g_.content, level_);
    challengeSendable_ = challengeHash_ == c.level.hash;
    Log::info("Défi {}{} : niveau {} (empreinte {}{})", c.id, opt_.challenge->practice ? " (hors classement)" : "", levelId_, challengeHash_,
              challengeSendable_ ? ", celle du défi" : ", attendue " + c.level.hash);
    attemptId_ = makeUuidV4();
    recorder_.begin(levelId_, challengeHash_, attemptId_, world_->gameplaySeed());
    recordMode_ = RecordMode::Challenge;
    // « Plus loin » (2.34): the route of the level (the one declared online, same
    // computation), off the main thread; practice runs rank nothing.
    if (c.progressAvailable && !opt_.challenge->practice) {
        challengeTrack_.begin(buildRaceLayout(level_, g_.content, false));
        challengeRouteFuture_ = COSMIC_ASYNC([level = level_, &content = g_.content] { return raceRoute(intendedRoute(level, content)); });
    }
    // The ghosts chosen before the start (mine, the first of the day): display only.
    if (opt_.ghostsChosen && !opt_.ghosts.empty()) {
        ghostHash_ = challengeHash_;
        ghostRun_.setSuitSheet([this](const GhostMeta& m) -> TexturePtr {
            return g_.suitSheet(m.mine() ? g_.cosmeticLook("suit") : g_.cosmetics.lookOr("suit", m.suit));
        });
        ghostRun_.setTrailLook([this](const GhostMeta& m) { return m.mine() ? g_.cosmeticLook("trail") : g_.cosmetics.lookOr("trail", m.trail); });
        ghostRun_.begin(opt_.ghosts, level_, g_.content, ghostHash_, g_.settings.ghosts, false);
        // 2.113: « Afficher les fantômes » (saved) decides, ghosts chosen or not (they used to show anyway).
        ghostRun_.setVisible(g_.settings.ghosts.enabled);
        if (!g_.settings.ghosts.enabled) ghostsHiddenHint_ = true;
    }
}

void GameScene::finishChallenge(bool completed) {
    ended_ = true;
    const DailyChallenge& c = opt_.challenge->challenge;
    ChallengeEndData d;
    d.challenge = c;
    d.practice = opt_.challenge->practice;
    d.completed = completed;
    d.failReason = world_->failReason();
    const RunStats& s = world_->stats();
    float time = world_->timer().elapsed();
    d.timeMs = static_cast<int64_t>(std::llround(static_cast<double>(time) * 1000.0));
    d.deaths = s.deaths;
    d.damageTaken = s.damageTaken;
    // « Plus loin »: a fall ends the attempt (already decided at the first death without
    // checkpoints); a finished run counts 100 by itself.
    if (!completed && !d.practice) takeChallengeAttempt(false);
    if (!completed && attemptReport_) {
        d.attempt = attemptReport_;
        d.attemptId = attemptId_;  // its sending state, followed live
    }
    if (completed && recorder_.active()) {
        recorder_.finish(*world_, time);
        lastReplay_ = std::make_shared<ReplayData>(recorder_.take());
        if (!g_.saveReplayPath.empty()) {
            auto bytes = lastReplay_->encode();
            if (FileUtil::writeBinary(Paths::fromUtf8(g_.saveReplayPath), bytes))
                Log::info("Replay enregistré : {} ({} octets)", g_.saveReplayPath, bytes.size());
        }
    } else {
        recorder_.abort();
    }
    if (completed) {
        d.tier = c.tierFor(d.timeMs, d.damageTaken);
        ghostRun_.finish(time);
        // The challenge: kept here (best time, its replay) and sent when it can be (« hors
        // délai » once it is over). Practice keeps nothing.
        if (!d.practice) {
            d.attemptId = attemptId_;
            std::string whyNot = challengeSendable_ ? std::string() : "Votre version du niveau diffère de celle du défi : temps gardé sur ce PC.";
            d.report = g_.challenges.recordRun(c, d.timeMs, d.deaths, d.damageTaken, challengeHash_, attemptId_, lastReplay_.get(), challengeSendable_, whyNot);
        }
        std::string victory = g_.app.resources().soundPath("music/victory.ogg");
        if (!victory.empty()) g_.app.audio().playSound(victory, 0.9f, 1.0f, 0.0f, AudioBus::Music);
    }
    d.streak = g_.challenges.streak(c.kind);
    d.replay = lastReplay_;
    g_.app.pushScene(makeChallengeEnd(g_, *this, std::move(d)));
}

void GameScene::takeChallengeAttempt(bool firstLife) {
    if (attemptDone_ || !challengeTrack_.active() || !recorder_.active() || !world_ || !opt_.challenge || opt_.challenge->practice) return;
    attemptDone_ = true;
    const DailyChallenge& c = opt_.challenge->challenge;
    const RaceProgress& p = challengeTrack_.progress();
    const float time = world_->timer().elapsed();
    // Its replay up to now: the first life is copied (the run goes on), else it ends here.
    ReplayData replay;
    if (firstLife) {
        ReplayRecorder copy = recorder_;
        copy.finishAttempt(*world_, time);
        replay = copy.take();
    } else {
        recorder_.finishAttempt(*world_, time);
        replay = recorder_.take();
    }
    std::vector<int> bosses;
    for (float b : p.bossRemoved) bosses.push_back(static_cast<int>(std::clamp(std::lround(b * 1000.0f), 0L, 1000L)));
    std::string whyNot = challengeSendable_ ? std::string() : "Votre version du niveau diffère de celle du défi : essai gardé sur ce PC.";
    attemptReport_ = g_.challenges.recordAttempt(c, raceScore(challengeTrack_.layout(), p), static_cast<int64_t>(std::llround(static_cast<double>(time) * 1000.0)),
                                                 std::move(bosses), p.wavesDone, challengeHash_, attemptId_, &replay, challengeSendable_, whyNot);
    Log::info("Défi {} : essai à {:.1f} %{}", c.id, attemptReport_->progress, attemptReport_->newBest ? " (nouveau record de progression)" : "");
    // Without checkpoints the run goes on after the first life: said on screen.
    if (firstLife && attemptReport_->newBest) {
        char pct[32];
        std::snprintf(pct, sizeof pct, "%.1f", attemptReport_->progress);
        std::string s = pct;
        std::replace(s.begin(), s.end(), '.', ',');
        world_->hint("Nouveau record de progression : " + s + " %", 3.0f);
    }
}

void GameScene::drawChallengeBanner() {
    // Always: what this run is, at the bottom left.
    UIContext& ui = g_.ui;
    const DailyChallenge& c = opt_.challenge->challenge;
    const ChallengeRules& r = c.rules;
    std::string tag = opt_.challenge->practice      ? "DÉFI HORS CLASSEMENT"
                      : g_.challenges.ended(c)      ? "DÉFI HORS DÉLAI"
                      : c.kind == ChallengeKind::Weekly  ? "DÉFI DE LA SEMAINE"
                      : c.kind == ChallengeKind::Monthly ? "DÉFI DU MOIS"
                                                         : "DÉFI DU JOUR";
    if (c.finishObjective) tag += " · finir le niveau";
    tag += " · " + std::to_string(r.hearts) + (r.hearts > 1 ? " cœurs" : " cœur");
    if (!r.checkpoints) tag += " · sans points de passage";
    tag += " · " + restartHint(g_.app.input());
    ui.label(ui.elide(tag, FontFace::Bold, 15, ui.screenW() * 0.5f), {ui.s(24), ui.screenH() - ui.s(28)}, 15,
             opt_.challenge->practice ? ui.theme().warm : ui.theme().accent, Align::Left, FontFace::Bold, VAlign::Middle);
}

void GameScene::startGhosts() {
    const GhostSettings& gs = g_.settings.ghosts;
    std::vector<GhostEntry> local = g_.ghosts.localGhosts(levelId_);
    const GhostEntry* pb = nullptr;
    for (const GhostEntry& e : local)
        if (e.meta.source == "pb" && e.meta.levelHash == ghostHash_) pb = &e;
    if (pb) pbGhostMs_ = pb->meta.timeMs;
    // 2.91: the ONE personal Sum of Best of this level version (every source together).
    const std::string key = GhostStore::levelKey(levelId_, ghostHash_);
    sobAtStart_ = g_.bests.sob(key);
    std::vector<GhostEntry> choices;
    if (opt_.ghostsChosen) choices = opt_.ghosts;
    else if (gs.enabled && gs.personalByDefault && pb) choices.push_back(*pb);
    // 2.91: a training races the replay of the best time of its range too (an enchaînement's
    // record, a segment's best: « Fantôme » of the training screen), whatever it comes from.
    if (opt_.training && opt_.trainingBestGhost && !opt_.trainingStartPos)
        if (const PersonalBests::Record* rec = g_.bests.record(key, opt_.trainingCheckpoint, opt_.trainingEnd); rec && rec->replay.has()) {
            const fs::path file = g_.bests.replayPath(key, rec->replay.file);
            std::error_code ec;
            if (!file.empty() && fs::is_regular_file(file, ec)) {
                GhostEntry best;
                best.file = file;
                best.meta.source = "range";  // one of mine (its colour), named by its label
                // An enchaînement: more than one segment of the route between its ends.
                bool chain = false;
                if (auto route = g_.bests.route(key)) {
                    const int n = static_cast<int>(route->size());
                    auto at = [&](const std::string& id, int none) {
                        auto it = std::find(route->begin(), route->end(), id);
                        return id.empty() ? none : it == route->end() ? -1 : static_cast<int>(it - route->begin()) + 1;
                    };
                    const int a = at(opt_.trainingCheckpoint, 0), b = at(opt_.trainingEnd, n + 1);
                    chain = a >= 0 && b > a + 1;
                }
                best.meta.label = chain ? "Meilleur enchaînement" : "Meilleur segment";
                best.meta.levelId = levelId_;
                best.meta.levelHash = ghostHash_;
                best.meta.date = rec->date;
                choices.insert(choices.begin(), std::move(best));
            }
        }
    if (choices.empty()) return;
    // Each ghost wears its player's suit (2.23): mine the one equipped now, the others the one
    // their leaderboard entry gave (a look this game knows — a suit created on Cosmic Online
    // drawn from its colours — else the normal sheet).
    ghostRun_.setSuitSheet([this](const GhostMeta& m) -> TexturePtr {
        return g_.suitSheet(m.mine() ? g_.cosmeticLook("suit") : g_.cosmetics.lookOr("suit", m.suit));
    });
    // 2.59: and leaves its player's trail (mine: the one equipped now).
    ghostRun_.setTrailLook([this](const GhostMeta& m) { return m.mine() ? g_.cosmeticLook("trail") : g_.cosmetics.lookOr("trail", m.trail); });
    ghostRun_.begin(std::move(choices), level_, g_.content, ghostHash_, gs, opt_.training);
    // The ghosts start where they passed the attempt's start (its checkpoint; 2.95: from a StartPos,
    // the start of the replay played up to it, whose chronometer the attempt goes on with; 2.117: a
    // launched start, its checkpoint: they cross it with Nova, at the hand-off).
    const LevelObject* cp = nullptr;
    for (const LevelObject& o : level_.objects)
        if (o.type == "checkpoint" && o.id == opt_.trainingCheckpoint) cp = &o;
    if (opt_.training && launchReplay_ && cp) {
        ghostRun_.setTrainingFrom(cp->rect.bottomCenter());
    } else if (opt_.training && sobStart_) {
        if (sobSetup_.hasSpawn) ghostRun_.setTrainingFrom(sobSetup_.spawn);
    } else if (opt_.training && opt_.spawn) {
        ghostRun_.setTrainingFrom(*opt_.spawn);
    }
    if (pb) {
        // 2.91: the gold segments compare with the ONE Sum of Best (each segment of the route).
        std::vector<float> golds;
        for (const PersonalBests::Segment& s : g_.bests.segments(key)) golds.push_back(s.best());
        ghostRun_.setPersonal(std::move(golds), pb->meta.splits, static_cast<float>(pb->meta.timeMs) / 1000.0f);
    }
    ghostRun_.setSumOfBest(sobAtStart_);
    // 2.113: the saved choice « Afficher les fantômes » decides in every mode. The ghosts chosen before the start
    // (the ghosts' screen, a training's « Fantôme », an enchaînement) used to show whatever it said: unticked in the
    // pause, they were back at the next attempt. Hidden, the run says so once it is in play (G to show them).
    ghostRun_.setVisible(gs.enabled);
    if (!gs.enabled) ghostsHiddenHint_ = true;
}

bool GameScene::addRunCounters(AchievementStats& a, bool completed, int64_t& uses) const {
    // The world's counters (kills, by family too, deaths, collectibles, powers carried): none for a training.
    if (!noteRunCounters(a, *world_, completed)) return false;
    a.add("jumps", runJumps_);
    uses = 0;
    for (const auto& [id, n] : runPowers_) {
        if (!g_.content.power(id)) continue;  // only the player's powers
        a.powerUses[id] += n;
        a.insert("powers_used", id);
        uses += n;
    }
    a.add("power_uses", uses);
    if (level_.extreme && !opt_.spawn) a.add("extreme_attempts");
    return true;
}

AchievementStats GameScene::liveAchievementStats() const {
    AchievementStats a = g_.achievements.stats();
    if (statsNoted_ || !world_ || opt_.editorTest || loadFailed_ || opt_.training) return a;
    int64_t uses = 0;
    addRunCounters(a, false, uses);  // as the run would count if it were left now
    return a;
}

void GameScene::noteAchievementStats(bool completed, const RecordUpdate* upd) {
    if (statsNoted_ || !world_ || opt_.editorTest || loadFailed_) return;
    statsNoted_ = true;
    // Section training (its powers may be chosen): never counted for the achievements.
    if (opt_.training) return;
    AchievementStats& a = g_.achievements.stats();
    const RunStats& s = world_->stats();
    int64_t uses = 0;
    if (!addRunCounters(a, completed, uses)) return;
    if (completed) {
        // Level achievements: a campaign level played from its start.
        if (!workshop_ && !opt_.level && !opt_.spawn && !opt_.training) {
            if (s.deaths == 0) a.insert("no_death_levels", levelId_);
            if (s.damageTaken == 0) a.insert("no_damage_levels", levelId_);
            if (s.powersUsed.empty() && uses == 0) a.insert("no_power_levels", levelId_);
            if (s.totalEnemies > 0 && s.kills >= s.totalEnemies) a.insert("cleared_levels", levelId_);
            if (s.totalCollectibles() > 0 && s.collectibles() >= s.totalCollectibles()) a.insert("full_collect_levels", levelId_);
            if (s.totalSecrets > 0 && s.secrets >= s.totalSecrets) a.insert("all_secrets_levels", levelId_);
        }
        if (const Json* c = g_.online.communityInstall(levelId_)) a.insert("community_levels", jstr(*c, "id"));
        if (level_.extreme && !opt_.spawn) a.add("extreme_finished");
        if (upd && upd->newBestTime && upd->previousBestTime > 0.0f) a.add("pb_improved");
        // Ghost Racing.
        const GhostRace& gr = ghostRun_.race();
        if (!gr.empty() && gr.finished()) {
            a.add("ghost_races");
            if (gr.size() >= 3) a.add("ghost_pack_races");
            for (const auto& sr : gr.splits()) a.add("gold_segments", sr.goldSegment ? 1 : 0);
            bool photo = false, world = false;
            for (int i = 0; i < gr.size(); ++i) {
                const GhostRace::Racer& g = gr.racer(i);
                const std::string& src = g.meta.source;
                world = world || src == "world";
                if (!g.hasLiveDelta || !g.sameVersion) continue;
                photo = photo || std::abs(g.liveDelta) < 0.1f;
                if (g.liveDelta >= 0.0f) continue;
                if (src == "pb") a.add("pb_ghost_wins");
                else if (src == "world") a.add("world_ghost_wins");
                else if (src == "friend") a.add("friend_ghost_wins");
            }
            if (world) a.add("world_ghost_races");
            if (photo) a.add("photo_finish");
        }
    }
    g_.checkAchievements();
    g_.achievements.save();
}

void GameScene::saveGhosts(const RunResult& r) {
    if (!lastReplay_ || ghostHash_.empty() || lastReplay_->levelHash != ghostHash_) return;
    GhostMeta m;
    m.source = "last";
    m.label = g_.online.loggedIn() && !g_.online.username().empty() ? g_.online.username() : "Moi";
    m.playerId = g_.online.loggedIn() ? g_.online.playerId() : std::string{};
    m.levelId = levelId_;
    m.levelHash = ghostHash_;
    m.timeMs = static_cast<int64_t>(std::llround(static_cast<double>(r.time) * 1000.0));
    m.date = r.date;
    m.splits = r.splits;
    m.community = recordMode_ == RecordMode::Community;
    m.gameVersion = COSMIC_VERSION_STRING;
    if (fingerprint_) m.levelVersion = fingerprint_->version;
    bool newBest = pbGhostMs_ <= 0 || m.timeMs < pbGhostMs_;
    g_.ghosts.recordRun(*lastReplay_, m, newBest);
    // 2.91: its segments join the ONE personal Sum of Best at the end of finishRun (commitBests).
}

std::string GameScene::levelKey() const {
    // 2.95: a training that counts nothing has its level version too (its StartPos, its measure points).
    return ghostHash_.empty() ? session_.setup().levelKey : GhostStore::levelKey(levelId_, ghostHash_);
}

std::vector<uint8_t> GameScene::attemptReplay() const {
    // A copy, finished where the attempt is now (the recording itself goes on unchanged).
    if (!recorder_.active() || !world_ || recorder_.data().frames.empty()) return {};
    ReplayRecorder copy = recorder_;
    copy.finish(*world_, world_->timer().elapsed());
    ReplayData d = copy.take();
    return d.exact() ? d.encode() : std::vector<uint8_t>{};
}

PersonalBests::Added GameScene::commitBests(float exitTime, const std::vector<uint8_t>* replay) {
    if (session_.committed() || !world_) return {};
    return session_.commit(exitTime, replay);
}

void GameScene::noteRunSegments() {
    // 2.95: a run's segments, timed as the personal Sum of Best counts them (from their first
    // entry: a respawn never starts one), are the statistics' segment times (a classic level from
    // its start; the recorder keeps only those). A training notes its range at its end.
    for (const auto& [range, seconds] : session_.takeSegments())
        if (playStats_ && !opt_.training) playStats_->noteSegment(range.first, range.second, seconds);
}

void GameScene::startFromStartPos() {
    // 2.95: the replay that holds the best of the StartPos's segment now, and its moment nearest to
    // it; that replay's start, then its inputs up to there (stepPreroll). Not on the SOB path (any
    // more): the training's own start, said so — never a state made up.
    const std::string key = levelKey();
    const StartPosEntry* e = key.empty() ? nullptr : g_.startPositions.find(key, opt_.trainingStartPosId);
    const PersonalBests::Record* rec = e && e->onPath ? g_.bests.record(key, e->from, e->to) : nullptr;
    std::shared_ptr<ReplayData> replay;
    std::optional<SobAnchor> anchor;
    if (rec && rec->replay.has())
        if (auto bytes = FileUtil::readBinary(g_.bests.replayPath(key, rec->replay.file)))
            if (auto d = ReplayData::decode(*bytes)) {
                replay = std::make_shared<ReplayData>(std::move(*d));
                anchor = sobAnchor(*replay, rec->replay, e->state.feet);
            }
    if (!anchor) {
        const int rank = e ? g_.startPositions.rank(key, e->id) : -1;
        world_->hint(rank >= 0 ? "SP " + std::to_string(rank + 1) + " à replacer sur le tracé de la SOB : départ de l'entraînement"
                               : std::string("Startpos introuvable : départ de l'entraînement"),
                     4.0f);
        if (!key.empty()) {
            g_.startPositions.setActive(key, 0);
            g_.startPositions.save();
        }
        opt_.trainingStartPos.reset();
        opt_.trainingStartPosId = 0;
        startTraining();
        return;
    }
    sobStart_ = true;
    sobSetup_ = rec->replay.fromLevelStart ? SectionTrainingStart{} : rec->replay.setup;
    const fs::path file = g_.bests.replayPath(key, rec->replay.file);
    // 2.118: prepared during the attempt before (the same StartPos, the same replay, the same moment).
    if (takePrepared(PreparedStart::Kind::StartPos, file, anchor->chrono, 0.0f)) return;
    nextStart_ = {PreparedStart::Kind::StartPos, file, anchor->chrono, 0.0f, replay};
    world_->silent = true;
    const SectionTrainingStart setup = sobSetup_;
    preroll_ = std::make_unique<SobPreroll>(std::move(replay), *world_, [setup](GameWorld& w) { applySectionTraining(w, setup); }, anchor->chrono);
}

void GameScene::startLaunched() {
    // 2.117: the replay that holds the best of the segment before the range (the player's Sum of
    // Best), played quietly from its own start up to 1 s before it crossed the range's checkpoint
    // (stepPreroll); then that second on screen, by its own inputs (fixedUpdate). Without it: a
    // standing start at the checkpoint, said — never a state made up.
    launchDecided_ = true;
    LaunchMissing why = LaunchMissing::None;
    const auto plan = planLaunchedStart(g_.bests, levelKey(), *opt_.trainingLaunchFrom, opt_.trainingCheckpoint, &why);
    // 2.118: prepared during the attempt before (the same replay up to the same moment): taken as it is.
    if (plan && opt_.preparedStart && opt_.preparedStart->replay &&
        takePrepared(PreparedStart::Kind::Launched, plan->file, plan->chrono, plan->handoff)) {
        sobStart_ = true;
        sobSetup_ = plan->replay.fromLevelStart ? SectionTrainingStart{} : plan->replay.setup;
        launchHandoff_ = plan->handoff;
        launchReplay_ = nextStart_.replay;
        return;
    }
    std::shared_ptr<ReplayData> replay = plan ? readLaunchReplay(*plan) : nullptr;
    if (!replay) {
        startStanding(plan ? LaunchMissing::NotPlayable : why);
        return;
    }
    sobStart_ = true;  // the attempt starts as that replay does (its setup), its chronometer goes on
    sobSetup_ = plan->replay.fromLevelStart ? SectionTrainingStart{} : plan->replay.setup;
    launchHandoff_ = plan->handoff;
    launchReplay_ = replay;
    nextStart_ = {PreparedStart::Kind::Launched, plan->file, plan->chrono, plan->handoff, replay};
    world_->silent = true;
    const SectionTrainingStart setup = sobSetup_;
    preroll_ = std::make_unique<SobPreroll>(std::move(replay), *world_, [setup](GameWorld& w) { applySectionTraining(w, setup); }, plan->chrono);
}

void GameScene::startStanding(LaunchMissing why) {
    // At the checkpoint, standing, with the training's powers (its respawn there): trainingStart().
    launchDecided_ = true;
    standing_ = why == LaunchMissing::None ? LaunchMissing::NoBest : why;
    startTraining();
}

std::string GameScene::standingNote() const {
    if (standing_ == LaunchMissing::None || !opt_.trainingLaunchFrom) return {};
    const std::string a = session_.pointName(*opt_.trainingLaunchFrom, true), b = session_.pointName(opt_.trainingCheckpoint, false);
    switch (standing_) {
        case LaunchMissing::NoBest: return "Pas encore de meilleur temps sur " + a + " → " + b + " : départ arrêté à " + b;
        case LaunchMissing::NoReplay: return "Le meilleur de " + a + " → " + b + " n'a pas de replay : départ arrêté à " + b;
        case LaunchMissing::NotPlayable: return "Le meilleur de " + a + " → " + b + " ne se rejoue plus : départ arrêté à " + b;
        case LaunchMissing::Unavailable: return "Invincible : pas de départ lancé, départ arrêté à " + b;
        default: return "Départ arrêté à " + b;
    }
}

void GameScene::stepPreroll() {
    // A few milliseconds of it per frame (the screen keeps its pace), each step recorded as the
    // attempt's own (its replay plays it again exactly, from the same start).
    const uint64_t t0 = SDL_GetPerformanceCounter(), freq = std::max<uint64_t>(1, SDL_GetPerformanceFrequency());
    auto record = [this](const InputFrame& f) {
        if (!recorder_.active()) return;
        recorder_.recordInput(f);
        recorder_.tick(*world_);
    };
    // 2.118: 12 ms of each frame (6 before): only this screen is drawn meanwhile.
    while (!preroll_->advance(30, record))
        if ((SDL_GetPerformanceCounter() - t0) * 1000 >= freq * 12) return;
    const bool ok = preroll_->arrived();
    const uint32_t tick = preroll_->tick();
    preroll_.reset();
    finishPreroll(ok, tick);
}

void GameScene::finishPreroll(bool ok, uint32_t tick) {
    world_->silent = false;
    g_.app.input().consumePlayerInput();  // what was pressed while it was prepared counts for nothing
    if (!ok && launchReplay_) {
        // 2.117: that replay no longer plays the same: a standing start at the checkpoint, said.
        PlayOptions o = opt_;
        o.trainingLaunchFrom.reset();
        o.trainingNote = "Le meilleur de " + session_.pointName(*opt_.trainingLaunchFrom, true) + " → " + session_.pointName(opt_.trainingCheckpoint, false) +
                         " ne se rejoue plus : départ arrêté à " + session_.pointName(opt_.trainingCheckpoint, false);
        if (!o.level && !opt_.editorTest) o.level.reset();
        g_.app.replaceTop(makeGameScene(g_, levelId_, o), 0.3f);
        return;
    }
    if (!ok) {
        // That replay no longer plays the same (another version of the game): the training's own start.
        const std::string key = levelKey();
        if (!key.empty()) {
            g_.startPositions.setActive(key, 0);
            g_.startPositions.save();
        }
        PlayOptions o = opt_;
        o.trainingStartPos.reset();
        o.trainingStartPosId = 0;
        o.trainingNote = "Le meilleur de ce segment ne se rejoue plus : départ de l'entraînement";
        if (!o.level && !opt_.editorTest) o.level.reset();
        g_.app.replaceTop(makeGameScene(g_, levelId_, o), 0.3f);
        return;
    }
    attemptStart_ = world_->timer().elapsed();  // the player's attempt starts here
    if (const auto* cp = opt_.trainingEnd.empty() ? nullptr : dynamic_cast<const CheckpointEntity*>(world_->entity(opt_.trainingEnd)))
        endLitBefore_ = cp->activated();
    if (launchReplay_) {
        // 2.117: the launched second, by that replay's own inputs from its next step; the time (the
        // HUD's, the ghosts') starts at the checkpoint. What that run's level said while it was
        // prepared (its titles, its hints: display only, never the simulation) is not shown now.
        world_->messages().clear();
        if (!opt_.trainingNote.empty()) world_->hint(opt_.trainingNote, 4.0f);
        launch_ = std::make_unique<LaunchedStart>(std::move(launchReplay_), tick, opt_.trainingCheckpoint, launchHandoff_, *world_);
        hud_.setTimeOrigin(launchHandoff_);
        ghostRun_.setTimeOrigin(launchHandoff_, world_->timer().splits().size());
    }
    beginPlayStats();  // 2.118: from here (the replay played up to here is not the player's)
}

bool GameScene::takePrepared(PreparedStart::Kind kind, const fs::path& file, float chrono, float handoff) {
    // 2.118 (ui/screens/PreparedStart.h): the start prepared during the attempt before, taken only
    // for the very same one; anything else and it is dropped (prepared again here, as before).
    std::shared_ptr<PreparedStart> p = std::move(opt_.preparedStart);
    opt_.preparedStart.reset();
    if (!p || !p->world || p->failed || (!p->arrived && !p->preroll) || !world_) return false;
    const bool same = p->kind == kind && p->levelId == levelId_ && p->levelKey == levelKey() && p->file == file && p->chrono == chrono &&
                      p->handoff == handoff && p->screenShake == worldShake() && p->particleQuality == worldParticles() &&
                      (kind == PreparedStart::Kind::Launched
                           ? opt_.trainingLaunchFrom && p->from == *opt_.trainingLaunchFrom && p->checkpoint == opt_.trainingCheckpoint
                           : p->startPosId == opt_.trainingStartPosId);
    if (!same) return false;
    // Its world is this attempt's from now on: what the run observes of it, what it shows, what it plays.
    p->world->eventObserver = std::move(world_->eventObserver);
    world_ = std::move(p->world);
    world_->setOffstage(false);
    applyCosmetics();
    syncPowerKeys();
    if (!opt_.trainingNote.empty()) world_->hint(opt_.trainingNote, 4.0f);
    nextStart_ = {kind, file, chrono, handoff, p->replay};
    if (!p->arrived) {
        world_->silent = true;  // the rest of its preparation, here (stepPreroll)
        preroll_ = std::move(p->preroll);
    }
    taken_ = std::move(p);  // its recorder joins the attempt's (onEnter)
    tookPrepared_ = true;
    return true;
}

bool GameScene::spareWanted() const {
    // The next attempt starts as this one did (the same StartPos, or none: the same launched start),
    // recorded as this one is; not while this one is still prepared.
    if (!world_ || preroll_ || !sobStart_ || !nextStart_.replay || spareRefused_ || recordMode_ != RecordMode::Training) return false;
    if (!opt_.training || world_->invincible()) return false;
    const std::string key = levelKey();
    if (key.empty()) return false;
    const int active = g_.startPositions.activeId(key);
    if (nextStart_.kind == PreparedStart::Kind::StartPos) return opt_.trainingStartPos && active == opt_.trainingStartPosId;
    return opt_.trainingLaunchFrom.has_value() && active == 0 && !opt_.trainingStartPos;
}

void GameScene::prepareSpare() {
    if (!spareWanted()) {
        spare_.reset();
        return;
    }
    if (spare_ && (spare_->arrived || spare_->failed)) return;
    const uint64_t t0 = SDL_GetPerformanceCounter(), freq = std::max<uint64_t>(1, SDL_GetPerformanceFrequency());
    if (!spare_) {
        auto p = std::make_shared<PreparedStart>();
        p->kind = nextStart_.kind;
        p->levelId = levelId_;
        p->levelKey = levelKey();
        if (opt_.trainingLaunchFrom) p->from = *opt_.trainingLaunchFrom;
        p->checkpoint = opt_.trainingCheckpoint;
        p->startPosId = opt_.trainingStartPos ? opt_.trainingStartPosId : 0;
        p->file = nextStart_.file;
        p->chrono = nextStart_.chrono;
        p->handoff = nextStart_.handoff;
        p->screenShake = worldShake();
        p->particleQuality = worldParticles();
        p->setup = sobSetup_;
        p->replay = nextStart_.replay;
        p->world = newWorld(true);
        PreparedStart* raw = p.get();
        p->world->eventObserver = [raw](const std::string& src, const std::string& trig) { raw->recorder.onWorldEvent(src, trig); };
        // In the attempt's order (onEnter): the replay's simulator and its start, then the recorder.
        const SectionTrainingStart setup = p->setup;
        p->preroll = std::make_unique<SobPreroll>(p->replay, *p->world, [setup](GameWorld& w) { applySectionTraining(w, setup); }, p->chrono);
        p->attemptId = makeUuidV4();
        p->recorder.begin(levelId_, ghostHash_, p->attemptId, p->world->gameplaySeed());
        spare_ = std::move(p);
        return;  // its world built this frame: its steps from the next ones
    }
    // A little of each frame: 2 ms while the attempt is played, 8 once it is over (its banner).
    PreparedStart& p = *spare_;
    const uint64_t budget = freq * (ended_ ? 8 : 2) / 1000;
    auto record = [&p](const InputFrame& f) {
        p.recorder.recordInput(f);
        p.recorder.tick(*p.world);
    };
    while (!p.preroll->advance(15, record))
        if (SDL_GetPerformanceCounter() - t0 >= budget) return;
    p.arrived = p.preroll->arrived();
    p.failed = p.preroll->failed();
    p.tick = p.preroll->tick();
    p.preroll.reset();
    if (p.failed) {
        spareRefused_ = true;  // that replay no longer plays the same: the next attempt says it
        spare_.reset();
    }
}

void GameScene::drawPreroll() {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    const UITheme& th = ui.theme();
    const float W = ui.screenW(), H = ui.screenH();
    art.flat({0, 0, W, H}, 0.0f, Color{6, 9, 20, 255});
    const float room = std::min(W - ui.s(80), ui.s(900)), x = W * 0.5f - room * 0.5f;
    // 2.117: a launched start is prepared the same way, up to 1 s before the checkpoint.
    const bool launch = launchReplay_ != nullptr && opt_.trainingLaunchFrom.has_value();
    const std::string title = launch ? "Préparation du départ lancé…" : "Préparation de la startpos…";
    const float tf = ui.fitFont(title, FontFace::Title, 34, room, 0.6f);
    float y = H * 0.38f;
    ui.label(title, {W * 0.5f, y}, tf, th.text, Align::Center, FontFace::Title, VAlign::Middle);
    y += ui.s(tf) * 0.7f + ui.s(16);
    const std::string sub =
        launch ? "Votre meilleur temps sur " + session_.pointName(*opt_.trainingLaunchFrom, true) + " → " + session_.pointName(opt_.trainingCheckpoint, false) +
                     " est rejoué jusqu'à 1 s avant " + session_.pointName(opt_.trainingCheckpoint, false) +
                     " : Nova y part dans l'état exact de cette course, cette seconde se joue toute seule, puis elle est à vous."
               : std::string("Le meilleur de ce segment est rejoué jusqu'à elle : Nova y part avec l'état exact de cette course (cœurs, énergie, "
                             "recharges, élan, ennemis).");
    const float sf = std::max(16.0f, 11.5f / ui.s(1.0f));
    const Vec2 sz = ui.text().measureWrapped(sub, FontFace::Body, ui.s(sf), room);
    ui.labelWrapped(sub, {x, y}, room, sf, th.textDim);
    y += sz.y + ui.s(20);
    const Rect bar{x, y, room, ui.s(10)};
    art.panel(bar, bar.h * 0.5f, th.textDim.withAlpha(60));
    const float p = preroll_ ? preroll_->progress() : 1.0f;
    if (p > 0.0f) art.panel({bar.x, bar.y, std::max(bar.h, bar.w * p), bar.h}, bar.h * 0.5f, th.accent);
    Glyphs::drawHint(ui, Action::MenuBack, "Retour", {x, y + ui.s(48)}, ui.s(28));
}

bool GameScene::recordSplitDelta(float& out) const {
    // The world compares each new checkpoint's split with the record's (GameWorld::setCheckpoint): the same here.
    if (!world_ || recordSplits_.empty() || level_.timerMode == TimerMode::Unlimited) return false;
    const std::vector<float>& splits = world_->timer().splits();
    if (splits.empty() || splits.size() > recordSplits_.size()) return false;
    out = world_->lastSplitDelta();
    return true;
}

bool GameScene::pauseRoute(std::vector<float>& checkpoints, int& passed, float& at) const {
    checkpoints.clear();
    passed = 0;
    if (!world_ || !routeTrack_.valid()) return false;
    const WorldState st = world_->state();
    at = st == WorldState::Completed || st == WorldState::Outro ? 1.0f : routeTrack_.fractionAt(world_->player().box.bottomCenter());
    // Passed: up to where Nova is, or up to the checkpoint she would come back to (further, after a fall).
    float reached = at;
    for (const LevelProgressTrack::Marker& m : routeTrack_.markers) {
        if (m.kind != LevelProgressTrack::Marker::Kind::Checkpoint) continue;
        checkpoints.push_back(m.at);
        if (!world_->checkpointId().empty() && m.objectId == world_->checkpointId()) reached = std::max(reached, m.at);
    }
    std::sort(checkpoints.begin(), checkpoints.end());
    for (float c : checkpoints) passed += c <= reached + 0.002f ? 1 : 0;
    return true;
}

GameScene::TrainingPauseInfo GameScene::trainingPauseInfo() const {
    TrainingPauseInfo i;
    if (!opt_.training) return i;
    i.from = session_.pointName(opt_.trainingCheckpoint, true);
    i.to = session_.pointName(opt_.trainingEnd, false);
    i.attempt = session_.setup().attempt;
    i.best = trainingBestBefore_ > 0.0f ? trainingBestBefore_ : session_.bestAtStart(opt_.trainingCheckpoint, opt_.trainingEnd);
    return i;
}

void GameScene::setGhostsVisible(bool on) {
    ghostRun_.setVisible(on);
    if (g_.settings.ghosts.enabled == on) return;
    g_.settings.ghosts.enabled = on;
    g_.saveSettings();
}

void GameScene::restartFrom(int startPosId) {
    if (!opt_.training) return;
    const std::string key = levelKey();
    if (!key.empty()) {
        g_.startPositions.setActive(key, startPosId);
        g_.startPositions.save();
    }
    restart();
}

void GameScene::onExit() {
    if (opt_.outremonde && world_) outremondeSave();
    perf::setLevel({});
    for (const char* k : {"mode", "sim_step", "entities"}) diag::clearContext(k);
    // 2.91: an attempt left or restarted: what it crossed whole joins the personal Sum of Best.
    if (!loadFailed_ && world_ && !session_.committed()) {
        const std::vector<uint8_t> replay = attemptReplay();
        commitBests(-1.0f, replay.empty() ? nullptr : &replay);
    }
    noteRunSegments();  // 2.95: the last ones, before the statistics are finished
    endSpectate("quit");  // left another way (a finished run has already ended it)
    g_.app.input().clearPowerSlotKeys();  // the keys of this level's powers stay here
    noteAchievementStats(false, nullptr);  // a run left or restarted (a finished one is already counted)
    if (playStats_) playStats_->finish();  // 2.54: written on its worker thread
    if (mounted_) g_.app.resources().popMount();
    mounted_ = false;
    g_.app.audio().stopAmbience(600);
    g_.app.audio().setMusicDuck(1.0f);
    if (!opt_.editorTest && !(world_ && world_->training())) {
        g_.progression.addPlayTime(opt_.level ? std::string{} : levelId_, playTime_);
        // Online profile: official levels by id, community levels by their online id.
        if (!opt_.level) {
            std::string key = "other";
            if (const Json* c = g_.online.communityInstall(levelId_)) key = jstr(*c, "id");
            else if (const LevelEntry* e = g_.content.level(levelId_); e && e->source == ContentSource::Builtin) key = levelId_;
            g_.online.notePlaytime(key, playTime_);
        }
        g_.progression.save();
        g_.records.save();
        g_.bossStats.save();
    }
    if (collectionDirty_) g_.collection.save();  // creatures met (the gallery)
}

void GameScene::applyGhostSettings() { ghostRun_.setSettings(g_.settings.ghosts); }

void GameScene::onResume() {
    if (storyOpen_) {
        // The story of the giga boss is over (or skipped): the fight starts where it was, the
        // presses made during the story dropped (below) so that nothing jumps or strikes.
        storyOpen_ = false;
        storyBoss_.clear();
    }
    g_.app.audio().setMusicDuck(1.0f);
    refreshPowerKeys();  // « Touches de ce niveau », the settings: maybe other keys now
    if (opt_.outremonde && world_) omFormes_.interrupt(world_->player());  // a wheel left open closes on the form she is in
    g_.app.input().consumePlayerInput();
    if (tutorialCardOpen_) {
        // « Compris, je continue »: the run goes on (the press that closed the card dropped
        // above), or the next card already asked for opens.
        tutorialCardOpen_ = false;
        tutorialCard_.clear();
        if (world_ && !ended_) checkTutorialCard();
    }
}

void GameScene::checkTutorialCard() {
    if (!world_ || !tutorialCard_.empty()) return;
    while (auto c = world_->takeTutorialCard()) {
        // Automated runs (scripted input) never wait for a card.
        if (script_.active() || !tutorial::card(*c)) continue;
        // The Antichambre: a life lost makes the level again, each card comes once in a trial.
        if (opt_.outremondeEssai && !omSave_.taken.insert("carte:" + *c).second) continue;
        tutorialCard_ = *c;
        return;
    }
}

std::pair<int, int> GameScene::tutorialCardRank(const std::string& id) const {
    auto it = std::find(tutorialOrder_.begin(), tutorialOrder_.end(), id);
    const int n = static_cast<int>(tutorialOrder_.size());
    return {it == tutorialOrder_.end() ? 0 : static_cast<int>(it - tutorialOrder_.begin()) + 1, n};
}

void GameScene::leaveTutorial() {
    if (opt_.tutorialReplay) {  // 2.81: an administrator's replay: back to ADMINISTRATION › Films, nothing written
        g_.app.switchScene(makeAdmin(g_, "films"), 0.4f);
        return;
    }
    if (!g_.progression.tutorialFinished()) {
        g_.progression.tutorial = "skipped";
        g_.progression.save();
    }
    g_.app.switchScene(makeMainMenu(g_), 0.4f);
}

void GameScene::finishTutorial() {
    ended_ = true;
    if (opt_.tutorialReplay) {  // 2.81: an administrator's replay: its end card, nothing granted nor written
        std::string victory = g_.app.resources().soundPath("music/victory.ogg");
        if (!victory.empty()) g_.app.audio().playSound(victory, 0.9f, 1.0f, 0.0f, AudioBus::Music);
        g_.app.pushScene(makeTutorialEnd(g_, true));
        return;
    }
    // Finished: never again, and its souvenir (a title of the Vestiaire, given on this computer).
    g_.progression.tutorial = "finished";
    g_.progression.save();
    g_.collection.markAnnounced(tutorial::kSouvenirTitle);  // shown by the end card, not again later
    g_.collection.save();
    g_.syncCosmetics();
    std::string victory = g_.app.resources().soundPath("music/victory.ogg");
    if (!victory.empty()) g_.app.audio().playSound(victory, 0.9f, 1.0f, 0.0f, AudioBus::Music);
    g_.app.pushScene(makeTutorialEnd(g_));
}

LevelData GameScene::powerKeyLevel() const {
    if (!opt_.outremonde || !opt_.level) return level_;
    // The start powers of level_ are the player's choice of the moment and its tablets only those not yet found
    // (outremonde::apply): on either, a key would depend on what Nova carries or has found so far.
    LevelData built = *opt_.level;
    built.startPowers.clear();
    std::erase_if(built.objects, [](const LevelObject& o) { return o.type != "power_unlock"; });  // all the keys need of it
    return built;
}

void GameScene::refreshPowerKeys() {
    if (!world_) return;
    powerKeys_ = opt_.outremonde ? levelPowerKeys(powerKeyLevel(), g_.content, g_.settings.input, &g_.powerKeyOverrides, powerKeyExtra_)
                                  : levelPowerKeys(level_, g_.content, g_.settings.input, &g_.powerKeyOverrides, powerKeyExtra_);
    syncPowerKeys();
}

bool GameScene::invincibleAllowed() const {
    if (!world_ || !g_.online.isAdmin() || opt_.challenge || opt_.editorTest) return false;
    return opt_.bossTraining || opt_.training || world_->practiceRespawn();
}

void GameScene::setInvincible(bool on) {
    if (!invincibleAllowed()) return;
    g_.settings.gameplay.adminInvincible = on;
    g_.saveSettings();
    world_->setTraining(true);
    world_->setInvincible(on);
    world_->hint(on ? "Invincible (admin) : aucun dégât, une chute ramène sur le sol ferme" : "Invincible désactivé", 2.0f);
}

std::vector<std::string> GameScene::carriedPowers() const {
    std::vector<std::string> out;
    if (!world_) return out;
    for (const auto& p : world_->player().powers()) out.push_back(p ? p->id() : std::string());
    return out;
}

void GameScene::syncPowerKeys() {
    if (!world_) return;
    // Slot N takes the key of the power carried there (outside the simulation: the inputs
    // recorded stay the slot bits). A power given by something the level did not list gets
    // its key too.
    std::vector<std::string> missing = applyPowerSlotKeys(g_.app.input(), world_->player(), powerKeys_);
    if (missing.empty()) return;
    powerKeyExtra_.insert(powerKeyExtra_.end(), missing.begin(), missing.end());
    powerKeys_ = opt_.outremonde ? levelPowerKeys(powerKeyLevel(), g_.content, g_.settings.input, &g_.powerKeyOverrides, powerKeyExtra_)
                                  : levelPowerKeys(level_, g_.content, g_.settings.input, &g_.powerKeyOverrides, powerKeyExtra_);
    applyPowerSlotKeys(g_.app.input(), world_->player(), powerKeys_);
}

void GameScene::handleEvent(const SDL_Event& e) {
    if (e.type == SDL_EVENT_RENDER_TARGETS_RESET || e.type == SDL_EVENT_RENDER_DEVICE_RESET) {
        if (world_) renderer_.rebuildTerrain(g_.app.renderer(), g_.app.resources(), *world_);
        dropMapPicture();
    }
    if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST && world_ && world_->state() == WorldState::Playing && !ended_ && !g_.app.headless()) {
        // The keys were let go with the focus, and steps are played before the pause opens: an open wheel closes on the
        // form she is in, not on what was pointed.
        if (opt_.outremonde) omFormes_.interrupt(world_->player());
        g_.app.pushScene(std::make_unique<PauseScene>(g_, *this));
    }
}

void GameScene::dropMapPicture() {
    mapPicture_ = {};
    g_.app.resources().releaseSmall();
}

void GameScene::drawMapLevel(const WorldView& v) {
    Renderer& r = g_.app.renderer();
    const std::function<bool(const Rect&)> shown = [this](const Rect& area) { return explored_.seenAny(area); };
    RenderOptions opt;
    opt.lighting = false;
    opt.mapView = true;
    opt.shown = &shown;
    opt.background = false;  // renderMapView: behind the picture, laid out for the window
    renderer_.render(r, g_.app.resources(), *world_, v, 1.0f, opt);
    r.setView(WorldView{});
}

void GameScene::renderMapView(const Rect& dst, const Rect& win, const Rect& box, float scale) {
    if (!world_ || win.w <= 0.0f || win.h <= 0.0f || scale <= 0.0f) return;
    Renderer& r = g_.app.renderer();
    ResourceManager& res = g_.app.resources();
    MapPicture& p = mapPicture_;
    ++p.waited;
    if (p.needed(box, win, scale, world_->shownTime(), res.prefetchPending())) {
        p.begin(box, win, scale, world_->shownTime());
        const int w = std::max(1, static_cast<int>(std::ceil(p.cover.w * scale))), h = std::max(1, static_cast<int>(std::ceil(p.cover.h * scale)));
        if (!p.target || p.target->stale() || p.target->width() != w || p.target->height() != h) {
            p.target.reset();
            p.target = r.createTarget(w, h, false);
        }
        const uint64_t missed = Texture::missedDraws();
        if (p.target) {
            // As TerrainRenderer::bake: the renderer's own state put aside. The clip in force is the window's (SDL keeps one
            // per target, and nothing drawn in a map view pushes one); the size drawn into is the target's, wider than the
            // window perhaps (Renderer::drawWorldTexture skips what is beyond it).
            SDL_Texture* below = SDL_GetRenderTarget(r.sdl());
            const float opacity = r.opacity();
            ShapeListener* listener = r.listener();
            r.setOpacity(1.0f);
            r.setListener(nullptr);
            r.setTarget(p.target);
            r.refreshOutputSize();
            SDL_SetRenderDrawColor(r.sdl(), 0, 0, 0, 0);  // the level alone: see-through where it draws nothing
            SDL_RenderClear(r.sdl());
            WorldView v;
            v.scale = scale;
            v.screenW = w;
            v.screenH = h;
            v.topLeft = p.cover.pos();
            // 2.236.1 (docs/PERFORMANCE.md « La carte de la pause »): the whole level, small — an image read for it is read
            // at ×1 (a boss's ×4 sheet: 168 Mo, 10 here), kept while the pause is open (the map scrolled is drawn again
            // without reading them again) and given back when it closes (dropMapPicture).
            res.beginSmallDraw();
            drawMapLevel(v);
            res.endSmallDraw();
            r.setTargetRaw(below);
            r.refreshOutputSize();
            r.setOpacity(opacity);
            r.setListener(listener);
        }
        p.end(Texture::missedDraws() != missed, res.prefetchPending());
    }
    r.pushClip(dst);
    // The background each frame, laid out for the window as the map always showed it (a sky filling it, far planes that
    // drift when the map scrolls): a few images. The picture holds the level alone.
    WorldView v;
    v.scale = scale;
    v.screenW = static_cast<int>(dst.w);
    v.screenH = static_cast<int>(dst.h);
    v.topLeft = {win.x - dst.x / scale, win.y - dst.y / scale};
    v.origin = dst.pos();
    renderer_.renderBackground(r, *world_, v, true);
    if (p.target) {
        // Pixel for pixel: the window starts on a whole pixel of the picture (drawPauseMap, MapPicture::coverFor).
        const float x = std::max(0.0f, std::round((win.x - p.cover.x) * scale)), y = std::max(0.0f, std::round((win.y - p.cover.y) * scale));
        const SDL_FRect src{x, y, std::min(dst.w, static_cast<float>(p.target->width()) - x), std::min(dst.h, static_cast<float>(p.target->height()) - y)};
        const SDL_FRect at{dst.x, dst.y, src.w, src.h};
        // Drawn over nothing, the picture's colours are already multiplied by their opacity: copied as such (a glow added
        // in it is added to the sky behind). The renderer's own opacity, on the four channels alike.
        SDL_Texture* t = p.target->sdl();
        const Uint8 k = static_cast<Uint8>(std::lround(r.opacity() * 255.0f));
        SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND_PREMULTIPLIED);
        SDL_SetTextureColorMod(t, k, k, k);
        SDL_SetTextureAlphaMod(t, k);
        SDL_RenderTexture(r.sdl(), t, &src, &at);
    } else {
        drawMapLevel(v);
    }
    r.popClip();
}

void GameScene::sendRaceAttempt(bool finished, std::vector<uint8_t> replay) {
    if (!race_.active() || raceKind_.empty() || replay.empty()) return;
    const RaceProgress& p = race_.progress();
    OnlineService::RaceAttempt a;
    a.kind = raceKind_;
    a.levelId = raceLevelId_;
    a.levelHash = raceHash_;
    a.version = raceVersion_;
    a.title = raceTitle_;
    a.attemptId = attemptId_;
    a.timeMs = static_cast<int64_t>(std::llround(static_cast<double>(world_->timer().elapsed()) * 1000.0));
    a.finished = finished;
    for (float b : p.bossRemoved) a.bosses.push_back(static_cast<int>(std::clamp(std::lround(b * 1000.0f), 0L, 1000L)));
    a.waves = p.wavesDone;
    a.estimate = raceScore(race_.layout(), p);
    // Nothing done (left at once): not an attempt worth ranking.
    if (!finished && a.estimate < 0.1f) return;
    g_.online.submitRaceAttempt(std::move(a), std::move(replay));
}

void GameScene::abandonRaceAttempt() {
    // Restarting or leaving during an EXTRÊME attempt still ranks how far it went.
    if (ended_ || !race_.active() || !recorder_.active() || !world_) return;
    ended_ = true;
    recorder_.finishAttempt(*world_, world_->timer().elapsed());
    ReplayData replay = recorder_.take();
    sendRaceAttempt(false, replay.encode());
}

void GameScene::finirEssai() {
    ended_ = true;
    g_.progression.outremondeTutorial = "finished";  // before the film: the game closed during it loses nothing
    g_.progression.outremondeCards = static_cast<int>(tutorial::outremondeCards().size());
    g_.progression.save();
    // No fade to the Seuil; under the closing film, render() paints black (an outro skipped has no black of its own).
    outremondefilm::play(g_, [&g = g_] { g.app.switchScene(makeSeuil(g), 0.0f); });
}

void GameScene::restart() {
    // 2.60: the challenge changed (an administrator) while it was played: never again its former
    // version; back to « Défis », on its new one.
    if (opt_.challenge && g_.challenges.changedSince(opt_.challenge->challenge)) {
        quitToMenu();
        return;
    }
    if (opt_.outremonde) {
        // 2.191: back to the last checkpoint, with everything found (the level made again from the save).
        // 2.192: … or to the Seuil when the last life was lost, or a stone of return used (Partie::suite).
        omAgain_ = true;
        // 2.212, le mode admin: a room of another file — that file, read in the background (outremondeCoudre), the
        // mark kept in the save for its arrival.
        if (omPartie_ && omPartie_->etat.admin >= 0 && !opt_.outremondeEssai) {
            const outremonde::Monde monde = outremonde::Monde::lire();
            const outremonde::Monde::Fichier* f = nullptr;
            const std::string ici = opt_.outremondeFichier.empty() ? monde.fichiers.front().id : opt_.outremondeFichier;
            if (monde.salleDeRang(omPartie_->etat.admin, &f) && f->id != ici) {
                ended_ = true;
                omSave_.fichier = f == &monde.fichiers.front() ? std::string() : f->id;
                omSave_.objets = omPartie_->etat.toJson();
                outremondeSave();
                omCouture_ = GameWorld::Couture{f->id, {}};
                return;
            }
        }
        // Grand monde, step 5: the Seuil (the last life lost, a stone of return, a travel to it) is in the first file.
        const bool seuil = omPartie_ && (omPartie_->suite() == outremonde::Partie::Suite::Seuil ||
                                         (omPartie_->suite() == outremonde::Partie::Suite::Retour && omPartie_->etat.auSeuil));
        if (seuil && !opt_.outremondeFichier.empty() && !opt_.outremondeEssai) {
            ended_ = true;
            omSave_.fichier.clear();
            outremondeSave();
            omCouture_ = GameWorld::Couture{outremonde::Monde::lire().fichiers.front().id, {}};
            return;  // outremondeCoudre opens it once read
        }
        // The balise she comes back to is in another file (touched before a couture): that file, at that balise.
        const outremonde::Monde monde = outremonde::Monde::lire();
        const LevelObject* cp = omSave_.balise.empty() ? nullptr : level_.findObject(omSave_.balise);
        const bool vie = omPartie_ && (omPartie_->suite() == outremonde::Partie::Suite::Balise || omPartie_->suite() == outremonde::Partie::Suite::Aucune);
        const bool ailleurs = vie && !opt_.outremondeEssai && !omSave_.balise.empty() && (!cp || cp->type != "checkpoint");  // a travel lands in this file
        const std::string ici = opt_.outremondeFichier.empty() && !monde.fichiers.empty() ? monde.fichiers[0].id : opt_.outremondeFichier;
        const outremonde::Monde::Fichier* chez = ailleurs ? monde.fichierDeBalise(omSave_.balise, level_) : nullptr;
        if (ailleurs && !chez && monde.fichiers.size() == 2)  // a balise not named by its place (a retouch): the other file, as before
            chez = &monde.fichiers[monde.fichiers[0].id == ici ? 1 : 0];
        if (chez && chez->id != ici) {
            const std::vector<outremonde::Monde::Fichier>& fichiers = monde.fichiers;
            const std::string autre = chez->id;
            ended_ = true;
            omSave_.fichier = autre == fichiers[0].id ? std::string{} : autre;
            outremondeSave();
            omCouture_ = GameWorld::Couture{autre, {}};
            return;
        }
        outremondeSave();
        PlayOptions o;
        o.level = opt_.level;  // as built (the save is applied to level_ only): the file is not read again at each fall
        o.outremondeFichier = opt_.outremondeFichier;
        o.outremonde = true;
        o.outremondeNeuves = omNeuves_;  // the bestiary: still to be shown in the pause of the visit made again
        if (opt_.outremondeEssai) {  // the doors before the balise close again: back to it only, else the trial starts afresh
            const bool balise = omPartie_ && omPartie_->suite() == outremonde::Partie::Suite::Balise && !omSave_.balise.empty();
            o.outremondeEssai = std::make_shared<const outremonde::Save>(balise ? omSave_ : outremonde::Save::essai());
            // The last life lost or a stone of return: where the real game goes to the Seuil, the trial starts over — said.
            if (omPartie_ && (omPartie_->suite() == outremonde::Partie::Suite::Retour || omPartie_->suite() == outremonde::Partie::Suite::Seuil)) o.trainingNote = "Ici, c'est un essai : il reprend du début.";
        }
        g_.app.replaceTop(makeGameScene(g_, level_.id, std::move(o)), 0.3f);
        return;
    }
    endSpectate("quit");
    abandonRaceAttempt();
    if (!ended_) takeChallengeAttempt(false);  // « Plus loin »: restarting ends the attempt
    PlayOptions o = opt_;
    if (!o.level && !opt_.editorTest) o.level.reset();
    if (opt_.training) {
        // 2.91: the next attempt starts from the StartPos in use (« Recommencer depuis SP n »), else
        // from the training's own start.
        o.trainingStartPos.reset();
        o.trainingStartPosId = 0;
        const std::string key = levelKey();
        if (const StartPosEntry* e = key.empty() ? nullptr : g_.startPositions.find(key, g_.startPositions.activeId(key))) {
            // 2.95: only one on the SOB path (its segment's best replay played up to it).
            if (session_.startPosUsable(*e)) {
                o.trainingStartPos = e->state;
                o.trainingStartPosId = e->id;
                g_.startPositions.noteAttempt(key, e->id);
            } else {
                o.trainingNote = "SP " + std::to_string(g_.startPositions.rank(key, e->id) + 1) + " à replacer sur le tracé de la SOB : départ de l'entraînement";
            }
            g_.startPositions.save();
        }
        // 2.118: the next start, prepared during this attempt (taken only if it is the same).
        o.preparedStart = std::move(spare_);
    }
    g_.app.replaceTop(makeGameScene(g_, levelId_, o), 0.3f);
}

void GameScene::restartPractice() {
    endSpectate("quit");
    abandonRaceAttempt();
    PlayOptions o = opt_;
    if (!o.level && !opt_.editorTest) o.level.reset();
    o.practiceRespawn = true;
    g_.app.replaceTop(makeGameScene(g_, levelId_, o), 0.3f);
}

void GameScene::leaveFor(std::unique_ptr<Scene> next) {
    endSpectate("quit");
    abandonRaceAttempt();
    if (!ended_) takeChallengeAttempt(false);  // « Plus loin »: leaving ends the attempt
    g_.app.switchScene(std::move(next), 0.4f);
}

void GameScene::quitToMenu() {
    if (opt_.tutorial) {
        leaveTutorial();
        return;
    }
    if (opt_.outremondeEssai) {
        // The Antichambre left on the way: skipped (never over « finished »), and on to the real visit.
        g_.progression.outremondeTutorial = Progression::furthestTutorial(g_.progression.outremondeTutorial, "skipped");
        g_.progression.save();
        g_.app.switchScene(makeSeuil(g_), 0.4f);
        return;
    }
    if (opt_.outremonde) {
        g_.app.switchScene(makePlanetMap(g_), 0.4f);  // saved by onExit
        return;
    }
    endSpectate("quit");
    abandonRaceAttempt();
    if (!ended_) takeChallengeAttempt(false);  // « Plus loin »: leaving ends the attempt
    if (opt_.bossTraining) {
        g_.app.switchScene(makeBossStats(g_, opt_.bossTraining->bossId), 0.4f);
        return;
    }
    if (opt_.challenge) {
        // Back to the challenges: its kind's tab while it runs, else the calendar on its card.
        g_.app.switchScene(makeChallengesOn(g_, opt_.challenge->challenge.id), 0.4f);
        return;
    }
    if (opt_.editorTest) {
        g_.app.popScene();
        return;
    }
    if (opt_.training) {
        // A section training: back to its setup, on the same segment (2.31).
        GhostSetupRequest req;
        req.fromOnline = opt_.fromOnline;
        req.training = true;
        req.trainingCheckpoint = opt_.trainingCheckpoint;
        // 2.91: launched from « Segments et enchaînements »: back there, on the same range.
        req.chains = opt_.trainingFromChains;
        req.chainFrom = opt_.trainingCheckpoint;
        req.chainTo = opt_.trainingEnd;
        g_.app.switchScene(makeGhostSetup(g_, levelId_, std::move(req)), 0.4f);
        return;
    }
    if (opt_.fromOnline) {
        if (const Json* c = g_.online.communityInstall(levelId_)) g_.app.switchScene(makeOnlineLevels(g_, jstr(*c, "id")), 0.4f);
        else g_.app.switchScene(makeOnlineRanking(g_, levelId_), 0.4f);
        return;
    }
    if (workshop_) {
        g_.app.switchScene(makeContentManager(g_), 0.4f);
        return;
    }
    std::string planet = level_.planet.empty() ? "sylvanox" : level_.planet;
    g_.app.switchScene(makeLevelSelect(g_, planet), 0.4f);
}

std::string GameScene::nextLevelId() const {
    if (opt_.editorTest || opt_.fromOnline || workshop_) return {};
    auto list = g_.content.levelsForPlanet(level_.planet);
    for (size_t i = 0; i + 1 < list.size(); ++i)
        if (list[i]->id == levelId_ && g_.progression.levelUnlocked(*list[i + 1], g_.content)) return list[i + 1]->id;
    return {};
}

void GameScene::fixedUpdate(float dt) {
    worldStill_ = true;  // until the world steps below
    if (!world_ || preroll_) return;  // 2.95: a StartPos being prepared (update() plays it)
    if (omCouture_) return;  // grand monde, step 5: another file of the world opens, the world waits for it
    // The story of a giga boss is due: the run waits for it (no step, no input recorded).
    if (!storyBoss_.empty()) return;
    // 2.64: a card of the tutorial is due or open: the run waits for « Compris, je continue ».
    if (!tutorialCard_.empty()) return;
    // A power offer waits for the player's answer (PowerChoiceScene): nothing is simulated
    // or recorded until it comes. Scripted runs leave the power unless told otherwise.
    // 2.117: the launched second: the replay's own inputs (its power choice, its cinematic skip),
    // the player's ignored.
    const bool launched = launching();
    uint8_t choice = 0;
    if (world_->powerOffer() && !launched) {
        choice = pendingChoice_;
        if (!choice && script_.active()) choice = script_.choice() ? script_.choice() : InputFrame::kChoiceLeave;
        if (!choice) return;
        pendingChoice_ = 0;
    }
    PlayerInput in = g_.app.input().consumePlayerInput();
    if (script_.active()) in = script_.next();
    // The simulation only ever sees the quantised frame, exactly what a replay stores.
    InputFrame frame = InputFrame::fromPlayerInput(in);
    // (the pad unplugged with its button held: the same as a lost focus, until « MANETTE DÉBRANCHÉE » opens)
    if (opt_.outremonde && g_.app.input().lostPad() != 0) omFormes_.interrupt(world_->player());
    if (opt_.outremonde) frame = omFormes_.frame(frame, in, world_->player());  // étape 3: the wheel of the forms
    if (launched) {
        skipHold_ = 0.0f;
        hud_.setSkipHold(0.0f);
        session_.takeFlags();  // the player's marks too
        frame = launch_->frame(frame);
    } else if (world_->cinematic().active() && world_->cinematic().skippable()) {
        // Hold confirm to skip a cinematic.
        bool held = g_.app.input().held(Action::MenuConfirm) || g_.app.input().held(Action::Jump);
        skipHold_ = held ? skipHold_ + dt / 0.8f : std::max(0.0f, skipHold_ - dt * 2.0f);
        if (skipHold_ >= 1.0f) {
            skipHold_ = 0.0f;
            g_.app.input().consumePlayerInput();
            frame = InputFrame{};
            frame.flags = InputFrame::SkipCinematic;
        }
    } else {
        skipHold_ = 0.0f;
    }
    hud_.setSkipHold(skipHold_);
    if (!launched) {
        frame.choice = choice;
        // 2.91: training's marks (a StartPos, a measure point), read by the world after this step.
        if (!ended_ && opt_.training && !(frame.flags & InputFrame::SkipCinematic)) frame.flags |= session_.takeFlags();
        // 2.117: after the hand-off, that run's direction kept while the player holds nothing.
        if (launch_) frame = launch_->frame(frame);
    }
    if (opt_.outremonde && omPartie_ && !launched && frame.command == 0) {
        // The bar of objects: Bas + Interagir with nothing to interact with, the next slot that holds an object; else an
        // order of its keys, its wheel or a new object (outremondeBarre). On the recorded frame: the replay plays it again.
        const auto& barre = omPartie_->etat.barre;
        const bool bas = frame.moveY >= 64 || ((frame.held >> static_cast<int>(Action::MoveDown)) & 1u);
        if (((frame.pressed >> static_cast<int>(Action::Interact)) & 1u) && bas && world_->player().alive() && !world_->nearestInteractable()) {
            for (int d = 1; d < outremonde::kBarre; ++d) {
                const int i = (omPartie_->etat.choisie + d) % outremonde::kBarre;
                if (barre[static_cast<size_t>(i)].empty()) continue;
                frame.command = outremonde::Commande::barre(outremonde::BarreOp::Choisir, i).pack();
                break;
            }
        } else if (!omOrdres_.empty()) {
            frame.command = omOrdres_.front();
            omOrdres_.pop_front();
        }
    }
    if (!ended_) recorder_.recordInput(frame);
    if (!ended_ && spectateToken_) g_.spectate.input(spectateToken_, frame);  // the same step, for the friends watching
    worldStill_ = false;
    // 2.132: the step and its inputs, for the reports (read only).
    ++diagSteps_;
    diag::setContext("sim_step", static_cast<int64_t>(diagSteps_));
    diag::setContext("entities", static_cast<int64_t>(world_->entities().size()));
    noteInputForReports(diagSteps_, 0, frame);
    stepWorld(*world_, frame, kSimDt);
    if (opt_.outremonde) omCompanions_.step(*world_, omLayout_, omSave_);  // the companion's role: after the world's step
    if (launch_) {
        launch_->afterStep(*world_);
        if (launched && launch_->handedOff()) {
            // 2.117: the checkpoint crossed: Nova is the player's, the time starts (its split, the
            // ghosts' start point).
            handedFor_ = 0.0f;
            if (launch_->reached() && !world_->timer().splits().empty())
                ghostRun_.setTimeOrigin(launchHandoff_, world_->timer().splits().size() - 1);
            g_.uiSound("ui_confirm", 0.5f);
        }
    }
    session_.afterStep(*world_);  // 2.91: the marks kept, the measure chronometers (read only)
    noteRunSegments();            // 2.95: before the statistics' step (which may end the run)
    if (playStats_) playStats_->step(*world_);  // 2.54: statistics (read only)
    syncPowerKeys();  // a power picked up, replaced: its own key on its slot from the next input
    if (!ended_) recorder_.tick(*world_);
    if (!ended_ && spectateToken_ && recorder_.active())
        for (const auto& checks = recorder_.data().checks; spectateChecks_ < checks.size(); ++spectateChecks_)
            g_.spectate.check(spectateToken_, checks[spectateChecks_]);
    if (!ended_) {
        bool gliding = world_->player().gliding();
        if (gliding && !wasGliding_) ++runPowers_["glide"];
        wasGliding_ = gliding;
    }
    if (!ended_ && !opt_.editorTest) {
        bossFights_.step(*world_, g_.bossStats);
        bossFeedback();
    }
    if (!ended_) checkBossStory();
    if (!ended_) checkTutorialCard();
    if (!ended_ && race_.active()) {
        race_.update(*world_);
        recorder_.raceProgress(race_.progress().bossRemoved, race_.progress().wavesDone);
    }
    // « Plus loin »: how far the challenge attempt goes (its bosses and waves in the replay);
    // without checkpoints, the attempt is the first life only.
    if (!ended_ && challengeTrack_.active() && !attemptDone_) {
        challengeTrack_.update(*world_);
        recorder_.raceProgress(challengeTrack_.progress().bossRemoved, challengeTrack_.progress().wavesDone);
        if (!opt_.challenge->challenge.rules.checkpoints && world_->stats().deaths > 0 && world_->state() == WorldState::Playing) takeChallengeAttempt(true);
    }
    if (!ended_ && opt_.bossTraining) updateBossTraining();
    playTime_ += dt;
    // Not once this scene is leaving (« Recommencer », « Retour au menu » came first): the results would open over the next
    // screen, holding a game destroyed. That attempt was left before its end, and onExit counts it so.
    if (!ended_ && world_->state() == WorldState::Completed && !g_.app.stackChangePending()) finishRun(true);
    if (!ended_ && world_->state() == WorldState::Failed && !g_.app.stackChangePending()) finishRun(false);
    // 2.191: GameWorld leaves a fallen Nova hidden in a training world. Not while a film hides her, nor once this scene is leaving.
    if (!ended_ && opt_.outremonde && world_->playerHidden() && !world_->cinematic().active() && !g_.app.stackChangePending())
        finishRun(false);
}

void GameScene::drawBossArrow(const WorldView& view) {
    bossArrowRect_ = {};
    Enemy* boss = world_->activeBoss();
    if (!boss || !boss->alive() || world_->cinematic().active()) return;
    if (world_->player().formes().wheel) return;  // Outremonde, étape 3: nothing over the open wheel of the forms
    UIContext& ui = g_.ui;
    const float W = ui.screenW(), H = ui.screenH();
    Rect onScreen = view.toScreen(boss->box);
    if (onScreen.intersects({0, 0, W, H})) return;
    auto tex = g_.app.resources().texture("ui/boss_arrow.png");
    if (!tex) return;
    // Along the line from the screen's centre to the boss, stopped by a frame that keeps
    // clear of the HUD (hearts and progress bar above, boss bar below).
    Rect frame{ui.s(56), ui.s(150), W - ui.s(112), H - ui.s(150) - ui.s(130)};
    Vec2 c = frame.center();
    Vec2 d = onScreen.center() - c;
    if (d.lengthSq() < 1.0f) return;
    float tx = std::abs(d.x) > 1e-3f ? (frame.w * 0.5f) / std::abs(d.x) : 1e9f;
    float ty = std::abs(d.y) > 1e-3f ? (frame.h * 0.5f) / std::abs(d.y) : 1e9f;
    Vec2 p = c + d * std::min(tx, ty);
    // Never over the ghosts' comparison box (under the timer): slid along the border below it.
    if (const Rect& gb = ghostRun_.hudRect(); gb.w > 0.0f && Rect::fromCenter(p, {ui.s(100), ui.s(100)}).intersects(gb))
        p.y = std::min(frame.bottom(), gb.bottom() + ui.s(56));
    // 2.132: nor over the FPS (slid along the border away from it).
    if (const Rect& fr = fps_.rect(); fr.w > 0.0f && Rect::fromCenter(p, {ui.s(100), ui.s(100)}).intersects(fr))
        p.y = fr.center().y > H * 0.5f ? std::min(p.y, fr.y - ui.s(56)) : std::max(p.y, fr.bottom() + ui.s(56));
    // Outremonde, étape 3: nor over the badge of Nova's form (slid along the border above it, or beside it).
    if (const Rect& fb = omFormes_.badge(); !fb.empty() && Rect::fromCenter(p, {ui.s(126), ui.s(126)}).intersects(fb)) {
        if (fb.y - ui.s(70) >= frame.y) p.y = fb.y - ui.s(70);
        else p.x = std::min(frame.right(), fb.right() + ui.s(70));
    }
    float angle = std::atan2(d.y, d.x) * 57.29578f;
    // Blinks (bright 0.32 s, dim 0.18 s) with an additive halo while bright: seen at once.
    bool bright = std::fmod(ui.time(), 0.5f) < 0.32f;
    float pulse = 1.0f + 0.1f * std::sin(ui.time() * 12.0f);
    float size = ui.s(84) * (bright ? pulse : 0.92f);
    Rect dst = Rect::fromCenter(p, {size, size});
    bossArrowRect_ = Rect::fromCenter(p, {ui.s(84) * 1.5f, ui.s(84) * 1.5f});  // its halo at its largest
    ui.r().drawTexture(*tex, nullptr, dst, Color::white().withAlphaF(bright ? 1.0f : 0.45f), BlendMode::Alpha, false, false, angle);
    if (bright) {
        Rect halo = Rect::fromCenter(p, {size * 1.35f, size * 1.35f});
        ui.r().drawTexture(*tex, nullptr, halo, Color{255, 150, 150, 255}.withAlphaF(0.55f), BlendMode::Additive, false, false, angle);
        ui.r().drawTexture(*tex, nullptr, dst, Color::white().withAlphaF(0.5f), BlendMode::Additive, false, false, angle);
    }
}

void GameScene::checkBossStory() {
    Enemy* b = world_->activeBoss();
    if (!b || !b->alive() || !isGigaBoss(b->def())) return;
    StoryContext ctx;
    ctx.bossTraining = opt_.bossTraining.has_value();
    ctx.editorTest = opt_.editorTest;
    // Automated runs (scripted input, screenshots that force a boss's attack or phase, or open
    // the pause menu) are never held by a story.
    ctx.scripted = script_.active() || opt_.forceBossPhase > 0 || forcedPhase_ || !opt_.forceBossAttack.empty() || opt_.openPause ||
                   opt_.pauseAfter > 0.0f;
    if (!storyDue(b->def(), g_.stories, g_.bossStats, g_.settings.gameplay.bossStories, ctx)) return;
    // Seen from now on (a story skipped counts), kept at once.
    storyBoss_ = b->def().id;
    g_.bossStats.markStorySeen(storyBoss_);
    g_.bossStats.save();
}

void GameScene::drawPowerNames(const WorldView& view) {
    if (world_->cinematic().active() || world_->state() == WorldState::Intro) return;
    if (world_->player().formes().wheel) return;  // Outremonde, étape 3: nothing over the open wheel of the forms
    UIContext& ui = g_.ui;
    std::vector<PowerLabel> labels = powerLabels(ui, *world_, view, false);
    if (labels.empty()) return;
    // Kept clear: the HUD as drawn this frame (the ghosts' box among its blocks), the arrows, the
    // training's references and banners, the challenge's line and the frame counter (bottom left).
    std::vector<Rect> keepOut;
    for (int k = 0; k < Hud::kFadeBlocks; ++k) keepOut.push_back(hud_.drawn(k));
    for (const Hud::BossTag& t : hud_.bossTags()) keepOut.push_back(t.box);  // 2.129: the bosses' floating bars
    keepOut.push_back(bossArrowRect_);
    keepOut.insert(keepOut.end(), enemyArrowAreas_.begin(), enemyArrowAreas_.end());
    if (ghostRun_.active()) keepOut.push_back(ghostRun_.hudRect());
    keepOut.push_back(trainingRefsRect_);  // empty when never drawn
    keepOut.push_back(trainingTagRect_);
    keepOut.insert(keepOut.end(), session_.drawn().begin(), session_.drawn().end());  // 2.91
    if (bannerShown()) keepOut.push_back(trainingBannerRect_);
    if (opt_.challenge) keepOut.push_back({0.0f, ui.screenH() - ui.s(48), ui.screenW() * 0.5f + ui.s(30), ui.s(48)});
    if (!fps_.rect().empty()) keepOut.push_back(fps_.rect());  // 2.132: the FPS
    if (!omFormes_.badge().empty()) keepOut.push_back(omFormes_.badge());  // Outremonde, étape 3: the form's badge
    if (!omCompanionBadge_.empty()) keepOut.push_back(omCompanionBadge_);  // étape 5: the companion's badge
    if (powerLabelsAllowed(ui, *world_, keepOut)) drawPowerLabels(ui, std::move(labels), keepOut);
}

void GameScene::drawEnemyArrows(const WorldView& view) {
    enemyArrowAreas_.clear();
    // Only what the player saw while playing (not the camera of a cinematic or of the intro).
    if (world_->cinematic().active() || world_->state() != WorldState::Playing) return;
    if (world_->player().formes().wheel) return;  // Outremonde, étape 3: nothing over the open wheel of the forms
    UIContext& ui = g_.ui;
    const float W = ui.screenW(), H = ui.screenH();
    const Rect screen{0.0f, 0.0f, W, H};
    // 2.72: who is out of view, and how the arrows look, shared with the raids (EnemyArrowsDraw).
    // 2.192: none towards an enemy too far (Paramètres › Jeu) — that many screens around the view; in the Outremonde,
    // that many rooms around Nova's.
    const int rooms = g_.settings.gameplay.enemyArrowReach;
    std::vector<Rect> reach{EnemyArrows::around(screen, rooms)};
    if (omRoom_ >= 0 && omRoom_ < static_cast<int>(omLayout_.rooms.size())) {
        reach = omLayout_.around(omRoom_, rooms);
        for (Rect& r : reach) r = view.toScreen(r);
    }
    const EnemyArrows::Targets away = EnemyArrows::targets(*world_, view, screen, metEnemies_, rooms > 0 ? &reach : nullptr);
    if (!g_.settings.gameplay.enemyArrows || (away.usual.empty() && away.ambush.empty())) return;
    EnemyArrows::Layout l = EnemyArrows::standardLayout(ui, screen, std::max(away.usual.size(), away.ambush.size()));
    // Kept clear: the HUD as it is drawn, the boss arrow, the ghosts' box, the banners at the
    // bottom left (training, challenge) and the frame counter.
    const GameplaySettings& gs = g_.settings.gameplay;
    const Enemy* boss = world_->activeBoss();
    for (int e = 0; e < kHudElements; ++e) {
        auto el = static_cast<HudElement>(e);
        if (el == HudElement::Splits || !hudVisible(gs, el)) continue;
        if (el == HudElement::Boss && !(boss && boss->alive())) continue;
        if (el == HudElement::Ambush && !world_->activeAmbush()) continue;  // drawn during an ambush only
        Rect a = hud_.area(ui, *world_, el, hud_.place(ui, *world_, gs, el));
        if (!a.empty()) l.keepOut.push_back(a);
    }
    if (!bossArrowRect_.empty()) l.keepOut.push_back(bossArrowRect_);
    if (ghostRun_.active() && ghostRun_.hudRect().w > 0.0f) l.keepOut.push_back(ghostRun_.hudRect());
    if (opt_.training) {
        l.keepOut.push_back(trainingRefsRect_);
        l.keepOut.push_back(trainingTagRect_);
        if (bannerShown()) l.keepOut.push_back(trainingBannerRect_);
    }
    l.keepOut.insert(l.keepOut.end(), session_.drawn().begin(), session_.drawn().end());  // 2.91: training's panels
    if (opt_.training || opt_.bossTraining || world_->practiceRespawn() || opt_.challenge) {
        const float bfs = std::max(15.0f, 11.5f / ui.s(1.0f));  // the banners' text (drawTrainingBanner)
        const float bh = ui.s(16) + ui.s(bfs + 18) + ui.s(6);
        l.keepOut.push_back({0.0f, H - bh, W * 0.62f + ui.s(16), bh});
    }
    if (!fps_.rect().empty()) l.keepOut.push_back(fps_.rect());  // 2.132: the FPS
    if (!omFormes_.badge().empty()) l.keepOut.push_back(omFormes_.badge());  // Outremonde, étape 3: the form's badge
    if (!omCompanionBadge_.empty()) l.keepOut.push_back(omCompanionBadge_);  // étape 5: the companion's badge
    // A dialogue's box at the bottom (Hud::drawMessages).
    if (messagesVisible(gs))
        for (const WorldMessage& m : world_->messages())
            if (m.style == WorldMessage::Style::Dialogue) {
                l.keepOut.push_back({(W - ui.s(1100)) * 0.5f, H - ui.s(200), ui.s(1100), ui.s(150)});
                break;
            }
    EnemyArrows::draw(ui, g_.app.resources(), l, away, &enemyArrowAreas_);
}

void GameScene::bossFeedback() {
    for (const auto& e : bossFights_.takeEvents()) {
        if (e.kind == BossFightTracker::Event::Kind::PhaseNoHit) {
            g_.uiSound("boss_phase_clear", 0.8f);
            std::string ph = e.phaseName.empty() ? "Phase " + std::to_string(e.phase + 1) : e.phaseName;
            world_->hint(ph + " sans dégât !", 2.2f);
        } else if (e.noHit) {
            g_.uiSound("boss_phase_clear", 1.0f);
            world_->hint(e.bossName + " vaincu sans dégât !", 3.0f);
        }
    }
}

void GameScene::finishRun(bool completed) {
    if (completed && opt_.outremondeEssai) {
        finirEssai();
        return;
    }
    if (opt_.outremonde) {
        ended_ = true;  // once: this scene still steps until the fade has put the next one in its place
        restart();  // 2.191: no end to reach nor to lose: back to the last checkpoint
        return;
    }
    if (opt_.tutorial) {
        // 2.64: the tutorial's end (it cannot be lost: no time limit, no life counted).
        if (completed) finishTutorial();
        else restart();
        return;
    }
    endSpectate(completed ? "finished" : "failed");
    if (opt_.challenge) {
        finishChallenge(completed);
        return;
    }
    if (opt_.bossTraining) {
        // The level ended otherwise (its exit, its rules): the training ends with it.
        if (!ended_) endBossTraining(bossTrainingWon(*world_, *opt_.bossTraining));
        return;
    }
    if (opt_.training) {
        // Training never makes a record nor progress: the exit ends the segment, a fall ends
        // the attempt (both start again).
        if (completed) trainingSegmentDone();
        else {
            ended_ = true;
            segmentBanner_ = 0.8f;
            segmentTime_ = -1.0f;
            entryMissed_ = false;
        }
        return;
    }
    ended_ = true;
    // 2.48: a hardcore level played with respawns (« Réessayer en entraînement ») makes no
    // record, no progress and no boss statistics; nothing goes online (nothing was recorded).
    const bool practice = world_->practiceRespawn();
    if (!opt_.editorTest && !practice) {
        bossFights_.step(*world_, g_.bossStats);
        g_.bossStats.save();
    }
    RunResult r = runResultOf(*world_, completed);
    r.levelId = levelId_;
    const RunStats& s = world_->stats();
    r.score = RecordsManager::computeScore(level_, s, r.time, completed);
    r.medal = RecordsManager::evaluateMedal(level_, r);
    r.date = FileUtil::nowString();
    // A campaign record belongs to this version of the level (notifications drop it if the
    // level changes later).
    if (!workshop_ && !opt_.editorTest) r.levelHash = fingerprintGameplay(g_.content, level_);
    // 2.49.1: and to its revision on Cosmic Online (kept on a revision « records gardés »).
    if (!workshop_ && !opt_.editorTest && fingerprint_) r.rankedHash = fingerprint_->hash;
    const LevelRecord* before = g_.records.get(levelId_);
    LevelRecord previous = before ? *before : LevelRecord{};
    RecordUpdate upd;
    if (!opt_.editorTest && !practice) {
        upd = g_.records.submit(r);
        g_.records.save();
        if (completed) {
            const bool firstClear = g_.progression.noteRun(r);
            g_.eventsAfterRun();  // 2.166: a comet fragment, a victory for the wandering boss
            g_.progression.save();
            // 2.160: the companion's lumen (a real run only: never a training run, a boss's training, a test, a practice).
            if (!opt_.training && !opt_.bossTraining && !opt_.tutorial) {
                // 2.165: an event of Cosmic Online may multiply it (« Pluie d'étoiles » : x2).
                const int64_t now = static_cast<int64_t>(std::time(nullptr));
                const LiveEvent* ev = g_.liveEvents.lumenEvent(now);
                companionGain_ = g_.companion.noteRun(r, firstClear, static_cast<int>(bossFights_.kills().size()), Companion::localDay(now),
                                                      ev ? ev->lumenMultiplier : 1,
                                                      ev ? ev->shownTitle(i18n::language() == Language::English) : std::string{});
                if (companionGain_.total > 0) g_.companion.save();
                // 2.162: this level finished its planet: the planet's companion is unlocked (an egg on its screen).
                if (const LevelEntry* le = g_.content.level(levelId_); firstClear && le && le->source == ContentSource::Builtin)
                    for (const auto& sp : Companion::allSpecies())
                        if (le->planet == sp.planet && g_.companion.speciesUnlocked(sp, g_.progression, g_.content)) companionGain_.newEgg = sp.kind;
            }
        }
    }
    // 2.91: a run that failed keeps its replay so far for the bests it set (segments crossed whole).
    std::vector<uint8_t> attemptBytes = completed ? std::vector<uint8_t>{} : attemptReplay();
    std::optional<OnlineAttempt> online;
    std::vector<uint8_t> raceReplay;  // the same replay, for the EXTRÊME race
    if (completed && fingerprint_ && recorder_.active()) {
        recorder_.finish(*world_, r.time);
        ReplayData replay = recorder_.take();
        lastReplay_ = std::make_shared<ReplayData>(replay);
        if (!g_.saveReplayPath.empty()) {
            auto bytes = replay.encode();
            if (FileUtil::writeBinary(Paths::fromUtf8(g_.saveReplayPath), bytes))
                Log::info("Replay enregistré : {} ({} octets)", g_.saveReplayPath, bytes.size());
        }
        if (race_.active()) raceReplay = replay.encode();
        RunCandidate run;
        run.levelId = levelId_;
        run.levelVersion = fingerprint_->version;
        run.levelHash = fingerprint_->hash;
        run.timeMs = static_cast<int64_t>(std::llround(static_cast<double>(r.time) * 1000.0));
        run.deaths = s.deaths;
        run.damageTaken = s.damageTaken;
        run.collectibles = s.collectibles();
        run.totalCollectibles = s.totalCollectibles();
        run.kills = s.kills;
        run.score = r.score;
        run.fromStart = true;
        run.forEvent = !g_.liveEvents.active(static_cast<int64_t>(std::time(nullptr))).empty();  // 2.169.1: even a slower run counts there
        if (const OnlineAttempt* a = g_.online.recordRun(run, attemptId_, &replay)) online = *a;
    } else if (completed && recorder_.active() && recordMode_ != RecordMode::None && recordMode_ != RecordMode::Official) {
        recorder_.finish(*world_, r.time);
        ReplayData replay = recorder_.take();
        lastReplay_ = std::make_shared<ReplayData>(replay);
        std::vector<uint8_t> bytes = replay.encode();
        int64_t timeMs = static_cast<int64_t>(std::llround(static_cast<double>(r.time) * 1000.0));
        if (race_.active()) raceReplay = bytes;
        if (recordMode_ == RecordMode::Community) {
            g_.online.submitCommunityRun(levelId_, timeMs, s.deaths, attemptId_, std::move(bytes));
        } else if (const LevelEntry* e = g_.content.level(levelId_);
                   recordMode_ == RecordMode::EditorCompletion && e && e->source == ContentSource::User) {
            // Proof that this version of the level can be finished: required to publish it.
            fs::path base = Paths::userLevelsDir() / FileUtil::slugify(levelId_);
            fs::path rp = base;
            rp += ".completion.cprz";
            fs::path sp = base;
            sp += ".completion.json";
            Json side = {{"format", "cosmic.completion"}, {"gameplay_hash", gameplayHash_}, {"time_ms", timeMs},
                         {"deaths", s.deaths}, {"date", FileUtil::nowString()}};
            if (FileUtil::writeBinary(rp, bytes) && FileUtil::writeTextAtomic(sp, side.dump(1)) && (g_.achievements.stats().add("completion_proofs"), true))
                g_.online.notify(OnlineService::Notification::Kind::Success, "Fin de niveau enregistrée",
                                 "Cette version peut être publiée : ATELIER → Mes niveaux → Publier en ligne.");
        }
    } else if (!completed && race_.active() && recorder_.active()) {
        // EXTRÊME: a failed attempt is ranked by how far it went.
        recorder_.finishAttempt(*world_, r.time);
        ReplayData replay = recorder_.take();
        lastReplay_ = std::make_shared<ReplayData>(replay);
        raceReplay = replay.encode();
        if (!g_.saveReplayPath.empty() && FileUtil::writeBinary(Paths::fromUtf8(g_.saveReplayPath), raceReplay))
            Log::info("Replay enregistré : {} ({} octets)", g_.saveReplayPath, raceReplay.size());
    } else {
        recorder_.abort();
    }
    // Ghost Racing: the run against the ghosts ends; this run becomes my last ghost (and my
    // best one if faster), its segments join the history.
    if (completed) ghostRun_.finish(r.time);
    if (completed && !opt_.editorTest && !opt_.training) saveGhosts(r);
    noteAchievementStats(completed, &upd);
    std::optional<float> raceEstimate;
    if (race_.active()) {
        raceEstimate = raceScore(race_.layout(), race_.progress());
        sendRaceAttempt(completed, std::move(raceReplay));
    }
    if (completed) {
        std::string victory = g_.app.resources().soundPath("music/victory.ogg");
        if (!victory.empty()) g_.app.audio().playSound(victory, 0.9f, 1.0f, 0.0f, AudioBus::Music);
    }
    ResultsData data;
    data.run = r;
    data.update = upd;
    data.previous = previous;
    data.level = level_;
    data.failReason = world_->failReason();
    data.hardcore = level_.extreme && level_.oneLife() && !opt_.challenge && !opt_.bossTraining && !opt_.training && !opt_.editorTest;
    data.practice = world_->practiceRespawn();
    data.nextLevel = nextLevelId();
    data.editorTest = opt_.editorTest;
    data.replay = lastReplay_;
    data.fromOnline = opt_.fromOnline;
    data.fromWorkshop = workshop_ && !opt_.fromOnline;
    data.online = online;
    data.raceScore = raceEstimate;
    data.bossKills = bossFights_.kills();
    data.companion = companionGain_;
    companionGain_ = {};
    if (completed && !opt_.editorTest) {
        auto seg = std::make_shared<SegmentSummary>();
        seg->levelName = level_.name;
        seg->levelKey = GhostStore::levelKey(levelId_, ghostHash_);
        seg->levelId = levelId_;
        for (const std::string& id : runCheckpoints_) {
            std::string label;
            for (const LevelObject& o : level_.objects)
                if (o.id == id) label = o.propStr("label");
            seg->names.push_back(label.empty() ? "Point " + std::to_string(seg->names.size() + 1) : label);
        }
        seg->splits = r.splits;
        seg->time = r.time;
        const GhostRace& gr = ghostRun_.race();
        seg->bestSegments = gr.personalBestSegments();
        seg->pbSplits = gr.personalSplits();
        seg->pbTime = gr.personalTime();
        // 2.91: my best of each segment of this run before it, every source (the ONE Sum of Best).
        seg->bestSegments.clear();
        for (size_t i = 0; i <= runCheckpoints_.size() && runCheckpoints_.size() == r.splits.size(); ++i)
            seg->bestSegments.push_back(session_.bestAtStart(i == 0 ? std::string{} : runCheckpoints_[i - 1],
                                                             i < runCheckpoints_.size() ? runCheckpoints_[i] : std::string{}));
        if (seg->bestSegments.empty()) seg->bestSegments = gr.personalBestSegments();
        seg->sob = sobAtStart_;  // 2.91: the ONE Sum of Best when the run started
        // 2.60.3: the world record's splits (online, this version), shown by « Segments »: the
        // official leaderboard lists verified records only and says whose replay was verified.
        seg->levelHash = ghostHash_;
        if (recordMode_ == RecordMode::Official && fingerprint_) {
            seg->wrBoard = "/api/v1/leaderboards/level/" + levelId_ + "?category=ANY_PERCENT&limit=10&offset=0&period=all";
            seg->wrReplayBase = "/api/v1/records/";
        } else if (const Json* c = g_.online.communityInstall(levelId_); recordMode_ == RecordMode::Community && c && !jstr(*c, "id").empty()) {
            // 2.62.2: a community level too: its board lists checked records only (REPLAY_OK), each
            // with `has_replay`; its version is the installed one (the replay's hash is checked too).
            seg->wrBoard = "/api/v1/community/levels/" + jstr(*c, "id") + "/leaderboard?version=" + std::to_string(jget<int>(*c, "version", 0));
            seg->wrReplayBase = "/api/v1/community/records/";
        }
        for (int i = 0; i < gr.size(); ++i) {
            const GhostRace::Racer& g = gr.racer(i);
            std::string name = g.meta.sourceLabel();
            if (!g.meta.label.empty() && g.meta.label != "Moi") name += " · " + g.meta.label;
            seg->ghosts.push_back({name, g.meta.recordId, g.color, g.track.splits(), g.track.duration(), g.liveDelta, g.sameVersion});
        }
        data.segments = seg;
    }
    // 2.91: the run joins the ONE personal Sum of Best (every range it crossed whole), with its
    // exact replay (kept while one of its times is a best); after the summary above (« before it »).
    if (completed && lastReplay_ && lastReplay_->exact() && lastReplay_->levelHash == ghostHash_) attemptBytes = lastReplay_->encode();
    commitBests(completed ? r.time : -1.0f, attemptBytes.empty() ? nullptr : &attemptBytes);
    if (race_.active()) {
        data.raceBosses = race_.progress().bossesBeaten();
        data.raceBossTotal = static_cast<int>(race_.layout().bosses.size());
        data.raceKind = raceKind_;
        data.raceLevelId = raceLevelId_;
        data.raceVersion = raceVersion_;
        data.raceHash = raceHash_;
    }
    g_.app.pushScene(std::make_unique<ResultsScene>(g_, *this, std::move(data)));
}

void GameScene::update(float dt) {
    if (loadFailed_) {
        g_.ui.begin(g_.app, dt);
        if (g_.ui.backPressed() || g_.app.input().menuPressed(Action::MenuConfirm)) quitToMenu();
        return;
    }
    if (!world_) return;
    // 2.236.1: images read for the pause map's picture that were still being read when the pause closed: given back.
    if (g_.app.resources().smallHeld() > 0) g_.app.resources().releaseSmall();
    if (opt_.outremonde && (!omCoutures_.empty() || omCouture_ || omCoutureJob_.valid())) outremondeCoudre();  // grand monde, step 5
    // 2.95: a StartPos being prepared (its replay played up to it): nothing else meanwhile.
    if (preroll_) {
        InputManager& in = g_.app.input();
        if (in.menuPressed(Action::MenuBack) || in.menuPressed(Action::Pause)) {
            quitToMenu();
            return;
        }
        stepPreroll();
        return;
    }
    prepareSpare();  // 2.118: the next attempt's start, a little of each frame
    // The story of a giga boss whose fight just started, over the waiting run.
    if (!storyBoss_.empty()) {
        if (!storyOpen_) {
            if (auto story = makeBossStory(g_, storyBoss_)) {
                storyOpen_ = true;
                g_.app.pushScene(std::move(story));
            } else {
                storyBoss_.clear();
            }
        }
        if (storyOpen_) return;
    }
    if (!tutorialCard_.empty()) {
        if (!tutorialCardOpen_ && !g_.app.stackChangePending()) {  // leaving: the card would hold a game destroyed
            tutorialCardOpen_ = true;
            g_.app.pushScene(makeTutorialCard(g_, *this, tutorialCard_));
        }
        return;
    }
    // 2.65: the gamepad in use went away: the run and its chrono wait (no step) for it, another
    // pad or the keyboard (« MANETTE DÉBRANCHÉE », then 3, 2, 1).
    // Not once this scene is leaving (the pause would hold a game destroyed): the loss stays noted, for the next attempt.
    if (int lost = g_.app.input().lostPad(); lost != 0 && !g_.app.stackChangePending()) {
        g_.app.input().clearLostPad();
        const WorldState st = world_->state();
        if (!ended_ && !script_.active() && (st == WorldState::Playing || st == WorldState::Intro)) {
            g_.app.pushScene(makeDeviceLost(g_, *this, lost));
            return;
        }
    }
    syncPowerKeys();
    world_->update(dt);
    if (opt_.tutorial || opt_.outremondeEssai) {
        // 2.64: Bip floats a little behind Nova, above her shoulder (display only).
        const Player& pl = world_->player();
        const Vec2 target = pl.center() + Vec2{-pl.facing * 20.0f, -30.0f};
        if (!bipPlaced_ || distance(bipPos_, target) > 400.0f) bipPos_ = target;
        bipPlaced_ = true;
        bipPos_ = bipPos_ + (target - bipPos_) * (1.0f - std::exp(-dt * 3.5f));
        bipTime_ += dt;
    }
    // The pause map: what the camera has shown (display only, outside the simulation).
    if (explored_.cols == 0) explored_.reset(world_->level().bounds);
    if (opt_.outremonde) outremondeUpdate(dt);  // 2.191: only the rooms entered
    else explored_.mark(world_->camera().visibleArea(1920, 1080));
    // 2.132: a worker that failed never ends the game (2.131.0 crashed here): no route, then (WorkerResult.h).
    if (auto track = takeIfReady(trackFuture_, "Parcours du niveau")) {
        routeTrack_ = std::move(*track);
        if (g_.settings.gameplay.progressBar > 0) hud_.setProgressTrack(routeTrack_);
    }
    if (auto route = takeIfReady(raceRouteFuture_, "Parcours de la course")) race_.setRoute(std::move(*route));
    if (auto route = takeIfReady(challengeRouteFuture_, "Parcours du défi")) challengeTrack_.setRoute(std::move(*route));
    hud_.update(*world_, dt);
    // Collection (display only): trail, victory effect, creatures met.
    {
        const Player& pl = world_->player();
        bool fast = std::abs(pl.vel.x) > 150.0f || std::abs(pl.vel.y) > 420.0f;
        trail_.update(pl.center(), dt, fast && pl.alive() && world_->state() == WorldState::Playing);
        if (showCompanion()) {
            const RunStats& rs = world_->stats();
            companion_.update(pl.center(), pl.facing, pl.box.h, dt, rs.collectibles(), rs.deaths,
                              world_->state() == WorldState::Outro || world_->state() == WorldState::Completed);
        }
        // The victory effect starts as Nova reaches the exit (2.59: with the level's closing
        // scene, WorldState::Outro, no longer after it: its fade to the results hid the effect).
        if (victoryT_ < 0.0f && (world_->state() == WorldState::Outro || world_->state() == WorldState::Completed)) {
            victoryT_ = 0.0f;
            victoryAt_ = pl.box.bottomCenter();
        } else if (victoryT_ >= 0.0f) {
            victoryT_ += dt;
        }
        // 2.165: shooting stars, snow, shadows or fireworks while an event of Cosmic Online runs (never in a test or the tutorial).
        // shortcut: the solo levels only (not coop nor raids), until the event ambiance is wanted there too.
        if (!opt_.editorTest && !opt_.tutorial)
            eventAmbiance_.update(dt, g_.liveEvents, world_->camera().view(g_.app.renderer().width(), g_.app.renderer().height(), 1.0f),
                                  g_.app.resources(), g_.content.effects(), victoryT_, victoryAt_, level_.planet);
        if ((metTimer_ -= dt) <= 0.0f) {
            metTimer_ = 0.25f;
            if (!opt_.tutorial) noteCreaturesMet();  // 2.64: the tutorial's creatures are not the bestiary's
        }
    }
    InputManager& in = g_.app.input();
    if (opt_.outremonde && omPartie_ && !ended_) outremondeBarre(in);
    // « Mode concentré »: the reduced HUD chosen in the HUD editor (display only).
    if (in.menuPressed(Action::FocusToggle) && !ended_) {
        g_.settings.gameplay.focusMode = !g_.settings.gameplay.focusMode;
        g_.saveSettings();
        world_->hint(g_.settings.gameplay.focusMode ? "Mode concentré" : "HUD complet", 1.4f);
    }
    // 2.95: StartPos and measure points belong to training: in a run, said (never silently nothing).
    if (!opt_.training && !ended_ &&
        (in.menuPressed(Action::StartPosPlace) || in.menuPressed(Action::StartPosPrev) || in.menuPressed(Action::StartPosNext) ||
         in.menuPressed(Action::MeasurePlace)))
        world_->hint("Startpos et points de mesure : en entraînement (ENTRAÎNEMENT › Segments et enchaînements)", 2.5f);
    if (ghostRun_.active()) {
        ghostRun_.update(*world_, dt);
        // Quick toggle (G / left stick click): display only, never part of the run.
        if (in.menuPressed(Action::GhostToggle)) {
            // 2.113: kept (the setting « Afficher les fantômes »): the next attempt, the next run, as left here.
            setGhostsVisible(!ghostRun_.visible());
            world_->hint(ghostRun_.visible() ? "Fantômes affichés" : "Fantômes masqués", 1.4f);
        }
        if (ghostsHiddenHint_ && world_->state() == WorldState::Playing) {
            ghostsHiddenHint_ = false;
            if (!ghostRun_.visible()) world_->hint(Glyphs::keyAndButton(in, Action::GhostToggle) + " : afficher les fantômes (masqués)", 2.5f);
        }
    }
    // 2.117: « À VOUS », a moment after the hand-off of a launched start.
    if (handedFor_ >= 0.0f) handedFor_ += dt;
    // A power tablet with every slot taken: ask which power to keep (live play only; 2.117: in the
    // launched second, the replay's own answer). Not once this scene is leaving: the window would hold a game destroyed.
    if (!ended_ && world_->powerOffer() && !pendingChoice_ && !script_.active() && !launching() && !g_.app.stackChangePending()) {
        g_.app.pushScene(std::make_unique<PowerChoiceScene>(g_, *this));
        return;
    }
    if (!opt_.rideMount.empty() && !world_->player().mounted()) {
        // Screenshots (--ride): in the saddle at once; a capture never counts (as a training).
        if (const EnemyDefinition* d = g_.content.enemy(opt_.rideMount); d && d->mount) {
            world_->setTraining(true);
            Player& p = world_->player();
            p.mountUp(*world_, std::make_shared<const EnemyDefinition>(*d), d->mount->hp, d->mount->stamina, p.feet(), p.facing);
        }
        opt_.rideMount.clear();
    }
    if (!opt_.forceBossAttack.empty())
        if (Enemy* b = world_->activeBoss(); b && b->alive() && (b->state() == EnemyState::Chase || b->state() == EnemyState::Alert ||
                                                                 b->state() == EnemyState::Idle || b->state() == EnemyState::Patrol ||
                                                                 b->state() == EnemyState::Recover))  // 2.57: its rest cut short
            // 2.58: the Titan's presses and missiles shown one pattern at a time (as in the fight).
            if (!b->isTitan() || (world_->hazards().pressCount(b->uid()) == 0 && world_->hazards().missileCount(b->uid()) == 0 && !b->venting()))
                b->forceAttack(*world_, opt_.forceBossAttack);
    if (opt_.forceBossPhase > 0) forcedPhase_ = true;  // reached later, it stays a capture (no story)
    if (opt_.forceBossPhase > 0)
        if (Enemy* b = world_->activeBoss(); b && b->alive() && !b->dormant()) {
            // A capture never counts (boss statistics, achievements, records), as a training.
            world_->setTraining(true);
            const int n = static_cast<int>(b->def().phases.size());
            const int target = std::min(opt_.forceBossPhase, n) - 1;
            bool rebirthPending = false;
            const BossPhase* before = opt_.forceBossPhase <= n && target > 0 ? &b->def().phases[static_cast<size_t>(target - 1)] : nullptr;
            if (before && (before->rebirth > 0.0f || !before->phylactery.empty() || !before->stall.empty())) {
                // 2.56: a phase reached by a rebirth (the Phénix's « Cendres ») is reached as in the
                // fight: the boss burns to ashes at the end of the phase before, then is reborn into it.
                // 2.57: one reached by the Liche's phylactery too: its soul hidden in the crystal on
                // its altar (the capture shows it; the crystal broken, the phase begins).
                // 2.58: one reached by the Titan's stall too: stalled, its valves on their spots.
                if (b->inAshes() || b->warded() || b->stalled() || b->phaseIndex() >= target) {
                    opt_.forceBossPhase = 0;
                } else {
                    if (b->phaseIndex() < target - 1) jumpBossToPhase(*world_, *b, target - 1);
                    b->setWounds(b->maxHp() * (b->def().phases[static_cast<size_t>(target)].hpThreshold + 0.001f), target - 1);
                    DamageInfo d;
                    d.amount = b->maxHp() * 0.01f;
                    d.type = DamageType::Projectile;
                    d.source = b->center();
                    b->takeDamage(*world_, d);
                    rebirthPending = true;  // tried again next frame until it lies in its ashes (or hides its soul)
                }
            } else if (b->phaseIndex() < target) {
                jumpBossToPhase(*world_, *b, target);
            }
            if (opt_.forceBossPhase == 0 || rebirthPending) {
                // reached (its rebirth under way), or not yet
            } else if (opt_.forceBossPhase <= n || b->lastStand()) {
                opt_.forceBossPhase = 0;
            } else {
                // Its last stand: the last blow of the fight, as soon as it can be hurt.
                b->setWounds(1.0f, n - 1);
                DamageInfo d;
                d.amount = 1000.0f;
                d.type = DamageType::Projectile;
                d.source = b->center();
                b->takeDamage(*world_, d);
            }
        }
    // Not once this scene is leaving: pushed after the fade, the pause would hold a game already destroyed.
    const bool leaving = g_.app.stackChangePending();
    bool autoPause = !leaving && opt_.openPause && world_->state() == WorldState::Playing &&
                     (opt_.pauseAfter <= 0.0f || world_->timer().elapsed() >= opt_.pauseAfter);
    if (autoPause) opt_.openPause = false;
    if (!ended_ && !leaving && (in.menuPressed(Action::Pause) || autoPause)) {
        if (world_->state() == WorldState::Playing || world_->state() == WorldState::Intro) {
            g_.app.pushScene(std::make_unique<PauseScene>(g_, *this));
            return;
        }
    }
    // 2.91: training's StartPos and measure points (F5 to F8, View held + the d-pad); View
    // released alone restarts the attempt (from the StartPos in use).
    const bool padRestart = session_.update(in, dt);
    // Quick restart (contre-la-montre, training): « Recommencer », R or View by default (2.93: the
    // player's key and button; in training: the button on its release, held for the marks too).
    // Once: asked again while this scene is leaving, it would wait for the end of the fade, then replace the new attempt.
    const bool restartAsked = opt_.training ? in.keyPressedFor(Action::Restart) || padRestart : in.menuPressed(Action::Restart);
    if (!ended_ && !leaving && restartAsked &&
        world_->state() == WorldState::Playing &&
        (level_.timerMode == TimerMode::TimeAttack || opt_.training || opt_.bossTraining || opt_.challenge || world_->practiceRespawn())) {
        restart();
        return;
    }
    // Training: the segment ends at its checkpoint; the next attempt starts by itself.
    // (2.95: from a StartPos past that checkpoint, lit by the replay played up to it: never the end.)
    if (opt_.training && !ended_ && !opt_.trainingEnd.empty() && !endLitBefore_ && world_->checkpointId() == opt_.trainingEnd) trainingSegmentDone();
    // (The banner waits once this scene is leaving: its end, or « continuer » again, would restart the new attempt too.)
    if (segmentBanner_ > 0.0f && !leaving) {
        segmentBanner_ -= dt;
        if (segmentBanner_ <= 0.0f || in.menuPressed(Action::MenuConfirm)) restart();
    }
    // Boss training: its end screen, once the boss's fall (or the player's) has been seen and
    // the level's messages (the boss's name...) are gone, so that nothing shows under it.
    // Never over a game that is leaving (no test: out of reach as long as this delay outlasts the fades, a matter of tuning).
    if (bossTrainingEnd_ && (bossTrainingDelay_ -= dt) <= 0.0f && (world_->messages().empty() || bossTrainingDelay_ < -4.0f) &&
        !g_.app.stackChangePending()) {
        g_.app.pushScene(makeBossTrainingEnd(g_, *this, *bossTrainingEnd_));
        bossTrainingEnd_.reset();
    }
}

SectionTrainingStart GameScene::trainingStart() const {
    // 2.95: from a StartPos, the start of the replay played up to it (its setup), which the attempt
    // goes on from: its own replay starts the same way (2.117: a launched start too).
    if (sobStart_) return sobSetup_;
    SectionTrainingStart s;
    s.checkpointId = opt_.trainingCheckpoint;  // 2.117: a standing start there (no launched start)
    if (opt_.spawn) {
        s.hasSpawn = true;
        s.spawn = *opt_.spawn;
    }
    s.powers = opt_.trainingPowers;
    s.powersChosen = opt_.trainingPowersChosen;
    return s;
}

void GameScene::startTraining() {
    // At its checkpoint (reached silently: the timer's first split), with its powers: the same
    // function sets up its replay (2.60.3), so that it plays again exactly.
    applySectionTraining(*world_, trainingStart());
}

void GameScene::trainingSegmentDone() {
    ended_ = true;
    const float total = world_->timer().elapsed();  // the attempt's chronometer (2.117: a launched start's, that replay's)
    // The segment's comparison is its last split (the run itself is not over: no finish).
    if (opt_.trainingEnd.empty()) ghostRun_.finish(total);  // a segment ending at the exit (its time origin taken off)
    // 2.91: the range's best before (every source: the ONE Sum of Best), then the attempt joins
    // it with its exact replay (this computer only): every range it counts.
    trainingBestBefore_ = opt_.trainingStartPos ? -1.0f : session_.bestAtStart(opt_.trainingCheckpoint, opt_.trainingEnd);
    trainingNewBest_ = false;
    std::vector<uint8_t> replay;
    if (recordMode_ == RecordMode::Training && recorder_.active()) {
        recorder_.finish(*world_, total);
        ReplayData rd = recorder_.take();
        if (rd.exact()) replay = rd.encode();
    }
    const PersonalBests::Added added = commitBests(opt_.trainingEnd.empty() ? total : -1.0f, replay.empty() ? nullptr : &replay);
    // 2.95: the range's time runs from its entry (2.117: a launched start's hand-off), never from the
    // start of the attempt; an entry not seen (passed before a fall beyond it) counts nothing.
    const float t = opt_.trainingStartPos ? total - attemptStart_ : session_.rangeTime(total);
    entryMissed_ = t < 0.0f;
    // This session's attempts (per range, and per StartPos: an attempt from one is not the range's).
    std::string key = levelId_ + ":" + opt_.trainingCheckpoint + ":" + opt_.trainingEnd +
                      (opt_.trainingStartPos ? ":sp" + std::to_string(opt_.trainingStartPosId) : std::string());
    std::vector<float>& tries = g_.trainingAttempts[key];
    segmentBest_ = tries.empty() ? -1.0f : *std::min_element(tries.begin(), tries.end());
    if (t >= 0.0f) {
        tries.push_back(t);
        if (tries.size() > 50) tries.erase(tries.begin());
    }
    segmentTime_ = t;
    if (!opt_.trainingStartPos && t >= 0.0f) {
        const PersonalBests::Range range{opt_.trainingCheckpoint, opt_.trainingEnd};
        trainingNewBest_ = std::find(added.newBests.begin(), added.newBests.end(), range) != added.newBests.end();
        // The statistics' segment times (they travel with the copy of the progression): the range
        // when the rules count it (2.146.2: from a launched or standing start too).
        if (playStats_ && !session_.chain() && session_.firstCounts()) playStats_->noteTrainingSegment(opt_.trainingCheckpoint, opt_.trainingEnd, t);
    }
    segmentBanner_ = 3.0f;
    g_.uiSound(t >= 0.0f && (trainingNewBest_ || segmentBest_ < 0.0f || t < segmentBest_) ? "medal" : "ui_confirm", 0.6f);
}

void GameScene::applyCosmetics() {
    // The equipped suit: the same sheet recoloured (assets/sprites/player/suits, or at run time
    // for a suit created on Cosmic Online). Display only: the simulation never sees it.
    suitTexture_ = g_.suitSheet(g_.cosmeticLook("suit"));
    world_->player().skin = suitTexture_ ? suitTexture_.get() : nullptr;
    trailLook_ = g_.cosmeticLook("trail");
    victoryLook_ = g_.cosmeticLook("victory");
    trail_.reset();
    companion_.reset();
    victoryT_ = -1.0f;
}

bool GameScene::showCompanion() const {
    return world_ && g_.companion.hatched && g_.companion.shown && !opt_.tutorial && !opt_.outremondeEssai;  // the tutorials have Bip
}

void GameScene::noteCreaturesMet() {
    // A creature enters the gallery once it has been on screen, awake, in a level (never in a
    // training run). L'Outremonde (a training for everything else) has its own bestiary, in its own save: a creature
    // of this world, awake, on screen, in the room where Nova is.
    const bool om = opt_.outremonde;
    const bool premiere = om && omSave_.vues.empty();
    if (om ? (omAgain_ || omRoom_ < 0 || omRoom_ >= static_cast<int>(omLayout_.rooms.size())) : world_->training()) return;
    Rect seen = world_->camera().visibleArea(g_.app.renderer().width(), g_.app.renderer().height());
    if (om) seen = seen.intersection(omLayout_.rooms[static_cast<size_t>(omRoom_)].rect);  // not one glimpsed next door
    bool neuve = false;
    for (const auto& e : world_->enemies()) {
        if (!e->alive() || e->dormant() || e->disguised() || !seen.intersects(e->box)) continue;  // a mimic: once it has shown itself
        const std::string& id = e->def().id;
        if (!om) {
            if (g_.collection.met.insert(id).second) collectionDirty_ = true;
        } else if (!e->def().outremonde.empty() && omSave_.vues.insert(id).second) {
            omNeuves_.insert(id);
            neuve = true;
        }
    }
    if (neuve) outremondeSave();  // only at a first meeting
    // The very first one of a game: where they are kept is said (the trial has no bestiary), once the screen is free of
    // any other notice and no guardian is fought.
    if (neuve && premiere && !opt_.outremondeEssai) omMotBestiaire_ = true;
    if (omMotBestiaire_ && !world_->activeBoss() && world_->messages().empty()) {
        omMotBestiaire_ = false;
        world_->hint("Créature rencontrée : elle est dans ton bestiaire (pause, onglet « Bestiaire »).", 6.0f);
    }
}

std::vector<outremonde::Fiche> GameScene::outremondeBestiaire() const {
    if (!opt_.outremonde || !opt_.level) return {};
    const outremonde::Monde monde = outremonde::Monde::lire();  // the other files' guardians too (once: the pause reads it once)
    return outremonde::bestiaire(g_.content, *opt_.level, omSave_, &monde);
}

void GameScene::render(float alpha) {
    HudArt art(g_.app.renderer(), g_.app.resources());
    Renderer& r = g_.app.renderer();
    g_.ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
    bannerOk_ = false;  // set again at the end of a frame of play
    if (loadFailed_ || !world_) {
        art.flat({0, 0, static_cast<float>(r.width()), static_cast<float>(r.height())}, 0.0f, {8, 10, 20, 255});
        g_.ui.label("Impossible de charger le niveau", {g_.ui.screenW() * 0.5f, g_.ui.screenH() * 0.42f}, 40,
                    g_.ui.theme().danger, Align::Center, FontFace::Title, VAlign::Middle);
        g_.ui.label(loadError_, {g_.ui.screenW() * 0.5f, g_.ui.screenH() * 0.5f}, 24, g_.ui.theme().text, Align::Center,
                    FontFace::Body, VAlign::Middle);
        return;
    }
    if (preroll_) {
        drawPreroll();  // 2.95: « Préparation de la startpos… »
        return;
    }
    if (ended_ && opt_.outremondeEssai && world_->state() == WorldState::Completed) {
        // L'Antichambre finished: black under its film while it closes (an outro skipped has no black of its own).
        art.flat({0, 0, static_cast<float>(r.width()), static_cast<float>(r.height())}, 0.0f, {0, 0, 0, 255});
        return;
    }
    // A world that waits (a card, a story, a choice) is shown where it stopped: no interpolation
    // between its last two steps, which would make it tremble at a high frame rate.
    if (worldStill_) alpha = 1.0f;
    WorldView view = world_->camera().view(r.width(), r.height(), alpha);
    RenderOptions opt;
    opt.lighting = g_.settings.graphics.dynamicLighting;
    opt.debug = g_.app.debugOverlay;
    opt.threats = hud_.threatProbe(*world_, g_.settings.gameplay);  // 2.60: the HUD fades over the boss's attacks
    renderer_.render(r, g_.app.resources(), *world_, view, alpha, opt);
    if (opt_.tutorial || opt_.outremondeEssai) drawTutorialWorld(view, alpha);  // 2.64: Bip, the sleeping creatures' « z »
    if (ghostRun_.active()) ghostRun_.drawWorld(r, view, world_->player().anim.set(), world_->bodiesAlpha(alpha));
    session_.drawWorld(r, view, world_->player().anim.set());  // 2.91: the StartPos, the measure gates
    trail_.draw(r, trailLook_, true);
    if (opt_.outremonde && (omCompanions_.active() || !showCompanion()))  // L'Outremonde: where its role takes it, with its effects; those asleep at the niche
        omCompanions_.drawWorld(r, g_.app.resources(), *world_, view, alpha, g_.companion, companion_.mood());
    else if (showCompanion()) companion_.draw(r, view, companionPose(g_.companion));  // 2.160: over the world, under the HUD
    eventAmbiance_.render(r, view);  // 2.165
    if (victoryT_ >= 0.0f) drawVictoryFx(r, victoryLook_, victoryAt_, victoryT_, true);
    {
        // 2.129: what this scene draws over the world after the HUD (where it was at the last frame): the floating bars of
        // the bosses keep off it as off the HUD's blocks.
        UIContext& ui = g_.ui;
        std::vector<Rect> avoid{bossArrowRect_, trainingRefsRect_, trainingTagRect_};
        avoid.insert(avoid.end(), enemyArrowAreas_.begin(), enemyArrowAreas_.end());
        omArrowsWas_.assign(enemyArrowAreas_.begin(), enemyArrowAreas_.end());
        omArrowsWas_.push_back(bossArrowRect_);
        avoid.insert(avoid.end(), session_.drawn().begin(), session_.drawn().end());
        if (ghostRun_.active()) avoid.push_back(ghostRun_.hudRect());
        if (bannerShown()) avoid.push_back(trainingBannerRect_);
        if (opt_.challenge) avoid.push_back({0.0f, ui.screenH() - ui.s(48), ui.screenW() * 0.5f + ui.s(30), ui.s(48)});
        if (!fps_.rect().empty()) avoid.push_back(fps_.rect());  // 2.132: the FPS (its place of the last frame)
        if (!omFormes_.badge().empty()) avoid.push_back(omFormes_.badge());  // Outremonde, étape 3: the form's badge
        if (!omCompanionBadge_.empty()) avoid.push_back(omCompanionBadge_);  // étape 5: the companion's badge
        hud_.setWorldLabelAvoid(std::move(avoid));
    }
    // A challenge has its own rules: the level's record is no reference for it.
    hud_.render(g_.ui, *world_, view, opt_.challenge ? nullptr : g_.records.get(levelId_), g_.settings.gameplay);
    // 2.132: the FPS, placed off the HUD and the banners that stay (what moves keeps off it below).
    fps_.layout(g_.ui, g_.settings.graphics.showFps, fpsTaken());
    // The ghosts' HUD: not under the results screen (nor under its notifications).
    if (ghostRun_.active() && !world_->cinematic().active() && world_->state() != WorldState::Intro && (!ended_ || opt_.training)) {
        const GameplaySettings& gs = g_.settings.gameplay;
        std::vector<Rect> keepOut;
        for (int e = 0; e < kHudElements; ++e) {
            auto el = static_cast<HudElement>(e);
            if (el != HudElement::Splits && hudVisible(gs, el)) keepOut.push_back(hud_.area(g_.ui, *world_, el, hud_.place(g_.ui, *world_, gs, el)));
        }
        // Section training: the ghosts' names never go under its references, its tag or the
        // banner of an attempt (their places of the previous frame).
        if (opt_.training) {
            keepOut.push_back(trainingRefsRect_);
            keepOut.push_back(trainingTagRect_);
            if (bannerShown()) keepOut.push_back(trainingBannerRect_);
        }
        keepOut.insert(keepOut.end(), session_.drawn().begin(), session_.drawn().end());  // 2.91: training's panels
        for (const Hud::BossTag& t : hud_.bossTags()) keepOut.push_back(t.box);          // 2.129: the bosses' floating bars
        // Nor under the arrows towards the enemies out of view (2.52, their places of the previous frame).
        keepOut.insert(keepOut.end(), enemyArrowAreas_.begin(), enemyArrowAreas_.end());
        if (!fps_.rect().empty()) keepOut.push_back(fps_.rect());  // 2.132
        Hud::Place sp = hud_.place(g_.ui, *world_, gs, HudElement::Splits);
        ghostRun_.drawHud(g_.ui, view, hud_.area(g_.ui, *world_, HudElement::Splits, sp), sp.k, hudVisible(gs, HudElement::Splits), keepOut.data(),
                          static_cast<int>(keepOut.size()), hud_.opacity(HudElement::Splits));
        hud_.setDrawn(HudElement::Splits, ghostRun_.boxDrawn());  // 2.60: it fades like the HUD's blocks
    }
    {
        // 2.60: in a boss arena that fits the view, the camera keeps the vault under the HUD's top
        // blocks and the floor above its bottom ones, as far as the arena's spare height allows
        // (where they were really drawn; display only).
        const float H = g_.ui.screenH();
        float top = 0.0f, bottom = 0.0f;
        for (int i = 0; i < Hud::kFadeBlocks; ++i) {
            const Rect& d = hud_.drawn(i);
            if (d.w <= 0.0f || d.h <= 0.0f) continue;
            if (d.y < H * 0.15f) top = std::max(top, d.bottom());
            else if (d.bottom() > H * 0.85f) bottom = std::max(bottom, H - d.y);
        }
        world_->camera().setScreenMargins(top, bottom);
    }
    drawBossArrow(view);
    drawEnemyArrows(view);
    drawPowerNames(view);  // 2.81.2: the names of the powers over their tablets
    if (opt_.training || opt_.bossTraining || (world_ && world_->practiceRespawn())) drawTrainingBanner();
    else if (opt_.challenge && !ended_) drawChallengeBanner();
    {
        // 2.91: training's panels (the StartPos in use, the measure, an enchaînement's splits, a gold
        // segment), clear of everything drawn above.
        const GameplaySettings& gs = g_.settings.gameplay;
        std::vector<Rect> keep;
        for (int e = 0; e < kHudElements; ++e) {
            auto el = static_cast<HudElement>(e);
            if (!hudVisible(gs, el)) continue;
            Rect a = hud_.area(g_.ui, *world_, el, hud_.place(g_.ui, *world_, gs, el));
            if (a.w > 0.0f && a.h > 0.0f) keep.push_back(a);
        }
        for (int k = 0; k < Hud::kFadeBlocks; ++k) keep.push_back(hud_.drawn(k));
        if (ghostRun_.active() && ghostRun_.visible()) keep.push_back(ghostRun_.hudRect());
        keep.push_back(bossArrowRect_);
        keep.insert(keep.end(), enemyArrowAreas_.begin(), enemyArrowAreas_.end());
        if (opt_.training) {
            keep.push_back(trainingRefsRect_);
            keep.push_back(trainingTagRect_);
            if (bannerShown()) keep.push_back(trainingBannerRect_);
            // The training's line at the bottom left (its keys).
            const float bfs = std::max(15.0f, 11.5f / g_.ui.s(1.0f));
            keep.push_back({0.0f, g_.ui.screenH() - g_.ui.s(16) - g_.ui.s(bfs + 18) * 2.0f, g_.ui.screenW() * 0.62f + g_.ui.s(16),
                            g_.ui.s(16) + g_.ui.s(bfs + 18) * 2.0f});
        }
        if (!fps_.rect().empty()) keep.push_back(fps_.rect());  // 2.132
        if (!world_->cinematic().active() && world_->state() != WorldState::Intro) session_.drawHud(g_.ui, *world_, view, std::move(keep));
    }
    if (opt_.outremonde) {
        // Étape 3: the form she is in, the wheel while it is open — after everything this scene draws over the world
        // (the arrows and the powers' names keep off the badge, and are not drawn under an open wheel).
        std::vector<Rect> taken;
        hud_.occupied(taken);
        // (Its own place of the frame before is among them — what the bosses' bars keep off: not in its own way.)
        std::erase_if(taken, [was = omFormes_.badge()](const Rect& r) { return r == was; });
        // Nor the arrows: they keep off the badge themselves (it would jump aside each time one comes near).
        std::erase_if(taken, [&](const Rect& r) { return std::find(omArrowsWas_.begin(), omArrowsWas_.end(), r) != omArrowsWas_.end(); });
        const bool film = world_->cinematic().active() || world_->state() == WorldState::Intro;
        omFormes_.draw(g_.ui, world_->player(), taken, g_.ui.acceptsInput() && !ended_ && world_->state() == WorldState::Playing && !film,
                       !g_.settings.gameplay.focusMode && !film);
        omCompanionBadge_ = {};
        // (Not under an open wheel: its parchment takes the screen, like the level's messages.)
        if (omCompanions_.active() && !ended_ && !film && !g_.settings.gameplay.focusMode && !omFormes_.wheelShown()) {
            // Étape 5: the companion's badge, in its corner; it keeps off the blocks of the HUD as their player placed them
            // and off the form's badge — the bosses' bars, the arrows and the names keep off it (its place above).
            std::vector<Rect> blocks;
            for (int k = 0; k < Hud::kFadeBlocks; ++k) blocks.push_back(hud_.drawn(k));
            if (!fps_.rect().empty()) blocks.push_back(fps_.rect());
            if (!omFormes_.badge().empty()) blocks.push_back(omFormes_.badge());
            omBadgeNova_ = Hud::novaOnScreen(*world_, view);
            omCompanionBadge_ = omCompanions_.drawHud(g_.ui, g_.app.resources(), blocks, omBadgeNova_);
        }
    }
    // The banner of an online invitation (OnlineToasts, drawn after this scene): where this frame put what matters,
    // and Nova and the boss; none over a cinematic, a story, a tutorial card or the end of the run.
    bannerAvoid_.clear();
    bannerOk_ = !world_->cinematic().active() && world_->state() != WorldState::Intro && storyBoss_.empty() && !tutorialCardOpen_ &&
                (!ended_ || opt_.training) && !world_->player().formes().wheel;  // nor over the open wheel of the forms
    if (bannerOk_) {
        hud_.occupied(bannerAvoid_);
        for (const Rect& t : fpsTaken())
            if (t.w > 0.0f && t.h > 0.0f) bannerAvoid_.push_back(t);
        bannerAvoid_.push_back(bossArrowRect_);
        bannerAvoid_.insert(bannerAvoid_.end(), enemyArrowAreas_.begin(), enemyArrowAreas_.end());
        bannerAvoid_.insert(bannerAvoid_.end(), session_.drawn().begin(), session_.drawn().end());
        if (opt_.outremonde && !omFormes_.badge().empty()) bannerAvoid_.push_back(omFormes_.badge());  // étape 3: the form's badge
        if (opt_.outremonde && !omCompanionBadge_.empty()) bannerAvoid_.push_back(omCompanionBadge_);  // étape 5: the companion's
        if (bannerShown()) bannerAvoid_.push_back(trainingBannerRect_);
        bannerAvoid_.push_back(Hud::novaOnScreen(*world_, view));
        bannerAvoid_.push_back(Hud::bossOnScreen(*world_, view));
    }
    fps_.draw(g_.ui);  // 2.132: last, over everything
}

bool GameScene::notificationAvoid(std::vector<Rect>& out) const {
    if (!bannerOk_) return false;
    for (const Rect& r : bannerAvoid_)
        if (r.w > 0.0f && r.h > 0.0f) out.push_back(r);
    return true;
}

std::vector<Rect> GameScene::fpsTaken() {
    // What stays on screen: the HUD's blocks where they are placed (and where they were drawn), the ghosts'
    // box, the training's tag and references, the banners at the bottom left (training, practice, challenge).
    UIContext& ui = g_.ui;
    std::vector<Rect> t;
    const GameplaySettings& gs = g_.settings.gameplay;
    for (int e = 0; e < kHudElements; ++e) {
        auto el = static_cast<HudElement>(e);
        if (!hudVisible(gs, el)) continue;
        const Rect a = hud_.area(ui, *world_, el, hud_.place(ui, *world_, gs, el));
        if (a.w > 0.0f && a.h > 0.0f) t.push_back(a);
    }
    for (int k = 0; k < Hud::kFadeBlocks; ++k) t.push_back(hud_.drawn(k));
    if (ghostRun_.active()) t.push_back(ghostRun_.hudRect());
    t.push_back(trainingTagRect_);
    t.push_back(trainingRefsRect_);
    if (opt_.training || opt_.bossTraining || world_->practiceRespawn() || opt_.challenge) {
        const float bfs = std::max(15.0f, 11.5f / ui.s(1.0f));  // the banners' text (drawTrainingBanner)
        const float lines = opt_.training ? 2.0f : 1.0f;        // a section training: its keys above its tag
        const float bh = ui.s(16) + ui.s(bfs + 18) * lines + ui.s(6);
        t.push_back({0.0f, ui.screenH() - bh, ui.screenW() * 0.62f + ui.s(16), bh});
    }
    return t;
}

void GameScene::drawTutorialWorld(const WorldView& view, float /*alpha*/) {
    Renderer& r = g_.app.renderer();
    // The sleeping creatures of the garden: their « z » (display only).
    for (const auto& e : world_->enemies()) {
        if (!e->alive() || !e->def().tutorial || e->def().isBoss) continue;
        const Vec2 top = view.toScreen({e->box.center().x, e->box.y});
        for (int i = 0; i < 2; ++i) {
            const float f = std::fmod(bipTime_ * 0.6f + i * 0.5f, 1.0f);
            const float s = view.scale * (4.0f + 3.0f * f);
            const Vec2 c{top.x + view.scale * (4.0f + 8.0f * f), top.y - view.scale * (6.0f + 16.0f * f)};
            drawSleepZ(r, c, s, Color{255, 255, 255, 255}.withAlphaF(0.85f * (1.0f - f)));
        }
    }
    // Bip, by Nova (not while she is hidden: the intro, a respawn).
    if (bipPlaced_ && world_->player().state() != PlayerState::Hidden)
        drawBip(r, view.toScreen(bipPos_), 14.0f * view.scale, bipTime_);
}

void GameScene::drawTrainingBanner() {
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    const float W = ui.screenW();
    const bool practice = !opt_.bossTraining && !opt_.training && world_ && world_->practiceRespawn();
    if (opt_.bossTraining || practice) {
        // Boss training, or a hardcore level played with respawns (2.48): what this run is,
        // always in view (bottom left), in a dark pill.
        const std::string tag = (practice ? "Entraînement avec réapparitions — hors classements, aucun record · chutes : " +
                                                std::to_string(world_->stats().deaths)
                                          : std::string("Entraînement — ne compte pas pour les succès ni les statistiques")) +
                                (world_->invincible() ? std::string(" · INVINCIBLE") : std::string());
        const std::string keys = restartHint(g_.app.input());  // R as the keyboard layout names it (2.93: the player's key)
        float fs = std::max(15.0f, 11.5f / ui.s(1.0f));
        const float room = W * 0.62f;
        float tw = ui.text().measure(tag, FontFace::Bold, ui.s(fs)).x;
        float kw = ui.text().measure(keys, FontFace::Body, ui.s(fs)).x;
        if (tw + kw + ui.s(52) > room) {
            fs = ui.fitFont(tag + "      " + keys, FontFace::Bold, fs, room - ui.s(52), 0.7f);
            tw = ui.text().measure(tag, FontFace::Bold, ui.s(fs)).x;
            kw = ui.text().measure(keys, FontFace::Body, ui.s(fs)).x;
        }
        Rect pill{ui.s(16), ui.screenH() - ui.s(16) - ui.s(fs + 18), std::min(room, tw + kw + ui.s(52)), ui.s(fs + 18)};
        art.panel(pill, pill.h * 0.5f, Color{8, 12, 26, 215});
        art.rim(pill, pill.h * 0.5f, ui.theme().warm.withAlpha(170), std::max(1.0f, ui.s(1.5f)));
        Vec2 ts = ui.label(ui.elide(tag, FontFace::Bold, fs, pill.w - ui.s(28)), {pill.x + ui.s(14), pill.center().y}, fs, ui.theme().warm,
                           Align::Left, FontFace::Bold, VAlign::Middle);
        float kx = pill.x + ui.s(14) + ts.x + ui.s(24);
        if (kx + kw <= pill.right() - ui.s(10))
            ui.label(keys, {kx, pill.center().y}, fs, ui.theme().textDim, Align::Left, FontFace::Body, VAlign::Middle);
        return;
    }
    // Always: what this run is (no record), at the bottom left; 2.91: an enchaînement, an attempt
    // from a StartPos, and the keys of the StartPos and the measure points above it.
    const float H = ui.screenH();
    const float fs = std::max(15.0f, 11.5f / ui.s(1.0f));
    std::string what = "ENTRAÎNEMENT · ";
    if (opt_.trainingStartPos) {
        const int rank = g_.startPositions.rank(levelKey(), opt_.trainingStartPosId);
        what += rank >= 0 ? "DEPUIS SP " + std::to_string(rank + 1) + " · " : std::string("DEPUIS UNE STARTPOS · ");
    } else {
        if (session_.chain())
            what = "ENCHAÎNEMENT · " + session_.pointName(opt_.trainingCheckpoint, true) + " → " + session_.pointName(opt_.trainingEnd, false) + " · ";
        // 2.117: how the attempt starts (its first segment never counts then).
        if (session_.launched()) what += "DÉPART LANCÉ · ";
        else if (session_.standing()) what += "DÉPART ARRÊTÉ · ";
    }
    std::string tag = what + (world_ && world_->invincible() ? "INVINCIBLE · " : "") + "hors classement · " + restartHint(g_.app.input()) +
                      (opt_.trainingStartPos ? " depuis la startpos" : "");
    std::string shownTag = ui.elide(tag, FontFace::Bold, fs, W * 0.6f);
    Vec2 ts = ui.label(shownTag, {ui.s(24), H - ui.s(28)}, fs, ui.theme().warm, Align::Left, FontFace::Bold, VAlign::Middle);
    Rect tagRect{ui.s(24), H - ui.s(28) - ts.y * 0.5f, ts.x, ts.y};
    if (const std::string keys = session_.keysLine(g_.app.input()); !keys.empty()) {
        const float kf = std::max(13.0f, 11.5f / ui.s(1.0f));
        const std::string shownKeys = ui.elide(keys + " · Pause › Startpos et mesures", FontFace::Body, kf, W * 0.6f);
        const Vec2 ks = ui.label(shownKeys, {ui.s(24), tagRect.y - ui.s(6) - ui.s(kf) * 0.6f}, kf, ui.theme().textDim, Align::Left, FontFace::Body,
                                 VAlign::Middle);
        const Rect keysRect{ui.s(24), tagRect.y - ui.s(6) - ui.s(kf) * 0.6f - ks.y * 0.5f, ks.x, ks.y};
        tagRect = {tagRect.x, keysRect.y, std::max(tagRect.w, keysRect.w), tagRect.bottom() - keysRect.y};
    }
    // The end of an attempt: centred, above the middle (its place is kept clear even before).
    const float bw = std::min(ui.s(680), W - ui.s(40));
    struct Line {
        std::string text;
        Color color;
        bool bold = false;
    };
    std::vector<Line> lines;  // under the time, each on its own line
    if (segmentTime_ >= 0.0f) {
        const UITheme& th = ui.theme();
        // 2.91: against the range's best of every source (the ONE Sum of Best).
        const std::string kind = session_.chain() ? "Nouveau record de cet enchaînement !" : "Nouveau meilleur segment !";
        if (trainingNewBest_)
            lines.push_back({trainingBestBefore_ > 0.0f ? kind + " (" + formatGhostDelta(segmentTime_ - trainingBestBefore_) + ")" : kind, th.success, true});
        else if (trainingBestBefore_ > 0.0f)
            lines.push_back({(session_.chain() ? "Record de l'enchaînement " : "Meilleur segment ") + formatGhostTime(trainingBestBefore_) + " (" +
                                 formatGhostDelta(segmentTime_ - trainingBestBefore_) + ")",
                             th.textDim, false});
        // 2.146.2: a training counts in the Sum of Best (launched and standing starts included);
        // when it does not, why.
        if (!opt_.trainingStartPos && !session_.firstCounts()) {
            std::string why = world_->invincible()                        ? "Invincible : temps d'entraînement, non compté dans la SOB"
                              : session_.powersAhead() && session_.fairFrom() < 0 ? "Pouvoir que la route ne donne pas : non compté dans la SOB"
                              : session_.powersAhead() && session_.chain()
                                  ? "Pouvoir pas encore obtenu ici : les segments avant sa tablette ne comptent pas"
                              : session_.powersAhead() ? "Pouvoir pas encore obtenu ici : temps d'entraînement, non compté dans la SOB"
                                                       : "Temps d'entraînement, non compté dans la SOB";
            lines.push_back({why, th.warm, false});
        }
        std::string refs;
        if (opt_.trainingPbSegment > 0.0f && !session_.chain() && !opt_.trainingStartPos)
            refs = std::string("Dans mon record ") + formatGhostDelta(segmentTime_ - opt_.trainingPbSegment);
        if (session_.sobNow() > 0.0f) refs += (refs.empty() ? "" : "   ·   ") + std::string("SOB ") + formatGhostTime(session_.sobNow());
        if (refs.empty()) refs = "Somme des meilleurs : pas encore complète";
        lines.push_back({refs, th.text, false});
        std::string more;
        const GhostRace& gr = ghostRun_.race();
        if (!gr.empty() && !gr.splits().empty() && gr.splits().back().comparable) {
            float d = gr.splits().back().delta;
            if (gr.splits().back().ghostSegment >= 0.0f) d = gr.splits().back().segment - gr.splits().back().ghostSegment;
            more = formatGhostDelta(d) + " sur le fantôme   ·   ";
        }
        const std::vector<float>& tries = g_.trainingAttempts[levelId_ + ":" + opt_.trainingCheckpoint + ":" + opt_.trainingEnd +
                                                             (opt_.trainingStartPos ? ":sp" + std::to_string(opt_.trainingStartPosId) : std::string())];
        more += std::to_string(tries.size()) + (tries.size() > 1 ? " essais cette séance" : " essai cette séance");
        lines.push_back({more, th.textDim, false});
    }
    const float lineH = ui.s(fs + 13.0f);
    const float bh = segmentTime_ < 0.0f ? ui.s(110) : ui.s(70) + lineH * static_cast<float>(lines.size()) + ui.s(46);
    const Rect b = Rect::fromCenter({W * 0.5f, H * 0.36f}, {bw, bh});
    trainingTagRect_ = tagRect;
    trainingBannerRect_ = b;
    // 2.91: an enchaînement shows its splits instead (TrainingSession); an attempt from a StartPos
    // its StartPos.
    if (!session_.chain() && !opt_.trainingStartPos) drawTrainingRefs(tagRect, b);
    else trainingRefsRect_ = {};
    if (segmentBanner_ <= 0.0f) {
        // 2.117: the launched second (« DÉPART LANCÉ », its countdown), then « À VOUS », at its place.
        if (bannerShown()) drawLaunchBanner(b);
        return;
    }
    art.panel(b, ui.s(14), Color{8, 12, 26, 225});
    art.rim(b, ui.s(14), ui.theme().accent.withAlpha(140), ui.s(2));
    const float room = b.w - ui.s(40);
    if (segmentTime_ < 0.0f) {
        std::string miss = entryMissed_ ? "Entrée du segment non vue : essai non compté" : "Essai manqué : on recommence";
        ui.label(miss, b.center(), ui.fitFont(miss, FontFace::Bold, 26, room), ui.theme().text, Align::Center, FontFace::Bold, VAlign::Middle);
        return;
    }
    std::string head = (session_.chain()               ? "ENCHAÎNEMENT  "
                        : opt_.trainingStartPos        ? "DEPUIS LA STARTPOS  "
                        : !session_.firstCounts()      ? "TEMPS D'ENTRAÎNEMENT  "
                                                       : "SEGMENT  ") +
                       formatGhostTime(segmentTime_);
    ui.label(head, {b.center().x, b.y + ui.s(38)}, ui.fitFont(head, FontFace::Title, 34, room), ui.theme().text, Align::Center,
             FontFace::Title, VAlign::Middle);
    float y = b.y + ui.s(70) + lineH * 0.5f;
    for (const Line& l : lines) {
        FontFace face = l.bold ? FontFace::Bold : FontFace::Body;
        float f = ui.fitFont(l.text, face, fs + 3.0f, room, 0.75f);
        ui.label(ui.elide(l.text, face, f, room), {b.center().x, y}, f, l.color, Align::Center, face, VAlign::Middle);
        y += lineH;
    }
    ui.label("Nouvel essai…", {b.center().x, b.bottom() - ui.s(26)}, fs, ui.theme().accent, Align::Center, FontFace::Body, VAlign::Middle);
}

GameScene::TrainingLayout GameScene::trainingLayout() const {
    TrainingLayout l;
    l.bannerShown = bannerShown();
    l.banner = trainingBannerRect_;
    l.tag = trainingTagRect_;
    l.refs = trainingRefsRect_;
    l.panels = session_.drawn();
    for (int k = 0; k < Hud::kFadeBlocks; ++k)
        if (hud_.drawn(k).w > 0.0f && hud_.drawn(k).h > 0.0f) l.hud.push_back(hud_.drawn(k));
    if (ghostRun_.active() && ghostRun_.visible()) l.ghosts = ghostRun_.hudRect();
    return l;
}

void GameScene::drawLaunchBanner(const Rect& place) {
    // 2.117: the launched second, said while it plays (the player's inputs ignored, its countdown),
    // then « À VOUS » a moment (the direction kept when nothing is held). Centred at the place of
    // the attempt's banner (kept clear by the other panels), each text measured to its room.
    if (!launch_ || !world_) return;
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    const UITheme& th = ui.theme();
    const bool before = launch_->launching();
    const float fade = before ? 1.0f : std::clamp((kHandedShown - handedFor_) / 0.3f, 0.0f, 1.0f);
    if (fade <= 0.0f) return;
    const float fs = std::max(15.0f, 11.5f / ui.s(1.0f));
    const float w = std::min(place.w, ui.s(600)), pad = ui.s(16), room = w - pad * 2;
    const std::string title = before ? "DÉPART LANCÉ" : "À VOUS !";
    float tf = ui.fitFont(title, FontFace::Title, 30, room, 0.6f);
    const std::string at = session_.pointName(opt_.trainingCheckpoint, false);
    std::string line;
    if (before) {
        std::string secs = std::format("{:.1f}", launch_->remaining(*world_));
        std::replace(secs.begin(), secs.end(), '.', ',');
        line = "À vous à " + at + " dans " + secs + " s · vos commandes sont ignorées";
    } else if (launch_->carrying()) {
        line = "Direction gardée jusqu'à votre première commande";
    } else {
        line = "Le temps part à " + at;
    }
    float lf = ui.fitFont(line, FontFace::Body, fs, room, 0.75f);
    const float barH = before ? ui.s(6) : 0.0f, gap = ui.s(10);
    auto height = [&] { return pad * 2 + ui.s(tf) * 1.15f + gap + (before ? barH + gap : 0.0f) + ui.s(lf) * 1.35f; };
    // Never taller than the place kept clear for it (a very small window: smaller letters).
    for (int k = 0; k < 6 && height() > place.h; ++k) tf *= 0.9f, lf = std::max(11.5f / ui.s(1.0f), lf * 0.9f);
    const float titleH = ui.s(tf) * 1.15f, lineH = ui.s(lf) * 1.35f;
    const Rect r = Rect::fromCenter({place.center().x, place.center().y}, {w, std::min(height(), place.h)});
    trainingBannerRect_ = r;  // the others keep clear of it
    const Color edge = before ? th.warm : th.success;
    art.panel(r, ui.s(14), Color{8, 12, 26, static_cast<uint8_t>(225 * fade)});
    art.rim(r, ui.s(14), edge.withAlpha(static_cast<uint8_t>(200 * fade)), ui.s(2));
    float y = r.y + pad + titleH * 0.5f;
    ui.label(title, {r.center().x, y}, tf, edge.withAlpha(static_cast<uint8_t>(255 * fade)), Align::Center, FontFace::Title, VAlign::Middle);
    y += titleH * 0.5f + gap;
    if (before) {
        // The second left: a bar that empties as the checkpoint comes.
        const Rect bar{r.x + pad, y, room, barH};
        art.panel(bar, barH * 0.5f, th.textDim.withAlpha(60));
        const float left = launch_->remaining(*world_) / kLaunchSeconds;
        if (left > 0.0f) art.panel({bar.x, bar.y, std::max(barH, bar.w * left), barH}, barH * 0.5f, th.warm);
        y += barH + gap;
    }
    ui.label(ui.elide(line, FontFace::Body, lf, room), {r.center().x, y + lineH * 0.5f}, lf, th.text.withAlpha(static_cast<uint8_t>(235 * fade)),
             Align::Center, FontFace::Body, VAlign::Middle);
}

void GameScene::drawTrainingRefs(const Rect& tagRect, const Rect& banner) {
    // What this segment is worth, always in view during a section training: its best duration
    // in full runs, its duration in my record, my best training time. Placed where no HUD
    // element is (the HUD layout can be moved), never under the attempt's banner.
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    const UITheme& th = ui.theme();
    const float W = ui.screenW(), H = ui.screenH();
    const float fs = std::max(15.0f, 11.5f / ui.s(1.0f));
    // 2.91: the segment's best of every source (its part of the ONE Sum of Best, with where it was
    // done), its time in my record, and the Sum of Best now (a gold segment counted at once).
    std::string bestLabel = "Meilleur segment";
    if (const PersonalBests::Record* rec = g_.bests.record(levelKey(), opt_.trainingCheckpoint, opt_.trainingEnd); rec && rec->best > 0.0f)
        bestLabel += " · " + i18n::tr(bestSourceLabel(rec->source));  // translated first: its context is never shown
    // And this attempt, from its entry (2.117: a launched start's hand-off; nothing in the launched
    // second). 2.146.2: it counts, but when nothing does or Nova holds a power ahead of the route.
    const float now = world_->timer().elapsed(), entry = session_.entryTime();
    float mine = -1.0f;
    if (segmentBanner_ > 0.0f) mine = segmentTime_;
    else if (entry >= 0.0f && !session_.inLaunch()) mine = std::max(0.0f, now - entry);
    const char* mineLabel = session_.firstCounts() ? "Ce segment" : "Ce segment (non compté)";
    const std::pair<std::string, float> rows[4] = {{bestLabel, trainingBestBefore_ > 0.0f ? trainingBestBefore_ : session_.bestAtStart(opt_.trainingCheckpoint, opt_.trainingEnd)},
                                                   {"Dans mon record", opt_.trainingPbSegment},
                                                   {"Somme des meilleurs", session_.sobNow()},
                                                   {mineLabel, mine}};
    float lw = 0.0f, vw = ui.text().measure("0:00,00", FontFace::Bold, ui.s(fs)).x;  // a running time never widens the box
    for (const auto& [label, v] : rows) {
        lw = std::max(lw, ui.text().measure(label, FontFace::Body, ui.s(fs)).x);
        vw = std::max(vw, ui.text().measure(v > 0.0f ? formatGhostTime(v) : "—", FontFace::Bold, ui.s(fs)).x);
    }
    lw = std::max(lw, ui.text().measure(mineLabel, FontFace::Body, ui.s(fs)).x);
    const float pad = ui.s(12), gap = ui.s(18), lineH = ui.s(fs + 9.0f);
    const float bw = std::min(pad * 2 + lw + gap + vw, W * 0.4f), bh = pad * 2 + lineH * 4;
    // Every HUD element shown, the ghosts' box, the tag, the hints' line and the banner.
    std::vector<Rect> keep;
    const GameplaySettings& gs = g_.settings.gameplay;
    for (int e = 0; e < kHudElements; ++e) {
        auto el = static_cast<HudElement>(e);
        if (!hudVisible(gs, el)) continue;
        Rect a = hud_.area(ui, *world_, el, hud_.place(ui, *world_, gs, el));
        if (a.w > 0.0f && a.h > 0.0f) keep.push_back(a);
    }
    if (ghostRun_.active() && ghostRun_.visible() && ghostRun_.hudRect().w > 0.0f) keep.push_back(ghostRun_.hudRect());
    keep.push_back(tagRect);
    keep.push_back(banner);
    keep.push_back(Rect::fromCenter({W * 0.5f, H - ui.s(world_->activeBoss() ? 210 : 150)}, {W * 0.6f, ui.s(64)}));
    const float m = ui.s(16);
    const Rect candidates[] = {
        {m, tagRect.y - ui.s(10) - bh, bw, bh},               // bottom left, above the tag
        {W - m - bw, H - m - bh, bw, bh},                     // bottom right
        {m, H * 0.5f - bh * 0.5f, bw, bh},                    // left, half way down
        {W - m - bw, H * 0.5f - bh * 0.5f, bw, bh},           // right, half way down
        {W * 0.5f - bw * 0.5f, H - m - bh, bw, bh},           // bottom centre
        {W * 0.5f - bw * 0.5f, ui.s(110), bw, bh},            // top centre
    };
    Rect at = candidates[0];
    float leastOverlap = 1e30f;
    for (const Rect& c : candidates) {
        float overlap = 0.0f;
        for (const Rect& k : keep)
            if (c.intersects(k.expanded(ui.s(6)))) {
                Rect i = c.intersection(k.expanded(ui.s(6)));
                overlap += std::max(0.0f, i.w) * std::max(0.0f, i.h);
            }
        if (overlap < leastOverlap) {
            leastOverlap = overlap;
            at = c;
        }
        if (overlap <= 0.0f) break;
    }
    trainingRefsRect_ = at;
    art.panel(at, ui.s(10), Color{8, 12, 26, 200});
    art.rim(at, ui.s(10), th.warm.withAlpha(110), std::max(1.0f, ui.s(1.5f)));
    float y = at.y + pad + lineH * 0.5f;
    const float labelRoom = at.w - pad * 2 - gap - vw;
    for (size_t i = 0; i < 4; ++i) {
        const auto& [label, v] = rows[i];
        const bool practice = i == 3 && !session_.firstCounts();
        ui.label(ui.elide(label, FontFace::Body, fs, labelRoom), {at.x + pad, y}, fs, practice ? th.warm : th.textDim, Align::Left, FontFace::Body,
                 VAlign::Middle);
        ui.label(v > 0.0f ? formatGhostTime(v) : "—", {at.right() - pad, y}, fs, v > 0.0f ? th.text : th.textDim, Align::Right, FontFace::Bold,
                 VAlign::Middle);
        y += lineH;
    }
}

void GameScene::updateBossTraining() {
    const BossTrainingSetup& s = *opt_.bossTraining;
    const Enemy* boss = bossTrainingEnemy(*world_, s);
    // The fight's time runs from its start (the boss awake and fighting).
    if (boss && boss->alive() && world_->activeBoss() == boss && fightStart_ < 0.0f) fightStart_ = world_->time();
    if (boss && boss->alive()) trainingPhase_ = boss->phaseIndex();
    if (bossTrainingWon(*world_, s)) endBossTraining(true);
    else if (world_->stats().deaths > 0 || world_->state() == WorldState::Failed) endBossTraining(false);
}

void GameScene::endBossTraining(bool won) {
    ended_ = true;
    const BossTrainingSetup& s = *opt_.bossTraining;
    BossTrainingResult r;
    r.won = won;
    r.setup = s;
    r.time = fightStart_ >= 0.0f ? world_->time() - fightStart_ : 0.0f;
    r.damage = world_->stats().damageTaken;
    r.phase = trainingPhase_;
    if (const EnemyDefinition* d = g_.content.enemy(s.bossId)) {
        r.bossName = d->name;
        r.phases = static_cast<int>(d->phases.size());
        if (won && s.phase < 0) r.phase = std::max(0, r.phases - 1);
        if (r.phase >= 0 && r.phase < r.phases) r.phaseName = d->phases[static_cast<size_t>(r.phase)].name;
    }
    bossTrainingEnd_ = r;
    bossTrainingDelay_ = won ? 1.4f : 1.0f;  // the boss's fall (or the player's) is seen first
    g_.uiSound(won ? "medal" : "ui_back", 0.7f);
}

void GameScene::renderDebug() {
    if (!world_) return;
    UIContext& ui = g_.ui;
    HudArt art(ui.r(), ui.app().resources());
    const Player& p = world_->player();
    int alive = 0;
    for (const auto& e : world_->enemies()) alive += e->alive() ? 1 : 0;
    std::vector<std::string> lines = {
        std::format("FPS {:.0f}  dt {:.2f} ms  draws {}", g_.app.fps(), g_.app.frameTime(), g_.app.renderer().drawCallsLastFrame()),
        std::format("Joueur ({:.1f}, {:.1f})  vit ({:.0f}, {:.0f})  {}", p.box.x, p.box.y, p.vel.x, p.vel.y,
                    playerStateName(p.state())),
        std::format("PV {}  énergie {:.0f}  sol {}", p.health, p.energy, p.grounded() ? "oui" : "non"),
        std::format("Chrono {} ({})  état {}", LevelTimer::format(world_->timer().elapsed()),
                    timerModeLabel(world_->timer().mode()), static_cast<int>(world_->state())),
        std::format("Particules {}  lumières {}  ennemis {}  projectiles {}", world_->particles().count(),
                    renderer_.lastLightCount(), alive, world_->projectiles().size()),
        std::format("Entités {}  colliders {}  chunks {}", world_->entities().size(),
                    world_->physics().colliders().size(), renderer_.terrain().chunkCount()),
    };
    for (const auto& e : world_->enemies())
        if (e->alive() && distance(e->center(), p.center()) < 300.0f) lines.push_back("  " + e->debugInfo());
    float y = ui.screenH() * 0.30f;
    art.flat({ui.s(10), y - ui.s(8), ui.s(720), ui.s(26) * lines.size() + ui.s(16)}, 0.0f, {0, 0, 0, 170});
    for (const auto& l : lines) {
        ui.label(l, {ui.s(20), y}, 19, {180, 255, 220, 255});
        y += ui.s(26);
    }
}

// ------------------------------------------------------------------------------------ 2.191, L'Outremonde

void GameScene::outremondePrepare() {
    // Before the world is built: the level as the save makes it (opt_.level keeps it as built).
    omLayout_ = outremonde::Layout::of(level_);
    omSave_ = opt_.outremondeEssai ? *opt_.outremondeEssai : outremonde::Save::load();  // the trial's lives in memory
    omSave_.poser(outremonde::origineOf(level_));  // grand monde, step 2: the places kept, into this file's frame
    if (!opt_.outremondeEssai) omSave_.fichier = opt_.outremondeFichier;  // grand monde, step 5: the file she is in
    omCoutures_.clear();
    for (const LevelObject& o : level_.objects)
        if (o.type == "pipe" && !o.propStr("fichier").empty()) omCoutures_.emplace_back(omLayout_.roomAt(o.rect.center()), o.propStr("fichier"));
    omCadre_ = {};
    if (jfield(jfield(level_.metadata, "outremonde"), "ailleurs").is_object() && !opt_.outremondeEssai) {
        const outremonde::Monde monde = outremonde::Monde::lire();
        const Vec2 o = outremonde::origineOf(level_);
        const std::string ici = opt_.outremondeFichier.empty() ? monde.fichiers.front().id : opt_.outremondeFichier;
        Rect all{level_.bounds.x + o.x, level_.bounds.y + o.y, level_.bounds.w, level_.bounds.h};  // this file: as it is, not as indexed
        for (const outremonde::Monde::Fichier& f : monde.fichiers)
            if (f.id != ici) all = all.united(f.rect);
        if (monde.fichiers.size() > 1) omCadre_ = {all.x - o.x, all.y - o.y, all.w, all.h};
    }
    // A save of before the bestiary (2.191 to 2.194: no « vues »): the creatures of the rooms already entered are known,
    // not shadows of what was fought there. Once: the save written next holds the key. Nothing is told as new.
    if (!opt_.outremondeEssai && omSave_.extra.is_object() && !omSave_.extra.contains("vues"))
        for (const LevelObject& o : level_.objects) {
            if (o.type != "enemy" || o.prop<bool>("boss", false)) continue;  // a guardian: known once beaten (bestiaire())
            const int room = omLayout_.roomAt(o.rect.center());
            const EnemyDefinition* d = g_.content.enemy(o.propStr("enemy"));
            if (d && !d->outremonde.empty() && room >= 0 && omSave_.visited.contains(omLayout_.rooms[static_cast<size_t>(room)].id))
                omSave_.vues.insert(d->id);
        }
    for (const std::string& id : opt_.outremondeNeuves)  // met in the visit before this one, not yet shown
        if (omSave_.vues.contains(id)) omNeuves_.insert(id);
    opt_.outremondeNeuves.clear();
    // 2.220, le mode admin « Rejouer »: the boss chosen in the list fought again, for an administrator's account only.
    std::string rejouee;
    if (const Json a = jfield(omSave_.objets, "admin");
        a.is_number_integer() && jfield(omSave_.objets, "rejouer") == true && g_.online.isAdmin() && !opt_.outremondeEssai) {
        const outremonde::Monde monde = outremonde::Monde::lire();
        const outremonde::Monde::Fichier* f = nullptr;
        const std::string ici = opt_.outremondeFichier.empty() ? monde.fichiers.front().id : opt_.outremondeFichier;
        if (const outremonde::Monde::Fichier::Salle* s = monde.salleDeRang(static_cast<int>(a.get<int64_t>()), &f); s && f->id == ici) rejouee = s->id;
    }
    const outremonde::Start st = outremonde::apply(level_, omSave_, rejouee);
    if (!opt_.outremondeEssai) outremonde::appliquerForces(level_);  // 2.220: the site's force by distance (not the Antichambre's)
    outremonde::appliquerReglagesFormes(level_);  // 2.235: the site's settings of the forms (the Antichambre too: where they are tried)
    opt_.spawn = st.spawn;
    omHearts_ = st.hearts;
    omShards_ = st.shards;
    // Étape 2: lives, purse, bag (a save of before: the shards taken are the purse).
    omPartie_ = std::make_shared<outremonde::Partie>();
    omPartie_->etat = outremonde::Etat::fromJson(omSave_.objets, st.shards);
    omOrdres_.clear();  // the bar's orders were the world before
    omVusPret_ = false;
    omPartie_->vif = omSave_.vif;
    omPartie_->lireReseau(opt_.level ? *opt_.level : level_, omLayout_, omSave_, opt_.outremondeEssai != nullptr);  // the balises of the world as built, those touched
    omPartie_->base = outremonde::Base::creer(*omPartie_, jfield(omSave_.extra, "base"), level_, opt_.level ? &*opt_.level : nullptr);  // étape 4: the plot and its furniture
    if (const auto bed = omPartie_->base->reveil()) opt_.spawn = bed;  // she sleeps in her bed (a portable balise, below, comes first)
    omPartie_->trouves = st.trouves;
    omPartie_->tablettes = st.tablettes;
    powerKeyExtra_ = st.trouves;  // a power found and not carried keeps its key (« Touches de ce niveau », the tab « Pouvoirs »)
    // 2.212, le mode admin de la pause (Ordre::Admin): the room asked, for an administrator's account only — a mark
    // written by hand, or a replay played by anyone else, lands where the visit would have gone anyway.
    std::optional<Vec2> admin;
    if (const int rang = omPartie_->etat.admin; rang >= 0 && g_.online.isAdmin()) {
        const outremonde::Monde monde = outremonde::Monde::lire();
        const outremonde::Monde::Fichier* f = nullptr;
        const outremonde::Monde::Fichier::Salle* s = monde.salleDeRang(rang, &f);
        const std::string ici = opt_.outremondeFichier.empty() ? monde.fichiers.front().id : opt_.outremondeFichier;
        if (s && f->id == ici)
            for (const outremonde::Room& r : omLayout_.rooms)
                if (r.id == s->id && r.arrivee) admin = r.arrivee;
    }
    if (omPartie_->etat.auSeuil) {
        opt_.spawn.reset();  // a stone of return, a travel to the Seuil: the Seuil, this once
    } else if (admin) {
        opt_.spawn = admin;
    } else if (const outremonde::Partie::Relais* r = omPartie_->arrivee()) {
        // A travel between balises (checked again: a mark written by hand goes nowhere): before the bed and the portable
        // balise. Her next fall brings her back here; outremondeStart lights it without healing.
        omSave_.balise = r->id;
        opt_.spawn = r->pieds;
    } else if (const outremonde::Etat& e = omPartie_->etat; e.camp && omLayout_.roomAt({e.campX, e.campY - 8.0f}) >= 0)
        opt_.spawn = Vec2{e.campX, e.campY};  // a portable balise (in a room of this world: a file changed by hand goes nowhere)
    // Grand monde, step 5: through a couture, she comes out of its pipe here, standing on its mouth.
    if (const LevelObject* p = opt_.outremondeCouture.empty() ? nullptr : level_.findObject(opt_.outremondeCouture); p && p->type == "pipe")
        opt_.spawn = Vec2{p->rect.center().x, p->rect.y};
}

void GameScene::outremondeStart() {
    world_->setTraining(true);  // no record, ranking nor statistics: its finds are kept in its own save
    Player& pl = world_->player();
    pl.bonusHealth = omHearts_;
    pl.health = pl.maxHealth();
    world_->outremonde = omPartie_;
    omPartie_->visitees = &omSave_.visited;  // read only: the Boussole des secrets leaves the rooms entered aside
    omPartie_->demarrer(*world_, omHearts_);  // étape 2: 3 hearts and the crystal hearts taken, what the arrival tells
    if (opt_.outremondeEssai && !opt_.trainingNote.empty()) world_->hint(opt_.trainingNote, 6.0f);  // « il reprend du début »
    if (opt_.level) omPartie_->reprendreVif(*world_, *opt_.level, omSave_.visited, omSave_.taken);  // the vif: what was explored before it existed
    omPartie_->base->recompenser(*world_, omSave_.taken);  // étape 4: what a guardian beaten gives, once
    // The balise she arrives at is lit already: touched as new, it would give every heart back at each return.
    if (opt_.spawn)
        if (auto* cp = dynamic_cast<CheckpointEntity*>(world_->entity(omSave_.balise))) cp->restoreKept(*world_, Json{{"on", true}});
    explored_.reset(level_.bounds);
    // The map seen is kept by its place in the world (grand monde, step 2): the same save, the same cells, in a file
    // that grew or whose corner moved.
    const Vec2 corner = level_.bounds.pos() + omSave_.repere;
    const auto cells = [&](const Rect& area, const auto& each) {
        const int c0 = std::max(0, static_cast<int>(std::floor((area.x - explored_.bounds.x) / explored_.cell)));
        const int r0 = std::max(0, static_cast<int>(std::floor((area.y - explored_.bounds.y) / explored_.cell)));
        const int c1 = std::min(explored_.cols, static_cast<int>(std::ceil((area.right() - explored_.bounds.x) / explored_.cell)));
        const int r1 = std::min(explored_.rows, static_cast<int>(std::ceil((area.bottom() - explored_.bounds.y) / explored_.cell)));
        for (int row = r0; row < r1; ++row)
            for (int c = c0; c < c1; ++c) each(static_cast<size_t>(row * explored_.cols + c));
    };
    if (explored_.place(omSave_.map, omSave_.mapCols, omSave_.mapRows, Vec2{static_cast<float>(omSave_.mapX), static_cast<float>(omSave_.mapY)}, corner)) {  // seen: 1, the rest 0
        // 2.193 and 2.194 wrote the rooms of a region's map read as seen: the ones she never entered are known from
        // the map only (told again by outremondeMaps below, under their veil). What she entered stays hers, whole.
        if (omPartie_ && !omPartie_->etat.cartes.empty()) {
            const std::vector<std::string>& read = omPartie_->etat.cartes;
            const std::vector<uint8_t> kept = explored_.seen;
            for (const outremonde::Room& r : omLayout_.rooms)
                if (r.kind != "cachee" && !omSave_.visited.contains(r.id) && std::find(read.begin(), read.end(), r.region) != read.end())
                    cells(r.rect, [&](size_t k) { explored_.seen[k] = 0; });
            for (const outremonde::Room& r : omLayout_.rooms)  // a cell shared with a room she entered: as it was
                if (omSave_.visited.contains(r.id)) cells(r.rect, [&](size_t k) { explored_.seen[k] = kept[k]; });
        }
        // A map cut by a smaller world (a save of a grown world opened in a version whose world was smaller, then
        // brought back): a room she entered that has not one cell left is given back, whole. Nothing else is lost.
        for (const outremonde::Room& r : omLayout_.rooms) {
            if (!omSave_.visited.contains(r.id)) continue;
            bool any = false;
            cells(r.rect, [&](size_t k) { any = any || explored_.seen[k] != 0; });
            if (!any) explored_.mark(r.rect);
        }
    } else {
        // A map that cannot be laid (a size that is not its own, a place off the cells): the rooms entered, whole.
        for (const outremonde::Room& r : omLayout_.rooms)
            if (omSave_.visited.contains(r.id)) explored_.mark(r.rect);
    }
    outremondeMaps();
    // Last: outremondeFormes may save, and the save takes the explored map as it stands (read just above).
    {  // étape 3: the forms won (a guardian beaten before the forms existed gives its form now), the one she was in
        outremonde::FormeSheets sheets = FormesHud::loadSheets(g_.app.resources());
        pl.setFormeSheets(sheets);
        sheets[0] = pl.anim.set();
        omFormes_.setSheets(sheets);
        // A save cannot own a form no room of this world gives (the Foreuse, until its guardian's room exists).
        if (opt_.level) omSave_.formes.owned &= outremonde::formesOffered(*opt_.level);
        // 2.232, le mode admin « Toutes les formes à l'essai »: every playable form, for an administrator's account only
        // (a mark written by hand gives nothing); the save keeps the forms she won.
        const bool essai = omPartie_ && omPartie_->etat.essaiFormes && g_.online.isAdmin() && !opt_.outremondeEssai;
        const auto portees = [&] { return essai ? static_cast<uint16_t>(omSave_.formes.owned | outremonde::formesJouables()) : omSave_.formes.owned; };
        if (!(portees() & outremonde::formeBit(omSave_.formes.current))) omSave_.formes.current = outremonde::Forme::Nova;
        omSave_.formes.annonce &= omSave_.formes.owned;
        outremondeFormes(false);  // a guardian beaten before her form existed: owned from now on, and told below
        pl.setFormes(*world_, portees(), omSave_.formes.current);
        if (essai) world_->hint("Mode admin : toutes les formes jouables sont à l'essai (roue des formes).", 5.0f);
    }
    omCompanions_.start(*world_, g_.companion, showCompanion(), omSave_,
                        opt_.outremondeEssai ? OutremondeCompanions::Kind::Trial : OutremondeCompanions::Kind::Visit);  // étape 5: the companion at work
    outremondeMonture();  // 2.236: after her form (the Géante rides nothing)
}

void GameScene::outremondeMonture() {
    // L'Antichambre keeps nothing; a save that names no mount brings none.
    if (opt_.outremondeEssai || omSave_.monture.empty() || !world_) return;
    // Only a mount of this world, as the game has it: never what a save names by hand (a boss, a creature of the campaign, an
    // entity made online). Anything else is forgotten (written so at the next save).
    const EnemyDefinition* d = g_.content.enemy(omSave_.monture.espece);
    if (!d || !d->mount || d->isBoss || !d->builtin || d->outremonde.empty()) {
        omSave_.monture = {};
        return;
    }
    auto def = std::make_shared<const EnemyDefinition>(*d);
    const float hp = std::min(omSave_.monture.pv.value_or(d->mount->hp), d->mount->hp);
    Player& p = world_->player();
    // Under her when she rode it and her form rides (the Géante does not), where there is room for the two of them.
    if (omSave_.monture.montee && p.alive() && outremonde::formeInfo(p.formes().current()).mount &&
        p.mountUp(*world_, def, hp, d->mount->stamina, p.feet(), p.facing, true))
        return;
    // Else standing beside her: behind her back if the rock leaves room, else in front of her, else where she stands.
    const float off = (def->size.x + p.box.w) * 0.5f + 4.0f;
    Vec2 at = p.feet();
    for (const float side : {-p.facing, p.facing}) {
        const Vec2 c = p.feet() + Vec2{side * off, 0.0f};
        if (!world_->physics().overlapsSolid(Rect::fromBottomCenter(c, def->size))) {
            at = c;
            break;
        }
    }
    world_->parkedMounts().push_back(parkedMount(*world_, def, hp, d->mount->stamina, at, p.facing));
    omSave_.monture.montee = false;
}

void GameScene::outremondeMaps() {
    // A region's map read (étape 2): its rooms on the pause map, the hidden ones left to find.
    if (!omPartie_) return;
    for (const outremonde::Room& r : omLayout_.rooms)
        if (r.kind != "cachee" && std::find(omPartie_->etat.cartes.begin(), omPartie_->etat.cartes.end(), r.region) != omPartie_->etat.cartes.end())
            explored_.markKnown(r.rect);  // darker on the map until she goes there
}

void GameScene::outremondeEvent(const std::string& source, const std::string& trigger) {
    bool changed = false;
    if (trigger == "collected" || trigger == "collect" || trigger == "bossDefeated") {
        const LevelObject* o = level_.findObject(source);
        changed = o && outremonde::keptOnceTaken(*o) && omSave_.taken.insert(source).second;
        if (changed && trigger == "bossDefeated") outremondeFormes(true);  // étape 3: a guardian's form
        if (changed && trigger == "bossDefeated" && omPartie_ && omPartie_->base) omPartie_->base->recompenser(*world_, omSave_.taken);  // étape 4
        if (changed && trigger == "bossDefeated" && omPartie_) omPartie_->lireGardiens(omSave_.taken);  // her region's network lights up
    } else if (trigger == "forme") {
        // Étape 3: the form she takes is kept (the next visit starts in it).
        const outremonde::Forme f = outremonde::formeFromId(source);
        changed = f != outremonde::Forme::Count && omSave_.formes.current != f;
        if (changed) omSave_.formes.current = f;
    } else if (trigger == "unlocked") {
        // A power found: kept at once, with its tablet's « collected » (never a tablet gone without its power).
        if (g_.content.power(source) && std::find(omSave_.powers.begin(), omSave_.powers.end(), source) == omSave_.powers.end()) {
            omSave_.powers.push_back(source);
            changed = true;
        }
    } else if (source == "player" && (trigger == "mount" || trigger == "dismount" || trigger == "mountLost")) {
        // 2.236: her mount, kept with the game (Save::monture): the one she rides or last left standing; one that ran away
        // (its health at 0) is gone. Her death in the saddle keeps it: it comes back with her, whole.
        const Mount* m = world_->player().mount();
        if (trigger == "mount" && m && m->def && m->def->mount && !m->def->outremonde.empty() && m->def->builtin)
            omSave_.monture = {m->def->id, m->hp, true};
        else if (trigger == "dismount" && !omSave_.monture.empty())
            omSave_.monture.montee = false;
        else if (trigger == "mountLost")
            omSave_.monture = {};
        changed = !opt_.outremondeEssai;
    } else if (trigger == "checkpoint" && omSave_.balise != source) {
        omSave_.balise = source;
        changed = true;
    } else if (trigger == outremonde::kOuvrirBoutique) {
        if (const LevelObject* o = level_.findObject(source)) omShop_ = outremonde::Catalogue::jeu().rangBoutique(o->propStr("boutique"));
    } else if (trigger == outremonde::kButinCoffre) {
        omChest_ = source;  // its opening, shown over the world (ui/screens/OutremondeCoffre.h)
    } else if (trigger == outremonde::kBaseNiche) {
        omNiche_ = true;  // étape 5: Nova calls at the niche of her plot
    } else if (outremondeBaseEvenement(trigger)) {
        omBase_ = trigger;  // étape 4: the plot laid out, a chest of the base opened
    }
    // The end of a room, whatever else this event gave. Not while she falls (a countdown runs out then too), unless it
    // took something for good: a guardian beaten as she dies will not come back to end his room.
    if (const outremonde::Room* r = omLayout_.reussiePar(source, trigger); r && (changed || world_->player().alive()))
        changed = omSave_.reussies.insert(r->id).second || changed;
    if (changed) outremondeSave();
}

void GameScene::outremondeUpdate(float dt) {
    const int i = omLayout_.roomAt(world_->player().center());
    if (i >= 0) {
        const outremonde::Room& room = omLayout_.rooms[static_cast<size_t>(i)];
        // The backdrop behind each room as behind a level (this world is far taller than the layers were drawn for).
        omBackY_ = omRoom_ < 0 ? room.rect.center().y : lerpf(omBackY_, room.rect.center().y, damp(7.0f, dt));
        renderer_.setParallaxReference(omBackY_);
        const Rect seen = world_->camera().visibleArea(1920, 1080);
        if (seen.intersects(room.rect)) explored_.mark(seen.intersection(room.rect));  // the map shows the rooms entered only
        if (i != omRoom_) {
            omRoom_ = i;
            if (omSave_.visited.insert(room.id).second) outremondeSave();
            if (room.region != omRegion_) {
                // On arrival, « Plus de vies » (Partie::demarrer) stays: a title replaces the one shown.
                const auto& shown = world_->messages();
                const bool told = omRegion_.empty() &&
                                  std::any_of(shown.begin(), shown.end(), [](const WorldMessage& w) { return w.style == WorldMessage::Style::Title; });
                omRegion_ = room.region;
                if (const outremonde::Region* r = told ? nullptr : omLayout_.region(room.region)) {
                    WorldMessage m;
                    m.style = WorldMessage::Style::Title;
                    m.text = r->name;
                    m.subtitle = std::format("Salles visitées : {} / {}", omSave_.visitedOf(omLayout_), omLayout_.salles());
                    m.duration = 3.0f;
                    world_->message(m);
                }
            }
        }
    }
    // 2.200: the map of the site's wiki follows Nova (OnlineService sends it if signed in): on a new room, else every 10 s.
    omLiveTimer_ -= dt;
    if (i >= 0 && (i != omLiveRoom_ || omLiveTimer_ <= 0.0f)) {
        omLiveRoom_ = i;
        omLiveTimer_ = 10.0f;
        const outremonde::Room& room = omLayout_.rooms[static_cast<size_t>(i)];
        const Vec2 c = world_->player().center();
        auto part = [](float v, float a, float n) { return n > 0.0f ? std::round(std::clamp((v - a) / n, 0.0f, 1.0f) * 100.0f) / 100.0f : 0.5f; };
        g_.online.setOutremonde({{"room", room.id},
                                 {"at", {part(c.x, room.rect.x, room.rect.w), part(c.y, room.rect.y, room.rect.h)}},
                                 {"visited", omSave_.visited},
                                 {"done", omSave_.reussies}});
    }
    Hud::Exploration ex;
    if (const outremonde::Region* r = omRoom_ >= 0 ? omLayout_.region(omLayout_.rooms[static_cast<size_t>(omRoom_)].region) : nullptr) {
        ex.region = r->name;
        ex.color = r->color;
    }
    ex.visited = omSave_.visitedOf(omLayout_);
    ex.total = static_cast<int>(omLayout_.salles());
    ex.shardsBefore = omShards_;
    hud_.setExploration(std::move(ex));
    omCompanions_.update(*world_, dt);
    outremondeFormeNews();
    outremondeCarteNews();
    outremondeVifAvis();
    outremondeCartesAvis();
    outremondeFollow();
    if (omShop_ >= 0 && !ended_ && !omAgain_ && !g_.app.stackChangePending())  // leaving: the shop would hold a game destroyed
        g_.app.pushScene(makeOutremondeBoutique(g_, *this, omShop_));  // the world waits under it
    omShop_ = -1;
    if (!omBase_.empty() && !ended_ && !omAgain_ && !g_.app.stackChangePending()) g_.app.pushScene(makeOutremondeBase(g_, *this, omBase_));
    omBase_.clear();
    if (omNiche_ && !ended_ && !omAgain_ && !g_.app.stackChangePending()) g_.app.pushScene(makeOutremondeNiche(g_, *this));
    omNiche_ = false;
    if (const LevelObject* o = omChest_.empty() ? nullptr : level_.findObject(omChest_); o && !ended_ && !omAgain_ && !g_.app.stackChangePending())
        g_.app.pushScene(makeOutremondeCoffre(g_, *this, o->propStr("sorte", "bois"), outremonde::butin(*o)));
    omChest_.clear();
}

void GameScene::outremondeCoudre() {
    // The file to have: the one asked, else the one a couture's pipe of this room leads to (read ahead, off the main thread).
    std::string fichier = omCouture_ ? omCouture_->fichier : std::string();
    if (!omCouture_ && !omAgain_)
        for (const auto& [room, f] : omCoutures_)
            if (room >= 0 && room == omRoom_) fichier = f;
    if (fichier != omCoutureLu_ && omCoutureJob_.valid() && omCoutureJob_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        omCoutureJob_ = {};  // she left the couture's room: the other file is not kept in memory
        omCoutureLu_.clear();
    }
    if (!fichier.empty() && fichier != omCoutureLu_ && !omCoutureJob_.valid()) {
        const outremonde::Monde monde = outremonde::Monde::lire();
        if (const outremonde::Monde::Fichier* f = monde.fichier(fichier)) {
            omCoutureLu_ = fichier;
            omCoutureJob_ = COSMIC_ASYNC([name = f->fichier] {
                std::string error;
                return outremonde::loadLevel(&error, name.c_str());
            });
        } else {
            omCoutureLu_ = fichier;  // asked once: the index has no such file
            omCoutureJob_ = {};
        }
    }
    if (!omCouture_) return;
    std::optional<LevelData> level;
    if (omCoutureLu_ == omCouture_->fichier && omCoutureJob_.valid()) {
        if (omCoutureJob_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;  // the world waits
        level = omCoutureJob_.get();
    }
    const GameWorld::Couture c = *omCouture_;
    omCouture_.reset();
    omCoutureLu_.clear();
    if (!level || (!c.vers.empty() && !level->findObject(c.vers))) {
        Log::warn("Outremonde : la couture vers « {} » ne s'ouvre pas (fichier illisible ou sans son tuyau).", c.fichier);
        if (!ended_) world_->hint("Ce tuyau est bouché : rien ne passe pour l'instant.", 3.0f);
        if (ended_) quitToMenu();  // the Seuil's own file unreadable: nowhere to go but out
        return;
    }
    const outremonde::Monde monde = outremonde::Monde::lire();
    const bool premier = c.fichier == monde.fichiers.front().id;
    if (!ended_) {  // a couture's pipe (the Seuil's way already saved in restart())
        ended_ = true;
        omAgain_ = true;
        omSave_.fichier = premier ? std::string() : c.fichier;
        outremondeSave();
    }
    PlayOptions o;
    o.level = std::move(*level);
    o.outremonde = true;
    o.outremondeNeuves = omNeuves_;
    o.outremondeFichier = premier ? std::string() : c.fichier;
    o.outremondeCouture = c.vers;
    g_.app.replaceTop(makeGameScene(g_, level_.id, std::move(o)), 0.3f);
}

void GameScene::outremondeFollow(bool top) {
    if (!omPartie_ || !world_) return;
    // Grand monde, step 5: a couture's pipe took her in — the other file, once read (outremondeCoudre). Not in a trial,
    // during a departure, fallen, or with a screen over the game (she comes back out of the pipe).
    if (auto c = world_->takeCouture(); c && !omCouture_ && !opt_.outremondeEssai && omPartie_->suite() == outremonde::Partie::Suite::Aucune &&
                                        world_->player().alive() && !omAgain_ && !ended_ && top && !g_.app.stackChangePending()) {
        if (world_->activeAmbush() || world_->activeBoss()) world_->hint("Pas en plein combat : le tuyau ne s'ouvre pas.", 2.5f);  // no way out of a fight
        else omCouture_ = std::move(*c);
    }
    if (omPartie_->prendModifie()) {
        outremondeMaps();
        dropMapPicture();  // a map read in the pause: the kept picture lacks its rooms (same box, time stopped)
        omSave_.objets = omPartie_->etat.toJson();
        outremondeSave();
    }
    // A life lost (the last balise), the last one or a stone of return (the Seuil): the world made again from the save.
    // (Asked from a screen over the game — the pause, a shop: that screen closes itself first, see outremondeLeaving().)
    // (A life lost: GameScene::fixedUpdate sees Nova hidden once her fall is over, and calls the same restart().)
    if (omPartie_->suite() == outremonde::Partie::Suite::Retour && !omAgain_ && !ended_ && top && !g_.app.stackChangePending()) {
        ended_ = true;
        restart();
    }
}

void GameScene::outremondeBarre(InputManager& in) {
    using outremonde::BarreOp;
    using outremonde::Commande;
    using outremonde::kBarre;
    outremonde::Etat& e = omPartie_->etat;
    // Keys 1 to 5 (theirs in the Outremonde: never a power's, PowerKeys): the slot's object, used.
    constexpr SDL_Scancode kTouches[kBarre] = {SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_4, SDL_SCANCODE_5};
    uint8_t bas = 0;
    for (int i = 0; i < kBarre; ++i) {
        if (in.keyPressed(kTouches[i]) && !(omTouches_ & 1u << i)) omOrdres_.push_back(Commande::barre(BarreOp::Utiliser, i).pack());
        if (in.keyDown(kTouches[i])) bas = static_cast<uint8_t>(bas | 1u << i);  // held: the system's repeat uses nothing more
    }
    omTouches_ = bas;
    // The wheel: the next or the previous slot that holds an object.
    if (const float wh = in.wheel(); wh != 0.0f) {
        const int d = wh < 0.0f ? 1 : kBarre - 1;
        for (int k = 1, i = (e.choisie + d) % kBarre; k < kBarre; ++k, i = (i + d) % kBarre)
            if (!e.barre[static_cast<size_t>(i)].empty()) {
                omOrdres_.push_back(Commande::barre(BarreOp::Choisir, i).pack());
                break;
            }
    }
    // A usable object new in the bag (not there at the last frame), on no slot: pinned in the first free one. A save of
    // before the bar (Etat::remplir): every usable object of the bag is new once.
    std::vector<std::string> ici;
    std::vector<int> ou;
    for (int c = 0; c < e.sac.taille(); ++c) {
        const outremonde::Pile& pile = e.sac.cases[static_cast<size_t>(c)];
        const outremonde::Objet* o = pile.vide() ? nullptr : omPartie_->catalogue().objet(pile.id);
        if (o && !o->usage.empty() && std::find(ici.begin(), ici.end(), o->id) == ici.end()) {
            ici.push_back(o->id);
            ou.push_back(c);
        }
    }
    if (!omVusPret_ && !e.remplir) omVus_ = ici;
    omVusPret_ = true;
    e.remplir = false;
    std::array<bool, kBarre> pris{};
    for (int i = 0; i < kBarre; ++i) pris[static_cast<size_t>(i)] = !e.barre[static_cast<size_t>(i)].empty();
    for (size_t n = 0; n < ici.size(); ++n) {
        if (std::find(omVus_.begin(), omVus_.end(), ici[n]) != omVus_.end() || std::find(e.barre.begin(), e.barre.end(), ici[n]) != e.barre.end()) continue;
        const auto libre = std::find(pris.begin(), pris.end(), false);
        if (libre == pris.end()) break;
        *libre = true;
        omOrdres_.push_back(Commande::barre(BarreOp::Epingler, static_cast<int>(libre - pris.begin()), ou[n]).pack());
    }
    omVus_ = std::move(ici);
}

void GameScene::outremondeOrder(uint32_t command) {
    if (!omPartie_ || !world_ || omAgain_) return;
    InputFrame frame;
    frame.command = command | InputFrame::kCommandStill;  // the whole step: nothing else of the world moves
    stepWorld(*world_, frame, kSimDt);
    outremondeFollow(false);
    syncPowerKeys();  // a power put on or away from the pause: the keys on screen follow at once (a still step has no input)
    omCompanions_.update(*world_, 0.0f);  // a pocket used from the pause: what a « Porteuse » lends is read again before the pause's line
}

bool GameScene::outremondeLeaving() const { return omAgain_ || (omPartie_ && omPartie_->suite() != outremonde::Partie::Suite::Aucune); }

void GameScene::outremondeFormes(bool atOnce) {
    if (!opt_.level) return;
    const uint16_t earned = outremonde::formesEarned(*opt_.level, omLayout_, omSave_);
    bool won = false;
    for (int i = 1; i < outremonde::kFormes; ++i) {
        const auto f = static_cast<outremonde::Forme>(i);
        if (!(earned & outremonde::formeBit(f)) || (omSave_.formes.owned & outremonde::formeBit(f))) continue;
        omSave_.formes.owned |= outremonde::formeBit(f);
        omSave_.formes.annonce |= outremonde::formeBit(f);  // told once no title is on screen (outremondeFormeNews), kept until then
        won = true;
        if (atOnce && world_) world_->player().grantForme(f);
    }
    if (won && !atOnce) outremondeSave();  // on arrival: kept at once (a guardian's defeat is saved by its own event)
}

bool GameScene::outremondeAnnonce() const {
    // One at a time, never over another title (« VAINCU », a region's name, « Plus de vies »): it waits for its end.
    // … nor while the messages are not drawn (« Mode concentré », the wheel of the forms open): it would be used up unseen.
    // … nor while Nova falls (the world stays « Playing » for the 1.1 s of it): the visit is made again right after, unread.
    if (!world_ || world_->state() != WorldState::Playing || world_->cinematic().active() || omAgain_ || ended_ || !messagesVisible(g_.settings.gameplay) ||
        world_->player().formes().wheel || !world_->player().alive())
        return false;
    const auto& shown = world_->messages();
    return std::none_of(shown.begin(), shown.end(), [](const WorldMessage& m) {
        return (m.style == WorldMessage::Style::Title || m.style == WorldMessage::Style::Boss) && m.age < m.duration;
    });
}

void GameScene::outremondeVifAvis() {
    if (!omPartie_ || omPartie_->avisGardes().empty() || !outremondeAnnonce()) return;
    world_->hint(omPartie_->avisGardes().front(), 6.0f);
    omPartie_->avisGardeMontre();
}

void GameScene::outremondeCartesAvis() {
    // A player who finished the Antichambre when it had fewer cards: told once, never sent back to it.
    const int cartes = static_cast<int>(tutorial::outremondeCards().size());
    if (opt_.outremondeEssai || g_.progression.outremondeTutorial != "finished" || g_.progression.outremondeCards >= cartes || !outremondeAnnonce()) return;
    g_.progression.outremondeCards = cartes;
    g_.progression.save();
    world_->hint("Du nouveau dans l'Antichambre : pause, « Refaire le didacticiel ».", 7.0f);
}

void GameScene::outremondeKeysAvis() {
    // The wheel's key and button are its own in the Outremonde (PowerKeys: the command wins): a power the player had
    // set on one of them has none here — said at each arrival, with where to give it another.
    // Only a power she has found (the others have no key to speak of yet), and for the device being played.
    if (!world_ || !omPartie_) return;
    const std::string form = actionLabel(Action::Form);
    const bool pad = g_.app.input().lastDevice() == InputDevice::Gamepad;
    for (const ResolvedPowerKey& k : powerKeys_.powers) {
        if (!omPartie_->trouve(k.power) || (pad ? k.padCommand : k.keyCommand) != form) continue;
        const PowerDefinition* def = g_.content.power(k.power);
        world_->hint(std::format("{} : sa touche est celle de la roue des formes. Pause › Touches de ce niveau pour lui en donner une autre.",
                                 def ? def->name : k.power),
                     8.0f);
        return;
    }
}

void GameScene::outremondeFormeNews() {
    // What is still to tell lives in the save: a visit made again before the title (a life lost during « VAINCU »,
    // the game left) tells it at the next one.
    if (!(omSave_.formes.annonce & omSave_.formes.owned) || !outremondeAnnonce()) return;
    outremonde::Forme f = outremonde::Forme::Count;
    for (int i = 1; i < outremonde::kFormes && f == outremonde::Forme::Count; ++i)
        if (omSave_.formes.annonce & omSave_.formes.owned & outremonde::formeBit(static_cast<outremonde::Forme>(i))) f = static_cast<outremonde::Forme>(i);
    omSave_.formes.annonce &= static_cast<uint16_t>(~outremonde::formeBit(f));
    outremondeSave();
    WorldMessage m;
    m.style = WorldMessage::Style::Title;
    m.text = std::format("Forme {}", outremonde::formeInfo(f).name);
    m.subtitle = Glyphs::keyAndButton(g_.app.input(), Action::Form) + " + direction : la roue des formes";
    m.duration = 5.0f;
    world_->message(m);
}

void GameScene::outremondeCarteNews() {
    // Nothing is written « unlocked »: what is won is read again from the save, and only what was told is kept
    // (Save::annonces). A game already far gets everything at its first frame, in one title. Never in the trial, nor when
    // nothing can be written (it would be told again at each visit).
    if (!omPartie_ || opt_.outremondeEssai || omSave_.newer) return;
    std::vector<std::string> cles, regions;
    for (const outremonde::Region& r : omLayout_.regions) {
        const std::string cle = "voyage:" + r.id;
        if (r.id == omPartie_->regionSeuil() || !omPartie_->regionAntre(r.id) || !omPartie_->regionOuverte(r.id) || omSave_.annonces.contains(cle)) continue;
        cles.push_back(cle);
        regions.push_back(r.name);
    }
    if (cles.empty() || !outremondeAnnonce()) return;
    omSave_.annonces.insert(cles.begin(), cles.end());
    outremondeSave();
    WorldMessage m;
    m.style = WorldMessage::Style::Title;
    m.text = "Ta carte s'enrichit";
    m.subtitle = outremonde::annonceCarte(regions);
    m.duration = 5.0f;
    world_->message(m);
}

std::string GameScene::outremondeCarteLigne() const {
    if (omPartie_ && omPartie_->voyageFerme()) return "Voyager : fermé pendant cette visite";  // a later version's save
    return omPartie_ && omPartie_->voyageGagne() ? "Voyager de balise en balise" : "Voyager : bats un gardien";
}

void GameScene::outremondeSave() {
    // The last life lost: the Seuil, however this visit ends (made again, left during the fall, the window closed).
    if (omPartie_ && omPartie_->suite() == outremonde::Partie::Suite::Seuil) omSave_.balise.clear();
    if (omPartie_) omSave_.objets = omPartie_->etat.toJson();  // 2.192: lives, purse, bag
    if (omPartie_) omSave_.vif = omPartie_->vif;
    if (omPartie_) {  // the balises touched: written from now on, empty too (the count of an older save is done)
        omSave_.balises = omPartie_->balises;
        omSave_.balisesLues = true;
    }
    if (omPartie_ && omPartie_->base) omSave_.extra["base"] = omPartie_->base->etat.toJson();  // étape 4
    if (omPartie_ && omPartie_->demarree()) {
        // The choice; what a later version's world gives and this one does not stays chosen (as `powers` keeps it found).
        // Each keeps the place it had in the list read: that version's order of slots, which bounds the list itself.
        std::vector<std::string> chosen = omPartie_->equipes;
        auto has = [](const std::vector<std::string>& l, const std::string& id) { return std::find(l.begin(), l.end(), id) != l.end(); };
        const std::vector<std::string> read = omSave_.equipes ? *omSave_.equipes : std::vector<std::string>{};
        for (size_t i = 0; i < read.size(); ++i)
            if (const std::string& id = read[i]; !has(chosen, id) && !has(omPartie_->tablettes, id) && !has(omPartie_->trouves, id) && has(omSave_.powers, id))
                chosen.insert(chosen.begin() + static_cast<std::ptrdiff_t>(std::min(i, chosen.size())), id);
        omSave_.equipes = std::move(chosen);
    }  // the powers chosen (the visit started: demarrer read them)
    // Étape 3: a life lost (the last balise, or the Seuil): she comes back as herself, whatever form she fell in.
    if (omPartie_ && (omPartie_->suite() == outremonde::Partie::Suite::Balise || omPartie_->suite() == outremonde::Partie::Suite::Seuil))
        omSave_.formes.current = outremonde::Forme::Nova;
    // 2.236: her mount's health as it stands (in the saddle); a life lost gives it back whole, as her hearts.
    if (const Mount* m = world_ ? world_->player().mount() : nullptr; m && m->def && m->def->id == omSave_.monture.espece) omSave_.monture.pv = m->hp;
    if (omPartie_ && (omPartie_->suite() == outremonde::Partie::Suite::Balise || omPartie_->suite() == outremonde::Partie::Suite::Seuil))
        omSave_.monture.pv.reset();
    // Grand monde, step 5: the map of the whole world, the other files' cells as the save had them, this one's as seen.
    ExploredMap all;
    if (omCadre_.w > 0.0f) {
        all.reset(omCadre_);
        const Vec2 mine = all.bounds.pos() + omSave_.repere;
        all.place(omSave_.map, omSave_.mapCols, omSave_.mapRows, Vec2{static_cast<float>(omSave_.mapX), static_cast<float>(omSave_.mapY)}, mine);
        const int c0 = static_cast<int>(std::floor((explored_.bounds.x - all.bounds.x) / all.cell)), r0 = static_cast<int>(std::floor((explored_.bounds.y - all.bounds.y) / all.cell));
        for (int r = std::max(0, r0); r < std::min(all.rows, r0 + explored_.rows); ++r)
            for (int c = std::max(0, c0); c < std::min(all.cols, c0 + explored_.cols); ++c) all.seen[static_cast<size_t>(r * all.cols + c)] = 0;
        all.place(explored_.seenOnly(), explored_.cols, explored_.rows, explored_.bounds.pos() + omSave_.repere, mine);
    }
    const ExploredMap& kept = omCadre_.w > 0.0f ? all : explored_;
    omSave_.mapCols = kept.cols;
    omSave_.mapRows = kept.rows;
    omSave_.map = kept.seenOnly();  // the rooms of the maps read are told again from Etat::cartes
    omSave_.mapX = static_cast<int>(std::lround(kept.bounds.x + omSave_.repere.x));
    omSave_.mapY = static_cast<int>(std::lround(kept.bounds.y + omSave_.repere.y));
    if (!omSave_.write()) Log::warn("Outremonde : sauvegarde impossible");
}

std::unique_ptr<Scene> makeOutremonde(GameServices& g, PlayOptions opt) {
    std::string error;
    // Grand monde, step 4: the file comes from the world's index; step 5: the one the save says she is in (none, or one the
    // index does not name: the first, where a game starts).
    const outremonde::Monde monde = outremonde::Monde::lire();
    const outremonde::Monde::Fichier* in = &monde.fichiers.front();
    if (const auto s = FileUtil::loadJsonIfExists(outremonde::Save::file()); s && s->is_object())
        if (const outremonde::Monde::Fichier* f = monde.fichier(jstr(*s, "fichier"))) in = f;
    if (in != &monde.fichiers.front()) opt.outremondeFichier = in->id;
    const std::string& file = in->fichier;
    auto level = outremonde::loadLevel(&error, file.c_str());
    if (!level && file != outremonde::kLevelFile) {  // an index naming a file that is not there
        level = outremonde::loadLevel(&error);
        opt.outremondeFichier.clear();
    }
    if (!level) {
        Log::error("Outremonde illisible : {}", error);
        return nullptr;
    }
    opt.level = std::move(*level);  // as built: the scene applies the save (GameScene::outremondePrepare)
    opt.outremonde = true;
    return makeGameScene(g, outremonde::kLevelId, std::move(opt));
}

std::unique_ptr<Scene> makeOutremondeEssai(GameServices& g, PlayOptions opt) {
    std::string error;
    auto level = outremonde::loadLevel(&error, outremonde::kAntichambreFile);
    if (!level) {
        Log::error("Antichambre illisible : {}", error);
        return nullptr;
    }
    opt.level = std::move(*level);
    opt.outremonde = true;
    opt.outremondeEssai = std::make_shared<const outremonde::Save>(outremonde::Save::essai());
    const std::string id = opt.level->id;
    return makeGameScene(g, id, std::move(opt));
}

std::unique_ptr<Scene> makeSeuil(GameServices& g) {
    if (auto s = makeOutremonde(g)) return s;
    return makePlanetMap(g);
}

std::unique_ptr<Scene> makeOutremondeEntree(GameServices& g) {
    return g.progression.outremondeTutorial.empty() ? makeTutorialWelcome(g, true) : makeOutremonde(g);
}

}  // namespace cosmic
