// Raid « L'Horloger » (docs/HORLOGER.md « Le Jardinier »): LE JARDINIER, gigaboss of the Serre d'Avant, in its trial arena
// (data/raids/essais/jardinier, tools/levelgen/raid_jardinier.py), its routine (game/raid/JardinierRoutine): enormous, its
// health for 2 to 8 seats, the same digest on two computers and through the relay, its shears cutting whoever is in their
// wedge (never above it, never behind a vine), a seed under every player that bursts into a vine (a platform; whoever stays is
// seized, freed when its knot breaks), its brambles from the walls (they wither back when its spring is jammed), its four
// winding keys held together, its mad hour (the arena's time faster, the players' own kept, normal again while it is jammed),
// its sheet (sound data, its fixed panels hold their texts), the simulated players' tactic, its sprites and its arena the
// generators' output.

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/core/Application.h"
#include "engine/core/I18n.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/achievements/Achievements.h"
#include "game/content/ContentDatabase.h"
#include "game/coop/CoopProtocol.h"
#include "game/coop/CoopRelay.h"
#include "game/cosmetics/Collection.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/raid/Horloger.h"
#include "game/raid/JardinierRoutine.h"
#include "game/raid/RaidBranch.h"
#include "game/raid/RaidRun.h"
#include "game/raid/RaidSheets.h"
#include "game/raid/RaidTest.h"
#include "game/raid/bots/BossTactic.h"
#include "tests/TestFramework.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/RaidSheetsScene.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;
using namespace cosmic::coopnet;

#ifdef _WIN32
#define COSMIC_JD_NULL "NUL"
#else
#define COSMIC_JD_NULL "/dev/null"
#endif

namespace {

constexpr int R = static_cast<int>(Action::MoveRight);
constexpr int L = static_cast<int>(Action::MoveLeft);
constexpr int J = static_cast<int>(Action::Jump);
constexpr int A = static_cast<int>(Action::Attack);
constexpr int kLair = 1;  // its trial arena: its lair alone

struct Services {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    Services() {
        content.reload();
        res.init(nullptr, &audio);
    }
    WorldServices ws() { return WorldServices{res, audio, content, nullptr, 0.0f, 1.0f}; }
};

const raid::Branch* lairBranch() {
    const raid::Branch* b = raid::Branch::builtin("jardinier");
    CHECK(b != nullptr);
    return b;
}

std::vector<InputFrame> still(int players) {
    std::vector<InputFrame> f(raid::kMaxInstancePlayers);
    for (int k = players; k < raid::kMaxInstancePlayers; ++k) f[static_cast<size_t>(k)].flags = InputFrame::Vacant;
    return f;
}

InputFrame scripted(int seat, uint32_t t) {
    InputFrame f;
    const uint32_t phase = (t / (60 + 7 * static_cast<uint32_t>(seat))) % 4;
    const int dir = phase == 0 || phase == 1 ? 1 : (phase == 2 ? -1 : 0);
    if (dir > 0) f.held |= 1u << R;
    if (dir < 0) f.held |= 1u << L;
    f.moveX = static_cast<int8_t>(dir * 127);
    if ((t + static_cast<uint32_t>(seat) * 13) % 47 < 8) f.held |= 1u << J;
    if ((t + static_cast<uint32_t>(seat) * 5) % 71 < 3) f.held |= 1u << A;
    return f;
}

struct Edges {
    std::vector<InputFrame> prev;
    explicit Edges(int n) : prev(static_cast<size_t>(n)) {}
    InputFrame operator()(int seat, InputFrame f) {
        InputFrame& p = prev[static_cast<size_t>(seat)];
        f.pressed = f.held & ~p.held;
        f.released = p.held & ~f.held;
        p = f;
        return f;
    }
};

Enemy* bossOf(raid::RaidRun& run) {
    for (auto& e : run.world().enemies())
        if (e->objectId() == run.rules().gigaboss.boss) return e.get();
    return nullptr;
}

void intoArena(raid::RaidRun& run, int players) {
    const raid::ArenaInfo& a = run.rules().arena;
    for (int i = 0; i < players; ++i) run.world().playerAt(i).teleportTo({a.entry.x + 160.0f + 40.0f * static_cast<float>(i), a.floor});
}

bool engage(raid::RaidRun& run, int players, int limit = 900) {
    const auto f = still(players);
    for (int t = 0; t < limit && !run.gigaboss().engaged(); ++t) {
        if (t % 30 == 0) intoArena(run, players);
        run.step(f.data(), static_cast<int>(f.size()), 0);
    }
    return run.gigaboss().engaged();
}

raid::RaidRun::Test adminTest(int players, int phase, bool invincible = true) {
    raid::RaidRun::Test t;
    t.on = true;
    t.invincible = invincible;
    t.players = players;
    t.startPhase = phase;
    return t;
}

const raid::JardinierRoutine* routineOf(const raid::RaidRun& run) { return dynamic_cast<const raid::JardinierRoutine*>(run.gigaboss().routine()); }

void stand(raid::RaidRun& run, int player, Vec2 feet) { run.world().playerAt(player).teleportTo(feet); }

bool overlaps(const Rect& a, const Rect& b) {
    return a.x < b.right() - 0.5f && b.x < a.right() - 0.5f && a.y < b.bottom() - 0.5f && b.y < a.bottom() - 0.5f;
}
bool inside(const Rect& in, const Rect& out) {
    return in.x >= out.x - 0.5f && in.y >= out.y - 0.5f && in.right() <= out.right() + 0.5f && in.bottom() <= out.bottom() + 0.5f;
}

}  // namespace

TEST_CASE("raid Jardinier: its sprites and its trial arena are their generators' output") {
    if (std::system("python3 -c \"import numpy, PIL\" > " COSMIC_JD_NULL " 2>&1") != 0) {
        std::printf("  (python3 + numpy + Pillow absents : vérification des générateurs du Jardinier sautée)\n");
        return;
    }
    CHECK(std::system("python3 tools/assetgen/characters/boss_o_jardinier.py --check > " COSMIC_JD_NULL " 2>&1") == 0);
    CHECK(std::system("python3 tools/levelgen/raid_jardinier.py --check > " COSMIC_JD_NULL " 2>&1") == 0);
}

TEST_CASE("raid Jardinier: an enormous gigaboss for 8 in its arena, three phases, its own rules, its health for 2 to 8 seats") {
    Services s;
    const raid::Branch* b = lairBranch();
    const EnemyDefinition* def = s.content.enemy("jardinier");
    CHECK(b != nullptr && def != nullptr);
    if (!b || !def) return;
    CHECK(def->isBoss);
    CHECK(def->phases.size() == 3);
    CHECK(def->raid == "horloger");
    CHECK(def->scale >= 2.5f);
    CHECK(def->size.x >= 200.0f && def->size.y >= 400.0f);
    for (const char* id : {"jardinier_balancier", "jardinier_ressort", "jardinier_noeud"}) CHECK(s.content.enemy(id) != nullptr);
    // A trial arena is in no list of the titan (the full raid simulated never meets it), only asked by its name.
    for (const raid::Branch* x : raid::Branch::all()) CHECK(x != b);
    CHECK(raid::Branch::testableById("essai_jardinier") == b);
    CHECK(raid::Branch::testableById("jardinier") == b);
    const raid::ZoneRules* z = b->zoneRules(kLair);
    CHECK(z != nullptr);
    if (!z) return;
    CHECK(z->gigaboss.present);
    CHECK(z->gigaboss.routine == "jardinier");
    CHECK(z->gigaboss.objective == "jardinier");
    CHECK(z->gigaboss.vents.size() == 4);  // its winding keys
    CHECK(z->gigaboss.weakSpots.size() == 3);
    CHECK(z->arena.present);
    CHECK(z->arena.rect.w >= 3000.0f);  // as wide as the raid's lairs
    for (int players : {2, 5, 8}) {
        raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
        CHECK(run.begin(0, kLair));
        CHECK(run.gigaboss().present());
        CHECK(routineOf(run) != nullptr);
        CHECK(engage(run, players));
        const Enemy* boss = bossOf(run);
        CHECK(boss != nullptr);
        if (!boss) continue;
        const float want = def->hp * raid::Gigaboss::healthFactor(run.rules().gigaboss, players);
        CHECK(std::abs(boss->maxHp() - want) < 0.5f);
        CHECK(run.gigaboss().scaledFor() == players);
    }
}

TEST_CASE("raid Jardinier: 2 and 8 players, its fight gives the same digest on two computers and through the relay") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    for (int players : {2, 8}) {
        for (int phase : {1, 3}) {  // its third phase: its mad hour (the arena's tempo) in the digest
            raid::RaidRun x(s.ws(), *b, raid::kMaxInstancePlayers), y(s.ws(), *b, raid::kMaxInstancePlayers);
            if (phase > 1) {
                x.setTest(adminTest(players, phase, false));
                y.setTest(adminTest(players, phase, false));
            }
            CHECK(x.begin(0, kLair));
            CHECK(y.begin(0, kLair));
            Edges edges(raid::kMaxInstancePlayers);
            std::vector<InputFrame> frame(raid::kMaxInstancePlayers);
            bool same = true;
            bool faster = false;
            for (uint32_t t = 0; t < 2400; ++t) {
                for (int k = 0; k < raid::kMaxInstancePlayers; ++k) {
                    InputFrame f;
                    if (k >= players) f.flags = InputFrame::Vacant;
                    else f = edges(k, scripted(k, t));
                    frame[static_cast<size_t>(k)] = f;
                }
                if (t == 30) {
                    intoArena(x, players);
                    intoArena(y, players);
                }
                x.step(frame.data(), static_cast<int>(frame.size()), 0);
                y.step(frame.data(), static_cast<int>(frame.size()), 0);
                faster = faster || x.world().arenaTempo() > 1.0f;
                if (t % 30 == 29 && x.hash() != y.hash()) same = false;
            }
            CHECK(same);
            CHECK(x.gigaboss().engaged());
            CHECK(x.contributions().canonical() == y.contributions().canonical());
            if (phase == 3) CHECK(faster);
        }
        // Through the relay of the local network, as an instance plays it.
        std::map<int, std::vector<std::vector<uint8_t>>> got;
        CoopRelay relay{[&](int c, const std::vector<uint8_t>& m) { got[c].push_back(m); }, [](int) {}};
        auto send = [&](int conn, const std::vector<uint8_t>& m) { relay.received(conn, m.data(), m.size(), 0); };
        relay.setRaid(true);
        relay.setLevel(b->levelId(), b->levelHash(), "L'Horloger", "raid");
        for (int c = 1; c <= players; ++c) {
            relay.connected(c, 0);
            send(c, hello(255, "Joueur " + std::to_string(c)));
        }
        send(players, start(1));
        CHECK(relay.started());
        const uint32_t delay = relay.nextTick();
        Edges edges(players);
        std::vector<InputFrame> one(1);
        for (uint32_t t = delay; t < 1200; ++t)
            for (int c = 1; c <= players; ++c) {
                one[0] = edges(c - 1, scripted(c - 1, t));
                send(c, input(t, one.data(), 1));
            }
        auto play = [&](int conn) {
            std::vector<std::vector<InputFrame>> out;
            for (const auto& m : got[conn]) {
                if (m.empty() || m[0] != static_cast<uint8_t>(Msg::Frames)) continue;
                Reader r{m.data() + 1, m.data() + m.size()};
                const uint32_t first = r.u32();
                const uint16_t n = r.u16();
                std::vector<std::vector<InputFrame>> seats(raid::kMaxInstancePlayers, std::vector<InputFrame>(n));
                for (int k = 0; k < raid::kMaxInstancePlayers; ++k) CHECK(readFrames(r.p, r.end, seats[static_cast<size_t>(k)].data(), n));
                if (out.size() < first + n) out.resize(first + n);
                for (uint16_t i = 0; i < n; ++i)
                    for (int k = 0; k < raid::kMaxInstancePlayers; ++k) out[first + i].push_back(seats[static_cast<size_t>(k)][i]);
            }
            raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
            CHECK(run.begin(0, kLair));
            std::vector<uint64_t> digests;
            for (uint32_t t = 0; t < out.size(); ++t) {
                if (t == 30) intoArena(run, players);
                run.step(out[t].data(), static_cast<int>(out[t].size()), 0);
                if (t % 60 == 59) digests.push_back(run.hash());
            }
            return digests;
        };
        const auto d1 = play(1), d2 = play(players);
        CHECK(!d1.empty());
        CHECK(d1 == d2);
    }
}

TEST_CASE("raid Jardinier: its shears cut whoever is in their wedge when they snap — not above it, not behind a vine") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(3, 1));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 3));
    const auto f = still(3);
    const raid::JardinierRoutine* rt = routineOf(run);
    CHECK(rt != nullptr);
    if (!rt) return;
    // Wait for its shears to open.
    for (int k = 0; k < 2400 && rt->cuts().empty(); ++k) run.step(f.data(), static_cast<int>(f.size()), 0);
    CHECK(!rt->cuts().empty());
    if (rt->cuts().empty()) return;
    const raid::JardinierRoutine::Cut cut = rt->cuts().front();
    CHECK(rt->opening(cut));
    CHECK(cut.half > 0.2f);
    // Player 0 on its middle line, 300 px from its hinge; player 1 far out of its wedge (beside it, its angle away). Its
    // hinge follows it while its blades open: the places are taken from where the hinge is now.
    const Vec2 dir{std::cos(cut.aim), std::sin(cut.aim)};
    const float away = cut.aim + cut.half + 0.9f;
    Vec2 hinge = cut.pivot;
    uint8_t hit = 0;
    bool snapped = false;
    for (int k = 0; k < 600; ++k) {
        for (const auto& c : rt->cuts())
            if (c.seat == cut.seat && std::abs(c.aim - cut.aim) < 1e-4f) hinge = c.pivot;
        const Vec2 inWedge = hinge + dir * 300.0f;
        const Vec2 outWedge = hinge + Vec2{std::cos(away), std::sin(away)} * 300.0f;
        run.world().playerAt(0).teleportTo({inWedge.x, inWedge.y + 11.0f});
        run.world().playerAt(1).teleportTo({outWedge.x, outWedge.y + 11.0f});
        run.step(f.data(), static_cast<int>(f.size()), 0);
        bool found = false;
        for (const auto& c : rt->cuts())
            if (c.seat == cut.seat && std::abs(c.aim - cut.aim) < 1e-4f) {
                found = true;
                hit |= c.hit;
                snapped = snapped || rt->snapping(c);
            }
        if (!found && snapped) break;
    }
    CHECK(snapped);
    CHECK((hit & 1u) != 0);  // in its wedge: cut
    CHECK((hit & 2u) == 0);  // out of it: spared
}

TEST_CASE("raid Jardinier: a seed under every player bursts into a vine (a platform); whoever stays is seized, freed when its knot breaks") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    for (int players : {2, 8}) {
        raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
        run.setTest(adminTest(players, 1));
        CHECK(run.begin(0, kLair));
        CHECK(engage(run, players));
        const auto f = still(players);
        const raid::JardinierRoutine* rt = routineOf(run);
        CHECK(rt != nullptr);
        if (!rt) return;
        size_t sown = 0;
        for (int k = 0; k < 3000 && sown == 0; ++k) {
            run.step(f.data(), static_cast<int>(f.size()), 0);
            size_t n = 0;
            for (const auto& v : rt->vines()) n += !v.grown ? 1 : 0;
            sown = n;
        }
        CHECK(sown == static_cast<size_t>(players));  // one seed under each player in play, the same step
        // Everybody stays: the vines burst, each seizes its player at its foot, its top a platform of the world.
        int seized = -1;
        uint32_t knot = 0, collider = 0;
        Vec2 foot;
        for (int k = 0; k < 600 && seized < 0; ++k) {
            run.step(f.data(), static_cast<int>(f.size()), 0);
            for (const auto& v : rt->vines())
                if (v.grown && v.held >= 0 && v.knot) {
                    seized = v.held;
                    knot = v.knot;
                    collider = v.collider;
                    foot = v.at;
                }
        }
        CHECK(seized >= 0);
        if (seized < 0) return;
        CHECK(rt->seized(seized));
        CHECK(rt->spared(seized));  // no other mark on a player held
        const Collider* top = run.world().physics().get(collider);
        CHECK(top != nullptr);
        if (top) {
            CHECK(top->enabled);
            CHECK(top->kind == ColliderKind::OneWay);
        }
        // Held at its vine's foot: running does not move it.
        const Vec2 at = foot;
        auto frames = f;
        frames[static_cast<size_t>(seized)].held |= 1u << R;
        frames[static_cast<size_t>(seized)].moveX = 127;
        for (int k = 0; k < 30; ++k) run.step(frames.data(), static_cast<int>(frames.size()), 0);
        CHECK(std::abs(run.world().playerAt(seized).feet().x - at.x) < 2.0f);
        // Its knot broken: freed.
        if (Enemy* e = run.world().findEnemy(knot)) e->kill(run.world());
        run.step(f.data(), static_cast<int>(f.size()), 0);
        bool still = false;
        for (const auto& v : rt->vines()) still = still || (v.knot == knot && v.held == seized);
        CHECK(!still);
        // The vines wither at the end of their time: their platforms go with them.
        for (int k = 0; k < 2400; ++k) run.step(f.data(), static_cast<int>(f.size()), 0);
        const Collider* gone = run.world().physics().get(collider);
        CHECK(gone == nullptr || !gone->enabled);
    }
}

TEST_CASE("raid Jardinier: its brambles spread from the walls; its four winding keys held together jam its spring, the brambles wither back") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(4, 2));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 4));
    const auto f = still(4);
    const raid::JardinierRoutine* rt = routineOf(run);
    Enemy* boss = bossOf(run);
    CHECK(rt != nullptr && boss != nullptr);
    if (!rt || !boss) return;
    for (int k = 0; k < 20; ++k) run.step(f.data(), static_cast<int>(f.size()), 0);
    CHECK(run.gigaboss().phase() == 2);
    CHECK(run.gigaboss().stage() == raid::Gigaboss::Stage::Carapace);  // its bark
    CHECK(boss->raidGuarded());
    // Its brambles grow from both walls.
    for (int k = 0; k < 600; ++k) run.step(f.data(), static_cast<int>(f.size()), 0);
    const float grown = rt->bramble(0);
    CHECK(grown > 40.0f);
    CHECK(std::abs(rt->bramble(1) - grown) < 1.0f);
    CHECK(rt->brambleRect(0).x <= run.rules().arena.rect.x + 1.0f);
    // One key alone: jammed for a while, its bark holds.
    const auto& keys = run.gigaboss().vents();
    CHECK(keys.size() == 4);
    for (int k = 0; k < 400; ++k) {
        stand(run, 0, {keys[0].area.center().x, keys[0].area.bottom()});
        run.step(f.data(), static_cast<int>(f.size()), 0);
    }
    CHECK(keys[0].closed);
    CHECK(run.gigaboss().stage() == raid::Gigaboss::Stage::Carapace);
    // The four together: its spring jams, it slumps, its balance wheel and its springs bare.
    for (int k = 0; k < 600 && run.gigaboss().stage() != raid::Gigaboss::Stage::Exposed; ++k) {
        for (int p = 0; p < 4; ++p) stand(run, p, {keys[static_cast<size_t>(p)].area.center().x, keys[static_cast<size_t>(p)].area.bottom()});
        run.step(f.data(), static_cast<int>(f.size()), 0);
    }
    CHECK(run.gigaboss().stage() == raid::Gigaboss::Stage::Exposed);
    CHECK(rt->slumped());
    run.step(f.data(), static_cast<int>(f.size()), 0);
    CHECK(!boss->raidGuarded());
    CHECK(boss->raidMultiplier() == run.rules().gigaboss.exposedMult);
    CHECK(run.gigaboss().weakTotal() == 3);
    CHECK(std::abs(boss->box.bottom() - run.rules().arena.floor) < 1.0f);  // on the floor
    int mechanisms = 0;
    for (const raid::Contribution& c : run.contributions().records()) mechanisms += c.vents;
    CHECK(mechanisms >= 4);
    const float before = rt->bramble(0);
    for (int k = 0; k < 240; ++k) run.step(f.data(), static_cast<int>(f.size()), 0);
    CHECK(rt->bramble(0) < before - 100.0f);  // withering back to the walls
    // A weak point broken: its share of its health.
    Enemy* wheel = nullptr;
    for (auto& e : run.world().enemies())
        if (e->alive() && e->def().id == "jardinier_balancier") wheel = e.get();
    CHECK(wheel != nullptr);
    if (wheel) {
        const float hp = boss->hp();
        wheel->kill(run.world());
        run.step(f.data(), static_cast<int>(f.size()), 0);
        CHECK(boss->hp() < hp - 0.045f * boss->maxHp());
    }
}

TEST_CASE("raid Jardinier: its mad hour speeds the arena's time up (in surges, announced), never the players'; normal again while it is jammed") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(4, 3));
    CHECK(run.begin(0, kLair));
    run.setInvincibleSeats(0x0Fu);  // the four of them stand still 40 s in its mad hour, then hold its keys
    CHECK(engage(run, 4));
    const auto f = still(4);
    const raid::JardinierRoutine* rt = routineOf(run);
    CHECK(rt != nullptr);
    if (!rt) return;
    bool warned = false, surged = false;
    float most = 1.0f;
    for (int k = 0; k < 120 * 40; ++k) {
        run.step(f.data(), static_cast<int>(f.size()), 0);
        warned = warned || rt->tempoWarning();
        surged = surged || (rt->surging() && warned);
        most = std::max(most, run.world().arenaTempo());
        CHECK(std::abs(run.world().arenaTempo() - rt->tempo()) < 1e-6f);
    }
    CHECK(run.gigaboss().phase() == 3);
    CHECK(warned);  // its ticking runs wild before a surge
    CHECK(surged);
    CHECK(most >= rt->surgeTempo() - 1e-4f);
    CHECK(rt->tempo() >= 1.2f);
    // The players keep their own time: a player runs as far in a second as in a normal arena.
    const Vec2 a = run.world().playerAt(0).feet();
    auto frames = f;
    frames[0].held |= 1u << R;
    frames[0].moveX = 127;
    stand(run, 0, {run.rules().arena.rect.center().x - 600.0f, run.rules().arena.floor});
    for (int k = 0; k < 60; ++k) run.step(frames.data(), static_cast<int>(frames.size()), 0);
    const float x0 = run.world().playerAt(0).feet().x;
    for (int k = 0; k < 120; ++k) run.step(frames.data(), static_cast<int>(frames.size()), 0);
    const float ran = run.world().playerAt(0).feet().x - x0;
    CHECK(ran <= run.world().playerAt(0).config().maxRunSpeed * 1.05f);
    (void)a;
    // Its keys held together: jammed, the arena's time normal again.
    const auto& keys = run.gigaboss().vents();
    for (int k = 0; k < 900 && run.gigaboss().stage() != raid::Gigaboss::Stage::Exposed; ++k) {
        for (int p = 0; p < 4; ++p) stand(run, p, {keys[static_cast<size_t>(p)].area.center().x, keys[static_cast<size_t>(p)].area.bottom()});
        run.step(f.data(), static_cast<int>(f.size()), 0);
    }
    CHECK(run.gigaboss().stage() == raid::Gigaboss::Stage::Exposed);
    run.step(f.data(), static_cast<int>(f.size()), 0);
    CHECK(run.world().arenaTempo() == 1.0f);
}

TEST_CASE("raid Jardinier: in the Serre d'Avant, its health shared by every instance — the others' part taken, its own reported (« world_boss »), never its objective") {
    Services s;
    const raid::Branch* b = raid::Branch::builtin("horloger_serre");
    CHECK(b != nullptr);
    if (!b) return;
    // The world repaired (every mission and ambush): its guardian awake in its arena (zone 2), no sealed door.
    uint32_t repaired = 0;
    int boss = -1;
    for (const raid::ObjectiveInfo& o : b->objectives) {
        if (o.role == "gigaboss") boss = o.index;
        else repaired |= 1u << o.index;
    }
    CHECK(boss >= 0);
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    CHECK(run.begin(repaired, 2));
    CHECK(run.rules().sealedLabel.empty());
    CHECK(run.rules().gigaboss.routine == "jardinier");
    const auto f = still(4);
    bool engaged = false;
    for (int t = 0; t < 900 && !engaged; ++t) {
        if (t % 30 == 0) intoArena(run, 4);
        run.step(f.data(), static_cast<int>(f.size()), repaired);
        engaged = run.gigaboss().engaged();
    }
    CHECK(engaged);
    const raid::JardinierRoutine* rt = routineOf(run);
    Enemy* gardener = bossOf(run);
    CHECK(rt != nullptr && gardener != nullptr);
    if (!rt || !gardener) return;
    // The other instances took 20 %: taken here at that step, never counted as this group's.
    raid::HeartShared h;
    h.others = 2000;
    run.step(f.data(), static_cast<int>(f.size()), repaired, h);
    CHECK(rt->sharedOthers() == 2000);
    CHECK(gardener->hpRatio() <= 0.8001f);
    CHECK(rt->sharedOwn() < 50);
    // This group strikes it: its own part, reported at once (then every 10 s while it changes).
    gardener->wound(run.world(), gardener->maxHp() * 0.1f);
    std::vector<raid::Report> reports;
    for (int t = 0; t < 30; ++t) {
        run.step(f.data(), static_cast<int>(f.size()), repaired, h);
        for (auto& r : run.takeReports()) reports.push_back(r);
    }
    int parts = 0, last = 0;
    for (const raid::Report& r : reports)
        if (r.kind == raid::Report::Kind::WorldBoss) {
            ++parts;
            last = r.damage;
            CHECK(r.zone == 2);
        }
    CHECK(parts >= 1);
    CHECK(last >= 900 && last <= 1100);  // about the 10 % it took, never the others' 20 %
    // Its whole health gone for the world: it falls here too, the rest its last part; its objective never reported (the
    // server writes it when the parts reach its health), the Dôme says « tombé » once the state has it.
    h.others = static_cast<uint16_t>(10000 - last);
    bool fell = false;
    for (int t = 0; t < 1800 && !fell; ++t) {
        run.step(f.data(), static_cast<int>(f.size()), repaired, h);
        for (auto& r : run.takeReports()) reports.push_back(r);
        fell = run.gigaboss().stage() == raid::Gigaboss::Stage::Fallen;
    }
    CHECK(fell);
    for (const raid::Report& r : reports) CHECK(!(r.kind == raid::Report::Kind::Objective && r.objective == "serre_jardinier"));
    CHECK(raid::bossStateOf(*b, repaired) == raid::BossState::Awake);
    CHECK(raid::bossStateOf(*b, repaired | (1u << boss)) == raid::BossState::Fallen);
}

TEST_CASE("raid Jardinier: what the combat screen draws over its arena (wedges, seeds, vines, brambles, its dial)") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(4, 3));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 4));
    const auto f = still(4);
    std::map<int, int> kinds;
    std::vector<raid::BossLine> lines;
    for (int k = 0; k < 120 * 30; ++k) {
        run.step(f.data(), static_cast<int>(f.size()), 0);
        std::vector<raid::BossMark> marks;
        run.gigaboss().routine()->marks(run.world(), run.gigaboss(), marks);
        for (const raid::BossMark& m : marks) ++kinds[static_cast<int>(m.kind)];
        lines.clear();
        run.gigaboss().routine()->lines(run.world(), run.gigaboss(), lines);
        CHECK(!lines.empty());
    }
    CHECK(kinds[static_cast<int>(raid::BossMark::Kind::Wedge)] > 0);   // its shears
    CHECK(kinds[static_cast<int>(raid::BossMark::Kind::Target)] > 0);  // its seeds
    CHECK(kinds[static_cast<int>(raid::BossMark::Kind::Clip)] > 0);    // its vines, its brambles
    CHECK(kinds[static_cast<int>(raid::BossMark::Kind::Dial)] > 0);    // its mad hour
}

TEST_CASE("raid Jardinier: the simulated players have its tactic — its wedges, its seeds, its brambles read; its keys to hold together") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    auto tactic = raid::bots::BossTactic::make("jardinier");
    CHECK(std::string(tactic->name()) == "Le Jardinier");
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(8, 2));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 8));
    const auto f = still(8);
    bool line = false, seed = false, bramble = false, keys = false;
    for (int k = 0; k < 120 * 25; ++k) {
        run.step(f.data(), static_cast<int>(f.size()), 0);
        raid::bots::BossView v;
        tactic->read(run, v);
        for (const auto& d : v.dangers) {
            line = line || (d.kind == raid::bots::Danger::Kind::Line && d.gapHalf > 0.2f);
            seed = seed || (d.kind == raid::bots::Danger::Kind::Area && d.area.h <= 60.0f && d.in > 0);
            bramble = bramble || (d.kind == raid::bots::Danger::Kind::Area && d.last == (1 << 20));
        }
        keys = keys || v.stations.size() == 4;
    }
    CHECK(line);
    CHECK(seed);
    CHECK(bramble);
    CHECK(keys);
}

TEST_CASE("raid Jardinier: 8 simulated players (Expert, invincible) jam its spring from its phase 2 and wound it") {
    // Its mechanism alone (the tactic holds its four keys together, then strikes its weak points), invincible: the measure
    // without invincibility is the bench (COSMIC_GOAT_BENCH=1 COSMIC_GOAT_PARTS=jardinier cosmic_tests "raid GOAT bench").
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun::Test t;
    t.on = true;
    t.invincible = false;
    t.players = 8;
    t.startPhase = 2;
    raid::TestSession session(s.ws(), *b, t);
    session.setAdminSeated(true);
    session.setAdminBot(true);
    session.setRescues(false);
    session.setBotsInvincible(true);
    session.setSkill(raid::BotSkill::Expert);
    CHECK(session.begin(kLair));
    const raid::Gigaboss& gb = session.run().gigaboss();
    bool exposed = false;
    for (int k = 0; k < 120 * 240 && !exposed; ++k) {
        session.step(InputFrame{});
        exposed = gb.stage() == raid::Gigaboss::Stage::Exposed;
    }
    std::printf("  le Jardinier depuis sa phase 2 (joueurs simulés invincibles) : ressort bloqué %s\n", exposed ? "oui" : "non");
    CHECK(exposed);
    CHECK(session.run().takeReports().empty());  // a test: never reported
}

TEST_CASE("raid Jardinier: its sheet — from real data, with phases, attacks, mechanisms and statistics; its panels hold their texts") {
    ContentDatabase content;
    AchievementCatalog achievements;
    CosmeticCatalog cosmetics;
    content.reload();
    achievements.loadDefault();
    cosmetics.loadDefault();
    const raid::RaidSheets sheets = raid::loadRaidSheets(content, achievements, cosmetics);
    for (const std::string& p : sheets.problems) std::printf("  problème : %s\n", p.c_str());
    CHECK(sheets.problems.empty());
    const raid::GigabossSheet* g = sheets.find("jardinier");
    CHECK(g != nullptr);
    if (!g) return;
    CHECK(sheets.ofEnemy("jardinier") == g);
    CHECK(g->raid == "horloger");
    CHECK(g->def != nullptr);
    CHECK(g->phases.size() == 3);
    CHECK(g->stars > 0);
    CHECK(g->mechanics.size() >= 6);
    CHECK(g->weak.size() == 2);  // its balance wheel, its springs (two)
    CHECK(!g->hitboxes.views.empty());
    CHECK(g->stats.health.size() == 7);  // 2 to 8 players
    for (const raid::SheetMechanic& m : g->mechanics) {
        CHECK(!m.phases.empty());
        CHECK(m.text.find('{') == std::string::npos);
        CHECK(m.text.find('?') == std::string::npos);
    }
    // Its phases: the shears and the seeds always; the brambles and the keys from its phase 2; the mad hour in its phase 3.
    auto in = [&](int phase, const char* name) {
        const auto& ms = g->phases[static_cast<size_t>(phase - 1)].mechanics;
        return std::find(ms.begin(), ms.end(), std::string(name)) != ms.end();
    };
    CHECK(in(1, "Coup de cisailles") && in(1, "Semis") && !in(1, "Les ronces") && !in(1, "L'heure folle"));
    CHECK(in(2, "Les ronces") && in(2, "Les remontoirs") && !in(2, "L'heure folle"));
    CHECK(in(3, "L'heure folle") && in(3, "Les remontoirs"));
    for (const raid::SheetPhase& p : g->phases) CHECK(!p.attacks.empty());
}

TEST_CASE("raid Jardinier: its sheet's fixed panels hold their texts at 1280 x 720 and 1920 x 1080, in French and in English") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 1280;
    cfg.height = 720;
    cfg.vsync = false;
    app.init(cfg);
    app.headlessDt = 1.0f / 30.0f;
    auto g = std::make_unique<GameServices>(app);
    g->loadAll();
    app.onSceneRender = [&](bool covered) { g->ui.sceneInput = !covered; };
    g->progression.tutorial = "finished";
    g->settings.gameplay.attractTrailer = false;
    g->progression.asterionFilmSeen = true;
    app.pushScene(makeMainMenu(*g));
    app.runFrames(3);
    const raid::RaidSheets s = raid::loadRaidSheets(g->content, g->achievementCatalog, g->cosmetics);
    for (Vec2 size : {Vec2{1280, 720}, Vec2{1920, 1080}})
        for (Language lang : {Language::French, Language::English}) {
            app.setWindowSize(static_cast<int>(size.x), static_cast<int>(size.y));
            app.renderer().refreshOutputSize();
            i18n::setLanguage(lang);
            app.runFrames(1);
            g->ui.begin(app, 1.0f / 60.0f);
            const RaidSheetsLayout L = layoutRaidSheets(g->ui, s, "jardinier");
            auto fits = [&](const RaidSheetText& t) {
                const float w = g->ui.text().measure(t.text, t.face, t.px).x;
                if (w > t.r.w + 0.5f) std::printf("  « %s » : %.1f > %.1f\n", t.text.c_str(), w, t.r.w);
                CHECK(w <= t.r.w + 0.5f);
            };
            fits(L.title);
            fits(L.name);
            fits(L.subtitle);
            for (const auto& row : L.rows) {
                fits(row.name);
                fits(row.sub);
                CHECK(!overlaps(row.name.r, row.sub.r));
            }
            std::vector<Rect> parts = {L.box, L.name.r, L.subtitle.r, L.tabs, L.content, L.difficulty};
            for (const RaidSheetText& c : L.chips) {
                parts.push_back(c.r);
                CHECK(g->ui.text().measure(c.text, c.face, c.px).x + g->ui.s(24) <= c.r.w + 0.5f);
            }
            for (size_t i = 0; i < parts.size(); ++i) {
                CHECK(inside(parts[i], L.panel));
                for (size_t j = i + 1; j < parts.size(); ++j) CHECK(!overlaps(parts[i], parts[j]));
            }
            // Its three tabs drawn.
            for (int tab = 0; tab < 3; ++tab) {
                app.pushScene(makeRaidSheets(*g, "jardinier", tab, true));  // the preview: no world event in a test
                app.runFrames(2);
                CHECK(raidSheetsView(app.topScene()).blocks > 0);
                app.popScene();
                app.runFrames(1);
            }
        }
    i18n::setLanguage(Language::French);
    app.shutdown();
    app.onSceneRender = nullptr;
}
