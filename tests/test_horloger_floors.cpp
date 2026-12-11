// Raid « L'HORLOGER », HORLOGER_REVISION 2 (docs/HORLOGER.md §17, docs/RAIDS.md « Les alliés à terre sur les cartes »):
//
// * The floors: in a world with floors (GameWorld::setFloors, its grid's), an enemy — a mini-boss too — only takes a
//   player of its floor as its target and only hurts one; nobody of its floor: it aims at nobody (it keeps its post); its
//   shots die when they leave its floor (through a well, a lift's shaft, a gap: by height) and pass players of another.
// * The finite foes (GameWorld::setFiniteFoes): a mission's waves are those of its list, each once (sized for the players
//   in play), never in a loop; a loop's turn brings its living enemies back to their place, never the dead; a summoner
//   summons no more than its budget in its whole life. Worlds without them (the campaign's Horlogerie, solo, cooperation,
//   Asterion) as before (tests/test_clockwork.cpp, test_determinism).
// * The maps: an ally down (« À TERRE », awaiting its revival) has its mark at its soul, blinking in its colour, and an
//   arrow at the map's edge toward it when out of its window; the legends (« À terre » among them) measured, never one
//   item over another nor over the title (1280 × 720, 1920 × 1080, French and English).

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/core/Scene.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/ClockworkEntities.h"
#include "game/gameplay/entities/Entities.h"
#include "game/levels/ObjectTypes.h"
#include "game/online/LevelFingerprint.h"
#include "game/player/Player.h"
#include "game/raid/Missions.h"
#include "game/raid/RaidBranch.h"
#include "game/raid/RaidRun.h"
#include "saves/RaidHudLayout.h"
#include "tests/TestFramework.h"
#include "ui/online/RaidHud.h"
#include "ui/online/RaidWidgets.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;

namespace {

constexpr float kGround = 800.0f;     // LevelData::makeEmpty's ground (its top)
constexpr float kSlabTop = 640.0f;    // the floor above: its slab's top (where its players stand)…
constexpr float kSlabBottom = 672.0f;  // … and its bottom: the limit between the two floors
constexpr float kGapX0 = 980.0f, kGapX1 = 1100.0f;  // a gap in the slab (a well, a lift's shaft)

/// A flat level (LevelData::makeEmpty) with a floor above it (a slab with a gap), the objects a test puts in it, and the
/// raid's rules of floors and finite foes when asked (as RaidRun::loadZone gives a world of the Horloger).
struct Lab {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    LevelData level;
    std::unique_ptr<GameWorld> w;
    int team = 1;
    int next = 100;
    uint32_t sustained = 0;  // the seats whose health is filled again after each step (a test's medic, never invincible)
    int full = 5;

    Lab() {
        content.reload();
        res.init(nullptr, &audio);
        level = LevelData::makeEmpty("horloger_floors_lab", "Étages", "sylvanox");
        level.timerMode = TimerMode::Unlimited;
        level.intro.steps.clear();
    }
    std::string add(const std::string& type, Rect r, Json props = Json::object()) {
        LevelObject o;
        o.id = type + "_" + std::to_string(next++);
        o.type = type;
        o.layer = type == "solid" ? "terrain" : "gameplay";
        o.rect = r;
        if (const ObjectTypeInfo* t = ObjectTypes::find(type)) {
            Json p = t->defaultProps();
            for (auto it = props.begin(); it != props.end(); ++it) p[it.key()] = it.value();
            o.props = p;
        } else {
            o.props = props;
        }
        level.objects.push_back(o);
        return o.id;
    }
    void slab() {
        add("solid", {0.0f, kSlabTop, kGapX0, kSlabBottom - kSlabTop});
        add("solid", {kGapX1, kSlabTop, 2400.0f - kGapX1, kSlabBottom - kSlabTop});
    }
    GameWorld& start(int players, bool floors, bool finite) {
        team = players;
        w = std::make_unique<GameWorld>(WorldServices{res, audio, content, nullptr, 0.0f, 1.0f}, WorldMode::Play);
        if (players > 1) w->setTeamSize(players);
        w->setKeysPerSlot(true);
        w->load(level);
        if (floors) w->setFloors({kSlabBottom});
        w->setFiniteFoes(finite);
        w->seedGameplay(levelSeed(level.id));
        full = w->playerAt(0).health;
        step();
        return *w;
    }
    void step() {
        std::vector<InputFrame> f(static_cast<size_t>(team));
        if (team > 1) stepTeam(*w, f.data(), team, kSimDt);
        else stepWorld(*w, f[0], kSimDt);
        for (int i = 0; i < team; ++i)
            if ((sustained >> i) & 1u) w->playerAt(i).health = std::max(w->playerAt(i).health, full);
    }
    void run(int steps) {
        for (int i = 0; i < steps; ++i) step();
    }
    void put(int seat, Vec2 feet) {
        w->playerAt(seat).teleportTo(feet);
        w->playerAt(seat).vel = {};
    }
    Enemy* enemyOf(const std::string& id) {
        auto* s = dynamic_cast<EnemySpawnEntity*>(w->entity(id));
        return s ? s->enemy(*w) : nullptr;
    }
};

/// A blank screen: the application's frames go on (the interface's scale follows the window's size).
struct Blank : Scene {
    void render(float) override {}
};

}  // namespace

TEST_CASE("horloger floors: an enemy (a mini-boss too) never aims at nor hurts a player of another floor; one of its floor, at once") {
    Lab lab;
    lab.slab();
    // A shooter under the gap (the floor above in its reach through it) and a mini-boss under the slab (its sight needs no
    // line: through the slab it saw the player over it).
    const std::string flower = lab.add("enemy", {kGapX0 + 52.0f, kGround - 16.0f, 16.0f, 16.0f}, {{"enemy", "sporeflower"}, {"patrol", 0}});
    const std::string boss = lab.add("enemy", {392.0f, kGround - 16.0f, 16.0f, 16.0f}, {{"enemy", "thornwarden"}, {"patrol", 0}});
    GameWorld& w = lab.start(3, true, true);
    lab.sustained = 1u << 2;  // the one who fights them stays up
    CHECK(w.floored());
    CHECK((w.floorAt({500.0f, kGround - 12.0f}) == 0));
    CHECK((w.floorAt({500.0f, kSlabTop - 12.0f}) == 1));
    CHECK((w.floorAt({500.0f, kSlabTop + 20.0f}) == 1));  // a slab belongs to the floor it carries
    // Seat 0 on the slab by the gap, over the shooter; seat 1 on the slab over the mini-boss; seat 2 far away, on the slab too: nobody on their floor.
    lab.put(0, {kGapX1 + 14.0f, kSlabTop});
    lab.put(1, {400.0f, kSlabTop});
    lab.put(2, {2250.0f, kSlabTop});
    lab.run(2);
    Enemy* f = lab.enemyOf(flower);
    Enemy* b = lab.enemyOf(boss);
    CHECK(f != nullptr && b != nullptr);
    if (!f || !b) return;
    CHECK(distance(f->center(), w.playerAt(0).center()) < f->def().detectionRange);
    CHECK(distance(b->center(), w.playerAt(1).center()) < b->def().detectionRange);
    const int h0 = w.playerAt(0).health, h1 = w.playerAt(1).health;
    // Nobody of their floor: they aim at nobody (they keep their posts), never at those over them.
    bool engaged = false;
    for (int t = 0; t < 6 * kSimHz; ++t) {
        lab.step();
        engaged = engaged || f->engaged() || b->engaged();
        CHECK(w.aimIndex(f->center()) == -1);
        CHECK(w.aimIndex(b->center()) == -1);
    }
    CHECK(!engaged);
    CHECK(w.playerAt(0).health == h0);
    CHECK(w.playerAt(1).health == h1);
    // A player of their floor: they aim at them at once (seat 2 next to the shooter, then next to the mini-boss); those of
    // the floor above are never hurt while they fight under them.
    lab.put(2, {kGapX0 + 20.0f, kGround});
    bool flowerOn = false;
    for (int t = 0; t < 2 * kSimHz && !flowerOn; ++t) {
        lab.step();
        flowerOn = f->engaged();
    }
    CHECK(flowerOn);
    CHECK(w.aimIndex(f->center()) == 2);
    lab.run(3 * kSimHz);
    CHECK(w.playerAt(0).health == h0);
    lab.put(2, {470.0f, kGround});
    bool bossOn = false;
    for (int t = 0; t < 3 * kSimHz && !bossOn; ++t) {
        lab.step();
        bossOn = b->engaged() && w.aimIndex(b->center()) == 2;
    }
    CHECK(bossOn);
    lab.run(4 * kSimHz);
    CHECK(w.playerAt(1).health == h1);
    CHECK(w.playerAt(0).health == h0);
    // The same place without floors (as before HORLOGER_REVISION 2): the mini-boss under the slab takes the player over it.
    Lab before;
    before.slab();
    const std::string old = before.add("enemy", {392.0f, kGround - 16.0f, 16.0f, 16.0f}, {{"enemy", "thornwarden"}, {"patrol", 0}});
    GameWorld& bw = before.start(3, false, false);
    before.put(0, {kGapX1 + 14.0f, kSlabTop});
    before.put(1, {400.0f, kSlabTop});
    before.put(2, {2250.0f, kSlabTop});
    Enemy* ob = before.enemyOf(old);
    CHECK(ob != nullptr);
    bool took = false;
    for (int t = 0; t < 6 * kSimHz && ob && !took; ++t) {
        before.step();
        took = ob->engaged();
    }
    std::printf("  sans étages, le mini-boss sous la dalle %s le joueur au-dessus\n", took ? "prend pour cible" : "ignore");
    CHECK(took);
    CHECK(bw.aimIndex(ob ? ob->center() : Vec2{}) == 1);
}

TEST_CASE("horloger floors: an enemy's shot dies as it leaves its floor (through a gap), never reaching the floor above; without floors it flies on") {
    for (const bool floors : {true, false}) {
        Lab lab;
        lab.slab();
        GameWorld& w = lab.start(1, floors, floors);
        lab.put(0, {2250.0f, kGround});
        Projectile p;
        p.pos = p.prevPos = {kGapX0 + 60.0f, kGround - 40.0f};
        p.vel = {0.0f, -480.0f};
        p.fromPlayer = false;
        p.life = 3.0f;
        p.gravity = 0.0f;
        w.spawnProjectile(p);
        float highest = p.pos.y;
        for (int t = 0; t < kSimHz / 2; ++t) {
            lab.step();
            for (const Projectile& q : w.projectiles())
                if (q.alive) highest = std::min(highest, q.pos.y);
        }
        bool alive = false;
        for (const Projectile& q : w.projectiles()) alive = alive || q.alive;
        // (Nobody of its floor: seat 0 is far away below, it flies straight up.)
        if (floors) {
            CHECK(!alive);
            CHECK(highest > kSlabBottom - 6.0f);  // at most one step past its floor's limit
        } else {
            CHECK(alive);
            CHECK(highest < kSlabTop);
        }
    }
}

TEST_CASE("horloger finite foes: a loop's turn brings its living enemies back to their place, never the dead; without them as before") {
    for (const bool finite : {true, false}) {
        Lab lab;
        const std::string loop = lab.add("time_loop", {500.0f, 600.0f, 400.0f, 200.0f}, {{"period", 2.0}});
        const std::string slain = lab.add("enemy", {820.0f, 784.0f, 16.0f, 16.0f}, {{"enemy", "glowmite"}, {"patrol", 0}});
        const std::string living = lab.add("enemy", {600.0f, 784.0f, 16.0f, 16.0f}, {{"enemy", "glowmite"}, {"patrol", 0}});
        GameWorld& w = lab.start(1, false, finite);
        lab.put(0, {1600.0f, kGround});
        auto* s = dynamic_cast<EnemySpawnEntity*>(w.entity(slain));
        CHECK(s != nullptr);
        if (!s) return;
        if (Enemy* e = s->enemy(w)) e->takeDamage(w, DamageInfo{100.0f});
        lab.run(30);
        CHECK(!s->enemyAlive(w));
        Enemy* l = lab.enemyOf(living);
        CHECK(l != nullptr);
        if (!l) return;
        const float home = l->box.bottomCenter().x;
        l->box.x += 60.0f;
        l->prevBox = l->box;
        auto* tl = dynamic_cast<TimeLoopEntity*>(w.entity(loop));
        CHECK(tl != nullptr);
        if (!tl) return;
        for (int t = 0; t < 4 * kSimHz && tl->turns() < 1; ++t) lab.step();
        CHECK(tl->turns() >= 1);
        if (finite) {
            CHECK(!s->enemyAlive(w));  // the dead stays dead
            CHECK(s->slain(w));
            Enemy* back = lab.enemyOf(living);
            CHECK(back == l);  // the same enemy, alive, back at its place
            if (back) CHECK(std::abs(back->box.bottomCenter().x - home) < 6.0f);
            // Nothing brings it back: another turn, an action « spawn ».
            lab.run(3 * kSimHz);
            w.entity(slain)->handleAction(w, "spawn", Json::object());
            lab.run(2);
            CHECK(!s->enemyAlive(w));
        } else {
            CHECK(s->enemyAlive(w));  // the campaign's Horlogerie: a loop brings everything back
        }
    }
}

TEST_CASE("horloger finite foes: a summoner summons no more than its budget in its whole life (without it: again and again)") {
    // The frost wisp of the Serre and the Glacier (a creature that summons frost mites): its creatures struck down as they
    // come, it summons again — for ever before, its budget (maxSummoned) in its whole life now.
    size_t counts[2] = {0, 0};
    int budget = 0;
    for (const bool finite : {true, false}) {
        Lab lab;
        const std::string id = lab.add("enemy", {392.0f, kGround - 16.0f, 16.0f, 16.0f}, {{"enemy", "frost_wisp"}, {"patrol", 0}});
        GameWorld& w = lab.start(1, false, finite);
        lab.sustained = 1u;
        lab.put(0, {520.0f, kGround});
        Enemy* b = lab.enemyOf(id);
        CHECK(b != nullptr);
        if (!b) return;
        for (const AttackDef& a : b->def().attacks)
            if (a.type == AttackType::Summon) budget = std::max(budget, a.maxSummoned);
        std::set<uint32_t> summoned;
        for (int t = 0; t < 120 * kSimHz && b->alive(); ++t) {
            lab.step();
            lab.put(0, {b->box.bottomCenter().x + 110.0f, kGround});
            for (const auto& e : w.enemies())
                if (e->alive() && e->summonedBy == b->uid() && summoned.insert(e->uid()).second) e->kill(w);
        }
        counts[finite ? 0 : 1] = summoned.size();
        if (finite) CHECK(b->summoned() <= budget);
    }
    std::printf("  invoqués en 2 min : %zu avec le budget (%d), %zu sans\n", counts[0], budget, counts[1]);
    CHECK(budget > 0);
    CHECK(counts[0] >= 1);
    CHECK(static_cast<int>(counts[0]) <= budget);
    CHECK(counts[1] > counts[0]);
}

TEST_CASE("horloger missions: a mission's waves are those of its list, each once, sized for the players in play; none after") {
    using namespace cosmic::raid;

    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    content.reload();
    res.init(nullptr, &audio);
    const WorldServices ws{res, audio, content, nullptr, 0.0f, 1.0f};
    // Every defence's waves cover its repair (one every `every` seconds), in each world.
    for (const char* id : {"horloger_serre", "horloger_glacier", "horloger_forge", "horloger_ruines", "horloger_archives", "horloger_cadran"}) {
        const Branch* br = Branch::byId(id);
        CHECK(br != nullptr);
        if (!br) continue;
        const ZoneRules* z = br->zoneRules(1);
        CHECK(z != nullptr);
        if (!z) continue;
        CHECK(z->floorLimits.size() == 4);  // five floors
        for (const MissionRules& m : z->missions)
            if (m.kind == MissionKind::Defend) CHECK(static_cast<float>(m.waves.size()) * m.every >= m.seconds);
    }
    CHECK(Missions::waveSize(3, 8) == 3);
    CHECK(Missions::waveSize(3, 4) == 3);
    CHECK(Missions::waveSize(3, 2) == 2);
    CHECK(Missions::waveSize(3, 1) == 1);
    CHECK(Missions::waveSize(2, 1) == 1);
    // The Serre's plates held for minutes, the lever never pulled: its reinforcements, its list once.
    const Branch* serre = Branch::byId("horloger_serre");
    CHECK(serre != nullptr);
    if (!serre) return;
    uint32_t amb = 0;
    for (const ObjectiveInfo& o : serre->objectives)
        if (o.role == "ambush") amb |= 1u << o.index;
    RaidRun run(ws, *serre, kMaxInstancePlayers);
    run.setQuiet(true);
    CHECK(run.begin(amb, 1));
    auto stepRun = [&](int n) {
        for (int t = 0; t < n; ++t) {
            std::vector<InputFrame> f(kMaxInstancePlayers);
            for (int k = 2; k < kMaxInstancePlayers; ++k) f[static_cast<size_t>(k)].flags = InputFrame::Vacant;
            run.step(f.data(), static_cast<int>(f.size()), amb);
        }
    };
    stepRun(2);
    const ZoneRules& r = run.rules();
    int k = -1;
    for (size_t i = 0; i < r.missions.size(); ++i)
        if (r.missions[i].kind == MissionKind::Hold) k = static_cast<int>(i);
    CHECK(k >= 0);
    if (k < 0) return;
    const MissionRules& m = r.missions[static_cast<size_t>(k)];
    const MissionState& st = run.missions()->states()[static_cast<size_t>(k)];
    GameWorld& w = run.world();
    CHECK(w.floored());
    CHECK(w.finiteFoes());
    const Rect& plate = m.plates[0].rect;
    std::set<uint32_t> seen;
    const int playing = 2;
    for (int t = 0; t < 8 * 60 * kSimHz / 2; ++t) {  // four minutes: more than ten times its interval
        w.playerAt(1).teleportTo({plate.center().x, plate.bottom() - 1.0f});
        w.playerAt(1).vel = {};
        stepRun(1);
        for (uint32_t uid : st.foes)
            if (Enemy* e = w.findEnemy(uid); e && e->alive() && seen.insert(uid).second) e->kill(w);
    }
    size_t expected = 0;
    for (const auto& wave : m.waves) expected += Missions::waveSize(wave.size(), playing);
    std::printf("  renforts en 4 min : %zu (liste : %zu vagues, %zu attendus à 2 joueurs)\n", seen.size(), m.waves.size(), expected);
    CHECK(!Branch::done(run.localDone(), m.index));
    CHECK(st.wave == static_cast<int>(m.waves.size()));
    CHECK(Missions::wavesLeft(m, st) == 0);
    CHECK(seen.size() == expected);
}

TEST_CASE("raid maps: an ally down at its soul (« À terre », blinking), an arrow at the map's edge when out of view; the legends measured (1280 × 720, 1920 × 1080, FR / EN)") {
    // Its marks: an ally playing where it is, an ally down at its soul, this player none, in their seats' colours.
    {
        Lab lab;
        GameWorld& w = lab.start(3, false, false);
        lab.put(1, {700.0f, kGround});
        lab.put(2, {1500.0f, kGround});
        lab.run(2);
        {
            GameWorld::PlayerScope s(w, 2);
            w.playerAt(2).kill(w);
        }
        lab.run(2 * kSimHz);  // its fall, then « À TERRE »
        CHECK(w.member(2).presence == GameWorld::Presence::Down);
        std::vector<raidhud::Mark> marks;
        raidhud::addTeamMarks(w, 0, [](int i) { return Color{static_cast<uint8_t>(10 * i), 200, 30, 255}; }, marks);
        CHECK(marks.size() == 2);
        bool ally = false, down = false;
        for (const raidhud::Mark& m : marks) {
            if (m.icon == raidhud::Icon::Ally) ally = m.tint.r == 10;
            if (m.icon == raidhud::Icon::AllyDown) {
                down = m.tint.r == 20;
                CHECK(std::abs(m.at.x - w.member(2).soul.x) < 1.0f);
            }
        }
        CHECK(ally);
        CHECK(down);
    }
    // Out of the window: at the map's edge, on its side, pointing to it; inside: where it is.
    {
        const Rect dst{100.0f, 50.0f, 400.0f, 100.0f}, win{0.0f, 0.0f, 1000.0f, 250.0f};
        const raidhud::MarkPlace in = raidhud::markPlace(dst, win, {500.0f, 125.0f}, 20.0f);
        CHECK(!in.edge);
        CHECK(std::abs(in.rect.center().x - 300.0f) < 0.01f);
        for (const Vec2 at : {Vec2{4000.0f, 125.0f}, Vec2{-3000.0f, 200.0f}}) {
            const raidhud::MarkPlace out = raidhud::markPlace(dst, win, at, 20.0f);
            CHECK(out.edge);
            CHECK(dst.containsRect(out.rect));
            CHECK((at.x > 0.0f) == (out.dir.x > 0.0f));
            CHECK(std::abs(out.dir.length() - 1.0f) < 0.01f);
        }
    }
    // The legends: « À terre » among them, measured, never one item over another nor over the title.
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 1280;
    cfg.height = 720;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    {
        GameServices g(app);
        g.loadAll();
        app.pushScene(std::make_unique<Blank>());
        for (const Language lang : {Language::French, Language::English}) {
            i18n::setLanguage(lang);
            for (const Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}}) {
                app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
                app.renderer().refreshOutputSize();
                app.runFrames(1);
                app.renderer().refreshOutputSize();
                UIContext& ui = g.ui;
                ui.begin(app, 1.0f / 60.0f);
                const float W = ui.screenW(), H = ui.screenH();
                const Rect r = raidhud::area(ui, RaidHudLayout{}, RaidHudElement::Minimap, raidhud::HudAreas{});
                CHECK(r.w > 0.0f && r.h > 0.0f);
                CHECK((Rect{0.0f, 0.0f, W, H}.containsRect(r)));
                for (const bool down : {false, true}) {
                    const raidhud::SmallTop top = raidhud::smallTop(ui, r, 1.0f, down);
                    bool shown = false;
                    std::vector<Rect> taken{top.title};
                    CHECK(top.title.w > ui.s(40));
                    for (const raidhud::LegendItem& it : top.items) {
                        shown = shown || it.icon == raidhud::Icon::AllyDown;
                        const float tw = raidui::textW(ui, raidhud::iconLabel(it.icon), 12);
                        CHECK(tw <= it.labelRect.w + 0.5f);  // its label whole
                        for (const Rect& p : {it.iconRect, it.labelRect}) {
                            CHECK(r.containsRect(p));
                            for (const Rect& o : taken) {
                                if (o.intersects(p))
                                    std::printf("  légende de la minimap : « %s » sur un autre élément (%.0f x %.0f)\n", raidhud::iconLabel(it.icon), size.x, size.y);
                                CHECK(!o.intersects(p));
                            }
                        }
                        taken.push_back(it.iconRect);
                        taken.push_back(it.labelRect);
                    }
                    CHECK(shown == down);
                }
                // The large map's legend: every icon, « À terre » too, in rows inside its width.
                const float x = W * 0.1f + ui.s(24), width = W * 0.8f - ui.s(48);
                const std::vector<raidhud::LegendItem> items = raidhud::largeLegend(ui, x, 100.0f, width, ui.s(24));
                CHECK(items.size() == static_cast<size_t>(raidhud::Icon::Count));
                std::vector<Rect> taken;
                bool down = false;
                for (const raidhud::LegendItem& it : items) {
                    down = down || it.icon == raidhud::Icon::AllyDown;
                    CHECK(raidui::textW(ui, raidhud::iconLabel(it.icon), 14) <= it.labelRect.w + 0.5f);
                    for (const Rect& p : {it.iconRect, it.labelRect}) {
                        CHECK(p.x >= x - 0.5f && p.right() <= x + width + 0.5f);
                        for (const Rect& o : taken) CHECK(!o.intersects(p));
                    }
                    taken.push_back(it.iconRect);
                    taken.push_back(it.labelRect);
                }
                CHECK(down);
            }
        }
        i18n::setLanguage(Language::French);
    }
    app.shutdown();
}
