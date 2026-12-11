// Raid 2 « L'HORLOGER » (docs/HORLOGER.md): its catalog (six worlds as the hours of a dial, la Serre d'Avant open, the others
// closed with their reason), the world of la Serre (5 floors × 5 sectors, its central well, its missions weighing 100 %, its
// arena sealed with its boss's place), the four missions played in the simulation (carry: no dash nor shot, dropped when hit;
// wind: every key at once, by the players' own blows; hold: the plates asked shrink with the players in play, never a
// deadlock at 1 or 2; defend: the repair goes back when the mechanism is too damaged), their report « mission » with who
// took part, the same digest twice (2 and 8 seats), the Dôme's layout (nothing overlaps, at 1280 × 720 and 1920 × 1080, in
// French and in English), the world's reach (every mission reached once its ambushes are beaten, never before; no ambush
// passed by) and the simulated players' raid of the world up to its sealed door.

#include <SDL3/SDL.h>

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "engine/physics/PhysicsWorld.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/gameplay/Hud.h"
#include "ui/online/RaidBotsUi.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/Entities.h"
#include "game/player/Player.h"
#include "game/powers/Power.h"
#include "game/raid/Horloger.h"
#include "game/raid/Missions.h"
#include "game/raid/RaidBranch.h"
#include "game/raid/RaidNav.h"
#include "game/raid/RaidRun.h"
#include "game/raid/RaidTest.h"
#include "tests/TestFramework.h"
#include "ui/screens/HorlogerDome.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;
using namespace cosmic::raid;

namespace {

struct Svc {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    Svc() {
        content.reload();
        res.init(nullptr, &audio);
    }
    WorldServices ws() { return WorldServices{res, audio, content, nullptr, 0.0f, 1.0f}; }
};

const Branch& serre() {
    static const Branch* b = Branch::byId("horloger_serre");
    CHECK(b != nullptr);
    return *b;
}

const Branch& glacier() {
    static const Branch* b = Branch::byId("horloger_glacier");
    CHECK(b != nullptr);
    return *b;
}

const Branch& forge() {
    static const Branch* b = Branch::byId("horloger_forge");
    CHECK(b != nullptr);
    return *b;
}

const Branch& archives() {
    static const Branch* b = Branch::byId("horloger_archives");
    CHECK(b != nullptr);
    return *b;
}

const Branch& ruines() {
    static const Branch* b = Branch::byId("horloger_ruines");
    CHECK(b != nullptr);
    return *b;
}

const Branch& cadran() {
    static const Branch* b = Branch::byId("horloger_cadran");
    CHECK(b != nullptr);
    return *b;
}

uint32_t bitsOf(const Branch& b, const std::string& role) {
    uint32_t m = 0;
    for (const ObjectiveInfo& o : b.objectives)
        if (o.role == role) m |= 1u << o.index;
    return m;
}

constexpr int kI = static_cast<int>(Action::Interact);
constexpr int kA = static_cast<int>(Action::Attack);

InputFrame press(int action) {
    InputFrame f;
    f.held = f.pressed = 1u << action;
    return f;
}

/// The frames of a step: `players` seats held (their inputs in `held`), the others vacant.
std::vector<InputFrame> seats(int players, std::vector<InputFrame> held = {}) {
    held.resize(kMaxInstancePlayers);
    for (int k = players; k < kMaxInstancePlayers; ++k) {
        held[static_cast<size_t>(k)] = InputFrame{};
        held[static_cast<size_t>(k)].flags = InputFrame::Vacant;
    }
    return held;
}

void stepN(RaidRun& run, int players, int n, uint32_t mask, std::vector<InputFrame> held = {}) {
    for (int t = 0; t < n; ++t) {
        auto f = seats(players, held);
        run.step(f.data(), static_cast<int>(f.size()), mask);
    }
}

/// A real instance of the Serre's world (reports on), `players` seats, its ambushes beaten (`state`).
std::unique_ptr<RaidRun> serreRun(Svc& s, int players, uint32_t state) {
    auto run = std::make_unique<RaidRun>(s.ws(), serre(), kMaxInstancePlayers);
    run->setQuiet(true);
    CHECK(run->begin(state, 1));
    stepN(*run, players, 2, state);
    return run;
}

int missionOf(const ZoneRules& r, MissionKind kind) {
    for (size_t k = 0; k < r.missions.size(); ++k)
        if (r.missions[k].kind == kind) return static_cast<int>(k);
    return -1;
}

/// Puts a seat's feet at `feet` and lets it settle a step (its body on the ground under it).
void put(RaidRun& run, int players, int seat, Vec2 feet, uint32_t mask) {
    run.world().playerAt(seat).teleportTo(feet);
    stepN(run, players, 1, mask);
}

std::vector<Report> missionReports(RaidRun& run) {
    std::vector<Report> out;
    for (Report& r : run.takeReports())
        if (r.kind == Report::Kind::Mission) out.push_back(std::move(r));
    return out;
}

}  // namespace

TEST_CASE("horloger (raid 2): six worlds as the hours of a dial, la Serre, le Glacier, la Forge, les Ruines and le Cadran open (their missions weigh 100 %), the others closed with their reason") {
    const Horloger* h = Horloger::builtin();
    CHECK(h != nullptr);
    if (!h) return;
    CHECK(h->minutes == 120);  // the owner's decision: two hours
    CHECK(h->worlds.size() == 6);
    int hour = 0, open = 0;
    for (const HorlogerWorld& w : h->worlds) {
        CHECK(w.hour == hour + 2);
        hour = w.hour;
        CHECK(!w.name.empty() && !w.law.empty() && !w.calm.empty() && !w.boss.empty() && !w.bossEnemy.empty());
        if (w.open) {
            ++open;
            CHECK(Horloger::branchOf(w) != nullptr);
        } else {
            CHECK(!w.reason.empty());
            CHECK(Horloger::branchOf(w) == nullptr);
        }
    }
    CHECK(open == 6);  // la Serre d'Avant, le Glacier de Demain, la Forge en Boucle (tests/test_raid_forge.cpp), les Ruines d'Aethra (tests/test_raid_ruines.cpp), les Archives Figées and le Cadran Central (tests/test_raid_cadran.cpp)
    CHECK(h->world("horloger_archives") && h->world("horloger_archives")->open && h->world("horloger_archives")->bossEnemy == "bibliothecaire");
    CHECK(h->world("horloger_serre") && h->world("horloger_serre")->open && h->world("horloger_serre")->bossEnemy == "jardinier");
    CHECK(h->world("horloger_glacier") && h->world("horloger_glacier")->open && h->world("horloger_glacier")->bossEnemy == "colosse_givre");
    CHECK(h->world("horloger_forge") && h->world("horloger_forge")->open && h->world("horloger_forge")->bossEnemy == "forgeron_fourneau");
    CHECK(h->world("horloger_ruines") && h->world("horloger_ruines")->open && h->world("horloger_ruines")->bossEnemy == "pelerin");
    CHECK(h->world("horloger_cadran") && h->world("horloger_cadran")->open && h->world("horloger_cadran")->bossEnemy == "sentinelle_cadran");
    CHECK(!h->finalName.empty() && !h->finalSealed.empty() && !h->innommeName.empty());
    for (const auto& [part, guardian] : std::vector<std::pair<std::string, std::string>>{{"horloger_serre", "jardinier"}, {"horloger_glacier", "colosse_givre"},
                                                                                         {"horloger_forge", "forgeron_fourneau"}, {"horloger_ruines", "pelerin"},
                                                                                         {"horloger_cadran", "sentinelle_cadran"}}) {
    const Branch& b = part == "horloger_serre"     ? serre()
                      : part == "horloger_glacier" ? glacier()
                      : part == "horloger_forge"   ? forge()
                      : part == "horloger_ruines"  ? ruines()
                                                   : cadran();
    CHECK(b.horloger());
    CHECK(b.part == part);
    std::set<MissionKind> kinds;
    int weight = 0;
    for (const ObjectiveInfo* o : b.missions()) weight += o->weight;
    CHECK(weight == 100);
    for (const ObjectiveInfo& o : b.objectives) CHECK(o.index >= 0 && o.index < kLinkBit0);  // under the links' bits
    const uint32_t missions = bitsOf(b, "mission"), ambushes = bitsOf(b, "ambush"), boss = bitsOf(b, "gigaboss");
    CHECK(missions != 0 && ambushes != 0 && boss != 0);
    CHECK(b.repair(0) == 0);
    CHECK(b.repair(missions) == 100);
    CHECK(b.repaired(missions));
    CHECK(!b.repaired(missions & (missions - 1)));
    // Its portal: every mission AND every ambush.
    CHECK(!b.lockOpen("repair", missions));
    CHECK(!b.lockOpen("repair", ambushes));
    CHECK(b.lockOpen("repair", missions | ambushes));
    CHECK(bossStateOf(b, missions) == BossState::Asleep);
    CHECK(bossStateOf(b, missions | ambushes) == BossState::Awake);
    CHECK(bossStateOf(b, missions | ambushes | boss) == BossState::Fallen);

    // The world: 5 floors × 5 sectors around its well; its missions, each after its ambushes; its arena sealed, its boss's place.
    Svc s;
    RaidRun::Test t;
    t.on = true;
    t.players = 2;
    RaidRun run(s.ws(), b, kMaxInstancePlayers);
    run.setTest(t);
    run.setQuiet(true);
    CHECK(run.begin(0, 1));
    const ZoneRules& r = run.rules();
    CHECK(r.well.present);
    CHECK(r.well.balconies.size() == 10);  // two on every floor
    CHECK(r.well.mechanism.w > 0.0f && r.well.rect.containsRect(r.well.mechanism));
    CHECK(r.missions.size() == b.missions().size());
    for (const MissionRules& m : r.missions) {
        kinds.insert(m.kind);
        CHECK(m.index >= 0 && b.objectives[static_cast<size_t>(m.index)].role == "mission");
        CHECK(!m.ambushIndex.empty());
        for (int a : m.ambushIndex) CHECK(a >= 0 && b.objectives[static_cast<size_t>(a)].role == "ambush");
        CHECK(!Missions::available(m, 0));
        CHECK(Missions::available(m, ambushes));
        switch (m.kind) {
            case MissionKind::Carry: CHECK(m.need == static_cast<int>(m.pieces.size()) && m.need > 0 && r.well.mechanism.intersects(m.target)); break;
            case MissionKind::Wind: CHECK(m.keys.size() >= 3); break;
            case MissionKind::Hold: CHECK(m.plates.size() >= 2 && m.target.w > 0.0f); break;
            case MissionKind::Defend: CHECK(m.hp > 0 && m.seconds > 0.0f && !m.waves.empty()); break;
        }
    }
    CHECK(kinds.size() == 4);
    // The arena (zone 2): its passage shut until the repair; its boss « jardinier » placed, its fight there.
    const Passage* portal = nullptr;
    for (const Passage& p : r.passages)
        if (p.lock == "repair") portal = &p;
    CHECK(portal != nullptr);
    if (portal) CHECK(!run.passageOpen(*portal));
    RaidRun arena(s.ws(), b, kMaxInstancePlayers);
    arena.setTest(t);
    arena.setQuiet(true);
    CHECK(arena.begin(missions | ambushes, 2));
    CHECK(arena.rules().arenaBoss == guardian);
    CHECK(arena.world().level().bounds.contains(arena.rules().arenaBossAt));
    }
}

TEST_CASE("horloger missions: the plates asked shrink with the players in play (never a deadlock at 1 or 2); a key's spring lasts longer when fewer play") {
    Svc s;
    auto run = serreRun(s, 2, bitsOf(serre(), "ambush"));
    const ZoneRules& r = run->rules();
    for (const MissionRules& m : r.missions) {
        if (m.kind == MissionKind::Hold) {
            int total = 0;
            for (const MissionPlate& p : m.plates) total += p.players;
            for (int playing = 1; playing <= kMaxInstancePlayers; ++playing) {
                const std::vector<int> n = Missions::plateNeeds(m, playing);
                int sum = 0;
                for (size_t q = 0; q < n.size(); ++q) {
                    CHECK(n[q] >= 0 && n[q] <= m.plates[q].players);
                    sum += n[q];
                }
                CHECK(sum == std::min(total, playing - 1));  // one more works the lever
            }
            CHECK(Missions::plateNeeds(m, 1) == std::vector<int>(m.plates.size(), 0));
        }
        if (m.kind == MissionKind::Wind) {
            CHECK(Missions::springSteps(m, 1) > Missions::springSteps(m, 2));
            CHECK(Missions::springSteps(m, 2) > Missions::springSteps(m, 8));
            CHECK(Missions::springSteps(m, 8) == static_cast<int>(std::lround(m.seconds * kSimHz)));
        }
    }
}

TEST_CASE("horloger missions: carry — Interagir takes a piece; carrying, no dash nor shot; hit, it drops; delivered at the well, the mission is reported with who took part") {
    Svc s;
    const uint32_t amb = bitsOf(serre(), "ambush");
    auto run = serreRun(s, 2, amb);
    const ZoneRules& r = run->rules();
    const int k = missionOf(r, MissionKind::Carry);
    CHECK(k >= 0);
    if (k < 0) return;
    const MissionRules& m = r.missions[static_cast<size_t>(k)];
    GameWorld& w = run->world();
    // A standalone copy of the rules on this world: a carrier's frame loses its dash and its shots.
    {
        for (const char* id : {"dash", "charge_shot"})
            if (const PowerDefinition* def = s.content.power(id)) w.playerAt(0).grantPower(*def);
        Missions ms;
        ms.load(r, amb);
        w.playerAt(0).teleportTo(m.pieces[0]);
        std::vector<InputFrame> f = seats(2, {press(kI)});
        std::vector<MissionHit> hits;
        std::vector<MissionDone> done;
        std::vector<std::string> alerts;
        ms.before(w, f.data(), static_cast<int>(f.size()));
        ms.after(w, f.data(), static_cast<int>(f.size()), r, amb, hits, done, alerts);
        int which = -1;
        CHECK(ms.carrierPiece(0, &which) == 0);
        CHECK(which == k);
        int dashKey = -1;
        for (const auto& p : w.playerAt(0).powers())
            if (p->id() == "dash") dashKey = static_cast<int>(p->key());
        CHECK(dashKey >= 0);
        InputFrame g;
        g.held = g.pressed = (1u << static_cast<unsigned>(std::max(0, dashKey))) | (1u << kA) | (1u << static_cast<int>(Action::MoveRight));
        std::vector<InputFrame> f2 = seats(2, {g, g});
        ms.before(w, f2.data(), static_cast<int>(f2.size()));
        CHECK((f2[0].held & (1u << static_cast<unsigned>(std::max(0, dashKey)))) == 0u);
        CHECK((f2[0].held & (1u << kA)) == 0u);           // the charged shot's key too
        CHECK((f2[0].held & (1u << static_cast<int>(Action::MoveRight))) != 0u);  // moving stays
        CHECK(f2[1].held == g.held);                        // not carrying: untouched
    }
    // In the run: seat 0 takes piece 0, is hit, drops it; seat 1 takes it, delivers it; then the others.
    put(*run, 2, 0, m.pieces[0], amb);
    stepN(*run, 2, 1, amb, {press(kI)});
    const Missions* ms = run->missions();
    CHECK(ms != nullptr && ms->carrierPiece(0) == 0);
    // An enemy reaches the carrier (a blow during the step): the piece drops.
    const int hp = w.playerAt(0).health;
    Enemy* foe = w.spawnEnemy("stalker", w.playerAt(0).feet() + Vec2{10.0f, 0.0f}, true, "test", 0.0f);
    CHECK(foe != nullptr);
    for (int t = 0; t < 4 * kSimHz && ms->carrierPiece(0) >= 0; ++t) stepN(*run, 2, 1, amb);
    CHECK(w.playerAt(0).health < hp);
    CHECK(ms->carrierPiece(0) < 0);
    if (foe && foe->alive()) foe->kill(w);
    const Vec2 dropped = ms->states()[static_cast<size_t>(k)].pieces[0].at;
    CHECK(std::fabs(dropped.x - w.playerAt(0).feet().x) < 40.0f);
    stepN(*run, 2, 2 * kSimHz, amb);  // invulnerable a while: then seat 1 picks it up
    put(*run, 2, 1, ms->states()[static_cast<size_t>(k)].pieces[0].at, amb);
    stepN(*run, 2, 1, amb, {InputFrame{}, press(kI)});
    CHECK(ms->carrierPiece(1) == 0);
    put(*run, 2, 1, m.target.bottomCenter() - Vec2{0.0f, 1.0f}, amb);
    stepN(*run, 2, 1, amb);
    CHECK(ms->states()[static_cast<size_t>(k)].delivered == 1);
    for (size_t p = 1; p < m.pieces.size(); ++p) {
        put(*run, 2, 1, ms->states()[static_cast<size_t>(k)].pieces[p].at, amb);
        stepN(*run, 2, 1, amb, {InputFrame{}, press(kI)});
        CHECK(ms->carrierPiece(1) == static_cast<int>(p));
        put(*run, 2, 1, m.target.bottomCenter() - Vec2{0.0f, 1.0f}, amb);
        stepN(*run, 2, 1, amb);
    }
    CHECK(Branch::done(run->localDone(), m.index));
    CHECK(run->repair() == serre().repair(amb | (1u << m.index)));
    const std::vector<Report> reps = missionReports(*run);
    CHECK(reps.size() == 1);
    if (!reps.empty()) {
        CHECK(reps[0].objective == m.id);
        CHECK(reps[0].zone == 1);
        CHECK(reps[0].seats.size() == static_cast<size_t>(kMaxInstancePlayers));
        if (reps[0].seats.size() >= 2) CHECK(reps[0].seats[0] == 1 && reps[0].seats[1] == 1);  // both carried a piece
    }
    CHECK(run->missionLog().size() == 1);
    // Not available before its ambushes: Interagir takes nothing.
    auto early = serreRun(s, 2, 0);
    early->world().playerAt(0).teleportTo(m.pieces[0]);
    stepN(*early, 2, 1, 0, {press(kI)});
    CHECK(early->missions()->carrierPiece(0) < 0);
}

TEST_CASE("horloger missions: wind — the players' own blows wind the keys; a spring runs down; every key at once does it") {
    Svc s;
    const uint32_t amb = bitsOf(serre(), "ambush");
    auto run = serreRun(s, 2, amb);
    const ZoneRules& r = run->rules();
    const int k = missionOf(r, MissionKind::Wind);
    CHECK(k >= 0);
    if (k < 0) return;
    const MissionRules& m = r.missions[static_cast<size_t>(k)];
    const Missions* ms = run->missions();
    auto wound = [&] {
        int n = 0;
        for (int v : ms->states()[static_cast<size_t>(k)].wind) n += v > 0 ? 1 : 0;
        return n;
    };
    // Its reinforcements (they come while a key is wound) struck down at once: the keys alone are measured here.
    auto calm = [&](int steps) {
        for (int t = 0; t < steps; ++t) {
            for (uint32_t uid : ms->states()[static_cast<size_t>(k)].foes)
                if (Enemy* e = run->world().findEnemy(uid); e && e->alive()) e->kill(run->world());
            stepN(*run, 2, 1, amb);
        }
    };
    // Seat 0 strikes key 0 (facing it, from its left): wound; its spring runs down.
    auto strike = [&](int seat, const Rect& key) {
        calm(1);
        put(*run, 2, seat, {key.x - 6.0f, key.bottom() - 1.0f}, amb);
        run->world().playerAt(seat).facing = 1.0f;
        std::vector<InputFrame> held(static_cast<size_t>(seat) + 1);
        held[static_cast<size_t>(seat)] = press(kA);
        stepN(*run, 2, 1, amb, held);
        calm(kSimHz / 2);
    };
    strike(0, m.keys[0]);
    CHECK(wound() == 1);
    CHECK((ms->states()[static_cast<size_t>(k)].helpers & 1u) != 0u);
    calm(Missions::springSteps(m, 2));
    CHECK(wound() == 0);
    CHECK(!Branch::done(run->localDone(), m.index));
    // Every key, one after the other, within their springs: done, reported.
    for (size_t i = 0; i < m.keys.size(); ++i) {
        strike(static_cast<int>(i % 2), m.keys[i]);
        if (wound() != static_cast<int>(i + 1) && !Branch::done(run->localDone(), m.index))
            std::printf("  clé %zu (%.0f,%.0f %.0fx%.0f) : %d remontées, siège %d à (%.0f, %.0f)\n", i, m.keys[i].x, m.keys[i].y, m.keys[i].w, m.keys[i].h, wound(),
                        static_cast<int>(i % 2), run->world().playerAt(static_cast<int>(i % 2)).feet().x, run->world().playerAt(static_cast<int>(i % 2)).feet().y);
    }
    CHECK(Branch::done(run->localDone(), m.index));
    const std::vector<Report> reps = missionReports(*run);
    CHECK(reps.size() == 1);
    if (!reps.empty() && reps[0].seats.size() >= 2) CHECK(reps[0].seats[0] == 1 && reps[0].seats[1] == 1);
}

TEST_CASE("horloger missions: hold — the lever resists until the plates asked are held (2 players: one plate), then it does the mission") {
    Svc s;
    const uint32_t amb = bitsOf(serre(), "ambush");
    auto run = serreRun(s, 2, amb);
    const ZoneRules& r = run->rules();
    const int k = missionOf(r, MissionKind::Hold);
    CHECK(k >= 0);
    if (k < 0) return;
    const MissionRules& m = r.missions[static_cast<size_t>(k)];
    const Vec2 lever = m.target.bottomCenter() - Vec2{0.0f, 1.0f};
    put(*run, 2, 0, lever, amb);
    stepN(*run, 2, 1, amb, {press(kI)});
    CHECK(!Branch::done(run->localDone(), m.index));  // nobody on the plate
    const Rect& plate = m.plates[0].rect;
    put(*run, 2, 1, {plate.center().x, plate.bottom() - 1.0f}, amb);
    put(*run, 2, 0, lever, amb);
    stepN(*run, 2, 1, amb, {press(kI)});
    CHECK(Branch::done(run->localDone(), m.index));
    const std::vector<Report> reps = missionReports(*run);
    CHECK(reps.size() == 1);
    if (!reps.empty() && reps[0].seats.size() >= 2) CHECK(reps[0].seats[0] == 1 && reps[0].seats[1] == 1);
    // Alone: the lever alone does it (no plate asked).
    auto solo = serreRun(s, 1, amb);
    put(*solo, 1, 0, lever, amb);
    stepN(*solo, 1, 1, amb, {press(kI)});
    CHECK(Branch::done(solo->localDone(), m.index));
}

TEST_CASE("horloger missions: defend — Interagir starts the repair; its waves; too damaged it goes back; defended to the end it is done") {
    Svc s;
    const uint32_t amb = bitsOf(serre(), "ambush");
    auto run = serreRun(s, 2, amb);
    const ZoneRules& r = run->rules();
    int k = -1;
    for (size_t i = 0; i < r.missions.size(); ++i)
        if (r.missions[i].kind == MissionKind::Defend && !r.well.mechanism.intersects(r.missions[i].target)) k = static_cast<int>(i);
    CHECK(k >= 0);
    if (k < 0) return;
    const MissionRules& m = r.missions[static_cast<size_t>(k)];
    const Missions* ms = run->missions();
    const MissionState& st = ms->states()[static_cast<size_t>(k)];
    GameWorld& w = run->world();
    put(*run, 2, 0, m.target.bottomCenter() - Vec2{m.target.w * 0.5f + 8.0f, 1.0f}, amb);
    stepN(*run, 2, 1, amb, {press(kI)});
    CHECK(st.started);
    // Its first wave comes at once; its foes put on the mechanism bite it: the repair goes back.
    stepN(*run, 2, 2, amb);
    CHECK(!st.foes.empty());
    const int before = st.progress;
    for (int t = 0; t < 40 * kSimHz && st.setbacks == 0; ++t) {
        for (uint32_t uid : st.foes)
            if (Enemy* e = w.findEnemy(uid); e && e->alive()) {
                e->box.x = m.target.center().x - e->box.w * 0.5f;
                e->box.y = m.target.bottom() - e->box.h;
            }
        stepN(*run, 2, 1, amb);
    }
    CHECK(st.setbacks >= 1);
    CHECK(st.progress < before + 40 * kSimHz);
    // Its foes struck down as they come: the repair runs to its end.
    for (int t = 0; t < static_cast<int>(m.seconds * 3.0f * kSimHz) && !Branch::done(run->localDone(), m.index); ++t) {
        for (uint32_t uid : st.foes)
            if (Enemy* e = w.findEnemy(uid); e && e->alive()) e->kill(w);
        stepN(*run, 2, 1, amb);
    }
    CHECK(Branch::done(run->localDone(), m.index));
    CHECK(missionReports(*run).size() == 1);
}

TEST_CASE("horloger missions: the same steps give the same digest (2 and 8 seats); a piece picked up changes it") {
    Svc s;
    const uint32_t amb = bitsOf(serre(), "ambush");
    for (int players : {2, 8}) {
        uint64_t h[2] = {0, 0};
        uint64_t idle = 0;
        for (int pass = 0; pass < 2; ++pass) {
            auto run = serreRun(s, players, amb);
            const ZoneRules& r = run->rules();
            const MissionRules& carry = r.missions[static_cast<size_t>(missionOf(r, MissionKind::Carry))];
            const MissionRules& wind = r.missions[static_cast<size_t>(missionOf(r, MissionKind::Wind))];
            const MissionRules& def = r.missions[static_cast<size_t>(missionOf(r, MissionKind::Defend))];
            if (pass == 0) {
                auto twin = serreRun(s, players, amb);
                twin->world().playerAt(0).teleportTo(carry.pieces[0]);
                stepN(*twin, players, 1, amb);
                idle = twin->hash();
            }
            put(*run, players, 0, carry.pieces[0], amb);
            if (pass == 0) CHECK(run->hash() == idle);
            stepN(*run, players, 1, amb, {press(kI)});
            if (pass == 0) CHECK(run->hash() != idle);
            put(*run, players, 1, {wind.keys[0].x - 6.0f, wind.keys[0].bottom() - 1.0f}, amb);
            run->world().playerAt(1).facing = 1.0f;
            stepN(*run, players, 1, amb, {InputFrame{}, press(kA)});
            if (players > 2) {
                put(*run, players, 2, def.target.bottomCenter() - Vec2{def.target.w * 0.5f + 8.0f, 1.0f}, amb);
                stepN(*run, players, 1, amb, {InputFrame{}, InputFrame{}, press(kI)});
            }
            InputFrame walk;
            walk.held = 1u << static_cast<int>(Action::MoveLeft);
            walk.moveX = -127;
            stepN(*run, players, 6 * kSimHz, amb, {walk, InputFrame{}, walk});
            h[pass] = run->hash();
        }
        CHECK(h[0] == h[1]);
        std::printf("  %d sièges : empreinte %016llx\n", players, static_cast<unsigned long long>(h[0]));
    }
}

namespace {

/// A headless game over its menu (the Dôme's measures).
struct Rig {
    Application app;
    std::unique_ptr<GameServices> g;
    Rig() {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        AppConfig cfg;
        cfg.headless = true;
        cfg.width = 1280;
        cfg.height = 720;
        cfg.vsync = false;
        app.init(cfg);
        app.headlessDt = 1.0f / 30.0f;
        g = std::make_unique<GameServices>(app);
        g->loadAll();
        g->progression.tutorial = "finished";
        g->settings.gameplay.attractTrailer = false;
        g->progression.asterionFilmSeen = true;
        app.pushScene(makeMainMenu(*g));
        app.runFrames(2);
    }
    ~Rig() { app.shutdown(); }
};

bool inside(const Rect& a, const Rect& b) { return a.x >= b.x - 0.5f && a.y >= b.y - 0.5f && a.right() <= b.right() + 0.5f && a.bottom() <= b.bottom() + 0.5f; }
bool overlaps(const Rect& a, const Rect& b) { return a.w > 0.0f && b.w > 0.0f && a.x < b.right() - 0.5f && b.x < a.right() - 0.5f && a.y < b.bottom() - 0.5f && b.y < a.bottom() - 0.5f; }

}  // namespace

TEST_CASE("horloger Dôme: its dial, its centre, its panel and its keys never overlap, inside 1280 x 720 and 1920 x 1080, in French and in English") {
    Rig rig;
    GameServices& g = *rig.g;
    const Horloger* h = Horloger::builtin();
    CHECK(h != nullptr);
    if (!h) return;
    const Branch& b = serre();
    uint32_t half = bitsOf(b, "ambush");
    for (int n = 0; const ObjectiveInfo* o : b.missions())
        if (n++ < 4) half |= 1u << o->index;
    std::vector<DomeState> states;
    states.push_back(localDome(*h, {}));
    states.push_back(localDome(*h, {{"horloger_serre", half}}));
    states.push_back(localDome(*h, {{"horloger_serre", bitsOf(b, "ambush") | bitsOf(b, "mission") | bitsOf(b, "gigaboss")}}));
    // Le Glacier de Demain open too: half repaired, then repaired with its guardian awake, then fallen (two guardians fallen).
    const Branch& gl = glacier();
    uint32_t glHalf = bitsOf(gl, "ambush");
    for (int n = 0; const ObjectiveInfo* o : gl.missions())
        if (n++ < 5) glHalf |= 1u << o->index;
    states.push_back(localDome(*h, {{"horloger_glacier", glHalf}}));
    states.push_back(localDome(*h, {{"horloger_glacier", bitsOf(gl, "ambush") | bitsOf(gl, "mission")}}));
    states.push_back(localDome(*h, {{"horloger_serre", bitsOf(b, "ambush") | bitsOf(b, "mission") | bitsOf(b, "gigaboss")},
                                    {"horloger_glacier", bitsOf(gl, "ambush") | bitsOf(gl, "mission") | bitsOf(gl, "gigaboss")}}));
    CHECK(states[0].worlds.size() == 6);
    CHECK(states[0].worlds[0].open && states[0].worlds[0].repair == 0 && states[0].worlds[0].boss == BossState::Asleep);
    CHECK(states[1].worlds[0].repair > 0 && states[1].worlds[0].repair < 100);
    CHECK(states[2].worlds[0].repair == 100 && states[2].worlds[0].boss == BossState::Fallen && states[2].fallen == 1 && !states[2].finalOpen);
    CHECK(states[0].worlds[1].open && states[0].worlds[1].reason.empty() && states[0].worlds[1].repair == 0 && states[0].worlds[1].boss == BossState::Asleep);
    CHECK(states[3].worlds[1].repair > 0 && states[3].worlds[1].repair < 100);
    CHECK(states[4].worlds[1].repair == 100 && states[4].worlds[1].boss == BossState::Awake);
    CHECK(states[5].worlds[1].boss == BossState::Fallen && states[5].fallen == 2 && !states[5].finalOpen);
    // La Forge en Boucle (6 h): open, nothing repaired yet (tests/test_raid_forge.cpp: its own Dôme).
    CHECK(states[0].worlds[2].world->part == "horloger_forge");
    CHECK(states[0].worlds[2].open && states[0].worlds[2].reason.empty() && states[0].worlds[2].repair == 0 && states[0].worlds[2].boss == BossState::Asleep);
    // Les Ruines d'Aethra (8 h): open, nothing repaired yet (tests/test_raid_ruines.cpp).
    CHECK(states[0].worlds[3].world->part == "horloger_ruines");
    CHECK(states[0].worlds[3].open && states[0].worlds[3].reason.empty() && states[0].worlds[3].repair == 0 && states[0].worlds[3].boss == BossState::Asleep);
    // Les Archives Figées (10 h): open, nothing repaired yet.
    CHECK(states[0].worlds[4].world->part == "horloger_archives");
    CHECK(states[0].worlds[4].open && states[0].worlds[4].reason.empty() && states[0].worlds[4].repair == 0 && states[0].worlds[4].boss == BossState::Asleep);
    // Le Cadran Central (12 h, the last of the dial): open too (tests/test_raid_cadran.cpp).
    CHECK(states[0].worlds[5].world->part == "horloger_cadran");
    CHECK(states[0].worlds[5].open && states[0].worlds[5].reason.empty() && states[0].worlds[5].repair == 0 && states[0].worlds[5].boss == BossState::Asleep);
    for (size_t k = 6; k < states[0].worlds.size(); ++k) CHECK(!states[0].worlds[k].open && !states[0].worlds[k].reason.empty());

    for (Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}})
        for (Language lang : {Language::French, Language::English}) {
            rig.app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
            rig.app.renderer().refreshOutputSize();
            i18n::setLanguage(lang);
            rig.app.runFrames(1);
            UIContext& ui = g.ui;
            ui.begin(rig.app, 1.0f / 60.0f);
            const float W = ui.screenW(), H = ui.screenH();
            const Rect screen{0, 0, W, H};
            for (const DomeState& d : states)
                for (int sel : {0, 1, 5}) {
                    const horlogerdome::Layout l = horlogerdome::layout(ui, d, sel, W, H);
                    std::vector<Rect> boxes{l.title, l.note, l.core, l.panel, l.keys};
                    for (const Rect& r : boxes) CHECK(inside(r, screen));
                    CHECK(l.nodes.size() == d.worlds.size() && l.labels.size() == d.worlds.size());
                    std::vector<Rect> dial;
                    for (size_t i = 0; i < l.nodes.size(); ++i) {
                        dial.push_back(l.nodes[i]);
                        dial.push_back(l.labels[i]);
                    }
                    dial.push_back(l.core);
                    for (size_t i = 0; i < dial.size(); ++i) {
                        CHECK(inside(dial[i], screen));
                        CHECK(!overlaps(dial[i], l.panel));
                        CHECK(!overlaps(dial[i], l.title) && !overlaps(dial[i], l.note) && !overlaps(dial[i], l.keys));
                        for (size_t j = i + 1; j < dial.size(); ++j)
                            if (!(i % 2 == 0 && j == i + 1)) {  // a node and its own label touch
                                if (overlaps(dial[i], dial[j]))
                                    std::printf("  [%s %.0f] cadran : %zu (%.0f,%.0f %.0fx%.0f) sur %zu (%.0f,%.0f %.0fx%.0f)\n", lang == Language::French ? "fr" : "en", size.x, i,
                                                dial[i].x, dial[i].y, dial[i].w, dial[i].h, j, dial[j].x, dial[j].y, dial[j].w, dial[j].h);
                                CHECK(!overlaps(dial[i], dial[j]));
                            }
                    }
                    // The panel: its lines one under the other, over its buttons; the buttons side by side.
                    CHECK(inside(l.enter, l.panel) && inside(l.back, l.panel));
                    CHECK(!overlaps(l.enter, l.back));
                    CHECK(!l.rows.empty());
                    for (size_t i = 0; i < l.rows.size(); ++i) {
                        CHECK(inside(l.rows[i], l.panel));
                        CHECK(l.rows[i].bottom() <= l.back.y + 0.5f);
                        if (i > 0) CHECK(l.rows[i].y >= l.rows[i - 1].bottom() - 0.5f);
                    }
                    CHECK(!horlogerdome::panelLines(d, sel).empty());
                }
            ui.end();
        }
    i18n::setLanguage(Language::French);
}

namespace {

int envOr(const char* name, int fallback) {
    const char* v = std::getenv(name);
    return v && *v ? std::atoi(v) : fallback;
}

/// The floor (1 to 5) of a feet's height in the Serre's grid (its floors' tops, from the level's metadata).
int floorOf(const RaidRun& run, float feetY) {
    const Json& grid = run.world().level().metadata["raid"]["grid"]["tops"];
    int f = 1;
    for (size_t k = 0; k < grid.size(); ++k)
        if (feetY <= grid[k].get<float>() + 4.0f) f = static_cast<int>(k) + 1;
    return f;
}

struct WorldRun {
    int took = -1;  // steps to the arena's zone (-1: not within the limit)
    int fell = -1;  // steps to the guardian's fall (fight: -1 not within the limit)
    uint32_t state = 0;
    int doneMissions = 0, doneAmbushes = 0;
};

/// The simulated players of a test play the Serre's world from `state`, the world's state kept as the server would (what they
/// do counts at once), until one of them is in its arena's zone (or `limit` steps); `fight`: on until its guardian falls.
WorldRun playWorld(Svc& s, uint32_t state, int bots, int limit, bool invincible, bool verbose, bool fight = false, const Branch* world = nullptr,
                   const char* guardian = "serre_jardinier") {
    const Branch& b = world ? *world : serre();
    RaidRun::Test t;
    t.on = true;
    t.invincible = true;
    t.players = bots;
    TestSession session(s.ws(), b, t);
    session.setAdminSeated(false);
    session.setFreeSeatPlayed(true);
    session.setBotsInvincible(invincible);
    session.setSkill(BotSkill::Skilled);
    session.setBotSeed(static_cast<uint32_t>(envOr("COSMIC_HORLOGER_SEED", 0)));
    session.setBranchState(state);
    WorldRun out;
    CHECK(session.begin(1));
    // An investigation (COSMIC_HORLOGER_AT=x,y): every seat starts there.
    if (const char* at = std::getenv("COSMIC_HORLOGER_AT")) {
        float x = 0.0f, y = 0.0f;
        if (std::sscanf(at, "%f,%f", &x, &y) == 2)
            for (int seat = 0; seat < session.run().world().teamSize(); ++seat) session.run().world().playerAt(seat).teleportTo({x, y});
    }
    const auto t0 = std::chrono::steady_clock::now();
    for (int k = 0; k < limit; ++k) {
        session.step(InputFrame{});
        out.state = session.branchState() | session.run().localDone();
        bool arrived = false;
        for (int seat = 0; seat < bots; ++seat) arrived = arrived || session.run().zoneOf(seat) == 2;
        if (arrived && out.took < 0) out.took = k + 1;
        if (arrived && !fight) break;
        if (fight && Branch::done(out.state, b.objectiveIndex(guardian))) {
            out.fell = k + 1;
            break;
        }
        // An investigation (COSMIC_HORLOGER_FINE=<minute>): seat 0 step by step for 6 s from that minute.
        if (const int fine = envOr("COSMIC_HORLOGER_FINE", -1); fine >= 0 && k >= fine * 60 * kSimHz && k < fine * 60 * kSimHz + 6 * kSimHz && k % 3 == 0) {
            const Player& pl = session.run().world().playerAt(0);
            const auto& bb = session.bots().bots()[0];
            std::printf("    pas %d (%.1f, %.1f) v (%.0f, %.0f) %s chemin %zu/%zu bloqué %d brave %d · %s · %s\n", k, pl.feet().x, pl.feet().y, pl.vel.x, pl.vel.y,
                        pl.grounded() ? "au sol" : "en l'air", bb.at, bb.path.size(), bb.blocked, bb.brave,
                        raid::nav::intentText(session.bots().moveThought(0).intent), bb.moveText.c_str());
        }
        if (verbose && k % (envOr("COSMIC_HORLOGER_EVERY", 60) * kSimHz) == 0) {
            const RaidRun& r = session.run();
            int floors[6] = {0, 0, 0, 0, 0, 0};
            if (r.zone() == 1)
                for (int seat = 0; seat < r.world().teamSize(); ++seat) ++floors[std::clamp(floorOf(r, r.world().playerAt(seat).feet().y), 1, 5)];
            int amb = 0;
            for (const ObjectiveInfo& o : b.objectives) amb += o.role == "ambush" && Branch::done(out.state, o.index) ? 1 : 0;
            std::printf("  t=%3d min · zone %d · réparation %3d %% · embuscades %d · étages [%d %d %d %d %d] · %s\n", k / (60 * kSimHz), r.zone(), b.repair(out.state), amb,
                        floors[1], floors[2], floors[3], floors[4], floors[5], session.bots().plan().c_str());
            if (std::getenv("COSMIC_HORLOGER_TRACE")) std::printf("     état 0x%llx\n", static_cast<unsigned long long>(out.state));
            if (std::getenv("COSMIC_HORLOGER_TRACE") && r.zone() == 1 && k >= envOr("COSMIC_HORLOGER_FROM", 0) * 60 * kSimHz) {
                const Missions* ms = r.missions();
                for (size_t m = 0; ms && m < r.rules().missions.size(); ++m) {
                    const Missions::View v = ms->view(r.rules().missions[m], m, r.world(), r.mask());
                    if (v.available && !v.done) std::printf("     mission %s : %s\n", r.rules().missions[m].id.c_str(), v.count.c_str());
                }
                const GameWorld& w = r.world();
                for (int seat = 0; seat < w.teamSize(); ++seat) {
                    const auto& th = session.bots().thought(seat);
                    const Player& pl = w.playerAt(seat);
                    const auto& bb = session.bots().bots()[static_cast<size_t>(seat)];
                    std::printf("     siège %d (%.0f, %.0f) tâche %d but (%.0f, %.0f) noeud %d chemin %zu/%zu immobile %d : %s · %s\n", seat, pl.feet().x, pl.feet().y,
                                static_cast<int>(bb.task), bb.goal.x, bb.goal.y, bb.goalNode, bb.at, bb.path.size(), bb.still, th.intent.c_str(), th.move.c_str());
                    // What may hold it back (the shots and the enemies near it).
                    for (const Projectile& p : w.projectiles())
                        if (p.alive && !p.fromPlayer && (p.pos - pl.center()).lengthSq() < 500.0f * 500.0f)
                            std::printf("       tir (%.0f, %.0f) v (%.0f, %.0f) âge %.1f / %.1f · %s\n", p.pos.x, p.pos.y, p.vel.x, p.vel.y, p.age, p.life, p.clip.c_str());
                    for (const auto& e : w.enemies())
                        if (e->alive() && (e->center() - pl.center()).lengthSq() < 500.0f * 500.0f)
                            std::printf("       ennemi %s (%.0f, %.0f) %s\n", e->def().id.c_str(), e->center().x, e->center().y, e->dormant() ? "endormi" : "");
                    if (seat != 0) continue;
                    // Its way (the next nodes and how it goes there) and the dangers it reads near it.
                    std::printf("       pilote : %s\n", raid::nav::intentText(session.bots().moveThought(seat).intent));
                    {
                        // The grip of the ground under its feet (a frost that never melted: BossHazards).
                        float grip = -1.0f;
                        w.physics().forEachIn(Rect{pl.feet().x - 6.0f, pl.feet().y - 2.0f, 12.0f, 8.0f}, [&](const Collider& c) {
                            grip = grip < 0.0f ? c.friction : std::min(grip, c.friction);
                        });
                        std::printf("       adhérence sous ses pieds %.2f · glaces %zu\n", grip, w.hazards().ice().size());
                    }
                    if (const NavGraph* g = session.bots().nav())
                        for (size_t k = bb.at; k < bb.path.size() && k < bb.at + 5; ++k) {
                            const int n = bb.path[k];
                            const int prev = k > 0 ? bb.path[k - 1] : -1;
                            std::printf("       noeud %d (%.0f, %.0f) %d\n", n, g->node(n).feet.x, g->node(n).feet.y, prev >= 0 ? static_cast<int>(g->moveBetween(prev, n)) : -1);
                        }
                    for (const raid::bots::Danger& d : session.bots().dangersNow())
                        if (std::fabs(d.area.center().x - pl.center().x) < 700.0f && std::fabs(d.area.center().y - pl.center().y) < 900.0f)
                            std::printf("       danger %d [%.0f %.0f %.0f %.0f] dans %d dure %d siège %d\n", static_cast<int>(d.kind), d.area.x, d.area.y, d.area.w, d.area.h, d.in, d.last,
                                        d.seat);
                }
            }
            std::fflush(stdout);
        }
    }
    for (const ObjectiveInfo& o : b.objectives) {
        if (!Branch::done(out.state, o.index)) continue;
        out.doneMissions += o.role == "mission" ? 1 : 0;
        out.doneAmbushes += o.role == "ambush" ? 1 : 0;
    }
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("  %d joueurs simulés%s : %s en %.1f min de jeu (%.0f s réelles), %d missions, %d embuscades, réparation %d %%, %d sauvetages du test\n", bots,
                invincible ? " (invincibles)" : "", out.took > 0 ? "zone de l'arène atteinte" : "PAS ARRIVÉS", (out.took > 0 ? out.took : limit) / (60.0 * kSimHz), secs,
                out.doneMissions, out.doneAmbushes, b.repair(out.state), session.rescues());
    if (fight)
        std::printf("  son gardien %s\n", out.fell > 0 ? ("tombé après " + std::to_string((out.fell - out.took) / kSimHz) + " s de combat").c_str() : "DEBOUT");
    CHECK(session.run().takeReports().empty());  // a test: never a report
    return out;
}

}  // namespace

TEST_CASE("horloger bench: la Serre by 8 simulated players from its start to its sealed door, each minute (COSMIC_HORLOGER_BENCH)") {
    // A measure (an hour of play): COSMIC_HORLOGER_BENCH=1, _BOTS (8), _MINUTES (75), _MORTAL (1: not invincible), _SEED.
    if (!std::getenv("COSMIC_HORLOGER_BENCH")) {
        std::printf("  (mesure : COSMIC_HORLOGER_BENCH=1)\n");
        return;
    }
    Svc s;
    // COSMIC_HORLOGER_STATE: the world's state to start from (a mask: the objectives already done).
    const char* from = std::getenv("COSMIC_HORLOGER_STATE");
    const uint32_t state = static_cast<uint32_t>(std::strtoul(from ? from : "0", nullptr, 0));
    const WorldRun r = playWorld(s, state, envOr("COSMIC_HORLOGER_BOTS", 8), envOr("COSMIC_HORLOGER_MINUTES", 75) * 60 * kSimHz, envOr("COSMIC_HORLOGER_MORTAL", 0) == 0, true);
    CHECK(r.took > 0);
}

namespace {

/// Every node of `g` reached from `from` (the lifts in `stopped` not ridden).
std::vector<char> reached(const NavGraph& g, const std::vector<int>& from, const std::set<uint32_t>& stopped) {
    std::vector<char> seen(static_cast<size_t>(g.size()), 0);
    auto blocked = [&](int n) {
        const int m = g.node(n).mover;
        return m >= 0 && stopped.count(g.movers()[static_cast<size_t>(m)].collider) != 0;
    };
    std::vector<int> stack;
    for (int f : from)
        if (f >= 0 && !seen[static_cast<size_t>(f)]) {
            seen[static_cast<size_t>(f)] = 1;
            stack.push_back(f);
        }
    while (!stack.empty()) {
        const int n = stack.back();
        stack.pop_back();
        for (const NavGraph::Edge& e : g.edges(n)) {
            if (seen[static_cast<size_t>(e.to)] || blocked(n) || blocked(e.to)) continue;
            seen[static_cast<size_t>(e.to)] = 1;
            stack.push_back(e.to);
        }
    }
    return seen;
}

Rect bodyAt(Vec2 feet) { return {feet.x - 5.0f, feet.y - 22.0f, 10.0f, 22.0f}; }

/// What the simulated players can reach in the Serre's world with `state`: its goods lifts running once their ambushes are
/// beaten (their players on them), from its start.
struct Reach {
    std::unique_ptr<RaidRun> run;
    NavGraph g;
    std::vector<char> seen;
    bool at(const Rect& r) const {
        for (int n = 0; n < g.size(); ++n)
            if (seen[static_cast<size_t>(n)] && g.node(n).mover < 0 && r.intersects(bodyAt(g.node(n).feet))) return true;
        return false;
    }
    /// The highest floor reached (1 to 5: the floors' tops from the level).
    int highest() const {
        const Json& tops = run->world().level().metadata["raid"]["grid"]["tops"];
        int best = 0;
        for (int n = 0; n < g.size(); ++n) {
            if (!seen[static_cast<size_t>(n)] || g.node(n).mover >= 0) continue;
            int f = 1;
            for (size_t k = 0; k < tops.size(); ++k)
                if (g.node(n).feet.y <= tops[k].get<float>() + 4.0f) f = static_cast<int>(k) + 1;
            best = std::max(best, f);
        }
        return best;
    }
};

Reach reachIn(Svc& s, uint32_t state, const Branch* world = nullptr) {
    Reach r;
    RaidRun::Test t;
    t.on = true;
    t.invincible = true;
    t.players = 2;
    r.run = std::make_unique<RaidRun>(s.ws(), world ? *world : serre(), kMaxInstancePlayers);
    r.run->setTest(t);
    r.run->setQuiet(true);
    CHECK(r.run->begin(state, 1));
    GameWorld& w = r.run->world();
    const ZoneRules& rules = r.run->rules();
    std::set<uint32_t> stopped;
    for (const CoopPlate& c : rules.coops) {
        bool ready = true;
        for (int a : c.ambushIndex) ready = ready && (a < 0 || Branch::done(state, a));
        for (const std::string& id : c.targets) {
            // The Forge's vannes: a door, open for good once a player and an echo held its plate (always possible: alone, one
            // stays a turn on it and its echo joins it).
            if (auto* door = dynamic_cast<DoorEntity*>(w.entity(id))) {
                if (ready) door->setOpen(w, true, true);
                continue;
            }
            auto* mp = dynamic_cast<MovingPlatformEntity*>(w.entity(id));
            if (!mp) continue;
            if (ready) mp->handleAction(w, c.action, Json::object());
            else stopped.insert(mp->colliderId());
        }
    }
    // The Archives: a register replayed by this group opens its door (another group's only shows its sequence: RaidRun keeps
    // its door as this group left it), here as if its three mechanisms were worked in their order.
    for (const SequenceRules& q : rules.sequences)
        if (q.index >= 0 && Branch::done(state, q.index))
            if (auto* door = dynamic_cast<DoorEntity*>(w.entity(q.door))) door->setOpen(w, true, true);
    r.g.build(w, rules.magma.present ? rules.magma.zone : std::string());
    std::vector<int> from;
    for (const auto& [key, pts] : rules.spawns)
        if (key == "start")
            for (const Vec2& p : pts) from.push_back(r.g.locate(p));
    r.seen = reached(r.g, from, stopped);
    return r;
}

/// The ambushes of one wing up to a floor (the objectives « <world>_embuscade_<floor>_<side> »).
uint32_t wingUpTo(const Branch& b, const std::string& side, int floor) {
    const std::string prefix = b.part.substr(9);  // « horloger_serre » -> « serre »
    uint32_t m = 0;
    for (int f = 1; f <= floor; ++f)
        if (const ObjectiveInfo* o = b.objective(prefix + "_embuscade_" + std::to_string(f) + "_" + side)) m |= 1u << o->index;
    return m;
}

/// The Archives' registers a group can replay in a state: each once its wing's ambushes under its floor are beaten
/// (tools/levelgen/raid_archives.py: « archives_registre_<floor>_<side> », its door on the way up).
uint32_t registersIn(const Branch& b, uint32_t state) {
    uint32_t m = 0;
    for (const ObjectiveInfo& o : b.objectives) {
        const size_t at = o.id.find("_registre_");
        if (o.role != "archive" || at == std::string::npos) continue;
        const int floor = std::atoi(o.id.c_str() + at + 10);
        const uint32_t need = wingUpTo(b, o.id.substr(o.id.rfind('_') + 1), floor - 1);
        if ((state & need) == need) m |= 1u << o.index;
    }
    return m;
}

}  // namespace

TEST_CASE("horloger world: every mission reached once its ambushes are beaten; the floors open only with them (the well goes down, never up)") {
    Svc s;
    for (const Branch* world : {&serre(), &glacier(), &forge(), &archives(), &cadran()}) {
    const Branch& b = *world;
    std::printf("  %s\n", b.part.c_str());
    const uint32_t amb = bitsOf(b, "ambush");
    // Every ambush beaten (the lifts running) and, in the Archives, every register replayed: every mission's places are
    // reached — its pieces and the mechanism, its keys, its plates and its lever, its defended mechanism — and the portal.
    {
        Reach r = reachIn(s, amb | registersIn(b, amb), world);
        const ZoneRules& rules = r.run->rules();
        if (r.highest() != 5) std::printf("  étage %d atteint au plus\n", r.highest());
        CHECK(r.highest() == 5);
        for (const MissionRules& m : rules.missions) {
            std::vector<Rect> places{m.target.expanded(16.0f)};
            for (const Vec2& p : m.pieces) places.push_back(Missions::pieceBox(p).expanded(Missions::kPickupReach));
            for (const Rect& k : m.keys) places.push_back(k.expanded(160.0f));  // struck from a few tiles (a wave)
            for (const MissionPlate& p : m.plates) places.push_back(p.rect);
            for (const Rect& p : places) {
                const bool ok = r.at(p);
                if (!ok) std::printf("  %s : (%.0f, %.0f %.0f × %.0f) pas atteint\n", m.id.c_str(), p.x, p.y, p.w, p.h);
                CHECK(ok);
            }
        }
        for (const Passage& p : rules.passages)
            if (p.lock == "repair") CHECK(r.at(p.rect.expanded(16.0f)));
        // The Archives: each register's book and its three mechanisms.
        for (const SequenceRules& q : rules.sequences) {
            std::vector<Rect> places{q.book.expanded(12.0f)};
            for (const std::string& id : q.levers)
                if (const LevelEntity* e = r.run->world().entity(id)) places.push_back(e->box.expanded(16.0f));
            CHECK(places.size() == 4);
            for (const Rect& p : places) {
                const bool ok = r.at(p);
                if (!ok) std::printf("  %s : (%.0f, %.0f %.0f × %.0f) pas atteint\n", q.id.c_str(), p.x, p.y, p.w, p.h);
                CHECK(ok);
            }
        }
    }
    // The Archives' books are on the way: without their registers, never the top floor.
    if (registersIn(b, amb) != 0) {
        Reach r = reachIn(s, amb, world);
        std::printf("  toutes les embuscades, sans les registres : étage %d atteint au plus\n", r.highest());
        CHECK(r.highest() < 5);
    }
    // Nothing beaten: only the first floor. Floor by floor: with every ambush of both wings up to floor k (and the registers they
    // allow), nothing above floor k + 1 (the ways up are behind the gates; the well's balconies only lead down).
    for (int k = 0; k <= 4; ++k) {
        uint32_t state = wingUpTo(b, "ouest", k) | wingUpTo(b, "est", k);
        state |= registersIn(b, state);
        Reach r = reachIn(s, state, world);
        const int top = r.highest();
        std::printf("  embuscades des deux ailes jusqu'à l'étage %d : étage %d atteint au plus\n", k, top);
        CHECK(top <= k + 1);
        CHECK(top >= std::min(5, k + 1));
        // Each wing's mission of floor k + 1 waits for its ambush of that floor: not reached (nor done: Missions::available).
        if (k + 1 <= 5)
            for (const MissionRules& m : r.run->rules().missions) {
                const std::string tail = "_" + std::to_string(k + 1) + "_";
                if (m.id.find(tail) == std::string::npos) continue;
                // Its own places (a carry's pieces, its keys, its plates and lever, its mechanism: the well's is everyone's).
                std::vector<Rect> own;
                if (m.kind == MissionKind::Hold || m.kind == MissionKind::Defend) own.push_back(m.target.expanded(16.0f));
                for (const Vec2& p : m.pieces) own.push_back(Missions::pieceBox(p).expanded(Missions::kPickupReach));
                for (const Rect& key : m.keys) own.push_back(key.expanded(16.0f));
                for (const MissionPlate& p : m.plates) own.push_back(p.rect);
                bool ok = true;
                for (const Rect& p : own) ok = ok && !r.at(p);
                if (!ok) std::printf("  %s atteinte avant son embuscade\n", m.id.c_str());
                CHECK(ok);
                CHECK(!Missions::available(m, state));
            }
    }
    }
}

TEST_CASE("horloger simulated raid: 8 simulated players do the Serre's ambushes and its 11 missions, take its portal and its armory, and defeat the Gardener in its arena") {
    Svc s;
    const Branch& b = serre();
    // A measure (docs/HORLOGER.md §21): COSMIC_HORLOGER_MORTAL=1 (they can fall, and are raised), _MINUTES (55), _SEED, _VERBOSE.
    const WorldRun r = playWorld(s, 0, 8, envOr("COSMIC_HORLOGER_MINUTES", 55) * 60 * kSimHz, envOr("COSMIC_HORLOGER_MORTAL", 0) == 0,
                                 std::getenv("COSMIC_HORLOGER_VERBOSE") != nullptr, true);
    CHECK(r.took > 0);
    CHECK(r.doneMissions == static_cast<int>(b.missions().size()));
    CHECK(r.doneAmbushes == std::popcount(bitsOf(b, "ambush")));
    CHECK(b.repaired(r.state));
    // Its arena opens on its fight (no sealed door), its guardian falls to them: the Dôme says « tombé ».
    CHECK(r.fell > r.took);
    CHECK(Branch::done(r.state, b.objectiveIndex("serre_jardinier")));
    CHECK(bossStateOf(b, r.state) == BossState::Fallen);
    RaidRun::Test t;
    t.on = true;
    t.players = 2;
    RaidRun arena(s.ws(), b, kMaxInstancePlayers);
    arena.setTest(t);
    arena.setQuiet(true);
    CHECK(arena.begin(0, 2));
    CHECK(!arena.world().level().metadata["raid"].contains("sealed") || arena.world().level().metadata["raid"]["sealed"].is_null());
    CHECK(arena.rules().sealedLabel.empty());
    CHECK(arena.gigaboss().present());
}

TEST_CASE("horloger simulated raid: 8 simulated players do the Glacier's ambushes and its 11 missions, take its portal and its armory, and defeat the Frost Colossus in its arena") {
    Svc s;
    const Branch& b = glacier();
    // A measure (§21): COSMIC_HORLOGER_MORTAL=1, _MINUTES (60), _SEED.
    const WorldRun r = playWorld(s, 0, 8, envOr("COSMIC_HORLOGER_MINUTES", 60) * 60 * kSimHz, envOr("COSMIC_HORLOGER_MORTAL", 0) == 0,
                                 std::getenv("COSMIC_HORLOGER_VERBOSE") != nullptr, true, &b, "glacier_colosse");
    CHECK(r.took > 0);
    CHECK(r.doneMissions == static_cast<int>(b.missions().size()));
    CHECK(r.doneAmbushes == std::popcount(bitsOf(b, "ambush")));
    CHECK(b.repaired(r.state));
    CHECK(r.fell > r.took);
    CHECK(Branch::done(r.state, b.objectiveIndex("glacier_colosse")));
    CHECK(bossStateOf(b, r.state) == BossState::Fallen);
}

TEST_CASE("horloger simulated raid: 8 simulated players do the Archives' ambushes, its 11 missions and its two registers (each book read, its mechanisms each at its hour), and defeat the Librarian") {
    Svc s;
    const Branch& b = archives();
    // COSMIC_HORLOGER_STATE (an investigation): the world's state to start from.
    const char* from = std::getenv("COSMIC_HORLOGER_STATE");
    const uint32_t state = static_cast<uint32_t>(std::strtoul(from ? from : "0", nullptr, 0));
    // A measure: COSMIC_HORLOGER_MORTAL=1 (they can fall, and are raised), _MINUTES (65), _SEED.
    const WorldRun r = playWorld(s, state, 8, envOr("COSMIC_HORLOGER_MINUTES", 65) * 60 * kSimHz, envOr("COSMIC_HORLOGER_MORTAL", 0) == 0,
                                 std::getenv("COSMIC_HORLOGER_VERBOSE") != nullptr, true, &b, "archives_bibliothecaire");
    int registers = 0;
    for (const ObjectiveInfo& o : b.objectives) registers += o.role == "archive" && Branch::done(r.state, o.index) ? 1 : 0;
    std::printf("  les Archives : %d registres ouverts sur 2\n", registers);
    CHECK(r.took > 0);
    CHECK(r.doneMissions == static_cast<int>(b.missions().size()));
    CHECK(r.doneAmbushes == std::popcount(bitsOf(b, "ambush")));
    CHECK(registers == 2);
    CHECK(b.repaired(r.state));
    CHECK(r.fell > r.took);
    CHECK(Branch::done(r.state, b.objectiveIndex("archives_bibliothecaire")));
    CHECK(bossStateOf(b, r.state) == BossState::Fallen);
}

TEST_CASE("horloger bots (§21): an enemy on the floor above is fought from its floor — sent to the ledge under its slab, they go up to it") {
    // Seed 4 of the measures (docs/HORLOGER.md §20, §21): the echo of Aurorax of the third wave of the Archives' 4th-floor press
    // (west) stood on the 4th floor; the 8 simulated players sent against it fired from the ledge of the 3rd floor's room just
    // under its slab (from the top of a double jump that the slab stops) and never went up: the press was never repaired.
    // Here, its repair under way and the echo come, all of them are put on that ledge: none sent against it stays there.
    Svc s;
    const Branch& b = archives();
    RaidRun::Test t;
    t.on = true;
    t.invincible = true;
    t.players = 8;
    TestSession session(s.ws(), b, t);
    session.setAdminSeated(false);
    session.setFreeSeatPlayed(true);
    session.setBotsInvincible(true);
    session.setSkill(BotSkill::Skilled);
    session.setBranchState(0x60fc7fu);  // the world of seed 4 at its 26th minute: the press of the 4th floor (west) open
    CHECK(session.begin(1));
    const GameWorld& w = session.run().world();
    CHECK(w.floored());
    size_t mission = 0;
    while (mission < session.run().rules().missions.size() && session.run().rules().missions[mission].id != "archives_pressoir_4_ouest") ++mission;
    CHECK(mission < session.run().rules().missions.size());
    if (mission >= session.run().rules().missions.size()) return;
    // The echo of its waves, on its floor (the 4th: floor 3 counted from 0).
    auto echoUp = [&]() -> const Enemy* {
        const Missions* ms = session.run().missions();
        if (!ms || mission >= ms->states().size()) return nullptr;
        for (uint32_t uid : ms->states()[mission].foes)
            if (const Enemy* e = w.findEnemy(uid); e && e->alive() && !e->dormant() && e->def().id == "echo_aurorax" && w.floorAt(e->center()) == 3) return e;
        return nullptr;
    };
    // Its repair started at once (a player at its mechanism presses « Interagir »): the group's mission under way.
    const Rect mech = session.run().rules().missions[mission].target;
    session.run().world().playerAt(1).teleportTo(mech.bottomCenter());
    session.step(InputFrame{}, {{1, InputFrame{}}});
    InputFrame interact;
    interact.held = interact.pressed = 1u << static_cast<int>(Action::Interact);
    session.step(InputFrame{}, {{1, interact}});
    CHECK(session.run().missions() && session.run().missions()->states()[mission].started);
    // Then, for each player sent against the echo from another floor, how long it stays in one place (within 48 px: jumping
    // there, under the slab).
    int sent = -1, fought = 0, longest = 0;
    std::vector<int> still(8, 0);
    std::vector<Vec2> anchor(8);
    for (int k = 0; k < 3 * 60 * kSimHz; ++k) {
        session.step(InputFrame{});
        const Enemy* echo = echoUp();
        if (sent < 0 && echo) {
            // The echo come: at the press, over the ledge (where seed 4 had it, 2919), and every player on the ledge under the
            // slab (o284: x 2688 to 2992, y 592).
            sent = k;
            w.findEnemy(echo->uid())->returnTo({2919.0f, 512.0f});
            for (int seat = 0; seat < 8; ++seat) session.run().world().playerAt(seat).teleportTo({2700.0f + 36.0f * static_cast<float>(seat), 592.0f});
        }
        for (int seat = 0; seat < 8; ++seat) {
            const Player& pl = w.playerAt(seat);
            const bool against = sent >= 0 && echo && session.bots().bots()[static_cast<size_t>(seat)].target == echo->uid() && w.floorAt(pl.center()) != 3;
            fought += against ? 1 : 0;
            if (!against || (pl.feet() - anchor[static_cast<size_t>(seat)]).lengthSq() > 48.0f * 48.0f) {
                anchor[static_cast<size_t>(seat)] = pl.feet();
                still[static_cast<size_t>(seat)] = 0;
            } else {
                longest = std::max(longest, ++still[static_cast<size_t>(seat)]);
            }
        }
    }
    std::printf("  l'écho venu après %.1f s ; %.1f s de joueurs envoyés contre lui depuis un autre étage, au plus %.1f s sur place\n",
                sent / static_cast<double>(kSimHz), fought / static_cast<double>(kSimHz), longest / static_cast<double>(kSimHz));
    CHECK(sent >= 0);
    CHECK(longest < 10 * kSimHz);
}

namespace {

/// Every enemy a JSON names: the level objects of type « enemy » and any field « enemy » (the waves of a mission).
void collectEnemies(const Json& j, std::set<std::string>& out) {
    if (j.is_object()) {
        if (j.value("type", std::string()) == "enemy" && j.contains("props") && j["props"].is_object()) {
            const std::string e = j["props"].value("enemy", std::string());
            if (!e.empty()) out.insert(e);
        }
        if (j.contains("enemy") && j["enemy"].is_string()) out.insert(j["enemy"].get<std::string>());
    }
    if (j.is_object() || j.is_array())
        for (const auto& v : j) collectEnemies(v, out);
}

std::set<std::string> enemiesUnder(const std::filesystem::path& dir) {
    std::set<std::string> out;
    std::error_code ec;
    for (const auto& f : std::filesystem::recursive_directory_iterator(dir, ec))
        if (f.is_regular_file() && f.path().extension() == ".json")
            if (auto j = FileUtil::loadJson(f.path())) collectEnemies(*j, out);
    return out;
}

}  // namespace

TEST_CASE("horloger bestiary: no enemy of Asterion in the Horloger (its zones, its waves, its generators); its own, every ambush with its mini-bosses") {
    const std::filesystem::path data = Paths::dataDir();
    std::set<std::string> known;
    for (const auto& f : std::filesystem::directory_iterator(data / "enemies"))
        if (f.path().extension() == ".json") known.insert(f.path().stem().string());
    std::set<std::string> asterion = enemiesUnder(data / "raids" / "asterion");
    // Raid 1's generators (tools/levelgen/raid_*.py, the Horloger's apart: raid_horloger.py and its guardians' arenas,
    // raid_jardinier.py, raid_colosse.py, raid_forgeron.py, raid_pelerin.py, raid_archives.py, raid_bibliothecaire.py and
    // raid_sentinelle.py, and its end, raid_montee.py, whose Innommé names the guardians' parts, the Colossus' hourglass among
    // them): every id of data/enemies they name.
    const std::filesystem::path tools = Paths::installDir() / "tools" / "levelgen";
    std::error_code ec;
    for (const auto& f : std::filesystem::directory_iterator(tools, ec)) {
        const std::string name = f.path().filename().string();
        if (name.rfind("raid_", 0) != 0 || f.path().extension() != ".py" || name == "raid_horloger.py" || name == "raid_jardinier.py" ||
            name == "raid_colosse.py" || name == "raid_forgeron.py" || name == "raid_pelerin.py" || name == "raid_archives.py" ||
            name == "raid_bibliothecaire.py" || name == "raid_sentinelle.py" || name == "raid_montee.py")
            continue;
        const auto text = FileUtil::readText(f.path());
        if (!text) continue;
        for (size_t a = text->find('"'); a != std::string::npos; a = text->find('"', a + 1)) {
            const size_t b = text->find('"', a + 1);
            if (b == std::string::npos) break;
            const std::string w = text->substr(a + 1, b - a - 1);
            if (known.count(w)) asterion.insert(w);
            a = b;
        }
    }
    CHECK(asterion.size() > 20);
    for (const char* e : {"golem", "bulwark", "eclat_de_roche", "gloop", "stalker", "wisp"}) CHECK(asterion.count(e) == 1);
    const std::set<std::string> horloger = enemiesUnder(data / "raids" / "horloger");
    CHECK(horloger.size() >= 8);
    for (const std::string& e : horloger) {
        if (asterion.count(e)) std::printf("  ennemi d'Asterion dans l'Horloger : %s\n", e.c_str());
        CHECK(asterion.count(e) == 0);
        CHECK(known.count(e) == 1);
    }
    // Its mini-bosses: guardians of the campaign; every ambush of the Serre, of the Glacier, of the Forge, of the Ruines and of the
    // Archives and of the Cadran has some (several), and stays an ambush (its waves, its arrows).
    Svc s;
    for (const Branch* world : {&serre(), &glacier(), &forge(), &ruines(), &archives(), &cadran()}) {
    RaidRun::Test t;
    t.on = true;
    t.players = 2;
    RaidRun run(s.ws(), *world, kMaxInstancePlayers);
    run.setTest(t);
    run.setQuiet(true);
    CHECK(run.begin(0, 1));
    GameWorld& w = run.world();
    int arenas = 0, guardians = 0;
    std::set<std::string> compositions;
    for (const auto& ent : w.entities()) {
        const auto* cz = dynamic_cast<const CombatZoneEntity*>(ent.get());
        if (!cz) continue;
        ++arenas;
        CHECK(cz->ambush());
        int here = 0;
        std::vector<std::string> kinds;
        for (const LevelObject& o : w.level().objects) {
            if (o.type != "enemy" || !cz->lists(o.id)) continue;
            kinds.push_back(o.propStr("enemy", ""));
            if (const EnemyDefinition* d = w.enemyDefinition(kinds.back()); d && d->isBoss) ++here;
        }
        std::sort(kinds.begin(), kinds.end());
        std::string comp;
        for (const std::string& k : kinds) comp += k + ",";
        CHECK(compositions.insert(comp).second);  // never the same ambush twice
        CHECK(here >= 2);
        guardians += here;
    }
    CHECK(arenas == 10);
    CHECK(w.ambushes().size() == 10);
    std::printf("  %zu ennemis dans l'Horloger, aucun d'Asterion (%zu) ; %d mini-boss dans les 10 embuscades de %s\n", horloger.size(), asterion.size(),
                guardians, world->part.c_str());
    }
}

TEST_CASE("raid HUD layout: the names over the players and the simulated players' bubbles never under a panel, a title or an arrow, never over one another") {
    Rig rig;
    GameServices& g = *rig.g;
    for (Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}}) {
        rig.app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
        rig.app.renderer().refreshOutputSize();
        rig.app.runFrames(1);
        UIContext& ui = g.ui;
        ui.begin(rig.app, 1.0f / 60.0f);
        const float W = ui.screenW(), H = ui.screenH();
        const Rect screen{0, 0, W, H};
        // The raids' panels as they stand (the group and the clock at the left, « Ce qu'il reste à faire » at the right, the
        // chat at the bottom), a guardian's title in the middle, arrows on the border with their counts.
        const std::vector<Rect> panels{{W * 0.01f, H * 0.23f, W * 0.14f, H * 0.31f}, {W * 0.825f, H * 0.45f, W * 0.165f, H * 0.28f},
                                       {W * 0.01f, H * 0.76f, W * 0.23f, H * 0.17f}};
        const Rect title{W * 0.22f, H * 0.32f, W * 0.56f, H * 0.12f};
        const std::vector<Rect> arrows{{W * 0.005f, H * 0.62f, W * 0.04f, H * 0.07f}, {W * 0.03f, H * 0.66f, W * 0.035f, H * 0.04f},
                                       {W * 0.95f, H * 0.33f, W * 0.04f, H * 0.07f}};
        std::vector<Rect> blocking = panels;
        blocking.push_back(title);
        // The names: wished over players standing right under, beside and around the panels and the title.
        std::vector<Rect> taken;
        int shown = 0, hidden = 0;
        const float lw = W * 0.08f, lh = H * 0.022f;
        for (float x : {W * 0.02f, W * 0.1f, W * 0.15f, W * 0.3f, W * 0.5f, W * 0.8f, W * 0.84f, W * 0.95f})
            for (float y : {H * 0.25f, H * 0.4f, H * 0.53f, H * 0.6f, H * 0.7f}) {
                const std::optional<Rect> r = Hud::placeWorldLabel({x - lw * 0.5f, y - lh, lw, lh}, taken, blocking, W, H, 2.0f, 2.0f);
                if (!r) {
                    ++hidden;
                    continue;
                }
                ++shown;
                CHECK(screen.containsRect(*r));
                for (const Rect& p : blocking) CHECK(!r->intersects(p));
                for (const Rect& o : taken) CHECK(!o.intersects(*r));
                CHECK(std::fabs(r->center().x - x) <= lw * 1.01f);  // still over its player
                taken.push_back(*r);
            }
        CHECK(shown > 10);
        CHECK(hidden > 0);
        // Without panels (solo, co-op): as before (only moved up past the others).
        const std::optional<Rect> solo = Hud::placeWorldLabel({W * 0.02f, H * 0.3f, lw, lh}, {}, {}, W, H, 2.0f, 2.0f);
        CHECK(solo.has_value() && solo->x == W * 0.02f);
        // The bubbles: eight players huddled by the left panels, under the title, by the arrows.
        std::vector<botsui::ThoughtView> in;
        std::vector<Rect> bodies;
        for (int i = 0; i < 8; ++i) {
            botsui::ThoughtView v;
            v.seat = i;
            v.body = {W * (0.05f + 0.06f * static_cast<float>(i)), H * (0.5f + 0.02f * static_cast<float>(i % 3)), W * 0.02f, H * 0.06f};
            v.color = Color{static_cast<uint8_t>(60 + 20 * i), 200, 255, 255};
            v.role = i % 2 ? "Frappeur" : "Réanimateur";
            v.intent = "embuscade : frappe Écho : Reine sporale";
            v.move = "attend que ça passe";
            bodies.push_back(v.body);
            in.push_back(v);
        }
        std::vector<Rect> avoid = blocking;
        avoid.insert(avoid.end(), arrows.begin(), arrows.end());
        avoid.insert(avoid.end(), taken.begin(), taken.end());
        const std::vector<botsui::Bubble> out = botsui::layoutThoughts(ui, in, avoid, bodies, screen);
        int dots = 0;
        for (size_t i = 0; i < out.size(); ++i) {
            const Rect& b = out[i].box;
            dots += out[i].dot ? 1 : 0;
            CHECK(screen.containsRect(b));
            for (const Rect& a : avoid) CHECK(!a.intersects(b));
            for (const Rect& body : bodies) CHECK(!body.intersects(b));
            for (size_t j = i + 1; j < out.size(); ++j) CHECK(!b.intersects(out[j].box));
        }
        CHECK(out.size() <= in.size());
        CHECK(out.size() > static_cast<size_t>(dots));  // the text of some, at least
        std::printf("  %.0f × %.0f : %d noms placés, %d masqués ; %zu bulles dont %d réduites à un point\n", W, H, shown, hidden, out.size(), dots);
        ui.end();
    }
}
