// Simulation 52: the gates of the regions still closed (docs/OUTREMONDE.md): the herse d'horloge of the Cité des
// engrenages (a « power_gate » of « time_slow »: raised only while time is slowed near it, game/gameplay/entities/
// PlatformEntities.cpp) and the lock of the Cœur de l'Outremonde (« om_serrure », opened by the Clé du Cœur,
// game/outremonde/ObjetsMonde.cpp).

#include <algorithm>
#include <memory>
#include <string>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/entities/Entities.h"
#include "game/levels/ObjectTypes.h"
#include "game/online/LevelFingerprint.h"
#include "game/outremonde/Objets.h"
#include "game/outremonde/ObjetsMonde.h"
#include "game/outremonde/Partie.h"
#include "game/player/Player.h"
#include "tests/TestFramework.h"

using namespace cosmic;

namespace {
struct World {
    ContentDatabase content;
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    World() {
        content.reload();
        res.init(nullptr, &audio);
    }
    GameWorld& make(const LevelData& level) {
        WorldServices s{res, audio, content, nullptr, 1.0f, 1.0f};
        w = std::make_unique<GameWorld>(s, WorldMode::Arena);
        w->load(level);
        return *w;
    }
};

const float kDt = 1.0f / 120.0f;

// The ground of an empty level is at y 800 (LevelData::makeEmpty).
LevelData level(std::vector<LevelObject> objs) {
    LevelData l = LevelData::makeEmpty("test_closed_gates", "Test", "sylvanox");
    l.intro.steps.clear();
    for (auto& o : objs) l.objects.push_back(std::move(o));
    return l;
}

LevelObject obj(const char* id, const char* type, Rect r, Json props = Json::object()) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = "gameplay";
    o.rect = r;
    o.props = std::move(props);
    return o;
}

void run(GameWorld& w, int frames, PlayerInput in = {}) {
    for (int i = 0; i < frames; ++i) w.fixedUpdate(in, kDt);
}
}  // namespace

TEST_CASE("closed gates: the rules of simulation 52 (an older game refused, the rankings kept)") {
    CHECK(kSimulationVersion >= 52);
    CHECK(kRankingGeneration == 9);  // nothing of an old level changes
    // The editor knows the herse among the power gates.
    const ObjectTypeInfo* t = ObjectTypes::find("power_gate");
    CHECK(t != nullptr);
    bool herse = false;
    for (const PropDef& p : t->props)
        if (p.key == "power") herse = std::find(p.options.begin(), p.options.end(), "time_slow") != p.options.end();
    CHECK(herse);
}

TEST_CASE("closed gates: the herse d'horloge rises only while time is slowed near it, and never falls on Nova") {
    World env;
    // 2 tiles wide, from y 600 to the ground (800); Nova 3 tiles to its left.
    GameWorld& w = env.make(level({obj("h", "power_gate", {600, 600, 32, 200}, {{"power", "time_slow"}})}));
    auto* h = dynamic_cast<PowerGateEntity*>(w.entity("h"));
    CHECK(h != nullptr);
    if (!h) return;
    w.player().teleportTo({552, 800});
    run(w, 30);
    CHECK(!h->open());
    // Walking right: stopped by it.
    PlayerInput right;
    right.held[static_cast<int>(Action::MoveRight)] = true;
    right.move.x = 1;
    run(w, 120, right);
    CHECK(w.player().box.right() <= 600.5f);
    // Time slowed (the Ralenti temporel near it): it rises, Nova walks through.
    w.slowTime(3.5f, 0.35f);
    run(w, 2);
    CHECK(h->open());
    run(w, 60, right);
    CHECK(w.player().box.x > 632.0f);
    // The slow over: it falls behind her.
    run(w, 600);
    CHECK(w.timeSlowRemaining() <= 0.0f);
    CHECK(!h->open());
    // Slowed far from it (more than 12 tiles): it stays down.
    w.player().teleportTo({1100, 800});
    run(w, 10);
    w.slowTime(3.5f, 0.35f);
    run(w, 10);
    CHECK(!h->open());
    // Under it when the slow ends: it waits until she has left.
    w.player().teleportTo({616, 800});
    run(w, 2);
    CHECK(h->open());
    run(w, 600);  // the slow is over, she still stands there
    CHECK(h->open());
    w.player().teleportTo({700, 800});
    run(w, 2);
    CHECK(!h->open());
}

TEST_CASE("closed gates: the lock of the Cœur opens to the Clé du Cœur, which stays in the bag") {
    World env;
    GameWorld& w = env.make(level({obj("s", outremonde::kSerrure, {600, 600, 32, 200}, {{"objet", "clecoeur"}})}));
    auto partie = std::make_shared<outremonde::Partie>();
    w.outremonde = partie;
    auto* s = dynamic_cast<outremonde::SerrureEntity*>(w.entity("s"));
    CHECK(s != nullptr);
    if (!s) return;
    CHECK(outremonde::Catalogue::jeu().objet("clecoeur") != nullptr);
    CHECK(outremonde::Catalogue::jeu().objet("plantelep") != nullptr);
    w.player().teleportTo({560, 800});
    PlayerInput right;
    right.held[static_cast<int>(Action::MoveRight)] = true;
    right.move.x = 1;
    run(w, 120, right);
    CHECK(!s->ouverte());
    CHECK(w.player().box.right() <= 600.5f);  // solid without the key
    partie->etat.sac.ajouter(outremonde::Catalogue::jeu(), "clecoeur", 1);
    run(w, 2);
    CHECK(s->ouverte());
    CHECK(partie->etat.sac.compte("clecoeur") == 1);  // kept: it opens it again at the next visit
    run(w, 60, right);
    CHECK(w.player().box.x > 632.0f);
}
