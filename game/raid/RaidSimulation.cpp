#include "game/raid/RaidSimulation.h"

#include <algorithm>
#include <chrono>

#include "game/enemies/Enemy.h"
#include "game/raid/AsterionHeartRoutine.h"
#include "game/raid/GigabossRoutine.h"
#include "game/raid/RaidCatalog.h"
#include "game/raid/ZoneGoals.h"

namespace cosmic::raid {

namespace {

uint64_t mix(uint64_t h, uint64_t v) {
    for (int i = 0; i < 8; ++i) {
        h ^= (v >> (8 * i)) & 0xFFu;
        h *= 1099511628211ULL;
    }
    return h;
}

constexpr uint32_t kObjectiveBits = (1u << kLinkBit0) - 1u;

int gigabossIndex(const Branch& b) {
    for (const ObjectiveInfo& o : b.objectives)
        if (o.role == "gigaboss") return o.index;
    return -1;
}

int lairZone(const Branch& b) {
    for (const ZoneInfo& z : b.zones)
        if (z.boss) return z.id;
    return b.startZone;
}

std::string partName(const Branch& b) { return b.name; }

/// The server's shared phase of the heart (raidHeart.ts phaseOf).
int phaseOf(int taken) { return taken >= 7500 ? 4 : taken >= 5000 ? 3 : taken >= 2500 ? 2 : 1; }

/// Raid 2: this instance's part of its lair's gigaboss whose health is shared (a guardian of the Horloger, l'Innommé: its
/// routine's sharedOwn), -1 when it has none (Asterion's gigaboss and heart).
int sharedOwnOf(const TestSession& s) {
    const GigabossRoutine* rt = s.run().lairGigaboss().routine();
    return rt ? rt->sharedOwn() : -1;
}

}  // namespace

std::vector<int> simGroupSizes(int players, int parts, int groupSize) {
    players = std::max(1, players);
    std::vector<int> out;
    if (groupSize <= 0) {
        // §41: one group per part, the players spread as evenly as possible (sizes differ by one at most).
        const int n = std::max(1, parts);
        for (int k = 0; k < n; ++k) out.push_back(players / n + (k < players % n ? 1 : 0));
        return out;
    }
    // Raid 2 (docs/HORLOGER.md §5): groups of `groupSize` complete, the last the rest.
    for (int left = players; left > 0; left -= groupSize) out.push_back(std::min(groupSize, left));
    return out;
}

std::vector<int> SimRaid::groups(int players) const {
    return simGroupSizes(std::clamp(players, minPlayers, maxPlayers), static_cast<int>(parts.size()), groupSize);
}

SimRaid simRaidOf(const std::string& raid) {
    SimRaid r;
    const CatalogEntry* e = findRaid(raid);
    if (!e) e = findRaid("asterion");
    std::vector<const Branch*> list = e ? Branch::ofParts(e->partIds) : std::vector<const Branch*>{};
    if (list.empty()) list = Branch::all();  // no catalogue: the titan
    for (const Branch* b : list) {
        if (b->trial()) continue;  // a gigaboss's trial arena (l'Innommé's): not a part played in the raid
        if (b->isFinal()) {
            if (!r.final) r.final = b;
            continue;
        }
        r.parts.push_back(b);
    }
    if (!r.final && (!e || e->id == "asterion"))
        for (const Branch* b : Branch::all())
            if (b->part == kHeartPart) r.final = b;
    if (e) {
        r.minPlayers = e->simulation.minPlayers;
        r.maxPlayers = e->simulation.maxPlayers;
        r.defaultPlayers = e->simulation.defaultPlayers;
        r.groupSize = e->simulation.groupSize;
        r.move = e->simulation.move;
        r.minutes = e->defaultMinutes();
        r.heartLabel = e->heartLabel;
    }
    return r;
}

RaidSimulation::RaidSimulation(WorldServices services, const SimSetup& setup) : services_(services), setup_(setup) {
    raid_ = simRaidOf(setup_.raid);
    // §41: Asterion's 14 to 56 players in 7 groups of 2 to 8; raid 2's 8 to 56 in groups of 8 (the catalogue's bounds).
    setup_.players = std::clamp(setup_.players, raid_.minPlayers, raid_.maxPlayers);
    setup_.background = setup_.background >= 4 ? 4 : setup_.background >= 2 ? 2 : 1;
    setup_.startPhase = std::max(1, setup_.startPhase);
    branches_ = raid_.parts;
    if (raid_.final) {
        heart_ = static_cast<int>(branches_.size());
        branches_.push_back(raid_.final);
    }
    done_.assign(branches_.size(), 0);
    finished_.assign(branches_.size(), 0);
    links_.assign(branches_.size(), 0);
    visited_.assign(branches_.size(), 0);
    repaired_.assign(branches_.size(), 0);
}

bool RaidSimulation::asterionHeart() const {
    return heart_ >= 0 && branches_[static_cast<size_t>(heart_)]->part == kHeartPart;
}

int RaidSimulation::sharedTaken(int branch) const {
    int sum = -1;
    for (const auto& [key, part] : shared_)
        if (key.first == branch) sum = std::max(sum, 0) + part;
    return sum < 0 ? -1 : std::min(sum, kHeartUnits);
}

int RaidSimulation::sharedOthers(const Group& g) const {
    int sum = 0;
    for (const auto& [key, part] : shared_)
        if (key.first == g.branch && key.second != g.stint) sum += part;
    return std::clamp(sum, 0, kHeartUnits);
}

void RaidSimulation::readShared() {
    // What each instance took from its gigaboss whose health is shared (its largest part: the server keeps it so), for the
    // others' instances at this step (raidHorloger.ts: RAID_STATE). Asterion's: none (their routines share nothing).
    for (const auto& gp : groups_) {
        const Group& g = *gp;
        if (!g.session || g.wiped) continue;  // titan 23: its part already kept (its relief plays on under the same key)
        const int own = sharedOwnOf(*g.session);
        if (own <= 0) continue;
        int& part = shared_[{g.branch, g.stint}];
        part = std::max(part, std::min(own, kHeartUnits));
    }
}

std::vector<int> RaidSimulation::worldOrder() const {
    std::vector<int> out;
    for (int b : order_)
        if (b >= 0 && b < 6) out.push_back(b);
    for (int b = 0; b < partCount() && b < 6; ++b)
        if (std::find(out.begin(), out.end(), b) == out.end()) out.push_back(b);
    return out;
}

int RaidSimulation::startZone(int branch) const {
    const Branch& br = *branches_[static_cast<size_t>(branch)];
    return setup_.lairs ? lairZone(br) : br.hasArmory() ? RaidRun::kArmory : br.startZone;
}

int RaidSimulation::groupsIn(int branch) const {
    int n = 0;
    for (const auto& g : groups_) n += g->branch == branch && !g->wiped ? 1 : 0;
    return n;
}

int RaidSimulation::groupsPlaying(int branch) const {
    int n = 0;
    for (const auto& g : groups_) n += g->branch == branch && !g->wiped && !g->waiting ? 1 : 0;
    return n;
}

std::vector<int> RaidSimulation::playing() const {
    std::vector<int> out;
    for (size_t i = 0; i < groups_.size(); ++i)
        if (!groups_[i]->wiped && !groups_[i]->spectating) out.push_back(static_cast<int>(i));
    return out;
}

int RaidSimulation::freeWorld() const {
    // Horloger 7 (docs/HORLOGER.md §22): a world no group has entered yet (visited_: formed or moved there; a relief takes over
    // an instance of a world already started) whose guardian stands, the first in the order of the hours (the catalogue's,
    // the order of branches()); the final route opened, none (everyone climbs it).
    if (!raid_.move || heartOpen_) return -1;
    for (int b = 0; b < partCount(); ++b)
        if (b != heart_ && !visited_[static_cast<size_t>(b)] && !gigabossDown(b)) return b;
    return -1;
}

int RaidSimulation::relics() const {
    // The relics of the seven branches (their secret zones' optional objectives), as raidHeart.ts RELICS.
    int n = 0;
    for (size_t b = 0; b < branches_.size(); ++b) {
        if (static_cast<int>(b) == heart_) continue;
        for (const ObjectiveInfo& o : branches_[b]->objectives) {
            const ZoneInfo* z = branches_[b]->zone(o.zone);
            if (o.optional && z && z->secret && Branch::done(done_[b], o.index)) ++n;
        }
    }
    return std::min(n, 7);
}

uint32_t RaidSimulation::mask(int branch) const {
    if (branch < 0 || branch >= static_cast<int>(branches_.size())) return 0;
    // statesOf (raidMap.ts): the objectives validated, and each link of the titan whose sources are all done.
    uint32_t m = done_[static_cast<size_t>(branch)];
    for (const EffectInfo& e : branches_[static_cast<size_t>(branch)]->effects) {
        if (e.bit < 0 || e.bit >= 32 || e.from.empty()) continue;
        bool on = true;
        for (const auto& [bid, oid] : e.from) {
            bool found = false;
            for (size_t k = 0; k < branches_.size() && !found; ++k)
                if (branches_[k]->id == bid) {
                    found = true;
                    on = on && Branch::done(done_[k], branches_[k]->objectiveIndex(oid));
                }
            on = on && found;
        }
        if (on) m |= 1u << e.bit;
    }
    return m;
}

bool RaidSimulation::gigabossDown(int branch) const {
    if (branch < 0 || branch >= static_cast<int>(branches_.size())) return false;
    return Branch::done(done_[static_cast<size_t>(branch)], gigabossIndex(*branches_[static_cast<size_t>(branch)]));
}

int RaidSimulation::gigabossesDown() const {
    int n = 0;
    for (int b = 0; b < static_cast<int>(branches_.size()); ++b)
        if (b != heart_ && gigabossDown(b)) ++n;
    return n;
}

int RaidSimulation::heartPhase() const { return heartFallen_ ? 5 : phaseOf(heartTaken_); }

std::map<int, std::string> RaidSimulation::retake(int branch) const {
    std::map<int, std::string> out;
    for (const auto& [key, who] : retake_)
        if (key.first == branch) out[key.second] = who;
    return out;
}

uint32_t RaidSimulation::fellAt(int branch) const {
    return branch >= 0 && branch < static_cast<int>(fellAt_.size()) ? fellAt_[static_cast<size_t>(branch)] : 0u;
}

void RaidSimulation::noteFall(int branch) {
    if (branch < 0) return;
    if (fellAt_.size() <= static_cast<size_t>(branch)) fellAt_.resize(static_cast<size_t>(branch) + 1, 0u);
    if (fellAt_[static_cast<size_t>(branch)] == 0u) fellAt_[static_cast<size_t>(branch)] = std::max<uint32_t>(1u, tick_);
}

RaidSimulation::PartState RaidSimulation::partState(int branch) const {
    if (branch == heart_) {
        if (!heartOpen_) return PartState::Unknown;
        if (heartFallen_) return PartState::Destroyed;
        return PartState::Attacked;
    }
    if (gigabossDown(branch)) return PartState::Destroyed;
    bool here = false;
    for (const auto& g : groups_) here = here || (g->branch == branch && !g->wiped);
    int finished = 0, zones = 0;
    for (const ZoneInfo& z : branches_[static_cast<size_t>(branch)]->zones) {
        ++zones;
        if (zoneFinished(*branches_[static_cast<size_t>(branch)], z.id, mask(branch))) ++finished;
    }
    if (finished * 2 >= zones && zones > 0) return PartState::Weakened;
    if (here) return PartState::Attacked;
    return visited_[static_cast<size_t>(branch)] ? PartState::Intact : PartState::Unknown;
}

void RaidSimulation::event(std::string text, WorldEvent::Kind kind) {
    feed_.push_back({std::move(text), tick_, kind});
    if (feed_.size() > 60) feed_.erase(feed_.begin());
}

int RaidSimulation::realPart(Group& g, int own) const {
    // A test started at a later phase: the heart's health that jump removed is not damage (each instance made it
    // alone; summed it would end the fight at once): only what the group took afterwards is shared.
    const int start = setup_.heartStartPhase > 0 ? setup_.heartStartPhase : setup_.startPhase;
    if (start <= 1) return own;
    if (g.heartBase < 0) {
        if (g.session->run().lairGigaboss().phaseReached() < std::min(start, 4)) return 0;
        g.heartBase = own;
    }
    return std::max(0, own - g.heartBase);
}

RaidSimulation::Group& RaidSimulation::form(int branch, int zone, const std::string& name, uint32_t extraMask, int seats) {
    auto g = std::make_unique<Group>();
    g->id = static_cast<int>(groups_.size()) + 1;
    g->name = name;
    g->branch = branch;
    g->formed = tick_;
    g->stint = ++stints_;
    RaidRun::Test t;
    t.on = true;
    t.invincible = setup_.invincible;
    g->seats = std::clamp(seats, 1, kMaxInstancePlayers);  // §41: the administrator's free place and the simulated players
    t.players = g->seats;
    t.startPhase = branch == heart_ && setup_.heartStartPhase > 0 ? setup_.heartStartPhase : setup_.startPhase;
    t.difficulty = setup_.difficulty;  // titan 13
    g->session = std::make_unique<TestSession>(services_, *branches_[static_cast<size_t>(branch)], t);
    g->session->setSkill(setup_.skill);
    // §40: a second group of the same branch from the same start would play the very same steps as the first (the same
    // seed): both did the same half of each pair, and the Torse's lock stayed shut for ever. Its own seed (the first
    // group of a branch keeps 0: its game is the one of before).
    g->session->setBotSeed(static_cast<uint32_t>(groupsIn(branch)));
    g->session->setBotsInvincible(setup_.botsInvincible);
    g->session->setRescues(setup_.rescues);
    g->session->setFreeSeatPlayed(setup_.fullGroups);  // 2.77.3
    g->session->setAdminSeated(false);
    g->session->setBranchState(mask(branch) | extraMask);
    if (branch == heart_ && raid_.move) g->session->run().setWorldOrder(worldOrder());  // raid 2: l'Innommé's phases
    g->session->begin(zone);
    g->session->run().setQuiet(true);
    visited_[static_cast<size_t>(branch)] = 1;
    groups_.push_back(std::move(g));
    return *groups_.back();
}

void RaidSimulation::moveGroup(Group& g, int branch, int zone) {
    int idx = 0;
    while (idx < static_cast<int>(groups_.size()) && groups_[static_cast<size_t>(idx)].get() != &g) ++idx;
    // §42: the administrator who kept their place in this spectating group plays again with it (the view follows them).
    const bool homeHere = home_ == idx || downHome_ == idx;  // a place kept (spectating, or down watching another group)
    const bool seatedHere = (seated_ && &group(viewed_) == &g) || homeHere;
    RaidRun::Test t;
    t.on = true;
    t.invincible = setup_.invincible;
    t.players = g.seats;  // §41: the group keeps its size
    t.startPhase = branch == heart_ && setup_.heartStartPhase > 0 ? setup_.heartStartPhase : setup_.startPhase;
    t.difficulty = setup_.difficulty;  // titan 13
    if (g.session)
        g.past.push_back({g.branch, g.session->run().contributions().raidTable(), g.session->run().finishes(), g.session->run().contributions().records(),
                          g.session->run().missionLog()});  // 2.79: display only
    g.session = std::make_unique<TestSession>(services_, *branches_[static_cast<size_t>(branch)], t);
    g.session->setSkill(setup_.skill);
    int others = 0;  // §40: its seed (form()): the groups already there (all of them at the heart's opening, one by one)
    for (const auto& o : groups_) others += o.get() != &g && o->branch == branch && !o->wiped ? 1 : 0;
    g.session->setBotSeed(static_cast<uint32_t>(others));
    g.session->setBotsInvincible(setup_.botsInvincible);
    g.session->setRescues(setup_.rescues);
    g.session->setFreeSeatPlayed(setup_.fullGroups);  // 2.77.3
    g.session->setAdminSeated(seatedHere);
    g.session->setBranchState(mask(branch));
    // Raid 2: l'Innommé's phases in the order the worlds were repaired (the server's order, here the simulation's).
    if (branch == heart_ && raid_.move) g.session->run().setWorldOrder(worldOrder());
    g.stint = ++stints_;  // a new instance: its own part of a shared health
    g.session->begin(zone);
    if (homeHere) {
        if (viewed_ != idx) group(viewed_).session->run().setQuiet(true);
        viewed_ = idx;
        seated_ = true;
        home_ = -1;
        downHome_ = -1;
    }
    g.session->run().setQuiet(&group(viewed_) != &g);
    g.branch = branch;
    g.waiting = false;
    g.spectating = false;
    ++g.moves;
    visited_[static_cast<size_t>(branch)] = 1;
}

int RaidSimulation::indexOf(const Group& g) const {
    for (size_t i = 0; i < groups_.size(); ++i)
        if (groups_[i].get() == &g) return static_cast<int>(i);
    return -1;
}

void RaidSimulation::relieveGroup(Group& g, Group& wiped) {
    // Titan 23 / Horloger 6 (docs/RAIDS.md « Le groupe de relève reprend tout tel quel »): the server's relief instance
    // replays the wiped instance's steps and goes on from them; here the very same instance (its TestSession) is taken
    // over. Nothing of it changes: its zones wait (frozen) until a player of the relief is there, who comes at the last
    // checkpoint; its boss's scaling stays the wiped group's.
    const int idx = indexOf(g);
    const bool homeHere = home_ == idx || downHome_ == idx;
    const bool seatedHere = (seated_ && viewed_ == idx) || homeHere;
    if (g.session)
        g.past.push_back({g.branch, g.session->run().contributions().raidTable(), g.session->run().finishes(), g.session->run().contributions().records(),
                          g.session->run().missionLog()});  // 2.79: display only
    g.session = wiped.session;
    TestSession& s = *g.session;
    s.run().relieve();
    s.setPlayers(g.seats);  // its own players on the instance's seats
    s.setAdminSeated(seatedHere);
    g.stint = wiped.stint;  // the same instance: its part of a shared health goes on
    if (homeHere) {
        if (viewed_ != idx) group(viewed_).session->run().setQuiet(true);
        viewed_ = idx;
        seated_ = true;
        home_ = -1;
        downHome_ = -1;
    }
    s.run().setQuiet(group(viewed_).session.get() != &s);
    g.branch = wiped.branch;
    g.waiting = false;
    g.spectating = false;
    g.relieves = wiped.id;
    wiped.relievedBy = g.id;
    ++g.moves;
}

bool RaidSimulation::begin() {
    if (branches_.empty()) return false;
    const int seven = heart_ >= 0 ? heart_ : static_cast<int>(branches_.size());
    if (setup_.lairs)
        for (int b = 0; b < seven; ++b)
            for (const ObjectiveInfo& o : branches_[static_cast<size_t>(b)]->objectives)
                if (o.role != "gigaboss" && !o.optional) done_[static_cast<size_t>(b)] |= 1u << o.index;
    for (int b = 0; b < seven; ++b)
        if (std::find(setup_.given.begin(), setup_.given.end(), branches_[static_cast<size_t>(b)]->part) != setup_.given.end())
            for (const ObjectiveInfo& o : branches_[static_cast<size_t>(b)]->objectives)
                if (!o.optional) done_[static_cast<size_t>(b)] |= 1u << o.index;
    for (int b = 0; b < static_cast<int>(branches_.size()); ++b)
        for (const ZoneInfo& z : branches_[static_cast<size_t>(b)]->zones)
            if (zoneFinished(*branches_[static_cast<size_t>(b)], z.id, mask(b)) && z.id < 32) finished_[static_cast<size_t>(b)] |= 1u << z.id;
    for (int b = 0; b < static_cast<int>(branches_.size()); ++b) links_[static_cast<size_t>(b)] = mask(b) & ~kObjectiveBits;
    // Raid 2: the worlds given as repaired (tests) take their places in the order of l'Innommé's phases, in their order.
    for (int b = 0; b < seven; ++b)
        if (branches_[static_cast<size_t>(b)]->horloger() && branches_[static_cast<size_t>(b)]->repaired(done_[static_cast<size_t>(b)])) {
            repaired_[static_cast<size_t>(b)] = 1;
            order_.push_back(b);
        }
    if (raid_.move) return beginMoving(seven);
    // §41 (titan 16): always seven groups, group k in branch k, the players spread as evenly as possible (2 to 8 each).
    for (int k = 0; k < SimSetup::kGroups && k < seven; ++k)
        form(k, startZone(k), "Groupe " + std::to_string(k + 1), 0, SimSetup::groupSize(setup_.players, k));
    viewed_ = 0;
    seated_ = true;
    group(0).session->setAdminSeated(true);
    group(0).session->run().setQuiet(false);
    const int small = SimSetup::groupSize(setup_.players, SimSetup::kGroups - 1), large = SimSetup::groupSize(setup_.players, 0);
    const std::string sizes = small == large ? std::to_string(large) : std::to_string(small) + " ou " + std::to_string(large);
    if (setup_.fullGroups)  // 2.77.3: every seat played, the administrator's included
        event("MONDE · Le raid commence : " + std::to_string(setup_.players) + " joueurs en 7 groupes de " + sizes +
                  ", un par branche (le vôtre : vous et des joueurs simulés ; test local)",
              WorldEvent::Kind::World);
    else
        event("MONDE · Le raid commence : 7 groupes de " + sizes + " places, un par branche, joués par des joueurs simulés (test local)", WorldEvent::Kind::World);
    if (deadline() > 0)
        event("MONDE · " + std::to_string(setup_.minutes) + " min pour abattre le Cœur d'Asterion : passé ce temps, le raid est perdu", WorldEvent::Kind::World);
    return !groups_.empty();
}

bool RaidSimulation::beginMoving(int parts) {
    // Raid 2 (docs/HORLOGER.md §22): groups of 8 complete (the last the rest), spread over the worlds in the order of the
    // hours (group k in world k modulo six: two groups share a world from the seventh on).
    const std::vector<int> sizes = raid_.groups(setup_.players);
    for (size_t k = 0; k < sizes.size() && parts > 0; ++k) {
        const int b = startBranch(static_cast<int>(k));
        form(b, startZone(b), "Groupe " + std::to_string(k + 1), 0, sizes[k]);
    }
    if (groups_.empty()) return false;
    viewed_ = 0;
    seated_ = true;
    group(0).session->setAdminSeated(true);
    group(0).session->run().setQuiet(false);
    const int large = sizes.front(), n = static_cast<int>(sizes.size());
    if (setup_.fullGroups)
        event("MONDE · Le raid commence : " + std::to_string(setup_.players) + " joueurs en " + std::to_string(n) + " groupes de " +
                  std::to_string(large) + " au plus, répartis sur les " + std::to_string(parts) +
                  " mondes (le vôtre : vous et des joueurs simulés ; test local)",
              WorldEvent::Kind::World);
    else
        event("MONDE · Le raid commence : " + std::to_string(n) + " groupes de " + std::to_string(large) + " places au plus, répartis sur les " +
                  std::to_string(parts) + " mondes, joués par des joueurs simulés (test local)",
              WorldEvent::Kind::World);
    if (deadline() > 0 && !raid_.heartLabel.empty())
        event("MONDE · " + std::to_string(setup_.minutes) + " min pour vaincre " + raid_.heartLabel + " : passé ce temps, le raid est perdu",
              WorldEvent::Kind::World);
    return true;
}

bool RaidSimulation::join(int g) {
    // §42: a spectating group plays nothing (its instance no longer steps): no place to take there.
    if (g < 0 || g >= static_cast<int>(groups_.size()) || group(g).wiped || group(g).spectating) return false;
    home_ = -1;  // a place kept in a spectating group is left for this one
    if (downHome_ >= 0 && downHome_ != g) group(downHome_).session->setAdminSeated(false);  // so is a place kept while down
    downHome_ = -1;
    if (seated_) group(viewed_).session->setAdminSeated(false);
    group(viewed_).session->run().setQuiet(true);
    viewed_ = g;
    seated_ = true;
    group(g).session->setAdminSeated(true);
    group(g).session->run().setQuiet(false);
    return true;
}

void RaidSimulation::watch(int g) {
    if (g < 0 || g >= static_cast<int>(groups_.size())) return;
    if (downHome_ >= 0 && g == downHome_) {
        // Their own group watched again while down: back on their place (their soul, their seat).
        group(viewed_).session->run().setQuiet(true);
        viewed_ = g;
        seated_ = true;
        downHome_ = -1;
        group(g).session->run().setQuiet(false);
        return;
    }
    if (seated_ && g != viewed_ && adminDown(viewed_)) {
        // Down, waiting for a revival: another group watched meanwhile keeps their place (« resté bloqué en spectateur alors
        // que j'ai ressuscité »: the place was left, the AI took the seat); revived, they are back on it (checkDownHome).
        downHome_ = viewed_;
    } else if (seated_) {
        group(viewed_).session->setAdminSeated(false);
    }
    group(viewed_).session->run().setQuiet(true);
    viewed_ = g;
    seated_ = false;
    group(g).session->run().setQuiet(false);
}

void RaidSimulation::leavePlace() {
    if (seated_) watch(viewed_);
    if (downHome_ >= 0) group(downHome_).session->setAdminSeated(false);
    downHome_ = -1;
    home_ = -1;
}

bool RaidSimulation::adminDown(int gi) const {
    if (gi < 0 || gi >= static_cast<int>(groups_.size()) || !groups_[static_cast<size_t>(gi)]->session) return false;
    const RaidRun& r = groups_[static_cast<size_t>(gi)]->session->run();
    const GameWorld* w = r.worldOf(r.zoneOf(0));
    return w && w->teamSize() > 0 && w->member(0).presence == GameWorld::Presence::Down;
}

void RaidSimulation::checkDownHome() {
    if (downHome_ < 0) return;
    Group& h = group(downHome_);
    if (h.wiped) {
        // Their group wiped meanwhile: no place to come back to (its players spectate), as when they were seated there.
        h.session->setAdminSeated(false);
        downHome_ = -1;
        return;
    }
    if (h.spectating) {
        // §42: its branch finished meanwhile: the place kept as a spectating group's (home_).
        h.session->setAdminSeated(false);
        home_ = downHome_;
        downHome_ = -1;
        return;
    }
    if (adminDown(downHome_)) return;  // still waiting for a revival
    // Back in play (revived, or by any rule): their place again, the group shown theirs.
    group(viewed_).session->run().setQuiet(true);
    viewed_ = downHome_;
    seated_ = true;
    downHome_ = -1;
    h.session->run().setQuiet(false);
}

void RaidSimulation::step(const InputFrame& admin) { step(admin, {}); }

void RaidSimulation::setInvincibleSeats(int group, uint32_t seats) {
    if (group >= 0) invincible_[group] = seats;
}

void RaidSimulation::step(const InputFrame& admin, const std::vector<Human>& humans) {
    // §41: the raid lost (the time over, every group wiped): no group steps any more, the titan stays as it ended (only the
    // raid's clock goes on, so that a loop bounded by time ends).
    if (outcome_ == Outcome::DefeatTime || outcome_ == Outcome::DefeatWiped) {
        ++tick_;
        return;
    }
    const auto t0 = std::chrono::steady_clock::now();
    // What the heart's instances give each other (raidHeart.ts heartPackFor): the others' part, the
    // shared phase, the relics validated.
    std::vector<int> own(groups_.size(), 0);
    for (size_t i = 0; i < groups_.size(); ++i)
        if (groups_[i]->branch == heart_)
            if (const AsterionHeartRoutine* hr = groups_[i]->session->run().heartRoutine()) own[i] = realPart(*groups_[i], hr->own());
    int raw = 0;
    for (int o : own) raw += o;
    readShared();  // raid 2: each instance's part of a guardian's (of l'Innommé's) shared health
    for (size_t i = 0; i < groups_.size(); ++i) {
        Group& g = *groups_[i];
        if (g.wiped || g.spectating) continue;  // its players spectate (§42: a finished group too): nothing more is played there
        const int times = static_cast<int>(i) == viewed_ ? 1 : setup_.background;
        HeartShared hs;
        if (g.branch == heart_ && asterionHeart()) {
            hs.others = static_cast<uint16_t>(std::clamp(raw - own[i], 0, kHeartUnits));
            hs.phase = static_cast<uint8_t>(heartPhase());
            hs.relics = static_cast<uint8_t>(relics());
        } else {
            hs.others = static_cast<uint16_t>(sharedOthers(g));  // raid 2: the other instances' parts (0: alone, Asterion)
        }
        // 2.80: the invited players of this group (their seats and frames), its invincible seats.
        std::vector<std::pair<int, InputFrame>> own;
        uint32_t held = 0;
        for (const Human& h : humans)
            if (h.group == static_cast<int>(i) && h.seat >= 1 && h.seat < g.session->players() && !((held >> h.seat) & 1u)) {
                held |= 1u << h.seat;
                own.push_back({h.seat, h.frame});
            }
        g.session->setHumanSeats(held);
        if (auto it = invincible_.find(static_cast<int>(i)); it != invincible_.end()) g.session->setInvincibleSeats(it->second);
        for (int k = 0; k < times; ++k) {
            g.session->setBranchState(mask(g.branch));
            g.session->setHeartShared(hs);
            g.session->step(static_cast<int>(i) == viewed_ && seated_ ? admin : InputFrame{}, own);
            ++worldSteps_;
            if (g.session->run().wiped()) break;
        }
    }
    ++tick_;
    aggregate();
    checkDownHome();  // revived while watching another group: back on their place
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    lastMs_ = ms;
    avgMs_ = avgMs_ <= 0.0 ? ms : avgMs_ * 0.98 + ms * 0.02;
    maxMs_ = std::max(maxMs_, ms);
}

void RaidSimulation::aggregate() {
    // What every group did, accepted for its branch (the consensus of a real instance, here at once).
    for (const auto& gp : groups_) {
        const Group& g = *gp;
        if (g.wiped) continue;  // what it did was counted before its wipe (its relief's instance is counted with the relief)
        const uint32_t mine = g.session->run().localDone() & kObjectiveBits;
        uint32_t& d = done_[static_cast<size_t>(g.branch)];
        const uint32_t fresh = mine & ~d;
        if (!fresh) continue;
        d |= fresh;
        const Branch& br = *branches_[static_cast<size_t>(g.branch)];
        for (const ObjectiveInfo& o : br.objectives)
            if ((fresh >> o.index) & 1u) {
                const std::string label = o.label.substr(0, o.label.find(" ("));
                if (o.role == "gigaboss") continue;  // its fall has its own line below
                event(partName(br) + " · " + label + " (" + g.name + ")", WorldEvent::Kind::Branch);
            }
    }
    // Raid 2: a world whole (every mission done) calms its law and wakes its guardian: its place in l'Innommé's phases.
    for (int b = 0; b < partCount(); ++b) {
        const Branch& br = *branches_[static_cast<size_t>(b)];
        if (repaired_[static_cast<size_t>(b)] || !br.horloger() || !br.repaired(done_[static_cast<size_t>(b)])) continue;
        repaired_[static_cast<size_t>(b)] = 1;
        order_.push_back(b);
        event(partName(br) + " · Monde réparé (" + std::to_string(order_.size()) + " / " + std::to_string(partCount()) + ") : " + br.gigaboss +
                  " s'éveille",
              WorldEvent::Kind::World);
    }
    // Raid 2: the final gigaboss (l'Innommé): its health shared by every instance (the sum of each one's part), its fall.
    if (heart_ >= 0 && !asterionHeart()) {
        const Branch& hb = *branches_[static_cast<size_t>(heart_)];
        const int before = heartTaken_ / 2500;
        heartTaken_ = std::min(kHeartUnits, std::max(heartTaken_, sharedTaken(heart_)));
        if (!heartFallen_ && heartTaken_ / 2500 > before && heartTaken_ < kHeartUnits)
            event(hb.gigaboss + " · " + std::to_string(heartTaken_ / 100) + " % de sa vie ôtés par tous les groupes", WorldEvent::Kind::World);
        bool fell = false;
        for (const auto& g : groups_) fell = fell || (g->branch == heart_ && g->session->run().heartWon());
        if (!heartFallen_ && (heartTaken_ >= kHeartUnits || fell)) {
            heartFallen_ = true;
            heartTaken_ = kHeartUnits;
            noteFall(heart_);
            const int gi = gigabossIndex(hb);
            if (gi >= 0) done_[static_cast<size_t>(heart_)] |= 1u << gi;
            event("MONDE · VICTOIRE : " + hb.gigaboss + " est vaincu par tous les groupes !", WorldEvent::Kind::World);
            if (outcome_ == Outcome::Running) {
                outcome_ = Outcome::Victory;
                endedAt_ = tick_;
            }
        }
    }
    // The heart's shared health (the sum of each instance's part, raidHeart.ts), and its fall.
    if (heart_ >= 0 && asterionHeart()) {
        int raw = 0;
        for (const auto& g : groups_)
            if (g->branch == heart_)
                if (const AsterionHeartRoutine* hr = g->session->run().heartRoutine()) raw += realPart(*g, hr->own());
        const int before = phaseOf(heartTaken_);
        int base = 0;  // a test started at a later phase: the health that start removed, the same for every instance
        for (const auto& g : groups_) base = std::max(base, g->heartBase);
        heartTaken_ = std::min(kHeartUnits, std::max(heartTaken_, base + raw));
        if (!heartFallen_ && phaseOf(heartTaken_) > before)
            event("CŒUR · Phase " + std::to_string(phaseOf(heartTaken_)) + " : " + std::to_string(heartTaken_ / 100) + " % de sa vie ôtés par tous les groupes",
                  WorldEvent::Kind::World);
        bool fell = false;
        for (const auto& g : groups_) fell = fell || (g->branch == heart_ && g->session->run().heartWon());
        if (!heartFallen_ && (heartTaken_ >= kHeartUnits || fell)) {
            heartFallen_ = true;
            heartTaken_ = kHeartUnits;
            noteFall(heart_);
            const int gi = gigabossIndex(*branches_[static_cast<size_t>(heart_)]);
            if (gi >= 0) done_[static_cast<size_t>(heart_)] |= 1u << gi;
            event("MONDE · ASTERION EST TOMBÉ : le Cœur a cédé sous les coups de tous les groupes !", WorldEvent::Kind::World);
            if (outcome_ == Outcome::Running) {
                outcome_ = Outcome::Victory;  // §41
                endedAt_ = tick_;
            }
        }
    }
    // Zones finished, links of the titan, gigaboss fallen: the titan's feed.
    for (int b = 0; b < static_cast<int>(branches_.size()); ++b) {
        const Branch& br = *branches_[static_cast<size_t>(b)];
        const uint32_t m = mask(b);
        for (const ZoneInfo& z : br.zones) {
            if (z.id >= 32 || (finished_[static_cast<size_t>(b)] >> z.id) & 1u || !zoneFinished(br, z.id, m)) continue;
            finished_[static_cast<size_t>(b)] |= 1u << z.id;
            if (auto it = retake_.find({b, z.id}); it != retake_.end()) {
                event("ZONE REPRISE · " + z.name + " (" + partName(br) + ") : terminée après la chute de " + it->second, WorldEvent::Kind::World);
                retake_.erase(it);
            } else if (!z.boss) {
                event(partName(br) + " · Zone terminée : " + z.name, WorldEvent::Kind::Branch);
            }
        }
        const uint32_t on = m & ~kObjectiveBits;
        for (const EffectInfo& e : br.effects)
            if (e.bit >= 0 && e.bit < 32 && ((on >> e.bit) & 1u) && !((links_[static_cast<size_t>(b)] >> e.bit) & 1u))
                event("TITAN · " + e.label, WorldEvent::Kind::World);
        links_[static_cast<size_t>(b)] = on;
    }
    for (int b = 0; b < static_cast<int>(branches_.size()); ++b) {
        if (b == heart_ || !gigabossDown(b) || ((finished_[static_cast<size_t>(b)] >> 31) & 1u)) continue;
        finished_[static_cast<size_t>(b)] |= 1u << 31;  // told once
        noteFall(b);
        const Branch& br = *branches_[static_cast<size_t>(b)];
        if (raid_.move)
            // Raid 2: worded for every guardian (« La Sentinelle » as « Le Jardinier ») and every world.
            event("MONDE · " + partName(br) + " : son gardien, " + br.gigaboss + ", est à terre (" + std::to_string(gigabossesDown()) + " / " +
                      std::to_string(partCount()) + " gardiens)",
                  WorldEvent::Kind::World);
        else
            event("MONDE · " + br.gigaboss + " est tombé — " + partName(br) + " détruit (" + std::to_string(gigabossesDown()) + " / 7 Gigaboss)",
                  WorldEvent::Kind::World);
    }
    // A group wiped: its players spectate; its zone waits for a waiting group to replace it (§40: never new players
    // from nowhere). At the heart nobody waits: its part of the heart's health stays counted.
    for (size_t i = 0; i < groups_.size(); ++i) {
        Group& g = *groups_[i];
        if (g.wiped || !g.session->run().wiped()) continue;
        g.wiped = true;
        g.waiting = false;
        const int zone = g.session->run().wipedZone();
        const Branch& br = *branches_[static_cast<size_t>(g.branch)];
        const ZoneInfo* z = br.zone(zone);
        const std::string where = (z ? z->name : std::string("?")) + " (" + partName(br) + ")";
        if (static_cast<int>(i) == viewed_ && seated_) {
            seated_ = false;  // the administrator spectates with the group
            g.session->setAdminSeated(false);
        }
        if (g.branch == heart_ && !asterionHeart()) {
            event("GROUPE ÉLIMINÉ · " + g.name + " dans " + where + " : ses joueurs regardent, sa part de la vie de " + br.gigaboss + " reste comptée",
                  WorldEvent::Kind::Danger);
            continue;
        }
        if (g.branch == heart_) {
            event("GROUPE ÉLIMINÉ · " + g.name + " dans " + where + " : ses joueurs regardent, sa part du Cœur reste comptée", WorldEvent::Kind::Danger);
            continue;
        }
        // Titan 23 / Horloger 6: its players spectate to the end of the raid; its place waits for a finished group to relieve
        // it, everything there kept as it is (both raids).
        retake_[{g.branch, zone}] = g.name;
        event("GROUPE ÉLIMINÉ · " + g.name + " dans " + where + " : ses joueurs regardent jusqu'à la fin du raid, sa place attend une relève",
              WorldEvent::Kind::Danger);
        if (!gigabossDown(g.branch)) vacancies_.push_back({g.branch, zone, g.id, tick_});
    }
    // §40: a group whose branch's gigaboss fell stays there, waiting (it never leaves to help a group that is only slow).
    // §42: its players spectate the groups still playing, until the seventh falls, a call for help or the raid's defeat.
    for (auto& gp : groups_) {
        Group& g = *gp;
        if (g.wiped || g.waiting || g.branch == heart_ || !gigabossDown(g.branch)) continue;
        g.waiting = true;
        g.waitingSince = tick_;
        const Branch& br = *branches_[static_cast<size_t>(g.branch)];
        if (heart_ >= 0 && gigabossesDown() >= heart_) continue;  // the seventh: everyone goes to the heart at once
        // Horloger 7: told kSpectateAfter later, when it leaves for a world no group started (dispatch) or spectates (below).
        if (raid_.move) continue;
        event("SPECTATEURS · " + g.name + " a fini la branche " + partName(br) + " (" + br.gigaboss +
                  " tombé) : ses joueurs regardent les autres groupes jusqu'à la chute des sept, un appel à l'aide ou la fin du raid",
              WorldEvent::Kind::Group);
    }
    // §42: kSpectateAfter after the fall (seen by its players), the group's instance stops: they watch the others. The
    // administrator who played in it keeps their place there (home_) and watches another group meanwhile.
    for (size_t i = 0; i < groups_.size(); ++i) {  // Horloger 6: both raids
        Group& g = *groups_[i];
        if (!g.waiting || g.spectating || g.wiped || tick_ < g.waitingSince + kSpectateAfter) continue;
        if (heart_ >= 0 && gigabossesDown() >= heart_) continue;  // the seventh: the heart opens below
        if (freeWorld() >= 0) continue;  // Horloger 7: a world nobody started waits for it (dispatch): never a spectator before
        g.spectating = true;
        if (raid_.move) {  // Horloger 7: every world taken (started, being played or finished)
            const Branch& br = *branches_[static_cast<size_t>(g.branch)];
            event("SPECTATEURS · " + g.name + " a fini le monde " + partName(br) + " (" + br.gigaboss +
                      " à terre) : ses joueurs regardent les autres groupes jusqu'à la chute des six gardiens, un appel à l'aide ou la fin du raid",
                  WorldEvent::Kind::Group);
        }
        if (seated_ && viewed_ == static_cast<int>(i)) {
            home_ = static_cast<int>(i);
            seated_ = false;
            g.session->setAdminSeated(false);
        }
    }
    // §41 (titan 16): the raid is lost at once when every group is wiped (nobody left to replace them), or when its time
    // is over with the heart standing (some Gigaboss still up, or the heart itself).
    if (outcome_ == Outcome::Running) {
        bool anyone = false;
        for (const auto& g : groups_) anyone = anyone || !g->wiped;
        if (!anyone && !groups_.empty()) {
            outcome_ = Outcome::DefeatWiped;
            endedAt_ = tick_;
            event("DÉFAITE · Tous les groupes sont éliminés : le raid est perdu", WorldEvent::Kind::Danger);
            return;
        }
        if (deadline() > 0 && tick_ >= deadline() && !heartFallen_ && raid_.move) {
            outcome_ = Outcome::DefeatTime;
            endedAt_ = tick_;
            const std::string standing = heart_ >= 0 ? branches_[static_cast<size_t>(heart_)]->gigaboss : std::string("?");
            event("DÉFAITE · Temps écoulé : " + std::to_string(setup_.minutes) + " min, " +
                      (gigabossesDown() < partCount() ? std::to_string(gigabossesDown()) + " / " + std::to_string(partCount()) + " gardiens tombés"
                                                      : standing + " debout") +
                      " : le raid est perdu",
                  WorldEvent::Kind::Danger);
            return;
        }
        if (deadline() > 0 && tick_ >= deadline() && !heartFallen_) {
            outcome_ = Outcome::DefeatTime;
            endedAt_ = tick_;
            event("DÉFAITE · Temps écoulé : " + std::to_string(setup_.minutes) + " min, " +
                      (gigabossesDown() < 7 ? std::to_string(gigabossesDown()) + " / 7 Gigaboss tombés" : std::string("le Cœur d'Asterion debout")) +
                      " : le raid est perdu",
                  WorldEvent::Kind::Danger);
            return;
        }
    }
    // The heart opens once the seven gigaboss fell: every group still playing goes to it.
    if (heart_ >= 0 && !heartOpen_ && gigabossesDown() >= heart_) {
        heartOpen_ = true;
        const Branch& hb = *branches_[static_cast<size_t>(heart_)];
        if (setup_.lairs)
            for (const ObjectiveInfo& o : hb.objectives)
                if (o.role != "gigaboss" && !o.optional) done_[static_cast<size_t>(heart_)] |= 1u << o.index;
        if (raid_.move)
            event("MONDE · Les " + std::to_string(partCount()) + " gardiens sont tombés : " + partName(hb) + " s'ouvre, tous les groupes y vont !",
                  WorldEvent::Kind::World);
        else
            event("MONDE · Les sept Gigaboss sont tombés : le Cœur d'Asterion est ouvert, tous les groupes y vont !", WorldEvent::Kind::World);
        vacancies_.clear();  // the branches are all fallen: nothing left to take back
        int fighters = 0;
        for (auto& g : groups_)
            if (!g->wiped && g->branch != heart_) {
                moveGroup(*g, heart_, startZone(heart_));
                ++fighters;
            }
        if (fighters > 1 && raid_.move)
            event(hb.gigaboss + " · " + std::to_string(fighters) + " groupes le combattent, chacun dans son instance : une seule vie pour tous, leurs dégâts additionnés",
                  WorldEvent::Kind::World);
        else if (fighters > 1)
            event("CŒUR · " + std::to_string(fighters) + " groupes le combattent, chacun dans son instance : une seule vie pour tous, leurs dégâts additionnés",
                  WorldEvent::Kind::World);
        return;
    }
    // §40: the waiting groups where the rules send them (twice a second); raid 2: to the world that needs them most.
    if (tick_ % 60 == 0) dispatch();  // Horloger 6: the same rules for both raids
}

RaidSimulation::Group* RaidSimulation::longestWaiting() {
    Group* best = nullptr;
    for (auto& gp : groups_) {
        Group& g = *gp;
        if (!g.waiting || g.wiped || g.branch == heart_) continue;
        if (!best || g.waitingSince < best->waitingSince) best = &g;  // ties: the lowest id (the order of groups_)
    }
    return best;
}

void RaidSimulation::dispatch() {
    if (heartOpen_) return;
    // Horloger 7 (docs/HORLOGER.md §22): kSpectateAfter after the fall it saw, a finished group goes to the first world no
    // group has started yet (the order of the hours), the group that has waited the longest first (ties: the lowest id),
    // until no such world is left; only then do the finished groups spectate (aggregate) and relieve the wiped ones below.
    for (int to = freeWorld(); to >= 0; to = freeWorld()) {
        Group* w = nullptr;
        for (auto& gp : groups_) {
            Group& g = *gp;
            if (!g.waiting || g.wiped || g.branch == heart_ || tick_ < g.waitingSince + kSpectateAfter) continue;
            if (!w || g.waitingSince < w->waitingSince) w = &g;
        }
        if (!w) break;
        event("EN ROUTE · " + w->name + " a fini " + partName(*branches_[static_cast<size_t>(w->branch)]) +
                  ", son gardien à terre : aucun groupe n'a encore commencé " + partName(*branches_[static_cast<size_t>(to)]) + ", il y va",
              WorldEvent::Kind::Group);
        moveGroup(*w, to, startZone(to));
    }
    // A finished group still waiting to go to a world nobody started (its players see their guardian's fall first): it never
    // relieves before (a world waiting for its first group comes first).
    if (freeWorld() >= 0) return;
    // A wiped group's place (in the order of the wipes): the finished group that has waited the longest relieves it in its
    // very instance (titan 23 / Horloger 6: everything there exactly as it was left). Its part fallen since: nothing to do.
    for (auto it = vacancies_.begin(); it != vacancies_.end();) {
        if (gigabossDown(it->branch)) {
            it = vacancies_.erase(it);
            continue;
        }
        // §41: never where a group still plays (Asterion: one group per branch). Horloger 6: a world is shared, the relief
        // goes even while other groups play there.
        if (!raid_.move && groupsPlaying(it->branch) > 0) {
            ++it;
            continue;
        }
        Group* w = longestWaiting();
        if (!w) return;  // nobody finished yet: the place waits
        Group* gone = nullptr;
        for (const auto& g : groups_)
            if (g->id == it->group) gone = g.get();
        if (!gone || !gone->session) {
            it = vacancies_.erase(it);
            continue;
        }
        const Branch& br = *branches_[static_cast<size_t>(it->branch)];
        const ZoneInfo* z = br.zone(it->zone);
        // §42: the call for help of a wiped group, answered by the finished group that has waited the longest (spectating or
        // not yet): its players stop watching and take its place, where it was.
        event("APPEL À L'AIDE · " + gone->name + ", éliminé dans " + (z ? z->name : std::string("?")) + " (" + partName(br) + ") : " + w->name +
                  (raid_.move ? ", qui a fini son monde" : ", qui a fini sa branche") +
                  ", quitte le mode spectateur et reprend sa place : tout y reste comme il l'a laissé",
              WorldEvent::Kind::World);
        relieveGroup(*w, *gone);
        it = vacancies_.erase(it);
    }
    // §41: nothing else (Asterion: no branch nobody plays, no second group in a branch: always seven groups, one per branch;
    // the Horloger: the worlds nobody started, above).
}

uint64_t RaidSimulation::hash() const {
    uint64_t h = 1469598103934665603ULL;
    for (const auto& g : groups_) {
        h = mix(h, g->session->hash());
        h = mix(h, (static_cast<uint64_t>(g->branch) << 8) | (g->wiped ? 1u : 0u) | (g->waiting ? 2u : 0u) | (g->spectating ? 4u : 0u));
    }
    for (uint32_t d : done_) h = mix(h, d);
    h = mix(h, static_cast<uint64_t>(heartTaken_));
    h = mix(h, static_cast<uint64_t>(outcome_));  // §41: the raid's end
    if (raid_.move) {  // raid 2 (Asterion's hash unchanged): the shared health of its guardians, the order of the repairs
        for (const auto& [key, part] : shared_) h = mix(h, (static_cast<uint64_t>(key.first) << 48) ^ (static_cast<uint64_t>(key.second) << 24) ^ static_cast<uint64_t>(part));
        for (int b : order_) h = mix(h, static_cast<uint64_t>(b));
    }
    return mix(h, tick_);
}

int RaidSimulation::botDeaths() const {
    int k = 0;
    for (const auto& g : groups_) k += g->session && !g->relievedBy ? g->session->botDeaths() : 0;  // a shared instance once
    return k;
}

int RaidSimulation::rescues() const {
    int k = 0;
    for (const auto& g : groups_) k += g->session && !g->relievedBy ? g->session->rescues() : 0;
    return k;
}

}  // namespace cosmic::raid
