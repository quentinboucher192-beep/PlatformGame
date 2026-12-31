// L'Outremonde, étape 4 « La base » (docs/OUTREMONDE.md) — the plot of the Seuil: its cells and the furniture's
// gravity, what the save keeps of it, the orders that ride on the inputs (16 to 31), the chests of the base and the
// linked chest.

#include <functional>
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/core/I18n.h"
#include "engine/core/Paths.h"
#include "engine/rendering/Text.h"
#include "game/GameServices.h"
#include "game/gameplay/EntityFactory.h"
#include "game/outremonde/BaseMonde.h"
#include "game/outremonde/ObjetsMonde.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"
#include "ui/widgets/UIContext.h"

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
        // (the sentence of the first visit holds the hand back for its eight seconds: said already, but in its own tests)
        if (cle.is_null()) b->etat.vue = true;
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
    CHECK(std::count_if(h.inconnus.begin(), h.inconnus.end(), [](const Json& m) { return jstr(m, "id") == "lit"; }) == 1);  // the second bed: aside, never a second one on the plot
    CHECK(h.meubles[0].id == "lit");
    CHECK(h.meubles[1].id == "cbois");
    CHECK(h.meubles[1].coffre.taille() == 12);
    CHECK(h.meubles[1].coffre.compte("fiole") == cat.objet("fiole")->pile);
    CHECK(h.meubles[2].id == "lampe");
    CHECK(h.meubles[2].coffre.taille() == 0);
    // A huge list: no more is read than a plot and its aside can hold (and quickly).
    {
        Json huge = Json::object();
        huge["niveau"] = outremonde::kBaseNiveauMax;
        huge["meubles"] = Json::array();
        for (int i = 0; i < 100000; ++i) huge["meubles"].push_back(Json{{"id", "pot"}, {"x", 0}, {"y", 0}});
        huge["meubles"].push_back(Json{{"id", "lampe"}, {"x", 5}, {"y", 0}});
        const EtatBase g = EtatBase::fromJson(huge);
        CHECK(g.meubles.size() + g.inconnus.size() <= EtatBase::kLusMax);
        CHECK(g.meubles.size() <= static_cast<size_t>(Base::colonnes(g.niveau) * Base::rangs(g.niveau)));
        CHECK(g.inconnus.size() == EtatBase::kInconnusMax);
        CHECK(std::none_of(g.meubles.begin(), g.meubles.end(), [](const Pose& q) { return q.id == "lampe"; }));  // past the cap
    }
    // Two passes: a piece written on another's cells never takes the place of one rightly written further on, and
    // the bed she sleeps in keeps its place.
    {
        const Json mixed = Json::parse(R"({"niveau":0,"lit":true,"meubles":[{"id":"pot","x":0,"y":0},{"id":"pot","x":0,"y":0},
            {"id":"lit","x":1,"y":0},{"id":"cbois","x":3,"y":0,"cases":[[0,"fiole",2]]}]})");
        const EtatBase g = EtatBase::fromJson(mixed);
        CHECK(g.meubles.size() == 4u);
        CHECK(g.inconnus.empty());
        CHECK(g.dort);
        for (const Pose& q : g.meubles) {
            if (q.id == "lit") CHECK((q.x == 1 && q.y == 0));
            if (q.id == "cbois") CHECK((q.x == 3 && q.y == 0 && q.coffre.compte("fiole") == 2));
        }
        CHECK(g.meubles[3].id == "pot");  // the covered one, placed last
        CHECK((g.meubles[3].x != 0 || g.meubles[3].y != 0));
    }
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
    CHECK(b.viser(*outremonde::meuble("lit"), -1, 1, 3) == 0);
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
    CHECK(outremonde::meuble("fiole") == nullptr);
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
    v.order(outremonde::bouger(5, 0, 1, 3));  // from above: a bed is used, it never rests on another piece
    CHECK(v.piece("lit")->x == 5 && v.piece("lit")->y == 0);
    CHECK(b.avis() == "Ce meuble se pose au sol, pas sur un autre.");
    v.order(outremonde::bouger(5, 0, 7, 0));  // a bed of two cells at the last column: no room
    CHECK(v.piece("lit")->x == 5);
    v.order(outremonde::bouger(6, 3, 0, 0));  // no piece there
    v.order(outremonde::bouger(2, 0, 5, 3));  // the pot, from above: decor rests on the bed
    CHECK(v.piece("pot")->x == 5 && v.piece("pot")->y == 1);
    v.order(outremonde::bouger(5, 0, 1, 0));  // the bed moved away: the pot falls
    CHECK(v.piece("lit")->x == 1);
    CHECK(v.piece("pot")->x == 5 && v.piece("pot")->y == 0);
    // Put away: back in the bag.
    v.order(outremonde::ranger(5, 0));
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
    CHECK(sold.contains("etabli"));
    CHECK(sold.contains("bois"));
    CHECK(!sold.contains("graine"));
    // A piece that works does something on the plot; one that does not yet cannot be had.
    for (const Meuble& m : outremonde::meubles()) {
        const outremonde::Objet* o = cat.objet(m.id);
        CHECK(o != nullptr);
        if (!o) continue;
        const bool done = m.usage == Usage::Decor || m.usage == Usage::Coffre || m.usage == Usage::CoffreLie || m.usage == Usage::Lit || m.usage == Usage::Fontaine || m.usage == Usage::Vitrine || m.usage == Usage::Niche || m.usage == Usage::Statue || m.usage == Usage::Etabli || m.usage == Usage::Serre ||
                          m.usage == Usage::Teleporteur;  // 2.241: the balises of the closed regions (tests/test_outremonde_voyage.cpp)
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
    CHECK(p.etat.sac.compte("etabli") == 1);  // (since the Brocante sells the driftwood: the workbench works)
    CHECK(p.etat.sac.compte("bois") == 1);
    CHECK(p.etat.sac.compte("graine") == 0);  // (the greenhouse is found nowhere yet: its seeds wait)
}

TEST_CASE("outremonde base: the game as delivered — driftwood bought one by one at the Brocante, a rug and a chest made of it; nothing made sells, the chest made costs more than the chest bought; the greenhouse waits") {
    if (world().objects.empty()) return;
    Visite v;
    Partie& p = *v.p;
    Base& b = *v.b;
    const Catalogue& cat = p.catalogue();
    for (const char* id : {"etabli", "bois", "tapis", "cbois"}) CHECK((cat.objet(id) && cat.objet(id)->pret));
    for (const char* id : {"serre", "graine", "cristal", "pierre", "soie", "ccristal"}) CHECK((cat.objet(id) && !cat.objet(id)->pret));
    // No loop gives shards: only the treasures sell, and none of them is made or bought.
    for (const outremonde::Objet& o : cat.objets()) {
        if (o.revente <= 0) continue;
        CHECK(o.prix == 0);
        for (const outremonde::Recette& r : outremonde::recettes()) CHECK(o.id != r.produit);
    }
    for (const char* id : {"bois", "tapis", "cbois", "etabli"}) CHECK(b.rachat(id) == 0);
    // The chest made of bought wood costs more than the chest bought: finding the wood stays the good plan.
    const outremonde::Recette& chest = outremonde::recettes()[1];
    CHECK(std::string(chest.produit) == "cbois");
    int cost = chest.eclats;
    for (const auto& [id, n] : chest.besoins) cost += n * cat.objet(id)->prix;
    CHECK(cost == 110);
    CHECK(cost > cat.objet("cbois")->prix);
    // Only the open recipes: the rug and the wooden chest, and (2.241) the teleporter, from the Amiral fantôme's plan.
    for (size_t i = 0; i < outremonde::recettes().size(); ++i) {
        const std::string made = outremonde::recettes()[i].produit;
        CHECK(b.recetteOuverte(outremonde::recettes()[i]) == (made == "tapis" || made == "cbois" || made == "telep"));
    }
    const LevelObject* stall = nullptr;
    for (const LevelObject& o : v.w->level().objects)
        if (o.type == outremonde::kMarchand && o.propStr("boutique") == "brocante") stall = &o;
    if (!stall) return;
    const int shop = cat.rangBoutique("brocante");
    const outremonde::Boutique& br = cat.boutiques()[static_cast<size_t>(shop)];
    auto article = [&](const char* id) { return static_cast<int>(std::find(br.articles.begin(), br.articles.end(), id) - br.articles.begin()); };
    p.etat.sac = outremonde::Conteneur(outremonde::kSacCases);
    p.etat.bourse = 150 + 9 * 15 + 20;
    v.w->startAt({stall->rect.center().x, stall->rect.bottom()});
    v.step(60);
    v.press(Action::Interact);
    CHECK(p.aLaBoutique(*v.w, shop));
    v.order(Commande::acheter(shop, article("etabli")));
    for (int i = 0; i < 9; ++i) v.order(Commande::acheter(shop, article("bois")));  // one press a piece, the shop stays open
    CHECK(p.etat.sac.compte("bois") == 9);
    CHECK(p.etat.bourse == 20);
    v.order(Commande::acheter(shop, article("graine")));
    CHECK(p.etat.sac.compte("graine") == 0);
    v.sur(1);
    v.order(outremonde::poser(v.slot("etabli"), 0, 0));
    v.sur(0);
    v.order(outremonde::fabriquer(0));
    v.order(outremonde::fabriquer(1));
    CHECK(p.etat.sac.compte("tapis") == 1);
    CHECK(p.etat.sac.compte("cbois") == 1);
    CHECK(p.etat.sac.compte("bois") == 0);
    CHECK(p.etat.bourse == 0);
    // Back at the Brocante: nothing of it sells.
    v.w->startAt({stall->rect.center().x, stall->rect.bottom()});
    v.step(60);
    CHECK(!b.aVendre());
    v.order(Commande::acheter(shop, article("bois")));  // (no shard left: no wood)
    CHECK(p.etat.sac.compte("bois") == 0);
    v.order(outremonde::vendreTout());
    CHECK(p.etat.bourse == 0);
    CHECK(p.etat.sac.compte("tapis") == 1);
}

// The ground of the starting plot filled by useful pieces (fountain, bed, display case, two chests: its 8 columns): each
// one takes Interact in front of it, and the post at the plot's right end still lays the plot out.
TEST_CASE("outremonde base: a plot full of useful pieces — each answers in front of it, the post still lays the plot out") {
    if (world().objects.empty()) return;
    Visite v;
    Base& b = *v.b;
    std::vector<std::string> seen;
    v.w->eventObserver = [&](const std::string&, const std::string& trig) {
        if (trig == outremonde::kBaseAmenager || trig == outremonde::kBaseCoffre) seen.push_back(trig);
    };
    v.sur(2);
    int x = 0;
    for (const char* id : {"fontaine", "lit", "vitrine", "cbois", "cfer"}) {
        v.order(outremonde::poser(v.slot(id), x, 0));
        CHECK(v.piece(id) != nullptr);
        if (const Meuble* m = outremonde::meuble(id)) x += m->w;
    }
    CHECK(x == b.colonnes());  // not a free cell on the ground
    // In front of the last chest (the column against the post): the chest.
    v.sur(b.colonnes() - 1);
    v.press(Action::Interact);
    v.step(2);
    CHECK(seen == std::vector<std::string>({outremonde::kBaseCoffre}));
    // At the post: the plot itself.
    v.w->startAt({b.terrain().right() + 2.0f, b.terrain().bottom()});
    v.step(30);
    v.press(Action::Interact);
    v.step(5);
    CHECK(seen.size() == 2u);
    if (!seen.empty()) CHECK(seen.back() == outremonde::kBaseAmenager);
}

TEST_CASE("outremonde base: a reward the full bag refused comes as soon as two slots are free, in the same visit") {
    if (world().objects.empty()) return;
    Visite v;
    Base& b = *v.b;
    Partie& p = *v.p;
    if (b.gardiens().empty()) return;
    const auto [id, kind] = b.gardiens()[0];
    for (Pile& c : p.etat.sac.cases) c = {"clebronze", 1};
    CHECK(b.recompenser(*v.w, {id}) == 0);
    v.step(5);  // still full: it waits
    CHECK(b.etat.trophees.empty());
    p.etat.sac.cases[3] = Pile{};  // one slot is not enough for both: nothing is half given
    v.step(5);
    CHECK(p.etat.sac.compte("statue") == 0);
    CHECK(p.etat.sac.compte("plan") == 0);
    p.etat.sac.cases[9] = Pile{};
    (void)p.prendModifie();
    v.step(1);
    CHECK(p.etat.sac.compte("statue") == 1);
    CHECK(p.etat.sac.compte("plan") == 1);
    CHECK(b.etat.trophees == std::vector<std::string>({kind}));
    CHECK(p.prendModifie());  // to be written in the save at once
    v.step(5);  // once
    CHECK(p.etat.sac.compte("statue") == 1);
    CHECK(b.recompenser(*v.w, {id}) == 0);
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

TEST_CASE("outremonde base: the fountain gives every heart back; the bed is where she comes back, until she gets up") {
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
    CHECK(b.avis() == "Tu reviendras ici, à ta base, tant que tu ne te lèves pas de ton lit.");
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
    // She gets up: the last balise again (the balises themselves change nothing to it). Asleep again, the bed put
    // away: likewise. With a portable balise set, the bed says that it comes first.
    v.sur(2);
    v.step(5);
    v.press(Action::Interact);
    v.step(5);
    CHECK(!b.etat.dort);
    CHECK(b.avis() == "Tu reviendras à ta dernière balise.");
    CHECK(!b.reveil().has_value());
    v.p->etat.camp = true;
    v.press(Action::Interact);
    v.step(5);
    CHECK(b.etat.dort);
    CHECK(b.avis() == "Tu reviendras ici, à ta base, une fois ta balise portable utilisée.");
    v.p->etat.camp = false;
    // One bed on the plot; what is used stands on the ground, never on another piece (she could not reach it).
    CHECK(v.p->etat.sac.ajouter(v.p->catalogue(), "lit", 1) == 0);
    v.order(outremonde::poser(v.slot("lit", false), 4, 0));
    CHECK(b.avis() == "Un seul lit sur ton terrain.");
    CHECK(v.p->etat.sac.compte("lit") == 1);
    CHECK(v.p->etat.sac.retirer("lit", 1));
    v.order(outremonde::poser(v.slot("cbois"), 7, 2));  // onto the pot
    CHECK(b.avis() == "Ce meuble se pose au sol, pas sur un autre.");
    CHECK(v.piece("cbois") == nullptr);
    v.order(outremonde::bouger(0, 0, 7, 3));  // the fountain onto the pot (out of the plot anyway)
    CHECK(v.piece("fontaine")->x == 0);
    v.order(outremonde::poser(v.slot("lampe"), 0, 3));  // a lamp on the fountain: decor stacks
    CHECK(v.piece("lampe") && v.piece("lampe")->y == 2);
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
                    // The balises, lit already (the one of the arrival) or touched now, change nothing to it: she comes
                    // back to her bed until she gets up.
                    int touched = 0;
                    for (const LevelObject& o : w->level().objects) {
                        if (o.type != "checkpoint" || touched >= 2) continue;
                        w->startAt({o.rect.center().x, o.rect.bottom()});
                        app.runFrames(20);
                        ++touched;
                    }
                    CHECK(touched == 2);
                    CHECK(b.etat.dort);
                    CHECK(b.reveil().has_value());
                    CHECK(EtatBase::fromJson(jfield(Save::load().extra, "base")).dort);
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

// ------------------------------------------------------------------------------------- the screens, really opened
namespace {
/// The real game loop with its keys and its mouse: the visit, Nova brought onto her plot.
struct Ecrans {
    using Texte = std::pair<std::string, Rect>;
    Application app;
    std::unique_ptr<GameServices> g;
    GameScene* game = nullptr;
    std::vector<Texte> textes;  // what was drawn since it was last cleared

    /// `seme`: writes the save the visit starts from (none: a first visit).
    Ecrans(int width, int height, const char* lang, const std::function<void()>& seme = {}) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        std::error_code ec;
        std::filesystem::remove(Save::file(), ec);
        if (seme) seme();
        AppConfig cfg;
        cfg.headless = true;
        cfg.width = width;
        cfg.height = height;
        cfg.vsync = false;
        app.init(cfg);
        app.headlessDt = 1.0f / 30.0f;
        g = std::make_unique<GameServices>(app);
        g->loadAll();
        app.onSceneRender = [this](bool covered) { g->ui.sceneInput = !covered; };
        g->settings.language = lang;
        g->applySettings();
        app.text().setListener([this](std::string_view t, const Rect& box, const Rect&) { textes.emplace_back(std::string(t), box); });
        std::unique_ptr<Scene> scene = makeOutremonde(*g);
        game = static_cast<GameScene*>(scene.get());
        if (scene) app.pushScene(std::move(scene));
        app.runFrames(20);
        if (game && game->outremondePartie() && game->outremondePartie()->base) game->outremondePartie()->base->etat.vue = true;  // (as Visite)
    }
    ~Ecrans() {  // (also: the game left with a screen of the base open)
        while (app.topScene()) {
            app.popScene();
            app.runFrames(2);
        }
        app.text().setListener(nullptr);
        app.onSceneRender = nullptr;
        g.reset();
        app.shutdown();
        i18n::setLanguage(Language::French);  // (the tests that follow in the same run start in French, as everywhere)
        std::error_code ec;
        std::filesystem::remove(Save::file(), ec);
    }
    Partie& p() { return *game->outremondePartie(); }
    Base& b() { return *p().base; }
    UIContext& ui() { return g->ui; }
    bool ouvert() { return app.topScene() != game; }
    void key(SDL_Scancode sc, SDL_Keycode k) {
        SDL_Event e{};
        e.type = SDL_EVENT_KEY_DOWN;
        e.key.scancode = sc;
        e.key.key = k;
        e.key.down = true;
        SDL_PushEvent(&e);
        e.type = SDL_EVENT_KEY_UP;
        e.key.down = false;
        SDL_PushEvent(&e);
        app.runFrames(3);
    }
    void ok() { key(SDL_SCANCODE_RETURN, SDLK_RETURN); }
    void retour() { key(SDL_SCANCODE_ESCAPE, SDLK_ESCAPE); }
    void click(const Rect& r) {
        const Vec2 c = r.center();
        SDL_Event move{};
        move.type = SDL_EVENT_MOUSE_MOTION;
        move.motion.x = c.x;
        move.motion.y = c.y;
        move.motion.xrel = 2;
        SDL_PushEvent(&move);
        app.runFrames(2);
        SDL_Event down{};
        down.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        down.button.button = SDL_BUTTON_LEFT;
        down.button.down = true;
        down.button.x = c.x;
        down.button.y = c.y;
        SDL_PushEvent(&down);
        SDL_Event up = down;
        up.type = SDL_EVENT_MOUSE_BUTTON_UP;
        up.button.down = false;
        SDL_PushEvent(&up);
        app.runFrames(3);
    }
    bool click(const std::string& id) {
        Rect r;
        if (!ui().navigableRect(id, r)) return false;
        click(r);
        return true;
    }
    /// The arrows until that stop has the focus (the shortest way: its rect against the focused one).
    bool vers(const std::string& id) {
        Rect to;
        if (!ui().navigableRect(id, to)) return false;
        for (int i = 0; i < 80 && !ui().focused(id); ++i) {
            Rect at;
            bool found = false;
            for (const std::string& n : stops)
                if (ui().focused(n) && ui().navigableRect(n, at)) found = true;
            if (!found) return false;
            const Vec2 d = to.center() - at.center();
            // Across first (a row that wraps is entered from the stop above it), down or up when that leads nowhere.
            const std::string before = focusName();
            const bool aligned = at.center().x >= to.x && at.center().x <= to.right();  // (a wide button under a cell)
            if (!aligned && std::abs(d.x) > at.w * 0.5f) key(d.x > 0 ? SDL_SCANCODE_RIGHT : SDL_SCANCODE_LEFT, d.x > 0 ? SDLK_RIGHT : SDLK_LEFT);
            if (focusName() == before && std::abs(d.y) > 1.0f) key(d.y > 0 ? SDL_SCANCODE_DOWN : SDL_SCANCODE_UP, d.y > 0 ? SDLK_DOWN : SDLK_UP);
            if (focusName() == before) return false;
        }
        return ui().focused(id);
    }
    std::vector<std::string> stops;  // the stops of the screen open (set by the test)
    std::string focusName() {
        for (const std::string& n : stops)
            if (ui().focused(n)) return n;
        return {};
    }
    /// Nova in front of that column of her plot, then Interact, really pressed.
    void interagir(int col) {
        const Rect c = b().caseRect(col, 0);
        game->world()->startAt({c.center().x, c.bottom()});
        app.runFrames(30);
        key(SDL_SCANCODE_E, SDLK_E);
        app.runFrames(10);
    }
    /// The texts of the screen open: what is drawn now and was not before it opened (the world waits under it).
    std::vector<Texte> siens(const std::vector<Texte>& avant) {
        textes.clear();
        app.runFrames(1);
        std::vector<Texte> out;
        for (const Texte& t : textes) {
            const bool behind = std::any_of(avant.begin(), avant.end(), [&](const Texte& a) {
                return a.first == t.first && std::abs(a.second.x - t.second.x) < 1.0f && std::abs(a.second.y - t.second.y) < 1.0f;
            });
            if (!behind && t.second.w > 0.0f) out.push_back(t);
        }
        return out;
    }
    std::vector<Texte> maintenant() {
        textes.clear();
        app.runFrames(1);
        return textes;
    }
    /// Every text on the screen, none over another; every stop on the screen, none over another.
    void mesurer(const std::vector<Texte>& mine, const char* what) {
        const Rect screen{0.0f, 0.0f, ui().screenW(), ui().screenH()};
        for (size_t i = 0; i < mine.size(); ++i) {
            const Rect& a = mine[i].second;
            const bool in = a.x >= -0.5f && a.y >= -0.5f && a.right() <= screen.right() + 0.5f && a.bottom() <= screen.bottom() + 0.5f;
            if (!in) std::printf("  hors de l'écran (%s) : %s\n", what, mine[i].first.c_str());
            CHECK(in);
            for (size_t j = i + 1; j < mine.size(); ++j) {
                const bool over = a.expanded(-1.0f).intersects(mine[j].second.expanded(-1.0f));
                if (over) std::printf("  se chevauchent (%s) : « %s » et « %s »\n", what, mine[i].first.c_str(), mine[j].first.c_str());
                CHECK(!over);
            }
        }
        std::vector<Rect> rects;
        for (const std::string& n : stops) {
            Rect r;
            const bool there = ui().navigableRect(n, r);
            if (!there) std::printf("  arrêt absent (%s) : %s\n", what, n.c_str());
            CHECK(there);
            if (there) rects.push_back(r);
        }
        for (size_t i = 0; i < rects.size(); ++i) {
            CHECK(rects[i].x >= -0.5f && rects[i].y >= -0.5f && rects[i].right() <= screen.right() + 0.5f && rects[i].bottom() <= screen.bottom() + 0.5f);
            for (size_t j = i + 1; j < rects.size(); ++j) CHECK(!rects[i].expanded(-0.5f).intersects(rects[j]));
        }
    }
    /// The arrows reach every stop.
    void atteindre(const char* what) {
        for (const std::string& n : stops) {
            const bool got = vers(n);
            if (!got) std::printf("  arrêt hors d'atteinte (%s) : %s\n", what, n.c_str());
            CHECK(got);
        }
    }
};

std::string caseDe(const char* prefix, int row, int col) { return std::string(prefix) + std::to_string(row) + "_" + std::to_string(col); }
}  // namespace

TEST_CASE("outremonde base: its two screens opened by Interact — texts measured, every stop reached, small and large window, both languages, both plots") {
    for (const char* lang : {"fr", "en"})
        for (const int height : {540, 720})
            for (const bool grand : {false, true}) {
                Ecrans e(height * 16 / 9, height, lang);
                CHECK(e.game && e.game->world() && e.game->outremondePartie() && e.game->outremondePartie()->base);
                if (!e.game || !e.game->outremondePartie() || !e.game->outremondePartie()->base) return;
                const std::string what = std::string(lang) + ", " + std::to_string(height) + (grand ? ", 16 × 7" : ", 8 × 4");
                Partie& p = e.p();
                Base& b = e.b();
                const Catalogue& cat = p.catalogue();
                if (grand) {
                    while (Base::colonnes(b.etat.niveau) < 16) ++b.etat.niveau;
                    p.etat.capacite = outremonde::kSacMax;  // (the pockets used: a bag grown without them is tightened at the next step)
                    p.etat.sac.agrandir(outremonde::kSacMax);
                    p.etat.sac.ouvertes = outremonde::kSacMax;
                    e.app.runFrames(3);
                    CHECK(p.etat.sac.taille() == 48);
                    CHECK(p.etat.sac.accueil() == 48);
                }
                CHECK(b.colonnes() == (grand ? 16 : 8));
                CHECK(b.rangs() == (grand ? 7 : 4));
                // Her bag: every kind of furniture (the row « Dans ton sac » at its longest), a plan, things to store.
                for (const Meuble& m : outremonde::meubles()) CHECK(p.etat.sac.ajouter(cat, m.id, 1) == 0);
                CHECK(p.etat.sac.ajouter(cat, "plan", 1) == 0);
                CHECK(p.etat.sac.ajouter(cat, "fiole", 3) == 0);
                p.etat.bourse = outremonde::kBourseMax;
                e.app.runFrames(3);  // the fiole, new, pinned to the bar of objects first: a text of the HUD, not of the screen

                // « Ta base », by Interact on the plot.
                const std::vector<Ecrans::Texte> avant = e.maintenant();
                e.interagir(5);
                CHECK(e.ouvert());
                if (!e.ouvert()) continue;
                e.stops.clear();
                for (int row = 0; row < b.rangs(); ++row)
                    for (int cx = 0; cx < b.colonnes(); ++cx) e.stops.push_back("ombase/" + caseDe("c", row, cx));
                for (size_t i = 0; i < outremonde::meubles().size(); ++i) e.stops.push_back("ombase/m" + std::to_string(i));
                e.stops.push_back("ombase/close");
                if (!grand) e.stops.push_back("ombase/grow");
                e.mesurer(e.siens(avant), ("Ta base, " + what).c_str());
                // (the walk through every stop does not depend on the language: once, in French)
                const bool marche = std::string(lang) == "fr";
                if (marche) e.atteindre(("Ta base, " + what).c_str());
                // A piece held: « Ranger dans le sac » takes the place of « Agrandir le terrain »; its texts measured too.
                CHECK(e.vers("ombase/m0"));
                e.ok();
                e.mesurer(e.siens(avant), ("Ta base, un meuble choisi, " + what).c_str());
                e.retour();  // lets go of the choice
                CHECK(e.ouvert());
                e.retour();
                e.app.runFrames(5);
                CHECK(!e.ouvert());

                // An iron chest put down (24 cells), opened by Interact in front of it.
                const int fer = [&] {
                    for (int i = 0; i < p.etat.sac.taille(); ++i)
                        if (p.etat.sac.cases[static_cast<size_t>(i)].id == "cfer") return i;
                    return -1;
                }();
                e.game->outremondeOrder(outremonde::poser(fer, 2, 0).pack());
                e.app.runFrames(3);
                CHECK(b.en(2, 0) >= 0);
                const std::vector<Ecrans::Texte> avant2 = e.maintenant();
                e.interagir(2);
                CHECK(e.ouvert());
                CHECK(p.coffreOuvert != nullptr);
                if (!e.ouvert() || !p.coffreOuvert) continue;
                e.stops.clear();
                for (int i = 0; i < p.coffreOuvert->taille(); ++i) e.stops.push_back("omcoffre/" + caseDe("k", i / 12, i % 12));
                for (int i = 0; i < p.etat.sac.taille(); ++i) e.stops.push_back("omcoffre/" + caseDe("s", i / 12, i % 12));
                for (const char* n : {"sortk", "sorts", "close"}) e.stops.push_back(std::string("omcoffre/") + n);
                e.mesurer(e.siens(avant2), ("Coffre, " + what).c_str());
                if (marche) e.atteindre(("Coffre, " + what).c_str());
                CHECK(e.vers("omcoffre/s0_0"));
                e.ok();  // an object held: the line of help changes
                e.mesurer(e.siens(avant2), ("Coffre, un objet tenu, " + what).c_str());
                // The game is left with the screen open (the destructor): nothing dangles.
            }
}

TEST_CASE("outremonde base: a whole round on its screens — chosen, put down, taken, moved, put away, stored, taken back, sorted, closed; keyboard then mouse") {
    for (const bool souris : {false, true}) {
        Ecrans e(1280, 720, "fr");
        CHECK(e.game && e.game->outremondePartie() && e.game->outremondePartie()->base);
        if (!e.game || !e.game->outremondePartie() || !e.game->outremondePartie()->base) return;
        Partie& p = e.p();
        Base& b = e.b();
        const Catalogue& cat = p.catalogue();
        CHECK(p.etat.sac.ajouter(cat, "cbois", 1) == 0);
        CHECK(p.etat.sac.ajouter(cat, "fiole", 3) == 0);
        CHECK(p.etat.sac.ajouter(cat, "bombe", 1) == 0);
        e.stops = {"ombase/m0", "ombase/close", "ombase/stow"};
        for (int row = 0; row < 4; ++row)
            for (int cx = 0; cx < 8; ++cx) e.stops.push_back("ombase/" + caseDe("c", row, cx));
        auto act = [&](const std::string& id) {
            if (souris) {
                CHECK(e.click(id));
            } else {
                const bool got = e.vers(id);
                if (!got) std::printf("  arrêt non atteint : %s (focus [%s])\n", id.c_str(), e.focusName().c_str());
                CHECK(got);
                e.ok();
            }
        };
        e.interagir(6);
        CHECK(e.ouvert());
        if (!e.ouvert()) continue;
        // Chosen in the bag, put down from above: it falls to the ground.
        act("ombase/m0");
        act("ombase/c3_2");
        CHECK(b.etat.meubles.size() == 1u);
        if (b.etat.meubles.size() != 1) continue;
        CHECK(b.etat.meubles[0].id == "cbois");
        CHECK(b.etat.meubles[0].x == 2);
        CHECK(b.etat.meubles[0].y == 0);
        CHECK(p.etat.sac.compte("cbois") == 0);
        // Taken, moved.
        act("ombase/c0_2");
        act("ombase/c0_4");
        CHECK(b.etat.meubles[0].x == 4);
        // A piece two cells wide (the bed), taken by one cell: its other cell moves it one column; pressed again on
        // the cell it was taken by, it stays where it is.
        {
            CHECK(p.etat.sac.ajouter(cat, "lit", 1) == 0);
            int slot = -1;
            for (int i = 0; i < p.etat.sac.taille(); ++i)
                if (p.etat.sac.cases[static_cast<size_t>(i)].id == "lit") slot = i;
            e.game->outremondeOrder(outremonde::poser(slot, 0, 0).pack());
            e.app.runFrames(3);
            auto lit = [&]() -> const Pose* {
                for (const Pose& q : b.etat.meubles)
                    if (q.id == "lit") return &q;
                return nullptr;
            };
            CHECK(lit() && lit()->x == 0);
            act("ombase/c0_0");
            act("ombase/c0_1");
            CHECK(lit() && lit()->x == 1);
            act("ombase/c0_1");
            act("ombase/c0_1");
            CHECK(lit() && lit()->x == 1);
            act("ombase/c0_2");  // by its right cell
            act("ombase/c0_2");
            CHECK(lit() && lit()->x == 1);
            act("ombase/c0_2");  // … and the cell pressed becomes its left one: back one column
            act("ombase/c0_0");
            CHECK(lit() && lit()->x == 0);
            e.game->outremondeOrder(outremonde::ranger(0, 0).pack());
            e.app.runFrames(3);
            CHECK(lit() == nullptr);
            CHECK(p.etat.sac.retirer("lit", 1));
            e.app.runFrames(2);
        }
        // Taken, put away by its button; then put down again.
        act("ombase/c0_4");
        act("ombase/stow");
        CHECK(b.etat.meubles.empty());
        if (!souris) CHECK(e.ui().focused("ombase/close"));  // the button is gone: the keys are on « Fermer »
        CHECK(p.etat.sac.compte("cbois") == 1);
        act("ombase/m0");
        act("ombase/c0_1");
        CHECK(b.etat.meubles.size() == 1u);
        act("ombase/close");
        e.app.runFrames(5);
        CHECK(!e.ouvert());

        // The chest, by Interact in front of it: stored, taken back, sorted, closed.
        e.interagir(1);
        CHECK(e.ouvert());
        CHECK(p.coffreOuvert != nullptr);
        if (!e.ouvert() || !p.coffreOuvert) continue;
        e.stops = {"omcoffre/sortk", "omcoffre/sorts", "omcoffre/close"};
        for (int i = 0; i < 12; ++i) e.stops.push_back("omcoffre/" + caseDe("k", 0, i));
        for (int i = 0; i < 24; ++i) e.stops.push_back("omcoffre/" + caseDe("s", i / 12, i % 12));
        const int fioles = [&] {
            for (int i = 0; i < p.etat.sac.taille(); ++i)
                if (p.etat.sac.cases[static_cast<size_t>(i)].id == "fiole") return i;
            return 0;
        }();
        const int bombes = [&] {
            for (int i = 0; i < p.etat.sac.taille(); ++i)
                if (p.etat.sac.cases[static_cast<size_t>(i)].id == "bombe") return i;
            return 0;
        }();
        act("omcoffre/" + caseDe("s", fioles / 12, fioles % 12));
        act("omcoffre/k0_5");
        CHECK(p.coffreOuvert->compte("fiole") == 3);
        CHECK(p.etat.sac.compte("fiole") == 0);
        act("omcoffre/" + caseDe("s", bombes / 12, bombes % 12));
        act("omcoffre/k0_3");
        CHECK(p.coffreOuvert->compte("bombe") == 1);
        act("omcoffre/sortk");  // sorted: the two piles at the front
        CHECK(!p.coffreOuvert->cases[0].vide());
        CHECK(!p.coffreOuvert->cases[1].vide());
        CHECK(p.coffreOuvert->cases[5].vide());
        act("omcoffre/k0_0");
        act("omcoffre/s1_7");
        CHECK(!p.etat.sac.cases[19].vide());
        act("omcoffre/sorts");
        CHECK(p.etat.sac.cases[19].vide());
        CHECK(p.coffreOuvert->compte("fiole") + p.coffreOuvert->compte("bombe") + p.etat.sac.compte("fiole") + p.etat.sac.compte("bombe") == 4);
        act("omcoffre/close");
        e.app.runFrames(5);
        CHECK(!e.ouvert());
        CHECK(p.coffreOuvert == nullptr);
        // Written as it went.
        const EtatBase saved = EtatBase::fromJson(jfield(Save::load().extra, "base"));
        CHECK(saved.meubles.size() == 1u);
    }
}

TEST_CASE("outremonde base: the screen of the sale opened from the Brocante — texts measured, every stop reached, one, a pile, everything sold; both sizes, both languages") {
    // The three treasures work whatever the game's catalogue says of them (« prêt » since 2.199: before, the test made
    // them work for its own length); the catalogue is given back as it was.
    const char* tresors[] = {"statuette", "gemme", "piece"};
    const outremonde::Objet* un = Catalogue::jeu().objet("statuette");
    const bool etait = un && un->pret;
    auto pret = [&](bool on) {
        for (const char* id : tresors)
            if (const outremonde::Objet* o = Catalogue::jeu().objet(id)) const_cast<outremonde::Objet*>(o)->pret = on;
    };
    struct Rend {  // given back whatever happens, a CHECK that fails and leaves the test included
        std::function<void(bool)> f;
        bool etait;
        ~Rend() { f(etait); }
    } rend{pret, etait};
    pret(true);
    for (const char* lang : {"fr", "en"})
        for (const int height : {540, 720}) {
            Ecrans e(height * 16 / 9, height, lang);
            CHECK(e.game && e.game->world() && e.game->outremondePartie() && e.game->outremondePartie()->base);
            if (!e.game || !e.game->outremondePartie() || !e.game->outremondePartie()->base) break;
            const std::string what = std::string("Vente, ") + lang + ", " + std::to_string(height);
            Partie& p = e.p();
            const Catalogue& cat = p.catalogue();
            const outremonde::Objet* piece = cat.objet("piece");
            const outremonde::Objet* gemme = cat.objet("gemme");
            const outremonde::Objet* statuette = cat.objet("statuette");
            CHECK(piece && gemme && statuette);
            if (!piece || !gemme || !statuette) break;
            CHECK(p.etat.sac.ajouter(cat, "piece", piece->pile) == 0);  // « ×n » at its widest
            CHECK(p.etat.sac.ajouter(cat, "gemme", 3) == 0);
            CHECK(p.etat.sac.ajouter(cat, "statuette", 1) == 0);
            CHECK(p.etat.sac.ajouter(cat, "fiole", 2) == 0);  // not bought by the Brocante: never shown
            p.etat.bourse = outremonde::kBourseMax - 100000;  // the purse at its widest once sold
            const LevelObject* stall = e.game->world()->level().findObject("brocante");
            CHECK(stall != nullptr);
            if (!stall) break;
            const std::vector<Ecrans::Texte> avant = e.maintenant();
            e.game->world()->startAt({stall->rect.center().x, stall->rect.bottom()});
            e.app.runFrames(30);
            e.key(SDL_SCANCODE_E, SDLK_E);
            e.app.runFrames(15);
            CHECK(e.ouvert());
            if (!e.ouvert()) continue;
            // « Vendre », in the shop, opens the sale.
            e.stops = {"omshop/sell", "omshop/close"};
            for (int i = 0; i < 16; ++i) e.stops.push_back("omshop/a" + std::to_string(i));
            CHECK(e.vers("omshop/sell"));
            std::vector<Ecrans::Texte> dessous = e.maintenant();  // the world and the shop, as they stay under the sale
            dessous.insert(dessous.end(), avant.begin(), avant.end());
            e.ok();
            e.app.runFrames(15);
            e.stops = {"omvente/v0", "omvente/v1", "omvente/v2", "omvente/one", "omvente/pile", "omvente/all", "omvente/close"};
            Rect r;
            CHECK(e.ui().navigableRect("omvente/v0", r));
            CHECK(!e.ui().navigableRect("omvente/v3", r));  // the fioles are not for sale
            // (the shop under the sale still draws, hidden by the opaque panel: only what the sale adds is measured)
            e.mesurer(e.siens(dessous), what.c_str());
            e.atteindre(what.c_str());
            // One sold, a pile sold, everything sold: the purse takes each, never past its limit.
            const int avantVente = p.etat.bourse;
            const int pieces = p.etat.sac.compte("piece");
            CHECK(e.vers("omvente/v0"));
            const std::string premier = p.etat.sac.cases[0].id;
            const outremonde::Objet* o0 = cat.objet(premier);
            CHECK(o0 != nullptr);
            CHECK(e.vers("omvente/one"));
            e.ok();
            CHECK(p.etat.bourse == avantVente + (o0 ? o0->revente : 0));
            CHECK(p.etat.sac.compte(premier) == (premier == "piece" ? pieces : premier == "gemme" ? 3 : 1) - 1);
            CHECK(e.vers("omvente/pile"));
            e.ok();
            CHECK(p.etat.sac.compte(premier) == 0);
            CHECK(e.vers("omvente/all"));
            e.ok();
            CHECK(p.etat.sac.compte("piece") + p.etat.sac.compte("gemme") + p.etat.sac.compte("statuette") == 0);
            CHECK(p.etat.sac.compte("fiole") == 2);
            CHECK(p.etat.bourse <= outremonde::kBourseMax);
            CHECK(p.etat.bourse == std::min(outremonde::kBourseMax, avantVente + pieces * piece->revente + 3 * gemme->revente + statuette->revente));
            CHECK(e.ui().focused("omvente/close"));  // nothing left to sell: the keys are on « Fermer »
            e.ok();
            e.app.runFrames(5);
            // The game is left with the shop open.
        }
    pret(etait);
}

// What the second reading asked for (2.198): a later version's pieces survive this one, the preview and the order agree,
// no second bed is sold.
TEST_CASE("outremonde base: unknown pieces and keys of a later version are written back; no bed sold twice; the trial refuses what the order refuses") {
    if (world().objects.empty()) return;
    // A save of a later version: a piece and a key this one does not know, a chest it does.
    const Json later = Json::parse(R"({"version":3,"niveau":0,"lie":[],"serre2":{"graines":[1,2,3]},
        "meubles":[{"id":"cbois","x":0,"y":0,"cases":[{"id":"fiole","n":2}]},
                   {"id":"aquarium","x":4,"y":0,"cases":[{"id":"poisson_dore","n":1}],"eau":7}]})");
    const EtatBase e = EtatBase::fromJson(later);
    CHECK(e.meubles.size() == 1u);
    CHECK(e.inconnus.size() == 1u);
    const Json back = e.toJson();
    CHECK(jfield(back, "serre2") == jfield(later, "serre2"));
    CHECK(jfield(back, "meubles").size() == 2u);
    if (jfield(back, "meubles").size() == 2) CHECK(jfield(back, "meubles")[0] == jfield(later, "meubles")[1]);  // the unknown one first
    CHECK(EtatBase::fromJson(back) == e);  // read again: the same
    // Through a visit (the plot laid out, saved): still there.
    {
        Visite v(later);
        CHECK(v.b->etat.inconnus.size() == 1u);
        v.sur();
        v.order(outremonde::poser(v.slot("pot"), 6, 0));
        CHECK(v.piece("pot") != nullptr);
        const Json saved = v.b->etat.toJson();
        CHECK(jfield(saved, "meubles").size() == 3u);
        CHECK(jfield(saved, "meubles")[0] == jfield(later, "meubles")[1]);
        CHECK(jfield(saved, "serre2") == jfield(later, "serre2"));
    }
    // Hostile: too many unknown pieces, a huge one, a huge key — bounded.
    {
        Json many = Json::object();
        many["meubles"] = Json::array();
        for (int i = 0; i < 500; ++i) many["meubles"].push_back(Json{{"id", "x" + std::to_string(i)}, {"x", 0}, {"y", 0}});
        many["meubles"].push_back(Json{{"id", "gros"}, {"blob", std::string(100000, 'a')}});
        many["enorme"] = std::string(100000, 'b');
        for (int i = 0; i < 100; ++i) many["k" + std::to_string(i)] = i;
        const EtatBase h = EtatBase::fromJson(many);
        CHECK(h.inconnus.size() == EtatBase::kInconnusMax);
        CHECK(h.autres.size() <= 16u);
        CHECK(!h.autres.contains("enorme"));
        CHECK(h.toJson().dump().size() < 64u * 1024u);
    }
    // The trial says what the order will do: a chest aimed above a lamp, a second bed — no place.
    {
        Visite v;
        v.sur();
        v.order(outremonde::poser(v.slot("lampe"), 1, 0));
        v.order(outremonde::poser(v.slot("lit"), 3, 0));
        CHECK(v.piece("lampe") && v.piece("lit"));
        const int chest = v.slot("cbois"), bed = v.slot("lit"), pot = v.slot("pot");
        // (Base::viser is what the screen's preview draws and what the orders do)
        const Base& b = *v.b;
        auto de = [&](const char* id) { return *outremonde::meuble(id); };
        CHECK(chest >= 0 && bed >= 0 && pot >= 0);
        CHECK(b.viser(de("cbois"), -1, 1, 3) < 0);  // it would rest on the lamp: refused
        CHECK(b.viser(de("cbois"), -1, 6, 3) == 0);
        CHECK(b.viser(de("lit"), -1, 6, 3) < 0);    // a second bed
        CHECK(b.viser(de("pot"), -1, 3, 3) == 1);   // decor on the bed: it rests on it
        // A press on an occupied cell aims above it; on a cell of the piece held, at that cell.
        const int litPose = b.en(3, 0);
        CHECK(b.rangVise(3, 0) == 1);
        CHECK(b.rangVise(3, 0, litPose) == 0);
        // The bed held, aimed at its other column: it moves one column (the preview shows it, the order does it).
        CHECK(b.viser(de("lit"), litPose, 4, b.rangVise(4, 0, litPose)) == 0);
        v.order(outremonde::bouger(3, 0, 4, 0));
        CHECK(v.piece("lit") && v.piece("lit")->x == 4);
        // Two pots, one on the other; the lower one taken and aimed at the free cell above the pile: the pile falls
        // and it ends on the other pot — row 1, not the row 2 it was aimed at.
        v.order(outremonde::poser(v.slot("pot"), 7, 0));
        CHECK(v.p->donner(*v.w, "pot", 1) == 0);
        v.order(outremonde::poser(v.slot("pot"), 7, 1));
        CHECK(b.en(7, 0) >= 0 && b.en(7, 1) >= 0 && b.en(7, 2) < 0);
        const int bas = b.en(7, 0);
        const int vu = b.viser(de("pot"), bas, 7, b.rangVise(7, 2, bas));
        CHECK(vu == 1);
        v.order(outremonde::bouger(7, 0, 7, 2));
        CHECK(v.b->etat.meubles[static_cast<size_t>(bas)].y == vu);
        CHECK(b.en(7, 2) < 0);
        // The shops: a bed put down, in the bag or in a chest is a bed she has.
        CHECK(!v.b->invendable("lit").empty());
        CHECK(v.b->invendable("cbois").empty());
        CHECK(v.p->etat.sac.retirer("lit", v.p->etat.sac.compte("lit")));
        CHECK(!v.b->invendable("lit").empty());  // the one on the plot
        v.order(outremonde::ranger(4, 0));
        CHECK(v.piece("lit") == nullptr);
        CHECK(v.b->invendable("lit") == "Tu as déjà un lit : un seul se pose sur ton terrain.");  // in the bag
        CHECK(v.p->etat.sac.retirer("lit", 1));
        CHECK(v.b->invendable("lit").empty());
        // In a bag she dropped with her last life: it waits for her there.
        outremonde::Chute tombe;
        tombe.piles.push_back(Pile{"lit", 1});
        v.p->etat.chutes.push_back(tombe);
        CHECK(v.b->invendable("lit") == "Ton lit t'attend dans le sac que tu as laissé.");
        v.p->etat.chutes.clear();
        CHECK(v.b->invendable("lit").empty());
    }
    // At the Brocante: the second bed is refused with its notice, the shards stay.
    {
        Visite v;
        const Catalogue& cat = v.p->catalogue();
        const int shop = cat.rangBoutique("brocante");
        const outremonde::Boutique& br = cat.boutiques()[static_cast<size_t>(shop)];
        const int lit = static_cast<int>(std::find(br.articles.begin(), br.articles.end(), "lit") - br.articles.begin());
        const LevelObject* stall = world().findObject("brocante");
        CHECK(stall != nullptr);
        if (stall && lit < static_cast<int>(br.articles.size())) {
            v.w->startAt({stall->rect.center().x, stall->rect.bottom()});
            v.step(30);
            v.p->etat.bourse = 1000;
            v.order(Commande::acheter(shop, lit));
            CHECK(v.p->etat.sac.compte("lit") == 1);
            const int purse = v.p->etat.bourse;
            v.order(Commande::acheter(shop, lit));
            CHECK(v.p->etat.sac.compte("lit") == 1);
            CHECK(v.p->etat.bourse == purse);
            CHECK(v.p->avis() == "Tu as déjà un lit : un seul se pose sur ton terrain.");
        }
    }
}

TEST_CASE("outremonde base: a guardian beaten before the base existed rewards at the first visit; the pause says she comes back to her bed (headless game loop)") {
    if (world().objects.empty()) return;
    const std::string gardien = "gardien_1888_4448";
    if (!world().findObject(gardien)) return;  // a world laid out again: the test of the model covers the rule
    // A save of before the base: the guardian among what was taken, no key « base ».
    Ecrans e(960, 540, "fr", [&] {
        Save s;
        s.taken.insert(gardien);
        CHECK(s.write());
        CHECK(jfield(Save::load().extra, "base").is_null());
    });
    CHECK(e.game && e.game->world() && e.game->outremondePartie() && e.game->outremondePartie()->base);
    if (!e.game || !e.game->outremondePartie() || !e.game->outremondePartie()->base) return;
    Partie& p = e.p();
    Base& b = e.b();
    e.app.runFrames(10);
    CHECK(b.etat.trophees.size() == 1u);
    CHECK(p.etat.sac.compte("statue") == 1);
    CHECK(p.etat.sac.compte("plan") == 1);
    CHECK(EtatBase::fromJson(jfield(Save::load().extra, "base")).trophees == b.etat.trophees);  // written at once
    e.app.runFrames(30);
    CHECK(p.etat.sac.compte("statue") == 1);  // once

    // The pause: « Recommencer » says where it leads — the last balise, then her bed once she sleeps in it.
    auto aide = [&] {
        std::string all;
        e.retour();  // Échap: the pause
        CHECK(e.ouvert());
        for (int i = 0; i < 14; ++i) {
            for (const Ecrans::Texte& t : e.maintenant()) all += t.first + "\n";
            e.key(SDL_SCANCODE_DOWN, SDLK_DOWN);
        }
        e.retour();
        e.app.runFrames(5);
        CHECK(!e.ouvert());
        return all;
    };
    // (the row wraps its help on two lines: the first one says where)
    const std::string lit = "À ta base, dans ton lit,";
    const std::string balise = "À la dernière balise,";
    const std::string avant = aide();
    CHECK(avant.find("tu la reprendras à ta dernière balise") != std::string::npos);  // « Refaire le didacticiel »
    CHECK(avant.find(balise) != std::string::npos);
    CHECK(avant.find(lit) == std::string::npos);
    CHECK(p.etat.sac.ajouter(p.catalogue(), "lit", 1) == 0);
    const Rect c = b.caseRect(3, 0);
    e.game->world()->startAt({c.center().x, c.bottom()});
    e.app.runFrames(30);
    int slot = -1;
    for (int i = 0; i < p.etat.sac.taille(); ++i)
        if (p.etat.sac.cases[static_cast<size_t>(i)].id == "lit") slot = i;
    e.game->outremondeOrder(outremonde::poser(slot, 3, 0).pack());
    e.app.runFrames(3);
    CHECK(b.en(3, 0) >= 0);
    CHECK(b.utiliser(*e.game->world(), b.en(3, 0)));
    e.app.runFrames(3);
    CHECK(b.etat.dort);
    const std::string apres = aide();
    CHECK(apres.find("Ta partie est gardée : tu la reprendras à ta base, dans ton lit") != std::string::npos);
    CHECK(apres.find("tu la reprendras à ta dernière balise") == std::string::npos);
    CHECK(apres.find(lit) != std::string::npos);
    CHECK(apres.find(balise) == std::string::npos);
}

TEST_CASE("outremonde base: Up held, the hand gives way — Haut + Interagir uses the quick object on the plot, a piece in front of her still answers, no quick object: the plot is laid out") {
    if (world().objects.empty()) return;
    Visite v;
    Partie& p = *v.p;
    std::vector<std::string> seen;
    v.w->eventObserver = [&](const std::string&, const std::string& trig) {
        if (trig == outremonde::kBaseAmenager || trig == outremonde::kBaseCoffre) seen.push_back(trig);
    };
    PlayerInput up;
    up.held[static_cast<int>(Action::MoveUp)] = true;
    PlayerInput use = up;
    use.held[static_cast<int>(Action::Interact)] = true;
    use.pressed[static_cast<int>(Action::Interact)] = true;
    auto hautInteragir = [&] {
        for (int i = 0; i < 3; ++i) stepWorld(*v.w, InputFrame::fromPlayerInput(up), kDt);
        stepWorld(*v.w, InputFrame::fromPlayerInput(use), kDt);
        for (int i = 0; i < 3; ++i) stepWorld(*v.w, InputFrame::fromPlayerInput(up), kDt);
        v.step(3);
    };
    v.sur(6);
    v.step(5);
    CHECK(v.w->nearestInteractable() != nullptr);  // « Aménager »

    // No quick object chosen (every new player): Up held changes nothing, Interagir lays the plot out.
    CHECK(p.etat.rapide().empty());
    for (int i = 0; i < 3; ++i) stepWorld(*v.w, InputFrame::fromPlayerInput(up), kDt);
    CHECK(p.hautTenu());
    CHECK(v.w->nearestInteractable() != nullptr);
    hautInteragir();
    CHECK(seen == std::vector<std::string>({outremonde::kBaseAmenager}));
    seen.clear();

    // A quick object chosen: the hand gives way, Haut + Interagir uses it — nothing opens.
    CHECK(p.donner(*v.w, "etoile", 2) == 0);
    p.etat.barre[0] = "etoile";
    const int vies = p.etat.vies;
    for (int i = 0; i < 3; ++i) stepWorld(*v.w, InputFrame::fromPlayerInput(up), kDt);
    CHECK(v.w->nearestInteractable() == nullptr);
    hautInteragir();
    CHECK(seen.empty());
    CHECK(p.etat.sac.compte("etoile") == 1);
    CHECK(p.etat.vies == vies + 1);
    CHECK(!p.hautTenu());
    CHECK(v.w->nearestInteractable() != nullptr);  // Up let go: « Aménager » is back

    // In front of a chest, Up held or not, the chest answers: nothing is used.
    v.order(outremonde::poser(v.slot("cbois"), 6, 0));
    CHECK(v.piece("cbois") != nullptr);
    for (int i = 0; i < 3; ++i) stepWorld(*v.w, InputFrame::fromPlayerInput(up), kDt);
    CHECK(v.w->nearestInteractable() != nullptr);
    hautInteragir();
    CHECK(seen == std::vector<std::string>({outremonde::kBaseCoffre}));
    CHECK(p.etat.sac.compte("etoile") == 1);
    CHECK(p.etat.vies == vies + 1);
}

TEST_CASE("outremonde base: a known piece written on another's cells is not lost — moved to a free place, kept aside when there is none; pockets in a chest of the base: the Épicerie says so") {
    if (world().objects.empty()) return;
    // The later version's piece (unknown here) at (4, 0); this version let a pot be put on that very cell.
    const Json later = Json::parse(R"({"version":3,"niveau":0,"lie":[],
        "meubles":[{"id":"aquarium","x":4,"y":0,"cases":[{"id":"poisson_dore","n":1}]}]})");
    Json saved;
    {
        Visite v(later);
        v.sur();
        v.order(outremonde::poser(v.slot("pot"), 4, 0));
        CHECK(v.piece("pot") && v.piece("pot")->x == 4 && v.piece("pot")->y == 0);
        saved = v.b->etat.toJson();
    }
    // Written back: the unknown piece first, as it was read.
    CHECK(jfield(saved, "meubles").size() == 2u);
    if (jfield(saved, "meubles").size() == 2) CHECK(jfield(saved, "meubles")[0] == jfield(later, "meubles")[0]);
    // The version that knows both (here: two known pieces on the same cells, the first read stays, the second moves).
    Json both = saved;
    both["meubles"][0] = Json{{"id", "cbois"}, {"x", 4}, {"y", 0}, {"cases", Json::array({Json::array({0, "fiole", 2})})}};
    const EtatBase e = EtatBase::fromJson(both);
    CHECK(e.meubles.size() == 2u);
    if (e.meubles.size() == 2) {
        CHECK(e.meubles[0].id == "cbois");
        CHECK(e.meubles[0].x == 4);
        CHECK(e.meubles[0].coffre.compte("fiole") == 2);
        CHECK(e.meubles[1].id == "pot");
        CHECK((e.meubles[1].x != 4 || e.meubles[1].y != 0));
    }
    // A chest with what it holds, written over another: moved with its content.
    Json two = Json::parse(R"({"niveau":0,"meubles":[{"id":"cbois","x":0,"y":0,"cases":[[0,"fiole",1]]},
        {"id":"cbois","x":0,"y":0,"cases":[[0,"fiole",3]]}]})");
    const EtatBase t = EtatBase::fromJson(two);
    CHECK(t.meubles.size() == 2u);
    if (t.meubles.size() == 2) CHECK(t.meubles[0].coffre.compte("fiole") + t.meubles[1].coffre.compte("fiole") == 4);
    // No room left at all: kept aside, written back last, and back on the plot once there is room.
    Json full = Json::object();
    full["niveau"] = 0;
    full["meubles"] = Json::array();
    for (int y = 0; y < Base::rangs(0); ++y)
        for (int x = 0; x < Base::colonnes(0); ++x) full["meubles"].push_back(Json{{"id", "pot"}, {"x", x}, {"y", y}});
    full["meubles"].push_back(Json{{"id", "lampe"}, {"x", 0}, {"y", 0}});
    EtatBase f = EtatBase::fromJson(full);
    CHECK(f.meubles.size() == static_cast<size_t>(Base::rangs(0) * Base::colonnes(0)));
    CHECK(f.inconnus.size() == 1u);
    const Json fullBack = f.toJson();
    CHECK(jfield(fullBack, "meubles").size() == f.meubles.size() + 1);
    CHECK(jfield(fullBack, "meubles")[jfield(fullBack, "meubles").size() - 1] == full["meubles"][full["meubles"].size() - 1]);
    Json roomy = fullBack;
    // (room for it: the pots of its column leave, as many as it is high)
    Json kept = Json::array();
    for (const Json& m : roomy["meubles"])
        if (!(jstr(m, "id") == "pot" && m["x"] == 0 && m["y"].get<int>() < outremonde::meuble("lampe")->h)) kept.push_back(m);
    roomy["meubles"] = kept;
    const EtatBase g = EtatBase::fromJson(roomy);
    CHECK(g.inconnus.empty());
    CHECK(std::count_if(g.meubles.begin(), g.meubles.end(), [](const Pose& q) { return q.id == "lampe"; }) == 1);

    // The Épicerie: every pocket she still needs lies in a chest of her base — the refusal says where they are.
    {
        Visite v;
        Partie& p = *v.p;
        const Catalogue& cat = p.catalogue();
        const int shop = cat.rangBoutique("epicerie");
        const outremonde::Boutique* ep = cat.boutique("epicerie");
        const LevelObject* stall = nullptr;
        for (const LevelObject& o : world().objects)
            if (o.type == outremonde::kMarchand && o.propStr("boutique") == "epicerie") stall = &o;
        CHECK(ep != nullptr);
        CHECK(stall != nullptr);
        if (ep && stall) {
            const int poche = static_cast<int>(std::find(ep->articles.begin(), ep->articles.end(), "poche") - ep->articles.begin());
            v.sur();
            v.order(outremonde::poser(v.slot("cbois"), 2, 0));
            CHECK(v.piece("cbois") != nullptr);
            const int need = (outremonde::kSacMax - p.etat.capacite + outremonde::kPocheCases - 1) / outremonde::kPocheCases;
            CHECK(v.b->etat.meubles[0].coffre.ajouter(cat, "poche", need) == 0);
            CHECK(p.etat.sac.compte("poche") == 0);
            v.w->startAt({stall->rect.center().x, stall->rect.bottom()});
            v.step(30);
            p.etat.bourse = 5000;
            v.order(Commande::acheter(shop, poche));
            CHECK(p.etat.bourse == 5000);
            CHECK(p.etat.sac.compte("poche") == 0);
            CHECK(p.avis() == "Tu as déjà les poches qu'il te faut, dans un coffre de ta base.");
        }
    }
}

TEST_CASE("outremonde base: the first steps on the plot say what it is for — once, kept in the save, not on a plot already furnished") {
    if (world().objects.empty()) return;
    const std::string mot = "Ta base : achète des meubles à La Brocante, juste à droite, puis pose-les ici avec « Aménager ».";
    auto dit = [&](Visite& v) {
        for (const auto& m : v.w->messages())
            if (m.text == mot) return true;
        return false;
    };
    Json saved;
    {
        Visite v;
        v.b->etat.vue = false;  // (a save of before: nothing seen)
        v.step(30);  // at the level's start, far from the plot: nothing yet
        CHECK(!v.b->etat.vue);
        CHECK(!dit(v));
        (void)v.p->prendModifie();
        v.sur();
        CHECK(v.b->etat.vue);
        CHECK(dit(v));
        CHECK(v.p->prendModifie());  // written at once
        saved = v.b->etat.toJson();
        CHECK(jfield(saved, "vu") == Json(true));
        CHECK(v.b->accueil() == mot);  // the stall stands on the right of the plot in the world as built: read, not assumed
        // Through the save's file, as any version since 2.191 keeps the key « base »: read, written, read — still there.
        Save file;
        file.extra["base"] = saved;
        CHECK(jfield(jfield(Save::fromJson(Save::fromJson(file.toJson()).toJson()).extra, "base"), "vu") == Json(true));
        // While it is on screen the hand waits (its invitation would be drawn under the sentence): Interact opens
        // nothing; the sentence gone, eight seconds later, it does.
        int opened = 0;
        v.w->eventObserver = [&](const std::string&, const std::string& trig) { opened += trig == outremonde::kBaseAmenager; };
        v.press(Action::Interact);
        CHECK(opened == 0);
        CHECK(v.b->accueilDit());
        v.step(9 * 120);  // (counted in steps of the simulation: what the screen shows is not read)
        CHECK(!v.b->accueilDit());
        v.press(Action::Interact);
        CHECK(opened == 1);
    }
    {
        Visite v(saved);  // the next visit: said already
        CHECK(v.b->etat.vue);
        v.sur();
        CHECK(!dit(v));
    }
    {
        // A save of before the sentence, the plot furnished: she knows — marked seen without a word.
        Visite v(Json::parse(R"({"niveau":0,"meubles":[{"id":"pot","x":1,"y":0}]})"));
        CHECK(!v.b->etat.vue);
        v.sur();
        CHECK(v.b->etat.vue);
        CHECK(!dit(v));
    }
}

TEST_CASE("outremonde base: the sentence of the first steps on the screen — over nothing, with the balise's notice, the prompt « Aménager » waiting for it to leave; 960 × 540, both languages") {
    if (world().objects.empty()) return;
    for (const char* lang : {"fr", "en"}) {
        Ecrans e(960, 540, lang);
        CHECK(e.game && e.game->world() && e.game->outremondePartie() && e.game->outremondePartie()->base);
        if (!e.game || !e.game->outremondePartie() || !e.game->outremondePartie()->base) return;
        Base& b = e.b();
        GameWorld& w = *e.game->world();
        // The balise closest to the plot touched (its notice shows), then straight onto the plot.
        const LevelObject* balise = nullptr;
        for (const LevelObject& o : w.level().objects)
            if (o.type == "checkpoint" && (!balise || std::abs(o.rect.center().x - b.terrainEntier().center().x) < std::abs(balise->rect.center().x - b.terrainEntier().center().x)))
                balise = &o;
        CHECK(balise != nullptr);
        if (balise) {
            w.startAt({balise->rect.center().x, balise->rect.bottom()});
            e.app.runFrames(4);
        }
        b.etat.vue = false;
        const Rect c = b.caseRect(5, 0);
        w.startAt({c.center().x, c.bottom()});
        e.app.runFrames(12);
        CHECK(b.etat.vue);
        const bool shown = std::any_of(w.messages().begin(), w.messages().end(), [&](const WorldMessage& m) { return m.text == b.accueil(); });
        CHECK(shown);
        const std::vector<Ecrans::Texte> all = e.maintenant();
        const std::string mot = std::string(lang) == "fr" ? "Brocante" : "Flea Market";
        CHECK(std::any_of(all.begin(), all.end(), [&](const Ecrans::Texte& t) { return t.first.find(mot) != std::string::npos; }));
        e.mesurer(all, (std::string("Premier passage, ") + lang).c_str());
        // The invitation is not drawn with it (it would show under the sentence); it comes once the sentence left.
        const std::string invite = std::string(lang) == "fr" ? "Aménager" : "Furnish";
        auto invited = [&] {
            const std::vector<Ecrans::Texte> now = e.maintenant();
            return std::any_of(now.begin(), now.end(), [&](const Ecrans::Texte& t) { return t.first == invite; });
        };
        CHECK(!invited());
        e.app.runFrames(9 * 30);
        CHECK(invited());
    }
}

// ------------------------------------------------------------------- the workbench, the materials, the greenhouse

namespace {
/// The game's catalogue with these objects working (their sources are not in the delivered world yet: in the game's
/// own catalogue they wait, and nothing of the workbench nor of the greenhouse can be reached).
Catalogue avec(std::initializer_list<const char*> prets) {
    Json j = Json::parse(FileUtil::readText(Paths::dataDir() / "outremonde" / "objets.json").value_or("{}"), nullptr, false);
    for (Json& o : j["objets"])
        for (const char* id : prets)
            if (jstr(o, "id") == id) o["pret"] = true;
    return Catalogue::fromJson(j);
}
const std::initializer_list<const char*> kAtelier = {"etabli", "bois", "tapis", "serre", "graine"};
}  // namespace

TEST_CASE("outremonde base: the workbench — only what the delivered materials make is open; made at the workbench only, by an order, everything checked again") {
    if (world().objects.empty()) return;
    const Catalogue cat = avec(kAtelier);
    Visite v(nullptr, cat);
    Base& b = *v.b;
    Partie& p = *v.p;
    const std::vector<outremonde::Recette>& all = outremonde::recettes();
    auto rang = [&](const char* produit) {
        for (size_t i = 0; i < all.size(); ++i)
            if (std::string(all[i].produit) == produit) return static_cast<int>(i);
        return -1;
    };
    // Every recipe: its product and its materials are objects of the catalogue, the product goes in the bag.
    for (const outremonde::Recette& r : all) {
        CHECK(cat.objet(r.produit) != nullptr);
        CHECK(cat.objet(r.produit)->pile > 0);
        CHECK(!r.besoins.empty());
        CHECK(r.besoins.size() + (r.eclats > 0 ? 1 : 0) <= 3u);  // the screen's three lines
        for (const auto& [id, n] : r.besoins) CHECK((cat.objet(id) != nullptr && n > 0 && n <= cat.objet(id)->pile));
    }
    // Open: what driftwood alone makes; closed: what waits for a region to come. Two at least can be made.
    CHECK(b.recetteOuverte(all[static_cast<size_t>(rang("tapis"))]));
    CHECK(b.recetteOuverte(all[static_cast<size_t>(rang("cbois"))]));
    CHECK(!b.recetteOuverte(all[static_cast<size_t>(rang("cfer"))]));
    CHECK(!b.recetteOuverte(all[static_cast<size_t>(rang("poche"))]));
    CHECK(!b.recetteOuverte(all[static_cast<size_t>(rang("ccristal"))]));
    // What it makes costs less than its shop, never nothing.
    CHECK(all[static_cast<size_t>(rang("cbois"))].eclats < cat.objet("cbois")->prix);

    // No workbench: nothing is made, whatever the bag holds.
    CHECK(p.donner(*v.w, "bois", 12) == 0);
    p.etat.bourse = 20;
    v.sur(2);
    v.order(outremonde::fabriquer(rang("tapis")));
    CHECK(p.etat.sac.compte("tapis") == 0);
    CHECK(p.etat.sac.compte("bois") == 12);
    // The workbench put down; away from it: nothing.
    v.order(outremonde::poser(v.slot("etabli"), 2, 0));
    CHECK(v.piece("etabli") != nullptr);
    v.sur(7);
    CHECK(!b.devant(*v.w, outremonde::Usage::Etabli));
    v.order(outremonde::fabriquer(rang("tapis")));
    CHECK(p.etat.sac.compte("tapis") == 0);
    // At it: the hand says « Fabriquer » and asks for its screen; the order makes the rug.
    v.sur(2);
    CHECK(b.devant(*v.w, outremonde::Usage::Etabli));
    std::vector<std::string> seen;
    v.w->eventObserver = [&](const std::string&, const std::string& trig) { seen.push_back(trig); };
    v.press(Action::Interact);
    CHECK(std::count(seen.begin(), seen.end(), std::string(outremonde::kBaseEtabli)) == 1);
    CHECK(b.recetteRefus(rang("tapis")).empty());
    (void)p.prendModifie();
    v.order(outremonde::fabriquer(rang("tapis")));
    CHECK(p.etat.sac.compte("tapis") == 1);
    CHECK(p.etat.sac.compte("bois") == 9);
    CHECK(p.etat.bourse == 20);
    CHECK(p.prendModifie());
    CHECK(b.avis() == "Tapis : fabriqué.");
    // The wooden chest: wood and shards.
    v.order(outremonde::fabriquer(rang("cbois")));
    CHECK(p.etat.sac.compte("cbois") == 1);
    CHECK(p.etat.sac.compte("bois") == 3);
    CHECK(p.etat.bourse == 0);
    // Shards missing, then wood missing: refused, nothing leaves the bag.
    CHECK(p.donner(*v.w, "bois", 3) == 0);
    v.order(outremonde::fabriquer(rang("cbois")));
    CHECK(p.etat.sac.compte("cbois") == 1);
    CHECK(p.etat.sac.compte("bois") == 6);
    CHECK(b.avis() == "Il te manque des éclats.");
    p.etat.bourse = 500;
    CHECK(p.etat.sac.retirer("bois", 4));
    v.order(outremonde::fabriquer(rang("tapis")));
    CHECK(p.etat.sac.compte("tapis") == 1);
    CHECK(b.avis() == "Il te manque des matériaux.");
    // A closed recipe, even with its materials forced into the bag; a recipe that does not exist.
    for (outremonde::Pile& c : p.etat.sac.cases)
        if (c.vide()) {
            c = outremonde::Pile{"pierre", 20};
            break;
        }
    CHECK(p.donner(*v.w, "bois", 8) == 0);
    v.order(outremonde::fabriquer(rang("cfer")));
    CHECK(p.etat.sac.compte("cfer") == 0);
    CHECK(p.etat.sac.compte("pierre") == 20);
    CHECK(b.avis() == "Cette recette attend une région pas encore ouverte.");
    v.order(outremonde::fabriquer(200));
    CHECK(b.avis() == "Recette inconnue.");
    // A full bag (no rug in it to stack on): the wood leaves three of its pile, its slot stays — no room, nothing taken.
    CHECK(p.etat.sac.retirer("tapis", p.etat.sac.compte("tapis")));
    for (outremonde::Pile& c : p.etat.sac.cases)
        if (c.vide()) c = outremonde::Pile{"clebronze", 1};
    const int wood = p.etat.sac.compte("bois");
    CHECK(wood > 3);
    v.order(outremonde::fabriquer(rang("tapis")));
    CHECK(p.etat.sac.compte("bois") == wood);
    CHECK(p.etat.sac.compte("tapis") == 0);
    CHECK(b.avis() == "Fais de la place dans ton sac.");
    // … but when the last wood leaves its slot, the rug takes it.
    CHECK(p.etat.sac.retirer("bois", wood - 3));
    for (outremonde::Pile& c : p.etat.sac.cases)
        if (c.vide()) c = outremonde::Pile{"clebronze", 1};
    v.order(outremonde::fabriquer(rang("tapis")));
    CHECK(p.etat.sac.compte("bois") == 0);
    CHECK(p.etat.sac.compte("tapis") == 1);

    // The game's own catalogue, today: the wood is found nowhere yet — the workbench is not sold, nothing is open.
    {
        Visite jeu;
        if (!Catalogue::jeu().objet("bois")->pret) {
            CHECK(!Catalogue::jeu().objet("etabli")->pret);
            for (const outremonde::Recette& r : all) CHECK(!jeu.b->recetteOuverte(r));
        }
    }
}

TEST_CASE("outremonde base: the greenhouse — a seed planted gives a vial every 20 minutes of play, three seeds, one vial waiting each; kept in the save") {
    if (world().objects.empty()) return;
    const Catalogue cat = avec(kAtelier);
    CHECK(outremonde::kSerrePas == 20 * 60 * 120);  // steps of the simulation: never the computer's clock
    Json saved;
    {
        Visite v(nullptr, cat);
        Base& b = *v.b;
        Partie& p = *v.p;
        v.sur(1);
        v.order(outremonde::poser(v.slot("serre"), 0, 0));
        CHECK(v.piece("serre") != nullptr);
        v.sur(1);
        CHECK(std::string(b.inviteSerre()) == "Regarder");
        v.press(Action::Interact);
        CHECK(b.avis() == "Ta serre est vide : plante-y une graine de vie.");
        // Four seeds in the bag: three are planted, one a press; the fourth stays.
        CHECK(p.donner(*v.w, "graine", 4) == 0);
        for (int i = 0; i < 3; ++i) {
            CHECK(std::string(b.inviteSerre()) == "Planter");
            v.press(Action::Interact);
            v.step(2);
        }
        CHECK(b.etat.graines.size() == 3u);
        CHECK(p.etat.sac.compte("graine") == 1);
        CHECK(std::string(b.inviteSerre()) == "Regarder");
        v.press(Action::Interact);
        CHECK(b.avis() == "Tes graines poussent : une fiole dans 20 minutes de jeu.");
        CHECK(p.etat.sac.compte("graine") == 1);
        // They grow by the steps played, one a step each.
        const std::vector<int> before = b.etat.graines;
        v.step(50);
        for (size_t i = 0; i < 3; ++i) CHECK(b.etat.graines[i] == before[i] + 50);
        // Close to ripe (the 144 000 steps are not played here): two ripen, the third does not; ripe, it waits.
        b.etat.graines = {outremonde::kSerrePas - 3, 500, outremonde::kSerrePas - 1};
        (void)p.prendModifie();
        v.step(1);
        CHECK(b.mures() == 1);
        CHECK(p.prendModifie());  // a vial waits: written at once
        v.step(10);
        CHECK(b.mures() == 2);
        CHECK(b.etat.graines[0] == outremonde::kSerrePas);
        CHECK(b.etat.graines[2] == outremonde::kSerrePas);  // one vial waiting at most
        CHECK(b.etat.graines[1] == 511);
        saved = b.etat.toJson();
        CHECK(jfield(saved, "serre") == Json(std::vector<int>{outremonde::kSerrePas, 511, outremonde::kSerrePas}));
        // Picked: two vials, the seeds stay and start again.
        const int fioles = p.etat.sac.compte("fiole");
        CHECK(std::string(b.inviteSerre()) == "Cueillir");
        v.press(Action::Interact);
        CHECK(p.etat.sac.compte("fiole") == fioles + 2);
        CHECK(b.avis() == "La serre te donne 2 fioles de soin.");
        CHECK(b.mures() == 0);
        CHECK(b.etat.graines.size() == 3u);
        CHECK(b.etat.graines[0] < 10);
        // A full bag: the vial waits, nothing is lost.
        b.etat.graines[0] = outremonde::kSerrePas;
        CHECK(p.etat.sac.retirer("fiole", p.etat.sac.compte("fiole")));
        for (outremonde::Pile& c : p.etat.sac.cases)
            if (c.vide()) c = outremonde::Pile{"clebronze", 1};
        v.press(Action::Interact);
        CHECK(b.mures() == 1);
        CHECK(b.avis() == "Fais de la place dans ton sac : une fiole t'attend dans la serre.");
        // Put away with its seeds: no room for them — refused; room made: the greenhouse and its three seeds come back.
        v.order(outremonde::ranger(0, 0));
        CHECK(v.piece("serre") != nullptr);
        int freed = 0;
        for (outremonde::Pile& c : p.etat.sac.cases)
            if (c.id == "clebronze" && freed < 1) c = outremonde::Pile{}, ++freed;
        v.order(outremonde::ranger(0, 0));
        // (one slot freed: the greenhouse takes it, and the three seeds join the one of the bag — a pile holds them)
        CHECK(v.piece("serre") == nullptr);
        CHECK(p.etat.sac.compte("graine") == 4);
        CHECK(b.etat.graines.empty());
    }
    // Read again: the seeds as they were; without the greenhouse on the plot, none; hostile values bounded.
    {
        const EtatBase e = EtatBase::fromJson(saved);
        CHECK(e.graines == std::vector<int>({outremonde::kSerrePas, 511, outremonde::kSerrePas}));
        CHECK(EtatBase::fromJson(e.toJson()) == e);
        Json none = saved;
        none["meubles"] = Json::array();
        CHECK(EtatBase::fromJson(none).graines.empty());
        Json bad = saved;
        bad["serre"] = Json::array({-5, 999999999, "x", 3, 4, 5, 6});
        CHECK(EtatBase::fromJson(bad).graines == std::vector<int>({0, outremonde::kSerrePas, 3}));
        bad["serre"] = "x";
        CHECK(EtatBase::fromJson(bad).graines.empty());
    }
    // The greenhouse in the bag: nothing grows (a seed never ripens away from it).
    {
        Visite v(saved, cat);
        CHECK(v.b->etat.graines.size() == 3u);
        v.sur(1);
        v.b->etat.graines = {10, 20, 30};
        v.order(outremonde::ranger(0, 0));
        CHECK(v.piece("serre") == nullptr);
        CHECK(v.b->etat.graines.empty());
        CHECK(v.p->etat.sac.compte("graine") == 3);
        CHECK(v.p->etat.sac.compte("serre") == 1);
    }
}

TEST_CASE("outremonde base: the images of the workbench at work and of the greenhouse — a row a clip; the greenhouse shows a plant a seed, as far as it has grown") {
    const std::vector<std::string>& clips = outremonde::clipsAtelier();
    const Json anim = Json::parse(FileUtil::readText(Paths::assetsDir() / outremonde::kAtelierAnim).value_or("{}"), nullptr, false);
    CHECK(anim.is_object());
    const Json rows = jfield(anim, "clips");
    CHECK(rows.is_object());
    if (!rows.is_object()) return;
    CHECK(rows.size() == clips.size());
    CHECK(jget<int>(anim, "frameWidth", 0) == outremonde::kMeubleW);
    CHECK(jget<int>(anim, "frameHeight", 0) == outremonde::kMeubleH);
    CHECK(jstr(anim, "texture") == outremonde::kAtelierSheet);
    for (size_t i = 0; i < clips.size(); ++i) {
        const Json c = jfield(rows, clips[i].c_str());
        CHECK(c.is_object());
        CHECK(jget<int>(c, "row", -1) == static_cast<int>(i));
        CHECK(jget<int>(c, "count", 0) == outremonde::kMeubleFrames);
    }
    std::error_code ec;
    CHECK(std::filesystem::exists(Paths::assetsDir() / outremonde::kAtelierSheet, ec));
    if (world().objects.empty()) return;
    const Catalogue cat = avec(kAtelier);
    Visite v(nullptr, cat);
    Base& b = *v.b;
    v.sur(1);
    v.order(outremonde::poser(v.slot("serre"), 0, 0));
    v.order(outremonde::poser(v.slot("etabli"), 4, 0));
    CHECK(b.etat.meubles.size() == 2u);
    const Rect at = b.rect(b.etat.meubles[0]);
    auto rowOf = [](const outremonde::ImagePiece& im) { return static_cast<int>(im.src.bottom() - 1.0f) / outremonde::kMeubleH; };
    // Empty: its back and its front. Three seeds: a plant each between them, by its growth, cut at the piece's edge.
    CHECK(outremonde::imagesPiece(b, 0, 0.0f, at).size() == 2u);
    b.etat.graines = {10, outremonde::kSerrePas / 2, outremonde::kSerrePas};
    const std::vector<outremonde::ImagePiece> ims = outremonde::imagesPiece(b, 0, 0.0f, at);
    CHECK(ims.size() == 5u);
    if (ims.size() == 5) {
        CHECK(rowOf(ims[0]) == outremonde::rangAtelier("serre_fond"));
        CHECK(rowOf(ims[1]) == outremonde::rangAtelier("plante_1"));
        CHECK(rowOf(ims[2]) == outremonde::rangAtelier("plante_2"));
        CHECK(rowOf(ims[3]) == outremonde::rangAtelier("plante_mure"));
        CHECK(rowOf(ims[4]) == outremonde::rangAtelier("serre_devant"));
        for (const outremonde::ImagePiece& im : ims) {
            CHECK(im.atelier);
            CHECK(im.dst.right() <= at.right() + 0.01f);
            CHECK(im.dst.x >= at.x - 0.01f);
            CHECK(std::abs(im.src.w / im.dst.w - im.src.h / im.dst.h) < 0.01f);  // nothing stretched
        }
        CHECK(ims[3].dst.x == at.x + 40.0f);
    }
    // The workbench: at rest its row of the furniture's sheet; at work, the other sheet, a cell higher (the sparks).
    const Rect wb = b.rect(b.etat.meubles[1]);
    const std::vector<outremonde::ImagePiece> rest = outremonde::imagesPiece(b, 1, 0.0f, wb), work = outremonde::imagesPiece(b, 1, 0.0f, wb, true);
    CHECK((rest.size() == 1u && !rest[0].atelier && rest[0].dst == wb));
    CHECK((work.size() == 1u && work[0].atelier && work[0].dst.h == 2.0f * wb.h && work[0].dst.bottom() == wb.bottom()));
    // It strikes for a moment after it made something, by the world's time.
    CHECK(!b.auTravail(v.w->time()));
    CHECK(v.p->donner(*v.w, "bois", 3) == 0);
    v.sur(4);
    v.order(outremonde::fabriquer(0));
    CHECK(v.p->etat.sac.compte("tapis") == 1);
    CHECK(b.auTravail(v.w->time()));
    v.step(300);
    CHECK(!b.auTravail(v.w->time()));
}

TEST_CASE("outremonde base: the screen of the workbench opened by Interact — texts measured, every stop reached, a rug and a chest made by keyboard then by mouse; both sizes, both languages") {
    if (world().objects.empty()) return;
    // The wood is found nowhere yet (not « prêt » in the game's catalogue): the test makes the workbench, the wood and
    // the rug work for its own length, then gives the catalogue back as it was.
    const char* ids[] = {"etabli", "bois", "tapis"};
    std::vector<bool> was;
    for (const char* id : ids) was.push_back(Catalogue::jeu().objet(id)->pret);
    auto pret = [&](bool on) {
        for (size_t i = 0; i < std::size(ids); ++i) const_cast<outremonde::Objet*>(Catalogue::jeu().objet(ids[i]))->pret = on || was[i];
    };
    struct Rend {
        std::function<void(bool)> f;
        ~Rend() { f(false); }
    } rend{pret};
    pret(true);
    const int n = static_cast<int>(outremonde::recettes().size());
    for (const char* lang : {"fr", "en"})
        for (const int height : {540, 720}) {
            Ecrans e(height * 16 / 9, height, lang);
            CHECK(e.game && e.game->world() && e.game->outremondePartie() && e.game->outremondePartie()->base);
            if (!e.game || !e.game->outremondePartie() || !e.game->outremondePartie()->base) break;
            const std::string what = std::string("Établi, ") + lang + ", " + std::to_string(height);
            const bool souris = height == 720;
            Partie& p = e.p();
            Base& b = e.b();
            const Catalogue& cat = p.catalogue();
            CHECK(p.etat.sac.ajouter(cat, "etabli", 1) == 0);
            CHECK(p.etat.sac.ajouter(cat, "bois", 9) == 0);
            p.etat.bourse = outremonde::kBourseMax;  // (the purse at its widest beside the title)
            const Rect c = b.caseRect(2, 0);
            e.game->world()->startAt({c.center().x, c.bottom()});
            e.app.runFrames(20);
            int slot = -1;
            for (int i = 0; i < p.etat.sac.taille(); ++i)
                if (p.etat.sac.cases[static_cast<size_t>(i)].id == "etabli") slot = i;
            e.game->outremondeOrder(outremonde::poser(slot, 2, 0).pack());
            e.app.runFrames(3);
            CHECK(b.piece(outremonde::Usage::Etabli) >= 0);
            // On demand (COSMIC_SHOT_DIR=dir): captures of the world and of the screen, at this size and language.
            const char* shots = std::getenv("COSMIC_SHOT_DIR");
            auto shot = [&](const char* name) {
                if (!shots) return;
                e.app.requestScreenshot(std::string(shots) + "/" + name + "_" + lang + "_" + std::to_string(height) + ".png");
                e.app.runFrames(2);
            };
            if (shots) {
                // (the greenhouse beside it, a seed at each stage — for the picture only)
                CHECK(p.etat.sac.ajouter(cat, "serre", 1) == 0);
                for (int i = 0; i < p.etat.sac.taille(); ++i)
                    if (p.etat.sac.cases[static_cast<size_t>(i)].id == "serre") e.game->outremondeOrder(outremonde::poser(i, 4, 0).pack());
                e.app.runFrames(3);
                b.etat.graines = {outremonde::kSerrePas / 6, outremonde::kSerrePas / 2, outremonde::kSerrePas};
                e.app.runFrames(20);
                shot("monde");
            }
            const std::vector<Ecrans::Texte> avant = e.maintenant();
            e.interagir(2);
            CHECK(e.ouvert());
            if (!e.ouvert()) continue;
            shot("etabli");
            e.stops.clear();
            for (int i = 0; i < n; ++i) e.stops.push_back("ometabli/r" + std::to_string(i));
            e.stops.push_back("ometabli/make");
            e.stops.push_back("ometabli/close");
            auto act = [&](const std::string& id) {
                if (souris) {
                    CHECK(e.click(id));
                } else {
                    const bool got = e.vers(id);
                    if (!got) std::printf("  arrêt non atteint : %s (focus [%s])\n", id.c_str(), e.focusName().c_str());
                    CHECK(got);
                    e.ok();
                }
            };
            // Each recipe chosen in turn: its lines measured (open ones, closed ones with where the material will come from).
            for (int i = 0; i < n; ++i) {
                CHECK(e.vers("ometabli/r" + std::to_string(i)));
                e.mesurer(e.siens(avant), (what + ", recette " + std::to_string(i)).c_str());
                if (i == 2) shot("etabli_fermee");
            }
            if (std::string(lang) == "fr") e.atteindre(what.c_str());
            // The rug: its row, then « Fabriquer » (a row pressed sends the keys to the button).
            act("ometabli/r0");
            if (!souris) CHECK(e.ui().focused("ometabli/make"));
            act("ometabli/make");
            CHECK(p.etat.sac.compte("tapis") == 1);
            CHECK(p.etat.sac.compte("bois") == 6);
            e.mesurer(e.siens(avant), (what + ", un tapis fabriqué").c_str());
            // The wooden chest: the last six pieces of wood and twenty shards.
            act("ometabli/r1");
            act("ometabli/make");
            CHECK(p.etat.sac.compte("cbois") == 1);
            CHECK(p.etat.sac.compte("bois") == 0);
            CHECK(p.etat.bourse == outremonde::kBourseMax - 20);
            // Nothing left: its button is off, a press does nothing; a closed recipe's neither.
            e.mesurer(e.siens(avant), (what + ", plus de bois").c_str());
            act("ometabli/make");
            CHECK(p.etat.sac.compte("cbois") == 1);
            CHECK(p.etat.bourse == outremonde::kBourseMax - 20);
            act("ometabli/r2");
            act("ometabli/make");
            CHECK(p.etat.sac.compte("cfer") == 0);
            // Closed by « Retour »; walking away from the workbench closes it by itself.
            e.retour();
            e.app.runFrames(5);
            CHECK(!e.ouvert());
            e.interagir(2);
            CHECK(e.ouvert());
            const Rect away = b.caseRect(7, 0);
            e.game->world()->startAt({away.center().x, away.bottom()});
            e.app.runFrames(5);
            CHECK(!e.ouvert());
        }
}
