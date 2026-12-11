// Raid « L'Horloger » (docs/HORLOGER.md « Les Ruines d'Aethra et leur gardien, le Pèlerin »): LE PÈLERIN, gigaboss of the
// Ruines d'Aethra, in its trial arena (data/raids/essais/pelerin, tools/levelgen/raid_pelerin.py) and its world's arena, its
// routine (game/raid/PelerinRoutine): enormous, its health for 2 to 8 seats, the same digest on two computers; its hands that
// fly out, hang, then come back to the very place they were thrown from along the same line; struck while they hang, sent
// back to it (out of tune: its exposure, its next annulation broken); its columns rising under the players (a platform, then
// fallen, standing again at the annulation); its annulation (every player back to the place pinned `back` s before, announced,
// never random, never touching its health nor the part reported); what the combat screen draws (textures only), the simulated
// players' tactic, its sheet, its sprites and arena the generators' output.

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
#include "game/raid/Horloger.h"
#include "game/raid/PelerinRoutine.h"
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
#define COSMIC_PL_NULL "NUL"
#else
#define COSMIC_PL_NULL "/dev/null"
#endif

namespace {

constexpr int R = static_cast<int>(Action::MoveRight);
constexpr int L = static_cast<int>(Action::MoveLeft);
constexpr int J = static_cast<int>(Action::Jump);
constexpr int A = static_cast<int>(Action::Attack);
constexpr int kLair = 1;
using Leg = raid::PelerinRoutine::Leg;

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
    const raid::Branch* b = raid::Branch::builtin("pelerin");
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

const raid::PelerinRoutine* routineOf(const raid::RaidRun& run) { return dynamic_cast<const raid::PelerinRoutine*>(run.gigaboss().routine()); }

void strikeDown(raid::RaidRun& run, uint32_t uid) {
    Enemy* e = uid ? run.world().findEnemy(uid) : nullptr;
    if (!e || !e->alive()) return;
    DamageInfo d;
    d.amount = 999.0f;
    d.type = DamageType::Melee;
    d.source = e->box.center();
    e->takeDamage(run.world(), d);
}

float distToSegment(Vec2 p, Vec2 a, Vec2 b) {
    const Vec2 ab = b - a;
    const float l2 = std::max(1e-3f, ab.x * ab.x + ab.y * ab.y);
    const float t = std::clamp(((p.x - a.x) * ab.x + (p.y - a.y) * ab.y) / l2, 0.0f, 1.0f);
    return (p - (a + ab * t)).length();
}

bool overlaps(const Rect& a, const Rect& b) {
    return a.x < b.right() - 0.5f && b.x < a.right() - 0.5f && a.y < b.bottom() - 0.5f && b.y < a.bottom() - 0.5f;
}
bool inside(const Rect& in, const Rect& out) {
    return in.x >= out.x - 0.5f && in.y >= out.y - 0.5f && in.right() <= out.right() + 0.5f && in.bottom() <= out.bottom() + 0.5f;
}

}  // namespace

TEST_CASE("raid Pèlerin: its sprites and its trial arena are their generators' output") {
    if (std::system("python3 -c \"import numpy, PIL\" > " COSMIC_PL_NULL " 2>&1") != 0) {
        std::printf("  (python3 + numpy + Pillow absents : vérification des générateurs du Pèlerin sautée)\n");
        return;
    }
    CHECK(std::system("python3 tools/assetgen/characters/boss_o_pelerin.py --check > " COSMIC_PL_NULL " 2>&1") == 0);
    CHECK(std::system("python3 tools/levelgen/raid_pelerin.py --check > " COSMIC_PL_NULL " 2>&1") == 0);
}

TEST_CASE("raid Pèlerin: an enormous gigaboss for 8 in its arena, three phases, its own rules, its health for 2 to 8 seats") {
    Services s;
    const raid::Branch* b = lairBranch();
    const EnemyDefinition* def = s.content.enemy("pelerin");
    CHECK(b != nullptr && def != nullptr);
    if (!b || !def) return;
    CHECK(def->isBoss);
    CHECK(def->phases.size() == 3);
    CHECK(def->raid == "horloger");
    CHECK(def->scale >= 2.5f);
    CHECK(def->size.x >= 160.0f && def->size.y >= 400.0f);
    CHECK(s.content.enemy("pelerin_aiguille") != nullptr);
    for (const raid::Branch* x : raid::Branch::all()) CHECK(x != b);
    CHECK(raid::Branch::testableById("essai_pelerin") == b);
    const raid::ZoneRules* z = b->zoneRules(kLair);
    CHECK(z != nullptr);
    if (!z) return;
    CHECK(z->gigaboss.present);
    CHECK(z->gigaboss.routine == "pelerin");
    CHECK(z->gigaboss.vents.empty());  // no carapace: its renvoi is its opening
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

TEST_CASE("raid Pèlerin: 2 and 8 players, its fight gives the same digest on two computers") {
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
        }
}

TEST_CASE("raid Pèlerin: its hands fly out, hang at their end, then come back to the very place they were thrown from, along the same line") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(8, 1));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 8));
    const raid::PelerinRoutine* rt = routineOf(run);
    if (!rt) return;
    const auto f = still(8);
    struct Seen {
        Vec2 from, to, last;
        Leg leg = Leg::Warn;
        bool hung = false;
    };
    std::map<std::pair<long, long>, Seen> seen;
    int warned = 0, hung = 0, home = 0;
    bool onLine = true;
    for (int t = 0; t < 25 * kSimHz; ++t) {
        if (t % 240 == 0) intoArena(run, 8);
        run.step(f.data(), static_cast<int>(f.size()), 0);
        std::map<std::pair<long, long>, bool> now;
        for (const raid::PelerinRoutine::Needle& n : rt->needles()) {
            const auto key = std::make_pair(std::lround(n.to.x), std::lround(n.to.y));
            now[key] = true;
            Seen& k = seen[key];
            if (k.leg == Leg::Warn && n.leg == Leg::Warn) ++warned;
            k.from = n.from;
            k.to = n.to;
            k.last = n.at;
            k.leg = n.leg;
            k.hung = k.hung || n.leg == Leg::Hang;
            if (n.leg == Leg::Hang && n.enemy) ++hung;
            if (n.leg != Leg::Sent) onLine = onLine && distToSegment(n.at, n.from, n.to) < 1.0f;  // never off its line
        }
        for (auto it = seen.begin(); it != seen.end();) {
            if (now.count(it->first)) {
                ++it;
                continue;
            }
            // Gone: a hand that came back is gone at the very place it was thrown from.
            if (it->second.leg == Leg::Back) {
                const float step = rt->needleSpeed() / static_cast<float>(kSimHz) + 1.0f;
                CHECK((it->second.last - it->second.from).length() <= step);
                CHECK(it->second.hung);
                ++home;
            }
            it = seen.erase(it);
        }
    }
    std::printf("  aiguilles : %d annoncées, %d pas de suspension, %d revenues à leur point de départ\n", warned, hung, home);
    CHECK(warned >= 12);
    CHECK(hung > 0);
    CHECK(home >= 12);
    CHECK(onLine);
}

TEST_CASE("raid Pèlerin: its hanging hands struck down are sent back to it; enough of one volley and it is out of tune, its next annulation breaks") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(8, 2));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 8));
    const raid::PelerinRoutine* rt = routineOf(run);
    Enemy* boss = bossOf(run);
    if (!rt || !boss) return;
    const auto f = still(8);
    // Its first volley hangs.
    bool hanging = false;
    for (int t = 0; t < 20 * kSimHz && !hanging; ++t) {
        if (t % 240 == 0) intoArena(run, 8);
        run.step(f.data(), static_cast<int>(f.size()), 0);
        for (const auto& n : rt->needles()) hanging = hanging || (n.leg == Leg::Hang && n.enemy);
    }
    CHECK(hanging);
    CHECK(rt->need() == 4);  // phase 2, eight players
    const float hp0 = boss->hp();
    // One struck down: sent back (it flies to it, then hurts it).
    uint32_t first = 0;
    for (const auto& n : rt->needles())
        if (n.leg == Leg::Hang && n.enemy) first = n.enemy;
    strikeDown(run, first);
    run.step(f.data(), static_cast<int>(f.size()), 0);
    CHECK(rt->sentBack() == 1);
    for (int t = 0; t < kSimHz; ++t) run.step(f.data(), static_cast<int>(f.size()), 0);
    CHECK(boss->hp() < hp0);
    CHECK(run.gigaboss().stage() != raid::Gigaboss::Stage::Exposed);
    // Enough of them: out of tune (its exposure), the rest of its volley falls.
    for (int k = 0; k < 8 && rt->sentBack() < rt->need(); ++k) {
        for (const auto& n : rt->needles())
            if (n.leg == Leg::Hang && n.enemy) {
                strikeDown(run, n.enemy);
                break;
            }
        run.step(f.data(), static_cast<int>(f.size()), 0);
    }
    CHECK(rt->sentBack() >= rt->need());
    CHECK(run.gigaboss().stage() == raid::Gigaboss::Stage::Exposed);
    CHECK(rt->detuned() == 1);
    CHECK(rt->annulBroken());
    run.step(f.data(), static_cast<int>(f.size()), 0);
    for (const auto& n : rt->needles()) CHECK(n.leg != Leg::Hang && n.leg != Leg::Warn && n.leg != Leg::Out);
    // Its next annulation breaks: nobody moved.
    for (int t = 0; t < 60 * kSimHz && rt->fizzles() == 0; ++t) {
        if (t % 240 == 0) intoArena(run, 8);
        run.step(f.data(), static_cast<int>(f.size()), 0);
    }
    CHECK(rt->fizzles() == 1);
    CHECK(rt->annulments() == 0);
    CHECK(!rt->annulBroken());
}

TEST_CASE("raid Pèlerin: its annulation, announced, takes every player back to the place pinned 3 s before and stands its fallen columns again — never its health nor the part reported") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(4, 2));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 4));
    const raid::PelerinRoutine* rt = routineOf(run);
    Enemy* boss = bossOf(run);
    if (!rt || !boss) return;
    const auto f = still(4);
    raid::HeartShared h;
    // Announced well before: its dial, then the pins.
    int announcedFor = 0;
    bool pinned = false;
    for (int t = 0; t < 40 * kSimHz && !pinned; ++t) {
        if (t % 240 == 0) intoArena(run, 4);
        run.step(f.data(), static_cast<int>(f.size()), 0, h);
        if (rt->annulIn() >= 0) ++announcedFor;
        pinned = rt->pin(0).on;
    }
    CHECK(pinned);
    CHECK(announcedFor >= kSimHz - 2);  // a second of its dial before its pins
    CHECK(rt->annulIn() > 2 * kSimHz);
    std::vector<Vec2> pins;
    for (int i = 0; i < 4; ++i) pins.push_back(rt->pin(i).feet);
    // They go elsewhere; the others take 15 % meanwhile.
    for (int i = 0; i < 4; ++i) run.world().playerAt(i).teleportTo({pins[static_cast<size_t>(i)].x + 260.0f, run.rules().arena.floor});
    h.others = 1500;
    int before = rt->annulments();
    float hpBefore = 0.0f;
    int ownBefore = 0;
    for (int t = 0; t < 6 * kSimHz && rt->annulments() == before; ++t) {
        hpBefore = boss->hp();
        ownBefore = rt->sharedOwn();
        run.step(f.data(), static_cast<int>(f.size()), 0, h);
    }
    CHECK(rt->annulments() == before + 1);
    for (int i = 0; i < 4; ++i) {
        const Vec2 at = run.world().playerAt(i).feet();
        CHECK(std::abs(at.x - pins[static_cast<size_t>(i)].x) < 2.0f);
        CHECK(std::abs(at.y - pins[static_cast<size_t>(i)].y) < 6.0f);
    }
    // Never health: what was taken stays taken, the part reported never goes back.
    CHECK(boss->hp() <= hpBefore + 0.001f);
    CHECK(rt->sharedOwn() >= ownBefore);
    CHECK(rt->sharedOthers() == 1500);
    CHECK(boss->hpRatio() <= 1.0f - static_cast<float>(rt->sharedOthers()) / 10000.0f + 0.0005f);
    // Its columns: one fallen stands again at the next one.
    before = rt->annulments();
    bool fallen = false, again = false;
    for (int t = 0; t < 60 * kSimHz && !again; ++t) {
        if (t % 240 == 0) intoArena(run, 4);
        run.step(f.data(), static_cast<int>(f.size()), 0, h);
        for (const auto& c : rt->columns()) {
            fallen = fallen || c.fallen;
            again = again || (c.again && c.risen);
        }
    }
    CHECK(fallen);
    CHECK(again);
    // The whole health for the world: it falls here too.
    h.others = static_cast<uint16_t>(10000 - rt->sharedOwn());
    bool fell = false;
    for (int t = 0; t < 1800 && !fell; ++t) {
        run.step(f.data(), static_cast<int>(f.size()), 0, h);
        fell = run.gigaboss().stage() == raid::Gigaboss::Stage::Fallen;
    }
    CHECK(fell);
    CHECK(rt->sharedOwn() + rt->sharedOthers() >= 10000);
}

TEST_CASE("raid Pèlerin: a column rises under a player (a blow), its top a platform for a while, then it falls") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(2, 1));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 2));
    const raid::PelerinRoutine* rt = routineOf(run);
    if (!rt) return;
    const auto f = still(2);
    bool marked = false, risen = false, platform = false, fell = false;
    for (int t = 0; t < 40 * kSimHz && !fell; ++t) {
        if (t % 240 == 0) intoArena(run, 2);
        run.step(f.data(), static_cast<int>(f.size()), 0);
        for (const auto& c : rt->columns()) {
            marked = marked || (!c.risen && !c.fallen && rt->columnIn(c) > 0);
            if (c.risen && c.collider) {
                risen = true;
                const Collider* k = run.world().physics().get(c.collider);
                platform = platform || (k && k->enabled && k->kind == ColliderKind::OneWay && std::abs(k->box.y - (c.at.y - rt->columnHeight())) < 1.0f);
            }
            fell = fell || (risen && c.fallen && c.collider == 0);
        }
    }
    CHECK(marked);
    CHECK(risen);
    CHECK(platform);
    CHECK(fell);
}

TEST_CASE("raid Pèlerin: what the combat screen draws over its arena is textures only (its hands and their lines, its columns, its stones, its dial, the pins)") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(8, 2));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 8));
    const auto f = still(8);
    std::map<std::string, int> clips;
    int flat = 0, aims = 0, seals = 0, dials = 0;
    for (int k = 0; k < 50 * kSimHz; ++k) {
        if (k % 240 == 0) intoArena(run, 8);
        run.step(f.data(), static_cast<int>(f.size()), 0);
        std::vector<raid::BossMark> marks;
        run.gigaboss().routine()->marks(run.world(), run.gigaboss(), marks);
        for (const raid::BossMark& m : marks) {
            switch (m.kind) {
                case raid::BossMark::Kind::Clip: ++clips[m.clip]; break;
                case raid::BossMark::Kind::Beam: aims += m.look == "aim" ? 1 : 0; flat += m.look == "aim" ? 0 : 1; break;
                case raid::BossMark::Kind::Target: ++seals; break;
                case raid::BossMark::Kind::Dial: dials += m.flip ? 1 : 0; break;
                default: ++flat; break;
            }
        }
        std::vector<raid::BossLine> lines;
        run.gigaboss().routine()->lines(run.world(), run.gigaboss(), lines);
        CHECK(!lines.empty());
    }
    CHECK(flat == 0);  // never a flat shape: clips of its sheet, the aim lines, the seals and the dial of the raids' marks
    CHECK(aims > 0 && seals > 0 && dials > 0);
    auto sheet = s.res.animation(run.rules().gigaboss.fx);  // its texture: tools/assetgen/characters/boss_o_pelerin.py
    CHECK(sheet != nullptr);
    for (const char* c : {"aiguille", "colonne", "pierre"}) {
        CHECK(clips[c] > 0);
        CHECK(sheet && sheet->clip(c) != nullptr);
    }
    CHECK(sheet && sheet->clip("aiguille_retour") && sheet->clip("marque_envers"));
    auto needle = s.res.animation("animations/pelerin_aiguille.json");
    CHECK(needle && needle->clip("idle") && needle->clip("hurt") && needle->clip("death"));
}

TEST_CASE("raid Pèlerin: the simulated players have its tactic — the lines of its hands read, its hanging hands struck, its columns left") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    auto tactic = raid::bots::BossTactic::make("pelerin");
    CHECK(tactic != nullptr);
    if (!tactic) return;
    CHECK(std::string(tactic->name()) == "Le Pèlerin");
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(8, 2));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 8));
    const auto f = still(8);
    bool line = false, needle = false, column = false;
    for (int k = 0; k < 40 * kSimHz; ++k) {
        if (k % 240 == 0) intoArena(run, 8);
        run.step(f.data(), static_cast<int>(f.size()), 0);
        raid::bots::BossView v;
        tactic->read(run, v);
        for (const auto& d : v.dangers) {
            line = line || (d.kind == raid::bots::Danger::Kind::Line && d.in > 0);
            column = column || (d.kind == raid::bots::Danger::Kind::Area && d.in > 0);
        }
        for (const auto& t : v.targets) needle = needle || (t.label == "Aiguille du Pèlerin" && t.priority > 5);
    }
    CHECK(line);
    CHECK(needle);
    CHECK(column);
}

TEST_CASE("raid Pèlerin: 8 simulated players (Expert, invincible) send its hands back and put it out of tune") {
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
    const raid::PelerinRoutine* rt = nullptr;
    for (int k = 0; k < 120 * 150 && !(rt && rt->detuned() > 0); ++k) {
        session.step(InputFrame{});
        rt = dynamic_cast<const raid::PelerinRoutine*>(session.run().gigaboss().routine());
    }
    std::printf("  le Pèlerin (joueurs simulés invincibles) : %d salves, %d aiguilles renvoyées, désaccordé %d fois, %d annulations, %d échouées\n",
                rt ? rt->volleys() : 0, rt ? rt->totalSent() : 0, rt ? rt->detuned() : 0, rt ? rt->annulments() : 0, rt ? rt->fizzles() : 0);
    CHECK(rt && rt->detuned() > 0);
    CHECK(session.run().takeReports().empty());
}

TEST_CASE("raid Pèlerin: its sheet — from real data, with phases, attacks, mechanisms and statistics") {
    ContentDatabase content;
    AchievementCatalog achievements;
    CosmeticCatalog cosmetics;
    content.reload();
    achievements.loadDefault();
    cosmetics.loadDefault();
    const raid::RaidSheets sheets = raid::loadRaidSheets(content, achievements, cosmetics);
    for (const std::string& p : sheets.problems) std::printf("  problème : %s\n", p.c_str());
    CHECK(sheets.problems.empty());
    const raid::GigabossSheet* g = sheets.find("pelerin");
    CHECK(g != nullptr);
    if (!g) return;
    CHECK(sheets.ofEnemy("pelerin") == g);
    CHECK(g->raid == "horloger");
    CHECK(g->phases.size() == 3);
    CHECK(g->mechanics.size() == 5);
    CHECK(g->stats.health.size() == 7);
    for (const raid::SheetMechanic& m : g->mechanics) {
        CHECK(!m.phases.empty());
        CHECK(m.text.find('{') == std::string::npos);
    }
    auto in = [&](int phase, const char* name) {
        const auto& ms = g->phases[static_cast<size_t>(phase - 1)].mechanics;
        return std::find(ms.begin(), ms.end(), std::string(name)) != ms.end();
    };
    CHECK(in(1, "Aiguilles du retour") && in(1, "Le renvoi") && in(1, "Colonnes du retour") && !in(1, "L'annulation") && !in(1, "Pierres en orbite"));
    CHECK(in(2, "L'annulation") && in(3, "L'annulation") && in(2, "Pierres en orbite") && in(3, "Pierres en orbite"));
}

TEST_CASE("raid Pèlerin: its sheet's fixed panels hold their texts at 1280 x 720 and 1920 x 1080, in French and in English") {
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
            const RaidSheetsLayout L = layoutRaidSheets(g->ui, s, "pelerin");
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
                app.pushScene(makeRaidSheets(*g, "pelerin", tab, true));  // the preview: no world event in a test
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
