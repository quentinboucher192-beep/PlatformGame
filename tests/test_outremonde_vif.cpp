// L'Outremonde, « Le vif et deux armures » (docs/OUTREMONDE.md): its rules, one test each — the points and the vifs they
// make, the weariness of the species, the orders 49 to 52, the plates that take a blow before the hearts, La Ramure and
// La Rancune, what the save keeps. Its screens: test_outremonde_vif_ecrans.cpp.
//
// Most tests use a small flat world whose rooms are known (plan() below) rather than the real one, whose rooms move with
// each version; the totals the design promises are read in the real one.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <format>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyMechanics.h"
#include "game/gameplay/Damage.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/Entities.h"
#include "game/outremonde/Commande.h"
#include "game/outremonde/Formes.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "game/outremonde/Vif.h"
#include "tests/TestFramework.h"

using namespace cosmic;
using outremonde::Armure;
using outremonde::Commande;
using outremonde::Etat;
using outremonde::Forme;
using outremonde::formeBit;
using outremonde::gagnes;
using outremonde::Ordre;
using outremonde::Partie;
using outremonde::Save;
using outremonde::seuil;
using outremonde::Vif;

namespace {
constexpr float kDt = 1.0f / 120.0f;
constexpr int kSansDanger = 200;  // steps after which a blow lands again (1.5 s, and the blow's own stop of the image)

constexpr const char* kLoin = "Approche-toi d'une balise allumée pour toucher à ton armure.";
constexpr const char* kDejaTienne = "Cette armure est déjà à toi.";
constexpr const char* kPasEncore = "Tu n'as pas encore cette armure.";
constexpr const char* kDejaPortee = "Tu portes déjà cette armure.";
constexpr const char* kForgeDAbord = "Forge d'abord une armure.";
constexpr const char* kTroisPlaques = "Tes trois plaques sont déjà là.";
constexpr const char* kDejaEntieres = "Tes plaques sont déjà entières.";
constexpr const char* kLasse = "Cette espèce est lasse : elle rapporte moins. Explore des salles neuves pour la reposer.";
constexpr const char* kPleine = "Réserve pleine : dépense un vif pour en gagner d'autres.";
constexpr const char* kPremiereForge = "Tu as assez de vifs pour une armure : près d'une balise, ouvre la pause, onglet « Sac ».";
constexpr const char* kBaliseRepare = "Balise : tes plaques sont réparées.";

ContentDatabase& content() {
    static ContentDatabase c;
    static bool loaded = false;
    if (!loaded) {
        c.reload();
        loaded = true;
    }
    return c;
}

const LevelData& world() {
    static LevelData level = [] {
        std::string err;
        auto l = outremonde::loadLevel(&err);
        if (!l) std::printf("  Outremonde illisible : %s\n", err.c_str());
        if (l) outremonde::apply(*l, Save{});
        return l ? *l : LevelData{};
    }();
    return level;
}

Vec2 feet(const LevelObject& o) { return {o.rect.center().x, o.rect.bottom()}; }

LevelObject obj(const char* id, const char* type, Rect r, Json props = Json::object()) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = "gameplay";
    o.rect = r;
    o.props = std::move(props);
    return o;
}
LevelObject balise(const char* id, float x) { return obj(id, "checkpoint", {x, 752.0f, 24.0f, 48.0f}); }

/// A flat floor at y = 800, Nova at x = 165, and six rooms:
///
///            c (1120..1760, above b: touches a by its corner only)
///   s | a | b | d         s: the Seuil (0..480), a (480..1120), b (1120..1760), d (1760..2400: two rooms from a)
///       p                 p: a small room dug inside a (1000..1080)
LevelData plan(std::vector<LevelObject> objs = {}, bool avecSeuil = true) {
    LevelData l = LevelData::makeEmpty("test_vif", "Test", "sylvanox");
    l.intro.steps.clear();
    for (auto& o : objs) l.objects.push_back(std::move(o));
    Json rooms = Json::array();
    const auto room = [&](const char* id, const char* kind, float x, float y, float w, float h) {
        Json r = Json::object();
        r["id"] = id;
        r["region"] = "essai";
        r["kind"] = kind;
        r["rect"] = Json::array({x, y, w, h});
        rooms.push_back(std::move(r));
    };
    if (avecSeuil) room("s", "seuil", 0, 480, 480, 480);
    room("a", "salle", 480, 480, 640, 480);
    room("b", "sanctuaire", 1120, 480, 640, 480);
    room("c", "salle", 1120, 0, 640, 480);
    room("d", "salle", 1760, 480, 640, 480);
    room("p", "cachee", 1000, 700, 80, 260);
    Json om = Json::object();
    om["rooms"] = std::move(rooms);
    l.metadata["outremonde"] = std::move(om);
    return l;
}

/// A visit of a level, with its rules, as GameScene sets it up: Nova in her place, then Partie::demarrer.
struct Visite {
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    std::shared_ptr<Partie> p = std::make_shared<Partie>();
    int serie = 0;

    explicit Visite(const LevelData& level = world(), std::optional<Vec2> depart = std::nullopt, const Vif& garde = {}) {
        res.init(nullptr, &audio);
        w = std::make_unique<GameWorld>(WorldServices{res, audio, content(), nullptr, 0.0f, 1.0f}, WorldMode::Play);
        CHECK(w->load(level));
        w->setTraining(true);
        for (const LevelObject& o : level.objects)
            if (!depart && o.type == "player_start") depart = feet(o);
        CHECK(depart.has_value());
        w->startAt(*depart);
        w->outremonde = p;
        p->vif = garde;
        p->demarrer(*w, 0);
    }
    Player& nova() { return w->player(); }
    Vif& vif() { return p->vif; }
    void step(int n = 1, const InputFrame& f = {}) {
        for (int i = 0; i < n; ++i) stepWorld(*w, f, kDt);
    }
    void order(Commande k) {
        InputFrame f;
        f.command = k.surPlace().pack();
        stepWorld(*w, f, kDt);
    }
    /// Nova's feet at `x` on the floor, then `n` steps.
    void aller(float x, int n = 1) {
        nova().teleportTo({x, 800.0f});
        step(n);
    }
    /// A creature as the level places them (an object of its own), its feet at `at`; it joins the world at the next step.
    Enemy* creature(const std::string& id, Vec2 at) {
        Enemy* e = w->spawnEnemy(id, at, false, "essai" + std::to_string(++serie));
        CHECK(e != nullptr);
        return e;
    }
    void battre(const std::string& id, Vec2 at = {800.0f, 800.0f}) { creature(id, at)->kill(*w); }
    int dits(const std::string& text) const {
        const auto& m = w->messages();
        return static_cast<int>(std::count_if(m.begin(), m.end(), [&](const WorldMessage& x) { return x.text == text; }));
    }
};

/// Nova on her feet in room « a », every room paid and every « once for all » notice given: only what the test does counts.
void enA(Visite& v, float x = 600.0f) {
    v.aller(x, 30);
    CHECK(v.nova().alive());
    v.vif() = Vif{};
    v.vif().payes = {"a", "b", "c", "d", "p"};
    v.vif().dits = 7;
}

uint16_t bit(Armure a) { return static_cast<uint16_t>(1u << static_cast<int>(a)); }

void armer(Vif& f, Armure a, int plaques) {
    f.armures = bit(a);
    f.portee = a;
    f.verses = plaques >= 3 ? outremonde::kPrixPlaque2 + outremonde::kPrixPlaque3 : plaques == 2 ? outremonde::kPrixPlaque2 : 0;
    f.entieres = plaques;
    f.miniBrisee = false;
}

DamageInfo degats(const Visite& v, float n) {
    DamageInfo d;
    d.amount = n;
    d.type = DamageType::Contact;
    d.source = v.w->player().center() + Vec2{20.0f, 0.0f};
    return d;
}
/// A blow nobody signs.
bool coup(Visite& v, float n = 1.0f) { return v.w->damagePlayer(degats(v, n)); }
/// A blow of this creature.
bool coupDe(Visite& v, const Enemy& e, float n = 1.0f) { return v.w->hurtPlayersByBoss(v.nova().box, degats(v, n), &e, nullptr); }

/// What Enemy::takeDamage tells the world when Nova hurts a creature with the gesture `tag` (0: unknown).
void touche(Visite& v, const Enemy& e, uint32_t tag, bool deNova = true) {
    GameWorld::AttackScope geste(*v.w, tag);
    DamageInfo d;
    d.type = DamageType::Melee;
    d.fromPlayer = deNova;
    v.w->noteEnemyDamaged(e, d, 1.0f);
}

CheckpointEntity* baliseDe(Visite& v, const char* id) {
    auto* cp = dynamic_cast<CheckpointEntity*>(v.w->entity(id));
    CHECK(cp != nullptr);
    return cp;
}
/// The balise a visit starts at is lit already, silently (GameScene::outremondeStart).
void dejaAllumee(Visite& v, const char* id) { baliseDe(v, id)->restoreKept(*v.w, Json{{"on", true}}); }

void enMini(Visite& v) { v.nova().setFormes(*v.w, formeBit(Forme::Mini), Forme::Mini); }
void enNova(Visite& v) { v.nova().setFormes(*v.w, formeBit(Forme::Mini), Forme::Nova); }

InputFrame marche(int dir) {
    InputFrame f;
    f.moveX = static_cast<int8_t>(dir * 127);
    f.held = 1u << static_cast<int>(dir > 0 ? Action::MoveRight : Action::MoveLeft);
    return f;
}
}  // namespace

// 1 ------------------------------------------------------------------------------------------------ R13, R14
TEST_CASE("vif 1: the curve — the points each vif asks for, and spending never changes the next price") {
    const std::pair<int, int64_t> table[] = {{0, 0}, {1, 200}, {2, 500}, {3, 900}, {4, 1400}, {5, 2000}, {10, 5000}, {20, 11000}, {30, 17000}, {100, 59000}};
    for (const auto& [n, points] : table) {
        CHECK(seuil(n) == points);
        CHECK(gagnes(points) == n);
        if (n > 0) CHECK(gagnes(points - 1) == n - 1);
    }
    CHECK(gagnes(11400) == 20);
    CHECK(gagnes(22970) == 39);
    for (int n = 4; n < 1500; ++n) {
        CHECK(seuil(n + 1) - seuil(n) == 600);
        CHECK(gagnes(seuil(n)) == n);
    }
    Vif f;
    f.points = seuil(10);
    CHECK(f.reserve() == 10);
    f.depenses = 8;
    CHECK(f.reserve() == 2);
    f.points += 599;
    CHECK(f.reserve() == 2);
    f.points += 1;
    CHECK(f.reserve() == 3);  // 600 more, whatever was spent
}

// 2 ------------------------------------------------------------------------------------------------ R1
TEST_CASE("vif 2: the value of each species of the Outremonde is frozen (a setting never takes points back)") {
    const std::map<std::string, int> valeurs = {
        {"radicelle", 90},  {"bogue", 120},     {"phyllie", 130},   {"samarelle", 150},     {"lumignon", 170},     {"marcotte", 190},
        {"akene", 200},     {"souchard", 320},  {"rivetin", 90},    {"fuitard", 100},       {"girovanne", 170},    {"lichevent", 180},
        {"cymbalune", 190}, {"grenaillon", 260}, {"cornevent", 320}, {"avaloir", 340},      {"aieule_racine", 5000}, {"ver_conduits", 6000},
        // the second wave of the Racines (2.201); L'Écorcé is a champion: a boss worth half a guardian
        {"greffon", 140},   {"volubile", 180},  {"tuteur", 220},    {"baliveau", 260},      {"couvain", 300},      {"aubier", 340},
        {"cupule", 400},    {"ecorce", 2500},
        // the three other champions of the Racines (2.211), each worth L'Écorcé
        {"eperviere", 2500}, {"deracine", 2500}, {"haute_voile", 2500},
        // the thorns of the Racines (2.223)
        {"ronceau", 210},   {"epinette", 180},  {"murelle", 170},
        // the third wave of the Racines (2.225)
        {"glandin", 170},   {"strobile", 190},  {"crosselle", 220}, {"chardonne", 200},     {"morillon", 190},     {"tracante", 230},
        {"vesseloup", 210}, {"rossolis", 230},  {"lucelle", 160},   {"cetoine", 190},       {"eventaille", 190},   {"pollinelle", 180},
        {"gousset", 180},   {"ortille", 170},   {"libelline", 190}, {"bourdonne", 200},     {"resinelle", 220},    {"lierrette", 200},
        {"meandrine", 180}, {"bardane", 200},   {"ecussonne", 230}, {"brumille", 200},
        // the fifth wave of the Racines (2.231)
        {"impatiente", 170}, {"belladone", 190}, {"virevolte", 190}, {"bulbille", 210}, {"nepenthe", 220}, {"guepine", 210},
        {"noyelle", 200},   {"cuscute", 210},   {"drageonne", 200}, {"grillonne", 190},
        // the five lords of the Racines (2.232), champions too
        {"ronciere", 2500}, {"grand_gui", 2500}, {"pleure_seve", 2500}, {"coprin", 2500}, {"lucane", 2500},
        // the four champions and five lords of the Conduits (2.248)
        {"vanne_mere", 2500}, {"chaudronnier", 2500}, {"murene_cuivre", 2500}, {"etouffoir", 2500}, {"siphon", 2500},
        {"grand_piston", 2500}, {"manometre", 2500}, {"rongefer", 2500}, {"broyeuse", 2500},
        // the twelve creatures more of the Conduits (2.249)
        {"clapette", 150},  {"soudeuse", 180},  {"boulonne", 200},  {"tartrier", 190},      {"rouillard", 170},    {"jointier", 320},
        {"purgeoir", 200},  {"vaporine", 200},  {"fusiblette", 170}, {"suintelle", 180},    {"ailette", 210},      {"manchonne", 190},
        // the new creatures of the Sables creux, and their four champions and five lords
        {"grainier", 110},  {"scarabelle", 200}, {"mirageole", 170}, {"cliquette", 150},   {"entonnelle", 190},   {"lezardune", 180},
        {"scorpillon", 160}, {"charognette", 170}, {"chapardune", 190}, {"ecaillon", 230},  {"vitrelle", 190},     {"miroitine", 200},
        {"bousier", 2500},  {"scolopendre", 2500}, {"charognard", 2500}, {"ceraste", 2500}, {"trombe", 2500},    {"fourmilion", 2500},
        {"obelisque", 2500}, {"fulgurine", 2500}, {"scorpion_ambre", 2500},
        // the four champions and five lords of the Jardins à l'envers (1er janvier)
        {"mante_orchidee", 2500}, {"bourdon_pendu", 2500}, {"herisson_ronces", 2500}, {"chauve_fleur", 2500},
        {"vigne_serpent", 2500}, {"saule_envers", 2500}, {"dionee", 2500}, {"epouvantail", 2500}, {"mere_chenille", 2500},
        // the twelve creatures more of the Cœur de l'Outremonde, its four champions and five lords (1er janvier)
        {"tressin", 150}, {"grumelle", 150}, {"battoir", 210}, {"ganglion", 160}, {"fuselle", 170}, {"cordelle", 170},
        {"saignee", 200}, {"plaquette", 170}, {"globuline", 160}, {"effilure", 170}, {"batteline", 180}, {"bouclette", 170},
        {"grand_noeud", 2500}, {"artere_vive", 2500}, {"chambre_close", 2500}, {"navette_or", 2500}, {"grande_valve", 2500}, {"caillot", 2500},
        {"ventricule", 2500}, {"redite_mere", 2500}, {"tresseuse", 2500}};
    CHECK(valeurs.size() == 141);
    // 2.236: the mounts of L'Outremonde, 200 each (tamed, one pays nothing: vif 7), once their world is there.
    for (const char* id : {"cerfrene", "grimpaud", "cirrelle", "ondoyelle"})
        if (const EnemyDefinition* d = content().enemy(id)) CHECK(d->scoreValue == 200);
    for (const auto& [id, value] : valeurs) {
        const EnemyDefinition* d = content().enemy(id);
        if (!d || d->scoreValue != value) std::printf("  %s : %d attendu\n", id.c_str(), value);
        CHECK(d != nullptr);
        CHECK(d->scoreValue == value);
        CHECK(d->isBoss == (value >= 2500));
    }
    // … and it is what a victory pays: outremonde/Vif.cpp reads this value, no other.
    Visite v(plan());
    enA(v);
    v.vif().especes = {{"radicelle", 0}, {"souchard", 0}};
    v.battre("radicelle");
    CHECK(v.vif().points == 90);
    v.battre("souchard");
    CHECK(v.vif().points == 90 + 320);
}

// 3 ------------------------------------------------------------------------------------------------ R1 to R4, R13
TEST_CASE("vif 3: the Racines from room to room, every creature beaten — 70 795 points, 119 vifs") {
    Visite v;
    const outremonde::Layout salles = outremonde::Layout::of(world());
    const int n = static_cast<int>(salles.rooms.size());
    int depart = -1;
    for (int i = 0; i < n; ++i)
        if (salles.rooms[static_cast<size_t>(i)].kind == "seuil") depart = i;
    CHECK(depart >= 0);
    std::vector<int> ordre{depart};
    std::set<int> vues{depart};
    for (size_t k = 0; k < ordre.size(); ++k)
        for (int j = 0; j < n; ++j)
            if (salles.rooms[static_cast<size_t>(j)].rect.intersects(salles.rooms[static_cast<size_t>(ordre[k])].rect.expanded(1.0f)) && vues.insert(j).second)
                ordre.push_back(j);
    CHECK(static_cast<int>(ordre.size()) == n);

    const auto placee = [&](const std::string& id) {
        Enemy* found = nullptr;
        for (const auto& e : v.w->enemies())
            if (e->objectId() == id && e->alive()) found = e.get();
        return found;
    };
    v.p->lireReseau(world(), salles, outremonde::Save{});  // its dens: the hearts' cap below
    v.step(1);
    v.nova().setInvulnerable(1000.0f);
    CHECK(v.vif().points == 0);  // the Seuil pays nothing
    int battues = 0;
    std::string gardien;              // the guardian's object
    std::vector<std::string> boss;    // every boss's object: the guardian, and the champions since 2.201
    int valeurBoss = 0;               // what they pay, once each
    std::set<std::string> especes;    // the species of the creatures beaten
    for (const int i : ordre) {
        const outremonde::Room& r = salles.rooms[static_cast<size_t>(i)];
        CHECK(salles.roomAt(r.rect.center()) == i);
        v.nova().vel.y = -200.0f;  // a jump lets go of a zipline (2.200: one crosses the middle of a room) — else it takes her back
        v.nova().teleportTo(r.rect.center());
        v.step(1);
        CHECK(v.vif().payes.contains(r.id) || r.kind == "seuil");
        CHECK(v.nova().alive());
        for (const LevelObject& o : world().objects) {
            if (o.type != "enemy" || salles.roomAt(o.rect.center()) != i) continue;
            if (o.prop<bool>("boss", false)) {
                if (o.propStr("enemy") == "aieule_racine") gardien = o.id;
                boss.push_back(o.id);
                valeurBoss += content().enemy(o.propStr("enemy"))->scoreValue;
                continue;
            }
            especes.insert(o.propStr("enemy"));
            Enemy* e = placee(o.id);
            if (!e) std::printf("  créature absente : %s\n", o.id.c_str());
            CHECK(e != nullptr);
            e->kill(*v.w);
            ++battues;
        }
    }
    // The figures of each world released, by its number of rooms: a release adds its line (the test prints them). A world
    // of another size (a trial, a release being made) is held to what holds in every world.
    struct Compte { int battues, points, vifs; };
    // 2.236: the mounts of the Racines take places of the Aubier and the Samarelle (tools/levelgen/outremonde.py,
    // NOUVELLES), and their definitions come with that world: 302 335 points, 505 vifs (before: 303 226, 507).
    const bool montures = content().enemy("cerfrene") != nullptr;
    const std::map<int, Compte> livres{{65, {54, 22970, 39}}, {242, {236, 70795, 119}}, {276, {262, 84405, 142}}, {310, {284, 92555, 155}}, {339, {308, 100235, 168}},
                                       {388, {345, 111755, 187}}, {437, {383, 123895, 208}},
                                       {483, {421, 135835, 228}},
                                       {535, {4231, 189050, 316}},  // 2.206.0 : 535 salles
                                       {582, montures ? Compte{4932, 302335, 505} : Compte{4932, 303226, 507}}};  // 2.231.0 : dix créatures de plus aux Racines (2.227.0, dix aussi : 4932, 287803, 481 ; 2.226.0, les champions dans toute leur salle : 4932, 270422, 452 ; 2.225.0, douze créatures de plus : 4934, 270430, 452 ; 2.222.0, les ronces : 4934, 255844, 428 ; 2.221.0 : 4934, 251651, 421 ; 2.219.0 : 4915, 251632, 421 ; 2.212.0 : 4915, 251649, 421 ; 2.210.0 : 4843, 251577, 420 ; 2.209.0 : 4843, 206948, 346 ; 2.208.0 : 4839, 204752, 342)
    int creatures = 0;
    for (const LevelObject& o : world().objects)
        if (o.type == "enemy" && !o.prop<bool>("boss", false)) ++creatures;
    CHECK(battues == creatures);  // none outside every room
    const auto livre = livres.find(n);
    const int total = livre != livres.end() ? livre->second.points : static_cast<int>(v.vif().points) + valeurBoss;
    if (livre == livres.end())
        std::printf("  monde de %d salles, pas encore livré : %d créatures battues, %d points avec le gardien\n", n, battues, total);
    else {
        if (livre->second.points != static_cast<int>(v.vif().points) + valeurBoss || livre->second.battues != battues)
            std::printf("  monde de %d salles : %d créatures battues, %d points avec le gardien (livré : %d, %d)\n", n, battues,
                        static_cast<int>(v.vif().points) + valeurBoss, livre->second.battues, livre->second.points);
        CHECK(battues == livre->second.battues);
    }
    CHECK(total >= 100 * (n - 1) + valeurBoss + battues);  // every room but the Seuil, the bosses, something for each creature
    CHECK(v.vif().especes.size() == especes.size());
    CHECK(v.vif().points == total - valeurBoss);
    CHECK(!gardien.empty());
    for (const std::string& id : boss) {
        Enemy* g = placee(id);
        CHECK(g != nullptr);
        g->kill(*v.w);
    }
    CHECK(v.vif().points == total);
    CHECK(v.vif().reserve() == (livre != livres.end() ? livre->second.vifs : gagnes(total)));
    CHECK(v.vif().especes.size() == especes.size());  // a boss is no species: no first-time bonus, no weariness
    for (const std::string& id : boss) CHECK(v.vif().payes.contains(id));
    for (const outremonde::Room& r : salles.rooms)
        if (r.kind != "seuil" && !v.vif().payes.contains(r.id)) std::printf("  salle jamais payée : %s\n", r.id.c_str());
    CHECK(v.vif().payes.size() == static_cast<size_t>(n) - 1 + boss.size());  // every room but the Seuil, and each boss (65 as released)
    // Another of the same object (a visit made again after a cut): never paid twice.
    v.w->spawnEnemy(std::string("aieule_racine"), v.nova().feet(), false, gardien)->kill(*v.w);
    CHECK(v.vif().points == total);
    // 2.203: the den's guardian falls (a champion is no den), the hearts' cap rises at once, in the simulation, said once.
    std::string antre;
    for (const LevelObject& o : world().objects)
        if (const int s = salles.roomAt(o.rect.center()); o.type == "enemy" && o.prop<bool>("boss", false) && s >= 0 &&
                                                            salles.rooms[static_cast<size_t>(s)].kind == "gardien")
            antre = o.id;
    CHECK(!antre.empty());
    if (antre != gardien) {
        CHECK(v.p->plafondCoeurs() == outremonde::kCoeursMax);
        Enemy* a = placee(antre);
        CHECK(a != nullptr);
        if (a) a->kill(*v.w);
    }
    const int plafond = outremonde::kCoeursMax + outremonde::kCoeursParAntre;
    CHECK(v.p->plafondCoeurs() == plafond);
    CHECK(v.dits(std::format("Gardien vaincu : tu peux maintenant porter {} cœurs.", plafond)) == 1);
}

// 4 ------------------------------------------------------------------------------------------------ R2, R8, R9
TEST_CASE("vif 4: weariness — 60 Souchards in a row give 1 794 points, and it is said once for all") {
    Visite v(plan());
    enA(v);
    v.vif().dits = 6;  // the weariness has not been told yet
    for (int i = 1; i <= 60; ++i) {
        const int64_t points = v.vif().points;
        v.battre("souchard");
        const int gain = static_cast<int>(v.vif().points - points);
        CHECK(gain == (i == 1 ? 620 : i <= 3 ? 320 : i <= 6 ? 160 : 1));
        CHECK(v.p->vue().tarif == (i <= 3 ? 0 : i <= 6 ? 1 : 2));
        CHECK(v.vif().especes.at("souchard") == std::min(6, i));
    }
    CHECK(v.vif().points == 1794);
    CHECK(v.p->avisGardes() == std::vector<std::string>{kLasse});
    CHECK(v.dits(kLasse) == 0);  // the scene shows it, once the messages are drawn
    Visite next(plan(), Vec2{600.0f, 800.0f}, Vif::fromJson(v.vif().toJson()));
    next.battre("souchard");
    CHECK(next.vif().points == 1795);  // still weary
    CHECK(next.p->avisGardes().empty());
}

// 5 ------------------------------------------------------------------------------------------------ R10, R11, R12
TEST_CASE("vif 5: the rest — a new room or 144 000 steps played, the two most weary, the alphabet between equals") {
    using Usure = std::map<std::string, int>;
    Visite v(plan({balise("ba", 700.0f)}));
    enA(v, 712.0f);
    Vif& f = v.vif();
    f.especes = {{"radicelle", 5}, {"bogue", 2}, {"akene", 2}, {"souchard", 0}};
    f.payes.erase("b");
    v.aller(1300.0f);
    CHECK(f.points == 100);
    CHECK((f.especes == Usure{{"radicelle", 4}, {"bogue", 2}, {"akene", 1}, {"souchard", 0}}));
    v.aller(712.0f);
    v.aller(1300.0f);
    CHECK((f.especes == Usure{{"radicelle", 4}, {"bogue", 2}, {"akene", 1}, {"souchard", 0}}));  // once a room

    CHECK(outremonde::kReposPas == 144000);
    v.aller(712.0f);
    f.repos = 143998;
    v.step(1);
    CHECK(f.repos == 143999);
    armer(f, Armure::Ramure, 1);
    f.points = seuil(5);
    f.entieres = 0;
    v.order(Commande::vif(Ordre::VifReparer));  // an order given from a screen: no time passes
    CHECK(f.entieres == 1);
    CHECK(f.repos == 143999);
    CHECK(f.especes.at("radicelle") == 4);
    v.step(1);
    CHECK(f.repos == 0);
    CHECK((f.especes == Usure{{"radicelle", 3}, {"bogue", 1}, {"akene", 1}, {"souchard", 0}}));

    // The image stopped by a blow counts; a fallen Nova does not; a visit made again keeps the count.
    f.repos = 50;
    v.w->hitStop(0.5f);
    v.step(10);
    CHECK(f.repos == 60);
    v.p->demarrer(*v.w, 0);
    CHECK(f.repos == 60);
    v.nova().kill(*v.w);
    v.step(10);
    CHECK(f.repos == 60);
}

// 6 ------------------------------------------------------------------------------------------------ R8
TEST_CASE("vif 6: going round in circles is worth next to nothing — 8 species x 60 victories, no new room") {
    const std::map<std::string, int> especes = {{"radicelle", 90}, {"bogue", 120},    {"phyllie", 130}, {"samarelle", 150},
                                                {"lumignon", 170}, {"marcotte", 190}, {"akene", 200},   {"souchard", 320}};
    int64_t borne = 0;
    for (const auto& [id, value] : especes) borne += 300 + 3 * value + 3 * (value / 2) + 54;
    Visite v(plan());
    enA(v);
    int64_t apresSix = 0;
    for (int tour = 1; tour <= 60; ++tour) {
        for (const auto& [id, value] : especes) v.battre(id, {800.0f, 760.0f});
        if (tour == 6) apresSix = v.vif().points;
    }
    CHECK(v.vif().points - apresSix == 432);
    CHECK(v.vif().points == borne);
}

// 7 ------------------------------------------------------------------------------------------------ R5
TEST_CASE("vif 7: what pays nothing — summoned, gone with its master, tamed, blown up by itself, born of a division") {
    Visite v(plan());
    enA(v);
    Vif& f = v.vif();
    Enemy* e = v.creature("radicelle", {800.0f, 800.0f});
    e->summonedBy = 9999;
    e->kill(*v.w);
    CHECK(f.points == 0);  // summoned
    e = v.creature("radicelle", {800.0f, 800.0f});
    e->tame(*v.w);
    CHECK(f.points == 0);  // tamed
    e = v.creature("radicelle", {800.0f, 800.0f});
    e->noRewards = true;
    e->kill(*v.w);
    CHECK(f.points == 0);  // blown up by itself
    e = v.creature("radicelle", {800.0f, 800.0f});
    e->vanishing = true;
    e->kill(*v.w);
    CHECK(f.points == 0);  // vanished
    CHECK(f.especes.empty());

    Enemy* maitre = v.creature("souchard", {800.0f, 800.0f});
    Enemy* servante = v.creature("radicelle", {840.0f, 800.0f});
    servante->summonedBy = maitre->uid();
    maitre->kill(*v.w);
    CHECK(!servante->alive());
    CHECK(f.points == 620);  // the master alone
    CHECK(!f.especes.contains("radicelle"));

    f.points = 0;
    v.battre("gloop");
    CHECK(f.points == 300 + 110);
    v.step(1);
    int enfants = 0;
    for (const auto& c : v.w->enemies())
        if (c->alive() && c->def().id == "gloop_small") {
            ++enfants;
            c->kill(*v.w);
        }
    CHECK(enfants == 2);
    CHECK(f.points == 300 + 110);
    CHECK(!f.especes.contains("gloop_small"));
}

// 8 ------------------------------------------------------------------------------------------------ R3, R6, R7
TEST_CASE("vif 8: where a victory pays — Nova's room and those that touch it, by a corner too, never two rooms away") {
    {
        Visite v(plan());  // at the Seuil, before the first step
        v.battre("radicelle", {600.0f, 800.0f});
        CHECK(v.vif().points == 390);
    }
    {
        Visite v(plan());
        enA(v);
        v.battre("phyllie", {1200.0f, 300.0f});
        CHECK(v.vif().points == 430);  // c touches a by its corner
        v.battre("radicelle", {1900.0f, 800.0f});
        CHECK(v.vif().points == 430);  // d is two rooms away
        CHECK(!v.vif().especes.contains("radicelle"));
        v.battre("radicelle", {1300.0f, 800.0f});
        CHECK(v.vif().points == 430 + 390);
    }
    {
        Visite v(plan({}, false));  // Nova in no room since the start: nothing paid, nothing broken
        v.battre("radicelle", {600.0f, 800.0f});
        v.step(5);
        v.battre("radicelle", {600.0f, 800.0f});
        CHECK(v.vif().points == 0);
        CHECK(v.vif().especes.empty());
    }
    {
        Visite v(plan());  // out of every room, but one is known: the last one counts
        enA(v);
        v.nova().teleportTo({700.0f, 300.0f});
        v.step(1);
        CHECK(v.nova().center().y < 480.0f);
        v.battre("radicelle", {600.0f, 800.0f});
        CHECK(v.vif().points == 390);
    }
    {
        Visite v(plan());  // a victory during her own fall
        enA(v);
        v.nova().kill(*v.w);
        v.step(3);
        v.battre("radicelle", {600.0f, 800.0f});
        CHECK(v.vif().points == 390);
    }
    {
        Visite v(plan());  // the small room dug inside « a »: a room of its own, its points and its rest, once
        enA(v);
        v.vif().payes.erase("p");
        v.vif().especes = {{"bogue", 2}};
        v.aller(1040.0f);
        CHECK(v.vif().points == 100);
        CHECK(v.vif().payes.contains("p"));
        CHECK(v.vif().especes.at("bogue") == 1);
        v.aller(600.0f);
        v.aller(1040.0f, 5);
        CHECK(v.vif().points == 100);
        CHECK(v.vif().especes.at("bogue") == 1);
    }
    {
        Visite v(plan());  // whatever the means: a bomb of the bag
        enA(v);
        for (int i = 0; i < 6; ++i) v.creature("radicelle", {640.0f + 50.0f * static_cast<float>(i), 800.0f});
        v.step(1);
        v.nova().setInvulnerable(60.0f);
        CHECK(v.p->donner(*v.w, "bombe", 1) == 0);
        v.order(Commande::utiliser(outremonde::kSac, 0));
        CHECK(v.p->etat.sac.compte("bombe") == 0);
        v.step(400);
        CHECK(v.vif().points >= 390);
    }
    {
        // … a deadly liquid.
        Visite v(plan({obj("acide", "liquid", {700.0f, 780.0f, 120.0f, 20.0f}, Json::object({{"kind", "acid"}}))}));
        enA(v);
        v.creature("radicelle", {760.0f, 800.0f});
        v.step(30);
        CHECK(v.vif().points == 390);
    }
}

// 9 ------------------------------------------------------------------------------------------------ R15, R16
TEST_CASE("vif 9: a reserve of 999 — the points stop, it is said once, a vif spent starts the bar from zero") {
    Visite v(plan({balise("ba", 700.0f)}));
    enA(v, 712.0f);
    Vif& f = v.vif();
    f.points = seuil(999) - 50;
    f.dits = 5;  // the full reserve has not been told yet
    CHECK(f.reserve() == 998);
    v.battre("radicelle");
    CHECK(f.points == seuil(999));
    CHECK(f.reserve() == 999);
    CHECK(v.p->avisGardes() == std::vector<std::string>{kPleine});
    CHECK(v.dits(kPleine) == 0);
    v.battre("marcotte");
    CHECK(f.points == seuil(999));
    CHECK(v.p->avisGardes().size() == 1);
    CHECK(f.especes.contains("marcotte"));  // met all the same
    f.payes.erase("b");
    v.aller(1300.0f);
    CHECK(f.points == seuil(999));
    CHECK(f.payes.contains("b"));  // paid all the same: never later
    v.aller(712.0f);

    armer(f, Armure::Ramure, 1);
    f.entieres = 0;
    v.order(Commande::vif(Ordre::VifReparer));
    CHECK(f.depenses == 1);
    CHECK(f.reserve() == 998);
    CHECK(f.points - seuil(gagnes(f.points)) == 0);
    v.battre("akene");
    CHECK(f.points == seuil(999) + 500);

    f.points = outremonde::kPointsMax - 10;
    f.depenses = gagnes(f.points) - 5;
    v.battre("souchard");
    CHECK(f.points == 10'000'000);

    // The kept notices, in the order they came: the scene takes the first one away once shown; a visit starts with none.
    f = Vif{};
    f.points = seuil(999) - 40;
    f.especes = {{"radicelle", 3}};
    v.battre("radicelle");
    CHECK((v.p->avisGardes() == std::vector<std::string>{kPleine, kLasse, kPleine}));
    v.p->avisGardeMontre();
    CHECK((v.p->avisGardes() == std::vector<std::string>{kLasse, kPleine}));
    v.p->demarrer(*v.w, 0);
    CHECK(v.p->avisGardes().empty());
    v.p->avisGardeMontre();
    CHECK(v.p->avisGardes().empty());
}

// 10 ----------------------------------------------------------------------------------------------- R3, R4, R11, R34
TEST_CASE("vif 10: the save — kept exactly, an older one is paid its rooms and its guardian once") {
    Vif f;
    f.points = 12345;
    f.depenses = 13;
    f.armures = static_cast<uint16_t>(bit(Armure::Ramure) | bit(Armure::Rancune));
    f.portee = Armure::Rancune;
    f.verses = 17;
    f.entieres = 1;
    f.miniBrisee = true;
    f.especes = {{"radicelle", 3}, {"souchard", 6}, {"akene", 0}};
    f.repos = 777;
    f.payes = {"r1_3", "gardien_1888_4448"};
    f.dits = 5;
    CHECK(Vif::fromJson(f.toJson()) == f);
    Save s;
    s.vif = f;
    CHECK(Save::fromJson(s.toJson()).vif == f);

    // The key is always written: under a condition, an older value read into `extra` would come back.
    CHECK(Save{}.toJson().contains("vif"));
    Json j = s.toJson();
    j["plus_tard"] = Json{{"x", 1}};
    Save relue = Save::fromJson(j);
    relue.extra["vif"] = f.toJson();
    relue.vif = Vif{};
    CHECK(Vif::fromJson(relue.toJson()["vif"]) == Vif{});
    CHECK(relue.toJson().contains("plus_tard"));

    j.erase("vif");
    CHECK(Save::fromJson(j).vif == Vif{});  // a save of the step before
    for (const Json& rien : {Json(nullptr), Json("ramure"), Json(12), Json::array({1, 2})}) {
        j["vif"] = rien;
        CHECK(Save::fromJson(j).vif == Vif{});
    }

    // A later version's file: its sub-keys and its armours go back as they came, and what she paid for them stays.
    j = s.toJson();
    j["vif"]["trempes"] = Json{{"ramure", 12}};
    j["vif"]["armures"] = Json::array({"ramure", "lointaine"});
    Json rendu = Save::fromJson(j).toJson()["vif"];
    CHECK(rendu["trempes"] == j["vif"]["trempes"]);
    CHECK(rendu["armures"] == j["vif"]["armures"]);
    j["vif"]["armures"] = Json::array({"lointaine"});  // none this version knows
    rendu = Save::fromJson(j).toJson()["vif"];
    CHECK(rendu["armures"] == j["vif"]["armures"]);
    CHECK(rendu["verses"] == 17);
    CHECK(rendu["entieres"] == 1);
    CHECK(rendu["mini_brisee"] == true);
    {
        Visite v(plan({balise("ba", 700.0f)}), std::nullopt, Vif::fromJson(rendu));
        v.aller(712.0f, 5);  // the balise repairs her plates …
        CHECK(v.vif().entieres == 2);
        v.vif().points = seuil(100);
        v.vif().dits = 0;
        v.battre("marcotte");
        CHECK(v.vif().points > seuil(100));
        CHECK(v.p->avisGardes().empty());  // the notice of the first armour is not for her
        CHECK(v.p->prixVif(Commande::vif(Ordre::VifForger, 1)) == 8);
        v.order(Commande::vif(Ordre::VifForger, 1));  // … and forging is not her first: it takes none away
        CHECK(v.vif().possede(Armure::Ramure));
        CHECK(v.vif().entieres == 2);
        CHECK(v.vif().inconnues.contains("lointaine"));
    }

    // A player who had seen everything: 64 rooms and the guardian, paid at the start of the visit, with no rest.
    std::set<std::string> visitees, pris;
    int valeurBoss = 0;  // the guardian's 5 000, and since 2.201 the champions' 2 500 each
    for (const outremonde::Room& r : outremonde::Layout::of(world()).rooms) visitees.insert(r.id);
    visitees.insert("salle_d_un_autre_monde");
    for (const LevelObject& o : world().objects)
        if (o.type == "enemy" && o.prop<bool>("boss", false)) {
            pris.insert(o.id);
            valeurBoss += content().enemy(o.propStr("enemy"))->scoreValue;
        }
    CHECK(!pris.empty());
    // 100 a room but the Seuil, and the bosses: 11 400 points and 20 vifs in the 65 rooms released, more as the world grows.
    const int du = 100 * (static_cast<int>(visitees.size()) - 2) + valeurBoss;
    CHECK(du >= 11400);
    Visite v;
    v.vif().especes = {{"radicelle", 4}};
    v.p->reprendreVif(*v.w, world(), visitees, pris);
    CHECK(v.vif().points == du);
    const int recus = v.vif().reserve();
    CHECK(recus >= 20);
    CHECK(recus == gagnes(du));
    CHECK(v.vif().especes.at("radicelle") == 4);
    v.step(5);
    CHECK(v.dits("Ce que tu as déjà exploré compte : vifs reçus, " + std::to_string(recus) + ".") == 1);
    CHECK(v.p->avisGardes() == std::vector<std::string>{kPremiereForge});
    for (const WorldMessage& m : v.w->messages()) CHECK(m.text.find("4 vifs") == std::string::npos);
    CHECK(v.vif().points == du);
    Visite next(world(), std::nullopt, Vif::fromJson(v.vif().toJson()));
    next.p->reprendreVif(*next.w, world(), visitees, pris);
    next.step(5);
    CHECK(next.vif().points == du);  // never twice
    CHECK(next.p->avisGardes().empty());
    CHECK(next.p->avisCompte() == 0);

    // A guardian of a species this version does not know: neither paid nor marked as paid (it will be, once it is back).
    LevelData bati = plan({obj("g1", "enemy", {800.0f, 760.0f, 40.0f, 40.0f}, Json::object({{"enemy", "espece_inconnue"}, {"boss", true}}))});
    Visite petit(plan());
    petit.p->reprendreVif(*petit.w, bati, {}, {"g1"});
    CHECK(petit.vif().points == 0);
    CHECK(!petit.vif().payes.contains("g1"));
}

// 11 ----------------------------------------------------------------------------------------------- the bounds of § 3
TEST_CASE("vif 11: a save changed by hand gives a coherent state, each field within its bounds") {
    const auto sain = [](const Vif& f) {
        CHECK(f.points >= 0 && f.points <= outremonde::kPointsMax);
        CHECK(f.depenses >= 0 && f.depenses <= gagnes(f.points));
        CHECK(f.reserve() >= 0 && f.reserve() <= 999);
        CHECK(f.points <= seuil(f.depenses + 999));
        CHECK((f.armures & ~(bit(Armure::Ramure) | bit(Armure::Rancune))) == 0);
        CHECK(f.portee == Armure::Aucune ? f.armures == 0 : f.possede(f.portee));
        CHECK(f.verses >= 0 && f.verses <= 55);
        CHECK(f.armures != 0 || !f.inconnues.empty() || (f.verses == 0 && f.plaques() == 0));
        CHECK(f.inconnues.size() <= 16);
        for (const std::string& id : f.inconnues) CHECK(!id.empty() && id.size() <= 32 && outremonde::armureDe(id) == Armure::Count);
        CHECK(f.plaques() <= 3);
        CHECK(f.entieres >= 0 && f.entieres <= f.plaques());
        CHECK(!f.miniBrisee || f.entieres < f.plaques());
        CHECK(f.especes.size() <= 256);
        for (const auto& [id, u] : f.especes) CHECK(!id.empty() && id.size() <= 64 && u >= 0 && u <= 6);
        CHECK(f.repos >= 0 && f.repos < outremonde::kReposPas);
        CHECK(f.payes.size() <= 16384);
        for (const std::string& id : f.payes) CHECK(!id.empty() && id.size() <= 64);
        CHECK(f.dits >= 0 && f.dits <= 7);
        CHECK(Vif::fromJson(f.toJson()) == f);
    };
    Vif plein;
    plein.points = seuil(200);
    plein.depenses = 60;
    armer(plein, Armure::Ramure, 3);
    plein.especes = {{"radicelle", 3}};
    plein.payes = {"r1"};
    sain(plein);
    const Json bon = plein.toJson();
    CHECK(bon.size() == 11);

    // Every field in turn, replaced by each of these.
    const Json mauvais[] = {Json(nullptr), Json(std::numeric_limits<int64_t>::max()), Json(std::numeric_limits<int64_t>::min()), Json(std::numeric_limits<uint64_t>::max()),
                            Json(-1), Json(1e30), Json(2.5), Json("12"), Json(""), Json(true), Json::array(), Json::array({1, "x", nullptr, Json::object()}),
                            Json::object(), Json::object({{"x", "y"}, {"", 2}, {"z", -4}, {"t", 2.5}, {"u", 99}})};
    for (const auto& [key, value] : bon.items())
        for (const Json& m : mauvais) {
            Json j = bon;
            j[key] = m;
            sain(Vif::fromJson(j));
            j = Json::object();
            j[key] = m;
            sain(Vif::fromJson(j));
        }

    Json j = bon;
    j["points"] = 99'999'999'999LL;
    j["depenses"] = 0;
    CHECK(Vif::fromJson(j).points == seuil(999));  // 999 vifs at the very worst
    CHECK(Vif::fromJson(j).reserve() == 999);
    j["points"] = 2.5;
    CHECK(Vif::fromJson(j).points == 0);
    j = bon;
    j["depenses"] = 1'000'000;
    CHECK(Vif::fromJson(j).depenses == 200);
    j = bon;
    j["portee"] = "rancune";  // not hers
    CHECK(Vif::fromJson(j).portee == Armure::Ramure);
    j["armures"] = Json::array({"ramure", "couronne", 3, "rancune"});
    CHECK(Vif::fromJson(j).armures == (bit(Armure::Ramure) | bit(Armure::Rancune)));
    CHECK(Vif::fromJson(j).portee == Armure::Rancune);
    j = bon;
    j["mini_brisee"] = true;  // every plate whole: hers cannot be broken
    CHECK(!Vif::fromJson(j).miniBrisee);
    j["entieres"] = 2;
    CHECK(Vif::fromJson(j).miniBrisee);
    j.erase("entieres");
    CHECK(Vif::fromJson(j).entieres == 3);

    j = bon;
    j["payes"] = Json::array();
    for (int i = 0; i < 20000; ++i) j["payes"].push_back("salle_" + std::to_string(i));
    j["payes"].push_back(std::string(65, 'x'));
    for (int i = 0; i < 400; ++i) j["especes"]["espece_" + std::to_string(i)] = 6;
    j["especes"][std::string(65, 'x')] = 1;
    const Vif gros = Vif::fromJson(j);
    sain(gros);
    CHECK(gros.payes.size() > 10000);
    CHECK(gros.especes.size() > 200);

    j = bon;
    j["especes"] = Json{{"trop_lasse", 7}, {"trop_fraiche", -1}, {"abimee", "beaucoup"}};
    CHECK((Vif::fromJson(j).especes == std::map<std::string, int>{{"trop_lasse", 6}, {"trop_fraiche", 0}, {"abimee", 6}}));

    j = bon;  // armours of a later version, far too many
    j["armures"] = Json::array({"ramure", 12, nullptr, Json::object(), "", std::string(33, 'x'), std::string(100000, 'y')});
    for (int i = 0; i < 10000; ++i) j["armures"].push_back("armure_" + std::to_string(i));
    const Vif foule = Vif::fromJson(j);
    sain(foule);
    CHECK(foule.armures == bit(Armure::Ramure));
    CHECK(foule.inconnues.size() == 16);
    CHECK(foule.toJson()["armures"].size() == 17);
}

// 12 ----------------------------------------------------------------------------------------------- R14, R17 to R20
TEST_CASE("vif 12: the orders — forge, pour in, repair, wear; what is refused changes nothing and says why") {
    Visite v(plan({balise("ba", 700.0f)}));
    enA(v, 712.0f);
    Vif& f = v.vif();
    f.points = seuil(200);
    v.p->prendModifie();

    v.order(Commande::vif(Ordre::VifForger, 1));
    CHECK(f.depenses == 4);  // the first one
    CHECK(f.possede(Armure::Ramure));
    CHECK(f.portee == Armure::Ramure);
    CHECK(f.plaques() == 1);
    CHECK(f.entieres == 1);
    CHECK(v.p->avis() == "Armure forgée et portée : La Ramure.");
    CHECK(v.p->prendModifie());  // the scene writes the save

    f.entieres = 0;
    v.order(Commande::vif(Ordre::VifForger, 2));
    CHECK(f.depenses == 12);  // any other one
    CHECK(f.possede(Armure::Ramure) && f.possede(Armure::Rancune));
    CHECK(f.portee == Armure::Rancune);
    CHECK(f.entieres == 0);  // forging repairs nothing
    CHECK(v.p->avis() == "Armure forgée et portée : La Rancune.");

    v.order(Commande::vif(Ordre::VifPorter, 1));
    CHECK(f.portee == Armure::Ramure);
    CHECK(f.depenses == 12);
    CHECK(f.entieres == 0);
    CHECK(v.p->avis() == "Armure portée : La Ramure.");

    f.miniBrisee = true;
    v.order(Commande::vif(Ordre::VifVerser));
    CHECK(f.depenses == 13);
    CHECK(f.verses == 1);
    CHECK(v.p->avis() == "Un vif versé : 1 / 15.");
    for (int i = 2; i <= 15; ++i) {
        CHECK(f.plaques() == 1);
        v.order(Commande::vif(Ordre::VifVerser));
        CHECK(f.verses == i);
    }
    CHECK(f.plaques() == 2);
    CHECK(f.entieres == 1);  // the new one whole, the other as it was
    CHECK(f.miniBrisee);
    CHECK(v.p->avis() == "Une plaque de plus te suit : 2 / 3.");
    CHECK(v.dits(v.p->avis()) == 1);  // the world stopped under the panel: the answers before it do not wait in a pile
    for (const WorldMessage& m : v.w->messages()) CHECK(!m.text.starts_with("Un vif versé") && !m.text.starts_with("Armure "));
    v.order(Commande::vif(Ordre::VifVerser));
    CHECK(v.p->avis() == "Un vif versé : 1 / 40.");
    for (int i = 17; i <= 55; ++i) v.order(Commande::vif(Ordre::VifVerser));
    CHECK(f.verses == 55);
    CHECK(f.plaques() == 3);
    CHECK(f.entieres == 2);
    CHECK(f.miniBrisee);
    CHECK(f.depenses == 12 + 55);
    CHECK(v.p->avis() == "Une plaque de plus te suit : 3 / 3.");

    f.entieres = 0;
    v.order(Commande::vif(Ordre::VifReparer));
    CHECK(f.depenses == 12 + 55 + 1);
    CHECK(f.entieres == 3);
    CHECK(!f.miniBrisee);
    CHECK(v.p->avis() == "Tes plaques sont réparées.");
    CHECK(f.points == seuil(200));  // never a point spent: vifs only

    // The refusals, in the order they are checked.
    Vif nue, riche, pauvre;
    nue.points = riche.points = seuil(100);
    armer(riche, Armure::Ramure, 3);
    armer(pauvre, Armure::Ramure, 1);
    pauvre.entieres = 0;
    Vif troisVifs;
    troisVifs.points = seuil(3);
    Vif septVifs;
    armer(septVifs, Armure::Ramure, 1);
    septVifs.points = seuil(7);
    const struct {
        const Vif* etat;
        Commande k;
        const char* phrase;
        bool loin;
    } refus[] = {
        {&nue, Commande::vif(Ordre::VifForger, 1), kLoin, true},
        {&nue, Commande::vif(Ordre::VifPorter, 1), kLoin, true},
        {&nue, Commande::vif(Ordre::VifVerser), kLoin, true},
        {&nue, Commande::vif(Ordre::VifReparer), kLoin, true},
        {&riche, Commande::vif(Ordre::VifForger, 1), kDejaTienne, false},
        {&riche, Commande::vif(Ordre::VifPorter, 2), kPasEncore, false},
        {&riche, Commande::vif(Ordre::VifPorter, 1), kDejaPortee, false},
        {&nue, Commande::vif(Ordre::VifVerser), kForgeDAbord, false},
        {&nue, Commande::vif(Ordre::VifReparer), kForgeDAbord, false},
        {&riche, Commande::vif(Ordre::VifVerser), kTroisPlaques, false},
        {&riche, Commande::vif(Ordre::VifReparer), kDejaEntieres, false},
        {&troisVifs, Commande::vif(Ordre::VifForger, 2), "Vifs manquants : 1.", false},
        {&septVifs, Commande::vif(Ordre::VifForger, 2), "Vifs manquants : 1.", false},
        {&pauvre, Commande::vif(Ordre::VifVerser), "Vifs manquants : 1.", false},
        {&pauvre, Commande::vif(Ordre::VifReparer), "Vifs manquants : 1.", false},
    };
    for (const auto& r : refus) {
        v.aller(r.loin ? 900.0f : 712.0f);
        f = *r.etat;
        f.payes = {"a", "b", "c", "d", "p"};
        f.dits = 7;
        const Json before = f.toJson();
        const int avis = v.p->avisCompte();
        v.order(r.k);
        if (v.p->avis() != r.phrase) std::printf("  attendu « %s », dit « %s »\n", r.phrase, v.p->avis().c_str());
        CHECK(v.p->avis() == r.phrase);
        CHECK(v.p->avisCompte() == avis + 1);
        CHECK(f.toJson() == before);
    }

    // Numbers no armour has, orders not in use, Nova fallen: ignored, without a word.
    v.aller(712.0f);
    f = nue;
    const auto ignore = [&](Commande k) {
        const Json before = f.toJson();
        const int avis = v.p->avisCompte();
        v.order(k);
        CHECK(f.toJson() == before);
        CHECK(v.p->avisCompte() == avis);
    };
    for (const int a : {0, static_cast<int>(Armure::Count), 255}) {
        ignore(Commande::vif(Ordre::VifForger, a));
        ignore(Commande::vif(Ordre::VifPorter, a));
    }
    for (const int o : {48, 54, 63}) ignore(Commande::vif(static_cast<Ordre>(o), 1));
    v.nova().kill(*v.w);
    ignore(Commande::vif(Ordre::VifForger, 1));
}

TEST_CASE("vif 12b: the shop — several purchases in a row leave one hint, not a pile") {
    Visite v(plan());
    enA(v);
    const auto& articles = v.p->catalogue().boutiques()[0].articles;
    const int fiole = static_cast<int>(std::find(articles.begin(), articles.end(), "fiole") - articles.begin());
    CHECK(fiole < static_cast<int>(articles.size()));
    v.p->etat.bourse = 100000;
    v.w->messages().clear();
    v.p->pres(*v.w, 0);
    for (int i = 0; i < 3; ++i) v.order(Commande::acheter(0, fiole));
    CHECK(v.p->etat.sac.compte("fiole") == 3);
    CHECK(v.w->messages().size() == 1);
    CHECK(v.dits(v.p->avis()) == 1);
}

// 13 ----------------------------------------------------------------------------------------------- § 4 « un seul jugement »
TEST_CASE("vif 13: what the panel is told is what the order does — every state, every order") {
    Visite v(plan({balise("ba", 700.0f)}));
    enA(v, 712.0f);
    std::vector<Vif> etats;
    for (const int vifs : {0, 1, 3, 4, 7, 8, 100})
        for (const int armures : {0, 1, 2, 3})
            for (const int plaques : {1, 2, 3})
                for (const bool brisee : {false, true}) {
                    if (armures == 0 && (plaques > 1 || brisee)) continue;
                    Vif f;
                    if (armures != 0) armer(f, armures == 2 ? Armure::Rancune : Armure::Ramure, plaques);
                    f.armures = static_cast<uint16_t>(armures << 1);
                    if (brisee) f.entieres = 0;
                    f.points = seuil(vifs);
                    f.payes = {"a", "b", "c", "d", "p"};
                    f.dits = 7;
                    etats.push_back(f);
                }
    const Commande ordres[] = {Commande::vif(Ordre::VifForger, 1), Commande::vif(Ordre::VifForger, 2), Commande::vif(Ordre::VifVerser),
                               Commande::vif(Ordre::VifReparer),   Commande::vif(Ordre::VifPorter, 1), Commande::vif(Ordre::VifPorter, 2)};
    std::set<std::string> phrases;
    int acceptes = 0;
    for (const bool loin : {false, true}) {
        v.aller(loin ? 900.0f : 712.0f);
        CHECK(v.p->presBalise(*v.w) == !loin);
        for (const Vif& etat : etats)
            for (const Commande& k : ordres) {
                v.vif() = etat;
                const std::string refus = v.p->refusVif(*v.w, k);
                const int prix = v.p->prixVif(k), avis = v.p->avisCompte();
                v.order(k);
                if (refus.empty()) {
                    ++acceptes;
                    CHECK(!(v.vif() == etat));
                    CHECK(v.vif().depenses == etat.depenses + prix);
                    CHECK(v.vif().reserve() >= 0);
                } else {
                    phrases.insert(refus.starts_with("Vifs manquants : ") ? std::string("Vifs manquants") : refus);
                    CHECK(v.vif() == etat);
                    CHECK(v.p->avis() == refus);
                }
                CHECK(v.p->avisCompte() == avis + 1);
            }
    }
    CHECK(acceptes > 50);
    CHECK((phrases == std::set<std::string>{kLoin, kDejaTienne, kPasEncore, kDejaPortee, kForgeDAbord, kTroisPlaques, kDejaEntieres, "Vifs manquants"}));
}

// 14 ----------------------------------------------------------------------------------------------- R21, R22
TEST_CASE("vif 14: the balises — near a lit one to forge, each new one repairs once, never the one she comes back to") {
    const LevelData level = plan({balise("bs", 200.0f), balise("ba", 700.0f), balise("bb", 1300.0f)});
    Vif cassee;
    cassee.points = seuil(100);
    armer(cassee, Armure::Ramure, 3);
    cassee.entieres = 1;
    cassee.miniBrisee = true;
    cassee.payes = {"a", "b", "c", "d", "p"};
    cassee.dits = 7;
    const Commande forger = Commande::vif(Ordre::VifForger, 2);
    {
        Visite v(level, Vec2{712.0f, 800.0f}, cassee);
        dejaAllumee(v, "ba");
        v.step(60);
        CHECK(v.vif().entieres == 1);  // the arrival's: it repairs nothing …
        CHECK(v.p->refusVif(*v.w, forger).empty());  // … but one can forge there
        const float bord = 700.0f + 24.0f + 48.0f, demi = v.nova().box.w * 0.5f;
        v.nova().teleportTo({bord + demi - 2.0f, 800.0f});
        CHECK(v.p->presBalise(*v.w));
        v.nova().teleportTo({bord + demi + 2.0f, 800.0f});
        CHECK(!v.p->presBalise(*v.w));
        CHECK(v.p->refusVif(*v.w, forger) == kLoin);
        v.p->etat.camp = true;  // a portable balise is no balise of the world
        v.p->etat.campX = v.nova().feet().x;
        v.p->etat.campY = v.nova().feet().y;
        CHECK(!v.p->presBalise(*v.w));
        v.p->etat.camp = false;
        v.nova().teleportTo({1270.0f, 800.0f});
        CHECK(!v.p->presBalise(*v.w));  // near enough, but not lit yet
        v.aller(1312.0f, 5);
        CHECK(v.vif().entieres == 3);
        CHECK(!v.vif().miniBrisee);
        CHECK(v.vif().depenses == 0);
        CHECK(v.p->avis() == kBaliseRepare);
        v.vif().entieres = 0;
        v.aller(1500.0f, 30);
        v.aller(1312.0f, 30);
        CHECK(v.vif().entieres == 0);  // once a visit
        v.aller(712.0f, 30);
        CHECK(v.vif().entieres == 0);
    }
    {
        Visite v(level, Vec2{1312.0f, 800.0f}, cassee);  // the next visit: « ba » repairs again
        dejaAllumee(v, "bb");
        v.step(10);
        CHECK(v.vif().entieres == 1);
        v.aller(712.0f, 5);
        CHECK(v.vif().entieres == 3);
    }
    // A visit that starts at the Seuil: « Recommencer » with no balise kept, the last life lost, a stone of return.
    for (const int annonce : {0, 2, 3})
        for (const bool allumee : {false, true}) {
            Visite v(level, std::nullopt, cassee);
            v.p->etat.annonce = annonce;
            v.p->etat.auSeuil = annonce == 3;
            v.p->demarrer(*v.w, 0);
            if (allumee) dejaAllumee(v, "bs");
            v.step(10);
            v.nova().health = 1;
            v.aller(212.0f, 5);
            CHECK(baliseDe(v, "bs")->activated());
            CHECK(v.vif().entieres == 1);
            if (!allumee) CHECK(v.nova().health == v.nova().maxHealth());  // the hearts, as before
            v.aller(712.0f, 5);
            CHECK(v.vif().entieres == 3);
        }
    // Nothing to repair: nothing said.
    Vif entiere = cassee;
    entiere.entieres = 3;
    entiere.miniBrisee = false;
    for (const Vif& f : {Vif{}, entiere}) {
        Visite v(level, Vec2{712.0f, 800.0f}, f);
        dejaAllumee(v, "ba");
        v.aller(1312.0f, 5);
        CHECK(baliseDe(v, "bb")->activated());
        CHECK(v.dits(kBaliseRepare) == 0);
        CHECK(v.p->avis() != kBaliseRepare);
    }
}

// 15 ----------------------------------------------------------------------------------------------- R23, R24, R25
TEST_CASE("vif 15: a blow — the safe instant, the shield and the mount first, then a plate, then the hearts") {
    const auto prete = [](Visite& v, int plaques = 1) {
        enA(v);
        armer(v.vif(), Armure::Ramure, plaques);
        CHECK(v.nova().health == v.nova().maxHealth());
        CHECK(v.nova().health == 3);
    };
    {
        Visite v(plan());
        prete(v);
        v.nova().setInvulnerable(1.0f);
        CHECK(!coup(v));
        CHECK(v.vif().entieres == 1);
    }
    {
        Visite v(plan());
        prete(v);
        v.nova().setShield(true);
        CHECK(!coup(v));
        CHECK(v.vif().entieres == 1);
    }
    {
        Visite v(plan());
        prete(v);
        const EnemyDefinition* d = content().enemy("drake_coureur");
        CHECK(d != nullptr && d->mount.has_value());
        CHECK(v.nova().mountUp(*v.w, std::make_shared<const EnemyDefinition>(*d), d->mount->hp, d->mount->stamina, v.nova().feet(), 1.0f));
        const float hp = v.nova().mount()->hp;
        CHECK(coup(v));
        CHECK(v.vif().entieres == 1);
        CHECK(v.nova().mount() != nullptr && v.nova().mount()->hp < hp);
    }
    {
        // All of it taken: no heart, yet a blow all the same — thrown back as without armour, then 1.5 s safe.
        Visite nue(plan()), v(plan());
        enA(nue);
        prete(v);
        CHECK(coup(nue));
        CHECK(coup(v));
        CHECK(v.vif().entieres == 0);
        CHECK(v.nova().health == 3);
        CHECK(nue.nova().health == 2);
        CHECK(v.nova().state() == PlayerState::Hurt);
        CHECK(v.nova().vel == nue.nova().vel);
        CHECK(v.nova().vel.length() > 50.0f);
        CHECK(!coup(v));
        v.step(140);
        CHECK(!coup(v));
        CHECK(v.nova().health == 3);
        v.step(kSansDanger - 140);
        CHECK(coup(v));  // no plate left: a heart
        CHECK(v.nova().health == 2);
    }
    {
        Visite v(plan());  // one plate, a blow of 2: what is left goes to the hearts
        prete(v);
        CHECK(coup(v, 2.0f));
        CHECK(v.vif().entieres == 0);
        CHECK(v.nova().health == 2);
        CHECK(v.p->vue().bris == 1);
    }
    {
        LevelData dur = plan();  // the level's factor comes before the plate
        dur.damageFactor = 2.0f;
        Visite v(dur);
        prete(v);
        CHECK(coup(v));
        CHECK(v.vif().entieres == 0);
        CHECK(v.nova().health == 2);
    }
}

// 16 ----------------------------------------------------------------------------------------------- R25
TEST_CASE("vif 16: spikes — a plate breaks, and Nova is thrown off them as without armour") {
    Vec2 vitesse[2];
    for (const int armee : {0, 1}) {
        Visite v(plan({obj("pics", "spikes", {800.0f, 784.0f, 48.0f, 16.0f})}));
        enA(v);
        if (armee) armer(v.vif(), Armure::Ramure, 1);
        v.nova().teleportTo({824.0f, 800.0f});
        for (int i = 0; i < 30 && v.nova().state() != PlayerState::Hurt; ++i) v.step(1);
        CHECK(v.nova().state() == PlayerState::Hurt);
        CHECK(v.vif().entieres == 0);
        CHECK(v.nova().health == (armee ? 3 : 2));
        vitesse[armee] = v.nova().vel;
    }
    CHECK(vitesse[1].y < -100.0f);
    CHECK(vitesse[1] == vitesse[0]);
}

// 17 ----------------------------------------------------------------------------------------------- R24, R26
TEST_CASE("vif 17: Mini — one plate only, before the blow is doubled, and none again until a repair") {
    // The blow that fells her (« Mini reste fragile », docs/OUTREMONDE.md).
    const auto tombeAu = [](bool mini, int coeurs, float degat, int plaques, int* apresUn = nullptr) {
        Visite v(plan());
        enA(v);
        v.p->etat.sante = 0;
        v.p->demarrer(*v.w, coeurs - outremonde::kCoeursDepart);
        CHECK(v.nova().health == coeurs);
        if (mini) enMini(v);
        if (plaques) armer(v.vif(), Armure::Ramure, plaques);
        int n = 0;
        while (v.nova().alive() && n < 30) {
            v.nova().teleportTo({600.0f, 800.0f});  // each blow throws her back
            CHECK(coup(v, degat));
            if (++n == 1 && apresUn) *apresUn = v.nova().health;
            if (v.nova().alive()) v.step(kSansDanger);
        }
        return n;
    };
    CHECK(tombeAu(true, 3, 1.0f, 0) == 2);
    CHECK(tombeAu(true, 3, 1.0f, 3) == 3);
    CHECK(tombeAu(true, 3, 2.0f, 0) == 1);
    int reste = 0;
    CHECK(tombeAu(true, 3, 2.0f, 3, &reste) == 2);
    CHECK(reste == 1);
    CHECK(tombeAu(true, 10, 1.0f, 0) == 5);
    CHECK(tombeAu(true, 10, 1.0f, 3) == 6);
    CHECK(tombeAu(false, 10, 1.0f, 0) == 10);
    CHECK(tombeAu(false, 10, 1.0f, 3) == 13);

    // Broken for Mini: changing form gives nothing back; the three repairs do.
    for (const char* moyen : {"balise", "vif", "rancune"}) {
        Visite v(plan({balise("ba", 700.0f), balise("bb", 1300.0f)}));
        enA(v, 712.0f);
        armer(v.vif(), Armure::Rancune, 3);
        v.vif().points = seuil(10);
        enMini(v);
        CHECK(v.p->plaquesVisibles(*v.w) == 1);
        Enemy* e = v.creature("radicelle", {1100.0f, 800.0f});
        CHECK(coupDe(v, *e));
        CHECK(v.vif().entieres == 2);
        CHECK(v.vif().miniBrisee);
        CHECK(v.p->plaquesVisibles(*v.w) == 0);
        enNova(v);
        CHECK(v.p->plaquesVisibles(*v.w) == 2);
        enMini(v);
        CHECK(v.p->plaquesVisibles(*v.w) == 0);
        if (moyen == std::string("balise")) v.aller(1312.0f, 12);  // the blow holds the world for 8 steps (hitStop)
        else if (moyen == std::string("vif")) v.order(Commande::vif(Ordre::VifReparer));
        else e->kill(*v.w);
        if (v.p->plaquesVisibles(*v.w) != 1) std::printf("  réparation : %s\n", moyen);
        CHECK(v.p->plaquesVisibles(*v.w) == 1);
        CHECK(!v.vif().miniBrisee);
        CHECK(v.vif().entieres == 3);
    }
}

// 18 ----------------------------------------------------------------------------------------------- R27
TEST_CASE("vif 18: a deadly liquid, spikes that kill, a fall out of the world — the plates see nothing of it") {
    const LevelData level = plan({obj("acide", "liquid", {700.0f, 780.0f, 60.0f, 20.0f}, Json::object({{"kind", "acid"}})),
                                  obj("pics", "spikes", {900.0f, 784.0f, 48.0f, 16.0f}, Json::object({{"instantKill", true}}))});
    for (const Vec2 at : {Vec2{730.0f, 800.0f}, Vec2{924.0f, 800.0f}, Vec2{600.0f, 2000.0f}}) {
        Visite v(level);
        enA(v);
        armer(v.vif(), Armure::Ramure, 3);
        v.nova().teleportTo(at);
        for (int i = 0; i < 60 && v.nova().alive(); ++i) v.step(1);
        if (v.nova().alive()) std::printf("  debout en %.0f, %.0f\n", at.x, at.y);
        CHECK(!v.nova().alive());
        CHECK(v.vif().entieres == 3);
    }
}

// 19 ----------------------------------------------------------------------------------------------- R27
TEST_CASE("vif 19: a pool of magma or of acid burns a heart, never a plate; spikes still break one") {
    for (const char* style : {"magma", "toxic"}) {
        Visite v(plan({obj("bain", "damage_zone", {700.0f, 780.0f, 60.0f, 20.0f},
                           Json::object({{"style", style}, {"damage", 1}, {"interval", 0.8}}))}));
        enA(v);
        armer(v.vif(), Armure::Ramure, 3);
        const int avant = v.nova().health;
        v.nova().teleportTo({730.0f, 800.0f});
        for (int i = 0; i < 240 && v.nova().health == avant; ++i) v.step(1);
        if (v.nova().health != avant - 1) std::printf("  %s : %d cœurs au lieu de %d\n", style, v.nova().health, avant - 1);
        CHECK(v.nova().health == avant - 1);
        CHECK(v.vif().entieres == 3);
    }
    // The other traps keep the rule of every blow: a plate first.
    Visite v(plan({obj("pics", "spikes", {900.0f, 784.0f, 48.0f, 16.0f})}));
    enA(v);
    armer(v.vif(), Armure::Ramure, 3);
    const int avant = v.nova().health;
    v.nova().teleportTo({924.0f, 800.0f});
    for (int i = 0; i < 240 && v.vif().entieres == 3; ++i) v.step(1);
    CHECK(v.vif().entieres == 2);
    CHECK(v.nova().health == avant);
}

// 20 ----------------------------------------------------------------------------------------------- R28, R29, R30
TEST_CASE("vif 20: La Ramure — creatures thrown back to 3 tiles, unhurt; the rooted ones and the guardians never") {
    const auto place = [](Visite& v, const char* id, float ecart) {
        enA(v);
        armer(v.vif(), Armure::Ramure, 3);
        Enemy* e = v.creature(id, {800.0f, 800.0f});
        v.step(20);
        CHECK(e->alive());
        v.nova().teleportTo({e->box.center().x - ecart, 800.0f});
        CHECK(v.vif().entieres == 3);
        return e;
    };
    // At the edge of the gust, one tile at least: they end up to 4 tiles away.
    const struct {
        const char* id;
        float ecart, fin;
    } recus[] = {{"radicelle", 20.0f, 48.0f}, {"souchard", 20.0f, 48.0f}, {"radicelle", 44.0f, 60.0f}};
    for (const auto& [id, ecart, fin] : recus) {
        Visite v(plan());
        Enemy* e = place(v, id, ecart);
        const float x0 = v.nova().center().x, hp = e->hp();
        CHECK(coup(v));
        v.step(1);
        CHECK(e->mech().stunLeft > 0.0f);
        int pas = 1;
        for (; e->mech().stunLeft > 0.0f && pas < 200; ++pas) v.step(1);
        CHECK(pas <= 48 + 10);  // 0.4 s, and the blow's own stop of the image
        if (std::abs(e->center().x - x0 - fin) > 6.0f) std::printf("  %s : à %.1f px\n", id, e->center().x - x0);
        CHECK_NEAR(e->center().x - x0, fin, 6.0f);
        CHECK(e->hp() == hp);
    }
    {
        Visite v(plan());  // a flying one: stopped half a second, moved away
        enA(v);
        armer(v.vif(), Armure::Ramure, 1);
        Enemy* e = v.creature("phyllie", {800.0f, 795.0f});
        v.step(1);
        v.nova().teleportTo({e->center().x - 20.0f, 800.0f});
        const Vec2 n0 = v.nova().center();
        const float d0 = (e->center() - n0).length(), hp = e->hp();
        CHECK(coup(v));
        v.step(1);
        CHECK(e->mech().stunLeft > 0.3f && e->mech().stunLeft <= 0.51f);
        for (int i = 0; e->mech().stunLeft > 0.0f && i < 200; ++i) v.step(1);
        CHECK((e->center() - n0).length() > d0 + 15.0f);
        CHECK(e->hp() == hp);
    }
    {
        Visite v(plan());  // farther than 3 tiles: nothing
        Enemy* e = place(v, "radicelle", 60.0f);
        CHECK(coup(v));
        v.step(1);
        CHECK(v.vif().entieres == 2);
        CHECK(e->mech().stunLeft == 0.0f);
    }
    for (const char* id : {"lumignon", "aieule_racine", "ver_conduits"}) {
        Visite v(plan());
        Enemy* e = place(v, id, 20.0f);
        CHECK(e->forceAttack(*v.w, e->def().attacks.front().id));
        const AttackDef* attaque = e->currentAttack();
        CHECK(attaque != nullptr);
        const float x = e->box.x;
        CHECK(coup(v));
        v.step(2);
        if (e->mech().stunLeft != 0.0f || e->currentAttack() != attaque) std::printf("  %s : soufflé\n", id);
        CHECK(e->mech().stunLeft == 0.0f);
        CHECK(e->currentAttack() == attaque);
        CHECK_NEAR(e->box.x, x, 0.5f);
    }
    {
        Visite v(plan());  // two plates broken by one blow: one gust, at the end of that step only
        Enemy* e = place(v, "souchard", 20.0f);
        CHECK(coup(v, 2.0f));
        CHECK(v.vif().entieres == 1);
        CHECK(v.p->vue().bris == 2);
        v.step(1);
        CHECK(std::abs(e->vel.x) > 50.0f);
        e->vel = {};
        v.step(1);
        CHECK(std::abs(e->vel.x) < 1.0f);
    }
    {
        Visite v(plan());  // the Plume raises her at her last ground: the gust still leaves from where the plate broke
        Enemy* e = place(v, "radicelle", 20.0f);
        v.vif().entieres = 1;
        v.nova().health = 1;
        CHECK(v.p->donner(*v.w, "plume", 1) == 0);
        const float x0 = v.nova().center().x;
        CHECK(coup(v, 2.0f));
        v.step(1);
        CHECK(v.nova().alive());
        CHECK(v.p->etat.sac.compte("plume") == 0);
        CHECK(std::abs(v.nova().center().x - x0) > 100.0f);
        CHECK(e->mech().stunLeft > 0.0f);
        CHECK(e->vel.x > 50.0f);
    }
}

// 21 ----------------------------------------------------------------------------------------------- R28, R31, R32
TEST_CASE("vif 21: La Rancune — who struck is marked for 8 s, and beaten meanwhile gives a plate back") {
    const auto prete = [](Visite& v, int plaques = 1) {
        enA(v);
        armer(v.vif(), Armure::Rancune, plaques);
        Enemy* e = v.creature("radicelle", {1300.0f, 800.0f});  // out of reach: only the blows the test gives
        v.step(1);
        return e;
    };
    {
        Visite v(plan());  // a real contact
        prete(v);
        Enemy* e = v.creature("radicelle", {760.0f, 800.0f});
        v.step(1);
        for (int i = 0; i < 300 && v.vif().entieres == 1; ++i) {
            v.nova().teleportTo({e->box.center().x, 800.0f});
            v.step(1);
        }
        CHECK(v.vif().entieres == 0);
        CHECK(v.p->marque() == e->uid());
        e->kill(*v.w);
        CHECK(v.vif().entieres == 1);
        CHECK(v.p->avis() == "Ta plaque revient.");
        CHECK(v.p->marque() == 0);
    }
    {
        Visite v(plan());  // a real shot, long after it left
        Enemy* e = prete(v);
        Projectile tir;
        tir.pos = tir.prevPos = v.nova().center() - Vec2{60.0f, 0.0f};
        tir.vel = {240.0f, 0.0f};
        v.w->spawnProjectile(tir);
        v.step(1);
        CHECK(v.w->projectiles().size() == 1);
        v.w->projectiles().back().owner = e->uid();
        for (int i = 0; i < 90 && v.vif().entieres == 1; ++i) v.step(1);
        CHECK(v.vif().entieres == 0);
        CHECK(v.p->marque() == e->uid());
    }
    {
        Visite v(plan());  // still marked at the 959th step
        Enemy* e = prete(v);
        CHECK(coupDe(v, *e));
        CHECK(v.nova().health == 3);
        CHECK_NEAR(v.p->marqueReste(), 8.0f, 0.02f);
        v.nova().setInvulnerable(60.0f);
        v.step(959);
        CHECK(v.p->marque() == e->uid());
        e->kill(*v.w);
        CHECK(v.vif().entieres == 1);
    }
    {
        Visite v(plan());  // no longer after 961
        Enemy* e = prete(v);
        CHECK(coupDe(v, *e));
        v.nova().setInvulnerable(60.0f);
        v.step(961);
        CHECK(v.p->marque() == 0);
        e->kill(*v.w);
        CHECK(v.vif().entieres == 0);
    }
    {
        Visite v(plan());  // a blow of 2: two plates gone, one comes back
        Enemy* e = prete(v, 3);
        CHECK(coupDe(v, *e, 2.0f));
        CHECK(v.vif().entieres == 1);
        e->kill(*v.w);
        CHECK(v.vif().entieres == 2);
    }
    {
        Visite v(plan());  // a new mark takes the place of the one before
        Enemy* e1 = prete(v, 3);
        Enemy* e2 = v.creature("bogue", {1300.0f, 800.0f});
        CHECK(coupDe(v, *e1));
        v.step(kSansDanger);
        CHECK(coupDe(v, *e2));
        CHECK(v.p->marque() == e2->uid());
        e1->kill(*v.w);
        CHECK(v.vif().entieres == 1);
        e2->kill(*v.w);
        CHECK(v.vif().entieres == 2);
    }
    // Gone or blown up by itself: nothing comes back.
    for (const bool disparue : {false, true}) {
        Visite v(plan());
        Enemy* e = prete(v);
        CHECK(coupDe(v, *e));
        CHECK(v.p->marque() == e->uid());
        (disparue ? e->vanishing : e->noRewards) = true;
        e->kill(*v.w);
        CHECK(v.vif().entieres == 0);
        CHECK(v.p->marque() == 0);
    }
    {
        Visite v(plan({obj("pics", "spikes", {800.0f, 784.0f, 48.0f, 16.0f})}));  // spikes, an unknown author: nobody
        prete(v, 3);
        CHECK(coup(v));
        CHECK(v.vif().entieres == 2);
        CHECK(v.p->marque() == 0);
        v.step(kSansDanger);
        v.aller(824.0f, 5);
        CHECK(v.vif().entieres == 1);
        CHECK(v.p->marque() == 0);
    }
    {
        Visite v(plan());  // a summoned creature, one already beaten
        Enemy* e = prete(v, 3);
        Enemy* appelee = v.creature("radicelle", {1300.0f, 800.0f});
        appelee->summonedBy = 9999;
        CHECK(coupDe(v, *appelee));
        CHECK(v.vif().entieres == 2);
        CHECK(v.p->marque() == 0);
        v.step(kSansDanger);
        e->kill(*v.w);
        CHECK(coupDe(v, *e));
        CHECK(v.vif().entieres == 1);
        CHECK(v.p->marque() == 0);
    }
    {
        Visite v(plan({balise("ba", 700.0f)}));  // La Ramure marks nobody; changing armour wipes the mark
        enA(v, 712.0f);
        armer(v.vif(), Armure::Ramure, 3);
        v.vif().armures = static_cast<uint16_t>(bit(Armure::Ramure) | bit(Armure::Rancune));
        Enemy* e = v.creature("radicelle", {1300.0f, 800.0f});
        CHECK(coupDe(v, *e));
        CHECK(v.p->marque() == 0);
        v.vif().portee = Armure::Rancune;
        v.aller(712.0f, kSansDanger);
        CHECK(coupDe(v, *e));
        CHECK(v.p->marque() == e->uid());
        v.nova().teleportTo({712.0f, 800.0f});
        v.order(Commande::vif(Ordre::VifPorter, 1));
        CHECK(v.vif().portee == Armure::Ramure);
        CHECK(v.p->marque() == 0);
        e->kill(*v.w);
        CHECK(v.vif().entieres == 1);
    }
}

// 22 ----------------------------------------------------------------------------------------------- R33
TEST_CASE("vif 22: a guardian marked — 8 gestures give a plate back, then none is marked for 20 s") {
    const auto prete = [](Visite& v) {
        enA(v);
        armer(v.vif(), Armure::Rancune, 3);
        Enemy* g = v.creature("aieule_racine", {2050.0f, 800.0f});
        g->setDormant();  // it stays where it is: its blows and Nova's are the test's
        v.step(1);
        CHECK(coupDe(v, *g));
        CHECK(v.vif().entieres == 2);
        CHECK(v.p->marque() == g->uid());
        CHECK(v.p->marqueCoups() == 0);
        return g;
    };
    {
        Visite v(plan());
        Enemy* g = prete(v);
        const uint32_t a = v.w->newAttackTag("tir"), b = v.w->newAttackTag("epee");
        CHECK(a != 0 && b != 0 && a != b);
        touche(v, *g, a);
        CHECK(v.p->marqueCoups() == 1);
        touche(v, *g, a);
        CHECK(v.p->marqueCoups() == 1);  // the same gesture touching again
        touche(v, *g, b);
        touche(v, *g, a);
        touche(v, *g, b);
        CHECK(v.p->marqueCoups() == 2);  // … even with another in between
        touche(v, *g, v.w->newAttackTag("autre"), false);
        CHECK(v.p->marqueCoups() == 2);  // not a blow of Nova
        Enemy* e = v.creature("radicelle", {1300.0f, 800.0f});
        touche(v, *e, v.w->newAttackTag("autre"));
        CHECK(v.p->marqueCoups() == 2);  // not the marked one
        touche(v, *g, 0);
        touche(v, *g, 0);
        CHECK(v.p->marqueCoups() == 4);  // gestures unknown: each counts
        for (int i = 0; i < 3; ++i) touche(v, *g, v.w->newAttackTag("epee"));
        CHECK(v.p->marqueCoups() == 7);
        CHECK(v.vif().entieres == 2);
        touche(v, *g, v.w->newAttackTag("epee"));
        CHECK(v.vif().entieres == 3);
        CHECK(v.p->marque() == 0);
        CHECK(g->alive());

        v.step(kSansDanger);
        CHECK(coupDe(v, *g));
        CHECK(v.vif().entieres == 2);
        CHECK(v.p->marque() == 0);  // too soon
        v.step(kSansDanger);
        CHECK(coupDe(v, *e));
        CHECK(v.p->marque() == e->uid());  // an ordinary creature is marked all the same
        e->kill(*v.w);
        v.step(2400 - 2 * kSansDanger - 10);
        v.vif().entieres = 3;
        CHECK(coupDe(v, *g));
        CHECK(v.p->marque() == 0);  // 2 390 steps
        v.step(kSansDanger);
        v.vif().entieres = 3;
        CHECK(coupDe(v, *g));
        CHECK(v.p->marque() == g->uid());
        CHECK(v.p->marqueCoups() == 0);
    }
    {
        Visite v(plan());  // 7 gestures in time, the 8th too late
        Enemy* g = prete(v);
        for (int i = 0; i < 7; ++i) touche(v, *g, v.w->newAttackTag("epee"));
        CHECK(v.p->marqueCoups() == 7);
        v.step(961);
        CHECK(v.p->marque() == 0);
        touche(v, *g, v.w->newAttackTag("epee"));
        CHECK(v.vif().entieres == 2);
    }
    {
        Visite v(plan());  // it breaks another plate meanwhile: the 7 gestures stay counted, the 8 s start again
        Enemy* g = prete(v);
        const uint32_t vieux = v.w->newAttackTag("tir");
        touche(v, *g, vieux);
        for (int i = 0; i < 6; ++i) touche(v, *g, v.w->newAttackTag("epee"));
        v.step(kSansDanger);
        CHECK(coupDe(v, *g));
        CHECK(v.vif().entieres == 1);
        CHECK(v.p->marque() == g->uid());
        CHECK(v.p->marqueCoups() == 7);
        CHECK_NEAR(v.p->marqueReste(), 8.0f, 0.02f);
        touche(v, *g, vieux);
        CHECK(v.p->marqueCoups() == 7);  // the same gesture still counts once
        touche(v, *g, v.w->newAttackTag("epee"));
        CHECK(v.vif().entieres == 2);
        CHECK(v.p->marque() == 0);
    }
    {
        Visite v(plan());  // another creature breaks one: the mark is hers, the guardian's count is lost
        Enemy* g = prete(v);
        Enemy* e = v.creature("radicelle", {1300.0f, 800.0f});
        for (int i = 0; i < 7; ++i) touche(v, *g, v.w->newAttackTag("epee"));
        v.step(kSansDanger);
        CHECK(coupDe(v, *e));
        CHECK(v.p->marque() == e->uid());
        CHECK(v.p->marqueCoups() == 0);
        touche(v, *g, v.w->newAttackTag("epee"));
        CHECK(v.vif().entieres == 1);
        v.step(kSansDanger);
        CHECK(coupDe(v, *g));
        CHECK(v.p->marque() == g->uid());
        CHECK(v.p->marqueCoups() == 0);
    }
}

// 23 ----------------------------------------------------------------------------------------------- R23, R34
TEST_CASE("vif 23: a life lost, the last one, the Plume, « Recommencer » — nothing of the vif is lost, nothing is repaired") {
    for (const char* cas : {"vie", "derniere", "plume"}) {
        Visite v(plan());
        enA(v);
        Vif& f = v.vif();
        f.points = seuil(30) + 12;
        f.depenses = 12;
        armer(f, Armure::Rancune, 3);
        f.entieres = 2;
        f.especes = {{"radicelle", 3}};
        if (cas == std::string("derniere")) v.p->etat.vies = 1;
        if (cas == std::string("plume")) CHECK(v.p->donner(*v.w, "plume", 1) == 0);
        Enemy* e = v.creature("radicelle", {2050.0f, 800.0f});
        CHECK(coupDe(v, *e));
        CHECK(v.p->marque() == e->uid());
        Vif avant = f;
        v.nova().kill(*v.w);
        for (int i = 0; i < 1800 && v.p->suite() == Partie::Suite::Aucune && !(v.nova().alive() && i > 0); ++i) v.step(1);
        CHECK(v.p->suite() == (cas == std::string("vie") ? Partie::Suite::Balise : cas == std::string("derniere") ? Partie::Suite::Seuil : Partie::Suite::Aucune));
        CHECK(v.nova().alive() == (cas == std::string("plume")));
        avant.repos = f.repos;  // the time played, and nothing else
        CHECK(f == avant);
        // « Recommencer », leaving: the visit made again.
        Visite next(plan(), std::nullopt, Vif::fromJson(f.toJson()));
        next.p->etat = Etat::fromJson(v.p->etat.toJson(), 0);
        next.p->demarrer(*next.w, 0);
        CHECK(next.vif() == avant);
        v.p->demarrer(*v.w, 0);
        CHECK(v.p->marque() == 0);  // the mark is the visit's
        CHECK(v.p->marqueReste() == 0.0f);
        CHECK(v.vif() == avant);
    }
    {
        Visite v(plan());  // the Plume comes after the hearts, the hearts after the plate
        enA(v);
        armer(v.vif(), Armure::Ramure, 1);
        CHECK(v.p->donner(*v.w, "plume", 1) == 0);
        v.nova().health = 1;
        CHECK(coup(v));
        v.step(kSansDanger);
        CHECK(v.nova().health == 1);
        CHECK(v.p->etat.sac.compte("plume") == 1);
        CHECK(coup(v));
        v.step(5);
        CHECK(v.p->etat.sac.compte("plume") == 0);
    }
}

// 24 ----------------------------------------------------------------------------------------------- determinism
TEST_CASE("vif 24: the same inputs give the same vif and the same world") {
    const auto joue = [] {
        Visite v(plan({balise("ba", 700.0f), balise("bb", 1300.0f)}));
        v.vif().points = seuil(30);
        v.aller(712.0f, 30);
        v.order(Commande::vif(Ordre::VifForger, 1));
        v.order(Commande::vif(Ordre::VifForger, 2));
        for (int i = 0; i < 15; ++i) v.order(Commande::vif(Ordre::VifVerser));
        Enemy* e = v.creature("souchard", {860.0f, 800.0f});
        v.creature("radicelle", {900.0f, 800.0f});
        v.creature("phyllie", {840.0f, 740.0f});
        v.step(200, marche(1));
        v.order(Commande::vif(Ordre::VifPorter, 1));
        v.step(kSansDanger, marche(-1));
        coupDe(v, *e, 2.0f);
        v.step(90, marche(1));
        e->kill(*v.w);
        v.step(500, marche(1));
        CHECK(v.vif().possede(Armure::Ramure) && v.vif().possede(Armure::Rancune));
        CHECK(v.vif().especes.contains("souchard"));
        return std::pair<std::string, uint64_t>{v.vif().toJson().dump(), simulationStateHash(*v.w)};
    };
    const auto un = joue(), deux = joue();
    CHECK(un.first == deux.first);
    CHECK(un.second == deux.second);
}

// 25 ----------------------------------------------------------------------------------------------- nothing without armour
TEST_CASE("vif 25: without an armour nothing changes — 0 or 5 000 points, the same world step for step") {
    const auto joue = [](int64_t points) {
        Visite v(plan({balise("ba", 700.0f)}));
        v.vif().points = points;
        std::vector<uint64_t> empreintes;
        Enemy* e = v.creature("souchard", {860.0f, 800.0f});
        v.creature("radicelle", {600.0f, 800.0f});
        for (int i = 0; i < 6; ++i) {
            v.step(100, marche(i % 3 == 2 ? -1 : 1));
            if (i == 2) coupDe(v, *e);
            if (i == 4 && e->alive()) e->kill(*v.w);
            empreintes.push_back(simulationStateHash(*v.w));
        }
        CHECK(v.vif().points > points);
        return empreintes;
    };
    CHECK(joue(0) == joue(5000));
}

// 26 ----------------------------------------------------------------------------------------------- outside the Outremonde
TEST_CASE("vif 26: outside the Outremonde, a raid's blow reduced to 0 still lands and still flashes") {
    // The campaign, the raids, the teams and the mounts: test_determinism, test_coop, test_coop_net, test_raid_revive and
    // test_mounts, unchanged. None of them looks at the flash of such a blow.
    Visite v(plan());
    v.aller(600.0f, 30);
    v.w->outremonde.reset();
    v.w->setHurtScale(0.6f);
    CHECK(v.w->flashColor().a == 0);
    const int health = v.nova().health;
    CHECK(coup(v));
    CHECK(v.nova().health == health);
    CHECK(v.nova().state() == PlayerState::Hurt);
    CHECK(v.w->flashColor().a > 0);
}

// 27 ------------------------------------------------------------------------------- 2.244, the armours of the regions
namespace {
/// Nova in room « a » near a lit balise, every armour of the regions known, owned and worn one after the other.
void porte(Vif& f, Armure a, int plaques = 3) {
    armer(f, a, plaques);
    f.plans = 0xFFFF;
}
}  // namespace

TEST_CASE("vif 27: a plan — learned when taken (never in the bag), then the armour forged with 8 vifs and 6 of its material") {
    Visite v(plan({balise("ba", 700.0f)}));
    enA(v, 712.0f);
    Vif& f = v.vif();
    f.points = seuil(100);
    armer(f, Armure::Ramure, 1);
    const int avant = f.depenses;
    // No plan: refused, nothing taken.
    CHECK(v.p->refusVif(*v.w, Commande::vif(Ordre::VifForger, static_cast<int>(Armure::Tison))) == "Il te manque son plan : il attend dans un détour de sa région.");
    v.order(Commande::vif(Ordre::VifForger, static_cast<int>(Armure::Tison)));
    CHECK(!f.possede(Armure::Tison));
    CHECK(f.depenses == avant);
    // The plan: learned, not in the bag, said once.
    CHECK(Partie::portee("plan_tison"));
    CHECK(outremonde::armureDuPlan("plan_tison") == Armure::Tison);
    CHECK(v.p->donner(*v.w, "plan_tison", 1) == 0);
    CHECK(f.connait(Armure::Tison));
    CHECK(v.p->etat.sac.compte("plan_tison") == 0);
    // Materials missing: said, nothing taken.
    v.p->etat.sac.ajouter(v.p->catalogue(), "ferraille", 4);
    CHECK(v.p->refusVif(*v.w, Commande::vif(Ordre::VifForger, static_cast<int>(Armure::Tison))) == "Il te manque dans le sac : Ferraille : 2.");
    v.order(Commande::vif(Ordre::VifForger, static_cast<int>(Armure::Tison)));
    CHECK(!f.possede(Armure::Tison));
    CHECK(v.p->etat.sac.compte("ferraille") == 4);
    // Enough: forged, worn, 8 vifs and 6 Ferrailles gone, the rest kept.
    v.p->etat.sac.ajouter(v.p->catalogue(), "ferraille", 3);
    v.order(Commande::vif(Ordre::VifForger, static_cast<int>(Armure::Tison)));
    CHECK(f.possede(Armure::Tison));
    CHECK(f.portee == Armure::Tison);
    CHECK(f.depenses == avant + outremonde::kPrixArmure);
    CHECK(v.p->etat.sac.compte("ferraille") == 1);
    CHECK(v.p->avis() == "Armure forgée et portée : Le Tison.");
    // Kept by the save, read back.
    const Vif lu = Vif::fromJson(f.toJson());
    CHECK(lu == f);
    CHECK(lu.connait(Armure::Tison));
    CHECK(!lu.connait(Armure::Conque));
    CHECK(lu.connait(Armure::Rancune));  // the Racines' two need none
    // Every armour of the regions: a plan of the catalogue, a material of the catalogue, its sheet and its icon row.
    for (int i = static_cast<int>(Armure::Eclaircie); i < static_cast<int>(Armure::Count); ++i) {
        const auto a = static_cast<Armure>(i);
        const auto& info = outremonde::armureInfo(a);
        CHECK(v.p->catalogue().objet(info.plan) != nullptr);
        CHECK(outremonde::armureDuPlan(info.plan) == a);
        for (const auto& [id, n] : outremonde::materiaux(a)) {
            CHECK(v.p->catalogue().objet(id) != nullptr);
            CHECK(n > 0);
        }
        CHECK(info.icone == i + 2);
        CHECK(std::string(info.region).size() > 0);
    }
    CHECK(outremonde::materiaux(Armure::Unisson).size() >= 6);
}

TEST_CASE("vif 28: each armour of the regions does what it says when a plate breaks") {
    {  // La Croûte de sable: who struck is held 3 s
        Visite v(plan());
        enA(v);
        porte(v.vif(), Armure::Croute);
        Enemy* e = v.creature("souchard", {800.0f, 800.0f});
        v.step(20);
        v.nova().teleportTo({e->center().x - 20.0f, 800.0f});
        CHECK(coupDe(v, *e));
        v.step(1);
        CHECK(e->mech().stunLeft > 2.9f);
        CHECK(v.vif().entieres == 2);
    }
    {  // L'Éclaircie: 2 damage to who struck
        Visite v(plan());
        enA(v);
        porte(v.vif(), Armure::Eclaircie);
        Enemy* e = v.creature("souchard", {800.0f, 800.0f});
        v.step(20);
        const float hp = e->hp();
        CHECK(coupDe(v, *e));
        v.step(1);
        // the bolt is an impulse: the creature's own multiplier still counts (×1.5 on the souchard)
        CHECK_NEAR(e->hp(), hp - outremonde::kEclairDegats * e->def().multiplier(DamageType::Impulse), 0.01f);
    }
    {  // Le Tison: the pool at her feet burns a creature in it, once a second
        Visite v(plan());
        enA(v);
        porte(v.vif(), Armure::Tison);
        Enemy* e = v.creature("radicelle", {620.0f, 800.0f});
        v.step(5);
        v.nova().teleportTo({620.0f, 800.0f});
        const float hp = e->hp();
        CHECK(coup(v));  // at once: a step here and the radicelle may strike first (her blink would refuse this one)
        v.step(1);
        CHECK(v.p->durables().tison > 0);
        CHECK(e->hp() < hp);
    }
    {  // La Chaudronne: hidden; Le Grand Ressort: energy; La Facette: shots go back; La Figure de proue: the decoy
        Visite v(plan());
        enA(v);
        porte(v.vif(), Armure::Chaudronne);
        CHECK(coup(v));
        v.step(1);
        CHECK(v.nova().voile > outremonde::kVoileTemps - 5);
        v.step(outremonde::kVoileTemps);
        CHECK(v.nova().voile == 0);

        v.step(kSansDanger);
        v.vif().portee = Armure::Ressort;
        v.vif().armures |= bit(Armure::Ressort);
        v.nova().energy = 0.0f;
        CHECK(coup(v));
        v.step(1);
        CHECK(v.nova().energy >= outremonde::kRessortEnergie - 1.0f);

        v.step(kSansDanger);
        v.vif().portee = Armure::Facette;
        v.vif().armures |= bit(Armure::Facette);
        CHECK(coup(v));
        v.step(1);
        CHECK(v.nova().reflet > 0);

        v.step(kSansDanger);
        v.vif().portee = Armure::Proue;
        v.vif().armures |= bit(Armure::Proue);
        v.vif().entieres = v.vif().plaques();  // three blows broke three plates: whole again
        CHECK(coup(v));
        v.step(1);
        CHECK(v.w->decoyActive());
    }
    {  // La Veilleuse: the room dazzled, the guardian-less creatures stopped 2 s
        Visite v(plan());
        enA(v);
        porte(v.vif(), Armure::Veilleuse);
        Enemy* e = v.creature("souchard", {1000.0f, 800.0f});
        v.step(5);
        CHECK(coup(v));
        v.step(1);
        CHECK(e->mech().stunLeft > 1.9f);
    }
    {  // La Conque: slowed within 5 tiles, not farther
        Visite v(plan());
        enA(v);
        porte(v.vif(), Armure::Conque);
        Enemy* pres = v.creature("souchard", {650.0f, 800.0f});
        Enemy* loin = v.creature("souchard", {1000.0f, 800.0f});
        v.step(5);
        CHECK(coup(v));
        v.step(1);
        CHECK(pres->slowed());
        CHECK(!loin->slowed());
    }
    {  // La Corolle: the petals reach the nearest creatures
        Visite v(plan());
        enA(v);
        porte(v.vif(), Armure::Corolle);
        Enemy* e = v.creature("souchard", {680.0f, 800.0f});
        v.step(5);
        const float hp = e->hp();
        CHECK(coup(v));
        v.step(1);
        CHECK(v.p->durables().petales.size() == 1);
        v.step(60);
        CHECK(v.p->durables().petales.empty());
        CHECK(e->hp() < hp);
    }
    {  // Le Halo: its shards turn 5 s and hurt what they touch
        Visite v(plan());
        enA(v);
        porte(v.vif(), Armure::Halo);
        Enemy* e = v.creature("souchard", {600.0f + outremonde::kHaloRayon, 800.0f});
        v.step(5);
        v.nova().teleportTo({600.0f, 800.0f});
        const float hp = e->hp();
        CHECK(coup(v));
        v.step(130);
        CHECK(v.p->durables().halo > 0);
        CHECK((e->hp() < hp || !e->alive()));
    }
}

TEST_CASE("vif 29: L'Unisson carries the effects of two armours owned, chosen with « Lier »; the save keeps them") {
    Visite v(plan({balise("ba", 700.0f)}));
    enA(v, 712.0f);
    Vif& f = v.vif();
    f.points = seuil(200);
    armer(f, Armure::Ramure, 3);
    f.armures |= bit(Armure::Ressort) | bit(Armure::Facette);
    f.plans = bit(Armure::Unisson);
    for (const auto& [id, n] : outremonde::materiaux(Armure::Unisson)) v.p->etat.sac.ajouter(v.p->catalogue(), id, n);
    const int avant = f.depenses;
    v.order(Commande::vif(Ordre::VifForger, static_cast<int>(Armure::Unisson)));
    CHECK(f.portee == Armure::Unisson);
    CHECK(f.depenses == avant + outremonde::kPrixUnisson);
    CHECK(f.liens.size() == 2);  // the first two owned until she chooses
    CHECK((f.liens == std::vector<Armure>{Armure::Ramure, Armure::Ressort}));
    v.order(Commande::vif(Ordre::VifLier, static_cast<int>(Armure::Facette)));  // a third: the oldest leaves
    CHECK((f.effets() == std::vector<Armure>{Armure::Ressort, Armure::Facette}));
    // Both on one blow.
    v.nova().energy = 0.0f;
    CHECK(coup(v));
    v.step(1);
    CHECK(v.nova().reflet > 0);
    CHECK(v.nova().energy >= outremonde::kRessortEnergie - 1.0f);
    // Unlinked: gone from it. Read back as kept; a link to an armour not owned is dropped.
    v.order(Commande::vif(Ordre::VifLier, static_cast<int>(Armure::Facette)));
    CHECK((f.effets() == std::vector<Armure>{Armure::Ressort}));
    CHECK(Vif::fromJson(f.toJson()) == f);
    Json j = f.toJson();
    j["liens"] = Json::array({"tison", "unisson", "ressort", "ressort", "inconnue"});
    CHECK((Vif::fromJson(j).liens == std::vector<Armure>{Armure::Ressort}));
    // Linking without the Unisson worn: refused.
    v.order(Commande::vif(Ordre::VifPorter, static_cast<int>(Armure::Ramure)));
    CHECK(v.p->refusVif(*v.w, Commande::vif(Ordre::VifLier, static_cast<int>(Armure::Ressort))) == "Porte d'abord l'Unisson.");
}

TEST_CASE("vif 30: the armours of the regions — the same inputs give the same world") {
    const auto joue = [](Armure a) {
        Visite v(plan());
        enA(v);
        porte(v.vif(), a);
        Enemy* e = v.creature("souchard", {680.0f, 800.0f});
        v.creature("radicelle", {560.0f, 800.0f});
        v.step(30, marche(1));
        coupDe(v, *e);
        v.step(400, marche(-1));
        return std::pair<std::string, uint64_t>{v.vif().toJson().dump(), simulationStateHash(*v.w)};
    };
    for (int i = static_cast<int>(Armure::Eclaircie); i < static_cast<int>(Armure::Count); ++i) {
        const auto a = static_cast<Armure>(i);
        CHECK(joue(a) == joue(a));
    }
}
