// SOCIAL › Amis › « Regarder », a friend in a RAID (an instance of Asterion: a clan raid, a world event) or an online
// COOP room (docs/online/API.md §8.7 ter, docs/RAIDS.md §45, docs/COOP.md §11). A solo run streams itself
// (SpectateScene); a raid or a coop room runs on a relay, and this screen watches it there:
//
// * the server finds the room the friend plays in and gives a watch key (POST /spectate/{id}/room: the friendship,
//   blocks, « Mes amis peuvent me regarder jouer » and the presence checked), renewed every few seconds while it still
//   allows it; then a socket that only receives the game (NetCoopLink::kWatcherSeat): never an input, never a seat;
// * the game is re-simulated from the relay's history (quiet, a time budget per image), then followed live, exactly as
//   a raid's spectator does it (raid::RaidRun with the branch's state of each step; a coop room's GameWorld);
// * the camera follows the friend; ◀ ▶ (Q / E, LB / RB) the other players of the group (only those who let their
//   friends watch them), « Caméra libre » (arrows, stick, wheel); the bar says whom you watch and what is played;
// * « Quitter », Échap or B go back to SOCIAL; the room's game over, the friend gone, the group wiped: it says so, then
//   goes back by itself.
//
// The players watched are never told (the server and the room tell nobody). Every text is measured into the room left
// by what is placed before it. LAN coop has no server: it cannot be watched.

#include <algorithm>
#include <chrono>
#include <cmath>

#include "engine/core/DiagState.h"
#include "engine/core/Application.h"
#include "engine/rendering/HudArt.h"
#include "engine/core/I18n.h"
#include "engine/core/Log.h"
#include "game/GameServices.h"
#include "game/coop/CoopProtocol.h"
#include "game/coop/CoopTransport.h"
#include "game/coop/NetCoopLink.h"
#include "game/gameplay/GameRenderer.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/Hud.h"
#include "game/gameplay/InputFrame.h"
#include "game/online/LevelFingerprint.h"
#include "game/online/RoomWatch.h"
#include "game/powers/PowerKeys.h"
#include "game/raid/Difficulty.h"
#include "game/raid/RaidBranch.h"
#include "game/raid/RaidRun.h"
#include "ui/online/OnlineWidgets.h"
#include "ui/online/RaidHud.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/FpsPill.h"
#include "ui/screens/RaidSpectator.h"

namespace cosmic {

namespace {

using namespace roomwatch;

constexpr double kCatchUpBudgetMs = 12.0;  // per image: the history re-simulated (quiet) before the game is shown
constexpr uint32_t kBehind = 36;           // steps behind the relay beyond which it plays a little faster
constexpr uint32_t kFarBehind = 3 * 120;   // beyond this, quietly to live (a slow computer, back from a cut)
constexpr float kReturnAfter = 6.0f;       // an end said, then back to SOCIAL
constexpr float kLostAfter = 15.0f;        // nothing from the server for this long: « connexion perdue »
const Color kLive{255, 77, 109, 255};

/// Never below 11.5 pixels (small windows).
float fz(const UIContext& ui, float size) { return std::max(size, 11.5f / ui.s(1.0f)); }

/// A view of `zoom` centred on `c` (the free camera's formula, raidspec::Spectator::view).
WorldView centred(Vec2 c, float zoom, int w, int h) {
    WorldView v;
    v.screenW = std::max(1, w);
    v.screenH = std::max(1, h);
    v.scale = static_cast<float>(v.screenH) / Camera::kViewHeight * zoom;
    v.topLeft = c - Vec2{static_cast<float>(v.screenW), static_cast<float>(v.screenH)} * (0.5f / v.scale);
    return v;
}

class RoomSpectateScene : public Scene {
public:
    RoomSpectateScene(GameServices& g, std::string playerId, std::string name, std::string avatar)
        : g_(g), ui_(g), playerId_(std::move(playerId)), name_(std::move(name)), avatar_(std::move(avatar)) {
        ui_.avatarsOpenProfile = false;
    }
    ~RoomSpectateScene() override { closeLink(); }

    void onEnter() override {
        diag::setContext("mode", "room_spectate");  // 2.132: for the reports (DiagState.h)
        ask();
        g_.ui.setFocus("roomwatch/quit");
    }

    void onExit() override {
        diag::clearContext("mode");
        closeLink();
        dropWorld();
        g_.app.input().clearPowerSlotKeys();
        g_.app.audio().stopAmbience(600);
        g_.playMusic("music/menu_theme.ogg");  // the music of SOCIAL again
    }

    void update(float dt) override {
        // The watch key's renewals keep to the wall clock (a slow image never makes it lapse at the room).
        clock_ = std::chrono::duration<float>(std::chrono::steady_clock::now() - started_).count();
        sinceAnswer_ += dt;
        if (stop_ != Stop::None) {
            if (stopReturns(stop_) && clock_ - stoppedAt_ >= kReturnAfter) leave();
            return;  // the last image stays, still
        }
        if (!problem_.empty()) return;  // a level or a version that differs: said, nothing more is asked
        if (!asking_ && clock_ >= askAt_) ask();
        if (link_) updateLink(dt);
        if (stop_ != Stop::None) return;
        if (hasWorld()) {
            if (catching_) catchUp();
            else play(dt);
        }
        if (stop_ == Stop::None && hasWorld() && !catching_) updateCamera(dt);
    }

    void render(float) override {
        UIContext& ui = g_.ui;
        Renderer& r = g_.app.renderer();
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        HudArt art(ui.r(), ui.app().resources());
        if (free_ && watching()) ui.consumeNavigation(true, true);  // the arrows and the stick move the camera, never the focus
        const float W = ui.screenW(), H = ui.screenH();
        barH_ = std::max(ui.s(76), ui.s(fz(ui, 18)) * 4.2f);
        if (GameWorld* w = shown(); w && !catching_) {
            const float alpha = stop_ == Stop::None ? std::clamp(acc_ / kSimDt, 0.0f, 1.0f) : 1.0f;
            const WorldView view = viewOf(*w, r.width(), r.height(), alpha);
            RenderOptions opt;
            opt.lighting = g_.settings.graphics.dynamicLighting;
            opt.threats = hud_.threatProbe(*w, g_.settings.gameplay);
            renderer_.render(r, g_.app.resources(), *w, view, alpha, opt);
            r.setView(WorldView{});
            drawGameHud(*w, view);
        } else {
            art.flat({0, 0, W, H}, 0.0f, Color{6, 9, 20, 255});
        }
        {
            // 2.132: the FPS, off the bar at the bottom and the HUD; under the messages of the overlay.
            std::vector<Rect> taken{{0.0f, ui.screenH() - barH_, ui.screenW(), barH_}};
            for (int k = 0; k < Hud::kFadeBlocks; ++k) taken.push_back(hud_.drawn(k));
            fps_.layout(ui, g_.settings.graphics.showFps, taken);
        }
        drawBar();
        fps_.draw(ui);
        drawOverlay();
        if (ui.backPressed()) leave();
        ui.end();
    }

private:
    // ------------------------------------------------------------------ the server: the watch key

    void ask() {
        asking_ = true;
        askAt_ = clock_ + 4.0f;  // another try if nothing comes back (the callback sets the next one)
        Json body = Json::object();
        if (room_) {
            body["room"] = room_->room;
            body["key"] = room_->key;
        }
        g_.online.send("POST", "/api/v1/spectate/" + playerId_ + "/room", body, OnlineService::guard(life_, [this](const ApiResult& r) {
                           asking_ = false;
                           answer(r);
                       }));
    }

    void answer(const ApiResult& r) {
        if (stop_ != Stop::None || !problem_.empty()) return;
        if (!r.ok) {
            // Not (any more) a friend, blocked, the setting off, the presence hidden: the same answer whatever the reason.
            if (r.status == 403 || r.status == 404) return stopWith(Stop::Forbidden);
            if (r.status == 401 || !g_.online.loggedIn()) return stopWith(Stop::SignedOut);
            notice_ = r.status == 409 ? r.message : std::string();  // too many spectators: said, tried again
            askAt_ = clock_ + (r.status == 409 ? 10.0f : 3.0f);       // offline, the server busy: again soon
            return;
        }
        sinceAnswer_ = 0.0f;
        answered_ = true;
        notice_.clear();
        std::optional<Room> got = readRoom(r.data);
        if (!got) {
            // Not in a raid nor a coop room now. While watching, a short absence of the friend's game is forgiven (the
            // room keeps their seat); their game gone for good, or the room's game over (the link ended): the end.
            if (!everLive_) return stopWith(Stop::NotPlaying);
            if (++misses_ >= kMissesToStop || !link_) return stopWith(Stop::Over);
            askAt_ = clock_ + 4.0f;
            return;
        }
        misses_ = 0;
        everLive_ = true;
        const bool sameRoom = room_ && room_->room == got->room;
        const bool sameKey = sameRoom && room_->key == got->key;
        room_ = std::move(got);
        askAt_ = clock_ + static_cast<float>(room_->renewSeconds);
        if (!sameRoom || follow_ < 0 || !room_->followable(follow_)) setFollow(room_->friendSeat);
        if (!sameRoom) {
            // Another room (the friend went to the Cœur, a new coop game): another game to follow from its start.
            closeLink();
            dropWorld();
            connect();
        } else if (!sameKey || !link_) {
            // The same game (a key that lapsed, a link that died): the world is kept, the history given again is skipped.
            closeLink();
            connect();
        }
        teamInfo();
    }

    /// The spectator's socket (a fresh access token each time; nothing of this player is told to the room).
    void connect() {
        if (connecting_ || !room_) return;
        connecting_ = true;
        const std::string path = "/api/v1/spectate/" + playerId_ + "/room/socket?room=" + room_->room + "&key=" + room_->key;
        g_.online.freshAccess([this, path, life = std::weak_ptr<int>(life_)](const std::string& token, const std::string& url) {
            if (life.expired()) return;
            connecting_ = false;
            if (token.empty() || url.empty()) {
                askAt_ = std::min(askAt_, clock_ + 3.0f);
                return;
            }
            closeLink();
            link_ = std::make_unique<NetCoopLink>(makeWebSocketTransport(url + path, token), std::string(), 255, std::string());
            link_->start();
        });
    }

    void closeLink() {
        if (link_) link_->close();
        link_.reset();
    }

    void updateLink(float dt) {
        link_->update(dt);
        if (!link_->error().empty()) {
            // Not connected (the key lapsed meanwhile, the server unreachable): the server says what follows.
            closeLink();
            askAt_ = std::min(askAt_, clock_ + 1.0f);
            return;
        }
        if (!link_->endReason().empty()) {
            if (link_->endCode() == static_cast<int>(coopnet::EndReason::Rules)) return stopWith(Stop::Version);
            // The room's game ended, the key was not renewed, the friend left, the link died: the server says which.
            closeLink();
            askAt_ = clock_;
            return;
        }
        if (!link_->go() || !problem_.empty()) return;
        if (!hasWorld()) build();
        else if (link_->go()->attempt != attempt_) {
            dropWorld();  // a new game in the same room
            build();
        }
    }

    // ------------------------------------------------------------------ the game re-simulated

    bool hasWorld() const { return raid_ || world_; }
    GameWorld* shown() { return raid_ ? &raid_->world() : world_.get(); }

    void dropWorld() {
        raid_.reset();
        world_.reset();
        if (mounted_) g_.app.resources().popMount();
        mounted_ = false;
        attempt_.clear();
        tick_ = 0;
        catching_ = false;
        acc_ = 0.0f;
        serial_ = -1;
    }

    /// The game of the relay's GO, built as its players' games build it (the same branch or level, version, seed).
    void build() {
        const coopnet::GoInfo& go = *link_->go();
        ResourceManager& res = g_.app.resources();
        const float particles = g_.settings.graphics.particleQuality == 0 ? 0.4f : g_.settings.graphics.particleQuality == 1 ? 0.7f : 1.0f;
        WorldServices ws{res, g_.app.audio(), g_.content, nullptr, g_.settings.graphics.screenShake, particles};
        if (room_->raid()) {
            const raid::Branch* b = raid::Branch::builtin(room_->part);
            int difficulty = raid::kDifficultyDefault;  // titan 13: the event's, from the GO's hash
            if (!b || go.level != b->levelId() || !raid::readLevelHash(go.hash, b->levelHash(), difficulty))
                return problem("Ce raid se joue avec une autre version de la branche : mettez le jeu à jour.",
                               "La partie de " + name_ + " ne peut pas être rejouée à l'identique ici.");
            raid_ = std::make_unique<raid::RaidRun>(ws, *b, go.players);
            raid_->setDifficulty(difficulty);
            raid_->setSeed(static_cast<uint32_t>(go.seed ^ (go.seed >> 32)));  // Archives: as its players' games
            raid_->setRuleSeed(raid::RaidRun::ruleSeedOf(go.seed));  // le Cadran: its rooms' rules, as its players had them
            raid_->setCameraFollow(follow_);
            raid_->setQuiet(true);
            if (!raid_->begin(link_->raidStateAt(0), room_->startZone > 0 ? room_->startZone : raid::RaidRun::kArmory)) {
                raid_.reset();
                return problem("Impossible de charger la première zone du raid.", {});
            }
        } else {
            const std::string local = localLevel(go);
            if (local.empty()) return;  // problem() said why
            std::string err;
            auto level = g_.content.loadLevel(local, &err);
            if (!level) return problem("Chargement du niveau impossible.", err);
            if (room_->levelSource == "community" && fingerprintGameplay(g_.content, *level) != go.hash)
                return problem("Votre copie du niveau diffère de celle de " + name_ + ".", "Installez-le à nouveau depuis NIVEAUX EN LIGNE pour regarder sa partie.");
            if (const LevelEntry* e = g_.content.level(local); e && !e->assetRoot.empty()) {
                res.pushMount(e->assetRoot);
                mounted_ = true;
            }
            world_ = std::make_unique<GameWorld>(ws, WorldMode::Play);
            world_->setTeamSize(go.players);
            world_->setKeysPerSlot(true);
            world_->load(*level);
            world_->seedGameplay(go.seed);
            world_->setQuiet(true);
        }
        attempt_ = go.attempt;
        tick_ = 0;
        catching_ = true;
        builtAt_ = clock_;
        Log::info("Regarder : partie de {} ({}), {} pas à rattraper", name_, room_->kind, link_->available());
    }

    /// A coop room's level on this computer: the same version (campaign: its ranked fingerprint; community: its online
    /// id, published version and fingerprint), else "" and the problem said.
    std::string localLevel(const coopnet::GoInfo& go) {
        const Room& r = *room_;
        if (r.levelSource == "campaign") {
            const LevelFingerprint* fp = g_.online.fingerprints().get(g_.content, go.level);
            if (!fp || g_.content.campaignPlanetOf(go.level).empty()) {
                problem("Ce niveau n'est pas dans votre jeu.", "Mettez le jeu à jour pour regarder " + name_ + " jouer en coopération.");
                return {};
            }
            if (fp->hash != go.hash) {
                problem("Votre version du niveau diffère de celle de " + name_ + ".", "Mettez le jeu à jour pour regarder sa partie en coopération.");
                return {};
            }
            return go.level;
        }
        int installed = 0;
        for (const LevelEntry* e : g_.content.levels())
            if (const Json* c = g_.online.communityInstall(e->id); c && jstr(*c, "id") == go.level) {
                installed = jget<int>(*c, "version", 0);
                if (installed == r.levelVersion) return e->id;
            }
        onlineLevel_ = go.level;
        if (installed) problem("Vous n'avez pas la même version de ce niveau.", "Mettez-le à jour dans NIVEAUX EN LIGNE pour regarder " + name_ + " y jouer.");
        else problem("Ce niveau de la communauté n'est pas installé.", "Téléchargez-le dans NIVEAUX EN LIGNE pour regarder " + name_ + " y jouer.");
        return {};
    }

    /// One step of the relay's frames (false when the next one did not come yet).
    bool step() {
        if (!link_ || !link_->frameFor(tick_, frame_)) return false;
        if (raid_) {
            raid_->step(frame_.data(), static_cast<int>(frame_.size()), link_->raidStateAt(tick_), raid::HeartShared::unpack(link_->raidHeartAt(tick_)));
            raid_->takeReports();  // a spectator never reports anything
        } else {
            stepTeam(*world_, frame_.data(), static_cast<int>(frame_.size()), kSimDt);
        }
        ++tick_;
        return true;
    }

    /// The history, as fast as an image's budget allows (quiet), then the game shown.
    void catchUp() {
        const auto t0 = std::chrono::steady_clock::now();
        while (std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() < kCatchUpBudgetMs)
            if (!step()) break;
        // Caught up: the history given at the connection received (a moment) and played, within a few steps of the relay.
        if (!link_ || clock_ - builtAt_ < 0.75f || tick_ + 6 < link_->available()) return;
        catching_ = false;
        setQuiet(false);
        acc_ = 0.0f;
        Log::info("Regarder : partie de {} rattrapée au pas {}", name_, tick_);
        zoneReady();
        if (GameWorld* w = shown()) {
            spec_.start(w->camera().center());
            followAt_ = followPoint(*w);
        }
        checkEnd();
    }

    /// Live: at the game's pace, a little faster when the relay is ahead.
    void play(float dt) {
        const uint32_t avail = link_ ? link_->available() : tick_;
        bool waited = false;
        if (avail > tick_ + kFarBehind) {
            // Far behind the relay (a slow computer, back from a cut): quietly to a moment behind live, within an
            // image's budget, the world still shown.
            setQuiet(true);
            const auto t0 = std::chrono::steady_clock::now();
            while (stop_ == Stop::None && link_ && link_->available() > tick_ + kBehind &&
                   std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() < kCatchUpBudgetMs) {
                if (!step()) break;
                if (raid_ && raid_->zoneSerial() != serial_) zoneReady();
                checkEnd();
            }
            setQuiet(false);
            acc_ = 0.0f;
        } else {
            acc_ += dt;
            int steps = static_cast<int>(acc_ / kSimDt);
            acc_ -= static_cast<float>(steps) * kSimDt;
            if (avail > tick_ + kBehind) steps += 2;
            steps = std::min(steps, 12);
            for (int k = 0; k < steps && stop_ == Stop::None; ++k) {
                if (!step()) {
                    acc_ = 0.0f;  // waiting for the next frames
                    waited = true;
                    break;
                }
                if (raid_ && raid_->zoneSerial() != serial_) zoneReady();
                checkEnd();
            }
        }
        waiting_ = waited ? waiting_ + dt : 0.0f;
        lagLog_ += dt;
        if (lagLog_ >= 10.0f) {
            lagLog_ = 0.0f;
            Log::info("Regarder : pas {} montré, {} reçus du relais", tick_, link_ ? link_->available() : 0u);
        }
        if (GameWorld* w = shown()) {
            w->update(dt);
            const int seat = std::clamp(follow_, 0, w->teamSize() - 1);
            GameWorld::PlayerScope who(*w, seat);
            hud_.update(*w, dt);
            applyPowerSlotKeys(g_.app.input(), w->playerAt(seat), powerKeys_);
        }
    }

    /// No sound, no particle (the history, or a catch-up while live); nothing of the simulation changes.
    void setQuiet(bool on) {
        if (raid_) raid_->setQuiet(on);
        else if (world_) world_->setQuiet(on);
    }

    /// The end of what is watched: the coop level finished or failed, the raid group wiped.
    void checkEnd() {
        if (raid_) {
            if (raid_->wiped()) stopWith(Stop::Wiped);
            return;
        }
        if (!world_) return;
        if (world_->state() == WorldState::Completed) stopWith(Stop::Completed);
        else if (world_->state() == WorldState::Failed) stopWith(Stop::Failed);
    }

    /// A world shown (the start, a raid's zone changed, another player followed): its renderer and looks.
    void zoneReady() {
        GameWorld* w = shown();
        if (!w) return;
        serial_ = raid_ ? raid_->zoneSerial() : 0;
        renderer_.build(g_.app.renderer(), g_.app.resources(), *w);
        std::vector<Color> colors;
        for (int i = 0; i < w->teamSize(); ++i) colors.push_back(seatColor(i, raid_ != nullptr));
        renderer_.setTeamColors(colors);
        renderer_.setOpaquePlayers(follow_ >= 0 && follow_ < 32 ? 1u << follow_ : 0u);  // the player followed opaque
        hud_ = Hud{};
        hud_.setRaidView(raid_ != nullptr);
        // The HUD shows each power with this computer's key in this level (as the solo spectator and the replays do).
        powerKeys_ = levelPowerKeys(w->level(), g_.content, g_.settings.input, &g_.powerKeyOverrides);
        teamInfo();
    }

    /// The names over the players (the room's: « Joueur N » for those who do not let friends watch them).
    void teamInfo() {
        GameWorld* w = shown();
        if (!w || !room_) return;
        Hud::TeamInfo info;
        for (int i = 0; i < w->teamSize(); ++i) {
            info.names.push_back(room_->nameOf(i));
            info.colors.push_back(seatColor(i, raid_ != nullptr));
        }
        info.promptPlayer = std::max(0, follow_);
        hud_.setTeam(info);
    }

    // ------------------------------------------------------------------ the camera

    /// The player the camera follows (a raid: their zone's world is shown).
    void setFollow(int seat) {
        follow_ = seat;
        if (raid_) raid_->setCameraFollow(seat);
        if (raid_ && !catching_ && raid_->zoneSerial() != serial_) zoneReady();
        else if (hasWorld() && !catching_) {
            renderer_.setOpaquePlayers(seat >= 0 && seat < 32 ? 1u << seat : 0u);
            teamInfo();
        }
    }

    /// Whether a seat is in the game shown now (a held seat in play, down or away; never a free one).
    bool inGame(int seat) {
        if (raid_) {
            const GameWorld* zw = raid_->worldOf(raid_->zoneOf(seat));
            return zw && seat < zw->teamSize() && zw->member(seat).presence != GameWorld::Presence::Vacant &&
                   zw->member(seat).presence != GameWorld::Presence::Gone;
        }
        return world_ && seat >= 0 && seat < world_->teamSize() && world_->member(seat).presence != GameWorld::Presence::Gone;
    }

    void stepFollow(int dir) {
        if (!room_ || !hasWorld() || catching_) return;
        const int s = stepSeat(*room_, follow_, dir, [this](int k) { return inGame(k); });
        free_ = false;
        if (s >= 0) setFollow(s);
    }

    void toggleFree() {
        if (!hasWorld() || catching_) return;
        free_ = !free_;
        if (free_) {
            spec_.center = followAt_;
            spec_.zoom = 0.8f;
            g_.ui.setFocus("roomwatch/free");
        }
    }

    /// Where the player followed is (their soul when down), in the world shown.
    Vec2 followPoint(GameWorld& w) {
        if (follow_ < 0 || follow_ >= w.teamSize() || !w.coop()) return w.camera().center();
        const GameWorld::TeamMember& m = w.member(follow_);
        if (m.presence == GameWorld::Presence::Down) return m.soul;
        return w.playerAt(follow_).box.center();
    }

    void updateCamera(float dt) {
        InputManager& in = g_.app.input();
        if (in.menuPressed(Action::MenuTabNext)) stepFollow(+1);
        if (in.menuPressed(Action::MenuTabPrev)) stepFollow(-1);
        GameWorld* w = shown();
        if (!w) return;
        // A coop room's camera frames the whole team: here it follows the player chosen, eased.
        const Vec2 target = followPoint(*w);
        const float k = 1.0f - std::exp(-dt * 6.0f);
        followAt_ = followAt_ + (target - followAt_) * k;
        if (free_) spec_.move(in, dt, w->level().bounds);
    }

    WorldView viewOf(GameWorld& w, int width, int height, float alpha) {
        if (free_) return spec_.view(width, height);
        if (raid_) return w.camera().view(width, height, alpha);  // the game's own camera, on the player followed
        return centred(followAt_, 1.0f, width, height);
    }

    // ------------------------------------------------------------------ ends and problems

    void stopWith(Stop s) {
        if (stop_ != Stop::None) return;
        stop_ = s;
        stoppedAt_ = clock_;
        Log::info("Regarder : fin ({}) au pas {}", static_cast<int>(s), tick_);
        closeLink();
        g_.ui.setFocus("roomwatch/quit");
        if (s == Stop::NotPlaying || s == Stop::Forbidden || s == Stop::SignedOut || s == Stop::Version) dropWorld();
    }

    void problem(const std::string& title, const std::string& text) {
        problem_ = title;
        problemText_ = text;
        closeLink();
        dropWorld();
    }

    void leave(bool toOnlineLevels = false) {
        if (leaving_) return;
        leaving_ = true;
        closeLink();
        if (toOnlineLevels) g_.app.switchScene(makeOnlineLevels(g_, onlineLevel_), 0.4f);
        else g_.app.popScene();
    }

    // ------------------------------------------------------------------ drawing

    /// The game's HUD of the player followed (a raid: vitals, powers, the gigaboss; a coop room: the team panel), the
    /// names over the players, clear of the bar at the bottom.
    void drawGameHud(GameWorld& w, const WorldView& view) {
        if (w.cinematic().active() || w.state() != WorldState::Playing) return;
        UIContext& ui = g_.ui;
        GameplaySettings hs = raid_ ? raidhud::hudSettings(g_.settings.gameplay) : g_.settings.gameplay;
        hs.focusMode = false;
        hs.progressBar = 0;
        hs.showMessages = false;
        hs.focusMessages = false;
        hs.showInputHints = false;
        hs.hud[HudElement::Splits].visible = false;
        hs.hud[HudElement::Enemies].visible = false;  // placed for the game, not for this layout
        hs.hud[HudElement::Ambush].visible = false;
        const float W = ui.screenW(), H = ui.screenH();
        const Rect free{0, 0, W, H - barH_};
        const float m = ui.s(10);
        for (HudElement e : {HudElement::Vitals, HudElement::Powers, HudElement::Collectibles, HudElement::Timer}) hs.hud[e].custom = false;
        GameWorld::PlayerScope me(w, std::clamp(follow_, 0, w.teamSize() - 1));
        Rect vitals = hudVisible(hs, HudElement::Vitals) ? hud_.area(ui, w, HudElement::Vitals, hud_.place(ui, w, hs, HudElement::Vitals)) : Rect{};
        Rect powers = hudVisible(hs, HudElement::Powers) ? hud_.area(ui, w, HudElement::Powers, hud_.place(ui, w, hs, HudElement::Powers)) : Rect{};
        {
            // The boss gauge above the bar, never under the vitals or the powers.
            HudPlace& hp = hs.hud[HudElement::Boss];
            float k = std::clamp(hp.scale, HudLayout::kMinScale, HudLayout::kMaxScale);
            k = std::min(k, (free.w - 2 * m) / ui.s(912));
            hp.scale = std::max(HudLayout::kMinScale, k);
            hp.custom = true;
            hp.x = free.center().x / W;
            hp.y = (free.bottom() - m - ui.s(34) * hp.scale) / H;
            Rect boss = hud_.area(ui, w, HudElement::Boss, hud_.place(ui, w, hs, HudElement::Boss));
            if (boss.x < m || boss.right() > free.right() - m || (powers.w > 0.0f && boss.intersects(powers)) || (vitals.w > 0.0f && boss.intersects(vitals)))
                setHudVisible(hs, HudElement::Boss, false);
        }
        hud_.render(ui, w, view, nullptr, hs);
    }

    /// The bar at the bottom: the state (« EN DIRECT »), the friend's avatar, whom you watch and what is played (two
    /// lines), then ◀ ▶, « Caméra libre » and « Quitter » at the right; every piece measured, placed after the previous one.
    void drawBar() {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        const float W = ui.screenW(), H = ui.screenH();
        const Rect bar{0, H - barH_, W, barH_};
        art.gradientV({bar.x, bar.y - ui.s(24), bar.w, ui.s(24)}, Color{4, 7, 18, 0}, Color{4, 7, 18, 200});
        art.flat(bar, 0.0f, Color{4, 7, 18, 228});
        art.flat({bar.x, bar.y, bar.w, std::max(1.0f, ui.s(1.5f))}, 0.0f, ui.theme().border);
        const float m = ui.s(16), gap = ui.s(10), cy = bar.center().y;
        const float bf = fz(ui, 17);
        const float bh = std::min(barH_ - ui.s(16), std::max(ui.s(42), ui.s(bf) * 2.1f));
        float right = W - m;
        ui.pushId("roomwatch");
        // « Quitter » (Échap, B), always.
        {
            UIContext::ButtonStyle st;
            st.primary = true;
            st.fontSize = bf;
            const float bw = std::max(ui.s(120), ui.text().measure("Quitter", FontFace::Bold, ui.s(bf)).x + ui.s(36));
            if (ui.button("quit", {right - bw, cy - bh * 0.5f, bw, bh}, "Quitter", st)) leave();
            right -= bw + gap;
        }
        if (watching()) {
            // « Caméra libre » / « Caméra du joueur » (Entrée, A on it), then ◀ ▶ (Q / E, LB / RB): when they fit.
            UIContext::ButtonStyle st;
            st.fontSize = bf;
            const std::string label = free_ ? "Caméra du joueur" : "Caméra libre";
            const float cw = ui.text().measure(label, FontFace::Bold, ui.s(bf)).x + ui.s(32);
            const float aw = bh;
            if (right - (cw + gap + 2 * (aw + gap)) > m + ui.s(220)) {
                if (ui.button("free", {right - cw, cy - bh * 0.5f, cw, bh}, label, st)) toggleFree();
                right -= cw + gap;
                if (ui.button("next", {right - aw, cy - bh * 0.5f, aw, bh}, "▶", st)) stepFollow(+1);
                right -= aw + gap;
                if (ui.button("prev", {right - aw, cy - bh * 0.5f, aw, bh}, "◀", st)) stepFollow(-1);
                right -= aw + gap;
            }
        }
        ui.popId();
        // The chip: what is shown now.
        float x = m;
        std::string chip;
        Color chipColor = kLive;
        if (stop_ != Stop::None || !problem_.empty()) {
            chip = "TERMINÉ";
            chipColor = Color{120, 128, 150, 255};
            if (!stopReturns(stop_)) chip.clear();
        } else if (lost()) {
            chip = "CONNEXION PERDUE";
            chipColor = ui.theme().danger;
        } else if (watching()) {
            // Nothing new from the relay for a moment (it waits for a player, or nobody plays in the raid now).
            chip = waiting_ > 1.0f ? "\x1F" "direct|EN ATTENTE" : "EN DIRECT";
        }
        if (!chip.empty()) {
            const float cf = fz(ui, 14);
            const float dot = ui.s(5);
            const float cw = ui.text().measure(chip, FontFace::Bold, ui.s(cf)).x + dot * 2 + ui.s(28);
            const float ch = std::max(ui.s(28), ui.s(cf) * 1.7f);
            if (cw < (right - x) * 0.4f) {
                Rect c{x, cy - ch * 0.5f, cw, ch};
                art.panel(c, ch * 0.5f, chipColor.withAlpha(56));
                art.rim(c, ch * 0.5f, chipColor, ui.s(1.5f));
                if (chip != "EN DIRECT" || std::fmod(ui.time(), 1.2f) < 0.8f) art.dot({c.x + ui.s(12) + dot, c.center().y}, dot, chipColor);
                ui.label(chip, {c.x + ui.s(18) + dot * 2, c.center().y}, cf, Color::white(), Align::Left, FontFace::Bold, VAlign::Middle);
                x = c.right() + gap;
            }
        }
        // The friend's avatar.
        const float av = std::min(barH_ - ui.s(20), ui.s(44));
        if (av < (right - x) * 0.3f) {
            ui_.drawAvatar(avatar_.empty() ? "avatar_01" : avatar_, playerId_, {x, cy - av * 0.5f, av, av});
            x += av + gap;
        }
        const float room = right - gap - x;
        if (room <= ui.s(60)) return;
        // Line 1: whom the camera follows (or the free camera). Line 2: whose game it is and what is played.
        const float f1 = fz(ui, 18), f2 = fz(ui, 15);
        const float h1 = ui.text().measure("Ag", FontFace::Bold, ui.s(f1)).y, h2 = ui.text().measure("Ag", FontFace::Body, ui.s(f2)).y;
        const float lineGap = ui.s(4);
        const float top = cy - (h1 + lineGap + h2) * 0.5f;
        const float y1 = top + h1 * 0.5f, y2 = top + h1 + lineGap + h2 * 0.5f;
        if (watching() && free_) {
            ui.label(ui.elide("Caméra libre (flèches, stick, molette)", FontFace::Bold, f1, room), {x, y1}, f1, ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
        } else if (watching() && room_) {
            const std::string lead = "Vous regardez";
            const float lw = ui.text().measure(lead, FontFace::Bold, ui.s(f1)).x + ui.s(8);
            if (lw < room * 0.6f) {
                ui.label(lead, {x, y1}, f1, ui.theme().textDim, Align::Left, FontFace::Bold, VAlign::Middle);
                i18n::Verbatim v;  // a pseudonym as its player chose it (« Joueur N » for a player who hides theirs)
                const std::string who = room_->nameOf(follow_);
                ui.label(ui.elide(who, FontFace::Bold, f1, room - lw), {x + lw, y1}, f1, seatColor(follow_, room_->raid()), Align::Left, FontFace::Bold,
                         VAlign::Middle);
            }
        } else {
            const std::string title = !answered_ ? "Recherche de la partie de " + name_ + "…" : catching_ ? "Chargement de la partie…" : name_;
            i18n::Verbatim v(answered_ && !catching_ && hasWorld());
            ui.label(ui.elide(title, FontFace::Bold, f1, room), {x, y1}, f1, ui.theme().text, Align::Left, FontFace::Bold, VAlign::Middle);
        }
        if (!room_) return;
        // « Lyra · En raid · Asterion, BRAS DROIT, zone 3 (Biceps de basalte) » (the friend, next to their avatar), each piece
        // after the previous one.
        float px = x;
        const float end = x + room;
        auto piece = [&](const std::string& text, bool verbatim, Color c) {
            if (px >= end - ui.s(20)) return false;
            i18n::Verbatim v(verbatim);
            const std::string shownText = ui.elide(text, FontFace::Body, f2, end - px);
            const float w = ui.text().measure(shownText, FontFace::Body, ui.s(f2)).x;
            ui.label(shownText, {px, y2}, f2, c, Align::Left, FontFace::Body, VAlign::Middle);
            px += w;
            return true;
        };
        const Playing p = playingOf(*room_);
        if (piece(name_, true, ui.theme().text) && piece(" · ", true, ui.theme().textDim) && piece(p.prefix, false, Color{255, 120, 140, 255}))
            piece(p.title, p.verbatim, ui.theme().text);
    }

    bool lost() const { return answered_ && sinceAnswer_ > kLostAfter && stop_ == Stop::None; }
    /// The game is shown and followed live (not loading, not ended).
    bool watching() const { return stop_ == Stop::None && hasWorld() && !catching_; }

    /// In the middle: why nothing is shown (searching, loading, a problem, an end, a lost connection), sized to its
    /// measured text, with its button under it when there is one.
    void drawOverlay() {
        UIContext& ui = g_.ui;
        HudArt art(ui.r(), ui.app().resources());
        std::string title, text;
        Color tc = ui.theme().text;
        bool levelButton = false;
        if (!problem_.empty()) {
            title = problem_;
            text = problemText_;
            tc = ui.theme().warm;
            levelButton = !onlineLevel_.empty();
        } else if (stop_ != Stop::None) {
            const StopText st = stopText(stop_, name_);
            title = st.title;
            text = st.text;
            if (stopReturns(stop_)) {
                const int left = std::max(1, static_cast<int>(std::ceil(kReturnAfter - (clock_ - stoppedAt_))));
                text += (text.empty() ? "" : " ") + std::string("Retour à SOCIAL dans ") + std::to_string(left) + " s.";
            } else {
                tc = ui.theme().warm;
            }
        } else if (lost()) {
            title = "Connexion perdue";
            text = "Le serveur ne répond plus. Nouvel essai en cours…";
            tc = ui.theme().danger;
        } else if (!notice_.empty()) {
            title = notice_;
        } else if (!hasWorld()) {
            title = !answered_ ? "Recherche de la partie de " + name_ + "…" : "Connexion à la partie de " + name_ + "…";
        } else if (catching_) {
            title = "Chargement de la partie…";
            const uint32_t total = link_ ? std::max<uint32_t>(1, link_->available()) : 1;
            text = "Sa partie est rejouée depuis son début : " + std::to_string(std::min<uint32_t>(100, tick_ * 100 / total)) + " %.";
        } else {
            return;
        }
        const float W = ui.screenW(), H = ui.screenH() - barH_;
        const float pad = ui.s(28);
        const float w = std::min(W - ui.s(80), ui.s(820));
        const float inner = w - 2 * pad;
        const float tf = ui.fitFont(title, FontFace::Bold, fz(ui, 26), inner, 0.7f);
        const Vec2 tsz = ui.text().measureWrapped(title, FontFace::Bold, ui.s(tf), inner);
        const float bf = fz(ui, 16);
        const Vec2 bsz = text.empty() ? Vec2{} : ui.text().measureWrapped(text, FontFace::Body, ui.s(bf), inner);
        const float btnH = std::max(ui.s(44), ui.s(fz(ui, 18)) * 2.1f);
        const float h = pad + tsz.y + (text.empty() ? 0.0f : ui.s(12) + bsz.y) + (levelButton ? ui.s(20) + btnH : 0.0f) + pad;
        Rect box{(W - w) * 0.5f, std::max(ui.s(20), (H - h) * 0.5f), w, h};
        art.panel(box, ui.s(16), Color{8, 13, 30, 236});
        art.rim(box, ui.s(16), ui.theme().border, ui.s(1.4f));
        float y = box.y + pad;
        {
            i18n::Verbatim v(false);
            ui.labelWrapped(title, {box.x + pad, y}, inner, tf, tc);
        }
        y += tsz.y;
        if (!text.empty()) {
            y += ui.s(12);
            ui.labelWrapped(text, {box.x + pad, y}, inner, bf, ui.theme().textDim);
            y += bsz.y;
        }
        if (levelButton) {
            y += ui.s(20);
            const std::string label = "Ouvrir NIVEAUX EN LIGNE";
            const float lw = std::min(inner, ui.text().measure(label, FontFace::Bold, ui.s(fz(ui, 18))).x + ui.s(48));
            UIContext::ButtonStyle st;
            if (ui.button("roomwatch/level", {box.x + (box.w - lw) * 0.5f, y, lw, btnH}, label, st)) leave(true);
        }
    }

    GameServices& g_;
    OnlineUi ui_;
    std::string playerId_, name_, avatar_;
    std::shared_ptr<int> life_ = std::make_shared<int>(0);

    std::optional<Room> room_;
    std::unique_ptr<NetCoopLink> link_;
    bool asking_ = false, connecting_ = false, answered_ = false, everLive_ = false, leaving_ = false;
    int misses_ = 0;
    std::chrono::steady_clock::time_point started_ = std::chrono::steady_clock::now();
    float clock_ = 0.0f, askAt_ = 0.0f, sinceAnswer_ = 0.0f, stoppedAt_ = 0.0f;
    Stop stop_ = Stop::None;
    std::string problem_, problemText_, onlineLevel_, notice_;

    std::unique_ptr<raid::RaidRun> raid_;
    std::unique_ptr<GameWorld> world_;
    bool mounted_ = false;
    std::string attempt_;
    uint32_t tick_ = 0;
    bool catching_ = false;
    float acc_ = 0.0f, builtAt_ = 0.0f, waiting_ = 0.0f, lagLog_ = 0.0f;
    int serial_ = -1;
    std::vector<InputFrame> frame_;
    GameRenderer renderer_;
    Hud hud_;
    FpsPill fps_;  // 2.132: « Afficher les FPS »
    PowerKeyMap powerKeys_;

    int follow_ = -1;
    bool free_ = false;
    raidspec::Spectator spec_;
    Vec2 followAt_;
    float barH_ = 76.0f;
};

}  // namespace

std::unique_ptr<Scene> makeRoomSpectate(GameServices& g, const std::string& playerId, const std::string& name, const std::string& avatar) {
    return std::make_unique<RoomSpectateScene>(g, playerId, name, avatar);
}

}  // namespace cosmic
