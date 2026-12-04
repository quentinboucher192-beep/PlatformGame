// 2.117 — the launched start of a section training (game/ghost/LaunchedStart.h, docs/GHOST_RACING.md
// § « Départ lancé »): segment N ≥ 2 starts 1 s before its checkpoint in the real state of the replay
// that holds the best of segment N − 1, that second played by that run's own inputs (the player's
// ignored), the player taking Nova at the checkpoint — exactly that run's state there (its digest) —
// with that run's direction kept while they hold nothing. The plan's fallbacks (the level's start, no
// best, no replay). Nothing of the simulation changes: everything goes through InputFrame.

#include <cmath>
#include <system_error>

#include "engine/audio/AudioSystem.h"
#include "engine/core/FileUtil.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/BossTraining.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/ghost/GhostStore.h"
#include "game/ghost/LaunchedStart.h"
#include "game/ghost/PersonalBests.h"
#include "game/ghost/ReplayPlayback.h"
#include "game/ghost/SobPath.h"
#include "game/online/LevelFingerprint.h"
#include "game/online/Replay.h"
#include "game/player/Player.h"
#include "tests/TasFixtures.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {

struct Fixture {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    Fixture() {
        content.reload();
        res.init(nullptr, &audio);
    }
    WorldServices services() { return WorldServices{res, audio, content, nullptr, 0.0f, 1.0f}; }
};

Fixture& fx() {
    static Fixture f;
    return f;
}

struct TempDir {
    fs::path dir;
    TempDir() {
        dir = fs::temp_directory_path() / ("cosmic_launch_" + makeUuidV4().substr(0, 8));
        std::error_code ec;
        fs::create_directories(dir, ec);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(dir, ec);
    }
};

/// Flat level: checkpoints at 800 and 1500.
LevelData flatLevel() {
    LevelData l = LevelData::makeEmpty("test_launched_start", "Test launched start", "sylvanox");
    l.intro.steps.clear();
    for (float x : {800.0f, 1500.0f}) {
        LevelObject c;
        c.id = x < 1000.0f ? "cp1" : "cp2";
        c.type = "checkpoint";
        c.layer = "gameplay";
        c.rect = {x, 736, 32, 64};
        l.objects.push_back(c);
    }
    l.startPowers = {"dash"};
    return l;
}

std::unique_ptr<GameWorld> loadWorld(const LevelData& level) {
    // As a run sets it up (GameScene): its keys, the level, its seed.
    auto w = std::make_unique<GameWorld>(fx().services(), WorldMode::Play);
    w->setKeysPerSlot(true);
    w->load(level);
    w->seedGameplay(levelSeed(level.id));
    w->silent = true;
    return w;
}

constexpr uint32_t bit(Action a) { return 1u << static_cast<int>(a); }

InputFrame held(uint32_t bits, int8_t moveX = 0) {
    InputFrame f;
    f.held = bits;
    f.moveX = moveX;
    return f;
}

/// Running right with a jump now and then, then `rest` steps holding nothing.
std::vector<InputFrame> runRight(int ticks, int rest = 0) {
    std::vector<InputFrame> out;
    InputFrame prev;
    for (int i = 0; i < ticks + rest; ++i) {
        InputFrame f;
        if (i < ticks) {
            f.held = bit(Action::MoveRight);
            f.moveX = 127;
            if ((i / 40) % 4 == 1) f.held |= bit(Action::Jump);
        }
        f.pressed = f.held & ~prev.held;
        f.released = prev.held & ~f.held;
        prev = f;
        out.push_back(f);
    }
    return out;
}

struct Recorded {
    ReplayData replay;
    std::vector<std::pair<std::string, float>> checkpoints;  // lit, with their split
};

Recorded record(const LevelData& level, const std::vector<InputFrame>& inputs) {
    Recorded out;
    auto w = loadWorld(level);
    ReplayRecorder rec;
    rec.begin(level.id, fingerprintGameplay(fx().content, level), makeUuidV4(), w->gameplaySeed());
    size_t splits = w->timer().splits().size();
    for (InputFrame f : inputs) {
        rec.recordInput(f);
        stepWorld(*w, f, kSimDt);
        rec.tick(*w);
        while (splits < w->timer().splits().size()) out.checkpoints.push_back({w->checkpointId(), w->timer().splits()[splits++]});
    }
    rec.finishAttempt(*w, w->timer().elapsed());
    out.replay = rec.take();
    return out;
}

/// The replay played alone (as its viewer does): the step it lights `cp` at, and the state then.
struct Reference {
    uint32_t tick = 0;
    uint64_t digest = 0;
    Vec2 feet;
};
Reference referenceAt(const LevelData& level, const ReplayData& replay, const std::string& cp) {
    Reference r;
    auto w = loadWorld(level);
    ReplaySimulator sim(replay, *w);
    while (sim.step())
        if (w->checkpointId() == cp) {
            r.tick = sim.tick();
            r.digest = simulationStateHash(*w);
            r.feet = w->player().feet();
            break;
        }
    return r;
}

/// The personal bests of a run from the level's start (its exact replay kept).
struct Bests {
    TempDir t;
    PersonalBests b;
    std::string key;
    std::vector<uint8_t> bytes;
    Bests(const LevelData& level, const Recorded& run) : b(t.dir / "bests.json", t.dir / "bests") {
        b.load();
        key = GhostStore::levelKey(level.id, fingerprintGameplay(fx().content, level));
        b.setRoute(key, {"cp1", "cp2"});
        bytes = run.replay.encode();
        BestAttempt a;
        a.passage.checkpoints = run.checkpoints;
        a.source = BestSource::Run;
        a.date = "2026-12-04 10:00";
        a.replay = &bytes;
        b.add(key, a);
    }
};

/// The attempt's world prepared as GameScene prepares it: the replay played quietly up to the plan's
/// chronometer, then the launched second.
struct Launch {
    std::unique_ptr<GameWorld> w;
    std::shared_ptr<ReplayData> replay;
    std::unique_ptr<LaunchedStart> ls;
    uint32_t prerollTick = 0;
    float startChrono = 0.0f;
};
Launch prepare(const LevelData& level, const LaunchPlan& plan) {
    Launch l;
    l.w = loadWorld(level);
    l.replay = readLaunchReplay(plan);
    CHECK(l.replay != nullptr);
    std::function<void(GameWorld&)> apply;
    if (!plan.replay.fromLevelStart) apply = [s = plan.replay.setup](GameWorld& gw) { applySectionTraining(gw, s); };
    SobPreroll pre(l.replay, *l.w, apply, plan.chrono);
    while (!pre.advance(50)) {
    }
    CHECK(pre.arrived() && !pre.failed());
    l.prerollTick = pre.tick();
    l.startChrono = l.w->timer().elapsed();
    l.ls = std::make_unique<LaunchedStart>(l.replay, pre.tick(), plan.before.second, plan.handoff, *l.w);
    return l;
}

/// Steps the launched second with `player` as the player's frame each step; the steps it took.
int launchSecond(Launch& l, const InputFrame& player) {
    int n = 0;
    while (l.ls->launching() && n < 1000) {
        const uint32_t at = l.ls->tick();
        const InputFrame f = l.ls->frame(player);
        // The replay's own frame (its marks dropped), never the player's.
        InputFrame want = l.replay->inputs[at];
        want.flags &= static_cast<uint8_t>(~InputFrame::kMarkFlags);
        CHECK(f == want);
        stepWorld(*l.w, f, kSimDt);
        l.ls->afterStep(*l.w);
        ++n;
    }
    return n;
}

}  // namespace

TEST_CASE("launched start: the plan is the best of the segment before, 1 s before its end (never before its replay's start); none without a best or a replay") {
    const LevelData level = flatLevel();
    const Recorded run = record(level, runRight(120 * 9));
    CHECK(run.replay.exact());
    CHECK(run.checkpoints.size() == 2);
    Bests bests(level, run);
    // Segment 1 starts at the level's start: no launched start.
    LaunchMissing why = LaunchMissing::None;
    CHECK(!planLaunchedStart(bests.b, bests.key, "", "", &why));
    CHECK(why == LaunchMissing::FirstSegment);
    // Segment 2 (cp1 → cp2): the run's start → cp1, 1 s before cp1.
    const auto plan = planLaunchedStart(bests.b, bests.key, "", "cp1", &why);
    CHECK(plan.has_value() && why == LaunchMissing::None);
    CHECK(plan->before == (PersonalBests::Range{"", "cp1"}));
    CHECK_NEAR(plan->handoff, run.checkpoints[0].second, 1e-4);
    CHECK_NEAR(plan->chrono, run.checkpoints[0].second - kLaunchSeconds, 1e-4);
    CHECK(readLaunchReplay(*plan) != nullptr);
    // cp1 → cp2 has its best (the run); a segment never crossed whole has none.
    CHECK(planLaunchedStart(bests.b, bests.key, "cp1", "cp2").has_value());
    CHECK(!planLaunchedStart(bests.b, bests.key, "cp2", "cp3", &why));
    CHECK(why == LaunchMissing::NoBest);
    // A best without a replay: no launched start (a standing start, said).
    BestAttempt bare;
    bare.passage.checkpoints = {{"cp1", run.checkpoints[0].second - 0.25f}};
    bare.source = BestSource::Run;
    bare.date = "2026-12-04 11:00";
    bests.b.add(bests.key, bare);
    CHECK(!planLaunchedStart(bests.b, bests.key, "", "cp1", &why));
    CHECK(why == LaunchMissing::NoReplay);
    // A segment shorter than the launched second: from that replay's own start (chronometer 0).
    TempDir t;
    PersonalBests b2(t.dir / "bests.json", t.dir / "bests");
    b2.load();
    b2.setRoute(bests.key, {"cp1", "cp2"});
    BestAttempt quick;
    quick.passage.checkpoints = {{"cp1", 0.6f}};
    quick.source = BestSource::Run;
    quick.date = "2026-12-04 12:00";
    quick.replay = &bests.bytes;
    b2.add(bests.key, quick);
    const auto clamped = planLaunchedStart(b2, bests.key, "", "cp1", &why);
    CHECK(clamped && clamped->chrono == 0.0f && std::abs(clamped->handoff - 0.6f) < 1e-4f);
    // A replay of another simulation: not played (a standing start).
    ReplayData old = run.replay;
    old.simVersion = static_cast<uint16_t>(kSimulationVersion - 1);
    const std::vector<uint8_t> oldBytes = old.encode();
    const fs::path oldFile = t.dir / "old.cprz";
    CHECK(FileUtil::writeBinary(oldFile, oldBytes));
    LaunchPlan p = *plan;
    p.file = oldFile;
    CHECK(readLaunchReplay(p) == nullptr);
}

TEST_CASE("launched start: 1 s before the checkpoint, that run's own inputs (the player's ignored), handed off in its state at the checkpoint (its digest)") {
    const LevelData level = flatLevel();
    const Recorded run = record(level, runRight(120 * 9));
    CHECK(run.replay.exact());
    Bests bests(level, run);
    const auto plan = planLaunchedStart(bests.b, bests.key, "", "cp1");
    CHECK(plan.has_value());
    if (!plan) return;
    const Reference ref = referenceAt(level, run.replay, "cp1");
    CHECK(ref.tick > static_cast<uint32_t>(kLaunchSteps));
    Launch l = prepare(level, *plan);
    // Nova 1 s before the checkpoint, in play, the checkpoint not lit yet.
    CHECK(l.ls->launching());
    CHECK_NEAR(l.startChrono, plan->chrono, kSimDt + 1e-4);
    CHECK(l.w->checkpointId() != "cp1");
    CHECK_NEAR(l.ls->remaining(*l.w), kLaunchSeconds, kSimDt + 1e-4);
    // The player holds left and jumps all the second long: ignored.
    InputFrame player = held(bit(Action::MoveLeft) | bit(Action::Jump), -127);
    player.pressed = bit(Action::Jump);
    player.flags = InputFrame::PlaceStartPos;
    const int steps = launchSecond(l, player);
    CHECK(l.ls->handedOff() && l.ls->reached());
    CHECK(std::abs(steps - kLaunchSteps) <= 1);  // 120 steps: one second at 120 Hz
    // Handed off at the step that run lit the checkpoint, in that run's own state then.
    CHECK(l.ls->tick() == ref.tick);
    CHECK(l.ls->handoffDigest() == ref.digest);
    CHECK(simulationStateHash(*l.w) == ref.digest);
    CHECK((l.w->player().feet() - ref.feet).length() < 1e-4f);
    CHECK(l.w->checkpointId() == "cp1");
    CHECK_NEAR(l.w->timer().splits().back(), plan->handoff, 1e-4);  // the time starts there (the segment's entry)
    CHECK(l.ls->remaining(*l.w) == 0.0f);
}

TEST_CASE("launched start: that run's direction kept after the hand-off until the player's first input; held keys apply at once") {
    const LevelData level = flatLevel();
    const Recorded run = record(level, runRight(120 * 9));
    Bests bests(level, run);
    const auto plan = planLaunchedStart(bests.b, bests.key, "", "cp1");
    CHECK(plan.has_value());
    if (!plan) return;
    {
        // Nothing held at the hand-off: Nova keeps running right (that run held right there).
        Launch l = prepare(level, *plan);
        launchSecond(l, InputFrame{});
        CHECK(l.ls->carrying());
        CHECK((l.ls->carried().held & bit(Action::MoveRight)) != 0 && l.ls->carried().moveX == 127);
        const float x0 = l.w->player().feet().x;
        for (int i = 0; i < 30; ++i) {
            const InputFrame f = l.ls->frame(InputFrame{});
            CHECK((f.held & bit(Action::MoveRight)) != 0 && f.moveX == 127);
            CHECK((f.pressed & bit(Action::MoveRight)) == 0);  // held on, never pressed again
            stepWorld(*l.w, f, kSimDt);
            l.ls->afterStep(*l.w);
        }
        CHECK(l.ls->carrying());
        CHECK(l.w->player().feet().x > x0 + 30.0f);
        // Any input (a jump): the player's from now on, the direction no longer held.
        InputFrame jump = held(bit(Action::Jump));
        jump.pressed = bit(Action::Jump);
        InputFrame f = l.ls->frame(jump);
        CHECK(!l.ls->carrying());
        CHECK(f.held == bit(Action::Jump) && f.moveX == 0);
        CHECK((f.released & bit(Action::MoveRight)) != 0);
        stepWorld(*l.w, f, kSimDt);
        l.ls->afterStep(*l.w);
        f = l.ls->frame(InputFrame{});
        CHECK(f.held == 0 && f.moveX == 0 && !l.ls->carrying());
    }
    {
        // Left held through the launched second: it applies at once at the hand-off (pressed then).
        Launch l = prepare(level, *plan);
        const InputFrame left = held(bit(Action::MoveLeft), -127);
        launchSecond(l, left);
        CHECK(l.ls->handedOff());
        const InputFrame f = l.ls->frame(left);
        CHECK(!l.ls->carrying());
        CHECK(f.held == bit(Action::MoveLeft) && f.moveX == -127);
        CHECK((f.pressed & bit(Action::MoveLeft)) != 0);
        CHECK((f.released & bit(Action::MoveRight)) != 0);
    }
    {
        // A stick at rest (a few units) is no input: the direction stays.
        Launch l = prepare(level, *plan);
        launchSecond(l, InputFrame{});
        InputFrame rest;
        rest.moveX = 6;
        const InputFrame f = l.ls->frame(rest);
        CHECK(l.ls->carrying() && f.moveX == 127);
    }
}

TEST_CASE("launched start: that run held no direction at the checkpoint: nothing kept, the player's inputs only") {
    const LevelData level = flatLevel();
    // A run that lets go of the stick just before cp1 and slides onto it: found by trying where to let go.
    std::optional<Recorded> coast;
    for (int letGo = 6; letGo < 200 && !coast; letGo += 2) {
        // Right until `letGo` pixels before cp1, then nothing: Nova holds nothing when she lights
        // cp1 (her slide carries her onto it).
        auto w = loadWorld(level);
        std::vector<InputFrame> inputs;
        InputFrame prev;
        bool lit = false, ok = false;
        for (int i = 0; i < 120 * 6 && !lit; ++i) {
            InputFrame f;
            const bool go = w->player().feet().x < 800.0f - static_cast<float>(letGo);
            if (go) {
                f.held = bit(Action::MoveRight);
                f.moveX = 127;
            }
            f.pressed = f.held & ~prev.held;
            f.released = prev.held & ~f.held;
            prev = f;
            inputs.push_back(f);
            stepWorld(*w, f, kSimDt);
            if (w->checkpointId() == "cp1") {
                lit = true;
                ok = f.held == 0 && f.moveX == 0;
            }
            if (!go && std::abs(w->player().vel.x) < 1.0f) break;  // stopped short of it
        }
        if (!lit || !ok) continue;
        for (int i = 0; i < 240; ++i) inputs.push_back(InputFrame{});
        coast = record(level, inputs);
    }
    CHECK(coast.has_value());
    if (!coast) return;
    CHECK(!coast->checkpoints.empty() && coast->checkpoints[0].first == "cp1");
    Bests bests(level, *coast);
    const auto plan = planLaunchedStart(bests.b, bests.key, "", "cp1");
    CHECK(plan.has_value());
    if (!plan) return;
    Launch l = prepare(level, *plan);
    launchSecond(l, InputFrame{});
    CHECK(l.ls->handedOff() && l.ls->reached());
    CHECK(!l.ls->carrying());
    const InputFrame f = l.ls->frame(InputFrame{});
    CHECK(f.held == 0 && f.moveX == 0);
}

TEST_CASE("launched start: a world prepared out of sight (the next attempt's start) is heard and felt nowhere, its steps the same; shown, its music") {
    // 2.117.1 (ui/screens/PreparedStart.h): GameWorld::setOffstage before the load: no music, ambience,
    // sound or rumble while the attempt shown goes on; its digests those of a world on stage, step for step.
    if (!test::tasFixturePlays()) return;
    ContentDatabase& content = fx().content;
    auto level = content.loadLevel("sylvanox_01");
    CHECK(level.has_value());
    if (!level) return;
    auto bytes = FileUtil::readBinary(test::tasFixtureReplay());
    CHECK(bytes.has_value());
    if (!bytes) return;
    auto rd = ReplayData::decode(*bytes);
    CHECK(rd.has_value());
    if (!rd) return;
    AudioSystem audio;  // never initialised: what it would play is only noted (currentMusic)
    ResourceManager res;
    res.init(nullptr, &audio);
    auto make = [&](bool offstage) {
        auto w = std::make_unique<GameWorld>(WorldServices{res, audio, content, nullptr, 1.0f, 1.0f}, WorldMode::Play);
        if (offstage) w->setOffstage(true);
        w->setKeysPerSlot(true);
        w->load(*level);
        w->seedGameplay(levelSeed(level->id));
        return w;
    };
    auto off = make(true);
    CHECK(audio.currentMusic().empty());  // its load started nothing
    CHECK(off->offstage() && off->quiet() && off->silent);
    auto on = make(false);
    const std::string levelMusic = audio.currentMusic();
    CHECK(!levelMusic.empty());
    on->silent = true;
    ReplaySimulator simOff(*rd, *off), simOn(*rd, *on);
    int same = 0, steps = 0;
    while (steps < 6000 && simOff.step() && simOn.step()) {
        ++steps;
        if (steps % 250 == 0) same += simulationStateHash(*off) == simulationStateHash(*on) ? 1 : 0;
    }
    CHECK(steps == 6000 && same == 24);  // nothing of the simulation changes
    CHECK(!simOff.desynced() && !simOn.desynced());
    CHECK(audio.currentMusic() == levelMusic);  // what the world on stage plays, never the one out of sight
    // Shown: quiet no more, its music as it is now.
    off->setOffstage(false);
    CHECK(!off->offstage() && !off->quiet() && !off->silent);
    CHECK(!audio.currentMusic().empty());
}
