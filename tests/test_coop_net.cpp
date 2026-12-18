// 2.62: cooperation on the network (docs/COOP.md § 4 and § 5): compact inputs on the wire, the
// relay of the local network (the same rules as the online one: it orders the inputs, gives the
// same frames to everyone, decides the standby frames of an absent player alone, takes a game
// back from a step it chooses), and the team replay (format 5) that plays the team's run again.

#include <algorithm>
#include <chrono>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/core/FileUtil.h"
#include "engine/core/Random.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/coop/CoopLevels.h"
#include "game/coop/CoopLink.h"
#include "game/coop/CoopProtocol.h"
#include "game/coop/CoopRelay.h"
#include "game/coop/CoopTransport.h"
#include "game/coop/LobbyNova.h"
#include "game/coop/NetCoopLink.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/online/LevelFingerprint.h"
#include "game/online/Replay.h"
#include "packaging/Sha256.h"
#include "tests/TestFramework.h"

using namespace cosmic;
using namespace cosmic::coopnet;

namespace {

InputFrame right() {
    InputFrame f;
    f.held = 1u << static_cast<int>(Action::MoveRight);
    f.moveX = 127;
    return f;
}

/// What each connection received, message by message.
struct Wire {
    std::map<int, std::vector<std::vector<uint8_t>>> got;
    std::vector<int> closed;
    CoopRelay relay{[this](int c, const std::vector<uint8_t>& b) { got[c].push_back(b); }, [this](int c) { closed.push_back(c); }};

    void send(int conn, const std::vector<uint8_t>& m, uint32_t now = 0) { relay.received(conn, m.data(), m.size(), now); }
    std::vector<std::vector<uint8_t>> of(int conn, Msg t) {
        std::vector<std::vector<uint8_t>> out;
        for (const auto& m : got[conn])
            if (!m.empty() && m[0] == static_cast<uint8_t>(t)) out.push_back(m);
        return out;
    }
    /// Every team frame a connection received, by step (players frames each).
    std::vector<std::vector<InputFrame>> frames(int conn, int players) {
        std::vector<std::vector<InputFrame>> out;
        for (const auto& m : of(conn, Msg::Frames)) {
            Reader r{m.data() + 1, m.data() + m.size()};
            const uint32_t first = r.u32();
            const uint16_t n = r.u16();
            std::vector<std::vector<InputFrame>> seats(static_cast<size_t>(players), std::vector<InputFrame>(n));
            for (int s = 0; s < players; ++s) CHECK(readFrames(r.p, r.end, seats[static_cast<size_t>(s)].data(), n));
            if (out.size() < first + n) out.resize(first + n);
            for (uint16_t i = 0; i < n; ++i)
                for (int s = 0; s < players; ++s) out[first + i].push_back(seats[static_cast<size_t>(s)][i]);
        }
        return out;
    }
};

}  // namespace

TEST_CASE("coop net: inputs are compact on the wire and read back exactly") {
    std::vector<InputFrame> frames(240, right());
    frames[100].pressed = 1u << static_cast<int>(Action::Jump);
    frames[100].held |= 1u << static_cast<int>(Action::Jump);
    frames[200] = InputFrame{};
    frames[201].flags = InputFrame::SkipCinematic;
    frames[202].choice = InputFrame::kChoiceLeave;
    std::vector<uint8_t> bytes;
    writeFrames(bytes, frames.data(), frames.size());
    CHECK(bytes.size() < frames.size() + 40);  // a step that changes nothing: one byte
    std::vector<InputFrame> back(frames.size());
    const uint8_t* p = bytes.data();
    CHECK(readFrames(p, bytes.data() + bytes.size(), back.data(), back.size()));
    CHECK(back == frames);
    CHECK(p == bytes.data() + bytes.size());
    // Never trusted: an action bit beyond the recorded ones, an unknown flag, a choice of 9.
    std::vector<uint8_t> bad = {1, 0, 0, 0, 0x80};
    const uint8_t* q = bad.data();
    InputFrame f;
    CHECK(!readFrames(q, bad.data() + bad.size(), &f, 1));
    bad = {32, 8};  // 2.65: 4 is Vacant (raids, relay only); 8 is unknown
    q = bad.data();
    CHECK(!readFrames(q, bad.data() + bad.size(), &f, 1));
    bad = {64, 9};
    q = bad.data();
    CHECK(!readFrames(q, bad.data() + bad.size(), &f, 1));
    // A game never sends Standby (the relay alone decides it).
    InputFrame standby;
    standby.flags = InputFrame::Standby;
    CHECK(!validClientFrame(standby));
    CHECK(validClientFrame(right()));
    // The input delay follows the worst round trip: 3 images at least, 15 at most.
    CHECK(inputDelayFor(0) == 3);
    CHECK(inputDelayFor(40) == 7);
    CHECK(inputDelayFor(5000) == 15);
}

TEST_CASE("coop net: the relay orders the inputs and gives everyone the same frames") {
    Wire w;
    w.relay.setLevel("sylvanox_01", std::string(64, 'a'), "Test");
    w.relay.connected(1, 0);
    w.relay.connected(2, 0);
    w.send(1, hello(255, "Nova", "acc-1"));
    w.send(2, hello(255, "Lyra"));
    CHECK(w.relay.seatOf(1) == 0);
    CHECK(w.relay.seatOf(2) == 1);
    CHECK(w.relay.lobbyJson().find("acc-1") != std::string::npos);
    // Only the host starts, once everybody is ready.
    w.send(1, start(2));
    CHECK(!w.relay.started());
    w.send(2, ready(true));
    w.send(1, start(2));
    CHECK(w.relay.started());
    const auto goMsg = w.of(1, Msg::Go);
    CHECK(goMsg.size() == 1);
    const uint8_t delay = goMsg[0][10];
    CHECK(delay >= 3);
    // The empty first steps, then each step once both inputs came.
    std::vector<InputFrame> a(3, right()), b(2, InputFrame{});
    w.send(1, input(delay, a.data(), a.size()));
    w.relay.poll(10);
    CHECK(w.frames(1, 2).size() == delay);  // player 2 missing: nothing more
    w.send(2, input(delay, b.data(), b.size()));
    const auto fa = w.frames(1, 2), fb = w.frames(2, 2);
    CHECK(fa == fb);
    CHECK(fa.size() == static_cast<size_t>(delay) + 2);
    CHECK(fa[delay][0] == right());
    // A game sending Standby: refused, closed.
    InputFrame s;
    s.flags = InputFrame::Standby;
    w.send(2, input(delay + 2, &s, 1));
    CHECK(!w.closed.empty());
}

TEST_CASE("coop net (2.145): a level changed in the lobby — nobody ready for it yet; READY and START say their level") {
    const std::string h1(64, 'a'), h2(64, 'b');
    Wire w;
    w.relay.setLevel("sylvanox_01", h1, "Test");
    w.relay.connected(1, 0);
    w.relay.connected(2, 0);
    w.send(1, hello(255, "Nova"));
    w.send(2, hello(255, "Lyra"));
    auto readyOf = [&](int seat) {
        const Json j = Json::parse(w.relay.lobbyJson());
        for (const auto& s : j.value("seats", Json::array()))
            if (s.value("seat", -1) == seat) return s.value("ready", false);
        return false;
    };
    // A team's relay says it checks the level (WELCOME's features).
    const auto welcome = w.of(2, Msg::Welcome);
    CHECK(!welcome.empty() && welcome.back().size() >= 4u);
    if (!welcome.empty() && welcome.back().size() >= 4u) CHECK((welcome.back()[3] & kFeatureLevelCheck) != 0);
    w.send(2, ready(true));  // a game before 2.145: no level said, taken as before
    CHECK(readyOf(1));
    // The host changes the level: the guest was ready for the level before only (before 2.145 it stayed « prêt » here,
    // and the host started a level the guest did not have: the guest was put out of the game).
    w.relay.setLevel("sylvanox_02", h2, "Test 2");
    CHECK(!readyOf(1));
    w.send(1, start(2));
    CHECK(!w.relay.started());
    // The guest's READY for the level before (its game had not seen the change yet): not taken.
    w.send(2, ready(true, h1));
    CHECK(!readyOf(1));
    CHECK(w.closed.empty());
    w.send(2, ready(true, h2));
    CHECK(readyOf(1));
    // The same level given again (nothing changed): nobody loses « prêt ».
    w.relay.setLevel("sylvanox_02", h2, "Test 2");
    CHECK(readyOf(1));
    // The host's START for the level before (its change not said by the relay yet): nothing starts, the lobby is told
    // again; for the room's level, the game starts.
    const size_t lobbies = w.of(1, Msg::Lobby).size();
    w.send(1, start(2, h1));
    CHECK(!w.relay.started());
    CHECK(w.of(1, Msg::Lobby).size() > lobbies);
    CHECK(w.closed.empty());
    w.send(1, start(2, h2));
    CHECK(w.relay.started());
    // A READY or START too long for a fingerprint: refused, closed.
    Wire bad;
    bad.relay.setLevel("sylvanox_01", h1, "Test");
    bad.relay.connected(1, 0);
    bad.send(1, hello(255, "Nova"));
    std::vector<uint8_t> m = ready(true, h1);
    m[2] = 200;  // a length past the message
    bad.send(1, m);
    CHECK(!bad.closed.empty());
}

TEST_CASE("coop net: an absent player gets standby frames, then comes back at a step the relay chooses") {
    Wire w;
    w.relay.setLevel("sylvanox_01", std::string(64, 'a'), "Test");
    w.relay.connected(1, 0);
    w.relay.connected(2, 0);
    w.send(1, hello(255, "Nova"));
    w.send(2, hello(255, "Lyra"));
    w.send(2, ready(true));
    w.send(1, start(2));
    const uint8_t delay = w.of(1, Msg::Go)[0][10];
    std::vector<InputFrame> a(10, right()), b(4, InputFrame{});
    w.send(1, input(delay, a.data(), a.size()), 0);
    w.send(2, input(delay, b.data(), b.size()), 0);
    CHECK(w.frames(1, 2).size() == static_cast<size_t>(delay) + 4);
    // Player 2 goes silent: absent from the first step not given yet, for everyone.
    w.send(1, ping(100, 20), 2000);
    w.relay.poll(4000);
    CHECK(w.relay.absent(1));
    auto f = w.frames(1, 2);
    CHECK(f.size() == static_cast<size_t>(delay) + 10);
    CHECK(f[delay + 4][1].flags == InputFrame::Standby);
    CHECK(f[delay + 3][1].flags == 0);
    // It comes back: the whole history, then a step of return after the catch-up.
    w.relay.connected(3, 4000);
    w.send(3, hello(1, "Lyra"), 4000);
    CHECK(w.relay.seatOf(3) == 1);
    CHECK(w.frames(3, 2) == w.frames(1, 2));
    w.send(3, catchupDone(static_cast<uint32_t>(f.size()) - 1), 4000);
    const auto rj = w.of(1, Msg::Rejoin);
    CHECK(rj.size() == 1);
    Reader r{rj[0].data() + 1, rj[0].data() + rj[0].size()};
    CHECK(r.u8() == 1);
    const uint32_t at = r.u32();
    CHECK(at > w.relay.nextTick());
    // Until then its frames stay standby frames; from then, its own inputs.
    std::vector<InputFrame> more(40, right());
    w.send(1, input(delay + 10, more.data(), more.size()), 4000);
    std::vector<InputFrame> back(40, right());
    w.send(3, input(at, back.data(), back.size()), 4000);
    f = w.frames(1, 2);
    CHECK(f.size() > at);
    CHECK(f[at - 1][1].flags == InputFrame::Standby);
    CHECK(f[at][1] == right());
    CHECK(!w.relay.absent(1));
}

namespace {

/// 2.144: the seats a HOLD names (seat, reason, seconds left).
std::vector<HoldSeat> holdOf(Wire& w, int conn) {
    std::vector<HoldSeat> h;
    const auto all = w.of(conn, Msg::Hold);
    if (!all.empty()) CHECK(readHold(all.back().data() + 1, all.back().size() - 1, h));
    return h;
}

/// A started team of `n` games (conns 1..n, seats 0..n−1), each saying it keeps its world (CAPS); its input delay.
uint8_t heldTeam(Wire& w, int n, bool caps = true) {
    w.relay.setLevel("sylvanox_01", std::string(64, 'a'), "Test");
    for (int c = 1; c <= n; ++c) {
        w.relay.connected(c, 0);
        w.send(c, hello(255, "J" + std::to_string(c)));
    }
    for (int c = 2; c <= n; ++c) w.send(c, ready(true));
    w.send(1, start(static_cast<uint8_t>(n)));
    CHECK(w.relay.started());
    if (caps)
        for (int c = 1; c <= n; ++c) w.send(c, coopnet::caps(kCapsHold));
    return w.of(1, Msg::Go)[0][10];
}

}  // namespace

TEST_CASE("coop net (2.144): a player away holds the team; back within 60 s with their world, zero steps to catch up") {
    // The level's two worlds: A stays connected, B loses its link and keeps its world meanwhile.
    ContentDatabase content;
    content.reload();
    ResourceManager res;
    AudioSystem audio;
    res.init(nullptr, &audio);
    auto level = content.loadLevel("sylvanox_01");
    CHECK(level.has_value());
    if (!level) return;
    WorldServices sv{res, audio, content, nullptr, 0.0f, 1.0f};
    auto makeWorld = [&] {
        auto w = std::make_unique<GameWorld>(sv, WorldMode::Play);
        w->setTeamSize(2);
        w->setKeysPerSlot(true);
        w->load(*level);
        w->seedGameplay(levelSeed("sylvanox_01"));
        return w;
    };
    auto worldA = makeWorld(), worldB = makeWorld();
    uint32_t tickA = 0, tickB = 0;
    auto play = [](GameWorld& world, uint32_t& tick, const std::vector<std::vector<InputFrame>>& f) {
        for (; tick < f.size() && f[tick].size() == 2; ++tick) stepTeam(world, f[tick].data(), 2, kSimDt);
    };
    Wire w;
    const uint8_t delay = heldTeam(w, 2);
    std::vector<InputFrame> a(30, right()), b(20, right());
    w.send(1, input(delay, a.data(), a.size()), 0);
    w.send(2, input(delay, b.data(), b.size()), 0);
    const uint32_t given = static_cast<uint32_t>(delay) + 20;
    CHECK(w.frames(1, 2).size() == given);
    play(*worldA, tickA, w.frames(1, 2));
    play(*worldB, tickB, w.frames(2, 2));
    CHECK(tickB == given);
    // B goes silent: the team's steps wait (no standby frame for anyone), its seat held, told with its reason and time.
    for (uint32_t t = 1000; t <= 5000; t += 1000) {
        w.send(1, ping(t, 20), t);
        w.relay.poll(t);
    }
    CHECK(w.relay.absent(1));
    CHECK(w.relay.held(1));
    CHECK(w.frames(1, 2).size() == given);
    const auto h = holdOf(w, 1);
    CHECK(h.size() == 1u);
    if (!h.empty()) {
        CHECK(h[0].seat == 1);
        CHECK(h[0].reason == kHoldLost);
        CHECK(h[0].secondsLeft <= 60);
        CHECK(h[0].secondsLeft >= 55);
    }
    // A's world waits too (nothing to play), B's kept: both at the same step.
    play(*worldA, tickA, w.frames(1, 2));
    CHECK(tickA == tickB);
    // B comes back 30 s later with its world (its step, its next input): RESUME in play, GO, and no step before its own.
    w.relay.connected(3, 30000);
    w.send(3, helloResume(1, "J2", "", ResumeAsk{tickB, given, w.relay.attemptId()}), 30000);
    CHECK(w.relay.seatOf(3) == 1);
    const auto rs = w.of(3, Msg::Resume);
    CHECK(rs.size() == 1u);
    if (!rs.empty()) {
        Reader r{rs[0].data() + 1, rs[0].data() + rs[0].size()};
        CHECK(r.u32() == tickB);
        CHECK(r.u8() == kResumeInPlay);
    }
    CHECK(w.of(3, Msg::Go).size() == 1u);
    CHECK(!w.relay.held(1));
    CHECK(!w.relay.absent(1));
    {
        // Zero catch-up: not one frame before the kept world's step reaches B.
        size_t before = 0;
        const auto fb = w.frames(3, 2);
        for (uint32_t t = 0; t < std::min<size_t>(fb.size(), tickB); ++t) before += fb[t].size();
        CHECK(before == 0u);
    }
    // The team plays on (inputs in step, never more than kMaxAhead ahead): the same frames for both, the same world.
    std::vector<InputFrame> chunk(30, right());
    for (uint32_t k = 0, nextA = delay + 30u, nextB = given; k < 8; ++k, nextA += 30, nextB += 30) {
        w.send(3, input(nextB, chunk.data(), chunk.size()), 30000);
        w.send(1, input(nextA, chunk.data(), chunk.size()), 30000);
    }
    CHECK(w.closed == std::vector<int>{2});  // only B's lost link (closed by the relay's silence check)
    play(*worldA, tickA, w.frames(1, 2));
    play(*worldB, tickB, w.frames(3, 2));
    CHECK(tickA > given + 100);
    CHECK(tickA == tickB);
    CHECK(simulationStateHash(*worldA) == simulationStateHash(*worldB));
    // No step of the hold made a standby frame for B.
    const auto fa = w.frames(1, 2);
    for (uint32_t t = 0; t < fa.size(); ++t) CHECK(fa[t][1].flags == 0);
}

TEST_CASE("coop net (2.144): 60 s without the player: their seat settled at the same step for every game, no return") {
    Wire w;
    const uint8_t delay = heldTeam(w, 3);
    std::vector<InputFrame> a(10, right());
    for (int c = 1; c <= 3; ++c) w.send(c, input(delay, a.data(), a.size()), 0);
    const uint32_t given = static_cast<uint32_t>(delay) + 10;
    CHECK(w.frames(1, 3).size() == given);
    uint32_t t = 1000;
    for (; t <= 80000 && !w.relay.settled(2); t += 1000) {
        w.send(1, ping(t, 20), t);
        w.send(2, ping(t, 20), t);
        w.relay.poll(t);
        if (t < 60000) CHECK(w.frames(1, 3).size() == given);  // held: the steps wait
    }
    CHECK(w.relay.settled(2));
    CHECK(t >= 60000);
    // The others go on: standby frames for the settled seat from the step the game stopped at, the same on both.
    std::vector<InputFrame> more(20, right());
    w.send(1, input(given, more.data(), more.size()), t);
    w.send(2, input(given, more.data(), more.size()), t);
    const auto f1 = w.frames(1, 3), f2 = w.frames(2, 3);
    CHECK(f1 == f2);
    CHECK(f1.size() == given + 20);
    CHECK(f1[given - 1][2].flags == 0);
    CHECK(f1[given][2].flags == InputFrame::Standby);
    // Its game comes back too late: told it can no longer rejoin (END Settled), never a history.
    w.relay.connected(4, t);
    w.send(4, helloResume(2, "J3", "", ResumeAsk{given, given, w.relay.attemptId()}), t);
    const auto e = w.of(4, Msg::End);
    CHECK(e.size() == 1u);
    if (!e.empty()) CHECK(e[0][1] == static_cast<uint8_t>(EndReason::Settled));
    CHECK(w.frames(4, 3).empty());
}

TEST_CASE("coop net (2.144): « Quitter » holds the team too; « Continuer sans lui » settles the seat at once for everyone") {
    Wire w;
    const uint8_t delay = heldTeam(w, 2);
    std::vector<InputFrame> a(10, right());
    w.send(1, input(delay, a.data(), a.size()), 0);
    w.send(2, input(delay, a.data(), a.size()), 0);
    const uint32_t given = static_cast<uint32_t>(delay) + 10;
    w.send(2, leave(), 500);
    CHECK(w.relay.held(1));
    const auto h = holdOf(w, 1);
    CHECK(h.size() == 1u);
    if (!h.empty()) CHECK(h[0].reason == kHoldLeft);
    // Only another seat settles it: a game settling itself or a seat out of the team breaks the protocol (closed).
    for (const uint8_t bad : {uint8_t{0}, uint8_t{7}}) {
        Wire x;
        heldTeam(x, 2);
        x.send(2, leave(), 500);
        CHECK(x.relay.held(1));
        x.send(1, settle(bad), 600);
        CHECK(std::find(x.closed.begin(), x.closed.end(), 1) != x.closed.end());
        CHECK(!x.relay.settled(1));
    }
    CHECK(w.relay.held(1));
    w.send(1, settle(1), 700);
    CHECK(w.relay.settled(1));
    CHECK(holdOf(w, 1).empty());
    std::vector<InputFrame> more(5, right());
    w.send(1, input(given, more.data(), more.size()), 700);
    const auto f = w.frames(1, 2);
    CHECK(f.size() == given + 5);
    CHECK(f[given][1].flags == InputFrame::Standby);
}

TEST_CASE("coop net (2.144): a game that never said CAPS keeps the standby frames of before (no hold)") {
    Wire w;
    const uint8_t delay = heldTeam(w, 2, false);
    std::vector<InputFrame> a(10, right()), b(4, InputFrame{});
    w.send(1, input(delay, a.data(), a.size()), 0);
    w.send(2, input(delay, b.data(), b.size()), 0);
    w.send(1, ping(2000, 20), 2000);
    w.relay.poll(4000);
    CHECK(w.relay.absent(1));
    CHECK(!w.relay.held(1));
    CHECK(w.frames(1, 2).size() == static_cast<size_t>(delay) + 10);
}

TEST_CASE("coop net: a team replay (format 5) is read back and plays the team's run again exactly") {
    ContentDatabase content;
    content.reload();
    ResourceManager res;
    AudioSystem audio;
    res.init(nullptr, &audio);
    auto level = content.loadLevel("sylvanox_01");
    CHECK(level.has_value());
    if (!level) return;
    WorldServices s{res, audio, content, nullptr, 0.0f, 1.0f};
    auto makeWorld = [&] {
        auto w = std::make_unique<GameWorld>(s, WorldMode::Play);
        w->setTeamSize(2);
        w->setKeysPerSlot(true);
        w->load(*level);
        w->seedGameplay(levelSeed("sylvanox_01"));
        return w;
    };
    auto live = makeWorld();
    ReplayRecorder rec;
    rec.begin("sylvanox_01", std::string(64, 'a'), makeUuidV4(), live->gameplaySeed());
    rec.beginTeam(2);
    Random rnd(5);
    InputFrame prev[2];
    int editTick = -1;
    for (int t = 0; t < 120 * 20; ++t) {
        InputFrame f[2];
        for (int k = 0; k < 2; ++k) {
            if (rnd.chance(0.7f)) f[k] = right();
            if (rnd.chance(0.3f)) f[k].held |= 1u << static_cast<int>(Action::Jump);
            f[k].pressed = f[k].held & ~prev[k].held;
            f[k].released = prev[k].held & ~f[k].held;
            prev[k] = f[k];
        }
        if (live->cinematic().active() && live->cinematic().skippable()) f[0].flags |= InputFrame::SkipCinematic;
        // A step where player 2 stands in play: walking left from there changes the run.
        if (editTick < 0 && t >= 300 && live->state() == WorldState::Playing && !live->cinematic().active() &&
            live->member(1).presence == GameWorld::Presence::Playing && live->playerAt(1).grounded())
            editTick = t;
        rec.recordTeamInputs(f, 2);
        stepTeam(*live, f, 2, kSimDt);
        rec.tick(*live);
    }
    rec.finishAttempt(*live, live->timer().elapsed());
    const uint64_t final = simulationStateHash(*live);
    ReplayData data = rec.take();
    CHECK(data.teamSize() == 2);
    auto bytes = data.encode();
    std::string err;
    auto back = ReplayData::decode(bytes, &err);
    CHECK(back.has_value());
    if (!back) return;
    CHECK(back->formatVersion == ReplayData::kFormatTeam);
    CHECK(back->teamSize() == 2);
    CHECK(back->team[0].inputs == data.team[0].inputs);
    CHECK(back->team[0].frames.size() == back->frames.size());
    CHECK(back->coopVersion == kCoopSimulationVersion);
    auto view = makeWorld();
    ReplaySimulator sim(*back, *view);
    while (sim.step()) {
    }
    CHECK(sim.finished());
    CHECK(!sim.desynced());
    CHECK(simulationStateHash(*view) == final);
    // Other inputs of player 2 (half a second walking left): the digests tell.
    ReplayData edited = *back;
    CHECK(editTick >= 0);
    if (editTick < 0) return;
    for (int k = 0; k < 60; ++k) {
        InputFrame& f = edited.team[0].inputs[static_cast<size_t>(editTick + k)];
        f = InputFrame{};
        f.held = 1u << static_cast<int>(Action::MoveLeft);
        f.moveX = -127;
        if (k == 0) f.pressed = f.held;
    }
    auto other = makeWorld();
    ReplaySimulator cheat(edited, *other);
    while (cheat.step()) {
    }
    CHECK(cheat.desynced());
}

// ------------------------------------------------------------- 2.63.5: community levels

namespace {

/// A copy of a level of the game under another id, as a level of this PC (a community install).
fs::path copyLevel(const ContentDatabase& content, const std::string& from, const std::string& id) {
    const LevelEntry* e = content.level(from);
    CHECK(e != nullptr);
    auto j = FileUtil::loadJson(e->path);
    CHECK(j.has_value());
    (*j)["id"] = id;
    fs::create_directories(Paths::userLevelsDir());
    const fs::path file = Paths::userLevelsDir() / (id + ".json");
    CHECK(FileUtil::saveJson(file, *j));
    return file;
}

}  // namespace

TEST_CASE("coop: the lobby offers the community's levels (2.121: EXTRÊME or not), in their published version only") {
    ContentDatabase content;
    content.reload();
    const fs::path extreme = copyLevel(content, "confins_01", "coop_comm_extreme");
    const fs::path other = copyLevel(content, "confins_02", "coop_comm_other");
    const fs::path plain = copyLevel(content, "sylvanox_01", "coop_comm_plain");
    content.reload();
    auto lvl = content.loadLevel("coop_comm_extreme");
    CHECK(lvl.has_value() && lvl->extreme && lvl->oneLife());
    const std::string fp = fingerprintGameplay(content, *lvl);
    const std::string id = "0b6c58b4-5d0e-4c3a-9f1e-6a2d9e0c1b11";
    Json installs = Json::object();
    installs["coop_comm_extreme"] = {{"id", id}, {"version", 3}, {"level_hash", fp}, {"title", "Le Gouffre"}, {"author", "Lyra"}};
    // A copy that differs from its published version: never offered. 2.121: a level that is not EXTRÊME, in
    // its published version, is offered too (its Duo / Trio boards are by time).
    installs["coop_comm_other"] = {{"id", "1b6c58b4-5d0e-4c3a-9f1e-6a2d9e0c1b11"}, {"version", 1}, {"level_hash", std::string(64, 'e')}, {"title", "Autre"}};
    auto plainLvl = content.loadLevel("coop_comm_plain");
    CHECK(plainLvl.has_value() && !plainLvl->extreme);
    const std::string plainFp = plainLvl ? fingerprintGameplay(content, *plainLvl) : std::string();
    installs["coop_comm_plain"] = {{"id", "2b6c58b4-5d0e-4c3a-9f1e-6a2d9e0c1b11"}, {"version", 1}, {"level_hash", plainFp}, {"title", "Calme"}};
    const fs::path downloads = Paths::userDir() / "test_tmp" / "coop_downloads";
    fs::create_directories(downloads);
    CHECK(FileUtil::writeBinary(communityPackagePath(downloads, id, 3), std::vector<uint8_t>{1, 2, 3}));
    const auto levels = findCoopLevels(content, installs, downloads);
    int campaign = 0, community = 0;
    bool campaignFirst = true;
    const CoopLevel* found = nullptr;
    const CoopLevel* calm = nullptr;
    for (const CoopLevel& l : levels) {
        if (l.community) {
            ++community;
            if (l.communityId == id) found = &l;
            if (l.communityId == "2b6c58b4-5d0e-4c3a-9f1e-6a2d9e0c1b11") calm = &l;
        } else {
            ++campaign;
            if (community > 0) campaignFirst = false;
        }
    }
    CHECK(campaign >= 1);  // the campaign's levels are still there, first
    CHECK(campaignFirst);
    CHECK(community == 2);
    CHECK(found != nullptr);
    CHECK(calm != nullptr);
    if (calm) {
        CHECK(!calm->extreme);
        CHECK(calm->name == "Calme");
    }
    if (found) CHECK(found->extreme);
    if (found) {
        CHECK(found->id == "coop_comm_extreme");
        CHECK(found->name == "Le Gouffre");
        CHECK(found->author == "Lyra");
        CHECK(found->version == 3);
        CHECK(found->hash == fp);
        CHECK(found->package == communityPackagePath(downloads, id, 3));  // what the host sends on the local network
    }
    // A room's level: the same id, version and fingerprint, or nothing (never another version).
    CHECK(findRoomLevel(levels, id, 3, fp) == found);
    CHECK(findRoomLevel(levels, id, 4, fp) == nullptr);
    CHECK(findRoomLevel(levels, id, 3, std::string(64, 'f')) == nullptr);
    CHECK(findRoomLevel(levels, "1b6c58b4-5d0e-4c3a-9f1e-6a2d9e0c1b11", 1, std::string(64, 'e')) == nullptr);
    std::error_code ec;
    for (const auto& f : {extreme, other, plain}) fs::remove(f, ec);
    fs::remove_all(downloads, ec);
}

TEST_CASE("coop net: the host sends a community level's package, bounded and checked by its SHA-256") {
    Wire w;
    w.relay.setLevel("0b6c58b4-5d0e-4c3a-9f1e-6a2d9e0c1b11", std::string(64, 'a'), "Le Gouffre", "community", 3);
    w.relay.connected(1, 0);
    w.relay.connected(2, 0);
    w.send(1, hello(255, "Nova"));
    w.send(2, hello(255, "Lyra"));
    const Json lobby = Json::parse(w.relay.lobbyJson());
    CHECK(jstr(lobby, "source") == "community");
    CHECK(jget<int>(lobby, "version", 0) == 3);
    // No package kept on the host's PC: it says so (the guest downloads it from Cosmic Online).
    w.send(2, packageAsk(0));
    {
        const auto parts = w.of(2, Msg::PackagePart);
        CHECK(parts.size() == 1);
        PackageReceiver none;
        CHECK(!none.accept(parts[0].data() + 1, parts[0].size() - 1));
        CHECK(none.unavailable());
    }
    // A package of 130 000 bytes: three parts, asked one after the other.
    std::vector<uint8_t> package(130000);
    Random rng(7);
    for (auto& b : package) b = static_cast<uint8_t>(rng.rangeInt(0, 255));
    w.relay.setPackage(std::make_shared<const std::vector<uint8_t>>(package));
    w.got[2].clear();
    PackageReceiver rx;
    w.send(2, packageAsk(0));
    for (int guard = 0; guard < 10 && !rx.complete(); ++guard) {
        const auto parts = w.of(2, Msg::PackagePart);
        CHECK(!parts.empty());
        if (parts.empty()) break;
        CHECK(parts.back().size() <= 64 * 1024);  // one message of the protocol
        CHECK(rx.accept(parts.back().data() + 1, parts.back().size() - 1));
        if (!rx.complete()) w.send(2, packageAsk(rx.nextOffset()));
    }
    CHECK(rx.complete());
    CHECK(rx.total() == package.size());
    CHECK(w.of(2, Msg::PackagePart).size() == 3);
    const std::string sha = rx.sha256();
    CHECK(sha == Sha256::hex(package));
    std::vector<uint8_t> got = rx.take();
    CHECK(got == package);
    CHECK(packageMatches(got, sha));
    // One byte changed on the way: refused before anything is installed.
    got[777] ^= 0x40;
    CHECK(!packageMatches(got, sha));
    CHECK(!packageMatches({}, sha));
    // Never trusted: a part out of order, or a package over 16 MiB.
    const std::array<uint8_t, 32> hash{};
    const std::vector<uint8_t> chunk(100, 1);
    PackageReceiver order;
    auto p0 = packagePart(1000, 0, hash, chunk.data(), chunk.size());
    auto p2 = packagePart(1000, 300, hash, chunk.data(), chunk.size());
    CHECK(order.accept(p0.data() + 1, p0.size() - 1));
    CHECK(!order.accept(p2.data() + 1, p2.size() - 1));
    CHECK(order.failed());
    PackageReceiver big;
    auto huge = packagePart(kMaxPackage + 1, 0, hash, chunk.data(), chunk.size());
    CHECK(!big.accept(huge.data() + 1, huge.size() - 1));
    CHECK(big.failed());
    // An offset beyond the package, or a request once the game started: the connection closes.
    w.send(2, packageAsk(static_cast<uint32_t>(package.size()) + 5));
    CHECK(!w.closed.empty());
}

TEST_CASE("coop net (2.146): the lobby — the host says « Prêt » too, the room starts by itself 3 s after everyone is") {
    const std::string h(64, 'a');
    Wire w;
    w.relay.setLevel("sylvanox_01", h, "Test");
    w.relay.connected(1, 10);
    w.relay.connected(2, 10);
    w.send(1, hello(255, "Nova"), 10);
    w.send(2, hello(255, "Lyra"), 10);
    const auto readyOf = [&](int seat) {
        const Json j = Json::parse(w.relay.lobbyJson());
        for (const auto& s : j.value("seats", Json::array()))
            if (s.value("seat", -1) == seat) return s.value("ready", false);
        return false;
    };
    const auto lobbyNow = [&] { return Json::parse(w.relay.lobbyJson()); };
    const auto welcome = w.of(2, Msg::Welcome);
    CHECK(!welcome.empty() && welcome.back().size() >= 4u);
    if (!welcome.empty() && welcome.back().size() >= 4u) CHECK((welcome.back()[3] & kFeatureLobby) != 0);
    // A host's game before 2.146 (no kCapsLobby): ready by itself, « Lancer », no countdown — as before.
    CHECK(readyOf(0));
    CHECK(!lobbyNow().contains("auto"));
    w.send(2, ready(true, h), 20);
    CHECK(!lobbyNow().contains("countdown"));
    w.send(2, ready(false, h), 30);
    // Both games of 2.146: the host is not ready until it says so; the room starts by itself.
    w.send(1, caps(kCapsHold | kCapsLobby), 40);
    w.send(2, caps(kCapsHold | kCapsLobby), 40);
    CHECK(!readyOf(0));
    CHECK(lobbyNow().value("auto", false));
    w.send(2, ready(true, h), 100);
    CHECK(!lobbyNow().contains("countdown"));
    w.send(1, ready(true, h), 200);
    CHECK(lobbyNow().contains("countdown"));
    CHECK(lobbyNow().value("countdown", 0) <= static_cast<int>(kCountdownMs));
    // Someone not ready any more: the countdown stops; ready again: it starts over from then.
    w.send(2, ready(false, h), 1500);
    CHECK(!lobbyNow().contains("countdown"));
    w.send(2, ready(true, h), 2000);
    w.send(1, ping(0, 0xFFFF), 4000);  // both games still there (never silent long enough to be put out)
    w.send(2, ping(0, 0xFFFF), 4000);
    w.relay.poll(2000 + kCountdownMs - 1);
    CHECK(!w.relay.started());
    w.relay.poll(2000 + kCountdownMs);
    CHECK(w.relay.started());
    CHECK(w.closed.empty());
}

TEST_CASE("coop net (2.146): POSE — a seat's Nova goes to the games that show it, 20 a second at most, never once started") {
    const std::string h(64, 'a');
    Wire w;
    w.relay.setLevel("sylvanox_01", h, "Test");
    for (int c = 1; c <= 3; ++c) w.relay.connected(c, 10);
    w.send(1, hello(255, "Nova"), 10);
    w.send(2, hello(255, "Lyra"), 10);
    w.send(3, hello(255, "Orion"), 10);
    w.send(1, caps(kCapsHold | kCapsLobby), 20);
    w.send(2, caps(kCapsHold | kCapsLobby), 20);  // the third game shows no Nova: it gets none
    w.send(2, pose(kPoseCrouch | kPoseLeft, -50, kPoseJump), 100);
    const auto got = w.of(1, Msg::Pose);
    CHECK(got.size() == 1u);
    if (got.size() == 1u) {
        CHECK(got[0].size() == 5u);
        if (got[0].size() == 5u) {
            CHECK(got[0][1] == 1);  // the seat it is from
            CHECK(got[0][2] == (kPoseCrouch | kPoseLeft));
            CHECK(static_cast<int8_t>(got[0][3]) == -50);
            CHECK(got[0][4] == kPoseJump);
        }
    }
    CHECK(w.of(2, Msg::Pose).empty());  // never back to its sender
    CHECK(w.of(3, Msg::Pose).empty());
    for (int i = 0; i < 30; ++i) w.send(2, pose(0, static_cast<int8_t>(i), 0), 200);
    CHECK(w.of(1, Msg::Pose).size() == static_cast<size_t>(kMaxPosesPerSecond));
    w.send(2, pose(0, 10, 0), 1200);  // a second later: again
    CHECK(w.of(1, Msg::Pose).size() == static_cast<size_t>(kMaxPosesPerSecond) + 1u);
    CHECK(w.closed.empty());
    // Malformed: the game is put out.
    std::vector<uint8_t> bad = pose(0, 0, 0);
    bad.pop_back();
    w.send(2, bad, 1300);
    CHECK(!w.closed.empty());
}

TEST_CASE("coop net (2.163): COMPANION — each seat's companion in the LOBBY, bounded, one a second, never once started") {
    const std::string h(64, 'a');
    Wire w;
    w.relay.setLevel("sylvanox_01", h, "Test");
    w.relay.connected(1, 10);
    w.relay.connected(2, 10);
    w.send(1, hello(255, "Nova"), 10);
    w.send(2, hello(255, "Lyra"), 10);
    const auto welcome = w.of(2, Msg::Welcome);
    CHECK(!welcome.empty());
    if (!welcome.empty() && welcome.back().size() >= 4u) CHECK((welcome.back()[3] & kFeatureCompanion) != 0);
    if (!welcome.empty() && welcome.back().size() >= 4u) CHECK((welcome.back()[3] & kFeatureEventCompanion) != 0);  // 2.168
    const auto seatOf = [&](int seat) {
        const Json j = Json::parse(w.relay.lobbyJson());
        for (const auto& s : j.value("seats", Json::array()))
            if (s.value("seat", -1) == seat) return s;
        return Json::object();
    };
    w.send(1, companion(6, 5, 2, 12), 100);
    CHECK(seatOf(0).contains("companion"));
    const CompanionLook a = companionFromLobby(seatOf(0));
    CHECK(a.species == 6);
    CHECK(a.stage == 5);
    CHECK(a.colour == 2);
    CHECK(a.stars == 12);
    CHECK(!companionFromLobby(seatOf(1)).shown());
    w.send(1, companion(1, 1, 0, 0), 500);  // within the second: kept as it was
    CHECK(companionFromLobby(seatOf(0)).species == 6);
    w.send(1, companion(kCompanionNone, 0, 0, 0), 1200);  // none any more (hidden)
    CHECK(!seatOf(0).contains("companion"));
    // 2.168: the mirage (an event's companion) is taken.
    w.send(2, companion(8, 2, 0, 0), 1250);
    CHECK(companionFromLobby(seatOf(1)).species == 8);
    // A lobby's word never trusted: out of bounds or malformed, none.
    CHECK(!companionFromLobby(Json{{"companion", {9, 1, 0, 0}}}).shown());
    CHECK(!companionFromLobby(Json{{"companion", {1, 1, 0, 10000}}}).shown());
    CHECK(!companionFromLobby(Json{{"companion", {1, 1, 0}}}).shown());
    CHECK(!companionFromLobby(Json{{"companion", "x"}}).shown());
    CHECK(companionFromLobby(Json{{"companion", {7, 3, 15, 9999}}}).shown());
    CHECK(w.closed.empty());
    // Out of bounds: the game is put out.
    w.send(2, companion(1, 9, 0, 0), 1300);
    CHECK(!w.closed.empty());
}

namespace {
/// 2.168: a relay that only says WELCOME (its features), keeping what the game sends it.
class WelcomeOnly : public CoopTransport {
public:
    explicit WelcomeOnly(uint8_t features) : features_(features) {}
    bool connect(std::string&) override { return true; }
    bool send(const std::vector<uint8_t>& m) override {
        std::lock_guard<std::mutex> lock(mutex_);
        sent_.push_back(m);
        return true;
    }
    bool receive(std::deque<std::vector<uint8_t>>& out, int waitMs) override {
        if (!given_) out.push_back(welcome(0, features_));
        else std::this_thread::sleep_for(std::chrono::milliseconds(waitMs));
        given_ = true;
        return true;
    }
    void close() override {}
    /// The species of the COMPANION sent, -1 while none was.
    int companionSent() {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& m : sent_)
            if (m.size() >= 2u && m[0] == static_cast<uint8_t>(Msg::Companion)) return m[1];
        return -1;
    }

private:
    std::mutex mutex_;
    std::vector<std::vector<uint8_t>> sent_;
    uint8_t features_;
    bool given_ = false;
};

int companionSentTo(uint8_t features, uint8_t species) {
    auto t = std::make_unique<WelcomeOnly>(features);
    WelcomeOnly* relay = t.get();
    NetCoopLink link(std::move(t), "Nova");
    CompanionLook look;
    look.species = species;
    look.stage = 3;
    link.setCompanion(look);
    link.start();
    int sent = -1;
    for (int i = 0; i < 600 && sent < 0; ++i) {
        link.update(1.0f / 120.0f);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        sent = relay->companionSent();
    }
    link.close();
    return sent;
}
}  // namespace

TEST_CASE("coop net (2.168): an event's companion only to a relay that takes it, none to an older one") {
    CHECK(companionSentTo(kFeatureCompanion | kFeatureEventCompanion, 8) == 8);
    CHECK(companionSentTo(kFeatureCompanion, 8) == kCompanionNone);  // a relay of 2.163 to 2.166 would drop the game
    CHECK(companionSentTo(kFeatureCompanion, 6) == 6);               // a planet's: as before
}

TEST_CASE("coop lobby (2.146): Nova in the lobby — a jump, a double jump, the card's top, crouching, POSE sent sparingly") {
    LobbyNova n;
    n.control(0.0f, true, false, false);
    CHECK(n.airborne());
    for (int i = 0; i < 10; ++i) n.update(0.01f, 5.0f);
    n.control(0.0f, true, false, false);
    CHECK(n.jumps() == 2);
    CHECK(std::string(n.clip()) == "double_jump");
    n.control(0.0f, true, false, false);  // no third jump
    CHECK(n.jumps() == 2);
    for (int i = 0; i < 400; ++i) n.update(0.01f, 5.0f);
    CHECK(!n.airborne());
    CHECK(n.y == 0.0f);
    // The card's top: never past it.
    n.control(0.0f, true, false, false);
    float top = 0.0f;
    for (int i = 0; i < 200; ++i) {
        n.update(0.01f, 0.2f);
        top = std::max(top, n.y);
    }
    CHECK(top <= 0.2f + 1e-5f);
    // Walking stops at the platform's edge; crouching stops it.
    for (int i = 0; i < 100; ++i) {
        n.control(1.0f, false, false, false);
        n.update(0.05f, 1.0f);
    }
    CHECK(n.x == 1.0f);
    CHECK(!n.left);
    n.control(-1.0f, false, true, false);
    n.update(0.1f, 1.0f);
    CHECK(n.crouched);
    CHECK(n.x == 1.0f);
    CHECK(std::string(n.clip()) == "crouch");
    // A turn on itself, over in kSpinTime.
    n.control(0.0f, false, false, true);
    CHECK(n.spinning());
    for (int i = 0; i < 100; ++i) n.update(0.01f, 1.0f);
    CHECK(!n.spinning());
    // POSE: an event at once, a move at most every kSendEvery, nothing when nothing changed.
    LobbyNova m;
    uint8_t flags = 0, event = 0;
    int8_t px = 0;
    CHECK(!m.poseToSend(0.0f, flags, px, event));
    m.control(0.0f, true, false, false);
    CHECK(m.poseToSend(0.01f, flags, px, event));
    CHECK(event == kPoseJump);
    CHECK(!m.poseToSend(0.02f, flags, px, event));
    m.control(1.0f, false, false, false);
    m.update(0.1f, 1.0f);
    CHECK(!m.poseToSend(0.05f, flags, px, event));  // too soon after the jump
    CHECK(m.poseToSend(0.2f, flags, px, event));
    CHECK(px > 0);
    // Another player's Nova walks to where its player put it (a bad x is held in the platform).
    LobbyNova o;
    o.remote(kPoseLeft, -100, kPoseSpin);
    CHECK(o.left);
    CHECK(o.spinning());
    for (int i = 0; i < 300; ++i) o.update(0.01f, 1.0f);
    CHECK(o.x == -1.0f);
    o.remote(0, static_cast<int8_t>(-128), 0);
    for (int i = 0; i < 300; ++i) o.update(0.01f, 1.0f);
    CHECK(o.x >= -1.0f);
}
