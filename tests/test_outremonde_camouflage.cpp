// Les passages cachés (docs/OUTREMONDE.md « Les passages cachés »): a passage of a form with the prop « camoufle » is
// drawn as the rock of its room until its form finds it — and nothing else changes: the same colliders, the same steps,
// the same digests as the same passage shown.

#include <SDL3/SDL.h>

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/Mechanics5.h"
#include "game/levels/TerrainRenderer.h"
#include "game/outremonde/Formes.h"
#include "game/outremonde/FormesEntities.h"
#include "game/player/Player.h"
#include "tests/TestFramework.h"
#include "ui/screens/OutremondeCarte.h"

using namespace cosmic;
using outremonde::Forme;
using outremonde::formeBit;

namespace {
constexpr float kDt = 1.0f / 120.0f;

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

LevelObject obj(const char* id, const char* type, Rect r, Json props = Json::object()) {
    LevelObject o;
    o.id = id;
    o.type = type;
    o.layer = type == std::string("solid") ? "terrain" : "gameplay";
    o.rect = r;
    o.props = std::move(props);
    return o;
}

/// A wall 64 px thick on the floor (y = 800), its foot a passage of `type` one tile high (two for the others).
LevelData level(const char* type, bool camoufle) {
    LevelData l = LevelData::makeEmpty("test_camoufle", "Test", "sylvanox");
    l.intro.steps.clear();
    const float h = std::string(type) == "crevice" ? 16.0f : 32.0f;
    l.objects.push_back(obj("wall", "solid", {400, 500, 64, 300 - h}, {{"material", "basalt"}}));
    Json props = Json::object();
    if (camoufle) props["camoufle"] = true;
    l.objects.push_back(obj("passe", type, {400, 800 - h, 64, h}, props));
    return l;
}

InputFrame right() {
    InputFrame f;
    f.moveX = 127;
    f.held = 1u << static_cast<int>(Action::MoveRight);
    return f;
}

/// Each step's digest of a run (Nova in `forme`) that walks right into the passage, the frame's update() included.
std::vector<uint64_t> walk(const char* type, bool camoufle, Forme forme, bool* shown = nullptr) {
    World env;
    GameWorld& w = env.make(level(type, camoufle));
    if (forme != Forme::Nova) w.player().setFormes(w, formeBit(forme), forme);
    std::vector<uint64_t> out;
    for (int i = 0; i < 700; ++i) {
        stepWorld(w, i < 60 ? InputFrame{} : right(), kDt);
        w.update(kDt);
        out.push_back(simulationStateHash(w));
    }
    if (shown) *shown = !w.entity("passe")->camouflaged();
    return out;
}
}  // namespace

TEST_CASE("camouflage: the prop « camoufle » is read and written; without it, a passage shows as before") {
    LevelObject o = obj("c", "crevice", {0, 0, 16, 16}, {{"camoufle", true}});
    const LevelObject back = LevelObject::fromJson(Json::parse(o.toJson().dump()));
    CHECK(back.prop<bool>("camoufle", false));
    CHECK(!LevelObject::fromJson(Json::parse(obj("d", "crevice", {0, 0, 16, 16}).toJson().dump())).prop<bool>("camoufle", false));
    for (const char* type : {"crevice", "soft_earth", "om_battant", "cracked_wall", "om_grille", "om_poussiere", "om_gouttiere"}) {
        World a, b;
        GameWorld& wa = a.make(level(type, true));
        GameWorld& wb = b.make(level(type, false));
        CHECK(wa.entity("passe") && wa.entity("passe")->camouflaged());
        CHECK(wb.entity("passe") && !wb.entity("passe")->camouflaged());
    }
}

TEST_CASE("camouflage: a camouflaged passage keeps its colliders and its rules — the same digests, step by step") {
    // Nova stops at it the same; Mini goes through the crack the same (and finds it on the way); the Foreuse digs the
    // earth the same; the Géante breaks the wall the same.
    struct Case {
        const char* type;
        Forme forme;
        bool found;  // her form shows it
    };
    for (const Case& c : {Case{"crevice", Forme::Nova, false}, Case{"crevice", Forme::Mini, true}, Case{"soft_earth", Forme::Nova, false},
                          Case{"soft_earth", Forme::Foreuse, true}, Case{"cracked_wall", Forme::Geante, true},
                          Case{"om_grille", Forme::Nova, false}, Case{"om_poussiere", Forme::Nova, false}, Case{"om_battant", Forme::Nova, false},
                          Case{"om_gouttiere", Forme::Boule, true}}) {  // she rolls onto it: shown
        bool shown = false;
        const auto hidden = walk(c.type, true, c.forme, &shown);
        const auto plain = walk(c.type, false, c.forme);
        CHECK(hidden == plain);
        CHECK(shown == c.found);
        if (shown != c.found) std::printf("  %s (forme %d) : montré %d\n", c.type, static_cast<int>(c.forme), shown ? 1 : 0);
    }
}

TEST_CASE("camouflage: the terrain lays its cells as the rock next to it, and gives them back once it shows") {
    World env;
    const LevelData l = level("crevice", true);
    TerrainRenderer t;
    t.prepare(env.res, l);
    CHECK(t.camouflage().size() == 1);
    CHECK(t.camouflaged("passe"));
    if (!t.camouflage().empty()) {
        CHECK(t.camouflage()[0].layer == "terrain");     // the wall's layer
        CHECK(t.camouflage()[0].cells.size() == 4);      // 64 × 16 px: four tiles
    }
    t.reveal("passe");
    CHECK(!t.camouflaged("passe"));
    // The level editor shows it as it is.
    TerrainRenderer e;
    e.setCamouflage(false);
    e.prepare(env.res, l);
    CHECK(e.camouflage().empty());
    // The Boule's gutter is no wall: camouflaged, it is not drawn — never baked as rock.
    TerrainRenderer g;
    g.prepare(env.res, level("om_gouttiere", true));
    CHECK(g.camouflage().empty());
    // Without the prop: nothing laid.
    TerrainRenderer plain;
    plain.prepare(env.res, level("crevice", false));
    CHECK(plain.camouflage().empty());
}

TEST_CASE("camouflage: a hidden room never entered is off the Grande carte, a region's map read or not; entered, it shows") {
    using outremonde::carte::etatSalle;
    const std::vector<std::string> lues = {"racines"};
    CHECK(etatSalle("cachee", "racines", false, lues) == 0);  // the map of its region read: still nothing
    CHECK(etatSalle("cachee", "racines", false, {}) == 0);
    CHECK(etatSalle("cachee", "racines", true, {}) == 2);     // entered: full (and in gold, « Secrets trouvés »)
    CHECK(etatSalle("salle", "racines", false, lues) == 1);   // an ordinary room of a map read: its outline
    CHECK(etatSalle("salle", "conduits", false, lues) == 0);
}
