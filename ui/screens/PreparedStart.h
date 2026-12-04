#pragma once

// 2.117.1 — the next attempt's start, prepared during this one (docs/GHOST_RACING.md § « Départ
// lancé » › « Recommencer sans attendre »). A launched start (game/ghost/LaunchedStart.h) or a
// StartPos on the SOB path (game/ghost/SobPath.h) plays the replay holding a best quietly from its
// own start up to its moment there (SobPreroll): a few hundred milliseconds early in a level, one
// or two seconds near the end of a long one. Rather than doing it again after each « Recommencer »,
// the attempt being played prepares the next one's start meanwhile: a second world, built as the
// attempt's own (GameScene::newWorld), out of sight (GameWorld::setOffstage: nothing heard, felt or
// shown), played by that replay with a little of each frame, its steps recorded by its own recorder
// as the attempt's own would be. « Recommencer » hands it to the next attempt (PlayOptions), which
// takes it only for the very same start (the same replay, the same moment, the same level version,
// the same settings): ready, Nova is there at once; half-way, the preparation goes on from there.
// Its state is the replay's own state there, step for step the same as preparing it again (test
// « launched start: the next attempt prepared during this one… »); nothing of the simulation changes.

#include <cstdint>
#include <memory>
#include <string>

#include "engine/core/Paths.h"
#include "game/gameplay/BossTraining.h"
#include "game/gameplay/GameWorld.h"
#include "game/ghost/SobPath.h"
#include "game/online/Replay.h"

namespace cosmic {

struct PreparedStart {
    enum class Kind : uint8_t { Launched, StartPos };
    Kind kind = Kind::Launched;
    // What it is the start of: the next attempt takes it only for the same.
    std::string levelId, levelKey;
    std::string from, checkpoint;  // a launched start: the segment before, the checkpoint opening the range
    int startPosId = 0;            // a StartPos: its id
    fs::path file;                 // the replay played (the best it holds)
    float chrono = 0.0f;           // where it stops (its chronometer)
    float handoff = 0.0f;          // a launched start: its chronometer at the checkpoint
    float screenShake = 1.0f, particleQuality = 1.0f;  // the world's settings (WorldServices)
    SectionTrainingStart setup;    // how that replay started
    std::shared_ptr<ReplayData> replay;
    // The world (declared before the preroll, which refers to it: destroyed after it).
    std::unique_ptr<GameWorld> world;
    std::unique_ptr<SobPreroll> preroll;  // null once over
    ReplayRecorder recorder;              // its steps, as the attempt's recorder takes them
    std::string attemptId;
    bool arrived = false, failed = false;
    uint32_t tick = 0;  // the replay's steps played (when arrived)

    bool ready() const { return arrived && !failed; }
};

}  // namespace cosmic
