#include "game/outremonde/Base.h"

#include <algorithm>
#include <format>
#include <numeric>

#include "game/gameplay/GameWorld.h"
#include "game/levels/LevelData.h"
#include "game/outremonde/Partie.h"

namespace cosmic::outremonde {

namespace {
constexpr int kColonnes[kBaseNiveauMax + 1] = {8, 10, 12, 14, 16};
constexpr int kRangs[kBaseNiveauMax + 1] = {4, 5, 5, 6, 7};
constexpr float kAutour = 16.0f;  // around the plot, still « on it »
constexpr float kPortee = 12.0f;  // around a chest, still « at it »

bool touche(const Pose& p, const Meuble& m, int x, int y, int w, int h) { return x < p.x + m.w && p.x < x + w && y < p.y + m.h && p.y < y + h; }
}  // namespace

const std::vector<Meuble>& meubles() {
    static const std::vector<Meuble> all = {
        {"cbois", 1, 1, Usage::Coffre, 12},   {"cfer", 1, 1, Usage::Coffre, 24},     {"ccristal", 1, 1, Usage::Coffre, 48},
        {"clie", 1, 1, Usage::CoffreLie, 0},  {"lit", 2, 1, Usage::Lit, 0},          {"etabli", 2, 1, Usage::Etabli, 0},
        {"serre", 3, 2, Usage::Serre, 0},     {"vitrine", 2, 2, Usage::Vitrine, 0},  {"telep", 2, 2, Usage::Teleporteur, 0},
        {"fontaine", 2, 2, Usage::Fontaine, 0}, {"niche", 2, 1, Usage::Niche, 0},    {"lampe", 1, 2, Usage::Decor, 0},
        {"pot", 1, 1, Usage::Decor, 0},       {"tapis", 2, 1, Usage::Decor, 0},      {"statue", 1, 2, Usage::Statue, 0},
    };
    return all;
}

const Meuble* meuble(const std::string& id) {
    for (const Meuble& m : meubles())
        if (id == m.id) return &m;
    return nullptr;
}

// ------------------------------------------------------------------------------------------------------- the save

Json EtatBase::toJson() const {
    Json list = Json::array();
    for (const Pose& p : meubles) {
        Json e{{"id", p.id}, {"x", p.x}, {"y", p.y}};
        if (p.coffre.taille() > 0) e["cases"] = p.coffre.toJson();
        list.push_back(std::move(e));
    }
    for (const Json& m : inconnus) list.push_back(m);  // a later version's pieces, as they were read
    Json j = autres.is_object() ? autres : Json::object();  // … and its keys
    j["version"] = 1;
    j["niveau"] = niveau;
    j["meubles"] = std::move(list);
    j["lie"] = lie.toJson();
    if (dort) j["lit"] = true;
    if (!trophees.empty()) j["trophees"] = trophees;
    return j;
}

EtatBase EtatBase::fromJson(const Json& j) {
    const Catalogue& cat = Catalogue::jeu();
    EtatBase e;
    if (!j.is_object()) return e;
    if (const Json n = jfield(j, "niveau"); n.is_number_integer()) e.niveau = static_cast<int>(std::clamp<int64_t>(n.get<int64_t>(), 0, kBaseNiveauMax));
    e.lie = Conteneur::fromJson(cat, jfield(j, "lie"), kLieCases);
    const int cols = Base::colonnes(e.niveau), rows = Base::rangs(e.niveau);
    if (const Json list = jfield(j, "meubles"); list.is_array())
        for (const Json& m : list) {
            const Json x = jfield(m, "x"), y = jfield(m, "y");
            const Meuble* def = m.is_object() ? meuble(jstr(m, "id")) : nullptr;
            // A piece this version does not know (a later version's): kept as read and written back, with what it holds.
            if (!def && m.is_object() && jfield(m, "id").is_string() && !jstr(m, "id").empty() && jstr(m, "id").size() <= 32 && e.inconnus.size() < kInconnusMax &&
                m.dump().size() <= kInconnuOctets) {
                e.inconnus.push_back(m);
                continue;
            }
            if (!def || !cat.objet(def->id) || !x.is_number_integer() || !y.is_number_integer()) continue;
            const int64_t px = x.get<int64_t>(), py = y.get<int64_t>();
            if (px < 0 || py < 0 || px > cols - def->w || py > rows - def->h) continue;
            const bool over = std::any_of(e.meubles.begin(), e.meubles.end(), [&](const Pose& o) {
                return touche(o, *meuble(o.id), static_cast<int>(px), static_cast<int>(py), def->w, def->h);
            });
            if (over) continue;
            Pose p{def->id, static_cast<int>(px), static_cast<int>(py), Conteneur(0)};
            if (def->cases > 0) p.coffre = Conteneur::fromJson(cat, jfield(m, "cases"), def->cases);
            e.meubles.push_back(std::move(p));
        }
    if (const Json t = jfield(j, "trophees"); t.is_array())
        for (const Json& k : t)
            if (k.is_string() && k.get<std::string>().size() <= 64 && e.trophees.size() < 64 && std::find(e.trophees.begin(), e.trophees.end(), k.get<std::string>()) == e.trophees.end())
                e.trophees.push_back(k.get<std::string>());
    // The keys of a later version, kept too (small ones: a file changed by hand does not grow the save).
    for (auto it = j.begin(); it != j.end(); ++it) {
        static const char* const known[] = {"version", "niveau", "meubles", "lie", "lit", "trophees"};
        if (std::any_of(std::begin(known), std::end(known), [&](const char* k) { return it.key() == k; })) continue;
        if (it.key().size() > 32 || e.autres.size() >= 16 || it.value().dump().size() > kInconnuOctets) continue;
        e.autres[it.key()] = it.value();
    }
    // Asleep only in a bed that is there.
    const Json bed = jfield(j, "lit");
    e.dort = bed.is_boolean() && bed.get<bool>() && std::any_of(e.meubles.begin(), e.meubles.end(), [](const Pose& p) { return meuble(p.id)->usage == Usage::Lit; });
    return e;
}

// ------------------------------------------------------------------------------------------------------ the cells

int Base::colonnes(int niveau) { return kColonnes[std::clamp(niveau, 0, kBaseNiveauMax)]; }
int Base::rangs(int niveau) { return kRangs[std::clamp(niveau, 0, kBaseNiveauMax)]; }

bool Base::libre(int x, int y, int w, int h, int sauf) const {
    if (x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > colonnes() || y + h > rangs()) return false;
    for (size_t i = 0; i < etat.meubles.size(); ++i) {
        const Pose& p = etat.meubles[i];
        const Meuble* m = static_cast<int>(i) == sauf ? nullptr : meuble(p.id);
        if (m && touche(p, *m, x, y, w, h)) return false;
    }
    return true;
}

int Base::repos(int x, int y, int w, int h, int sauf) const {
    y = std::clamp(y, 0, std::max(0, rangs() - h));  // asked too high: from the plot's top
    if (!libre(x, y, w, h, sauf)) return -1;
    while (y > 0 && libre(x, y - 1, w, h, sauf)) --y;
    return y;
}

int Base::en(int x, int y) const {
    for (size_t i = 0; i < etat.meubles.size(); ++i) {
        const Pose& p = etat.meubles[i];
        const Meuble* m = meuble(p.id);
        if (m && touche(p, *m, x, y, 1, 1)) return static_cast<int>(i);
    }
    return -1;
}

int Base::essai(int slot, int x, int y) const {
    const Conteneur& sac = partie_.etat.sac;
    if (slot < 0 || slot >= sac.taille() || sac.cases[static_cast<size_t>(slot)].vide()) return -1;
    const Meuble* m = meuble(sac.cases[static_cast<size_t>(slot)].id);
    const int at = m ? repos(x, y, m->w, m->h) : -1;
    return at >= 0 && refus(*m, at, -1).empty() ? at : -1;  // as the order: what it would refuse is no place
}

void Base::tasser() {
    // From the ground up: each piece falls onto what already came to rest.
    std::vector<int> order(etat.meubles.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return etat.meubles[static_cast<size_t>(a)].y < etat.meubles[static_cast<size_t>(b)].y; });
    for (const int i : order) {
        Pose& p = etat.meubles[static_cast<size_t>(i)];
        const Meuble* m = meuble(p.id);
        while (m && p.y > 0 && libre(p.x, p.y - 1, m->w, m->h, i)) --p.y;
    }
}

// ------------------------------------------------------------------------------------------------- in the world

std::shared_ptr<Base> Base::creer(Partie& p, const Json& cle, const LevelData& level, const LevelData* construit) {
    auto b = std::make_shared<Base>(p);
    b->etat = EtatBase::fromJson(cle);
    b->tasser();  // a file changed by hand: nothing hangs
    for (const LevelObject& o : level.objects)
        if (o.type == kTerrain) {
            b->terrain_ = o.rect;
            b->placee_ = true;
            break;
        }
    // The guardians, from the level as built (the save's one no longer holds those beaten).
    for (const LevelObject& o : (construit ? *construit : level).objects)
        if (o.type == "enemy" && jget<bool>(o.props, "boss", false) && !o.propStr("enemy").empty()) b->gardiens_.emplace_back(o.id, o.propStr("enemy"));
    Base* raw = b.get();  // the Partie holds the base: its orders never outlive it
    p.surOrdre(static_cast<Ordre>(16), static_cast<Ordre>(31), [raw](GameWorld& w, Commande k) { raw->ordre(w, k); });
    return b;
}

bool Base::vendable(const std::string& id) const {
    const Meuble* m = meuble(id);
    if (!m || m->usage != Usage::Lit) return true;
    const bool pose = std::any_of(etat.meubles.begin(), etat.meubles.end(), [](const Pose& p) { return meuble(p.id)->usage == Usage::Lit; });
    return !pose && partie_.possede(id) == 0;
}

int Base::enCoffres(const std::string& id) const {
    int n = etat.lie.compte(id);
    for (const Pose& p : etat.meubles) n += p.coffre.compte(id);
    return n;
}

Rect Base::terrain() const {
    const float w = colonnes() * kBaseCase, h = rangs() * kBaseCase;
    return {terrain_.x, terrain_.bottom() - h, w, h};
}

Rect Base::caseRect(int x, int y) const { return {terrain_.x + x * kBaseCase, terrain_.bottom() - (y + 1) * kBaseCase, kBaseCase, kBaseCase}; }

Rect Base::rect(const Pose& p) const {
    const Meuble* m = meuble(p.id);
    const int w = m ? m->w : 1, h = m ? m->h : 1;
    return {terrain_.x + p.x * kBaseCase, terrain_.bottom() - (p.y + h) * kBaseCase, w * kBaseCase, h * kBaseCase};
}

bool Base::surPlace(const GameWorld& w) const {
    return placee_ && w.player().alive() && terrain().expanded(kAutour).intersects(w.player().box);
}

void Base::dire(GameWorld& w, const std::string& text, bool bulle) {
    avis_ = text;
    ++avisCompte_;
    if (bulle) w.hint(text, 2.6f);  // (an order of a screen: the screen shows the notice itself, no bubble piles up under it)
}

bool Base::auSol(const Meuble& m) { return m.usage != Usage::Decor && m.usage != Usage::Statue; }

std::string Base::refus(const Meuble& m, int rang, int sauf) const {
    // What is used stands on the ground: Nova, on the ground, could not reach it on another piece.
    if (m.usage == Usage::Lit)
        for (size_t i = 0; i < etat.meubles.size(); ++i)
            if (static_cast<int>(i) != sauf && meuble(etat.meubles[i].id)->usage == Usage::Lit) return "Un seul lit sur ton terrain.";
    if (auSol(m) && rang > 0) return "Ce meuble se pose au sol, pas sur un autre.";
    return {};
}

void Base::fermer() {
    ouvert_ = -1;
    partie_.coffreOuvert = nullptr;
}

void Base::veiller(GameWorld& w) {
    if (ouvert_ < 0) return;
    const bool la = ouvert_ < static_cast<int>(etat.meubles.size()) && w.player().alive() &&
                    rect(etat.meubles[static_cast<size_t>(ouvert_)]).expanded(kPortee).intersects(w.player().box);
    if (!la) fermer();
}

// ---------------------------------------------------------------------------------------------------- the orders

bool Base::poser(GameWorld& w, int slot, int x, int y) {
    Conteneur& sac = partie_.etat.sac;
    if (!surPlace(w) || slot < 0 || slot >= sac.taille()) return false;
    Pile& pile = sac.cases[static_cast<size_t>(slot)];
    const Meuble* m = pile.vide() ? nullptr : meuble(pile.id);
    const Objet* o = m ? partie_.catalogue().objet(m->id) : nullptr;
    if (!m || !o) return false;
    const int at = repos(x, y, m->w, m->h);
    if (at < 0) {
        dire(w, "Pas la place ici.");
        return false;
    }
    if (const std::string no = refus(*m, at, -1); !no.empty()) {
        dire(w, no);
        return false;
    }
    fermer();  // the list of pieces grows: nothing may point into it
    etat.meubles.push_back({m->id, x, at, Conteneur(m->cases)});
    if (--pile.n <= 0) pile = {};
    partie_.marquer();
    w.playSound("sounds/ui_confirm.wav", 0.6f, 0.9f);
    dire(w, std::format("{} : en place.", o->name));
    return true;
}

bool Base::ranger(GameWorld& w, int x, int y) {
    const int i = surPlace(w) ? en(x, y) : -1;
    if (i < 0) return false;
    const Pose& p = etat.meubles[static_cast<size_t>(i)];
    const Objet* o = partie_.catalogue().objet(p.id);
    if (!o) return false;
    if (!p.coffre.videEntier()) {
        dire(w, "Vide d'abord ce coffre.");
        return false;
    }
    if (partie_.etat.sac.place(partie_.catalogue(), p.id, 1) < 1) {
        dire(w, "Le sac est plein.");
        return false;
    }
    fermer();
    partie_.etat.sac.ajouter(partie_.catalogue(), p.id, 1);
    const std::string name = o->name;
    etat.meubles.erase(etat.meubles.begin() + i);
    tasser();
    if (!reveil()) etat.dort = false;  // the bed she sleeps in is in the bag: the last balise again
    partie_.marquer();
    w.playSound("sounds/ui_back.wav", 0.6f, 1.1f);
    dire(w, std::format("{} : de retour dans le sac.", name));
    return true;
}

bool Base::bouger(GameWorld& w, int de, int x, int y) {
    const int i = surPlace(w) ? en(de % 16, de / 16) : -1;
    if (i < 0) return false;
    Pose& p = etat.meubles[static_cast<size_t>(i)];
    const Meuble* m = meuble(p.id);
    if (!m) return false;
    const int at = repos(x, y, m->w, m->h, i);
    if (at < 0) {
        dire(w, "Pas la place ici.");
        return false;
    }
    if (x == p.x && at == p.y) return false;
    if (const std::string no = refus(*m, at, i); !no.empty()) {
        dire(w, no);
        return false;
    }
    p.x = x;
    p.y = at;
    tasser();  // what stood on it falls
    partie_.marquer();
    w.playSound("sounds/ui_confirm.wav", 0.6f, 0.9f);
    return true;
}

bool Base::ouvrir(GameWorld& w, int cell) {
    if (cell == 255) {
        fermer();
        return true;
    }
    const int i = placee_ && w.player().alive() ? en(cell % 16, cell / 16) : -1;
    if (i < 0) return false;
    Pose& p = etat.meubles[static_cast<size_t>(i)];
    const Meuble* m = meuble(p.id);
    if (!m || (m->usage != Usage::Coffre && m->usage != Usage::CoffreLie) || !rect(p).expanded(kPortee).intersects(w.player().box)) return false;
    ouvert_ = i;
    partie_.coffreOuvert = m->usage == Usage::CoffreLie ? &etat.lie : &p.coffre;
    return true;
}

void Base::ordre(GameWorld& w, Commande k) {
    switch (static_cast<OrdreBase>(k.ordre)) {
        case OrdreBase::Poser: poser(w, k.a, k.b, k.c); return;
        case OrdreBase::Ranger: ranger(w, k.a, k.b); return;
        case OrdreBase::Bouger: bouger(w, k.a, k.b, k.c); return;
        case OrdreBase::Coffre: ouvrir(w, k.a); return;
        case OrdreBase::Vendre: vendre(w, k.a, k.b); return;
        case OrdreBase::Agrandir: agrandir(w, k.a); return;
        default: return;  // an order of a later version: nothing
    }
}

// ------------------------------------------------------------------------------------ sold to the Brocante

int Base::brocante() const { return partie_.catalogue().rangBoutique("brocante"); }

int Base::rachat(const std::string& id) const {
    const Objet* o = partie_.catalogue().objet(id);
    return o && o->pret && o->revente > 0 ? o->revente : 0;
}

bool Base::aVendre() const {
    return std::any_of(partie_.etat.sac.cases.begin(), partie_.etat.sac.cases.end(), [&](const Pile& p) { return !p.vide() && rachat(p.id) > 0; });
}

bool Base::vendre(GameWorld& w, int slot, int n) {
    // Only in front of the Brocante (as a purchase), only what it buys, only what the bag holds.
    if (!partie_.aLaBoutique(w, brocante())) return false;
    Conteneur& sac = partie_.etat.sac;
    int64_t gain = 0;
    std::string name;
    int sold = 0;
    auto sell = [&](Pile& p, int count) {
        const int each = rachat(p.id);
        if (p.vide() || each <= 0) return;
        const int k = count <= 0 ? p.n : std::min(count, p.n);
        name = partie_.catalogue().objet(p.id)->name;
        gain += static_cast<int64_t>(each) * k;
        sold += k;
        p.n -= k;
        if (p.n <= 0) p = Pile{};
    };
    if (slot == 255) {
        for (Pile& p : sac.cases) sell(p, 0);
    } else if (slot >= 0 && slot < sac.taille()) {
        sell(sac.cases[static_cast<size_t>(slot)], n);
    }
    if (sold <= 0) return false;
    // Sold, not picked up: the shards go to the purse without counting towards a life.
    partie_.etat.bourse = static_cast<int>(std::min<int64_t>(kBourseMax, partie_.etat.bourse + gain));
    partie_.marquer();
    w.playSound("sounds/ui_confirm.wav", 0.7f, 1.3f);
    dire(w, sold == 1 ? std::format("{} : vendu pour {} éclats.", name, gain) : std::format("{} objets vendus pour {} éclats.", sold, gain));
    return true;
}

// ------------------------------------------------------------------ the guardians' rewards, the plot growing

int Base::recompenser(GameWorld& w, const std::set<std::string>& taken, bool again) {
    const Catalogue& cat = partie_.catalogue();
    int given = 0;
    attendus_.clear();
    for (const auto& [id, kind] : gardiens_) {
        if (!taken.contains(id) || std::find(etat.trophees.begin(), etat.trophees.end(), kind) != etat.trophees.end()) continue;
        // Both or nothing: a statue and a plan, each in a slot of its own.
        Conteneur essai = partie_.etat.sac;
        if (essai.ajouter(cat, "statue", 1) != 0 || essai.ajouter(cat, "plan", 1) != 0) {
            attendus_.insert(id);
            continue;
        }
        partie_.etat.sac = std::move(essai);
        etat.trophees.push_back(kind);
        ++given;
    }
    if (given > 0) {
        partie_.marquer();
        // (« une vitrine »: she may not have bought one yet.)
        w.hint("Gardien vaincu : une statue et un plan de la base sont dans ton sac ; son trophée s'expose dans une vitrine.", 6.0f);
    } else if (!attendus_.empty() && !again) {
        w.hint("Fais de la place dans ton sac : la récompense d'un gardien vaincu t'attend.", 5.0f);
    }
    return given;
}

void Base::retenter(GameWorld& w) {
    if (attendus_.empty()) return;
    const std::set<std::string> beaten = attendus_;  // (recompenser() fills the set again with who still waits)
    recompenser(w, beaten, true);
}

int Base::planEnSac() const {
    if (etat.niveau >= kBaseNiveauMax) return -1;
    const Conteneur& sac = partie_.etat.sac;
    for (int i = 0; i < sac.taille(); ++i)
        if (const Pile& p = sac.cases[static_cast<size_t>(i)]; !p.vide() && p.id == "plan") return i;
    return -1;
}

bool Base::agrandir(GameWorld& w, int slot) {
    if (!surPlace(w) || slot < 0 || slot >= partie_.etat.sac.taille()) return false;
    Pile& p = partie_.etat.sac.cases[static_cast<size_t>(slot)];
    if (p.vide() || p.id != "plan") return false;
    if (etat.niveau >= kBaseNiveauMax) {
        dire(w, "Ton terrain est déjà à sa plus grande taille.");
        return false;
    }
    if (--p.n <= 0) p = Pile{};
    ++etat.niveau;
    partie_.marquer();
    w.playSound("sounds/ui_confirm.wav", 0.8f, 0.9f);
    dire(w, std::format("Ton terrain s'agrandit : {} × {} cases.", colonnes(), rangs()));
    return true;
}

// ---------------------------------------------------------------------------------- the bed and the fountain

bool Base::utiliser(GameWorld& w, int piece) {
    if (piece < 0 || piece >= static_cast<int>(etat.meubles.size()) || !surPlace(w)) return false;
    const Meuble* m = meuble(etat.meubles[static_cast<size_t>(piece)].id);
    if (!m) return false;
    Player& nova = w.player();
    if (m->usage == Usage::Fontaine) {
        if (nova.health >= nova.maxHealth()) {
            dire(w, "Tes cœurs sont déjà pleins.", true);
            return true;
        }
        nova.health = nova.maxHealth();
        partie_.marquer();
        w.playSound("sounds/ui_confirm.wav", 0.7f, 1.2f);
        dire(w, "La fontaine te rend tous tes cœurs.", true);
        return true;
    }
    if (m->usage == Usage::Vitrine) {
        const size_t n = etat.trophees.size();
        dire(w, n == 0 ? std::string("Ta vitrine est vide : bats un gardien pour y mettre son trophée.")
                : n == 1 ? std::string("Ta vitrine expose le trophée d'un gardien vaincu.")
                         : std::format("Ta vitrine expose les trophées de {} gardiens vaincus.", n), true);
        return true;
    }
    if (m->usage == Usage::Lit) {
        // Asleep: she comes back here until she gets up (or puts the bed away); the balises change nothing to it.
        etat.dort = !etat.dort;
        partie_.marquer();
        w.playSound("sounds/ui_confirm.wav", 0.6f, etat.dort ? 0.7f : 1.0f);
        dire(w, !etat.dort ? "Tu reviendras à ta dernière balise."
                : partie_.etat.camp ? "Tu reviendras ici, à ta base, une fois ta balise portable utilisée."
                                    : "Tu reviendras ici, à ta base, tant que tu ne te lèves pas de ton lit.", true);
        return true;
    }
    return false;
}

std::optional<Vec2> Base::reveil() const {
    if (!etat.dort || !placee_) return std::nullopt;
    for (const Pose& p : etat.meubles)
        if (const Meuble* m = meuble(p.id); m && m->usage == Usage::Lit) {
            const Rect at = rect(p);
            return Vec2{at.center().x, at.bottom()};
        }
    return std::nullopt;
}

}  // namespace cosmic::outremonde
