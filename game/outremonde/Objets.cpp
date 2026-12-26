#include "game/outremonde/Objets.h"

#include <algorithm>
#include <atomic>

#include "engine/core/ArenaHeap.h"
#include "engine/core/FileUtil.h"
#include "engine/core/Log.h"
#include "engine/core/Paths.h"
#include "game/outremonde/Outremonde.h"

namespace cosmic::outremonde {

namespace {
Json& prixEnLigne() {
    static Json p = Json::object();
    return p;
}
const Catalogue* lireCatalogue() {
    heap::ArenaOutside normalHeap;  // kept for the whole game: never in a savestate's arena
    const auto file = fileOf("outremonde/objets.json");  // 2.216: the downloaded world's prices when it has them
    auto j = FileUtil::loadJson(file);
    if (!j) Log::error("Outremonde : catalogue des objets illisible ({})", Paths::toUtf8(file));
    auto* c = new Catalogue(j ? Catalogue::fromJson(*j) : Catalogue{});
    c->appliquerPrix(prixEnLigne());
    return c;
}
std::atomic<const Catalogue*>& courant() {
    static std::atomic<const Catalogue*> c{lireCatalogue()};
    return c;
}
}  // namespace

const Catalogue& Catalogue::jeu() { return *courant().load(); }

// shortcut: the catalogue read before is never freed (a few KB per world revision), so a reference kept anywhere stays
// valid; free them only if revisions ever come by the hundreds in one session.
void Catalogue::recharger() { courant().store(lireCatalogue()); }

void Catalogue::setPrix(const Json& j) {
    const Json p = jfield(j, "prices");
    const Json now = p.is_object() ? p : Json::object();
    if (now == prixEnLigne()) return;
    prixEnLigne() = now;
    recharger();
}

void Catalogue::appliquerPrix(const Json& j) {
    if (!j.is_object()) return;
    for (Objet& o : objets_) {
        const auto it = j.find(o.id);
        if (o.prix <= 0 || it == j.end() || !it->is_number_integer()) continue;  // never sold: no shop takes a price for it
        const auto n = it->get<long long>();
        if (n >= 1 && n <= 99999) o.prix = static_cast<int>(n);
    }
}

Catalogue Catalogue::fromJson(const Json& j) {
    Catalogue c;
    if (const Json cats = jfield(j, "categories"); cats.is_array())
        for (const Json& k : cats)
            if (k.is_object() && !jstr(k, "name").empty()) c.categories_.push_back(jstr(k, "name"));
    if (const Json objs = jfield(j, "objets"); objs.is_array())
        for (const Json& o : objs) {
            if (!o.is_object() || jstr(o, "id").empty() || c.objet(jstr(o, "id"))) continue;
            Objet x;
            x.id = jstr(o, "id");
            x.name = jstr(o, "name");
            x.categorie = jstr(o, "categorie");
            x.description = jstr(o, "description");
            x.where = jstr(o, "where");
            x.prix = std::max(0, jget<int>(o, "prix", 0));
            x.pile = std::clamp(jget<int>(o, "pile", 0), 0, 999);
            x.revente = std::max(0, jget<int>(o, "revente", 0));
            x.usage = jstr(o, "usage");
            x.pret = jget<bool>(o, "pret", false);
            x.rang = static_cast<int>(c.objets_.size());
            c.objets_.push_back(std::move(x));
        }
    if (const Json shops = jfield(j, "boutiques"); shops.is_array())
        for (const Json& s : shops) {
            if (!s.is_object() || jstr(s, "id").empty()) continue;
            Boutique b{jstr(s, "id"), jstr(s, "name"), jstr(s, "description"), {}};
            if (const Json a = jfield(s, "articles"); a.is_array())
                for (const Json& v : a)
                    if (v.is_string() && c.objet(v.get<std::string>())) b.articles.push_back(v.get<std::string>());
            if (const Json r = jfield(s, "renvois"); r.is_array())
                for (const Json& v : r)
                    if (v.is_object() && !jstr(v, "boutique").empty() && !jstr(v, "text").empty() && b.renvois.size() < kBoutiquesMax)
                        b.renvois.emplace_back(jstr(v, "boutique"), jstr(v, "text"));
            c.boutiques_.push_back(std::move(b));
        }
    return c;
}

const Objet* Catalogue::objet(const std::string& id) const {
    for (const Objet& o : objets_)
        if (o.id == id) return &o;
    return nullptr;
}

const Boutique* Catalogue::boutique(const std::string& id) const {
    const int i = rangBoutique(id);
    return i >= 0 ? &boutiques_[static_cast<size_t>(i)] : nullptr;
}

int Catalogue::rangBoutique(const std::string& id) const {
    for (size_t i = 0; i < boutiques_.size(); ++i)
        if (boutiques_[i].id == id) return static_cast<int>(i);
    return -1;
}

int Catalogue::cell(const Objet& o, float time) {
    const int frame = static_cast<int>(std::max(0.0f, time) * kIconFps) % kIconFrames;
    return o.rang * kIconFrames + frame;
}

void Conteneur::agrandir(int n) {
    if (n > taille()) cases.resize(static_cast<size_t>(std::min(n, kCasesMax)));
}

bool Conteneur::resserrer() {
    const size_t open = static_cast<size_t>(accueil());
    if (cases.size() <= open) return false;
    const std::vector<Pile> before = cases;
    const auto kept = std::stable_partition(cases.begin() + static_cast<std::ptrdiff_t>(open), cases.end(), [](const Pile& p) { return !p.vide(); });
    cases.erase(kept, cases.end());
    return cases != before;
}

int Conteneur::ajouter(const Catalogue& c, const std::string& id, int n) {
    const Objet* o = c.objet(id);
    if (!o || o->pile <= 0 || n <= 0) return std::max(0, n);
    const size_t open = static_cast<size_t>(accueil());
    for (size_t i = 0; i < open; ++i)
        if (Pile& p = cases[i]; n > 0 && !p.vide() && p.id == id && p.n < o->pile) {
            const int k = std::min(n, o->pile - p.n);
            p.n += k;
            n -= k;
        }
    for (size_t i = 0; i < open; ++i)
        if (Pile& p = cases[i]; n > 0 && p.vide()) {
            const int k = std::min(n, o->pile);
            p = {id, k};
            n -= k;
        }
    return n;
}

int Conteneur::place(const Catalogue& c, const std::string& id, int n) const {
    const Objet* o = c.objet(id);
    if (!o || o->pile <= 0 || n <= 0) return 0;
    int room = 0;
    for (int i = 0; i < accueil(); ++i) {
        const Pile& p = cases[static_cast<size_t>(i)];
        if (p.vide()) room += o->pile;
        else if (p.id == id) room += std::max(0, o->pile - p.n);
        if (room >= n) return n;
    }
    return room;
}

bool Conteneur::retirer(const std::string& id, int n) {
    if (n <= 0 || compte(id) < n) return false;
    for (auto it = cases.rbegin(); it != cases.rend() && n > 0; ++it)
        if (!it->vide() && it->id == id) {
            const int k = std::min(n, it->n);
            it->n -= k;
            n -= k;
            if (it->n <= 0) *it = {};
        }
    return true;
}

int Conteneur::compte(const std::string& id) const {
    int n = 0;
    for (const Pile& p : cases)
        if (!p.vide() && p.id == id) n += p.n;
    return n;
}

bool Conteneur::videEntier() const {
    return std::all_of(cases.begin(), cases.end(), [](const Pile& p) { return p.vide(); });
}

bool Conteneur::deplacer(const Catalogue& c, int de, Conteneur& vers, int a) {
    if (de < 0 || de >= taille() || a < 0 || a >= vers.taille() || (&vers == this && de == a)) return false;
    Pile& src = cases[static_cast<size_t>(de)];
    Pile& dst = vers.cases[static_cast<size_t>(a)];
    if (src.vide()) return false;
    if (a >= vers.accueil()) return false;  // a slot « en trop »: nothing goes in
    if (!dst.vide() && dst.id != src.id && de >= accueil()) return false;  // a swap would put the other pile in one
    if (!dst.vide() && dst.id == src.id) {
        const Objet* o = c.objet(src.id);
        const int k = o ? std::min(src.n, o->pile - dst.n) : 0;
        if (k <= 0) return false;
        dst.n += k;
        src.n -= k;
        if (src.n <= 0) src = {};
        return true;
    }
    std::swap(src, dst);
    if (src.vide()) src = {};
    return true;
}

void Conteneur::trier(const Catalogue& c) {
    std::vector<Pile> piles;
    for (const Pile& p : cases)
        if (!p.vide()) piles.push_back(p);
    auto rang = [&](const Pile& p) {
        const Objet* o = c.objet(p.id);
        return o ? o->rang : 1 << 20;
    };
    std::stable_sort(piles.begin(), piles.end(), [&](const Pile& x, const Pile& y) { return rang(x) < rang(y); });
    std::fill(cases.begin(), cases.end(), Pile{});
    size_t extra = static_cast<size_t>(accueil());  // what the open slots cannot hold stays « en trop », in order
    for (const Pile& p : piles) {
        const int left = ajouter(c, p.id, p.n);  // merged: never more slots than before
        if (left > 0 && extra < cases.size()) cases[extra++] = {p.id, left};
    }
}

Json Conteneur::toJson() const {
    Json a = Json::array();
    for (size_t i = 0; i < cases.size(); ++i)
        if (!cases[i].vide()) a.push_back(Json::array({static_cast<int>(i), cases[i].id, cases[i].n}));
    return a;
}

Conteneur Conteneur::fromJson(const Catalogue& c, const Json& j, int n) {
    Conteneur out(std::clamp(n, 0, kCasesMax));
    if (!j.is_array()) return out;
    for (const Json& e : j) {
        if (!e.is_array() || e.size() != 3 || !e[0].is_number_integer() || !e[1].is_string() || !e[2].is_number_integer()) continue;
        const int slot = e[0].get<int>();
        const Objet* o = c.objet(e[1].get<std::string>());
        const int64_t count = e[2].get<int64_t>();
        if (slot < 0 || slot >= out.taille() || !o || o->pile <= 0 || count <= 0 || !out.cases[static_cast<size_t>(slot)].vide()) continue;
        out.cases[static_cast<size_t>(slot)] = {o->id, static_cast<int>(std::min<int64_t>(count, o->pile))};
    }
    return out;
}

}  // namespace cosmic::outremonde
