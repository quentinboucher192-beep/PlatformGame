#pragma once

// L'Outremonde, étape 2 (docs/OUTREMONDE.md « Vies et objets »): the rules of a visit that the campaign does not have —
// hearts (3, up to 10), lives (5, up to 9, one more every 100 shards picked up), the purse, the bag, the objects used,
// the chests opened, the shops. `Etat` is what the save keeps of them (Save::objets); `Partie` is held by the world of a
// visit (GameWorld::outremonde) and stepped with it: every choice of the player reaches it through the input of a step
// (InputFrame::command, game/outremonde/Commande.h), never from the interface alone.

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "game/outremonde/Commande.h"
#include "game/outremonde/Objets.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Vif.h"

namespace cosmic {
class CheckpointEntity;
class Enemy;
class GameWorld;
}

namespace cosmic::outremonde {

class Base;

inline constexpr int kViesDepart = 5;
inline constexpr int kViesMax = 99;  // at 99, Nova wears the crown of stars (om_couronne), whatever her form
inline constexpr int kCoeursDepart = 3;
inline constexpr int kCoeursMax = 10;        // the cap before any guardian (2.203: each den beaten raises it)
inline constexpr int kCoeursParAntre = 5;    // what a den beaten adds to the cap
inline constexpr int kCoeursPlafond = 50;    // never more, whatever the world holds
inline constexpr int kEclatsParVie = 100;
inline constexpr int kFragmentsParCoeur = 4;
inline constexpr int kBourseMax = 999999;
inline constexpr int kBarre = 5;  // slots of the bar of objects

/// The bag left on the ground where Nova lost her last life, waiting to be taken back.
struct Chute {
    float x = 0.0f, y = 0.0f;  // her feet
    std::vector<Pile> piles;
    std::string id() const;    // of its object in the world (its place)
};

struct Etat {
    int vies = kViesDepart;
    int bourse = 0;        // shards to spend
    int64_t ramasses = 0;  // shards ever picked up: a life every kEclatsParVie, whatever was spent
    int coeurs = 0;        // hearts made of four fragments (the crystal hearts taken are in Save::taken)
    int sante = 0;         // the hearts she had when last seen (0: all of them): leaving or « Recommencer » heals nothing
    /// The bar of objects (docs/OUTREMONDE.md « La barre d'objets »): an object pinned per slot (empty: none), kept while
    /// none are left; keys 1 to 5 use a slot, Haut + Interagir the chosen one. Slot 0 is the quick object of before 2.206.
    std::array<std::string, kBarre> barre{};
    int choisie = 0;  // the slot Haut + Interagir uses
    const std::string& rapide() const { return barre[static_cast<size_t>(choisie)]; }
    bool remplir = false;  // a save of before the bar: the scene pins the bag's usable objects once (never saved)
    Conteneur sac{kSacCases};
    int capacite = kSacCases;  // the bag's own slots: 24 and 6 a pocket, 48 at most (a passing bonus is Partie's)
    std::vector<Chute> chutes;
    /// What the next arrival tells: 1 a life lost, 2 the last life lost (back to the Seuil), 3 a stone of return.
    int annonce = 0;
    bool auSeuil = false;  // the next arrival is at the Seuil, whatever the last balise (a stone of return)
    std::vector<std::string> cartes;  // the regions whose map was read: their rooms show on the pause map (not the hidden ones)
    std::vector<std::string> boutiques;  // the shops she opened once (their ids): a keeper stops sending her there
    int boussole = 0;                    // a Boussole des secrets at work: the steps of the simulation it has left (kBoussolePas at first)
    bool camp = false;                // a portable balise is set: the next arrival is there, once
    /// The balise the next arrival is at (key « voyage »): there between the order (Ordre::Voyager) and the arrival only.
    std::string voyage;
    /// 2.212, le mode admin (key « admin »): the rank of the room the next arrival is at (Ordre::Admin), -1 none.
    int admin = -1;
    /// 2.220 (key « rejouer »): with `admin`, its guardians fought again (Outremonde.h apply: the save keeps them beaten).
    bool rejouer = false;
    /// 2.232, le mode admin (key « essaiFormes »): every playable form for her visits, for an administrator's account only
    /// (GameScene::outremondeStart); the save keeps the forms she won.
    bool essaiFormes = false;
    /// Simulation 50, la Forge noyée (key « combinaison »): the lava suit was found, for good (game/player/LavaSuit.h). Never
    /// in the bag: what gives it (a chest, a shop) sets this.
    bool combinaison = false;
    /// 2.242, la Forge noyée (key « lanterneBraise »): the ember lantern was found, for good: under the lava, Nova's light
    /// reaches about 15 tiles instead of 5 (Player::lanterneBraise; display only). Never in the bag either.
    bool lanterneBraise = false;
    float campX = 0.0f, campY = 0.0f; // her feet when she set it

    Json toJson() const;
    /// A damaged or hostile key gives what can be read of it; none (a save of the step before): the state of a first
    /// visit, with the `shards` already taken in the purse.
    static Etat fromJson(const Json& j, int shards);
    bool operator==(const Etat& o) const { return toJson() == o.toJson(); }
};

/// The subtitle of « Ta carte s'enrichit »: « Pause › Carte : voyager (Les Racines suspendues) ». The regions are joined by
/// a comma, the tools (lots 2 and 3) by « · »: commas everywhere would cut two regions won at once inside the brackets.
std::string annonceCarte(const std::vector<std::string>& regions);

class Partie {
public:
    /// 2.236: the room holding `p`, walls included (none: outside every room of this file): the reach of a quake.
    std::optional<Rect> salleOu(Vec2 p) const {
        const int s = salles_.roomAt(p);
        if (s < 0) return std::nullopt;
        return salles_.rooms[static_cast<size_t>(s)].rect;
    }
    /// The rooms of this world (the pause map: the hidden ones found shown with their gold gem).
    const Layout& salles() const { return salles_; }
    /// What the scene has to do once the step is over (the world of a visit is made again from the save).
    enum class Suite { Aucune, Balise, Retour, Seuil };  // the last balise (a life lost), the Seuil once (a stone), the Seuil (no life left)
    using Ordonne = std::function<void(GameWorld&, Commande)>;

    Etat etat;
    /// The rooms she entered, the scene's own (Save::visited), read only: what the Boussole des secrets leaves aside.
    /// Null (a world without a scene): none.
    const std::set<std::string>* visitees = nullptr;

    explicit Partie(const Catalogue& c = Catalogue::jeu()) : cat_(c) {}
    const Catalogue& catalogue() const { return cat_; }
    /// The visit starts: `receptacles` crystal hearts were taken on the visits before.
    void demarrer(GameWorld& w, int receptacles);
    /// stepWorld: the order of this step's input, then what the step made (shards picked up, a death).
    void ordre(GameWorld& w, uint32_t command);
    void apresPas(GameWorld& w, const InputFrame& f);
    /// Up was held in the step before (the base's hand gives way: Haut + Interagir is the quick object's).
    bool hautTenu() const { return haut_; }
    /// The orders of another step of the plan (Ordre::Base…, Ordre::Compagnons…): `premier` to `dernier` go to `f`.
    void surOrdre(Ordre premier, Ordre dernier, Ordonne f);

    int coeursMax() const;
    /// The cap of the hearts: kCoeursMax, and kCoeursParAntre more for each den beaten (by the save, then during this
    /// visit: victime), kCoeursPlafond at most. A heart taken past it becomes a life.
    int plafondCoeurs() const;
    /// A passing bonus of bag slots (étape 5: Ondine while she follows Nova), 0 to take it back; called from the
    /// simulation (an entity's step, an order), never from the interface. The bag takes things in up to
    /// capaciteSac(); when the bonus goes, the slots over it stay while they hold something (taken out or used, nothing
    /// goes in), then go.
    void bonusCases(int n);
    int bonusCases() const { return bonus_; }
    /// Etat::capacite and the bonus, kSacMax at most.
    int capaciteSac() const;
    /// The name of the region holding this point of the world (empty outside every room).
    std::string regionDe(Vec2 at) const;
    int versVie() const { return static_cast<int>(etat.ramasses % kEclatsParVie); }
    Suite suite() const { return suite_; }
    /// True once after anything of `etat` changed (the scene writes the save).
    bool prendModifie();
    void marquer() { modifie_ = true; }
    /// The last notice given to the player (a purchase refused, an object used), and how many there were: the screens
    /// that stop the world show it themselves.
    const std::string& avis() const { return avis_; }
    int avisCompte() const { return avisCompte_; }

    // ------------------------------------------------------------------ what the objects of the world call
    /// Shards found (a shard, a chest): the purse and the count toward the next life.
    void gagnerEclats(GameWorld& w, int n);
    /// An object found: into the bag (shards into the purse). Returns what did not fit.
    /// 2.242: the upgrades worn at once and kept for good, never in the bag (the lava suit, the ember lantern).
    /// 2.244: an armour's plan too, learned at once (Vif::plans).
    static bool portee(const std::string& id) { return id == "combinaison" || id == "lanterne_braise" || armureDuPlan(id) != Armure::Count; }
    int donner(GameWorld& w, const std::string& id, int n);
    /// The bag holds a key for a chest of this kind (« bois », « fer », « cristal »): it is used. False: none.
    bool ouvrir(GameWorld& w, const std::string& sorte);
    /// The key a chest of this kind asks for ("" when unknown).
    static std::string cle(const std::string& sorte);
    /// Nova stands at a shop (its place in the catalogue's list): « Acheter » is accepted there only.
    void pres(GameWorld& w, int boutique);
    bool aLaBoutique(const GameWorld& w, int boutique) const;
    /// She opens this shop (Interagir at its keeper): kept, so that no other keeper sends her there any more.
    void entrer(GameWorld& w, int boutique);
    /// The Boussole des secrets at work: how near the nearest hidden room she never entered is, 0 (none within
    /// kBoussolePortee, or no compass at work) to 1 (at its wall). The room she stands in is found.
    float boussoleSignal(const GameWorld& w) const;
    /// What the keeper of this shop says of a shop she never opened ("" when none: all opened, or none to name).
    std::string renvoi(int boutique) const;
    /// A bag left on the ground was taken back: what fits returns to the bag. True when nothing of it is left.
    bool reprendre(GameWorld& w, const std::string& chute);
    /// Etat::chutes changed inside the world (a bag dropped): the scene has nothing to rebuild, the object is told.
    Conteneur* conteneur(uint8_t lequel);
    /// « Utiliser » for an object whose use belongs to another step (étape 5: « friandise »): true when it was used (one
    /// leaves the pile); `avis` is told to the player either way. Never set: such an object is not used.
    std::function<bool(GameWorld&, const Objet&, std::string& avis)> autreUsage;
    /// Why another step's object must not be sold to her now ("": it may) — étape 5: a second niche, a whistle with
    /// nobody to call. Asked by acheter(), which says it and keeps the shards.
    std::function<std::string(GameWorld&, const Objet&)> autreRefus;
    /// The chest open in front of Nova (étape 4), none in this step.
    Conteneur* coffreOuvert = nullptr;
    /// Étape 4 (game/outremonde/Base.h): the plot of the Seuil and its furniture; its orders are 16 to 31.
    std::shared_ptr<Base> base;
    /// How many of an object she owns: her bag and every chest of her base (what a shop refuses to sell twice).
    int possede(const std::string& id) const;

    // ------------------------------------------------------------------ the powers (docs/OUTREMONDE_POUVOIRS.md)
    /// The powers: found (in the order found; an order names one by its rank here), chosen by the player to be carried,
    /// and all those the tablets of this world give. Nova carries the choice from the first moment nothing is gained by
    /// it (accorder): her feet on the ground, no power put away still in use.
    std::vector<std::string> trouves, equipes, tablettes;
    bool trouve(const std::string& id) const;
    /// A tablet's power is found, and chosen when a slot is free. False: found, every slot taken.
    bool trouver(GameWorld& w, const std::string& id);
    /// A choice waits for the ground (the tab says so).
    bool pouvoirsEnAttente() const { return aAccorder_ && attendu_; }
    /// demarrer() read what Nova carries: `equipes` is the choice from here (the scene saves it from here only).
    bool demarree() const { return demarree_; }

    // ------------------------------------------------------------------ the vif and the armours (written in Vif.cpp)
    Vif vif;  // what the save keeps of it (Save::vif)
    /// A save from before the vif: the rooms entered and the guardians beaten are paid, once. `bati`: the level as built.
    void reprendreVif(GameWorld& w, const LevelData& bati, const std::set<std::string>& visitees, const std::set<std::string>& pris);
    /// A creature is beaten (GameWorld::onEnemyKilled).
    void victime(GameWorld& w, const Enemy& e);
    /// A blow on Nova (Player::hurt): what is left of it for the hearts.
    int prendCoup(GameWorld& w, int degats);
    /// Nova hurt a creature (GameWorld::noteEnemyDamaged).
    void coupPorte(GameWorld& w, const Enemy& e);
    int prixVif(Commande k) const;
    /// Why this order would be refused ("": accepted): the order and the panel ask the same function.
    std::string refusVif(const GameWorld& w, Commande k) const;
    bool presBalise(const GameWorld& w) const;
    /// The lit balise Nova stands near (null: none): what presBalise() asks.
    const CheckpointEntity* balisePres(const GameWorld& w) const;

    // ------------------------------------------------------------------ the travel between balises (written in Voyage.cpp)
    // docs/OUTREMONDE_VOYAGE.md. No right is written « unlocked »: each is read again from what the save keeps (the
    // guardians beaten in `taken`, the balises touched). The order and the screen ask the same function (refusVoyage).
    struct Relais {  // a balise of the world as built (the Seuil's own is not one: the Seuil is a destination itself)
        std::string id, region;
        int salle = -1;
        Vec2 pieds;
    };
    struct Antre {  // a room « gardien » and its guardians: all of them beaten opens its region
        std::string region;
        std::vector<std::string> gardiens;
        bool battu = false;  // by the save: opens the travel at the next visit
        std::set<std::string> tombes;  // its guardians fallen, by the save and during this visit (the hearts' cap)
    };
    static constexpr int kVersSeuil = 0xFFFF;
    /// Save::balises: the names of the balises touched, the last one she stood at at the end.
    std::vector<std::string> balises;
    /// The network of the world as built (before the save takes the beaten guardians out), the balises touched; a save of
    /// 2.191 to 2.197 (no key « balises »): those of the rooms entered, its checkpoint last.
    void lireReseau(const LevelData& bati, const Layout& l, const Save& s, bool essai = false);
    void lireGardiens(const std::set<std::string>& pris);
    const std::vector<Relais>& reseau() const { return reseau_; }
    const std::vector<Antre>& antres() const { return antres_; }
    /// The rank of a balise in the network (-1: not one of it).
    int rangDe(const std::string& id) const;
    bool touchee(int rang) const;
    const std::string& regionSeuil() const { return regionSeuil_; }
    bool voyageGagne() const;                             // a den beaten, anywhere
    bool voyageFerme() const;                             // nothing is written during this visit: every travel is refused
    bool regionAntre(const std::string& region) const;    // this region has a den
    bool regionOuverte(const std::string& region) const;  // a den beaten here; the Seuil's region: voyageGagne()
    bool derniereDeSaRegion(int rang) const;              // no name of the same region after it in `balises`
    /// 2.24x: a teleporter stands on the plot of the base (made at the workbench from the Amiral's plan): from the Seuil,
    /// every balise touched in a region still closed, not only its last one.
    bool teleporteur() const;
    /// A balise touched that the travel can reach (its region open, its last balise, or the base's teleporter).
    bool joignable(int rang) const { return touchee(rang) && (regionOuverte(reseau_[static_cast<size_t>(rang)].region) || derniereDeSaRegion(rang) || teleporteur()); }
    /// Why this destination is refused whatever Nova does ("": it is not); `duSeuil`: she would leave from the Seuil.
    std::string refusDestination(int rang, bool duSeuil) const;
    /// Why the order would be refused now ("": accepted).
    std::string refusVoyage(const GameWorld& w, int rang) const;
    /// Nova could leave from where she stands (a lit balise, the Seuil), and is in the Seuil's room.
    bool auDepart(const GameWorld& w) const;
    bool dansSeuil(const GameWorld& w) const;
    /// The mark of a travel (Etat::voyage), checked again: the balise she arrives at, null (and the mark dropped) when
    /// it is refused — a file changed by hand goes nowhere.
    const Relais* arrivee();
    /// She stands at this balise: its name goes last. Not one of the network (the Seuil's, an unknown name): nothing.
    void noterBalise(const std::string& id);
    /// The plates that would take a blow now, in the form Nova is in.
    int plaquesVisibles(const GameWorld& w) const;
    uint32_t marque() const { return marque_; }
    float marqueReste() const { return static_cast<float>(marqueReste_) / 120.0f; }
    int marqueCoups() const { return coups_; }
    const VifVue& vue() const { return vue_; }
    /// The notices given once for all, kept until the scene shows them (never while the messages are not drawn).
    const std::vector<std::string>& avisGardes() const { return avisGardes_; }
    /// The first one was shown.
    void avisGardeMontre();

private:
    bool utiliser(GameWorld& w, uint8_t conteneur, int slot);
    void epingler(int slot, int sacSlot);          // the bag slot's object pinned in the bar's slot (255: emptied)
    void utiliserBarre(GameWorld& w, int slot);   // the object pinned there, from the bag (none left: said)
    void ordreBarre(GameWorld& w, Commande k);
    bool acheter(GameWorld& w, int boutique, int article);
    /// A region's map shows something: the region holds more than one room that is not hidden.
    bool aMontrer(const std::string& region) const;
    /// A hidden room she never entered (nor stands in, at `at`); `region` "": of any region.
    bool cacheeATrouver(const Room& r, Vec2 at, const std::string& region) const;
    void dire(GameWorld& w, const std::string& text, float duration = 2.6f);
    /// The answer to an order given many times on a screen that stops the world: the messages do not age there, so it
    /// takes the place of the answer before.
    void repondre(GameWorld& w, const std::string& text);
    /// The notice for the screens alone: nothing over the world (the tab « Pouvoirs », many answers in one pause).
    void noter(const std::string& text);
    void porter(GameWorld& w, int rang, bool oui);
    /// True: what Nova carries is the choice.
    bool accorder(GameWorld& w);
    void mort(GameWorld& w);
    void regleCoeurs(GameWorld& w);
    void regleSac();
    /// Four fragments of the bag make a heart, for good; a life once she has every heart (at 99 lives they stay).
    void convertirFragments(GameWorld& w);

    const Catalogue& cat_;
    std::map<uint8_t, Ordonne> autres_;
    Suite suite_ = Suite::Aucune;
    bool modifie_ = false;
    std::string avis_;
    int avisCompte_ = 0;
    std::string reponse_;   // the last one of repondre()
    int receptacles_ = 0;   // crystal hearts taken, this visit's included
    int bonusAttendu_ = 0;  // Player::bonusHealth as set at the last step
    int eclatsVus_ = 0;     // RunStats::shards at the last step
    bool haut_ = false;     // Up held in the last step (hautTenu)
    bool mourante_ = false; // Nova was seen dying: her disappearance is a life lost
    Layout salles_;         // the rooms of this world (a region's map names the region she stands in)
    Vec2 dernierSol_{};     // her feet the last time she stood on the ground
    bool solConnu_ = false;
    int bonus_ = 0;         // slots lent to the bag (not saved: whoever lends them says so at each visit)
    int boutique_ = -1;
    float boutiqueA_ = -1.0f;  // world time she was last seen there
    bool demarree_ = false;
    bool aAccorder_ = false;   // the choice of powers changed: Nova takes it at the first safe moment
    bool attendu_ = false;     // the player was told to wait: said when it is done
    std::map<std::string, float> pretA_;  // what is left of the cooldown of a power put away, in seconds
    std::vector<std::string> portes_;     // what Nova carried as the last step ended: what the world gives or takes back since
    std::vector<std::string> pretes_;     // found because the world gave them, not on a tablet: no longer found once taken back

    // The vif (Vif.cpp). Its state here is the visit's only, never saved.
    void demarrerVif(GameWorld& w);
    void apresPasVif(GameWorld& w);
    void ordreVif(GameWorld& w, Commande k);
    void ordreVoyage(GameWorld& w, Commande k);
    void ordreAdmin(GameWorld& w, Commande k);
    int salleDe(const GameWorld& w) const;
    std::vector<Relais> reseau_;
    std::vector<Antre> antres_;
    std::map<std::string, int> rangs_;       // a balise's name -> its rank in reseau_
    std::vector<uint8_t> sortes_;            // room by room: 1 the Seuil, 2 a den
    std::string regionSeuil_;
    bool sansSauvegarde_ = false;            // Save::newer, the trial: nothing is written during this visit
    void garderAvis(const std::string& text);
    void gagnerPoints(GameWorld& w, int n, int tarif, const Vec2* ou);
    void reposer();
    void souffler(GameWorld& w);
    void rendrePlaque(GameWorld& w);
    int salle_ = -1;            // the last room Nova was in
    bool depuisSeuil_ = false;  // the visit started at the Seuil: its balise repairs nothing
    std::string baliseVue_;
    bool souffle_ = false;      // the Ramure's gust waits for the end of the step
    Vec2 souffleOu_{};          // where the plate broke: the Plume may have raised her elsewhere since
    // 2.244, the armours of the regions (Vif.cpp « the effects »): what waits for the end of the step, then what lasts.
    std::vector<Armure> attente_;  // the effects of the blow of this step (the Ramure's gust apart)
    uint32_t frappeur_ = 0;        // the creature that struck (0: none known)
    void effet(GameWorld& w, Armure a);
    void durer(GameWorld& w);
    void blesser(GameWorld& w, Enemy& e, Vec2 from);
public:
    struct Petale {
        Vec2 pos;
        uint32_t cible = 0;
    };
    struct Durables {           // the steps left of each, 0: over
        int tison = 0, conque = 0, halo = 0, croute = 0, eclair = 0;
        Vec2 eclairOu{};
        uint32_t enlisee = 0;   // the creature the Croûte holds (display)
        Rect flaque{};          // the Tison's pool
        Vec2 conqueOu{};
        std::vector<Petale> petales;
        std::map<uint32_t, int> touches;  // the Halo and the Tison: a creature's last hit (step count), once a second each
        int pas = 0;                       // steps since the visit began (the clock of `touches`)
    };
    const Durables& durables() const { return durables_; }
    /// Where the Halo's shards are now.
    Vec2 halo(const GameWorld& w) const;
    /// 2.244: this armour is shown in the panel: the Racines' two, those of a region of this world, one owned or learned.
    bool armureMontree(Armure a) const;
    /// The name of a region of this world by its id (the id itself when it has none).
    std::string nomRegion(const std::string& id) const;
private:
    Durables durables_;
    uint32_t marque_ = 0;       // uid of the creature marked by the Rancune (0: none)
    int marqueReste_ = 0, coups_ = 0, gardienRepos_ = 0;  // steps left, blows on a guardian, steps before one can be marked again
    std::array<uint32_t, kGardienCoups> gestes_{};        // the gestures counted during the mark; 0: free
    std::vector<std::string> avisGardes_;
    VifVue vue_;
};

}  // namespace cosmic::outremonde
