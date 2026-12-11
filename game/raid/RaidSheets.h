#pragma once

// 2.73: the sheets of Asterion and of its seven gigaboss (CLANS › RAIDS › « Fiches », the sheet of an
// event, the lair of each branch map: ui/screens/RaidSheetsScene). Shown to every player, whether
// they met them or not (nothing is hidden: no lock, no « ??? »).
//
// Everything comes from the game's own data, never written twice:
// * the words: data/raids/asterion_sheets.json (lore, each mechanism of a routine, how to avoid
//   each kind of attack, the heart). Its numbers are slots ({0}…) filled from the rules the
//   routines read (metadata.raid.gigaboss of the lair, zone 8 of the branch) or from the routines'
//   own constants (game/raid/GigabossTunables.h): a tunable changed there changes its sheet;
// * the gigaboss itself: its definition (data/enemies: phases, attacks, last stand, difficulty);
// * where it lives: its branch's catalogue (data/raids/asterion/<part>: lair, expedition, the
//   objective of its fall, the links of the titan);
// * its part of the titan: data/raids/asterion.json (name, what destroying it does);
// * its rewards: the achievements (its badge, condition « raid_reward ») and the cosmetics of the
//   raid (« raid »: "asterion").
//
// A sheet is added by data: an entry of `gigaboss` names its part, its enemy and (when it is not
// zone 8 of the part's branch) its lair. The heart's own fight comes that way (its part
// « coeur »); until then Asterion's sheet says what is known of it (`asterion.heart`).
//
// Pure: no screen, no world. Tested by tests/test_raid_sheets.cpp.

#include <map>
#include <set>
#include <string>
#include <vector>

#include "engine/core/Json.h"
#include "game/enemies/HitParts.h"
#include "game/raid/BossHitboxes.h"

namespace cosmic {
class ContentDatabase;
class AchievementCatalog;
class CosmeticCatalog;
struct EnemyDefinition;
}  // namespace cosmic

namespace cosmic::raid {

struct GigabossRules;

/// A value of the sheets' data in French ("1,5", "8 / 6,5 / 5"); `ok` false when `ref` does not
/// resolve in `rules` (the lair's metadata.raid.gigaboss). See the comment of
/// data/raids/asterion_sheets.json for the forms of `ref`.
std::string sheetValue(const std::string& ref, const Json& rules, bool* ok = nullptr);
/// A text of the sheets' data: a string, or {"text": "…{0}…", "values": [refs]} with its slots
/// filled. What does not resolve is shown « ? » and named in `problems`.
std::string sheetText(const Json& line, const Json& rules, std::vector<std::string>* problems = nullptr);
/// The phases (1-based, among `phaseCount`) of a mechanism's `phases`: a list, "all",
/// "range:<path>", "from:<path>", "nonzero:<path>". Empty with `ok` false when it does not resolve.
std::vector<int> sheetPhases(const Json& spec, const Json& rules, int phaseCount, bool* ok = nullptr);
/// « Phases 1 et 3 », « Phase 2 », « Toutes les phases ».
std::string phasesLabel(const std::vector<int>& phases, int phaseCount);

struct SheetFact {
    std::string label, value;
};

/// The animated drawing of a mechanism (ui/screens/RaidSheetSketch), its numbers resolved.
struct SheetSketch {
    std::string kind;       // mark, beam, wave, plates, zone, rise, cone, summon, clip ("" none)
    std::string clip, clipHeld, clipDone;  // clips of the gigaboss's effects sheet (`fx`)
    int count = 0;          // marks, plates, sectors, storeys (0: the drawing's own)
    float warn = 0.0f;      // seconds: the announce
    float hold = 0.0f;      // seconds: a plate held, a window
    float time = 0.0f;      // seconds: a danger on
    float track = 0.0f, lock = 0.0f, fire = 0.0f;  // a gaze
    float period = 0.0f;
    bool rise = false;      // out of the ground (not falling from above)
    bool wall = false;      // from a wall to the other (not from the gigaboss to both walls)
    bool breaks = false;    // targets to break (not plates to stand on)
    int storeys = 1;
    std::vector<std::string> enemies;  // summon: the enemies it lets out (their sprites)
};

/// A mechanism of a gigaboss's routine (what its engine attacks are not).
struct SheetMechanic {
    std::string id;
    std::string kind;       // "each" (on every player), "collective", "arena"
    std::string name, summary, text, hint, players;
    std::vector<int> phases;
    std::vector<SheetFact> facts;
    /// Collective: what it asks by the players in play (« 1 joueur » → « 1 »…), when the rules say,
    /// and what that number counts (« Miroirs à tenir »).
    std::vector<SheetFact> byPlayers;
    std::string byPlayersLabel;
    SheetSketch sketch;
};

/// A phase of the fight: its engine attacks and the routine's mechanisms on in it.
struct SheetPhase {
    int number = 1;
    std::string name, from, enterText;
    std::vector<std::string> attacks;     // names of its attacks (data/enemies)
    std::vector<std::string> mechanics;   // names of its mechanisms
};

struct SheetWeakPoint {
    std::string enemy, name, description;
    int count = 0;
};

struct SheetReward {
    std::string kind;  // "badge", "title", "suit"
    std::string name, text;
    int stars = 0;     // a badge: its achievement's stars
    std::string id;    // its achievement (a badge) or its item of the Collection
};

/// 2.77.3: its numbers (« Statistiques », the tab « Combat » of its sheet and STATISTIQUES › Boss), read
/// from its definition (data/enemies), its lair's rules (metadata.raid.gigaboss) and its parts' rules —
/// never estimated. Health: hp × Gigaboss::healthFactor (1 + hpPerPlayer × (players − 1)), the seats taken.
struct SheetStats {
    static constexpr int kMinPlayers = 2, kMaxPlayers = 8;
    float hp = 0.0f;                // its definition's health (one player)
    float hpPerPlayer = 0.0f;       // its lair's rules
    std::vector<int> health;        // 2 to 8 players (kMinPlayers + i), rounded as its bar shows it
    /// The Cœur d'Asterion: each relic of the branches validated takes this share of its health (at
    /// least relicFloor kept: AsterionHeartRoutine), 0 for a gigaboss.
    float relicShare = 0.0f;
    float relicFloor = 0.5f;
    struct Phase {
        int number = 1;
        std::string name;
        float from = 1.0f;                // its share of health when it begins (BossPhase::hpThreshold)
        std::vector<int> health;          // its health then, 2 to 8 players
        std::vector<std::string> states;  // « Combat », « Blindé », « À nu »… (its diagram's states)
        float speed = 1.0f;               // BossPhase::speedMultiplier
        float enrage = 0.0f;              // BossPhase::enrageTime (0: none)
    };
    std::vector<Phase> phases;
    float contact = 0.0f;           // EnemyDefinition::contactDamage (hearts at the level's factor × 1)
    struct Blow {
        std::string name;
        float damage = 0.0f;
        bool mechanism = false;     // one of its raid's rules (its fists, its jets), not of its definition
    };
    std::vector<Blow> blows;        // its attacks (each name once, in its definition's order), then its rules' blows
    std::vector<PartRule> parts;    // its parts' roles and multipliers (data/enemies « parts »)
    bool byParts = false;           // its fight uses them (« partsFromVersion »)
    float exposed = 0.0f, exposedMult = 1.0f, weakShare = 0.0f;  // bare: seconds, the damage it takes; a weak point broken
    float weakHpPerPlayer = 0.0f, pressurePerPlayer = 0.0f;
    float speed = 0.0f, chase = 1.0f;
    Vec2 size;                      // its box (px)
    float scale = 1.0f;             // its drawing
    float enrage = 0.0f;            // EnemyDefinition::enrageTime (0: none)
    int lastStand = 0;              // attacks of its last stand
};
/// The health of `stats` at `players` seated (1 to 8) and `relics` validated (the heart only).
int sheetHealth(const SheetStats& stats, int players, int relics = 0);

/// 2.77.3: a link « modifier » of the titan on the Cœur d'Asterion (data/raids/asterion/titan.json): the part
/// whose gigaboss's fall weakens it, and what it does (its label, as the titan's map writes it).
struct HeartModifier {
    std::string id, part, partName, boss, label;
    int bit = -1;
};

struct GigabossSheet {
    std::string id, enemy, part, partName;
    /// Raid « L'Horloger »: the raid it belongs to (« asterion », « horloger ») and its name (« L'Horloger »).
    std::string raid = "asterion", raidName;
    const EnemyDefinition* def = nullptr;  // null when the content has no such enemy (yet)
    std::string name, title, description;
    int stars = 0;                          // difficulty (game/enemies/BossDifficulty), 0 without def
    // Where it lives.
    std::string branchId, branchName;
    int lairZone = 0, zones = 0;
    std::string lairName, lairSub, expedition, objective;
    float expeditionMinutes = 0.0f, branchMinutes = 0.0f;
    std::vector<std::string> links;  // the links of the titan its branch gives or receives
    // What its fall does to Asterion.
    std::string effect, fallText, summary;
    // Its fight.
    std::string fx;  // its effects sheet (animations/…)
    std::vector<SheetPhase> phases;
    std::string lastStandText;
    std::vector<std::string> lastStand;
    std::vector<SheetMechanic> mechanics;
    std::vector<SheetWeakPoint> weak;
    /// Raid « L'Horloger »: a guardian bared whole, no weak point coming out of it (la Sentinelle): how (its rules' « bare »).
    std::string bare;
    float exposed = 0.0f, exposedMult = 1.0f, weakShare = 0.0f;
    std::vector<std::string> scaling, contributions;
    std::vector<SheetReward> rewards;  // its badge first
    /// 2.75: where to hit it, by phase and state (game/raid/BossHitboxes: from its fight's rules).
    BossHitboxes hitboxes;
    /// 2.77.3: its numbers.
    SheetStats stats;
    /// What could not be read (a value, a phase, its enemy, its lair…): empty for a sound sheet.
    std::vector<std::string> problems;
};

struct AsterionPart {
    std::string id, name, boss, effect;
    std::string sheet;               // its gigaboss's sheet ("" none)
    std::vector<std::string> links;  // the links of the titan its branch gives
};

struct AsterionSheet {
    std::string title, subtitle;
    std::vector<std::string> lore;
    std::vector<AsterionPart> parts;   // the seven branches, in the order of its body
    AsterionPart heart;                // its cosmic heart
    std::vector<std::string> heartText;
    std::string heartSheet;            // the heart's own sheet once the data has one
    int branches = 0, zones = 0, lairs = 0, players = 0;
    float minMinutes = 0.0f, maxMinutes = 0.0f;  // a branch without its gigaboss (the catalogues' estimate)
    std::vector<SheetReward> rewards;
    std::vector<std::string> contributions;
};

struct RaidSheets {
    AsterionSheet asterion;
    std::vector<GigabossSheet> gigaboss;  // in the order of the titan's body
    /// 2.77.3: the Cœur d'Asterion's own sheet (data: « heart » of asterion_sheets.json; its lair, zone 2 of
    /// « coeur »), found by find() as the seven are; its links « modifier » (one per part of the body).
    GigabossSheet heart;
    std::vector<HeartModifier> heartModifiers;
    std::vector<std::pair<std::string, std::string>> avoid;  // attack type id → how to avoid it
    std::vector<std::string> problems;
    /// Raid « L'Horloger » (data/raids/horloger_sheets.json, docs/HORLOGER.md): the sheets of the gigaboss of the other
    /// raids (the Jardinier's first), after Asterion's in the lists; found by find() and ofEnemy() as the seven are.
    std::vector<GigabossSheet> others;
    /// Raid « L'Horloger » (docs/HORLOGER.md « Les récompenses de l'Horloger »): the rewards of a whole raid other than
    /// Asterion (its id → its titles, suits, clan titles: its items of the Collection on no gigaboss's sheet), shown on the
    /// sheets of its gigaboss as Asterion's sheet shows its own.
    std::map<std::string, std::vector<SheetReward>> raidRewards;

    /// A gigaboss's sheet, or the heart's (its id).
    const GigabossSheet* find(const std::string& id) const;
    /// The sheet of an enemy (its definition's id: « titanus », « asterion_coeur »), null when none.
    const GigabossSheet* ofEnemy(const std::string& enemy) const;
    const GigabossSheet* ofPart(const std::string& part) const;
    /// How to avoid an attack of type `type` (its id in data/enemies, « laser »…); "" when unknown.
    std::string avoidOf(const std::string& type) const;
};

/// Raid 2: the other raids' sheets kept for the raids of `shown` only (raids::raidsWithWorldEvent: a world event published,
/// scheduled or running); Asterion's always stay. The administrators' preview keeps them all (nothing removed).
void keepRaids(RaidSheets& sheets, const std::set<std::string>& shown);

// ---- the sheets of one raid (« dans les fiches n'afficher que les boss du raid actuel »): the screen lists one raid at a time.

/// The raid of Asterion's sheets (the titan's, its seven gigaboss's, its heart's): the sheet id of the titan too.
inline constexpr const char* kAsterionRaid = "asterion";
/// The raids whose sheets `sheets` hold, in their order: Asterion first (when its sheets were read), then the other raids in
/// the order of their gigaboss.
std::vector<std::string> sheetRaids(const RaidSheets& sheets);
/// The raid of sheet `id`: « asterion » for the titan's, its seven gigaboss's and its heart's, its raid for another raid's
/// gigaboss (« horloger »); "" when no sheet has that id.
std::string raidOfSheet(const RaidSheets& sheets, const std::string& id);
/// The sheets of raid `raid` only, in the order of its list: Asterion's titan, its seven gigaboss and its heart; another raid's
/// gigaboss in the order of its file. Empty when the raid has none here.
std::vector<std::string> sheetIdsOf(const RaidSheets& sheets, const std::string& raid);
/// The raid the sheets' screen shows: `raid` when it has sheets here, else the raid of sheet `sheet`, else the first raid with
/// sheets (Asterion). "" only when there is no sheet at all.
std::string sheetsRaid(const RaidSheets& sheets, const std::string& raid, const std::string& sheet);
/// The sheets from data/raids/asterion_sheets.json and the game's data (see above).
RaidSheets loadRaidSheets(const ContentDatabase& content, const AchievementCatalog& achievements, const CosmeticCatalog& cosmetics);
/// The same from a given sheets' file (tests).
RaidSheets buildRaidSheets(const Json& data, const ContentDatabase& content, const AchievementCatalog& achievements,
                           const CosmeticCatalog& cosmetics);
/// Raid « L'Horloger »: the sheets of another raid's gigaboss (a file like data/raids/horloger_sheets.json: its raid, its
/// worlds, its gigaboss and their lairs — a trial arena until the raid's own), added to `out.others`.
void addRaidSheets(RaidSheets& out, const Json& data, const ContentDatabase& content, const AchievementCatalog& achievements,
                   const CosmeticCatalog& cosmetics);

}  // namespace cosmic::raid
