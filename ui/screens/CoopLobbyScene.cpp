// 2.62: « COOPÉRATION », the lobby of a team (docs/COOP.md, mockup screen 1): the level,
// the 2 or 3 players, the rules of the team. On one PC: player 1 plays with the keyboard and
// the mouse (and a gamepad if it chooses one), players 2 and 3 take a place by pressing Start
// or A on their own gamepad, and leave it with B. Every text is measured and placed one after
// the other (fitted, wrapped or shortened): nothing overlaps.
// 2.63.5: the community levels installed from Cosmic Online too (docs/COOP.md § 9). A player of a room who does not have its level (or not that version)
// gets it before « Prêt »: downloaded from Cosmic Online, or sent by the PC that hosts on the
// local network (bounded, SHA-256 checked off the main thread), then its fingerprint compared:
// a game never starts with two versions of a level.
// 2.121 (docs/COOP.md § 12, § 14): every level — the campaign planet by planet (locked as in solo, by this
// PC's progression: in a room, the host's), the community's —; a room public or private (« Salons
// publics »); the host cancels an invitation; « Invitations reçues » shows each invitation once, and an
// administrator's invitations to a test of a raid (« Accepter et rejoindre », « Refuser »).
// 2.145 (docs/COOP.md § 17): the level at the top, for everyone — its preview, its name, where it comes from, its
// difficulty and this player's solo record —, in a room always the room's (never this PC's choice); « Choisir le
// niveau » for whoever chooses it opens ONE list (the campaign planet by planet, then the community; a search; the
// current level marked), every other player sees who chooses. The choice is kept by its key (a list read again never
// moves it), remembered for the next time (Progression::coopLevel), and a window open takes every input (nothing
// behind it reacts: the shoulders, a click, the focus). « Prêt » is the relay's word; READY and START say the level
// they are for (kFeatureLevelCheck): a level changed meanwhile never starts by mistake.

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <future>
#include <map>
#include <set>
#include <utility>

#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Tasks.h"
#include "engine/input/LocalPad.h"
#include "engine/rendering/Renderer.h"
#include "game/GameServices.h"
#include "game/coop/CoopLevels.h"
#include "game/coop/LanHost.h"
#include "game/coop/LobbyNova.h"
#include "game/coop/NetCoopLink.h"
#include "game/coop/NetSocket.h"
#include "game/levels/DifficultyRating.h"
#include "game/levels/LevelPreload.h"
#include "game/levels/LevelTimer.h"
#include "game/online/LevelFingerprint.h"
#include "game/cosmetics/SuitRecolor.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/gameplay/InputFrame.h"
#include "game/online/Replay.h"
#include "game/progression/Progression.h"
#include "packaging/PackageImporter.h"
#include "ui/widgets/CosmicFrame.h"
#include "ui/widgets/Glyphs.h"
#include "ui/online/OnlineWidgets.h"
#include "ui/screens/CoopGameScene.h"
#include "ui/screens/LevelPowerKeysScene.h"
#include "ui/screens/Navigation.h"
#include "ui/online/RaidWidgets.h"
#include "ui/screens/CoopLobbyParts.h"
#include "ui/screens/RaidTestAnswer.h"
#include "ui/screens/Thumbnail.h"
#include "ui/widgets/ExtremeFrame.h"

namespace cosmic {

namespace {

/// The packages downloaded from Cosmic Online (NIVEAUX EN LIGNE, this lobby).
fs::path downloadsDir() { return Paths::userDir() / "online" / "downloads"; }

/// A Cosmic Online id as the relay gives it (never trusted: it goes into a path).
bool onlineId(const std::string& s) {
    if (s.size() != 36) return false;
    for (char c : s)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || c == '-')) return false;
    return true;
}

struct Rule {
    const char* title;
    const char* text;
    Color color;
};

const Rule kRules[] = {
    {"Pas de coups entre alliés", "Attaques et pouvoirs ne touchent que les ennemis, jamais un coéquipier.", {62, 230, 214, 255}},
    {"Joueurs traversables",
     "On se traverse sans se pousser : un allié ne bloque jamais le passage et ne sert pas d'appui (règles de coopération 2 et suivantes).",
     {62, 230, 214, 255}},
    {"Réanimation", "Un joueur à terre laisse son âme sur son dernier endroit sûr : un allié maintient « Interagir » 2 s près d'elle pour le relever (relâcher l'interrompt). 2 réanimations par équipe et par tentative.",
     {255, 210, 122, 255}},
    {"Tous à terre en même temps", "La tentative s'arrête, comme en solo ; elle compte dans la course à la vérification.", {255, 143, 163, 255}},
    {"Déconnexion",
     "Le joueur passe en veille (intouchable, ne gêne personne) ; 60 s pour revenir près de l'équipe. Sinon l'équipe continue, classée « incomplète ».",
     {201, 179, 255, 255}},
    {"Un périphérique par joueur",
     "Chacun a le sien et ses propres touches (profils J1, J2, J3, gardés d'une partie à l'autre) ; le clavier et la souris vont ensemble, à un seul "
     "joueur. Une manette débranchée en partie met tout en pause, chrono compris.",
     {124, 240, 168, 255}},
    {"Caméra commune", "Elle cadre toute l'équipe ; un joueur hors de l'écran depuis 3 s revient près de l'allié le plus proche.", {201, 211, 238, 255}},
};

class CoopLobbyScene : public Scene {
public:
    CoopLobbyScene(GameServices& g, std::optional<CoopSetup> previous, std::string wanted)
        : g_(g), previous_(std::move(previous)), wantedLevel_(std::move(wanted)) {}

    ~CoopLobbyScene() override { g_.app.input().setReservedPads({}); }

    void onEnter() override {
        startLevelSearch();
        // 2.65: player 1 starts with the keyboard and the mouse; the team of the game just played
        // keeps its devices (a pad unplugged since then: its player 2 or 3 leaves the place).
        team_ = LocalTeamDevices();
        if (previous_ && previous_->mode == CoopSetup::Mode::SamePc) {
            std::vector<LocalDevice> devices;
            for (const CoopSeat& s : previous_->seats) {
                if (s.device == CoopSeat::Device::Pad && s.padNumber > 0) devices.push_back(LocalDevice::gamepad(s.padNumber));
                else if (s.device == CoopSeat::Device::Keyboard) devices.push_back(LocalDevice::keyboard());
                else devices.push_back(LocalDevice::none());
            }
            team_.set(devices);
            dropGonePads();
            wantedLevel_ = previous_->levelId;
        }
        if (previous_ && previous_->mode != CoopSetup::Mode::SamePc) {
            // A network game just left: the same mode, and the way back into it (60 s).
            mode_ = previous_->mode == CoopSetup::Mode::Lan ? 1 : 2;
            wantedLevel_ = previous_->levelId;
        }
        nova_ = g_.app.resources().animation("animations/nova.json");
        anim_.setSet(nova_);
        anim_.play("idle", true);
        for (Animator& a : novaAnims_) {  // 2.146: each card's Nova its own clip
            a.setSet(nova_);
            a.play("idle", true);
        }
        g_.ui.setFocus("coop/play");
        if (!joinRoom_.empty()) {
            // 0305: the pause's « Invitation reçue »: the run left for this room, joined at once (online).
            mode_ = 2;
            connectRoom(joinRoom_, 255);
            joinRoom_.clear();
        }
    }

    /// 2.145 (coopLobbyView): what it shows.
    CoopLobbyView view() const { return {levelsLoaded_, chosenKey_, mode_, picking_, pickKey_}; }

    /// 0305 (makeCoopRoomJoin): the online room to join as soon as the lobby opens.
    void joinOnEnter(std::string room) { joinRoom_ = std::move(room); }

    void onExit() override { g_.app.input().setReservedPads({}); }

    void update(float dt) override {
        bg_.update(dt);
        t_ += dt;
        anim_.update(dt);
        if (levelsFuture_.valid() && levelsFuture_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            if (auto l = task::take(levelsFuture_, "Liste des niveaux de la coopération")) levels_ = std::move(*l);  // failed: as before
            levelsLoaded_ = true;
            resolveChoice();  // 2.145: the level chosen stays chosen when the list is read again (a level installed)
        }
        if (picking_ && !canChooseLevel()) closePicker();  // 2.145: no longer this player's choice (the game started…)
        if (inviting_ && !(link_ && mode_ == 2)) inviting_ = false;
        if (mode_ == 0) watchPads(dt);
        else g_.localTeam.clear();
        if (keysNoteTimer_ > 0.0f) keysNoteTimer_ -= dt;
        updateNet(dt);
        updateLobbyPlay(dt);
        // 2.143 (docs/PERFORMANCE.md « Écrans sans à-coup »): the level a game would play from here, read ahead by a worker
        // (the game takes it instead of reading its file when it opens).
        preload_.want(levelToPreload());
    }

    /// 2.146 (docs/COOP.md § 18): the cards' Novas — this player's moved by its keys (or its gamepad) while it plays
    /// with it, the others' from the relay (POSE); a seat become ready spins with sparkles; the room's countdown.
    void updateLobbyPlay(float dt) {
        if (!link_ || !link_->connected() || link_->watcher() || mode_ == 0) {
            playing_ = false;
            countdownEnd_ = -1.0f;
            return;
        }
        const int me = link_->seat();
        if (link_->lobbyRevision() != lobbyRev_) {
            lobbyRev_ = link_->lobbyRevision();
            const Json& lobby = link_->lobby();
            const int cd = jget<int>(lobby, "countdown", -1);
            countdownEnd_ = cd >= 0 ? t_ + static_cast<float>(std::min(cd, 10000)) / 1000.0f : -1.0f;
            std::array<int, 3> now{-1, -1, -1};
            for (const auto& seat : jfield(lobby, "seats", Json::array())) {
                const int k = jget<int>(seat, "seat", -1);
                if (k >= 0 && k < 3) now[static_cast<size_t>(k)] = jget<bool>(seat, "ready", false) ? 1 : 0;
            }
            for (size_t k = 0; k < 3; ++k) {
                if (seen_[k] == 0 && now[k] == 1) {  // « Prêt »: a whole turn and sparkles, on every computer
                    burstAt_[k] = t_;
                    novas_[k].spin();
                }
                if (now[k] < 0) novas_[k] = LobbyNova{};
                seen_[k] = now[k];
            }
        }
        for (const NetCoopLink::Pose& p : link_->takePoses())
            if (p.seat >= 0 && p.seat < 3 && p.seat != me) {
                novas_[static_cast<size_t>(p.seat)].remote(p.flags, p.x, p.event);
                novas_[static_cast<size_t>(p.seat)].touch(t_);
            }
        if (me >= 0 && me < 3) {
            LobbyNova& n = novas_[static_cast<size_t>(me)];
            const InputManager& in = g_.app.input();
            if (playing_ && in.menuPressed(Action::MenuBack)) {
                playing_ = false;  // the buttons again (this press goes no further: render() reads backEaten_)
                backEaten_ = true;
            }
            if (playing_ && !playFirstFrame_) {
                const float move = (in.held(Action::MoveRight) ? 1.0f : 0.0f) - (in.held(Action::MoveLeft) ? 1.0f : 0.0f);
                n.control(move, in.menuPressed(Action::Jump), in.held(Action::MoveDown), in.menuPressed(Action::Attack));
            } else {
                n.control(0.0f, false, false, false);
            }
            playFirstFrame_ = false;
            uint8_t flags = 0, event = 0;
            int8_t x = 0;
            if (link_->lobbySupported() && n.poseToSend(t_, flags, x, event)) link_->sendPose(flags, x, event);
        }
        for (size_t k = 0; k < 3; ++k) {
            novas_[k].update(dt, ceilings_[k]);
            novaAnims_[k].play(novas_[k].clip());
            novaAnims_[k].update(dt);
        }
    }

    /// 2.143: the level chosen here, or the room's once it is on this PC ("" : none yet).
    std::string levelToPreload() const {
        if (link_) return room_ == Room::Ready ? roomLocal_ : std::string{};
        const CoopLevel* l = chosenLevel();
        return l ? l->id : std::string{};
    }

    // ------------------------------------------------------------------ levels

    /// The search of the levels (campaign, community installs), off the main thread.
    void startLevelSearch() {
        levelsFuture_ = COSMIC_ASYNC([&content = g_.content, installs = g_.online.communityInstalls(), dir = downloadsDir()] {
            return findCoopLevels(content, installs, dir);
        });
    }

    /// 2.121: why a level is locked for this PC's player ("" : open), as the solo game locks it.
    std::string lockOf(const CoopLevel& l) const { return coopLockReason(l, g_.progression, g_.content); }

    /// The first open level: the campaign's, else the community's (-1 if none).
    int firstOpen() const {
        const auto lock = [this](const CoopLevel& l) { return lockOf(l); };
        const int campaign = firstOpenCoopLevel(levels_, false, lock);
        return campaign >= 0 ? campaign : firstOpenCoopLevel(levels_, true, lock);
    }

    /// 2.145: the level chosen, found again by its key each time the list is read (a level installed never moves the
    /// choice to another one): this session's choice, else the level asked for (a game just played, « Jouer en coop »),
    /// else the last one chosen (the progression), else the first open level. Never a locked one (2.121).
    void resolveChoice() {
        level_ = -1;
        for (const std::string& key : {chosenKey_, wantedLevel_, g_.progression.coopLevel}) {
            if (key.empty()) continue;
            const int i = findCoopLevel(levels_, key);
            if (i >= 0 && lockOf(levels_[static_cast<size_t>(i)]).empty()) {
                level_ = i;
                break;
            }
        }
        if (level_ < 0) level_ = firstOpen();
        if (level_ >= 0) chosenKey_ = coopLevelKey(levels_[static_cast<size_t>(level_)]);
    }

    /// 2.145: this PC's choice (alone, on this PC, the local network's host: update() gives it to the relay), kept for
    /// the next time.
    void choose(int index) {
        if (index < 0 || index >= static_cast<int>(levels_.size())) return;
        level_ = index;
        chosenKey_ = coopLevelKey(levels_[static_cast<size_t>(index)]);
        if (g_.progression.coopLevel != chosenKey_) {
            g_.progression.coopLevel = chosenKey_;
            g_.progression.save();
        }
    }

    /// 2.145: whether this player chooses the level: alone or on this PC, always; on the local network, the PC that
    /// hosts (before the game); online, the room's host or an administrator seated in it (the server checks it again).
    bool canChooseLevel() const {
        if (!link_) return true;
        if (mode_ == 2) return mayChangeRoomLevel();
        const Json& lobby = link_->lobby();
        return host_ != nullptr && !(lobby.is_object() && jget<bool>(lobby, "started", false));
    }

    /// 2.145: the same level for the relay (its title aside: a campaign level's is the server's).
    static bool sameLevel(const coopnet::RoomLevel& a, const coopnet::RoomLevel& b) {
        return a.source == b.source && a.id == b.id && a.hash == b.hash && a.version == b.version;
    }

    /// 2.145: a change of the level on its way: online, the server has not answered yet, or its LOBBY has not said the new
    /// level yet; on the local network, this PC's relay has not said the level chosen yet.
    bool levelChanging() const {
        if (levelBusy_) return true;
        if (wantedRoom_ && !sameLevel(*wantedRoom_, roomLevel_)) return true;
        return host_ && link_ && link_->connected() && !roomLevel_.id.empty() && !sameLevel(hosted_, roomLevel_);
    }

    /// 2.145: what the relay says of this game's seat (« Prêt »), never what this game asked last.
    bool readyInRoom() const {
        if (!link_ || !link_->lobby().is_object()) return false;
        for (const auto& s : jfield(link_->lobby(), "seats", Json::array()))
            if (jget<int>(s, "seat", -1) == link_->seat()) return jget<bool>(s, "ready", false);
        return false;
    }

    /// 2.145: the name of the room's host (the relay's word; "" before it said it).
    std::string roomHostName() const {
        if (!link_ || !link_->lobby().is_object()) return {};
        for (const auto& s : jfield(link_->lobby(), "seats", Json::array()))
            if (jget<int>(s, "seat", -1) == 0) return jstr(s, "name").substr(0, 24);
        return {};
    }

    /// 2.145: the level the banner shows — this PC's choice, or in a room the room's (never this PC's choice while it
    /// connects: `waiting` until the relay says it).
    struct Shown {
        const CoopLevel* level = nullptr;  // on this PC
        bool room = false, waiting = false;
    };
    Shown shownLevel() const {
        Shown s;
        if (!link_) {
            s.level = chosenLevel();
            return s;
        }
        s.room = true;
        s.waiting = roomLevel_.id.empty();
        if (room_ == Room::Ready)
            for (const CoopLevel& l : levels_)
                if (l.id == roomLocal_) s.level = &l;
        return s;
    }

    /// 2.145: the key of the level chosen now (the room's in a room, "" while it is not on this PC).
    std::string currentKey() const {
        if (!link_) return chosenKey_;
        const Shown s = shownLevel();
        return s.level ? coopLevelKey(*s.level) : std::string();
    }

    void openPicker() {
        if (!canChooseLevel() || levels_.empty()) return;
        picking_ = true;
        pickQuery_.clear();
        pickKey_ = currentKey();
        if (pickKey_.empty()) pickKey_ = chosenKey_;
        pickFocus_ = true;
    }

    void closePicker() {
        picking_ = false;
        pickQuery_.clear();
        g_.ui.stopEditing();
        focusChooser_ = true;  // back on « Choisir le niveau »
    }

    /// 2.145: the level picked (a line chosen, or « Choisir ce niveau »): online, the room's level for every player (the
    /// server checks it; kept as this PC's choice once it took it); otherwise this PC's choice.
    void confirmPick(const std::string& key) {
        const int i = findCoopLevel(levels_, key);
        if (i < 0 || !lockOf(levels_[static_cast<size_t>(i)]).empty() || !canChooseLevel()) return;
        closePicker();
        if (link_ && mode_ == 2) changeRoomLevel(levels_[static_cast<size_t>(i)]);
        else choose(i);
    }

    // ------------------------------------------------------------------ network

    std::string myName() const { return g_.online.loggedIn() ? g_.online.username() : "Joueur"; }

    const CoopLevel* chosenLevel() const {
        return level_ >= 0 && level_ < static_cast<int>(levels_.size()) ? &levels_[static_cast<size_t>(level_)] : nullptr;
    }

    std::string levelHash(const std::string& id) {
        const LevelFingerprint* fp = g_.online.fingerprints().get(g_.content, id);
        return fp ? fp->hash : std::string(64, '0');
    }

    /// What the relay is told of a level: a community level by its online id and version.
    coopnet::RoomLevel roomLevelOf(const CoopLevel& l) {
        coopnet::RoomLevel r;
        r.title = l.name.substr(0, 80);
        if (l.community) {
            r.source = "community";
            r.id = l.communityId;
            r.hash = l.hash;
            r.version = l.version;
        } else {
            r.id = l.id;
            r.hash = levelHash(l.id);
        }
        return r;
    }

    /// The level of the room, as the relay says it (never trusted: bounded, checked here).
    coopnet::RoomLevel lobbyLevel() const {
        coopnet::RoomLevel r;
        const Json& j = link_->lobby();
        if (!j.is_object()) return r;
        r.id = jstr(j, "level").substr(0, 64);
        r.hash = jstr(j, "hash").substr(0, 64);
        r.title = jstr(j, "title").substr(0, 80);
        r.source = jstr(j, "source", "campaign") == "community" ? "community" : "campaign";
        r.version = std::clamp(jget<int>(j, "version", 0), 0, 100000);
        return r;
    }

    void failRoom(const std::string& why) {
        room_ = Room::Failed;
        roomError_ = why;
    }

    /// Every frame in a room: the room's level is on this PC in its version, or it comes.
    void followRoomLevel() {
        if (!link_ || !link_->connected() || !link_->lobby().is_object()) return;
        const coopnet::RoomLevel l = lobbyLevel();
        if (l.id.empty()) return;
        if (!(l == roomLevel_)) {
            roomLevel_ = l;
            ++roomGen_;
            room_ = Room::Checking;
            roomLocal_.clear();
            roomError_.clear();
            wantedRoom_.reset();
            // A relay says every seat not ready with the new level (2.145 on the local network, 0305 online); an older
            // one is told (the relay's word, never this game's last wish).
            if (link_->seat() > 0 && readyInRoom()) link_->setReady(false);
        }
        if (room_ == Room::Checking) resolveRoomLevel();
        if (room_ == Room::Fetching && fromHost_) followHostPackage();
    }

    void resolveRoomLevel() {
        const coopnet::RoomLevel& l = roomLevel_;
        if (!l.community()) {
            if (g_.content.level(l.id) && !g_.content.campaignPlanetOf(l.id).empty() && levelHash(l.id) == l.hash) {
                room_ = Room::Ready;
                roomLocal_ = l.id;
            } else {
                failRoom("Ce niveau de la campagne n'est pas dans la même version sur ce PC : mettez le jeu à jour pour jouer ensemble.");
            }
            return;
        }
        if (!levelsLoaded_ || levelsFuture_.valid() || installFuture_.valid()) return;  // still reading the levels
        if (const CoopLevel* c = findRoomLevel(levels_, l.id, l.version, l.hash)) {
            room_ = Room::Ready;
            roomLocal_ = c->id;
            return;
        }
        if (!onlineId(l.id) || l.version <= 0 || l.hash.size() != 64) return failRoom("Le niveau de ce salon est illisible.");
        // 0305: online, the room's level may have been changed by an administrator in the room: the host downloads it too.
        if (link_->seat() == 0 && mode_ != 2) return failRoom("Ce niveau n'est plus sur ce PC dans cette version.");
        // Missing here (or another version): the host sends it on the local network, Cosmic
        // Online otherwise.
        if (mode_ == 1) {
            fromHost_ = true;
            room_ = Room::Fetching;
            link_->requestPackage();
        } else {
            downloadRoomLevel();
        }
    }

    void followHostPackage() {
        const coopnet::PackageReceiver& p = link_->package();
        if (p.failed()) return failRoom(p.error());
        if (p.unavailable()) return downloadRoomLevel();  // no package kept on the host's PC
        if (p.complete()) {
            const std::string sha = p.sha256();
            install(link_->takePackage(), sha, true);
        }
    }

    void downloadRoomLevel() {
        fromHost_ = false;
        if (!g_.online.usable()) {
            return failRoom(mode_ == 1 ? "L'hôte n'a pas gardé le fichier de ce niveau et Cosmic Online est injoignable : téléchargez-le dans "
                                         "NIVEAUX EN LIGNE, puis rejoignez la partie."
                                       : "Cosmic Online est injoignable : le niveau du salon ne peut pas être téléchargé.");
        }
        room_ = Room::Fetching;
        received_ = std::make_shared<std::atomic<size_t>>(0);
        const int gen = roomGen_;
        g_.online.getBinary(
            "/api/v1/community/levels/" + roomLevel_.id + "/package?version=" + std::to_string(roomLevel_.version),
            [this, gen, life = std::weak_ptr<int>(life_)](const HttpResponse& r) {
                if (life.expired() || gen != roomGen_) return;
                if (r.status != 200)
                    return failRoom(r.networkFailure() ? "Téléchargement du niveau impossible : " + r.errorMessage
                                                       : "Téléchargement du niveau refusé (" + std::to_string(r.status) + ").");
                install(std::vector<uint8_t>(r.body.begin(), r.body.end()), r.header("x-content-sha256"), false);
            },
            coopnet::kMaxPackage, received_);
    }

    /// Checks (SHA-256), keeps and installs a package off the main thread. `shaRequired`: the
    /// local network always announces it; Cosmic Online gives it in a header.
    void install(std::vector<uint8_t> bytes, std::string sha, bool shaRequired) {
        room_ = Room::Installing;
        installGen_ = roomGen_;
        installFuture_ = COSMIC_ASYNC([&content = g_.content, bytes = std::move(bytes), sha = std::move(sha), shaRequired,
                                                         level = roomLevel_]() -> Installed {
            Installed out;
            out.level = level;
            const std::string& id = level.id;
            const int version = level.version;
            if (bytes.empty() || bytes.size() > coopnet::kMaxPackage) {
                out.error = "Le niveau reçu est vide ou trop volumineux : il n'est pas installé.";
                return out;
            }
            if ((shaRequired || !sha.empty()) && !coopnet::packageMatches(bytes, sha)) {
                out.error = "Le niveau reçu est abîmé (son empreinte SHA-256 ne correspond pas) : il n'est pas installé.";
                return out;
            }
            std::error_code ec;
            fs::create_directories(downloadsDir(), ec);
            out.file = communityPackagePath(downloadsDir(), id, version);
            if (!FileUtil::writeBinary(out.file, bytes)) {
                out.error = "Écriture du niveau impossible sur ce PC.";
                return out;
            }
            // The same verifications as any package (paths, types, sizes, hashes...).
            PackageImporter imp(content);
            PackageInspection insp = imp.inspect(out.file);
            if (!insp.valid) {
                out.error = "Niveau refusé : " + (insp.errors.empty() ? std::string("paquet invalide") : insp.errors.front());
                return out;
            }
            std::string err;
            if (!imp.install(insp, ConflictPolicy::Replace, &out.id, &err)) out.error = "Installation du niveau impossible : " + err;
            return out;
        });
    }

    /// The package installed (or refused): the content is read again on the main thread, once
    /// no search reads it any more; the fingerprint decides whether it is the room's version.
    void finishInstall() {
        std::optional<Installed> got = task::take(installFuture_, "Installation du niveau d'un salon");
        if (!got) {  // failed (out of memory, told): the room's level refused, the lobby stays
            got.emplace();
            got->error = "Installation impossible : mémoire insuffisante.";
        }
        Installed res = std::move(*got);
        const bool current = installGen_ == roomGen_;  // the room did not change its level meanwhile
        std::error_code ec;
        if (!res.error.empty()) {
            if (!res.file.empty()) fs::remove(res.file, ec);
            if (current) failRoom(res.error);
            return;
        }
        g_.content.reload();
        g_.ratings.contentChanged();
        preload_.reset();  // the content's files may have changed: read again
        auto lvl = g_.content.loadLevel(res.id);
        const bool same = lvl && fingerprintGameplay(g_.content, *lvl) == res.level.hash;
        g_.online.noteCommunityInstall(res.id, {{"id", res.level.id},
                                                {"version", res.level.version},
                                                {"level_hash", res.level.hash},
                                                {"title", res.level.title},
                                                {"verified", same}});
        if (!same) fs::remove(res.file, ec);
        if (current && !same) failRoom("La copie reçue n'est pas la version de ce salon (empreintes différentes) : la partie ne peut pas commencer.");
        else if (current) room_ = Room::Checking;  // found in the list read again
        startLevelSearch();
    }

    void joinNet(std::unique_ptr<CoopTransport> transport, uint8_t wantedSeat = 255) {
        link_ = std::make_unique<NetCoopLink>(std::move(transport), myName(), wantedSeat, g_.online.loggedIn() ? g_.online.playerId() : std::string());
        if (resuming_ && resumeAsk_) link_->setResume(*resumeAsk_);  // 2.144: the kept game's steps only
        resumeAsk_.reset();
        if (host_) link_->keepAlive(host_);
        link_->start();
        netError_.clear();
    }

    void leaveNet() {
        resuming_ = false;
        link_.reset();
        host_.reset();
        roomId_.clear();
        roomLevel_ = {};
        wantedRoom_.reset();
        levelBusy_ = false;
        ++roomGen_;
        room_ = Room::None;
        roomLocal_.clear();
        roomError_.clear();
    }

    void hostLan() {
        const CoopLevel* l = chosenLevel();
        if (!l) return;
        auto host = std::make_shared<LanHost>();
        hosted_ = roomLevelOf(*l);
        if (!host->start(myName(), hosted_, l->package)) {
            netError_ = "Impossible d'héberger : le port 47620 de ce PC est déjà pris.";
            return;
        }
        host_ = host;
        joinNet(makeLanTransport("127.0.0.1", net::kLanPort));
    }

    void createRoom() {
        const CoopLevel* l = chosenLevel();
        if (!l || busy_) return;
        busy_ = true;
        const coopnet::RoomLevel rl = roomLevelOf(*l);
        Json level = {{"source", rl.source}, {"id", rl.id}, {"hash", rl.hash}, {"title", rl.title}};
        if (rl.community()) level["version"] = rl.version;
        Json body = {{"level", level}, {"visibility", createPublic_ ? "public" : "private"}};  // 2.121
        g_.online.send("POST", "/api/v1/coop/rooms", body, OnlineService::guard(life_, [this](const ApiResult& r) {
            busy_ = false;
            if (!r.ok) {
                netError_ = r.message.empty() ? "Création du salon impossible." : r.message;
                return;
            }
            roomId_ = jstr(jfield(r.data, "room", Json::object()), "id");
            connectRoom(roomId_, 255);
        }));
    }

    void connectRoom(const std::string& room, uint8_t wantedSeat) {
        roomId_ = room;
        busy_ = true;
        g_.online.freshAccess([this, room, wantedSeat, life = std::weak_ptr<int>(life_)](const std::string& token, const std::string& url) {
            if (life.expired()) return;
            busy_ = false;
            if (token.empty() || url.empty()) {
                netError_ = "Connectez-vous à Cosmic Online pour jouer en ligne.";
                return;
            }
            joinNet(makeWebSocketTransport(url + "/api/v1/coop/rooms/" + room + "/socket", token), wantedSeat);
        });
    }

    void invite(const std::string& playerId) {
        if (roomId_.empty() || sending_.count(playerId)) return;
        sending_.insert(playerId);
        g_.online.send("POST", "/api/v1/coop/rooms/" + roomId_ + "/invite", Json{{"player_id", playerId}},
                       OnlineService::guard(life_, [this, playerId](const ApiResult& r) {
                           sending_.erase(playerId);
                           if (r.ok) invited_.insert(playerId);
                           else netError_ = r.message.empty() ? "Invitation impossible." : r.message;
                       }));
    }

    /// 2.121: the host cancels an invitation (the friend no longer sees it, nor enters with it).
    void cancelInvite(const std::string& playerId) {
        if (roomId_.empty() || sending_.count(playerId)) return;
        sending_.insert(playerId);
        g_.online.send("DELETE", "/api/v1/coop/rooms/" + roomId_ + "/invitations/" + playerId, Json(),
                       OnlineService::guard(life_, [this, playerId](const ApiResult& r) {
                           sending_.erase(playerId);
                           if (r.ok) invited_.erase(playerId);
                           else netError_ = r.message.empty() ? "Annulation impossible." : r.message;
                       }));
    }

    /// 2.121: the host makes the room public or private (the relay says it back in the lobby).
    void setVisibility(bool open) {
        if (roomId_.empty() || visBusy_) return;
        visBusy_ = true;
        g_.online.send("PATCH", "/api/v1/coop/rooms/" + roomId_, Json{{"visibility", open ? "public" : "private"}},
                       OnlineService::guard(life_, [this](const ApiResult& r) {
                           visBusy_ = false;
                           if (!r.ok) netError_ = r.message.empty() ? "Changement impossible." : r.message;
                       }));
    }

    /// 0305 (docs/COOP.md « Changer le niveau d'un salon »): an online room not started yet — its host, or an administrator
    /// seated in it, changes its level (the server checks it as at the room's creation; every player's « Prêt » is reset).
    bool mayChangeRoomLevel() const {
        return link_ && coopui::mayChangeRoomLevel(mode_ == 2 && !roomId_.empty(), link_->connected(), link_->lobby(), link_->seat(), g_.online.isAdmin());
    }

    void changeRoomLevel(const CoopLevel& l) {
        if (roomId_.empty() || levelBusy_) return;
        const coopnet::RoomLevel rl = roomLevelOf(l);
        if (rl == roomLevel_) return;
        levelBusy_ = true;
        netError_.clear();
        const std::string key = coopLevelKey(l);
        g_.online.send("PATCH", "/api/v1/coop/rooms/" + roomId_, coopui::roomLevelPatch(rl), OnlineService::guard(life_, [this, key, rl](const ApiResult& r) {
                           levelBusy_ = false;
                           if (!r.ok) {
                               netError_ = r.message.empty() ? "Changement de niveau impossible." : r.message;
                               return;
                           }
                           // 2.145: « Changement du niveau… » until the relay says it (its LOBBY may come after this
                           // answer); the room's level is this PC's choice too, for the next time.
                           if (!sameLevel(rl, roomLevel_)) wantedRoom_ = rl;
                           const int i = findCoopLevel(levels_, key);
                           if (i >= 0 && lockOf(levels_[static_cast<size_t>(i)]).empty()) choose(i);
                       }));
    }

    /// 2.121: the players the room invites now (the relay's word; their names from the friends' list).
    std::vector<std::string> roomInvited() const {
        std::vector<std::string> out;
        if (!link_ || !link_->lobby().is_object()) return out;
        for (const auto& j : jfield(link_->lobby(), "invited", Json::array()))
            if (j.is_string() && onlineId(j.get<std::string>())) out.push_back(j.get<std::string>());
        return out;
    }

    /// A friend's name (else « Un ami »).
    std::string friendName(const std::string& id) const {
        if (friends_.is_array())
            for (const auto& f : friends_) {
                const Json p = f.value("player", Json::object());
                if (jstr(p, "id") == id) return jstr(p, "username", "Un ami");
            }
        return "Un ami";
    }

    /// 2.121: an administrator's invitation to a test of a raid answered from « Invitations reçues ».
    void answerTest(const Json& inv, bool yes) {
        if (answering_) return;
        answering_ = true;
        answerError_.clear();
        raidtest::answer(g_, life_, inv, yes, [this](const std::string& error, std::optional<RaidTestJoin> join) {
            answering_ = false;
            invTimer_ = 0.0f;  // the list again at once
            if (join) {
                leaveNet();
                g_.app.pushScene(makeRaidTestJoin(g_, std::move(*join)));  // back here at its end
                return;
            }
            answerError_ = error;
        });
    }

    void updateNet(float dt) {
        if (mode_ == 1) {
            if (!searching_ && !link_) {
                search_.start();
                searching_ = true;
            }
        } else if (searching_) {
            search_.stop();
            searching_ = false;
        }
        if (mode_ == 2 && g_.online.loggedIn() && !link_) {
            invTimer_ -= dt;
            if (invTimer_ <= 0.0f) {
                invTimer_ = 5.0f;
                g_.online.get("/api/v1/coop/invitations", OnlineService::guard(life_, [this](const ApiResult& r) {
                    if (!r.ok) return;
                    invitations_ = jfield(r.data, "invitations", Json::array());
                    // 2.121: an administrator's invitations to a test of a raid come with them.
                    if (const auto it = r.data.find("raid_tests"); it != r.data.end() && it->is_array()) {
                        raidTests_ = *it;
                    }
                    g_.online.noteCoopInvitations(r.data);  // 0305: the rooms and the tests, for the pause's « Invitation reçue » too
                    if (const int64_t sk = raidui::skewOf(r.data); sk != 0) skew_ = sk;
                }), false);
            }
            // 2.121: the public rooms, every 5 s (each one until it is full or its game starts).
            pubTimer_ -= dt;
            if (pubTimer_ <= 0.0f) {
                pubTimer_ = 5.0f;
                g_.online.get("/api/v1/coop/rooms/public", OnlineService::guard(life_, [this](const ApiResult& r) {
                    if (r.ok) publicRooms_ = jfield(r.data, "rooms", Json::array());
                }), false);
            }
        }
        if (mode_ == 2 && link_ && friends_.is_null() && g_.online.loggedIn()) {
            friends_ = Json::array();
            g_.online.get("/api/v1/friends", OnlineService::guard(life_, [this](const ApiResult& r) {
                if (r.ok) friends_ = jfield(r.data, "friends", Json::array());
            }));
        }
        // A level installed for a room: the content is read again once no search reads it.
        if (installFuture_.valid() && !levelsFuture_.valid() && installFuture_.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
            finishInstall();
        if (!link_) return;
        link_->update(dt);
        if (!link_->error().empty()) {
            netError_ = link_->error();
            leaveNet();
            return;
        }
        if (!link_->endReason().empty()) {
            // 2.144: the kept game refused (the team went on, or the game changed): it can no longer be rejoined.
            if (resuming_) {
                g_.keptGame.reset();
                resuming_ = false;
            }
            netError_ = link_->endReason();
            leaveNet();
            return;
        }
        // The level the host chose follows on the local network.
        if (host_ && chosenLevel()) {
            const coopnet::RoomLevel rl = roomLevelOf(*chosenLevel());
            if (!(rl == hosted_)) {
                hosted_ = rl;
                host_->setLevel(rl, chosenLevel()->package);
            }
        }
        followRoomLevel();
        if (link_->go() && link_->resumed()) {
            resumeKept();  // 2.144: back into the game kept with its world (only the steps from it)
            return;
        }
        if (link_->go()) startNetGame();
    }

    /// 2.144: the game left within its rejoin window, back with the world it kept.
    void resumeKept() {
        resuming_ = false;
        if (searching_) search_.stop();
        searching_ = false;
        host_.reset();
        std::unique_ptr<Scene> scene = resumeCoopGame(g_, std::move(link_));
        if (!scene) {
            netError_ = "Cette partie ne peut plus être rejointe : elle n'est plus gardée sur ce PC.";
            leaveNet();
            return;
        }
        g_.app.switchScene(std::move(scene), 0.3f);
    }

    /// 2.144: the key of the game just left (its relay), as the kept game is filed.
    std::string previousKey() const {
        if (!previous_) return {};
        return previous_->mode == CoopSetup::Mode::Online ? "online:" + previous_->roomId : "lan:" + previous_->address;
    }

    /// 2.144: « Revenir dans la partie » with the seconds left, or why the game just left can no longer be rejoined.
    bool rejoinRow(UIContext& ui, const Rect& r) {
        if (!previous_ || previous_->localSeat < 0) return false;
        if (keptCoopGame(g_, previousKey(), previous_->localSeat, nullptr)) {
            const uint64_t now = SDL_GetTicks();
            const int left = g_.keptGameUntil > now ? static_cast<int>((g_.keptGameUntil - now) / 1000) : 0;
            UIContext::ButtonStyle bs;
            bs.enabled = !link_ && !busy_;
            return cframe::button(ui, "rejoin", r, "Revenir dans la partie (" + std::to_string(left) + " s)", bs);
        }
        const std::string t = "La partie quittée ne peut plus être rejointe (plus de 60 s, ou fermée).";
        ui.label(t, {r.x, r.center().y}, ui.fitFont(t, FontFace::Body, 16, r.w), Color{185, 191, 230, 255}, Align::Left, FontFace::Body, VAlign::Middle);
        return false;
    }

    void startNetGame() {
        const auto& go = *link_->go();
        if (!levelsLoaded_ || levelsFuture_.valid() || installFuture_.valid()) return;  // the levels are being read: soon
        // The level must be the same version here: the simulation would not be the same. A
        // community level by its online id and its fingerprint (and the room's version).
        std::string local, communityId;
        int version = 0;
        for (const CoopLevel& l : levels_)
            if (l.community && l.communityId == go.level && l.hash == go.hash && (!roomLevel_.community() || l.version == roomLevel_.version)) {
                local = l.id;
                communityId = l.communityId;
                version = l.version;
            }
        if (local.empty() && g_.content.level(go.level) && !g_.content.campaignPlanetOf(go.level).empty() && levelHash(go.level) == go.hash)
            local = go.level;
        if (local.empty()) {
            netError_ = roomLevel_.community() ? "Ce niveau de la communauté n'est pas sur ce PC dans la version du salon : la partie ne peut pas commencer."
                                               : "Ce niveau n'est pas dans la même version sur ce PC : mettez le jeu à jour.";
            leaveNet();
            return;
        }
        CoopSetup s;
        s.mode = mode_ == 1 ? CoopSetup::Mode::Lan : CoopSetup::Mode::Online;
        s.levelId = local;
        s.communityId = communityId;
        s.communityVersion = version;
        s.localSeat = link_->seat();
        s.seed = go.seed;
        s.attemptId = go.attempt;
        s.inputDelay = go.delay;
        s.roomId = roomId_;
        s.address = mode_ == 1 ? (host_ ? std::string("127.0.0.1") : joinAddress_) : std::string();
        // 2.143.1: a player back in a game already started can get GO before the room's description (LOBBY): the
        // lobby is then still null, and reading it threw (json type_error 306) — the names wait for their defaults.
        const Json& lobby = link_->lobby();
        const Json seats = lobby.is_object() ? jget<Json>(lobby, "seats", Json::array()) : Json::array();
        for (int i = 0; i < go.players; ++i) {
            CoopSeat seat;
            seat.name = "Joueur " + std::to_string(i + 1);
            for (const auto& j : seats)
                if (jget<int>(j, "seat", -1) == i) {
                    seat.name = jstr(j, "name", seat.name).substr(0, 24);
                    seat.accountId = jstr(j, "account").substr(0, 64);  // checked by the server: each confirms
                    seat.suit = jstr(j, "suit").substr(0, 64);          // 2.146: the relay's word (its profile's suit)
                }
            seat.device = i == link_->seat() ? CoopSeat::Device::Keyboard : CoopSeat::Device::Remote;
            if (i == link_->seat()) seat.accountId = g_.online.loggedIn() ? g_.online.playerId() : "";
            seat.color = coopColor(i);
            s.seats.push_back(seat);
        }
        if (searching_) search_.stop();
        searching_ = false;
        host_.reset();  // the link keeps it alive
        s.preloaded = preload_.ready(s.levelId);  // 2.143: read ahead (the game checks it is still the file's content)
        g_.app.switchScene(makeCoopGame(g_, std::move(s), std::move(link_)), 0.4f);
    }

    /// Back into the network game just left (within 60 s): the same seat. 2.144: only with the world this computer kept
    /// (its steps from its own, never the whole history again); without it, the game can no longer be rejoined.
    void rejoin() {
        if (!previous_ || previous_->localSeat < 0) return;
        coopnet::ResumeAsk ask;
        if (!keptCoopGame(g_, previousKey(), previous_->localSeat, &ask)) {
            netError_ = "Cette partie ne peut plus être rejointe : plus de 60 s se sont écoulées, ou elle a été fermée.";
            return;
        }
        resumeAsk_ = ask;
        resuming_ = true;
        const uint8_t seat = static_cast<uint8_t>(previous_->localSeat);
        if (previous_->mode == CoopSetup::Mode::Online && !previous_->roomId.empty()) connectRoom(previous_->roomId, seat);
        else if (!previous_->address.empty()) {
            joinAddress_ = previous_->address;
            joinNet(makeLanTransport(previous_->address, net::kLanPort), seat);
        }
    }

    // ------------------------------------------------------------- 2.65: devices

    std::string seatName(int i) const {
        if (i == 0 && g_.online.loggedIn()) return g_.online.username();
        return "Joueur " + std::to_string(i + 1);
    }

    /// The watcher of a connected pad (by its number), nullptr if none.
    LocalPad* watcher(int number) {
        const PadEntry* p = g_.app.input().devices().byNumber(number);
        if (!p || !p->connected) return nullptr;
        auto it = watchers_.find(p->id);
        return it == watchers_.end() ? nullptr : it->second.get();
    }

    /// The pad given a place vibrates once (when its player wants it).
    void rumbleFor(int player) {
        const LocalDevice& d = team_.device(player);
        if (!d.isPad() || !g_.settings.playerInput(player).gamepad.rumble) return;
        if (LocalPad* w = watcher(d.pad)) w->rumble(0.55f, 0.55f, 220);
    }

    /// Every device a player may take, in the order « Changer de périphérique » goes through.
    std::vector<LocalDevice> availableDevices() const {
        std::vector<LocalDevice> out{LocalDevice::keyboard()};
        for (int n : g_.app.input().devices().connectedNumbers()) out.push_back(LocalDevice::gamepad(n));
        return out;
    }

    /// A pad that went away: players 2 and 3 leave the place, player 1 goes back to the
    /// keyboard when it is free.
    void dropGonePads() {
        for (int i = team_.count() - 1; i >= 0; --i) {
            const LocalDevice d = team_.device(i);
            if (!d.isPad() || g_.app.input().devices().connected(d.pad)) continue;
            if (i > 0) team_.leave(i);
            else team_.assign(0, team_.isFree(LocalDevice::keyboard()) ? LocalDevice::keyboard() : LocalDevice::none());
        }
    }

    /// Every pad of this PC has a LocalPad (watched): Start or A on a free one takes a place, B
    /// on a player's leaves it, and its buttons light on its player's card. Every pad but player
    /// 1's is kept from the menus.
    void watchPads(float dt) {
        InputManager& in = g_.app.input();
        const DeviceRegistry& reg = in.devices();
        dropGonePads();
        std::set<SDL_JoystickID> live;
        for (int n : reg.connectedNumbers()) {
            const PadEntry* p = reg.byNumber(n);
            live.insert(p->id);
            auto& w = watchers_[p->id];
            if (!w) {
                w = std::make_unique<LocalPad>();
                w->open(p->id);
            }
        }
        for (auto it = watchers_.begin(); it != watchers_.end();) it = live.count(it->first) ? std::next(it) : watchers_.erase(it);
        std::vector<SDL_JoystickID> reserved;
        const int p1 = team_.device(0).isPad() ? team_.device(0).pad : 0;
        for (int n : reg.connectedNumbers())
            if (n != p1) reserved.push_back(reg.byNumber(n)->id);
        if (reserved != reserved_) {
            reserved_ = reserved;
            in.setReservedPads(reserved_);
        }
        for (int n : reg.connectedNumbers()) {
            LocalPad* w = watcher(n);
            if (!w) continue;
            const int player = team_.owner(LocalDevice::gamepad(n));
            w->update(g_.settings.playerInput(std::max(0, player)), dt);
            if (player < 0 && (w->startPressed() || w->confirmPressed())) {
                // A player without a device takes it first, else the next free place.
                int seat = -1;
                for (int i = 0; i < team_.count() && seat < 0; ++i)
                    if (team_.device(i).isNone() && team_.assign(i, LocalDevice::gamepad(n))) seat = i;
                if (seat < 0) seat = team_.join(LocalDevice::gamepad(n));
                if (seat >= 0) {
                    rumbleFor(seat);
                    g_.uiSound("ui_confirm");
                }
            } else if (player > 0 && w->backPressed()) {
                team_.leave(player);
                g_.uiSound("ui_back", 0.5f);
            }
        }
        // The keys screens show one tab per player of this PC.
        g_.localTeam.clear();
        if (team_.count() >= 2)
            for (int i = 0; i < team_.count(); ++i) g_.localTeam.push_back({seatName(i), coopColor(i), team_.device(i)});
    }

    /// Every player has a device that is here.
    bool devicesReady() const {
        for (int i = 0; i < team_.count(); ++i) {
            const LocalDevice& d = team_.device(i);
            if (d.isNone() || (d.isPad() && !g_.app.input().devices().connected(d.pad))) return false;
        }
        return true;
    }

    void start() {
        const CoopLevel* l = chosenLevel();
        if (team_.count() < 2 || !l || !devicesReady()) return;
        CoopSetup s;
        s.mode = CoopSetup::Mode::SamePc;
        s.levelId = l->id;
        if (l->community) {
            s.communityId = l->communityId;
            s.communityVersion = l->version;
        }
        for (int i = 0; i < team_.count(); ++i) {
            CoopSeat seat;
            seat.name = seatName(i);
            if (i == 0) seat.accountId = g_.online.loggedIn() ? g_.online.playerId() : "";
            const LocalDevice& d = team_.device(i);
            if (d.isPad()) {
                seat.device = CoopSeat::Device::Pad;
                seat.padNumber = d.pad;
                if (const PadEntry* p = g_.app.input().devices().byNumber(d.pad)) seat.pad = p->id;
            } else {
                seat.device = CoopSeat::Device::Keyboard;
            }
            seat.color = coopColor(i);
            s.seats.push_back(seat);
        }
        s.localSeat = -1;
        s.seed = levelSeed(s.levelId);
        s.attemptId = makeUuidV4();
        const int n = team_.count();
        g_.app.input().setReservedPads({});
        watchers_.clear();  // the game opens its own
        s.preloaded = preload_.ready(s.levelId);  // 2.143: read ahead (the game checks it is still the file's content)
        g_.app.switchScene(makeCoopGame(g_, std::move(s), std::make_unique<LocalCoopLink>(n)), 0.4f);
    }

    /// « Touches… » of a player: the keys of the chosen level, on that player's tab.
    void openKeys(int player) {
        const CoopLevel* l = chosenLevel();
        std::optional<LevelData> level = l ? loadLevelPreloaded(g_.content, l->id, preload_.ready(l->id).get()) : std::nullopt;
        if (!level) {
            keysNote_ = "Choisissez d'abord un niveau : ses touches se règlent pour chaque joueur.";
            keysNoteTimer_ = 4.0f;
            return;
        }
        g_.app.pushScene(makeLevelPowerKeys(g_, std::move(*level), {}, {}, player));
    }

    // ---------------------------------------------------------------------- drawing

    void render(float) override {
        UIContext& ui = g_.ui;
        ui.begin(g_.app, g_.app.frameTime() / 1000.0f);
        const float W = ui.screenW(), H = ui.screenH();
        bg_.render(g_, 0.72f);
        // 2.145: a window open (the level picker, « Inviter un ami ») takes every input: nothing behind it reacts (a click,
        // the shoulders of a tab bar, the keyboard's or the gamepad's focus).
        const bool modal = picking_ || inviting_;
        const bool inputWas = ui.inputEnabled;
        ui.inputEnabled = inputWas && !modal;
        const float pad = ui.s(28), gap = ui.s(16);
        float y = ui.s(22);
        ui.pushId("coop");
        // Header: title, « NOUVEAU », the line about the mode, « Retour » at the right.
        const float headH = ui.s(48);
        const Rect back{W - pad - ui.s(170), y + (headH - ui.s(44)) * 0.5f, ui.s(170), ui.s(44)};
        // 2.146: Échap / B while playing with Nova gives the buttons back, nothing more (backEaten_).
        const bool backEaten = std::exchange(backEaten_, false);
        // A click away from this player's Nova gives the buttons back too (that click does nothing else).
        if (playing_ && ui.mouseClicked({0, 0, W, H}) && !ui.mouseClicked(myStage_)) playing_ = false;
        if (playing_) ui.inputEnabled = false;  // the keys move Nova: no button, no focus moves
        if (cframe::back(ui, "back", back) || (ui.backPressed() && !modal && !answering_ && !backEaten)) {
            ui.inputEnabled = inputWas;
            leaveNet();
            ui.popId();
            g_.localTeam.clear();  // the keys screens are the solo game's again
            g_.app.switchScene(makeMainMenu(g_), 0.3f);
            return;
        }
        const float titleW = cframe::title(ui, "COOPÉRATION", {pad, y + headH * 0.5f}, 34, Align::Left, VAlign::Middle, back.x - ui.s(20) - pad).x;
        float hx = pad + titleW + ui.s(16);
        {
            const std::string sub = "Tous les niveaux à 2 ou 3 joueurs · classements Duo et Trio";
            const float room = back.x - ui.s(20) - hx;
            if (room > ui.s(60)) {
                const float fs = ui.fitFont(sub, FontFace::Body, 16, room, 0.75f);
                ui.label(ui.elide(sub, FontFace::Body, fs, room), {hx, y + headH * 0.5f}, fs, ui.theme().textDim, Align::Left, FontFace::Body,
                         VAlign::Middle);
            }
        }
        y += headH + ui.s(20);
        // 2.145: the level, the full width, at the top; under it the team and the rules.
        const Rect banner{pad, y, W - pad * 2.0f, std::clamp(H * 0.2f, ui.s(170), ui.s(220))};
        drawBanner(banner);
        y = banner.bottom() + gap;
        const float bodyH = H - y - ui.s(22);
        const float colR = std::min(ui.s(400), W * 0.24f);
        const Rect right{W - pad - colR, y, colR, bodyH};
        const Rect center{pad, y, right.x - gap - pad, bodyH};
        drawTeam(center);
        drawRules(right);
        ui.inputEnabled = inputWas;
        if (inviting_) drawInvite();
        else if (picking_) drawPicker();
        ui.popId();
        if (playing_) ui.inputEnabled = false;  // 2.146: the arrows move Nova, not the focus (UIContext::end)
        // 2.145: the frame ended here — the arrows, the gamepad's cross and stick move the focus (UIContext::end). The
        // lobby never ended its frame before: the focus stayed where a click or a screen put it, a level of the list
        // could not be reached without the mouse.
        ui.end();
        ui.inputEnabled = inputWas;
    }

    /// A small grey heading in capitals; returns the y under it.
    float heading(const std::string& t, float x, float y) {
        UIContext& ui = g_.ui;
        ui.label(t, {x, y}, 14, Color{143, 155, 189, 255}, Align::Left, FontFace::Bold, VAlign::Top);
        return y + ui.text().measure(t, FontFace::Bold, ui.s(14)).y + ui.s(10);
    }

    // ------------------------------------------------------------- 2.145: the level

    /// What the banner and the picker say of a level: where it comes from (a community level's author apart: a player's
    /// name, never translated), its difficulty, this player's solo record, its bosses, how a team is ranked on it.
    struct LevelFacts {
        std::string source, author, facts, mode;
    };
    LevelFacts factsOf(const CoopLevel& l) {
        LevelFacts f;
        if (l.community) {
            f.source = "Communauté · version " + std::to_string(l.version);
            f.author = l.author;
        } else {
            f.source = l.planet.empty() ? std::string("Campagne") : "Campagne · " + l.planet;
        }
        std::vector<std::string> parts;
        if (const LevelEntry* e = g_.content.level(l.id))
            if (const DifficultyRating* d = g_.ratings.get(*e)) parts.push_back("Difficulté " + d->label());  // computed on a worker: later
        if (const LevelRecord* rec = g_.records.get(l.id); rec && rec->bestTime > 0.0f) parts.push_back("Record solo " + LevelTimer::format(rec->bestTime));
        if (!l.bosses.empty()) {
            std::string b;
            for (size_t i = 0; i < l.bosses.size(); ++i) b += (i ? ", " : "") + l.bosses[i];
            parts.push_back("Boss : " + b);
        }
        for (size_t i = 0; i < parts.size(); ++i) f.facts += (i ? " · " : "") + parts[i];
        // 2.121: how its Duo / Trio boards rank a team.
        f.mode = l.extreme ? "EXTRÊME : mêmes règles qu'en solo, aucune vie de plus ; classée à la progression."
                           : "Classée au temps en Duo ou en Trio quand l'équipe finit le niveau.";
        return f;
    }

    /// A line from (x, y): fitted (down to 75 %), then shortened; nothing drawn (false) when it would pass `bottom`.
    bool textLine(const std::string& t, float x, float& y, float w, float bottom, float size, FontFace face, Color c, bool theirs = false) {
        UIContext& ui = g_.ui;
        if (t.empty() || w <= ui.s(20)) return false;
        std::optional<i18n::Verbatim> words;
        if (theirs) words.emplace();
        const float fs = ui.fitFont(t, face, size, w, 0.75f);
        const float h = ui.text().measure(t, face, ui.s(fs)).y;
        if (y + h > bottom + 0.5f) return false;
        ui.label(ui.elide(t, face, fs, w), {x, y}, fs, c, Align::Left, face);
        y += h + ui.s(6);
        return true;
    }

    /// A wrapped paragraph from (x, y); nothing drawn (false) when it would pass `bottom`.
    bool textPara(const std::string& t, float x, float& y, float w, float bottom, float size, Color c) {
        UIContext& ui = g_.ui;
        if (t.empty() || w <= ui.s(20)) return false;
        const float h = ui.text().measureWrapped(t, FontFace::Body, ui.s(size), w).y;
        if (y + h > bottom + 0.5f) return false;
        ui.labelWrapped(t, {x, y}, w, size, c);
        y += h + ui.s(6);
        return true;
    }

    /// Where a level comes from: « Campagne · Sylvanox », « Communauté · version 3 · par <author> » (the author's name
    /// as written, shortened last).
    bool sourceLine(const LevelFacts& f, float x, float& y, float w, float bottom, float size) {
        UIContext& ui = g_.ui;
        const Color c{201, 211, 238, 255};
        if (f.author.empty()) return textLine(f.source, x, y, w, bottom, size, FontFace::Body, c);
        const float h = ui.text().measure(f.source, FontFace::Body, ui.s(size)).y;
        if (y + h > bottom + 0.5f) return false;
        const float sw = std::min(ui.text().measure(f.source, FontFace::Body, ui.s(size)).x, w);
        ui.label(ui.elide(f.source, FontFace::Body, size, w), {x, y}, size, c, Align::Left, FontFace::Body);
        const std::string by = " · par ";
        const float bw = ui.text().measure(by, FontFace::Body, ui.s(size)).x;
        if (sw + bw + ui.s(40) < w) {
            ui.label(by, {x + sw, y}, size, c, Align::Left, FontFace::Body);
            i18n::Verbatim theirs;  // a player's name
            ui.label(ui.elide(f.author, FontFace::Body, size, w - sw - bw), {x + sw + bw, y}, size, Color{255, 210, 122, 255}, Align::Left, FontFace::Body);
        }
        y += h + ui.s(6);
        return true;
    }

    /// A level's preview (16:9): its picture (LevelThumbnails: made without a hitch, kept in the cache folder), its
    /// planet's picture while it comes, the EXTRÊME badge.
    void drawPreview(const Rect& pic, const CoopLevel* l, const std::string& planetId) {
        UIContext& ui = g_.ui;
        Renderer& r = ui.r();
        r.fillRect(pic, Color{20, 30, 56, 255});
        TexturePtr thumb = l ? thumbs_.get(l->id) : nullptr;
        if (thumb) {
            r.drawTexture(*thumb, nullptr, pic);
        } else {
            bool drawn = false;
            if (const PlanetData* p = g_.content.planet(planetId); p && !p->illustration.empty())
                if (auto tex = g_.app.resources().texture(p->illustration, false)) {
                    const float k = std::min(pic.w / static_cast<float>(tex->width()), pic.h / static_cast<float>(tex->height())) * 0.9f;
                    r.drawTexture(*tex, nullptr, Rect::fromCenter(pic.center(), {tex->width() * k, tex->height() * k}));
                    drawn = true;
                }
            if (!drawn && (!l || thumbs_.state(l->id) == LevelThumbnails::State::Missing)) {
                const std::string t = "Aperçu indisponible";
                const float fs = ui.fitFont(t, FontFace::Body, 16, pic.w - ui.s(16), 0.6f);
                ui.label(ui.elide(t, FontFace::Body, fs, pic.w - ui.s(16)), pic.center(), fs, ui.theme().textDim, Align::Center, FontFace::Body,
                         VAlign::Middle);
            }
        }
        r.drawRect(pic, ui.theme().border, ui.s(1));
        if (l && l->extreme) ui.extremeBadge({pic.x + ui.s(10), pic.y + ui.s(20)}, ui.s(24));  // 2.121: EXTRÊME levels only
    }

    /// The planet of a campaign level (this PC's content), "" otherwise.
    std::string planetOf(const CoopLevel* l, const coopnet::RoomLevel* room) const {
        if (l) return l->community ? std::string() : l->planetId;
        return room && !room->community() ? g_.content.campaignPlanetOf(room->id) : std::string();
    }

    /// 2.145 (docs/COOP.md § 17): the level the team plays, at the top for everyone: its preview, its name, where it comes
    /// from, its difficulty and this player's solo record, how the team is ranked; « Choisir le niveau » for whoever
    /// chooses it, or who chooses it. In a room, always the room's level (how it comes when this PC lacks it). Every text
    /// measured and placed one under the other; what does not fit is left out (the least useful first).
    void drawBanner(const Rect& box) {
        UIContext& ui = g_.ui;
        const Shown sh = shownLevel();
        const CoopLevel* l = sh.level;
        if (l && l->extreme) drawExtremeFrame(ui, box, 14, 0.7f, 12.0f);
        else cframe::panel(ui, box, false, 14);
        const float in = ui.s(16);
        const float picH = box.h - in * 2.0f;
        const Rect pic{box.x + in, box.y + in, std::min(picH * 16.0f / 9.0f, box.w * 0.24f), picH};
        drawPreview(pic, l, planetOf(l, sh.room && !sh.waiting ? &roomLevel_ : nullptr));
        const float actW = std::min(ui.s(340), box.w * 0.24f);
        const Rect act{box.right() - in - actW, box.y + in, actW, box.h - in * 2.0f};
        drawChooser(act);
        // The texts between the preview and the action.
        const float x = pic.right() + ui.s(22), w = act.x - ui.s(22) - x, bottom = box.bottom() - in;
        float y = box.y + in;
        textLine(sh.room ? "NIVEAU DU SALON" : "NIVEAU CHOISI", x, y, w, bottom, 14, FontFace::Bold, Color{143, 155, 189, 255});
        if (l) {
            textLine(l->name, x, y, w, bottom, 30, FontFace::Title, ui.theme().text, l->community);
            const LevelFacts f = factsOf(*l);
            sourceLine(f, x, y, w, bottom, 17);
            textLine(f.facts, x, y, w, bottom, 16, FontFace::Body, ui.theme().warm);
            if (sh.room && levelChanging()) textLine("Changement du niveau…", x, y, w, bottom, 15, FontFace::Body, ui.theme().accent);
            textPara(f.mode, x, y, w, bottom, 15, Color{201, 211, 238, 255});
            // How the game is ranked: never on one PC (an account opens only on its own computer, 2.47), on the network
            // when every player has an account (docs/COOP.md § 6 and § 8).
            textPara(mode_ == 0 ? "Sur ce PC, la partie n'est pas classée (un compte ne s'ouvre que sur son propre ordinateur) : pour les classements Duo et Trio, jouez en réseau local ou en ligne."
                                : "Classée en Duo ou en Trio si chaque joueur est connecté à son compte et confirme la tentative.",
                     x, y, w, bottom, 15, Color{201, 179, 255, 255});
            return;
        }
        if (sh.room) {
            if (sh.waiting) {
                textLine("Niveau du salon", x, y, w, bottom, 30, FontFace::Title, ui.theme().text);
                textLine(link_->connected() ? "Recherche du niveau sur ce PC…" : "Connexion au relais…", x, y, w, bottom, 16, FontFace::Body,
                         ui.theme().textDim);
                return;
            }
            // The room's level, not (yet) on this PC: its title (the server's for a campaign level, its author's words for a
            // community one), how it comes, or why not.
            textLine(roomLevel_.title.empty() ? std::string("Niveau du salon") : roomLevel_.title, x, y, w, bottom, 30, FontFace::Title, ui.theme().text,
                     roomLevel_.community());
            if (roomLevel_.community()) textLine("Communauté · version " + std::to_string(roomLevel_.version), x, y, w, bottom, 17, FontFace::Body,
                                                 Color{201, 211, 238, 255});
            else if (const PlanetData* p = g_.content.planet(planetOf(nullptr, &roomLevel_)))
                textLine("Campagne · " + p->name, x, y, w, bottom, 17, FontFace::Body, Color{201, 211, 238, 255});
            drawRoomLevelState(x, y, w, bottom);
            return;
        }
        textLine(!levelsLoaded_ ? "Recherche des niveaux…" : "Aucun niveau de la campagne ouvert.", x, y, w, bottom, 24, FontFace::Bold,
                 ui.theme().textDim);
    }

    /// 2.145: « Choisir le niveau » for whoever chooses it; else who chooses it (the room's host).
    void drawChooser(const Rect& a) {
        UIContext& ui = g_.ui;
        const Color note{185, 191, 230, 255};
        if (canChooseLevel()) {
            const bool changing = levelChanging();
            const std::string t = changing ? "Changement du niveau…" : "Choisir le niveau";
            const std::string n = link_ ? "Pour toute l'équipe : chacun redit « Prêt » après un changement." : std::string();
            const float bh = std::min(ui.s(60), a.h);
            const float nh = n.empty() ? 0.0f : ui.text().measureWrapped(n, FontFace::Body, ui.s(14), a.w).y;
            const bool showNote = !n.empty() && bh + ui.s(10) + nh <= a.h;
            const float total = bh + (showNote ? ui.s(10) + nh : 0.0f);
            const Rect b{a.x, a.y + (a.h - total) * 0.5f, a.w, bh};
            UIContext::ButtonStyle bs;
            bs.enabled = levelsLoaded_ && !levels_.empty() && !changing;
            bs.fontSize = ui.fitFont(t, FontFace::Bold, 22, b.w - ui.s(28), 0.6f);
            if (focusChooser_) {
                ui.setFocus("level");
                focusChooser_ = false;
            }
            if (cframe::button(ui, "level", b, ui.elide(t, FontFace::Bold, bs.fontSize, b.w - ui.s(28)), bs)) openPicker();
            ui.newBadge("level", b, "coop.community");  // « NOUVEAU » (2.63.5: the community's levels are in its list)
            if (showNote) ui.labelWrapped(n, {a.x, b.bottom() + ui.s(10)}, a.w, 14, note);
            return;
        }
        // Who chooses: the host of the room (its name, the relay's word).
        const std::string host = roomHostName();
        const std::string kicker = "CHOISI PAR L'HÔTE", hint = "Quand il change de niveau, redites « Prêt ».";
        const float kh = ui.text().measure(kicker, FontFace::Bold, ui.s(14)).y;
        const float nameH = host.empty() ? 0.0f : ui.text().measure(host, FontFace::Bold, ui.s(22)).y;
        const float hh = ui.text().measureWrapped(hint, FontFace::Body, ui.s(14), a.w).y;
        const float total = kh + ui.s(6) + (host.empty() ? 0.0f : nameH + ui.s(6)) + hh;
        float y = a.y + std::max(0.0f, (a.h - total) * 0.5f);
        const float bottom = a.bottom();
        textLine(kicker, a.x, y, a.w, bottom, 14, FontFace::Bold, Color{143, 155, 189, 255});
        textLine(host, a.x, y, a.w, bottom, 22, FontFace::Bold, ui.theme().text, true);
        textPara(hint, a.x, y, a.w, bottom, 14, note);
    }

    /// The room's level not (yet) here: how it comes (with its progress), or why not.
    void drawRoomLevelState(float x, float& y, float w, float bottom) {
        UIContext& ui = g_.ui;
        Renderer& r = ui.r();
        std::string what;
        Color c = Color{201, 211, 238, 255};
        float progress = -1.0f;
        switch (room_) {
            case Room::Checking: what = "Recherche du niveau sur ce PC…"; break;
            case Room::Fetching: {
                const uint32_t got = fromHost_ ? link_->package().received() : static_cast<uint32_t>(received_ ? received_->load() : 0);
                uint32_t total = fromHost_ ? link_->package().total() : static_cast<uint32_t>(std::max(0, jget<int>(link_->lobby(), "size", 0)));
                what = fromHost_ ? "Ce PC n'a pas ce niveau : l'hôte l'envoie par le réseau local."
                                 : "Ce PC n'a pas ce niveau dans cette version : téléchargement depuis Cosmic Online.";
                if (total > 0) progress = std::min(1.0f, static_cast<float>(got) / static_cast<float>(total));
                char mb[48];
                std::snprintf(mb, sizeof mb, "%.1f", static_cast<double>(got) / (1024.0 * 1024.0));
                std::string t = mb;
                for (char& ch : t)
                    if (ch == '.') ch = ',';
                what += "\n" + (progress >= 0.0f ? std::to_string(static_cast<int>(progress * 100.0f)) + " % · " : std::string()) + t + " Mo reçus";
                break;
            }
            case Room::Installing: what = "Vérification de l'empreinte et installation du niveau…"; break;
            case Room::Failed:
                what = roomError_;
                c = ui.theme().danger;
                break;
            default: break;
        }
        textPara(what, x, y, w, bottom - ui.s(18), 15, c);
        if ((room_ == Room::Fetching || room_ == Room::Installing) && y + ui.s(12) <= bottom) {
            // The bar: what came of the package (a moving part while its size is unknown).
            const Rect bar{x, y, w, ui.s(12)};
            r.fillRoundedRect(bar, ui.s(6), Color{26, 36, 70, 255});
            if (room_ == Room::Installing) progress = 1.0f;
            if (progress >= 0.0f) {
                r.fillRoundedRect({bar.x, bar.y, std::max(bar.h, bar.w * progress), bar.h}, ui.s(6), ui.theme().accent);
            } else {
                const float k = std::fmod(t_ * 0.6f, 1.0f);
                r.fillRoundedRect({bar.x + (bar.w - bar.w * 0.25f) * k, bar.y, bar.w * 0.25f, bar.h}, ui.s(6), ui.theme().accent);
            }
            y = bar.bottom() + ui.s(6);
        }
    }

    void drawTeam(const Rect& full) {
        UIContext& ui = g_.ui;
        // Where the team plays: this PC, the local network, online.
        const Rect tabs{full.x, full.y, full.w, ui.s(44)};
        int m = mode_;
        if (cframe::tabs(ui, "mode", tabs, {"Sur ce PC", "Réseau local", "En ligne"}, m) && m != mode_ && !link_) {
            mode_ = m;
            netError_.clear();
        }
        const Rect box{full.x, tabs.bottom() + ui.s(14), full.w, full.bottom() - tabs.bottom() - ui.s(14)};
        if (mode_ != 0) {
            drawNet(box);
            return;
        }
        drawLocalTeam(box);
    }

    // 2.65 (mockup « Salon même PC »): a card per place (its device, the buttons it presses lit
    // live, « Changer de périphérique », « Touches… »), the devices of this PC listed live, then
    // « Jouer ». Every text is measured, fitted or wrapped, and placed one after the other.
    void drawLocalTeam(const Rect& box) {
        UIContext& ui = g_.ui;
        const DeviceRegistry& reg = g_.app.input().devices();
        float y = heading("ÉQUIPE", box.x, box.y);
        {
            const int pads = static_cast<int>(reg.connectedNumbers().size());
            const std::string t = "Sur ce PC · " + std::to_string(pads) + (pads > 1 ? " manettes branchées" : " manette branchée");
            const float fs = ui.fitFont(t, FontFace::Body, 15, box.w * 0.6f, 0.75f);
            ui.label(ui.elide(t, FontFace::Body, fs, box.w * 0.6f), {box.right(), box.y}, fs, ui.theme().accent, Align::Right, FontFace::Body);
        }
        // The bottom row: the ranking line (or why « Touches… » opened nothing) and « Jouer ».
        const float rowH = ui.s(52);
        const float rowY = box.bottom() - rowH;
        const bool ready = devicesReady();
        const std::string play = team_.count() < 2 ? "2 joueurs au moins"
                                 : !ready         ? "Un joueur sans périphérique"
                                 : team_.count() >= 3 ? "Jouer à 3"
                                                      : "Jouer à 2";
        const float playW = std::min(box.w * 0.42f, std::max(ui.s(200), ui.text().measure(play, FontFace::Bold, ui.s(20)).x + ui.s(60)));
        UIContext::ButtonStyle ps;
        ps.primary = true;
        ps.enabled = team_.count() >= 2 && ready && chosenLevel() != nullptr;
        ps.fontSize = ui.fitFont(play, FontFace::Bold, 20, playW - ui.s(24), 0.6f);
        const Rect playRect{box.right() - playW, rowY, playW, rowH};
        if (cframe::button(ui, "play", playRect, play, ps)) start();
        ui.newBadge("play", playRect, "coop");  // 2.62: « NOUVEAU » until the button is reached
        {
            const bool note = keysNoteTimer_ > 0.0f;
            const std::string t = note ? keysNote_ : "À deux, l'équipe est classée en Duo ; à trois, en Trio. Les classements ne se mélangent jamais.";
            const float room = box.w - playW - ui.s(20);
            const float fs = std::max(ui.fitFont(t, FontFace::Body, 15, room * 2.0f, 0.75f), 11.5f / ui.s(1.0f));
            const Vec2 sz = ui.text().measureWrapped(t, FontFace::Body, ui.s(fs), room);
            ui.labelWrapped(t, {box.x, rowY + std::max(0.0f, (rowH - sz.y) * 0.5f)}, room, fs, note ? ui.theme().warm : Color{143, 155, 189, 255});
        }
        // The devices of this PC, above the row.
        const auto pads = reg.listed(SDL_GetTicks(), 10000);
        const float lineH = ui.s(34);
        const float wanted = ui.s(44) + static_cast<float>(pads.size() + 1) * (lineH + ui.s(4)) + ui.s(10);
        const float devH = std::clamp(wanted, ui.s(120), std::max(ui.s(120), (rowY - ui.s(12) - y) * 0.36f));
        const Rect devRect{box.x, rowY - ui.s(12) - devH, box.w, devH};
        drawDevices(devRect, pads, lineH);
        // Three places side by side.
        const float cardsH = devRect.y - ui.s(12) - y;
        const float cw = (box.w - ui.s(24)) / 3.0f;
        ui.pushId("seats");
        for (int i = 0; i < 3; ++i) drawSeat(i, {box.x + static_cast<float>(i) * (cw + ui.s(12)), y, cw, cardsH});
        ui.popId();
    }

    /// What is held now on pad `number` (and on the keyboard and the mouse), read raw.
    HeldInputs heldOn(int number, int player) const {
        const PadEntry* p = g_.app.input().devices().byNumber(number);
        return g_.app.input().heldInputs(p && p->connected ? p->id : 0, g_.settings.playerInput(std::max(0, player)).gamepad.triggerThreshold);
    }

    /// Whether any button (or trigger) of that pad is pressed now: its line lights in the list.
    bool anyPressed(int number) const {
        const HeldInputs h = heldOn(number, 0);
        return h.padButtons != 0 || padBindingHeld(PadBinding::axisPos(SDL_GAMEPAD_AXIS_LEFT_TRIGGER), h) ||
               padBindingHeld(PadBinding::axisPos(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER), h);
    }

    /// The buttons shown on a player's card, lit while pressed: its main keys on the keyboard
    /// (its own profile), the face buttons, shoulders and triggers of its pad (its glyphs).
    std::vector<std::pair<std::string, bool>> liveChips(int player) {
        std::vector<std::pair<std::string, bool>> out;
        const LocalDevice& d = team_.device(player);
        if (d.isKeyboard()) {
            const InputBindings& b = g_.settings.playerInput(player);
            const HeldInputs held = g_.app.input().heldInputs();
            for (Action a : {Action::MoveLeft, Action::MoveRight, Action::Jump, Action::Attack, Action::Interact}) {
                const SDL_Scancode sc = b.keys[static_cast<size_t>(a)][0];
                if (sc == SDL_SCANCODE_UNKNOWN) continue;
                const std::string t = keyName(sc);
                if (std::any_of(out.begin(), out.end(), [&](const auto& c) { return c.first == t; })) continue;
                out.emplace_back(t, keyBindingHeld(sc, held));
            }
        } else if (d.isPad()) {
            const PadEntry* p = g_.app.input().devices().byNumber(d.pad);
            const GamepadStyle style = p ? p->style : GamepadStyle::Generic;
            const HeldInputs held = heldOn(d.pad, player);
            for (const PadBinding& pb :
                 {PadBinding::button(SDL_GAMEPAD_BUTTON_SOUTH), PadBinding::button(SDL_GAMEPAD_BUTTON_EAST), PadBinding::button(SDL_GAMEPAD_BUTTON_WEST),
                  PadBinding::button(SDL_GAMEPAD_BUTTON_NORTH), PadBinding::button(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER),
                  PadBinding::button(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER), PadBinding::axisPos(SDL_GAMEPAD_AXIS_LEFT_TRIGGER),
                  PadBinding::axisPos(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)})
                out.emplace_back(padBindingName(pb, style), padBindingHeld(pb, held));
        }
        return out;
    }

    void drawSeat(int i, const Rect& c) {
        UIContext& ui = g_.ui;
        Renderer& r = ui.r();
        const bool filled = i < team_.count();
        const Color color = coopColor(i);
        const Color dim{154, 160, 200, 255}, soft{201, 205, 240, 255};
        r.fillRoundedRect(c, ui.s(16), filled ? Color{22, 29, 66, 255} : Color{17, 22, 47, 255});
        r.drawRoundedRect(c, ui.s(16), filled ? color : Color{90, 74, 154, 255}, ui.s(2));
        const float in = ui.s(14), x = c.x + in, w = c.w - in * 2.0f;
        float y = c.y + in;
        const LocalDevice dev = filled ? team_.device(i) : LocalDevice::none();
        const DeviceRegistry& reg = g_.app.input().devices();
        const PadEntry* pad = dev.isPad() ? reg.byNumber(dev.pad) : nullptr;
        const bool here = filled && (dev.isKeyboard() || (pad && pad->connected));
        // Header: « J1 » in the player's colour, the name, the state at the right.
        const float badge = ui.s(36);
        const std::string jn = "J" + std::to_string(i + 1);
        r.fillRoundedRect({x, y, badge, badge}, ui.s(10), filled ? color : color.withAlpha(110));
        ui.label(jn, {x + badge * 0.5f, y + badge * 0.5f}, ui.fitFont(jn, FontFace::Title, 16, badge - ui.s(6)), Color{11, 16, 40, 255}, Align::Center,
                 FontFace::Title, VAlign::Middle);
        const std::string state = !filled ? "En attente" : here ? "Prêt" : "Sans périphérique";
        const float pf = ui.fitFont(state, FontFace::Bold, 13, w * 0.4f, 0.8f);
        const float pillW = ui.text().measure(state, FontFace::Bold, ui.s(pf)).x + ui.s(18);
        const Rect pill{x + w - pillW, y + (badge - ui.s(26)) * 0.5f, pillW, ui.s(26)};
        r.fillRoundedRect(pill, ui.s(8), !filled ? Color{42, 47, 90, 255} : here ? Color{31, 94, 58, 255} : Color{110, 40, 40, 255});
        ui.label(state, pill.center(), pf, Color{238, 240, 255, 255}, Align::Center, FontFace::Bold, VAlign::Middle);
        {
            const std::string name = filled ? seatName(i) : "Place libre";
            const float room = pill.x - ui.s(10) - (x + badge + ui.s(10));
            const float nf = ui.fitFont(name, FontFace::Bold, 18, room, 0.7f);
            ui.label(ui.elide(name, FontFace::Bold, nf, room), {x + badge + ui.s(10), y + badge * 0.5f}, nf, ui.theme().text, Align::Left, FontFace::Bold,
                     VAlign::Middle);
        }
        y += badge + ui.s(10);
        // The device: its icon, its name, what goes with it.
        std::string line1, line2;
        if (!filled) {
            const bool freePad = std::any_of(reg.all().begin(), reg.all().end(),
                                             [&](const PadEntry& p) { return p.connected && team_.owner(LocalDevice::gamepad(p.number)) < 0; });
            line1 = freePad ? "Appuyez sur Start ou A" : "Branchez une manette";
            line2 = freePad ? "sur une manette libre pour rejoindre" : "de plus pour un joueur de plus";
        } else if (dev.isKeyboard()) {
            line1 = "Clavier + souris";
            line2 = "touches du profil " + jn;
        } else if (pad) {
            line1 = padLabel(*pad);
            const char* glyphs = pad->style == GamepadStyle::Xbox          ? "glyphes Xbox"
                                 : pad->style == GamepadStyle::PlayStation ? "glyphes PlayStation"
                                 : pad->style == GamepadStyle::Switch      ? "glyphes Switch"
                                                                           : "glyphes génériques";
            const bool rumble = g_.settings.playerInput(i).gamepad.rumble;
            line2 = pad->connected ? std::string(glyphs) + (rumble ? " · vibration activée" : " · vibration coupée")
                                   : "débranchée : rebranchez-la ou changez de périphérique";
        } else {
            line1 = "Aucun périphérique";
            line2 = "« Changer de périphérique » ou A sur une manette libre";
        }
        const float iconW = ui.s(52), textX = x + ui.s(12) + iconW + ui.s(10), textRoom = x + w - ui.s(12) - textX;
        const float f1 = ui.fitFont(line1, FontFace::Bold, 17, textRoom, 0.7f);
        const float h1 = ui.text().measure(line1, FontFace::Bold, ui.s(f1)).y;
        const float h2 = std::min(ui.text().measureWrapped(line2, FontFace::Body, ui.s(13), textRoom).y, ui.s(40));
        const float boxH = std::max(ui.s(76), h1 + ui.s(4) + h2 + ui.s(20));
        const Rect devBox{x, y, w, boxH};
        r.fillRoundedRect(devBox, ui.s(14), Color{13, 20, 48, 255});
        const Vec2 ic{x + ui.s(12) + iconW * 0.5f, devBox.center().y};
        if (!filled) {
            ui.label("+", ic, 40, color, Align::Center, FontFace::Title, VAlign::Middle);
        } else if (dev.isKeyboard()) {
            // A small keyboard: its frame and three rows of keys.
            const Rect kb{ic.x - iconW * 0.5f, ic.y - ui.s(16), iconW, ui.s(32)};
            r.drawRoundedRect(kb, ui.s(5), color, ui.s(2));
            for (int row = 0; row < 3; ++row)
                for (int k = 0; k < 5; ++k)
                    r.fillRect({kb.x + ui.s(6) + static_cast<float>(k) * ui.s(8.4f), kb.y + ui.s(6) + static_cast<float>(row) * ui.s(7.5f), ui.s(5), ui.s(4.5f)},
                               color.withAlpha(200));
        } else {
            r.fillCircle(ic, ui.s(20), here ? color : color.withAlpha(90));
            r.fillCircle(ic, ui.s(8), Color{13, 20, 48, 255});
        }
        float ty = devBox.center().y - (h1 + ui.s(4) + h2) * 0.5f;
        ui.label(ui.elide(line1, FontFace::Bold, f1, textRoom), {textX, ty}, f1, ui.theme().text, Align::Left, FontFace::Bold);
        ty += h1 + ui.s(4);
        ui.labelWrapped(line2, {textX, ty}, textRoom, 13, dim);
        y = devBox.bottom() + ui.s(10);
        // The buttons at the bottom (filled places): one under the other, the full width.
        const float bh = ui.s(38), bgap = ui.s(8);
        const float buttonsTop = filled ? c.bottom() - in - bh * 2.0f - bgap : c.bottom() - in;
        if (filled) {
            std::vector<LocalDevice> avail = availableDevices();
            const bool other = std::any_of(avail.begin(), avail.end(), [&](const LocalDevice& d) { return !(d == dev) && team_.isFree(d); });
            UIContext::ButtonStyle bs;
            bs.small = true;
            bs.enabled = other;
            const std::string change = "Changer de périphérique";
            bs.fontSize = ui.fitFont(change, FontFace::Bold, 15, w - ui.s(16), 0.6f);
            if (cframe::button(ui, "change" + std::to_string(i), {x, buttonsTop, w, bh}, change, bs) && team_.cycle(i, avail)) {
                rumbleFor(i);
                g_.uiSound("ui_confirm");
            }
            ui.newBadge("change" + std::to_string(i), {x, buttonsTop, w, bh}, "coop.devices", i == 0, true);
            UIContext::ButtonStyle ks;
            ks.small = true;
            const std::string keys = "Touches…";
            ks.fontSize = ui.fitFont(keys, FontFace::Bold, 15, w - ui.s(16), 0.6f);
            if (cframe::button(ui, "keys" + std::to_string(i), {x, buttonsTop + bh + bgap, w, bh}, keys, ks)) openKeys(i);
            ui.newBadge("keys" + std::to_string(i), {x, buttonsTop + bh + bgap, w, bh}, "coop.keys", i == 0, true);
        }
        // The buttons it presses, lit live (rows that fit only), then the hint (if it fits).
        const float chipH = ui.s(28), chipGap = ui.s(6), limit = buttonsTop - ui.s(8);
        if (filled) {
            float cx = x, cy = y;
            bool any = false;
            for (const auto& [text, on] : liveChips(i)) {
                const float cwid = ui.text().measure(text, FontFace::Bold, ui.s(13)).x + ui.s(18);
                if (cx > x && cx + cwid > x + w) {
                    cx = x;
                    cy += chipH + chipGap;
                }
                if (cy + chipH > limit) break;
                const Rect chip{cx, cy, std::min(cwid, w), chipH};
                r.fillRoundedRect(chip, ui.s(7), on ? Color{62, 230, 214, 255} : Color{26, 33, 72, 255});
                if (!on) r.drawRoundedRect(chip, ui.s(7), Color{57, 67, 122, 255}, ui.s(1));
                ui.label(ui.elide(text, FontFace::Bold, 13, chip.w - ui.s(8)), chip.center(), 13, on ? Color{11, 16, 40, 255} : soft, Align::Center,
                         FontFace::Bold, VAlign::Middle);
                cx += chip.w + chipGap;
                any = true;
            }
            if (any) y = cy + chipH + ui.s(10);
        }
        std::string hint;
        if (!filled) hint = "B sur cette manette pour quitter la place. Une seule place par périphérique.";
        else if (dev.isKeyboard()) hint = "Les touches appuyées s'allument : vous vérifiez que c'est bien le vôtre.";
        else if (dev.isPad()) hint = i == 0 ? "La manette vibre une fois quand on lui attribue cette place." : "La manette vibre une fois quand on lui attribue cette place ; B pour la quitter.";
        if (!hint.empty()) {
            const float hh = ui.text().measureWrapped(hint, FontFace::Body, ui.s(13), w).y;
            if (y + hh <= limit) ui.labelWrapped(hint, {x, y}, w, 13, Color{185, 191, 230, 255});
        }
    }

    /// « PÉRIPHÉRIQUES BRANCHÉS »: the keyboard and every pad, whose player has it, plugged or
    /// unplugged (a pad unplugged stays a few seconds); a pad's line lights while a button of it
    /// is pressed (to tell which is which).
    void drawDevices(const Rect& box, const std::vector<PadEntry>& pads, float lineH) {
        UIContext& ui = g_.ui;
        Renderer& r = ui.r();
        cframe::panel(ui, box, true, 16);
        const float in = ui.s(14), x = box.x + in, w = box.w - in * 2.0f;
        const std::string title = "PÉRIPHÉRIQUES BRANCHÉS";
        const float tf = ui.fitFont(title, FontFace::Bold, 15, w * 0.45f, 0.7f);
        const float tw = ui.text().measure(title, FontFace::Bold, ui.s(tf)).x;
        const float headY = box.y + ui.s(12);
        ui.label(title, {x, headY}, tf, Color{159, 216, 255, 255}, Align::Left, FontFace::Bold);
        {
            const std::string t = "mis à jour en direct · appuyez sur un bouton pour le reconnaître";
            const float room = w - tw - ui.s(16);
            if (room > ui.s(80)) {
                const float fs = ui.fitFont(t, FontFace::Body, 13, room, 0.8f);
                ui.label(ui.elide(t, FontFace::Body, fs, room), {x + w, headY}, fs, Color{154, 160, 200, 255}, Align::Right, FontFace::Body);
            }
        }
        const float top = headY + ui.text().measure(title, FontFace::Bold, ui.s(tf)).y + ui.s(10);
        const Rect view{box.x + ui.s(4), top, box.w - ui.s(8), box.bottom() - ui.s(8) - top};
        const float rowsH = static_cast<float>(pads.size() + 1) * (lineH + ui.s(4));
        ui.beginScroll("devices", view, rowsH);
        float y = view.y - ui.scrollOffset();
        const uint64_t now = SDL_GetTicks();
        auto line = [&](const std::string& name, int owner, bool connected, bool lit, const std::string& state) {
            const Rect row{x, y, w - ui.s(10), lineH};
            r.fillRoundedRect(row, ui.s(8), lit ? Color{30, 52, 96, 255} : connected ? Color{22, 29, 66, 255} : Color{30, 20, 36, 255});
            r.fillCircle({row.x + ui.s(16), row.center().y}, ui.s(6), connected ? Color{124, 240, 168, 255} : Color{255, 138, 138, 255});
            const float stateW = row.w * 0.26f, ownerW = row.w * 0.26f;
            const float nameX = row.x + ui.s(32), nameW = row.right() - stateW - ownerW - ui.s(16) - nameX;
            const float nf = ui.fitFont(name, FontFace::Body, 15, nameW, 0.75f);
            ui.label(ui.elide(name, FontFace::Body, nf, nameW), {nameX, row.center().y}, nf, ui.theme().text, Align::Left, FontFace::Body, VAlign::Middle);
            const std::string who = owner >= 0 ? "J" + std::to_string(owner + 1) + " · " + seatName(owner) : connected ? "libre" : "—";
            const float ox = row.right() - stateW - ownerW - ui.s(8);
            ui.label(ui.elide(who, FontFace::Body, 13, ownerW), {ox, row.center().y}, 13, Color{185, 191, 230, 255}, Align::Left, FontFace::Body,
                     VAlign::Middle);
            const float sx = row.right() - stateW;
            ui.label(ui.elide(state, FontFace::Body, 13, stateW - ui.s(8)), {sx, row.center().y}, 13,
                     connected ? Color{124, 240, 168, 255} : Color{255, 176, 176, 255}, Align::Left, FontFace::Body, VAlign::Middle);
            y += lineH + ui.s(4);
        };
        line("Clavier et souris", team_.owner(LocalDevice::keyboard()), true, false, "branchés");
        for (const PadEntry& p : pads) {
            std::string state = "branchée";
            if (!p.connected) state = "débranchée il y a " + std::to_string(static_cast<int>((now - p.changedMs) / 1000)) + " s";
            line(padLabel(p), team_.owner(LocalDevice::gamepad(p.number)), p.connected, p.connected && anyPressed(p.number), state);
        }
        ui.endScroll();
    }

    // ------------------------------------------------------------ network drawing

    /// A card with a title and a wrapped text; returns the y under the text.
    float card(const Rect& c, const std::string& title, const std::string& text) {
        UIContext& ui = g_.ui;
        cframe::panel(ui, c, false, 14);
        const float in = ui.s(16), w = c.w - in * 2.0f;
        const float fs = ui.fitFont(title, FontFace::Bold, 20, w, 0.7f);
        ui.label(ui.elide(title, FontFace::Bold, fs, w), {c.x + in, c.y + in}, fs, ui.theme().text, Align::Left, FontFace::Bold);
        float y = c.y + in + ui.text().measure(title, FontFace::Bold, ui.s(fs)).y + ui.s(10);
        if (!text.empty()) y += ui.labelWrapped(text, {c.x + in, y}, w, 15, Color{201, 211, 238, 255}).y + ui.s(12);
        return y;
    }

    void drawNet(const Rect& box) {
        UIContext& ui = g_.ui;
        // The last error, at the bottom, wrapped (never over the rest: the rest stops above it).
        Rect area = box;
        if (!netError_.empty()) {
            const Vec2 sz = ui.text().measureWrapped(netError_, FontFace::Body, ui.s(15), box.w);
            ui.labelWrapped(netError_, {box.x, box.bottom() - sz.y}, box.w, 15, ui.theme().danger);
            area.h -= sz.y + ui.s(12);
        }
        if (link_) drawNetLobby(area);
        else if (mode_ == 1) drawLanChoice(area);
        else drawOnlineChoice(area);
    }

    void drawLanChoice(const Rect& box) {
        UIContext& ui = g_.ui;
        const float gap = ui.s(12);
        const Rect left{box.x, box.y, box.w * 0.42f, box.h};
        const Rect right{left.right() + gap, box.y, box.right() - left.right() - gap, box.h};
        float y = card(left, "Héberger sur ce PC",
                       "Ce PC fait le relais de la partie : les joueurs du réseau local la trouvent dans leur liste. Ni compte ni serveur.");
        const float in = ui.s(16), w = left.w - in * 2.0f;
        UIContext::ButtonStyle ps;
        ps.primary = true;
        ps.enabled = chosenLevel() != nullptr;
        if (cframe::button(ui, "host", {left.x + in, y, w, ui.s(48)}, "Héberger la partie", ps)) hostLan();
        y += ui.s(60);
        if (previous_ && previous_->mode == CoopSetup::Mode::Lan && previous_->localSeat >= 0 && !previous_->address.empty() &&
            rejoinRow(ui, {left.x + in, y, w, ui.s(48)}))
            rejoin();
        y = card(right, "Parties du réseau local", "");
        const float rw = right.w - in * 2.0f;
        // The address of a PC, typed (the list may not reach a PC behind a router).
        const float fieldY = right.bottom() - in - ui.s(48);
        const float joinW = std::max(ui.s(150), ui.text().measure("Rejoindre", FontFace::Bold, ui.s(20)).x + ui.s(40));
        ui.textField("address", {right.x + in, fieldY, rw - joinW - ui.s(10), ui.s(48)}, joinAddress_, "Adresse d'un PC (ex. 192.168.1.20)", 64);
        UIContext::ButtonStyle js;
        js.enabled = !joinAddress_.empty();
        if (cframe::button(ui, "joinaddr", {right.right() - in - joinW, fieldY, joinW, ui.s(48)}, "Rejoindre", js))
            joinNet(makeLanTransport(joinAddress_, net::kLanPort));
        const auto games = search_.games();
        const Rect list{right.x + in, y, rw, fieldY - ui.s(12) - y};
        if (games.empty()) {
            ui.labelWrapped("Recherche des parties hébergées sur le réseau local…", {list.x, list.y}, list.w, 15, ui.theme().textDim);
            return;
        }
        const float rowH = ui.s(58), gap2 = ui.s(8);
        ui.beginScroll("lan", list, static_cast<float>(games.size()) * (rowH + gap2));
        float ry = list.y - ui.scrollOffset();
        ui.pushId("lan");
        for (size_t i = 0; i < games.size(); ++i) {
            const LanGame& g = games[i];
            i18n::Verbatim theirs;  // a name chosen by the host: never translated
            const std::string sub = g.title + " · " + std::to_string(g.players) + "/3" + (g.started ? " · en cours" : "");
            if (ui.listItem(std::to_string(i), {list.x, ry, list.w - ui.s(14), rowH}, g.host + " (" + g.address + ")", false, sub)) {
                joinAddress_ = g.address;
                joinNet(makeLanTransport(g.address, g.port));
            }
            ry += rowH + gap2;
        }
        ui.popId();
        ui.endScroll();
    }

    void drawOnlineChoice(const Rect& box) {
        UIContext& ui = g_.ui;
        if (!g_.online.loggedIn()) {
            card(box, "Jouer en ligne", "Connectez-vous à Cosmic Online (menu En ligne) pour créer un salon ou rejoindre celui d'un ami.");
            return;
        }
        const float gap = ui.s(12), in = ui.s(16);
        const Rect left{box.x, box.y, box.w * 0.42f, box.h};
        const Rect right{left.right() + gap, box.y, box.right() - left.right() - gap, box.h};
        float y = card(left, "Créer un salon", "Vous êtes l'hôte : invitez un ou deux amis, ou ouvrez le salon à tous.");
        const float w = left.w - in * 2.0f;
        // 2.121: private (invitation only, by default) or public (« Salons publics »).
        int vis = createPublic_ ? 1 : 0;
        if (coopui::segmented(ui, "createvis", {left.x + in, y, w, ui.s(40)}, {"Privé", "Public"}, vis)) createPublic_ = vis == 1;
        y += ui.s(48);
        const std::string visNote = createPublic_ ? "Public : listé pour tous les joueurs connectés jusqu'à ce qu'il soit complet."
                                                  : "Privé : seuls vos amis invités entrent.";
        y += ui.labelWrapped(visNote, {left.x + in, y}, w, 14, Color{185, 191, 230, 255}).y + ui.s(12);
        UIContext::ButtonStyle ps;
        ps.primary = true;
        ps.enabled = chosenLevel() != nullptr && !busy_;
        if (y + ui.s(48) <= left.bottom() - in && cframe::button(ui, "create", {left.x + in, y, w, ui.s(48)}, busy_ ? "Connexion…" : "Créer un salon", ps))
            createRoom();
        y += ui.s(60);
        if (previous_ && previous_->mode == CoopSetup::Mode::Online && previous_->localSeat >= 0 && !previous_->roomId.empty() &&
            y + ui.s(48) <= left.bottom() - in && rejoinRow(ui, {left.x + in, y, w, ui.s(48)}))
            rejoin();
        // The right card: « Invitations reçues » or « Salons publics » (each counted).
        cframe::panel(ui, right, false, 14);
        const float rw = right.w - in * 2.0f;
        const int nInv = static_cast<int>((invitations_.is_array() ? invitations_.size() : 0) + (raidTests_.is_array() ? raidTests_.size() : 0));
        const int nPub = static_cast<int>(publicRooms_.is_array() ? publicRooms_.size() : 0);
        int list = onlineList_;
        if (coopui::segmented(ui, "lists", {right.x + in, right.y + in, rw, ui.s(42)},
                              {"Invitations reçues (" + std::to_string(nInv) + ")", "Salons publics (" + std::to_string(nPub) + ")"}, list))
            onlineList_ = list;
        const Rect area{right.x + in, right.y + in + ui.s(54), rw, right.bottom() - in - (right.y + in + ui.s(54))};
        if (onlineList_ == 1) drawPublicRooms(area);
        else drawInvitations(area);
    }

    /// 2.121: « Invitations reçues »: an administrator's invitations to a test of a raid first (« Accepter et
    /// rejoindre », « Refuser »), then the rooms of friends (one line each, whatever the times invited).
    void drawInvitations(const Rect& area) {
        UIContext& ui = g_.ui;
        Rect list = area;
        if (!answerError_.empty() || answering_) {
            const std::string t = answering_ ? std::string("Réponse envoyée au serveur…") : answerError_;
            const Vec2 sz = ui.text().measureWrapped(t, FontFace::Body, ui.s(14), area.w);
            ui.labelWrapped(t, {area.x, area.bottom() - sz.y}, area.w, 14, answering_ ? ui.theme().textDim : ui.theme().danger);
            list.h -= sz.y + ui.s(10);
        }
        const size_t nTests = raidTests_.is_array() ? raidTests_.size() : 0, nRooms = invitations_.is_array() ? invitations_.size() : 0;
        if (nTests + nRooms == 0) {
            ui.labelWrapped("Aucune invitation pour l'instant : un ami vous invite depuis son salon.", {list.x, list.y}, list.w, 15, ui.theme().textDim);
            return;
        }
        const float testH = coopui::kTestCardHeight * ui.s(1.0f), rowH = ui.s(58), gap = ui.s(8);
        ui.beginScroll("invites", list, static_cast<float>(nTests) * (testH + gap) + static_cast<float>(nRooms) * (rowH + gap));
        float ry = list.y - ui.scrollOffset();
        ui.pushId("invites");
        const int64_t now = raidui::nowUtc(skew_);
        int clicked = -1;
        bool yes = false;
        for (size_t i = 0; i < nTests; ++i) {
            const Json& inv = raidTests_[i];
            coopui::TestCard c;
            c.head = raidtest::testTitle(inv);
            c.admin = jstr(inv.value("admin", Json::object()), "username");
            c.what = raidtest::describe(inv);
            c.state = raidtest::stateText(inv, now, &c.open);
            c.accepted = jstr(inv, "status") == "accepted";
            c.busy = answering_;
            const coopui::TestAnswer a = coopui::drawTestCard(ui, "rt" + std::to_string(i), {list.x, ry, list.w - ui.s(14), testH}, c);
            if (a != coopui::TestAnswer::None) {
                clicked = static_cast<int>(i);
                yes = a == coopui::TestAnswer::Accept;
            }
            ry += testH + gap;
        }
        for (size_t i = 0; i < nRooms; ++i) {
            const Json& v = invitations_[i];
            coopui::RoomLine line = coopui::invitationLine(v);
            line.enabled = !busy_;
            if (coopui::drawRoomLine(ui, "room" + std::to_string(i), {list.x, ry, list.w - ui.s(14), rowH}, line)) connectRoom(jstr(v, "room"), 255);
            ry += rowH + gap;
        }
        ui.popId();
        ui.endScroll();
        if (clicked >= 0) answerTest(Json(raidTests_[static_cast<size_t>(clicked)]), yes);
    }

    /// 2.121: « Salons publics »: the rooms anyone may join now (never full, never started), refreshed every 5 s.
    void drawPublicRooms(const Rect& list) {
        UIContext& ui = g_.ui;
        if (!publicRooms_.is_array() || publicRooms_.empty()) {
            ui.labelWrapped("Aucun salon public pour l'instant : créez-en un (« Public ») ou attendez qu'un joueur en ouvre un.", {list.x, list.y}, list.w, 15,
                            ui.theme().textDim);
            return;
        }
        const float rowH = ui.s(58), gap = ui.s(8);
        ui.beginScroll("public", list, static_cast<float>(publicRooms_.size()) * (rowH + gap));
        float ry = list.y - ui.scrollOffset();
        ui.pushId("public");
        for (size_t i = 0; i < publicRooms_.size(); ++i) {
            const Json& v = publicRooms_[i];
            // A room this game cannot play: another version of the rules, or of a campaign level.
            coopui::RoomLine line = coopui::publicRoomLine(v, kCoopSimulationVersion, [this](const std::string& id) { return levelHash(id); });
            line.enabled = line.enabled && !busy_;
            if (coopui::drawRoomLine(ui, "pub" + std::to_string(i), {list.x, ry, list.w - ui.s(14), rowH}, line)) connectRoom(jstr(v, "room"), 255);
            ry += rowH + gap;
        }
        ui.popId();
        ui.endScroll();
    }

    void drawNetLobby(const Rect& box) {
        UIContext& ui = g_.ui;
        float y = heading("ÉQUIPE", box.x, box.y);
        const Json& lobby = link_->lobby();
        if (!link_->connected()) {
            ui.label("Connexion au relais…", {box.x, y}, 18, ui.theme().textDim, Align::Left, FontFace::Body);
            return;
        }
        {
            const int rtt = link_->pingMs(link_->seat());
            const std::string t = rtt >= 0 ? "Liaison " + std::to_string(rtt) + " ms" : "Liaison : mesure…";
            ui.label(ui.elide(t, FontFace::Body, 15, box.w * 0.5f), {box.right(), box.y}, 15, ui.theme().accent, Align::Right, FontFace::Body);
        }
        const bool host = link_->seat() == 0;
        const Json seats = jfield(lobby, "seats", Json::array());
        int ready = 0;
        for (const auto& s : seats)
            if (jget<bool>(s, "ready", false)) ++ready;
        // The bottom row: leave, then « Prêt » or « Lancer ».
        const float rowH = ui.s(52), rowY = box.bottom() - rowH;
        const float bw = std::min(ui.s(260), box.w * 0.32f);
        if (cframe::button(ui, "leave", {box.x, rowY, bw, rowH}, "Quitter le salon")) {
            leaveNet();
            return;
        }
        // 2.121, online: public or private (the host changes it before the game; the others read it).
        if (mode_ == 2) {
            const bool open = jstr(lobby, "visibility") == "public";
            const float rowH2 = ui.s(40);
            if (host) {
                const float segW = std::min(ui.s(300), box.w * 0.45f);
                int vis = open ? 1 : 0;
                if (coopui::segmented(ui, "roomvis", {box.x, y, segW, rowH2}, {"Privé", "Public"}, vis, !visBusy_) && (vis == 1) != open) setVisibility(vis == 1);
                const std::string t = open ? "Listé dans « Salons publics » : tout joueur connecté peut entrer." : "Seuls vos amis invités entrent.";
                const float room = box.w - segW - ui.s(14);
                if (room > ui.s(60)) {
                    const float fs = ui.fitFont(t, FontFace::Body, 14, room, 0.8f);
                    ui.label(ui.elide(t, FontFace::Body, fs, room), {box.x + segW + ui.s(14), y + rowH2 * 0.5f}, fs, Color{185, 191, 230, 255}, Align::Left,
                             FontFace::Body, VAlign::Middle);
                }
            } else {
                const std::string t = open ? "Salon public : tout joueur connecté peut entrer." : "Salon privé : sur invitation de l'hôte.";
                const float fs = ui.fitFont(t, FontFace::Body, 15, box.w, 0.8f);
                ui.label(ui.elide(t, FontFace::Body, fs, box.w), {box.x, y + rowH2 * 0.5f}, fs, Color{185, 191, 230, 255}, Align::Left, FontFace::Body,
                         VAlign::Middle);
            }
            y += rowH2 + ui.s(10);
        }
        UIContext::ButtonStyle ps;
        ps.primary = true;
        const bool levelHere = room_ == Room::Ready;
        const std::string notHere = room_ == Room::Fetching     ? "Niveau en route…"
                                    : room_ == Room::Installing ? "Installation…"
                                    : room_ == Room::Failed     ? "Niveau manquant"
                                                                : "Vérification…";
        const float statusRight = box.right() - bw - ui.s(16);
        if (host && !link_->lobbySupported()) {
            // A relay before 2.146: the host is ready by itself and starts the game (« Lancer »).
            // 0305: online, the room's level here too (an administrator in the room may have changed it). 2.145: never while a
            // change of the level is on its way; START says the level the host sees (a relay that checks it starts nothing
            // for another one).
            const bool changing = levelChanging();
            ps.enabled = seats.size() >= 2 && ready >= static_cast<int>(seats.size()) && levelHere && !changing;
            std::string t = "Lancer · " + std::to_string(ready) + " / " + std::to_string(seats.size()) + " prêts";
            if (changing) t = "Changement du niveau…";
            else if (!levelHere) t = notHere;
            if (cframe::button(ui, "start", {box.right() - bw, rowY, bw, rowH}, t, ps) && ps.enabled)
                link_->startGame(static_cast<int>(seats.size()), roomLevel_.hash);
        } else {
            // 2.63.5: « Prêt » only once the room's level is here, in its version. 2.145: the relay's word (what this game
            // asked last may not have reached it, or be for a level the room left); READY says the level it is for.
            // 2.146: the host too (a relay that has kFeatureLobby): the room starts by itself once everyone is ready.
            const bool mine = readyInRoom();
            ps.selected = mine;
            ps.enabled = levelHere && !(host && levelChanging());
            std::string label = mine ? (link_->lobbySupported() ? "Plus prêt" : "Prêt · annuler") : "Je suis prêt";
            if (!levelHere) label = notHere;
            if (cframe::button(ui, "ready", {box.right() - bw, rowY, bw, rowH}, label, ps) && ps.enabled) link_->setReady(!mine, roomLevel_.hash);
        }
        // 2.146: between the two buttons, how far the team is from the start (the room's countdown once everyone is ready).
        if (link_->lobbySupported()) {
            const float sx = box.x + bw + ui.s(16), sw = statusRight - sx;
            std::string t;
            if (countdownEnd_ >= 0.0f) {
                const int left = static_cast<int>(std::ceil(countdownEnd_ - t_));
                t = left > 0 ? "Tout le monde est prêt — départ dans " + std::to_string(left) : std::string("Départ…");
            } else if (seats.size() < 2) {
                t = "En attente d'un autre joueur…";
            } else {
                t = std::to_string(ready) + " / " + std::to_string(seats.size()) + " prêts · départ automatique quand tout le monde est prêt";
            }
            if (sw > ui.s(80)) {
                const Color c = countdownEnd_ >= 0.0f ? ui.theme().accent : Color{201, 211, 238, 255};
                const float fs = ui.fitFont(t, FontFace::Bold, 16, sw, 0.7f);
                ui.label(ui.elide(t, FontFace::Bold, fs, sw), {sx + sw * 0.5f, rowY + rowH * 0.5f}, fs, c, Align::Center, FontFace::Bold, VAlign::Middle);
            }
        }
        const float cardsH = rowY - ui.s(12) - y;
        const float cw = (box.w - ui.s(24)) / 3.0f;
        // 2.121: the friends invited who are not in the room yet, one per free place (each can be cancelled there).
        const std::vector<std::string> waiting = coopui::waitingInvites(lobby);
        size_t nextWaiting = 0;
        for (int i = 0; i < 3; ++i) {
            const Json* seat = nullptr;
            for (const auto& s : seats)
                if (jget<int>(s, "seat", -1) == i) seat = &s;
            std::string pending;
            if (!seat && host && mode_ == 2 && nextWaiting < waiting.size()) pending = waiting[nextWaiting++];
            drawNetSeat(i, {box.x + static_cast<float>(i) * (cw + ui.s(12)), y, cw, cardsH}, seat, host, pending);
        }
    }

    void drawNetSeat(int i, const Rect& c, const Json* seat, bool host, const std::string& pending = {}) {
        UIContext& ui = g_.ui;
        Renderer& r = ui.r();
        const Color color = coopColor(i);
        cframe::panel(ui, c, false, 14);
        if (seat) r.drawRoundedRect(c, ui.s(14), color, ui.s(2));
        const float in = ui.s(14), w = c.w - in * 2.0f;
        float y = c.y + in;
        ui.label("JOUEUR " + std::to_string(i + 1), {c.x + in, y}, 13, Color{143, 155, 189, 255}, Align::Left, FontFace::Bold);
        if (seat && playing_ && link_ && i == link_->seat()) {
            // 2.146: this player's keys move its Nova (the room left after « JOUEUR n » only).
            const std::string tag = "◆ TU CONTRÔLES NOVA";
            const float room = w - ui.text().measure("JOUEUR " + std::to_string(i + 1), FontFace::Bold, ui.s(13)).x - ui.s(12);
            if (room > ui.s(40)) {
                const float tf = ui.fitFont(tag, FontFace::Bold, 12, room, 0.75f);
                ui.label(ui.elide(tag, FontFace::Bold, tf, room), {c.right() - in, y}, tf, color, Align::Right, FontFace::Bold);
            }
        }
        y += ui.s(26);
        if (!seat) {
            if (host && mode_ == 2) {
                UIContext::ButtonStyle bs;
                bs.enabled = !roomId_.empty();
                if (cframe::button(ui, "invite" + std::to_string(i), {c.x + in, y, w, ui.s(44)}, "Inviter un ami", bs)) inviting_ = true;
                y += ui.s(56);
                if (!pending.empty()) {
                    // 2.121: a friend invited, not here yet: « Annuler l'invitation » next to their name.
                    {
                        i18n::Verbatim theirs;  // a player's name
                        const std::string name = friendName(pending);
                        const float fs = ui.fitFont(name, FontFace::Bold, 17, w, 0.7f);
                        ui.label(ui.elide(name, FontFace::Bold, fs, w), {c.x + in, y}, fs, ui.theme().text, Align::Left, FontFace::Bold);
                        y += ui.text().measure(name, FontFace::Bold, ui.s(fs)).y + ui.s(4);
                    }
                    const std::string st = "invité · en attente";
                    const float sf = ui.fitFont(st, FontFace::Body, 14, w, 0.8f);
                    ui.label(ui.elide(st, FontFace::Body, sf, w), {c.x + in, y}, sf, Color{185, 191, 230, 255}, Align::Left, FontFace::Body);
                    y += ui.s(24);
                    UIContext::ButtonStyle cs;
                    cs.small = true;
                    cs.danger = true;
                    cs.enabled = !sending_.count(pending);
                    if (y + ui.s(40) <= c.bottom() - in &&
                        cframe::button(ui, "cancel" + std::to_string(i), {c.x + in, y, w, ui.s(40)}, "Annuler l'invitation", cs))
                        cancelInvite(pending);
                    y += ui.s(52);
                }
            }
            const bool open = link_ && jstr(link_->lobby(), "visibility") == "public";  // 2.121
            const std::string t = mode_ == 1 ? "Place libre : un joueur du réseau local la prend en rejoignant la partie."
                                  : open     ? "Place libre : un ami invité, ou tout joueur connecté (salon public), la prend en entrant."
                                             : "Place libre : un ami invité la prend en rejoignant le salon.";
            // Only what fits under the buttons above (never past the card).
            if (ui.text().measureWrapped(t, FontFace::Body, ui.s(15), w).y <= c.bottom() - in - y) ui.labelWrapped(t, {c.x + in, y}, w, 15, Color{201, 211, 238, 255});
            return;
        }
        // 2.146 (docs/COOP.md § 18): the texts at the top (name, « vous · hôte », the state), Nova on its platform under
        // them, the keys (this player's card) or what the player is doing (the others') at the bottom — one after the other.
        const bool mineCard = link_ && i == link_->seat();
        const bool play = link_ && link_->lobbySupported() && mode_ != 0;
        std::string name = jstr(*seat, "name", "Joueur").substr(0, 24);
        {
            i18n::Verbatim theirs;  // a player's name
            const float fs = ui.fitFont(name, FontFace::Bold, 20, w, 0.7f);
            ui.label(ui.elide(name, FontFace::Bold, fs, w), {c.center().x, y}, fs, ui.theme().text, Align::Center, FontFace::Bold);
            y += ui.text().measure(name, FontFace::Bold, ui.s(fs)).y + ui.s(6);
        }
        const int ping = jget<int>(*seat, "ping", -1);
        std::string detail = mineCard ? "vous" : (ping >= 0 ? std::to_string(ping) + " ms" : "liaison : mesure…");
        if (i == 0) detail += " · hôte";
        const float fs = ui.fitFont(detail, FontFace::Body, 15, w, 0.75f);
        ui.label(ui.elide(detail, FontFace::Body, fs, w), {c.center().x, y}, fs, Color{201, 211, 238, 255}, Align::Center, FontFace::Body);
        y += ui.text().measure(detail, FontFace::Body, ui.s(fs)).y + ui.s(8);
        const bool isReady = jget<bool>(*seat, "ready", false);
        const std::string state = isReady ? "Prêt" : "Pas encore prêt";
        const float sw = std::min(w, ui.text().measure(state, FontFace::Bold, ui.s(15)).x + ui.s(24));
        const Rect pill{c.center().x - sw * 0.5f, y, sw, ui.s(28)};
        if (pill.bottom() < c.bottom() - in) {
            r.drawRoundedRect(pill, ui.s(14), isReady ? color : Color{143, 155, 189, 255}, ui.s(1.2f));
            ui.label(state, pill.center(), 15, isReady ? color : Color{143, 155, 189, 255}, Align::Center, FontFace::Bold, VAlign::Middle);
        }
        y = pill.bottom() + ui.s(10);
        // The bottom texts, measured first: Nova gets the room between them and the state.
        const float hintsH = play ? drawCardFoot(i, seat, {c.x + in, 0.0f, w, 0.0f}, false) : 0.0f;
        const float footY = c.bottom() - in - hintsH;
        const Rect stage{c.x + in, y, w, std::max(0.0f, footY - ui.s(8) - y)};
        if (mineCard) myStage_ = stage;
        if (play && hintsH > 0.0f && footY > y) drawCardFoot(i, seat, {c.x + in, footY, w, hintsH}, true);
        if (stage.h < ui.s(40)) return;
        // The platform in the player's colour, Nova on it (the whole of its jumps inside the card: no text under it).
        const LobbyNova& n = novas_[static_cast<size_t>(i)];
        const float platH = ui.s(10);
        const Rect plat{stage.x + ui.s(8), stage.bottom() - platH, stage.w - ui.s(16), platH};
        r.fillRoundedRect(plat, platH * 0.5f, color.withAlpha(70));
        r.drawRoundedRect(plat, platH * 0.5f, color, ui.s(1.5f));
        const float spriteH = std::min(ui.s(130), (stage.h - platH) / 1.6f);
        ceilings_[static_cast<size_t>(i)] = spriteH > 0.0f ? (stage.h - platH - spriteH) / spriteH : 0.0f;
        if (mineCard && play && !playing_) {
            // Clicked, or reached with the keys / the gamepad and confirmed: this player moves its Nova.
            if (ui.hotspot("nova" + std::to_string(i), stage)) {
                playing_ = true;
                playFirstFrame_ = true;
            }
        }
        if (mineCard && playing_) r.drawRoundedRect(stage, ui.s(10), color.withAlpha(140), ui.s(1.5f));
        r.pushClip(stage);
        if (nova_ && nova_->texture) {
            const TexturePtr skin = coopSeatSkin(g_, i, mineCard ? g_.cosmeticLook("suit") : jstr(*seat, "suit").substr(0, 64));
            const Texture& tex = skin ? *skin : *nova_->texture;
            const Rect src = novaAnims_[static_cast<size_t>(i)].sourceRect();
            if (src.h > 0.0f) {
                const float k = spriteH / src.h, spriteW = src.w * k;
                const float room = std::max(0.0f, (plat.w - spriteW) * 0.5f);
                const float cx = plat.center().x + n.x * room;
                const float top = plat.y + ui.s(2) - spriteH - n.y * spriteH;
                // A turn on itself: its width follows the turn, its back shown half the way.
                const float turn = std::cos(n.spinPhase() * 6.2831853f);
                const float dw = spriteW * std::max(0.08f, std::fabs(turn));
                r.drawTexture(tex, &src, {cx - dw * 0.5f, top, dw, spriteH}, Color::white(), BlendMode::Alpha, n.left != (turn < 0.0f));
                // « Prêt »: sparkles in the player's colour around it.
                const float b = t_ - burstAt_[static_cast<size_t>(i)];
                if (b >= 0.0f && b < 0.9f) {
                    const Vec2 o{cx, top + spriteH * 0.5f};
                    for (int j = 0; j < 14; ++j) {
                        const float ang = static_cast<float>(j) * 0.4488f + static_cast<float>(i);
                        const float d = ui.s(30) + b * ui.s(150) * (0.7f + 0.3f * static_cast<float>(j % 3) / 2.0f);
                        r.fillCircle({o.x + std::cos(ang) * d, o.y + std::sin(ang) * d * 0.8f}, ui.s(3.5f) * (1.0f - b * 0.6f),
                                     color.withAlphaF(1.0f - b / 0.9f));
                    }
                }
            }
        }
        r.popClip();
    }

    /// 2.146: the bottom of a card — this player's: the keys that move Nova (its own, keyboard or gamepad: the device in
    /// use), or how to start playing with it; another player's: what they are doing. Measured into `area`'s width; drawn
    /// only when `draw`. Returns the height it takes.
    float drawCardFoot(int i, const Json* seat, const Rect& area, bool draw) {
        UIContext& ui = g_.ui;
        const float lineGap = ui.s(6);
        if (link_ && i != link_->seat()) {
            const bool isReady = seat && jget<bool>(*seat, "ready", false);
            const bool busy = novas_[static_cast<size_t>(i)].idleFor(t_) < 3.0f;
            const std::string t = isReady ? "Prêt à partir" : busy ? "Choisit encore… (s'amuse avec Nova)" : "Choisit encore…";
            const float h = ui.text().measureWrapped(t, FontFace::Body, ui.s(14), area.w).y;
            if (draw) ui.labelWrapped(t, {area.x, area.y}, area.w, 14, isReady ? coopColor(i) : Color{185, 191, 230, 255});
            return h;
        }
        const InputManager& in = g_.app.input();
        const bool pad = in.lastDevice() == InputDevice::Gamepad;
        const auto key = [&](Action a) { return pad ? actionPadName(in.bindings(), a, in.gamepadStyle()) : actionKeyName(in.bindings(), a); };
        struct Hint {
            std::vector<std::string> keys;
            std::string text;
        };
        std::vector<Hint> hints;
        if (playing_) {
            hints = {{{key(Action::MoveLeft), key(Action::MoveRight)}, "marcher"},
                     {{key(Action::Jump)}, "sauter"},
                     {{key(Action::MoveDown)}, "se baisser"},
                     {{key(Action::Attack)}, "tourner"},
                     {{key(Action::MenuBack)}, "boutons"}};
        } else {
            hints = {{{key(Action::MenuConfirm)}, ui.usingPointer() ? "ou clic sur Nova : jouer avec lui" : "sur Nova : jouer avec lui"}};
        }
        // Chips then their word, one after the other, onto the next line when the card is too narrow.
        const float fsKey = 13, fsText = 13;
        const float chipH = ui.s(22), chipPad = ui.s(7), gap = ui.s(5), itemGap = ui.s(12);
        float x = area.x, y = area.y;
        bool lineStarted = false;
        for (const Hint& h : hints) {
            float itemW = 0.0f;
            for (const std::string& k : h.keys) itemW += ui.text().measure(k, FontFace::Bold, ui.s(fsKey)).x + chipPad * 2.0f + gap;
            const float textW = std::min(area.w, ui.text().measure(h.text, FontFace::Body, ui.s(fsText)).x);
            itemW += textW;
            if (lineStarted && x + itemW > area.right()) {
                x = area.x;
                y += chipH + lineGap;
            }
            for (const std::string& k : h.keys) {
                const float kw = std::min(area.right() - x, ui.text().measure(k, FontFace::Bold, ui.s(fsKey)).x + chipPad * 2.0f);
                if (draw && kw > chipPad * 2.0f) {
                    const Rect chip{x, y, kw, chipH};
                    ui.r().fillRoundedRect(chip, ui.s(5), Color{38, 46, 84, 255});
                    ui.r().drawRoundedRect(chip, ui.s(5), Color{96, 110, 168, 255}, ui.s(1));
                    i18n::Verbatim keyName;  // a key's name, as the settings show it
                    ui.label(ui.elide(k, FontFace::Bold, fsKey, kw - chipPad), chip.center(), fsKey, ui.theme().text, Align::Center, FontFace::Bold,
                             VAlign::Middle);
                }
                x += kw + gap;
            }
            const float room = std::max(0.0f, area.right() - x);
            if (draw && room > ui.s(12))
                ui.label(ui.elide(h.text, FontFace::Body, fsText, room), {x, y + chipH * 0.5f}, fsText, Color{201, 211, 238, 255}, Align::Left,
                         FontFace::Body, VAlign::Middle);
            x += std::min(room, textW) + itemGap;
            lineStarted = true;
        }
        return y + chipH - area.y;
    }

    void drawInvite() {
        UIContext& ui = g_.ui;
        ui.r().fillRect({0, 0, ui.screenW(), ui.screenH()}, Color{2, 4, 10, 200});
        const float rowH = ui.s(58), gap = ui.s(8);
        const size_t n = friends_.is_array() ? friends_.size() : 0;
        const float W = std::min(ui.s(640), ui.screenW() - ui.s(40));
        const float listH = std::min(ui.screenH() - ui.s(240), std::max(rowH, static_cast<float>(n) * (rowH + gap)));
        const Rect box{(ui.screenW() - W) * 0.5f, (ui.screenH() - listH - ui.s(160)) * 0.5f, W, listH + ui.s(160)};
        cframe::panel(ui, box, true, 16);
        ui.label("Inviter un ami", {box.center().x, box.y + ui.s(36)}, 28, ui.theme().text, Align::Center, FontFace::Title, VAlign::Middle);
        const Rect view{box.x + ui.s(24), box.y + ui.s(76), box.w - ui.s(48), listH};
        if (n == 0) {
            ui.labelWrapped("Aucun ami à inviter : ajoutez des amis dans SOCIAL.", {view.x, view.y}, view.w, 16, ui.theme().textDim);
        } else {
            ui.beginScroll("friends", view, static_cast<float>(n) * (rowH + gap));
            float y = view.y - ui.scrollOffset();
            ui.pushId("friends");
            const std::vector<std::string> inRoom = roomInvited();
            for (size_t i = 0; i < n; ++i) {
                const Json& p = friends_[i].value("player", Json::object());
                const std::string id = jstr(p, "id");
                // 2.121: the relay's word (an invitation cancelled is no longer there).
                const bool done = std::find(inRoom.begin(), inRoom.end(), id) != inRoom.end();
                const coopui::FriendRow fr = coopui::friendRow(ui, {view.x, y, view.w - ui.s(14), rowH}, done);
                {
                    i18n::Verbatim theirs;
                    if (ui.listItem(std::to_string(i), fr.item, jstr(p, "username"), done) && !done) invite(id);
                }
                if (done) {
                    UIContext::ButtonStyle cs;
                    cs.small = true;
                    cs.danger = true;
                    cs.enabled = !sending_.count(id);
                    cs.fontSize = ui.fitFont("Annuler l'invitation", FontFace::Bold, 16, fr.cancel.w - ui.s(16), 0.6f);
                    if (cframe::button(ui, "cancel" + std::to_string(i), fr.cancel, "Annuler l'invitation", cs)) cancelInvite(id);
                }
                y += rowH + gap;
            }
            ui.popId();
            ui.endScroll();
        }
        if (cframe::button(ui, "closeinvite", {box.center().x - ui.s(120), box.bottom() - ui.s(64), ui.s(240), ui.s(48)}, "Fermer") || ui.backPressed())
            inviting_ = false;
    }

    void drawRules(const Rect& box) {
        UIContext& ui = g_.ui;
        Renderer& r = ui.r();
        cframe::panel(ui, box, false, 14);
        const float in = ui.s(16), x = box.x + in, w = box.w - in * 2.0f;
        const float top = heading("RÈGLES DE L'ÉQUIPE", x, box.y + in);
        // Measured first: the list scrolls when the column is too short for it.
        float total = 0.0f;
        for (const Rule& rule : kRules)
            total += ui.text().measureWrapped(rule.title, FontFace::Body, ui.s(15), w - ui.s(20)).y + ui.text().measureWrapped(rule.text, FontFace::Body, ui.s(13), w - ui.s(20)).y + ui.s(30);
        const Rect view{box.x + ui.s(4), top, box.w - ui.s(8), box.bottom() - in - top};
        ui.beginScroll("rules", view, total);
        float y = top - ui.scrollOffset();
        for (const Rule& rule : kRules) {
            const float th = ui.text().measureWrapped(rule.title, FontFace::Body, ui.s(15), w - ui.s(20)).y;
            const float bh = ui.text().measureWrapped(rule.text, FontFace::Body, ui.s(13), w - ui.s(20)).y;
            const Rect rb{x, y, w, th + bh + ui.s(22)};
            r.fillRoundedRect(rb, ui.s(8), Color{10, 17, 36, 255});
            ui.labelWrapped(rule.title, {x + ui.s(10), y + ui.s(8)}, w - ui.s(20), 15, rule.color);
            ui.labelWrapped(rule.text, {x + ui.s(10), y + ui.s(12) + th}, w - ui.s(20), 13, Color{201, 211, 238, 255});
            y = rb.bottom() + ui.s(8);
        }
        ui.endScroll();
    }

    /// 2.145 (docs/COOP.md § 17): « Choisir le niveau » — ONE list: the campaign planet by planet (locked as in solo, with
    /// its reason, never chosen), then the community's levels (EXTRÊME a tag of a line, never a list of its own); a search
    /// (name, planet, author, « EXTRÊME »); the current level marked and focused; at the right the level looked at (the
    /// focus of the keyboard or the gamepad, the mouse) with its preview. A line chosen (A, Entrée, a click) is the choice;
    /// « Annuler » or B / Échap closes without changing anything. Every line named by its level's key (a list read again
    /// never moves the focus to another level).
    void drawPicker() {
        UIContext& ui = g_.ui;
        Renderer& r = ui.r();
        r.fillRect({0, 0, ui.screenW(), ui.screenH()}, Color{2, 4, 10, 215});
        const float W = std::min(ui.s(1360), ui.screenW() - ui.s(48));
        const float H = std::min(ui.s(920), ui.screenH() - ui.s(48));
        const Rect box{(ui.screenW() - W) * 0.5f, (ui.screenH() - H) * 0.5f, W, H};
        cframe::panel(ui, box, true, 16);
        ui.pushId("picker");
        const float in = ui.s(28);
        float y = box.y + ui.s(20);
        {
            const std::string title = "Choisir le niveau";
            const float fs = ui.fitFont(title, FontFace::Title, 30, box.w - in * 2.0f);
            ui.label(title, {box.center().x, y}, fs, ui.theme().text, Align::Center, FontFace::Title);
            y += ui.text().measure(title, FontFace::Title, ui.s(fs)).y + ui.s(10);
        }
        if (link_) textPara("Le niveau choisi devient celui du salon pour toute l'équipe ; chacun redit « Prêt ».", box.x + in, y, box.w - in * 2.0f,
                            box.bottom(), 15, Color{201, 179, 255, 255});
        const auto rows = coopPickRows(levels_, pickQuery_, [this](const CoopLevel& l) { return lockOf(l); });
        const std::string current = currentKey();
        bool listed = false;
        for (const CoopPickRow& row : rows)
            if (row.kind == CoopPickRow::Kind::Level && !row.locked && row.key == pickKey_) listed = true;
        // The footer: « Niveaux en ligne… » (not in a room) at the left; « Annuler », « Choisir ce niveau » at the right.
        const float footH = ui.s(52), footY = box.bottom() - ui.s(20) - footH;
        const float colGap = ui.s(24);
        const float listW = (box.w - in * 2.0f - colGap) * 0.56f;
        const Rect listCol{box.x + in, y, listW, footY - ui.s(16) - y};
        const Rect prevCol{listCol.right() + colGap, y, box.right() - in - (listCol.right() + colGap), listCol.h};
        // The search (the list follows it from the next frame on).
        if (pickFocus_ && !listed) {
            ui.setFocus("search");
            pickFocus_ = false;
        }
        const Rect field{listCol.x, listCol.y, listCol.w, ui.s(46)};
        ui.textField("search", field, pickQuery_, "Rechercher : nom, planète, auteur, EXTRÊME…", 40);
        const Rect view{listCol.x, field.bottom() + ui.s(12), listCol.w, std::max(ui.s(60), listCol.bottom() - field.bottom() - ui.s(12))};
        const float groupH = ui.s(44), planetH = ui.s(38), rowH = ui.s(64), gap = ui.s(8), lineW = view.w - ui.s(14);
        auto heightOf = [&](const CoopPickRow& row) {
            switch (row.kind) {
                case CoopPickRow::Kind::Group: return groupH;
                case CoopPickRow::Kind::Planet: return planetH;
                case CoopPickRow::Kind::Note: return ui.text().measureWrapped(row.title, FontFace::Body, ui.s(15), lineW - ui.s(12)).y + ui.s(12);
                default: return rowH;
            }
        };
        std::string picked;
        if (rows.empty()) {
            ui.labelWrapped("Aucun niveau ne correspond à la recherche.", {view.x, view.y}, view.w, 16, ui.theme().textDim);
        } else {
            float contentH = 0.0f;
            for (const CoopPickRow& row : rows) contentH += heightOf(row) + gap;
            ui.beginScroll("list", view, contentH);
            float ry = view.y - ui.scrollOffset();
            ui.pushId("levels");
            for (const CoopPickRow& row : rows) {
                const float h = heightOf(row);
                const Rect rr{view.x, ry, lineW, h};
                switch (row.kind) {
                    case CoopPickRow::Kind::Group: {
                        const float fs = ui.fitFont(row.title, FontFace::Title, 22, rr.w, 0.7f);
                        ui.label(ui.elide(row.title, FontFace::Title, fs, rr.w), {rr.x + ui.s(4), rr.center().y}, fs, ui.theme().accent, Align::Left,
                                 FontFace::Title, VAlign::Middle);
                        break;
                    }
                    case CoopPickRow::Kind::Planet: coopui::drawPlanetHeading(ui, rr, row.title); break;
                    case CoopPickRow::Kind::Note: ui.labelWrapped(row.title, {rr.x + ui.s(6), rr.y + ui.s(4)}, lineW - ui.s(12), 15, ui.theme().textDim); break;
                    case CoopPickRow::Kind::Level: {
                        const std::string name = "lv:" + row.key;
                        if (pickFocus_ && row.key == pickKey_) {
                            ui.setFocus(name);  // the current level, focused on opening (the list scrolls to it)
                            pickFocus_ = false;
                        }
                        const bool theirs = levels_[static_cast<size_t>(row.level)].community;
                        if (coopui::drawLevelRow(ui, name, rr, row, row.key == current, theirs, row.key == current ? "actuel" : ""))
                            picked = row.key;
                        if (!row.locked && ui.focused(name)) pickKey_ = row.key;  // looked at: the keyboard, the gamepad, the mouse
                        break;
                    }
                }
                ry += h + gap;
            }
            ui.popId();
            ui.endScroll();
        }
        drawPickPreview(prevCol, pickKey_);
        // The footer.
        UIContext::ButtonStyle cs;
        const float bw = std::min(ui.s(300), (box.w - in * 2.0f - ui.s(24)) / 3.0f);
        const Rect choose{box.right() - in - bw, footY, bw, footH};
        const Rect cancel{choose.x - ui.s(12) - bw, footY, bw, footH};
        cs.fontSize = ui.fitFont("Annuler", FontFace::Bold, 20, bw - ui.s(24), 0.6f);
        const bool cancelled = cframe::button(ui, "cancel", cancel, "Annuler", cs);
        const int at = findCoopLevel(levels_, pickKey_);
        UIContext::ButtonStyle ps;
        ps.primary = true;
        ps.enabled = at >= 0 && lockOf(levels_[static_cast<size_t>(at)]).empty();
        const std::string ct = "Choisir ce niveau";
        ps.fontSize = ui.fitFont(ct, FontFace::Bold, 20, bw - ui.s(24), 0.6f);
        if (cframe::button(ui, "choose", choose, ui.elide(ct, FontFace::Bold, ps.fontSize, bw - ui.s(24)), ps) && ps.enabled) picked = pickKey_;
        bool online = false;
        if (!link_) {
            // Where the community's levels come from: NIVEAUX EN LIGNE (« Jouer en coop… » on a level brings it here).
            UIContext::ButtonStyle os;
            const std::string ot = "Niveaux en ligne…";
            const float ow = std::min(bw, cancel.x - ui.s(24) - (box.x + in));
            os.fontSize = ui.fitFont(ot, FontFace::Bold, 18, ow - ui.s(24), 0.6f);
            if (ow > ui.s(120)) online = cframe::button(ui, "online", {box.x + in, footY, ow, footH}, ui.elide(ot, FontFace::Bold, os.fontSize, ow - ui.s(24)), os);
        }
        ui.popId();
        if (online) {
            closePicker();
            leaveNet();
            g_.app.switchScene(makeOnlineLevels(g_), 0.3f);
            return;
        }
        if (!picked.empty()) confirmPick(picked);
        else if (cancelled || ui.backPressed()) closePicker();
    }

    /// 2.145: the level looked at in the picker: its preview, its name, where it comes from, its difficulty, this
    /// player's solo record, how a team is ranked on it, and why it is locked.
    void drawPickPreview(const Rect& col, const std::string& key) {
        UIContext& ui = g_.ui;
        const int i = findCoopLevel(levels_, key);
        if (i < 0) return;
        const CoopLevel& l = levels_[static_cast<size_t>(i)];
        const float picH = std::min(col.w * 9.0f / 16.0f, col.h * 0.48f);
        const Rect pic{col.x, col.y, picH * 16.0f / 9.0f, picH};
        drawPreview(pic, &l, planetOf(&l, nullptr));
        float y = pic.bottom() + ui.s(14);
        const float bottom = col.bottom();
        textLine(l.name, col.x, y, col.w, bottom, 26, FontFace::Title, ui.theme().text, l.community);
        const LevelFacts f = factsOf(l);
        sourceLine(f, col.x, y, col.w, bottom, 16);
        textLine(f.facts, col.x, y, col.w, bottom, 16, FontFace::Body, ui.theme().warm);
        if (const std::string why = lockOf(l); !why.empty()) textPara("Verrouillé : " + why, col.x, y, col.w, bottom, 15, ui.theme().warm);
        textPara(f.mode, col.x, y, col.w, bottom, 15, Color{201, 211, 238, 255});
    }

    GameServices& g_;
    cframe::Backdrop bg_;  // 2.83: the planets of the main menu
    std::optional<CoopSetup> previous_;
    bool resuming_ = false;                       // 2.144: the link asks for the kept game's steps
    std::optional<coopnet::ResumeAsk> resumeAsk_;
    std::future<std::vector<CoopLevel>> levelsFuture_;
    LevelPreloader preload_{g_.content};  // 2.143: the level chosen, read ahead
    std::vector<CoopLevel> levels_;
    bool levelsLoaded_ = false;
    int level_ = -1;
    std::string chosenKey_;  // 2.145: the level chosen, by its key (coopLevelKey)
    std::string wantedLevel_;
    LocalTeamDevices team_;  // 2.65: who plays with what on this PC (player 1 first)
    std::map<SDL_JoystickID, std::unique_ptr<LocalPad>> watchers_;
    std::vector<SDL_JoystickID> reserved_;
    std::string keysNote_;  // why « Touches… » opened nothing (no level chosen yet)
    float keysNoteTimer_ = 0.0f;
    AnimationSetPtr nova_;
    Animator anim_;
    // 2.146 (docs/COOP.md § 18): the cards' Novas, their clips, the room above each platform (in Nova's heights), a seat's
    // « Prêt » (its sparkles from then), the ready states read last (-1: nobody there), this player moving its Nova, the
    // room's countdown (t_ when it starts by itself; -1: none), the LOBBY read last.
    std::array<LobbyNova, 3> novas_{};
    std::array<Animator, 3> novaAnims_{};
    std::array<float, 3> ceilings_{0.6f, 0.6f, 0.6f};
    std::array<float, 3> burstAt_{-10.0f, -10.0f, -10.0f};
    std::array<int, 3> seen_{-1, -1, -1};
    bool playing_ = false, playFirstFrame_ = false, backEaten_ = false;
    Rect myStage_{};
    float countdownEnd_ = -1.0f;
    uint64_t lobbyRev_ = 0;
    // 2.145: the level picker open, its search, the level looked at (its key), the focus to give on opening and on closing.
    bool picking_ = false, pickFocus_ = false, focusChooser_ = false;
    std::string pickQuery_, pickKey_;
    LevelThumbnails thumbs_{g_, LevelThumbnails::defaultDir()};  // 2.145: the levels' previews (2.143)
    float t_ = 0.0f;
    // Network (local network, online).
    int mode_ = 0;  // 0: this PC, 1: the local network, 2: online
    std::unique_ptr<NetCoopLink> link_;
    std::shared_ptr<LanHost> host_;
    LanSearch search_;
    bool searching_ = false;
    std::string joinAddress_, roomId_, netError_;
    coopnet::RoomLevel hosted_;  // the level this PC's relay offers (local network)
    // 2.63.5: the level of the room on this PC: found, coming (host or Cosmic Online), or why not.
    enum class Room { None, Checking, Ready, Fetching, Installing, Failed };
    struct Installed {
        coopnet::RoomLevel level;
        std::string id, error;
        fs::path file;
    };
    Room room_ = Room::None;
    coopnet::RoomLevel roomLevel_;
    std::string roomLocal_, roomError_;
    int roomGen_ = 0, installGen_ = 0;
    bool fromHost_ = false;
    std::shared_ptr<std::atomic<size_t>> received_;
    std::future<Installed> installFuture_;
    Json invitations_, friends_;
    std::set<std::string> invited_;
    // 2.121: the invitations being sent or cancelled; a room created public; the list shown (0: the invitations,
    // 1: the public rooms); the public rooms and an administrator's invitations to a test, as last read.
    std::set<std::string> sending_;
    bool createPublic_ = false, visBusy_ = false, answering_ = false;
    bool levelBusy_ = false;  // 0305: a change of the room's level on its way
    std::optional<coopnet::RoomLevel> wantedRoom_;  // 2.145: the level the server took, until the relay says it
    std::string joinRoom_;    // 0305: makeCoopRoomJoin
    int onlineList_ = 0;
    Json publicRooms_ = Json::array(), raidTests_ = Json::array();
    std::string answerError_;
    int64_t skew_ = 0;
    float pubTimer_ = 0.0f;
    std::shared_ptr<int> life_ = std::make_shared<int>(0);
    bool busy_ = false, inviting_ = false;
    float invTimer_ = 0.0f;
};

}  // namespace

std::unique_ptr<Scene> makeCoopLobby(GameServices& g, std::optional<CoopSetup> previous, const std::string& level) {
    std::string wanted = level;
    if (wanted.empty() && previous) wanted = previous->levelId;
    return std::make_unique<CoopLobbyScene>(g, std::move(previous), std::move(wanted));
}

std::optional<CoopLobbyView> coopLobbyView(const Scene& scene) {
    if (const auto* lobby = dynamic_cast<const CoopLobbyScene*>(&scene)) return lobby->view();
    return std::nullopt;
}

std::unique_ptr<Scene> makeCoopRoomJoin(GameServices& g, const std::string& roomId) {
    auto lobby = std::make_unique<CoopLobbyScene>(g, std::nullopt, std::string());
    lobby->joinOnEnter(roomId);
    return lobby;
}

}  // namespace cosmic
