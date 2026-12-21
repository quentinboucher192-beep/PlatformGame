// Automated checks of the Pyralis levels (2.185: the planet redone with secret walls, rooms and
// worlds): every relic, heart, shard and secret room can be reached and left again, every hollow
// wall lets Nova through, every portal sends her out of its twin, arenas lock then open, bosses
// wake, go through their phases, die and open the way, and the exit completes the level. The
// main route itself is checked by the shortcut detector (tests/test_level_shortcuts.cpp) and the
// rising lava of the tower by tests/test_level_challenges.cpp.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"
#include "game/gameplay/entities/Mechanics8.h"
#include "game/levels/LevelAnalyzer.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
constexpr float T = 16.0f;
constexpr float DT = 1.0f / 120.0f;

struct PyRun {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    PyRun(const char* id, float tx, float ty, std::initializer_list<const char*> extra = {}) {
        content.reload();
        res.init(nullptr, &audio);
        auto level = content.loadLevel(id);
        CHECK(level.has_value());
        level->intro.steps.clear();
        WorldServices s{res, audio, content, nullptr, 0.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Play);
        w->load(*level);
        w->autoPowerChoice = 1;  // full power slots: take the tablet, leave the first power
        // The zone tests start anywhere: they get the powers of the level's stations (2.3 power slots).
        for (const auto& so : w->level().objects)
            if (so.type == "power_unlock" && so.id.rfind("station_", 0) == 0)
                if (const PowerDefinition* sd = w->content().power(so.propStr("power"))) w->player().grantPower(*sd);
        if (tx < 0.0f)  // the level's start
            for (const auto& so : w->level().objects)
                if (so.type == "player_start") tx = so.rect.bottomCenter().x / T, ty = so.rect.bottom() / T;
        w->startAt({tx * T, ty * T});
        x0 = tx;
        for (const char* p : extra) w->player().grantPower(*content.power(p));
        for (int i = 0; i < 20; ++i) w->fixedUpdate(PlayerInput{}, DT);  // settle
    }
    ~PyRun() {
        if (std::getenv("PYTIME"))
            std::printf("  [time] %s from x=%.0f: %.1f s of level time\n", w->level().id.c_str(), x0, w->timer().elapsed());
    }
    float x0 = 0.0f;
    Player& p() { return w->player(); }
    void play(int steps, const std::function<PlayerInput(Player&, int)>& ctrl) {
        for (int i = 0; i < steps; ++i) w->fixedUpdate(ctrl(p(), i), DT);
    }
    /// Same, keeping the player invulnerable (enemies and hazards are not under test).
    void playSafe(int steps, const std::function<PlayerInput(Player&, int)>& ctrl) {
        static const bool trace = std::getenv("PYTRACE") != nullptr;
        for (int i = 0; i < steps; ++i) {
            p().setInvulnerable(1.0f);
            PlayerInput pi = ctrl(p(), i);
            w->fixedUpdate(pi, DT);
            if (trace && i % 12 == 0)
                std::printf("  t%4d x=%7.2f feet=%6.2f v=(%6.1f,%6.1f) g=%d mp=%d st=%d in[R%d L%d J%d I%d]\n", i,
                            p().box.center().x / T, p().box.bottom() / T, p().vel.x, p().vel.y, p().grounded(),
                            p().movementPower() != nullptr, static_cast<int>(p().state()),
                            pi.isHeld(Action::MoveRight), pi.isHeld(Action::MoveLeft), pi.isHeld(Action::Jump),
                            pi.isPressed(Action::Interact));
        }
    }
    float feet() { return p().box.bottom() / T; }
    float x() { return p().box.center().x / T; }
    int aliveAwake() {
        int n = 0;
        for (auto& e : w->enemies()) n += e->alive() && !e->dormant() ? 1 : 0;
        return n;
    }
};

/// dir: -1 left, 0 none, 1 right. down: hold Down.
PlayerInput in(int dir, std::initializer_list<Action> pressed = {}, std::initializer_list<Action> held = {},
               bool down = false) {
    PlayerInput i;
    if (dir > 0) {
        i.held[static_cast<int>(Action::MoveRight)] = true;
        i.move.x = 1.0f;
    } else if (dir < 0) {
        i.held[static_cast<int>(Action::MoveLeft)] = true;
        i.move.x = -1.0f;
    }
    if (down) {
        i.held[static_cast<int>(Action::MoveDown)] = true;
        i.move.y = 1.0f;
    }
    for (Action a : pressed) i.pressed[static_cast<int>(a)] = i.held[static_cast<int>(a)] = true;
    for (Action a : held) i.held[static_cast<int>(a)] = true;
    return i;
}

PlayerInput pound() { return in(0, {Action::Attack}, {}, true); }

/// Jump, then ground pound near the apex; returns once landed (or after max steps).
void jumpAndPound(PyRun& r, int dir = 0) {
    r.playSafe(1, [&](Player&, int) { return in(dir, {Action::Jump}); });
    r.playSafe(30, [&](Player&, int) { return in(dir, {}, {Action::Jump}); });
    r.playSafe(1, [&](Player&, int) { return pound(); });
    r.playSafe(240, [&](Player&, int) { return PlayerInput{}; });
}

/// Kills every awake enemy (arena waves) and lets the arena advance.
void clearWaves(PyRun& r, int waves) {
    for (int wave = 0; wave < waves; ++wave) {
        DamageInfo d;
        d.amount = 100;
        d.type = DamageType::ChargeShot;
        d.fromPlayer = true;
        for (auto& e : r.w->enemies())
            if (e->alive() && !e->dormant()) {
                d.source = e->center() + Vec2{0, -40};
                e->takeDamage(*r.w, d);
                if (e->alive()) e->kill(*r.w);
            }
        r.playSafe(300, [&](Player&, int) { return PlayerInput{}; });
    }
}

/// Damages the boss until it dies; returns the highest phase index reached.
int fightBoss(PyRun& r) {
    Enemy* boss = r.w->activeBoss();
    CHECK(boss != nullptr);
    if (!boss) return -1;
    CHECK(boss->def().isBoss);
    int maxPhase = 0;
    for (int hit = 0; hit < 300 && boss && boss->alive(); ++hit) {
        DamageInfo d;
        d.amount = 2;
        d.type = DamageType::Wave;
        d.fromPlayer = true;
        d.source = boss->center() - Vec2{30, 0};
        boss->takeDamage(*r.w, d);
        r.play(30, [&](Player& p, int) {
            p.setInvulnerable(1.0f);
            p.health = std::max(p.health, 5);
            return PlayerInput{};
        });
        maxPhase = std::max(maxPhase, boss->phaseIndex());
        boss = r.w->activeBoss();
    }
    CHECK(r.w->activeBoss() == nullptr);
    return maxPhase;
}

/// Level entity of a given type whose authored rectangle contains (x, y) tiles.
LevelEntity* findEntity(PyRun& r, const char* type, float x, float y) {
    for (const auto& o : r.w->level().objects)
        if (o.type == type && o.rect.contains({x * T, y * T})) return r.w->entity(o.id);
    return nullptr;
}

/// Turns to face `dir` without moving much, then stands still.
void face(PyRun& r, int dir) {
    r.playSafe(2, [&](Player&, int) { return in(dir); });
    r.playSafe(30, [&](Player&, int) { return PlayerInput{}; });
}

/// Holds Attack long enough for a full charge, then releases (fires the charged shot).
void chargeShot(PyRun& r) {
    r.playSafe(1, [&](Player&, int) { return in(0, {Action::Attack}); });
    r.playSafe(115, [&](Player&, int) { return in(0, {}, {Action::Attack}); });
    r.playSafe(150, [&](Player&, int) { return PlayerInput{}; });
}

void waveShot(PyRun& r) {
    r.playSafe(1, [&](Player&, int) { return in(0, {Action::Wave}); });
    r.playSafe(150, [&](Player&, int) { return PlayerInput{}; });
}

/// Runs right, jumps at xJump, hovers in the updraft centred on xCol until the feet are above
/// yTop, then glides right and lets go over xLand. Returns true if the column top was reached.
bool rideUpdraft(PyRun& r, float xJump, float xCol, float yTop, float xLand, int steps = 1800) {
    int phase = 0;
    r.playSafe(steps, [&](Player& p, int) {
        float cx = p.box.center().x / T;
        if (phase == 0) {
            if (cx > xJump) {
                phase = 1;
                return in(1, {Action::Jump});
            }
            return in(1);
        }
        if (phase == 1) {
            if (p.box.bottom() < yTop * T) phase = 2;
            return in(cx < xCol - 0.5f ? 1 : (cx > xCol + 0.5f ? -1 : 0), {}, {Action::Jump});
        }
        if (cx > xLand) return PlayerInput{};
        return in(1, {}, {Action::Jump});
    });
    return phase == 2;
}

/// Rides the moving platform found at (px, py) until its right edge passes `edge`, then runs right
/// (jumping) onto the next ground. Stops once grounded beyond `stopX`.
void rideRaft(PyRun& r, float px, float py, float edge, float stopX, bool jump = false, int steps = 2400) {
    LevelEntity* raft = findEntity(r, "moving_platform", px, py);
    CHECK(raft != nullptr);
    if (!raft) return;
    bool go = false;
    r.playSafe(steps, [&](Player& p, int) {
        float cx = p.box.center().x / T;
        if (!go && raft->box.right() > edge * T) go = true;
        if (p.grounded() && cx > stopX) return PlayerInput{};
        if (!go) {
            // stay centred on the raft
            float rc = raft->box.center().x / T;
            return in(cx < rc - 0.4f ? 1 : (cx > rc + 0.4f ? -1 : 0));
        }
        if (jump && p.grounded() && p.groundCollider() != 0 && r.w->physics().get(p.groundCollider()) &&
            r.w->physics().get(p.groundCollider())->dynamic)
            return in(1, {Action::Jump}, {Action::Jump});
        return in(1, {}, {Action::Jump});
    });
}

/// Fires the grapple at successive anchors (retrying until each pull starts), holding `dir`;
/// stops once grounded beyond stopX. Returns the number of pulls.
int grappleChain(PyRun& r, int pulls, float startX, float stopX, int dir = 1, int steps = 1800,
                 bool doubleJumpAfter = false, int afterDir = 0) {
    int grabs = 0;
    bool wasFree = true, dj = false;
    float releaseX = -1e9f;
    r.playSafe(steps, [&](Player& p, int i) {
        bool free = p.movementPower() == nullptr;
        float cx = p.box.center().x / T;
        if (wasFree && !free) ++grabs;
        if (!wasFree && free) releaseX = cx;
        wasFree = free;
        // Like a player: wait until past the anchor just left before aiming at the next one.
        bool past = grabs == 0 ? (dir > 0 ? p.box.right() > startX * T : p.box.x < startX * T)
                               : (dir > 0 ? cx > releaseX + 3.5f : cx < releaseX - 3.5f) || std::abs(p.vel.x) < 20.0f;
        if (free && grabs < pulls && i % 4 == 0 && past) return in(dir, {Action::Interact});
        int d = (afterDir != 0 && free && grabs == pulls) ? afterDir : dir;
        if (p.grounded() && (d > 0 ? cx > stopX : cx < stopX)) return PlayerInput{};
        if (doubleJumpAfter && free && grabs == pulls && !dj && !p.grounded() && p.vel.y > -40.0f) {
            dj = true;
            return in(d, {Action::Jump}, {Action::Jump});
        }
        return in(d, {}, dj && p.vel.y < 0.0f ? std::initializer_list<Action>{Action::Jump}
                                              : std::initializer_list<Action>{});
    });
    return grabs;
}

void reachExit(PyRun& r, int dir = 1) {
    CHECK(r.w->state() == WorldState::Playing);
    r.playSafe(480, [&](Player&, int) { return in(dir); });
    CHECK(r.w->state() == WorldState::Outro || r.w->state() == WorldState::Completed);
    r.play(1500, [&](Player&, int) { return PlayerInput{}; });
    CHECK(r.w->state() == WorldState::Completed);
}

const char* const kPyralis[] = {"pyralis_01", "pyralis_02", "pyralis_03", "pyralis_04"};

std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == sep) {
            if (!cur.empty()) out.push_back(cur);
            cur.clear();
        } else if (c != ' ') {
            cur += c;
        }
    }
    if (!cur.empty()) out.push_back(cur);
    return out;
}

const LevelObject* objectOf(const LevelData& level, const char* type) {
    for (const auto& o : level.objects)
        if (o.type == type) return &o;
    return nullptr;
}

bool isBossArena(const LevelData& level, const LevelObject& zone) {
    for (const auto& id : split(zone.propStr("waves"), ','))
        for (const auto& wave : split(id, ';'))
            for (const auto& o : level.objects)
                if (o.id == wave && o.prop<bool>("boss", false)) return true;
    return false;
}

bool doorsOpen(PyRun& r, const LevelObject& zone) {
    for (const auto& id : split(zone.propStr("doors"), ','))
        if (auto* d = dynamic_cast<DoorEntity*>(r.w->entity(id)); d && !d->isOpen()) return false;
    return true;
}
}  // namespace

TEST_CASE("pyralis (2.185): every relic, heart, shard and secret room is reached from the start, and the exit from each secret") {
    ContentDatabase content;
    content.reload();
    for (const char* id : kPyralis) {
        auto level = content.loadLevel(id);
        CHECK(level.has_value());
        if (!level) continue;
        const LevelObject* start = objectOf(*level, "player_start");
        const LevelObject* exit = objectOf(*level, "exit");
        CHECK(start && exit);
        if (!start || !exit) continue;
        std::vector<Vec2> spots;
        std::vector<std::string> names;
        int secrets = 0, relics = 0, hearts = 0;
        for (const auto& o : level->objects) {
            const bool room = o.type == "secret_area";
            if (!room && o.type != "relic" && o.type != "heart_container" && o.type != "shard") continue;
            secrets += room;
            relics += o.type == "relic";
            hearts += o.type == "heart_container";
            spots.push_back(room ? o.rect.bottomCenter() + Vec2{0.0f, -1.0f} : o.rect.bottomCenter());
            names.push_back(o.type + " " + o.id);
        }
        const auto from = routesFrom(*level, content, start->rect.bottomCenter(), spots);
        int missed = 0;
        for (size_t i = 0; i < spots.size(); ++i) {
            if (std::isfinite(from[i])) continue;
            ++missed;
            std::printf("  %s : %s (%.0f, %.0f) hors d'atteinte\n", id, names[i].c_str(), spots[i].x / T, spots[i].y / T);
        }
        CHECK(missed == 0);
        // No trap: from every relic, heart and secret room, the exit can still be reached.
        int stuck = 0;
        for (size_t i = 0; i < spots.size(); ++i) {
            if (names[i].rfind("shard", 0) == 0) continue;
            if (std::isfinite(routesFrom(*level, content, spots[i], {exit->rect.bottomCenter()})[0])) continue;
            ++stuck;
            std::printf("  %s : pas de sortie depuis %s\n", id, names[i].c_str());
        }
        CHECK(stuck == 0);
        std::printf("  %s : %d salles secrètes, %d reliques, %d cœurs, %zu objets vérifiés\n", id, secrets, relics, hearts, spots.size());
        CHECK(secrets >= 4);
        const bool tower = std::string(id) == "pyralis_04";
        CHECK(relics == 3);  // the planet's relics (tests/test_level_noyau.cpp counts them for the star; 2.186: the tower's too)
        CHECK(hearts >= (tower ? 0 : 1));
    }
}

TEST_CASE("pyralis (2.185): every hollow wall lets Nova through, into a secret room") {
    for (const char* id : kPyralis) {
        PyRun r(id, -1.0f, 0.0f);
        int walls = 0;
        for (const auto& o : r.w->level().objects) {
            if (o.type != "solid" || !o.prop<bool>("secret", false)) continue;
            ++walls;
            CHECK(!o.prop<bool>("collision", true));
            bool room = false, portal = false;
            for (const auto& a : r.w->level().objects) {
                room = room || (a.type == "secret_area" && a.rect.intersects(o.rect));
                portal = portal || (a.type == "portal" && a.rect.intersects(o.rect));
            }
            CHECK(room);
            if (portal) continue;  // it hides a portal: she is sent on (the portal test checks where)
            // Standing inside it, she is not pushed out (no collider).
            const Vec2 feet = o.rect.bottomCenter();
            r.p().teleportTo(feet);
            r.playSafe(10, [&](Player&, int) { return PlayerInput{}; });
            const bool inside = std::abs(r.p().box.center().x - feet.x) < o.rect.w * 0.5f + 2.0f;
            if (!inside) std::printf("  %s : mur creux %s repousse Nova (x=%.1f)\n", id, o.id.c_str(), r.x());
            CHECK(inside);
        }
        std::printf("  %s : %d murs creux\n", id, walls);
        CHECK(walls >= 3);
    }
}

TEST_CASE("pyralis (2.185): every portal sends Nova out of its twin") {
    // 2.186: a third pair in the first two levels and one in the tower, each hidden in a hollow wall
    for (auto [id, pairs] : std::initializer_list<std::pair<const char*, int>>{
             {"pyralis_01", 3}, {"pyralis_02", 3}, {"pyralis_03", 2}, {"pyralis_04", 1}}) {
        PyRun r(id, -1.0f, 0.0f);
        const Vec2 away = objectOf(r.w->level(), "player_start")->rect.bottomCenter();
        int portals = 0;
        for (const auto& o : r.w->level().objects) {
            if (o.type != "portal") continue;
            ++portals;
            const LevelObject* twin = nullptr;
            for (const auto& t : r.w->level().objects)
                if (t.type == "portal" && t.id == o.propStr("link")) twin = &t;
            CHECK(twin != nullptr);
            if (!twin) continue;
            r.p().teleportTo(away);
            r.playSafe(3, [&](Player&, int) { return PlayerInput{}; });
            r.p().teleportTo(o.rect.bottomCenter());
            r.playSafe(3, [&](Player&, int) { return PlayerInput{}; });
            const Vec2 out = twin->rect.bottomCenter();
            const bool there = std::abs(r.p().box.center().x - out.x) < 2.0f * T && std::abs(r.p().box.bottom() - out.y) < 3.0f * T;
            if (!there) std::printf("  %s : le portail %s laisse Nova en (%.1f, %.1f)\n", id, o.id.c_str(), r.x(), r.feet());
            CHECK(there);
        }
        CHECK(portals == 2 * pairs);  // a hidden world: in by one pair, back by the other
        CHECK(r.w->level().worlds.size() == (std::string(id) == "pyralis_04" ? 0u : 2u));
    }
}

TEST_CASE("pyralis (2.185): the ambush arenas lock, send their waves, then open") {
    int arenas = 0;
    for (const char* id : {"pyralis_01", "pyralis_02", "pyralis_03"}) {
        ContentDatabase content;
        content.reload();
        auto level = content.loadLevel(id);
        if (!level) continue;
        for (const auto& zone : level->objects) {
            if (zone.type != "combat_zone" || isBossArena(*level, zone)) continue;
            ++arenas;
            PyRun r(id, (zone.rect.x + zone.rect.w * 0.5f) / T, zone.rect.bottom() / T);
            r.playSafe(90, [&](Player&, int) { return PlayerInput{}; });
            CHECK(r.aliveAwake() > 0);
            CHECK(!doorsOpen(r, zone));
            for (int round = 0; round < 8 && !doorsOpen(r, zone); ++round) clearWaves(r, 1);
            if (!doorsOpen(r, zone)) std::printf("  %s : l'arène %s reste fermée\n", id, zone.id.c_str());
            CHECK(doorsOpen(r, zone));
        }
    }
    CHECK(arenas == 3);
}

TEST_CASE("pyralis (2.185): each boss wakes, goes through its phases, dies and opens the way") {
    for (const char* id : {"pyralis_01", "pyralis_02", "pyralis_03"}) {
        ContentDatabase content;
        content.reload();
        auto level = content.loadLevel(id);
        if (!level) continue;
        int bosses = 0;
        for (const auto& zone : level->objects) {
            if (zone.type != "combat_zone" || !isBossArena(*level, zone)) continue;
            ++bosses;
            PyRun r(id, (zone.rect.x + 4.0f * T) / T, zone.rect.bottom() / T);
            for (int i = 0; i < 120 * 10 && !r.w->activeBoss(); ++i) r.playSafe(1, [&](Player&, int) { return in(1); });
            CHECK(r.w->activeBoss() != nullptr);
            const int phase = fightBoss(r);
            std::printf("  %s : boss, phase atteinte %d\n", id, phase);
            CHECK(phase >= 2);
            r.playSafe(600, [&](Player&, int) { return PlayerInput{}; });
            CHECK(doorsOpen(r, zone));
        }
        CHECK(bosses == 1);
    }
}

TEST_CASE("pyralis (2.185): walking into the exit completes each level") {
    for (const char* id : {"pyralis_01", "pyralis_02", "pyralis_03"}) {
        ContentDatabase content;
        content.reload();
        auto level = content.loadLevel(id);
        if (!level) continue;
        const LevelObject* exit = objectOf(*level, "exit");
        CHECK(exit != nullptr);
        if (!exit) continue;
        PyRun r(id, exit->rect.x / T - 2.0f, exit->rect.bottom() / T);
        reachExit(r, 1);
    }
}

TEST_CASE("pyralis (2.185): a raft woken by a receptor waits at its quay and carries Nova across at once") {
    struct Raft {
        const char* level;
        float x, y, landing;  // the raft's start (left edge, top) and the far landing's left edge, tiles
    };
    for (const Raft& c : {Raft{"pyralis_02", 98, 54, 122}, Raft{"pyralis_02", 324, 42, 346}}) {
        PyRun r(c.level, c.x + 2.0f, c.y, {"charge_shot"});
        LevelEntity* raft = findEntity(r, "moving_platform", c.x + 1.0f, c.y + 0.5f);
        CHECK(raft != nullptr);
        if (!raft) continue;
        face(r, 1);
        const float x0 = raft->box.x;
        chargeShot(r);  // from the raft itself (the shot flies a while)
        for (int i = 0; i < 360 && raft->box.x < x0 + 2.0f * T; ++i) r.playSafe(1, [&](Player&, int) { return PlayerInput{}; });
        std::printf("  %s : radeau de %.0f, parti de %.1f tuiles après le tir\n", c.level, c.x, (raft->box.x - x0) / T);
        CHECK(raft->box.x > x0 + 2.0f * T);
        rideRaft(r, c.x + 1.0f, c.y + 0.5f, c.landing - 0.5f, c.landing + 1.0f);
        CHECK(r.p().grounded());
        CHECK(r.p().box.center().x / T > c.landing + 1.0f);
    }
}

TEST_CASE("pyralis (2.185): the foundry's timed lever opens the grate long enough to run through it") {
    PyRun r("pyralis_03", 389.5f, 56.0f);
    r.playSafe(1, [&](Player&, int) { return in(0, {Action::Interact}); });
    int steps = 0;
    r.playSafe(120 * 6, [&](Player& p, int i) {
        if (p.box.x / T > 402.5f) return PlayerInput{};
        steps = i;
        return in(1, {}, {}, false);
    });
    std::printf("  pyralis_03 : grille franchie %.2f s après le levier\n", steps / 120.0);
    CHECK(r.p().box.x / T > 402.5f);  // through the grate (x 401), into the vertical forge
    CHECK(steps < 120 * 3);
}

TEST_CASE("pyralis (2.185): the vertical forge's vent leads to the station's dash tablet, then the crystal wall") {
    PyRun r("pyralis_03", 404.5f, 56.0f);
    r.p().clearPowers();
    for (const char* id : {"grapple", "glide", "shield", "teleport"}) r.p().grantPower(*r.content.power(id));
    float tx = 0.0f;
    for (const auto& o : r.w->level().objects)
        if (o.type == "power_unlock" && o.propStr("power") == "dash" && o.rect.x / T > 405.0f && o.rect.x / T < 420.0f) tx = o.rect.center().x / T;
    CHECK(tx > 0.0f); if (tx <= 0.0f) return;
    // into the vent, gliding up, onto the forge floor; then a hop under the tablet
    bool landed = false;
    r.playSafe(120 * 6, [&](Player& p, int i) {
        const float x = p.box.center().x / T;
        if (r.p().hasPower("dash")) return PlayerInput{};
        if (!landed) {
            landed = p.grounded() && x > 410.0f && i > 30;
            if (i < 2) return in(1, {Action::Jump}, {Action::Jump});
            return in((p.box.bottom() / T < 28.0f && x < 411.0f) || x < 407.0f ? 1 : 0, {}, {Action::Jump});
        }
        const int dir = x < tx - 0.3f ? 1 : (x > tx + 0.3f ? -1 : 0);
        return dir == 0 && p.grounded() ? in(0, {Action::Jump}, {Action::Jump}) : in(dir);
    });
    std::printf("  pyralis_03 : tablette Dash en x %.1f, %s (Nova en x %.1f)\n", tx, r.p().hasPower("dash") ? "prise" : "manquée", r.x());
    CHECK(r.p().hasPower("dash"));
    // and the Dash breaks the crystal wall a few steps on
    r.playSafe(120 * 3, [&](Player& p, int i) { return p.box.center().x / T > 422.0f ? PlayerInput{} : in(1, i % 30 == 0 ? std::initializer_list<Action>{Action::Dash} : std::initializer_list<Action>{}); });
    std::printf("  pyralis_03 : après le mur de cristal x %.1f\n", r.x());
    CHECK(r.x() > 422.0f);
}

TEST_CASE("pyralis (2.186): every pipe takes Nova out of its twin, every vine grows up a free column") {
    for (const char* id : kPyralis) {
        PyRun r(id, -1.0f, 0.0f);
        int pipes = 0, vines = 0;
        for (const auto& o : r.w->level().objects) {
            if (o.type == "pipe" && !o.propStr("link").empty()) {
                ++pipes;
                const LevelObject* twin = nullptr;
                for (const auto& t : r.w->level().objects)
                    if (t.id == o.propStr("link")) twin = &t;
                CHECK(twin != nullptr);
                if (!twin) continue;
                r.p().teleportTo({o.rect.center().x, o.rect.y});
                r.playSafe(20, [&](Player&, int) { return PlayerInput{}; });  // on its mouth, Down not yet held
                r.playSafe(150, [&](Player&, int) {
                    PlayerInput in;
                    in.held[static_cast<int>(Action::MoveDown)] = true;
                    in.move.y = 1.0f;
                    return in;
                });
                const bool there = std::abs(r.p().box.center().x - twin->rect.center().x) < T &&
                                   std::abs(r.p().box.bottom() - twin->rect.y) < 0.5f * T;
                if (!there) std::printf("  %s : le tuyau %s laisse Nova en (%.1f, %.1f)\n", id, o.id.c_str(), r.x(), r.feet());
                CHECK(there);
            }
            if (o.type == "hit_block" && o.propStr("contents") == "vine") {
                ++vines;
                auto* b = dynamic_cast<HitBlockEntity*>(r.w->entity(o.id));
                CHECK(b != nullptr);
                if (!b) continue;
                r.w->powerHit("bump", o.rect);
                r.playSafe(600, [&](Player&, int) { return PlayerInput{}; });
                const Rect vine = b->vineRect();
                CHECK(std::abs(vine.h - o.prop<int>("count", 1) * T) < 0.5f);
                for (const auto& s : r.w->level().objects)  // nothing solid in its way: Nova climbs all of it
                    if (s.type == "solid" && s.prop<bool>("collision", true) && s.rect.intersects(vine.expanded(-1.0f))) {
                        std::printf("  %s : la liane %s traverse %s\n", id, o.id.c_str(), s.id.c_str());
                        CHECK(false);
                    }
            }
        }
        std::printf("  %s : %d tuyaux, %d lianes\n", id, pipes, vines);
        CHECK(pipes == 2);
        CHECK(vines == (std::string(id) == "pyralis_01" ? 0 : 1));
    }
}
