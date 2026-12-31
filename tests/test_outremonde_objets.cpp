// 2.192: L'Outremonde, étape 2 « Vies et objets » (docs/OUTREMONDE.md) — the catalogue of the objects, the bag, the
// lives and the purse, the orders that ride on the inputs (InputFrame::command), the chests and their keys as
// tools/levelgen builds them, the shop.

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <map>
#include <set>

#include "engine/audio/AudioSystem.h"
#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/Paths.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/gameplay/Entity.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/outremonde/Base.h"
#include "game/outremonde/Commande.h"
#include "game/outremonde/Monde.h"
#include "ui/screens/OutremondeHud.h"
#include "game/outremonde/Objets.h"
#include "game/outremonde/ObjetsMonde.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "tests/TestFramework.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"

using namespace cosmic;
using outremonde::Catalogue;
using outremonde::Commande;
using outremonde::Conteneur;
using outremonde::Etat;
using outremonde::Objet;
using outremonde::Ordre;
using outremonde::Partie;
using outremonde::Pile;
using outremonde::Save;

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

const LevelData& world() {
    static LevelData level = [] {
        std::string err;
        auto l = outremonde::loadLevel(&err);
        if (!l) std::printf("  Outremonde illisible : %s\n", err.c_str());
        if (l) outremonde::apply(*l, Save{});  // as a first visit gets it (the crown of 99 lives is added there)
        return l ? *l : LevelData{};
    }();
    return level;
}

Vec2 feet(const LevelObject& o) { return {o.rect.center().x, o.rect.bottom()}; }

/// A visit of the world as built, with its rules, as GameScene sets it up.
struct Visite {
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    std::shared_ptr<Partie> p = std::make_shared<Partie>();

    explicit Visite(const LevelData& level = world()) {
        res.init(nullptr, &audio);
        w = std::make_unique<GameWorld>(WorldServices{res, audio, content(), nullptr, 0.0f, 1.0f}, WorldMode::Play);
        CHECK(w->load(level));
        w->setTraining(true);
        w->outremonde = p;
        p->demarrer(*w, 0);
    }
    void step(int n = 1, const InputFrame& f = {}) {
        for (int i = 0; i < n; ++i) stepWorld(*w, f, kDt);
    }
    void order(Commande k) {
        InputFrame f;
        f.command = k.surPlace().pack();
        stepWorld(*w, f, kDt);
    }
    void settle(Vec2 at) {
        w->startAt(at);
        step(60);
    }
    static InputFrame press(Action a, bool up = false) {
        PlayerInput in;
        in.pressed[static_cast<int>(a)] = true;
        in.held[static_cast<int>(a)] = true;
        if (up) in.held[static_cast<int>(Action::MoveUp)] = true;
        return InputFrame::fromPlayerInput(in);
    }
};

const LevelObject* firstOf(const LevelData& l, const char* type, const char* key = nullptr, const char* value = nullptr) {
    for (const LevelObject& o : l.objects)
        if (o.type == type && (!key || o.propStr(key) == value)) return &o;
    return nullptr;
}
}  // namespace

TEST_CASE("outremonde objets: the catalogue — the 74 objects (2.242: the lava suit, the ember lantern; 2.24x: the Clé du Cœur, the plan of the teleporter; 2.244: the glass, the twelve plans of the armours), their icons, what the shops sell") {
    const Catalogue& cat = Catalogue::jeu();
    CHECK(cat.objets().size() == 74);
    std::set<std::string> ids;
    for (const Objet& o : cat.objets()) {
        CHECK(!o.id.empty());
        CHECK(!o.name.empty());
        CHECK(!o.description.empty());
        CHECK(!o.where.empty());
        CHECK(ids.insert(o.id).second);
        CHECK(o.rang == static_cast<int>(ids.size()) - 1);
        CHECK(std::find(cat.categories().begin(), cat.categories().end(), o.categorie) != cat.categories().end());
        CHECK(o.pile >= 0);
        CHECK(o.pile <= 99);
        CHECK(cat.objet(o.id) == &o);
        // The icon of row `rang`, eight frames.
        CHECK(Catalogue::cell(o, 0.0f) == o.rang * outremonde::kIconFrames);
        CHECK(Catalogue::cell(o, 0.5f) / outremonde::kIconFrames == o.rang);
        if (!o.usage.empty() && o.pret) CHECK(o.pile > 0);  // what is used is carried
    }
    CHECK(cat.objet("nothing") == nullptr);
    // The sheet of the icons, as tools/assetgen/outremonde_objets.py writes it: one row each.
    {
        ResourceManager res;
        AudioSystem audio;
        res.init(nullptr, &audio);
        const Json anim = Json::parse(FileUtil::readText(Paths::assetsDir() / "animations" / "outremonde_objets.json").value_or("{}"), nullptr, false);
        CHECK(anim.is_object());
        const Json clips = jfield(anim, "clips");
        CHECK(clips.is_object());
        if (clips.is_object())
            for (const Objet& o : cat.objets()) {
                CHECK(clips.contains(o.id));
                if (clips.contains(o.id)) CHECK(jget<int>(clips[o.id], "row", -1) == o.rang);
            }
        std::error_code ec;
        CHECK(std::filesystem::exists(Paths::assetsDir() / outremonde::kIconSheet, ec));
        CHECK(std::filesystem::exists(Paths::assetsDir() / outremonde::kHudSheet, ec));
    }
    // The shops: known wares, with a price; L'Épicerie de Lumen as designed.
    CHECK(cat.rangBoutique("epicerie") == 0);
    CHECK(cat.rangBoutique("nowhere") == -1);
    const outremonde::Boutique* ep = cat.boutique("epicerie");
    CHECK(ep != nullptr);
    if (ep) {
        CHECK(ep->articles == std::vector<std::string>({"fiole", "gfiole", "etoile", "corde", "bombe", "fgivre", "retour", "poche", "friandise"}));
        int sold = 0;
        for (const std::string& a : ep->articles) {
            const Objet* o = cat.objet(a);
            CHECK(o != nullptr);
            if (o) CHECK(o->prix > 0);
            sold += o && o->pret ? 1 : 0;
        }
        CHECK(sold >= 5);
    }
    CHECK(outremonde::nombre(0) == "0");
    CHECK(outremonde::nombre(999) == "999");
    CHECK(outremonde::nombre(1240) == "1 240");
    CHECK(outremonde::nombre(1234567) == "1 234 567");
}

TEST_CASE("outremonde objets: a container — piles to their limit, moved, merged, swapped, sorted, saved") {
    const Catalogue& cat = Catalogue::jeu();
    const int pile = cat.objet("fiole")->pile;
    CHECK(pile >= 2);
    Conteneur c(4);
    CHECK(c.videEntier());
    CHECK(c.ajouter(cat, "fiole", pile + 1) == 0);
    CHECK((c.cases[0] == Pile{"fiole", pile}));
    CHECK((c.cases[1] == Pile{"fiole", 1}));
    CHECK(c.compte("fiole") == pile + 1);
    CHECK(c.ajouter(cat, "nothing", 1) == 1);  // unknown: never in
    CHECK(c.ajouter(cat, "eclat", 5) == 5);    // shards are the purse's, a relic is not carried
    CHECK(c.place(cat, "fiole", 1000) == pile - 1 + 2 * pile);
    CHECK(c.ajouter(cat, "fiole", 1000) == 1000 - (pile - 1 + 2 * pile));
    CHECK(c.place(cat, "bombe", 1) == 0);
    CHECK(!c.retirer("fiole", 4 * pile + 1));
    CHECK(c.compte("fiole") == 4 * pile);
    CHECK(c.retirer("fiole", 3 * pile + 1));
    CHECK((c.cases[0] == Pile{"fiole", pile - 1}));
    CHECK(c.cases[1].vide());
    // Moving: to a free slot, onto the same object (what does not fit stays), onto another (swapped).
    CHECK(c.ajouter(cat, "bombe", 2) == 0);  // slot 1
    CHECK(c.deplacer(cat, 0, c, 3));
    CHECK(c.cases[0].vide());
    CHECK((c.cases[3] == Pile{"fiole", pile - 1}));
    CHECK(c.deplacer(cat, 3, c, 1));  // swapped with the bombs
    CHECK((c.cases[1] == Pile{"fiole", pile - 1}));
    CHECK((c.cases[3] == Pile{"bombe", 2}));
    CHECK(c.ajouter(cat, "fiole", 2) == 0);  // one joins the pile, one in slot 0
    CHECK((c.cases[0] == Pile{"fiole", 1}));
    CHECK(c.deplacer(cat, 0, c, 1) == false);  // a full pile takes nothing
    c.cases[1].n = pile - 1;
    c.cases[0].n = 3;
    CHECK(c.deplacer(cat, 0, c, 1));
    CHECK(c.cases[1].n == pile);
    CHECK(c.cases[0].n == 2);
    CHECK(!c.deplacer(cat, 2, c, 0));   // nothing there
    CHECK(!c.deplacer(cat, 0, c, 0));   // onto itself
    CHECK(!c.deplacer(cat, 0, c, 9));   // out of the container
    CHECK(!c.deplacer(cat, -1, c, 0));
    Conteneur other(2);
    CHECK(c.deplacer(cat, 3, other, 1));  // to another container (a chest, étape 4)
    CHECK((other.cases[1] == Pile{"bombe", 2}));
    CHECK(c.cases[3].vide());
    // Sorted: merged, in the order of the catalogue, from the first slot.
    Conteneur s(6);
    s.cases[5] = {"fiole", 1};
    s.cases[3] = {"bombe", 1};
    s.cases[1] = {"fiole", 2};
    s.trier(cat);
    const bool fioleFirst = cat.objet("fiole")->rang < cat.objet("bombe")->rang;
    CHECK((s.cases[fioleFirst ? 0 : 1] == Pile{"fiole", 3}));
    CHECK((s.cases[fioleFirst ? 1 : 0] == Pile{"bombe", 1}));
    CHECK(s.cases[2].vide());
    // Saved and read again; a hostile list gives what can be read.
    CHECK(Conteneur::fromJson(cat, s.toJson(), 6).cases == s.cases);
    const Json bad = Json::parse(R"([[0,"fiole",9999],[1,"nothing",1],[99,"bombe",1],[-1,"bombe",1],[2,"bombe",0],"x",[3],[3,"bombe",2],[3,"fiole",1],[4,"eclat",5]])");
    const Conteneur r = Conteneur::fromJson(cat, bad, 6);
    CHECK((r.cases[0] == Pile{"fiole", pile}));
    CHECK(r.cases[1].vide());
    CHECK(r.cases[2].vide());
    CHECK((r.cases[3] == Pile{"bombe", 2}));
    CHECK(r.cases[4].vide());
    CHECK(Conteneur::fromJson(cat, Json("x"), 6).videEntier());
    CHECK(Conteneur::fromJson(cat, Json(), 100000).taille() <= outremonde::kCasesMax);
    Conteneur g(4);
    g.cases[3] = {"fiole", 1};
    g.agrandir(2);
    CHECK(g.taille() == 4);  // never shrinks
    g.agrandir(8);
    CHECK(g.taille() == 8);
    CHECK((g.cases[3] == Pile{"fiole", 1}));
}

TEST_CASE("outremonde objets: what the save keeps — written and read, a save of the step before, a hostile one") {
    Etat e;
    e.vies = 7;
    e.bourse = 345;
    e.ramasses = 1234;
    e.coeurs = 2;
    e.sante = 4;
    e.barre[0] = "fiole";
    e.sac.cases[5] = {"bombe", 3};
    e.chutes.push_back({120.0f, 340.0f, {{"fiole", 2}, {"clebronze", 1}}});
    e.annonce = 2;
    e.auSeuil = true;
    const Etat back = Etat::fromJson(e.toJson(), 0);
    CHECK(back == e);
    CHECK(back.chutes.size() == 1);
    CHECK(back.chutes[0].id() == "sac_120_340");
    // No key (a save of the step before): the state of a first visit, the shards already taken in the purse.
    const Etat first = Etat::fromJson(Json(), 37);
    CHECK(first.vies == outremonde::kViesDepart);
    CHECK(first.bourse == 37);
    CHECK(first.ramasses == 37);
    CHECK(first.sac.taille() == outremonde::kSacCases);
    CHECK(first.sac.videEntier());
    // Hostile: every value in its range, unknown objects dropped.
    const Json bad = Json::parse(R"({"vies":999,"bourse":-5,"ramasses":"x","coeurs":50,"sante":-3,"rapide":"clebronze","cases":100000,
        "sac":[[0,"fiole",1]],"chutes":[{"x":1e30,"y":0,"piles":[["fiole",1]]},{"x":5,"y":6,"piles":[["nothing",1],["fiole",100000]]},7],
        "annonce":77,"au_seuil":"yes"})");
    const Etat h = Etat::fromJson(bad, 0);
    CHECK(h.vies == outremonde::kViesMax);
    CHECK(h.bourse == 0);
    CHECK(h.ramasses == 0);
    CHECK(h.coeurs == outremonde::kCoeursPlafond - outremonde::kCoeursDepart);  // 2.203: the cap reached in the last region
    CHECK(h.sante == 0);
    CHECK(h.rapide().empty());  // a key is not used
    CHECK(h.sac.taille() == outremonde::kSacMax);
    CHECK(h.sac.compte("fiole") == 1);
    CHECK(h.chutes.size() == 1);
    if (h.chutes.size() == 1) CHECK(h.chutes[0].piles == std::vector<Pile>({{"fiole", Catalogue::jeu().objet("fiole")->pile}}));
    CHECK(h.annonce == 3);
    CHECK(!h.auSeuil);
    CHECK(Etat::fromJson(Json::parse(R"({"vies":0})"), 0).vies == 1);
    // The whole save carries it under « objets »; a save without it reads as before.
    Save s;
    s.objets = e.toJson();
    CHECK(Etat::fromJson(Save::fromJson(s.toJson()).objets, 0) == e);
    CHECK(!Save::fromJson(Save{}.toJson()).objets.is_object());
}

TEST_CASE("outremonde objets: an order rides on the input of its step — packed, applied, the world still when asked") {
    for (const Commande k : {Commande::utiliser(outremonde::kSac, 23), Commande::deplacer(outremonde::kSac, 47, outremonde::kCoffreOuvert, 95),
                             Commande::trier(1), Commande::acheter(3, 7), Commande::rapide(255), Commande::jeter(0, 5).surPlace()}) {
        const Commande b = Commande::unpack(k.pack());
        CHECK(b.ordre == k.ordre);
        CHECK(b.a == k.a);
        CHECK(b.b == k.b);
        CHECK(b.c == k.c);
        CHECK(b.immobile == k.immobile);
    }
    CHECK(Commande{}.pack() == 0u);
    CHECK((Commande::trier(0).surPlace().pack() & InputFrame::kCommandStill) != 0u);
    if (world().objects.empty()) return;
    Visite v;
    v.step(60);
    Partie& p = *v.p;
    const Catalogue& cat = p.catalogue();
    p.etat.sac.ajouter(cat, "fiole", 2);
    p.etat.sac.ajouter(cat, "bombe", 1);
    // Still: the order is applied, nothing of the world moves.
    const float t = v.w->time();
    const Vec2 at = v.w->player().center();
    v.order(Commande::deplacer(outremonde::kSac, 0, outremonde::kSac, 10));
    CHECK((p.etat.sac.cases[10] == Pile{"fiole", 2}));
    CHECK(p.etat.sac.cases[0].vide());
    CHECK(v.w->time() == t);
    CHECK(v.w->player().center() == at);
    CHECK(p.prendModifie());
    v.order(Commande::trier(outremonde::kSac));
    CHECK(!p.etat.sac.cases[0].vide());
    CHECK(!p.etat.sac.cases[1].vide());
    CHECK(p.etat.sac.cases[10].vide());
    // Not still: the same order with a step of the world.
    InputFrame f;
    f.command = Commande::deplacer(outremonde::kSac, 0, outremonde::kSac, 5).pack();
    stepWorld(*v.w, f, kDt);
    CHECK(v.w->time() > t);
    CHECK(!p.etat.sac.cases[5].vide());
    // Orders that name nothing change nothing.
    const Json before = p.etat.toJson();
    v.order(Commande::deplacer(outremonde::kSac, 200, outremonde::kSac, 3));
    v.order(Commande::deplacer(outremonde::kSac, 5, 9, 3));
    v.order(Commande::deplacer(outremonde::kSac, 5, outremonde::kCoffreOuvert, 0));  // no chest open
    v.order(Commande::utiliser(outremonde::kSac, 200));
    v.order(Commande::utiliser(7, 0));
    v.order(Commande::trier(9));
    v.order(Commande::acheter(0, 0));  // not at the shop
    v.order(Commande::acheter(200, 200));
    v.order(Commande::rapide(200));
    v.order(Commande::barre(outremonde::BarreOp::Epingler, 9, 0));  // no such slot of the bar
    v.order(Commande::barre(outremonde::BarreOp::Choisir, 200));
    v.order(Commande::barre(outremonde::BarreOp::Utiliser, 7));
    v.order(Commande::jeter(0, 0));
    InputFrame junk;
    junk.command = 0x7F123456u | InputFrame::kCommandStill;
    stepWorld(*v.w, junk, kDt);
    CHECK(p.etat.toJson() == before);
    // Another step of the plan takes its own range of orders.
    int got = 0;
    p.surOrdre(Ordre::Base, static_cast<Ordre>(31), [&](GameWorld&, Commande k) { got = k.a * 100 + k.b; });
    Commande base;
    base.ordre = static_cast<Ordre>(17);
    base.a = 4;
    base.b = 2;
    v.order(base);
    CHECK(got == 402);
    // The quick object: chosen by an order, used with Haut + Interagir.
    int slot = -1;
    for (int i = 0; i < p.etat.sac.taille(); ++i)
        if (p.etat.sac.cases[static_cast<size_t>(i)].id == "fiole") slot = i;
    CHECK(slot >= 0);
    v.order(Commande::rapide(slot));
    CHECK(p.etat.rapide() == "fiole");
    v.w->player().health = 1;
    v.step(1, Visite::press(Action::Interact, true));
    CHECK(v.w->player().health == 2);
    CHECK(p.etat.sac.compte("fiole") == 1);
    // None left: it says so.
    CHECK(p.etat.sac.retirer("fiole", 1));
    const int said = p.avisCompte();
    v.step(1, Visite::press(Action::Interact, true));
    CHECK(p.avisCompte() == said + 1);
    CHECK(p.avis() == "Tu n'en as plus.");
    v.order(Commande::rapide(255));
    CHECK(p.etat.rapide().empty());
    // The bar of objects: pinned in one slot only (it moves), used by its slot (that slot is then the chosen one), kept
    // while none are left.
    CHECK(p.etat.sac.ajouter(cat, "fiole", 2) == 0);
    for (int i = 0; i < p.etat.sac.taille(); ++i)
        if (p.etat.sac.cases[static_cast<size_t>(i)].id == "fiole") slot = i;
    v.order(Commande::barre(outremonde::BarreOp::Epingler, 3, slot));
    v.order(Commande::barre(outremonde::BarreOp::Epingler, 1, slot));
    CHECK(p.etat.barre[1] == "fiole");
    CHECK(p.etat.barre[3].empty());
    v.w->player().health = 1;
    InputFrame use;
    use.command = Commande::barre(outremonde::BarreOp::Utiliser, 1).pack();
    stepWorld(*v.w, use, kDt);
    CHECK(v.w->player().health == 2);
    CHECK(p.etat.choisie == 1);
    CHECK(p.etat.rapide() == "fiole");
    v.order(Commande::barre(outremonde::BarreOp::Utiliser, 1));  // from the pause (still): chosen, nothing used
    CHECK(p.etat.sac.compte("fiole") == 1);
    CHECK(p.etat.sac.retirer("fiole", 1));
    stepWorld(*v.w, use, kDt);
    CHECK(p.avis() == "Tu n'en as plus.");
    CHECK(p.etat.barre[1] == "fiole");
}

TEST_CASE("outremonde objets: the bar of objects in the save — a quick object of before becomes its first slot") {
    const outremonde::Etat avant = outremonde::Etat::fromJson(Json::parse(R"({"rapide":"bombe"})"), 0);
    CHECK(avant.barre[0] == "bombe");
    CHECK(avant.remplir);  // the scene pins the bag's usable objects once
    const outremonde::Etat apres = outremonde::Etat::fromJson(Json::parse(R"({"rapide":"bombe","barre":["","fiole","fiole","clebronze",7,"bombe"],"choisie":9})"), 0);
    CHECK(apres.barre[0].empty());
    CHECK(apres.barre[1] == "fiole");
    CHECK(apres.barre[2].empty());  // in one slot only
    CHECK(apres.barre[3].empty());  // a key is not used
    CHECK(apres.choisie == outremonde::kBarre - 1);
    CHECK(!apres.remplir);
    CHECK(outremonde::Etat::fromJson(apres.toJson(), 0) == apres);
    CHECK(apres.toJson()["rapide"] == "");  // the slot chosen is empty: 2.205 reads no quick object
}

TEST_CASE("outremonde objets: hearts, lives and the purse — 100 shards a life, a life lost, the last one") {
    if (world().objects.empty()) return;
    const Catalogue& cat = Catalogue::jeu();
    {
        Visite v;
        Partie& p = *v.p;
        Player& nova = v.w->player();
        CHECK(nova.maxHealth() == outremonde::kCoeursDepart);
        CHECK(nova.health == outremonde::kCoeursDepart);
        CHECK(p.etat.vies == outremonde::kViesDepart);
        // A life every 100 shards picked up; spending never delays the next one.
        p.gagnerEclats(*v.w, 99);
        CHECK(p.etat.vies == 5);
        CHECK(p.versVie() == 99);
        p.etat.bourse = 0;  // all spent
        p.gagnerEclats(*v.w, 1);
        CHECK(p.etat.vies == 6);
        CHECK(p.etat.bourse == 1);
        CHECK(p.versVie() == 0);
        p.gagnerEclats(*v.w, 250);
        CHECK(p.etat.vies == 8);
        p.gagnerEclats(*v.w, 1000);
        CHECK(p.etat.vies == 18);
        CHECK(p.etat.bourse == 1251);
        // 99 at most: there Nova wears the crown of stars, and loses it with a life.
        CHECK(outremonde::kViesMax == 99);
        const outremonde::CouronneEntity* crown = nullptr;
        for (const auto& e : v.w->entities())
            if (const auto* c = dynamic_cast<const outremonde::CouronneEntity*>(e.get())) crown = c;
        CHECK(crown != nullptr);
        v.step(2);
        if (crown) CHECK(!crown->portee());
        p.etat.vies = 98;
        p.gagnerEclats(*v.w, 300);
        CHECK(p.etat.vies == 99);
        v.step(2);
        if (crown) {
            CHECK(crown->portee());
            CHECK(std::abs(crown->box.center().x - v.w->player().box.center().x) < 0.01f);
            CHECK(crown->box.bottom() <= v.w->player().box.y + 6.0f);
        }
        p.etat.vies = 98;
        v.step(2);
        if (crown) CHECK(!crown->portee());
        p.etat.bourse = 1251;
        // A shard of the world, picked up by walking on it.
        const LevelObject* shard = firstOf(world(), "shard");
        CHECK(shard != nullptr);
        if (shard) {
            const int before = p.etat.bourse;
            v.w->startAt(feet(*shard) + Vec2{0.0f, 4.0f});
            v.step(40);
            CHECK(p.etat.bourse > before);
        }
        // Four fragments make a heart, up to ten; the crystal hearts count with them.
        CHECK(p.donner(*v.w, "frecep", 3) == 0);
        CHECK(p.coeursMax() == 3);
        CHECK(p.donner(*v.w, "frecep", 1) == 0);
        CHECK(p.coeursMax() == 4);
        CHECK(p.etat.sac.compte("frecep") == 0);
        v.step(1);
        CHECK(nova.maxHealth() == 4);
        CHECK(nova.health == 4);
        nova.bonusHealth += 1;  // a crystal heart taken (CollectibleEntity)
        v.step(1);
        CHECK(p.coeursMax() == 5);
        CHECK(nova.maxHealth() == 5);
        // The objects used.
        p.etat.sac = Conteneur(outremonde::kSacCases);
        p.donner(*v.w, "fiole", 2);
        p.donner(*v.w, "gfiole", 1);
        p.donner(*v.w, "etoile", 1);
        p.donner(*v.w, "clebronze", 1);
        nova.health = nova.maxHealth();
        v.order(Commande::utiliser(outremonde::kSac, 0));  // full hearts: kept
        CHECK(p.etat.sac.compte("fiole") == 2);
        nova.health = 1;
        v.order(Commande::utiliser(outremonde::kSac, 0));
        CHECK(nova.health == 2);
        CHECK(p.etat.sac.compte("fiole") == 1);
        v.order(Commande::utiliser(outremonde::kSac, 1));
        CHECK(nova.health == nova.maxHealth());
        CHECK(p.etat.sac.compte("gfiole") == 0);
        p.etat.vies = outremonde::kViesMax;
        v.order(Commande::utiliser(outremonde::kSac, 2));  // every life already
        CHECK(p.etat.sac.compte("etoile") == 1);
        p.etat.vies = 3;
        v.order(Commande::utiliser(outremonde::kSac, 2));
        CHECK(p.etat.vies == 4);
        CHECK(p.etat.sac.compte("etoile") == 0);
        v.order(Commande::utiliser(outremonde::kSac, 3));  // a key is not used
        CHECK(p.etat.sac.compte("clebronze") == 1);
        // A stone of return: the next arrival is at the Seuil, with everything carried.
        p.donner(*v.w, "retour", 1);
        CHECK(p.suite() == Partie::Suite::Aucune);
        for (int i = 0; i < p.etat.sac.taille(); ++i)
            if (p.etat.sac.cases[static_cast<size_t>(i)].id == "retour") v.order(Commande::utiliser(outremonde::kSac, i));
        CHECK(p.suite() == Partie::Suite::Retour);
        CHECK(p.etat.auSeuil);
        CHECK(p.etat.sac.compte("retour") == 0);
        CHECK(p.etat.sac.compte("clebronze") == 1);
    }
    auto die = [](Visite& v) {
        v.step(120);
        v.w->player().kill(*v.w);
        for (int i = 0; i < 1800 && v.p->suite() == Partie::Suite::Aucune && !(v.w->player().alive() && i > 0); ++i) v.step();
    };
    {
        // No heart left: a life less, back to the last balise (the scene makes the visit again), nothing else lost.
        Visite v;
        Partie& p = *v.p;
        p.etat.bourse = 101;
        p.donner(*v.w, "fiole", 2);
        die(v);
        CHECK(p.suite() == Partie::Suite::Balise);
        CHECK(p.etat.vies == outremonde::kViesDepart - 1);
        CHECK(p.etat.bourse == 101);
        CHECK(p.etat.sac.compte("fiole") == 2);
        CHECK(p.etat.chutes.empty());
        CHECK(p.etat.annonce == 1);
        CHECK(p.prendModifie());
        // The next visit starts from it, with every heart.
        Visite next;
        next.p->etat = Etat::fromJson(p.etat.toJson(), 0);
        next.p->demarrer(*next.w, 0);
        CHECK(next.p->etat.vies == outremonde::kViesDepart - 1);
        CHECK(next.w->player().health == next.w->player().maxHealth());
        CHECK(next.p->etat.annonce == 0);
    }
    {
        // The last life: the Seuil with five lives, half the purse, the bag left where she fell.
        Visite v;
        Partie& p = *v.p;
        p.etat.vies = 1;
        p.etat.bourse = 101;
        p.donner(*v.w, "fiole", 2);
        p.donner(*v.w, "clebronze", 1);
        v.step(120);
        const Vec2 where = v.w->player().feet();
        die(v);
        CHECK(p.suite() == Partie::Suite::Seuil);
        CHECK(p.etat.vies == outremonde::kViesDepart);
        CHECK(p.etat.bourse == 50);
        CHECK(p.etat.sac.videEntier());
        CHECK(p.etat.chutes.size() == 1);
        if (p.etat.chutes.size() != 1) return;
        CHECK(std::abs(p.etat.chutes[0].x - where.x) < 2.0f);
        CHECK(std::abs(p.etat.chutes[0].y - where.y) < 2.0f);
        // The next visit: the bag waits there, and comes back whole when she walks on it.
        Save s;
        s.objets = p.etat.toJson();
        LevelData level = world();
        outremonde::apply(level, s);
        const std::string id = p.etat.chutes[0].id();
        const LevelObject* bag = level.findObject(id);
        CHECK(bag != nullptr);
        if (!bag) return;
        CHECK(bag->type == outremonde::kSacTombe);
        Visite next(level);
        next.p->etat = Etat::fromJson(s.objets, 0);
        next.p->demarrer(*next.w, 0);
        next.p->donner(*next.w, "bombe", 1);
        next.w->startAt(feet(*bag));
        next.step(60);
        CHECK(next.p->etat.chutes.empty());
        CHECK(next.p->etat.sac.compte("fiole") == 2);
        CHECK(next.p->etat.sac.compte("clebronze") == 1);
        CHECK(next.p->etat.sac.compte("bombe") == 1);
    }
    {
        // The phoenix feather: she rises where she stood, no life lost.
        Visite v;
        Partie& p = *v.p;
        p.donner(*v.w, "plume", 1);
        die(v);
        CHECK(p.suite() == Partie::Suite::Aucune);
        CHECK(p.etat.vies == outremonde::kViesDepart);
        CHECK(p.etat.sac.compte("plume") == 0);
        CHECK(v.w->player().alive());
        CHECK(v.w->player().health == 1);
        // What felled her still stands there: its touch costs nothing once she has appeared (0.75 s), for a while.
        DamageInfo touch;
        touch.source = v.w->player().center();
        v.step(120);
        CHECK(!v.w->player().respawning());
        CHECK(!v.w->damagePlayer(touch));
        CHECK(v.w->player().alive());
        CHECK(v.w->player().health == 1);
        CHECK(p.etat.vies == outremonde::kViesDepart);
        v.step(240);
        CHECK(!v.w->player().invulnerable());  // the protection ends
    }
    {
        // Two last lives lost at the same place: one bag there, with what both held.
        Visite v;
        v.p->etat.vies = 1;
        v.p->donner(*v.w, "fiole", 2);
        die(v);
        CHECK(v.p->etat.chutes.size() == 1);
        Visite next;
        next.p->etat = Etat::fromJson(v.p->etat.toJson(), 0);
        next.p->demarrer(*next.w, 0);
        next.p->etat.vies = 1;
        next.p->donner(*next.w, "bombe", 1);
        die(next);
        CHECK(next.p->suite() == Partie::Suite::Seuil);
        CHECK(next.p->etat.chutes.size() == 1);
        CHECK(next.p->etat.chutes[0].id() == v.p->etat.chutes[0].id());
        CHECK(next.p->etat.chutes[0].piles == std::vector<Pile>({{"bombe", 1}, {"fiole", 2}}));
    }
    (void)cat;
}

TEST_CASE("outremonde objets: a heal kept by a stone of return, the fragments of a bag taken back, a life at ten hearts") {
    if (world().objects.empty()) return;
    const Catalogue& cat = Catalogue::jeu();
    {
        // A flask then a stone of return from the same pause (no step in between): the heart healed is kept.
        Visite v;
        Partie& p = *v.p;
        v.step(60);
        v.w->player().health = 1;
        v.step();
        CHECK(p.etat.sante == 1);
        p.donner(*v.w, "fiole", 1);
        p.donner(*v.w, "retour", 1);
        v.order(Commande::utiliser(outremonde::kSac, 0));
        v.order(Commande::utiliser(outremonde::kSac, 1));
        CHECK(p.suite() == Partie::Suite::Retour);
        CHECK(p.etat.sac.videEntier());
        Visite next;
        next.p->etat = Etat::fromJson(p.etat.toJson(), 0);
        next.p->demarrer(*next.w, 0);
        CHECK(next.w->player().health == 2);
    }
    {
        // Three fragments in the bag left on the ground, the fourth in the new one: taken back, they make their heart.
        Visite v;
        Partie& p = *v.p;
        p.etat.chutes.push_back({120.0f, 340.0f, {{"frecep", 3}}});
        CHECK(p.etat.sac.ajouter(cat, "frecep", 1) == 0);
        v.step();
        CHECK(p.coeursMax() == outremonde::kCoeursDepart);
        CHECK(p.reprendre(*v.w, "sac_120_340"));
        v.step();
        CHECK(p.coeursMax() == outremonde::kCoeursDepart + 1);
        CHECK(p.etat.sac.compte("frecep") == 0);
        CHECK(v.w->player().health == outremonde::kCoeursDepart + 1);
        // Every heart already: a life; every life too: they wait in the bag for one to be missing.
        p.etat.coeurs = outremonde::kCoeursMax - outremonde::kCoeursDepart;
        v.step();
        CHECK(p.coeursMax() == outremonde::kCoeursMax);
        const int lives = p.etat.vies;
        CHECK(p.donner(*v.w, "frecep", 4) == 0);
        CHECK(p.etat.vies == lives + 1);
        CHECK(p.etat.sac.compte("frecep") == 0);
        CHECK(p.coeursMax() == outremonde::kCoeursMax);
        p.etat.vies = outremonde::kViesMax;
        CHECK(p.donner(*v.w, "frecep", 4) == 0);
        v.step();
        CHECK(p.etat.vies == outremonde::kViesMax);
        CHECK(p.etat.sac.compte("frecep") == 4);
        p.etat.vies = outremonde::kViesMax - 1;
        v.step();
        CHECK(p.etat.vies == outremonde::kViesMax);
        CHECK(p.etat.sac.compte("frecep") == 0);
    }
    {
        // A bomb thrown and a flask of frost say what they did, as the other objects do.
        Visite v;
        Partie& p = *v.p;
        p.donner(*v.w, "bombe", 1);
        p.donner(*v.w, "fgivre", 1);
        v.order(Commande::utiliser(outremonde::kSac, 0));
        CHECK(p.avis() == "Bombe lancée.");
        v.order(Commande::utiliser(outremonde::kSac, 1));
        CHECK(p.avis() == "Fiole de givre : les ennemis proches gèlent.");
        CHECK(p.etat.sac.videEntier());
    }
}

TEST_CASE("outremonde objets: a pocket grows the bag to 48, a region's map names its region, a portable balise is where she returns once") {
    if (world().objects.empty()) return;
    {
        Visite v;
        Partie& p = *v.p;
        // Pockets: 6 slots each, up to 48; the fourth one is refused and kept.
        CHECK(p.etat.sac.taille() == outremonde::kSacCases);
        for (int i = 0; i < 4; ++i) {
            CHECK(p.donner(*v.w, "poche", 1) == 0);
            v.order(Commande::utiliser(outremonde::kSac, 0));
        }
        CHECK(p.etat.sac.taille() == outremonde::kSacMax);
        CHECK(p.avis() == "Poche de sac : le sac a 48 cases.");
        CHECK(p.etat.sac.compte("poche") == 0);
        CHECK(p.donner(*v.w, "poche", 1) == 0);
        v.order(Commande::utiliser(outremonde::kSac, 0));
        CHECK(p.avis() == "Le sac a déjà toutes ses cases.");
        CHECK(p.etat.sac.compte("poche") == 1);
        CHECK(p.etat.sac.taille() == outremonde::kSacMax);
        // The size is kept by the save.
        CHECK(Etat::fromJson(p.etat.toJson(), 0).sac.taille() == outremonde::kSacMax);
    }
    {
        Visite v;
        Partie& p = *v.p;
        const outremonde::Layout layout = outremonde::Layout::of(v.w->level());
        const auto regionAt = [&](Vec2 at) {
            const int room = layout.roomAt(at);
            return room >= 0 ? layout.rooms[static_cast<size_t>(room)].region : std::string();
        };
        // A region's map: the Seuil, one room, has nothing to show — refused and kept.
        CHECK(regionAt(v.w->player().center()) == "seuil");
        p.donner(*v.w, "carte", 2);
        v.order(Commande::utiliser(outremonde::kSac, 0));
        CHECK(p.avis() == "Rien à montrer ici : lis cette carte dans la région à découvrir.");
        CHECK(p.etat.cartes.empty());
        CHECK(p.etat.sac.compte("carte") == 2);
        // In the Racines: the region she stands in, once.
        const auto balise = std::find_if(world().objects.begin(), world().objects.end(),
                                         [&](const LevelObject& o) { return o.type == "checkpoint" && regionAt(o.rect.center()) == "racines"; });
        CHECK(balise != world().objects.end());
        if (balise == world().objects.end()) return;
        v.settle(feet(*balise));
        v.order(Commande::utiliser(outremonde::kSac, 0));
        CHECK(p.etat.cartes == std::vector<std::string>({"racines"}));
        CHECK(p.etat.sac.compte("carte") == 1);
        v.order(Commande::utiliser(outremonde::kSac, 0));
        CHECK(p.avis() == "Tu as déjà lu la carte de cette région.");
        CHECK(p.etat.sac.compte("carte") == 1);
        CHECK(Etat::fromJson(p.etat.toJson(), 0).cartes == p.etat.cartes);
        // A portable balise: set on the ground only, kept by the save, gone once she arrived there or lost her last life.
        p.donner(*v.w, "balise", 2);
        for (int i = 0; i < 240 && !v.w->player().grounded(); ++i) v.step();
        CHECK(v.w->player().grounded());
        const Vec2 feet = v.w->player().feet();
        v.order(Commande::utiliser(outremonde::kSac, 1));
        CHECK(p.etat.camp);
        CHECK(std::abs(p.etat.campX - feet.x) < 2.0f);
        CHECK(std::abs(p.etat.campY - feet.y) < 2.0f);
        CHECK(p.etat.sac.compte("balise") == 1);
        // A second one at the same place, or less than a tile away: refused and kept.
        for (const float dx : {0.0f, 10.0f}) {
            v.settle(feet + Vec2{dx, 0.0f});
            const Vec2 camp{p.etat.campX, p.etat.campY};
            v.order(Commande::utiliser(outremonde::kSac, 1));
            CHECK(p.avis() == "Une balise portable est déjà posée ici.");
            CHECK(p.etat.sac.compte("balise") == 1);
            CHECK(p.etat.campX == camp.x);
            CHECK(p.etat.campY == camp.y);
        }
        const Etat kept = Etat::fromJson(p.etat.toJson(), 0);
        CHECK(kept.camp);
        CHECK(kept.campX == p.etat.campX);
        p.demarrer(*v.w, 0);  // the arrival there
        CHECK(!p.etat.camp);
        CHECK(!Etat::fromJson(p.etat.toJson(), 0).camp);
        // A hostile save: no place that is not a number, no endless list of regions.
        Json bad = p.etat.toJson();
        bad["camp"] = {{"x", "ici"}, {"y", 3}};
        CHECK(!Etat::fromJson(bad, 0).camp);
        bad["camp"] = {{"x", 1.0e30}, {"y", 3}};
        CHECK(!Etat::fromJson(bad, 0).camp);
        bad["cartes"] = Json::array();
        for (int i = 0; i < 500; ++i) bad["cartes"].push_back("r" + std::to_string(i));
        bad["cartes"].push_back(7);
        CHECK(Etat::fromJson(bad, 0).cartes.size() == outremonde::kCartesMax);
    }
    {
        // A few tiles away, a second balise moves the place of the return.
        Visite v;
        Partie& p = *v.p;
        const LevelObject* start = firstOf(world(), "player_start");
        CHECK(start != nullptr);
        if (!start) return;
        p.donner(*v.w, "balise", 2);
        for (const float dx : {0.0f, 48.0f}) {
            v.settle(feet(*start) + Vec2{dx, 0.0f});
            v.order(Commande::utiliser(outremonde::kSac, 0));
            CHECK(p.etat.camp);
            CHECK(std::abs(p.etat.campX - feet(*start).x - dx) < 2.0f);
        }
        CHECK(p.etat.sac.compte("balise") == 0);
    }
    {
        // On a ground that moves — a platform, a frozen enemy — it is refused and kept.
        Visite v;
        Partie& p = *v.p;
        const LevelObject* start = firstOf(world(), "player_start");
        const LevelObject* platform = firstOf(world(), "moving_platform");
        CHECK(start != nullptr);
        CHECK(platform != nullptr);
        if (!start || !platform) return;
        p.donner(*v.w, "balise", 1);
        const auto refused = [&](const Rect& support) {
            v.w->startAt({support.center().x, support.y});
            v.step(10);
            CHECK(v.w->player().grounded());
            const int notices = p.avisCompte();
            v.order(Commande::utiliser(outremonde::kSac, 0));
            CHECK(p.avisCompte() == notices + 1);
            CHECK(p.avis() == "La balise portable se pose sur un sol qui ne bouge pas.");
            CHECK(!p.etat.camp);
            CHECK(p.etat.sac.compte("balise") == 1);
        };
        const auto moving = std::find_if(v.w->entities().begin(), v.w->entities().end(), [&](const auto& e) { return e->id() == platform->id; });
        CHECK(moving != v.w->entities().end());
        if (moving != v.w->entities().end()) refused((*moving)->box);
        Enemy* e = v.w->spawnEnemy("glowmite", feet(*start) + Vec2{-60.0f, 0.0f}, true, {}, 0.0f);
        CHECK(e != nullptr);
        if (!e) return;
        e->freeze(4.0f);
        v.step(10);
        CHECK(e->frozen());
        refused(e->box);
    }
    {
        // In the air, the balise is refused and kept.
        Visite v;
        Partie& p = *v.p;
        p.donner(*v.w, "balise", 1);
        Player& nova = v.w->player();
        for (int i = 0; i < 240 && !nova.grounded(); ++i) v.step();
        nova.box.y -= 60.0f;
        v.step();
        CHECK(!nova.grounded());
        v.order(Commande::utiliser(outremonde::kSac, 0));
        CHECK(p.avis() == "La balise portable se pose les pieds au sol.");
        CHECK(!p.etat.camp);
        CHECK(p.etat.sac.compte("balise") == 1);
    }
}

TEST_CASE("outremonde objets: slots lent to the bag — taken back full, nothing is lost, nothing goes in the slots over, emptied they go") {
    if (world().objects.empty()) return;
    const Catalogue& cat = Catalogue::jeu();
    Visite v;
    Partie& p = *v.p;
    CHECK(p.capaciteSac() == outremonde::kSacCases);
    p.bonusCases(6);
    CHECK(p.bonusCases() == 6);
    CHECK(p.capaciteSac() == 30);
    CHECK(p.etat.sac.taille() == 30);
    CHECK(p.etat.sac.accueil() == 30);
    // Full: 30 slots of keys (a pile of one object each would merge: one slot at a time).
    const Objet* key = cat.objet("clebronze");
    CHECK(key != nullptr);
    if (!key) return;
    for (int i = 0; i < 30; ++i) p.etat.sac.cases[static_cast<size_t>(i)] = {i % 2 ? "clebronze" : "cleargent", cat.objet(i % 2 ? "clebronze" : "cleargent")->pile};
    const int bronze = p.etat.sac.compte("clebronze"), silver = p.etat.sac.compte("cleargent");
    CHECK(p.donner(*v.w, "fiole", 1) == 1);  // full
    // The bonus goes: nothing is lost, the six slots over stay.
    p.bonusCases(0);
    CHECK(p.capaciteSac() == 24);
    CHECK(p.etat.sac.taille() == 30);
    CHECK(p.etat.sac.accueil() == 24);
    CHECK(p.etat.sac.compte("clebronze") == bronze);
    CHECK(p.etat.sac.compte("cleargent") == silver);
    // The save keeps them as they are; read back, they are still over.
    {
        const Etat kept = Etat::fromJson(p.etat.toJson(), 0);
        CHECK(kept.capacite == 24);
        CHECK(kept.sac.taille() == 30);
        CHECK(kept.sac.accueil() == 24);
        CHECK(kept.sac.cases == p.etat.sac.cases);
    }
    // Room made in the open slots: what is added goes there, never in a slot over.
    p.etat.sac.cases[3] = {};
    CHECK(p.etat.sac.place(cat, "fiole", 100) == cat.objet("fiole")->pile);
    CHECK(p.donner(*v.w, "fiole", 1) == 0);
    CHECK(p.etat.sac.cases[3].id == "fiole");
    // Nothing is moved into a slot over (onto its pile, swapped with it, nor from one over onto another object)…
    p.etat.sac.cases[26].n = 1;
    const Conteneur before = p.etat.sac;
    v.order(Commande::deplacer(outremonde::kSac, 3, outremonde::kSac, 26));
    CHECK(p.avis() == "Case en trop : on peut la vider, rien n'y entre.");
    v.order(Commande::deplacer(outremonde::kSac, 1, outremonde::kSac, 26));
    v.order(Commande::deplacer(outremonde::kSac, 26, outremonde::kSac, 3));
    CHECK(p.etat.sac.cases == before.cases);
    // … and sorting sends nothing more there: every object is still there, the slots over hold the rest.
    v.order(Commande::trier(outremonde::kSac));
    CHECK(p.etat.sac.compte("clebronze") + p.etat.sac.compte("cleargent") + p.etat.sac.compte("fiole") ==
          before.compte("clebronze") + before.compte("cleargent") + before.compte("fiole"));
    CHECK(p.etat.sac.taille() <= 30);
    // What a slot over holds is taken out to a free slot, or used; emptied, the slots over go, one by one.
    while (p.etat.sac.taille() > 24) {
        const int last = p.etat.sac.taille() - 1;
        const int size = p.etat.sac.taille();
        for (int i = 0; i < 24; ++i) p.etat.sac.cases[static_cast<size_t>(i)] = {};
        v.order(Commande::deplacer(outremonde::kSac, last, outremonde::kSac, 0));
        CHECK(!p.etat.sac.cases[0].vide());
        v.step();
        CHECK(p.etat.sac.taille() == size - 1);
    }
    CHECK(p.etat.sac.taille() == 24);
    CHECK(p.etat.sac.accueil() == 24);
    // A pocket is the bag's own: 30 for good; with the bonus back, 36; never over 48.
    p.etat.sac.cases[0] = {"poche", 1};
    v.order(Commande::utiliser(outremonde::kSac, 0));
    CHECK(p.etat.capacite == 30);
    p.bonusCases(6);
    CHECK(p.etat.sac.taille() == 36);
    p.bonusCases(1000);
    CHECK(p.capaciteSac() == outremonde::kSacMax);
    CHECK(p.etat.sac.taille() == outremonde::kSacMax);
    p.bonusCases(0);
    v.step();
    CHECK(p.etat.sac.taille() == 30);
    // A hostile save: no more slots held than a bag may have.
    Json bad = p.etat.toJson();
    bad["tenues"] = 100000;
    CHECK(Etat::fromJson(bad, 0).sac.taille() <= outremonde::kSacMax);
    bad["tenues"] = -5;
    CHECK(Etat::fromJson(bad, 0).sac.taille() == 30);
}

TEST_CASE("outremonde objets: a chest without its key names the key and says where it is found, for the three kinds") {
    const LevelData& level = world();
    if (level.objects.empty()) return;
    const Catalogue& cat = Catalogue::jeu();
    const std::pair<const char*, const char*> kinds[] = {{"bois", "par terre"}, {"fer", "coffres en bois"}, {"cristal", "coffres en fer"}};
    for (const auto& [kind, source] : kinds) {
        const Objet* key = cat.objet(Partie::cle(kind));
        CHECK(key != nullptr);
        const std::string said = outremonde::sansCle(kind);
        if (key) CHECK(said.find(key->name) != std::string::npos);
        CHECK(said.find(source) != std::string::npos);
        CHECK(said.size() <= 110);  // one line of the HUD's notice at its usual size
        // In the world: Nova at such a chest with an empty bag is told so, long enough to read it, and nothing opens.
        const LevelObject* chest = firstOf(level, outremonde::kCoffre, "sorte", kind);
        CHECK(chest != nullptr);
        if (!chest) continue;
        Visite v;
        v.settle({chest->rect.center().x, chest->rect.bottom()});
        v.step(1, Visite::press(Action::Interact));
        const auto& msgs = v.w->messages();
        const auto it = std::find_if(msgs.begin(), msgs.end(), [&](const WorldMessage& m) { return m.style == WorldMessage::Style::Hint && m.text == said; });
        CHECK(it != msgs.end());
        if (it != msgs.end()) CHECK(it->duration >= 4.5f);
        CHECK(v.p->etat.sac.videEntier());
    }
    // What the messages say is true of the world as built: bronze keys lie in rooms, wooden chests hold silver keys
    // and some lie in rooms, iron chests hold the crystal keys.
    std::set<std::string> lying, inWood, inIron;
    for (const LevelObject& o : level.objects) {
        if (o.type == outremonde::kObjet) lying.insert(o.propStr("objet"));
        if (o.type != outremonde::kCoffre) continue;
        const std::string kind = o.propStr("sorte");
        for (const Pile& pile : outremonde::butin(o)) {
            if (kind == "bois") inWood.insert(pile.id);
            else if (kind == "fer") inIron.insert(pile.id);
        }
    }
    CHECK(lying.contains("clebronze"));
    CHECK(lying.contains("cleargent"));
    CHECK(inWood.contains("cleargent"));
    CHECK(inIron.contains("clecristal"));
}

TEST_CASE("outremonde objets: her key in the bag she dropped — the chest says so and names the bag's region, not « look elsewhere »") {
    const LevelData& level = world();
    if (level.objects.empty()) return;
    const outremonde::Layout layout = outremonde::Layout::of(level);
    const std::pair<const char*, const char*> kinds[] = {{"bois", "Coffre en bois"}, {"fer", "Coffre en fer"}, {"cristal", "Coffre en cristal"}};
    for (const auto& [kind, chestName] : kinds) {
        const LevelObject* chest = firstOf(level, outremonde::kCoffre, "sorte", kind);
        CHECK(chest != nullptr);
        if (!chest) continue;
        Visite v;
        Partie& p = *v.p;
        const Objet* key = p.catalogue().objet(Partie::cle(kind));
        CHECK(key != nullptr);
        if (!key) continue;
        // The bag lies at a balise of the Racines: its region is named.
        const auto at = std::find_if(level.objects.begin(), level.objects.end(), [&](const LevelObject& o) {
            const int room = o.type == "checkpoint" ? layout.roomAt(o.rect.center()) : -1;
            return room >= 0 && layout.rooms[static_cast<size_t>(room)].region == "racines";
        });
        CHECK(at != level.objects.end());
        if (at == level.objects.end()) return;
        const auto region = std::find_if(layout.regions.begin(), layout.regions.end(), [](const outremonde::Region& r) { return r.id == "racines"; });
        CHECK(region != layout.regions.end());
        if (region == layout.regions.end()) return;
        CHECK(p.regionDe(at->rect.center()) == region->name);
        CHECK(p.regionDe({-5000.0f, -5000.0f}).empty());
        // A dropped bag without the key changes nothing.
        outremonde::Chute bag;
        bag.x = at->rect.center().x;
        bag.y = at->rect.bottom();
        bag.piles = {Pile{"fiole", 2}};
        p.etat.chutes.push_back(bag);
        CHECK(outremonde::sansCle(kind, &p) == outremonde::sansCle(kind));
        // With the key, or with a skeleton key: the bag and its region, and no key to look for elsewhere.
        for (const std::string& held : {Partie::cle(kind), std::string("passe")}) {
            p.etat.chutes.back().piles = {Pile{"fiole", 2}, Pile{held, 1}};
            const std::string said = outremonde::sansCle(kind, &p);
            const Objet* lying = p.catalogue().objet(held);  // what is named is what lies in the bag
            CHECK(lying != nullptr);
            if (lying) CHECK(said.find(lying->name) != std::string::npos);
            if (held == "passe") CHECK(said.find(key->name) == std::string::npos);
            CHECK(said != outremonde::sansCle(kind));
            CHECK(said.starts_with(chestName));
            CHECK(said.find("sac tombé") != std::string::npos);
            CHECK(said.find(region->name) != std::string::npos);
            CHECK(said.find("par terre") == std::string::npos);
            CHECK(said.find("en gardent") == std::string::npos);
            CHECK(said.size() <= 120);
        }
        // Two bags: a skeleton key in the first, the chest's key in the second — the key is the one named, with its bag.
        {
            outremonde::Chute other;
            other.x = -5000.0f;  // outside every room: no region to name
            other.y = -5000.0f;
            other.piles = {Pile{Partie::cle(kind), 1}};
            p.etat.chutes.push_back(other);
            const std::string said = outremonde::sansCle(kind, &p);
            CHECK(said.find(key->name) != std::string::npos);
            CHECK(said.find(region->name) == std::string::npos);
            p.etat.chutes.pop_back();
        }
        // In the world: Nova at the chest, her bag empty, is told that.
        const std::string said = outremonde::sansCle(kind, &p);
        v.settle({chest->rect.center().x, chest->rect.bottom()});
        v.step(1, Visite::press(Action::Interact));
        const auto& msgs = v.w->messages();
        CHECK(std::any_of(msgs.begin(), msgs.end(), [&](const WorldMessage& m) { return m.style == WorldMessage::Style::Hint && m.text == said && m.duration >= 4.5f; }));
        // The bag taken back (no bag left): the usual words again.
        p.etat.chutes.clear();
        CHECK(outremonde::sansCle(kind, &p) == outremonde::sansCle(kind));
    }
}

TEST_CASE("outremonde objets: the 48 slots can be bought — four pockets cost less than half the shards the world holds") {
    const LevelData& level = world();
    if (level.objects.empty()) return;
    const Catalogue& cat = Catalogue::jeu();
    const Objet* pocket = cat.objet("poche");
    CHECK(pocket != nullptr);
    if (!pocket) return;
    int shards = 0;
    for (const LevelObject& o : level.objects) {
        if (o.type == "shard") ++shards;  // one shard of the purse each
        if (o.type == outremonde::kCoffre)
            for (const Pile& pile : outremonde::butin(o))
                if (pile.id == "eclat") shards += pile.n;
    }
    CHECK(shards >= 600);
    const int pockets = (outremonde::kSacMax - outremonde::kSacCases) / outremonde::kPocheCases;
    CHECK(pockets == 4);
    CHECK(pocket->pret);
    CHECK(pocket->prix > 0);
    CHECK(pockets * pocket->prix * 2 <= shards);
    // And what its card says is what it does.
    CHECK(pocket->description.find(std::to_string(outremonde::kPocheCases)) != std::string::npos);
    CHECK(pocket->description.find(std::to_string(outremonde::kSacMax)) != std::string::npos);
}

TEST_CASE("outremonde objets: the world as built — chests, their keys, the shop; only what works is found or sold") {
    const LevelData& level = world();
    if (level.objects.empty()) return;
    const Catalogue& cat = Catalogue::jeu();
    std::map<std::string, int> chests, keys;
    std::set<std::string> found, ids;
    int shops = 0;
    for (const LevelObject& o : level.objects) {
        if (o.type == outremonde::kCoffre) {
            CHECK(ids.insert(o.id).second);
            CHECK(o.id.rfind("coffre_", 0) == 0);
            const std::string sorte = o.propStr("sorte");
            CHECK(!Partie::cle(sorte).empty());
            ++chests[Partie::cle(sorte)];
            const std::vector<Pile> loot = outremonde::butin(o);
            CHECK(!loot.empty());
            for (const Pile& p : loot) {
                const Objet* obj = cat.objet(p.id);
                CHECK(obj != nullptr);
                if (!obj) continue;
                if (!obj->pret) std::printf("  %s tient %s, dont l'effet ne marche pas encore\n", o.id.c_str(), p.id.c_str());
                CHECK(obj->pret);
                CHECK(p.n >= 1);
                CHECK(p.id != Partie::cle(sorte));  // never its own key
                found.insert(p.id);
                ++keys[p.id];
            }
            CHECK(outremonde::objetGarde(o));
            CHECK(outremonde::keptOnceTaken(o));
            CHECK(outremonde::resteVisible(o));
        } else if (o.type == outremonde::kObjet) {
            CHECK(ids.insert(o.id).second);
            CHECK(o.id.rfind("objet_", 0) == 0);
            const Objet* obj = cat.objet(o.propStr("objet"));
            CHECK(obj != nullptr);
            if (!obj) continue;
            CHECK(obj->pret);
            CHECK(obj->pile > 0);
            found.insert(obj->id);
            ++keys[obj->id];
            CHECK(outremonde::keptOnceTaken(o));
            CHECK(!outremonde::resteVisible(o));
        } else if (o.type == outremonde::kMarchand) {
            ++shops;
            CHECK(cat.rangBoutique(o.propStr("boutique")) >= 0);
            const outremonde::Layout lay = outremonde::Layout::of(level);
            const int room = lay.roomAt(o.rect.center());
            CHECK(room >= 0);
            if (room >= 0) CHECK(lay.rooms[static_cast<size_t>(room)].id == "seuil");
        }
    }
    CHECK(shops == 4);  // the Épicerie, the Brocante of étape 4 (tests/test_outremonde_base.cpp), the Cartographe, the Forge d'Ardoise
    // No enemy is born on a chest, an object or the shop.
    for (const LevelObject& e : level.objects) {
        if (e.type != "enemy") continue;
        for (const LevelObject& o : level.objects) {
            if (o.type != outremonde::kCoffre && o.type != outremonde::kObjet && o.type != outremonde::kMarchand) continue;
            if (e.rect.intersects(o.rect)) std::printf("  l'ennemi %s recouvre %s\n", e.id.c_str(), o.id.c_str());
            CHECK(!e.rect.intersects(o.rect));
        }
    }
    CHECK(chests["clebronze"] >= 4);
    CHECK(chests["cleargent"] >= 3);
    CHECK(chests["clecristal"] >= 1);
    for (const auto& [key, n] : chests) {
        if (keys[key] < n) std::printf("  %d coffres pour %d %s\n", n, keys[key], key.c_str());
        CHECK(keys[key] >= n);  // a key for every chest (the skeleton key is a bonus)
    }
    // What a shop sells works; what neither a shop nor the world gives is listed (docs/OUTREMONDE.md keeps the list).
    std::set<std::string> sold;
    for (const outremonde::Boutique& b : cat.boutiques())
        for (const std::string& a : b.articles)
            if (const Objet* o = cat.objet(a); o && o->pret) sold.insert(a);
    // (étape 4: what the workbench makes of materials that are themselves to be had)
    // (étape 4 and the closed regions: what a guardian beaten gives — the plan of the teleporter and the key of the
    // Cœur come from the dens of the Amiral and the Prisme)
    const std::set<std::string> gifts = {"eclat", "recep", "statue", "plan", "plantelep", "clecoeur"};
    std::set<std::string> made;
    for (const outremonde::Recette& r : outremonde::recettes()) {
        bool open = true;
        for (const auto& [id, n] : r.besoins) open = open && cat.objet(id) && cat.objet(id)->pret && (found.contains(id) || sold.contains(id) || gifts.contains(id));
        if (open && sold.contains("etabli")) made.insert(r.produit);
    }
    // 2.240: the regions with a file of their own (data/outremonde/monde.json): what their chests and objects give is
    // found too (the lantern of La Forge noyée is in no other place).
    for (const outremonde::Monde::Fichier& f : outremonde::Monde::lire().fichiers) {
        if (f.fichier == outremonde::kLevelFile) continue;
        const auto autre = outremonde::loadLevel(nullptr, f.fichier.c_str());
        if (!autre) continue;
        for (const LevelObject& o : autre->objects) {
            if (o.type == outremonde::kCoffre)
                for (const Pile& p : outremonde::butin(o)) found.insert(p.id);
            else if (o.type == outremonde::kObjet)
                found.insert(o.propStr("objet"));
        }
    }
    for (const Objet& o : cat.objets()) {
        const bool source = made.contains(o.id) || found.contains(o.id) || sold.contains(o.id) || gifts.contains(o.id) ||
                            o.revente > 0;  // the treasures: in the chests of the rooms to come (tables of tools/levelgen/outremonde_om_objets.py), none delivered yet
        if (o.pret && !source) std::printf("  %s marche mais ne se trouve nulle part\n", o.id.c_str());
        CHECK((!o.pret || source));
    }
    // Every type of the step is known to the world's factory.
    for (const char* type : {outremonde::kCoffre, outremonde::kObjet, outremonde::kSacTombe, outremonde::kMarchand, outremonde::kCouronne})
        CHECK(EntityFactory::knows(type));
}

TEST_CASE("outremonde objets: a chest opens with its key, stays open; an object lying there is taken; the shop sells") {
    const LevelData& level = world();
    if (level.objects.empty()) return;
    const LevelObject* chest = firstOf(level, outremonde::kCoffre, "sorte", "bois");
    const LevelObject* key = firstOf(level, outremonde::kObjet, "objet", "clebronze");
    const LevelObject* shop = firstOf(level, outremonde::kMarchand);
    CHECK(chest && key && shop);
    if (!chest || !key || !shop) return;
    Visite v;
    Partie& p = *v.p;
    std::set<std::string> collected;
    v.w->eventObserver = [&](const std::string& src, const std::string& trig) {
        if (trig == "collected") collected.insert(src);
    };
    // The creatures around her felled once her zone is awake (30 December: they see further and strike sooner): what this
    // checks is the chest's shelter, a blow from them would make her invulnerable as well.
    auto calme = [&] {
        for (const auto& e : v.w->enemies())
            if (e->alive() && distance(e->box.center(), v.w->player().center()) < 900.0f) e->kill(*v.w);
    };
    // No key: it stays shut.
    v.settle(feet(*chest));
    calme();
    const int purse = p.etat.bourse;
    v.step(1, Visite::press(Action::Interact));
    v.step(30);
    CHECK(!collected.contains(chest->id));
    CHECK(p.etat.sac.videEntier());
    v.step(360);
    CHECK(!v.w->player().invulnerable());  // a chest that stays shut shelters no one
    // The key lying in another room, then the chest.
    v.w->startAt(feet(*key));
    v.step(40);
    CHECK(collected.contains(key->id));
    CHECK(p.etat.sac.compte("clebronze") == 1);
    v.settle(feet(*chest));
    calme();
    v.step(360);
    CHECK(!v.w->player().invulnerable());
    v.step(1, Visite::press(Action::Interact));
    // Opening it shelters her: nothing hurts her at that step, nor for kCoffreAbri seconds of the world after it.
    CHECK(v.w->player().invulnerable());
    const int hearts = v.w->player().health;
    CHECK(!v.w->player().hurt(*v.w, DamageInfo{}));
    CHECK(v.w->player().health == hearts);
    v.step(30);
    CHECK(collected.contains(chest->id));
    CHECK(p.etat.sac.compte("clebronze") == 0);
    calme();  // its creatures put back as it opened
    v.step(static_cast<int>(outremonde::kCoffreAbri * 120.0f) - 60);
    CHECK(v.w->player().invulnerable());
    v.step(120);
    CHECK(!v.w->player().invulnerable());
    // What it held is told.
    const std::vector<Pile> held = outremonde::butin(*chest);
    CHECK(!held.empty());
    const Objet* first = p.catalogue().objet(held[0].id);
    CHECK(first != nullptr);
    CHECK(std::any_of(v.w->messages().begin(), v.w->messages().end(), [&](const WorldMessage& m) {
        return m.style == WorldMessage::Style::Hint && m.text.rfind(first->name, 0) == 0;
    }));
    int shards = 0;
    for (const Pile& loot : outremonde::butin(*chest)) {
        if (loot.id == "eclat") shards += loot.n;
        else CHECK(p.etat.sac.compte(loot.id) == loot.n);
    }
    CHECK(p.etat.bourse == purse + shards);
    // Opened for good: the next visit shows it open, and it gives nothing twice.
    Save s;
    s.taken = {chest->id, key->id};
    LevelData next = level;
    outremonde::apply(next, s);
    CHECK(next.findObject(key->id) == nullptr);
    const LevelObject* open = next.findObject(chest->id);
    CHECK(open != nullptr);
    if (open) {
        Visite again(next);
        again.p->donner(*again.w, "clebronze", 1);
        again.settle(feet(*open));
        again.step(1, Visite::press(Action::Interact));
        again.step(30);
        CHECK(again.p->etat.sac.compte("clebronze") == 1);
        CHECK(again.p->etat.bourse == 0);
    }
    // The shop: only there, only with the shards, only what works.
    const Catalogue& cat = p.catalogue();
    const outremonde::Boutique& ep = cat.boutiques()[0];
    const int fiole = static_cast<int>(std::find(ep.articles.begin(), ep.articles.end(), "fiole") - ep.articles.begin());
    const int prix = cat.objet("fiole")->prix;
    p.etat.sac = Conteneur(outremonde::kSacCases);
    p.etat.bourse = 2 * prix + 1;
    v.order(Commande::acheter(0, fiole));  // far from the shop
    CHECK(p.etat.sac.videEntier());
    std::string opened;
    v.w->eventObserver = [&](const std::string& src, const std::string& trig) {
        if (trig == outremonde::kOuvrirBoutique) opened = src;
    };
    v.settle(feet(*shop));
    v.step(1, Visite::press(Action::Interact));
    CHECK(opened == shop->id);
    CHECK(p.aLaBoutique(*v.w, 0));
    v.order(Commande::acheter(0, fiole));
    v.order(Commande::acheter(0, fiole));
    CHECK(p.etat.sac.compte("fiole") == 2);
    CHECK(p.etat.bourse == 1);
    v.order(Commande::acheter(0, fiole));  // not enough shards
    CHECK(p.etat.sac.compte("fiole") == 2);
    CHECK(p.etat.bourse == 1);
    p.etat.bourse = 100000;
    for (int i = 0; i < static_cast<int>(ep.articles.size()); ++i) {
        const Objet* o = cat.objet(ep.articles[static_cast<size_t>(i)]);
        const int before = p.etat.bourse;
        v.order(Commande::acheter(0, i));
        CHECK((p.etat.bourse < before) == (o && o->pret));  // what does not work yet is not sold
    }
    // The pocket: sold while it can still be used — never one more than the bag may take, never at 48 slots.
    {
        const int poche = static_cast<int>(std::find(ep.articles.begin(), ep.articles.end(), "poche") - ep.articles.begin());
        CHECK(poche < static_cast<int>(ep.articles.size()));
        CHECK(cat.objet("poche")->prix > 0);  // a datum of objets.json (its bound: « the 48 slots can be bought »)
        CHECK(cat.objet("carte")->prix == 200);
        CHECK(cat.objet("balise")->prix == 150);
        p.etat.sac = Conteneur(outremonde::kSacCases);
        p.etat.capacite = outremonde::kSacMax - outremonde::kPocheCases;  // one pocket from the largest bag
        p.etat.bourse = 5000;
        v.order(Commande::acheter(0, poche));
        CHECK(p.etat.sac.compte("poche") == 1);
        CHECK(p.etat.bourse == 5000 - cat.objet("poche")->prix);
        v.order(Commande::acheter(0, poche));  // a second one could never be used
        CHECK(p.avis() == "Tu portes déjà les poches qu'il te faut : utilise-les depuis le sac.");
        CHECK(p.etat.sac.compte("poche") == 1);
        CHECK(p.etat.bourse == 5000 - cat.objet("poche")->prix);
        p.etat.sac = Conteneur(outremonde::kSacMax);
        p.etat.capacite = outremonde::kSacMax;
        v.order(Commande::acheter(0, poche));
        CHECK(p.avis() == "Le sac a déjà toutes ses cases.");
        CHECK(p.etat.sac.videEntier());
        CHECK(p.etat.bourse == 5000 - cat.objet("poche")->prix);
        p.etat.capacite = outremonde::kSacCases;
        p.etat.bourse = 100000;
    }
    // The map, at the Cartographe's: sold while a region is left to read it in, counting the maps carried.
    {
        const int owl = cat.rangBoutique("cartographe");
        const LevelObject* stall = firstOf(level, outremonde::kMarchand, "boutique", "cartographe");
        CHECK(owl > 0);
        CHECK(stall != nullptr);
        if (owl < 0 || !stall) return;
        const outremonde::Boutique& maps = cat.boutiques()[static_cast<size_t>(owl)];
        const int carte = static_cast<int>(std::find(maps.articles.begin(), maps.articles.end(), "carte") - maps.articles.begin());
        v.order(Commande::acheter(owl, carte));  // at Lumen's stall, not his: refused
        CHECK(p.etat.sac.compte("carte") == 0);
        v.settle(feet(*stall));
        p.etat.sac = Conteneur(outremonde::kSacCases);
        p.etat.cartes.clear();
        for (const outremonde::Region& r : outremonde::Layout::of(v.w->level()).regions)
            if (r.id != "racines") p.etat.cartes.push_back(r.id);  // the Seuil's too: it has nothing to show, it does not count
        p.etat.bourse = 1000;
        v.order(Commande::acheter(owl, carte));
        CHECK(p.etat.sac.compte("carte") == 1);
        CHECK(p.etat.bourse == 800);
        v.order(Commande::acheter(owl, carte));  // the one she carries is for the last region
        CHECK(p.avis() == "Tu as déjà la carte de chaque région à découvrir.");
        CHECK(p.etat.sac.compte("carte") == 1);
        CHECK(p.etat.bourse == 800);
        p.etat.sac = Conteneur(outremonde::kSacCases);
        p.etat.cartes.push_back("racines");
        const int notices = p.avisCompte();
        v.order(Commande::acheter(owl, carte));  // every region read
        CHECK(p.avisCompte() == notices + 1);
        CHECK(p.avis() == "Tu as déjà la carte de chaque région à découvrir.");
        CHECK(p.etat.sac.videEntier());
        CHECK(p.etat.bourse == 800);
        p.etat.bourse = 100000;
        v.settle(feet(*shop));  // back at Lumen's
    }
    // A full bag refuses the purchase and keeps the shards.
    p.etat.sac = Conteneur(outremonde::kSacCases);
    for (Pile& c : p.etat.sac.cases) c = {"clebronze", cat.objet("clebronze")->pile};
    const int kept = p.etat.bourse;
    v.order(Commande::acheter(0, fiole));
    CHECK(p.etat.bourse == kept);
    // She walks away: the shop is closed to her orders.
    v.w->startAt(feet(*chest));
    v.step(60);
    p.etat.sac = Conteneur(outremonde::kSacCases);
    v.order(Commande::acheter(0, fiole));
    CHECK(p.etat.sac.videEntier());
}

// The real game loop (headless): the HUD, the save written as it goes, a purchase ordered as the shop's screen does,
// a life lost that starts the visit again.
TEST_CASE("outremonde objets: an object hidden by a guardian is neither seen nor taken until her event shows it") {
    // L'Archipel des lunes: La Fileuse d'orbites leaves a plan of the base, shown when she is beaten (bossDefeated, spawn).
    LevelData level = world();
    if (level.objects.empty()) return;
    LevelObject* key = nullptr;
    for (LevelObject& o : level.objects)
        if (o.type == outremonde::kObjet && o.propStr("objet") == "clebronze") key = &o;
    CHECK(key != nullptr);
    if (!key) return;
    key->props["objet"] = "plan";
    key->props["hidden"] = true;
    const std::string id = key->id;
    const Vec2 at = feet(*key);
    Visite v(level);
    std::set<std::string> collected;
    v.w->eventObserver = [&](const std::string& src, const std::string& trig) {
        if (trig == "collected") collected.insert(src);
    };
    v.w->startAt(at);
    v.step(40);
    CHECK(!collected.contains(id));
    CHECK(v.p->etat.sac.compte("plan") == 0);
    LevelEntity* e = v.w->entity(id);
    CHECK(e != nullptr);
    if (!e) return;
    CHECK(!e->visible);
    CHECK(e->handleAction(*v.w, "spawn", Json::object()));
    CHECK(e->visible);
    v.w->startAt(at + Vec2{0.0f, -1.0f});
    v.step(40);
    CHECK(collected.contains(id));
    CHECK(v.p->etat.sac.compte("plan") == 1);
}

TEST_CASE("outremonde objets: lives, purse and bag are kept from a visit to the next (headless game loop)") {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    std::error_code ec;
    std::filesystem::remove(Save::file(), ec);
    Application app;
    AppConfig cfg;
    cfg.headless = true;
    cfg.width = 960;
    cfg.height = 540;
    cfg.vsync = false;
    CHECK(app.init(cfg));
    {
        GameServices g(app);
        g.loadAll();
        std::unique_ptr<Scene> scene = makeOutremonde(g);
        CHECK(scene != nullptr);
        if (!scene) {
            app.shutdown();
            return;
        }
        GameScene* game = static_cast<GameScene*>(scene.get());
        app.pushScene(std::move(scene));
        app.runFrames(20);
        Partie* p = game->outremondePartie();
        GameWorld* w = game->world();
        CHECK(p && w);
        if (p && w) {
            CHECK(w->outremonde.get() == p);
            CHECK(w->player().maxHealth() == outremonde::kCoeursDepart);
            const LevelObject* shop = firstOf(w->level(), outremonde::kMarchand);
            CHECK(shop != nullptr);
            const Catalogue& cat = p->catalogue();
            const outremonde::Boutique& ep = cat.boutiques()[0];
            const int fiole = static_cast<int>(std::find(ep.articles.begin(), ep.articles.end(), "fiole") - ep.articles.begin());
            p->gagnerEclats(*w, 150);
            if (shop) {
                w->startAt(feet(*shop));
                app.runFrames(30);
                game->outremondeOrder(Commande::acheter(0, fiole).pack());
            }
            app.runFrames(3);
            Etat saved = Etat::fromJson(Save::load().objets, 0);
            CHECK(saved.vies == outremonde::kViesDepart + 1);
            CHECK(saved.bourse == 150 - cat.objet("fiole")->prix);
            CHECK(saved.sac.compte("fiole") == 1);
            CHECK(!game->outremondeLeaving());
            // No heart left: the visit starts again from the save, a life less.
            w->player().kill(*w);
            for (int i = 0; i < 60 && Etat::fromJson(Save::load().objets, 0).vies != outremonde::kViesDepart; ++i) app.runFrames(10);
            for (int i = 0; i < 60 && app.topScene() == game; ++i) app.runFrames(10);  // the fall, then the visit made again
            app.runFrames(60);
            saved = Etat::fromJson(Save::load().objets, 0);
            CHECK(saved.vies == outremonde::kViesDepart);
            CHECK(saved.sac.compte("fiole") == 1);
            GameScene* again = dynamic_cast<GameScene*>(app.topScene());
            CHECK(again != nullptr);
            if (again && again->outremondePartie() && again->world()) {
                CHECK(again->outremondePartie()->etat.vies == outremonde::kViesDepart);
                CHECK(again->outremondePartie()->etat.sac.compte("fiole") == 1);
                CHECK(again->world()->player().alive());
                CHECK(again->world()->player().health == again->world()->player().maxHealth());
            }
        }
        while (app.topScene()) {
            app.popScene();
            app.runFrames(2);
        }
    }
    app.shutdown();
    std::filesystem::remove(Save::file(), ec);
}

TEST_CASE("outremonde objets: the four shops of the Seuil — the Cartographe sells the maps, the Forge d'Ardoise the balises; Lumen says where until each was opened") {
    const Catalogue& cat = Catalogue::jeu();
    const outremonde::Boutique *lumen = cat.boutique("epicerie"), *maps = cat.boutique("cartographe"), *forge = cat.boutique("ardoise");
    CHECK(lumen && maps && forge && cat.boutique("brocante"));
    if (!lumen || !maps || !forge) return;
    // The shops delivered keep their place in the list (an order « Acheter » names a shop by it): the new ones come after.
    CHECK(cat.rangBoutique("epicerie") == 0);
    CHECK(cat.rangBoutique("brocante") == 1);
    auto sells = [&](const outremonde::Boutique& b, const char* id) {
        const Objet* o = cat.objet(id);
        return o && o->pret && o->prix > 0 && std::find(b.articles.begin(), b.articles.end(), id) != b.articles.end();
    };
    CHECK(sells(*maps, "carte"));
    CHECK(sells(*forge, "balise"));
    CHECK(!sells(*lumen, "carte"));
    CHECK(!sells(*lumen, "balise"));
    for (const outremonde::Boutique* b : {maps, forge}) {
        CHECK(!b->name.empty());
        CHECK(!b->description.empty());  // its greeting, under its name
    }
    // What a keeper says of another shop names a shop there is.
    CHECK(lumen->renvois.size() == 2);
    for (const outremonde::Boutique& b : cat.boutiques())
        for (const auto& [shop, text] : b.renvois) {
            CHECK(cat.boutique(shop) != nullptr);
            CHECK(!text.empty());
            CHECK(text.size() <= 90);  // one line of the shop's notice
        }
    // In the world: each shop that sells something has its keeper at the Seuil, on the ground, none over another.
    const LevelData& level = world();
    if (level.objects.empty()) return;
    const outremonde::Layout layout = outremonde::Layout::of(level);
    std::vector<Rect> stalls;
    for (const outremonde::Boutique& b : cat.boutiques()) {
        const LevelObject* keeper = firstOf(level, outremonde::kMarchand, "boutique", b.id.c_str());
        if (!keeper) std::printf("  pas de marchand pour %s\n", b.id.c_str());
        CHECK(keeper != nullptr);
        if (!keeper) continue;
        const int room = layout.roomAt(keeper->rect.center());
        CHECK(room >= 0);
        if (room >= 0) CHECK(layout.rooms[static_cast<size_t>(room)].id == "seuil");
        for (const Rect& other : stalls) CHECK(!other.intersects(keeper->rect));
        stalls.push_back(keeper->rect);
    }
    CHECK(stalls.size() == cat.boutiques().size());

    // Lumen sends her to the Cartographe until she opened his shop, then to the Forge, then says nothing more; the
    // other keepers send her nowhere.
    Visite v;
    Partie& p = *v.p;
    const int iLumen = cat.rangBoutique("epicerie"), iMaps = cat.rangBoutique("cartographe"), iForge = cat.rangBoutique("ardoise");
    CHECK(p.renvoi(iLumen) == lumen->renvois[0].second);
    CHECK(lumen->renvois[0].first == "cartographe");
    CHECK(p.renvoi(iMaps).empty());
    CHECK(p.renvoi(-1).empty());
    CHECK(p.renvoi(99).empty());
    // A real press at Lumen's stall opens hers, not the others'.
    const LevelObject* stall = firstOf(level, outremonde::kMarchand, "boutique", "epicerie");
    CHECK(stall != nullptr);
    if (!stall) return;
    std::string opened;
    v.w->eventObserver = [&](const std::string& src, const std::string& trig) {
        if (trig == outremonde::kOuvrirBoutique) opened = src;
    };
    v.settle(feet(*stall));
    v.step(1, Visite::press(Action::Interact));
    CHECK(opened == stall->id);
    CHECK(p.etat.boutiques == std::vector<std::string>{"epicerie"});
    CHECK(p.renvoi(iLumen) == lumen->renvois[0].second);
    // At the Cartographe's: a map is bought there, and Lumen names the Forge now.
    const LevelObject* owl = firstOf(level, outremonde::kMarchand, "boutique", "cartographe");
    CHECK(owl != nullptr);
    if (!owl) return;
    v.settle(feet(*owl));
    v.step(1, Visite::press(Action::Interact));
    CHECK(opened == owl->id);
    CHECK(p.renvoi(iLumen) == lumen->renvois[1].second);
    p.etat.bourse = 5000;
    const int carte = static_cast<int>(std::find(maps->articles.begin(), maps->articles.end(), "carte") - maps->articles.begin());
    v.order(Commande::acheter(iMaps, carte));
    CHECK(p.etat.sac.compte("carte") == 1);
    v.order(Commande::acheter(iForge, 0));  // not at that stall: refused
    CHECK(p.etat.sac.compte("balise") == 0);
    p.entrer(*v.w, iForge);
    CHECK(p.renvoi(iLumen).empty());
    p.entrer(*v.w, iForge);  // twice: named once
    CHECK(p.etat.boutiques.size() == 3);
    p.entrer(*v.w, -1);
    p.entrer(*v.w, 99);
    CHECK(p.etat.boutiques.size() == 3);

    // Kept by the save; a hostile key gives what can be read of it.
    const outremonde::Etat back = outremonde::Etat::fromJson(p.etat.toJson(), 0);
    CHECK(back.boutiques == p.etat.boutiques);
    Json bad = p.etat.toJson();
    bad["boutiques"] = Json::array();
    for (int i = 0; i < 40; ++i) bad["boutiques"].push_back("b" + std::to_string(i % 30));
    bad["boutiques"].push_back(12);
    bad["boutiques"].push_back(std::string(200, 'x'));
    const outremonde::Etat read = outremonde::Etat::fromJson(bad, 0);
    CHECK(read.boutiques.size() == outremonde::kBoutiquesMax);
    CHECK(std::set<std::string>(read.boutiques.begin(), read.boutiques.end()).size() == read.boutiques.size());
    bad["boutiques"] = "epicerie";
    CHECK(outremonde::Etat::fromJson(bad, 0).boutiques.empty());
    // A save from before (no key): no shop opened, Lumen says where the maps went.
    Json old = p.etat.toJson();
    old.erase("boutiques");
    Visite again;
    again.p->etat = outremonde::Etat::fromJson(old, 0);
    CHECK(again.p->renvoi(iLumen) == lumen->renvois[0].second);
}

TEST_CASE("outremonde objets: the treasures to sell — the six work, are worth their price, wait in the chests and on the clouds of the Mer de nuages") {
    const Catalogue& cat = Catalogue::jeu();
    int n = 0;
    for (const Objet& o : cat.objets()) {
        if (o.revente <= 0) continue;
        ++n;
        CHECK(o.pret);
        CHECK(o.pile > 0);
        CHECK(o.prix == 0);  // never sold by a shop: found only
        CHECK(o.description.find(std::to_string(o.revente)) != std::string::npos);  // its card says what it is worth
        for (const outremonde::Boutique& b : cat.boutiques()) CHECK(std::find(b.articles.begin(), b.articles.end(), o.id) == b.articles.end());
    }
    CHECK(n == 6);
    // 2.236: the three of the Mer de nuages lie there, each of them at least once, and nowhere else.
    std::string err;
    const auto clouds = outremonde::loadLevel(&err, "outremonde/nuages.json");
    CHECK(clouds.has_value());
    for (const char* id : {"perle", "ambre", "lune"}) {
        const Objet* o = cat.objet(id);
        CHECK((o && o->revente > 0 && o->pile > 0));
        CHECK((clouds && firstOf(*clouds, "om_objet", "objet", id) != nullptr));
        CHECK(firstOf(world(), "om_objet", "objet", id) == nullptr);
    }
    // They get into the bag like any object, pile by pile.
    Visite v;
    CHECK(v.p->donner(*v.w, "lune", 1) == 0);
    CHECK(v.p->etat.sac.compte("lune") == 1);
    CHECK(v.p->donner(*v.w, "statuette", 2) == 0);
    CHECK(v.p->donner(*v.w, "gemme", 1) == 0);
    CHECK(v.p->donner(*v.w, "piece", 3) == 0);
    CHECK(v.p->etat.sac.compte("statuette") == 2);
    CHECK(v.p->etat.sac.compte("piece") == 3);
}

TEST_CASE("outremonde objets: a Boussole des secrets — ten minutes of the world, it stirs near a hidden room never entered, kept in the bag where none is left") {
    const LevelData& level = world();
    if (level.objects.empty()) return;
    const Catalogue& cat = Catalogue::jeu();
    const Objet* compass = cat.objet("boussole");
    CHECK(compass && compass->pret && compass->usage == "boussole" && compass->prix > 0);
    const outremonde::Boutique* maps = cat.boutique("cartographe");
    CHECK(maps && std::find(maps->articles.begin(), maps->articles.end(), "boussole") != maps->articles.end());
    CHECK(outremonde::kBoussolePas == 10 * 60 * kSimHz);
    const outremonde::Layout layout = outremonde::Layout::of(level);
    // A hidden room, and somewhere to stand in its region (something lying on a floor of another of its rooms).
    const outremonde::Room* hidden = nullptr;
    const LevelObject* stand = nullptr;
    std::set<std::string> allHidden;
    for (const outremonde::Room& r : layout.rooms)
        if (r.kind == "cachee") allHidden.insert(r.id);
    CHECK(allHidden.size() >= 2);
    for (const outremonde::Room& r : layout.rooms) {
        if (r.kind != "cachee" || stand) continue;
        for (const LevelObject& o : level.objects) {
            if (o.type != outremonde::kCoffre && o.type != outremonde::kObjet && o.type != "checkpoint") continue;
            const int room = layout.roomAt(o.rect.center());
            if (room < 0 || layout.rooms[static_cast<size_t>(room)].region != r.region || layout.rooms[static_cast<size_t>(room)].kind == "cachee") continue;
            hidden = &r;
            stand = &o;
            break;
        }
    }
    CHECK(hidden && stand);
    if (!hidden || !stand) return;
    auto said = [](const Visite& v, const std::string& text) {
        return std::any_of(v.w->messages().begin(), v.w->messages().end(), [&](const WorldMessage& m) { return m.text == text; });
    };
    {
        Visite v;
        Partie& p = *v.p;
        std::set<std::string> visited;
        p.visitees = &visited;
        CHECK(p.boussoleSignal(*v.w) == 0.0f);  // none at work
        CHECK(p.donner(*v.w, "boussole", 2) == 0);
        v.settle(feet(*stand));
        const int slot = static_cast<int>(std::find_if(p.etat.sac.cases.begin(), p.etat.sac.cases.end(), [](const Pile& c) { return c.id == "boussole"; }) - p.etat.sac.cases.begin());
        v.order(Commande::utiliser(outremonde::kSac, slot));
        CHECK(p.etat.sac.compte("boussole") == 1);
        CHECK(p.etat.boussole == outremonde::kBoussolePas);  // an order of the pause simulates nothing: it costs no time
        v.order(Commande::utiliser(outremonde::kSac, slot));  // one at a time
        CHECK(said(v, "La boussole des secrets vibre déjà."));
        CHECK(p.etat.sac.compte("boussole") == 1);
        // It runs down with the steps of the world.
        v.step(kSimHz);
        CHECK(p.etat.boussole == outremonde::kBoussolePas - kSimHz);
        // The signal: full at the hidden room's wall, weaker farther, none out of reach, none once the room was entered.
        const Vec2 wall{hidden->rect.x - 8.0f, hidden->rect.center().y};
        v.w->startAt(wall);
        const float close = p.boussoleSignal(*v.w);
        CHECK(close > 0.9f);
        v.w->startAt(wall - Vec2{outremonde::kBoussolePortee * 0.5f, 0.0f});
        const float mid = p.boussoleSignal(*v.w);
        // (another hidden room may be nearer there: never weaker than this one's half)
        CHECK(mid >= 0.4f);
        CHECK(mid < close);
        visited = allHidden;
        CHECK(p.boussoleSignal(*v.w) == 0.0f);
        visited.clear();
        visited.insert(hidden->id);
        v.w->startAt(wall);
        CHECK(p.boussoleSignal(*v.w) < close);
        visited.clear();
        v.w->startAt({hidden->rect.center().x, hidden->rect.center().y});  // inside it: found
        {
            std::set<std::string> others = allHidden;
            others.erase(hidden->id);
            visited = others;
            CHECK(p.boussoleSignal(*v.w) == 0.0f);
            visited.clear();
        }
        // Its last steps: it says it stopped, and stirs no more.
        v.settle(feet(*stand));
        p.etat.boussole = 2;
        v.step(1);
        CHECK(p.etat.boussole == 1);
        CHECK(!said(v, "La boussole des secrets s'est arrêtée."));
        v.step(1);
        CHECK(p.etat.boussole == 0);
        CHECK(said(v, "La boussole des secrets s'est arrêtée."));
        CHECK(p.boussoleSignal(*v.w) == 0.0f);
        v.step(5);
        CHECK(p.etat.boussole == 0);
        // No hidden room left to find in this region: refused, kept in the bag.
        for (const outremonde::Room& r : layout.rooms)
            if (r.kind == "cachee" && r.region == hidden->region) visited.insert(r.id);
        v.order(Commande::utiliser(outremonde::kSac, slot));
        CHECK(said(v, "Aucune salle cachée à trouver dans cette région : la boussole reste dans le sac."));
        CHECK(p.etat.sac.compte("boussole") == 1);
        CHECK(p.etat.boussole == 0);
        // Without a scene to say which rooms were entered, none was.
        p.visitees = nullptr;
        v.order(Commande::utiliser(outremonde::kSac, slot));
        CHECK(p.etat.sac.compte("boussole") == 0);
        CHECK(p.etat.boussole == outremonde::kBoussolePas);
    }
    // Kept by the save, in steps; a hostile value is bounded.
    outremonde::Etat e;
    e.boussole = 4321;
    CHECK(outremonde::Etat::fromJson(e.toJson(), 0).boussole == 4321);
    Json j = e.toJson();
    j["boussole"] = -5;
    CHECK(outremonde::Etat::fromJson(j, 0).boussole == 0);
    j["boussole"] = 99999999999.0;
    CHECK(outremonde::Etat::fromJson(j, 0).boussole <= outremonde::kBoussolePas);
    j["boussole"] = "tout le temps";
    CHECK(outremonde::Etat::fromJson(j, 0).boussole == 0);
    j.erase("boussole");
    CHECK(outremonde::Etat::fromJson(j, 0).boussole == 0);
}
