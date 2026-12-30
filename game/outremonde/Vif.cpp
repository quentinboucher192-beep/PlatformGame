#include "game/outremonde/Vif.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <format>
#include <utility>

#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyMechanics.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"
#include "game/outremonde/Partie.h"
#include "engine/core/DetMath.h"
#include "game/gameplay/Projectile.h"

namespace cosmic::outremonde {

namespace {

constexpr int kVersesMax = kPrixPlaque2 + kPrixPlaque3;
constexpr int64_t kSeuils[] = {0, 200, 500, 900, 1400};  // the first four vifs cost less, then the price never moves
constexpr int kDebut = 4;
constexpr int64_t kPrixVif = 600;
constexpr int kValeurMax = 1'000'000;
constexpr size_t kEspecesMax = 256;
constexpr size_t kPayesMax = 16384;
constexpr size_t kIdMax = 64;
constexpr size_t kInconnuesMax = 16, kInconnueMax = 32;
constexpr Color kRose{232, 176, 200, 255};

// The order of the enum. 2.244: one a region, each with its plan in a detour of it and 6 of its materials.
const ArmureInfo kArmures[static_cast<int>(Armure::Count)] = {
    {"", "", "", "", "", 0},
    {"ramure", "La Ramure",
     "Quand une plaque se brise, un souffle repousse les créatures à 3 tuiles et les arrête un court instant. Sans effet sur les gardiens ni les "
     "créatures fixes.",
     "sprites/objects/outremonde_armure_ramure.png", "sprites/objects/outremonde_armure_ramure.json", 3},
    {"rancune", "La Rancune",
     "Quand une plaque se brise, la créature qui a frappé est marquée 8 s (une seule à la fois, la dernière) : bats-la, et la plaque revient. "
     "Gardien : 8 coups pendant ces 8 s, une fois toutes les 20 s. Jamais une créature appelée.",
     "sprites/objects/outremonde_armure_rancune.png", "sprites/objects/outremonde_armure_rancune.json", 4},
    {"eclaircie", "L'Éclaircie",
     "Quand une plaque se brise, un éclair frappe la créature qui t'a touchée : 2 dégâts, même à un gardien. Sans effet sur un coup sans auteur.",
     "sprites/objects/outremonde_armure_eclaircie.png", "sprites/objects/outremonde_armure_eclaircie.json", 5, "nuages", "plan_eclaircie", "perle", 6},
    {"croute", "La Croûte de sable",
     "Quand une plaque se brise, la créature qui t'a frappée s'enlise 3 s : elle ne bouge plus et n'attaque plus. Sans effet sur les gardiens, ni sur un coup sans auteur.",
     "sprites/objects/outremonde_armure_croute.png", "sprites/objects/outremonde_armure_croute.json", 6, "sables", "plan_croute", "verre", 6},
    {"tison", "Le Tison",
     "Quand une plaque se brise, une flaque de métal brûlant reste 4 s à tes pieds : 1 dégât par seconde à chaque créature qui s'y tient.",
     "sprites/objects/outremonde_armure_tison.png", "sprites/objects/outremonde_armure_tison.json", 7, "forge", "plan_tison", "ferraille", 6},
    {"chaudronne", "La Chaudronne",
     "Quand une plaque se brise, un nuage de vapeur te cache 3 s : les créatures te perdent de vue. Les gardiens te voient toujours.",
     "sprites/objects/outremonde_armure_chaudronne.png", "sprites/objects/outremonde_armure_chaudronne.json", 8, "conduits", "plan_chaudronne", "ferraille", 6},
    {"conque", "La Conque",
     "Quand une plaque se brise, un chant d'eau ralentit de moitié pendant 3 s les créatures à 5 tuiles, et les tirs en vol autour de toi. Un gardien ne ralentit pas, ses tirs si.",
     "sprites/objects/outremonde_armure_conque.png", "sprites/objects/outremonde_armure_conque.json", 9, "lacs", "plan_conque", "bois", 6},
    {"ressort", "Le Grand Ressort",
     "Quand une plaque se brise, tu reprends 75 d'énergie d'un coup.",
     "sprites/objects/outremonde_armure_ressort.png", "sprites/objects/outremonde_armure_ressort.json", 10, "cite", "plan_ressort", "cristal", 6},
    {"corolle", "La Corolle",
     "Quand une plaque se brise, 3 pétales filent vers les créatures les plus proches, à 8 tuiles au plus : 1 dégât chacun.",
     "sprites/objects/outremonde_armure_corolle.png", "sprites/objects/outremonde_armure_corolle.json", 11, "jardins", "plan_corolle", "soie", 6},
    {"halo", "Le Halo",
     "Quand une plaque se brise, ses éclats tournent 5 s autour de toi : 1 dégât à chaque créature touchée, une fois par seconde.",
     "sprites/objects/outremonde_armure_halo.png", "sprites/objects/outremonde_armure_halo.json", 12, "archipel", "plan_halo", "pierre", 6},
    {"proue", "La Figure de proue",
     "Quand une plaque se brise, un reflet de toi reste sur place 4 s : les créatures s'en prennent à lui.",
     "sprites/objects/outremonde_armure_proue.png", "sprites/objects/outremonde_armure_proue.json", 13, "ciel", "plan_proue", "ferraille", 6},
    {"facette", "La Facette",
     "Quand une plaque se brise, pendant 4 s, les tirs des créatures qui te touchent repartent vers leur tireur sans te blesser.",
     "sprites/objects/outremonde_armure_facette.png", "sprites/objects/outremonde_armure_facette.json", 14, "cristal", "plan_facette", "cristal", 6},
    {"unisson", "L'Unisson",
     "Porte à la fois l'effet de deux autres armures que tu possèdes : quand tu la portes, choisis-les ici avec « Lier ».",
     "sprites/objects/outremonde_armure_unisson.png", "sprites/objects/outremonde_armure_unisson.json", 15, "coeur", "plan_unisson", "*", 2},
    {"veilleuse", "La Veilleuse",
     "Quand une plaque se brise, une lumière blanche emplit la salle : les créatures qui s'y trouvent restent éblouies 2 s. Sans effet sur les gardiens.",
     "sprites/objects/outremonde_armure_veilleuse.png", "sprites/objects/outremonde_armure_veilleuse.json", 16, "galeries", "plan_veilleuse", "soie", 6},
};

/// The colour of its shards (the drawing's own: tools/assetgen/outremonde_armures_regions.py).
Color teinteArmure(Armure a) {
    switch (a) {
        case Armure::Ramure: return {206, 176, 128, 255};
        case Armure::Rancune: return {196, 74, 84, 255};
        case Armure::Eclaircie: return {236, 244, 255, 255};
        case Armure::Croute: return {222, 176, 104, 255};
        case Armure::Tison: return {255, 128, 48, 255};
        case Armure::Chaudronne: return {176, 196, 206, 255};
        case Armure::Conque: return {120, 200, 220, 255};
        case Armure::Ressort: return {222, 186, 92, 255};
        case Armure::Corolle: return {255, 150, 196, 255};
        case Armure::Halo: return {226, 222, 200, 255};
        case Armure::Proue: return {176, 128, 84, 255};
        case Armure::Facette: return {170, 140, 255, 255};
        case Armure::Unisson: return {255, 120, 150, 255};
        case Armure::Veilleuse: return {255, 232, 160, 255};
        default: return {196, 74, 84, 255};
    }
}

uint16_t bit(Armure a) { return static_cast<uint16_t>(1u << static_cast<int>(a)); }
bool bonId(const std::string& s) { return !s.empty() && s.size() <= kIdMax; }
int valeur(const EnemyDefinition& d) { return std::clamp(d.scoreValue, 0, kValeurMax); }

}  // namespace

const ArmureInfo& armureInfo(Armure a) { return kArmures[a < Armure::Count ? static_cast<int>(a) : 0]; }

Armure armureDe(const std::string& id) {
    for (int i = 1; i < static_cast<int>(Armure::Count); ++i)
        if (id == kArmures[i].id) return static_cast<Armure>(i);
    return Armure::Count;
}

Armure armureDuPlan(const std::string& objet) {
    for (int i = 1; i < static_cast<int>(Armure::Count); ++i)
        if (*kArmures[i].plan && objet == kArmures[i].plan) return static_cast<Armure>(i);
    return Armure::Count;
}

std::vector<std::pair<std::string, int>> materiaux(Armure a) {
    std::vector<std::pair<std::string, int>> out;
    const ArmureInfo& info = armureInfo(a);
    if (std::string(info.materiau) != "*") {
        if (*info.materiau) out.emplace_back(info.materiau, info.combien);
        return out;
    }
    for (int i = 1; i < static_cast<int>(Armure::Count); ++i) {  // each material once, in the order of the armours
        const std::string m = kArmures[i].materiau;
        if (m.empty() || m == "*" || std::any_of(out.begin(), out.end(), [&](const auto& p) { return p.first == m; })) continue;
        out.emplace_back(m, info.combien);
    }
    return out;
}

int gagnes(int64_t points) {
    if (points >= kSeuils[kDebut]) return kDebut + static_cast<int>((std::min(points, kPointsMax) - kSeuils[kDebut]) / kPrixVif);
    int n = 0;
    while (n < kDebut && points >= kSeuils[n + 1]) ++n;
    return n;
}

int64_t seuil(int vifs) { return vifs <= kDebut ? kSeuils[std::max(0, vifs)] : kSeuils[kDebut] + kPrixVif * (vifs - kDebut); }

int Vif::reserve() const { return std::clamp(gagnes(points) - depenses, 0, kReserveMax); }

int Vif::plaques() const { return armures == 0 && inconnues.empty() ? 0 : 1 + (verses >= kPrixPlaque2 ? 1 : 0) + (verses >= kVersesMax ? 1 : 0); }

int Vif::disponibles(bool mini) const { return mini ? (entieres > 0 && !miniBrisee ? 1 : 0) : entieres; }

bool Vif::possede(Armure a) const { return a > Armure::Aucune && a < Armure::Count && (armures & bit(a)) != 0; }

bool Vif::connait(Armure a) const {
    if (a <= Armure::Aucune || a >= Armure::Count) return false;
    return !*armureInfo(a).plan || (plans & bit(a)) != 0;
}

std::vector<Armure> Vif::effets() const {
    if (portee != Armure::Unisson) return {portee};
    return liens;
}

Json Vif::toJson() const {
    Json owned = Json::array();
    for (int i = 1; i < static_cast<int>(Armure::Count); ++i)
        if (possede(static_cast<Armure>(i))) owned.push_back(kArmures[i].id);
    for (const std::string& id : inconnues) owned.push_back(id);
    Json j{{"points", points}, {"depenses", depenses}, {"armures", std::move(owned)}, {"portee", armureInfo(portee).id},
           {"verses", verses}, {"entieres", entieres}, {"mini_brisee", miniBrisee}, {"especes", especes},
           {"repos", repos}, {"payes", payes}, {"dits", dits}};
    // 2.244: written only once there is something to write (an older save reads the same)
    if (plans != 0) {
        Json appris = Json::array();
        for (int i = 1; i < static_cast<int>(Armure::Count); ++i)
            if (plans & bit(static_cast<Armure>(i))) appris.push_back(kArmures[i].id);
        j["plans"] = std::move(appris);
    }
    if (!liens.empty()) {
        Json l = Json::array();
        for (Armure a : liens) l.push_back(armureInfo(a).id);
        j["liens"] = std::move(l);
    }
    return j;
}

Vif Vif::fromJson(const Json& j) {
    Vif v;
    if (!j.is_object()) return v;
    auto whole = [&](const char* key, int64_t def, int64_t lo, int64_t hi) {
        const Json n = jfield(j, key);
        return n.is_number_integer() ? std::clamp<int64_t>(n.get<int64_t>(), lo, hi) : def;
    };
    // In this order: each bound comes from the fields read before it.
    v.points = whole("points", 0, 0, kPointsMax);
    if (const Json a = jfield(j, "armures"); a.is_array())
        for (const Json& id : a) {
            if (!id.is_string()) continue;
            const std::string nom = id.get<std::string>();
            if (const Armure k = armureDe(nom); k != Armure::Count) v.armures = static_cast<uint16_t>(v.armures | bit(k));
            else if (!nom.empty() && nom.size() <= kInconnueMax && v.inconnues.size() < kInconnuesMax) v.inconnues.insert(nom);
        }
    v.depenses = static_cast<int>(whole("depenses", 0, 0, gagnes(v.points)));
    v.points = std::min(v.points, seuil(v.depenses + kReserveMax));
    v.portee = armureDe(jstr(j, "portee"));
    if (!v.possede(v.portee)) {
        v.portee = Armure::Aucune;
        for (int i = 1; i < static_cast<int>(Armure::Count) && v.portee == Armure::Aucune; ++i)
            if (v.possede(static_cast<Armure>(i))) v.portee = static_cast<Armure>(i);
    }
    if (const Json a = jfield(j, "plans"); a.is_array())
        for (const Json& id : a)
            if (id.is_string())
                if (const Armure k = armureDe(id.get<std::string>()); k != Armure::Count && *armureInfo(k).plan) v.plans = static_cast<uint16_t>(v.plans | bit(k));
    if (const Json a = jfield(j, "liens"); a.is_array())
        for (const Json& id : a) {
            if (!id.is_string() || v.liens.size() >= static_cast<size_t>(kLiensMax)) continue;
            const Armure k = armureDe(id.get<std::string>());
            if (k != Armure::Count && k != Armure::Unisson && v.possede(k) && std::find(v.liens.begin(), v.liens.end(), k) == v.liens.end()) v.liens.push_back(k);
        }
    v.verses = v.plaques() > 0 ? static_cast<int>(whole("verses", 0, 0, kVersesMax)) : 0;
    v.entieres = static_cast<int>(whole("entieres", v.plaques(), 0, v.plaques()));
    v.miniBrisee = jget<bool>(j, "mini_brisee", false) && v.entieres < v.plaques();
    if (const Json list = jfield(j, "especes"); list.is_object())
        for (auto it = list.begin(); it != list.end() && v.especes.size() < kEspecesMax; ++it) {
            if (!bonId(it.key())) continue;
            const int64_t u = it.value().is_number_integer() ? it.value().get<int64_t>() : kUsureMax;
            v.especes[it.key()] = static_cast<int>(std::clamp<int64_t>(u, 0, kUsureMax));
        }
    v.repos = static_cast<int>(whole("repos", 0, 0, kReposPas - 1));
    v.dits = static_cast<int>(whole("dits", 0, 0, 7));
    if (const Json list = jfield(j, "payes"); list.is_array())
        for (const Json& id : list) {
            if (v.payes.size() >= kPayesMax) break;
            if (id.is_string() && bonId(id.get<std::string>())) v.payes.insert(id.get<std::string>());
        }
    return v;
}

// ---------------------------------------------------------------------------------------------------------- the points

void Partie::garderAvis(const std::string& text) {
    if (avisGardes_.size() < 3) avisGardes_.push_back(text);
}

void Partie::avisGardeMontre() {
    if (!avisGardes_.empty()) avisGardes_.erase(avisGardes_.begin());
}

void Partie::gagnerPoints(GameWorld& w, int n, int tarif, const Vec2* ou) {
    const int before = vif.reserve();
    const int64_t total = std::min({vif.points + std::max(0, n), seuil(vif.depenses + kReserveMax), kPointsMax});
    const int recu = static_cast<int>(total - vif.points);  // nothing more counts once the reserve is full
    if (recu <= 0) return;
    vif.points = total;
    modifie_ = true;
    vue_.gain = recu;
    vue_.tarif = tarif;
    vue_.gainA = w.time();
    vue_.gainLieu = ou != nullptr;
    if (ou) vue_.gainOu = *ou;
    w.playSound("sounds/score_tick.wav", 0.35f);
    if (vif.reserve() > before) {
        vue_.vifA = w.time();
        w.playSound("sounds/medal.wav", 0.6f);
        w.particles().emit("star_motes", w.player().center(), 1.0f, {}, &kRose);
    }
    if (vif.reserve() >= kReserveMax && !(vif.dits & 2)) {
        vif.dits |= 2;
        garderAvis("Réserve pleine : dépense un vif pour en gagner d'autres.");
    }
    if (vif.plaques() == 0 && vif.reserve() >= kPrixPremiere && !(vif.dits & 4)) {
        vif.dits |= 4;
        garderAvis("Tu as assez de vifs pour une armure : près d'une balise, ouvre la pause, onglet « Sac ».");
    }
}

void Partie::reposer() {
    // The two weariest, chosen before either rests; equally weary: the first by name (the order of the map).
    std::pair<const std::string, int>*first = nullptr, *second = nullptr;
    for (auto& e : vif.especes) {
        if (e.second <= 0) continue;
        if (!first || e.second > first->second) {
            second = first;
            first = &e;
        } else if (!second || e.second > second->second) {
            second = &e;
        }
    }
    for (auto* e : {first, second})
        if (e) {
            --e->second;
            modifie_ = true;
        }
}

void Partie::victime(GameWorld& w, const Enemy& e) {
    const bool battue = !e.vanishing && !e.noRewards;  // not gone with its master, tamed, nor blown up by itself
    if (marque_ != 0 && e.uid() == marque_) {
        marque_ = 0;
        marqueReste_ = coups_ = 0;
        if (battue) rendrePlaque(w);
    }
    if (!battue || e.summonedBy != 0 || e.objectId().empty()) return;
    const EnemyDefinition& def = e.def();
    const Vec2 at = e.center();
    if (def.isBoss) {
        // A guardian of a den: its fall counts for the hearts' cap at once (plafondCoeurs), in the simulation.
        for (Antre& a : antres_)
            if (std::find(a.gardiens.begin(), a.gardiens.end(), e.objectId()) != a.gardiens.end() && a.tombes.insert(e.objectId()).second &&
                a.tombes.size() == a.gardiens.size() && plafondCoeurs() > kCoeursMax)
                dire(w, std::format("Gardien vaincu : tu peux maintenant porter {} cœurs.", plafondCoeurs()), 4.0f);
        // Once for each guardian placed, wherever Nova stands; noted even when the reserve is full.
        if (!vif.payes.insert(e.objectId()).second) return;
        modifie_ = true;
        gagnerPoints(w, valeur(def), 0, &at);
        return;
    }
    const int ici = salle_ >= 0 ? salle_ : salles_.roomAt(w.player().center());
    if (ici < 0) return;
    const std::vector<Rect> rooms = salles_.around(ici, 1);
    if (std::none_of(rooms.begin(), rooms.end(), [&](const Rect& r) { return r.contains(at); })) return;

    const auto [it, neuve] = vif.especes.try_emplace(def.id, 0);
    const int usure = it->second;
    const int tarif = usure < 3 ? 0 : usure < kUsureMax ? 1 : 2;
    const int n = tarif == 0 ? valeur(def) : tarif == 1 ? std::max(1, valeur(def) / 2) : 1;
    if (usure < kUsureMax) {
        it->second = usure + 1;
        modifie_ = true;
    }
    if (tarif != 0 && !(vif.dits & 1)) {
        vif.dits |= 1;
        modifie_ = true;
        garderAvis("Cette espèce est lasse : elle rapporte moins. Explore des salles neuves pour la reposer.");
    }
    gagnerPoints(w, n + (neuve ? kPointsEspece : 0), tarif, &at);
}

void Partie::reprendreVif(GameWorld& w, const LevelData& bati, const std::set<std::string>& visitees, const std::set<std::string>& pris) {
    int64_t n = 0;
    for (const Room& r : salles_.rooms)
        if (r.kind != "seuil" && visitees.contains(r.id) && vif.payes.insert(r.id).second) {
            n += kPointsSalle;
            modifie_ = true;
        }
    // The level as built: the one played has lost its beaten guardians (outremonde::apply).
    for (const LevelObject& o : bati.objects) {
        if (o.type != "enemy" || !o.prop<bool>("boss", false) || !pris.contains(o.id) || vif.payes.contains(o.id)) continue;
        const EnemyDefinition* d = w.enemyDefinition(o.propStr("enemy"));
        if (!d) continue;  // not noted: paid the day this species is known again
        vif.payes.insert(o.id);
        n += valeur(*d);
        modifie_ = true;
    }
    if (n <= 0) return;
    const int before = gagnes(vif.points);
    gagnerPoints(w, static_cast<int>(std::min(n, kPointsMax)), 0, nullptr);
    if (const int recus = gagnes(vif.points) - before; recus > 0) dire(w, std::format("Ce que tu as déjà exploré compte : vifs reçus, {}.", recus), 5.0f);
}

// ------------------------------------------------------------------------------------------------------------ the visit

void Partie::demarrerVif(GameWorld& w) {
    salle_ = salles_.roomAt(w.player().center());
    depuisSeuil_ = salle_ >= 0 && salles_.rooms[static_cast<size_t>(salle_)].kind == "seuil";
    baliseVue_ = w.checkpointId();
    souffle_ = false;
    attente_.clear();
    frappeur_ = 0;
    durables_ = {};
    w.player().voile = w.player().reflet = 0;
    marque_ = 0;
    marqueReste_ = coups_ = gardienRepos_ = 0;
    gestes_.fill(0);
    avisGardes_.clear();
    vue_ = {};
}

void Partie::apresPasVif(GameWorld& w) {
    if (souffle_) {
        souffle_ = false;
        souffler(w);
    }
    // 2.244: the effects of the blow of this step, at its end (as the gust: a creature's step sets its speed again), then
    // what lasts. In the order of the armours: the same step gives the same world.
    for (const Armure a : std::exchange(attente_, {})) effet(w, a);
    durer(w);
    const Player& p = w.player();
    if (!p.alive()) return;
    // Not modifie_: it would write the whole file at every step. The count goes with the next write.
    if (++vif.repos >= kReposPas) {
        vif.repos = 0;
        reposer();
    }
    // shortcut: every room is read at each step (65 of them), to index when the world holds thousands.
    if (const int s = salles_.roomAt(p.center()); s >= 0) salle_ = s;
    const Room* room = salle_ >= 0 ? &salles_.rooms[static_cast<size_t>(salle_)] : nullptr;
    const bool seuilIci = room && room->kind == "seuil";
    if (room && !seuilIci && vif.payes.insert(room->id).second) {
        modifie_ = true;
        gagnerPoints(w, kPointsSalle, 0, nullptr);
        reposer();
    }
    // A balise lit during this visit (each once: CheckpointEntity::activate); the one she came back to repairs nothing.
    if (w.checkpointId() != baliseVue_) {
        baliseVue_ = w.checkpointId();
        noterBalise(baliseVue_);  // touched: the last one she stood at (docs/OUTREMONDE_VOYAGE.md)
        if (!(depuisSeuil_ && seuilIci) && vif.entieres < vif.plaques()) {
            vif.entieres = vif.plaques();
            vif.miniBrisee = false;
            modifie_ = true;
            vue_.retourA = w.time();
            w.playSound("sounds/shield_up.wav", p.center(), 0.7f);
            w.particles().emit("reform", p.center(), 1.0f);
            dire(w, "Balise : tes plaques sont réparées.");
        }
    }
    if (marqueReste_ > 0 && --marqueReste_ == 0) marque_ = 0;
    if (gardienRepos_ > 0) --gardienRepos_;
}

// ------------------------------------------------------------------------------------------------------------ the blows

int Partie::plaquesVisibles(const GameWorld& w) const { return vif.disponibles(w.player().forme() == Forme::Mini); }

int Partie::prendCoup(GameWorld& w, int degats) {
    const int prises = std::min(degats, plaquesVisibles(w));
    if (prises <= 0) return degats;
    const Vec2 at = w.player().center();
    const bool mini = w.player().forme() == Forme::Mini;
    vif.entieres -= prises;
    if (mini) vif.miniBrisee = true;
    modifie_ = true;
    vue_.bris = prises;
    vue_.brisMini = mini;
    vue_.brisA = w.time();
    vue_.brisOu = at;
    const Color eclats = teinteArmure(vif.portee);
    w.playSound("sounds/shell_shatter.wav", at, 0.8f);
    w.particles().emit("shield_shatter", at, 1.0f, {}, &eclats);
    // Its effect, once a blow whatever it broke (the Unisson: each of the two it carries).
    souffleOu_ = at;
    frappeur_ = w.hurtEnemyUid();
    for (const Armure effet : vif.effets()) switch (effet) {
        case Armure::Ramure:
            souffle_ = true;  // at the end of the step: the blow falls inside a creature's step, which sets its speed again
            break;
        case Armure::Aucune:
        case Armure::Unisson:
        case Armure::Count: break;
        default:
            if (std::find(attente_.begin(), attente_.end(), effet) == attente_.end()) attente_.push_back(effet);
            break;
        case Armure::Rancune: {
            const uint32_t uid = w.hurtEnemyUid();
            const Enemy* e = uid != 0 ? w.findEnemy(uid) : nullptr;
            if (!e || !e->alive() || e->summonedBy != 0 || (e->def().isBoss && gardienRepos_ > 0)) break;
            if (uid != marque_) {  // the one already marked: its mark goes on, the gestures counted are kept
                coups_ = 0;
                gestes_.fill(0);
            }
            marque_ = uid;
            marqueReste_ = kMarquePas;
            w.playSound("sounds/enemy_alert.wav", e->center(), 0.6f);
            w.particles().emit("rune_burst", e->center(), 1.0f);
            break;
        }
    }
    return degats - prises;
}

void Partie::coupPorte(GameWorld& w, const Enemy& e) {
    if (marque_ == 0 || e.uid() != marque_ || !e.def().isBoss) return;
    // One gesture counts once, however often it touches and whatever lands between (a shot in flight, the blade).
    const uint32_t geste = w.attackTag();
    const auto end = gestes_.begin() + coups_;
    if (geste != 0 && std::find(gestes_.begin(), end, geste) != end) return;
    gestes_[static_cast<size_t>(coups_)] = geste;
    if (++coups_ < kGardienCoups) return;
    marque_ = 0;
    marqueReste_ = coups_ = 0;
    gardienRepos_ = kGardienReposPas;
    rendrePlaque(w);
}

void Partie::rendrePlaque(GameWorld& w) {
    if (vif.entieres >= vif.plaques()) return;  // repaired meanwhile
    ++vif.entieres;
    vif.miniBrisee = false;
    modifie_ = true;
    vue_.retourA = w.time();
    w.playSound("sounds/shield_up.wav", w.player().center(), 0.7f);
    w.particles().emit("reform", w.player().center(), 1.0f);
    dire(w, "Ta plaque revient.");
}

void Partie::souffler(GameWorld& w) {
    const Player& p = w.player();
    const Vec2 from = souffleOu_;
    w.playSound("sounds/impulse.wav", from, 0.8f);
    for (int i = 0; i < 8; ++i) w.particles().emit("leaves_swirl", from, 1.0f, Vec2::fromAngle(static_cast<float>(i) * kPi / 4.0f));
    for (auto& it : w.enemies()) {
        Enemy& e = *it;
        if (!e.alive() || e.dormant() || e.intangible()) continue;
        // Guardians and rooted creatures: neither pushed nor stopped (stun refuses nobody).
        if (e.def().isBoss || e.def().knockbackResist >= 1.0f) continue;
        const Vec2 d = e.center() - from;
        const float dist = d.length();
        if (dist >= kSouffle) continue;
        const float cote = d.x != 0.0f ? signf(d.x) : (p.facing < 0.0f ? -1.0f : 1.0f);
        w.hazards().endChannel(w, e.uid());  // stun drops the attack, not the wind or the pull it laid
        // stun first, the speed next: the only push that holds, the AI sets its speed again when not stunned. Each speed
        // is the one its brake (EnemyMechanics::takeOver) stops where the gust ends, a tile farther at least.
        if (e.def().flying) {
            const Vec2 dir = dist > 0.001f ? d / dist : Vec2{cote, 0.0f};
            EnemyMechanics::stun(e, w, 0.5f);
            e.vel = dir * (5.45f * std::max(16.0f, kSouffle - dist));
        } else {
            const float v = std::sqrt(1400.0f * std::max(16.0f, kSouffle - std::abs(d.x)));
            EnemyMechanics::stun(e, w, v / 700.0f);
            e.vel.x = cote * v;
        }
    }
}

// ---------------------------------------------------------------------------------------------------------- the effects
// 2.244 (simulation 52): the armours of the regions. A creature « ordinaire »: alive, awake, touchable, not a guardian.

namespace {
bool ordinaire(const Enemy& e) { return e.alive() && !e.dormant() && !e.intangible() && !e.def().isBoss; }
bool touchable(const Enemy& e) { return e.alive() && !e.dormant() && !e.intangible(); }
}  // namespace

void Partie::blesser(GameWorld& w, Enemy& e, Vec2 from) {
    DamageInfo d;
    d.amount = 1.0f;
    d.type = DamageType::Impulse;
    d.source = from;
    d.knockback = 60.0f;
    d.fromPlayer = true;
    e.takeDamage(w, d);
}

void Partie::effet(GameWorld& w, Armure a) {
    Player& p = w.player();
    const Vec2 at = souffleOu_;
    const Color teinte = teinteArmure(a);
    switch (a) {
        case Armure::Eclaircie: {
            Enemy* e = frappeur_ != 0 ? w.findEnemy(frappeur_) : nullptr;
            if (!e || !touchable(*e)) break;
            DamageInfo d;
            d.amount = kEclairDegats;
            d.type = DamageType::Impulse;
            d.source = e->center() - Vec2{0.0f, 32.0f};
            d.knockback = 80.0f;
            d.fromPlayer = true;
            durables_.eclair = 30;  // a quarter of a second, for the eyes
            durables_.eclairOu = e->center();
            e->takeDamage(w, d);
            w.flash(Color{220, 230, 255, 90}, 0.12f);
            w.playSound("sounds/laser_fire.wav", durables_.eclairOu, 0.7f, 0.8f);
            break;
        }
        case Armure::Veilleuse: {
            // The whole room she stands in (or what is near her outside every room): every ordinary creature dazzled.
            const Rect salle = salle_ >= 0 ? salles_.rooms[static_cast<size_t>(salle_)].rect
                                           : Rect::fromCenter(at, {2.0f * kEclaircieRayon, 2.0f * kEclaircieRayon});
            w.flash(Color{255, 255, 255, 170}, 0.25f);
            w.playSound("sounds/story_glow.wav", at, 0.8f);
            vue_.eclairA = w.time();
            for (auto& it : w.enemies())
                if (ordinaire(*it) && salle.contains(it->center())) EnemyMechanics::stun(*it, w, kEclaircieTemps / 120.0f);
            break;
        }
        case Armure::Croute: {
            Enemy* e = frappeur_ != 0 ? w.findEnemy(frappeur_) : nullptr;
            if (!e || !ordinaire(*e)) break;
            EnemyMechanics::stun(*e, w, kCrouteTemps / 120.0f);
            durables_.croute = kCrouteTemps;
            durables_.enlisee = e->uid();
            e->vel = {0.0f, std::max(0.0f, e->vel.y)};
            w.particles().emit("sand_drift", e->box.bottomCenter(), 1.2f, {}, &teinte);
            w.playSound("sounds/land.wav", e->center(), 0.6f, 0.7f);
            break;
        }
        case Armure::Tison: {
            // At her feet, on the ground she stood on (in the air: where she is).
            const float sol = p.grounded() ? p.box.bottom() : at.y + 8.0f;
            durables_.flaque = {at.x - kTisonLarge * 0.5f, sol - 16.0f, kTisonLarge, 16.0f};
            durables_.tison = kTisonTemps;
            w.playSound("sounds/lava_bubble.wav", at, 0.7f);
            break;
        }
        case Armure::Chaudronne:
            p.voile = kVoileTemps;
            w.particles().emit("steam_burst", at, 1.6f, {}, &teinte);
            w.playSound("sounds/story_steam.wav", at, 0.7f);
            break;
        case Armure::Conque:
            durables_.conque = kConqueTemps;
            durables_.conqueOu = at;
            for (auto& it : w.enemies())
                if (ordinaire(*it) && distance(it->center(), at) < kConqueRayon) it->slowDown(kConqueTemps / 120.0f);
            for (Projectile& q : w.projectiles())
                if (!q.fromPlayer && distance(q.pos, at) < kConqueRayon) {
                    q.vel = q.vel * 0.5f;
                    q.st.speed *= 0.5f;
                }
            w.playSound("sounds/story_bubbles.wav", at, 0.7f);
            break;
        case Armure::Ressort:
            p.addEnergy(kRessortEnergie);
            w.particles().emit("energy_gain", p.center(), 1.0f, {}, &teinte);
            w.playSound("sounds/power_unlock.wav", at, 0.5f, 1.4f);
            break;
        case Armure::Corolle: {
            // The nearest ones, each its petal (by distance, then by uid: the same world draws the same).
            std::vector<std::pair<float, const Enemy*>> pres;
            for (const auto& it : w.enemies())
                if (touchable(*it))
                    if (const float d = distance(it->center(), at); d < kCorolleRayon) pres.emplace_back(d, it.get());
            std::sort(pres.begin(), pres.end(), [](const auto& x, const auto& y) { return x.first != y.first ? x.first < y.first : x.second->uid() < y.second->uid(); });
            for (size_t i = 0; i < pres.size() && i < static_cast<size_t>(kCorollePetales); ++i) durables_.petales.push_back({at, pres[i].second->uid()});
            w.playSound("sounds/root_burst.wav", at, 0.6f);
            break;
        }
        case Armure::Halo:
            durables_.halo = kHaloTemps;
            w.playSound("sounds/shield_up.wav", at, 0.5f, 1.3f);
            break;
        case Armure::Proue:
            w.setDecoy(at, kProueTemps / 120.0f, p.facing);
            w.playSound("sounds/decoy_spawn.wav", at, 0.7f);
            break;
        case Armure::Facette:
            p.reflet = kFacetteTemps;
            w.particles().emit("parry_flash", p.center(), 1.0f);
            w.playSound("sounds/shield_block.wav", at, 0.6f, 1.6f);
            break;
        default: break;
    }
}

void Partie::durer(GameWorld& w) {
    Player& p = w.player();
    Durables& d = durables_;
    ++d.pas;
    if (p.voile > 0) --p.voile;
    if (p.reflet > 0) --p.reflet;
    if (d.conque > 0) --d.conque;
    if (d.croute > 0) --d.croute;
    if (d.eclair > 0) --d.eclair;
    auto uneFois = [&](const Enemy& e) {  // once a second each
        const auto it = d.touches.find(e.uid());
        if (it != d.touches.end() && d.pas - it->second < 120) return false;
        d.touches[e.uid()] = d.pas;
        return true;
    };
    if (d.tison > 0) {
        --d.tison;
        for (auto& it : w.enemies())
            if (touchable(*it) && it->box.intersects(d.flaque) && uneFois(*it)) blesser(w, *it, d.flaque.center());
    }
    if (d.halo > 0) {
        --d.halo;
        const Vec2 c = halo(w);
        const Rect zone = Rect::fromCenter(c, {kHaloTaille, kHaloTaille});
        for (auto& it : w.enemies())
            if (touchable(*it) && it->box.intersects(zone) && uneFois(*it)) blesser(w, *it, c);
    }
    // The petals fly to their creature; one gone first: the petal falls.
    const float pasVol = static_cast<float>(kCorolleVitesse) / 120.0f;
    for (size_t i = 0; i < d.petales.size();) {
        Petale& q = d.petales[i];
        Enemy* e = w.findEnemy(q.cible);
        bool fini = !e || !touchable(*e);
        if (!fini) {
            const Vec2 vers = e->center() - q.pos;
            if (vers.length() <= pasVol + 4.0f) {
                blesser(w, *e, q.pos);
                w.particles().emit("aethra_petals", e->center(), 1.0f);
                fini = true;
            } else {
                q.pos = q.pos + vers.normalized() * pasVol;
            }
        }
        if (fini) d.petales.erase(d.petales.begin() + static_cast<std::ptrdiff_t>(i));
        else ++i;
    }
    if (d.tison == 0 && d.halo == 0 && !d.touches.empty()) d.touches.clear();
}

Vec2 Partie::halo(const GameWorld& w) const {
    // One turn a second around her, from her right.
    const float a = static_cast<float>(kHaloTemps - durables_.halo) * (2.0f * kPi / 120.0f);
    return w.player().center() + Vec2{dmath::cos(a), dmath::sin(a)} * kHaloRayon;
}

// ----------------------------------------------------------------------------------------------------------- the orders

const CheckpointEntity* Partie::balisePres(const GameWorld& w) const {
    // shortcut: every entity of the world is read (a few times an image while the panel is open), to index past a few
    // thousand objects.
    for (const auto& e : w.entities())
        if (const auto* cp = dynamic_cast<const CheckpointEntity*>(e.get()); cp && cp->activated() && cp->box.expanded(kPresBalise).intersects(w.player().box))
            return cp;
    return nullptr;
}

bool Partie::armureMontree(Armure a) const {
    if (a <= Armure::Aucune || a >= Armure::Count) return false;
    const std::string region = armureInfo(a).region;
    if (region.empty() || vif.possede(a) || vif.connait(a)) return true;
    return std::any_of(salles_.rooms.begin(), salles_.rooms.end(), [&](const Room& r) { return r.region == region; });  // a region built
}

std::string Partie::nomRegion(const std::string& id) const {
    for (const Region& r : salles_.regions)
        if (r.id == id && !r.name.empty()) return r.name;
    return id;
}

bool Partie::presBalise(const GameWorld& w) const { return balisePres(w) != nullptr; }

int Partie::prixVif(Commande k) const {
    switch (k.ordre) {
        case Ordre::VifForger:
            if (static_cast<Armure>(k.a) == Armure::Unisson) return kPrixUnisson;
            return vif.plaques() == 0 ? kPrixPremiere : kPrixArmure;
        case Ordre::VifVerser: return 1;
        case Ordre::VifReparer: return kPrixReparer;
        default: return 0;
    }
}

std::string Partie::refusVif(const GameWorld& w, Commande k) const {
    if (!presBalise(w)) return "Approche-toi d'une balise allumée pour toucher à ton armure.";
    const Armure a = static_cast<Armure>(k.a);
    switch (k.ordre) {
        case Ordre::VifForger: {
            if (vif.possede(a)) return "Cette armure est déjà à toi.";
            if (!vif.connait(a)) return "Il te manque son plan : il attend dans un détour de sa région.";
            if (a == Armure::Unisson && std::popcount(static_cast<unsigned>(vif.armures)) < kLiensMax) return "Forge d'abord deux autres armures.";
            std::string manque;
            for (const auto& [id, n] : materiaux(a))
                if (const int il = n - etat.sac.compte(id); il > 0) {
                    const Objet* o = cat_.objet(id);
                    manque += (manque.empty() ? "" : ", ") + std::format("{} : {}", o ? o->name : id, il);
                }
            if (!manque.empty()) return "Il te manque dans le sac : " + manque + ".";
            break;
        }
        case Ordre::VifPorter:
            if (!vif.possede(a)) return "Tu n'as pas encore cette armure.";
            if (vif.portee == a) return "Tu portes déjà cette armure.";
            break;
        case Ordre::VifLier:
            if (vif.portee != Armure::Unisson) return "Porte d'abord l'Unisson.";
            if (a == Armure::Unisson || !vif.possede(a)) return "Tu n'as pas encore cette armure.";
            break;
        case Ordre::VifVerser:
            if (vif.armures == 0) return "Forge d'abord une armure.";
            if (vif.plaques() >= kPlaquesMax) return "Tes trois plaques sont déjà là.";
            break;
        case Ordre::VifReparer:
            if (vif.armures == 0) return "Forge d'abord une armure.";
            if (vif.entieres >= vif.plaques()) return "Tes plaques sont déjà entières.";
            break;
        default: break;
    }
    if (const int manque = prixVif(k) - vif.reserve(); manque > 0) return std::format("Vifs manquants : {}.", manque);
    return {};
}

void Partie::ordreVif(GameWorld& w, Commande k) {
    const Armure a = static_cast<Armure>(k.a);
    if ((k.ordre == Ordre::VifForger || k.ordre == Ordre::VifPorter || k.ordre == Ordre::VifLier) && (a == Armure::Aucune || a >= Armure::Count)) return;
    if (!w.player().alive() || suite_ != Suite::Aucune) return;
    if (const std::string refus = refusVif(w, k); !refus.empty()) {
        repondre(w, refus);
        return;
    }
    const int prix = prixVif(k);
    switch (k.ordre) {
        case Ordre::VifForger:
        case Ordre::VifPorter:
            if (k.ordre == Ordre::VifForger) {
                if (vif.plaques() == 0) vif.entieres = 1;  // the first comes with its plate
                vif.armures = static_cast<uint16_t>(vif.armures | bit(a));
                for (const auto& [id, n] : materiaux(a)) etat.sac.retirer(id, n);  // refusVif counted them in the bag
            }
            if (a == Armure::Unisson && vif.liens.empty())  // the first two owned, until she chooses
                for (int i = 1; i < static_cast<int>(Armure::Count) && vif.liens.size() < static_cast<size_t>(kLiensMax); ++i)
                    if (static_cast<Armure>(i) != Armure::Unisson && vif.possede(static_cast<Armure>(i))) vif.liens.push_back(static_cast<Armure>(i));
            vif.portee = a;
            marque_ = 0;
            marqueReste_ = coups_ = 0;
            if (k.ordre == Ordre::VifForger) repondre(w, std::format("Armure forgée et portée : {}.", armureInfo(a).nom));
            else repondre(w, std::format("Armure portée : {}.", armureInfo(a).nom));
            break;
        case Ordre::VifLier:
            if (const auto it = std::find(vif.liens.begin(), vif.liens.end(), a); it != vif.liens.end()) {
                vif.liens.erase(it);
                repondre(w, std::format("L'Unisson ne porte plus : {}.", armureInfo(a).nom));
            } else {
                if (vif.liens.size() >= static_cast<size_t>(kLiensMax)) vif.liens.erase(vif.liens.begin());  // the oldest one leaves
                vif.liens.push_back(a);
                repondre(w, std::format("L'Unisson porte aussi : {}.", armureInfo(a).nom));
            }
            marque_ = 0;
            marqueReste_ = coups_ = 0;
            break;
        case Ordre::VifVerser:
            ++vif.verses;
            if (vif.verses == kPrixPlaque2 || vif.verses == kVersesMax) {
                ++vif.entieres;
                repondre(w, std::format("Une plaque de plus te suit : {} / 3.", vif.plaques()));
            } else if (vif.verses < kPrixPlaque2) {
                repondre(w, std::format("Un vif versé : {} / {}.", vif.verses, kPrixPlaque2));
            } else {
                repondre(w, std::format("Un vif versé : {} / {}.", vif.verses - kPrixPlaque2, kPrixPlaque3));
            }
            break;
        case Ordre::VifReparer:
            vif.entieres = vif.plaques();
            vif.miniBrisee = false;
            vue_.retourA = w.time();
            w.playSound("sounds/shield_up.wav", w.player().center(), 0.7f);
            w.particles().emit("reform", w.player().center(), 1.0f);
            repondre(w, "Tes plaques sont réparées.");
            break;
        default: return;
    }
    vif.depenses += prix;
    modifie_ = true;
}

}  // namespace cosmic::outremonde
