#include "game/outremonde/Partie.h"

#include <algorithm>
#include <cmath>
#include <format>

#include "engine/physics/Collision.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/Projectile.h"
#include "game/outremonde/Base.h"

namespace cosmic::outremonde {

namespace {
constexpr size_t kChutesMax = 8;      // bags left on the ground at once (the oldest joins the next one beyond)
constexpr size_t kPilesMax = 2 * kCasesMax;
constexpr float kPresDelai = 0.1f;    // a shop counts as « here » this long after Nova was seen at it

bool contient(const std::vector<std::string>& l, const std::string& id) { return std::find(l.begin(), l.end(), id) != l.end(); }
/// Every slot is taken by `n` powers (Player::powerSlots() 0: no limit).
bool plein(const GameWorld& w, size_t n) { return w.player().powerSlots() > 0 && static_cast<int>(n) >= w.player().powerSlots(); }

bool held(const InputFrame& f, Action a) { return (f.held >> static_cast<int>(a)) & 1u; }
bool pressed(const InputFrame& f, Action a) { return (f.pressed >> static_cast<int>(a)) & 1u; }
}  // namespace

std::string Chute::id() const { return std::format("sac_{}_{}", static_cast<int>(std::lround(x)), static_cast<int>(std::lround(y))); }

Json Etat::toJson() const {
    Json j{{"version", 1}, {"vies", vies}, {"bourse", bourse}, {"ramasses", ramasses}, {"coeurs", coeurs},
           {"sante", sante}, {"rapide", rapide()}, {"cases", capacite}, {"sac", sac.toJson()}};  // « rapide »: read by 2.205 and before
    j["barre"] = barre;  // even empty: a save without it is one of before the bar (Etat::remplir)
    if (choisie != 0) j["choisie"] = choisie;
    if (sac.taille() > capacite) j["tenues"] = sac.taille();  // slots lent, or still holding something once taken back
    Json drops = Json::array();
    for (const Chute& c : chutes) {
        Json piles = Json::array();
        for (const Pile& p : c.piles)
            if (!p.vide()) piles.push_back(Json::array({p.id, p.n}));
        drops.push_back({{"x", c.x}, {"y", c.y}, {"piles", std::move(piles)}});
    }
    j["chutes"] = std::move(drops);
    if (annonce) j["annonce"] = annonce;
    if (auSeuil) j["au_seuil"] = true;
    if (!cartes.empty()) j["cartes"] = cartes;
    if (!boutiques.empty()) j["boutiques"] = boutiques;
    if (boussole > 0) j["boussole"] = boussole;
    if (camp) j["camp"] = {{"x", campX}, {"y", campY}};
    if (!voyage.empty()) j["voyage"] = voyage;
    if (admin >= 0) j["admin"] = admin;
    if (admin >= 0 && rejouer) j["rejouer"] = true;
    if (essaiFormes) j["essaiFormes"] = true;
    if (combinaison) j["combinaison"] = true;
    if (lanterneBraise) j["lanterneBraise"] = true;
    return j;
}

Etat Etat::fromJson(const Json& j, int shards) {
    const Catalogue& cat = Catalogue::jeu();
    Etat e;
    if (!j.is_object()) {
        // A save of the step before: its shards are the purse, and count toward the lives from here.
        e.bourse = std::clamp(shards, 0, kBourseMax);
        e.ramasses = e.bourse;
        return e;
    }
    auto whole = [&](const char* key, int64_t def, int64_t lo, int64_t hi) {
        const Json v = jfield(j, key);
        return v.is_number_integer() ? std::clamp<int64_t>(v.get<int64_t>(), lo, hi) : def;
    };
    e.vies = static_cast<int>(whole("vies", kViesDepart, 1, kViesMax));
    e.bourse = static_cast<int>(whole("bourse", 0, 0, kBourseMax));
    e.ramasses = whole("ramasses", e.bourse, 0, int64_t{1} << 40);
    e.coeurs = static_cast<int>(whole("coeurs", 0, 0, kCoeursPlafond - kCoeursDepart));
    e.sante = static_cast<int>(whole("sante", 0, 0, kCoeursPlafond));
    // The bar; a save of 2.205 or before has only its quick object, which becomes the first slot. Usable objects only,
    // each in one slot at most.
    auto utilisable = [&](const Json& v) -> std::string {
        const Objet* o = v.is_string() ? cat.objet(v.get<std::string>()) : nullptr;
        return o && !o->usage.empty() ? o->id : std::string();
    };
    if (const Json b = jfield(j, "barre"); b.is_array()) {
        for (size_t i = 0; i < b.size() && i < e.barre.size(); ++i)
            if (std::string id = utilisable(b[i]); !id.empty() && std::find(e.barre.begin(), e.barre.end(), id) == e.barre.end()) e.barre[i] = std::move(id);
        e.choisie = static_cast<int>(whole("choisie", 0, 0, kBarre - 1));
    } else {
        e.barre[0] = utilisable(jfield(j, "rapide"));
        e.remplir = true;
    }
    e.capacite = static_cast<int>(whole("cases", kSacCases, kSacCases, kSacMax));
    e.sac = Conteneur::fromJson(cat, jfield(j, "sac"), static_cast<int>(whole("tenues", e.capacite, e.capacite, kSacMax)));
    e.sac.ouvertes = e.capacite;  // until a bonus is lent again (Partie::bonusCases)
    e.sac.resserrer();
    if (const Json drops = jfield(j, "chutes"); drops.is_array())
        for (const Json& d : drops) {
            const Json x = jfield(d, "x"), y = jfield(d, "y"), piles = jfield(d, "piles");
            if (!d.is_object() || !x.is_number() || !y.is_number() || !piles.is_array() || e.chutes.size() >= kChutesMax) continue;
            Chute c;
            c.x = x.get<float>();
            c.y = y.get<float>();
            if (!std::isfinite(c.x) || !std::isfinite(c.y) || std::abs(c.x) > 1.0e7f || std::abs(c.y) > 1.0e7f) continue;
            for (const Json& p : piles) {
                if (!p.is_array() || p.size() != 2 || !p[0].is_string() || !p[1].is_number_integer() || c.piles.size() >= kPilesMax) continue;
                const Objet* o = cat.objet(p[0].get<std::string>());
                const int64_t n = p[1].get<int64_t>();
                if (o && o->pile > 0 && n > 0) c.piles.push_back({o->id, static_cast<int>(std::min<int64_t>(n, o->pile))});
            }
            if (!c.piles.empty()) e.chutes.push_back(std::move(c));
        }
    e.annonce = static_cast<int>(whole("annonce", 0, 0, 3));
    e.auSeuil = jget<bool>(j, "au_seuil", false);
    if (const Json maps = jfield(j, "cartes"); maps.is_array())
        for (const Json& m : maps)
            if (m.is_string() && e.cartes.size() < kCartesMax && m.get<std::string>().size() <= 64 &&
                std::find(e.cartes.begin(), e.cartes.end(), m.get<std::string>()) == e.cartes.end())
                e.cartes.push_back(m.get<std::string>());
    e.boussole = static_cast<int>(whole("boussole", 0, 0, kBoussolePas));
    if (const Json shops = jfield(j, "boutiques"); shops.is_array())
        for (const Json& m : shops)
            if (m.is_string() && e.boutiques.size() < kBoutiquesMax && m.get<std::string>().size() <= 64 &&
                std::find(e.boutiques.begin(), e.boutiques.end(), m.get<std::string>()) == e.boutiques.end())
                e.boutiques.push_back(m.get<std::string>());
    if (const Json camp = jfield(j, "camp"); camp.is_object()) {
        const Json x = jfield(camp, "x"), y = jfield(camp, "y");
        if (x.is_number() && y.is_number()) {
            e.campX = x.get<float>();
            e.campY = y.get<float>();
            e.camp = std::isfinite(e.campX) && std::isfinite(e.campY) && std::abs(e.campX) <= 1.0e7f && std::abs(e.campY) <= 1.0e7f;
        }
    }
    if (const Json v = jfield(j, "voyage"); v.is_string() && !v.get<std::string>().empty() && v.get<std::string>().size() <= 64) e.voyage = v.get<std::string>();
    if (const Json a = jfield(j, "admin"); a.is_number_integer() && a.get<int64_t>() >= 0 && a.get<int64_t>() < 0xFFFF) e.admin = static_cast<int>(a.get<int64_t>());
    e.rejouer = e.admin >= 0 && jfield(j, "rejouer") == true;
    e.essaiFormes = jfield(j, "essaiFormes") == true;
    e.combinaison = jfield(j, "combinaison") == true;
    e.lanterneBraise = jfield(j, "lanterneBraise") == true;
    return e;
}

// ---------------------------------------------------------------------------------------------------------- the rules

int Partie::coeursMax() const { return std::clamp(kCoeursDepart + receptacles_ + etat.coeurs, 1, plafondCoeurs()); }

int Partie::plafondCoeurs() const {
    const auto battus = std::count_if(antres_.begin(), antres_.end(), [](const Antre& a) { return a.tombes.size() == a.gardiens.size(); });
    return std::min(kCoeursPlafond, kCoeursMax + kCoeursParAntre * static_cast<int>(battus));
}

int Partie::capaciteSac() const { return std::min(etat.capacite + bonus_, kSacMax); }

void Partie::bonusCases(int n) {
    n = std::clamp(n, 0, kSacMax - kSacCases);
    if (n == bonus_) return;
    bonus_ = n;
    regleSac();
}

void Partie::regleSac() {
    Conteneur& sac = etat.sac;
    const int cap = capaciteSac();
    const int before = sac.taille(), open = sac.ouvertes;
    sac.agrandir(cap);
    sac.ouvertes = cap;
    if (sac.resserrer() || sac.taille() != before || open != cap) modifie_ = true;
}

bool Partie::prendModifie() {
    const bool m = modifie_;
    modifie_ = false;
    return m;
}

void Partie::noter(const std::string& text) {
    avis_ = text;
    ++avisCompte_;
}

void Partie::dire(GameWorld& w, const std::string& text, float duration) {
    noter(text);
    w.hint(text, duration);
}

// --------------------------------------------------------------------------------------------------------- the powers

bool Partie::trouve(const std::string& id) const { return contient(trouves, id); }

bool Partie::trouver(GameWorld& w, const std::string& id) {
    if (!contient(trouves, id)) trouves.push_back(id);
    if (!contient(equipes, id) && !plein(w, equipes.size())) equipes.push_back(id);
    aAccorder_ = modifie_ = true;
    return contient(equipes, id);
}

void Partie::porter(GameWorld& w, int rang, bool oui) {
    if (rang < 0 || rang >= static_cast<int>(trouves.size())) return;
    const std::string id = trouves[static_cast<size_t>(rang)];
    const PowerDefinition* def = w.content().power(id);
    if (!def || contient(equipes, id) == oui) return;
    if (oui && plein(w, equipes.size())) {
        noter("Tous tes emplacements sont pris : retire d'abord un pouvoir.");
        return;
    }
    if (oui) equipes.push_back(id);
    else std::erase(equipes, id);
    aAccorder_ = modifie_ = true;
    attendu_ = !accorder(w);
    if (attendu_) noter("Ce sera fait dès que possible : pieds au sol, aucun pouvoir en cours.");
    else noter(oui ? std::format("Équipé : {}.", def->name) : std::format("Retiré : {}.", def->name));
}

bool Partie::accorder(GameWorld& w) {
    if (!aAccorder_) return true;
    Player& p = w.player();
    // On the ground only: in the air, a power put on would give a jump, a dash or an impulse back.
    std::vector<std::string> partent;
    for (const auto& pw : p.powers())
        if (!contient(equipes, pw->id())) partent.push_back(pw->id());
    if (partent.empty() && p.powers().size() == equipes.size()) {
        // Nothing to change (a power put away and on again before the ground): she carries the choice, in her order.
        equipes.clear();
        for (const auto& pw : p.powers()) equipes.push_back(pw->id());
        aAccorder_ = false;
        return true;
    }
    if (!p.alive() || !p.grounded()) return false;
    // A power in use ends by itself first (a shield inside a curtain, a dash). On a mount no key reaches the powers
    // (they are still stepped): one left in use is ended here rather than holding the change for the ride.
    for (const std::string& id : partent)
        if (p.power(id)->active() && !p.mounted()) return false;
    for (const std::string& id : partent) {
        Power* leaves = p.power(id);
        if (leaves->active()) leaves->cancel(p, w);
        pretA_[id] = leaves->cooldownRemaining();
        p.removePower(id);
    }
    for (const std::string& id : equipes) {
        const PowerDefinition* def = p.hasPower(id) ? nullptr : w.content().power(id);
        if (!def) continue;
        p.grantPower(*def);
        Power* given = p.power(id);
        if (const auto it = pretA_.find(id); given && it != pretA_.end()) {
            given->setCooldown(it->second);
            pretA_.erase(it);
        }
    }
    for (const auto& pw : p.powers()) pw->onLand();  // on the ground: the Dash counts the Ruée aérienne put on or away now
    portes_.clear();  // her own change, not the world's (apresPas)
    for (const auto& pw : p.powers()) portes_.push_back(pw->id());
    aAccorder_ = false;
    return true;
}

void Partie::repondre(GameWorld& w, const std::string& text) {
    std::erase_if(w.messages(), [&](const WorldMessage& m) { return m.style == WorldMessage::Style::Hint && m.text == reponse_; });
    reponse_ = text;
    dire(w, text);
}

void Partie::surOrdre(Ordre premier, Ordre dernier, Ordonne f) {
    for (int o = static_cast<int>(premier); o <= static_cast<int>(dernier) && o < 128; ++o) autres_[static_cast<uint8_t>(o)] = f;
}

void Partie::regleCoeurs(GameWorld& w) {
    Player& p = w.player();
    // A crystal heart taken raised Player::bonusHealth itself (CollectibleEntity): counted, then the cap.
    for (int n = p.bonusHealth - bonusAttendu_; n > 0; --n) {
        // Étape 3 (two hearts wait behind Mini's pipes): one taken past the ten gives a life, as four fragments do.
        const bool full = kCoeursDepart + receptacles_ + etat.coeurs >= plafondCoeurs();
        ++receptacles_;
        if (!full) continue;
        if (etat.vies < kViesMax) {
            ++etat.vies;
            w.playSound("sounds/heart_pickup.wav", 0.9f, 1.25f);
            w.particles().emit("heal_hearts", p.center(), 1.0f);
            dire(w, std::format("Tu as déjà {} cœurs : ce cœur de cristal devient une vie.", plafondCoeurs()), 3.4f);
        } else {
            dire(w, std::format("Tu as déjà {} cœurs et {} vies.", plafondCoeurs(), kViesMax), 3.4f);
        }
        modifie_ = true;
    }
    bonusAttendu_ = coeursMax() - p.config().maxHealth;
    p.bonusHealth = bonusAttendu_;
    p.health = std::min(p.health, p.maxHealth());
}

void Partie::demarrer(GameWorld& w, int receptacles) {
    receptacles_ = std::max(0, receptacles);
    Player& p = w.player();
    p.lavaSuit = etat.combinaison;  // simulation 50: the lava suit, once found, for every visit
    p.lanterneBraise = etat.lanterneBraise;  // 2.242: display only
    p.lanterne = etat.sac.compte("lanterne") > 0;  // display only, as each step (apresPas)
    bonusAttendu_ = p.bonusHealth = coeursMax() - p.config().maxHealth;
    p.health = etat.sante > 0 ? std::min(etat.sante, p.maxHealth()) : p.maxHealth();
    eclatsVus_ = w.stats().shards;
    suite_ = Suite::Aucune;
    mourante_ = false;
    solConnu_ = false;
    salles_ = Layout::of(w.level());
    // The powers: the choice is what Nova carries as the visit starts (outremonde::apply made it from the save).
    equipes.clear();
    for (const auto& pw : p.powers()) {
        equipes.push_back(pw->id());
        if (!contient(trouves, pw->id())) trouves.push_back(pw->id());
    }
    aAccorder_ = attendu_ = false;
    demarree_ = true;
    pretA_.clear();
    portes_ = equipes;
    pretes_.clear();
    demarrerVif(w);
    regleSac();
    if (etat.camp && !etat.auSeuil && etat.voyage.empty()) {
        // The portable balise brought her back (GameScene::outremondePrepare): it is used up. Not by a travel between
        // balises, which comes first: it stays set.
        etat.camp = false;
        modifie_ = true;
        if (etat.annonce != 1) w.hint("Balise portable : te revoici où tu l'avais posée.", 4.0f);
    }
    if (!etat.voyage.empty()) {  // arrived (GameScene::outremondePrepare took the mark as checked by arrivee())
        etat.voyage.clear();
        modifie_ = true;
    }
    if (etat.admin >= 0) {  // 2.212: arrived (or not an administrator: where the visit went anyway)
        etat.admin = -1;
        etat.rejouer = false;
        modifie_ = true;
    }
    if (etat.annonce == 1) {
        w.hint(etat.vies > 1 ? std::format("Plus de cœurs : une vie en moins. Il t'en reste {}.", etat.vies)
                             : std::string("Plus de cœurs : une vie en moins. C'est ta dernière."),
               4.0f);
    } else if (etat.annonce == 2) {
        WorldMessage m;
        m.style = WorldMessage::Style::Title;
        m.text = "Plus de vies";
        m.subtitle = "Retour au Seuil avec 5 vies. La moitié de la bourse est perdue ; ton sac, s'il n'était pas vide, t'attend là où tu es tombée.";
        m.duration = 6.0f;
        w.message(m);
    } else if (etat.annonce == 3) {
        w.hint("Pierre de retour : te voici au Seuil, avec tout ce que tu portes.", 4.0f);
    }
    if (etat.annonce || etat.auSeuil) modifie_ = true;
    etat.annonce = 0;
    etat.auSeuil = false;
}

void Partie::gagnerEclats(GameWorld& w, int n) {
    if (n <= 0) return;
    const int64_t before = etat.ramasses / kEclatsParVie;
    etat.bourse = std::min(kBourseMax, etat.bourse + n);
    etat.ramasses += n;
    for (int64_t k = etat.ramasses / kEclatsParVie; k > before; --k) {
        if (etat.vies < kViesMax) {
            ++etat.vies;
            dire(w, etat.vies >= kViesMax ? std::string("99 vies ! Nova porte la couronne d'étoiles.") : std::string("100 éclats ramassés : +1 vie !"), 3.2f);
            w.playSound("sounds/heart_pickup.wav", 0.9f, 1.25f);
            w.particles().emit("heal_hearts", w.player().center(), 1.0f);
        } else {
            dire(w, std::format("100 éclats de plus, mais tu as déjà {} vies.", kViesMax), 3.2f);
        }
    }
    modifie_ = true;
}

int Partie::donner(GameWorld& w, const std::string& id, int n) {
    if (n <= 0) return 0;
    if (id == "eclat") {
        gagnerEclats(w, n);
        return 0;
    }
    if (id == "combinaison") {
        // Simulation 50: the lava suit is worn at once and kept for good (never in the bag); a second one is nothing more.
        if (!etat.combinaison) {
            etat.combinaison = true;
            w.player().lavaSuit = true;
            w.player().refillLavaReserve();
            modifie_ = true;
            WorldMessage m;
            m.text = "Combinaison de lave";
            m.subtitle = "Tu nages sous la lave comme sous l'eau, le temps de sa réserve : sa jauge se vide dans la lave et se remplit dehors.";
            m.duration = 5.0f;
            w.message(m);
            w.playSound("sounds/power_unlock.wav", 0.9f);
        }
        return 0;
    }
    if (const Armure a = armureDuPlan(id); a != Armure::Count) {
        // 2.244: an armour's plan, learned at once (never in the bag); its armour is forged at a balise, pause, « Sac ».
        if (!vif.connait(a)) {
            vif.plans = static_cast<uint16_t>(vif.plans | (1u << static_cast<int>(a)));
            modifie_ = true;
            WorldMessage m;
            m.text = std::format("Plan appris : {}", armureInfo(a).nom);
            const auto besoin = materiaux(a);
            std::string mots;
            for (const auto& [mid, n] : besoin) {
                const Objet* o = cat_.objet(mid);
                mots += (mots.empty() ? "" : ", ") + std::format("{} {}", n, o ? o->name : mid);
            }
            m.subtitle = std::format("Forge-la près d'une balise (pause, « Sac », « Armure ») : {} vifs et {}.", a == Armure::Unisson ? kPrixUnisson : kPrixArmure, mots);
            m.duration = 5.0f;
            w.message(m);
            w.playSound("sounds/power_unlock.wav", 0.9f);
        }
        return 0;
    }
    if (id == "lanterne_braise") {
        // 2.242: the ember lantern, kept for good (never in the bag): under the lava her light reaches far (display only).
        if (!etat.lanterneBraise) {
            etat.lanterneBraise = true;
            w.player().lanterneBraise = true;
            modifie_ = true;
            WorldMessage m;
            m.text = "Lanterne de braise";
            m.subtitle = "Sous la lave, ta lumière porte trois fois plus loin.";
            m.duration = 5.0f;
            w.message(m);
            w.playSound("sounds/power_unlock.wav", 0.9f);
        }
        return 0;
    }
    const int left = etat.sac.ajouter(cat_, id, n);
    if (left < n) modifie_ = true;
    if (id == "frecep") convertirFragments(w);
    return left;
}

void Partie::convertirFragments(GameWorld& w) {
    while (etat.sac.compte("frecep") >= kFragmentsParCoeur && (coeursMax() < plafondCoeurs() || etat.vies < kViesMax) &&
           etat.sac.retirer("frecep", kFragmentsParCoeur)) {
        if (coeursMax() < plafondCoeurs()) {
            ++etat.coeurs;
            regleCoeurs(w);
            w.player().health = w.player().maxHealth();
            w.playSound("sounds/heart_pickup.wav", 1.0f);
            w.particles().emit("heart_pickup", w.player().center(), 1.0f);
            dire(w, "Quatre fragments : un cœur de plus, pour toujours !", 3.4f);
        } else {
            ++etat.vies;
            w.playSound("sounds/heart_pickup.wav", 0.9f, 1.25f);
            w.particles().emit("heal_hearts", w.player().center(), 1.0f);
            dire(w, std::format("Tu as déjà {} cœurs : les quatre fragments deviennent une vie.", plafondCoeurs()), 3.4f);
        }
        modifie_ = true;
    }
}

std::string Partie::cle(const std::string& sorte) {
    return sorte == "bois" ? "clebronze" : sorte == "fer" ? "cleargent" : sorte == "cristal" ? "clecristal" : std::string();
}

bool Partie::ouvrir(GameWorld&, const std::string& sorte) {
    const std::string key = cle(sorte);
    if (key.empty()) return false;
    if (!etat.sac.retirer(key, 1) && !etat.sac.retirer("passe", 1)) return false;  // a skeleton key opens any of them
    modifie_ = true;
    return true;
}

void Partie::pres(GameWorld& w, int boutique) {
    boutique_ = boutique;
    boutiqueA_ = w.time();
}

void Partie::entrer(GameWorld& w, int boutique) {
    pres(w, boutique);
    if (boutique < 0 || boutique >= static_cast<int>(cat_.boutiques().size())) return;
    const std::string& id = cat_.boutiques()[static_cast<size_t>(boutique)].id;
    if (etat.boutiques.size() >= kBoutiquesMax || std::find(etat.boutiques.begin(), etat.boutiques.end(), id) != etat.boutiques.end()) return;
    etat.boutiques.push_back(id);
    modifie_ = true;
}

bool Partie::cacheeATrouver(const Room& r, Vec2 at, const std::string& region) const {
    if (r.kind != "cachee" || (!region.empty() && r.region != region)) return false;
    return !(visitees && visitees->contains(r.id)) && !r.rect.contains(at);
}

float Partie::boussoleSignal(const GameWorld& w) const {
    if (etat.boussole <= 0 || !w.player().alive()) return 0.0f;
    const Vec2 at = w.player().center();
    float best = 0.0f;
    for (const Room& r : salles_.rooms) {
        if (!cacheeATrouver(r, at, {})) continue;
        const float dx = std::max({r.rect.x - at.x, 0.0f, at.x - r.rect.right()}), dy = std::max({r.rect.y - at.y, 0.0f, at.y - r.rect.bottom()});
        best = std::max(best, 1.0f - std::sqrt(dx * dx + dy * dy) / kBoussolePortee);
    }
    return std::clamp(best, 0.0f, 1.0f);
}

std::string Partie::renvoi(int boutique) const {
    if (boutique < 0 || boutique >= static_cast<int>(cat_.boutiques().size())) return {};
    for (const auto& [shop, text] : cat_.boutiques()[static_cast<size_t>(boutique)].renvois)
        if (cat_.boutique(shop) && std::find(etat.boutiques.begin(), etat.boutiques.end(), shop) == etat.boutiques.end()) return text;
    return {};
}

bool Partie::aLaBoutique(const GameWorld& w, int boutique) const {
    return boutique >= 0 && boutique == boutique_ && boutiqueA_ >= 0.0f && w.time() - boutiqueA_ <= kPresDelai;
}

bool Partie::reprendre(GameWorld& w, const std::string& chute) {
    for (size_t i = 0; i < etat.chutes.size(); ++i) {
        Chute& c = etat.chutes[i];
        if (c.id() != chute) continue;
        int taken = 0;
        for (Pile& p : c.piles) {
            const int left = etat.sac.ajouter(cat_, p.id, p.n);
            taken += p.n - left;
            p.n = left;
        }
        std::erase_if(c.piles, [](const Pile& p) { return p.vide(); });
        if (taken > 0) modifie_ = true;
        if (c.piles.empty()) {
            etat.chutes.erase(etat.chutes.begin() + static_cast<std::ptrdiff_t>(i));
            dire(w, "Ton sac est retrouvé : tout y est.", 3.0f);
            return true;
        }
        dire(w, "Le sac est plein : le reste attend ici.", 3.0f);
        return false;
    }
    return true;  // no such bag any more
}

Conteneur* Partie::conteneur(uint8_t lequel) {
    if (lequel == kSac) return &etat.sac;
    if (lequel == kCoffreOuvert) return coffreOuvert;
    return nullptr;
}

namespace {
/// Étape 3: where a form stands, Nova herself would stand too — her own box has room there, on a ground that carries
/// her (not a pipe one tile high, not a wire). She is herself: always.
bool tientNova(const GameWorld& w, const Player& p, float dx = 0.0f) {
    if (p.forme() == Forme::Nova) return true;
    const Rect nova = Rect::fromBottomCenter(p.feet() + Vec2{dx, 0.0f}, p.baseConfig().size);
    const MoveOptions hers;  // no form: a crack is a wall, a wire is nothing
    return !w.physics().overlapsSolid(nova, hers) && w.physics().groundBelow(nova, hers) != nullptr;
}
}  // namespace

std::string Partie::regionDe(Vec2 at) const {
    const int room = salles_.roomAt(at);
    if (room < 0) return {};
    const std::string& id = salles_.rooms[static_cast<size_t>(room)].region;
    const auto it = std::find_if(salles_.regions.begin(), salles_.regions.end(), [&](const Region& r) { return r.id == id; });
    return it != salles_.regions.end() ? it->name : std::string();
}

bool Partie::aMontrer(const std::string& region) const {
    return std::count_if(salles_.rooms.begin(), salles_.rooms.end(), [&](const Room& r) { return r.region == region && r.kind != "cachee"; }) > 1;
}

void Partie::epingler(int slot, int sacSlot) {
    if (slot < 0 || slot >= kBarre) return;
    const Pile* p = sacSlot < etat.sac.taille() ? &etat.sac.cases[static_cast<size_t>(sacSlot)] : nullptr;
    const Objet* o = p && !p->vide() ? cat_.objet(p->id) : nullptr;
    const std::string id = o && !o->usage.empty() ? o->id : std::string();
    if (sacSlot != 255 && id.empty()) return;  // nothing there to use
    if (id == etat.barre[static_cast<size_t>(slot)]) return;
    for (std::string& b : etat.barre)
        if (!id.empty() && b == id) b.clear();  // in one slot only: it moves
    etat.barre[static_cast<size_t>(slot)] = id;
    modifie_ = true;
}

void Partie::utiliserBarre(GameWorld& w, int slot) {
    const std::string& id = etat.barre[static_cast<size_t>(slot)];
    if (id.empty()) return;
    const std::vector<Pile>& cases = etat.sac.cases;
    const auto it = std::find_if(cases.begin(), cases.end(), [&](const Pile& c) { return !c.vide() && c.id == id; });
    if (it != cases.end()) utiliser(w, kSac, static_cast<int>(it - cases.begin()));
    else dire(w, "Tu n'en as plus.");
}

void Partie::ordreBarre(GameWorld& w, Commande k) {
    if (k.b >= kBarre) return;
    switch (static_cast<BarreOp>(k.a)) {
        case BarreOp::Utiliser: {
            const Player& p = w.player();
            if (etat.choisie != k.b) {
                etat.choisie = k.b;  // the slot last used is the one Haut + Interagir uses
                modifie_ = true;
            }
            if (!k.immobile && p.alive() && suite_ == Suite::Aucune && !p.formes().wheel) utiliserBarre(w, k.b);
            return;
        }
        case BarreOp::Choisir:
            if (etat.choisie != k.b) {
                etat.choisie = k.b;
                modifie_ = true;
            }
            return;
        case BarreOp::Epingler: epingler(k.b, k.c); return;
    }
}

bool Partie::utiliser(GameWorld& w, uint8_t lequel, int slot) {
    Conteneur* c = conteneur(lequel);
    if (lequel != kSac || !c || slot < 0 || slot >= c->taille()) return false;  // only what she carries
    Pile& pile = c->cases[static_cast<size_t>(slot)];
    const Objet* o = pile.vide() ? nullptr : cat_.objet(pile.id);
    if (!o) return false;
    Player& p = w.player();
    if (!p.alive()) return false;
    const std::string& u = o->usage;
    if (u == "soin" || u == "soin_total") {
        if (p.health >= p.maxHealth()) {
            dire(w, "Les cœurs sont déjà pleins.");
            return false;
        }
        // Simulation 57: poisoned, a vial heals half (Player::vialHeal; the great vial: half of the hearts missing).
        const bool empoisonnee = p.poisoned();
        const int soigne = p.vialHeal(u == "soin" ? 1 : p.maxHealth() - p.health);
        etat.sante = p.health;  // now: a stone of return used in the same pause leaves no step to note it
        w.playSound("sounds/collect_orb.wav", p.center(), 0.8f, 0.9f);
        w.particles().emit("heal", p.center(), 1.0f);
        if (soigne > 0) w.particles().emit("heal_hearts", p.center(), 1.0f);
        if (empoisonnee)
            dire(w, soigne > 1    ? std::format("Empoisonnée : la fiole ne soigne que +{} cœurs.", soigne)
                    : soigne == 1 ? std::string("Empoisonnée : la fiole ne soigne que +1 cœur.")
                                  : std::string("Empoisonnée : la fiole ne soigne qu'un demi-cœur (la suivante le complète)."));
        else
            dire(w, u == "soin" ? "Fiole de soin : +1 cœur." : "Grande fiole : tous les cœurs.");
    } else if (u == "vie") {
        if (etat.vies >= kViesMax) {
            dire(w, std::format("Tu as déjà {} vies.", kViesMax));
            return false;
        }
        ++etat.vies;
        w.playSound("sounds/heart_pickup.wav", 0.9f, 1.25f);
        w.particles().emit("heal_hearts", p.center(), 1.0f);
        dire(w, "Étoile de vie : +1 vie.");
    } else if (u == "energie") {
        if (p.energy >= p.config().maxEnergy) {
            dire(w, "L'énergie est déjà pleine.");
            return false;
        }
        p.addEnergy(p.config().maxEnergy);
        w.playSound("sounds/collect_orb.wav", p.center(), 0.7f, 1.2f);
        w.particles().emit("energy_gain", p.center(), 1.0f);
        dire(w, "Orbe d'énergie : l'énergie est pleine.");
    } else if (u == "retour") {
        if (suite_ != Suite::Aucune) return false;
        etat.auSeuil = true;
        etat.annonce = 3;
        suite_ = Suite::Retour;
    } else if (u == "bombe") {
        // Thrown in an arc, as the Bombe plasma is: it bounces, then bursts.
        Projectile pr;
        pr.pos = pr.prevPos = p.center() + Vec2{p.facing * 8.0f, -6.0f};
        pr.vel = Vec2{p.facing, -0.55f}.normalized() * 300.0f + Vec2{p.vel.x * 0.4f, 0.0f};
        pr.gravity = 820.0f;
        pr.radius = 6.0f;
        pr.damage = 3.0f;
        pr.type = DamageType::Explosion;
        pr.fromPlayer = true;
        pr.life = 1.3f;
        pr.clip = "bomb";
        pr.spin = true;
        pr.light = {255, 179, 71, 255};
        pr.lightRadius = 40.0f;
        pr.explosionRadius = 60.0f;
        pr.bounces = 3;
        pr.knockback = 260.0f;
        w.spawnProjectile(pr);
        w.playSound("sounds/wave_cast.wav", p.center(), 0.7f, 0.7f);
        dire(w, "Bombe lancée.");
    } else if (u == "givre") {
        // The cold of a Nova de givre around her: the enemies freeze (platforms to stand on), a boss only slows.
        const Vec2 at = p.center();
        constexpr float kRadius = 130.0f;
        for (auto& e : w.enemies()) {
            if (!e->alive() || e->dormant() || !Collision::circleIntersectsRect(at, kRadius, e->box)) continue;
            e->freeze(e->def().isBoss ? 2.0f : 4.0f);
            w.particles().emit("frost_burst", e->center(), 1.0f);
        }
        w.particles().emit("frost_nova", at, 1.0f);
        w.particles().emit("frost_nova_shards", at, 1.0f);
        w.playSound("sounds/freeze.wav", at, 0.7f, 1.0f);
        w.flash({159, 232, 255, 255}, 0.12f);
        dire(w, "Fiole de givre : les ennemis proches gèlent.");
    } else if (u == "poche") {
        if (etat.capacite >= kSacMax) {
            dire(w, "Le sac a déjà toutes ses cases.");
            return false;
        }
        etat.capacite = std::min(etat.capacite + kPocheCases, kSacMax);
        if (--pile.n <= 0) pile = {};  // before the bag grows: `pile` is one of its slots
        regleSac();
        w.playSound("sounds/collect_shard.wav", 0.8f, 0.7f);
        dire(w, std::format("Poche de sac : le sac a {} cases.", capaciteSac()));
        modifie_ = true;
        w.emit("sac", "utilise");
        return true;
    } else if (u == "carte") {
        const int room = salles_.roomAt(p.center());
        const std::string region = room >= 0 ? salles_.rooms[static_cast<size_t>(room)].region : std::string();
        if (region.empty() || etat.cartes.size() >= kCartesMax) return false;
        if (std::find(etat.cartes.begin(), etat.cartes.end(), region) != etat.cartes.end()) {
            dire(w, "Tu as déjà lu la carte de cette région.");
            return false;
        }
        if (!aMontrer(region)) {
            dire(w, "Rien à montrer ici : lis cette carte dans la région à découvrir.");
            return false;
        }
        etat.cartes.push_back(region);
        w.playSound("sounds/collect_shard.wav", 0.8f, 1.1f);
        dire(w, "Carte de région : ses salles sont sur la carte de la pause (pas les cachées).", 3.6f);
    } else if (u == "boussole") {
        if (etat.boussole > 0) {
            dire(w, "La boussole des secrets vibre déjà.");
            return false;
        }
        const int room = salles_.roomAt(p.center());
        const std::string region = room >= 0 ? salles_.rooms[static_cast<size_t>(room)].region : std::string();
        // Nothing left to find in this region: it would run for nothing, so it stays in the bag.
        if (region.empty() || std::none_of(salles_.rooms.begin(), salles_.rooms.end(), [&](const Room& r) { return cacheeATrouver(r, p.center(), region); })) {
            dire(w, "Aucune salle cachée à trouver dans cette région : la boussole reste dans le sac.", 3.6f);
            return false;
        }
        etat.boussole = kBoussolePas;
        w.playSound("sounds/collect_orb.wav", p.center(), 0.8f, 1.2f);
        dire(w, "Boussole des secrets : pendant 10 minutes, elle vibre près d'une salle cachée.", 3.6f);
    } else if (u == "balise") {
        if (!p.grounded()) {
            dire(w, "La balise portable se pose les pieds au sol.");
            return false;
        }
        if (etat.camp && std::abs(p.feet().x - etat.campX) <= 16.0f && std::abs(p.feet().y - etat.campY) <= 16.0f) {
            dire(w, "Une balise portable est déjà posée ici.");
            return false;
        }
        // A moving platform or a frozen enemy will not be there at the next return.
        if (const Collider* ground = w.physics().get(p.groundCollider()); ground && ground->dynamic) {
            dire(w, "La balise portable se pose sur un sol qui ne bouge pas.");
            return false;
        }
        // Set by a form where Nova has no room (a pipe, a crack, a wire): she comes back as herself — in the rock.
        // Flush against a wall she is wider than the form: a little to a side, as Player::takeForme places her.
        const float grow = std::max(0.0f, (p.baseConfig().size.x - p.box.w) * 0.5f) + 0.01f;
        float dx = 0.0f;
        if (!tientNova(w, p)) {
            dx = tientNova(w, p, grow) ? grow : -grow;
            if (!tientNova(w, p, dx)) {
                dire(w, "La balise portable se pose là où tu tiens sous ta propre forme.");
                return false;
            }
        }
        etat.camp = true;
        etat.campX = p.feet().x + dx;
        etat.campY = p.feet().y;
        w.playSound("sounds/collect_orb.wav", p.center(), 0.8f, 0.8f);
        w.particles().emit("energy_gain", p.center(), 1.0f);
        dire(w, "Balise portable posée : ton prochain retour se fera ici, une seule fois.", 3.6f);
    } else if (!u.empty() && autreUsage) {
        std::string avis;  // another step's object (étape 5: the treat a companion eats)
        const bool used = autreUsage(w, *o, avis);
        if (!avis.empty()) repondre(w, avis);  // one answer at a time: used again and again from the pause, they would pile up
        if (!used) return false;
    } else {
        return false;  // nothing to use (a key, a material, a piece of furniture)
    }
    if (--pile.n <= 0) pile = {};
    modifie_ = true;
    w.emit("sac", "utilise");  // the level may answer (the Antichambre's second door)
    return true;
}

int Partie::possede(const std::string& id) const { return etat.sac.compte(id) + (base ? base->enCoffres(id) : 0); }

bool Partie::acheter(GameWorld& w, int boutique, int article) {
    if (boutique < 0 || boutique >= static_cast<int>(cat_.boutiques().size()) || !aLaBoutique(w, boutique)) return false;
    const Boutique& b = cat_.boutiques()[static_cast<size_t>(boutique)];
    const Objet* o = article >= 0 && article < static_cast<int>(b.articles.size()) ? cat_.objet(b.articles[static_cast<size_t>(article)]) : nullptr;
    if (!o || o->prix <= 0 || !o->pret) return false;
    if (o->usage == "poche" && etat.capacite + kPocheCases * possede(o->id) >= kSacMax) {
        // A pocket that could never be used is not sold: the shards stay in the purse.
        dire(w, etat.capacite >= kSacMax          ? "Le sac a déjà toutes ses cases."
                : etat.sac.compte(o->id) > 0     ? "Tu portes déjà les poches qu'il te faut : utilise-les depuis le sac."
                                                 : "Tu as déjà les poches qu'il te faut, dans un coffre de ta base.");
        return false;
    }
    if (const std::string non = base ? base->invendable(o->id) : std::string(); !non.empty()) {
        // Nor a second bed: one only stands on the plot.
        dire(w, non);
        return false;
    }
    if (const std::string non = autreRefus ? autreRefus(w, *o) : std::string(); !non.empty()) {
        dire(w, non);  // another step's object that would be of no use (étape 5: the niche, the collar, the whistle)
        return false;
    }
    if (o->usage == "carte") {
        // Nor a map with no region left to read it in.
        const auto left = std::count_if(salles_.regions.begin(), salles_.regions.end(), [&](const Region& r) {
            return aMontrer(r.id) && std::find(etat.cartes.begin(), etat.cartes.end(), r.id) == etat.cartes.end();
        });
        if (possede(o->id) >= left) {
            dire(w, "Tu as déjà la carte de chaque région à découvrir.");
            return false;
        }
    }
    if (o->id == "combinaison" && etat.combinaison) {
        dire(w, "Tu portes déjà la combinaison de lave.");
        return false;
    }
    if (o->id == "lanterne_braise" && etat.lanterneBraise) {
        dire(w, "Tu as déjà la lanterne de braise.");
        return false;
    }
    if (etat.bourse < o->prix) {
        dire(w, "Pas assez d'éclats.");
        return false;
    }
    if (portee(o->id)) {  // the suit, the ember lantern: worn at once, never in the bag
        etat.bourse -= o->prix;
        donner(w, o->id, 1);
        return true;
    }
    if (etat.sac.place(cat_, o->id, 1) < 1) {
        dire(w, "Le sac est plein.");
        return false;
    }
    etat.bourse -= o->prix;
    etat.sac.ajouter(cat_, o->id, 1);
    modifie_ = true;
    w.playSound("sounds/collect_shard.wav", 0.7f, 0.8f);
    repondre(w, std::format("{} : dans le sac ({} en tout).", o->name, etat.sac.compte(o->id)));
    w.emit("sac", "achat");  // the level may answer (the Antichambre's first door)
    return true;
}

void Partie::ordre(GameWorld& w, uint32_t command) {
    const Commande k = Commande::unpack(command);
    switch (k.ordre) {
        case Ordre::Aucun: return;
        case Ordre::Utiliser: utiliser(w, k.a, k.b); return;
        case Ordre::Deplacer: {
            Conteneur* de = conteneur(k.c >> 4);
            Conteneur* vers = conteneur(k.c & 15u);
            if (de && vers && de->deplacer(cat_, k.a, *vers, k.b)) modifie_ = true;
            else if (de && vers && k.b < vers->taille() && k.b >= vers->accueil()) dire(w, "Case en trop : on peut la vider, rien n'y entre.");
            else if (de && vers && k.a < de->taille() && k.a >= de->accueil()) dire(w, "Pose-le dans une case libre : rien n'entre dans une case en trop.");
            return;
        }
        case Ordre::Trier:
            if (Conteneur* c = conteneur(k.a)) {
                const Conteneur before = *c;
                c->trier(cat_);
                if (before.cases != c->cases) modifie_ = true;
            }
            return;
        case Ordre::Acheter: acheter(w, k.a, k.b); return;
        case Ordre::Rapide: epingler(etat.choisie, k.a); return;  // before 2.206: the quick object, the slot chosen now
        case Ordre::Barre: ordreBarre(w, k); return;
        case Ordre::Pouvoir: porter(w, k.a, k.b != 0); return;
        case Ordre::VifForger:
        case Ordre::VifVerser:
        case Ordre::VifReparer:
        case Ordre::VifPorter:
        case Ordre::VifLier: ordreVif(w, k); return;
        case Ordre::Voyager: ordreVoyage(w, k); return;  // before the base's handler: 22 is among its numbers
        case Ordre::Admin: ordreAdmin(w, k); return;
        default:
            if (auto it = autres_.find(static_cast<uint8_t>(k.ordre)); it != autres_.end() && it->second) it->second(w, k);
            return;
    }
}

void Partie::mort(GameWorld& w) {
    Player& p = w.player();
    const Vec2 at = solConnu_ ? dernierSol_ : p.feet();
    if (etat.sac.retirer("plume", 1)) {
        // The phoenix feather: she rises where she stood, with one heart; no life is lost.
        const Forme fell = p.forme();
        p.spawn(w, at, p.facing < 0.0f, true);
        // Étape 3: fallen in a form where Nova herself has no room (a pipe, with no ground of hers known): that form again.
        if (fell != Forme::Nova && w.physics().overlapsSolid(p.box, p.moveOptions()) && p.takeForme(w, fell, true))
            w.emit(formeInfo(fell).id, "forme");
        p.setInvulnerable(2.5f);  // as GameWorld::practiceRespawnNow: what felled her may still stand there
        p.health = 1;
        w.particles().emit("heal_hearts", p.center(), 1.0f);
        dire(w, "La Plume du phénix te relève, avec un cœur.", 3.4f);
        modifie_ = true;
        return;
    }
    --etat.vies;
    etat.sante = 0;  // every heart at the next arrival
    if (etat.vies > 0) {
        etat.annonce = 1;
        suite_ = Suite::Balise;
    } else {
        // The last life: the bag stays where she fell, half the purse is lost, and she wakes at the Seuil.
        etat.camp = false;  // a portable balise set does not outlive it
        Chute c;
        c.x = at.x;
        c.y = at.y;
        for (Pile& pile : etat.sac.cases) {
            if (!pile.vide()) c.piles.push_back(pile);
            pile = {};
        }
        if (!c.piles.empty()) {
            // A bag already lies at this very place: one object in the world for both, so one bag.
            const auto same = std::find_if(etat.chutes.begin(), etat.chutes.end(), [&](const Chute& o) { return o.id() == c.id(); });
            if (same != etat.chutes.end()) {
                c.piles.insert(c.piles.end(), same->piles.begin(), same->piles.end());
                etat.chutes.erase(same);
            }
            if (etat.chutes.size() >= kChutesMax) {
                // Too many bags waiting: the oldest joins this one (nothing is ever lost).
                for (const Pile& old : etat.chutes.front().piles) c.piles.push_back(old);
                etat.chutes.erase(etat.chutes.begin());
            }
            etat.chutes.push_back(std::move(c));
        }
        etat.bourse /= 2;
        etat.vies = kViesDepart;
        etat.annonce = 2;
        suite_ = Suite::Seuil;
    }
    modifie_ = true;
}

void Partie::apresPas(GameWorld& w, const InputFrame& f) {
    Player& p = w.player();
    p.lanterne = etat.sac.compte("lanterne") > 0;  // bought, lent to a chest, lost with the bag: display only
    regleCoeurs(w);
    if (etat.sac.taille() > capaciteSac() && etat.sac.resserrer()) modifie_ = true;  // a slot « en trop » emptied goes
    if (base) base->retenter(w);  // a guardian's reward the full bag refused: it comes once two slots are free, lent ones too
    if (p.alive()) convertirFragments(w);  // the ones a bag taken back brought, or a save kept
    if (const int s = w.stats().shards; s != eclatsVus_) {
        gagnerEclats(w, s - eclatsVus_);
        eclatsVus_ = s;
    }
    if (p.alive() && p.grounded() && tientNova(w, p)) {
        dernierSol_ = p.feet();
        solConnu_ = true;
    }
    if (p.alive() && suite_ == Suite::Aucune && p.health > 0 && p.health != (etat.sante > 0 ? etat.sante : p.maxHealth())) {
        etat.sante = p.health;
        modifie_ = true;
    }
    // The Boussole des secrets runs down with the world's steps; what is left is kept every ten seconds.
    if (etat.boussole > 0) {
        if (--etat.boussole == 0) dire(w, "La boussole des secrets s'est arrêtée.");
        if (etat.boussole % (10 * kSimHz) == 0) modifie_ = true;
    }
    // The life is lost when she falls, not when the fall ends: leaving meanwhile saves nothing of it.
    if (p.state() == PlayerState::Dead && !mourante_ && suite_ == Suite::Aucune) {
        mourante_ = true;
        mort(w);
    } else if (p.alive()) {
        mourante_ = false;
    }
    // The quick object: Haut + Interagir, when nothing stands there to interact with.
    haut_ = f.moveY <= -64 || held(f, Action::MoveUp);
    if (!(f.command & InputFrame::kCommandStill) && pressed(f, Action::Interact) && (f.moveY <= -64 || held(f, Action::MoveUp)) && p.alive() &&
        !w.nearestInteractable() && !etat.rapide().empty() && suite_ == Suite::Aucune && !p.formes().wheel &&
        !(f.released & (1u << InputFrame::kFormBit)))  // nor in the step that closes the wheel: its direction was the wheel's
        utiliserBarre(w, etat.choisie);
    apresPasVif(w);  // last: the gust moves the creatures once their step is over
    // What the world itself did to her powers during this step, set against what she carried as the last one ended.
    std::vector<std::string> ici;
    for (const auto& pw : p.powers()) ici.push_back(pw->id());
    // Given (an event, a trial that lends one): found and chosen, or the next change would take it away — one found
    // and put away included, which the world hands her again.
    for (const std::string& id : ici)
        if (!contient(portes_, id) && (!contient(trouves, id) || !contient(equipes, id))) {
            if (!contient(trouves, id)) {
                trouves.push_back(id);
                pretes_.push_back(id);
            }
            if (!contient(equipes, id)) equipes.push_back(id);
            modifie_ = true;
        }
    // Taken back (a loan that ends): no longer chosen, or the next change would give it again; no longer found either
    // when only the world's hand had given it.
    for (const std::string& id : portes_)
        if (!contient(ici, id) && contient(equipes, id)) {
            std::erase(equipes, id);
            if (contient(pretes_, id)) std::erase(trouves, id);
            std::erase(pretes_, id);
            pretA_.erase(id);
            modifie_ = true;
        }
    // What is left of the cooldown of a power put away goes down as a carried one's does: not while Nova is gone, nor
    // in a step that stood still (a hit-stop).
    if (p.alive() && p.state() != PlayerState::Respawn && !w.frozenStep())
        for (auto& [id, left] : pretA_) left = std::max(0.0f, left - kSimDt);
    if (accorder(w) && attendu_) {
        attendu_ = false;
        dire(w, "Tes pouvoirs sont prêts.");
    }
    portes_.clear();
    for (const auto& pw : p.powers()) portes_.push_back(pw->id());
}

}  // namespace cosmic::outremonde
