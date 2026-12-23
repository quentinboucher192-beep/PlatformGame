// L'Outremonde, étape 5 (docs/OUTREMONDE.md, « Compagnons »): the roles of the companions in the hidden world — what each
// does, how often at which level, what the save keeps of the treats, and that nothing of it exists anywhere else.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

#include "engine/core/I18n.h"
#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/companion/Companion.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/outremonde/Compagnons.h"
#include "game/outremonde/Commande.h"
#include "game/outremonde/Formes.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "tests/TestFramework.h"
#include "ui/screens/OutremondeCompagnons.h"

using namespace cosmic;
using outremonde::CompanionRoles;
using outremonde::CompanionsSave;
using outremonde::Layout;
using outremonde::Role;
using outremonde::Save;
using outremonde::Worker;

namespace {
constexpr float kDt = 1.0f / 120.0f;

ContentDatabase& content() {
    static ContentDatabase c;
    static bool loaded = false;
    if (!loaded) {
        c.reload();
        loaded = true;
    }
    return c;
}

LevelObject obj(const char* id, const char* type, Rect r, Json props = Json::object()) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = "gameplay";
    o.rect = r;
    o.props = std::move(props);
    return o;
}

/// A flat room 1600 × 600: a floor at y 400, Nova standing at x 200.
LevelData room() {
    LevelData l = LevelData::makeEmpty("test_om_compagnons", "Test", "sylvanox");
    l.bounds = {0, 0, 1600, 600};
    l.objects.push_back(obj("sol", "solid", {0, 400, 1600, 200}));
    l.objects.push_back(obj("depart", "player_start", {188, 352, 24, 48}));
    return l;
}

/// A world of the Outremonde as the scene runs it: the world's step, then the companions'.
struct Services {
    ResourceManager res;
    AudioSystem audio;
    Services() { res.init(nullptr, &audio); }
};

struct Visit : Services {
    GameWorld w;
    CompanionRoles roles;
    Layout layout;
    std::set<std::string> visited;

    explicit Visit(const LevelData& level, const std::string& first, int level1 = 1, const std::string& second = {}, int level2 = 1)
        : w(WorldServices{res, audio, content(), nullptr, 0.0f, 1.0f}, WorldMode::Play) {
        w.setKeysPerSlot(true);
        w.setTraining(true);
        const bool ok = w.load(level);
        CHECK(ok);
        w.seedGameplay(levelSeed(level.id));
        layout = Layout::of(level);
        roles.start(first, level1, second, level2);
        w.blowGuard = [this](Player& p, const DamageInfo& d) { return roles.guard(w, p, d); };
        w.startAt({200.0f, 400.0f});
    }
    void step(int n = 1, InputFrame f = {}) {
        for (int i = 0; i < n; ++i) {
            stepWorld(w, f, kDt);
            roles.step(w, layout, visited, kDt);
        }
    }
    void seconds(float s) { step(static_cast<int>(std::lround(s * 120.0f))); }
    const Worker& first() const { return roles.workers().front(); }
};

DamageInfo blow(Vec2 from, DamageType type = DamageType::Contact) {
    DamageInfo d;
    d.amount = 1.0f;
    d.type = type;
    d.source = from;
    return d;
}
}  // namespace

TEST_CASE("outremonde compagnons: nine roles, one per companion of the game") {
    CHECK(outremonde::roles().size() == Companion::allSpecies().size());
    std::set<Role> seen;
    for (const CompanionSpecies& s : Companion::allSpecies()) {
        const outremonde::RoleInfo* r = outremonde::roleOf(s.id);
        CHECK(r != nullptr);
        if (!r) continue;
        CHECK(seen.insert(r->role).second);  // each its own
        CHECK(r->role != Role::None);
        CHECK(std::string(r->name).size() > 3 && std::string(r->text).size() > 10);
        CHECK(outremonde::roleInfo(r->role) == r);
    }
    CHECK(outremonde::roleOf("personne") == nullptr);
    // What waits for other steps of the Outremonde says so (never shown at work).
    CHECK(!outremonde::roleOf("mirage")->inService);
    for (const char* id : {"lumi", "sylvanox", "pyralis", "glacior", "aethra", "noyau", "drakonys", "confins"}) CHECK(outremonde::roleOf(id)->inService);
}

TEST_CASE("outremonde compagnons: the levels of a role — treats per level, stronger and more often") {
    CHECK(outremonde::treatsFor(1) == 0);
    CHECK(outremonde::treatsFor(2) == 2);
    CHECK(outremonde::treatsFor(3) == 6);
    CHECK(outremonde::treatsFor(10) == 90);
    CHECK(outremonde::treatsFor(99) == 90);
    int last = 1;
    for (int t = 0; t <= 120; ++t) {
        const int level = outremonde::roleLevelOf(t);
        CHECK(level >= last && level <= outremonde::kMaxRoleLevel);
        CHECK(outremonde::treatsFor(level) <= t);
        last = level;
    }
    CHECK(outremonde::roleLevelOf(1) == 1 && outremonde::roleLevelOf(2) == 2 && outremonde::roleLevelOf(89) == 9 && outremonde::roleLevelOf(90) == 10);
    // What the player was promised: 60 s then 40 s, 20 s then 12 s.
    CHECK_NEAR(outremonde::tuningOf(Role::Soigneur, 1).period, 60.0f, 0.001f);
    CHECK_NEAR(outremonde::tuningOf(Role::Soigneur, 10).period, 40.0f, 0.001f);
    CHECK_NEAR(outremonde::tuningOf(Role::Gardien, 1).period, 20.0f, 0.001f);
    CHECK_NEAR(outremonde::tuningOf(Role::Gardien, 10).period, 12.0f, 0.001f);
    CHECK_NEAR(outremonde::tuningOf(Role::Porteuse, 1).power, 6.0f, 0.001f);
    // Each level is at least as good as the one before, for every role; the copy does half.
    for (const outremonde::RoleInfo& r : outremonde::roles())
        for (int level = 2; level <= outremonde::kMaxRoleLevel; ++level) {
            const outremonde::Tuning a = outremonde::tuningOf(r.role, level - 1), b = outremonde::tuningOf(r.role, level);
            CHECK(b.period <= a.period && b.reach >= a.reach && b.power >= a.power && b.lasting >= a.lasting);
            const outremonde::Tuning half = outremonde::tuningOf(r.role, level, 0.5f);
            CHECK(half.period >= b.period && half.reach <= b.reach && half.power <= b.power);
        }
    CHECK_NEAR(outremonde::tuningOf(Role::Soigneur, 1, 0.5f).period, 120.0f, 0.001f);
    CHECK_NEAR(outremonde::tuningOf(Role::Porteuse, 1, 0.5f).power, 3.0f, 0.001f);
}

TEST_CASE("outremonde compagnons: the save keeps the treats, an older or damaged save starts from nothing") {
    CompanionsSave c;
    CHECK(c.level("sylvanox") == 1 && c.treatsToNext("sylvanox") == 2);
    CHECK(c.feed("sylvanox", 1) == 1);
    CHECK(c.level("sylvanox") == 1 && c.treatsToNext("sylvanox") == 1);
    CHECK(c.feed("sylvanox", 5) == 5);
    CHECK(c.level("sylvanox") == 3 && c.treatsToNext("sylvanox") == 6);
    CHECK(c.feed("personne", 3) == 0);  // a kind the game does not have
    CHECK(c.feed("lumi", 0) == 0 && c.feed("lumi", -4) == 0);
    CHECK(c.feed("glacior", 500) == 90);  // no more than the last level asks
    CHECK(c.level("glacior") == outremonde::kMaxRoleLevel && c.treatsToNext("glacior") == 0);
    CHECK(c.feed("glacior", 1) == 0);
    CHECK(c.level("lumi") == 1);  // each its own
    // Through the Outremonde's save, as a file's text.
    Save s;
    s.visited = {"seuil"};
    s.companions = c;
    const Save b = Save::fromJson(Json::parse(s.toJson().dump()));
    CHECK(b.companions == c);
    CHECK(b.visited == s.visited);
    // A save of the step before (no key): the start, and the rest of it is read as before.
    Json old = s.toJson();
    old.erase("companions");
    const Save o = Save::fromJson(old);
    CHECK(o.companions.treats.empty() && o.companions.level("sylvanox") == 1);
    CHECK(o.visited == s.visited);
    // Damaged or hostile: what can be read, bounded.
    CHECK(CompanionsSave::fromJson(Json(3)).treats.empty());
    CHECK(CompanionsSave::fromJson(Json{{"treats", Json::array({1, 2})}}).treats.empty());
    const CompanionsSave d = CompanionsSave::fromJson(Json{{"treats", {{"sylvanox", 4}, {"personne", 9}, {"lumi", -3}, {"glacior", "x"}, {"pyralis", 2000000000}, {"noyau", 1.5}}}});
    CHECK(d.treatsOf("sylvanox") == 4);
    CHECK(d.treats.size() == 2);
    CHECK(d.treatsOf("pyralis") == 90 && d.level("pyralis") == outremonde::kMaxRoleLevel);
}

TEST_CASE("outremonde compagnons: Mousse gives a heart back every 60 s, never past the full health") {
    Visit v(room(), "sylvanox");
    v.step(10);
    Player& p = v.w.player();
    CHECK(v.first().role == Role::Soigneur);
    const int full = p.maxHealth();
    p.health = full - 2;
    v.seconds(59.0f);
    CHECK(p.health == full - 2);  // not before its time
    v.seconds(1.5f);
    CHECK(p.health == full - 1);
    CHECK(v.first().acts == 1);
    v.seconds(59.0f);
    CHECK(p.health == full - 1);
    v.seconds(1.5f);
    CHECK(p.health == full);
    // Full: it keeps its heart for the next blow, then gives it at once.
    v.seconds(61.0f);
    CHECK(p.health == full && v.first().ready());
    p.health = full - 1;
    v.step(2);
    CHECK(p.health == full);
    CHECK(!v.first().ready());
    // At the last level, every 40 s.
    Visit best(room(), "sylvanox", outremonde::kMaxRoleLevel);
    best.step(10);
    best.w.player().health = 1;
    best.seconds(39.0f);
    CHECK(best.w.player().health == 1);
    best.seconds(1.5f);
    CHECK(best.w.player().health == 2);
}

TEST_CASE("outremonde compagnons: Frimas parries one blow every 20 s, not the traps") {
    Visit v(room(), "glacior");
    v.step(240);  // her arrival over: a blow can reach her
    Player& p = v.w.player();
    const int full = p.health;
    CHECK(v.first().role == Role::Gardien && v.first().ready());
    CHECK(!v.w.damagePlayer(blow(p.center() + Vec2{40, 0})));  // parried
    CHECK(p.health == full && p.alive());
    CHECK(v.first().acts == 1 && !v.first().ready());
    v.seconds(1.5f);  // past the moment nothing reaches her
    CHECK(v.w.damagePlayer(blow(p.center() + Vec2{40, 0})));  // the next one lands
    CHECK(p.health == full - 1);
    v.seconds(17.0f);
    CHECK(!v.first().ready());
    v.seconds(2.0f);
    CHECK(v.first().ready());
    // A trap is not a blow: it hurts, and the parry is kept.
    CHECK(v.w.damagePlayer(blow(p.center(), DamageType::Hazard)));
    CHECK(p.health == full - 2);
    CHECK(v.first().ready());
    // A blow that would kill is parried like any other.
    v.seconds(2.0f);
    p.health = 1;
    CHECK(!v.w.damagePlayer(blow(p.center() + Vec2{-40, 0})));
    CHECK(p.alive() && p.health == 1);
    // Without a guardian (another companion, or none): every blow lands.
    Visit other(room(), "sylvanox");
    other.step(240);
    CHECK(other.w.damagePlayer(blow(other.w.player().center() + Vec2{40, 0})));
    Visit none(room(), "");
    none.step(240);
    CHECK(!none.roles.active());
    CHECK(none.w.damagePlayer(blow(none.w.player().center() + Vec2{40, 0})));
}

TEST_CASE("outremonde compagnons: Braise spits embers at the nearest enemy it sees") {
    LevelData l = room();
    l.objects.push_back(obj("e", "enemy", {330, 368, 32, 32}, Json{{"enemy", "gloop"}}));
    Visit v(l, "pyralis");
    v.step(5);
    CHECK(v.w.enemies().size() == 1);
    if (v.w.enemies().empty()) return;
    const float before = v.w.enemies().front()->hp();
    bool flew = false;
    for (int i = 0; i < 120 * 12 && v.w.enemies().front()->alive(); ++i) {
        v.step();
        flew = flew || !v.roles.embers().empty();
    }
    CHECK(flew);
    CHECK(v.first().acts >= 1);
    CHECK(!v.w.enemies().front()->alive() || v.w.enemies().front()->hp() < before);
    // Nothing in reach, or a wall in between: no ember.
    LevelData away = room();
    away.objects.push_back(obj("e", "enemy", {1200, 368, 32, 32}, Json{{"enemy", "gloop"}, {"patrol", 0}}));
    Visit w2(away, "pyralis");
    w2.seconds(6.0f);
    CHECK(w2.first().acts == 0 && w2.roles.embers().empty());
    LevelData walled = room();
    walled.objects.push_back(obj("mur", "solid", {260, 0, 32, 400}));
    walled.objects.push_back(obj("e", "enemy", {330, 368, 32, 32}, Json{{"enemy", "gloop"}, {"patrol", 0}}));
    Visit w3(walled, "pyralis");
    w3.seconds(6.0f);
    CHECK(w3.first().acts == 0);
}

TEST_CASE("outremonde compagnons: Drakko charges the enemies and breaks the cracked blocks") {
    LevelData l = room();
    l.objects.push_back(obj("e", "enemy", {330, 368, 32, 32}, Json{{"enemy", "gloop"}}));
    Visit v(l, "drakonys");
    v.step(5);
    CHECK(v.w.enemies().size() == 1);
    if (v.w.enemies().empty()) return;
    const float before = v.w.enemies().front()->hp();
    bool charged = false;
    for (int i = 0; i < 120 * 6; ++i) {
        v.step();
        charged = charged || v.first().act == Worker::Act::Charge;
    }
    CHECK(charged);
    CHECK(v.first().acts >= 1);
    CHECK(!v.w.enemies().front()->alive() || v.w.enemies().front()->hp() < before);
    CHECK(v.first().act == Worker::Act::Follow || v.first().act == Worker::Act::Charge);
    // A block of cracked rock in its reach: it gives way; a wall of crystal (the Dash's) does not.
    LevelData b = room();
    b.objects.push_back(obj("roche", "power_gate", {320, 336, 32, 64}, Json{{"power", "impulse"}}));
    b.objects.push_back(obj("cristal", "power_gate", {120, 336, 32, 64}, Json{{"power", "dash"}}));
    Visit g(b, "drakonys");
    g.step(5);
    const Rect rock{330, 360, 12, 12}, crystal{130, 360, 12, 12};
    CHECK(g.w.physics().overlapsSolid(rock) && g.w.physics().overlapsSolid(crystal));
    g.seconds(5.0f);
    CHECK(!g.w.physics().overlapsSolid(rock));
    CHECK(g.w.physics().overlapsSolid(crystal));
    CHECK(g.first().acts == 1);
    g.seconds(12.0f);
    CHECK(g.first().acts == 1);  // nothing left to charge
}

TEST_CASE("outremonde compagnons: Ombre draws the enemies away from Nova for a few seconds") {
    LevelData l = room();
    l.objects.push_back(obj("e", "enemy", {330, 368, 32, 32}, Json{{"enemy", "gloop"}, {"patrol", 0}}));
    Visit v(l, "confins");
    v.step(4);
    CHECK(v.w.enemies().size() == 1);
    if (v.w.enemies().empty()) return;
    const Vec2 nova = v.w.player().center();
    CHECK(v.w.decoyActive());  // ready on arrival: an enemy near her
    CHECK(v.first().act == Worker::Act::Lure);
    CHECK(v.w.decoyPos().x > v.w.enemies().front()->center().x);  // past the enemy, away from her
    CHECK(std::abs(v.w.enemyAim().x - nova.x) > 100.0f);
    v.seconds(outremonde::tuningOf(Role::Leurre, 1).lasting + 0.5f);
    CHECK(!v.w.decoyActive());
    CHECK(v.first().act == Worker::Act::Follow && !v.first().ready());
    CHECK(v.first().acts == 1);
    // No enemy near: it keeps its lure.
    Visit calm(room(), "confins");
    calm.seconds(3.0f);
    CHECK(!calm.w.decoyActive() && calm.first().ready());
}

TEST_CASE("outremonde compagnons: none gives a mimic away — it waits until the Perlaguet has shown itself") {
    for (const char* species : {"pyralis", "drakonys", "confins"}) {  // Braise, Drakko, Ombre: those that seek an enemy
        LevelData l = room();
        l.objects.push_back(obj("e", "enemy", {330, 368, 32, 32}, Json{{"enemy", "perlaguet"}, {"patrol", 0}}));
        Visit v(l, species);
        v.seconds(6.0f);
        CHECK(v.w.enemies().size() == 1);
        if (v.w.enemies().empty()) return;
        Enemy& e = *v.w.enemies().front();
        CHECK(e.alive() && e.disguised() && e.hp() == e.maxHp());
        CHECK(v.first().acts == 0 && v.roles.embers().empty() && !v.w.decoyActive());
        v.w.player().box.x = e.box.x - 50.0f;  // near enough: it opens
        v.seconds(1.0f);
        CHECK(!e.disguised());
        CHECK(v.first().acts >= 1);
    }
}

TEST_CASE("outremonde compagnons: Pépite draws the shards of the room to Nova") {
    LevelData l = room();
    l.objects.push_back(obj("pres", "shard", {250, 340, 16, 16}));
    l.objects.push_back(obj("loin", "shard", {900, 340, 16, 16}));
    l.objects.push_back(obj("mur", "solid", {150, 0, 16, 400}));
    l.objects.push_back(obj("derriere", "shard", {120, 360, 16, 16}));  // behind a wall
    Visit v(l, "noyau");
    v.step(3);
    CHECK(v.first().role == Role::Chercheuse);
    CHECK(v.w.stats().shards == 0);
    v.seconds(2.0f);
    CHECK(v.w.stats().shards == 1);  // the near one came to her
    LevelEntity* distant = v.w.entity("loin");
    LevelEntity* behind = v.w.entity("derriere");
    CHECK(distant && std::abs(distant->box.center().x - 908.0f) < 1.0f);
    CHECK(behind && std::abs(behind->box.center().x - 128.0f) < 1.0f);
    // Without her, the shard stays where it is.
    Visit none(l, "sylvanox");
    none.seconds(2.0f);
    CHECK(none.w.stats().shards == 0);
}

TEST_CASE("outremonde compagnons: Lumi senses the hidden rooms not entered yet and the walls still standing") {
    LevelData l = room();
    l.metadata["outremonde"] = {{"regions", Json::array()},
                                {"rooms", Json::array({Json{{"id", "a"}, {"region", "r"}, {"kind", "salle"}, {"rect", {0, 0, 800, 600}}},
                                                       Json{{"id", "c"}, {"region", "r"}, {"kind", "cachee"}, {"rect", {800, 0, 800, 600}}}})}};
    l.objects.push_back(obj("faux", "solid", {800, 336, 32, 64}, Json{{"secret", true}, {"collision", false}}));
    l.objects.push_back(obj("cristal", "power_gate", {40, 336, 32, 64}, Json{{"power", "dash"}}));
    Visit v(l, "lumi");
    v.step(3);
    CHECK(v.roles.spots().size() == 2);
    v.seconds(2.0f);
    // The hidden room's door first, though the wall of crystal is nearer: a wall she cannot break yet never hides it.
    CHECK(v.first().sense == Worker::Sense::HiddenRoom);
    CHECK(v.first().senseLeft > 0.0f);
    CHECK(std::abs(v.first().senseAt.x - 816.0f) < 1.0f);
    // Once entered, the wall; once broken, nothing.
    v.visited.insert("c");
    v.seconds(12.0f);
    CHECK(v.first().sense == Worker::Sense::Wall);
    CHECK(std::abs(v.first().senseAt.x - 56.0f) < 1.0f);
    v.w.powerHit("dash", {40, 336, 32, 64});
    v.seconds(12.0f);
    CHECK(v.first().sense == Worker::Sense::Nothing && v.first().senseLeft <= 0.0f);
    // The hidden room she stands in is found, whatever the scene wrote yet of the rooms visited (once an image).
    Visit in(l, "lumi");
    in.w.powerHit("dash", {40, 336, 32, 64});
    in.w.player().teleportTo({1000.0f, 400.0f});
    in.seconds(12.0f);
    CHECK(in.visited.empty());
    CHECK(in.first().sense == Worker::Sense::Nothing && in.first().acts == 0);
}

TEST_CASE("outremonde compagnons: a second companion and the Mirage's copy (kept for the second nest)") {
    // Two companions: each its role.
    Visit two(room(), "sylvanox", 4, "glacior", 7);
    two.step(240);
    CHECK(two.roles.workers().size() == 2);
    CHECK(two.roles.workers()[0].role == Role::Soigneur && two.roles.workers()[0].level == 4);
    CHECK(two.roles.workers()[1].role == Role::Gardien && two.roles.workers()[1].level == 7);
    CHECK(!two.w.damagePlayer(blow(two.w.player().center() + Vec2{40, 0})));
    // The Mirage copies the other one, at its level, half as often.
    Visit copy(room(), "glacior", 1, "mirage", 5);
    copy.step(240);
    CHECK(copy.roles.workers().size() == 2);
    const Worker& m = copy.roles.workers()[1];
    CHECK(m.species == "mirage" && m.role == Role::Gardien && m.level == 1);
    CHECK_NEAR(m.tune.period, 40.0f, 0.001f);
    Player& p = copy.w.player();
    const int full = p.health;
    CHECK(!copy.w.damagePlayer(blow(p.center() + Vec2{40, 0})));  // Frimas
    copy.seconds(1.5f);
    CHECK(!copy.w.damagePlayer(blow(p.center() + Vec2{40, 0})));  // its copy
    copy.seconds(1.5f);
    CHECK(copy.w.damagePlayer(blow(p.center() + Vec2{40, 0})));
    CHECK(p.health == full - 1);
    // Alone, it copies nothing; twice the same companion is one companion.
    Visit alone(room(), "mirage");
    alone.step(5);
    CHECK(alone.roles.workers().size() == 1 && alone.first().role == Role::None);
    Visit twice(room(), "lumi", 1, "lumi", 1);
    CHECK(twice.roles.workers().size() == 1);
    // Ondine carries more: 6 slots, 3 for her copy (read by the bag when it comes).
    Visit bag(room(), "aethra", 1, "mirage", 1);
    CHECK(bag.roles.bagBonus() == 9);
    Visit nobag(room(), "lumi");
    CHECK(nobag.roles.bagBonus() == 0);
}

TEST_CASE("outremonde compagnons: the same visit with the same inputs plays the same") {
    LevelData l = room();
    l.objects.push_back(obj("e", "enemy", {420, 368, 32, 32}, Json{{"enemy", "gloop"}}));
    l.objects.push_back(obj("e2", "enemy", {700, 368, 32, 32}, Json{{"enemy", "gloop"}}));
    l.objects.push_back(obj("s", "shard", {260, 340, 16, 16}));
    for (const char* who : {"pyralis", "drakonys", "confins", "noyau", "sylvanox", "glacior", "lumi"}) {
        uint64_t digests[2] = {0, 0}, worlds[2] = {0, 0};
        for (int run = 0; run < 2; ++run) {
            Visit v(l, who, 3);
            for (int i = 0; i < 120 * 8; ++i) {
                InputFrame f;
                if (i > 60 && (i / 90) % 2 == 0) f.moveX = 127, f.held = 1u << static_cast<int>(Action::MoveRight);
                if (i % 200 == 150) f.pressed = f.held |= 1u << static_cast<int>(Action::Jump);
                v.step(1, f);
                digests[run] = digests[run] * 31 + v.roles.digest();
            }
            worlds[run] = simulationStateHash(v.w);
        }
        CHECK(digests[0] == digests[1]);
        CHECK(worlds[0] == worlds[1]);
    }
}

TEST_CASE("outremonde compagnons: nothing of it outside the Outremonde — a world without companions plays as before") {
    LevelData l = room();
    l.objects.push_back(obj("e", "enemy", {420, 368, 32, 32}, Json{{"enemy", "gloop"}}));
    uint64_t with = 0, without = 0;
    for (int run = 0; run < 2; ++run) {
        Visit v(l, run == 0 ? "" : "personne");
        CHECK(!v.roles.active());
        if (run == 0) v.w.blowGuard = nullptr;  // as any level of the campaign
        for (int i = 0; i < 600; ++i) {
            InputFrame f;
            f.moveX = 127;
            f.held = 1u << static_cast<int>(Action::MoveRight);
            v.step(1, f);
        }
        (run == 0 ? without : with) = simulationStateHash(v.w);
    }
    CHECK(with == without);
}

TEST_CASE("outremonde compagnons: a treat of the bag, used through the inputs, feeds the companion along") {
    using outremonde::Commande;
    Visit v(room(), "mousse");
    auto partie = std::make_shared<outremonde::Partie>();
    const outremonde::Catalogue& cat = partie->catalogue();
    const outremonde::Objet* treat = cat.objet("friandise");
    CHECK(treat != nullptr);
    if (!treat) return;
    CHECK(treat->pret);
    CHECK(treat->usage == "friandise");
    v.w.outremonde = partie;
    partie->demarrer(v.w, 0);
    CHECK(partie->etat.sac.ajouter(cat, "friandise", 7) == 0);
    int slot = -1;
    for (int i = 0; i < partie->etat.sac.taille(); ++i)
        if (partie->etat.sac.cases[static_cast<size_t>(i)].id == "friandise") slot = i;
    CHECK(slot >= 0);
    InputFrame use;
    use.command = Commande::utiliser(outremonde::kSac, slot).pack();

    // Nobody to eat it (no scene, no companion): the treat stays in the bag.
    v.step(1, use);
    CHECK(partie->etat.sac.compte("friandise") == 7);

    Save save;
    Companion c;
    c.species = "sylvanox";
    OutremondeCompanions oc;
    oc.start(v.w, c, true, save);
    CHECK(oc.active());
    CHECK(oc.roles().workers().front().level == 1);
    const float period1 = oc.roles().workers().front().tune.period;
    // One treat: eaten, not yet a level (the level 2 asks two).
    v.step(1, use);
    CHECK(partie->etat.sac.compte("friandise") == 6);
    CHECK(save.companions.treatsOf("sylvanox") == 1);
    CHECK(save.companions.level("sylvanox") == 1);
    CHECK(partie->prendModifie());  // the scene writes the save
    CHECK(!partie->avis().empty());
    // The second: level 2 at once, in the rules too (a shorter wait).
    v.step(1, use);
    CHECK(save.companions.level("sylvanox") == 2);
    CHECK(oc.roles().workers().front().level == 2);
    CHECK(oc.roles().workers().front().tune.period < period1);
    CHECK(oc.roles().workers().front().cooldown <= oc.roles().workers().front().tune.period);
    CHECK(partie->etat.sac.compte("friandise") == 5);

    // At the last level nothing more is eaten: the treats stay.
    save.companions.treats["sylvanox"] = outremonde::treatsFor(outremonde::kMaxRoleLevel);
    v.step(1, use);
    CHECK(partie->etat.sac.compte("friandise") == 5);
    CHECK(save.companions.treatsOf("sylvanox") == outremonde::treatsFor(outremonde::kMaxRoleLevel));

    // Ondine's role has no level (a treat would change nothing): she eats nothing; a companion left at home neither.
    Save other;
    c.species = "aethra";
    oc.start(v.w, c, true, other);
    v.step(1, use);
    CHECK(partie->etat.sac.compte("friandise") == 5);
    CHECK(other.companions.treats.empty());
    c.species = "pyralis";
    oc.start(v.w, c, false, other);
    v.step(1, use);
    CHECK(partie->etat.sac.compte("friandise") == 5);
    CHECK(other.companions.treats.empty());
    v.w.blowGuard = nullptr;
    partie->autreUsage = nullptr;
}

TEST_CASE("outremonde compagnons: a level gained during the visit reaches the companion and its copy") {
    CompanionRoles r;
    r.start("pyralis", 1, "mirage", 1);
    CHECK(r.workers().size() == 2);
    const float before = r.workers()[0].tune.period, copyBefore = r.workers()[1].tune.period;
    r.setLevel("pyralis", 10);
    CHECK(r.workers()[0].level == 10);
    CHECK(r.workers()[0].tune.period < before);
    CHECK(r.workers()[1].level == 10);
    CHECK(r.workers()[1].tune.period < copyBefore);
    r.setLevel("mirage", 3);  // a copy has no level of its own
    CHECK(r.workers()[1].level == 10);
    r.setLevel("lumi", 5);    // not along: nothing
    CHECK(r.workers()[0].level == 10);
}

TEST_CASE("outremonde compagnons: beside a Mini the companion is drawn at her proportion (display only)") {
    using outremonde::Forme;
    outremonde::FormeState f;
    CHECK(OutremondeCompanions::formScale(f) == 1.0f);
    const PlayerConfig base;
    const float mini = outremonde::formeConfig(base, Forme::Mini).size.y / base.size.y;
    CHECK(std::fabs(mini - 10.0f / 22.0f) < 0.001f);
    f.forme = static_cast<uint8_t>(Forme::Mini);
    CHECK(std::fabs(OutremondeCompanions::formScale(f) - mini) < 0.001f);
    // While her change shows: from the size it had to the one it takes, the time of her own change.
    f.from = static_cast<uint8_t>(Forme::Nova);
    f.morph = outremonde::kMorphTime;
    CHECK(std::fabs(OutremondeCompanions::formScale(f) - 1.0f) < 0.001f);
    f.morph = outremonde::kMorphTime * 0.5f;
    CHECK(std::fabs(OutremondeCompanions::formScale(f) - (1.0f + mini) * 0.5f) < 0.001f);
    f.forme = static_cast<uint8_t>(Forme::Nova);
    f.from = static_cast<uint8_t>(Forme::Mini);
    f.morph = outremonde::kMorphTime * 0.25f;
    CHECK(OutremondeCompanions::formScale(f) > mini);
    CHECK(OutremondeCompanions::formScale(f) < 1.0f);
    // Never larger than itself, whatever the form (a Géante), nor lost to a form the game does not know.
    for (int i = 0; i < 40; ++i) {
        outremonde::FormeState g;
        g.forme = static_cast<uint8_t>(i);
        const float s = OutremondeCompanions::formScale(g);
        CHECK(s >= 0.25f);
        CHECK(s <= 1.0f);
    }
}

TEST_CASE("outremonde compagnons: Ondine lends 6 slots of the bag while she follows Nova") {
    const outremonde::Catalogue& cat = outremonde::Catalogue::jeu();
    {
        Visit v(room(), "aethra");
        auto partie = std::make_shared<outremonde::Partie>();
        v.w.outremonde = partie;
        partie->demarrer(v.w, 0);
        const int own = partie->capaciteSac();
        CHECK(partie->bonusCases() == 0);
        v.step(2);
        CHECK(partie->bonusCases() == 6);
        CHECK(partie->capaciteSac() == std::min(own + 6, outremonde::kSacMax));
        CHECK(v.first().role == Role::Porteuse);
        CHECK(OutremondeCompanions::stateText(v.first()) == "+6 cases au sac");
        // Lent by the simulation, never saved: the same steps give the same bag.
        const Json saved = partie->etat.toJson();
        v.step(240);
        CHECK(partie->bonusCases() == 6);
        CHECK(partie->etat.toJson() == saved);
        (void)cat;
    }
    {
        // Another companion lends nothing, and takes back what a visit before had (the rule of the bag keeps what is held).
        Visit v(room(), "sylvanox");
        auto partie = std::make_shared<outremonde::Partie>();
        v.w.outremonde = partie;
        partie->demarrer(v.w, 0);
        const int own = partie->capaciteSac();
        partie->bonusCases(6);
        v.step(2);
        CHECK(partie->bonusCases() == 0);
        CHECK(partie->capaciteSac() == own);
    }
}

// ---------------------------------------------------------------- with the vif and its armours (2.194.0)

namespace {
std::shared_ptr<outremonde::Partie> partieOf(Visit& v, outremonde::Armure a, int plates, const Json* etat = nullptr) {
    auto partie = std::make_shared<outremonde::Partie>();
    if (etat) partie->etat = outremonde::Etat::fromJson(*etat, 0);
    if (plates > 0) {
        partie->vif.armures = static_cast<uint16_t>(1u << static_cast<int>(a));
        partie->vif.portee = a;
        partie->vif.entieres = plates;
    }
    v.w.outremonde = partie;
    partie->demarrer(v.w, 0);
    return partie;
}
}  // namespace

TEST_CASE("outremonde compagnons: a blow parried by Frimas breaks no plate and marks no one for La Rancune") {
    Visit v(room(), "glacior");
    auto partie = partieOf(v, outremonde::Armure::Rancune, 1);
    v.step(240);
    Player& p = v.w.player();
    const int full = p.health;
    CHECK(partie->plaquesVisibles(v.w) == 1);
    CHECK(v.first().ready());
    CHECK(!v.w.damagePlayer(blow(p.center() + Vec2{40, 0})));  // parried: nothing of the blow goes further
    CHECK(partie->vif.entieres == 1);
    CHECK(partie->marque() == 0);
    CHECK(p.health == full);
    CHECK(v.first().acts == 1);
    // The next one, the parry spent: the plate takes it, not a heart.
    v.seconds(1.5f);
    CHECK(v.w.damagePlayer(blow(p.center() + Vec2{40, 0})));
    CHECK(partie->vif.entieres == 0);
    CHECK(p.health == full);
    // Then the hearts.
    v.seconds(3.0f);  // past the moment nothing reaches her after a blow
    CHECK(v.w.damagePlayer(blow(p.center() + Vec2{40, 0})));
    CHECK(p.health == full - 1);
}

TEST_CASE("outremonde compagnons: a blow taken by a plate is no wound — Mousse keeps its heart") {
    Visit v(room(), "sylvanox");
    auto partie = partieOf(v, outremonde::Armure::Ramure, 1);
    v.seconds(61.0f);  // its heart is ready, and she is whole
    Player& p = v.w.player();
    const int full = p.health;
    CHECK(full == p.maxHealth() && v.first().ready() && v.first().acts == 0);
    CHECK(v.w.damagePlayer(blow(p.center() + Vec2{40, 0})));
    CHECK(partie->vif.entieres == 0);
    CHECK(p.health == full);
    v.seconds(3.0f);
    CHECK(v.first().acts == 0 && v.first().ready());  // nothing to heal: kept
    // A heart lost: given back at once.
    CHECK(v.w.damagePlayer(blow(p.center() + Vec2{40, 0})));
    CHECK(p.health == full - 1);
    v.step(2);
    CHECK(p.health == full && v.first().acts == 1);
}

TEST_CASE("outremonde compagnons: Ondine and the pockets — 48 slots at most, and what her slots hold stays when she goes") {
    {
        // Four pockets (48 slots): she has nothing more to lend.
        Visit v(room(), "aethra");
        Json etat = outremonde::Etat{}.toJson();
        outremonde::Etat full = outremonde::Etat::fromJson(etat, 0);
        full.capacite = outremonde::kSacMax;
        const Json j = full.toJson();
        auto partie = partieOf(v, outremonde::Armure::Aucune, 0, &j);
        CHECK(partie->etat.capacite == outremonde::kSacMax);
        v.step(2);
        CHECK(partie->bonusCases() == 6);
        CHECK(partie->capaciteSac() == outremonde::kSacMax);
        CHECK(partie->etat.sac.taille() == outremonde::kSacMax);
    }
    Json kept;
    {
        // A key in her last slot, then the save.
        Visit v(room(), "aethra");
        auto partie = partieOf(v, outremonde::Armure::Aucune, 0);
        v.step(2);
        CHECK(partie->etat.sac.taille() == outremonde::kSacCases + 6);
        partie->etat.sac.cases[static_cast<size_t>(outremonde::kSacCases + 5)] = {"clebronze", 1};
        kept = partie->etat.toJson();
    }
    for (const char* next : {"sylvanox", ""}) {
        // Read again with another companion, or none: the slot over stays while it holds the key, nothing is lost nor doubled.
        Visit v(room(), next);
        auto partie = partieOf(v, outremonde::Armure::Aucune, 0, &kept);
        v.step(240);
        CHECK(partie->bonusCases() == 0);
        CHECK(partie->capaciteSac() == outremonde::kSacCases);
        // (The empty ones went; the one that holds the key is kept, the first over.)
        CHECK(partie->etat.sac.taille() == outremonde::kSacCases + 1);
        CHECK(partie->etat.sac.accueil() == outremonde::kSacCases);
        CHECK(partie->etat.sac.compte("clebronze") == 1);
        CHECK(partie->etat.sac.cases.back().id == "clebronze");
        // Taken out: the slot over goes.
        partie->etat.sac.cases.back() = {};
        InputFrame f;
        stepWorld(v.w, f, kDt);
        CHECK(partie->etat.sac.taille() == outremonde::kSacCases);
    }
    {
        // She comes back: her six slots again, the key where it was.
        Visit v(room(), "aethra");
        auto partie = partieOf(v, outremonde::Armure::Aucune, 0, &kept);
        v.step(2);
        CHECK(partie->capaciteSac() == outremonde::kSacCases + 6);
        CHECK(partie->etat.sac.taille() == outremonde::kSacCases + 6);
        CHECK(partie->etat.sac.compte("clebronze") == 1);
    }
}

namespace {
/// room(), with what the vif reads of the Outremonde: one room « a » over all of it, and a recess « recoin » dug at its left
/// end (a hidden room of its own, as the generator writes those only Mini reaches).
LevelData roomed(bool recess = false) {
    LevelData l = room();
    Json rooms = Json::array();
    const auto add = [&](const char* id, const char* kind, float x, float w) {
        Json r = Json::object();
        r["id"] = id;
        r["region"] = "essai";
        r["kind"] = kind;
        r["rect"] = Json::array({x, 0.0f, w, 600.0f});
        rooms.push_back(std::move(r));
    };
    if (recess) add("recoin", "cachee", 0.0f, 120.0f);
    add("a", "salle", recess ? 120.0f : 0.0f, recess ? 1480.0f : 1600.0f);
    Json om = Json::object();
    om["rooms"] = std::move(rooms);
    l.metadata["outremonde"] = std::move(om);
    return l;
}

/// The same three victories for every visit: a Radicelle, a summoned one, a Gloop and the two it divides into.
/// `wait`: steps until nothing is left alive (a companion's work), or kills them at once (-1: Nova's own blow).
void threeVictories(Visit& v, outremonde::Partie& partie, bool byCompanion) {
    v.step(30);
    v.w.player().setInvulnerable(100000.0f);  // what the creatures do to her is not the matter here
    outremonde::Vif& f = partie.vif;
    f = outremonde::Vif{};
    f.payes = {"a"};
    f.dits = 7;
    int serie = 0;
    const auto settle = [&](Enemy* e) {
        CHECK(e != nullptr);
        if (!e) return;
        if (!byCompanion) {
            e->kill(v.w);
            v.step(2);
            for (const auto& c : v.w.enemies())
                if (c->alive()) c->kill(v.w);
            v.step(2);
            return;
        }
        for (int i = 0; i < 120 * 90; ++i) {
            v.step();
            if (i > 4 && std::none_of(v.w.enemies().begin(), v.w.enemies().end(), [](const auto& c) { return c->alive(); })) break;
        }
        CHECK(std::none_of(v.w.enemies().begin(), v.w.enemies().end(), [](const auto& c) { return c->alive(); }));
    };
    settle(v.w.spawnEnemy("radicelle", {330.0f, 400.0f}, false, "essai" + std::to_string(++serie)));
    const int64_t one = f.points;
    CHECK(one > 0);
    Enemy* called = v.w.spawnEnemy("radicelle", {330.0f, 400.0f}, false, "essai" + std::to_string(++serie));
    if (called) called->summonedBy = 9999;
    settle(called);
    CHECK(f.points == one);  // summoned: nothing
    settle(v.w.spawnEnemy("gloop", {330.0f, 400.0f}, false, "essai" + std::to_string(++serie)));
    CHECK(f.points > one);
    const int64_t all = f.points;
    v.seconds(5.0f);
    CHECK(f.points == all);  // paid once, nothing more afterwards
}
}  // namespace

TEST_CASE("outremonde compagnons: a creature beaten by Braise or Drakko pays the vif as one beaten by Nova, once") {
    // Nova's own blows: what each victory is worth, and how weary the species are after them.
    Visit own(roomed(), "");
    auto mine = partieOf(own, outremonde::Armure::Aucune, 0);
    threeVictories(own, *mine, false);
    CHECK(mine->vif.points > 0);
    CHECK(mine->vif.especes.contains("radicelle") && mine->vif.especes.contains("gloop") && !mine->vif.especes.contains("gloop_small"));
    for (const char* species : {"pyralis", "drakonys"}) {
        Visit v(roomed(), species, outremonde::kMaxRoleLevel);
        auto partie = partieOf(v, outremonde::Armure::Aucune, 0);
        threeVictories(v, *partie, true);
        CHECK(v.first().acts >= 3);
        CHECK(partie->vif.points == mine->vif.points);    // the same price, never twice
        CHECK(partie->vif.especes == mine->vif.especes);  // the species weary alike; nothing for what a division gives
    }
}

TEST_CASE("outremonde compagnons: the creature marked by La Rancune, beaten by Braise in time, gives the plate back") {
    Visit v(roomed(), "pyralis", outremonde::kMaxRoleLevel);
    auto partie = partieOf(v, outremonde::Armure::Rancune, 1);
    v.step(240);
    Player& p = v.w.player();
    Enemy* e = v.w.spawnEnemy("radicelle", {330.0f, 400.0f}, false, "essai1");
    CHECK(e != nullptr);
    if (!e) return;
    v.step(1);
    const uint32_t uid = e->uid();
    DamageInfo d = blow(e->center());
    CHECK(v.w.hurtPlayersByBoss(p.box, d, e, nullptr));
    CHECK(partie->vif.entieres == 0);
    CHECK(partie->marque() == uid);
    p.setInvulnerable(100000.0f);
    for (int i = 0; i < 120 * 7 && v.w.findEnemy(uid) && v.w.findEnemy(uid)->alive(); ++i) v.step();
    CHECK(!(v.w.findEnemy(uid) && v.w.findEnemy(uid)->alive()));
    CHECK(partie->marque() == 0);
    CHECK(partie->vif.entieres == 1);
}

TEST_CASE("outremonde compagnons: Drakko opens no wall but the cracked ones — the Dash's crystal stays, charged or not") {
    // A creature right against a wall of crystal: the charge lands on it, the wall stands.
    LevelData l = room();
    l.objects.push_back(obj("cristal", "power_gate", {360, 336, 32, 64}, Json{{"power", "dash"}}));
    l.objects.push_back(obj("e", "enemy", {326, 368, 32, 32}, Json{{"enemy", "gloop"}, {"patrol", 0}}));
    Visit v(l, "drakonys", outremonde::kMaxRoleLevel);
    v.step(5);
    const Rect crystal{370, 360, 12, 12};
    CHECK(v.w.physics().overlapsSolid(crystal));
    v.seconds(30.0f);
    CHECK(v.first().acts >= 1);
    CHECK(v.w.physics().overlapsSolid(crystal));
    // Lumi names every wall a power breaks; of those, Drakko's charge takes the cracked rock and the cracked floor only.
    for (const char* power : {"dash", "melee", "boomerang", "fireball", "shield", "wall_jump", "double_jump", "glide"}) {
        LevelData b = room();
        b.objects.push_back(obj("mur", "power_gate", {320, 336, 32, 64}, Json{{"power", power}}));
        Visit g(b, "drakonys", outremonde::kMaxRoleLevel);
        g.seconds(12.0f);
        CHECK(g.w.physics().overlapsSolid(Rect{330, 360, 12, 12}));
        CHECK(g.first().acts == 0);
    }
}

TEST_CASE("outremonde compagnons: Pépite leaves the shards of a recess Nova has not entered, in sight or not") {
    // A recess at the left end of the room, open on it (a crack she cannot enter, but sees through): its shard stays.
    LevelData l = roomed(true);
    l.objects.push_back(obj("recoin_eclat", "shard", {90, 360, 16, 16}));   // in the recess, 100 px from her, nothing between
    l.objects.push_back(obj("salle_eclat", "shard", {270, 360, 16, 16}));  // in her room, as near
    Visit v(l, "noyau", outremonde::kMaxRoleLevel);
    v.step(3);
    CHECK(v.layout.rooms.size() == 2);
    CHECK(v.w.physics().lineOfSight({98.0f, 368.0f}, v.w.player().center()));
    v.seconds(3.0f);
    CHECK(v.w.stats().shards == 1);
    LevelEntity* kept = v.w.entity("recoin_eclat");
    CHECK(kept && kept->active && std::abs(kept->box.center().x - 98.0f) < 1.0f);
}

// ---------------------------------------------------------------- what the review of the step asked for

TEST_CASE("outremonde compagnons: her back to a wall, Braise still spits and Drakko still charges") {
    for (const char* species : {"pyralis", "drakonys"}) {
        LevelData l = room();
        l.objects.push_back(obj("mur", "solid", {160, 0, 34, 400}));  // 1 px behind her back (she faces right)
        l.objects.push_back(obj("e", "enemy", {320, 368, 32, 32}, Json{{"enemy", "gloop"}, {"patrol", 0}}));
        Visit v(l, species);
        v.step(60);
        CHECK(v.w.player().facing > 0.0f);
        CHECK(v.w.player().box.x - 194.0f < 3.0f);
        // Never in the rock, and in sight of what stands before her.
        CHECK(!v.w.physics().overlapsSolid(Rect::fromCenter(v.first().pos, {2.0f, 2.0f})));
        CHECK(v.w.enemies().size() == 1);
        if (v.w.enemies().empty()) continue;
        const uint32_t uid = v.w.enemies().front()->uid();
        v.seconds(11.0f);
        CHECK(v.first().acts >= 1);
        const Enemy* e = v.w.findEnemy(uid);
        CHECK(!e || !e->alive() || e->hp() < e->maxHp());
    }
    // Under a low ceiling too.
    LevelData low = room();
    low.objects.push_back(obj("plafond", "solid", {0, 340, 1600, 34}));
    Visit v(low, "pyralis");
    v.seconds(2.0f);
    CHECK(!v.w.physics().overlapsSolid(Rect::fromCenter(v.first().pos, {2.0f, 2.0f})));
}

TEST_CASE("outremonde compagnons: ten treats eaten in a row from the pause leave one message, and Ondine has her own answer") {
    i18n::setLanguage(Language::French);  // its sentences are made in the language in use: not the one a test before left
    using outremonde::Commande;
    Visit v(room(), "");
    auto partie = partieOf(v, outremonde::Armure::Aucune, 0);
    const outremonde::Catalogue& cat = partie->catalogue();
    CHECK(partie->etat.sac.ajouter(cat, "friandise", 12) == 0);
    int slot = -1;
    for (int i = 0; i < partie->etat.sac.taille(); ++i)
        if (partie->etat.sac.cases[static_cast<size_t>(i)].id == "friandise") slot = i;
    CHECK(slot >= 0);
    Save save;
    Companion c;
    c.species = "sylvanox";
    OutremondeCompanions oc;
    oc.start(v.w, c, true, save);
    v.step(30);
    const auto hints = [&] {
        return std::count_if(v.w.messages().begin(), v.w.messages().end(), [](const WorldMessage& m) { return m.style == WorldMessage::Style::Hint; });
    };
    const auto before = hints();
    // The pause holds the world: the orders are played one after the other, no time between them.
    for (int i = 0; i < 10; ++i) partie->ordre(v.w, Commande::utiliser(outremonde::kSac, slot).pack());
    CHECK(save.companions.treatsOf("sylvanox") == 10);
    CHECK(partie->etat.sac.compte("friandise") == 2);
    CHECK(hints() - before == 1);
    // Ondine is there and eats nothing: the answer names her, the treat stays.
    Save other;
    c.species = "aethra";
    oc.start(v.w, c, true, other);
    v.step(2);
    partie->ordre(v.w, Commande::utiliser(outremonde::kSac, slot).pack());
    CHECK(partie->etat.sac.compte("friandise") == 2);
    CHECK(partie->avis().find("n'a pas de niveau") != std::string::npos);
    CHECK(partie->avis().find("Aucun compagnon") == std::string::npos);
    v.w.blowGuard = nullptr;
    partie->autreUsage = nullptr;
}

TEST_CASE("outremonde compagnons: the save keeps what a later version wrote under « companions »") {
    Json j = Save{}.toJson();
    j["companions"] = {{"treats", {{"sylvanox", 4}, {"lumi", 2}, {"espece_future", 7}}}, {"nids", Json::array({"lumi", "mirage"})}};
    Save s = Save::fromJson(j);
    CHECK(s.companions.treatsOf("sylvanox") == 4 && s.companions.treats.size() == 2);
    s.companions.feed("sylvanox", 1);
    s.companions.treats.erase("lumi");
    const Json out = s.toJson();
    CHECK(out["companions"]["treats"]["sylvanox"] == 5);
    CHECK(!out["companions"]["treats"].contains("lumi"));            // this version's own count, as it stands
    CHECK(out["companions"]["treats"]["espece_future"] == 7);        // a kind it does not know: kept
    CHECK(out["companions"]["nids"] == j["companions"]["nids"]);     // a sub-key it does not know: kept
    CHECK(Save::fromJson(out).companions == s.companions);
}

TEST_CASE("outremonde compagnons: Ombre keeps its lure when a wall leaves no room past the creature") {
    LevelData l = room();
    l.objects.push_back(obj("mur", "solid", {366, 0, 34, 400}));  // 4 px behind the creature
    l.objects.push_back(obj("e", "enemy", {330, 368, 32, 32}, Json{{"enemy", "gloop"}, {"patrol", 0}}));
    Visit v(l, "confins");
    v.step(8);  // (without the wall its lure is out at the fourth step: « ready on arrival », above)
    CHECK(v.w.enemies().size() == 1);
    CHECK(!v.w.decoyActive());
    CHECK(v.first().acts == 0 && v.first().ready() && v.first().act == Worker::Act::Follow);
}

TEST_CASE("outremonde compagnons: Frimas parries a blow of every kind — a touch, a strike, a shot, an explosion") {
    for (DamageType type : {DamageType::Contact, DamageType::Melee, DamageType::Projectile, DamageType::Explosion, DamageType::Wave,
                            DamageType::ChargeShot}) {
        Visit v(room(), "glacior");
        v.step(240);
        Player& p = v.w.player();
        const int full = p.health;
        CHECK(!v.w.damagePlayer(blow(p.center() + Vec2{40, 0}, type)));
        CHECK(p.health == full);
        CHECK(v.first().acts == 1 && !v.first().ready());
    }
}

TEST_CASE("outremonde compagnons: during a film no role acts — it neither strikes, parries nor heals — and all of it comes back after") {
    CinematicDef film;
    film.skippable = false;
    CinematicStep wait;
    wait.type = "wait";
    wait.duration = 20.0f;
    film.steps.push_back(wait);
    {
        // Braise, a creature in sight: not an ember while the film plays.
        LevelData l = room();
        l.objects.push_back(obj("e", "enemy", {420, 368, 32, 32}, Json{{"enemy", "gloop"}, {"patrol", 0}}));
        Visit v(l, "pyralis", outremonde::kMaxRoleLevel);
        v.step(5);
        v.w.cinematic().start(film, v.w);
        CHECK(v.w.cinematic().active());
        v.seconds(10.0f);
        CHECK(v.w.cinematic().active());
        CHECK(v.first().acts == 0);
        CHECK(v.roles.embers().empty());
        v.seconds(16.0f);  // the film over
        CHECK(!v.w.cinematic().active());
        CHECK(v.first().acts >= 1);
    }
    {
        // Drakko: no charge.
        LevelData l = room();
        l.objects.push_back(obj("e", "enemy", {330, 368, 32, 32}, Json{{"enemy", "gloop"}, {"patrol", 0}}));
        Visit v(l, "drakonys", outremonde::kMaxRoleLevel);
        v.step(5);
        v.w.cinematic().start(film, v.w);
        bool charged = false;
        for (int i = 0; i < 120 * 10; ++i) {
            v.step();
            charged = charged || v.first().act == Worker::Act::Charge;
        }
        CHECK(!charged && v.first().acts == 0);
    }
    {
        // Frimas: its parry is kept for after the film.
        Visit v(room(), "glacior");
        v.step(240);
        v.w.cinematic().start(film, v.w);
        v.step(5);
        Player& p = v.w.player();
        (void)v.w.damagePlayer(blow(p.center() + Vec2{40, 0}));
        CHECK(v.first().acts == 0 && v.first().ready());
    }
    {
        // Mousse: its heart waits for the end of the film.
        Visit v(room(), "sylvanox");
        v.seconds(61.0f);
        Player& p = v.w.player();
        const int full = p.health;
        v.w.cinematic().start(film, v.w);
        p.health = full - 1;
        v.seconds(5.0f);
        CHECK(p.health == full - 1);
        CHECK(v.first().acts == 0);
        v.seconds(17.0f);
        CHECK(!v.w.cinematic().active());
        CHECK(p.health == full);
        CHECK(v.first().acts == 1);
    }
}

TEST_CASE("outremonde compagnons: Drakko breaks a wall of a power only once Nova has found that power") {
    for (const char* power : {"impulse", "ground_pound"}) {
        LevelData b = room();
        b.objects.push_back(obj("roche", "power_gate", {320, 336, 32, 64}, Json{{"power", power}}));
        Visit g(b, "drakonys", outremonde::kMaxRoleLevel);
        auto partie = partieOf(g, outremonde::Armure::Aucune, 0);
        CHECK(!partie->trouve(power));
        const Rect rock{330, 360, 12, 12};
        g.seconds(12.0f);
        CHECK(g.w.physics().overlapsSolid(rock));  // not found: the wall stands, and it does not charge at it
        CHECK(g.first().acts == 0);
        partie->trouves.push_back(power);  // found (carried or not)
        g.seconds(12.0f);
        CHECK(!g.w.physics().overlapsSolid(rock));
        CHECK(g.first().acts == 1);
    }
    // A creature against a wall of a power not found: the charge lands on the creature, the wall stands.
    LevelData l = room();
    l.objects.push_back(obj("roche", "power_gate", {360, 336, 32, 64}, Json{{"power", "impulse"}}));
    l.objects.push_back(obj("e", "enemy", {326, 368, 32, 32}, Json{{"enemy", "gloop"}, {"patrol", 0}}));
    Visit v(l, "drakonys", outremonde::kMaxRoleLevel);
    auto partie = partieOf(v, outremonde::Armure::Aucune, 0);
    v.seconds(30.0f);
    CHECK(v.first().acts >= 1);
    CHECK(v.w.physics().overlapsSolid(Rect{370, 360, 12, 12}));
}

TEST_CASE("outremonde compagnons: Ondine's badge says what the bag really took — « Sac déjà au maximum » with four pockets") {
    CHECK(OutremondeCompanions::stateText(Visit(room(), "aethra").first(), 0) == "Sac déjà au maximum");
    CHECK(OutremondeCompanions::stateText(Visit(room(), "aethra").first(), 6) == "+6 cases au sac");
    CHECK(OutremondeCompanions::stateText(Visit(room(), "aethra").first()) == "+6 cases au sac");
    for (int capacite : {outremonde::kSacCases, outremonde::kSacMax - 6, outremonde::kSacMax}) {
        Visit v(room(), "");
        outremonde::Etat e;
        e.capacite = capacite;
        const Json j = e.toJson();
        auto partie = partieOf(v, outremonde::Armure::Aucune, 0, &j);
        OutremondeCompanions scene;
        Companion c;
        c.species = "aethra";
        c.hatched = true;
        outremonde::Save save;
        scene.start(v.w, c, true, save);
        for (int i = 0; i < 4; ++i) {
            stepWorld(v.w, InputFrame{}, kDt);
            scene.step(v.w, v.layout, save);
        }
        scene.update(v.w, 1.0f / 60.0f);
        CHECK(scene.lent() == (capacite == outremonde::kSacMax ? 0 : 6));
        CHECK(partie->capaciteSac() == std::min(capacite + 6, outremonde::kSacMax));
        v.w.blowGuard = nullptr;
        partie->autreUsage = nullptr;
    }
}
