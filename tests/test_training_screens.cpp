// 2.91 — the training screens by the keyboard: ENTRAÎNEMENT › « Segments et enchaînements » (its
// grid of ranges, the chosen range, « Startpos et mesures »), a section training where F5 places a
// StartPos and F8 the measure points (through the inputs), and Pause › « Startpos et mesures ».
// 2.92: the strips draw the level itself (what is drawn over them inside), and « Startpos et
// mesures » adds, moves by the pixel and deletes the StartPos and the measure points.
// 2.95: a StartPos lies on the SOB path (placed, moved along it, refused off it or twice in one
// place); F5 to F8 act in every training; a checkpoint lit only after a fall beyond it never starts
// a segment (TrainingSession).
// 2.117: segment N ≥ 2 starts with a launched start (that run's last second, then Nova at the
// checkpoint in its state there; R starts it again), its fallbacks, what it counts, its banner.

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <thread>

#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "game/GameServices.h"
#include "game/gameplay/StartPos.h"
#include "engine/core/FileUtil.h"
#include "game/gameplay/GameWorld.h"
#include "game/ghost/Ghost.h"
#include "game/ghost/GhostStore.h"
#include "game/ghost/LaunchedStart.h"
#include "game/ghost/MeasurePoints.h"
#include "game/ghost/PersonalBests.h"
#include "game/ghost/SobPath.h"
#include "game/ghost/StartPosStore.h"
#include "game/ghost/TrainingSegments.h"
#include "game/online/LevelFingerprint.h"
#include "game/online/Replay.h"
#include "game/player/Player.h"
#include "ui/screens/TrainingSession.h"
#include "game/levels/LevelData.h"
#include "game/player/PlayerConfig.h"
#include "tests/TasFixtures.h"
#include "tests/TestFramework.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/PauseScene.h"
#include "ui/screens/TrainingStrip.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

namespace {

void key(SDL_Scancode sc, SDL_Keycode k) {
    SDL_Event down{};
    down.type = SDL_EVENT_KEY_DOWN;
    down.key.scancode = sc;
    down.key.key = k;
    down.key.down = true;
    SDL_PushEvent(&down);
    SDL_Event up = down;
    up.type = SDL_EVENT_KEY_UP;
    up.key.down = false;
    SDL_PushEvent(&up);
}

/// A headless game at `w` x `h` in `lang`.
struct Rig {
    Application app;
    std::unique_ptr<GameServices> g;
    Rig(int w, int h, Language lang) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        AppConfig cfg;
        cfg.headless = true;
        cfg.width = w;
        cfg.height = h;
        cfg.vsync = false;
        app.init(cfg);
        app.headlessDt = 1.0f / 30.0f;
        g = std::make_unique<GameServices>(app);
        g->loadAll();
        app.onSceneRender = [this](bool covered) { g->ui.sceneInput = !covered; };
        g->progression.tutorial = "finished";
        g->settings.gameplay.attractTrailer = false;
        g->progression.asterionFilmSeen = true;
        g->settings.language = i18n::code(lang);
        g->applySettings();
    }
    ~Rig() {
        g->online.shutdown();
        app.shutdown();
        app.onSceneRender = nullptr;
        i18n::setLanguage(Language::French);
    }
    void press(SDL_Scancode sc, SDL_Keycode k, int frames = 3) {
        key(sc, k);
        app.runFrames(frames);
    }
};

/// Frames until `done` (the level's pictures are made off the frame's path); false after a minute.
template <class F>
bool waitFor(Rig& rig, F done) {
    const auto t0 = std::chrono::steady_clock::now();
    while (!done()) {
        if (std::chrono::steady_clock::now() - t0 > std::chrono::seconds(60)) return false;
        rig.app.runFrames(1);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

bool inside(const Rect& o, const Rect& a) { return o.x >= a.x - 0.5f && o.y >= a.y - 0.5f && o.right() <= a.right() + 0.5f && o.bottom() <= a.bottom() + 0.5f; }

/// No text left in French (English, the audit on since startAudit()).
void checkAudit() {
    std::vector<i18n::AuditFinding> wrong = i18n::auditFindings();
    for (size_t i = 0; i < wrong.size() && i < 30; ++i)
        std::fprintf(stderr, "  [%s] %s -> %s\n", wrong[i].reason.c_str(), wrong[i].text.c_str(), wrong[i].shown.c_str());
    CHECK(wrong.empty());
    i18n::stopAudit();
}

/// 2.95: a machine's run of Les Ruines Suspendues as a full run of mine with its exact replay: every
/// segment's best holds a replay — the whole SOB path. (2.112: tests/TasFixtures.h's, of the simulation
/// 22: the run shipped in data/tas, of the simulation 21, no longer plays where its replay says.)
bool addTasRun(GameServices& g, const std::string& key) {
    auto bytes = FileUtil::readBinary(test::tasFixtureReplay());
    if (!bytes) return false;
    auto rd = ReplayData::decode(*bytes);
    auto level = g.content.loadLevel("sylvanox_01");
    if (!rd || !level) return false;
    GhostTrack track;
    track.load(*rd);
    std::vector<std::pair<std::string, Vec2>> cps;
    for (const LevelObject& o : level->objects)
        if (o.type == "checkpoint") cps.push_back({o.id, o.rect.bottomCenter()});
    BestAttempt a;
    a.passage = BestPassage::ofSplits(track.splits(), checkpointsOfTrack(track, cps), static_cast<float>(rd->durationMs) / 1000.0f);
    a.source = BestSource::Run;
    a.date = "2026-11-27 09:00";
    a.replay = &*bytes;
    g.bests.add(key, a);
    return g.bests.sob(key) > 0.0f;
}

/// The request the ghost setup builds for a level (its checkpoints left to right).
ChainTrainingRequest requestFor(GameServices& g, const std::string& levelId, const std::string& hash) {
    ChainTrainingRequest r;
    auto level = g.content.loadLevel(levelId);
    CHECK(level.has_value());
    r.levelId = levelId;
    r.levelName = level->name;
    r.levelHash = hash;
    r.levelBounds = level->bounds;
    for (const LevelObject& o : level->objects)
        if (o.type == "checkpoint")
            r.checkpoints.push_back({o.id, o.propStr("label"), o.rect.bottomCenter(), (o.rect.bottomCenter().x - level->bounds.x) / level->bounds.w});
    std::sort(r.checkpoints.begin(), r.checkpoints.end(), [](const auto& a, const auto& b) { return a.at < b.at; });
    return r;
}

}  // namespace

TEST_CASE("training screens: the grid of ranges and the chosen range, by the keyboard, in French and in English") {
    for (Language lang : {Language::French, Language::English}) {
        Rig rig(1280, 720, lang);
        GameServices& g = *rig.g;
        ChainTrainingRequest req = requestFor(g, "sylvanox_01", std::string(64, 'e'));
        CHECK(req.checkpoints.size() >= 2);
        const std::string key = GhostStore::levelKey("sylvanox_01", req.levelHash);
        rig.app.pushScene(makeChainTraining(g, req));
        rig.app.runFrames(5);
        CHECK(rig.app.sceneCount() == 1);
        // The level's route is its Sum of Best's.
        CHECK(g.bests.route(key) && g.bests.route(key)->size() == req.checkpoints.size());
        CHECK(g.ui.focused("chains/c0_1"));  // the first segment
        rig.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
        CHECK(g.ui.focused("chains/c0_2"));  // départ → its second point: an enchaînement
        rig.press(SDL_SCANCODE_DOWN, SDLK_DOWN);
        CHECK(g.ui.focused("chains/c1_2"));  // the second segment
        // The other tab, then back.
        rig.press(SDL_SCANCODE_E, SDLK_E, 5);
        rig.press(SDL_SCANCODE_Q, SDLK_Q, 5);
        rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
        CHECK(rig.app.sceneCount() == 0 || rig.app.sceneCount() == 1);  // gone (the root screen may come back)
    }
}

TEST_CASE("training screens: F5 places a StartPos and F8 the measure points through the inputs; the pause lists them") {
    if (!test::tasFixturePlays()) return;
    Rig rig(1280, 720, Language::French);
    GameServices& g = *rig.g;
    auto level = g.content.loadLevel("sylvanox_01");
    CHECK(level.has_value());
    std::string firstCp;
    float firstX = 1e9f;
    Vec2 start;
    for (const LevelObject& obj : level->objects) {
        if (obj.type == "checkpoint" && obj.rect.x < firstX) {
            firstX = obj.rect.x;
            firstCp = obj.id;
        }
        if (obj.type == "player_start") start = obj.rect.bottomCenter();
    }
    PlayOptions o;
    o.training = true;
    o.spawn = start;          // in play at once (no intro)
    o.trainingEnd = firstCp;  // from the level's start to its first checkpoint
    std::unique_ptr<Scene> scene = makeGameScene(g, "sylvanox_01", o);
    GameScene* game = static_cast<GameScene*>(scene.get());
    rig.app.pushScene(std::move(scene));
    rig.app.runFrames(90);  // the intro skipped or played, Nova in play
    const std::string key = game->levelKey();
    CHECK(!key.empty());
    for (int i = 0; i < 120 && game->world() && game->world()->state() != WorldState::Playing; ++i) rig.app.runFrames(1);
    g.startPositions.clear(key);
    // 2.95: no SOB path yet: F5 is refused (said), nothing placed.
    CHECK(waitFor(rig, [&] { return game->trainingSession().sobPath() != nullptr; }));
    rig.press(SDL_SCANCODE_F5, SDLK_F5, 6);
    CHECK(g.startPositions.list(key).empty());
    // The machine's run as a full run of mine: the path along the whole level.
    CHECK(addTasRun(g, key));
    CHECK(waitFor(rig, [&] { return game->trainingSession().sobPath() && !game->trainingSession().sobPath()->empty(); }));
    rig.press(SDL_SCANCODE_F5, SDLK_F5, 6);
    CHECK(g.startPositions.list(key).size() == 1);
    if (g.startPositions.list(key).empty()) return;
    const StartPosEntry sp = g.startPositions.list(key).front();
    CHECK(sp.onPath && sp.from.empty() && !sp.to.empty());  // on the first segment's best
    CHECK(game->trainingSession().sobPath()->nearest(sp.state.feet, 0.5f).has_value());  // on a point of the path
    CHECK(g.startPositions.activeId(key) == sp.id);
    CHECK(game->trainingSession().startPosUsable(sp));
    // Again at the same place: refused (one StartPos per place).
    rig.press(SDL_SCANCODE_F5, SDLK_F5, 6);
    CHECK(g.startPositions.list(key).size() == 1);
    // F6 / F7: the previous / next one (the only one, active).
    rig.press(SDL_SCANCODE_F7, SDLK_F7, 6);
    rig.press(SDL_SCANCODE_F6, SDLK_F6, 6);
    CHECK(g.startPositions.activeId(key) == sp.id);
    rig.press(SDL_SCANCODE_F8, SDLK_F8, 6);
    rig.press(SDL_SCANCODE_F8, SDLK_F8, 6);
    const auto pairs = g.measures.list(key);
    CHECK(pairs.size() == 1 && pairs.front().complete());
    // Pause › « Startpos et mesures », then back to the pause and the run.
    rig.app.pushScene(std::make_unique<PauseScene>(g, *game));
    rig.app.runFrames(10);
    rig.app.pushScene(makeTrainingMarks(g, *game));
    rig.app.runFrames(10);
    CHECK(g.ui.focused("marks/resume"));
    CHECK(rig.app.sceneCount() == 3);
    rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
    CHECK(rig.app.sceneCount() == 2);
    // 2.95: an attempt from a StartPos further on the path (Canopée brisée's segment): the replay that
    // holds that segment's best played up to it (« Préparation… », a little per frame), then Nova is
    // there, where that run was, the player's.
    rig.app.popScene();
    rig.app.runFrames(2);
    const SobPath* path = game->trainingSession().sobPath();
    CHECK(path && path->segments.size() >= 2);
    if (!path || path->segments.size() < 2) return;
    const SobPathSegment& seg = path->segments[1];
    const Vec2 at = seg.points[seg.points.size() / 2];
    const int far = g.startPositions.addOnPath(key, at, seg.range.first, seg.range.second, -1.0f, "2026-11-27 10:00", false, kSobPathSame);
    CHECK(far > 0);
    game->restartFrom(far);
    int frames = 0;
    CHECK(waitFor(rig, [&] {
        ++frames;
        auto* next = dynamic_cast<GameScene*>(rig.app.topScene());
        return next && next->world() && (next->world()->player().feet() - at).length() < 0.5f;
    }));
    CHECK(frames > 3);  // never the whole replay in one frame
    CHECK(g.startPositions.find(key, far)->attempts == 1);
}

TEST_CASE("training screens: both strips draw the level itself, what is drawn over them inside, 1280 x 720 and 1920 x 1080, French and English") {
    const std::pair<int, int> sizes[] = {{1280, 720}, {1920, 1080}};
    for (const auto& [w, h] : sizes)
        for (Language lang : {Language::French, Language::English}) {
            Rig rig(w, h, lang);
            GameServices& g = *rig.g;
            ChainTrainingRequest req = requestFor(g, "sylvanox_01", std::string(64, 'b'));
            CHECK(req.checkpoints.size() >= 2);
            const std::string key = GhostStore::levelKey("sylvanox_01", req.levelHash);
            // A StartPos and a pair of gates in this level version.
            g.startPositions.clear(key);
            g.measures.clear(key);
            StartPosState s;
            s.health = 3;
            s.feet = req.checkpoints.front().feet + Vec2{96.0f, 0.0f};
            CHECK(g.startPositions.add(key, s, -1.0f, "2026-11-27 10:00") > 0);
            const int pair = g.measures.place(key, req.checkpoints.front().feet + Vec2{240.0f, 0.0f}, "2026-11-27 10:00");
            CHECK(pair > 0);
            CHECK(g.measures.place(key, req.checkpoints.front().feet + Vec2{720.0f, 0.0f}, "2026-11-27 10:00") == pair);
            if (lang == Language::English) i18n::startAudit();
            rig.app.pushScene(makeChainTraining(g, req));
            rig.app.runFrames(1);
            // Until the level's picture is made: the schematic bar and what goes over it, never an
            // empty box.
            const TrainingStrip::Report first = TrainingStrip::last("segments");
            CHECK(!first.picture);
            CHECK(first.strip.w > 0.0f && first.strip.h > 0.0f && !first.overlays.empty());
            // Then the level itself, its segments, names and range over it, inside the strip.
            CHECK(waitFor(rig, [] { return TrainingStrip::last("segments").picture; }));
            rig.app.runFrames(1);
            const TrainingStrip::Report seg = TrainingStrip::last("segments");
            CHECK(seg.picture && seg.levelId == "sylvanox_01");
            CHECK(seg.strip.w > static_cast<float>(w) * 0.8f);
            CHECK(seg.area.x >= 0.0f && seg.area.right() <= static_cast<float>(w) && seg.area.bottom() <= static_cast<float>(h));
            CHECK(seg.overlays.size() >= req.checkpoints.size() + 3);  // the range, the separators, the names
            for (const Rect& o : seg.overlays) CHECK(inside(o, seg.area));
            // « Startpos et mesures »: the level again, the pennant and the gates at their places.
            rig.press(SDL_SCANCODE_E, SDLK_E, 3);
            CHECK(waitFor(rig, [] { return TrainingStrip::last("marks").picture; }));
            rig.app.runFrames(2);
            const TrainingStrip::Report marks = TrainingStrip::last("marks");
            CHECK(marks.picture && marks.levelId == "sylvanox_01");
            CHECK(marks.overlays.size() >= req.checkpoints.size() + 6);  // ticks, a pennant, two gates, their names
            for (const Rect& o : marks.overlays) CHECK(inside(o, marks.area));
            CHECK(marks.area.right() <= static_cast<float>(w));
            if (lang == Language::English) checkAudit();
            rig.app.popScene();
            rig.app.runFrames(1);
            g.startPositions.clear(key);
            g.measures.clear(key);
            g.startPositions.save();
            g.measures.save();
        }
}

TEST_CASE("training screens: StartPos and measure points added, moved by the pixel and deleted from « Startpos et mesures », kept on disk") {
    if (!test::tasFixturePlays()) return;
    Rig rig(1280, 720, Language::English);
    GameServices& g = *rig.g;
    ChainTrainingRequest req = requestFor(g, "sylvanox_01", std::string(64, 'c'));
    req.tab = 1;
    const std::string key = GhostStore::levelKey("sylvanox_01", req.levelHash);
    g.startPositions.clear(key);
    g.measures.clear(key);
    auto level = g.content.loadLevel("sylvanox_01");
    CHECK(level.has_value());
    i18n::startAudit();
    rig.app.pushScene(makeChainTraining(g, req));
    rig.app.runFrames(1);  // its own strip drawn (the report of the last one replaced)
    CHECK(waitFor(rig, [] { return TrainingStrip::last("marks").picture; }));
    rig.app.runFrames(2);
    // « Ajouter une startpos » before any best: refused (no SOB path), said, nothing kept.
    g.ui.setFocus("chains/spadd");
    rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN);
    CHECK(g.ui.focused("chains/strip"));
    rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN);
    CHECK(g.startPositions.list(key).empty());
    rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
    // The machine's run as a full run of mine: the SOB path along the level.
    CHECK(addTasRun(g, key));
    rig.app.runFrames(2);
    // Then its place on the strip: the cursor with the arrows, Entrée: on the path.
    g.ui.setFocus("chains/spadd");
    rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN);
    CHECK(g.ui.focused("chains/strip"));
    for (int i = 0; i < 4; ++i) rig.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
    CHECK(g.ui.focused("chains/strip"));  // the arrows move its cursor, not the focus
    // The path is read off the main thread: placed once it is there (until then refused, said so).
    for (int tries = 0; tries < 600 && g.startPositions.list(key).empty(); ++tries) {
        rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN, 1);
        if (!g.startPositions.list(key).empty()) break;
        if (!g.ui.focused("chains/strip")) {
            rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE, 1);
            g.ui.setFocus("chains/spadd");
            rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN, 1);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    rig.app.runFrames(2);  // the preview takes the focus at the next frame
    auto list = g.startPositions.list(key);
    CHECK(list.size() == 1);
    if (list.empty()) return;
    const StartPosEntry placed = list.front();
    // Near where the cursor was (half the strip and 4 steps), on the path, from the menu.
    CHECK(placed.menu && placed.onPath);
    CHECK(std::abs((placed.state.feet.x - level->bounds.x) / level->bounds.w - 0.52f) < 0.05f);
    const SobPath path = buildSobPath(sobPathRequest(g.bests, key));
    CHECK(path.nearest(placed.state.feet, 0.5f).has_value());
    // The preview has the focus: an arrow moves it along the path (the next point), with Maj by eight.
    CHECK(g.ui.focused("chains/preview"));
    auto feet = [&] { return g.startPositions.find(key, placed.id)->state.feet; };
    auto index = [&](Vec2 f) {
        const auto pt = path.nearest(f, 0.5f);
        return pt ? std::pair<int, int>{pt->segment, pt->index} : std::pair<int, int>{-1, -1};
    };
    const auto i0 = index(feet());
    rig.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
    const auto i1 = index(feet());
    CHECK(i1 == (path.step({i0.first, i0.second, {}}, 1) ? std::pair<int, int>{path.step({i0.first, i0.second, {}}, 1)->segment,
                                                                                 path.step({i0.first, i0.second, {}}, 1)->index}
                                                         : i0));
    rig.press(SDL_SCANCODE_UP, SDLK_UP);
    CHECK(index(feet()) == i0);  // up: the point before
    SDL_SetModState(SDL_KMOD_LSHIFT);
    rig.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
    SDL_SetModState(SDL_KMOD_NONE);
    const auto i8 = index(feet());
    CHECK((i8.first > i0.first || (i8.first == i0.first && i8.second == i0.second + 8)));
    CHECK(g.ui.focused("chains/preview"));  // the arrows never took the focus away
    const Vec2 kept = feet();
    // « Ajouter A → B »: A, then B on the strip; the preview then moves B by the pixel.
    g.ui.setFocus("chains/madd");
    rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN);
    CHECK(g.ui.focused("chains/strip"));
    for (int i = 0; i < 6; ++i) rig.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
    rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN);
    auto pairs = g.measures.list(key);
    CHECK(pairs.size() == 1 && !pairs.front().complete());
    CHECK(g.ui.focused("chains/strip"));  // B next
    for (int i = 0; i < 6; ++i) rig.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
    rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN);
    pairs = g.measures.list(key);
    CHECK(pairs.size() == 1 && pairs.front().complete());
    if (pairs.empty() || !pairs.front().complete()) return;
    CHECK(pairs.front().b->at.x > pairs.front().a.at.x);
    CHECK(g.ui.focused("chains/preview"));
    const int pairId = pairs.front().id;
    const float bx = pairs.front().b->at.x;
    rig.press(SDL_SCANCODE_RIGHT, SDLK_RIGHT);
    CHECK(g.measures.find(key, pairId)->b->at.x == bx + 1.0f);
    // Échap leaves the preview first (the screen stays), then the screen: what was moved is saved.
    rig.press(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE);
    CHECK(rig.app.sceneCount() == 1);
    CHECK(!g.ui.focused("chains/preview"));
    checkAudit();
    rig.app.popScene();
    rig.app.runFrames(2);
    {
        StartPosStore disk(Paths::savesDir() / "startpos.json");
        disk.load();
        const StartPosEntry* e = disk.find(key, placed.id);
        CHECK(e && e->menu && e->onPath && e->state.feet.x == kept.x && e->state.feet.y == kept.y);
        MeasureStore m(Paths::savesDir() / "measures.json");
        m.load();
        const MeasurePair* p = m.find(key, pairId);
        CHECK(p && p->complete() && p->b->at.x == bx + 1.0f);
    }
    // Deleted, each after a confirmation.
    rig.app.pushScene(makeChainTraining(g, req));
    rig.app.runFrames(3);
    g.ui.setFocus("chains/spdel");
    rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN);
    CHECK(g.startPositions.list(key).size() == 1);  // asked first
    rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN);
    CHECK(g.startPositions.list(key).empty());
    g.ui.setFocus("chains/mdel");
    rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN);
    CHECK(g.measures.list(key).size() == 1);
    rig.press(SDL_SCANCODE_RETURN, SDLK_RETURN);
    CHECK(g.measures.list(key).empty());
    {
        StartPosStore disk(Paths::savesDir() / "startpos.json");
        disk.load();
        CHECK(disk.list(key).empty());
        MeasureStore m(Paths::savesDir() / "measures.json");
        m.load();
        CHECK(m.list(key).empty());
    }
    rig.app.popScene();
    rig.app.runFrames(1);
}

namespace {

/// 2.117: the key of a level version as a training of it keeps it (GameScene::levelKey): its official
/// fingerprint, else its gameplay's.
std::string trainingHash(GameServices& g, const std::string& levelId) {
    auto level = g.content.loadLevel(levelId);
    if (!level) return {};
    const LevelFingerprint* fp = g.online.fingerprints().get(g.content, levelId);
    return fp ? fp->hash : fingerprintGameplay(g.content, *level);
}
std::string trainingKey(GameServices& g, const std::string& levelId) { return GhostStore::levelKey(levelId, trainingHash(g, levelId)); }

Vec2 checkpointFeet(const LevelData& level, const std::string& id) {
    for (const LevelObject& o : level.objects)
        if (o.id == id) return o.rect.bottomCenter();
    return {};
}

/// 2.117: « Répéter un segment » on segment `to` of `levelId` from checkpoint `from` (its segment before
/// starting at `before`, "" the level's start), as GhostSetupScene launches it.
GameScene* launchTraining(Rig& rig, const std::string& levelId, const std::string& before, const std::string& from, const std::string& to) {
    auto level = rig.g->content.loadLevel(levelId);
    PlayOptions o;
    o.training = true;
    o.trainingCheckpoint = from;
    o.trainingEnd = to;
    if (!from.empty()) {
        o.trainingLaunchFrom = before;
        if (level) o.spawn = checkpointFeet(*level, from);
    }
    std::unique_ptr<Scene> scene = makeGameScene(*rig.g, levelId, o);
    GameScene* game = static_cast<GameScene*>(scene.get());
    rig.app.pushScene(std::move(scene));
    return game;
}

void keyDown(SDL_Scancode sc, SDL_Keycode k, bool down) {
    SDL_Event e{};
    e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    e.key.scancode = sc;
    e.key.key = k;
    e.key.down = down;
    SDL_PushEvent(&e);
}

/// The machine's run (tests/TasFixtures.h) played alone, as its viewer does: the step it lights `cp`
/// at, its state and its chronometer then.
struct TasAt {
    uint32_t tick = 0;
    uint64_t digest = 0;
    float chrono = -1.0f;
};
TasAt tasAt(GameServices& g, const std::string& cp) {
    TasAt out;
    auto bytes = FileUtil::readBinary(test::tasFixtureReplay());
    auto level = g.content.loadLevel("sylvanox_01");
    if (!bytes || !level) return out;
    auto rd = ReplayData::decode(*bytes);
    if (!rd) return out;
    GameWorld w(WorldServices{g.app.resources(), g.app.audio(), g.content, nullptr, 0.0f, 0.7f}, WorldMode::Play);
    w.setKeysPerSlot(true);
    w.load(*level);
    w.seedGameplay(levelSeed("sylvanox_01"));
    w.silent = true;
    ReplaySimulator sim(*rd, w);
    while (sim.step())
        if (w.checkpointId() == cp) {
            out.tick = sim.tick();
            out.digest = simulationStateHash(w);
            out.chrono = w.timer().splits().back();
            break;
        }
    return out;
}

}  // namespace

TEST_CASE("training screens: segment N ≥ 2 starts with a launched start: that run's last second (the player's keys ignored), handed off in its state at the checkpoint; R starts it again") {
    if (!test::tasFixturePlays()) return;
    Rig rig(1280, 720, Language::French);
    GameServices& g = *rig.g;
    const std::string key = trainingKey(g, "sylvanox_01");
    CHECK(addTasRun(g, key));  // the machine's run as my full run: every segment's best with its replay
    g.startPositions.setActive(key, 0);  // no StartPos in use (« Recommencer » would start from it: unchanged)
    const TasAt ref = tasAt(g, "o140");
    CHECK(ref.tick > 0 && ref.chrono > 1.0f);
    // « Répéter un segment » on Canopée brisée → Jardins gardés (segment 3).
    GameScene* game = launchTraining(rig, "sylvanox_01", "o63", "o140", "o206");
    rig.app.runFrames(1);
    CHECK(game->levelKey() == key);
    CHECK(game->preparing());  // « Préparation du départ lancé… »: the best of Seuil → Canopée up to 1 s before
    CHECK(waitFor(rig, [&] { return !game->preparing(); }));
    const LaunchedStart* ls = game->launchedStart();
    CHECK(ls && ls->launching());
    if (!ls) return;
    const TrainingSession& s = game->trainingSession();
    CHECK(s.launched() && s.inLaunch() && s.firstCounts() && !s.chain());  // 2.146.2: it counts
    CHECK(s.entryTime() < 0.0f);  // the time has not started
    CHECK(game->world()->timer().elapsed() >= ref.chrono - kLaunchSeconds - 0.05f && game->world()->timer().elapsed() < ref.chrono);
    CHECK(game->world()->checkpointId() == "o63");
    // The player holds left and jumps through the launched second: ignored.
    keyDown(SDL_SCANCODE_LEFT, SDLK_LEFT, true);
    keyDown(SDL_SCANCODE_SPACE, SDLK_SPACE, true);
    CHECK(waitFor(rig, [&] { return ls->handedOff(); }));
    keyDown(SDL_SCANCODE_LEFT, SDLK_LEFT, false);
    keyDown(SDL_SCANCODE_SPACE, SDLK_SPACE, false);
    CHECK(ls->reached());
    CHECK(ls->tick() == ref.tick);              // at the step that run lit Canopée brisée
    CHECK(ls->handoffDigest() == ref.digest);  // in that run's own state there
    CHECK(std::abs(s.entryTime() - ref.chrono) < 1e-4f);  // the time starts there
    CHECK(!s.inLaunch());
    rig.app.runFrames(2);
    // R: the launched second again (never the segment before replayed by the player).
    const int attempt = s.setup().attempt;
    rig.press(SDL_SCANCODE_R, SDLK_R);
    GameScene* next = nullptr;
    CHECK(waitFor(rig, [&] {
        next = dynamic_cast<GameScene*>(rig.app.topScene());
        return next && next->trainingSession().setup().attempt == attempt + 1 && !next->preparing() && next->launchedStart();
    }));
    CHECK(next->launchedStart()->launching());
    CHECK(next->world()->timer().elapsed() < ref.chrono);
    CHECK(waitFor(rig, [&] { return next->launchedStart()->handedOff(); }));
    CHECK(next->launchedStart()->handoffDigest() == ref.digest);
    rig.app.popScene();
    rig.app.runFrames(1);
}

namespace {

/// 2.118: an attempt's replay (GameScene::currentReplay) played alone, from that run's start as the
/// attempt's start was prepared (SobPreroll: the replay's simulator, then its setup — none from the
/// level's start): every digest it carries the same, and its state where it lit `cp` (0: not lit).
struct AloneCheck {
    bool exact = false;
    size_t checks = 0;
    uint64_t digestAt = 0;
};
AloneCheck playAlone(GameServices& g, const std::vector<uint8_t>& bytes, const std::string& cp) {
    AloneCheck out;
    auto rd = ReplayData::decode(bytes);
    auto level = g.content.loadLevel("sylvanox_01");
    if (!rd || !level) return out;
    GameWorld w(WorldServices{g.app.resources(), g.app.audio(), g.content, nullptr, 0.0f, 0.7f}, WorldMode::Play);
    w.setKeysPerSlot(true);
    w.load(*level);
    w.seedGameplay(levelSeed("sylvanox_01"));
    w.silent = true;
    ReplaySimulator sim(*rd, w);
    applySectionTraining(w, SectionTrainingStart{});
    while (sim.step())
        if (!out.digestAt && w.checkpointId() == cp) out.digestAt = simulationStateHash(w);
    out.exact = sim.finished() && !sim.desynced();
    out.checks = sim.checksPassed();
    return out;
}

}  // namespace

TEST_CASE("training screens: the next attempt's start is prepared during this one: R finds Nova there at once (a launched start, a StartPos), in that run's state, its replay exact") {
    if (!test::tasFixturePlays()) return;
    Rig rig(1280, 720, Language::French);
    GameServices& g = *rig.g;
    const std::string key = trainingKey(g, "sylvanox_01");
    CHECK(addTasRun(g, key));
    g.startPositions.clear(key);  // no StartPos in use: « Recommencer » is the launched start again
    // The last segment (Nid des lucioles → the exit): the longest preparation of the level.
    const TasAt ref = tasAt(g, "o359");
    CHECK(ref.tick > 0);
    GameScene* game = launchTraining(rig, "sylvanox_01", "o311", "o359", "");
    rig.app.runFrames(1);
    CHECK(game->preparing() && !game->startWasPrepared());  // the first one: « Préparation du départ lancé… »
    CHECK(waitFor(rig, [&] { return !game->preparing(); }));
    CHECK(waitFor(rig, [&] { return game->launchedStart() && game->launchedStart()->handedOff(); }));
    CHECK(game->launchedStart()->handoffDigest() == ref.digest);
    // The next one, prepared meanwhile (a little of each frame, nothing of it heard or shown).
    CHECK(waitFor(rig, [&] { return game->nextStartReady(); }));
    CHECK(game->world()->checkpointId() == "o359");  // the attempt shown goes on, untouched
    const int attempt = game->trainingSession().setup().attempt;
    rig.press(SDL_SCANCODE_R, SDLK_R);
    GameScene* next = nullptr;
    CHECK(waitFor(rig, [&] {
        next = dynamic_cast<GameScene*>(rig.app.topScene());
        return next && next != game && next->trainingSession().setup().attempt == attempt + 1;
    }));
    if (!next) return;
    // Nova there at once: no « Préparation… », the launched second already on.
    CHECK(next->startWasPrepared());
    CHECK(!next->preparing());
    CHECK(next->launchedStart() && next->launchedStart()->launching());
    CHECK(next->world()->timer().elapsed() >= ref.chrono - kLaunchSeconds - 0.05f && next->world()->timer().elapsed() < ref.chrono);
    CHECK(!next->world()->offstage() && !next->world()->quiet());
    CHECK(waitFor(rig, [&] { return next->launchedStart()->handedOff(); }));
    CHECK(next->launchedStart()->tick() == ref.tick);
    CHECK(next->launchedStart()->handoffDigest() == ref.digest);  // that run's own state there, as prepared again
    {
        const AloneCheck c = playAlone(g, next->currentReplay(), "o359");
        CHECK(c.exact && c.checks > 0);  // its replay plays back exactly, from that run's start
        CHECK(c.digestAt == ref.digest);
    }
    // R at once: the next one only begun — its preparation goes on from where it is.
    const int attempt2 = next->trainingSession().setup().attempt;
    rig.press(SDL_SCANCODE_R, SDLK_R);
    GameScene* third = nullptr;
    CHECK(waitFor(rig, [&] {
        third = dynamic_cast<GameScene*>(rig.app.topScene());
        return third && third != next && third->trainingSession().setup().attempt == attempt2 + 1;
    }));
    if (!third) return;
    CHECK(waitFor(rig, [&] { return third->launchedStart() && third->launchedStart()->handedOff(); }));
    CHECK(third->launchedStart()->handoffDigest() == ref.digest);
    {
        const AloneCheck c = playAlone(g, third->currentReplay(), "o359");
        CHECK(c.exact && c.checks > 0);
        CHECK(c.digestAt == ref.digest);
    }
    // A StartPos in use: R starts from it — prepared there once, then during each attempt from it.
    const SobPath* path = nullptr;
    CHECK(waitFor(rig, [&] { return (path = third->trainingSession().sobPath()) != nullptr && path->segments.size() >= 3; }));
    if (!path || path->segments.size() < 3) return;
    const SobPathSegment& seg = path->segments[2];
    const Vec2 at = seg.points[seg.points.size() / 2];
    const int sp = g.startPositions.addOnPath(key, at, seg.range.first, seg.range.second, -1.0f, "2026-12-04 12:00", false, kSobPathSame);
    CHECK(sp > 0);
    third->restartFrom(sp);
    GameScene* fromSp = nullptr;
    CHECK(waitFor(rig, [&] {
        fromSp = dynamic_cast<GameScene*>(rig.app.topScene());
        return fromSp && fromSp != third && fromSp->world() && !fromSp->preparing() && (fromSp->world()->player().feet() - at).length() < 0.5f;
    }));
    if (!fromSp) return;
    CHECK(!fromSp->startWasPrepared());  // another start than the launched one prepared: prepared here
    const float spChrono = fromSp->world()->timer().elapsed();  // that run's moment there
    CHECK(waitFor(rig, [&] { return fromSp->nextStartReady(); }));
    const int attempt3 = fromSp->trainingSession().setup().attempt;
    rig.press(SDL_SCANCODE_R, SDLK_R);
    GameScene* again = nullptr;
    CHECK(waitFor(rig, [&] {
        again = dynamic_cast<GameScene*>(rig.app.topScene());
        return again && again != fromSp && again->trainingSession().setup().attempt == attempt3 + 1;
    }));
    if (!again) return;
    CHECK(again->startWasPrepared() && !again->preparing());
    // There at once, at that run's moment there (the first frame of the attempt already played).
    CHECK(again->world()->timer().elapsed() >= spChrono - 1e-4f && again->world()->timer().elapsed() < spChrono + 0.1f);
    CHECK(g.startPositions.find(key, sp)->attempts == 2);
    rig.app.runFrames(30);
    {
        const AloneCheck c = playAlone(g, again->currentReplay(), "");
        CHECK(c.exact && c.checks > 0);
    }
    rig.app.popScene();
    rig.app.runFrames(1);
}

TEST_CASE("training screens: a launched start's fallbacks: segment 1 from the level's start, a standing start without a best or its replay") {
    Rig rig(1280, 720, Language::French);
    GameServices& g = *rig.g;
    // Segment 1: the level's start, as a run (no launched start, its time counts).
    {
        GameScene* game = launchTraining(rig, "sylvanox_02", "", "", "o61");
        rig.app.runFrames(3);
        CHECK(!game->preparing() && !game->launchedStart());
        CHECK(game->standingReason() == LaunchMissing::None);
        CHECK(game->trainingSession().firstCounts() && !game->trainingSession().standing());
        rig.app.popScene();
        rig.app.runFrames(1);
    }
    auto level = g.content.loadLevel("sylvanox_02");
    CHECK(level.has_value());
    if (!level) return;
    const std::string key = trainingKey(g, "sylvanox_02");
    // Cimes tourmentées → Chambre noyée: Tronc creux → Cimes tourmentées never done: a standing start
    // at Cimes tourmentées, said.
    CHECK(g.bests.record(key, "o330", "o410") == nullptr);
    {
        GameScene* game = launchTraining(rig, "sylvanox_02", "o330", "o410", "o467");
        rig.app.runFrames(3);
        CHECK(!game->preparing() && !game->launchedStart());
        CHECK(game->standingReason() == LaunchMissing::NoBest);
        const TrainingSession& s = game->trainingSession();
        CHECK(s.standing() && !s.launched() && s.firstCounts());  // 2.146.2: it counts
        CHECK(s.entryTime() == 0.0f);
        CHECK(game->world()->checkpointId() == "o410");  // its checkpoint, its respawn
        CHECK((game->world()->player().feet() - checkpointFeet(*level, "o410")).length() < 48.0f);
        rig.app.popScene();
        rig.app.runFrames(1);
    }
    // A best without its replay: a standing start too (never a state made up).
    BestAttempt bare;
    bare.passage.from = BestPassage::From::Checkpoint;
    bare.passage.startCheckpoint = "o201";
    bare.passage.checkpoints = {{"o330", 10.0f}, {"o410", 15.0f}};
    bare.source = BestSource::Chain;
    bare.date = "2026-12-04 10:00";
    g.bests.setRoute(key, {"o61", "o109", "o166", "o201", "o330", "o410", "o467", "o512"});
    g.bests.add(key, bare);
    CHECK(g.bests.record(key, "o330", "o410") && !g.bests.record(key, "o330", "o410")->replay.has());
    {
        GameScene* game = launchTraining(rig, "sylvanox_02", "o330", "o410", "o467");
        rig.app.runFrames(3);
        CHECK(!game->launchedStart());
        CHECK(game->standingReason() == LaunchMissing::NoReplay);
        CHECK(game->world()->checkpointId() == "o410");
        rig.app.popScene();
        rig.app.runFrames(1);
    }
}

TEST_CASE("training session (2.146.2): a launched or standing start's segment counts, as an enchaînement's; never with a power ahead of the route") {
    Rig rig(1280, 720, Language::French);
    GameServices& g = *rig.g;
    auto level = g.content.loadLevel("sylvanox_01");
    CHECK(level.has_value());
    if (!level) return;
    // Les Ruines Suspendues: Seuil des Anciens (o63), Canopée brisée (o140), Jardins gardés (o206),
    // Ponts suspendus (o252)… A level version of its own (nothing else counted there).
    std::string key = GhostStore::levelKey("sylvanox_01", std::string(64, 'l'));
    auto attempt = [&](const std::string& from, const std::string& to, bool launched, const std::function<void(TrainingSession&)>& play,
                       std::vector<std::string> powers = {}) {
        GameWorld w(WorldServices{g.app.resources(), g.app.audio(), g.content, nullptr, 0.0f, 0.7f}, WorldMode::Play);
        w.setKeysPerSlot(true);
        w.load(*level);
        w.seedGameplay(levelSeed("sylvanox_01"));
        w.silent = true;
        TrainingSession s;
        TrainingSession::Setup ss;
        ss.levelKey = key;
        ss.counts = true;
        ss.training = true;
        ss.from = from;
        ss.to = to;
        ss.launched = launched;
        ss.start.checkpointId = from;
        ss.start.powers = std::move(powers);
        ss.start.powersChosen = !ss.start.powers.empty();
        s.begin(g, *level, ss);
        CHECK(waitFor(rig, [&] {
            s.afterStep(w);
            return s.route().size() == 6;
        }));
        play(s);
        return s.commit(-1.0f, nullptr);
    };
    // One segment from a launched start (Canopée brisée → Jardins gardés): a checkpoint of that run's
    // in its last second (none here but Seuil, lit long before), the hand-off at Canopée (41 s), the
    // end at Jardins (55 s): 14 s from the hand-off, counted.
    auto added = attempt("o140", "o206", true, [&](TrainingSession& s) {
        CHECK(s.inLaunch() && s.entryTime() < 0.0f);
        CHECK(s.firstCounts() && !s.powersAhead());
        s.onCheckpoint("o63", 40.5f);  // that run's, in the launched second: not the attempt's
        s.onCheckpoint("o140", 41.0f);
        CHECK(!s.inLaunch() && std::abs(s.entryTime() - 41.0f) < 1e-4f);
        s.onCheckpoint("o206", 55.0f);
        CHECK(std::abs(s.rangeTime(55.0f) - 14.0f) < 1e-4f);
    });
    CHECK(added.newBests.size() == 1);
    if (const auto* r = g.bests.record(key, "o140", "o206")) CHECK(std::abs(r->best - 14.0f) < 1e-4f && r->source == BestSource::Training);
    else CHECK(false);
    CHECK(g.bests.record(key, "o63", "o140") == nullptr);  // the launched second: never
    // A launched start whose checkpoint was never crossed (the time never started): nothing.
    added = attempt("o140", "o206", true, [&](TrainingSession& s) { s.onCheckpoint("o206", 30.0f); });
    CHECK(added.newBests.empty());
    // An enchaînement Canopée → Ponts suspendus from a launched start: every segment and range counts.
    added = attempt("o140", "o252", true, [&](TrainingSession& s) {
        s.onCheckpoint("o140", 41.0f);
        s.onCheckpoint("o206", 54.5f);
        s.onCheckpoint("o252", 69.5f);
    });
    if (const auto* r = g.bests.record(key, "o140", "o206")) CHECK(std::abs(r->best - 13.5f) < 1e-4f && r->source == BestSource::Chain);
    if (const auto* r = g.bests.record(key, "o140", "o252")) CHECK(std::abs(r->best - 28.5f) < 1e-4f);
    else CHECK(false);
    if (const auto* r = g.bests.record(key, "o206", "o252")) CHECK(std::abs(r->best - 15.0f) < 1e-4f && r->source == BestSource::Chain);
    else CHECK(false);
    CHECK(added.newBests.size() == 3);
    // The same from a standing start (no launched start): the same rule, from 0.
    added = attempt("o140", "o311", false, [&](TrainingSession& s) {
        CHECK(s.standing() && s.entryTime() == 0.0f && s.firstCounts());
        s.onCheckpoint("o206", 13.0f);
        s.onCheckpoint("o252", 27.0f);
        s.onCheckpoint("o311", 40.0f);
    });
    if (const auto* r = g.bests.record(key, "o140", "o206")) CHECK(std::abs(r->best - 13.0f) < 1e-4f);
    if (const auto* r = g.bests.record(key, "o206", "o252")) CHECK(std::abs(r->best - 14.0f) < 1e-4f);
    CHECK(g.bests.record(key, "o252", "o311") != nullptr);
    CHECK(g.bests.record(key, "o206", "o311") != nullptr);
    CHECK(g.bests.record(key, "o140", "o311") != nullptr);
    // From the level's start (segment 1, enchaînement 1..2): everything counts, as a run.
    added = attempt("", "o140", false, [&](TrainingSession& s) {
        CHECK(s.firstCounts());
        s.onCheckpoint("o63", 12.0f);
        s.onCheckpoint("o140", 30.0f);
    });
    CHECK(g.bests.record(key, "", "o63") != nullptr);
    CHECK(g.bests.record(key, "o63", "o140") != nullptr);
    CHECK(g.bests.record(key, "", "o140") != nullptr);
    // Powers chosen ahead of the route: Onde (its tablet after Canopée) and Bouclier (before
    // Jardins) from Canopée — nothing counts before Jardins, where a run holds both.
    key = GhostStore::levelKey("sylvanox_01", std::string(64, 'p'));
    added = attempt(
        "o140", "o252", false,
        [&](TrainingSession& s) {
            CHECK(s.powersAhead() && !s.firstCounts() && s.countsAny());
            s.onCheckpoint("o206", 9.0f);
            s.onCheckpoint("o252", 20.0f);
        },
        {"wave", "shield"});
    CHECK(g.bests.record(key, "o140", "o206") == nullptr);
    CHECK(g.bests.record(key, "o140", "o252") == nullptr);
    if (const auto* r = g.bests.record(key, "o206", "o252")) CHECK(std::abs(r->best - 11.0f) < 1e-4f);
    else CHECK(false);
    // The same powers from Jardins: a run holds them there, it counts.
    added = attempt("o206", "o252", false, [&](TrainingSession& s) {
        CHECK(!s.powersAhead() && s.firstCounts());
        s.onCheckpoint("o252", 10.5f);
    }, {"wave", "shield"});
    if (const auto* r = g.bests.record(key, "o206", "o252")) CHECK(std::abs(r->best - 10.5f) < 1e-4f);
    // A power this level never gives: nothing counts.
    added = attempt("o206", "o252", false, [&](TrainingSession& s) {
        CHECK(s.powersAhead() && !s.countsAny());
        s.onCheckpoint("o252", 5.0f);
    }, {"grapple"});
    CHECK(added.newBests.empty());
    if (const auto* r = g.bests.record(key, "o206", "o252")) CHECK(std::abs(r->best - 10.5f) < 1e-4f);
}

TEST_CASE("training screens: the launched start's banner, the tag, the references and the splits clear of each other and of the HUD, 1280 x 720 and 1920 x 1080, French and English") {
    if (!test::tasFixturePlays()) return;
    const std::pair<int, int> sizes[] = {{1280, 720}, {1920, 1080}};
    for (const auto& [w, h] : sizes)
        for (Language lang : {Language::French, Language::English}) {
            Rig rig(w, h, lang);
            GameServices& g = *rig.g;
            const std::string key = trainingKey(g, "sylvanox_01");
            CHECK(addTasRun(g, key));
            if (lang == Language::English) i18n::startAudit();
            const Rect screen{0.0f, 0.0f, static_cast<float>(w), static_cast<float>(h)};
            auto clear = [&](const GameScene::TrainingLayout& l) {
                CHECK(l.bannerShown);
                CHECK(inside(l.banner, screen) && inside(l.tag, screen));
                CHECK(!l.banner.intersects(l.tag));
                if (l.refs.w > 0.0f) CHECK(!l.banner.intersects(l.refs) && !l.refs.intersects(l.tag));
                if (l.ghosts.w > 0.0f) CHECK(!l.banner.intersects(l.ghosts));
                for (const Rect& p : l.panels) {
                    CHECK(inside(p, screen) && !l.banner.intersects(p) && !p.intersects(l.tag));
                    if (l.ghosts.w > 0.0f) CHECK(!p.intersects(l.ghosts));
                    for (const Rect& hb : l.hud) CHECK(!p.intersects(hb));  // the ghosts' box drawn among them
                }
                for (const Rect& hb : l.hud) CHECK(!l.banner.intersects(hb));
            };
            // One segment (its references), then an enchaînement (its splits): « DÉPART LANCÉ », then « À VOUS ».
            for (const std::string& to : {std::string("o206"), std::string("o252")}) {
                GameScene* game = launchTraining(rig, "sylvanox_01", "o63", "o140", to);
                CHECK(waitFor(rig, [&] { return !game->preparing() && game->launchedStart(); }));
                rig.app.runFrames(2);
                CHECK(game->launchedStart()->launching());
                clear(game->trainingLayout());
                CHECK(waitFor(rig, [&] { return game->launchedStart()->handedOff(); }));
                rig.app.runFrames(2);
                clear(game->trainingLayout());  // « À VOUS »
                rig.app.popScene();
                rig.app.runFrames(1);
            }
            // The screens before: « Répéter un segment » on Canopée brisée, « Segments et enchaînements » from it.
            GhostSetupRequest gr;
            gr.training = true;
            gr.trainingCheckpoint = "o140";
            rig.app.pushScene(makeGhostSetup(g, "sylvanox_01", std::move(gr)));
            rig.app.runFrames(30);
            rig.app.popScene();
            rig.app.runFrames(1);
            ChainTrainingRequest req = requestFor(g, "sylvanox_01", trainingHash(g, "sylvanox_01"));
            CHECK(GhostStore::levelKey("sylvanox_01", req.levelHash) == key);
            req.from = "o140";
            req.to = "o252";
            req.pickFirst = false;
            rig.app.pushScene(makeChainTraining(g, req));
            rig.app.runFrames(5);
            rig.app.popScene();
            rig.app.runFrames(1);
            if (lang == Language::English) checkAudit();
        }
}

TEST_CASE("training session: a fall inside a segment is part of it; a checkpoint lit only after a fall beyond it never starts a segment") {
    Rig rig(1280, 720, Language::French);
    GameServices& g = *rig.g;
    auto level = g.content.loadLevel("sylvanox_01");
    CHECK(level.has_value());
    if (!level) return;
    // Les Ruines Suspendues: Seuil des Anciens (o63), Canopée brisée (o140), Jardins gardés (o206),
    // Ponts suspendus (o252), Sanctuaire (o311), the boss's arena, Dernière ascension (o359).
    const std::string key = GhostStore::levelKey("sylvanox_01", std::string(64, 'r'));
    auto attempt = [&](const std::function<void(GameWorld&, TrainingSession&)>& play) {
        GameWorld w(WorldServices{g.app.resources(), g.app.audio(), g.content, nullptr, 0.0f, 0.7f}, WorldMode::Play);
        w.setKeysPerSlot(true);
        w.load(*level);
        w.seedGameplay(levelSeed("sylvanox_01"));
        w.silent = true;
        TrainingSession s;
        TrainingSession::Setup ss;
        ss.levelKey = key;
        ss.counts = true;  // a run from the level's start
        s.begin(g, *level, ss);
        // The route along the level (computed off the main thread), Nova at the start.
        CHECK(waitFor(rig, [&] {
            s.afterStep(w);
            return s.route().size() == 6;
        }));
        play(w, s);
        s.commit(-1.0f, nullptr);
        return s.takeSegments();
    };
    auto fallAt = [](GameWorld& w, TrainingSession& s, Vec2 feet) {
        w.player().teleportTo(feet);
        w.player().kill(w);
        s.afterStep(w);  // the place of the fall noted (then Nova comes back from the checkpoint before)
    };
    // A fall between Seuil des Anciens and Canopée brisée: that segment's time is all of it, from
    // its first entry (10 s) to Canopée brisée (41 s), the fall included.
    auto out = attempt([&](GameWorld& w, TrainingSession& s) {
        s.onCheckpoint("o63", 10.0f);
        fallAt(w, s, {2600.0f, 760.0f});
        s.onCheckpoint("o140", 41.0f);
    });
    CHECK(g.bests.record(key, "o63", "o140") != nullptr);
    if (const auto* r = g.bests.record(key, "o63", "o140")) CHECK_NEAR(r->best, 31.0f, 1e-4);
    CHECK(out.size() == 2);  // start → o63, o63 → o140 for the statistics
    // The bug of 2.94: Sanctuaire passed without lighting it (over its crystal), a fall in the
    // boss's arena, back from Ponts suspendus: Sanctuaire is lit only then (80 s). Before, the boss's
    // segment ran from that respawn (Sanctuaire → Dernière ascension in 22 s); now it is no boundary.
    out = attempt([&](GameWorld& w, TrainingSession& s) {
        s.onCheckpoint("o63", 10.0f);
        s.onCheckpoint("o140", 20.0f);
        s.onCheckpoint("o206", 35.0f);
        s.onCheckpoint("o252", 50.0f);
        fallAt(w, s, {9200.0f, 760.0f});  // in the arena, past Sanctuaire
        s.onCheckpoint("o311", 80.0f);    // lit on the way back
        s.onCheckpoint("o359", 102.0f);
    });
    CHECK(g.bests.record(key, "o206", "o252") != nullptr);
    if (const auto* r = g.bests.record(key, "o206", "o252")) CHECK_NEAR(r->best, 15.0f, 1e-4);
    CHECK(g.bests.record(key, "o311", "o359") == nullptr);  // never 22 s from a respawn
    CHECK(g.bests.record(key, "o252", "o311") == nullptr);
    CHECK(g.bests.record(key, "o252", "o359") == nullptr);
    for (const auto& [range, secs] : out) CHECK(!(range.first == "o311" && range.second == "o359"));
}
