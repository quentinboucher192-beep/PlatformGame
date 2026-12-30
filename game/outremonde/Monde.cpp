#include "game/outremonde/Monde.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <optional>
#include <set>
#include <string_view>

#include "engine/core/FileUtil.h"
#include "engine/core/Log.h"
#include "engine/core/Paths.h"
#include "game/outremonde/Outremonde.h"

namespace cosmic::outremonde {

namespace {

constexpr double kEdge = 1.0e7;  // no world goes that far (as origineOf)
constexpr float kBande = 32.0f;  // the rock two files of the world share at most (tools/levelgen/outremonde.py, bandes)

bool plainId(const std::string& s) {
    return !s.empty() && s.size() <= 32 &&
           std::all_of(s.begin(), s.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; });
}

/// A room's name (« r-4_34 », « antre »): plainId's letters and the minus sign.
bool plainRoom(const std::string& s) {
    return !s.empty() && s.size() <= 32 &&
           std::all_of(s.begin(), s.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-'; });
}

/// A level file of the Outremonde's own folder, and nothing that climbs out of it.
bool plainFile(const std::string& s) {
    const std::string dir = "outremonde/", ext = ".json";
    if (s.size() <= dir.size() + ext.size() || s.size() > 96 || !s.starts_with(dir) || !s.ends_with(ext) || s == kMondeFile) return false;
    const std::string name = s.substr(dir.size(), s.size() - dir.size() - ext.size());
    return std::all_of(name.begin(), name.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; });
}

/// `n` whole numbers of the world, read from an array (false: not that).
bool whole(const Json& a, size_t n, double* out) {
    if (!a.is_array() || a.size() != n) return false;
    for (size_t i = 0; i < n; ++i) {
        if (!a[i].is_number()) return false;
        const double v = a[i].get<double>();
        if (!std::isfinite(v) || std::abs(v) > kEdge || v != std::floor(v)) return false;
        out[i] = v;
    }
    return true;
}

int count(const Json& j, const char* key, int most) {
    const Json v = jfield(j, key);
    if (!v.is_number_integer()) return -1;
    const long long n = v.get<long long>();
    return n < 0 || n > most ? -1 : static_cast<int>(n);
}

}  // namespace

Monde Monde::seul() {
    Monde m;
    m.fichiers.push_back({"seuil", kLevelFile, {}, {}, {}, 0, 0});
    return m;
}

std::optional<Monde> Monde::fromJson(const Json& j, std::string* error) {
    auto no = [&](const std::string& why) -> std::optional<Monde> {
        if (error) *error = why;
        return std::nullopt;
    };
    if (!j.is_object() || jstr(j, "format") != "cosmic-outremonde-monde") return no("ce n'est pas un index du monde");
    if (jfield(j, "version") != Json(1)) return no("index d'une autre version");
    const Json files = jfield(j, "fichiers"), regions = jfield(j, "regions");
    if (!files.is_array() || files.empty() || files.size() > 64) return no("aucun fichier, ou trop");
    if (!regions.is_array() || regions.size() > 256) return no("régions illisibles");
    Monde m;
    for (const Json& f : files) {
        if (!f.is_object()) return no("fichier illisible");
        Fichier e;
        const Json id = jfield(f, "id"), file = jfield(f, "fichier"), names = jfield(f, "regions");
        if (!id.is_string() || !file.is_string()) return no("fichier sans nom");
        e.id = id.get<std::string>();
        e.fichier = file.get<std::string>();
        if (!plainId(e.id) || m.fichier(e.id)) return no("identifiant de fichier refusé : " + e.id);
        if (!plainFile(e.fichier)) return no("fichier hors du dossier de l'Outremonde : " + e.fichier);
        double o[2], r[4];
        if (!whole(jfield(f, "origine"), 2, o) || !whole(jfield(f, "rect"), 4, r) || r[2] <= 0.0 || r[3] <= 0.0) return no("place refusée : " + e.id);
        e.origine = {static_cast<float>(o[0]), static_cast<float>(o[1])};
        e.rect = {static_cast<float>(r[0]), static_cast<float>(r[1]), static_cast<float>(r[2]), static_cast<float>(r[3])};
        if (!names.is_array() || names.empty()) return no("fichier sans région : " + e.id);
        for (const Json& n : names) {
            if (!n.is_string() || !plainId(n.get<std::string>())) return no("région refusée dans " + e.id);
            e.regions.push_back(n.get<std::string>());
        }
        e.salles = count(f, "salles", 100000);
        e.balises = count(f, "balises", 100000);
        if (e.salles <= 0 || e.balises < 0) return no("comptes refusés : " + e.id);
        if (const Json liste = jfield(f, "liste"); liste.is_array())  // 2.212, the admin mode: lenient, entry by entry
            for (const Json& s : liste) {
                if (!s.is_array() || s.size() < 4 || s.size() > 7 || !s[0].is_string() || !s[1].is_string() || !s[2].is_string() || !s[3].is_array()) continue;
                Fichier::Salle salle{s[0].get<std::string>(), s[1].get<std::string>(), s[2].get<std::string>(), {}};
                if (s.size() >= 5 && s[4].is_number() && s[4].get<double>() >= 1.0 && s[4].get<double>() <= 4.0)  // 2.216
                    salle.force = static_cast<float>(s[4].get<double>());
                if (!plainRoom(salle.id) || !plainId(salle.type) || !plainId(salle.region) || e.liste.size() >= 8192) continue;
                for (const Json& b : s[3])
                    if (b.is_string() && plainId(b.get<std::string>()) && salle.boss.size() < 8) salle.boss.push_back(b.get<std::string>());
                // 2.232: their objects, in the same order; kept only when each boss has its own
                if (s.size() >= 6 && s[5].is_array() && s[5].size() == salle.boss.size() && salle.boss.size() == s[3].size())
                    for (const Json& g : s[5])
                        if (g.is_string() && plainRoom(g.get<std::string>())) salle.gardiens.push_back(g.get<std::string>());
                if (salle.gardiens.size() != salle.boss.size()) salle.gardiens.clear();
                if (s.size() == 7 && s[6].is_array())  // 2.239: the regions its passages lead to
                    for (const Json& v : s[6])
                        if (v.is_string() && plainId(v.get<std::string>()) && v.get<std::string>() != salle.region && salle.vers.size() < 8)
                            salle.vers.push_back(v.get<std::string>());
                e.liste.push_back(std::move(salle));
            }
        for (const Fichier& other : m.fichiers) {
            // Step 5: two files cut from one region share the rock between them (its band of two tiles), nothing more.
            const float iw = std::min(other.rect.right(), e.rect.right()) - std::max(other.rect.x, e.rect.x);
            const float ih = std::min(other.rect.bottom(), e.rect.bottom()) - std::max(other.rect.y, e.rect.y);
            if (iw > kBande && ih > kBande) return no(e.id + " et " + other.id + " se recouvrent");
            if (other.fichier == e.fichier) return no("fichier nommé deux fois : " + e.fichier);
        }
        m.fichiers.push_back(std::move(e));
    }
    std::set<std::string> seen;
    for (const Json& r : regions) {
        if (!r.is_object()) return no("région illisible");
        const Json id = jfield(r, "id"), name = jfield(r, "name"), file = jfield(r, "fichier");
        if (!id.is_string() || !name.is_string() || !file.is_string()) return no("région sans nom");
        Lieu l;
        l.region = {id.get<std::string>(), name.get<std::string>(), Color::fromHex(jstr(r, "color"), Color::white())};
        if (!plainId(l.region.id) || !seen.insert(l.region.id).second) return no("région refusée : " + l.region.id);
        const Fichier* in = m.fichier(file.get<std::string>());
        if (!in || std::find(in->regions.begin(), in->regions.end(), l.region.id) == in->regions.end()) return no("région dans aucun fichier : " + l.region.id);
        l.fichier = static_cast<int>(in - m.fichiers.data());
        m.regions.push_back(std::move(l));
    }
    for (const Fichier& f : m.fichiers)  // step 5: a region may go on in the next files (its entry names the first)
        for (const std::string& id : f.regions)
            if (!seen.contains(id)) return no("région sans fiche : " + id);
    if (const Json types = jfield(j, "types"); types.is_array())
        for (const Json& t : types)
            if (const std::string id = jstr(t, "id"), nom = jstr(t, "name"); plainId(id) && !nom.empty() && nom.size() <= 120 && m.types.size() < 256)
                m.types[id] = nom;
    return m;
}

const Monde::Fichier::Salle* Monde::salleDeRang(int rang, const Fichier** fichier) const {
    if (rang < 0) return nullptr;
    for (const Fichier& f : fichiers) {
        if (static_cast<size_t>(rang) < f.liste.size()) {
            if (fichier) *fichier = &f;
            return &f.liste[static_cast<size_t>(rang)];
        }
        rang -= static_cast<int>(f.liste.size());
    }
    return nullptr;
}

Monde Monde::lire() { return lire(fileOf(kMondeFile)); }

Monde Monde::lire(const std::filesystem::path& file) {
    const auto j = FileUtil::loadJsonIfExists(file);
    std::string why = "fichier introuvable";
    if (j) {
        if (auto m = fromJson(*j, &why)) return std::move(*m);
    }
    Log::warn("Outremonde : index du monde illisible ({}) : le monde d'un seul fichier.", why);
    return seul();
}

const Monde::Fichier* Monde::fichier(const std::string& id) const {
    for (const Fichier& f : fichiers)
        if (f.id == id) return &f;
    return nullptr;
}

const Monde::Fichier* Monde::fichierDe(const std::string& region) const {
    for (const Lieu& l : regions)
        if (l.region.id == region) return &fichiers[static_cast<size_t>(l.fichier)];
    return nullptr;
}

const Monde::Fichier* Monde::fichierA(Vec2 monde) const {
    for (const Fichier& f : fichiers)
        if (f.rect.contains(monde)) return &f;
    return nullptr;
}

namespace {
// « balise_812_-40 » → (812, -40).
std::optional<Vec2> placeDeBalise(const std::string& id) {
    constexpr std::string_view kNom = "balise_";
    if (!id.starts_with(kNom)) return std::nullopt;
    const char *s = id.data() + kNom.size(), *fin = id.data() + id.size();
    int x = 0, y = 0;
    const auto a = std::from_chars(s, fin, x);
    if (a.ec != std::errc{} || a.ptr == fin || *a.ptr != '_') return std::nullopt;
    const auto b = std::from_chars(a.ptr + 1, fin, y);
    if (b.ec != std::errc{} || b.ptr != fin) return std::nullopt;
    return Vec2{static_cast<float>(x), static_cast<float>(y)};
}
}  // namespace

const Monde::Fichier* Monde::fichierDeBalise(const std::string& id, const LevelData& level) const {
    const std::optional<Vec2> lieu = placeDeBalise(id);
    if (!lieu) return nullptr;
    for (const LevelObject& o : level.objects) {
        const std::optional<Vec2> ici = o.type == "checkpoint" ? placeDeBalise(o.id) : std::nullopt;
        if (ici) return fichierA(*lieu + (o.rect.center() - *ici) + origineOf(level));  // that one tells where the Seuil's cell is
    }
    return nullptr;
}

int Monde::salles() const {
    int n = 0;
    for (const Fichier& f : fichiers) n += f.salles;
    return n;
}

std::string Monde::ecart(const Fichier& f, const LevelData& level) const {
    const Vec2 o = origineOf(level);
    if (o != f.origine) return "origine";
    const Rect in{level.bounds.x + o.x, level.bounds.y + o.y, level.bounds.w, level.bounds.h};
    if (in.x != f.rect.x || in.y != f.rect.y || in.w != f.rect.w || in.h != f.rect.h) return "rect";
    const Layout lay = Layout::of(level);
    if (static_cast<int>(lay.rooms.size()) != f.salles) return "salles";
    std::vector<std::string> held;  // in the file's own order of regions, those that have a room
    for (const Region& r : lay.regions)
        if (std::any_of(lay.rooms.begin(), lay.rooms.end(), [&](const Room& room) { return room.region == r.id; })) held.push_back(r.id);
    if (held != f.regions) return "regions";
    for (const Room& room : lay.rooms)
        if (std::find(f.regions.begin(), f.regions.end(), room.region) == f.regions.end()) return "salle d'une région d'un autre fichier : " + room.id;
    for (const Region& r : lay.regions) {
        const auto known = std::find_if(regions.begin(), regions.end(), [&](const Lieu& l) { return l.region.id == r.id; });
        if (known != regions.end() && (known->region.name != r.name || known->region.color != r.color)) return "nom ou couleur de " + r.id;
    }
    const int balises = static_cast<int>(std::count_if(level.objects.begin(), level.objects.end(), [](const LevelObject& ob) { return ob.type == "checkpoint"; }));
    if (balises != f.balises) return "balises";
    return {};
}

}  // namespace cosmic::outremonde
