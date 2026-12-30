// L'Outremonde, voyager de balise en balise (docs/OUTREMONDE_VOYAGE.md): the network of the world as built, what opens a
// region (its den beaten), the order (Ordre::Voyager) and its refusals, the arrival checked again. Nothing here is written
// « unlocked »: every right is read again from what the save keeps. The travel itself is the stone of return's way
// (Suite::Retour: the world of the visit made again from the save), with a balise for arrival.

#include <algorithm>
#include <format>

#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"
#include "game/outremonde/Base.h"
#include "game/outremonde/Partie.h"

namespace cosmic::outremonde {

namespace {
constexpr size_t kBalisesMax = 4096;  // as Save::fromJson reads them
constexpr size_t kReseauMax = 0xFFFF;  // a rank is two bytes of the order, 0xFFFF the Seuil
}  // namespace

std::string annonceCarte(const std::vector<std::string>& regions) {
    std::string noms;
    for (const std::string& r : regions) noms += (noms.empty() ? "" : ", ") + r;
    const std::string outil = std::format("voyager ({})", noms);
    return std::format("Pause › Carte : {}", outil);
}

void Partie::lireReseau(const LevelData& bati, const Layout& l, const Save& s, bool essai) {
    reseau_.clear();
    antres_.clear();
    rangs_.clear();
    regionSeuil_.clear();
    sortes_.assign(l.rooms.size(), 0);
    sansSauvegarde_ = s.newer || essai;  // the trial lives in memory: no travel there either
    for (size_t i = 0; i < l.rooms.size(); ++i) {
        const Room& r = l.rooms[i];
        if (r.kind == "seuil") {
            sortes_[i] = 1;
            if (regionSeuil_.empty()) regionSeuil_ = r.region;
        } else if (r.kind == "gardien") {
            sortes_[i] = 2;
        }
    }
    // One pass over the objects: the balises in the order of the file (a rank never depends on the order they were
    // touched in), the guardians den by den.
    std::vector<Antre> parSalle(l.rooms.size());
    for (const LevelObject& o : bati.objects) {
        const bool balise = o.type == "checkpoint", gardien = o.type == "enemy" && o.prop<bool>("boss", false);
        if ((!balise && !gardien) || o.id.empty()) continue;
        const int salle = l.roomAt(o.rect.center());
        if (salle < 0) continue;
        const Room& r = l.rooms[static_cast<size_t>(salle)];
        if (gardien && r.kind == "gardien") parSalle[static_cast<size_t>(salle)].gardiens.push_back(o.id);  // a boss outside a den opens nothing
        if (balise && r.kind != "seuil" && reseau_.size() < kReseauMax && !rangs_.contains(o.id)) {
            rangs_[o.id] = static_cast<int>(reseau_.size());
            reseau_.push_back({o.id, r.region, salle, Vec2{o.rect.center().x, o.rect.bottom()}});
        }
    }
    for (size_t i = 0; i < parSalle.size(); ++i)
        if (!parSalle[i].gardiens.empty()) {
            parSalle[i].region = l.rooms[i].region;
            antres_.push_back(std::move(parSalle[i]));
        }
    // Grand monde, step 5: the dens of the world's other files (their guardians, by name): one beaten there opens the
    // travel and raises the hearts' cap here too.
    if (const Json a = jfield(jfield(jfield(bati.metadata, "outremonde"), "ailleurs"), "antres"); a.is_array())
        for (const Json& d : a) {
            Antre ant;
            ant.region = jstr(d, "region");
            if (const Json g = jfield(d, "gardiens"); g.is_array())
                for (const Json& id : g)
                    if (id.is_string() && !id.get<std::string>().empty()) ant.gardiens.push_back(id.get<std::string>());
            if (!ant.gardiens.empty() && antres_.size() < 256) antres_.push_back(std::move(ant));
        }
    lireGardiens(s.taken);

    balises = s.balises;
    if (!s.balisesLues) {
        // A save of 2.191 to 2.197: only its last balise was kept. Once, the balises of the rooms entered count as
        // touched (a little generous and safe: the room was reached on foot), the checkpoint last.
        for (const Relais& r : reseau_)
            if (s.visited.contains(l.rooms[static_cast<size_t>(r.salle)].id)) balises.push_back(r.id);
        if (rangDe(s.balise) >= 0) {
            std::erase(balises, s.balise);
            balises.push_back(s.balise);
        }
    } else if (rangDe(s.balise) >= 0 && std::find(balises.begin(), balises.end(), s.balise) == balises.end()) {
        balises.push_back(s.balise);  // the game went through a 2.197 meanwhile: the balise it touched there
    }
    // Bounded once everything is counted: the oldest go, the order of the last ones is what the rules read.
    if (balises.size() > kBalisesMax) balises.erase(balises.begin(), balises.end() - static_cast<std::ptrdiff_t>(kBalisesMax));
}

void Partie::lireGardiens(const std::set<std::string>& pris) {
    for (Antre& a : antres_) {
        a.battu = std::all_of(a.gardiens.begin(), a.gardiens.end(), [&](const std::string& id) { return pris.contains(id); });
        a.tombes.clear();
        for (const std::string& id : a.gardiens)
            if (pris.contains(id)) a.tombes.insert(id);
    }
}

int Partie::rangDe(const std::string& id) const {
    const auto it = rangs_.find(id);
    return it != rangs_.end() ? it->second : -1;
}

bool Partie::touchee(int rang) const {
    return rang >= 0 && rang < static_cast<int>(reseau_.size()) &&
           std::find(balises.begin(), balises.end(), reseau_[static_cast<size_t>(rang)].id) != balises.end();
}

bool Partie::voyageGagne() const {
    return std::any_of(antres_.begin(), antres_.end(), [](const Antre& a) { return a.battu; });
}

bool Partie::regionAntre(const std::string& region) const {
    return std::any_of(antres_.begin(), antres_.end(), [&](const Antre& a) { return a.region == region; });
}

bool Partie::regionOuverte(const std::string& region) const {
    if (region.empty()) return false;
    if (region == regionSeuil_) return voyageGagne();
    return std::any_of(antres_.begin(), antres_.end(), [&](const Antre& a) { return a.battu && a.region == region; });
}

bool Partie::derniereDeSaRegion(int rang) const {
    if (rang < 0 || rang >= static_cast<int>(reseau_.size())) return false;
    const Relais& r = reseau_[static_cast<size_t>(rang)];
    const auto it = std::find(balises.begin(), balises.end(), r.id);
    if (it == balises.end()) return false;
    return std::none_of(it + 1, balises.end(), [&](const std::string& id) {
        const int autre = rangDe(id);  // a name the world no longer knows has no region
        return autre >= 0 && reseau_[static_cast<size_t>(autre)].region == r.region;
    });
}

bool Partie::voyageFerme() const { return sansSauvegarde_; }

std::string Partie::refusDestination(int rang, bool duSeuil) const {
    if (sansSauvegarde_) return "Rien n'est enregistré pendant cette visite : le voyage est fermé.";
    if (!voyageGagne()) return "Bats un premier gardien pour voyager.";
    if (rang == kVersSeuil) return {};
    if (!touchee(rang)) return "Tu n'as pas encore touché cette balise.";
    const std::string& region = reseau_[static_cast<size_t>(rang)].region;
    if (regionOuverte(region)) return {};
    // A region still closed: its last balise only (every balise touched there with the base's teleporter), and from the
    // Seuil only.
    const bool telep = teleporteur();
    if (!derniereDeSaRegion(rang) && !telep)
        return regionAntre(region) ? "Bats le gardien de cette région pour y voyager." : "Le gardien de cette région n'est pas encore là.";
    if (!duSeuil) return telep ? "Vers cette balise, on ne part que du Seuil, par le téléporteur de ta base." : "Vers cette balise, on ne part que du Seuil.";
    return {};
}

bool Partie::teleporteur() const { return base && base->piece(Usage::Teleporteur) >= 0; }

int Partie::salleDe(const GameWorld& w) const {
    const int s = salles_.roomAt(w.player().center());
    return s >= 0 ? s : salle_;
}

bool Partie::dansSeuil(const GameWorld& w) const {
    const int s = salleDe(w);
    return s >= 0 && static_cast<size_t>(s) < sortes_.size() && sortes_[static_cast<size_t>(s)] == 1;
}

bool Partie::auDepart(const GameWorld& w) const { return dansSeuil(w) || balisePres(w) != nullptr; }

std::string Partie::refusVoyage(const GameWorld& w, int rang) const {
    const bool duSeuil = dansSeuil(w);
    if (rang != kVersSeuil && (rang < 0 || rang >= static_cast<int>(reseau_.size()))) return "Tu n'as pas encore touché cette balise.";
    if (std::string refus = refusDestination(rang, duSeuil); !refus.empty()) return refus;
    const int ici = salleDe(w);
    if (rang == kVersSeuil ? duSeuil : reseau_[static_cast<size_t>(rang)].salle == ici) return "Tu y es déjà.";
    const bool antre = ici >= 0 && static_cast<size_t>(ici) < sortes_.size() && sortes_[static_cast<size_t>(ici)] == 2;
    if (w.activeBoss() || w.activeAmbush() || antre) return "Pas en plein combat, ni dans l'antre d'un gardien.";
    if (!duSeuil && !balisePres(w)) return "Approche-toi d'une balise allumée, ou va au Seuil.";
    return {};
}

void Partie::noterBalise(const std::string& id) {
    if (rangDe(id) < 0) return;
    if (!balises.empty() && balises.back() == id) return;
    std::erase(balises, id);
    if (balises.size() >= kBalisesMax) balises.erase(balises.begin());
    balises.push_back(id);
    modifie_ = true;
}

const Partie::Relais* Partie::arrivee() {
    if (etat.voyage.empty()) return nullptr;
    const int rang = rangDe(etat.voyage);
    // Checked again as if she left from the Seuil (the only place the last balise of a closed region is reached from; the
    // order checked where she really stood): a mark written by hand toward anything else is dropped.
    if (rang < 0 || !refusDestination(rang, true).empty()) {
        etat.voyage.clear();
        modifie_ = true;
        return nullptr;
    }
    noterBalise(etat.voyage);
    return &reseau_[static_cast<size_t>(rang)];
}

void Partie::ordreVoyage(GameWorld& w, Commande k) {
    const int rang = static_cast<int>(k.b) << 8 | static_cast<int>(k.c);
    // Nova fallen, a departure already asked, a rank outside the list: nothing, no message (as ordreVif).
    if (!w.player().alive() || suite_ != Suite::Aucune) return;
    if (rang != kVersSeuil && rang >= static_cast<int>(reseau_.size())) return;
    if (const std::string refus = refusVoyage(w, rang); !refus.empty()) {
        repondre(w, refus);
        return;
    }
    // The balise she leaves from is the last one she stood at: the way back to it from the Seuil, in a region still closed.
    if (const CheckpointEntity* b = balisePres(w)) noterBalise(b->id());
    if (rang == kVersSeuil) {
        etat.auSeuil = true;
        etat.annonce = 0;  // no « Pierre de retour… » on arrival
    } else {
        etat.voyage = reseau_[static_cast<size_t>(rang)].id;
    }
    w.playSound("sounds/teleport_out.wav", w.player().center(), 0.8f);
    suite_ = Suite::Retour;
    modifie_ = true;
}

void Partie::ordreAdmin(GameWorld& w, Commande k) {
    // 2.212, le mode admin de la pause: the visit made again at a room of the world (any file). The world does not know
    // who plays, so it only keeps the mark; the scene places her there for an administrator's account only.
    if (!w.player().alive() || suite_ != Suite::Aucune || sansSauvegarde_) return;
    const int rang = static_cast<int>(k.b) << 8 | static_cast<int>(k.c);
    if (k.a == 2) {  // 2.232: every playable form on trial, or back to hers; the visit made again in the room she was in
        etat.essaiFormes = !etat.essaiFormes;
        etat.admin = rang == 0xFFFF ? -1 : rang;
        etat.rejouer = false;
    } else {
        etat.admin = rang;
        etat.rejouer = k.a == 1;  // 2.220: a boss of the list, fought again
    }
    w.playSound("sounds/teleport_out.wav", w.player().center(), 0.8f);
    suite_ = Suite::Retour;
    modifie_ = true;
}

}  // namespace cosmic::outremonde
