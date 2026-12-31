#pragma once

#include <map>
#include <optional>
#include <string>

#include "game/levels/LevelData.h"

#include "engine/core/Json.h"
#include "engine/core/Paths.h"

namespace cosmic {

class ContentDatabase;
struct EnemyDefinition;
struct LevelData;

/// Identity of a level revision for online rankings: id, integer revision
/// (`metadata.revision` of the level file, 1 by default) and SHA-256 of the canonical
/// JSON of the file (parsed then re-serialised: independent of whitespace and line
/// endings, so Windows and Linux builds agree).
/// Version of the simulation rules. Bump it whenever a code change can alter how a run
/// plays out (physics, AI, damage, timers...), with the reference digests of
/// tests/test_determinism.cpp.
constexpr int kSimulationVersion = 57;  // 57 (des boss plus durs): what a blow leaves on Nova, the poison (« poison »: a heart every 2 s, never the last; her healing vials heal half meanwhile) and the burn (« burn »: a heart every 0.75 s, put out by water), the paralysis carried by every attack and shot (« stun », a slam's alone before), a slow carried by a dragon's dive and a golem's crush (game/gameplay/Afflictions.h); 56 (2.244): the armours of the regions of L'Outremonde (a creature slowed by the Conque, Nova hidden by the Chaudronne's steam, a shot sent back by the Facette, and the effects of a broken plate: bolt, crust, pool, petals, shards, decoy, energy, light); 55: the crystal that grows back (« crystal_regrow ») and the chiming crystals struck in order (« crystal_chime »); 54 (2.241): the strong currents of Les Lacs du dessous (game/player/WaterMounts.h): a current carries the creatures, the crates and the mounts (a mount's « current » share), turns as a whirlpool (« dir » cw / ccw, « pull ») and beats on a cycle (a jet: « on », « off », « warn », « phase »); a swimmer mount that surfs the waves (« surf ») or dives and keeps its depth (« dive »); 53 (2.24x): the gates of the regions still closed: the herse d'horloge (a « power_gate » of « time_slow », raised only while time is slowed near it), the lock that the Clé du Cœur opens (« om_serrure »), the base's teleporter (every balise touched in a closed region, from the Seuil); 52 (Les Cavernes de cristal): the crystals that take several blows (« crystal_block ») and those that only a mount's fire melts (« crystal_melt », a mount attack's « fire »); 51 (2.240): the bosses of the Mer de nuages: a dive that leaves a trail (« trail » on a dive, the lightning « shock »), a blade sweep after which the boss hangs tangled and exposed (« vulnerability » on a sweep), a boss with « deathSpawn » that divides and falls with the last of its brood; 50 (2.242): the crusher blocks (« crusher »: a solid block on a rhythm, a route or on the watch, which pushes what is in its way and crushes a body caught between it and a solid), the lava suit (« lava_suit », the Outremonde's « combinaison »: she swims in lava on a reserve), the lava mount (a mount's « lava »: it floats on lava, rides its waves; a lava geyser burns it); 49 (2.239): a geyser's pillar of sand (« geyser » « kind » « sand »: harmless, lifts no one, its top a platform that sets her on it as it rises under her feet); 48 (2.238): the geysers (« geyser »: a column of liquid on a cycle, lava and acid kill, water lifts and carries on its top) and the waves of a pool (« swell »: what hurts follows its moving surface); 47 (2.237): the black hole under the rooms of the Mer de nuages (« black_hole »: swallowed, hearts lost, back on the last safe ground; its draft above it), the Berger des lunes (a shot that stuns, a part hit only while he is stunned), the Hélico's rotor stopped by Down; 46 (2.236): a hit that paralyses (« stun »: the inputs ignored), a landing that shakes the whole room (« quake »), a creature that hovers above Nova (« above »); 45 (2.235): a moving platform that goes its way under a rider and drifts back home once left (« weighted »); 44 (2.230): Nova rides a crate a moving platform carries, a crate floats in water (« float »); 43 (2.229): the crates ride the moving platforms, a throw starts from where her head is and is never undone mid-air (« back » once at rest); 42 (2.223): an Outremonde creature may borrow the attacks of another (« creature:attack »); 41 (2.222): an Outremonde creature's health and blows apart, its attacks by band of distance (« outremondeDes »); 40 (2.221): a hit block hidden until struck from below, colour blocks by group and green passages; 39 (2.219): a thorn wall hidden at rest (« hidden »); 38 (2.218): a boss's carapace bared by a lever on a timer (« armor »); 6: energy 150, time slow, magnet, air dash, plasma bomb (special button),
                                       //    arena bosses keep their wounds when the player dies
                                       // 7: crouch in place (Down on the ground)
                                       // 8: energy costs by strength (charge shot = reference),
                                       //    a boss's creatures vanish with it
                                       // 9: guardians of Aethra (12 attack types, arena hazards:
                                       //    pull, ice, lava tide, thorn walls) and 4 powers
                                       //    (boomerang, frost nova, decoy, recall); earlier
                                       //    levels play exactly as before (same digests)
                                       // 10: keys per power slot (InputFrame bits 13-20,
                                       //    replays version 3): the key of a slot uses the
                                       //    power carried there, and two powers of the old
                                       //    special button can be carried together. A run
                                       //    with one button per power (replays version 2)
                                       //    plays exactly as before (same digests)
                                       // 11: daily challenge rules (game/gameplay/ChallengeRules.h,
                                       //    replays version 4): hearts, power slots, imposed
                                       //    powers, stations off, checkpoints off (a death goes
                                       //    back to the start with the challenge's start state).
                                       //    A run without a challenge plays exactly as before
                                       //    (same digests)
                                       // 12: the giga boss of the Noyau (2.33): rage counted in a
                                       //    phase, a last stand before dying, prisms with two
                                       //    beams, platforms in orbit, crust floors broken by an
                                       //    event, damage zones switched on by an event (and
                                       //    throwing Nova up), pickups shown by an event, the
                                       //    rage heard by the level. Earlier levels play exactly
                                       //    as before (same digests)
                                       // 13: (2.47.1) the clock starts when Nova can move: a
                                       //    skipped intro that shows her appearing no longer
                                       //    counts her materialisation (watching it gave ~1 s).
                                       //    The rankings are kept: no run became better.
                                       // 14: (2.62.2) an ambush (an arena without a boss) is not
                                       //    reset by a fall: it waits as Nova left it, its doors
                                       //    open to let her back in and closing behind her; an
                                       //    enemy of an ambush being fought that leaves its arena
                                       //    is brought back into it. The rankings are kept: a run
                                       //    without a fall in an ambush plays as before.
                                       // 15: (2.71) the attack strikes upwards (Up alone) or,
                                       //    in the air, downwards (Down alone), with the aim
                                       //    held when it started (the bounce of a strike downwards
                                       //    too). A replay recorded before (no version in the
                                       //    file) plays with its rules (GameWorld::
                                       //    simulationVersion): same digests. The rankings are kept.
                                       // 16: (2.76) a boss whose rules say so (Pyrrhax) fights by its
                                       //    hit parts (game/enemies/HitParts: its pose in the fixed
                                       //    step, the blows on the part they touch, its contact by its
                                       //    parts that hurt); an enemy that flees when weakened stays
                                       //    within fleeMaxDistance of where its flight began, cornered
                                       //    there. A replay of before plays with its box and its old
                                       //    flight (same digests); the rankings are kept, as the player
                                       //    asked.
                                       // 17: (2.76.2) every other boss fights by its hit parts
                                       //    (partsFromVersion 17 in data/enemies). The rankings are kept.
                                       //    Any part of a boss by parts hurts on contact, its red
                                       //    parts strike during their attacks (the player's rule,
                                       //    kWholeBodyContactSimulation); Pyrrhax's 16 is unchanged.
                                       // 18: (2.90) after a dash the enemies' blows miss the player
                                       //    0.15 s after it ends instead of 0.05 s (0.31 s in all for
                                       //    the dash of 0.16 s; kDashBlowGuardSeconds; the dash is not
                                       //    longer, the spikes keep 0.05 s): a general nerf of the
                                       //    bosses, as the player asked. A replay of before plays with
                                       //    its rules (same digests). The rankings are kept.
                                       // 19: (2.92) a level that opens on its intro holds its start
                                       //    until its clock starts (GameWorld::startHeld,
                                       //    kHeldStartSimulation): events, scenery, enemies, dangers
                                       //    and shots wait, the players only appear; the level starts
                                       //    at the same step for everybody, the intro watched or
                                       //    skipped. A replay of before plays with its rules (same
                                       //    digests). The rankings are kept, as the player asked.
                                       // 20: the slide's wider hitbox never starts inside a wall
                                       //    (kSlideInWallsSimulation): sliding flush against a wall
                                       //    or a closed door no longer goes through it, nor a low
                                       //    ceiling standing up out of a slide (dash, bounce, blow).
                                       //    A replay of before plays with its rules (same digests).
                                       // 21: a power used during a slide stands Nova up only where
                                       //    there is room (kPowerStandUpSimulation): she no longer
                                       //    runs through a low block. Replays of before: their rules.
                                       // 22: (2.112) a level plays the same however soon or late its
                                       //    parts are reached (kZoneClockSimulation, docs/online/REPLAY_FORMAT.md):
                                       //    every random choice from the stream of what makes it (an
                                       //    enemy's own, seeded from its identity), and each zone (between
                                       //    two checkpoints) waits as placed until a player comes near it,
                                       //    then runs on its own clock. Replays of before: their rules.
                                       //    The rankings start again (kRankingGeneration 9).
                                       // 23: Horlogerie (raid 2, docs/LEVEL_FORMAT.md): the eighteen clockwork
                                       //    objects (gears, pendulums, escapements, winding keys, time fields,
                                       //    loops and echoes of Nova, hour clocks…; game/gameplay/Clockwork.h):
                                       //    time fields and freezes scale the time of whatever is in them, the
                                       //    world hashes their state. Only additions: a level without any of them
                                       //    plays exactly as before (same digests); the rankings are kept
                                       // 24: (2.155) « Domptable »: a weakened creature with a `mount` block is
                                       //    tamed with Interact and ridden (its health first, its endurance,
                                       //    its attacks; game/player/PlayerMount.cpp). Only additions: no level
                                       //    of before holds one, they play exactly as before (same digests)
                                       //    (kRankingGeneration stays 9).
                                       // 25: (2.157) a flyer mount is steered (kFlyerControlSimulation): Jump held
                                       //    holds its height, Up climbs, Down comes down, its wings slow its fall.
                                       //    Only the levels with a flyer change (Drakonys 3 and 4, whose wyverne
                                       //    changes too: new fingerprints); the others play as before.
                                       // 26: (2.168) each kind of mount moves its own way (kMountFeelSimulation:
                                       //    the runner's gallop, the flyer's wing beats and glide, the climber's
                                       //    hold on a wall, the swimmer's momentum). Only the levels with a mount
                                       //    change (Drakonys 1 to 5, their signs too: new fingerprints); the
                                       //    others play as before (same digests, kRankingGeneration stays 9).
                                       // 27: (2.171) the rising lava of a tower (damage_zone style « rising »:
                                       //    speeds by height, deadly, remembered by each checkpoint, held after
                                       //    a respawn). Only Pyralis 4 (La Tour de Magma) has one; the other
                                       //    levels play as before (same digests, kRankingGeneration stays 9).
                                       // 28: (2.172) the rising lava's catch-up (« maxGap »: never further than
                                       //    that under the player). Only Pyralis 4 uses it (a new fingerprint); the
                                       //    other levels play as before (same digests, kRankingGeneration stays 9).
                                       // 29: (2.176) the mechanics of the editor: the wall of lava running sideways
                                       //    (« dir »), the lever on a timer, the colour blocks and their switch,
                                       //    the platforms on a beat, the floor boosts, the belts of their own
                                       //    speed. No level of the campaign has them yet: the others play as before
                                       //    (same digests, kRankingGeneration stays 9).
                                       // 30: (2.179-2.180) the logic circuit and the crate carried and thrown; the
                                       //    crate weighs on a pressure plate and a balance like a pushed block and comes
                                       //    back home from a pit. Only levels that hold one play differently (glacior_01:
                                       //    a new fingerprint); the others as before (same digests, kRankingGeneration 9).
                                       // 31: (2.181) the gravity zones (Nova falls up) and the mini-planets (Nova walks
                                       //    around them). No level of the campaign has them: the others play as before
                                       //    (same digests, kRankingGeneration 9).
                                       // 32: (2.183) a terrain block may give no grip on its sides (« grip »: no wall
                                       //    slide, no wall jump). No level of the campaign has one: the others play as
                                       //    before (same digests, kRankingGeneration 9).
                                       // 33: (2.184) a level may have several worlds (« worlds »), each walled on both sides
                                       //    and reached through portals. No level of the campaign has them: the others play as
                                       //    before (same digests, kRankingGeneration 9).
                                       // 34: (2.186) the pipes (Down on the mouth: out of the linked pipe) and the hit
                                       //    blocks (a head from below or a ground pound: a brick breaks, a block gives
                                       //    shards, a heart, care or a vine). Only Pyralis has them (new fingerprints);
                                       //    the others play as before (same digests, kRankingGeneration 9).
                                       // 35: (2.187) the moving platforms on a route of several stops (`path`) or a
                                       //    closed circuit (`loop`). No level of the campaign has them: the others play
                                       //    as before (same digests, kRankingGeneration 9).
                                       // 36: (2.210) L'Outremonde: an enemy's `force` (its health, its blows, its worth,
                                       //    its attacks' pace: Enemy::strengthen). No level of the campaign has it: the
                                       //    others play as before (same digests, kRankingGeneration 9).
                                       // 37: (2.216) the carried crate: Interact throws the crate she carries even when
                                       //    another is nearer (before, it lifted that one too), Down + Interact sets it
                                       //    down in front of her, and « back » brings a crate home from a shorter fall
                                       //    (kCarriedFirstSimulation). The campaign's crates are alone where they lie:
                                       //    it plays as before (kRankingGeneration 9).
                                       // 43: (2.229) the crates (carried and pushed) ride the moving platforms, one a
                                       //    platform rises into is lifted onto it; a throw leaves from her head as it is
                                       //    then; on a player's head a crate goes on ahead instead of freezing; « back »
                                       //    once it rests, or below the level (kCrateRideSimulation). Old records stay
                                       //    comparable: kRankingGeneration 9.
                                       // 44: (2.230) a player on a crate or push block that a moving platform carries
                                       //    goes with it; a crate floats in water, its top third out (« float », on by
                                       //    default; lava and acid still sink it) (kCrateRiderSimulation). Old records
                                       //    stay comparable: kRankingGeneration 9.
/// 2.62: version of the rules of cooperation (docs/COOP.md): a team of 2 or 3 players in one
/// world. It changes nothing for a solo run (kSimulationVersion and its digests are the same);
/// a team's attempts carry it, and any change of the team rules (solid players, revivals,
/// standby, the team's frame...) bumps it with the reference digests of tests/test_coop.cpp.
constexpr int kCoopSimulationVersion = 40;  // 40 (des boss plus durs): the poison and the burn (simulation 57), an older game refused; 39 (2.244): the armours of the regions of L'Outremonde (simulation 56), an older game refused; 38: the regrowing crystal and the chimes (simulation 55), an older game refused; 37 (2.241): the strong currents and the mounts of the water (simulation 54), an older game refused; 36 (2.24x): the herse d'horloge, the lock of the Cœur, the base's teleporter (simulation 53), an older game refused; 35 (Les Cavernes de cristal): the resistant and melting crystals (simulation 52), an older game refused; 34 (2.240): the bosses of the Mer de nuages (simulation 51), an older game refused; 33 (2.242): the crusher blocks, the lava suit and the lava mount (simulation 50), an older game refused; 32 (2.239): the geysers' pillar of sand (simulation 49), an older game refused; 31 (2.238): the geysers and the waves of a pool (simulation 48), an older game refused; 30 (2.237): the black hole, each player for herself (simulation 47), an older game refused; 29 (2.236): the paralysis and the shaking floor (simulation 46), an older game refused; 28 (2.235): the platforms that move under a rider (simulation 45), an older game refused; 27 (2.230): Nova on a carried crate, the crates float (simulation 44), an older game refused; 26 (2.229): the crates on the moving platforms, a throw never undone mid-air (simulation 43), an older game refused; 25 (2.223): the attacks borrowed from another creature (simulation 42), an older game refused; 24 (2.222): the Outremonde's creatures by band of distance (simulation 41), an older game refused; 23 (2.221): hidden hit blocks, colour groups and passages (simulation 40), an older game refused; 22 (2.219): a thorn wall hidden at rest (simulation 39), an older game refused; 21 (2.218): a boss's carapace bared by a lever on a timer (simulation 38), an older game refused; 20 (2.216): the carried crate first, set down with Down (simulation 37), an older game refused; 19 (2.210): the force of the Outremonde's creatures (simulation 36), an older game refused; 18 (2.187): the platforms on a route of several stops or a circuit (simulation 35), an older game refused; 17 (2.186): the pipes and the hit blocks (simulation 34), an older game refused; 16 (2.184): the worlds of a level (simulation 33), an older game refused; 15 (2.183): the walls without grip (simulation 32), an older game refused; 14 (2.181): the gravity zones and the mini-planets (simulation 31), an older game refused; 13 (2.180): the circuit and the carried crate (simulation 30), an older game refused; 12 (2.176): the mechanics of the editor (simulation 29), an older game refused. 11 (2.172): the rising lava's catch-up (simulation 28), an older game refused. 10 (2.171): the rising lava of a tower (simulation 27), an older game refused. 9 (2.168): each mount moves its own way (simulation 26), an older game refused. 8 (2.157): the steered flyer (simulation 25), an older game refused. 7 (2.155): the mounts (simulation 24), an older game refused (records
                                           // kept). 6 (2.124): the clockwork objects (simulation 23) in a team's
                                           // world: an older game, which does not know them, is refused instead of
                                           // drifting apart (the records kept: the rules of the levels without them
                                           // are unchanged). 2 (2.75): the players pass through each other (no
                                           // body, no ally's head to stand on). A team replay of
                                           // version 1 plays with its solid players (GameWorld::
                                           // setCoopVersion): same digests.
                                           // 3 (2.77): a soul waits on the player's last SAFE place
                                           // (firm ground out of every liquid and danger; lifted above
                                           // a liquid rising over it), and a revival is HELD
                                           // (« Interagir » 2 s near the soul; let go, it stops).
                                           // Replays of versions 1 and 2 keep their rules.
                                           // 4 (2.80): a passage that closes behind the players (an
                                           // arena's doors, a door, a gate or a laser an event closes)
                                           // waits, open, until every player still there (in play, or
                                           // down while a revival can raise them) is through it
                                           // (GameWorld::teamThrough). Replays of 1 to 3 keep theirs.
                                           // 5: a player revived comes back with ALL their hearts
                                           // (2 s invulnerable, as before); a power tablet offered to a
                                           // player whose slots are full no longer stops the world: that
                                           // player alone is set aside (Presence::Aside: frozen, visible,
                                           // intangible, invulnerable, ignored by the enemies) until their
                                           // own frame brings the choice (InputFrame::choice). Raids too
                                           // (TITAN_REVISION 18). Replays of 1 to 4 keep their rules (half
                                           // the hearts, the world waiting); the Duo / Trio records stay
                                           // (made under the harder rules).
/// Generation of the rankings, part of every ranked fingerprint. It follows
/// kSimulationVersion when a change makes earlier runs incomparable (records and replays of
/// different generations are never mixed). A change that only adds a possibility and
/// leaves every earlier run valid keeps it, so the records are kept:
///   6 -> simulation 6 and 7 (7 adds crouching in place: earlier runs never crouched).
///   8 -> simulation 8 (2.17: energy costs and minions changed: the rankings start again),
///        9 (2.20: only additions — new guardians, attacks and powers — the records stay)
///        10 (2.24: keys per power slot; the moves and powers are the same, earlier runs
///        stay valid and comparable), 11 (2.32: the challenge rules only apply to a
///        challenge run; every other run plays as before, the records stay) and 12 (2.33:
///        only additions for the giga boss's level; every earlier run plays as before),
///        13 (2.47.1), 14 (2.62.2: ambushes kept after a fall; the records stay, as the
///        player asked) and 15 (2.71: the attack upwards and downwards; the records stay, as
///        the player asked, and the replays recorded before play with their own rules), 16 (2.76:
///        Pyrrhax by its hit parts, the flight of the weakened enemies bounded; the records stay, as
///        the player asked, and the replays recorded before play with their own rules), 17 and
///        18 (2.90: the blows miss a little longer after a dash; the records stay, as the player asked,
///        and the replays recorded before play with their own rules) and 19 (2.92: the level waits for
///        the clock at its start, the intro watched or skipped; the clock already started at the same
///        moment: the records stay, as the player asked, and the replays recorded before play with
///        their own rules).
///   9 -> simulation 22 (2.112: each enemy draws from its own stream and each zone of a level waits for the
///        players: the choices of the enemies and the state of every zone met change, the earlier runs are not
///        comparable any more: every record and ranking starts again, as the player asked)
///        and 23 (Horlogerie: only new objects; no earlier level holds one, its records stay comparable)
///        and 24 (2.155, « Domptable »: only new creatures; no earlier level holds one, its records stay comparable).
constexpr int kRankingGeneration = 9;
/// The first version of the game of kRankingGeneration (bump it with it). Every fingerprint
/// computed by an older game holds another generation: no game of this one can play or rank
/// that revision, even one published online by an administrator (its file prints differently
/// here). `--online-manifest` writes it (`ranking_since`) so that the registration of a release
/// (server/scripts/levels-migration.mjs, POST /admin/levels) replaces such a current revision.
inline constexpr const char* kRankingGenerationSince = "2.112.0";

struct LevelFingerprint {
    std::string levelId;
    int version = 1;
    std::string hash;
};

std::optional<LevelFingerprint> fingerprintLevelFile(const fs::path& file, std::string* error = nullptr);
std::optional<LevelFingerprint> fingerprintLevelJson(const Json& level);
/// Fingerprint of a ranked level: the level, every enemy and power definition it uses
/// (recursively), the player configuration and kRankingGeneration. Two runs with the same
/// fingerprint, seed and inputs play out identically. A campaign level bound to enemy
/// revisions (2.45, `metadata.enemyRevisions`) is printed with those definitions; nullopt when
/// this game does not have one of them.
std::optional<LevelFingerprint> fingerprintRankedLevel(const ContentDatabase& content, const Json& level);

/// Fingerprint of what a community level plays like: geometry, objects, events, cinematics,
/// timer, start powers, the definitions of its enemies and powers, the player and the
/// simulation version - but not its id, name, description, author, music or metadata, and
/// enemy / power references are replaced by a digest of their definition. So a copy of the
/// level installed on another computer (where the importer may rename the level or its
/// definitions) has the same fingerprint as the author's: the author's completion replay and
/// the players' replays are matched with it (Cosmic Online, community levels).
/// An enemy as it plays, for the fingerprints: appearance-only settings added after 2.7
/// (beam textures and thickness) are left out, so that changing the look of an attack
/// never changes a level's fingerprint (nor drops its records).
Json gameplayEnemyJson(const EnemyDefinition& d);

std::string fingerprintGameplay(const ContentDatabase& content, const LevelData& level);

/// Fingerprints of the built-in levels (cached after the first computation).
class LevelFingerprints {
public:
    const LevelFingerprint* get(const ContentDatabase& content, const std::string& levelId);
    void clear() { cache_.clear(); }

private:
    std::map<std::string, std::optional<LevelFingerprint>> cache_;
};

/// Builds the manifest of every built-in level (fingerprint, totals, spawn and exit, time
/// limits) used to register level revisions on the server (`--online-manifest`). The
/// spawn is measured by running the intro of the level in a headless world.
Json buildOnlineManifest(ContentDatabase& content, std::string* error = nullptr);
/// Manifest entry of one level (also used by the integration tests with their own level).
Json onlineManifestEntry(const ContentDatabase& content, const LevelData& level, const LevelFingerprint& fp);

}  // namespace cosmic
