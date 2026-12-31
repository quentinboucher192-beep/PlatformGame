#include "game/gameplay/GameWorld.h"
#include "game/gameplay/LiquidJets.h"

#include <algorithm>
#include <cmath>
#include <map>

#include "engine/audio/AudioSystem.h"
#include "engine/core/DetMath.h"
#include "engine/core/Log.h"
#include "engine/physics/Collision.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyMechanics.h"
#include "game/enemies/EnemyProjectiles.h"
#include "game/enemies/HitParts.h"
#include "game/gameplay/ArenaStyles.h"
#include "game/gameplay/EntityFactory.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/Entities.h"
#include "game/gameplay/entities/Mechanics6.h"
#include "game/outremonde/Partie.h"
#include "game/gameplay/Afflictions.h"

namespace cosmic {

namespace {
/// 2.54 (statistics): the source of the blows of the lasting effects. Built with the program (never
/// on its first use, during a step: in the search, that step runs in a savestate's arena).
const std::string kLastingEffects = "Effets persistants (lave, nuages, ronces…)";
}  // namespace

GameWorld::GameWorld(WorldServices services, WorldMode mode) : services_(services), mode_(mode) {}

GameWorld::~GameWorld() = default;

void GameWorld::setKeysPerSlot(bool on) {
    if (keysPerSlot_ == on) return;
    keysPerSlot_ = on;
    player_.setKeysPerSlot(on);
    for (auto& x : extraPlayers_) x->setKeysPerSlot(on);  // 2.62: a team (set before load())
    if (shownTime_ > 0.0f || level_.startPowers.empty()) return;
    // Loaded but not started: the start powers as the new rule grants them (two powers on
    // the same old button are both kept with keys per slot). Untouched when it is the same.
    Player probe;
    probe.setKeysPerSlot(on);
    for (const auto& pid : level_.startPowers)
        if (const PowerDefinition* d = services_.content.power(pid)) probe.grantPower(*d);
    bool same = probe.powers().size() == player_.powers().size();
    for (size_t i = 0; same && i < probe.powers().size(); ++i) same = probe.powers()[i]->id() == player_.powers()[i]->id();
    if (same) return;
    player_.clearPowers();
    for (const auto& pid : level_.startPowers)
        if (const PowerDefinition* d = services_.content.power(pid)) player_.grantPower(*d);
}

bool GameWorld::load(const LevelData& level) {
    level_ = level;
    formesReglages_ = outremonde::reglagesDe(level_.metadata);  // 2.235: the visit's own settings of the forms
    enemyBinding_ = services_.content.enemyBindingOf(level_);
    hazards_ = BossHazards{};  // its colliders go with the physics below
    physics_.clear();
    entities_.clear();
    ++entityGen_;  // another world: the lists kept with the entities (harmful, kinds) are made again
    ambushes_.clear();
    entityById_.clear();
    enemies_.clear();
    pendingEnemies_.clear();
    parked_.clear();
    projectiles_.clear();
    messages_.clear();
    teamNotices_.clear();
    stats_ = RunStats{};
    boss_ = nullptr;
    interactable_ = nullptr;
    lockedZone_.reset();
    bossZone_.reset();
    activeZone_ = nullptr;
    time_ = 0.0f;
    shownTime_ = 0.0f;
    startHeld_ = false;
    decoyTimer_ = 0.0f;
    decoysBroken_ = 0;
    frozenPlatforms_.clear();  // their colliders went with physics_.clear()
    team_.clear();  // 2.62: rebuilt below for a team (loadTeam)
    extraPlayers_.clear();
    cur_ = &player_;
    curIndex_ = 0;
    revivesLeft_ = kTeamRevives;

    particles_.init(&services_.res);
    particles_.loadPresets(services_.content.effects());
    particles_.setQuality(offstage_ ? 0.0f : services_.particleQuality);  // 2.118: out of sight, none

    camera_.setBounds(level_.bounds);
    cameraWorld_ = -1;  // 2.184: framed again from the start (frameWorld)
    camera_.setZoom(level_.cameraZoom);
    camera_.setShakeEnabled(services_.screenShake);
    timer_.configure(level_.timerMode, level_.timeLimit, level_.onExpire);
    events_.load(level_.events);

    PlayerConfig cfg = PlayerConfig::fromJson(services_.content.playerConfig());
    player_.configure(cfg, services_.res.animation("animations/nova.json"));
    player_.clearPowers();
    player_.setKeysPerSlot(keysPerSlot_);
    for (const auto& pid : level_.startPowers)
        if (const PowerDefinition* d = services_.content.power(pid)) player_.grantPower(*d);
    player_.setPowerSlots(level_.powerSlots());
    powerOffer_.reset();

    buildStatic();
    // 2.112 (simulation 22): the zones of the level, before its objects (each one zoned takes the zone of its
    // place; its enemy, born in init, the zone of its object). Whatever the rules: only read with those of 22.
    zones_.build(level_);
    spawner_ = nullptr;
    spawnCounts_.clear();
    createEntities();
    for (auto& e : entities_) e->init(*this);
    styleArenaDoors(*this);  // titan 20 / Horloger 4, display only: an arena's doors in its giga-boss's style
    clockwork_.load(*this);  // Horlogerie (simulation 23): nothing at all in a level without clockwork
    for (auto& e : entities_)
        if (auto* cz = dynamic_cast<CombatZoneEntity*>(e.get()); cz && cz->ambush()) ambushes_.push_back(cz);
    // An arena wakes the zones of the enemies it lists as a player comes near it (they fight when it starts,
    // wherever the route puts them).
    for (auto& e : entities_) {
        auto* cz = dynamic_cast<CombatZoneEntity*>(e.get());
        if (!cz) continue;
        for (auto& o : entities_)
            if (o->zone >= 0 && o->type() == "enemy" && cz->lists(o->id())) zones_.addAnchor(o->zone, cz->box);
    }

    // Player start
    respawn_ = {level_.bounds.x + 64, level_.bounds.y + 64};
    for (const auto& o : level_.objects)
        if (o.type == "player_start") {
            respawn_ = o.rect.bottomCenter();
            respawnFaceLeft_ = o.prop<bool>("faceLeft", false);
        }
    // Totals for records
    for (const auto& o : level_.objects) {
        if (o.type == "shard") stats_.totalShards++;
        if (o.type == "hit_block" && o.propStr("contents", "") == "shards") stats_.totalShards += std::max(1, o.prop<int>("count", 1));
        if (o.type == "relic") stats_.totalRelics++;
        if (o.type == "secret_area") stats_.totalSecrets++;
        if (o.type == "enemy") stats_.totalEnemies++;
    }

    player_.spawn(*this, respawn_, respawnFaceLeft_, false);
    camera_.reset(respawn_ - Vec2{0, 20});
    flash_.a = 0;
    if (teamWanted_ > 1 && mode_ != WorldMode::Editor) loadTeam();  // 2.62: the other players

    if (mode_ == WorldMode::Editor) {
        player_.setHidden(true);
        state_ = WorldState::Playing;
        return true;
    }
    setMusic(level_.music);
    if (!level_.ambience.empty() && !offstage_) {
        std::string amb = services_.res.soundPath(level_.ambience);
        if (!amb.empty()) services_.audio.playAmbience(amb);
    }
    if (mode_ == WorldMode::Play && !level_.intro.empty()) {
        state_ = WorldState::Intro;
        startHeld_ = true;  // 2.92: until the clock starts (startHeld; the rules of 19 and after)
        forEachTeammate([](Player& p) {
            p.setHidden(true);
            p.controlEnabled = false;
        });
        cinematic_.start(level_.intro, *this);
    } else {
        beginPlay();
    }
    return true;
}

void GameWorld::buildStatic() {
    // Surface grip per terrain material, read from the tileset JSON ("friction", default 1).
    std::map<std::string, float> friction;
    auto frictionOf = [&](const std::string& material) {
        auto it = friction.find(material);
        if (it != friction.end()) return it->second;
        float f = 1.0f;
        if (auto j = resources().json("textures/tiles/" + material + ".json")) f = std::clamp(jget<float>(*j, "friction", 1.0f), 0.05f, 1.0f);
        friction[material] = f;
        return f;
    };
    for (const auto& o : level_.objects) {
        if (o.type == "solid" && o.prop<bool>("collision", true)) {
            // A wall that reaches the top of the level goes on up to the ceiling: the space
            // between the top of the level and the ceiling is never a way over it.
            Rect r = o.rect;
            if (r.y <= level_.bounds.y + 0.5f) {
                r.h += r.y - (level_.bounds.y - kCeilingMargin);
                r.y = level_.bounds.y - kCeilingMargin;
            }
            uint32_t id = physics_.add(r, ColliderKind::Solid, o.prop<bool>("grip", true) ? 0u : ColliderTag::NoGrip);
            float f = frictionOf(o.propStr("material", "ruin_stone"));
            if (f < 1.0f)
                if (Collider* c = physics_.get(id)) c->friction = f;
        } else if (o.type == "oneway") {
            physics_.add({o.rect.x, o.rect.y, o.rect.w, 4.0f}, ColliderKind::OneWay);
        }
    }
    // Invisible level borders (left / right / top) so nobody leaves the level: no route
    // over the top of the level.
    const Rect& b = level_.bounds;
    // 2.184 (simulation 33): each world walled on both sides (the void between two worlds is never crossed).
    for (size_t i = 0; i < level_.worlds.size(); ++i) {
        const Rect w = level_.worldRect(i);
        if (i > 0) physics_.add({w.x - 32, b.y - 400, 32, b.h + 800}, ColliderKind::Solid);
        if (i + 1 < level_.worlds.size()) physics_.add({w.right(), b.y - 400, 32, b.h + 800}, ColliderKind::Solid);
    }
    physics_.add({b.x - 32, b.y - 400, 32, b.h + 800}, ColliderKind::Solid);
    physics_.add({b.right(), b.y - 400, 32, b.h + 800}, ColliderKind::Solid);
    physics_.add({b.x - 32, b.y - kCeilingMargin - 64, b.w + 64, 64}, ColliderKind::Solid);
}

void GameWorld::createEntities() {
    for (const auto& o : level_.objects) {
        if (o.type == "solid" || o.type == "oneway" || o.type == "player_start") continue;
        auto e = EntityFactory::create(o);
        if (!e) {
            Log::warn("Unknown object type '{}' ({})", o.type, o.id);
            continue;
        }
        if (const LevelLayer* l = level_.findLayer(o.layer)) {
            e->layerOrder = l->order * 1000 + o.z;
            e->foreground = l->foreground;
        }
        // 2.112: what runs on its own time waits for its zone (LevelZones), which its whole reach wakes.
        if (LevelZones::zoned(o.type) || liquidSwellOf(o).on()) {  // simulation 48: a pool's waves too
            e->zone = zones_.zoneOf(o.rect.center());
            zones_.addAnchor(e->zone, LevelZones::reach(o));
        }
        entityById_[e->id()] = e.get();
        entities_.push_back(std::move(e));
    }
    std::stable_sort(entities_.begin(), entities_.end(),
                     [](const auto& a, const auto& b) { return a->layerOrder < b->layerOrder; });
}

LevelEntity* GameWorld::entity(const std::string& id) {
    auto it = entityById_.find(id);
    return it == entityById_.end() ? nullptr : it->second;
}

void GameWorld::startAt(Vec2 feet) {
    if (cinematic_.active()) cinematic_.skip(*this);
    respawn_ = feet;
    player_.spawn(*this, feet, false, false);
    // 2.62: a team starts side by side from there (never one inside another).
    for (size_t i = 1; i < team_.size(); ++i) team_[i].player->spawn(*this, freeSpot(feet, static_cast<int>(i)), false, false);
    camera_.reset(feet - Vec2{0, 20});
    if (state_ != WorldState::Playing) beginPlay();
    forEachTeammate([](Player& p) { p.controlEnabled = true; });
}

void GameWorld::startAt(Vec2 feet, bool faceLeft) {
    startAt(feet);
    respawnFaceLeft_ = faceLeft;
    forEachTeammate([&](Player& p) { p.facing = faceLeft ? -1.0f : 1.0f; });
}

void GameWorld::beginPlay() {
    state_ = WorldState::Playing;
    player_.controlEnabled = true;
    if (player_.state() == PlayerState::Hidden) player_.spawn(*this, respawn_, respawnFaceLeft_, true);
    // 2.62: the rest of the team appears beside player 1 (in order, each in a free spot).
    for (size_t i = 1; i < team_.size(); ++i) {
        Player& p = *team_[i].player;
        p.controlEnabled = true;
        if (p.state() == PlayerState::Hidden && team_[i].presence == Presence::Playing)
            p.spawn(*this, freeSpot(respawn_, static_cast<int>(i)), respawnFaceLeft_, true);
    }
    camera_.releaseScript();
    // 2.47.1: the clock starts when Nova can move. An intro that shows her appearing (watched to
    // the end) has played her materialisation already; a skipped one plays it now: the clock
    // waits for its end (fixedUpdate), so skipping the intro never costs time, watching it never
    // gives any.
    if (mode_ == WorldMode::Play) {
        if (player_.state() == PlayerState::Respawn) timerPending_ = true;
        else startClock();
    }
    emit("level", "levelStart");
}

void GameWorld::startClock() {
    timer_.start();
    startHeld_ = false;  // 2.92: the level starts with the clock (startHeld)
}

void GameWorld::heldStep(float dt) {
    // 2.92 (simulation 19): only the players' appearance goes on (Player::heldStep: their
    // materialisation, nothing else of theirs); the level waits as the load placed it. Its enemies
    // join the world's list (shown during the intro, standing where they appear): none of them
    // steps before the clock starts.
    if (team_.empty()) {
        player_.heldStep(dt);
    } else {
        for (TeamMember& m : team_)
            if (m.presence == Presence::Playing) m.player->heldStep(dt);
    }
    for (auto& e : pendingEnemies_) enemies_.push_back(std::move(e));
    pendingEnemies_.clear();
    updateCamera(dt);
}

void GameWorld::raidHoldStep(float dt) {
    // Titan 20 / Horloger 4: the zone waits for its gigaboss's entry film (game/raid/EntryFilms.h), as a held start.
    frozenStep_ = true;  // nothing moved (display only)
    shownTime_ += dt;
    heldStep(dt);
}

// ================================================================== update

Vec2 GameWorld::enemyAim() const { return decoyTimer_ > 0.0f ? decoyPos_ : player().center(); }

void GameWorld::fixedUpdate(const PlayerInput& in, float dt) {
    frozenStep_ = true;  // until the bodies step below (display only)
    // Waiting for the player to choose which power to keep: nothing moves (see stepWorld).
    if (powerOffer_ && mode_ != WorldMode::Editor) return;
    // 2.92 (simulation 19): a held start (startHeld) is not the simulation's time; the time shown goes
    // on. The step where the clock starts counts (below, before anything of the level moves).
    const bool held = startHeld();
    if (!held) time_ += dt;
    shownTime_ += dt;
    if (flashTimer_ > 0.0f) flashTimer_ = std::max(0.0f, flashTimer_ - dt);
    if (splitFlash_ > 0.0f) splitFlash_ -= dt;
    if (mode_ == WorldMode::Editor) return;
    if (coop()) updateTeamStandby();  // 2.62: the relay's standby flags (counted every step)

    if (hitStop_ > 0.0f) {
        hitStop_ -= dt;
        camera_.fixedUpdate(dt);
        return;
    }
    frozenStep_ = false;
    if (decoyTimer_ > 0.0f) decoyTimer_ = std::max(0.0f, decoyTimer_ - dt);

    cinematic_.fixedUpdate(*this, dt);  // also animates the letterbox / fades after the end
    if (state_ == WorldState::Intro && !cinematic_.active()) beginPlay();

    PlayerInput effective = (state_ == WorldState::Playing && !cinematic_.active()) ? in : PlayerInput{};

    if (state_ == WorldState::Playing) {
        if (timerPending_ && player_.state() != PlayerState::Respawn) {
            timerPending_ = false;
            startClock();
        }
        timer_.fixedUpdate(dt);
        if (timer_.expired() && !expiredHandled_) {
            expiredHandled_ = true;
            switch (timer_.onExpire()) {
                case ExpireAction::GameOver: failLevel("Temps écoulé !"); break;
                case ExpireAction::RestartCheckpoint:
                    timer_.addTime(60.0f);
                    expiredHandled_ = false;
                    hint("Temps écoulé : retour au dernier point de sauvegarde (+60 s)", 3.0f);
                    player_.kill(*this);
                    break;
                case ExpireAction::Continue: hint("Temps limite dépassé", 3.0f); break;
            }
        }
    }
    if (held) {
        if (startHeld()) {
            heldStep(dt);
            return;
        }
        time_ += dt;  // the clock started in this step: the level starts with it
    }
    if (ownStreams()) wakeZones();  // 2.112 (simulation 22): before anything of the level moves
    events_.fixedUpdate(*this, dt, timer_.elapsed());

    const bool clock = clockwork_.active();
    if (clock) {
        // Horlogerie (simulation 23): the time of each thing at this step (fields, freezes, winding keys) and the
        // players' inputs (the loops record them for their echoes), before anything moves.
        if (team_.empty()) {
            clockwork_.beginStep(*this, &effective, 1);
        } else {
            const bool control = state_ == WorldState::Playing && !cinematic_.active();
            std::vector<PlayerInput> ins(team_.size());
            for (size_t i = 0; i < team_.size(); ++i)
                if (control && i < teamInputs_.size() && team_[i].presence == Presence::Playing) ins[i] = teamInputs_[i];
            clockwork_.beginStep(*this, ins.data(), static_cast<int>(ins.size()));
        }
    }
    {
        HurtScope traps(*this, HurtOrigin::Hazard);  // 2.54 (statistics): the level's dangers
        for (size_t i = 0; i < entities_.size(); ++i) {
            if (!zoneAwake(entities_[i]->zone)) continue;  // 2.112: its zone runs
            float edt = clock ? dt * entities_[i]->timeScale : dt;
            // Raid « L'Horloger »: the moving platforms run on the arena's time too (setArenaTempo; 1: as before).
            if (arenaTempo_ != 1.0f && dynamic_cast<MovingPlatformEntity*>(entities_[i].get()) != nullptr) edt *= arenaTempo_;
            ShakeScope shakes(*this, entities_[i]->box);  // 2.129 (display only): a mechanism's shake is the world's, there
            entities_[i]->fixedUpdate(*this, edt);
        }
    }
    carryBodies();
    if (clock) clockwork_.carry(*this, dt);

    if (coop()) {
        // 2.62: each player in turn (docs/COOP.md, order of resolution).
        stepTeamPlayers(dt);
    } else {
        player_.onLadder = false;
        player_.inWater = false;
        player_.inLava = false;  // simulation 50
        player_.onLava = false;  // simulation 50: a lava mount
        player_.speedMultiplier = 1.0f;
        player_.updraft = 0.0f;
        // Horlogerie: Nova lives at the pace of the time field she is in (never frozen); out of it, at hers again.
        const float pdt = clock ? dt * clockwork_.bodyScaleAt(player_.center()) : dt;
        {
            HurtScope traps(*this, HurtOrigin::Hazard);
            updatePlayerOverlaps(pdt);
        }
        player_.fixedUpdate(*this, effective, pdt);
        // 2.48: the last solid ground under Nova (practice runs of hardcore levels come back there).
        if ((practiceRespawn_ || invincible()) && player_.grounded() && player_.state() != PlayerState::Dead &&
            player_.state() != PlayerState::Respawn && player_.vel.y >= 0.0f) {
            safeFeet_ = player_.feet();
            hasSafeFeet_ = true;
        } else if (level_.tutorial && player_.grounded() && player_.state() != PlayerState::Dead && player_.state() != PlayerState::Respawn &&
                   player_.vel.y >= 0.0f) {
            // 2.64, the tutorial: the last solid ground that does not move (a bubble pops, a platform goes).
            const Collider* ground = physics_.get(player_.groundCollider());
            if (ground && !ground->dynamic) {
                safeFeet_ = player_.feet();
                hasSafeFeet_ = true;
            }
        }
    }

    if (clock) clockwork_.stepEchoes(*this, dt);  // H12: the echoes of Nova, after the players

    // Time slow power: enemies (and, in updateProjectiles, their shots) run slower.
    // Raid « L'Horloger »: and on the arena's time (× 1 everywhere else: the same numbers as before).
    updateEnemies((timeSlow_ > 0.0f ? dt * timeSlowFactor_ : dt) * arenaTempo_);
    if (!hazards_.empty()) {
        // 2.54 (statistics): the lasting effects of the bosses' attacks.
        HurtScope lasting(*this, boss_ ? HurtOrigin::BossAttack : HurtOrigin::EnemyAttack, boss_, 0, &kLastingEffects);
        hazards_.fixedUpdate(*this, (timeSlow_ > 0.0f ? dt * timeSlowFactor_ : dt) * arenaTempo_);
    }
    updateProjectiles(dt);
    if (clock) clockwork_.syncFrozenShots(*this);  // H10, H16: a frozen shot is a step
    if (timeSlow_ > 0.0f) timeSlow_ = std::max(0.0f, timeSlow_ - dt);
    if (decoyTimer_ > 0.0f) updateDecoy();
    if (!frozenPlatforms_.empty() || !enemies_.empty()) syncFrozenPlatforms();

    const size_t entitiesBefore = entities_.size();
    entities_.erase(std::remove_if(entities_.begin(), entities_.end(),
                                   [&](const auto& e) {
                                       if (!e->removed) return false;
                                       entityById_.erase(e->id());
                                       if (interactable_ == e.get()) interactable_ = nullptr;
                                       return true;
                                   }),
                    entities_.end());
    if (entities_.size() != entitiesBefore) ++entityGen_;  // 2.77: the dangers' cache (GameWorld::harmful)

    checkKillPlane();
    if (coop()) updateTeamRules(dt);  // 2.62: revivals, the team's frame, everybody down
    updateCamera(dt);

    if (state_ == WorldState::Outro && !cinematic_.active()) state_ = WorldState::Completed;
}

void GameWorld::update(float dt) {
    particles_.update(dt);
    player_.update(*this, dt);
    // A team's other players animate as the first one does (display only, never the simulation): their
    // clip chosen from their state, their frames advancing. Before, only the first seat did: the others
    // stayed on the first frame of the last clip their simulation started (idle, a hit, the beam of a
    // revival…), in coop, in raids, their simulated players and the replays of a team alike.
    for (size_t i = 1; i < team_.size(); ++i)
        if (team_[i].player && team_[i].player != &player_) team_[i].player->update(*this, dt);
    for (auto& e : enemies_)
        if (!e->frozen() && zoneAwake(e->zone) && e->clockScale > 0.0f) {
            ShakeScope shakes(*this, e->box, e.get());  // 2.129: its steps that shake (its animation's events), where it is
            e->update(*this, dt * e->clockScale);  // a frozen enemy keeps its pose (2.112: one whose zone waits too; Horlogerie: one frozen in time)
        }
    for (auto& e : entities_) e->update(*this, dt);
    for (ParkedMount& m : parked_) m.anim.update(dt);  // 2.155, display only
    for (auto& m : messages_) m.age += dt;
    messages_.erase(std::remove_if(messages_.begin(), messages_.end(), [](const auto& m) { return m.age >= m.duration; }),
                    messages_.end());
}

const GameWorld::EntityKinds& GameWorld::kinds() const {
    const size_t now = entities_.size() + (entityGen_ << 32);
    if (kinds_.madeFor != now) {
        kinds_.platforms.clear();
        kinds_.cameraZones.clear();
        kinds_.weights.clear();
        kinds_.liquids.clear();
        for (const auto& e : entities_) {
            if (auto* mp = dynamic_cast<MovingPlatformEntity*>(e.get())) kinds_.platforms.push_back(mp);
            else if (auto* cz = dynamic_cast<CameraZoneEntity*>(e.get())) kinds_.cameraZones.push_back(cz);
            else if (dynamic_cast<PushBlockEntity*>(e.get()) || dynamic_cast<CarryBlockEntity*>(e.get())) kinds_.weights.push_back(e.get());
            else if (auto* lq = dynamic_cast<LiquidEntity*>(e.get())) kinds_.liquids.push_back(lq);
        }
        kinds_.madeFor = now;
    }
    return kinds_;
}

void GameWorld::carryBodies() {
    // 2.237: the creatures that a moving platform could carry this step, found once (cells of 256 px) and not every
    // creature for every platform (L'Outremonde: 4 900 creatures awake, many platforms). A creature only moves here by the
    // platforms' steps (`reach`, their sum): one whose feet, grown by it, touch no platform's top never touches one, and
    // the loop below meets the others in the same order: the same steps, to the bit.
    carryRiders_.clear();
    carryCells_.clear();
    {
        constexpr float kCell = 256.0f;
        float reach = 1.0f;
        for (MovingPlatformEntity* mp : movingPlatforms())
            if (const Vec2 d = mp->lastDelta(); d.lengthSq() >= 1e-8f) reach += std::abs(d.x) + std::abs(d.y);
        auto cellsOf = [&](const Rect& r, auto&& fn) {
            const int64_t x0 = static_cast<int64_t>(std::floor(r.x / kCell)), x1 = static_cast<int64_t>(std::floor(r.right() / kCell));
            const int64_t y0 = static_cast<int64_t>(std::floor(r.y / kCell)), y1 = static_cast<int64_t>(std::floor(r.bottom() / kCell));
            for (int64_t y = y0; y <= y1; ++y)
                for (int64_t x = x0; x <= x1; ++x)
                    if (fn((static_cast<uint64_t>(static_cast<uint32_t>(y)) << 32) | static_cast<uint32_t>(x))) return true;
            return false;
        };
        for (MovingPlatformEntity* mp : movingPlatforms())
            if (mp->lastDelta().lengthSq() >= 1e-8f)
                cellsOf(Rect{mp->box.x, mp->box.y - 1, mp->box.w, 3}.expanded(reach), [&](uint64_t c) {
                    carryCells_.insert(c);
                    return false;
                });
        if (!carryCells_.empty())
            for (auto& en : enemies_) {
                if (!zoneAwake(en->zone)) continue;  // 2.112: it waits for its zone, as placed
                const Rect feet{en->box.x, en->box.bottom() - 1, en->box.w, 3};
                if (cellsOf(feet.expanded(reach), [&](uint64_t c) { return carryCells_.count(c) != 0; })) carryRiders_.push_back(en.get());
            }
    }
    for (MovingPlatformEntity* mp : movingPlatforms()) {
        Vec2 d = mp->lastDelta();
        if (d.lengthSq() < 1e-8f) continue;
        auto carry = [&](Player& pl) {
            MoveOptions opt = pl.moveOptions();
            if (pl.groundCollider() == mp->colliderId() && pl.alive()) {
                physics_.move(pl.box, {d.x, 0.0f}, opt);
                pl.box.y += d.y;  // vertical carry is exact (platform pushes / pulls)
                pl.prevBox = pl.prevBox.translated(d);
            } else if (d.y < 0.0f && pl.alive() && pl.box.intersects(mp->box)) {
                // Rising platform pushing the player from below.
                pl.box.y = mp->box.y - pl.box.h;
            }
        };
        if (team_.empty()) {
            carry(player_);
        } else {
            for (size_t i = 0; i < team_.size(); ++i) {
                if (!solidMember(static_cast<int>(i))) continue;
                teamBodies(static_cast<int>(i), true);  // the others' bodies stop it, never move
                carry(*team_[i].player);
            }
            teamBodies(-1, false);
        }
        for (Enemy* en : carryRiders_) {  // the awake ones a platform can reach, in their order (above)
            Rect feet{en->box.x, en->box.bottom() - 1, en->box.w, 3};
            if (feet.intersects(Rect{mp->box.x, mp->box.y - 1, mp->box.w, 3})) en->box = en->box.translated(d);
        }
        // 2.229 (kCrateRideSimulation): a crate on it goes with it, and one it rises into is lifted onto it (it went through).
        // Snapped to its top, whether the crate moved before or after it this step; never carried while held.
        if (simVersion_ >= kCrateRideSimulation)
            for (LevelEntity* e : weights()) {
                auto* carry = dynamic_cast<CarryBlockEntity*>(e);
                Rect b = e->box;
                if ((carry && carry->carried()) || !zoneAwake(e->zone) || b.right() <= mp->box.x || b.x >= mp->box.right()) continue;
                if (b.bottom() < mp->box.y - std::max(d.y, 0.0f) - 1.5f || b.bottom() > mp->box.y + std::max(-d.y, 0.0f) + 2.0f) continue;
                b.y = mp->box.y - b.h;
                if (d.x != 0.0f) physics_.move(b, {d.x, 0.0f});  // a wall stops it (the platform, under it, never does)
                const Rect was = e->box;
                auto* push = carry ? nullptr : dynamic_cast<PushBlockEntity*>(e);
                if (carry) carry->rideTo(*this, b);
                else if (push) push->rideTo(*this, b);
                // 2.230 (kCrateRiderSimulation): who stands on it goes with it (she stayed behind, a rising one went up
                // through her); upright on its top only.
                if (simVersion_ < kCrateRiderSimulation || !(carry || push)) continue;
                const uint32_t id = carry ? carry->colliderId() : push->colliderId();
                forEachPlayer([&](Player& pl) {
                    if (!pl.alive() || pl.groundCollider() != id || std::abs(pl.box.bottom() - was.y) > 2.0f) return;
                    const Rect before = pl.box;
                    physics_.move(pl.box, {b.x - was.x, 0.0f}, pl.moveOptions());
                    pl.box.y = b.y - pl.box.h;
                    pl.prevBox = pl.prevBox.translated({pl.box.x - before.x, pl.box.y - before.y});
                });
            }
    }
}

void GameWorld::updatePlayerOverlaps(float dt) {
    // The current player (alone: the only one). 2.62: in a team, each player has its own
    // « inside » bit and its own interactable object.
    Player& pl = player();
    const bool team = !team_.empty();
    const uint8_t bit = team ? static_cast<uint8_t>(1u << curIndex_) : 0;
    LevelEntity*& interactable = team ? team_[static_cast<size_t>(curIndex_)].interactable : interactable_;
    interactable = nullptr;
    float best = 1e9f;
    for (size_t i = 0; i < entities_.size(); ++i) {
        LevelEntity* e = entities_[i].get();
        if (!e->active || e->removed) continue;
        if (e->interactable() && pl.alive() && e->box.expanded(8).intersects(pl.box)) {
            float d = distance(e->box.center(), pl.center());
            // 2.216 (simulation 37): the crate she carries comes first, never a second one lifted on top of it.
            if (simVersion_ >= kCarriedFirstSimulation)
                if (auto* c = dynamic_cast<CarryBlockEntity*>(e); c && c->carrier() == curIndex_) d = -1.0f;
            if (d < best) {
                best = d;
                interactable = e;
            }
        }
        if (!e->wantsPlayerOverlap()) continue;
        if (team) e->playerInside = (e->insideMask & bit) != 0;
        bool inside = pl.alive() && !pl.respawning() && e->overlaps(pl.box);
        if (inside && !e->playerInside) {
            e->playerInside = true;
            e->onPlayerEnter(*this);
        } else if (!inside && e->playerInside) {
            e->playerInside = false;
            e->onPlayerExit(*this);
        }
        if (inside) e->onPlayerStay(*this, dt);
        if (team) {
            e->insideMask = static_cast<uint8_t>(e->playerInside ? (e->insideMask | bit) : (e->insideMask & ~bit));
            e->playerInside = e->insideMask != 0;
        }
    }
}

void GameWorld::updateEnemies(float dt) {
    for (size_t i = 0; i < enemies_.size(); ++i) {
        Enemy* e = enemies_[i].get();
        if (!zoneAwake(e->zone)) continue;  // 2.112 (simulation 22): it waits for its zone, as placed
        // Horlogerie (simulation 23): its time (a field, a freeze: frozen, it waits as it is and hurts nobody).
        float edt = dt;
        if (clockwork_.active()) {
            e->clockScale = clockwork_.enemyScale(*e);
            if (e->clockScale <= 0.0f) {
                e->prevBox = e->box;  // still: drawn where it stands
                continue;
            }
            edt = dt * e->clockScale;
        }
        HurtScope blows(*this, e->def().isBoss ? HurtOrigin::BossAttack : HurtOrigin::EnemyAttack, e);  // 2.54 (statistics)
        SpawnerScope spawning(*this, e);  // 2.112: what it brings into the world draws from its stream
        ShakeScope shakes(*this, e->box, e);  // 2.129 (display only): its shakes are the world's, where it is
        // Raid « L'Horloger » (setFloors): it aims only at a player of its floor (nobody there: at nobody, it keeps its post
        // or its round) and hurts only them. Without floors: -1, nothing changes.
        const int aim = floored() ? aimIndex(e->center()) : 0;
        FloorScope reach(*this, floored() ? floorAt(e->center()) : -1);
        enemyBlind_ = floored() && aim < 0;
        if (!team_.empty()) {
            PlayerScope target(*this, floored() && aim >= 0 ? aim : targetIndex(e->center()));  // 2.62: its nearest player
            e->fixedUpdate(*this, edt);
            enemyBlind_ = false;
            continue;
        }
        e->fixedUpdate(*this, edt);
        enemyBlind_ = false;
    }
    enemies_.erase(std::remove_if(enemies_.begin(), enemies_.end(),
                                  [&](const auto& e) {
                                      if (!e->removable()) return false;
                                      if (boss_ == e.get()) boss_ = nullptr;
                                      hazards_.removeOwner(*this, e->uid());
                                      return true;
                                  }),
                   enemies_.end());
    for (auto& e : pendingEnemies_) enemies_.push_back(std::move(e));
    pendingEnemies_.clear();
}

void GameWorld::updateProjectiles(float frameDt) {
    for (auto& p : pendingProjectiles_) projectiles_.push_back(std::move(p));
    pendingProjectiles_.clear();
    // Enemy shots with rules of their own (a fuse, a mine, bounces…): Nova's shots may meet them. None: as before.
    const bool ruledShots = std::any_of(projectiles_.begin(), projectiles_.end(), [](const Projectile& q) { return q.rules && !q.fromPlayer; });
    for (auto& p : projectiles_) {
        if (!p.alive) continue;
        // Raid « L'Horloger » (setFloors): an enemy shot reaches only the players of its floor, and dies out of it.
        FloorScope shotFloor(*this, p.fromPlayer ? -1 : p.floor);
        if (!p.fromPlayer && p.floor >= 0 && floorAt(p.pos) != p.floor) {
            p.alive = false;
            particles_.emit(p.hitEffect, p.pos, 0.5f);
            continue;
        }
        // 2.129 (display only): what this shot shakes is its player's (a team's shot), else the world's where it flies.
        ShakeScope shotShakes(*this, p.fromPlayer ? p.seat : -1, Rect::fromCenter(p.pos, {p.radius * 2.0f, p.radius * 2.0f}), nullptr);
        // Enemy shots follow the time slow power; the player's never do.
        float dt = (!p.fromPlayer && timeSlow_ > 0.0f) ? frameDt * timeSlowFactor_ : frameDt;
        // Raid « L'Horloger »: the enemies' shots on the arena's time too (setArenaTempo; × 1 elsewhere).
        if (!p.fromPlayer && arenaTempo_ != 1.0f) dt *= arenaTempo_;
        if (clockwork_.active() && !clockwork_.regions().empty()) {
            // Horlogerie (simulation 23): a shot in a time field flies at its pace; frozen, it waits and hurts nobody.
            const float k = clockwork_.scaleAt(p.pos);
            if (k <= 0.0f) {
                p.prevPos = p.pos;
                continue;
            }
            dt *= k;
        }
        if (p.rules && !p.fromPlayer) {
            EnemyShots::step(*this, p, dt);  // game/enemies/EnemyProjectiles.cpp
            continue;
        }
        p.prevPos = p.pos;
        p.age += dt;
        p.life -= dt;
        if (p.life <= 0.0f) {
            p.alive = false;
            if (p.explosionRadius > 0.0f) explodeProjectile(p, p.pos);
            else if (p.clip != "shockwave") particles_.emit(p.hitEffect, p.pos, 0.6f);
            if (p.cloudRadius > 0.0f && !p.fromPlayer) cloudFromShot(p, p.pos);
            continue;
        }
        p.vel.y += p.gravity * dt;
        if (p.fromPlayer && !hazards_.empty()) hazards_.bendShot(p, dt);  // gravity wells (2.19)
        Player* seek = p.homing > 0.0f && p.age < p.homingTime && !p.fromPlayer ? shotAim(p) : nullptr;  // raid 2: of its floor
        if (seek && seek->alive()) {
            // Seeker: turns toward the player at a bounded rate (deterministic math).
            Vec2 to = seek->center() - p.pos;
            float want = dmath::atan2(to.y, to.x);
            float cur = dmath::atan2(p.vel.y, p.vel.x);
            float diff = want - cur;
            while (diff > kPi) diff -= 2.0f * kPi;
            while (diff < -kPi) diff += 2.0f * kPi;
            float step = std::clamp(diff, -p.homing * dt, p.homing * dt);
            float speed = p.vel.length();
            p.vel = Vec2{dmath::cos(cur + step), dmath::sin(cur + step)} * speed;
        }
        Vec2 np = p.pos + p.vel * dt;
        if (p.clip == "shockwave") {
            // Ground shockwave: dies at walls or ledges.
            Rect ahead = Rect::fromCenter(np, {4, 4});
            MoveOptions opt;
            opt.isEnemy = true;
            Rect below{np.x - 1, np.y + 4, 2, 6};
            if (physics_.overlapsSolid(ahead, opt) || !physics_.firstSolid(below, opt)) {
                bool hasGround = false;
                physics_.forEachIn(below, [&](const Collider& c) {
                    if (c.enabled && c.box.intersects(below)) hasGround = true;
                });
                if (physics_.overlapsSolid(ahead, opt) || !hasGround) {
                    p.alive = false;
                    continue;
                }
            }
            if (static_cast<int>(p.age * 30) % 2 == 0) particles_.emit("shockwave_dust", np + Vec2{0, 4}, 0.6f);
        } else if (auto t = physics_.raycast(p.pos, np, false, ColliderTag::EnemyOnly)) {
            Vec2 hit = p.pos + (np - p.pos) * *t;
            if (p.bounces > 0) {
                // Bounce: the axis whose move alone hits the scenery is reflected.
                --p.bounces;
                bool hx = physics_.raycast(p.pos, {np.x, p.pos.y}, false, ColliderTag::EnemyOnly).has_value();
                bool hy = physics_.raycast(p.pos, {p.pos.x, np.y}, false, ColliderTag::EnemyOnly).has_value();
                if (hy || !hx) p.vel.y = -p.vel.y * 0.55f;
                if (hx) p.vel.x = -p.vel.x * 0.6f;
                p.vel.x *= 0.85f;
                p.pos = hit - (np - p.pos).normalized() * 1.5f;
                playSound("sounds/bomb_drop.wav", p.pos, 0.4f, 1.3f);
                continue;
            }
            p.alive = false;
            if (p.explosionRadius > 0.0f) {
                explodeProjectile(p, hit);
                continue;
            }
            particles_.emit(p.hitEffect, hit, 0.8f);
            if (!p.hitSound.empty()) playSound(p.hitSound, hit, 0.6f);
            if (p.cloudRadius > 0.0f && !p.fromPlayer) cloudFromShot(p, hit);
            if (p.fromPlayer && p.type == DamageType::Wave) powerHit("wave", Rect::fromCenter(hit, {12, 12}), p.attackTag);
            if (p.fromPlayer && p.type == DamageType::ChargeShot) powerHit("charge_shot", Rect::fromCenter(hit, {16, 16}), p.attackTag);
            if (p.fromPlayer && p.fire) powerHit("fire", Rect::fromCenter(hit, {16, 16}), p.attackTag);  // simulation 52: a melting crystal
            continue;
        }
        p.pos = np;
        if (!p.fromPlayer && p.floor >= 0 && floorAt(p.pos) != p.floor) {
            p.alive = false;  // raid « L'Horloger »: out of its floor (the well, a lift's shaft): gone
            particles_.emit(p.hitEffect, p.pos, 0.5f);
            continue;
        }
        Rect pr = Rect::fromCenter(p.pos, {p.radius * 2, p.radius * 2});
        if (p.fromPlayer) {
            if (ruledShots && EnemyShots::meetPlayerShot(*this, p)) continue;  // spent on an enemy shot
            if (p.type == DamageType::Wave) powerHit("wave", pr, p.attackTag);
            if (p.type == DamageType::ChargeShot) powerHit("charge_shot", pr, p.attackTag);
            for (auto& e : enemies_) {
                if (!e->alive() || e->dormant() || e->intangible()) continue;  // 2.109: a shot passes through
                if (std::find(p.hitTargets.begin(), p.hitTargets.end(), e.get()) != p.hitTargets.end()) continue;
                float mult = 1.0f;  // 2.76.0: the part it touches (a boss that fights by parts), else its box as before
                if (!reaches(*e, *this, p.pos, p.radius, &mult)) continue;
                if (p.explosionRadius > 0.0f) {  // plasma bomb: bursts on the first enemy
                    p.alive = false;
                    explodeProjectile(p, p.pos);
                    break;
                }
                DamageInfo d;
                d.amount = p.damage * mult;
                d.type = p.type;
                d.source = p.pos - p.vel.normalized() * 8.0f;
                d.knockback = p.knockback;
                d.fromPlayer = true;
                {
                    AttackScope shot(*this, p.attackTag);  // 2.54 (statistics)
                    e->takeDamage(*this, d);
                }
                // 2.237 (« stunShooter »): a parried moon back on its shooter: it reels.
                if (p.stunOnHit > 0.0f && e->uid() == p.stunTarget) EnemyMechanics::stun(*e, *this, p.stunOnHit);
                p.hitTargets.push_back(e.get());
                particles_.emit(p.hitEffect, p.pos, 0.8f);
                if (!p.hitSound.empty()) playSound(p.hitSound, p.pos, 0.7f);
                hitStop(0.03f);
                if (--p.pierce < 0) {
                    p.alive = false;
                    break;
                }
            }
        } else if (Player* hitP = shotTarget(p)) {
            PlayerScope hitScope(*this, playerIndex(*hitP));  // 2.62: the player it touches (alone: the only one)
            if (hitP->shieldActive() && p.clip != "shockwave") {
                noteBlocked(p.damage);  // 2.68: the raids' contributions (the shield's bearer is current)
                // Reflect back at the enemies.
                p.vel = -p.vel * 1.25f;
                p.fromPlayer = true;
                p.reflected = true;
                if (!team_.empty()) p.seat = playerIndex(*hitP);  // 2.129, display only: now the shield bearer's shot
                p.type = DamageType::Wave;
                p.damage *= 2.0f;
                p.life = 2.0f;
                playSound("sounds/shield_block.wav", p.pos, 0.9f);
                particles_.emit("shield_hit", p.pos, 1.0f);
                continue;
            }
            if (p.explosionRadius > 0.0f) {
                p.alive = false;
                explodeProjectile(p, p.pos);
                continue;
            }
            DamageInfo d;
            d.amount = p.damage;
            d.type = p.type;
            d.source = p.pos - p.vel.normalized() * 8.0f;
            d.knockback = p.knockback;
            afflictFrom(d, p);  // its slow (simulation 57: its paralysis, poison, burn)
            {
                HurtScope shot(*this, static_cast<HurtOrigin>(p.origin), findEnemy(p.owner), p.uid, &p.attackName);  // 2.54 (statistics)
                damagePlayer(d);
            }
            if (p.clip != "shockwave") {
                p.alive = false;
                particles_.emit(p.hitEffect, p.pos, 0.8f);
                if (p.cloudRadius > 0.0f) cloudFromShot(p, p.pos);
            } else if (!team_.empty()) {
                // 2.62: a ground shockwave goes on: it reaches the other players it touches too.
                forEachPlayer([&](Player& q) {
                    if (&q == hitP || !q.alive() || !Collision::circleIntersectsRect(p.pos, p.radius, q.box)) return;
                    HurtScope shot(*this, static_cast<HurtOrigin>(p.origin), findEnemy(p.owner), p.uid, &p.attackName);
                    damagePlayer(d);
                });
            }
        }
    }
    projectiles_.erase(std::remove_if(projectiles_.begin(), projectiles_.end(), [](const auto& p) { return !p.alive; }),
                       projectiles_.end());
}

void GameWorld::cloudFromShot(const Projectile& p, Vec2 at) {
    // A puff of burning smoke where it burst; on the ground when it burst just above it.
    const float r = p.cloudRadius;
    const float h = std::max(24.0f, r * 1.1f);
    BossHazards::Cloud c;
    c.owner = p.cloudOwner;
    c.area = Rect::fromCenter(at, {r * 2.0f, h});
    Vec2 from{at.x, at.y - 4.0f}, to{at.x, at.y + h};
    if (auto t = physics_.raycast(from, to, true)) {
        float g = from.y + (to.y - from.y) * *t;
        c.area = {at.x - r, g - h, r * 2.0f, h};
        c.ground = true;
    }
    c.originX = at.x;
    c.spread = 0.25f;
    c.time = p.cloudTime > 0.0f ? p.cloudTime : 3.0f;
    c.damage = p.cloudDamage;
    c.color = p.cloudColor;
    c.ink = p.cloudInk;
    c.ash = p.cloudAsh;
    hazards_.addCloud(c);
    particles_.emit(c.ink ? "splash_water" : (c.ash ? "ash_cloud" : "fire_burst"), at, 1.4f);
    playSound("sounds/lava_bubble.wav", at, 0.6f, 0.8f);
}

void GameWorld::explodeProjectile(const Projectile& p, Vec2 at) {
    float r = p.explosionRadius;
    particles_.emit("explosion", at, std::max(0.8f, r / 32.0f));
    playSound("sounds/bomb_explode.wav", at, 0.9f);
    // 2.129: a player's bomb shakes its player's view; an enemy's, the world's (weak in a team, where it is seen).
    if (p.fromPlayer && p.seat >= 0) shakeMember(p.seat, 0.3f);
    else shakeAt(at, 0.3f, findEnemy(p.owner));
    rumble(0.4f, 0.6f, 160);
    DamageInfo d;
    d.amount = p.damage;
    d.type = DamageType::Explosion;
    d.source = at;
    d.knockback = std::max(p.knockback, 220.0f);
    afflictFrom(d, p);  // its slow (simulation 57: its paralysis, poison, burn)
    if (p.fromPlayer) {
        d.fromPlayer = true;
        AttackScope shot(*this, p.attackTag);  // 2.54 (statistics)
        damageEnemies(Rect::fromCenter(at, {r * 2, r * 2}), d, nullptr);
        powerHit("impulse", Rect::fromCenter(at, {r * 2, r * 2}));  // breaks cracked rock
    } else {
        forEachPlayer([&](Player& pl) {  // 2.62: every player in the blast (alone: the only one)
            if (!pl.alive() || !Collision::circleIntersectsRect(at, r, pl.box)) return;
            HurtScope shot(*this, static_cast<HurtOrigin>(p.origin), findEnemy(p.owner), p.uid, &p.attackName);  // 2.54 (statistics)
            damagePlayer(d);
        });
    }
}

void GameWorld::checkKillPlane() {
    forEachPlayer([&](Player& pl) {  // 2.62: each player of a team (alone: the only one)
        if (!pl.alive()) return;
        // 2.181: falling up out of the level (gravity_zone) is a fall too.
        if (pl.box.y > level_.effectiveKillY() || (pl.gravityFlipped() && pl.box.bottom() < level_.bounds.y - kCeilingMargin)) {
            if (level_.tutorial && team_.empty()) {  // 2.64: no deadly fall in the tutorial
                rescueGently();
                return;
            }
            if (!team_.empty()) team_[static_cast<size_t>(curIndex_)].fell = true;  // its soul: safe ground
            HurtScope fall(*this, HurtOrigin::Fall);  // 2.54 (statistics)
            pl.kill(*this);
            // Falling death: no point waiting at the bottom of the screen.
            hitStop_ = 0.0f;
        }
    });
}

/// 2.184: a level of several worlds shows only the world of `at` (display only): its band as the camera's bounds,
/// the camera brought there at once when it changes (a portal to another world).
void GameWorld::frameWorld(Vec2 at) {
    const int w = level_.worldAt(at);
    if (w < 0 || w == cameraWorld_) return;
    const bool moved = cameraWorld_ >= 0;
    cameraWorld_ = w;
    camera_.setBounds(level_.worldRect(static_cast<size_t>(w)));
    if (moved) camera_.reset(at - Vec2{0, 20});
}

void GameWorld::updateCamera(float dt) {
    if (!team_.empty()) {
        updateTeamCamera(dt);  // 2.62: the whole team in view; 2.131: or this computer's player, as alone
        return;
    }
    followCamera(dt, player_.center(), player_.vel, player_.facing, player_.grounded());
}

void GameWorld::followCamera(float dt, Vec2 at, Vec2 vel, float facing, bool grounded) {
    frameWorld(at);
    activeZone_ = nullptr;
    if (const CameraZone* bz = bossCameraZone()) {
        activeZone_ = bz;  // a boss fight: the whole arena in view
    } else if (lockedZone_) {
        activeZone_ = &*lockedZone_;
    } else {
        for (CameraZoneEntity* cz : cameraZones()) {
            if (cz->active && cz->box.contains(at)) {
                activeZone_ = &cz->zone();
                break;
            }
        }
    }
    camera_.setZone(activeZone_);
    camera_.setTeamArea(nullptr);  // 2.131: a team's followed player is framed alone
    // A giant arena (2.33: Singularis): it cannot be seen whole even at the widest, so the
    // camera follows Nova at its widest, leaning toward the boss (Nova always well inside the
    // view; the boss arrow shows it when it is out of sight). Other arenas fit: no lean.
    Vec2 lean;
    if (const CameraZone* bz = bossCameraZone(); bz && bz == activeZone_ && boss_ && boss_->alive() &&
                                                  camera_.fitZoom(bz->area) < Camera::kMinFitZoom - 0.001f) {
        Vec2 d = boss_->center() - at;
        const float hw = Camera::kViewWidth / Camera::kMinFitZoom * 0.5f, hh = Camera::kViewHeight / Camera::kMinFitZoom * 0.5f;
        lean = {std::clamp(d.x * 0.4f, -hw * 0.45f, hw * 0.45f), std::clamp(d.y * 0.25f, -hh * 0.3f, hh * 0.3f)};
    }
    camera_.setLean(lean);
    camera_.setTarget(at, vel, facing, grounded);
    camera_.fixedUpdate(dt);
}

// ================================================================ spawning

Enemy* GameWorld::spawnEnemy(const EnemyDefinition& def, Vec2 feet, bool faceLeft, const std::string& objectId,
                             float patrol) {
    if (def.assetRoot.empty() == false) services_.res.pushMount(def.assetRoot);
    auto anim = services_.res.animation(def.animation);
    if (!def.assetRoot.empty()) services_.res.popMount();
    // Per-world counter: a run must not depend on what was played before (replays).
    auto e = std::make_unique<Enemy>(def, anim, feet, faceLeft, objectId, patrol, nextEnemyUid_++);
    Enemy* raw = e.get();
    // 2.112 (simulation 22): its own stream, seeded from its identity (never from a count of the whole level),
    // and its zone. Whatever the rules (they may be set after the load): only read with those of 22.
    const auto [key, zone] = birthOf(def, objectId);
    raw->seedStream(key, seed_);
    raw->zone = zone;
    pendingEnemies_.push_back(std::move(e));
    return raw;
}

std::pair<uint64_t, int> GameWorld::birthOf(const EnemyDefinition& def, const std::string& objectId) {
    // The enemy of a level object: its id and how many times it was born there (an arena's wave, a fall's reset),
    // whoever asked for it (an event of a boss's phase too).
    const uint64_t object = hashBytes(objectId.data(), objectId.size());
    if (LevelEntity* o = objectId.empty() ? nullptr : entity(objectId)) {
        const uint32_t n = spawnCounts_[object]++;
        return {mixKeys(object, n), o->zone};
    }
    // Brought in by an enemy (a summon, a double, a valve, a split child...): the next key of its own, its zone.
    if (spawner_) return {spawner_->nextChildKey(), spawner_->zone};
    // Brought in by nobody (a raid's script, an editor's arena, a demo): its kind and its rank among those.
    const uint64_t kind = mixKeys(hashBytes(def.id.data(), def.id.size()), object);
    const uint32_t n = spawnCounts_[kind]++;
    return {mixKeys(kind, n), -1};
}

void GameWorld::seedGameplay(uint64_t seed) {
    seed_ = seed;
    sharedRng_.reseed(seed);
    // The enemies born at the load: their streams from the level's seed (their keys stay theirs).
    for (auto& e : enemies_) e->seedStream(e->streamKey(), seed);
    for (auto& e : pendingEnemies_) e->seedStream(e->streamKey(), seed);
}

uint64_t GameWorld::gameplayRngState() const {
    if (!ownStreams()) return sharedRng_.state();
    uint64_t h = mixKeys(0x5EED5u, static_cast<uint64_t>(enemies_.size() + pendingEnemies_.size()));
    for (const auto& e : enemies_) h = mixKeys(h, e->rngState());
    for (const auto& e : pendingEnemies_) h = mixKeys(h, e->rngState());
    return h;
}

void GameWorld::wakeZones() {
    if (zones_.allAwake()) return;
    // Every player still in the level (alone: the only one, whatever its state); a raid's vacant seat, a player
    // gone, never. The camera is never part of it.
    if (team_.empty()) {
        zones_.wakeNear(player_.center(), time_);
        return;
    }
    for (const TeamMember& m : team_)
        if (m.presence != Presence::Gone && m.presence != Presence::Vacant) zones_.wakeNear(m.player->center(), time_);
}

const EnemyDefinition* GameWorld::enemyDefinition(const std::string& id) const {
    if (const EnemyDefinition* d = services_.content.enemyFor(id, enemyBinding_)) return d;
    // A revision this game does not have (never for a level it ranks: its fingerprint needs it).
    if (auto b = enemyBinding_.find(id); b != enemyBinding_.end())
        Log::warn("Enemy '{}': revision {} unknown, the game's own definition is used", id, b->second);
    return services_.content.enemy(id);
}

Enemy* GameWorld::spawnEnemy(const std::string& defId, Vec2 feet, bool faceLeft, const std::string& objectId,
                             float patrol) {
    const EnemyDefinition* d = enemyDefinition(defId);
    if (!d) {
        Log::warn("Unknown enemy '{}'", defId);
        return nullptr;
    }
    return spawnEnemy(*d, feet, faceLeft, objectId, patrol);
}

void GameWorld::spawnProjectile(const Projectile& p) {
    pendingProjectiles_.push_back(p);
    // 2.54, statistics only: whose shot it is (nothing of it is read by the simulation).
    Projectile& q = pendingProjectiles_.back();
    q.uid = ++shotSerial_;
    if (q.fromPlayer) {
        q.attackTag = attackTag_;
        q.seat = shakeSource_.actor;  // 2.129, display only: whose shot it is (its shakes)
    } else {
        // Raid « L'Horloger » (setFloors): its floor, its shooter's (FloorScope of its step), else where it is fired.
        if (floored()) q.floor = hurtFloor_ >= 0 ? hurtFloor_ : floorAt(q.pos);
        // An enemy's shot (EnemyAttack: a shot), a boss's, a turret's (Hazard); else an enemy shot.
        HurtOrigin o = hurtOrigin_ == HurtOrigin::BossAttack || hurtOrigin_ == HurtOrigin::Hazard ? hurtOrigin_ : HurtOrigin::EnemyShot;
        q.origin = static_cast<uint8_t>(o);
        q.owner = hurtEnemy_ ? hurtEnemy_->uid() : 0;
        if (hurtEnemy_) q.attackName = hurtEnemy_->currentAttackName();
    }
}

Enemy* GameWorld::findEnemy(uint32_t uid) const {
    if (uid == 0) return nullptr;
    for (const auto& e : enemies_)
        if (e->uid() == uid) return e.get();
    for (const auto& e : pendingEnemies_)
        if (e->uid() == uid) return e.get();
    return nullptr;
}

int GameWorld::broodAlive(uint32_t summoner, float* hp) const {
    // 2.240: what each one's own division would still give (its children's health, theirs, four generations at most).
    auto line = [&](const EnemyDefinition& d) {
        float more = 0.0f, n = 1.0f;
        const EnemyDefinition* at = &d;
        for (int depth = 0; depth < 4 && at->deathSpawnCount > 0 && !at->deathSpawnId.empty() && at->deathSpawnId != at->id; ++depth) {
            const EnemyDefinition* next = enemyDefinition(at->deathSpawnId);
            if (!next) break;
            n *= static_cast<float>(at->deathSpawnCount);
            more += n * next->hp;
            at = next;
        }
        return more;
    };
    int alive = 0;
    float sum = 0.0f;
    auto count = [&](const std::unique_ptr<Enemy>& e) {
        if (summoner == 0 || e->summonedBy != summoner || !e->alive() || e->vanishing) return;
        ++alive;
        if (hp) sum += std::max(0.0f, e->hp()) + line(e->def());
    };
    for (const auto& e : enemies_) count(e);
    for (const auto& e : pendingEnemies_) count(e);
    if (hp) *hp = sum;
    return alive;
}

void GameWorld::spawnDrop(const std::string& type, Vec2 pos, Random& stream) {
    LevelObject o;
    o.id = "drop_" + std::to_string(++dropCounter_);
    o.type = type;
    o.layer = "gameplay";
    o.rect = Rect::fromCenter(pos, {12, 12});
    auto e = EntityFactory::create(o);
    if (!e) return;
    if (auto* c = dynamic_cast<CollectibleEntity*>(e.get())) c->makeDrop(stream.range(-60.0f, 60.0f), -160.0f);
    e->layerOrder = 20000;
    e->init(*this);
    entityById_[e->id()] = e.get();
    entities_.push_back(std::move(e));
    ++entityGen_;  // 2.77
}

// =================================================================== combat

int GameWorld::damageEnemies(const Rect& area, const DamageInfo& dmg, const void* /*source*/) {
    int hits = 0;
    for (auto& e : enemies_) {
        if (!e->alive() || e->dormant() || e->intangible()) continue;  // 2.109: a blow too
        float mult = 1.0f;  // 2.76.0: the part it touches (a boss that fights by parts), else its box as before
        if (!reaches(*e, *this, area, &mult)) continue;
        if (mult == 1.0f) {
            if (e->takeDamage(*this, dmg)) ++hits;
            continue;
        }
        DamageInfo d = dmg;
        d.amount *= mult;
        if (e->takeDamage(*this, d)) ++hits;
    }
    return hits;
}

bool GameWorld::powerHit(const std::string& power, const Rect& area, uint32_t tag) {
    if (powerHitObserver) powerHitObserver(power, area, tag != 0 ? tag : attackTag_);  // raid 2: never changes the game
    if (power == "melee" || power == "boomerang") EnemyShots::struck(*this, power, area);  // knocks, parries, pops
    bool any = false;
    for (size_t i = 0; i < entities_.size(); ++i)
        if (entities_[i]->active && entities_[i]->onPowerHit(*this, power, area)) any = true;
    return any;
}

bool GameWorld::damagePlayer(const DamageInfo& dmg) {
    // Raid « L'Horloger » (setFloors): what an enemy does on its floor (its blows, its shots, its hazards: FloorScope) never
    // reaches a player of another floor. Without floors, or a hurt of the level (-1): as before.
    if (hurtFloor_ >= 0 && floored() && floorAt(player().center()) != hurtFloor_) return false;
    ++inDamage_;
    const bool hurt = player().hurt(*this, dmg);
    --inDamage_;
    // 2.109, « Voleur de pouvoir »: a blow of a thief (its body, its strike, its shot) takes one of her powers.
    if (hurt && hurtEnemy_ && hurtEnemy_->def().stealPower) EnemyMechanics::stealFrom(*this, *hurtEnemy_, player());
    if (hurt && listener) listener->playerHurt(*this, dmg, hurtSource(&dmg));
    return hurt;
}

void GameWorld::afflictPlayer(Player& p, bool burn) {
    static const std::string kPoison = "Poison", kBurn = "Brûlure";
    HurtScope bite(*this, HurtOrigin::Affliction, nullptr, 0, burn ? &kBurn : &kPoison);
    DamageInfo d;
    d.amount = 1.0f;
    d.type = DamageType::Hazard;
    d.source = p.center();
    d.knockback = 0.0f;
    d.lasting = true;
    ++inDamage_;  // a death by it: counted here, once
    const int before = p.health;
    p.afflictionBite(*this, burn);
    --inDamage_;
    if (p.health < before && listener && &p == &player()) listener->playerHurt(*this, d, hurtSource(&d));
}

uint32_t GameWorld::hurtEnemyUid() const { return hurtEnemy_ ? hurtEnemy_->uid() : 0; }

// ------------------------------------------------------- 2.54: statistics

GameWorld::HurtScope::HurtScope(GameWorld& world, HurtOrigin o, const Enemy* e, uint32_t s, const std::string* a)
    : w(world), origin(world.hurtOrigin_), enemy(world.hurtEnemy_), shot(world.hurtShot_), attack(world.hurtAttack_) {
    w.hurtOrigin_ = o;
    w.hurtEnemy_ = e;
    w.hurtShot_ = s;
    w.hurtAttack_ = a;
}

GameWorld::HurtScope::~HurtScope() {
    w.hurtOrigin_ = origin;
    w.hurtEnemy_ = enemy;
    w.hurtShot_ = shot;
    w.hurtAttack_ = attack;
}

HurtSource GameWorld::hurtSource(const DamageInfo* dmg) const {
    HurtSource s;
    s.origin = hurtOrigin_;
    s.enemy = hurtEnemy_;
    s.shot = hurtShot_;
    // Touching an enemy (its body, not one of its attacks) is a contact, a boss's too.
    if (dmg && dmg->type == DamageType::Contact && hurtEnemy_ && hurtShot_ == 0 &&
        (s.origin == HurtOrigin::EnemyAttack || s.origin == HurtOrigin::BossAttack))
        s.origin = HurtOrigin::Contact;
    if (hurtAttack_) s.attack = *hurtAttack_;
    else if (hurtEnemy_) s.attack = hurtEnemy_->currentAttackName();
    return s;
}

uint32_t GameWorld::newAttackTag(const std::string& power) {
    ++attackSerial_;
    if (listener) listener->attackStarted(*this, attackSerial_, power);
    return attackSerial_;
}

void GameWorld::noteEnemyDamaged(const Enemy& e, const DamageInfo& dmg, float amount) {
    if (listener && dmg.fromPlayer && attackTag_ != 0) listener->enemyHit(*this, e, attackTag_);
    if (listener && dmg.fromPlayer) listener->enemyDamaged(*this, e, attackTag_, amount);
    if (outremonde && dmg.fromPlayer) outremonde->coupPorte(*this, e);
}

bool GameWorld::hurtPlayersByBoss(const Rect& area, const DamageInfo& d, const Enemy* boss, const std::string* attack) {
    HurtScope blow(*this, HurtOrigin::BossAttack, boss, 0, attack);
    return hurtPlayersIn(area, d);
}

void GameWorld::notePlayerKilled() {
    if (listener && inDamage_ == 0) listener->playerKilled(*this, hurtSource(nullptr));
}

/// An enemy placed by the level (one of its « enemy » objects), not born of another or of a spawner.
static bool isLevelEnemy(const Enemy& e) { return !e.objectId().empty() && e.objectId().rfind("mission:", 0) != 0; }

void GameWorld::onEnemyKilled(Enemy& e) {
    hazards_.removeOwner(*this, e.uid());  // its cage, frost, lava and pulls go with it
    if (outremonde) outremonde->victime(*this, e);  // before « bossDefeated », which writes the save in the middle of the step
    if (e.countsForStats && !e.vanishing) {
        // 2.180: only the level's own enemies (its « enemy » objects, RunStats::totalEnemies) count, each once: a slime's
        // halves, a summoner's creatures or a spawner's, or one back after a death, never push the counter past the total (52/45).
        if (isLevelEnemy(e) && stats_.enemyIds.insert(e.objectId()).second) {
            stats_.kills++;
            stats_.familyKills[familyId(e.def().family)]++;  // achievements only (2.24)
        }
        if (!e.noRewards) stats_.scoreBonus += e.def().scoreValue;  // 2.109: a fuse that blew itself up gives none
    }
    if (!e.vanishing && !e.noRewards) {
        Random& stream = e.rng(*this);  // 2.112: its own (the rules of 21: the level's shared stream, in that order)
        for (const auto& d : e.def().drops)
            if (stream.chance(d.chance)) spawnDrop(d.type, e.center(), stream);
    }
    // Minions vanish with their summoner (2.17: those just summoned too, and without
    // leaving rewards or split children behind: a beaten boss takes all its creatures).
    auto vanish = [&](Enemy& o) {
        if (o.summonedBy != e.uid() || !o.alive()) return;
        o.vanishing = true;
        o.countsForStats = false;
        o.kill(*this);
    };
    for (size_t i = 0; i < enemies_.size(); ++i) vanish(*enemies_[i]);
    for (size_t i = 0; i < pendingEnemies_.size(); ++i) vanish(*pendingEnemies_[i]);
    // Splitting enemies (slimes) leave smaller ones behind (a minion's belong to its summoner).
    if (!e.vanishing && !e.mech().divided && e.def().deathSpawnCount > 0 && !e.def().deathSpawnId.empty() && e.def().deathSpawnId != e.def().id) {
        if (e.def().family == EnemyFamily::Heavy) {  // an urn that breaks, not a slime (its death sound is enough)
            particles_.emit("rock_shatter", e.center(), 1.0f);
            particles_.emit("burrow_dirt", e.box.bottomCenter(), 1.0f);
        } else {
            particles_.emit("split_splash", e.center(), 1.0f);
            particles_.emit("slime_splat", e.center(), 1.0f);
            playSound("sounds/slime_split.wav", e.center(), 0.9f);
        }
        SpawnerScope spawning(*this, &e);  // 2.112: its children's streams come from its own
        for (int i = 0; i < e.def().deathSpawnCount; ++i) {
            float side = (i % 2 == 0) ? -1.0f : 1.0f;
            Vec2 feet = e.box.bottomCenter() + Vec2{side * (6.0f + 6.0f * static_cast<float>(i / 2)), 0.0f};
            if (Enemy* child = spawnEnemy(e.def().deathSpawnId, feet, side < 0)) {
                child->vel = {side * (70.0f + 25.0f * static_cast<float>(i / 2)), -170.0f};
                child->countsForStats = e.countsForStats;
                child->summonedBy = e.summonedBy;
                child->alert(*this);
            }
        }
    }
    if (!e.objectId().empty()) emit(e.objectId(), "killed");
    if (boss_ == &e) {
        boss_ = nullptr;
        stats_.bossKills++;                               // 2.167: achievements only
        if (player().mounted()) stats_.mountedBossKills++;
        WorldMessage m;
        m.style = WorldMessage::Style::Boss;
        m.text = e.def().bossTitle.empty() ? e.def().name : e.def().bossTitle;
        m.subtitle = "VAINCU";
        m.duration = 3.0f;
        messageAt(m, e.box, &e);  // 2.142.2: on the screens that see it, or whose player is in its arena (a team)
        if (concernsHere(e.box, &e)) flash({255, 255, 255, 255}, 0.4f);
        restoreLevelMusic();
        lockedZone_.reset();
        bossZone_.reset();
        if (!e.objectId().empty()) emit(e.objectId(), "bossDefeated");
    }
}

// ================================================================ feedback

void GameWorld::playSound(const std::string& rel, Vec2 worldPos, float volume, float pitch) {
    if (mode_ == WorldMode::Editor || silent) return;
    Vec2 c = camera_.center();
    float dx = worldPos.x - c.x;
    float dist = distance(worldPos, c);
    float att = std::clamp(1.0f - (dist - 260.0f) / 500.0f, 0.15f, 1.0f);
    float pan = std::clamp(dx / 260.0f, -1.0f, 1.0f) * 0.55f;
    services_.res.playSound(rel, volume * att, pitch, pan);
}

void GameWorld::playSound(const std::string& rel, float volume, float pitch) {
    if (mode_ == WorldMode::Editor || silent) return;
    services_.res.playSound(rel, volume, pitch, 0.0f);
}

void GameWorld::sustainSound(const std::string& key, const std::string& rel, float volume) {
    if (mode_ == WorldMode::Editor || silent) return;
    services_.res.sustainLoop(key, rel, volume);
}

// ------------------------------------------ 2.129: who the screen shakes for (display only, docs/COOP.md « Secousses »)

namespace {
constexpr float kShakeViewMargin = 24.0f;  // world pixels around the last view drawn: « in view »
}  // namespace

bool GameWorld::shakesFor(int member) const {
    if (team_.empty() || member < 0) return true;
    // A raid's spectator (every bit set: no seat of its own here): the player its camera follows.
    if (viewers == ~0ull && raidMode_ && cameraFollow_ >= 0) return member == cameraFollow_;
    return viewing(member);
}

void GameWorld::shake(float trauma) {
    if (team_.empty()) {
        camera_.addTrauma(trauma);  // alone: as always
        return;
    }
    const ShakeScope::Source& s = shakeSource_;
    if (s.actor >= 0) shakeMember(s.actor, trauma);
    else worldShake(s.placed ? &s.area : nullptr, s.from, trauma);
}

void GameWorld::shakeBy(const Player& p, float trauma) {
    if (team_.empty()) {
        camera_.addTrauma(trauma);
        return;
    }
    for (size_t i = 0; i < team_.size(); ++i)
        if (team_[i].player == &p) {
            shakeMember(static_cast<int>(i), trauma);
            return;
        }
    worldShake(&p.box, nullptr, trauma);  // no player of the team (never seen): the world's, there
}

void GameWorld::shakeMember(int member, float trauma) {
    if (team_.empty()) {
        camera_.addTrauma(trauma);
        return;
    }
    if (member < 0) {
        worldShake(nullptr, nullptr, trauma);
        return;
    }
    if (shakesFor(member)) camera_.addTrauma(trauma);  // this computer's player: all of it; another's: nothing
}

void GameWorld::shakeAt(const Rect& area, float trauma, const Enemy* from) {
    if (team_.empty()) {
        camera_.addTrauma(trauma);
        return;
    }
    worldShake(&area, from, trauma);
}

void GameWorld::shakeLevel(float trauma) {
    if (team_.empty()) {
        camera_.addTrauma(trauma);
        return;
    }
    worldShake(nullptr, nullptr, trauma);
}

void GameWorld::shakeWitnesses(const Rect& area, float trauma, const Enemy* from) {
    const int actor = shakeSource_.actor;
    if (team_.empty() || actor < 0 || shakesFor(actor)) return;  // the blow's own view shook with it (shake())
    worldShake(&area, from, trauma);
}

void GameWorld::worldShake(const Rect* area, const Enemy* from, float trauma) {
    if (trauma <= 0.0f || !shakeConcerns(area, from)) return;
    // Weak: a share of its strength, and never past kWorldShakeMax however many come at once (a boss's quakes, a rain
    // of rocks): only a player's own shakes go beyond.
    const float room = kWorldShakeMax - camera_.trauma();
    if (room > 0.0f) camera_.addTrauma(std::min(trauma * kWorldShakeShare, room));
}

bool GameWorld::shakeConcerns(const Rect* area, const Enemy* from) const {
    if (area) {
        // Its place in this computer's view (as last drawn).
        const Rect a = area->w > 0.0f || area->h > 0.0f ? *area : Rect{area->x - 1.0f, area->y - 1.0f, 2.0f, 2.0f};
        if (camera_.lastVisibleArea().expanded(kShakeViewMargin).intersects(a)) return true;
    }
    // Else a player of this computer in the fight there (the arena of the enemy it comes from) or, for the level's own
    // shakes, still in this world (in play, set aside or down).
    std::optional<Rect> arena;
    if (area && from) arena = from == boss_ && bossZone_ ? std::optional<Rect>(bossZone_->area) : arenaOf(*from);
    if (area && !arena) return false;
    for (size_t i = 0; i < team_.size(); ++i) {
        const TeamMember& m = team_[i];
        if (!shakesFor(static_cast<int>(i))) continue;
        if (m.presence != Presence::Playing && m.presence != Presence::Aside && m.presence != Presence::Down) continue;
        if (!area) return true;
        if (arena->contains(m.presence == Presence::Down ? m.soul : m.player->center())) return true;
    }
    return false;
}

bool GameWorld::seenHere(const Rect& area) const {
    if (team_.empty()) return true;  // alone: as before
    const Rect a = area.w > 0.0f || area.h > 0.0f ? area : Rect{area.x - 1.0f, area.y - 1.0f, 2.0f, 2.0f};
    return camera_.lastVisibleArea().expanded(kSeenMargin).intersects(a);
}

bool GameWorld::seenBy(const Player& p) const {
    if (team_.empty()) return true;
    for (size_t i = 0; i < team_.size(); ++i)
        if (team_[i].player == &p) return shakesFor(static_cast<int>(i));
    return false;
}

void GameWorld::flash(Color c, float duration) {
    flash_ = c;
    flashTimer_ = flashDuration_ = duration;
}

Color GameWorld::flashColor() const {
    if (flashTimer_ <= 0.0f || flashDuration_ <= 0.0f) return Color::transparent();
    float k = flashTimer_ / flashDuration_;
    return flash_.withAlphaF(k * 0.55f);
}

void GameWorld::rumble(float low, float high, int ms) {
    if (services_.input && mode_ != WorldMode::Editor && !quiet_) services_.input->rumble(low, high, ms);
}

void GameWorld::message(WorldMessage msg) {
    // Replace a message of the same style (keeps the screen readable).
    for (auto& m : messages_)
        // 2.84: not another player's; 2.142.2: one out of view never replaces one shown here.
        if (m.style == msg.style && m.player == msg.player && m.offView == msg.offView && msg.style != WorldMessage::Style::Hint) {
            m = msg;
            return;
        }
    messages_.push_back(std::move(msg));
}

void GameWorld::hint(const std::string& text, float duration, int player) {
    for (auto& m : messages_)
        if (m.style == WorldMessage::Style::Hint && m.text == text && m.player == player) {
            m.age = std::min(m.age, 0.3f);
            return;
        }
    WorldMessage m;
    m.style = WorldMessage::Style::Hint;
    m.text = text;
    m.duration = duration;
    m.player = player;
    messages_.push_back(m);
}

bool GameWorld::teamNotice(const std::string& key) {
    if (team_.empty()) return true;  // alone: as before
    return teamNotices_.insert(key).second;
}

// ================================================================== logic

void GameWorld::emit(const std::string& source, const std::string& trigger, const Json& params) {
    if (mode_ == WorldMode::Editor) return;
    if (eventObserver) eventObserver(source, trigger);
    events_.signal(*this, source, trigger, params);
}

void GameWorld::setCheckpoint(const std::string& id, Vec2 feet) {
    if (checkpointId_ == id) return;
    checkpointId_ = id;
    respawn_ = feet;
    respawnFaceLeft_ = false;
    int idx = timer_.split();
    if (idx >= 0 && idx < static_cast<int>(referenceSplits_.size()) && level_.timerMode != TimerMode::Unlimited) {
        lastSplitDelta_ = timer_.elapsed() - referenceSplits_[idx];
        splitFlash_ = 3.0f;
    }
    emit(id, "checkpoint");
}

void GameWorld::onPlayerDeathAnimationDone() {
    if (!team_.empty()) {
        memberDown(curIndex_);  // 2.62: down, its soul waits for an ally (docs/COOP.md)
        return;
    }
    if (mode_ == WorldMode::Arena) {
        hazards_.clear(*this);
        if (onPlayerDied) onPlayerDied();
        player_.spawn(*this, respawn_, respawnFaceLeft_, true);
        return;
    }
    if (level_.tutorial) {  // 2.64: back at the last lantern at once, nothing lost
        respawnPlayer();
        return;
    }
    if (practiceRespawn_) {  // 2.48: a practice run of a hardcore level goes on where Nova fell
        practiceRespawnNow();
        return;
    }
    if (training_) {
        // A boss training ends at the first fall (its end screen comes): the player does not
        // come back, never into an arena that would wake its boss again behind that screen.
        player_.setHidden(true);
        return;
    }
    if (level_.timerMode == TimerMode::Challenge && stats_.deaths > level_.challengeMaxDeaths) {
        failLevel("Défi échoué : trop de chutes");
        player_.setHidden(true);
        return;
    }
    if (level_.lives > 0 && stats_.deaths >= level_.lives) {
        failLevel(level_.lives == 1 ? "Plus de vie" : "Plus de vies");
        player_.setHidden(true);
        return;
    }
    respawnPlayer();
}

void GameWorld::offerPower(const std::string& tabletId, const std::string& powerId, int conflictSlot) {
    if (mode_ == WorldMode::Editor) return;
    if (offersSetAside()) {
        // Rules of cooperation 5 (raids included): this player alone waits for their choice, set aside where they
        // stand (frozen, visible, intangible, invulnerable, ignored by the enemies); the world goes on for the
        // others. Their own frame brings the choice (stepTeam: InputFrame::choice), so replays stay exact.
        TeamMember& m = team_[static_cast<size_t>(curIndex_)];
        if (m.offer || m.presence != Presence::Playing) return;
        const PowerOffer offer{tabletId, powerId, conflictSlot, curIndex_};
        if (autoPowerChoice) {
            applyPowerChoice(offer, autoPowerChoice);
            return;
        }
        m.offer = offer;
        m.presence = Presence::Aside;
        m.interactable = nullptr;
        m.offFrame = 0.0f;
        player().vel = {0.0f, std::min(player().vel.y, 0.0f)};
        if (viewing(curIndex_)) playSound("sounds/power_unlock.wav", 0.6f, 0.8f);
        return;
    }
    if (powerOffer_) return;
    powerOffer_ = PowerOffer{tabletId, powerId, conflictSlot, curIndex_};
    if (autoPowerChoice) {
        resolvePowerOffer(autoPowerChoice);
        return;
    }
    player().vel = {0.0f, std::min(player().vel.y, 0.0f)};
    if (viewing(team_.empty() ? -1 : curIndex_)) playSound("sounds/power_unlock.wav", 0.6f, 0.8f);  // 2.84: its player's sound
}

const GameWorld::PowerOffer* GameWorld::powerOfferFor(int i) const {
    if (powerOffer_ && (team_.empty() ? i == 0 : powerOffer_->player == i)) return &*powerOffer_;
    if (i >= 0 && i < static_cast<int>(team_.size()) && team_[static_cast<size_t>(i)].offer) return &*team_[static_cast<size_t>(i)].offer;
    return nullptr;
}

bool GameWorld::anyPowerOffer() const {
    if (powerOffer_) return true;
    return std::any_of(team_.begin(), team_.end(), [](const TeamMember& m) { return m.offer.has_value(); });
}

bool GameWorld::resolvePowerOffer(int i, uint8_t choice) {
    if (!offersSetAside()) return powerOffer_ && powerOffer_->player == i && resolvePowerOffer(choice);
    if (i < 0 || i >= static_cast<int>(team_.size())) return false;
    TeamMember& m = team_[static_cast<size_t>(i)];
    if (!m.offer) return false;
    const PowerOffer offer = *m.offer;
    m.offer.reset();
    if (m.presence == Presence::Aside) m.presence = Presence::Playing;  // back in play where it stood
    applyPowerChoice(offer, choice);
    return true;
}

bool GameWorld::resolvePowerOffer(uint8_t choice) {
    if (!powerOffer_) return false;
    PowerOffer offer = *powerOffer_;
    powerOffer_.reset();
    applyPowerChoice(offer, choice);
    return true;
}

void GameWorld::applyPowerChoice(const PowerOffer& offer, uint8_t choice) {
    PlayerScope who(*this, team_.empty() ? 0 : offer.player);  // 2.62: the player it was offered to
    Player& pl = player();
    const PowerDefinition* def = services_.content.power(offer.powerId);
    auto* tablet = dynamic_cast<PowerUnlockEntity*>(entity(offer.tabletId));
    int slot = static_cast<int>(choice) - 1;
    if (offer.conflictSlot >= 0) slot = offer.conflictSlot;  // a power on the same button must go
    bool leave = choice == 0 || choice == InputFrame::kChoiceLeave || !def || !tablet ||
                 slot < 0 || slot >= static_cast<int>(pl.powers().size());
    if (leave) {
        hint("Pouvoir laissé ici : vous pourrez revenir le prendre.", 2.5f, team_.empty() ? -1 : offer.player);  // 2.84: for that player
        return;
    }
    std::string dropped = pl.replacePower(slot, *def);
    pl.addEnergy(100.0f);
    // 2.75: an armory's tablet (a raid's « vestiaire ») keeps its own power for every player: the power
    // left is simply put back on the rack (the armory holds a tablet of each).
    if (!tablet->object().prop<bool>("armory", false)) tablet->exchange(*this, dropped);
    PowerUnlockEntity::celebrate(*this, *def, tablet->box.center(), {}, dropped);
    emit(offer.tabletId, "collected");
    emit(offer.powerId, "unlocked");
}

bool GameWorld::setAside(const Player& p) const {
    for (const TeamMember& m : team_)
        if (m.player == &p) return m.presence == Presence::Aside;
    return false;
}

void GameWorld::practiceRespawnNow() {
    // The level stays as it is (enemies, bosses and their wounds, doors): only the shots in the
    // air and the hazards about to hit go, so that Nova does not fall again at once.
    hazards_.clear(*this);
    projectiles_.clear();
    pendingProjectiles_.clear();
    // 2.62.2: an ambush she fell in waits for her as it is, its doors open to let her back in.
    for (CombatZoneEntity* z : ambushes_) z->suspend(*this);
    const Vec2 at = hasSafeFeet_ ? safeFeet_ : respawn_;
    player_.spawn(*this, at, player_.facing < 0.0f, true);
    player_.setInvulnerable(2.5f);  // after the materialisation (0.75 s): blinking, no damage
    camera_.reset(at - Vec2{0, 20});
    playSound("sounds/respawn.wav", 0.8f);
    hint("Entraînement : réapparition sur place (hors classements)", 2.5f);
}

bool GameWorld::rescueInvincible() {
    if (!invinciblePlayer()) return false;
    if (!team_.empty()) {
        // 2.75: the player that fell, never another one (before, player 1 was moved back to the start
        // each time a simulated player of a raid test fell into the void): back on its own solid ground.
        TeamMember& m = team_[static_cast<size_t>(curIndex_)];
        Player& p = *m.player;
        p.teleportTo(m.hasSafeFeet ? m.safeFeet : respawn_);
        p.vel = {0.0f, 0.0f};
        p.setInvulnerable(1.0f);
        particles_.emit("shield_up", p.center(), 0.8f);
        return true;
    }
    const Vec2 at = hasSafeFeet_ ? safeFeet_ : respawn_;
    player_.box.x = at.x - player_.box.w * 0.5f;
    player_.box.y = at.y - player_.box.h;
    player_.prevBox = player_.box;
    player_.vel = {0.0f, 0.0f};
    player_.setInvulnerable(1.0f);
    particles_.emit("shield_up", player_.center(), 0.8f);
    return true;
}

void GameWorld::rescueGently() {
    const Vec2 at = hasSafeFeet_ ? safeFeet_ : respawn_;
    player_.box.x = at.x - player_.box.w * 0.5f;
    player_.box.y = at.y - player_.box.h;
    player_.prevBox = player_.box;
    player_.vel = {0.0f, 0.0f};
    player_.setInvulnerable(1.0f);
    particles_.emit("shield_up", player_.center(), 0.8f);
    playSound("sounds/respawn.wav", 0.6f, 1.2f);
    hint("Hop ! Bip te ramène sur la terre ferme.", 2.0f);
}

void GameWorld::requestTutorialCard(const std::string& card) {
    if (card.empty() || mode_ == WorldMode::Editor) return;
    if (std::find(tutorialAsked_.begin(), tutorialAsked_.end(), card) != tutorialAsked_.end()) return;
    tutorialAsked_.push_back(card);
    tutorialCards_.push_back(card);
}

std::optional<std::string> GameWorld::takeTutorialCard() {
    if (tutorialCards_.empty()) return std::nullopt;
    std::string card = std::move(tutorialCards_.front());
    tutorialCards_.erase(tutorialCards_.begin());
    return card;
}

void GameWorld::respawnPlayer() {
    hazards_.clear(*this);
    projectiles_.clear();
    pendingProjectiles_.clear();
    decoyTimer_ = 0.0f;
    player_.spawn(*this, respawn_, respawnFaceLeft_, true);
    // Keep unlocked powers; refill as a fresh start.
    camera_.reset(respawn_ - Vec2{0, 20});
    lockedZone_.reset();
    bossZone_.reset();
    for (size_t i = 0; i < entities_.size(); ++i) entities_[i]->onPlayerRespawn(*this);
    // A challenge without checkpoints: back to its start state (2.32, simulation 11).
    if (challenge_ && !challenge_->checkpoints) restartChallenge();
    playSound("sounds/respawn.wav", 0.8f);
    if (boss_ && boss_->alive()) {
        // The boss fight restarts from the checkpoint before the arena.
        restoreLevelMusic();
    }
}

void GameWorld::setChallenge(const ChallengeRules& rules) {
    challenge_ = rules;
    challenge_->powers = rules.sortedPowers();  // as in the canonical form
    applyChallengeStart(*this, *challenge_);
}

void GameWorld::restartChallenge() {
    applyChallengeStart(*this, *challenge_);
    // The power tablets as the level placed them: a tablet taken comes back, a tablet holding
    // a power left in exchange offers its own again (the powers carried were reset above).
    for (const LevelObject& o : level_.objects) {
        if (o.type != "power_unlock") continue;
        if (auto* t = dynamic_cast<PowerUnlockEntity*>(entity(o.id))) {
            t->restore(*this);
            continue;
        }
        auto e = EntityFactory::create(o);
        if (!e) continue;
        if (const LevelLayer* l = level_.findLayer(o.layer)) {
            e->layerOrder = l->order * 1000 + o.z;
            e->foreground = l->foreground;
        }
        e->init(*this);
        LevelEntity* raw = e.get();
        auto at = std::upper_bound(entities_.begin(), entities_.end(), raw->layerOrder,
                                   [](int order, const auto& x) { return order < x->layerOrder; });
        entities_.insert(at, std::move(e));
        ++entityGen_;
        entityById_[raw->id()] = raw;
    }
}

void GameWorld::reachExit(const LevelEntity& exitEntity) {
    if (state_ != WorldState::Playing || mode_ != WorldMode::Play) return;
    state_ = WorldState::Outro;
    timer_.stop();
    // 2.62: in a team, the player who reached it celebrates, the others stop.
    forEachTeammate([](Player& p) {
        p.controlEnabled = false;
        p.vel.x = 0.0f;
    });
    player().startVictory();
    emit(exitEntity.id(), "exit");
    if (!offstage_) services_.audio.stopMusic(600);
    playSound("sounds/portal.wav", 1.0f);
    CinematicDef outro = level_.outro;
    if (outro.empty()) {
        outro.letterbox = true;
        CinematicStep z;
        z.type = "zoom";
        z.duration = 1.2f;
        z.wait = false;
        z.params = {{"zoom", 1.35}};
        CinematicStep c;
        c.type = "camera";
        c.duration = 1.2f;
        c.params = {{"player", true}};
        CinematicStep fl;
        fl.type = "flash";
        fl.duration = 0.5f;
        fl.params = {{"color", "#e6fffb"}};
        CinematicStep f;
        f.type = "fade";
        f.duration = 0.8f;
        f.params = {{"to", 1.0}};
        outro.steps = {z, c, fl, f};
    }
    cinematic_.start(outro, *this);
}

void GameWorld::failLevel(const std::string& reason) {
    if (state_ == WorldState::Failed || state_ == WorldState::Completed) return;
    state_ = WorldState::Failed;
    failReason_ = reason;
    timer_.stop();
    forEachTeammate([](Player& p) { p.controlEnabled = false; });
}

void GameWorld::resumeAfterWipe() {
    if (state_ != WorldState::Failed || !raidMode_) return;
    state_ = WorldState::Playing;
    failReason_.clear();
    timer_.start();
    forEachTeammate([](Player& p) { p.controlEnabled = true; });
}

CombatZoneEntity* GameWorld::activeAmbush() const {
    CombatZoneEntity* first = nullptr;
    for (CombatZoneEntity* z : ambushes_)
        if (z->fighting()) {
            if (z->playerInside) return z;
            if (!first) first = z;
        }
    return first;
}

std::optional<Rect> GameWorld::arenaOf(const Enemy& e) const {
    const CombatZoneEntity* inside = nullptr;
    for (const auto& ent : entities_)
        if (const auto* cz = dynamic_cast<const CombatZoneEntity*>(ent.get())) {
            if (cz->lists(e.objectId())) return cz->box;
            if (!inside && cz->box.contains(e.box.center())) inside = cz;
        }
    if (inside) return inside->box;
    return std::nullopt;
}

void GameWorld::startBoss(Enemy& boss) {
    boss_ = &boss;
    wakeZone(boss.zone);  // 2.112 (simulation 22): its fight starts now, wherever the players are
    // The camera shows the whole arena (walls and floor included) during the fight.
    bossZone_.reset();
    if (auto arena = arenaOf(boss)) {
        CameraZone z;
        z.area = {arena->x - 24.0f, arena->y - 24.0f, arena->w + 48.0f, arena->h + 64.0f};
        z.clampToArea = true;
        z.fitArea = true;
        bossZone_ = z;
        // 2.112 (simulation 22): the camera shows the whole arena (up to its widest view): whatever of the level is
        // in it runs from now on, never seen frozen.
        if (ownStreams())
            for (size_t k = 0; k < zones_.zones.size(); ++k)
                for (const Rect& a : zones_.zones[k].anchors)
                    if (a.intersects(z.area)) {
                        zones_.wake(static_cast<int>(k), time_);
                        break;
                    }
        // 2.135: an arena whose vault rises above its fight (the giga bosses' arenas of the campaign, combat_zone
        // « viewAbove ») lets the camera show it: display only (the zones woken above and the boss's arena keep the
        // arena itself).
        for (const auto& ent : entities_)
            if (const auto* cz = dynamic_cast<const CombatZoneEntity*>(ent.get()); cz && cz->box == *arena) {
                const float above = std::max(0.0f, cz->object().prop<float>("viewAbove", 0.0f));
                bossZone_->area.y -= above;
                bossZone_->area.h += above;
                break;
            }
    }
    if (boss.dormant()) boss.wake(*this);
    boss.alert(*this);
    if (!level_.bossMusic.empty()) setMusic(level_.bossMusic);
    WorldMessage m;
    m.style = WorldMessage::Style::Boss;
    m.text = boss.def().bossTitle.empty() ? boss.def().name : boss.def().bossTitle;
    m.subtitle = boss.def().description;
    m.duration = 3.2f;
    messageAt(m, boss.box, &boss);  // 2.142.2: on the screens that see it, or whose player is in its arena (a team)
    shakeAt(boss.box, 0.5f, &boss);  // 2.129: the fight starts for everyone (the world's, weak in a team)
    if (!boss.objectId().empty()) emit(boss.objectId(), "bossStart");
}

void GameWorld::setMusic(const std::string& rel) {
    if (rel.empty() || mode_ == WorldMode::Editor) return;
    currentMusic_ = rel;
    if (offstage_) return;  // 2.118: noted, heard once shown (setOffstage)
    std::string p = services_.res.soundPath(rel);
    if (!p.empty()) services_.audio.playMusic(p, 1500);
}

void GameWorld::restoreLevelMusic() { setMusic(level_.music); }

void GameWorld::setOffstage(bool on) {
    if (offstage_ == on) return;
    offstage_ = on;
    setQuiet(on);
    if (on || mode_ == WorldMode::Editor) return;
    // Shown: what it plays now is heard (its music, the level's ambience), as a world loaded here would.
    if (!currentMusic_.empty()) setMusic(currentMusic_);
    if (!level_.ambience.empty()) {
        std::string amb = services_.res.soundPath(level_.ambience);
        if (!amb.empty()) services_.audio.playAmbience(amb);
    }
}

void GameWorld::lockCameraZone(const CameraZone* zone) {
    if (zone)
        lockedZone_ = *zone;
    else
        lockedZone_.reset();
}

void GameWorld::addSecretFound(const std::string& id, const std::string& text) {
    if (!stats_.secretIds.insert(id).second) return;
    stats_.secrets++;
    WorldMessage m;
    m.style = WorldMessage::Style::Secret;
    m.text = text.empty() ? "Secret découvert !" : text;
    m.duration = 2.5f;
    message(m);
    playSound("sounds/collect_relic.wav", 0.8f);
}

// ============================================================= 2.19 powers

Rect GameWorld::decoyBox() const { return Rect::fromCenter(decoyPos_, player_.config().size); }

void GameWorld::updateDecoy() {
    // The hologram absorbs one attack: the first enemy shot or blow that reaches it.
    Rect box = decoyBox();
    bool broken = false;
    for (auto& p : projectiles_) {
        if (!p.alive || p.fromPlayer || !Collision::circleIntersectsRect(p.pos, p.radius, box)) continue;
        p.alive = false;
        particles_.emit(p.hitEffect, p.pos, 0.8f);
        broken = true;
        break;
    }
    for (size_t i = 0; i < enemies_.size() && !broken; ++i) {
        const Enemy& e = *enemies_[i];
        if (!e.alive() || e.dormant() || e.frozen()) continue;
        bool attacking = e.state() == EnemyState::Attack;
        if (!attacking && e.def().contactDamage <= 0.0f) continue;
        if (e.state() == EnemyState::TeleportOut || e.state() == EnemyState::TeleportIn) continue;
        if (e.box.expanded(attacking ? 10.0f : 0.0f).intersects(box)) broken = true;
    }
    if (!broken) return;
    decoyTimer_ = 0.0f;
    ++decoysBroken_;
    particles_.emit("hologram_break", decoyPos_, 1.0f);
    playSound("sounds/shield_down.wav", decoyPos_, 0.7f, 1.3f);
}

void GameWorld::syncFrozenPlatforms() {
    // Platforms of the enemies no longer frozen (thawed, dead, gone) are removed...
    frozenPlatforms_.erase(std::remove_if(frozenPlatforms_.begin(), frozenPlatforms_.end(),
                                          [&](const FrozenPlatform& f) {
                                              Enemy* e = findEnemy(f.enemy);
                                              if (e && e->alive() && e->frozen()) return false;
                                              physics_.remove(f.collider);
                                              if (e) particles_.emit("frost_burst", e->center(), 0.7f);
                                              return true;
                                          }),
                           frozenPlatforms_.end());
    // ...and every frozen enemy carries one on the top of its box (it may fall or be pushed).
    for (const auto& e : enemies_) {
        if (!e->alive() || !e->frozen()) continue;
        Rect top{e->box.x, e->box.y, e->box.w, 4.0f};
        auto it = std::find_if(frozenPlatforms_.begin(), frozenPlatforms_.end(),
                               [&](const FrozenPlatform& f) { return f.enemy == e->uid(); });
        if (it == frozenPlatforms_.end())
            frozenPlatforms_.push_back({e->uid(), physics_.add(top, ColliderKind::OneWay, 0, e.get(), true)});
        else
            physics_.setDynamicBox(it->collider, top, e->vel);
    }
}

void GameWorld::setKnownRelics(const std::vector<std::string>& ids) { knownRelics_ = {ids.begin(), ids.end()}; }

std::vector<std::string> GameWorld::relicOrder() const {
    std::vector<const LevelObject*> relics;
    for (const auto& o : level_.objects)
        if (o.type == "relic") relics.push_back(&o);
    std::sort(relics.begin(), relics.end(), [](const LevelObject* a, const LevelObject* b) {
        return a->rect.x != b->rect.x ? a->rect.x < b->rect.x : a->rect.y < b->rect.y;
    });
    std::vector<std::string> out;
    for (const auto* o : relics) out.push_back(o->id);
    return out;
}

}  // namespace cosmic
