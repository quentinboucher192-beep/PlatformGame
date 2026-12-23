#pragma once

// L'Outremonde, étape 5 (docs/OUTREMONDE.md, « Compagnons ») : the companions of the game take a role in the hidden world.
// The one that follows Nova acts in the world — it heals, parries, spits embers, charges, lures, scouts, draws the shards.
// Its rules run at the fixed step, after the world's own (GameScene: stepWorld, then CompanionRoles::step), and read only
// the world and their own state: the same visit with the same inputs plays the same. Nothing of it exists outside the
// Outremonde (a campaign level, a raid, their replays and their digests never see it).

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "engine/core/Math.h"

namespace cosmic {
class GameWorld;
class Player;
struct DamageInfo;
}  // namespace cosmic

namespace cosmic::outremonde {

struct Layout;

enum class Role : uint8_t { None, Eclaireur, Soigneur, Attaquant, Gardien, Porteuse, Chercheuse, Lourd, Leurre, Copieur };

struct RoleInfo {
    const char* species;  // CompanionSpecies::id
    Role role;
    const char* id;       // its icon's clip (animations/outremonde_compagnons.json: « role_<id> »)
    const char* name;     // French (i18n)
    const char* text;     // French (i18n): what it does there, as the game plays it today
    bool inService;       // it acts in the world today (the Mirage waits for the second nest)
};
const std::vector<RoleInfo>& roles();
/// The role of a kind of companion (null: unknown).
const RoleInfo* roleOf(const std::string& species);
const RoleInfo* roleInfo(Role r);
/// A collar can teach this role to another kind: one in service, but neither the « Porteuse »'s (her slots are her
/// bag's) nor the copy's.
bool collarTeaches(const RoleInfo& r);

// ---------------------------------------------------------------------------------------------- levels of a role
/// A role has levels 1 to 10; each treat (« friandise stellaire ») eaten counts for one, and the level n + 1 asks 2 n more
/// treats than the level n (2, 4, 6… : 90 in all for the level 10).
inline constexpr int kMaxRoleLevel = 10;
/// Treats eaten in all to reach `level` (1: 0).
int treatsFor(int level);
int roleLevelOf(int treats);

/// The key « companions » of the Outremonde's save: the treats each companion ate there.
struct CompanionsSave {
    std::map<std::string, int> treats;  // CompanionSpecies::id → treats eaten
    /// The companions that wear a collar (« colliers »: CompanionSpecies::id), theirs for good: only they change role.
    std::set<std::string> collars;
    /// The role the one that wears a collar plays now (« roles »: CompanionSpecies::id → RoleInfo::id); none: its own.
    std::map<std::string, std::string> learned;

    /// The role `species` plays: the one its collar gave it, else its own (None: a kind the game does not know).
    Role worn(const std::string& species) const;

    int level(const std::string& species) const;
    int treatsOf(const std::string& species) const;
    /// Treats still wanted by `species` before its next level (0: at the last level).
    int treatsToNext(const std::string& species) const;
    /// Gives `n` treats to `species`: how many it ate (none past the last level, none to a kind without a role).
    int feed(const std::string& species, int n);
    Json toJson() const;
    /// A damaged or hostile value gives what can be read of it.
    static CompanionsSave fromJson(const Json& j);
    bool operator==(const CompanionsSave&) const = default;
};

/// What a role does at a level: `strength` 1, or 0.5 for the copy a Mirage makes (half as often, half as far).
struct Tuning {
    float period = 0.0f;   // seconds between two acts (0: always at work)
    float reach = 0.0f;    // pixels
    float power = 0.0f;    // hearts given back, damage dealt, slots added
    float lasting = 0.0f;  // seconds an act lasts
};
Tuning tuningOf(Role r, int level, float strength = 1.0f);

// ---------------------------------------------------------------------------------------------- at work in the world
/// An ember spat by an « Attaquant » (the role's own shots: the world's projectiles keep their sheet and their rules).
struct Ember {
    Vec2 pos, prev, vel;
    float life = 0.0f;
    float damage = 1.0f;
};

/// Where an ember died (display).
struct EmberHit {
    Vec2 at;
    float age = 0.0f;
};

/// One companion at work.
struct Worker {
    enum class Act : uint8_t { Follow, Charge, Lure };
    std::string species;   // the companion itself
    Role role = Role::None;  // what it does (a Mirage: the role it copies)
    int level = 1;
    float strength = 1.0f;
    Tuning tune;
    Vec2 pos, prev;        // world pixels, its centre
    float cooldown = 0.0f;  // seconds before its next act (0: ready)
    Act act = Act::Follow;
    float actLeft = 0.0f;  // seconds left of the charge or of the lure
    Vec2 target;           // the charge's aim, the lure's place
    uint32_t targetEnemy = 0;  // Enemy::uid of the enemy charged (0: a cracked block)
    // What it did last, for the display (never read by a rule).
    int acts = 0;          // acts done in all
    float sinceAct = 1000.0f;
    Vec2 actAt;
    // The scout: what it senses now.
    enum class Sense : uint8_t { Nothing, HiddenRoom, Wall };
    Sense sense = Sense::Nothing;
    Vec2 senseAt;
    float senseLeft = 0.0f;
    int pulled = 0;        // the seeker: shards it draws at this step

    bool timed() const { return tune.period > 0.0f; }
    bool ready() const { return cooldown <= 0.0f && act == Act::Follow; }
    /// 0 just after an act .. 1 ready.
    float charge() const { return tune.period > 0.0f ? std::clamp(1.0f - cooldown / tune.period, 0.0f, 1.0f) : 1.0f; }
};

class CompanionRoles {
public:
    /// The companions of this visit: `first` follows Nova (its level 1..kMaxRoleLevel), `second` too once the second
    /// nest is found ("" : none). A kind without a role in service follows without acting.
    void start(const std::string& first, int firstLevel, const std::string& second = {}, int secondLevel = 1);
    /// The roles the collars gave (CompanionsSave::learned, read before start and after each change): kept over start().
    void wear(const CompanionsSave& save);
    /// The player's hatched companions, as the visit began (a condition of its start, like the companion along): the
    /// only ones an order may call. In the order of roles().
    void kennel(std::vector<std::string> hatched) { hatched_ = std::move(hatched); }
    const std::vector<std::string>& hatched() const { return hatched_; }
    bool isHatched(const std::string& species) const { return std::find(hatched_.begin(), hatched_.end(), species) != hatched_.end(); }
    /// Another companion takes the place of the one along (the niche, the whistle), or comes when none was: it
    /// arrives beside Nova and waits a whole turn before its first act (no heart nor parry won by changing back and
    /// forth). False: unknown kind, or the one already along.
    bool swap(GameWorld& w, const std::string& species, int level);
    /// The companion along changes role (a collar at the niche, wear() called first): it waits a whole turn.
    void reworn(GameWorld& w);
    /// `species` ate a treat during the visit: its role works at `level` from now on (its copy too). Its wait is kept.
    void setLevel(const std::string& species, int level);
    void clear() { workers_.clear(); embers_.clear(); hits_.clear(); spots_.clear(); scouted_ = false; }  // (the kennel and the collars stay)
    bool active() const { return !workers_.empty(); }
    /// One fixed step, after the world's: only when the world's time moved (a power offer waiting, a held start: nothing).
    /// The world's time goes on during the stop of an impact (GameWorld::hitStop): so do the companions, those 8 steps.
    void step(GameWorld& w, const Layout& layout, const std::set<std::string>& visited, float dt);
    /// Player::hurt (GameWorld::blowGuard): a blow that would land on `p`. True: parried.
    bool guard(GameWorld& w, Player& p, const DamageInfo& d);
    /// What the bag gains from the companions at work (« Porteuse »: +6 slots, +3 for its copy).
    int bagBonus() const;

    const std::vector<Worker>& workers() const { return workers_; }
    const std::vector<Ember>& embers() const { return embers_; }
    const std::vector<EmberHit>& emberHits() const { return hits_; }
    /// Everything a rule reads, folded (two visits that compare equal at every step played the same).
    uint64_t digest() const;

    /// Where a scout can lead: the hidden rooms' doors and the walls a power breaks.
    struct Spot {
        Vec2 at;
        Worker::Sense kind = Worker::Sense::Nothing;
        std::string room;    // a hidden room's door: that room
        std::string entity;  // a wall: its object
    };
    const std::vector<Spot>& spots() const { return spots_; }

private:
    void follow(Worker& k, int index, const Player& p, const GameWorld& w);
    void heal(Worker& k, GameWorld& w);
    void spit(Worker& k, GameWorld& w);
    void charge(Worker& k, GameWorld& w, float dt);
    void lure(Worker& k, GameWorld& w, float dt);
    void scout(Worker& k, GameWorld& w, const Layout& layout, const std::set<std::string>& visited);
    void seek(Worker& k, GameWorld& w, const Layout& layout);
    void stepEmbers(GameWorld& w, float dt);
    void findSpots(GameWorld& w, const Layout& layout);
    static void did(Worker& k, Vec2 at);
    Worker make(const RoleInfo& self, int level, const RoleInfo* other, int otherLevel) const;

    std::vector<Worker> workers_;
    std::vector<Ember> embers_;
    std::vector<EmberHit> hits_;
    std::vector<Spot> spots_;
    std::vector<std::string> hatched_;
    std::map<std::string, Role> worn_;
    bool scouted_ = false;
    float lastTime_ = -1.0f;
};

}  // namespace cosmic::outremonde
