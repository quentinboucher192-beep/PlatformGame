// Le Berger des lunes, the guardian of the Mer de nuages (2.237, tools/contentgen/outremonde.py): his fiche, each of his
// attacks fired and reaching Nova, « les lunes renvoyées » (his Lune lancée parried by Nova's blow comes back on him: hurt
// and stunned, « stunShooter »; his lantern hit only then, « whileStunned »), his three phases, the agnelune of his flock,
// and a fight played twice giving the same digest.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <set>
#include <string>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyMechanics.h"
#include "game/enemies/EnemyProjectiles.h"
#include "game/enemies/HitParts.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
constexpr float kDt = 1.0f / 120.0f;
constexpr float kFloor = 800.0f;

ContentDatabase& content() {
    static ContentDatabase* c = nullptr;
    if (!c) {
        c = new ContentDatabase();
        c->reload();
    }
    return *c;
}

/// A flat room 2400 px wide (a ceiling at 360), Nova standing at x 700.
struct Pasture {
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    explicit Pasture(uint64_t seed = 5) {
        res.init(nullptr, &audio);
        LevelData l = LevelData::makeEmpty("test_berger", "Test", "aethra");
        l.intro.steps.clear();
        for (auto& o : l.objects)
            if (o.type == "solid") o.rect = {0, 800, 2400, 160};
        LevelObject o;
        o.id = "ceiling";
        o.type = "solid";
        o.layer = "terrain";
        o.rect = {0, 360, 2400, 32};
        l.objects.push_back(o);
        WorldServices s{res, audio, content(), nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Arena);
        w->seedGameplay(seed);
        w->load(l);
        w->silent = true;
        w->player().spawn(*w, {700, kFloor}, false, false);
        for (int i = 0; i < 30; ++i) step();
    }
    void step(const PlayerInput& in = {}) { w->fixedUpdate(in, kDt); }
    Player& p() { return w->player(); }
    Enemy* spawn(const char* id, Vec2 feet) {
        Enemy* e = w->spawnEnemy(id, feet, true, "");
        if (e) e->alert(*w);
        step();
        return e;
    }
    bool until(const std::function<bool()>& done, float seconds, const std::function<PlayerInput()>& input = {}) {
        for (int i = 0; i < static_cast<int>(seconds * 120.0f); ++i) {
            if (done()) return true;
            step(input ? input() : PlayerInput{});
        }
        return done();
    }
    int count(const std::string& id) const {
        int n = 0;
        for (const auto& e : w->enemies())
            if (e->alive() && e->def().id == id) ++n;
        return n;
    }
    /// The live enemy shots of an attack (by its name, as the shots carry it).
    std::vector<const Projectile*> shotsOf(const std::string& attackName) const {
        std::vector<const Projectile*> v;
        for (const Projectile& q : w->projectiles())
            if (q.alive && !q.fromPlayer && q.attackName == attackName) v.push_back(&q);
        return v;
    }
};

const AttackDef* attackOf(const EnemyDefinition& d, const std::string& id) {
    for (const AttackDef& a : d.attacks)
        if (a.id == id) return &a;
    return nullptr;
}

PlayerInput pressAttack() {
    PlayerInput in;
    in.pressed[static_cast<int>(Action::Attack)] = in.held[static_cast<int>(Action::Attack)] = true;
    return in;
}

/// Forces `attack` of the Berger and steps until Nova is hurt (`hold`: Nova kept where she is each step); true if hurt.
bool reachesNova(const char* attack, Vec2 berger, float seconds, const std::function<void(Pasture&)>& each = {}) {
    Pasture r;
    Enemy* e = r.spawn("berger_des_lunes", berger);
    if (!e) return false;
    for (int i = 0; i < 30; ++i) r.step();
    r.p().setInvulnerable(0.0f);
    const int hp = r.p().health;
    if (!e->forceAttack(*r.w, attack)) return false;
    return r.until([&] { return r.p().health < hp; }, seconds, [&] {
        if (each) each(r);
        return PlayerInput{};
    });
}
}  // namespace

TEST_CASE("berger des lunes: his fiche loads, with his flock, his three phases and his parts") {
    const EnemyDefinition* b = content().enemy("berger_des_lunes");
    const EnemyDefinition* a = content().enemy("agnelune");
    CHECK(b && a);
    if (!b || !a) return;
    CHECK(b->name == "Le Berger des lunes");
    CHECK(b->isBoss);
    CHECK(b->builtin);
    CHECK(b->outremonde == "nuages" && a->outremonde == "nuages");
    CHECK(b->flying);
    CHECK(b->bossTitle == "LE BERGER DES LUNES, GARDIEN DES NUAGES");
    CHECK(b->hp >= 100.0f && b->hp <= 115.0f);  // simulation 57 (des boss plus durs, tools/contentgen/outremonde_boss_durs.py): 72 × 1.49
    CHECK(std::abs(b->enrageTime - 60.0f) < 1e-4f);  // simulation 57: the rage sooner (75 s before)
    for (const char* id : {"houlette", "lune_lancee", "ronde_du_troupeau", "sifflet", "pluie_d_etoiles", "lune_pleine"})
        CHECK(attackOf(*b, id) != nullptr);
    // Every attack is announced.
    for (const AttackDef& at : b->attacks) CHECK(at.telegraph >= 0.7f);
    const AttackDef* lune = attackOf(*b, "lune_lancee");
    CHECK(lune && lune->shot.boomerang && lune->shot.bounceOnPlayerAttack && lune->shot.stunShooter > 2.0f);
    const AttackDef* pleine = attackOf(*b, "lune_pleine");
    CHECK(pleine && pleine->shot.split > 0 && pleine->shot.splitProjectile == "eclat_lune");
    const AttackDef* ronde = attackOf(*b, "ronde_du_troupeau");
    CHECK(ronde && ronde->count == 3 && ronde->shot.orbitFirst > 0.0f);
    const AttackDef* sifflet = attackOf(*b, "sifflet");
    CHECK(sifflet && sifflet->type == AttackType::Summon && sifflet->summonId == "agnelune" && sifflet->maxSummoned == 4);
    CHECK(b->phases.size() == 3);
    if (b->phases.size() == 3) {
        CHECK(b->phases[0].name == "Le troupeau");
        CHECK(b->phases[1].name == "La transhumance");
        CHECK(b->phases[2].name == "La nuit sans lune");
        const auto has = [](const BossPhase& p, const char* id) {
            return std::find(p.attacks.begin(), p.attacks.end(), id) != p.attacks.end();
        };
        CHECK(has(b->phases[0], "lune_lancee") && !has(b->phases[0], "sifflet"));
        CHECK(has(b->phases[1], "sifflet") && !has(b->phases[1], "pluie_d_etoiles"));
        CHECK(has(b->phases[2], "pluie_d_etoiles") && has(b->phases[2], "lune_pleine"));
    }
    // The agnelune: small, three hits, flies gently at Nova.
    CHECK(std::abs(a->hp - 3.0f) < 1e-4f && a->flying && a->size.x == 12.0f && a->size.y == 12.0f && !a->isBoss);
    // His parts: the lantern only while stunned (read, and written back only when set).
    const std::string bergerId = "berger_des_lunes";
    const PartRules& parts = PartRules::of(bergerId);
    const PartRule* lanterne = parts.rule("lanterne");
    CHECK(lanterne && lanterne->role == PartRole::Weak && lanterne->whileStunned);
    const PartRule* masque = parts.rule("masque");
    CHECK(masque && masque->role == PartRole::Weak && !masque->whileStunned);
    const PartRule* houlette = parts.rule("houlette");
    CHECK(houlette && houlette->hurtDuring == std::vector<std::string>{"houlette"});
    const PartRule* cape = parts.rule("cape");
    CHECK(cape && cape->role == PartRole::Armour);
    std::string err;
    const std::string text = R"({"id": "x", "parts": {"profile": "rig", "roles": {"a": {"role": "weak", "damage": 2}}}})";
    PartRules r = PartRules::parse(Json::parse(text)["parts"]);
    CHECK(withPartRules(text, r, &err).find("whileStunned") == std::string::npos);
    r.rules[0].whileStunned = true;
    const std::string out = withPartRules(text, r, &err);
    CHECK(out.find("\"whileStunned\": true") != std::string::npos);
    CHECK(PartRules::parse(Json::parse(out)["parts"]).rules[0].whileStunned);
    // « stunShooter »: written only when set.
    CHECK(!attackOf(*b, "lune_pleine")->toJson().contains("stunShooter"));
    CHECK(lune->toJson().value("stunShooter", 0.0f) > 2.0f);
}

TEST_CASE("berger des lunes: the crook swing reaches Nova beside him") {
    CHECK(reachesNova("houlette", {780, kFloor - 10}, 3.0f));
}

TEST_CASE("berger des lunes: his thrown moon reaches Nova and comes back") {
    CHECK(reachesNova("lune_lancee", {900, kFloor - 30}, 4.0f));
}

TEST_CASE("berger des lunes: the flock's round circles him, then flies at Nova") {
    Pasture r;
    Enemy* e = r.spawn("berger_des_lunes", {950, kFloor - 60});
    CHECK(e != nullptr);
    if (!e) return;
    for (int i = 0; i < 30; ++i) r.step();
    const int hp = r.p().health;
    CHECK(e->forceAttack(*r.w, "ronde_du_troupeau"));
    CHECK(r.until([&] { return r.shotsOf("Ronde du troupeau").size() == 3; }, 2.0f));
    // They circle him first: all three near him for a moment.
    bool near = true;
    for (const Projectile* q : r.shotsOf("Ronde du troupeau")) near = near && distance(q->pos, e->center()) < 90.0f;
    CHECK(near);
    CHECK(r.until([&] { return r.p().health < hp; }, 5.0f));
}

TEST_CASE("berger des lunes: the whistle calls two agnelunes, never more than four") {
    Pasture r;
    Enemy* e = r.spawn("berger_des_lunes", {1000, kFloor - 60});
    CHECK(e != nullptr);
    if (!e) return;
    for (int i = 0; i < 30; ++i) r.step();
    CHECK(r.count("agnelune") == 0);
    CHECK(e->forceAttack(*r.w, "sifflet"));
    CHECK(r.until([&] { return r.count("agnelune") == 2; }, 3.0f));
    for (int k = 0; k < 3; ++k) {
        CHECK(r.until([&] { return e->state() != EnemyState::Attack; }, 4.0f));
        e->forceAttack(*r.w, "sifflet");
        for (int i = 0; i < 300; ++i) r.step();
    }
    CHECK(r.count("agnelune") <= 4);
    CHECK(r.count("agnelune") >= 3);
}

TEST_CASE("berger des lunes: the rain of stars falls around Nova, none on her; a step under one is a hit") {
    Pasture r;
    Enemy* e = r.spawn("berger_des_lunes", {1000, kFloor - 60});
    CHECK(e != nullptr);
    if (!e) return;
    for (int i = 0; i < 30; ++i) r.step();
    const int hp = r.p().health;
    CHECK(e->forceAttack(*r.w, "pluie_d_etoiles"));
    CHECK(r.until([&] { return !r.shotsOf("Pluie d'étoiles").empty(); }, 3.0f));
    for (int i = 0; i < 2; ++i) r.step();
    const auto stars = r.shotsOf("Pluie d'étoiles");
    CHECK(stars.size() == 4);
    const float nova = r.p().box.center().x;
    float nearest = 1e9f, under = 0.0f;
    for (const Projectile* q : stars) {
        CHECK(std::abs(q->pos.x - nova) < 140.0f);  // around her (the outer two 120 px off)
        if (std::abs(q->pos.x - nova) < nearest) {
            nearest = std::abs(q->pos.x - nova);
            under = q->pos.x;
        }
    }
    CHECK(nearest > r.p().box.w * 0.5f + 5.0f);  // none on her: standing still is safe
    // Under the nearest one: hit.
    r.p().teleportTo({under, kFloor});
    CHECK(r.until([&] { return r.p().health < hp; }, 3.0f));
}

TEST_CASE("berger des lunes: the full moon is slow and bursts into moon shards") {
    Pasture r;
    Enemy* e = r.spawn("berger_des_lunes", {1000, kFloor - 60});
    CHECK(e != nullptr);
    if (!e) return;
    for (int i = 0; i < 30; ++i) r.step();
    const int hp = r.p().health;
    CHECK(e->forceAttack(*r.w, "lune_pleine"));
    CHECK(r.until([&] { return !r.shotsOf("Lune pleine").empty(); }, 3.0f));
    bool shards = false, hit = false;
    for (int i = 0; i < 120 * 8 && !shards; ++i) {
        r.step();
        for (const Projectile& q : r.w->projectiles()) shards = shards || (q.alive && !q.fromPlayer && q.clip == "eclat_lune");
        hit = hit || r.p().health < hp;
    }
    CHECK(hit);
    CHECK(shards);
}

TEST_CASE("berger des lunes: his moon parried by Nova's blow comes back on him: hurt and stunned") {
    Pasture r;
    Enemy* e = r.spawn("berger_des_lunes", {900, kFloor - 30});
    CHECK(e != nullptr);
    if (!e) return;
    for (int i = 0; i < 30; ++i) r.step();
    const float hp = e->hp();
    CHECK(e->mech().stunLeft == 0.0f);
    CHECK(e->forceAttack(*r.w, "lune_lancee"));
    bool struck = false, parried = false;
    CHECK(r.until(
        [&] {
            for (const Projectile& q : r.w->projectiles()) parried = parried || (q.alive && q.fromPlayer && q.reflected);
            return parried;
        },
        4.0f,
        [&] {
            const auto s = r.shotsOf("Lune lancée");
            if (!struck && !s.empty() && std::abs(s.front()->pos.x - r.p().box.center().x) < 34.0f) {
                struck = true;
                return pressAttack();
            }
            return PlayerInput{};
        }));
    CHECK(parried);
    CHECK(r.until([&] { return e->hp() < hp; }, 3.0f));
    CHECK(e->mech().stunLeft > 2.0f);
    CHECK(e->state() == EnemyState::Hurt);
    CHECK(e->currentAttack() == nullptr);
    // He reels 2.5 s, then fights again.
    CHECK(r.until([&] { return e->mech().stunLeft <= 0.0f; }, 3.0f));
    CHECK(e->alive());
}

TEST_CASE("berger des lunes: by his parts, his lantern is hit only while he is stunned") {
    Pasture r;
    Enemy* e = r.spawn("berger_des_lunes", {1000, kFloor - 60});
    CHECK(e != nullptr);
    if (!e) return;
    for (int i = 0; i < 30; ++i) r.step();
    CHECK(fightsByParts(*e, *r.w));
    if (!fightsByParts(*e, *r.w)) return;
    // Small blows all over him, in the same pose: the lantern never, then (stunned) somewhere, × 2.
    auto scan = [&] {
        std::set<std::string> found;
        float mult = 0.0f;
        const Rect b = e->box;
        for (float y = b.y - 80.0f; y < b.bottom() + 20.0f; y += 4.0f)
            for (float x = b.x - 80.0f; x < b.right() + 80.0f; x += 4.0f)
                if (auto hit = partHitBy(*e, Rect{x, y, 4.0f, 4.0f})) {
                    found.insert(hit->name);
                    if (hit->name == "lanterne") mult = hit->damage;
                }
        return std::make_pair(found, mult);
    };
    const auto calm = scan();
    CHECK(!calm.first.empty());
    CHECK(!calm.first.count("lanterne"));
    CHECK(calm.first.count("masque"));
    e->mech().stunLeft = 1.0f;
    const auto reeling = scan();
    CHECK(reeling.first.count("lanterne"));
    CHECK(reeling.second == 2.0f);
    e->mech().stunLeft = 0.0f;
}

TEST_CASE("berger des lunes: an ordinary parried shot hurts its shooter without stunning it") {
    // stunShooter is the Berger's own: his Lune pleine (no parry) and a shot without the rule leave the stun alone.
    Pasture r;
    Enemy* e = r.spawn("berger_des_lunes", {900, kFloor - 30});
    CHECK(e != nullptr);
    if (!e) return;
    Projectile q;
    q.pos = q.prevPos = e->center() + Vec2{-60.0f, 0.0f};
    q.vel = {200.0f, 0.0f};
    q.fromPlayer = true;
    q.reflected = true;
    q.damage = 2.0f;
    q.life = 2.0f;
    r.w->spawnProjectile(q);
    const float hp = e->hp();
    CHECK(r.until([&] { return e->hp() < hp; }, 2.0f));
    CHECK(e->mech().stunLeft == 0.0f);
}

TEST_CASE("berger des lunes: his phases follow his health, the whistle's flock at the second") {
    Pasture r;
    Enemy* e = r.spawn("berger_des_lunes", {1000, kFloor - 60});
    CHECK(e != nullptr);
    if (!e) return;
    for (int i = 0; i < 30; ++i) r.step();
    CHECK(e->phaseIndex() == 0);
    auto hit = [&](float amount) {
        DamageInfo d;
        d.amount = amount;
        d.type = DamageType::Melee;
        d.source = e->center() + Vec2{-20.0f, 0.0f};
        d.fromPlayer = true;
        for (int i = 0; i < 120 && !e->takeDamage(*r.w, d); ++i) r.step();
        for (int i = 0; i < 10; ++i) r.step();
    };
    const float max = e->hp();
    hit(max * 0.36f);
    CHECK(r.until([&] { return e->phaseIndex() == 1; }, 3.0f));
    CHECK(r.until([&] { return r.count("agnelune") >= 1; }, 3.0f));  // summonOnEnter: his flock comes running
    for (int k = 0; k < 10 && e->hpRatio() > 0.3f; ++k) hit(max * 0.1f);
    CHECK(e->hpRatio() <= 0.3f);
    CHECK(r.until([&] { return e->phaseIndex() == 2; }, 3.0f));
    CHECK(e->alive());
}

TEST_CASE("berger des lunes: an agnelune drifts to Nova, hurts her by touch and dies in three hits") {
    Pasture r;
    Enemy* a = r.spawn("agnelune", {820, kFloor - 40});
    CHECK(a != nullptr);
    if (!a) return;
    const int hp = r.p().health;
    const float far = distance(a->center(), r.p().box.center());
    const bool touched = r.until([&] { return r.p().health < hp; }, 8.0f);
    if (!touched) std::printf("agnelune %.1f %.1f (from %.1f) state %d\n", a->center().x, a->center().y, far, static_cast<int>(a->state()));
    CHECK(touched);
    int blows = 0;
    while (a->alive() && blows < 10) {
        DamageInfo d;
        d.amount = 1.0f;
        d.type = DamageType::Melee;
        d.source = r.p().box.center();
        d.fromPlayer = true;
        if (a->takeDamage(*r.w, d)) ++blows;
        for (int i = 0; i < 40; ++i) r.step();
    }
    CHECK(!a->alive());
    CHECK(blows == 3);
}

TEST_CASE("berger des lunes: a fight played twice gives the same digest") {
    auto fight = [] {
        Pasture r(9);
        Enemy* e = r.spawn("berger_des_lunes", {1000, kFloor - 60});
        if (!e) return uint64_t{0};
        for (int i = 0; i < 120 * 20; ++i) {
            PlayerInput in;
            const int beat = (i / 90) % 4;
            const float dir = beat == 0 ? 1.0f : beat == 2 ? -1.0f : 0.0f;
            in.move = {dir, 0.0f};
            if (dir != 0.0f) in.held[static_cast<int>(dir < 0 ? Action::MoveLeft : Action::MoveRight)] = true;
            if (i % 50 == 0) in.pressed[static_cast<int>(Action::Attack)] = in.held[static_cast<int>(Action::Attack)] = true;
            if (i % 140 == 70) in.pressed[static_cast<int>(Action::Jump)] = in.held[static_cast<int>(Action::Jump)] = true;
            r.step(in);
        }
        return simulationStateHash(*r.w);
    };
    const uint64_t a = fight();
    CHECK(a != 0);
    CHECK(a == fight());
}
