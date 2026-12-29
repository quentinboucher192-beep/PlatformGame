#pragma once

// L'Outremonde (2.191, docs/OUTREMONDE.md): the hidden world behind the campaign map's portal. One level
// (data/outremonde/outremonde.json, built by tools/levelgen/outremonde.py) whose rooms and regions its metadata lists,
// and what the player found there, kept on this computer (outremonde.json in the user's folder): the rooms entered,
// what was taken for good, the rooms done, the powers found, the last checkpoint, the map seen. The ids of the
// rooms and of what is kept are places counted from the Seuil (the generator's): a save stays right when the world grows.

#include <cstdint>
#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "game/levels/LevelData.h"
#include "game/outremonde/Compagnons.h"
#include "game/outremonde/Formes.h"
#include "game/outremonde/Vif.h"

namespace cosmic {
class ContentDatabase;
struct EnemyDefinition;
}  // namespace cosmic

namespace cosmic::outremonde {

inline constexpr const char* kLevelFile = "outremonde/outremonde.json";
inline constexpr const char* kLevelId = "outremonde";
/// L'Antichambre (docs/OUTREMONDE_ANTICHAMBRE.md): the entrance tutorial's own small world, played on Save::essai().
inline constexpr const char* kAntichambreFile = "outremonde/antichambre.json";
inline constexpr const char* kAntichambreId = "outremonde_antichambre";  // its level: an Outremonde visit too

struct Region {
    std::string id, name;
    Color color;
    /// Its own backdrop (docs/OUTREMONDE.md, « Le décor d'une région »), each optional — absent: the level's own
    /// (« background », « backgroundColor », « ambientLight » of metadata.outremonde.regions[]). Display only.
    std::vector<ParallaxLayerDef> background;
    std::optional<Color> backgroundColor, ambientLight;
};
inline constexpr size_t kMaxRegionPlanes = 16;  // of a region's backdrop: the rest of a longer list is dropped

struct Room {
    std::string id, region;
    std::string kind;  // « seuil », « salle », « cachee », « sanctuaire », « gardien »
    Rect rect;         // world pixels, its walls included
    std::string finSource, finTrigger;  // the event that says the room is done (metadata « reussie »; "": it has no end)
    Json fait;                          // what a room done changes: object id -> null (gone) or the props it takes
    std::optional<Vec2> arrivee;        // 2.212, le mode admin: where she stands when sent here (metadata « arrivee »)
};

/// The rooms and regions a level lists (metadata.outremonde); empty for any other level.
struct Layout {
    std::vector<Region> regions;
    std::vector<Room> rooms;
    /// Grand monde, step 5 (docs/OUTREMONDE_GRAND_MONDE.md): the rooms of the world's other files, by name
    /// (`metadata.outremonde.ailleurs.salles`). The counts the player reads are the world's, never the file's alone.
    std::vector<std::string> ailleurs;
    size_t salles() const { return rooms.size() + ailleurs.size(); }
    static Layout of(const LevelData& level);
    /// The room holding `p` (-1: none).
    int roomAt(Vec2 p) const;
    /// 2.192: a room and those at most `steps` rooms away, each step through rooms touching (a side or a corner): the
    /// reach of the enemies' arrows. Room by room, not their box: beside a double room, a box holds rooms farther.
    std::vector<Rect> around(int room, int steps = 1) const;
    const Region* region(const std::string& id) const;
    /// The room this event ends (null: none).
    const Room* reussiePar(const std::string& source, const std::string& trigger) const;
    int count(const std::string& kind) const;
};

/// Grand monde, step 2: where this file's corner sits in the world (`metadata.outremonde.origine`, world pixels; none:
/// 0, 0). The world's frame is the frame of the file delivered in 2.191: what a save keeps as a place in pixels (the
/// bags left on the ground, the portable balise, the map seen) is kept in it, and stays right when the file grows to
/// the left or upward. A value that is no place (not two whole finite numbers within the world) reads as 0, 0.
Vec2 origineOf(const LevelData& level);

/// 2.236, the mounts of L'Outremonde (key « monture », docs/OUTREMONDE.md « Les montures »): the creature Nova tamed last,
/// ridden or left standing. A new visit (a life lost, « Recommencer », a travel, a couture, the next time in) brings it to
/// where she arrives: under her if she rode it and her form rides, else standing beside her. Only a creature of this world
/// that is a mount (GameScene checks it on its definition); its health, none after a life lost (then whole again).
struct MontureSave {
    std::string espece;        // its definition's id ("": none)
    std::optional<float> pv;   // its health left (none: whole)
    bool montee = false;       // she rode it when the visit ended
    bool empty() const { return espece.empty(); }
    Json toJson() const;
    /// A damaged or hostile value gives none (an id that is not one, a health that is no positive finite number: whole).
    static MontureSave fromJson(const Json& j);
};

/// What the player found, kept between visits.
struct Save {
    std::set<std::string> visited;    // rooms entered
    std::set<std::string> taken;      // objects taken for good (keptOnceTaken), guardians beaten
    std::set<std::string> reussies;   // rooms done for good (Room::finSource, finTrigger)
    std::set<std::string> vues;       // the bestiary: creatures of this world met (their definitions' ids; key « vues »)
    std::vector<std::string> powers;  // in the order found, never fewer
    /// The powers the player chose to carry (key « equipped », docs/OUTREMONDE_POUVOIRS.md); none: never chosen (a save
    /// of before: the first found are carried). An empty list is a choice: everything put away.
    std::optional<std::vector<std::string>> equipes;
    std::string balise;               // the last checkpoint touched ("": the level's start)
    /// Grand monde, step 5 (key « fichier »): the file of the world she is in, its id in the index ("": the first, the Seuil's).
    std::string fichier;
    /// Voyager (docs/OUTREMONDE_VOYAGE.md, key « balises »): the names of the balises touched, the last one Nova stood at
    /// at the end. `balisesLues`: the key was in the file (absent: a save of 2.191 to 2.197, Partie::lireReseau counts the
    /// balises of the rooms entered, once); the key is written from then on, empty too. A name the world no longer knows is
    /// kept and never offered.
    std::vector<std::string> balises;
    bool balisesLues = false;
    std::set<std::string> annonces;   // what the large map gained and was told once (key « annonces »: « voyage:racines »)
    int mapCols = 0, mapRows = 0;     // the pause map's cells seen (ExploredMap), row by row
    std::vector<uint8_t> map;
    /// The world pixel of the map's first cell (key « map.origine », absent: 0, 0 — every save before the grand monde).
    int mapX = 0, mapY = 0;
    /// The frame the places of `objets` are in (bags, portable balise): the world's as read (0, 0); `poser` moves them
    /// into a file's, where the game plays, and `toJson` writes them back in the world's.
    Vec2 repere{};
    void poser(Vec2 origine);
    CompanionsSave companions;        // étape 5 (key « companions »): the treats each companion ate, its role's level
    FormesSave formes;                // étape 3: the forms won, the one she is in (key « formes »)
    Vif vif;                          // the vif, the armours and their plates (key « vif »)
    MontureSave monture;              // 2.236: her mount (key « monture », absent: none)
    Json extra;          // the file as read: the keys this version does not know (a later step's) go back as they are
    bool newer = false;  // a later version's file: read as far as understood, never written over
    /// Étape 2 (game/outremonde/Partie.h, Etat): lives, purse, bag, chests opened — kept as read, checked by
    /// Etat::fromJson; absent in an older save: the state of a first visit.
    Json objets;

    Json toJson() const;
    /// A damaged or hostile file gives what can be read of it (each field checked, the rest dropped).
    static Save fromJson(const Json& j);
    static std::filesystem::path file();
    /// A file that is no save at all (cut short, emptied) is kept aside (« .corrupt »), never written over.
    static Save load();
    /// The entrance tutorial's save: it lives in memory and is never written (`newer`); two hearts of three.
    static Save essai();
    bool write() const;
    /// The rooms entered among the layout's (no kind asked: the world's, its other files' too — Layout::ailleurs).
    int visitedOf(const Layout& layout, const std::string& kind = {}) const;
};

/// A creature of the bestiary (docs/OUTREMONDE_BESTIAIRE.md): met (its drawing, its name) or not (its shadow).
struct Fiche {
    const EnemyDefinition* def = nullptr;
    Region region;
    bool vue = false, vaincu = false;  // vaincu: a guardian beaten
    bool ouverte = true;               // its region is in the world as built: false, a shadow that cannot be lifted yet
    /// What it is, for the screen alone (EnemyDefinition::bossKind, elderOf): a guardian has the wide band, the other
    /// bosses a golden case; an elder form is filed right after its species.
    enum class Genre { Creature, Champion, Errant, Cache, Gardien };
    Genre genre = Genre::Creature;
    bool ainee = false;
};
/// Every creature of L'Outremonde: the regions of `construit` first (the world as built: a beaten guardian is still in
/// it), then the regions whose creatures are in the game before their rooms (`ouverte` false: shadows, their region
/// named), in the order of the world; region by region: the creatures by name (an elder
/// form right after its species), then the champions, the wanderers, the hidden bosses, the guardians last. A level
/// with no region of this world: none. The definitions are the game's own (builtin), loaded once: the pointers stay good.
/// `monde` (2.232): the index of the world, for the guardians of its other files (« Vaincu » read in `s` from wherever
/// she stands); none: those of `construit` only.
struct Monde;
std::vector<Fiche> bestiaire(const ContentDatabase& content, const LevelData& construit, const Save& s, const Monde* monde = nullptr);
/// The same from a list of definitions (ContentDatabase::enemies(): by name; the tests give theirs).
std::vector<Fiche> bestiaire(const std::vector<const EnemyDefinition*>& tous, const LevelData& construit, const Save& s,
                             const Monde* monde = nullptr);

/// Objects that never come back once taken (shards, crystal hearts, power tablets, relics); enemies and orbs do.
bool keptOnceTaken(const LevelObject& o);
struct Start {
    std::optional<Vec2> spawn;  // the feet of the last checkpoint touched (none: the level's start)
    int hearts = 0;             // the crystal hearts taken, still in the level as built (Player::bonusHealth)
    int shards = 0;             // the shards taken, likewise (the HUD counts them with this visit's)
    std::vector<std::string> trouves;    // the powers found that this world gives, in the order found
    std::vector<std::string> tablettes;  // every power its tablets give
};
/// The level as the save makes it: what was taken removed (a beaten guardian with its combat zone), what the
/// rooms done change (Room::fait), the powers chosen (Save::equipes) carried from the start, as many as the level has slots.
/// 2.220, le mode admin « Rejouer »: the room `rejouee` as if never done, its guardians (and their combat zone) there
/// again — for this visit only: the save is not changed, beaten again they give nothing more.
Start apply(LevelData& level, const Save& s, const std::string& rejouee = {});
std::optional<LevelData> loadLevel(std::string* error = nullptr, const char* file = kLevelFile);
/// 2.220: how much stronger the creatures are by their distance from the Seuil. The world gives each band of 20 rooms
/// +25 % (tools/levelgen/outremonde.py force_de: « force » 1, 1.25 … 2); the site sets each band's percent instead
/// (Admin › Config › Force selon la distance; GET /api/v1/outremonde/forces, {"forces": {"0"…"4": 0…300}}). A band
/// left out, or `{}`: the world's. Read at once, applied to the next visit built (appliquerForces); a visit begun keeps its own.
void setForces(const Json& j);
/// The force of a creature the world makes `force` (its band), with the site's percent for that band.
float forceReglee(float force);
/// 2.222: each creature by its band of distance, as the site sets it (Admin › Config › Créatures selon la distance;
/// GET /api/v1/outremonde/creatures, {"creatures": {enemy: {"0"…"4": {"pv"?, "coups"?: 0…300, "attaques"?: [ids]}}}}):
/// its health and blows added apart (instead of the band's force), the attacks it may use (instead of those its
/// definition opens there). Anything else, or `{}`: the world's. Read at once, applied to the next visit built.
void setCreatures(const Json& j);
/// Every creature of `level` but the bosses (set on their own: Admin › Config › Boss et gardiens) at forceReglee, and
/// 2.222 at the site's setting of that creature for its band (the props « forcePv », « forceCoups », « attaques », with
/// « bande », its band of distance, once its force is changed: EnemySpawnEntity).
void appliquerForces(LevelData& level);
/// 2.216 (docs/online/OUTREMONDE_EN_LIGNE.md): the folder of the world downloaded and kept (OutremondeWorldStore), set
/// once at start; "" (the default, the checks and the tests): the world installed. A file of « outremonde/ » it does not
/// hold is the installed one.
void setFolder(const std::filesystem::path& dir);
/// Where `name` (« outremonde/monde.json »…) is read: the downloaded folder when it holds it, else the data's.
std::filesystem::path fileOf(const std::string& name);

}  // namespace cosmic::outremonde
