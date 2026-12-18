#include "game/coop/NetCoopLink.h"

#include <SDL3/SDL.h>

#include <algorithm>

#include "engine/core/Log.h"
#include "engine/core/Tasks.h"

namespace cosmic {

using namespace coopnet;

namespace {
const char* const kLostLink = "La connexion au relais est perdue.";
}  // namespace

NetCoopLink::NetCoopLink(std::unique_ptr<CoopTransport> transport, std::string name, uint8_t wantedSeat, std::string account)
    : transport_(std::move(transport)), name_(std::move(name)), wantedSeat_(wantedSeat), account_(std::move(account)) {}

NetCoopLink::~NetCoopLink() { close(); }

void NetCoopLink::start() {
    stop_ = false;
    // A failure of the link's loop (out of memory) is a lost link, told as such; never the game's end.
    auto body = [this] {
        try {
            run();
        } catch (...) {
            try {
                transport_->close();
            } catch (...) {
            }
            {
                std::lock_guard<std::mutex> lock(queueMutex_);
                threadError_ = kLostLink;
            }
            threadDone_ = true;
            throw;  // told by the guard (the log, the report's context)
        }
    };
    try {
        thread_ = std::thread(COSMIC_THREAD_BODY(body));
    } catch (const std::exception& e) {  // no thread to be had
        Log::warn("Lien de jeu en coopération impossible : {}", e.what());
        std::lock_guard<std::mutex> lock(queueMutex_);
        threadError_ = kLostLink;
        threadDone_ = true;
    }
}

void NetCoopLink::close() {
    if (thread_.joinable()) {
        post(leave());
        stop_ = true;
        thread_.join();
    }
}

void NetCoopLink::post(std::vector<uint8_t> msg) {
    std::lock_guard<std::mutex> lock(queueMutex_);
    outbox_.push_back(std::move(msg));
}

void NetCoopLink::run() {
    std::string err;
    if (!transport_->connect(err)) {
        std::lock_guard<std::mutex> lock(queueMutex_);
        threadError_ = err;
        threadDone_ = true;
        return;
    }
    transport_->send(resumeAsk_ ? helloResume(wantedSeat_, name_, account_, *resumeAsk_) : hello(wantedSeat_, name_, account_));
    std::deque<std::vector<uint8_t>> got, out;
    uint32_t sentAt = static_cast<uint32_t>(SDL_GetTicks());
    while (!stop_) {
        got.clear();
        const bool open = transport_->receive(got, 4);
        {
            std::lock_guard<std::mutex> lock(queueMutex_);
            for (auto& m : got) inbox_.push_back(std::move(m));
            out.swap(outbox_);
        }
        const uint32_t now = static_cast<uint32_t>(SDL_GetTicks());
        for (auto& m : out) transport_->send(m);
        if (!out.empty()) {
            sentAt = now;
        } else if (keepAlive_ && now - sentAt > kKeepAliveMs && now - updatedAt_.load() < kKeepAliveMaxMs) {
            // 2.146.1: the screen sends nothing (frozen): the seat kept. Its clock 0: no round trip measured from it.
            const int rtt = sharedRtt_.load();
            transport_->send(ping(0, rtt < 0 ? 0xFFFF : static_cast<uint16_t>(std::min(rtt, 60000))));
            sentAt = now;
        }
        out.clear();
        if (!open) {
            std::lock_guard<std::mutex> lock(queueMutex_);
            threadError_ = kLostLink;
            break;
        }
    }
    // What waits still goes (LEAVE), then the socket closes.
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        out.swap(outbox_);
    }
    for (auto& m : out) transport_->send(m);
    transport_->close();
    threadDone_ = true;
}

void NetCoopLink::update(float /*dt*/) {
    std::deque<std::vector<uint8_t>> msgs;
    std::string threadError;
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        msgs.swap(inbox_);
        threadError = threadError_;
    }
    for (const auto& m : msgs) handle(m);
    // 2.74: after what came (an END that came just before the socket closed is the reason, not
    // the closed link); a link lost while connected is told apart (the raids connect again).
    if (!threadError.empty() && error_.empty()) {
        if (connected_ && endReason_.empty()) {
            endReason_ = threadError;
            lost_ = true;
        } else if (!connected_) {
            error_ = threadError;
        }
    }
    // About twice a second: the link (round trip), and the lobby keeps the seat alive.
    const uint32_t now = static_cast<uint32_t>(SDL_GetTicks());
    // 2.142: a history of a whole number of full batches and a relay silent since (nobody plays): it is all here.
    if (!historyComplete_ && go_ && available() > 0 && now - lastBatchAt_ > kHistoryQuietMs) historyComplete_ = true;
    if (go_) {
        backlog_.sample(now, available());
        draining_ = backlog_.draining();
    }
    updatedAt_ = now;
    keepAlive_ = connected_ && !go_ && endReason_.empty();
    sharedRtt_ = rttMs_;
    if (connected_ && now - lastPing_ > 500) {
        lastPing_ = now;
        post(ping(now, rttMs_ < 0 ? 0xFFFF : static_cast<uint16_t>(std::min(rttMs_, 60000))));
    }
    sendInputs();
}

void NetCoopLink::handle(const std::vector<uint8_t>& msg) {
    if (msg.empty()) return;
    Reader r{msg.data() + 1, msg.data() + msg.size()};
    switch (static_cast<Msg>(msg[0])) {
        case Msg::Welcome: {
            const uint8_t seat = r.u8();
            r.u8();
            // 2.95: the relay's features (none before 2.95). 2.131: AGAIN.
            const uint8_t features = r.ok && r.p != r.end ? r.u8() : 0;
            chatSupported_ = (features & kFeatureChat) != 0;
            againSupported_ = (features & kFeatureAgain) != 0;
            // 2.144: a relay that keeps the steps for a kept world: this game says it shows a held game (once).
            // 2.146: and, to a team room that has it, that its host says « Prêt » and it shows the lobby's Novas.
            if (r.ok && (features & kFeatureResume) && !resumeSupported_)
                post(coopnet::caps(static_cast<uint8_t>(kCapsHold | ((features & kFeatureLobby) ? kCapsLobby : 0))));
            resumeSupported_ = (features & kFeatureResume) != 0;
            relaunchSupported_ = (features & kFeatureRelaunch) != 0;
            levelCheckSupported_ = (features & kFeatureLevelCheck) != 0;  // 2.145
            lobbySupported_ = (features & kFeatureLobby) != 0;            // 2.146
            // 2.163: its companion, once per connection (a team room's lobby; the relay keeps it for its LOBBY).
            if (r.ok && (features & kFeatureCompanion) && seat != kWatcherSeat && seat != kWaitingSeat) {
                // 2.168: an event's companion only to a relay that takes it (none to an older one, which would drop us).
                const bool known = companion_.species < kCompanionPlanetSpecies || companion_.species == kCompanionNone ||
                                   (features & kFeatureEventCompanion);
                if (known) post(coopnet::companion(companion_.species, companion_.stage, companion_.colour, companion_.stars));
                else post(coopnet::companion(kCompanionNone, 0, 0, 0));
            }
            if (r.ok && seat == kWatcherSeat) {  // 2.75: a spectator's socket (no seat, no input)
                seat_ = -1;
                watcher_ = true;
                connected_ = true;
                break;
            }
            if (r.ok && seat == kWaitingSeat) {  // 2.144: a test's player come after its start: the next launch
                seat_ = -1;
                waitingLaunch_ = true;
                connected_ = true;
                break;
            }
            if (!r.ok || seat >= kMaxPlayers) return;
            seat_ = seat;
            waitingLaunch_ = false;  // 2.144: seated by a relaunch
            connected_ = true;
            break;
        }
        case Msg::Pose: {  // 2.146: another seat's Nova in the lobby
            Pose p;
            p.seat = r.u8();
            p.flags = r.u8();
            p.x = static_cast<int8_t>(r.u8());
            p.event = r.u8();
            if (r.ok && p.seat < kMaxPlayers && poses_.size() < 256) poses_.push_back(p);
            break;
        }
        case Msg::Lobby: {
            Json j = Json::parse(std::string(reinterpret_cast<const char*>(msg.data() + 1), msg.size() - 1), nullptr, false);
            if (j.is_object()) {
                lobby_ = std::move(j);  // never trusted: shown as read, bounded by the UI
                ++lobbyRevision_;       // 2.146
            }
            sawLobby_ = true;
            break;
        }
        case Msg::Go: {
            GoInfo g;
            g.seed = r.u64();
            g.players = r.u8();
            g.delay = r.u8();
            g.level = r.str(64);
            g.hash = r.str(64);
            g.attempt = r.str(64);
            if (!r.ok || g.players < 2 || g.players > kMaxPlayers || g.delay > 30) return;
            if (g.seed == 0) g.seed = levelSeed(g.level);
            if (go_ && (againSupported_ || relaunchSupported_) && g.attempt != go_->attempt) {
                // 2.131: every player asked « Rejouer »: the relay starts a new attempt of the same level for the same
                // team (never another level nor other seats). Its steps from the first: nothing of the last one stays.
                if (g.players != go_->players || g.level != go_->level || g.hash != go_->hash) return;
                {
                    std::lock_guard<std::mutex> lock(framesMutex_);
                    frames_.clear();
                    ticks_ = 0;
                    base_ = 0;
                    raidStates_.clear();
                    raidHearts_.clear();
                    testSeats_.clear();
                    testOrders_.clear();
                }
                pending_.clear();
                pendingFrom_ = 0;
                rejoinAt_ = 0;
                joinedLate_ = false;
                historyComplete_ = false;
                backlog_.reset();
                draining_ = false;
                again_ = CoopAgain{};
                resumed_ = false;
                holds_.clear();
                go_ = g;
                restart_ = true;
                break;
            }
            if (resumed_) {
                // 2.144: back with the kept world: only the steps from it (RESUME came first). A held seat plays at once;
                // a raid's return plays the gap off the main thread, then REJOIN.
                if (go_ || (resumeAsk_ && g.attempt != resumeAsk_->attempt)) return;
                joinedLate_ = !resumeInPlay_;
                go_ = g;
                break;
            }
            // A game that comes once the game started: it has frames to play again first.
            // (A game in the lobby always had its LOBBY first; one coming back gets GO at once.)
            joinedLate_ = !go_.has_value() && !sawLobby_;
            go_ = g;
            break;
        }
        case Msg::Resume: {
            // 2.144: the answer to this link's resume, before GO: its frames from the kept world's step.
            const uint32_t from = r.u32();
            const uint8_t mode = r.u8();
            if (!r.done() || !resumeAsk_ || go_ || from != resumeAsk_->from) return;
            std::lock_guard<std::mutex> lock(framesMutex_);
            frames_.clear();
            base_ = ticks_ = from;
            resumed_ = true;
            resumeInPlay_ = mode == kResumeInPlay;
            break;
        }
        case Msg::Hold: {
            // 2.144: the seats the team's steps wait for (never trusted: bounded, shown as said).
            std::vector<HoldSeat> h;
            if (!readHold(msg.data() + 1, msg.size() - 1, h)) return;
            holds_ = std::move(h);
            holdsAt_ = static_cast<uint32_t>(SDL_GetTicks());
            break;
        }
        case Msg::Frames: {
            if (!go_) return;
            const uint32_t first = r.u32();
            const uint16_t n = r.u16();
            if (!r.ok || n == 0 || n > kMaxBatch) return;
            const int players = go_->players;
            InputFrame seat[kMaxBatch];
            std::vector<InputFrame> block(static_cast<size_t>(n) * static_cast<size_t>(players));
            for (int s = 0; s < players; ++s) {
                if (!readFrames(r.p, r.end, seat, n)) {
                    endReason_ = "Le relais a envoyé des données illisibles.";
                    return;
                }
                for (uint16_t i = 0; i < n; ++i) block[static_cast<size_t>(i) * static_cast<size_t>(players) + static_cast<size_t>(s)] = seat[i];
            }
            {
                std::lock_guard<std::mutex> lock(framesMutex_);
                if (first != ticks_) return;  // in order, never twice (a repeated history is skipped)
                frames_.insert(frames_.end(), block.begin(), block.end());
                ticks_ += n;
            }
            // 2.142: the history's batches are full but its last: a batch taken that is not full, and the history is here.
            lastBatchAt_ = static_cast<uint32_t>(SDL_GetTicks());
            if (n < kMaxBatch) historyComplete_ = true;
            break;
        }
        case Msg::RaidState: {
            // 2.65 (raids): the branch's state from a step on (never one already given).
            const uint32_t tick = r.u32();
            const uint32_t mask = r.u32();
            // 2.74 (phase 6): the relay of a heart's instance adds the heart's shared state.
            const uint32_t heart = r.ok && r.p != r.end ? r.u32() : 0u;
            if (!r.done() || !go_) return;
            std::lock_guard<std::mutex> lock(framesMutex_);
            if (tick < ticks_ || (!raidStates_.empty() && tick < raidStates_.back().first)) return;
            raidStates_.emplace_back(tick, mask);
            raidHearts_.push_back(heart);
            break;
        }
        case Msg::TestSeats: {
            // 2.80: an administrator's test: the places from a step on (never one already given).
            uint32_t tick = 0;
            coopnet::TestSeats seats;
            if (!go_ || !readTestSeats(msg.data() + 1, msg.size() - 1, tick, seats)) return;
            std::lock_guard<std::mutex> lock(framesMutex_);
            if (tick < ticks_ || (!testSeats_.empty() && tick < testSeats_.back().first)) return;
            testSeats_.emplace_back(tick, seats);
            break;
        }
        case Msg::TestOrder: {
            // 2.80: a test's order from a step on (never one already given; the last one of a step counts).
            uint32_t tick = 0, packed = 0;
            if (!go_ || !readTestOrder(msg.data() + 1, msg.size() - 1, tick, packed)) return;
            std::lock_guard<std::mutex> lock(framesMutex_);
            if (tick < ticks_ || (!testOrders_.empty() && tick < testOrders_.back().first)) return;
            testOrders_.emplace_back(tick, packed);
            break;
        }
        case Msg::ChatLine: {
            // 2.95: a line of the raid's chat (never trusted: bounded here, shown as the player's words).
            ChatLineMsg m;
            if (!readChatLine(msg.data() + 1, msg.size() - 1, m)) return;
            if (chat_.size() < 400) chat_.push_back(std::move(m));
            break;
        }
        case Msg::Again: {
            // 2.131: who asked for the same level again, who left (never trusted: the seats of this game only).
            const uint8_t players = r.u8();
            const uint8_t asked = r.u8();
            const uint8_t gone = r.u8();
            if (!r.done() || !go_ || players != go_->players) return;
            const uint32_t mask = players >= 8 ? 0xFFu : ((1u << players) - 1u);
            again_ = CoopAgain{true, players, asked & mask, gone & mask};
            break;
        }
        case Msg::Pong: {
            const uint32_t clock = r.u32();
            // 2.146.1: clock 0 is the thread's PING (the seat kept while the screen was frozen): not a round trip.
            if (r.ok && clock != 0) rttMs_ = static_cast<int>(static_cast<uint32_t>(SDL_GetTicks()) - clock);
            break;
        }
        case Msg::Rejoin: {
            const uint8_t seat = r.u8();
            const uint32_t at = r.u32();
            if (r.ok && seat == seat_) rejoinAt_ = at;
            break;
        }
        case Msg::PackagePart: {
            if (!askingPackage_) return;
            if (!package_.accept(r.p, static_cast<size_t>(r.end - r.p)) || package_.complete()) {
                askingPackage_ = false;  // refused, none on the host's PC, or every byte is here
                return;
            }
            post(packageAsk(package_.nextOffset()));
            break;
        }
        case Msg::End: {
            const auto reason = static_cast<EndReason>(r.u8());
            endReason_ = reason == EndReason::HostLeft  ? "L'hôte a quitté la partie."
                         : reason == EndReason::TooLong ? "La partie a atteint sa durée maximale (2 h)."
                         : reason == EndReason::Refused ? "Le relais refuse cette connexion (partie complète, ou plus de 60 s d'absence)."
                         : reason == EndReason::Removed ? "L'administrateur vous a retiré du test."  // 2.80
                         : reason == EndReason::Rules   ? "Ce salon joue avec une autre version des règles de coopération : mettez le jeu à jour pour jouer ensemble."
                         : reason == EndReason::Cancelled ? "L'hôte a annulé votre invitation."  // 2.121
                         : reason == EndReason::Settled   ? "L'équipe a continué sans vous : cette partie ne peut plus être rejointe."  // 2.144
                         : reason == EndReason::NoResume  ? "Cette partie ne peut plus être rejointe : elle a changé depuis votre départ."
                                                          : "La partie est terminée.";
            endCode_ = static_cast<int>(reason);
            break;
        }
        default:
            break;
    }
}

void NetCoopLink::setReady(bool on, const std::string& hash) { post(coopnet::ready(on, levelCheckSupported_ ? hash : std::string{})); }

void NetCoopLink::sendPose(uint8_t flags, int8_t x, uint8_t event) {
    if (connected_ && lobbySupported_ && !watcher_ && seat_ >= 0) post(coopnet::pose(flags, x, event));
}

std::vector<NetCoopLink::Pose> NetCoopLink::takePoses() {
    std::vector<Pose> out;
    out.swap(poses_);
    return out;
}

void NetCoopLink::sendChat(uint8_t channel, const std::string& text) {
    if (connected_ && chatSupported_ && channel <= 1 && !text.empty()) post(coopnet::chatSend(channel, text));
}

std::vector<coopnet::ChatLineMsg> NetCoopLink::takeChat() {
    std::vector<coopnet::ChatLineMsg> out;
    out.swap(chat_);
    return out;
}
void NetCoopLink::startGame(int players, const std::string& hash) {
    post(coopnet::start(static_cast<uint8_t>(players), levelCheckSupported_ ? hash : std::string{}));
}

void NetCoopLink::requestPackage() {
    if (askingPackage_ || go_) return;
    package_.reset();
    askingPackage_ = true;
    post(packageAsk(0));
}
void NetCoopLink::catchupDone(uint32_t tick) {
    if (!watcher_) post(coopnet::catchupDone(tick));  // 2.75: a spectator never comes back into play
}

void NetCoopLink::result(uint32_t ticks) { post(coopnet::result(ticks)); }

int NetCoopLink::holdSecondsLeft(int seat) const {
    const uint32_t gone = (static_cast<uint32_t>(SDL_GetTicks()) - holdsAt_) / 1000u;
    for (const HoldSeat& h : holds_)
        if (h.seat == seat) return h.secondsLeft > gone ? static_cast<int>(h.secondsLeft - gone) : 0;
    return -1;
}

void NetCoopLink::settle(int seat) {
    if (resumeSupported_ && connected_ && seat >= 0 && seat < kMaxPlayers && seat != seat_) post(coopnet::settle(static_cast<uint8_t>(seat)));
}

void NetCoopLink::relaunch() {
    if (relaunchSupported_ && connected_ && seat_ == 0) post(coopnet::testRelaunch());
}

void NetCoopLink::askAgain(bool on) {
    if (againSupported() && connected_ && go_ && endReason_.empty()) post(coopnet::again(on));
}

bool NetCoopLink::takeRestart(CoopRestart& out) {
    if (!restart_ || !go_) return false;
    restart_ = false;
    out.seed = go_->seed;
    out.inputDelay = go_->delay;
    out.attemptId = go_->attempt;
    return true;
}

void NetCoopLink::pushLocal(uint32_t tick, const std::vector<std::pair<int, InputFrame>>& frames) {
    if (seat_ < 0 || !go_) return;
    for (const auto& [s, f] : frames) {
        if (s != seat_) continue;
        if (rejoinAt_ != 0 && tick < rejoinAt_) return;  // before its return: nothing counts
        InputFrame clean = f;
        clean.flags &= InputFrame::SkipCinematic;  // never Standby: the relay alone decides it
        if (pending_.empty()) pendingFrom_ = tick;
        else if (tick != pendingFrom_ + pending_.size()) {
            sendInputs();  // not consecutive: what waits goes first
            pendingFrom_ = tick;
        }
        pending_.push_back(clean);
        if (pending_.size() >= 4) sendInputs();
    }
}

void NetCoopLink::sendInputs() {
    if (pending_.empty()) return;
    post(input(pendingFrom_, pending_.data(), pending_.size()));
    pendingFrom_ += static_cast<uint32_t>(pending_.size());
    pending_.clear();
}

bool NetCoopLink::frameFor(uint32_t tick, std::vector<InputFrame>& out) {
    std::lock_guard<std::mutex> lock(framesMutex_);
    if (!go_ || tick >= ticks_ || tick < base_) return false;
    const size_t n = go_->players;
    const size_t at = static_cast<size_t>(tick - base_);  // 2.144: a resumed link's frames start at base_
    out.assign(frames_.begin() + static_cast<std::ptrdiff_t>(at * n), frames_.begin() + static_cast<std::ptrdiff_t>((at + 1) * n));
    return true;
}

uint32_t NetCoopLink::available() const {
    std::lock_guard<std::mutex> lock(framesMutex_);
    return ticks_;
}

std::string NetCoopLink::waitingFor() const {
    // The relay knows who is late; the game only knows it waits.
    return {};
}

int NetCoopLink::pingMs(int seat) const {
    if (seat == seat_) return rttMs_;
    if (lobby_.is_object())
        for (const auto& s : jfield(lobby_, "seats", Json::array()))
            if (jget<int>(s, "seat", -1) == seat) return jget<int>(s, "ping", -1);
    return -1;
}

uint32_t NetCoopLink::raidStateAt(uint32_t tick) const {
    std::lock_guard<std::mutex> lock(framesMutex_);
    uint32_t mask = 0;
    for (const auto& [t, m] : raidStates_) {
        if (t > tick) break;
        mask = m;
    }
    return mask;
}

uint32_t NetCoopLink::testOrderAt(uint32_t tick) const {
    std::lock_guard<std::mutex> lock(framesMutex_);
    uint32_t out = 0;
    for (auto it = testOrders_.rbegin(); it != testOrders_.rend() && it->first >= tick; ++it)
        if (it->first == tick) return it->second;  // the last one given at that step
    return out;
}

void NetCoopLink::sendTestOrder(uint8_t kind, uint16_t x, uint16_t y) {
    if (seat_ == 0 && go_) post(coopnet::testOrder(kind, x, y));
}

coopnet::TestSeats NetCoopLink::testSeatsAt(uint32_t tick) const {
    std::lock_guard<std::mutex> lock(framesMutex_);
    coopnet::TestSeats out;
    for (const auto& [t, s] : testSeats_) {
        if (t > tick) break;
        out = s;
    }
    return out;
}

uint32_t NetCoopLink::raidHeartAt(uint32_t tick) const {
    std::lock_guard<std::mutex> lock(framesMutex_);
    uint32_t heart = 0;
    for (size_t k = 0; k < raidStates_.size() && k < raidHearts_.size(); ++k) {
        if (raidStates_[k].first > tick) break;
        heart = raidHearts_[k];
    }
    return heart;
}

}  // namespace cosmic
