// 2.65: the combat of a raid instance (docs/RAIDS.md, maquette « Combat »): up to 8 players of a
// group in lockstep through the instance's relay (the CoopRoom in raid mode), from zone to zone
// of the branch « BRAS DROIT ». The simulation is raid::RaidRun; this screen only connects, sends
// this computer's inputs, steps the frames the relay gives (with the branch's state of each step),
// sends the run's reports to the server (its consensus decides) and draws the raid's HUD:
//
// * the minimap at the top (this player, the group, the enemies, the objectives, the passages
//   and doors, the magma flow);
// * the group panel at the left (8 rows: name, hearts, state; the revivals of the zone);
// * the zone's objectives at the right, with their progress (generators, the pair of bellows),
//   the alerts of the group and of the branch under them;
// * the danger (the magma flow announced, then on) in the middle, the network at the bottom.
//
// Every text is measured into the room left by what is placed before it (raidui::fit / wrap):
// nothing overlaps. The pause never stops the group (lockstep): it only hides the game.
//
// 2.68 (phase 3): the gigaboss PYROCLAST in the Main: its vents drawn over the arena (closed,
// open, announced, throwing magma, the hold of each), its carapace, its objectives (vents k / N,
// the weak point bare, allies to revive), this player's contributions at the bottom right, the
// reports of its phases and of the contributions' tables, and the card of its fall (« Résultats
// du raid »). An administrator's test (ADMINISTRATION › Raids › « Tester Asterion »): the same
// screen, solo and local (no relay), never reported, badge « TEST ADMIN · non classé ».
//
// 2.74 (phase 7): a link to the relay that dies while the group plays (no END: a network cut, the
// relay restarted) is connected again by the screen itself during the 60 s the relay keeps the seat
// (raid::Reconnect: at once, then 1, 2, 4, 8 s apart); each attempt is a return (the history
// replayed off the main thread, then REJOIN). The world stays shown under a « Liaison perdue »
// card meanwhile; after 60 s the seat is free and the screen says so.
// 2.72 (docs/RAIDS.md §15): the HUD placed by the player (Paramètres › HUD › « Raids »:
// RaidHudLayout, drawn by ui/online/RaidHud), the minimap in textures and its large map
// (Action::RaidMap: M, View / Back; display only, the group keeps playing), the off-screen arrows
// of the solo levels (enemies met, the ambush's), and the test played as a real instance
// (raid::TestSession: the branch's state kept from zone to zone as RAID_STATE gives it, the
// simulated players « Joueur simulé N » on their seats, seen, named, in their colours).
// 2.75 (docs/RAIDS.md §19): « Ce qu'il reste à faire » (RaidHudElement::Remaining: the zone's
// requirements ticked from the validated state, the branch's zones still to finish, those to take
// back after a group fell), what each zone misses on the large map, and a zone finished: a card with
// its sound for every player of the instance at the same step, its « Tableau des contributions »
// (raid::RaidRun::finishes, counted in the simulation), reported to the server like the other tables.
// 2.75.5 (docs/RAIDS.md §21): no card opens by itself during the game any more. A zone finished, the
// group eliminated, a zone taken back, a gigaboss fallen, a link of the titan: a short notification
// (ui/online/RaidMenu, never a key nor the focus taken), and the raid's menu with what is left, the zones'
// tables, the journal, the group and the titan; this player's inputs neutral while it is open, as in the
// pause. §42 (the user's wish): that menu is reached from the pause only (« Menu du raid »; the full
// raid's simulation: its panel, which has its sections too): no key (Tab, L3) and no HUD button any more.
// 2.80 (docs/RAIDS.md « Tester avec des joueurs invités »): an administrator's test with invited players (one zone or the whole raid):
// the administrator creates it on the server at the launch (raidTests.ts), starts its relay on seat 0
// and sends the invitations (ui/online/RaidTestGuests: invited, cancelled, « Invincible » and group
// changed from the pause); an invited player who accepted joins it (RaidTestJoin), catches up, then
// plays on the seat of a simulated player. Every computer steps the same test (raid::stepRelayed: the
// relay's frames and its places at each step, the simulated players computed alike); never reported.
// 2.95 (docs/RAIDS.md §39): the raid's chat, as in Minecraft (ui/online/RaidChatUi, its place in the raids' HUD):
// « Groupe » through the instance's relay, « Raid » through the event's room on the server; a local test keeps
// it here (« TEST LOCAL — rien n'est envoyé ») with the simulated players' thoughts as lines « IA ». This player's
// inputs are neutral while they type (raidmenu::Hold::chat); down or eliminated, they still read and write.

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <memory>
#include <set>
#include <thread>

#include "engine/core/DiagState.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/I18n.h"
#include "engine/core/Log.h"
#include "engine/core/Perf.h"
#include "engine/core/Tasks.h"
#include "engine/input/InputScript.h"
#include "engine/rendering/Renderer.h"
#include "game/GameServices.h"
#include "game/coop/CoopTransport.h"
#include "game/coop/NetCoopLink.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameRenderer.h"
#include "game/gameplay/Hud.h"
#include "game/gameplay/InputReport.h"
#include "game/online/Clans.h"
#include "game/online/Raids.h"
#include "game/powers/PowerKeys.h"
#include "game/raid/RaidCatalog.h"
#include "game/raid/RaidChat.h"
#include "game/raid/RaidRun.h"
#include "game/raid/AsterionHeartRoutine.h"
#include "game/gameplay/ArenaStyles.h"
#include "ui/screens/ArenaEntry.h"
#include "ui/screens/AsterionFilm.h"
#include "ui/screens/HorlogerFilm.h"
#include "game/raid/RaidTest.h"
#include "game/raid/RaidSimulation.h"
#include "game/raid/RaidTestRelay.h"
#include "game/online/AsterionBody.h"
#include "ui/widgets/CompanionView.h"
#include "ui/widgets/AsterionFigure.h"
#include "game/raid/ZoneGoals.h"
#include "game/raid/ArenaCamera.h"
#include "game/raid/Reconnect.h"
#include "game/gameplay/EnemyArrows.h"
#include "game/gameplay/EnemyArrowsDraw.h"
#include "game/gameplay/TeamArrows.h"
#include "game/gameplay/entities/Entities.h"
#include "engine/resources/ResourceManager.h"
#include "saves/Settings.h"
#include "ui/online/RaidBotsUi.h"
#include "ui/online/RaidChatUi.h"
#include "ui/online/RaidHud.h"
#include "ui/online/HorlogerView.h"
#include "ui/online/ContribBoard.h"
#include "ui/online/ContribTable.h"
#include "ui/screens/BossStoryScene.h"
#include "game/content/BossStories.h"
#include "game/content/WorldAssets.h"
#include "game/raid/Horloger.h"
#include "engine/core/MemoryHolders.h"
#include "engine/core/Paths.h"
#include "engine/core/SystemStats.h"
#include "ui/online/RaidMenu.h"
#include "ui/online/RaidTestGuests.h"
#include "ui/online/RaidWidgets.h"
#include "ui/widgets/CosmicStyle2.h"
#include "ui/widgets/FpsPill.h"
#include "ui/widgets/Glyphs.h"
#include "ui/screens/DownedView.h"
#include "ui/screens/PassageWaitView.h"
#include "ui/screens/RaidMarkArt.h"
#include "ui/screens/PauseMenu.h"
#include "ui/screens/LevelPowerKeysScene.h"
#include "ui/screens/LoadingScreen.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/PowerChoiceScene.h"
#include "ui/screens/RaidSpectator.h"

namespace cosmic {

namespace {

using namespace raidui;

const Color kMe{255, 210, 122, 255};
const Color kSimPanelFill{16, 22, 46, 255};  // 2.79: the raid's panel, opaque (nothing of the game under its texts)
const Color kMate{124, 240, 240, 255};
const Color kEnemy{255, 106, 106, 255};
const Color kViolet{201, 168, 255, 255};
const Color kDanger{255, 74, 74, 255};

/// Eight colours of the group (names over the players): this computer's player wears gold.
Color seatColor(int seat, int local) {
    static const Color kSeats[8] = {{62, 230, 214, 255},  {255, 122, 184, 255}, {124, 240, 168, 255}, {159, 216, 255, 255},
                                    {255, 176, 74, 255},  {201, 168, 255, 255}, {255, 236, 140, 255}, {255, 138, 138, 255}};
    return seat == local ? kMe : kSeats[std::clamp(seat, 0, 7)];
}

std::string hex16(uint64_t v) {
    char b[24];
    std::snprintf(b, sizeof b, "%016llx", static_cast<unsigned long long>(v));
    return b;
}

class RaidGameScene : public Scene, public PowerChoiceHost {
public:
    RaidGameScene(GameServices& g, RaidEntry entry) : g_(g), entry_(std::move(entry)) {}
    /// 2.68: an administrator's test (solo, local, never reported).
    RaidGameScene(GameServices& g, RaidTestSetup t) : g_(g), test_(true), testSetup_(std::move(t)) {
        entry_.clanTag = "TEST";
        entry_.group = 1;
        lobby_ = testSetup_.lobby;  // 2.144
        if (!testSetup_.capture) invited(testSetup_.guests);  // 2.80
    }
    /// 2.77: « Simuler un raid complet » (local, every branch and the heart, never anything sent).
    RaidGameScene(GameServices& g, RaidSimSetup s) : g_(g), test_(true) {
        simSetup_ = s;
        simMode_ = true;
        entry_.clanTag = "TEST";
        entry_.group = 1;
        testSetup_.capture = s.capture;
        testSetup_.invincible = s.invincible;
        lobby_ = s.lobby;  // 2.144
        if (!s.capture) invited(s.guests);  // 2.80
    }
    /// 2.80: an invited player joins the administrator's test they accepted (its settings, the server's copy).
    RaidGameScene(GameServices& g, RaidTestJoin j) : g_(g), test_(true) {
        entry_.clanTag = "TEST";
        entry_.group = 1;
        join_ = j;  // 2.144: built again from it (its settings changed in the lobby, the test relaunched)
        relay_.on = true;
        relay_.testId = j.testId;
        relay_.fingerprint = j.fingerprint;
        relay_.adminName = j.adminName;
        relay_.shown = std::max(0, j.group);
        if (auto c = raid::RelayedTestConfig::fromJson(j.mode, j.config)) relay_.config = *c;
        else relay_.bad = true;
        simMode_ = relay_.config.fullRaid;
        const raid::RelayedTestConfig& c = relay_.config;
        testSetup_.branch = c.branch;
        testSetup_.zone = c.zone;
        testSetup_.players = c.players;
        testSetup_.startPhase = c.startPhase;
        testSetup_.parts = c.parts;
        testSetup_.relics = c.relics;
        testSetup_.skill = c.skill;
        testSetup_.difficulty = c.difficulty;  // titan 13
        simSetup_.difficulty = c.difficulty;
        testSetup_.invincible = false;  // the administrator's, not this player's
        testSetup_.botsInvincible = c.botsInvincible;
        simSetup_.raid = c.raid;              // raid 2
        simSetup_.players = c.raidPlayers;    // §41: over seven groups
        simSetup_.fullGroups = c.fullGroups;  // 2.77.3
        simSetup_.skill = c.skill;
        simSetup_.invincible = c.invincible;
        simSetup_.botsInvincible = c.botsInvincible;
        simSetup_.background = 1;
    }

    /// 2.80: the players chosen in the test's settings: the test goes through the server (else it stays local). 2.144: or
    /// its lobby opened from the settings (the invitations already sent).
    void invited(const std::vector<RaidTestGuest>& guests) {
        if (guests.empty() && lobby_.testId.empty()) return;
        relay_.on = true;
        relay_.admin = true;
        guests_ = std::make_unique<RaidTestGuests>(g_);
        guests_->setChosen(guests);
    }

    /// 2.144: the same test built again on this computer from step 0 — the administrator relaunched it (« Relancer avec »), or
    /// its settings changed in its lobby — its link to the relay (and the administrator's window of invited players) carried
    /// over: nothing of the last world stays, nothing is sent again.
    std::unique_ptr<RaidGameScene> rebuilt(std::optional<RaidTestJoin> join = std::nullopt) {
        std::unique_ptr<RaidGameScene> next;
        if (!relay_.admin) next = std::make_unique<RaidGameScene>(g_, join ? *join : join_);
        else if (simMode_) next = std::make_unique<RaidGameScene>(g_, simSetup_);
        else next = std::make_unique<RaidGameScene>(g_, testSetup_);
        next->relay_.on = true;
        next->relay_.admin = relay_.admin;
        next->relay_.testId = relay_.testId;
        next->relay_.carried = true;
        next->relay_.startSent = true;
        next->relay_.readySent = false;
        next->lobby_ = RaidTestLobby{};
        stopWorker_ = true;
        if (worker_.joinable()) worker_.join();
        next->link_ = std::move(link_);
        if (guests_) next->guests_ = std::move(guests_);
        handedOver_ = true;
        return next;
    }

    ~RaidGameScene() override {
        stopWorker_ = true;
        if (worker_.joinable()) worker_.join();
        if (link_) link_->close();
    }

    bool holdsNotifications() const override { return true; }
    /// 0305: an online invitation shows meanwhile as a small banner clear of the raid's HUD and panels, this player and the
    /// boss, as the last frame drew them (none over the pause, a menu, the map, the end or a simulation watched).
    bool notificationAvoid(std::vector<Rect>& out) const override {
        if (!bannerOk_) return false;
        for (const Rect& r : bannerAvoid_)
            if (!r.empty()) out.push_back(r);
        return true;
    }
    // 2.75: the armory's power choice (PowerChoiceScene over the combat, which never stops).
    GameWorld* world() override { return run_ && !catching_ ? &run_->world() : nullptr; }
    const PowerKeyMap& powerKeys() const override { return powerKeys_; }
    void answerPowerOffer(uint8_t choice) override {
        pendingChoice_ = choice;
        choiceSent_ = true;  // rules of cooperation 5: answered, the window stays closed until the offer goes
    }
    // Rules of cooperation 5: only this player waits (set aside); the game goes on under the window.
    int offerSeat() const override { return local_ >= 0 ? local_ : 0; }
    bool worldGoesOn() const override { return true; }
    /// 2.95: the AI plays this computer's seat (the administrator AFK or « l'IA joue pour moi », a free seat):
    /// a tablet it walks on is answered by the AI in its frame (TestBots::choice), never by a window that
    /// would hold the zone's world (an offer stops it) and the player's keys (which end the AFK).
    bool offerAnsweredByAi() const override {
        const raid::TestSession* ts = shownSession();
        return local_ == 0 && ts && ts->aiPlaysSeatZero();
    }
    // 2.75.5: the pointer comes back with the raid's menu, and while the mouse moves (the HUD's button).
    bool hidesCursor() const override {
        return run_ && !catching_ && !connecting_ && !paused_ && !ended_ && !overlay_.wantsPointer() && clock_ - pointerAt_ > 2.5f && !bigMap_ &&
               !reconnect_.active() && !spec_.on && simPanel_ < 0 && !guestsOpen() && !(relay_.on && !relay_.started);
    }

    void onEnter() override {
        g_.keptGame.reset();  // 2.144: another game starts: the coop game kept for its rejoin window is freed (memory)
        diag::setContext("mode", simMode_ ? "raid_test" : "raid");  // 2.132: for the reports (DiagState.h)
        diag::setContext("sim_step", int64_t{0});
        branch_ = raid::Branch::builtin(entry_.branch);
        if (simMode_) {
            beginSim();
            if (relay_.on) beginRelay();  // 2.80
            return;
        }
        if (test_) {
            beginTest();
            if (relay_.on) beginRelay();  // 2.80
            return;
        }
        if (!branch_) {
            fail_ = "Les zones du raid sont introuvables dans les données du jeu : réinstallez le jeu.";
            return;
        }
        ownBranch_ = entry_.branch;
        // §42: back while the group's branch is finished (the server's spectator link): spectators of the other groups.
        if (entry_.finished) {
            finished_ = true;
            ownInstance_ = entry_.instanceId;
        }
        g_.ui.setFocus("raidgame/start");
        // §43: Asterion's film at the player's first entry into this event's arena, before they are placed in its instance
        // (which plays on meanwhile: they join it when the film ends or is skipped); never again in this event (noted at
        // once: a reconnection does not play it again). Not in a world of L'Horloger: not Asterion's raid.
        if (!(branch_ && branch_->horloger()) && asterionfilm::arenaIntroDue(g_, entry_.eventId)) {
            asterionfilm::arenaIntroSeen(g_, entry_.eventId);
            if (auto film = asterionfilm::makeArenaIntro(g_, [this, life = std::weak_ptr<int>(life_)](bool) {
                    if (!life.expired() && !link_ && !connecting_) connect();
                })) {
                g_.app.pushScene(std::move(film));
                return;
            }
        }
        connect();
    }

    /// A link to the instance's relay (a fresh access token each time). 2.74: also each attempt of
    /// an automatic reconnection (the catch-up of the previous link stopped first: it reads that link).
    void connect() {
        connecting_ = true;
        g_.online.freshAccess([this, life = std::weak_ptr<int>(life_)](const std::string& token, const std::string& url) {
            if (life.expired()) return;
            connecting_ = false;
            if (token.empty() || url.empty()) {
                if (reconnect_.active()) reconnect_.failed(clock_);  // offline for now: the next attempt
                else fail_ = "Connectez-vous à Cosmic Online pour combattre dans le raid.";
                return;
            }
            // 2.144: a return with the world kept at its step (the relay said it can): only the steps since it come.
            const bool keep = reconnect_.active() && resumeOk_ && run_ && run_ == ownRun_.get() && !catchUpFailed_;
            stopCatchUp(keep);
            std::optional<coopnet::ResumeAsk> ask;
            if (keep && run_) ask = coopnet::ResumeAsk{tick_, sentUpTo_ == UINT32_MAX ? tick_ : sentUpTo_ + 1, goAttempt_};
            if (link_) link_->close();
            // 2.75: a spectator's socket only watches (?watch=1: never a seat; the server decides anyway).
            const bool watch = entry_.spectator || watchSeat_ >= 0;
            link_ = std::make_unique<NetCoopLink>(makeWebSocketTransport(url + "/api/v1/raids/instances/" + entry_.instanceId + "/socket" + (watch ? "?watch=1" : ""), token),
                                                  g_.online.username(), 255, g_.online.playerId());
            if (ask && !watch) link_->setResume(*ask);
            link_->start();
            fresh_ = reconnect_.active();
        });
    }

    /// 2.74: stops a catch-up under way (its thread reads the link and the world). 2.144: `keep`, a reconnection with the
    /// world kept: a catch-up stopped leaves it at its step (every step before it played), to go on from there.
    void stopCatchUp(bool keep = false) {
        if (worker_.joinable()) {
            stopWorker_ = true;
            worker_.join();
        }
        stopWorker_ = false;
        workerDone_ = false;
        rejoinDue_ = false;  // 2.142: a new link says its own return
        if (catching_ && keep) {
            catching_ = false;  // the world stays quiet at its step: the return's catch-up goes on from it
        } else if (catching_) {
            // An unfinished catch-up: its world was never shown; the next GO makes a new one.
            catching_ = false;
            run_ = nullptr;
            ownRun_.reset();
        }
    }

    /// 2.74: the link died while the group plays (no END): connect again by itself while the relay
    /// keeps the seat (60 s), each attempt a return (catch-up, REJOIN); after that, say it is over.
    void updateReconnect() {
        if (reconnect_.expired(clock_)) {
            reconnect_.back();
            stopCatchUp();
            ended_ = true;
            endReason_ = raid::Reconnect::gaveUp();
            g_.ui.setFocus("raidgame/end/map");
            return;
        }
        if (fresh_ && link_) {
            if (link_->go()) {
                begin();  // back in the instance: the history, then its return
                return;
            }
            if (!link_->endReason().empty() && !link_->connectionLost()) {
                // The relay refused this return (its seat was freed, the instance is full or over).
                reconnect_.back();
                fresh_ = false;
                ended_ = true;
                endReason_ = link_->endReason();
                g_.ui.setFocus("raidgame/end/map");
                return;
            }
            if (!link_->error().empty() || link_->connectionLost()) {
                reconnect_.failed(clock_);
                fresh_ = false;
            }
        }
        if (!connecting_ && !fresh_ && reconnect_.due(clock_)) connect();
    }

    /// The raid never stops: under the keys screens its pause opens, it goes on (frames sent, the others playing).
    bool updatesWhenCovered() const override { return keysOpen_; }

    void onResume() override {
        if (!keysOpen_) return;
        // Back from « Touches de ce niveau » or the commands: the keys as the settings hold them now, on the row that opened it.
        keysOpen_ = false;
        g_.app.input().setBindings(g_.settings.input);
        if (run_ && !catching_) powerKeys_ = levelPowerKeys(ownWorld(run_->world()).level(), g_.content, g_.settings.input, &g_.powerKeyOverrides);
        g_.app.input().consumePlayerInput();
        if (!pauseResume_.empty()) g_.ui.setFocus(pauseResume_);
        pauseResume_.clear();
    }

    void onExit() override {
        for (const char* k : {"mode", "players", "sim_step"}) diag::clearContext(k);
        if (chat_.open) g_.ui.stopEditing();  // 2.95: the text input never outlives the screen
        // Raid 2 (docs/HORLOGER.md): an administrator's local test of a world: what it did there stays for the session (the
        // Dôme shows its repair, the next test of the world starts from it). Never sent.
        if (test_ && run_ && branch_ && branch_->horloger()) {
            raid::localMasks()[branch_->part] |= run_->mask();
            raid::noteLocalRepair(branch_->part, branch_->repaired(raid::localMasks()[branch_->part]));  // l'Innommé's order
        }
        g_.app.input().clearPowerSlotKeys();
        g_.app.input().setBindings(g_.settings.input);
        g_.app.resources().unpinAll();  // 2.143.1: the zone's images released as any others' once the screen is left
    }

    // ------------------------------------------------------------------ the game

    void begin() {
        const auto& go = *link_->go();
        int difficulty = raid::kDifficultyDefault;  // titan 13: the event's (« 3.13.d4 »)
        if (go.level != branch_->levelId() || !raid::readLevelHash(go.hash, branch_->levelHash(), difficulty)) {
            fail_ = "Ce raid se joue avec une autre version de la branche : mettez le jeu à jour.";
            return;
        }
        if (reconnect_.active() && run_ && run_ == ownRun_.get() && link_->resumed()) {
            // 2.144: back with the world kept at its step (frozen meanwhile): only the steps played since come, off the main
            // thread and quiet, then its return (REJOIN); never the history from step 0.
            reconnect_.back();
            fresh_ = false;
            rejoining_ = true;
            waiting_ = 0.0f;
            progress_ = tick_;
            local_ = link_->seat();
            note("RÉSEAU · Liaison rétablie : la partie reprend où vous l'aviez laissée", kGreen);
            if (link_->joinedLate()) {
                catching_ = true;
                run_->setQuiet(true);
                startWorker([this] { catchUp(); });
            } else {
                rejoining_ = false;
                zoneReady();
            }
            return;
        }
        if (reconnect_.active()) {
            // 2.74: back after a lost link: a new world, the whole history replayed (never the old one). 2.144: only when
            // the relay cannot resume (a server before it) or no world was kept.
            reconnect_.back();
            fresh_ = false;
            rejoining_ = true;
            stopCatchUp();
            tick_ = 0;
            sentUpTo_ = UINT32_MAX;
            serial_ = -1;
            waiting_ = 0.0f;
            progress_ = 0;
            note("RÉSEAU · Liaison rétablie : retour dans l'instance", kGreen);
        }
        local_ = link_->seat();
        resumeOk_ = link_->resumeSupported();  // 2.144: a lost link comes back with the world kept
        goAttempt_ = go.attempt;
        ResourceManager& res = g_.app.resources();
        WorldServices ws{res, g_.app.audio(), g_.content, &g_.app.input(), g_.settings.graphics.screenShake,
                         g_.settings.graphics.particleQuality == 0 ? 0.4f : g_.settings.graphics.particleQuality == 1 ? 0.7f : 1.0f};
        ownRun_ = std::make_unique<raid::RaidRun>(ws, *branch_, go.players);
        ownRun_->setDifficulty(difficulty);  // titan 13: the same on every computer of the instance
        ownRun_->setSeed(static_cast<uint32_t>(go.seed ^ (go.seed >> 32)));  // Archives: the registers' sequences (the GO's)
        ownRun_->setRuleSeed(raid::RaidRun::ruleSeedOf(go.seed));  // le Cadran: its rooms' rules, the same for the whole instance
        ownRun_->setWorldOrder(entry_.order);  // raid « L'Horloger »: l'Innommé's phases (the server's order of repair)
        run_ = ownRun_.get();
        watchedRun_ = nullptr;  // 2.75.5: a new run: what it holds once caught up is no news
        run_->setCameraFollow(watchSeat_ >= 0 ? watchSeat_ : local_);  // 2.75: a spectator follows the player watched
        // 2.75: the armory first (each player picks their powers), else a group taking a wiped zone again starts there.
        if (!run_->begin(link_->raidStateAt(0), entry_.startZone > 0 ? entry_.startZone : raid::RaidRun::kArmory)) {
            fail_ = "Impossible de charger la première zone du raid.";
            run_ = nullptr;
            ownRun_.reset();
            return;
        }
        hud_.setRaidView(true);
        if (link_->joinedLate()) {
            // A late join or a return: the steps given so far, off the main thread, quiet.
            catching_ = true;
            run_->setQuiet(true);
            startWorker([this] { catchUp(); });
        } else {
            zoneReady();
        }
    }

    /// 2.68: an administrator's test: the branch and zone chosen, alone on this computer; 2.72: as a
    /// real instance (raid::TestSession): the simulated players on seats 1 .. players − 1 (the others
    /// vacant), the branch's state kept from zone to zone as RAID_STATE gives it, never reported.
    void beginTest() {
        branch_ = raid::Branch::byId(testSetup_.branch);  // raid 2: a world of the Horloger too
        for (const raid::Branch* b : raid::Branch::testable())  // raid « L'Horloger »: the trial arenas too (Branch::trials)
            if (!branch_ && (b->id == testSetup_.branch || (testSetup_.capture && b->part == testSetup_.branch))) branch_ = b;  // 2.70: « bras_droit » too
        // 2.70: a capture for the documentation (--raid-test, headless only) needs no account. 2.80: a player
        // invited to the test (an administrator or not) joins it.
        if (!g_.online.isAdmin() && !testSetup_.capture && !(relay_.on && !relay_.admin)) {
            fail_ = "Réservé aux administrateurs connectés à Cosmic Online.";
            return;
        }
        if (relay_.bad) {
            fail_ = "Les réglages de ce test sont illisibles pour cette version du jeu : mettez le jeu à jour.";
            return;
        }
        if (!branch_ || !branch_->zone(testSetup_.zone == raid::RaidRun::kArmory ? 0 : testSetup_.zone)) {  // 2.75: the armory too
            fail_ = "Cette branche ou cette zone est introuvable dans les données du jeu.";
            return;
        }
        local_ = relay_.on && !relay_.admin ? -1 : 0;  // 2.80: an invited player has their seat once in the test
        ResourceManager& res = g_.app.resources();
        WorldServices ws{res, g_.app.audio(), g_.content, &g_.app.input(), g_.settings.graphics.screenShake,
                         g_.settings.graphics.particleQuality == 0 ? 0.4f : g_.settings.graphics.particleQuality == 1 ? 0.7f : 1.0f};
        // 2.80: built the same way on every computer of a relayed test (raid::buildZoneTest: the heart's parts
        // simulated as fallen and its relics too).
        raid::RelayedTestConfig c;
        if (relay_.on && !relay_.admin) {
            c = relay_.config;
        } else {
            c.branch = branch_->id;
            c.zone = testSetup_.zone;
            c.players = testSetup_.players;
            c.startPhase = testSetup_.startPhase;
            c.parts = testSetup_.parts;
            c.relics = testSetup_.relics;
            c.skill = testSetup_.skill;
            c.difficulty = testSetup_.difficulty;  // titan 13
            c.invincible = testSetup_.invincible;
            c.botsInvincible = testSetup_.botsInvincible;  // « Joueurs simulés invincibles » (a test only)
            if (branch_->horloger() && !relay_.on) c.state = raid::localMasks()[branch_->part];  // raid 2: the session's world
            if (!relay_.on) c.ruleSeed = testSetup_.ruleSeed;  // le Cadran: its rooms' rules, dealt for this attempt
            if (branch_->horloger() && !relay_.on)
                if (const raid::Horloger* h = raid::Horloger::builtin()) c.order = raid::localOrder(*h);  // l'Innommé's phases
            relay_.config = c;
        }
        session_ = raid::buildZoneTest(ws, c);
        if (!session_) {
            fail_ = "Impossible de charger la zone du test.";
            run_ = nullptr;
            return;
        }
        run_ = &session_->run();
        run_->setCameraFollow(local_ >= 0 ? local_ : 0);
        if (testSetup_.capture && testSetup_.adminBot) session_->setAdminBot(true);  // raid « L'Horloger », captures (--raid-bot)
        // 2.70, a capture: each seat's script, and where it appears.
        scripts_.assign(raid::kMaxInstancePlayers, InputScript{});
        for (size_t k = 0; k < testSetup_.scripts.size() && k < scripts_.size(); ++k) scripts_[k].parse(testSetup_.scripts[k]);
        GameWorld& w = run_->world();
        for (size_t k = 0; k < testSetup_.spawns.size() && static_cast<int>(k) < w.teamSize(); ++k)
            if (testSetup_.spawns[k]) w.restoreMember(static_cast<int>(k), w.carryOf(static_cast<int>(k)), *testSetup_.spawns[k]);
        hud_.setRaidView(true);
        zoneReady();
    }

    /// 2.79: the order chosen on the wheel, on this player's frame of the step (raid::TestSession takes it there:
    /// the same frames give the same test), once.
    void withPendingOrder(InputFrame& f) {
        if (!pendingOrder_) return;
        f = raid::bots::withOrder(f, pendingOrder_->first, pendingOrder_->second);
        pendingOrder_.reset();
    }

    /// 2.79: the test session this computer gives orders to (its own test, or the group it plays in the full raid).
    raid::TestSession* orderedSession() {
        if (relay_.on && !relay_.admin) return nullptr;  // 2.80: only the administrator of a test gives orders
        if (session_) return session_.get();
        if (sim_ && sim_->seated()) return sim_->group(sim_->viewed()).session.get();
        return nullptr;
    }
    const raid::TestSession* shownSession() const {
        if (session_) return session_.get();
        if (sim_) return sim_->group(shownGroup()).session.get();  // 2.80: the group this computer shows
        return nullptr;
    }

    /// 2.79: the wheel's keys this frame (open, choose, act), the thoughts' key.
    void updateWheel(float dt) {
        if (!test_ || !run_) return;
        GameWorld& w = run_->world();
        const bool allowed = !ended_ && !paused_ && !overlay_.menu.isOpen() && !chat_.open && !bigMap_ && g_.app.topScene() == this && simPanel_ < 0 &&
                             orderedSession() != nullptr && !(!scripts_.empty() && scripts_[0].active());
        const Vec2 me = local_ >= 0 && local_ < w.teamSize() ? w.playerAt(local_).feet() : w.level().bounds.center();
        const botsui::WheelResult r = botsui::handleWheel(g_.ui, g_.app.input(), wheel_, allowed, g_.settings.gameplay.raidHud.thoughts, view_, me, dt);
        // The thoughts' key: in a test, watching a group of the full raid too (no order then: no place in it).
        const bool thoughtsKey = !wheel_.open && !ended_ && !paused_ && !chat_.open && g_.app.topScene() == this && shownSession() != nullptr &&
                                 g_.app.input().menuPressed(Action::BotThoughts);
        if (r.toggleThoughts || thoughtsKey) {
            g_.settings.gameplay.raidHud.thoughts = !g_.settings.gameplay.raidHud.thoughts;
            g_.saveSettings();
        }
        if (r.order) pendingOrder_ = std::make_pair(r.kind, r.markAt ? r.at : me);
    }

    /// 2.79: the bubbles over the simulated players in view (their role, what they do, how they move), out of the
    /// names over the players, of the HUD and of every character.
    void drawBotThoughts(GameWorld& w, const WorldView& view) {
        const raid::TestSession* ts = shownSession();
        if (!ts || !g_.settings.gameplay.raidHud.thoughts || bigMap_) return;
        UIContext& ui = g_.ui;
        const Rect screen{0.0f, 0.0f, ui.screenW(), ui.screenH()};
        std::vector<botsui::ThoughtView> in;
        std::vector<Rect> bodies;
        const uint32_t seats = ts->bots().seats();
        for (int i = 0; i < w.teamSize(); ++i) {
            if (w.member(i).presence != GameWorld::Presence::Playing || !w.playerAt(i).alive()) continue;
            const Rect body = view.toScreen(w.playerAt(i).box);
            bodies.push_back(body);
            if (!((seats >> i) & 1u) || !body.intersects(screen)) continue;
            const raid::bots::Thought& t = ts->bots().thought(i);
            botsui::ThoughtView v;
            v.seat = i;
            v.body = body;
            v.color = seatColor(i, local_);
            v.role = raid::bots::roleName(t.role);
            v.intent = t.intent;
            v.move = t.move;
            v.order = t.order;
            in.push_back(std::move(v));
        }
        std::vector<Rect> avoid = hud_.teamLabelRects();
        for (const Rect& r : hudRects_) avoid.push_back(r);
        for (const Rect& r : hud_.titleRects()) avoid.push_back(r);  // a guardian's phase, its rage
        for (const Rect& r : arrowRects_) avoid.push_back(r);        // the arrows on the border and their counts
        for (const Rect& r : markLabels_) avoid.push_back(r);        // the labels of the gigaboss's marks (« LIBÉREZ-LE »…)
        botsui::drawThoughts(ui, botsui::layoutThoughts(ui, in, avoid, bodies, screen));
    }

    /// 2.79: the keys of the wheel, under it.
    std::string wheelKeys() {
        const std::string key = actionKey(g_.app.input(), Action::BotOrders);
        return "Stick, flèches ou souris : choisir · Valider ou clic : donner l'ordre · " + std::string(key.empty() ? "Retour" : key + " ou Retour") +
               " : fermer · Le jeu continue.";
    }

    /// 2.68: one step of a test: this computer's input on seat 0 (neutral while paused: the pause
    /// never stops the world); 2.72: the simulated players on theirs (TestSession, playing on during
    /// the pause and the large map), the free seats vacant.
    void stepTest() {
        const PlayerInput in = g_.app.input().consumePlayerInput();
        // 2.72: a film over the combat holds this player only; 2.75.5: the raid's menu too (never a notification).
        InputFrame f = overlay_.frame(!scripts_.empty() && scripts_[0].active() ? scripts_[0].next() : in, paused_ || wheel_.open, g_.app.topScene() != this, false);
        const GameWorld& ow = run_->world();
        const bool offer = ow.powerOfferFor(0) != nullptr;  // rules of cooperation 5: seat 0's own (it alone waits)
        if (offer && (!scripts_.empty() && scripts_[0].active())) f.choice = InputFrame::kChoiceLeave;  // a capture
        else if (offer && pendingChoice_ != 0) {  // 2.75: the armory's choice window
            f.choice = pendingChoice_;
            pendingChoice_ = 0;
        }
        // 2.70, a capture: a seat with a script plays it (in place of its simulated player, 2.72).
        std::vector<std::pair<int, InputFrame>> scripted;
        for (size_t k = 1; k < scripts_.size(); ++k)
            if (scripts_[k].active()) {
                InputFrame sf = InputFrame::fromPlayerInput(scripts_[k].next());
                if (ow.powerOfferFor(static_cast<int>(k))) sf.choice = InputFrame::kChoiceLeave;
                scripted.push_back({static_cast<int>(k), sf});
            }
        withPendingOrder(f);  // 2.79: an order of the wheel rides on this frame
        session_->step(f, scripted);  // never reports anything
        ++tick_;
        if (const int z = run_->zoneFinishedNow()) zoneDone(z);  // 2.75
        if (testSetup_.openContrib && !contribShown_ && !run_->finishes().empty()) {
            // 2.78, a capture (--raid-contrib): the table over the menu, as the player would open it.
            contribShown_ = true;
            overlay_.menu.open(raidmenu::Section::Zones);
            contribOpen_ = true;
            contribView_ = contrib::View{};
            contribView_.choose(ownPart());
            if (branch_->horloger()) contribView_.expanded = 0;  // raid 2: the first row opened (the missions of its player)
        }
        if (run_->wipedNow()) groupWiped();  // 2.75.1
        if (run_->gigaboss().fellNow()) gigabossFell();  // 2.75.5: a notification (no results: a test is never reported)
        if (run_->heartWonNow()) playVictory();  // 2.74: a test's fall is its victory (never reported)
        if (run_->repairedNow()) playRepair();   // raid 2: the world repaired (its film, its portal)
        watchBranch(true);  // 2.75.5
        if (run_->zoneSerial() != serial_) zoneReady();
    }

    // ------------------------------------------------------------------ 2.80: the test relayed to invited players

    /// The administrator's window of the invited players, or (2.144) an invited player's « Joueurs du test » (read only).
    bool guestsOpen() const { return (guests_ && guests_->isOpen()) || playersOpen_; }

    // ------------------------------------------------------------------ 2.144: the test's lobby (an invited player)

    /// The test as its players see it (GET /raid-tests/{id}/lobby: the administrator, the invited players' names, groups and
    /// states), every 3 s while this player waits in its lobby or reads « Joueurs du test » in the pause.
    void pollTestLobby(float dt) {
        lobbyPollIn_ -= dt;
        if (lobbyPollIn_ > 0.0f || lobbyBusy_ || relay_.testId.empty() || handedOver_) return;
        lobbyPollIn_ = 3.0f;
        lobbyBusy_ = true;
        g_.online.get("/api/v1/raid-tests/" + relay_.testId + "/lobby", OnlineService::guard(life_, [this](const ApiResult& r) {
                          lobbyBusy_ = false;
                          if (!r.ok || r.fromCache || handedOver_) return;
                          lobbyView_ = r.data;
                          if (!relay_.started) followLobby(false);
                      }),
                      false);
    }

    /// Its settings changed in the lobby (their revision): the test built again from them, the link carried (« prêt » again
    /// once built). `forced`: the relay's GO named other settings than this game's.
    void followLobby(bool forced) {
        const Json t = jfield(lobbyView_, "test", Json::object());
        const Json me = jfield(lobbyView_, "me", Json::object());
        if (me.is_object() && me.contains("group")) {
            join_.group = std::max(0, jget<int>(me, "group", join_.group));
            if (!relay_.started) relay_.shown = join_.group;
        }
        const int rev = jget<int>(t, "config_rev", join_.rev);
        if ((rev == join_.rev && !forced) || g_.app.topScene() != this) return;
        if (rev == join_.rev || !t.contains("config")) {
            fail_ = "Ce test a changé pendant votre attente : acceptez une nouvelle invitation.";
            return;
        }
        RaidTestJoin j = join_;
        j.mode = jstr(t, "mode", j.mode);
        j.config = jfield(t, "config", j.config);
        j.fingerprint = jstr(t, "fingerprint", j.fingerprint);
        j.rev = rev;
        g_.app.replaceTop(rebuilt(j), 0.2f);
    }

    /// 2.144: GO named other settings than those built here: the lobby read now, the test built again from it.
    void refetchLobby() {
        relay_.refetching = true;
        g_.online.get("/api/v1/raid-tests/" + relay_.testId + "/lobby", OnlineService::guard(life_, [this](const ApiResult& r) {
                          if (handedOver_) return;
                          relay_.refetching = false;
                          if (!r.ok) {
                              fail_ = "Ce test a changé pendant votre attente et n'a pas pu être relu : " + r.message;
                              return;
                          }
                          lobbyView_ = r.data;
                          followLobby(true);
                      }),
                      false);
    }

    /// 2.144, the administrator: a player who accepted after the launch waits for the next one: told once (the pause's
    /// window of invited players relaunches the test with them).
    void noteWaiting() {
        std::set<std::string> now;
        const Json lobby = link_->lobby();
        if (lobby.is_object())
            for (const Json& w : jfield(lobby, "waiting", Json::array())) {
                const std::string account = jstr(w, "account"), name = jstr(w, "name");
                if (account.empty()) continue;
                now.insert(account);
                if (!waitingNoted_.count(account)) note(name + " attend le prochain lancement : « Relancer avec " + name + " » dans la pause, Joueurs invités", kGold);
            }
        waitingNoted_ = std::move(now);
    }

    /// The state of an invited player as the test's players read it (French).
    static std::string rosterState(const Json& inv) {
        const std::string st = jstr(inv, "status");
        if (st == "pending") return "invitation envoyée";
        if (st == "declined") return "refusée";
        if (st == "expired") return "expirée";
        if (st == "cancelled") return "annulée";
        if (st != "accepted") return st;
        if (jget<bool>(inv, "waiting", false)) return "attend le prochain lancement";
        const Json playing = jfield(inv, "playing", Json());
        if (playing.is_object()) return jget<bool>(playing, "connected", false) ? "en jeu" : "hors ligne";
        const Json lobby = jfield(inv, "lobby", Json());
        if (lobby.is_object() && jget<bool>(lobby, "connected", false)) return jget<bool>(lobby, "ready", false) ? "prêt" : "en chargement";
        return "hors ligne";
    }

    std::string rosterGroup(int g) const {
        if (!relay_.config.fullRaid) return {};
        if (sim_ && g >= 0 && g < static_cast<int>(sim_->groups().size())) return sim_->groups()[static_cast<size_t>(g)]->name;
        return "Groupe " + std::to_string(g + 1);
    }

    /// The invited players' list in `area` (scrolled when it is too short): each name, their group (the whole raid), their
    /// state; read only.
    void drawRoster(const Rect& area) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        const Json list = jfield(lobbyView_, "invitations", Json::array());
        if (!list.is_array() || list.empty()) {
            const auto lines = wrap(ui, lobbyView_.is_object() ? "Personne d'autre n'est invité pour l'instant." : "Chargement de la liste…", FontFace::Body, 15,
                                    area.w, 2);
            drawLines(ui, lines, {area.x, area.y + ui.s(4)}, 15, ui.s(21), kDim);
            return;
        }
        const float rowH = ui.s(38), gap = ui.s(6);
        ui.beginScroll("roster", area, static_cast<float>(list.size()) * (rowH + gap));
        float y = area.y - ui.scrollOffset();
        for (const Json& inv : list) {
            const Rect row{area.x, y, area.w - ui.s(14), rowH};
            y += rowH + gap;
            if (row.bottom() < area.y || row.y > area.bottom()) continue;
            art.panel(row, ui.s(8), Color{22, 28, 60, 255});
            const float pad = ui.s(10), in = row.w - pad * 2;
            const std::string state = rosterState(inv);
            const std::string group = rosterGroup(jget<int>(inv, "group", 0));
            const float stateW = std::min(in * 0.38f, textW(ui, state, 13, FontFace::Bold) + ui.s(22));
            const Rect pill{row.right() - pad - stateW, row.y + ui.s(5), stateW, rowH - ui.s(10)};
            const float groupW = group.empty() ? 0.0f : std::min(in * 0.25f, textW(ui, group, 14) + ui.s(12));
            const Rect gr{pill.x - ui.s(8) - groupW, row.y, groupW, rowH};
            const Rect name{row.x + pad, row.y, std::max(0.0f, (group.empty() ? pill.x : gr.x) - ui.s(8) - row.x - pad), rowH};
            {
                i18n::Verbatim words;  // the player's own name
                fit(ui, jstr(jfield(inv, "player", Json::object()), "username"), {name.x, name.center().y}, 15, name.w, kText, FontFace::Bold, Align::Left, true);
            }
            if (!group.empty()) fit(ui, group, {gr.x, gr.center().y}, 14, gr.w, kDim);
            const bool good = state == "prêt" || state == "en jeu";
            art.panel(pill, ui.s(8), good ? Color{30, 92, 64, 255} : Color{70, 60, 30, 255});
            fit(ui, state, pill.center(), 13, pill.w - ui.s(14), good ? kGreen : kGold, FontFace::Bold, Align::Center);
        }
        ui.endScroll();
    }

    /// 2.144 (docs/RAIDS.md « Tester avec des joueurs invités »): « Salle d'attente du test »: an invited player who accepted
    /// waits here for the administrator's « Lancer » (their game builds the test meanwhile and says « prêt »), or, the test
    /// launched before they came, for its next launch (« Partie en cours »). Every line measured into the box.
    void drawTestLobby() {
        UIContext& ui = g_.ui;
        const float W = ui.screenW(), H = ui.screenH();
        const Rect box{W * 0.5f - std::min(ui.s(760), W - ui.s(32)) * 0.5f, H * 0.5f - std::min(ui.s(620), H - ui.s(32)) * 0.5f, std::min(ui.s(760), W - ui.s(32)),
                       std::min(ui.s(620), H - ui.s(32))};
        ui.panel(box, true, 16);
        const float pad = ui.s(28), x = box.x + pad, w = box.w - pad * 2;
        float y = box.y + ui.s(22);
        fit(ui, "SALLE D'ATTENTE DU TEST", {x, y + ui.s(18)}, 26, w, kGold, FontFace::Title);
        y += ui.s(46);
        const Json t = jfield(lobbyView_, "test", Json::object());
        const bool horloger = jstr(t, "raid") == "horloger" || (branch_ && branch_->horloger()) || relay_.config.raid == "horloger";
        const std::string kind = std::string(horloger ? "L'Horloger" : "Asterion") + " · " + (relay_.config.fullRaid ? "raid complet simulé" : "une zone");
        fit(ui, kind, {x, y + ui.s(11)}, 18, w, kText, FontFace::Bold);
        y += ui.s(28);
        const Json admin = jfield(t, "admin", Json::object());
        const std::string adminName = jstr(admin, "username", relay_.adminName);
        const std::string who = adminName.empty() ? std::string("Administrateur du test")
                                                  : "Administrateur : " + adminName + (jget<bool>(admin, "connected", false) ? " · connecté" : " · pas encore dans le test");
        fit(ui, who, {x, y + ui.s(10)}, 15, w, kDim);
        y += ui.s(24);
        const std::string group = rosterGroup(join_.group);
        fit(ui, group.empty() ? std::string("Votre place : dans la zone, à la place d'un joueur simulé") : "Votre place : " + group + ", à la place d'un joueur simulé",
            {x, y + ui.s(10)}, 15, w, kDim);
        y += ui.s(30);
        std::string line;
        Color c = kText;
        if (!fail_.empty()) {
            line = fail_;
            c = kDanger;
        } else if (link_ && link_->waitingLaunch()) {
            line = "Partie en cours : vous entrerez au prochain lancement de l'administrateur, qui est prévenu (jamais en rattrapant la partie).";
            c = kGold;
        } else if (connecting_ || !link_ || link_->connecting()) {
            line = "Connexion au test…";
        } else if (relay_.readySent) {
            line = "Prêt : le test commence pour tous, au même instant, dès que l'administrateur le lance.";
            c = kGreen;
        } else {
            line = "Préparation du test sur cet ordinateur (le monde et ses images)…";
        }
        const auto lines = wrap(ui, line, FontFace::Bold, 16, w, 3);
        y += drawLines(ui, lines, {x, y}, 16, ui.s(23), c, FontFace::Bold) + ui.s(12);
        fit(ui, "JOUEURS INVITÉS", {x, y + ui.s(10)}, 15, w, kText, FontFace::Bold);
        y += ui.s(28);
        const float bh = ui.s(50), by = box.bottom() - ui.s(22) - bh;
        drawRoster({x, y, w, std::max(0.0f, by - ui.s(14) - y)});
        const std::string quit = "Quitter";
        const float bw = std::min(w, std::max(ui.s(240), textW(ui, quit, 20, FontFace::Bold) + ui.s(60)));
        UIContext::ButtonStyle bs;
        bs.fontSize = ui.fitFont(quit, FontFace::Bold, 20, bw - ui.s(24), 0.6f);
        if (ui.button("lobby/quit", {box.center().x - bw * 0.5f, by, bw, bh}, quit, bs) || ui.backPressed()) leave();
    }

    /// 2.144: « Joueurs du test » (an invited player's pause): the same list, read only, over the test (which goes on).
    void drawPlayersWindow() {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        const float W = ui.screenW(), H = ui.screenH();
        const float bw = std::min(ui.s(700), W - ui.s(32)), bhh = std::min(ui.s(520), H - ui.s(32));
        const Rect box{(W - bw) * 0.5f, (H - bhh) * 0.5f, bw, bhh};
        art.flat({0, 0, W, H}, 0.0f, Color{2, 4, 12, 160});
        ui.panel(box, true, 16);
        const float pad = ui.s(26), x = box.x + pad, w = box.w - pad * 2;
        const std::string close = "Fermer";
        const float cw = std::min(w * 0.35f, std::max(ui.s(130), textW(ui, close, 18, FontFace::Bold) + ui.s(40)));
        const Rect cr{box.right() - pad - cw, box.y + ui.s(16), cw, ui.s(44)};
        fit(ui, "JOUEURS DU TEST", {x, cr.center().y}, 24, cr.x - ui.s(16) - x, kGold, FontFace::Title);
        ui.pushId("players");
        UIContext::ButtonStyle cs;
        cs.small = true;
        cs.fontSize = ui.fitFont(close, FontFace::Bold, 18, cw - ui.s(20), 0.55f);
        const bool closeNow = ui.button("close", cr, close, cs);
        float y = cr.bottom() + ui.s(12);
        const std::string adminName = jstr(jfield(jfield(lobbyView_, "test", Json::object()), "admin", Json::object()), "username", relay_.adminName);
        if (!adminName.empty()) fit(ui, "Administrateur : " + adminName, {x, y + ui.s(10)}, 15, w, kDim);
        y += ui.s(30);
        drawRoster({x, y, w, std::max(0.0f, box.bottom() - pad - y)});
        ui.popId();
        if (closeNow || ui.backPressed()) playersOpen_ = false;
    }

    /// The administrator's window of the invited players (from the pause): the test's groups, their own group first.
    void openGuests() {
        if (!guests_) return;
        guests_->setShape(groupNames(), relay_.config.seatsPerGroup());
        guests_->setDefaultGroup(sim_ ? shownGroup() : 0);
        guests_->open();
    }

    std::vector<std::string> groupNames() const {
        std::vector<std::string> out;
        if (sim_)
            for (const auto& g : sim_->groups()) out.push_back(g->name);
        if (out.empty()) out.push_back("Groupe 1");
        return out;
    }

    /// The test goes through the server: the administrator opens it there (its relay, then the invitations
    /// leave); an invited player's game checks that it can play it, then connects to it.
    void beginRelay() {
        if (!fail_.empty() || !run_) return;
        if (!relay_.admin) {
            if (relay_.fingerprint != raid::testFingerprint()) {
                fail_ = "Ce test se joue avec une autre version du jeu ou de ses règles : mettez le jeu à jour.";
                return;
            }
            if (!relay_.carried) connectRelay();  // 2.144: a rebuilt test keeps its link
            return;
        }
        relay_.fingerprint = raid::testFingerprint();
        guests_->setShape(groupNames(), relay_.config.seatsPerGroup());
        if (relay_.carried) return;  // 2.144: relaunched: the relay's GO is already here
        if (!lobby_.testId.empty()) {
            launchLobby();  // 2.144: opened from the settings, its invited players waiting in its lobby
            return;
        }
        g_.online.send("POST", "/api/v1/admin/raid-tests",
                       {{"mode", relay_.config.mode()}, {"config", relay_.config.toJson()}, {"fingerprint", relay_.fingerprint}},
                       OnlineService::guard(life_, [this](const ApiResult& r) {
                           const std::string id = r.ok ? jstr(jfield(r.data, "test", Json::object()), "id") : std::string();
                           if (id.empty()) {
                               fail_ = "Le test avec joueurs invités n'a pas pu être ouvert sur le serveur : " +
                                       (r.ok ? std::string("réponse illisible.") : r.message);
                               return;
                           }
                           relay_.testId = id;
                           connectRelay();
                       }));
    }

    /// 2.144: the test opened from its settings: the settings this screen plays sent first when the server has others (its
    /// lobby's games build them again), then « Lancer » (POST /launch), then its relay started at step 0 for everyone.
    void launchLobby() {
        relay_.testId = lobby_.testId;
        guests_->attach(relay_.testId);  // the invited players' states at once (the pause's window)
        auto launch = [this] {
            g_.online.send("POST", "/api/v1/admin/raid-tests/" + relay_.testId + "/launch", {{"fingerprint", relay_.fingerprint}},
                           OnlineService::guard(life_, [this](const ApiResult& r) {
                               if (!r.ok) {
                                   fail_ = "Le test n'a pas pu être lancé : " + r.message;
                                   return;
                               }
                               connectRelay();
                           }));
        };
        if (lobby_.mode == relay_.config.mode() && lobby_.config == relay_.config.toJson()) return launch();
        g_.online.send("POST", "/api/v1/admin/raid-tests/" + relay_.testId + "/config",
                       {{"mode", relay_.config.mode()}, {"config", relay_.config.toJson()}, {"fingerprint", relay_.fingerprint}},
                       OnlineService::guard(life_, [this, launch](const ApiResult& r) {
                           if (!r.ok) {
                               fail_ = "Le test n'a pas pu être lancé : " + r.message;
                               return;
                           }
                           launch();
                       }));
    }

    /// The test's relay (2.144: during a reconnection, a return with the world kept at its step).
    void connectRelay() {
        connecting_ = true;
        g_.online.freshAccess([this, life = std::weak_ptr<int>(life_)](const std::string& token, const std::string& url) {
            if (life.expired()) return;
            connecting_ = false;
            if (token.empty() || url.empty()) {
                if (reconnect_.active()) return reconnect_.failed(clock_);  // offline for now: the next attempt
                fail_ = "Connectez-vous à Cosmic Online pour jouer un test avec des joueurs invités.";
                return;
            }
            std::optional<coopnet::ResumeAsk> ask;
            if (reconnect_.active()) {
                stopCatchUp(true);  // the world kept where it is (a catch-up under way stopped at its step)
                if (run_ && relay_.started) ask = coopnet::ResumeAsk{tick_, sentUpTo_ == UINT32_MAX ? tick_ : sentUpTo_ + 1, goAttempt_};
            }
            if (link_) link_->close();
            link_ = std::make_unique<NetCoopLink>(makeWebSocketTransport(url + "/api/v1/raid-tests/" + relay_.testId + "/socket", token), g_.online.username(),
                                                  255, g_.online.playerId());
            if (ask) link_->setResume(*ask);
            link_->start();
            fresh_ = reconnect_.active();
        });
    }

    /// 2.144: the link died during the test (no END): connected again by itself during the 60 s the relay keeps the seat,
    /// the world kept at its step (frozen meanwhile): only the steps since come (off the main thread), never step 0.
    void updateRelayReconnect() {
        if (reconnect_.expired(clock_)) {
            reconnect_.back();
            stopCatchUp();
            ended_ = true;
            endReason_ = "La liaison avec le test n'est pas revenue en 60 s : un joueur simulé a repris votre place, ce test ne peut plus être rejoint.";
            g_.ui.setFocus("raidgame/end/map");
            return;
        }
        if (fresh_ && link_) {
            if (link_->go()) {
                reconnect_.back();
                fresh_ = false;
                if (!link_->resumed()) {
                    ended_ = true;
                    endReason_ = "Ce test ne peut plus être rejoint : le monde gardé sur cet ordinateur n'est plus le sien.";
                    g_.ui.setFocus("raidgame/end/map");
                    return;
                }
                relay_.seat = link_->seat();
                note("RÉSEAU · Liaison rétablie : le test reprend où vous l'aviez laissé", kGreen);
                if (link_->joinedLate()) {
                    // The steps played meanwhile, from the world's own step, off the main thread, quiet.
                    rejoining_ = true;
                    catching_ = true;
                    setQuietAll(true);
                    stopWorker_ = false;
                    workerDone_ = false;
                    progress_ = tick_;
                    startWorker([this] { relayCatchUp(); });
                }
                return;
            }
            if (!link_->endReason().empty() && !link_->connectionLost()) {
                // The relay refused this return (the seat freed, the test over or relaunched).
                reconnect_.back();
                fresh_ = false;
                ended_ = true;
                endReason_ = link_->endReason();
                g_.ui.setFocus("raidgame/end/map");
                return;
            }
            if (!link_->error().empty() || link_->connectionLost()) {
                reconnect_.failed(clock_);
                fresh_ = false;
            }
        }
        if (!connecting_ && !fresh_ && reconnect_.due(clock_)) connectRelay();
    }

    void updateRelay(float dt) {
        if (guests_) {
            guests_->update(dt);
            if (sim_ && sim_->groups().size() != shapeGroups_) {  // a reinforcement: one more group to choose
                shapeGroups_ = sim_->groups().size();
                guests_->setShape(groupNames(), relay_.config.seatsPerGroup());
            }
        }
        if (!relay_.admin && relay_.on && !relay_.started) pollTestLobby(dt);  // 2.144: the waiting room's list
        else if (!relay_.admin && playersOpen_) pollTestLobby(dt);           // the pause's
        if (!link_) return;
        link_->update(dt);
        // 2.144: the link died during the test (no END): back with the world kept (updateRelayReconnect).
        if (relay_.started && !ended_ && !reconnect_.active() && link_->connectionLost() && run_ && relay_.resumeOk) {
            reconnect_.lost(clock_);
            g_.ui.setFocus("raidgame/reconnect/map");
        }
        if (reconnect_.active()) return updateRelayReconnect();
        if (relay_.started && !ended_) {
            // 2.144: the administrator relaunched the test (« Relancer avec »): built again from step 0, its link carried.
            CoopRestart again;
            if (g_.app.topScene() == this && link_->takeRestart(again)) {  // (a screen over it: once it is back on top)
                g_.app.replaceTop(rebuilt(), 0.2f);
                return;
            }
            if (relay_.admin) noteWaiting();
            if (relay_.admin && guests_ && guests_->takeRelaunch()) {
                if (link_->relaunchSupported()) link_->relaunch();
                else note("Ce serveur ne relance pas un test : mettez-le à jour.", kDanger);
            }
        }
        if (!relay_.admin && !relay_.started && !relay_.readySent && fail_.empty() && link_->connected() && link_->lobby().is_object() && run_ &&
            g_.app.resources().prefetchPending() == 0) {
            // 2.144: the test built here and its images loaded: « prêt » in the lobby (the administrator sees « 2/3 prêts »).
            link_->setReady(true);
            relay_.readySent = true;
        }
        // The administrator starts the test's relay on their seat (0) as soon as it answers; nobody else may.
        if (relay_.admin && !relay_.startSent && link_->connected() && link_->seat() == 0 && !link_->go() && link_->lobby().is_object()) {
            link_->startGame(raid::kMaxInstancePlayers);
            relay_.startSent = true;
        }
        if (!relay_.started && fail_.empty() && link_->go()) startRelay();
        if (!relay_.started && fail_.empty() && !link_->error().empty()) fail_ = link_->error();
        if (!link_->endReason().empty() && !ended_ && fail_.empty()) {
            // The relay's reason, said for a test.
            std::string why = link_->endReason();
            if (link_->endCode() == static_cast<int>(coopnet::EndReason::Finished))
                why = relay_.admin ? "Le test est terminé." : "L'administrateur a terminé le test.";
            else if (link_->endCode() == static_cast<int>(coopnet::EndReason::HostLeft))
                why = "L'administrateur n'est plus dans le test depuis 60 s : le test est terminé.";
            if (catching_ || !relay_.started) {
                // Over before this game was in it (removed, ended, refused): said on the waiting card.
                stopWorker_ = true;
                if (worker_.joinable()) worker_.join();
                stopWorker_ = false;
                catching_ = false;
                relay_.started = false;
                fail_ = why;
            } else {
                ended_ = true;
                endReason_ = why;
                g_.ui.setFocus("raidgame/end/map");
            }
        }
    }

    /// GO: the test's first step (the administrator), or the steps so far to catch up (an invited player).
    void startRelay() {
        const coopnet::GoInfo& go = *link_->go();
        if (go.hash != relay_.fingerprint || go.players != raid::kMaxInstancePlayers) {
            fail_ = "Ce test se joue avec une autre version du jeu ou de ses règles : mettez le jeu à jour.";
            link_->close();
            return;
        }
        if (!relay_.admin) {
            // 2.144: the settings this game built must be the relay's (« raid_test:<rev> »): changed meanwhile, the test is
            // built again from them (the link carried, its steps from 0 kept).
            const std::string want = join_.rev > 0 ? "raid_test:" + std::to_string(join_.rev) : std::string("raid_test");
            if (go.level != want && go.level.rfind("raid_test:", 0) == 0) {
                if (!relay_.refetching && g_.app.topScene() == this) refetchLobby();
                return;
            }
        }
        relay_.started = true;
        relay_.seat = link_->seat();
        relay_.resumeOk = link_->resumeSupported();  // 2.144: a lost link comes back with the world kept
        goAttempt_ = go.attempt;
        tick_ = 0;
        sentUpTo_ = UINT32_MAX;
        if (!relay_.admin) watchSeat_ = 0;  // the administrator's seat watched until this player has theirs
        if (relay_.admin) {
            guests_->attach(relay_.testId);  // the invitations chosen leave now
            note("TEST EN LIGNE · rien n'est compté : un joueur invité prend la place d'un joueur simulé", kGold);
        }
        if (link_->joinedLate()) {
            // The steps given so far, off the main thread, quiet (as a raid's late join).
            catching_ = true;
            setQuietAll(true);
            stopWorker_ = false;
            workerDone_ = false;
            progress_ = 0;
            startWorker([this] { relayCatchUp(); });
        } else if (sim_) {
            bindView();
        } else {
            zoneReady();
        }
    }

    void setQuietAll(bool on) {
        if (sim_)
            for (const auto& g : sim_->groups()) g->session->run().setQuiet(on);
        else if (session_)
            session_->run().setQuiet(on);
    }

    /// The whole raid: only the group shown makes its sounds and particles here (display only).
    void syncQuiet() {
        for (int i = 0; i < static_cast<int>(sim_->groups().size()); ++i) {
            raid::RaidRun& r = sim_->group(i).session->run();
            const bool quiet = i != boundPlace_.first;
            if (r.quiet() != quiet) r.setQuiet(quiet);
        }
    }

    void relayStep(const std::vector<InputFrame>& frames, const coopnet::TestSeats& seats, uint32_t order) {
        if (sim_) raid::stepRelayed(*sim_, frames, seats, order);
        else raid::stepRelayed(*session_, frames, seats, order);
    }

    /// The catch-up's worker. A failure while the steps are played again (out of memory), or no thread to be had: this
    /// game cannot follow any more, told as such (catchUpFailed), never the whole game ended.
    template <class F>
    void startWorker(F work) {
        catchUpFailed_ = false;
        try {
            worker_ = std::thread(COSMIC_THREAD_BODY([this, work] {
                try {
                    work();
                } catch (...) {
                    catchUpFailed_ = true;
                    workerDone_ = true;
                    throw;  // told by the guard (the log, the report's context)
                }
            }));
        } catch (const std::exception& e) {
            Log::warn("Rattrapage de la partie impossible : {}", e.what());
            catchUpFailed_ = true;
            workerDone_ = true;
        }
    }

    /// The catch-up failed: said on the waiting card (a test) or as the game's end (a raid); nothing more is stepped.
    bool catchUpFailed() {
        if (!catchUpFailed_) return false;
        catching_ = false;
        rejoining_ = false;
        const std::string why = "La partie n'a pas pu être rattrapée sur cet ordinateur.";
        if (relay_.on) {
            relay_.started = false;
            fail_ = why;
        } else {
            ended_ = true;
            endReason_ = why;
            g_.ui.setFocus("raidgame/end/map");
        }
        return true;
    }

    /// 2.142 (raid::catchup): the worker done while this game is still far behind (the history went on arriving): it
    /// plays on, off the screen, never the rest shown at a quicker pace.
    template <class F>
    bool playOnIfBehind(F work) {
        if (!raid::catchup::stillBehind(tick_, link_->available())) return false;
        workerDone_ = false;
        startWorker(work);
        return true;
    }

    /// 2.142: this game's return said (CATCHUP_DONE) once it steps at the live edge: its inputs reach the relay in time
    /// from the step of return it chooses, nobody waits for it (absent for everyone until then, as the relay decided).
    void sayRejoin() {
        if (!rejoinDue_ || link_->draining() || !raid::catchup::live(tick_, link_->available(), link_->inputDelay())) return;
        rejoinDue_ = false;
        link_->catchupDone(tick_);
    }

    void relayCatchUp() {
        std::vector<InputFrame> team;
        while (!stopWorker_) {
            if (link_->frameFor(tick_, team)) {
                relayStep(team, link_->testSeatsAt(tick_), link_->testOrderAt(tick_));
                ++tick_;
                progress_ = tick_;
                continue;
            }
            // 2.142: over once the relay's whole history is here and played (raid::catchup), never at what came so far.
            if (raid::catchup::over(tick_, link_->available(), link_->settled())) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        workerDone_ = true;
    }

    void finishRelayCatchUp() {
        if (worker_.joinable()) worker_.join();
        g_.app.resources().finishDeferred();
        if (catchUpFailed() || playOnIfBehind([this] { relayCatchUp(); })) return;
        catching_ = false;
        rejoinDue_ = true;  // 2.142: CATCHUP_DONE once at the live edge (sayRejoin)
        tableSeen_ = link_->testSeatsAt(tick_ > 0 ? tick_ - 1 : 0);  // who was already there is no news
        if (sim_) {
            feedSeen_ = sim_->tick();  // what happened before this game came: not told
            feedStarted_ = true;
            bindView();
        } else {
            session_->run().setQuiet(false);
            placeZone();
            zoneReady();
        }
    }

    /// One step of a relayed test, the relay's pace (a few at once when this game is behind).
    void stepRelay(float dt) {
        if (catching_) {
            if (workerDone_) finishRelayCatchUp();
            return;
        }
        if (!relay_.started || ended_ || !run_ || !link_ || reconnect_.active()) return;  // 2.144: frozen while the link comes back
        sayRejoin();  // 2.142
        int steps = raid::catchup::pace(tick_, link_->available(), link_->inputDelay(), rejoinDue_);
        // 2.78's budget of an online raid: a few steps at most in one image (at least one), never a wait.
        const auto frameStart = std::chrono::steady_clock::now();
        for (int k = 0; k < steps && !ended_; ++k) {
            if (k > 0 && std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - frameStart).count() > kOnlineBudgetMs) break;
            sendRelayLocal();
            if (!link_->frameFor(tick_, frame_)) {
                waiting_ += dt;
                break;
            }
            waiting_ = 0.0f;
            const coopnet::TestSeats seats = link_->testSeatsAt(tick_);
            relayStep(frame_, seats, link_->testOrderAt(tick_));
            ++tick_;
            watchTable(seats, frame_);
            if (sim_) {
                afterSimStep();
                continue;
            }
            placeZone();
            if (const int z = run_->zoneFinishedNow()) zoneDone(z);
            if (run_->wipedNow()) groupWiped();
            if (run_->gigaboss().fellNow()) gigabossFell();
            if (run_->heartWonNow()) playVictory();
            watchBranch(true);
            if (run_->zoneSerial() != serial_) zoneReady();
        }
    }

    /// This computer's input for the step its input delay ahead, on its relay seat (neutral while the pause,
    /// the raid's panel or the invited players' window is open); a power offered: its answer in the frame.
    void sendRelayLocal() {
        if (relay_.seat < 0 || link_->watcher()) return;
        const uint32_t target = tick_ + static_cast<uint32_t>(link_->inputDelay());
        if (sentUpTo_ != UINT32_MAX && target <= sentUpTo_) return;
        sentUpTo_ = target;
        InputFrame f = overlay_.frame(g_.app.input().consumePlayerInput(), paused_ || guestsOpen() || simPanel_ >= 0, g_.app.topScene() != this, run_->wiped());
        if (local_ >= 0 && run_->world().powerOfferFor(local_) && pendingChoice_ != 0) {
            f.choice = pendingChoice_;
            pendingChoice_ = 0;
        }
        // 2.79's orders (the administrator's wheel): the relay gives each one to every game from a step (TEST_ORDER),
        // never in the frame itself (the relay takes only what a player's frame may hold).
        if (relay_.admin) {
            withPendingOrder(f);
            if (raid::bots::Order o; raid::bots::orderOf(f, o)) {
                const InputFrame packed = raid::bots::withOrder(InputFrame{}, o.kind, o.at);
                const uint32_t p = static_cast<uint32_t>(packed.choice) | (static_cast<uint32_t>(static_cast<uint8_t>(packed.moveX)) << 8) |
                                   (static_cast<uint32_t>(static_cast<uint8_t>(packed.moveY)) << 16);
                link_->sendTestOrder(static_cast<uint8_t>(p & 7u), static_cast<uint16_t>((p >> 3) & 2047u), static_cast<uint16_t>((p >> 14) & 1023u));
                f = raid::bots::withoutOrder(f);
            }
        }
        frames_.assign(1, {relay_.seat, f});
        link_->pushLocal(target, frames_);
    }

    /// Where the relay places this computer's player at the last step played.
    coopnet::TestSeat myPlace() const {
        if (!link_ || relay_.seat < 0 || relay_.seat >= coopnet::kMaxPlayers) return {};
        return link_->testSeatsAt(tick_ > 0 ? tick_ - 1 : 0)[static_cast<size_t>(relay_.seat)];
    }

    /// One zone: this computer's seat (the administrator's 0; an invited player's as the relay gives it, -1 before).
    void placeZone() {
        int seat = relay_.admin ? 0 : -1;
        if (!relay_.admin) {
            const coopnet::TestSeat e = myPlace();
            if (e.placed() && e.group == 0) seat = e.seat;
        }
        if (seat == local_) return;
        local_ = seat;
        watchSeat_ = seat >= 0 ? -1 : 0;
        run_->setCameraFollow(seat >= 0 ? seat : 0);
        zoneReady();
    }

    /// The real player of the test on `seat` of `group` (their name), or "".
    std::string relayName(int group, int seat) const {
        if (!link_ || !relay_.started) return {};
        const coopnet::TestSeats t = link_->testSeatsAt(tick_ > 0 ? tick_ - 1 : 0);
        for (size_t k = 0; k < t.size(); ++k)
            if (t[k].placed() && t[k].group == group && t[k].seat == seat) {
                const std::string n = seatPlayer(static_cast<int>(k));
                return k == 0 ? n + " (admin)" : n;
            }
        return {};
    }

    /// The name of the player holding relay seat k (what the relay says), else « Joueur invité ».
    std::string seatPlayer(int k) const {
        if (k == 0 && !relay_.adminName.empty()) return relay_.adminName;
        if (link_ && link_->lobby().is_object())
            for (const auto& x : jfield(link_->lobby(), "seats", Json::array()))
                if (jget<int>(x, "seat", -1) == k && !jstr(x, "name").empty()) return jstr(x, "name");
        return k == 0 ? std::string("Administrateur") : std::string("Joueur invité");
    }

    /// The places changed at this step, a real player away or back: a note for everyone (each once).
    void watchTable(const coopnet::TestSeats& t, const std::vector<InputFrame>& frames) {
        auto groupOf = [this](int g) { return sim_ && g < static_cast<int>(sim_->groups().size()) ? sim_->group(g).name : std::string(); };
        for (size_t k = 1; k < t.size(); ++k) {
            const coopnet::TestSeat &now = t[k], &was = tableSeen_[k];
            if (now.placed()) relay_.names[k] = seatPlayer(static_cast<int>(k));
            const std::string who = relay_.names[k].empty() ? std::string("Joueur invité") : relay_.names[k];
            if (now.placed() && !was.placed()) {
                const std::string where = groupOf(now.group);
                note("TEST · " + who + " rejoint le test" + (where.empty() ? std::string() : " (" + where + ")") + " à la place de " +
                         raid::TestSession::botName(now.seat),
                     kGreen);
            } else if (!now.placed() && was.placed()) {
                note("TEST · " + who + " a quitté le test : " + raid::TestSession::botName(was.seat) + " reprend sa place", kGold);
            } else if (now.placed() && now.group != was.group) {
                note("TEST · " + who + " passe dans " + groupOf(now.group), kSky);
            } else if (now.placed() && now.invincible() != was.invincible()) {
                note(now.invincible() ? "TEST · " + who + " est invincible (choix de l'administrateur)" : "TEST · " + who + " n'est plus invincible", kSky);
            }
            const bool away = now.placed() && k < frames.size() && !raid::playedFrame(frames[k]);
            const bool wasAway = (awayBits_ >> k) & 1u;
            if (now.placed() && was.placed() && away != wasAway)
                note(away ? "TEST · " + who + " est absent : son personnage l'attend là où il était" : "TEST · " + who + " est de retour", kSky);  // 2.142
            awayBits_ = away ? (awayBits_ | (1u << k)) : (awayBits_ & ~(1u << k));
        }
        tableSeen_ = t;
    }

    /// The status line of a relayed test of one zone: never counted, who plays in it.
    std::string relayStatus() const {
        int real = 0, away = 0;
        const coopnet::TestSeats t = link_ && relay_.started ? link_->testSeatsAt(tick_ > 0 ? tick_ - 1 : 0) : coopnet::TestSeats{};
        for (size_t k = 1; k < t.size(); ++k)
            if (t[k].placed()) {
                ++real;
                if ((awayBits_ >> k) & 1u) ++away;
            }
        std::string s = "TEST EN LIGNE · non classé · " + std::to_string(real) + (real > 1 ? " joueurs invités" : " joueur invité");
        if (away > 0) s += " (" + std::to_string(away) + " absent" + (away > 1 ? "s)" : ")");
        if (relay_.admin) {
            if (testSetup_.invincible) s += " · invincible (vous)";
        } else {
            const coopnet::TestSeat e = myPlace();
            s += e.placed() ? " · vous remplacez " + raid::TestSession::botName(e.seat) : std::string(" · en attente de votre place");
            if (e.placed() && e.invincible()) s += " · invincible (choix de l'administrateur)";
            if (!relay_.adminName.empty()) s += " · administrateur : " + relay_.adminName;
        }
        if (groupOut()) s += " · GROUPE ÉLIMINÉ — mode spectateur";
        if (waiting_ > 0.4f) s += " · en attente du réseau…";
        return s;
    }

    /// « Rejoindre » a group of the whole raid: at once in a local test; through the relay in a relayed one (the
    /// administrator's place given to every computer at a step), the group shown meanwhile.
    void simJoin(int i) {
        simPanel_ = -1;
        if (!relay_.on) {
            if (sim_->join(i)) bindView();
            return;
        }
        if (!relay_.admin) return;
        relay_.shown = i;
        g_.online.send("POST", "/api/v1/admin/raid-tests/" + relay_.testId + "/seat", {{"group", i}}, OnlineService::guard(life_, [this](const ApiResult& r) {
                           if (!r.ok) note("SERVEUR · " + r.message, kDanger);
                       }));
        bindView();
    }

    /// « Regarder » a group: the administrator leaves their place (through the relay in a relayed test).
    void simWatch(int i) {
        simPanel_ = -1;
        if (!relay_.on) {
            sim_->watch(i);
            bindView();
            return;
        }
        relay_.shown = i;
        if (relay_.admin && sim_->seated())
            g_.online.send("POST", "/api/v1/admin/raid-tests/" + relay_.testId + "/seat", {{"group", -1}}, OnlineService::guard(life_, [this](const ApiResult& r) {
                               if (!r.ok) note("SERVEUR · " + r.message, kDanger);
                           }));
        bindView();
    }

    /// 2.74 (phase 6): the film of Asterion's fall, over the combat (which keeps running: neutral inputs). Once.
    void playVictory() {
        if (victoryPlayed_) return;
        victoryPlayed_ = true;
        overPlayed_ = true;  // §43: the raid is over
        outcome_ = "victoire";
        if (branch_ && branch_->horloger()) {
            // Raid « L'Horloger »: l'Innommé pushed back behind the watch (never destroyed), written once for everyone; its film
            // (and the scene after the credits), then the end screen.
            notify("MONDE · L'Innommé est repoussé", "Tous les groupes l'ont fait reculer derrière la montre. L'Horloger referme la fenêtre.", kGold,
                   raidmenu::Section::Titan, nullptr);
            horlogerfilm::playVictory(g_, true, endAfter());
            return;
        }
        // 2.75.5: the world's event in the journal (the film, the end of the raid, stays as it was).
        notify("MONDE · Asterion est tombé", "Le Cœur a cédé sous les coups de tous les groupes.", kGold, raidmenu::Section::Titan, nullptr);
        // §43: then « Le Balancier » with the clans of the fall at the server's time (a test: from its start), then the end
        // screen and the home screen (never a wait in the arena).
        asterionfilm::playFall(g_, test_ ? std::string() : entry_.eventId, true, endAfter());
    }

    /// Raid 2 (docs/HORLOGER.md): the world whole (its last mission, here or by another group: the same step on every computer
    /// of the instance): its film over the raid (which keeps running), a notification. Once.
    void playRepair() {
        if (repairPlayed_ || !branch_ || !branch_->horloger()) return;
        repairPlayed_ = true;
        std::string world = branch_->name;
        if (const raid::ZoneInfo* z = branch_->zone(branch_->startZone)) world = z->name;
        // Its name's grammar: « Les Ruines d'Aethra sont réparées », « Le Glacier de Demain est réparé », « La Serre … réparée ».
        const std::string title = world.rfind("Les ", 0) == 0 ? "MONDE · " + world + " sont réparées"
                                  : world.rfind("Le ", 0) == 0 ? "MONDE · " + world + " est réparé"
                                                               : "MONDE · " + world + " est réparée";
        notify(title, (branch_->calm.empty() ? std::string() : branch_->calm + ". ") + "Le portail du puits s'ouvre.", kGreen,
               raidmenu::Section::Remaining, nullptr);
        // The automated runs (the tests) never stop for a film, nor a capture of the contributions table (--raid-contrib).
        if (g_.app.headless() && (!testSetup_.capture || testSetup_.openContrib)) return;
        std::string err;
        const std::string dir = branch_->part.rfind("horloger_", 0) == 0 ? branch_->part.substr(9) : branch_->part;
        if (auto f = story::loadFilm(Paths::dataDir() / "raids" / ("horloger_" + dir + "_reparee.json"), &err)) {
            FilmPlay play;
            play.keepBelow = true;  // over the raid's combat (which keeps running)
            if (auto s = makeFilmPlay(g_, std::make_shared<const BossStory>(std::move(*f)), std::move(play))) g_.app.pushScene(std::move(s));
        }
    }

    /// §43: the raid is over (the server's outcome; in a test, the simulation's): its films for this player — the victory
    /// and « Le Balancier », or « Encore un tour » (Asterion survived) — then the end screen. Once, whatever told it first
    /// (the Heart's fall here, the server's word, the link ending with the event).
    void raidOver(const std::string& outcome) {
        if (overPlayed_) return;
        if (outcome == "victoire") {
            playVictory();
            return;
        }
        overPlayed_ = true;
        outcome_ = outcome;
        const bool horloger = branch_ && branch_->horloger();
        notify(outcome == "defaite_temps" ? "DÉFAITE · Temps écoulé" : "DÉFAITE · Tous les groupes sont éliminés",
               outcome == "defaite_temps" ? (horloger ? std::string("L'Innommé est encore debout à la fin du raid.") : std::string("Le Cœur d'Asterion est encore debout à la fin du raid."))
                                          : std::string("Plus aucun groupe en jeu pour reprendre les zones."),
               Color{255, 120, 120, 255}, raidmenu::Section::Titan, "sounds/player_death.wav");
        // « Encore un tour » is Asterion standing: L'Horloger's defeat goes straight to the end screen.
        if (horloger) endAfter()();
        else asterionfilm::playDefeat(g_, true, endAfter());
    }

    /// §43: what follows the films of the end (ended or skipped): the end screen, while this screen still lives.
    std::function<void()> endAfter() {
        return [this, life = std::weak_ptr<int>(life_)] {
            if (!life.expired()) showEnd();
        };
    }

    /// §43: the end screen: how the raid ended, its results, then the home screen by itself (a test: back where it was
    /// launched). The raid's screen goes (its link closed), a test's stays under it until its way back.
    void showEnd() {
        if (endShown_) return;
        endShown_ = true;
        RaidEndInfo info;
        info.eventId = test_ ? std::string() : entry_.eventId;
        info.outcome = outcome_.empty() ? std::string("victoire") : outcome_;
        info.lines = endLines();
        info.test = test_;
        if (test_) {
            info.back = [this, life = std::weak_ptr<int>(life_)] {
                if (!life.expired()) leave();
            };
            g_.app.pushScene(makeRaidEnd(g_, std::move(info)));
            return;
        }
        stopCatchUp();
        if (link_) link_->close();
        g_.app.switchScene(makeRaidEnd(g_, std::move(info)), 0.3f);
    }

    /// §43: what the end screen says beyond the outcome (from the simulation in a test, else the server's word).
    std::vector<std::string> endLines() const {
        std::vector<std::string> out;
        if (sim_ && sim_->moves()) {  // raid 2: its guardians, its final gigaboss
            out.push_back(simFinalLine(true) + " · " + std::to_string(sim_->tick() / (60u * static_cast<uint32_t>(kSimHz))) + " min de raid");
            out.push_back("Test : rien n'est compté ni envoyé.");
            return out;
        }
        if (sim_) {
            out.push_back("Gigaboss tombés : " + std::to_string(sim_->gigabossesDown()) + " / 7 · Cœur : " +
                          (sim_->heartFallen() ? std::string("tombé") : sim_->heartOpen() ? std::string("debout") : std::string("fermé")) + " · " +
                          std::to_string(sim_->tick() / (60u * static_cast<uint32_t>(kSimHz))) + " min de raid");
            out.push_back("Test : rien n'est compté ni envoyé.");
            return out;
        }
        if (test_) {
            out.push_back("Test : rien n'est compté ni envoyé.");
            return out;
        }
        if (outcome_ == "defaite_temps") out.push_back("Le Cœur d'Asterion est encore debout à la fin du raid : Asterion survit.");
        else if (outcome_ == "defaite_groupes") out.push_back("Tous les groupes de votre clan ont été éliminés.");
        else out.push_back("Le Cœur a cédé sous les coups de tous les groupes.");
        out.push_back("Les résultats comptent dès que le serveur les a validés : contributions, classements et récompenses dans « Résultats du raid ».");
        return out;
    }

    /// §43: how the raid stands for this player's clan (the server's outcome), for every player of it (in an instance, a
    /// spectator, a link that ended or failed, a return after the end): every 15 s, every 3 s once its end is near or the
    /// link is gone. Display only: the server decides.
    void pollOutcome() {
        const bool urgent = ended_ || !fail_.empty() || reconnect_.active() || (raidEndKnown_ && raidSeconds() >= raidEnd_ - 2.0f);
        outcomeAt_ = clock_ + (urgent ? 3.0f : 15.0f);
        const std::string inst = !ownInstance_.empty() ? ownInstance_ : entry_.instanceId;
        if (inst.empty() || entry_.eventId.empty()) return;
        g_.online.send("GET", "/api/v1/raids/instances/" + inst + "/watch", Json(), OnlineService::guard(life_, [this](const ApiResult& r) {
                           if (!r.ok) return;
                           const Json o = jfield(r.data, "outcome", Json());
                           const std::string id = o.is_object() ? jstr(o, "id") : std::string();
                           if (id == "victoire" || id == "defaite_temps" || id == "defaite_groupes") raidOver(id);
                       }));
    }

    void catchUp() {
        std::vector<InputFrame> team;
        while (!stopWorker_) {
            if (link_->frameFor(tick_, team)) {
                run_->step(team.data(), static_cast<int>(team.size()), link_->raidStateAt(tick_), raid::HeartShared::unpack(link_->raidHeartAt(tick_)));
                ++tick_;
                progress_ = tick_;
                continue;
            }
            // 2.142: over once the relay's whole history is here and played (raid::catchup), never at what came so far.
            if (raid::catchup::over(tick_, link_->available(), link_->settled())) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        workerDone_ = true;
    }

    void finishCatchUp() {
        if (worker_.joinable()) worker_.join();
        g_.app.resources().finishDeferred();
        if (catchUpFailed() || playOnIfBehind([this] { catchUp(); })) return;
        catching_ = false;
        rejoining_ = false;
        run_->setQuiet(false);
        run_->takeReports();  // what happened before this game came: the others reported it
        rejoinDue_ = true;    // 2.142: CATCHUP_DONE once at the live edge (sayRejoin)
        zoneReady();
    }

    /// A world was loaded (the start, a passage, the zone again): its renderer and looks.
    void zoneReady() {
        GameWorld& w = run_->world();
        serial_ = run_->zoneSerial();
        // Titan 20 / Horloger 4 (docs/RAIDS.md §51, display only): the player followed went from the vestiaire into an arena: its
        // transition; the title of its gigaboss's fight in its arena's colours.
        {
            const int zone = run_->focusedZone();
            const int follow = run_->cameraFollow();
            if (arenaRun_ != run_) {
                arena_.reset();
                arenaRun_ = run_;
            } else if (shownZone_ >= 0 && zone != shownZone_ && follow == shownFollow_) {
                arena_.zoneChanged(*run_, shownZone_, zone);
            }
            shownZone_ = zone;
            shownFollow_ = follow;
            const raid::ZoneRules* zr = run_->rulesOf(zone);
            const int style = zr && zr->gigaboss.present ? arenaStyleOfObject(w.level(), zr->gigaboss.boss) : -1;
            const ArenaColors ac = arenaColors(style);
            hud_.setBossTitleColors(style >= 0, ac.title, ac.glow);
        }
        arenaCam_.reset();  // 2.68: the arena's intro plays again in a new world
        blend_.stop();      // 2.77.2: a new world: no move from the last one
        minimap_.invalidate();  // 2.72: its terrain baked again
        metEnemies_.reset();    // 2.72: nobody met yet in this world (the off-screen arrows)
        mapPan_ = 0.0f;
        renderer_.build(g_.app.renderer(), g_.app.resources(), w);
        std::vector<Color> colors;
        for (int i = 0; i < w.teamSize(); ++i) colors.push_back(seatColor(i, local_));
        renderer_.setTeamColors(colors);
        // 2.75: this player opaque (a spectator: the player watched), the others semi-transparent.
        const int opaque = local_ >= 0 ? local_ : watchSeat_;
        renderer_.setOpaquePlayers(opaque >= 0 && opaque < 32 ? 1u << opaque : 0u);
        if (local_ >= 0 && local_ < w.teamSize()) {
            suit_ = g_.suitSheet(g_.cosmeticLook("suit"));
            w.playerAt(local_).skin = suit_ ? suit_.get() : nullptr;
        }
        powerKeys_ = levelPowerKeys(w.level(), g_.content, g_.settings.input, &g_.powerKeyOverrides);
        g_.app.input().consumePlayerInput();
        prefetchZone(w);
    }

    /// 2.143 (docs/PERFORMANCE.md « Mémoire et chargements »), display only: the zone now shown — its enemies' and
    /// bosses' sheets, its decor, its tiles, its sounds — read by the workers while its first frames are drawn (the
    /// arena's transition hides its first 0.4 s), not one by one in the fight when each appears; the transitions of the
    /// arenas its passages lead to too. A world never shown here (another zone, another group) is never read.
    void prefetchZone(const GameWorld& w) {
        ResourceManager& res = g_.app.resources();
        res.unpinAll();  // 2.143.1: the zone left may give its images back; the one shown is pinned (prefetchAssets)
        prefetchAssets(res, levelAssets(g_.content, res, w.level()));
        // 2.143.1: what every zone draws (Nova, its suit, the shots, the effects, the HUD's and the raid's images).
        std::vector<std::string> suit;
        if (suit_ && !suit_->source().empty() && suit_->source().front() != '<') suit.push_back(suit_->source());
        prefetchRuntime(res, suit);
        phaseSheetsAsked_.clear();
        prefetchNextPhases(res, w, phaseSheetsAsked_);
        if (const raid::ZoneRules* zr = run_->rulesOf(run_->focusedZone()))
            for (const raid::Passage& p : zr->passages) {
                const LevelData* to = run_->branch().level(p.arrival());
                const raid::ZoneRules* toRules = run_->branch().zoneRules(p.arrival());
                if (!to || !toRules || !toRules->gigaboss.present) continue;
                const std::string sheet = ArenaTransition::sheetOf(arenaStyleOfObject(*to, toRules->gigaboss.boss));
                if (auto j = sheet.empty() ? std::nullopt : res.json(sheet)) res.prefetchTexture(jstr(*j, "texture"), false);
            }
    }

    void fixedUpdate(float dt) override {
        if (handedOver_) return;  // 2.144
        // 2.84 (display only): this computer's seat — a power picked up by another player (a bot included) is
        // celebrated on theirs only; watching without a seat, everything is shown.
        if (run_ && !catching_) run_->world().viewers = local_ >= 0 && local_ < 64 ? 1ull << local_ : ~0ull;
        if (test_) {
            // The pause never stops the world, not even in a test: only this player's inputs
            // are held (neutral frame), the boss and the enemies keep going and can still hit.
            if (relay_.on) stepRelay(dt);  // 2.80: the steps come from the test's relay
            else if (sim_) stepSim();
            else if (run_) stepTest();
            return;
        }
        if (!run_ || catching_ || ended_) {
            if (catching_ && workerDone_) finishCatchUp();
            return;
        }
        if (reconnect_.active()) return;  // 2.74: no relay for now: the world waits under its card
        if (entry_.spectator && !run_ && link_ && link_->watcher() && !link_->go()) {
            // 2.75: a spectator whose group's game is over (nobody left in it): the first player of the branch.
            link_->update(dt);
            spectatorWait_ += dt;
            if (spectatorWait_ > 4.0f) {
                if (ownInstance_.empty()) ownInstance_ = entry_.instanceId;
                if (clock_ - spec_.fetchedAt > (finished_ ? 5.0f : 10.0f)) fetchTargets();
                if (!spec_.targets.empty()) {
                    spectatorWait_ = 0.0f;
                    spec_.on = true;
                    spec_.index = -1;
                    watchStep(+1);
                }
            }
            return;
        }
        sayRejoin();  // 2.142
        int steps = raid::catchup::pace(tick_, link_->available(), link_->inputDelay(), rejoinDue_);
        // 2.78: several zones may be simulated at once (one world per zone a player is in): a catch-up of several
        // steps stops at the image's budget (the next image goes on), so the main thread never waits on it.
        const auto frameStart = std::chrono::steady_clock::now();
        for (int k = 0; k < steps && !ended_; ++k) {
            if (k > 0 && std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - frameStart).count() > kOnlineBudgetMs) break;
            sendLocal();
            if (!link_->frameFor(tick_, frame_)) {
                waiting_ += dt;
                break;
            }
            waiting_ = 0.0f;
            // 2.132: the step and its inputs, for the reports (read only).
            diag::setContext("sim_step", static_cast<int64_t>(tick_));
            diag::setContext("players", static_cast<int64_t>(frame_.size()));
            for (size_t i = 0; i < frame_.size(); ++i) noteInputForReports(tick_, static_cast<int>(i), frame_[i]);
            run_->step(frame_.data(), static_cast<int>(frame_.size()), link_->raidStateAt(tick_), raid::HeartShared::unpack(link_->raidHeartAt(tick_)));
            ++tick_;
            const bool inPlay = !link_->joinedLate() || tick_ >= link_->rejoinAt();  // what happened before this game came: not told
            if (run_->heartWonNow() && inPlay) playVictory();  // 2.72: the validated victory
            if (run_->repairedNow() && inPlay) playRepair();   // raid 2: the world repaired, at this step on every computer
            if (run_->gigaboss().fellNow() && inPlay) gigabossFell();  // 2.75.5: its notification, « Résultats du raid » in the menu
            checkFinished();                                           // §42: the branch finished (validated): spectators soon
            if (const int z = run_->zoneFinishedNow(); z && inPlay) zoneDone(z);  // 2.75
            if (run_->wipedNow() && inPlay) groupWiped();  // 2.75.1: every computer, this step
            watchBranch(inPlay);  // 2.75.5: another zone finished, a link of the titan on
            if (run_->zoneSerial() != serial_) zoneReady();
            sendReports();
        }
    }

    void sendLocal() {
        if (link_->watcher()) return;  // 2.75: a spectator never plays
        const uint32_t target = tick_ + static_cast<uint32_t>(link_->inputDelay());
        if (sentUpTo_ != UINT32_MAX && target <= sentUpTo_) return;
        sentUpTo_ = target;
        // 2.72: a film over the combat holds this player only; 2.75: the group wiped: neutral frames (the relay
        // goes on for the others); 2.75.5: the raid's menu the player opened, as the pause (never a notification).
        // §42: the branch finished: its players spectate (neutral frames, as a wiped group's).
        InputFrame f = overlay_.frame(g_.app.input().consumePlayerInput(), paused_, g_.app.topScene() != this, run_->wiped() || finished_);
        // A power offered to this player (2.75: the armory's tablets): the answer of its choice window,
        // through the frame like every choice (the replays stay exact).
        if (run_->world().powerOfferFor(local_) && pendingChoice_ != 0) {
            f.choice = pendingChoice_;
            pendingChoice_ = 0;
        }
        frames_.assign(1, {local_, f});
        link_->pushLocal(target, frames_);
    }

    void sendReports() {
        if (test_) return;  // 2.68: an administrator's test never reports anything
        if (link_->watcher()) {  // 2.75: a spectator never reports
            run_->takeReports();
            return;
        }
        for (const raid::Report& r : run_->takeReports()) {
            if (link_->joinedLate() && tick_ < link_->rejoinAt()) continue;  // not in play yet
            const char* kind = r.kind == raid::Report::Kind::Objective ? "objective"
                               : r.kind == raid::Report::Kind::Boss    ? "boss"
                               : r.kind == raid::Report::Kind::Result  ? "result"
                               : r.kind == raid::Report::Kind::Heart   ? "heart"
                               : r.kind == raid::Report::Kind::ZoneTable ? "zone_table"
                               : r.kind == raid::Report::Kind::Wipe      ? "wipe"  // 2.75
                               : r.kind == raid::Report::Kind::Zones     ? "zones"  // 2.78
                               : r.kind == raid::Report::Kind::Mission   ? "mission"  // raid 2
                               : r.kind == raid::Report::Kind::WorldBoss ? "world_boss"  // raid 2: a world's guardian, its shared health
                                                                       : "zone";
            Json body{{"kind", kind}, {"zone", r.zone}, {"tick", r.tick}, {"hash", hex16(r.hash)}};
            if (r.kind == raid::Report::Kind::Objective || r.kind == raid::Report::Kind::Mission) body["objective"] = r.objective;
            if (r.kind == raid::Report::Kind::Mission) body["seats"] = r.seats;  // raid 2: who took part (one per seat)
            if (r.kind == raid::Report::Kind::Boss) body["phase"] = r.phase;
            if (r.kind == raid::Report::Kind::Heart || r.kind == raid::Report::Kind::WorldBoss)
                body["damage"] = r.damage;  // 2.72: this instance's part of the shared health (raid 2: a world's guardian's too)
            // 2.78: where each player is (each one changes zone alone), with the wipe too.
            if ((r.kind == raid::Report::Kind::Zones || r.kind == raid::Report::Kind::Wipe) && !r.seats.empty()) body["seats"] = r.seats;
            if (r.kind == raid::Report::Kind::Result) {
                // 2.68: the players' contributions (the same table on every computer of the instance).
                Json rows = Json::array();
                for (const raid::Contribution& c : r.records)
                    rows.push_back(Json{{"seat", c.seat},
                                        {"from", c.from},
                                        {"damage", c.damage},
                                        {"boss_damage", c.bossDamage},
                                        {"avoided", c.avoided},
                                        {"blocks", c.blocks},
                                        {"rescues", c.rescues},
                                        {"vents", c.vents},
                                        {"weak_points", c.weakPoints},
                                        {"objectives", c.objectives},
                                        {"ticks", c.ticks},
                                        {"gigaboss", c.gigaboss ? 1 : 0}});
                body["records"] = rows;
            }
            if (r.kind == raid::Report::Kind::ZoneTable) {
                // 2.75: the zone's « Tableau des contributions » (the same on every computer of the instance).
                Json rows = Json::array();
                for (const raid::ZoneContribution& c : r.zoneRecords)
                    rows.push_back(Json{{"seat", c.seat},
                                        {"from", c.from},
                                        {"boss_damage", c.bossDamage},
                                        {"damage", c.damage},
                                        {"support", c.support},
                                        {"mechanisms", c.mechanisms},
                                        {"objectives", c.objectives},
                                        // 2.78: the mini-bosses, the deaths, the revivals done and received.
                                        {"mini_damage", c.miniDamage},
                                        {"deaths", c.deaths},
                                        {"revives", c.revives},
                                        {"revived", c.revived}});
                body["records"] = rows;
            }
            body["difficulty"] = run_ ? run_->difficulty() : raid::kDifficultyDefault;  // titan 13: checked against the event's
            const bool objective = r.kind == raid::Report::Kind::Objective || r.kind == raid::Report::Kind::Mission;
            const std::string label = objective && branch_->objective(r.objective) ? branch_->objective(r.objective)->label : "";
            g_.online.send("POST", "/api/v1/raids/instances/" + entry_.instanceId + "/reports", body,
                           OnlineService::guard(life_, [this, objective, label](const ApiResult& res) {
                               if (!objective) return;
                               const std::string st = res.ok ? jstr(res.data, "status") : "";
                               if (st == "accepted") note("SERVEUR · Validé pour la branche : " + label, kGreen);
                               else if (st == "rejected") note("SERVEUR · Refusé : " + jstr(res.data, "reason"), kDanger);
                               else if (!res.ok) note("SERVEUR · Rapport non envoyé : " + res.message, kDanger);
                           }));
        }
    }

    void note(std::string text, Color c) {
        notes_.push_back({std::move(text), c, clock_});
        if (notes_.size() > 6) notes_.erase(notes_.begin());
    }

    void update(float dt) override {
        if (handedOver_) return;  // 2.144: rebuilt (its link carried to the new screen)
        clock_ += dt;
        noteOwnFall();                    // 2.142: the pause's « Contributions » (« vaincu à … »)
        overlay_.notices.update(clock_);  // 2.75.5: each notification goes by itself
        pollChat();                       // 2.95: the lines the relay gave, the simulated players' thoughts
        if (chat_.open && (!run_ || catching_)) {  // the world is not shown (a catch-up): the chat with it
            chat_.open = false;
            overlay_.chatOpen = false;
            g_.ui.stopEditing();
        }
        // 2.77.4: the pointer stays hidden while playing (the mouse can aim, click a power): it comes
        // back only when the mouse moves to the HUD's menu button (a mouse-only click zone), or while
        // watching a group of the full raid's simulation (its buttons).
        if (g_.app.input().mouseMovedThisFrame() && pointerWanted()) pointerAt_ = clock_;
        if (test_) {
            pollSimLoad();                   // 2.143.1
            if (relay_.on) updateRelay(dt);  // 2.80
            if (sim_ && !catching_) updateSim();
            updateGame(dt);
            return;
        }
        if (link_) link_->update(dt);
        if (!reconnect_.active() && link_ && !ended_ && link_->connectionLost() && run_) {
            reconnect_.lost(clock_);
            g_.ui.setFocus("raidgame/reconnect/map");
        }
        if (reconnect_.active()) updateReconnect();
        if (run_ && clock_ >= branchAt_) fetchBranch();  // 2.75: the zones to take back (a group fell there)
        // §43: the raid's end, told to every one of its players (the server's word).
        if (!overPlayed_ && !entry_.eventId.empty()) {
            const bool urgent = ended_ || !fail_.empty() || reconnect_.active() || (raidEndKnown_ && raidSeconds() >= raidEnd_ - 2.0f);
            if (clock_ >= outcomeAt_ || (urgent && outcomeAt_ - clock_ > 3.0f)) pollOutcome();
        }
        // §42: 5 s after the validated fall (seen by its players), the finished group spectates.
        if (!finished_ && finishedAt_ >= 0.0f && clock_ - finishedAt_ >= kSpectateAfter) enterFinished();
        if (link_ && !run_ && fail_.empty() && !reconnect_.active() && link_->go()) begin();
        if (link_ && !link_->error().empty() && fail_.empty() && !run_ && !reconnect_.active()) fail_ = link_->error();
        if (link_ && link_->connectionLost() && fail_.empty() && !run_ && !reconnect_.active()) fail_ = link_->endReason();  // lost in the lobby
        if (link_ && !link_->endReason().empty() && !ended_ && run_ && !reconnect_.active()) {
            ended_ = true;
            endReason_ = link_->endReason();
            g_.ui.setFocus("raidgame/end/map");
        }
        updateGame(dt);
    }

    void updateGame(float dt) {
        if (!run_ || catching_) return;
        // Titan 20 / Horloger 4 (docs/RAIDS.md §51): the arena's entry film once its transition is over, over the raid (its zone
        // held by the simulation, the same steps on every computer), its time read from them.
        arena_.update(g_, *run_, life_, [this]() -> const raid::RaidRun* { return run_; },
                      !g_.app.headless() && g_.app.topScene() == this, dt);
        // 2.134: raid 2's end: the Horloger's revelation, then the Innommé's apparition, at this player's first entry into
        // the workshop (zone 2 of the Montée), once (HorlogerFilm::playArrival). Online the raid goes on under them; a
        // local test waits. Titan 20 / Horloger 4: after the Innommé's entry film (its hold).
        if (!arrivalChecked_ && !sim_ && branch_ && branch_->part == raid::kInnommePart && run_->zone() == 2 && g_.app.topScene() == this &&
            !arena_.holding()) {
            arrivalChecked_ = true;
            if (horlogerfilm::playArrival(g_, !test_)) return;
        }
        GameWorld& w = run_->world();
        w.update(dt);
        hud_.update(w, dt);
        if (showCompanion(w)) {  // 2.163: display only
            const Player& pl = w.playerAt(local_);
            const RunStats& rs = w.stats();
            companion_.update(pl.center(), pl.facing, pl.box.h, dt, rs.collectibles(), rs.deaths, w.state() == WorldState::Completed);
        }
        // 2.143: the sheet of each boss's next phase read ahead (its look changes at once when the phase comes).
        if ((phaseCheck_ -= dt) <= 0.0f) {
            phaseCheck_ = 0.25f;
            prefetchNextPhases(g_.app.resources(), w, phaseSheetsAsked_);
        }
        if (local_ >= 0 && local_ < w.teamSize()) applyPowerSlotKeys(g_.app.input(), w.playerAt(local_), powerKeys_);
        Hud::TeamInfo info;
        for (int i = 0; i < w.teamSize(); ++i) {
            info.names.push_back(seatName(i));
            info.colors.push_back(seatColor(i, local_));
        }
        info.promptPlayer = local_;
        hud_.setTeam(info);
        updateArenaCamera(w, dt);
        if (!sim_) updateSpectator(w, dt);  // 2.75 (the full raid's simulation has its own: updateSim)
        updateDowned(w);                    // 2.77.2: this player down: their soul, the others, the banner's keys
        ownViewBack();                      // back in play by any rule: their own view, at once
        // 2.75: a power tablet of the armory with every slot taken: which power to leave (the world goes on).
        // Rules of cooperation 5: only this player waits, set aside; the window keeps the game going under it. A choice
        // already sent waits for its step (the input delay): the window does not open again meanwhile.
        if (!w.powerOfferFor(local_)) {
            pendingChoice_ = 0;  // 2.95: never kept for a later offer
            choiceSent_ = false;
        }
        // Not once this scene is leaving (the raid's end, « Quitter »: it plays on during the fade): the window would hold a
        // raid destroyed.
        if (w.powerOfferFor(local_) && pendingChoice_ == 0 && !choiceSent_ && !paused_ && !ended_ && !offerAnsweredByAi() &&
            g_.app.topScene() == this && !g_.app.stackChangePending() && !(test_ && !scripts_.empty() && scripts_[0].active()))
            g_.app.pushScene(std::make_unique<PowerChoiceScene>(g_, *this));
        // 2.75.5: the raid's menu, opened and closed by the player (its key, the HUD's button), as the pause:
        // the game goes on, this player's inputs are neutral while it is open; Échap or B close it.
        const bool waitingRelay = relay_.on && !relay_.started;  // 2.80: the waiting card is shown, not the game
        // 2.95: the raid's chat (T, Partage; Échap, B close it): opened, it closes the menu and the large map.
        {
            const bool allowed = !ended_ && !paused_ && !wheel_.open && simPanel_ < 0 && !guestsOpen() && !waitingRelay && !contribOpen_ &&
                                 g_.app.topScene() == this;
            const raidchatui::Keys ck = raidchatui::handleKeys(g_.ui, g_.app.input(), chat_, chatView_, allowed, dt);
            if (ck.opened) openedChat();
            chatBack_ = ck.back;
            overlay_.chatOpen = chat_.open;
        }
        const bool wheelWasOpen = wheel_.open;  // its « Retour » never pauses with the same press
        updateWheel(dt);  // 2.79: a test's order wheel and the thoughts' key
        const bool menuWasOpen = overlay_.menu.isOpen();
        const bool menuAllowed = !ended_ && !paused_ && !wheel_.open && !wheelWasOpen && !reconnect_.active() && g_.app.topScene() == this && simPanel_ < 0 &&
                                 !guestsOpen() && !waitingRelay && !chat_.open && !chatBack_;
        bool menuBack = false;
        if (contribOpen_ && overlay_.menu.isOpen() && menuAllowed) {
            // 2.78: the table's keys while it is open over the menu (Échap / B back to the menu, never the pause).
            if (contribView_.handleKeys(g_.app.input(), contribModel())) contribOpen_ = false;  // 2.79: the titan's parts (Q / E, LB / RB)
            menuBack = true;
        } else {
            contribOpen_ = false;
            menuBack = overlay_.menu.handleKeys(g_.app.input(), menuAllowed);  // §42: only the pause opens it
        }
        if (overlay_.menu.isOpen()) bigMap_ = false;
        if (!menuWasOpen && !menuBack && !wheelWasOpen && !ended_ && g_.app.topScene() == this && simPanel_ < 0 && !panelJustClosed_ && !guestsOpen() &&
            !waitingRelay && !chat_.open && !chatBack_ &&  // 2.95: Échap closes the chat first
            g_.app.input().menuPressed(Action::Pause)) {  // 2.72: not under the victory film
            paused_ = !paused_;
            if (paused_) {
                // 2.113: REPRENDRE focused, the first tab; titan 13: what is held now (moving, Échap) waits for its release.
                g_.ui.pushId("raidgame");
                g_.ui.pushId("pause");
                pauseMenu_.open(g_.ui, g_.ui.time());
                g_.ui.popId();
                g_.ui.popId();
            }
        }
        // 2.113, a capture (--raid-test … --pause): the pause opened as Échap would, once the test has played that long.
        if (testSetup_.pauseAfter > 0.0f && !capturePaused_ && !paused_ && !ended_ && run_ && raidSeconds() >= testSetup_.pauseAfter) {
            capturePaused_ = true;
            paused_ = true;
            g_.ui.pushId("raidgame");
            g_.ui.pushId("pause");
            pauseMenu_.open(g_.ui, g_.ui.time());
            g_.ui.popId();
            g_.ui.popId();
        }
        // 2.72: the large map (display only: the group, and this player, keep playing).
        if (!ended_ && !paused_ && simPanel_ < 0 && !guestsOpen() && !waitingRelay && !chat_.open && g_.app.input().menuPressed(Action::RaidMap)) {
            bigMap_ = !bigMap_;
            mapPan_ = 0.0f;
            if (bigMap_) overlay_.menu.close();
        }
        if (paused_ || ended_) bigMap_ = false;
    }

    /// 2.75: the branch's map as the server knows it, every 15 s: the zones a group fell in, to take back
    /// (`retake_by` of each zone: that group). Display only: the panel and the large map say it.
    void fetchBranch() {
        branchAt_ = clock_ + 15.0f;
        if (entry_.eventId.empty()) return;
        if (!eventAsked_) fetchEventEnd();
        g_.online.get("/api/v1/raids/events/" + entry_.eventId + "/branches/" + entry_.branch, OnlineService::guard(life_, [this](const ApiResult& r) {
                          if (!r.ok) return;
                          std::map<int, std::string> out;
                          if (const Json zones = jfield(r.data, "zones", Json::array()); zones.is_array())
                              for (const Json& z : zones)
                                  if (const std::string by = jstr(z, "retake_by"); !by.empty() && !jget<bool>(z, "finished", false))
                                      out[jget<int>(z, "id", 0)] = by;
                          // 2.75.1: a zone to take back now finished: a reinforcement group took it back (told once);
                          // 2.75.5: a notification, as a zone newly to take back (not those known at the first reading).
                          if (const Json zones = jfield(r.data, "zones", Json::array()); zones.is_array())
                              for (const Json& z : zones) {
                                  const int id = jget<int>(z, "id", 0);
                                  if (retake_.count(id) && jget<bool>(z, "finished", false))
                                      notify("ZONE REPRISE · " + jstr(z, "name"), "Terminée par le groupe de renfort " + jstr(z, "finished_by", "?") + ".", kGreen,
                                             raidmenu::Section::Zones, "sounds/boss_phase_clear.wav", false, id != run_->zone());  // 2.142.2
                                  else if (branchRead_ && !retake_.count(id) && out.count(id) && !(run_ && run_->wipedZone() == id))  // own wipe: told already
                                      notify("ZONE À REPRENDRE · " + jstr(z, "name"), out[id] + " est tombé : un groupe qui a fini sa zone peut la reprendre.", kDanger,
                                             raidmenu::Section::Remaining, "sounds/enemy_alert.wav", false, id != run_->zone());  // 2.142.2
                              }
                          branchRead_ = true;
                          retake_ = std::move(out);
                      }),
                      false);
    }

    /// Titan 13 (« des décomptes, pas des chronomètres ») : the event's end (`ends_at`: its start plus its format's
    /// length), read once and carried into the raid's own seconds (the HUD's countdown, the journal). Display only.
    void fetchEventEnd() {
        eventAsked_ = true;
        g_.online.get("/api/v1/raids/events/" + entry_.eventId, OnlineService::guard(life_, [this](const ApiResult& r) {
                          if (!r.ok || !run_) {
                              if (!r.ok) eventAsked_ = false;  // asked again with the branch's map
                              return;
                          }
                          const raids::Event e = raids::parseEvent(jfield(r.data, "event", Json()));
                          if (e.endsAt <= 0) return;
                          const int64_t left = e.endsAt - raidui::nowUtc(r.fromCache ? 0 : raidui::skewOf(r.data));
                          raidEnd_ = raidSeconds() + static_cast<float>(left);
                          raidEndKnown_ = true;
                      }));
    }

    float raidSeconds() const { return run_ ? static_cast<float>(run_->tick()) / static_cast<float>(kSimHz) : 0.0f; }

    /// Titan 13: the raid's clock: the time left before the event's end; in a test (no event), the length of the
    /// raid's default format (its longest: as an event of that format ends) from the test's start.
    raidhud::RaidClock raidClock() const {
        raidhud::RaidClock c;
        c.now = sim_ ? static_cast<float>(sim_->tick()) / static_cast<float>(kSimHz) : raidSeconds();
        if (raidEndKnown_) {
            c.deadline = true;
            c.end = raidEnd_;
        } else if (test_ && branch_ && branch_->horloger()) {
            // Raid 2: the raid lasts two hours (horloger.json), a test as well.
            c.deadline = true;
            c.end = static_cast<float>(raid::Horloger::builtin() ? raid::Horloger::builtin()->minutes : 120) * 60.0f;
        } else if (test_) {
            if (const raid::CatalogEntry* re = raid::findRaid("asterion"); re && !re->formats.empty()) {
                const raid::CatalogFormat& f = re->formats[static_cast<size_t>(std::clamp(re->defaultFormat, 0, static_cast<int>(re->formats.size()) - 1))];
                c.deadline = f.maxMinutes > 0;
                c.end = static_cast<float>(f.maxMinutes) * 60.0f;
            }
        }
        return c;
    }

    std::string seatName(int seat) const {
        if (seat == local_) return g_.online.username().empty() ? "Vous" : g_.online.username();
        if (relay_.on && relay_.started) {
            // 2.80: a real player of the test on this seat (the relay's places, their names), else as below.
            const std::string who = relayName(sim_ ? boundPlace_.first : 0, seat);
            if (!who.empty()) return who;
            if (seat == 0 && !sim_) return relay_.admin ? std::string("Vous") : std::string("Administrateur");
            if (seat == 0 && !simSetup_.fullGroups) return "Place libre (administrateur)";
        }
        if (sim_) {
            // 2.77: the free place of every group is the administrator's; the others its simulated players.
            if (seat == 0) return simSetup_.fullGroups ? raid::TestSession::botName(0) : std::string("Place libre (vous)");  // 2.77.3
            return seat < sim_->group(shownGroup()).seats ? raid::TestSession::botName(seat) : "Place libre";  // §41: 2 to 8 places
        }
        // 2.72: a test's simulated players (the seats beyond them are free).
        if (session_) return seat < session_->players() ? raid::TestSession::botName(seat) : "Place libre";
        if (link_ && link_->lobby().is_object())
            for (const auto& s : jfield(link_->lobby(), "seats", Json::array()))
                if (jget<int>(s, "seat", -1) == seat && !jstr(s, "name").empty()) return jstr(s, "name");
        return "Joueur " + std::to_string(seat + 1);
    }

    // ------------------------------------------------------------------ drawing

    void render(float alpha) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);  // first: it gives ui.r() (2.70: also as the first screen)
        HudArt art(ui.r(), ui.app().resources());
        Renderer& r = ui.r();
        ui.pushId("raidgame");
        bannerOk_ = false;  // 0305: set again at the end of a frame of play
        if (handedOver_) {  // 2.144: rebuilt: the new screen comes (its fade)
            art.flat({0, 0, ui.screenW(), ui.screenH()}, 0.0f, Color{11, 10, 28, 255});
            ui.popId();
            ui.end();
            return;
        }
        if (!run_ || catching_ || (relay_.on && !relay_.started)) {  // 2.80: a relayed test before its first step
            art.flat({0, 0, ui.screenW(), ui.screenH()}, 0.0f, Color{11, 10, 28, 255});
            drawWaiting();
        } else {
            GameWorld& w = run_->world();
            // 2.68: in a gigaboss's arena, its own camera (display only): the whole arena first, then a
            // view sized for this player; elsewhere the world's camera.
            // 2.77.2: a world that no longer steps (the group wiped, everyone waiting for a power's choice) is
            // drawn as it is: with the app's alpha, which changes at every frame, its camera and every body
            // that moved at its last step swung between their last two states (« le jeu tremble »).
            const float shown = downed::drawAlpha(!run_->wiped() && !w.powerOffer(), alpha);
            WorldView view = spec_.on && spec_.free  ? spec_.view(r.width(), r.height())  // 2.75: the spectator's free camera
                             : arenaCam_.active() ? arenaCam_.view(r.width(), r.height())
                                                  : w.camera().view(r.width(), r.height(), shown);
            view = blend_.apply(view, g_.app.frameTime() / 1000.0f);  // 2.77.2: another player watched: eased, never a cut
            view_ = view;
            RenderOptions opt;
            opt.lighting = g_.settings.graphics.dynamicLighting;
            opt.debug = g_.app.debugOverlay;
            // Titan 20 / Horloger 4 (docs/RAIDS.md §51): the vestiaire's world kept as drawn (its last image: the transition
            // closes over it), then the arena under the transition's motif.
            ArenaTransition& tr = arena_.transition();
            tr.beginCapture(r, run_->focusedZone() == raid::kLairArmory && !g_.app.headless());
            if (tr.frozen()) {
                tr.drawFrozen(r);
            } else {
                renderer_.render(r, g_.app.resources(), w, view, shown, opt);
                if (showCompanion(w)) companion_.draw(r, view, companionPose(g_.companion));  // 2.163
                drawGigabossWorld(w, view);  // 2.68: its vents, its carapace (over the arena, under the HUD)
                drawSwitches(w, view);      // 2.68: the group's plates
                if (branch_->horloger()) {
                    // Raid 2: its pills keep off the HUD's panels as drawn at the last frame — the notifications' area only while
                    // it shows some (else a room's rule under it, the band below the minimap, found no place).
                    horlogerview::avoid(shownPanels());
                    horlogerview::drawWorld(g_.ui, g_.app.resources(), *run_, w, view, clock_);  // its missions, its well
                }
            }
            tr.endCapture(r);
            tr.draw(r, g_.app.resources());
            // 2.77.2: down or spectating: a light filter over the world (the HUD stays as readable).
            if (downed::stateOf(ownWorld(w), local_, spec_.on && !sim_) != downed::State::None) downed::drawFilter(r, ui.screenW(), ui.screenH());
            {
                // The vitals, powers and gigaboss bar of this computer's player, at the raid layout's
                // places (2.72, Paramètres › HUD › « Raids »; display only).
                GameWorld::PlayerScope me(w, std::clamp((spec_.on || (sim_ && local_ < 0)) && watchSeat_ >= 0 ? watchSeat_ : local_, 0, w.teamSize() - 1));
                hudSettings_ = raidhud::hudSettings(g_.settings.gameplay);
                hud_.setHintAvoid(shownPanels());  // its hints keep off the raid's panels (the chat…), as drawn at the last frame
                // 2.129: the bosses' floating bars keep off the world's mission pills (raid 2, drawn just before).
                std::vector<Rect> labelAvoid = branch_->horloger() ? horlogerview::drawn() : std::vector<Rect>{};
                if (!fps_.rect().empty()) labelAvoid.push_back(fps_.rect());  // 2.132: the FPS (last frame)
                hud_.setWorldLabelAvoid(std::move(labelAvoid));
                hud_.render(ui, w, view, nullptr, hudSettings_);
                bannerMe_ = Hud::novaOnScreen(w, view);  // 0305: what an invitation's banner keeps off (this player, the boss)
                bannerBoss_ = Hud::bossOnScreen(w, view);
                hudAreas_ = {};
                auto areaOf = [&](HudElement e) {
                    if (!hudVisible(hudSettings_, e)) return Rect{};
                    return hud_.area(ui, w, e, hud_.place(ui, w, hudSettings_, e));
                };
                hudAreas_.vitals = areaOf(HudElement::Vitals);
                hudAreas_.powers = areaOf(HudElement::Powers);
                hudAreas_.boss = areaOf(HudElement::Boss);
            }
            fps_.layout(ui, g_.settings.graphics.showFps, fpsTaken());  // 2.132
            drawRaidHud(w);
            drawArmoryLabels(w, view);  // 2.77: the names of the armory's powers
            drawPassagePrompt(w, view);  // titan 22 / Horloger 5: « Interagir » takes a passage
            drawArrows(w, view);  // first: the bubbles keep off them
            if (test_ && !paused_ && !ended_ && !overlay_.menu.isOpen()) drawBotThoughts(w, view);  // 2.79
            fps_.draw(ui);  // 2.132: over the game and its HUD, under the map, the menus and the pause
            if (bigMap_ && !paused_ && !ended_) drawBigMap(w);
            drawArenaIntro();
            if (reconnect_.active() && !paused_ && !ended_) drawReconnect();
            if (bannerLayout_.panel.w > 0.0f) drawBanner();  // 2.75: the group wiped; 2.77.2: this player down (placed by drawRaidHud)
            if (passageLayout_.panel.w > 0.0f) passagewait::draw(ui, passageLayout_);  // 2.80 (placed by drawRaidHud)
            if (overlay_.menu.isOpen() && !paused_ && !ended_) drawMenu(w);  // 2.75.5: opened by the player
            if (wheel_.open && !paused_ && !ended_) botsui::drawWheel(ui, wheel_, g_.settings.gameplay.raidHud.thoughts, view, wheelKeys());  // 2.79
            if (sim_ && local_ < 0 && !paused_ && !bigMap_ && simPanel_ < 0 && !overlay_.menu.isOpen()) drawSimWatch();  // 2.77
            if (sim_ && simPanel_ >= 0 && !paused_) drawSimPanel();                                                       // 2.77
            if (paused_ && !ended_) drawPause();
            if (ended_) drawEnd();
            if (guests_ && guests_->isOpen() && !ended_) guests_->draw();  // 2.80: the invited players (over the game, which goes on)
            if (playersOpen_ && !ended_) drawPlayersWindow();  // 2.144: an invited player's « Joueurs du test »
            if (sim_) drawSimBanner();  // 2.77: « TEST LOCAL — rien n'est envoyé », over everything
            // 0305: where an invitation's banner may go (OnlineToasts, drawn after this scene): off what this frame drew.
            bannerOk_ = !paused_ && !ended_ && !bigMap_ && !overlay_.menu.isOpen() && !wheel_.open && simPanel_ < 0 && !guestsOpen() &&
                        !reconnect_.active() && !arenaCam_.intro() && !w.cinematic().active() && !(sim_ && local_ < 0);
            bannerAvoid_.clear();
            if (bannerOk_) {
                bannerAvoid_ = hudTaken();
                hud_.occupied(bannerAvoid_);
                if (branch_->horloger()) {
                    const std::vector<Rect>& pills = horlogerview::drawn();
                    bannerAvoid_.insert(bannerAvoid_.end(), pills.begin(), pills.end());
                }
                for (const Rect& o : {bannerLayout_.panel, passageLayout_.panel, fps_.rect(), statusRect_, bannerMe_, bannerBoss_})
                    if (!o.empty()) bannerAvoid_.push_back(o);
            }
        }
        ui.popId();
        ui.end();
    }

    // ------------------------------------------------------------------ 2.77: the full raid's simulation

    /// « Simuler un raid complet »: every branch and the heart, played locally by simulated players
    /// (raid::RaidSimulation); this computer takes the free place of a group or watches one. Nothing is
    /// ever sent: no network call, no report, no reward.
    void beginSim() {
        if (!g_.online.isAdmin() && !simSetup_.capture && !(relay_.on && !relay_.admin)) {  // 2.80: an invited player too
            fail_ = "Réservé aux administrateurs connectés à Cosmic Online.";
            return;
        }
        if (relay_.bad) {
            fail_ = "Les réglages de ce test sont illisibles pour cette version du jeu : mettez le jeu à jour.";
            return;
        }
        ResourceManager& res = g_.app.resources();
        WorldServices ws{res, g_.app.audio(), g_.content, &g_.app.input(), g_.settings.graphics.screenShake,
                         g_.settings.graphics.particleQuality == 0 ? 0.4f : g_.settings.graphics.particleQuality == 1 ? 0.7f : 1.0f};
        // 2.80: built the same way on every computer of a relayed test, every group at the same speed (×1).
        if (!(relay_.on && !relay_.admin)) {
            raid::RelayedTestConfig c;
            c.fullRaid = true;
            c.raid = simSetup_.raid;              // raid 2: its worlds, its groups of 8, its final route
            c.raidPlayers = simSetup_.players;    // §41: over seven groups
            c.fullGroups = simSetup_.fullGroups;  // 2.77.3: « Joueurs par groupe »
            c.skill = simSetup_.skill;
            c.difficulty = simSetup_.difficulty;  // titan 13
            c.invincible = simSetup_.invincible;
            c.botsInvincible = simSetup_.botsInvincible;
            relay_.config = c;
        }
        if (relay_.on) simSetup_.background = 1;
        // 2.143.1 (docs/PERFORMANCE.md « Entrer dans un raid »): the groups' worlds built by a worker behind the waiting card
        // (their images handed out without their pixels, their musics handed to this thread), never in the frame that opens
        // the screen; the same simulation, built the same way, its first step once it is there. A relayed test (its link
        // waits for it) and a headless run (its frames counted) build it here, as before.
        if (!relay_.on && !g_.app.headless()) {
            auto built = std::make_shared<std::unique_ptr<raid::RaidSimulation>>();
            simBuilt_ = built;
            simLoad_.start([built, ws, c = relay_.config, bg = simSetup_.background, weight = simWeight_](BackgroundLoad::Progress& p) -> std::string {
                p.step("Préparation des mondes du raid", 0.0f, 1.0f);
                const sysinfo::Heap before = sysinfo::heap();
                *built = raid::buildRaidSimulation(ws, c, bg);
                *weight = heapGrowth(before);
                return *built ? std::string() : std::string(kSimMissing);
            });
            return;
        }
        const sysinfo::Heap before = sysinfo::heap();
        sim_ = raid::buildRaidSimulation(ws, relay_.config, simSetup_.background);
        *simWeight_ = heapGrowth(before);
        simReady();
    }
    /// 2.143.1: what a build took from the heap (the reports' « raid_sim_mb »: the groups' worlds, about).
    static uint64_t heapGrowth(const sysinfo::Heap& before) {
        const sysinfo::Heap after = sysinfo::heap();
        return before.valid && after.valid && after.used > before.used ? after.used - before.used : 0;
    }
    static constexpr const char* kSimMissing = "Les branches du raid sont introuvables dans les données du jeu : réinstallez le jeu.";

    /// The simulation built (here or by the worker): shown.
    void simReady() {
        if (!sim_) {
            fail_ = kSimMissing;
            return;
        }
        hud_.setRaidView(true);
        // 2.143.1: the reports count the simulation's worlds (their weight when built, the groups).
        simHolder_ = memory::HolderScope("raid_sim_mb", "raid_sim_groups", [this] {
            return memory::Measure{*simWeight_, sim_ ? static_cast<int64_t>(sim_->groups().size()) : int64_t{0}};
        });
        bindView();
        if (simSetup_.panel >= 0) openSimPanel(simSetup_.panel);
    }

    /// 2.143.1: each frame while the worker builds the simulation: taken once it has ended (joined: nothing shared any more).
    void pollSimLoad() {
        if (!simBuilt_ || !simLoad_.poll()) return;
        const auto built = std::move(simBuilt_);
        if (simLoad_.failed()) {
            fail_ = simLoad_.error();
            return;
        }
        sim_ = std::move(*built);
        simReady();
    }

    /// The group shown: its run, its branch, this computer's seat (0 when it holds the free place, else
    /// -1 and the seat watched).
    void bindView() {
        const auto [gi, seat] = simPlace();
        const raid::RaidSimulation::Group& g = sim_->group(gi);
        boundSession_ = g.session.get();
        boundPlace_ = {gi, seat};
        run_ = &g.session->run();
        branch_ = &run_->branch();
        entry_.group = g.id;
        local_ = seat;
        GameWorld& w = run_->world();
        if (local_ >= 0) watchSeat_ = -1;
        else if (watchSeat_ < 1 || watchSeat_ >= w.teamSize() || w.member(watchSeat_).presence == GameWorld::Presence::Vacant) watchSeat_ = 1;
        run_->setCameraFollow(local_ >= 0 ? local_ : watchSeat_);
        if (relay_.on) syncQuiet();
        zoneReady();
    }

    /// The group shown and this computer's seat in it (-1: watching). 2.80: a relayed test — the administrator's
    /// place as the simulation holds it, an invited player's as the relay gives it; else the group they watch.
    std::pair<int, int> simPlace() const {
        const int n = static_cast<int>(sim_->groups().size());
        if (!relay_.on) return {sim_->viewed(), sim_->seated() ? 0 : -1};
        if (relay_.admin && sim_->seated()) return {sim_->viewed(), 0};
        if (!relay_.admin && relay_.started) {
            const coopnet::TestSeat e = myPlace();
            // §42: a place in a spectating group: the view goes to a group still playing.
            if (e.placed() && e.group < n && !sim_->group(e.group).spectating) return {e.group, e.seat};
        }
        return {relayShown(), -1};
    }

    /// The group a relayed test's player watches while not placed in one (§42: never a spectating one while another plays).
    int relayShown() const {
        const int n = static_cast<int>(sim_->groups().size());
        const int g = std::clamp(relay_.shown, 0, n - 1);
        if (!sim_->group(g).spectating) return g;
        const std::vector<int> playing = sim_->playing();
        return playing.empty() ? g : playing.front();
    }
    int shownGroup() const { return relay_.on ? boundPlace_.first : sim_->viewed(); }
    /// §42: the group whose place this computer keeps while it spectates (its Gigaboss fell before the seven), -1 none.
    int simHome() const {
        if (!relay_.on) return sim_->home();
        if (relay_.admin) return sim_->home();
        const coopnet::TestSeat e = myPlace();
        return e.placed() && e.group < static_cast<int>(sim_->groups().size()) && sim_->group(e.group).spectating ? e.group : -1;
    }
    bool shownSeated() const { return relay_.on ? boundPlace_.second >= 0 : sim_->seated(); }

    /// One step of the raid, within the image's budget of time (the main thread never waits on it: past
    /// the budget the raid runs slower than real time, and the screen says so).
    void stepSim() {
        ++simWanted_;
        if (simSpent_ > kSimBudgetMs) return;
        const auto t0 = std::chrono::steady_clock::now();
        // 2.95: neutral too while the raid's menu or its chat is open (raidmenu::Hold), as in the other modes.
        InputFrame f = overlay_.frame(g_.app.input().consumePlayerInput(), paused_ || wheel_.open || simPanel_ >= 0 || !sim_->seated(),
                                      g_.app.topScene() != this, false);
        if (sim_->seated()) withPendingOrder(f);  // 2.79: an order of the wheel rides on this frame (the group played)
        if (run_->world().powerOfferFor(0) && sim_->seated() && pendingChoice_ != 0) {
            f.choice = pendingChoice_;  // the armory's choice window, through the frame
            pendingChoice_ = 0;
        }
        sim_->step(f);
        ++simDone_;
        ++tick_;
        simSpent_ += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        // The group shown went to another branch or to the heart (a new instance), or this player lost
        // their place (the group wiped): shown again.
        afterSimStep();
    }

    /// After a step of the whole raid (local or relayed): the group shown went to another branch or to the
    /// heart (a new instance), or this player's place changed (the group wiped, another group joined): shown
    /// again; else the notifications of the step.
    void afterSimStep() {
        // Revived while watching another group: the simulation gave their place back (RaidSimulation::downHome): told once,
        // the view comes back to them below (bindView, then ownViewBack).
        if (!relay_.on) {
            if (downHomeSeen_ >= 0 && sim_->downHome() < 0 && sim_->seated() && sim_->viewed() == downHomeSeen_)
                note("RÉANIMÉ — de retour dans votre groupe : la vue et les commandes sont à nouveau les vôtres", kGreen);
            downHomeSeen_ = sim_->downHome();
        }
        const auto place = simPlace();
        if (sim_->group(place.first).session.get() != boundSession_ || place != boundPlace_) {
            if (run_->wipedNow()) groupWiped();
            bindView();
            simEnded();
            return;
        }
        if (relay_.on) syncQuiet();
        if (const int z = run_->zoneFinishedNow()) zoneDone(z);
        if (run_->wipedNow()) groupWiped();
        if (run_->heartWonNow()) playVictory();
        simEnded();  // §43
        if (run_->zoneSerial() != serial_) zoneReady();
    }

    /// §43: the simulated raid decided (the Heart's fall, the time over, every group wiped): its films, then the end screen
    /// and back to the administration (never a test left running with nothing more to do).
    void simEnded() {
        using O = raid::RaidSimulation::Outcome;
        if (overPlayed_ || sim_->outcome() == O::Running) return;
        if (sim_->outcome() == O::Victory) playVictory();
        else raidOver(sim_->outcome() == O::DefeatTime ? "defaite_temps" : "defaite_groupes");
    }

    /// §42: this computer's place in the full raid: its group finished its branch (spectators: the view goes to a group
    /// still playing), or plays again (a call for help answered, the Cœur): told once each.
    void simHomeTold(const std::pair<int, int>& place) {
        const int home = simHome();
        if (home >= 0 && homeSeen_ < 0) {
            const raid::RaidSimulation::Group& g = sim_->group(home);
            if (sim_->moves())  // Horloger 6: a world finished, its group spectates as Asterion's
                notify("VOTRE GROUPE A FINI SON MONDE", g.name + " regarde les groupes encore en jeu jusqu'à la chute des six gardiens, un appel à l'aide ou la fin du raid.",
                       kGreen, raidmenu::Section::Group, "sounds/checkpoint.wav");
            else
                notify("VOTRE GROUPE A FINI SA BRANCHE", g.name + " regarde les groupes encore en jeu jusqu'à la chute des sept Gigaboss, un appel à l'aide ou la fin du raid.",
                       kGreen, raidmenu::Section::Group, "sounds/checkpoint.wav");
        } else if (home < 0 && homeSeen_ >= 0 && place.second >= 0 && place.first == homeSeen_) {  // the same group, playing again
            const raid::RaidSimulation::Group& g = sim_->group(place.first);
            if (g.branch != sim_->heartIndex())  // titan 23 / Horloger 6: the wiped group's instance, exactly as it was left
                notify("APPEL À L'AIDE — votre groupe repart",
                       g.name + " remplace le Groupe " + std::to_string(g.relieves) + ", éliminé : " + g.session->run().branch().name +
                           ". Tout y reste comme il l'a laissé ; vous arrivez à son dernier point de passage.",
                       kGold, raidmenu::Section::Group, "sounds/portal.wav");
            else if (!sim_->moves())
                notify("LE CŒUR D'ASTERION EST OUVERT", "Les sept Gigaboss sont tombés : " + g.name + " y va, dans sa propre instance.", kGold,
                       raidmenu::Section::Group, "sounds/portal.wav");
        }
        homeSeen_ = home;
        // Raid 2: this computer's group goes to another world (its guardian fell), or to the final route (the six fell).
        if (sim_->moves() && place.second >= 0) {
            const raid::RaidSimulation::Group& g = sim_->group(place.first);
            // Horloger 6: a group goes to another world to relieve a wiped group (told above), or to the final route; Horloger 7:
            // first to a world no group had started (a group that relieved one never goes to such a world: none was left).
            if (place.first == partSeen_.first && g.branch != partSeen_.second && partSeen_.second >= 0) {
                const std::string where = g.session->run().branch().name;
                if (g.branch == sim_->heartIndex())
                    notify("LA ROUTE FINALE EST OUVERTE", g.name + " rejoint " + where + ", dans sa propre instance.", kGold, raidmenu::Section::Group,
                           "sounds/portal.wav");
                else if (g.relieves == 0)
                    notify("UN MONDE LIBRE — votre groupe repart", g.name + " a fini son monde : aucun groupe n'avait encore commencé " + where + ", il y va.",
                           kGold, raidmenu::Section::Group, "sounds/portal.wav");
            }
            partSeen_ = {place.first, g.branch};
        }
    }

    /// Raid 2: its guardians fallen and its final gigaboss (« Gardiens tombés : 2 / 6 · L'Innommé : scellé »); `brief` without the
    /// health taken.
    std::string simFinalLine(bool brief) const {
        const int heart = sim_->heartIndex();
        const std::string boss = heart >= 0 ? sim_->branches()[static_cast<size_t>(heart)]->gigaboss : std::string("?");
        const std::string state = sim_->heartFallen() ? std::string("vaincu")
                                  : sim_->heartOpen() ? (brief ? std::string("debout") : "combattu, " + std::to_string(sim_->heartTaken() / 100) + " % de sa vie ôtés")
                                                      : std::string("scellé");
        return "Gardiens tombés : " + std::to_string(sim_->gigabossesDown()) + " / " + std::to_string(sim_->partCount()) + " · " + boss + " : " + state;
    }

    /// §42: the group shown spectates (its Gigaboss fell before the seven: its instance no longer steps): the view goes to a
    /// group still playing (local; a relayed test's place: simPlace picks it).
    void simFollowPlay() {
        if (relay_.on || sim_->seated()) return;
        const raid::RaidSimulation::Group& shown = sim_->group(sim_->viewed());
        if (!shown.spectating) return;
        const std::vector<int> playing = sim_->playing();
        if (playing.empty()) return;
        sim_->watch(playing.front());
        bindView();
    }

    /// Once an image: its budget again, the speed measured, the world's events as notes, the zones to take
    /// back (the large map), the spectator's keys.
    void updateSim() {
        if (!sim_) return;
        simHomeTold(simPlace());  // §42
        simFollowPlay();
        simSpent_ = 0.0;
        panelJustClosed_ = false;
        if (clock_ - speedAt_ >= 1.0f) {
            speedPct_ = simWanted_ > 0 ? static_cast<int>(100 * simDone_ / simWanted_) : 100;
            simWanted_ = simDone_ = 0;
            speedAt_ = clock_;
        }
        const auto& feed = sim_->feed();
        for (const auto& e : feed)
            if (e.tick > feedSeen_ || (feedSeen_ == 0 && e.tick == 0 && !feedStarted_)) {
                using K = raid::RaidSimulation::WorldEvent::Kind;
                note(e.text, e.kind == K::Danger ? kDanger : e.kind == K::World ? kGold : e.kind == K::Branch ? kGreen : kSky);
            }
        if (!feed.empty()) feedSeen_ = feed.back().tick;
        feedStarted_ = true;
        retake_ = sim_->retake(sim_->group(shownGroup()).branch);
        InputManager& in = g_.app.input();
        if (simPanel_ >= 0) {
            // 2.79: the keys read from the input (the UI is not begun yet on the first image: a capture opens the panel at once).
            simKeys_.update(in);  // titan 13: its tabs on a fresh press only
            if ((in.menuPressed(Action::MenuBack) && !in.capturing()) || in.menuPressed(Action::Pause)) {
                simPanel_ = -1;
                panelJustClosed_ = true;  // the same press must not open the pause
            } else if (simKeys_.fresh(in, Action::RaidMap)) {
                simPanel_ = (simPanel_ + 1) % kSimTabs;  // 2.79: the panel's next tab (M, Retour on the gamepad)
            } else if (simPanel_ == 1) {
                // 2.79: the contributions' keys (parts, tabs, sort, rows); Échap / B closes the panel above.
                simContrib_.handleKeys(in, simContribModel());
            } else if (simPanel_ >= 4) {
                // §42: the raid menu's sections in the panel: Haut / Bas scroll, Entrée / A acts (« Chat du raid »).
                if (simKeys_.pressed(in, Action::MenuUp)) overlay_.menu.scrollBy -= 90.0f;
                if (simKeys_.pressed(in, Action::MenuDown)) overlay_.menu.scrollBy += 90.0f;
                overlay_.menu.confirm = simKeys_.pressed(in, Action::MenuConfirm);
            }
            return;
        }
        // Watching a group: the previous / next of its players in play (Q / E, LB / RB), §42 across the groups still
        // playing; the previous / next group (Haut / Bas).
        if (local_ < 0 && !paused_ && !bigMap_ && !chat_.open && run_ && g_.app.topScene() == this && !overlay_.menu.isOpen()) {
            if (in.menuPressed(Action::MenuTabNext)) watchNext(+1);
            if (in.menuPressed(Action::MenuTabPrev)) watchNext(-1);
            if (in.menuPressed(Action::MenuUp)) simWatchGroup(-1);
            if (in.menuPressed(Action::MenuDown)) simWatchGroup(+1);
        }
    }

    /// Whether seat `s` of the group shown has a player (in the world of its own zone).
    bool simSeatTaken(int s) const {
        const GameWorld* sw = run_->worldOf(run_->zoneOf(s));
        return sw && s < sw->teamSize() && sw->member(s).presence != GameWorld::Presence::Vacant;
    }

    void simSetWatchSeat(int s) {
        if (s != watchSeat_) blend_.start(view_);  // 2.77.2: eased
        watchSeat_ = s;
        run_->setCameraFollow(s);
        renderer_.setOpaquePlayers(1u << s);
    }

    /// The next (+1) or previous (−1) player of the group shown; §42: past its last (first) one, the first (last) player of
    /// the next (previous) group still playing (it wraps within the group when it is the only one).
    void watchNext(int dir) {
        const int n = run_->world().teamSize();
        for (int s = (watchSeat_ < 0 ? (dir > 0 ? -1 : n) : watchSeat_) + dir; s >= 0 && s < n; s += dir)
            if (simSeatTaken(s)) {
                simSetWatchSeat(s);  // 2.78: every player of the group, whatever their zone
                return;
            }
        const std::vector<int> playing = sim_->playing();
        const int shown = shownGroup();
        const bool alone = playing.empty() || (playing.size() == 1 && playing.front() == shown);
        if (!alone && simWatchGroup(dir, dir < 0)) return;
        for (int k = 1; k <= n; ++k) {  // round the group
            const int s = ((watchSeat_ < 0 ? 0 : watchSeat_) + dir * k + n * 4) % n;
            if (simSeatTaken(s)) {
                simSetWatchSeat(s);
                return;
            }
        }
    }

    /// §42: the next (+1) or previous (−1) group still playing (in their order; it wraps), its first player (`last`: its
    /// last one). False when there is none.
    bool simWatchGroup(int dir, bool last = false) {
        const std::vector<int> playing = sim_->playing();
        if (playing.empty()) return false;
        const int shown = shownGroup();
        const int G = static_cast<int>(playing.size());
        int at = -1;
        for (int k = 0; k < G; ++k)
            if (playing[static_cast<size_t>(k)] == shown) at = k;
        int next = 0;
        if (at < 0) {
            next = dir > 0 ? 0 : G - 1;
            for (int k = 0; k < G; ++k)  // from a group that no longer plays: the nearest after it (before it)
                if (dir > 0 ? playing[static_cast<size_t>(k)] > shown : playing[static_cast<size_t>(G - 1 - k)] < shown) {
                    next = dir > 0 ? k : G - 1 - k;
                    break;
                }
        } else {
            next = ((at + dir) % G + G) % G;
        }
        const int panel = simPanel_;
        simWatch(playing[static_cast<size_t>(next)]);
        simPanel_ = panel;
        if (!run_) return true;
        const int n = run_->world().teamSize();
        for (int k = 0; k < n; ++k) {
            const int s = last ? n - 1 - k : k;
            if (simSeatTaken(s)) {
                simSetWatchSeat(s);
                break;
            }
        }
        return true;
    }

    /// The panel's tabs: its own four, then (§42) the raid menu's « Ce qu'il reste à faire », « Groupe » and « Journal ».
    static constexpr int kSimTabs = 7;
    static raidmenu::Section simSection(int tab) {
        return tab == 4 ? raidmenu::Section::Remaining : tab == 5 ? raidmenu::Section::Group : raidmenu::Section::Journal;
    }

    void openSimPanel(int tab) {
        simPanel_ = std::clamp(tab, 0, kSimTabs - 1);
        simKeys_.reset();  // titan 13: what is held now waits for its release (its tabs, its table's sort)
        simContrib_.keys.reset();
        bigMap_ = false;
        g_.ui.setFocus("raidgame/simpanel/close");
    }

    /// « TEST LOCAL — rien n'est envoyé » first, then where this player is (the line is fitted from its start).
    std::string simStatus() const {
        const raid::RaidSimulation::Group& g = sim_->group(shownGroup());
        std::string t = (relay_.on ? std::string("TEST EN LIGNE — rien n'est compté · ") : std::string("TEST LOCAL — rien n'est envoyé · ")) + g.name + " · " +
                        g.session->run().branch().name;
        // §41: the raid decided (a defeat stops it), said right after where this player is.
        if (sim_->outcome() != raid::RaidSimulation::Outcome::Running) t += " · " + simOutcome();
        if (g.wiped) t += " · groupe éliminé (spectateurs)";
        else if (shownSeated()) t += local_ == 0 && g.session->autopilot() ? " · vous : pilote automatique (AFK)" : " · vous jouez";
        else t += " · vous regardez";
        if (const int home = simHome(); home >= 0) t += " · votre groupe : spectateurs (" + sim_->group(home).name + ")";  // §42
        if (simSetup_.background > 1) t += " · autres groupes ×" + std::to_string(simSetup_.background) + " (accéléré)";
        if (speedPct_ < 97) t += " · simulation à " + std::to_string(speedPct_) + " % du temps réel";
        return t;
    }

    /// The banner over everything that dims the screen (the pause, the raid's panel): always visible.
    void drawSimBanner() {
        if (!(paused_ || simPanel_ >= 0) || statusRect_.w <= 0.0f) return;
        raidhud::drawLineBox(g_.ui, statusRect_, statusK_, simStatus(), kGold, true);
    }

    /// Watching a group: whom (§42: its group and branch, and this computer's own group when it spectates), and how to
    /// change player or group (keyboard, gamepad, mouse), in a free place over the status. Measured: each line fitted.
    void drawSimWatch() {
        UIContext& ui = g_.ui;
        const float w = std::min(ui.s(680), ui.screenW() - ui.s(24)), h = ui.s(96);
        Rect box{statusRect_.w > 0.0f ? statusRect_.x : ui.s(12), (statusRect_.w > 0.0f ? statusRect_.y : ui.screenH()) - h - ui.s(10), w, h};
        for (int guard = 0; guard < 12; ++guard) {
            bool hit = false;
            for (const Rect& o : hudRects_)
                if (o.intersects(box) && !(o.x == statusRect_.x && o.y == statusRect_.y)) {
                    box.y = o.y - h - ui.s(8);
                    hit = true;
                }
            if (!hit) break;
        }
        if (box.y < ui.s(4)) return;
        ui.consumeNavigation(false, true);  // §42: Haut / Bas change the group watched, never a focus here
        ui.panel(box, true, 10);
        const raid::RaidSimulation::Group& g = sim_->group(shownGroup());
        const std::string who = watchSeat_ >= 0 ? seatName(watchSeat_) : std::string("le groupe");
        const float pad = ui.s(12), bw = ui.s(44), bh = ui.s(36), gap = ui.s(6);
        const float textW = box.w - pad * 2 - bw * 2 - gap * 2;
        fit(ui, "VOUS REGARDEZ · " + g.name + " · " + g.session->run().branch().name + " · " + who, {box.x + pad, box.y + ui.s(20)}, 15, textW, kGold,
            FontFace::Bold);
        // §42: this computer's group spectates (its branch finished), or the keys.
        const int home = simHome();
        std::string state;
        if (home >= 0) state = sim_->group(home).name + " (le vôtre) a fini sa branche : spectateurs jusqu'à la chute des sept, un appel à l'aide ou la fin du raid";
        else if (sim_->downHome() >= 0) state = sim_->group(sim_->downHome()).name + " (le vôtre) : vous êtes à terre, votre place est gardée ; réanimé, vous y revenez";
        else if (g.wiped) state = g.name + " est éliminé : ses joueurs regardent";
        fit(ui, state.empty() ? std::string("Vous ne jouez pas : vous regardez un groupe") : state, {box.x + pad, box.y + ui.s(46)}, 13, textW,
            home >= 0 ? kGreen : kDim);
        fit(ui, keyNames(Action::MenuTabPrev) + " / " + keyNames(Action::MenuTabNext) + " : joueur précédent / suivant · " + keyNames(Action::MenuUp) + " / " +
                    keyNames(Action::MenuDown) + " : groupe · Pause › Menu du raid : rejoindre, regarder",
            {box.x + pad, box.y + ui.s(72)}, 13, textW, kDim);
        UIContext::ButtonStyle bs;
        bs.small = true;
        ui.pushId("simwatch");
        const float bx = box.right() - pad - bw * 2 - gap, top = box.y + (h - bh * 2 - gap) * 0.5f;
        if (ui.button("prev", {bx, top, bw, bh}, "◀", bs)) watchNext(-1);
        if (ui.button("next", {bx + bw + gap, top, bw, bh}, "▶", bs)) watchNext(+1);
        if (ui.button("groupprev", {bx, top + bh + gap, bw, bh}, "▲", bs)) simWatchGroup(-1);  // §42
        if (ui.button("groupnext", {bx + bw + gap, top + bh + gap, bw, bh}, "▼", bs)) simWatchGroup(+1);
        ui.popId();
    }

    /// The raid's panel (from the pause): its groups (join, watch), the contributions of every player, the
    /// world's events, the titan's map with the state of the whole raid. Measured, scrolled, never over the
    /// status line.
    void drawSimPanel() {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        const float W = ui.screenW(), H = ui.screenH();
        ui.consumeNavigation(simKeys_.waitingH(), simKeys_.waitingV());  // titan 13: no focus moved by a direction held since it opened
        art.flat({0, 0, W, H}, 0.0f, Color{2, 4, 10, 170});
        const float bottom = statusRect_.w > 0.0f && statusRect_.y > H * 0.5f ? statusRect_.y - ui.s(10) : H - ui.s(24);
        // 2.79: the contributions (the titan and the table) on the whole width; opaque: nothing of the game under its texts.
        // 2.81.2: every tab the same panel (the width of « Contributions »): it no longer resizes at each tab.
        const float pw = W - ui.s(32);
        const Rect box{(W - pw) * 0.5f, ui.s(24), pw, std::max(ui.s(200), bottom - ui.s(24))};
        art.panel(box, ui.s(16), kSimPanelFill);
        art.rim(box, ui.s(16), ui.theme().accent.withAlpha(150), std::max(1.0f, ui.s(1.5f)));
        ui.pushId("simpanel");
        const float pad = ui.s(20), x = box.x + pad, w = box.w - pad * 2;
        const float closeW = ui.s(150), bh = ui.s(44);
        UIContext::ButtonStyle cs;
        cs.small = true;
        if (ui.button("close", {box.right() - pad - closeW, box.y + ui.s(14), closeW, bh}, "Fermer", cs)) {
            simPanel_ = -1;
            ui.popId();
            return;
        }
        // 2.79: « · » is not in the titles' font (Orbitron): dashes and a comma, as in the rest of the line.
        fit(ui, relay_.on ? "RAID COMPLET — TEST EN LIGNE, rien n'est compté" : "RAID COMPLET — TEST LOCAL, rien n'est envoyé", {x, box.y + ui.s(36)}, 20,
            w - closeW - ui.s(16), kGold, FontFace::Title);
        const std::vector<std::string> tabs = {"Groupes", "Contributions", "Événements du monde", sim_->moves() ? "Les mondes" : "Carte du titan",
                                               raidmenu::sectionLabel(raidmenu::Section::Remaining), raidmenu::sectionLabel(raidmenu::Section::Group),
                                               raidmenu::sectionLabel(raidmenu::Section::Journal)};
        // 2.81.2: one width for every tab (the widest name): choosing one never moves the others (a second row when needed).
        float chipsBottom = box.y + ui.s(70);
        const int t = raidui::tabs(ui, "tabs", x, box.y + ui.s(66), box.right() - pad, tabs, simPanel_, chipsBottom);
        if (t >= 0) simPanel_ = t;
        const Rect body{x, chipsBottom + ui.s(12), w, box.bottom() - pad - chipsBottom - ui.s(12)};
        if (simPanel_ == 0) drawSimGroups(body);
        else if (simPanel_ == 1) drawSimContributions(body);
        else if (simPanel_ == 2) drawSimFeed(body);
        else if (simPanel_ == 3 && sim_->moves()) drawSimWorlds(body);
        else if (simPanel_ == 3) drawSimTitan(body);
        else drawSimSection(body);
        ui.popId();
    }

    /// §42: a section of the raid's menu (the group shown) in the panel; its keys never move a focus (Entrée / A acts in it).
    void drawSimSection(const Rect& body) {
        UIContext& ui = g_.ui;
        ui.consumeNavigation(true, true);
        if (ui.focused("close")) ui.setFocus("section");  // Entrée / A: the section's, not « Fermer » (ids under raidgame/simpanel)
        const raidmenu::MenuAction act = raidmenu::drawSection(ui, overlay_.menu, menuData(run_->world()), simSection(simPanel_), body, "simsection");
        if (act.chat) {
            simPanel_ = -1;
            panelJustClosed_ = true;
            chat_.open = true;
            chatView_.focusPending = g_.app.input().lastDevice() == InputDevice::Gamepad ? raidchatui::View::Focus::Quick : raidchatui::View::Focus::Field;
            openedChat();
            overlay_.chatOpen = true;
        }
    }

    std::string groupWhere(const raid::RaidSimulation::Group& g) const {
        const raid::RaidRun& r = g.session->run();
        const raid::ZoneInfo* z = r.branch().zone(r.zone());
        return r.branch().name + " · " + (r.zone() == 0 ? std::string("Vestiaire") : z ? z->name : std::string("?"));
    }

    /// §41 (titan 16): how the simulated raid ended (« Victoire : Asterion est tombé », « Défaite : temps écoulé », « Défaite : tous
    /// les groupes éliminés »), else its time (« 12 min sur 60 »).
    std::string simOutcome() const {
        using O = raid::RaidSimulation::Outcome;
        switch (sim_->outcome()) {
            case O::Victory: return raids::outcomeText("victoire");
            case O::DefeatTime: return raids::outcomeText("defaite_temps");
            case O::DefeatWiped: return raids::outcomeText("defaite_groupes");
            default: break;
        }
        if (sim_->deadline() == 0) return {};
        return std::to_string(sim_->tick() / (60u * static_cast<uint32_t>(kSimHz))) + " min sur " + std::to_string(sim_->setup().minutes);
    }

    void drawSimGroups(const Rect& body) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        const std::string outcome = simOutcome();
        const std::string cost = std::to_string(static_cast<int>(sim_->avgStepMs() * 100.0 + 0.5) / 100) + "," +
                                 std::to_string(static_cast<int>(sim_->avgStepMs() * 100.0 + 0.5) % 100 / 10) + " ms";
        const std::string head = sim_->moves() ? (outcome.empty() ? std::string() : outcome + " · ") + simFinalLine(false) + " · coût d'un pas du raid : " + cost
                                               : (outcome.empty() ? std::string() : outcome + " · ") + "Gigaboss tombés : " + std::to_string(sim_->gigabossesDown()) + " / 7 · Cœur : " +
                                 (sim_->heartFallen() ? std::string("tombé") : sim_->heartOpen() ? "ouvert, " + std::to_string(sim_->heartTaken() / 100) + " % ôtés" : std::string("fermé")) +
                                 " · Reliques : " + std::to_string(sim_->relics()) + " / 7 · coût d'un pas du raid : " + cost;
        const bool lost = sim_->outcome() == raid::RaidSimulation::Outcome::DefeatTime || sim_->outcome() == raid::RaidSimulation::Outcome::DefeatWiped;
        fit(ui, head, {body.x, body.y + ui.s(10)}, 14, body.w, lost ? Color{255, 120, 120, 255} : kText, FontFace::Bold);
        const Rect list{body.x, body.y + ui.s(30), body.w, body.h - ui.s(30)};
        const float rowH = ui.s(72), gap = ui.s(8);
        const auto& groups = sim_->groups();
        ui.beginScroll("groups", list, static_cast<float>(groups.size()) * (rowH + gap));
        float y = list.y - ui.scrollOffset();
        const float bw = std::min(ui.s(150), list.w * 0.18f), bgap = ui.s(8);
        for (size_t i = 0; i < groups.size(); ++i, y += rowH + gap) {
            if (y + rowH < list.y || y > list.bottom()) continue;
            const raid::RaidSimulation::Group& g = *groups[i];
            const bool here = static_cast<int>(i) == shownGroup();
            const Rect row{list.x, y, list.w - ui.s(14), rowH};
            art.panel(row, ui.s(8), here ? Color{40, 34, 72, 255} : Color{22, 28, 60, 255});
            const float textW = row.w - bw * 2 - bgap * 3;
            int inPlay = 0, seats = 0;
            const raid::RaidRun& gr = g.session->run();
            // 2.77.3 (« Joueurs par groupe »): the administrator's seat, where they are not, is a simulated player's.
            // 2.78: each seat read in the world of its own zone (the group can be spread over several).
            for (int s = simSetup_.fullGroups && !(sim_->seated() && static_cast<int>(i) == sim_->viewed()) ? 0 : 1; s < raid::kMaxInstancePlayers; ++s) {
                const GameWorld* sw = gr.worldOf(gr.zoneOf(s));
                if (!sw || s >= sw->teamSize() || sw->member(s).presence == GameWorld::Presence::Vacant) continue;
                ++seats;
                inPlay += sw->member(s).presence == GameWorld::Presence::Playing;
            }
            std::string state = g.wiped ? "ÉLIMINÉ · ses joueurs regardent" : std::to_string(inPlay) + " / " + std::to_string(seats) + " joueurs simulés en jeu";
            // §40, §42: its gigaboss fell before the seven: its players spectate until a call for help or the Cœur; a group that
            // replaced a wiped one.
            if (g.spectating) state += " · SPECTATEURS (branche finie) : jusqu'à un appel à l'aide ou au Cœur";
            else if (g.waiting && sim_->moves()) state += " · monde fini : il part en aider un autre dans quelques secondes";
            else if (g.waiting) state += " · branche finie : spectateurs dans quelques secondes";
            if (sim_->home() == static_cast<int>(i) || sim_->downHome() == static_cast<int>(i)) state += " · VOTRE PLACE (gardée)";
            if (g.relieves > 0) state += " · a remplacé le Groupe " + std::to_string(g.relieves);
            if (here) state += shownSeated() ? " · VOUS ÊTES ICI" : " · vous regardez";
            if (relay_.on && relay_.started) {
                // 2.80: the real players of the test in this group.
                int real = 0;
                const coopnet::TestSeats t = link_->testSeatsAt(tick_);
                for (const coopnet::TestSeat& e : t) real += e.placed() && e.group == static_cast<int>(i);
                if (real > 0) state += " · " + std::to_string(real) + (real > 1 ? " joueurs réels" : " joueur réel");
            }
            fit(ui, g.name + " · " + groupWhere(g), {row.x + ui.s(12), row.y + ui.s(18)}, 16, textW, here ? kGold : kText, FontFace::Bold);
            fit(ui, state, {row.x + ui.s(12), row.y + ui.s(40)}, 13, textW, g.wiped ? kDanger : kGreen);
            const std::string plan = g.session->bots().plan();
            fit(ui, plan.empty() ? "—" : "Ce qu'ils font : " + plan, {row.x + ui.s(12), row.y + ui.s(60)}, 12, textW, kDim);
            const float by = row.y + (rowH - ui.s(44)) * 0.5f;
            // 2.80: an invited player is placed by the administrator: they only watch another group while not placed.
            const bool placedHere = relay_.on && !relay_.admin && shownSeated();
            if (!relay_.on || relay_.admin) {
                UIContext::ButtonStyle bs;
                bs.small = true;
                bs.enabled = !g.wiped && !g.spectating && !(here && shownSeated());  // §42: a spectating group plays nothing
                bs.primary = bs.enabled;
                if (ui.button("join" + std::to_string(g.id), {row.right() - bw * 2 - bgap * 2, by, bw, ui.s(44)}, "Rejoindre", bs)) simJoin(static_cast<int>(i));
            }
            UIContext::ButtonStyle ws;
            ws.small = true;
            ws.enabled = !(here && !shownSeated()) && !placedHere && !g.spectating;  // §42: nothing moves there
            if (ui.button("watch" + std::to_string(g.id), {row.right() - bw - bgap, by, bw, ui.s(44)}, "Regarder", ws)) simWatch(static_cast<int>(i));
        }
        ui.endScroll();
    }

    /// 2.79: the contributions of the whole simulated raid in THE contributions table (contrib::draw): the titan,
    /// each part with the groups that played there, « Raid entier » with every group; the simulation's numbers.
    void drawSimContributions(const Rect& body) {
        contrib::draw(g_, contribFigure_, body, simContribModel(), simContrib_);
    }

    /// 2.79: a simulated group's player (its seat), as its table names it (« Vous » on this computer's seat).
    contrib::Row simRow(bool viewed, const raid::ZoneContribution& c, int section, const std::string& tag) const {
        contrib::Row row;
        row.me = viewed && sim_->seated() && c.seat == 0;
        if (row.me) row.name = g_.online.username().empty() ? "Vous" : g_.online.username();
        else if (c.seat == 0) row.name = simSetup_.fullGroups ? raid::TestSession::botName(0) : std::string("Place libre (vous)");
        else row.name = raid::TestSession::botName(c.seat);
        row.color = seatColor(c.seat, row.me ? c.seat : -1);
        row.bossTenths = c.bossDamage;
        row.miniTenths = c.miniDamage;
        row.damageTenths = c.damage;
        row.support = c.support;
        row.mechanisms = c.mechanisms;
        row.objectives = c.objectives;
        row.deaths = c.deaths;
        row.revives = c.revives;
        row.revived = c.revived;
        row.v2 = c.v2;
        row.section = section;
        row.tag = tag;
        return row;
    }

    /// 2.79: one line per player of `rows` (a seat taken again, or a group's branches, added up) under `section`.
    void simRows(contrib::Table& t, bool viewed, const std::vector<raid::ZoneContribution>& rows, int section, const std::string& tag) const {
        for (const raid::ZoneContribution& c : rows) {
            if (c.seat < 0) continue;
            const contrib::Row r = simRow(viewed, c, section, tag);
            bool merged = false;
            for (contrib::Row& o : t.rows)
                if (!merged && o.section == section && o.tag == r.tag && o.name == r.name) {
                    o.bossTenths += r.bossTenths;
                    o.miniTenths += r.miniTenths;
                    o.damageTenths += r.damageTenths;
                    o.support += r.support;
                    o.mechanisms += r.mechanisms;
                    o.objectives += r.objectives;
                    o.deaths += r.deaths;
                    o.revives += r.revives;
                    o.revived += r.revived;
                    o.me = o.me || r.me;
                    merged = true;
                }
            if (!merged) t.rows.push_back(r);
        }
    }

    /// 2.79: the relic of branch `b` brought back (the optional objective of its secret zone, validated).
    bool simRelic(int b) const {
        const raid::Branch& br = *sim_->branches()[static_cast<size_t>(b)];
        for (const raid::ObjectiveInfo& o : br.objectives) {
            const raid::ZoneInfo* z = br.zone(o.zone);
            if (o.optional && z && z->secret && raid::Branch::done(sim_->mask(b), o.index)) return true;
        }
        return false;
    }

    /// 2.79: the model of the simulated raid's contributions (its own counts: nothing is sent, nothing invented):
    /// each part of the titan (its groups, its zones' tabs), « Raid entier » (a card per group, every player).
    contrib::Model simContribModel() const {
        contrib::Model m;
        m.embedded = true;
        m.partKey = keyNames(Action::MenuTabPrev) + " / " + keyNames(Action::MenuTabNext);
        m.extraKeys = keyNames(Action::RaidMap) + " : onglet suivant du panneau";
        m.legend = "Test local : chiffres comptés par la simulation de chaque groupe, rien n'est envoyé au serveur.";
        // §41: the raid decided, on the titan's map too.
        if (sim_->outcome() != raid::RaidSimulation::Outcome::Running) m.legend = simOutcome() + ". " + m.legend;
        m.tooltipNote = "Compté par la simulation (test local).";
        const auto& groups = sim_->groups();
        const auto& branches = sim_->branches();
        auto tagOf = [](const raid::RaidSimulation::Group& g) { return "G" + std::to_string(g.id); };
        if (!sim_->moves()) m.parts = contrib::titanParts();  // raid 2: no titan (its tables, its cards per group)
        std::vector<int> partOf(branches.size(), -1);
        for (size_t b = 0; b < branches.size(); ++b)
            for (size_t pi = 0; pi < m.parts.size(); ++pi)
                if (m.parts[pi].id == branches[b]->part) partOf[b] = static_cast<int>(pi);
        // « Raid entier »: every player, their group's tag after their name, every branch it played added up.
        m.raid.title = "Raid entier · " + std::to_string(groups.size()) + (groups.size() > 1 ? " groupes" : " groupe");
        m.raid.sub = sim_->moves() ? simFinalLine(true) + " · un groupe (sa carte) pour ses zones"
                                   : std::to_string(sim_->gigabossesDown()) + " / 7 Gigaboss tombés · un groupe (sa carte) ou une partie du titan pour ses zones";
        using P = raid::RaidSimulation::PartState;
        for (contrib::Part& part : m.parts) {
            int b = -1;
            for (size_t k = 0; k < branches.size(); ++k)
                if (static_cast<int>(partOf[k]) == static_cast<int>(&part - m.parts.data())) b = static_cast<int>(k);
            if (b < 0) {
                part.open = false;
                part.closed = "Cette partie n'est pas dans cette simulation.";
                continue;
            }
            const raid::Branch& br = *branches[static_cast<size_t>(b)];
            const bool heart = b == sim_->heartIndex();
            const P ps = sim_->partState(b);
            part.state = ps == P::Destroyed  ? asterion::State::Destroyed
                         : ps == P::Weakened ? asterion::State::Weakened
                         : ps == P::Attacked ? asterion::State::Attacked
                         : ps == P::Unknown  ? asterion::State::Unknown
                                             : asterion::State::Intact;
            part.fallen = heart ? sim_->heartFallen() : sim_->gigabossDown(b);
            part.relic = !heart && simRelic(b);
            // 2.86: its gigaboss's bar: the real health in the simulations of the groups in its lair; several groups
            // there apart: the lowest (the best progress). §40: the heart's is ONE bar for every group, each in its own
            // instance: its shared health (every instance's part summed) and its shared phase, never an instance's own.
            if (heart && sim_->heartOpen() && !part.fallen) {
                part.health = static_cast<float>(raid::kHeartUnits - sim_->heartTaken()) / static_cast<float>(raid::kHeartUnits);
                part.phase = std::clamp(sim_->heartPhase(), 1, 4);
                part.shared = true;
            } else if (!part.fallen)
                for (const auto& gp : groups) {
                    float h = 0.0f;
                    int ph = 0;
                    if (gp->branch != b || gp->wiped || !contrib::lairBoss(gp->session->run(), h, ph)) continue;
                    if (part.health < 0.0f || h < part.health) {
                        part.health = h;
                        part.phase = ph;
                    }
                }
            if (heart && !sim_->heartOpen()) {
                // Closed until the seven have fallen: what remains.
                std::string left;
                for (size_t k = 0; k < branches.size(); ++k)
                    if (static_cast<int>(k) != sim_->heartIndex() && !sim_->gigabossDown(static_cast<int>(k)))
                        left += (left.empty() ? "" : ", ") + branches[k]->gigaboss;
                part.open = false;
                part.closed = "Le Cœur est fermé tant que les sept Gigaboss ne sont pas tombés (" + std::to_string(sim_->gigabossesDown()) +
                              " / 7). Il reste : " + left + ".";
            }
            std::map<int, contrib::Table> zt;  // zone → its table (every group there, its tag)
            for (size_t i = 0; i < groups.size(); ++i) {
                const raid::RaidSimulation::Group& g = *groups[i];
                const bool viewed = static_cast<int>(i) == sim_->viewed();
                const bool here = g.branch == b;
                bool was = false;
                for (const auto& st : g.past) was = was || st.branch == b;
                if (!here && !was) continue;
                if (here && !g.wiped) part.groups.push_back(g.id);
                if (here && !g.wiped && g.waiting) part.waiting.push_back(g.id);  // §40
                if (here && shownSeated() && static_cast<int>(i) == simPlace().first) part.mine = true;  // 2.95: « Vous »
                const int sec = static_cast<int>(part.whole.sections.size());
                part.whole.sections.push_back(g.name + (here ? (g.wiped ? " · éliminé ici" : " · sur place") : " · parti ailleurs"));
                for (const auto& st : g.past)
                    if (st.branch == b) {
                        simRows(part.whole, false, st.rows, sec, tagOf(g));
                        for (const raid::ZoneFinish& f : st.finishes) simRows(zt[f.zone], false, f.rows, -1, tagOf(g));
                    }
                if (here) {
                    const raid::Contributions& cs = g.session->run().contributions();
                    simRows(part.whole, viewed, cs.raidTable(), sec, tagOf(g));
                    for (int z : cs.zonesWithTable()) simRows(zt[z], viewed, cs.zoneTable(z), -1, tagOf(g));
                }
            }
            // Its zones' tabs, in the branch's order (its lair: « Antre · <gigaboss> »), each with its objectives done.
            int number = 0;
            const uint32_t mask = sim_->mask(b);
            for (const raid::ZoneInfo& z : br.zones) {
                contrib::ZoneTab tab;
                tab.name = z.boss && !br.gigaboss.empty() ? "Antre · " + br.gigaboss : std::to_string(++number) + ". " + z.name;
                int total = 0, done = 0;
                for (const raid::ObjectiveInfo& o : br.objectives)
                    if (o.zone == z.id && !o.optional) {
                        ++total;
                        done += raid::Branch::done(mask, o.index) ? 1 : 0;
                    }
                const bool finished = raid::zoneFinished(br, z.id, mask);
                tab.progress = finished ? 1.0f : total > 0 ? static_cast<float>(done) / static_cast<float>(total) : 0.0f;
                auto it = zt.find(z.id);
                tab.reached = finished || it != zt.end();
                if (it != zt.end()) {
                    it->second.title = part.name + " · " + tab.name;
                    it->second.sub = std::string(finished ? "zone terminée" : "zone en cours") + " · chaque groupe passé par elle";
                    tab.table = static_cast<int>(part.zones.size());
                    part.zones.push_back(std::move(it->second));
                }
                part.tabs.push_back(tab);
            }
            // Each player's damage zone by zone (their row opened).
            for (contrib::Row& r : part.whole.rows)
                for (const contrib::ZoneTab& tab : part.tabs)
                    if (tab.table >= 0)
                        for (const contrib::Row& zr : part.zones[static_cast<size_t>(tab.table)].rows)
                            if (zr.tag == r.tag && zr.name == r.name) r.zoneDamage.push_back({tab.name, zr.damageTenths});
            part.whole.title = part.name + (part.gigaboss.empty() ? std::string() : " · " + part.gigaboss);
            part.whole.sub = heart ? "les groupes venus au Cœur, la part de chacun dans ses dégâts" : "les groupes passés par cette branche, ses zones additionnées";
        }
        // « Raid entier »'s rows and each group's card.
        for (size_t i = 0; i < groups.size(); ++i) {
            const raid::RaidSimulation::Group& g = *groups[i];
            const bool viewed = static_cast<int>(i) == sim_->viewed();
            for (const auto& st : g.past) simRows(m.raid, false, st.rows, -1, tagOf(g));
            simRows(m.raid, viewed, g.session->run().contributions().raidTable(), -1, tagOf(g));
            const raid::Branch& br = *branches[static_cast<size_t>(g.branch)];
            const bool heart = g.branch == sim_->heartIndex();
            contrib::GroupCard c;
            c.part = partOf[static_cast<size_t>(g.branch)];
            const contrib::Part* part = c.part >= 0 ? &m.parts[static_cast<size_t>(c.part)] : nullptr;
            c.name = g.name + " · " + (part ? part->name : br.name);
            c.enemy = part ? part->enemy : std::string();
            c.fallen = heart ? sim_->heartFallen() : sim_->gigabossDown(g.branch);
            c.wiped = g.wiped;
            const raid::RaidRun& run = g.session->run();
            const raid::ZoneInfo* here = br.zone(run.zone());
            c.state = g.wiped ? "éliminé · ses joueurs regardent"
                      : g.waiting && sim_->moves() ? std::string("gardien à terre · part aider un autre monde")  // raid 2
                      : c.fallen && sim_->moves() && !heart ? std::string("gardien à terre")
                      : g.waiting ? br.gigaboss + " tombé · spectateurs"  // §42: its players watch the others
                      : c.fallen ? (heart ? std::string("le Cœur est tombé") : br.gigaboss + " tombé")
                                 : "en combat · " + (run.zone() == 0 ? std::string("Vestiaire") : here ? here->name : std::string("?"));
            for (const raid::ZoneInfo& z : br.zones) c.dots.push_back(raid::zoneFinished(br, z.id, sim_->mask(g.branch)) ? 2 : z.id == run.zone() ? 1 : 0);
            int64_t most = -1;
            for (const contrib::Row& r : m.raid.rows)
                if (r.tag == tagOf(g)) {
                    c.deaths += r.deaths;
                    c.revives += r.revives;
                    c.objectives += r.objectives;
                    if (r.damageTenths > most) {
                        most = r.damageTenths;
                        c.best = r.me ? "Vous" : r.name;
                    }
                }
            m.groups.push_back(std::move(c));
        }
        for (contrib::Row& r : m.raid.rows)
            for (const contrib::Part& part : m.parts)
                for (const contrib::ZoneTab& tab : part.tabs)
                    if (tab.table >= 0)
                        for (const contrib::Row& zr : part.zones[static_cast<size_t>(tab.table)].rows)
                            if (zr.tag == r.tag && zr.name == r.name) r.zoneDamage.push_back({part.name + " · " + tab.name, zr.damageTenths});
        return m;
    }

    void drawSimFeed(const Rect& body) {
        UIContext& ui = g_.ui;
        const auto& feed = sim_->feed();
        const float lineH = ui.s(19), timeW = ui.s(64);
        std::vector<std::vector<std::string>> lines;
        float total = 0.0f;
        for (size_t k = feed.size(); k-- > 0;) {
            lines.push_back(wrap(ui, feed[k].text, FontFace::Body, 14, body.w - timeW - ui.s(20), 3));
            total += static_cast<float>(lines.back().size()) * lineH + ui.s(6);
        }
        if (feed.empty()) {
            fit(ui, "Rien encore : le raid commence.", {body.x, body.y + ui.s(12)}, 14, body.w, kDim);
            return;
        }
        ui.beginScroll("feed", body, total);
        float y = body.y - ui.scrollOffset();
        size_t li = 0;
        for (size_t k = feed.size(); k-- > 0; ++li) {
            const auto& e = feed[k];
            const float h = static_cast<float>(lines[li].size()) * lineH;
            if (y + h >= body.y && y <= body.bottom()) {
                using K = raid::RaidSimulation::WorldEvent::Kind;
                const Color c = e.kind == K::Danger ? kDanger : e.kind == K::World ? kGold : e.kind == K::Branch ? kGreen : kSky;
                // Titan 13: the raid's countdown at that moment (« reste 47:30 »), as the HUD showed it.
                fit(ui, raidClock().at(static_cast<float>(e.tick) / static_cast<float>(kSimHz)), {body.x, y + lineH * 0.5f}, 13, timeW - ui.s(6), kDim);
                drawLines(ui, lines[li], {body.x + timeW, y}, 14, lineH, c);
            }
            y += h + ui.s(6);
        }
        ui.endScroll();
    }

    void drawSimTitan(const Rect& body) {
        UIContext& ui = g_.ui;
        // The titan (each part in the state of the raid), and at its right each branch's line.
        const float figW = std::min(body.w * 0.42f, body.h * 0.9f);
        std::map<std::string, asterion::State> states;
        using P = raid::RaidSimulation::PartState;
        auto word = [](P p) {
            switch (p) {
                case P::Unknown: return "pas encore découverte";
                case P::Attacked: return "combat en cours";
                case P::Weakened: return "affaiblie";
                case P::Destroyed: return "détruite";
                default: return "découverte";
            }
        };
        for (size_t b = 0; b < sim_->branches().size(); ++b) {
            const P p = sim_->partState(static_cast<int>(b));
            states[sim_->branches()[b]->part] = p == P::Destroyed ? asterion::State::Destroyed : p == P::Weakened ? asterion::State::Weakened
                                              : p == P::Attacked  ? asterion::State::Attacked  : p == P::Unknown ? asterion::State::Unknown
                                                                                                                 : asterion::State::Intact;
        }
        titanFigure_.draw(g_, "raidgame/simpanel/titan", {body.x, body.y, figW, body.h}, states);
        const float x = body.x + figW + ui.s(20), w = body.right() - x;
        const float lineH = ui.s(44);
        float y = body.y + ui.s(4);
        for (size_t b = 0; b < sim_->branches().size() && y + lineH <= body.bottom(); ++b) {
            const raid::Branch& br = *sim_->branches()[b];
            const P p = sim_->partState(static_cast<int>(b));
            int groups = 0;
            for (const auto& g : sim_->groups()) groups += g->branch == static_cast<int>(b) && !g->wiped;
            int finished = 0;
            for (const raid::ZoneInfo& z : br.zones) finished += raid::zoneFinished(br, z.id, sim_->mask(static_cast<int>(b)));
            const Color c = p == P::Destroyed ? kGreen : p == P::Attacked ? kOrange : p == P::Unknown ? kDim : kText;
            fit(ui, br.name + " · " + br.gigaboss + " · " + word(p), {x, y + ui.s(12)}, 15, w, c, FontFace::Bold);
            std::string sub = std::to_string(finished) + " / " + std::to_string(br.zones.size()) + " zones terminées · " + std::to_string(groups) +
                              (groups > 1 ? " groupes" : " groupe") + " sur place";
            if (static_cast<int>(b) == sim_->heartIndex()) sub = sim_->heartOpen() ? std::to_string(sim_->heartTaken() / 100) + " % de sa vie partagée ôtés · phase " +
                                                                                        std::to_string(std::min(4, sim_->heartPhase())) + " · " + std::to_string(groups) + " groupes"
                                                                                  : "fermé tant que les sept Gigaboss ne sont pas tombés (" +
                                                                                        std::to_string(sim_->gigabossesDown()) + " / 7)";
            const auto retake = sim_->retake(static_cast<int>(b));
            if (!retake.empty()) sub += " · " + std::to_string(retake.size()) + " zone(s) à reprendre";
            fit(ui, sub, {x, y + ui.s(32)}, 13, w, kDim);
            y += lineH;
        }
        titanFigure_.drawTooltip(g_);
    }

    /// Raid 2 (« Les mondes »): each world of the simulation (its repair, its guardian and its shared health, its groups), then
    /// the final route; measured lines in a scrolled list (never over the panel's edge).
    void drawSimWorlds(const Rect& body) {
        UIContext& ui = g_.ui;
        const float lineH = ui.s(48);
        const int n = static_cast<int>(sim_->branches().size());
        ui.beginScroll("worlds", body, static_cast<float>(n) * lineH + ui.s(8));
        float y = body.y + ui.s(4) - ui.scrollOffset();
        const float x = body.x, w = body.w - ui.s(16);
        for (int b = 0; b < n; ++b, y += lineH) {
            if (y + lineH < body.y || y > body.bottom()) continue;
            const raid::Branch& br = *sim_->branches()[static_cast<size_t>(b)];
            const uint32_t m = sim_->mask(b);
            int groups = 0;
            for (const auto& g : sim_->groups()) groups += g->branch == b && !g->wiped;
            const std::string here = std::to_string(groups) + (groups > 1 ? " groupes" : " groupe") + " sur place";
            std::string title, sub;
            Color c = kText;
            if (b == sim_->heartIndex()) {
                title = br.name + " · " + br.gigaboss + " · " + (sim_->heartFallen() ? "vaincu" : sim_->heartOpen() ? "ouverte" : "scellée");
                sub = sim_->heartOpen() ? std::to_string(sim_->heartTaken() / 100) + " % de sa vie partagée ôtés · " + here
                                        : "scellée tant que les " + std::to_string(sim_->partCount()) + " gardiens ne sont pas tombés (" +
                                              std::to_string(sim_->gigabossesDown()) + " / " + std::to_string(sim_->partCount()) + ")";
                c = sim_->heartFallen() ? kGreen : sim_->heartOpen() ? kOrange : kDim;
            } else {
                const raid::BossState bs = raid::bossStateOf(br, m);
                // Worded for every guardian (« La Sentinelle » as « Le Jardinier »).
                title = br.name + " · " + br.gigaboss + " · " + (bs == raid::BossState::Fallen ? "à terre" : bs == raid::BossState::Awake ? "en éveil" : "en sommeil");
                sub = "réparé à " + std::to_string(br.repair(m)) + " %";
                if (const int taken = sim_->sharedTaken(b); taken >= 0 && bs != raid::BossState::Fallen)
                    sub += " · " + std::to_string(taken / 100) + " % de sa vie partagée ôtés";
                sub += " · " + here;
                c = bs == raid::BossState::Fallen ? kGreen : groups > 0 ? kOrange : kText;
            }
            fit(ui, title, {x, y + ui.s(14)}, 15, w, c, FontFace::Bold);
            fit(ui, sub, {x, y + ui.s(34)}, 13, w, kDim);
        }
        ui.endScroll();
    }

    /// 2.77: in an armory, the name of each power over its tablet (its icon and cost when there is room;
    /// raidhud::armoryLabels), never over the HUD (display only). 2.142.2: the lair's armory too (the Horloger's vestiaires,
    /// Asterion's before each arena): they had none.
    void drawArmoryLabels(GameWorld& w, const WorldView& view) {
        if (!run_ || !raid::Branch::isArmory(run_->zone())) return;
        auto labels = raidhud::armoryLabels(g_.ui, w, view);
        labels.erase(std::remove_if(labels.begin(), labels.end(),
                                    [&](const raidhud::ArmoryLabel& l) {
                                        for (const Rect& o : hudRects_)
                                            if (o.intersects(l.box)) return true;
                                        return false;
                                    }),
                     labels.end());
        raidhud::drawArmoryLabels(g_.ui, labels);
    }

    /// Titan 22 / Horloger 5 (docs/RAIDS.md « Les portes se passent avec Interagir »): standing in an open passage that changes
    /// zone, the key of « Interagir » and where it leads, over it (raidhud::drawPassagePrompt; display only: the press goes
    /// through this player's frame, RaidRun::checkPassages).
    void drawPassagePrompt(GameWorld& w, const WorldView& view) {
        if (!run_ || spectating() || paused_ || ended_ || local_ < 0 || local_ >= w.teamSize()) return;
        if (w.member(local_).presence != GameWorld::Presence::Playing) return;
        const Player& me = w.playerAt(local_);
        if (!me.alive() || me.respawning()) return;
        for (const raid::Passage& p : run_->rules().passages) {
            if (!p.rect.intersects(me.box) || !run_->passageOpen(p) || (!p.plate.empty() && !run_->plateDone(p.plate))) continue;
            const raid::ZoneInfo* to = branch_->zone(p.arrival());
            const std::string text = i18n::keep(i18n::tr("Passer vers") + " " + i18n::tr(to ? std::string(to->name) : std::string("?")));
            const Rect box = raidhud::drawPassagePrompt(g_.ui, view.toScreen(p.rect), text, hudRects_);
            if (!box.empty()) hudRects_.push_back(box);
            return;
        }
    }

    // ------------------------------------------------------------------ 2.75: the spectator mode

    /// Titan 23 / Horloger 6: a relief instance's run replays the wiped group's game first: wiped until the relief's step (the
    /// server's `prelude`), never this group's own wipe.
    bool reliefPending() const { return run_ && entry_.prelude > 0 && run_->wiped() && run_->reliefs() == 0; }
    /// This group was wiped (its players spectate for the rest of the raid).
    bool groupOut() const { return run_ && run_->wiped() && !reliefPending(); }
    /// Whether this computer only watches: its group was wiped, or (§42) finished its branch, or it watches another group.
    bool spectating() const { return run_ && !catching_ && (groupOut() || finished_ || (link_ && link_->watcher())); }

    /// §42: how long after the validated fall of the group's Gigaboss its players spectate (they see the fall first).
    static constexpr float kSpectateAfter = 5.0f;

    /// §42: this player's group finished its branch: the server validated its Gigaboss (the relay's state, never this
    /// game's word) while the Cœur is closed. Its players spectate kSpectateAfter later.
    void checkFinished() {
        if (finished_ || finishedAt_ >= 0.0f || test_ || !run_ || !branch_ || run_->heartBranch() || run_->wiped() || (link_ && link_->watcher())) return;
        if (entry_.prelude > 0 && run_->tick() <= entry_.prelude) return;  // titan 23: the wiped group's steps replayed
        if (!ownInstance_.empty() && ownInstance_ != entry_.instanceId) return;  // watching another group
        int giga = -1;
        for (const raid::ObjectiveInfo& o : branch_->objectives)
            if (o.role == "gigaboss") giga = o.index;
        if (giga < 0 || !raid::Branch::done(run_->validated(), giga)) return;
        finishedAt_ = clock_;
    }

    /// §42: the group's players spectate the clan's groups still playing (the server's list), until the seventh falls (their
    /// Cœur), a call for help (the server sends their group to replace a wiped one) or the raid's end.
    void enterFinished() {
        finished_ = true;
        if (ownInstance_.empty()) ownInstance_ = entry_.instanceId;
        // Horloger 7: a world finished, its group goes first to a world no group has started yet; the server says which, or
        // that every world is taken (spectators): told with its answer (serverGroup), fetched at once.
        if (!(branch_ && branch_->horloger()))
            notify("BRANCHE TERMINÉE — vous devenez spectateurs",
                   "Votre groupe regarde les autres groupes jusqu'à la chute des sept Gigaboss, un appel à l'aide ou la fin du raid.", kGreen,
                   raidmenu::Section::Group, "sounds/checkpoint.wav");
        spec_.fetchedAt = -100.0f;  // the groups to watch at once
        autoWatch_ = true;
    }

    /// Enters the spectator mode (once), then moves its free camera and switches the player (or §42 the group) watched.
    void updateSpectator(GameWorld& w, float dt) {
        if (!spectating()) return;
        if (!spec_.on) {
            spec_.start(w.camera().center());
            spec_.free = watchSeat_ < 0;
            if (ownInstance_.empty()) ownInstance_ = entry_.instanceId;
            if (!finished_)
                note("GROUPE ÉLIMINÉ — mode spectateur : caméra libre, ou joueur et groupe suivant / précédent des groupes encore en jeu", kDanger);
        }
        // §42: a finished group looks every 5 s (a call for help answered with it, the Cœur open, the raid's end).
        if (!test_ && clock_ - spec_.fetchedAt > (finished_ ? 5.0f : 10.0f)) fetchTargets();
        // §42: a finished group follows the first player of the other groups as soon as they are known.
        if (autoWatch_ && spec_.free && !spec_.targets.empty() && !leaving_) {
            autoWatch_ = false;
            watchStep(+1);
            return;
        }
        InputManager& in = g_.app.input();
        if (paused_ || ended_ || bigMap_ || overlay_.menu.isOpen() || chat_.open || g_.app.topScene() != this) return;  // 2.75.5: its keys are the menu's
        if (in.menuPressed(Action::MenuTabNext)) watchStep(+1);
        if (in.menuPressed(Action::MenuTabPrev)) watchStep(-1);
        if (!spec_.free && in.menuPressed(Action::MenuUp)) watchGroup(-1);    // §42: the previous group (the arrows move a free camera)
        if (!spec_.free && in.menuPressed(Action::MenuDown)) watchGroup(+1);  // §42: the next group
        if (in.menuPressed(Action::MenuConfirm) && !spec_.free) freeCamera();  // 2.77.2: Entrée, A (the banner says it)
        if (spec_.free) spec_.move(in, dt, w.level().bounds);
    }

    /// 2.77.2: the free camera again, from where the view is (eased).
    void freeCamera() {
        blend_.start(view_);
        spec_.index = -1;
        spec_.free = true;
        if (run_) spec_.center = run_->world().camera().center();
    }

    /// The players still playing (the server's list, refreshed every 10 s; §42: every group of the clan still playing,
    /// every 5 s for a finished group), and what the server says of this player's group (the calls for help, the Cœur,
    /// the raid's end): never this game's word.
    void fetchTargets() {
        spec_.fetchedAt = clock_;
        if (ownInstance_.empty()) return;
        g_.online.send("GET", "/api/v1/raids/instances/" + ownInstance_ + "/watch", Json(), OnlineService::guard(life_, [this](const ApiResult& r) {
                           if (!r.ok) return;
                           std::vector<raidspec::Target> list;
                           for (const auto& t : jfield(r.data, "targets", Json::array())) {
                               raidspec::Target x;
                               x.instance = jstr(t, "instance_id");
                               x.name = jstr(t, "name");
                               x.clan = jstr(t, "clan_tag");
                               x.part = jstr(t, "part");
                               x.branchName = jstr(t, "branch_name");
                               x.seat = std::clamp(jget<int>(t, "seat", 0), 0, raid::kMaxInstancePlayers - 1);
                               x.group = jget<int>(t, "group", 1);
                               x.zone = jget<int>(t, "zone", 0);
                               x.startZone = jget<int>(t, "start_zone", 0);
                               if (!x.instance.empty()) list.push_back(std::move(x));
                           }
                           if (list.size() > 200) list.resize(200);
                           // The player watched keeps its place in the new list (another group may have left or come).
                           const raidspec::Target was = spec_.index >= 0 && spec_.index < static_cast<int>(spec_.targets.size())
                                                            ? spec_.targets[static_cast<size_t>(spec_.index)]
                                                            : raidspec::Target{};
                           spec_.targets = std::move(list);
                           if (spec_.index >= 0) {
                               spec_.index = -1;
                               for (size_t k = 0; k < spec_.targets.size(); ++k)
                                   if (spec_.targets[k].instance == was.instance && spec_.targets[k].seat == was.seat) spec_.index = static_cast<int>(k);
                               if (spec_.index < 0) spec_.free = true;
                           }
                           serverGroup(r.data);
                       }));
    }

    /// §42: what the server says of this player's group while it spectates: the server answered a call for help with it
    /// (its group plays again, in a relief instance), the Cœur opened (its own instance there), the raid's end; the
    /// calls for help still open (told in the banner).
    void serverGroup(const Json& d) {
        callsLine_.clear();
        if (const Json calls = jfield(d, "calls", Json::array()); calls.is_array() && !calls.empty()) {
            const Json& c = calls.front();
            callsLine_ = "Appel à l'aide : Groupe " + std::to_string(jget<int>(c, "group", 0)) + " éliminé dans " + jstr(c, "zone_name") + " (" +
                         jstr(c, "branch_name") + ") · le premier groupe qui finit son boss reprend sa place telle quelle";
        }
        const Json o = jfield(d, "outcome", Json());
        const std::string outcome = o.is_object() ? jstr(o, "id") : std::string();
        if (outcome == "defaite_groupes" || outcome == "defaite_temps" || outcome == "victoire") {
            raidOver(outcome);  // §43
            return;
        }
        if (!finished_ || leaving_) return;
        const Json g = jfield(d, "group", Json());
        const std::string cur = g.is_object() ? jstr(g, "instance_id") : std::string();
        if (g.is_object() && jstr(g, "state") == "en_jeu" && !cur.empty() && cur != ownInstance_) {
            const int relieves = jget<int>(g, "relieves_group", 0);
            if (relieves <= 0 && jget<bool>(g, "free_world", false))  // Horloger 7: a world no group had started
                notify("UN MONDE LIBRE — votre groupe repart",
                       "Aucun groupe n'avait encore commencé " + jstr(g, "branch_name") + " : votre groupe y va, depuis son début.", kGold,
                       raidmenu::Section::Group, "sounds/portal.wav");
            else
                notify("APPEL À L'AIDE — votre groupe repart",
                       relieves > 0 ? "Il remplace le Groupe " + std::to_string(relieves) + ", éliminé : " + jstr(g, "branch_name") +
                                          ". Tout y reste comme il l'a laissé ; vous arrivez à son dernier point de passage."
                                    : "Il reprend le jeu : " + jstr(g, "branch_name") + ".",
                       kGold, raidmenu::Section::Group, "sounds/portal.wav");
            rejoin(jstr(g, "part"));
        } else if (g.is_object() && jstr(g, "state") == "spectateur" && !finishedTold_ && branch_ && branch_->horloger() &&
                   !jget<bool>(d, "final_open", false)) {
            finishedTold_ = true;  // Horloger 7: every world taken (started, being played or finished); the final route open: below
            notify("MONDE TERMINÉ — vous devenez spectateurs",
                   "Tous les mondes sont pris : votre groupe regarde les autres jusqu'à la chute des six gardiens, un appel à l'aide ou la fin du raid.",
                   kGreen, raidmenu::Section::Group, "sounds/checkpoint.wav");
        } else if (jget<bool>(d, "heart_open", false)) {
            notify("LE CŒUR D'ASTERION EST OUVERT", "Les sept Gigaboss sont tombés : votre groupe y va, dans sa propre instance.", kGold,
                   raidmenu::Section::Titan, "sounds/portal.wav");
            rejoin();
        } else if (jget<bool>(d, "final_open", false)) {  // Horloger 6: the six guardians fallen, its finished groups climb it
            notify("LA ROUTE FINALE EST OUVERTE", "Les six gardiens sont tombés : votre groupe y monte, dans sa propre instance.", kGold,
                   raidmenu::Section::Titan, "sounds/portal.wav");
            rejoin(raid::kInnommePart);
        }
    }

    /// §42: this player's group plays again (a call for help answered with it, the Cœur): its instance as the server places
    /// it (a join), in a new screen. Still a spectator there (the state moved on meanwhile): it stays here.
    /// Horloger 6: its join goes through the Dôme's route (`part`: the world the server sent the group to, or the final route).
    void rejoin(const std::string& part = {}) {
        if (leaving_ || entry_.eventId.empty()) return;
        leaving_ = true;
        const bool horloger = branch_ && (branch_->horloger() || branch_->part == raid::kInnommePart);
        const std::string path = horloger ? "/api/v1/raids/events/" + entry_.eventId + "/horloger/worlds/" + (part.empty() ? ownBranch_ : part) + "/join"
                                          : "/api/v1/raids/events/" + entry_.eventId + "/join";
        g_.online.send("POST", path, Json::object(), OnlineService::guard(life_, [this](const ApiResult& r) {
                           if (!r.ok) {
                               leaving_ = false;
                               note("SERVEUR · " + r.message, kDanger);
                               return;
                           }
                           RaidEntry e = entry_;
                           e.branch = ownBranch_;
                           readRaidEntry(e, r.data);
                           if (e.spectator) {
                               leaving_ = false;
                               return;
                           }
                           stopCatchUp();
                           if (link_) link_->close();
                           g_.app.switchScene(makeRaidGame(g_, e), 0.3f);
                       }));
    }

    /// The next (+1) or previous (−1) view: the free camera, or a player still playing (another group: its game watched
    /// through a spectator's socket, its history replayed first; §42: in any branch).
    void watchStep(int dir) {
        blend_.start(view_);  // 2.77.2: eased (another group's world, new, cuts: zoneReady)
        const int k = spec_.step(dir);
        if (k < 0) return;  // the free camera over the world shown
        watchTarget(k);
    }

    /// §42: the first player of the next (+1) or previous (−1) group still playing.
    void watchGroup(int dir) {
        blend_.start(view_);
        const int k = spec_.groupStep(dir);
        if (k >= 0) watchTarget(k);
    }

    void watchTarget(int k) {
        const raidspec::Target t = spec_.targets[static_cast<size_t>(k)];
        if (t.instance == entry_.instanceId && run_) {
            watchSeat_ = t.seat;
            run_->setCameraFollow(t.seat);
            renderer_.setOpaquePlayers(1u << t.seat);
            return;
        }
        stopCatchUp();
        if (link_) link_->close();
        link_.reset();
        run_ = nullptr;
        ownRun_.reset();
        entry_.instanceId = t.instance;
        entry_.startZone = t.startZone;
        // §42: another branch's group: its own branch (its zones, its level) to replay its game.
        if (const raid::Branch* b = t.part.empty() ? nullptr : raid::Branch::builtin(t.part)) {
            branch_ = b;
            entry_.branch = t.part;
        }
        watchSeat_ = t.seat;
        tick_ = 0;
        sentUpTo_ = UINT32_MAX;
        serial_ = -1;
        connect();
    }

    /// The spectator's line of the banner: the free camera, or the player watched (§42: their group and branch).
    std::string spectatorLine() const {
        if (spec_.free || spec_.index < 0 || spec_.index >= static_cast<int>(spec_.targets.size())) {
            if (spec_.targets.empty()) return "Caméra libre (flèches, stick, molette) · aucun autre groupe en jeu pour l'instant";
            int groups = 0, last = -1;
            for (const raidspec::Target& t : spec_.targets)
                if (t.group != last) {
                    ++groups;
                    last = t.group;
                }
            return "Caméra libre (flèches, stick, molette) · " + std::to_string(spec_.targets.size()) + " joueurs à suivre dans " + std::to_string(groups) +
                   (groups > 1 ? " groupes" : " groupe");
        }
        const raidspec::Target& t = spec_.targets[static_cast<size_t>(spec_.index)];
        return "Vous regardez " + t.name + " · Groupe " + std::to_string(t.group) + (t.branchName.empty() ? std::string() : " · " + t.branchName) + " · zone " +
               std::to_string(t.zone);
    }

    /// §42: more than one group among the players to follow (the banner's group buttons).
    bool severalGroups() const {
        for (const raidspec::Target& t : spec_.targets)
            if (t.group != spec_.targets.front().group) return true;
        return false;
    }

    // ------------------------------------------------------------------ 2.77.2: this player down

    /// This player down, waiting for a revival: the camera on their soul first; the previous / next player
    /// in play (Q / E, LB / RB), back to the soul (Entrée, A), or the banner's buttons. Display only: the
    /// camera is not part of the simulation, and nothing a player down sends plays.
    void updateDowned(GameWorld& w) {
        const bool down = downed::stateOf(ownWorld(w), local_, spec_.on && !sim_) == downed::State::Down;
        if (down != wasDown_) {
            wasDown_ = down;
            // Revived while watching another player: their own view again (the group wiped: the spectator's; the
            // full raid's simulation, the seat left: the group's watched seat, bindView).
            if (downWatch_ >= 0 && local_ >= 0 && !spec_.on) watchSeatDown(-1);
            downWatch_ = -1;
        }
        if (!down) return;
        // The player watched left the game (down too, away): back to the soul.
        if (downWatch_ >= 0 && (downWatch_ >= w.teamSize() || w.member(downWatch_).presence != GameWorld::Presence::Playing)) watchSeatDown(-1);
        if (paused_ || ended_ || bigMap_ || overlay_.menu.isOpen() || chat_.open || simPanel_ >= 0 || wheel_.open || g_.app.topScene() != this)
            return;  // their keys (2.79: not the order wheel's; 2.95: nor the chat's)
        InputManager& in = g_.app.input();
        if (in.menuPressed(Action::MenuTabNext)) watchDown(+1);
        if (in.menuPressed(Action::MenuTabPrev)) watchDown(-1);
        if (in.menuPressed(Action::MenuConfirm)) watchDown(0);
    }

    /// The next (+1) or previous (−1) player in play, in the seats' order, the soul between the last and
    /// the first (it wraps); 0: back to the soul.
    void watchDown(int dir) {
        GameWorld& w = run_->world();
        int next = -1;
        const int n = w.teamSize();
        if (dir != 0 && n > 0)
            for (int k = 1; k <= n; ++k) {
                const int s = (((downWatch_ >= 0 ? downWatch_ : local_) + dir * k) % n + n) % n;
                if (s == local_) break;  // round the group: the soul
                if (w.member(s).presence == GameWorld::Presence::Playing) {
                    next = s;
                    break;
                }
            }
        watchSeatDown(next);
    }

    /// This player back in play by any rule — revived (whatever they watched while down: another player, their soul,
    /// another zone), back from an absence, a place given back (a call for help, a relief): their own view at once, every
    /// frame it is not (« resté bloqué en spectateur alors que j'ai ressuscité »): the camera on them, their body opaque,
    /// nobody watched, no spectator's camera, the banner gone (it reads their own zone's world). Display only.
    /// The world of this player's own zone (down there, revived there), whatever zone the view shows (a player watched in
    /// another one): their state is read there — read in the zone shown, a seat away from it looked « revived ».
    GameWorld& ownWorld(GameWorld& shown) {
        if (!run_ || local_ < 0) return shown;
        GameWorld* own = run_->worldOf(run_->zoneOf(local_));
        return own && local_ < own->teamSize() ? *own : shown;
    }

    void ownViewBack() {
        if (!run_ || local_ < 0 || spectating()) return;  // a group wiped or finished watches the others (§42): its choice
        const GameWorld* own = run_->worldOf(run_->zoneOf(local_));
        if (!downed::viewBack(own, local_, std::max(downWatch_, watchSeat_), run_->cameraFollow(), spec_.on)) return;
        blend_.start(view_);
        downWatch_ = -1;
        watchSeat_ = -1;
        wasDown_ = false;
        if (spec_.on && !spectating()) spec_ = raidspec::Spectator{};  // a spectator's camera left from before: theirs again
        run_->setCameraFollow(local_);
        renderer_.setOpaquePlayers(local_ < 32 ? 1u << local_ : 0u);
    }

    void watchSeatDown(int seat) {
        if (seat == downWatch_) return;
        blend_.start(view_);
        downWatch_ = seat;
        const int follow = seat >= 0 ? seat : local_;
        run_->setCameraFollow(follow);
        renderer_.setOpaquePlayers(follow >= 0 && follow < 32 ? 1u << follow : 0u);
    }

    /// What this player down is told, from the simulation's state.
    downed::Banner downBanner(GameWorld& w) {
        const GameWorld::TeamMember& m = w.member(local_);
        downed::DownInfo d;
        d.revive = m.revive;
        if (m.revive > 0.0f && m.reviver >= 0 && m.reviver < w.teamSize()) d.reviver = seatName(m.reviver);
        d.others = false;
        for (int i = 0; i < w.teamSize(); ++i) d.others = d.others || (i != local_ && w.member(i).presence == GameWorld::Presence::Playing);
        d.canRevive = w.canRevive() && d.others;  // a raid: as many as wanted, while an ally is in play
        // 2.78: allies in play in the branch's other zones (only an ally of this zone revives: one who comes back).
        for (int z : run_->zonesLoaded())
            if (const GameWorld* o = run_->worldOf(z); o && o != &w)
                for (int i = 0; i < o->teamSize(); ++i)
                    if (run_->zoneOf(i) == z && o->member(i).presence == GameWorld::Presence::Playing) ++d.elsewhere;
        d.revivesLeft = w.revivesUnlimited() ? -1 : w.revivesLeft();
        d.revivesMax = GameWorld::kTeamRevives;
        d.soulInView = view_.toScreen(Rect{m.soul.x - 8.0f, m.soul.y - 28.0f, 16.0f, 28.0f}).intersects({0.0f, 0.0f, g_.ui.screenW(), g_.ui.screenH()});
        if (downWatch_ >= 0) d.watching = seatName(downWatch_);
        return downed::downBanner(d);
    }

    /// The banner of this player down, or of the group wiped: its text from the simulation's state, its
    /// place under the HUD at the top of the screen (the notifications go under it). Not over the pause,
    /// the menu, the large map, the arena's title nor a big message of the level (it waits).
    void placeBanner(GameWorld& w) {
        bannerLayout_ = {};
        banner_ = {};
        bool bigMessage = false;
        for (const WorldMessage& m : w.messages()) bigMessage = bigMessage || (m.style != WorldMessage::Style::Hint && m.age < m.duration && w.shownHere(m));
        if (paused_ || ended_ || bigMap_ || overlay_.menu.isOpen() || reconnect_.active() || bigMessage || arenaCam_.intro() || simPanel_ >= 0) return;
        const downed::State st = downed::stateOf(ownWorld(w), local_, spec_.on && !sim_);
        if (st == downed::State::None) return;
        banner_ = st != downed::State::Wiped ? downBanner(ownWorld(w))
                  : finished_                ? downed::finishedBanner(spectatorLine(), callsLine_, spec_.free, !spec_.targets.empty(), severalGroups())
                                             : downed::wipedBanner(spectatorLine(), spec_.free, !spec_.targets.empty(), severalGroups());
        bannerLayout_ = downed::placed(g_.ui, banner_, hudTaken());
        hudRects_.push_back(bannerLayout_.panel);  // the arrows and the armory's names keep off it
    }

    /// 2.132: what the FPS keeps off: the raid's panels where they are placed (Paramètres › HUD › « Raids ») and as
    /// drawn at the last frame, the game's own HUD blocks.
    std::vector<Rect> fpsTaken() {
        UIContext& ui = g_.ui;
        std::vector<Rect> t;
        for (const Rect& r : hudRects_)
            if (!(r == fps_.rect())) t.push_back(r);
        const RaidHudLayout& l = g_.settings.gameplay.raidHud;
        using E = RaidHudElement;
        for (E e : {E::Vitals, E::Powers, E::Minimap, E::Group, E::Objectives, E::Alerts, E::Contributions, E::Status, E::Timer, E::Remaining,
                    E::Notices, E::Chat})
            if (l[e].visible || !RaidHudLayout::canHide(e)) {
                const Rect a = raidhud::area(ui, l, e, hudAreas_);
                if (a.w > 0.0f && a.h > 0.0f) t.push_back(a);
            }
        for (const Rect& a : {hudAreas_.vitals, hudAreas_.powers, hudAreas_.boss})
            if (a.w > 0.0f) t.push_back(a);
        for (int k = 0; k < Hud::kFadeBlocks; ++k) t.push_back(hud_.drawn(k));
        return t;
    }

    /// The raid's panels drawn at the last frame (hudRects_) without the notifications' area while it shows none: what
    /// is written over the world (the names over the players, the labels of the gigaboss's marks) keeps out of them.
    std::vector<Rect> shownPanels() const {
        std::vector<Rect> out;
        for (const Rect& o : hudRects_)
            if (noticesShown_ || !(o == noticesArea_)) out.push_back(o);
        return out;
    }

    /// The HUD drawn so far, the heart's bar and briefing (drawn after the notifications) and the danger
    /// band's place: what the banner and the notifications under it keep off.
    std::vector<Rect> hudTaken() {
        std::vector<Rect> taken = hudRects_;
        const RaidHudLayout& l = g_.settings.gameplay.raidHud;
        if (run_->heartRoutine())
            for (const RaidHudElement e : {RaidHudElement::Heart, RaidHudElement::HeartEffects})
                if (l[e].visible || !RaidHudLayout::canHide(e)) taken.push_back(raidhud::area(g_.ui, l, e, hudAreas_));
        taken.push_back(raidhud::area(g_.ui, l, RaidHudElement::Danger, hudAreas_));
        return taken;
    }

    /// 2.80 (rules of cooperation 4): a passage of this zone waiting for its players before it closes — who
    /// it waits for and how far (« Porte : en attente de MVP (12 m) »): under the HUD and the banner, the
    /// notifications under it. Not over the pause, the menu, the large map, the arena's title nor a big message.
    void placePassageWait(GameWorld& w) {
        passageLayout_ = {};
        bool bigMessage = false;
        for (const WorldMessage& m : w.messages()) bigMessage = bigMessage || (m.style != WorldMessage::Style::Hint && m.age < m.duration && w.shownHere(m));
        if (paused_ || ended_ || bigMap_ || overlay_.menu.isOpen() || reconnect_.active() || bigMessage || arenaCam_.intro() || simPanel_ >= 0) return;
        const std::vector<std::string> lines = passagewait::lines(w, [this](int i) { return seatName(i); });
        if (lines.empty()) return;
        passageLayout_ = passagewait::placed(g_.ui, lines, hudTaken());
        hudRects_.push_back(passageLayout_.panel);  // the arrows, the armory's names and the notifications keep off it
    }

    /// Draws the banner placed this frame; its buttons answer the mouse (their keys: updateSpectator, updateDowned).
    void drawBanner() {
        const int k = downed::draw(g_.ui, banner_, bannerLayout_, "banner");
        if (k < 0) return;
        if (banner_.state == downed::State::Wiped || banner_.state == downed::State::Finished) {
            if (k == 0) watchStep(-1);
            else if (k == 2) watchStep(+1);
            else if (k == 3) watchGroup(-1);  // §42
            else if (k == 4) watchGroup(+1);
            else freeCamera();
        } else {
            watchDown(k == 0 ? -1 : k == 2 ? +1 : 0);
        }
    }

    /// Before the game: connecting, the instance's lobby (« Lancer »), the catch-up.
    void drawWaiting() {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        if (relay_.on && !relay_.admin && !relay_.started && !catching_ && !simBuilt_) return drawTestLobby();  // 2.144
        const float W = ui.screenW(), H = ui.screenH();
        const Rect box{W * 0.5f - std::min(ui.s(330), W * 0.45f), H * 0.5f - ui.s(170), std::min(ui.s(660), W * 0.9f), ui.s(340)};
        ui.panel(box, true, 16);
        const float x = box.x + ui.s(28), w = box.w - ui.s(56);
        fit(ui, "ASTERION — " + std::string(sim_ || simMode_ ? "RAID COMPLET" : branch_ ? branch_->name : "BRAS DROIT"), {x, box.y + ui.s(36)}, 26, w, kText,
            FontFace::Title);
        const std::string group = "[" + entry_.clanTag + "]·" + std::to_string(entry_.group);
        std::string line, sub;
        bool lobby = false;
        if (!fail_.empty()) {
            line = fail_;
        } else if (simBuilt_) {
            line = "Préparation des mondes du raid…";  // 2.143.1: built by a worker (beginSim)
            sub = "Les mondes de chaque groupe sont construits en arrière-plan : le raid commence dès qu'ils sont prêts.";
        } else if (relay_.on && catching_) {
            // 2.80: an invited player joins a test under way: every step so far, the simulated players computed here.
            const uint32_t total = std::max<uint32_t>(1, link_ ? link_->available() : 1);
            line = "Le test a déjà commencé : rattrapage de la partie (" + std::to_string(std::min<uint32_t>(100, progress_ * 100 / total)) + " %)";
            sub = "Votre ordinateur rejoue chaque pas du test (les joueurs simulés compris) ; vous prenez votre place dès qu'il est à jour.";
        } else if (relay_.on) {
            line = relay_.admin ? std::string("Test avec joueurs invités : lancement sur le serveur…")
                                : (relay_.adminName.empty() ? std::string("Connexion au test…") : "Connexion au test de " + relay_.adminName + "…");
            sub = relay_.admin ? "Les joueurs invités du salon commencent avec vous, au même pas ; un test ne compte jamais (ni record, ni contribution, ni récompense)."
                               : "Un test ne compte jamais : ni record, ni contribution, ni récompense, ni progression du raid.";
        } else if (entry_.spectator && !run_ && link_ && link_->watcher() && !link_->go()) {
            // 2.75: back after the group was wiped (§42: or finished its branch), its game over: a player of the other groups.
            line = !finished_ ? "GROUPE ÉLIMINÉ — mode spectateur"
                   : branch_ && branch_->horloger() ? "MONDE TERMINÉ — mode spectateur"  // Horloger 6
                                                    : "BRANCHE TERMINÉE — mode spectateur";
            sub = spec_.targets.empty() && clock_ - spec_.fetchedAt < 10.0f ? "Aucun autre groupe en jeu pour l'instant."
                                                                            : "Recherche d'un joueur d'un autre groupe à regarder…";
        } else if (reconnect_.active()) {
            line = reconnect_.message(clock_);  // 2.74: a catch-up interrupted by a lost link
            sub = "Le groupe continue sans vous ; vous le rejoignez dès que la liaison revient.";
        } else if (catching_) {
            const uint32_t total = std::max<uint32_t>(1, link_->available());
            const std::string pct = std::to_string(std::min<uint32_t>(100, progress_ * 100 / total));
            line = rejoining_ ? "Liaison rétablie : rattrapage de la partie (" + pct + " %)" : "Le groupe joue déjà : rattrapage de la partie (" + pct + " %)";
            sub = "Vous rejoignez " + group + " près de vos alliés dès que votre jeu est à jour.";
        } else if (connecting_ || !link_ || link_->connecting()) {
            line = "Connexion à l'instance de " + group + "…";
        } else if (link_->go()) {
            line = "Chargement de la zone…";
        } else {
            lobby = true;
            int n = 0;
            if (link_->lobby().is_object())
                for (const auto& s : jfield(link_->lobby(), "seats", Json::array())) n += jget<bool>(s, "connected", false) ? 1 : 0;
            line = "Instance de " + group + " : " + std::to_string(n) + " / 8 joueurs connectés";
            sub = "Lancez le raid quand votre groupe est là : ceux qui arrivent ensuite rejoignent la partie en cours.";
        }
        float y = box.y + ui.s(70);
        const auto l1 = wrap(ui, line, FontFace::Bold, 18, w, 3);
        y += drawLines(ui, l1, {x, y}, 18, ui.s(26), fail_.empty() ? kText : kDanger, FontFace::Bold) + ui.s(8);
        const auto l2 = wrap(ui, sub, FontFace::Body, 15, w, 3);
        y += drawLines(ui, l2, {x, y}, 15, ui.s(21), kDim);
        const float bh = ui.s(52), by = box.bottom() - ui.s(24) - bh;
        const float gap = ui.s(12), bw = lobby ? (w - gap) * 0.5f : w;
        UIContext::ButtonStyle bs;
        bs.primary = true;
        if (lobby && ui.button("start", {x, by, bw, bh}, "Lancer le raid", bs)) link_->startGame(raid::kMaxInstancePlayers);
        if (catching_ && link_) {
            const float p = static_cast<float>(progress_) / static_cast<float>(std::max<uint32_t>(1, link_->available()));
            art.panel({x, by - ui.s(26), w, ui.s(10)}, ui.s(5), Color{40, 30, 50, 255});
            art.panel({x, by - ui.s(26), w * std::clamp(p, 0.0f, 1.0f), ui.s(10)}, ui.s(5), kOrange);
        }
        if ((!catching_ || relay_.on) && (ui.button("leave", {lobby ? x + bw + gap : x, by, bw, bh}, test_ ? "Quitter le test" : "Retour à la carte") || ui.backPressed()))
            leave();
    }

    /// 0305 (the pause's « Invitation reçue »): the raid left as QUITTER leaves it (an administrator's relayed test ends for
    /// everyone, the link closes), for `next` in place of every screen.
    void leaveFor(std::unique_ptr<Scene> next) {
        if (relay_.on) {
            if (relay_.admin && !relay_.testId.empty())
                g_.online.send("POST", "/api/v1/admin/raid-tests/" + relay_.testId + "/end", Json::object(), [](const ApiResult&) {});
            stopCatchUp();
        }
        if (link_) link_->close();
        g_.app.switchScene(std::move(next), 0.3f);
    }

    void leave() {
        if (test_) {
            if (relay_.on) {
                // 2.80: the administrator leaving ends the test for everyone; an invited player only leaves it
                // (a simulated player takes their seat back).
                if (relay_.admin && !relay_.testId.empty())
                    g_.online.send("POST", "/api/v1/admin/raid-tests/" + relay_.testId + "/end", Json::object(), [](const ApiResult&) {});
                // 2.144: an invited player leaving its lobby (or waiting for its next launch): the server and the administrator know.
                if (!relay_.admin && !relay_.started && !relay_.testId.empty())
                    g_.online.send("POST", "/api/v1/raid-tests/" + relay_.testId + "/leave", Json::object(), [](const ApiResult&) {});
                stopCatchUp();
                if (link_) link_->close();
            }
            g_.app.popScene();  // back to ADMINISTRATION › Raids (an invited player: where they answered)
            return;
        }
        if (link_) link_->close();
        g_.app.switchScene(makeRaidBranch(g_, entry_.eventId, ownBranch_.empty() ? entry_.branch : ownBranch_), 0.3f);
    }

    /// 2.72: the raid's HUD at the places of the player's raid layout (RaidHudLayout), each element
    /// drawn into its area (ui/online/RaidHud); what is drawn is kept clear of the arrows.
    void drawRaidHud(GameWorld& w) {
        PERF_SCOPE("Rendu : interface du raid");  // 2.145: the raid's panels (group, minimap, objectives, chat…), apart
        UIContext& ui = g_.ui;
        const RaidHudLayout& l = g_.settings.gameplay.raidHud;
        using E = RaidHudElement;
        auto shown = [&](E e) { return l[e].visible || !RaidHudLayout::canHide(e); };
        auto at = [&](E e) { return raidhud::area(ui, l, e, hudAreas_); };
        auto k = [&](E e) { return raidhud::scaleOf(l, e); };
        hudRects_.clear();
        if (!fps_.rect().empty()) hudRects_.push_back(fps_.rect());  // 2.132: the banners, the arrows and the names keep off it
        for (const Rect& a : {hudAreas_.vitals, hudAreas_.powers})
            if (a.w > 0.0f) hudRects_.push_back(a);
        if (hudAreas_.vitals.w > 0.0f && hudAreas_.powers.w > 0.0f) {
            // Raid 2: the hearts, the energy and the powers as one block (nothing written over the world slips in between).
            const Rect& v = hudAreas_.vitals;
            const Rect& p = hudAreas_.powers;
            const float x0 = std::min(v.x, p.x), y0 = std::min(v.y, p.y);
            hudRects_.push_back({x0, y0, std::max(v.right(), p.right()) - x0, std::max(v.bottom(), p.bottom()) - y0});
        }
        if (const Enemy* b = w.activeBoss(); b && b->alive() && hudAreas_.boss.w > 0.0f) hudRects_.push_back(hudAreas_.boss);
        if (shown(E::Group)) {
            const Rect r = at(E::Group);
            raidhud::drawGroup(ui, r, k(E::Group), groupData(w));
            hudRects_.push_back(r);
        }
        if (shown(E::Minimap)) {
            const Rect r = at(E::Minimap);
            const raid::ZoneInfo* z = branch_->zone(run_->zone());
            const Vec2 focus = local_ >= 0 && local_ < w.teamSize() ? w.playerAt(local_).center() : w.level().bounds.center();
            const std::string key = actionKey(g_.app.input(), Action::RaidMap);
            const std::string title = "MINIMAP · " + std::string(z ? z->name : "?") + (key.empty() ? "" : " · " + key + " : agrandir");
            minimap_.drawSmall(ui, g_.app.resources(), w, r, k(E::Minimap), title, mapMarks(w), magmaAreas(w), focus);
            hudRects_.push_back(r);
        }
        if (shown(E::Objectives)) {
            const Rect r = at(E::Objectives);
            const raid::ZoneInfo* z = branch_->zone(run_->zone());
            raidhud::drawObjectives(ui, r, k(E::Objectives), "OBJECTIFS · " + std::string(z ? z->name : ""), objectiveLines(w));
            hudRects_.push_back(r);
        }
        if (shown(E::Alerts))
            for (const Rect& a : raidhud::drawAlerts(ui, at(E::Alerts), k(E::Alerts), alertLines())) hudRects_.push_back(a);
        if (const std::string d = dangerText(); !d.empty()) {
            const Rect r = at(E::Danger);
            raidhud::drawDanger(ui, r, k(E::Danger), d);
            hudRects_.push_back(r);
        }
        {
            const Rect r = at(E::Status);
            statusRect_ = r;  // 2.77: the full raid's banner is drawn there again over the pause
            statusK_ = k(E::Status);
            Color c = kText;
            const std::string t = statusText(c);
            raidhud::drawLineBox(ui, r, k(E::Status), t, c, test_);
            hudRects_.push_back(r);
        }
        if (shown(E::Timer)) {
            // 2.72: the raid's chrono from the simulation's steps (the same on every computer; it
            // runs on during a pause: the world never stops).
            const Rect r = at(E::Timer);
            // Titan 13: the time left before the raid's end (counting down), the zone's elapsed time under it.
            raidhud::drawTimer(ui, r, k(E::Timer), raidClock(), static_cast<float>(run_->zoneTicks()) / static_cast<float>(kSimHz));
            hudRects_.push_back(r);
        }
        if (shown(E::LairPassage))
            if (const auto lp = lairPassage(w)) {
                // 2.78: in the zone before the lair, the distance to its passage, its arrow and its state.
                const Rect r = at(E::LairPassage);
                raidhud::drawLairPassage(ui, r, k(E::LairPassage), *lp);
                hudRects_.push_back(r);
            }
        if (shown(E::Remaining)) {
            // 2.75: « Ce qu'il reste à faire »: the zone's requirements, then the branch's zones to finish.
            const Rect r = at(E::Remaining);
            const raid::ZoneInfo* z = branch_->zone(run_->zone());
            raidhud::drawObjectives(ui, r, k(E::Remaining), "CE QU'IL RESTE À FAIRE · " + std::string(z ? z->name : ""), remainingLines(w));
            hudRects_.push_back(r);
        }
        if (shown(E::Contributions))
            if (const std::string t = contributionText(); !t.empty()) {
                const Rect r = at(E::Contributions);
                raidhud::drawLineBox(ui, r, k(E::Contributions), t, kText, false);
                hudRects_.push_back(r);
            }
        // 2.74 (phase 6): the Cœur d'Asterion: its shared health in its arena, what the branches did to
        // it at its door (before it wakes, the first seconds of the zone).
        drawChat();           // 2.95: the raid's chat (its place kept clear: the banner and the arrows keep off it)
        placeBanner(w);       // 2.77.2: this player down / the group wiped (the notifications under it)
        placePassageWait(w);  // 2.80: a passage waiting for the players of this zone (under the banner)
        drawNoticesHud(w);    // 2.75.5
        if (branch_->horloger() && !branch_->missions().empty() && shown(E::Heart)) {
            // Raid 2: the world's repair for every group, in the place of a boss's shared health (Paramètres › HUD › « Raids »);
            // a gigaboss's trial arena has no world to repair (no missions): no bar.
            const Rect r = at(E::Heart);
            horlogerview::drawRepairBar(ui, r, k(E::Heart), horlogerview::repairBar(*run_));
            hudRects_.push_back(r);
        }
        if (const raid::AsterionHeartRoutine* hr = run_->heartRoutine()) {
            if (shown(E::Heart)) {
                const Rect r = at(E::Heart);
                raidhud::drawHeartBar(ui, r, k(E::Heart), heartBarData(*hr));
                hudRects_.push_back(r);
            }
            if (shown(E::HeartEffects) && !run_->gigaboss().engaged() && run_->zoneTicks() <= static_cast<uint32_t>(20 * kSimHz)) {
                const Rect r = at(E::HeartEffects);
                raidhud::drawObjectives(ui, r, k(E::HeartEffects), "EFFETS DES BRANCHES SUR LE CŒUR", heartEffectLines(*hr));
                hudRects_.push_back(r);
            }
        }
    }

    /// The name of the key (keyboard / mouse, else gamepad) of an action, for the hints.
    static std::string actionKey(InputManager& in, Action a) {
        const auto& keys = in.bindings().keys[static_cast<int>(a)];
        const SDL_Scancode k = keys[0] != SDL_SCANCODE_UNKNOWN ? keys[0] : keys[1];
        return k != SDL_SCANCODE_UNKNOWN ? keyName(k) : std::string();
    }

    /// 2.77.2: « Q (LB) »: the key of an action on the keyboard, then its button on the gamepad (the
    /// style of the pad last seen).
    std::string keyNames(Action a) const {
        const InputManager& in = g_.app.input();
        const int i = static_cast<int>(a);
        const auto& keys = in.bindings().keys[i];
        const SDL_Scancode k = keys[0] != SDL_SCANCODE_UNKNOWN ? keys[0] : keys[1];
        const auto& pads = in.bindings().pad[i];
        const PadBinding& pb = pads[0].kind != PadBinding::Kind::None ? pads[0] : pads[1];
        const std::string key = keyName(k);
        return pb.kind == PadBinding::Kind::None ? key : key + " (" + padBindingName(pb, in.gamepadStyle()) + ")";
    }

    /// 2.72: the group panel's data (8 rows).
    /// 2.78: the distance indicator of the zone shown (the one before a lair: its passage through the lair's
    /// armory), for the player the camera follows: along the zone's route, else horizontally. None elsewhere.
    std::optional<raidhud::LairPassage> lairPassage(const GameWorld& w) const {
        if (!run_ || !branch_) return std::nullopt;
        const raid::Passage* to = nullptr;
        for (const raid::Passage& p : run_->rules().passages)
            if (p.via == raid::kLairArmory) to = &p;
        if (!to) return std::nullopt;
        const int seat = run_->cameraFollow() >= 0 && run_->cameraFollow() < w.teamSize() ? run_->cameraFollow() : std::max(0, local_);
        const Vec2 feet = seat < w.teamSize() && w.member(seat).presence == GameWorld::Presence::Down ? w.member(seat).soul : w.playerAt(seat).feet();
        const raid::RouteLeft left = raid::routeLeft(run_->rules().route, feet, to->rect.center());
        raidhud::LairPassage lp;
        lp.title = i18n::keep(i18n::tr("Passage vers l'antre") + (i18n::language() == Language::English ? ": " : " : ") + std::to_string(left.metres()) + " m");
        lp.dir = left.dir;
        lp.open = run_->passageOpen(*to);
        if (lp.open) {
            lp.state = "ouvert";
        } else if (to->lock.rfind("ambushes:", 0) == 0) {
            const raid::Branch::AmbushCount c = branch_->ambushes(std::atoi(to->lock.c_str() + 9), run_->mask());
            lp.state = i18n::keep(i18n::tr("fermé") + " — " + i18n::tr(raid::Branch::ambushesLeftText(c)));
        } else {
            lp.state = "fermé";
        }
        return lp;
    }

    /// 2.78: the players of the instance in `zone` (names, « Vous » first), « » when none.
    std::string playersIn(int zone) const {
        if (!run_) return {};
        std::string out;
        for (int i = 0; i < raid::kMaxInstancePlayers; ++i) {
            if (run_->zoneOf(i) != zone || !((run_->seatsIn(zone) >> i) & 1u)) continue;
            const std::string n = i18n::tr(i == local_ ? std::string("Vous") : seatName(i));  // « Joueur simulé 2 » in the language shown
            out = i == local_ ? n + (out.empty() ? "" : ", " + out) : out + (out.empty() ? "" : ", ") + n;
        }
        return out;
    }
    /// 2.78: « Groupe : Vous, Lyra ici · Orion : Veine de magma » (empty when everyone is here).
    std::string groupWhere() const {
        if (!run_ || !branch_) return {};
        const std::vector<int> zones = run_->zonesLoaded();
        if (zones.size() < 2) return {};
        const char* colon = i18n::language() == Language::English ? ": " : " : ";
        std::string out = i18n::tr("Groupe") + colon + playersIn(run_->zone()) + " " + i18n::tr("ici");
        for (int z : zones) {
            if (z == run_->zone() || playersIn(z).empty()) continue;
            const raid::ZoneInfo* info = branch_->zone(z);
            out += " · " + playersIn(z) + colon + (info ? i18n::tr(info->name) : std::to_string(z));
        }
        return i18n::keep(out);
    }

    /// 2.78: the world a seat is in (each player changes zone alone), else `w`.
    const GameWorld& seatWorld(const GameWorld& w, int seat) const {
        const GameWorld* sw = run_ ? run_->worldOf(run_->zoneOf(seat)) : nullptr;
        return sw && seat < sw->teamSize() ? *sw : w;
    }
    /// 2.78: the name of the zone a seat is in.
    std::string seatZoneName(int seat) const {
        const raid::ZoneInfo* z = run_ && branch_ ? branch_->zone(run_->zoneOf(seat)) : nullptr;
        return z ? z->name : std::string();
    }

    raidhud::Group groupData(GameWorld& fw) {
        using P = GameWorld::Presence;
        raidhud::Group g;
        int held = 0, revivals = 0;
        for (int i = 0; i < fw.teamSize(); ++i) held += seatWorld(fw, i).member(i).presence != P::Vacant;
        if (run_)
            for (int z : run_->zonesLoaded()) revivals += run_->worldOf(z)->revivalsDone();
        g.title = "[" + entry_.clanTag + "]·" + std::to_string(entry_.group) + " · " + std::to_string(held) + " / 8";
        if (sim_) g.title = sim_->group(shownGroup()).name + " · " + std::to_string(held) + " / 8";  // 2.77
        for (int i = 0; i < fw.teamSize(); ++i) {
            const GameWorld& w = seatWorld(fw, i);
            const GameWorld::TeamMember& mb = w.member(i);
            const Player& p = w.playerAt(i);
            raidhud::GroupRow row;
            row.vacant = mb.presence == P::Vacant;
            row.name = seatName(i);
            row.color = seatColor(i, local_);
            row.playing = mb.presence == P::Playing || mb.presence == P::Aside;
            row.hearts = row.vacant ? 0 : std::max(0, p.health);  // the solo HUD's hearts, when they fit
            row.maxHearts = row.vacant ? 0 : p.maxHealth();
            row.health = row.vacant ? 0.0f : static_cast<float>(std::max(0, p.health)) / static_cast<float>(std::max(1, p.maxHealth()));
            row.stateColor = kDim;
            switch (mb.presence) {
                case P::Playing: row.state = p.state() == PlayerState::Dead ? "tombe" : "en jeu"; row.stateColor = kGreen; break;
                case P::Down: row.state = "à terre"; row.stateColor = kDanger; break;
                case P::Standby:
                    row.state = "absent " + std::to_string((GameWorld::kStandbyLimitTicks - mb.standbyTicks + 119) / 120) + " s";
                    row.stateColor = kViolet;
                    break;
                case P::Gone: row.state = "parti"; break;
                case P::Vacant: row.state = "place libre"; break;
                case P::Aside: row.state = "choisit un pouvoir"; row.stateColor = kViolet; break;  // rules of cooperation 5
            }
            // 2.78: a player in another zone: its zone with its state.
            if (!row.vacant && run_ && run_->zoneOf(i) != run_->zone() && !seatZoneName(i).empty())
                row.state = i18n::keep(i18n::tr(row.state) + " · " + i18n::tr(seatZoneName(i)));
            g.rows.push_back(std::move(row));
        }
        // 2.75: as many revivals as wanted; the whole group down: eliminated from the zone (spectators).
        g.footer = groupOut() ? "GROUPE ÉLIMINÉ — mode spectateur"
                                         : "Réanimations illimitées (" + std::to_string(revivals) + ") · tous à terre : groupe éliminé";
        return g;
    }

    /// 2.72: what the maps show: the zone's objects, the enemies, the group, this player.
    std::vector<raidhud::Mark> mapMarks(GameWorld& w) {
        using raidhud::Icon;
        std::vector<raidhud::Mark> out;
        auto add = [&](Icon i, Vec2 at, Color tint = Color::white()) { out.push_back({i, at, tint}); };
        for (const raid::Passage& p : run_->rules().passages) add(run_->passageOpen(p) ? Icon::Exit : Icon::ExitLocked, p.rect.center());
        // Titan 12: the doors of a shut ambush gate show a lock (« Verrouillé »), the others a door.
        std::set<std::string> gated;
        for (size_t k = 0; k < run_->rules().gates.size(); ++k)
            if (run_->gate(k).left > 0)
                for (const std::string& id : run_->rules().gates[k].doors) gated.insert(id);
        for (const auto& e : w.entities())
            if (auto* d = dynamic_cast<const DoorEntity*>(e.get()); d && !d->isOpen() && !e->removed)
                add(gated.count(e->id()) ? Icon::ExitLocked : Icon::Door, e->box.center());
        for (const std::string& id : run_->rules().checkpoints)
            if (LevelEntity* e = w.entity(id)) {
                auto* cp = dynamic_cast<CheckpointEntity*>(e);
                add(id == run_->lastCheckpoint() || (cp && cp->activated()) ? Icon::CheckpointOn : Icon::Checkpoint, e->box.center());
            }
        for (size_t ci = 0; ci < run_->rules().coops.size(); ++ci)
            add(run_->coop(ci).done ? Icon::PlateDone : Icon::Plate, run_->rules().coops[ci].rect.center());
        if (run_->gigaboss().present())
            for (const auto& v : run_->gigaboss().vents()) add(v.closed ? Icon::VentClosed : Icon::Vent, v.area.center());
        for (const raid::ZoneObjective& zo : run_->rules().objectives) {
            const LevelObject* src = w.level().findObject(zo.source);
            if (!src) continue;
            const bool done = raid::Branch::done(run_->mask(), zo.index);
            add(done ? Icon::ObjectiveDone : branch_->objectives[static_cast<size_t>(zo.index)].optional ? Icon::ObjectiveOptional : Icon::Objective,
                src->rect.center());
        }
        for (const auto& e : w.enemies())
            if (e->alive() && !e->dormant()) add(e->def().isBoss ? Icon::Boss : Icon::Enemy, e->center());
        // The group: an ally playing where it is; Allies down (docs/RAIDS.md): an ally down (« À TERRE ») at its soul, to go and revive it.
        raidhud::addTeamMarks(w, local_, [&](int i) { return seatColor(i, local_); }, out);
        if (local_ >= 0 && local_ < w.teamSize()) add(Icon::Me, w.playerAt(local_).center());
        return out;
    }

    /// 2.72: the areas the magma floods (and whether it is coming, or there).
    std::vector<raidhud::MagmaArea> magmaAreas(GameWorld& w) {
        std::vector<raidhud::MagmaArea> out;
        const raid::Magma& m = run_->rules().magma;
        if (!m.present) return out;
        if (const LevelObject* mz = w.level().findObject(m.zone)) {
            const float in = run_->magmaIn();
            out.push_back({mz->rect, run_->magmaActive(), !run_->magmaActive() && in >= 0.0f && in <= m.warn + 0.01f});
        }
        return out;
    }

    /// 2.72: the large map over most of the screen (Action::RaidMap; the group keeps playing): the
    /// zone, the branch's zones, the whole legend. Dragged with the mouse (or its wheel) when the
    /// zone is wider than the view.
    void drawBigMap(GameWorld& w) {
        UIContext& ui = g_.ui;
        const float m = ui.s(40);
        drawZoneMap(w, {m, m, ui.screenW() - m * 2, ui.screenH() - m * 2}, true);
    }

    /// The zone's large map in `r`: over the game (`framed`, its own panel, title and how to close it), or inside the pause's
    /// tab « Carte » (2.113). Dragged with the mouse, the wheel; `mapPan_`.
    void drawZoneMap(GameWorld& w, const Rect& r, bool framed) {
        UIContext& ui = g_.ui;
        InputManager& in = g_.app.input();
        if (in.mouseDown(SDL_BUTTON_LEFT) && r.contains(in.mousePos())) mapPan_ -= in.mouseDelta().x * minimap_.largeScale();
        if (in.wheel() != 0.0f && r.contains(in.mousePos())) mapPan_ -= in.wheel() * 160.0f;
        const Rect b = w.level().bounds;
        mapPan_ = std::clamp(mapPan_, -b.w, b.w);
        // 2.75: each zone with its state and, while it is not finished, what it still misses.
        std::vector<raidhud::ZoneChip> zones;
        for (const raid::ZoneGoals& g : raid::branchGoals(*branch_, run_->validated(), run_->localDone())) {
            raidhud::ZoneChip c;
            c.here = g.zone == run_->zone();
            c.name = g.name;
            const auto fell = retake_.find(g.zone);
            const bool retake = !g.finished && fell != retake_.end();
            c.state = g.finished ? "terminée" : retake ? "zone à reprendre" : c.here ? "vous êtes ici" : g.reachable ? "à finir" : "verrouillée";
            if (c.here && g.finished) c.state = "terminée · vous êtes ici";
            if (g.passage) c.state = c.here ? "zone de passage · vous êtes ici" : g.reachable ? "zone de passage" : "verrouillée";  // 2.78
            if (const std::string who = playersIn(g.zone); !who.empty()) c.state = i18n::keep(i18n::tr(c.state) + " · " + who);  // 2.78
            c.color = c.here ? kGold : g.finished ? kGreen : retake ? kDanger : g.reachable ? kSky : kDim;
            if (!g.finished) {
                // 2.113: each piece in the language shown (its goals are data, « · » between them).
                std::string m = i18n::tr(retake ? fell->second + " est tombé · " + g.missing() : g.missing());
                if (g.optional && !g.passage) m += " " + i18n::tr("(facultatif)");
                c.missing = i18n::keep(m);
            }
            zones.push_back(std::move(c));
        }
        const raid::ZoneInfo* z = branch_->zone(run_->zone());
        const std::string key = actionKey(in, Action::RaidMap);
        std::string hint = (key.empty() ? std::string("La touche de la carte") : key) +
                           " (ou Vue à la manette) : fermer la carte · le groupe continue à jouer · glisser à la souris : déplacer";
        if (sim_) hint += sim_->moves() ? " · tout le raid et ses mondes : pause › Menu du raid" : " · tout le raid et la carte du titan : pause › Menu du raid";  // 2.77
        if (!framed) hint = "Glisser, molette ou ← → pour faire défiler · le groupe continue à jouer";
        const Vec2 focus = local_ >= 0 && local_ < w.teamSize() ? w.playerAt(local_).center() : b.center();
        minimap_.drawLarge(ui, g_.app.resources(), w, r, "CARTE · " + std::string(branch_->name) + " · " + std::string(z ? z->name : "?"),
                           dangerText(), kDanger, mapMarks(w), magmaAreas(w), focus, mapPan_, zones, hint, framed);
    }

    // ------------------------------------------------------------- 2.68: the gigaboss

    /// 2.129 (docs/RAIDS.md « Les marques des gigaboss en textures »): the look of a gigaboss's marks, from its effects
    /// sheet (rules().fx): its zones' nappe (unless a mark names its own: BossMark::look) and the glyph of the marks of its
    /// fists (Pyroclast's magma, Dreadfang's claws, Heartbreaker's ribs…).
    struct MarkLook {
        const char* zone = "heat";
        const char* fist = "fist";
    };
    static MarkLook markLook(const std::string& fx) {
        const auto has = [&](const char* s) { return fx.find(s) != std::string::npos; };
        if (has("dreadfang")) return {"wind", "claw"};
        if (has("heartbreaker")) return {"heat", "rib"};
        if (has("skullmaw")) return {"plasma", "eye"};
        if (has("graviton")) return {"field", "spiral"};
        if (has("titanus")) return {"cracks", "fist"};
        if (has("voidworm")) return {"acid", "maw"};
        if (has("coeur")) return {"heat", "star"};
        if (has("jardinier")) return {"time", "seed"};
        return {};
    }
    /// The particles drifting in a nappe of this theme.
    static const char* moteOf(const std::string& theme) {
        if (theme == "wind") return "streak";
        if (theme == "field" || theme == "plasma") return "mote";
        if (theme == "acid" || theme == "stomach") return "bubble";
        if (theme == "time") return "gear";
        return "ember";
    }

    /// The vents over the arena (the generated sheet: closed, open, announced, throwing magma),
    /// the hold of each (a seal filling), the carapace around the gigaboss while it protects it.
    void drawGigabossWorld(GameWorld& w, const WorldView& view) {
        markLabels_.clear();
        const raid::Gigaboss& gb = run_->gigaboss();
        if (!gb.present()) return;
        Renderer& r = g_.ui.r();
        ResourceManager& res = g_.app.resources();
        if (!vents_ || ventsPath_ != gb.rules()->fx) {  // 2.69: each gigaboss its own sheet (rules().fx)
            ventsPath_ = gb.rules()->fx;
            vents_ = res.animation(ventsPath_);
        }
        const MarkLook look = markLook(ventsPath_);
        const bool fighting = gb.stage() == raid::Gigaboss::Stage::Carapace || gb.stage() == raid::Gigaboss::Stage::Exposed;
        for (int k = 0; k < static_cast<int>(gb.vents().size()); ++k) {
            const raid::Gigaboss::Vent& v = gb.vents()[static_cast<size_t>(k)];
            const char* clip = !fighting || v.closed ? "closed" : gb.jetting(k) ? "jet" : gb.jetWarning(k) ? "warn" : "open";
            const Rect world{v.area.center().x - 24.0f, v.area.bottom() - 144.0f, 48.0f, 144.0f};
            const Rect dst = view.toScreen(world);
            if (vents_ && vents_->texture)
                if (const AnimationClip* c = vents_->clip(clip)) {
                    const int n = std::max(1, c->frameCount());
                    const int f = static_cast<int>(clock_ * (std::string(clip) == "jet" ? 12.0f : 7.0f)) % n;
                    const Rect src = vents_->frameRect(*c, f);
                    r.drawTexture(*vents_->texture, &src, dst);
                }
            // Raid « L'Horloger »: a gigaboss whose rules say « textured » draws its places itself, in textures only (the
            // Colosse de givre: its pendulums and the frost filling round them), never this seal.
            if (fighting && !v.closed && gb.holdRatio(k) > 0.0f && !gb.rules()->extra.value("textured", false)) {
                markart::Seal s;  // 2.129: its hold, a seal filling over it
                s.center = view.toScreen({v.area.center().x, v.area.y - 30.0f});
                s.radius = 14.0f * view.scale;
                s.tint = kGold;
                s.progress = gb.holdRatio(k);
                markart::seal(r, res, s, clock_);
            }
        }
        // « Poings de magma »: a mark under each player marked, then the fist falling on it.
        const AnimationClip* fistClip = vents_ ? vents_->clip("fist") : nullptr;
        const float warnSteps = gb.fistWarnSeconds() * static_cast<float>(kSimHz);
        for (const auto& f : gb.fists()) {
            const float k = std::clamp(1.0f - static_cast<float>(f.left) / std::max(1.0f, warnSteps), 0.0f, 1.0f);
            // 2.129: a seal lying on the ground where it falls (its glyph: magma, a claw, a rib), filling as it comes.
            markart::Seal s;
            s.center = view.toScreen({f.at.x, f.at.y - 2.0f});
            s.radius = gb.rules()->fistWidth * 0.5f * view.scale;
            s.squash = 0.5f;
            s.tint = Color{255, 90, 40, static_cast<uint8_t>(150 + 105 * k)};
            s.progress = k;
            s.glyph = look.fist;
            s.strong = f.left <= static_cast<int>(0.5f * static_cast<float>(kSimHz));
            markart::seal(r, res, s, clock_);
            if (fistClip && vents_->texture && f.left <= static_cast<int>(0.5f * static_cast<float>(kSimHz))) {
                // The last half second: the fist falls from the sky onto the mark.
                const float fall = std::clamp(static_cast<float>(f.left) / (0.5f * static_cast<float>(kSimHz)), 0.0f, 1.0f);
                // 2.69: a blow out of the ground (Dreadfang's claws, Heartbreaker's ribs) rises in place.
                const Rect world{f.at.x - 24.0f, f.at.y - 144.0f - (gb.rules()->fistRise ? 0.0f : 220.0f * fall), 48.0f, 144.0f};
                const Rect src = vents_->frameRect(*fistClip, static_cast<int>(clock_ * 10.0f) % std::max(1, fistClip->frameCount()));
                r.drawTexture(*vents_->texture, &src, view.toScreen(world));
            }
        }
        if (gb.stage() == raid::Gigaboss::Stage::Carapace)
            if (const Enemy* b = gb.boss(w); b && b->alive()) {
                // 2.129: its carapace, a shell of light around it (raid_mark_seals « carapace »).
                const Rect sb = view.toScreen(b->box);
                const float pulse = 0.5f + 0.5f * std::sin(clock_ * 4.0f);
                const float rad = std::max(sb.w, sb.h) * 0.62f, side = rad * 2.0f * 48.0f / 44.0f;
                r.drawGlow(sb.center(), rad * 1.05f, Color{255, 210, 122, static_cast<uint8_t>(26 + 30 * pulse)});
                markart::sprite(r, res, "raid_mark_seals", "carapace", {sb.center().x - side * 0.5f, sb.center().y - side * 0.5f, side, side}, clock_, 6.0f,
                                Color{255, 210, 122, static_cast<uint8_t>(120 + 80 * pulse)});
            }
        drawRoutineMarks(w, view);
    }

    /// 2.69 (phase 4B): what the routine of Voidworm, Graviton or Titanus shows over the arena: its
    /// zones (a sector turning over, the acid coming, the stomach), its plates (a clip of its sheet and
    /// the seal of their hold), the marks of its blows, its shockwaves; their short labels measured.
    /// 2.129: every one a texture (ui/screens/RaidMarkArt.h), never a plain shape: a nappe for a zone, a seal for a target,
    /// a textured beam or chain, a cone of light, the shears' blades, a dial, an arrow.
    void drawRoutineMarks(GameWorld& w, const WorldView& view) {
        const raid::Gigaboss& gb = run_->gigaboss();
        const raid::GigabossRoutine* rt = gb.routine();
        if (!rt) return;
        UIContext& ui = g_.ui;
        Renderer& r = ui.r();
        ResourceManager& res = g_.app.resources();
        std::vector<raid::BossMark> marks;
        rt->marks(w, gb, marks);
        const float pulse = 0.5f + 0.5f * std::sin(clock_ * 6.0f);
        const MarkLook look = markLook(ventsPath_);
        const auto alpha = [](float a) { return static_cast<uint8_t>(std::clamp(a, 0.0f, 255.0f)); };
        struct Label {
            const raid::BossMark* mark;
            Rect at;
            Color color;
        };
        std::vector<Label> labels;
        auto clipAt = [&](const std::string& name, const Rect& worldRect, float fps, bool flip = false, Color tint = Color::white()) {
            if (name.empty() || !vents_ || !vents_->texture) return;
            const AnimationClip* c = vents_->clip(name);
            if (!c) return;
            const Rect src = vents_->frameRect(*c, static_cast<int>(clock_ * fps) % std::max(1, c->frameCount()));
            r.drawTexture(*vents_->texture, &src, view.toScreen(worldRect), tint, BlendMode::Alpha, flip);
        };
        int seed = 0;
        for (const raid::BossMark& m : marks) {
            ++seed;
            const Rect sr = view.toScreen(m.area);
            const Color c = m.color;
            const float p = std::clamp(m.progress, 0.0f, 1.0f);
            using K = raid::BossMark::Kind;
            switch (m.kind) {
                case K::Zone: {
                    // A nappe in its boss's theme (wind, a gravity field, the ground cracking, acid, a stomach, heat,
                    // plasma, time): soft edges, its pattern alive, its particles; stronger as the blow comes.
                    const bool tide = m.look == "tide";
                    markart::Zone z;
                    z.area = sr;
                    z.theme = tide ? std::string("heat") : !m.look.empty() ? m.look : std::string(look.zone);
                    z.seed = seed;
                    z.vertical = sr.h > sr.w;  // a column (a sector of Graviton): along its height
                    z.maxTexel = 3.0f * view.scale;  // a thick zone: its edges kept fine, its inside repeated
                    const float speed = 70.0f * view.scale;
                    if (m.soft) {
                        // Raid « L'Horloger »: the Jardinier's mad hour, the whole greenhouse in a golden haze, its gears
                        // of dust drifting (the dial over it says the rest).
                        z.tint = Color{c.r, c.g, c.b, alpha(m.strong ? 58 + 40 * pulse : 22 + 50 * p)};
                        z.glow = 0.8f;
                        z.flow = 0.2f * speed;
                        markart::zone(r, res, z, clock_);
                        markart::motes(r, res, sr, "gear", Color{c.r, c.g, c.b, alpha(80 + 100 * p)}, 22, Vec2{0.15f, -0.2f} * speed,
                                       std::max(ui.s(10), 16.0f * view.scale), clock_, seed);
                        break;
                    }
                    z.tint = Color{c.r, c.g, c.b, alpha(m.strong ? 195 + 50 * pulse : 135 + 110 * p)};
                    const float dir = m.flip ? -1.0f : 1.0f;
                    if (z.theme == "wind") z.flow = 2.4f * dir * speed;                    // toward where the blade goes
                    else if (z.theme == "plasma") z.flow = 1.5f * dir * speed;
                    else if (z.theme == "field") z.flow = -(m.strong ? 2.2f : 0.8f) * speed;  // a column: up, the gravity turning over
                    else z.flow = 0.15f * speed;
                    markart::zone(r, res, z, clock_);
                    Vec2 drift{0.0f, -0.6f * speed};  // rising (heat, embers, bubbles)
                    if (z.theme == "wind" || z.theme == "plasma") drift = {z.flow * 1.5f, 0.0f};
                    else if (z.theme == "field") drift = {0.0f, z.flow * 1.4f};
                    const int count = std::clamp(static_cast<int>(sr.w * sr.h / (ui.s(64) * ui.s(64))), 4, 30);
                    markart::motes(r, res, sr, moteOf(z.theme), Color{c.r, c.g, c.b, alpha(m.strong ? 230 : 120 + 110 * p)}, count, drift,
                                   std::max(ui.s(8), 13.0f * view.scale), clock_, seed);
                    if (tide && vents_ && vents_->texture)
                        // The heart's tide: its crest rising along the floor as it comes (its sheet's « tide »).
                        for (float x = m.area.x; x < m.area.right() - 1.0f; x += 48.0f) {
                            const float hgt = 144.0f * (0.3f + 0.7f * p);
                            clipAt("tide", {x, m.area.bottom() - hgt, std::min(48.0f, m.area.right() - x), hgt}, 8.0f, false,
                                   Color{255, 255, 255, alpha(90 + 120 * p)});
                        }
                    if (!m.strong && m.progress > 0.0f) {
                        // The warning filling up from the floor: a glowing front rising across it.
                        const float y = sr.bottom() - sr.h * p;
                        const float inset = std::min(sr.w * 0.06f, ui.s(18));
                        const float th = std::clamp(sr.h * 0.3f, ui.s(10), ui.s(26));
                        markart::strip(r, res, "front", {sr.x + inset, y}, {sr.right() - inset, y}, th, Color{c.r, c.g, c.b, 225}, clock_, 10.0f);
                        markart::strip(r, res, "front", {sr.x + inset, y}, {sr.right() - inset, y}, th * 0.6f, Color{255, 255, 255, 110}, clock_, 10.0f,
                                       BlendMode::Additive);
                    }
                    break;
                }
                case K::Plate: {
                    clipAt(m.clip, {m.area.center().x - 24.0f, m.area.bottom() - 144.0f, 48.0f, 144.0f}, 8.0f);
                    if (m.progress > 0.0f) {
                        markart::Seal s;  // its hold: a seal filling over it
                        s.center = view.toScreen({m.area.center().x, m.area.y - 34.0f});
                        s.radius = 14.0f * view.scale;
                        s.tint = c;
                        s.progress = p;
                        markart::seal(r, res, s, clock_);
                    }
                    break;
                }
                case K::Target: {
                    // A seal closing as the blow comes: runes turning, its fill from the top, the glyph of its blow; lying
                    // on the ground for a maw coming out of the floor (Voidworm) — a well pulls all around: a full seal.
                    const bool ground = m.look == "maw" && m.area.h < m.area.w * 0.5f;
                    markart::Seal s;
                    s.center = sr.center();
                    s.radius = ground ? sr.w * 0.5f : std::max(sr.w, sr.h) * 0.5f;
                    s.squash = ground ? 0.4f : 1.0f;
                    s.tint = Color{c.r, c.g, c.b, alpha(m.strong ? 195 + 60 * pulse : 215)};
                    s.progress = p;
                    s.glyph = m.look;
                    s.strong = m.strong;
                    markart::seal(r, res, s, clock_);
                    if (!m.clip.empty()) clipAt(m.clip, {m.area.center().x - 24.0f, m.area.bottom() - 144.0f, 48.0f, 144.0f}, 8.0f);
                    break;
                }
                case K::Wave:
                    clipAt(m.clip, {m.area.center().x - 24.0f, m.area.bottom() - 144.0f, 48.0f, 144.0f}, 12.0f, m.flip);
                    break;
                case K::Beam: {
                    // 2.69: a gaze (thin while it follows, bright once frozen, thick when it fires) or a chain; 2.129: their
                    // textures (raid_mark_strips: « aim », « gaze », « chain »).
                    const Vec2 a = view.toScreen(m.area.pos()), e = view.toScreen(m.to);
                    const float thick = std::max(1.0f, m.width * view.scale);
                    const Color tint{c.r, c.g, c.b, alpha(m.strong ? 230 : 90 + 120 * p)};
                    const std::string kind = !m.look.empty() ? m.look : (m.strong || m.width > 2.5f) ? "gaze" : "aim";
                    if (kind == "chain") {
                        markart::strip(r, res, "chain", a, e, std::max(ui.s(8), thick * 2.6f), tint, clock_, 4.0f);
                    } else if (kind == "aim") {
                        markart::strip(r, res, "aim", a, e, std::max(ui.s(6), thick * 4.0f), tint, clock_, 10.0f, BlendMode::Additive);
                    } else {
                        markart::strip(r, res, "gaze", a, e, thick * 3.2f, tint, clock_, 12.0f, BlendMode::Additive);
                        if (m.strong) markart::strip(r, res, "gaze", a, e, thick * 1.3f, Color{255, 246, 255, 230}, clock_, 12.0f, BlendMode::Additive);
                    }
                    if (m.strong) {
                        r.drawGlow(e, thick * 2.4f, Color{c.r, c.g, c.b, 210});
                    } else if (m.progress > 0.0f && kind != "chain") {
                        markart::Seal s;  // where it will strike, closing
                        s.center = e;
                        s.radius = (22.0f - 10.0f * p) * view.scale;
                        s.tint = Color{c.r, c.g, c.b, 200};
                        s.light = 0.5f;
                        markart::seal(r, res, s, clock_);
                    }
                    break;
                }
                case K::Cone: {
                    // 2.69: Skullmaw's eye-light in its darkness: a cone, and the edges of the platforms it touches;
                    // 2.129: a light of dust and rays (raid_mark_cones « cone »), the edges lit (« edge »).
                    const Vec2 apex = m.area.pos();
                    const Vec2 d = m.to - apex;
                    const float len = std::max(1.0f, d.length()), ang = std::atan2(d.y, d.x), half = m.width;
                    markart::cone(r, res, "cone", view.toScreen(apex), ang, half, len * view.scale, Color{c.r, c.g, c.b, 175}, clock_);
                    r.drawGlow(view.toScreen(apex), 36.0f * view.scale, Color{c.r, c.g, c.b, 150});
                    const Vec2 l{apex.x + std::cos(ang - half) * len, apex.y + std::sin(ang - half) * len};
                    const Vec2 rr{apex.x + std::cos(ang + half) * len, apex.y + std::sin(ang + half) * len};
                    const Rect seen{std::min({apex.x, l.x, rr.x}) - 32.0f, std::min({apex.y, l.y, rr.y}) - 32.0f,
                                    std::max({apex.x, l.x, rr.x}) - std::min({apex.x, l.x, rr.x}) + 64.0f,
                                    std::max({apex.y, l.y, rr.y}) - std::min({apex.y, l.y, rr.y}) + 64.0f};
                    const float edgeThick = std::max(ui.s(6), 12.0f * view.scale);
                    w.physics().forEachIn(seen, [&](const Collider& col) {
                        if (!col.enabled) return;
                        const float y = col.box.y;
                        float runA = -1.0f, runB = -1.0f, best = 0.0f;
                        auto flush = [&] {
                            if (runA >= 0.0f && runB > runA)
                                markart::strip(r, res, "edge", view.toScreen({runA, y}), view.toScreen({runB, y}), edgeThick,
                                               Color{236, 220, 255, alpha(90 + 150 * best)}, clock_, 8.0f, BlendMode::Additive);
                            runA = runB = -1.0f;
                            best = 0.0f;
                        };
                        for (float x = std::max(col.box.x, seen.x); x < std::min(col.box.right(), seen.right()); x += 16.0f) {
                            const float dx = x + 8.0f - apex.x, dy = y - apex.y, dist = std::sqrt(dx * dx + dy * dy);
                            float diff = std::atan2(dy, dx) - ang;
                            while (diff > 3.14159f) diff -= 6.28318f;
                            while (diff < -3.14159f) diff += 6.28318f;
                            if (dist > len || dist < 1.0f || std::abs(diff) > half) {
                                flush();
                                continue;
                            }
                            if (runA < 0.0f) runA = x;
                            runB = std::min(x + 16.0f, col.box.right());
                            best = std::max(best, 1.0f - std::abs(diff) / std::max(0.01f, half));
                        }
                        flush();
                    });
                    break;
                }
                case K::Wedge: {
                    // Raid « L'Horloger »: the Jardinier's shears — a corner tinted as it is announced, its seam filling,
                    // then its two blades closing on its middle (`width`: their angle from it now); 2.129: the corner a
                    // sap-light (raid_mark_cones « wedge »), its two sides lit to its reach (« edge »), the shears' two
                    // steel blades at its pivot (« blade », their cutting edges toward the middle), their trail as they cut.
                    const Vec2 apex = view.toScreen(m.area.pos());
                    const Vec2 d = m.to - m.area.pos();
                    const float len = std::max(1.0f, d.length()) * view.scale, ang = std::atan2(d.y, d.x), half = std::max(0.0f, m.width);
                    const float fill = m.strong ? 70.0f + 50.0f * pulse : 18.0f + 52.0f * p;
                    if (half > 0.002f) {
                        markart::cone(r, res, "wedge", apex, ang, half, len, Color{c.r, c.g, c.b, alpha(fill * 1.6f)}, clock_, BlendMode::Alpha);
                        markart::cone(r, res, "wedge", apex, ang, half, len, Color{c.r, c.g, c.b, alpha(fill * 3.2f)}, clock_);
                    }
                    const float edgeThick = std::max(ui.s(8), (m.strong ? 20.0f : 12.0f + 6.0f * p) * view.scale);
                    // The shears themselves at the pivot: half open while it is announced, long and closing as they cut.
                    const float bladeLen = std::min(len, (m.strong ? 420.0f : 220.0f) * view.scale), bladeThick = std::max(ui.s(12), 30.0f * view.scale);
                    for (float side : {-1.0f, 1.0f}) {
                        const float a = ang + side * half;
                        const Vec2 u{std::cos(a), std::sin(a)};
                        const bool flipY = side > 0.0f;  // the cutting edge toward the middle
                        if (m.strong) {  // the trail of the blade closing, behind it, and its edge shining to its reach
                            markart::cone(r, res, "swipe", apex, a + side * 0.12f, 0.12f, len, Color{255, 255, 255, alpha(150 + 90 * pulse)}, clock_,
                                          BlendMode::Additive, flipY);
                            markart::strip(r, res, "edge", apex + u * bladeLen * 0.9f, apex + u * len, edgeThick * 0.5f, Color{255, 255, 255, 220}, clock_, 8.0f,
                                           BlendMode::Additive);
                        }
                        markart::strip(r, res, "edge", apex, apex + u * len, edgeThick, Color{c.r, c.g, c.b, alpha(m.strong ? 245 : 170 + 70 * p)}, clock_,
                                       8.0f, BlendMode::Additive);
                        markart::strip(r, res, "blade", apex, apex + u * bladeLen, bladeThick, Color{255, 255, 255, alpha(m.strong ? 255 : 200 + 55 * p)},
                                       clock_, 1.0f, BlendMode::Alpha, flipY);
                    }
                    if (!m.strong && p > 0.01f)  // its seam filling up as the snap comes
                        markart::strip(r, res, "edge", apex, apex + Vec2{std::cos(ang), std::sin(ang)} * len * p, std::max(ui.s(6), 10.0f * view.scale),
                                       Color{c.r, c.g, c.b, 220}, clock_, 8.0f, BlendMode::Additive);
                    break;
                }
                case K::Clip: {
                    // Raid « L'Horloger »: a clip stretched over its area (tiled every `width` px): a vine growing, the brambles;
                    // from a sheet of its own when it names one (the Colosse's marks of frost).
                    AnimationSetPtr sheet = vents_;
                    if (!m.sheet.empty()) {
                        auto& slot = markSheets_[m.sheet];
                        if (!slot) slot = g_.app.resources().animation(m.sheet);
                        sheet = slot;
                    }
                    if (!sheet || !sheet->texture) break;
                    const AnimationClip* cl = sheet->clip(m.clip);
                    if (!cl) break;
                    const int fc = std::max(1, cl->frameCount());
                    const int f = m.strong ? static_cast<int>(clock_ * 6.0f) % fc
                                           : std::clamp(static_cast<int>(std::lround(std::clamp(m.progress, 0.0f, 1.0f) * static_cast<float>(fc - 1))), 0, fc - 1);
                    const Rect src = sheet->frameRect(*cl, f);
                    if (m.width <= 0.0f) {
                        r.drawTexture(*sheet->texture, &src, sr, Color::white(), BlendMode::Alpha, m.flip);
                        break;
                    }
                    // Tiles from the wall side, the last one cut to the area's edge.
                    for (float x = 0.0f; x < m.area.w; x += m.width) {
                        const float wTile = std::min(m.width, m.area.w - x);
                        Rect s2 = src;
                        s2.w = src.w * wTile / m.width;
                        if (m.flip) s2.x = src.x + src.w - s2.w;
                        const float wx = m.flip ? m.area.right() - x - wTile : m.area.x + x;
                        r.drawTexture(*sheet->texture, &s2, view.toScreen({wx, m.area.y, wTile, m.area.h}), Color::white(), BlendMode::Alpha, m.flip);
                    }
                    break;
                }
                case K::Dial: {
                    // Raid « L'Horloger »: the Jardinier's dial over it, its hands turning at the greenhouse's tempo; 2.129: a
                    // clock of brass and glass (raid_mark_seals « dial », « hand_m », « hand_h »).
                    const float glow = m.strong ? 0.6f + 0.4f * pulse : m.progress > 0.0f ? 0.5f + 0.5f * pulse : 0.45f;
                    const float speed = std::max(1.0f, m.width);
                    // `flip`: its hands run backward (the Forgeron-fourneau rewinding its hour).
                    const float minute = clock_ * 2.4f * speed * (m.progress > 0.0f ? 2.0f : 1.0f) * (m.flip ? -1.0f : 1.0f), hour = minute / 12.0f;
                    markart::dial(r, res, sr, minute, hour, c, glow);
                    break;
                }
                case K::Clock: {
                    // Raid « L'Horloger »: the Sentinelle's great dial in her vault, telling her hour (its hands where the
                    // routine says: the minute going round the hour, the hour hand on her numeral).
                    const float glow = m.strong ? 0.6f + 0.4f * pulse : 0.4f + 0.5f * p;
                    markart::dial(r, res, sr, m.width, m.to.x, c, glow);
                    break;
                }
                case K::Hand: {
                    // Raid « L'Horloger »: a giant hand of the Sentinelle (her sheet of hands, its axis at the sprite's pivot)
                    // from its axis to its tip, `width` thick: her sweeps across the arena, her two hands joined at noon.
                    if (m.sheet.empty()) break;
                    auto& slot = markSheets_[m.sheet];
                    if (!slot) slot = g_.app.resources().animation(m.sheet);
                    if (!slot || !slot->texture) break;
                    const AnimationClip* cl = slot->clip(m.clip);
                    if (!cl) break;
                    const int fc = std::max(1, cl->frameCount());
                    const Rect src = slot->frameRect(*cl, static_cast<int>(clock_ * 8.0f) % fc);
                    const Vec2 a = view.toScreen(m.area.pos()), e = view.toScreen(m.to);
                    const Vec2 d = e - a;
                    const float len = std::max(1.0f, d.length());
                    const float px = std::clamp(slot->pivot.x, 0.0f, src.w - 1.0f), py = std::clamp(slot->pivot.y, 0.0f, src.h);
                    const float kx = len / std::max(1.0f, src.w - px), th = std::max(ui.s(6), m.width * view.scale), ky = th / std::max(1.0f, src.h);
                    const Rect dst{a.x - px * kx, a.y - py * ky, src.w * kx, src.h * ky};
                    const Vec2 piv{px * kx, py * ky};
                    const float deg = std::atan2(d.y, d.x) * 57.2957795f;
                    r.drawGlow(e, th * (m.strong ? 1.6f : 0.9f + 0.6f * p), Color{c.r, c.g, c.b, alpha(m.strong ? 170 : 70 + 90 * p)});
                    r.drawTexture(*slot->texture, &src, dst, Color{255, 255, 255, alpha(m.strong ? 255 : 190 + 65 * p)}, BlendMode::Alpha, false, false,
                                  deg, &piv);
                    break;
                }
                case K::Arrow: {
                    // Graviton's sectors turning over: its arrow (a sprite, tools/assetgen/boss_arrow.py) rising, twice.
                    const float aw = sr.w, ah = sr.h;
                    const float lift = (m.strong ? std::fmod(clock_ * 1.6f, 1.0f) : pulse * 0.3f) * ah * 0.4f;
                    const float a0 = m.strong ? 235.0f : 160.0f;
                    const float size = aw * 1.5f;
                    const Vec2 head{sr.center().x, sr.y + aw * 0.45f - lift};
                    r.drawGlow(head, aw * 0.9f, Color{c.r, c.g, c.b, alpha(a0 * 0.35f)});
                    markart::arrow(r, res, head, size, -1.5707963f, Color{255, 255, 255, alpha(a0)});
                    markart::arrow(r, res, head + Vec2{0.0f, size * 0.55f}, size * 0.8f, -1.5707963f, Color{255, 255, 255, alpha(a0 * 0.55f)});
                    break;
                }
            }
            if (!m.label.empty()) labels.push_back({&m, sr, c});
        }
        // Their labels, over every mark (a vine drawn after a knot never hides its « LIBÉREZ-LE »), measured (never wider than
        // the mark, nor the screen), placed one after the other (Hud::placeWorldLabel): moved up past another label or a name
        // over a player, slid off the HUD's panels and its titles; left out when no place is free (the HUD says the same).
        std::vector<Rect> wished;
        for (const auto& [mp, sr, c] : labels) {
            const float room = std::clamp(std::max(sr.w, ui.s(90)), ui.s(60), ui.screenW() * 0.4f);
            const float lw = std::min(textW(ui, mp->label, 12, FontFace::Bold) + ui.s(14), room);
            Rect pill{sr.center().x - lw * 0.5f, sr.y - ui.s(26), lw, ui.s(22)};
            pill.x = std::clamp(pill.x, ui.s(4), std::max(ui.s(4), ui.screenW() - lw - ui.s(4)));
            pill.y = std::max(pill.y, ui.s(4));
            wished.push_back(pill);
        }
        std::vector<Rect> panels = shownPanels();
        panels.insert(panels.end(), hud_.titleRects().begin(), hud_.titleRects().end());
        const std::vector<std::optional<Rect>> placed = markart::placeLabels(wished, hud_.teamLabelRects(), panels, ui.screenW(), ui.screenH(), ui.s(2));
        for (size_t i = 0; i < labels.size() && i < placed.size(); ++i) {
            if (!placed[i]) continue;
            const Rect& pill = *placed[i];
            const Color c = labels[i].color;
            markart::pill(r, res, pill, Color{16, 12, 30, 215}, Color{c.r, c.g, c.b, 150});
            fit(ui, labels[i].mark->label, pill.center(), 12, pill.w - ui.s(10), c, FontFace::Bold, Align::Center);
            markLabels_.push_back(pill);  // the thoughts of a test's simulated players keep off it
        }
    }

    /// 2.68 (phase 3): the camera of a gigaboss's arena (display only; every arena declared in
    /// metadata.raid.arena, the seven branches' lairs alike), fed with what threatens this player.
    void updateArenaCamera(GameWorld& w, float dt) {
        const raid::Gigaboss& gb = run_->gigaboss();
        const raid::ArenaInfo& arena = run_->rules().arena;
        raid::ArenaCamera::Frame f;
        if (arena.present && arena.rect.w > 0.0f && local_ >= 0 && local_ < w.teamSize()) {
            // 2.77.2: this player down: what they watch (their soul, or the player chosen), never their body.
            const bool down = w.member(local_).presence == GameWorld::Presence::Down;
            const int focus = down && downWatch_ >= 0 && downWatch_ < w.teamSize() ? downWatch_ : local_;
            const Player& me = w.playerAt(focus);
            f.arena = arena.rect;
            f.level = w.level().bounds;
            f.me = down && focus == local_ ? w.member(local_).soul + Vec2{0.0f, -14.0f} : me.center();
            f.meInArena = w.member(local_).presence != GameWorld::Presence::Vacant && f.arena.contains(f.me) &&
                          !(gb.present() && gb.stage() == raid::Gigaboss::Stage::Absent) &&
                          !arena_.holding();  // titan 20 / Horloger 4: its intro after the entry film

            if (const Enemy* b = gb.boss(w); b && b->alive()) f.boss = b->box;
            for (const auto& fist : gb.fists()) f.threats.push_back(fist.at);
            if (gb.routine()) gb.routine()->threats(gb, f.threats);  // 2.69 (phase 4B)
            for (int k = 0; k < static_cast<int>(gb.vents().size()); ++k)
                if (gb.jetWarning(k) || gb.jetting(k)) f.threats.push_back(gb.vents()[static_cast<size_t>(k)].area.center());
            for (int i = 0; i < w.teamSize(); ++i)
                if (i != focus && w.member(i).presence == GameWorld::Presence::Playing) f.allies.push_back(w.playerAt(i).center());
        }
        arenaCam_.update(f, dt, g_.app.renderer().width(), g_.app.renderer().height());  // 2.70: also before any UI frame
    }

    /// 2.68: the title of the arena while its whole is shown (the intro shot).
    void drawArenaIntro() {
        if (!arenaCam_.intro() || !run_->gigaboss().present()) return;
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        const float W = ui.screenW(), H = ui.screenH();
        const float bw = std::min(ui.s(640), W * 0.5f), bh = ui.s(96);
        // 2.129: never over the gigaboss's title waking at the same time (its name and its description, measured by the HUD
        // this frame), nor under a panel or a hint's bubble: where it was, else over the title, else under it, else not shown
        // (the title says it).
        std::vector<Rect> keepOff = shownPanels();
        keepOff.insert(keepOff.end(), hud_.hintRects().begin(), hud_.hintRects().end());
        const std::optional<Rect> at = raidhud::arenaIntroBox(W, H, bw, bh, ui.s(8), hud_.titleRects(), keepOff);
        if (!at) return;
        const Rect box = *at;
        const float t = arenaCam_.introProgress();
        const float alpha = std::clamp(std::min(t * 4.0f, (1.0f - t) * 4.0f), 0.0f, 1.0f);
        art.panel(box, ui.s(14), Color{20, 8, 6, static_cast<uint8_t>(200 * alpha)});
        const std::string name = run_->gigaboss().rules()->name;
        fit(ui, name, {box.center().x, box.y + ui.s(36)}, 34, box.w - ui.s(40), kGold.withAlphaF(alpha), FontFace::Title, Align::Center, true);
        fit(ui, "Gigaboss · l'arène entière, puis votre vue de combat", {box.center().x, box.y + ui.s(74)}, 15, box.w - ui.s(40),
            kText.withAlphaF(alpha), FontFace::Body, Align::Center);
    }

    // ------------------------------------------------------------- 2.74 (phase 6): the Cœur d'Asterion

    /// « 63,2 % » from ten-thousandths.
    static std::string heartPct(int units) {
        units = std::clamp(units, 0, raid::kHeartUnits);
        return std::to_string(units / 100) + "," + std::to_string((units % 100) / 10) + " %";
    }

    /// Its shared health (RaidHudElement::Heart): what is left for every group, this group's part, the
    /// others', its phase, the parts of the titan fallen.
    raidhud::HeartBar heartBarData(const raid::AsterionHeartRoutine& hr) const {
        raidhud::HeartBar b;
        const bool won = run_->heartWon();
        const int left = won ? 0 : hr.remaining();
        const float units = static_cast<float>(raid::kHeartUnits);
        b.left = static_cast<float>(left) / units;
        b.own = static_cast<float>(hr.own()) / units;
        b.others = static_cast<float>(hr.others()) / units;
        b.fallen = won;
        b.phase = won ? "TOMBÉ" : "phase " + std::to_string(std::clamp(run_->gigaboss().phase(), 1, 4)) + " / 4";
        b.title = "CŒUR D'ASTERION · " + heartPct(left) + " · vie partagée par tous les groupes";
        int fallen = 0;
        for (int p = 0; p < raid::AsterionHeartRoutine::PartCount; ++p) fallen += hr.down(p) ? 1 : 0;
        b.sub = "votre groupe " + heartPct(hr.own()) + " · les autres groupes " + heartPct(hr.others()) + " · parties du titan tombées " +
                std::to_string(fallen) + " / 7" + (hr.relics() > 0 ? " · reliques " + std::to_string(hr.relics()) : std::string());
        return b;
    }

    /// Its briefing at its arena's door (RaidHudElement::HeartEffects, before it wakes): what each part
    /// of the titan, fallen or standing, does to it.
    static std::vector<raidhud::Line> heartEffectLines(const raid::AsterionHeartRoutine& hr) {
        static const char* kStanding[] = {"ses lances stellaires suivent chaque joueur", "ses balayages traversent les étages", "sa pluie de magma tombe",
                                          "une cage d'os le garde dès sa 1re phase", "ses engeances viennent en renfort", "ses pièges de gravité s'ouvrent",
                                          "ses charges stellaires sont rapides"};
        static const char* kNames[] = {"Crâne", "Bras gauche", "Bras droit", "Torse", "Abdomen", "Jambe gauche", "Jambe droite"};
        std::vector<raidhud::Line> lines;
        for (int p = 0; p < raid::AsterionHeartRoutine::PartCount; ++p) {
            if (hr.down(p)) lines.push_back({"◆", raid::AsterionHeartRoutine::partEffect(p), kGreen});
            else lines.push_back({"!", std::string(kNames[p]) + " debout : " + kStanding[p], kOrange});
        }
        return lines;
    }

    /// 2.68: arrows on the border toward what the view does not show: the boss (its weak points when
    /// bare), the allies (their colours); 2.72: the enemies already met and the ambush's, exactly as
    /// the solo levels draw them (EnemyArrowsDraw). Kept off the HUD; the raid layout's toggle.
    void drawArrows(GameWorld& w, const WorldView& view) {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        const float W = ui.screenW(), H = ui.screenH();
        const Rect screen{0.0f, 0.0f, W, H};
        // Who is on screen is noted whatever the setting (turned on again, the arrows know them).
        // 2.192: none towards an enemy or a teammate too far (Paramètres › Jeu: that many screens around the view).
        const GameplaySettings& gs = g_.settings.gameplay;
        const std::vector<Rect> enemyReach{EnemyArrows::around(screen, gs.enemyArrowReach)};
        const Rect teamReach = EnemyArrows::around(screen, gs.teamArrowReach);
        const EnemyArrows::Targets away = EnemyArrows::targets(w, view, screen, metEnemies_, gs.enemyArrowReach > 0 ? &enemyReach : nullptr);
        arrowRects_.clear();
        if (!g_.settings.gameplay.raidHud.arrows || bigMap_ || arenaCam_.intro()) return;
        const EnemyArrows::Look usual = EnemyArrows::look(false), fight = EnemyArrows::look(true);
        auto tex = g_.app.resources().texture(usual.texture);
        auto ambushTex = g_.app.resources().texture(fight.texture);
        if (!tex || !ambushTex) return;
        EnemyArrows::Layout l = EnemyArrows::standardLayout(ui, screen, std::max<size_t>({away.usual.size(), away.ambush.size(), 8}));
        l.keepOut = hudRects_;
        for (const Rect& r : hud_.teamLabelRects()) l.keepOut.push_back(r);  // never over a name over a player
        for (const Rect& r : hud_.titleRects()) l.keepOut.push_back(r);      // nor over a title
        // 2.131: nor over a pill written over the world (« Embuscade à vaincre d'abord », a plate's count, a door's ambushes,
        // raid 2's missions): a pack's « ×2 » covered the start of the ambush's.
        l.keepOut.insert(l.keepOut.end(), switchPills_.begin(), switchPills_.end());
        if (branch_->horloger()) l.keepOut.insert(l.keepOut.end(), horlogerview::drawn().begin(), horlogerview::drawn().end());
        auto draw = [&](const std::vector<Rect>& targets, const Texture& arrow, Color tint) {
            if (targets.empty()) return;
            const float fs = std::max(22.0f, 13.0f / ui.s(1.0f));
            for (const EnemyArrows::Arrow& a : EnemyArrows::layout(l, targets)) {
                ui.r().drawTexture(arrow, nullptr, a.box, tint, BlendMode::Alpha, false, false, a.angle * 57.29578f);
                if (a.count > 1) {
                    const std::string n = "×" + std::to_string(a.count);
                    art.panel(a.badge, a.badge.h * 0.5f, Color{8, 12, 26, 220});
                    ui.label(n, a.badge.center(), ui.fitFont(n, FontFace::Bold, fs, a.badge.w - ui.s(10), 0.6f), tint, Align::Center, FontFace::Bold,
                             VAlign::Middle);
                }
                l.keepOut.push_back(a.area);
                arrowRects_.push_back(a.area);
                if (a.count > 1) arrowRects_.push_back(a.badge);
            }
        };
        const auto off = [&](const Rect& r) { return !view.toScreen(r).intersects(screen); };
        // The boss, or its weak points while they are bare.
        const raid::Gigaboss& gb = run_->gigaboss();
        std::vector<Rect> bossT;
        // 2.69: its weak points by their uids (several kinds: Skullmaw's eyes and crystal), and what
        // its routine wants found (plates, claws, a stomach).
        std::vector<uint32_t> wanted;
        if (gb.stage() == raid::Gigaboss::Stage::Exposed) wanted = gb.weakUids();
        if (gb.routine()) gb.routine()->targets(wanted);
        bool any = false;
        for (uint32_t u : wanted)
            if (const Enemy* e = u ? w.findEnemy(u) : nullptr; e && e->alive()) {
                any = true;
                if (off(e->box)) bossT.push_back(view.toScreen(e->box));
            }
        if (!any)
            if (const Enemy* b = gb.boss(w); b && b->alive() && off(b->box)) bossT.push_back(view.toScreen(b->box));
        draw(bossT, *tex, kGold);
        // The allies, each in their colour; 2.77: the soul of an ally down, where to revive them (pulsing); 2.77.2: this
        // player down, their own soul too. 2.131: the teammates' own arrows (TeamArrows: textured, their name and distance
        // beside them, the ghostly one with the revival's cross toward a soul), as in a co-op level.
        if (g_.settings.gameplay.teamArrows) {
            const int self = (spec_.on || (sim_ && local_ < 0)) && watchSeat_ >= 0 ? watchSeat_ : local_;
            const Hud::TeamInfo& team = hud_.team();
            TeamArrows::draw(ui, g_.app.resources(), l,
                             TeamArrows::gather(w, view, screen, self, team.names, team.colors, gs.teamArrowReach > 0 ? &teamReach : nullptr), w.time(),
                             &arrowRects_);
            for (size_t k = 0; k < arrowRects_.size(); ++k) l.keepOut.push_back(arrowRects_[k]);
        }
        // The enemies: the ambush's first (violet), then those already met (amber), as in solo.
        EnemyArrows::draw(ui, g_.app.resources(), l, away, &arrowRects_);  // raid 2: the bubbles keep off them too
    }

    /// 2.68 (phase 3): the zone's co-op plates over the world (gold until done) and the players each
    /// needs (metadata.raid.coop, the same plates as the objectives); 2.129: a plate glowing along its floor and a
    /// textured capsule (ui/screens/RaidMarkArt.h), no flat band.
    void drawSwitches(GameWorld& w, const WorldView& view) {
        UIContext& ui = g_.ui;
        Renderer& r = ui.r();
        ResourceManager& res = g_.app.resources();
        switchPills_.clear();
        for (size_t k = 0; k < run_->rules().coops.size(); ++k) {
            const raid::RaidRun::CoopView v = run_->coop(k);
            const Rect sr = view.toScreen(run_->rules().coops[k].rect);
            const float ph = std::max(ui.s(4), std::min(sr.h * 0.25f, ui.s(10)));
            // La Forge: a vanne's plate is its own texture (H13, the pressure plate under it): no second plate over it.
            if (v.needEchoes == 0)
                markart::plate(r, res, {sr.x, sr.bottom() - ph * 2.0f, sr.w, ph * 2.0f}, v.done ? Color{124, 240, 168, 220} : Color{255, 210, 122, 210}, clock_);
            if (v.done || v.need <= 0) continue;
            // 2.81.2: an ambush before it still to beat: it says so (measured, kept on the screen) instead of its count.
            const raidhud::Pill pl = raidhud::coopPill(ui, sr, v.on + std::min(v.echoes, v.needEchoes), v.need + v.needEchoes, v.ambushLeft, v.ambushTotal, ui.screenW());
            const Color ink = v.ambush ? kViolet : v.on >= v.need && v.echoes >= v.needEchoes ? kGreen : kGold;
            markart::pill(r, res, pl.box, Color{16, 22, 46, 220}, ink.withAlpha(140));
            fit(ui, pl.text, pl.box.center(), pl.font, pl.box.w - ui.s(10), ink, FontFace::Bold, Align::Center,
                !v.ambush /* the count as it is; the sentence translated, as it was measured */);
            switchPills_.push_back(pl.box);  // 2.131: the arrows keep off it
        }
        // Titan 12: a shut ambush gate says, over each of its doors, how many ambushes before it are still to beat (red: locked).
        for (size_t k = 0; k < run_->rules().gates.size(); ++k) {
            const raid::Branch::AmbushCount c = run_->gate(k);
            if (c.left <= 0) continue;
            for (const std::string& id : run_->rules().gates[k].doors) {
                const auto* d = dynamic_cast<const DoorEntity*>(w.entity(id));
                if (!d || d->isOpen()) continue;
                const Rect sr = view.toScreen(d->box);
                if (sr.right() < 0.0f || sr.x > ui.screenW() || sr.bottom() < 0.0f || sr.y > ui.screenH()) continue;
                const raidhud::Pill pl = raidhud::ambushPill(ui, sr, c.left, c.total, ui.screenW());
                markart::pill(r, res, pl.box, Color{46, 14, 20, 225}, kDanger.withAlpha(140));
                fit(ui, pl.text, pl.box.center(), pl.font, pl.box.w - ui.s(10), kDanger, FontFace::Bold, Align::Center, false);
                switchPills_.push_back(pl.box);
            }
        }
    }

    /// This player's contributions (the same numbers every computer counts); empty without any.
    std::string contributionText() {
        const raid::Contribution* me = nullptr;
        for (const raid::Contribution& c : run_->contributions().records())
            if (c.seat == local_) me = &c;  // the latest record of this seat
        if (!me) return {};
        std::string t = "Dégâts " + std::to_string(me->damage / 10) + " · Mécanismes " + std::to_string(me->vents) + " · Sauvetages " +
                        std::to_string(me->rescues) + " · Dégâts évités " + std::to_string(me->avoided / 10);
        if (me->weakPoints > 0) t += " · Points faibles " + std::to_string(me->weakPoints);
        return t;
    }

    /// The gigaboss's lines of the objectives (its stage, the vents, the weak points, the allies down).
    void gigabossLines(GameWorld& w, std::vector<std::string>& marks, std::vector<std::string>& texts, std::vector<Color>& colors) {
        const raid::Gigaboss& gb = run_->gigaboss();
        if (!gb.present()) return;
        using S = raid::Gigaboss::Stage;
        const std::string name = gb.rules()->name;
        const int total = static_cast<int>(gb.vents().size());
        auto add = [&](std::string m, std::string t, Color c) {
            marks.push_back(std::move(m));
            texts.push_back(std::move(t));
            colors.push_back(c);
        };
        if (const raid::GigabossRoutine* rt = gb.routine();
            rt && (gb.stage() == S::Fight || gb.stage() == S::Carapace || gb.stage() == S::Exposed)) {
            // 2.69 (phase 4B): Voidworm, Graviton, Titanus: their routine's own lines.
            std::vector<raid::BossLine> own;
            rt->lines(w, gb, own);
            if (own.size() > 4) own.resize(4);  // the most pressing first: the panel stays short (the alerts below it)
            for (raid::BossLine& l : own) add(std::move(l.mark), std::move(l.text), l.color);
        } else
        switch (gb.stage()) {
            case S::Absent: add("OK", name + " est déjà tombé : " + gb.rules()->goneText + ".", kGreen); break;
            case S::Waiting: add("→", "Entrez dans l'arène : " + name + " se réveille.", Color{255, 176, 74, 255}); break;
            case S::Fight:
                add("→", "Vaincre " + name + " · phase " + std::to_string(std::max(1, gb.phase())) + " / 3 : esquivez ses coups annoncés.", Color{255, 176, 74, 255});
                break;
            case S::Carapace:
                add(std::to_string(gb.ventsClosed()) + " / " + std::to_string(total),
                    "Fermer les évents de la main (tenir " + std::to_string(static_cast<int>(std::lround(gb.rules()->hold))) + " s chacun) : la carapace tombe quand les " +
                        std::to_string(total) + " sont fermés ensemble.",
                    kGold);
                break;
            case S::Exposed:
                add(std::to_string(static_cast<int>(std::ceil(gb.exposedLeft()))) + " s",
                    "Frapper le point faible : la carapace est brisée · points faibles " + std::to_string(gb.weakTotal() - gb.weakLeft()) + " / " +
                        std::to_string(gb.weakTotal()),
                    kGreen);
                break;
            case S::Fallen: add("OK", name + " est vaincu !", kGreen); break;
        }
        for (int i = 0; i < w.teamSize(); ++i)
            if (w.member(i).presence == GameWorld::Presence::Down) {
                add("+", "Relever " + seatName(i) + " (Interagir maintenu " + std::to_string(static_cast<int>(GameWorld::kReviveSeconds)) +
                             " s près de son âme) · réanimations illimitées · si tout le groupe tombe, il est éliminé",
                    Color{255, 138, 138, 255});
                break;
            }
    }

    /// 2.75.1: the whole group down at this step (every computer of the instance): eliminated from the zone.
    /// 2.75.5: a notification (the spectator's band says the rest), never a card.
    void groupWiped() {
        notify("GROUPE ÉLIMINÉ",
               "Tout le groupe est à terre : vous regardez jusqu'à la fin du raid. Un groupe qui a fini son boss reprendra votre place, tout tel que vous l'avez laissé.",
               kDanger,
               raidmenu::Section::Group, "sounds/player_death.wav");
        branchAt_ = clock_;  // the branch's map again now (« zone à reprendre »)
    }

    /// 2.75: a zone finished while the instance was in it (the same step on every computer), with its
    /// sound; 2.75.5: a short notification (its « Tableau des contributions » in the raid's menu), which
    /// takes no key: the players keep the controls, over the void too.
    void zoneDone(int zone) {
        if (run_->finishes().empty()) return;
        const raid::ZoneFinish& f = run_->finishes().back();
        const raid::ZoneInfo* z = branch_->zone(zone);
        notify("ZONE TERMINÉE · " + std::string(z ? z->name : "?"),
               f.byUs ? std::string("Par votre groupe : son tableau des contributions est dans la pause, menu du raid.")
                      : std::string("Par un autre groupe (état validé par le serveur) : son tableau est dans la pause, menu du raid."),
               kGreen, raidmenu::Section::Zones, "sounds/boss_phase_clear.wav", true);
    }

    /// 2.75.5: a notification (its sound, the journal with its time in the raid). 2.142.2: `elsewhere` (what happens off this
    /// player's screen: another zone, another group): in the journal only, without its sound.
    void notify(std::string title, std::string text, Color c, raidmenu::Section section, const char* sound, bool table = false, bool elsewhere = false) {
        raidmenu::Notice n;
        n.title = std::move(title);
        n.text = std::move(text);
        n.color = c;
        n.section = section;
        n.table = table;
        n.raidSeconds = run_ ? static_cast<float>(run_->tick()) / static_cast<float>(kSimHz) : 0.0f;
        if (elsewhere) {
            overlay_.notices.record(std::move(n));
            return;
        }
        overlay_.notices.push(std::move(n));
        // 2.143: an asset path (« sounds/checkpoint.wav »), found where every sound is (ResourceManager::soundPath):
        // handed as it was to the mixer, it was never found (« Cannot load audio sounds/boss_phase_clear.wav »).
        if (sound) g_.app.resources().playSound(sound, 0.85f);
    }

    /// 2.75.5: the gigaboss of the zone fell (a part of the titan): a notification; « Résultats du raid »
    /// waits in the menu's « Titan » (2.68: it was a card that took the keys).
    void gigabossFell() {
        const std::string name = run_->gigaboss().rules() ? run_->gigaboss().rules()->name : "Le gigaboss";
        const bool heart = run_->heartBranch();
        const std::string fell = run_->gigaboss().rules() ? run_->gigaboss().rules()->fallText : std::string();
        fallSeen_ = !test_;
        // 2.74 (phase 6): the Cœur d'Asterion falls here once its shared health is gone; the victory is the
        // server's (every group's damage summed): the menu's « Titan » says so (2.68: the card did).
        fallMore_ = test_ ? std::string()
                    : !heart ? std::string("Les résultats comptent dès que la majorité de votre instance les a confirmés au serveur.")
                    : run_->heartWon() ? std::string("Victoire validée par le serveur pour tous les clans : vos récompenses vous attendent dans CLANS › RAIDS.")
                                       : std::string("La victoire est validée quand le serveur a reçu de tous les groupes de quoi éteindre sa vie partagée : patientez.");
        notify(heart ? (run_->heartWon() ? std::string("ASTERION EST TOMBÉ") : std::string("LE CŒUR D'ASTERION CÈDE")) : name + " EST VAINCU",
               fell.empty() ? (test_ ? std::string("Test : rien n'est compté.") : std::string("Résultats du raid : pause, menu du raid, section Titan."))
                            : fell + (test_ ? "" : " · Résultats du raid : pause, menu du raid, section Titan."),
               kGold, raidmenu::Section::Titan, "sounds/medal.wav");
    }

    /// 2.75.5: what changed in the branch at this step, told once: another zone finished (validated), a
    /// link of the titan on here. What was so when this game came is not news (`tell`: in play).
    void watchBranch(bool tell) {
        uint32_t links = 0;
        for (const raid::EffectInfo& e : branch_->effects)
            if (raid::Branch::on(run_->mask(), e)) links |= 1u << e.bit;
        const uint32_t zones = run_->zonesFinished();
        if (watchedRun_ != run_) {
            watchedRun_ = run_;
            seenZones_ = zones;
            seenLinks_ = links;
            return;
        }
        if (tell) {
            for (const raid::ZoneInfo& z : branch_->zones)
                if (z.id > 0 && z.id < 32 && z.id != run_->zone() && ((zones & ~seenZones_) >> z.id) & 1u)
                    notify("BRANCHE · Zone terminée : " + z.name, "Validée par le serveur pour toute la branche.", kGreen, raidmenu::Section::Zones,
                           "sounds/checkpoint.wav", false, true);  // 2.142.2: another zone (the journal only)
            for (const raid::EffectInfo& e : branch_->effects)
                if (raid::Branch::on(links & ~seenLinks_, e))  // 2.142.2: on the screen when it acts in this zone, else the journal
                    notify("TITAN", e.label, kViolet, raidmenu::Section::Titan, "sounds/portal.wav", false, !e.inZone(run_->zone()));
        }
        seenZones_ = zones;
        seenLinks_ = links;
    }

    /// 2.75.5: where the menu opens: on the notification shown, else where the player left it.
    raidmenu::Section menuSectionNow() const { return overlay_.notices.latestSection(); }

    // ------------------------------------------------------------------ 2.95: the raid's chat

    /// The name of a chat's key as the device in use names it (« T », « Partage »), "" when it has none.
    std::string chatKeyName(Action a) {
        InputManager& in = g_.app.input();
        if (in.lastDevice() == InputDevice::Gamepad) {
            const PadBinding p = in.bindings().padOf(a);
            if (p.kind != PadBinding::Kind::None) return padBindingName(p, in.gamepadStyle());
        }
        return actionKey(in, a);
    }

    /// A local test or simulation (no relay): nothing of the chat leaves this computer.
    bool chatLocal() const { return test_ && !relay_.on; }

    /// Where this player is, for who may write where (raidchat::access).
    raidchat::Where chatWhere() const {
        raidchat::Where w;
        w.local = chatLocal();
        w.relayed = !w.local;
        w.connected = link_ && link_->connected() && !reconnect_.active() && !fresh_;
        w.serverChat = link_ && link_->chatSupported();
        // 2.75: a spectator watching another group of the branch: that group's « Groupe » is not theirs.
        w.watchingOther = !test_ && !ownInstance_.empty() && ownInstance_ != entry_.instanceId;
        w.eliminated = groupOut();
        return w;
    }

    /// The chat was opened (its key, the menu, its button): the menu, the large map and the wheel give way; a local
    /// test says once that nothing leaves this computer.
    void openedChat() {
        overlay_.menu.close();
        bigMap_ = false;
        wheel_.open = false;
        if (chatLocal() && !chatLocalSaid_) {
            chatLocalSaid_ = true;
            chat_.notice(raidchat::Channel::Group, "TEST LOCAL — rien n'est envoyé : vos messages et les pensées des joueurs simulés restent sur cet ordinateur.",
                         clock_);
        }
    }

    /// The lines the relay gave (never trusted: cleaned again, bounded), and « pour le moment » the thoughts of the
    /// simulated players shown (a test: each computer computes the same; never sent).
    void pollChat() {
        if (link_)
            for (coopnet::ChatLineMsg& m : link_->takeChat()) {
                raidchat::Line l;
                l.channel = m.channel == 1 ? raidchat::Channel::Raid : raidchat::Channel::Group;
                l.kind = (m.flags & coopnet::kChatNotice) ? raidchat::Kind::Server : raidchat::Kind::Player;
                l.playerId = m.account.substr(0, 36);
                l.name = raidchat::clean(m.name).substr(0, 64);
                l.label = raidchat::clean(m.label).substr(0, 64);
                l.text = raidchat::clean(m.text);
                l.at = m.at;
                l.mine = !l.playerId.empty() && l.playerId == g_.online.playerId();
                l.clock = clock_;
                if (l.text.empty()) continue;
                if (m.flags & coopnet::kChatHistory) chat_.log.pushHistory(std::move(l));
                else chat_.log.push(std::move(l));
            }
        feedAiThoughts();
    }

    void feedAiThoughts() {
        const raid::TestSession* ts = test_ && run_ && !catching_ ? shownSession() : nullptr;
        if (ts != aiSession_) {  // another group shown (the full raid), or none: its simulated players afresh
            chat_.ai.reset();
            aiSession_ = ts;
        }
        // The thoughts follow the setting of the bubbles (V, the wheel, Paramètres › HUD › « Raids »).
        if (!ts || !g_.settings.gameplay.raidHud.thoughts) return;
        std::vector<raidchat::Thought> now;
        const uint32_t seats = ts->bots().seats();
        for (int i = 0; i < raid::kMaxInstancePlayers && i < 32; ++i) {
            if (!((seats >> i) & 1u)) continue;
            const raid::bots::Thought& t = ts->bots().thought(i);
            now.push_back({i, seatName(i), raid::bots::roleName(t.role), t.intent});
        }
        for (const raidchat::Thought& t : chat_.ai.update(clock_, now)) chat_.aiLine(t, clock_);
    }

    raidchatui::Look chatLook() {
        raidchatui::Look look;
        InputManager& in = g_.app.input();
        look.openKey = chatKeyName(Action::ChatOpen);
        if (in.lastDevice() == InputDevice::Gamepad) {
            const GamepadStyle st = in.gamepadStyle();
            const std::string a = padBindingName(PadBinding::button(SDL_GAMEPAD_BUTTON_SOUTH), st);
            const std::string b = padBindingName(PadBinding::button(SDL_GAMEPAD_BUTTON_EAST), st);
            const std::string lb = padBindingName(PadBinding::button(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER), st);
            const std::string rb = padBindingName(PadBinding::button(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER), st);
            look.hints = a + " : envoyer · " + lb + " / " + rb + " : canal · " + b + " : fermer · stick droit : défiler";
        } else {
            const std::string chan = actionKey(in, Action::ChatChannel);
            look.hints = chan.empty() ? std::string("Entrée : envoyer · Échap : fermer · /g, /r : canal")
                                      : "Entrée : envoyer · " + chan + " : canal · Échap : fermer · /g, /r";
        }
        if (chatLocal()) look.header = "TEST LOCAL — rien n'est envoyé";
        look.nameColor = [this](const raidchat::Line& l) {
            if (l.mine) return kMe;
            if (l.kind == raidchat::Kind::Ai && l.seat >= 0) return seatColor(l.seat, local_);
            return kSky;
        };
        return look;
    }

    /// The chat at its place of the raids' HUD (closed: its recent lines; open: its history and its field), and
    /// what the player sent this frame.
    void drawChat() {
        UIContext& ui = g_.ui;
        const RaidHudLayout& l = g_.settings.gameplay.raidHud;
        const bool shown = l[RaidHudElement::Chat].visible;
        if (!shown && !chat_.open) {
            chatView_.pill = {};
            return;
        }
        const Rect r = raidhud::area(ui, l, RaidHudElement::Chat, hudAreas_);
        const raidchatui::Sent sent = raidchatui::draw(ui, chat_, chatView_, r, raidhud::scaleOf(l, RaidHudElement::Chat), l.chat, chatLook(), clock_, shown);
        hudRects_.push_back(r);
        if (chat_.open && !overlay_.chatOpen) openedChat();  // opened by its button (the mouse)
        if (sent.any) submitChat(sent);
        overlay_.chatOpen = chat_.open;
    }

    /// The field (or a quick message) sent: « /g », « /r », who may write where, the pace; carried by the relay (it
    /// comes back to everyone concerned, this computer included), or shown here in a local test.
    void submitChat(const raidchatui::Sent& sent) {
        const auto send = [this](raidchat::Channel c, const std::string& t) {
            if (link_) link_->sendChat(static_cast<uint8_t>(c), t);
        };
        const std::string me = g_.online.username().empty() ? i18n::tr("Vous") : g_.online.username();  // a local test without an account
        using R = raidchat::Chat::Result;
        const R res = chat_.submit(sent.text, chatWhere(), clock_, send, me, g_.online.playerId());
        if (res == R::Sent || res == R::Shown || (res == R::Empty && !sent.quick)) {
            if (!sent.quick) chat_.draft.clear();
            chat_.open = false;  // as in Minecraft: Entrée sends and closes
            g_.ui.stopEditing();
        } else if (res == R::Switched) {
            chat_.draft.clear();
            chatView_.focusPending = raidchatui::View::Focus::Field;
        } else if (!sent.quick) {
            chatView_.focusPending = raidchatui::View::Focus::Field;  // refused or too fast: the draft stays, to send again
        }
        chatView_.follow = true;
    }

    /// 2.75.5: the notifications (RaidHudElement::Notices), never under a card, the large map, the menu or a big
    /// message of the level (they wait their turn: their time starts when they are drawn). §42: no menu button.
    void drawNoticesHud(GameWorld& w) {
        UIContext& ui = g_.ui;
        noticesArea_ = {};
        noticesShown_ = false;
        bool bigMessage = false;
        for (const WorldMessage& m : w.messages()) bigMessage = bigMessage || (m.style != WorldMessage::Style::Hint && m.age < m.duration && w.shownHere(m));
        if (paused_ || ended_ || bigMap_ || overlay_.menu.isOpen() || reconnect_.active() || bigMessage || g_.app.topScene() != this) return;
        const RaidHudLayout& l = g_.settings.gameplay.raidHud;
        Rect r = raidhud::area(ui, l, RaidHudElement::Notices, hudAreas_);
        // 2.77.2: under the banner of this player down / of the group wiped when they meet, never over it.
        if (!bannerLayout_.panel.empty()) r = downed::below(r, bannerLayout_.panel, ui.s(10), hudTaken());
        if (!passageLayout_.panel.empty()) r = downed::below(r, passageLayout_.panel, ui.s(10), hudTaken());  // 2.80
        std::vector<const raidmenu::Notice*> list;
        std::vector<float> alpha;
        if (!arenaCam_.intro())  // the arena's title over the middle: they wait
            for (const raidmenu::Notice* n : overlay_.notices.front()) {
                list.push_back(n);
                alpha.push_back(raidmenu::Notices::alpha(*n, clock_));
            }
        size_t drawn = 0;
        raidmenu::drawNotices(ui, r, raidhud::scaleOf(l, RaidHudElement::Notices), list, alpha, sim_ != nullptr, &drawn);
        overlay_.notices.drawn(drawn, clock_);
        hudRects_.push_back(r);
        noticesArea_ = r;
        noticesShown_ = drawn > 0;
    }

    /// 2.75.5: the raid's menu over the combat (opened by the player; the game goes on under it).
    void drawMenu(GameWorld& w) {
        // 2.78: the table open over the menu takes the whole screen (the menu's buttons under it never answer).
        const raidmenu::MenuAction act = contribOpen_ ? raidmenu::MenuAction{} : raidmenu::drawMenu(g_.ui, overlay_.menu, menuData(w));
        if (act.close) overlay_.menu.close();
        if (act.chat && !contribOpen_) {
            // 2.95: « Chat du raid » from the menu's « Groupe » (a gamepad without Partage: A there).
            overlay_.menu.close();
            chat_.open = true;
            chatView_.focusPending = g_.app.input().lastDevice() == InputDevice::Gamepad ? raidchatui::View::Focus::Quick : raidchatui::View::Focus::Field;
            openedChat();
            overlay_.chatOpen = true;
        }
        if (act.table && !contribOpen_) {
            contribOpen_ = true;
            contribView_ = contrib::View{};
            contribView_.choose(ownPart());  // 2.79: this instance's part of the titan
        }
        if (contribOpen_ && overlay_.menu.isOpen()) {
            // 2.78: the full table over the menu (the game goes on: this player's inputs stay neutral).
            const float m = g_.ui.s(24);
            if (contrib::draw(g_, contribFigure_, {m, m, g_.ui.screenW() - m * 2, g_.ui.screenH() - m * 2}, contribModel(), contribView_)) contribOpen_ = false;
        }
        if (act.results && !test_ && !entry_.eventId.empty()) {
            overlay_.menu.close();
            g_.app.pushScene(makeRaidResults(g_, entry_.eventId));  // its own choice, as from the pause
        }
    }

    /// 2.78: a line of the « Tableau des contributions » from the simulation's numbers.
    contrib::Row contribRow(const raid::ZoneContribution& c, const std::vector<raid::ZoneContribution>& all) const {
        contrib::Row row;
        bool later = false;  // a newer holder of the same seat: this row is a player who left
        for (const raid::ZoneContribution& o : all) later = later || (o.seat == c.seat && o.from > c.from);
        row.name = later ? "Joueur parti (place " + std::to_string(c.seat + 1) + ")" : seatName(c.seat);
        row.color = seatColor(c.seat, local_);
        row.me = !later && c.seat == local_;
        row.bossTenths = c.bossDamage;
        row.miniTenths = c.miniDamage;
        row.damageTenths = c.damage;
        row.support = c.support;
        row.mechanisms = c.mechanisms;
        row.objectives = c.objectives;
        row.deaths = c.deaths;
        row.revives = c.revives;
        row.revived = c.revived;
        row.v2 = c.v2;
        // Raid 2: the missions this seat took part in (the simulation's log: the same on every computer).
        if (!later && branch_ && branch_->horloger() && run_)
            for (const raid::RaidRun::MissionLog& l : run_->missionLog())
                if ((l.helpers >> c.seat) & 1u && l.index >= 0 && l.index < static_cast<int>(branch_->objectives.size())) {
                    const std::string& label = branch_->objectives[static_cast<size_t>(l.index)].label;
                    row.missions.push_back(label.substr(0, label.find(" (")));
                }
        return row;
    }

    /// 2.78: the « Tableau des contributions »: each zone finished while a player of the instance was in it
    /// (the newest first), and the whole raid (every zone of the instance added up).
    contrib::Model contribModel() const {
        contrib::Model m;
        m.legend = test_ ? "Test local : chiffres comptés par la simulation, rien n'est envoyé au serveur."
                         : "Chiffres comptés par la simulation (les mêmes sur tous les jeux du groupe), validés par la majorité.";
        m.tooltipNote = test_ ? "Compté par la simulation (test local)." : "Compté par la simulation, validé par la majorité du groupe.";
        if (!run_) return m;
        const auto& list = run_->finishes();
        for (auto it = list.rbegin(); it != list.rend(); ++it) {
            contrib::Table t;
            const raid::ZoneInfo* z = branch_->zone(it->zone);
            t.title = "Zone " + std::to_string(it->zone) + " · " + (z ? z->name : std::string("?"));
            t.sub = std::string(it->byUs ? "terminée par votre groupe" : "terminée par un autre groupe") + " · " +
                    raidClock().at(static_cast<float>(it->tick) / static_cast<float>(kSimHz));
            for (const raid::ZoneContribution& c : it->rows) t.rows.push_back(contribRow(c, it->rows));
            m.zones.push_back(std::move(t));
        }
        const std::vector<raid::ZoneContribution> all = run_->contributions().raidTable();
        m.raid.title = "Raid entier · " + std::string(branch_->name);
        m.raid.sub = "toutes les zones de votre instance, additionnées";
        m.raid.sections.push_back((entry_.group > 0 ? "Groupe " + std::to_string(entry_.group) + " · " : std::string()) + branch_->name + " · votre instance");
        for (const raid::ZoneContribution& c : all) {
            m.raid.rows.push_back(contribRow(c, all));
            m.raid.rows.back().section = 0;
        }
        // 2.79: the titan: this instance's part holds its numbers; the other groups' are only in « Résultats du raid »,
        // once the server validated them (never shown here before). Raid 2 (L'Horloger) has no titan: its tables alone.
        m.parts = branch_->horloger() ? std::vector<contrib::Part>{} : contrib::titanParts();
        bool fallen = false;
        for (const raid::ObjectiveInfo& o : branch_->objectives) fallen = fallen || (o.role == "gigaboss" && raid::Branch::done(run_->validated(), o.index));
        for (contrib::Part& p : m.parts) {
            if (p.id != branch_->part) {
                p.open = false;
                p.state = asterion::State::Unknown;
                p.closed = "les chiffres des autres groupes : Résultats du raid, une fois validés par le serveur";
                continue;
            }
            p.fallen = branch_->part == raid::kHeartPart ? run_->heartWon() : fallen;
            p.state = p.fallen ? asterion::State::Destroyed : asterion::State::Attacked;
            // 2.86: its gigaboss's bar (the heart's: its shared health, the other instances' validated parts in it):
            // this instance's simulation, in its lair only.
            if (!p.fallen) contrib::lairBoss(*run_, p.health, p.phase);
            if (entry_.group > 0) p.groups.push_back(entry_.group);
            p.mine = !spec_.on;  // 2.95: « Vous » on the part this player is in (not a spectator)
            p.whole = m.raid;
            // Its zones' tabs: each finished zone's table (the simulation's, agreed by the group), the zone where it is.
            int number = 0;
            for (const raid::ZoneInfo& z : branch_->zones) {
                contrib::ZoneTab tab;
                tab.name = z.boss && !branch_->gigaboss.empty() ? "Antre · " + branch_->gigaboss : std::to_string(++number) + ". " + z.name;
                const bool finished = raid::zoneFinished(*branch_, z.id, run_->validated());
                int total = 0, done = 0;
                for (const raid::ObjectiveInfo& o : branch_->objectives)
                    if (o.zone == z.id && !o.optional) {
                        ++total;
                        done += raid::Branch::done(run_->validated(), o.index) ? 1 : 0;
                    }
                tab.progress = finished ? 1.0f : total > 0 ? static_cast<float>(done) / static_cast<float>(total) : 0.0f;
                const auto& list = run_->finishes();
                for (auto it = list.rbegin(); it != list.rend() && tab.table < 0; ++it)
                    if (it->zone == z.id) {
                        contrib::Table t;
                        t.title = p.name + " · " + tab.name;
                        t.sub = std::string(it->byUs ? "terminée par votre groupe" : "terminée par un autre groupe") + " · " +
                                raidClock().at(static_cast<float>(it->tick) / static_cast<float>(kSimHz));
                        for (const raid::ZoneContribution& c : it->rows) t.rows.push_back(contribRow(c, it->rows));
                        tab.table = static_cast<int>(p.zones.size());
                        p.zones.push_back(std::move(t));
                    }
                tab.reached = finished || tab.table >= 0 || z.id == run_->zone();
                p.tabs.push_back(tab);
            }
            for (contrib::Row& r : p.whole.rows)
                for (const contrib::ZoneTab& tab : p.tabs)
                    if (tab.table >= 0)
                        for (const contrib::Row& zr : p.zones[static_cast<size_t>(tab.table)].rows)
                            if (zr.name == r.name) r.zoneDamage.push_back({tab.name, zr.damageTenths});
            m.raid.rows = p.whole.rows;  // « Raid entier » on this computer: this instance (its rows opened too)
        }
        return m;
    }

    /// 2.79: this instance's part of the titan in contribModel() (-1: « Raid entier »).
    int ownPart() const {
        const std::vector<contrib::Part> parts = contrib::titanParts();
        for (size_t i = 0; i < parts.size(); ++i)
            if (branch_ && parts[i].id == branch_->part) return static_cast<int>(i);
        return -1;
    }


    /// 2.75.5: what the menu shows, from this screen's data (the simulation's, the server's).
    raidmenu::MenuData menuData(GameWorld& w) {
        raidmenu::MenuData d;
        d.title = "MENU DU RAID · " + std::string(branch_->name);
        d.chat = true;  // 2.95: « Chat du raid » in « Groupe » (Entrée, A, its button)
        d.chatKey = chatKeyName(Action::ChatOpen);
        const raid::ZoneInfo* z = branch_->zone(run_->zone());
        d.remainingTitle = "CE QU'IL RESTE À FAIRE · " + std::string(z ? z->name : "?");
        d.remaining = remainingLines(w);
        const auto& list = run_->finishes();
        // 2.78: a line per zone finished; the full table (tabs, sort, details) opens over the menu.
        const contrib::Model cm = contribModel();
        d.tableAvailable = !cm.zones.empty() || !cm.raid.rows.empty();
        for (const contrib::Table& t : cm.zones) {
            const contrib::Prepared pr = contrib::prepare(t, contrib::Col::Boss);
            std::string line = t.title + " · " + t.sub;
            for (size_t i = 0; i < pr.cells.size(); ++i)
                if (pr.cells[i][static_cast<size_t>(contrib::Col::Boss)].best) {
                    const contrib::Row& r = t.rows[i];
                    line += " · " + pr.headers[static_cast<size_t>(contrib::Col::Boss)] + " : " + (r.me ? std::string("vous") : r.name) + " (" +
                            pr.cells[i][static_cast<size_t>(contrib::Col::Boss)].text + ")";
                    break;
                }
            d.tableLines.push_back(i18n::keep(line));
        }
        for (const raid::ZoneGoals& g : raid::branchGoals(*branch_, run_->validated(), run_->localDone())) {
            bool here = false;
            for (const raid::ZoneFinish& f : list) here = here || f.zone == g.zone;
            if (g.finished && !here) d.otherZones.push_back(g.name);
        }
        d.journal = &overlay_.notices.journal();
        d.clock = raidClock();
        // The group: each seat's state, « spectateur » once the group is eliminated.
        const raidhud::Group g = groupData(w);
        d.groupTitle = "GROUPE · " + g.title;
        d.groupFooter = g.footer;
        {
            // 2.77.2: the two states of a player who no longer plays, and their keys (this player's own state lit).
            const downed::State st = downed::stateOf(w, local_, run_->wiped());
            const std::string look = keyNames(Action::MenuTabPrev) + " / " + keyNames(Action::MenuTabNext);
            const std::string back = keyNames(Action::MenuConfirm);
            d.groupStates.push_back({"À TERRE — en attente de réanimation",
                                     "Votre âme attend sur le dernier endroit sûr : un allié en jeu maintient Interagir 2 s près d'elle pour vous relever, "
                                     "autant de fois qu'il le faut. En attendant, " +
                                         look + " : regarder le joueur précédent / suivant ; " + back + " : revenir sur votre âme.",
                                     st == downed::State::Down ? kGold : kDim});
            const std::string groups = keyNames(Action::MenuUp) + " / " + keyNames(Action::MenuDown);
            d.groupStates.push_back({"GROUPE ÉLIMINÉ — mode spectateur jusqu'à la fin de l'événement",
                                     "Tout le groupe à terre en même temps : la zone n'est pas validée et attend un groupe qui a fini sa branche, vous "
                                     "regardez jusqu'à la fin de l'événement. " +
                                         look + " : joueur précédent / suivant des groupes encore en jeu ; " + groups + " : groupe précédent / suivant ; " +
                                         back + " : caméra libre (flèches, stick, molette).",
                                     st == downed::State::Wiped && !finished_ ? kDanger : kDim});
            // §42: the branch finished before the seven.
            d.groupStates.push_back({"BRANCHE TERMINÉE — vous regardez les autres groupes",
                                     "Votre Gigaboss est tombé avant les sept : le groupe regarde les groupes encore en jeu jusqu'à la chute des sept "
                                     "(il va alors au Cœur), un appel à l'aide (un groupe éliminé : le serveur envoie le groupe qui a fini le premier le "
                                     "remplacer) ou la fin du raid. Les mêmes touches que ci-dessus.",
                                     finished_ ? kGreen : kDim});
        }
        for (int i = 0; i < w.teamSize() && i < static_cast<int>(g.rows.size()); ++i) {
            const raidhud::GroupRow& row = g.rows[static_cast<size_t>(i)];
            raidmenu::Member m;
            m.name = row.name;
            m.color = row.color;
            m.vacant = row.vacant;
            m.me = i == local_;
            m.health = row.health;
            m.state = row.state;
            m.stateColor = row.stateColor;
            const Player& p = w.playerAt(i);
            if (!row.vacant) m.hearts = std::to_string(std::max(0, p.health)) + " / " + std::to_string(p.maxHealth());
            if ((run_->wiped() || finished_) && !row.vacant && w.member(i).presence != GameWorld::Presence::Gone) {
                m.state = "spectateur";  // §42: a finished group's too
                m.stateColor = kViolet;
            }
            // 2.79: what each simulated player thinks (its role, what it does, how it moves).
            if (const raid::TestSession* ts = shownSession(); ts && ((ts->bots().seats() >> i) & 1u) && !row.vacant) {
                const raid::bots::Thought& t = ts->bots().thought(i);
                if (!t.intent.empty()) {
                    m.thought = std::string(raid::bots::roleName(t.role)) + " · " + t.intent;
                    if (!t.move.empty()) m.thought += " · en mouvement : " + t.move;
                }
            }
            d.group.push_back(std::move(m));
        }
        d.titan = titanLines();
        d.results = fallSeen_ && !test_ && !entry_.eventId.empty();
        return d;
    }

    /// 2.75.5: the titan as this branch knows it: its gigaboss (its lair finished or not), its parts
    /// fallen (in the heart's arena), the links of the other branches that act here (on, or not yet).
    std::vector<raidhud::Line> titanLines() {
        std::vector<raidhud::Line> lines;
        const std::string boss = branch_->gigaboss.empty() ? std::string("Le gigaboss") : branch_->gigaboss;
        for (const raid::ZoneGoals& g : raid::branchGoals(*branch_, run_->validated(), run_->localDone())) {
            if (!g.lair) continue;
            if (g.finished) lines.push_back({"OK", boss + " est vaincu · " + g.name, kGreen});
            else lines.push_back({"→", boss + " est debout · " + g.name + (g.missing().empty() ? std::string() : " · " + g.missing()), kOrange});
        }
        if (const raid::AsterionHeartRoutine* hr = run_->heartRoutine()) {
            static const char* kParts[] = {"Crâne", "Bras gauche", "Bras droit", "Torse", "Abdomen", "Jambe gauche", "Jambe droite"};
            for (int p = 0; p < raid::AsterionHeartRoutine::PartCount && p < 7; ++p)
                lines.push_back(hr->down(p) ? raidhud::Line{"◆", std::string(kParts[p]) + " : tombé", kGreen}
                                            : raidhud::Line{"!", std::string(kParts[p]) + " : debout", kOrange});
        }
        for (const raid::EffectInfo& e : branch_->effects)
            lines.push_back(raid::Branch::on(run_->mask(), e) ? raidhud::Line{"◊", e.label, kGreen} : raidhud::Line{"·", "Pas encore : " + e.label, kDim});
        if (!fallMore_.empty()) lines.push_back({"i", fallMore_, kDim});
        if (lines.empty()) lines.push_back({"·", "Rien du titan n'agit sur cette branche pour l'instant.", kDim});
        return lines;
    }

    /// 2.75: « Ce qu'il reste à faire »: the zone's requirements ticked (from the state the server
    /// validated; « en attente de validation » when only this group did it), its ambushes and co-op
    /// plates, then each zone of the branch still to finish with what it misses (to take back first).
    std::vector<raidhud::Line> remainingLines(GameWorld& w) {
        // 2.142.2: only what is left to do (nothing finished), this zone's first (raidhud::unfinished).
        std::vector<raidhud::Line> lines, after;
        const Color todo{255, 176, 74, 255};
        const raid::ZoneGoals here = raid::zoneGoals(*branch_, run_->zone(), run_->validated(), run_->localDone());
        // 2.78: where each player of the group is (each one changes zone alone): after this zone's lines.
        if (const std::string where = groupWhere(); !where.empty()) after.push_back({"i", where, kSky});
        // Raid 2: the world's missions first (their progress, what they wait for); not again among the zone's requirements.
        std::vector<std::string> missionLabels;
        for (const raid::MissionRules& m : run_->rules().missions) missionLabels.push_back(m.label);
        const Vec2 me = local_ >= 0 && local_ < w.teamSize() ? w.playerAt(local_).center() : w.level().bounds.center();
        for (raidhud::Line& l : horlogerview::missionLines(*run_, w, &me)) lines.push_back(std::move(l));
        if (const auto fell = retake_.find(run_->zone()); fell != retake_.end() && !here.finished)
            lines.push_back({"!", "Zone à reprendre : " + fell->second + " est tombé ici, finissez-la à sa place", kDanger});
        for (const raid::Requirement& r : here.items) {
            if (r.access) continue;  // the group is in it
            if (std::find(missionLabels.begin(), missionLabels.end(), r.text) != missionLabels.end()) continue;  // raid 2: listed above
            if (!r.done) lines.push_back({r.progress.empty() ? (r.optional ? "◆" : "→") : r.progress, r.text, r.optional ? kViolet : todo});
        }
        // The zone's ambushes that are not an objective themselves (in the level's order), its plates.
        std::vector<const CombatZoneEntity*> fights;
        for (const auto& e : w.entities())
            if (auto* c = dynamic_cast<const CombatZoneEntity*>(e.get()); c && c->ambush()) {  // 2.134: a boss's arena is no « Embuscade »
                bool objective = false;  // 2.78: the ambushes of the zone before a lair are objectives, and listed here too
                for (const raid::ZoneObjective& zo : run_->rules().objectives) {
                    const raid::ObjectiveInfo* o = branch_->objective(zo.id);
                    objective = objective || (zo.source == e->id() && !(o && o->role == "ambush"));
                }
                if (!objective) fights.push_back(c);
            }
        for (size_t i = 0; i < fights.size(); ++i) {
            const CombatZoneEntity* c = fights[i];
            const std::string name = fights.size() > 1 ? "Embuscade " + std::to_string(i + 1) + " sur " + std::to_string(fights.size()) : std::string("Embuscade");
            if (c->cleared()) continue;
            if (c->started()) lines.push_back({std::to_string(c->wavesDone()) + " / " + std::to_string(c->waveCount()), name + " : vague en cours", kViolet});
            else lines.push_back({"→", name + " : à venir", todo});
        }
        for (size_t k = 0; k < run_->rules().coops.size(); ++k) {
            const raid::RaidRun::CoopView v = run_->coop(k);
            const std::string& label = run_->rules().coops[k].label;
            if (v.done) continue;
            if (v.ambush) lines.push_back({"!", label + " — " + raid::Branch::ambushesLeftText({v.ambushLeft, v.ambushTotal}), kViolet});  // titan 12
            else if (v.needEchoes > 0)  // la Forge: a vanne (its player, then its echo a turn later)
                lines.push_back({std::to_string(std::min(v.on, std::max(0, v.need)) + std::min(v.echoes, v.needEchoes)) + " / " + std::to_string(std::max(1, v.need) + v.needEchoes),
                                 label + " : un joueur et son écho sur la plaque", todo});
            else lines.push_back({std::to_string(std::min(v.on, std::max(0, v.need))) + " / " + std::to_string(std::max(1, v.need)), label + " : joueurs ensemble sur la plaque", todo});
        }
        // Titan 12: the ambush gates still shut.
        for (size_t k = 0; k < run_->rules().gates.size(); ++k) {
            const raid::Branch::AmbushCount c = run_->gate(k);
            if (c.left > 0) lines.push_back({"■", "Barrage — " + raid::Branch::ambushesLeftText(c), kDanger});
        }
        // The branch: what is left in its other zones (the zones to take back first).
        std::vector<raidhud::Line> branch, retake;
        // 2.76.2: « zone : ce qui manque » joined in the language shown (the requirements hold « : » too,
        // the whole was cut at the wrong one): each part translated, the line kept as it is.
        const char* colon = i18n::language() == Language::English ? ": " : " : ";
        for (const raid::ZoneGoals& g : raid::branchGoals(*branch_, run_->validated(), run_->localDone())) {
            if (g.zone == run_->zone() || g.finished) continue;
            if (g.passage) {  // 2.78: the lair's armory, a zone of passage (once the way to the lair is open)
                if (g.reachable) branch.push_back({"i", i18n::keep(i18n::tr(g.name) + colon + i18n::tr(g.missing())), kSky});
                continue;
            }
            const std::string miss = g.missing();
            if (const auto fell = retake_.find(g.zone); fell != retake_.end()) {
                retake.push_back({"!", i18n::keep(i18n::tr(g.name) + colon + i18n::tr("zone à reprendre (" + fell->second + " est tombé)") +
                                                  (miss.empty() ? "" : " · " + i18n::tr(miss))),
                                  kDanger});
                continue;
            }
            branch.push_back({g.reachable ? "→" : "■",
                              i18n::keep(i18n::tr(g.name) + colon + i18n::tr(miss) + (g.optional ? " " + i18n::tr("(facultatif)") : "")),
                              g.optional ? kViolet : g.reachable ? kSky : kDim});
        }
        if (!retake.empty() || !branch.empty()) after.push_back({"", "BRANCHE · ce qu'il manque", kSky});
        for (auto& l : retake) after.push_back(std::move(l));
        for (auto& l : branch) after.push_back(std::move(l));
        return raidhud::unfinished(lines, after, "Tout est fait : plus rien à finir dans cette branche.");
    }

    /// 2.72: the objectives' lines (the zone's, its locked passages, its mechanisms, the links of the
    /// titan, the ambush, the gigaboss).
    std::vector<raidhud::Line> objectiveLines(GameWorld& w) {
        std::vector<raidhud::Line> lines;
        const uint32_t mask = run_->mask();
        for (const raid::ZoneObjective& zo : run_->rules().objectives) {
            const raid::ObjectiveInfo& o = branch_->objectives[static_cast<size_t>(zo.index)];
            const bool done = raid::Branch::done(mask, o.index);
            if (done) continue;  // 2.142.2: only what is left to do
            std::string mark = o.optional ? "◆" : "→";
            const Color c = o.optional ? kViolet : Color{255, 176, 74, 255};
            if (!o.pair.empty()) {
                int n = 0, total = 0;
                for (const auto& x : branch_->objectives)
                    if (x.pair == o.pair) {
                        ++total;
                        n += raid::Branch::done(mask, x.index);
                    }
                mark = std::to_string(n) + " / " + std::to_string(total);
            }
            lines.push_back({mark, o.label, c});
        }
        // The locked passages of the zone: what opens them, with its progress.
        for (const raid::Passage& p : run_->rules().passages) {
            if (run_->passageOpen(p) || p.lock.empty()) continue;
            const raid::ZoneInfo* to = branch_->zone(p.to);
            const std::string name = to ? to->name : "?";
            const std::string why = branch_->lockText(p.lock).objective;  // 2.68: each branch's own words
            if (p.lock == "generators")
                lines.push_back({std::to_string(branch_->generators(mask)) + " / " + std::to_string(branch_->generatorsNeeded), name + " : " + why, kGold});
            else if (p.lock == "shortcut")
                lines.push_back({"◀▶", name + " : " + why, kSky});
            else if (p.lock.rfind("link:", 0) == 0)
                lines.push_back({"◊", name + " : " + why, kViolet});
            else
                lines.push_back({"■", name + " : passage verrouillé", kDim});
        }
        // 2.68: the zone's co-op mechanisms (locks, goods lift): the players on their plate.
        for (size_t k = 0; k < run_->rules().coops.size(); ++k) {
            const raid::RaidRun::CoopView v = run_->coop(k);
            const std::string& label = run_->rules().coops[k].label;
            if (v.done) continue;  // 2.142.2: only what is left to do
            if (v.ambush) lines.push_back({"!", label + " — " + raid::Branch::ambushesLeftText({v.ambushLeft, v.ambushTotal}), kViolet});  // titan 12
            else if (v.needEchoes > 0)  // la Forge: a vanne
                lines.push_back({std::to_string(v.on + std::min(v.echoes, v.needEchoes)) + " / " + std::to_string(v.need + v.needEchoes),
                                 label + " : un joueur et son écho sur la plaque", kGold});
            else if (v.need > 0) lines.push_back({std::to_string(v.on) + " / " + std::to_string(v.need), label + " : joueurs ensemble sur la plaque", kGold});
        }
        // 2.68: what the other branches of the titan did here (a link on in this zone).
        if (!run_->rules().sealedLabel.empty()) lines.push_back({"■", run_->rules().sealedLabel, kGold});
        if (const CombatZoneEntity* amb = w.activeAmbush()) {
            // 2.68: the ambush under way (its storeys, its waves, the enemies left: violet arrows too).
            lines.push_back({std::to_string(amb->currentWave() + 1 > amb->waveCount() ? amb->waveCount() : amb->currentWave() + 1) + " / " +
                                 std::to_string(amb->waveCount()),
                             "Embuscade : vague en cours, " + std::to_string(amb->enemiesLeft(w)) + " ennemis (flèches violettes)", kViolet});
        }
        {
            // 2.68: the gigaboss of the zone (its stage, the vents, the weak points, the allies down).
            std::vector<std::string> marks, texts;
            std::vector<Color> colors;
            gigabossLines(w, marks, texts, colors);
            for (size_t i = 0; i < marks.size(); ++i) lines.push_back({marks[i], texts[i], colors[i]});
        }
        // 2.142.2: only what is left to do (a gigaboss's « OK » lines go too).
        const bool any = !run_->rules().objectives.empty() || !run_->rules().coops.empty() || !lines.empty();
        return raidhud::unfinished(lines, {}, any ? "Tout est fait dans cette zone : avancez vers les passages."
                                                  : "Aucun objectif dans cette zone : avancez vers les passages.");
    }

    /// 2.75.5: the simulation's alerts now told as notifications (a zone finished, the titan, the world,
    /// the group eliminated): not twice on the screen.
    static bool toldAsNotice(const std::string& t) {
        return t.rfind("ZONE TERMINÉE · ", 0) == 0 || t.rfind("BRANCHE · Zone terminée : ", 0) == 0 || t.rfind("TITAN · ", 0) == 0 ||
               t.rfind("MONDE · ", 0) == 0 || t.rfind("GROUPE ÉLIMINÉ · ", 0) == 0;
    }

    /// 2.72: the simulation's alerts of the last 8 s (group, branch, danger), then the server's answers.
    std::vector<raidhud::Line> alertLines() {
        std::vector<raidhud::Line> show;
        for (const raid::Alert& a : run_->alerts()) {
            if (run_->tick() - a.tick >= 8 * 120 || toldAsNotice(a.text)) continue;
            // 2.78: what happens in another zone stays there. 2.142.2: who changes zone, only when it is this player or
            // when they come into this zone; a plate, an objective, a checkpoint only on a screen that sees it (or its doer's).
            if (a.zone != 0 && a.zone != run_->zone() && a.seat != local_) continue;
            if (!a.at.empty() && a.by != local_ && !run_->world().seenHere(a.at)) continue;
            const std::string text = a.seat >= 0 ? i18n::keep(seatName(a.seat) + " · " + i18n::tr(a.text)) : a.text;
            show.push_back({"", text, a.kind == raid::Alert::Kind::Branch ? kGreen : a.kind == raid::Alert::Kind::Danger ? kDanger : kGold});
        }
        for (const auto& n : notes_)
            if (clock_ - n.at < 8.0f) show.push_back({"", n.text, n.c});
        if (show.size() > 4) show.erase(show.begin(), show.end() - 4);
        return show;
    }

    /// 2.72: the danger band's text now (the danger announced, then on), empty when none.
    std::string dangerText() {
        const float in = run_->magmaIn();
        if (in < 0.0f) return {};
        const raid::Magma& m = run_->rules().magma;  // 2.68: each branch's own danger
        if (run_->magmaActive()) return m.message;
        if (in <= m.warn + 0.01f) return m.name + " dans " + std::to_string(static_cast<int>(std::ceil(in))) + " s · " + m.hint + " !";
        return {};
    }

    /// 2.72: the network line, or a test's badge (never counted: said where the network's line is).
    std::string statusText(Color& c) {
        if (relay_.on && !sim_) {
            // 2.80: a test with invited players: never counted, who plays in it.
            c = kGold;
            return relayStatus();
        }
        if (sim_) {
            // 2.77: always said first (the line is fitted from its start): nothing leaves this computer.
            c = kGold;
            return simStatus();
        }
        if (test_) {
            c = kGold;
            // 2.75: the simulated players counted without the administrator (0 to 7).
            const int bots = std::max(0, testSetup_.players - 1);
            std::string t = "TEST ADMIN · non classé · vous + " + std::to_string(bots) + (bots > 1 ? " joueurs simulés" : " joueur simulé") +
                            (groupOut() ? " · GROUPE ÉLIMINÉ — mode spectateur" : "") + (testSetup_.invincible ? " · invincible (vous)" : "");
            // 2.79: the keys of the order wheel and of the thoughts (said, each one its own part of the line).
            if (const std::string k = actionKey(g_.app.input(), Action::BotOrders); !k.empty()) t += " · " + k + " : ordres";
            if (const std::string k = actionKey(g_.app.input(), Action::BotThoughts); !k.empty()) t += " · " + k + " : pensées";
            return t;
        }
        if (waiting_ > 0.4f) {
            c = kGold;
            const std::string who = link_->waitingFor();
            return who.empty() ? "En attente du réseau…" : "En attente de " + who + "…";
        }
        c = kText;
        return "Zone " + std::to_string(run_->zone()) + " sur 8 · délai d'entrée " + std::to_string(link_->inputDelay()) + " images";
    }

    Rect centred(float w, float h) {
        UIContext& ui = g_.ui;
        w = std::min(w, ui.screenW() - ui.s(40));
        h = std::min(h, ui.screenH() - ui.s(40));
        return {(ui.screenW() - w) * 0.5f, (ui.screenH() - h) * 0.5f, w, h};
    }

    // ------------------------------------------------------------------ 2.142: the pause's « Contributions »

    /// The step this computer saw its instance's gigaboss fall at (display only: the time under « Vaincu »).
    void noteOwnFall() {
        if (ownFellAt_ >= 0.0f || !run_ || !branch_) return;
        bool down = branch_->isFinal() && run_->heartWon();
        for (const raid::ObjectiveInfo& o : branch_->objectives) down = down || (o.role == "gigaboss" && raid::Branch::done(run_->validated(), o.index));
        if (down) ownFellAt_ = sim_ ? static_cast<float>(sim_->tick()) / static_cast<float>(kSimHz) : raidSeconds();
    }

    /// GET …/contributions: my clan's other groups and every boss of the raid, validated by the server (every 10 s while shown).
    void fetchBoard() {
        boardBusy_ = true;
        boardAsked_ = g_.ui.time();
        g_.online.get("/api/v1/raids/events/" + entry_.eventId + "/contributions", OnlineService::guard(life_, [this](const ApiResult& r) {
                          boardBusy_ = false;
                          if (r.ok) {
                              board_ = raids::parseBoard(r.data);
                              boardError_.clear();
                          } else {
                              boardError_ = r.networkFailure() ? std::string("serveur injoignable") : r.message;
                          }
                      }),
                      false);
    }

    /// Who a seat of this computer's instance is, for the board.
    contribboard::Seat boardSeat(int seat, bool later) const {
        contribboard::Seat s;
        s.color = seatColor(seat, local_);
        if (later) {
            s.name = "Joueur parti (place " + std::to_string(seat + 1) + ")";
            s.verbatim = false;
            return s;
        }
        s.name = i18n::keep(i18n::tr(seatName(seat)));  // « Vous », a simulated player, a player's name: as the pause's « Groupe »
        s.me = seat == local_ && !spec_.on;
        return s;
    }

    /// The board's model: what this computer simulates (its instance, a test, the whole simulated raid) and, online, the
    /// server's validated data on the other groups of the clan and on every boss.
    contribboard::Model boardModel() const {
        using namespace contribboard;
        const bool horloger = sim_ ? sim_->moves() : branch_ && (branch_->horloger() || branch_->part == raid::kInnommePart);
        Model m = base(horloger ? "horloger" : "asterion");
        const std::string fell = ownFellAt_ >= 0.0f ? raidClock().at(ownFellAt_) : std::string();
        if (sim_) {
            const int mine = shownSeated() ? simPlace().first : -1;
            fromSimulation(
                m, *sim_, mine,
                [this](int gi, int seat) {
                    Seat s;
                    const bool viewed = gi == sim_->viewed();
                    s.me = viewed && sim_->seated() && seat == 0;
                    std::string name;
                    if (s.me) name = g_.online.username().empty() ? "Vous" : g_.online.username();
                    else if (seat == 0) name = simSetup_.fullGroups ? raid::TestSession::botName(0) : std::string("Place libre (vous)");
                    else name = raid::TestSession::botName(seat);
                    s.name = i18n::keep(i18n::tr(name));
                    s.color = seatColor(seat, s.me ? seat : -1);
                    return s;
                },
                [this](uint32_t tick) { return raidClock().at(static_cast<float>(tick) / static_cast<float>(kSimHz)); });
            m.source = "Test local : chiffres comptés par la simulation de chaque groupe, rien n'est envoyé au serveur.";
            return m;
        }
        if (!run_ || !branch_) return m;
        const SeatFn who = [this](int seat, bool later) { return boardSeat(seat, later); };
        if (test_) {
            const int gi = addGroup(m, "Votre groupe (test)", false, true);
            addRun(m, gi, *run_, who);
            if (horloger && !relay_.on)
                if (const raid::Horloger* h = raid::Horloger::builtin()) fromDome(m, raid::localDome(*h, raid::localMasks()));
            lifeFromRun(m, *run_, fell);
            m.source = "Test local : chiffres comptés par la simulation, rien n'est envoyé au serveur.";
            m.missing = "Test local : seule votre instance est simulée.";
            return m;
        }
        addServer(m, board_, entry_.group, branch_->id, [this](int ago) { return raidClock().at(raidSeconds() - static_cast<float>(ago)); });
        const std::string tag = board_.valid && !board_.clanTag.empty() ? board_.clanTag : entry_.clanTag;
        const std::string mine = entry_.group > 0 && !tag.empty() ? "[" + tag + "]·" + std::to_string(entry_.group) : std::string();
        const int gi = mine.empty() ? addGroup(m, "Votre groupe", false, true) : addGroup(m, mine, true, true);
        addRun(m, gi, *run_, who);
        lifeFromRun(m, *run_, fell);
        m.source = "Votre instance : comptée par la simulation (les mêmes chiffres sur tous les jeux du groupe). Les autres groupes : validés par le serveur.";
        if (!board_.valid) m.missing = boardError_.empty() ? std::string("Les autres groupes : en attente du serveur.") : "Les autres groupes : " + boardError_ + ".";
        return m;
    }

    void drawPause() {
        // 2.113: the redesigned pause (ui/screens/PauseMenu.h), the same as alone and in a team: REPRENDRE, QUITTER (its
        // variants), the tabs « Groupe » (the players, « Menu du raid » and the invited players: §42, the raid's menu is
        // here only), « Carte » (the zone, as the large map) and « Réglages ». The raid never stops under it: the banner,
        // a lighter veil, no RECOMMENCER, nothing that opens a screen over the game.
        UIContext& ui = g_.ui;
        const cstyle::Motion mo = cstyle::Motion::from(g_.settings.graphics.particleQuality, g_.settings.graphics.screenShake);
        const float dt = g_.app.frameTime() / 1000.0f;
        PauseMenu::Spec spec;
        PauseMenu::Header& h = spec.header;
        h.chip = sim_ || test_ ? "Test · la partie continue" : "En ligne · la partie continue";
        h.chipColor = kDanger;
        h.pulse = true;
        if (branch_) {
            const raid::ZoneInfo* z = run_ ? branch_->zone(run_->zone()) : nullptr;
            h.level = std::string(branch_->name) + (z ? " · " + std::string(z->name) : std::string());
        }
        if (run_) h.clock = LevelTimer::format(raidSeconds(), false);
        spec.tabs = {"Groupe", "Contributions", "Carte", "Réglages"};  // 2.142: « Contributions » (every mode)
        spec.online = true;
        spec.banner = sim_ ? "Le raid continue pendant la pause : tous les groupes jouent."
                      : test_ ? "Le test continue pendant la pause : vous pouvez encore être touché."
                              : "Le groupe continue à jouer : vous pouvez encore être touché.";
        spec.restart = false;
        spec.pauseKeyResumes = false;  // update() closes it on the pause key
        spec.mapTab = 2;
        ui.pushId("pause");
        pauseMenu_.begin(ui, g_.app.input(), spec, ui.time(), dt, mo);
        pauseMenu_.resume(sim_ ? "Le raid ne s'est pas arrêté" : "La partie ne s'est pas arrêtée");
        // QUITTER: the same choices as before, their consequence under them.
        const bool admin = relay_.on && relay_.admin;
        const std::string quit = admin ? "Terminer le test" : relay_.on || test_ ? "Quitter le test" : "Quitter le raid";
        const std::string then = admin        ? "Pour tous les joueurs"
                                 : relay_.on  ? "Un joueur simulé reprend votre place"
                                 : test_      ? "Retour à l'administration"
                                              : "Retour à la carte";
        const bool leaveNow = pauseMenu_.quit(quit, "", then);
        // 0305: an invitation waiting (another test, a friend's room, a clan's raid): answered from here.
        std::string invLabel, invSub;
        const bool invitation = invitationRow(g_, invLabel, invSub) && pauseMenu_.invitation(invLabel, invSub);
        bool raidMenu = false, guests = false, players = false;
        if (pauseMenu_.tab() == 0) {
            // « Groupe »: its players (their hearts, « À TERRE », their zone, how far in this one), then its two rows.
            const bool roster = relay_.on && !relay_.admin;  // 2.144: an invited player's « Joueurs du test »
            pauseMenu_.reserveRows(guests_ || roster ? 2 : 1);
            if (run_) pauseMenu_.members(pauseMembers());
            // 2.77: the groups (join, watch), the contributions, the world's events, the titan's map; §42: the menu's sections.
            raidMenu = pauseMenu_.row({"raidmenu", "Menu du raid",
                                       sim_ ? "Groupes, contributions, carte du titan" : "Ce qu'il reste à faire, zones, journal, groupe, titan", "online",
                                       Color{94, 224, 255, 255}});
            if (guests_) {
                // 2.80: the invited players (invite, cancel, « Invincible », group).
                const std::string n = guests_->summary();
                guests = pauseMenu_.row({"guests", n.empty() ? "Inviter des joueurs" : "Joueurs invités", n.empty() ? "Pour tester ce raid avec eux" : n,
                                         "coop", Color{190, 150, 255, 255}});
            } else if (roster) {
                players = pauseMenu_.row({"players", "Joueurs du test", "Les joueurs invités, leur groupe et leur état", "coop", Color{190, 150, 255, 255}});
            }
        } else if (pauseMenu_.tab() == 1) {
            // 2.142: « Contributions »: every boss of the raid (its sprite, its life), each player's numbers there, every group.
            const Rect area = pauseMenu_.take(pauseMenu_.room());
            if (!area.empty()) {
                if (!test_ && !sim_ && !entry_.eventId.empty() && !boardBusy_ && ui.time() - boardAsked_ > 10.0f) fetchBoard();
                contribboard::Nav nav;
                nav.stop = [this](const std::string& id, bool choice) { pauseMenu_.stop(id, choice); };
                nav.step = [this](const std::string& id) { return pauseMenu_.choiceStep(id); };
                if (!boardOpened_) {
                    boardOpened_ = true;
                    boardView_.entry = std::max(0, contribboard::entryOf(boardModel(), branch_ ? branch_->id : std::string()));
                }
                contribboard::draw(g_, area, boardModel(), boardView_, nav, ui.time());
            }
        } else if (pauseMenu_.tab() == 2) {
            // « Carte »: the zone as the large map shows it (the branch's zones, the legend), dragged or ← →.
            const Rect area = pauseMenu_.take(pauseMenu_.room());
            if (run_ && !area.empty()) {
                mapPan_ += pauseMenu_.panAxis() * 900.0f * dt;
                drawZoneMap(run_->world(), area, false);
            }
        } else {
            // « Réglages »: the raid HUD's switches (saved), then its keys.
            RaidHudLayout& rh = g_.settings.gameplay.raidHud;
            const bool bots = test_ || sim_;
            const bool levelKeys = run_ && !powerKeys_.powers.empty();
            pauseMenu_.reserveRows((bots ? 2 : 1) + 1 + (levelKeys ? 1 : 0));
            const std::string mapKey = actionKey(g_.app.input(), Action::RaidMap);
            const std::string keys = "Commandes du raid · carte agrandie : " + (mapKey.empty() ? std::string("aucune touche") : mapKey) +
                                     " (Vue / Retour à la manette) · à changer dans « Commandes » ci-dessous";
            pauseMenu_.text(keys, 3);
            // The keys as from the solo pause: « Touches de ce niveau » (the zone's powers) and the commands (Paramètres ›
            // Clavier / Manette). The raid goes on under them (updatesWhenCovered): this player's frames neutral meanwhile.
            if (levelKeys && pauseMenu_.row({"levelkeys", "Touches de ce niveau", "Chaque pouvoir garde sa touche dans ce niveau", "settings",
                                             Color{94, 224, 255, 255}, "pause.level_keys"})) {
                std::vector<std::string> carried;
                GameWorld& w = ownWorld(run_->world());
                if (local_ >= 0 && local_ < w.teamSize())
                    for (const auto& pw : w.playerAt(local_).powers()) carried.push_back(pw->id());
                keysOpen_ = true;
                pauseResume_ = "raidgame/pause/levelkeys";
                g_.app.pushScene(makeLevelPowerKeys(g_, w.level(), {}, carried));
            }
            if (pauseMenu_.row({"controls", "Commandes", "Clavier, souris et manette", "settings", Color{94, 224, 255, 255}})) {
                keysOpen_ = true;
                pauseResume_ = "raidgame/pause/controls";
                g_.app.pushScene(makeSettingsScene(g_, true, g_.app.input().lastDevice() == InputDevice::Gamepad ? 3 : 2));
            }
            if (pauseMenu_.switchRow({"raidarrows", "Flèches hors écran", "Ennemis, embuscade, boss, alliés", "online", Color{94, 224, 255, 255}}, rh.arrows)) {
                rh.arrows = !rh.arrows;
                g_.saveSettings();
            }
            if (bots && pauseMenu_.switchRow({"raidthoughts", "Pensées des joueurs simulés (tests)", "Leur rôle, ce qu'ils font, où ils vont", "admin",
                                              Color{190, 150, 255, 255}},
                                             rh.thoughts)) {
                rh.thoughts = !rh.thoughts;
                g_.saveSettings();
            }
        }
        const bool resume = pauseMenu_.end();
        ui.popId();
        if (resume) paused_ = false;
        if (raidMenu) {
            paused_ = false;
            if (sim_) openSimPanel(0);
            else overlay_.menu.open(menuSectionNow());  // §42: what is left, the zones' tables, the journal, the group, the titan
        } else if (guests) {
            paused_ = false;
            openGuests();
        } else if (players) {
            paused_ = false;
            playersOpen_ = true;  // 2.144: read only, its list read again now
            lobbyPollIn_ = 0.0f;
        } else if (leaveNow) {
            leave();
        } else if (invitation) {
            // Over the raid, which goes on under it (updatesWhenCovered); joining one leaves the raid as QUITTER does.
            keysOpen_ = true;
            pauseResume_ = "raidgame/pause/invitation";
            g_.app.pushScene(makeInvitationsReceived(g_, [this](std::unique_ptr<Scene> next) { leaveFor(std::move(next)); }));
        }
    }

    /// 2.113: the players of the group for the pause's « Groupe » (real data only): each seat with a player, their hearts in
    /// their zone's world, « À TERRE », their zone and, in this computer's zone, how far they are.
    std::vector<PauseMenu::Member> pauseMembers() {
        std::vector<PauseMenu::Member> out;
        const GameWorld& here = run_->world();
        const int n = here.teamSize();
        const bool meIn = local_ >= 0 && local_ < n && here.member(local_).presence == GameWorld::Presence::Playing;
        for (int s = 0; s < n; ++s) {
            const int zone = run_->zoneOf(s);
            const GameWorld* sw = run_->worldOf(zone);
            if (!sw || s >= sw->teamSize()) continue;
            const GameWorld::TeamMember& tm = sw->member(s);
            if (tm.presence == GameWorld::Presence::Vacant) continue;
            PauseMenu::Member m;
            m.name = i18n::keep(i18n::tr(seatName(s)));  // « Vous », « Joueur 3 », a simulated player: in the language shown
            m.color = seatColor(s, local_);
            const Player& p = sw->playerAt(s);
            m.hearts = std::max(0, p.health);
            m.maxHearts = p.maxHealth();
            m.down = tm.presence == GameWorld::Presence::Down;
            const std::string zoneName = "Zone " + std::to_string(zone);
            auto join = [&](const std::string& b) { return i18n::keep(i18n::tr(zoneName) + " · " + i18n::tr(b)); };
            std::string where = zoneName;
            if (tm.presence == GameWorld::Presence::Gone) {
                where = join("a quitté le raid");
                m.hearts = -1;
            } else if (tm.presence == GameWorld::Presence::Standby) {
                where = join("absent");
            } else if (tm.presence == GameWorld::Presence::Aside) {
                where = join("choisit un pouvoir");  // rules of cooperation 5: set aside by a tablet
            } else if (s == local_) {
                where = join("vous");
            } else if (meIn && zone == run_->zone() && tm.presence == GameWorld::Presence::Playing) {
                const float d = (p.feet() - here.playerAt(local_).feet()).length();
                where = join("à " + std::to_string(static_cast<int>(std::lround(d / 16.0f))) + " m de vous");  // 1 m = 1 tile = 16 px
            }
            m.where = where;
            out.push_back(std::move(m));
        }
        return out;
    }

    /// 2.74: the link to the relay is lost: the world stays shown (frozen) under this card while the
    /// screen connects again by itself; the player may go back to the map at any time.
    void drawReconnect() {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        Rect box = centred(ui.s(620), ui.s(250));
        ui.panel(box, true, 16);
        fit(ui, "LIAISON PERDUE", {box.center().x, box.y + ui.s(40)}, 30, box.w - ui.s(48), kGold, FontFace::Title, Align::Center);
        const auto lines = wrap(ui, reconnect_.message(clock_), FontFace::Body, 16, box.w - ui.s(56), 3);
        drawLines(ui, lines, {box.x + ui.s(28), box.y + ui.s(74)}, 16, ui.s(22), kText);
        const float p = reconnect_.remaining(clock_) / raid::Reconnect::kWindow;
        const Rect bar{box.x + ui.s(28), box.bottom() - ui.s(98), box.w - ui.s(56), ui.s(8)};
        art.panel(bar, ui.s(4), Color{40, 30, 50, 255});
        art.panel({bar.x, bar.y, bar.w * std::clamp(p, 0.0f, 1.0f), bar.h}, ui.s(4), kOrange);
        ui.pushId("reconnect");
        const std::string back = test_ ? "Quitter le test" : "Retour à la carte de la branche";
        UIContext::ButtonStyle bs;
        bs.fontSize = ui.fitFont(back, FontFace::Bold, 22, box.w - ui.s(110), 0.6f);
        if (ui.button("map", {box.x + ui.s(40), box.bottom() - ui.s(74), box.w - ui.s(80), ui.s(54)}, back, bs) || ui.backPressed()) leave();
        ui.popId();
    }

    void drawEnd() {
        UIContext& ui = g_.ui;
        ui.dim(Color{2, 4, 10, 190});
        Rect box = centred(ui.s(620), ui.s(260));
        ui.panel(box, true, 16);
        fit(ui, test_ ? "FIN DU TEST" : "FIN DE L'INSTANCE", {box.center().x, box.y + ui.s(44)}, 32, box.w - ui.s(48), kText, FontFace::Title, Align::Center);
        const auto lines = wrap(ui, endReason_, FontFace::Body, 17, box.w - ui.s(56), 3);
        drawLines(ui, lines, {box.x + ui.s(28), box.y + ui.s(80)}, 17, ui.s(24), kDim);
        ui.pushId("end");
        UIContext::ButtonStyle bs;
        bs.primary = true;
        const std::string back = test_ ? "Quitter le test" : "Retour à la carte de la branche";
        bs.fontSize = ui.fitFont(back, FontFace::Bold, 26, box.w - ui.s(100));
        if (ui.button("map", {box.x + ui.s(40), box.bottom() - ui.s(82), box.w - ui.s(80), ui.s(58)}, back, bs)) leave();
        ui.popId();
    }

    GameServices& g_;
    RaidEntry entry_;
    // 2.77: « Simuler un raid complet » (raid::RaidSimulation): the raid, the instance shown, the budget
    // of time per image, the speed measured, the world's events already told, the raid's panel.
    static constexpr double kSimBudgetMs = 10.0;
    static constexpr double kOnlineBudgetMs = 6.0;  // 2.78: an online raid's steps in one image (at least one)
    RaidSimSetup simSetup_;
    bool simMode_ = false;
    std::unique_ptr<raid::RaidSimulation> sim_;
    BackgroundLoad simLoad_;  // 2.143.1: the simulation's worlds built off the main thread (beginSim)
    std::shared_ptr<std::unique_ptr<raid::RaidSimulation>> simBuilt_;  // what it builds, until taken (pollSimLoad)
    std::shared_ptr<uint64_t> simWeight_ = std::make_shared<uint64_t>(0);  // the heap its build took (heapGrowth)
    memory::HolderScope simHolder_;  // its weight in the reports (removed before the simulation goes)
    const raid::TestSession* boundSession_ = nullptr;
    double simSpent_ = 0.0;
    uint64_t simWanted_ = 0, simDone_ = 0;
    int speedPct_ = 100;
    float speedAt_ = 0.0f;
    uint32_t feedSeen_ = 0;
    bool feedStarted_ = false;
    bool victoryPlayed_ = false;
    bool repairPlayed_ = false;  // raid 2: the world's film played
    bool overPlayed_ = false;   // §43: the raid's end played (its films, then the end screen)
    bool endShown_ = false;     // §43: the end screen pushed
    std::string outcome_;       // §43: how it ended (victoire, defaite_temps, defaite_groupes)
    float outcomeAt_ = 5.0f;    // §43: when the server's outcome is read again
    int homeSeen_ = -1;         // §42: the spectating group of this computer's place, as last told
    std::pair<int, int> partSeen_{-1, -1};  // raid 2: the group of this computer's place and its world, as last told
    int simPanel_ = -1;  // the tab of the raid's panel open, -1 closed
    bool panelJustClosed_ = false;
    AsterionFigure titanFigure_;
    Rect statusRect_;
    float statusK_ = 1.0f;
    std::shared_ptr<int> life_ = std::make_shared<int>(0);
    const raid::Branch* branch_ = nullptr;
    std::unique_ptr<NetCoopLink> link_;
    raidspec::Spectator spec_;   // 2.75: the spectator mode (a group wiped)
    downed::Banner banner_;          // 2.77.2: the banner of this player down / of the group wiped, this frame
    downed::Layout bannerLayout_;    // its places (an empty panel: not shown)
    passagewait::Layout passageLayout_;  // 2.80: a passage waiting for the zone's players (empty: none)
    downed::ViewBlend blend_;        // 2.77.2: a change of view (the player watched, the soul, the free camera), eased
    int downWatch_ = -1;             // 2.77.2: this player down: the seat watched (-1: their soul)
    bool wasDown_ = false;
    std::string ownInstance_;    // 2.75: the instance of this player's group (its spectators' list)
    std::string ownBranch_;      // §42: this player's group's branch (the spectator may watch another one)
    bool finished_ = false;      // §42: this player's group finished its branch before the seven: spectators
    bool finishedTold_ = false;  // Horloger 7: « vous devenez spectateurs » told (the server's word: no world left to start)
    float finishedAt_ = -1.0f;   // §42: when its validated fall was seen (clock_); the spectator mode kSpectateAfter later
    bool autoWatch_ = false;     // §42: follow the first player of the other groups as soon as they are known
    bool leaving_ = false;       // §42: its group plays again (a call for help, the Cœur): joining its instance
    std::string callsLine_;      // §42: the first open call for help (the server's), for the banner
    CompanionFollower companion_;  // 2.163: this player's own companion (display only; the others' stay at home)
    bool showCompanion(const GameWorld& w) const {
        return !sim_ && local_ >= 0 && watchSeat_ < 0 && local_ < w.teamSize() && g_.companion.hatched && g_.companion.shown;
    }
    int watchSeat_ = -1;         // 2.75: the seat watched in the instance shown (-1: none)
    float spectatorWait_ = 0.0f; // 2.75: a spectator waiting for a game to watch
    uint8_t pendingChoice_ = 0;  // 2.75: the armory's power choice, for this player's next frame
    bool choiceSent_ = false;    // rules of cooperation 5: the choice given, on its way (the window stays closed)
    bool keysOpen_ = false;      // a keys screen opened from the pause (the raid goes on under it)
    bool bannerOk_ = false;           // 0305: notificationAvoid(): an invitation's banner may show (last frame)
    std::vector<Rect> bannerAvoid_;   // what it keeps off
    Rect bannerMe_, bannerBoss_;      // this player and the boss on screen (last frame)
    int downHomeSeen_ = -1;      // the simulated raid: the place kept while down (its return told once)
    std::string pauseResume_;    // the row of the pause it was opened from
    std::unique_ptr<raid::RaidRun> ownRun_;        // a real instance's run
    std::unique_ptr<raid::TestSession> session_;   // 2.72: an administrator's test (its run, its simulated players)
    raid::RaidRun* run_ = nullptr;                 // the one played
    GameRenderer renderer_;
    Hud hud_;
    FpsPill fps_;  // 2.132: « Afficher les FPS »
    TexturePtr suit_;
    raidhud::HudAreas hudAreas_;    // 2.72: the game's HUD at the raid layout's places (this frame)
    GameplaySettings hudSettings_;  // 2.72: what the game's HUD is drawn with in the raid
    raidhud::Minimap minimap_;      // 2.72: the zone's terrain baked, the maps
    EnemyArrows::Tracker metEnemies_;  // 2.72: the enemies met in this world (the arrows of the solo levels)
    bool bigMap_ = false;           // 2.72: the large map (Action::RaidMap)
    float mapPan_ = 0.0f;           // world pixels the large map was dragged by
    PowerKeyMap powerKeys_;
    int local_ = 0;
    int serial_ = -1;
    uint32_t tick_ = 0;
    uint32_t sentUpTo_ = UINT32_MAX;
    std::vector<InputFrame> frame_;
    std::vector<std::pair<int, InputFrame>> frames_;
    std::thread worker_;
    std::atomic<bool> stopWorker_{false}, workerDone_{false}, catchUpFailed_{false};
    std::atomic<uint32_t> progress_{0};
    bool catching_ = false, connecting_ = false, paused_ = false, ended_ = false;
    raid::Reconnect reconnect_;  // 2.74: the automatic reconnection after a lost link
    bool fresh_ = false;         // 2.74: link_ is an attempt of the reconnection (its GO not come yet)
    bool rejoining_ = false;     // 2.74: the catch-up of a reconnection (its text)
    bool rejoinDue_ = false;     // 2.142: caught up, its CATCHUP_DONE waits for the live edge (sayRejoin)
    FreshKeys simKeys_;     // titan 13: the test's panel's keys: held ones wait for their release
    PauseMenu pauseMenu_;  // 2.113: the redesigned pause (its own keys: titan 13)
    // 2.142: the pause's « Contributions » (ui/online/ContribBoard): what is shown, the server's answer (online), when asked.
    contribboard::View boardView_;
    bool boardOpened_ = false;  // its first showing: the boss of this computer's branch chosen
    raids::Board board_;
    float boardAsked_ = -1000.0f;
    bool boardBusy_ = false;
    std::string boardError_;
    float ownFellAt_ = -1.0f;  // display only: the raid's second this computer saw its gigaboss fall
    bool capturePaused_ = false;  // 2.113, captures: the pause opened once (RaidTestSetup::pauseAfter)
    bool test_ = false;         // 2.68: an administrator's test (solo, local, never reported)
    RaidTestSetup testSetup_;
    // 2.80 (docs/RAIDS.md « Tester avec des joueurs invités »): the test relayed to invited players (raid::stepRelayed).
    struct Relay {
        bool on = false;         // the test goes through the server (players invited)
        bool admin = false;      // this computer's administrator opened it (else an invited player)
        bool bad = false;        // its settings unreadable here
        bool startSent = false;  // the administrator started its relay
        bool started = false;    // GO came and was checked: the steps come from the relay
        std::string testId, fingerprint, adminName;
        raid::RelayedTestConfig config;
        int seat = -1;   // this computer's seat on the relay (the administrator: 0)
        int shown = 0;   // the whole raid: the group watched while not placed in one
        bool carried = false;     // 2.144: rebuilt with the link of the screen before (relaunched, settings changed)
        bool readySent = false;   // 2.144: « prêt » said in the lobby (the test built, its images loaded)
        bool refetching = false;  // 2.144: GO named newer settings: the lobby read again
        bool resumeOk = false;    // 2.144: the relay resumes a lost link with the world kept
        std::array<std::string, coopnet::kMaxPlayers> names;  // the real player of each relay seat (last known)
    } relay_;
    std::unique_ptr<RaidTestGuests> guests_;  // 2.80: the administrator's invited players
    RaidTestLobby lobby_;                     // 2.144: the administrator's test opened from its settings (its lobby)
    RaidTestJoin join_;                       // 2.144: an invited player's test (built again from it)
    Json lobbyView_;                          // 2.144: GET /raid-tests/{id}/lobby (the waiting room, « Joueurs du test »)
    float lobbyPollIn_ = 0.0f;
    bool lobbyBusy_ = false;
    bool playersOpen_ = false;                // 2.144: « Joueurs du test » open (an invited player's pause)
    bool handedOver_ = false;                 // 2.144: rebuilt, its link carried to the new screen
    std::set<std::string> waitingNoted_;      // 2.144: the players waiting for the next launch, told to the administrator
    std::string goAttempt_;                   // 2.144: the attempt of the relay's GO (a return names it)
    bool resumeOk_ = false;                   // 2.144: a raid's relay resumes a lost link with the world kept
    coopnet::TestSeats tableSeen_;            // 2.80: the places at the last step played
    uint32_t awayBits_ = 0;                   // 2.80: the relay seats whose player is away (2.142: their character waits where it was)
    std::pair<int, int> boundPlace_{0, 0};    // the whole raid: the group shown and this computer's seat in it
    size_t shapeGroups_ = 0;
    std::vector<InputScript> scripts_;  // 2.70: a capture's seats (docs/BUILDING.md)
    raidmenu::Overlay overlay_;  // 2.75.5: the notifications and the raid's menu (no card opens by itself)
    raidchat::Chat chat_;              // 2.95: the raid's chat (docs/RAIDS.md §39)
    raidchatui::View chatView_;        // its drawing's state (focus, scroll, the history wrapped)
    bool chatBack_ = false;            // 2.95: this frame's Échap / B / Start closed the chat: no pause with that press
    bool chatLocalSaid_ = false;       // the local test's word written once in the chat
    const raid::TestSession* aiSession_ = nullptr;  // 2.95: whose simulated players' thoughts the chat follows
    botsui::OrderWheel wheel_;   // 2.79: the order wheel of a test (its orders ride on this player's frame)
    std::optional<std::pair<raid::bots::OrderKind, Vec2>> pendingOrder_;  // 2.79: given with the next frame
    contrib::View contribView_;  // 2.78: the « Tableau des contributions » over the menu (tabs, sort, details)
    contrib::View simContrib_;  // 2.79: the simulated raid's (its panel's « Contributions »): « Raid entier » first
    AsterionFigure contribFigure_;  // 2.79: the titan of the contributions table
    bool contribOpen_ = false;
    bool contribShown_ = false;  // 2.78: a capture opened it already
    bool fallSeen_ = false;      // 2.75.5: a gigaboss fell here: « Résultats du raid » in the menu
    std::string fallMore_;       // 2.75.5: when its results count (the menu's « Titan »)
    float pointerAt_ = -10.0f;   // 2.75.5: when the mouse last moved (the pointer shown, for the HUD's button)

    /// 2.77.4: whether a mouse move shows the pointer: near the closed chat's pill (a mouse-only zone while playing),
    /// while watching a group of the full raid's simulation (its ◀ ▶ buttons) or as a spectator (§42: the banner's).
    bool pointerWanted() const {
        if (sim_ && local_ < 0) return true;
        if (spectating() || bannerLayout_.panel.w > 0.0f) return true;
        if (chatView_.pill.w > 0.0f) {  // 2.95: near the closed chat's « Chat · T »
            const float m = g_.ui.s(40);
            const Rect p = chatView_.pill;
            if (Rect{p.x - m, p.y - m, p.w + 2 * m, p.h + 2 * m}.contains(g_.app.input().mousePos())) return true;
        }
        return false;
    }
    const raid::RaidRun* watchedRun_ = nullptr;  // 2.75.5: the run whose branch is watched (its zones, its links)
    uint32_t seenZones_ = 0, seenLinks_ = 0;
    bool arrivalChecked_ = false;  // 2.134: the Montée's arrival films considered (HorlogerFilm::playArrival)
    arenaentry::Director arena_;   // titan 20 / Horloger 4: the arenas' transitions and entry films (display only)
    const raid::RaidRun* arenaRun_ = nullptr;  // the run arena_ follows
    int shownZone_ = -1, shownFollow_ = -1;   // the zone shown and the seat followed at the last zoneReady
    bool branchRead_ = false;    // 2.75.5: the branch's map read once (what was so then is no news)
    std::map<int, std::string> retake_;  // 2.75: zones to take back (a group fell there): zone → that group
    float branchAt_ = 0.0f;              // 2.75: when the branch's map is read again
    bool eventAsked_ = false, raidEndKnown_ = false;  // titan 13: the event's end read (the countdown)
    float raidEnd_ = 0.0f;                            // titan 13: the raid's second at which the event ends
    raid::ArenaCamera arenaCam_;   // 2.68: the camera of a gigaboss's arena (display only)
    std::vector<Rect> hudRects_;   // 2.68: what the HUD covers this frame (kept clear of the arrows)
    std::vector<Rect> arrowRects_;  // raid 2: the arrows on the border drawn this frame and their counts (the bubbles keep off them)
    std::vector<Rect> switchPills_;  // 2.131: the pills drawSwitches wrote over the world this frame (the arrows keep off them)
    std::vector<Rect> markLabels_;  // the labels of the gigaboss's marks drawn this frame (kept clear of the thoughts)
    Rect noticesArea_;              // the notifications' area at the last frame, and whether it showed any
    bool noticesShown_ = false;
    WorldView view_;
    AnimationSetPtr vents_;     // 2.68: the sheet of its vents
    std::map<std::string, AnimationSetPtr> markSheets_;  // raid « L'Horloger »: the marks' own sheets (BossMark::sheet)
    // 2.143 (display only): the bosses' next phases' sheets prefetched in the zone shown, checked 4 times a second.
    std::set<std::string> phaseSheetsAsked_;
    float phaseCheck_ = 0.0f;

    std::string ventsPath_;     // 2.69: whose (each gigaboss its own: rules().fx)
    float waiting_ = 0.0f, clock_ = 0.0f;
    std::string fail_, endReason_;
    struct Note {
        std::string text;
        Color c;
        float at;
    };
    std::vector<Note> notes_;
};

}  // namespace

std::unique_ptr<Scene> makeRaidGame(GameServices& g, RaidEntry entry) { return std::make_unique<RaidGameScene>(g, std::move(entry)); }

std::unique_ptr<Scene> makeRaidTest(GameServices& g, RaidTestSetup setup) { return std::make_unique<RaidGameScene>(g, std::move(setup)); }

std::unique_ptr<Scene> makeRaidSim(GameServices& g, RaidSimSetup setup) { return std::make_unique<RaidGameScene>(g, setup); }

std::unique_ptr<Scene> makeRaidTestJoin(GameServices& g, RaidTestJoin join) { return std::make_unique<RaidGameScene>(g, std::move(join)); }

}  // namespace cosmic
