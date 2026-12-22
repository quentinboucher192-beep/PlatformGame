#include "game/raid/RaidTestRelay.h"
#include "CosmicVersion.h"

#include <algorithm>
#include <cstdio>

#include "game/online/LevelFingerprint.h"
#include "game/raid/AsterionHeartRoutine.h"
#include "game/raid/RaidBranch.h"
#include "game/raid/RaidCatalog.h"
#include "game/raid/RaidSimulation.h"
#include "game/raid/RaidTest.h"
#include "game/raid/bots/BotTypes.h"

namespace cosmic::raid {

namespace {

/// A whole number of the server's copy within [lo, hi], or nothing.
std::optional<int> intIn(const Json& j, const char* key, int lo, int hi, std::optional<int> def = std::nullopt) {
    if (!j.is_object()) return std::nullopt;
    auto it = j.find(key);
    if ((it == j.end() || it->is_null()) && def) return def;
    if (it == j.end() || !it->is_number_integer()) return std::nullopt;
    const int64_t v = it->get<int64_t>();
    if (v < lo || v > hi) return std::nullopt;
    return static_cast<int>(v);
}

std::optional<bool> boolOf(const Json& j, const char* key, std::optional<bool> def = std::nullopt) {
    if (!j.is_object()) return std::nullopt;
    auto it = j.find(key);
    if (it == j.end() || it->is_null()) return def;
    if (!it->is_boolean()) return std::nullopt;
    return it->get<bool>();
}

InputFrame vacantFrame() {
    InputFrame f;
    f.flags = InputFrame::Vacant;
    return f;
}

/// 2.142: what a real player's seat plays from the relay's frame: their inputs (the relay's own flags never reach the
/// simulation), or, away (their link lost: the relay's standby, until they are back and caught up), a standby frame: their
/// character waits hidden where it was and comes back there (TestSession::awaySeats), never played by their simulated
/// player meanwhile. Before, their simulated player took the seat at once: back, the player was wherever it had gone.
InputFrame playerFrame(const InputFrame& f) {
    if (f.flags & InputFrame::Standby) {
        InputFrame away;
        away.flags = InputFrame::Standby;
        return away;
    }
    InputFrame clean = f;
    clean.flags &= InputFrame::SkipCinematic;
    return clean;
}

}  // namespace

Json RelayedTestConfig::toJson() const {
    Json c = {{"skill", std::clamp(skill, 0, 2)}, {"invincible", invincible}, {"bots_invincible", botsInvincible},
              {"difficulty", std::clamp(difficulty, kDifficultyMin, kDifficultyMax)}};
    if (fullRaid) {
        const SimRaid r = simRaidOf(raid);
        c["players"] = std::clamp(raidPlayers, r.minPlayers, r.maxPlayers);  // §41; raid 2: 8 to 56
        c["full_groups"] = fullGroups;
        if (raid != "asterion") c["raid"] = raid;  // raid 2 (server/src/raidTests.ts readConfig)
    } else {
        c["branch"] = branch;
        c["zone"] = zone;
        c["players"] = std::clamp(players, 1, kMaxInstancePlayers);
        c["start_phase"] = std::clamp(startPhase, 1, 7);  // 2.134: l'Innommé has seven phases
        c["parts"] = static_cast<int>(parts & 0x7Fu);
        c["relics"] = std::clamp(relics, 0, 7);
    }
    return c;
}

std::optional<RelayedTestConfig> RelayedTestConfig::fromJson(const std::string& mode, const Json& j) {
    if (mode != "zone" && mode != "raid") return std::nullopt;
    RelayedTestConfig c;
    c.fullRaid = mode == "raid";
    const auto skill = intIn(j, "skill", 0, 2);
    const auto inv = boolOf(j, "invincible");
    const auto botsInv = boolOf(j, "bots_invincible", false);
    if (!skill || !inv || !botsInv) return std::nullopt;
    c.skill = *skill;
    c.invincible = *inv;
    c.botsInvincible = *botsInv;
    // Titan 13: its difficulty (absent before: the base, 3/5).
    const auto difficulty = intIn(j, "difficulty", kDifficultyMin, kDifficultyMax, kDifficultyDefault);
    if (!difficulty) return std::nullopt;
    c.difficulty = *difficulty;
    if (c.fullRaid) {
        // §41 (titan 16): the raid's players over seven groups (before: groups and bots per group, refused now). Raid 2: its
        // id (absent: Asterion), its bounds (the catalogue's: 8 to 56).
        c.raid = jstr(j, "raid", "asterion");
        if (c.raid.empty() || c.raid.size() > 40 || !findRaid(c.raid)) return std::nullopt;
        const SimRaid r = simRaidOf(c.raid);
        const auto players = intIn(j, "players", r.minPlayers, r.maxPlayers);
        const auto full = boolOf(j, "full_groups", false);
        if (!players || !full) return std::nullopt;
        c.raidPlayers = *players;
        c.fullGroups = *full;
        return c;
    }
    const std::string branch = jstr(j, "branch");
    const auto zone = intIn(j, "zone", -1, 64), players = intIn(j, "players", 1, kMaxInstancePlayers), phase = intIn(j, "start_phase", 1, 7),
               parts = intIn(j, "parts", 0, 127), relics = intIn(j, "relics", 0, 7);
    if (branch.empty() || branch.size() > 40 || !zone || !players || !phase || !parts || !relics) return std::nullopt;
    c.branch = branch;
    c.zone = *zone;
    c.players = *players;
    c.startPhase = *phase;
    c.parts = static_cast<uint32_t>(*parts);
    c.relics = *relics;
    return c;
}

std::unique_ptr<TestSession> buildZoneTest(const WorldServices& services, const RelayedTestConfig& c) {
    const Branch* branch = Branch::byId(c.branch);  // raid 2: a world of the Horloger too; a trial arena too (Branch::trials)
    if (!branch || !branch->zone(c.zone == RaidRun::kArmory ? 0 : c.zone)) return nullptr;  // 2.75: the armory too
    RaidRun::Test t;
    t.on = true;
    t.invincible = c.invincible;
    t.players = c.players;
    t.startPhase = c.startPhase;
    t.difficulty = c.difficulty;  // titan 13
    auto session = std::make_unique<TestSession>(services, *branch, t);
    session->setSkill(static_cast<BotSkill>(std::clamp(c.skill, 0, 2)));  // 2.77
    session->setBotsInvincible(c.botsInvincible);
    // 2.74 (phase 6): the heart's test: the parts chosen as fallen (their links on), the relics.
    uint32_t links = 0;
    for (const EffectInfo& e : branch->effects)
        for (int p = 0; p < AsterionHeartRoutine::PartCount; ++p)
            if ((c.parts >> p) & 1u && e.id == std::string("coeur_") + AsterionHeartRoutine::partId(p) && e.bit >= 0 && e.bit < 32) links |= 1u << e.bit;
    HeartShared heart;
    heart.relics = static_cast<uint8_t>(std::clamp(c.relics, 0, 7));
    session->setBranchState(c.state);  // raid 2: the world as the session's earlier tests left it
    session->run().setRuleSeed(c.ruleSeed);  // le Cadran: the rules of its rooms, dealt (before the first zone loads)
    session->setHeart(links, heart);
    session->run().setWorldOrder(c.order);  // raid « L'Horloger »: l'Innommé's phases in the session's order of repair
    if (!session->begin(c.zone)) return nullptr;
    return session;
}

int RelayedTestConfig::groupCount() const {
    if (!fullRaid) return 1;
    return static_cast<int>(simRaidOf(raid).groups(raidPlayers).size());
}

int RelayedTestConfig::seatsPerGroup() const {
    if (!fullRaid) return players;
    const std::vector<int> sizes = simRaidOf(raid).groups(raidPlayers);
    return sizes.empty() ? 1 : *std::min_element(sizes.begin(), sizes.end());
}

std::unique_ptr<RaidSimulation> buildRaidSimulation(const WorldServices& services, const RelayedTestConfig& c, int background) {
    SimSetup s;
    s.raid = c.raid;  // raid 2
    s.minutes = simRaidOf(c.raid).minutes;  // its default format's (Asterion 60, raid 2 120)
    s.players = c.raidPlayers;    // §41
    s.fullGroups = c.fullGroups;  // 2.77.3
    s.invincible = c.invincible;
    s.botsInvincible = c.botsInvincible;
    s.skill = static_cast<BotSkill>(std::clamp(c.skill, 0, 2));
    s.background = background;
    s.difficulty = c.difficulty;  // titan 13
    auto sim = std::make_unique<RaidSimulation>(services, s);
    if (!sim->begin()) return nullptr;
    return sim;
}

std::string testFingerprint() {
    // The titan of every branch (their ids and revisions: RaidBranch::levelHash), folded in 32 bits.
    uint64_t h = 1469598103934665603ULL;
    auto mixText = [&h](const std::string& s) {
        for (unsigned char c : s) {
            h ^= c;
            h *= 1099511628211ULL;
        }
        h ^= 0xFFu;
        h *= 1099511628211ULL;
    };
    for (const Branch* b : Branch::all()) {
        mixText(b->id);
        mixText(b->levelHash());
    }
    char buf[96];
    std::snprintf(buf, sizeof buf, "%s|s%d|c%d|t%08x", COSMIC_VERSION_STRING, kSimulationVersion, kCoopSimulationVersion,
                  static_cast<unsigned>((h ^ (h >> 32)) & 0xFFFFFFFFu));
    return buf;
}

InputFrame withPackedOrder(const InputFrame& f, uint32_t order) {
    const uint32_t kind = order & 7u;
    if (kind == 0) return f;
    const Vec2 at{static_cast<float>((order >> 3) & 2047u) * 4.0f, static_cast<float>((order >> 14) & 1023u) * 4.0f};
    return bots::withOrder(f, static_cast<bots::OrderKind>(kind), at);
}

bool playedFrame(const InputFrame& f) { return (f.flags & (InputFrame::Vacant | InputFrame::Standby)) == 0; }

void stepRelayed(TestSession& s, const std::vector<InputFrame>& frames, const coopnet::TestSeats& seats, uint32_t order) {
    const auto frameOf = [&frames](size_t k) { return k < frames.size() ? frames[k] : vacantFrame(); };
    const coopnet::TestSeat& a = seats[0];
    // The administrator: their frame on seat 0 (away: neutral, their autopilot takes over after 15 s).
    const bool adminHere = a.placed() && a.group == 0;
    s.setAdminSeated(adminHere);
    InputFrame admin = playedFrame(frameOf(0)) ? frameOf(0) : InputFrame{};
    admin.flags &= InputFrame::SkipCinematic;  // the relay's own flags never reach the simulation
    admin = withPackedOrder(admin, order);  // 2.79's orders: given by the relay at this step
    uint32_t invincible = adminHere && a.invincible() ? 1u : 0u;
    uint32_t humans = 0;
    std::vector<std::pair<int, InputFrame>> played;
    for (size_t k = 1; k < seats.size(); ++k) {
        const coopnet::TestSeat& e = seats[k];
        if (!e.placed() || e.group != 0 || e.seat < 1 || e.seat >= s.players()) continue;
        if (e.invincible()) invincible |= 1u << e.seat;
        const InputFrame f = frameOf(k);
        if ((f.flags & InputFrame::Vacant) || ((humans >> e.seat) & 1u)) continue;  // nobody there: their simulated player
        humans |= 1u << e.seat;
        played.push_back({e.seat, playerFrame(f)});  // 2.142: away, their character waits where it was
    }
    s.setInvincibleSeats(invincible);
    s.setHumanSeats(humans);
    s.step(admin, played);
}

void stepRelayed(RaidSimulation& sim, const std::vector<InputFrame>& frames, const coopnet::TestSeats& seats, uint32_t order) {
    const auto frameOf = [&frames](size_t k) { return k < frames.size() ? frames[k] : vacantFrame(); };
    // The administrator's place, as the relay gave it: a group's free place, or watching.
    const coopnet::TestSeat& a = seats[0];
    const int groups = static_cast<int>(sim.groups().size());
    const int want = a.placed() && a.group < groups ? a.group : -1;
    // §42: a place kept in a spectating group (home()) is the same place: the administrator watches meanwhile.
    const int now = sim.place();
    if (want != now) {
        if (want < 0) sim.leavePlace();
        else sim.join(want);  // refused for a wiped or spectating group: the administrator stays where they are
    }
    InputFrame admin = playedFrame(frameOf(0)) ? frameOf(0) : InputFrame{};
    admin.flags &= InputFrame::SkipCinematic;  // the relay's own flags never reach the simulation
    admin = withPackedOrder(admin, order);  // 2.79's orders: given by the relay at this step
    // Each group's invincible seats: its free place as the test says (SimSetup::invincible), the invited players ticked.
    std::vector<uint32_t> invincible(static_cast<size_t>(groups), sim.setup().invincible ? 1u : 0u);
    std::vector<RaidSimulation::Human> humans;
    for (size_t k = 1; k < seats.size(); ++k) {
        const coopnet::TestSeat& e = seats[k];
        if (!e.placed() || e.group >= groups || e.seat < 1) continue;
        if (e.invincible()) invincible[e.group] |= 1u << e.seat;
        const InputFrame f = frameOf(k);
        if (f.flags & InputFrame::Vacant) continue;  // nobody there: their simulated player plays the seat
        RaidSimulation::Human h;
        h.group = e.group;
        h.seat = e.seat;
        h.frame = playerFrame(f);  // 2.142: away, their character waits where it was
        humans.push_back(h);
    }
    for (int g = 0; g < groups; ++g) sim.setInvincibleSeats(g, invincible[static_cast<size_t>(g)]);
    sim.step(admin, humans);
}

}  // namespace cosmic::raid
