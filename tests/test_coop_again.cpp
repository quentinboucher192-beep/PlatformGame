// 2.131 (docs/COOP.md « Rejouer ensemble »): « Rejouer » at the end of a team's attempt, online and on the local
// network. Every player asking (AGAIN, after its RESULT) makes the relay start the same level again for the same seats
// — a new attempt, its steps from the first —, without a lobby nor a new room; cancelled, it waits no more; a player
// who leaves is told to the others (their « Rejouer » cannot be answered). The relay of the local network (the same
// rules as the online room, server/test/coop.test.ts), then the games' links over it (NetCoopLink: the new GO).

#include <chrono>
#include <deque>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

#include "game/coop/CoopProtocol.h"
#include "game/coop/CoopRelay.h"
#include "game/coop/CoopTransport.h"
#include "game/coop/NetCoopLink.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "tests/TestFramework.h"

using namespace cosmic;
using namespace cosmic::coopnet;

namespace {

/// What each connection received, message by message (the relay's pure logic, as test_coop_net.cpp drives it).
struct Wire {
    std::map<int, std::vector<std::vector<uint8_t>>> got;
    std::vector<int> closed;
    CoopRelay relay{[this](int c, const std::vector<uint8_t>& b) { got[c].push_back(b); }, [this](int c) { closed.push_back(c); }};

    void send(int conn, const std::vector<uint8_t>& m) { relay.received(conn, m.data(), m.size(), 0); }
    std::vector<std::vector<uint8_t>> of(int conn, Msg t) {
        std::vector<std::vector<uint8_t>> out;
        for (const auto& m : got[conn])
            if (!m.empty() && m[0] == static_cast<uint8_t>(t)) out.push_back(m);
        return out;
    }
    /// The last AGAIN a connection received: players, asked, gone.
    std::vector<uint8_t> againState(int conn) {
        const auto a = of(conn, Msg::Again);
        return a.empty() ? std::vector<uint8_t>{} : std::vector<uint8_t>(a.back().begin() + 1, a.back().end());
    }
    static std::string attemptOf(const std::vector<uint8_t>& go) {
        Reader r{go.data() + 1, go.data() + go.size()};
        r.u64();
        r.u8();
        r.u8();
        r.str(64);
        r.str(64);
        return r.str(64);
    }
    /// Two players seated and started, `steps` steps played after the empty ones.
    uint8_t startPair(int steps) {
        relay.setLevel("sylvanox_01", std::string(64, 'a'), "Test");
        relay.connected(1, 0);
        relay.connected(2, 0);
        send(1, hello(255, "Nova"));
        send(2, hello(255, "Lyra"));
        send(2, ready(true));
        send(1, start(2));
        const uint8_t delay = of(1, Msg::Go).at(0)[10];
        std::vector<InputFrame> none(static_cast<size_t>(steps), InputFrame{});
        send(1, input(delay, none.data(), none.size()));
        send(2, input(delay, none.data(), none.size()));
        return delay;
    }
};

}  // namespace

TEST_CASE("coop again: the local network's relay starts the same level again once every player asked, after the end") {
    Wire w;
    const uint8_t delay = w.startPair(6);
    CHECK(w.relay.nextTick() == delay + 6u);
    // A team's relay says it can (WELCOME's features).
    const auto welcome = w.of(1, Msg::Welcome).back();
    CHECK(welcome.size() == 4);
    CHECK((welcome[3] & kFeatureAgain) != 0);
    const std::string first = w.relay.attempt();
    // Before its game reported the end, a « Rejouer » is not believed (ignored, the connection kept).
    w.send(2, again(true));
    CHECK(w.of(1, Msg::Again).empty());
    // RESULT: before 2.131 this relay closed the connection of every game at its end; now it notes it.
    w.send(1, result(delay + 6));
    w.send(2, result(delay + 6));
    CHECK(w.closed.empty());
    CHECK(w.relay.seatOf(1) == 0);
    CHECK((w.againState(2) == std::vector<uint8_t>{2, 0, 0}));
    // Nova asks, cancels, asks again: Lyra sees each; nothing starts while she has not asked.
    w.send(1, again(true));
    CHECK((w.againState(2) == std::vector<uint8_t>{2, 1, 0}));
    w.send(1, again(false));
    CHECK((w.againState(2) == std::vector<uint8_t>{2, 0, 0}));
    w.send(2, again(true));
    CHECK(w.of(1, Msg::Go).size() == 1);
    w.send(1, again(true));
    // Both asked: a new attempt of the same level for the same seats, its steps from the first.
    const auto gos = w.of(1, Msg::Go);
    CHECK(gos.size() == 2);
    CHECK(w.of(2, Msg::Go).size() == 2);
    CHECK(gos[1][9] == 2);
    CHECK(Wire::attemptOf(gos[1]) == w.relay.attempt());
    CHECK(w.relay.attempt() != first);
    const uint8_t delay2 = gos[1][10];
    CHECK(w.relay.nextTick() == delay2);
    const auto frames = w.of(1, Msg::Frames);
    Reader r{frames.back().data() + 1, frames.back().data() + frames.back().size()};
    CHECK(r.u32() == 0u);  // the empty steps of the new attempt
    // It plays: the inputs of the new attempt from its own step `delay2`.
    std::vector<InputFrame> two(2, InputFrame{});
    w.send(1, input(delay2, two.data(), two.size()));
    w.send(2, input(delay2, two.data(), two.size()));
    CHECK(w.relay.nextTick() == delay2 + 2u);
    // Its end, then Lyra asks and leaves the room: Nova sees her gone (her request with her), the team cannot start.
    w.send(1, result(delay2 + 2));
    w.send(2, result(delay2 + 2));
    w.send(2, again(true));
    CHECK((w.againState(1) == std::vector<uint8_t>{2, 2, 0}));
    w.send(2, leave());
    CHECK((w.againState(1) == std::vector<uint8_t>{2, 0, 2}));
    w.send(1, again(true));
    CHECK(w.of(1, Msg::Go).size() == 2);
}

TEST_CASE("coop again: never trusted — a malformed AGAIN, one in the lobby or in a raid closes the connection") {
    {
        Wire w;
        const uint8_t delay = w.startPair(2);
        w.send(2, result(delay + 2));
        std::vector<uint8_t> bad = again(true);
        bad[1] = 2;  // neither on nor off
        w.send(2, bad);
        CHECK(w.closed.size() == 1);
    }
    {
        Wire w;
        const uint8_t delay = w.startPair(2);
        w.send(1, result(delay + 3));  // more steps than the relay gave
        CHECK(w.closed.size() == 1);
    }
    {
        Wire w;
        w.relay.setLevel("sylvanox_01", std::string(64, 'a'), "Test");
        w.relay.connected(1, 0);
        w.send(1, hello(255, "Nova"));
        w.send(1, again(true));  // its game has not started
        CHECK(w.closed.size() == 1);
    }
    {
        Wire w;
        w.relay.setRaid(true);
        w.relay.setLevel("raid_branch", std::string(64, 'b'), "Raid");
        w.relay.connected(1, 0);
        w.send(1, hello(255, "Nova"));
        // A raid's relay: no « Rejouer » (2.144: its features byte says only kFeatureResume, the return with the world kept).
        CHECK(w.of(1, Msg::Welcome).back().size() == 4);
        CHECK((w.of(1, Msg::Welcome).back()[3] & coopnet::kFeatureAgain) == 0);
        CHECK((w.of(1, Msg::Welcome).back()[3] & coopnet::kFeatureResume) != 0);
        w.send(1, start(1));
        CHECK(w.relay.started());
        const uint8_t delay = w.of(1, Msg::Go).at(0)[10];
        InputFrame f;
        w.send(1, input(delay, &f, 1));
        w.send(1, result(delay + 1));
        w.send(1, again(true));
        CHECK(w.closed.size() == 1);
    }
}

namespace {

/// The local network's relay in this process: each game's link talks to it as through its socket.
struct Hub {
    std::mutex m;
    std::map<int, std::deque<std::vector<uint8_t>>> boxes;
    uint32_t nowMs = 0;  // 2.146.1: the relay's clock (its silences), under m
    CoopRelay relay{[this](int c, const std::vector<uint8_t>& b) { boxes[c].push_back(b); }, [](int) {}};
};

class HubTransport : public CoopTransport {
public:
    HubTransport(Hub& hub, int conn) : hub_(hub), conn_(conn) {}
    bool connect(std::string&) override {
        std::lock_guard<std::mutex> lock(hub_.m);
        hub_.relay.connected(conn_, hub_.nowMs);
        return true;
    }
    bool send(const std::vector<uint8_t>& msg) override {
        std::lock_guard<std::mutex> lock(hub_.m);
        if (!closed_) hub_.relay.received(conn_, msg.data(), msg.size(), hub_.nowMs);
        return true;
    }
    bool receive(std::deque<std::vector<uint8_t>>& out, int waitMs) override {
        {
            std::lock_guard<std::mutex> lock(hub_.m);
            auto& box = hub_.boxes[conn_];
            for (auto& b : box) out.push_back(std::move(b));
            box.clear();
        }
        if (out.empty()) std::this_thread::sleep_for(std::chrono::milliseconds(waitMs));
        return true;
    }
    void close() override {
        std::lock_guard<std::mutex> lock(hub_.m);
        if (!closed_) hub_.relay.disconnected(conn_, hub_.nowMs);
        closed_ = true;
    }

private:
    Hub& hub_;
    int conn_;
    bool closed_ = false;
};

/// Updates the links (as their screens do each frame) until `done` or 3 s.
template <class F>
bool pumpAll(std::vector<NetCoopLink*> links, F done) {
    for (int i = 0; i < 600; ++i) {
        for (NetCoopLink* l : links) l->update(1.0f / 120.0f);
        if (done()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
}

/// Each game plays `steps` empty steps from its first (as its screen pushes its inputs).
void play(NetCoopLink& link, int steps) {
    const uint32_t from = static_cast<uint32_t>(link.inputDelay());
    for (int t = 0; t < steps; ++t) link.pushLocal(from + static_cast<uint32_t>(t), {{link.seat(), InputFrame{}}});
}

}  // namespace

TEST_CASE("coop again: the games' links take the new attempt (GO again): its steps from the first, nothing of the last") {
    Hub hub;
    {
        std::lock_guard<std::mutex> lock(hub.m);
        hub.relay.setLevel("sylvanox_01", std::string(64, 'a'), "Test");
    }
    NetCoopLink nova(std::make_unique<HubTransport>(hub, 1), "Nova");
    nova.start();
    CHECK(pumpAll({&nova}, [&] { return nova.connected(); }));
    NetCoopLink lyra(std::make_unique<HubTransport>(hub, 2), "Lyra");
    lyra.start();
    CHECK(pumpAll({&nova, &lyra}, [&] { return lyra.connected() && lyra.seat() == 1; }));
    CHECK(nova.againSupported());
    CHECK(lyra.againSupported());
    // 2.146 (docs/COOP.md § 18): the host's game says « Prêt » too (its relay no longer counts it ready by itself);
    // everyone ready, its START is taken at once (else the room would start by itself after its countdown).
    nova.setReady(true);
    lyra.setReady(true);
    auto bothReady = [&] {
        if (!nova.lobby().is_object()) return false;
        int ready = 0;
        for (const auto& s : nova.lobby().value("seats", Json::array()))
            if (s.value("ready", false)) ++ready;
        return ready == 2;
    };
    CHECK(pumpAll({&nova, &lyra}, bothReady));
    nova.startGame(2);
    CHECK(pumpAll({&nova, &lyra}, [&] { return nova.go().has_value() && lyra.go().has_value(); }));
    const std::string first = nova.go()->attempt;
    play(nova, 8);
    play(lyra, 8);
    const uint32_t end = static_cast<uint32_t>(nova.inputDelay()) + 8u;
    CHECK(pumpAll({&nova, &lyra}, [&] { return nova.available() >= end && lyra.available() >= end; }));
    // The attempt ends on both computers: each reports it, then asks for the same level again.
    nova.result(end);
    lyra.result(end);
    CHECK(pumpAll({&nova, &lyra}, [&] { return nova.again().known && lyra.again().known; }));
    CoopRestart next;
    CHECK(!nova.takeRestart(next));
    nova.askAgain(true);
    CHECK(pumpAll({&nova, &lyra}, [&] { return lyra.again().askedBy(0); }));
    CHECK(!lyra.again().askedBy(1));
    lyra.askAgain(true);
    CHECK(pumpAll({&nova, &lyra}, [&] { return nova.takeRestart(next); }));
    CoopRestart other;
    CHECK(pumpAll({&nova, &lyra}, [&] { return lyra.takeRestart(other); }));
    CHECK(!next.attemptId.empty());
    CHECK(next.attemptId != first);
    CHECK(other.attemptId == next.attemptId);
    CHECK(next.seed == levelSeed("sylvanox_01"));
    CHECK(next.inputDelay == nova.inputDelay());
    CHECK(!nova.joinedLate());
    // Only the new attempt's steps: the empty ones, then each game's inputs from its own first step.
    CHECK(pumpAll({&nova, &lyra}, [&] { return nova.available() == static_cast<uint32_t>(next.inputDelay); }));
    CHECK(!nova.again().known);  // nothing of the last « Rejouer »
    play(nova, 3);
    play(lyra, 3);
    CHECK(pumpAll({&nova, &lyra}, [&] { return nova.available() == static_cast<uint32_t>(next.inputDelay) + 3u; }));
    std::vector<InputFrame> team;
    CHECK(nova.frameFor(0, team));
    CHECK(team.size() == 2);
    // Lyra leaves the room (« Quitter le salon »): Nova's screen sees her gone.
    lyra.result(static_cast<uint32_t>(next.inputDelay) + 3u);
    nova.result(static_cast<uint32_t>(next.inputDelay) + 3u);
    lyra.close();
    CHECK(pumpAll({&nova}, [&] { return nova.again().goneSeat(1); }));
    nova.close();
}

TEST_CASE("coop net (2.146.1): a screen frozen 4 s in the lobby keeps its seat — the link's thread says it is still there") {
    // The report of the 12/12: « La connexion au relais est perdue » in the lobby of the local network. The relay forgets
    // a seat silent for kSilenceMs (3 s); the PINGs came from the screen only (NetCoopLink::update), and a screen frozen
    // longer (a long frame, the window dragged on Windows) lost its seat, the host's too.
    Hub hub;
    {
        std::lock_guard<std::mutex> lock(hub.m);
        hub.relay.setLevel("sylvanox_01", std::string(64, 'a'), "Test");
    }
    NetCoopLink nova(std::make_unique<HubTransport>(hub, 1), "Nova");
    nova.start();
    CHECK(pumpAll({&nova}, [&] { return nova.connected(); }));  // the host first: Lyra's thread never takes seat 0
    NetCoopLink lyra(std::make_unique<HubTransport>(hub, 2), "Lyra");
    lyra.start();
    CHECK(pumpAll({&nova, &lyra}, [&] { return nova.connected() && lyra.connected() && lyra.seat() == 1; }));
    auto seats = [&] { return nova.lobby().is_object() ? nova.lobby().value("seats", Json::array()).size() : size_t{0}; };
    CHECK(pumpAll({&nova, &lyra}, [&] { return seats() == 2; }));
    // Lyra's screen frozen 4 s (no update()), the relay's clock running and its silences checked (LanHost, each loop).
    const auto t0 = std::chrono::steady_clock::now();
    auto elapsed = [&] {
        return static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
    };
    while (elapsed() < 4000) {
        nova.update(1.0f / 120.0f);
        {
            std::lock_guard<std::mutex> lock(hub.m);
            hub.nowMs = 1 + elapsed();
            hub.relay.poll(hub.nowMs);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    for (int i = 0; i < 20; ++i) {
        nova.update(1.0f / 120.0f);
        lyra.update(1.0f / 120.0f);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    CHECK(seats() == 2);  // still in the room for the host
    CHECK(lyra.connected());
    CHECK(lyra.seat() == 1);
    CHECK(lyra.error().empty());
    // The thread's PINGs (clock 0) are no round trip: none of 4 s told.
    CHECK(lyra.pingMs(1) < 1000);
}
