// Raid « L'Horloger » (docs/HORLOGER.md « Les Archives Figées et leur gardien, le Bibliothécaire »): LE BIBLIOTHÉCAIRE, gigaboss
// of the Archives Figées, in its trial arena (data/raids/essais/bibliothecaire, tools/levelgen/raid_bibliothecaire.py) and its
// world's arena, its routine (game/raid/BibliothecaireRoutine): enormous, its health for 2 to 8 seats, the same digest on two
// computers; time frozen and running again in turn, its page-blades hanging as steps up to its head (bare while frozen); its six
// arms, each breaking once it took its share, its attack gone and its rule turned against him; its shared health (the part
// reported never down nor more than taken); what the combat screen draws (textures), the simulated players' tactic, its sheet.
// And the Archives' registers (game/raid/RaidRun: Sequences): three mechanisms, each at its hour, in the order of the book.

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <set>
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
#include "game/gameplay/Clockwork.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/Projectile.h"
#include "game/gameplay/entities/Entities.h"
#include "game/raid/BibliothecaireRoutine.h"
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
#define COSMIC_BIB_NULL "NUL"
#else
#define COSMIC_BIB_NULL "/dev/null"
#endif

namespace {

constexpr int R = static_cast<int>(Action::MoveRight);
constexpr int L = static_cast<int>(Action::MoveLeft);
constexpr int J = static_cast<int>(Action::Jump);
constexpr int A = static_cast<int>(Action::Attack);
constexpr int kLair = 1;
using Rule = raid::BibliothecaireRoutine::Rule;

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
    const raid::Branch* b = raid::Branch::builtin("bibliothecaire");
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

const raid::BibliothecaireRoutine* routineOf(const raid::RaidRun& run) {
    return dynamic_cast<const raid::BibliothecaireRoutine*>(run.gigaboss().routine());
}

int pagesOf(raid::RaidRun& run, const raid::BibliothecaireRoutine& rt) {
    int n = 0;
    for (const Projectile& p : run.world().projectiles()) n += rt.isPage(p) ? 1 : 0;
    return n;
}

int armOf(const raid::BibliothecaireRoutine& rt, Rule r) {
    for (size_t k = 0; k < rt.arms().size(); ++k)
        if (rt.arms()[k].rule == r) return static_cast<int>(k);
    return -1;
}

/// Blows on one of his parts (as HitParts::reaches tells it, then Enemy::takeDamage) until its arm breaks (or `limit` blows).
bool breakArm(raid::RaidRun& run, Enemy& boss, const raid::BibliothecaireRoutine& rt, Rule r, int players, int limit = 60) {
    const int k = armOf(rt, r);
    if (k < 0) return false;
    const auto f = still(players);
    for (int n = 0; n < limit && !rt.arms()[static_cast<size_t>(k)].broken; ++n) {
        DamageInfo d;
        d.amount = boss.maxHp() * 0.01f;
        d.type = DamageType::Melee;
        d.source = boss.box.center();
        boss.notePart(rt.arms()[static_cast<size_t>(k)].part);
        boss.takeDamage(run.world(), d);
        for (int t = 0; t < 20; ++t) run.step(f.data(), static_cast<int>(f.size()), 0);
    }
    return rt.arms()[static_cast<size_t>(k)].broken;
}

bool overlaps(const Rect& a, const Rect& b) {
    return a.x < b.right() - 0.5f && b.x < a.right() - 0.5f && a.y < b.bottom() - 0.5f && b.y < a.bottom() - 0.5f;
}
bool inside(const Rect& in, const Rect& out) {
    return in.x >= out.x - 0.5f && in.y >= out.y - 0.5f && in.right() <= out.right() + 0.5f && in.bottom() <= out.bottom() + 0.5f;
}

}  // namespace

TEST_CASE("raid Bibliothécaire: its sprites and its trial arena are their generators' output") {
    if (std::system("python3 -c \"import numpy, PIL\" > " COSMIC_BIB_NULL " 2>&1") != 0) {
        std::printf("  (python3 + numpy + Pillow absents : vérification des générateurs du Bibliothécaire sautée)\n");
        return;
    }
    CHECK(std::system("python3 tools/assetgen/characters/boss_o_bibliothecaire.py --check > " COSMIC_BIB_NULL " 2>&1") == 0);
    CHECK(std::system("python3 tools/levelgen/raid_bibliothecaire.py --check > " COSMIC_BIB_NULL " 2>&1") == 0);
}

TEST_CASE("raid Bibliothécaire: an enormous gigaboss for 8 in its arena, three phases, six arms, its health for 2 to 8 seats") {
    Services s;
    const raid::Branch* b = lairBranch();
    const EnemyDefinition* def = s.content.enemy("bibliothecaire");
    CHECK(b != nullptr && def != nullptr);
    if (!b || !def) return;
    CHECK(def->isBoss);
    CHECK(def->phases.size() == 3);
    CHECK(def->raid == "horloger");
    CHECK(def->scale >= 2.5f);
    CHECK(def->size.x >= 200.0f && def->size.y >= 400.0f);
    for (const raid::Branch* x : raid::Branch::all()) CHECK(x != b);
    CHECK(raid::Branch::testableById("essai_bibliothecaire") == b);
    const raid::ZoneRules* z = b->zoneRules(kLair);
    CHECK(z != nullptr);
    if (!z) return;
    CHECK(z->gigaboss.present);
    CHECK(z->gigaboss.routine == "bibliothecaire");
    CHECK(z->gigaboss.vents.empty());  // no carapace: frozen time is his defence and his weakness
    CHECK(z->arena.present);
    CHECK(z->arena.rect.w >= 3000.0f);
    for (int players : {2, 5, 8}) {
        raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
        CHECK(run.begin(0, kLair));
        CHECK(run.gigaboss().present());
        const raid::BibliothecaireRoutine* rt = routineOf(run);
        CHECK(rt != nullptr);
        CHECK(engage(run, players));
        const Enemy* boss = bossOf(run);
        CHECK(boss != nullptr);
        if (!boss || !rt) continue;
        const float want = def->hp * raid::Gigaboss::healthFactor(run.rules().gigaboss, players);
        CHECK(std::abs(boss->maxHp() - want) < 0.5f);
        // Six arms, six rules, each its attack; three of them from the first phase.
        std::set<Rule> rules;
        int first = 0;
        for (const auto& a : rt->arms()) {
            rules.insert(a.rule);
            CHECK(a.attack >= 0);
            CHECK(a.watched >= 0);
            first += a.from == 1 ? 1 : 0;
        }
        CHECK(rules.size() == 6);
        CHECK(rules.count(Rule::None) == 0);
        CHECK(first == 3);
    }
}

TEST_CASE("raid Bibliothécaire: 2 and 8 players, its fight gives the same digest on two computers") {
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
            bool same = true, froze = false;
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
                const raid::BibliothecaireRoutine* rt = routineOf(x);
                froze = froze || (rt && rt->frozen());
            }
            CHECK(same);
            CHECK(x.gigaboss().engaged());
            CHECK(froze);  // its time frozen at least once in 30 s
            CHECK(x.contributions().canonical() == y.contributions().canonical());
        }
}

TEST_CASE("raid Bibliothécaire: before each freeze its pages fly to their places; frozen they are steps up to his head, bare (× 3), and they fly on at the thaw") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(4, 1));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 4));
    const raid::BibliothecaireRoutine* rt = routineOf(run);
    Enemy* boss = bossOf(run);
    CHECK(rt != nullptr && boss != nullptr);
    if (!rt || !boss) return;
    const auto f = still(4);
    // Wait for a whole cycle: time running, its announce, its throw, its freeze.
    for (int t = 0; t < 30 * kSimHz && rt->frozen(); ++t) run.step(f.data(), static_cast<int>(f.size()), 0);
    CHECK(!rt->frozen());
    bool announced = false;
    int thrown = 0;
    for (int t = 0; t < 30 * kSimHz && !rt->frozen(); ++t) {
        if (t % 120 == 0) intoArena(run, 4);
        run.step(f.data(), static_cast<int>(f.size()), 0);
        announced = announced || (!rt->frozen() && rt->freezeIn() <= rt->warnSteps() && rt->nextRule() != Rule::None);
        thrown = std::max(thrown, pagesOf(run, *rt));
    }
    CHECK(rt->frozen());
    CHECK(announced);
    CHECK(thrown == 16);  // 8 a side
    CHECK(rt->stairs().size() == 16);
    // The world's time regions are taken at the start of a step: one more step, and the freeze holds the pages.
    run.step(f.data(), static_cast<int>(f.size()), 0);
    CHECK(rt->frozen());
    // Its head bare while frozen; the pages stopped where they were going, each a step.
    CHECK(std::abs(boss->notePart("tête") - 3.0f) < 0.01f);
    boss->forgetPart();
    int hanging = 0;
    const Projectile* highest = nullptr;
    for (const Projectile& p : run.world().projectiles()) {
        if (!rt->isPage(p)) continue;
        CHECK(run.world().clockwork().scaleAt(p.pos) <= 0.0f);
        ++hanging;
        if (!highest || p.pos.y < highest->pos.y) highest = &p;
    }
    CHECK(hanging >= 14);
    CHECK(highest != nullptr);
    if (!highest) return;
    CHECK(highest->pos.y < rt->headBox(*boss).bottom());  // the stairs reach his head
    CHECK(highest->pos.y > rt->headBox(*boss).y - 120.0f);
    // A player on the highest one stands there while time is frozen.
    const float top = highest->pos.y - highest->radius - 1.0f;
    run.world().playerAt(0).teleportTo({highest->pos.x, top});
    for (int t = 0; t < 40 && rt->frozen(); ++t) run.step(f.data(), static_cast<int>(f.size()), 0);
    CHECK(rt->frozen());
    CHECK(std::abs(run.world().playerAt(0).feet().y - top) < 6.0f);
    // At the thaw: time runs, its head guarded again (× 0.25), its pages fly on (intact « Plateformes »).
    for (int t = 0; t < 10 * kSimHz && rt->frozen(); ++t) run.step(f.data(), static_cast<int>(f.size()), 0);
    CHECK(!rt->frozen());
    CHECK(std::abs(boss->notePart("tête") - 0.25f) < 0.01f);
    boss->forgetPart();
    CHECK(pagesOf(run, *rt) > 0);
}

TEST_CASE("raid Bibliothécaire: an arm breaks once it took its share (blows on it only), its attack gone and its rule turned against him") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(4, 1));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 4));
    const raid::BibliothecaireRoutine* rt = routineOf(run);
    Enemy* boss = bossOf(run);
    CHECK(rt != nullptr && boss != nullptr);
    if (!rt || !boss) return;
    const auto f = still(4);
    for (int t = 0; t < 30; ++t) run.step(f.data(), static_cast<int>(f.size()), 0);
    const int watch = armOf(*rt, Rule::Vitesse);
    CHECK(watch >= 0);
    if (watch < 0) return;
    // Its tempo while « Vitesse » is intact: his blows faster at its thaw.
    auto thawOf = [&](Rule r, int limit) {
        Rule last = Rule::None;
        for (int t = 0; t < limit; ++t) {
            const bool was = rt->frozen();
            if (was) last = rt->nextRule();
            if (t % 240 == 0) intoArena(run, 4);
            run.step(f.data(), static_cast<int>(f.size()), 0);
            if (was && !rt->frozen() && last == r) return true;
        }
        return false;
    };
    CHECK(thawOf(Rule::Vitesse, 80 * kSimHz));
    CHECK(run.world().arenaTempo() > 1.1f);
    // Blows on the head and the body do not count for an arm; blows on its watch do.
    CHECK(rt->armsBroken() == 0);
    CHECK(boss->bannedAttacks() == 0);
    CHECK(breakArm(run, *boss, *rt, Rule::Vitesse, 4));
    CHECK(rt->armsBroken() == 1);
    CHECK(rt->broken(Rule::Vitesse));
    CHECK(!rt->broken(Rule::Memoire) && !rt->broken(Rule::Plateformes));
    const int attack = rt->arms()[static_cast<size_t>(watch)].attack;
    CHECK(attack >= 0 && ((boss->bannedAttacks() >> attack) & 1u));
    CHECK(boss->hpRatio() > 0.66f);  // still its first phase
    // Turned against him: at the next thaw of « Vitesse » he is slowed.
    CHECK(thawOf(Rule::Vitesse, 80 * kSimHz));
    CHECK(run.world().arenaTempo() < 0.9f);
    // « Plateformes » broken: at each thaw its pages fly back into him.
    CHECK(breakArm(run, *boss, *rt, Rule::Plateformes, 4));
    CHECK(rt->armsBroken() == 2);
    for (int t = 0; t < 30 * kSimHz && !rt->frozen(); ++t) run.step(f.data(), static_cast<int>(f.size()), 0);
    CHECK(rt->frozen());
    const int pages = pagesOf(run, *rt);
    CHECK(pages > 0);
    const float before = boss->hp();
    for (int t = 0; t < 10 * kSimHz && rt->frozen(); ++t) run.step(f.data(), static_cast<int>(f.size()), 0);
    run.step(f.data(), static_cast<int>(f.size()), 0);
    CHECK(pagesOf(run, *rt) == 0);
    CHECK(boss->hp() < before - boss->maxHp() * 0.001f);
    CHECK(boss->alive());
}

TEST_CASE("raid Bibliothécaire: his part reported is only what this instance took, never down; the others' part taken here; he falls once for all") {
    Services s;
    const raid::Branch* b = raid::Branch::builtin("horloger_archives");
    CHECK(b != nullptr);
    if (!b) return;
    uint32_t repaired = 0;
    for (const raid::ObjectiveInfo& o : b->objectives)
        if (o.role != "gigaboss") repaired |= 1u << o.index;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(4, 1));
    CHECK(run.begin(repaired, 2));
    CHECK(run.rules().gigaboss.routine == "bibliothecaire");
    CHECK(engage(run, 4, 900, repaired));
    const raid::BibliothecaireRoutine* rt = routineOf(run);
    Enemy* boss = bossOf(run);
    CHECK(rt != nullptr && boss != nullptr);
    if (!rt || !boss) return;
    const auto f = still(4);
    raid::HeartShared h;
    boss->wound(run.world(), boss->maxHp() * 0.1f);
    run.step(f.data(), static_cast<int>(f.size()), repaired, h);
    CHECK(std::abs(rt->sharedOwn() - 1000) <= 5);
    h.others = 2000;
    run.step(f.data(), static_cast<int>(f.size()), repaired, h);
    CHECK(rt->sharedOthers() == 2000);
    CHECK(boss->hpRatio() <= 0.7001f);
    CHECK(std::abs(rt->sharedOwn() - 1000) <= 5);  // the others' part is not this instance's
    // A minute on: its part never goes down (no rewind, no heal counts).
    int lowest = rt->sharedOwn();
    for (int t = 0; t < 60 * kSimHz; ++t) {
        if (t % 240 == 0) intoArena(run, 4);
        run.step(f.data(), static_cast<int>(f.size()), repaired, h);
        CHECK(rt->sharedOwn() >= lowest);
        lowest = rt->sharedOwn();
    }
    CHECK(rt->sharedOwn() + rt->sharedOthers() <= 10000);
    // The rest of its health taken by the others: it falls here, its part the rest.
    h.others = static_cast<uint16_t>(10000 - rt->sharedOwn());
    bool fell = false;
    for (int t = 0; t < 1800 && !fell; ++t) {
        run.step(f.data(), static_cast<int>(f.size()), repaired, h);
        fell = run.gigaboss().stage() == raid::Gigaboss::Stage::Fallen;
    }
    CHECK(fell);
    CHECK(rt->sharedOwn() + rt->sharedOthers() >= 10000);
    CHECK(run.takeReports().empty());  // a test: never a report
}

TEST_CASE("raid Bibliothécaire: what the combat screen draws over its arena is its textures (his frozen head, his pages, ink, stamps, a broken arm)") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(8, 3));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 8));
    const raid::BibliothecaireRoutine* rt = routineOf(run);
    Enemy* boss = bossOf(run);
    if (!rt || !boss) return;
    const auto f = still(8);
    auto sheet = s.res.animation(run.rules().gigaboss.fx);  // tools/assetgen/characters/boss_o_bibliothecaire.py (« combat »)
    CHECK(sheet != nullptr);
    std::map<std::string, int> clips;
    int dials = 0;
    for (int k = 0; k < 95 * kSimHz; ++k) {
        if (k % 240 == 0) intoArena(run, 8);
        if (k == 20 * kSimHz) breakArm(run, *boss, *rt, Rule::Memoire, 8);
        run.step(f.data(), static_cast<int>(f.size()), 0);
        std::vector<raid::BossMark> marks;
        run.gigaboss().routine()->marks(run.world(), run.gigaboss(), marks);
        for (const raid::BossMark& m : marks) {
            if (m.kind == raid::BossMark::Kind::Clip) {
                ++clips[m.clip];
                CHECK(sheet && sheet->clip(m.clip) != nullptr);
            }
            dials += m.kind == raid::BossMark::Kind::Dial ? 1 : 0;
        }
        std::vector<raid::BossLine> lines;
        run.gigaboss().routine()->lines(run.world(), run.gigaboss(), lines);
        CHECK(lines.size() >= 2);
    }
    CHECK(dials > 0);
    for (const char* c : {"fige", "page", "page_figee", "encre", "sceau", "bras_brise"}) {
        if (clips[c] == 0) std::printf("  « %s » jamais dessiné\n", c);
        CHECK(clips[c] > 0);
    }
    CHECK(sheet && sheet->clip("loupe") != nullptr);
}

TEST_CASE("raid Bibliothécaire: the simulated players have its tactic — his head while time is frozen, his arms while it runs, what falls at the thaw left") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    auto tactic = raid::bots::BossTactic::make("bibliothecaire");
    CHECK(std::string(tactic->name()) == "Le Bibliothécaire");
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(8, 3));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 8));
    const raid::BibliothecaireRoutine* rt = routineOf(run);
    if (!rt) return;
    const auto f = still(8);
    bool head = false, arms = false, danger = false;
    for (int k = 0; k < 70 * kSimHz; ++k) {
        if (k % 240 == 0) intoArena(run, 8);
        run.step(f.data(), static_cast<int>(f.size()), 0);
        raid::bots::BossView v;
        tactic->read(run, v);
        for (const auto& t : v.targets) {
            head = head || (rt->frozen() && t.weak && t.label == "Sa tête (temps figé)");
            arms = arms || (!rt->frozen() && t.label == "Ses bras");
        }
        for (const auto& d : v.dangers) danger = danger || (rt->frozen() && d.kind == raid::bots::Danger::Kind::Area && d.in > 0);
    }
    CHECK(head);
    CHECK(arms);
    CHECK(danger);
}

TEST_CASE("raid Bibliothécaire: its sheet — from real data, with phases, attacks, mechanisms and statistics") {
    ContentDatabase content;
    AchievementCatalog achievements;
    CosmeticCatalog cosmetics;
    content.reload();
    achievements.loadDefault();
    cosmetics.loadDefault();
    const raid::RaidSheets sheets = raid::loadRaidSheets(content, achievements, cosmetics);
    for (const std::string& p : sheets.problems) std::printf("  problème : %s\n", p.c_str());
    CHECK(sheets.problems.empty());
    const raid::GigabossSheet* g = sheets.find("bibliothecaire");
    CHECK(g != nullptr);
    if (!g) return;
    CHECK(sheets.ofEnemy("bibliothecaire") == g);
    CHECK(g->raid == "horloger");
    CHECK(g->phases.size() == 3);
    CHECK(g->mechanics.size() == 4);
    CHECK(g->stats.health.size() == 7);
    for (const raid::SheetMechanic& m : g->mechanics) {
        CHECK(!m.phases.empty());
        CHECK(m.text.find('{') == std::string::npos);
    }
}

TEST_CASE("raid Bibliothécaire: its sheet's fixed panels hold their texts at 1280 x 720 and 1920 x 1080, in French and in English") {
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
            const RaidSheetsLayout Lay = layoutRaidSheets(g->ui, s, "bibliothecaire");
            auto fits = [&](const RaidSheetText& t) {
                const float w = g->ui.text().measure(t.text, t.face, t.px).x;
                if (w > t.r.w + 0.5f) std::printf("  « %s » : %.1f > %.1f\n", t.text.c_str(), w, t.r.w);
                CHECK(w <= t.r.w + 0.5f);
            };
            fits(Lay.title);
            fits(Lay.name);
            fits(Lay.subtitle);
            for (const auto& row : Lay.rows) {
                fits(row.name);
                fits(row.sub);
                CHECK(!overlaps(row.name.r, row.sub.r));
            }
            std::vector<Rect> parts = {Lay.box, Lay.name.r, Lay.subtitle.r, Lay.tabs, Lay.content, Lay.difficulty};
            for (const RaidSheetText& c : Lay.chips) parts.push_back(c.r);
            for (size_t i = 0; i < parts.size(); ++i) {
                CHECK(inside(parts[i], Lay.panel));
                for (size_t j = i + 1; j < parts.size(); ++j) CHECK(!overlaps(parts[i], parts[j]));
            }
            for (int tab = 0; tab < 3; ++tab) {
                app.pushScene(makeRaidSheets(*g, "bibliothecaire", tab, true));  // the preview: no world event in a test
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

// ------------------------------------------------------------------------ the Archives' registers

namespace {

const raid::Branch* archivesBranch() {
    const raid::Branch* b = raid::Branch::byId("horloger_archives");
    CHECK(b != nullptr);
    return b;
}

uint32_t bitsOf(const raid::Branch& b, const char* role) {
    uint32_t m = 0;
    for (const raid::ObjectiveInfo& o : b.objectives)
        if (o.role == role) m |= 1u << o.index;
    return m;
}

/// Steps until the clock of register `k` shows `hour`, well inside it (its first tenth of a second still counts for the hour
/// before, and a pull must not be late).
bool untilHour(raid::RaidRun& run, size_t k, int hour, uint32_t mask, const std::vector<InputFrame>& f) {
    for (int t = 0; t < 40 * kSimHz; ++t) {
        const raid::RaidRun::SequenceView v = run.sequence(k);
        if (v.hour == hour && v.hourLeft > kSimHz / 3 && v.hourLeft < kSimHz) return true;
        run.step(f.data(), static_cast<int>(f.size()), mask);
    }
    return false;
}

/// Its two players in its room, by its mechanism near the door (away from its book): its zone awake, its clock running.
void inRoom(raid::RaidRun& run, const raid::SequenceRules& q, uint32_t mask) {
    const LevelEntity* e = run.world().entity(q.levers.size() < 3 ? std::string() : q.levers[2]);
    const float x = e ? e->box.center().x : q.room.center().x;
    for (int i = 0; i < 2; ++i) run.world().playerAt(i).teleportTo({x + 20.0f * static_cast<float>(i), q.room.bottom()});
    const auto f = still(2);
    run.step(f.data(), static_cast<int>(f.size()), mask);
}

void pull(raid::RaidRun& run, const std::string& lever, uint32_t mask, const std::vector<InputFrame>& f) {
    LevelEntity* e = run.world().entity(lever);
    CHECK(e != nullptr);
    if (e) e->interact(run.world());
    run.step(f.data(), static_cast<int>(f.size()), mask);
}

}  // namespace

TEST_CASE("raid Archives: a register's order and hours are drawn from the instance (the same on every computer), three rising hours") {
    std::set<int> orders;
    for (uint32_t seed = 0; seed < 40; ++seed)
        for (int objective : {21, 22}) {
            int order[3], hours[3], again[3], hoursAgain[3];
            raid::RaidRun::sequenceOf(seed, objective, order, hours);
            raid::RaidRun::sequenceOf(seed, objective, again, hoursAgain);
            CHECK(std::equal(order, order + 3, again) && std::equal(hours, hours + 3, hoursAgain));
            int sorted[3] = {order[0], order[1], order[2]};
            std::sort(sorted, sorted + 3);
            CHECK(sorted[0] == 0 && sorted[1] == 1 && sorted[2] == 2);
            CHECK(hours[0] >= 1 && hours[0] <= 4);
            CHECK(hours[1] >= hours[0] + 3 && hours[2] >= hours[1] + 3 && hours[2] <= 12);
            orders.insert(order[0] * 100 + order[1] * 10 + order[2]);
        }
    CHECK(orders.size() == 6);  // every order comes
    // Two instances of another seed: another digest (the seed is the instance's).
    Services s;
    const raid::Branch* b = archivesBranch();
    if (!b) return;
    const auto f = still(2);
    raid::RaidRun x(s.ws(), *b, raid::kMaxInstancePlayers), y(s.ws(), *b, raid::kMaxInstancePlayers), z(s.ws(), *b, raid::kMaxInstancePlayers);
    x.setSeed(11);
    y.setSeed(11);
    z.setSeed(12);
    CHECK(x.begin(0, 1));
    CHECK(y.begin(0, 1));
    CHECK(z.begin(0, 1));
    for (int t = 0; t < 10; ++t) {
        x.step(f.data(), static_cast<int>(f.size()), 0);
        y.step(f.data(), static_cast<int>(f.size()), 0);
        z.step(f.data(), static_cast<int>(f.size()), 0);
    }
    CHECK(x.hash() == y.hash());
    CHECK(x.hash() != z.hash());
}

TEST_CASE("raid Archives: a register opens by its three mechanisms in the book's order, each at its hour; a wrong one jams them; never before its ambushes") {
    Services s;
    const raid::Branch* b = archivesBranch();
    if (!b) return;
    const uint32_t ambushes = bitsOf(*b, "ambush");
    const auto f = still(2);
    // Before its ambushes: its mechanisms do not answer.
    {
        raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
        run.setTest(adminTest(2, 0));
        run.setSeed(5);
        CHECK(run.begin(0, 1));
        CHECK(run.rules().sequences.size() == 2);
        if (run.rules().sequences.empty()) return;
        const raid::SequenceRules& q = run.rules().sequences[0];
        raid::RaidRun::SequenceView v = run.sequence(0);
        CHECK(!v.available);
        inRoom(run, q, 0);  // its zone awake (2.112): its clock runs while players are near
        CHECK(untilHour(run, 0, v.hours[0], 0, f));
        pull(run, q.levers[static_cast<size_t>(v.order[0])], 0, f);
        CHECK(run.sequence(0).step == 0);
        CHECK(!raid::Branch::done(run.localDone(), q.index));
    }
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(2, 0));
    run.setSeed(5);
    CHECK(run.begin(ambushes, 1));
    if (run.rules().sequences.empty()) return;
    const raid::SequenceRules& q = run.rules().sequences[0];
    raid::RaidRun::SequenceView v = run.sequence(0);
    CHECK(v.available);
    CHECK(!v.shared);
    CHECK(!v.open);
    CHECK(v.reading == 0);
    // Reading its book: a player at its lectern.
    run.world().playerAt(0).teleportTo({q.book.center().x, q.book.bottom()});
    run.step(f.data(), static_cast<int>(f.size()), ambushes);
    CHECK((run.sequence(0).reading & 1u) != 0);
    // The right mechanism at the wrong hour: it jams.
    CHECK(untilHour(run, 0, v.hours[0] + 1, ambushes, f));
    pull(run, q.levers[static_cast<size_t>(v.order[0])], ambushes, f);
    CHECK(run.sequence(0).step == 0);
    CHECK(run.sequence(0).sinceWrong < 10u);
    // Its first at its hour, then the wrong one: back to the start.
    CHECK(untilHour(run, 0, v.hours[0], ambushes, f));
    pull(run, q.levers[static_cast<size_t>(v.order[0])], ambushes, f);
    CHECK(run.sequence(0).step == 1);
    CHECK(untilHour(run, 0, v.hours[1], ambushes, f));
    pull(run, q.levers[static_cast<size_t>(v.order[2])], ambushes, f);
    CHECK(run.sequence(0).step == 0);
    // Each at its hour, in its order: the door opens, the register is replayed (once).
    for (int i = 0; i < 3; ++i) {
        CHECK(untilHour(run, 0, v.hours[i], ambushes, f));
        pull(run, q.levers[static_cast<size_t>(v.order[i])], ambushes, f);
        CHECK(run.sequence(0).step == i + 1);
    }
    v = run.sequence(0);
    CHECK(v.open);
    const auto* door = dynamic_cast<const DoorEntity*>(run.world().entity(q.door));
    CHECK(door && door->isOpen());
    CHECK(raid::Branch::done(run.localDone(), q.index));
    // Pulled again afterwards: a lever only, the door stays open.
    pull(run, q.levers[0], ambushes, f);
    CHECK(run.sequence(0).open);
    CHECK(door && door->isOpen());
    // The other register: not done by this one.
    CHECK(run.rules().sequences.size() == 2);
    if (run.rules().sequences.size() == 2) CHECK(!raid::Branch::done(run.localDone(), run.rules().sequences[1].index));
}

TEST_CASE("raid Archives: a register replayed by another group is transcribed — its order and hours shown without the book, its door still to open") {
    Services s;
    const raid::Branch* b = archivesBranch();
    if (!b) return;
    const uint32_t ambushes = bitsOf(*b, "ambush");
    const auto f = still(2);
    raid::RaidRun probe(s.ws(), *b, raid::kMaxInstancePlayers);
    CHECK(probe.begin(ambushes, 1));
    if (probe.rules().sequences.empty()) return;
    const int index = probe.rules().sequences[0].index;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(2, 0));
    run.setSeed(9);
    const uint32_t mask = ambushes | (1u << index);
    CHECK(run.begin(mask, 1));
    const raid::SequenceRules& q = run.rules().sequences[0];
    raid::RaidRun::SequenceView v = run.sequence(0);
    CHECK(v.shared);
    CHECK(!v.open);
    CHECK(v.reading == 0);
    const auto* door = dynamic_cast<const DoorEntity*>(run.world().entity(q.door));
    CHECK(door && !door->isOpen());
    inRoom(run, q, mask);  // in its room, away from its book
    CHECK(run.sequence(0).reading == 0);
    CHECK(run.sequence(0).shared);
    for (int i = 0; i < 3; ++i) {
        CHECK(untilHour(run, 0, v.hours[i], mask, f));
        pull(run, q.levers[static_cast<size_t>(v.order[i])], mask, f);
    }
    CHECK(run.sequence(0).open);
    CHECK(door && door->isOpen());
}
