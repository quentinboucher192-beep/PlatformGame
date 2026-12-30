#include "game/outremonde/Outremonde.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <map>
#include <mutex>
#include <optional>

#include "engine/core/FileUtil.h"
#include "engine/core/Log.h"
#include "engine/core/Paths.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/EnemyDefinition.h"
#include "game/outremonde/Monde.h"
#include "game/outremonde/ObjetsMonde.h"

namespace cosmic::outremonde {

namespace {

constexpr int kVersion = 1;
constexpr size_t kMaxIds = 200000;
constexpr size_t kMaxId = 64;
constexpr int kMaxMapCells = 4 << 20;
constexpr size_t kMaxBalises = 4096;

bool goodId(const std::string& s) { return !s.empty() && s.size() <= kMaxId; }

std::set<std::string> idSet(const Json& j, const char* key) {
    std::set<std::string> out;
    if (const Json a = jfield(j, key); a.is_array())
        for (const Json& v : a)
            if (v.is_string() && goodId(v.get<std::string>()) && out.size() < kMaxIds) out.insert(v.get<std::string>());
    return out;
}

}  // namespace

Layout Layout::of(const LevelData& level) {
    Layout l;
    const Json om = jfield(level.metadata, "outremonde");
    if (!om.is_object()) return l;
    if (const Json rs = jfield(om, "regions"); rs.is_array())
        for (const Json& r : rs)
            if (r.is_object()) {
                Region reg{jstr(r, "id"), jstr(r, "name"), Color::fromHex(jstr(r, "color"), Color::white())};
                if (const Json planes = jfield(r, "background"); planes.is_array())
                    for (const Json& p : planes)
                        if (p.is_object() && reg.background.size() < kMaxRegionPlanes) reg.background.push_back(ParallaxLayerDef::fromJson(p));
                if (r.contains("backgroundColor")) reg.backgroundColor = colorFromJson(r["backgroundColor"], level.backgroundColor);
                if (r.contains("ambientLight")) reg.ambientLight = colorFromJson(r["ambientLight"], level.ambientLight);
                l.regions.push_back(std::move(reg));
            }
    if (const Json rs = jfield(om, "rooms"); rs.is_array())
        for (const Json& r : rs) {
            const Json b = jfield(r, "rect");
            if (!r.is_object() || !b.is_array() || b.size() != 4) continue;
            l.rooms.push_back({jstr(r, "id"), jstr(r, "region"), jstr(r, "kind"),
                               Rect{b[0].get<float>(), b[1].get<float>(), b[2].get<float>(), b[3].get<float>()}});
            if (const Json fin = jfield(r, "reussie"); fin.is_object()) {
                l.rooms.back().finSource = jstr(fin, "source");
                l.rooms.back().finTrigger = jstr(fin, "trigger");
                l.rooms.back().fait = jfield(fin, "objets");
            }
            if (const Json a = jfield(r, "arrivee"); a.is_array() && a.size() == 2 && a[0].is_number() && a[1].is_number())
                if (const Vec2 p{a[0].get<float>(), a[1].get<float>()}; l.rooms.back().rect.contains(p - Vec2{0.0f, 1.0f}))
                    l.rooms.back().arrivee = p;  // in its room, else none (a file changed by hand)
        }
    if (const Json rs = jfield(jfield(om, "ailleurs"), "salles"); rs.is_array())
        for (const Json& r : rs)
            if (r.is_string()) l.ailleurs.push_back(r.get<std::string>());
    return l;
}

int Layout::roomAt(Vec2 p) const {
    // The smallest room that holds the point: a recoin dug at a room's edge (étape 3) is itself, not its neighbour.
    int best = -1;
    float area = 0.0f;
    for (size_t i = 0; i < rooms.size(); ++i) {
        Rect r = rooms[i].rect;
        // … with the pit dug under its floor (tools/levelgen/outremonde_formes.py: two tiles deep; rock under the others).
        if (rooms[i].id.starts_with("recoin_")) r.h += 32.0f;
        if (r.contains(p) && (best < 0 || r.w * r.h < area)) best = static_cast<int>(i), area = r.w * r.h;
    }
    return best;
}

std::vector<Rect> Layout::around(int room, int steps) const {
    std::vector<char> in(rooms.size(), 0);
    in[static_cast<size_t>(room)] = 1;
    for (int s = 0; s < steps; ++s) {
        std::vector<char> next = in;  // a step reaches from the rooms of the step before, not from those it adds
        for (size_t a = 0; a < rooms.size(); ++a) {
            if (!in[a]) continue;
            const Rect touch = rooms[a].rect.expanded(1.0f);
            for (size_t b = 0; b < rooms.size(); ++b)
                if (rooms[b].rect.intersects(touch)) next[b] = 1;
        }
        in = std::move(next);
    }
    std::vector<Rect> out;
    for (size_t i = 0; i < rooms.size(); ++i)
        if (in[i]) out.push_back(rooms[i].rect);
    return out;
}

const Region* Layout::region(const std::string& id) const {
    for (const Region& r : regions)
        if (r.id == id) return &r;
    return nullptr;
}

const Room* Layout::reussiePar(const std::string& source, const std::string& trigger) const {
    if (source.empty()) return nullptr;
    for (const Room& r : rooms)
        if (r.finSource == source && r.finTrigger == trigger) return &r;
    return nullptr;
}

int Layout::count(const std::string& kind) const {
    return static_cast<int>(std::count_if(rooms.begin(), rooms.end(), [&](const Room& r) { return kind.empty() || r.kind == kind; }));
}

namespace {

/// The places kept in pixels by `objets` (Etat: « chutes », « camp »), moved by (dx, dy). In double, as the file holds
/// them: a place moved there and back is the same number, to the bit.
Json objetsMoved(Json objets, double dx, double dy) {
    if ((dx == 0.0 && dy == 0.0) || !objets.is_object()) return objets;
    auto move = [&](Json& at) {
        if (!at.is_object()) return;
        const auto x = at.find("x"), y = at.find("y");
        if (x == at.end() || y == at.end() || !x->is_number() || !y->is_number()) return;
        *x = x->get<double>() + dx;
        *y = y->get<double>() + dy;
    };
    if (const auto drops = objets.find("chutes"); drops != objets.end() && drops->is_array())
        for (Json& d : *drops) move(d);
    if (const auto camp = objets.find("camp"); camp != objets.end()) move(*camp);
    return objets;
}

}  // namespace

Vec2 origineOf(const LevelData& level) {
    if (!level.metadata.is_object()) return {};
    const auto om = level.metadata.find("outremonde");
    if (om == level.metadata.end() || !om->is_object()) return {};
    const auto o = om->find("origine");
    if (o == om->end() || !o->is_array() || o->size() != 2 || !(*o)[0].is_number() || !(*o)[1].is_number()) return {};
    const double x = (*o)[0].get<double>(), y = (*o)[1].get<double>();
    if (!std::isfinite(x) || !std::isfinite(y) || std::abs(x) > 1.0e7 || std::abs(y) > 1.0e7 || x != std::floor(x) || y != std::floor(y)) return {};
    return {static_cast<float>(x), static_cast<float>(y)};
}

void Save::poser(Vec2 origine) {
    // world = file + origine: from the frame they are in to the file's.
    objets = objetsMoved(std::move(objets), static_cast<double>(repere.x) - origine.x, static_cast<double>(repere.y) - origine.y);
    repere = origine;
}

Json Save::toJson() const {
    Json j = extra.is_object() ? extra : Json::object();  // what a later step keeps here (lives, bag...) is not this version's to drop
    j.update(Json{{"format", "cosmic.outremonde"}, {"version", kVersion}, {"visited", visited}, {"taken", taken},
                  {"powers", powers}, {"checkpoint", balise}, {"reussies", reussies}, {"vues", vues}});
    // The map as runs of the same value, row by row, starting with cells not seen.
    Json runs = Json::array();
    uint8_t cur = 0;
    int n = 0;
    for (uint8_t v : map) {
        if ((v != 0) != (cur != 0)) {
            runs.push_back(n);
            cur = v ? 1 : 0;
            n = 0;
        }
        ++n;
    }
    runs.push_back(n);
    j["map"] = {{"columns", mapCols}, {"rows", mapRows}, {"runs", std::move(runs)}};
    if (fichier.empty()) j.erase("fichier");  // the first file: the save of before, to the byte
    else j["fichier"] = fichier;
    if (mapX != 0 || mapY != 0) j["map"]["origine"] = {mapX, mapY};  // absent at 0, 0: the file of before, to the byte
    {  // the companions: over what was read (the sub-keys and the kinds of a later version stay)
        Json c = jfield(j, "companions");
        if (!c.is_object()) c = Json::object();
        Json t = jfield(c, "treats");
        if (!t.is_object()) t = Json::object();
        const Json mine = jfield(companions.toJson(), "treats");
        for (const RoleInfo& r : roles()) t.erase(r.species);
        t.update(mine);
        c["treats"] = std::move(t);
        // The collars' roles (étape 5, the niche), the same way: the kinds this version knows are written again.
        Json l = jfield(c, "roles");
        if (!l.is_object()) l = Json::object();
        for (const RoleInfo& r : roles()) l.erase(r.species);
        if (const Json worn = jfield(companions.toJson(), "roles"); worn.is_object()) l.update(worn);
        if (l.empty()) c.erase("roles");
        else c["roles"] = std::move(l);
        // … and who wears a collar: the kinds of a later version first, as read, then this version's.
        Json worn = Json::array();
        if (const Json was = jfield(c, "colliers"); was.is_array())
            for (const Json& e : was)
                if (!e.is_string() || !roleOf(e.get<std::string>())) worn.push_back(e);
        for (const std::string& id : companions.collars) worn.push_back(id);
        if (worn.empty()) c.erase("colliers");
        else c["colliers"] = std::move(worn);
        j["companions"] = std::move(c);
    }
    // At the first level of the file, not in « objets »: a 2.197 keeps the keys it does not know there, and writes « objets »
    // again without them. « balises » only once read or counted (its presence says the count of an older save is done).
    if (balisesLues) j["balises"] = balises;
    if (!annonces.empty() || j.contains("annonces")) j["annonces"] = annonces;
    if (objets.is_object()) j["objets"] = objetsMoved(objets, repere.x, repere.y);  // in the world's frame
    if (equipes) j["equipped"] = *equipes;
    else j.erase("equipped");  // never chosen (what was read there was no list)
    if (formes.owned != 0) j["formes"] = formes.toJson();  // étape 3 (absent: no form won)
    if (!monture.empty()) j["monture"] = monture.toJson();  // 2.236 (absent: none)
    else j.erase("monture");
    // The vif: always written, over what was read (the sub-keys of a later version stay).
    Json v = jfield(j, "vif");
    if (!v.is_object()) v = Json::object();
    v.update(vif.toJson());
    j["vif"] = std::move(v);
    return j;
}

Json MontureSave::toJson() const {
    Json j{{"espece", espece}, {"montee", montee}};
    if (pv) j["pv"] = *pv;
    return j;
}

MontureSave MontureSave::fromJson(const Json& j) {
    MontureSave m;
    if (!j.is_object()) return m;
    const std::string id = jstr(j, "espece");
    if (!goodId(id)) return m;
    m.espece = id;
    m.montee = jget<bool>(j, "montee", false);
    if (const Json v = jfield(j, "pv"); v.is_number()) {
        const double pv = v.get<double>();
        if (std::isfinite(pv) && pv > 0.0 && pv <= 1000.0) m.pv = static_cast<float>(pv);  // EnemyMount::hp is 1 to 1000
    }
    return m;
}

Save Save::fromJson(const Json& j) {
    Save s;
    if (!j.is_object()) return s;
    s.extra = j;
    s.newer = jget<int>(j, "version", 0) > kVersion;
    s.visited = idSet(j, "visited");
    s.taken = idSet(j, "taken");
    s.reussies = idSet(j, "reussies");
    s.vues = idSet(j, "vues");
    auto ids = [](const Json& a) {  // powers: texts of 64 characters at most, none twice, 64 at most
        std::vector<std::string> out;
        for (const Json& v : a)
            if (v.is_string() && goodId(v.get<std::string>()) && std::find(out.begin(), out.end(), v.get<std::string>()) == out.end() && out.size() < 64)
                out.push_back(v.get<std::string>());
        return out;
    };
    if (const Json a = jfield(j, "powers"); a.is_array()) s.powers = ids(a);
    if (const Json a = jfield(j, "equipped"); a.is_array()) s.equipes = ids(a);
    if (const std::string b = jstr(j, "checkpoint"); goodId(b)) s.balise = b;
    if (const std::string f = jstr(j, "fichier"); goodId(f)) s.fichier = f;
    if (const Json a = jfield(j, "balises"); a.is_array()) {
        // The order is the meaning (the last one she stood at at the end): a name written twice keeps its last place,
        // the last kMaxBalises are kept (as Partie::noterBalise). Read from the end, once: a damaged file of any length stays quick.
        s.balisesLues = true;
        std::set<std::string> vus;
        for (auto it = a.rbegin(); it != a.rend() && s.balises.size() < kMaxBalises; ++it)
            if (it->is_string() && goodId(it->get<std::string>()) && vus.insert(it->get<std::string>()).second) s.balises.push_back(it->get<std::string>());
        std::reverse(s.balises.begin(), s.balises.end());
    }
    s.annonces = idSet(j, "annonces");
    s.companions = CompanionsSave::fromJson(jfield(j, "companions"));
    if (const Json o = jfield(j, "objets"); o.is_object()) s.objets = o;
    s.formes = FormesSave::fromJson(jfield(j, "formes"));  // étape 3
    s.monture = MontureSave::fromJson(jfield(j, "monture"));  // 2.236
    s.vif = Vif::fromJson(jfield(j, "vif"));
    const Json m = jfield(j, "map");
    const int cols = jget<int>(m, "columns", 0), rows = jget<int>(m, "rows", 0);
    const Json runs = jfield(m, "runs");
    if (cols > 0 && rows > 0 && static_cast<int64_t>(cols) * rows <= kMaxMapCells && runs.is_array()) {
        const size_t total = static_cast<size_t>(cols) * static_cast<size_t>(rows);
        std::vector<uint8_t> cells;
        cells.reserve(total);
        uint8_t v = 0;
        bool ok = true;
        for (const Json& r : runs) {
            const int n = r.is_number_integer() ? r.get<int>() : -1;
            if (n < 0 || cells.size() + static_cast<size_t>(n) > total) {
                ok = false;
                break;
            }
            cells.insert(cells.end(), static_cast<size_t>(n), v);
            v = v ? 0 : 1;
        }
        if (ok && cells.size() == total) {
            s.mapCols = cols;
            s.mapRows = rows;
            s.map = std::move(cells);
            if (const Json o = jfield(m, "origine"); o.is_array() && o.size() == 2 && o[0].is_number_integer() && o[1].is_number_integer()) {
                const long long x = o[0].get<long long>(), y = o[1].get<long long>();
                if (x >= -10000000 && x <= 10000000 && y >= -10000000 && y <= 10000000) {  // no llabs: LLONG_MIN has no absolute value
                    s.mapX = static_cast<int>(x);
                    s.mapY = static_cast<int>(y);
                }
            }
        }
    }
    return s;
}

std::filesystem::path Save::file() { return Paths::userDir() / "outremonde.json"; }

Save Save::load() {
    const auto f = file();
    if (auto j = FileUtil::loadJsonIfExists(f); j && j->is_object()) {
        Save s = fromJson(*j);
        if (s.newer) Log::warn("Sauvegarde de l'Outremonde d'une version plus récente : lue, jamais réécrite");
        return s;
    }
    // Not a save (cut short, emptied): kept aside as the other saves are, for a new player's never to be written over it.
    std::error_code ec;
    if (std::filesystem::exists(f, ec)) {
        auto bad = f;
        bad += ".corrupt";
        std::filesystem::remove(bad, ec);
        std::filesystem::rename(f, bad, ec);
        if (ec) std::filesystem::copy_file(f, bad, std::filesystem::copy_options::overwrite_existing, ec);  // held by another program
        if (ec) {  // neither read nor kept aside (held by another program): never written over
            Log::warn("Sauvegarde de l'Outremonde illisible et impossible à mettre de côté : rien n'est écrit pendant cette visite");
            Save held;
            held.newer = true;
            return held;
        }
        Log::warn("Sauvegarde de l'Outremonde illisible : gardée dans {}", Paths::toUtf8(bad));
    }
    return {};
}

Save Save::essai() {
    Save s;
    s.newer = true;  // write() gives the hand back: nothing of the trial ever reaches the player's file
    s.objets = Json{{"sante", 2}};
    return s;
}

bool Save::write() const {
    if (newer) return true;  // a later version's keys and shapes are not this one's to write over
    // In the game, written by the writing thread (docs/PERFORMANCE.md « Écritures sans à-coup »), never in the frame.
    return FileUtil::writeTextAtomicSoon(file(), toJson().dump(2) + "\n");
}

int Save::visitedOf(const Layout& layout, const std::string& kind) const {
    int n = 0;
    for (const Room& r : layout.rooms)
        if ((kind.empty() || r.kind == kind) && visited.contains(r.id)) ++n;
    if (kind.empty())
        for (const std::string& id : layout.ailleurs) n += visited.contains(id) ? 1 : 0;
    return n;
}

namespace {

Fiche::Genre genreDe(const EnemyDefinition& d) {
    if (!d.isBoss) return Fiche::Genre::Creature;
    if (d.bossKind == "champion") return Fiche::Genre::Champion;
    if (d.bossKind == "errant") return Fiche::Genre::Errant;
    if (d.bossKind == "cache") return Fiche::Genre::Cache;
    return Fiche::Genre::Gardien;  // « gardien », absent, or a word not known here
}

/// The creatures of a region as the bestiary files them, from the game's list (by name): each species then its
/// elder forms, then the bosses by kind, the guardians last. An elder whose species is not a creature of the region
/// (a file changed by hand) keeps its place by name.
std::vector<const EnemyDefinition*> rangDe(const std::vector<const EnemyDefinition*>& tous, const std::string& region) {
    std::vector<const EnemyDefinition*> creatures, out;
    for (const EnemyDefinition* d : tous)
        if (d->builtin && d->outremonde == region && !d->isBoss) creatures.push_back(d);
    auto espece = [&](const EnemyDefinition* e) {
        return std::any_of(creatures.begin(), creatures.end(), [&](const EnemyDefinition* c) { return c != e && c->elderOf.empty() && c->id == e->elderOf; });
    };
    for (const EnemyDefinition* c : creatures) {
        if (!c->elderOf.empty() && espece(c)) continue;  // after its species, below
        out.push_back(c);
        if (c->elderOf.empty())
            for (const EnemyDefinition* e : creatures)
                if (e->elderOf == c->id && e != c) out.push_back(e);
    }
    for (Fiche::Genre g : {Fiche::Genre::Champion, Fiche::Genre::Errant, Fiche::Genre::Cache, Fiche::Genre::Gardien})
        for (const EnemyDefinition* d : tous)
            if (d->builtin && d->outremonde == region && d->isBoss && genreDe(*d) == g) out.push_back(d);
    return out;
}

}  // namespace

std::vector<Fiche> bestiaire(const ContentDatabase& content, const LevelData& construit, const Save& s, const Monde* monde) {
    return bestiaire(content.enemies(), construit, s, monde);  // by name, the guardians last already
}

std::vector<Fiche> bestiaire(const std::vector<const EnemyDefinition*>& tous, const LevelData& construit, const Save& s, const Monde* monde) {
    // A guardian beaten was met: the save of a version before the bestiary only knows it was taken.
    std::set<std::string> battus;
    for (const LevelObject& o : construit.objects)
        if (o.type == "enemy" && o.prop<bool>("boss", false) && s.taken.contains(o.id)) battus.insert(o.propStr("enemy"));
    if (monde)  // those of the other files, by the index (a save's « taken » holds every file's)
        for (const Monde::Fichier& f : monde->fichiers)
            for (const Monde::Fichier::Salle& salle : f.liste)
                for (size_t i = 0; i < salle.gardiens.size(); ++i)
                    if (s.taken.contains(salle.gardiens[i])) battus.insert(salle.boss[i]);
    std::vector<Fiche> out;
    // The definitions are walked, never `vues`: an id unknown or of the campaign changes nothing.
    for (const Region& r : Layout::of(construit).regions) {
        if (r.id.empty()) continue;
        for (const EnemyDefinition* d : rangDe(tous, r.id)) {
            const bool b = d->isBoss && battus.contains(d->id);
            out.push_back({d, r, b || s.vues.contains(d->id), b, true, genreDe(*d), !d->elderOf.empty()});
        }
    }
    if (out.empty()) return out;  // not this world (the campaign, the trial of L'Antichambre): no list
    // The whole world: the regions whose creatures are in the game before their rooms — read in the definitions, never a
    // closed list — in the order of the world (docs/media/outremonde_salles.json). Their names are the world's (whole
    // literals: tools/i18n/extract.py reads no composed label), their colour their guardian's; nothing there was met.
    static constexpr std::pair<const char*, const char*> kNoms[] = {
        {"racines", "Les Racines suspendues"}, {"conduits", "Les Conduits"}, {"sables", "Les Sables creux"}, {"forge", "La Forge noyée"},
        {"lacs", "Les Lacs du dessous"}, {"cite", "La Cité des engrenages"}, {"nuages", "La Mer de nuages"}, {"galeries", "Les Galeries de poussière"},
        {"coeur", "Le Cœur de l'Outremonde"}, {"ciel", "Le Ciel des épaves"},
        {"cristal", "Les Cavernes de cristal"},
        {"jardins", "Les Jardins à l'envers"},
        {"archipel", "L'Archipel des lunes"}};
    std::vector<std::string> aVenir;
    auto construite = [&](const std::string& id) { return std::any_of(out.begin(), out.end(), [&](const Fiche& f) { return f.region.id == id; }); };
    auto ajoute = [&](const std::string& id) {
        if (!construite(id) && std::find(aVenir.begin(), aVenir.end(), id) == aVenir.end()) aVenir.push_back(id);
    };
    for (const auto& [id, nom] : kNoms)
        if (std::any_of(tous.begin(), tous.end(), [&](const EnemyDefinition* d) { return d->builtin && d->outremonde == id; })) ajoute(id);
    std::set<std::string> autres;  // a region delivered before its name here: listed all the same, after those known
    for (const EnemyDefinition* d : tous)
        if (d->builtin && !d->outremonde.empty()) autres.insert(d->outremonde);
    for (const std::string& id : autres) ajoute(id);
    for (const std::string& id : aVenir) {
        Region r{id, "Outremonde", Color::white()};
        for (const auto& [connue, nom] : kNoms)
            if (id == connue) r.name = nom;
        for (const EnemyDefinition* d : tous)
            if (d->builtin && d->outremonde == id && genreDe(*d) == Fiche::Genre::Gardien) r.color = Color::fromHex(d->barColor, Color::white());
        for (const EnemyDefinition* d : rangDe(tous, id)) out.push_back({d, r, false, false, false, genreDe(*d), !d->elderOf.empty()});
    }
    return out;
}

bool keptOnceTaken(const LevelObject& o) {
    return o.type == "shard" || o.type == "heart_container" || o.type == "power_unlock" || o.type == "relic" ||
           (o.type == "enemy" && o.prop<bool>("boss", false)) || objetGarde(o);  // étape 2: chests opened, objects taken
}

namespace {
constexpr int kBandes = 5;  // force_de: 1 + 0.25 × (depth // 20), at most 2
std::array<std::atomic<int>, kBandes>& forcesEnLigne() {
    static std::array<std::atomic<int>, kBandes> f{-1, -1, -1, -1, -1};  // -1: the world's
    return f;
}
}  // namespace

void setForces(const Json& j) {
    const Json f = jfield(j, "forces");
    for (int i = 0; i < kBandes; ++i) {
        const Json v = f.is_object() ? jfield(f, std::to_string(i).c_str()) : Json();
        const bool ok = v.is_number_integer() && v.get<int64_t>() >= 0 && v.get<int64_t>() <= 300;
        forcesEnLigne()[static_cast<size_t>(i)].store(ok ? static_cast<int>(v.get<int64_t>()) : -1);
    }
}

float forceReglee(float force) {
    if (!std::isfinite(force)) return 1.0f;
    const int bande = std::clamp(static_cast<int>(std::lround((force - 1.0f) * 4.0f)), 0, kBandes - 1);
    const int p = forcesEnLigne()[static_cast<size_t>(bande)].load();
    return p < 0 ? force : 1.0f + static_cast<float>(p) / 100.0f;
}

namespace {
struct ReglageCreature {
    int pv = -1, coups = -1;  // -1: the band's
    std::optional<std::vector<std::string>> attaques;
};
std::mutex creaturesMutex;
std::map<std::pair<std::string, int>, ReglageCreature>& creaturesEnLigne() {  // (enemy, band) → the site's
    static std::map<std::pair<std::string, int>, ReglageCreature> m;
    return m;
}
int bandeDe(float force) { return std::isfinite(force) ? std::clamp(static_cast<int>(std::lround((force - 1.0f) * 4.0f)), 0, kBandes - 1) : 0; }
}  // namespace

void setCreatures(const Json& j) {
    std::map<std::pair<std::string, int>, ReglageCreature> m;
    const Json c = jfield(j, "creatures");
    if (c.is_object())
        for (const auto& [enemy, bandes] : c.items()) {
            if (!bandes.is_object()) continue;
            for (int i = 0; i < kBandes; ++i) {
                const Json b = jfield(bandes, std::to_string(i).c_str());
                if (!b.is_object()) continue;
                const auto pct = [&](const char* k) {
                    const Json v = jfield(b, k);
                    return v.is_number_integer() && v.get<int64_t>() >= 0 && v.get<int64_t>() <= 300 ? static_cast<int>(v.get<int64_t>()) : -1;
                };
                ReglageCreature r{pct("pv"), pct("coups"), std::nullopt};
                if (const Json a = jfield(b, "attaques"); a.is_array()) {
                    r.attaques.emplace();
                    for (const Json& id : a)
                        if (id.is_string()) r.attaques->push_back(id.get<std::string>());
                }
                if (r.pv >= 0 || r.coups >= 0 || r.attaques) m[{enemy, i}] = std::move(r);
            }
        }
    const std::lock_guard lock(creaturesMutex);
    creaturesEnLigne() = std::move(m);
}

void appliquerForces(LevelData& level) {
    const std::lock_guard lock(creaturesMutex);
    for (LevelObject& o : level.objects) {
        if (o.type != "enemy" || o.prop<bool>("boss", false)) continue;
        const float avant = o.prop<float>("force", 1.0f), apres = forceReglee(avant);
        const int bande = bandeDe(avant);
        const auto it = creaturesEnLigne().find({o.propStr("enemy"), bande});
        if (apres == avant && it == creaturesEnLigne().end()) continue;
        o.props["bande"] = bande;  // (the force changed no longer tells it)
        o.props["force"] = apres;
        if (it == creaturesEnLigne().end()) continue;
        const ReglageCreature& r = it->second;
        if (r.pv >= 0) o.props["forcePv"] = 1.0f + static_cast<float>(r.pv) / 100.0f;
        if (r.coups >= 0) o.props["forceCoups"] = 1.0f + static_cast<float>(r.coups) / 100.0f;
        if (r.attaques) o.props["attaques"] = *r.attaques;
    }
}

Start apply(LevelData& level, const Save& s, const std::string& rejouee) {
    Start st;
    const Layout lay = Layout::of(level);
    std::set<std::string> rejoues;  // 2.220: the guardians of the room fought again
    for (const Room& r : lay.rooms)
        if (!rejouee.empty() && r.id == rejouee)
            for (const LevelObject& o : level.objects)
                if (o.type == "enemy" && o.prop<bool>("boss", false) && r.rect.contains(o.rect.center())) rejoues.insert(o.id);
    auto pris = [&](const std::string& id) { return s.taken.contains(id) && !rejoues.contains(id); };
    std::set<std::string> given;  // the powers this world's tablets give: no other is carried (a file changed by hand)
    for (const LevelObject& o : level.objects)
        if (o.type == "power_unlock") given.insert(o.propStr("power"));
    // Grand monde, step 5: what the world's other files hold counts too — their tablets, crystal hearts and shards.
    const Json ailleurs = jfield(jfield(level.metadata, "outremonde"), "ailleurs");
    if (const Json p = jfield(ailleurs, "pouvoirs"); p.is_array())
        for (const Json& v : p)
            if (v.is_string()) given.insert(v.get<std::string>());
    if (const Json c = jfield(ailleurs, "coeurs"); c.is_object())
        for (const auto& [id, n] : c.items())
            if (s.taken.contains(id) && n.is_number_integer()) st.hearts += std::clamp(n.get<int>(), 1, 10);
    int fragmentsIci = 0;  // this file's shards taken, named as kept (the other files' are the rest of those names)
    auto gone = [&](const LevelObject& o) {
        // A tablet noted taken without its power (the game stopped between the two, a field dropped): still there to take.
        if (o.type == "power_unlock" && std::find(s.powers.begin(), s.powers.end(), o.propStr("power")) == s.powers.end()) return false;
        if (pris(o.id) && keptOnceTaken(o)) {
            if (resteVisible(o)) return false;  // étape 2: an opened chest stays there, open
            if (o.type == "heart_container") st.hearts += std::max(1, o.prop<int>("hearts", 1));
            if (o.type == "shard") ++st.shards;
            if (o.type == "shard" && o.id.starts_with("fragment_")) ++fragmentsIci;
            return true;
        }
        // A beaten guardian's combat zone goes with it (its doors stay as they were before the fight: open).
        if (o.type == "combat_zone") {
            const std::string waves = o.propStr("waves");
            if (waves.empty()) return false;
            size_t start = 0;
            while (start <= waves.size()) {
                const size_t end = std::min(waves.find_first_of(",;", start), waves.size());  // ids of a wave, waves
                if (!pris(waves.substr(start, end - start))) return false;
                start = end + 1;
            }
            return true;
        }
        return false;
    };
    std::erase_if(level.objects, gone);
    if (ailleurs.is_object())
        st.shards += std::max(0, static_cast<int>(std::count_if(s.taken.begin(), s.taken.end(), [](const std::string& id) { return id.starts_with("fragment_"); })) - fragmentsIci);
    // What a guardian beaten on an earlier visit had shown is still there: her event went with her.
    for (const LevelEvent& e : level.events) {
        if (e.trigger != "bossDefeated" || !pris(e.source)) continue;
        for (const EventAction& a : e.actions)
            if (LevelObject* o = a.type == "spawn" ? level.findObject(a.target) : nullptr) o->props["hidden"] = false;
    }
    // The rooms done: the world says what each one changes, the save only which ones.
    std::set<std::string> done;
    for (const Room& r : lay.rooms) {
        if (!s.reussies.contains(r.id) || r.id == rejouee || !r.fait.is_object()) continue;
        for (const auto& [id, props] : r.fait.items()) {
            if (props.is_null()) done.insert(id);
            else if (LevelObject* o = props.is_object() ? level.findObject(id) : nullptr) o->props.update(props);
        }
    }
    std::erase_if(level.objects, [&](const LevelObject& o) { return done.contains(o.id); });
    appliquerObjets(level, s);  // étape 2: chests opened, bags left on the ground
    st.tablettes.assign(given.begin(), given.end());
    auto has = [](const std::vector<std::string>& l, const std::string& id) { return std::find(l.begin(), l.end(), id) != l.end(); };
    for (const std::string& p : s.powers)
        if (given.contains(p)) st.trouves.push_back(p);
    // The powers chosen (never chosen: the first found), among those found, as many as the level has slots.
    for (const std::string& p : s.equipes ? *s.equipes : st.trouves)
        if (has(st.trouves, p) && !has(level.startPowers, p) && (level.maxPowers <= 0 || static_cast<int>(level.startPowers.size()) < level.maxPowers))
            level.startPowers.push_back(p);
    if (const LevelObject* cp = s.balise.empty() ? nullptr : level.findObject(s.balise); cp && cp->type == "checkpoint")
        st.spawn = Vec2{cp->rect.center().x, cp->rect.bottom()};
    return st;
}

namespace {
fs::path& folder() {
    static fs::path f;
    return f;
}
}  // namespace

void setFolder(const fs::path& dir) { folder() = dir; }

fs::path fileOf(const std::string& name) {
    const std::string dir = "outremonde/";
    if (!folder().empty() && name.starts_with(dir)) {
        const fs::path f = folder() / name.substr(dir.size());
        std::error_code ec;
        if (fs::is_regular_file(f, ec)) return f;
    }
    return Paths::dataDir() / name;
}

std::optional<LevelData> loadLevel(std::string* error, const char* name) {
    const auto file = fileOf(name);
    auto j = FileUtil::loadJson(file);
    if (!j) {
        if (error) *error = "fichier introuvable : " + Paths::toUtf8(file);
        return std::nullopt;
    }
    return LevelData::fromJson(*j, error);
}

}  // namespace cosmic::outremonde
