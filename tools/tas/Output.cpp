#include "tools/tas/Output.h"
#include "CosmicVersion.h"

#include <cmath>
#include <memory>

#include "engine/audio/AudioSystem.h"
#include "engine/core/FileUtil.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/levels/LevelData.h"
#include "game/online/OnlineRecord.h"
#include "game/tas/TasVerify.h"
#include "tools/tas/Search.h"

namespace cosmic::tas {

namespace {

/// A world on the normal heap, as the game sets one up for a run of a campaign level.
struct PlainWorld {
    AudioSystem audio;
    ResourceManager res;
    std::unique_ptr<GameWorld> world;
    PlainWorld(const ContentDatabase& content, const LevelData& level, bool keysPerSlot) {
        res.init(nullptr, &audio);
        WorldServices services{res, audio, content, nullptr, 1.0f, 1.0f};
        world = std::make_unique<GameWorld>(services, WorldMode::Play);
        world->setKeysPerSlot(keysPerSlot);
        world->load(level);
        world->seedGameplay(levelSeed(level.id));
    }
};

int64_t ms(float seconds) { return static_cast<int64_t>(std::llround(static_cast<double>(seconds) * 1000.0)); }

}  // namespace

std::string toolVersion() {
    return std::string("cosmic_tas 1 / ") + COSMIC_VERSION_STRING + " / sim " + std::to_string(kSimulationVersion);
}

Verified recordAndVerify(const ContentDatabase& content, const LevelData& level, const LevelFingerprint& fp, RunCategory category,
                         const std::vector<InputFrame>& inputs, int64_t explored) {
    Verified v;
    // 1. The run recorded by the game's recorder, as GameScene records an official run.
    PlainWorld live(content, level, true);
    GameWorld& w = *live.world;
    ReplayRecorder rec;
    rec.begin(level.id, fp.hash, makeUuidV4(), w.gameplaySeed());
    std::vector<TasSplit> splits;
    w.eventObserver = [&](const std::string& src, const std::string& trig) {
        rec.onWorldEvent(src, trig);
        if (trig == "checkpoint") splits.push_back({src, ms(w.timer().elapsed())});
    };
    std::vector<Vec2> route;
    auto sampleRoute = [&] {
        if (!w.timer().running() && route.empty()) return;
        const float t = static_cast<float>(route.size()) * static_cast<float>(kTasRouteIntervalMs) / 1000.0f;
        if (w.timer().elapsed() + 1e-4f >= t && w.player().alive()) route.push_back(w.player().feet());
    };
    for (const InputFrame& f : inputs) {
        rec.recordInput(f);
        stepWorld(w, f, kSimDt);
        rec.tick(w);
        if (w.timer().running()) sampleRoute();
    }
    if (w.state() != WorldState::Outro && w.state() != WorldState::Completed) {
        v.why = "la course n'atteint pas la sortie";
        return v;
    }
    route.push_back(w.player().feet());  // where the clock stopped
    const float clock = w.timer().elapsed();
    // The outro to its end, as a player watches or skips it (the clock has stopped).
    int cinematic = 0;
    for (int i = 0; i < 120 * 120 && w.state() != WorldState::Completed; ++i) {
        const InputFrame f = playerFrame(w, InputFrame{}, cinematic);
        rec.recordInput(f);
        stepWorld(w, f, kSimDt);
        rec.tick(w);
    }
    if (w.state() != WorldState::Completed) {
        v.why = "le niveau ne se termine pas après la sortie";
        return v;
    }
    rec.finish(w, w.timer().elapsed());
    ReplayData replay = rec.take();
    const RunStats stats = w.stats();
    const int64_t timeMs = ms(w.timer().elapsed());
    if (timeMs != ms(clock)) {
        v.why = "le chrono a bougé après la sortie";
        return v;
    }

    // 2. The replay as it is written, played again by the normal replay playback; 3. the
    // category, by the rules of the records (game/tas/TasVerify.h, as every game checks a run
    // downloaded from Cosmic Online).
    const std::vector<uint8_t> bytes = replay.encode();
    std::string err;
    auto back = ReplayData::decode(bytes, &err);
    if (!back || !back->exact()) {
        v.why = "replay illisible : " + err;
        return v;
    }
    TasRecord& r = v.record;
    r.levelId = level.id;
    r.levelVersion = fp.version;
    r.levelHash = fp.hash;
    r.simVersion = kSimulationVersion;
    r.category = category;
    r.timeMs = timeMs;
    r.splits = std::move(splits);
    r.explored = explored;
    r.computedAt = FileUtil::nowString().substr(0, 10);
    r.tool = toolVersion();
    r.route = std::move(route);
    r.deaths = stats.deaths;
    r.damageTaken = stats.damageTaken;
    r.collectibles = stats.collectibles();
    r.totalCollectibles = stats.totalCollectibles();
    r.replay = tasReplayFileName(category);
    const TasCheck check = verifyTasReplay(content, level, r, *back);
    if (!check.ok) {
        v.why = check.why;
        return v;
    }
    v.replay = std::move(*back);
    v.bytes = bytes;
    v.ok = true;
    return v;
}

std::string guideRefusal(const ReplayData& r, const std::string& levelId, const std::string& levelHash) {
    if (!r.exact()) return "pas un replay exact (entrées absentes)";
    if (r.levelId != levelId) return "replay d'un autre niveau (" + r.levelId + ")";
    if (!r.team.empty() || !r.challengeRules.empty()) return "pas une course seule sans règles de défi";
    if (!r.keysPerSlot) return "replay enregistré avant les touches par emplacement";
    if (r.levelHash != levelHash) return "replay d'une autre version du niveau (empreinte " + r.levelHash.substr(0, 12) + "…, attendue " + levelHash.substr(0, 12) + "…)";
    if (r.simVersion != kSimulationVersion)
        return "replay d'une autre version de la simulation (" + std::to_string(r.simVersion) + ", attendue " + std::to_string(kSimulationVersion) + ")";
    return {};
}

bool readGuideReplay(const std::string& path, const std::string& levelId, const std::string& levelHash, std::vector<InputFrame>& out, std::string& replayId,
                     std::string& why) {
    auto bytes = FileUtil::readBinary(Paths::fromUtf8(path));
    if (!bytes) {
        why = "fichier illisible";
        return false;
    }
    auto r = ReplayData::decode(*bytes, &why);
    if (!r) return false;
    why = guideRefusal(*r, levelId, levelHash);
    if (!why.empty()) return false;
    out = r->inputs;
    replayId = r->attemptId;
    return true;
}

std::vector<RouteHint> routeOf(const ReplayData& r) {
    std::vector<RouteHint> out;
    const float hz = static_cast<float>(std::max<uint16_t>(1, r.sampleHz));
    out.reserve(r.frames.size());
    for (size_t i = 0; i < r.frames.size(); ++i) out.push_back({{r.frames[i].x, r.frames[i].y}, static_cast<float>(i) / hz});
    return out;
}

bool readRouteReplay(const std::string& path, const std::string& levelId, std::vector<RouteHint>& route, std::vector<int64_t>& splits, std::string& why) {
    auto bytes = FileUtil::readBinary(Paths::fromUtf8(path));
    if (!bytes) {
        why = "fichier illisible";
        return false;
    }
    auto r = ReplayData::decode(*bytes, &why);
    if (!r) return false;
    if (r->levelId != levelId) {
        why = "replay d'un autre niveau (" + r->levelId + ")";
        return false;
    }
    if (!r->team.empty()) {
        why = "pas une course seule";
        return false;
    }
    route = routeOf(*r);
    if (route.size() < 2) {
        why = "replay sans positions";
        return false;
    }
    splits.clear();
    for (const ReplayEvent& e : r->events)
        if (e.type == ReplayEventType::Split) splits.push_back(r->splitTimeMs(e));
    return true;
}

bool readSeedReplay(const std::string& path, const std::string& levelId, std::vector<InputFrame>& out, std::string& why) {
    auto bytes = FileUtil::readBinary(Paths::fromUtf8(path));
    if (!bytes) {
        why = "fichier illisible";
        return false;
    }
    auto r = ReplayData::decode(*bytes, &why);
    if (!r) return false;
    if (!r->exact() || r->levelId != levelId || !r->team.empty() || !r->challengeRules.empty() || !r->keysPerSlot) {
        why = "pas un replay exact d'une course seule de ce niveau (touches par emplacement)";
        return false;
    }
    out = r->inputs;
    return true;
}

}  // namespace cosmic::tas
