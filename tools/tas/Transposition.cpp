#include "tools/tas/Transposition.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyMechanics.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"
#include "game/player/Player.h"
#include "game/powers/Power.h"

namespace cosmic::tas {

namespace {

/// A word-at-a-time digest (the search's own: never compared with a replay's).
struct Mix {
    uint64_t h = 0x9E3779B97F4A7C15ull;
    void u64(uint64_t v) {
        h ^= v + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2);
        h *= 0xFF51AFD7ED558CCDull;
    }
    void i32(int32_t v) { u64(static_cast<uint32_t>(v)); }
    void f32(float f) {
        uint32_t v;
        std::memcpy(&v, &f, sizeof v);
        u64(v);
    }
    void str(const std::string& s) {
        uint64_t x = 1469598103934665603ull;
        for (unsigned char c : s) x = (x ^ c) * 1099511628211ull;
        u64(x);
    }
    void rect(const Rect& r) {
        f32(r.x);
        f32(r.y);
        f32(r.w);
        f32(r.h);
    }
    uint64_t done() const {
        uint64_t z = h;
        z = (z ^ (z >> 33)) * 0xC4CEB9FE1A85EC53ull;
        return z ^ (z >> 33);
    }
};

/// Nova and what goes with her: searchStateDigest's first fields, in its order (also the assembly's frontier digest).
void mixPlayer(Mix& m, const GameWorld& w, uint32_t held) {
    // simulationStateHash's fields, the clock left out.
    m.i32(static_cast<int32_t>(w.state()));
    m.u64(w.gameplayRngState());
    const Player& p = w.player();
    m.rect(p.box);
    m.f32(p.vel.x);
    m.f32(p.vel.y);
    m.i32(p.health);
    m.i32(static_cast<int32_t>(p.state()));
    m.i32(w.stats().deaths);
    m.i32(static_cast<int32_t>(p.powers().size()));
    for (const auto& pw : p.powers()) {
        m.str(pw->id());
        m.f32(pw->cooldownRemaining());  // (not in the replays' digest)
        m.i32(pw->active() ? 1 : 0);
    }
    m.i32(w.powerOffer() ? 1 : 0);
    m.f32(w.timeSlowRemaining());
    if (w.decoyActive()) {
        m.f32(w.decoyRemaining());
        m.f32(w.decoyPos().x);
        m.f32(w.decoyPos().y);
    }
    if (p.stolenLeft() > 0.0f) {
        m.f32(p.stolenLeft());
        m.str(p.stolenPower());
    }
    // What the replays' digest leaves out of Nova: her movement's private state, her energy, the keys held.
    const Player::Motion mo = p.motion();
    m.i32((mo.grounded ? 1 : 0) | (mo.jumpCut ? 2 : 0) | (mo.crouchBox ? 4 : 0));
    m.u64(mo.groundId);
    m.i32(mo.airJumpsLeft);
    m.i32(mo.extraAirJumps);
    m.i32(mo.wallDir);
    for (float f : {mo.coyote, mo.jumpBuffer, mo.wallJumpLock, mo.slideTimer, mo.dropThrough, mo.attackTimer, mo.attackCooldown, mo.invuln, mo.hurtTimer, mo.phased,
                    mo.slowTimer, mo.curseTimer, mo.energyRegenTimer, mo.dashTimer, mo.dashSpeed, mo.dashDir.x, mo.dashDir.y, mo.stunTimer})
        m.f32(f);
    if (mo.poisonTimer > 0.0f || mo.burnTimer > 0.0f) {  // simulation 56, while it lasts
        m.f32(mo.poisonTimer);
        m.f32(mo.burnTimer);
        m.f32(p.poisonClock());
        m.f32(p.burnClock());
    }
    m.f32(p.energy);
    m.f32(p.facing);
    m.u64(held);
}

/// An enemy, as searchStateDigest sees it.
void mixEnemy(Mix& m, const Enemy& e, std::vector<float>& mech) {
    m.rect(e.box);
    m.f32(e.vel.x);
    m.f32(e.vel.y);
    m.f32(e.hp());
    m.i32(static_cast<int32_t>(e.state()));
    m.i32((e.frozen() ? 1 : 0) | (e.slowed() ? 2 : 0));
    if (e.eggStage() != 0) {
        m.i32(e.eggStage());
        m.f32(e.eggLeft());
    }
    mech.clear();
    EnemyMechanics::digest(e, mech);
    for (float x : mech) m.f32(x);
}

/// Horlogerie (simulation 23): what the clockwork objects hold beyond their box (clocks, springs, phases), the echoes
/// of Nova and the frozen shots, as simulationStateHash folds them; nothing in a level without any (its keys unchanged).
void mixClockwork(Mix& m, const GameWorld& w, std::vector<float>& mech) {
    if (!w.clockwork().active()) return;
    for (size_t k = 0; k < w.entities().size(); ++k) {
        mech.clear();
        w.entities()[k]->digest(mech);
        if (mech.empty()) continue;
        m.i32(static_cast<int32_t>(k));
        for (float x : mech) m.f32(x);
    }
    mech.clear();
    w.clockwork().digest(mech);
    for (float x : mech) m.f32(x);
}

}  // namespace

bool transposable(const GameWorld& w) {
    // (startHeld: after the intro, Nova still appears before the clock starts — her materialisation's timer is not in the
    // digest either)
    return w.state() == WorldState::Playing && !w.cinematic().active() && !w.startHeld();
}

uint64_t searchStateDigest(const GameWorld& w, uint32_t held) {
    Mix m;
    mixPlayer(m, w, held);
    std::vector<float> mech;
    m.i32(static_cast<int32_t>(w.enemies().size()));
    for (const auto& e : w.enemies()) mixEnemy(m, *e, mech);
    m.i32(static_cast<int32_t>(w.projectiles().size()));
    for (const auto& pr : w.projectiles()) {
        m.f32(pr.pos.x);
        m.f32(pr.pos.y);
        m.f32(pr.vel.x);
        m.f32(pr.vel.y);
    }
    m.i32(static_cast<int32_t>(w.entities().size()));
    for (const auto& e : w.entities()) {
        m.rect(e->box);
        m.i32((e->active ? 1 : 0) | (e->removed ? 2 : 0) | (e->playerInside ? 4 : 0));
        // 2.186: their state is not in their box (a trip, a hit); simulation 47: nor a black hole's (a fall, a safe ground)
        if (e->type() == "pipe" || e->type() == "hit_block" || e->type() == "black_hole") {
            std::vector<float> d;
            e->digest(d);
            for (float f : d) m.f32(f);
        }
    }
    mixClockwork(m, w, mech);
    return m.done();
}

uint64_t frontierStateDigest(const GameWorld& w, uint32_t held, int zoneFrom, float near) {
    Mix m;
    mixPlayer(m, w, held);
    m.i32(w.stats().damageTaken);
    m.i32(w.stats().collectibles());
    const LevelZones& zones = w.zones();
    const bool zoned = w.ownStreams() && zones.count() > 0;
    const Vec2 c = w.player().center();
    const Rect around{c.x - near, c.y - near, 2.0f * near, 2.0f * near};
    // Behind: in a zone before `zoneFrom`, away from Nova (rules of 22 only: before, the whole level was one clock).
    auto behind = [&](int zone, const Rect& box) { return zoned && zone >= 0 && zone < zoneFrom && !box.intersects(around); };
    // The zones: awake or not; ahead, the steps since each one woke (its clock: what its elements will do).
    if (zoned)
        for (int k = 0; k < zones.count(); ++k) {
            const LevelZones::Zone& z = zones.zones[static_cast<size_t>(k)];
            m.i32(z.awake ? 1 : 0);
            if (z.awake && k >= zoneFrom) m.i32(static_cast<int32_t>(std::lround(static_cast<double>(w.time() - z.wokeAt) * 120.0)));
        }
    // The enemies: ahead (or near), as the search sees them; behind, how many of each zone are still alive.
    std::vector<float> mech;
    std::vector<int32_t> aliveBehind(zoned ? static_cast<size_t>(zones.count()) : 0, 0);
    for (const auto& e : w.enemies()) {
        if (behind(e->zone, e->box)) {
            if (e->alive()) ++aliveBehind[static_cast<size_t>(e->zone)];
            continue;
        }
        m.i32(e->zone);
        mixEnemy(m, *e, mech);
        m.u64(e->rngState());
    }
    for (int32_t n : aliveBehind) m.i32(n);
    // The projectiles that can still reach her (within a zone's wake distances).
    for (const auto& pr : w.projectiles())
        if (std::abs(pr.pos.x - c.x) <= LevelZones::kWakeHalfWidth && std::abs(pr.pos.y - c.y) <= LevelZones::kWakeHalfHeight) {
            m.f32(pr.pos.x);
            m.f32(pr.pos.y);
            m.f32(pr.vel.x);
            m.f32(pr.vel.y);
        }
    // The objects: ahead, near her or of no zone (doors, levers, arenas...), their place and flags; behind, only a
    // pickup taken (what carries over: the collectibles of 100 %, a heart).
    for (const auto& e : w.entities()) {
        if (behind(e->zone, e->box)) {
            const std::string& t = e->type();
            if (t == "shard" || t == "relic" || t == "health_orb" || t == "energy_orb" || t == "heart_container") m.i32(e->removed ? 1 : 0);
            continue;
        }
        m.rect(e->box);
        m.i32((e->active ? 1 : 0) | (e->removed ? 2 : 0) | (e->playerInside ? 4 : 0));
    }
    mixClockwork(m, w, mech);
    return m.done();
}

TranspositionTable::TranspositionTable(size_t perBand, size_t bands, uint32_t bandFrames)
    : perBand_(std::max<size_t>(16, perBand)), bands_(std::max<size_t>(1, bands)), bandFrames_(std::max<uint32_t>(1, bandFrames)) {}

void TranspositionTable::clear() {
    map_.clear();
    list_.clear();
}

TranspositionTable::Band& TranspositionTable::band(uint32_t id) {
    for (const auto& b : list_)
        if (b->id == id) return *b;
    if (list_.size() >= bands_) dropFarthestBand(id);
    list_.push_back(std::make_unique<Band>());
    list_.back()->id = id;
    return *list_.back();
}

void TranspositionTable::evict(Band& b) {
    if (b.lru.empty()) return;
    map_.erase(b.lru.back());
    b.lru.pop_back();
    ++evictions_;
}

void TranspositionTable::dropFarthestBand(uint32_t from) {
    size_t far = 0;
    uint32_t dist = 0;
    for (size_t i = 0; i < list_.size(); ++i) {
        const uint32_t d = list_[i]->id > from ? list_[i]->id - from : from - list_[i]->id;
        if (i == 0 || d > dist) far = i, dist = d;
    }
    for (uint64_t k : list_[far]->lru) map_.erase(k);
    evictions_ += static_cast<int64_t>(list_[far]->lru.size());
    list_.erase(list_.begin() + static_cast<std::ptrdiff_t>(far));
}

bool TranspositionTable::seen(uint64_t key, uint32_t frame) {
    ++lookups_;
    const uint32_t id = frame / bandFrames_;
    auto it = map_.find(key);
    if (it != map_.end()) {
        Entry& e = it->second;
        if (e.frame <= frame) {
            // Reached again, no earlier: dropped (its entry made the most recent of its band).
            for (const auto& b : list_)
                if (b->id == e.band) {
                    b->lru.splice(b->lru.begin(), b->lru, e.at);
                    break;
                }
            ++hits_;
            return true;
        }
        // Reached earlier than before: the entry moves to this frame's band.
        for (const auto& b : list_)
            if (b->id == e.band) {
                b->lru.erase(e.at);
                break;
            }
        map_.erase(it);
    }
    Band& b = band(id);
    if (b.lru.size() >= perBand_) evict(b);
    b.lru.push_front(key);
    map_[key] = Entry{frame, id, b.lru.begin()};
    return false;
}

}  // namespace cosmic::tas
