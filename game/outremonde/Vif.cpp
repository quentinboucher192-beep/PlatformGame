#include "game/outremonde/Vif.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyMechanics.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"
#include "game/outremonde/Partie.h"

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

// The order of the enum.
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
};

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

Json Vif::toJson() const {
    Json owned = Json::array();
    for (int i = 1; i < static_cast<int>(Armure::Count); ++i)
        if (possede(static_cast<Armure>(i))) owned.push_back(kArmures[i].id);
    for (const std::string& id : inconnues) owned.push_back(id);
    return Json{{"points", points}, {"depenses", depenses}, {"armures", std::move(owned)}, {"portee", armureInfo(portee).id},
                {"verses", verses}, {"entieres", entieres}, {"mini_brisee", miniBrisee}, {"especes", especes},
                {"repos", repos}, {"payes", payes}, {"dits", dits}};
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
    const Color eclats = vif.portee == Armure::Ramure ? Color{206, 176, 128, 255} : Color{196, 74, 84, 255};
    w.playSound("sounds/shell_shatter.wav", at, 0.8f);
    w.particles().emit("shield_shatter", at, 1.0f, {}, &eclats);
    // Its effect, once a blow whatever it broke.
    switch (vif.portee) {
        case Armure::Ramure:
            souffleOu_ = at;
            souffle_ = true;  // at the end of the step: the blow falls inside a creature's step, which sets its speed again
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
        default: break;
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

// ----------------------------------------------------------------------------------------------------------- the orders

const CheckpointEntity* Partie::balisePres(const GameWorld& w) const {
    // shortcut: every entity of the world is read (a few times an image while the panel is open), to index past a few
    // thousand objects.
    for (const auto& e : w.entities())
        if (const auto* cp = dynamic_cast<const CheckpointEntity*>(e.get()); cp && cp->activated() && cp->box.expanded(kPresBalise).intersects(w.player().box))
            return cp;
    return nullptr;
}

bool Partie::presBalise(const GameWorld& w) const { return balisePres(w) != nullptr; }

int Partie::prixVif(Commande k) const {
    switch (k.ordre) {
        case Ordre::VifForger: return vif.plaques() == 0 ? kPrixPremiere : kPrixArmure;
        case Ordre::VifVerser: return 1;
        case Ordre::VifReparer: return kPrixReparer;
        default: return 0;
    }
}

std::string Partie::refusVif(const GameWorld& w, Commande k) const {
    if (!presBalise(w)) return "Approche-toi d'une balise allumée pour toucher à ton armure.";
    const Armure a = static_cast<Armure>(k.a);
    switch (k.ordre) {
        case Ordre::VifForger:
            if (vif.possede(a)) return "Cette armure est déjà à toi.";
            break;
        case Ordre::VifPorter:
            if (!vif.possede(a)) return "Tu n'as pas encore cette armure.";
            if (vif.portee == a) return "Tu portes déjà cette armure.";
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
    if ((k.ordre == Ordre::VifForger || k.ordre == Ordre::VifPorter) && (a == Armure::Aucune || a >= Armure::Count)) return;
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
            }
            vif.portee = a;
            marque_ = 0;
            marqueReste_ = coups_ = 0;
            if (k.ordre == Ordre::VifForger) repondre(w, std::format("Armure forgée et portée : {}.", armureInfo(a).nom));
            else repondre(w, std::format("Armure portée : {}.", armureInfo(a).nom));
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
