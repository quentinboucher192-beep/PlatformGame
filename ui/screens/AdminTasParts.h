#pragma once
// ADMINISTRATION › TAS: what the files of the screen share (AdminTasMap.cpp, AdminTasMemory.cpp,
// AdminTasBest.cpp) — the level drawn small (its world and renderer, loaded once and kept: the map, the
// sections, the configurations of the memory, the best run) and the map view's sums (world ↔ screen), the
// sections' names and times. Internal to the screen.

#include <cstdint>
#include <future>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/Math.h"
#include "game/gameplay/GameRenderer.h"
#include "game/gameplay/GameWorld.h"
#include "game/levels/LevelData.h"
#include "ui/screens/AdminTas.h"

namespace cosmic {

class GameServices;
struct TasCurveVersion;

/// The level drawn small: its world (an editor's: nothing moves), its renderer (terrain baked over frames).
struct AdminTas::LevelView {
    std::string levelId;
    int state = 0;  // 1: its file read on a thread, 2: ready, 3: unavailable
    std::future<std::optional<LevelData>> reading;
    std::string mount;
    LevelData level;
    std::unique_ptr<GameWorld> world;
    GameRenderer renderer;
    size_t terrainLeft = 1;
    Rect lastWindow;
    float bakedAt = -1.0f;  // (its terrain baked once a frame at most)
};

namespace tasmap {

/// « 10,984 s », « −1,549 s », « +2,000 s » (seconds, the French decimal comma).
std::string seconds(int64_t ms, bool sign);
/// « x 4 802 »
std::string atX(int x);
/// The tab's name of a section: « DÉPART → CP1 », « CP2 → CP3 », « CP6 → ARRIVÉE ».
std::string sectionTabName(int k, int checkpoints);
/// The times of a run in each section (start → CP1, …, CPn → exit); empty when one is missing.
std::vector<int64_t> sectionTimes(const std::vector<int64_t>& splits, int64_t timeMs, int sections);
/// The runs the sections compare: the best one now and the one the training started from.
struct RunTimes {
    int sections = 0;
    int64_t bestMs = 0, startMs = 0;
    std::vector<int64_t> bestSplits, startSplits;
    std::vector<int64_t> best, start;  // per section
    int64_t splitAt(const std::vector<int64_t>& splits, int k) const {  // the clock at the start of section k
        return k <= 0 ? 0 : static_cast<size_t>(k - 1) < splits.size() ? splits[static_cast<size_t>(k - 1)] : 0;
    }
};
RunTimes runTimesOf(const TasProgress* p, const TasCurveVersion* v, int checkpoints);
const TasCurveVersion* currentVersion(GameServices& g, const tasadmin::Row& row);
int checkpointCount(const TasProgress* p, const TasCurveVersion* v);
/// A checkpoint's label in the level (the progress file's, else the curve's): « Canopée brisée ».
std::string checkpointLabel(const TasProgress* p, const TasCurveVersion* v, int k);
/// World ↔ screen of a map view drawn in `dst`.
Vec2 toScreen(const AdminTas::MapView& v, const Rect& dst, float x, float y);
Vec2 toWorld(const AdminTas::MapView& v, const Rect& dst, Vec2 s);
Rect visibleWorld(const AdminTas::MapView& v, const Rect& dst);
void fitView(AdminTas::MapView& v, const Rect& box, const Rect& dst);

}  // namespace tasmap

}  // namespace cosmic
