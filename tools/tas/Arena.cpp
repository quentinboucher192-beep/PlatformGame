#include "tools/tas/Arena.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"
#include "game/levels/LevelData.h"
#include "game/player/Player.h"
#include "game/powers/Power.h"
#include "tools/tas/Search.h"
#include "tools/tas/Sim.h"

namespace cosmic::tas {

namespace {

constexpr float kInf = std::numeric_limits<float>::infinity();
constexpr uint32_t kDirMask = keyBit(Action::MoveLeft) | keyBit(Action::MoveRight) | keyBit(Action::MoveUp) | keyBit(Action::MoveDown);

/// The ids of a list (« o187,o188;o192 »: `sep` between the groups' items).
std::vector<std::string> idList(const std::string& s, char sep) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s + sep) {
        if (c == sep) {
            const size_t a = cur.find_first_not_of(" \t"), b = cur.find_last_not_of(" \t");
            if (a != std::string::npos) out.push_back(cur.substr(a, b - a + 1));
            cur.clear();
        } else {
            cur += c;
        }
    }
    return out;
}

/// An arena's waves as the level lists them (CombatZoneEntity::init's rules: its « waves », else every enemy placed in it).
std::vector<std::vector<std::string>> wavesOf(const LevelObject& zone, const LevelData& level) {
    std::vector<std::vector<std::string>> waves;
    for (const std::string& wave : idList(zone.propStr("waves"), ';'))
        if (auto ids = idList(wave, ','); !ids.empty()) waves.push_back(std::move(ids));
    if (waves.empty()) {
        std::vector<std::string> inside;
        for (const LevelObject& o : level.objects)
            if (o.type == "enemy" && zone.rect.contains(o.rect.center())) inside.push_back(o.id);
        if (!inside.empty()) waves.push_back(std::move(inside));
    }
    return waves;
}

/// A power that hurts: a damage of its own (the shots, the dash, the pounds…), not passive.
bool hurts(const Power& p) { return p.trigger() != PowerTrigger::Passive && p.def().param("damage", 0.0f) > 0.0f; }

/// A shot: a power that hurts with a speed and a range, not charged by holding its key (fired by a press).
bool isShot(const Power& p) {
    return hurts(p) && p.def().param("speed", 0.0f) > 0.0f && p.def().param("range", 0.0f) > 0.0f && p.def().param("chargeTime", 0.0f) <= 0.0f &&
           p.def().param("chargeMax", 0.0f) <= 0.0f;
}

bool isDash(const Power& p) { return hurts(p) && p.def().behavior == "dash"; }

/// The cheapest power that hurts Nova carries (its energy); infinite: none.
float cheapestHurt(const Player& pl) {
    float c = kInf;
    for (const auto& p : pl.powers())
        if (hurts(*p)) c = std::min(c, p->activationCost(pl));
    return c;
}

/// The cheapest shot Nova carries (its energy), else the cheapest power that hurts: what « short of energy » means.
float cheapestShot(const Player& pl) {
    float c = kInf;
    for (const auto& p : pl.powers())
        if (isShot(*p)) c = std::min(c, p->activationCost(pl));
    return std::isfinite(c) ? c : cheapestHurt(pl);
}

}  // namespace

// ------------------------------------------------------------------------------------------------ the study

std::vector<ArenaFight> studyArenas(Sim& sim, const std::vector<InputFrame>& run) {
    std::vector<ArenaFight> out;
    ArenaWorld& A = sim.arena();
    A.restore(sim.origin());
    GameWorld& w = const_cast<GameWorld&>(sim.world());
    const LevelData& level = w.level();
    struct Track {
        CombatZoneEntity* zone = nullptr;
        std::vector<std::vector<const EnemySpawnEntity*>> waves;
        std::vector<const EnemySpawnEntity*> spawns;  // per kill (ArenaFight::kills before the sort)
        size_t fight = static_cast<size_t>(-1);       // its ArenaFight (once started)
        float hpBefore = -1.0f;
        float lastHurt = -1.0f;
    };
    std::vector<Track> tracks;
    for (const auto& e : w.entities()) {
        auto* z = dynamic_cast<CombatZoneEntity*>(e.get());
        if (!z) continue;
        Track t;
        t.zone = z;
        for (const auto& wave : wavesOf(z->object(), level)) {
            std::vector<const EnemySpawnEntity*> ws;
            for (const std::string& id : wave) ws.push_back(dynamic_cast<const EnemySpawnEntity*>(w.entity(id)));
            t.waves.push_back(std::move(ws));
        }
        if (!t.waves.empty()) tracks.push_back(std::move(t));
    }
    const auto& ends = sim.course().sectionEnds();
    int wp = 0, section = 0;
    const Player& P = w.player();
    int healthBefore = P.health;
    float clockBefore = w.timer().elapsed();
    for (size_t i = 0; i < run.size(); ++i) {
        const InputFrame& f = run[i];
        A.step(f);
        const float clock = w.timer().elapsed();
        // (the clock's time, not the frames': a blow's hit-stop holds the clock for a few frames)
        const float dt = std::max(0.0f, clock - clockBefore);
        clockBefore = clock;
        wp = sim.measure(wp).waypoint;
        while (static_cast<size_t>(section) + 1 < ends.size() && wp > ends[static_cast<size_t>(section)]) ++section;
        for (Track& t : tracks) {
            CombatZoneEntity& z = *t.zone;
            if (t.fight == static_cast<size_t>(-1)) {
                if (!z.started()) continue;
                ArenaFight F;
                F.zone = z.id();
                F.section = section;
                F.lockFrame = i + 1;
                F.lockClock = clock;
                F.energyIn = F.energyMin = P.energy;
                for (size_t k = 0; k < t.waves.size(); ++k) {
                    ArenaFight::Wave wv;
                    for (const EnemySpawnEntity* s : t.waves[k]) {
                        if (!s) continue;
                        const EnemyDefinition* d = w.enemyDefinition(s->object().propStr("enemy", "glowmite"));
                        ArenaFight::Kill kl;
                        kl.id = s->id();
                        kl.kind = s->object().propStr("enemy", "glowmite");
                        kl.wave = static_cast<int>(k);
                        kl.hp = d ? d->hp : 0.0f;
                        kl.flying = d && d->flying;
                        F.boss = F.boss || (d && d->isBoss) || s->object().prop<bool>("boss", false);
                        ++wv.enemies;
                        wv.hp += kl.hp;
                        F.hp += kl.hp;
                        F.kills.push_back(std::move(kl));
                        t.spawns.push_back(s);
                    }
                    F.waves.push_back(wv);
                }
                t.fight = out.size();
                t.lastHurt = clock;
                out.push_back(std::move(F));
                healthBefore = P.health;
            }
            ArenaFight& F = out[t.fight];
            if (F.cleared()) continue;
            // The waves (started: their enemies fighting; ended: the arena waits for the next one, or is cleared), the
            // kills, the health of the enemies being fought (a drop: a blow landed).
            const std::vector<const Enemy*> foes = z.fightingEnemies(w);
            const bool between = !z.cleared() && foes.empty();
            const size_t cw = std::min(z.currentWave(), F.waves.size() - 1);
            if (!between && F.waves[cw].start < 0.0f) {
                F.waves[cw].start = clock;
                t.lastHurt = clock;
                t.hpBefore = -1.0f;
            }
            if (between) {
                F.pauseSeconds += dt;
                if (cw > 0 && F.waves[cw - 1].end < 0.0f) F.waves[cw - 1].end = clock;
            }
            for (size_t k = 0; k < F.kills.size(); ++k)
                if (F.kills[k].clock < 0.0f && t.spawns[k] && F.waves[static_cast<size_t>(F.kills[k].wave)].start >= 0.0f && !t.spawns[k]->enemyAlive(w))
                    F.kills[k].clock = clock;
            float hp = 0.0f;
            for (const Enemy* e : foes) hp += e->hp();
            const bool hurtNow = t.hpBefore >= 0.0f && hp < t.hpBefore - 1.0e-4f;
            t.hpBefore = between ? -1.0f : hp;
            if (hurtNow || between) {
                if (!between && clock - t.lastHurt >= ArenaFight::kDry) F.drySeconds += clock - t.lastHurt;
                t.lastHurt = clock;
            }
            // Nova's keys, energy, health.
            uint32_t hurtKeys = keyBit(Action::Attack);
            uint32_t shotKeys = 0;
            for (const auto& p : P.powers())
                if (hurts(*p) && p->key() != Action::Count) hurtKeys |= 1u << static_cast<int>(p->key()), shotKeys |= 1u << static_cast<int>(p->key());
            if (!between && !(f.held & hurtKeys)) F.noKeySeconds += dt;
            if (f.pressed & keyBit(Action::Attack)) ++F.attacks;
            if (f.pressed & shotKeys) ++F.shots;
            if (!between && P.energy < cheapestShot(P)) F.starvedSeconds += dt;
            F.energyMin = std::min(F.energyMin, P.energy);
            if (P.health < healthBefore) F.hearts += healthBefore - P.health;
            healthBefore = P.health;
            // A boss: its changes of phase.
            for (const Enemy* e : foes)
                if (e->def().isBoss && static_cast<size_t>(e->phaseIndex()) > F.phases.size()) F.phases.push_back(clock);
            if (z.cleared()) {
                F.clearFrame = i + 1;
                F.clearClock = clock;
                F.energyOut = P.energy;
                for (ArenaFight::Wave& wv : F.waves)
                    if (wv.end < 0.0f) wv.end = clock;
                for (ArenaFight::Kill& k : F.kills)
                    if (k.clock < 0.0f) k.clock = clock;
                if (clock - t.lastHurt >= ArenaFight::kDry) F.drySeconds += clock - t.lastHurt;
            }
        }
        const WorldState st = w.state();
        if (st == WorldState::Outro || st == WorldState::Completed) break;
    }
    for (ArenaFight& F : out) {
        if (!F.cleared()) F.energyOut = P.energy;
        std::stable_sort(F.kills.begin(), F.kills.end(), [](const ArenaFight::Kill& a, const ArenaFight::Kill& b) {
            if ((a.clock < 0.0f) != (b.clock < 0.0f)) return b.clock < 0.0f;
            return a.clock < b.clock;
        });
    }
    A.restore(sim.origin());
    return out;
}

std::string describeFight(const ArenaFight& f) {
    char b[600];
    std::string waves;
    for (size_t k = 0; k < f.waves.size(); ++k) waves += (k ? ", " : "") + std::to_string(f.waves[k].enemies);
    if (f.cleared())
        std::snprintf(b, sizeof b,
                      "Arène %s (section %d) : %.3f s (portes fermées à %.3f s, ouvertes à %.3f s), %zu vague(s) (%s ennemis, %.0f PV) ; pauses entre les vagues "
                      "%.2f s, sans coup porté %.2f s, sans touche qui frappe %.2f s, à court d'énergie %.2f s ; énergie %.0f -> %.0f au plus bas -> %.0f ; %d cœur(s) "
                      "perdu(s) ; %d attaque(s), %d pouvoir(s)",
                      f.zone.c_str(), f.section + 1, static_cast<double>(f.seconds()), static_cast<double>(f.lockClock), static_cast<double>(f.clearClock),
                      f.waves.size(), waves.c_str(), static_cast<double>(f.hp), static_cast<double>(f.pauseSeconds), static_cast<double>(f.drySeconds),
                      static_cast<double>(f.noKeySeconds), static_cast<double>(f.starvedSeconds), static_cast<double>(f.energyIn), static_cast<double>(f.energyMin),
                      static_cast<double>(f.energyOut), f.hearts, f.attacks, f.shots);
    else
        std::snprintf(b, sizeof b, "Arène %s (section %d) : portes fermées à %.3f s, pas vidée (%zu vague(s), %s ennemis, %.0f PV)", f.zone.c_str(), f.section + 1,
                      static_cast<double>(f.lockClock), f.waves.size(), waves.c_str(), static_cast<double>(f.hp));
    std::string s = b;
    for (size_t k = 0; k < f.waves.size(); ++k) {
        std::snprintf(b, sizeof b, "%s vague %zu : %.3f -> %.3f s", k ? " ;" : "\n    ", k + 1, static_cast<double>(f.waves[k].start),
                      static_cast<double>(f.waves[k].end));
        s += b;
    }
    s += "\n    ordre :";
    for (const ArenaFight::Kill& k : f.kills) {
        if (k.clock >= 0.0f) std::snprintf(b, sizeof b, " %s (%s%s, v%d) %.2f s,", k.id.c_str(), k.kind.c_str(), k.flying ? ", vole" : "", k.wave + 1, static_cast<double>(k.clock));
        else std::snprintf(b, sizeof b, " %s (%s, v%d) debout,", k.id.c_str(), k.kind.c_str(), k.wave + 1);
        s += b;
    }
    if (!s.empty() && s.back() == ',') s.pop_back();
    if (!f.phases.empty()) {
        s += "\n    phases du boss :";
        for (float c : f.phases) {
            std::snprintf(b, sizeof b, " %.2f s", static_cast<double>(c));
            s += b;
        }
    }
    return s;
}

// ------------------------------------------------------------------------------------------------ the controller

const char* FightPolicy::name() const {
    const char* o = "proche";
    switch (order) {
        case Order::Nearest: o = "proche"; break;
        case Order::Weakest: o = "faible"; break;
        case Order::FlyersFirst: o = "volants"; break;
        case Order::WalkersFirst: o = "marcheurs"; break;
        case Order::LeftFirst: o = "gauche"; break;
        case Order::RightFirst: o = "droite"; break;
    }
    return o;
}

std::vector<FightPolicy> fightPolicies() {
    using O = FightPolicy::Order;
    std::vector<FightPolicy> out;
    for (O o : {O::Nearest, O::Weakest, O::FlyersFirst, O::WalkersFirst, O::LeftFirst, O::RightFirst}) {
        FightPolicy p;
        p.order = o;
        out.push_back(p);
    }
    FightPolicy p;
    p.order = O::Nearest;
    p.dashTravel = false;
    out.push_back(p);
    p.order = O::Nearest;
    p.dashTravel = true;
    p.reserve = 30.0f;
    out.push_back(p);
    return out;
}

double ArenaPlan::cost() const {
    if (cleared) return static_cast<double>(frames.size()) + kHeartFrames * hearts;
    return 1.0e7 + 1000.0 * left + 10.0 * static_cast<double>(hpLeft) + kHeartFrames * hearts + static_cast<double>(frames.size()) * 0.01;
}

void ArenaPlanner::bind(const GameWorld& w) {
    if (bound_ == &w) return;
    bound_ = &w;
    zones_.clear();
    GameWorld& W = const_cast<GameWorld&>(w);
    for (const auto& e : w.entities()) {
        if (auto* z = dynamic_cast<CombatZoneEntity*>(e.get())) {
            Zone Z;
            Z.zone = z;
            for (const auto& wave : wavesOf(z->object(), w.level())) {
                std::vector<const EnemySpawnEntity*> ws;
                for (const std::string& id : wave)
                    if (const auto* s = dynamic_cast<const EnemySpawnEntity*>(W.entity(id))) ws.push_back(s);
                Z.waves.push_back(std::move(ws));
            }
            zones_.push_back(std::move(Z));
        }
    }
}

ArenaNow ArenaPlanner::now(const GameWorld& w) {
    bind(w);
    ArenaNow n;
    GameWorld& W = const_cast<GameWorld&>(w);
    for (const Zone& Z : zones_) {
        if (!Z.zone->fighting()) continue;
        n.fighting = true;
        ++n.zones;
        n.left += Z.zone->enemiesLeft(W);
        for (const Enemy* e : Z.zone->fightingEnemies(W)) n.hpLeft += e->hp();
    }
    return n;
}

namespace {

/// What the controller remembers from one step to the next.
struct Mind {
    uint32_t target = 0;   // the enemy it goes for (uid; 0: none)
    int since = 0;         // steps since the target was chosen
    int jump = 0;          // steps the jump stays held
    bool jumpHeld = false;
    int attackWait = 0;    // steps before the next strike (the attack's cooldown)
    int still = 0;         // steps it wanted to move and did not
    float lastX = 0.0f;
};

/// A target's cost by the order of `p` (lower first).
float orderCost(const FightPolicy& p, const Enemy& e, Vec2 nova) {
    const Vec2 d = e.center() - nova;
    const float dist = std::abs(d.x) + 1.5f * std::abs(d.y);
    switch (p.order) {
        case FightPolicy::Order::Nearest: return dist;
        case FightPolicy::Order::Weakest: return e.hp() * 1000.0f + dist;
        case FightPolicy::Order::FlyersFirst: return (e.flies() ? 0.0f : 1.0e6f) + dist;
        case FightPolicy::Order::WalkersFirst: return (e.flies() ? 1.0e6f : 0.0f) + dist;
        case FightPolicy::Order::LeftFirst: return e.center().x * 10.0f + dist;
        case FightPolicy::Order::RightFirst: return -e.center().x * 10.0f + dist;
    }
    return dist;
}

/// The eight directions of the stick (the shots' aims).
constexpr int kAims[8][2] = {{1, 0}, {-1, 0}, {0, -1}, {1, -1}, {-1, -1}, {0, 1}, {1, 1}, {-1, 1}};

/// The step at which a shot of `p` fired now along (ax, ay) meets `e` (its motion as it is now), or infinite: it
/// misses, a solid in the way, or out of range.
float shotMeets(const GameWorld& w, const Player& pl, const Power& p, int ax, int ay, const Enemy& e) {
    Vec2 dir{static_cast<float>(ax), static_cast<float>(ay)};
    dir = dir.normalized();
    const float speed = p.def().param("speed", 300.0f), range = p.def().param("range", 300.0f), radius = p.def().param("radius", 6.0f);
    const Vec2 o = pl.center() + Vec2{dir.x * 10.0f, dir.y * 10.0f - 2.0f};
    const Vec2 rel = o - e.center();
    const Vec2 v = dir * speed - e.vel;
    const float vv = v.x * v.x + v.y * v.y;
    const float life = range / std::max(1.0f, speed);
    float t = vv > 1.0e-3f ? std::clamp(-(rel.x * v.x + rel.y * v.y) / vv, 0.0f, life) : 0.0f;
    const Vec2 at = rel + v * t;
    const float reach = radius + 0.4f * std::min(e.box.w, e.box.h);
    if (at.length() > reach) return kInf;
    const Vec2 hit = o + dir * (speed * t);
    if (w.physics().raycast(o, hit, false).has_value()) return kInf;
    return t;
}

/// What is about to hurt Nova: an enemy's shot on its way to her, or an enemy's body against hers, within kThreat s (her
/// motion and theirs as they are now). `from`: where it comes from (to step away); `low`: under her middle (a jump clears it).
struct Threat {
    bool near = false;
    float in = kInf;  // s before it meets her
    Vec2 from;
    bool low = false;
};
constexpr float kThreat = 0.22f;

Threat threatOf(const GameWorld& w, const Player& pl) {
    Threat t;
    const Vec2 c = pl.center();
    auto note = [&](float in, Vec2 from) {
        if (in >= t.in) return;
        t.near = true;
        t.in = in;
        t.from = from;
        t.low = from.y > c.y - 4.0f;
    };
    for (const Projectile& p : w.projectiles()) {
        if (!p.alive || p.fromPlayer) continue;
        if ((p.pos - c).lengthSq() > 260.0f * 260.0f) continue;
        for (int k = 1; k <= 13; ++k) {
            const float s = static_cast<float>(k) * (kThreat / 13.0f);
            const Vec2 at = p.pos + p.vel * s + Vec2{0.0f, 0.5f * p.gravity * s * s};
            const Rect body = pl.box.expanded(p.radius + std::max(p.explosionRadius * 0.5f, 2.0f));
            const Rect moved{body.x + pl.vel.x * s, body.y + pl.vel.y * s, body.w, body.h};
            if (moved.contains(at)) {
                note(s, p.pos);
                break;
            }
        }
    }
    for (const auto& e : w.enemies()) {
        if (!e->alive() || e->dormant() || e->intangible() || e->def().contactDamage <= 0.0f) continue;
        if ((e->center() - c).lengthSq() > 200.0f * 200.0f) continue;
        for (int k = 0; k <= 4; ++k) {
            const float s = static_cast<float>(k) * (kThreat / 4.0f);
            const Rect a{pl.box.x + pl.vel.x * s, pl.box.y + pl.vel.y * s, pl.box.w, pl.box.h};
            const Rect b{e->box.x + e->vel.x * s - 2.0f, e->box.y + e->vel.y * s - 2.0f, e->box.w + 4.0f, e->box.h + 4.0f};
            if (a.intersects(b)) {
                note(s, e->center());
                break;
            }
        }
    }
    return t;
}

InputFrame stickTo(InputFrame f, int ax, int ay) {
    f.held &= ~kDirMask;
    f.moveX = 0;
    f.moveY = 0;
    if (ax > 0) f.held |= keyBit(Action::MoveRight), f.moveX = 127;
    if (ax < 0) f.held |= keyBit(Action::MoveLeft), f.moveX = -127;
    if (ay > 0) f.held |= keyBit(Action::MoveDown), f.moveY = 127;
    if (ay < 0) f.held |= keyBit(Action::MoveUp), f.moveY = -127;
    return f;
}

}  // namespace

ArenaPlan ArenaPlanner::play(ArenaWorld& A, uint32_t held, const FightPolicy& policy, const ArenaPlanOptions& o, int64_t* steps) {
    ArenaPlan plan;
    plan.policy = policy;
    const GameWorld& w = A.world();
    bind(w);
    GameWorld& W = const_cast<GameWorld&>(w);
    const Player& P = w.player();
    Mind m;
    m.lastX = P.center().x;
    int cinematic = 0;
    uint32_t prev = held;
    const int healthAtStart = P.health;
    const int deaths0 = o.deaths;
    // The arenas this plan clears: those fighting when it starts (and those that start on the way).
    std::vector<const Zone*> mine;
    for (const Zone& Z : zones_)
        if (Z.zone->fighting()) mine.push_back(&Z);
    if (mine.empty()) return plan;
    const int attackSteps = std::max(1, static_cast<int>(std::lround(P.config().attackCooldown * 120.0f)) + 1);
    int tail = -1;  // steps played after the clear
    std::vector<int16_t> healthAt, leftAt;
    std::vector<float> hpAt, clockAt;
    for (int step = 0; step < o.horizon; ++step) {
        if (!P.alive()) break;
        // ---- what to go for
        std::vector<const Enemy*> foes;
        const Zone* waiting = nullptr;  // an arena between two waves
        for (const Zone& Z : zones_) {
            if (!Z.zone->fighting()) continue;
            if (std::find(mine.begin(), mine.end(), &Z) == mine.end()) mine.push_back(&Z);
            const auto f = Z.zone->fightingEnemies(W);
            if (f.empty()) waiting = &Z;
            foes.insert(foes.end(), f.begin(), f.end());
        }
        const Vec2 c = P.center();
        const Enemy* T = nullptr;
        {
            const Enemy* cur = nullptr;
            const Enemy* best = nullptr;
            float bestCost = kInf, curCost = kInf;
            for (const Enemy* e : foes) {
                const float k = orderCost(policy, *e, c);
                if (k < bestCost) bestCost = k, best = e;
                if (e->uid() == m.target) cur = e, curCost = k;
            }
            T = best;
            // (kept while it lives, unless another is much better: no dithering between two)
            if (cur && !(bestCost < 0.7f * curCost - 20.0f && m.since >= 12)) T = cur;
            if (T && T->uid() != m.target) m.target = T->uid(), m.since = 0;
            ++m.since;
        }
        Vec2 goal = c;
        bool haveGoal = false;
        if (T) {
            goal = T->center();
            haveGoal = true;
        } else if (waiting) {
            // Between two waves: to where the next one appears (the one the order would take first).
            const size_t next = waiting->zone->currentWave();
            if (next < waiting->waves.size()) {
                float bestCost = kInf;
                for (const EnemySpawnEntity* s : waiting->waves[next]) {
                    const Vec2 at = s->spawnFeet();
                    float k = std::abs(at.x - c.x) + 1.5f * std::abs(at.y - c.y);
                    if (policy.order == FightPolicy::Order::LeftFirst) k += at.x * 10.0f;
                    if (policy.order == FightPolicy::Order::RightFirst) k -= at.x * 10.0f;
                    if (k < bestCost) bestCost = k, goal = at - Vec2{0.0f, 8.0f}, haveGoal = true;
                }
            }
        }
        // The energy runs short: an energy orb near, unless the target is in reach of a strike.
        const float cheapest = cheapestHurt(P);
        if (std::isfinite(cheapest) && P.energy < cheapest + policy.reserve) {
            float bestD = 260.0f;
            // (looked up now: a taken orb leaves the world, its entity freed)
            for (const auto& e : w.entities()) {
                const LevelEntity* orb = e.get();
                if (orb->removed || orb->type() != "energy_orb") continue;
                const float d = (orb->box.center() - c).length();
                if (d < bestD && (!T || (T->center() - c).length() > 60.0f)) bestD = d, goal = orb->box.center(), haveGoal = true;
            }
        }
        // ---- the step
        InputFrame want;
        const float dx = goal.x - c.x, dy = goal.y - c.y;
        int dir = 0;
        if (haveGoal && std::abs(dx) > 6.0f) dir = dx > 0.0f ? 1 : -1;
        // A walker: near enough for a strike, never against its body (it hurts): stop at the reach of the attack.
        if (T && !T->flies() && std::abs(T->center().y - c.y) < 40.0f) {
            const float gap = std::abs(dx) - 0.5f * (P.box.w + T->box.w);
            if (gap < P.config().attackRange.x - 8.0f) dir = 0;
        }
        // A flyer out of reach above: to the nearest place under it or on one of its diagonals (where a shot meets it).
        if (T && T->flies() && dy < -48.0f) {
            const float h = -dy;
            float gx = goal.x, bestD = std::abs(goal.x - c.x);
            for (const float x : {goal.x - h, goal.x + h})
                if (std::abs(x - c.x) < bestD) bestD = std::abs(x - c.x), gx = x;
            dir = std::abs(gx - c.x) > 6.0f ? (gx > c.x ? 1 : -1) : 0;
        }
        if (dir > 0) want.held |= keyBit(Action::MoveRight), want.moveX = 127;
        if (dir < 0) want.held |= keyBit(Action::MoveLeft), want.moveX = -127;
        // Jumps: toward a target above in reach, over what stops the way; the second one near the top.
        if (dir != 0 && std::abs(c.x - m.lastX) < 0.2f) ++m.still;
        else m.still = 0;
        m.lastX = c.x;
        const bool above = haveGoal && dy < -28.0f && dy > -150.0f && std::abs(dx) < 90.0f;
        if (m.jump > 0) {
            want.held |= keyBit(Action::Jump);
            --m.jump;
        } else if (P.grounded() && (above || m.still > 6)) {
            m.jump = std::clamp(static_cast<int>(-dy / 2.5f), 8, 24);
            want.held |= keyBit(Action::Jump);
            m.still = 0;
        } else if (!P.grounded() && above && P.vel.y > -40.0f && P.airJumpsLeft() > 0 && !(prev & keyBit(Action::Jump))) {
            m.jump = 16;
            want.held |= keyBit(Action::Jump);
        }
        // A strike when the target is in its reach (forward, up, or down in the air), its motion and Nova's for the
        // instant the blow lands.
        bool acted = false;
        if (m.attackWait > 0) --m.attackWait;
        const PlayerState st = P.state();
        const bool canStrike = !P.attacking() && m.attackWait == 0 && st != PlayerState::Climb && st != PlayerState::Slide && st != PlayerState::WallSlide;
        if (T && canStrike) {
            const float lead = P.config().attackDuration * 0.25f;
            const Rect tb{T->box.x + T->vel.x * lead, T->box.y + T->vel.y * lead, T->box.w, T->box.h};
            const Vec2 nc = c + P.vel * lead;
            const Vec2 range = P.config().attackRange;
            const float face = T->center().x >= c.x ? 1.0f : -1.0f;
            const Rect fwd = Rect::fromCenter(nc + Vec2{face * (P.box.w * 0.5f + range.x * 0.5f - 2.0f), -2.0f}, range);
            const Rect up = Rect::fromCenter(nc + Vec2{0.0f, -P.box.h * 0.5f - range.x * 0.4f}, {range.y + 6.0f, range.x});
            const Rect down = Rect::fromCenter(nc + Vec2{0.0f, P.box.h * 0.5f + range.x * 0.4f}, {range.y + 6.0f, range.x});
            int ax = 0, ay = 0;
            bool hit = false;
            if (fwd.intersects(tb)) hit = true, ax = face > 0.0f ? 1 : -1;
            else if (up.intersects(tb)) hit = true, ay = -1;
            else if (!P.grounded() && down.intersects(tb)) hit = true, ay = 1;
            if (hit && !(prev & keyBit(Action::Attack))) {
                want = stickTo(want, ax, ay);
                want.held |= keyBit(Action::Attack);
                m.attackWait = attackSteps;
                acted = true;
            }
        }
        // A shot: the earliest that meets an enemy of the wave (the target first), energy kept as the policy says.
        if (!acted) {
            float bestT = kInf;
            int bestAx = 0, bestAy = 0;
            int8_t bestKey = -1;
            for (const auto& p : P.powers()) {
                if (!isShot(*p) || p->key() == Action::Count || !p->ready(P) || P.energy - p->activationCost(P) < policy.reserve) continue;
                const auto key = static_cast<int8_t>(p->key());
                if (prev & (1u << key)) continue;  // (a new press needs the key released first)
                for (const auto& a : kAims) {
                    if (a[1] > 0 && P.grounded()) continue;  // (down only in the air)
                    for (const Enemy* e : foes) {
                        float t = shotMeets(w, P, *p, a[0], a[1], *e);
                        if (e != T) t += 0.15f;  // (the target first)
                        if (t < bestT) bestT = t, bestAx = a[0], bestAy = a[1], bestKey = key;
                    }
                }
            }
            if (bestKey >= 0) {
                want = stickTo(want, bestAx, bestAy);
                want.held |= 1u << bestKey;
                acted = true;
            }
        }
        // What is about to hurt her (a shot, a body), unless she cannot be hurt now: a dash through it toward the target
        // (a dash cannot be hurt, and it hurts), else a jump over what comes low, else a step away.
        const Threat danger = P.invulnerable() || P.dashing() ? Threat{} : threatOf(w, P);
        if (danger.near) {
            bool dodged = false;
            for (const auto& p : P.powers()) {
                if (!isDash(*p) || p->key() == Action::Count || !p->ready(P)) continue;
                const auto key = static_cast<int8_t>(p->key());
                if (prev & (1u << key)) break;
                const int toward = T ? (T->center().x >= c.x ? 1 : -1) : (danger.from.x >= c.x ? -1 : 1);
                want = stickTo(want, toward, 0);
                want.held &= ~keyBit(Action::Attack);
                want.held |= 1u << key;
                acted = dodged = true;
                break;
            }
            if (!dodged) {
                const int away = danger.from.x >= c.x ? -1 : 1;
                if (P.grounded() && danger.low && !(prev & keyBit(Action::Jump))) {
                    m.jump = 18;
                    want.held |= keyBit(Action::Jump);
                }
                if (!acted) want = stickTo(want, away, 0);
            }
        }
        // A dash into the target on its level (it hurts), or toward one far away on its level.
        if (!acted && T) {
            const float tdx = T->center().x - c.x, tdy = T->center().y - c.y;
            for (const auto& p : P.powers()) {
                if (!isDash(*p) || p->key() == Action::Count || !p->ready(P)) continue;
                const auto key = static_cast<int8_t>(p->key());
                if (prev & (1u << key)) continue;
                const float spare = std::isfinite(cheapest) ? cheapest : 0.0f;
                const bool into = std::abs(tdy) < 16.0f && std::abs(tdx) > 12.0f && std::abs(tdx) < 64.0f;
                const bool travel = policy.dashTravel && std::abs(tdy) < 40.0f && std::abs(tdx) > 160.0f &&
                                    P.energy - p->activationCost(P) >= policy.reserve + spare;
                if (into || travel) {
                    want = stickTo(want, tdx > 0.0f ? 1 : -1, 0);
                    want.held |= 1u << key;
                    acted = true;
                }
                break;
            }
        }
        // (a power offer waits for its answer: the plan ends there; the beam answers)
        if (w.powerOffer().has_value()) break;
        InputFrame f = playerFrame(w, want, cinematic);
        f.pressed = f.held & ~prev;
        f.released = prev & ~f.held;
        prev = f.held;
        A.step(f);
        plan.frames.push_back(f);
        if (steps) ++*steps;
        // (what it has done after each frame: a plan that dies is cut back to before the blows that killed her)
        int leftNow = 0;
        float hpNow = 0.0f;
        for (const Zone* Z : mine) {
            leftNow += Z->zone->enemiesLeft(W);
            for (const Enemy* e : Z->zone->fightingEnemies(W)) hpNow += e->hp();
        }
        healthAt.push_back(static_cast<int16_t>(P.alive() ? P.health : 0));
        leftAt.push_back(static_cast<int16_t>(leftNow));
        hpAt.push_back(hpNow);
        clockAt.push_back(w.timer().elapsed());
        if (w.stats().deaths > deaths0 || w.state() == WorldState::Failed) {
            // Back to the last frame where she still had more than a heart, a second before her death at least.
            size_t keep = plan.frames.size() > 120 ? plan.frames.size() - 120 : 0;
            while (keep > 0 && healthAt[keep - 1] <= 1) --keep;
            const bool progressed = keep > 0 && (leftAt[keep - 1] < leftAt.front() || hpAt[keep - 1] < hpAt.front() - 1.0e-4f);
            if (keep < 60 || !progressed) {
                plan.frames.clear();
                return plan;
            }
            plan.frames.resize(keep);
            plan.cleared = false;
            plan.left = leftAt[keep - 1];
            plan.hpLeft = hpAt[keep - 1];
            plan.hearts = std::max(0, healthAtStart - healthAt[keep - 1]);
            plan.clock = clockAt[keep - 1];
            plan.cut = true;
            return plan;
        }
        if ((o.category == RunCategory::NoDamage && w.stats().damageTaken > o.damage) || (o.category == RunCategory::NoDeath && w.stats().deaths > 0)) {
            plan.frames.clear();
            return plan;
        }
        if (w.state() == WorldState::Outro || w.state() == WorldState::Completed) break;
        bool all = true;
        for (const Zone* Z : mine) all = all && Z->zone->cleared();
        if (all) {
            if (tail < 0) tail = 0;
            if (tail++ >= o.tail) break;
        }
    }
    plan.cleared = true;
    for (const Zone* Z : mine) plan.cleared = plan.cleared && Z->zone->cleared();
    for (const Zone* Z : mine) {
        plan.left += Z->zone->enemiesLeft(W);
        for (const Enemy* e : Z->zone->fightingEnemies(W)) plan.hpLeft += e->hp();
    }
    plan.hearts = std::max(0, healthAtStart - P.health);
    plan.clock = w.timer().elapsed();
    return plan;
}

std::vector<ArenaPlan> ArenaPlanner::propose(ArenaWorld& A, const ArenaWorld::State& from, uint32_t held, const ArenaPlanOptions& o, int64_t* steps) {
    std::vector<ArenaPlan> plans;
    A.restore(from);
    if (!now(A.world()).fighting) return plans;
    for (const FightPolicy& p : fightPolicies()) {
        A.restore(from);
        ArenaPlan plan = play(A, held, p, o, steps);
        if (plan.frames.empty()) continue;
        bool same = false;
        for (const ArenaPlan& q : plans) same = same || q.frames == plan.frames;
        if (!same) plans.push_back(std::move(plan));
    }
    A.restore(from);
    std::stable_sort(plans.begin(), plans.end(), [](const ArenaPlan& a, const ArenaPlan& b) { return a.cost() < b.cost(); });
    if (plans.size() > o.keep) plans.resize(o.keep);
    return plans;
}

std::vector<ArenaAim> ArenaPlanner::aims(const GameWorld& w, uint32_t held, size_t most) {
    std::vector<ArenaAim> out;
    bind(w);
    GameWorld& W = const_cast<GameWorld&>(w);
    const Player& P = w.player();
    if (!P.alive()) return out;
    std::vector<const Enemy*> foes;
    for (const Zone& Z : zones_)
        if (Z.zone->fighting()) {
            const auto f = Z.zone->fightingEnemies(W);
            foes.insert(foes.end(), f.begin(), f.end());
        }
    if (foes.empty()) return out;
    const Vec2 c = P.center();
    auto add = [&](const ArenaAim& a) {
        for (ArenaAim& x : out)
            if (x.key == a.key && x.ax == a.ax && x.ay == a.ay) {
                if (a.in < x.in) x = a;
                return;
            }
        out.push_back(a);
    };
    // The attack: a foe in its reach (forward on its side, up, down in the air), where both will be when the blow lands.
    const PlayerState st = P.state();
    if (!(held & keyBit(Action::Attack)) && !P.attacking() && st != PlayerState::Climb && st != PlayerState::Slide && st != PlayerState::WallSlide) {
        const float lead = P.config().attackDuration * 0.25f;
        const Vec2 nc = c + P.vel * lead;
        const Vec2 range = P.config().attackRange;
        for (const Enemy* e : foes) {
            const Rect tb{e->box.x + e->vel.x * lead, e->box.y + e->vel.y * lead, e->box.w, e->box.h};
            const float face = e->center().x >= c.x ? 1.0f : -1.0f;
            const Rect fwd = Rect::fromCenter(nc + Vec2{face * (P.box.w * 0.5f + range.x * 0.5f - 2.0f), -2.0f}, range);
            const Rect up = Rect::fromCenter(nc + Vec2{0.0f, -P.box.h * 0.5f - range.x * 0.4f}, {range.y + 6.0f, range.x});
            const Rect down = Rect::fromCenter(nc + Vec2{0.0f, P.box.h * 0.5f + range.x * 0.4f}, {range.y + 6.0f, range.x});
            ArenaAim a;
            a.key = static_cast<int8_t>(Action::Attack);
            a.strike = true;
            a.in = lead;
            a.toward = static_cast<int8_t>(face > 0.0f ? 1 : -1);
            if (fwd.intersects(tb)) a.ax = a.toward;
            else if (up.intersects(tb)) a.ay = -1;
            else if (!P.grounded() && down.intersects(tb)) a.ay = 1;
            else continue;
            add(a);
        }
    }
    // The shots of the powers ready: for each aim, the soonest it meets a foe.
    for (const auto& p : P.powers()) {
        if (!isShot(*p) || p->key() == Action::Count || !p->ready(P)) continue;
        const auto key = static_cast<int8_t>(p->key());
        if (held & (1u << key)) continue;
        for (const auto& a : kAims) {
            if (a[1] > 0 && P.grounded()) continue;
            for (const Enemy* e : foes) {
                const float t = shotMeets(w, P, *p, a[0], a[1], *e);
                if (!std::isfinite(t)) continue;
                ArenaAim x;
                x.key = key;
                x.ax = static_cast<int8_t>(a[0]);
                x.ay = static_cast<int8_t>(a[1]);
                x.in = t;
                x.toward = static_cast<int8_t>(e->center().x >= c.x ? 1 : -1);
                add(x);
            }
        }
    }
    // A dash into a foe on its level (it hurts, and nothing hurts Nova during it).
    for (const auto& p : P.powers()) {
        if (!isDash(*p) || p->key() == Action::Count || !p->ready(P)) continue;
        const auto key = static_cast<int8_t>(p->key());
        if (held & (1u << key)) break;
        for (const Enemy* e : foes) {
            const float dx = e->center().x - c.x, dy = e->center().y - c.y;
            if (std::abs(dy) < 16.0f && std::abs(dx) > 12.0f && std::abs(dx) < 64.0f) {
                ArenaAim x;
                x.key = key;
                x.ax = static_cast<int8_t>(dx > 0.0f ? 1 : -1);
                x.toward = x.ax;
                x.in = std::abs(dx) / std::max(1.0f, p->def().param("speed", 400.0f));
                add(x);
            }
        }
        break;
    }
    std::stable_sort(out.begin(), out.end(), [](const ArenaAim& a, const ArenaAim& b) { return a.in < b.in; });
    if (out.size() > most) out.resize(most);
    return out;
}

}  // namespace cosmic::tas
