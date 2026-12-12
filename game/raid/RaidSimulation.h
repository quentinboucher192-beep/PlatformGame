#pragma once

// 2.77: « Simuler un raid complet » (ADMINISTRATION › Raids › Tester Asterion, docs/RAIDS.md §21): the
// whole clan raid played LOCALLY by simulated players — the seven branches with their zones (each
// branch's armory first), then the Cœur d'Asterion with every group — with the rules of a real raid and
// what the server would do between the instances, here in the same program, step by step:
//
// * groups (§41, titan 16): ALWAYS seven instances (raid::TestSession), group k in branch k, never two in a
//   branch; the raid's 14 to 56 players spread over them as evenly as possible (2 to 8 each, seat 0 the free
//   place the administrator may take);
// * §41 (the clan's rules): a group whose branch's gigaboss fell STAYS there, « en attente »; it never goes to
//   help a group that is only slow or weakened. A waiting group leaves its branch only to REPLACE a group wiped
//   elsewhere (titan 23, docs/RAIDS.md « Le groupe de relève reprend tout tel quel »): it takes over that group's very
//   instance (its TestSession, RaidRun::relieve): every zone exactly as the wiped group left it (objectives, the boss's
//   health and phase, checkpoints, monsters dead or alive, mechanisms), its players arriving at the last checkpoint.
//   Nobody waiting: the place waits. A wiped group never plays again (its players spectate to the end of the raid).
//   A pair of objectives (each branch's zone 4, the Torse's plates) is done by the group itself, split in two
//   (RaidRun: both halves within 3 s);
// * the end: the heart's fall is the victory; the raid lasts `minutes` (60, the standard raid): at its end with the
//   heart standing, or at once when every group is wiped, it is lost (« Défaite : temps écoulé », « Défaite : tous
//   les groupes éliminés »);
// * the branch's state: what each group did, accepted at once for every group of the branch (as the
//   server after the consensus), and the titan's links (an objective of one branch acting on another)
//   computed from it like server/src/raidMap.ts statesOf;
// * a group wiped (every player down at once): its players spectate for the rest of the raid, its place is « à
//   reprendre » until a waiting group relieves it (no new players ever come from nowhere; wiped groups served in the
//   order of their wipes, the group that finished first answering first);
// * §42: a group whose gigaboss fell before the seven SPECTATES kSpectateAfter later: its instance no longer steps (nothing
//   more is played there) and its players watch the groups still playing, until the seventh falls (the heart), a call for
//   help (a group wiped: the finished group that has waited the longest replaces it there) or the raid's defeat. The
//   administrator who played in it keeps their place there (home()) while they watch another group, and plays again with
//   it at its next move;
// * the seven gigaboss fallen: the heart opens, every group still playing goes to it, each in its own
//   instance (several at once); its health is ONE for all of them (each instance's part summed, what the
//   others took given to each, its phase, the relics validated: server/src/raidHeart.ts), and its fall is
//   the end of the raid;
// * world events: the titan's feed (objectives, zones finished, links, gigaboss fallen, wipes,
//   waiting groups, replacements, the heart); the titan's map (each part's state), the contributions of every group.
//
// Raid 2 « L'Horloger » (docs/HORLOGER.md §22): the same simulation for every raid of the catalogue (SimSetup::raid,
// raid::CatalogEntry::Simulation): its parts with a gigaboss in parallel (the six worlds), then its final branch (the final
// route, la Montée, and l'Innommé). Its groups are of 8 complete (the last the rest), spread over the worlds in the order of
// the hours; a world is shared (what a group does there counts for every group in it, its guardian's health is ONE for every
// instance that fights it: each instance's largest part kept, the others' given to each, as « world_boss »); Horloger 7: a
// group whose world's guardian fell first goes (kSpectateAfter later) to a world NO group has started yet (the first in the
// order of the hours: freeWorld()), and spectates only once every world is taken (started, being played or finished); then
// Horloger 6's rules, as Asterion's — a wiped group never comes back, a spectating group relieves a wiped one in its very
// instance (even while other groups still play in that world), nobody finished: the place waits; the six guardians
// fallen, every group still playing climbs
// the final route, each in its own instance, l'Innommé's phases in the order the worlds were repaired, its health shared;
// its fall is the victory, 120 min the raid's length (the catalogue's format).
//
// NOTHING is sent anywhere: no network, no report (every RaidRun is a test), no reward. Deterministic:
// the same administrator's frames (and the same choices of group, at the same steps) give the same raid.
// The groups the administrator does not watch are simulated without being drawn; « accéléré » steps them
// `background` times for each step of the raid (said on the screen).

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "game/raid/Difficulty.h"
#include "game/raid/RaidTest.h"

namespace cosmic::raid {

struct SimSetup {
    /// Raid 2: the raid simulated (its catalogue's id, raid::CatalogEntry): its parts, its groups and what a group does once
    /// its part fell (CatalogEntry::Simulation). Asterion by default (and when the catalogue does not know it).
    std::string raid = "asterion";
    /// §41 (titan 16): the raid's players (14 to 56, the administrator's place counted), spread over ALWAYS seven groups
    /// (one per branch, 2 to 8 each, as even as possible). Raid 2: 8 to 56, in groups of 8 (the catalogue's bounds).
    int players = 35;
    /// 2.77.3 (« Joueurs par groupe »): the administrator's seat of a group they are not in is played by a
    /// simulated player too. Off: that seat stays free.
    bool fullGroups = false;
    bool invincible = true;              // the administrator's seat
    bool botsInvincible = false;         // the simulated players too (a test only)
    BotSkill skill = BotSkill::Skilled;
    int background = 1;                  // steps of each group not watched per step of the raid (1, 2 or 4)
    int startPhase = 1;                  // of every gigaboss (tests)
    int heartStartPhase = 0;             // of the heart (tests; 0: startPhase)
    int difficulty = kDifficultyDefault;  // titan 13: of every gigaboss and the heart (1 to 5)
    /// Tests (« configuration réduite »): each branch starts at its lair, the objectives before it given
    /// as done by other groups; the heart at its arena. The real lairs, the real heart.
    bool lairs = false;
    /// Tests: the branches (parts) whose gigaboss is given as already fallen (validated, as if other groups had
    /// beaten it) — those the simulated players cannot beat yet (docs/RAIDS.md §21, limits).
    std::vector<std::string> given;
    /// 2.79: the test's two rescues (a simulated player put on its mechanism or further on its path); off for the
    /// measures (docs/RAIDS.md §28: only their inputs).
    bool rescues = true;
    /// §41: how long the raid lasts (the standard raid: 60 min): the heart still standing then, the raid is lost. 0: no end
    /// (the measures that go on).
    int minutes = 60;

    static constexpr int kGroups = 7;
    static constexpr int kMinPlayers = 14;
    static constexpr int kMaxPlayers = 56;
    /// §41: the players of group k (0-based): as even as possible (sizes differ by one at most).
    static int groupSize(int players, int k) { return players / kGroups + (k < players % kGroups ? 1 : 0); }
};

/// The places of each group of a simulated raid of `players` (the administrator's counted): `groupSize` 0, one group per part
/// (`parts` groups, as even as possible: §41); N, groups of N complete, the last the rest (raid 2: groups of 8).
std::vector<int> simGroupSizes(int players, int parts, int groupSize);
/// What « Simuler un raid complet » plays for a raid of the catalogue (Asterion's when unknown): its parts with a gigaboss
/// (in parallel), its final branch, the bounds of its players, its groups and its length.
struct SimRaid {
    std::vector<const Branch*> parts;  // in their order (Asterion: the seven branches; raid 2: the six worlds)
    const Branch* final = nullptr;     // the heart, the final route
    int minPlayers = SimSetup::kMinPlayers, maxPlayers = SimSetup::kMaxPlayers, defaultPlayers = 35;
    int groupSize = 0;   // 0: one group per part
    bool move = false;   // a group whose part fell goes to a part not done yet
    int minutes = 60;    // its default format's
    std::string heartLabel;  // « le Cœur », « l'Innommé »
    /// The places of each group for `players` (clamped to its bounds).
    std::vector<int> groups(int players) const;
};
SimRaid simRaidOf(const std::string& raid);

class RaidSimulation {
public:
    struct Group {
        int id = 0;               // 1-based, in the order they were formed
        std::string name;         // « Groupe 3 »
        int branch = 0;           // index in branches() (the heart: heartIndex())
        /// Its instance. Titan 23 / Horloger 6: a relief SHARES the wiped group's (the same instance taken over: its
        /// spectators still see it, the relief plays it on).
        std::shared_ptr<TestSession> session;
        bool wiped = false;       // its players spectate
        /// §40: « en attente »: its branch's gigaboss fell; it stays there until a group is wiped (it relieves
        /// it) or the heart opens.
        bool waiting = false;
        uint32_t waitingSince = 0;  // the raid's step it began to wait at
        /// §42: kSpectateAfter steps after that fall (its players see it), they SPECTATE: its instance no longer steps,
        /// they watch the groups still playing until the heart opens, a call for help or the raid's defeat.
        bool spectating = false;
        int relieves = 0;         // §40: the id of the wiped group it replaced (0: none)
        int relievedBy = 0;       // titan 23: the id of the group that took over its instance (0: none)
        int seats = 1;            // §41: its places (2 to 8: the administrator's free place and the simulated players)
        int moves = 0;            // branches it went to after the first
        int heartBase = -1;       // tests started at a later phase: its part of the heart's health at that start (no damage)
        uint32_t formed = 0;      // the raid's step it was formed at
        int stint = 0;            // raid 2: its instance (a new one at each move): the key of its part of a shared health
        /// 2.79 (display only, never in the hash): what the group did in each branch it left (moveGroup): its
        /// players' contributions there and its zones' tables (the contributions table shows each part's groups).
        struct Stint {
            int branch = 0;
            std::vector<ZoneContribution> rows;
            std::vector<ZoneFinish> finishes;
            std::vector<Contribution> records;         // its players' records there (the pause's « Contributions »)
            std::vector<RaidRun::MissionLog> missions;  // raid 2: the missions done there and who took part
        };
        std::vector<Stint> past;
    };
    struct WorldEvent {
        std::string text;
        uint32_t tick = 0;
        enum class Kind : uint8_t { Group, Branch, World, Danger } kind = Kind::World;
    };
    /// A part of the titan on its map (asterion::State's words).
    enum class PartState : uint8_t { Unknown, Intact, Attacked, Weakened, Destroyed };

    RaidSimulation(WorldServices services, const SimSetup& setup);
    bool begin();
    /// One step of the raid: the administrator's frame on their seat (when they hold one).
    void step(const InputFrame& admin);
    /// 2.80 (docs/RAIDS.md « Tester avec des joueurs invités »): a real player invited by the administrator on a seat (1 and up) of a
    /// group (an index in groups()), with the frame they played at this step.
    struct Human {
        int group = 0;
        int seat = 1;
        InputFrame frame;
    };
    /// The same step with the invited players' frames: their seats are theirs (their simulated players
    /// neither think nor are rescued); a seat absent from `humans` is its simulated player's again.
    /// The test relayed to every computer gives every one of them the same steps (the same digest).
    void step(const InputFrame& admin, const std::vector<Human>& humans);
    /// 2.80: the invincible seats of a group (bit = seat): the administrator's seat 0 (SimSetup::invincible)
    /// and the invited players ticked « Invincible »; applied from the next step on.
    void setInvincibleSeats(int group, uint32_t seats);

    const SimSetup& setup() const { return setup_; }
    const std::vector<std::unique_ptr<Group>>& groups() const { return groups_; }
    Group& group(int g) { return *groups_[static_cast<size_t>(g)]; }
    const Group& group(int g) const { return *groups_[static_cast<size_t>(g)]; }
    const std::vector<const Branch*>& branches() const { return branches_; }
    int heartIndex() const { return heart_; }
    /// The branch's state given to its instances now (objectives validated, links of the titan on).
    uint32_t mask(int branch) const;
    bool gigabossDown(int branch) const;
    int gigabossesDown() const;
    bool heartOpen() const { return heartOpen_; }
    bool heartFallen() const { return heartFallen_; }
    /// Ten-thousandths of the heart's shared health taken (every heart instance), its phase (1-4, 5 fallen).
    int heartTaken() const { return heartTaken_; }
    int heartPhase() const;
    int relics() const;
    uint32_t tick() const { return tick_; }
    /// The zones « à reprendre » of a branch: zone → the group that fell there.
    std::map<int, std::string> retake(int branch) const;
    /// §40: a wiped group's place, until a waiting group replaces it (oldest first): its branch, the zone where it
    /// fell, its id, the step.
    struct Vacancy {
        int branch = 0, zone = 0, group = 0;
        uint32_t tick = 0;
    };
    const std::vector<Vacancy>& vacancies() const { return vacancies_; }
    /// The branch where group k (0-based) starts (§41: branch k; raid 2: the worlds in turn).
    int startBranch(int k) const { return heart_ > 0 ? k % heart_ : k; }
    /// Raid 2: what the simulation plays (its parts, its final branch), whether its groups move once their part fell, and how
    /// many parts have a gigaboss (7 for Asterion, the six worlds).
    const SimRaid& raid() const { return raid_; }
    bool moves() const { return raid_.move; }
    int partCount() const { return heart_ >= 0 ? heart_ : static_cast<int>(branches_.size()); }
    /// Raid 2: the worlds in the order they were repaired (their index in branches()), and a part's shared gigaboss (its
    /// guardian: one health for every instance) taken so far, in ten-thousandths (-1: not shared, as Asterion's seven).
    const std::vector<int>& repairOrder() const { return order_; }
    int sharedTaken(int branch) const;
    /// §41: how the raid ends (the heart's fall, the time over, every group wiped), and the step it did.
    enum class Outcome : uint8_t { Running, Victory, DefeatTime, DefeatWiped };
    Outcome outcome() const { return outcome_; }
    uint32_t endedAt() const { return endedAt_; }
    /// The step the raid ends at with the heart standing (0: none).
    uint32_t deadline() const { return setup_.minutes > 0 ? static_cast<uint32_t>(setup_.minutes) * 60u * static_cast<uint32_t>(kSimHz) : 0u; }
    PartState partState(int branch) const;
    /// The raid's step a part's gigaboss fell at (the heart: heartIndex()), 0 while it stands. Display only (the pause's
    /// « Contributions »: « vaincu à … »), never in the hash.
    uint32_t fellAt(int branch) const;
    const std::vector<WorldEvent>& feed() const { return feed_; }

    // ---------------------------------------------------------------- the administrator
    /// The group shown (played or watched), and whether the administrator holds its free place.
    int viewed() const { return viewed_; }
    bool seated() const { return seated_; }
    /// §42: the group whose free place the administrator keeps while its players spectate (its gigaboss fell before the
    /// seven), -1 none: they watch another group meanwhile (watch()) and play again with it at its next move (a call for
    /// help, the heart). place(): the group whose place they hold, played or spectating (-1: none).
    int home() const { return home_; }
    /// The group whose place the administrator keeps while they are DOWN in it and watch another group (watch()): their
    /// seat stays theirs (never handed to the AI nor freed: their soul waits there for an ally); as soon as they are back
    /// in play (revived, or by any rule) they are seated there again and the view comes back to them. -1: none.
    int downHome() const { return downHome_; }
    int place() const { return seated_ ? viewed_ : downHome_ >= 0 ? downHome_ : home_; }
    /// Takes the free place of group `g` (false: wiped, spectating, or no place; their place kept elsewhere is left);
    /// watch(): spectator of `g` (a place kept stays kept); leavePlace(): no place any more (seated or kept).
    bool join(int g);
    void watch(int g);
    void leavePlace();
    /// §42: the groups still playing (neither wiped nor spectating), in their order: what a spectator can watch.
    std::vector<int> playing() const;
    /// Horloger 7 (docs/HORLOGER.md §22): the first world, in the order of the hours (the catalogue's), that no group has
    /// started yet and whose guardian stands; -1 when every world is taken (started, being played or finished), or for a
    /// raid whose groups keep their part (Asterion). A group that finished its world goes there before it spectates.
    int freeWorld() const;
    /// §42: how long after its gigaboss's fall a finished group's players spectate (they see the fall first).
    static constexpr uint32_t kSpectateAfter = 5u * static_cast<uint32_t>(kSimHz);

    // ---------------------------------------------------------------- measures (display only)
    double lastStepMs() const { return lastMs_; }
    double avgStepMs() const { return avgMs_; }
    double maxStepMs() const { return maxMs_; }
    /// World steps done by all the groups since the start.
    uint64_t worldSteps() const { return worldSteps_; }
    /// 2.79: the simulated players put down so far (every group), and the test's rescues.
    int botDeaths() const;
    int rescues() const;
    uint64_t hash() const;

private:
    /// Notes the step a part's gigaboss fell at (display only: fellAt()).
    void noteFall(int branch);
    Group& form(int branch, int zone, const std::string& name, uint32_t extraMask, int seats);
    void aggregate();
    void moveGroup(Group& g, int branch, int zone);
    /// Titan 23 / Horloger 6: `g` (a finished group) takes over the instance of `wiped` exactly as it was left.
    void relieveGroup(Group& g, Group& wiped);
    int indexOf(const Group& g) const;
    /// §41: the waiting groups sent where the rules allow: to replace a wiped group, nothing else; Horloger 7: first to a
    /// world no group has started yet (freeWorld()).
    void dispatch();
    Group* longestWaiting();
    int startZone(int branch) const;
    int groupsIn(int branch) const;  // not wiped
    int groupsPlaying(int branch) const;  // §42: neither wiped nor waiting (finished)
    int realPart(Group& g, int own) const;
    void event(std::string text, WorldEvent::Kind kind);
    /// The heart of Asterion (its own shared state, raidHeart.ts), not a gigaboss whose health is shared (raid 2).
    bool asterionHeart() const;
    /// Raid 2: each instance's part of a shared gigaboss (its largest, as the server keeps it), the others' given to each.
    void readShared();
    int sharedOthers(const Group& g) const;
    /// Raid 2: its groups formed (`moves`: groups of 8 over its `parts` worlds) and the raid's first lines.
    bool beginMoving(int parts);
    /// Raid 2: the order of l'Innommé's phases (the worlds repaired, then the others in their order).
    std::vector<int> worldOrder() const;

    WorldServices services_;
    SimSetup setup_;
    SimRaid raid_;
    std::map<std::pair<int, int>, int> shared_;  // raid 2: (branch, stint) → that instance's part of its gigaboss's health
    std::vector<int> order_;                     // raid 2: the worlds in the order they were repaired
    std::vector<uint8_t> repaired_;
    int stints_ = 0;
    std::vector<const Branch*> branches_;  // the seven, then the heart
    int heart_ = -1;
    std::vector<std::unique_ptr<Group>> groups_;
    std::vector<uint32_t> done_;           // per branch: the objectives validated (bits below 24)
    std::vector<uint32_t> finished_;       // per branch: the zones finished (told once)
    std::vector<uint32_t> links_;          // per branch: the links on (told once)
    std::vector<uint8_t> visited_;
    std::map<std::pair<int, int>, std::string> retake_;  // (branch, zone) → the group wiped there
    std::vector<Vacancy> vacancies_;       // §40
    Outcome outcome_ = Outcome::Running;  // §41
    uint32_t endedAt_ = 0;
    std::vector<uint32_t> fellAt_;  // display only (fellAt())
    bool heartOpen_ = false, heartFallen_ = false;
    int heartTaken_ = 0;
    int viewed_ = 0;
    bool seated_ = true;
    int home_ = -1;  // §42
    int downHome_ = -1;  // their place, kept while they are down and watch another group (downHome())
    /// Whether the administrator's seat (0) of group `gi` is down (in the world of its own zone).
    bool adminDown(int gi) const;
    /// Back on the place kept while down (downHome_): revived (or back in play), wiped or finished meanwhile.
    void checkDownHome();
    uint32_t tick_ = 0;
    std::vector<WorldEvent> feed_;
    std::map<int, uint32_t> invincible_;  // 2.80: per group (index), when set
    double lastMs_ = 0.0, avgMs_ = 0.0, maxMs_ = 0.0;
    uint64_t worldSteps_ = 0;
};

}  // namespace cosmic::raid
