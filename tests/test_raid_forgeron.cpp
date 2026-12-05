// Raid « L'Horloger » (docs/HORLOGER.md « Le Forgeron-fourneau »): LE FORGERON-FOURNEAU, gigaboss of the Forge en Boucle, in
// its trial arena (data/raids/essais/forgeron, tools/levelgen/raid_forgeron.py) and its world's arena, its routine
// (game/raid/ForgeronRoutine): enormous, its health for 2 to 8 seats, the same digest on two computers; its rewind (every
// loop it takes back its health of the hour it kept — this instance's own part only, never above the world's health, the
// part reported never down nor more than taken); its balance wheel that only breaks while it is caught between players on
// both sides (broken: no rewind); its hammer blows coming back as echoes in the next loop; what the combat screen draws
// (textures only), the simulated players' tactic, its sheet, its sprites and arena the generators' output.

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
#include "game/cosmetics/Collection.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/raid/ForgeronRoutine.h"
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

#ifdef _WIN32
#define COSMIC_FF_NULL "NUL"
#else
#define COSMIC_FF_NULL "/dev/null"
#endif

namespace {

constexpr int R = static_cast<int>(Action::MoveRight);
constexpr int L = static_cast<int>(Action::MoveLeft);
constexpr int J = static_cast<int>(Action::Jump);
constexpr int A = static_cast<int>(Action::Attack);
constexpr int kLair = 1;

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
    const raid::Branch* b = raid::Branch::builtin("forgeron");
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

bool engage(raid::RaidRun& run, int players, int limit = 900, uint32_t mask = 0) {
    const auto f = still(players);
    for (int t = 0; t < limit && !run.gigaboss().engaged(); ++t) {
        if (t % 30 == 0) intoArena(run, players);
        run.step(f.data(), static_cast<int>(f.size()), mask);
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

const raid::ForgeronRoutine* routineOf(const raid::RaidRun& run) { return dynamic_cast<const raid::ForgeronRoutine*>(run.gigaboss().routine()); }

/// Its players on both of its sides (`perSide` each), on its floor, close to its body.
void pinchIt(raid::RaidRun& run, int perSide, int players) {
    const Enemy* b = bossOf(run);
    if (!b) return;
    const float cx = b->box.center().x, half = b->box.w * 0.5f;
    for (int i = 0; i < players; ++i) {
        const int side = i % 2, rank = i / 2;
        const bool used = rank < perSide;
        const float x = used ? (side == 0 ? cx - half - 60.0f - 20.0f * static_cast<float>(rank) : cx + half + 60.0f + 20.0f * static_cast<float>(rank))
                             : cx + (side == 0 ? -900.0f : 900.0f);
        run.world().playerAt(i).teleportTo({x, b->box.bottom()});
    }
}

bool overlaps(const Rect& a, const Rect& b) {
    return a.x < b.right() - 0.5f && b.x < a.right() - 0.5f && a.y < b.bottom() - 0.5f && b.y < a.bottom() - 0.5f;
}
bool inside(const Rect& in, const Rect& out) {
    return in.x >= out.x - 0.5f && in.y >= out.y - 0.5f && in.right() <= out.right() + 0.5f && in.bottom() <= out.bottom() + 0.5f;
}

}  // namespace

TEST_CASE("raid Forgeron: its sprites and its trial arena are their generators' output") {
    if (std::system("python3 -c \"import numpy, PIL\" > " COSMIC_FF_NULL " 2>&1") != 0) {
        std::printf("  (python3 + numpy + Pillow absents : vérification des générateurs du Forgeron-fourneau sautée)\n");
        return;
    }
    CHECK(std::system("python3 tools/assetgen/characters/boss_o_forgeron.py --check > " COSMIC_FF_NULL " 2>&1") == 0);
    CHECK(std::system("python3 tools/levelgen/raid_forgeron.py --check > " COSMIC_FF_NULL " 2>&1") == 0);
}

TEST_CASE("raid Forgeron: an enormous gigaboss for 8 in its arena, three phases, its own rules, its health for 2 to 8 seats") {
    Services s;
    const raid::Branch* b = lairBranch();
    const EnemyDefinition* def = s.content.enemy("forgeron_fourneau");
    CHECK(b != nullptr && def != nullptr);
    if (!b || !def) return;
    CHECK(def->isBoss);
    CHECK(def->phases.size() == 3);
    CHECK(def->raid == "horloger");
    CHECK(def->scale >= 2.5f);
    CHECK(def->size.x >= 200.0f && def->size.y >= 400.0f);
    CHECK(s.content.enemy("forgeron_fourneau_balancier") != nullptr);
    CHECK(s.content.enemy("forge_core") != nullptr);  // the Forgeron Primordial, another enemy: a distinct id
    for (const raid::Branch* x : raid::Branch::all()) CHECK(x != b);
    CHECK(raid::Branch::testableById("essai_forgeron") == b);
    const raid::ZoneRules* z = b->zoneRules(kLair);
    CHECK(z != nullptr);
    if (!z) return;
    CHECK(z->gigaboss.present);
    CHECK(z->gigaboss.routine == "forgeron");
    CHECK(z->gigaboss.vents.empty());  // no carapace: its loop is its defence
    CHECK(z->arena.present);
    CHECK(z->arena.rect.w >= 3000.0f);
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
    }
}

TEST_CASE("raid Forgeron: 2 and 8 players, its fight gives the same digest on two computers") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    for (int players : {2, 8})
        for (int phase : {1, 3}) {
            raid::RaidRun x(s.ws(), *b, raid::kMaxInstancePlayers), y(s.ws(), *b, raid::kMaxInstancePlayers);
            x.setTest(adminTest(players, phase, false));
            y.setTest(adminTest(players, phase, false));
            CHECK(x.begin(0, kLair));
            CHECK(y.begin(0, kLair));
            Edges edges(raid::kMaxInstancePlayers);
            std::vector<InputFrame> frame(raid::kMaxInstancePlayers);
            bool same = true;
            for (uint32_t t = 0; t < 3600; ++t) {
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
            const raid::ForgeronRoutine* rt = routineOf(x);
            CHECK(rt && rt->loopStep() + rt->rewinds() + rt->breaks() > 0);  // its loop running
        }
}

TEST_CASE("raid Forgeron: its rewind takes back its own part of the hour it kept — never what the others took, never above the world's health; the part reported never down") {
    Services s;
    const raid::Branch* b = raid::Branch::builtin("horloger_forge");
    CHECK(b != nullptr);
    if (!b) return;
    uint32_t repaired = 0;
    for (const raid::ObjectiveInfo& o : b->objectives)
        if (o.role != "gigaboss") repaired |= 1u << o.index;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(4, 1));
    CHECK(run.begin(repaired, 2));
    CHECK(run.rules().gigaboss.routine == "forgeron");
    CHECK(engage(run, 4, 900, repaired));
    const raid::ForgeronRoutine* rt = routineOf(run);
    Enemy* smith = bossOf(run);
    CHECK(rt != nullptr && smith != nullptr);
    if (!rt || !smith) return;
    const auto f = still(4);
    raid::HeartShared h;
    auto stepTo = [&](auto done, int limit) {
        for (int t = 0; t < limit && !done(); ++t) {
            if (t % 60 == 0) intoArena(run, 4);  // away from its sides: the wheel never breaks here
            run.step(f.data(), static_cast<int>(f.size()), repaired, h);
        }
    };
    // Before the hour it keeps: 10 % taken, nothing reported yet (a rewind could still take it back).
    smith->wound(run.world(), smith->maxHp() * 0.1f);
    run.step(f.data(), static_cast<int>(f.size()), repaired, h);
    CHECK(rt->sharedOwn() == 0);
    CHECK(std::abs(rt->liveOwn(*smith) - 1000) <= 5);
    // The hour kept: that part reported for good.
    stepTo([&] { return rt->kept() > 0; }, 30 * kSimHz);
    CHECK(std::abs(rt->sharedOwn() - 1000) <= 5);
    // After it: 10 % more, and the other groups take 20 %.
    smith->wound(run.world(), smith->maxHp() * 0.1f);
    h.others = 2000;
    run.step(f.data(), static_cast<int>(f.size()), repaired, h);
    CHECK(rt->sharedOthers() == 2000);
    CHECK(smith->hpRatio() <= 0.6001f);
    CHECK(std::abs(rt->sharedOwn() - 1000) <= 5);  // the new 10 % not reported: it may still be rewound
    // The rewind: its own last 10 % back, the others' 20 % stays taken — never more health than the world's.
    const int before = rt->rewinds();
    stepTo([&] { return rt->rewinds() > before; }, 30 * kSimHz);
    CHECK(rt->rewinds() == before + 1);
    CHECK(std::abs(smith->hpRatio() - 0.7f) < 0.002f);
    CHECK(smith->hpRatio() <= 1.0f - static_cast<float>(rt->sharedOthers() + rt->sharedOwn()) / 10000.0f + 0.0005f);
    CHECK(std::abs(rt->lastGain() - 1000) <= 10);
    CHECK(std::abs(rt->sharedOwn() - 1000) <= 5);
    // The reports « world_boss » of a test are never sent; the part only grows: its whole health for the world, it falls here.
    h.others = static_cast<uint16_t>(10000 - rt->sharedOwn());
    bool fell = false;
    for (int t = 0; t < 1800 && !fell; ++t) {
        run.step(f.data(), static_cast<int>(f.size()), repaired, h);
        fell = run.gigaboss().stage() == raid::Gigaboss::Stage::Fallen;
    }
    CHECK(fell);
    CHECK(rt->sharedOwn() + rt->sharedOthers() >= 10000);
}

TEST_CASE("raid Forgeron: its balance wheel only breaks while it is caught between players on both sides; broken, no rewind") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(8, 1));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 8));
    const raid::ForgeronRoutine* rt = routineOf(run);
    if (!rt) return;
    const auto f = still(8);
    for (int t = 0; t < 30 * kSimHz && !rt->balancier(); ++t) run.step(f.data(), static_cast<int>(f.size()), 0);
    CHECK(rt->balancier() != 0);
    Enemy* wheel = rt->balancier() ? run.world().findEnemy(rt->balancier()) : nullptr;
    CHECK(wheel != nullptr);
    if (!wheel) return;
    // All on one side: a blow does nothing (its guard).
    pinchIt(run, 0, 8);
    for (int i = 0; i < 4; ++i) run.world().playerAt(i * 2 + 1).teleportTo(run.world().playerAt(0).feet());
    run.step(f.data(), static_cast<int>(f.size()), 0);
    CHECK(!rt->pinched());
    CHECK(rt->sidesNeeded() == 1);  // phase 1: one a side
    DamageInfo d;
    d.amount = 999.0f;
    d.type = DamageType::Melee;
    d.source = wheel->box.center();
    wheel->takeDamage(run.world(), d);
    CHECK(wheel->alive());
    // Caught between them: it breaks; the loop ends without rewinding.
    pinchIt(run, 1, 8);
    run.step(f.data(), static_cast<int>(f.size()), 0);
    CHECK(rt->pinched());
    wheel = rt->balancier() ? run.world().findEnemy(rt->balancier()) : nullptr;
    CHECK(wheel != nullptr);
    if (wheel) wheel->takeDamage(run.world(), d);
    run.step(f.data(), static_cast<int>(f.size()), 0);
    CHECK(rt->breaks() == 1);
    CHECK(rt->wheelBroken());
    const int rewinds = rt->rewinds();
    for (int t = 0; t < 10 * kSimHz && rt->wheelBroken(); ++t) run.step(f.data(), static_cast<int>(f.size()), 0);
    CHECK(!rt->wheelBroken());       // the loop over
    CHECK(rt->rewinds() == rewinds);  // and no rewind
}

TEST_CASE("raid Forgeron: its hammer blows of a loop come back as echoes in the next one (from its phase 2), at the same spots") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(4, 2));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 4));
    const raid::ForgeronRoutine* rt = routineOf(run);
    if (!rt) return;
    const auto f = still(4);
    bool recorded = false, announced = false, struck = false, matched = true;
    std::vector<float> fell;  // every blow it struck (its feet), the spots its echoes may come back to
    for (int t = 0; t < 70 * kSimHz; ++t) {
        if (t % 240 == 0) intoArena(run, 4);
        run.step(f.data(), static_cast<int>(f.size()), 0);
        recorded = recorded || !rt->lastLoop().empty();
        for (const raid::ForgeronRoutine::Blow& k : rt->blows())
            if (std::find(fell.begin(), fell.end(), k.x) == fell.end()) fell.push_back(k.x);
        for (const raid::ForgeronRoutine::Echo& e : rt->echoes()) {
            announced = true;
            struck = struck || e.struck;
            bool at = false;
            for (float x : fell) at = at || std::abs(x - e.x) < 0.5f;
            matched = matched && at;
        }
    }
    CHECK(recorded);
    CHECK(announced);
    CHECK(struck);
    CHECK(matched);
}

TEST_CASE("raid Forgeron: what the combat screen draws over its arena is textures only (its echoes, its dial, the sides of the pinch)") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(8, 2));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 8));
    const auto f = still(8);
    std::map<std::string, int> clips;
    int other = 0;
    for (int k = 0; k < 50 * kSimHz; ++k) {
        if (k % 240 == 0) intoArena(run, 8);
        run.step(f.data(), static_cast<int>(f.size()), 0);
        std::vector<raid::BossMark> marks;
        run.gigaboss().routine()->marks(run.world(), run.gigaboss(), marks);
        for (const raid::BossMark& m : marks) {
            if (m.kind == raid::BossMark::Kind::Clip) ++clips[m.clip];
            else ++other;
        }
        std::vector<raid::BossLine> lines;
        run.gigaboss().routine()->lines(run.world(), run.gigaboss(), lines);
        CHECK(!lines.empty());
    }
    CHECK(other == 0);  // never a flat shape: every mark a clip of its sheet
    auto sheet = s.res.animation(run.rules().gigaboss.fx);  // its texture: tools/assetgen/characters/boss_o_forgeron.py (« combat »)
    CHECK(sheet != nullptr);
    for (const char* c : {"marque", "echo", "rembobinage", "tenaille"}) {
        CHECK(clips[c] > 0);
        CHECK(sheet && sheet->clip(c) != nullptr);
    }
    CHECK(sheet && sheet->clip("tenaille_tenue") && sheet->clip("onde"));
}

TEST_CASE("raid Forgeron: the simulated players have its tactic — its echoes read, its two sides held, its balance wheel struck") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    auto tactic = raid::bots::BossTactic::make("forgeron");
    CHECK(std::string(tactic->name()) == "Le Forgeron-fourneau");
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(8, 2));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 8));
    const auto f = still(8);
    bool echo = false, sides = false, wheel = false;
    for (int k = 0; k < 50 * kSimHz; ++k) {
        if (k % 240 == 0) intoArena(run, 8);
        run.step(f.data(), static_cast<int>(f.size()), 0);
        raid::bots::BossView v;
        tactic->read(run, v);
        for (const auto& d : v.dangers) echo = echo || (d.kind == raid::bots::Danger::Kind::Area && d.area.w >= 220.0f && d.in > 0);
        sides = sides || v.stations.size() == 2;
        for (const auto& t : v.targets) wheel = wheel || (t.weak && t.label == "Balancier");
    }
    CHECK(echo);
    CHECK(sides);
    CHECK(wheel);
}

TEST_CASE("raid Forgeron: 8 simulated players (Expert, invincible) catch it between them and break its balance wheel") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun::Test t;
    t.on = true;
    t.invincible = false;
    t.players = 8;
    raid::TestSession session(s.ws(), *b, t);
    session.setAdminSeated(true);
    session.setAdminBot(true);
    session.setRescues(false);
    session.setBotsInvincible(true);
    session.setSkill(raid::BotSkill::Expert);
    CHECK(session.begin(kLair));
    const raid::ForgeronRoutine* rt = nullptr;
    for (int k = 0; k < 120 * 150 && !(rt && rt->breaks() > 0); ++k) {
        session.step(InputFrame{});
        rt = dynamic_cast<const raid::ForgeronRoutine*>(session.run().gigaboss().routine());
        if (std::getenv("COSMIC_FF_TRACE") && rt && rt->balancier() && k % 60 == 0) {
            const GameWorld& w = session.run().world();
            const Enemy* wh = w.findEnemy(rt->balancier());
            const Enemy* bo = session.run().gigaboss().boss(w);
            std::printf("t=%d pinch %d (%d/%d) need %d wheel hp %.1f at (%.0f,%.0f) guarded %d boss (%.0f,%.0f) face %.0f · %s\n", k / 120, rt->pinched(), rt->west(), rt->east(),
                        rt->sidesNeeded(), wh ? wh->hp() : -1.0f, wh ? wh->center().x : 0.0f, wh ? wh->center().y : 0.0f, wh ? wh->raidGuarded() : -1,
                        bo ? bo->center().x : 0.0f, bo ? bo->box.bottom() : 0.0f, bo ? bo->facing : 0.0f, session.bots().plan().c_str());
            for (int seat = 0; seat < 8; ++seat) {
                const auto& bb = session.bots().bots()[static_cast<size_t>(seat)];
                std::printf("   %d (%.0f,%.0f) task %d %s\n", seat, w.playerAt(seat).feet().x, w.playerAt(seat).feet().y, static_cast<int>(bb.task),
                            session.bots().thought(seat).intent.c_str());
            }
        }
    }
    std::printf("  le Forgeron-fourneau (joueurs simulés invincibles) : balancier brisé %d fois, %d rembobinages\n", rt ? rt->breaks() : 0,
                rt ? rt->rewinds() : 0);
    CHECK(rt && rt->breaks() > 0);
    CHECK(session.run().takeReports().empty());
}

TEST_CASE("raid Forgeron: its sheet — from real data, with phases, attacks, mechanisms and statistics") {
    ContentDatabase content;
    AchievementCatalog achievements;
    CosmeticCatalog cosmetics;
    content.reload();
    achievements.loadDefault();
    cosmetics.loadDefault();
    const raid::RaidSheets sheets = raid::loadRaidSheets(content, achievements, cosmetics);
    for (const std::string& p : sheets.problems) std::printf("  problème : %s\n", p.c_str());
    CHECK(sheets.problems.empty());
    const raid::GigabossSheet* g = sheets.find("forgeron");
    CHECK(g != nullptr);
    if (!g) return;
    CHECK(sheets.ofEnemy("forgeron_fourneau") == g);
    CHECK(g->raid == "horloger");
    CHECK(g->phases.size() == 3);
    CHECK(g->mechanics.size() == 4);
    CHECK(g->stats.health.size() == 7);
    for (const raid::SheetMechanic& m : g->mechanics) {
        CHECK(!m.phases.empty());
        CHECK(m.text.find('{') == std::string::npos);
    }
    auto in = [&](int phase, const char* name) {
        const auto& ms = g->phases[static_cast<size_t>(phase - 1)].mechanics;
        return std::find(ms.begin(), ms.end(), std::string(name)) != ms.end();
    };
    CHECK(in(1, "Rembobinage") && in(1, "Le balancier") && !in(1, "Échos de la boucle"));
    CHECK(in(2, "Échos de la boucle") && in(3, "Échos de la boucle"));
}

TEST_CASE("raid Forgeron: its sheet's fixed panels hold their texts at 1280 x 720 and 1920 x 1080, in French and in English") {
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
            const RaidSheetsLayout L = layoutRaidSheets(g->ui, s, "forgeron");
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
            for (const RaidSheetText& c : L.chips) parts.push_back(c.r);
            for (size_t i = 0; i < parts.size(); ++i) {
                CHECK(inside(parts[i], L.panel));
                for (size_t j = i + 1; j < parts.size(); ++j) CHECK(!overlaps(parts[i], parts[j]));
            }
            for (int tab = 0; tab < 3; ++tab) {
                app.pushScene(makeRaidSheets(*g, "forgeron", tab));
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
