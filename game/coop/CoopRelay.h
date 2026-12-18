#pragma once

// 2.62: the relay of a team on the local network (docs/COOP.md § 4): one PC of the team runs it
// (LanHost) and every game, its own included, connects to it. The same rules as the online
// relay (server/src/coop.ts, CoopRoom): it orders the inputs, gives each step's team frame to
// everyone, and decides alone, for everyone, that an absent player's frames are standby frames.
// Pure logic: the transport (sockets) and the clock are given by its owner.

#include <cstdint>
#include <array>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "game/coop/CoopProtocol.h"

namespace cosmic {

class CoopRelay {
public:
    /// `send(conn, bytes)`: a message to one connection.
    using Send = std::function<void(int conn, const std::vector<uint8_t>& bytes)>;
    using Close = std::function<void(int conn)>;

    CoopRelay(Send send, Close close) : send_(std::move(send)), close_(std::move(close)) {}

    /// The level the host chose (lobby): its id, its fingerprint, its name; 2.63.5: its source
    /// ("campaign" or "community") and its published version (community).
    void setLevel(const std::string& id, const std::string& hash, const std::string& title, const std::string& source = "campaign",
                  int version = 0);
    /// 2.63.5: the package of a community level (kMaxPackage at most; null: none kept on this
    /// PC), sent part by part, in the lobby, to a game that does not have the level (PACKAGE_ASK).
    void setPackage(std::shared_ptr<const std::vector<uint8_t>> bytes);
    /// 2.65: a raid instance (docs/RAIDS.md): 8 seats; any seat starts it (one player is
    /// enough); a seat nobody holds is vacant (InputFrame::Vacant frames) and a player may take
    /// it while the game runs (catch-up, then REJOIN); a seat absent for 60 s becomes vacant.
    void setRaid(bool on) { raid_ = on; }
    bool raid() const { return raid_; }
    /// 2.65 (raids): the branch's state (objectives done). Once started, it applies from the
    /// first step not given yet, for everyone (RAID_STATE), and is kept for the catch-ups.
    void setRaidState(uint32_t mask);
    /// 2.74 (phase 6): the shared state of the Cœur d'Asterion (raid::HeartShared packed): from then on
    /// every RAID_STATE carries it, applied from the first step not given yet, kept for the catch-ups.
    void setRaidHeart(uint32_t heart);
    void connected(int conn, uint32_t nowMs);
    void disconnected(int conn, uint32_t nowMs);
    void received(int conn, const uint8_t* data, size_t size, uint32_t nowMs);
    /// Silences, broadcast of the steps completed (call often, e.g. every 4 ms).
    void poll(uint32_t nowMs);

    bool started() const { return started_; }
    uint32_t nextTick() const { return next_; }
    int players() const { return players_; }
    int seatOf(int conn) const;
    bool absent(int seat) const { return seat >= 0 && seat < kSeats && seats_[seat].absent; }
    /// 2.131: the attempt this relay plays (a new one at each « Rejouer » of the whole team).
    const std::string& attempt() const { return attempt_; }
    bool vacant(int seat) const { return seat >= 0 && seat < kSeats && seats_[seat].vacant; }
    /// 2.144: a seat whose away player the team's steps wait for (HOLD), and one settled (no return).
    bool held(int seat) const { return seat >= 0 && seat < kSeats && seats_[seat].held; }
    bool settled(int seat) const { return seat >= 0 && seat < kSeats && seats_[seat].settled; }
    /// 2.144: the attempt its GO named (a return names it).
    const std::string& attemptId() const { return attempt_; }
    /// The lobby as JSON (also what LOBBY carries).
    std::string lobbyJson() const;

    static constexpr int kSeats = coopnet::kMaxPlayers;

private:
    struct Seat {
        int conn = -1;  // -1: nobody (or disconnected)
        std::string name;
        std::string account;  // as the game said (never trusted: the ranking asks each player)
        bool ready = false;
        int rttMs = -1;
        uint32_t lastSeen = 0;
        bool absent = false;
        uint32_t absentFrom = 0;
        uint32_t rejoinAt = 0;  // 0: not rejoining
        bool vacant = false;    // 2.65 (raids): nobody holds it (Vacant frames)
        bool done = false;      // 2.131: its game ended the attempt (RESULT)
        bool again = false;     // 2.131: it asks for the same level again (AGAIN)
        bool caps = false;      // 2.144: its game shows a held game and keeps its world (CAPS)
        bool lobbyCaps = false; // 2.146: its game has its host say « Prêt », shows the countdown and POSE (CAPS)
        uint32_t posesFrom = 0; // 2.146: the second its POSE are counted in, and how many
        int poses = 0;
        std::array<int, 4> companion{coopnet::kCompanionNone, 0, 0, 0};  // 2.163: COMPANION (species none: none)
        uint32_t companionAt = 0;  // 2.163: its last COMPANION (one a second at most)
        bool held = false;      // 2.144: away, the team's steps wait for it (HOLD) until heldAt + kHoldMs
        bool settled = false;   // 2.144: its seat settled (standby frames): no return
        uint8_t holdReason = coopnet::kHoldLost;
        uint32_t heldAt = 0;
        std::deque<InputFrame> pending;  // inputs for steps next_, next_ + 1...
        std::deque<bool> have;
    };
    int maxSeats() const { return raid_ ? coopnet::kMaxPlayers : coopnet::kMaxCoopPlayers; }
    void hello(int conn, coopnet::Reader& r, uint32_t now);
    void input(int seat, coopnet::Reader& r);
    void markAbsent(int seat, uint32_t nowMs = 0, uint8_t reason = coopnet::kHoldLost);
    /// 2.144: a team room whose every game keeps its world holds the steps for an absent seat.
    bool holds() const;
    /// 2.144: the held seat settled now (standby frames from the step the game stopped at), HOLD told again.
    void settle(int seat);
    void sendHold(uint32_t nowMs);
    void resumeSeat(int conn, int seat, const coopnet::ResumeAsk& ask);
    void broadcastLobby();
    void startGame();
    /// 2.131: a new attempt for the seats held (the delay, the attempt, the first empty steps, GO).
    void launch(int held);
    /// 2.131: what AGAIN tells every seat, and the new attempt once every seat asked.
    void sendAgain();
    void rematch();
    uint8_t features() const {
        return static_cast<uint8_t>((raid_ ? 0 : coopnet::kFeatureAgain | coopnet::kFeatureLevelCheck | coopnet::kFeatureLobby |
                                                coopnet::kFeatureCompanion | coopnet::kFeatureEventCompanion) |
                                    coopnet::kFeatureResume);
    }
    /// 2.146: a seat counted ready — the host by itself unless its game says « Prêt » (kCapsLobby); every seat of a raid.
    bool counted(int seat) const { return seats_[seat].ready || (seat == 0 && !seats_[seat].lobbyCaps) || raid_; }
    /// 2.146: every seat ready (two at least) and the host's game says « Prêt »: the start in kCountdownMs (poll), else none.
    void armCountdown();
    void sendHistory(int conn);
    void flush();
    void drop(int conn);
    void sendAll(const std::vector<uint8_t>& bytes);

    Send send_;
    Close close_;
    Seat seats_[kSeats];
    std::vector<int> waiting_;  // connections before their HELLO
    std::string level_, hash_, title_, source_ = "campaign";
    int version_ = 0;
    std::shared_ptr<const std::vector<uint8_t>> package_;
    std::array<uint8_t, 32> packageSha_{};
    bool started_ = false;
    int players_ = 0;
    int delay_ = 3;
    uint64_t seed_ = 0;
    std::string attempt_;
    uint32_t next_ = 0;
    std::vector<InputFrame> history_;  // every step given, players frames each
    uint32_t flushed_ = 0;             // steps already sent
    uint32_t now_ = 0;                 // 2.144: the last clock given (poll, received)
    bool counting_ = false;            // 2.146: the room starts by itself at countdownAt_ (every seat ready)
    uint32_t countdownAt_ = 0;
    bool raid_ = false;
    uint32_t raidMask_ = 0;
    struct RaidStateEntry {
        uint32_t tick = 0, mask = 0, heart = 0;
        bool withHeart = false;
    };
    std::vector<RaidStateEntry> raidStates_;  // in order
    uint32_t raidHeart_ = 0;  // 2.72
    bool raidHeartOn_ = false;
    std::vector<uint8_t> raidStateMsg(const RaidStateEntry& e) const;
    void pushRaidState();
};

}  // namespace cosmic
