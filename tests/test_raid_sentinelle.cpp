// Raid « L'Horloger » (docs/HORLOGER.md « Le Cadran Central et sa gardienne, la Sentinelle »): LA SENTINELLE, gardienne du
// Cadran Central, in its trial arena (data/raids/essais/sentinelle, tools/levelgen/raid_sentinelle.py) and its world's arena,
// her routine (game/raid/SentinelleRoutine): enormous, her health for 2 to 8 seats, the same digest on two computers; her
// hours (each announced by its numeral before it strikes, the law of a world each: the brambles under each player first, in
// order); « Elle vous observe » (from her phase 2: still players get the memory, then never the same law twice); noon (both
// hands joined: every safe cell held puts her back on time — stunned and bare —, none held: whoever is outside is struck);
// what the combat screen draws (textures only), the simulated players' tactic and their fight, her sheet, her sprites and
// arena the generators' output.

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
#include "game/raid/RaidBranch.h"
#include "game/raid/RaidRun.h"
#include "game/raid/RaidSheets.h"
#include "game/raid/RaidTest.h"
#include "game/raid/SentinelleRoutine.h"
#include "game/raid/bots/BossTactic.h"
#include "tests/TestFramework.h"
#include "ui/screens/Navigation.h"
#include "ui/screens/RaidSheetsScene.h"
#include "ui/widgets/UIContext.h"

using namespace cosmic;
using Law = raid::SentinelleRoutine::Law;

#ifdef _WIN32
#define COSMIC_SE_NULL "NUL"
#else
#define COSMIC_SE_NULL "/dev/null"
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
    const raid::Branch* b = raid::Branch::builtin("sentinelle");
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

const raid::SentinelleRoutine* routineOf(const raid::RaidRun& run) {
    return dynamic_cast<const raid::SentinelleRoutine*>(run.gigaboss().routine());
}

/// Her players spread on the floor of the dial, 340 px apart (never a pack), as far from her as the arena allows.
void spread(raid::RaidRun& run, int players) {
    const Enemy* b = bossOf(run);
    const raid::ArenaInfo& a = run.rules().arena;
    const float bx = b ? b->box.center().x : a.rect.center().x;
    const float span = 340.0f * static_cast<float>(players - 1);
    const float room = a.rect.w - 400.0f;
    // The side of the arena farther from her.
    const float x0 = bx > a.rect.center().x ? a.rect.x + 200.0f : std::max(a.rect.x + 200.0f, a.rect.x + room - span);
    for (int i = 0; i < players; ++i) run.world().playerAt(i).teleportTo({x0 + 340.0f * static_cast<float>(i), a.floor});
}

bool overlaps(const Rect& a, const Rect& b) {
    return a.x < b.right() - 0.5f && b.x < a.right() - 0.5f && a.y < b.bottom() - 0.5f && b.y < a.bottom() - 0.5f;
}
bool inside(const Rect& in, const Rect& out) {
    return in.x >= out.x - 0.5f && in.y >= out.y - 0.5f && in.right() <= out.right() + 0.5f && in.bottom() <= out.bottom() + 0.5f;
}

}  // namespace

TEST_CASE("raid Sentinelle: her sprites and her trial arena are their generators' output") {
    if (std::system("python3 -c \"import numpy, PIL\" > " COSMIC_SE_NULL " 2>&1") != 0) {
        std::printf("  (python3 + numpy + Pillow absents : vérification des générateurs de la Sentinelle sautée)\n");
        return;
    }
    CHECK(std::system("python3 tools/assetgen/characters/boss_o_sentinelle.py --check > " COSMIC_SE_NULL " 2>&1") == 0);
    CHECK(std::system("python3 tools/levelgen/raid_sentinelle.py --check > " COSMIC_SE_NULL " 2>&1") == 0);
}

TEST_CASE("raid Sentinelle: an enormous gigaboss for 8 in her dial, three phases, her own rules, her health for 2 to 8 seats") {
    Services s;
    const raid::Branch* b = lairBranch();
    const EnemyDefinition* def = s.content.enemy("sentinelle_cadran");
    CHECK(b != nullptr && def != nullptr);
    if (!b || !def) return;
    CHECK(def->isBoss);
    CHECK(def->phases.size() == 3);
    CHECK(def->raid == "horloger");
    CHECK(def->scale >= 2.4f);
    CHECK(def->size.x >= 180.0f && def->size.y >= 400.0f);
    CHECK(s.content.enemy("prime_sentinel") != nullptr);  // the Sentinelle Prime, a mini-boss of her world: another enemy, a distinct id
    for (const raid::Branch* x : raid::Branch::all()) CHECK(x != b);
    CHECK(raid::Branch::testableById("essai_sentinelle") == b);
    const raid::ZoneRules* z = b->zoneRules(kLair);
    CHECK(z != nullptr);
    if (!z) return;
    CHECK(z->gigaboss.present);
    CHECK(z->gigaboss.routine == "sentinelle");
    CHECK(z->gigaboss.vents.empty());  // no carapace: her hours are her defence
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

TEST_CASE("raid Sentinelle: 2 and 8 players, her fight gives the same digest on two computers") {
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
            const raid::SentinelleRoutine* rt = routineOf(x);
            CHECK(rt && rt->hoursStruck() > 0);  // her hours turning
        }
}

TEST_CASE("raid Sentinelle: each hour is announced by its numeral before it strikes — in order in phase 1, the brambles under each player first") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(8, 1));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 8));
    const auto f = still(8);
    std::vector<int> hours;
    int announced = -1, lastNext = 0, marksAtFirst = -1;
    bool early = true;
    for (int k = 0; k < 40 * kSimHz; ++k) {
        if (k % 60 == 0) spread(run, 8);
        run.step(f.data(), static_cast<int>(f.size()), 0);
        const raid::SentinelleRoutine* rt = routineOf(run);
        if (!rt) break;
        if (rt->nextHour() && !lastNext) {
            announced = k;
            CHECK(rt->strikeIn() == rt->announceSteps());
            CHECK(rt->announceSteps() >= kSimHz);  // at least a second to read it
            if (marksAtFirst < 0) marksAtFirst = static_cast<int>(rt->marked().size());
        }
        if (!rt->nextHour() && lastNext) {
            hours.push_back(rt->hour());
            early = early && k - announced >= kSimHz;  // struck only after its announce
        }
        lastNext = rt->nextHour();
    }
    CHECK(early);
    CHECK(hours.size() >= 4);
    if (hours.size() >= 4) {
        CHECK(hours[0] == 1);
        CHECK(hours[1] == 2);
        CHECK(hours[2] == 3);
        CHECK(hours[3] == 4);
    }
    CHECK(marksAtFirst == 8);  // I: « Les ronces », a column under each of the eight players
    CHECK(raid::SentinelleRoutine::lawOf(1) == Law::Ronces && raid::SentinelleRoutine::lawOf(7) == Law::Ronces);
    CHECK(raid::SentinelleRoutine::lawOf(2) == Law::Gel && raid::SentinelleRoutine::lawOf(3) == Law::Boucle);
    CHECK(raid::SentinelleRoutine::lawOf(4) == Law::Rebours && raid::SentinelleRoutine::lawOf(5) == Law::Memoire);
    CHECK(raid::SentinelleRoutine::lawOf(6) == Law::Instabilite && raid::SentinelleRoutine::lawOf(12) == Law::Midi);
}

TEST_CASE("raid Sentinelle: from her phase 2 she observes — players standing still get the memory, then never the same law twice") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(8, 2));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 8));
    const auto f = still(8);
    std::vector<Law> laws;
    std::vector<std::string> reasons;
    int lastNext = 0;
    for (int k = 0; k < 40 * kSimHz && laws.size() < 3; ++k) {
        if (k % 60 == 0) spread(run, 8);
        run.step(f.data(), static_cast<int>(f.size()), 0);
        const raid::SentinelleRoutine* rt = routineOf(run);
        if (!rt) break;
        CHECK(rt->observing());
        if (rt->nextHour() && !lastNext && rt->nextHour() != 12) {
            laws.push_back(rt->nextLaw());
            reasons.push_back(rt->reason());
        }
        lastNext = rt->nextHour();
    }
    CHECK(laws.size() >= 2);
    if (laws.size() >= 2) {
        CHECK(laws[0] == Law::Memoire);
        CHECK(reasons[0] == "Vous restez immobiles");
        CHECK(laws[1] != laws[0]);  // the same counter again: she changes law (the instability)
        CHECK(laws[1] == Law::Instabilite);
    }
}

namespace {

/// Her fight from phase 3 to the stroke of noon, her players on every safe cell (`hold`) or all away from them.
struct Noon {
    bool reached = false, exposed = false;
    int held = 0, hurt = 0;
};
Noon playNoon(Services& s, bool hold) {
    Noon out;
    const raid::Branch* b = lairBranch();
    if (!b) return out;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(8, 3, false));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 8));
    const auto f = still(8);
    for (int k = 0; k < 90 * kSimHz; ++k) {
        const raid::SentinelleRoutine* rt = routineOf(run);
        if (!rt) break;
        if (rt->noonOn()) {
            out.reached = true;
            const std::vector<int>& safe = rt->safeCells();
            CHECK(!safe.empty());
            int health = 0;
            for (int i = 0; i < 8; ++i) health += run.world().playerAt(i).health;
            for (int i = 0; i < 8 && !safe.empty(); ++i) {
                // On a safe cell (each one held), or on the cells farthest from every safe one.
                int cell = safe[static_cast<size_t>(i) % safe.size()];
                if (!hold) {
                    int far = 0, best = -1;
                    for (int c = 0; c < rt->cellCount(); ++c) {
                        int d = 99;
                        for (int sc : safe) d = std::min(d, std::abs(sc - c));
                        if (d > best) {
                            best = d;
                            far = c;
                        }
                    }
                    cell = far;
                }
                const Rect r = rt->cellFloor(cell);
                run.world().playerAt(i).teleportTo({r.center().x + static_cast<float>(i % 3 - 1) * 20.0f, r.bottom()});
            }
            run.step(f.data(), static_cast<int>(f.size()), 0);
            const raid::SentinelleRoutine* after = routineOf(run);
            if (after && !after->noonOn()) {
                // The stroke of noon.
                out.held = after->noonsHeld();
                out.exposed = run.gigaboss().stage() == raid::Gigaboss::Stage::Exposed;
                int now = 0;
                for (int i = 0; i < 8; ++i) now += run.world().playerAt(i).health;
                out.hurt = health - now;
                break;
            }
            continue;
        }
        if (k % 60 == 0) spread(run, 8);
        run.step(f.data(), static_cast<int>(f.size()), 0);
    }
    return out;
}

}  // namespace

TEST_CASE("raid Sentinelle: at noon both hands join — every safe cell held puts her back on time (stunned, bare); none held, whoever is outside is struck") {
    Services s;
    const Noon held = playNoon(s, true);
    CHECK(held.reached);
    CHECK(held.held == 1);
    CHECK(held.exposed);
    CHECK(held.hurt == 0);
    const Noon away = playNoon(s, false);
    CHECK(away.reached);
    CHECK(away.held == 0);
    CHECK(!away.exposed);
    CHECK(away.hurt > 0);
    std::printf("  midi : cases tenues → remise à l'heure ; aucune → %d cœurs perdus par le groupe\n", away.hurt);
}

TEST_CASE("raid Sentinelle: what the combat screen draws over her arena is textures only (her dial, her numerals, her marks, her hands, the cells)") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(8, 3));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 8));
    const auto f = still(8);
    std::map<std::string, int> clips;
    int clock = 0, hands = 0, zones = 0, other = 0;
    using K = raid::BossMark::Kind;
    for (int k = 0; k < 50 * kSimHz; ++k) {
        if (k % 240 == 0) spread(run, 8);
        run.step(f.data(), static_cast<int>(f.size()), 0);
        std::vector<raid::BossMark> marks;
        run.gigaboss().routine()->marks(run.world(), run.gigaboss(), marks);
        for (const raid::BossMark& m : marks) {
            if (m.kind == K::Clip) ++clips[m.clip];
            else if (m.kind == K::Clock) ++clock;
            else if (m.kind == K::Hand) ++hands;
            else if (m.kind == K::Zone) ++zones;  // the memory's and the frost's nappes (textured: markart::zone)
            else ++other;
        }
        std::vector<raid::BossLine> lines;
        run.gigaboss().routine()->lines(run.world(), run.gigaboss(), lines);
        CHECK(!lines.empty());
    }
    CHECK(other == 0);  // never a flat shape
    CHECK(clock > 0);
    CHECK(hands > 0);
    auto sheet = s.res.animation(run.rules().gigaboss.fx);  // its texture: tools/assetgen/characters/boss_o_sentinelle.py
    CHECK(sheet != nullptr);
    for (const char* c : {"chiffres", "case_sure", "case_alerte"}) {
        CHECK(clips[c] > 0);
        CHECK(sheet && sheet->clip(c) != nullptr);
    }
}

TEST_CASE("raid Sentinelle: the simulated players have her tactic — her marks read, the safe cells of noon held") {
    Services s;
    const raid::Branch* b = lairBranch();
    if (!b) return;
    auto tactic = raid::bots::BossTactic::make("sentinelle");
    CHECK(std::string(tactic->name()) == "La Sentinelle");
    raid::RaidRun run(s.ws(), *b, raid::kMaxInstancePlayers);
    run.setTest(adminTest(8, 3));
    CHECK(run.begin(0, kLair));
    CHECK(engage(run, 8));
    const auto f = still(8);
    bool marks = false, cells = false, unsafe = false;
    for (int k = 0; k < 60 * kSimHz; ++k) {
        if (k % 240 == 0) spread(run, 8);
        run.step(f.data(), static_cast<int>(f.size()), 0);
        raid::bots::BossView v;
        tactic->read(run, v);
        for (const auto& d : v.dangers) {
            marks = marks || (d.kind == raid::bots::Danger::Kind::Area && d.in > 0 && !d.unblockable);
            unsafe = unsafe || (d.kind == raid::bots::Danger::Kind::Area && d.unblockable);
        }
        cells = cells || !v.stations.empty();
    }
    CHECK(marks);
    CHECK(cells);
    CHECK(unsafe);
}

TEST_CASE("raid Sentinelle: 8 simulated players (Expert, invincible) hold the safe cells of noon and defeat her") {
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
    const raid::SentinelleRoutine* rt = nullptr;
    int k = 0;
    for (; k < 12 * 60 * kSimHz && session.run().gigaboss().stage() != raid::Gigaboss::Stage::Fallen; ++k) {
        session.step(InputFrame{});
        if (const auto* x = dynamic_cast<const raid::SentinelleRoutine*>(session.run().gigaboss().routine())) rt = x;
    }
    const bool fell = session.run().gigaboss().stage() == raid::Gigaboss::Stage::Fallen;
    std::printf("  la Sentinelle (joueurs simulés invincibles) : %s en %.0f s, %d heures, midi tenu %d fois sur %d\n", fell ? "vaincue" : "DEBOUT",
                static_cast<float>(k) / kSimHz, rt ? rt->hoursStruck() : 0, rt ? rt->noonsHeld() : 0, rt ? rt->noons() : 0);
    CHECK(fell);
    CHECK(rt && rt->noonsHeld() > 0);
    CHECK(session.run().takeReports().empty());
}

TEST_CASE("raid Sentinelle: her sheet — from real data, with phases, attacks, mechanisms and statistics") {
    ContentDatabase content;
    AchievementCatalog achievements;
    CosmeticCatalog cosmetics;
    content.reload();
    achievements.loadDefault();
    cosmetics.loadDefault();
    const raid::RaidSheets sheets = raid::loadRaidSheets(content, achievements, cosmetics);
    for (const std::string& p : sheets.problems) std::printf("  problème : %s\n", p.c_str());
    CHECK(sheets.problems.empty());
    const raid::GigabossSheet* g = sheets.find("sentinelle");
    CHECK(g != nullptr);
    if (!g) return;
    CHECK(sheets.ofEnemy("sentinelle_cadran") == g);
    CHECK(g->raid == "horloger");
    CHECK(g->phases.size() == 3);
    CHECK(g->mechanics.size() == 4);
    CHECK(g->stats.health.size() == 7);
    CHECK(g->weak.empty() && !g->bare.empty());  // no weak point comes out of her: bared whole at noon, the sheet says so
    for (const raid::SheetMechanic& m : g->mechanics) {
        CHECK(!m.phases.empty());
        CHECK(m.text.find('{') == std::string::npos);
    }
    auto in = [&](int phase, const char* name) {
        const auto& ms = g->phases[static_cast<size_t>(phase - 1)].mechanics;
        return std::find(ms.begin(), ms.end(), std::string(name)) != ms.end();
    };
    CHECK(in(1, "Les heures") && in(1, "Midi") && !in(1, "Elle vous observe"));
    CHECK(in(2, "Elle vous observe") && in(3, "Elle vous observe"));
}

TEST_CASE("raid Sentinelle: her sheet's fixed panels hold their texts at 1280 x 720 and 1920 x 1080, in French and in English") {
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
            const RaidSheetsLayout L = layoutRaidSheets(g->ui, s, "sentinelle");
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
                app.pushScene(makeRaidSheets(*g, "sentinelle", tab, true));  // the preview: no world event in a test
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
