// Les parcours (docs/LEVEL_FORMAT.md « Surface rebondissante », docs/OUTREMONDE.md « Les parcours de la Boule »): the
// tilted bounce surface (its speed given back by its angle and its restitution, each form its own way), the quarter
// pipe and the ring that lets go of a Boule too slow for it, the aimed boost pad, and every form on them.

#include <cmath>
#include <cstdio>

#include "engine/audio/AudioSystem.h"
#include "engine/input/InputTypes.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/gameplay/entities/Parcours.h"
#include "game/levels/ObjectTypes.h"
#include "game/outremonde/Formes.h"
#include "game/outremonde/FormesEntities.h"
#include "game/player/Player.h"
#include "tests/TestFramework.h"

using namespace cosmic;
using outremonde::Forme;

namespace {
constexpr float kDt = 1.0f / 120.0f;
constexpr float kFloor = 800.0f;  // LevelData::makeEmpty's ground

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

LevelData level(std::vector<LevelObject> objs = {}) {
    LevelData l = LevelData::makeEmpty("test_parcours", "Test", "sylvanox");
    l.intro.steps.clear();
    for (auto& o : objs) l.objects.push_back(std::move(o));
    return l;
}

InputFrame frame(int mx = 0) {
    InputFrame f;
    f.moveX = static_cast<int8_t>(mx * 127);
    if (mx > 0) f.held |= 1u << static_cast<int>(Action::MoveRight);
    if (mx < 0) f.held |= 1u << static_cast<int>(Action::MoveLeft);
    return f;
}

void run(GameWorld& w, int frames, const InputFrame& f = {}) {
    for (int i = 0; i < frames; ++i) stepWorld(w, f, kDt);
}

/// The player in `f` (won and taken), standing still.
Player& as(GameWorld& w, Forme f) {
    run(w, 30);
    Player& p = w.player();
    if (f != Forme::Nova) p.grantForme(f);
    CHECK(p.takeForme(w, f, true));
    run(w, 10);
    return p;
}

/// Her centre at `c`, moving at `v`.
void put(Player& p, Vec2 c, Vec2 v = {}) {
    p.leaveRail();
    p.box.x = c.x - p.box.w * 0.5f;
    p.box.y = c.y - p.box.h * 0.5f;
    p.prevBox = p.box;
    p.vel = v;
}

/// Dropped from `drop` px over a level surface whose face is at `face`: her speed down just before the bounce and up
/// just after it (px/s).
std::pair<float, float> bounceSpeeds(GameWorld& w, Player& p, float x, float face, float drop) {
    put(p, {x, face - drop - p.box.h * 0.5f});
    float down = 0.0f;
    for (int i = 0; i < 600; ++i) {
        const float before = p.vel.y;
        stepWorld(w, frame(), kDt);
        if (p.vel.y < 0.0f && before > 0.0f) return {before, -p.vel.y};
        down = p.vel.y;
    }
    CHECK(false);  // never bounced
    return {down, 0.0f};
}

Json slope(float angle, float restitution = 0.9f, float mn = 260.0f, float mx = 900.0f) {
    return Json{{"angle", angle}, {"restitution", restitution}, {"min", mn}, {"max", mx}};
}
}  // namespace

TEST_CASE("parcours: a bounce surface gives back the speed across it × its restitution, between its minimum and its cap, the way its angle faces") {
    // Level: straight down at 500 px/s comes back straight up at 450.
    const BounceLine flat = BounceLine::of({0, 0, 64, 16}, 0.0f);
    Vec2 v = flat.reflect({0.0f, 500.0f}, 1.0f, 0.9f, 260.0f, 900.0f);
    CHECK(std::abs(v.x) < 0.01f);
    CHECK(std::abs(v.y + 450.0f) < 0.01f);
    // Slow: its minimum; fast: its cap.
    v = flat.reflect({0.0f, 100.0f}, 1.0f, 0.9f, 260.0f, 900.0f);
    CHECK(std::abs(v.y + 260.0f) < 0.01f);
    v = flat.reflect({0.0f, 1500.0f}, 1.0f, 0.9f, 260.0f, 900.0f);
    CHECK(std::abs(v.y + 900.0f) < 0.01f);
    // Its speed along the surface is kept, and the whole is held under the cap.
    v = flat.reflect({300.0f, 500.0f}, 1.0f, 1.0f, 60.0f, 900.0f);
    CHECK(std::abs(v.x - 300.0f) < 0.01f);
    CHECK(std::abs(v.y + 500.0f) < 0.01f);
    v = flat.reflect({800.0f, 800.0f}, 1.0f, 1.0f, 60.0f, 900.0f);
    CHECK(std::abs(v.length() - 900.0f) < 0.05f);
    // From under it: sent back down.
    v = flat.reflect({0.0f, -400.0f}, -1.0f, 0.5f, 60.0f, 900.0f);
    CHECK(std::abs(v.y - 200.0f) < 0.01f);
    // Tilted 30° (its right end higher): a fall straight down leaves up and to the left, at the angle's mirror.
    const BounceLine up = BounceLine::of({0, 0, 64, 16}, 30.0f);
    CHECK(std::abs(up.along.x - 0.8660254f) < 1e-5f);
    CHECK(std::abs(up.along.y + 0.5f) < 1e-5f);
    v = up.reflect({0.0f, 500.0f}, 1.0f, 1.0f, 60.0f, 900.0f);
    CHECK(std::abs(v.length() - 500.0f) < 0.05f);
    CHECK(v.x < -400.0f);  // 60° from the vertical
    CHECK(std::abs(std::atan2(-v.y, -v.x) * 57.29578f - 30.0f) < 0.1f);
    // The other way: to the right.
    v = BounceLine::of({0, 0, 64, 16}, -30.0f).reflect({0.0f, 500.0f}, 1.0f, 1.0f, 60.0f, 900.0f);
    CHECK(v.x > 400.0f);
    // The faster it comes, the faster it leaves.
    const float slow = up.reflect({0.0f, 400.0f}, 1.0f, 0.9f, 60.0f, 900.0f).length();
    const float fast = up.reflect({0.0f, 700.0f}, 1.0f, 0.9f, 60.0f, 900.0f).length();
    CHECK(fast > slow + 200.0f);
}

TEST_CASE("parcours: the Boule bounces off a level surface with its momentum — dropped higher, it rebounds higher; tilted, it is sent the way it faces") {
    // A level surface whose face is at y = 596 (its line at 600: the plate is 8 px thick), over the floor.
    World env;
    GameWorld& w = env.make(level({obj("plaque", "bounce_slope", {300, 592, 160, 16}, slope(0.0f, 0.9f, 120.0f, 1200.0f))}));
    Player& p = as(w, Forme::Boule);
    const auto low = bounceSpeeds(w, p, 380.0f, 596.0f, 16.0f);
    const auto high = bounceSpeeds(w, p, 380.0f, 596.0f, 44.0f);
    CHECK(high.first > low.first * 1.4f);
    CHECK(high.second > low.second * 1.4f);  // dropped higher, it comes faster and leaves faster
    for (const auto& b : {low, high}) {
        // 0.9 of its speed given back (a step of gravity aside).
        CHECK(std::abs(b.second - 0.9f * b.first) < 16.0f);
    }
    // Never through it: after many bounces she is still over it.
    put(p, {380.0f, 500.0f});
    run(w, 600);
    CHECK(p.box.bottom() < 597.0f);

    // Tilted (its right end higher): dropped onto it, she leaves to the left; the other way, to the right.
    World env2;
    GameWorld& w2 = env2.make(level({obj("gauche", "bounce_slope", {300, 592, 96, 16}, slope(30.0f)),
                                      obj("droite", "bounce_slope", {700, 592, 96, 16}, slope(-30.0f))}));
    Player& q = as(w2, Forme::Boule);
    for (const float x : {348.0f, 748.0f}) {
        put(q, {x, 500.0f});
        float vx = 0.0f;
        for (int i = 0; i < 240 && vx == 0.0f; ++i) {
            stepWorld(w2, frame(), kDt);
            if (q.vel.y < 0.0f) vx = q.vel.x;
        }
        CHECK(x < 500.0f ? vx < -100.0f : vx > 100.0f);
    }
}

TEST_CASE("parcours: a kicker on the floor — the Boule rolling into it is thrown up and on, the faster the higher") {
    World env;
    // Its low end on the floor at x ≈ 600, rising 30° to the right.
    GameWorld& w = env.make(level({obj("tremplin", "bounce_slope", {600, 776, 64, 16}, slope(30.0f, 0.9f, 60.0f, 1200.0f))}));
    Player& p = as(w, Forme::Boule);
    float tops[2] = {};
    int k = 0;
    for (const float speed : {200.0f, 380.0f}) {
        put(p, {500.0f, kFloor - p.box.h * 0.5f}, {speed, 0.0f});
        float top = kFloor;
        bool thrown = false;
        for (int i = 0; i < 300; ++i) {
            stepWorld(w, frame(), kDt);
            thrown = thrown || p.vel.y < -50.0f;
            top = std::min(top, p.box.bottom());
        }
        CHECK(thrown);
        tops[k++] = kFloor - top;
    }
    CHECK(tops[0] > 8.0f);
    CHECK(tops[1] > tops[0] * 1.8f);
}

TEST_CASE("parcours: every form bounces off a bounce surface its own way, and none falls through it") {
    World env;
    GameWorld& w = env.make(level({obj("plaque", "bounce_slope", {300, 592, 200, 16}, slope(0.0f, 0.9f, 120.0f, 1200.0f))}));
    float out[outremonde::kFormes] = {};
    for (int f = 0; f < outremonde::kFormes; ++f) {
        Player& p = as(w, static_cast<Forme>(f));
        const auto b = bounceSpeeds(w, p, 400.0f, 596.0f, 30.0f);
        out[f] = b.second / std::max(1.0f, b.first);
        // Many bounces later, still over it (from above, it never lets anyone through).
        put(p, {400.0f, 520.0f});
        run(w, 360);
        CHECK(p.box.bottom() < 597.0f);
        std::printf("  %s : arrivée %.0f px/s, départ %.0f px/s\n", outremonde::formeInfo(static_cast<Forme>(f)).id, b.first, b.second);
    }
    const auto k = [&](Forme f) { return out[static_cast<int>(f)]; };
    CHECK(std::abs(k(Forme::Boule) - 0.9f) < 0.08f);   // the Boule gives back its momentum
    CHECK(std::abs(k(Forme::Nova) - 0.675f) < 0.08f);  // Nova a simple bounce
    CHECK(k(Forme::Geante) < k(Forme::Nova) * 0.8f);   // heavy
    CHECK(k(Forme::Mini) > k(Forme::Nova));            // light
    CHECK(k(Forme::Ressort) > k(Forme::Boule));        // a spring
    for (int f = 0; f < outremonde::kFormes; ++f) CHECK(out[f] > 0.2f);
}

TEST_CASE("parcours: a ring with « vitesse_min » — a Boule launched fast enough goes around, one too slow lets go over the top and falls") {
    float top = 0.0f;
    {
        World probe;
        GameWorld& w = probe.make(level());
        top = as(w, Forme::Boule).config().maxRunSpeed;
    }
    CHECK(top > 200.0f);
    const auto ring = [](float need) {
        Json j{{"style", "looping"}};
        if (need > 0.0f) j["vitesse_min"] = need;
        return obj("anneau", "om_gouttiere", {700, 704, 160, 96}, j);
    };
    // Its top speed takes her around a ring asking for a little less.
    {
        World env;
        GameWorld& w = env.make(level({ring(top * 0.95f)}));
        Player& p = as(w, Forme::Boule);
        auto* g = dynamic_cast<GutterEntity*>(w.entity("anneau"));
        CHECK(g && std::abs(g->holdSpeed() - top * 0.95f) < 0.01f);
        CHECK(g && g->holdSpeed() > g->ringSpeed(p.config()));
        put(p, {200.0f, kFloor - 7.0f});
        bool carried = false;
        float highest = kFloor;
        for (int i = 0; i < 900 && p.box.center().x < 880.0f; ++i) {
            stepWorld(w, frame(1), kDt);
            if (p.formes().rail) carried = true, highest = std::min(highest, p.box.y);
        }
        CHECK(carried);
        CHECK(highest < 705.0f);
        CHECK(p.box.center().x >= 880.0f);
        CHECK(p.formes().rail == nullptr);
        CHECK(p.vel.x > 0.0f);  // its momentum kept out of it
    }
    // A ring asking for more than her top speed: she lets go in its upper half (before its top), falls, lands.
    {
        World env;
        GameWorld& w = env.make(level({ring(top * 1.3f)}));
        Player& p = as(w, Forme::Boule);
        put(p, {200.0f, kFloor - 7.0f});
        bool carried = false, fell = false;
        float highest = kFloor;
        for (int i = 0; i < 900 && !fell; ++i) {
            const bool was = p.formes().rail != nullptr;
            stepWorld(w, frame(carried ? 0 : 1), kDt);
            carried = carried || p.formes().rail != nullptr;
            if (p.formes().rail) highest = std::min(highest, p.box.y);
            fell = was && !p.formes().rail && p.box.center().y < 752.0f;  // let go over the ring's middle
        }
        CHECK(carried);
        CHECK(fell);
        CHECK(highest > 704.0f + 4.0f);  // never over its top
        run(w, 240);
        CHECK(std::abs(p.box.bottom() - kFloor) < 0.5f);
        CHECK(p.formes().rail == nullptr || p.box.bottom() > kFloor - 10.0f);
    }
    // Without it, as before: too slow, she rolls back down the way she came (never falls from it).
    {
        World env;
        GameWorld& w = env.make(level({ring(0.0f)}));
        Player& p = as(w, Forme::Boule);
        auto* g = dynamic_cast<GutterEntity*>(w.entity("anneau"));
        CHECK(g && g->holdSpeed() == 0.0f);
        put(p, {640.0f, kFloor - 7.0f});
        bool carried = false, outHigh = false;
        for (int i = 0; i < 900; ++i) {
            const bool was = p.formes().rail != nullptr;
            stepWorld(w, frame(carried ? 0 : 1), kDt);
            carried = carried || p.formes().rail != nullptr;
            outHigh = outHigh || (was && !p.formes().rail && p.box.center().y < 780.0f);
        }
        CHECK(carried);
        CHECK(!outHigh);
    }
}

TEST_CASE("parcours: a quarter pipe throws the Boule straight up and takes her back; to every other form it is nothing to stand on") {
    for (const bool flip : {false, true}) {
        World env;
        Json j{{"style", "quart"}};
        if (flip) j["flip"] = true;
        GameWorld& w = env.make(level({obj("pipe", "om_gouttiere", {600, 720, 160, 80}, j)}));
        Player& p = as(w, Forme::Boule);
        auto* g = dynamic_cast<GutterEntity*>(w.entity("pipe"));
        CHECK(g && g->quarter());
        const float dir = flip ? -1.0f : 1.0f;
        put(p, {flip ? 1160.0f : 200.0f, kFloor - 7.0f});
        bool carried = false, flew = false, back = false;
        float highest = kFloor;
        for (int i = 0; i < 1200 && !back; ++i) {
            const bool was = p.formes().rail != nullptr;
            stepWorld(w, frame(carried ? 0 : static_cast<int>(dir)), kDt);
            carried = carried || p.formes().rail != nullptr;
            if (was && !p.formes().rail && p.vel.y < -100.0f) {
                flew = true;
                CHECK(std::abs(p.vel.x) < 2.0f);  // straight up
            }
            highest = std::min(highest, p.box.y);
            back = flew && p.formes().rail == nullptr && p.box.bottom() > kFloor - 1.0f && p.vel.x * dir < -50.0f;
        }
        if (!flew) std::printf("  quart%s : portée %d, plus haut %.0f, fin x=%.0f y=%.0f v=(%.0f, %.0f)\n", flip ? " (flip)" : "", carried ? 1 : 0, highest,
                               p.box.center().x, p.box.center().y, p.vel.x, p.vel.y);
        CHECK(carried);
        CHECK(flew);
        CHECK(highest < 720.0f);  // over its lip
        CHECK(back);              // taken again as she fell, rolled back out the way she came
    }
    // The other forms walk through it.
    for (const Forme f : {Forme::Nova, Forme::Mini, Forme::Geante, Forme::Ressort, Forme::Helico, Forme::Poisson, Forme::Ombre, Forme::Foreuse}) {
        World env;
        GameWorld& w = env.make(level({obj("pipe", "om_gouttiere", {600, 720, 160, 80}, Json{{"style", "quart"}}),
                                       obj("anneau", "om_gouttiere", {900, 704, 160, 96}, Json{{"style", "looping"}, {"vitesse_min", 300}})}));
        Player& p = as(w, f);
        put(p, {520.0f, kFloor - p.box.h * 0.5f});
        float highest = kFloor;
        for (int i = 0; i < 1400; ++i) {
            stepWorld(w, frame(1), kDt);
            highest = std::min(highest, p.box.bottom());
        }
        if (p.box.center().x <= 1080.0f || highest < kFloor - 20.0f)
            std::printf("  %s : x=%.0f, plus haut %.0f px\n", outremonde::formeInfo(f).id, p.box.center().x, kFloor - highest);
        CHECK(p.formes().rail == nullptr);
        CHECK(p.box.center().x > 1080.0f);  // past both: nothing held her
        CHECK(highest > kFloor - 20.0f);    // nothing to climb on either (a hop of the Ressort aside)
    }
}

TEST_CASE("parcours: an aimed boost pad throws whoever crosses it its way, in the air too — each form its own way; laid flat it is the pad of before") {
    World env;
    GameWorld& w = env.make(level({obj("haut", "boost_pad", {380, 760, 40, 40}, Json{{"dir", "right"}, {"speed", 600}, {"angle", 90}}),
                                   obj("biais", "boost_pad", {600, 680, 40, 40}, Json{{"dir", "left"}, {"speed", 500}, {"angle", 45}})}));
    for (const Forme f : {Forme::Nova, Forme::Boule, Forme::Geante}) {
        Player& p = as(w, f);
        // Straight up from the floor.
        put(p, {360.0f, kFloor - p.box.h * 0.5f});
        float rise = 0.0f;
        for (int i = 0; i < 60; ++i) {
            stepWorld(w, frame(1), kDt);
            rise = std::min(rise, p.vel.y);
        }
        const float want = 600.0f * surfaceFeel(f).boost;
        CHECK(rise < -want + 40.0f);
        // Crossed in the air, 45° up and to the left.
        put(p, {620.0f, 700.0f}, {0.0f, 0.0f});
        stepWorld(w, frame(), kDt);
        const float d = (-p.vel.x - p.vel.y) * 0.70710678f;  // along (-1, -1)/√2
        CHECK(std::abs(d - 500.0f * surfaceFeel(f).boost) < 30.0f);
        CHECK(p.vel.x < -100.0f);
    }
    CHECK(surfaceFeel(Forme::Geante).boost < 1.0f);
    CHECK(surfaceFeel(Forme::Boule).boost == 1.0f);
    // Laid flat (no « angle »): only on its top, on the ground, along « dir » — as before.
    World env2;
    GameWorld& w2 = env2.make(level({obj("sol", "boost_pad", {400, 800, 96, 8}, Json{{"dir", "right"}, {"speed", 520}})}));
    Player& p = as(w2, Forme::Nova);
    put(p, {360.0f, kFloor - p.box.h * 0.5f});
    float best = 0.0f;
    for (int i = 0; i < 120; ++i) {
        stepWorld(w2, frame(1), kDt);
        best = std::max(best, p.vel.x);
    }
    if (std::abs(best - 520.0f) >= 1.0f) std::printf("  accélérateur à plat : %.1f px/s\n", best);
    CHECK(best > 500.0f);  // (her own step slows her a little after the pad's)
    CHECK(best <= 520.0f);
}

TEST_CASE("parcours: its objects are in the editor's list with their properties, drawn from their sheet") {
    const ObjectTypeInfo* t = ObjectTypes::find("bounce_slope");
    CHECK(t != nullptr);
    if (!t) return;
    for (const char* k : {"angle", "restitution", "min", "max"}) CHECK(t->prop(k) != nullptr);
    CHECK(t->prop("angle")->step <= 1.0f);
    CHECK(ObjectTypes::find("boost_pad")->prop("angle") != nullptr);
    bool inList = false, turbo = false;
    for (const PaletteEntry& e : ObjectTypes::palette()) {
        inList = inList || e.type == "bounce_slope";
        turbo = turbo || (e.type == "boost_pad" && e.props.contains("angle"));
    }
    CHECK(inList);
    CHECK(turbo);
    // The same inputs give the same run (the simulation's hash).
    const auto play = [] {
        World env;
        GameWorld& w = env.make(level({obj("a", "bounce_slope", {500, 740, 96, 16}, slope(20.0f)), obj("b", "bounce_slope", {700, 700, 96, 16}, slope(-35.0f)),
                                       obj("c", "boost_pad", {300, 760, 40, 40}, Json{{"dir", "right"}, {"speed", 700}, {"angle", 30}})}));
        Player& p = as(w, Forme::Boule);
        put(p, {200.0f, kFloor - 7.0f});
        run(w, 600, frame(1));
        return std::make_pair(p.box.x, p.box.y);
    };
    const auto a = play(), b = play();
    CHECK(a == b);
}

TEST_CASE("parcours: a course of the Boule — turbo, ring, kicker over a wall, turbo, flap: the Boule gets to its reward, Nova does not, nor the Boule without its turbos") {
    // The room « parcours_boule » of the generator (tools/levelgen/outremonde_salles.py), its geometry in columns u from
    // a wall at the left (x = 400 + 16 u), run toward it. Each part needs what is before it: the ring asks for more than
    // her top speed (the first turbo gives it), the kicker sends her over the wall, the flap opens only to the speed the
    // second turbo gives.
    const auto x = [](float u) { return 400.0f + 16.0f * u; };
    const auto course = [&](bool turbos) {
        std::vector<LevelObject> o = {
            obj("mur", "solid", {368, 400, 32, 400}),
            obj("toit", "solid", {x(0), 720, x(9) - x(0), 16}),
            obj("battant", "om_battant", {x(8), 736, 16, 64}),
            obj("haie", "solid", {x(20), 752, x(23) - x(20), 48}),
            obj("tremplin", "bounce_slope", {x(26), 772, x(31) - x(26), 16}, slope(-30.0f, 0.9f, 60.0f, 900.0f)),
            obj("anneau", "om_gouttiere", {x(32), 688, x(44) - x(32), 112}, Json{{"style", "looping"}, {"vitesse_min", 330}}),
        };
        if (turbos) {
            o.push_back(obj("turbo2", "boost_pad", {x(10), 800, x(15) - x(10), 8}, Json{{"dir", "left"}, {"speed", 600}}));
            o.push_back(obj("turbo1", "boost_pad", {x(46), 800, x(52) - x(46), 8}, Json{{"dir", "left"}, {"speed", 700}}));
        }
        return level(o);
    };
    const auto play = [&](bool turbos, Forme f, float from = 56.0f) {
        World env;
        GameWorld& w = env.make(course(turbos));
        put(w.player(), {x(from), kFloor - w.player().box.h * 0.5f});
        Player& p = as(w, f);
        bool ring = false, over = false;
        float best = 1e9f;
        for (int i = 0; i < 120 * 12; ++i) {
            stepWorld(w, frame(-1), kDt);
            ring = ring || p.formes().rail != nullptr;
            over = over || (p.box.center().x < x(23) && p.box.center().x > x(20) && p.box.bottom() < 752.0f);
            best = std::min(best, p.box.center().x);
        }
        std::printf("  %s%s : le plus loin x=%.0f (le battant à %.0f)%s%s\n", outremonde::formeInfo(f).id, turbos ? "" : " sans turbos", best, x(8),
                    ring ? ", portée par l'anneau" : "", over ? ", par-dessus la haie" : "");
        return std::make_tuple(best, ring, over);
    };
    const auto [bouleBest, bouleRing, bouleOver] = play(true, Forme::Boule);
    CHECK(bouleRing);
    CHECK(bouleOver);
    CHECK(bouleBest < x(7));  // behind the flap: the reward
    const auto [slowBest, slowRing, slowOver] = play(false, Forme::Boule);
    CHECK(slowBest > x(9));  // without its turbos, the flap stays shut
    const auto [novaBest, novaRing, novaOver] = play(true, Forme::Nova, 18.0f);  // past the wall (she jumps it)
    CHECK(!novaRing);
    CHECK(novaBest > x(9));  // the flap is a wall to her, turbo or not
    (void)slowRing, (void)slowOver, (void)novaOver;
}
