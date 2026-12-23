#include "game/outremonde/Compagnons.h"

#include "game/outremonde/Partie.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "game/enemies/Enemy.h"
#include "game/gameplay/Damage.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"
#include "game/outremonde/Outremonde.h"
#include "game/player/Player.h"

namespace cosmic::outremonde {

namespace {

constexpr int kMaxTreats = 1'000'000;
constexpr float kEmberSpeed = 420.0f;
constexpr float kChargeSpeed = 560.0f;
constexpr float kChargeSeconds = 0.75f;
constexpr float kPullSpeed = 260.0f;
constexpr float kWallGap = 5.0f;      // pixels a companion keeps from the rock behind Nova
constexpr float kLureAway = 140.0f;   // how far past the enemy the lure stands
constexpr float kParryGrace = 0.8f;   // seconds nothing reaches Nova after a parry
constexpr float kSenseSeconds = 3.0f;

float len(Vec2 v) { return std::sqrt(v.x * v.x + v.y * v.y); }

/// From `from` to `to`, one step of `step` pixels at most.
Vec2 toward(Vec2 from, Vec2 to, float step) {
    const Vec2 d = to - from;
    const float l = len(d);
    return l <= step || l <= 0.0f ? to : from + d * (step / l);
}

bool awake(const Enemy& e) { return e.alive() && !e.dormant() && !e.intangible() && !e.disguised(); }  // a mimic: once it has shown itself

/// What a companion's rays go through: beside a Mini the cracks she slips into (it is drawn at her size and goes with her).
uint32_t passes(const GameWorld& w) { return w.player().forme() == Forme::Mini ? ColliderTag::MiniPass : 0u; }

/// Where a companion sees and acts from: its place, or Nova's when the rock holds it (a corner cut while it catches up).
Vec2 eye(const GameWorld& w, Vec2 at) {
    MoveOptions o;
    o.ignoreTags = passes(w);
    return w.physics().overlapsSolid(Rect::fromCenter(at, {2.0f, 2.0f}), o) ? w.player().center() : at;
}

/// The enemy nearest to `from` within `reach` that nothing solid hides (null: none).
Enemy* nearestEnemy(GameWorld& w, Vec2 from, float reach) {
    from = eye(w, from);
    Enemy* best = nullptr;
    float bestD = reach;
    for (auto& e : w.enemies()) {
        if (!awake(*e)) continue;
        const float d = len(e->center() - from);
        if (d < bestD && !w.physics().raycast(from, e->center(), false, passes(w))) {
            best = e.get();
            bestD = d;
        }
    }
    return best;
}

/// Whether the « Lourd » may break what the power `power` breaks: only once Nova has found that power, carried or not —
/// a wall that asks for a power is a door of the world, a companion does not open it before her.
bool opens(const GameWorld& w, const std::string& power) { return !w.outremonde || w.outremonde->trouve(power); }

bool crackedBlock(const GameWorld& w, const LevelEntity& e) {
    if (e.type() != "power_gate") return false;
    const std::string power = e.object().propStr("power");
    return (power == "impulse" || power == "ground_pound") && opens(w, power);
}

/// A wall a power breaks, still standing (its collider is there).
bool standing(GameWorld& w, const LevelEntity& e) { return e.active && !e.removed && w.physics().overlapsSolid(Rect::fromCenter(e.box.center(), {4.0f, 4.0f})); }

void fold(uint64_t& h, uint64_t v) {
    h ^= v;
    h *= 1099511628211ull;
}
void fold(uint64_t& h, float f) {
    uint32_t u;
    std::memcpy(&u, &f, sizeof u);
    fold(h, static_cast<uint64_t>(u));
}

}  // namespace

// ------------------------------------------------------------------------------------------------------- the roles

const std::vector<RoleInfo>& roles() {
    static const std::vector<RoleInfo> list = {
        {"lumi", Role::Eclaireur, "scout", "Éclaireur", "Signale les salles cachées des environs et les murs à briser.", true},
        {"sylvanox", Role::Soigneur, "healer", "Soigneur", "Rend 1 cœur toutes les 60 s (40 s au niveau max).", true},
        {"pyralis", Role::Attaquant, "striker", "Attaquant", "Crache des braises sur l'ennemi le plus proche.", true},
        {"glacior", Role::Gardien, "guardian", "Gardien", "Pare un coup toutes les 20 s (12 s au niveau max).", true},
        {"aethra", Role::Porteuse, "carrier", "Porteuse", "+6 cases au sac tant qu'elle suit Nova.", true},
        {"noyau", Role::Chercheuse, "seeker", "Chercheuse", "Attire les éclats proches.", true},
        {"drakonys", Role::Lourd, "heavy", "Attaquant lourd", "Charge les ennemis.", true},
        {"confins", Role::Leurre, "lure", "Leurre", "Attire les ennemis loin de Nova quelques secondes.", true},
        {"mirage", Role::Copieur, "mimic", "Copieur", "Prend le rôle de l'autre compagnon, à moitié de sa force.", false},
    };
    return list;
}

const RoleInfo* roleOf(const std::string& species) {
    for (const RoleInfo& r : roles())
        if (species == r.species) return &r;
    return nullptr;
}

const RoleInfo* roleInfo(Role role) {
    for (const RoleInfo& r : roles())
        if (r.role == role) return &r;
    return nullptr;
}

int treatsFor(int level) {
    const int n = std::clamp(level, 1, kMaxRoleLevel);
    return n * (n - 1);
}

int roleLevelOf(int treats) {
    int level = 1;
    while (level < kMaxRoleLevel && treats >= treatsFor(level + 1)) ++level;
    return level;
}

int CompanionsSave::treatsOf(const std::string& species) const {
    const auto it = treats.find(species);
    return it == treats.end() ? 0 : it->second;
}

int CompanionsSave::level(const std::string& species) const { return roleLevelOf(treatsOf(species)); }

int CompanionsSave::treatsToNext(const std::string& species) const {
    const int have = treatsOf(species), level = roleLevelOf(have);
    return level >= kMaxRoleLevel ? 0 : treatsFor(level + 1) - have;
}

int CompanionsSave::feed(const std::string& species, int n) {
    if (!roleOf(species) || n <= 0) return 0;
    const int have = treatsOf(species);
    const int eaten = std::min(n, std::max(0, treatsFor(kMaxRoleLevel) - have));
    if (eaten > 0) treats[species] = have + eaten;
    return eaten;
}

Json CompanionsSave::toJson() const {
    Json t = Json::object();
    for (const auto& [id, n] : treats)
        if (n > 0) t[id] = n;
    Json j{{"treats", std::move(t)}};
    if (!collars.empty()) j["colliers"] = collars;
    if (!learned.empty()) j["roles"] = learned;
    return j;
}

bool collarTeaches(const RoleInfo& r) { return r.inService && r.role != Role::Porteuse && r.role != Role::Copieur; }

Role CompanionsSave::worn(const std::string& species) const {
    const RoleInfo* own = roleOf(species);
    if (!own) return Role::None;
    if (const auto it = learned.find(species); it != learned.end() && collars.count(species))
        for (const RoleInfo& r : roles())
            if (it->second == r.id && collarTeaches(r)) return r.role;
    return own->role;
}

CompanionsSave CompanionsSave::fromJson(const Json& j) {
    CompanionsSave s;
    const Json t = j.is_object() ? jfield(j, "treats") : Json();
    // The collars: a kind the game knows whose own role is in service; then the role each plays — one in service,
    // not its own, not the bag's (collarTeaches), and only with a collar on.
    if (const Json c = j.is_object() ? jfield(j, "colliers") : Json(); c.is_array())
        for (const Json& e : c)
            if (const RoleInfo* own = e.is_string() ? roleOf(e.get<std::string>()) : nullptr; own && own->inService) s.collars.insert(own->species);
    if (const Json l = j.is_object() ? jfield(j, "roles") : Json(); l.is_object())
        for (auto it = l.begin(); it != l.end(); ++it) {
            const RoleInfo* own = roleOf(it.key());
            if (!own || !it.value().is_string() || !s.collars.count(it.key())) continue;
            const std::string id = it.value().get<std::string>();
            for (const RoleInfo& r : roles())
                if (id == r.id && collarTeaches(r) && r.role != own->role) s.learned[it.key()] = id;
        }
    if (!t.is_object()) return s;
    for (auto it = t.begin(); it != t.end(); ++it) {
        if (!roleOf(it.key()) || !it.value().is_number_integer()) continue;  // a kind the game knows, a whole count
        const int64_t n = it.value().get<int64_t>();
        if (n > 0) s.treats[it.key()] = static_cast<int>(std::min<int64_t>(n, std::min(kMaxTreats, treatsFor(kMaxRoleLevel))));
    }
    return s;
}

Tuning tuningOf(Role r, int level, float strength) {
    const float k = static_cast<float>(std::clamp(level, 1, kMaxRoleLevel) - 1) / static_cast<float>(kMaxRoleLevel - 1);  // 0 .. 1
    const float s = std::clamp(strength, 0.25f, 1.0f);
    auto span = [k](float first, float last) { return first + (last - first) * k; };
    Tuning t;
    switch (r) {
        case Role::Soigneur: t = {span(60.0f, 40.0f) / s, 0.0f, 1.0f, 0.0f}; break;
        case Role::Gardien: t = {span(20.0f, 12.0f) / s, 0.0f, 1.0f, 0.0f}; break;
        case Role::Attaquant: t = {span(2.6f, 1.4f) / s, span(260.0f, 320.0f), 1.0f, 0.0f}; break;
        case Role::Lourd: t = {span(9.0f, 5.0f) / s, 220.0f, span(2.0f, 4.0f), kChargeSeconds}; break;
        case Role::Leurre: t = {span(24.0f, 14.0f) / s, 220.0f, 0.0f, span(3.0f, 5.0f)}; break;
        case Role::Eclaireur: t = {span(8.0f, 4.0f) / s, span(700.0f, 1300.0f) * s, 0.0f, kSenseSeconds}; break;
        case Role::Chercheuse: t = {0.0f, span(80.0f, 170.0f) * s, 0.0f, 0.0f}; break;
        case Role::Porteuse: t = {0.0f, 0.0f, std::floor(6.0f * s), 0.0f}; break;
        case Role::None:
        case Role::Copieur: break;
    }
    return t;
}

// ------------------------------------------------------------------------------------------------------- at work

void CompanionRoles::setLevel(const std::string& species, int level) {
    level = std::clamp(level, 1, kMaxRoleLevel);
    const RoleInfo* fed = roleOf(species);
    if (!fed) return;
    for (Worker& k : workers_) {
        const RoleInfo* self = roleOf(k.species);
        // A copy (a Mirage without a collar: half its strength) has the level of what it copies, never its own.
        const bool copy = self && self->role == Role::Copieur && k.strength < 1.0f;
        if (copy ? (k.species == species || k.role != fed->role) : k.species != species) continue;
        k.level = level;
        k.tune = tuningOf(k.role, k.level, k.strength);
        k.cooldown = std::min(k.cooldown, k.tune.period);  // a shorter turn never waits longer than itself
    }
}

Worker CompanionRoles::make(const RoleInfo& self, int level, const RoleInfo* other, int otherLevel) const {
    Worker k;
    k.species = self.species;
    k.level = std::clamp(level, 1, kMaxRoleLevel);
    k.role = self.role;
    if (const auto it = worn_.find(self.species); it != worn_.end() && it->second != self.role) {
        k.role = it->second;  // its collar's role, at its own level and its whole strength (a Mirage too)
    } else if (self.role == Role::Copieur) {
        // The copy: the other's role, at the other's level, at half its strength; alone, it copies nothing.
        k.role = other && other->role != Role::Copieur ? other->role : Role::None;
        k.level = std::clamp(otherLevel, 1, kMaxRoleLevel);
        k.strength = 0.5f;
        if (other && !other->inService && other->role != Role::Porteuse) k.role = Role::None;
    } else if (!self.inService && self.role != Role::Porteuse) {
        k.role = Role::None;
    }
    k.tune = tuningOf(k.role, k.level, k.strength);
    // What is ready on arrival: the parry and the lure. The others wait their first turn (a visit never opens on a
    // heart given back: Nova arrives with all of hers).
    k.cooldown = k.role == Role::Gardien || k.role == Role::Leurre ? 0.0f : k.role == Role::Soigneur ? k.tune.period : std::min(k.tune.period, 1.5f);
    return k;
}

void CompanionRoles::start(const std::string& first, int firstLevel, const std::string& second, int secondLevel) {
    clear();
    lastTime_ = -1.0f;
    const RoleInfo* a = roleOf(first);
    const RoleInfo* b = second.empty() || second == first ? nullptr : roleOf(second);
    if (!a) return;
    workers_.push_back(make(*a, firstLevel, b, secondLevel));
    if (b) workers_.push_back(make(*b, secondLevel, a, firstLevel));
}

void CompanionRoles::wear(const CompanionsSave& save) {
    worn_.clear();
    for (const auto& [species, id] : save.learned)
        if (const RoleInfo* own = roleOf(species); own && save.worn(species) != own->role) worn_[species] = save.worn(species);
}

bool CompanionRoles::swap(GameWorld& w, const std::string& species, int level) {
    const RoleInfo* a = roleOf(species);
    if (!a || (!workers_.empty() && workers_.front().species == species)) return false;
    const RoleInfo* b = workers_.size() > 1 ? roleOf(workers_[1].species) : nullptr;
    const int levelB = workers_.size() > 1 ? workers_[1].level : 1;
    Worker k = make(*a, level, b, levelB);
    k.pos = k.prev = w.player().center();
    k.cooldown = k.tune.period;  // a whole turn, the parry and the lure too
    if (workers_.empty()) {
        workers_.push_back(k);
        return true;
    }
    workers_.front() = k;
    if (b && b->role == Role::Copieur) {  // the copy follows what it copies now
        Worker c = make(*b, levelB, a, level);
        c.pos = workers_[1].pos;
        c.prev = workers_[1].prev;
        c.cooldown = c.tune.period;
        workers_[1] = c;
    }
    return true;
}

void CompanionRoles::reworn(GameWorld&) {
    if (workers_.empty()) return;
    const Worker was = workers_.front();
    const RoleInfo* a = roleOf(was.species);
    if (!a) return;
    Worker k = make(*a, was.level, workers_.size() > 1 ? roleOf(workers_[1].species) : nullptr, workers_.size() > 1 ? workers_[1].level : 1);
    k.pos = was.pos;
    k.prev = was.prev;
    k.cooldown = k.tune.period;
    workers_.front() = k;
}

void CompanionRoles::did(Worker& k, Vec2 at) {
    ++k.acts;
    k.sinceAct = 0.0f;
    k.actAt = at;
}

int CompanionRoles::bagBonus() const {
    int n = 0;
    for (const Worker& k : workers_)
        if (k.role == Role::Porteuse) n += static_cast<int>(k.tune.power);
    return n;
}

void CompanionRoles::follow(Worker& k, int index, const Player& p, const GameWorld& w) {
    // Behind her shoulder (the second one a little higher and further back); a far jump (a respawn): there at once.
    const float h = p.box.h;
    const Vec2 c = p.center();
    Vec2 spot{c.x - p.facing * h * (0.75f + 0.55f * static_cast<float>(index)), c.y - h * (0.85f + 0.3f * static_cast<float>(index))};
    // Never in the rock: her back to a wall or under a low ceiling, it stays before the first solid met from her.
    if (const auto hit = w.physics().raycast(c, spot, false, passes(w))) {
        const float l = std::max(1.0f, len(spot - c));
        spot = c + (spot - c) * std::max(0.0f, *hit - kWallGap / l);
    }
    if (len(spot - k.pos) > h * 12.0f) {
        k.pos = spot;
        k.prev = spot;
        return;
    }
    k.pos = k.pos + (spot - k.pos) * 0.085f;  // per step of 1/120 s
}

void CompanionRoles::heal(Worker& k, GameWorld& w) {
    Player& p = w.player();
    if (k.cooldown > 0.0f || !p.alive() || p.health >= p.maxHealth()) return;
    p.heal(std::max(1, static_cast<int>(k.tune.power)));
    k.cooldown = k.tune.period;
    did(k, p.center());
    w.playSound("sounds/heart_pickup.wav", p.center(), 0.8f);
}

bool CompanionRoles::guard(GameWorld& w, Player& p, const DamageInfo& d) {
    if (d.type == DamageType::Hazard || d.fromPlayer) return false;  // a trap one stands in is not a blow
    if (w.cinematic().active()) return false;  // a film: no act of a role (step)
    for (Worker& k : workers_) {
        if (k.role != Role::Gardien || k.cooldown > 0.0f) continue;
        k.cooldown = k.tune.period;
        did(k, p.center());
        p.setInvulnerable(kParryGrace);
        w.playSound("sounds/shield_block.wav", p.center(), 1.0f);
        w.playSound("sounds/ice_shatter.wav", p.center(), 0.6f);
        return true;
    }
    return false;
}

void CompanionRoles::spit(Worker& k, GameWorld& w) {
    if (k.cooldown > 0.0f) return;
    const Enemy* e = nearestEnemy(w, k.pos, k.tune.reach);
    if (!e) return;
    const Vec2 d = e->center() - eye(w, k.pos);
    const float l = std::max(1.0f, len(d));
    Ember m;
    m.pos = m.prev = eye(w, k.pos);
    m.vel = d * (kEmberSpeed / l);
    m.life = k.tune.reach / kEmberSpeed + 0.15f;
    m.damage = k.tune.power;
    embers_.push_back(m);
    k.cooldown = k.tune.period;
    did(k, k.pos);
    w.playSound("sounds/fireball.wav", k.pos, 0.45f, 1.5f);
}

void CompanionRoles::stepEmbers(GameWorld& w, float dt) {
    for (Ember& m : embers_) {
        m.prev = m.pos;
        m.life -= dt;
        Vec2 next = m.pos + m.vel * dt;
        bool gone = m.life <= 0.0f;
        if (const auto hit = w.physics().raycast(m.pos, next, false, passes(w))) {
            next = m.pos + (next - m.pos) * *hit;
            gone = true;
        }
        m.pos = next;
        DamageInfo dmg;
        dmg.amount = m.damage;
        dmg.type = DamageType::Projectile;
        dmg.source = m.prev;
        dmg.knockback = 90.0f;
        dmg.fromPlayer = true;
        if (w.damageEnemies(Rect::fromCenter(m.pos, {12.0f, 12.0f}), dmg) > 0) gone = true;
        if (gone) {
            hits_.push_back({m.pos, 0.0f});
            m.life = -1.0f;
        }
    }
    std::erase_if(embers_, [](const Ember& m) { return m.life < 0.0f; });
    for (EmberHit& h : hits_) h.age += dt;
    std::erase_if(hits_, [](const EmberHit& h) { return h.age > 0.6f; });
}

void CompanionRoles::charge(Worker& k, GameWorld& w, float dt) {
    if (k.act == Worker::Act::Follow) {
        if (k.cooldown > 0.0f) return;
        k.pos = eye(w, k.pos);
        if (const Enemy* e = nearestEnemy(w, k.pos, k.tune.reach)) {
            k.targetEnemy = e->uid();
            k.target = e->center();
        } else {
            // No enemy: a cracked block in reach, with nothing between it and the companion but itself.
            const LevelEntity* best = nullptr;
            float bestD = k.tune.reach;
            for (const auto& en : w.entities()) {
                if (!crackedBlock(w, *en) || !standing(w, *en)) continue;
                const Vec2 c = en->box.center();
                const float d = len(c - k.pos);
                if (d >= bestD) continue;
                const auto hit = w.physics().raycast(k.pos, c);
                const float clear = hit ? *hit * d : d;
                if (clear + std::max(en->box.w, en->box.h) * 0.5f + 6.0f < d) continue;  // something else in the way
                best = en.get();
                bestD = d;
            }
            if (!best) return;
            k.targetEnemy = 0;
            k.target = best->box.center();
        }
        k.act = Worker::Act::Charge;
        k.actLeft = k.tune.lasting;
        w.playSound("sounds/dash.wav", k.pos, 0.6f, 0.8f);
        return;
    }
    if (k.act != Worker::Act::Charge) return;
    k.actLeft -= dt;
    const Enemy* e = k.targetEnemy ? w.findEnemy(k.targetEnemy) : nullptr;
    if (e && awake(*e)) k.target = e->center();  // it follows what it charges
    bool done = k.actLeft <= 0.0f || (k.targetEnemy && !(e && awake(*e)));
    Vec2 next = toward(k.pos, k.target, kChargeSpeed * dt);
    bool wall = false;
    if (const auto hit = w.physics().raycast(k.pos, next, false, passes(w))) {
        next = k.pos + (next - k.pos) * *hit;
        wall = true;
    }
    k.pos = next;
    const Rect body = Rect::fromCenter(k.pos, {28.0f, 24.0f});
    const bool reached = len(k.target - k.pos) < 6.0f || (e && body.intersects(e->box));
    if (reached || wall) {
        DamageInfo dmg;
        dmg.amount = k.tune.power;
        dmg.type = DamageType::Impulse;
        dmg.source = k.prev;
        dmg.knockback = 260.0f;
        dmg.fromPlayer = true;
        const Rect blow = body.expanded(8.0f);
        const int hits = w.damageEnemies(blow, dmg);
        // The cracked rock and the cracked floors give way under it, as under the powers that break them.
        // (Those of a power Nova has not found stand: opens.)
        const bool broke = (opens(w, "impulse") && w.powerHit("impulse", blow)) | (opens(w, "ground_pound") && w.powerHit("ground_pound", blow));
        if (hits > 0 || broke) {
            did(k, k.pos);
            w.shakeAt(blow, 0.22f);
            w.playSound("sounds/pound_impact.wav", k.pos, 0.7f, 1.2f);
            done = true;
        } else if (wall && !reached) {
            done = true;  // the rock stopped it short of what it charged
        }
        // On its target and nothing gave (a creature no blow reaches for an instant, just struck by Nova): it keeps at
        // it while its charge lasts, without the noise of a blow.
    }
    if (done) {
        k.act = Worker::Act::Follow;
        k.cooldown = k.tune.period;
        k.targetEnemy = 0;
    }
}

void CompanionRoles::lure(Worker& k, GameWorld& w, float dt) {
    if (k.act == Worker::Act::Lure) {
        k.actLeft -= dt;
        k.pos = k.pos + (k.target - k.pos) * 0.12f;
        if (k.actLeft <= 0.0f || !w.decoyActive()) {  // its time is over, or an attack broke it
            k.act = Worker::Act::Follow;
            k.cooldown = k.tune.period;
        }
        return;
    }
    const Player& p = w.player();
    if (k.cooldown > 0.0f || w.decoyActive() || !p.alive()) return;
    const Enemy* e = nearestEnemy(w, p.center(), k.tune.reach);
    if (!e) return;
    // Past the enemy, on the side away from Nova, as far as the room lets it: the enemy turns its back on her.
    const float side = e->center().x >= p.center().x ? 1.0f : -1.0f;
    const Vec2 from = e->center();
    Vec2 at{from.x + side * kLureAway, from.y};
    if (const auto hit = w.physics().raycast(from, at)) at.x = from.x + side * std::max(0.0f, kLureAway * *hit - 18.0f);
    // No room past it (a wall right behind): the lure would stand on the creature and break at once. It keeps it.
    if (Rect::fromCenter(at, p.config().size).intersects(e->box.expanded(10.0f))) return;
    k.target = at;
    k.act = Worker::Act::Lure;
    k.actLeft = k.tune.lasting;
    w.setDecoy(at, k.tune.lasting, -side);
    did(k, at);
    w.playSound("sounds/shadow_step.wav", at, 0.8f);
}

void CompanionRoles::findSpots(GameWorld& w, const Layout& layout) {
    scouted_ = true;
    spots_.clear();
    // A hidden room's door: a secret wall (terrain one walks through) on the edge of a hidden room.
    for (const LevelObject& o : w.level().objects) {
        if (o.type != "solid" || !o.prop<bool>("secret", false)) continue;
        for (const Room& r : layout.rooms) {
            if (r.kind != "cachee" || !r.rect.expanded(4.0f).intersects(o.rect)) continue;
            spots_.push_back({o.rect.center(), Worker::Sense::HiddenRoom, r.id, {}});
            break;
        }
    }
    for (const auto& e : w.entities())
        if (e->type() == "power_gate") spots_.push_back({e->box.center(), Worker::Sense::Wall, {}, e->id()});
}

void CompanionRoles::scout(Worker& k, GameWorld& w, const Layout& layout, const std::set<std::string>& visited) {
    if (k.senseLeft > 0.0f || k.cooldown > 0.0f) return;
    const Vec2 c = w.player().center();
    // The room she stands in, read at this step (`visited` is written once an image, by the scene).
    const int here = layout.roomAt(c);
    const std::string* in = here >= 0 ? &layout.rooms[static_cast<size_t>(here)].id : nullptr;
    // A hidden room in reach comes before a wall to break, however near the wall (one she cannot break yet would hide
    // the room turn after turn); among the same kind, the nearest.
    const Spot* best = nullptr;
    float bestD = k.tune.reach;
    for (const Spot& s : spots_) {
        const float d = len(s.at - c);
        if (d >= k.tune.reach) continue;
        const bool room = s.kind == Worker::Sense::HiddenRoom;
        if (room) {
            if (visited.contains(s.room) || (in && *in == s.room)) continue;  // found already
        } else {
            const LevelEntity* e = w.entity(s.entity);
            if (!e || !standing(w, *e)) continue;  // broken already
        }
        const bool bestRoom = best && best->kind == Worker::Sense::HiddenRoom;
        if (best && (bestRoom != room ? bestRoom : d >= bestD)) continue;
        best = &s;
        bestD = d;
    }
    k.cooldown = k.tune.period;
    if (!best) {
        k.sense = Worker::Sense::Nothing;
        return;
    }
    // The same place again (a wall she cannot break yet): its rings and its arrow, in silence — said once, not every turn.
    const bool again = k.sense == best->kind && k.senseAt.x == best->at.x && k.senseAt.y == best->at.y;
    k.sense = best->kind;
    k.senseAt = best->at;
    k.senseLeft = k.tune.lasting;
    if (again) return;
    did(k, best->at);
    w.playSound("sounds/story_glow.wav", k.pos, 0.5f, 1.3f);
}

void CompanionRoles::seek(Worker& k, GameWorld& w, const Layout& layout) {
    k.pulled = 0;
    const Player& p = w.player();
    if (!p.alive()) return;
    const Vec2 c = p.center();
    const int room = layout.roomAt(c);
    for (auto& e : w.entities()) {
        if (e->type() != "shard" || !e->active || e->removed || !e->visible) continue;
        const Vec2 at = e->box.center();
        const float d = len(c - at);
        if (d >= k.tune.reach || d < 2.0f) continue;
        if (room >= 0 && layout.roomAt(at) != room) continue;  // never out of a room she has not entered
        if (!w.physics().lineOfSight(at, c)) continue;
        if (auto* shard = dynamic_cast<CollectibleEntity*>(e.get())) {
            shard->carryTo(toward(at, c, kPullSpeed * (1.0f / 120.0f)));
            ++k.pulled;
        }
    }
}

void CompanionRoles::step(GameWorld& w, const Layout& layout, const std::set<std::string>& visited, float dt) {
    if (workers_.empty()) return;
    if (w.time() == lastTime_) return;  // the world waited (a power to choose, a held start): so do they
    const bool first = lastTime_ < 0.0f;
    lastTime_ = w.time();
    if (!scouted_) findSpots(w, layout);
    // The slots a « Porteuse » lends (étape 2: never saved, said again at each visit, here in the simulation).
    if (w.outremonde && w.outremonde->bonusCases() != bagBonus()) w.outremonde->bonusCases(bagBonus());
    Player& p = w.player();
    // A film (the world is « Playing » under it): no act of a role — it neither strikes, parries nor heals; it follows.
    const bool playing = w.state() == WorldState::Playing && p.alive() && !w.cinematic().active();
    int index = 0;
    for (Worker& k : workers_) {
        if (first) {
            k.pos = p.center();
            k.prev = k.pos;
        }
        k.prev = k.pos;
        k.sinceAct += dt;
        if (k.act == Worker::Act::Follow) follow(k, index, p, w);
        ++index;
        if (first) k.prev = k.pos;
        if (k.senseLeft > 0.0f) k.senseLeft -= dt;
        if (!playing) {
            // Nova fell, the visit ends, a film plays: nothing new begins, what was begun stops.
            if (k.act != Worker::Act::Follow) {
                k.act = Worker::Act::Follow;
                k.cooldown = k.tune.period;
            }
            k.pulled = 0;
            continue;
        }
        if (k.cooldown > 0.0f && k.act == Worker::Act::Follow) k.cooldown = std::max(0.0f, k.cooldown - dt);
        switch (k.role) {
            case Role::Soigneur: heal(k, w); break;
            case Role::Attaquant: spit(k, w); break;
            case Role::Lourd: charge(k, w, dt); break;
            case Role::Leurre: lure(k, w, dt); break;
            case Role::Eclaireur: scout(k, w, layout, visited); break;
            case Role::Chercheuse: seek(k, w, layout); break;
            case Role::Gardien:   // asked by the blows themselves (guard)
            case Role::Porteuse:  // read by the bag (bagBonus)
            case Role::Copieur:
            case Role::None: break;
        }
    }
    stepEmbers(w, dt);
}

uint64_t CompanionRoles::digest() const {
    uint64_t h = 1469598103934665603ull;
    for (const Worker& k : workers_) {
        fold(h, static_cast<uint64_t>(k.role));
        fold(h, static_cast<uint64_t>(k.act));
        fold(h, static_cast<uint64_t>(k.acts));
        fold(h, static_cast<uint64_t>(k.targetEnemy));
        fold(h, k.pos.x);
        fold(h, k.pos.y);
        fold(h, k.cooldown);
        fold(h, k.actLeft);
        fold(h, k.senseLeft);
    }
    for (const Ember& m : embers_) {
        fold(h, m.pos.x);
        fold(h, m.pos.y);
        fold(h, m.life);
    }
    return h;
}

}  // namespace cosmic::outremonde
