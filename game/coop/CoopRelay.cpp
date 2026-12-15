#include "game/coop/CoopRelay.h"

#include <algorithm>
#include <optional>

#include "engine/core/Json.h"
#include "game/gameplay/GameWorld.h"
#include "game/online/Replay.h"
#include "packaging/Sha256.h"

namespace cosmic {

using namespace coopnet;

void CoopRelay::setLevel(const std::string& id, const std::string& hash, const std::string& title, const std::string& source, int version) {
    if (started_) return;
    // 2.145: another level — nobody is ready for it yet (each seat says « Prêt » again, as in an online room since 2.140):
    // before, a guest stayed « prêt » for the level before and the host could start one the guest did not have.
    if (id != level_ || hash != hash_)
        for (auto& seat : seats_) seat.ready = false;
    level_ = id;
    hash_ = hash;
    title_ = title;
    source_ = source == "community" ? "community" : "campaign";
    version_ = version;
    broadcastLobby();
}

void CoopRelay::setPackage(std::shared_ptr<const std::vector<uint8_t>> bytes) {
    if (bytes && (bytes->empty() || bytes->size() > kMaxPackage)) bytes.reset();
    package_ = std::move(bytes);
    packageSha_ = {};
    if (package_) {
        Sha256 sha;
        sha.update(package_->data(), package_->size());
        packageSha_ = sha.finish();
    }
}

int CoopRelay::seatOf(int conn) const {
    for (int s = 0; s < kSeats; ++s)
        if (seats_[s].conn == conn && conn >= 0) return s;
    return -1;
}

void CoopRelay::connected(int conn, uint32_t /*nowMs*/) { waiting_.push_back(conn); }

void CoopRelay::disconnected(int conn, uint32_t nowMs) {
    if (nowMs != 0) now_ = nowMs;
    waiting_.erase(std::remove(waiting_.begin(), waiting_.end(), conn), waiting_.end());
    const int s = seatOf(conn);
    if (s < 0) return;
    if (started_) {
        markAbsent(s, now_, seats_[s].holdReason);
        sendAgain();  // 2.131: the others see that this player left (their « Rejouer » cannot be answered)
        flush();
        return;
    }
    // In the lobby: the place is free again, the next ones move up (seats 0 .. n-1 filled).
    for (int k = s; k + 1 < kSeats; ++k) seats_[k] = seats_[k + 1];
    seats_[kSeats - 1] = Seat{};
    for (int k = s; k < kSeats; ++k)
        if (seats_[k].conn >= 0) send_(seats_[k].conn, welcome(static_cast<uint8_t>(k), features()));
    broadcastLobby();
}

void CoopRelay::drop(int conn) {
    if (close_) close_(conn);
    disconnected(conn, 0);
}

void CoopRelay::setRaidState(uint32_t mask) {
    if (mask == raidMask_) return;
    raidMask_ = mask;
    pushRaidState();
}

void CoopRelay::setRaidHeart(uint32_t heart) {
    if (raidHeartOn_ && heart == raidHeart_) return;
    raidHeart_ = heart;
    raidHeartOn_ = true;
    pushRaidState();
}

std::vector<uint8_t> CoopRelay::raidStateMsg(const RaidStateEntry& e) const {
    return e.withHeart ? raidState(e.tick, e.mask, e.heart) : raidState(e.tick, e.mask);
}

void CoopRelay::pushRaidState() {
    if (!started_) return;
    const RaidStateEntry e{next_, raidMask_, raidHeart_, raidHeartOn_};
    raidStates_.push_back(e);
    sendAll(raidStateMsg(e));
}

bool CoopRelay::holds() const {
    if (raid_ || !started_) return false;
    for (int k = 0; k < players_; ++k)
        if (!seats_[k].vacant && !seats_[k].settled && !seats_[k].caps) return false;
    return true;
}

void CoopRelay::markAbsent(int seat, uint32_t nowMs, uint8_t reason) {
    Seat& s = seats_[seat];
    // 2.144 (docs/COOP.md « Partie suspendue »): a team room whose every game keeps its world waits for it: no step without
    // its input for kHoldMs (its inputs already here kept), then the seat is settled (standby frames from that step).
    const bool hold = !s.absent && !s.settled && holds();
    if (!s.absent) {
        s.absent = true;
        s.absentFrom = next_;
    }
    s.rejoinAt = 0;
    if (hold) {
        s.held = true;
        s.heldAt = nowMs;
        s.holdReason = reason;
    } else {
        s.pending.clear();
        s.have.clear();
    }
    s.conn = -1;
    s.done = false;  // 2.131: a player who left asks nothing (coming back, it ends the attempt again)
    s.again = false;
    if (hold) sendHold(nowMs);
}

void CoopRelay::settle(int seat) {
    Seat& s = seats_[seat];
    if (!s.held) return;
    s.held = false;
    s.settled = true;
    s.pending.clear();
    s.have.clear();
    // The step the team waited at: standby frames from it (flush), the same for every game.
    s.absentFrom = next_;
    sendHold(now_);
    flush();
}

void CoopRelay::sendHold(uint32_t nowMs) {
    std::vector<HoldSeat> h;
    for (int k = 0; k < players_; ++k) {
        const Seat& s = seats_[k];
        if (!s.held) continue;
        const uint32_t gone = nowMs - s.heldAt;
        h.push_back({static_cast<uint8_t>(k), s.holdReason, static_cast<uint16_t>(gone >= kHoldMs ? 0 : (kHoldMs - gone + 999) / 1000)});
    }
    sendAll(hold(h));
}

void CoopRelay::received(int conn, const uint8_t* data, size_t size, uint32_t nowMs) {
    if (size == 0 || size > 64 * 1024) {
        drop(conn);
        return;
    }
    Reader r{data + 1, data + size};
    const auto type = static_cast<Msg>(data[0]);
    now_ = nowMs;
    const bool waiting = std::find(waiting_.begin(), waiting_.end(), conn) != waiting_.end();
    if (waiting) {
        if (type != Msg::Hello) {
            drop(conn);
            return;
        }
        hello(conn, r, nowMs);
        return;
    }
    const int seat = seatOf(conn);
    if (seat < 0) {
        drop(conn);
        return;
    }
    Seat& s = seats_[seat];
    s.lastSeen = nowMs;
    switch (type) {
        case Msg::Ping: {
            const uint32_t clock = r.u32();
            const uint16_t rtt = r.u16();
            if (!r.done()) return drop(conn);
            s.rttMs = rtt == 0xFFFF ? -1 : rtt;
            send_(conn, pong(clock));
            break;
        }
        case Msg::Ready: {
            const uint8_t on = r.u8();
            // 2.145 (kFeatureLevelCheck): the level this game is ready for — another one than the room's (changed
            // meanwhile) leaves the seat not ready, and the LOBBY tells it again.
            const bool tagged = !r.done();
            const std::string level = tagged ? r.str(64) : std::string{};
            if (!r.done() || started_) return drop(conn);
            s.ready = on != 0 && (!tagged || level == hash_);
            broadcastLobby();
            break;
        }
        case Msg::Start: {
            r.u8();
            const bool tagged = !r.done();  // 2.145: the level the host starts
            const std::string level = tagged ? r.str(64) : std::string{};
            if (!r.done() || started_ || (seat != 0 && !raid_)) return drop(conn);  // 2.65: any seat of a raid
            if (tagged && level != hash_) {
                broadcastLobby();  // another level than the room's: nothing starts, the host sees the room's level
                break;
            }
            startGame();
            break;
        }
        case Msg::Input: {
            if (!started_) return drop(conn);
            input(seat, r);
            if (!r.ok) return drop(conn);
            flush();
            break;
        }
        case Msg::CatchupDone: {
            r.u32();
            if (!r.done() || !started_ || !s.absent) return drop(conn);
            // Back at a step none has reached yet (every game has sent at most `delay` ahead).
            const uint32_t at = next_ + static_cast<uint32_t>(delay_) + 1;
            if (!s.vacant && at - s.absentFrom > static_cast<uint32_t>(GameWorld::kStandbyLimitTicks)) {
                send_(conn, end(EndReason::Refused));
                return drop(conn);
            }
            s.rejoinAt = at;
            sendAll(rejoin(static_cast<uint8_t>(seat), at));
            flush();  // 2.74: with nobody else in play, the steps up to its return are given now
            break;
        }
        case Msg::PackageAsk: {
            // 2.63.5: a part of the community level's package (lobby only, in order, bounded).
            const uint32_t offset = r.u32();
            if (!r.done() || started_) return drop(conn);
            if (!package_) {
                send_(conn, packagePart(0, 0, {}, nullptr, 0));
                break;
            }
            const size_t size = package_->size();
            if (offset >= size) return drop(conn);
            const size_t n = std::min<size_t>(kPackageChunk, size - offset);
            send_(conn, packagePart(static_cast<uint32_t>(size), offset, packageSha_, package_->data() + offset, n));
            break;
        }
        case Msg::Result: {
            // The attempt ended after `ticks` steps on this game (never more than the steps given). Before 2.131 this
            // relay took it for a protocol error and closed the connection at the end of every game.
            const uint32_t ticks = r.u32();
            if (!r.done() || !started_ || ticks == 0 || ticks > next_) return drop(conn);
            s.done = true;
            sendAgain();
            break;
        }
        case Msg::Again: {
            // 2.131: « Rejouer » (a team only, never a raid): counts once this game ended the attempt (RESULT); a game
            // that did not is not believed (ignored). Every seat asking: a new attempt, the same seats.
            const uint8_t on = r.u8();
            if (!r.done() || on > 1 || raid_ || !started_) return drop(conn);
            if (!s.done) break;
            s.again = on != 0;
            sendAgain();
            rematch();
            break;
        }
        case Msg::Caps: {
            // 2.144: what this game understands (a held game shown, its world kept).
            const uint8_t c = r.u8();
            if (!r.done()) return drop(conn);
            s.caps = (c & kCapsHold) != 0;
            s.lobbyCaps = (c & kCapsLobby) != 0 && !raid_;  // 2.146
            broadcastLobby();
            break;
        }
        case Msg::Pose: {
            // 2.146: a seat's Nova in the lobby (display only, never a step), given to the other games that show it.
            const uint8_t flags = r.u8();
            const auto x = static_cast<int8_t>(r.u8());
            const uint8_t ev = r.u8();
            if (!r.done() || raid_) return drop(conn);
            if (started_) break;  // sent as the game started: nothing
            if (nowMs - s.posesFrom >= 1000) {
                s.posesFrom = nowMs;
                s.poses = 0;
            }
            if (++s.poses > kMaxPosesPerSecond) break;
            const auto msg = poseOf(static_cast<uint8_t>(seat), flags, x, ev);
            for (int k = 0; k < kSeats; ++k)
                if (k != seat && seats_[k].conn >= 0 && seats_[k].lobbyCaps) send_(seats_[k].conn, msg);
            break;
        }
        case Msg::Companion: {
            // 2.163: a seat's companion (display only, never a step), said in the LOBBY; values out of bounds: dropped.
            const uint8_t species = r.u8(), stage = r.u8(), colour = r.u8();
            const uint16_t stars = r.u16();
            if (!r.done() || raid_ || !companionValid(species, stage, colour, stars)) return drop(conn);
            if (started_ || (s.companionAt != 0 && nowMs - s.companionAt < 1000)) break;
            s.companionAt = nowMs == 0 ? 1 : nowMs;
            const std::array<int, 4> look{species, stage, colour, stars};
            if (look == s.companion) break;
            s.companion = look;
            broadcastLobby();
            break;
        }
        case Msg::Settle: {
            // 2.144: « Continuer sans lui »: any player in play settles a held seat at once (a race with its return or
            // with the relay's own settling: nothing then).
            const uint8_t who = r.u8();
            if (!r.done() || !started_ || who >= players_ || who == seat) return drop(conn);
            if (seats_[who].held) settle(who);
            break;
        }
        case Msg::Leave:
            s.holdReason = kHoldLeft;  // 2.144: « Quitter »: the same wait, told as a departure
            return drop(conn);
        default:
            return drop(conn);
    }
}

void CoopRelay::sendAgain() {
    if (raid_ || !started_) return;
    uint8_t asked = 0, gone = 0;
    for (int k = 0; k < players_ && k < 8; ++k) {
        if (seats_[k].again) asked = static_cast<uint8_t>(asked | (1u << k));
        if (seats_[k].conn < 0) gone = static_cast<uint8_t>(gone | (1u << k));
    }
    sendAll(againState(static_cast<uint8_t>(players_), asked, gone));
}

void CoopRelay::rematch() {
    if (raid_ || !started_ || players_ < 2) return;
    for (int k = 0; k < players_; ++k)
        if (seats_[k].conn < 0 || !seats_[k].done || !seats_[k].again) return;
    // Every player of the team asked: the same level again, the same seats, a new attempt (its own place in the
    // ranking), the steps from the first.
    for (int k = 0; k < players_; ++k) {
        Seat& s = seats_[k];
        s.done = false;
        s.again = false;
        s.absent = false;
        s.absentFrom = 0;
        s.rejoinAt = 0;
        s.held = false;
        s.settled = false;
        s.pending.clear();
        s.have.clear();
    }
    raidStates_.clear();
    launch(players_);
}

void CoopRelay::hello(int conn, Reader& r, uint32_t now) {
    const uint8_t protocol = r.u8();
    const uint8_t wanted = r.u8();
    std::string name = r.str(24);
    std::string account;
    uint8_t rules = kRulesBefore280;
    if (r.ok && r.p != r.end) account = r.str(64);
    if (r.ok && r.p != r.end) rules = r.u8();
    // 2.144: a game that kept its world: the step of its world, its next input, its attempt.
    std::optional<ResumeAsk> ask;
    if (r.ok && r.p != r.end) {
        ResumeAsk a;
        a.from = r.u32();
        a.inputsFrom = r.u32();
        a.attempt = r.str(64);
        ask = a;
    }
    if (!r.done() || protocol != kProtocol) {
        send_(conn, end(EndReason::Refused));
        return drop(conn);
    }
    // 2.80: the room plays this PC's rules of cooperation; a game of another version would not play the same
    // run (a raid's games check their branch's version themselves, GO's hash).
    if (!raid_ && rules != kCoopSimulationVersion) {
        send_(conn, end(EndReason::Rules));
        return drop(conn);
    }
    waiting_.erase(std::remove(waiting_.begin(), waiting_.end(), conn), waiting_.end());
    if (name.empty()) name = "Joueur";
    int seat = -1;
    if (!started_) {
        if (wanted < maxSeats() && seats_[wanted].conn < 0 && (wanted == 0 || seats_[wanted - 1].conn >= 0)) seat = wanted;
        for (int k = 0; k < maxSeats() && seat < 0; ++k)
            if (seats_[k].conn < 0) seat = k;
    } else if (wanted < players_ && seats_[wanted].settled && seats_[wanted].conn < 0) {
        send_(conn, end(EndReason::Settled));  // 2.144: the team went on without this player
        if (close_) close_(conn);
        return;
    } else if (wanted < players_ && seats_[wanted].held && seats_[wanted].conn < 0 && !ask) {
        send_(conn, end(EndReason::NoResume));  // 2.144: a held seat comes back with its kept world only
        if (close_) close_(conn);
        return;
    } else if (wanted < players_ && seats_[wanted].absent && seats_[wanted].conn < 0) {
        seat = wanted;  // coming back: its own seat, still in standby until it caught up
    } else if (raid_ && !ask) {
        // 2.65 (raids): a late join takes a vacant seat (its frames stay vacant until its REJOIN).
        for (int k = 0; k < players_ && seat < 0; ++k)
            if (seats_[k].vacant && seats_[k].conn < 0) seat = k;
    }
    if (seat < 0) {
        send_(conn, end(EndReason::Refused));
        if (close_) close_(conn);
        return;
    }
    if (ask && (!started_ || ask->attempt != attempt_ || ask->from > next_ || ask->inputsFrom > next_ + kMaxAhead)) {
        // 2.144: never the whole history instead of the steps asked: that game cannot come back.
        send_(conn, end(EndReason::NoResume));
        if (close_) close_(conn);
        return;
    }
    Seat& s = seats_[seat];
    s.conn = conn;
    s.name = name;
    s.account = account;
    s.lastSeen = now;
    s.holdReason = kHoldLost;
    if (!started_) {  // 2.163: its game says its companion again
        s.companion = {kCompanionNone, 0, 0, 0};
        s.companionAt = 0;
    }
    send_(conn, welcome(static_cast<uint8_t>(seat), features()));
    if (ask) {
        resumeSeat(conn, seat, *ask);
        return;
    }
    if (started_) {
        GoInfo g{seed_, static_cast<uint8_t>(players_), static_cast<uint8_t>(delay_), level_, hash_, attempt_};
        send_(conn, go(g));
        flush();
        for (const auto& e : raidStates_) send_(conn, raidStateMsg(e));  // before the frames
        sendHistory(conn);
    } else {
        broadcastLobby();
    }
}

void CoopRelay::resumeSeat(int conn, int seat, const ResumeAsk& ask) {
    Seat& s = seats_[seat];
    const bool inPlay = s.held;
    send_(conn, resume(ask.from, inPlay ? kResumeInPlay : 0));
    GoInfo g{seed_, static_cast<uint8_t>(players_), static_cast<uint8_t>(delay_), level_, hash_, attempt_};
    send_(conn, go(g));
    // The branch's states from the kept world's step: the one in force then (given at that step), the later ones.
    for (size_t i = 0; i < raidStates_.size(); ++i) {
        const bool later = raidStates_[i].tick > ask.from;
        const bool current = !later && (i + 1 == raidStates_.size() || raidStates_[i + 1].tick > ask.from);
        if (!later && !current) continue;
        RaidStateEntry e = raidStates_[i];
        if (current) e.tick = ask.from;
        send_(conn, raidStateMsg(e));
    }
    if (inPlay) {
        // A held seat: back in play at once. Its steps up to the first input its game sends are neutral (inputs lost
        // with the link), decided here, the same for everyone.
        s.held = false;
        s.absent = false;
        s.rejoinAt = 0;
        for (uint32_t t = next_; t < ask.inputsFrom; ++t) {
            const uint32_t k = t - next_;
            if (s.pending.size() <= k) {
                s.pending.resize(k + 1);
                s.have.resize(k + 1, false);
            }
            if (!s.have[k]) {
                s.pending[k] = InputFrame{};
                s.have[k] = true;
            }
        }
        sendHold(now_);
    }
    flush();
    // Only the steps from the kept world's (in full batches but the last, as the history).
    for (uint32_t t = ask.from; t < flushed_; t += kMaxBatch) {
        const uint32_t n = std::min<uint32_t>(kMaxBatch, flushed_ - t);
        send_(conn, framesMsg(t, &history_[static_cast<size_t>(t) * static_cast<size_t>(players_)], n, players_));
    }
}

void CoopRelay::input(int seat, Reader& r) {
    Seat& s = seats_[seat];
    const uint32_t first = r.u32();
    const uint8_t n = r.u8();
    if (!r.ok || n == 0) {
        r.ok = false;
        return;
    }
    InputFrame frames[kMaxBatch];
    if (!readFrames(r.p, r.end, frames, n) || r.p != r.end) {
        r.ok = false;
        return;
    }
    for (uint8_t i = 0; i < n; ++i)
        if (!validClientFrame(frames[i])) {
            r.ok = false;
            return;
        }
    if (s.absent && s.rejoinAt == 0) return;  // not back yet: its inputs wait for its step of return
    for (uint8_t i = 0; i < n; ++i) {
        const uint32_t t = first + i;
        if (t < next_ || (s.absent && t < s.rejoinAt)) continue;  // too late, or before its return
        const uint32_t k = t - next_;
        if (k > kMaxAhead) {
            r.ok = false;
            return;
        }
        if (s.pending.size() <= k) {
            s.pending.resize(k + 1);
            s.have.resize(k + 1, false);
        }
        s.pending[k] = frames[i];
        s.have[k] = true;
    }
}

void CoopRelay::startGame() {
    int n = 0;
    for (int k = 0; k < kSeats; ++k)
        if (seats_[k].conn >= 0) ++n;
    if (n < (raid_ ? 1 : 2) || level_.empty()) return;
    if (!raid_)
        for (int k = 0; k < n; ++k)
            if (!counted(k)) return;  // everybody ready (2.146: the host too once its game says « Prêt »)
    started_ = true;
    counting_ = false;
    // 2.65 (raids): always 8 seats; those nobody holds are vacant from the first step.
    players_ = raid_ ? coopnet::kMaxPlayers : n;
    for (int k = n; k < players_; ++k) {
        seats_[k] = Seat{};
        seats_[k].absent = true;
        seats_[k].vacant = true;
    }
    launch(n);
}

void CoopRelay::launch(int held) {
    int worst = 0;
    for (int k = 0; k < players_; ++k)
        if (seats_[k].conn >= 0) worst = std::max(worst, seats_[k].rttMs);
    delay_ = inputDelayFor(worst);
    seed_ = levelSeed(level_);
    attempt_ = makeUuidV4();
    // The first `delay` steps are empty for everybody (no input can reach them in time).
    history_.assign(static_cast<size_t>(delay_ * players_), InputFrame{});
    for (int t = 0; t < delay_; ++t)
        for (int k = held; k < players_; ++k) history_[static_cast<size_t>(t * players_ + k)].flags = InputFrame::Vacant;
    next_ = static_cast<uint32_t>(delay_);
    flushed_ = 0;
    GoInfo g{seed_, static_cast<uint8_t>(players_), static_cast<uint8_t>(delay_), level_, hash_, attempt_};
    sendAll(go(g));
    if (raid_) {
        raidStates_.assign(1, RaidStateEntry{0u, raidMask_, raidHeart_, raidHeartOn_});
        sendAll(raidStateMsg(raidStates_.front()));
    }
    flush();
}

void CoopRelay::sendHistory(int conn) {
    // Every step given so far, from the first (the game that comes back plays them again). 2.142: in full batches but
    // the last — the game knows it has the whole history at its first batch not full (NetCoopLink::historyComplete).
    for (uint32_t t = 0; t < next_; t += kMaxBatch) {
        const uint32_t n = std::min<uint32_t>(kMaxBatch, next_ - t);
        send_(conn, framesMsg(t, &history_[static_cast<size_t>(t) * static_cast<size_t>(players_)], n, players_));
    }
}

void CoopRelay::armCountdown() {
    int n = 0;
    bool all = !raid_ && !started_ && seats_[0].conn >= 0 && seats_[0].lobbyCaps && !level_.empty();
    for (int k = 0; k < kSeats && all; ++k) {
        if (seats_[k].conn < 0) continue;
        ++n;
        all = counted(k);
    }
    if (!all || n < 2) counting_ = false;
    else if (!counting_) {
        counting_ = true;
        countdownAt_ = now_ + kCountdownMs;
    }
}

void CoopRelay::poll(uint32_t nowMs) {
    now_ = nowMs;
    // 2.146: everyone ready long enough: the room starts by itself (else the LOBBY says why not any more).
    if (counting_ && !started_ && static_cast<int32_t>(nowMs - countdownAt_) >= 0) {
        counting_ = false;
        startGame();
        if (!started_) broadcastLobby();
    }
    // 2.144: a held seat not back within kHoldMs: settled (the team goes on without it).
    for (int k = 0; k < players_ && started_; ++k)
        if (seats_[k].held && nowMs - seats_[k].heldAt >= kHoldMs) settle(k);
    for (int k = 0; k < kSeats; ++k) {
        Seat& s = seats_[k];
        if (s.conn < 0) continue;
        if (nowMs - s.lastSeen > kSilenceMs) {
            // Silent: absent from the first step not given yet (the same for everyone).
            const int conn = s.conn;
            if (close_) close_(conn);
            disconnected(conn, nowMs);
        }
    }
    flush();
}

void CoopRelay::flush() {
    if (!started_) return;
    // Every step whose inputs are all known (or decided: standby) is given.
    for (;;) {
        if (next_ >= kMaxTicks) {
            sendAll(end(EndReason::TooLong));
            started_ = false;
            return;
        }
        // 2.74: nobody in play (every seat absent, none coming back): the steps stand still. Before,
        // the relay gave standby frames to nobody as fast as it could, up to the 2 h limit.
        bool anyInPlay = false;
        for (int k = 0; k < players_ && !anyInPlay; ++k) anyInPlay = !seats_[k].absent || seats_[k].rejoinAt != 0;
        if (!anyInPlay) break;
        bool complete = true;
        for (int k = 0; k < players_ && complete; ++k) {
            Seat& s = seats_[k];
            if (s.held) complete = false;  // 2.144: the team waits for it (HOLD)
            if (s.absent && (s.rejoinAt == 0 || next_ < s.rejoinAt)) continue;
            if (s.pending.empty() || !s.have.front()) complete = false;
        }
        if (!complete) break;
        for (int k = 0; k < players_; ++k) {
            Seat& s = seats_[k];
            InputFrame f;
            // 2.65 (raids): 60 s of absence free the seat (the simulation counts the same).
            if (raid_ && s.absent && !s.vacant && s.rejoinAt == 0 && next_ - s.absentFrom > static_cast<uint32_t>(GameWorld::kStandbyLimitTicks)) {
                s.vacant = true;
                s.name.clear();
                s.account.clear();
            }
            if (s.absent && (s.rejoinAt == 0 || next_ < s.rejoinAt)) {
                f.flags = s.vacant ? InputFrame::Vacant : InputFrame::Standby;
            } else {
                if (s.absent) {  // its step of return: playing again
                    s.absent = false;
                    s.vacant = false;
                    s.rejoinAt = 0;
                }
                f = s.pending.front();
            }
            if (!s.pending.empty()) {
                s.pending.pop_front();
                s.have.pop_front();
            }
            history_.push_back(f);
        }
        ++next_;
    }
    while (flushed_ < next_) {
        const uint32_t n = std::min<uint32_t>(kMaxBatch, next_ - flushed_);
        sendAll(framesMsg(flushed_, &history_[static_cast<size_t>(flushed_) * static_cast<size_t>(players_)], n, players_));
        flushed_ += n;
    }
}

std::string CoopRelay::lobbyJson() const {
    Json seats = Json::array();
    for (int k = 0; k < kSeats; ++k) {
        const Seat& s = seats_[k];
        if (s.conn < 0 && !started_) continue;
        if (s.vacant && s.conn < 0) continue;
        seats.push_back({{"seat", k}, {"name", s.name}, {"account", s.account}, {"ready", counted(k)}, {"ping", s.rttMs},
                         {"connected", s.conn >= 0 && !s.absent}});
        if (s.companion[0] != kCompanionNone) seats.back()["companion"] = s.companion;  // 2.163
    }
    Json j{{"level", level_},     {"hash", hash_},           {"title", title_},
           {"source", source_},   {"version", version_},     {"size", package_ ? package_->size() : size_t{0}},
           {"started", started_}, {"seats", seats}};
    // 2.146: the room starts by itself (its host's game says « Prêt »), in "countdown" ms once everyone is ready.
    if (!raid_ && seats_[0].conn >= 0 && seats_[0].lobbyCaps) j["auto"] = true;
    if (counting_) j["countdown"] = static_cast<int64_t>(std::max<int32_t>(0, static_cast<int32_t>(countdownAt_ - now_)));
    return j.dump();
}

void CoopRelay::sendAll(const std::vector<uint8_t>& bytes) {
    for (const Seat& s : seats_)
        if (s.conn >= 0) send_(s.conn, bytes);
}

void CoopRelay::broadcastLobby() {
    if (started_) return;
    armCountdown();  // 2.146
    sendAll(lobby(lobbyJson()));
}

}  // namespace cosmic
