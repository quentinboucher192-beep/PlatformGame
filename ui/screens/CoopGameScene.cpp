// 2.62: a team plays a level (docs/COOP.md; every level since 2.121): 2 or 3 players in one world, on one PC
// (keyboard / first gamepad for player 1, a gamepad each for the others), on the local
// network or online (a relay orders the inputs: CoopLink). The simulation only ever sees the
// team frames (one InputFrame per player), the same on every computer.

#include "ui/screens/CoopGameScene.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <future>
#include <map>
#include <set>
#include <thread>

#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/DiagState.h"
#include "engine/core/Log.h"
#include "engine/core/Tasks.h"
#include "engine/core/WorkerResult.h"
#include "engine/input/InputScript.h"
#include "engine/input/LocalPad.h"
#include "game/GameServices.h"
#include "game/coop/CoopTransport.h"
#include "game/coop/NetCoopLink.h"
#include "game/coop/NetSocket.h"
#include "game/cosmetics/SuitRecolor.h"
#include "game/gameplay/GameRenderer.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/Hud.h"
#include "game/gameplay/InputReport.h"
#include "game/levels/LevelAnalyzer.h"
#include "game/levels/LevelPreload.h"
#include "game/online/LevelFingerprint.h"
#include "game/online/Replay.h"
#include "game/powers/PowerKeys.h"
#include "game/powers/Powers.h"
#include "game/race/Race.h"
#include "ui/screens/CoopBoards.h"
#include "ui/screens/DeviceLostUi.h"
#include "ui/screens/DownedView.h"
#include "ui/screens/LevelPowerKeysScene.h"
#include "ui/screens/PassageWaitView.h"
#include "ui/screens/PauseMenu.h"
#include "ui/screens/PowerChoiceScene.h"
#include "ui/widgets/CompanionView.h"
#include "ui/widgets/CosmicStyle2.h"
#include "ui/widgets/FpsPill.h"
#include "ui/widgets/PowerLabels.h"
#include "ui/screens/Navigation.h"

namespace cosmic {

namespace {

/// « 1:18 » / « 12:05 ».
std::string clock(float seconds) {
    const int s = static_cast<int>(std::max(0.0f, seconds));
    char b[32];
    std::snprintf(b, sizeof b, "%d:%02d", s / 60, s % 60);
    return b;
}

/// The suits of the players 2 and 3 (as the lobby shows them), recoloured from Nova's sheet.
SuitColors seatSuit(int seat) {
    SuitColors c;
    if (seat == 1) c = {{255, 231, 240}, {255, 122, 184}, {255, 210, 122}};
    else if (seat == 2) c = {{255, 243, 214}, {255, 210, 122}, {62, 230, 214}};
    else c = {{234, 242, 255}, {62, 230, 214}, {255, 93, 143}};
    return c;
}

}  // namespace

std::shared_ptr<Texture> coopSeatSkin(GameServices& g, int seat, const std::string& look) {
    const CosmeticItem* plain = g.cosmetics.defaultItem("suit");
    if (!look.empty() && !(plain && look == plain->look))
        if (TexturePtr t = g.suitSheet(g.cosmetics.lookOr("suit", look))) return t;
    if (seat <= 0) return nullptr;
    return g.suitTextures.get(g.app.resources(), g.app.renderer(), seatSuit(seat));
}

namespace {

class CoopGameScene : public Scene, public PowerChoiceHost {
public:
    CoopGameScene(GameServices& g, CoopSetup setup, std::unique_ptr<CoopLink> link)
        : g_(g), setup_(std::move(setup)), link_(std::move(link)) {}

    /// 2.70, a capture for the documentation (--coop-test, headless only): each seat's script
    /// and where it appears.
    void setCapture(const CoopCapture& c) {
        scripts_.assign(setup_.seats.size(), InputScript{});
        for (size_t i = 0; i < c.scripts.size() && i < scripts_.size(); ++i) scripts_[i].parse(c.scripts[i]);
        spawns_ = c.spawns;
        viewSeat_ = c.view;
    }
    bool scripted(int seat) const { return seat >= 0 && seat < static_cast<int>(scripts_.size()) && scripts_[static_cast<size_t>(seat)].active(); }

    ~CoopGameScene() override {
        stopWorker_ = true;
        if (worker_.joinable()) worker_.join();
        if (!wasKept_) releaseInput();  // 2.144: a kept game freed later leaves the input of the screen shown then alone
    }

    /// Player 1's controls back on the input, every pad free again (leaving the game).
    void releaseInput() {
        InputManager& in = g_.app.input();
        in.setReservedPads({});
        in.setGamepadGameplay(true);
        in.setBindings(g_.settings.input);
    }

    bool holdsNotifications() const override { return true; }
    int announcementMoment() const override { return ended_ ? 2 : 0; }  // 2.170: its end panel, the game over for everyone
    /// 0305: an online invitation shows meanwhile as a small banner clear of the HUD, the banners and this player (none
    /// over the pause, a choice, the end or a cinematic: the pause's « Invitation reçue » answers it).
    bool notificationAvoid(std::vector<Rect>& out) const override {
        if (loadFailed_ || !world_ || catching_ || paused_ || ended_ || choiceOpen_ || unplug_.paused() || world_->cinematic().active() ||
            world_->state() == WorldState::Intro)
            return false;
        hud_.occupied(out);
        const std::vector<Rect> taken = hudTaken();
        out.insert(out.end(), taken.begin(), taken.end());
        for (const Rect& r : {lastBanner_, lastWaitPanel_, Hud::novaOnScreen(*world_, view_), Hud::bossOnScreen(*world_, view_)})
            if (!r.empty()) out.push_back(r);
        return true;
    }
    bool hidesCursor() const override {
        return mounted_ && !loadFailed_ && world_ && !catching_ && !paused_ && !choiceOpen_ && !ended_ && !unplugShown_;
    }
    /// Online and on the local network the game never stops (lockstep: the others play on, this computer's frames are
    /// due): it goes on under the keys screens its pause opens (this player's frames neutral meanwhile, as in the pause).
    /// 2.131: the end screen too (a board opened over it): the link keeps its seat in the room (its pings) and the new
    /// attempt every player asked for starts even then.
    bool updatesWhenCovered() const override { return (keysOpen_ || ended_) && setup_.mode != CoopSetup::Mode::SamePc; }

    // ------------------------------------------------- the power's choice (PowerChoiceScene, the solo window)
    /// Rules of cooperation 5: only the player offered waits, set aside; the others play on. The world shown, none
    /// once the attempt is over (the window closes itself).
    GameWorld* world() override { return ended_ ? nullptr : world_.get(); }
    const PowerKeyMap& powerKeys() const override { return keysOf(chooser_); }
    void answerPowerOffer(uint8_t choice) override {
        if (chooser_ < 0 || chooser_ >= static_cast<int>(pendingChoices_.size())) return;
        pendingChoices_[static_cast<size_t>(chooser_)] = choice;
        choiceSent_[static_cast<size_t>(chooser_)] = 1;  // the window stays closed until the offer goes
        choiceOpen_ = false;
        // The key or button that answered moves nobody: what that player pressed is dropped (the others keep theirs).
        if (setup_.mode == CoopSetup::Mode::SamePc && chooser_ < static_cast<int>(pads_.size()) && pads_[static_cast<size_t>(chooser_)])
            pads_[static_cast<size_t>(chooser_)]->consume();
        else
            g_.app.input().consumePlayerInput();
    }
    int offerSeat() const override { return chooser_; }
    bool worldGoesOn() const override { return world_ && world_->offersSetAside(); }
    /// One PC: the pad of the player offered drives the window alone (the keyboard player keeps playing); the player
    /// at the keyboard drives it with the keyboard and the mouse (every pad is reserved during the run).
    bool padDriven(PadNav& nav) override {
        if (setup_.mode != CoopSetup::Mode::SamePc || chooser_ < 0 || chooser_ >= static_cast<int>(pads_.size())) return false;
        const LocalPad* p = pads_[static_cast<size_t>(chooser_)].get();
        if (!p || setup_.seats[static_cast<size_t>(chooser_)].device != CoopSeat::Device::Pad) return false;
        nav.prev = p->navLeft() || p->navUp();
        nav.next = p->navRight() || p->navDown();
        nav.confirm = p->confirmPressed();
        nav.back = p->backPressed();
        nav.style = p->style();
        return true;
    }

    void onEnter() override {
        // 2.144: back from the rejoin window with the world it kept: nothing to build again, nothing to catch up.
        if (world_) {
            resumeEnter();
            return;
        }
        g_.keptGame.reset();  // 2.144: another game starts: the one kept for its rejoin window is freed (one world in memory)
        // 2.132: what the reports tell of this run (DiagState.h).
        diag::setContext("mode", setup_.mode == CoopSetup::Mode::SamePc ? "coop_same_pc" : "coop_online");
        diag::setContext("players", static_cast<int64_t>(setup_.seats.size()));
        diag::setContext("sim_step", int64_t{0});
        ResourceManager& res = g_.app.resources();
        // 2.143: the level the lobby read ahead (off the main thread) when it is still its file's content, else read here.
        auto lvl = loadLevelPreloaded(g_.content, setup_.levelId, setup_.preloaded.get(), &loadError_);
        if (!lvl || setup_.seats.size() < 2) {
            loadFailed_ = true;
            if (loadError_.empty()) loadError_ = "Équipe incomplète";
            return;
        }
        level_ = std::move(*lvl);
        if (const LevelEntry* e = g_.content.level(setup_.levelId); e && !e->assetRoot.empty()) {
            res.pushMount(e->assetRoot);
            mounted_ = true;
        }
        const int n = static_cast<int>(setup_.seats.size());
        WorldServices ws{res, g_.app.audio(), g_.content, &g_.app.input(), g_.settings.graphics.screenShake,
                         g_.settings.graphics.particleQuality == 0 ? 0.4f : g_.settings.graphics.particleQuality == 1 ? 0.7f : 1.0f};
        world_ = std::make_unique<GameWorld>(ws, WorldMode::Play);
        world_->setTeamSize(n);
        world_->setKeysPerSlot(true);
        world_->load(level_);
        world_->seedGameplay(setup_.seed != 0 ? setup_.seed : levelSeed(setup_.levelId));
        Hud::warmUp(*world_);  // 2.129: where its bosses show (their floating bars sit on their heads), read while it loads
        // Looks (display only): this computer's player wears its suit (on one PC, player 1 only), 2.146 the others online
        // theirs (their profile's, the relay's word); a default suit, or none known, the seat's colours.
        for (int i = 0; i < n; ++i) {
            const bool mine = setup_.local(i) && (setup_.mode != CoopSetup::Mode::SamePc || i == 0);
            const TexturePtr t = coopSeatSkin(g_, i, mine ? g_.cosmeticLook("suit") : setup_.seats[static_cast<size_t>(i)].suit);
            suits_.push_back(t);
            world_->playerAt(i).skin = t ? t.get() : nullptr;
            // 2.163 (display only): its companion — this computer's own, the others' as their game said it.
            companionLooks_.push_back(mine ? g_.companion.look() : setup_.seats[static_cast<size_t>(i)].companion);
        }
        companions_.assign(static_cast<size_t>(n), CompanionFollower{});
        std::vector<Color> colors;
        Hud::TeamInfo info;
        for (int i = 0; i < n; ++i) {
            colors.push_back(setup_.seats[static_cast<size_t>(i)].color);
            info.names.push_back(setup_.seats[static_cast<size_t>(i)].name);
        }
        info.colors = colors;
        // Online and on the local network: this computer's player has the solo HUD (vitals, powers, at their places), the
        // others a row each; one PC: every player a row, tagged « J1 » … « J3 » over them. 2.131: a capture may show one
        // seat's screen as online (--coop-view).
        const int own = setup_.mode != CoopSetup::Mode::SamePc ? setup_.localSeat : viewSeat_;
        info.promptPlayer = own >= 0 ? own : setup_.localSeat >= 0 ? setup_.localSeat : 0;
        info.soloSeat = own;
        info.seatTags = own < 0;
        hud_.setTeam(info);
        // 2.131 (display only): online and on the local network, the camera follows this computer's player alone, as in a
        // level played alone (its zoom, its look-ahead, the boss arenas), the others pointed at by their arrows; one PC
        // keeps the frame of the whole team (everybody must see their player: it zooms out as the team spreads, down to
        // the team frame of the rules, docs/COOP.md).
        world_->setCameraFollow(own);
        // 2.70, a capture: where each seat appears (a free spot near the place given).
        for (size_t i = 0; i < spawns_.size() && static_cast<int>(i) < n; ++i)
            if (spawns_[i]) world_->restoreMember(static_cast<int>(i), world_->carryOf(static_cast<int>(i)), *spawns_[i]);
        renderer_.build(g_.app.renderer(), res, *world_);
        renderer_.setTeamColors(colors);
        {
            // 2.75: this computer's players opaque, the others semi-transparent (display only).
            uint32_t mine = 0;
            for (int i = 0; i < n && i < 32; ++i)
                if (setup_.local(i)) mine |= 1u << i;
            renderer_.setOpaquePlayers(mine);
            // One PC: every player opaque, each with the outline of its colour (and its « J1 » tag over it).
            renderer_.setOutlineOpaque(setup_.mode == CoopSetup::Mode::SamePc);
        }
        // The route: the progress bar's (when shown) and, 2.113, the pause's « Parcours » (always).
        trackFuture_ = COSMIC_ASYNC([level = level_, &content = g_.content] { return buildProgressTrack(level, content); });
        // The progress of the attempt (the course à la vérification counts the most advanced player).
        RaceLayout layout = buildRaceLayout(level_, g_.content, false);
        trackers_.resize(static_cast<size_t>(n));
        for (auto& t : trackers_) t.begin(layout);
        routeFuture_ = COSMIC_ASYNC([level = level_, &content = g_.content] { return raceRoute(intendedRoute(level, content)); });
        // The other local players' gamepads: theirs only.
        std::vector<SDL_JoystickID> reserved;
        pads_.resize(static_cast<size_t>(n));
        devices_.assign(static_cast<size_t>(n), LocalDevice::none());
        dropped_.assign(static_cast<size_t>(n), 0);
        unplug_.reset(n);
        for (int i = 0; i < n; ++i) {
            CoopSeat& s = setup_.seats[static_cast<size_t>(i)];
            if (!setup_.local(i)) continue;
            if (s.device == CoopSeat::Device::Keyboard) devices_[static_cast<size_t>(i)] = LocalDevice::keyboard();
            if (s.device != CoopSeat::Device::Pad) continue;
            if (s.padNumber == 0) s.padNumber = g_.app.input().devices().numberOf(static_cast<SDL_JoystickID>(s.pad));
            devices_[static_cast<size_t>(i)] = LocalDevice::gamepad(s.padNumber);
            pads_[static_cast<size_t>(i)] = std::make_unique<LocalPad>();
            if (pads_[static_cast<size_t>(i)]->open(static_cast<SDL_JoystickID>(s.pad))) reserved.push_back(static_cast<SDL_JoystickID>(s.pad));
        }
        g_.app.input().setReservedPads(reserved);
        reserved_ = reserved;
        // 2.65, one PC: each player's own controls (profiles J1, J2, J3); the keyboard player plays
        // with the keyboard and the mouse only, every pad being read by its own LocalPad.
        if (setup_.mode == CoopSetup::Mode::SamePc) {
            g_.app.input().setGamepadGameplay(false);
            if (const int kb = keyboardSeat(); kb >= 0) g_.app.input().setBindings(g_.settings.playerInput(kb));
        }
        powerKeys_ = levelPowerKeys(level_, g_.content, g_.settings.input, &g_.powerKeyOverrides);
        seatKeys_.clear();
        for (int i = 0; i < n; ++i)
            seatKeys_.push_back(setup_.mode == CoopSetup::Mode::SamePc
                                    ? levelPowerKeys(level_, g_.content, g_.settings.playerInput(i), &g_.powerKeysOf(i))
                                    : powerKeys_);
        syncPowerKeys();
        g_.app.input().consumePlayerInput();  // the lobby's presses
        // The team replay (format 5): every player's inputs and trace, the team's digests.
        // 2.63.5: a community level is identified by what it plays like (its published fingerprint).
        std::string hash = std::string(64, '0');
        if (!setup_.communityId.empty()) hash = fingerprintGameplay(g_.content, level_);
        else if (const LevelFingerprint* fp = g_.online.fingerprints().get(g_.content, setup_.levelId)) hash = fp->hash;
        levelHash_ = hash;
        recorder_.begin(setup_.levelId, hash, setup_.attemptId.empty() ? makeUuidV4() : setup_.attemptId, world_->gameplaySeed());
        recorder_.beginTeam(n);
        world_->eventObserver = [this](const std::string& src, const std::string& trig) { recorder_.onWorldEvent(src, trig, world_->currentPlayer()); };
        frame_.reserve(static_cast<size_t>(n));
        localFrames_.reserve(static_cast<size_t>(n));
        pendingChoices_.assign(static_cast<size_t>(n), 0);
        choiceSent_.assign(static_cast<size_t>(n), 0);
        // Back in a game already started: its steps are played again off the main thread, fast
        // and quiet (no sound, no particle), while the screen shows how far it went.
        if (link_->joinedLate()) {
            catching_ = true;
            world_->setQuiet(true);
            try {
                worker_ = std::thread(COSMIC_THREAD_BODY([this] { catchUp(); }));
            } catch (const std::exception& e) {  // no thread to be had: the game cannot be caught up here
                Log::warn("Rattrapage de la partie impossible : {}", e.what());
                catchUpFailed_ = true;
                workerDone_ = true;
            }
        }
    }

    void catchUp() {
        // A failure while the steps are played again (out of memory): the game cannot be followed any more on this
        // computer, told as an interrupted game (finishCatchUp), never the whole game ended.
        try {
            replayMissedSteps();
        } catch (...) {
            catchUpFailed_ = true;
            workerDone_ = true;
            throw;  // told by the guard (the log, the report's context)
        }
    }

    void replayMissedSteps() {
        std::vector<InputFrame> team;
        team.reserve(4);
        while (!stopWorker_) {
            if (link_->frameFor(tick_, team)) {
                recorder_.recordTeamInputs(team.data(), static_cast<int>(team.size()));
                stepTeam(*world_, team.data(), static_cast<int>(team.size()), kSimDt);
                recorder_.tick(*world_);
                ++tick_;
                progress_ = tick_;
                if (world_->state() == WorldState::Completed || world_->state() == WorldState::Failed) break;
                continue;
            }
            // Within two steps of what the relay gave: caught up.
            if (tick_ + 2 >= link_->available()) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        workerDone_ = true;
    }

    void finishCatchUp() {
        if (worker_.joinable()) worker_.join();
        catching_ = false;
        world_->setQuiet(false);
        g_.app.resources().finishDeferred();  // the textures asked for off the main thread
        if (catchUpFailed_) {
            ended_ = true;
            aborted_ = "La partie n'a pas pu être rattrapée sur cet ordinateur.";
            g_.ui.setFocus("coopend/lobby");
            return;
        }
        link_->catchupDone(tick_);
        if (world_->state() == WorldState::Completed) finish(true);
        else if (world_->state() == WorldState::Failed) finish(false);
    }

    /// 2.113: back from a screen the pause opened (one PC: the HUD editor, the power guide), on the row that opened it.
    void onResume() override {
        // The power's choice closed (answered, or nothing to choose any more).
        choiceOpen_ = false;
        if (keysOpen_) {
            // Back from « Touches de ce niveau » or the commands: the keys as they are now.
            keysOpen_ = false;
            reloadKeys();
        }
        if (pauseResumeFocus_.empty()) return;
        g_.ui.setFocus(pauseResumeFocus_);
        pauseResumeFocus_.clear();
    }

    /// The keys of every player of this computer as the settings hold them now (back from the keys screens).
    void reloadKeys() {
        InputManager& in = g_.app.input();
        if (setup_.mode == CoopSetup::Mode::SamePc) {
            if (const int kb = keyboardSeat(); kb >= 0) in.setBindings(g_.settings.playerInput(kb));
        } else {
            in.setBindings(g_.settings.input);
        }
        powerKeys_ = levelPowerKeys(level_, g_.content, g_.settings.input, &g_.powerKeyOverrides);
        seatKeys_.clear();
        for (int i = 0; i < static_cast<int>(setup_.seats.size()); ++i)
            seatKeys_.push_back(setup_.mode == CoopSetup::Mode::SamePc ? levelPowerKeys(level_, g_.content, g_.settings.playerInput(i), &g_.powerKeysOf(i))
                                                                        : powerKeys_);
        syncPowerKeys();
        flushInputs();
    }

    void onExit() override {
        for (const char* k : {"mode", "players", "sim_step", "entities"}) diag::clearContext(k);
        releaseInput();
        g_.app.input().clearPowerSlotKeys();
        if (mounted_) g_.app.resources().popMount();
        mounted_ = false;
    }

    // ------------------------------------------------------------------ simulation

    void fixedUpdate(float dt) override {
        if (!world_ || ended_ || reconnecting_) return;  // 2.144: the world waits as it is while its link comes back
        if (catching_) {
            if (workerDone_) finishCatchUp();
            return;
        }
        // 2.84 (display only): the players of this computer — a power picked up by another is celebrated on theirs.
        uint64_t here = 0;
        for (int i = 0; i < world_->teamSize() && i < 64; ++i)
            if (setup_.local(i)) here |= 1ull << i;
        world_->viewers = here;
        const bool network = setup_.mode != CoopSetup::Mode::SamePc;
        if (paused_ && !network) return;  // one PC: the pause stops the team
        if (!network && unplug_.paused()) return;  // 2.65: a device missing, then 3-2-1: no step, the chrono waits
        // How many steps this frame: one, more when the relay is ahead (after a wait).
        int steps = 1;
        if (network && link_->available() > tick_ + static_cast<uint32_t>(link_->inputDelay() + 6)) steps = 4;
        for (int k = 0; k < steps && !ended_; ++k) {
            sendLocal(dt);
            if (!link_->frameFor(tick_, frame_)) {
                waiting_ += dt;
                break;
            }
            waiting_ = 0.0f;
            step(frame_);
        }
    }

    void sendLocal(float dt) {
        const uint32_t target = tick_ + static_cast<uint32_t>(link_->inputDelay());
        if (sentUpTo_ != UINT32_MAX && target <= sentUpTo_) return;  // already given for that step
        sentUpTo_ = target;
        auto& frames = localFrames_;  // kept: no allocation per step
        frames.clear();
        const int n = static_cast<int>(setup_.seats.size());
        // Hold Confirm / Jump to skip a skippable cinematic (any local player).
        bool skip = false;
        if (world_->cinematic().active() && world_->cinematic().skippable()) {
            bool held = g_.app.input().held(Action::MenuConfirm) || g_.app.input().held(Action::Jump);
            for (const auto& p : pads_)
                if (p && p->connected() && p->heldJump()) held = true;
            skipHold_ = held ? skipHold_ + dt / 0.8f : std::max(0.0f, skipHold_ - dt * 2.0f);
            if (skipHold_ >= 1.0f) {
                skipHold_ = 0.0f;
                skip = true;
            }
        } else {
            skipHold_ = 0.0f;
        }
        hud_.setSkipHold(skipHold_);
        for (int i = 0; i < n; ++i) {
            if (!setup_.local(i)) continue;
            const CoopSeat& s = setup_.seats[static_cast<size_t>(i)];
            PlayerInput in;
            if (scripted(i)) in = scripts_[static_cast<size_t>(i)].next();  // 2.70: a capture's seat
            else if (s.device == CoopSeat::Device::Pad && pads_[static_cast<size_t>(i)]) in = pads_[static_cast<size_t>(i)]->consume();
            else if (s.device == CoopSeat::Device::Keyboard) in = g_.app.input().consumePlayerInput();
            InputFrame f = InputFrame::fromPlayerInput(in);
            // 2.65: « Continuer sans » : this PC decides the player's absence as the relay does
            // online (Standby: 60 s to come back, then gone; the team is ranked incomplete).
            if (i < static_cast<int>(dropped_.size()) && dropped_[static_cast<size_t>(i)]) {
                f = InputFrame{};
                f.flags = InputFrame::Standby;
                frames.emplace_back(i, f);
                continue;
            }
            // Nothing moves for a player in a menu: the pause (all of them), the power's choice (its player only: the
            // others keep playing, rules of cooperation 5).
            if (paused_ || (choiceOpen_ && i == chooser_)) f = InputFrame{};
            if (skip) {
                f = InputFrame{};
                f.flags = InputFrame::SkipCinematic;
            }
            if (i < static_cast<int>(pendingChoices_.size()) && pendingChoices_[static_cast<size_t>(i)] != 0 && world_->powerOfferFor(i)) {
                f.choice = pendingChoices_[static_cast<size_t>(i)];  // its own frame: the replay holds it
                pendingChoices_[static_cast<size_t>(i)] = 0;
            }
            frames.emplace_back(i, f);
        }
        link_->pushLocal(target, frames);
    }

    void step(const std::vector<InputFrame>& team) {
        // 2.132: the step and its inputs, for the reports (read only).
        diag::setContext("sim_step", static_cast<int64_t>(tick_));
        diag::setContext("entities", static_cast<int64_t>(world_->entities().size()));
        for (size_t i = 0; i < team.size(); ++i) noteInputForReports(tick_, static_cast<int>(i), team[i]);
        recorder_.recordTeamInputs(team.data(), static_cast<int>(team.size()));
        stepTeam(*world_, team.data(), static_cast<int>(team.size()), kSimDt);
        ++tick_;
        for (int i = 0; i < world_->teamSize(); ++i) {
            GameWorld::PlayerScope who(*world_, i);
            trackers_[static_cast<size_t>(i)].update(*world_);
        }
        const RaceProgress p = teamProgress();
        recorder_.raceProgress(p.bossRemoved, p.wavesDone);
        recorder_.tick(*world_);
        if (world_->state() == WorldState::Completed) finish(true);
        else if (world_->state() == WorldState::Failed) finish(false);
    }

    /// The progress of the team: the most advanced player's route, the bosses and waves.
    RaceProgress teamProgress() const {
        RaceProgress p;
        if (trackers_.empty()) return p;
        p = trackers_.front().progress();
        for (const auto& t : trackers_) {
            p.route = std::max(p.route, t.progress().route);
            p.finished = p.finished || t.progress().finished;
        }
        return p;
    }

    void finish(bool completed) {
        if (ended_) return;
        ended_ = true;
        completed_ = completed;
        endTime_ = world_->timer().elapsed();
        RaceProgress p = teamProgress();
        if (completed) p.finished = true;
        endScore_ = trackers_.empty() ? 0.0f : raceScore(trackers_.front().layout(), p);
        if (completed) recorder_.finish(*world_, endTime_);
        else recorder_.finishAttempt(*world_, endTime_);
        replay_ = std::make_shared<ReplayData>(recorder_.take());
        link_->result(tick_);  // online: the relay notes the inputs of the attempt (ranking); 2.131: « Rejouer » counts from it
        refreshRematch();
        submitRanking(completed, p);
        loadBoard();
        noteCoopAchievements(completed);
        g_.ui.setFocus("coopend/again");
    }

    /// 2.167: the cooperation achievements of this computer (its player, or the players of one PC): the team's revivals,
    /// a level finished as a team of 2 or 3 (its campaign planet, a boss beaten).
    void noteCoopAchievements(bool completed) {
        AchievementStats& a = g_.achievements.stats();
        int players = 0, revived = 0;
        for (int i = 0; i < world_->teamSize(); ++i) {
            const GameWorld::TeamMember& m = world_->member(i);
            if (m.presence != GameWorld::Presence::Vacant && m.presence != GameWorld::Presence::Gone) ++players;
            revived += m.revived;
        }
        a.add("coop_revives", revived);
        if (completed && players >= 2) {
            a.add("coop_levels");
            if (players >= 3) a.add("coop_levels_3");
            if (setup_.communityId.empty()) a.insert("coop_cleared_levels", setup_.levelId);  // a campaign level
            if (world_->stats().bossKills > 0) a.add("coop_boss");
        }
        g_.achievements.save();
        g_.checkAchievements(true);
    }

    /// The Duo / Trio boards (docs/COOP.md § 6): this computer's player confirms the attempt with
    /// its own account; the host (player 1 on one PC) sends it with the team replay. Ranked only
    /// when every player has an account and confirmed it.
    void submitRanking(bool completed, const RaceProgress& p) {
        // 2.121: an EXTRÊME level by progression; every other level by time, once finished (docs/COOP.md § 13).
        const bool extreme = boardRef().extreme;
        if (!replay_ || replay_->inputs.empty() || (extreme && endScore_ < 0.1f)) return;
        if (setup_.mode == CoopSetup::Mode::SamePc) {
            // An account opens only on its own computer (2.47): players 2 and 3 have none here.
            rankNote_ = "Hors classement : une partie sur un même PC n'est pas classée (chacun joue avec son compte sur son PC).";
            return;
        }
        if (!extreme && !completed) {
            rankNote_ = "Hors classement : au temps, seul un niveau terminé par l'équipe est classé.";
            return;
        }
        bool accounts = true;
        std::vector<std::string> ids;
        for (const auto& s : setup_.seats) {
            if (s.accountId.empty()) accounts = false;
            ids.push_back(s.accountId);
        }
        if (g_.online.loggedIn()) g_.online.confirmCoopAttempt(replay_->attemptId);
        if (!accounts) {
            rankNote_ = "Hors classement : chaque joueur doit être connecté à son compte Cosmic Online.";
            return;
        }
        const bool submitter = setup_.localSeat == 0;  // the host sends it
        rankNote_ = "Tentative envoyée pour le classement " + std::string(ids.size() >= 3 ? "Trio" : "Duo") +
                    " : classée dès que chaque joueur l'a confirmée depuis son compte.";
        if (!submitter) return;
        if (!extreme) {
            submitTime(ids);
            return;
        }
        OnlineService::RaceAttempt a;
        if (!setup_.communityId.empty()) {
            // 2.63.5: a community level's Duo / Trio boards, per version (no clan points: those
            // count the official levels only).
            a.kind = "community";
            a.levelId = setup_.communityId;
            a.version = setup_.communityVersion;
        } else {
            const LevelFingerprint* fp = g_.online.fingerprints().get(g_.content, setup_.levelId);
            if (!fp) return;
            a.kind = "official";
            a.levelId = setup_.levelId;
            a.levelHash = fp->hash;
        }
        a.title = level_.name;
        a.attemptId = replay_->attemptId;
        a.timeMs = static_cast<int64_t>(std::llround(static_cast<double>(endTime_) * 1000.0));
        a.finished = completed;
        for (float b : p.bossRemoved) a.bosses.push_back(static_cast<int>(std::clamp(std::lround(b * 1000.0f), 0L, 1000L)));
        a.waves = p.wavesDone;
        a.estimate = endScore_;
        const char* mode = setup_.mode == CoopSetup::Mode::Online ? "online" : setup_.mode == CoopSetup::Mode::Lan ? "lan" : "same_pc";
        g_.online.submitCoopAttempt(std::move(a), mode, ids, replay_->encode());
    }

    /// 2.121: the host sends the team's time (a level that is not EXTRÊME, finished): the board follows its answer.
    void submitTime(const std::vector<std::string>& ids) {
        const coopboard::Ref ref = boardRef();
        if (ref.kind == "official" && ref.levelHash.empty()) return;
        OnlineService::RaceAttempt a;
        a.kind = ref.kind;
        a.levelId = ref.levelId;
        a.levelHash = ref.levelHash;
        a.version = ref.version;
        a.title = level_.name;
        a.attemptId = replay_->attemptId;
        a.timeMs = static_cast<int64_t>(std::llround(static_cast<double>(endTime_) * 1000.0));
        const char* mode = setup_.mode == CoopSetup::Mode::Online ? "online" : setup_.mode == CoopSetup::Mode::Lan ? "lan" : "same_pc";
        g_.online.submitCoopTime(std::move(a), mode, ids, replay_->encode(), [this, life = std::weak_ptr<int>(life_)](const std::string& status, int) {
            if (life.expired()) return;
            if (status == "VERIFIED") loadBoard();
            else if (status == "REJECTED") rankNote_ = "Temps d'équipe refusé par le serveur : replay non conforme.";
        });
    }

    // ---------------------------------------------------------------- frame update

    void syncPowerKeys() {
        if (!world_) return;
        // The keyboard / first gamepad player: the keys of the powers it carries.
        const int kb = keyboardSeat();
        if (kb >= 0) applyPowerSlotKeys(g_.app.input(), world_->playerAt(kb), keysOf(kb));
        // Each other gamepad: the buttons of the powers its player carries.
        for (size_t i = 0; i < pads_.size(); ++i) {
            if (!pads_[i]) continue;
            std::array<PadBinding, kPowerSlotKeys> slots{};
            const auto& powers = world_->playerAt(static_cast<int>(i)).powers();
            for (int s = 0; s < kPowerSlotKeys && static_cast<size_t>(s) < powers.size(); ++s) {
                const Power& pw = *powers[static_cast<size_t>(s)];
                if (pw.trigger() != PowerTrigger::SlotKey || pw.key() != powerSlotAction(s)) continue;
                if (const ResolvedPowerKey* r = keysOf(static_cast<int>(i)).find(pw.id())) slots[static_cast<size_t>(s)] = r->pad;
            }
            pads_[i]->setSlotPads(slots);
        }
    }

    /// The power keys of a player (its own profile on one PC).
    const PowerKeyMap& keysOf(int seat) const {
        return seat >= 0 && seat < static_cast<int>(seatKeys_.size()) ? seatKeys_[static_cast<size_t>(seat)] : powerKeys_;
    }

    int keyboardSeat() const {
        for (int i = 0; i < static_cast<int>(setup_.seats.size()); ++i)
            if (setup_.local(i) && setup_.seats[static_cast<size_t>(i)].device == CoopSeat::Device::Keyboard) return i;
        return -1;
    }

    void update(float dt) override {
        if (!world_ || !link_) return;  // 2.131: the link went to the new attempt (this scene fades out)
        link_->update(dt);
        // 2.131 (docs/COOP.md « Rejouer ensemble »): every player asked « Rejouer »: the relay started the same level
        // again for the same team, in the same room.
        if (CoopRestart next; ended_ && link_->takeRestart(next)) {
            playNewAttempt(next);
            return;
        }
        if (ended_) refreshRematch();
        if (catching_) return;  // the catch-up thread has the world
        for (size_t i = 0; i < pads_.size(); ++i)
            if (pads_[i]) pads_[i]->update(g_.settings.playerInput(static_cast<int>(i)), dt);
        if (setup_.mode == CoopSetup::Mode::SamePc && !ended_) watchDevices(dt);
        else if (setup_.mode == CoopSetup::Mode::SamePc && !reserved_.empty()) {
            reserved_.clear();  // the end screen: every pad moves in it
            g_.app.input().setReservedPads({});
        }
        world_->update(dt);
        hud_.update(*world_, dt);
        updateCompanions(dt);
        if (auto track = takeIfReady(trackFuture_, "Parcours du niveau")) {
            routeTrack_ = std::move(*track);
            if (g_.settings.gameplay.progressBar > 0) hud_.setProgressTrack(routeTrack_);
        }
        if (auto route = takeIfReady(routeFuture_, "Parcours de la course"))
            for (auto& t : trackers_) t.setRoute(*route);
        syncPowerKeys();
        // The team panel's network lines.
        Hud::TeamInfo info = hud_.team();
        info.pingMs.clear();
        for (int i = 0; i < static_cast<int>(setup_.seats.size()); ++i) info.pingMs.push_back(link_->pingMs(i));
        info.waitingFor.clear();
        if (waiting_ > 0.4f) {
            std::string who = link_->waitingFor();
            info.waitingFor = who.empty() ? "En attente du réseau…" : "En attente de " + who + "…";
        } else if (setup_.mode != CoopSetup::Mode::SamePc) {
            const int ms = (link_->inputDelay() * 1000 + 60) / 120;
            info.waitingFor = "Délai d'entrée : " + std::to_string(link_->inputDelay()) + " images (" + std::to_string(ms) + " ms)";
        }
        info.deviceNotes = deviceNotes();
        hud_.setTeam(info);
        updateReconnect();
        if (!link_->endReason().empty() && !ended_ && !reconnecting_) {
            NetCoopLink* net = netLink();
            if (net && net->connectionLost() && keepable()) {
                startReconnect();  // 2.144: the world kept, the team waits (HOLD): back with only the steps from it
            } else {
                ended_ = true;
                aborted_ = link_->endReason();
                g_.ui.setFocus("coopend/lobby");
            }
        }
        // 2.144: a player of the team away (HOLD): the card's first « Continuer sans … » takes the focus once.
        if (NetCoopLink* net = netLink(); net && !ended_) {
            const bool held = !net->holds().empty();
            if (held && !holdShown_ && !paused_) g_.ui.setFocus("coop/hold/settle0");
            holdShown_ = held;
        }
        // Pause: Échap, or Start on any local gamepad (not while a device is missing, nor under a window of its own).
        if (!ended_ && !choiceOpen_ && !unplug_.paused() && !reconnecting_ && g_.app.topScene() == this) {
            int opener = keyboardSeat();
            bool toggle = g_.app.input().menuPressed(Action::Pause);
            for (size_t k = 0; k < pads_.size(); ++k)
                if (pads_[k] && pads_[k]->startPressed()) {
                    toggle = true;
                    opener = static_cast<int>(k);
                }
            if (toggle) {
                paused_ = !paused_;
                pauseSeat_ = setup_.mode == CoopSetup::Mode::SamePc ? std::max(0, opener) : std::max(0, setup_.localSeat);
                if (paused_) {
                    // 2.113: REPRENDRE focused, the first tab; the key that opened it waits for its release.
                    g_.ui.pushId("coop/pause");
                    pauseMenu_.open(g_.ui, g_.ui.time());
                    g_.ui.popId();
                }
            }
        }
        updateChoices();
    }

    /// A power offered to a player of this computer: the solo window (PowerChoiceScene), for that player only — on one
    /// PC driven by their own device —, the world going on for the others (rules of cooperation 5: set aside until
    /// their frame brings the choice). One window at a time (the lowest seat first); a capture's scripted seat leaves it.
    void updateChoices() {
        const int n = std::min(world_->teamSize(), static_cast<int>(pendingChoices_.size()));
        for (int i = 0; i < n; ++i) {
            if (world_->powerOfferFor(i)) continue;
            pendingChoices_[static_cast<size_t>(i)] = 0;  // never kept for a later offer
            choiceSent_[static_cast<size_t>(i)] = 0;
        }
        for (int i = 0; i < n; ++i)
            if (world_->powerOfferFor(i) && scripted(i) && pendingChoices_[static_cast<size_t>(i)] == 0 && !choiceSent_[static_cast<size_t>(i)]) {
                pendingChoices_[static_cast<size_t>(i)] = InputFrame::kChoiceLeave;
                choiceSent_[static_cast<size_t>(i)] = 1;
            }
        if (choiceOpen_ || ended_ || paused_ || unplug_.paused() || catching_ || g_.app.topScene() != this) return;
        // Leaving (its fade, the pause just closed): the window would open over the next screen, holding a game destroyed or
        // kept aside. The offer stays in the world, for the player's return.
        if (g_.app.stackChangePending()) return;
        for (int i = 0; i < n; ++i) {
            if (!setup_.local(i) || scripted(i) || !world_->powerOfferFor(i)) continue;
            if (pendingChoices_[static_cast<size_t>(i)] != 0 || choiceSent_[static_cast<size_t>(i)]) continue;
            chooser_ = i;
            choiceOpen_ = true;
            g_.app.pushScene(std::make_unique<PowerChoiceScene>(g_, *this));
            return;
        }
    }

    // ------------------------------------------------------------ 2.65: devices on one PC

    /// The player who has pad `number`, -1 if it is free.
    int padOwner(int number) const {
        for (size_t i = 0; i < devices_.size(); ++i)
            if (devices_[i].isPad() && devices_[i].pad == number) return static_cast<int>(i);
        return -1;
    }

    /// Gives a player a pad (its own plugged back, or a free one taking its place): a LocalPad
    /// of its own, its buttons for the powers it carries; it vibrates once when it takes a place.
    void givePad(int i, int number, bool rumble) {
        const PadEntry* p = g_.app.input().devices().byNumber(number);
        if (!p || !p->connected || i < 0 || i >= static_cast<int>(setup_.seats.size())) return;
        CoopSeat& s = setup_.seats[static_cast<size_t>(i)];
        s.device = CoopSeat::Device::Pad;
        s.pad = p->id;
        s.padNumber = number;
        devices_[static_cast<size_t>(i)] = LocalDevice::gamepad(number);
        spare_.erase(p->id);
        pads_[static_cast<size_t>(i)] = std::make_unique<LocalPad>();
        pads_[static_cast<size_t>(i)]->open(p->id);
        if (rumble && g_.settings.playerInput(i).gamepad.rumble) pads_[static_cast<size_t>(i)]->rumble(0.55f, 0.55f, 220);
        syncPowerKeys();
    }

    /// Gives a player the keyboard and the mouse, with its own keys.
    void giveKeyboard(int i) {
        CoopSeat& s = setup_.seats[static_cast<size_t>(i)];
        s.device = CoopSeat::Device::Keyboard;
        s.pad = 0;
        s.padNumber = 0;
        devices_[static_cast<size_t>(i)] = LocalDevice::keyboard();
        pads_[static_cast<size_t>(i)].reset();
        g_.app.input().setBindings(g_.settings.playerInput(i));
        g_.app.input().consumePlayerInput();
        syncPowerKeys();
    }

    /// A player has a device again: the run waits no more for it; one left out comes back.
    void backIn(int i) {
        unplug_.restored(i);
        dropped_[static_cast<size_t>(i)] = 0;
        unplugMsg_.clear();
    }

    /// What was pressed during the pause does nothing once the run goes on.
    void flushInputs() {
        g_.app.input().consumePlayerInput();
        for (auto& p : pads_)
            if (p) p->consume();
    }

    /// Every frame on one PC: a player's pad gone (the run waits: no step, the chrono stops),
    /// plugged back (3, 2, 1), a free pad's A or the keyboard's Entrée taking the place, the
    /// menus' pads, the batteries.
    void watchDevices(float dt) {
        InputManager& in = g_.app.input();
        const DeviceRegistry& reg = in.devices();
        const int n = static_cast<int>(setup_.seats.size());
        for (int i = 0; i < n; ++i) {
            if (!devices_[static_cast<size_t>(i)].isPad()) continue;
            const int num = devices_[static_cast<size_t>(i)].pad;
            const PadEntry* p = reg.byNumber(num);
            if (!p || !p->connected) {
                if (!dropped_[static_cast<size_t>(i)] && !unplug_.waiting(i)) unplug_.lost(i);
                continue;
            }
            // Plugged back (SDL gives it another id): its LocalPad again, the run goes on.
            if (!pads_[static_cast<size_t>(i)] || pads_[static_cast<size_t>(i)]->id() != p->id || !pads_[static_cast<size_t>(i)]->connected())
                givePad(i, num, false);
            if (unplug_.waiting(i) || dropped_[static_cast<size_t>(i)]) backIn(i);
        }
        // Whose place a free pad (A, Start) or the free keyboard (Entrée) takes: the player the run
        // waits for, else a player the team went on without.
        int target = unplug_.firstWaiting();
        for (int i = 0; i < n && target < 0; ++i)
            if (dropped_[static_cast<size_t>(i)]) target = i;
        std::set<SDL_JoystickID> freePads;
        if (target >= 0)
            for (int num : reg.connectedNumbers())
                if (padOwner(num) < 0) freePads.insert(reg.byNumber(num)->id);
        for (auto it = spare_.begin(); it != spare_.end();) it = freePads.count(it->first) ? std::next(it) : spare_.erase(it);
        SDL_JoystickID taker = 0;
        for (SDL_JoystickID id : freePads) {
            auto& w = spare_[id];
            if (!w) {
                w = std::make_unique<LocalPad>();
                w->open(id);  // a button already held counts once released
            }
            w->update(g_.settings.playerInput(std::max(0, target)), dt);
            if (!taker && (w->confirmPressed() || w->startPressed())) taker = id;
        }
        if (taker && target >= 0) {
            givePad(target, reg.numberOf(taker), true);
            backIn(target);
        } else if (target >= 0 && keyboardSeat() < 0 && (in.keyPressed(SDL_SCANCODE_RETURN) || in.keyPressed(SDL_SCANCODE_KP_ENTER))) {
            giveKeyboard(target);
            backIn(target);
        }
        // 3, 2, 1: the run goes on.
        const bool was = unplug_.paused();
        unplug_.update(dt);
        if (was && !unplug_.paused()) flushInputs();
        if (unplug_.paused() && !unplugShown_) {
            unplugShown_ = true;
            unplugConfirmQuit_ = false;
            g_.ui.setFocus("unplug/resume");
        } else if (!unplug_.paused()) {
            unplugShown_ = false;
        }
        // The menus: the pads of the players still there move in « MANETTE DÉBRANCHÉE » (the
        // free ones take a place), every pad in the pause menu; none during the run (each pad
        // plays for its own player).
        std::vector<SDL_JoystickID> reserved;
        if (unplug_.paused()) reserved.assign(freePads.begin(), freePads.end());
        else if (!paused_)
            for (int num : reg.connectedNumbers()) reserved.push_back(reg.byNumber(num)->id);
        if (reserved != reserved_) {
            reserved_ = reserved;
            in.setReservedPads(reserved_);
        }
        // A low battery: a line in the team panel, no pause (only when SDL knows the charge).
        if ((batteryTimer_ -= dt) <= 0.0f) {
            batteryTimer_ = 2.0f;
            batteryNotes_.clear();
            for (int i = 0; i < n; ++i) {
                const LocalPad* p = pads_[static_cast<size_t>(i)].get();
                const int pct = p ? p->batteryPercent() : -1;
                if (pct >= 0 && pct <= 15)
                    batteryNotes_.push_back("Pile faible : manette de " + setup_.seats[static_cast<size_t>(i)].name + " (" + std::to_string(pct) + " %)");
            }
        }
    }

    /// The team panel's device lines.
    std::vector<std::string> deviceNotes() const {
        std::vector<std::string> out = batteryNotes_;
        if (setup_.mode != CoopSetup::Mode::SamePc && g_.app.input().lostPad() != 0)
            out.push_back("Votre manette est débranchée : rebranchez-la ou jouez au clavier. En ligne, la partie continue pour l'équipe.");
        return out;
    }

    /// « MANETTE DÉBRANCHÉE · J2 · Lyra · Manette Xbox (n° 1) », then 3, 2, 1.
    void drawUnplug() {
        const int p = unplug_.firstWaiting();
        DeviceLostView v;
        v.coop = true;
        if (p >= 0) {
            const CoopSeat& s = setup_.seats[static_cast<size_t>(p)];
            v.seat = "J" + std::to_string(p + 1);
            v.name = s.name;
            v.color = s.color;
            const PadEntry* e = g_.app.input().devices().byNumber(devices_[static_cast<size_t>(p)].pad);
            v.device = e ? padLabel(*e) : std::string("Manette");
        }
        v.keyboardFree = keyboardSeat() < 0;
        v.countdown = unplug_.countdownNumber();
        v.message = unplugMsg_;
        v.confirmQuit = unplugConfirmQuit_;
        switch (drawDeviceLost(g_.ui, v)) {
            case DeviceLostChoice::Resume:
                if (p >= 0 && g_.app.input().devices().connected(devices_[static_cast<size_t>(p)].pad)) backIn(p);
                else if (p >= 0)
                    unplugMsg_ = "La manette de " + v.name + " est toujours débranchée : rebranchez-la, ou A sur une manette libre, ou Entrée au clavier.";
                break;
            case DeviceLostChoice::ContinueWithout:
                if (p >= 0) {
                    dropped_[static_cast<size_t>(p)] = 1;
                    unplug_.dropped(p);
                    unplugMsg_.clear();
                }
                break;
            case DeviceLostChoice::Quit:
                if (unplugConfirmQuit_) backToLobby();
                unplugConfirmQuit_ = true;
                break;
            case DeviceLostChoice::None: break;
        }
    }


    // --------------------------------------------------------------------- drawing

    void render(float alpha) override {
        Renderer& r = g_.app.renderer();
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        HudArt art(ui.r(), ui.app().resources());
        if (loadFailed_ || !world_) {
            art.flat({0, 0, static_cast<float>(r.width()), static_cast<float>(r.height())}, 0.0f, {8, 10, 20, 255});
            ui.label("Impossible de charger le niveau", {ui.screenW() * 0.5f, ui.screenH() * 0.42f}, 40, ui.theme().danger, Align::Center,
                     FontFace::Title, VAlign::Middle);
            ui.label(loadError_, {ui.screenW() * 0.5f, ui.screenH() * 0.5f}, 24, ui.theme().text, Align::Center, FontFace::Body, VAlign::Middle);
            UIContext::ButtonStyle bs;
            if (ui.button("coop/fail/back", {ui.screenW() * 0.5f - ui.s(160), ui.screenH() * 0.6f, ui.s(320), ui.s(56)}, "Retour au salon", bs))
                backToLobby();
            return;
        }
        if (catching_) {
            drawCatchUp();
            return;
        }
        // 2.77.2: a world that does not step (the end, the pause or a missing device on one PC, a power's
        // choice) is drawn as it is: with the app's alpha, its camera and its bodies swung at every frame.
        const bool samePc = setup_.mode == CoopSetup::Mode::SamePc;
        const bool stepping = !ended_ && !(samePc && (paused_ || unplug_.paused())) && !world_->powerOffer();
        const float shown = downed::drawAlpha(stepping, alpha);
        WorldView view = world_->camera().view(r.width(), r.height(), shown);
        view_ = view;
        RenderOptions opt;
        opt.lighting = g_.settings.graphics.dynamicLighting;
        opt.debug = g_.app.debugOverlay;
        renderer_.render(r, g_.app.resources(), *world_, view, shown, opt);
        for (size_t i = 0; i < companions_.size(); ++i)  // 2.163: over the world, under the HUD
            if (companionLooks_[i].shown()) companions_[i].draw(r, view, companionPose(companionLooks_[i]));
        // 2.77.2: no player of this computer still plays (one of them down, waiting): a light filter.
        const int down = downSeat();
        if (down >= 0 && !ended_ && !playingHere()) downed::drawFilter(r, ui.screenW(), ui.screenH());
        hud_.setWorldLabelAvoid({lastBanner_, lastWaitPanel_, fps_.rect()});  // 2.129: the bosses' floating bars keep off them (last frame)
        hud_.render(ui, *world_, view, nullptr, g_.settings.gameplay);
        fps_.layout(ui, g_.settings.graphics.showFps, fpsTaken());  // 2.132: off the HUD; the banners and the names keep off it
        Rect banner, waitPanel;
        if (down >= 0 && !ended_ && !paused_ && !choiceOpen_ && !unplug_.paused()) banner = drawDowned(down);
        if (!ended_ && !paused_ && !choiceOpen_ && !unplug_.paused()) waitPanel = drawPassageWait(banner);
        lastBanner_ = banner;
        lastWaitPanel_ = waitPanel;
        // 2.81.2: the names of the powers over their tablets and stations, never over the HUD nor the banners.
        if (!ended_ && !paused_ && !choiceOpen_ && !unplug_.paused() && !world_->cinematic().active() && world_->state() != WorldState::Intro) {
            std::vector<Rect> keepOut = hudTaken();
            keepOut.push_back(banner);
            keepOut.push_back(waitPanel);
            for (const Hud::BossTag& t : hud_.bossTags()) keepOut.push_back(t.box);  // 2.129: the bosses' floating bars
            if (powerLabelsAllowed(ui, *world_, keepOut)) drawPowerLabels(ui, powerLabels(ui, *world_, view, false), keepOut);
        }
        fps_.draw(ui);  // 2.132: over the game, under the pause and the end
        if (unplug_.paused() && !ended_) {
            drawUnplug();
            return;
        }
        if (reconnecting_ && !ended_) {
            drawReconnect();  // 2.144
            return;
        }
        if (!ended_ && !unplug_.paused()) drawHold();  // 2.144: a player of the team away: the game waits for them
        if (paused_ && !ended_) drawPause();
        if (ended_) drawEnd();
    }

    // ------------------------------------------------------------ 2.77.2: a player down

    /// The first player of this computer down (waiting for a revival), -1 when none.
    int downSeat() const {
        if (!world_ || world_->state() == WorldState::Failed || world_->state() == WorldState::Completed) return -1;
        for (int i = 0; i < world_->teamSize(); ++i)
            if (setup_.local(i) && downed::stateOf(*world_, i, false) == downed::State::Down) return i;
        return -1;
    }

    /// A player of this computer still plays (one PC: the banner is shown, the filter is not).
    bool playingHere() const {
        for (int i = 0; i < world_->teamSize(); ++i)
            if (setup_.local(i) && world_->member(i).presence == GameWorld::Presence::Playing) return true;
        return false;
    }

    /// The banner of a player of this computer down: what has to happen, the revival under way, the team's
    /// revivals left, where the soul is. The camera is the team's on one PC (it frames the players in play), this
    /// player's own online (2.131: on its soul): no view keys. Under the HUD at the top, never over one of its blocks;
    /// not over a big message.
    Rect drawDowned(int seat) {
        UIContext& ui = g_.ui;
        for (const WorldMessage& m : world_->messages())
            if (m.style != WorldMessage::Style::Hint && m.age < m.duration && world_->shownHere(m)) return {};  // it waits
        const GameWorld& w = *world_;
        const GameWorld::TeamMember& m = w.member(seat);
        downed::DownInfo d;
        d.revive = m.revive;
        if (m.revive > 0.0f && m.reviver >= 0 && m.reviver < static_cast<int>(setup_.seats.size()))
            d.reviver = setup_.seats[static_cast<size_t>(m.reviver)].name;
        d.canRevive = w.canRevive();
        d.revivesLeft = w.revivesUnlimited() ? -1 : w.revivesLeft();
        d.revivesMax = GameWorld::kTeamRevives;
        d.soulInView = view_.toScreen(Rect{m.soul.x - 8.0f, m.soul.y - 28.0f, 16.0f, 28.0f}).intersects({0.0f, 0.0f, ui.screenW(), ui.screenH()});
        d.viewKeys = false;
        d.soulCamera = w.cameraFollow() == seat;  // 2.131: online / local network, the camera of this player (on its soul)
        int here = 0;
        for (int i = 0; i < w.teamSize(); ++i) here += setup_.local(i) ? 1 : 0;
        if (here > 1) d.who = setup_.seats[static_cast<size_t>(seat)].name;
        const downed::Banner b = downed::downBanner(d);
        const downed::Layout l = downed::placed(ui, b, hudTaken());
        downed::draw(ui, b, l, "coop/down");
        return l.panel;
    }

    /// The HUD's blocks drawn this frame (the team's panel, the vitals, the powers…): what goes at the top
    /// keeps off them.
    std::vector<Rect> hudTaken() const {
        std::vector<Rect> taken;
        if (!hud_.teamPanelRect().empty()) taken.push_back(hud_.teamPanelRect());
        taken.insert(taken.end(), hud_.teamArrowRects().begin(), hud_.teamArrowRects().end());  // 2.131
        for (int k = 0; k < Hud::kFadeBlocks; ++k)
            if (!hud_.drawn(k).empty()) taken.push_back(hud_.drawn(k));
        if (!fps_.rect().empty()) taken.push_back(fps_.rect());  // 2.132: the FPS
        return taken;
    }

    /// 2.132: what the FPS keeps off: the HUD's blocks where they are placed and where they were drawn, the team's panel.
    std::vector<Rect> fpsTaken() {
        UIContext& ui = g_.ui;
        std::vector<Rect> taken;
        const GameplaySettings& gs = g_.settings.gameplay;
        for (int e = 0; e < kHudElements; ++e) {
            auto el = static_cast<HudElement>(e);
            if (!hudVisible(gs, el)) continue;
            const Rect a = hud_.area(ui, *world_, el, hud_.place(ui, *world_, gs, el));
            if (a.w > 0.0f && a.h > 0.0f) taken.push_back(a);
        }
        if (!hud_.teamPanelRect().empty()) taken.push_back(hud_.teamPanelRect());
        for (int k = 0; k < Hud::kFadeBlocks; ++k)
            if (!hud_.drawn(k).empty()) taken.push_back(hud_.drawn(k));
        return taken;
    }

    /// 2.80 (rules of cooperation 4): a passage waiting for the team before it closes — who it waits for
    /// and how far (« Porte : en attente de MVP (12 m) »), under the HUD and the banner of a player down.
    /// Not over a big message of the level (it waits).
    Rect drawPassageWait(const Rect& banner) {
        for (const WorldMessage& m : world_->messages())
            if (m.style != WorldMessage::Style::Hint && m.age < m.duration && world_->shownHere(m)) return {};
        const std::vector<std::string> lines = passagewait::lines(*world_, [this](int i) {
            return i >= 0 && i < static_cast<int>(setup_.seats.size()) ? setup_.seats[static_cast<size_t>(i)].name : "Joueur " + std::to_string(i + 1);
        });
        if (lines.empty()) return {};
        std::vector<Rect> taken = hudTaken();
        if (!banner.empty()) taken.push_back(banner);
        const passagewait::Layout l = passagewait::placed(g_.ui, lines, taken);
        passagewait::draw(g_.ui, l);
        return l.panel;
    }

    /// A centred panel of `w` × `h`.
    Rect centred(float w, float h) {
        UIContext& ui = g_.ui;
        w = std::min(w, ui.screenW() - ui.s(40));
        h = std::min(h, ui.screenH() - ui.s(40));
        return {(ui.screenW() - w) * 0.5f, (ui.screenH() - h) * 0.5f, w, h};
    }

    void drawCatchUp() {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        art.flat({0, 0, ui.screenW(), ui.screenH()}, 0.0f, Color{7, 11, 26, 255});
        Rect box = centred(ui.s(720), ui.s(240));
        ui.panel(box, true, 16);
        const std::string title = "Retour dans la partie";
        ui.label(title, {box.center().x, box.y + ui.s(46)}, ui.fitFont(title, FontFace::Title, 32, box.w - ui.s(48)), ui.theme().text, Align::Center,
                 FontFace::Title, VAlign::Middle);
        const uint32_t total = std::max<uint32_t>(1, link_->available());
        const float k = std::clamp(static_cast<float>(progress_.load()) / static_cast<float>(total), 0.0f, 1.0f);
        const std::string t = "Rattrapage de la partie en accéléré : " + std::to_string(static_cast<int>(k * 100.0f)) + " %";
        ui.label(t, {box.center().x, box.y + ui.s(100)}, ui.fitFont(t, FontFace::Body, 20, box.w - ui.s(48)), ui.theme().textDim, Align::Center,
                 FontFace::Body, VAlign::Middle);
        const Rect bar{box.x + ui.s(40), box.y + ui.s(140), box.w - ui.s(80), ui.s(16)};
        art.panel(bar, ui.s(8), Color{4, 7, 18, 255});
        art.panel({bar.x, bar.y, bar.w * k, bar.h}, ui.s(8), ui.theme().accent);
        const std::string note = "Vous réapparaîtrez près de l'équipe dès que votre jeu sera à jour.";
        ui.label(note, {box.center().x, box.y + ui.s(196)}, ui.fitFont(note, FontFace::Body, 16, box.w - ui.s(48)), ui.theme().textDim, Align::Center,
                 FontFace::Body, VAlign::Middle);
    }

    void drawPause() {
        // 2.113: the redesigned pause (ui/screens/PauseMenu.h), the same as alone: REPRENDRE, RECOMMENCER (one PC: the whole
        // team is paused), QUITTER; the tabs « Groupe » and « Réglages ». Online the game goes on: the red banner, a
        // lighter veil, no RECOMMENCER, nothing that would open a screen over the game (it would stop it here).
        UIContext& ui = g_.ui;
        const cstyle::Motion mo = cstyle::Motion::from(g_.settings.graphics.particleQuality, g_.settings.graphics.screenShake);
        const float dt = g_.app.frameTime() / 1000.0f;
        const bool network = setup_.mode != CoopSetup::Mode::SamePc;
        PauseMenu::Spec spec;
        PauseMenu::Header& h = spec.header;
        if (network) {
            h.chip = "En ligne · la partie continue";
            h.chipColor = Color{255, 106, 106, 255};
            h.pulse = true;
        } else {
            h.chip = "Coopération";
        }
        h.level = level_.name;
        h.levelVerbatim = !setup_.communityId.empty();  // a community level: its name as its author wrote it
        h.clock = LevelTimer::format(world_->timer().elapsed());
        spec.tabs = {"Groupe", "Réglages"};
        spec.online = network;
        spec.banner = "La partie continue pendant la pause : vous pouvez encore être touché.";
        spec.restart = !network;
        spec.pauseKeyResumes = false;  // update() closes it on the pause key
        ui.pushId("coop/pause");
        pauseMenu_.begin(ui, g_.app.input(), spec, ui.time(), dt, mo);
        pauseMenu_.resume(network ? "La partie ne s'est pas arrêtée" : "L'équipe repart d'où elle s'est arrêtée");
        int none = 0;
        const bool again = !network && pauseMenu_.restart("Une nouvelle tentative pour toute l'équipe", {}, none);
        const bool leave = pauseMenu_.quit(network ? "Quitter la partie" : "Retour au salon", "",
                                           network ? "Vous revenez au salon" : "La tentative s'arrête pour toute l'équipe");
        // 0305: an invitation waiting (a raid's test, a friend's room, a clan's raid): answered from here.
        std::string invLabel, invSub;
        const bool invitation = invitationRow(g_, invLabel, invSub) && pauseMenu_.invitation(invLabel, invSub);
        if (pauseMenu_.tab() == 0) drawPauseGroup(network);
        else drawPauseSettings(network);
        const bool resume = pauseMenu_.end();
        ui.popId();
        if (resume) paused_ = false;
        if (again) restart();
        else if (leave) backToLobby();
        else if (invitation) openInvitations();
    }

    /// 0305: the invitations still to answer, over the game (online it goes on under them, this player's frames neutral);
    /// joining one leaves the game for it.
    void openInvitations() {
        keysOpen_ = true;  // onResume: back on this row, the keys as they are
        pauseResumeFocus_ = "coop/pause/invitation";
        g_.app.pushScene(makeInvitationsReceived(g_, [this](std::unique_ptr<Scene> next) { g_.app.switchScene(std::move(next), 0.3f); }));
    }

    /// « Groupe »: the team's numbers, each player (their hearts, « À TERRE », how far from this computer's player
    /// online and their link when it is measured), the route.
    void drawPauseGroup(bool network) {
        PauseMenu& m = pauseMenu_;
        const RunStats& s = world_->stats();
        std::vector<PauseMenu::Chip> chips;
        if (s.totalShards > 0) chips.push_back({3, Color::white(), std::to_string(s.shards) + "/" + std::to_string(s.totalShards), "éclats"});
        chips.push_back({5, Color{190, 150, 255, 255}, std::to_string(s.deaths), s.deaths > 1 ? "morts" : "mort"});
        chips.push_back({7, Color::white(), std::to_string(s.kills), s.kills > 1 ? "ennemis vaincus" : "ennemi vaincu"});
        if (!world_->revivesUnlimited())
            chips.push_back({0, Color::white(), std::to_string(world_->revivesLeft()) + "/" + std::to_string(GameWorld::kTeamRevives),
                             world_->revivesLeft() > 1 ? "réanimations restantes" : "réanimation restante"});
        m.chips(chips);
        std::vector<PauseMenu::Member> members;
        const int n = std::min(world_->teamSize(), static_cast<int>(setup_.seats.size()));
        const int me = setup_.localSeat;
        const bool meIn = network && me >= 0 && me < n && world_->member(me).presence == GameWorld::Presence::Playing;
        for (int i = 0; i < n; ++i) {
            const GameWorld::TeamMember& tm = world_->member(i);
            if (tm.presence == GameWorld::Presence::Vacant) continue;
            const CoopSeat& seat = setup_.seats[static_cast<size_t>(i)];
            const Player& p = world_->playerAt(i);
            PauseMenu::Member x;
            x.name = i18n::keep(i18n::tr(seat.name));  // « Joueur 2 » (no account) in the language shown
            x.color = seat.color;
            x.hearts = std::max(0, p.health);
            x.maxHearts = p.maxHealth();
            x.down = tm.presence == GameWorld::Presence::Down;
            std::string where;
            if (tm.presence == GameWorld::Presence::Gone) {
                where = "a quitté la partie";
                x.hearts = -1;
            } else if (tm.presence == GameWorld::Presence::Standby) {
                where = "absent";
            } else if (tm.presence == GameWorld::Presence::Aside) {
                where = "choisit un pouvoir";  // rules of cooperation 5: set aside by a tablet
            } else if (network && i == me) {
                where = "vous";
            } else if (meIn && tm.presence == GameWorld::Presence::Playing) {
                const float d = (p.feet() - world_->playerAt(me).feet()).length();
                where = "à " + std::to_string(static_cast<int>(std::lround(d / 16.0f))) + " m de vous";  // 1 m = 1 tile = 16 px
            }
            // Online: their link, when it is measured (never on this computer).
            if (const int ping = network && i != me ? link_->pingMs(i) : -1; ping >= 0)
                where = where.empty() ? std::to_string(ping) + " ms" : i18n::keep(i18n::tr(where) + " · " + i18n::tr(std::to_string(ping) + " ms"));
            x.where = where;
            members.push_back(std::move(x));
        }
        m.members(members);
        if (routeTrack_.valid()) {
            // The team's progress: its most advanced player's (a soul counts where it waits), as the progress bar.
            PauseMenu::Route r;
            for (int i = 0; i < n; ++i) {
                const GameWorld::TeamMember& tm = world_->member(i);
                if (tm.presence == GameWorld::Presence::Gone || tm.presence == GameWorld::Presence::Vacant) continue;
                const Vec2 at = tm.presence == GameWorld::Presence::Down ? tm.soul : world_->playerAt(i).box.bottomCenter();
                r.at = std::max(r.at, routeTrack_.fractionAt(at));
            }
            float reached = r.at;
            for (const LevelProgressTrack::Marker& mk : routeTrack_.markers) {
                if (mk.kind != LevelProgressTrack::Marker::Kind::Checkpoint) continue;
                r.checkpoints.push_back(mk.at);
                if (!world_->checkpointId().empty() && mk.objectId == world_->checkpointId()) reached = std::max(reached, mk.at);
            }
            std::sort(r.checkpoints.begin(), r.checkpoints.end());
            for (float c : r.checkpoints) r.passed += c <= reached + 0.002f ? 1 : 0;
            m.route(r);
        }
    }

    /// « Réglages »: « Mode concentré » (the team's HUD follows it); the keys as alone — « Touches de ce niveau » and the
    /// commands (one PC: those of the player who opened the pause first, a tab per player; online: this player's, the
    /// game going on under them); one PC (the game paused), its HUD editor and the power guide.
    void drawPauseSettings(bool network) {
        PauseMenu& m = pauseMenu_;
        const int seat = std::clamp(network ? setup_.localSeat : pauseSeat_, 0, std::max(0, static_cast<int>(setup_.seats.size()) - 1));
        const bool keys = !keysOf(seat).powers.empty();
        m.reserveRows((network ? 2 : 3) + (keys ? 1 : 0));
        bool hud = false;
        const bool on = g_.settings.gameplay.focusMode;
        if (m.switchRow({"focus", "Mode concentré", network ? "HUD réduit à l'essentiel" : "HUD réduit à l'essentiel · → pour le personnaliser", "stats",
                         Color{94, 224, 255, 255}},
                        on, false, network ? nullptr : &hud)) {
            g_.settings.gameplay.focusMode = !on;
            g_.saveSettings();
        }
        if (hud) {
            pauseResumeFocus_ = "coop/pause/focus";
            g_.app.pushScene(makeHudEditor(g_, g_.settings.gameplay, 1));
        }
        // The keys, as from the solo pause: one PC, the player who opened the pause first (a tab per player, each with the
        // keys and the glyphs of their own device); online and on the local network, this computer's player.
        const std::string who = network ? std::string() : "J" + std::to_string(seat + 1) + " · " + setup_.seats[static_cast<size_t>(seat)].name;
        if (keys && m.row({"levelkeys", "Touches de ce niveau",
                           network ? "Chaque pouvoir garde sa touche dans ce niveau" : "Un onglet par joueur · d'abord " + who, "settings",
                           Color{94, 224, 255, 255}, "pause.level_keys"})) {
            pauseResumeFocus_ = "coop/pause/levelkeys";
            openKeys(seat, false);
        }
        if (m.row({"controls", "Commandes", network ? "Clavier, souris et manette" : "Celles de " + who + " · puis des autres joueurs", "settings",
                   Color{94, 224, 255, 255}})) {
            pauseResumeFocus_ = "coop/pause/controls";
            openKeys(seat, true);
        }
        if (!network && m.row({"guide", "Guide des pouvoirs", "Chaque pouvoir expliqué, avec sa démonstration", "achievements", Color{190, 150, 255, 255},
                               "powers.guide"})) {
            pauseResumeFocus_ = "coop/pause/guide";
            g_.app.pushScene(makePowerGuide(g_));
        }
        if (network) m.text("La partie continue pendant ces écrans : votre personnage reste immobile, il peut encore être touché.", 2);
    }

    /// « Touches de ce niveau » (`commands` false) or the commands (Paramètres › Clavier / Manette) of player `seat`: one PC,
    /// a tab per player (the keys screens read GameServices::localTeam: this game's devices now); online, this player's
    /// own, the game going on under them (updatesWhenCovered). The keys are read again when it closes (onResume).
    void openKeys(int seat, bool commands) {
        const bool samePc = setup_.mode == CoopSetup::Mode::SamePc;
        if (samePc) {
            g_.localTeam.clear();
            for (int i = 0; i < static_cast<int>(setup_.seats.size()); ++i)
                g_.localTeam.push_back({setup_.seats[static_cast<size_t>(i)].name, setup_.seats[static_cast<size_t>(i)].color,
                                        i < static_cast<int>(devices_.size()) ? devices_[static_cast<size_t>(i)] : LocalDevice::none()});
        }
        keysOpen_ = true;
        if (commands) {
            const bool pad = samePc ? seat < static_cast<int>(devices_.size()) && devices_[static_cast<size_t>(seat)].isPad()
                                    : g_.app.input().lastDevice() == InputDevice::Gamepad;
            g_.app.pushScene(makeSettingsScene(g_, true, pad ? 3 : 2, samePc ? seat : 0));
            return;
        }
        std::vector<std::string> carried;
        for (const auto& pw : world_->playerAt(seat).powers()) carried.push_back(pw->id());
        g_.app.pushScene(makeLevelPowerKeys(g_, level_, {}, carried, samePc ? seat : -1));
    }

    /// The board of this level for this team's size (Duo or Trio): kind, id and version or hash.
    std::string boardKind() const { return setup_.communityId.empty() ? "official" : "community"; }
    std::string boardLevel() const { return setup_.communityId.empty() ? setup_.levelId : setup_.communityId; }
    /// 2.121: by progression (EXTRÊME) or by time (every other level).
    coopboard::Ref boardRef() const {
        return coopboard::of(setup_, level_, setup_.communityId.empty() ? levelHash_ : std::string(), world_ ? world_->teamSize() : static_cast<int>(setup_.seats.size()));
    }

    /// 2.63.5: the best team of the level's Duo / Trio board, under the result.
    void loadBoard() {
        const int n = world_ ? world_->teamSize() : 2;
        const std::string label = n >= 3 ? "Classement Trio" : "Classement Duo";
        if (!g_.online.usable() || (setup_.communityId.empty() && !g_.online.fingerprints().get(g_.content, setup_.levelId))) {
            boardLine_ = label + " : indisponible hors ligne.";
            return;
        }
        boardLine_ = label + " : chargement…";
        const coopboard::Ref ref = boardRef();  // 2.121: by progression (EXTRÊME) or by time
        g_.online.get(coopboard::query(ref), OnlineService::guard(life_, [this, label, ref](const ApiResult& r) {
                          if (!r.ok) {
                              boardLine_ = label + " : " + (r.message.empty() ? std::string("indisponible.") : r.message);
                              return;
                          }
                          boardLine_ = coopboard::bestLine(ref, r.data);
                      }),
                      false);
    }

    void drawEnd() {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        ui.dim(Color{2, 4, 10, 190});
        const int n = world_->teamSize();
        // 2.131: online and on the local network, « Rejouer » asks the relay for the same level again with the same team
        // (a toggle: every player asking starts it); who asked and who left is shown beside each player, and the line
        // under the result says where the team is. A relay before 2.131: the lobby, as its line says (one PC: at once).
        const bool rematch = rematch_.offered;
        const CoopAgain ag = rematch_.again;
        const bool possible = rematch && rematchPossible(ag);
        if (rematch && !possible && !rematchLost_) {
            rematchLost_ = true;  // the button cannot be used any more: the focus goes to « Quitter le salon »
            g_.ui.setFocus("coopend/lobby");
        }
        int askedCount = 0;
        for (int i = 0; i < n; ++i) askedCount += asked(ag, i) ? 1 : 0;
        const std::string again = rematch ? rematchNote(ag, possible) : againNote();
        Rect box = centred(ui.s(760), ui.s(364) + n * ui.s(46) + (again.empty() ? 0.0f : ui.s(34)));
        ui.panel(box, true, 16);
        std::string title = !aborted_.empty() ? "Partie interrompue" : completed_ ? "Niveau terminé !" : "Toute l'équipe est à terre";
        ui.label(title, {box.center().x, box.y + ui.s(44)}, ui.fitFont(title, FontFace::Title, 38, box.w - ui.s(48)),
                 completed_ ? ui.theme().success : ui.theme().warm, Align::Center, FontFace::Title, VAlign::Middle);
        float y = box.y + ui.s(90);
        auto line = [&](const std::string& t, Color c) {
            const float fs = ui.fitFont(t, FontFace::Body, 20, box.w - ui.s(64));
            ui.label(t, {box.center().x, y}, fs, c, Align::Center, FontFace::Body, VAlign::Middle);
            y += ui.s(34);
        };
        if (!aborted_.empty()) {
            line(aborted_, ui.theme().text);
        } else {
            char pct[32];
            std::snprintf(pct, sizeof pct, "%.1f", static_cast<double>(endScore_));
            std::string score = pct;
            for (char& c : score)
                if (c == '.') c = ',';
            const int used = world_->revivesUsed();
            // 2.121: an EXTRÊME level's progression; every other level's time (its board is by time).
            if (boardRef().extreme) line("Progression de l'équipe : " + score + " % · temps " + clock(endTime_), ui.theme().text);
            else
                line(std::string(completed_ ? "Temps de l'équipe : " : "Temps joué : ") + formatRunTime(static_cast<int64_t>(std::llround(static_cast<double>(endTime_) * 1000.0))),
                     ui.theme().text);
            line(std::to_string(used) + (used > 1 ? " réanimations utilisées" : " réanimation utilisée") + " sur " +
                     std::to_string(GameWorld::kTeamRevives) + (world_->teamIncomplete() ? " · équipe incomplète" : ""),
                 ui.theme().textDim);
        }
        // Each player: its colour, its name, how far it went; 2.131, at the right: ready to play again (a check mark) or
        // gone from the room — measured first, the name keeps the room left (never under it).
        for (int i = 0; i < n; ++i) {
            const float route = trackers_.size() > static_cast<size_t>(i) ? trackers_[static_cast<size_t>(i)].progress().route : 0.0f;
            const std::string t = setup_.seats[static_cast<size_t>(i)].name + " · itinéraire " + std::to_string(static_cast<int>(std::floor(route * 100.0f))) + " %";
            art.dot({box.x + ui.s(60), y}, ui.s(7), setup_.seats[static_cast<size_t>(i)].color);
            float room = box.w - ui.s(140);
            if (rematch) {
                std::string status;
                Color sc = ui.theme().textDim;
                const bool ready = asked(ag, i);
                if (ag.goneSeat(i) && i != setup_.localSeat) {
                    status = "a quitté le salon";
                    sc = ui.theme().warm;
                } else if (ready) {
                    status = "Prêt à rejouer";
                    sc = ui.theme().success;
                }
                if (!status.empty()) {
                    const float right = box.right() - ui.s(40), most = ui.s(230);
                    const float sfs = ui.fitFont(status, FontFace::Bold, 17, most, 0.7f);
                    const std::string shown = ui.elide(status, FontFace::Bold, sfs, most);
                    float used = ui.text().measure(shown, FontFace::Bold, ui.s(sfs)).x;
                    ui.label(shown, {right, y}, sfs, sc, Align::Right, FontFace::Bold, VAlign::Middle);
                    if (ready) {
                        const float is = ui.s(20);
                        ui.icon("ui/icons_hud.png", 10, 16, {right - used - ui.s(6) - is, y - is * 0.5f, is, is});  // the check mark
                        used += ui.s(6) + is;
                    }
                    room = right - used - ui.s(18) - (box.x + ui.s(80));
                }
            }
            const float fs = ui.fitFont(t, FontFace::Bold, 19, room);
            ui.label(ui.elide(t, FontFace::Bold, fs, room), {box.x + ui.s(80), y}, fs, ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
            y += ui.s(46);
        }
        const std::string note = !rankNote_.empty() ? rankNote_
                                 : boardRef().extreme ? "Course à la vérification : le serveur vérifie la tentative d'équipe avec le replay."
                                                      : "Classement au temps : le serveur vérifie la tentative d'équipe avec le replay.";
        ui.label(note, {box.center().x, y}, ui.fitFont(note, FontFace::Body, 16, box.w - ui.s(48)), ui.theme().textDim, Align::Center, FontFace::Body,
                 VAlign::Middle);
        y += ui.s(34);
        if (!boardLine_.empty()) {
            // 2.63.5: the Duo / Trio board of this level (a community level: of its version).
            const std::string t = ui.elide(boardLine_, FontFace::Body, ui.fitFont(boardLine_, FontFace::Body, 17, box.w - ui.s(48)), box.w - ui.s(48));
            ui.label(t, {box.center().x, y}, ui.fitFont(t, FontFace::Body, 17, box.w - ui.s(48)), Color{201, 179, 255, 255}, Align::Center, FontFace::Body,
                     VAlign::Middle);
        }
        if (!again.empty()) {
            y += ui.s(34);
            const float room = box.w - ui.s(48);
            const float afs = ui.fitFont(again, FontFace::Body, 16, room, 0.6f);
            ui.label(ui.elide(again, FontFace::Body, afs, room), {box.center().x, y}, afs, ui.theme().accent, Align::Center, FontFace::Body, VAlign::Middle);
        }
        ui.pushId("coopend");
        const float gap = ui.s(16), bh = ui.s(58);
        const float bw = (box.w - ui.s(80) - gap * 2.0f) / 3.0f;
        const float by = box.bottom() - bh - ui.s(28);
        const std::string boardLabel = n >= 3 ? "Classement Trio" : "Classement Duo";
        const std::string againLabel = rematch ? "Rejouer" : "Rejouer en équipe";
        const std::string leaveLabel = rematch ? "Quitter le salon" : "Retour au salon";
        float fs = 20.0f;
        for (const std::string& t : {againLabel, leaveLabel, boardLabel}) fs = std::min(fs, ui.fitFont(t, FontFace::Bold, 20.0f, bw - ui.s(24), 0.55f));
        UIContext::ButtonStyle bs;
        bs.primary = true;
        bs.fontSize = fs;
        // Never a dead button: one PC, a new attempt at once; online and on the local network (2.131), a toggle — this
        // player waits for the others, clicking again cancels —, unusable once a player left the room (the line above
        // says so); a relay before 2.131, the lobby on this level (as its line says).
        const Rect againBox{box.x + ui.s(40), by, bw, bh};
        if (rematch && wantAgain_ && possible) {
            bs.selected = true;
            if (ui.button("again", againBox, "", bs)) playAgain();
            // Two lines inside the button, each fitted to its width: how many are ready, and how to cancel.
            const std::string head = "En attente… (" + std::to_string(askedCount) + "/" + std::to_string(n) + ")";
            const std::string sub = "cliquer pour annuler";
            const float room = againBox.w - ui.s(20);
            const float f1 = ui.fitFont(head, FontFace::Bold, std::min(fs, 19.0f), room, 0.6f);
            ui.label(ui.elide(head, FontFace::Bold, f1, room), {againBox.center().x, againBox.y + againBox.h * 0.33f}, f1, ui.theme().text, Align::Center,
                     FontFace::Bold, VAlign::Middle);
            const float f2 = ui.fitFont(sub, FontFace::Body, 14.0f, room, 0.6f);
            ui.label(ui.elide(sub, FontFace::Body, f2, room), {againBox.center().x, againBox.y + againBox.h * 0.72f}, f2, ui.theme().textDim, Align::Center,
                     FontFace::Body, VAlign::Middle);
        } else {
            bs.enabled = !rematch || possible;
            if (ui.button("again", againBox, againLabel, bs)) playAgain();
        }
        UIContext::ButtonStyle rs;
        rs.fontSize = fs;
        rs.enabled = g_.online.usable() && (!setup_.communityId.empty() || g_.online.fingerprints().get(g_.content, setup_.levelId));
        if (ui.button("board", {box.x + ui.s(40) + bw + gap, by, bw, bh}, boardLabel, rs)) {
            if (boardRef().extreme)
                g_.app.pushScene(makeRaceBoard(g_, boardKind(), boardLevel(), setup_.communityVersion, setup_.communityId.empty() ? levelHash_ : std::string(),
                                               n >= 3 ? 3 : 2));
            else g_.app.pushScene(makeCoopTimeBoard(g_, boardRef()));  // 2.121: the time board of a level that is not EXTRÊME
        }
        UIContext::ButtonStyle ls;
        ls.fontSize = fs;
        if (ui.button("lobby", {box.x + ui.s(40) + (bw + gap) * 2.0f, by, bw, bh}, leaveLabel, ls)) backToLobby();
        ui.popId();
    }

    /// 2.131: what the end screen shows of « Rejouer », read from the link while this scene has it (kept as it was
    /// during the fade once the link went to the new attempt): online and on the local network, the relay's WELCOME
    /// said it starts the same level again, for an attempt that ended rather than one cut short.
    void refreshRematch() {
        if (!link_) return;
        rematch_.offered = setup_.mode != CoopSetup::Mode::SamePc && aborted_.empty() && link_->againSupported();
        rematch_.closed = !link_->endReason().empty();
        rematch_.again = link_->again();
    }
    /// Every player is still in the room and the room still answers: the new attempt can still start.
    bool rematchPossible(const CoopAgain& ag) const {
        if (rematch_.closed) return false;
        for (int i = 0; i < static_cast<int>(setup_.seats.size()); ++i)
            if (i != setup_.localSeat && ag.goneSeat(i)) return false;
        return true;
    }
    /// Whether a player asked for the same level again (this computer's player: as it chose here, at once).
    bool asked(const CoopAgain& ag, int seat) const { return seat == setup_.localSeat ? wantAgain_ : ag.askedBy(seat); }
    /// The line under the result: where the team is in « Rejouer ».
    std::string rematchNote(const CoopAgain& ag, bool possible) const {
        if (rematch_.closed) return "Le salon est fermé : l'équipe ne peut plus rejouer ensemble.";
        if (!possible) {
            std::vector<std::string> gone;
            for (int i = 0; i < static_cast<int>(setup_.seats.size()); ++i)
                if (i != setup_.localSeat && ag.goneSeat(i)) gone.push_back(setup_.seats[static_cast<size_t>(i)].name);
            if (gone.size() == 1) return gone.front() + " a quitté le salon : l'équipe ne peut plus rejouer ensemble.";
            return "Des joueurs ont quitté le salon : l'équipe ne peut plus rejouer ensemble.";
        }
        return wantAgain_ ? "En attente des autres joueurs : la partie repart dès que toute l'équipe a cliqué « Rejouer »."
                          : "Rejouer : le même niveau repart avec la même équipe dès que chacun a cliqué « Rejouer ».";
    }

    /// What « Rejouer en équipe » does online and on the local network (the host or the others), "" on one PC.
    std::string againNote() const {
        if (setup_.mode == CoopSetup::Mode::SamePc) return {};
        const bool host = setup_.localSeat == 0;
        if (setup_.mode == CoopSetup::Mode::Online)
            return host ? "Rejouer : retour au salon sur ce niveau, créez un salon et réinvitez l'équipe."
                        : "Rejouer : retour au salon, acceptez l'invitation de l'hôte quand il relance la partie.";
        return host ? "Rejouer : retour au salon sur ce niveau, hébergez la partie, l'équipe la rejoint."
                    : "Rejouer : retour au salon, rejoignez la partie quand l'hôte l'héberge à nouveau.";
    }

    /// « Rejouer en équipe »: one PC, a new attempt for the whole team at once; online and on the local network, the lobby on
    /// this level, in the same mode (the relay of this attempt is over; the next one starts there for everyone).
    void playAgain() {
        if (againAsked_) return;  // once (the fade): never two new attempts
        refreshRematch();
        if (rematch_.offered) {
            // 2.131: a toggle — this player waits for the others (clicking again cancels); the relay starts the new
            // attempt once every player asked (update(): takeRestart).
            if (!link_ || !rematchPossible(rematch_.again)) return;
            wantAgain_ = !wantAgain_;
            link_->askAgain(wantAgain_);
            return;
        }
        againAsked_ = true;
        if (setup_.mode == CoopSetup::Mode::SamePc) restart();
        else backToLobby();
    }

    /// 2.131: the new attempt the relay started for the whole team (every player asked « Rejouer »): the same level, the
    /// same seats, the same room and link; its own attempt (a new place in the ranking), seed and input delay.
    void playNewAttempt(const CoopRestart& next) {
        if (againAsked_) return;
        againAsked_ = true;
        CoopSetup again = setup_;
        again.seed = next.seed;
        again.attemptId = next.attemptId;
        again.inputDelay = next.inputDelay;
        g_.app.switchScene(makeCoopGame(g_, std::move(again), std::move(link_)), 0.3f);
    }

    void restart() {
        CoopSetup again = setup_;
        again.attemptId = makeUuidV4();  // a new attempt (its own place in the race)
        g_.app.replaceTop(makeCoopGame(g_, again, std::make_unique<LocalCoopLink>(static_cast<int>(again.seats.size()))), 0.3f);
    }
    void backToLobby() {
        // 2.144 (docs/COOP.md « Partie suspendue »): a network game left while it goes on: its world is kept for the rejoin
        // window (the team waits for this player, HOLD), the lobby offers « Revenir dans la partie ».
        if (!keepMe_ && (keepable() || (reconnecting_ && !ended_))) {
            keepForRejoin();
            return;
        }
        CoopSetup previous = setup_;
        if (ended_ && aborted_.empty()) {
            // An attempt that is over (finished or the whole team down) has no relay to come back into: the lobby offers
            // « Revenir dans la partie » only for a game left or cut while it goes on (the same level and mode are kept).
            previous.roomId.clear();
            previous.address.clear();
        }
        g_.app.switchScene(makeCoopLobby(g_, std::move(previous)), 0.3f);
    }

    // ------------------------------------------------------------ 2.144: a held game (docs/COOP.md « Partie suspendue »)

    NetCoopLink* netLink() const { return dynamic_cast<NetCoopLink*>(link_.get()); }

    /// Whether this game keeps its world when its player leaves or loses the link: a network game going on, its relay
    /// keeping the steps for it (kFeatureResume), never the PC that hosts on the local network (its relay goes with it).
    bool keepable() const {
        const NetCoopLink* net = netLink();
        if (!net || setup_.mode == CoopSetup::Mode::SamePc || setup_.localSeat < 0 || ended_ || catching_ || !world_) return false;
        if (setup_.mode == CoopSetup::Mode::Lan && (setup_.address.empty() || setup_.address == "127.0.0.1")) return false;
        if (setup_.mode == CoopSetup::Mode::Online && setup_.roomId.empty()) return false;
        return net->resumeSupported() && net->go().has_value();
    }

    std::string keptKey() const { return setup_.mode == CoopSetup::Mode::Online ? "online:" + setup_.roomId : "lan:" + setup_.address; }

public:
    /// What this game asks its relay when it comes back: the steps from its world's, its next input, its attempt.
    coopnet::ResumeAsk resumeAsk() const {
        coopnet::ResumeAsk a;
        a.from = tick_;
        a.inputsFrom = sentUpTo_ == UINT32_MAX ? tick_ + static_cast<uint32_t>(setup_.inputDelay) : sentUpTo_ + 1;
        a.attempt = setup_.attemptId;
        return a;
    }

    /// The link back (its GO came with RESUME): the game goes on from its world's step.
    void adopt(std::unique_ptr<NetCoopLink> link) {
        link_ = std::move(link);
        reconnecting_ = false;
        back_.reset();
        holdShown_ = false;
        if (link_->joinedLate()) startCatchUp();  // a room that gave standby frames meanwhile: the gap, off the main thread
    }

    void onDiscard(std::unique_ptr<Scene>& self) override {
        if (!keepMe_) return;
        keepMe_ = false;
        wasKept_ = true;
        g_.keptGame = std::move(self);  // kept for its rejoin window (main.cpp frees it after; one world at most)
    }

private:
    void keepForRejoin() {
        const uint64_t now = SDL_GetTicks();
        g_.keptGame.reset();
        g_.keptGameKey = keptKey();
        g_.keptGameSeat = setup_.localSeat;
        // The relay's wait (kHoldMs) from now, and a margin: never freed here while the relay still waits for it.
        g_.keptGameUntil = reconnecting_ ? keptUntil_ : now + coopnet::kHoldMs + 5000;
        keepMe_ = true;
        reconnecting_ = false;
        back_.reset();
        paused_ = false;
        if (NetCoopLink* net = netLink()) net->close();  // LEAVE: the others see this player left (the same wait)
        CoopSetup previous = setup_;
        g_.app.switchScene(makeCoopLobby(g_, std::move(previous)), 0.3f);
    }

    void resumeEnter() {
        diag::setContext("mode", "coop_online");
        diag::setContext("players", static_cast<int64_t>(setup_.seats.size()));
        if (const LevelEntry* e = g_.content.level(setup_.levelId); e && !e->assetRoot.empty() && !mounted_) {
            g_.app.resources().pushMount(e->assetRoot);
            mounted_ = true;
        }
        reloadKeys();
    }

    void startCatchUp() {
        catching_ = true;
        workerDone_ = false;
        catchUpFailed_ = false;
        world_->setQuiet(true);
        try {
            worker_ = std::thread(COSMIC_THREAD_BODY([this] { catchUp(); }));
        } catch (const std::exception& e) {
            Log::warn("Rattrapage de la partie impossible : {}", e.what());
            catchUpFailed_ = true;
            workerDone_ = true;
        }
    }

    /// The link died while the game goes on: the world waits as it is, a new link asks for the steps from its step
    /// (every 2 s while the relay still waits for this player).
    void startReconnect() {
        reconnecting_ = true;
        paused_ = false;
        keptUntil_ = SDL_GetTicks() + coopnet::kHoldMs + 5000;
        retryAt_ = 0;
        reconnectNote_.clear();
        g_.ui.setFocus("coop/lost/lobby");
    }

    void updateReconnect() {
        if (!reconnecting_ || ended_) return;
        const uint64_t now = SDL_GetTicks();
        if (back_) {
            back_->update(0.0f);
            if (back_->go() && back_->resumed()) {
                adopt(std::move(back_));
                return;
            }
            const int code = back_->endCode();
            if (code == static_cast<int>(coopnet::EndReason::Settled) || code == static_cast<int>(coopnet::EndReason::NoResume)) {
                giveUp(back_->endReason());  // the team went on: this game can no longer be rejoined
                return;
            }
            const bool lanRefused = setup_.mode == CoopSetup::Mode::Lan && !back_->error().empty();
            if (lanRefused) {
                giveUp("Le PC qui héberge la partie ne répond plus : cette partie ne peut plus être rejointe.");
                return;
            }
            if (!back_->error().empty() || !back_->endReason().empty()) {
                back_.reset();
                retryAt_ = now + 2000;
            }
        }
        if (now >= keptUntil_) {
            giveUp("La liaison n'est pas revenue à temps : l'équipe a continué sans vous, cette partie ne peut plus être rejointe.");
            return;
        }
        if (!back_ && !connectingBack_ && now >= retryAt_) connectBack();
    }

    void connectBack() {
        const coopnet::ResumeAsk ask = resumeAsk();
        const std::string name = setup_.seats[static_cast<size_t>(setup_.localSeat)].name;
        const std::string account = g_.online.loggedIn() ? g_.online.playerId() : std::string();
        const auto seat = static_cast<uint8_t>(setup_.localSeat);
        if (setup_.mode == CoopSetup::Mode::Lan) {
            back_ = std::make_unique<NetCoopLink>(makeLanTransport(setup_.address, net::kLanPort), name, seat, account);
            back_->setResume(ask);
            back_->start();
            return;
        }
        connectingBack_ = true;
        const std::string room = setup_.roomId;
        g_.online.freshAccess([this, ask, name, account, seat, room, life = std::weak_ptr<int>(life_)](const std::string& token, const std::string& url) {
            if (life.expired()) return;
            connectingBack_ = false;
            if (!reconnecting_ || ended_) return;
            if (token.empty() || url.empty()) {
                retryAt_ = SDL_GetTicks() + 2000;
                return;
            }
            back_ = std::make_unique<NetCoopLink>(makeWebSocketTransport(url + "/api/v1/coop/rooms/" + room + "/socket", token), name, seat, account);
            back_->setResume(ask);
            back_->start();
        });
    }

    void giveUp(const std::string& why) {
        reconnecting_ = false;
        back_.reset();
        ended_ = true;
        aborted_ = why;
        g_.ui.setFocus("coopend/lobby");
    }

    /// « Liaison perdue »: the world as it stopped, the countdown of the relay's wait, « Retour au salon » (the world kept
    /// for « Revenir dans la partie » there).
    void drawReconnect() {
        UIContext& ui = g_.ui;
        ui.dim(Color{2, 4, 10, 170});
        const uint64_t now = SDL_GetTicks();
        const int left = now >= keptUntil_ ? 0 : static_cast<int>((keptUntil_ - now + 999) / 1000);
        Rect box = centred(ui.s(720), ui.s(270));
        ui.panel(box, true, 16);
        const float pad = ui.s(32);
        const std::string title = "Liaison perdue";
        ui.label(title, {box.center().x, box.y + ui.s(44)}, ui.fitFont(title, FontFace::Title, 34, box.w - 2 * pad), ui.theme().warm, Align::Center,
                 FontFace::Title, VAlign::Middle);
        const std::string l1 = "Reconnexion au relais… (" + std::to_string(left) + " s)";
        ui.label(l1, {box.center().x, box.y + ui.s(96)}, ui.fitFont(l1, FontFace::Body, 22, box.w - 2 * pad), ui.theme().text, Align::Center, FontFace::Body,
                 VAlign::Middle);
        const std::string l2 = "La partie est suspendue pour toute l'équipe : vous reprenez exactement où vous étiez.";
        ui.label(l2, {box.center().x, box.y + ui.s(136)}, ui.fitFont(l2, FontFace::Body, 18, box.w - 2 * pad), ui.theme().textDim, Align::Center,
                 FontFace::Body, VAlign::Middle);
        const Rect b{box.center().x - ui.s(170), box.bottom() - ui.s(84), ui.s(340), ui.s(56)};
        if (ui.button("coop/lost/lobby", b, "Retour au salon") || ui.backPressed()) backToLobby();
    }

    /// The players of the team away (HOLD): who, why, the seconds before the team goes on without them, and « Continuer
    /// sans … » (through the relay: every game settles the seat at the same step).
    void drawHold() {
        NetCoopLink* net = netLink();
        if (!net || net->holds().empty()) return;
        UIContext& ui = g_.ui;
        const auto& holds = net->holds();
        const float pad = ui.s(28), rowH = ui.s(52), btnW = ui.s(300);
        Rect box = centred(ui.s(760), ui.s(118) + rowH * static_cast<float>(holds.size()));
        box.y = ui.s(110);
        ui.panel(box, true, 16);
        const std::string title = "Partie suspendue";
        ui.label(title, {box.center().x, box.y + ui.s(36)}, ui.fitFont(title, FontFace::Title, 30, box.w - 2 * pad), ui.theme().warm, Align::Center,
                 FontFace::Title, VAlign::Middle);
        const std::string sub = "L'équipe attend : personne ne bouge, le chrono est arrêté.";
        ui.label(sub, {box.center().x, box.y + ui.s(72)}, ui.fitFont(sub, FontFace::Body, 17, box.w - 2 * pad), ui.theme().textDim, Align::Center,
                 FontFace::Body, VAlign::Middle);
        float y = box.y + ui.s(100);
        int k = 0;
        for (const coopnet::HoldSeat& h : holds) {
            const std::string who = h.seat < setup_.seats.size() ? setup_.seats[h.seat].name : std::string("Joueur");
            const int left = std::max(0, net->holdSecondsLeft(h.seat));
            const std::string why = (h.reason == coopnet::kHoldLeft ? who + " a quitté la partie" : who + " a perdu la liaison") + " · reprise sans lui dans " +
                                    std::to_string(left) + " s";
            const Rect text{box.x + pad, y, box.w - 3 * pad - btnW, rowH - ui.s(8)};
            ui.label(why, {text.x, text.y + text.h * 0.5f}, ui.fitFont(why, FontFace::Body, 18, text.w), ui.theme().text, Align::Left, FontFace::Body,
                     VAlign::Middle);
            const std::string label = "Continuer sans " + who;
            const Rect b{box.right() - pad - btnW, y, btnW, rowH - ui.s(8)};
            UIContext::ButtonStyle bs;
            bs.small = true;  // the button fits its text to its width itself
            if (ui.button("coop/hold/settle" + std::to_string(k), b, label, bs)) net->settle(h.seat);
            y += rowH;
            ++k;
        }
    }

    std::unique_ptr<NetCoopLink> back_;  // 2.144: the link coming back (its GO with RESUME not come yet)
    bool reconnecting_ = false, connectingBack_ = false, keepMe_ = false, holdShown_ = false, wasKept_ = false;
    uint64_t keptUntil_ = 0, retryAt_ = 0;
    std::string reconnectNote_;

    GameServices& g_;
    CoopSetup setup_;
    std::unique_ptr<CoopLink> link_;
    LevelData level_;
    std::unique_ptr<GameWorld> world_;
    GameRenderer renderer_;
    Hud hud_;
    FpsPill fps_;  // 2.132: « Afficher les FPS »
    std::vector<TexturePtr> suits_;
    std::vector<CompanionLook> companionLooks_;    // 2.163: a seat's companion (none: none)
    std::vector<CompanionFollower> companions_;

    /// 2.163 (display only): each companion follows its player, glad of the team's shards, sad at its falls.
    void updateCompanions(float dt) {
        const RunStats& rs = world_->stats();
        const bool won = world_->state() == WorldState::Outro || world_->state() == WorldState::Completed;
        for (size_t i = 0; i < companions_.size() && static_cast<int>(i) < world_->teamSize(); ++i) {
            if (!companionLooks_[i].shown()) continue;
            const Player& pl = world_->playerAt(static_cast<int>(i));
            companions_[i].update(pl.center(), pl.facing, pl.box.h, dt, rs.collectibles(), rs.deaths, won);
        }
    }
    std::vector<std::unique_ptr<LocalPad>> pads_;
    std::vector<InputScript> scripts_;  // 2.70: a capture's seats (docs/BUILDING.md)
    std::vector<std::optional<Vec2>> spawns_;
    int viewSeat_ = -1;  // 2.131, a capture (--coop-view): the seat whose online screen is shown
    // 2.65, one PC: each player's device, whether the team goes on without it, the pause of a
    // device missing, the free pads (A takes a place), each player's power keys.
    std::vector<LocalDevice> devices_;
    std::vector<uint8_t> dropped_;
    UnplugPause unplug_;
    bool unplugShown_ = false;
    bool unplugConfirmQuit_ = false;
    std::string unplugMsg_;
    std::map<SDL_JoystickID, std::unique_ptr<LocalPad>> spare_;
    std::vector<SDL_JoystickID> reserved_;
    std::vector<PowerKeyMap> seatKeys_;
    std::vector<std::string> batteryNotes_;
    float batteryTimer_ = 0.0f;
    std::vector<RaceTracker> trackers_;
    std::future<LevelProgressTrack> trackFuture_;
    std::future<std::vector<Vec2>> routeFuture_;
    PowerKeyMap powerKeys_;
    ReplayRecorder recorder_;  // the team replay (format 5)
    std::shared_ptr<ReplayData> replay_;
    std::vector<InputFrame> frame_;  // the team frame of the step (kept: no allocation per step)
    std::vector<std::pair<int, InputFrame>> localFrames_;
    std::thread worker_;  // the catch-up after a reconnection
    std::atomic<bool> stopWorker_{false}, workerDone_{false}, catchUpFailed_{false};
    std::atomic<uint32_t> progress_{0};
    bool catching_ = false;
    uint32_t tick_ = 0;
    uint32_t sentUpTo_ = UINT32_MAX;
    float waiting_ = 0.0f;
    float skipHold_ = 0.0f;
    bool mounted_ = false, loadFailed_ = false;
    std::string loadError_;
    bool paused_ = false;
    PauseMenu pauseMenu_;            // 2.113: the redesigned pause
    std::string pauseResumeFocus_;   // 2.113: the row of the pause a screen opened over it was opened from
    LevelProgressTrack routeTrack_;  // 2.113: the pause's « Parcours »
    // Rules of cooperation 5: the power's choice of each seat of this computer (its next frame), whether it was given
    // (the window stays closed until the offer goes: the input delay), the seat whose window is open.
    std::vector<uint8_t> pendingChoices_, choiceSent_;
    int chooser_ = -1;
    bool choiceOpen_ = false;
    bool keysOpen_ = false;  // a keys screen opened from the pause (online: the game goes on under it)
    int pauseSeat_ = 0;      // one PC: the player who opened the pause (their keys first)
    bool againAsked_ = false;  // « Rejouer en équipe » chosen (once)
    bool wantAgain_ = false;    // 2.131: online / local network, this player asked « Rejouer » (the toggle)
    bool rematchLost_ = false;  // 2.131: « Rejouer » became unusable (a player left): the focus moved once
    struct Rematch {
        bool offered = false;  // the toggle (else one PC's at once, or a relay before 2.131's lobby)
        bool closed = false;   // the room no longer answers (its relay closed)
        CoopAgain again;
    } rematch_;  // 2.131: refreshRematch()
    bool ended_ = false, completed_ = false;
    WorldView view_;  // 2.77.2: the view drawn this frame (where the soul of a player down is)
    Rect lastBanner_, lastWaitPanel_;  // 2.129: where they were drawn at the last frame (the bosses' floating bars keep off)
    float endTime_ = 0.0f, endScore_ = 0.0f;
    std::string aborted_;
    std::string rankNote_;
    std::string levelHash_;  // the fingerprint the team replay carries
    std::string boardLine_;  // 2.63.5: the best team of the level's Duo / Trio board
    std::shared_ptr<int> life_ = std::make_shared<int>(0);
};

}  // namespace

std::unique_ptr<Scene> makeCoopGame(GameServices& g, CoopSetup setup, std::unique_ptr<CoopLink> link) {
    return std::make_unique<CoopGameScene>(g, std::move(setup), std::move(link));
}

bool keptCoopGame(GameServices& g, const std::string& key, int seat, coopnet::ResumeAsk* ask) {
    auto* kept = dynamic_cast<CoopGameScene*>(g.keptGame.get());
    if (!kept || g.keptGameKey != key || g.keptGameSeat != seat || SDL_GetTicks() >= g.keptGameUntil) return false;
    if (ask) *ask = kept->resumeAsk();
    return true;
}

std::unique_ptr<Scene> resumeCoopGame(GameServices& g, std::unique_ptr<NetCoopLink> link) {
    auto* kept = dynamic_cast<CoopGameScene*>(g.keptGame.get());
    if (!kept || !link) return nullptr;
    kept->adopt(std::move(link));
    return std::move(g.keptGame);
}

std::unique_ptr<Scene> makeCoopCapture(GameServices& g, CoopCapture capture) {
    CoopSetup setup;
    setup.mode = CoopSetup::Mode::SamePc;
    setup.levelId = capture.levelId;
    const int n = std::clamp(capture.players, 2, 3);
    for (int i = 0; i < n; ++i) {
        CoopSeat seat;
        seat.name = "Joueur " + std::to_string(i + 1);
        // Player 1 keeps the keyboard when it has no script; the others play their scripts only.
        seat.device = i == 0 ? CoopSeat::Device::Keyboard : CoopSeat::Device::Remote;
        seat.color = coopColor(i);
        setup.seats.push_back(seat);
    }
    auto scene = std::make_unique<CoopGameScene>(g, std::move(setup), std::make_unique<LocalCoopLink>(n));
    scene->setCapture(capture);
    return scene;
}

}  // namespace cosmic
