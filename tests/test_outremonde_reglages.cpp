// 2.235 (docs/OUTREMONDE.md « Les formes de Nova », Réglages): every number of Nova's forms is a setting of the site
// (Admin › Config › Formes de Nova), its origin the value the game played before — to the bit —, its bounds kept by
// the game too, the values written into the visit built (its level) and read back by the world that plays it.

#include <cmath>
#include <regex>
#include <set>

#include "engine/audio/AudioSystem.h"
#include "engine/core/FileUtil.h"
#include "engine/resources/ResourceManager.h"
#include "game/content/ContentDatabase.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/outremonde/Formes.h"
#include "tests/TestFramework.h"

using namespace cosmic;
using outremonde::Forme;
using outremonde::Reglage;
using outremonde::Reglages;

namespace {
constexpr float kDt = 1.0f / 120.0f;
constexpr float kFloor = 800.0f;  // LevelData::makeEmpty's ground
constexpr uint32_t kForm = 1u << InputFrame::kFormBit;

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

InputFrame frame(int mx = 0, int my = 0, uint32_t held = 0, uint32_t pressed = 0, uint32_t released = 0) {
    InputFrame f;
    f.moveX = static_cast<int8_t>(mx * 127);
    f.moveY = static_cast<int8_t>(my * 127);
    f.held = held;
    f.pressed = pressed;
    f.released = released;
    if (mx > 0) f.held |= 1u << static_cast<int>(Action::MoveRight);
    if (mx < 0) f.held |= 1u << static_cast<int>(Action::MoveLeft);
    if (my > 0) f.held |= 1u << static_cast<int>(Action::MoveDown);
    if (my < 0) f.held |= 1u << static_cast<int>(Action::MoveUp);
    return f;
}

void run(GameWorld& w, int frames, const InputFrame& f = {}) {
    for (int i = 0; i < frames; ++i) stepWorld(w, f, kDt);
}

/// Nova made the Mini with the wheel (Form held, Up, Form let go), standing at x 300.
Player& mini(GameWorld& w) {
    run(w, 60);
    Player& p = w.player();
    p.grantForme(Forme::Mini);
    p.box.x = 300.0f - p.box.w * 0.5f;
    p.box.y = kFloor - p.box.h;
    p.prevBox = p.box;
    p.vel = {};
    stepWorld(w, frame(0, 0, kForm, kForm), kDt);
    run(w, 6, frame(0, -1, kForm));
    stepWorld(w, frame(0, 0, 0, 0, kForm), kDt);
    run(w, 30);
    return p;
}

bool same(const Vec2& a, const Vec2& b) { return a.x == b.x && a.y == b.y; }
}  // namespace

// The values of origin give each form exactly what it was before the settings (the very same floats: no digest moves).
TEST_CASE("formes: the settings at their origin give every form exactly what it was") {
    const PlayerConfig base;
    const Reglages& o = outremonde::reglagesOrigine();
    CHECK(o.origine());
    CHECK(Reglages{}.origine());
    {
        const PlayerConfig c = outremonde::formeConfig(base, Forme::Mini, o);
        const float k = 30.0f / std::max(1.0f, base.jumpHeight);
        CHECK(same(c.size, {6.0f, 10.0f}));
        CHECK(c.jumpHeight == base.jumpHeight * k);
        CHECK(c.timeToApex == base.timeToApex * std::sqrt(k));
        CHECK(same(c.wallJumpVelocity, {base.wallJumpVelocity.x * 0.8f, base.wallJumpVelocity.y * std::sqrt(k)}));
        CHECK(c.maxRunSpeed == base.maxRunSpeed * 0.85f);
        CHECK(c.walkSpeed == base.walkSpeed * 0.85f);
        CHECK(same(c.attackRange, {14.0f, 12.0f}));
        CHECK(same(c.knockback, {base.knockback.x * 0.8f, base.knockback.y * 0.75f}));
    }
    {
        const PlayerConfig c = outremonde::formeConfig(base, Forme::Foreuse, o);
        CHECK(same(c.size, {14.0f, 12.0f}));
        CHECK(c.maxRunSpeed == 52.0f);
        CHECK(c.walkSpeed == 36.0f);
        CHECK(c.airControl == 0.5f);
        CHECK(same(c.knockback, {base.knockback.x * 0.6f, base.knockback.y * 0.6f}));
    }
    {
        const PlayerConfig c = outremonde::formeConfig(base, Forme::Boule, o);
        const float k = 40.0f / std::max(1.0f, base.jumpHeight);
        CHECK(same(c.size, {14.0f, 14.0f}));
        CHECK(c.maxRunSpeed == base.maxRunSpeed * 2.0f);
        CHECK(c.jumpHeight == base.jumpHeight * k);
    }
    {
        const PlayerConfig c = outremonde::formeConfig(base, Forme::Geante, o);
        const float k = outremonde::kGeanteJump / std::max(1.0f, base.jumpHeight);
        CHECK(same(c.size, {base.size.x * 2.0f, base.size.y * 2.0f}));
        CHECK(same(c.slideSize, {base.slideSize.x * 2.0f, base.slideSize.y * 2.0f}));
        CHECK(c.groundAcceleration == base.groundAcceleration * 0.6f);
        CHECK(c.turnAcceleration == base.turnAcceleration * 0.5f);
        CHECK(c.jumpHeight == base.jumpHeight * k);
        CHECK(same(c.attackRange, {base.attackRange.x * 1.8f, base.attackRange.y * 1.8f}));
        CHECK(c.attackDamage == base.attackDamage * 2.0f);
        CHECK(same(c.knockback, {base.knockback.x * 0.4f, base.knockback.y * 0.4f}));
    }
    {
        const PlayerConfig c = outremonde::formeConfig(base, Forme::Poisson, o);
        CHECK(same(c.size, {14.0f, 10.0f}));
        CHECK(c.maxRunSpeed == base.maxRunSpeed * 0.4f);
        CHECK(c.climbSpeed == base.climbSpeed * 0.4f);
        CHECK(c.swimSpeed == outremonde::kPoissonSwim);
    }
    {
        const PlayerConfig c = outremonde::formeConfig(base, Forme::Ressort, o);
        CHECK(same(c.size, {10.0f, 18.0f}));
        CHECK(c.maxRunSpeed == outremonde::kRessortStride);
        CHECK(c.climbSpeed == base.climbSpeed * 0.5f);
    }
    CHECK(outremonde::formeConfig(base, Forme::Helico, o).maxRunSpeed == outremonde::kHelicoSpeed);
    // The hearts a blow costs: the Mini 2, every other form 1 (FormeInfo::hurtFactor).
    for (int i = 1; i < outremonde::kFormes; ++i)
        CHECK(outremonde::formeCoups(static_cast<Forme>(i), o) == outremonde::formeInfo(static_cast<Forme>(i)).hurtFactor);
    // Each origin within its bounds, each id once.
    std::set<std::string> ids;
    for (int i = 0; i < outremonde::kReglages; ++i) {
        const outremonde::ReglageInfo& info = outremonde::reglageInfo(static_cast<Reglage>(i));
        CHECK(info.min <= info.origine);
        CHECK(info.origine <= info.max);
        CHECK(ids.insert(info.id).second);
        CHECK(outremonde::reglageFromId(info.id) == static_cast<Reglage>(i));
    }
    CHECK(outremonde::reglageFromId("mini.inconnu") == Reglage::Count);
}

// The server's table (server/src/outremondeFormes.ts) is the game's: the same ids in the same order, origins, bounds.
TEST_CASE("formes: the server knows every setting with the game's origin and bounds") {
    const auto ts = FileUtil::readText(std::filesystem::path(COSMIC_SOURCE_DIR) / "server" / "src" / "outremondeFormes.ts");
    CHECK(ts.has_value());
    if (!ts) return;
    const std::regex row(R"re(\{ id: "([a-z_.]+)", origine: ([0-9.]+), min: ([0-9.]+), max: ([0-9.]+)(, entier: true)? \})re");
    int i = 0;
    for (auto it = std::sregex_iterator(ts->begin(), ts->end(), row); it != std::sregex_iterator(); ++it, ++i) {
        const std::smatch& m = *it;
        if (i >= outremonde::kReglages) break;
        const outremonde::ReglageInfo& info = outremonde::reglageInfo(static_cast<Reglage>(i));
        CHECK(m[1].str() == info.id);
        CHECK(static_cast<float>(std::stod(m[2].str())) == info.origine);
        CHECK(static_cast<float>(std::stod(m[3].str())) == info.min);
        CHECK(static_cast<float>(std::stod(m[4].str())) == info.max);
        CHECK(m[5].matched == info.entier);
    }
    CHECK(i == outremonde::kReglages);
}

// What the site sends is never trusted: an unknown id or a value that is not a number is left out, a value outside its
// bounds is brought within them (a whole number where it must be); `{}` gives the origin back.
TEST_CASE("formes: the game keeps the site's settings within their bounds") {
    outremonde::setReglagesFormes(Json::parse(
        R"({"formes": {"mini.largeur": 1000, "mini.hauteur": -5, "mini.coups": 2.6, "helico.vitesse": "vite", "mini.inconnu": 3, "boule.elan": 300.5}})"));
    const Reglages r = outremonde::reglagesEnLigne();
    CHECK(r[Reglage::MiniLargeur] == outremonde::reglageInfo(Reglage::MiniLargeur).max);
    CHECK(r[Reglage::MiniHauteur] == outremonde::reglageInfo(Reglage::MiniHauteur).min);
    CHECK(r[Reglage::MiniCoups] == 3.0f);
    CHECK(r[Reglage::HelicoVitesse] == outremonde::kHelicoSpeed);
    CHECK(r[Reglage::BouleElan] == 300.5f);
    CHECK(!r.origine());
    // Written into the visit (only what differs), read back by the level's world.
    LevelData l = LevelData::makeEmpty("test_reglages", "Test", "sylvanox");
    outremonde::appliquerReglagesFormes(l);
    const Json& w = l.metadata["outremonde"]["reglagesFormes"];
    CHECK(w.size() == 4);
    CHECK(w.contains("boule.elan"));
    CHECK(!w.contains("helico.vitesse"));
    CHECK(outremonde::reglagesDe(l.metadata) == r);
    // A level written by hand is bounded the same way.
    Json m = Json::object();
    m["outremonde"]["reglagesFormes"] = Json{{"ressort.charge", 99.0}, {"ombre.fond", Json()}};
    CHECK(outremonde::reglagesDe(m)[Reglage::RessortCharge] == outremonde::reglageInfo(Reglage::RessortCharge).max);
    CHECK(outremonde::reglagesDe(m)[Reglage::OmbreFond] == outremonde::kOmbreMelt);

    outremonde::setReglagesFormes(Json::object());
    CHECK(outremonde::reglagesEnLigne().origine());
    LevelData same = LevelData::makeEmpty("test_reglages", "Test", "sylvanox");
    const Json before = same.metadata;
    outremonde::appliquerReglagesFormes(same);
    CHECK(same.metadata == before);  // the visits of before: untouched
}

// A setting applied changes the form in play: the Mini of a visit set wider and slower than her origin, and the visit
// replayed from the same level plays with the same values (its digest names them).
TEST_CASE("formes: a setting of the visit changes the form she takes") {
    Reglages r;
    r.set(Reglage::MiniLargeur, 8.0f);
    r.set(Reglage::MiniVitesse, 0.5f);
    r.set(Reglage::MiniCoups, 3.0f);
    LevelData set = LevelData::makeEmpty("test_reglages_mini", "Test", "sylvanox");
    set.intro.steps.clear();
    set.metadata["outremonde"]["reglagesFormes"] = outremonde::reglagesJson(r);
    LevelData plain = LevelData::makeEmpty("test_reglages_mini", "Test", "sylvanox");
    plain.intro.steps.clear();

    World a, b;
    GameWorld& wa = a.make(set);
    GameWorld& wb = b.make(plain);
    CHECK(wa.formesReglages() == r);
    CHECK(wb.formesReglages().origine());
    Player& pa = mini(wa);
    Player& pb = mini(wb);
    CHECK(pa.forme() == Forme::Mini);
    CHECK(pb.forme() == Forme::Mini);
    CHECK(std::abs(pa.box.w - 8.0f) < 0.01f);
    CHECK(std::abs(pb.box.w - 6.0f) < 0.01f);
    CHECK(std::abs(pa.config().maxRunSpeed - pa.baseConfig().maxRunSpeed * 0.5f) < 0.01f);
    CHECK(outremonde::formeCoups(Forme::Mini, wa.formesReglages()) == 3);
    const float xa = pa.box.center().x, xb = pb.box.center().x;
    run(wa, 120, frame(1));
    run(wb, 120, frame(1));
    CHECK(pa.box.center().x - xa < pb.box.center().x - xb);  // slower
    CHECK(simulationStateHash(wa) != simulationStateHash(wb));

    // The same level, the same inputs: the same values, the same steps.
    World c;
    GameWorld& wc = c.make(set);
    Player& pc = mini(wc);
    run(wc, 120, frame(1));
    CHECK(pc.box.x == pa.box.x);
    CHECK(simulationStateHash(wc) == simulationStateHash(wa));
}
