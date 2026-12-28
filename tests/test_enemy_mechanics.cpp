// 2.109: the opt-in mechanics of the entities (docs/ENEMY_FORMAT.md § 2.4 to § 2.17, game/enemies/EnemyMechanics*):
// each one end to end in a simulated fight, on test entities written as JSON (the game's own glowmite sheet), saved
// as the player's entities so that levels and other entities can name them:
//   rage at a threshold, countdown (fuse: lit, beeps, blast, defused, chain, reset), bounce (a ball, faster up to its
//   cap, Nova bouncing off its head), linked twins (raised, both falling, a level's group, the beam), front guard,
//   mimic, totem (spawned and placed by the level), Nova's echo, pack leader (flee, rage, stun), power thief,
//   element absorber, breakable armour (and its weak back), phase, magnet aura;
// their rules in the format (EnemyPackage: refused with their reasons; the server's copy of the rules carries them);
// and the same fight twice giving the same digests at every step.

#include <cmath>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/core/Json.h"
#include "engine/core/Paths.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyMechanics.h"
#include "game/enemies/EnemyPackage.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/online/EnemyRevisions.h"
#include "game/player/Player.h"
#include "packaging/Sha256.h"
#include "tests/TestFramework.h"

using namespace cosmic;

#define REQUIRE(cond)        \
    do {                     \
        CHECK(cond);         \
        if (!(cond)) return; \
    } while (0)

namespace {

constexpr float kDt = 1.0f / 120.0f;

/// A test entity on the glowmite's sheet: `extra` adds or replaces fields.
Json entity(const std::string& id, const Json& extra = Json::object()) {
    Json j = {{"format", "cosmic.enemy"},
              {"id", id},
              {"name", "Entité de test"},
              {"family", "ground"},
              {"animation", "animations/glowmite.json"},
              {"size", Json::array({14, 10})},
              {"hp", 4},
              {"contactDamage", 1},
              {"speed", 40},
              {"movement", "idle"},
              {"reaction", "none"},
              {"detectionRange", 140},
              {"needsLineOfSight", false},
              {"attacks", Json::array()},
              {"rewards", {{"score", 100}, {"drops", Json::array()}}}};
    for (auto& [k, v] : extra.items()) j[k] = v;
    return j;
}

ContentDatabase& content() {
    static ContentDatabase* c = nullptr;
    if (c) return *c;
    c = new ContentDatabase();
    c->reload();
    // the entities other ones (or the levels) name by their id
    const std::vector<Json> saved = {
        entity("t_mech_twin", {{"link", {{"reviveSeconds", 1}}}}),
        entity("t_mech_totem", {{"hp", 1}}),
        entity("t_mech_warded", {{"totem", {{"id", "t_mech_totem"}, {"offset", Json::array({-40, 0})}, {"stun", 1}}}}),
        entity("t_mech_ward_placed", {{"totem", {{"id", "t_mech_totem"}, {"stun", 0}}}}),
    };
    for (const Json& j : saved) CHECK(c->saveUserEnemy(EnemyDefinition::fromJson(j)));
    return *c;
}

/// A closed room (floor y 800, ceiling y 600, walls at x 300 and 1100), Nova at `playerAt`; `objects`: level objects.
struct Room {
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    explicit Room(Vec2 playerAt = {400, 800}, const std::vector<LevelObject>& objects = {}) {
        res.init(nullptr, &audio);
        LevelData l = LevelData::makeEmpty("test_mech", "Test", "sylvanox");
        l.intro.steps.clear();
        for (auto& o : l.objects)
            if (o.type == "solid") o.rect = {0, 800, 2400, 160};
        auto solid = [&](const char* id, Rect r) {
            LevelObject o;
            o.id = id;
            o.type = "solid";
            o.layer = "terrain";
            o.rect = r;
            l.objects.push_back(o);
        };
        solid("ceiling", {0, 568, 2400, 32});
        solid("wall_l", {268, 600, 32, 200});
        solid("wall_r", {1100, 600, 32, 200});
        for (const LevelObject& o : objects) l.objects.push_back(o);
        WorldServices s{res, audio, content(), nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Arena);
        w->seedGameplay(5);
        w->load(l);
        w->silent = true;
        w->player().spawn(*w, playerAt, false, false);
        steps(10);
    }
    void step(const PlayerInput& in = {}) { w->fixedUpdate(in, kDt); }
    void steps(int n) {
        for (int i = 0; i < n; ++i) step();
    }
    Player& p() { return w->player(); }
    Enemy* spawn(const Json& def, Vec2 feet, bool faceLeft = true, const std::string& object = {}) {
        Enemy* e = w->spawnEnemy(EnemyDefinition::fromJson(def), feet, faceLeft, object);
        step();
        return e;
    }
    /// A blow of `amount` from `from` (a melee blow of the player), then the steps of its invulnerability.
    bool hit(Enemy* e, Vec2 from, float amount = 1.0f, DamageType type = DamageType::Melee) {
        DamageInfo d;
        d.amount = amount;
        d.type = type;
        d.source = from;
        d.knockback = 0.0f;
        d.fromPlayer = true;
        const bool landed = e->takeDamage(*w, d);
        steps(20);
        return landed;
    }
    int alive(const std::string& id) const {
        int n = 0;
        for (const auto& e : w->enemies())
            if (e->def().id == id && e->alive()) ++n;
        return n;
    }
};

LevelObject enemyObject(const std::string& id, const std::string& enemy, Vec2 feet, const Json& props = Json::object()) {
    LevelObject o;
    o.id = id;
    o.type = "enemy";
    o.layer = "objects";
    o.rect = Rect::fromBottomCenter(feet, {16, 16});
    o.props = {{"enemy", enemy}};
    for (auto& [k, v] : props.items()) o.props[k] = v;
    return o;
}

EnemyCheck checkJson(const Json& def) {
    ContentDatabase& c = content();
    EnemyCheck out;
    const EnemyRefs refs = EnemyRefs::ofGame(c);
    checkEnemyDefinition(refs, def.dump(2), out);
    // a definition on an animation of the game: the clips it plays among that animation's (as a pasted one is)
    if (auto it = refs.animations.find(jstr(def, "animation")); it != refs.animations.end()) checkEnemyClips(it->second, out);
    return out;
}

bool says(const EnemyCheck& c, const std::string& part) {
    for (const EnemyProblem& p : c.problems)
        if ((p.file + " : " + p.text).find(part) != std::string::npos) return true;
    std::cout << "       expected « " << part << " » in:\n" << c.summary(20) << "\n";
    return false;
}

bool okOr(const EnemyCheck& c) {
    if (!c.ok()) std::cout << "       " << c.summary(20) << "\n";
    return c.ok();
}

}  // namespace

TEST_CASE("Enemy mechanics: each block read, written back the same, and checked by the format's rules") {
    const Json all = entity("t_mech_all", {{"enrage", {{"hpRatio", 0.4}, {"speedMultiplier", 1.5}, {"anim", "attack"}}},
                                           {"fuse", {{"seconds", 3}, {"trigger", "hit"}, {"chain", true}}},
                                           {"link", {{"reviveSeconds", 2}, {"beamDamage", 1}}},
                                           {"frontShield", {{"angle", 100}}},
                                           {"totem", {{"id", "glowmite"}}},
                                           {"packLeader", {{"packId", "loups"}, {"effect", "stun"}}},
                                           {"packId", "loups"},
                                           {"stealPower", {{"seconds", 4}}},
                                           {"armorPlates", {{"plates", 2}, {"plateHp", 3}, {"weakBack", true}}},
                                           {"phase", {{"phaseSeconds", 1}, {"cycleSeconds", 3}}},
                                           {"pullAura", {{"radius", 90}, {"strength", -40}, {"coreRadius", 10}}},
                                           {"damageMultipliers", {{"projectile", -1.5}}}});
    CHECK(okOr(checkJson(all)));
    const EnemyDefinition d = EnemyDefinition::fromJson(all);
    REQUIRE(d.enrage && d.fuse && d.link && d.frontShield && d.totem && d.packLeader && d.stealPower && d.armorPlates && d.phase && d.pullAura);
    CHECK(d.fuse->trigger == "hit" && d.fuse->chain && d.armorPlates->plates == 2 && d.pullAura->strength == -40.0f);
    CHECK(d.multiplier(DamageType::Projectile) == -1.5f && d.packId == "loups" && d.enrage->rage.tint == kEnrageTint);
    // written back the same (every field), read again the same
    const Json back = d.toJson();
    CHECK(EnemyDefinition::fromJson(back).toJson() == back);
    CHECK(okOr(checkJson(back)));
    // the others: bounce (with its movement), mimic, shadow
    const Json other = entity("t_mech_other", {{"movement", "bounce"},
                                               {"bounce", {{"gain", 10}, {"maxSpeed", 200}, {"bouncyTop", true}}},
                                               {"disguise", {{"as", "health_orb"}, {"anim", "idle"}}},
                                               {"shadow", {{"delay", 1}}}});
    CHECK(okOr(checkJson(other)));
    CHECK(EnemyDefinition::fromJson(other).toJson() == EnemyDefinition::fromJson(EnemyDefinition::fromJson(other).toJson()).toJson());
    // a definition without any writes none of them (the definitions of before keep their bytes)
    const Json plain = EnemyDefinition::fromJson(entity("t_mech_plain")).toJson();
    for (const char* k : {"egg", "enrage", "fuse", "bounce", "link", "frontShield", "disguise", "totem", "shadow", "packLeader", "packId",
                          "stealPower", "armorPlates", "phase", "pullAura"})
        CHECK(!plain.contains(k));
    for (const EnemyDefinition* n : content().enemies())
        // 2.201: « link » for the Outremonde alone (the Greffons, twin by twin); since 2.231 « fuse » (the Impatiente) and
        // Bounce (the Virevolte) too, elsewhere they stay for the editors
        if (n->builtin && n->outremonde.empty())
            CHECK(!n->toJson().contains("fuse") && !n->toJson().contains("link") && n->movement != MovementType::Bounce);
    // refused, with their reasons
    auto with = [](Json j, const char* k, const Json& v) {
        j[k] = v;
        return j;
    };
    const Json base = entity("t_mech_rules");
    CHECK(says(checkJson(with(base, "fuse", {{"trigger", "touch"}})), "fuse.trigger : valeur « touch » inconnue"));
    CHECK(says(checkJson(with(base, "fuse", {{"seconds", 0.1}})), "fuse.seconds : 0,1 hors de [0,5 ; 60]"));
    CHECK(says(checkJson(with(base, "bounce", {{"gain", 5}})), "bounce : seulement avec « movement » : « bounce »"));
    CHECK(says(checkJson(with(base, "totem", Json::object())), "totem.id : champ obligatoire manquant"));
    CHECK(says(checkJson(with(base, "totem", {{"id", "t_mech_rules"}})), "totem.id : une entité ne peut pas être son propre totem"));
    CHECK(says(checkJson(with(base, "totem", {{"id", "nope"}})), "totem.id : entité « nope » inconnue"));
    CHECK(says(checkJson(with(base, "phase", {{"phaseSeconds", 4}, {"cycleSeconds", 3}})), "phase.phaseSeconds : plus court que cycleSeconds attendu"));
    CHECK(says(checkJson(with(base, "pullAura", {{"strength", 200}})), "pullAura.strength : 200 hors de [-140 ; 140]"));
    CHECK(says(checkJson(with(base, "disguise", {{"as", "relic"}})), "disguise.as : valeur « relic » inconnue"));
    CHECK(says(checkJson(with(base, "packLeader", {{"effect", "flee"}})), "packLeader.packId : champ obligatoire manquant"));
    CHECK(says(checkJson(with(base, "damageMultipliers", {{"melee", -5}})), "damageMultipliers.melee : -5 hors de [-4 ; 10]"));
    CHECK(says(checkJson(with(with(base, "boss", {{"phases", Json::array()}}), "fuse", Json::object())), "fuse : pas sur un boss"));
    CHECK(says(checkJson(with(with(base, "egg", {{"anim", "idle"}, {"rage", {{"anim", "idle"}}}}), "link", Json::object())),
               "egg : un œuf ou des jumeaux liés, pas les deux"));
    // their clips: the rage's and the reveal's
    CHECK(says(checkJson(with(base, "enrage", Json::object())), "clip « rage » manquant"));
    CHECK(says(checkJson(with(base, "disguise", Json::object())), "clip « reveal » manquant"));
    // the server's copy of the rules carries them (written from the game's, checked by test_enemy_package)
    const Json rules = enemyFormatRules(EnemyRefs::ofGame(content()));
    for (const char* k : {"enrage", "fuse", "bounce", "link", "frontShield", "disguise", "totem", "shadow", "packLeader", "stealPower", "armorPlates",
                          "phase", "pullAura"})
        CHECK(rules["objects"]["enemy"].contains(k) && rules["objects"].contains(k));
    CHECK(rules["enums"]["movement"].back() == "bounce" && rules["enums"]["fuseTrigger"].size() == 3);
}

TEST_CASE("Enemy mechanics: rage at a threshold, once") {
    Room r;
    Enemy* e = r.spawn(entity("t_mech_rage", {{"hp", 10}, {"enrage", {{"hpRatio", 0.3}, {"speedMultiplier", 2}, {"cooldownMultiplier", 0.5}}}}), {900, 800});
    REQUIRE(e != nullptr);
    for (int i = 0; i < 6; ++i) CHECK(r.hit(e, {1000, 795}));
    CHECK(!e->mech().enraged && e->def().speed == 40.0f);
    CHECK(r.hit(e, {1000, 795}));  // 3 of 10 left: 0.3
    CHECK(e->mech().enraged && e->def().speed == 80.0f && e->def().tint == kEnrageTint);
    CHECK(r.hit(e, {1000, 795}));
    CHECK(e->def().speed == 80.0f);  // never twice
}

TEST_CASE("Enemy mechanics: a fuse counts down, blows up (no reward), is defused or blows when killed, chains") {
    {
        Room r({800, 800});
        const int health = r.p().health;
        Enemy* e = r.spawn(entity("t_mech_bomb", {{"fuse", {{"seconds", 2}, {"trigger", "spawn"}, {"radius", 70}, {"damage", 1}}}}), {850, 800}, true,
                           "fuse1");  // a level's enemy (2.180: only those count)
        REQUIRE(e != nullptr);
        r.step();  // its first step (spawned, it joins the world at the end of the step)
        CHECK(e->mech().fuseLit && e->mech().fuseLeft < 2.0f && e->mech().fuseLeft > 1.9f);
        r.steps(120);
        CHECK(e->alive() && e->mech().fuseLeft < 1.0f);
        r.steps(130);
        CHECK(!e->alive() && e->mech().exploded);
        CHECK(r.p().health == health - 1);
        CHECK(r.w->stats().kills == 1 && r.w->stats().scoreBonus == 0);  // beaten, nothing earned
    }
    {
        // killed while lit: it blows at once; with defuseByKill it does not
        Room r({800, 800});
        const int health = r.p().health;
        Enemy* e = r.spawn(entity("t_mech_bomb2", {{"hp", 1}, {"fuse", {{"seconds", 5}, {"trigger", "spawn"}, {"radius", 70}}}}), {850, 800});
        r.step();
        CHECK(e->mech().fuseLit && r.hit(e, {870, 795}));
        CHECK(!e->alive() && e->mech().exploded && r.p().health < health && r.w->stats().scoreBonus == 100);
        Room r2({800, 800});
        const int health2 = r2.p().health;
        Enemy* d = r2.spawn(entity("t_mech_bomb3", {{"hp", 1}, {"fuse", {{"seconds", 5}, {"trigger", "spawn"}, {"radius", 70}, {"defuseByKill", true}}}}), {850, 800});
        r2.step();
        CHECK(d->mech().fuseLit && r2.hit(d, {870, 795}));
        CHECK(!d->alive() && !d->mech().exploded && r2.p().health == health2);
    }
    {
        // lit by a blow, restarted by the next; its blast lights another one's fuse (chain)
        Room r({400, 800});
        Enemy* a = r.spawn(entity("t_mech_bomb4", {{"hp", 9}, {"fuse", {{"seconds", 2}, {"trigger", "hit"}, {"resetOnHit", true}, {"radius", 60}, {"chain", true}}}}), {900, 800});
        Enemy* b = r.spawn(entity("t_mech_bomb5", {{"fuse", {{"seconds", 2}, {"trigger", "hit"}}}}), {940, 800});
        REQUIRE(a && b);
        CHECK(!a->mech().fuseLit);
        CHECK(r.hit(a, {1000, 795}));
        CHECK(a->mech().fuseLit && a->mech().fuseLeft < 2.0f);
        r.steps(100);
        const float before = a->mech().fuseLeft;
        CHECK(r.hit(a, {1000, 795}));
        CHECK(a->mech().fuseLeft > before);  // restarted
        CHECK(!b->mech().fuseLit);
        r.steps(260);
        CHECK(!a->alive() && b->mech().fuseLit);
    }
}

TEST_CASE("Enemy mechanics: a bouncing ball at its speed, faster up to its cap; Nova bounces off its head") {
    Room r({400, 800});
    Enemy* e = r.spawn(entity("t_mech_ball", {{"movement", "bounce"}, {"speed", 120}, {"bounce", {{"angle", 40}, {"gain", 20}, {"maxSpeed", 180}}}}), {700, 760});
    REQUIRE(e != nullptr);
    float lowest = 1e9f, highest = -1e9f;
    for (int i = 0; i < 600; ++i) {
        r.step();
        lowest = std::min(lowest, e->box.y);
        highest = std::max(highest, e->box.y);
        CHECK(e->box.x >= 299.0f && e->box.right() <= 1101.0f && e->box.y >= 599.0f && e->box.bottom() <= 800.5f);
    }
    CHECK(e->mech().bounces >= 3);
    CHECK(std::abs(e->mech().ball.length() - 180.0f) < 0.5f);  // its cap reached, never beyond
    CHECK(highest - lowest > 60.0f);
    // a still bouncer with a bouncy top: Nova falls on it and is thrown up, unhurt
    Room s({700, 700});
    Enemy* pad = s.spawn(entity("t_mech_pad", {{"movement", "bounce"}, {"speed", 0}, {"contactDamage", 2}, {"bounce", {{"bouncyTop", true}, {"boost", 400}}}}),
                         {700, 800});
    REQUIRE(pad != nullptr);
    const int health = s.p().health;
    bool thrown = false;
    for (int i = 0; i < 200 && !thrown; ++i) {
        s.step();
        thrown = s.p().vel.y < -300.0f;
    }
    CHECK(thrown && s.p().health == health);
}

TEST_CASE("Enemy mechanics: linked twins raise each other, unless both fall in time; a level's group links them") {
    Room r;
    // The level's enemies (2.180: only those count among the beaten).
    Enemy* a = r.spawn(entity("t_mech_twin", {{"link", {{"reviveSeconds", 1}}}}), {800, 800}, true, "twin_a");
    Enemy* b = r.spawn(entity("t_mech_twin", {{"link", {{"reviveSeconds", 1}}}}), {900, 800}, true, "twin_b");
    REQUIRE(a && b);
    r.step();
    CHECK(a->mech().partner == b->uid() && b->mech().partner == a->uid());
    for (int i = 0; i < 4; ++i) r.hit(a, {760, 795});
    CHECK(a->state() == EnemyState::Fallen && a->alive() && a->intangible());
    CHECK(!r.hit(a, {760, 795}));  // fallen: blows pass through it
    r.steps(120);
    CHECK(a->state() != EnemyState::Fallen && a->hp() == 4.0f);  // raised by its twin
    CHECK(r.w->stats().kills == 0);
    r.steps(80);  // past the guard of its raising
    // both within the time: their real end
    for (int i = 0; i < 4; ++i) r.hit(a, {760, 795});
    REQUIRE(a->state() == EnemyState::Fallen);
    for (int i = 0; i < 4; ++i) r.hit(b, {950, 795});
    r.steps(2);
    CHECK(!a->alive() && !b->alive() && r.w->stats().kills == 2);
    // a level's group: the two objects of « g1 » linked, the third (another group) not
    Room lv({400, 800}, {enemyObject("t1", "t_mech_twin", {700, 800}, {{"linkGroup", "g1"}}),
                         enemyObject("t2", "t_mech_twin", {1000, 800}, {{"linkGroup", "g1"}}),
                         enemyObject("t3", "t_mech_twin", {720, 800}, {{"linkGroup", "g2"}})});
    lv.steps(3);
    const Enemy* e1 = nullptr;
    const Enemy* e2 = nullptr;
    const Enemy* e3 = nullptr;
    for (const auto& e : lv.w->enemies()) {
        if (e->objectId() == "t1") e1 = e.get();
        if (e->objectId() == "t2") e2 = e.get();
        if (e->objectId() == "t3") e3 = e.get();
    }
    REQUIRE(e1 && e2 && e3);
    CHECK(e1->mech().partner == e2->uid() && e2->mech().partner == e1->uid() && e3->mech().partner == 0);
    // their beam may hurt Nova standing between them
    Room beam({850, 800});
    const int health = beam.p().health;
    beam.spawn(entity("t_mech_twin_b", {{"link", {{"beamDamage", 1}}}}), {760, 800});
    beam.spawn(entity("t_mech_twin_b", {{"link", {{"beamDamage", 1}}}}), {940, 800});
    beam.steps(30);
    CHECK(beam.p().health < health);
}

TEST_CASE("Enemy mechanics: a front guard blocks the blows from ahead, not from behind; it turns toward Nova") {
    Room r({400, 800});
    Enemy* e = r.spawn(entity("t_mech_guard", {{"hp", 5}, {"reaction", "chase"}, {"speed", 0}, {"detectionRange", 120}, {"loseRange", 900},
                                                  {"frontShield", {{"angle", 120}, {"turnSpeed", 2}}}}),
                       {700, 800}, true);
    REQUIRE(e != nullptr);
    r.steps(30);
    CHECK(std::abs(std::abs(e->mech().shieldAngle) - kPi) < 0.3f);  // toward Nova, on its left
    CHECK(!r.hit(e, {650, 795}));  // ahead: blocked
    CHECK(e->hp() == 5.0f && e->mech().blockFlash > 0.0f);
    CHECK(r.hit(e, {760, 795}));  // behind: it lands
    CHECK(e->hp() == 4.0f);
    CHECK(r.hit(e, {700, 740}));  // from above: it lands too
    // Nova goes behind it: it turns, slowly
    r.p().teleportTo({1000, 800});
    r.steps(12);
    CHECK(std::abs(e->mech().shieldAngle) > 0.8f);  // still turning
    r.steps(180);
    CHECK(std::abs(e->mech().shieldAngle) < 0.3f);
}

TEST_CASE("Enemy mechanics: a mimic looks like a pickup until Nova comes near, then shows itself") {
    Room r({400, 800});
    Enemy* e = r.spawn(entity("t_mech_mimic", {{"reaction", "chase"}, {"speed", 30}, {"disguise", {{"as", "shard"}, {"revealRange", 60}, {"anim", "attack"}}}}),
                       {700, 800});
    REQUIRE(e != nullptr);
    r.steps(120);
    CHECK(e->disguised() && !e->engaged() && std::abs(e->box.center().x - 700.0f) < 1.0f);
    const int health = r.p().health;
    r.p().teleportTo({650, 800});
    r.steps(2);
    CHECK(!e->disguised() && e->engaged());
    r.steps(200);
    CHECK(r.p().health < health || e->box.center().x < 699.0f);  // it comes for her
    // struck while disguised: it shows itself and takes the blow
    Room s({400, 800});
    Enemy* m = s.spawn(entity("t_mech_mimic2", {{"disguise", {{"as", "health_orb"}, {"anim", "attack"}}}}), {700, 800});
    CHECK(s.hit(m, {680, 795}) && !m->disguised() && m->hp() == 3.0f);
}

TEST_CASE("Enemy mechanics: a totem shields it until broken (spawned at its offset, or placed by the level)") {
    Room r({400, 800});
    Enemy* e = r.spawn(entity("t_mech_warded_x", {{"hp", 3}, {"totem", {{"id", "t_mech_totem"}, {"offset", Json::array({-60, 0})}, {"stun", 1}}}}),
                       {800, 800}, true);
    REQUIRE(e != nullptr);
    r.steps(2);
    REQUIRE(r.alive("t_mech_totem") == 1);
    Enemy* totem = nullptr;
    for (const auto& o : r.w->enemies())
        if (o->def().id == "t_mech_totem") totem = o.get();
    REQUIRE(totem != nullptr);
    CHECK(std::abs(totem->box.bottomCenter().x - 860.0f) < 1.0f);  // its offset, mirrored as it faces left: behind it
    CHECK(!r.hit(e, {760, 795}) && e->hp() == 3.0f);
    CHECK(r.hit(totem, {840, 795}));
    r.steps(2);
    CHECK(e->mech().totemBroken && e->mech().stunLeft > 0.0f);
    CHECK(r.hit(e, {760, 795}) && e->hp() == 2.0f);
    r.steps(130);
    CHECK(e->mech().stunLeft == 0.0f);
    // placed by the level: its object names the totem's object
    Room lv({400, 800}, {enemyObject("ward", "t_mech_ward_placed", {800, 800}, {{"totem", "stone"}}),
                         enemyObject("stone", "t_mech_totem", {1000, 800})});
    lv.steps(3);
    Enemy* w = nullptr;
    Enemy* stone = nullptr;
    for (const auto& o : lv.w->enemies()) {
        if (o->objectId() == "ward") w = o.get();
        if (o->objectId() == "stone") stone = o.get();
    }
    REQUIRE(w && stone);
    CHECK(lv.alive("t_mech_totem") == 1);  // none spawned beside the placed one
    CHECK(!lv.hit(w, {760, 795}));
    stone->kill(*lv.w);
    lv.steps(2);
    CHECK(lv.hit(w, {760, 795}));
}

TEST_CASE("Enemy mechanics: Nova's echo walks her path a delay behind her, and hurts") {
    Room r({500, 800});
    Enemy* e = r.spawn(entity("t_mech_echo", {{"shadow", {{"delay", 0.5}, {"destructible", false}}}}), {900, 800});
    REQUIRE(e != nullptr);
    PlayerInput right;
    right.held[static_cast<int>(Action::MoveRight)] = true;
    right.move.x = 1.0f;
    std::vector<Vec2> path;
    for (int i = 0; i < 240; ++i) {
        r.step(right);
        path.push_back(r.p().box.bottomCenter());
    }
    // where she was 60 steps (0.5 s) ago
    const Vec2 then = path[path.size() - 61];
    CHECK(std::abs(e->box.bottomCenter().x - then.x) < 0.01f && std::abs(e->box.bottomCenter().y - then.y) < 0.01f);
    CHECK(!r.hit(e, {e->center().x - 10.0f, e->center().y}));  // not destructible
    // she stops: it catches up with her and hurts her
    const int health = r.p().health;
    r.steps(120);
    CHECK(r.p().health < health);
}

TEST_CASE("Enemy mechanics: a pack leader's fall makes its pack flee, enrage or reel") {
    for (const char* effect : {"flee", "enrage", "stun"}) {
        Room r({400, 800});
        Enemy* leader = r.spawn(entity("t_mech_alpha", {{"hp", 1}, {"packLeader", {{"packId", "loups"}, {"effect", effect}, {"seconds", 2}}}}), {800, 800});
        Enemy* m1 = r.spawn(entity("t_mech_wolf", {{"packId", "loups"}, {"reaction", "chase"}}), {700, 800});
        Enemy* other = r.spawn(entity("t_mech_stray", {{"packId", "autres"}}), {900, 800});
        REQUIRE(leader && m1 && other);
        CHECK(r.hit(leader, {760, 795}));
        r.step();
        const std::string ef = effect;
        if (ef == "flee") CHECK(m1->mech().fleeLeft > 1.5f);
        if (ef == "enrage") CHECK(m1->mech().enraged && m1->def().speed > 40.0f);
        if (ef == "stun") CHECK(m1->mech().stunLeft > 1.5f);
        CHECK(other->mech().fleeLeft == 0.0f && !other->mech().enraged && other->mech().stunLeft == 0.0f);
        if (ef == "flee") {
            const float x0 = m1->center().x;
            r.steps(60);
            CHECK(m1->center().x > x0 + 5.0f);  // away from Nova (on its left)
        }
    }
}

TEST_CASE("Enemy mechanics: a power thief takes one of Nova's powers for a while; killed, it gives it back") {
    Room r({700, 800});
    const PowerDefinition* dash = content().power("dash");
    REQUIRE(dash != nullptr);
    r.p().grantPower(*dash);
    Enemy* e = r.spawn(entity("t_mech_thief", {{"contactDamage", 1}, {"stealPower", {{"seconds", 3}}}}), {700, 800});
    REQUIRE(e != nullptr);
    r.steps(5);
    CHECK(r.p().powerStolen("dash") && r.p().stolenBy() == e->uid());
    CHECK(r.p().stolenLeft() > 2.5f);
    r.p().teleportTo({400, 800});
    r.steps(400);
    CHECK(!r.p().powerStolen("dash"));  // its time over
    // taken again, then its thief killed: back at once
    r.p().teleportTo({700, 800});
    r.steps(200);
    REQUIRE(r.p().powerStolen("dash"));
    e->kill(*r.w);
    CHECK(!r.p().powerStolen("dash") && r.p().stolenLeft() == 0.0f);
}

TEST_CASE("Enemy mechanics: an element absorber heals by its element, never past its health") {
    Room r;
    Enemy* e = r.spawn(entity("t_mech_absorb", {{"hp", 6}, {"damageMultipliers", {{"projectile", -1}}}}), {900, 800});
    REQUIRE(e != nullptr);
    CHECK(r.hit(e, {950, 795}, 3.0f));
    CHECK(e->hp() == 3.0f);
    CHECK(r.hit(e, {950, 795}, 2.0f, DamageType::Projectile));
    CHECK(e->hp() == 5.0f && e->mech().healShown == 2.0f);
    CHECK(r.hit(e, {950, 795}, 4.0f, DamageType::Projectile));
    CHECK(e->hp() == 6.0f);  // clamped
}

TEST_CASE("Enemy mechanics: breakable plates take the blows first; its back is weak") {
    Room r;
    Enemy* e = r.spawn(entity("t_mech_plated", {{"hp", 3}, {"armorPlates", {{"plates", 2}, {"plateHp", 2}, {"weakBack", true}}}}), {900, 800}, true);
    REQUIRE(e != nullptr);
    for (int i = 0; i < 3; ++i) CHECK(r.hit(e, {850, 795}));  // ahead (it faces left)
    CHECK(e->hp() == 3.0f && e->mech().plates == 1);
    CHECK(r.hit(e, {950, 795}));  // its back: it lands
    CHECK(e->hp() == 2.0f && e->mech().plates == 1);
    CHECK(r.hit(e, {850, 795}));
    CHECK(e->mech().plates == 0 && e->hp() == 2.0f);
    CHECK(r.hit(e, {850, 795}));
    CHECK(e->hp() == 1.0f);
}

TEST_CASE("Enemy mechanics: out of phase, blows and shots pass through it and it does not hurt") {
    Room r({600, 800});
    Enemy* e = r.spawn(entity("t_mech_phase", {{"hp", 10}, {"phase", {{"phaseSeconds", 1}, {"cycleSeconds", 2}, {"telegraph", 0.5}}}}), {900, 800});
    REQUIRE(e != nullptr);
    // its clock: tangible the first second, intangible the next
    while (e->mech().phaseClock < 1.05f) r.step();
    CHECK(e->intangible());
    CHECK(!r.hit(e, {950, 795}) && e->hp() == 10.0f);
    CHECK(r.w->damageEnemies(e->box.expanded(4), DamageInfo{}, nullptr) == 0);
    while (e->mech().phaseClock < 2.05f) r.step();
    CHECK(!e->intangible() && r.hit(e, {950, 795}) && e->hp() < 10.0f);
}

TEST_CASE("Enemy mechanics: a magnet aura pulls Nova in (or pushes her away); its core hurts") {
    Room r({700, 800});
    r.spawn(entity("t_mech_magnet", {{"contactDamage", 0}, {"pullAura", {{"radius", 160}, {"strength", 60}, {"coreRadius", 20}, {"coreDamage", 1}}}}), {820, 800});
    const float x0 = r.p().center().x;
    const int health = r.p().health;
    r.steps(60);
    CHECK(r.p().center().x > x0 + 10.0f);
    r.steps(400);
    CHECK(r.p().health < health);  // drawn into its core
    Room s({700, 800});
    s.spawn(entity("t_mech_repel", {{"pullAura", {{"radius", 160}, {"strength", -60}}}}), {760, 800});
    const float y0 = s.p().center().x;
    s.steps(60);
    CHECK(s.p().center().x < y0 - 10.0f);
}

TEST_CASE("Enemy mechanics: the same fight twice gives the same digests at every step") {
    auto run = []() {
        Room r({600, 800});
        std::vector<uint64_t> digests;
        r.spawn(entity("t_mech_d1", {{"movement", "bounce"}, {"speed", 90}, {"bounce", {{"gain", 5}, {"maxSpeed", 140}}}}), {800, 760});
        r.spawn(entity("t_mech_d2", {{"fuse", {{"seconds", 3}, {"trigger", "spawn"}, {"chain", true}}}}), {950, 800});
        r.spawn(entity("t_mech_d3", {{"phase", {{"phaseSeconds", 0.5}, {"cycleSeconds", 1.5}}}, {"frontShield", {{"turnSpeed", 1}}}, {"reaction", "chase"}}), {700, 800});
        r.spawn(entity("t_mech_d4", {{"shadow", {{"delay", 0.4}}}}), {500, 800});
        r.spawn(entity("t_mech_d5", {{"pullAura", {{"radius", 200}, {"strength", 40}}}, {"armorPlates", {{"plates", 1}}}}), {1000, 800});
        PlayerInput right;
        right.held[static_cast<int>(Action::MoveRight)] = true;
        right.move.x = 1.0f;
        for (int i = 0; i < 900; ++i) {
            r.step(i % 200 < 100 ? right : PlayerInput{});
            digests.push_back(simulationStateHash(*r.w));
        }
        return digests;
    };
    const auto a = run(), b = run();
    REQUIRE(!a.empty());
    CHECK(a == b);
}

// ---------------------------------------------------------------------------------- the demo packages

namespace {

// Their order of publication: the totem before its chaman.
const char* kDemos[] = {"bombillon", "rebondeur", "jumeau_spectral", "templier", "coffre_affame", "totem_chaman",
                        "chaman_cendre", "ombre_de_nova", "voleur_eclat", "lance_fusees"};

std::optional<EnemyFiles> demo(const std::string& id) {
    std::string err;
    auto f = readEnemyPackage(Paths::dataDir().parent_path() / "tests" / "data" / "enemies" / (id + ".cenemy"), &err);
    if (!f) std::cout << "       " << id << " : " << err << "\n";
    return f;
}

/// Installed as entities made online, as a game downloads them (EnemyRevisionStore::checkCreated, keepCreated).
bool installDemo(ContentDatabase& c, EnemyRevisionStore& store, EnemyRefs& refs, const EnemyFiles& pkg, const std::string& id) {
    EnemyFiles f = onlineForm(pkg, id);
    EnemyRevisionFile rev;
    rev.enemyId = id;
    rev.revision = 1;
    rev.sha256 = Sha256::hex(f.enemy);
    rev.size = static_cast<int64_t>(f.enemy.size());
    rev.created = true;
    rev.animation = jstr(Json::parse(f.enemy), "animation");
    const std::string tex = jstr(Json::parse(f.animation), "texture");
    std::map<std::string, EnemyAssetFile> manifest;
    manifest[rev.animation] = {rev.animation, "animation", Sha256::hex(f.animation), static_cast<int64_t>(f.animation.size()), "/a", tex};
    manifest[tex] = {tex, "sprite", Sha256::hex(f.sprite), static_cast<int64_t>(f.sprite.size()), "/s", ""};
    refs.enemies.insert(id);
    CreatedEnemyCheck chk = EnemyRevisionStore::checkCreated(refs, rev, f.enemy, {{rev.animation, f.animation}, {tex, f.sprite}}, manifest, store.assetsDir());
    if (!chk.ok) {
        std::cout << "       " << id << " : " << chk.error << "\n";
        return false;
    }
    std::vector<EnemyAssetFile> list;
    for (const auto& [k, v] : manifest) list.push_back(v);
    store.noteAssets(list);
    std::string err;
    return store.keepCreated(c, rev, f.enemy, std::move(chk.def), &err);
}

}  // namespace

TEST_CASE("Enemy mechanics: the demo packages pass every rule in their order of publication, and play their mechanics") {
    ContentDatabase& c = content();
    EnemyRefs refs = EnemyRefs::ofGame(c);
    static EnemyRevisionStore store(Paths::userDir() / "mech_demo" / "enemies");
    store.setAssetsDir(Paths::userDir() / "online" / "enemy_assets");
    // the chaman names its totem: refused before it is published
    auto chaman = demo("chaman_cendre");
    REQUIRE(chaman.has_value());
    CHECK(says(checkEnemyPackage(refs, *chaman), "totem.id : entité « totem_chaman » inconnue"));
    for (const char* id : kDemos) {
        auto f = demo(id);
        REQUIRE(f.has_value());
        const EnemyCheck chk = checkEnemyPackage(refs, *f);
        if (!chk.ok()) std::cout << "       " << id << "\n";
        CHECK(okOr(chk));
        CHECK(chk.sheetW == chk.columns * chk.frameW && chk.sheetH == chk.rows * chk.frameH);
        CHECK(installDemo(c, store, refs, *f, id));
    }
    // each plays its mechanics in a room, Nova near
    Room r({600, 800});
    auto spawnId = [&](const std::string& id, Vec2 feet) {
        Enemy* e = r.w->spawnEnemy(id, feet, true);
        r.step();
        return e;
    };
    Enemy* bomb = spawnId("bombillon", {700, 800});
    Enemy* chest = spawnId("coffre_affame", {1000, 800});
    Enemy* shaman = spawnId("chaman_cendre", {900, 800});
    Enemy* g1 = spawnId("jumeau_spectral", {500, 700});
    Enemy* g2 = spawnId("jumeau_spectral", {560, 700});
    Enemy* knight = spawnId("templier", {450, 800});
    Enemy* ball = spawnId("rebondeur", {800, 700});
    Enemy* shade = spawnId("ombre_de_nova", {350, 800});
    Enemy* thief = spawnId("voleur_eclat", {380, 800});
    REQUIRE(bomb && chest && shaman && g1 && g2 && knight && ball && shade && thief);
    r.steps(30);
    CHECK(bomb->mech().fuseLit);
    CHECK(chest->disguised());
    CHECK(r.alive("totem_chaman") == 1 && !r.hit(shaman, {860, 795}));
    CHECK(g1->mech().partner == g2->uid());
    CHECK(ball->mech().ballStarted && ball->mech().ball.length() >= 80.0f);
    CHECK(thief->mech().plates == 2 && thief->def().packId == "bande_du_chaman");
    CHECK(shade->mech().trailCount > 0);
    (void)knight;
    r.steps(400);
    CHECK(!bomb->alive());  // it blew up
}
