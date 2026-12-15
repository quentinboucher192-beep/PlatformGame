#pragma once

// 2.62: a game of a team on the network (docs/COOP.md § 4): the connection to the relay (the
// online room or a PC of the local network), its lobby, then the lockstep. A thread of its
// own reads and writes the socket; the game takes what came in update() (main thread). The
// team frames are kept for the whole game (a game that comes back plays them again).

#include <atomic>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "engine/core/Json.h"
#include "game/coop/CoopLink.h"
#include "game/coop/CoopProtocol.h"
#include "game/coop/CoopTransport.h"

namespace cosmic {

class NetCoopLink : public CoopLink {
public:
    /// `wantedSeat`: the seat to come back to (255: any). `rejoining`: a game that left.
    NetCoopLink(std::unique_ptr<CoopTransport> transport, std::string name, uint8_t wantedSeat = 255, std::string account = {});
    ~NetCoopLink() override;

    /// 2.144: this game kept its world (a lost link, « Quitter » in a team's game): it asks for the steps from `ask.from`
    /// only (never the whole history). Before start(); sent only to a relay that said kFeatureResume on the last link.
    void setResume(const coopnet::ResumeAsk& ask) { resumeAsk_ = ask; }
    void start();
    void close();
    /// Something that must live as long as the connection (the relay of this PC, LanHost).
    void keepAlive(std::shared_ptr<void> p) { keep_ = std::move(p); }

    // ------------------------------------------------------------- lobby
    bool connecting() const { return !connected_ && error_.empty(); }
    bool connected() const { return connected_; }
    const std::string& error() const { return error_; }
    int seat() const { return seat_; }
    /// 2.75 (raids): the seat a relay gives a socket that only watches (a spectator: its group was
    /// wiped, or it watches another group of its branch): seat() is -1, it never sends an input.
    static constexpr uint8_t kWatcherSeat = 0xFE;
    bool watcher() const { return watcher_; }
    /// What the relay says of the lobby (seats, level, ready), null before it said anything.
    const Json& lobby() const { return lobby_; }
    /// 2.145: `hash` — the fingerprint of the level this game is ready for (sent to a relay that checks it only,
    /// kFeatureLevelCheck: a READY for a level the room left meanwhile keeps the seat not ready).
    void setReady(bool on, const std::string& hash = {});
    /// The host starts the game (everybody ready). 2.145: `hash` — the level the host sees (a relay that checks it
    /// starts nothing when the room's level is another one).
    void startGame(int players, const std::string& hash = {});
    /// 2.145: the relay checks the level of READY and START (kFeatureLevelCheck).
    bool levelCheckSupported() const { return levelCheckSupported_; }
    /// 2.146 (kFeatureLobby): the host says « Prêt » too, the room starts by itself once everyone is, the Novas move.
    bool lobbySupported() const { return lobbySupported_; }
    /// 2.146: how many LOBBY messages came (a new one: its countdown read again, a « Prêt » seen).
    uint64_t lobbyRevision() const { return lobbyRevision_; }
    /// 2.146: this player's Nova in the lobby (a relay that said kFeatureLobby, before the start; display only).
    void sendPose(uint8_t flags, int8_t x, uint8_t event);
    /// 2.163: this player's companion, told to a relay that said kFeatureCompanion right after WELCOME (set before start()).
    void setCompanion(const CompanionLook& look) { companion_ = look; }
    /// 2.146: the other seats' Nova as the relay gave them since the last call (never trusted: bounded where shown).
    struct Pose {
        int seat = 0;
        uint8_t flags = 0;
        int8_t x = 0;
        uint8_t event = 0;
    };
    std::vector<Pose> takePoses();
    /// 2.63.5 (local network): asks the PC that hosts for its community level's package, part
    /// after part (each part asks the next one); package() tells how far it went.
    void requestPackage();
    const coopnet::PackageReceiver& package() const { return package_; }
    bool receivingPackage() const { return askingPackage_; }
    std::vector<uint8_t> takePackage() { return package_.take(); }
    /// The game started (GO came): what it plays.
    const std::optional<coopnet::GoInfo>& go() const { return go_; }
    /// This game joined a game already started: it plays the steps given so far again first.
    bool joinedLate() const override { return joinedLate_; }
    /// 2.144: the relay keeps the steps for a game that kept its world (RESUME from a step), holds a team's game while a
    /// seat is away and settles it (kFeatureResume); a test's relay relaunches it (kFeatureRelaunch).
    bool resumeSupported() const { return resumeSupported_; }
    bool relaunchSupported() const { return relaunchSupported_; }
    /// 2.144: the relay answered this link's resume: its frames start at resumedFrom() (the kept world's step), never 0.
    bool resumed() const { return resumed_; }
    uint32_t resumedFrom() const { return base_; }
    /// 2.144: a test's invited player come after its start: no seat, no history, the next launch waited for.
    bool waitingLaunch() const { return waitingLaunch_; }
    /// 2.144 (HOLD): the seats the team's steps wait for, and when it was said (SDL ms): their countdown goes on here.
    const std::vector<coopnet::HoldSeat>& holds() const { return holds_; }
    uint32_t holdsAt() const { return holdsAt_; }
    /// The seconds left before the relay settles `seat` (-1: not held).
    int holdSecondsLeft(int seat) const;
    /// 2.144: « Continuer sans lui »: the held seat settled by the relay at once (the same step on every computer).
    void settle(int seat);
    /// 2.144: a test's administrator relaunches it from step 0 (the waiting players seated).
    void relaunch();

    // --------------------------------------------------------------- game
    void pushLocal(uint32_t tick, const std::vector<std::pair<int, InputFrame>>& frames) override;
    bool frameFor(uint32_t tick, std::vector<InputFrame>& out) override;
    int inputDelay() const override { return go_ ? go_->delay : 0; }
    std::string waitingFor() const override;
    int pingMs(int seat) const override;
    void update(float dt) override;
    std::string endReason() const override { return endReason_; }
    /// 2.74: the link died while connected (no END from the relay): a raid instance connects again.
    bool connectionLost() const { return lost_; }
    uint32_t available() const override;
    /// 2.142 (docs/RAIDS.md §15, « Retour sans attente ni rembobinage »): every step the relay had given when this game came is
    /// here (its history). The relay sends it right after GO in batches of kMaxBatch steps but the last (CoopProtocol.h,
    /// Frames): the first batch taken that is not full ends it. A relay silent for kHistoryQuietMs after a batch taken ends
    /// it too (a history of a whole number of batches while nobody plays). Read by the catch-up's thread.
    bool historyComplete() const { return historyComplete_.load(); }
    static constexpr uint32_t kHistoryQuietMs = 1500;
    /// 2.146.1: the lobby's seat kept by the link's thread after this long without anything sent (the relay forgets a
    /// seat silent for coopnet::kSilenceMs), for a screen frozen at most kKeepAliveMaxMs (then the seat goes, as before).
    static constexpr uint32_t kKeepAliveMs = 1000;
    static constexpr uint32_t kKeepAliveMaxMs = 20000;
    /// 2.142: steps arriving faster than a game plays them (the steps given while the history came, still on their way
    /// over a slow link): this game is still behind the relay, by more than the steps it has.
    bool draining() const { return draining_.load(); }
    /// 2.142: the history here and nothing more behind it: what comes now is the game as it is played.
    bool settled() const { return historyComplete() && !draining(); }
    /// 2.142: draining(), measured: more than kMaxSteps steps came in the last kWindowMs (1.5 times the pace of the game:
    /// a relay never gives more, but a backlog does). The rule of NetCoopLink and of the tests' model (test_raid_net).
    class Backlog {
    public:
        static constexpr uint32_t kWindowMs = 500;
        static constexpr uint32_t kMaxSteps = 90;
        void sample(uint32_t ms, uint32_t available) {
            samples_.emplace_back(ms, available);
            while (samples_.size() > 1 && ms - samples_.front().first > kWindowMs) samples_.pop_front();
            draining_ = available - samples_.front().second > kMaxSteps;
        }
        bool draining() const { return draining_; }
        void reset() {
            samples_.clear();
            draining_ = false;
        }

    private:
        std::deque<std::pair<uint32_t, uint32_t>> samples_;  // (ms, steps here)
        bool draining_ = false;
    };
    /// After the catch-up: plays again from the step the relay will give (REJOIN).
    void catchupDone(uint32_t tick) override;
    /// The step from which this game's inputs count again (0: always, or not decided yet).
    uint32_t rejoinAt() const override { return rejoinAt_; }
    bool waitingRejoin() const { return joinedLate_ && rejoinAt_ == 0; }
    /// The end of the attempt (its steps): the online relay notes the inputs played (ranking).
    void result(uint32_t ticks) override;
    uint32_t raidStateAt(uint32_t tick) const override;
    uint32_t raidHeartAt(uint32_t tick) const override;
    /// 2.80 (an administrator's test with invited players): where each relay seat's player plays at
    /// step `tick` (the last TEST_SEATS given from a step ≤ tick; nobody placed before the first one).
    coopnet::TestSeats testSeatsAt(uint32_t tick) const;
    /// 2.80: a test's order at step `tick` (packed as raid::bots::withOrder packs it; 0: none at that step), and
    /// the administrator's order sent to the relay (it gives it to every game of the test from a step).
    uint32_t testOrderAt(uint32_t tick) const;
    void sendTestOrder(uint8_t kind, uint16_t x, uint16_t y);
    /// 2.80: the reason the relay gave with END (coopnet::EndReason; -1: none yet). Removed: the
    /// administrator of a test cancelled this player's invitation.
    int endCode() const { return endCode_; }

    /// 2.95 (docs/RAIDS.md §39): the relay carries the raid's chat (its WELCOME said so; a relay before 2.95
    /// would take a chat message for a protocol error: nothing is sent to it).
    bool chatSupported() const { return chatSupported_; }
    /// A message of this player on `channel` (0 « Groupe », 1 « Raid »): the relay gives it back to everyone
    /// concerned, this game included (nothing is shown before), or says why it refused it.
    void sendChat(uint8_t channel, const std::string& text);
    /// The lines the relay gave since the last call (main thread).
    std::vector<coopnet::ChatLineMsg> takeChat();

    /// 2.131 (docs/COOP.md « Rejouer ensemble »): AGAIN, when the relay's WELCOME said it starts a team's level again.
    bool againSupported() const override { return againSupported_ && !watcher_; }
    void askAgain(bool on) override;
    CoopAgain again() const override { return again_; }
    bool takeRestart(CoopRestart& out) override;

private:
    void run();
    void post(std::vector<uint8_t> msg);
    void handle(const std::vector<uint8_t>& msg);
    void sendInputs();

    std::unique_ptr<CoopTransport> transport_;
    std::shared_ptr<void> keep_;  // destroyed after the thread (declared first)
    std::string name_;
    uint8_t wantedSeat_;
    std::string account_;
    std::thread thread_;
    std::atomic<bool> stop_{false};
    std::atomic<bool> threadDone_{false};
    std::mutex queueMutex_;
    std::deque<std::vector<uint8_t>> inbox_, outbox_;
    std::string threadError_;  // set by the thread (queueMutex_)
    // 2.146.1 (docs/COOP.md § 18): in the lobby, the link's thread keeps the seat itself (a PING when nothing went for
    // kKeepAliveMs): a screen frozen a few seconds (a long frame, the window dragged) no longer loses its seat to the
    // relay's silence (kSilenceMs). Never in a game, never once the screen has not looked for kKeepAliveMaxMs.
    std::atomic<bool> keepAlive_{false};
    std::atomic<uint32_t> updatedAt_{0};   // SDL ticks of the screen's last update()
    std::atomic<int> sharedRtt_{-1};       // rttMs_, for the thread's PING

    bool connected_ = false;
    std::string error_, endReason_;
    int seat_ = -1;
    bool watcher_ = false;  // 2.75
    Json lobby_;
    std::optional<coopnet::GoInfo> go_;
    bool joinedLate_ = false;
    bool sawLobby_ = false;
    bool lost_ = false;  // 2.74: the link died while connected (not an END)
    coopnet::PackageReceiver package_;
    bool askingPackage_ = false;
    uint32_t rejoinAt_ = 0;
    int rttMs_ = -1;
    uint32_t lastPing_ = 0;
    // Inputs of this game not yet sent (consecutive steps from pendingFrom_).
    uint32_t pendingFrom_ = 0;
    std::vector<InputFrame> pending_;
    // Every team frame given (players frames per step); read by the catch-up thread too.
    mutable std::mutex framesMutex_;
    std::vector<InputFrame> frames_;
    uint32_t ticks_ = 0;
    std::atomic<bool> historyComplete_{false};  // 2.142: historyComplete()
    std::atomic<bool> draining_{false};         // 2.142: draining() (backlog_, main thread)
    Backlog backlog_;
    uint32_t lastBatchAt_ = 0;                  // 2.142: SDL ticks of the last batch taken (main thread)
    std::vector<std::pair<uint32_t, uint32_t>> raidStates_;  // 2.65: (step, mask), in order (framesMutex_)
    std::vector<uint32_t> raidHearts_;                       // 2.72: the heart's state of each, 0 when none
    std::vector<std::pair<uint32_t, coopnet::TestSeats>> testSeats_;  // 2.80: (step, places), in order (framesMutex_)
    int endCode_ = -1;                                       // 2.80
    bool chatSupported_ = false;                             // 2.95
    bool againSupported_ = false;                            // 2.131
    CoopAgain again_;                                        // 2.131: what the relay said of « Rejouer »
    bool restart_ = false;                                   // 2.131: a new attempt started (GO again), not taken yet
    std::optional<coopnet::ResumeAsk> resumeAsk_;            // 2.144: setResume
    bool resumeSupported_ = false, relaunchSupported_ = false;
    bool levelCheckSupported_ = false;  // 2.145
    bool lobbySupported_ = false;       // 2.146
    CompanionLook companion_;           // 2.163
    uint64_t lobbyRevision_ = 0;
    std::vector<Pose> poses_;
    bool resumed_ = false, resumeInPlay_ = false, waitingLaunch_ = false;
    uint32_t base_ = 0;                                      // 2.144: the first step of frames_ (a resumed link's)
    std::vector<coopnet::HoldSeat> holds_;                   // 2.144: HOLD (main thread)
    uint32_t holdsAt_ = 0;
    std::vector<coopnet::ChatLineMsg> chat_;                 // 2.95: lines not taken yet (main thread)
    std::vector<std::pair<uint32_t, uint32_t>> testOrders_;  // 2.80: (step, order), in order (framesMutex_)
};

}  // namespace cosmic
