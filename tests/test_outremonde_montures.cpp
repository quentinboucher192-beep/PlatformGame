// 2.236, the mounts of L'Outremonde (docs/OUTREMONDE.md « Les montures », tools/contentgen/outremonde.py montures()): a new
// species for each kind of mount of the campaign, its data a little different from its cousin's; the three settings the
// engine gained for them (accel, weight, glide: MountFeel.h), worth exactly the feel of before at 1; tamed and ridden in the
// world as built, never by the Géante; kept with the game (Save::monture) and brought back where a visit starts.

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "engine/audio/AudioSystem.h"
#include "engine/core/Application.h"
#include "engine/core/FileUtil.h"
#include "engine/resources/ResourceManager.h"
#include "game/GameServices.h"
#include "game/content/ContentDatabase.h"
#include "game/enemies/Enemy.h"
#include "game/enemies/EnemyPackage.h"
#include "game/gameplay/GameWorld.h"
#include "game/gameplay/InputFrame.h"
#include "game/outremonde/Formes.h"
#include "game/outremonde/Outremonde.h"
#include "game/player/MountFeel.h"
#include "game/player/Player.h"
#include "tests/TestFramework.h"
#include "ui/screens/GameScene.h"
#include "ui/screens/Navigation.h"

using namespace cosmic;
using outremonde::Forme;
using outremonde::MontureSave;
using outremonde::Save;

#define REQUIRE(cond)        \
    do {                     \
        CHECK(cond);         \
        if (!(cond)) return; \
    } while (0)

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

/// Each new mount and its cousin of the campaign (tools/contentgen/drakonys.py mounts()).
struct Pair {
    const char* id;
    const char* cousin;
    MountKind kind;
};
constexpr Pair kPairs[] = {{"cerfrene", "drake_coureur", MountKind::Runner},
                           {"grimpaud", "drake_grimpeur", MountKind::Climber},
                           {"cirrelle", "wyverne", MountKind::Flyer},
                           {"ondoyelle", "drake_nageur", MountKind::Swimmer}};

/// The definitions in the game. The three of the Racines enter data/enemies with the world that places them (the
/// generator, tools/levelgen/outremonde.py, NOUVELLES): before, only the Ondoyelle (Les Lacs, a region still to come) is there.
std::vector<const Pair*> present() {
    std::vector<const Pair*> out;
    for (const Pair& p : kPairs)
        if (content().enemy(p.id)) out.push_back(&p);
        else std::printf("  montures : « %s » n'est pas encore dans data/enemies (il entre avec le monde régénéré)\n", p.id);
    return out;
}

/// `a` against `b`: off by 10 % to 25 % (the lot's range), on the side asked (+1 more, -1 less).
bool ecart(float a, float b, int side) {
    const float r = a / b - 1.0f;
    return side > 0 ? (r >= 0.099f && r <= 0.251f) : (r <= -0.099f && r >= -0.251f);
}

/// The world as built, as a first visit gets it, Nova at the Seuil (no creature there).
struct Monde {
    ResourceManager res;
    AudioSystem audio;
    std::unique_ptr<GameWorld> w;
    Monde() {
        res.init(nullptr, &audio);
        static const LevelData level = [] {
            std::string err;
            auto l = outremonde::loadLevel(&err);
            if (!l) std::printf("  Outremonde illisible : %s\n", err.c_str());
            if (!l) return LevelData{};
            outremonde::apply(*l, Save{});
            return *l;
        }();
        w = std::make_unique<GameWorld>(WorldServices{res, audio, content(), nullptr, 0.0f, 1.0f}, WorldMode::Play);
        CHECK(w->load(level));
        w->setTraining(true);
        w->silent = true;
        step(30);
    }
    Player& p() { return w->player(); }
    void step(int n = 1, const PlayerInput& in = {}) {
        for (int i = 0; i < n; ++i) stepWorld(*w, InputFrame::fromPlayerInput(in), kDt);
    }
    void press(Action a) {
        PlayerInput in;
        in.pressed[static_cast<int>(a)] = in.held[static_cast<int>(a)] = true;
        step(1, in);
    }
    /// A creature of the game beside Nova, wounded down to where it can be tamed.
    Enemy* affaiblie(const std::string& id) {
        const EnemyDefinition* d = content().enemy(id);
        if (!d) return nullptr;
        Enemy* e = w->spawnEnemy(*d, p().feet() + Vec2{p().facing * (p().box.w * 0.5f + d->size.x * 0.5f + 2.0f), 0.0f}, true, "essai_" + id);  // within reach (kMountReach)
        if (!e) return nullptr;
        step();
        DamageInfo dmg;
        dmg.amount = e->hp() - d->hp * d->mount->tameRatio * 0.5f;
        dmg.type = DamageType::Melee;
        dmg.source = e->center();
        dmg.knockback = 0.0f;
        dmg.fromPlayer = true;
        e->takeDamage(*w, dmg);
        step(2);
        return e;
    }
};

}  // namespace

TEST_CASE("outremonde montures 1: each new mount is of its cousin's kind, its data 10 to 25 % off as the beast asks; at 1, its kind's feel exactly") {
    // The settings of 2.236 at 1 (every mount of before): the feel of its kind, to the bit, and nothing more written.
    for (const char* id : {"drake_coureur", "wyverne", "drake_grimpeur", "drake_nageur"}) {
        const EnemyDefinition* d = content().enemy(id);
        REQUIRE(d && d->mount);
        CHECK(d->mount->accel == 1.0f);
        CHECK(d->mount->weight == 1.0f);
        CHECK(d->mount->glide == 1.0f);
        const Json j = d->toJson();
        CHECK(!j["mount"].contains("accel"));
        CHECK(!j["mount"].contains("weight"));
        CHECK(!j["mount"].contains("glide"));
    }
    const MountFeel ref = mountFeel(content().enemy("wyverne")->mount.value());
    CHECK(ref.glideFall == kFlyerFeel.glideFall);
    CHECK(ref.accel == kFlyerFeel.accel);
    CHECK(ref.fallGravity == kFlyerFeel.fallGravity);
    CHECK(ref.maxFall == kFlyerFeel.maxFall);
    CHECK(ref.buoyancy == kFlyerFeel.buoyancy);

    for (const Pair* pr : present()) {
        const EnemyDefinition* d = content().enemy(pr->id);
        const EnemyDefinition* c = content().enemy(pr->cousin);
        REQUIRE(d && c && d->mount && c->mount);
        const EnemyMount& m = *d->mount;
        const EnemyMount& k = *c->mount;
        CHECK(m.kind == pr->kind);
        CHECK(!d->outremonde.empty());  // a creature of this world (its region), never of the campaign
        // Checked by the format, read back the same.
        EnemyCheck check;
        checkEnemyDefinition(EnemyRefs::ofGame(content()), d->toJson().dump(2), check);
        if (!check.ok()) std::printf("  %s : %s\n", pr->id, check.summary(10).c_str());
        CHECK(check.ok());
        CHECK(EnemyDefinition::fromJson(d->toJson()).toJson() == d->toJson());
        const MountFeel f = mountFeel(m), g = mountFeel(k);
        switch (pr->kind) {
            case MountKind::Runner:  // lighter: starts sooner, jumps higher, runs less fast, out of breath sooner
                CHECK(ecart(m.speed, k.speed, -1));
                CHECK(ecart(m.jump, k.jump, +1));
                CHECK(ecart(m.stamina, k.stamina, -1));
                CHECK(ecart(m.accel, k.accel, +1));
                CHECK(ecart(m.weight, k.weight, -1));
                CHECK(f.gallopSpeed < g.gallopSpeed);
                CHECK(f.accel > g.accel);
                CHECK(mountJumpSpeed(f, m) > mountJumpSpeed(g, k));
                CHECK(f.fallGravity < g.fallGravity);
                break;
            case MountKind::Climber:  // climbs faster for less, slow and heavy on the ground
                CHECK(ecart(m.effortSpeed, k.effortSpeed, +1));
                CHECK(ecart(m.effortCost, k.effortCost, -1));
                CHECK(ecart(m.speed, k.speed, -1));
                CHECK(ecart(m.weight, k.weight, +1));
                CHECK(f.climb > g.climb);
                CHECK(f.climbCost < g.climbCost);
                CHECK(f.speed < g.speed);
                break;
            case MountKind::Flyer:  // glides longer and faster, beats for less, each beat lifts it less
                CHECK(ecart(m.glide, k.glide, -1));
                CHECK(ecart(m.speed, k.speed, +1));
                CHECK(ecart(m.effortCost, k.effortCost, -1));
                CHECK(ecart(m.effortSpeed, k.effortSpeed, -1));
                CHECK(ecart(m.stamina, k.stamina, +1));
                CHECK(f.glideFall < g.glideFall);
                CHECK(f.glideSpeed > g.glideSpeed);
                CHECK(f.beatCost < g.beatCost);
                CHECK(f.beat < g.beat);
                break;
            case MountKind::Swimmer:  // swims faster, slower on land, heavier
                CHECK(ecart(m.effortSpeed, k.effortSpeed, +1));
                CHECK(ecart(m.accel, k.accel, +1));
                CHECK(ecart(m.speed, k.speed, -1));
                CHECK(ecart(m.jump, k.jump, -1));
                CHECK(ecart(m.stamina, k.stamina, +1));
                CHECK(f.swim > g.swim);
                CHECK(f.swimAccel > g.swimAccel);
                CHECK(f.speed < g.speed);
                CHECK(f.buoyancy < g.buoyancy);
                break;
            default: CHECK(false);
        }
        // Its sheet has every clip a mount plays, wild and ridden.
        const Json anim = FileUtil::loadJson(Paths::assetsDir() / d->animation).value_or(Json());
        const Json clips = jfield(anim, "clips");
        for (const char* clip : {"idle", "walk", "run", "jump", "fall", "telegraph", "attack", "hurt", "death"}) {
            if (!clips.contains(clip)) std::printf("  %s : pas de clip « %s »\n", pr->id, clip);
            CHECK(clips.contains(clip));
        }
        const char* own = pr->kind == MountKind::Flyer ? "fly" : pr->kind == MountKind::Climber ? "climb" : pr->kind == MountKind::Swimmer ? "swim" : "run";
        CHECK(clips.contains(own));
    }
}

TEST_CASE("outremonde montures 2: in the world as built, a new mount is tamed and ridden; the Géante tames and rides nothing") {
    const std::vector<const Pair*> list = present();
    REQUIRE(!list.empty());
    for (const Pair* pr : list) {
        Monde m;
        REQUIRE(m.w->level().id == outremonde::kLevelId);
        REQUIRE(m.p().alive());
        Enemy* e = m.affaiblie(pr->id);
        REQUIRE(e);
        CHECK(e->tameable());
        m.press(Action::Interact);
        REQUIRE(m.p().mounted());
        CHECK(m.p().mount()->def->id == pr->id);
        CHECK(m.p().mount()->hp == content().enemy(pr->id)->mount->hp);
        CHECK(!e->alive());
        // It moves with its own data: running right on it, it goes as fast as its feel says (never faster).
        PlayerInput right;
        right.move.x = 1.0f;
        m.step(90, right);
        const MountFeel f = mountFeel(*content().enemy(pr->id)->mount);
        CHECK(std::abs(m.p().vel.x) <= std::max(f.speed, f.gallopSpeed) + 1.0f);
        // Off it (a flyer anywhere, the others on the ground): it waits, and Interact rides it again.
        m.step(60);
        m.press(Action::Interact);
        if (!m.p().mounted()) {
            CHECK(m.w->parkedMounts().size() == 1);
            m.step(60);
            m.press(Action::Interact);
            CHECK(m.p().mounted());
        }
    }
    // The Géante: too big to ride. Interact beside a creature weak enough tames nothing, nor rides one left standing.
    Monde g;
    g.p().setFormes(*g.w, outremonde::formeBit(Forme::Geante), Forme::Geante);
    g.step(60);  // its change of form done
    REQUIRE(g.p().formes().current() == Forme::Geante);
    CHECK(!outremonde::formeInfo(Forme::Geante).mount);
    Enemy* e = g.affaiblie(list.front()->id);
    REQUIRE(e);
    CHECK(e->tameable());
    g.press(Action::Interact);
    CHECK(!g.p().mounted());
    CHECK(e->alive());
    g.w->parkedMounts().push_back(parkedMount(*g.w, std::make_shared<const EnemyDefinition>(*content().enemy(list.front()->id)), 3.0f, 50.0f, g.p().feet(), 1.0f));
    g.press(Action::Interact);
    CHECK(!g.p().mounted());
    CHECK(g.w->parkedMounts().size() == 1);
}

TEST_CASE("outremonde montures 3: the key « monture » read and written back; a damaged or hostile one gives none") {
    Save s;
    s.monture = {"ondoyelle", 4.0f, true};
    const Save back = Save::fromJson(s.toJson());
    CHECK(back.monture.espece == "ondoyelle");
    CHECK(back.monture.pv.has_value());
    CHECK(back.monture.pv.value_or(0.0f) == 4.0f);
    CHECK(back.monture.montee);
    // none: no key at all (a save of before reads the same)
    CHECK(!Save{}.toJson().contains("monture"));
    CHECK(Save::fromJson(Json::object()).monture.empty());
    // whole (no health): written without one
    Save whole;
    whole.monture = {"ondoyelle", std::nullopt, false};
    CHECK(!whole.toJson()["monture"].contains("pv"));
    CHECK(!Save::fromJson(whole.toJson()).monture.pv.has_value());
    // hostile values
    for (const Json& bad : {Json(5), Json::array(), Json{{"espece", 3}}, Json{{"espece", ""}}, Json{{"espece", std::string(200, 'a')}}})
        CHECK(MontureSave::fromJson(bad).empty());
    const MontureSave odd = MontureSave::fromJson(Json{{"espece", "ondoyelle"}, {"pv", -3}, {"montee", "oui"}});
    CHECK(odd.espece == "ondoyelle");
    CHECK(!odd.pv.has_value());
    CHECK(!odd.montee);
    CHECK(!MontureSave::fromJson(Json{{"espece", "ondoyelle"}, {"pv", 1e9}}).pv.has_value());
}

namespace {
/// A visit in the real game loop (GameScene), from the save written first.
struct Visite {
    Application app;
    std::unique_ptr<GameServices> g;
    GameScene* game = nullptr;
    explicit Visite(const Save& depart) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        oublier();
        CHECK(depart.write());
        AppConfig cfg;
        cfg.headless = true;
        cfg.width = 960;
        cfg.height = 540;
        cfg.vsync = false;
        app.init(cfg);
        app.headlessDt = 1.0f / 30.0f;
        g = std::make_unique<GameServices>(app);
        g->loadAll();
        std::unique_ptr<Scene> scene = makeOutremonde(*g);
        game = static_cast<GameScene*>(scene.get());
        CHECK(game != nullptr);
        if (scene) app.pushScene(std::move(scene));
        app.runFrames(20);
    }
    ~Visite() {
        sortir();
        g.reset();
        app.shutdown();
        oublier();
    }
    void sortir() {
        while (app.topScene()) {
            app.popScene();
            app.runFrames(2);
        }
        game = nullptr;
    }
    static void oublier() {
        std::error_code ec;
        std::filesystem::remove(Save::file(), ec);
    }
    GameWorld& w() { return *game->world(); }
    static Json lue() { return FileUtil::loadJson(Save::file()).value_or(Json()); }
};

Save depart(MontureSave m) {
    Save s;
    s.visited.insert("seuil");
    s.monture = std::move(m);
    return s;
}
}  // namespace

TEST_CASE("outremonde montures 4: kept with the game — she arrives on it, or it stands beside her; tamed in a visit, it is written; never a creature of the campaign") {
    const std::vector<const Pair*> list = present();
    REQUIRE(!list.empty());
    const std::string id = list.front()->id;
    const float full = content().enemy(id)->mount->hp;
    {  // ridden when the last visit ended: under her at once, with the health it had
        Visite v(depart({id, full - 1.0f, true}));
        REQUIRE(v.game && v.game->world());
        REQUIRE(v.w().player().mounted());
        CHECK(v.w().player().mount()->def->id == id);
        CHECK(v.w().player().mount()->hp == full - 1.0f);
        CHECK(v.w().parkedMounts().empty());
        v.sortir();  // leaving writes the save: still hers, ridden
        const Json m = jfield(Visite::lue(), "monture");
        CHECK(jstr(m, "espece") == id);
        CHECK(jget<bool>(m, "montee", false));
        CHECK(jget<float>(m, "pv", 0.0f) == full - 1.0f);
    }
    {  // left standing: it waits beside her, whole when no health is kept; Interact rides it
        Visite v(depart({id, std::nullopt, false}));
        REQUIRE(v.game && v.game->world());
        CHECK(!v.w().player().mounted());
        REQUIRE(v.w().parkedMounts().size() == 1);
        const ParkedMount& p = v.w().parkedMounts().front();
        CHECK(p.def->id == id);
        CHECK(p.hp == full);
        CHECK(std::abs(p.feet.x - v.w().player().feet().x) < 80.0f);
        CHECK(v.w().player().findMountTarget(v.w()).parked == 0);
    }
    {  // tamed during the visit (the world's own event): written at once, ridden
        Visite v(Save{});
        REQUIRE(v.game && v.game->world());
        CHECK(v.game->outremondeSaveData().monture.empty());
        Player& p = v.w().player();
        REQUIRE(p.mountUp(v.w(), std::make_shared<const EnemyDefinition>(*content().enemy(id)), full, 50.0f, p.feet(), 1.0f));
        CHECK(v.game->outremondeSaveData().monture.espece == id);
        CHECK(v.game->outremondeSaveData().monture.montee);
        CHECK(jstr(jfield(Visite::lue(), "monture"), "espece") == id);
    }
    {  // a mount of the campaign named by hand: nothing comes, and the next save forgets it
        Visite v(depart({"drake_nageur", 3.0f, true}));
        REQUIRE(v.game && v.game->world());
        CHECK(!v.w().player().mounted());
        CHECK(v.w().parkedMounts().empty());
        v.sortir();
        CHECK(!Visite::lue().contains("monture"));
    }
    {  // an id that is no creature at all: the same
        Visite v(depart({"pas_une_creature", 3.0f, true}));
        REQUIRE(v.game && v.game->world());
        CHECK(!v.w().player().mounted());
        CHECK(v.w().parkedMounts().empty());
    }
}
