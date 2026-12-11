// Raid « L'Horloger » (docs/HORLOGER.md « Le Colosse de givre »): LE COLOSSE DE GIVRE, gigaboss of the Glacier de Demain, in
// its trial arena (data/raids/essais/colosse, tools/levelgen/raid_colosse.py) and in its world, its routine
// (game/raid/ColosseRoutine): enormous, its health for 2 to 8 seats, the same digest on two computers and through the relay,
// its hanging shards (they fly all at once: the player on their line is struck, the one who left it is not), its breath that
// freezes a player (held in a block of ice, freed when the allies break it), its giant snowflakes (they crush their mark, not
// beside it), its hourglass turned over (those inside its ring slowed, not those outside), its four frozen pendulums started
// together (its armour bursts, it kneels, its hourglass bare), its health shared in the Glacier (« world_boss »), what the
// screen draws, the simulated players' tactic, its sheet (sound data, its fixed panels hold their texts).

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
#include "engine/core/Paths.h"
#include "game/content/BossStories.h"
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
#include "game/raid/ColosseRoutine.h"
#include "game/raid/Horloger.h"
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
#define COSMIC_CO_NULL "NUL"
#else
#define COSMIC_CO_NULL "/dev/null"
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
    const raid::Branch* b = raid::Branch::builtin("colosse");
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

const raid::ColosseRoutine* routineOf(const raid::RaidRun& run) { return dynamic_cast<const raid::ColosseRoutine*>(run.gigaboss().routine()); }

void stand(raid::RaidRun& run, int player, Vec2 feet) { run.world().playerAt(player).teleportTo(feet); }

bool overlaps(const Rect& a, const Rect& b) {
    return a.x < b.right() - 0.5f && b.x < a.right() - 0.5f && a.y < b.bottom() - 0.5f && b.y < a.bottom() - 0.5f;
}
bool inside(const Rect& in, const Rect& out) {
    return in.x >= out.x - 0.5f && in.y >= out.y - 0.5f && in.right() <= out.right() + 0.5f && in.bottom() <= out.bottom() + 0.5f;
}

/// Its arena's floor at x (the players stand there).
Vec2 floorAt(const raid::RaidRun& run, float x) { return {x, run.rules().arena.floor}; }

}  // namespace

TEST_CASE("raid Colosse: its trial arena and the Glacier's map are their generators' output") {
    if (std::system("python3 -c \"import json\" > " COSMIC_CO_NULL " 2>&1") != 0) {
        std::printf("  (python3 absent : vérification des générateurs du Colosse sautée)\n");
        return;
    }
    CHECK(std::system("python3 tools/levelgen/raid_colosse.py --check > " COSMIC_CO_NULL " 2>&1") == 0);
}

TEST_CASE("raid Colosse: the film of the Glacier repaired reads (its three shots, its title)") {
    std::string err;
    const auto film = story::loadFilm(Paths::dataDir() / "raids" / "horloger_glacier_reparee.json", &err);
    if (!film) std::printf("  film du Glacier : %s\n", err.c_str());
    CHECK(film.has_value());
    if (film) CHECK(film->shots.size() == 3);
}


TEST_CASE("raid Colosse: an enormous gigaboss for 8 in its arena, three phases, its own rules, its health for 2 to 8 seats") {
    Services s;
    const raid::Branch* b = lairBranch();
    const EnemyDefinition* def = s.content.enemy("colosse_givre");
    CHECK(b != nullptr && def != nullptr);
    if (!b || !def) return;
    CHECK(def->isBoss);
    CHECK(def->phases.size() == 3);
    CHECK(def->raid == "horloger");
    CHECK(def->scale >= 2.5f);
    CHECK(def->size.x >= 200.0f && def->size.y >= 400.0f);
    for (const char* id : {"colosse_givre_sablier", "colosse_givre_glace"}) CHECK(s.content.enemy(id) != nullptr);
    for (const raid::Branch* x : raid::Branch::all()) CHECK(x != b);
    CHECK(raid::Branch::testableById("essai_colosse") == b);
    const raid::ZoneRules* z = b->zoneRules(kLair);
    CHECK(z != nullptr);
    if (!z) return;
    CHECK(z->gigaboss.present);
    CHECK(z->gigaboss.routine == "colosse");
    CHECK(z->gigaboss.vents.size() == 4);  // its frozen pendulums
    CHECK(z->gigaboss.weakSpots.size() == 1);  // its hourglass
    CHECK(z->arena.present);
    CHECK(z->arena.rect.w >= 3000.0f);
    for (int players : {2, 5, 8}) {
        raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
        CHECK(run.begin(0, kLair));
        CHECK(routineOf(run) != nullptr);
        CHECK(engage(run, players));
        const Enemy* boss = bossOf(run);
        CHECK(boss != nullptr);
        if (!boss) continue;
        const float want = def->hp * raid::Gigaboss::healthFactor(run.rules().gigaboss, players);
        CHECK(std::abs(boss->maxHp() - want) < 0.5f);
    }
}

TEST_CASE("raid Colosse: 2 and 8 players, its fight gives the same digest on two computers and through the relay") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    for (int players : {2, 8}) {
        for (int phase : {1, 3}) {  // its third phase: its hourglass turned over (the players slowed) in the digest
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
                if (t % 30 == 29 && x.hash() != y.hash()) same = false;
            }
            CHECK(same);
            CHECK(x.gigaboss().engaged());
            CHECK(x.contributions().canonical() == y.contributions().canonical());
        }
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

TEST_CASE("raid Colosse: its shards hang, then fly all at once — the player left on their line is struck, the one who stepped out is not") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(2, 1));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 2));
    const auto f = still(2);
    const raid::ColosseRoutine* rt = routineOf(run);
    CHECK(rt != nullptr);
    if (!rt) return;
    // Both on the floor, apart, far from it (its own blows aside).
    const float x0 = run.rules().arena.rect.x + 700.0f;
    for (int k = 0; k < 2400 && rt->shards().empty(); ++k) {
        stand(run, 0, floorAt(run, x0));
        stand(run, 1, floorAt(run, x0 + 900.0f));
        run.step(f.data(), static_cast<int>(f.size()), 0);
    }
    CHECK(!rt->shards().empty());
    if (rt->shards().empty()) return;
    CHECK(!rt->shardsFlying());
    CHECK(rt->shardsIn() > 0);
    // Player 0 stays where they stood; player 1 steps 400 px aside while they hang.
    bool flew = false;
    for (int k = 0; k < 900 && !(flew && rt->shards().empty()); ++k) {
        stand(run, 0, floorAt(run, x0));
        stand(run, 1, floorAt(run, x0 + 1300.0f));
        run.step(f.data(), static_cast<int>(f.size()), 0);
        flew = flew || rt->shardsFlying();
    }
    CHECK(flew);
    CHECK((rt->shardHits() & 1u) != 0);  // on its line: struck
    CHECK((rt->shardHits() & 2u) == 0);  // out of it: spared
}

TEST_CASE("raid Colosse: its breath freezes the player at its end in a block of ice, held there; the allies break it and free them") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(3, 1));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 3));
    const auto f = still(3);
    const raid::ColosseRoutine* rt = routineOf(run);
    CHECK(rt != nullptr);
    if (!rt) return;
    for (int k = 0; k < 120 * 40 && rt->frozen().empty(); ++k) run.step(f.data(), static_cast<int>(f.size()), 0);
    CHECK(!rt->frozen().empty());
    if (rt->frozen().empty()) return;
    const raid::ColosseRoutine::Frozen fz = rt->frozen().front();
    CHECK(rt->frozenSeat(fz.seat));
    CHECK(rt->spared(fz.seat));
    CHECK(fz.ice != 0);
    // Held where it froze.
    for (int k = 0; k < 60; ++k) run.step(f.data(), static_cast<int>(f.size()), 0);
    const Vec2 feet = run.world().playerAt(fz.seat).feet();
    CHECK(std::abs(feet.x - fz.at.x) < 2.0f);
    // Running does not move it out of the ice.
    auto frames = f;
    frames[static_cast<size_t>(fz.seat)].held |= 1u << R;
    frames[static_cast<size_t>(fz.seat)].moveX = 127;
    for (int k = 0; k < 30; ++k) run.step(frames.data(), static_cast<int>(frames.size()), 0);
    CHECK(std::abs(run.world().playerAt(fz.seat).feet().x - fz.at.x) < 2.0f);
    // Its allies break its ice: free.
    Enemy* ice = run.world().findEnemy(fz.ice);
    CHECK(ice != nullptr);
    if (!ice) return;
    CHECK(ice->def().id == "colosse_givre_glace");
    ice->kill(run.world());
    for (int k = 0; k < 4; ++k) run.step(f.data(), static_cast<int>(f.size()), 0);
    CHECK(!rt->frozenSeat(fz.seat));
}


TEST_CASE("raid Colosse: from its phase 2, a giant snowflake over each player crushes its mark when it lands — not beside it") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(2, 2));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 2));
    const auto f = still(2);
    const raid::ColosseRoutine* rt = routineOf(run);
    CHECK(rt != nullptr);
    if (!rt) return;
    const float x0 = run.rules().arena.rect.x + 600.0f;
    for (int k = 0; k < 120 * 30 && rt->flakes().empty(); ++k) {
        stand(run, 0, floorAt(run, x0));
        stand(run, 1, floorAt(run, x0 + 1000.0f));
        run.step(f.data(), static_cast<int>(f.size()), 0);
    }
    CHECK(rt->flakes().size() == 2);
    if (rt->flakes().empty()) return;
    CHECK(rt->flakeIn(rt->flakes().front()) > 0);
    CHECK(rt->flakeHeight(rt->flakes().front()) > 100.0f);  // it falls slowly from high
    // Player 0 stays on its mark; player 1 leaves it.
    for (int k = 0; k < 120 * 5 && !rt->flakes().empty(); ++k) {
        stand(run, 0, floorAt(run, x0));
        stand(run, 1, floorAt(run, x0 + 1300.0f));
        run.step(f.data(), static_cast<int>(f.size()), 0);
    }
    CHECK((rt->flakeHits() & 1u) != 0);
    CHECK((rt->flakeHits() & 2u) == 0);
}

TEST_CASE("raid Colosse: in its phase 3 it turns its hourglass over — those inside its ring are slowed, not those outside") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(2, 3));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 2));
    const auto f = still(2);
    const raid::ColosseRoutine* rt = routineOf(run);
    const Enemy* boss = bossOf(run);
    CHECK(rt != nullptr && boss != nullptr);
    if (!rt || !boss) return;
    for (int k = 0; k < 120 * 40 && rt->hourglassIn() < 0; ++k) run.step(f.data(), static_cast<int>(f.size()), 0);
    CHECK(rt->hourglassIn() > 0);
    CHECK(rt->ringRadius() > 300.0f);
    bool turned = false;
    for (int k = 0; k < 120 * 5 && !turned; ++k) {
        // Player 0 by it (inside), player 1 far out of the ring.
        const Vec2 c = rt->ringAt();
        const float side = c.x > run.rules().arena.rect.center().x ? -1.0f : 1.0f;
        stand(run, 0, floorAt(run, c.x + side * 120.0f));
        stand(run, 1, floorAt(run, c.x + side * (rt->ringRadius() + 400.0f)));
        run.step(f.data(), static_cast<int>(f.size()), 0);
        turned = rt->hourglassIn() < 0;
    }
    CHECK(turned);
    CHECK(run.world().playerAt(0).slowed());
    CHECK(!run.world().playerAt(1).slowed());
    CHECK(rt->slowLeft(0) > 0);
    CHECK(rt->slowLeft(1) == 0);
}

TEST_CASE("raid Colosse: its frost armour from phase 2; its four pendulums started together — it kneels, its hourglass bare, broken for its share") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(4, 2));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 4));
    const auto f = still(4);
    const raid::ColosseRoutine* rt = routineOf(run);
    Enemy* boss = bossOf(run);
    CHECK(rt != nullptr && boss != nullptr);
    if (!rt || !boss) return;
    for (int k = 0; k < 20; ++k) run.step(f.data(), static_cast<int>(f.size()), 0);
    CHECK(run.gigaboss().phase() == 2);
    CHECK(run.gigaboss().stage() == raid::Gigaboss::Stage::Carapace);
    CHECK(boss->raidGuarded());
    const auto& keys = run.gigaboss().vents();
    CHECK(keys.size() == 4);
    for (int k = 0; k < 400; ++k) {
        stand(run, 0, {keys[0].area.center().x, keys[0].area.bottom()});
        run.step(f.data(), static_cast<int>(f.size()), 0);
    }
    CHECK(keys[0].closed);
    CHECK(run.gigaboss().stage() == raid::Gigaboss::Stage::Carapace);  // one alone: its armour holds
    for (int k = 0; k < 600 && run.gigaboss().stage() != raid::Gigaboss::Stage::Exposed; ++k) {
        for (int p = 0; p < 4; ++p) stand(run, p, {keys[static_cast<size_t>(p)].area.center().x, keys[static_cast<size_t>(p)].area.bottom()});
        run.step(f.data(), static_cast<int>(f.size()), 0);
    }
    CHECK(run.gigaboss().stage() == raid::Gigaboss::Stage::Exposed);
    CHECK(rt->kneeling());
    run.step(f.data(), static_cast<int>(f.size()), 0);
    CHECK(!boss->raidGuarded());
    CHECK(boss->raidMultiplier() == run.rules().gigaboss.exposedMult);
    CHECK(run.gigaboss().weakTotal() == 1);
    CHECK(std::abs(boss->box.bottom() - run.rules().arena.floor) < 1.0f);
    int mechanisms = 0;
    for (const raid::Contribution& c : run.contributions().records()) mechanisms += c.vents;
    CHECK(mechanisms >= 4);
    Enemy* glass = nullptr;
    for (auto& e : run.world().enemies())
        if (e->alive() && e->def().id == "colosse_givre_sablier") glass = e.get();
    CHECK(glass != nullptr);
    if (glass) {
        const float hp = boss->hp();
        glass->kill(run.world());
        run.step(f.data(), static_cast<int>(f.size()), 0);
        CHECK(boss->hp() < hp - 0.09f * boss->maxHp());
    }
}

TEST_CASE("raid Colosse: in the Glacier de Demain, its health shared by every instance — the others' part taken, its own reported (« world_boss »)") {
    Services s;
    const raid::Branch* b = raid::Branch::builtin("horloger_glacier");
    CHECK(b != nullptr);
    if (!b) return;
    uint32_t repaired = 0;
    int boss = -1;
    for (const raid::ObjectiveInfo& o : b->objectives) {
        if (o.role == "gigaboss") boss = o.index;
        else repaired |= 1u << o.index;
    }
    CHECK(boss >= 0);
    CHECK(b->objectiveIndex("glacier_colosse") == boss);
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    CHECK(run.begin(repaired, 2));
    CHECK(run.rules().sealedLabel.empty());
    CHECK(run.rules().gigaboss.routine == "colosse");
    const auto f = still(4);
    bool engaged = false;
    for (int t = 0; t < 900 && !engaged; ++t) {
        if (t % 30 == 0) intoArena(run, 4);
        run.step(f.data(), static_cast<int>(f.size()), repaired);
        engaged = run.gigaboss().engaged();
    }
    CHECK(engaged);
    const raid::ColosseRoutine* rt = routineOf(run);
    Enemy* colossus = bossOf(run);
    CHECK(rt != nullptr && colossus != nullptr);
    if (!rt || !colossus) return;
    raid::HeartShared h;
    h.others = 2000;
    run.step(f.data(), static_cast<int>(f.size()), repaired, h);
    CHECK(rt->sharedOthers() == 2000);
    CHECK(colossus->hpRatio() <= 0.8001f);
    CHECK(rt->sharedOwn() < 50);
    colossus->wound(run.world(), colossus->maxHp() * 0.1f);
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
    CHECK(last >= 900 && last <= 1100);
    h.others = static_cast<uint16_t>(10000 - last);
    bool fell = false;
    for (int t = 0; t < 1800 && !fell; ++t) {
        run.step(f.data(), static_cast<int>(f.size()), repaired, h);
        for (auto& r : run.takeReports()) reports.push_back(r);
        fell = run.gigaboss().stage() == raid::Gigaboss::Stage::Fallen;
    }
    CHECK(fell);
    for (const raid::Report& r : reports) CHECK(!(r.kind == raid::Report::Kind::Objective && r.objective == "glacier_colosse"));
    CHECK(raid::bossStateOf(*b, repaired) == raid::BossState::Awake);
    CHECK(raid::bossStateOf(*b, repaired | (1u << boss)) == raid::BossState::Fallen);
}

TEST_CASE("raid Colosse: what the combat screen draws over its arena — textures only (shards and their lines, its breath, flakes, its ring, its pendulums)") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(4, 3));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 4));
    const auto f = still(4);
    std::map<int, int> kinds;
    std::map<std::string, int> clips;
    std::vector<raid::BossLine> lines;
    for (int k = 0; k < 120 * 45; ++k) {
        run.step(f.data(), static_cast<int>(f.size()), 0);
        std::vector<raid::BossMark> marks;
        run.gigaboss().routine()->marks(run.world(), run.gigaboss(), marks);
        for (const raid::BossMark& m : marks) {
            ++kinds[static_cast<int>(m.kind)];
            if (!m.clip.empty()) ++clips[m.clip];
        }
        lines.clear();
        run.gigaboss().routine()->lines(run.world(), run.gigaboss(), lines);
        CHECK(!lines.empty());
    }
    // The owner's rule: every effect a texture, never a raw shape (no zone, ring, beam nor dial of the screen).
    for (const auto& [kind, n] : kinds) CHECK(kind == static_cast<int>(raid::BossMark::Kind::Clip));
    CHECK(run.rules().gigaboss.extra.value("textured", false));  // no ring of the screen round its pendulums either
    for (const char* c : {"eclat", "flocon", "ralenti", "trace", "cible", "marque_sol", "balancier_gele"}) {
        if (clips[c] == 0) std::printf("  pas de « %s » dessiné\n", c);
        CHECK(clips[c] > 0);
    }
    // Every clip it names is in its sheet (its effects, or its marks of frost).
    Services s2;
    auto fx = s2.res.animation(run.rules().gigaboss.fx);
    auto own = s2.res.animation("animations/colosse_givre_marques.json");
    CHECK(fx != nullptr && own != nullptr);
    if (fx && own)
        for (const auto& [name, n] : clips) CHECK(fx->clip(name) != nullptr || own->clip(name) != nullptr);
}


TEST_CASE("raid Colosse: the simulated players have its tactic — its shards' lines, its breath, its flakes, its ring read; its pendulums to hold together") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    auto tactic = raid::bots::BossTactic::make("colosse");
    CHECK(std::string(tactic->name()) == "Le Colosse de givre");
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(8, 3));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 8));
    const auto f = still(8);
    bool line = false, area = false, ring = false, keys = false;
    for (int k = 0; k < 120 * 40; ++k) {
        run.step(f.data(), static_cast<int>(f.size()), 0);
        raid::bots::BossView v;
        tactic->read(run, v);
        for (const auto& d : v.dangers) {
            line = line || (d.kind == raid::bots::Danger::Kind::Line && d.in > 0);
            area = area || (d.kind == raid::bots::Danger::Kind::Area && d.in > 0 && d.area.w < 400.0f);
            ring = ring || (d.kind == raid::bots::Danger::Kind::Area && d.area.w >= 600.0f && d.unblockable);
        }
        keys = keys || v.stations.size() == 4;
    }
    CHECK(line);
    CHECK(area);
    CHECK(ring);
    CHECK(keys);
}

TEST_CASE("raid Colosse: 8 simulated players (Expert, invincible) break its frost armour from its phase 2") {
    // Its mechanism alone (the tactic starts its four pendulums together, then strikes its hourglass), invincible: the measure
    // without invincibility is the bench (COSMIC_GOAT_BENCH=1 COSMIC_GOAT_PARTS=colosse cosmic_tests "raid GOAT bench").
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
    std::printf("  le Colosse depuis sa phase 2 (joueurs simulés invincibles) : carapace brisée %s\n", exposed ? "oui" : "non");
    CHECK(exposed);
    CHECK(session.run().takeReports().empty());
}

TEST_CASE("raid Colosse: its sheet — from real data, with phases, attacks, mechanisms and statistics") {
    ContentDatabase content;
    AchievementCatalog achievements;
    CosmeticCatalog cosmetics;
    content.reload();
    achievements.loadDefault();
    cosmetics.loadDefault();
    const raid::RaidSheets sheets = raid::loadRaidSheets(content, achievements, cosmetics);
    for (const std::string& p : sheets.problems) std::printf("  problème : %s\n", p.c_str());
    CHECK(sheets.problems.empty());
    const raid::GigabossSheet* g = sheets.find("colosse_givre");
    CHECK(g != nullptr);
    if (!g) return;
    CHECK(sheets.ofEnemy("colosse_givre") == g);
    CHECK(g->raid == "horloger");
    CHECK(g->def != nullptr);
    CHECK(g->phases.size() == 3);
    CHECK(g->stars > 0);
    CHECK(g->mechanics.size() >= 6);
    CHECK(g->weak.size() == 1);  // its hourglass
    CHECK(!g->hitboxes.views.empty());
    CHECK(g->stats.health.size() == 7);
    for (const raid::SheetMechanic& m : g->mechanics) {
        CHECK(!m.phases.empty());
        CHECK(m.text.find('{') == std::string::npos);
        CHECK(m.text.find('?') == std::string::npos);
    }
    auto in = [&](int phase, const char* name) {
        const auto& ms = g->phases[static_cast<size_t>(phase - 1)].mechanics;
        return std::find(ms.begin(), ms.end(), std::string(name)) != ms.end();
    };
    CHECK(in(1, "Éclats suspendus") && in(1, "Souffle de givre") && !in(1, "Flocons géants") && !in(1, "Le sablier retourné"));
    CHECK(in(2, "Flocons géants") && in(2, "Les balanciers gelés") && !in(2, "Le sablier retourné"));
    CHECK(in(3, "Le sablier retourné") && in(3, "Les balanciers gelés"));
    for (const raid::SheetPhase& p : g->phases) CHECK(!p.attacks.empty());
}

TEST_CASE("raid Colosse: its sheet's fixed panels hold their texts at 1280 x 720 and 1920 x 1080, in French and in English") {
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
            const RaidSheetsLayout L = layoutRaidSheets(g->ui, s, "colosse_givre");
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
            for (int tab = 0; tab < 3; ++tab) {
                app.pushScene(makeRaidSheets(*g, "colosse_givre", tab, true));  // the preview: no world event in a test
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
