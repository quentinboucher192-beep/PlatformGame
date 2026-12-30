// Simulation 48: the geysers (« geyser ») and the waves of a pool (« swell »): game/gameplay/LiquidJets.h,
// game/gameplay/entities/GeyserEntity.h, docs/LEVEL_FORMAT.md « Geysers et vagues ».

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "engine/audio/AudioSystem.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/LiquidJets.h"
#include "game/gameplay/entities/Entities.h"
#include "game/gameplay/entities/GeyserEntity.h"
#include "game/levels/ObjectTypes.h"
#include "game/online/LevelFingerprint.h"
#include "game/player/Player.h"
#include "tests/TestFramework.h"

#ifdef _WIN32
#define COSMIC_LJ_NULL "NUL"
#else
#define COSMIC_LJ_NULL "/dev/null"
#endif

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

LevelData level(std::vector<LevelObject> objs) {
    LevelData l = LevelData::makeEmpty("test_jets", "Test", "sylvanox");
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

bool near(float a, float b, float eps = 0.01f) { return std::abs(a - b) <= eps; }
}  // namespace

TEST_CASE("geysers: the cycle (warning, rise, hold, fall, rest), its phase, a jet as long as the period") {
    GeyserSpec g;
    g.height = 160.0f;
    g.period = 4.0f;
    g.jet = 2.0f;
    g.warn = 1.0f;
    CHECK(near(geyserRiseTime(g), 0.3f));
    CHECK(near(geyserFallTime(g), 0.45f));
    // 0..1: the mouth bubbles, nothing rises.
    GeyserState s = geyserAt(g, 0.5f);
    CHECK(near(s.warn, 0.5f));
    CHECK(s.height == 0.0f);
    CHECK(!s.jetting);
    // 1..1.3: up; 1.3..2.55: at its full height; 2.55..3: down; 3..4: at rest.
    s = geyserAt(g, 1.15f);
    CHECK(s.jetting);
    CHECK(s.height > 0.0f && s.height < 160.0f);
    CHECK(near(geyserAt(g, 1.3f).height, 160.0f));
    CHECK(near(geyserAt(g, 2.5f).height, 160.0f));
    s = geyserAt(g, 2.8f);
    CHECK(s.height > 0.0f && s.height < 160.0f);
    s = geyserAt(g, 3.5f);
    CHECK(s.height == 0.0f && s.warn == 0.0f && !s.jetting);
    CHECK(near(geyserAt(g, 5.5f).height, 160.0f));  // the next cycle
    // Rising and falling never jump: one step of 1/120 s moves it by little.
    float prev = 0.0f, worst = 0.0f;
    for (int i = 0; i < 960; ++i) {
        const float h = geyserAt(g, i * kDt).height;
        worst = std::max(worst, std::abs(h - prev));
        prev = h;
    }
    CHECK(worst < 160.0f / (0.3f * 120.0f) * 1.6f);
    // « phase »: the cycle moved on.
    GeyserSpec p = g;
    p.phase = 1.5f;
    CHECK(near(geyserAt(p, 0.0f).height, geyserAt(g, 1.5f).height));
    CHECK(near(geyserAt(p, 2.0f).height, geyserAt(g, 3.5f).height));
    // A warning longer than the rest between two jets is cut to fit.
    GeyserSpec tight = g;
    tight.warn = 5.0f;
    CHECK(near(geyserAt(tight, 1.0f).warn, 0.5f));
    // A jet as long as its period: it rises once and never falls back.
    GeyserSpec still = g;
    still.jet = 4.0f;
    CHECK(geyserAt(still, 0.5f).height == 0.0f);
    CHECK(near(geyserAt(still, 3.0f).height, 160.0f));
    CHECK(near(geyserAt(still, 300.0f).height, 160.0f));
}

TEST_CASE("geysers: the settings of the object (tiles, bounds) and its type in the editors") {
    LevelObject o = obj("g", "geyser", {100, 300, 32, 16}, {{"columnWidth", 3}, {"columnHeight", 10}, {"period", 5.0}, {"jetTime", 2.5},
                                                             {"warnTime", 0.6}, {"phase", 1.25}});
    const GeyserSpec g = geyserSpecOf(o);
    CHECK(near(g.width, 48.0f));
    CHECK(near(g.height, 160.0f));
    CHECK(near(g.period, 5.0f) && near(g.jet, 2.5f) && near(g.warn, 0.6f) && near(g.phase, 1.25f));
    const Vec2 m = geyserMouth(o);
    CHECK(near(m.x, 116.0f) && near(m.y, 316.0f));
    const Rect c = geyserColumn(m, g.width, g.height);
    CHECK(near(c.x, 92.0f) && near(c.y, 156.0f) && near(c.w, 48.0f) && near(c.h, 160.0f));
    o.props = {{"columnWidth", -4}, {"columnHeight", 1000}, {"period", 0.0}};
    const GeyserSpec b = geyserSpecOf(o);
    CHECK(near(b.width, 16.0f) && near(b.height, 960.0f) && near(b.period, 0.5f));
    const ObjectTypeInfo* t = ObjectTypes::find("geyser");
    CHECK(t != nullptr);
    if (!t) return;
    for (const char* key : {"kind", "columnWidth", "columnHeight", "period", "jetTime", "warnTime", "phase"}) {
        bool found = false;
        for (const PropDef& p : t->props) found = found || p.key == key;
        CHECK(found);
    }
    const ObjectTypeInfo* l = ObjectTypes::find("liquid");
    CHECK(l != nullptr);
    if (!l) return;
    for (const char* key : {"swell", "swellLength", "swellFrequency", "swellMotion"}) {
        bool found = false;
        for (const PropDef& p : l->props) found = found || p.key == key;
        CHECK(found);
    }
}

TEST_CASE("geysers: a jet of lava kills as its pool does, only once it is out (never while it warns)") {
    World env;
    // Its mouth on the ground (y 800), 2 tiles wide, 8 high; it warns 1 s, jets 1.5 s every 4 s.
    GameWorld& w = env.make(level({obj("jet", "geyser", {584, 784, 32, 16},
                                       {{"kind", "lava"}, {"period", 4.0}, {"jetTime", 1.5}, {"warnTime", 1.0}})}));
    auto* g = dynamic_cast<GeyserEntity*>(w.entity("jet"));
    CHECK(g != nullptr);
    if (!g) return;
    CHECK(g->hurts());
    w.player().teleportTo({600, 800});
    run(w, 90);  // 0.75 s: it warns
    CHECK(g->state().warn > 0.0f);
    CHECK(w.player().alive());
    CHECK(w.stats().deaths == 0);
    run(w, 60);  // 1.25 s: it is out
    CHECK(g->state().jetting);
    CHECK(w.stats().deaths == 1);
    // Beside it, nothing.
    World env2;
    GameWorld& w2 = env2.make(level({obj("jet", "geyser", {584, 784, 32, 16}, {{"kind", "acid"}, {"warnTime", 0.0}})}));
    w2.player().teleportTo({700, 800});
    run(w2, 240);
    CHECK(w2.stats().deaths == 0);
}

TEST_CASE("geysers: a jet of water lifts Nova to its top, she stands there and comes down with it") {
    World env;
    // Never back in while she rides it (a jet as long as its period); 6 tiles high (96 px).
    GameWorld& w = env.make(level({obj("jet", "geyser", {584, 784, 32, 16},
                                       {{"kind", "water"}, {"columnHeight", 6}, {"period", 3.0}, {"jetTime", 3.0}, {"warnTime", 0.25}})}));
    auto* g = dynamic_cast<GeyserEntity*>(w.entity("jet"));
    CHECK(g != nullptr);
    if (!g) return;
    CHECK(!g->hurts());
    w.player().teleportTo({600, 800});
    run(w, 240);  // 2 s: risen, she was carried up and stands on its top
    CHECK(w.player().alive());
    CHECK(near(g->column().y, 800.0f - 96.0f, 0.5f));
    CHECK(near(w.player().box.bottom(), g->column().y, 1.0f));
    CHECK(w.player().grounded());
    run(w, 120);
    CHECK(near(w.player().box.bottom(), g->column().y, 1.0f));  // still on it
    // A jet that falls back: she comes down with it, onto the ground.
    World env2;
    GameWorld& w2 = env2.make(level({obj("jet", "geyser", {584, 784, 32, 16},
                                         {{"kind", "icewater"}, {"columnHeight", 6}, {"period", 4.0}, {"jetTime", 2.0}, {"warnTime", 0.25}})}));
    auto* g2 = dynamic_cast<GeyserEntity*>(w2.entity("jet"));
    CHECK(g2 != nullptr);
    if (!g2) return;
    w2.player().teleportTo({600, 800});
    run(w2, 150);  // 1.25 s: at its full height, she on it
    CHECK(w2.player().box.bottom() < 800.0f - 80.0f);
    run(w2, 150);  // 2.5 s: back in its mouth
    CHECK(g2->state().height == 0.0f);
    CHECK(near(w2.player().box.bottom(), 800.0f, 1.0f));
    CHECK(w2.stats().deaths == 0);
}

TEST_CASE("geysers: a pillar of sand is harmless, lifts her on its top as it rises under her, carries her down") {
    World env;
    GameWorld& w = env.make(level({obj("jet", "geyser", {584, 784, 32, 16},
                                       {{"kind", "sand"}, {"columnWidth", 3}, {"columnHeight", 5}, {"period", 4.0}, {"jetTime", 2.0},
                                        {"warnTime", 0.25}})}));
    auto* g = dynamic_cast<GeyserEntity*>(w.entity("jet"));
    CHECK(g != nullptr);
    if (!g) return;
    CHECK(g->sand());
    CHECK(!g->hurts());
    CHECK(!liquidHurts("sand"));
    w.player().teleportTo({600, 800});
    run(w, 150);  // 1.25 s: at its full height (80 px), she on its top
    CHECK(near(g->column().y, 800.0f - 80.0f, 0.5f));
    CHECK(near(w.player().box.bottom(), g->column().y, 1.0f));
    CHECK(w.player().grounded());
    run(w, 150);  // 2.5 s: back in its mouth, she on the ground
    CHECK(g->state().height == 0.0f);
    CHECK(near(w.player().box.bottom(), 800.0f, 1.0f));
    CHECK(w.stats().deaths == 0);
    CHECK(w.player().alive());
    // Beside it while it stands: it lifts no one (not an updraft).
    World env2;
    GameWorld& w2 = env2.make(level({obj("jet", "geyser", {584, 784, 32, 16},
                                         {{"kind", "sand"}, {"columnWidth", 3}, {"columnHeight", 5}, {"period", 3.0}, {"jetTime", 3.0},
                                          {"warnTime", 0.0}})}));
    w2.player().teleportTo({660, 800});  // beside it while it rises (its zone awake, she not on it)
    run(w2, 240);
    w2.player().teleportTo({600, 760});  // in it, 40 px under its top
    run(w2, 30);
    CHECK(w2.player().box.bottom() > 760.0f);  // she fell through the sand, not carried up
}

TEST_CASE("geysers: out of a flat surface only — flat ground or a pool without waves (red in the editor otherwise)") {
    auto flat = [](std::vector<LevelObject> objs) {
        World env;
        GameWorld& w = env.make(level(std::move(objs)));
        auto* g = dynamic_cast<GeyserEntity*>(w.entity("jet"));
        CHECK(g != nullptr);
        return g && g->onFlat();
    };
    const Json lava = {{"kind", "lava"}, {"columnWidth", 3}};
    CHECK(flat({obj("jet", "geyser", {584, 784, 32, 16}, lava)}));                                             // the floor
    CHECK(!flat({obj("jet", "geyser", {584, 684, 32, 16}, lava)}));                                            // the void
    CHECK(!flat({obj("jet", "geyser", {584, 684, 32, 16}, lava), obj("s", "solid", {592, 700, 16, 100})}));   // too narrow a ledge
    CHECK(!flat({obj("jet", "geyser", {584, 784, 32, 16}, lava), obj("s", "solid", {560, 790, 80, 10})}));    // sunk in the rock
    CHECK(flat({obj("jet", "geyser", {584, 784, 32, 16}, lava), obj("a", "liquid", {400, 740, 400, 60}, {{"kind", "lava"}})}));
    CHECK(!flat({obj("jet", "geyser", {584, 784, 32, 16}, lava),
                 obj("a", "liquid", {400, 740, 400, 60}, {{"kind", "lava"}, {"swell", 1.0}})}));              // waves
}

TEST_CASE("waves: the surface (running right or left, standing) and its exact highest point over a span") {
    LiquidSwell s;
    s.amp = 24.0f;
    s.length = 160.0f;
    s.freq = 0.5f;
    for (SwellMotion m : {SwellMotion::Right, SwellMotion::Left, SwellMotion::Standing}) {
        s.motion = m;
        // Never past its height.
        for (int i = 0; i < 400; ++i) CHECK(std::abs(s.lift(i * 3.7f, i * 0.031f)) <= 24.0f + 1e-3f);
        // highest(): never under what the surface reaches in the span (a fine scan), never over it by more than a hair.
        for (int i = 0; i < 300; ++i) {
            const float x0 = std::fmod(i * 37.3f, 700.0f), w = 2.0f + std::fmod(i * 13.1f, 180.0f), t = i * 0.057f;
            float scan = -1e9f;
            for (float x = x0; x <= x0 + w; x += 0.25f) scan = std::max(scan, s.lift(x, t));
            scan = std::max(scan, s.lift(x0 + w, t));
            const float h = s.highest(x0, x0 + w, t);
            CHECK(h >= scan - 1e-3f);
            CHECK(h <= scan + 0.05f);
        }
    }
    // Running right: a crest moves right as time goes (a quarter of a period later, a quarter of a length further).
    s.motion = SwellMotion::Right;
    CHECK(near(s.lift(40.0f, 0.0f), 24.0f, 0.01f));  // a crest at a quarter of a length at t = 0
    CHECK(near(s.lift(80.0f, 0.5f), 24.0f, 0.01f));
    s.motion = SwellMotion::Left;
    CHECK(near(s.lift(0.0f, 0.5f), 24.0f, 0.01f));
    // Standing: still at its nodes, at rest everywhere twice a period.
    s.motion = SwellMotion::Standing;
    CHECK(near(s.lift(40.0f, 0.37f), 0.0f, 0.01f));
    CHECK(near(s.lift(120.0f, 1.0f), 0.0f, 0.01f));
    CHECK(near(s.lift(0.0f, 0.5f), 24.0f, 0.01f));
    // The props: in tiles, its height bounded by the pool's depth less 8 px; a bubble or none: no waves.
    LevelObject o = obj("p", "liquid", {0, 0, 320, 40}, {{"kind", "lava"}, {"swell", 3.0}, {"swellLength", 10}, {"swellFrequency", 0.25},
                                                         {"swellMotion", "left"}});
    const LiquidSwell l = liquidSwellOf(o);
    CHECK(near(l.amp, 32.0f) && near(l.length, 160.0f) && near(l.freq, 0.25f) && l.motion == SwellMotion::Left);
    o.props["forme"] = "bulle";
    CHECK(!liquidSwellOf(o).on());
    o.props = {{"kind", "water"}};
    CHECK(!liquidSwellOf(o).on());
}

TEST_CASE("waves: what hurts follows the moving surface exactly (a body just over the level at rest)") {
    World env;
    // Lava at rest at y 700, crests 2 tiles high, 16 tiles long, 0.5 per second to the right; Nova far away.
    GameWorld& w = env.make(level({obj("lava", "liquid", {400, 700, 512, 100},
                                       {{"kind", "lava"}, {"swell", 2.0}, {"swellLength", 16.0}, {"swellFrequency", 0.5}})}));
    auto* lq = dynamic_cast<LiquidEntity*>(w.entity("lava"));
    CHECK(lq != nullptr);
    if (!lq) return;
    CHECK(lq->swell().on());
    w.player().teleportTo({150, 800});
    const Rect body{600, 670, 12, 20};  // its bottom 10 px over the level at rest
    int hit = 0, clear = 0;
    for (int i = 0; i < 480; ++i) {
        run(w, 1);
        const float top = 700.0f - lq->swell().highest(body.x - 400.0f, body.right() - 400.0f, lq->swellClock());
        const bool expect = body.bottom() > top + 5.0f;
        CHECK(lq->overlaps(body) == expect);
        (expect ? hit : clear) += 1;
        // The swimmer's surface and the drawn one: the same numbers.
        CHECK(near(lq->surfaceAt(606.0f), 700.0f - lq->swell().lift(206.0f, lq->swellClock()), 1e-3f));
    }
    CHECK(hit > 0);
    CHECK(clear > 0);  // a crest passes over it, a trough leaves it dry
    // A flat pool: as it always was (its surface 5 px under its top).
    World env2;
    GameWorld& w2 = env2.make(level({obj("lava", "liquid", {400, 700, 512, 100}, {{"kind", "lava"}})}));
    auto* flat = dynamic_cast<LiquidEntity*>(w2.entity("lava"));
    CHECK(flat != nullptr);
    if (!flat) return;
    CHECK(!flat->swell().on());
    CHECK(flat->overlaps({600, 690, 12, 16}));
    CHECK(!flat->overlaps({600, 688, 12, 16}));
    CHECK(flat->surfaceAt(606.0f) == 700.0f);
}

TEST_CASE("geysers and waves: deterministic (two runs, the same digest at every step)") {
    auto make = [](World& env) -> GameWorld& {
        return env.make(level({obj("jet", "geyser", {584, 784, 32, 16}, {{"kind", "water"}, {"period", 2.5}, {"jetTime", 1.2}}),
                               obj("lava", "liquid", {900, 760, 400, 40}, {{"kind", "lava"}, {"swell", 1.0}, {"swellMotion", "standing"}})}));
    };
    World a, b;
    GameWorld& wa = make(a);
    GameWorld& wb = make(b);
    CHECK(wa.simulationVersion() == kSimulationVersion);
    PlayerInput right;
    right.held[static_cast<int>(Action::MoveRight)] = true;
    right.move.x = 1;
    bool same = true;
    for (int i = 0; i < 600; ++i) {
        const PlayerInput in = (i / 90) % 2 ? right : PlayerInput{};
        wa.fixedUpdate(in, kDt);
        wb.fixedUpdate(in, kDt);
        if (simulationStateHash(wa) != simulationStateHash(wb)) same = false;
    }
    CHECK(same);
}

TEST_CASE("geysers: their sheet is the generator's (tools/assetgen/environment/liquid_geysers.py --check)") {
    if (std::system("python3 -c \"import numpy, PIL\" > " COSMIC_LJ_NULL " 2>&1") == 0)
        CHECK(std::system("python3 tools/assetgen/environment/liquid_geysers.py --check > " COSMIC_LJ_NULL " 2>&1") == 0);
    else
        std::printf("  (python3 + numpy + Pillow absents : vérification du générateur des geysers sautée)\n");
    World env;
    auto fx = env.res.animation("animations/liquid_geysers.json");
    CHECK(fx != nullptr);
    if (!fx) return;
    for (const char* kind : {"acid", "water", "lava", "icewater"})
        for (const char* row : {"_column", "_mouth", "_crown", "_crest"}) CHECK(fx->clip(std::string(kind) + row) != nullptr);
}
