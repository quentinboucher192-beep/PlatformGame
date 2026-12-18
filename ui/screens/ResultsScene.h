#pragma once

#include <memory>
#include <optional>
#include <string>

#include "game/online/Replay.h"
#include "engine/core/Scene.h"
#include "game/levels/LevelData.h"
#include "game/online/OnlineRecord.h"
#include "game/companion/Companion.h"
#include "game/records/BossStats.h"
#include "game/records/Records.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/CosmicStyle2.h"

namespace cosmic {

class GameServices;
class GameScene;
class LevelRatingPanel;

struct ResultsData {
    RunResult run;
    RecordUpdate update;
    LevelRecord previous;
    LevelData level;
    std::string failReason;
    /// 2.48: a hardcore (EXTRÊME) level: « Réessayer en entraînement » after a fall; `practice`:
    /// this run was one (respawns where Nova fell, not ranked).
    bool hardcore = false, practice = false;
    std::string nextLevel;
    bool editorTest = false;
    bool fromOnline = false;  // launched from ONLINE: back goes to ONLINE
    bool fromWorkshop = false;  // a WORKSHOP level: back goes to the WORKSHOP
    /// Exact replay of the run (official levels played from their start).
    std::shared_ptr<ReplayData> replay;
    /// Performance kept for Cosmic Online (nullopt: not an improvement / not rankable).
    std::optional<OnlineAttempt> online;
    /// EXTRÊME level: the attempt's progress for the « course à la vérification » (the
    /// game's estimate; the server computes the ranked score from the replay).
    std::optional<float> raceScore;
    int raceBosses = 0, raceBossTotal = 0;
    /// Where its leaderboard is: "official" or "community", the level id, version, hash.
    std::string raceKind, raceLevelId, raceHash;
    /// Bosses beaten during the run (statistics: victories, fights without a hit).
    std::vector<BossFightTracker::Event> bossKills;
    /// 2.160: what the run gave the companion (total 0: nothing).
    CompanionGain companion;
    int raceVersion = 0;
    /// Segments of the run and the ghosts raced (Ghost Racing); null when not finished.
    std::shared_ptr<const SegmentSummary> segments;
};

/// End-of-level screen: animated statistics, comparison with the personal record, the
/// reference time and the medal goals, medal award and next actions.
class ResultsScene : public Scene {
public:
    ResultsScene(GameServices& g, GameScene& game, ResultsData data) : g_(g), game_(game), d_(std::move(data)) {}
    void onEnter() override;
    void update(float dt) override;
    void render(float alpha) override;
    bool isOverlay() const override { return true; }
    int announcementMoment() const override { return 2; }
    bool updatesSceneBelow() const override { return true; }

private:
    bool rewardsChecked_ = false;
    bool eventsWoken_ = false;  // 2.169.1
    void drawOnlineStatus(const Rect& area);
    void drawRace(const Rect& area);
    void drawBosses(const Rect& area);

    GameServices& g_;
    GameScene& game_;
    ResultsData d_;
    float t_ = 0.0f;
    int lastTick_ = -1;
    bool medalPlayed_ = false;
    /// Rating of the official level just finished (Cosmic Online, logged in only).
    std::shared_ptr<LevelRatingPanel> rating_;
    // 2.84: the Cosmic kit (the level's planet, chrome titles, holographic cards, plates).
    float dt_ = 0.0f;
    cstyle::PlanetScenery scenery_;
    cstyle::ChromeText title_, recordTitle_;
    cstyle::HoloCard statsCard_, medalCard_;
    cstyle::Anims anims_;
};

}  // namespace cosmic
