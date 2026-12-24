// L'Outremonde, étape 5, « La niche et les deux objets de compagnon » (docs/OUTREMONDE.md): the niche of the base, the
// collar and the whistle — bought, put down, used, refused when of no use, kept by the save — with the rules of the
// world alone, as the scene sets them up (ui/screens/OutremondeCompagnons.h). Their screen: test_…_niche_ecran.cpp.

#include <algorithm>
#include <cstdio>
#include <memory>
#include <set>

#include "engine/audio/AudioSystem.h"
#include "engine/core/I18n.h"
#include "engine/resources/ResourceManager.h"
#include "game/companion/Companion.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/outremonde/Base.h"
#include "game/outremonde/BaseMonde.h"
#include "game/outremonde/Commande.h"
#include "game/outremonde/Compagnons.h"
#include "game/outremonde/Niche.h"
#include "game/outremonde/Objets.h"
#include "game/outremonde/ObjetsMonde.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "tests/TestFramework.h"
#include "ui/screens/OutremondeCompagnons.h"

using namespace cosmic;
using outremonde::Appel;
using outremonde::Base;
using outremonde::Catalogue;
using outremonde::Commande;
using outremonde::Partie;
using outremonde::Role;
using outremonde::Save;
using outremonde::Worker;

namespace {
constexpr float kDt = 1.0f / 120.0f;

ContentDatabase& content() {
    static ContentDatabase c;
    static bool loaded = false;
    if (!loaded) {
        c.reload();
        loaded = true;
    }
    return c;
}

/// The world as a first visit gets it (a plot added where this world has none yet).
const LevelData& world() {
    static LevelData level = [] {
        std::string err;
        auto l = outremonde::loadLevel(&err);
        if (!l) return LevelData{};
        outremonde::apply(*l, Save{});
        const bool has = std::any_of(l->objects.begin(), l->objects.end(), [](const LevelObject& o) { return o.type == outremonde::kTerrain; });
        if (!has) {
            LevelObject o;
            o.id = "terrain_essai";
            o.type = outremonde::kTerrain;
            o.layer = "gameplay";
            o.rect = Rect{5792.0f, 472.0f, outremonde::kBaseColonnes * outremonde::kBaseCase, outremonde::kBaseRangs * outremonde::kBaseCase};
            l->objects.push_back(std::move(o));
        }
        return *l;
    }();
    return level;
}

/// The player's companions: `along` chosen, every one of `hatched` out of its egg.
Companion profile(const std::string& along, const std::vector<std::string>& hatched, bool shown = true) {
    Companion c;
    for (const std::string& id : hatched) {
        c.choose(id);
        c.hatched = true;
    }
    c.choose(along);
    c.shown = shown;
    return c;
}

/// A visit with its rules, its base and its companions, as GameScene sets it up.
struct Visite {
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    std::shared_ptr<Partie> p;
    Base* b = nullptr;
    Save save;
    Companion c;
    OutremondeCompanions om;
    outremonde::Layout layout;

    explicit Visite(Companion who, const Json& companions = nullptr) : p(std::make_shared<Partie>(Catalogue::jeu())), c(std::move(who)) {
        res.init(nullptr, &audio);
        w = std::make_unique<GameWorld>(WorldServices{res, audio, content(), nullptr, 0.0f, 1.0f}, WorldMode::Play);
        CHECK(w->load(world()));
        w->setTraining(true);
        w->outremonde = p;
        p->base = Base::creer(*p, nullptr, world());
        b = p->base.get();
        b->etat.vue = true;  // the first visit's sentence already said (as test_outremonde_base.cpp's Visite): it holds the hand back
        p->demarrer(*w, 0);
        layout = outremonde::Layout::of(world());
        if (!companions.is_null()) save.companions = outremonde::CompanionsSave::fromJson(companions);
        om.start(*w, c, c.hatched && c.shown, save);
        p->etat.bourse = 100000;
    }
    void step(int n = 1, InputFrame f = {}) {
        for (int i = 0; i < n; ++i) {
            stepWorld(*w, f, kDt);
            om.step(*w, layout, save);
        }
        om.update(*w, 0.0f);
    }
    void order(Commande k) {
        InputFrame f;
        f.command = k.surPlace().pack();
        step(1, f);
    }
    void press(Action a) {
        PlayerInput in;
        in.pressed[static_cast<int>(a)] = true;
        in.held[static_cast<int>(a)] = true;
        step(1, InputFrame::fromPlayerInput(in));
    }
    /// The bag slot holding an object (-1: none), one of it put in first when asked.
    int slot(const std::string& id, bool add = true) {
        if (add) CHECK(p->etat.sac.ajouter(p->catalogue(), id, 1) == 0);
        for (int i = 0; i < p->etat.sac.taille(); ++i)
            if (!p->etat.sac.cases[static_cast<size_t>(i)].vide() && p->etat.sac.cases[static_cast<size_t>(i)].id == id) return i;
        return -1;
    }
    /// Nova on her plot, in front of the cell (x, 0).
    void sur(int x) {
        const Rect cell = b->caseRect(x, 0);
        w->startAt({cell.center().x, cell.bottom()});
        step(30);
    }
    /// The niche put down at the left of the plot, Nova in front of it.
    void nicher() {
        sur(0);
        order(outremonde::poser(slot(outremonde::kNiche, p->etat.sac.compte(outremonde::kNiche) == 0), 0, 0));
        CHECK(outremonde::niche(*w).has_value());
        step(5);
    }
    /// Nova in front of the Brocante, its shop open (-1: this world has none).
    int brocante() {
        const LevelObject* stall = nullptr;
        for (const LevelObject& o : w->level().objects)
            if (o.type == outremonde::kMarchand && o.propStr("boutique") == "brocante") stall = &o;
        if (!stall) return -1;
        w->startAt({stall->rect.center().x, stall->rect.bottom()});
        step(60);
        press(Action::Interact);
        return p->catalogue().rangBoutique("brocante");
    }
    int article(int shop, const std::string& id) {
        const outremonde::Boutique& br = p->catalogue().boutiques()[static_cast<size_t>(shop)];
        for (size_t i = 0; i < br.articles.size(); ++i)
            if (br.articles[i] == id) return static_cast<int>(i);
        return -1;
    }
    const Worker* along() const { return om.active() ? &om.roles().workers().front() : nullptr; }
    std::string species() const { return along() ? along()->species : std::string(); }
};
}  // namespace

TEST_CASE("outremonde compagnons: niche — the three objects are sold and work; the old save reads the same") {
    const Catalogue& cat = Catalogue::jeu();
    for (const char* id : {outremonde::kNiche, outremonde::kCollier, outremonde::kSifflet}) {
        const outremonde::Objet* o = cat.objet(id);
        CHECK(o != nullptr);
        if (!o) continue;
        CHECK(o->pret);
        CHECK(o->prix > 0);
        CHECK(o->pile == 1);
    }
    CHECK(cat.objet(outremonde::kSifflet)->usage == "sifflet");
    CHECK(cat.objet(outremonde::kNiche)->prix == 120);
    CHECK(cat.objet(outremonde::kCollier)->prix == 300);
    CHECK(cat.objet(outremonde::kSifflet)->prix == 220);
    // A save of before the niche: its treats as they were, no role learnt.
    const Json old = Json::parse(R"({"treats":{"lumi":4,"sylvanox":12}})");
    const outremonde::CompanionsSave s = outremonde::CompanionsSave::fromJson(old);
    CHECK(s.learned.empty());
    CHECK(s.treatsOf("lumi") == 4);
    CHECK(s.worn("lumi") == Role::Eclaireur);
    CHECK(s.toJson() == old);  // written back as it was read: no new key without a collar
    // Collars and roles learnt: kept. Dropped as read: a collar on an unknown kind or on the Mirage; a role without a
    // collar, out of service, the bag's, its own, unknown.
    const Json roles = Json::parse(R"({"treats":{},"colliers":["lumi","sylvanox","pyralis","glacior","aethra","mirage","dragon",4],
        "roles":{"lumi":"healer","sylvanox":"healer","pyralis":"mimic","glacior":"carrier","aethra":"nothing","noyau":"scout","dragon":"scout","confins":7}})");
    const outremonde::CompanionsSave t = outremonde::CompanionsSave::fromJson(roles);
    CHECK(t.collars == std::set<std::string>({"lumi", "sylvanox", "pyralis", "glacior", "aethra"}));
    CHECK(t.learned.size() == 1);
    CHECK(t.worn("lumi") == Role::Soigneur);
    CHECK(t.worn("sylvanox") == Role::Soigneur);
    CHECK(t.worn("pyralis") == Role::Attaquant);
    CHECK(t.worn("glacior") == Role::Gardien);
    CHECK(t.worn("noyau") == Role::Chercheuse);  // no collar: its own role
    CHECK(t.worn("dragon") == Role::None);
    // The whole save: a kind and a sub-key of a later version stay beside what this one writes.
    Save whole = Save::fromJson(Json{{"companions", Json::parse(R"({"treats":{"lumi":3},"colliers":["dragon","lumi"],"roles":{"lumi":"healer","dragon":"scout"},"later":5})")}});
    const Json back = whole.toJson()["companions"];
    CHECK(back["roles"]["lumi"] == "healer");
    CHECK(back["roles"]["dragon"] == "scout");
    CHECK(back["colliers"] == Json::array({"dragon", "lumi"}));
    CHECK(back["later"] == 5);
    whole.companions.learned.clear();
    whole.companions.collars.clear();
    CHECK(!whole.toJson()["companions"]["roles"].contains("lumi"));
    CHECK(whole.toJson()["companions"]["colliers"] == Json::array({"dragon"}));
}

TEST_CASE("outremonde compagnons: niche — put down on the plot, Interact asks for its screen; « Emmener » changes the companion along at once, only there") {
    Visite v(profile("lumi", {"lumi", "sylvanox", "glacior"}));
    CHECK(v.species() == "lumi");
    CHECK(v.om.residents().size() == 3);
    const int mousse = outremonde::rangEspece("sylvanox");
    // No niche yet: the order is refused, wherever she stands.
    v.sur(0);
    v.order(outremonde::emmener(mousse));
    CHECK(v.species() == "lumi");
    CHECK(!v.om.answerGood());
    CHECK(v.om.answers() == 1);
    v.nicher();
    CHECK(outremonde::aLaNiche(*v.w));
    // The hand: Interact in front of it sends the event the scene opens its screen on.
    bool asked = false;
    v.w->eventObserver = [&](const std::string&, const std::string& trigger) { asked = asked || trigger == outremonde::kBaseNiche; };
    v.press(Action::Interact);
    v.step(2);
    CHECK(asked);
    v.w->eventObserver = nullptr;
    // « Emmener »: Mousse along at once, at its own level, with a whole turn to wait; the profile follows.
    v.save.companions.treats["sylvanox"] = outremonde::treatsFor(3);
    v.order(outremonde::emmener(mousse));
    CHECK(v.species() == "sylvanox");
    CHECK(v.om.answerGood());
    if (!v.along()) return;
    CHECK(v.along()->role == Role::Soigneur);
    CHECK(v.along()->level == 3);
    CHECK(v.along()->cooldown >= v.along()->tune.period - 0.1f);
    CHECK(v.c.species == "sylvanox");
    CHECK(v.c.hatchedOf("lumi"));
    CHECK(v.om.residents().size() == 3);
    for (const auto& o : v.om.residents()) CHECK(o.along == (o.species == "sylvanox"));
    // The one already along, one that never hatched, a rank of nothing: refused, nothing changes.
    v.order(outremonde::emmener(mousse));
    CHECK(!v.om.answerGood());
    v.order(outremonde::emmener(outremonde::rangEspece("pyralis")));
    CHECK(!v.om.answerGood());
    v.order(outremonde::emmener(200));
    CHECK(v.species() == "sylvanox");
    // Frimas called: its parry is not ready on arrival (no blow parried by going back and forth).
    v.order(outremonde::emmener(outremonde::rangEspece("glacior")));
    CHECK(v.species() == "glacior");
    CHECK(!v.along()->ready());
    // Away from the niche: refused.
    const Rect plot = v.b->terrainEntier();
    v.w->startAt({plot.right() + 300.0f, plot.bottom()});
    v.step(20);
    CHECK(!outremonde::aLaNiche(*v.w));
    v.order(outremonde::emmener(mousse));
    CHECK(v.species() == "glacior");
    CHECK(!v.om.answerGood());
}

TEST_CASE("outremonde compagnons: niche — a companion left at home comes along from the niche; none hatched, nothing to call") {
    {
        Visite v(profile("lumi", {"lumi", "noyau"}, false));  // hatched, left at home
        CHECK(!v.om.active());
        CHECK(v.om.residents().size() == 2);
        v.nicher();
        v.order(outremonde::emmener(outremonde::rangEspece("noyau")));
        CHECK(v.species() == "noyau");
        CHECK(v.c.species == "noyau");
        CHECK(v.c.shown);
    }
    {
        Visite v(Companion{});  // an egg
        CHECK(v.om.residents().empty());
        v.nicher();
        v.order(outremonde::emmener(0));
        CHECK(!v.om.active());
        CHECK(!v.om.answerGood());
        const int whistle = v.slot(outremonde::kSifflet);
        v.order(Commande::utiliser(outremonde::kSac, whistle));
        CHECK(!v.om.active());
        CHECK(v.p->etat.sac.compte(outremonde::kSifflet) == 1);
    }
}

TEST_CASE("outremonde compagnons: niche — the whistle calls the next hatched companion from anywhere and is never used up; alone, it says so") {
    i18n::setLanguage(Language::French);
    Visite v(profile("lumi", {"lumi", "sylvanox", "confins"}));
    const Rect plot = v.b->terrainEntier();
    v.w->startAt({plot.right() + 400.0f, plot.bottom()});
    v.step(20);
    const int whistle = v.slot(outremonde::kSifflet);
    CHECK(whistle >= 0);
    // In the order of the roles, round and round.
    for (const char* next : {"sylvanox", "confins", "lumi", "sylvanox"}) {
        v.order(Commande::utiliser(outremonde::kSac, whistle));
        CHECK(v.species() == next);
        CHECK(v.c.species == next);
        CHECK(v.p->etat.sac.compte(outremonde::kSifflet) == 1);
        CHECK(v.along()->cooldown >= v.along()->tune.period - 0.1f);
    }
    // Without the whistle, the same order of the niche away from it does nothing (the world checks, not the screen).
    v.p->etat.sac.retirer(outremonde::kSifflet, 1);
    v.order(outremonde::emmener(outremonde::rangEspece("lumi")));
    CHECK(v.species() == "sylvanox");
    // A single hatched companion: the whistle answers with a sentence and stays.
    Visite seul(profile("lumi", {"lumi"}));
    const int w2 = seul.slot(outremonde::kSifflet);
    seul.order(Commande::utiliser(outremonde::kSac, w2));
    CHECK(seul.species() == "lumi");
    CHECK(seul.p->etat.sac.compte(outremonde::kSifflet) == 1);
    CHECK(seul.p->avis().find("sifflet") != std::string::npos);
}

TEST_CASE("outremonde compagnons: niche — a collar is put on a companion for good; it then takes another hatched one's role, or its own back, as often as wanted") {
    Visite v(profile("lumi", {"lumi", "sylvanox", "aethra", "mirage"}));
    v.save.companions.treats["lumi"] = outremonde::treatsFor(4);
    v.om.roles().setLevel("lumi", 4);
    const int healer = outremonde::rangRole(Role::Soigneur), scout = outremonde::rangRole(Role::Eclaireur), striker = outremonde::rangRole(Role::Attaquant);
    const int collar = v.slot(outremonde::kCollier);
    CHECK(collar >= 0);
    // Away from a niche: nothing is put on, no role changes, the collar stays in the bag.
    v.sur(3);
    v.order(outremonde::equiper());
    v.order(outremonde::apprendre(healer));
    CHECK(v.along()->role == Role::Eclaireur);
    CHECK(v.save.companions.collars.empty());
    CHECK(v.p->etat.sac.compte(outremonde::kCollier) == 1);
    v.nicher();
    // Without a collar on: no other role, even with one in the bag.
    CHECK(outremonde::peutApprendre(*v.w, v.om.roles(), v.save.companions, healer) == Appel::SansCollier);
    v.order(outremonde::apprendre(healer));
    CHECK(v.along()->role == Role::Eclaireur);
    CHECK(!v.om.answerGood());
    // The collar put on Lumi: gone from the bag, Lumi's for good; a second time is refused.
    CHECK(outremonde::peutEquiper(*v.w, v.om.roles(), v.save.companions) == Appel::Fait);
    (void)v.p->prendModifie();
    v.order(outremonde::equiper());
    CHECK(v.om.answerGood());
    CHECK(v.save.companions.collars.count("lumi") == 1);
    CHECK(v.p->etat.sac.compte(outremonde::kCollier) == 0);
    CHECK(v.p->prendModifie());
    CHECK(v.along()->role == Role::Eclaireur);  // nothing else changes yet
    v.slot(outremonde::kCollier);
    CHECK(outremonde::peutEquiper(*v.w, v.om.roles(), v.save.companions) == Appel::DejaEquipe);
    v.order(outremonde::equiper());
    CHECK(v.p->etat.sac.compte(outremonde::kCollier) == 1);
    // The role it has, a role no hatched companion has, the bag's role, the copy's, a rank of nothing: refused.
    CHECK(outremonde::peutApprendre(*v.w, v.om.roles(), v.save.companions, scout) == Appel::DejaCeRole);
    CHECK(outremonde::peutApprendre(*v.w, v.om.roles(), v.save.companions, striker) == Appel::SansMaitre);
    CHECK(outremonde::peutApprendre(*v.w, v.om.roles(), v.save.companions, outremonde::rangRole(Role::Porteuse)) == Appel::PasAppris);
    CHECK(outremonde::peutApprendre(*v.w, v.om.roles(), v.save.companions, outremonde::rangRole(Role::Copieur)) == Appel::PasAppris);
    for (const int r : {striker, scout, outremonde::rangRole(Role::Porteuse), 99}) v.order(outremonde::apprendre(r));
    CHECK(v.along()->role == Role::Eclaireur);
    CHECK(!v.om.answerGood());
    // Mousse's role: Lumi heals from now on, at its own level, after a whole turn.
    v.order(outremonde::apprendre(healer));
    CHECK(v.om.answerGood());
    CHECK(v.along()->species == "lumi");
    CHECK(v.along()->role == Role::Soigneur);
    CHECK(v.along()->level == 4);
    CHECK(v.along()->cooldown >= v.along()->tune.period - 0.1f);
    CHECK(v.save.companions.learned["lumi"] == "healer");
    // It really heals: a heart lost comes back after its turn.
    Player& nova = v.w->player();
    nova.health = std::max(1, nova.health - 1);
    const int hurt = nova.health;
    v.step(static_cast<int>((v.along()->tune.period + 2.0f) * 120.0f));
    CHECK(nova.health == hurt + 1);
    // Its own role back, then Mousse's again: for nothing, as often as she likes — each time a whole turn to wait.
    v.order(outremonde::apprendre(scout));
    CHECK(v.om.answerGood());
    CHECK(v.along()->role == Role::Eclaireur);
    CHECK(v.save.companions.learned.count("lumi") == 0);
    CHECK(v.save.companions.collars.count("lumi") == 1);
    v.order(outremonde::apprendre(healer));
    CHECK(v.along()->role == Role::Soigneur);
    CHECK(v.along()->cooldown >= v.along()->tune.period - 0.1f);
    CHECK(v.p->etat.sac.compte(outremonde::kCollier) == 1);  // the one bought ahead is still there
    // Ondine may wear one and learn a role, then take her own back (the bag's, taught to nobody else).
    v.order(outremonde::emmener(outremonde::rangEspece("aethra")));
    CHECK(v.species() == "aethra");
    v.order(outremonde::equiper());
    CHECK(v.save.companions.collars.count("aethra") == 1);
    CHECK(v.p->etat.sac.compte(outremonde::kCollier) == 0);
    v.order(outremonde::apprendre(healer));
    CHECK(v.along()->role == Role::Soigneur);
    v.order(outremonde::apprendre(outremonde::rangRole(Role::Porteuse)));
    CHECK(v.along()->role == Role::Porteuse);
    // The Mirage has no role of its own yet: no collar for it, the collar stays in the bag.
    v.order(outremonde::emmener(outremonde::rangEspece("mirage")));
    CHECK(v.species() == "mirage");
    v.slot(outremonde::kCollier);
    CHECK(outremonde::peutEquiper(*v.w, v.om.roles(), v.save.companions) == Appel::SansRole);
    v.order(outremonde::equiper());
    CHECK(v.save.companions.collars.count("mirage") == 0);
    CHECK(v.p->etat.sac.compte(outremonde::kCollier) == 1);
    CHECK(v.along()->role == Role::None);
}

TEST_CASE("outremonde compagnons: niche — Ondine called away: what her slots hold stays in the bag, and she lends them again when she comes back") {
    Visite v(profile("aethra", {"aethra", "lumi"}));
    v.step(10);
    CHECK(v.p->capaciteSac() - v.p->etat.capacite == 6);
    // Something in one of the slots she lends.
    const int last = v.p->capaciteSac() - 1;
    v.p->etat.sac.cases[static_cast<size_t>(last)] = outremonde::Pile{"fiole", 2};
    const int whistle = v.slot(outremonde::kSifflet);
    v.order(Commande::utiliser(outremonde::kSac, whistle));
    v.step(10);
    CHECK(v.species() == "lumi");
    CHECK(v.p->capaciteSac() == v.p->etat.capacite);
    CHECK(v.p->etat.sac.compte("fiole") == 2);  // still hers
    v.order(Commande::utiliser(outremonde::kSac, whistle));
    v.step(10);
    CHECK(v.species() == "aethra");
    CHECK(v.p->capaciteSac() - v.p->etat.capacite == 6);
    CHECK(v.p->etat.sac.compte("fiole") == 2);
}

TEST_CASE("outremonde compagnons: niche — the role learnt is kept from a visit to the next, and follows its companion when it is called back") {
    Json kept;
    {
        Visite v(profile("lumi", {"lumi", "glacior"}));
        v.nicher();
        v.slot(outremonde::kCollier);
        v.order(outremonde::equiper());
        v.order(outremonde::apprendre(outremonde::rangRole(Role::Gardien)));
        CHECK(v.along()->role == Role::Gardien);
        kept = v.save.toJson();
        CHECK(kept["companions"]["roles"]["lumi"] == "guardian");
        CHECK(kept["companions"]["colliers"] == Json::array({"lumi"}));
    }
    const Save again = Save::fromJson(kept);
    CHECK(again.companions.worn("lumi") == Role::Gardien);
    Visite v(profile("lumi", {"lumi", "glacior"}), kept["companions"]);
    CHECK(v.species() == "lumi");
    CHECK(v.along()->role == Role::Gardien);
    CHECK(v.along()->ready());  // (as Frimas on arrival in a visit)
    // Called away and back by the whistle: still a guardian.
    const int whistle = v.slot(outremonde::kSifflet);
    v.order(Commande::utiliser(outremonde::kSac, whistle));
    CHECK(v.species() == "glacior");
    v.order(Commande::utiliser(outremonde::kSac, whistle));
    CHECK(v.species() == "lumi");
    CHECK(v.along()->role == Role::Gardien);
    CHECK(!v.along()->ready());
    for (const auto& o : v.om.residents())
        if (o.species == "lumi") CHECK(o.role == Role::Gardien && o.own == Role::Eclaireur && o.collar);
}

TEST_CASE("outremonde compagnons: niche — bought at the Brocante; a second niche, a second whistle, a whistle or a collar with one companion are not sold") {
    {
        Visite v(profile("lumi", {"lumi", "sylvanox"}));
        const int shop = v.brocante();
        if (shop < 0) return;  // a world of before the Brocante
        CHECK(v.p->aLaBoutique(*v.w, shop));
        v.p->etat.sac = outremonde::Conteneur(outremonde::kSacCases);
        for (const char* id : {outremonde::kNiche, outremonde::kCollier, outremonde::kSifflet}) {
            const int a = v.article(shop, id);
            CHECK(a >= 0);
            const int before = v.p->etat.bourse;
            v.order(Commande::acheter(shop, a));
            CHECK(v.p->etat.sac.compte(id) == 1);
            CHECK(v.p->etat.bourse == before - v.p->catalogue().objet(id)->prix);
            // A second one: refused with a sentence, the shards stay.
            v.order(Commande::acheter(shop, a));
            CHECK(v.p->etat.sac.compte(id) == 1);
            CHECK(v.p->etat.bourse == before - v.p->catalogue().objet(id)->prix);
        }
        // The niche put down: still no second one.
        v.nicher();
        CHECK(v.p->etat.sac.compte(outremonde::kNiche) == 0);
        CHECK(!outremonde::refusAchat(*v.w, v.om.roles(), v.save.companions, *v.p->catalogue().objet(outremonde::kNiche)).empty());
        // The collar put on Lumi: another may be bought (for Mousse, or kept ahead) — until every kind wears one.
        v.order(outremonde::equiper());
        CHECK(v.p->etat.sac.compte(outremonde::kCollier) == 0);
        const outremonde::Objet& collar = *v.p->catalogue().objet(outremonde::kCollier);
        CHECK(outremonde::refusAchat(*v.w, v.om.roles(), v.save.companions, collar).empty());
        for (const outremonde::RoleInfo& r : outremonde::roles())
            if (r.inService) v.save.companions.collars.insert(r.species);
        CHECK(!outremonde::refusAchat(*v.w, v.om.roles(), v.save.companions, collar).empty());
    }
    {
        Visite v(profile("lumi", {"lumi"}));  // one companion: the niche yes, the two others no
        const int shop = v.brocante();
        if (shop < 0) return;
        v.p->etat.sac = outremonde::Conteneur(outremonde::kSacCases);
        const int before = v.p->etat.bourse;
        v.order(Commande::acheter(shop, v.article(shop, outremonde::kSifflet)));
        v.order(Commande::acheter(shop, v.article(shop, outremonde::kCollier)));
        CHECK(v.p->etat.bourse == before);
        CHECK(v.p->etat.sac.videEntier());
        v.order(Commande::acheter(shop, v.article(shop, outremonde::kNiche)));
        CHECK(v.p->etat.sac.compte(outremonde::kNiche) == 1);
    }
}

TEST_CASE("outremonde compagnons: niche — the same orders give the same world (they ride on the inputs)") {
    auto run = [] {
        Visite v(profile("lumi", {"lumi", "sylvanox", "pyralis"}));
        v.nicher();
        v.slot(outremonde::kCollier);
        const int whistle = v.slot(outremonde::kSifflet);
        v.order(outremonde::equiper());
        v.order(outremonde::apprendre(outremonde::rangRole(Role::Attaquant)));
        v.step(240);
        v.order(Commande::utiliser(outremonde::kSac, whistle));
        v.step(240);
        v.order(outremonde::emmener(outremonde::rangEspece("lumi")));
        v.step(600);
        return std::pair{v.om.roles().digest(), v.species()};
    };
    const auto a = run(), b = run();
    CHECK(a.first == b.first);
    CHECK(a.second == "lumi");
}
