// « Simuler un raid complet » (raid::RaidSimulation, docs/RAIDS.md §22, §40 and §41): the rules between the groups.
//
// * §41 (titan 16): ALWAYS seven groups, group k in branch k, never two in a branch; the raid's 14 to 56 players spread
//   over them (2 to 8 each, as even as possible).
// * A group whose branch's Gigaboss fell STAYS in its branch, « en attente »; it never goes to help a group that
//   is only slow or weakened. §42: 5 s after that fall its players SPECTATE (its instance no longer steps) until the
//   seventh falls, a call for help (a group wiped: they replace it) or the raid's defeat. It goes to another branch ONLY to replace a group wiped there (it takes the zone back
//   where that group fell, the branch's validated state kept). Nobody waiting: the zone waits.
// * A pair of objectives (each branch's zone 4, the Torse's plates) is done by ONE group split in two, both halves
//   within 3 s (raid::RaidRun); the simulated players split for it.
// * The seven Gigaboss fallen: every group still in play goes to the Cœur, each in its own instance, and the Cœur has
//   ONE health for all of them (each instance's part summed, never a bar per instance).
// * The raid lasts 60 minutes: the Cœur standing then, it is lost; every group wiped: lost at once.
//
// And the benches (measures, not checks): the full raid (COSMIC_RAID_SIM_BENCH), where each group is and what blocks it,
// with numbers; one zone of a branch (COSMIC_RAID_ZONE_BENCH), its plates and each player.

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/raid/AsterionHeartRoutine.h"
#include "game/raid/RaidBranch.h"
#include "game/raid/RaidRun.h"
#include "game/raid/RaidSimulation.h"
#include "game/raid/RaidTest.h"
#include "game/raid/RaidTestRelay.h"
#include "tests/TestFramework.h"

using namespace cosmic;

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

int envInt(const char* name, int fallback) {
    const char* v = std::getenv(name);
    return v && *v ? std::atoi(v) : fallback;
}

std::string clock(uint32_t tick) {
    const int s = static_cast<int>(tick / kSimHz);
    char buf[16];
    std::snprintf(buf, sizeof buf, "%d:%02d", s / 60, s % 60);
    return buf;
}

}  // namespace

TEST_CASE("raid simulation bench (§41): the full raid from the armories, where each group is and what blocks it (COSMIC_RAID_SIM_BENCH)") {
    // A measure, not a check (an hour of play): only with COSMIC_RAID_SIM_BENCH set. §41: always seven groups;
    // COSMIC_RAID_SIM_PLAYERS (35: 5 per group), COSMIC_RAID_SIM_SKILL (1: Confirmé), COSMIC_RAID_SIM_MINUTES (90: the
    // measure goes on past the raid's 60 min), COSMIC_RAID_SIM_INVINCIBLE (the simulated players invincible),
    // COSMIC_RAID_SIM_EVERY (seconds between two lines of each group, 120); raid 2: COSMIC_RAID_SIM_RAID (its catalogue id, asterion
    // by default: « horloger », its groups of 8 over its worlds).
    if (!std::getenv("COSMIC_RAID_SIM_BENCH")) {
        std::printf("  (mesure : COSMIC_RAID_SIM_BENCH=1)\n");
        return;
    }
    Svc s;
    raid::SimSetup setup;
    if (const char* r = std::getenv("COSMIC_RAID_SIM_RAID")) setup.raid = r;
    setup.players = envInt("COSMIC_RAID_SIM_PLAYERS", 35);
    setup.fullGroups = true;  // the menu's: every place played
    setup.minutes = 0;        // the measure goes on past the raid's 60 min (said at the end)
    setup.skill = static_cast<raid::BotSkill>(std::clamp(envInt("COSMIC_RAID_SIM_SKILL", 1), 0, 2));
    setup.botsInvincible = std::getenv("COSMIC_RAID_SIM_INVINCIBLE") != nullptr;
    setup.rescues = std::getenv("COSMIC_RAID_SIM_NORESCUE") == nullptr;
    raid::RaidSimulation sim(s.ws(), setup);
    CHECK(sim.begin());
    sim.watch(0);  // nobody seated: every group plays alone (its free seat played too)
    const uint32_t limit = static_cast<uint32_t>(envInt("COSMIC_RAID_SIM_MINUTES", 90)) * 60u * kSimHz;
    const uint32_t every = static_cast<uint32_t>(std::max(10, envInt("COSMIC_RAID_SIM_EVERY", 120))) * kSimHz;
    // Per group: the zone it is in (its lowest seat in play), since when, the longest stay in one zone, the zones reached.
    struct Track {
        int branch = -1, zone = -999;
        uint32_t since = 0, longest = 0;
        int longestZone = 0, longestBranch = 0;
        std::vector<std::string> path;
    };
    std::vector<Track> tracks;
    const auto t0 = std::chrono::steady_clock::now();
    std::set<std::pair<uint32_t, std::string>> printed;
    uint32_t fedTick = 0;
    while (!sim.heartFallen() && sim.tick() < limit) {
        sim.step(InputFrame{});
        // The feed keeps its last 60 lines: each new one printed once (its step and its text).
        for (const auto& e : sim.feed())
            if (e.tick >= fedTick && printed.insert({e.tick, e.text}).second) std::printf("    %7s  %s\n", clock(e.tick).c_str(), e.text.c_str());
        if (!sim.feed().empty()) fedTick = sim.feed().front().tick;
        tracks.resize(sim.groups().size());
        for (size_t i = 0; i < sim.groups().size(); ++i) {
            const auto& g = *sim.groups()[i];
            Track& t = tracks[i];
            const int zone = g.session->run().zone();
            if (g.branch != t.branch || zone != t.zone) {
                if (t.zone != -999 && sim.tick() - t.since > t.longest) {
                    t.longest = sim.tick() - t.since;
                    t.longestZone = t.zone;
                    t.longestBranch = t.branch;
                }
                const raid::Branch& br = *sim.branches()[static_cast<size_t>(g.branch)];
                t.path.push_back(clock(sim.tick()) + " " + br.part + ":" + std::to_string(zone));
                t.branch = g.branch;
                t.zone = zone;
                t.since = sim.tick();
            }
        }
        if (sim.tick() % every == 0) {
            std::printf("  ---- %s · %d / %d Gigaboss · %s %s %d %%\n", clock(sim.tick()).c_str(), sim.gigabossesDown(), sim.partCount(),
                        sim.branches().back()->gigaboss.c_str(), sim.heartFallen() ? "tombé" : sim.heartOpen() ? "ouvert" : "fermé", sim.heartTaken() / 100);
            for (size_t i = 0; i < sim.groups().size(); ++i) {
                const auto& g = *sim.groups()[i];
                const raid::RaidRun& run = g.session->run();
                int inPlay = 0, seats = 0;
                for (int seat = 0; seat < g.session->players(); ++seat) {
                    const GameWorld* w = run.worldOf(run.zoneOf(seat));
                    if (!w || seat >= w->teamSize() || w->member(seat).presence == GameWorld::Presence::Vacant) continue;
                    ++seats;
                    inPlay += w->member(seat).presence == GameWorld::Presence::Playing;
                }
                std::string zones;
                for (int z : run.zonesLoaded()) zones += (zones.empty() ? "" : ",") + std::to_string(z);
                std::printf("    %-10s %-13s zone %-2d (zones %s) depuis %s · %d/%d en jeu · %s%s · %s\n", g.name.c_str(),
                            sim.branches()[static_cast<size_t>(g.branch)]->part.c_str(), run.zone(), zones.c_str(),
                            clock(sim.tick() - tracks[i].since).c_str(), inPlay, seats, g.wiped ? "ÉLIMINÉ" : "",
                            g.waiting ? "EN ATTENTE" : "", g.session->bots().plan().c_str());
                // COSMIC_RAID_SIM_DETAIL=1 (every group): its plates and each player (where, what it thinks).
                if (std::getenv("COSMIC_RAID_SIM_DETAIL") && !g.wiped && !g.waiting) {
                    for (size_t c = 0; c < run.rules().coops.size(); ++c) {
                        const auto v = run.coop(c);
                        if (v.done) continue;
                        std::printf("        plaque %s : %d / %d, embuscades %d / %d\n", run.rules().coops[c].id.c_str(), v.on, v.need, v.ambushLeft, v.ambushTotal);
                    }
                    for (int seat = 0; seat < g.session->players(); ++seat) {
                        const GameWorld* w = run.worldOf(run.zoneOf(seat));
                        if (!w || seat >= w->teamSize() || w->member(seat).presence == GameWorld::Presence::Vacant) continue;
                        const auto& th = g.session->bots().thought(seat);
                        std::printf("        place %d zone %d (%.0f, %.0f) %d : %s · %s\n", seat, run.zoneOf(seat), w->playerAt(seat).feet().x, w->playerAt(seat).feet().y,
                                    static_cast<int>(w->member(seat).presence), th.intent.c_str(), th.move.c_str());
                    }
                }
            }
        }
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    const uint32_t minutes = static_cast<uint32_t>(raid::simRaidOf(setup.raid).minutes);  // its default format's (Asterion 60, raid 2 120)
    std::printf("  == %s en %s de jeu (%s %u min) · %d / %d Gigaboss · %s : %d %% ôtés · %zu groupes · %d morts · %d sauvetages · %.0f s de calcul\n",
                sim.heartFallen() ? "dernier combat gagné" : "PAS FINI", clock(sim.tick()).c_str(),
                sim.heartFallen() && sim.tick() <= minutes * 60u * kSimHz ? "victoire dans les" : "défaite à", minutes, sim.gigabossesDown(), sim.partCount(),
                sim.branches().back()->gigaboss.c_str(), sim.heartTaken() / 100, sim.groups().size(), sim.botDeaths(), sim.rescues(), ms / 1000.0);
    for (size_t i = 0; i < sim.groups().size(); ++i) {
        const auto& g = *sim.groups()[i];
        Track& t = tracks[i];
        if (sim.tick() - t.since > t.longest) {
            t.longest = sim.tick() - t.since;
            t.longestZone = t.zone;
            t.longestBranch = t.branch;
        }
        std::string path;
        for (const std::string& p : t.path) path += (path.empty() ? "" : " → ") + p;
        std::printf("  %-10s %s · morts %d · le plus long : %s dans %s:%d\n      %s\n", g.name.c_str(), g.wiped ? "ÉLIMINÉ" : g.waiting ? "EN ATTENTE" : "en jeu",
                    g.session->botDeaths(), clock(t.longest).c_str(), sim.branches()[static_cast<size_t>(t.longestBranch)]->part.c_str(), t.longestZone, path.c_str());
    }
}

TEST_CASE("raid zone bench (§40): one zone of a branch, 5 simulated players (Confirmé, invincible), its plates and each player every 10 s (COSMIC_RAID_ZONE_BENCH)") {
    // A measure (minutes of play): COSMIC_RAID_ZONE_PART (bras_droit), _NUMBER (7), _FROM (the zone it starts in: -1 the armory, its powers
    // chosen there), _SECONDS (600), _SEED (the simulated players' seed). The objectives before the zone are given as done.
    if (!std::getenv("COSMIC_RAID_ZONE_BENCH")) {
        std::printf("  (mesure : COSMIC_RAID_ZONE_BENCH=1)\n");
        return;
    }
    Svc s;
    const raid::Branch* b = raid::Branch::builtin(std::getenv("COSMIC_RAID_ZONE_PART") ? std::getenv("COSMIC_RAID_ZONE_PART") : "bras_droit");
    CHECK(b != nullptr);
    if (!b) return;
    const int zone = envInt("COSMIC_RAID_ZONE_NUMBER", 7);
    raid::RaidRun::Test t;
    t.on = true;
    t.invincible = true;
    t.players = 5;
    raid::TestSession session(s.ws(), *b, t);
    session.setAdminSeated(false);
    session.setFreeSeatPlayed(true);
    session.setBotsInvincible(true);
    session.setSkill(raid::BotSkill::Skilled);
    session.setBotSeed(static_cast<uint32_t>(envInt("COSMIC_RAID_ZONE_SEED", 0)));
    uint32_t state = 0;
    for (const raid::ObjectiveInfo& o : b->objectives)
        if (!o.optional && o.zone < zone && o.role != "gigaboss" && b->pairDone(o, state).empty()) state |= 1u << o.index;
    session.setBranchState(state);
    const int from = envInt("COSMIC_RAID_ZONE_FROM", zone);
    CHECK(session.begin(from));
    bool arrived = from == zone;
    const int secs = envInt("COSMIC_RAID_ZONE_SECONDS", 600);
    for (int k = 0; k < secs * kSimHz; ++k) {
        session.step(InputFrame{});
        state |= session.run().localDone();
        session.setBranchState(state);
        if (k % (10 * kSimHz) == 0) {
            raid::RaidRun& r = session.run();
            std::printf("t=%3d zone %d plan « %s »\n", k / kSimHz, r.zone(), session.bots().plan().c_str());
            for (size_t c = 0; c < r.rules().coops.size(); ++c) {
                const auto v = r.coop(c);
                std::printf("   coop %s on %d need %d done %d ambush %d (%d/%d) rect %.0f,%.0f\n", r.rules().coops[c].id.c_str(), v.on, v.need, v.done, v.ambush, v.ambushLeft,
                            v.ambushTotal, r.rules().coops[c].rect.x, r.rules().coops[c].rect.y);
            }
            const GameWorld& w = r.world();
            for (int seat = 0; seat < w.teamSize(); ++seat) {
                const auto& th = session.bots().thought(seat);
                const Player& pl = w.playerAt(seat);
                const auto& bb = session.bots().bots()[static_cast<size_t>(seat)];
                std::printf("   seat %d at %.0f,%.0f pres %d st %d gr %d lad %d v %.0f,%.0f task %d goal %.0f,%.0f gnode %d path %zu at %zu still %d noprog %d lost %d held %x : %s · %s\n",
                            seat, pl.feet().x, pl.feet().y, static_cast<int>(w.member(seat).presence), static_cast<int>(pl.state()), pl.grounded(), pl.onLadder, pl.vel.x,
                            pl.vel.y, static_cast<int>(bb.task), bb.goal.x, bb.goal.y, bb.goalNode, bb.path.size(), bb.at, bb.still, bb.noProgress, bb.lost,
                            session.frames()[static_cast<size_t>(seat)].held, th.intent.c_str(), th.move.c_str());
            }
        }
        if (!arrived && session.run().zone() == zone) {
            arrived = true;
            std::printf("arrived in zone %d at %d s\n", zone, k / kSimHz);
        }
        if (arrived && session.run().zone() != zone) {
            std::printf("left to zone %d at %d s\n", session.run().zone(), k / kSimHz);
            break;
        }
    }
}

namespace {

int branchOf(const raid::RaidSimulation& sim, const std::string& part) {
    for (size_t b = 0; b < sim.branches().size(); ++b)
        if (sim.branches()[b]->part == part) return static_cast<int>(b);
    return -1;
}

/// Puts every player of group `g` down at once (all its zones): the group is wiped at the next step.
void wipeGroup(raid::RaidSimulation& sim, int g) {
    raid::RaidRun& run = sim.group(g).session->run();
    for (int z : run.zonesLoaded()) {
        GameWorld* w = run.worldOf(z);
        if (!w) continue;
        for (int seat = 0; seat < w->teamSize(); ++seat) {
            if (w->member(seat).presence != GameWorld::Presence::Playing) continue;
            GameWorld::PlayerScope sc(*w, seat);
            w->playerAt(seat).kill(*w);
        }
    }
}

}  // namespace

namespace {

/// No branch ever has two groups in play (§41: one group per branch; the heart apart, every group in its own instance).
bool oneGroupPerBranch(const raid::RaidSimulation& sim) {
    std::vector<int> per(sim.branches().size(), 0);
    for (const auto& g : sim.groups())
        if (!g->wiped && g->branch != sim.heartIndex()) ++per[static_cast<size_t>(g->branch)];
    for (int n : per)
        if (n > 1) return false;
    return true;
}

}  // namespace

TEST_CASE("raid simulation (§41): always seven groups, group k in branch k, 2 to 8 each as even as possible (14 and 56 players); never two in a branch") {
    Svc s;
    for (const int players : {14, 20, 56}) {
        raid::SimSetup setup;
        setup.players = players;
        setup.fullGroups = true;
        raid::RaidSimulation sim(s.ws(), setup);
        CHECK(sim.begin());
        sim.watch(0);
        CHECK(sim.groups().size() == 7u);
        int total = 0, lo = 99, hi = 0;
        for (int k = 0; k < 7; ++k) {
            const auto& g = sim.group(k);
            CHECK(g.branch == k);
            CHECK(g.seats == g.session->players());
            total += g.seats;
            lo = std::min(lo, g.seats);
            hi = std::max(hi, g.seats);
        }
        CHECK(total == players);
        CHECK(hi - lo <= 1);
        CHECK(lo >= 2);
        CHECK(hi <= 8);
        // Some seconds of play (every group out of its armory): still seven, one per branch, nobody moved.
        for (int t = 0; t < 20 * kSimHz; ++t) {
            sim.step(InputFrame{});
            if (t % kSimHz == 0) CHECK(oneGroupPerBranch(sim));
        }
        CHECK(sim.groups().size() == 7u);
        for (int k = 0; k < 7; ++k) CHECK(sim.group(k).moves == 0);
        std::printf("  %d joueurs : 7 groupes de %d à %d\n", players, lo, hi);
    }
    // Out of bounds: 14 to 56.
    raid::SimSetup few;
    few.players = 3;
    raid::RaidSimulation small(s.ws(), few);
    CHECK(small.setup().players == 14);
    raid::SimSetup many;
    many.players = 99;
    raid::RaidSimulation big(s.ws(), many);
    CHECK(big.setup().players == 56);
}

TEST_CASE("raid run (§41): a pair is done by ONE group, both halves within 3 s; a half alone closes again; the other half validated: it completes alone") {
    Svc s;
    const raid::Branch* b = raid::Branch::builtin("bras_droit");
    CHECK(b != nullptr);
    if (!b) return;
    const int west = b->objectiveIndex("forge_soufflet_ouest"), east = b->objectiveIndex("forge_soufflet_est");
    CHECK(west >= 0 && east >= 0);
    uint32_t before = 0;  // every objective before the Coude-forge (zone 4), as done by the group
    for (const raid::ObjectiveInfo& o : b->objectives)
        if (!o.optional && o.zone < 4 && o.role != "gigaboss") before |= 1u << o.index;
    auto hit = [&](raid::TestSession& t, const char* id) {
        GameWorld* w = t.run().worldOf(4);
        CHECK(w != nullptr);
        if (!w) return;
        std::string source;
        for (const raid::ZoneObjective& zo : t.run().rulesOf(4)->objectives)
            if (zo.index == (std::string(id) == "west" ? west : east)) source = zo.source;
        LevelEntity* e = w->entity(source);
        CHECK(e != nullptr);
        if (e) e->onPowerHit(*w, "wave", e->box);
    };
    auto session = [&] {
        raid::RaidRun::Test test;
        test.on = true;
        test.invincible = true;
        test.players = 1;  // only the administrator's seat, idle (no simulated player who would hit a half itself)
        auto t = std::make_unique<raid::TestSession>(s.ws(), *b, test);
        t->setAdminSeated(true);  // in play, no key (its autopilot only after 15 s: the test lasts 6)
        t->setBranchState(before);
        CHECK(t->begin(4));
        return t;
    };
    {
        // One half alone: armed for 3 s, nothing counted; then it closes again (its receptor off: hit again, it arms again).
        auto t = session();
        for (int k = 0; k < 10; ++k) t->step(InputFrame{});
        hit(*t, "west");
        t->step(InputFrame{});
        CHECK(((t->run().pairArmed() >> west) & 1u) != 0);
        CHECK((t->run().localDone() & ((1u << west) | (1u << east))) == 0u);
        CHECK(t->run().pairStepsLeft(west) > 0);
        for (int k = 0; k < 3 * kSimHz + 2; ++k) t->step(InputFrame{});
        CHECK(t->run().pairArmed() == 0u);
        CHECK((t->run().localDone() & (1u << west)) == 0u);
        bool late = false;
        for (const raid::Alert& a : t->run().alerts()) late = late || a.text.find("Trop tard") != std::string::npos;
        CHECK(late);
        // Both now, 2,5 s apart: both done, by this group.
        hit(*t, "west");
        t->step(InputFrame{});
        CHECK(((t->run().pairArmed() >> west) & 1u) != 0);  // the receptor was off again: it armed again
        for (int k = 0; k < 300; ++k) t->step(InputFrame{});
        hit(*t, "east");
        t->step(InputFrame{});
        CHECK((t->run().localDone() & (1u << west)) != 0u);
        CHECK((t->run().localDone() & (1u << east)) != 0u);
        CHECK(t->run().pairArmed() == 0u);
    }
    {
        // The other half validated for the branch already (a raid of before): this one completes alone.
        auto t = session();
        t->setBranchState(before | (1u << west));
        for (int k = 0; k < 10; ++k) t->step(InputFrame{});
        hit(*t, "east");
        t->step(InputFrame{});
        CHECK((t->run().localDone() & (1u << east)) != 0u);
    }
}

TEST_CASE("raid bots (§41): the group splits on a pair — both bellows of the Coude-forge at the same time, by two simulated players") {
    Svc s;
    const raid::Branch* b = raid::Branch::builtin("bras_droit");
    CHECK(b != nullptr);
    if (!b) return;
    const int west = b->objectiveIndex("forge_soufflet_ouest"), east = b->objectiveIndex("forge_soufflet_est");
    uint32_t state = 0;
    for (const raid::ObjectiveInfo& o : b->objectives)
        if (!o.optional && o.zone < 4 && o.role != "gigaboss") state |= 1u << o.index;
    for (const int players : {2, 4}) {
        raid::RaidRun::Test test;
        test.on = true;
        test.invincible = true;
        test.players = players;
        raid::TestSession t(s.ws(), *b, test);
        t.setAdminSeated(false);
        t.setFreeSeatPlayed(true);
        t.setBotsInvincible(true);
        t.setSkill(raid::BotSkill::Skilled);
        t.setBranchState(state);
        CHECK(t.begin(4));
        uint32_t doneAt = 0;
        for (uint32_t k = 0; k < 240u * kSimHz && !doneAt; ++k) {
            t.step(InputFrame{});
            if ((t.run().localDone() >> west & 1u) && (t.run().localDone() >> east & 1u)) doneAt = t.run().tick();
        }
        std::printf("  %d joueurs simulés : les deux soufflets ensemble en %.1f s\n", players, doneAt / static_cast<double>(kSimHz));
        CHECK(doneAt > 0);
    }
}

TEST_CASE("raid simulation (§41): a group whose Gigaboss fell waits in its branch; it leaves only to replace a wiped group, where it fell; nobody waiting: the zone waits") {
    Svc s;
    {
        // Nobody waits: the wiped group's zone stays to take, no new players appear, nobody moves.
        raid::SimSetup setup;
        setup.players = 14;
        setup.invincible = false;
        raid::RaidSimulation sim(s.ws(), setup);
        CHECK(sim.begin());
        sim.watch(0);
        for (int t = 0; t < kSimHz; ++t) sim.step(InputFrame{});
        wipeGroup(sim, 1);
        for (int t = 0; t < 3 * kSimHz; ++t) sim.step(InputFrame{});
        CHECK(sim.group(1).wiped);
        CHECK(sim.vacancies().size() == 1u);
        CHECK(sim.groups().size() == 7u);
        for (int k = 0; k < 7; ++k) CHECK(sim.group(k).moves == 0);
        CHECK(sim.outcome() == raid::RaidSimulation::Outcome::Running);
    }
    raid::SimSetup setup;
    setup.players = 21;
    setup.invincible = false;
    setup.given = {"crane"};  // Skullmaw given as fallen: the Crâne's group has nothing left to do from the start
    raid::RaidSimulation sim(s.ws(), setup);
    CHECK(sim.begin());
    sim.watch(0);
    const int crane = branchOf(sim, "crane"), brasDroit = branchOf(sim, "bras_droit");
    CHECK(sim.group(2).branch == brasDroit);
    // 30 s: the Crâne's group waits there (« en attente »), every other branch is slower: nobody moves (never a help).
    for (int t = 0; t < 30 * kSimHz; ++t) {
        sim.step(InputFrame{});
        if (t % kSimHz == 0) CHECK(oneGroupPerBranch(sim));
    }
    CHECK(sim.group(0).waiting);
    CHECK(sim.group(0).spectating);  // §42: its players watch the others (its instance no longer steps)
    CHECK(sim.group(0).branch == crane);
    for (int k = 0; k < 7; ++k) CHECK(sim.group(k).moves == 0);
    bool told = false;
    for (const auto& e : sim.feed()) told = told || e.text.find("SPECTATEURS · Groupe 1 a fini la branche") == 0;
    CHECK(told);
    // The Bras droit's group out of its armory, in its first zone, then wiped.
    int t = 0;
    for (; t < 90 * kSimHz; ++t) {
        sim.step(InputFrame{});
        const int z = sim.group(2).session->run().zone();
        if (z >= 1 && z != raid::kLairArmory) break;
    }
    CHECK(t < 90 * kSimHz);
    wipeGroup(sim, 2);
    int wipedZone = -1;
    for (int k = 0; k < 5 * kSimHz && wipedZone < 0; ++k) {
        sim.step(InputFrame{});
        if (sim.group(2).wiped) wipedZone = sim.group(2).session->run().wipedZone();
    }
    CHECK(wipedZone >= 1);
    for (int k = 0; k < kSimHz; ++k) sim.step(InputFrame{});  // the next dispatch (twice a second)
    // The waiting group replaced it, where it fell, with the branch's validated state; the others never moved.
    const raid::RaidSimulation::Group& g = sim.group(0);
    CHECK(g.branch == brasDroit);
    CHECK(!g.waiting);
    CHECK(!g.spectating);  // §42: the call for help ends its spectator mode
    CHECK(g.relieves == 3);
    CHECK(g.moves == 1);
    CHECK(g.session->run().zone() == wipedZone);
    CHECK(g.session->branchState() == sim.mask(brasDroit));
    CHECK(g.seats == 3);  // it keeps its size
    CHECK(sim.vacancies().empty());
    CHECK(sim.groups().size() == 7u);  // no group from nowhere
    CHECK(oneGroupPerBranch(sim));
    for (int k = 1; k < 7; ++k)
        if (k != 2) CHECK(sim.group(k).moves == 0);
    told = false;
    for (const auto& e : sim.feed()) told = told || e.text.find("APPEL À L'AIDE · Groupe 3, éliminé dans") == 0;
    CHECK(told);
}

TEST_CASE("raid simulation (§41): defeat — « temps écoulé » at the end of its minutes with the Cœur standing, « tous les groupes éliminés » at once") {
    Svc s;
    {
        raid::SimSetup setup;
        setup.players = 14;
        setup.minutes = 1;  // the standard raid lasts 60; one minute here
        raid::RaidSimulation sim(s.ws(), setup);
        CHECK(sim.begin());
        CHECK(sim.deadline() == 60u * kSimHz);
        sim.watch(0);
        for (int t = 0; t < 61 * kSimHz; ++t) sim.step(InputFrame{});
        CHECK(sim.outcome() == raid::RaidSimulation::Outcome::DefeatTime);
        CHECK(sim.endedAt() == 60u * kSimHz);
        const uint32_t frozen = sim.group(0).session->run().tick();
        sim.step(InputFrame{});
        CHECK(sim.group(0).session->run().tick() == frozen);  // the raid is over: no group steps any more
        bool told = false;
        for (const auto& e : sim.feed()) told = told || e.text.find("DÉFAITE · Temps écoulé") == 0;
        CHECK(told);
        // The standard raid: 60 minutes.
        raid::SimSetup standard;
        CHECK(standard.minutes == 60);
    }
    {
        raid::SimSetup setup;
        setup.players = 14;
        setup.invincible = false;
        raid::RaidSimulation sim(s.ws(), setup);
        CHECK(sim.begin());
        sim.watch(0);
        for (int t = 0; t < kSimHz; ++t) sim.step(InputFrame{});
        for (int k = 0; k < 6; ++k) wipeGroup(sim, k);
        for (int t = 0; t < kSimHz; ++t) sim.step(InputFrame{});
        CHECK(sim.outcome() == raid::RaidSimulation::Outcome::Running);  // one group still plays
        // The last one (a blow may not land while its player is between two states: again until it falls).
        for (int tries = 0; tries < 20 && !sim.group(6).wiped; ++tries) {
            wipeGroup(sim, 6);
            for (int t = 0; t < kSimHz / 4; ++t) sim.step(InputFrame{});
        }
        CHECK(sim.group(6).wiped);
        CHECK(sim.outcome() == raid::RaidSimulation::Outcome::DefeatWiped);
        bool told = false;
        for (const auto& e : sim.feed()) told = told || e.text.find("DÉFAITE · Tous les groupes sont éliminés") == 0;
        CHECK(told);
    }
}

TEST_CASE("raid simulation (§41): the seven fallen, every group alive goes to the Cœur, each in its own instance; ONE health: every instance's part summed, given to the others") {
    Svc s;
    raid::SimSetup setup;
    setup.players = 21;  // seven groups of 3
    setup.lairs = true;  // the heart's arena
    setup.botsInvincible = true;
    setup.given = {"crane", "bras_gauche", "bras_droit", "torse", "abdomen", "jambe_gauche", "jambe_droite"};
    raid::RaidSimulation sim(s.ws(), setup);
    CHECK(sim.begin());
    sim.watch(0);
    sim.step(InputFrame{});
    CHECK(sim.heartOpen());
    CHECK(sim.gigabossesDown() == 7);
    for (int g = 0; g < 7; ++g) {
        CHECK(sim.group(g).branch == sim.heartIndex());
        CHECK(!sim.group(g).waiting);
    }
    // Every instance in the fight (its heart awake).
    auto engaged = [&](int g) {
        const raid::RaidRun& r = sim.group(g).session->run();
        return r.heartRoutine() != nullptr && r.lairGigaboss().engaged();
    };
    auto all = [&] {
        for (int g = 0; g < 7; ++g)
            if (!engaged(g)) return false;
        return true;
    };
    int t = 0;
    for (; t < 120 * kSimHz && !all(); ++t) sim.step(InputFrame{});
    CHECK(t < 120 * kSimHz);
    if (!all()) return;
    // Two instances strike hard (12 % and 15 % of its health): the shared phase passes 25 % for everyone.
    auto strike = [&](int g, float share) {
        raid::RaidRun& r = sim.group(g).session->run();
        GameWorld& w = r.world();
        const Enemy* heart = r.lairGigaboss().boss(w);
        CHECK(heart != nullptr);
        if (Enemy* b = heart ? w.findEnemy(heart->uid()) : nullptr) b->wound(w, share * b->maxHp());
    };
    strike(0, 0.12f);
    strike(1, 0.15f);
    for (int k = 0; k < 3; ++k) sim.step(InputFrame{});
    int sum = 0;
    for (int g = 0; g < 7; ++g) sum += sim.group(g).session->run().heartRoutine()->own();
    std::printf("  le Cœur à sept instances : ôté %d (somme des parts %d), phase partagée %d\n", sim.heartTaken(), sum, sim.heartPhase());
    CHECK(sim.heartTaken() == std::min(raid::kHeartUnits, sum));  // one health: the parts summed
    CHECK(sim.heartTaken() >= 2700);
    CHECK(sim.heartPhase() == 2);
    for (int g = 0; g < 7; ++g) {
        const raid::AsterionHeartRoutine& hr = *sim.group(g).session->run().heartRoutine();
        // What each instance shows is that same health (its part and the others'), within a step of blows.
        CHECK(std::abs(hr.remaining() - (raid::kHeartUnits - sim.heartTaken())) <= 60);
        CHECK(std::abs(hr.others() - (sim.heartTaken() - hr.own())) <= 60);
    }
    // An instance that struck nothing has its heart at the shared phase too (never above it).
    const raid::RaidRun& third = sim.group(2).session->run();
    const Enemy* b = third.lairGigaboss().boss(third.world());
    CHECK(b != nullptr);
    if (b) CHECK(b->phaseIndex() + 1 >= 2);
}

namespace {

/// The gigaboss of group `g`'s lair (engaged first): wounded beyond its health until its branch's fall is validated.
bool felled(raid::RaidSimulation& sim, int g, int branch, uint32_t limit) {
    for (uint32_t t = 0; t < limit && !sim.gigabossDown(branch); ++t) {
        raid::RaidRun& r = sim.group(g).session->run();
        if (t % kSimHz == 0 && r.lairGigaboss().engaged())
            if (const Enemy* b = r.lairGigaboss().boss(r.world()))
                if (Enemy* e = r.world().findEnemy(b->uid()); e && e->alive()) e->wound(r.world(), e->maxHp() * 2.0f);
        sim.step(InputFrame{});
    }
    return sim.gigabossDown(branch);
}

}  // namespace

TEST_CASE("raid simulation (§42): a group that finishes first spectates (its instance stops, the administrator's place kept), answers a call for help, then goes to the Cœur with the seven; the raid ends") {
    // The measure of docs/RAIDS.md §42: five Gigaboss given as fallen (their groups finish at once), the Bras droit and the
    // Jambe droite still standing, the simulated players invincible; group 3 wiped by the test; each step printed.
    Svc s;
    raid::SimSetup setup;
    setup.players = 21;  // seven groups of 3
    setup.lairs = true;  // each branch at its lair
    setup.invincible = false;
    setup.botsInvincible = true;
    setup.given = {"crane", "bras_gauche", "torse", "abdomen", "jambe_gauche"};
    raid::RaidSimulation sim(s.ws(), setup);
    CHECK(sim.begin());
    CHECK(sim.seated());  // the administrator in group 1 (the Crâne): it finished, given
    const int brasDroit = branchOf(sim, "bras_droit"), jambeDroite = branchOf(sim, "jambe_droite");
    auto at = [&](const char* what) { std::printf("  %7s  %s\n", clock(sim.tick()).c_str(), what); };
    // 2 s: finished, not yet spectators (they see the fall); 6 s: spectators, their instances no longer step.
    for (int t = 0; t < 2 * kSimHz; ++t) sim.step(InputFrame{});
    CHECK(sim.group(0).waiting);
    CHECK(!sim.group(0).spectating);
    for (int t = 0; t < 4 * kSimHz; ++t) sim.step(InputFrame{});
    for (int k : {0, 1, 3, 4, 5}) {
        CHECK(sim.group(k).waiting);
        CHECK(sim.group(k).spectating);
    }
    CHECK(!sim.group(2).spectating);
    CHECK(!sim.group(6).spectating);
    CHECK((sim.playing() == std::vector<int>{2, 6}));
    // The administrator spectates with their group: their place kept there, no seat played.
    CHECK(!sim.seated());
    CHECK(sim.home() == 0);
    CHECK(sim.place() == 0);
    CHECK(!sim.join(0));  // nothing to play in a spectating group
    at("groupes 1, 2, 4, 5 et 6 spectateurs (leur Gigaboss tombé) ; l'administrateur garde sa place dans le groupe 1");
    const uint32_t frozen = sim.group(1).session->run().tick();
    for (int t = 0; t < kSimHz; ++t) sim.step(InputFrame{});
    CHECK(sim.group(1).session->run().tick() == frozen);  // nothing more is played there
    // They watch another group (the screen's choice): the place stays kept.
    sim.watch(2);
    CHECK(sim.viewed() == 2);
    CHECK(sim.home() == 0);
    // Group 3 (the Bras droit) wiped: its call for help, answered by the finished group that waited the longest (group 1:
    // all five finished at the same step, the lowest number), whole, where it fell; the administrator plays again with it.
    wipeGroup(sim, 2);
    for (int k = 0; k < 2 * kSimHz && !sim.group(2).wiped; ++k) sim.step(InputFrame{});
    CHECK(sim.group(2).wiped);
    at("groupe 3 éliminé dans l'antre de Pyroclast : appel à l'aide");
    for (int k = 0; k < kSimHz; ++k) sim.step(InputFrame{});
    const raid::RaidSimulation::Group& g1 = sim.group(0);
    CHECK(g1.branch == brasDroit);
    CHECK(!g1.waiting);
    CHECK(!g1.spectating);
    CHECK(g1.relieves == 3);
    CHECK(sim.seated());
    CHECK(sim.viewed() == 0);
    CHECK(sim.home() == -1);
    for (int k : {1, 3, 4, 5}) CHECK(sim.group(k).spectating);  // the others still watch
    CHECK(oneGroupPerBranch(sim));
    bool told = false;
    for (const auto& e : sim.feed()) told = told || e.text.find("APPEL À L'AIDE · Groupe 3, éliminé dans") == 0;
    CHECK(told);
    at("groupe 1 répond : il quitte le mode spectateur et reprend l'antre de Pyroclast (l'administrateur avec lui)");
    // The two last Gigaboss fall (the test wounds them): the seventh opens the Cœur, every group still in play goes there,
    // the spectators too, each in its own instance.
    CHECK(felled(sim, 0, brasDroit, 300u * kSimHz));
    at("Pyroclast tombe (groupe 1) : 6 / 7");
    CHECK(sim.gigabossesDown() == 6);
    CHECK(felled(sim, 6, jambeDroite, 300u * kSimHz));
    at("Titanus tombe (groupe 7) : 7 / 7, le Cœur s'ouvre");
    CHECK(sim.heartOpen());
    for (int k = 0; k < 7; ++k) {
        if (k == 2) continue;  // wiped
        CHECK(sim.group(k).branch == sim.heartIndex());
        CHECK(!sim.group(k).spectating);
    }
    CHECK(sim.seated());
    CHECK(sim.viewed() == 0);
    // The raid ends: the Cœur wounded by the test in group 1's instance, its shared health gone: the victory.
    for (uint32_t t = 0; t < 240u * kSimHz && sim.outcome() == raid::RaidSimulation::Outcome::Running; ++t) {
        raid::RaidRun& r = sim.group(0).session->run();
        if (t % kSimHz == 0 && r.heartRoutine() && r.lairGigaboss().engaged())
            if (const Enemy* b = r.lairGigaboss().boss(r.world()))
                if (Enemy* e = r.world().findEnemy(b->uid()); e && e->alive()) e->wound(r.world(), e->maxHp() * 0.3f);
        sim.step(InputFrame{});
    }
    at(sim.heartFallen() ? "le Cœur tombe : victoire, le raid est fini" : "le Cœur debout");
    CHECK(sim.outcome() == raid::RaidSimulation::Outcome::Victory);
    for (const auto& e : sim.feed()) std::printf("    %7s  %s\n", clock(e.tick).c_str(), e.text.c_str());
}

TEST_CASE("raid simulation (§42): spectators until the defeat — the time over while a finished group watches") {
    Svc s;
    raid::SimSetup setup;
    setup.players = 14;
    setup.minutes = 1;
    setup.given = {"crane"};
    raid::RaidSimulation sim(s.ws(), setup);
    CHECK(sim.begin());
    sim.watch(1);
    for (int t = 0; t < 61 * kSimHz; ++t) sim.step(InputFrame{});
    CHECK(sim.group(0).spectating);
    CHECK(sim.outcome() == raid::RaidSimulation::Outcome::DefeatTime);
}

TEST_CASE("raid simulation (§42): a relayed test keeps the administrator's place in their spectating group (the relay still places them there); joining another group leaves it") {
    Svc s;
    raid::SimSetup setup;
    setup.players = 14;
    setup.given = {"crane"};
    raid::RaidSimulation sim(s.ws(), setup);
    CHECK(sim.begin());
    coopnet::TestSeats seats;
    seats[0] = {0, 0, 0};  // the relay: the administrator on group 1's free place, all along
    const std::vector<InputFrame> frames(coopnet::kMaxPlayers, InputFrame{});
    for (int t = 0; t < 7 * kSimHz; ++t) raid::stepRelayed(sim, frames, seats);
    CHECK(sim.group(0).spectating);
    CHECK(!sim.seated());
    CHECK(sim.home() == 0);  // never joined again (« refused for a spectating group »), never lost
    CHECK(sim.place() == 0);
    seats[0] = {2, 0, 0};  // the administrator joins group 3 (its free place)
    raid::stepRelayed(sim, frames, seats);
    CHECK(sim.seated());
    CHECK(sim.viewed() == 2);
    CHECK(sim.home() == -1);
}

// ---------------------------------------------------------------- raid 2 « L'Horloger » (docs/HORLOGER.md §22)

TEST_CASE("raid simulation (raid 2): the catalogue's groups — groups of 8 complete over the six worlds; Asterion's seven unchanged") {
    CHECK(raid::simGroupSizes(52, 6, 8) == std::vector<int>({8, 8, 8, 8, 8, 8, 4}));
    CHECK(raid::simGroupSizes(16, 6, 8) == std::vector<int>({8, 8}));
    CHECK(raid::simGroupSizes(35, 7, 0) == std::vector<int>({5, 5, 5, 5, 5, 5, 5}));
    CHECK(raid::simGroupSizes(16, 7, 0) == std::vector<int>({3, 3, 2, 2, 2, 2, 2}));
    const raid::SimRaid a = raid::simRaidOf("asterion");
    CHECK(a.parts.size() == 7);
    CHECK(a.final != nullptr && a.final->part == raid::kHeartPart);
    CHECK(!a.move && a.groupSize == 0 && a.minPlayers == raid::SimSetup::kMinPlayers && a.maxPlayers == raid::SimSetup::kMaxPlayers);
    CHECK(a.minutes == 60);
    const raid::SimRaid h = raid::simRaidOf("horloger");
    CHECK(h.parts.size() == 6);
    for (const raid::Branch* b : h.parts) CHECK(b->horloger() && !b->trial() && !b->isFinal());
    CHECK(h.final != nullptr && h.final->part == raid::kInnommePart);
    CHECK(h.move && h.groupSize == 8 && h.minPlayers == 8 && h.maxPlayers == 56);
    CHECK(h.minutes == 120);  // docs/HORLOGER.md §1: the raid lasts 2 h
    CHECK(h.groups(3) == std::vector<int>({8}));  // its bounds: 8 at least
    Svc s;
    raid::SimSetup setup;
    setup.raid = "horloger";
    setup.players = 52;
    setup.minutes = 0;
    raid::RaidSimulation sim(s.ws(), setup);
    CHECK(sim.begin());
    CHECK(sim.moves());
    CHECK(sim.partCount() == 6 && sim.heartIndex() == 6);
    CHECK(sim.groups().size() == 7);
    for (int k = 0; k < static_cast<int>(sim.groups().size()); ++k) {
        CHECK(sim.group(k).branch == k % 6);  // the worlds in the order of the hours, the seventh group with the first
        CHECK(sim.group(k).seats == (k < 6 ? 8 : 4));
    }
    CHECK(sim.seated() && sim.viewed() == 0);
}

TEST_CASE("raid simulation (Horloger 6): every world started (seven groups), a world's guardian fallen, its group spectates (never another world on its own); it relieves a wiped group, even while others play in that world") {
    // docs/HORLOGER.md §22: the same rules between the groups as Asterion's. Before (Horloger 5), a group whose guardian fell went
    // to the world with the fewest groups; Horloger 7: to a world nobody started, when one is left (none here).
    Svc s;
    raid::SimSetup setup;
    setup.raid = "horloger";
    setup.players = 56;  // seven groups of 8: la Serre has two (groups 1 and 7)
    setup.minutes = 0;
    setup.given = {"horloger_glacier"};  // the Glacier's group (group 2) has nothing left to do from the start
    raid::RaidSimulation sim(s.ws(), setup);
    CHECK(sim.begin());
    CHECK(sim.gigabossDown(1));
    CHECK(sim.repairOrder() == std::vector<int>({1}));  // the world given whole: the first of l'Innommé's phases
    CHECK(sim.group(0).branch == 0 && sim.group(6).branch == 0);
    sim.watch(0);
    for (int t = 0; t < 7 * kSimHz; ++t) sim.step(InputFrame{});
    // Five seconds after the fall it saw, its players spectate: it stays where it is.
    CHECK(sim.group(1).branch == 1);
    CHECK(sim.group(1).moves == 0);
    CHECK(sim.group(1).waiting && sim.group(1).spectating);
    for (int k = 0; k < 7; ++k)
        if (k != 1) CHECK(sim.group(k).moves == 0);
    bool told = false;
    for (const auto& e : sim.feed()) {
        told = told || e.text.find("SPECTATEURS · Groupe 2 a fini le monde") == 0;
        CHECK(e.text.find("EN ROUTE") == std::string::npos);
    }
    CHECK(told);
    // Group 1 wiped in la Serre while group 7 still plays there: group 2 relieves it, in its very instance.
    raid::TestSession* wipedSession = sim.group(0).session.get();
    wipeGroup(sim, 0);
    for (int k = 0; k < 2 * kSimHz && !sim.group(0).wiped; ++k) sim.step(InputFrame{});
    CHECK(sim.group(0).wiped);
    for (int k = 0; k < kSimHz; ++k) sim.step(InputFrame{});
    const raid::RaidSimulation::Group& g = sim.group(1);
    CHECK(g.branch == 0);
    CHECK(g.relieves == 1);
    CHECK(sim.group(0).relievedBy == 2);
    CHECK(!g.waiting && !g.spectating);
    CHECK(g.session.get() == wipedSession);  // the same instance, taken over
    CHECK(!g.session->run().wiped());
    CHECK(g.session->run().reliefs() == 1);
    CHECK(g.session->players() == 8);
    CHECK(sim.group(6).branch == 0 && !sim.group(6).wiped);  // the other group of la Serre plays on
    CHECK(sim.vacancies().empty());
    told = false;
    for (const auto& e : sim.feed()) told = told || e.text.find("APPEL À L'AIDE · Groupe 1, éliminé dans") == 0;
    CHECK(told);
    // A wiped group never plays again: it stays wiped, its players spectators, whatever happens after.
    for (int k = 0; k < 5 * kSimHz; ++k) sim.step(InputFrame{});
    CHECK(sim.group(0).wiped);
    CHECK(!sim.join(0));
    CHECK(!sim.heartOpen());
}

TEST_CASE("raid simulation (Horloger 7): two groups, six worlds — a finished group takes a world nobody started (the order of the hours), spectates once every world is taken, then relieves a wiped group") {
    // docs/HORLOGER.md §22. Before (Horloger 6), a group whose guardian fell spectated at once: with fewer groups than worlds,
    // the worlds nobody had started were never played and the raid could not end.
    Svc s;
    auto indexOf = [](const raid::RaidSimulation& sim, const char* part) {
        for (size_t b = 0; b < sim.branches().size(); ++b)
            if (sim.branches()[b]->part == part) return static_cast<int>(b);
        return -1;
    };
    {
        // Several worlds nobody started: the first in the order of the hours (la Forge, not les Ruines nor le Cadran).
        raid::SimSetup setup;
        setup.raid = "horloger";
        setup.players = 16;  // two groups of 8: la Serre (group 1), le Glacier (group 2)
        setup.minutes = 0;
        setup.given = {"horloger_serre"};
        raid::RaidSimulation sim(s.ws(), setup);
        CHECK(sim.begin());
        CHECK(sim.groups().size() == 2u);
        const int forge = indexOf(sim, "horloger_forge");
        CHECK(sim.group(0).branch == indexOf(sim, "horloger_serre") && sim.group(1).branch == indexOf(sim, "horloger_glacier"));
        CHECK(sim.freeWorld() == forge);
        // Its players see the fall first: neither gone nor spectating before kSpectateAfter.
        for (int t = 0; t < 4 * kSimHz; ++t) sim.step(InputFrame{});
        CHECK(sim.group(0).waiting && !sim.group(0).spectating && sim.group(0).moves == 0);
        for (int t = 0; t < 3 * kSimHz; ++t) sim.step(InputFrame{});
        CHECK(sim.group(0).branch == forge);
        CHECK(sim.group(0).moves == 1);
        CHECK(!sim.group(0).waiting && !sim.group(0).spectating && sim.group(0).relieves == 0);
        CHECK(sim.group(1).branch == indexOf(sim, "horloger_glacier") && sim.group(1).moves == 0);
        CHECK(sim.freeWorld() == indexOf(sim, "horloger_ruines"));
        CHECK(sim.seated() && sim.viewed() == 0);  // the administrator went with their group
        bool told = false;
        for (const auto& e : sim.feed()) {
            told = told || e.text.find("EN ROUTE · Groupe 1 a fini") == 0;
            CHECK(e.text.find("SPECTATEURS") == std::string::npos);
        }
        CHECK(told);
    }
    // Every world but le Cadran given as finished: both groups finished from the start, one world nobody started.
    raid::SimSetup setup;
    setup.raid = "horloger";
    setup.players = 16;
    setup.minutes = 0;
    setup.invincible = false;
    setup.given = {"horloger_serre", "horloger_glacier", "horloger_forge", "horloger_ruines", "horloger_archives"};
    raid::RaidSimulation sim(s.ws(), setup);
    CHECK(sim.begin());
    const int cadran = indexOf(sim, "horloger_cadran");
    CHECK(cadran >= 0);
    CHECK(sim.freeWorld() == cadran);
    sim.watch(0);
    for (int t = 0; t < 7 * kSimHz; ++t) sim.step(InputFrame{});
    // Group 1 (finished first: the lowest id) takes le Cadran; then every world is taken: group 2 spectates where it is.
    CHECK(sim.group(0).branch == cadran);
    CHECK(sim.group(0).moves == 1);
    CHECK(!sim.group(0).waiting && !sim.group(0).spectating);
    CHECK(sim.freeWorld() == -1);
    CHECK(sim.group(1).branch == indexOf(sim, "horloger_glacier"));
    CHECK(sim.group(1).moves == 0);
    CHECK(sim.group(1).waiting && sim.group(1).spectating);
    bool sent = false, spect = false;
    for (const auto& e : sim.feed()) {
        sent = sent || e.text.find("EN ROUTE · Groupe 1 a fini") == 0;
        spect = spect || e.text.find("SPECTATEURS · Groupe 2 a fini le monde") == 0;
        CHECK(e.text.find("SPECTATEURS · Groupe 1") == std::string::npos);
    }
    CHECK(sent);
    CHECK(spect);
    // Group 1 wiped in le Cadran: group 2, spectating, relieves it in its very instance.
    raid::TestSession* wipedSession = sim.group(0).session.get();
    wipeGroup(sim, 0);
    for (int k = 0; k < 2 * kSimHz && !sim.group(0).wiped; ++k) sim.step(InputFrame{});
    CHECK(sim.group(0).wiped);
    for (int k = 0; k < kSimHz; ++k) sim.step(InputFrame{});
    const raid::RaidSimulation::Group& g = sim.group(1);
    CHECK(g.branch == cadran);
    CHECK(g.relieves == 1);
    CHECK(sim.group(0).relievedBy == 2);
    CHECK(!g.waiting && !g.spectating);
    CHECK(g.session.get() == wipedSession);  // the same instance, taken over
    CHECK(g.session->run().reliefs() == 1);
    CHECK(sim.vacancies().empty());
    // A wiped group never plays again.
    for (int k = 0; k < 2 * kSimHz; ++k) sim.step(InputFrame{});
    CHECK(sim.group(0).wiped);
    CHECK(!sim.join(0));
    CHECK(sim.outcome() == raid::RaidSimulation::Outcome::Running);
}

TEST_CASE("raid simulation (titan 23): a wiped group never comes back; nobody finished: its place waits; the first finished group relieves it later, in the order of the wipes") {
    Svc s;
    raid::SimSetup setup;
    setup.players = 21;
    setup.invincible = false;
    raid::RaidSimulation sim(s.ws(), setup);
    CHECK(sim.begin());
    sim.watch(0);
    for (int t = 0; t < kSimHz; ++t) sim.step(InputFrame{});
    wipeGroup(sim, 3);
    for (int t = 0; t < kSimHz; ++t) sim.step(InputFrame{});
    wipeGroup(sim, 5);
    for (int t = 0; t < 3 * kSimHz; ++t) sim.step(InputFrame{});
    CHECK(sim.group(3).wiped && sim.group(5).wiped);
    CHECK(sim.vacancies().size() == 2u);  // nobody finished: both places wait
    CHECK(sim.vacancies().front().group == 4);  // the first wiped first
    for (int k = 0; k < 7; ++k) CHECK(sim.group(k).moves == 0);
    CHECK(!sim.join(3));  // never a seat in a wiped group again
    CHECK(sim.outcome() == raid::RaidSimulation::Outcome::Running);
}

TEST_CASE("raid run (titan 23): a relief takes the wiped instance over exactly as it was left — frozen until one of its players is there, the dead stay dead, the objectives and the checkpoint kept; the relay's flag does the same") {
    // docs/RAIDS.md « Le groupe de relève reprend tout tel quel »: Asterion's branch and a world of the Horloger.
    Svc s;
    for (const char* id : {"bras_droit", "horloger_serre"}) {
        const raid::Branch* br = raid::Branch::builtin(id);
        CHECK(br != nullptr);
        if (!br) continue;
        for (const bool byFlag : {false, true}) {
            raid::RaidRun::Test t;
            t.on = true;
            t.invincible = false;
            t.players = 4;
            raid::TestSession session(s.ws(), *br, t);
            session.setAdminSeated(false);
            session.setBotsInvincible(true);
            CHECK(session.begin(br->startZone));
            for (int k = 0; k < 30 * kSimHz; ++k) session.step(InputFrame{});
            raid::RaidRun& run = session.run();
            // Wiped: every player down at once.
            for (int z : run.zonesLoaded())
                if (GameWorld* w = run.worldOf(z))
                    for (int seat = 0; seat < w->teamSize(); ++seat)
                        if (w->member(seat).presence == GameWorld::Presence::Playing) {
                            GameWorld::PlayerScope sc(*w, seat);
                            w->playerAt(seat).kill(*w);
                        }
            for (int k = 0; k < 4 * kSimHz && !run.wiped(); ++k) session.step(InputFrame{});
            CHECK(run.wiped());
            // From now on, the relief instance's relay: its seats vacant until a player of the relief joins.
            std::vector<InputFrame> vacant(raid::kMaxInstancePlayers);
            for (InputFrame& f : vacant) f.flags = InputFrame::Vacant;
            if (!run.wiped()) continue;
            const int zone = run.wipedZone() > 0 ? run.wipedZone() : run.zone();
            GameWorld* w = run.worldOf(zone);
            CHECK(w != nullptr);
            if (!w) continue;
            // What the zone holds when the group fell.
            struct Foe {
                uint32_t uid;
                float hp, x, y;
            };
            auto foes = [&] {
                std::vector<Foe> out;
                for (const auto& e : w->enemies())
                    if (e->alive()) out.push_back({e->uid(), e->hp(), e->box.x, e->box.y});
                return out;
            };
            const std::vector<Foe> before = foes();
            std::vector<uint32_t> dead;
            for (const auto& e : w->enemies())
                if (!e->alive()) dead.push_back(e->uid());
            const uint32_t done = run.localDone();
            const float clock = w->time();
            const Vec2 checkpoint = w->respawnPoint();
            // The relief: the relay's first step (its flag on every seat's frame), or RaidRun::relieve directly (the simulation).
            if (byFlag) {
                std::vector<InputFrame> first = vacant;
                for (InputFrame& f : first) f.flags |= InputFrame::Relief;
                run.step(first.data(), raid::kMaxInstancePlayers, session.branchState());
                CHECK(run.relievedNow());
            } else {
                run.relieve();
            }
            CHECK(!run.wiped());
            CHECK(run.reliefs() == 1);
            CHECK(run.awaitingRelief(zone));
            // Nobody of the relief there yet: nothing of the zone moves.
            for (int k = 0; k < 2 * kSimHz; ++k) run.step(vacant.data(), raid::kMaxInstancePlayers, session.branchState());
            CHECK(std::abs(w->time() - clock) < 1e-4f);
            const std::vector<Foe> frozen = foes();
            CHECK(frozen.size() == before.size());
            for (size_t i = 0; i < frozen.size() && i < before.size(); ++i) {
                CHECK(frozen[i].uid == before[i].uid);
                CHECK(frozen[i].hp == before[i].hp);
                CHECK(frozen[i].x == before[i].x && frozen[i].y == before[i].y);
            }
            CHECK(run.localDone() == done);
            // A player of the relief takes seat 0: the zone goes on from there, the player at the last checkpoint.
            std::vector<InputFrame> one = vacant;
            one[0] = InputFrame{};
            for (int k = 0; k < kSimHz; ++k) run.step(one.data(), raid::kMaxInstancePlayers, session.branchState());
            CHECK(!run.awaitingRelief(zone));
            CHECK(w->time() > clock);
            CHECK(w->member(0).presence == GameWorld::Presence::Playing);
            CHECK(std::abs(w->playerAt(0).feet().x - checkpoint.x) < 6.0f * 32.0f);
            for (const auto& e : w->enemies())
                if (e->alive()) CHECK(std::find(dead.begin(), dead.end(), e->uid()) == dead.end());  // the dead stay dead
            CHECK((run.localDone() & done) == done);
            CHECK(!run.wiped());
        }
    }
}

TEST_CASE("raid simulation (raid 2): the six guardians fallen, every group climbs the final route, l'Innommé's phases in the order of the repairs") {
    Svc s;
    raid::SimSetup setup;
    setup.raid = "horloger";
    setup.players = 16;
    setup.minutes = 0;
    setup.given = {"horloger_serre", "horloger_glacier", "horloger_forge", "horloger_ruines", "horloger_archives", "horloger_cadran"};
    raid::RaidSimulation sim(s.ws(), setup);
    CHECK(sim.begin());
    sim.step(InputFrame{});
    CHECK(sim.gigabossesDown() == 6);
    CHECK(sim.heartOpen());
    for (const auto& g : sim.groups()) {
        CHECK(g->branch == sim.heartIndex());
        CHECK(g->session->run().branch().part == raid::kInnommePart);
        CHECK(g->session->run().worldOrder() == std::vector<int>({0, 1, 2, 3, 4, 5}));
    }
    CHECK(sim.outcome() == raid::RaidSimulation::Outcome::Running);
    // The same steps give the same raid (two computers of a relayed test).
    raid::RaidSimulation again(s.ws(), setup);
    CHECK(again.begin());
    again.step(InputFrame{});
    for (int t = 0; t < 120; ++t) {
        sim.step(InputFrame{});
        again.step(InputFrame{});
    }
    CHECK(sim.hash() == again.hash());
}

TEST_CASE("raid simulation (raid 2): a relayed test of its whole raid — its id, its bounds and its groups, Asterion's as before") {
    raid::RelayedTestConfig c;
    c.fullRaid = true;
    c.raid = "horloger";
    c.raidPlayers = 20;
    const Json j = c.toJson();
    CHECK(jstr(j, "raid") == "horloger");
    const auto back = raid::RelayedTestConfig::fromJson("raid", j);
    CHECK(back.has_value());
    if (back) {
        CHECK(back->raid == "horloger" && back->raidPlayers == 20);
        CHECK(back->groupCount() == 3);
        CHECK(back->seatsPerGroup() == 4);  // the last group's
    }
    raid::RelayedTestConfig a;
    a.fullRaid = true;
    a.raidPlayers = 21;
    CHECK(!a.toJson().contains("raid"));  // Asterion: as every game before raid 2 wrote it
    CHECK(a.groupCount() == 7 && a.seatsPerGroup() == 3);
    Json bad = j;
    bad["raid"] = "inconnu";
    CHECK(!raid::RelayedTestConfig::fromJson("raid", bad).has_value());
    Json few = a.toJson();
    few["players"] = 8;  // Asterion: 14 at least
    CHECK(!raid::RelayedTestConfig::fromJson("raid", few).has_value());
    few["raid"] = "horloger";
    CHECK(raid::RelayedTestConfig::fromJson("raid", few).has_value());
}
