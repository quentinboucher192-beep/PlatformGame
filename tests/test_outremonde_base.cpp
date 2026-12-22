// L'Outremonde, étape 4 « La base » (docs/OUTREMONDE.md) — the plot of the Seuil: its cells and the furniture's
// gravity, what the save keeps of it, the orders that ride on the inputs (16 to 31), the chests of the base and the
// linked chest.

#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <set>

#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/Paths.h"
#include "game/GameServices.h"
#include "game/gameplay/EntityFactory.h"
#include "game/outremonde/BaseMonde.h"
#include "game/outremonde/ObjetsMonde.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/outremonde/Base.h"
#include "game/outremonde/Commande.h"
#include "game/outremonde/Objets.h"
#include "game/outremonde/Outremonde.h"
#include "game/outremonde/Partie.h"
#include "tests/TestFramework.h"

using namespace cosmic;
using outremonde::Base;
using outremonde::Catalogue;
using outremonde::Commande;
using outremonde::EtatBase;
using outremonde::Meuble;
using outremonde::Partie;
using outremonde::Pile;
using outremonde::Pose;
using outremonde::Save;
using outremonde::Usage;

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

/// The world as a first visit gets it; a plot is added where the generator puts it when this world has none yet.
const LevelData& world() {
    static LevelData level = [] {
        std::string err;
        auto l = outremonde::loadLevel(&err);
        if (!l) std::printf("  Outremonde illisible : %s\n", err.c_str());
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

/// A visit of the world, with its rules and its base, as GameScene sets it up.
struct Visite {
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    std::shared_ptr<Partie> p;
    Base* b = nullptr;

    explicit Visite(const Json& cle = nullptr, const Catalogue& cat = Catalogue::jeu()) : p(std::make_shared<Partie>(cat)) {
        res.init(nullptr, &audio);
        w = std::make_unique<GameWorld>(WorldServices{res, audio, content(), nullptr, 0.0f, 1.0f}, WorldMode::Play);
        CHECK(w->load(world()));
        w->setTraining(true);
        w->outremonde = p;
        p->base = Base::creer(*p, cle, world());
        b = p->base.get();
        p->demarrer(*w, 0);
    }
    void step(int n = 1) {
        for (int i = 0; i < n; ++i) stepWorld(*w, InputFrame{}, kDt);
    }
    void press(Action a) {
        PlayerInput in;
        in.pressed[static_cast<int>(a)] = true;
        in.held[static_cast<int>(a)] = true;
        stepWorld(*w, InputFrame::fromPlayerInput(in), kDt);
    }
    void order(Commande k) {
        InputFrame f;
        f.command = k.surPlace().pack();
        stepWorld(*w, f, kDt);
    }
    /// Nova on the plot, in front of the cell (x, 0).
    void sur(int x = 2) {
        const Rect c = b->caseRect(x, 0);
        w->startAt({c.center().x, c.bottom()});
        step(30);
    }
    /// The bag slot holding an object (-1: none), one more of it put in first when asked.
    int slot(const std::string& id, bool add = true) {
        if (add) CHECK(p->etat.sac.ajouter(p->catalogue(), id, 1) == 0);
        for (int i = 0; i < p->etat.sac.taille(); ++i)
            if (!p->etat.sac.cases[static_cast<size_t>(i)].vide() && p->etat.sac.cases[static_cast<size_t>(i)].id == id) return i;
        return -1;
    }
    const Pose* piece(const std::string& id) const {
        for (const Pose& q : b->etat.meubles)
            if (q.id == id) return &q;
        return nullptr;
    }
};
}  // namespace

TEST_CASE("outremonde base: the furniture — each piece an object of the catalogue, the sizes of the design") {
    const Catalogue& cat = Catalogue::jeu();
    CHECK(outremonde::meubles().size() == 15u);
    for (const Meuble& m : outremonde::meubles()) {
        const outremonde::Objet* o = cat.objet(m.id);
        CHECK(o != nullptr);
        if (!o) continue;
        CHECK(o->categorie == "Base");
        CHECK(o->pile > 0);
        CHECK(m.w >= 1 && m.w <= 3 && m.h >= 1 && m.h <= 2);
        CHECK((m.cases > 0) == (m.usage == Usage::Coffre));
        CHECK(outremonde::meuble(m.id) == &m);
    }
    // Every object of the category « Base » is a piece of furniture.
    for (const outremonde::Objet& o : cat.objets())
        if (o.categorie == "Base") CHECK(outremonde::meuble(o.id) != nullptr);
    // The table FU of the design, and the chests' sizes of its catalogue.
    struct Fu {
        const char* id;
        int w, h;
    };
    for (const Fu f : {Fu{"lit", 2, 1}, {"cfer", 1, 1}, {"clie", 1, 1}, {"etabli", 2, 1}, {"serre", 3, 2}, {"vitrine", 2, 2}, {"telep", 2, 2},
                       {"fontaine", 2, 2}, {"niche", 2, 1}, {"lampe", 1, 2}, {"pot", 1, 1}, {"statue", 1, 2}}) {
        const Meuble* m = outremonde::meuble(f.id);
        CHECK(m && m->w == f.w && m->h == f.h);
    }
    CHECK(outremonde::meuble("cbois")->cases == 12);
    CHECK(outremonde::meuble("cfer")->cases == 24);
    CHECK(outremonde::meuble("ccristal")->cases == 48);
    CHECK(outremonde::meuble("fiole") == nullptr);
    // The plot: 8 x 4 at first, 16 x 7 (the design's) at its largest, never smaller from a size to the next.
    CHECK(Base::colonnes(0) == 8);
    CHECK(Base::rangs(0) == 4);
    CHECK(Base::colonnes(outremonde::kBaseNiveauMax) == outremonde::kBaseColonnes);
    CHECK(Base::rangs(outremonde::kBaseNiveauMax) == outremonde::kBaseRangs);
    for (int n = 1; n <= outremonde::kBaseNiveauMax; ++n) CHECK(Base::colonnes(n) >= Base::colonnes(n - 1) && Base::rangs(n) >= Base::rangs(n - 1));
    CHECK(Base::colonnes(99) == outremonde::kBaseColonnes);
    CHECK(Base::rangs(-3) == 4);
}

TEST_CASE("outremonde base: the cells — a piece falls to the ground or onto another, none overlaps, none leaves the plot") {
    Partie p;
    Base b(p);
    CHECK(b.libre(0, 0, 8, 4));
    CHECK(!b.libre(0, 0, 9, 1));
    CHECK(!b.libre(-1, 0, 1, 1));
    CHECK(!b.libre(7, 0, 2, 1));
    CHECK(!b.libre(0, 3, 1, 2));
    // Asked in the air: it falls to the ground.
    CHECK(b.repos(1, 3, 2, 1) == 0);
    b.etat.meubles.push_back({"lit", 1, 0, outremonde::Conteneur(0)});  // cells 1-2 of the ground
    CHECK(b.en(1, 0) == 0);
    CHECK(b.en(2, 0) == 0);
    CHECK(b.en(3, 0) == -1);
    CHECK(b.en(1, 1) == -1);
    // Onto the bed; beside it, the ground; asked inside it: no room.
    CHECK(b.repos(2, 3, 1, 1) == 1);
    CHECK(b.repos(3, 3, 1, 1) == 0);
    CHECK(b.repos(2, 0, 1, 1) == -1);
    CHECK(b.repos(0, 2, 2, 2) == 1);   // a fountain over the bed's first cell rests on it
    CHECK(b.repos(7, 0, 2, 1) == -1);  // out of the plot
    CHECK(b.repos(0, 200, 1, 1) == 0); // asked far over the plot: from its top
    b.etat.meubles.push_back({"lampe", 2, 1, outremonde::Conteneur(0)});  // 1 x 2 on the bed
    CHECK(b.repos(2, 3, 1, 1) == 3);   // on the lamp: the last row
    CHECK(b.repos(2, 3, 1, 2) == -1);  // no room left over it for two rows
    CHECK(b.repos(1, 3, 2, 1) == 3);   // held up by the lamp on one side
    // A larger plot has more room.
    b.etat.niveau = outremonde::kBaseNiveauMax;
    CHECK(b.libre(8, 0, 8, 7));
    CHECK(b.repos(2, 6, 1, 2) == 3);
}

TEST_CASE("outremonde base: what the save keeps — written and read, a save of before, a hostile one") {
    EtatBase e;
    CHECK(EtatBase::fromJson(nullptr) == e);  // a save of the steps before: an empty plot
    CHECK(EtatBase::fromJson(Json::object()) == e);
    CHECK(e.meubles.empty() && e.niveau == 0 && e.lie.taille() == outremonde::kLieCases);
    const Catalogue& cat = Catalogue::jeu();
    e.niveau = 2;
    e.meubles.push_back({"lit", 1, 0, outremonde::Conteneur(0)});
    e.meubles.push_back({"cfer", 4, 0, outremonde::Conteneur(24)});
    e.meubles.back().coffre.cases[5] = {"fiole", 3};
    e.meubles.push_back({"clie", 4, 1, outremonde::Conteneur(0)});
    e.lie.ajouter(cat, "bombe", 2);
    const Json j = e.toJson();
    const EtatBase r = EtatBase::fromJson(j);
    CHECK(r == e);
    CHECK(r.meubles.size() == 3u);
    CHECK(r.meubles[1].coffre.taille() == 24);
    CHECK((r.meubles[1].coffre.cases[5] == Pile{"fiole", 3}));
    CHECK(r.meubles[2].coffre.taille() == 0);
    CHECK(r.lie.compte("bombe") == 2);
    // Through the save's file: the key « base » is kept as it is by the steps that do not know it.
    Save s;
    s.extra["base"] = j;
    s.visited.insert("seuil");
    const Save back = Save::fromJson(s.toJson());
    CHECK(EtatBase::fromJson(jfield(back.extra, "base")) == e);
    CHECK(Save::fromJson(back.toJson()).toJson() == back.toJson());
    // Hostile: each field is checked, the rest dropped.
    const Json bad = Json::parse(R"({"version": 9, "niveau": 99, "lie": [[0, "bombe", 5000], [50, "fiole", 1], "x"],
        "meubles": [{"id": "lit", "x": 0, "y": 0}, {"id": "lit", "x": 1, "y": 0}, {"id": "fiole", "x": 5, "y": 0},
                    {"id": "pot", "x": 99, "y": 0}, {"id": "pot", "x": -1, "y": 0}, {"id": "pot", "x": 4, "y": 7},
                    {"id": "cbois", "x": 6, "y": 0, "cases": [[0, "fiole", 99], [40, "fiole", 1], [1, "inconnu", 1]]},
                    {"id": "pot", "x": "a"}, 7, null, {"id": "lampe", "x": 15, "y": 2, "cases": [[0, "fiole", 1]]}]})");
    const EtatBase h = EtatBase::fromJson(bad);
    CHECK(h.niveau == outremonde::kBaseNiveauMax);
    CHECK(h.lie.compte("bombe") == cat.objet("bombe")->pile);
    CHECK(h.lie.compte("fiole") == 0);
    CHECK(h.meubles.size() == 3u);  // the first bed, the wooden chest, the lamp
    CHECK(h.meubles[0].id == "lit");
    CHECK(h.meubles[1].id == "cbois");
    CHECK(h.meubles[1].coffre.taille() == 12);
    CHECK(h.meubles[1].coffre.compte("fiole") == cat.objet("fiole")->pile);
    CHECK(h.meubles[2].id == "lampe");
    CHECK(h.meubles[2].coffre.taille() == 0);
    for (const char* text : {"[]", "7", "\"base\"", R"({"meubles": {"id": "lit"}})", R"({"niveau": "x", "meubles": [[]], "lie": {}})"})
        CHECK(EtatBase::fromJson(Json::parse(text)).meubles.empty());
    // A piece left hanging by a file changed by hand falls when the base is made.
    Partie p;
    const LevelData none;
    auto b = Base::creer(p, Json::parse(R"({"meubles": [{"id": "pot", "x": 3, "y": 3}, {"id": "lit", "x": 3, "y": 1}]})"), none);
    CHECK(b->etat.meubles.size() == 2u);
    CHECK(b->etat.meubles[0].y == 1);
    CHECK(b->etat.meubles[1].y == 0);
    CHECK(!b->placee());
}

TEST_CASE("outremonde base: the orders ride on the inputs — put down, moved, put away; refused away from the plot") {
    for (const Commande k : {outremonde::poser(23, 15, 6), outremonde::ranger(15, 6), outremonde::bouger(15, 6, 3, 2), outremonde::coffre(15, 6),
                             outremonde::fermerCoffre()}) {
        const Commande r = Commande::unpack(k.pack());
        CHECK(static_cast<int>(r.ordre) >= 16 && static_cast<int>(r.ordre) <= 31);
        CHECK(r.ordre == k.ordre && r.a == k.a && r.b == k.b && r.c == k.c);
    }
    if (world().objects.empty()) return;
    Visite v;
    Base& b = *v.b;
    Partie& p = *v.p;
    CHECK(b.placee());
    CHECK(b.terrainEntier().w == outremonde::kBaseColonnes * outremonde::kBaseCase);
    CHECK(b.terrain().w == 8 * outremonde::kBaseCase);
    CHECK(b.terrain().bottom() == b.terrainEntier().bottom());
    CHECK(b.caseRect(0, 0).bottom() == b.terrainEntier().bottom());
    v.step(60);
    // At the Seuil's balise, far from the plot: nothing is accepted.
    CHECK(!b.surPlace(*v.w));
    const int lit = v.slot("lit");
    CHECK(b.essai(lit, 1, 3) == 0);
    v.order(outremonde::poser(lit, 1, 3));
    CHECK(b.etat.meubles.empty());
    CHECK(p.etat.sac.compte("lit") == 1);
    // On the plot.
    v.sur();
    CHECK(b.surPlace(*v.w));
    (void)p.prendModifie();
    const float t = v.w->time();
    v.order(outremonde::poser(lit, 1, 3));
    CHECK(b.etat.meubles.size() == 1u);
    CHECK(v.piece("lit") && v.piece("lit")->x == 1 && v.piece("lit")->y == 0);
    CHECK(p.etat.sac.compte("lit") == 0);
    CHECK(p.prendModifie());      // the scene writes the save
    CHECK(v.w->time() == t);      // given from a screen: the world did not move
    CHECK(b.rect(*v.piece("lit")) == (Rect{b.terrainEntier().x + 24.0f, b.terrainEntier().bottom() - 24.0f, 48.0f, 24.0f}));
    // A slot that holds no furniture, an empty one, one out of the bag: nothing.
    const int fiole = v.slot("fiole");
    CHECK(b.essai(fiole, 5, 0) == -1);
    v.order(outremonde::poser(fiole, 5, 0));
    v.order(outremonde::poser(20, 5, 0));
    v.order(outremonde::poser(200, 5, 0));
    CHECK(b.etat.meubles.size() == 1u);
    CHECK(p.etat.sac.compte("fiole") == 1);
    // Onto the bed, then no room inside it; a refusal says why.
    const int pot = v.slot("pot");
    p.etat.sac.ajouter(p.catalogue(), "pot", 2);
    v.order(outremonde::poser(pot, 2, 3));
    CHECK(v.piece("pot") && v.piece("pot")->y == 1);
    CHECK(p.etat.sac.compte("pot") == 2);
    const int notices = b.avisCompte();
    v.order(outremonde::poser(pot, 2, 0));
    CHECK(b.etat.meubles.size() == 2u);
    CHECK(b.avisCompte() == notices + 1);
    CHECK(b.avis() == "Pas la place ici.");
    v.order(outremonde::poser(pot, 8, 0));  // out of the first plot
    CHECK(b.etat.meubles.size() == 2u);
    CHECK(p.etat.sac.compte("pot") == 2);
    // The bed moved away: the pot that stood on it falls.
    v.order(outremonde::bouger(1, 0, 5, 3));
    CHECK(v.piece("lit")->x == 5 && v.piece("lit")->y == 0);
    CHECK(v.piece("pot")->x == 2 && v.piece("pot")->y == 0);
    v.order(outremonde::bouger(5, 0, 1, 0));  // asked inside the pot: no room
    CHECK(v.piece("lit")->x == 5);
    v.order(outremonde::bouger(5, 0, 1, 3));  // from above: it rests on the pot
    CHECK(v.piece("lit")->x == 1 && v.piece("lit")->y == 1);
    v.order(outremonde::bouger(2, 1, 7, 0));  // a bed of two cells at the last column: no room
    CHECK(v.piece("lit")->x == 1);
    v.order(outremonde::bouger(6, 3, 0, 0));  // no piece there
    // Put away: back in the bag, and what it held up falls.
    v.order(outremonde::ranger(2, 0));
    CHECK(v.piece("pot") == nullptr);
    CHECK(p.etat.sac.compte("pot") == 3);
    CHECK(v.piece("lit")->y == 0);
    v.order(outremonde::ranger(7, 3));  // nothing there
    CHECK(b.etat.meubles.size() == 1u);
    // A full bag takes nothing back.
    outremonde::Conteneur kept = p.etat.sac;
    for (Pile& c : p.etat.sac.cases) c = {"fiole", p.catalogue().objet("fiole")->pile};
    v.order(outremonde::ranger(1, 0));
    CHECK(b.etat.meubles.size() == 1u);
    CHECK(b.avis() == "Le sac est plein.");
    p.etat.sac = kept;
    // Away from the plot again: put away and moved are refused too.
    v.w->startAt({b.terrainEntier().right() + 400.0f, b.terrainEntier().bottom()});
    v.step(30);
    CHECK(!b.surPlace(*v.w));
    v.order(outremonde::ranger(1, 0));
    v.order(outremonde::bouger(1, 0, 4, 0));
    CHECK(v.piece("lit") && v.piece("lit")->x == 1);
    // Not still: the same order with a step of the world.
    v.sur();
    InputFrame f;
    f.command = outremonde::ranger(1, 0).pack();
    const float before = v.w->time();
    stepWorld(*v.w, f, kDt);
    CHECK(b.etat.meubles.empty());
    CHECK(v.w->time() > before);
    // What was built is what the next visit finds.
    v.order(outremonde::poser(v.slot("lampe"), 0, 0));
    Visite again(b.etat.toJson());
    CHECK(again.b->etat == b.etat);
    CHECK(again.piece("lampe") != nullptr);
}

TEST_CASE("outremonde base: the chests of the base — opened in front of Nova, filled from the bag, the linked ones share") {
    if (world().objects.empty()) return;
    Visite v;
    Base& b = *v.b;
    Partie& p = *v.p;
    const Catalogue& cat = p.catalogue();
    v.sur(2);
    v.order(outremonde::poser(v.slot("cbois"), 2, 0));
    v.order(outremonde::poser(v.slot("cfer"), 3, 0));
    v.order(outremonde::poser(v.slot("clie"), 6, 0));
    v.order(outremonde::poser(v.slot("clie"), 7, 0));
    v.order(outremonde::poser(v.slot("pot"), 1, 0));
    CHECK(b.etat.meubles.size() == 5u);
    CHECK(v.piece("cbois")->coffre.taille() == 12);
    CHECK(v.piece("cfer")->coffre.taille() == 24);
    CHECK(v.piece("clie")->coffre.taille() == 0);
    CHECK(p.coffreOuvert == nullptr);
    // Nothing to open in a pot, nor in an empty cell; a chest too far stays shut.
    v.order(outremonde::coffre(1, 0));
    v.order(outremonde::coffre(5, 0));
    v.order(outremonde::coffre(7, 0));
    CHECK(p.coffreOuvert == nullptr);
    CHECK(b.coffreOuvert() == -1);
    // The wooden chest, in front of her: the container 1 of the orders of étape 2.
    v.order(outremonde::coffre(2, 0));
    CHECK(p.coffreOuvert == &b.etat.meubles[0].coffre);
    CHECK(b.coffreOuvert() == 0);
    p.etat.sac.ajouter(cat, "fiole", 4);
    int fiole = v.slot("fiole", false);
    v.order(Commande::deplacer(outremonde::kSac, fiole, outremonde::kCoffreOuvert, 11));
    CHECK((v.piece("cbois")->coffre.cases[11] == Pile{"fiole", 4}));
    CHECK(p.etat.sac.compte("fiole") == 0);
    v.order(Commande::deplacer(outremonde::kSac, 0, outremonde::kCoffreOuvert, 12));  // a wooden chest has 12 slots
    v.order(Commande::trier(outremonde::kCoffreOuvert));
    CHECK((v.piece("cbois")->coffre.cases[0] == Pile{"fiole", 4}));
    // A chest that holds something is not put away; nor used from there (only what she carries).
    v.order(outremonde::ranger(2, 0));
    CHECK(v.piece("cbois") != nullptr);
    CHECK(b.avis() == "Vide d'abord ce coffre.");
    v.w->player().health = 1;
    v.order(Commande::utiliser(outremonde::kCoffreOuvert, 0));
    CHECK(v.piece("cbois")->coffre.compte("fiole") == 4);
    // Closed by its order; closed too once she walks away, or when the pieces change.
    v.order(outremonde::fermerCoffre());
    CHECK(p.coffreOuvert == nullptr);
    v.order(outremonde::coffre(3, 0));
    CHECK(p.coffreOuvert == &v.piece("cfer")->coffre);
    b.veiller(*v.w);
    CHECK(p.coffreOuvert != nullptr);
    v.sur(7);
    b.veiller(*v.w);
    CHECK(p.coffreOuvert == nullptr);
    v.order(Commande::deplacer(outremonde::kCoffreOuvert, 0, outremonde::kSac, 0));  // no chest open: nothing
    CHECK(v.piece("cbois")->coffre.compte("fiole") == 4);
    // The linked chests: one content for all of them.
    v.order(outremonde::coffre(7, 0));
    CHECK(p.coffreOuvert == &b.etat.lie);
    p.etat.sac.ajouter(cat, "bombe", 3);
    v.order(Commande::deplacer(outremonde::kSac, v.slot("bombe", false), outremonde::kCoffreOuvert, 2));
    CHECK(b.etat.lie.compte("bombe") == 3);
    v.order(outremonde::coffre(6, 0));
    CHECK(p.coffreOuvert == &b.etat.lie);
    v.order(Commande::deplacer(outremonde::kCoffreOuvert, 2, outremonde::kSac, 20));
    CHECK((p.etat.sac.cases[20] == Pile{"bombe", 3}));
    CHECK(b.etat.lie.videEntier());
    // A linked chest is put away even when the others hold something: what they share stays.
    b.etat.lie.ajouter(cat, "bombe", 1);
    v.order(outremonde::ranger(7, 0));
    CHECK(b.etat.meubles.size() == 4u);
    CHECK(p.coffreOuvert == nullptr);  // the pieces changed
    CHECK(b.etat.lie.compte("bombe") == 1);
    // Putting a piece down closes the chest open (the list of pieces may move in memory).
    v.order(outremonde::coffre(6, 0));
    CHECK(p.coffreOuvert != nullptr);
    v.order(outremonde::poser(v.slot("pot"), 7, 0));
    CHECK(p.coffreOuvert == nullptr);
    // The contents come back with the next visit.
    Visite again(b.etat.toJson());
    CHECK(again.piece("cbois") && again.piece("cbois")->coffre.compte("fiole") == 4);
    CHECK(again.b->etat.lie.compte("bombe") == 1);
}

TEST_CASE("outremonde base: the images — a row of the sheet for every piece and every state it shows") {
    const std::vector<std::string>& clips = outremonde::clipsImages();
    const Json anim = Json::parse(FileUtil::readText(Paths::assetsDir() / outremonde::kMeublesAnim).value_or("{}"), nullptr, false);
    CHECK(anim.is_object());
    const Json rows = jfield(anim, "clips");
    CHECK(rows.is_object());
    if (!rows.is_object()) return;
    CHECK(rows.size() == clips.size());
    for (size_t i = 0; i < clips.size(); ++i) {
        CHECK(outremonde::rangImage(clips[i]) == static_cast<int>(i));
        if (!rows.contains(clips[i])) std::printf("  pas d'image pour %s\n", clips[i].c_str());
        CHECK(rows.contains(clips[i]));
        if (rows.contains(clips[i])) CHECK(jget<int>(rows[clips[i]], "row", -1) == static_cast<int>(i));
    }
    CHECK(outremonde::rangImage("nothing") == -1);
    std::error_code ec;
    CHECK(std::filesystem::exists(Paths::assetsDir() / outremonde::kMeublesSheet, ec));
    // Every piece has its image, shut and open for a chest; a frame holds the largest (3 x 2 cells).
    for (const Meuble& m : outremonde::meubles()) {
        Pose q;
        q.id = m.id;
        CHECK(outremonde::rangImage(outremonde::clipDe(q, false)) >= 0);
        CHECK(outremonde::rangImage(outremonde::clipDe(q, true)) >= 0);
        const bool chest = m.usage == Usage::Coffre || m.usage == Usage::CoffreLie;
        CHECK((outremonde::clipDe(q, true) != outremonde::clipDe(q, false)) == chest);
        CHECK(static_cast<float>(m.w) * outremonde::kBaseCase <= static_cast<float>(outremonde::kMeubleW));
        CHECK(static_cast<float>(m.h) * outremonde::kBaseCase <= static_cast<float>(outremonde::kMeubleH));
        const int row = outremonde::rangImage(m.id);
        for (float t : {0.0f, 0.3f, 7.9f}) {
            const Rect src = outremonde::srcImage(row, t, m.w, m.h);
            CHECK(src.w == static_cast<float>(m.w) * outremonde::kBaseCase);
            CHECK(src.h == static_cast<float>(m.h) * outremonde::kBaseCase);
            CHECK(src.x >= 0.0f);
            CHECK(src.right() <= static_cast<float>(outremonde::kMeubleW * outremonde::kMeubleFrames));
            CHECK(src.bottom() == static_cast<float>((row + 1) * outremonde::kMeubleH));  // drawn from the lower left
        }
    }
}

TEST_CASE("outremonde base: the world as built — the plot on solid ground at the Seuil, the Brocante sells what works") {
    std::string err;
    auto built = outremonde::loadLevel(&err);
    CHECK(built.has_value());
    if (!built) return;
    outremonde::apply(*built, Save{});
    const LevelData& level = *built;
    const outremonde::Layout lay = outremonde::Layout::of(level);
    const LevelObject* plot = nullptr;
    const LevelObject* stall = nullptr;
    int plots = 0, hands = 0;
    for (const LevelObject& o : level.objects) {
        if (o.type == outremonde::kTerrain) {
            plot = &o;
            ++plots;
        } else if (o.type == outremonde::kBaseMain) {
            ++hands;
        } else if (o.type == outremonde::kMarchand && o.propStr("boutique") == "brocante") {
            stall = &o;
        }
    }
    CHECK(plots == 1);
    CHECK(hands == 1);
    CHECK(plot && stall);
    if (!plot || !stall) return;
    CHECK(plot->id == "terrain_base");
    CHECK(stall->id == "brocante");
    CHECK(plot->rect.w == outremonde::kBaseColonnes * outremonde::kBaseCase);
    CHECK(plot->rect.h == outremonde::kBaseRangs * outremonde::kBaseCase);
    for (const LevelObject* o : {plot, stall}) {
        const int room = lay.roomAt(o->rect.center());
        CHECK(room >= 0);
        if (room >= 0) CHECK(lay.rooms[static_cast<size_t>(room)].id == "seuil");
    }
    // Solid ground under the whole plot, nothing solid in it (Nova stands in each of its columns); nothing else on it.
    {
        Visite v;
        CHECK(v.b->placee());
        CHECK(v.b->terrainEntier().x == plot->rect.x);
        for (int x = 0; x < outremonde::kBaseColonnes; ++x) {
            const Rect c{plot->rect.x + static_cast<float>(x) * outremonde::kBaseCase, plot->rect.bottom() - outremonde::kBaseCase, outremonde::kBaseCase, outremonde::kBaseCase};
            v.w->startAt({c.center().x, c.bottom()});
            v.step(30);
            const Rect nova = v.w->player().box;
            if (std::abs(nova.bottom() - plot->rect.bottom()) > 1.0f || std::abs(nova.center().x - c.center().x) > 1.0f)
                std::printf("  colonne %d du terrain : Nova en %.1f, %.1f\n", x, nova.center().x, nova.bottom());
            CHECK(std::abs(nova.bottom() - plot->rect.bottom()) <= 1.0f);
            CHECK(std::abs(nova.center().x - c.center().x) <= 1.0f);
        }
    }
    for (const LevelObject& o : level.objects) {
        if (&o == plot || o.type == outremonde::kBaseMain || o.type == "emitter" || o.type == "camera_zone" || o.layer == "background") continue;  // (leaves and the camera: the whole room)
        if (o.rect.intersects(plot->rect)) std::printf("  %s (%s) est sur le terrain\n", o.id.c_str(), o.type.c_str());
        CHECK(!o.rect.intersects(plot->rect));
    }
    CHECK(!stall->rect.intersects(plot->rect));
    // The Brocante: known wares with a price; what it shows works, and the first chests are among it.
    const Catalogue& cat = Catalogue::jeu();
    const outremonde::Boutique* br = cat.boutique("brocante");
    CHECK(br != nullptr);
    if (!br) return;
    std::set<std::string> sold;
    for (const std::string& a : br->articles) {
        const outremonde::Objet* o = cat.objet(a);
        CHECK(o != nullptr);
        if (!o) continue;
        CHECK(o->prix > 0);
        if (o->pret) sold.insert(a);
    }
    CHECK(sold.contains("cbois"));
    CHECK(sold.contains("cfer"));
    CHECK(sold.contains("lampe"));
    CHECK(sold.contains("pot"));
    // A piece that works does something on the plot; one that does not yet cannot be had.
    for (const Meuble& m : outremonde::meubles()) {
        const outremonde::Objet* o = cat.objet(m.id);
        CHECK(o != nullptr);
        if (!o) continue;
        const bool done = m.usage == Usage::Decor || m.usage == Usage::Coffre || m.usage == Usage::CoffreLie || m.usage == Usage::Lit || m.usage == Usage::Fontaine || m.usage == Usage::Vitrine || m.usage == Usage::Statue;
        if (o->pret && !done) std::printf("  %s est en vente sans rien faire encore\n", m.id);
        CHECK((!o->pret || done));
    }
    for (const char* type : {outremonde::kTerrain, outremonde::kBaseMain}) CHECK(EntityFactory::knows(type));
}

TEST_CASE("outremonde base: the hand — Interact lays the plot out, or opens the chest in front of Nova; bought at the Brocante") {
    if (world().objects.empty()) return;
    Visite v;
    Base& b = *v.b;
    Partie& p = *v.p;
    std::vector<std::string> seen;
    v.w->eventObserver = [&](const std::string&, const std::string& trig) {
        if (trig == outremonde::kBaseAmenager || trig == outremonde::kBaseCoffre) seen.push_back(trig);
    };
    // Away from the plot: nothing to interact with.
    const Rect whole = b.terrainEntier();
    v.w->startAt({whole.right() + 200.0f, whole.bottom()});
    v.step(30);
    v.press(Action::Interact);
    v.step(5);
    CHECK(seen.empty());
    // On the plot: the laying out.
    v.sur(2);
    v.press(Action::Interact);
    v.step(5);
    CHECK(seen == std::vector<std::string>({outremonde::kBaseAmenager}));
    // A pot in front of her does nothing: still the laying out. A chest: it opens, as the container 1.
    v.order(outremonde::poser(v.slot("pot"), 2, 0));
    v.step(5);
    v.press(Action::Interact);
    v.step(5);
    CHECK(seen.size() == 2u);
    CHECK(seen.back() == outremonde::kBaseAmenager);
    CHECK(p.coffreOuvert == nullptr);
    v.sur(5);
    v.order(outremonde::poser(v.slot("cfer"), 5, 0));
    v.step(5);
    v.press(Action::Interact);
    v.step(2);
    CHECK(seen.size() == 3u);
    CHECK(seen.back() == outremonde::kBaseCoffre);
    CHECK(v.piece("cfer") != nullptr);
    if (v.piece("cfer")) CHECK(p.coffreOuvert == &v.piece("cfer")->coffre);
    // She walks off the plot: the hand shuts it.
    v.w->startAt({whole.right() + 200.0f, whole.bottom()});
    v.step(10);
    CHECK(p.coffreOuvert == nullptr);
    // The Brocante, as the shop's screen orders: only in front of it, only what works.
    const LevelObject* stall = nullptr;
    for (const LevelObject& o : v.w->level().objects)
        if (o.type == outremonde::kMarchand && o.propStr("boutique") == "brocante") stall = &o;
    if (!stall) return;  // a world of before the step
    const Catalogue& cat = p.catalogue();
    const int shop = cat.rangBoutique("brocante");
    CHECK(shop >= 0);
    const outremonde::Boutique& br = cat.boutiques()[static_cast<size_t>(shop)];
    p.etat.sac = outremonde::Conteneur(outremonde::kSacCases);
    v.sur(2);
    p.etat.bourse = 100000;
    v.order(Commande::acheter(shop, 0));  // far from it
    CHECK(p.etat.sac.videEntier());
    v.w->startAt({stall->rect.center().x, stall->rect.bottom()});
    v.step(60);
    v.press(Action::Interact);
    CHECK(p.aLaBoutique(*v.w, shop));
    for (int i = 0; i < static_cast<int>(br.articles.size()); ++i) {
        const outremonde::Objet* o = cat.objet(br.articles[static_cast<size_t>(i)]);
        const int before = p.etat.bourse;
        v.order(Commande::acheter(shop, i));
        CHECK((p.etat.bourse < before) == (o && o->pret));
        if (o && o->pret) CHECK(p.etat.sac.compte(o->id) == 1);
    }
    CHECK(p.etat.sac.compte("cbois") == 1);
    CHECK(p.etat.sac.compte("lit") == 1);
    CHECK(p.etat.sac.compte("etabli") == 0);
}

// The real game loop (headless): a chest bought, put down and filled as the screens order it, written in the save as
// it goes, there again on the next visit.
TEST_CASE("outremonde base: the plot is kept from a visit to the next (headless game loop)") {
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
        for (int visit = 0; visit < 2; ++visit) {
            std::unique_ptr<Scene> scene = makeOutremonde(g);
            CHECK(scene != nullptr);
            if (!scene) break;
            GameScene* game = static_cast<GameScene*>(scene.get());
            app.pushScene(std::move(scene));
            app.runFrames(20);
            Partie* p = game->outremondePartie();
            GameWorld* w = game->world();
            CHECK(p && w && p->base);
            if (p && w && p->base) {
                Base& b = *p->base;
                CHECK(b.placee());
                if (visit == 0) {
                    CHECK(b.etat.meubles.empty());
                    CHECK(p->etat.sac.ajouter(p->catalogue(), "cbois", 1) == 0);
                    CHECK(p->etat.sac.ajouter(p->catalogue(), "fiole", 3) == 0);
                    const Rect c = b.caseRect(3, 0);
                    w->startAt({c.center().x, c.bottom()});
                    app.runFrames(30);
                    game->outremondeOrder(outremonde::poser(0, 3, 2).pack());
                    app.runFrames(3);
                    CHECK(b.etat.meubles.size() == 1u);
                    game->outremondeOrder(outremonde::coffre(3, 0).pack());
                    app.runFrames(3);
                    CHECK(p->coffreOuvert != nullptr);
                    game->outremondeOrder(Commande::deplacer(outremonde::kSac, 1, outremonde::kCoffreOuvert, 4).pack());
                    app.runFrames(3);
                    const EtatBase saved = EtatBase::fromJson(jfield(Save::load().extra, "base"));
                    CHECK(saved.meubles.size() == 1u);
                    if (saved.meubles.size() == 1) {
                        CHECK(saved.meubles[0].id == "cbois");
                        CHECK(saved.meubles[0].x == 3);
                        CHECK(saved.meubles[0].y == 0);
                        CHECK((saved.meubles[0].coffre.cases[4] == Pile{"fiole", 3}));
                    }
                } else {
                    CHECK(b.etat.meubles.size() == 1u);
                    if (b.etat.meubles.size() == 1) CHECK(b.etat.meubles[0].coffre.compte("fiole") == 3);
                    CHECK(p->etat.sac.compte("fiole") == 0);
                    CHECK(p->etat.sac.compte("cbois") == 0);
                }
            }
            while (app.topScene()) {
                app.popScene();
                app.runFrames(2);
            }
        }
    }
    app.shutdown();
    std::filesystem::remove(Save::file(), ec);
}

TEST_CASE("outremonde base: the fountain gives every heart back; the bed is where she comes back, until a balise") {
    if (world().objects.empty()) return;
    Visite v;
    Base& b = *v.b;
    v.sur(1);
    v.order(outremonde::poser(v.slot("fontaine"), 0, 0));
    v.order(outremonde::poser(v.slot("lit"), 4, 0));
    v.order(outremonde::poser(v.slot("pot"), 7, 0));
    CHECK(b.etat.meubles.size() == 3u);
    Player& nova = v.w->player();
    // The fountain, in front of her: « Interagir » is enough (it rides on the inputs as any press).
    nova.health = 1;
    CHECK(nova.maxHealth() > 1);
    v.step(5);
    v.press(Action::Interact);
    v.step(5);
    CHECK(nova.health == nova.maxHealth());
    CHECK(b.avis() == "La fontaine te rend tous tes cœurs.");
    v.press(Action::Interact);
    v.step(5);
    CHECK(b.avis() == "Tes cœurs sont déjà pleins.");
    // Not from away: nothing in front of her but the plot; a pot does nothing.
    CHECK(!b.utiliser(*v.w, 2));
    v.sur(7);
    nova.health = 1;
    v.press(Action::Interact);
    v.step(5);
    CHECK(nova.health == 1);
    v.w->startAt({b.terrainEntier().right() + 200.0f, b.terrainEntier().bottom()});
    v.step(30);
    nova.health = 1;
    CHECK(!b.utiliser(*v.w, 0));
    CHECK(nova.health == 1);
    // The bed: no return there until she slept in it.
    CHECK(!b.reveil().has_value());
    v.sur(4);
    v.step(5);
    v.press(Action::Interact);
    v.step(5);
    CHECK(b.etat.dort);
    CHECK(b.avis() == "Tu reviendras ici, à ta base.");
    const Rect bed = b.rect(*v.piece("lit"));
    CHECK(b.reveil().has_value());
    if (b.reveil()) CHECK((*b.reveil() == Vec2{bed.center().x, bed.bottom()}));
    // Kept by the save; moved, the return follows the bed.
    Visite again(b.etat.toJson());
    CHECK(again.b->etat.dort);
    CHECK(again.b->reveil().has_value());
    v.order(outremonde::bouger(4, 0, 2, 0));
    CHECK(v.piece("lit")->x == 2);
    if (b.reveil()) CHECK(b.reveil()->x == b.rect(*v.piece("lit")).center().x);
    // A balise touched: the balise again. The bed put away: likewise.
    CHECK(b.quitterLit());
    CHECK(!b.quitterLit());
    CHECK(!b.reveil().has_value());
    v.sur(2);
    v.step(5);
    v.press(Action::Interact);
    v.step(5);
    CHECK(b.etat.dort);
    v.order(outremonde::ranger(2, 0));
    CHECK(v.piece("lit") == nullptr);
    CHECK(!b.etat.dort);
    // A save saying she sleeps in a bed that is not there: she does not.
    Json hostile = b.etat.toJson();
    hostile["lit"] = true;
    CHECK(!EtatBase::fromJson(hostile).dort);
    hostile["lit"] = "oui";
    CHECK(!EtatBase::fromJson(hostile).dort);
}

// The real game loop: asleep in her bed, a life lost brings her back to the base and not to the last balise.
TEST_CASE("outremonde base: a visit starts at the bed she slept in (headless game loop)") {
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
        Vec2 bedFeet{};
        for (int visit = 0; visit < 2; ++visit) {
            std::unique_ptr<Scene> scene = makeOutremonde(g);
            CHECK(scene != nullptr);
            if (!scene) break;
            GameScene* game = static_cast<GameScene*>(scene.get());
            app.pushScene(std::move(scene));
            app.runFrames(20);
            Partie* p = game->outremondePartie();
            GameWorld* w = game->world();
            CHECK(p && w && p->base);
            if (p && w && p->base) {
                Base& b = *p->base;
                if (visit == 0) {
                    CHECK(std::abs(w->player().center().x - b.terrainEntier().center().x) > 300.0f);  // the level's start, far from the plot
                    CHECK(p->etat.sac.ajouter(p->catalogue(), "lit", 1) == 0);
                    const Rect c = b.caseRect(3, 0);
                    w->startAt({c.center().x, c.bottom()});
                    app.runFrames(30);
                    game->outremondeOrder(outremonde::poser(0, 3, 0).pack());
                    app.runFrames(3);
                    CHECK(b.etat.meubles.size() == 1u);
                    CHECK(b.utiliser(*w, 0));
                    app.runFrames(3);
                    CHECK(EtatBase::fromJson(jfield(Save::load().extra, "base")).dort);
                    bedFeet = *b.reveil();
                } else {
                    CHECK(b.etat.dort);
                    const Rect nova = w->player().box;
                    CHECK(std::abs(nova.center().x - bedFeet.x) < 4.0f);
                    CHECK(std::abs(nova.bottom() - bedFeet.y) < 4.0f);
                }
            }
            while (app.topScene()) {
                app.popScene();
                app.runFrames(2);
            }
        }
    }
    app.shutdown();
    std::filesystem::remove(Save::file(), ec);
}

TEST_CASE("outremonde base: the Brocante buys the treasures — only in front of it, only what resells and works") {
    if (world().objects.empty()) return;
    // Today no treasure works yet (none can be found): the game's catalogue sells nothing back.
    {
        Visite v;
        for (const outremonde::Objet& o : v.p->catalogue().objets())
            if (o.revente > 0 && !o.pret) CHECK(v.b->rachat(o.id) == 0);
        CHECK(v.b->rachat("fiole") == 0);
        CHECK(v.b->rachat("nothing") == 0);
        CHECK(!v.b->aVendre());
    }
    // The catalogue of the version where they are found: the same file, the treasures working.
    static const Catalogue cat = [] {
        Json j = Json::parse(FileUtil::readText(Paths::dataDir() / "outremonde" / "objets.json").value_or("{}"), nullptr, false);
        if (j.is_object() && j.contains("objets"))
            for (Json& o : j["objets"])
                if (jget<int>(o, "revente", 0) > 0) o["pret"] = true;
        return Catalogue::fromJson(j);
    }();
    const outremonde::Objet* gem = cat.objet("gemme");
    const outremonde::Objet* statue = cat.objet("statuette");
    CHECK(gem && statue);
    if (!gem || !statue) return;
    CHECK(gem->revente == 80);
    CHECK(statue->revente == 150);
    Visite v(nullptr, cat);
    Base& b = *v.b;
    Partie& p = *v.p;
    const LevelObject* stall = nullptr;
    for (const LevelObject& o : v.w->level().objects)
        if (o.type == outremonde::kMarchand && o.propStr("boutique") == "brocante") stall = &o;
    if (!stall) return;
    CHECK(b.brocante() == cat.rangBoutique("brocante"));
    p.etat.sac.cases[0] = {"gemme", 5};
    p.etat.sac.cases[1] = {"fiole", 2};
    p.etat.sac.cases[2] = {"statuette", 2};
    p.etat.sac.cases[7] = {"gemme", 3};
    CHECK(b.aVendre());
    CHECK(b.rachat("gemme") == 80);
    CHECK(b.rachat("fiole") == 0);
    // Away from the stall: nothing is sold.
    v.sur(2);
    v.order(outremonde::vendre(0, 1));
    v.order(outremonde::vendreTout());
    CHECK(p.etat.bourse == 0);
    CHECK(p.etat.sac.compte("gemme") == 8);
    // In front of it.
    v.w->startAt({stall->rect.center().x, stall->rect.bottom()});
    v.step(60);
    v.press(Action::Interact);
    CHECK(p.aLaBoutique(*v.w, b.brocante()));
    (void)p.prendModifie();
    const int64_t picked = p.etat.ramasses;
    const int lives = p.etat.vies;
    v.order(outremonde::vendre(0, 1));  // one of a pile
    CHECK(p.etat.bourse == 80);
    CHECK((p.etat.sac.cases[0] == Pile{"gemme", 4}));
    CHECK(b.avis() == "Gemme brute : vendu pour 80 éclats.");
    CHECK(p.prendModifie());
    v.order(outremonde::vendre(0, 9));  // more than it holds: what it holds
    CHECK(p.etat.bourse == 80 + 4 * 80);
    CHECK(p.etat.sac.cases[0].vide());
    v.order(outremonde::vendre(0, 1));   // an empty slot
    v.order(outremonde::vendre(1, 1));   // a flask is not bought back
    v.order(outremonde::vendre(200, 1)); // no such slot
    CHECK(p.etat.bourse == 400);
    CHECK(p.etat.sac.compte("fiole") == 2);
    v.order(outremonde::vendre(2));  // the whole pile
    CHECK(p.etat.bourse == 400 + 300);
    CHECK(p.etat.sac.compte("statuette") == 0);
    p.etat.sac.cases[3] = {"statuette", 1};
    v.order(outremonde::vendreTout());  // everything it buys, nothing else
    CHECK(p.etat.bourse == 700 + 3 * 80 + 150);
    CHECK(!b.aVendre());
    CHECK(p.etat.sac.compte("fiole") == 2);
    CHECK(b.avis() == "4 objets vendus pour 390 éclats.");
    // Sold is not picked up: no life comes with it; the purse stops at its limit.
    CHECK(p.etat.ramasses == picked);
    CHECK(p.etat.vies == lives);
    p.etat.bourse = outremonde::kBourseMax - 10;
    p.etat.sac.cases[0] = {"gemme", 1};
    v.order(outremonde::vendre(0));
    CHECK(p.etat.bourse == outremonde::kBourseMax);
}

TEST_CASE("outremonde base: a guardian beaten gives a statue, a plan and its trophy, once; a plan makes the plot grow") {
    if (world().objects.empty()) return;
    Visite v;
    Base& b = *v.b;
    Partie& p = *v.p;
    CHECK(!b.gardiens().empty());
    if (b.gardiens().empty()) return;
    const auto [id, kind] = b.gardiens()[0];
    CHECK(kind == "aieule_racine");
    // Nothing beaten: nothing given.
    CHECK(b.recompenser(*v.w, {}) == 0);
    CHECK(b.recompenser(*v.w, {"coffre_1", "nothing"}) == 0);
    CHECK(p.etat.sac.videEntier());
    CHECK(b.etat.trophees.empty());
    // A full bag: the reward waits, nothing is half given.
    for (Pile& c : p.etat.sac.cases) c = {"clebronze", 1};
    CHECK(b.recompenser(*v.w, {id}) == 0);
    CHECK(b.etat.trophees.empty());
    p.etat.sac.cases[3] = Pile{};  // one slot is not enough for both
    CHECK(b.recompenser(*v.w, {id}) == 0);
    CHECK(p.etat.sac.compte("statue") == 0);
    p.etat.sac = outremonde::Conteneur(outremonde::kSacCases);
    (void)p.prendModifie();
    CHECK(b.recompenser(*v.w, {id}) == 1);
    CHECK(p.etat.sac.compte("statue") == 1);
    CHECK(p.etat.sac.compte("plan") == 1);
    CHECK(b.etat.trophees == std::vector<std::string>({kind}));
    CHECK(p.prendModifie());
    // Once: not again on the next visit.
    CHECK(b.recompenser(*v.w, {id}) == 0);
    Visite again(b.etat.toJson());
    CHECK(again.b->etat.trophees == b.etat.trophees);
    CHECK(again.b->recompenser(*again.w, {id}) == 0);
    CHECK(again.p->etat.sac.videEntier());
    // The plan: the plot grows by one size, on the plot only; the plan is used up.
    const int plan = b.planEnSac();
    CHECK(plan >= 0);
    CHECK(b.colonnes() == 8);
    v.w->startAt({b.terrainEntier().right() + 200.0f, b.terrainEntier().bottom()});
    v.step(30);
    v.order(outremonde::agrandir(plan));
    CHECK(b.etat.niveau == 0);
    v.sur(2);
    v.order(outremonde::agrandir(v.slot("statue", false)));  // not a plan
    CHECK(b.etat.niveau == 0);
    v.order(outremonde::agrandir(plan));
    CHECK(b.etat.niveau == 1);
    CHECK(b.colonnes() == 10);
    CHECK(b.rangs() == 5);
    CHECK(p.etat.sac.compte("plan") == 0);
    CHECK(b.planEnSac() == -1);
    CHECK(b.avis() == "Ton terrain s'agrandit : 10 × 5 cases.");
    v.order(outremonde::poser(v.slot("pot"), 9, 0));  // a column that was out of the plot
    CHECK(v.piece("pot") && v.piece("pot")->x == 9);
    // At its largest, a plan is kept.
    b.etat.niveau = outremonde::kBaseNiveauMax;
    p.etat.sac.ajouter(p.catalogue(), "plan", 1);
    CHECK(b.planEnSac() == -1);
    v.order(outremonde::agrandir(v.slot("plan", false)));
    CHECK(p.etat.sac.compte("plan") == 1);
    CHECK(b.avis() == "Ton terrain est déjà à sa plus grande taille.");
    // The statue stands on the plot; the display case tells its trophies and shows them.
    b.etat.niveau = 1;
    v.order(outremonde::poser(v.slot("statue", false), 0, 0));
    v.order(outremonde::poser(v.slot("vitrine"), 4, 0));
    CHECK(v.piece("statue") && v.piece("vitrine"));
    CHECK(outremonde::clipDe(*v.piece("vitrine"), false, true) == "vitrine_trophee");
    CHECK(outremonde::clipDe(*v.piece("vitrine"), false, false) == "vitrine");
    v.sur(4);
    v.step(5);
    v.press(Action::Interact);
    v.step(5);
    CHECK(b.avis() == "Ta vitrine expose le trophée d'un gardien vaincu.");
    b.etat.trophees.clear();
    v.press(Action::Interact);
    v.step(5);
    CHECK(b.avis() == "Ta vitrine est vide : bats un gardien pour y mettre son trophée.");
    // A hostile key: trophies read as far as they make sense.
    Json hostile = b.etat.toJson();
    hostile["trophees"] = Json::array({"aieule_racine", "aieule_racine", 4, std::string(200, 'x')});
    CHECK(EtatBase::fromJson(hostile).trophees == std::vector<std::string>({"aieule_racine"}));
    hostile["trophees"] = "tout";
    CHECK(EtatBase::fromJson(hostile).trophees.empty());
}
