// Les Galeries de poussière (tools/levelgen/outremonde_galeries.py): the Cartographe's lantern lights Nova's way in the
// dark (display only).
#include <memory>
#include <string>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/outremonde/Objets.h"
#include "game/outremonde/Partie.h"
#include "game/player/Player.h"
#include "tests/TestFramework.h"

using namespace cosmic;
using outremonde::Catalogue;
using outremonde::Partie;

namespace {
constexpr float kDt = 1.0f / 120.0f;

LevelObject obj(const char* id, const char* type, Rect r, Json props = Json::object()) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = type == std::string("solid") ? "terrain" : "gameplay";
    o.rect = r;
    o.props = std::move(props);
    return o;
}

/// A floor (y 800), in the dark.
LevelData galerie() {
    LevelData l = LevelData::makeEmpty("test_galeries", "Test", "pyralis");
    l.intro.steps.clear();
    l.objects.push_back(obj("sol", "solid", {0, 800, 1600, 64}));
    l.objects.push_back(obj("noir", "dark_zone", {0, 0, 1600, 800}, {{"darkness", 0.88}}));
    return l;
}

struct Visite {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    std::shared_ptr<Partie> p = std::make_shared<Partie>();
    Visite() {
        content.reload();
        res.init(nullptr, &audio);
        w = std::make_unique<GameWorld>(WorldServices{res, audio, content, nullptr, 0.0f, 1.0f}, WorldMode::Play);
        CHECK(w->load(galerie()));
        w->setTraining(true);
        w->outremonde = p;
    }
    void step(int n) {
        for (int i = 0; i < n; ++i) stepWorld(*w, {}, kDt);
    }
};
}  // namespace

TEST_CASE("outremonde galeries: the Cartographe's lantern — carried in the bag, it lights around Nova; display only") {
    const Catalogue& cat = Catalogue::jeu();
    const outremonde::Objet* o = cat.objet("lanterne");
    CHECK((o && o->pret && o->pile == 1 && o->prix > 0));
    CHECK(!Partie::portee("lanterne"));  // in the bag, not worn for good
    Visite v;
    v.p->demarrer(*v.w, 0);
    CHECK(!v.w->player().lanterne);
    CHECK(v.p->donner(*v.w, "lanterne", 1) == 0);
    CHECK(v.p->etat.sac.compte("lanterne") == 1);
    v.step(1);
    CHECK(v.w->player().lanterne);
    // Out of the bag: no light any more.
    CHECK(v.p->etat.sac.retirer("lanterne", 1));
    v.step(1);
    CHECK(!v.w->player().lanterne);
    // A visit started with it in the bag has it at once.
    Visite b;
    CHECK(b.p->donner(*b.w, "lanterne", 1) == 0);
    b.p->demarrer(*b.w, 0);
    CHECK(b.w->player().lanterne);
    // Display only: the same run with and without its light gives the same digest at every step.
    Visite x, y;
    x.p->demarrer(*x.w, 0);
    y.p->demarrer(*y.w, 0);
    x.w->player().lanterne = true;
    bool same = true;
    for (int i = 0; i < 240; ++i) {
        x.w->fixedUpdate({}, kDt);
        y.w->fixedUpdate({}, kDt);
        x.w->player().lanterne = true;
        same = same && simulationStateHash(*x.w) == simulationStateHash(*y.w);
    }
    CHECK(same);
}
